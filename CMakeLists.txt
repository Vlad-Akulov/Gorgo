cmake_minimum_required(VERSION 3.20)
project(gorgo LANGUAGES CXX)

# The network layer defines the shared options (GORGO_NET_TESTS, GORGO_NET_WERROR,
# GORGO_NET_SANITIZE, ...). Everything else builds on top of it.
enable_testing()
# Visual Studio compiles one file of a project at a time unless told otherwise (--parallel only runs separate
# projects side by side), which leaves most cores idle.
if(MSVC)
    add_compile_options(/MP)
endif()
add_subdirectory(net)
add_subdirectory(game)
add_subdirectory(world/labyrinth)
add_subdirectory(world/wander)
add_subdirectory(world/pocket)
# Bot playtests use GCC/Clang extensions; they are developer tools, not shipped.
if(NOT MSVC)
    add_subdirectory(playtest)
endif()
