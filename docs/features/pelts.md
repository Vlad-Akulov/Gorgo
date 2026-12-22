# Pelts and tanneries

The Spartan skins what he slays (a beast: 2 pelts, the Minotaur: 5) and can only sell pelts over the Exchange's
counter: **F4** to Athens, **F5** to Thebes. The buying city pays 2 silver a pelt (it must have it) and the Spartan is
paid 15 drachma.

A city's **Tannery** (K, or click a Worker; 4 silver 3 wood, Athens 6 silver) works one pelt every 12 s into gear for
its spearmen (Theban Shieldwalls, Athenian Hoplites), up to four (a city that has all it can wear buys no more):

1. leather: 15% less damage taken
2. marching sandals: 12% faster
3. thicker leather: 30% less damage
4. better sandals: 24% faster

So the Spartan chooses which rival grows stronger. Everyone is told who bought. Bots sell to whichever city is behind
on Kleos. Numbers are guesses; `TanneryConfig` in `game/include/gorgo/game/tannery.h` and `game/src/economy.cpp`.

A bot Spartan hunts for these: it walks to a beast, kills it, and carries the pelts to the Exchange. A Spartan who dies loses half
of what was carried (rounded up), so catching one on the way there is how a city stops its rival's spearmen improving.

At the counter the Spartan sees, for each city, how many pelts it would buy and what its spearmen would get from them.
