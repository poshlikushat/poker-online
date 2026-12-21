#include <poker/server.hpp>

#include <algorithm>
#include <exception>
#include <format>
#include <iostream>

namespace poker {
namespace {

constexpr std::size_t kMaxRooms = 500;
constexpr auto kEmptyRoomTtl = std::chrono::minutes(10);  ///< Сколько ждём возврата игроков

}  // namespace

// Во всех публичных методах вектор dead объявлен раньше lock_guard: он разрушается
// позже, то есть join потоков происходит уже без мьютекса.

void Server::onMessage(Connection& conn, const std::string& text, bool binary) {
    std::vector<std::jthread> dead;
    std::lock_guard lock(mutex_);
    if (stopping_) return;
    dead.swap(retired_);

    try {
        if (binary) {
            conn.send_text(protocol::error("Ожидается текстовое сообщение"));
            return;
        }
        auto command = protocol::parse(text);
        if (!command) {
            conn.send_text(protocol::error(command.error()));
            return;
        }
        handleLocked(conn, *command);
    } catch (const std::exception& e) {
        std::cerr << "Ошибка обработки сообщения: " << e.what() << '\n';
        conn.send_text(protocol::error("Внутренняя ошибка сервера"));
    }
}

void Server::onClose(Connection& conn) {
    std::vector<std::jthread> dead;
    std::lock_guard lock(mutex_);
    if (stopping_) return;
    dead.swap(retired_);

    auto it = sessions_.find(&conn);
    if (it == sessions_.end()) return;
    const Session session = it->second;
    sessions_.erase(it);

    try {
        RoomEntry& entry = *session.entry;
        entry.connections.erase(session.playerId);
        entry.room.disconnect(session.playerId);
        if (entry.connections.empty()) entry.emptySince = std::chrono::steady_clock::now();
        syncTimerLocked(session.entry);
        broadcastLocked(entry);
    } catch (const std::exception& e) {
        std::cerr << "Ошибка при отключении: " << e.what() << '\n';
    }
}

void Server::shutdown() {
    std::vector<std::jthread> dead;
    std::lock_guard lock(mutex_);
    stopping_ = true;
    for (auto& [code, entry] : rooms_) retireTimerLocked(*entry);
    sessions_.clear();
    rooms_.clear();
    dead.swap(retired_);
}

void Server::handleLocked(Connection& conn, const protocol::Command& cmd) {
    using protocol::CommandType;
    const auto session = sessions_.find(&conn);
    const bool inRoom = session != sessions_.end();

    switch (cmd.type) {
    case CommandType::Create: {
        if (inRoom) { conn.send_text(protocol::error("Вы уже в комнате")); return; }
        sweepRoomsLocked();
        if (rooms_.size() >= kMaxRooms) { conn.send_text(protocol::error("Слишком много комнат")); return; }
        const std::string code = freeCodeLocked();
        auto entry = std::make_shared<RoomEntry>(code);
        rooms_.emplace(code, entry);
        enterLocked(conn, entry, cmd);
        return;
    }
    case CommandType::Join: {
        if (inRoom) { conn.send_text(protocol::error("Вы уже в комнате")); return; }
        const auto room = rooms_.find(cmd.room);
        if (room == rooms_.end()) {
            conn.send_text(protocol::error(std::format("Комната {} не найдена", cmd.room), "no_room"));
            return;
        }
        enterLocked(conn, room->second, cmd);
        return;
    }
    case CommandType::Start:
    case CommandType::Action: {
        if (!inRoom) { conn.send_text(protocol::error("Сначала войдите в комнату")); return; }
        const auto entry = session->second.entry;
        const int id = session->second.playerId;
        const std::string problem = cmd.type == CommandType::Start
            ? entry->room.start(id)
            : entry->room.act(id, cmd.action, cmd.amount);
        if (!problem.empty()) { conn.send_text(protocol::error(problem)); return; }
        syncTimerLocked(entry);
        broadcastLocked(*entry);
        return;
    }
    }
}

void Server::enterLocked(Connection& conn, const std::shared_ptr<RoomEntry>& entry,
                         const protocol::Command& cmd) {
    const JoinResult result = entry->room.join(cmd.name, cmd.token);
    if (!result.error.empty()) {
        conn.send_text(protocol::error(result.error, "join_failed"));
        return;
    }
    if (result.takeover) {
        // Тот же игрок пришёл с нового соединения: старое отсоединяем без сброса карт.
        if (auto old = entry->connections.find(result.id); old != entry->connections.end()) {
            sessions_.erase(old->second);
            old->second->send_text(protocol::error("Вы вошли в игру из другого окна", "replaced"));
            old->second->close("replaced");
        }
    }
    entry->connections[result.id] = &conn;
    entry->emptySince.reset();
    sessions_[&conn] = Session{entry, result.id};

    conn.send_text(protocol::joined(entry->room.code(), result.id, result.name, result.token));
    broadcastLocked(*entry);
}

void Server::syncTimerLocked(const std::shared_ptr<RoomEntry>& entry) {
    const bool waiting = entry->room.awaitingAction();
    const std::uint64_t seq = entry->room.turnSeq();
    if (waiting && entry->timer.joinable() && entry->timerSeq == seq) return;  // решение то же

    retireTimerLocked(*entry);
    if (!waiting) return;

    entry->timerSeq = seq;
    entry->deadline = std::chrono::steady_clock::now() + turnTime_;
    entry->timer = std::jthread(
        [this, weak = std::weak_ptr(entry), seq, deadline = entry->deadline](std::stop_token stop) {
            std::mutex sleepMutex;
            std::condition_variable_any wakeup;
            {
                std::unique_lock sleep(sleepMutex);
                wakeup.wait_until(sleep, stop, deadline, [] { return false; });  // request_stop будит сразу
            }
            if (!stop.stop_requested()) onTimeout(weak, seq);
        });
}

void Server::retireTimerLocked(RoomEntry& entry) {
    if (!entry.timer.joinable()) return;
    entry.timer.request_stop();
    retired_.push_back(std::move(entry.timer));
}

void Server::onTimeout(const std::weak_ptr<RoomEntry>& weak, std::uint64_t seq) {
    std::lock_guard lock(mutex_);
    if (stopping_) return;
    const auto entry = weak.lock();
    // Пока поток ждал мьютекс, игрок мог успеть походить.
    if (!entry || !entry->room.awaitingAction() || entry->room.turnSeq() != seq) return;

    try {
        entry->room.timeout();
        syncTimerLocked(entry);
        broadcastLocked(*entry);
    } catch (const std::exception& e) {
        std::cerr << "Ошибка таймера: " << e.what() << '\n';
    }
}

void Server::broadcastLocked(RoomEntry& entry) {
    int leftMs = 0;
    if (entry.room.awaitingAction()) {
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(
            entry.deadline - std::chrono::steady_clock::now());
        leftMs = static_cast<int>(std::max<long long>(0, left.count()));
    }
    for (const auto& [id, conn] : entry.connections) {
        StateView view = entry.room.viewFor(id);
        view.turnTimeLeftMs  = leftMs;
        view.turnTimeTotalMs = static_cast<int>(std::chrono::milliseconds(turnTime_).count());
        conn->send_text(protocol::state(view));
    }
}

void Server::sweepRoomsLocked() {
    const auto now = std::chrono::steady_clock::now();
    std::erase_if(rooms_, [&](auto& item) {
        RoomEntry& entry = *item.second;
        const bool stale = entry.connections.empty() && entry.emptySince
                           && now - *entry.emptySince > kEmptyRoomTtl;
        if (stale) retireTimerLocked(entry);
        return stale;
    });
}

std::string Server::freeCodeLocked() {
    std::uniform_int_distribution<int> digits(0, 9999);
    std::string code;
    do {
        code = std::format("{:04}", digits(rng_));
    } while (rooms_.contains(code));
    return code;
}

}  // namespace poker
