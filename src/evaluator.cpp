#include <poker/evaluator.hpp>
#include <phevaluator/phevaluator.h>
#include <stdexcept>

namespace poker {

int evaluate(const std::vector<Card>& cards) {
    std::vector<phevaluator::Card> c;
    for (const auto& card : cards) c.emplace_back(card.str());   // "9c" -> их Card

    switch (c.size()) {
        case 5: return phevaluator::EvaluateCards(c[0], c[1], c[2], c[3], c[4]).value();
        case 6: return phevaluator::EvaluateCards(c[0], c[1], c[2], c[3], c[4], c[5]).value();
        case 7: return phevaluator::EvaluateCards(c[0], c[1], c[2], c[3], c[4], c[5], c[6]).value();
        default: throw std::invalid_argument("нужно 5, 6 или 7 карт");
    }
}

}  // namespace poker