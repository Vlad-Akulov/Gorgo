cmake_minimum_required(VERSION 3.20)
project(gorgo_game LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(gorgo_game
    src/json.cpp
    src/map.cpp src/mapgen.cpp
    src/schema.cpp
    src/monsters.cpp
    src/sim.cpp
    src/units.cpp
    src/trade.cpp
    src/world_events.cpp
    src/weapons.cpp
    src/combat.cpp src/rush.cpp
    src/hydra.cpp
    src/monster_moves.cpp
    src/objectives.cpp
    src/gods.cpp
  src/god_pacts.cpp
    src/terraform.cpp
    src/below.cpp
    src/hades.cpp
    src/merchants.cpp
    src/athens.cpp
    src/routes.cpp
    src/relations.cpp
    src/economy.cpp
    src/tannery.cpp
    src/doctrine.cpp
    src/pact.cpp
    src/messages.cpp
    src/bots.cpp
    src/game_server.cpp
    src/game_client.cpp
    src/pocket_wire.cpp
    src/pocket_host.cpp
    src/pocket_server.cpp
    src/maze_host.cpp
    src/maze_server.cpp
    src/predictor.cpp
)
add_library(gorgo::game ALIAS gorgo_game)
target_include_directories(gorgo_game PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(gorgo_game PUBLIC gorgo_net gorgo_pocket gorgo_wander gorgo_labyrinth)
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

# Executables: the server and the bridge the Godot client talks to.
add_library(gorgo_bridge_json STATIC src/bridge/bridge_json.cpp src/bridge/bridge_pocket.cpp)
target_include_directories(gorgo_bridge_json PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src/bridge)
target_link_libraries(gorgo_bridge_json PUBLIC gorgo_game)
add_executable(gorgo_server src/server_main.cpp)
target_link_libraries(gorgo_server PRIVATE gorgo_game)
add_executable(gorgo_client_bridge src/bridge/client_bridge_main.cpp)
target_link_libraries(gorgo_client_bridge PRIVATE gorgo_bridge_json)
add_executable(gorgo_balance tools/balance_sim.cpp)
target_link_libraries(gorgo_balance PRIVATE gorgo_game)
foreach(t gorgo_balance gorgo_bridge_json gorgo_server gorgo_client_bridge)
    if(NOT MSVC)
        target_compile_options(${t} PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion)
        if(GORGO_NET_WERROR)
            target_compile_options(${t} PRIVATE -Werror)
        endif()
    endif()
endforeach()

if(GORGO_NET_TESTS)
    add_executable(gorgo_game_tests
        ${CMAKE_SOURCE_DIR}/net/tests/test_main.cpp
        tests/test_json.cpp
        tests/test_map.cpp
        tests/test_sim.cpp
        tests/test_messages.cpp
        tests/test_match.cpp
        tests/test_stability.cpp
        tests/test_predictor.cpp
        tests/test_bridge_json.cpp
        tests/test_pocket_game.cpp
        tests/test_maze.cpp
        tests/test_trade.cpp
        tests/test_world_events.cpp
        tests/test_hydra.cpp
        tests/test_objectives.cpp
        tests/test_troops.cpp
        tests/test_weapons.cpp
        tests/test_gods.cpp
        tests/test_hades.cpp
        tests/test_mapgen.cpp
        tests/test_merchants.cpp
        tests/test_athens.cpp
    tests/test_relations.cpp
    tests/test_selling.cpp
                             tests/test_scarce.cpp
        tests/test_doctrine.cpp
        tests/test_bots_systems.cpp
        tests/test_economy.cpp
        tests/test_goods.cpp
        tests/test_deals.cpp
        tests/test_descent.cpp
    )
    target_include_directories(gorgo_game_tests PRIVATE ${CMAKE_SOURCE_DIR}/net/tests)
    target_compile_definitions(gorgo_game_tests PRIVATE GORGO_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/tests/data" GORGO_MAPS_DIR="${CMAKE_SOURCE_DIR}/maps" GORGO_BEHAVIOR_DIR="${CMAKE_SOURCE_DIR}/assets/behavior")
    target_link_libraries(gorgo_game_tests PRIVATE gorgo_game gorgo_bridge_json)
    # Four shards so `ctest -j` runs the whole suite in a quarter of the time (the bot matches are the slow tests).
    foreach(shard RANGE 0 3)
        add_test(NAME gorgo_game_tests_shard${shard} COMMAND gorgo_game_tests --shard=${shard}/4)
    endforeach()
endif()
