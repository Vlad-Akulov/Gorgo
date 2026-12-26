# The Spartan's camp

The spot the Spartan starts on has a camp: three tents, a tall red standard with a lambda, a fire, a shield rack and
a spear stand on trodden earth. Every seat sees it, and the strategy minimap marks it with a red tent, fog or not.

- Drawn by `client/scripts/spartan_camp.gd`. Its back is to the near edge of the map, so the way inland is open.
- What blocks is `PART(28, ...)` in `game/include/gorgo/game/shapes.inc`, added by `GameMap::add_camp_blocks`.
  Like other fixtures it stops walkers and shots.
- The Labyrinth's map also has a `sparta` start and gets no camp.
