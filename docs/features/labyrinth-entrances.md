# Labyrinth entrances on the flanks

The six Labyrinth entrances used to sit in a 32 m cluster at the central chokepoint, right in the middle of the fight. `default_maze_gates` (maze_host.cpp) now places them out on the flanks: two on the middle edges (10% / 90% across) and four in the quarters (22% / 78% across, 26% / 74% down), each snapped to the nearest walkable tile. Server and bridge share the function, so both agree. Nothing points at them: finding one is map exploration. The placement is a guess.
