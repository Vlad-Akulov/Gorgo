# Gorgo prototype 0: one shared map, a shooter and an RTS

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
