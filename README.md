# Gorgo

An asymmetric multiplayer game set among the city-states of Greek myth.
Each player plays a different kind of game (shooter, real-time strategy,
tactics, economy) in one shared world.

## Seats

- **The Spartan:** a lone hero, first person. Raids, hunts, and decides who gets the pelts and adamantium.
- **Thebes:** a strategy city that starts with almost nothing and answers the Spartan with doctrines.
- **Athens:** a strategy city that grows Grain, makes Arms and sells them to Thebes, or won't.
- **The Gods:** not a seat. The game plays them: omens, curses, reshaped ground and pacts.
- **Corinth:** run the shop, ships and caravans.

Empty seats are played by bots, and you can also just watch. See [docs/features/athens.md](docs/features/athens.md) and
[docs/features/doctrines.md](docs/features/doctrines.md).

## Layout

- `net/`: the network layer (C++20). Transport, handshake, reliability, replication. See [docs/network.md](docs/network.md).
- `docs/`: design documents. To try the game, start with [docs/playtest-guide.md](docs/playtest-guide.md).

## Play

**Windows** (PowerShell). Install the tools once, then clone and run; Godot is downloaded on the first run.

```
winget install Git.Git
winget install Microsoft.VisualStudio.2022.BuildTools --override "--add Microsoft.VisualStudio.Workload.VCTools --includeRecommended --passive"
git clone https://github.com/Vlad-Akulov/Gorgo.git
cd Gorgo
.\tools\play.bat                        # or: .\tools\play.bat -Join 192.168.1.20
```

`.\tools\sim.bat` plays AI-only matches on every core and draws what happened ([docs/features/mass-sim.md](docs/features/mass-sim.md)).

**Linux and macOS:** you need CMake 3.20+, a C++20 compiler and [Godot 4.5](https://godotengine.org/download) (set `GODOT` if it is not on
your path as `godot`).

```
git pull
tools/play.sh                        # builds, starts a server and a bridge, opens the menu: pick a seat
tools/play.sh --join 192.168.1.20    # join a game someone else started (they use plain tools/play.sh; UDP port 7000)
```

Everyone needs the same version: pull before playing together. See [docs/features/joining.md](docs/features/joining.md).
