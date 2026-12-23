#!/usr/bin/env bash
# End-to-end smoke test: real server + real bridge on localhost, with a python
# script standing in for Godot. Usage: game/tools/smoke.sh [build-dir]
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
BUILD="${1:-$ROOT/build}"
SERVER_PORT="${SERVER_PORT:-17000}"
LISTEN_PORT="${LISTEN_PORT:-17101}"
GODOT_PORT="${GODOT_PORT:-17102}"

cd "$ROOT"
"$BUILD/game/gorgo_server" --port "$SERVER_PORT" > /tmp/gorgo_smoke_server.log 2>&1 &
SERVER_PID=$!
trap 'kill $BRIDGE_PID $SERVER_PID 2>/dev/null || true; wait 2>/dev/null || true' EXIT
sleep 0.5
"$BUILD/game/gorgo_client_bridge" --server "127.0.0.1:$SERVER_PORT" --faction sparta \
    --listen-port "$LISTEN_PORT" --godot-port "$GODOT_PORT" > /tmp/gorgo_smoke_bridge.log 2>&1 &
BRIDGE_PID=$!

python3 -I - "$LISTEN_PORT" "$GODOT_PORT" <<'PY'
import json, socket, sys, time
listen_port, godot_port = int(sys.argv[1]), int(sys.argv[2])
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.bind(("127.0.0.1", godot_port))
s.settimeout(0.05)
bridge = ("127.0.0.1", listen_port)

welcome = None; first = None; last = None; worlds = 0; kinds = set()
deadline = time.time() + 20
move_from = None
while time.time() < deadline:
    # fly "forward" toward +x (yaw 0), fire off
    inp = {"t": "input", "mx": 0, "my": 127, "yaw": 0, "pitch": 0, "b": 0}
    s.sendto(json.dumps(inp).encode(), bridge)
    try:
        data, addr = s.recvfrom(65535)
    except socket.timeout:
        continue
    msg = json.loads(data)
    kinds.add(msg["t"])
    if msg["t"] == "welcome":
        welcome = msg
    elif msg["t"] == "world" and msg["heroes"]:
        h = [x for x in msg["heroes"]][0]
        pos = (h[1], h[2])
        worlds += 1
        if first is None:
            first = pos
        last = pos
        if move_from is None:
            move_from = time.time()
        if welcome is not None and worlds > 30 and ((last[0]-first[0])**2 + (last[1]-first[1])**2) ** 0.5 > 5.0:
            break

ok = welcome is not None and first is not None
moved = ((last[0]-first[0])**2 + (last[1]-first[1])**2) ** 0.5 if ok else 0
print("message kinds seen:", sorted(kinds))
print("welcome:", welcome)
print("hero start", first, "end", last, "moved %.1f m" % moved, "world messages", worlds)
if not ok or moved <= 5.0:
    print("SMOKE FAIL"); sys.exit(1)
print("SMOKE OK")
open("/tmp/gorgo_smoke_seed", "w").write(str(welcome["seed"]))
PY

# A restarted server must not replay the match it played last time (same weapons, same Labyrinth).
kill $BRIDGE_PID $SERVER_PID; wait $BRIDGE_PID $SERVER_PID 2>/dev/null || true
"$BUILD/game/gorgo_server" --port "$SERVER_PORT" > /tmp/gorgo_smoke_server.log 2>&1 &
SERVER_PID=$!
sleep 0.5
"$BUILD/game/gorgo_client_bridge" --server "127.0.0.1:$SERVER_PORT" --faction sparta \
    --listen-port "$LISTEN_PORT" --godot-port "$GODOT_PORT" > /tmp/gorgo_smoke_bridge.log 2>&1 &
BRIDGE_PID=$!
python3 -I - "$GODOT_PORT" <<'PY'
import json, socket, sys, time
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.bind(("127.0.0.1", int(sys.argv[1])))
s.settimeout(0.05)
before = int(open("/tmp/gorgo_smoke_seed").read())
deadline = time.time() + 20
while time.time() < deadline:
    try:
        msg = json.loads(s.recvfrom(65535)[0])
    except socket.timeout:
        continue
    if msg["t"] == "welcome":
        if msg["seed"] == before:
            print("SMOKE FAIL: the restarted server dealt the same match seed", before); sys.exit(1)
        print("restart seed OK"); sys.exit(0)
print("SMOKE FAIL: no welcome after the restart"); sys.exit(1)
PY
