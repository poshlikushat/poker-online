#pragma once
#include <poker/card.hpp>
#include <random>
#include <vector>

namespace poker {

class Deck {
public:
    Deck();                    // 52 карты
    void shuffle();
    Card deal();               // снимает верхнюю карту
    size_t size() const { return cards_.size(); }

private:
    std::vector<Card> cards_;
    std::mt19937 rng_;
};

}  // namespace poker