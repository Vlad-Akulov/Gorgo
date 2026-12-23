# God omens

Every power the Gods cast (except the Daimon, which is friendly and simply descends, and the whispers, which are a sound)
is an omen first. Clouds gather over the place, the ground is marked, an inner ring grows out to the rim, and only then
does it happen. Devotion and cooldown are paid at the cast.

| Power | Warning | Marked area |
|---|---|---|
| Smite | 2.5 s | 8 m; kills every hero and unit, 200 to buildings. 120 Devotion, 35 s cooldown |
| Earthquake | 2.5 s | 14 m |
| Summon beast | 2.5 s | 4 m |
| Giant | 4 s | where it lands |
| Curses (Lame foot, Bad harvest, Market fever, Stillness, Plague) | 2.5 s | around what they hit |
| Rouse, Wake the Minotaur, Seal the shrines | 2.5 s | none: the sky and a line of text |

When a curse lands it has its own shape, on what it takes hold of: iron rings and roots on the hero, brown leaves over
Theban roofs, raining coin at the shop, crystal over tooth fields, a red column on every roused beast, smoke from every
Labyrinth gate, green reek and flies on soldiers, stone rings falling over shrines, claw rakes and leaping water.

While a curse runs, rings on the ground show what it holds (the hero, the shop, the tooth fields, Theban buildings).

- Sim: `Sim::Omen`, `make_omen`, `strike` (game/src/gods.cpp). Replicated as objective kind 13 (schema.h).
- Client: `client/scripts/god_fx.gd`, used by the shooter and every strategy view.
- The bot Spartan runs out of Smite, Earthquake, crag and river circles.
