# Solid terrain

What you see is what stops you.

- **Mountains:** rocks are placed and sized so none reaches more than 0.4 m past the blocked line (`PropPlacer._mountain_tiles`).
- **Trees, bushes, columns, low walls, houses, watch towers:** rounded boxes (circles when the box is empty), measured
  from the models between the knee and the head. A tree blocks with its trunk (a cypress with its foliage, which reaches
  the ground); a crown overhead does not. The shapes are in `game/include/gorgo/game/shapes.inc`. Where each one stands
  is in `maps/proto0.solids.json` (written by `godot_map/export_solids.gd`) or a fresh map's `props`.
  `PropPlacer.SOLID` is the room each takes when placed. Grass, flowers and the knee-high bushes (low bush, cistus,
  thyme) are walked through. The sim, the client's prediction, shots and unit pathfinding all use the same shapes.
- **After changing a map or the placer:** `godot --headless --path client -s res://godot_map/export_solids.gd`
  (add `-- --check` to only verify).
- **Water:** the ground drops just inside the blocked line, so the shoreline you see is where you stop.
- **Labyrinth doors** stand on the nearest open ground with no rock beside it and clear land to the south, where the
  strategy camera looks from.

- **Buildings and mines** are a few boxes each, following their walls (`PART` rows in `shapes.inc`), kept up to date by
  the sim and the bridge. Paths go round them. Tooth fields and wheat fields are walked over.
- **A changed or new model:** `client/tests/test_hitboxes.gd` fails when a drawing and its shape are more than 0.25 m
  apart (0.55 m for the Serpent Pit).

- **Shrines, trade posts, watch-fires, riddle stones, the Exchange's stalls, Labyrinth doors, a wolf den's rocks and the
  fair's stalls** are boxes too (`PART` kinds 20 and up), added by the sim each tick and by the client's prediction.
  Unlike buildings they also stop shots, and a walker slides round them.

Still passable: low and flat things (signs, pots, the moonstone's crater). Javelins pass between trees as before.
