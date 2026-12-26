#!/usr/bin/env bash
# One command to play locally: builds if needed, starts the server and one bridge, opens Godot at the menu.
# The bridge needs no --faction: pick Sparta, Thebes, Athens, the Gods or Corinth in the Godot menu.
#   tools/play.sh [--no-build] [--headless] [--pace quick|standard|long] [--hades] [--fresh-maps] [--argo] [-- extra Godot args, e.g. --view=gods]
#   tools/play.sh --join IP[:PORT]        play on someone else's server (starts only the bridge and Godot)
# Environment: GODOT (path to Godot 4.5, default `godot`), BUILD (build dir, default build), PORT (server, default 7000).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="${BUILD:-$ROOT/build}"
PORT="${PORT:-7000}"
GODOT="${GODOT:-godot}"
BUILD_FIRST=1
GODOT_ARGS=()
ARGO=
JOIN=
SERVER_ARGS=()   # --pace: quick = 180 Kleos / 15 min (testing), standard = 360 / 25 min (default), long = 540 / 35 min
while [ $# -gt 0 ]; do
    case "$1" in
        --no-build) BUILD_FIRST=0 ;;
        --headless) GODOT_ARGS+=(--headless) ;;
        --pace) shift; SERVER_ARGS+=(--pace "${1:?--pace needs quick, standard or long}") ;;
        --hades) SERVER_ARGS+=(--hades) ;;   # the trial underworld (docs/features/hades.md)
        --fresh-maps) SERVER_ARGS+=(--fresh-maps) ;;   # a new surface map every match (docs/features/fresh-maps.md)
        --join) shift; JOIN="${1:?--join needs the IP address of the server, IP or IP:PORT}" ;;
        --argo) SERVER_ARGS+=(--pocket-demo); ARGO=1 ;;   # the Argo's turn-based pocket, not on the menu
        --) shift; break ;;
        *) echo "unknown option $1" >&2; exit 2 ;;
    esac
    shift
done

cd "$ROOT"
# Fail now, with the reason, rather than after a build.
if ! command -v "$GODOT" >/dev/null 2>&1; then
    echo "Godot 4.5 not found ('$GODOT'). Install it from https://godotengine.org/download and set GODOT=/path/to/godot" >&2
    exit 1
fi
if [ "$BUILD_FIRST" = 1 ] && ! command -v cmake >/dev/null 2>&1; then
    echo "cmake not found: install CMake 3.20 or newer and a C++20 compiler" >&2
    exit 1
fi
if [ "$BUILD_FIRST" = 1 ]; then
    cmake -S . -B "$BUILD" -DCMAKE_BUILD_TYPE=Release >/dev/null
    cmake --build "$BUILD" -j"$(nproc 2>/dev/null || echo 4)" --target gorgo_server gorgo_client_bridge
fi

# Godot caches the client's class names and assets. After a pull that cache is stale (scripts fail with "Parse error"),
# so import again whenever anything in client/ is newer than the last import. A fresh clone imports too.
STAMP=client/.godot/gorgo_imported
if [ ! -f "$STAMP" ] || [ -n "$(find client -path client/.godot -prune -o -newer "$STAMP" -print 2>/dev/null | head -n 1)" ]; then
    echo "importing the Godot project (first run, or the client has changed)..."
    "$GODOT" --headless --path client --import > /tmp/gorgo_import.log 2>&1 || { tail -20 /tmp/gorgo_import.log >&2; exit 1; }
    touch "$STAMP"
fi

if [ -n "${WSL_DISTRO_NAME:-}" ]; then
    echo "note: under WSL the mouse cannot lock. For a normal shooter mouse, run tools\\play.bat from Windows instead (see README.md)."
fi

PIDS=()
trap 'kill ${PIDS[@]+"${PIDS[@]}"} 2>/dev/null || true; wait 2>/dev/null || true' EXIT
# start NAME LOG COMMAND...: run it in the background, and say why if it dies at once.
start() {
    local name="$1" log="$2"
    shift 2
    "$@" > "$log" 2>&1 &
    PIDS+=($!)
    sleep 0.5
    if ! kill -0 "${PIDS[${#PIDS[@]} - 1]}" 2>/dev/null; then
        echo "the $name did not start:" >&2
        tail -20 "$log" >&2
        exit 1
    fi
    echo "$name pid ${PIDS[${#PIDS[@]} - 1]} (log: $log)"
}

MENU_ARGS=()   # what the start menu needs to know: whether this machine hosts, or whom it joins
if [ -n "$JOIN" ]; then
    case "$JOIN" in
        *:*) SERVER="$JOIN" ;;
        *) SERVER="$JOIN:$PORT" ;;
    esac
else
    start server /tmp/gorgo_server.log "$BUILD/game/gorgo_server" --port "$PORT" ${SERVER_ARGS[@]+"${SERVER_ARGS[@]}"}
    SERVER="127.0.0.1:$PORT"
    # The line a friend on the same home network types. Only home-network addresses are shown.
    AT=$([ "$PORT" = 7000 ] || echo ":$PORT")
    MINE=$( (hostname -I || ipconfig getifaddr en0) 2>/dev/null | tr ' ' '\n' | grep -E '^(10\.|192\.168\.|172\.(1[6-9]|2[0-9]|3[01])\.)' || true)
    for ip in $MINE; do echo "friends on the same home network can join with: tools/play.sh --join $ip$AT"; done
    MENU_ARGS=(--hosting="$(for ip in $MINE; do printf '%s,' "$ip$AT"; done | sed 's/,$//')" --host-port="$PORT")
fi
start bridge /tmp/gorgo_bridge.log "$BUILD/game/gorgo_client_bridge" --server "$SERVER"
[ -n "$JOIN" ] && MENU_ARGS=(--join="$SERVER")
"$GODOT" --path client ${GODOT_ARGS[@]+"${GODOT_ARGS[@]}"} -- ${ARGO:+--view=pocket} ${MENU_ARGS[@]+"${MENU_ARGS[@]}"} "$@"
