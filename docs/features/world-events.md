# World events

Neutral happenings on the map that every seat can react to. Each match shuffles all the events below into its own order (none before 50 s, one at a time, about one every two and a half minutes, so about nine in a 25 minute match, with quiet between them). No match sees them all, and no kind comes more than twice. In a short one the longer events are cut to fit.

Tunables: `WorldEventConfig` in `game/include/gorgo/game/world_events.h`.

| Event | Lasts | Effect | Who reacts |
|---|---|---|---|
| Ares' Wolf Pack | 80 s | 3 extra beasts spawn at a marked spot | Spartan hunts them for loot; Thebes avoids the area |
| Selene's Moonstone | 60 s | Marked spot: whoever claims it takes a bar of adamantium, with pay and Kleos | Spartan hero (30 Drachma, 2 Kleos) a city with 3+ units there while the other has fewer, or Corinth with 2+ and no city holding it (silver, 1 Kleos) |
| Festival | 50 s | Shrine payouts doubled | Shrine holders, Merchants |
| Poseidon's Storm | 40 s | Docks closed: traders wait, Spartan dock sale refused | Merchants, Spartan |
| Zeus' Downpour | 40 s | Troops and beasts walk at 80%, the Spartan at full speed | Cities pull back, Spartan raids |
| Hermes' Fair | 45 s | Sales at the port pay double | Traders, Spartan ambushes |
| Hecate's Blood Moon | 50 s | Beasts bite 50% harder and pay double bounty | Spartan, anyone on the roads |
| The Hecatomb | 40 s | God powers cost half (only drawn when the Gods are played) | Gods |
| Poseidon's Wrath | 20 s warning, then for good | Rivers with fords break out across the map (disasters.md) | Everyone |
| Circe's Draught | 10 s warning, 50 s | Everyone is a pig and monsters come to feed (disasters.md) | Everyone |
| Athena's Gorgon | 12 s warning, 64 s | Whoever moves while her eye is open turns to stone (disasters.md) | Everyone |
| Hades' Restless Dead | 12 s warning, 60 s | The fallen rise as shades and hunt the living (disasters.md) | Everyone |
| Dionysus' Revel | 10 s warning, 45 s | Drunk units drift and punch their neighbours (disasters.md) | Everyone |
| Prometheus' Fire | 10 s warning, 60 s | The woods burn and stay burnt (disasters.md) | Everyone |
| Boreas' Winter | 12 s warning, 60 s | Whoever stands still away from a building or a shrine freezes (disasters.md) | Everyone |
| Hypnos' Sleep | 45 s | No tower shoots | Everyone: the time to raid, or to walk something past an enemy tower |
| Hermes' Sandals | 45 s | Troops and beasts walk at 135% | Cities march and escort |
| Hephaestus' Forge | 45 s | Units cost half their silver and wood | Cities buy |
| Midas' Gold | 75 s | Heaps of gold fall near every side's people; walking over one takes it (12 drachma for the Spartan, 8 silver for others) | Everyone sends someone out |
| Artemis' Golden Deer | 100 s | A golden deer runs from whoever comes near, stopping to graze. Bringing it down gives a bar of adamantium and 5 Kleos | Everyone who wants the bar |
| Pandora's Jar | 100 s | Break it for 60 silver and 3 Kleos; five wolves fall on whoever leads among the other sides for 30 s | Anyone who wants to hurt the leader |
| Ares' Bronze Bull | 100 s | Stands until struck, then charges whoever struck it last, hurting people and buildings it passes. Felling it gives a bar and 8 Kleos | Lure it through a rival's town |
| The Golden Fleece | 110 s | Walk onto it to carry it; one side carrying it 30 s in all gets 10 Kleos and 60 silver. It drops when its carrier falls | Everyone chases the carrier |
| Zeus' Thunderbolt | 100 s | Carried 5 s, it strikes the nearest foe within 40 m (the usual warned mark) | Carry it to your target; others get clear |
| Eris' Apple | 100 s | Whoever touches it sets the two strongest other sides to war for 30 s (three sides or more) | A race to the apple |
| Poseidon's Tremors | 36 s | Three earthquakes at mines, shrines or the port, each marked on the ground 6 s ahead | Everyone |

While the deer, the jar, the bull, a treasure or Midas' gold is about, the Spartan's golden arrow (hold R) turns to the nearest of them before anything else.

Wire format: objective row kind 12 (`progress` = time-left %, `reserved[0]` = event kind, `reserved[1]` = seconds left). Bridge event `world_event` (value 1 began, 2 ended, 3 claimed). Client: `WorldEventsHud` banner and announcement, Spartan HUD marker, `event_horn` sound. Every event with a place stands in the world as itself, in every view (`client/scripts/site_props.gd`: wolf den, star in its crater, storm cloud or fair stalls over the port) and as a pulsing star on the minimap. None of it is solid.

Bots: the Spartan bot and both cities go to the moonstone (a city only on its own half) (see docs/features/seat-bots.md).

Each event also has its own light and weather over the 3D view (tint, rain, motes, flecks, glints) and an opening sound: `client/scripts/event_ambience.gd`. It draws no words, sits under the HUD and is off underground.

The four "hold this ring for a reward" events (Adamant Vein, Healing Spring, Golden Field, Arena of Ares) are gone; their
numbers in `WorldEventKind` (4, 7, 9, 11) stay unused. The bigger events that replaced them are in [disasters.md](disasters.md).

Every power, event and pact is named for a god or a hero of myth; give a new one its god too. The event ids and code names
keep their old words (`FallenStar`, `OlympusFavor`).
