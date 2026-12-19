#include <poker/deck.hpp>
#include <poker/errors.hpp>
#include <algorithm>
#include <stdexcept>

namespace poker {

Deck::Deck() : rng_(std::random_device{}()) {
    for (char s : kSuits)
        for (int r = 0; r < static_cast<int>(kRanks.size()); ++r)
            cards_.push_back(Card{r, s});
}

void Deck::shuffle() {
    std::shuffle(cards_.begin(), cards_.end(), rng_);
}

Card Deck::deal() {
    if (cards_.empty()) throw PokerError(ErrorCode::DeckEmpty, "колода пуста");
    Card c = cards_.back();
    cards_.pop_back();
    return c;
}

}  // namespace poker