# World events

Neutral happenings on the map that every seat can react to. Each match draws its own deck of 3 to 10 different events from the 13 below, in its own order, and spreads them over the match (none before 50 s, one at a time). In a full match with many events the longer ones are cut short to fit. Tunables: `WorldEventConfig` in `game/include/gorgo/game/world_events.h`.

| Event | Lasts | Effect | Who reacts |
|---|---|---|---|
| Wolf Pack | 80 s | 3 extra beasts spawn at a marked spot | Spartan hunts them for loot; Thebes avoids the area |
| Fallen Star | 60 s | Marked spot: first to stand there wins Drachma, Kleos, Bronze | Spartan hero (drachma/kleos) or 3+ Theban units (Bronze, +1 Kleos) |
| Festival | 50 s | Shrine payouts doubled | Shrine holders, Merchants |
| Rich Vein | 45 s | Bronze income doubled | Thebes |
| Sea Storm | 40 s | Docks closed: traders wait, Spartan dock sale refused | Merchants, Spartan |
| Downpour | 40 s | Everyone on the surface walks at 75%, the hero too | Everyone |
| Healing Springs | 40 s | Heroes and city troops mend 3 health a second | Everyone |
| Market Day | 45 s | Every sale of goods or Grain pays half again | Traders, Spartan |
| Bumper Harvest | 45 s | Theban wood, Athenian silver and Grain come twice as fast | Thebes, Athens |
| Blood Moon | 50 s | Beasts bite 50% harder and pay double bounty | Spartan, anyone on the roads |
| Games of Ares | 50 s | Kills score double Kleos | Everyone |
| Favor of Olympus | 40 s | God powers cost half (only drawn when the Gods are played) | Gods |
| Tremors | 36 s | Three earthquakes at mines, shrines or the port, each marked on the ground 6 s ahead | Everyone |

Wire format: objective row kind 12 (`progress` = time-left %, `reserved[0]` = event kind, `reserved[1]` = seconds left). Bridge event `world_event` (value 1 began, 2 ended, 3 claimed). Client: `WorldEventsHud` banner and announcement, Spartan HUD marker, RTS pillar and tag, `event_horn` sound.

Bots: the Spartan bot walks to a fallen star; Thebes sends three units to a star on its own half (see docs/features/seat-bots.md). Not done yet: no minimap dot.

Each event also has its own light and weather over the 3D view (tint, rain, motes, flecks, glints) and an opening sound: `client/scripts/event_ambience.gd`. It draws no words, sits under the HUD and is off underground.
