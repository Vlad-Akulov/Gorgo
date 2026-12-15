cmake_minimum_required(VERSION 3.20)
project(gorgo_wander CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(GORGO_WANDER_SANITIZE "Build with ASan + UBSan" ON)

add_library(gorgo_wander STATIC wander.cpp)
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

if(GORGO_WANDER_SANITIZE AND NOT MSVC)
  foreach(t gorgo_wander wander_tests)
    target_compile_options(${t} PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
    target_link_options(${t} PRIVATE -fsanitize=address,undefined)
  endforeach()
endif()

enable_testing()
add_test(NAME wander_tests COMMAND wander_tests)
