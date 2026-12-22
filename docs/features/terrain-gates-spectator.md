# Cliffs, gate surroundings, spectator minimap

- `MapView._build_cliffs`: a sheer rock face on every mountain edge that meets open ground, on the exact line the sim blocks (`GameMap::fits`), so the visible rock is what stops you. Top edge is hash-jittered so neighbouring tiles agree.
- `Landmarks._gate_surroundings`: stone plaza, ring of standing stones (doorway approach kept open), two flickering braziers with warm lights.
- Spectator: keys 1-5 and their buttons jump to the hero, Thebes, the Exchange, the dock and Athens; the minimap shows every trader and caravan as an amber diamond.
