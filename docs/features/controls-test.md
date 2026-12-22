# Controls test

`tools/test_controls.sh [seat ...]` presses every key and clicks every button of each seat against a fresh live
server and bridge, and checks that each does what its label and help page say. Build first; set `GODOT` if Godot 4.5
is not on your path. It exits non-zero on any failure and is not part of CI (CI has no Godot).

The test (`client/tests/e2e_controls.gd`) reads orders from `Net.command_sent`. It tops up resources on the client so
no button is greyed, so it proves what the client sends, not that the server accepts it. Add a line there when you add
a key or a button.

`godot --headless --path client -s res://tests/test_cues.gd` checks that each link of the economy (pelts, adamantium,
Grain, Arms, port and warehouse sales) is announced to the seats it touches.
