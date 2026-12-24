# Disasters

World events that change the whole match, instead of a spot to hold. At least every other world event is one (the deck
takes them all before any of the smaller ones beyond its share). Numbers are in `WorldEventConfig` and are guesses.

## Poseidon's wrath

Rivers break out and stay for the rest of the match: two running east to west and one north to south, two tiles (16 m)
wide, with a ford every 13 tiles. Where they run is rolled per match.

- The whole course is washed blue on the ground (and on the cities' minimap) for 20 s first.
- No water within a tile and a half of a building, mine, shrine, post, beacon, door, shop, port or start.
- No ground is ever cut off: a river that would seal somewhere off is left open there.
- Whoever stands where the water comes is set down on the nearest dry ground, unhurt.
- Once a match. Sim: `game/src/disasters.cpp`; marks are objective kind 28, the water is kind 14 (as the Gods' rivers).
