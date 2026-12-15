# Monster behavior data

Files: `assets/behavior/monsters_a.json`, `monsters_b.json`. Each is one JSON object keyed by monster
entity name (must exist in `assets/manifest.json`, faction `neutral`; keys unique across both files).
Validate with `python3 tools/assets/check_behavior.py` (non-zero exit on error, prints a per-tier table).

## Schema

```
"<entity>": {
  "tier": "legend|heroic|minor|common",
  "gait": "biped|quadruped|serpent|winged|hover|stationary|multi_headed|swimmer",
  "habitat": {"terrain": ["plain", ...], "regions": ["wild_", "polis_"], "water": "none|shore|sea", "nocturnal": false},
  "group": {"min": 1, "max": 1, "flock": false},
  "speed_mps": {"patrol": 1.5, "chase": 5.0, "return": 3.0},
  "aggro": {"aggro_m": 20, "leash_m": 35, "tether_m": 50, "reaggro_m": 12, "melee_m": 2.5},
  "pause_s": 3,
  "attack": {"kind": "melee|ranged|charge|stomp|breath|none", "range_m": 2.0, "windup_s": 0.8, "cooldown_s": 3.0, "damage": 40},
  "health": 1000,
  "notes": "free text"
}
```

| Field | Meaning (units) |
|---|---|
| tier | Map tier (`monsters[].tier` in map.json); `common` = ambient fauna |
| gait | Animation/locomotion family for the client animator |
| habitat.terrain | Names from `map.json` `terrain_types` (deep_sea, shallow_sea, beach, plain, forest, hill, mountain) |
| habitat.regions | Region-id prefixes (`wild_` matches wild_nw...; `labyrinth` is the labyrinth layer) |
| habitat.water | Relation to water: none, shore, sea |
| habitat.nocturnal | Only active at night |
| group | Spawn group size min..max; `flock` = members move as one |
| speed_mps | Metres per second in each server mode |
| aggro.* | Metres, see mapping below |
| pause_s | Pause at each waypoint, seconds (number or `[min, max]`) |
| attack | Range/damage are metres/HP; windup and cooldown seconds |
| health | Hit points |

## Mapping to `world/wander/wander.h`

Convert metres to integer centimetres with `round(x * 100)`; `Route.speed_cmps` = `speed_mps.patrol * 100`;
`pause_ticks` = `pause_s * tick_hz` (tick_hz default 20).

| Data field | C++ field | Note |
|---|---|---|
| speed_mps.patrol | `RouteConfig.speed_cmps` | `0 < v <= kMaxSpeedCmps (100000)` |
| pause_s | `RouteConfig.pause_ticks` / `pause_per_waypoint` | seconds * tick_hz |
| aggro.aggro_m | `AggroConfig.aggro_radius_cm` | > 0 |
| aggro.leash_m | `leash_radius_cm` | > aggro (hysteresis), <= kCoordLimit |
| aggro.tether_m | `tether_radius_cm` | > 0, <= kCoordLimit; data rule: >= leash |
| aggro.reaggro_m | `reaggro_radius_cm` | <= aggro |
| aggro.melee_m | `melee_radius_cm` | < aggro; data rule: model radius_m + 0.25 .. + 3 |
| (constant 1 m) | `snap_radius_cm` | 100; not a data field, must be > 0 |
| speed_mps.chase | `chase_speed_cmps` | 0 < v <= kMaxSpeedCmps; data rule: >= patrol |
| speed_mps.return | `return_speed_cmps` | must exceed patrol speed |

Attack, health, group, habitat, gait, tier are not part of `wander`; they belong to the combat, spawn and client layers.
The checker enforces exactly the clauses of `valid(AggroConfig, Route)` in `wander.cpp`, so a passing file loads server-side.
**Anchored monsters.** `speed_mps.patrol = 0` marks a fixed hazard or perch (Scylla, Charybdis, the Kraken, sirens' rock, roosts, statues). They have no `Route`, so `chase` may also be 0 and the `wander` clauses are not checked; the server treats `aggro_m` as a zone radius. Everything else must pass the clauses above.

## Client animator

`client/scripts/fps/monster_actor.gd`: `MonsterActor.apply_server_state(pos, yaw, mode, moving)`.
`mode` is `wander.Mode` (0 patrol, 1 chase, 2 return); `moving` is `PackedState.flags & kFlagMoving`.
The actor looks up the entity's behavior entry and picks:

- Locomotion speed reference: patrol -> `speed_mps.patrol`, chase -> `speed_mps.chase`, return -> `speed_mps.return`.
  Scale walk/run cycle playback by `actual_speed / reference` so feet match the ground; actual speed is the
  delta of interpolated `pos` per second.
- `moving == false` -> idle pose (waypoint pause); chase with `moving == false` (inside melee_m) -> attack stance.
- Gait chooses the rig behavior: `biped`/`quadruped` stride cycles; `serpent` sinusoidal body wave; `winged` flap with
  bob (flap rate rises in chase); `hover` bob only, no legs; `multi_headed` stride plus independent head sway;
  `swimmer` wave plus roll, clamped to water; `stationary` never translates, only idles and plays attack/turn-to-face.
- `yaw` is authoritative; smooth it with a turn rate (~360 deg/s biped, ~120 deg/s for giants) to hide 20 Hz snapping.
- Chase/return are dead-reckoned (`wander::extrapolate`) between server updates; patrol is recomputed exactly from the route.

## Tuning guidance by tier

Typical ranges (see the checker table for the current data):

| Tier | Patrol m/s | Chase m/s | Aggro m | Leash m | Notes |
|---|---|---|---|---|---|
| legend | 1-3 | 4-8 | 25-60 | 1.8-2.5x aggro | Rare, huge health; large tether so they cannot be kited home cheaply; long windups telegraph attacks |
| heroic | 1.5-3 | 5-9 | 15-35 | ~2x aggro | Roaming set-pieces; chase just under player sprint so fleeing works |
| minor | 1.5-3.5 | 5-10 | 10-30 | ~1.5-2x aggro | Plentiful, small groups; short leash so kiting resets quickly |
| common | 1-2 | 3-5.5 | 5-15 | 1.5-2x aggro | Ambient; flee-or-ignore, low damage |

General rules: keep `return > chase` ratio irrelevant but `return > patrol` mandatory (use ~1.5-2x patrol so the monster
rejoins its schedule quickly); `reaggro` about 60% of `aggro` to stop ping-pong at the boundary; `tether` about 1.2-2x
`leash`; `melee_m` about model radius + 0.5-1.5 m (reach), `attack.range_m` for melee at or just above `melee_m`.

## Server loader (`world/wander/behavior.h`)

- `load_behavior_dir(dir, map<string, MonsterBehavior>&, &err)` reads every `monsters_*.json` in `dir` with a strict built-in
  JSON parser (no trailing garbage/commas, duplicate keys rejected, depth limit 64). Metres/seconds become integers via
  `to_hundredths` (round half away from zero; same as `to_cm` in `check_behavior.py` except exact .5 ties, which Python rounds
  to even and no data value hits). Non-anchored entries must pass `valid(AggroConfig, Route)`; the first problem is returned in
  `err` as `file: entity: message`. Only the JSON-to-integer step uses floating point; `MonsterBehavior` is all integers
  (speeds cm/s, radii cm, attack windup/cooldown and pause in hundredths of a second).
- `plan_spawns(map.json, behaviors, seed, SpawnPlan&, &err)` returns a `SpawnPlan`:
  - `spawns`: map monsters with a `route` -> `RouteConfig` (waypoints m -> cm, speed = `speed_mps.patrol`, `tick_hz` 20,
    pause = `pause_s * 20` ticks; a `[min,max]` pause becomes seeded `pause_per_waypoint`), `AggroConfig`, validated `Route`,
    per-monster `seed` (`splitmix64(seed ^ splitmix64(agent_id * golden)`) and `start_index` (`Route::start_index(seed)` for
    `"seeded"`, or the literal index, found by deterministically re-deriving the seed). `agent_id` = 1 + index in `monsters[]`.
  - `zones`: anchored behaviours (patrol 0) with a `position`: `ZoneSpec{pos, radius_cm = aggro radius}`.
  - `labyrinth`: monsters on the `labyrinth` layer/home (the minotaur), `LabyrinthSpec` with `labyrinth = true`.
  - `lairs`: position-only monsters whose behaviour is mobile (patrol > 0, no `route`): `LairSpec{pos, wander_radius_cm =
    tether radius, seed}`. The monster lives at the lair and wanders within its tether radius of it (e.g. chimaera, sea serpents,
    giant crab on troy_proto). Seed derived like routed spawns. See Lair wander below for how they move.
- Lair wander (`world/wander/lair.h`): `make_lair(LairSpec, ground, &err)` builds a `LairWander`, an integer-only pure function of
  (config, seed, tick) like `Route`. One round trip per fixed slot: out to a seeded point inside the wander radius (rejection
  sampling in the disc, up to 16 tries), pause (the behaviour's minimum `pause_s`), back, then rest at the centre until the
  slot ends; slot = 2 * (ceil(radius * hz / speed) + pause) ticks, and each monster has a seeded phase. With a `GroundMask`
  (`load_ground_mask(map.json, kLand | kSea, ...)`: sea monsters on `sailable` tiles, land monsters on walkable, non-sailable
  tiles) every leg is probed each metre, so a monster stays on its ground to within 1 m. `lair_state(...)` packs the result
  as a `PackedState` (patrol mode). The Godot client mirrors it bit for bit (`client/godot_map/monsters/lair_wander.gd`);
  `lair_tests --vectors` prints the vector table that `lair_vectors.inc` and `run_monsters_tests.gd` both pin.
- Behaviour lookup: each map monster's `behavior` field names its entry in `assets/behavior` directly; there is no
  species/id guessing.
- Errors (return false, never crash): unreadable/malformed files, a monster with a missing/non-string `behavior` field or one
  naming a nonexistent entry (message has the monster id and behaviour name), a mobile behaviour with neither route nor position,
  an anchored/lair monster without a valid position, an anchored behaviour with a route, open routes, bad waypoints/start_index, and anything `Route::make`/`valid` rejects.
- Tests: `world/wander/behavior_tests.cpp` (ctest `behavior_tests`) runs against the real assets and `maps/crete_proto/map.json` and `maps/troy_proto/map.json`.

## One seed scheme

A map monster with a canonical `seed` string gets route seed `effective_route_seed(seed, match_seed)` in both `plan_spawns` (C++) and the Godot builder; without one, the plan derives it from the match seed and agent id. Per-waypoint random pauses (`[min,max]`) are planned by C++ only; the Godot builder uses the minimum, so use scalar pauses for monsters that must match across both.

## Server behaviour (aggro)

`game/monsters.h` `MonsterHost::step` drives the aggro numbers above: `aggro_m`, `leash_m`, `tether_m`, `reaggro_m`, `melee_m` and the three speeds select patrol/chase/return as in `wander::Agent`; `attack.kind/range_m/windup_s/cooldown_s/damage` set the strike cycle and its shape (projectile, cone, ring, charge; see docs/network.md). Lair monsters use the same machine around their lair schedule. Anchored monsters (patrol 0) strike anything within `attack.range_m` of their position; `aggro_m` is only their zone radius for clients.
