# Ariadne's map

A hero who holds the map sees the whole Labyrinth (walls, unopened shards, the heart, the gates and the Minotaur) in the top-right corner while inside it. Without it the maze is a blind run.

- Who: the Spartan and Odysseus (both are Sparta-faction seats). `Player::maze_map`.
- How to get it: slay your first beast (any beast, `hit_beast`), or rob the Merchants' till (`loot_shop`, the Spartan's Loot or the infiltrator's heist).
- Wire: bit 7 of the Spartan-faction `reserved[4]` byte (the low 7 bits stay the merchants' discount percent); the bridge sends `me.maze_map`.
- Client: `client/scripts/fps/maze_map_hud.gd`, updated from `fps_view.gd`.
