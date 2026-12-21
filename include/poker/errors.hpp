#pragma once
#include <stdexcept>
#include <string>

namespace poker {

/**
 * @brief Коды ошибок движка.
 *
 * Нужны, чтобы код (и тесты) мог отличить одну ошибку от другой без разбора
 * текста сообщения. Новые коды добавляй в конец, чтобы не сдвигать числовые значения.
 *
 * Это ошибки нарушения контракта (так вызывать нельзя). Недопустимые ходы игроков
 * исключениями не бросаются: Game::apply возвращает ActionResult.
 */
enum class ErrorCode {
    InvalidAmount,     ///< Отрицательная сумма (ставка, выигрыш, стек)
    HandFull,          ///< У игрока уже две карты, третью выдать нельзя
    DeckEmpty,         ///< В колоде закончились карты
    NotEnoughPlayers,  ///< Для раздачи нужно минимум два игрока с фишками
    HandInProgress,    ///< Операция запрещена, пока идёт раздача
    TableFull,         ///< За столом уже максимум игроков
    DuplicatePlayer,   ///< Игрок с таким id уже за столом
};

/**
 * @brief Исключение движка: текст для человека и код для программы.
 *
 * Наследует std::runtime_error, поэтому ловится и как std::exception,
 * и работает what(). В тестах проверяй именно code(), а не только факт броска.
 */
class PokerError : public std::runtime_error {
public:
    /**
     * @param code    Код ошибки.
     * @param message Сообщение для логов и отладки.
     */
    PokerError(ErrorCode code, const std::string& message)
        : std::runtime_error(message), code_(code) {}

    /** @return Код ошибки. */
    ErrorCode code() const noexcept { return code_; }

private:
    ErrorCode code_;
};

}  // namespace poker