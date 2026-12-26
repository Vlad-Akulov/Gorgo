# Each weapon's trick

| Weapon | Trick |
|---|---|
| Javelin | the plain throw |
| Bow | hold fire to draw (0.8 s to full), let go to loose; a snatched arrow is slow and weak. The arm looses by itself at 1.5 s |
| Axe | the hardest throw, and it knocks men back (a Shieldwall's aura stops it like any throw) |
| Maul | swung in the air it slams everything within 4.5 m and stuns it |
| Sword | the third cut in quick succession sweeps all round for double |
| Spear | a thrust straight out of a bash reaches further and hits 2.5 times as hard |

Code: `Sim::tick_bow`, `Sim::swing_weapon` (game/src/combat.cpp). Numbers are guesses.

**High ground:** a thrown weapon that left from ground at least 1.2 m above the unit it hits does half as much again.

**Crashes:** a unit shoved by a heavy blow into rock, a wall or the water's edge is hurt again for the distance it could
not travel (12 per metre, from 1 m) and stunned for 1 s. Line them up with something solid behind.

**In the Labyrinth** the bought weapons work too: melee ones swing (walls stop them), a bow (drawn as above) or axe flies flat and
instantly. Their effects tell on the Minotaur: it burns, a Chilling blow halves its pace, a Heavy one stops it for 0.6 s (not while it breaks a wall), Arcing jumps from it and Thirsting feeds on its death.

**In the hand:** a bought weapon is held by an arm; a maul slams down from overhead and a sword slashes from alternate sides.

**Seeing them:** in first person a burning enemy or beast carries flames and a chilled one turns frost blue.

**Effects on beasts:** a Whirling throw bursts over them and a Piercing one runs through them; they burn, are chilled, and feed a Thirsting weapon like soldiers do, and Arcing jumps to or
from them. A Heavy blow knocks a beast back and breaks the rush it was gathering.

**What you see is what is hit:** each melee swing draws the ground it covers (the sword's cut, the maul's crescent, the
spear's streak, a full ring when it sweeps all round), and a thrown axe tumbles as an axe.

**Reroll (X at the counter):** the Spartan can pay to have all three weapons on sale replaced: 40 Drachma, 30 more each
time (the Merchants' markup applies). Weapons already bought stay. He keeps one of each kind, so buying a second Bow
replaces the first. Tab cycles the javelin and every kind owned.
