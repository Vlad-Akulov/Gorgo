# Thebes score for building and holding

Besides Standards and hero kills, Thebes earn Kleos steadily (`ThebanGoalsConfig` in `trade.h`; every number is a guess).

| Source | Kleos |
|---|---|
| Building finished: Sawmill / Tannery / Barracks / Tooth field / Pit | 1 / 2 / 3 / 3 / 5 |
| Unit raised: Runner, Shieldwall, Worker, Trader | 0.5 |
| Slinger / Drummer / Brute (adamantium) | 1 / 1.5 / 3 |
| Each mine with a Theban unit at it, after the build-up | 1 per 100 s |
| Each lit watch-fire | 1 per 20 s (was 25) |

**Against farming:** Thebes are paid only for having more of a kind than they ever had at once, so rebuilding or
retraining what was lost pays nothing. Buildings pay for the first three of each kind only. What a match starts with
pays nothing. Halves are banked and shown in the score (43.5).

Rivals can disrupt it: raze a building before it is finished, strip a mine or kill its holder, douse a watch-fire.
Athens score nothing extra; their trade already pays steadily. The Theban bot keeps a Runner at unworked mines and
raises a Tannery once its town stands.

**Removing units.** Select your own units and press **Delete** twice (Thebes and Athens). No refund, and Thebes lose the
Kleos that unit earned for being raised, so swapping kinds scores nothing.
