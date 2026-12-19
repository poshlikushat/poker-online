#pragma once
#include <poker/card.hpp>
#include <random>
#include <vector>

namespace poker {

/**
 * @brief Колода из 52 карт.
 *
 * Порядок карт знает только сервер: клиентам он не передаётся ни в каком виде.
 * Для каждой раздачи создаётся новая колода (или новая перетасовка), так что
 * карты из прошлой раздачи в игру не возвращаются.
 */
class Deck {
public:
    /**
     * @brief Создаёт полную колоду из 52 карт в упорядоченном виде.
     * @note Генератор случайных чисел инициализируется std::random_device.
     * Перед раздачей обязательно вызвать shuffle().
     */
    Deck();

    /** @brief Перемешивает оставшиеся карты. */
    void shuffle();

    /**
     * @brief Снимает верхнюю карту.
     * @return Снятая карта; из колоды она удаляется.
     * @throws PokerError(DeckEmpty) если карт не осталось.
     */
    Card deal();

    /** @return Сколько карт осталось в колоде. */
    size_t size() const { return cards_.size(); }

private:
    std::vector<Card> cards_;   ///< Карты; верх колоды это конец вектора
    std::mt19937      rng_;     ///< Генератор для shuffle()
};

}  // namespace poker