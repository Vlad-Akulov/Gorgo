# Shrines, watch-fires and riddle stones

Every side has something to do at each. All numbers are unplayed guesses, in `TradeConfig` and `ObjectiveConfig`; the
rules are in `game/src/holy.cpp` and the words in `client/scripts/holy.gd`.

## Shrines
Each shrine belongs to a god, in the order they are laid out. Whoever gets the shrine is blessed for 60 s, then it rests
100 s for everyone.

| God | Blessing |
|---|---|
| Ares | blows on soldiers and the Spartan land 25% harder |
| Athena | 20% less harm taken |
| Apollo | your people and hero mend 2 a second |
| Hermes | what you sell or win pays 25% more |
| Artemis | monsters leave you alone |

- **Sparta** claims it on foot, as before (30 Drachma and 3 Kleos come with it).
- **Thebes, Athens, Corinth** right click it with a Trader. Thebes carry 3 wood from their Sawmill, Athens 4 Grain from
  their Farm, Corinth 6 Silver (paid on arrival, then the caravan walks back to the Exchange and returns). It earns 1 Kleos. The route repeats until re-ordered.

## Watch-fires
Thebes light them as before. Putting one out now leaves something: the Spartan takes a burning brand (javelins set alight
for 30 s), Athens get 2 more Kleos, Corinth sell the ash for 8 Silver. Monsters leave Theban people beside a lit fire
alone, and a lit fire is warm in Boreas' winter.

## Riddle stones
One lock for everyone. Light stones 1, 2, 3 within 45 s; anyone may light the next, and whoever lights the third takes
the answer. The Spartan lights by standing (his wrong stone starts over); a city's or Corinth's unit lights by stepping
onto it. The answer moves on after each solve:

1. **The Sphinx's hoard:** Sparta 80 Drachma, Thebes four Runners, Athens 15 Silver, Corinth 20 Silver.
2. **The Gorgon's stare:** every rival fighter and hero turns to stone for 6 s.
3. **All the gods:** all five blessings for 30 s.

Every solve is also 5 Kleos.

## Not done
Nothing for the Argo seat.
