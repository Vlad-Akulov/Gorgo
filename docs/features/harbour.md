# The dock stands on water

The port is on the shore of a northern sea. A bay comes right up to it, the pier runs out over the water, and the
Merchants' ships sail from there and back.

- Default map (`maps/proto0.json`): the sea fills the top row, most of the second, and a bay in the third just north of
  the port. Headlands north of the two cities stay dry, so the coast is not mirrored.
- Fresh maps (`game/src/mapgen.cpp`): the same bay is carved after the clearings, around wherever the port fell.
- The client turns the dock towards the nearest water (`Landmarks.place_dock`, `MapView.water_side`). Water blocks
  walking; Traders and the Spartan reach the port from the land side, as before.
