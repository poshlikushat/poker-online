cmake_minimum_required(VERSION 3.14)
project(poker CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CROW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CROW_BUILD_TESTS OFF CACHE BOOL "" FORCE)

include(FetchContent)
FetchContent_Declare(
  crow
  GIT_REPOSITORY https://github.com/CrowCpp/Crow.git
  GIT_TAG        69bfb6c81e142c9a244b5ccd6b159c395272ecd6
  GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(crow)

add_library(poker_core
    src/Deck.cpp
)
target_include_directories(poker_core PUBLIC include)

add_executable(server src/main.cpp)
target_link_libraries(server PRIVATE poker_core Crow::Crow)
