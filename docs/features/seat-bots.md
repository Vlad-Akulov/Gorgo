# Bots for every seat

A seat nobody sits in is played by a bot (`game/src/bots.cpp`). Status:

- **Sparta, Thebes, Merchants:** play their seat. The Spartan walks to a fallen star, hunts and sells pelts and delves for adamantium; Thebes sends three units to a star on its own half, buys Arms (smuggled when refused) and takes up doctrines.
- **Athens:** builds, grows Grain, makes and sells Arms, and raises the price of Arms while Thebes lead it by more than 30 Kleos. It never refuses them.
- **Gods:** Giants (Hunt on the leader, Crush when Thebes leads) and the Mislead whisper while the Spartan is in the Labyrinth.
- **Deals:** bots accept every boon the Gods offer and refuse the Descent deals (no bot can find its way in the Labyrinth).
- **Argo (pocket seat):** has no bot: it is a separate session type.

Gaps: no bot enters the Labyrinth (no maze navigation), so the vaults, the heart and Ariadne's map are human-only.
