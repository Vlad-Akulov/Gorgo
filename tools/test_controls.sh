#!/usr/bin/env bash
# Presses every seat's keys and buttons against a fresh live server each (client/tests/e2e_controls.gd).
#   tools/test_controls.sh [seat ...]      after building; needs a display (wraps itself in xvfb-run if there is none)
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
[ ${#seats[@]} -gt 0 ] || seats=(sparta thebes athens gods merchants spectate argo)
status=0
for seat in "${seats[@]}"; do
    extra=(); [ "$seat" = argo ] && extra=(--pocket-demo)
    "$BUILD/game/gorgo_server" --port "$PORT" --no-gods-bot ${extra[@]+"${extra[@]}"} > /tmp/gorgo_server.log 2>&1 & S=$!
    sleep 0.5
    "$BUILD/game/gorgo_client_bridge" --server "127.0.0.1:$PORT" > /tmp/gorgo_bridge.log 2>&1 & B=$!
    sleep 0.5
    timeout 300 "$GODOT" --path client --rendering-driver opengl3 -s res://tests/e2e_controls.gd -- "$seat" > "/tmp/controls_$seat.log" 2>&1 || status=1
    grep -E "^FAIL|checks,|SCRIPT ERROR|Parse Error" "/tmp/controls_$seat.log" || { echo "$seat: no result (see /tmp/controls_$seat.log)"; status=1; }
    grep -qE "SCRIPT ERROR|Parse Error" "/tmp/controls_$seat.log" && status=1  # a script error cuts a seat's checks short
    # A button that sends something the bridge cannot read does nothing in a real game, whatever the client thinks.
    if grep -m5 "bridge: ignored" /tmp/gorgo_bridge.log; then status=1; fi
    kill $B $S 2>/dev/null; wait $B $S 2>/dev/null
done
exit $status
