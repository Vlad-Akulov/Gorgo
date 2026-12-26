# Godot bridge protocol

`gorgo_client_bridge` is a normal game client (UDP, the game protocol) that the Godot front end talks to over **loopback UDP with JSON text datagrams**. Godot never speaks the game protocol itself.

```
gorgo_server --map maps/proto0.json --port 7000
gorgo_client_bridge --server 127.0.0.1:7000 [--faction sparta] --listen-port 7101 --godot-port 7102 [--name NAME]
```

**One bridge, any seat.** `--faction` is optional now. Without it the bridge idles (sending `status` with `connected: false` every second) until Godot says `{"t":"hello","faction":N}` (1 Sparta, 2 Thebes, 3 Argo, 4 Gods, 5 Merchants); it then joins that seat. A hello for another seat leaves the old one and joins the new one, so the Godot menu alone picks the seat. Godot repeats its hello with every not-connected status, so either side may start first. With `--faction` the bridge joins that seat at start, and a later hello can still switch it. `tools/play.sh` starts server, bridge and Godot with one command.

- Godot sends to `127.0.0.1:<listen-port>` (default 7101) and receives on `127.0.0.1:<godot-port>` (default 7102; Godot must bind it).
- The bridge only accepts datagrams from `127.0.0.1`. One JSON object per datagram, UTF-8, under 60,000 bytes. Unknown or malformed messages are ignored.
- Units: metres and radians. Positions are from the map's top-left corner, as in the sim: yaw 0 faces +x, positive yaw turns toward +y.
- If the match ends the server disconnects everyone and restarts; the bridge reconnects by itself and sends a new `welcome`.

## Godot -> bridge

Input, every frame. The bridge repeats the last input every 16 ms if none arrives.

```json
{"t":"input","mx":-127..127,"my":-127..127,"yaw":0..65535,"pitch":-32767..32767,"b":0..255}
```
`mx` strafe (+ right), `my` forward, `yaw` 65536 steps per turn, `pitch` -32767..32767 = -90..+90 degrees. `b` bits: 1 fire, 2 jump, 4 bash, 8 plant, 16 use (enter or leave the Labyrinth, on the press). Out-of-range values: the whole message is dropped.

Commands (Theban player):
```json
{"t":"cmd","type":"move|attack_move","units":[ids],"x":metres,"y":metres}
{"t":"cmd","type":"stop","units":[ids]}
{"t":"cmd","type":"sow","building":id,"kind":1}
{"t":"cmd","type":"sell"}   (Spartan: all goods to the shop; add "target":trader_unit_id to sell to a Theban Trader within 6 m)
{"t":"cmd","type":"power","id":4,"x":120.0,"y":90.0}   (Gods seat; id 1..6, x/y for Earthquake and Summon only)
{"t":"cmd","type":"trade","act":1,"a":3,"b":140}   (Merchants seat; act 1 price group a to b%, 2 withhold bit a on/off b, 3 ship, 4 guard)
```
`units`: 1 to 64 entity ids. `kind`: 1 runner, 2 shieldwall, 3 brute, 4 worker (mines Bronze, cannot fight). Every command is answered by a `cmd_result`.

## Bridge -> Godot

`welcome` (on join):
`{"t":"welcome","player":0,"faction":1,"map":"proto0","tick_hz":60,"kleos_goal":150,"match_seconds":600,"seed":1234}`. `faction`: 1 Sparta, 2 Thebes. Load the terrain from `maps/<map>.json`.

`world` (up to ~60 per second, when a new snapshot arrived):
```json
{"t":"world","tick":n,
 "me":{"bronze","kleos","faction","standards","hero_alive","respawn_ds","income","pop","pop_cap"},
 "match":{"sparta","thebes","left","phase","winner","goal","athens","merchants"},
 "units":[[id,x,y,hp,heading_rad,kind,flags,order,owner]],
 "heroes":[[id,x,y,z,yaw_rad,pitch_rad,hp,flags,cooldown,owner,vx,vy]],
 "buildings":[[id,x,y,hp,kind,faction,progress,flags,owner,queued]],
 "nodes":[[id,x,y]]}
```
- `me` is private to you. `bronze` only means something for Thebes; `respawn_ds` is tenths of a second. `pop` is live plus queued Theban units and `pop_cap` the most Sow allows (80); a Sow over the cap is answered `population_cap`.
- `match`: kleos of each side, seconds `left`, `phase` 0 waiting / 1 running / 2 over, `winner` 0 none (draw) / 1 Sparta / 2 Thebes.
- Unit `kind`: 1 runner, 2 shieldwall, 3 brute, 4 worker. `order`: 0 idle, 1 move, 2 attack-move, 3 attacking.
- Building `kind`: 1 Standard, 2 tooth field, 3 tower (village defence). `progress`: percent of the unit being sown. `queued`: units waiting.
- `flags` bits: 1 hurt (flash), 2 attacking, 4 moving, 8 dead (hero waiting to respawn), 16 airborne (hero).
- Hero `cooldown`: 0 ready, 255 just fired. `x,y,z` metres, `vx,vy` m/s.
- `local` (Spartan only, present once the first hero snapshot has arrived and the bridge has loaded the map from `--maps-dir`): `{"x","y","z","seq","corr","alive"}`, the bridge's **prediction of your own hero**, in metres. It runs ahead of the `heroes` entry for your hero by about one round trip and responds to your input at once; use it for the camera and for drawing your own hero, and keep using `heroes` for everyone else. `seq` is the newest input applied locally; `corr` is how far the last reconcile with the server moved the hero (0 almost always; a few cm after a lost input); `alive` is false while dead or before the first state (use `heroes`/flags then). Without `local` (no map, Thebes) draw your hero from `heroes`. The world message is now also sent whenever `local.seq` advances, i.e. at up to 60 Hz even when no new snapshot arrived. Look direction is not predicted by the bridge: aim with your own mouse yaw/pitch, which you already send.
- `monsters` (when the server was started with `--monsters <map.json>`): `[[agent_id,x_cm,y_cm,heading,mode,flags,kind],...]`, integers, the wandering monsters in your interest range (same rules as units). `agent_id` is 1 + the index in the map's `monsters[]`; `heading` is 16-bit turns; `mode` 0 patrol, 1 chase, 2 return; `flags` bit0 moving, bit1 swinging (an attack wind-up is under way); `kind` 0 routed, 1 lair, 2 zone. They are sampled at 20 Hz of match time (`tick * 20 / tick_hz`). The `welcome` message's `seed` is the match seed: with it a client can compute the same paths itself (`MonstersBuilder.set_match_seed`) and use these rows only as the authority; `MonstersBuilder.apply_world_message` does both. While `mode` is 0 the path is the predictable patrol; in chase and return the server's rows are the only truth.
- `fx` (with `--monsters`): the monsters' special attacks in sight, `[[entity_id,shape,x_cm,y_cm,heading,owner_agent,size_cm,age],...]`, integers. `shape` 0 projectile (x,y is where it is now, `size_cm` is its speed in cm/s, fly it along `heading` between packets), 1 breath cone (apex x,y, `size_cm` long, 30 degrees either side), 2 stomp ring (centre x,y, radius `size_cm`), 3 charge streak (start x,y, `size_cm` long). `age` counts 20 Hz ticks since it appeared; cones, rings and streaks last 10 ticks. The server already applied the damage: this is only for drawing. `AttackFx.apply_world_message` (client/godot_map/monsters/attack_fx.gd) draws them with placeholder meshes.
- The world is what the server shows *you*: the Theban only sees what is within fog range; the Spartan sees units near their hero. An entity that is missing was not removed, it may just be out of sight until the next message that contains it - treat a `world` message as the complete current picture.

`events` (cosmetic ones may be lost; they are batched):
```json
{"t":"events","list":[{"type":"fire","a":heroId,"b":player,"x":m,"y":m,"dx":dirx,"dy":diry,"value":cm_travelled}]}
```
`type`: `fire` (value = distance in cm), `hit` (a = victim id, value = damage), `kill` (a = victim id, b = killer player, value = unit kind, or 100+building kind), `standard_planted`, `standard_lost`, `hero_died`, `hero_respawned`, `unit_sown` (value = kind), `match_over` (value = winning faction, 0 draw).

`cmd_result`: `{"t":"cmd_result","result":"ok|not_allowed|invalid|cannot_afford|queue_full|match_not_running|population_cap"}`

`{"t":"lobby"}` from Godot (the menu) leaves any seat; the bridge then sends `{"t":"seats","seats":{"1":"bot","2":"player","8":"held",...}}` about once a second, keyed by faction.

`{"t":"server","addr":"IP:PORT"}` from Godot (the menu) makes the bridge play on that server from the next `hello` or `lobby`; an address it cannot read is ignored.

`status`, on change and once a second: `{"t":"status","v":3,"connected":true,"denied":null,"problem":null}`. `v` is the version of this JSON protocol. `denied` is `"seat_taken"` when that faction already has a human (join a different faction), `"seat_held"` while it waits for a player who lost connection, or `"bad_request"`. `problem` is `"no_answer"`, `"wrong_version"`, `"lost"`, `"server_full"` or null.

## Pocket (Argo tactics view)

Only when the server runs with `--pocket-demo` (one mission near the middle of the map, for the whole match). The game
protocol carries it as `PocketArena` (once per join), `PocketState` (about 10 Hz, at once on a hit, phase change or
someone crossing the disc edge) and `PocketOrders` (up; `game/include/gorgo/game/pocket_wire.h`). The bridge turns them into JSON.

Bridge -> Godot:

- `pocket_arena`, on join and repeated with each status (so repeat copies are equal): `{"t":"pocket_arena","cx_cm","cy_cm","radius_cm","opened_tick","open_ticks","turn_ticks","ap","attack_ap","overwatch_ap","range","hit_pct","overwatch_hit_pct","cover_hit_penalty_pct","cover_damage_cut_pct","intruder_speed_pct","objective_x","objective_y","units","blocked":"<4096 chars of 0/1, row-major from the NW cell>","cover":"<4096 chars>"}`
- `pocket_state`: `{"t":"pocket_state","status":0..3,"tick":N,"turns_held":N,"units":[{"cx","cy","hp","ap","alive","armed"}],"intruders":[{"id","cx","cy"}],"hits":[{"unit","target","damage","capped","overwatch"}]}`. `status` is open, won, wiped, expired. The clock is `clock_at(open_ticks, turn_ticks, opened_tick, tick)` at 20 ticks a second.

Godot -> bridge: `{"t":"pocket_orders","unit":0..3,"orders":[{"k":"move","x":cx,"y":cy},{"k":"attack","id":intruder},{"k":"overwatch"}]}`
replaces that unit's queue (at most 8; an empty list clears it); the queue runs at the next Argo turn. Anything malformed is dropped.
Godot side: `Net.pocket_arena_received`, `Net.pocket_state_received`, `Net.send_pocket_orders(unit, orders)`; `PocketFeed.real(Net)`.
Only the Argo seat may give orders: start the bridge with `--faction argo` (one Argo client per server; it has no sim player, gets no world messages, and its welcome has `player` 255 and `faction` 3). Sparta and Thebes clients get `pocket_arena`/`pocket_state` too, so they can see the pocket.

## Try it without Godot

`game/tools/smoke.sh <build-dir>` starts a server and a bridge and runs a python script that plays the part of Godot (joins as Sparta, walks forward, checks the hero moved). CI runs it.
