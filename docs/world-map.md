# The shared world map

One map, one set of entities, four ways of looking at it. Nothing here is a
per-genre slice or an instance: a Spartan walking, a Theban army marching, an
Athenian ship sailing and an Argo squad landing all stand on the same ground,
at the same moment, and can all see each other (subject to fog).

Items marked **(guess)** are my proposals, not decisions. The person has said
only that the map is shared and that factions interact on it.

## Files

| File | What it is |
|---|---|
| `maps/proto0.json` | Prototype 0: Sparta (shooter) vs Thebes (RTS) on 64x64 tiles of 4 m, in the format of `docs/prototype.md`. This is the map the first playable loads. |
| `maps/crete_proto/` | The full-size design map, the real target. 192x128 tiles of 16 m (3072 m x 2048 m), 17 land regions, 4 seas, 4 home cities, 7 legendary monsters, sea lanes, the Labyrinth. `map.json` plus three raw byte layers (`terrain.bin`, `height.bin`, `region.bin`, one byte per tile, row-major from the north-west). `preview.png` is a picture of it. |
| `tools/map/gen_proto0.py`, `gen_crete.py` | Generators. The committed maps are their output (integer hashing only, no randomness from the platform). |
| `tools/map/check_map.py` | Checker for both formats: sizes and hashes, reachability, fairness spreads, rivers and fords. `python3 tools/map/check_map.py maps/proto0.json maps/crete_proto/map.json` |

Coordinates: x east, y south, metres from the north-west corner; height in
metres. This is why `proto0.json` can use tiles and the server can use
centimetres: both are the same plane. For Godot, x maps to X and y to Z.

## The world (Crete, full map)

An island, **not symmetric** (the person's decision: a little unfairness is
fine, and hand-made maps must never be symmetric). Instead the map is
procedural and fair by search: `gen_crete.py` jitters the coast, the two
mountain massifs and every region's position from a seed, scores each
candidate (foot distance from every home to Knossos, to its nearest neutral
city and to the nearest mountain; goods in the nearest regions; distance to
the monsters; region areas), and keeps the best one that stays within 12%
spread. The chosen seed and its scores are recorded in `map.json`
(`symmetry: "none"`, `fairness`), and the checker recomputes them, so a stale
map fails. Roughly 1 candidate in 30 passes at the current jitter.

```
        Thebes (NW)    Heraklion Harbor (N)   Athens (NE)
              \                |                /
 Mount Ida --- Kydonia ---- KNOSSOS ---- Malia --- Mount Dikte
              /                |                \
        Sparta (SW)    Matala Harbor (S)      Argo (SE)
```

- **Four home cities**, one per faction, in the four corners. Each is the same
  walking distance from Knossos (58 to 59 tiles, about 930 m) and from its
  nearest neutral city. Sparta is next to Thebes on the west, Athens next to
  the Argo on the east. **(guess)** the pairing: the horde and the shooter fight
  over Ida; the trader and the sailors share the eastern strait.
- **Knossos**, the centre: a sacred city with the highest Favor and the
  Labyrinth beneath it. Every home reaches it at the same cost, so it is the
  natural last stand.
- **Four neutral poleis** (Kydonia, Malia, Phaistos, Zakros): the contested
  farmland ring. Capturable cities that pay Grain. Each sits between two homes.
- **Two mountains** (Ida west, Dikte east): the Bronze and Silver. Shared by the
  two homes beside each.
- **Two harbors** (north, south): Silver ports on the sea lanes.
- **Four outer wilds**: harpy roosts and Favor shrines, behind each home.
- **Four seas** and **six sea lanes** joining the harbors and the two coastal
  homes. Lanes are the Athens and Argo routes; ground factions can raid the
  harbors that feed them.

Goods in the nearest regions to each home come to exactly the same total (21.2
for every faction), and the checker keeps it that way.

### Home cities, contested zones, landmarks

Every region has a `kind`, a `goods` yield (Grain, Bronze, Silver, Favor), and
its neighbours. Homes also record a `capital` (where the builder and the RTS
core sit) and a `harbor` (the nearest beach, where ships dock). The contested
zones are the ones every faction has a reason to want: Knossos, the four
poleis, the two harbors, the two mountains. Wilds and homes are safe to ignore
for a while, which is what gives each player a breathing space.

### Neutral legends

| Monster | Tier | Where | Why every faction cares |
|---|---|---|---|
| Minotaur | legend (the one) | Labyrinth under Knossos | The Labyrinth victory and the Horn relic. Grows stronger each failed attempt. |
| Cretan Bull | heroic | Roams a loop through the four poleis | Bait. Wherever it goes, it ruins that city's output for a season, so it pulls the shooter, the RTS and the builder into the same fight. |
| Talos | heroic | Circles the coast on a public schedule | Bronze haul and the Ichor relic. Threatens every harbor and beach landing in turn. |
| Scylla, Charybdis | heroic | Western and Eastern Straits | Make the sea lanes dangerous. Twins, so both lanes are equally hard. **(guess)** The design doc said 2 to 3 heroics; this is 4 because of the twins. |
| Harpy flocks (x4) | minor | Outer wilds | A small Favor reward, and air defence for whoever tames them. |

Roaming monsters start at a seeded point on their loop, so no faction can be
set up next to them by the layout.

### The Labyrinth

A second layer under Knossos (`labyrinth` in `map.json`): 41x41 cells of 4 m,
entered by two gates beside the palace. Each season it reshuffles, and two of
four shafts open between mirrored poleis, giving a shortcut past the centre.
The maze is a pure function of `(match_seed, season)`, so the server replicates
only the season number and every client builds the identical maze. The Argo's
mission grids can use the same generator. (The generator is not written yet.)

## How each genre sees the same space

Everything is placed in metres on the one plane. What changes is the camera,
how much of the world it asks the server for, and the grid it thinks in.

| Faction | Camera and scale | Sees | Acts through |
|---|---|---|---|
| Sparta (shooter) | First person, 1:1. Crosses the island in about 5 minutes at 10 m/s. | Everything within about 250 m, and in line of sight. | Its own body. A Standard planted on the ground. |
| Thebes (RTS) | Top down over 16 m tiles, zooming from a region to a few hundred metres. | What its units and buildings see (fog of war). | Orders to groups. |
| Athens (builder) | Region and city zoom, with a map layer for lanes. | Its own cities in detail, the public strategic layer everywhere else. | Buildings, ships, decrees. |
| Argo (tactics) | Sails the map layer, then fights on a grid. The grid is a window of the real ground: 2 m cells cut from the terrain. | The map layer, and the pocket it opened. | Quest choice, then turns. |

The strategic layer is public by design: region owners, cities, Standards,
monsters' coarse positions and lanes are visible to everybody. Local detail
(individual unit bodies, cover, bullets) is only sent to clients whose camera
or fog reaches it.

### The turn-based problem **(guess)**

The doc froze a whole contested region for three minutes while an Argo mission
played. That makes the world non-shared for the other players there, which is
exactly the failure the person warned about. Proposal: a mission opens a
**pocket**, a disc of about 64 m around the site, visible on the map to
everyone. Inside it, time is turn based: units there take turns, each actor on
a clock of a few seconds. Outside it, the world keeps running. A Spartan or a
Theban squad that walks into the pocket is drawn into the mission as a
real-time-limited participant, so enemies can intrude and the Argo can plan
for them. This needs prototyping before the rules are fixed.

## What the server replicates

Static content is **not** replicated. `map.json` and the three layers are
identical files on the server and every client, named by their `sha256`
values, and the connection should be refused if the hashes do not match
(this needs a field in the handshake; the network thread owns that).
Terrain, regions, lanes and monster routes are all content.

What is replicated is the small set of mutable things on top of the map. All
positions are centimetres in a signed 32 bit integer, as in `prototype.md`; the
whole world is 307,200 by 204,800 cm.

| Entity | Count | State (bytes, fits the 128 byte limit) | Who gets it |
|---|---|---|---|
| Region | 21 | owner (1), control per faction (4), standards (1), season effects (2) | Everyone, always. Low priority. |
| Monster | 12 | species (1), health (2), position (8), state (1), target (4) | Coarse position to everyone; the fighting detail only to clients that see it. |
| Force (units, as groups) | many | owner, region, strength, position, heading, state | The owner, plus anyone who sees it. |
| Body (shooter hero) | 1 per Spartan | position, velocity, yaw, health | Within about 250 m. |
| Standard, tooth field, building | many | position, owner, health, progress | Visible to anyone who sees it; Standards are public. |
| Ship | many | lane, progress, owner, cargo | Everyone on the lane, plus the owner. |
| Pocket | few | centre, radius, turn state, clock | Everyone. |
| Labyrinth | 1 | season number, which shafts are open | Everyone. |

The `tag` on each entity should carry the owner and the region index, so the
interest function can decide without a lookup. Region and coarse monster data
being public is what makes the shared map real: a faction always knows who is
strong, who is moving and who is threatened.

## Rules the checker enforces

No rule asks for symmetry. Fairness is a set of soft limits that the
generators search for.

Prototype 0: dimensions and row lengths match; every character is in the
legend; starts are walkable and connected; the chokepoint row is the only
land route between the halves; the starts are within 12% of each other in
walking distance to the chokepoint; each half has at least two bronze mines
within 20 tiles of its start, and the two nearest mines are within 15%;
walkable area per half is within 10% and forest cover within 20%.

Crete: layer sizes and hashes; every home reaches every region on foot
(through fords); the recorded `fairness` scores match a recomputation and
each spread is within 12%; lane ends are on beaches and their waypoints are on
water; the overlay (below) is on land, rivers and cliffs block foot units, and
at least two homes need a ford.

## Building sites, cover and the fourth setting

- **Building sites and cover:** `tools/map/gen_sites.py` writes `sites.json` for Crete, Troy and Arcadia (plots by
  size, balanced per home; cover objects for the shooter and the tactics pocket). Schema and the pocket mapping are
  in [world-sites.md](world-sites.md). Run order is now `gen_crete`, `gen_water_roads`, `gen_sites`, `gen_scatter`
  (decoration stays clear of plots and cover).
- **Archipelago:** `maps/archipelago_proto/`, island setting with storms that cut sea lanes each season; see
  [world-archipelago.md](world-archipelago.md).

## Not done yet

- The Labyrinth: owned by its own thread (a seasonal generator).
- The Argo's tactics grid cut from terrain.
- Other settings from the design doc (Underworld, Archipelago; Troy and Arcadia are below).
- Region borders are Voronoi cells; a hand-drawn pass would look better.
- Heights are in the data but prototype 0 is flat, so `proto0.json` has none.

## Rivers, roads and scatter

Generated after the base map; they do not change `map.json` or the base layers.
Run `gen_crete.py`, then `gen_water_roads.py`, then `gen_scatter.py`, because
each reads the previous one's output and refuses stale input.

- `tools/map/gen_water_roads.py` writes `roads_rivers.json` and `overlay.bin`
  (one byte per tile: 0 none, 1 river, 2 road, 3 ford or bridge, 4 cliff).
  Rivers (1) and cliffs (4) block foot units; fords (3) and roads (2) do not.
  Each home gets a barrier river rising on its massif, closed at the head by a
  cliff wall running to the coast, so it cannot be walked around, plus a few
  extra rivers. Roads are A* routes between homes, Knossos, cities, ports and
  wilds. Soft fairness goals: each home needs the same number of fords to
  reach Knossos, and road lengths to Knossos stay within 15%.
- `tools/map/gen_scatter.py` writes `scatter.bin` and `kinds.json`: about
  127k trees, shrubs and rocks placed by blue noise, kept off roads, rivers,
  cliffs and city centres. **Cosmetic and client-side only. The server must
  never load, replicate or checksum it.**
- All scripts are deterministic and use integer hashing only.

## The Plain of Troy (second setting)

`maps/troy_proto/`, made by `tools/map/gen_troy.py` (seed 23 of 192 searched, about
32 s on 4 cores), checked by `tools/map/check_troy.py` through `check_map.py`.
Same format as Crete (192x128 tiles of 16 m, three layers) plus `overlay.bin` written
by the generator (0 none, 1 river, 2 road, 3 ford, 4 cliff **or wall**) and a `siege`
object. **Not symmetric**: the Aegean is on the west, Mount Ida on the east, the
Hellespont wedge cuts the north-west corner.

- **Geography.** The rivers Simois (north) and Scamander (south) run from Ida to
  the sea; three fords in all (1 + 2, which river gets two is seeded). Troy stands on
  its hill near the centre-east inside a wobbly wall ring with three gates (Scaean,
  Dardanian, Trojan). The Achaean beachhead is on the shore between the rivers.
  Two homes lie north of the Simois and two south of the Scamander, so every faction
  crosses a ford to reach Troy. Athens and Argo have a coast; the other two are inland.
- **Regions.** Troy, the beachhead, 4 homes, 4 neutral cities (Zeleia, Dardania,
  Thymbra, Lyrnessus, named west to east after the seeded layout) and Tenedos on an offshore
  island (sea only, five sea lanes), Ida, two wild vales, two seas.
- **Monsters.** Legend: Xanthus, river-god of the Scamander. Heroic: the Chimaera (Ida)
  and the sea serpents Porkes and Ketos (north and south of the beachhead). Minor: harpies
  and crabs near the coast, wolves and harpies on the Ida side (those two roam a loop).
- **Siege object.** `walls.polygon`, `gates` (position, approach, cells), `timer`, `prize`.
  Wall tiles block foot units; the gates are open (road). Each gate `position` lies on a polygon edge (within 0.5 m, checked). **(guess)** the timer: 60 Hz,
  a season is 21,600 ticks (6 min), the walls fall at tick 64,800 (end of autumn) and
  crack at 50, 75 and 90%. **(guess)** the prize: 60 Kleos (proto0's goal is 150) to the
  faction holding the most control of Troy at `fall_tick`; holding it earlier pays nothing.
- **Fairness by construction, then search.** Per seed the four homes sit at the same
  foot distance from Troy, each gets a neutral city and a monster lair at one common
  distance, and the serpents are berthed in open water (at least 600 m from every capital and
  harbor, 400 m offshore), choosing the berths that level the monster distances. The seed
  search then keeps the best of the candidates within 12% on: foot distance to Troy, to the
  nearest neutral city, to the nearest lair; goods of the four nearest regions; mean
  straight distance to the fixed legends; home area. Seed 23: all spreads at or below 9.4% (nearest-lair distance is the widest).
  Tenedos is excluded from the foot metrics (ships only). Porkes is 602 m from Athens' harbor and
  Ketos 627 m from Argo's, so the sea factions meet them first.

## Arcadia (third setting)

`maps/arcadia_proto/`, made by `tools/map/gen_arcadia.py` (seed 46 of 96 searched, about
35 s on 4 cores; `--jobs/--seed/--candidates`), checked by `tools/map/check_arcadia.py`
through `check_map.py`. Same format as Troy (192x128 tiles of 16 m; terrain, height, region and
`overlay.bin`: 0 none, 1 river, 2 road, 3 ford, 4 cliff). **Landlocked and not symmetric**: no sea
and no `sea_lanes`. The one body of water is Lake Stymphalia in the west (terrain 0 deep and 1
shallow, both sailable, neither walkable; shore marsh is terrain 2).

- **Geography.** A high plateau with Megalopolis (the centre city) in the middle; Mount Cyllene
  (north-east) and Mount Maenalus (south) massifs; the Ladon (north) and Alpheus (south) run from the
  east edge into the lake, two fords each. The Ladon gorge is a stretch with cliffs (4) on both banks and
  one open ledge, the dragon's lair. Two homes lie north of the Ladon and two south of the Alpheus, so
  every faction crosses a ford to reach Megalopolis.
- **Homes.** Athens and Argo sit on the lake shore with a harbor and `lake_lanes` (ferries: Athens-Argo,
  and each to Stymphalos); Sparta and Thebes hold highland valleys (no harbor).
- **Regions.** Megalopolis, 4 homes, neutral cities Stymphalos (lake shore), Tegea, Mantinea,
  Orchomenus, the two massifs, Ladon Gorge, two pastoral vales (grain), the Grove of Pan (favor), the
  Lykaion Mines, and the lake. `shrines` (of Pan, favor) and `mines` list positions.
- **Monsters.** Legend: Ladon, the hundred-headed dragon (gorge). Heroic: the Erymanthian Boar
  (roams a closed loop), the Nemean Lion (hill lair), the Stymphalian Birds (marsh on the lake shore).
  Minor, one near each home: wolves and Maenads (both roam a loop) and two satyr packs. Every lair and
  route point is at least 400 m from every home (checked).
- **Rules (guess).** The design doc names no Arcadia twist, so `rules` holds a guess: in winter,
  tiles above 120 m close to wagons and cost foot units double (the passes shut); the holder of a shrine of
  Pan may spend Favor once a season to panic enemy units within 120 m.
- **Fairness.** Same construction and seed search as Troy: homes at one foot distance from Megalopolis,
  one neutral city and one minor lair per home at one common distance, heroic lairs chosen from
  candidate sets to level mean monster distance. Seed 46: all spreads at or below 8.0% (city path),
  goods 4.3%, the rest at or below 2%.

## Per-monster seed in map.json (adopted)

`start_index` is "seeded", so server and clients must derive the same start point. Spec:

- Every monster with a `route` carries `"seed"`: an unsigned 64-bit **base seed** as a canonical decimal string (JSON
  numbers lose precision above 2^53). The generator sets it to `splitmix64(map_seed ^ fnv1a64(id))`
  (`tools/map/seedutil.py`; `map_seed` is the map's own `seed` field). It is a pure function of the map and the id.
- The effective route seed at runtime is `route_seed = splitmix64(base ^ match_seed)`, with `match_seed` the u64 the
  server announces for the match. The map therefore does not fix where roamers start: each match gets its own
  starting points (so no faction is set up next to a roamer by the map), while server and all clients agree because
  they share `(base, match_seed)`. Same map and same match seed always reproduce the same roaming.
- `tools/map/check_map.py` verifies that every routed monster in every `maps/*/map.json` has a canonical decimal seed
  matching the formula.
- Note: the old client default `WanderRoute.seed_from_string(id)` (plain FNV-1a 64 of the id) is not this value; the
  C++ `wander::splitmix64` and the client must both implement `splitmix64(base ^ match_seed)` on the u64 parsed from
  the string. **Implemented:** C++ `wander::effective_route_seed` and `wander::parse_seed`, and the Godot
  `WanderRoute.effective_route_seed` and `parse_seed`, with the same known-answer tests. The client's `match_seed`
  defaults to 0 until the server's match-start message carries the real one (protocol not changed yet). The id hash is
  only the fallback for maps without a `seed` field.
- Route speed and pause come from `assets/behavior/*.json` on both sides (docs/monster-behavior.md).

Crete labyrinth gates: the fair Labyrinth puts its gates at cells (20,0) and (20,40) of the 41x41 grid, 20 cells =
80 m from the Knossos centre, so `labyrinth.entrances` are now regenerated to y = 920 and 1080 (x = Knossos centre
x 1560). The old 952/1048 came from the old generator. `world/labyrinth/check_map_gates.py` checks this.
