# World events

Neutral happenings on the map that every seat can react to. One event runs at a time; the first comes about 50 s into the match, then a new one every 55-95 s (never the same kind twice in a row). Tunables: `WorldEventConfig` in `game/include/gorgo/game/world_events.h`.

| Event | Lasts | Effect | Who reacts |
|---|---|---|---|
| Wolf Pack | 80 s | 3 extra beasts spawn at a marked spot | Spartan hunts them for loot; Thebes avoids the area |
| Fallen Star | 60 s | Marked spot: first to stand there wins Drachma, Kleos, Bronze | Spartan hero (drachma/kleos) or 3+ Theban units (Bronze, +1 Kleos) |
| Festival | 50 s | Shrine payouts doubled | Shrine holders, Merchants |
| Rich Vein | 45 s | Bronze income doubled | Thebes |
| Sea Storm | 40 s | Docks closed: traders wait, Spartan dock sale refused | Merchants, Spartan |

Wire format: objective row kind 12 (`progress` = time-left %, `reserved[0]` = event kind, `reserved[1]` = seconds left). Bridge event `world_event` (value 1 began, 2 ended, 3 claimed). Client: `WorldEventsHud` banner and announcement, Spartan HUD marker, RTS pillar and tag, `event_horn` sound.

Bots: the Spartan and Odysseus bots walk to a fallen star; Thebes sends three units to a star on its own half (see docs/features/seat-bots.md). Not done yet: no minimap dot.
