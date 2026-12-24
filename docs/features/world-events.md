# World events

Neutral happenings on the map that every seat can react to. Each match draws its own deck of 3 to 10 different events from the 14 below, in its own order (none before 50 s, one at a time, about one every 110 s). A long match goes round its deck again; in a short one the longer events are cut to fit.

A ring is held by a side when only that side (the Spartan, Thebes, Athens or the Merchants' caravans) has someone inside it. While two sides are inside, the Gods gain 1 Devotion a second. Tunables: `WorldEventConfig` in `game/include/gorgo/game/world_events.h`.

| Event | Lasts | Effect | Who reacts |
|---|---|---|---|
| Wolf Pack | 80 s | 3 extra beasts spawn at a marked spot | Spartan hunts them for loot; Thebes avoids the area |
| Fallen Star | 60 s | Marked spot: first to stand there wins Drachma, Kleos, Bronze | Spartan hero (drachma/kleos) or 3+ Theban units (Bronze, +1 Kleos) |
| Festival | 50 s | Shrine payouts doubled | Shrine holders, Merchants |
| Sea Storm | 40 s | Docks closed: traders wait, Spartan dock sale refused | Merchants, Spartan |
| Downpour | 40 s | Troops and beasts walk at 60%, the Spartan at full speed | Cities pull back, Spartan raids |
| Fair at the Port | 45 s | Sales at the port pay double | Traders, Spartan ambushes |
| Blood Moon | 50 s | Beasts bite 50% harder and pay double bounty | Spartan, anyone on the roads |
| Favor of Olympus | 40 s | God powers cost half (only drawn when the Gods are played) | Gods |
| Poseidon's Wrath | 20 s warning, then for good | Rivers with fords break out across the map (disasters.md) | Everyone |
| Circe's Draught | 10 s warning, 50 s | Everyone is a pig and monsters come to feed (disasters.md) | Everyone |
| The Gorgon's Gaze | 12 s warning, 64 s | Whoever moves while her eye is open turns to stone (disasters.md) | Everyone |
| The Restless Dead | 12 s warning, 60 s | The fallen stand up and hunt the living (disasters.md) | Everyone |
| Dionysus' Revel | 10 s warning, 45 s | Drunk units drift and punch their neighbours (disasters.md) | Everyone |
| Prometheus' Fire | 10 s warning, 60 s | The woods burn and stay burnt (disasters.md) | Everyone |
| Boreas' Winter | 12 s warning, 60 s | Whoever is away from a building or a shrine freezes (disasters.md) | Everyone |
| Tremors | 36 s | Three earthquakes at mines, shrines or the port, each marked on the ground 6 s ahead | Everyone |

Wire format: objective row kind 12 (`progress` = time-left %, `reserved[0]` = event kind, `reserved[1]` = seconds left). Bridge event `world_event` (value 1 began, 2 ended, 3 claimed). Client: `WorldEventsHud` banner and announcement, Spartan HUD marker, `event_horn` sound. Every event with a place stands in the world as itself, in every view (`client/scripts/site_props.gd`: wolf den, star in its crater, vein crystals, spring, wheat, arena, storm cloud or fair stalls over the port) and as a pulsing star on the minimap. None of it is solid.

Bots: the Spartan bot and both cities go to a fallen star or a ring (a city goes for a star only on its own half) (see docs/features/seat-bots.md).

Each event also has its own light and weather over the 3D view (tint, rain, motes, flecks, glints) and an opening sound: `client/scripts/event_ambience.gd`. It draws no words, sits under the HUD and is off underground.

The four "hold this ring for a reward" events (Adamant Vein, Healing Spring, Golden Field, Arena of Ares) are no longer
dealt into a match. The bigger events that replaced them are in [disasters.md](disasters.md).
