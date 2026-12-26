# Attacks, deaths and walking

The look is meant to be janky and charming (stiff and silly is fine). The models are not changed.

- Soldiers: `client/scripts/fps/unit_anim.gd`, one profile per unit in `assets/behavior/units.json`. A death plays when
  the server reports the kill or the unit vanishes just after losing health (`unit_motion.gd`).
- Monsters: they jab as their jaws close and rear while they gather (the `lunge` and `rear` metas). A slain one hops,
  flops and sinks (`janky_roll.gd`), in the Spartan's view and from above.
- The Spartan seen from a city throws when a shot leaves his hand and flops when he dies.
- Typhon rears and slams with each stamp (docs/features/typhon.md).
- Steps and wing strokes are added up frame by frame. Multiplying a changing rate by the clock made legs shake, worse
  the longer a match ran.

## At peace

Standing units (and the Spartan seen from above) no longer only breathe (`UnitAnim.chore`, set by `UnitMotion.chore`):
waiting ones look about, hop or rock every few seconds; at a shrine they bow, stiff as a plank; a Trader stopped on
its route, or anyone at the Exchange or the port, haggles; loaded walkers waddle bent forward. Turned to stone, they
keep still. Mining, chopping, farming, building and the watch-fires already had their own swings. Nothing here scales a
body, so armies are still drawn in batches.
