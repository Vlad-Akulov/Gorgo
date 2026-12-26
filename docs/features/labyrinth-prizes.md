# Carrying the Labyrinth's prizes home

The Kleos won below (vaults, chamber, shrine rooms, treasure, the Minotaur, the way out) is not paid on the spot. The
Spartan carries it, and it is paid when he gets within 14 m of his camp. If he dies first it is gone, whether that is
below or on the road, and Athena's Homecoming does not save it. Silver, goods, pelts and adamantium are paid as before.

- **One way up.** Every gate inside, and the way out, climb to the same spot, chosen once a match: 70% of the way from
  his camp to the cities, at least 60 m from any gate (`Sim::choose_way_home`, game/src/prizes_home.cpp). So it is never
  the gate he went in by, and the cities are nearer to it than he is to home.
- **What rivals see.** The spot is a paved ring with a wreath, in the world and on every minimap. The wreath burns and
  beats while he carries anything, from the moment he wins it below. His position stays under the usual fog.
- **What the killer gets.** Nothing on top of the usual Kleos for killing him.
- **Match end.** What is still being carried when the match ends is not paid.
- **Bots.** The Spartan bot drops its errands and walks home. City and Corinth bots send up to 8 fighters to wait at the
  way up, then to head him off (`Bot::waylay`).
