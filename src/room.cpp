#include <poker/room.hpp>
#include <poker/evaluator.hpp>

#include <algorithm>
#include <format>
#include <random>
#include <utility>

namespace poker {
namespace {

/// Убирает управляющие символы и пробелы по краям, обрезает до kMaxNameLength символов UTF-8.
std::string cleanName(std::string_view raw) {
    std::string out;
    std::size_t length = 0;
    for (char ch : raw) {
        auto byte = static_cast<unsigned char>(ch);
        if (byte < 0x20 || byte == 0x7f) continue;
        if (out.empty() && ch == ' ') continue;
        if ((byte & 0xC0) != 0x80) {             // начало нового символа UTF-8
            if (length == Room::kMaxNameLength) break;
            ++length;
        }
        out += ch;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

std::string makeToken() {
    std::random_device rd;
    return std::format("{:08x}{:08x}{:08x}{:08x}", rd(), rd(), rd(), rd());
}

/// Название комбинации по числу из evaluate (границы категорий PokerHandEvaluator).
std::string comboName(int score) {
    if (score == 1)    return "Роял-флеш";
    if (score <= 10)   return "Стрит-флеш";
    if (score <= 166)  return "Каре";
    if (score <= 322)  return "Фулл-хаус";
    if (score <= 1599) return "Флеш";
    if (score <= 1609) return "Стрит";
    if (score <= 2467) return "Тройка";
    if (score <= 3325) return "Две пары";
    if (score <= 6185) return "Пара";
    return "Старшая карта";
}

std::string streetName(Street s) {
    switch (s) {
    case Street::Waiting:  return "waiting";
    case Street::Preflop:  return "preflop";
    case Street::Flop:     return "flop";
    case Street::Turn:     return "turn";
    case Street::River:    return "river";
    case Street::Showdown: return "showdown";
    }
    return "waiting";
}

std::string actionError(ActionResult r) {
    switch (r) {
    case ActionResult::Ok:             return {};
    case ActionResult::HandNotActive:  return "Раздача не идёт";
    case ActionResult::UnknownPlayer:  return "Вы не участвуете в этой раздаче";
    case ActionResult::NotYourTurn:    return "Сейчас не ваш ход";
    case ActionResult::CannotCheck:    return "Нельзя сделать чек: нужно уравнять ставку";
    case ActionResult::NothingToCall:  return "Уравнивать нечего, сделайте чек";
    case ActionResult::RaiseTooSmall:  return std::format("Минимальный рейз: {}", Game::kBigBlind);
    case ActionResult::NotEnoughChips: return "Не хватает фишек для такого рейза, используйте ва-банк";
    }
    return "Недопустимый ход";
}

}  // namespace

JoinResult Room::join(std::string_view rawName, std::string_view token) {
    const std::string name = cleanName(rawName);

    for (auto& m : members_) {
        const bool byToken = !token.empty() && m.token == token;
        const bool byName  = !name.empty() && m.name == name;
        if (!byToken && !byName) continue;
        if (!byToken && m.connected)
            return {.error = "Это имя уже занято в комнате"};
        JoinResult result{.id = m.id, .name = m.name, .token = m.token, .takeover = m.connected};
        m.connected = true;
        return result;
    }

    if (members_.size() >= static_cast<std::size_t>(Game::kMaxPlayers)) {
        // Освобождаем место того, кто ушёл, так и не сыграв ни одной раздачи.
        auto ghost = std::ranges::find_if(members_, [](const Member& m) { return !m.connected && !m.seated; });
        if (ghost == members_.end()) return {.error = "В комнате нет мест"};
        members_.erase(ghost);
    }

    Member m;
    m.id    = nextId_++;
    m.name  = name.empty() ? std::format("Игрок {}", m.id) : name;
    // Имя по умолчанию не должно совпасть с тем, что кто-то ввёл вручную.
    for (int n = m.id; std::ranges::any_of(members_, [&](const Member& o) { return o.name == m.name; });)
        m.name = std::format("Игрок {}", ++n);
    m.token = makeToken();
    members_.push_back(m);
    return {.id = m.id, .name = m.name, .token = m.token};
}

void Room::disconnect(int id) {
    Member* m = find(id);
    if (!m) return;
    m->connected = false;
    if (!game_.handActive() || !seat(id)) return;

    const bool wasTurn = game_.currentPlayerId() == id;
    game_.forceFold(id);
    if (wasTurn || !game_.handActive()) ++turnSeq_;
    captureResult();
}

std::string Room::start(int id) {
    if (!find(id)) return "Вы не в комнате";
    if (game_.handActive()) return "Раздача уже идёт";
    if (!canStart()) return "Нужно минимум два игрока с фишками в сети";

    for (auto& m : members_) {
        if (m.seated || !m.connected) continue;
        game_.addPlayer(m.id);
        m.seated = true;
    }
    winners_.clear();
    game_.startHand();
    // Отключившиеся получают карты и платят блайнды, но сразу сбрасывают.
    for (const auto& m : members_)
        if (!m.connected) game_.forceFold(m.id);
    ++turnSeq_;
    captureResult();
    return {};
}

std::string Room::act(int id, ActionType action, int amount) {
    const ActionResult r = game_.apply(id, action, amount);
    if (r != ActionResult::Ok) return actionError(r);
    ++turnSeq_;
    captureResult();
    return {};
}

void Room::timeout() {
    const int id = game_.currentPlayerId();
    if (id < 0) return;
    act(id, game_.toCall(id) == 0 ? ActionType::Check : ActionType::Fold);
}

StateView Room::viewFor(int viewerId) const {
    StateView v;
    v.room       = code_;
    v.you        = viewerId;
    v.street     = streetName(game_.street());
    v.handActive = game_.handActive();
    v.canStart   = !v.handActive && canStart();
    for (const auto& c : game_.board()) v.board.push_back(c.str());
    v.pot           = game_.pot();
    v.currentBet    = game_.currentBet();
    v.toCall        = game_.toCall(viewerId);
    v.currentPlayer = game_.currentPlayerId();
    if (game_.street() != Street::Waiting)
        v.dealer = game_.players()[static_cast<std::size_t>(game_.dealerIndex())].getId();
    v.winners = winners_;

    for (const auto& m : members_) {
        PlayerView p;
        p.id        = m.id;
        p.name      = m.name;
        p.connected = m.connected;
        p.stack     = stackOf(m);
        p.eliminated = m.seated && p.stack == 0 && !v.handActive;
        if (const Player* s = seat(m.id)) {
            p.bet      = v.handActive ? s->getBet() : 0;
            p.folded   = s->isFolded();
            p.allIn    = v.handActive && s->isAllin();
            p.hasCards = !s->isFolded() && !s->getHoleCards().empty();
            if (m.id == viewerId)
                for (const auto& c : s->getHoleCards()) p.cards.push_back(c.str());
        }
        v.players.push_back(std::move(p));
    }
    return v;
}

Member* Room::find(int id) {
    auto it = std::ranges::find(members_, id, &Member::id);
    return it == members_.end() ? nullptr : &*it;
}

const Member* Room::find(int id) const {
    auto it = std::ranges::find(members_, id, &Member::id);
    return it == members_.end() ? nullptr : &*it;
}

const Player* Room::seat(int id) const {
    auto it = std::ranges::find(game_.players(), id, &Player::getId);
    return it == game_.players().end() ? nullptr : &*it;
}

// Ещё не сидевший получит стартовый стек; сидевший и убранный из Game проиграл всё.
int Room::stackOf(const Member& m) const {
    if (!m.seated) return Game::kStartStack;
    const Player* s = seat(m.id);
    return s ? s->getStack() : 0;
}

bool Room::canStart() const {
    return std::ranges::count_if(members_, [this](const Member& m) {
        return m.connected && stackOf(m) > 0;
    }) >= Game::kMinPlayers;
}

// Суммы повторяют Game::award: поровну, остаток первому победителю.
void Room::captureResult() {
    if (!game_.handFinished() || !winners_.empty() || game_.winners().empty()) return;

    const int count = static_cast<int>(game_.winners().size());
    const int share = game_.pot() / count;
    int rest = game_.pot() - share * count;

    for (int id : game_.winners()) {
        WinnerView w{.id = id, .amount = share + rest};
        rest = 0;
        if (const Member* m = find(id)) w.name = m->name;
        if (game_.reachedShowdown()) {
            if (const Player* s = seat(id)) {
                std::vector<Card> cards = s->getHoleCards();
                cards.insert(cards.end(), game_.board().begin(), game_.board().end());
                w.combo = comboName(evaluate(cards));
            }
        }
        winners_.push_back(std::move(w));
    }
}

}  // namespace poker
