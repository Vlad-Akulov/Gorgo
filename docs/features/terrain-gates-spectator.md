# Cliffs, gate surroundings, spectator minimap

- `MapView._build_cliffs`: a sheer rock face on every mountain edge that meets open ground, on the exact line the sim blocks (`GameMap::fits`), so the visible rock is what stops you. Top edge is hash-jittered so neighbouring tiles agree.
- `Landmarks._gate_surroundings`: stone plaza, ring of standing stones (doorway approach kept open), two flickering braziers with warm lights.
- Spectator: key 5 / button jumps to Odysseus (`RtsView.odysseus_pos`, the hero of the highest player number); minimap shows Odysseus as a teal ring and every trader/caravan as an amber diamond.
