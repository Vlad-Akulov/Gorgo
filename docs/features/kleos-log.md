# Kleos log (debug)

`.\tools\play.bat -Debug` (host only) writes where every Kleos point came from into `kleos-logs\`, two files per match,
named by date and time:

- `kleos_<date>_<time>.txt`: each side's totals by source (and against whom), then a table by minute.
- `kleos_<date>_<time>.csv`: one row per gain or loss. Columns: seconds, match_time, side, kleos, category (as on the
  result card), source, detail (which unit or building), other_side, silver, refused.

They are written when a match ends, when the host quits before it ends, and when an empty match is reset. The result card
and the launcher's terminal say where they went. Without `-Debug` nothing is recorded.

Corinth is paid Kleos for silver (6 silver a point in the normal economy), so each sale is entered when the silver comes
in, as a fraction of a point. Its rows can add to up to one point more than its score. `refused` is Kleos a side would
have earned while the watch-fires or Standards shut it out.

Directly on the server: `--kleos-log DIR`. Code: `game/src/kleos_log.cpp`; every `add_kleos` call names its source, so a
new way of earning has to name one too.
