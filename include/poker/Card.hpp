#pragma once
#include <string>
#include <string_view>

namespace poker {
    
    inline constexpr std::string_view kRanks = "23456789TJQKA";
    inline constexpr std::string_view kSuits = "cdhs";

    class Card {
        int rank_;
        char suit_;

    public:
        Card(int rank, char suit) : rank_(rank), suit_(suit) {}

        int rank() const { return rank_; }
        char suit() const { return suit_; }

        std::string str() const { return std::string{ kRanks[rank_], suit_}; }
    };

}
