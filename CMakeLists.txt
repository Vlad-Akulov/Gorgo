cmake_minimum_required(VERSION 3.20)
project(gorgo LANGUAGES CXX)

# The network layer defines the shared options (GORGO_NET_TESTS, GORGO_NET_WERROR,
# GORGO_NET_SANITIZE, ...). Everything else builds on top of it.
enable_testing()
add_subdirectory(net)
add_subdirectory(game)
add_subdirectory(world/labyrinth)
add_subdirectory(world/wander)
add_subdirectory(world/pocket)
add_subdirectory(playtest)
