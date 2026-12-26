# Sound

`client/scripts/sfx.gd` (autoload `Sfx`) plays all sound. Blows, steps, the Spartan's landing and weapons, tools, coins, clicks and the heavy impacts are recordings in `assets/sounds` (Kenney's CC0 packs, mixed in layers by `tools/assets/sounds/build.py`; sources and licence in `assets/sounds/CREDITS.md`). Horns, voices, weather and omens are still synthesised in code, as is anything whose recording is missing.

Variety: each recorded sound has 2 to 6 takes, the same take is not heard twice running, and every playing varies a little in pitch and volume.

What plays, and when:
- From bridge events: javelin throw, hit, kill (plus rubble for a building), Standard planted/lost, hero down/respawn, unit sown (horn), match over fanfare, mine claimed, shrine bell, objective done, war cry, god powers (smite thunder, earthquake rumble, flies for Plague, rushing water for a loosed river, a roar for Rouse Beasts, a bellow for waking the Minotaur, Daimon chime, a shimmer for the rest), shop/port/goods coins, shop looted alarm, projectile launch/land, melee swish.
- From watching the world: a beast hurt / dying / first appearing, a beacon being lit, the Spartan's own footsteps (from `local`), and a quiet wind bed that loops.
- The Labyrinth's Minotaur is heard: his tread through any wall, louder the nearer he is (within 55 m) and quicker when he hunts, with a jolt of the view close by. His bellow, and every other sound in the world, needs a clear line: nothing behind a wall is heard underground.
- A tower's bolt has its own heavy string, apart from a Ballista's; the Hydra's fire leaves with a crackling rush and bursts where it lands; the Minotaur breaking a wall is stone cracking and blocks tumbling.
- World events open with their own sound after the horn: pigs squealing (Circe, with grunts from the pigs near you while it lasts), snakes (the Gorgon, and a grinding when her eye opens and turns people to stone), hollow voices and bones (the dead, who also rattle instead of growling), a reed pipe (the revel), fire catching (wildfire, then a crackling bed), a wind with a whistle (winter, then a blizzard bed). The rivers breaking out rush.
- A great work taken up and finished (slow drums; a gong and horns), the cities' shared pact met or missed.
- Raw adamantium and the sacred fire, only for the side the news is for: ore struck, the anvil when a bar is made, a ship's conch, the fire catching and going out, two low strokes for a loss.
- The newer features: the Standard arriving at the dock and falling (planting it and losing it already sounded); a shrine's blessing, one voice per god; the riddle stones solved or taken by a rival; a village, watch-tower or fallen temple giving something; a watch-fire put out (lighting one already sounded); Ares' altar taking its gift; Hermes' race (a stone lighting, a touch, winning, the light going out). The Palladium's knell covers it being taken and changing hands. Yours is heard wherever you look; another's only from near by, and softer.
- From command results: a soft tick on success, a buzz on refusal.

Distance: a sound with a position gets quieter with distance from the listener (the camera for the shooter, the ground under the screen centre for the strategy views) and is dropped beyond 160 m. Interface sounds have no position.

Crowds: out in the world no more than three of one sound and sixteen sounds in all ring at once (your own are never dropped for them), a limiter on the output stops the sum breaking up, one sound never starts twice within 45 ms, and the big ones (tower, fireball, wall, anvil, fire, grunts) have longer gaps; announcements leave 2 s between them.

Controls: F8 mute, F9 quieter, F10 louder. Set `GORGO_SFX_LOG=1` to print every sound played (stderr).

Nobody has listened to the recorded mixes yet: they were checked by level and length only. Not done: music, unit voices, per-weapon variants, stereo panning (everything is mono and unpanned).
