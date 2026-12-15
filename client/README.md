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
