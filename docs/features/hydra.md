# The Hydra

One great beast, waking a fifth of the way into a match (4 minutes in a standard one, 2 in a quick one, 6 in a long
one), out of everyone's sight but about 80 m from the Spartan. Every seat hears it roar and reads one line saying which
way it lies. It wanders the country like the
other beasts (no lair, no circle) and goes for whatever it meets: the Spartan, armies, Traders on the road. Ground
close to a city's buildings and mines is still left alone.

## Fighting it
- **It strikes all round.** When something is close it rears up (0.8 s), then hits every hero and unit within 4.2 m.
  Step out, jump it, or catch it on the shield (a third of the damage gets through).
- **You can see the heads go.** The model loses one for every fifth of its health, leaving a raw stump, and shows
  them again when they grow back.
- Its necks sway on their own, its jaws open, and the front three heads strike when it bites. It is built in code
  (`client/scripts/hydra_rig.gd`), not from the `.glb` models.
- **Its heads grow back.** It has five, each a fifth of its health. 6 s after the last one came off, every open
  stump grows again, unless the Spartan **bashes** it up close (or it is burning). Seared heads stay off.
  Armies cannot sear: they have to keep cutting faster than it grows.
- You can hear it: it hisses from farther off than other beasts, sizzles when your bash sears its stumps, and
  gurgles when its heads grow back.
- It is slow (a hero and most troops can walk away), shrugs off knockback, and does not come back once killed.
- It stops short of you, clear of its own heads, and gives ground if the Spartan walks into it, so he is never inside it.

Fighters that are idle or attack-moving go for it on sight, so a city can march an army onto it; they go for
the lesser beasts too once those come near. Slingers can hit it from outside its reach. Its scales turn part of every unit's
blow (75% gets through; the Spartan's weapons are not dulled), and its strike kills Runners and Slingers outright: a
city needs a large army and some minutes to bring it down.

## What it drops
Adamantium, which both cities want for their heaviest troops: **2 bars** to the Spartan if he lands the last blow
(he chooses which city to sell to), **1 bar** to a city whose unit does. The Spartan also gets five times a boar's
purse and the usual goods and pelts.

Numbers live in `objectives.h` (`hydra_at`, `kHydra*`) and `hydra.cpp`; none has been played by a person yet.
The city bots do not set out to hunt it.
