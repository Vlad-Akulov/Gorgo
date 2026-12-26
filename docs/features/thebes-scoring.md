# Thebes score for building and holding

Besides Standards and hero kills, Thebes earn Kleos steadily (`ThebanGoalsConfig` in `trade.h`; every number is a guess).

| Source | Kleos |
|---|---|
| Building finished: Sawmill / Tannery / Forge / Library / Barracks / Tooth field / Tower / Pit | 1 / 2 / 2 / 2 / 3 / 3 / 3 / 5 |
| Unit raised: Runner, Shieldwall, Worker, Trader | 0.5 |
| Slinger / Drummer / Brute / Ballista (the last two cost adamantium) | 1 / 1.5 / 3 / 3 |
| Each mine with a Theban unit at it, from the start (`mine_from_season`) | 1 per 60 s |
| Each lit watch-fire | 1 per 20 s (was 25) |

**Against farming:** Thebes are paid only for having more of a kind than they ever had at once, so rebuilding or
retraining what was lost pays nothing. Buildings pay for the first three of each kind only. What a match starts with
pays nothing. Halves are banked and shown in the score (43.5).

Rivals can disrupt it: raze a building before it is finished, strip a mine or kill its holder, douse a watch-fire.
Athens score nothing extra; their trade already pays steadily. The Theban bot keeps a Runner at unworked mines and
raises a Tannery once its town stands.

**Removing units.** Select your own units and press **Delete** twice (Thebes and Athens). No refund, and Thebes lose the
Kleos that unit earned for being raised, so swapping kinds scores nothing.

## All three fires

While every watch-fire is lit, only Thebes earn Kleos: everyone else's earnings in that time are lost, not held over.
It ends the moment one is put out. Every seat is told when it starts and ends, sees a line at the top saying what to do,
and (in the strategy views) sees the three fires beating on the minimap.

Only Theban fighters light or guard a fire. It is put out by the Spartan alone, or by Athenian or Corinthian fighters,
standing at it for 5 s with no Theban fighter in the ring; whoever does it gets the 2 Kleos.

**Bots** treat three lit fires as the most urgent thing on the map. Athens and Corinth declare war on Thebes, keep a small
home guard and send everyone else to the least guarded fire. An unguarded one is worth a single fighter. Against guards
they first want about half as many again as the Thebans standing by it (Corinth and Athens hire blades to make the
number), but after 40 s they go with what they have, three at least. Beaten off, they gather and go again, and they make
peace once a fire is out. The bot Spartan drops his other errands unless he is badly hurt, and leaves Athenian and
Corinthian soldiers alone unless one is within 8 m. Defending the fires well still holds them.
