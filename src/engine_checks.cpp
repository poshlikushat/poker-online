#include <poker/game.hpp>
#include <poker/errors.hpp>
#include <cstdlib>
#include <iostream>
using namespace poker;
#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL line " << __LINE__ << ": " #x "\n"; std::exit(1); } } while (0)

static int total(const Game& g) { int t = 0; for (auto& p : g.players()) t += p.getStack(); return t; }

static void playPassive(Game& g) {
    int guard = 0;
    while (g.handActive()) {
        int id = g.currentPlayerId();
        auto r = g.apply(id, ActionType::Check);
        if (r != ActionResult::Ok) r = g.apply(id, ActionType::Call);
        CHECK(r == ActionResult::Ok);
        CHECK(++guard < 100);
    }
}

int main() {
    for (int t = 0; t < 200; ++t) {
        Game g; g.addPlayer(1); g.addPlayer(2);
        g.startHand();
        CHECK(g.pot() == 30 && g.currentBet() == 20);
        playPassive(g);
        CHECK(g.handFinished() && g.reachedShowdown());
        CHECK(g.board().size() == 5);
        CHECK(g.pot() == 40);
        CHECK(total(g) == 2000);
        CHECK(!g.winners().empty());
    }
    std::cout << "1 ok: heads-up пассивно\n";

    {
        Game g; g.addPlayer(1); g.addPlayer(2); g.addPlayer(3);
        g.startHand();
        int bbId = g.players()[(g.dealerIndex() + 2) % 3].getId();
        CHECK(g.apply(g.currentPlayerId(), ActionType::Fold) == ActionResult::Ok);
        CHECK(g.apply(g.currentPlayerId(), ActionType::Fold) == ActionResult::Ok);
        CHECK(g.handFinished() && !g.reachedShowdown());
        CHECK(g.winners().size() == 1 && g.winners()[0] == bbId);
        CHECK(g.pot() == 30 && total(g) == 3000);
    }
    std::cout << "2 ok: все сбросили\n";

    {
        Game g; g.addPlayer(1); g.addPlayer(2);
        g.startHand();
        int cur = g.currentPlayerId(), other = (cur == 1) ? 2 : 1;
        CHECK(g.apply(other, ActionType::Call) == ActionResult::NotYourTurn);
        CHECK(g.apply(99, ActionType::Call) == ActionResult::UnknownPlayer);
        CHECK(g.apply(cur, ActionType::Check) == ActionResult::CannotCheck);
        CHECK(g.apply(cur, ActionType::Raise, 5) == ActionResult::RaiseTooSmall);
        CHECK(g.apply(cur, ActionType::Raise, 5000) == ActionResult::NotEnoughChips);
        CHECK(g.pot() == 30);
        CHECK(g.apply(cur, ActionType::Raise, 40) == ActionResult::Ok);
        CHECK(g.currentBet() == 60 && g.pot() == 80);
        CHECK(g.currentPlayerId() == other);
        CHECK(g.apply(other, ActionType::Call) == ActionResult::Ok);
        CHECK(g.street() == Street::Flop && g.board().size() == 3 && g.currentBet() == 0);
        CHECK(g.pot() == 120);
        CHECK(g.apply(g.currentPlayerId(), ActionType::Call) == ActionResult::NothingToCall);
    }
    std::cout << "3 ok: проверки ходов и рейз\n";

    for (int t = 0; t < 200; ++t) {
        Game g; g.addPlayer(1); g.addPlayer(2); g.addPlayer(3); g.addPlayer(4);
        g.startHand();
        int guard = 0;
        while (g.handActive()) {
            CHECK(g.apply(g.currentPlayerId(), ActionType::AllIn) == ActionResult::Ok);
            CHECK(++guard < 20);
        }
        CHECK(g.handFinished() && g.board().size() == 5);
        CHECK(g.pot() == 4000 && total(g) == 4000);
    }
    std::cout << "4 ok: all-in\n";

    {
        Game g; g.addPlayer(1, 1000); g.addPlayer(2, 30);
        g.startHand();
        playPassive(g);
        CHECK(total(g) == 1030);
        for (int hands = 0; hands < 50; ++hands) {
            try { g.startHand(); }
            catch (const PokerError& e) { CHECK(e.code() == ErrorCode::NotEnoughPlayers); break; }
            int guard = 0;
            while (g.handActive()) { g.apply(g.currentPlayerId(), ActionType::AllIn); CHECK(++guard < 20); }
            CHECK(total(g) == 1030);
        }
    }
    std::cout << "5 ok: короткий стек и новые раздачи\n";

    {
        Game g; g.addPlayer(1);
        try { g.startHand(); CHECK(false); } catch (const PokerError& e) { CHECK(e.code() == ErrorCode::NotEnoughPlayers); }
        try { g.addPlayer(1); CHECK(false); } catch (const PokerError& e) { CHECK(e.code() == ErrorCode::DuplicatePlayer); }
        g.addPlayer(2); g.startHand();
        try { g.addPlayer(3); CHECK(false); } catch (const PokerError& e) { CHECK(e.code() == ErrorCode::HandInProgress); }
        try { g.startHand(); CHECK(false); } catch (const PokerError& e) { CHECK(e.code() == ErrorCode::HandInProgress); }
        Game h; for (int i = 1; i <= 4; ++i) h.addPlayer(i);
        try { h.addPlayer(5); CHECK(false); } catch (const PokerError& e) { CHECK(e.code() == ErrorCode::TableFull); }
    }
    std::cout << "6 ok: исключения\n";

    {
        Game g; g.addPlayer(1); g.addPlayer(2); g.addPlayer(3);
        g.startHand(); int d0 = g.dealerIndex(); playPassive(g);
        g.startHand(); CHECK(g.dealerIndex() == (d0 + 1) % 3);
    }
    std::cout << "7 ok: дилер\n";
    std::cout << "ВСЕ ПРОВЕРКИ ПРОЙДЕНЫ\n";
}