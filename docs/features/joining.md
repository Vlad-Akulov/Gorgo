# Joining, dropping out and coming back

## Getting in

`tools/play.sh` hosts and plays; `tools/play.sh --join IP[:PORT]` plays on another machine's server (IPv4 address, UDP,
port 7000 by default, which the host must allow through any firewall). The script checks for Godot and CMake first,
imports the Godot project on a fresh clone, and prints the log of a server or bridge that dies at start.

The Godot client says why you are not in the game: no bridge, no answer from the server, a different version of the
server or bridge, a lost connection, a seat already taken or held, or a full server. The bridge prints the same to its log.

## Playing together on one home network (Windows)

1. Everyone gets the same version: `git pull` in the `Gorgo` folder.
2. The host runs `.\tools\play.bat`. It prints the line the others need, such as `.\tools\play.bat -Join 192.168.1.20`.
   (If it prints none, run `ipconfig` and use the "IPv4 Address" of your Wi-Fi or Ethernet adapter.)
3. The first time, Windows asks whether `gorgo_server` may accept connections. Tick **Private networks** only. If the
   question never came and nobody can join, open "Allow an app through Windows Firewall" and allow `gorgo_server`
   there; your network must be set to Private.
4. Each friend runs the printed line and picks a seat in the menu. A taken seat says so; pick another. Or they run
   `.\tools\play.bat` as is, choose **Join game** and type the address the host sees above the choice of side.

The host's window has to stay open: closing the game stops the server. This is for a network you trust. The traffic is
not encrypted, so do not forward the port on your router or otherwise open the server to the internet.

## Versions

- Server and bridge: `kProtocolId` (game/include/gorgo/game/messages.h). Change it whenever a message or replicated state
  changes shape. A server answers a connection request of another version with a `VersionNotice`; the client only reports
  "different version" if nothing else answers. Builds from before this (protocol "GORG") see no answer at all.
- Bridge and Godot: `kBridgeVersion` (bridge_json.h) and `BRIDGE_VERSION` (net.gd).

## Coming back after a crash

The bridge keeps a random key in `~/.gorgo_seat_<listen port>` (`--key-file` to change it) and sends it when joining.

- Restart straight away: the server still has the old connection, which is silent. After one second of silence the
  returning key takes the seat over. A player who is still connected keeps the seat, even against the same key.
- Restart later: a connection that timed out leaves its seat held for 60 s (`GameServerConfig::seat_hold_seconds`). A bot
  plays it, the match is not reset for being empty, and others are told the seat is held.
- Leaving on purpose (closing the bridge, switching seats) frees the seat at once.

A new match clears every hold. The key is sent unencrypted, like the rest of the protocol.

On Windows use `tools\play.bat` (`-Join IP`, `-Pace`, `-Argo`); it behaves like `tools/play.sh`. CI runs it with `-Check`.

Where the mouse cannot be locked (WSL), the Spartan steers with a free cursor: move it off centre to turn, or use the
arrow keys. Settings (Esc) switches it.
