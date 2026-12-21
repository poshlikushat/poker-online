#pragma once
#include <poker/card.hpp>
#include <poker/deck.hpp>
#include <poker/player.hpp>
#include <random>
#include <vector>

namespace poker {

/** @brief Этап раздачи. Число общих карт на столе: префлоп 0, флоп 3, тёрн 4, ривер 5. */
enum class Street { Waiting, Preflop, Flop, Turn, River, Showdown };

/** @brief Действие игрока. */
enum class ActionType { Fold, Check, Call, Raise, AllIn };

/** @brief Результат попытки хода. При любом значении кроме Ok состояние стола не меняется. */
enum class ActionResult {
    Ok,
    HandNotActive,   ///< Раздача не идёт
    UnknownPlayer,   ///< Игрока с таким id нет за столом
    NotYourTurn,     ///< Сейчас ходит другой игрок
    CannotCheck,     ///< Check невозможен: есть ставка, которую надо уравнять
    NothingToCall,   ///< Call невозможен: уравнивать нечего (используй Check)
    RaiseTooSmall,   ///< Рейз меньше большого блайнда
    NotEnoughChips,  ///< На такой рейз не хватает фишек (используй AllIn)
};

/**
 * @brief Движок одной покерной партии (Texas Hold'em) без сети.
 *
 * Хранит состояние стола: игроков, колоду, общие карты, банк, текущую ставку,
 * этап и очередь хода. Ничего не знает про WebSocket и JSON.
 *
 * Упрощения: без сайд-потов (банк целиком уходит победителю), минимальный рейз
 * равен большому блайнду, блайнды считаются по общей формуле даже для двух игроков.
 *
 * Игроки хранятся в векторе, поэтому добавлять и убирать их можно только между
 * раздачами: иначе индексы дилера и текущего игрока станут неверными.
 */
class Game {
public:
    static constexpr int kSmallBlind = 10;
    static constexpr int kBigBlind   = 20;
    static constexpr int kStartStack = 1000;
    static constexpr int kMinPlayers = 2;
    static constexpr int kMaxPlayers = 4;

    /**
     * @brief Сажает игрока за стол.
     * @throws PokerError(HandInProgress)  если идёт раздача.
     * @throws PokerError(TableFull)       если мест нет.
     * @throws PokerError(DuplicatePlayer) если такой id уже есть.
     */
    void addPlayer(int id, int stack = kStartStack);

    /**
     * @brief Начинает новую раздачу: убирает игроков без фишек, двигает дилера
     *        (в первый раз выбирает случайно), тасует колоду, раздаёт карты, ставит блайнды.
     * @throws PokerError(HandInProgress)   если предыдущая раздача не закончена.
     * @throws PokerError(NotEnoughPlayers) если игроков с фишками меньше двух.
     */
    void startHand();

    /**
     * @brief Применяет ход игрока.
     *
     * Все проверки выполняются до изменений, так что отклонённый ход состояние не портит.
     *
     * @param playerId Кто ходит.
     * @param action   Действие.
     * @param raiseBy  Только для Raise: сколько добавить сверх уравнивания (>= kBigBlind).
     * @return Ok или причина отказа.
     */
    ActionResult apply(int playerId, ActionType action, int raiseBy = 0);

    /**
     * @brief Сбрасывает карты игрока вне очереди (отключение от сервера).
     *
     * Если сейчас ход этого игрока, это обычный Fold. Иначе игрок помечается сбросившим,
     * очередь хода не меняется; если в раздаче остался один игрок, он забирает банк.
     * Игрок в all-in решений больше не принимает и остаётся в раздаче.
     *
     * @return Ok (в том числе когда делать нечего), HandNotActive или UnknownPlayer.
     */
    ActionResult forceFold(int playerId);

    /** @return true, пока идут торги (с префлопа до ривера). */
    bool handActive() const;

    /** @return true, если раздача завершена и победители определены. */
    bool handFinished() const { return street_ == Street::Showdown; }

    Street street() const { return street_; }
    int    pot() const { return pot_; }

    /** @return Наибольшая ставка в текущем круге: столько нужно внести, чтобы остаться в игре. */
    int currentBet() const { return currentBet_; }

    /** @return id игрока, чей ход, или -1, если раздача не идёт. */
    int currentPlayerId() const;

    /** @return Сколько фишек игроку надо доплатить для колла (0, если игрока нет или раздача не идёт). */
    int toCall(int playerId) const;

    const std::vector<Card>&   board() const { return board_; }
    const std::vector<Player>& players() const { return players_; }

    /** @return id победителей последней раздачи (несколько при ничьей). */
    const std::vector<int>& winners() const { return winners_; }

    /** @return true, если раздача дошла до вскрытия карт; false, если все сбросили. */
    bool reachedShowdown() const { return showdownReached_; }

    /** @return Индекс дилера в players(). */
    int dealerIndex() const { return dealer_; }

private:
    int  playerCount() const { return static_cast<int>(players_.size()); }
    int  indexOf(int playerId) const;
    int  countInHand() const;
    int  countCanAct() const;
    bool needsAction(const Player& p) const;
    int  nextNeedingAction(int from) const;

    void advanceTurn();
    void endStreet();
    void showdown();
    void finishByFold();
    void award(const std::vector<int>& winnerIdx);

    std::vector<Player> players_;
    std::vector<Card>   board_;
    std::vector<int>    winners_;
    Deck         deck_;
    std::mt19937 rng_{std::random_device{}()};
    Street street_          = Street::Waiting;
    int    pot_             = 0;
    int    currentBet_      = 0;
    int    dealer_          = 0;
    int    current_         = 0;      ///< Индекс игрока, чей ход
    bool   dealerChosen_    = false;
    bool   showdownReached_ = false;
};

}  // namespace poker