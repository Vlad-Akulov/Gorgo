# The scarce economy

The server's default (`--classic-economy` turns it off together with the tiers). Thebes and Athens start with almost
nothing, gather slowly and pay in small change, so every delivery matters.

Read with [pelts.md](pelts.md) (tannery gear), [adamantium.md](adamantium.md) (heavy troops),
[safe-passage.md](safe-passage.md) (protecting the delivery), [athens.md](athens.md) and [doctrines.md](doctrines.md).
To try it, see [the playtest guide](../playtest-guide.md).

- **Start:** 4 silver, and three people: Thebes two Workers and a Runner, Athens two Workers and a Trader. Thebes also
  start with a Sawmill standing behind the village (any tiered economy).
- **No dead ends:** with no Sawmill standing or being built, Thebes raise one free. A city with no tooth field (Agora)
  and no Worker raises one free, and it goes up with no builder. A city can always build round its home, even with
  nothing left standing.
- **Gathering:** about 1 silver every 22 s per Worker at a mine, wood a little slower at a Sawmill. A third of the
  Theban Workers go to the wood on their own.
- **Where to click:** send a Worker anywhere around a mine (8 m) or a Sawmill or Farm (7 m) and it works from that side;
  there is no particular spot.
- **After building:** a Worker that finishes a Sawmill or Farm works it. After anything else it goes on to an unfinished
  building within 15 m, or waits. Jobs queued with Shift come first.
- **A small city:** 40 people at most. Troops that cost adamantium get 6 places of their own above that, so a full city
  still has a use for a bar.
- **The Spartan heals** 2 health a second once clear of a fight, so getting away is worth it.
- **No blueprints:** a Barracks or a Pit only needs its silver and wood.

| Unit | silver | wood |
|---|---|---|
| Worker, Runner | 2 | 0 |
| Slinger (archer) | 3 | 1 (Athens: 0) |
| Shieldwall (spearman) | 1 | 2 |
| Trader | 2 (Athens 3) | 1 (Athens 0) |
| Brute | 4 | 3, and 1 adamantium |
| Drummer | 4 | 2 |
| Pikeman | 3 and 1 Arm | 0 |

Buildings: tooth field 6s 3w, Sawmill 4s, Barracks 5s 4w, Pit 9s 6w, Agora 6s, Farm 5s, Athenian Workshop 10s.
Trade: an Arm 4s, Grain at a Farm 1s. All numbers live in `game/src/economy.cpp` and are guesses for a playtest.

## Kleos for trade

Thebes score for what stands and the Spartan for what falls. Athens and the Merchants have only their sales, and trade here
is small, so each counts for more: Athens get 5 Kleos per 4 Grain sold and 4 per Arm sold to Thebes, and the Merchants 1 per
6 Silver of profit (`apply_scarce` in `game/src/economy.cpp`). Bringing down the Spartan is worth 30 to Thebes (less each
later death). The numbers come from a few bot-only matches, not from people playing.
