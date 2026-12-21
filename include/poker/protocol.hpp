#pragma once
#include <poker/room.hpp>
#include <expected>
#include <string>
#include <string_view>

namespace poker::protocol {

/** @brief Тип команды клиента. */
enum class CommandType { Create, Join, Start, Action };

/** @brief Разобранная и проверенная команда клиента. */
struct Command {
    CommandType type = CommandType::Create;
    std::string name;                       ///< create, join: имя (может быть пустым)
    std::string room;                       ///< join: 4 цифры
    std::string token;                      ///< join: секрет для возврата (необязателен)
    ActionType  action = ActionType::Fold;  ///< action
    int         amount = 0;                 ///< action raise: сколько добавить сверх колла
};

/** @brief Наибольшая сумма рейза, которую вообще принимает разбор (защита от переполнения). */
inline constexpr int kMaxAmount = 1'000'000;

/**
 * @brief Разбирает сообщение клиента. Исключений не бросает.
 * @return Команда или текст ошибки для клиента.
 */
std::expected<Command, std::string> parse(std::string_view text);

/** @brief {"type":"joined",...} */
std::string joined(std::string_view room, int you, std::string_view name, std::string_view token);

/** @brief {"type":"error",...}; code (например "replaced") добавляется, если не пуст. */
std::string error(std::string_view message, std::string_view code = {});

/** @brief {"type":"state",...}. Поле cards есть только у игроков, у которых оно заполнено. */
std::string state(const StateView& view);

}  // namespace poker::protocol
