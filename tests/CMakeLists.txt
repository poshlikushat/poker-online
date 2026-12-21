include(GoogleTest)

# Общая цель: cmake --build build --target tests
add_custom_target(tests)

function(poker_add_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE ${ARGN} GTest::gtest_main)
    target_compile_options(${name} PRIVATE ${POKER_WARNINGS})
    add_dependencies(tests ${name})
    add_test(NAME ${name} COMMAND ${name})
endfunction()

poker_add_test(test_deck      poker_core)
poker_add_test(test_evaluator poker_core)
poker_add_test(test_game      poker_core)
poker_add_test(test_protocol  poker_protocol nlohmann_json::nlohmann_json)

add_test(NAME engine_checks COMMAND engine_checks)
add_dependencies(tests engine_checks)
