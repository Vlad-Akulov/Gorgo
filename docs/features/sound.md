# Sound

`client/scripts/sfx.gd` (autoload `Sfx`) makes every sound in code, so there are no audio files to license or download. Sounds are synthesised on first use from layers (pitched tones with a sweep, filtered noise, ringing bell partials) into `AudioStreamWAV`s and cached. `tests/test_sfx.gd` builds all of them headless.

What plays, and when:
- From bridge events: javelin throw, hit, kill (plus rubble for a building), Standard planted/lost, hero down/respawn, unit sown (horn), match over fanfare, mine claimed, shrine bell, objective done, war cry, god powers (smite thunder, earthquake rumble, flies for Plague, rushing water for a loosed river, a roar for Rouse Beasts, a bellow for waking the Minotaur, Daimon chime, a shimmer for the rest), shop/port/goods coins, shop looted alarm, projectile launch/land, melee swish.
- From watching the world: a beast hurt / dying / first appearing, a Daimon arriving, a beacon being lit, the Spartan's own footsteps (from `local`), and a quiet wind bed that loops.
- The Labyrinth's Minotaur is heard: hoofbeats while it walks, quicker when it hunts, and a bellow as it catches the scent.
- From command results: a soft tick on success, a buzz on refusal.

Distance: a sound with a position gets quieter with distance from the listener (the camera for the shooter, the ground under the screen centre for the strategy views) and is dropped beyond 160 m. Interface sounds have no position.

Controls: F8 mute, F9 quieter, F10 louder. Set `GORGO_SFX_LOG=1` to print every sound played (stderr).

Not done: music, unit voices, per-weapon variants, stereo panning (everything is mono and unpanned).
