# The Spartos

The first of the Labyrinth's own beasts: a skeleton warrior sown from dragon's teeth. It takes the dens that lions and
werewolves used to hold; nothing from the surface lives below. The Minotaur is unchanged.

- It stalks slowly (about 4.5 m/s) and has 2.2 times a plain beast's health.
- From 3 to 9 m it crouches, sword raised, for 0.75 s, then leaps to where you stood and chops (28 damage). At once it
  gathers itself again, quicker (0.45 s), aims afresh and leaps a second time. Then it raises both arms (0.7 s) and
  flings five splinters of bone in a fan (20 damage, one can hit you). Step aside of each leap; stand between the
  splinters, jump them or raise your shield. A run whose leaps hit nothing leaves it open for 1.2 s, and throws count
  double.
- When it falls it lies as a heap of bones for 3.5 s, which throws cannot hurt. A shield bash scatters it for good.
  Left alone it stands up once with 40% of its health; the next fall is final.

All numbers are untested guesses. Code: `Sim::tick_spartos` (monster_moves.cpp), `SkinnedMonster._pose_spartos`,
`tools/assets/blender/spartos.py`.
