# Gorgo prototype 0: one shared map, a shooter and an RTS

> **Adding docs for a new feature?** Put them in `docs/features/<name>.md`, not at the end of this file (see `docs/features/README.md`). Appending here makes every parallel PR conflict.

The goal of the first prototype is to find out whether the central idea works:
two people playing different genres in the same live world, each affecting the
other. Nothing else is in scope.

## Scope

- **Two factions.** Sparta plays a first-person shooter. Thebes plays an RTS.
  Athens, the Argo and the rest come later; the design doc covers them.
- **One shared map.** There is a single map with a single set of entities.
  Both players see the same world through their own camera and controls. There
  are no per-faction slices or instances.
- **A short match.** About ten minutes, two to four players (extra seats are
  filled by simple bots so the match is always playable), ending on a public
  goal.
- **Placeholder art.** Simple shapes and flat colours. The look is worked out
  later through playable demos, not concept art.

### What each player does

**Sparta (shooter).** Moves in first person across the map, fights Theban
units, and plants a Standard on the map's chokepoint. A Standard is a building
that Thebes can see and attack. Kills and a held Standard earn Kleos.

**Thebes (RTS).** Sees the map from above, gathers Bronze, sows tooth fields to
raise units, and sends them at things. The same unit types the Spartan fights
in first person.

### The handshake that makes it work

The Spartan's bullets damage the same unit records the Theban commands. The
Theban's units attack the same Standard the Spartan plants. Everything either
player does is a change to the one shared world held by the server.

## Architecture

```
  Godot client (Sparta)      Godot client (Thebes)
        |  localhost UDP           |  localhost UDP
  gorgo_client_bridge        gorgo_client_bridge       (C++, our netcode)
        |                          |
        +--------- internet -------+
                       |
                 gorgo_server  (C++: our netcode + game simulation)
```

- `gorgo_server` owns the world and ticks at 60 Hz. Clients send intents (move
  input, fire, an order to a group of units). The server validates them and
  changes the world. This is the model in [network.md](network.md).
- Each client runs a small C++ bridge that speaks our protocol to the server
  and talks to Godot over localhost. This keeps all the netcode in one
  well-tested place for the prototype. Replacing the bridge with a native
  Godot extension is a later step and does not change the protocol.
- The server sends the shooter 60 snapshots a second and the RTS player 20,
  using the per-client send rates already in the network layer. Each client
  only receives what its faction can see.

## Interfaces for the other work streams

Everything below is version 0, and it can change if it gets in someone's way.
Tell the owner of this document.

### Entities (what the server replicates)

All positions are on a flat ground plane to start with. Units are in
centimetres from the map's origin, stored as signed 32 bit integers, so no
floating point differences can creep in between server and clients. Angles are
a full turn in 256 steps (heading) or 65536 steps (yaw).

| Name | Faction | Notes |
|---|---|---|
| `spartan_hero` | Sparta | The player's body. One per Spartan player. |
| `theban_runner` | Thebes | Cheap, fast, dies in one hit. |
| `theban_shieldwall` | Thebes | Holds ground; must be flanked. |
| `theban_brute` | Thebes | Slow, armoured, weak spot on the back. |
| `lambda_standard` | Sparta | A building that holds a region. |
| `tooth_field` | Thebes | A building that raises units. |
| `bronze_mine` | neutral | A resource node. |

More names will be added; a model that is not in this list will not appear.

### Assets (for the asset work stream)

- Format: binary glTF 2.0 (`.glb`), one file per entity name above.
- Path: `assets/models/<entity_name>.glb`.
- Scale and orientation (Godot's convention): 1 unit is 1 metre, Y is up, and
  the model faces -Z. The origin is at ground level, at the centre of the
  footprint.
- Keep each model under 5,000 triangles and use at most two materials, flat
  colours only. A single material is better.
- Add one line per model to `assets/manifest.json`:
  `{"entity": "theban_runner", "file": "models/theban_runner.glb",
  "height_m": 1.7, "radius_m": 0.4}`. The radius is the size of the ground
  footprint and is used for collision.
- Animation clips are optional in prototype 0. If there are any, name them
  `idle`, `move`, `attack` and `death`.

### The map (for the map work stream)

- Format: JSON, one file per map, `maps/<map_name>.json`. The server loads it
  at start. The map is one grid shared by every faction.
- Fields:

```
{
  "format": 1,
  "name": "string",
  "seed": 12345,
  "tile_size_m": 4,
  "width": 64,
  "height": 64,
  "terrain": ["<width characters>", ...],     // height rows, one character per tile
  "legend": { "G": {"name": "grass", "walkable": true, "cover": 0},
              "F": {"name": "forest", "walkable": true, "cover": 1},
              "M": {"name": "mountain", "walkable": false},
              "W": {"name": "water", "walkable": false} },
  "regions": ["<width characters>", ...],     // same shape; one character per tile
  "region_info": { "a": {"name": "Cadmea", "kind": "polis"}, ... },
  "starts": { "sparta": [x, y], "thebes": [x, y] },            // in tiles
  "features": [ {"type": "chokepoint" | "bronze_mine" | "sanctuary" | ..., "x": 0, "y": 0, "region": "a"} ]
}
```

- Rules a map must satisfy: every start can reach every other start by walking,
  the two starts are about the same distance from the central chokepoint, and
  at least two `bronze_mine` features are within reach of the Theban start.
- The map is a single connected world. Regions are labels on tiles of that one
  grid, not separate maps.
- Maps up to 256 by 256 tiles are supported.

### Not decided yet

Terrain height, vertical movement beyond jumping, and doors or interiors. The
prototype's ground is flat.

## Build order

1. Game server: the world, the 60 Hz simulation, units, the Standard, combat.
   Proven by bot clients over the real network layer, with no graphics.
2. The bridge, then a Godot client with both views, run in the cloud under a
   virtual display so its output can be checked.
3. Match flow: bots filling empty seats, Kleos, the public goal.
4. Replace placeholder art with whatever the asset stream has produced.

## Hero prediction (netcode pass 4, first part)

The Spartan's own hero is predicted on the client with the same `hero_step()` the server runs (`game/src/sim.cpp`), so there is a single movement implementation. The server applies the hero's inputs one per tick *in sequence order* (a few extra per second when a backlog has built up, at most about 17% faster than real time; with an empty queue the hero stands still and its buttons stay held), so movement depends on the input sequence and never on arrival times. The hero's replicated state (`HeroState`, now 32 bytes) carries the last applied input seq and the movement state not otherwise visible (vertical speed, dash time left, bash cooldown). `HeroPredictor` (`game/predictor.h`) stamps one input per local 60 Hz tick, and on each snapshot replays the inputs the server has not applied yet on top of the server's state: an error under 2 cm is ignored, under 1.5 m is slid away over about 100 ms, larger snaps. Measured over an 80 ms round trip with 3% loss, a jittery link and 40 s of walking, jumping and bashing: worst correction 0.9 cm, no frame moved more than a bash dash, final gap to the server 0.0 cm. Not covered yet: prediction of firing effects, lag compensation for hits (server rewind), the RTS side.
Known limitations: a client that sends inputs faster than real time gains the drain allowance (about 17%); proper rate limiting belongs to the later anti-cheat pass.

## Balance

Measured with `gorgo_balance` (`game/tools/balance_sim.cpp`), which plays bot-vs-bot matches headless on `maps/proto0.json`:

    gorgo_balance --matches 200 [--seed0 N]        win rates, kills, length, hero deaths, Standards, Bronze
    gorgo_balance --rush --skill 0.3 [--wave 8]    one Theban wave against a hero of the given skill

Bots are deterministic per seed. A seed picks a playstyle (`BotStyle`): Spartan aim skill, retreat threshold, hold distances, plant-first or hunt; Theban wave size (6 to 10), order period, flank or not, how often a brute is raised. Seed 0 is the reference style.

Before tuning (40 matches, the original numbers): the Spartan won 100% of matches, the hero died 0 times, and even a careless hero cleared a Theban wave of 8 every time.

Current results (480 matches over four seed ranges, goal 180 Kleos, 600 s clock): Sparta 54%, Thebes 46%, mean length about 400 s (68% end on the Kleos goal, the rest on the clock), about 80 kills, 1.4 hero deaths, 1.1 Standards planted. Rush of 8 mixed units against the Spartan bot: skill 1.0 survives and kills at least three quarters in 10 of 12 trials, skill 0.6 in 9 of 12, skill 0.3 in 5 of 12.

What changed and why:

| Number | Before | After | Why |
|---|---|---|---|
| Javelin damage / period | 50 / 0.55 s | 30 / 0.75 s | At 50 the hero one-shot runners from across the map and never died. |
| Shield stops from the front | x0.25 | x0.4 | The block is still real but the shieldwall can be worn down. |
| Bash cooldown | 1.8 s | 2.5 s | Bash is the answer to a swarm and to shields; it should be a decision. |
| Runner | hp 30, 7.5 m/s, 8 dmg | hp 40, 10.5 m/s, 10 dmg | Faster than the hero (9 m/s) so it cannot be kited, takes two javelins. The Doom rush. |
| Shieldwall hp | 150 | 200 | Holds a line for several javelins. |
| Brute hp | 300 | 400 | Anchor: slow (3.5 m/s) but worth a bash and a flank. |
| Spartan Kleos per kill | 1 / 2 / 4 | 1 / 1 / 2 | Farming units was most of the score and made the Spartan win by killing alone. |
| Kleos for killing the hero / a Standard | 25 / 10 | 60 / 25 | The Thebans' route to the goal is catching the hero. |
| Kleos goal | 150 | 180 | Longer matches, closer finishes. |
| Theban base Bronze | 3 / s | 4 / s | Little effect: production (two tooth fields) is the limit, not Bronze. |

Bot changes that mattered most: the Spartan bot now picks targets (runners first, and not a shield held up to it when something softer is in range), bashes whenever it is swarmed, retreats below a threshold, and aims with an error that grows as skill drops. The Theban bot now sends waves: units gather at home, march to a staging point 60 m short of the goal (so a runner and a brute arrive together instead of one at a time), runners swing wide while shields and brutes take the front, then everything attack-moves in together.

Known gaps: the Spartan bot plants a Standard about once per match and does not replant (about 1.1 per match), so the Standard is a minor Kleos source in bot matches; humans will use it more. Win rates between 54 and 67% were seen between seed ranges during tuning, so a margin of a few points is noise, not signal. Client code that hard-codes unit hit points (`[30, 150, 300]` in `client/scripts/net.gd` and `fps_view.gd`) needs to become `[40, 200, 400]`.

### Theban economy (round 3)

What was measured first: with bots, Theban Bronze in hand stayed at 12 to 26 all match (it is spent as fast as it arrives, 4,300 per match), so income, not production, was already the limit. The 2,000 to 3,400 Bronze seen in the live RTS test came from a scripted driver that barely sowed, not from the economy. The change is therefore about choices and pressure, not about cutting a number:

| Number | Before | After | Why |
|---|---|---|---|
| Base income | 4 / s | 3 / s | Mines should matter more than the base. |
| Per mine owned | 2 / s, 4 mines fixed = 12 / s | 1.5 / s, starts with the Theban half's mines (9 / s with 4) | Mines can now be won and lost. |
| Mines | Theban half's mines always Theban | Owned by Thebes or nobody. Theban units standing at a mine that is nobody's with no hero within 8 m claim it in 6 s; the hero alone at a Theban mine strips it in 4 s (Sparta +3 Kleos). Both present: nothing changes. | The far half's mines are a real expansion target, and the hero has a way to hurt the economy that is not killing units. |
| Sow queue | 5 | 4 | Less banked production. |
| Tooth fields | 2 fixed | `Build` command: 90 Bronze, within 30 m of an own field or unit, 10 s to raise, up to 4 fields | Spend on production capacity (a third field) or on units; a field is a target the hero can destroy. |

Bot-vs-bot after the change (200 to 250 matches per seed range): Sparta 52%, 47%, 51% across three ranges (Thebes 48, 53, 49%), 380 to 395 s mean length, 1.6 hero deaths, 1.3 to 1.4 mines raided and 3.5 to 3.8 claimed per match, Bronze in hand 24 to 27 at 2 minutes and 11 to 16 later. Rush test at skill 0.6: 9 of 12. New bot behaviour: half of the Theban styles build a third field at 150 Bronze and send two runners to claim far mines; 60% of Spartan styles go and stand on Theban mines once a Standard is down (`BotStyle::expand`, `BotStyle::raid`).

Wire changes: `NodeState` grows from 8 to 12 bytes (`owner`, `progress` percent toward the next change); bridge `nodes` entries are `[id, x, y, owner, progress]`; new event `mine_changed` (`a` node id, `b` new owner faction); `Command::Type::Build = 5` with `target` the position (replies: `ok`, `invalid` for a bad spot, too many fields or too far from own things, `cannot_afford`); a tooth field being raised has flag `0x20` and `progress` = percent built, and refuses `sow` until done. The Theban player's replicated state carries income in tenths of Bronze per second in `reserved[0..1]` (little endian); the bridge `me` object has it as `income` (Bronze per second).

Client work this needs (not done here): the RTS HUD should show income (`me.income` in the bridge world message), a Build button with a placement click, mine owner and capture progress rings, and a flag for fields under construction. Event `mine_changed` can drive a short toast.



## Balance round 4

Input: the bot playtest harness (`docs/playtest.md`, PR 36) after the round-3 economy. Findings: the Theban
`herohunt` strategy won 98-100% (only baseline Sparta beat it), live Theban units peaked at 365-730, and about a
quarter of matches had a 90 s stretch with no hit. Numbers below are `playtest_match --seeds 6 --format all`
(432 matches) and `gorgo_balance` (100-150 matches per seed range). The scripted strategies are crude, so read the
numbers as relative.

| Change | Before | After | Why |
|---|---|---|---|
| Theban population cap (live plus queued) | none | 80 per player | Peak units alive 365+, Bronze piled up. Sow is refused with `PopulationCap`; `me.pop` / `me.pop_cap` tell the client. |
| Kleos for killing the hero | 60 every time | 40, then 26, 12, then 4 (shrinks 14 per death this match) | `herohunt` farmed 3 deaths for the goal in about a minute. A reward that shrinks makes hunting the hero a tempo play, not a win condition. |
| Hero respawn | 5 s | 5 s plus 1.5 s per earlier death (max 12 s), 3 s protection after respawning (units ignore a protected hero) | Stops a camped respawn from chaining deaths. |
| Kleos for destroying a Standard | 35 (25 before round 3 tuning) | 50 | Gives Thebes a real objective once hero kills are worth less. |
| Standard hp | 400 | 500 | A defended Standard should survive one wave. |

Results (Sparta win rate, all strategies):

| Measure | Before | After |
|---|---|---|
| `herohunt` win rate (all Sparta strategies) | 98-100% | 74% (50-58% against the Spartan strategies that fight) |
| Sparta overall (harness, 1v1 and 2v2) | 50% | 52% (Thebes 42%, 6% draws) |
| `gorgo_balance` Sparta / Thebes | 52 / 48 | 47 / 53 (seeds 1: 47, 5000: 47, 9000: 52) |
| Peak live Theban units | 365 (1v1) | 80 per player (160 in 2v2) |
| Strategies flagged "dominant" by the harness | herohunt | none |

Not done, on purpose:

- **Stalls.** I tried a Kleos trickle from held mines and a pressure multiplier that speeds up Kleos after 300 s.
  Both made an idle Theban win 38-69% of matches by doing nothing, so I removed them. Stalls are still 102 of 432
  matches, about 24%; that matches the share of matches where the Theban plays `idle` or `chaos` (2 of 8
  strategies, 25%), so I believe they are matches where one side is not trying, not a flaw in the rules. I did
  not verify that per match. A real fix needs a reason for a trying turtle to leave home, which is a design call.
- Once a Theban player hits the cap, Bronze piles up (24 / 28 / 208 / 471 in hand at 120 / 240 / 360 / 480 s in
  bot matches). The player should have something to spend on; options are upgrades or more tooth fields.

## Units that never finished a move order

The playtest harness (`docs/playtest.md`) counts unit-seconds a unit has a Move/AttackMove order and is not moving
(335 before the population cap, 571 to 727 after). Instrumenting a scratch run (1v1, 4 seeds, all strategies) gave
these causes, in unit-seconds of not moving with an open order:

| Cause | Before fix |
|---|---|
| Path finished 1.5-6 m from a walkable goal that other units already stand on (crowd at the goal) | 364 |
| Within 1.5 m of the goal but the order was never closed (the early `return` while waiting to repath skipped the arrival check for 1.0-1.5 m) | 136 |
| Goal inside a wall, water or off the map: path ends at the nearest ground, which is never within 1.5 m, so the order stayed open and A* ran every 0.5 s forever | 109 |
| Path finished far from the goal, repath due | 40 |

Fixes (`game/src/sim.cpp`):

- The goal is snapped to the nearest walkable ground when the order is given.
- The arrival check comes first, before any repath wait.
- A unit that makes less than a quarter of its nominal speed in net displacement over 0.4 s windows is stalled
  (net displacement, because a unit shoving into a crowd moves every tick and is pushed back every tick). Stalled for
  1.2 s within 10 m of its goal counts as arrived (the destination is full); stalled for 4 s anywhere gives the order up.

Result: stretches of 2 s or longer with an open order and no movement went from many (52 s even at the 3 s threshold,
and 11 of 60 brutes still open after 150 s in the crowd test) to none. The harness figure also counts the 1.2 s each
unit now waits before it accepts that the destination is full, so a small residual is expected. Regression tests:
`sim_a_crowd_ordered_through_the_chokepoint_arrives_and_nobody_is_stuck` (60 mixed units to the chokepoint, all done
in 29 s; fails on the old code) and `sim_a_move_order_into_a_wall_ends_at_the_nearest_ground`.

Side effect: with units finishing their orders and re-aggroing (Idle units look 30 m, AttackMove units 20 m) and
no longer standing in crowds, the Thebans got stronger. `gorgo_balance --matches 150` over seed ranges 1, 5000 and
9000 went from Sparta 48 / 46 / 50% to 37 / 37 / 43%. The hero javelin damage went from 30 to 33 to compensate: 43 /
47 / 50%. Runner time-to-kill is unchanged (40 hp, two javelins); a Shieldwall front-block hit now takes 13 instead
of 12, a Brute needs the same number of hits (400 hp from the back, ×3).

Harness (`playtest_match --seeds 6 --format 1v1`, same build with and without the fix): unit-seconds with an open
move order and no movement 901 before, 397 after; the stall figure is unchanged (54 of 216 matches), so it is not a
pathing problem.

## Balance round 5

Playtest feedback: the hero could not out-run enemies and a single Shieldwall was nearly immune to the javelin, so "hunt the hero" won almost every time.

- Hero speed 9 → 12 m/s. The fastest unit (Runner) is 10.5, so one enemy can never catch a walking hero. Two tests prove it.
- Shieldwall: a javelin from the front now does 55% damage (was almost nothing), from behind double. A bash breaks the shield for 3 s: full damage and half speed meanwhile. A lone Shieldwall takes about 8.4 s front-on and 2.3 s from behind.
- Client constants that mirror hero speed (fake-world movement in `net.gd`, viewmodel bob in `fps_view.gd`) are updated.

Measured with `playtest_match` (1v1, 8 seeds, Release): Sparta 58%, Thebes 36%. Thebes herohunt win rate stays at 50% (was 50% on 3 seeds), so scripted herohunt was already not at 90%; the human complaint is mostly unit spam, which the workers/economy redesign addresses next.

## Balance round 6: workers and the mine economy

Playtest feedback: Thebes spammed units and had no economy to manage. Now Bronze comes from workers.

- New unit **Worker** (kind 4, key 4): 12 Bronze, 40 hp, speed 5.5, no attack, counts toward the pop cap of 80. Model `theban_sower`.
- Income = 2 Bronze/s flat + 1.5 Bronze/s for each worker standing within 8 m of a Theban-owned mine, at most 3 workers paying per mine. Owning a mine pays nothing by itself.
- An idle worker walks to the nearest owned mine that has a free slot and stays. The player can still order workers around; an idle one goes back to work. Workers never aggro or fight, so the Spartan javelin kills them and that starves Thebes.
- Bots raise 5 workers early and 8 later and keep them out of attack waves; the playtest strategies buy 6 workers first.
- Measured (playtest_match, 1v1, 8 seeds, Release): Sparta 60%, Thebes 34%, scripted herohunt 52% (was 50% before, baseline still strongest vs. Sparta strategies).

## Village towers

Playtest feedback: the Spartan could ransack the Theban village in one dash. Each Theban player now starts with two **towers** (building kind 3, 900 hp) on either side of the approach, 13 m off the tooth fields. A tower fires at a hero within 32 m with a clear line, 9 damage every 1.4 s (a hero has 100 hp), and can be destroyed with javelins (+15 Kleos like a field). Bots and the playtest ignore them. Client: tower model in both views. Fixed: the Worker sow button failed in the RTS view ("index 4 out of range": `MAX_HP` and the sow cost table lacked kind 4).

## Seasons, objectives and the shop (build-up opening)

Source: `game/include/gorgo/game/trade.h`, `game/src/trade.cpp`. Every number is in `TradeConfig` (`SimConfig::trade`); all are guesses to tune.

- **Seasons.** A season lasts 180 s. Seasons 1 and 2 are the build-up (about 6 minutes). In the build-up Thebes cannot sow Shieldwalls or Brutes (`Locked`) unless it bought that drill at the shop. From season 3 everything is open.
- **Shrines (neutral objectives).** 5 shrines on the Spartan half. The Spartan hero standing within 5 m for 6 s, with no Theban unit within 8 m, takes it: +30 drachma, +3 Kleos, then it rests 100 s. A contested shrine's progress drains. Killing a Theban unit pays 2 drachma.
- **The shop is the Corinthian Exchange**, a neutral merchant town (stalls, awnings, a banner pole and idle merchants; `client/scripts/merchant_town.gd`) near the chokepoint. It sells to both sides and is lootable late. The catalogue is `kItems` in `game/src/trade.cpp`, mirrored for the client in `client/scripts/shop_items.gd`. Every level has a price and a season in which it goes on sale (later tiers cost more and come later).
  - Spartan, Drachma, hero within 8 m (keys 1-9): Linothorax +20 hp (5 levels, 40 70 110 170 250, from seasons 1 1 2 3 4), Whetted javelin +6 damage (5, 50..260), Throwing strap -8% cooldown (5, 40..250), Bronze greaves -6% damage taken, not from tower bolts (4, 60 100 160 240, seasons 1 2 3 4), Healing salve +1 hp/s after 4 s unhurt (3, 70 120 190), Ram shield +25% bash damage (3, 50 90 150), Merchant's eye +10% Drachma from every source (3, 60 110 180, seasons 2 3 4), Hearth vow -15% respawn time (3, 50 90 150), Long cord +6 m javelin range (3, 50 90 150).
  - Thebes, Bronze, a living unit within 8 m: Shield drill 150, Brute drill 250 (one level each; Shieldwalls and Brutes are locked in the build-up without them), Forced march +5% unit speed (3, 120 180 260), Bronze plates +15% unit hp (3, 150 220 300). Upgrades apply to units sown afterwards.
  - **Standing:** every 40 paid across the counter takes 1% off later prices, up to 15% (`standing_spend_per_pct`, `standing_max_pct`), for either side. Prices still go into the till.
- **Looting.** From season 4 the Spartan at the shop can send `loot`: takes 60% of the till as drachma, +10 Kleos, and the shop closes for 90 s (no buying).
- **Wire.** Commands `{"type":"buy","item":id}` and `{"type":"loot"}`. Item ids: 1 hero hp, 2 javelin dmg, 3 javelin speed, 4 armor, 5 regen, 6 bash, 7 spoils, 8 respawn, 9 range, 11 shieldwall drill, 12 brute drill, 13 forced march, 14 bronze plates. World JSON `me` carries `drachma`, `standing`, for the Spartan `lv` (levels of items 1..9) and for Thebes the four item levels, plus `shrines` and `shop`. Entity types 9 (shrine) and 10 (shop) reuse `NodeState`.
- **Client:** Spartan HUD shows drachma, season, shrine and shop markers and the buy list near the shop (keys 1 2 3, L loots). Thebes has shop buttons under the field panel and G sends the selected units to the shop.
- **Not built yet:** a Theban bot that visits the shop, the Theban tower (prototype thread).

## More neutral objectives (beasts, relic, riddle)

Source: `game/include/gorgo/game/objectives.h`, `game/src/objectives.cpp`; all numbers in `ObjectiveConfig` (`SimConfig::objectives`), all guesses. They pay the Spartan hero Drachma and Kleos, in the build-up and after. The server's roaming `MonsterHost` monsters stay decoration: their state is a pure function of (seed, tick) and nothing can hurt them, so killable beasts live in the sim instead.

- **Bounty beasts** (4): pace around their home, charge a hero within 12 m (leash 28 m from home), bite 8 hp every 1.2 s within 2 m. Speed 6 m/s, a hero runs at 12. 90 hp (three javelins). Kill: +15 Drachma, +1 Kleos; back after 60 s. A beast's bite never gives Thebes Kleos.
- **Relic** (fetch quest): a golden relic in a nook of the mountains on the east side (opens to the south). Touch it to carry it (dying drops it; it goes home after 20 s on the ground). Bring it to the open shop: +60 Drachma, +5 Kleos, then it rests 120 s.
- **Riddle** (puzzle): three stones in a row on the west side, stepped on in order 1, 2, 3 within 45 s. A wrong stone or the timeout starts over. Solved: +80 Drachma, +5 Kleos, rests 150 s.
- **Wire:** entity type 11 (`NodeState` layout, `owner` = kind: 1 beast, 2 relic, 3 stone). Beast: progress = hp %, aux0 = dead, aux1 = chasing. Relic: progress = carried, aux0 = resting. Stone: progress = its number, aux0 = lit, aux1 = riddle resting. Bridge world JSON `"objectives":[[id,kind,x,y,progress,aux0,aux1],...]`; event `objective_done`.
- **Client:** Spartan HUD markers (red beasts with hp, cyan relic, numbered stones) with 3D placeholders, a carry prompt; Thebes sees plain markers on the map. Live check: `client/tests/e2e_objectives.gd` (walks to the relic and delivers it).

Tower strength (round 2): after the first playtest the Spartan still raided the village within 15 s, so towers hit hard now: 42 m range, 40 damage every 0.9 s (a hero dies in three shots), and 100 damage (one bolt) while the trade build-up seasons run or in the first 240 s. Towers have 600 hp; a javelin reaches 45 m, so a hero can still chip at one from just outside its range. The Theban mines are inside tower cover, so stripping a mine means first dealing with the towers. The playtest bots do not know this and the scripted Spartan strategies lose more (harness: Sparta 41% / Thebes 52%); the neutral objectives and shop (Labyrinth thread) are the Spartan's early game now.

Compact village: Theban-side mines are pulled to within 26 m of the Theban start when the match is created (`kVillageRadius`), and the towers now stand 12 m out toward the Spartan start, 13 m to either side, so they cover the approach, the mines and the fields. Checked live through the bridge: three workers sown through `kind 4` walk to the mine at the village and income rises to 6.5 Bronze/s (2 flat + 3 x 1.5).

## Unit animation, Spartan actions and new Theban troops

- **Animation:** `client/scripts/unit_motion.gd` drives `UnitAnim` (procedural, from `assets/behavior/units.json`) for every Theban unit in both the Spartan and the Theban view: walk (chase when fast) from how the unit moves, an attack swing while it stands in range with an attack order, a stagger when it loses health, and a death fall (kept 1.8 s) when it vanishes right after being hurt. Units that just leave view pop out as before.
- **Spartan actions** (`AbilityConfig`, guesses): **Q war cry**: Theban units within 14 m are rooted for 2.5 s (no moving, no attacking), 25 s cooldown, event `war_cry` draws a gold shockwave. **R javelin volley**: three darts in a fan (0.16 rad apart), each 60% of a javelin, 12 s cooldown. Both are server-side only (no prediction change). Buttons 32 and 64 of the input byte; cooldowns ride in the hero row's last element (high nibble cry, low nibble volley, 15 = just used). The Spartan HUD shows them bottom left.
- **New Theban troops** (guesses, unlocked when the build-up ends, season 3; the bot mixes them in): **Slinger** (kind 5, theban_bone_slinger): 30 hp, 7.5 m/s, 11 damage every 1.6 s from 15 m with a clear line (a sling stone tracer), 40 Bronze. **Drummer** (kind 6, theban_war_drum_carrier): 80 hp, 5 m/s, never attacks; friendly units within 12 m move 20% faster and hit 25% harder; 70 Bronze. Keys 5 and 6 in the Theban view; buttons grey out with the reason while locked.
- **Fixed on the way:** the client masked input buttons to 5 bits and the server's decoder kept only the first five, so new buttons never arrived.
- Live check: `client/tests/e2e_troops.gd` (real server and bridge): the war cry cooldown replicates and units show at least two animation states.

## Weapons and projectiles (Spartan combat rework)

Playtest feedback: the Spartan's hitscan javelin felt flat. Combat is now physical, and the Spartan buys different weapons whose loadout changes every match.

- **Projectiles** (`game/src/combat.cpp`): a throw is a real object with a position, a height and a velocity, stepped every tick (sub-steps of 0.35 m) under gravity. It takes time to arrive, so you lead moving targets and aim up for distance. It starts at eye height and uses the hero's pitch. It stops at the ground, at a mountain (40 m tall) or a forest tile (6 m: a lob clears trees), at a building, a beast, or a unit it can reach (units are `radius*3.6+0.3` m tall, so a high lob sails over them). A **Shieldwall** turns a flat shot aside (javelin and axe lose 45%, an **arrow** is stopped dead) but not one that comes down steeply (falling faster than 6 m/s), and not once its shield is bashed or mauled away.
- **Weapons** (`weapons.h`): a base plus an effect. Bases: Javelin (start, balanced), Bow (fast, flat, 55%), Axe (heavy lob, 200%), Maul (wide slow swing, 210%, shoves hard, breaks shields), Sword (fast short cuts), Spear (long narrow thrust). Effects: Spinning (thrown: bursts where it lands; melee: hits all around), Piercing (thrown: passes through three; melee: longer reach), Burning (6 damage per second for 3 s), Chilling (half speed for 3 s), Heavy (extra knockback and a stun).
- **Random every game**: the shop sells three weapons, drawn from the match seed (`weapon_offer`): slot 1 always thrown, slot 2 always melee, slot 3 either; three different bases and three different effects. The welcome message carries them as codes (`weapons`: base*8+effect). 70 / 110 / 150 Drachma, items 21-23. Buying equips; Tab cycles through what you own (button bit 128). The javelin volley (R) and the Labyrinth keep the plain javelin (the maze still throws flat).
- **Wire**: events `proj_launch` (a = id, b = code, x y, dx dy = direction, value = pitch in 0.1 deg + 900 shifted left 16 | speed in dm/s), `proj_land` (b: 0 ground, 1 terrain, 2 unit, 3 blocked, 4 building, 5 beast; value = height cm), `swing` (value = reach cm). `fire` is still sent (the Argo pocket reads it). The `me` JSON carries `weapon` (0 javelin, 1-3 slot) and `owned` (bitmask). Fixed on the way: the client decoder rejected every event type after `mine_changed`, so shrine, shop and objective events never reached the bridge.
- Client: projectiles are drawn flying (arrows are thin, axes spin, burning ones glow orange, chilling blue), landings spark, swings flash, HUD shows the weapon in hand, the shop lists the stock. Not done: elevation changes in the terrain, per-weapon models and sounds, a real animation for swings, and the Spartan bots do not buy weapons.

## The Gods (fourth seat)

A fourth, optional seat (`Faction::Gods` = 4): no units, no hero, it sees the whole map. It earns **Devotion** and spends it on powers that stall the match. **If the clock runs out and nobody reached the Kleos goal, the Gods win** (instead of the highest Kleos). A server with no human on the seat plays it with a bot (`--no-gods-bot` turns that off); the bot waits 90 s, then curses whichever side is ahead. All numbers are guesses (`GodConfig` in `game/include/gorgo/game/gods.h`).

- **Devotion income:** 40 at the start (cap 400); 0.03/s per living Theban unit; +2 for every unit sown, -4 for every follower lost; 50% of the Drachma a Spartan earns from shrines, bounty beasts and the relic.
- **Powers** (cost / cooldown): 1 Lame foot 40/20 (Spartan at 55% speed for 8 s); 2 Bad harvest 60/45 (Theban income halved for 30 s); 3 Market fever 40/40 (shop prices x1.5 for 45 s); 4 Earthquake 80/30 at a point (units 45, hero 25, buildings 80 damage in 14 m, units stunned 2 s); 5 Summon beast 70/25 at a point (an extra hostile beast, at most 4 alive, same bounty); 6 Stillness 60/40 (tooth fields stop sowing for 10 s). Server checks cost, cooldown and aim; refusals are `cannot_afford`, `on_cooldown`, `invalid`.
- **Wire:** command type 9 `Power` (id, point); the new `GodFx` entity (type 12, public) carries the curse timers so the other seats can show them; the Gods' PlayerState carries Devotion in `bronze` and the cooldowns in `reserved`. Bridge: `--faction gods`, `{"type":"power","id":4,"x":..,"y":..}`, world `me.devotion`/`me.cd[6]` and `curses`.
- **Godot:** the Theban camera view with fog off and `scripts/rts/gods_panel.gd` (keys 1-6, click to aim; Esc cancels). Live check `client/tests/e2e_gods.gd`.
- **Not built:** a "think of other stuff" list of more powers. (The Minotaur kill share and the Spartan HUD curse line are in "The Minotaur can be killed" below.)
- **Fixed on the way:** the bridge only allowed sow kinds 1..4, so Slingers and Drummers (kinds 5, 6, PR 71) could not be sown from the Godot client through the bridge; it is 1..7 now.

## The Merchants (fifth seat)

The Corinthian merchants own the shop counter and are now a seat (`Faction::Merchants` = 5): no units, no hero, sees the whole map, a bot plays it when nobody is seated. Their purse is **Silver**, their Deed is **profit** (every 20 Silver earned is 1 Kleos; first to the Kleos goal ahead of both sides wins, `MerchantConfig` in `game/include/gorgo/game/merchants.h`, all guesses).

- **Income:** 40% of every price paid over the counter (Spartan Drachma, Theban Bronze, weapons) goes to them; cargo ships (80 Silver, back after 60 s with 120, two at sea at most) are the steady earner.
- **Decisions:** markup 50-200% per group (Spartan upgrades, Theban upgrades, the match's three weapons; the markup multiplies the price, the standing discount and Market fever); **withhold** any group or any single weapon slot (a boycott: `shop_closed` for that buyer); **guards** (70 Silver, 3 at most) each take 20% off a Spartan loot, and a loot also costs them half of what it takes from their purse.
- **Bot:** list prices, keeps two ships out, hires two guards once the till holds 150.
- **Wire:** command type 10 `Trade` (`building` = action 1 SetPrice, 2 Withhold, 3 Ship, 4 Guard; `target.x/.y` the arguments). Bridge: `--faction merchants`, `{"type":"trade","act":1,"a":3,"b":140}`; `me` carries `silver`, `price[3]`, `withheld` (bits 0-2 weapons, 3 Spartan, 4 Theban), `ship_s`, `guards`, `ships`, `trips`. Godot: `scripts/rts/merchants_panel.gd` on the Theban camera view (S ship, G guard).
- **Goods:** with a merchants seat, a Spartan who sells goods at the shop sells them to the merchants (he is paid the usual 4 Drachma each; they pay 3 Silver each into a warehouse of up to 120, as many as their purse allows, else `cannot_afford`). A Theban Trader standing at the shop buys from the warehouse at 8 Bronze x the goods markup (group 4; Thebes pay Bronze, the merchants get the same in Silver, the margin over 3 Silver counts toward the Deed); withhold bit 5 stops it. The Spartan can still sell to a Trader directly at 7 Drachma.
- **Wire (goods):** the merchants' PlayerState `hero_alive` byte carries the warehouse and `respawn_ds` the goods markup (bridge `me.warehouse`, `me.goods_price`).
- **Godot:** the Merchants row on the menu is live (`--view=merchants`, `--faction=5`); the panel uses the shared UiKit (top bar shows Silver and profit, hint line, help table).
- **Not built:** the Theban bot does not walk Traders to the shop (a human Thebes sends them with G), ship piracy and routes, visible ships at the port.
## Goods, Theban traders and the neutral port

Monster materials move between the sides (all numbers guesses, `TradeConfig` in `trade.h`):

- **Goods:** every beast the Spartan kills drops 2 goods (he carries at most 30). A Theban Trader killed while loaded drops its cargo to the killer.
- **Selling:** `{"type":"sell"}` at the shop pays 4 Drachma per good (the worse price); `{"type":"sell","target":trader_id}` within 6 m of a Theban **Trader** pays 7 per good, but it feeds Thebes: the Thebes pay 6 Bronze per good out of their purse (refused when they cannot afford it) and the Trader holds at most 8. Godot: key **T** sells to the nearest trader, else to the shop. Part of the price goes to the Gods' Devotion like any Spartan earnings.
- **Trader** (unit kind 7, 25 Bronze, 60 hp, 5.5 m/s, never fights, sown from a tooth field with key 7): once it carries goods and is idle it walks to the **port** and the port pays 12 Bronze per good; it then walks home. A move order from the player overrides this while it lasts. The Spartan can intercept the walk (the port sits far from both starts; default tile fraction 0.1 x 0.42) or just kill it for the cargo.
- **Port:** a neutral building (`kTypePort`, public NodeState: x, y; JSON `port:{x,y}`; a blue pillar in both views). No seafaring faction yet.
- **Wire:** Sparta's goods ride in `PlayerState.goods` (a new byte, `me.goods`); a loaded Trader sets `kFlagLoaded` (0x40) in the unit row; events `goods_sold` and `port_sale`.
- **Bots:** the Theban bot sows one Trader once it has 60 Bronze to spare; the Spartan bot does not hunt goods but sells plundered goods to a Trader in reach (the shop only if it stands there).
- **Not built:** no loaded-trader marker, no per-monster goods types, and the Spartan cannot sell to the port directly.
- Checks: `game/tests/test_goods.cpp`; live `client/tests/e2e_goods.gd` (javelins a beast, walks to the shop, sells); a Thebes bridge sow of kind 7 showed the Trader in the world.

## Trade posts, caravans and raids

More to do on the map between fights (playtest ask: traders that carry goods, trade spots to pick up and drop off at).

- **Trade posts:** four neutral stalls (`TradeConfig::post_count`; map fractions 0.3/0.33, 0.72/0.4, 0.22/0.66, 0.78/0.62) that grow one good per 12 s up to 8. Replicated as objective kind 4 (`kObjPost`; progress = stock percent, reserved[0] = stock; JSON `objectives` kind 4, `aux0` = stock).
- **Trader routes:** an idle empty Trader (Theban or a merchants' caravan) with money walks to the nearest post with goods within 140 m, buys up to 8 at 4 Bronze (Silver) each, then walks to the **dock** (the port) and sells at 12. The old loaded-and-idle-to-port rule is unchanged; a human Thebes can still order it around.
- **Merchant caravans:** merchants action 5 (`C`): 40 Silver, up to 3, a Trader unit owned by the merchants spawned at the shop. At the shop it loads from the warehouse for free, otherwise it runs the posts; its port sales return Silver and the margin counts toward their Deed. The Spartan can kill it (cargo drops to him, like any loaded Trader).
- **Hero raids:** the Spartan hero standing within 5 m of a post takes its goods (sell them at the shop or to a Trader); emptying four or more is +1 Kleos.
- **Textures:** `client/scripts/landmarks.gd` draws the dock (pier, boat, sail, crates, lantern) and the trade post (striped awning, counter, crates that show the stock) with runtime textures (planks, cloth, crate boards, stone).
- **Calmer UI:** the Thebes bar keeps unit buttons only (shop row only at the shop, one-line hints only when something blocks you, the goal line fades after 12 s, key hints after 20 s); the Spartan objective box is five short lines that fade after 30 s and the shop prompts are one line each.

## Hills and ground height

Playtest feedback: units and the hero seemed to walk inside mountains, and there was no elevation. The ground now has a height the sim knows about.

- `GameMap::ground_height(p)` (bilinear over tile corners). A corner's height is the mean of the **walkable** tiles that meet there, so the foot of a mountain is level with the land beside it: nothing walks up into the rock, and the mountain face rises inside the blocked tile. New terrain `hill` (legend `H`, walkable, 3 m): proto0 has nine small hills that slope smoothly into the grass.
- Hero `z` is now the height above sea level: he follows the slope, jumps from it and lands on it (shared with the client predictor through `hero_step`). Projectiles hit the real ground, so a throw from a hilltop flies farther and a lob over a ridge lands lower. Heights in unit hit tests are measured from the unit's own feet.
- The client builds the same surface (`map_view.gd` uses the same corner rule, craggy noise only inside mountains where nothing stands) and puts units, buildings, the shop and projectiles on it. Not done: units' speed on slopes, tower line of sight over hills, cover from high ground.
- Melee swings use the bash arm animation for the local hero plus a flash; no dedicated swing animation yet.

## The Minotaur can be killed

Javelins thrown inside the Labyrinth now fly against the Labyrinth's own walls (they used the surface map before) and can hit the Minotaur (`Sim::boss`, fed its position by the server at 20 Hz). Guesses (`ObjectiveConfig`): 400 hp (about 12 base javelins); the kill pays 120 Drachma, 25 Kleos and 6 goods, and the Gods get their usual share of the Drachma as Devotion. A dead Minotaur vanishes from the clients' world and stops hunting; after 90 s it returns with 100 more hp per death (up to 5) and one escalation level stronger per death (faster, sees and hears further, recovers sooner). Tests: `maze_the_minotaur_dies_to_a_javelin_...` and `maze_a_javelin_thrown_inside_the_labyrinth_hits_the_minotaur`.

The Spartan HUD shows the Gods' active curses under the Drachma line (lame foot, shop prices, Thebes bad harvest, tooth fields still).

## One UI for every seat

`client/scripts/ui_kit.gd` (`UiKit`) is the single source of the look, installed as the root theme in `Net._ready`: gold-bordered dark panels, one button style (normal, hover, pressed, disabled), one font scale (30 title, 20 heading, 16 body, 13 small), outlined text for anything over the 3D world.
- **Standard layout:** a top bar (left: your purse: Drachma and Goods for the Spartan, Bronze and Pop for Thebes, Devotion for the Gods; centre: the Kleos score; right: the clock) and a one-line key hint along the bottom (`UiKit.HINTS`, one row per seat). The minimap sits bottom left in the strategy views; seat panels (Thebes' orders, the Gods' powers) sit bottom centre or bottom right; toasts and banners keep their usual spots.
- **Esc help:** `HelpOverlay` has one table per seat (Sparta, Thebes, Gods, Merchants); it picks by seat. Controls for new buttons (Q/R, T, G, keys 5-7) were added.
- **Menu:** the same button and blurb for each seat (Sparta, Thebes, Gods), a greyed "Merchants (coming soon)" row, the offline demo and Quit.
- **Adding the merchants' seat:** add a row to `UiKit.HINTS` (id 5 is reserved), a table in `HelpOverlay` (a placeholder exists) and enable the menu row (`_seat(...)` in `main.gd`); build the view from `UiKit.top_bar`, `UiKit.panel_style` and `UiKit.hint_line`.

## The Gods, deeper (11 powers)

More ways to earn Devotion (guesses, `GodConfig`): +15 when the Spartan dies; a 25% tithe of everything either side spends at the shop (Drachma or Bronze alike).

Five more powers (cost / rest), keys 7, 8, 9, 0 and minus in the panel (the first six are as above):
- **7 Rouse the beasts** 50/40: every dead beast returns at once and, for 30 s, beasts notice and leash from twice as far.
- **8 Wake the Minotaur** 90/60: a dead Minotaur returns now; an alive one gets a level stronger (faster, sees and hears farther); each wake also counts for every later respawn. Refused (nothing spent) on a server without the Labyrinth.
- **9 Plague** 70/45: every Theban unit loses 25% of its maximum health (it can kill the weak; each death still costs Devotion).
- **10 Seal the shrines** 50/40: every shrine rests for 60 s and loses anyone's progress.
- **11 Smite** 60/20 at a point: after a 1.2 s warning (a red spark, then the bolt) everything within 4 m is hit hard: 45 to the hero, 150 to units, 60 to Theban buildings. Aim where he is going.

Wire: the 11 cooldowns are 5 bits each in steps of 2 s (ceil, cap 62 s) in the Gods' PlayerState (`reserved[0..4]`, `standards`, `goods`); bridge `me.cd` gives 11 numbers in seconds. The Gods bot uses all eleven (Smite on the hero's predicted position, Wake the Minotaur when he is inside, Seal the shrines when he is at one, Plague when Thebes is ahead and crowded).

Note: an extra `reserve_ids` in `GameServer::reset_match` shifted ids and made `pocket_argo_can_shoot_a_thebes_unit` fail (the runner chased the hero out of the pocket disc); PR 76 fixed the test. The cooldowns still ride in the player state, which needs no new entity.

The Gods panel lists every Devotion source with its amount and the live follower trickle; the top bar shows Devotion with the current rate. With no Theban units it warns that only the Spartan's deeds pay.

## Daimons, beast kinds and surface textures

All numbers are guesses (`GodConfig` in gods.h, `kBeastKinds` in objectives.h).

- **Power 12, Send a Daimon** (Devotion 40, 10 s cooldown, key `=`, click to aim): a divine unit stands at the point and blesses the most wounded unit or hero within 10 m, Theban or Spartan, whichever the Gods put it beside: +25% of maximum health, every 3 s, 25 aura each. A blessing pays the Gods 2 Devotion. At 100 aura max, a Daimon under 25 walks to the nearest shrine, restores 14 aura/s within 4 m, then returns to its post at 90. Three can stand; sending a fourth moves the oldest. Javelins and blows kill it (120 hp); each loss costs 10 Devotion. The Gods bot sends one beside the side that is behind.
- Wire: a Daimon is an objective row of kind 5: `[id, 5, x, y, hp%, aura, mode (0 posted, 1 blessing, 2 restoring)]`. Event `god_power` with `a=12`: `value` 3 = a blessing, 4 = a Daimon fell. The Gods `cd` array has a 12th entry: 10 while the power rests (bit 55 of the packed cooldowns).
- **Beast kinds**: boar, wolf (frail, fast, notices from afar), lion (tough, pays 1.6x), werewolf (fast, 1.3x hp, pays 2x). Assigned by spawn order (summoned ones by id). The kind rides in bit 1-2 of an objective row's aux1 (`aux1 >> 1 & 3`; bit 0 is still "chasing"). The client picks `calydonian_boar`, `wolf_pack_wolf`, `nemean_lion`, `lycaon_werewolf`.
- **Textures**: `client/scripts/detail_tex.gd` gives every glb material a tiling procedural albedo (stone, fur, wood or cloth, chosen from the entity name) with triplanar mapping, applied once in `Models._template`. Shrines now draw the `altar_shrine` model (dimmed while sealed) in both the RTS and Spartan views, the port draws `athenian_harbor_dock_long`, beasts and Daimons draw models.
- Live check: `client/tests/e2e_divine.gd` (server `--no-gods-bot`, one bridge).

## Spectate

Menu entry "Spectate (watch the bots)" joins as faction 6 (bridge hello `{"t":"hello","faction":6}`, or `--faction spectator`). The spectator holds no seat, sees every entity (no fog) and the four bots play the match. Keys: 1 hero, 2 Thebes base, 3 Exchange, 4 dock, F follow; free camera otherwise.

### Daimons you can see, beasts that hunt Traders
- The Gods bot sent no Daimon during its first 90 s grace and only beside a Theban crowd, so one rarely stood. It now always keeps one standing (at the shop if nothing else suits).
- Daimons are 1.6x size with a tall gold beam in the RTS, Gods and spectator views, show on the minimap even under fog, toast on being sent, and the Spartan view draws a beam and a "DAIMON" marker within 120 m.
- Bounty beasts now also chase and bite any Trader (Theban or a merchants' caravan) in their notice range, whichever is nearer than the hero. The roaming `kTypeMonster` wanderers are not changed.

## Wood and blueprints (tiered Theban economy)

On by default (`gorgo_server --classic-economy` restores the old rules). Numbers are guesses (`EconomyConfig` in sim.h).
- Gold: a 0.5/s trickle; real Bronze comes from Workers at owned mines. Wood: Workers within 7 m of a Sawmill (3 per mill, 2 mills) cut 1.5/s each. Idle Workers go to a Sawmill while wood is short.
- Buildings: tooth field (Runner, Worker, Trader; 90 Bronze + 30 wood, key B), Sawmill (80 Bronze, V), Barracks (Shieldwall, Slinger; 70 + 60 wood, N), Pit (Brute, Drummer; 90 + 80 wood, M). Barracks and Pit need their blueprint from the Corinthian Exchange (the old drills, bought with Bronze, any season). Shieldwalls, Brutes and the like also cost wood (a third of their Bronze price).
- Traders only carry what others make: with the tiered economy they buy the Merchants' warehouse stock at the shop and sell at the port; neutral posts are for the Merchants' caravans and the Spartan's raids.
- Crowds: separation pushes are summed and capped per tick, so a big army spreads instead of vibrating.
- Bridge: `{"type":"build","x","y","kind":2|4|5|6}`; `me.wood` in the Thebes view.

## Beacons and the doubled map

- The prototype map is now 512 m a side (`tile_size_m` 8, was 4): room for new places, but every trip takes twice as long. Hero and unit speeds are unchanged.
- Beacons (`BeaconConfig` in trade.h, objective kind 6): three neutral watch-fires. Four or more Theban fighters (not Workers or Traders) standing at one for 8 s light it; a lit beacon pays Thebes 1.5 Bronze/s and 1 Kleos per 25 s. The Spartan hero standing in the ring alone for 5 s puts it out (+2 Kleos). A swarm has to split into squads and still answer the hero. The bots do both.

## What the Labyrinth is for (shards, the heart, a Minotaur that hurts)

Until now the only goal inside the maze was to step into the chamber (30 Kleos once) where the Minotaur lives, and a catch killed outright. All numbers are guesses (`GameServerConfig` maze_*).

- **Four Thread shard vaults** (`MazeHost::vaults`): one dead end in each quarter of the maze, at least 18 steps from the chamber, picked from the match seed and season. The first hero within 2.4 m opens one: 12 Kleos, 40 Drachma (the Gods take their share) and 2 monster goods. Each opens once per match.
- **The heart** is the chamber (its 30 Kleos, once per hero, are unchanged).
- **A catch hurts, it does not kill**: it takes 60% of the hero's maximum health (`maze_catch_pct`; 100 gives the old instant kill) and the Minotaur then feeds for 2 s, which is the runner's chance. A second catch kills.
- **Wire**: objective rows of kind 7 (vault, `reserved[0]`/o[5] = 1 once taken) and kind 8 (the heart, o[5] = 1 once anyone reached it), published every tick while the Labyrinth exists (`maze_publish`). The Spartan view draws a gold or red pillar and the HUD shows markers with distance, plus a goal line while any maze row is within 400 m.
- Later (Daedalus, the Gods' sound cues) builds on these rows.
## Daimon orders, markets for everyone, top-down names

- Daimons now have 300 health and move at 9.5 m/s; hit, one runs from the nearest hero or unit for 3 s. The Gods click a Daimon (bigger halo) to pick it: a bottom panel toggles whom it heals (Thebans, the Spartan, Merchants) and a right-click sends it to a point. Wire: power ids 13 (move) and 14 (heal mask in x), `{"type":"power","id":14,"daimon":id,"x":mask}`; the objective row's `aux1` high nibble carries the mask.
- Markets: the Spartan sells goods at a trade post (5 each; they join its stock for Traders to buy) or at the dock (6 each, gone from the map) with T, within 8 m. Theban Traders buy at the posts again, and at the Merchants' warehouse. Caravans move at 65% speed.
- Names float over the dock, posts, shrines, beacons, the Exchange and the Labyrinth gates in the strategy view (they scale with zoom), and the gates are red squares on the minimap.
## Match length (`--pace`)

`gorgo_server --pace quick|standard|long` (or `tools/play.sh --pace quick`) sets the Kleos goal and the clock together: quick 180 Kleos / 10 min (the old testing pace, rushed matches end in about 5 minutes), standard 360 / 20 min (default), long 540 / 30 min. Earn rates are unchanged, so a bigger goal is a longer match. Tests and the headless playtests still use the library defaults (180 / 600).

## The infiltrator (Odysseus, a second hero seat)

A stealth seat on the first-person view (`Faction::Odysseus` = 7 for join, welcome, `--faction odysseus`, hello 7, menu row; in the sim it is a Sparta-faction player with `Player::role = 1`, so kills and Kleos credit Sparta). No bot plays it: its hero exists only while a human sits there (`Sim::set_bot`). All numbers are guesses (`InfiltratorConfig`).

- **Frail, no weapons:** 45% of the Spartan's health, no javelins, war cry or Standards; his death pays Thebes only 25% of a hero kill. Same run speed as the Spartan (a faster hero cannot be predicted by the client).
- **Pinned, not walled:** each Theban unit within 3 m slows him 25%, at most to 20% speed (four hold him still). Several units are needed; a lone one only nags.
- **Veil (Q, 40 s rest):** for 5 s units and towers see him only within 4 m, he moves at half speed, and a ghost walks straight away from where he stood at 8 m/s. The Theban player sees the ghost as a hero (a hero entity with faction None, sent to Thebes only). Without the Veil the Theban player sees him only within 22 m of a unit or building (the Spartan: 45).
- **Sabotage (hold Use):** within 3.5 m of a Theban building for 3 s: 250 damage and 3 Kleos for Sparta (event `objective_done`).
- **Wire:** hero flag `kFlagVeiled` (0x80); decoys are hero rows owned by the infiltrator. Godot: menu row, Q and F already map to Veil and Use, help table and hint line for seat 7, veiled heroes draw see-through.
- Tests: `test_infiltrator.cpp`. Not built: infiltrator HUD for the Veil cooldown, a Theban "something was sabotaged" ping, Labyrinth rewards for him (the shard rows work for him as they do for the Spartan hero).

## Gods deals (the Gods as patrons)

The Gods can offer a seat a boon with a vow. All numbers are guesses (`GodConfig` deal_* in gods.h).

- **Offer** (Power command, `building` 101..105, `DealId`): costs 30 Devotion up front, 15 s between offers, one deal per seat at a time. Athena's Aegis (Spartan: 8 s invulnerable and healed), Hermes' Purse (Spartan: +80 Drachma), Demeter's Harvest (Thebes: +120 Bronze, +60 wood), Ares' Banner (Thebes: every unit healed), Poseidon's Tide (Merchants: +100 Silver). The infiltrator is never a target.
- **Answer** (Power command from any other seat: `building` 200 accept, 201 refuse): refusing or letting the offer lapse (25 s) refunds the Gods. A bot seat always accepts.
- **The vow**: earn 8 Kleos within 120 s of accepting. Kept: the seat gets 2 Kleos and the Gods 45 Devotion (net +15). Broken: the oath-breaker's own curse (Spartan: Lame foot, Thebes: Bad harvest, Merchants: Market fever).
- **Wire**: objective row kind 9 `[id, 9, target_player, deal_id, time_left_pct, vow_running, kleos_earned]` (the position carries the player and deal ids). Godot: `scripts/deal_popup.gd` on the first-person and strategy views (Y accepts, N refuses, the popup says what the deal does and what breaking it costs), five buttons and a status line on the Gods panel. The Gods bot offers the side that is behind a deal when it has 90 Devotion.
- Tests: `test_deals.cpp`.

## The Giant and the whispers (more Gods powers)

All numbers are guesses (`GodConfig` giant_*, whisper_*).

- **Giant: crush (15) and Giant: hunt (16)**, 200 and 220 Devotion, 240 s rest, only once 6 minutes of the match have passed, one at a time. The Giant cannot be hurt and lasts 30 s. Crush walks to the aimed point (7 m/s) and then on to the nearest Theban units and buildings; Hunt (10.5 m/s, the hero runs 12) tracks the Spartan on the surface. Every 0.6 s it stomps within 4.5 m: 150 to units, 100 to Theban buildings, 60 to a hero (two stomps kill him). Objective row kind 10 `[id, 10, x, y, time_left_pct, hunting, 0]`; stomps are `god_power` events (value 2).
- **Whisper: guide (17) and Whisper: mislead (18)**, 25 Devotion, 10 s rest, refused (nothing spent) with nobody in the Labyrinth. Each hero inside hears a chime a few metres off, toward the nearest unopened vault or the heart (guide) or toward the Minotaur (mislead). The cue rows (kind 11) are identical either way, so the runner has to decide whether to believe. Godot: `scripts/whisper_cue.gd` plays a generated chime at the spot and says which way it came from.
- Daimon order ids 13 and 14 are taken (`kDaimonMove`, `kDaimonHeal`), so the new powers start at 15. Their cooldowns are not in the 12 packed cooldown bits: the panel only checks Devotion and the server refuses early repeats (`on_cooldown`). The Gods bot does not use them yet.
- Tests: `test_deals.cpp` (giant, whisper).

## Daedalus, the maze keeper

Seat 8 (`--faction daedalus`, menu "Daedalus"). He is a tower-defense seat inside the Labyrinth, run from a top-down plan.

- **Cunning** is his purse (`DaedalusConfig` in `sim.h`). It starts at 60, caps at 150, refills 0.5/s plus 2/s per hero inside the maze.
- **Traps** (Trade command, one per maze cell, 10 at a time, hidden from everyone but him): spike 20 Cunning (40 damage), snare 25 (holds a hero 3 s), alarm 15 (the hero is loud to the Minotaur for 8 s). Each fires once when a hero comes within 1.6 m and pays 2 Kleos. Action 4 (40 Cunning) wakes the Minotaur.
- **Points**: every 15 s of intruder time inside the maze is 1 Kleos for him. He wins by reaching the Kleos goal ahead of Sparta and Thebes. This enables kingmaking on purpose: he gains from whoever spends time inside.
- **Bot**: a Daedalus bot lays a trap ahead of each hero in the maze when nobody sits there.
- **Not built**: moving walls. Clients regenerate the maze from its seed, so edits need a new sync message. Godot view is `client/scripts/daedalus/daedalus_view.gd`, not yet run under Godot.
- Gotcha: a server with nobody connected restarts the match after 15 s, so long tests step `sim.tick()` directly.

### The infiltrator's other deeds

Beyond sabotage (`InfiltratorConfig`, `tick_infiltrator`): left click is a knife (3 m, 30 damage, triple on a beast that has not noticed him or while veiled) that works on beasts only and pays like any beast kill. Holding Use next to a loaded Theban Trader for 2 s takes its cargo as goods (+1 Kleos). Holding Use at a ready shrine for 2.5 s is a prayer: 15 Drachma, Devotion for the Gods, the shrine rests, and his Veil is ready again. Use picks a building first, then a Trader, then a shrine.

### Daedalus' lure

Action 5 (30 Cunning, key 5) lays a **Lure**: a fake Thread Shard. It is published as an ordinary vault row (kind 7) to every client, so the Spartan's goal pillar and marker point at it, and only Daedalus' view tells it apart (`reserved[1] = 1`). A hero that reaches it takes spike damage, a snare and an alarm at once, and Daedalus earns 4 Kleos. It counts toward the ten-trap limit. This makes his loop about reading where the runner is heading and baiting him there, not only guarding corridors.

### Descent deals (the Gods)

Two more deals for the solo heroes (ids 106 Minos' Descent for the Spartan, 107 Odysseus' Descent for the infiltrator; same cost, vow and wrath as the others). Accepting drops the hero at the Labyrinth's entrance, heals it, and sets `Player::descended`: +30% maximum health for the rest of the match (`GodConfig::descent_hp_pct`), and the infiltrator's Veil rests in half the time. Offering needs a Labyrinth in the match. The Gods bot does not offer these yet.
