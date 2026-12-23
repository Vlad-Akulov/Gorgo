# Cast below

The Gods' power 23 (140 Devotion, 90 s): after a **4 second** warning on the ground, whoever is still in the circle
(6 m) falls into the Labyrinth.

- **Who:** units of every side, the nearest 8 to the mark, and the Spartan. Beasts, buildings and ships stay. A shielded
  Spartan (just respawned, or under Athena's Aegis) stays too.
- **Where:** one of the vaults' dead ends, deep in the maze, all of them together, dazed for 1.5 s.
- **Orders:** their owner keeps command. An order whose target is in the Labyrinth moves only units down there; a surface
  order moves only units on the surface. Workers and Traders do no work below. A Trader keeps its cargo.
- **Something to find:** a unit that reaches a treasure room empties it for its owner (8 silver), and a wounded one is
  mended at a rested shrine. A fresh fall fills the treasure rooms again when no hero is below. So a group that is steered
  can come up richer than it went down.
- **Way out:** a unit that comes within 3.5 m of a gate or the green exit climbs out at a gate. One left without orders
  for 8 s sets off for the nearest way out by itself, so nothing is stuck for good.
- **Dangers:** the dens' beasts hunt units there and units fight them; a unit fights the Spartan it can see; the
  Minotaur mauls whatever it reaches (120 hp a second). What dies below is gone, cargo and all.

The Spartan leaves as usual, through a gate or the exit.

**Steering:** while any of their units are below, the cities and the Merchants get a Labyrinth map (cities top right,
Merchants top left). Click it to send the selected units down there, or all of them if none is selected; right-click to
attack on the way. The bot Gods cast it on a crowd of four or more when a city or the Merchants lead.

Code: `game/src/below.cpp`; numbers in `GodConfig` (`cast_*`).
