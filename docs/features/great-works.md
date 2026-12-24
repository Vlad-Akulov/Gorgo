# Turns and great works

World events and the four nations take turns. Halfway from one event to the next, one seat is offered a pact, in an
order shuffled once per match, so every nation gets about as many as the others. This replaces the oracle's own timer
in real matches (`world_events.take_turns`, set by the server).

A nation's first turns offer its **great works**: a heavy price, 300 s to pay it, and a power that lasts the match.
Great works are pacts (`PactTask`/`PactBoon`), so they are offered, accepted and shown like any other. Missing one
costs nothing beyond what was already paid.

| Seat | Work | Price | Reward |
| --- | --- | --- | --- |
| Thebes | The Builders' Road | 50 wood, handed over by Workers or Traders standing at the south-west shrine (about 2 a second each) | a new trade post there; every Theban who falls refunds what they cost |
| Thebes | Ares' Sure Bolts | 3 Brutes led to the altar in front of Athens, where they are gone | ballistas reach twice as far; their bolts follow the Spartan (a shield or a wall still stops them) |

Athens, Corinth and Sparta have no great works yet: their turns bring ordinary pacts.

Code: `game/src/great_works.cpp`; the site marker is `kObjWork` (`_draw_works` in `god_fx.gd`). All numbers are
unplayed guesses (`WorldEventConfig`).
