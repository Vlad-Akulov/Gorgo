# God terraforming

Three Gods powers change the ground for the rest of the match. Each is an omen first (2.5 s), like the others.

| Power | Devotion / cooldown | Effect |
|---|---|---|
| Raise a crag | 60 / 20 s | one tile (8 m) becomes mountain |
| Loose a river | 100 / 45 s | up to 8 tiles of water from the nearest shore (within 12 tiles) toward the point |
| Cleave a pass | 80 / 45 s | aimed at a mountain: the shorter way through it opens (up to 10 tiles) |

The ground does not change gently. A crag bursting up hurts and dazes whoever is within 9 m, a river breaking out sweeps
whoever is within 6 m of the point aimed at (the marked circle is as wide as the harm), and a cleaved pass lays bare a lode of ore: the first Spartan to reach it gets 60 silver
and 2 goods, the first soldier 15 silver for its city. It is buried again after 2 minutes. All numbers are guesses.

A crag or river is refused if it would cover a building, mine, shrine, post, door, start, old
building or harbour building, or cut any of them off.
Whoever is standing on a changed tile is set down beside it, and units plan their paths again.

- Sim: `game/src/terraform.cpp`; changed tiles replicate as objective kind 14 (schema.h).
- The bridge applies them to the map the hero is predicted on; `map_view.gd` redraws the ground, rocks and minimap.
- The bot Gods raise a crag across the Spartan's path, or loose a river into a Theban crowd when Thebes leads (at most once a minute).

Beasts go round a new crag or river. The optional `--monsters` roaming mode (not used by `tools/play`) keeps its own
fixed routes and does not yet take reshaped ground into account.

The Gods raise no crag and loose no river within 30 m of the buildings of a side that is far behind ([god-reach.md](god-reach.md)).
