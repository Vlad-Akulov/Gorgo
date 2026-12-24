# The Hydra

One great beast, waking a fifth of the way into a match (4 minutes in a standard one, 2 in a quick one, 6 in a long
one), out of everyone's sight but about 80 m from the Spartan. Every seat hears it roar and reads one line saying which
way it lies. It wanders the country like the
other beasts (no lair, no circle) and goes for whatever it meets: the Spartan, armies, Traders on the road. Ground
close to a city's buildings and mines is still left alone.

## Fighting it
It has **five heads, each with its own health bar**, and each is killed on its own. A blow hurts only the head it takes:
a throw the one it is flying at, a swing or thrust the one you face. It dies when the last head falls.

- **Three heads swing** (the front three, red bars). One draws back, then comes down on the spot you stood on 0.75 s
  earlier. Step off it, jump it, or catch it on the shield (a third gets through). They start one after another, so
  in a close fight something is always coming.
- **Two heads breathe fire** (the outer two, orange bars). Fire gathers in the mouth for a second, then a fireball
  flies at where you stood. Step aside or raise the shield. A shield raised just in time throws it back. They reach
  18 m, and the burst burns units standing round where it lands. The strategy views show the heads and bars but not
  the fireballs in flight.
- **Cut heads grow back.** 10 s after the last one came off, every open stump grows whole again, unless the Spartan
  **bashes** it up close (or it is burning). Seared heads stay off. A head that was only wounded stays wounded.
  Armies cannot sear: they have to keep cutting faster than it grows.
- It walks on as it swings, is slow (a hero and most troops can walk away), shrugs off knockback, and does not come
  back once killed. It stops short of you and gives ground if the Spartan walks into it, so he is never inside it.

Fighters that are idle or attack-moving go for it on sight, so a city can march an army onto it; each fighter cuts at
the head nearest to it. Its scales turn part of every unit's blow (75% gets through), and one swing kills a Runner or
a Slinger outright.

## What it drops
Adamantium, which both cities want for their heaviest troops: **2 bars** to the Spartan if he lands the last blow
(he chooses which city to sell to), **1 bar** to a city whose unit does. The Spartan also gets five times a boar's
purse and the usual goods and pelts.

Numbers live in `objectives.h` (`hydra_at`, `kHydra*`) and `hydra.cpp`; none has been played by a person yet.
The city bots do not set out to hunt it.
