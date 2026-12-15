set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Headless bot playtests. Not part of the shipped game; see docs/playtest.md.
# Each tool plays many seeded games with scripted strategies, checks that every
# mechanic is reached, and prints a report. A non-zero exit means a crash, a
# broken invariant or an unreached mechanic.
add_executable(playtest_match match_playtest.cpp)
target_link_libraries(playtest_match PRIVATE gorgo_game)

add_executable(playtest_labyrinth labyrinth_playtest.cpp)
target_link_libraries(playtest_labyrinth PRIVATE gorgo_labyrinth)

add_executable(playtest_pocket pocket_playtest.cpp)
target_link_libraries(playtest_pocket PRIVATE gorgo_pocket)

foreach(t playtest_match playtest_labyrinth playtest_pocket)
    if(NOT MSVC)
        target_compile_options(${t} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()
target_link_libraries(playtest_labyrinth PRIVATE gorgo_wander)
# gorgo_wander is built with ASan/UBSan by default (GORGO_WANDER_SANITIZE), and
# the link options do not propagate, so the executable needs them too.
if(GORGO_WANDER_SANITIZE AND NOT MSVC)
    target_link_options(playtest_labyrinth PRIVATE -fsanitize=address,undefined)
endif()

# The pocket and wander libraries build with ASan/UBSan by default (their own
# options), and a sanitizer build of everything does too; link options do not
# propagate, so every playtest needs the runtime when any of them is on.
if(NOT MSVC AND (GORGO_NET_SANITIZE OR GORGO_POCKET_SANITIZE OR GORGO_WANDER_SANITIZE OR GORGO_LABYRINTH_SANITIZE))
    foreach(t playtest_match playtest_labyrinth playtest_pocket)
        target_link_options(${t} PRIVATE -fsanitize=address,undefined)
    endforeach()
endif()
