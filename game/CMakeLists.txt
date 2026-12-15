cmake_minimum_required(VERSION 3.20)
project(gorgo_game LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(gorgo_game
    src/json.cpp
    src/map.cpp
    src/schema.cpp
    src/sim.cpp
)
add_library(gorgo::game ALIAS gorgo_game)
target_include_directories(gorgo_game PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(gorgo_game PUBLIC gorgo_net)
if(MSVC)
    target_compile_options(gorgo_game PRIVATE /W4 /permissive-)
    if(GORGO_NET_WERROR)
        target_compile_options(gorgo_game PRIVATE /WX)
    endif()
else()
    target_compile_options(gorgo_game PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion)
    if(GORGO_NET_WERROR)
        target_compile_options(gorgo_game PRIVATE -Werror)
    endif()
endif()

if(GORGO_NET_TESTS)
    add_executable(gorgo_game_tests
        ${CMAKE_SOURCE_DIR}/net/tests/test_main.cpp
        tests/test_json.cpp
        tests/test_map.cpp
        tests/test_sim.cpp
    )
    target_include_directories(gorgo_game_tests PRIVATE ${CMAKE_SOURCE_DIR}/net/tests)
    target_compile_definitions(gorgo_game_tests PRIVATE GORGO_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/tests/data")
    target_link_libraries(gorgo_game_tests PRIVATE gorgo_game)
    add_test(NAME gorgo_game_tests COMMAND gorgo_game_tests)
endif()
