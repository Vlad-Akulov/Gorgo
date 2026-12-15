#!/usr/bin/env bash
# A live client receiving replicated monsters: the real gorgo_server (test arena + monster roster), the real
# gorgo_client_bridge over UDP, and the Godot monster renderer listening to the bridge.
#   game/tools/live_wander.sh <build-dir> <godot> <out-dir> [seconds=24] [kill_server_at=14]
# Screenshots land in <out-dir>; the log shows each monster following the server, then (after the server is
# killed) falling back to the local stand-in. Needs xvfb-run for a headless render.
set -euo pipefail
BUILD=${1:?build dir}; GODOT=${2:?godot binary}; OUT=${3:?out dir}; SECS=${4:-24}; KILL=${5:-14}
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
PORT=7300; BRIDGE=7301; GPORT=7302
mkdir -p "$OUT"
cd "$ROOT"
"$BUILD/game/gorgo_server" --map game/tests/data/test_arena.json --monsters game/tests/data/arena_monsters_hostile.json --port $PORT > "$OUT/server.log" 2>&1 &
SERVER=$!
"$BUILD/game/gorgo_client_bridge" --server 127.0.0.1:$PORT --faction sparta --listen-port $BRIDGE --godot-port $GPORT > "$OUT/bridge.log" 2>&1 &
BR=$!
trap 'kill $SERVER $BR 2>/dev/null || true' EXIT
( sleep "$KILL"; kill $SERVER 2>/dev/null || true; echo "server killed at ${KILL}s" ) &
LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a -s "-screen 0 1280x720x24" "$GODOT" --path client --rendering-driver opengl3 --resolution 960x540 \
  --script res://godot_map/monsters/live_wander.gd -- "$OUT" $GPORT "$SECS" 4 9 | tee "$OUT/client.log"
