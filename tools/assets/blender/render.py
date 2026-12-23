"""Lit stills of a creature for judging it: front, side, above and three-quarter, on one sheet.
    python tools/assets/blender/render.py chimera /tmp/chimera.png [samples]
"""
import importlib
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lib import *  # noqa: E402,F403


def sheet(name, out, samples=24, views=("quarter", "side", "front", "top"), size=(800, 640)):
    mod = importlib.import_module(name)
    wide = getattr(mod, "FRAME", 1.0)  # a creature with wings needs the camera further off
    near, far, rig = mod.build()
    far.hide_render = True
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.samples = samples
    sc.cycles.use_denoising = True
    sc.render.resolution_x, sc.render.resolution_y = size
    sc.view_settings.view_transform = "Standard"
    world = bpy.data.worlds.new("w")
    sc.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes["Background"]
    bg.inputs["Color"].default_value = (*lin((0.72, 0.79, 0.86)), 1)
    bg.inputs["Strength"].default_value = 0.75
    sun = bpy.data.lights.new("sun", "SUN")
    sun.energy, sun.angle, sun.color = 3.4, math.radians(4), (1.0, 0.94, 0.84)
    so = bpy.data.objects.new("sun", sun)
    sc.collection.objects.link(so)
    so.rotation_euler = (math.radians(-38), math.radians(28), math.radians(10))
    bm = bmesh.new()
    bmesh.ops.create_grid(bm, x_segments=1, y_segments=1, size=30)
    ground = material("ground", 0.95)
    g = new_object("ground", bm, ground)
    set_colors(g, [(0.45, 0.52, 0.30)] * 4)
    cam = bpy.data.cameras.new("cam")
    cam.lens = 70
    co = bpy.data.objects.new("cam", cam)
    sc.collection.objects.link(co)
    sc.camera = co
    target = V((0, 0.0, getattr(mod, "CENTER", 1.15)))  # what the camera looks at
    spots = {"quarter": V((4.9, 6.0, 2.6)), "side": V((8.2, 0.05, 1.5)), "front": V((0.01, 8.0, 1.7)), "top": V((0.01, -0.4, 9.5))}
    spots["head"] = V((1.7, 4.3, 2.0))
    spots["heads"] = V((3.4, 3.6, 2.9))
    aims = {"head": V(getattr(mod, "HEAD_AT", (0, 1.40, 1.40))), "heads": V((0, 0.3, 1.9))}
    files = []
    for v in views:
        co.location = aims.get(v, target) + (spots[v] - aims.get(v, target)) * (1.0 if v in aims else wide)
        if v in aims:
            co.location = aims[v] + V(getattr(mod, "HEAD_FROM_CAM", spots[v] - V((0, 1.4, 1.4))))
        cam.lens = 90 if v == "head" else 70
        co.rotation_euler = (aims.get(v, target) - co.location).to_track_quat("-Z", "Y").to_euler()
        f = "%s.%s.png" % (out, v)
        sc.render.filepath = f
        bpy.ops.render.render(write_still=True)
        files.append(f)
    from PIL import Image
    cols = 2 if len(files) > 1 else 1
    rows = (len(files) + 1) // cols
    img = Image.new("RGB", (size[0] * cols, size[1] * rows), "white")
    for i, f in enumerate(files):
        img.paste(Image.open(f).convert("RGB"), ((i % cols) * size[0], (i // cols) * size[1]))
        os.remove(f)
    img.save(out)


if __name__ == "__main__":
    sheet(sys.argv[1], sys.argv[2], int(sys.argv[3]) if len(sys.argv) > 3 else 24,
          sys.argv[4].split(",") if len(sys.argv) > 4 else ("quarter", "side", "front", "top"))
