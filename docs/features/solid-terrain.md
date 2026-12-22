# Solid terrain

What you see is what stops you.

- **Mountains:** rocks are placed and sized so none reaches more than 0.4 m past the blocked line (`PropPlacer._mountain_tiles`).
- **Trees, columns, low walls, houses, watch towers:** solid circles. `PropPlacer.SOLID` gives the radius of each at body
  height; `godot_map/export_solids.gd` writes them to `maps/proto0.solids.json`, which `GameMap::load_file` reads. The sim,
  the client's prediction and unit pathfinding all use it. Shrubs, grass and flowers stay passable.
- **After changing a map or the placer:** `godot --headless --path client -s res://godot_map/export_solids.gd`
  (add `-- --check` to only verify).
- **Water:** the ground drops just inside the blocked line, so the shoreline you see is where you stop.
- **Labyrinth doors** stand on the nearest open ground with no rock beside it and clear land to the south, where the
  strategy camera looks from.

- **Buildings and mines** are boxes the size of their models (`building_half` in map.h), kept up to date by the sim and the
  bridge. Paths go round them and an order onto one means up to its wall. Tooth fields and wheat fields are walked over.

Still passable: the Exchange stalls, trade posts, shrines and other small landmarks. Javelins pass between trees as before.
