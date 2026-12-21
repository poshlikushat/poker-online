cmake_minimum_required(VERSION 3.14)
project(poker CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CROW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CROW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(BUILD_PLO6 OFF CACHE BOOL "" FORCE)

include(FetchContent)

FetchContent_Declare(
  crow
  GIT_REPOSITORY https://github.com/CrowCpp/Crow.git
  GIT_TAG        69bfb6c81e142c9a244b5ccd6b159c395272ecd6
)

FetchContent_Declare(
  pheval
  GIT_REPOSITORY https://github.com/HenryRLee/PokerHandEvaluator.git
  GIT_TAG        develop
  GIT_SHALLOW    TRUE
  SOURCE_SUBDIR  cpp
)

FetchContent_MakeAvailable(crow pheval)

add_library(poker_core
    src/deck.cpp
    src/evaluator.cpp
    src/player.cpp
    src/game.cpp
)
target_include_directories(poker_core PUBLIC include)
target_link_libraries(poker_core PUBLIC pheval)

add_executable(server src/main.cpp)
target_link_libraries(server PRIVATE poker_core Crow::Crow)