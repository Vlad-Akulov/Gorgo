# Bots for every seat

A seat nobody sits in is played by a bot (`game/src/bots.cpp`, with the Spartan in `bot_sparta.cpp` and Thebes in `bot_thebes.cpp`). Status:

- **Sparta, Thebes, Merchants:** play their seat. The Spartan walks to the moonstone, hunts and sells pelts and goes into the Labyrinth for adamantium and treasure (adamantium.md); Thebes sends three units to a star on its own half, buys Arms (smuggled when refused) and takes up doctrines.
- **Athens:** builds, grows Grain, makes and sells Arms, and raises the price of Arms while Thebes lead it by more than 30 Kleos. It never refuses them.
- **A city struck from range** (a javelin outreaches a tower): Thebes and Athens send up to six fighters standing within 120 m of the building after the Spartan. They follow him up to 70 m from it, and go back once he is off or has struck nothing for 12 s. Workers, Traders, Drummers, hired guards, escorts, units on another errand and armies already on the march stay where they are.
- **Shrines, stones and old buildings** (`game/src/bot_errands.cpp`): every couple of minutes a city or Corinth bot that can spare the goods and has two Traders sends one with an offering. One spare fighter (Corinth: a guard or a second caravan) walks to a village, temple or Labyrinth mouth near home (at a mouth it waits to be paid), or in turn the riddle stones. The bot Spartan calls at a village when hurt and at a temple close by, besides his shrines and stones.
- **The newer features** (occasional and simple, not clever): a city or Corinth sends up to three fighters to hold the ground of a planted Standard or one that fell with the Spartan (Theban waves go for planted ones anyway). Corinth sends two guards to a fallen moonstone and a spare hand to the silver on a city's offering tripod. The bot Spartan takes that silver when close, plants by a mine when Ares asks it, gives blood once a visit at Ares' altar while unhurt, and tries Hermes' race, which it seldom wins. Hides and raw-ore rewards need no bot code.
- **The Gods** are not a seat (the server refuses anyone who asks): the game plays them. From a minute and a half in, an act every 20 s or so, aimed at whoever leads, always the one not seen for longest (dear ones are saved up for up to a minute), so omens, curses, Giants (only against a clear leader, god-reach.md), new ground, passes and whispers all turn up. Their own pact goes to whoever is last, and a Spartan lost in the Labyrinth who is not leading gets a guiding whisper. When time runs out the most Kleos wins.
- **Pacts:** bots take every pact offered and refuse the ones that drop the Spartan into the Labyrinth.
- **Argo (pocket seat):** has no bot: it is a separate session type.

Gaps: no bot goes for the heart of the Labyrinth.
