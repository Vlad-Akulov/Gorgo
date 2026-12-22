# God terraforming

Three Gods powers change the ground for the rest of the match. Each is an omen first (2.5 s), like the others.

| Power | Devotion / cooldown | Effect |
|---|---|---|
| Raise a crag | 60 / 20 s | one tile (8 m) becomes mountain |
| Loose a river | 100 / 45 s | up to 8 tiles of water from the nearest shore (within 12 tiles) toward the point |
| Cleave a pass | 80 / 45 s | aimed at a mountain: the shorter way through it opens (up to 10 tiles) |

A crag or river is refused if it would cover a building, mine, shrine, post, door or start, or cut any of them off.
Whoever is standing on a changed tile is set down beside it, and units plan their paths again.

- Sim: `game/src/terraform.cpp`; changed tiles replicate as objective kind 14 (schema.h).
- The bridge applies them to the map the hero is predicted on; `map_view.gd` redraws the ground, rocks and minimap.
- Bots do not use these yet.

Beasts go round a new crag or river. The optional `--monsters` roaming mode (not used by `tools/play`) keeps its own
fixed routes and does not yet take reshaped ground into account.
