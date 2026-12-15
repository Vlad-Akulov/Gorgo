# Two open design calls for neutral monsters

Both are the person's call. Defaults today: **monster damage 100%** of the behaviour data, **monster kills of a hero give Thebes full hero-kill Kleos**. Both are switchable without code changes:

```
gorgo_server --monsters ... --monster-damage-pct 50 --monster-kleos-pct 50
playtest_match --monsters game/tests/data/arena_monsters.json --map game/tests/data/test_arena.json --monster-damage-pct 50 --monster-kleos-pct 50
```

## How to read the numbers

`playtest_match`, 3 seeds, 384 matches per row (216 with both sides trying), the 256 m test arena with `arena_monsters.json` (wolves, a chimaera lairing 55 m from the Spartan start, harpies out of reach, a far chimaera), Release build, main plus PR 57/this PR. The bots are crude scripted strategies, so read the numbers as relative. Baseline without monsters: Sparta wins 60%, Thebes 34%, and an idle Theban wins 0%.

| Row | Sparta / Thebes wins | idle Theban wins | heroes killed by monsters / all hero deaths | units killed by monsters |
|---|---|---|---|---|
| no monsters | 60 / 34 | 0% | 0 / 1596 | 0 |
| damage 30%, Kleos 100% | 54 / 44 | 15% | 370 / 2013 | 913 |
| damage 50%, Kleos 100% | 51 / 47 | 21% | 657 / 2254 | 1524 |
| damage 100%, Kleos 100% (today) | 40 / 58 | 29% | 1149 / 2726 | 2088 |
| damage 50%, Kleos 50% | 58 / 40 | 8% | 671 / 2375 | 1584 |
| damage 50%, Kleos 0% | 60 / 34 | 0% | 682 / 2484 | 1627 |
| damage 100%, Kleos 50% | 54 / 44 | 10% | 1346 / 3111 | 2413 |
| damage 100%, Kleos 0% | 59 / 35 | 0% | 1384 / 3269 | 2495 |

Chases are capped at 20 s of hunting (then a 10 s ignore window), so the longest chase-plus-return of any monster is about 100 to 125 s instead of 400 s.

## Call 1: Kleos for monster kills

Today a hero killed by a monster counts as a hero kill for Thebes (25 Kleos, less for repeat deaths).

- **A. Full Kleos (today).** Monsters become a third force on Thebes' side: an idle Theban wins 15 to 29% of matches by waiting, and balance swings to Thebes as monsters get stronger. Fits "the land itself is dangerous and the Thebans exploit it". Needs the monsters placed with care.
- **B. Half Kleos.** Monsters still punish a careless hero, but an idle Theban wins 8 to 10%. At damage 50% the matchup returns to near baseline (58 / 40 against 60 / 34).
- **C. No Kleos.** Monsters are pure hazards for the hero. At any damage level the win rates stay at baseline (59 to 60 / 34 to 35) and an idle Theban wins 0%, so the monsters cannot decide a match alone. Hero deaths still cost the respawn time, which is the real price.

Recommendation: **C or B**. C keeps the existing balance work valid and makes monsters a texture of the map; B keeps a small incentive for Thebes to lure.

## Call 2: default monster damage

The behaviour data's damage is in HP and a hero has 100 HP. Legend and heroic monsters hit for 90 to 150, so at 100% a single hit can kill a hero; commons hit for 12 to 40.

- **100% (today).** Monsters kill a hero about as often as the other side does (1149 of 2726 deaths), and they kill about as many units as the Spartans do. Matches become monster-dominated; the Thebes win rate climbs to 58% with Kleos on.
- **50%.** About a quarter of hero deaths come from monsters (657 of 2254). With Kleos at 0 to 50% the matchup stays near baseline. Heroes survive one hit from most monsters and can flee, which is the intended feel.
- **30%.** Monsters are an annoyance: 370 of 2013 hero deaths, little effect on win rates even with full Kleos (54 / 44).

Recommendation: **50%** with Kleos option B or C. Individual monsters can still be tuned in `assets/behavior/` (legends are one-shot threats by design), and the knob is a single flag.

## Caveats

- One arena and three seeds, crude bots; the monster layout matters more than the global knobs (the old fixture placed the chimaera on the hero start and gave Thebes a free win).
- Monsters ignore units' stances, never fight each other, and hit only heroes and Theban units.
- Neither knob changes the data; both are per-server flags and default to today's behaviour until the person decides.
