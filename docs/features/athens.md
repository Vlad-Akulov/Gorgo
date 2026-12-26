# Athens: the City League (second strategy seat)

Athens is the second city: a strategy seat that wins by trade.

Athens play the same RTS view as Thebes with a different engine. Where Thebes win by sowing a horde from mines and wood,
Athens win by producing and trading. Every number is a guess in `AthensConfig` (`game/include/gorgo/game/athens.h`).

**Prices below are the classic economy's** (`--classic-economy`). The server's default is the
[scarce economy](scarce-economy.md), where Athens pay a few silver, start with three people and are capped at 30.

## Athens' say over Thebes

Z / X: Arms at 4 silver (22 in the classic economy) or at 6 (33), 20 s between changes. While the cities are enemies ([relations.md](relations.md)), a Theban unit at the
Exchange buys Arms for 8 (44) (up to the 2 a doctrine takes), which the Merchants keep, so Thebes are never cut off. Everyone's `MatchState` carries the
policy. The Athens bot charges 33 while Thebes lead it by more than 30 Kleos.

## Where the cities are

The two cities stand at opposite ends of the north (`starts` in `maps/proto0.json`, about 270 m apart), with the port on
the north shore halfway between them and the pass from Sparta opening onto the road. Whatever one city sends the other
crosses that ground: Theban units walk to an Athenian Workshop for Arms, Theban Traders walk to an Athenian Farm for Grain.
The Theban mines moved with the village. On a map without an `athens` start Athens settle beside Thebes, as before.

## The loop

- **Farms** (build V, 100 Bronze, up to 5): up to three Workers standing at a Farm grow Grain (14 s per Grain per worker, so
  three workers make one every ~4.7 s), up to 12 held. A Gods' bad harvest slows them.
- **Traders** (Agora, 25 Bronze) work by themselves when idle: load Grain at a Farm, carry it to a **Workshop** with room, else to
  the port, which pays 25% more to Athens than to anyone else.
- **Workshops** (build N, 160 Bronze, up to 2) turn 2 Grain into 1 Arm in 7 s (hold 10 Arms, 8 Grain).
- **Pikemen** (Workshop, 3 silver + 1 Arm; `Hoplite` in code): 160 hp, 4.5 m/s, 10 damage, long reach, no shield. **Slingers**, Workers and Traders come from the Agora.
- **Income**: 0.8 Bronze/s base, the port, and Thebes.

The bottom panel names the next step of the loop until it has been taken: Workers on the Farm (or build one), a Trader
routed from it, then a Workshop.

## What makes it coupled

- **Escorts.** Right-click a city's Trader with fighters selected (yours or the other city's): they walk with it,
  fight whoever comes at it, and stay until it dies or they get another order. The Athens bot sends two Pikemen with
  each Trader.
- **Rations.** Theban Traders buy Grain at Athenian Farms. Thebes press **J** to have it brought home to a tooth field
  instead of sold at the port: each Grain keeps the army fed for 12 s (up to 2 minutes), and fed Thebans heal 2 health a
  second, even in a fight. The Theban bot eats once it has 12 people.
- **Theban timber.** An Athenian Trader sent to a Theban Sawmill buys 3 wood (1 silver each; Thebes keep at least
  2, or 4 in the classic economy) when a Workshop with work has none. A Workshop with timber makes 2 Arms from 2 Grain, one wood per batch. Thebes keep their wood by being
  enemies with Athens. The load crosses
  the map, and the Spartan who catches it keeps it as goods.
- A Theban unit standing at a Workshop buys Arms (22 Bronze each, Athens keep it). One Arm replaces the wood of a Barracks or
  Pit troop, so Thebes can swap wood for Athenian Bronze. Thebes hold at most 6 Arms.
- A Theban Trader sent to an Athenian Farm and buys Grain (5 Bronze each, Athens keep it) to sell at the port.
- The Deed: every Grain sold (port or Thebes) is one Kleos and every Arm sold to Thebes is three (1 per 2 Grain and 1 per Arm in the classic economy); the first to the goal wins, or the most
  Kleos when the clock runs out (`Faction::Athens` Kleos track, like the Merchants').
- Athens' buildings carry the wire faction `Thebes`, so the Spartan hero, towers, Gods powers and fog treat them as part of the
  Theban side; the owner tells them apart. Both RTS seats share sight, until either holds the other enemy. Then neither sees
  through the other's units and buildings, and the other's units are hidden outside its own sight (`GameServer::interested`);
  the other's buildings stay on the map. Bots read the server's world directly and are not affected.
- Seat order in `GameServer::reset_match`: Sparta, Thebes, Gods, Merchants, Athens (Athens is the fifth).

## Wire and bridge

- Faction 8; UnitKind 9 Hoplite, 12 Priest; objective kind 41 is a slowing field; BuildingKind 7 Farm, 8 Workshop. `BuildingState.queued` = queue (low nibble) | stock (high nibble).
- Player state: Athens `reserved[4]` = Grain on the Farms, `goods` = Arms in the Workshops; a Thebes player's `goods` = Arms held.
- Bridge JSON: building rows have an 11th element `stock`; `me` has `arms` and `grain`; build `kind` 7 and 8; sow `kind` 9.
- Client: `--view=athens` (menu card "Athens"), keys 1-6 sow Worker/Trader/Slinger/Pikeman/Champion/Priest, B/V/N build Agora/Farm/Workshop.
- Bot: `Bot::think_athens`; Theban bots send a Runner to a stocked Workshop (`Bot::thebes_arms`).

Tests: `game/tests/test_athens.cpp`.

## Ties to the other seats

- **Sparta:** razing a Farm or Workshop turns its stored Grain and Arms into the hero's goods.
- **Gods:** Athenian units count as followers for Devotion, as Theban ones do; a bad harvest slows the Farms.
- **Merchants:** they take 15% of any city's sale at the port, and their caravans buy Athenian Grain.
- **Argo** (when the pocket is hosted, `--pocket-demo`): each Argo turn draws 2 Grain from Athenian Farms for +3 action points
  per unit, paying Athens. Raze or drain the Farms and the Argo goes hungry.

A Trader with goods aboard shows sacks and a crate, in the RTS view and to the Spartan.

## The pikemen

The Athenian spearman is a Macedonian-style pikeman with a two-handed sarissa. It moves and fights like the Theban
spearman (lines abreast, a bash stuns it) but has no shield: nothing the Spartan throws or shoots is stopped by it, at
its front or for anyone near it. It hits for 10 (the Theban 12), reaches 1.6 m past its body (0.6) and costs 3 silver and
1 Arm (1 silver and 2 wood). Numbers are guesses.

## The priests: Athens' answer to the Spartan

Raised at the Agora (key 6, 5 silver; 80 in the classic economy). A priest has no blow. Against an enemy within 14 m he
throws a **slowing field** where it stands: 5 m round, 6 s, then 9 s before he can throw again. It is there at once, so
no shield, bash or dodge turns it aside. Inside it, every enemy of his (the Spartan, soldiers, monsters) walks at the pace
of the Gods' Lame foot (55%); it does not add to Lame foot itself. A priest does not throw onto a spot his side already
covers, and gives ground to a Spartan who closes. He has 70 hp. To be rid of the fields, the Spartan has to step out or
kill the priests from range. Athens must be at war with a side for its priests to throw at it. Numbers are unplayed guesses.

## Athens' say over the Grain

- **Y**: forge first (default: the Workshop is fed and only the surplus ships) or market first (every load goes to the port:
  silver and Kleos now, no new Arms).
- To keep Grain from Thebes, make them an enemy in Relations. Thebes then get no Grain from the Farms, to eat or to sell,
  and Athens lose what they paid. The trade posts still sell to Thebes.

**Seizures.** A city that cuts down an enemy's loaded Trader keeps the load, so escort your carts in wartime.

What waits to be fetched is stacked at the front: sheaves of Grain at a Farm, spears at a Workshop, and a log pile once it has Theban timber.
