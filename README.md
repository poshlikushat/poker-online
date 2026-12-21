# Poker: многопользовательский Texas Hold'em в браузере

Учебный проект по вебу (контрольная работа, тема: многопользовательская динамическая игра).
Игроки заходят в браузере (с компьютера или телефона), создают комнату или входят в неё по коду и играют друг с другом в покер в реальном времени.

## Возможности

- комнаты с кодом из 4 цифр, несколько партий одновременно, 2–4 игрока в комнате;
- полный цикл раздачи: блайнды 10/20, префлоп, флоп, тёрн, ривер, вскрытие, раздел банка при ничьей;
- действия fold, check, call, raise (не меньше 20), all-in; стартовый стек 1000; игрок без фишек выбывает;
- чужие карты и порядок колоды знает только сервер;
- таймер хода 30 секунд: бесплатный check или fold;
- отключение посреди раздачи сбрасывает карты, место и фишки сохраняются;
- интерфейс на русском для компьютера и телефона.

## Что намеренно упрощено

- нет сайд-потов (банк целиком уходит победителю);
- нет роста блайндов, турниров, чата, авторизации и базы данных;
- комнаты хранятся в памяти и пропадают при перезапуске сервера; пустая комната удаляется
  не раньше чем через 10 минут (проверка при создании новой).

## Стек

| Часть | Технология |
|---|---|
| Сервер | C++23, [Crow](https://github.com/CrowCpp/Crow) (HTTP + WebSocket), Asio |
| JSON | [nlohmann/json](https://github.com/nlohmann/json) |
| Оценка рук | [PokerHandEvaluator](https://github.com/HenryRLee/PokerHandEvaluator) |
| Клиент | HTML + CSS + JavaScript без фреймворков |
| Тесты | GoogleTest + CTest |
| Сборка | CMake 3.25+ и FetchContent |

## Сборка и запуск

Все библиотеки, включая Asio, CMake скачивает сам: нужны только компилятор, CMake, git и интернет
при первой настройке.

### Arch Linux

```bash
sudo pacman -S --needed gcc cmake git make
cmake -S . -B build
cmake --build build --target server -j
./build/server
```

### macOS (Homebrew)

```bash
brew install gcc cmake git
cmake -S . -B build -DCMAKE_CXX_COMPILER=/opt/homebrew/bin/g++-16
cmake --build build --target server -j
./build/server
```

Если каталог `build` остался от прошлой версии проекта, удалите его перед настройкой: `rm -rf build`.

Сервер слушает все интерфейсы на порту **18080** и при запуске печатает адреса.

| Флаг | Значение |
|---|---|
| `--port N` | порт (по умолчанию 18080) |
| `--static КАТАЛОГ` | каталог клиента (по умолчанию `./static`) |
| `--turn-seconds N` | время на ход (по умолчанию 30) |

### Игра по сети

1. Компьютер с сервером и телефоны должны быть в одной сети Wi-Fi.
2. На компьютере с сервером откройте `http://localhost:18080`.
3. На телефоне откройте адрес из строки «С других устройств», например `http://192.168.1.5:18080`.
4. macOS спросит, разрешить ли входящие подключения: нажмите «Разрешить».
   На Arch с включённым фаерволом откройте порт, например `sudo ufw allow 18080/tcp`.
5. Если адрес не открывается, сеть может запрещать устройствам видеть друг друга
   (часто в вузовских и гостевых). Раздайте Wi-Fi с телефона.

### Тесты

```bash
cmake --build build --target tests -j
ctest --test-dir build --output-on-failure
```

`./build/engine_checks` (после сборки цели `tests`) это прежняя сквозная проверка движка.

## Структура проекта

```
├── CMakeLists.txt
├── include/poker/
│   ├── card.hpp, deck.hpp, player.hpp, evaluator.hpp, game.hpp, errors.hpp   движок
│   ├── room.hpp          участники комнаты и партия Game
│   ├── protocol.hpp      JSON: разбор команд, сборка состояния
│   └── server.hpp        соединения, рассылка, таймеры, блокировки
├── src/                  реализации, main.cpp (сервер), engine_checks.cpp
├── tests/                test_deck, test_evaluator, test_game, test_protocol
├── static/               index.html, style.css, app.js, cards/
└── docs/                 report.md, report.html
```

Слои: `poker_core` (движок, без сети и JSON) → `poker_protocol` (комнаты и JSON, без Crow) → `server`.

## Потокобезопасность

Всё изменяемое состояние защищено одним мьютексом `Server::mutex_`. Отменённые таймеры
(`std::jthread`) присоединяются только после его освобождения. Правила описаны в
[include/poker/server.hpp](include/poker/server.hpp).

## Обозначение карт

Ранг `23456789TJQKA` и масть `cdhs`: `9c`, `Ah`, `Td`. Тот же формат в протоколе и в именах SVG.

## Протокол

WebSocket `/ws`, текстовые сообщения JSON, не больше 4096 байт.

### Клиент → сервер

| Сообщение | Назначение |
|---|---|
| `{"type":"create","name":"Аня"}` | создать комнату и войти в неё |
| `{"type":"join","room":"4821","name":"Боря"}` | войти или вернуться на своё место |
| `{"type":"join","room":"4821","name":"Боря","token":"…"}` | вернуться по секрету из `joined` |
| `{"type":"start"}` | начать (следующую) раздачу |
| `{"type":"action","action":"fold"}` | `fold`, `check`, `call`, `allin` |
| `{"type":"action","action":"raise","amount":40}` | `amount`: сколько добавить сверх колла |

`name` необязательно (по умолчанию «Игрок N», не длиннее 16 символов).

### Сервер → клиент

- `{"type":"joined","room":"4821","you":1,"name":"Аня","token":"…"}`
- `{"type":"error","message":"…"}`; поле `code` есть, когда клиенту надо вернуться на главный экран:
  `no_room`, `join_failed`, `replaced`
- `{"type":"state", …}`: персональное состояние стола

| Поле `state` | Содержимое |
|---|---|
| `room`, `you` | код комнаты и id получателя |
| `street` | `waiting`, `preflop`, `flop`, `turn`, `river`, `showdown` |
| `handActive`, `canStart` | идёт ли раздача; можно ли начать новую |
| `board`, `pot`, `currentBet` | общие карты, банк, ставка круга |
| `toCall`, `minRaise` | доплата получателя и минимальный рейз |
| `currentPlayer`, `dealer` | id или `null` |
| `turnTimeLeftMs`, `turnTimeTotalMs` | остаток и длительность хода |
| `players[]` | `id`, `name`, `stack`, `bet`, `folded`, `allIn`, `connected`, `hasCards`, `eliminated`; `cards` только у получателя |
| `winners[]` | `id`, `name`, `amount`, `combo` (пусто, если все сбросили) |

Чужие карты не передаются и после вскрытия: виден победитель и название его комбинации.

## Статус

- [x] Движок: `Card`, `Deck`, `Player`, `evaluator`, `Game`
- [x] `Room`, `Server`, `protocol`
- [x] Веб-клиент с адаптацией под телефон, SVG-карты
- [x] Таймер хода и переподключение
- [x] Тесты (GoogleTest + CTest)
- [x] Отчёт ([docs/report.md](docs/report.md))
- [ ] Сайд-поты, турниры, чат, 3D-клиент
