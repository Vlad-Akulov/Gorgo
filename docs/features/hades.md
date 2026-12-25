# Hades (trial, off by default)

A first version to try and accept or reject. Start it with `tools\play.bat -Hades` (Windows), `tools/play.sh --hades`,
or `gorgo_server --hades`. Without that, nothing about the game changes. It needs the Labyrinth layer (on by default).

## How it plays

- Every Theban or Athenian soldier, worker or trader who is killed waits in Hades as a shade, in his city's colour.
  At most 24 wait; the oldest drifts away.
  Sown soldiers (they cost nothing) do not wait there, and neither do the dead of a city holding Hades' Commission.
- The Spartan goes down at the mouth near his camp (a ring of stones under a violet fire, marked HADES) with **F**.
- Below is a cavern: the way up at one end, the Styx across the middle with two fords, the dead beyond it, Hades'
  throne at the far end, and Cerberus between.
- Walk up to a shade and it follows. Up to six at a time. If the Spartan dies they go back.
- **At the way up (F):** each city buys back its own, if it has the Bronze and room. It pays half of what the soldier cost
  to raise; the Spartan is paid that in Drachma, and the soldier returns at home. A city that cannot pay leaves him there.
- **At the throne (F):** the shades go to Hades for good, 1 Kleos each.

So the choice is silver from your enemy, at the price of giving back the army you killed, or Kleos and his dead stay dead.

## Not in this version

The cities cannot act in Hades or refuse a ransom; the Gods have no say there; bots never go down; the Spartan has no
map of it. Numbers (six led, half price, 1 Kleos, Cerberus's strength) are unplayed guesses.

Code: `game/include/gorgo/game/hades.h` (the cavern, stamped beside the maze in the same tile map), `game/src/hades.cpp`,
`client/scripts/fps/hades_view.gd`, tests in `game/tests/test_hades.cpp`.
