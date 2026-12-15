cmake_minimum_required(VERSION 3.20)
project(gorgo_wander CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Follows the network layer's setting (like the pocket library): the game server links this library, and an
# ASan/UBSan library cannot be linked into a plain executable. Turn it on with -DGORGO_NET_SANITIZE=ON (CI does).
option(GORGO_WANDER_SANITIZE "Build with ASan + UBSan" ${GORGO_NET_SANITIZE})

add_library(gorgo_wander STATIC wander.cpp behavior.cpp lair.cpp)
# Only the header-only byte_stream is used; nothing is linked.
target_include_directories(gorgo_wander PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
                                               ${CMAKE_CURRENT_SOURCE_DIR}/../../net/include)
if(MSVC)
  target_compile_options(gorgo_wander PRIVATE /fp:strict)
else()
  target_compile_options(gorgo_wander PRIVATE -Wall -Wextra -Wpedantic -fno-fast-math -ffp-contract=off)
endif()

add_executable(wander_tests wander_tests.cpp)
target_link_libraries(wander_tests PRIVATE gorgo_wander)

add_executable(behavior_tests behavior_tests.cpp)
target_link_libraries(behavior_tests PRIVATE gorgo_wander)

add_executable(lair_tests lair_tests.cpp)
target_link_libraries(lair_tests PRIVATE gorgo_wander)
# Repo root = two levels above this directory; tests read the real assets and map.
get_filename_component(GORGO_REPO_ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
target_compile_definitions(behavior_tests PRIVATE GORGO_REPO_ROOT="${GORGO_REPO_ROOT_DIR}")
target_compile_definitions(lair_tests PRIVATE GORGO_REPO_ROOT="${GORGO_REPO_ROOT_DIR}")

if(GORGO_WANDER_SANITIZE AND NOT MSVC)
  foreach(t gorgo_wander wander_tests behavior_tests lair_tests)
    target_compile_options(${t} PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
    target_link_options(${t} PRIVATE -fsanitize=address,undefined)
  endforeach()
  # whoever links the library (the game server) needs the sanitizer runtime too
  target_link_options(gorgo_wander INTERFACE -fsanitize=address,undefined)
endif()

enable_testing()
add_test(NAME wander_tests COMMAND wander_tests)
add_test(NAME behavior_tests COMMAND behavior_tests)
add_test(NAME lair_tests COMMAND lair_tests)
