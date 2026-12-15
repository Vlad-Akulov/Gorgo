#!/usr/bin/env python3
"""Assemble PNG frames into a looping GIF: python3 tools/assets/frames_to_gif.py FRAMES_DIR OUT.gif [fps]"""
import glob, sys
from PIL import Image
d, out = sys.argv[1], sys.argv[2]
fps = float(sys.argv[3]) if len(sys.argv) > 3 else 15
fr = [Image.open(p).convert("P", palette=Image.ADAPTIVE, colors=128) for p in sorted(glob.glob(d + "/f*.png"))]
fr[0].save(out, save_all=True, append_images=fr[1:], duration=int(1000 / fps), loop=0, optimize=True)
print(out, len(fr), "frames")
