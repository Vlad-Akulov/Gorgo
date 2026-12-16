#!/usr/bin/env bash
# One command to play locally: builds if needed, starts the server and one bridge, opens Godot at the menu.
# The bridge needs no --faction: pick Sparta, Thebes, the Gods or the Merchants in the Godot menu.
#   tools/play.sh [--no-build] [--headless] [-- extra Godot args, e.g. --view=gods]
# Environment: GODOT (path to Godot 4.5, default `godot`), BUILD (build dir, default build), PORT (server, default 7000).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="${BUILD:-$ROOT/build}"
PORT="${PORT:-7000}"
GODOT="${GODOT:-godot}"
BUILD_FIRST=1
GODOT_ARGS=()
while [ $# -gt 0 ]; do
    case "$1" in
        --no-build) BUILD_FIRST=0 ;;
        --headless) GODOT_ARGS+=(--headless) ;;
        --) shift; break ;;
        *) echo "unknown option $1" >&2; exit 2 ;;
    esac
    shift
done

cd "$ROOT"
if [ "$BUILD_FIRST" = 1 ]; then
    cmake -S . -B "$BUILD" -DCMAKE_BUILD_TYPE=Release >/dev/null
    cmake --build "$BUILD" -j"$(nproc 2>/dev/null || echo 4)" --target gorgo_server gorgo_client_bridge
fi

"$BUILD/game/gorgo_server" --port "$PORT" > /tmp/gorgo_server.log 2>&1 &
SERVER_PID=$!
sleep 0.5
"$BUILD/game/gorgo_client_bridge" --server "127.0.0.1:$PORT" > /tmp/gorgo_bridge.log 2>&1 &
BRIDGE_PID=$!
trap 'kill $BRIDGE_PID $SERVER_PID 2>/dev/null || true; wait 2>/dev/null || true' EXIT
echo "server pid $SERVER_PID, bridge pid $BRIDGE_PID (logs: /tmp/gorgo_server.log, /tmp/gorgo_bridge.log)"
"$GODOT" --path client ${GODOT_ARGS[@]+"${GODOT_ARGS[@]}"} -- "$@"
