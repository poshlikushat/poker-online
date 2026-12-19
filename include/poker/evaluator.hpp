#pragma once
#include <poker/card.hpp>
#include <vector>

namespace poker {

/**
 * @brief Оценивает силу покерной руки.
 *
 * Обёртка над библиотекой PokerHandEvaluator: переводит наши Card в формат
 * библиотеки и возвращает число. Для Texas Hold'em сюда передают две карты
 * игрока вместе с общими картами стола; лучшую пятёрку библиотека выбирает сама.
 *
 * @param cards Ровно 5, 6 или 7 карт без повторов.
 * @return Сила руки от 1 до 7462. Чем меньше число, тем рука сильнее
 *         (1 = роял-флеш, 7462 = худшая комбинация). Равные числа означают ничью.
 * @throws std::invalid_argument если карт не 5, 6 и не 7.
 */
int evaluate(const std::vector<Card>& cards);

}  // namespace poker