cmake_minimum_required(VERSION 3.25)

# Старые зависимости объявляют минимальную версию CMake ниже 3.5, а CMake 4 такое отвергает.
if(NOT DEFINED CMAKE_POLICY_VERSION_MINIMUM)
    set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
endif()

project(poker LANGUAGES C CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------- зависимости ----------
# У сторонних проектов отключаем всё, кроме самих библиотек: их тесты и бенчмарки
# могут не собираться на новых GCC из-за -Werror.
set(CROW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CROW_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
set(CROW_INSTALL        OFF CACHE BOOL "" FORCE)

set(BUILD_TESTS    OFF CACHE BOOL "" FORCE)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
foreach(variant CARD5 CARD6 CARD7 PLO4 PLO5 PLO6)
    set(BUILD_${variant} OFF CACHE BOOL "" FORCE)
endforeach()

set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(BUILD_GMOCK   OFF CACHE BOOL "" FORCE)

include(FetchContent)

FetchContent_Declare(asio
    GIT_REPOSITORY https://github.com/chriskohlhoff/asio.git
    GIT_TAG        asio-1-30-2
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(asio)
# Crow ищет Asio через find_path: подсказываем скачанную копию, системный пакет не нужен.
set(ASIO_INCLUDE_DIR "${asio_SOURCE_DIR}/asio/include" CACHE PATH "Заголовки Asio" FORCE)

FetchContent_Declare(crow
    GIT_REPOSITORY https://github.com/CrowCpp/Crow.git
    GIT_TAG        69bfb6c81e142c9a244b5ccd6b159c395272ecd6
    SYSTEM
    EXCLUDE_FROM_ALL)
FetchContent_Declare(pheval
    GIT_REPOSITORY https://github.com/HenryRLee/PokerHandEvaluator.git
    GIT_TAG        338c8cf48769c25669810b741b7bca55c4b0e8a1
    SOURCE_SUBDIR  cpp
    SYSTEM
    EXCLUDE_FROM_ALL)
FetchContent_Declare(json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG        v3.12.0
    GIT_SHALLOW    TRUE
    SYSTEM
    EXCLUDE_FROM_ALL)
FetchContent_Declare(googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.17.0
    GIT_SHALLOW    TRUE
    SYSTEM
    EXCLUDE_FROM_ALL)
FetchContent_MakeAvailable(crow pheval json googletest)

find_package(Threads REQUIRED)

set(POKER_WARNINGS -Wall -Wextra -Wpedantic)

# ---------- движок: без сети и JSON ----------
add_library(poker_core STATIC
    src/deck.cpp
    src/evaluator.cpp
    src/player.cpp
    src/game.cpp)
target_include_directories(poker_core PUBLIC include)
target_link_libraries(poker_core PUBLIC pheval)
target_compile_options(poker_core PRIVATE ${POKER_WARNINGS})

# ---------- комнаты и JSON-протокол: без Crow ----------
add_library(poker_protocol STATIC
    src/room.cpp
    src/protocol.cpp)
target_link_libraries(poker_protocol PUBLIC poker_core PRIVATE nlohmann_json::nlohmann_json)
target_compile_options(poker_protocol PRIVATE ${POKER_WARNINGS})

# ---------- сервер ----------
add_executable(server
    src/main.cpp
    src/server.cpp)
target_link_libraries(server PRIVATE poker_protocol Crow::Crow Threads::Threads)
target_compile_options(server PRIVATE ${POKER_WARNINGS})
target_compile_definitions(server PRIVATE
    CROW_DISABLE_STATIC_DIR
    POKER_STATIC_DIR="${CMAKE_CURRENT_SOURCE_DIR}/static")

# ---------- проверка движка (прежний main.cpp) ----------
add_executable(engine_checks src/engine_checks.cpp)
target_link_libraries(engine_checks PRIVATE poker_core)
target_compile_options(engine_checks PRIVATE ${POKER_WARNINGS})

# ---------- тесты ----------
enable_testing()
add_subdirectory(tests)
