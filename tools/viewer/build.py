#!/usr/bin/env python3
"""Build a single-file 3D asset viewer: python3 tools/viewer/build.py [out.html]

Needs node + `npm i three esbuild` in a scratch dir given by $VIEWER_NODE (default /tmp/viewer).
Embeds every assets/models/*.glb, so the output opens by double-click, no server needed.
"""
import base64, json, os, subprocess, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
node = os.environ.get("VIEWER_NODE", "/tmp/viewer")
out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "gorgo_viewer.html")
js = subprocess.run([os.path.join(node, "node_modules/.bin/esbuild"), os.path.join(ROOT, "tools/viewer/main.js"),
                     "--bundle", "--minify", "--format=iife"], capture_output=True, text=True, check=True,
                    env={**os.environ, "NODE_PATH": os.path.join(node, "node_modules")}).stdout
manifest = json.load(open(os.path.join(ROOT, "assets/manifest.json")))
models = {r["entity"]: base64.b64encode(open(os.path.join(ROOT, "assets", r["file"]), "rb").read()).decode() for r in manifest}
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
<div id=view><div id=info></div><div id=bar><label><input id=auto type=checkbox checked> spin</label> <label><input id=wire type=checkbox> wireframe</label></div>
<div id=hint>drag: orbit &middot; wheel: zoom &middot; arrows: next/prev &middot; white capsule = 1.8 m person &middot; model faces the camera at load (-Z)</div></div></div>
<script>window.GORGO_MANIFEST={json.dumps(manifest)};window.GORGO_MODELS={json.dumps(models)};</script>
<script>{js}</script>"""
open(out, "w").write(page)
print(out, round(len(page) / 1e6, 1), "MB")
