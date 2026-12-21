#include <poker/deck.hpp>
#include <poker/errors.hpp>

#include <gtest/gtest.h>

#include <set>
#include <string>

using namespace poker;

namespace {

std::set<std::string> drain(Deck& deck) {
    std::set<std::string> cards;
    while (deck.size() > 0) cards.insert(deck.deal().str());
    return cards;
}

}  // namespace

TEST(Deck, Has52UniqueCards) {
    Deck deck;
    EXPECT_EQ(deck.size(), 52u);
    EXPECT_EQ(drain(deck).size(), 52u);
}

TEST(Deck, ShuffleKeepsAllCards) {
    Deck deck;
    deck.shuffle();
    EXPECT_EQ(deck.size(), 52u);
    EXPECT_EQ(drain(deck).size(), 52u);
}

TEST(Deck, DealRemovesCard) {
    Deck deck;
    deck.shuffle();
    const Card first = deck.deal();
    EXPECT_EQ(deck.size(), 51u);
    EXPECT_FALSE(drain(deck).contains(first.str()));
}

TEST(Deck, DealFromEmptyThrows) {
    Deck deck;
    drain(deck);
    try {
        deck.deal();
        FAIL() << "ожидалось исключение";
    } catch (const PokerError& e) {
        EXPECT_EQ(e.code(), ErrorCode::DeckEmpty);
    }
}
