# Pelts and tanneries

The Spartan skins what he slays (a beast: 2 pelts, the Minotaur: 5) and can only sell pelts over the Exchange's
counter: to Athens or to Thebes (press **T** there). The buying city pays 2 silver a pelt (it must have it) and the Spartan is
paid 15 drachma.

A city's **Tannery** (K, or click a Worker; 4 silver 3 wood, Athens 6 silver) works one pelt every 12 s into gear for
its spearmen (Theban Shieldwalls, Athenian Hoplites), up to four:

1. leather: 15% less damage taken
2. marching sandals: 12% faster
3. thicker leather: 30% less damage
4. better sandals: 24% faster

Past that a city still buys up to three spare pelts, and its Tannery stretches each into a shield: one **Arm** (for
Thebes' doctrines, or on an Athenian Workshop's rack to use or sell). So the Spartan keeps a market late in a match, and
still has to think about whom he arms.

So the Spartan chooses which rival grows stronger. Everyone is told who bought. Bots sell to whichever city is behind
on Kleos. Numbers are guesses; `TanneryConfig` in `game/include/gorgo/game/tannery.h` and `game/src/economy.cpp`.

A bot Spartan hunts for these: it walks to a beast, kills it, and carries the pelts to the Exchange. A Spartan who dies loses half
of what was carried (rounded up), so catching one on the way there is how a city stops its rival's spearmen improving.

At the counter the Spartan sees, for each city, how many pelts it would buy and what its spearmen would get from them,
or that it has no silver to pay with yet.
