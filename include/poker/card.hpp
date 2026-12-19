#pragma once
#include <string>
#include <string_view>

namespace poker {

/// Порядок рангов от младшего к старшему. Индекс в строке и есть числовой ранг карты (0 = двойка, 12 = туз).
inline constexpr std::string_view kRanks = "23456789TJQKA";

/// Масти: c = трефы, d = бубны, h = червы, s = пики.
inline constexpr std::string_view kSuits = "cdhs";

/**
 * @brief Игральная карта. Неизменяемое значение: ранг и масть.
 *
 * Строковая запись вида "9c" или "Ah" (ранг + масть, латиницей) используется
 * в JSON-протоколе, в именах SVG-карт на клиенте и при передаче в PokerHandEvaluator.
 *
 * Инварианты: 0 <= rank < kRanks.size(), suit входит в kSuits.
 * @note Конструктор их не проверяет: карты создаёт только Deck, и он выдаёт корректные значения.
 */

class Card {
    int  rank_;   ///< Числовой ранг: индекс в kRanks
    char suit_;   ///< Масть: один из символов kSuits

public:
    /**
     * @param rank Числовой ранг (0 = двойка ... 12 = туз).
     * @param suit Масть: 'c', 'd', 'h' или 's'.
     */
    Card(int rank, char suit) : rank_(rank), suit_(suit) {}

    int  rank() const { return rank_; }
    char suit() const { return suit_; }

    /**
     * @brief Строковая запись карты.
     * @return Две буквы: ранг и масть, например "9c", "Ah", "Td".
     */
    std::string str() const { return std::string{kRanks[rank_], suit_}; }
};

}  // namespace poker