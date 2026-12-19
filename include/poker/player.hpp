#pragma once
#include <vector>
#include <poker/card.hpp>

namespace poker {

/**
 * @brief Игрок за покерным столом.
 *
 * Хранит только собственное состояние: стек, ставку в текущем круге,
 * карты на руках и флаги хода. Банк, очерёдность и правила допустимости
 * ходов живут в Game, сюда они не попадают.
 *
 * Инварианты: stack >= 0, bet >= 0, на руках не больше двух карт.
 */
class Player {
    int  id_;                    ///< Стабильный идентификатор, его выдаёт сервер
    int  stack_;                 ///< Фишки, не внесённые в банк
    int  bet_    = 0;            ///< Внесено в текущем круге торгов (сбрасывается между улицами)
    bool folded_ = false;        ///< Сбросил карты в этой раздаче
    bool acted_  = false;        ///< Ходил ли в текущем круге; нужен, чтобы большой блайнд мог ответить на префлопе
    std::vector<Card> holeCards_;///< Карты на руках (видит только сам игрок)

public:
    /**
     * @param id    Уникальный идентификатор игрока.
     * @param stack Начальный стек.
     * @throws PokerError(InvalidAmount) если stack < 0.
     */
    Player(int id, int stack);

    /**
     * @brief Списывает фишки в ставку.
     *
     * Если фишек не хватает, списывает весь остаток: так колл на остаток
     * и all-in получаются без отдельной логики.
     *
     * @param amount Сколько нужно заплатить, не отрицательное.
     * @return Сколько реально списано (<= amount).
     * @throws PokerError(InvalidAmount) если amount < 0.
     */
    int pay(int amount);

    /**
     * @brief Начисляет выигрыш в стек.
     * @throws PokerError(InvalidAmount) если amount < 0.
     */
    void win(int amount);

    /** @brief Сбрасывает карты. Игрок остаётся за столом, но в раздаче больше не участвует. */
    void fold();

    /**
     * @brief Выдаёт игроку карту.
     * @throws PokerError(HandFull) если у него уже две карты.
     */
    void giveCard(const Card& card);

    /** @brief Отмечает, что игрок сделал ход в текущем круге. */
    void markActed();

    /** @brief Сброс между улицами: обнуляет bet и acted. Карты и fold не трогает. */
    void resetForNewStreet();

    /** @brief Полный сброс перед новой раздачей: карты, fold, bet, acted. Стек сохраняется. */
    void resetForNewHand();

    /** @return true, если не сбросил карты и у него есть фишки для хода. */
    bool canAct() const;

    /** @return true, если остался в раздаче, но фишек не осталось. */
    bool isAllin() const;

    /** @return true, если не сбросил карты (включая тех, кто в all-in). */
    bool inHand() const;

    bool isFolded() const;
    bool hasActed() const;

    int getId() const;
    int getStack() const;
    int getBet() const;
    const std::vector<Card>& getHoleCards() const;
};

}  // namespace poker