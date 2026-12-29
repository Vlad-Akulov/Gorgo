# Relations: friend, neutral or enemy

Every seat sets what it holds toward each other faction in one panel, opened with `` ` `` (the key left of 1) or the
`` ` Relations `` button. Each side sets its own view, so it can be one-sided. Everyone starts neutral, and every
seat's settings are public (the panel shows what each faction holds toward you).

| Setting | What it does |
|---|---|
| Enemy | Your units, towers and guards attack that faction on sight (units, heroes, Standards; buildings when nobody is left to fight). Trade between you is shut; between Thebes and Athens, shared sight ends too (either side is enough). A city's fighters give up a chase once nothing of theirs can see the prey, and walk to where they lost it. A right click or attack-move onto an enemy unit or the Spartan is an order to kill it: the fighters follow it as far as your city can see it. |
| Neutral | They hold fire. When that faction hits something of yours, you turn enemy by yourself. A Standard counts against the cities, not the Merchants. |
| Friendly | They never attack, and your weapons and powers pass that faction by. If it hits you, you are warned and nothing changes. |

**Peace.** An enemy you gained only by being hit goes back to neutral when the other side drops the war (a bot making
peace puts your side at peace too, so trade reopens by itself). One you chose yourself stays until you change it.

A bot that declares war on you says why where it shows: to put out your watch-fires, or because you are far ahead.

## What it replaced
| Old control | Now |
|---|---|
| Thebes `Y`, keep your timber | enemy with Athens |
| Athens `J`, close the Farms; `C`, refuse Arms | enemy with Thebes (Arms can still be smuggled through the Exchange) |
| Cities `U`, safe passage | friendly with Sparta (the safe-passage price) |
| Cart seizures | a city that cuts down an enemy's loaded Trader keeps the load |

A pact needs both cities not to be enemies; turning enemy while it runs breaks it and costs the side that did.

## Timber sales
Thebes can also refuse timber to one buyer without making them an enemy: click a Sawmill and switch "Sell timber to
Athens" or "to Corinth". It covers all their Sawmills. A Trader or chariot routed there finds no market and waits.
Thebes' own Traders still carry wood to an Athenian Workshop if ordered. A timber pact that fails while Athens are
refused is Thebes' fault. Commands `Trade` 38-41 (`kTimberAct`), `loan_state` bits 4-5 (`timber_barred` on the bridge).

## Per seat
- **Spartan**: aims by hand, so only *friendly* changes anything for his own weapons. His pelt and adamantium sales
  stay open whatever the settings.
- **The Gods** have no seat and no row in the panel: the game plays them.
- **Merchants**: guards follow the setting; an enemy city can hire no guards and gets no imports. The Exchange itself
  stays open.

## Bots
City and Merchant bots are the Spartan's enemy; a city bot turns friend for as long as it wants what the Spartan
carries, and stops for 30 s if he strikes it. Between themselves, a city or Corinth bot turns on whichever of the other
two (bot or person) is out in front by 50 Kleos with at least a quarter of the goal, and makes peace once the gap is
under 20 or someone else has run further. Only the front runner is picked. It does not declare under the Olympic truce,
or on a city it has a pact running with. At war, up to half its fighters (Corinth: of its hired blades), eight at most,
go for the enemy's Traders, then a Thebes enemy's mines, then its buildings. A Theban bot shut out by Athens without an
open war still sends two Runners after a loaded cart. A bot Spartan goes after Corinth's caravans while Corinth leads
everyone and is 30 ahead of him. Nothing can attack supply ships.

## Code and wire
`game/src/relations.cpp`; command type `Stance` (13); `MatchState::relations` (one 16-bit row per faction);
`Event::Type::Stance`; protocol GORE, bridge 20. Sims built without `neutral_start` (the tests) begin with cities and Merchants as the
Spartan's enemies.
