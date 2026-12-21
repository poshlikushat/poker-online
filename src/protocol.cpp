#include <poker/protocol.hpp>

#include <algorithm>
#include <nlohmann/json.hpp>

namespace poker::protocol {
namespace {

using nlohmann::json;

/// Имена и тексты могут содержать обрезанный UTF-8: такие байты заменяем, а не бросаем исключение.
std::string dump(const json& j) {
    return j.dump(-1, ' ', false, json::error_handler_t::replace);
}

/// Необязательное строковое поле. false, если поле есть, но это не строка.
bool readString(const json& j, const char* key, std::string& out) {
    auto it = j.find(key);
    if (it == j.end()) return true;
    if (!it->is_string()) return false;
    out = it->get<std::string>();
    return true;
}

bool isRoomCode(std::string_view s) {
    return s.size() == 4 && std::ranges::all_of(s, [](char c) { return c >= '0' && c <= '9'; });
}

}  // namespace

std::expected<Command, std::string> parse(std::string_view text) {
    const auto fail = [](const char* message) { return std::unexpected(std::string(message)); };

    const json j = json::parse(text, nullptr, /*allow_exceptions=*/false);
    if (j.is_discarded() || !j.is_object()) return fail("Некорректный JSON");

    std::string type;
    if (!readString(j, "type", type) || type.empty()) return fail("Нет поля type");

    Command cmd;
    if (!readString(j, "name", cmd.name)) return fail("Поле name должно быть строкой");

    if (type == "create") {
        cmd.type = CommandType::Create;
    } else if (type == "join") {
        cmd.type = CommandType::Join;
        if (!readString(j, "room", cmd.room) || !isRoomCode(cmd.room))
            return fail("Код комнаты состоит из 4 цифр");
        if (!readString(j, "token", cmd.token)) return fail("Поле token должно быть строкой");
    } else if (type == "start") {
        cmd.type = CommandType::Start;
    } else if (type == "action") {
        cmd.type = CommandType::Action;
        std::string action;
        if (!readString(j, "action", action)) return fail("Поле action должно быть строкой");
        if      (action == "fold")  cmd.action = ActionType::Fold;
        else if (action == "check") cmd.action = ActionType::Check;
        else if (action == "call")  cmd.action = ActionType::Call;
        else if (action == "raise") cmd.action = ActionType::Raise;
        else if (action == "allin") cmd.action = ActionType::AllIn;
        else return fail("Неизвестное действие");

        if (cmd.action == ActionType::Raise) {
            auto it = j.find("amount");
            if (it == j.end() || !it->is_number_integer()) return fail("Укажите целую сумму рейза");
            const auto amount = it->get<long long>();
            if (amount < 0 || amount > kMaxAmount) return fail("Недопустимая сумма рейза");
            cmd.amount = static_cast<int>(amount);
        }
    } else {
        return fail("Неизвестный тип сообщения");
    }
    return cmd;
}

std::string joined(std::string_view room, int you, std::string_view name, std::string_view token) {
    return dump({{"type", "joined"}, {"room", room}, {"you", you}, {"name", name}, {"token", token}});
}

std::string error(std::string_view message, std::string_view code) {
    json j{{"type", "error"}, {"message", message}};
    if (!code.empty()) j["code"] = code;
    return dump(j);
}

std::string state(const StateView& v) {
    const auto idOrNull = [](int id) { return id < 0 ? json(nullptr) : json(id); };

    json players = json::array();
    for (const auto& p : v.players) {
        json item{{"id", p.id},           {"name", p.name},           {"stack", p.stack},
                  {"bet", p.bet},         {"folded", p.folded},       {"allIn", p.allIn},
                  {"connected", p.connected}, {"hasCards", p.hasCards}, {"eliminated", p.eliminated}};
        if (!p.cards.empty()) item["cards"] = p.cards;
        players.push_back(std::move(item));
    }

    json winners = json::array();
    for (const auto& w : v.winners)
        winners.push_back({{"id", w.id}, {"name", w.name}, {"amount", w.amount}, {"combo", w.combo}});

    return dump({{"type", "state"},
                 {"room", v.room},
                 {"you", v.you},
                 {"street", v.street},
                 {"handActive", v.handActive},
                 {"canStart", v.canStart},
                 {"board", v.board},
                 {"pot", v.pot},
                 {"currentBet", v.currentBet},
                 {"toCall", v.toCall},
                 {"minRaise", v.minRaise},
                 {"currentPlayer", idOrNull(v.currentPlayer)},
                 {"dealer", idOrNull(v.dealer)},
                 {"turnTimeLeftMs", v.turnTimeLeftMs},
                 {"turnTimeTotalMs", v.turnTimeTotalMs},
                 {"players", std::move(players)},
                 {"winners", std::move(winners)}});
}

}  // namespace poker::protocol
