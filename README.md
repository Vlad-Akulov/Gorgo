# Gorgo

An asymmetric multiplayer game set among the city-states of Greek myth.
Each player plays a different kind of game (shooter, real-time strategy,
tactics, economy) in one shared world.

## Layout

- `net/`: the network layer (C++20). Transport, handshake, reliability, replication. See [docs/network.md](docs/network.md).
- `docs/`: design documents. To try the game, start with [docs/playtest-guide.md](docs/playtest-guide.md).
