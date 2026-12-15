cmake_minimum_required(VERSION 3.16)
project(gorgo_labyrinth CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(GORGO_LABYRINTH_SANITIZE "Build with ASan/UBSan" OFF)
if(GORGO_LABYRINTH_SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

add_library(gorgo_labyrinth STATIC labyrinth.cpp)
target_include_directories(gorgo_labyrinth PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(gorgo_labyrinth PRIVATE -Wall -Wextra -Wpedantic)

add_executable(test_labyrinth tests/test_labyrinth.cpp)
target_link_libraries(test_labyrinth PRIVATE gorgo_labyrinth)
target_compile_options(test_labyrinth PRIVATE -Wall -Wextra -Wpedantic)

enable_testing()
add_test(NAME labyrinth COMMAND test_labyrinth)

find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
  add_test(NAME labyrinth_map_gates COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/check_map_gates.py)
endif()
