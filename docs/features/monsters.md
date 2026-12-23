# Monsters in the wild

The roaming beasts are drawn from a pool: boar, wolf, lion, werewolf, chimera, manticore, cyclops, harpy, griffin. A match starts with four
different ones (which four depends on the match seed), and one that is killed comes back somewhere else as a random
kind from the pool. The Hydra still comes once on its own (hydra.md).

| Monster | Looks | What it does |
|---|---|---|
| Chimera | Lion, a pale goat with curled horns on its back, a serpent for a tail | Draws breath (head back), then breathes fire 8 m ahead in a wide cone |
| Manticore | Red lion with a man's face, bat wings, a scorpion tail over its back | Keeps its distance, giving ground as you close. Draws the tail back with a rattle, then shoots five quills in a fan: stand between two, jump them, or stop them on the shield |
| Cyclops | One-eyed giant, grey-blue, horn and tusks | Heaves a boulder overhead, then bowls it 18 m along the ground |
| Harpy | Purple-feathered woman-bird with wild hair | Screeches and swoops. Catch you with the shield down and she takes 30 drachma (or a pelt) and flies off with it for 8 s. Bring her down to get it back; a raised shield keeps your purse |
| Griffin | White eagle head, golden lion body, broad wings | Stoops in a long heavy dive, then stays down a moment |

The fliers cruise 4 m up, where only throws and arrows reach them; a blade can strike during a swoop and the moment
after. A throw meets a flier only at the height it is flying, so aim up at it; ground troops with blades wait
under it. Their height level is in bits 2 and 3 of `reserved[0]`.

The wolf wants your back: while you watch it, it only circles (after 4.5 s it comes anyway). Turn on its snarl and
catch it on the shield and it reels, taking double.

The aimed ones aim when they start to gather themselves, so stepping aside or jumping escapes; a raised shield facing the blow
takes three quarters of it. Units caught in the cone are hurt too. Numbers are in `monster_moves.cpp` and
`kBeastKinds`; none has been played by a person. Models are built in code in `client/scripts/monster_rig.gd`, except those remade in Blender (below).

## Where they stand

A beast after the Spartan pulls up, ends its charge and finishes its swoop with its nose 1.5 to 3.5 m short of them,
so the whole creature is in view when it winds up (`kBeastStand`, centre to centre: harpy and wolf 3.2 m, werewolf
3.5 m, boar 4.2 m, hydra and manticore 4.3 m, lion and chimera 4.5 m, griffin 5 m, cyclops 5.3 m). Hit sizes, damage
and the Spartan's reach are unchanged, so a blade has to step in. The wolf never settles in front: it keeps circling
and lunges from the side or behind. In the Labyrinth the Minotaur's horns catch a Spartan dead ahead at 3.4 m
(`horns_cm`); anyone else at 1.3 m as before. Units and Theban soldiers fight as before.

On the wire a kind past the Hydra is in the high four bits of a beast's `reserved[0]`.

## Sculpted models

`tools/assets/blender/` builds a monster with Blender from PyPI (`pip install bpy` on Python 3.13, no display):
one continuous skin remeshed from "clay", vertex colours with baked occlusion, hair, a skeleton, and a light mesh
for far off. `python tools/assets/blender/chimera.py` writes `assets/models/monster_chimera.glb`;
`render.py chimera out.png` makes lit stills to judge it by. `client/scripts/skinned_monster.gd` moves its bones.
The chimera, manticore, cyclops, harpy, griffin, Hydra, boar, wolf, lion and werewolf are made this way.

The lion's mane and the griffin's feathers use the soft coats in `lib.py` (`coat`, `ribbon`, `clump`, `soft_feather`): rounded
locks that lie along the form and are lit by its normals, not as separate spikes. The others still use the pointed
`flow_hair` and `feather` until the person has judged these two.

The Labyrinth's Minotaur is sculpted the same way (`minotaur.py`, `monster_minotaur.glb`): 3.9 m as before, with a
double axe. Only its looks changed; its hit size and attacks are the server's. `monster_actor.gd` moves it about and
`monster_anim.gd` tells the sculpt when it gathers itself and strikes. The den beasts are the sculpted lion and
werewolf.
