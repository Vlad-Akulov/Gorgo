# The Argo pocket (server rules)

Code: `world/pocket/` (C++, integer only, `tests/test_pocket.cpp`). Context:
`docs/world-map.md`, "The turn-based problem". A mission opens a **pocket**: a
disc of 64 m around the site, drawn on the map for everyone. Inside it the Argo
player plays on a 2 m grid (64 x 64 cells, the terrain cut out around the site,
cells outside the disc or on walls blocked). Anyone may walk in. Nothing outside
the disc is affected.

The server now raises one star after another, with guardians and a patron: [features/argo-voyages.md](features/argo-voyages.md).

## The main rule: nobody is frozen

The first design froze the region for the whole mission, which broke the shared
world. Here the pocket is a **clock, not a pause**. The server never stops or
moves a real-time player; it only reports a speed factor, who is inside, and
damage events. The clock is a pure function of the tick and `opened_tick`, so
clients draw the same countdown without being sent it.

## Round

A round is an **open window** (7 s, 140 ticks) then an **Argo turn** (5 s, 100
ticks), repeating until the mission ends. **(guess: all timings)**

- **Open window.** The world runs at full speed. The Argo player plans: up to 8
  orders per unit (`kMove` to a cell, `kAttack` on an intruder id). Planning
  overlaps real time, so the Argo never stands idle while others act.
- **Argo turn.** The queued orders run, deterministically, in unit order. During
  it, real-time players inside the disc move at **50%** speed **(guess)**: slowed,
  never frozen, and they can still shoot, take cover and act.
- **No stalls.** Orders unfinished when the turn ends are dropped, an empty plan
  just means a quiet turn, and submitting late only means "next turn". The
  pocket cannot wait on anyone.

## Action points

Each living Argo unit (400 HP **(guess, playtest)**) gets **8 AP** at the start of every turn **(guess)**. A move
costs 1 AP per cell and takes 5 ticks per cell (8 m/s, a runner's pace). An
attack costs 2 AP and takes 10 ticks. A move too long for the AP left goes as far as the AP allow. Other orders that are
impossible when their turn comes (no path, no AP, target gone, out of range, no line
of sight, target already at the damage cap) are skipped and cost nothing, so a stale plan cannot waste a unit's whole turn.
An attack is re-checked when it lands: if the target has moved out of range or
sight, the shot is lost and the AP stays spent. Range is 12 cells (24 m), sight
is an integer Bresenham line over the grid, and walls block it.

## Fairness against real-time players

These are the rules that stop the pocket becoming a pause button for one side.
All numbers are **(guess)** and meant to be tuned in playtests.

1. **Slowed, not frozen** (above): intruders always have agency.
2. **Per-target damage cap**: all Argo attacks together can deal at most 70
   damage (a full-health player, 100 HP, never dies in one turn) to one intruder per round, so five units focusing a player cannot
   delete them during a turn they barely saw coming. Hits over the cap are
   reported with `damage == 0, capped == true` so clients can show them.
3. **Deterministic, order-independent hits**: the roll is a hash of (seed, tick,
   unit, target), 70% to hit, so a replay with the same inputs gives the same
   result and nobody can fish for a lucky ordering.
4. **No free information**: the Argo sees what its units see; the pocket module
   never tells an Argo unit where a hidden intruder is. The server decides who
   goes in the intruder list per unit (it may filter by sight).
5. **The Argo can lose**: the server applies real-time damage with
   `damage_unit()`; a unit at 0 HP drops its orders; all four dead closes the
   pocket as `kWiped`. `complete()` marks the objective `kWon`; after 3 minutes
   it closes as `kExpired`. A closed pocket does nothing.

## Cover

`Pocket::open` takes an optional cover mask (low walls, rubble: walkable, no effect
on sight). It applies to **both sides equally**: a shot at anything standing in a
cover cell loses 25 points of hit chance, and `damage_unit()` takes 40% off damage
to an Argo unit in cover **(guess)**. Real-time players are in cover when their
cell is.

## Overwatch

`kOverwatch` costs 2 AP and takes 5 ticks to arm. An armed unit reacts to the first
intruder (lowest id) that moves to a new cell inside its range and sight, in **any**
phase. The shot lands 6 ticks (0.3 s) later and only if the target is still in sight,
at 50% **(guess: all of it)**, and the arming is spent either way. It lapses when the
next Argo turn starts. So standing still or ducking out of sight beats it, and
sprinting across a kill zone does not: the counter is a player decision, never a
guaranteed hit. The per-target damage cap applies, so overwatch cannot stack past it.

## Tuning (2026-12-15, `playtest_pocket`)

The first harness run had the real-time side wiping the Argo in 97% of games against a sprinter and 100% against a swarm,
and the cap swallowing 48% of Argo hits. Changes: unit HP 100 to 150 (now 400, see below), AP 6 to 8, cap 50 to 70 (now 120), an attack on a target already
at the cap is skipped for free (wasted hits fell to about a third), cover cut 25% to 40%, turn slow 60% to 50%. Now the best
Argo strategy (`cover-adv`) beats a sprinter in about 80% of games and a cover-hugger in over 90%, while four shooters and a
stationary camper still beat it (the harness does not kill intruders, so the Argo cannot dislodge a camper there). No Argo
strategy wins against everything. The harness's intruders hit for 6 where a javelin does 30, so these are relative numbers.

## Missions

`world/pocket/mission.{h,cpp}`. `generate_arena(seed, cfg, units)` is a pure
function: wall clusters (random walks, each kept only if every walkable cell stays
connected to the objective), cover scattered beside walls, an objective at the centre
and a landing zone on one of 8 compass directions about 24 cells out. 5x5 around the
objective and the landing zone are always clear. `Mission::spawn({seed, site, tick,
units, objective_turns})` builds the arena and opens the pocket at the site.
Objective **(guess)**: end two Argo turns in a row with a living unit on the objective
cell and no real-time player within 3 cells of it; the pocket then completes as
`kWon`. A real-time player camping the objective stops the win, which is exactly the
interaction the pocket is for. The map layer decides where and when to spawn one
(not done).

## Replication

`PublicState` is one 24-byte block, public to everyone ("Pocket: few,
centre, radius, turn state, clock", `docs/world-map.md`): centre, radius,
`opened_tick`, status, and a mask of living units. Round, phase and time left
are derived with `clock_at(cfg, opened_tick, tick)`. Per-unit positions and HP
are normal entities. `unpack` rejects out-of-range fields.

## Hosting it

```cpp
auto pocket = Pocket::open(cfg, seed, now, blocked_cells, start_cells);
// each sim tick, with every real-time player in the world (the pocket decides who is inside):
StepEvents ev = pocket->step(intruders);   // entered / left / hits / phase_changed
float k = pocket->intruder_speed_pct() / 100.f;   // apply to players with `inside` true
// Argo input:  pocket->submit(unit, orders);
// real-time damage to Argo units:  pocket->damage_unit(unit, amount);
```

## Not done

- Hosted as a demo only: `gorgo_server --pocket-demo` runs one mission through `PocketHost` (`game/src/pocket_host.cpp`,
  hooks in `game/src/pocket_server.cpp`), stepped every `tick_hz / 20` sim ticks with the living heroes as intruders.
  Clients get it through reliable `PocketArena` / `PocketState` messages (see `docs/bridge.md`, "Pocket"); it is not an
  entity type and there is no terrain cut.
  Connected to the sim: the Argo seat (`Faction::Argo`, no sim player, the only one who may order); Argo hits hurt the
  intruder hero (`Sim::hurt_hero`); a javelin from a hero inside the disc that passes within 1 m of a unit's cell centre
  does 30 to it (guess: no armour; cover cut applies in the pocket); heroes inside the disc move at
  `intruder_speed_pct` during the turn (`Sim::set_hero_speed_pct`, `with_speed()` scales the move axes). The slow travels in
  `HeroState::slow_pct`, and the hero predictor applies it to new and replayed inputs, so steady state has no corrections;
  at the moment it switches on or off, inputs in flight are replayed at the new value (a small smoothed correction).
  Thebes units standing in the disc are intruders too: the Argo can shoot them (`Sim::hurt_unit`), and a Thebes unit in
  contact with an Argo unit (its reach plus both radii) strikes it for its normal damage once per attack period
  **(guess: they do not chase Argo units by themselves, the Thebes player has to send them there)**. A hero's bash that
  reaches an Argo unit (same reach and cone as against sim units, via `Sim::take_bashes`) rams it for 40 **(guess: no
  knockback, units sit on grid cells)**. At most 64 Thebes units are passed to the pocket and ids above 65535 are left out.
  Not connected yet: which sites spawn missions, Argo units blocking sim units' movement.
  Server-level tests cover the seat, orders, Argo hits on the hero and on Thebes units, javelins, bash and Thebes strikes on Argo units, and the predictor with the slow.
- No unit abilities beyond move, attack and overwatch.
- Intruders hitting Argo units is the server's job through `damage_unit`.
- Which sites on the map spawn missions, and when.

**Second pass (killable intruders, 100 hp, 5 s respawn).** At 30-damage shots the Argo was wiped by sprint, camp and
cover-hug 67-100%. Now: unit HP 400, Argo damage 40, cap 120 per target per round, cover cut 60%, intruder shot and Argo
javelin hit 20 (guess: armour). Good Argo strategies (cover-advance) now win about 87% vs sprint, 60% vs camp, 97% vs cover-hug;
rusher 50/83/57. Swarm (4 intruders at once) still wipes the Argo 100% at any numbers tried, up to 700 HP: the bot strategies
deal almost no damage to a swarm. Not fixed **(guess: a 4-player rush should usually beat 4 Argo units, but 0% means the
Argo needs a mechanic against groups, e.g. a smaller intruder count, or smarter bots)**. Raising the HP mattered more than
the cap or the turn length; a longer turn with a shorter window made things worse (intruders won everything).

## Swarm options (for the person to choose; nothing built)

**Problem.** Four intruders at once wipe the Argo 100% of the time at any numbers tried (even 700 HP units). It is not the
group size alone: two intruders already wipe the Argo 80-97% where one wins 87%, because damage taken doubles while the
Argo kills at the same speed (a Lanchester effect). Rough rates below come from `playtest_pocket --swarm-size N --splash PCT`
(30 seeds, intruders 100 HP with 5 s respawn, Argo win / wiped / expired for the best strategies; harness guesses throughout).

| Option | What it is | Swarm of 4 | Swarm of 2 |
|---|---|---|---|
| Baseline | current rules | cover-adv 0/100/0 | cover-adv 10/90/0 |
| A. Entry cap | at most N intruders in the disc at once; the rest wait outside | N=3: 0/100 (ow-turtle 3% expire). N=2: cover-adv 10% win, ow-turtle 20% expire | same as N=2 |
| B. Area attack | Argo hit also hurts intruders within 6 m (3 cells) | 100% splash: still 0/100/0; with cap 2: cover-adv 17% win, ow-turtle 23% expire | cover-adv 17/83/0 |
| C. Stronger overwatch | overwatch always hits, costs 1 AP | 0/100/0 | ow-turtle 0/50/50, others 90-100% wiped |
| D. More Argo power | 14 AP, overwatch as C, damage 60 | cover-adv 7/93/0 | cover-adv 67/33/0, rusher 27/73/0, split 37/37/27 |
| E. Smarter Argo bots | not prototyped | | |

**Reading it.** Only a cap plus big Argo power moves the result (D with N=2: 67% win). A or B alone barely move it; slowing
intruders to 10% in the turn or 14 AP alone get cover-adv to 23% and 47% at N=2 and nothing at N=4. A 4-player rush
beating a lone AI is arguably right for a mission **(guess)**, so the cheap honest choice is A with N=2 or 3 and accept that
a full group usually wins; D is what makes the Argo a real fight but is a large buff against solo intruders (not re-measured).
Option E would need a bot that kites and focuses the nearest intruder; the pocket has no AI of its own, so it matters
only for the harness and any Argo bot we ship.

**Suggested pick (guess):** A (cap 3 intruders, the cheapest rule, enforced in `pocket_server.cpp` at entry) plus a moderate
D (AP 10, overwatch 1 AP), then re-run the harness. The person's call.
