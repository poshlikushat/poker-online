#pragma once
#include <poker/game.hpp>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace poker {

/** @brief Участник комнаты. Место за столом сохраняется и после отключения. */
struct Member {
    int         id = 0;
    std::string name{};
    std::string token{};            ///< Секрет для возврата на своё место
    bool        connected = true;
    bool        seated    = false;///< Уже посажен в Game (это происходит при первой раздаче)
};

/** @brief Победитель раздачи. */
struct WinnerView {
    int         id = 0;
    std::string name{};
    int         amount = 0;       ///< Доля банка
    std::string combo{};            ///< Название комбинации; пусто, если все остальные сбросили
};

/** @brief Игрок глазами получателя состояния. */
struct PlayerView {
    int         id = 0;
    std::string name{};
    int         stack = 0;
    int         bet = 0;
    bool        folded = false;
    bool        allIn = false;
    bool        connected = true;
    bool        hasCards = false;   ///< Участвует в раздаче и держит карты (чужие рисуются рубашкой)
    bool        eliminated = false; ///< Проиграл все фишки
    std::vector<std::string> cards; ///< Заполняется только для самого получателя
};

/** @brief Полное состояние стола, персонально для одного игрока. */
struct StateView {
    std::string room;
    int         you = 0;
    std::string street;             ///< waiting, preflop, flop, turn, river, showdown
    bool        handActive = false;
    bool        canStart = false;
    std::vector<std::string> board;
    int         pot = 0;
    int         currentBet = 0;
    int         toCall = 0;         ///< Сколько доплатить получателю
    int         minRaise = Game::kBigBlind;
    int         currentPlayer = -1; ///< -1, если ходить некому
    int         dealer = -1;        ///< -1 до первой раздачи
    int         turnTimeLeftMs = 0;
    int         turnTimeTotalMs = 0;
    std::vector<PlayerView> players;
    std::vector<WinnerView> winners;
};

/** @brief Результат входа в комнату. */
struct JoinResult {
    int         id = 0;      ///< 0 при отказе
    std::string name{};
    std::string token{};
    std::string error{};       ///< Пусто при успехе
    bool        takeover = false; ///< Место было занято живым соединением, его надо закрыть
};

/**
 * @brief Комната: участники и одна партия Game. Без сети и без JSON.
 *
 * Класс не потокобезопасен: все вызовы делает Server под своим мьютексом.
 */
class Room {
public:
    static constexpr std::size_t kMaxNameLength = 16; ///< В символах Unicode

    explicit Room(std::string code) : code_(std::move(code)) {}

    const std::string& code() const { return code_; }

    /**
     * @brief Вход нового игрока или возврат на своё место.
     *
     * Возврат: совпал token (даже если старое соединение ещё числится живым)
     * или совпало имя отключившегося игрока.
     */
    JoinResult join(std::string_view name, std::string_view token = {});

    /** @brief Соединение закрыто: сбрасывает карты игрока, место и фишки сохраняет. */
    void disconnect(int id);

    /** @return Пустая строка при успехе, иначе текст ошибки для игрока. */
    std::string start(int id);

    /** @return Пустая строка при успехе, иначе текст ошибки. При ошибке состояние не меняется. */
    std::string act(int id, ActionType action, int amount = 0);

    /** @brief Время на ход вышло: check, если он бесплатный, иначе fold. */
    void timeout();

    /** @return true, если сервер ждёт чьего-то решения (нужен таймер). */
    bool awaitingAction() const { return game_.handActive(); }

    /** @return Номер текущего решения; меняется при каждой смене хода. */
    std::uint64_t turnSeq() const { return turnSeq_; }

    /** @brief Состояние стола для игрока viewerId: чужих карт в нём нет. */
    StateView viewFor(int viewerId) const;

    const std::vector<Member>& members() const { return members_; }

private:
    Member*       find(int id);
    const Member* find(int id) const;
    const Player* seat(int id) const;
    int           stackOf(const Member& m) const;
    bool          canStart() const;
    void          captureResult();

    std::string             code_;
    std::vector<Member>     members_;
    std::vector<WinnerView> winners_;
    Game                    game_;
    int                     nextId_ = 1;
    std::uint64_t           turnSeq_ = 0;
};

}  // namespace poker
