#include <poker/player.hpp>
#include <poker/errors.hpp>
#include <iostream>

int main() {

    poker::Player p(1, 100);
    p.markActed();
    p.resetForNewStreet();
    std::cout << p.hasActed() << "\n";                        // 0
    std::cout << p.pay(150) << " " << p.getStack() << "\n";   // 100 0
    std::cout << p.isAllin() << p.canAct() << "\n";           // 10

    try {
        p.pay(-5);
    } catch (const poker::PokerError& e) {
        std::cout << (e.code() == poker::ErrorCode::InvalidAmount) << " " << e.what() << "\n";  // 1 ...
    }
}