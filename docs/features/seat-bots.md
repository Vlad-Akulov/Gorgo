# Bots for every seat

A seat nobody sits in is played by a bot (`game/src/bots.cpp`). Status:

- **Sparta, Thebes, Merchants:** as before, plus the Spartan walks to a fallen star and Thebes sends three units to a star on its own half.
- **Gods:** as before, plus Giants (Hunt on the leader, Crush when Thebes leads) and the Mislead whisper while the Spartan is in the Labyrinth. It targets the Spartan, never Odysseus.
- **Odysseus (new):** `think_odysseus`. Every half second he picks the nearest worthwhile deed: sabotage a Theban building (scouts their village when idle), steal from a loaded Trader, pray at a ready shrine, knife a beast, rob the till when no guards stand, stand on a fallen star. Veils when Thebes is close, hops (Shade Step) when two units pin him or on a long clear run, Sways when veiled in a squad. His hero now exists for a bot as well as a human (`Sim::set_bot`). Deeds pay his own Kleos track, so a bot Odysseus can win the Kleos race like any seat.
- **Deals:** bots accept every boon the Gods offer and refuse the Descent deals (no bot can find its way in the Labyrinth).
- **Argo (pocket seat):** has no bot: it is a separate session type.

Gaps: no bot enters the Labyrinth (no maze navigation), so the vaults, the heart and Ariadne's map are human-only.
