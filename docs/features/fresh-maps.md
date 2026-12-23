# A fresh map every match (trial)

Off unless asked for: `tools\play.bat -FreshMaps`, `tools/play.sh --fresh-maps`, or `gorgo_server --fresh-maps`.
Without it every match plays `maps/proto0.json`, as before.

## What changes from match to match

The ridge across the middle wanders and thickens, the one pass moves along it, lakes, forests and hills are drawn anew
for each half, the two cities swap which is east, and mines, sanctuaries, trade posts, beacons, shrines and both
Labyrinth doors move about. Never mirrored.

## What always holds

- Sparta south, Thebes and Athens north on opposite sides, the port and its bay between them, open to a northern sea for the
  ships.
- One pass over the ridge, about as far from all three starts.
- Four mines on each side of the ridge. Everything can be walked to.
- Both Labyrinth doors in the open, one each side of the ridge.
- Trees and ruins block exactly where they are drawn: the map lists them ("props") and the client draws that list.

## How it works

`game/src/mapgen.cpp` builds the map from the match seed with integer arithmetic only, trying candidates until one passes
the limits. It follows `tools/map/gen_proto0.py`; that script no longer matches the committed `proto0.json` and is not
used here. The server announces the map name `fresh`; each bridge generates the same map from the seed in the welcome,
writes it to `maps/generated/` for Godot, and uses it for prediction. A late joiner does the same. Everyone needs the same
version of the game, as before.
