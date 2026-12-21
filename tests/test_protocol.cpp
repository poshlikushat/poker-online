#include <poker/protocol.hpp>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <set>

using namespace poker;
using nlohmann::json;

namespace {

/// Комната с двумя игроками и начатой раздачей.
Room startedRoom() {
    Room room("4821");
    room.join("Аня");
    room.join("Боря");
    EXPECT_EQ(room.start(1), "");
    return room;
}

const PlayerView& byId(const StateView& v, int id) {
    for (const auto& p : v.players)
        if (p.id == id) return p;
    throw std::runtime_error("нет игрока");
}

}  // namespace

TEST(Parse, ValidCommands) {
    auto create = protocol::parse(R"({"type":"create","name":"Аня"})");
    ASSERT_TRUE(create);
    EXPECT_EQ(create->type, protocol::CommandType::Create);
    EXPECT_EQ(create->name, "Аня");

    auto join = protocol::parse(R"({"type":"join","room":"0042","name":""})");
    ASSERT_TRUE(join);
    EXPECT_EQ(join->room, "0042");

    auto start = protocol::parse(R"({"type":"start"})");
    ASSERT_TRUE(start);
    EXPECT_EQ(start->type, protocol::CommandType::Start);

    auto raise = protocol::parse(R"({"type":"action","action":"raise","amount":40})");
    ASSERT_TRUE(raise);
    EXPECT_EQ(raise->action, ActionType::Raise);
    EXPECT_EQ(raise->amount, 40);

    for (const char* name : {"fold", "check", "call", "allin"})
        EXPECT_TRUE(protocol::parse(json{{"type", "action"}, {"action", name}}.dump())) << name;
}

TEST(Parse, RejectsBadInput) {
    for (const char* text : {
             "", "{", "[]", "42", "null", "\"create\"", "{}",
             R"({"type":5})", R"({"type":"dance"})", R"({"type":"create","name":7})",
             R"({"type":"join"})", R"({"type":"join","room":4821})", R"({"type":"join","room":"48a1"})",
             R"({"type":"join","room":"4821","token":1})",
             R"({"type":"action"})", R"({"type":"action","action":"bluff"})",
             R"({"type":"action","action":"raise"})", R"({"type":"action","action":"raise","amount":"40"})",
             R"({"type":"action","action":"raise","amount":40.5})",
             R"({"type":"action","action":"raise","amount":-20})",
             R"({"type":"action","action":"raise","amount":2147483647})",
             R"({"type":"action","action":"raise","amount":18446744073709551615})",
             "{\"type\":\"create\",\"name\":\"\xff\"}"}) {
        const auto result = protocol::parse(text);
        EXPECT_FALSE(result) << text;
    }
}

TEST(Build, JoinedAndError) {
    const json j = json::parse(protocol::joined("4821", 2, "Боря", "abc"));
    EXPECT_EQ(j["type"], "joined");
    EXPECT_EQ(j["room"], "4821");
    EXPECT_EQ(j["you"], 2);
    EXPECT_EQ(j["name"], "Боря");
    EXPECT_EQ(j["token"], "abc");

    const json e = json::parse(protocol::error("Плохо"));
    EXPECT_EQ(e["type"], "error");
    EXPECT_EQ(e["message"], "Плохо");
    EXPECT_FALSE(e.contains("code"));
}

TEST(Build, StateHidesOpponentCards) {
    const Room room = startedRoom();
    std::set<std::string> seen;
    for (int viewer : {1, 2}) {
        const json j = json::parse(protocol::state(room.viewFor(viewer)));
        EXPECT_EQ(j["type"], "state");
        EXPECT_EQ(j["room"], "4821");
        EXPECT_EQ(j["you"], viewer);
        EXPECT_EQ(j["street"], "preflop");
        EXPECT_EQ(j["pot"], 30);
        EXPECT_TRUE(j["currentPlayer"].is_number());
        for (const auto& p : j["players"]) {
            EXPECT_TRUE(p["hasCards"].get<bool>());
            EXPECT_EQ(p.contains("cards"), p["id"] == viewer);
            if (p.contains("cards"))
                for (const auto& c : p["cards"]) seen.insert(c.get<std::string>());
        }
    }
    EXPECT_EQ(seen.size(), 4u);
}

TEST(Build, CardsStayHiddenAfterShowdown) {
    Room room = startedRoom();
    while (room.awaitingAction()) {
        const int id = room.viewFor(1).currentPlayer;
        ASSERT_EQ(room.act(id, room.viewFor(id).toCall ? ActionType::Call : ActionType::Check), "");
    }
    const StateView v = room.viewFor(1);
    EXPECT_EQ(v.street, "showdown");
    EXPECT_EQ(byId(v, 1).cards.size(), 2u);
    EXPECT_TRUE(byId(v, 2).cards.empty());
    ASSERT_FALSE(v.winners.empty());
    EXPECT_FALSE(v.winners[0].combo.empty());
}

TEST(Room, NamesAndCapacity) {
    Room room("0000");
    EXPECT_EQ(room.join("  ").name, "Игрок 1");
    EXPECT_EQ(room.join("Аня").name, "Аня");
    EXPECT_FALSE(room.join("Аня").error.empty());
    EXPECT_EQ(room.join("ОченьДлинноеИмяИгрокаКомнаты").name, "ОченьДлинноеИмяИ");
    EXPECT_EQ(room.join("").name, "Игрок 4");
    EXPECT_FALSE(room.join("Пятый").error.empty());
}

TEST(Room, DisconnectFoldsAndRejoinRestoresSeat) {
    Room room = startedRoom();
    const int current = room.viewFor(1).currentPlayer;
    const int leaver = current == 1 ? 2 : 1;           // отключается тот, чей ход не сейчас
    const std::string name = leaver == 1 ? "Аня" : "Боря";

    room.disconnect(leaver);
    EXPECT_FALSE(room.awaitingAction());
    const int stack = byId(room.viewFor(current), leaver).stack;

    const JoinResult back = room.join(name);
    EXPECT_EQ(back.id, leaver);
    EXPECT_EQ(byId(room.viewFor(leaver), leaver).stack, stack);
}

TEST(Room, TokenTakesOverLiveSeat) {
    Room room("1111");
    const JoinResult first = room.join("Аня");
    const JoinResult again = room.join("Аня", first.token);
    EXPECT_EQ(again.id, first.id);
    EXPECT_TRUE(again.takeover);
}

TEST(Room, TimeoutFoldsOrChecks) {
    Room room = startedRoom();
    const auto before = room.turnSeq();
    room.timeout();                                      // на префлопе надо доплачивать: fold
    EXPECT_FALSE(room.awaitingAction());
    EXPECT_NE(room.turnSeq(), before);

    ASSERT_EQ(room.start(1), "");
    int id = room.viewFor(1).currentPlayer;
    ASSERT_EQ(room.act(id, ActionType::Call), "");
    room.timeout();                                      // большой блайнд: бесплатный check
    EXPECT_EQ(room.viewFor(1).street, "flop");
}

TEST(Room, ErrorsLeaveStateUnchanged) {
    Room room = startedRoom();
    const int current = room.viewFor(1).currentPlayer;
    const auto seq = room.turnSeq();
    EXPECT_NE(room.act(current, ActionType::Check), "");
    EXPECT_NE(room.act(current == 1 ? 2 : 1, ActionType::Fold), "");
    EXPECT_NE(room.start(1), "");
    EXPECT_EQ(room.turnSeq(), seq);
    EXPECT_EQ(room.viewFor(1).pot, 30);
}
