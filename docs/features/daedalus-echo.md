# Daedalus' Echo (and the catch bonus)

Action 6 (key 6, 20 Cunning, two at a time, 6 s each) makes a phantom noise in a Labyrinth cell. The Minotaur hears it as a loud runner (`maze_server.cpp` adds a phantom `Body` per echo) and goes to look; when it reaches one it feeds on nothing for its usual 2 s, which is a runner's window. Phantoms never loot, reach the chamber or hurt anyone. Echoes are replicated to Daedalus only (objective kind 13, progress = time left).

Every time the Minotaur catches a runner, Daedalus earns `catch_kleos` (2). So his loop is steering the Minotaur: echo it away from a runner you like, toward one you don't.
