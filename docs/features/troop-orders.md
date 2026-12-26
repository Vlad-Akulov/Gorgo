# Troop orders

For every seat that commands soldiers from above (Thebes, Athens, Corinth's hired blades).

| Order | Key | What the soldiers do |
| --- | --- | --- |
| Attack-move | A, then click | March to the spot, fighting what they meet. |
| Hold position | E | Stand where they are and strike only what is in reach. They turn their front to an enemy within 25 m. |
| Defend area | D, then click | Go to the spot and fight what comes within 16 m of it, then walk back. |
| Stop | S | Drop orders. |

**No order** (also after a right-click move): a soldier goes after an enemy only if it can deal with it within 10 m of where
it stands, then walks back. It still runs to a monster that is biting Workers or Traders. A crowd shoving it up to 5 m is
let be. Bots' units behave as before (`Player::bot`), and so do escorts.

**Marching together:** soldiers of different speeds ordered out in one go march at the slowest one's pace. The ones ahead
slow until the rest close up. Within 20 m of an enemy, or of the end of the road, each goes at its own speed. One that is
stunned or stuck, or more than 25 m behind the middle of the group, is not waited for. Drummers' speed counts.

The sim is in `units.cpp` (`mind_spot`, `within_leash`, `set_march_paces`), the numbers in `sim_tuning.h`, the tests in
`game/tests/test_troop_orders.cpp`. The wire carries the posture in two spare bits of `UnitState::faction`.
