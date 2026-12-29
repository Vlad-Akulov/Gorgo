# Mass AI matches

```
.\tools\sim.bat                 # until Ctrl+C
.\tools\sim.bat -Matches 200
.\tools\sim.bat -Minutes 30
```

Plays matches with the AI in every seat, one per processor core, with no window and nothing on the network. Each is a real
`GameServer` with nobody connected, so it runs the same rules as `tools\play.bat`. Other options: `-Jobs N`,
`-Pace quick|standard|long`, `-FreshMaps`, `-Seed N`, `-NoMatchLogs`, `-AllEvents`.

Each run writes `sim-results\<date>_<time>\`:

| File | What is in it |
|---|---|
| `report.html` | Graphs: win rate, Kleos over time and by source, match length, offerings, world events, every event. |
| `summary.txt` | The same headline numbers as text, small enough to paste. |
| `matches.csv` | One line a match: seed, winner, length, how it ended, each side's Kleos. |
| `offerings.csv` | One line for each task offered (oracle, Gods, great work, quest): when, taken, finished or failed. |
| `matches\seed_N_events.csv` | Every event of that match. Shots, hits and swings are left out unless `-AllEvents`. |
| `matches\seed_N_kleos.csv`, `.txt` | The Kleos log (docs/features/kleos-log.md). |

The report and summary are rewritten every 30 seconds. A match still being played when you stop is dropped.

A match is decided by its seed: the same seed and the same build play out the same way, so an odd result can be
looked at again with `-Seed N -Matches 1`. Results show how the AIs do against each other, not how people would.

Code: `game/tools/mass_sim.cpp`, `sim_log.h`, `sim_report.html`. A new task, boon or event type does not compile until it
has a name in `sim_log.h`.
