#pragma once
#include <vector>
#include <poker/player.hpp>
#include <poker/deck.hpp>

namespace poker {

class Game {
    std::vector<Player> players_;
    Deck deck_;
    std::vector<Card> board_
    int pot_;
    int currentBet_;
    Street street_;
    int dealer_;
    int current_;
    std::vector<int> winners_;
public:
    void addPlayer(int id, int stack);
    void startHand();
    ActionResult apply(int playerId, Action action, int amount);
    

}

}