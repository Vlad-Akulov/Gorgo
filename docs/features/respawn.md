# Where a fallen Spartan stands up

While he is down the Spartan picks a place with the number keys: **1** home, **2** the port, **3** the Exchange,
**4** the edge of the map (its quietest stretch). A place with enemies, beasts or a Theban tower within 35 m is marked.
If he picks nothing he stands up at home when it is clear, else at the quietest of the four.

Wherever it is, he lands on clear ground near the place (never in rock, water or a building, always with a way home),
as far from foes as the nearest ring of ground allows, and cannot be hurt for 3 s. `Sim::spartan_spawn` in
`game/src/sim.cpp`.

Theban bots no longer march on his start when he has no Standards: they go for the nearest mine Thebes does not hold.
