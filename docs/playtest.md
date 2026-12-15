# Bot playtests

Three headless tools play many seeded games with scripted strategies, check
that every mechanic is reached, and print a balance report. They are for
finding crashes, stalls, dominant strategies and unreachable states without a
person at the keyboard. They never change gameplay code.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target playtest_match playtest_labyrinth playtest_pocket
build/playtest/playtest_match        # Sparta vs Thebes on maps/proto0.json, 8 x 8 strategies, 1v1 and 2v2
build/playtest/playtest_labyrinth    # Minotaur AI, escalation, roaming monsters
build/playtest/playtest_pocket       # Argo turn-based pocket, 7 Argo x 8 intruder strategies
```

Common flags: `--seeds N`, `--seed0 S`, `--verbose`. `playtest_match` also takes
`--map`, `--jobs`, `--seconds`, `--format 1v1|2v2|all`. `playtest_labyrinth` and
`playtest_pocket` take `--extreme` (positions at the full int32 range, which
trips UBSan today, see the findings).

Exit code 1 means a crash, a broken invariant, a replay that differed
(nondeterminism) or a mechanic that was never reached. The runs are
deterministic for a given seed. The pocket and wander libraries already build
with ASan/UBSan, and `-DGORGO_NET_SANITIZE=ON` does it for the rest.

## What is checked

- **Invariants** every few ticks: positions finite and on walkable ground, hp
  and clocks in range, Kleos never drops, unique ids, Standard counts agree,
  Minotaur/pocket state plausible and pack/unpack round trips.
- **Determinism:** a sample of games is replayed and compared.
- **Coverage:** every event type, every unit kind sown and killed, shield
  block, brute back hit, bash, Standards planted and lost, hero deaths and
  respawns, both factions winning, draws, Kleos-goal and clock endings, every
  `CommandResult`; every Minotaur mode and level, every pocket `Status`,
  overwatch, damage cap, cover, objective hold and reset, every `Submit` result.
- **Hostile input:** NaN/inf/huge targets, other players' unit ids, floods,
  garbage hero input, duplicate and flapping intruder ids.

## Guesses

"Dominant" means a strategy wins over 85% (match) or over 90% (pocket) against
everything, or is never caught. Stall means 90 s without a hit. Intruder speeds
and combat numbers in the pocket and labyrinth tools are invented. The scripted
strategies are crude, so read the numbers as relative, not as the final
balance.

## Findings from the first run (2026-12-15, main at 55ffe43)

Follow-up: findings 1 and 2 (overflows) are fixed (the harness no longer prints them without `--extreme`; 100 `--extreme` seeds run clean under UBSan), with regression tests that fail under UBSan without the fix, and `--extreme`
now runs clean. Findings 8 and 9 were tuned, see "Tuning" in `docs/pocket.md` and `docs/labyrinth.md`.

Bugs:

1. `Minotaur::step()` overflows int32 at `world/labyrinth/nav.cpp:301`
   (`in.x_cm - s_.x`) for intruder coordinates near INT32_MIN/MAX.
2. `Pocket::inside()` (`world/pocket/pocket.cpp:84`) overflows int64 for the
   same inputs. Both are UB under UBSan; fine only if the server clamps positions.

Prototype 0 (Sparta vs Thebes):

3. The Spartan hero dominates. Baseline, turtle and kite Spartans never lose to
   any Theban strategy; a kiting hero takes 0 deaths against 100+ units a
   match. Javelins (50 dmg, 45 m, 0.55 s) one-shot runners.
4. Thebes can only score Kleos by killing the hero or a Standard, so passive
   Theban strategies (turtle, hoard) lose without fighting, and Standards
   alone give Sparta Kleos (the `farm` strategy wins ~100% against passive
   opponents in about 250 s).
5. Bronze income is too high: a Theban who only sows ends with 200+ units and
   peaks over 400 alive at once.
6. About a third of matches between two trying strategies hold a 90 s stretch
   with no hit or kill, mostly turtles.
7. Mines have no effect except as a flat income count; no capture or contest.

Labyrinth:

8. Standing still at an entrance is safe (idle uncaught 97%); groups of four
   reach the chamber 99%; max escalation changes the sprinter goal rate only
   from 80% to 75%. 33 of 1200 entrances are deeper than `patrol_max_depth`.

Pocket:

9. Real-time players dominate the Argo: sprint wipes the Argo 98% of the time,
   swarm 100%, cover-hug 91%. The per-target damage cap absorbs 48% of Argo
   hits (focus fire and overwatch against a stationary target are mostly
   wasted).
