cmake_minimum_required(VERSION 3.20)
project(gorgo_net LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(GORGO_NET_TESTS "Build gorgo_net tests" ON)
option(GORGO_NET_BENCH "Build the server load benchmark" ON)
option(GORGO_NET_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(GORGO_NET_WERROR "Treat warnings as errors" OFF)

add_library(gorgo_net
    src/address.cpp
    src/client.cpp
    src/connection.cpp
    src/hash.cpp
    src/nap.cpp
    src/protocol.cpp
    src/replication.cpp
    src/server.cpp
    src/transport.cpp
    src/udp_socket.cpp
)
add_library(gorgo::net ALIAS gorgo_net)
target_include_directories(gorgo_net PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

if(MSVC)
    target_compile_options(gorgo_net PRIVATE /W4 /permissive-)
    if(GORGO_NET_WERROR)
        target_compile_options(gorgo_net PRIVATE /WX)
    endif()
    target_link_libraries(gorgo_net PUBLIC ws2_32)
else()
    target_compile_options(gorgo_net PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion)
    if(GORGO_NET_WERROR)
        target_compile_options(gorgo_net PRIVATE -Werror)
    endif()
    if(WIN32)
        target_link_libraries(gorgo_net PUBLIC ws2_32)
    endif()
endif()

if(GORGO_NET_SANITIZE AND NOT MSVC)
    # -O1 is what the sanitizers recommend: the same checks, and the bot-match tests run several times faster than at -O0.
    target_compile_options(gorgo_net PUBLIC -O1 -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
    target_link_options(gorgo_net PUBLIC -fsanitize=address,undefined)
endif()

if(GORGO_NET_TESTS)
    enable_testing()
    add_executable(gorgo_net_tests
        tests/test_main.cpp
        tests/test_basics.cpp
        tests/test_connection.cpp
        tests/test_client_server.cpp
        tests/test_fuzz.cpp
        tests/test_replication.cpp
        tests/test_udp.cpp
        tests/test_nap.cpp
    )
    target_link_libraries(gorgo_net_tests PRIVATE gorgo_net)
    add_test(NAME gorgo_net_tests COMMAND gorgo_net_tests)
    # It times real sleeps (test_nap.cpp): beside the heavy game tests on a small CI machine those run late.
    set_tests_properties(gorgo_net_tests PROPERTIES RUN_SERIAL ON)
endif()

if(GORGO_NET_BENCH)
    add_executable(gorgo_net_bench bench/bench_server.cpp)
    target_link_libraries(gorgo_net_bench PRIVATE gorgo_net)
    add_executable(gorgo_net_bench_replication bench/bench_replication.cpp)
    target_link_libraries(gorgo_net_bench_replication PRIVATE gorgo_net)
endif()
