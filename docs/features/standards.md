# The Spartan's Standard

1. **Order** it at the shop (40 Drachma). It lands at the dock 25 s later.
2. **Fetch** it: walk up to it at the dock. He carries one at a time. Apollo's golden arrow points there.
3. **Plant** it with E. It earns 1 Kleos every 8 s while it stands. At most three, 40 m apart.
4. **All three standing:** only Sparta earns Kleos until one is taken (as with the three watch-fires; both at once cancel).

**Where it is planted** adds to that:

| Planted by | It also |
| --- | --- |
| a mine (14 m) | stops half the mine's silver and pays him 2 Drachma with each Kleos while it is worked |
| a trade post (15 m) | takes a toll of every Trader passing (1 silver from its owner, 5 Drachma to him), Corinth's too |
| a town (30 m) | takes tribute: 3 Drachma with each Kleos, and 1 silver from the city every 40 s |

On the Spartan's screen a banner icon beside the shield bash shows the stage (at the shop, on its way, at the dock, in
hand, fallen), and its three pips the Standards standing (`client/scripts/fps/standard_icon.gd`).

Every seat sees a planted Standard on its map and minimap, however far from its own people.

It cannot be struck down. Any foe's fighter **holding its ground** (8 m) for 6 s takes it, for 10 Kleos, as long as the
Spartan is not there too. Its health bar shows how far that has got. Sappers take it faster. Everyone is told where
planted Standards stand; one on his back is sent only to those who can see him.

If he dies carrying it, it **lies where he fell**: he can pick it up again, a foe standing over it for 6 s destroys it,
and it is lost after 90 s. (Fallen below ground, it goes back to the dock.)

Bots: the Spartan bot orders, fetches and plants; Theban waves go for Standards; Athens sends idle fighters.
Code: `game/src/standard.cpp`, numbers in `game/src/sim_tuning.h` (unplayed guesses).
