# Bots for every seat

A seat nobody sits in is played by a bot (`game/src/bots.cpp`). Status:

- **Sparta, Thebes, Merchants:** play their seat. The Spartan walks to a fallen star, hunts and sells pelts and goes into the Labyrinth for adamantium and treasure (adamantium.md); Thebes sends three units to a star on its own half, buys Arms (smuggled when refused) and takes up doctrines.
- **Athens:** builds, grows Grain, makes and sells Arms, and raises the price of Arms while Thebes lead it by more than 30 Kleos. It never refuses them.
- **The Gods** are not a seat (the server refuses anyone who asks): the game plays them against whoever leads, with omens, curses, Giants, new ground, a pass cleft now and then and their own pacts. When time runs out the most Kleos wins.
- **Pacts:** bots take every pact offered and refuse the ones that drop the Spartan into the Labyrinth.
- **Argo (pocket seat):** has no bot: it is a separate session type.

Gaps: no bot goes for the heart of the Labyrinth or for Ariadne's map.
