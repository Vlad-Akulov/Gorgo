# The infiltrator's own HUD

Odysseus no longer reuses the Spartan's hints. `client/scripts/fps/infiltrator_hints.gd` replaces `spartan_hints.gd` on his seat:

- A short reminder box (fades after 30 s) listing his deeds: sabotage, steal from Traders, pray, knife a beast, Veil.
- Top-bar purse shows Drachma and Goods only (no season text, no shop).
- Bottom left: Veil state (ready / ACTIVE n s / resting n s) and the knife line. The javelin cooldown bar is hidden.
- Centre prompt for what is in reach: sabotage a building, steal from a Trader, pray at a shrine.
- Markers for the nearest Theban building and nearest ready shrine.
- Health reads `hp / max` against his own maximum (the client keeps the highest health it has seen, since the server does not send the maximum), not `hp / 100`.

Server side: for the infiltrator's hero the reserved byte carries the Veil (`rest << 4 | time left`, 15 = full) in `game_server.cpp`.
Not run under Godot.
