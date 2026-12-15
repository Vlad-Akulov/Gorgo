# Gorgo client (Godot 4.5)

Godot is only the front end. All game logic runs on the C++ server; this talks to
`gorgo_client_bridge` over loopback UDP + JSON (see `docs/bridge.md`).

Run (from this folder; first time `godot --headless --path . --import` once to register classes):

    godot --path .                              # menu
    godot --path . -- --view=fps --fake         # Spartan view on a synthetic world, no server
    godot --path . -- --view=fps                # Spartan view against a running bridge

Command line (after `--`): `--fake`, `--view=fps|rts`, `--faction=1|2`, `--replay=file.json`,
`--shot=PATH --frames=N` (save a screenshot and quit), `--script-input` (scripted hero for
screenshots), `--pitch=R`, `--cam=x,y,z`, `--nowater`, `--nofog`, `--nohud`, `--noents`.
Headless screenshots: `xvfb-run -a godot --path . --rendering-driver opengl3 -- --view=fps --fake --script-input --shot=/tmp/a.png`.

## Controls (Spartan)
Mouse look, WASD move, Space jump, left mouse javelin, right mouse or Shift bash, E plant a Standard, Esc frees the mouse.

## `Net` autoload (scripts/net.gd)
- `Net.start_real(faction)`; `Net.use_fake_world(path = "", faction = 1)`
- `Net.world` Dictionary: the latest `world` message (arrays as in docs/bridge.md); `Net.me_faction` (1 Sparta, 2 Thebes), `Net.me_player`, `Net.map_name`, `Net.status`, `Net.fake`
- signals: `world_updated`, `event_received(ev)` (`type` is a string from the bridge, a number from the fake world), `welcome_received(w)`, `status_changed(s)`, `command_result(r)`
- `Net.send_input(mx, my, yaw_0_65535, pitch_int16, buttons)`; `Net.send_command({type, units, x, y, building, kind})`
- `Net.my_hero()` -> the local hero array or `[]`; `Net.repo_root()` -> folder holding `maps/` and `assets/`
- The fake world lays itself out on `maps/<map>.json` (starts, bronze mines).

Coordinates: sim (x, y) metres, y down the map -> Godot (x, 0, y). Sim yaw 0 faces +x and turns toward +y;
a Godot node facing -Z uses `rotation.y = -yaw - PI/2`.

## Spartan view (scripts/fps/)
`fps_view.gd` (scene `scenes/fps/fps_view.tscn`) draws the world and sends input; `models.gd` loads
`assets/models/<entity>.glb` via `assets/manifest.json` and falls back to primitives. The camera follows
the server's hero position (no prediction yet: that is netcode pass 4).

## Monster animation (scripts/fps/monster_anim.gd, monster_actor.gd)
The monster `.glb` files are single static meshes, so motion is procedural. `MonsterAnim` (Node3D) wraps a model
(`setup(model, gait, height_m, windup_s)`; gait is `biped|quadruped|serpent|winged|hover|stationary|multi_headed|swimmer`)
and moves an internal pivot, never the model's own transform. `set_state(State.IDLE|WALK|CHASE|ATTACK|STAGGER|DEAD, speed_mps)`,
`trigger_attack()` restarts a lunge, `tick(delta)` advances it (`_process` calls it; call it by hand in tests). Amplitudes and
frequencies scale with body size; the pivot is lifted so the model's lowest corner never goes below y = 0. Death topples sideways
over 1.2 s and freezes (it rests on the ground, no sink).
`MonsterActor` reads gait, `speed_mps` and `attack.{windup_s,cooldown_s}` for an entity from `assets/behavior/monsters_a.json` /
`monsters_b.json` (default gait `biped` when absent) and exposes `apply_server_state(pos, yaw, mode, moving)` (`yaw` is sim yaw,
`mode` is wander.h Mode): speed comes from the position delta between calls, position and yaw are smoothed, and a stationary
chaser repeats ATTACK every `cooldown_s`. `setup()` loads `models.gd` at run time, so it works with the `Net` autoload present.
Tests: `godot --headless --path . --script tests/test_monster_anim.gd`. Screenshots (`/tmp/monsters_a.png`, `/tmp/monsters_b.png`):
`xvfb-run -a godot --path . --rendering-driver opengl3 -s res://tests/shot_monsters.gd`.

## Unit animation (scripts/fps/unit_anim.gd)
`UnitAnim` (extends `MonsterAnim`) animates faction units (people, riders, beasts, boats, carts, siege) on the same static
one-mesh `.glb` models. `UnitAnim.make(entity, model_node)` looks the entity up in `assets/behavior/units.json`
(`gait, march_hz, run_hz, lean_deg, bob, sway, attack, die`, optional `lurch`, `notes`; unknown entity = plain biped). New gaits
`rowed_boat` (roll+pitch rocking, heave only lifts), `wheeled` (axle bumps), `siege` (recoil on attack); new states `MARCH` / `RUN`
(appended to `State`) run at the profile's fixed steps/s, so units sharing a `phase` march in lockstep. Attacks: `thrust` jab,
`swing` overhead arc, `shoot` recoil, `cast` rise + tremble, `ram` back off then surge. Deaths: `collapse`, `topple`, `sink`,
`crumble`, `none` (the ground clamp still applies, so a sinking boat settles low rather than going below y = 0).
Tests: `godot --headless --path . -s res://tests/test_unit_anim.gd`. Frames: `xvfb-run -a godot --path . --rendering-driver opengl3 -s res://tests/unit_frames.gd`
then `python3 tools/assets/frames_to_gif.py /tmp/unit_frames out.gif 12`.

## Argo pocket tactics view (scripts/pocket/)
XCOM-style top-down view of the Argo's turn-based pocket (rules: `docs/pocket.md`, server: `world/pocket/`).
`PocketModel` mirrors the pocket rules for previews only (paths, reach by AP, line of sight, shot odds with cover,
overwatch coverage); the server stays authoritative. `PocketFeed.fake()` animates a plausible mission with the same
snapshot dictionary the real feed will use (documented at the top of `pocket_feed.gd`). `PocketView` draws the grid,
walls, cover markers, AP pips, move path and "can reach" area, attack line with hit % and reason, overwatch zones, the
objective and the round clock. Keys: 1 move, 2 attack, 3 overwatch, Tab next unit, arrows pan, mouse hover previews.
Scene `scenes/pocket/pocket_view.tscn`. Against a real server: start `gorgo_server --pocket-demo`, the bridge, then Godot with `-- --view=pocket`
(`PocketFeed.real(Net)`; left click adds an order for the selected unit in the current mode, right click clears its queue).
Labyrinth: `scripts/fps/maze_view.gd`, live check `tests/e2e_maze.gd` (header explains how; server needs `--maze`).
Build-up and shop: HUD in `scripts/fps/spartan_hints.gd` (Spartan: keys 1-9 buy, L loots) and `scripts/rts/rts_hud.gd` (Thebes shop buttons, G sends the selection to the shop); live check `tests/e2e_trade.gd` (header explains how). The Gods seat (`--faction gods`, `scripts/rts/gods_panel.gd`) is checked by `tests/e2e_gods.gd`.
Catalogue shared by both HUDs: `scripts/shop_items.gd` (mirrors `game/src/trade.cpp`); merchant town model: `scripts/merchant_town.gd`.
More objectives (beasts, relic, riddle): `scripts/fps/fps_view.gd` (`_update_objectives`) and `spartan_hints.gd`; live check `tests/e2e_objectives.gd`.
Unit animation: `scripts/unit_motion.gd` (drives UnitAnim in both views); Spartan Q war cry / R volley in `fps_view.gd` and `spartan_hints.gd`; live check `tests/e2e_troops.gd`.
Pocket live check: `tests/e2e_pocket.gd` (header explains how). Tests: `godot --headless --path . --script tests/test_pocket_model.gd`.
Screenshots: `xvfb-run -a godot --path . --rendering-driver opengl3 -s res://tests/shot_pocket.gd -- out.png [mode] [x,y] [unit] [near]`.
