# Enemy shots fly

- Sling stones and tower bolts are projectiles. They are aimed at where the Spartan is, so keep moving.
- Holding right click / Shift raises the shield: it stops shots from the front, halves unit blows from the front, slows
  walking to 60% and stops throwing. A press is still a bash.
- Server: `Sim::launch_at_hero`, `shield_faces`; shot speeds in `weapons.h` (`kStone`, `kBolt`), mirrored in
  `fps_view.gd` `_enemy_launch`.

## Sending one back

Bash into a stone or bolt just before it lands (within 0.3 s of pressing, facing it) and it flies back at whoever threw
it, hitting three times as hard. A shield already held up only stops it. Numbers in `game/src/combat.cpp`; guesses.
- A solid thing stops a shot only up to its drawn height (last number of its row in `shapes.inc`, checked by `client/tests/test_hitboxes.gd`), 2.5 m at most. Walkers are blocked as before.
