# The dock stands on water

The port is on the shore of a northern sea. A bay comes right up to it, the pier runs out over the water, and the
Merchants' ships sail from there and back.

- Default map (`maps/proto0.json`): the sea fills the top row, most of the second, and a bay in the third just north of
  the port. Headlands north of the two cities stay dry, so the coast is not mirrored.
- Fresh maps (`game/src/mapgen.cpp`): the same bay is carved after the clearings, around wherever the port fell.
- The client turns the dock towards the nearest water (`Landmarks.place_dock`, `MapView.water_side`). Water blocks
  walking; Traders and the Spartan reach the port from the land side, as before.

## The port

A stone quay with mooring stones, three timber piers, two moored ships and a skiff, a stoa for the goods, a crane,
amphorae, crates and nets, and at the harbour mouth a lighthouse and a trident column.

- Modelled by `tools/assets/blender/harbour.py` (writes `assets/models/harbour_port.glb`; needs `pip install bpy`).
- The stoa, crane, cargo and net frame block, as fixed boxes (`GameMap::add_port_blocks`). The numbers there and in
  the script must match.
- No trees or ground cover within 24 m of the port.
- A click anywhere on the quay or piers means the port (12 m).
