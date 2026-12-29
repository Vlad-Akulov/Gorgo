# Turns and great works

The four nations take turns. Every 80 s one seat is offered a pact, on a clock of its own and in an order shuffled once
per match, so every nation gets about as many as the others, however far apart the world events are. This replaces the oracle's own timer
in real matches (`world_events.take_turns`, set by the server).

A nation's first turns offer its **great works** (three each): a heavy price, 300 s to pay it, and a power that lasts the match.
Great works are pacts (`PactTask`/`PactBoon`), so they are offered, accepted and shown like any other. Missing one
costs nothing beyond what was already paid.

| Seat | Work | Price | Reward |
| --- | --- | --- | --- |
| Thebes | Hades' Commission | 50 wood, handed over by Workers or Traders standing at the south-west shrine (about 2 a second each) | a new trade post there; every Theban who falls refunds what they cost |
| Athens | Hermes' Sandals | 4 Pikemen standing together at the shrine farthest from Athens | everyone of theirs walks 35% faster |
| Corinth | Hephaestus' Cyclopes | 12 hired blades led to the shrine farthest from the counter, where they are gone | two Cyclopes: five times the health and three times the blow of a mercenary |
| Sparta | Atlas' Bargain | the Spartan stands 10 s at the shrine farthest from his camp | half his health for good, and his weapons hit twice as hard. He keeps his shield |
| Thebes | Ares' Sure Bolts | 3 living Brutes walked onto the altar just south of Athens, which takes each one that arrives (deleting or losing a Brute does not count; Delete warns of this while the pact is under way). No time limit (each Brute costs a bar, and bars are rare), offered once Thebes have a Pit | ballistas reach twice as far; their bolts follow the Spartan (a shield or a wall still stops them) |

| Athens | Athena's Long Walls | 6 Arms carried to the shrine farthest from Athens by Workers or Traders | a square of rock rises 40 m round the city, with an 8 m gate in the middle of each side, for good |
| Corinth | Thanatos in Chains | 100 silver handed over by hired blades at the shrine farthest from the counter | every hired blade of theirs that falls is back at the counter 20 s later, once each. A Cyclops never comes back: both works together made an endless stream of them |
| Sparta | Heracles' Nemean Hide | 6 pelts laid at the shrine farthest from his camp (he has to stay there) | arrows, stones, bolts and fireballs do him a third of the harm. Monsters' blows are unchanged |

Each nation also has a third work whose price is an ordinary task, only bigger:

| Seat | Work | Price | Reward |
| --- | --- | --- | --- |
| Sparta | Zeus' Javelins | slay 6 beasts or monsters | every javelin and arrow bursts 6 m wide where it lands, through any shield |
| Thebes | Ares' Dragon Teeth | raise 14 people | every enemy soldier they kill rises as a shade (a Theban Runner, drawn see-through), up to 12 past their population cap |
| Athens | Demeter's Bounty | deliver 24 cargo | Farms grow with no Workers and Workshops forge with no Grain |
| Corinth | Hermes' Monopoly | deliver 30 cargo | when a city sells at the port or a post, Corinth is paid half as much again, from nowhere |

A turn draws one of the seat's works at random, so a match shows some of them and not the same ones each time. Each seat is offered each of its works once; after that its turns bring ordinary pacts.

Code: `game/src/great_works.cpp`; the site marker is `kObjWork` (`_draw_works` in `god_fx.gd`). All numbers are
unplayed guesses (`WorldEventConfig`).

## Finding the place (the Spartan has no map)

Hold **R** and Apollo's golden arrow lies in his off hand and turns toward what he is sent to: his great work's shrine,
his Standard (waiting at the dock or fallen), Selene's moonstone, a watch-fire he has cause to put out, the wolves or the port's
fair, then the Palladium while a city or Corinth holds it. With none of those it spins. It gives no distance and lies still in the Labyrinth. News and the
Alt text name the place by which way it is and what it is near. Code: `client/scripts/sites.gd`,
`client/scripts/fps/golden_arrow.gd`.

A great work's offer is written out under its icons for every seat, and says where to go and what to do with the units. While a sacrifice or hired-blades price is under way a short line stays there too. In a city view, clicking the task icon moves the camera to the place.
