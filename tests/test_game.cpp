#include <poker/errors.hpp>
#include <poker/game.hpp>

#include <gtest/gtest.h>

using namespace poker;

namespace {

int chips(const Game& g) {
    int total = 0;
    for (const auto& p : g.players()) total += p.getStack();
    return total;
}

const Player& player(const Game& g, int id) {
    for (const auto& p : g.players())
        if (p.getId() == id) return p;
    throw std::runtime_error("нет игрока");
}

void checkOrCall(Game& g) {
    int guard = 0;
    while (g.handActive()) {
        const int id = g.currentPlayerId();
        ASSERT_EQ(g.apply(id, g.toCall(id) ? ActionType::Call : ActionType::Check), ActionResult::Ok);
        ASSERT_LT(++guard, 100);
    }
}

void allIn(Game& g) {
    int guard = 0;
    while (g.handActive()) {
        ASSERT_EQ(g.apply(g.currentPlayerId(), ActionType::AllIn), ActionResult::Ok);
        ASSERT_LT(++guard, 20);
    }
}

Game table(int players) {
    Game g;
    for (int id = 1; id <= players; ++id) g.addPlayer(id);
    return g;
}

}  // namespace

TEST(Game, BlindsArePosted) {
    Game g = table(3);
    g.startHand();
    EXPECT_EQ(g.street(), Street::Preflop);
    EXPECT_EQ(g.pot(), 30);
    EXPECT_EQ(g.currentBet(), 20);
    EXPECT_EQ(g.players()[(g.dealerIndex() + 1) % 3].getBet(), 10);
    EXPECT_EQ(g.players()[(g.dealerIndex() + 2) % 3].getBet(), 20);
    for (const auto& p : g.players()) EXPECT_EQ(p.getHoleCards().size(), 2u);
}

TEST(Game, InvalidActionsDoNotChangeState) {
    Game g = table(2);
    EXPECT_EQ(g.apply(1, ActionType::Check), ActionResult::HandNotActive);
    g.startHand();
    const int current = g.currentPlayerId();
    const int other = current == 1 ? 2 : 1;
    EXPECT_EQ(g.apply(99, ActionType::Call), ActionResult::UnknownPlayer);
    EXPECT_EQ(g.apply(other, ActionType::Call), ActionResult::NotYourTurn);
    EXPECT_EQ(g.apply(current, ActionType::Check), ActionResult::CannotCheck);
    EXPECT_EQ(g.apply(current, ActionType::Raise, 19), ActionResult::RaiseTooSmall);
    EXPECT_EQ(g.apply(current, ActionType::Raise, 5000), ActionResult::NotEnoughChips);
    EXPECT_EQ(g.pot(), 30);
    EXPECT_EQ(g.currentPlayerId(), current);

    ASSERT_EQ(g.apply(current, ActionType::Call), ActionResult::Ok);
    EXPECT_EQ(g.apply(g.currentPlayerId(), ActionType::Call), ActionResult::NothingToCall);
}

TEST(Game, EveryoneFoldsToBigBlind) {
    Game g = table(3);
    g.startHand();
    const int bigBlind = g.players()[(g.dealerIndex() + 2) % 3].getId();
    g.apply(g.currentPlayerId(), ActionType::Fold);
    g.apply(g.currentPlayerId(), ActionType::Fold);
    EXPECT_TRUE(g.handFinished());
    EXPECT_FALSE(g.reachedShowdown());
    ASSERT_EQ(g.winners().size(), 1u);
    EXPECT_EQ(g.winners()[0], bigBlind);
    EXPECT_EQ(player(g, bigBlind).getStack(), 1010);
    EXPECT_EQ(chips(g), 3000);
}

TEST(Game, PassiveHandReachesShowdown) {
    Game g = table(4);
    g.startHand();
    checkOrCall(g);
    EXPECT_TRUE(g.reachedShowdown());
    EXPECT_EQ(g.board().size(), 5u);
    EXPECT_EQ(g.pot(), 80);
    EXPECT_EQ(chips(g), 4000);
}

// Колода случайна, поэтому раздаём, пока не выпадет ничья (вероятность около 4% за раздачу).
TEST(Game, SplitPotOnTie) {
    for (int attempt = 0; attempt < 3000; ++attempt) {
        Game g = table(2);
        g.startHand();
        checkOrCall(g);
        if (g.winners().size() != 2) continue;
        EXPECT_EQ(player(g, 1).getStack(), 1000);
        EXPECT_EQ(player(g, 2).getStack(), 1000);
        return;
    }
    FAIL() << "за 3000 раздач не было ни одной ничьей";
}

TEST(Game, AllInRunsOutTheBoard) {
    Game g = table(4);
    g.startHand();
    allIn(g);
    EXPECT_TRUE(g.handFinished());
    EXPECT_EQ(g.board().size(), 5u);
    EXPECT_EQ(g.pot(), 4000);
    EXPECT_EQ(chips(g), 4000);
}

// Игроки только коллируют, поэтому длинные стеки почти не меняются, а короткий рано или поздно выбывает.
TEST(Game, ShortStackIsEliminated) {
    for (int attempt = 0; attempt < 500; ++attempt) {
        Game g;
        g.addPlayer(1);
        g.addPlayer(2);
        g.addPlayer(3, 20);
        g.startHand();
        checkOrCall(g);
        if (player(g, 3).getStack() != 0) continue;
        g.startHand();
        EXPECT_EQ(g.players().size(), 2u);
        return;
    }
    FAIL() << "короткий стек ни разу не проиграл";
}

TEST(Game, ForceFoldOutOfTurn) {
    Game g = table(3);
    g.startHand();
    const int current = g.currentPlayerId();
    const int waiting = current % 3 + 1;
    ASSERT_EQ(g.forceFold(waiting), ActionResult::Ok);
    EXPECT_TRUE(player(g, waiting).isFolded());
    EXPECT_EQ(g.currentPlayerId(), current);
    EXPECT_EQ(chips(g) + g.pot(), 3000);
}

TEST(Game, ForceFoldCanEndTheHand) {
    Game g = table(2);
    g.startHand();
    const int current = g.currentPlayerId();
    const int other = current == 1 ? 2 : 1;
    ASSERT_EQ(g.forceFold(other), ActionResult::Ok);
    EXPECT_TRUE(g.handFinished());
    ASSERT_EQ(g.winners().size(), 1u);
    EXPECT_EQ(g.winners()[0], current);
    EXPECT_EQ(chips(g), 2000);
    EXPECT_EQ(g.forceFold(other), ActionResult::HandNotActive);
}

TEST(Game, TableLimits) {
    Game g = table(4);
    EXPECT_THROW(g.addPlayer(5), PokerError);
    Game lonely = table(1);
    EXPECT_THROW(lonely.startHand(), PokerError);
}
