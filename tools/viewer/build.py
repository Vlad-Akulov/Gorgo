#!/usr/bin/env python3
"""Build a single-file 3D asset viewer: python3 tools/viewer/build.py [out.html]

Single file (default) embeds every model, which can pass 16 MB. With --split DIR it writes
DIR/index.html + DIR/models.txt (base64) (serve DIR over http, e.g. `python3 -m http.server`).

Needs node + `npm i three esbuild` in a scratch dir given by $VIEWER_NODE (default /tmp/viewer).
Embeds every assets/models/*.glb, so the output opens by double-click, no server needed.
"""
import base64, json, os, subprocess, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
node = os.environ.get("VIEWER_NODE", "/tmp/viewer")
split = "--split" in sys.argv
args = [a for a in sys.argv[1:] if a != "--split"]
out = args[0] if args else (os.path.join(ROOT, "gorgo_viewer") if split else os.path.join(ROOT, "gorgo_viewer.html"))
js = subprocess.run([os.path.join(node, "node_modules/.bin/esbuild"), os.path.join(ROOT, "tools/viewer/main.js"),
                     "--bundle", "--minify", "--format=iife"], capture_output=True, text=True, check=True,
                    env={**os.environ, "NODE_PATH": os.path.join(node, "node_modules")}).stdout
manifest = json.load(open(os.path.join(ROOT, "assets/manifest.json")))
behavior = {}
for fn in sorted(os.listdir(os.path.join(ROOT, "assets/behavior"))):
    if fn.startswith("monsters_") and fn.endswith(".json"):
        for k, v in json.load(open(os.path.join(ROOT, "assets/behavior", fn))).items():
            sp, at = v.get("speed_mps", {}), v.get("attack", {})
            behavior[k] = {"gait": v.get("gait", "biped"), "speed_mps": {"patrol": sp.get("patrol"), "chase": sp.get("chase")},
                           "attack": {"windup_s": at.get("windup_s"), "cooldown_s": at.get("cooldown_s")}}
raw = {r["entity"]: open(os.path.join(ROOT, "assets", r["file"]), "rb").read() for r in manifest}
if split:
    index, blob = {}, bytearray()
    for k, v in raw.items():
        index[k] = [len(blob), len(v)]
        blob += v
        blob += b"\0" * (-len(blob) % 4)
    os.makedirs(out, exist_ok=True)
    open(os.path.join(out, "models.txt"), "w").write(base64.b64encode(bytes(blob)).decode())
    data_js = f"window.GORGO_MANIFEST={json.dumps(manifest)};window.GORGO_INDEX={json.dumps(index)};window.GORGO_BEHAVIOR={json.dumps(behavior)};"
else:
    models = {k: base64.b64encode(v).decode() for k, v in raw.items()}
    data_js = f"window.GORGO_MANIFEST={json.dumps(manifest)};window.GORGO_MODELS={json.dumps(models)};window.GORGO_BEHAVIOR={json.dumps(behavior)};"
page = f"""<!doctype html><meta charset=utf-8><title>Gorgo asset viewer</title>
<style>html,body{{margin:0;height:100%;background:#1c211a;color:#dde;font:13px system-ui}}
#app{{display:flex;height:100%}}#side{{width:230px;display:flex;flex-direction:column;border-right:1px solid #333}}
#side input[type=text]{{margin:6px;padding:4px}}#list{{overflow:auto;flex:1}}
#list h3{{margin:8px 6px 2px;font-size:11px;text-transform:uppercase;color:#9a8}}
#list button{{display:block;width:100%;text-align:left;background:none;border:0;color:#cde;padding:2px 10px;cursor:pointer}}
#list button:hover{{background:#2d3629}}#list button.on{{background:#4a6a3a;color:#fff}}
#view{{flex:1;position:relative}}#info{{position:absolute;left:10px;top:10px;background:#000a;padding:8px 10px;border-radius:6px;max-width:420px}}
#bar{{position:absolute;right:10px;top:10px;background:#000a;padding:6px 10px;border-radius:6px}}
#hint{{position:absolute;left:10px;bottom:8px;color:#9a9;font-size:12px}}</style>
<div id=app><div id=side><input id=q type=text placeholder="search ({len(manifest)} models)"><div id=list></div></div>
<div id=view><div id=info></div><div id=bar><label><input id=auto type=checkbox checked> spin</label> <label><input id=wire type=checkbox> wireframe</label> <label><input id=motion type=checkbox> motion</label> <select id=state><option>idle<option>walk<option>chase<option>attack<option>stagger<option>dead</select></div>
<div id=hint>drag: orbit &middot; wheel: zoom &middot; arrows: next/prev &middot; white capsule = 1.8 m person &middot; model faces the camera at load (-Z)</div></div></div>
<script>{data_js}</script>
<script>{js}</script>"""
if split:
    out = os.path.join(out, "index.html")
open(out, "w").write(page)
print(out, round(len(page) / 1e6, 1), "MB html")
