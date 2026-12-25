# Menu and settings

## Seat picker

While the menu is up the bridge holds no seat (`{"t":"lobby"}`). It connects to the server, asks who holds each seat
(`UpMessage::Lobby`, answered by `DownMessage::Seats`) and passes that on, so each card says Open, Taken or Held. A held
seat (its player dropped) stays clickable: the server lets only that player in. Leaving a match with "Quit to menu"
gives the seat back to a bot.

## Settings

From the menu or the Esc help: sound and volume, mouse look speed, camera scroll speed, edge scrolling, fullscreen and
window size, and **Menu size** (100% to 200%, never more than the window fits). They apply at once and are saved in Godot's `user://settings.cfg` (client/scripts/settings.gd). F8 to F10
still work and are saved too.

## Match end

The result card says who won and why, lists every side's Kleos and counts down to the next match. Its **Menu** button
leaves for the menu, where you change side or quit; the server keeps running. If the host closes the game or the
connection drops, a card says so, and the client rejoins by itself when the server is back.

Test: `godot --headless --path client -s res://tests/test_settings.gd`
