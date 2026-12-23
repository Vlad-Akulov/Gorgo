# Weight and sound

**Camera (first person, picture only):** a small step bob while running, a slight lean into a sidestep and a dip on
landing that grows with the fall. Movement itself is unchanged, so client prediction still matches the server.

**Sounds** (synthesised in `client/scripts/sfx.gd`): jumping, landing, shield bash, readying a weapon, drawing a bow,
slingers' stones, tower bolts, points hitting stone, nearby beasts growling, the Theban drum, and birds and cicadas on the
surface.

Footsteps used to fall silent on high ground (height above the sea was read as being in the air); they follow the
server's airborne flag now.

**Walking legs:** infantry of both cities step with their legs. The legs are cut from each one-mesh model at load time (`client/scripts/leg_rig.gd`) and swung in time with the walk, in first person and from above.

**Crowds:** a unit can no longer stand inside the Spartan and fill the view; it gives way to just outside arm's length. Only the unit moves, so client prediction is unaffected.
