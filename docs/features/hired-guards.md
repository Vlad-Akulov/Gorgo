# Hired blades

The Merchants hire two kinds of fighter, four at most between them. They replace the old automaton guards.

| | Mercenary | Cutthroat |
| --- | --- | --- |
| Health | 240 | 110 |
| Damage | 24 every 0.9 s | 18 every 0.55 s |
| Speed | 7.5 m/s | 10 m/s |
| Merchants pay (G / H) | 70 silver | 40 silver |
| A city pays (I / Shift+I) | 120 silver | 70 silver |

- Each one still standing at the counter cuts what the Spartan can loot.
- Either city can hire one of its own, two at most. It is the city's to command and takes no room under the population
  cap. Right click a Trader with it selected and it walks with the cart. The Merchants are paid, and half counts as
  their profit (Kleos).

## Paying them over, or fighting them

A city can take one of the Merchants' own blades: with a unit of the city within 15 m, click the blade and pay its
hire price plus 40 silver (mercenary 160, cutthroat 110). It counts toward the city's two, and the Merchants get none
of the money. A city at war with Corinth cannot bargain; its troops fight the blades on sight.

Bot Merchants hire both kinds while the till is worth guarding. Bot cities hire when nearly full with silver to spare.
The numbers are guesses (`MerchantConfig` in `game/include/gorgo/game/merchants.h`, stats in `game/src/sim.cpp`).
