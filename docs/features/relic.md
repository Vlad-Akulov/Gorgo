# The Palladium (the relic)

The wooden Athena that Troy could not fall without, until Diomedes carried her off. She lies out in the country from
the start. Whoever has her gets their side's boon, for as long as they keep her.

## The boons

| Who | How they get it | Boon |
| --- | --- | --- |
| Sparta | The Spartan walks to it and keeps it on him | He heals 2 a second once unhurt for 5 s |
| Thebes | A soldier sent to it carries it home | Every soldier they raise comes with a second one, while there is room (not Brutes or Ballistas) |
| Athens | A soldier sent to it carries it home | No Athenian building or cart can be harmed |
| Corinth | A guard carries it to the Exchange | Everything Corinth earns by trade is doubled |

The Spartan may also hand it to any city at the Exchange, for 60 Drachma and 5 Kleos.

While Athens has it, units, towers, monsters and bots that choose their own targets pass over its buildings and
carts. A unit its player sends at one goes, and holds its blow; the Palladium's knell sounds as the order is given.

It cannot be taken in the first 5 minutes of a match (a fifth of a shorter one).

## Changing hands

- Carried by the Spartan or a soldier, it falls when its bearer does. A soldier's side has no boon until it is home.
- At home it can be taken: an enemy fighter or the Spartan stands at it for 6 s with none of its keepers within 10 m.
  Taking it makes the keeper your enemy. Friends cannot take it.
- Left on the ground for 30 s, it goes back where the match found it.
- While your soldier carries it, a pale blue ring beats on the ground and on the minimap where it has to go. A
  carrier stopped within 10 m of it by a stall or a wall, having walked there, sets it down.
- Everyone is told whose it is. While somebody carries it, where it is goes only to those who can see them.
- Corinth's stands in the middle of their market, 5 m from the counter; to lift it there a unit must be sent onto it.
- Whoever it is taken from sees the thief, through fog, until it stands somewhere again.
- A ring and a shaft of light mark it (and anyone carrying adamantium) from above; the ring beats red while taken.
- The minimap marks where it stands or lies, ringed in the holder's colour; hovering says who has it. A carried one
  shows only to those who can see the carrier.
- `play.bat -Debug` logs each change of holder in the points files.

## Where to change it

The numbers are in `ObjectiveConfig` (`game/include/gorgo/game/objectives.h`). The rules are in `game/src/relic.cpp`.
Each boon is applied where its system lives: healing and the Theban twin and Athenian buildings in
`sim.cpp`, Corinth's gains through `Sim::corinth_mult`. The words for them are in `client/scripts/relic.gd`. Bots go
for it in `Bot::seek_relic` and the Spartan bot's errands. All numbers are unplayed guesses.

Hitting something it protects says so to whoever struck ("The Palladium protects Athens"), with a clank. While a city or
Corinth has it, the Spartan's golden arrow (hold R) points to it when nothing else is asking for him.

## Towers guard their town

A standing tower guards itself and its city's buildings within its range. The Spartan's throws harm them only when made
from within `TowerConfig::guard_m` (30 m) of a tower that guards them, with a clear line from it. Otherwise they clatter
off and the client says why. This holds with the double javelin and Zeus' Javelins too (Zeus' bursts never harmed
buildings). Buildings with no tower near are as open as before.
