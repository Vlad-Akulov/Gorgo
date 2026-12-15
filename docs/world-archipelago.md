# Archipelago (fourth setting)

Design line: "Most regions are islands. Storms cut 2 to 3 sea lanes each season, announced a season ahead, and
sea monsters guard the straits." Prototype in `maps/archipelago_proto/` (192x128 tiles of 16 m, seed 31, symmetry
`none`). Same layers as the other settings (terrain, height, region, overlay.bin) plus `harbors`, `sea_lanes`,
`storms`. Regenerate: `python3 tools/map/gen_archipelago.py` (about 30 s on 4 cores, 64 candidate seeds,
deterministic for any `--jobs`); verify with `tools/map/check_map.py` (dispatch on id `archipelago*`).

## Geography

Eleven islands, none touching another: no foot route between islands, only ships. Foot rules are inside an island.
- `isle_center`, Kraken's Crown: big (about 680 tiles), a ridge of hills and one peak, a deep bay with the great legend.
- Four home islands (about 340 tiles each), one per corner, each with one harbor and a short road capital to harbor.
  Sparta and Thebes are islanders like Athens and Argo and start with the same fleet (2 ships, 1 ferry; guess).
- Four neutral city islands (Delos, Naxos, Paros, Melos), one beside each home, one minor monster each.
- Two shrine islets (Samothrace, Kythera) in the west and east channels.
Goods: homes 5 each, neutral cities 5, shrines 5, centre 12 (grain 2, bronze 4, silver 3, favor 3).

## Sea lanes and storms

`harbors` are beach tiles next to sailable water. `sea_lanes` (27) join harbors of different islands, waypoints all on
water (routed through a lattice of buoys, first and last waypoint are the harbor tiles). Each island has at least
three lanes. Every heroic monster sits on a lane waypoint (a lane is routed through it).
`storms.schedule[s]` for season s = 0..15 (4 seasons a year, 6 minutes = 21600 ticks each, the Troy timer) lists `cut`
lane ids (2 or 3), plus `announced_tick = active_from_tick - 21600`, `active_from_tick = s*21600`.
Derived from the seed: `splitmix64(seed ^ fnv1a64("storm:<season>:<k>"))` picks lanes (`storm_schedule` in
`check_archipelago.py`); a pick is retried if it cuts a lane that was cut the previous season or splits the island graph.
Rule, checked for all 16 seasons: the remaining lanes connect every island (so every harbor, harbors on one island are
joined by land) and no lane is cut two seasons in a row.

## Monsters

- Legend: `kraken_crown` (behavior `kraken_leviathan_head`) in the central bay.
- Heroic (3): `cetus_a`, `cetus_b` (`cetus_sea_beast`), `charybdis`; deep water, at least 600 m from every home harbor and
  capital and 400 m from any land (as Troy), on a lane.
- Minor (4): `harpies_roost`, `harpies_roam` (route, seeded), `sirens_rock`, `crabs_strand`, one per neutral city island.

## Fairness (limit 12 percent)

Sea path = free sailing over water, 8 neighbours, from each home harbor. Seed 31, spreads: centre island 0.9%
(743 to 749 m), nearest neutral city 0.8% (362 to 365 m), nearest monster 0.7% (420 to 423 m), goods of own island plus
nearest two 0.0% (15 each), home area 2.0% (337 to 344 tiles). Score 0.043; 53 of 64 candidates pass, 11 failed to build.
Homes sit the same gap from the centre, and the gaps and island sizes are corrected in 4 passes before the search scores
the layout, so the search mostly picks among already fair candidates (same idea as Troy's construction).

## Guesses

- Season 0 storm is announced in the lobby (tick -21600); a storm blocks lane travel for the whole season.
- Fleet of 2 ships and a ferry per home; goods totals; Charybdis as a heroic although its entry is tier legend.
- Heroic spots are the few open-water lattice nodes that meet both rules, so they sit near the map edge and the lane to
  them is a short dead-end; the great legend is a Kraken in a bay (sea habitat only) rather than on dry land.
- Sea cost ignores storms and monsters. Home to centre: about 45 tiles of open sea each way.
