# Building sites and cover (`sites.json`)

`tools/map/gen_sites.py` writes `sites.json` (format 1) next to the layers of a map (done for `crete_proto`,
`troy_proto`, `arcadia_proto`, `archipelago_proto`; not `proto0.json`). It is deterministic and integer only, has no mirror symmetry,
and records `source_sha256` of terrain/height/region/overlay plus `map_json_sha256`, so a stale file fails
`tools/map/check_sites.py` (called by `check_map.py` when the file exists). Pipeline order: `gen_crete`,
`gen_water_roads`, `gen_sites`, `gen_scatter` (scatter keeps clear of plots and cover; its `kinds.json`
`inputs_sha256` includes `sites`). Coordinates: metres from the NW corner, x east, y south. `yaw` is degrees
clockwise seen from above: 0 = local x along world +x (east), 90 = south. Plot yaw is the facing (to the anchor,
docks to the water).

## Schema

- `sites[]`: `id`, `class` (home, centre, neutral, island, port, camp, shrine, mine, troy_inner, troy_camp),
  `region`, `anchor [x, y]`, `owner` (faction or null), `harbor` ([x, y] or null).
- `plots[]`: `id` (`<site>.<l|m|s|d><nn>`), `site`, `region`, `size` small/medium/large, `w` 12/24/48 (square
  side), `x`, `y` (even integer metres), `yaw` (0/90/180/270), `kind` house, farm, barracks, temple, market,
  wall_tower, dock (a hint, the builder may override).
- `cover[]`: `id`, `kind` low_wall, fence, rubble, olive_clump, ruin_wall, ruin_block, boulder, `x`, `y`, `w` (along
  yaw), `d`, `h` (metres, 0.1 m steps), `yaw` (multiple of 15), `cover` half/full, `region`, `ctx`
  (gate, lair, ford, settle, road, fill).
- `rules`, `counts` (totals and per region: plots by size, cover half/full, per km2), `fairness`.

## Plot rules

Footprint fully on terrain beach/plain (small also forest), under the slope limit (small 32, medium 26, large 20
percent of the 3x3 smoothed height), on no overlay tile (river, road, ford, cliff, wall; roads may border a plot),
centre in the site's region, 4 m gap between plots, 30 m from lair centres, 44 m from a home capital (spawn disc).
Docks: small plots on beach tiles with water in the 8 neighbours. Each site class is balanced: homes (and neutral
cities, ports, Troy camps) get identical counts per size class, the minimum the worst one can host, capped at the
target; docks are balanced among coastal homes. Troy: `troy_inner` plots lie inside `siege.walls.polygon`
(wall_tower for the outermost smalls), `troy_camp_<faction>` is the siege ring, 250 m out toward each home and 40 m
clear of the wall.

## Cover rules and the pocket mapping

Cover stands on dry land off overlay tiles, 2 m from plots, never within 20 m of a lair centre or a roaming route
point, and clear of spawn discs and gate mouths. Contexts: gate approaches, lairs (ring from 22 m), fords, settlements,
road markers (spacing 56 m in centre cities to 130 m in wilds, one object beside the road, parallel to it) and a fill
whose density follows the region class (centre 900, neutral 600, port/camp 450, home 420, mountain 350, wild 300
per km2). The cover within 200 m of the four capitals is trimmed to the same count (fill first, then road, ...).

`half` is `h < 1.5 m` or an olive clump (trunks, no wall). `full` is `h >= 1.5 m`. To cut a pocket (2 m cells
aligned to the pocket origin): a cell belongs to an object when its centre lies inside the object's `w x d`
rectangle, rotated by `yaw` and grown by 1 m on every side; the cell holding the object's centre always belongs.
`half` objects set the pocket **cover mask** (walkable, no effect on sight, -25 hit chance, see `docs/pocket.md`);
`full` objects set the **blocked** mask (a wall: no walking, blocks the line of sight, so it also works for
overwatch). Plots are not cut. `world/pocket` is unchanged: this file only feeds the two masks `Pocket::open` takes.

## Archipelago

Islands are separate land masses (no scatter for this map). Each home island (4) and each neutral city island (4) gets
the same plot counts per size class (the minimum the worst island hosts); the Kraken's Crown is a `centre` site, the two
shrine islets are unbalanced `shrine` sites. Every harbor in `map.json` gets small `dock` plots on beach tiles beside
the water within 40 m (docks are placed before the other plots; a harbor next to a monster or a steep coast may get
none). Cover keeps 20 m clear of lairs and of every monster position; harbors act as settlement clusters.
