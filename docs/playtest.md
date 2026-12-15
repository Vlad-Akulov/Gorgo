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

## Re-run after PR 35 (economy, contested mines) and real pocket damage

Prototype 0, same bots (3 seeds, 216 matches):

| | before | after |
|---|---|---|
| Sparta / Thebes wins | 68% / 26% | 49% / 45% |
| Strategies that never lose | baseline, turtle, kite | none (kite 81%, baseline 77%, turtle 73%) |
| Thebes `herohunt` | 31% | 98% overall, 0% to 17% loss only against baseline Sparta |
| Peak Theban units alive | 444 | 730 |
| 90 s stalls (both sides trying) | 30% | 24% |

Mines now change hands (80 events in a 1v1 sweep). The balance moved from a
hero blowout to a Theban horde that wins by hunting the hero; unit count is
still extreme, so Bronze or sow caps are still worth a look. The harness now
learns javelin damage from the data instead of assuming 50.

Pocket, with intruders hitting for 30 (guess: 11-tick cooldown, 100 hp, 5 s
respawn) and dying to the Argo's reported hits: sprint, cover-hug and swarm
still wipe the Argo in 97-100% of games, and the Argo kills about 0.2
intruders per game except against a stationary target. Added a `loiter`
intruder (unarmed, contests the objective) so the hold reset stays covered.

## Re-run after PR 38 (Argo and Minotaur rebalance) and PR 45 (pop cap, hero-kill reward)

Prototype 0 (3 seeds, 216 matches): Sparta 51% / Thebes 43% (was 49 / 45).
Peak Theban units alive fell from 730 to 160. No strategy dominates, but
baseline Thebes beats most Sparta strategies (88% against baseline Sparta
included), and 24% of matches still contain a 90 s stretch with no hit or kill.
Units with a move order sat still for 708 unit-seconds in total, up from 335,
which is worth a look at pathing around the new pop-capped crowds.

Minotaur: escalation now matters. A sprinter reaches the chamber 77% of the
time at level 0 and 52% at level 5 (was 80% to 75%); sneakers go from 72% to
37%. Standing still at an entrance is still safe (93% uncaught), and groups of
four reach the chamber 98% of games. The int32 overflow in `nav.cpp:301`
remains under `--extreme`.

Pocket: sprint, cover-hug and swarm intruders still wipe the Argo in 96-100%
of games. A `wanderer` Argo strategy was added to keep "hold reset because the
unit left" covered.

## Pocket intruder damage sweep (`--shot-damage`)

Intruders are killable (100 hp, 5 s respawn) and `playtest_pocket --shot-damage N`
sets what one intruder shot does (default 30, a javelin; the first harness used
6). Argo win / wiped / expired %, averaged over the six active Argo strategies
(idle and spam-invalid left out), 40 seeds:

| intruder | dmg 6 | dmg 30 |
|---|---|---|
| sprint | 37 / 46 / 18 | 0 / 100 / 0 |
| camp | 39 / 25 / 36 | 0 / 67 / 33 |
| snipe | 70 / 10 / 20 | 40 / 23 / 36 |
| cover-hug | 50 / 37 / 12 | 1 / 99 / 0 |
| in-out | 74 / 0 / 26 | 73 / 3 / 23 |
| swarm | 0 / 100 / 0 | 0 / 100 / 0 |
| still, loiter | 58 / 0 / 42, 73 / 0 / 27 | same |
| degenerate | 0 / 0 / 100 | same |

At 6 damage the Argo can win most fights except a swarm; at 30 any intruder who
walks at it wins. Swarm wipes the Argo at either setting.

## Re-run on main 434a6ce (PRs 46, 48, 49: pocket balance, move-order fix, javelin 33)

Prototype 0 (3 seeds, 216 matches): Sparta 53% / Thebes 41% (was 51 / 43).
Stalls: 22% of matches have a 90 s stretch with no hit or kill (was 24%).
Unit-seconds stuck with a move order fell from 708 to 308. Peak units alive 160.
Baseline Sparta now beats baseline Thebes 50% (was 0%). No strategy is
flagged dominant; no mechanic is unreached.

Minotaur: the idle and group "dominant" findings are gone. Sprinter reaches
the chamber 83% at level 0 and 48% at level 5; sneaker 77% to 12%, so
escalation now punishes the quiet approach hardest. 6 of 240 entrances sit
deeper than `patrol_max_depth`.

Pocket (40 seeds, damage 30, Argo win / wiped / expired % over active Argo
strategies): sprint 42/41/17 (was 0/100/0), camp 47/19/34, snipe 69/5/26,
cover-hug 48/35/18, in-out 73/0/27, swarm 0/100/0, still 57/0/43, loiter
70/0/30. Only the swarm is still decided.

## Roaming monsters (`playtest_match --monsters`)

`playtest_match --monsters game/tests/data/arena_monsters.json --map game/tests/data/test_arena.json
[--monster-damage-pct N]` drives the server's `MonsterHost` beside the Sim the way
`GameServer::step_monsters` does (heroes without respawn shield and Theban units
are targets). It reports hits on heroes and units, heroes and units killed by
monsters, aggro starts and the longest unbroken chase and return per monster.
First sweep (3 seeds, 216 matches per row, test arena, PR 55 on main):

| | no monsters | damage 30% | damage 100% |
|---|---|---|---|
| Sparta / Thebes wins | 60 / 34 | 27 / 73 | 21 / 79 |
| idle Theban wins | about 0 | 54% | 60% |
| heroes killed by monsters / all hero deaths | | 1916 / 3435 | 3149 / 4400 |
| units killed by monsters | | 821 | 3715 |
| stalls over 90 s | 63 | 25 | 23 |

Findings:

1. Neutral monsters hand Thebes Kleos: a hero killed by a monster counts as a
   hero kill (25 Kleos), so an idle Theban wins 54-60% of matches just by
   waiting while the chimaera next to the Spartan start kills the hero again
   and again. Idle versus idle is no longer a draw. At 30% damage the hero
   still dies about 1900 times in 216 matches. (Partly the fixture: the hero
   start is inside the near chimaera's aggro. The rule that monster kills
   score for Thebes is a design question.)
2. Monsters spend very long out of patrol: `chimaera_near` held one chase for
   406 s, `wolves` 354 s, at 100% damage. Return phases are short (13-24 s), so
   it is chasing, not stuck returning, but whether a chase that long is wanted
   (targets keep respawning inside the leash) is for the monster owner.
3. `harpies_roost` never entered chase in any match; it is out of reach of
   every bot in this arena.
4. Theban units killed by monsters stay listed at hp 0 until the next sim tick
   (replicated clamped to 0). Harmless but visible.
