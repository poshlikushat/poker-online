#include <poker/evaluator.hpp>

#include <gtest/gtest.h>

#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace poker;

namespace {

/// "Ah Kd 2c" -> вектор карт.
std::vector<Card> hand(const std::string& text) {
    std::istringstream in(text);
    std::vector<Card> cards;
    for (std::string c; in >> c;)
        cards.emplace_back(static_cast<int>(kRanks.find(c[0])), c[1]);
    return cards;
}

}  // namespace

TEST(Evaluator, RoyalFlushIsBest) {
    EXPECT_EQ(evaluate(hand("Ah Kh Qh Jh Th")), 1);
}

TEST(Evaluator, CategoriesAreOrdered) {
    // От сильнейшей комбинации к слабейшей: числа должны строго расти.
    const std::vector<std::string> hands{
        "Ah Kh Qh Jh Th",  // роял-флеш
        "9s 8s 7s 6s 5s",  // стрит-флеш
        "9c 9d 9h 9s 2c",  // каре
        "Kc Kd Kh 2s 2c",  // фулл-хаус
        "Ac Jc 8c 4c 2c",  // флеш
        "9c 8d 7h 6s 5c",  // стрит
        "7c 7d 7h Ks 2c",  // тройка
        "Jc Jd 4h 4s 2c",  // две пары
        "Tc Td 8h 4s 2c",  // пара
        "Ac Jd 8h 4s 2c",  // старшая карта
    };
    for (std::size_t i = 1; i < hands.size(); ++i)
        EXPECT_LT(evaluate(hand(hands[i - 1])), evaluate(hand(hands[i]))) << hands[i - 1] << " / " << hands[i];
}

TEST(Evaluator, PicksBestFiveOfSeven) {
    EXPECT_EQ(evaluate(hand("2c 3d Ah Kh Qh Jh Th")), 1);
    EXPECT_EQ(evaluate(hand("2c Ah Kh Qh Jh Th")), 1);
}

TEST(Evaluator, SuitsDoNotBreakTies) {
    EXPECT_EQ(evaluate(hand("Ac Kc 9d 7h 3s")), evaluate(hand("Ad Kh 9s 7c 3d")));
}

TEST(Evaluator, WrongCardCountThrows) {
    EXPECT_THROW(evaluate(hand("Ac Kc")), std::invalid_argument);
}
