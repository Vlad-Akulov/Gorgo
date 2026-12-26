# Typhon

The Gods' Giant is now Typhon. When he comes is unchanged (docs/features/god-reach.md): after 10 minutes, against a side
50+ Kleos ahead, never the same side twice within 5 minutes. He cannot be hurt and lasts 30 s.

Every attack is gathered in plain sight and sound before it lands (game/src/typhon.cpp, client/scripts/typhon.gd):

| Attack | Wind-up | What it does |
|---|---|---|
| Stamp | 0.5 s, he rears | The old Giant's stamp, about as often. |
| Brood | 1.2 s, he hunches | Throws 4 small runners (8 at most) that run at 15 m/s (the Spartan runs 12) after whatever he wants. Any hit kills one; it bites once (10 to the Spartan, 25 to a unit) and is gone. |
| Mountain | 1.8 s held overhead, 1 s in flight | A square shadow marks the tile. The rock stays as a crag, using the gods' own terraforming, so it never seals off a base or a walker. |

When he hunts the Spartan he stops at the edge of his stamp, not on top of them. All numbers are in `GodConfig`
(gods.h) and are unplayed guesses.

Models: `tools/assets/blender/typhon.py` makes `monster_typhon.glb` and `monster_brood.glb`.
