# Monsters in the wild

The roaming beasts are drawn from a pool: boar, wolf, lion, werewolf, chimera, manticore, cyclops. A match starts with four
different ones (which four depends on the match seed), and one that is killed comes back somewhere else as a random
kind from the pool. The Hydra still comes once on its own (hydra.md).

| Monster | Looks | What it does |
|---|---|---|
| Chimera | Lion, a pale goat with curled horns on its back, a serpent for a tail | Draws breath (head back), then breathes fire 8 m ahead in a wide cone |
| Manticore | Red lion with a man's face, bat wings, a scorpion tail over its back | Draws the tail back, then lashes 6.5 m straight ahead, narrowly |
| Cyclops | One-eyed giant, grey-blue, horn and tusks | Heaves a boulder overhead, then bowls it 18 m along the ground |

Both aim when they start to gather themselves, so stepping aside or jumping escapes; a raised shield facing the blow
takes three quarters of it. Units caught in the cone are hurt too. Numbers are in `monster_moves.cpp` and
`kBeastKinds`; none has been played by a person. Models are built in code in `client/scripts/monster_rig.gd`.

On the wire a kind past the Hydra is in the high four bits of a beast's `reserved[0]`.
