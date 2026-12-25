# The old buildings

The buildings strewn about the map each do one small thing, with something in it for every side. All numbers are
unplayed guesses in `SceneryConfig`; the rules are in `game/src/scenery.cpp` and the words in `client/scripts/scenery.gd`.

| Building | How | Sparta | Thebes | Athens | Corinth | Again after |
|---|---|---|---|---|---|---|
| Village (5 houses) | step to a door | full health | a villager joins as a Worker | a villager joins as a Worker | buy 10 Silver of wares | 180 s |
| Watch-tower | stand at its foot 3 s | sees 220 m round it for 45 s | sees 110 m for 45 s | sees 110 m for 45 s | 8 Silver | 90 s |
| Fallen temple | step among the columns | 40 Drachma | 10 wood | 12 Silver | 12 Silver | 240 s |
| Broken gate at the pass | stand between the columns | a quarter less harm | the same | the same | the same | always |

- Villages and ruins answer whoever **steps in**: standing there does not collect again. A side that has no use for a
  village (no room for a Worker, or a Spartan unhurt) leaves it for the next caller.
- A cook-fire smokes in a village with something to give, and a gold bowl sits on a temple altar. A pennant flies from
  a tower while someone watches from it. Cities not at war share a tower's view.
- The Spartan has no map, so from a tower he is also told where the most people in sight are.
- Where the villages and towers stand comes from `maps/proto0.solids.json` (`"sites"`), written from what the client
  draws by `godot_map/export_solids.gd`.
- Generated maps (`--fresh-maps`) place two villages of their own (`Candidate::settle` in `mapgen.cpp`): one north of
  the pass about as far to walk from each city, and one south about that far from the Spartan. Never mirrored.

## Bots
See seat-bots.md: bots call at villages and temples, and Corinth's at the towers.
