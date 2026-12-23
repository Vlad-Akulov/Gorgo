# Spartan combat and beasts

- **Shield bash:** a Shieldwall that is rammed is stunned for 3 s and spun round, so its back (double damage) faces the hero.
- **Where a shot counts:** anywhere a unit or beast has been in roughly the last 0.15 s, because the player aims at a
  slightly old picture. Forest tiles no longer stop shots as a block; only the drawn trunks and walls do.
- **One javelin:** the surface throw is drawn from `proj_launch`. The `fire` event is only drawn in the Labyrinth.
- **Beasts:** roam up to 30 m from home and attack the nearest hero or unit of any side. They leave alone units within
  30 m of a building or 15 m of a mine. A bitten soldier who is not under a march order fights back; no bounty is paid for
  a beast a city kills. No lair discs.
- **Top-down views:** no floating names.
