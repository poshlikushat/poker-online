#include <algorithm>
#include <poker/errors.hpp>
#include <poker/player.hpp>

namespace poker {

Player::Player(int id, int stack) : id_(id), stack_(stack) {
    if (stack < 0)
        throw PokerError(ErrorCode::InvalidAmount, "стек не может быть отрицательным");
    holeCards_.reserve(2);
}

int Player::pay(int amount) {
    if (amount < 0)
        throw PokerError(ErrorCode::InvalidAmount, "нельзя заплатить отрицательную сумму");
    int paid = std::min(amount, stack_);
    stack_ -= paid;
    bet_   += paid;
    return paid;
}

void Player::win(int amount) {
    if (amount < 0)
        throw PokerError(ErrorCode::InvalidAmount, "выигрыш не может быть отрицательным");
    stack_ += amount;
}

void Player::fold() { folded_ = true; }

void Player::giveCard(const Card& card) {
    if (holeCards_.size() >= 2)
        throw PokerError(ErrorCode::HandFull, "у игрока уже две карты");
    holeCards_.push_back(card);
}

void Player::markActed() { acted_ = true; }

void Player::resetForNewStreet() {
    bet_   = 0;
    acted_ = false;
}

void Player::resetForNewHand() {
    resetForNewStreet();
    holeCards_.clear();
    folded_ = false;
}

bool Player::canAct()    const { return !folded_ && stack_ > 0; }
bool Player::isAllin()   const { return !folded_ && stack_ == 0; }
bool Player::inHand()    const { return !folded_; }
bool Player::isFolded()  const { return folded_; }
bool Player::hasActed()  const { return acted_; }

int Player::getId()    const { return id_; }
int Player::getStack() const { return stack_; }
int Player::getBet()   const { return bet_; }
const std::vector<Card>& Player::getHoleCards() const { return holeCards_; }

}  // namespace poker