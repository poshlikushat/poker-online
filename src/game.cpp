#include <poker/game.hpp>

#include <algorithm>
#include <climits>
#include <poker/errors.hpp>
#include <poker/evaluator.hpp>

namespace poker {

// ---------- публичные методы ----------

void Game::addPlayer(int id, int stack) {
    if (handActive())
        throw PokerError(ErrorCode::HandInProgress, "нельзя садиться за стол посреди раздачи");
    if (playerCount() >= kMaxPlayers)
        throw PokerError(ErrorCode::TableFull, "за столом нет мест");
    if (indexOf(id) >= 0)
        throw PokerError(ErrorCode::DuplicatePlayer, "игрок с таким id уже за столом");
    players_.emplace_back(id, stack);
}

void Game::startHand() {
    if (handActive())
        throw PokerError(ErrorCode::HandInProgress, "предыдущая раздача ещё не закончена");

    int withChips = static_cast<int>(std::count_if(
        players_.begin(), players_.end(), [](const Player& p) { return p.getStack() > 0; }));
    if (withChips < kMinPlayers)
        throw PokerError(ErrorCode::NotEnoughPlayers, "нужно минимум два игрока с фишками");

    // Убираем выбывших. Индекс дилера сдвигаем на число убранных перед ним,
    // иначе он начнёт указывать на другого игрока.
    int removedBefore = 0;
    for (int i = 0; i < dealer_ && i < playerCount(); ++i)
        if (players_[i].getStack() == 0) ++removedBefore;
    std::erase_if(players_, [](const Player& p) { return p.getStack() == 0; });
    int n = playerCount();

    if (!dealerChosen_) {
        dealer_ = static_cast<int>(rng_() % static_cast<unsigned>(n));
        dealerChosen_ = true;
    } else {
        dealer_ = (dealer_ - removedBefore + 1) % n;
    }

    deck_ = Deck();
    deck_.shuffle();
    board_.clear();
    winners_.clear();
    pot_ = 0;
    currentBet_ = 0;
    showdownReached_ = false;
    for (auto& p : players_) p.resetForNewHand();

    for (int round = 0; round < 2; ++round)
        for (auto& p : players_) p.giveCard(deck_.deal());

    // Блайнды: малый слева от дилера, большой следом. Блайнд не считается ходом (acted остаётся false),
    // поэтому большой блайнд ещё получит возможность ответить на префлопе.
    int sb = (dealer_ + 1) % n;
    int bb = (dealer_ + 2) % n;
    pot_ += players_[sb].pay(kSmallBlind);
    pot_ += players_[bb].pay(kBigBlind);
    for (const auto& p : players_) currentBet_ = std::max(currentBet_, p.getBet());

    street_ = Street::Preflop;
    int first = nextNeedingAction(bb);
    if (first < 0) {
        endStreet();      // все в all-in уже на блайндах: доигрываем до конца
    } else {
        current_ = first;
    }
}

ActionResult Game::apply(int playerId, ActionType action, int raiseBy) {
    if (!handActive()) return ActionResult::HandNotActive;
    int idx = indexOf(playerId);
    if (idx < 0) return ActionResult::UnknownPlayer;
    if (idx != current_) return ActionResult::NotYourTurn;

    Player& p = players_[idx];
    int need = currentBet_ - p.getBet();   // сколько доплатить для колла

    // Сначала только проверки, чтобы отклонённый ход ничего не менял.
    switch (action) {
    case ActionType::Fold:
        break;
    case ActionType::Check:
        if (need != 0) return ActionResult::CannotCheck;
        break;
    case ActionType::Call:
        if (need <= 0) return ActionResult::NothingToCall;
        break;
    case ActionType::Raise:
        if (raiseBy < kBigBlind) return ActionResult::RaiseTooSmall;
        if (need + raiseBy > p.getStack()) return ActionResult::NotEnoughChips;
        break;
    case ActionType::AllIn:
        break;
    }

    // Применяем.
    switch (action) {
    case ActionType::Fold:
        p.fold();
        break;
    case ActionType::Check:
        break;
    case ActionType::Call:
        pot_ += p.pay(need);       // при нехватке фишек pay спишет остаток: это колл на остаток
        break;
    case ActionType::Raise:
        pot_ += p.pay(need + raiseBy);
        currentBet_ = p.getBet();
        break;
    case ActionType::AllIn:
        pot_ += p.pay(p.getStack());
        currentBet_ = std::max(currentBet_, p.getBet());
        break;
    }
    // После рейза остальные снова обязаны ответить: это следует из needsAction
    // (их bet стал меньше currentBet_), отдельно сбрасывать acted не нужно.
    p.markActed();
    advanceTurn();
    return ActionResult::Ok;
}

ActionResult Game::forceFold(int playerId) {
    if (!handActive()) return ActionResult::HandNotActive;
    int idx = indexOf(playerId);
    if (idx < 0) return ActionResult::UnknownPlayer;
    if (!players_[idx].canAct()) return ActionResult::Ok;   // уже сбросил или в all-in
    if (idx == current_) return apply(playerId, ActionType::Fold);

    players_[idx].fold();
    if (countInHand() == 1) finishByFold();
    return ActionResult::Ok;
}

bool Game::handActive() const {
    return street_ != Street::Waiting && street_ != Street::Showdown;
}

int Game::currentPlayerId() const {
    return handActive() ? players_[current_].getId() : -1;
}

int Game::toCall(int playerId) const {
    int idx = indexOf(playerId);
    if (idx < 0 || !handActive()) return 0;
    return currentBet_ - players_[idx].getBet();
}

// ---------- вспомогательные ----------

int Game::indexOf(int playerId) const {
    for (int i = 0; i < playerCount(); ++i)
        if (players_[i].getId() == playerId) return i;
    return -1;
}

int Game::countInHand() const {
    return static_cast<int>(std::count_if(
        players_.begin(), players_.end(), [](const Player& p) { return p.inHand(); }));
}

int Game::countCanAct() const {
    return static_cast<int>(std::count_if(
        players_.begin(), players_.end(), [](const Player& p) { return p.canAct(); }));
}

// Игрок должен ходить, если он может ходить и либо ещё не ходил в этом круге,
// либо не уравнял ставку. Условие «не ходил» нужно для большого блайнда на префлопе.
bool Game::needsAction(const Player& p) const {
    return p.canAct() && (!p.hasActed() || p.getBet() < currentBet_);
}

int Game::nextNeedingAction(int from) const {
    int n = playerCount();
    for (int k = 1; k <= n; ++k) {
        int idx = (from + k) % n;
        if (needsAction(players_[idx])) return idx;
    }
    return -1;
}

void Game::advanceTurn() {
    if (countInHand() == 1) {
        finishByFold();
        return;
    }
    int next = nextNeedingAction(current_);
    if (next < 0) {
        endStreet();
        return;
    }
    current_ = next;
}

// Закрывает круг торгов и открывает карты. Если торговаться больше некому
// (все в all-in, кроме не более одного), сразу доигрывает до ривера и вскрытия.
void Game::endStreet() {
    while (true) {
        if (street_ == Street::River) {
            showdown();
            return;
        }
        for (auto& p : players_) p.resetForNewStreet();
        currentBet_ = 0;

        int cards = 1;
        if (street_ == Street::Preflop) { street_ = Street::Flop; cards = 3; }
        else if (street_ == Street::Flop) { street_ = Street::Turn; }
        else { street_ = Street::River; }
        for (int i = 0; i < cards; ++i) board_.push_back(deck_.deal());

        if (countCanAct() >= 2) {
            current_ = nextNeedingAction(dealer_);   // первый живой слева от дилера
            return;
        }
    }
}

void Game::showdown() {
    street_ = Street::Showdown;
    showdownReached_ = true;

    int best = INT_MAX;                  // меньше значит сильнее
    std::vector<int> winnerIdx;
    for (int i = 0; i < playerCount(); ++i) {
        if (!players_[i].inHand()) continue;
        std::vector<Card> cards = players_[i].getHoleCards();
        cards.insert(cards.end(), board_.begin(), board_.end());
        int score = evaluate(cards);
        if (score < best) {
            best = score;
            winnerIdx = {i};
        } else if (score == best) {
            winnerIdx.push_back(i);
        }
    }
    award(winnerIdx);
}

void Game::finishByFold() {
    street_ = Street::Showdown;
    showdownReached_ = false;
    for (int i = 0; i < playerCount(); ++i) {
        if (players_[i].inHand()) {
            award({i});
            return;
        }
    }
}

// Без сайд-потов: банк целиком делится между победителями, остаток от деления получает первый.
// pot_ намеренно не обнуляется, чтобы клиент мог показать выигрыш; сбросится в startHand().
void Game::award(const std::vector<int>& winnerIdx) {
    int k     = static_cast<int>(winnerIdx.size());
    int share = pot_ / k;
    int rest  = pot_ - share * k;
    for (int j = 0; j < k; ++j) {
        players_[winnerIdx[j]].win(share + (j == 0 ? rest : 0));
        winners_.push_back(players_[winnerIdx[j]].getId());
    }
}

}  // namespace poker
