#!/usr/bin/env bash
# Plays a short match to its end and into the next one from every seat (client/tests/e2e_rematch.gd).
#   tools/test_rematch.sh [seat ...]      after building; needs a display (wraps itself in xvfb-run if there is none)
# Environment: GODOT (default `godot`), BUILD (default build), PORT (server, default 7000).
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="${BUILD:-$ROOT/build}"
PORT="${PORT:-7000}"
GODOT="${GODOT:-godot}"
if [ -z "${DISPLAY:-}" ] && command -v xvfb-run >/dev/null; then
    exec xvfb-run -a -s "-screen 0 1280x720x24" "$0" "$@"
fi
cd "$ROOT"
"$GODOT" --headless --path client --import >/dev/null 2>&1
seats=("$@")
[ ${#seats[@]} -gt 0 ] || seats=(sparta thebes athens merchants spectate)
status=0
for seat in "${seats[@]}"; do
    "$BUILD/game/gorgo_server" --port "$PORT" --match-seconds 25 > /tmp/gorgo_server.log 2>&1 & S=$!
    sleep 0.5
    "$BUILD/game/gorgo_client_bridge" --server "127.0.0.1:$PORT" > /tmp/gorgo_bridge.log 2>&1 & B=$!
    sleep 0.5
    timeout 200 "$GODOT" --path client --rendering-driver opengl3 -s res://tests/e2e_rematch.gd -- "$seat" > "/tmp/rematch_$seat.log" 2>&1 || status=1
    grep -E "^FAIL|^card:|rematches| then |SCRIPT ERROR|Parse Error" "/tmp/rematch_$seat.log" | sort | uniq -c || { echo "$seat: no result (see /tmp/rematch_$seat.log)"; status=1; }
    grep -qE "SCRIPT ERROR|Parse Error" "/tmp/rematch_$seat.log" && status=1
    kill $B $S 2>/dev/null; wait $B $S 2>/dev/null
done
exit $status
