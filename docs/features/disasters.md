# Disasters

World events that change the whole match, instead of a spot to hold. At least every other world event is one (the deck
takes them all before any of the smaller ones beyond its share). Numbers are in `WorldEventConfig` and are guesses.

## God-touched units

Brutes and Ballistae (made with adamantium) can be worn down by disasters and god powers (Smite and quakes included) to a
quarter of their health, never killed by them. Enemies kill them as usual (`Sim::harm_unit`). The Gods also hold Smite and
Earthquake while Lame foot or Zeus' Downpour is slowing people.

## Poseidon's wrath

Rivers break out and stay for the rest of the match: two running east to west and one north to south, two tiles (16 m)
wide, with a ford every 13 tiles. Where they run is rolled per match.

- The whole course is washed blue on the ground (and on the cities' minimap) for 20 s first.
- No water within a tile and a half of a building, mine, shrine, post, beacon, door, shop, port or start,
  nor to an old village, watch-tower, temple, the broken gate or the port's buildings. The wildfire spares those too.
- No ground is ever cut off: a river that would seal somewhere off is left open there.
- Whoever stands where the water comes is set down on the nearest dry ground, unhurt.
- Once a match. Sim: `game/src/disasters.cpp`; marks are objective kind 28, the water is kind 14 (as the Gods' rivers).

## Circe's draught

Ten seconds' warning, then for 20 s everyone above ground, of every side, is a pig.

- Pigs walk (3.5 m/s) and nothing else: no fighting, no work, no building, no tower or mine, no lighting or putting
  out watch-fires, no progress on a great work. The Spartan can run and
  jump at 40% pace. Each pig wears a collar in its side's colour.
- Monsters appear 20 m from each side's people and feed on whoever is nearest (5 m/s, a little faster than a pig,
  so keep running: it is only 20 s). Two bites finish a soldier; they stop 2 s over each.
- They finish off at most one in five of a side's people, so nobody is wiped out. The monsters leave with the spell.
- Jobs and Trader routes are still there afterwards, unless the unit was sent elsewhere meanwhile.

## The Gorgon's gaze

Warned for 12 s, then for 64 s an eye at the top of every view cycles: shut 7 s, half open 4 s, open 2.5 s. A unit
that walks while it is open is stone for 20 s (it cannot act, and takes double damage); the Spartan for 10 s. Standing
still is safe, and so is looking around. City players select their people and press S while the eye stirs: they hold,
then carry on with their orders. A unit that was caught forgets where it was marching. Corinth's caravans are blinkered and pass (nobody steers them). A Spartan who is stone sees grey. The numbers are unplayed guesses
(`WorldEventConfig`).

## Hades' restless dead

They are drawn as shades: see-through, pale and swaying (`client/scripts/shade.gd`, wire kind `kWireShade`).

The match remembers where the last 40 units and Spartans fell. When this comes, shades lie at those places (at least
16, made up near the living if too few have died) for 12 s, then they stand and hunt anyone for 60 s. They are slower
than everything alive, have 45 health and pay no bounty. They take at most half of each side's units. All crumble when it ends. The numbers are unplayed guesses.

## Dionysus' revel

Warned for 10 s, then for 45 s every unit above ground drifts about and, every 1.6 s, punches whoever is within 2.6 m,
friend or foe. Spreading an army out keeps it safe. A side loses at most half its units. The Spartan's steps wander and
his view rolls (done in the client, so prediction agrees). The numbers are unplayed guesses.

## Prometheus' fire

Ten seconds' warning, then five woods catch. Every 2 s each flame may take each forest tile beside it, and every 6 s a
spark lands near somebody of every side, never against a building. A tile burns for 7 s, and at most 90 burn at once.
Standing in it costs 6 health a second. No new fire in the last 7 s of its 60 s. Forest that burned is open ground for
the rest of the match, so the cover it gave is gone. The numbers are unplayed guesses.

## Boreas' winter

Twelve seconds' warning, then 60 s of cold. Only those who **stand still** out in it suffer: a marching army loses nothing,
and the cold alone never takes a unit below a quarter of its health. Warm: within 20 m of any building, the counter, the harbour or the
Spartan's camp, or 14 m of a shrine, and below ground. Anyone else standing still stiffens; such units lose 2 health a second and a Spartan standing
still 1, with frost at the edges of his view. Beasts don't mind. The numbers are unplayed guesses.

## Apollo's plague

Ten seconds' warning, then for 70 s one in three of each side's people, and every Spartan, waste away (units 2 health a
second, the Spartan 1; the sick are tinted green). The only cure is another faction's hearth, within 14 m: a building of
theirs, Corinth's counter or the Spartan's camp, and only while that faction holds the sufferer a friend (the relations
panel). The host earns 1 Kleos a cure, 5 for the Spartan. A host may turn on its guests; a guest may turn on the host.
Bots open their hearths to everyone but a runaway leader, walk their sick to one, and afterwards go back to where they
stood. The numbers are unplayed guesses.

## The Olympic truce

Ten seconds' warning, then for 60 s nobody's fighters or towers attack another faction on their own, and sales at the
port and the posts pay double. A deliberate blow (an attack order, a javelin, a planted Standard) still lands: it costs
the breaker up to 20 Kleos, paid to the one struck, and from then on everyone is free to attack it. A blow already in
the air when the truce begins is forgiven. Each side that kept the oath earns 15 Kleos at the end. Bots keep it. The
numbers are unplayed guesses.
