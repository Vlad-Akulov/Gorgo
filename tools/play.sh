#!/usr/bin/env bash
# One command to play locally: builds if needed, starts the server and one bridge, opens Godot at the menu.
# The bridge needs no --faction: pick Sparta, Thebes, Athens, the Gods or the Merchants in the Godot menu.
#   tools/play.sh [--no-build] [--headless] [--pace quick|standard|long] [--argo] [-- extra Godot args, e.g. --view=gods]
# Environment: GODOT (path to Godot 4.5, default `godot`), BUILD (build dir, default build), PORT (server, default 7000).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="${BUILD:-$ROOT/build}"
PORT="${PORT:-7000}"
GODOT="${GODOT:-godot}"
BUILD_FIRST=1
GODOT_ARGS=()
ARGO=
SERVER_ARGS=()   # --pace: quick = 180 Kleos / 10 min (testing), standard = 360 / 20 min (default), long = 540 / 30 min
while [ $# -gt 0 ]; do
    case "$1" in
        --no-build) BUILD_FIRST=0 ;;
        --headless) GODOT_ARGS+=(--headless) ;;
        --pace) shift; SERVER_ARGS+=(--pace "${1:?--pace needs quick, standard or long}") ;;
        --argo) SERVER_ARGS+=(--pocket-demo); ARGO=1 ;;   # the Argo's turn-based pocket, not on the menu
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

"$BUILD/game/gorgo_server" --port "$PORT" ${SERVER_ARGS[@]+"${SERVER_ARGS[@]}"} > /tmp/gorgo_server.log 2>&1 &
SERVER_PID=$!
sleep 0.5
"$BUILD/game/gorgo_client_bridge" --server "127.0.0.1:$PORT" > /tmp/gorgo_bridge.log 2>&1 &
BRIDGE_PID=$!
trap 'kill $BRIDGE_PID $SERVER_PID 2>/dev/null || true; wait 2>/dev/null || true' EXIT
echo "server pid $SERVER_PID, bridge pid $BRIDGE_PID (logs: /tmp/gorgo_server.log, /tmp/gorgo_bridge.log)"
"$GODOT" --path client ${GODOT_ARGS[@]+"${GODOT_ARGS[@]}"} -- ${ARGO:+--view=pocket} "$@"
