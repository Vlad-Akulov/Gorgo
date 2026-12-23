# Sculpted soldiers

The Theban spearman (`theban_shieldwall`) and the Athenian hoplite (`athenian_hoplite`) are built in Blender and have
skeletons. The other units are still the older one-piece models.

- Build: `python tools/assets/blender/soldier.py` writes `assets/models/unit_*.glb` (about 2,500 triangles each, about
  1,100 for the mesh used past 35 m).
- Motion: `client/scripts/soldier_rig.gd`. `UnitAnim` keeps the state and timing and calls its `pose()`, so march rates,
  attack timing and death length stay as `assets/behavior/units.json` says.
- Sides: Thebes is wine purple with a pinched ivory shield and a bronze cap with a horsetail. Athens is blue with a round
  owl shield and a tall white crest.
- Hit sizes are the server's and have not changed.
