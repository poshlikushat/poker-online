#pragma once
#include <poker/protocol.hpp>
#include <poker/room.hpp>

#include <crow/websocket.h>

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <stop_token>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace poker {

/**
 * @brief Комнаты, соединения, рассылка состояния и таймеры хода.
 *
 * Правила блокировок:
 *  1. Один мьютекс mutex_ защищает всё изменяемое состояние: комнаты (вместе с Room и Game),
 *     соединения, таймеры. Публичные методы и обработчик таймера берут его в самом начале.
 *  2. Методы с суффиксом Locked вызываются только при захваченном mutex_.
 *  3. send_text вызывается только под mutex_, а onClose убирает соединение под тем же
 *     мьютексом, поэтому указатель на соединение не может оказаться висячим.
 *     Сама отправка в Crow асинхронная и поток не блокирует.
 *  4. std::jthread нельзя присоединять (join) под mutex_: поток таймера может ждать этот же
 *     мьютекс. Отменённые потоки складываются в retired_ и разрушаются после разблокировки
 *     и только из потоков Crow, поэтому поток таймера никогда не присоединяет сам себя.
 */
class Server {
public:
    using Connection = crow::websocket::connection;

    explicit Server(std::chrono::seconds turnTime) : turnTime_(turnTime) {}
    ~Server() { shutdown(); }

    Server(const Server&) = delete;
    Server& operator=(const Server&) = delete;

    /** @brief Обрабатывает одно сообщение клиента. Исключения наружу не выходят. */
    void onMessage(Connection& conn, const std::string& text, bool binary);

    /** @brief Соединение закрыто. */
    void onClose(Connection& conn);

    /** @brief Останавливает все таймеры и забывает соединения. Повторный вызов безопасен. */
    void shutdown();

private:
    struct RoomEntry {
        explicit RoomEntry(const std::string& code) : room(code) {}

        Room room;
        std::map<int, Connection*> connections;   ///< id игрока -> живое соединение
        std::jthread  timer;                      ///< Таймер текущего решения
        std::uint64_t timerSeq = 0;
        std::chrono::steady_clock::time_point deadline{};
        std::optional<std::chrono::steady_clock::time_point> emptySince;
    };

    struct Session {
        std::shared_ptr<RoomEntry> entry;
        int playerId = 0;
    };

    void handleLocked(Connection& conn, const protocol::Command& cmd);
    void enterLocked(Connection& conn, const std::shared_ptr<RoomEntry>& entry, const protocol::Command& cmd);
    void syncTimerLocked(const std::shared_ptr<RoomEntry>& entry);
    void retireTimerLocked(RoomEntry& entry);
    void broadcastLocked(RoomEntry& entry);
    void sweepRoomsLocked();
    std::string freeCodeLocked();

    void onTimeout(const std::weak_ptr<RoomEntry>& weak, std::uint64_t seq);

    const std::chrono::seconds turnTime_;

    std::mutex mutex_;
    std::map<std::string, std::shared_ptr<RoomEntry>> rooms_;   ///< Код комнаты -> комната
    std::unordered_map<Connection*, Session> sessions_;
    std::vector<std::jthread> retired_;                          ///< Отменённые таймеры
    std::mt19937 rng_{std::random_device{}()};
    bool stopping_ = false;
};

}  // namespace poker
