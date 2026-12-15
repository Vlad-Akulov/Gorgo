#!/usr/bin/env python3
"""Check that maps/crete_proto/map.json agrees with the labyrinth generator's gate
geometry: gates on the Knossos centre column, +-20 cells (80 m at cell_m 4) in y,
inside the 41x41 grid. Makes no assumption about map symmetry or absolute position.

Usage: python3 -I check_map_gates.py [path/to/map.json]
"""
import json, os, sys

here = os.path.dirname(os.path.abspath(__file__))
path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "..", "..", "maps", "crete_proto", "map.json")
m = json.load(open(path))
lab = m["labyrinth"]
kn = next(r for r in m["regions"] if r["id"] == "knossos")
cx, cy = kn["center"]
cells, cell_m = lab["size_cells"], lab["cell_m"]
gates = {g["id"]: g["position"] for g in lab["entrances"]}
mid = cells[0] // 2
goff = mid  # fair generator: gate cells (C,0) and (C,last), C = 20 for 41
fails = []
if cells != [41, 41]:
    fails.append(f"size_cells {cells} != [41, 41] (generator test size)")
if gates["gate_n"] != [cx, cy - goff * cell_m]:
    fails.append(f"gate_n {gates['gate_n']} != {[cx, cy - goff * cell_m]}")
if gates["gate_s"] != [cx, cy + goff * cell_m]:
    fails.append(f"gate_s {gates['gate_s']} != {[cx, cy + goff * cell_m]}")
half = cells[0] * cell_m / 2
if not (half >= goff * cell_m):
    fails.append("gates outside labyrinth footprint")
print(f"knossos centre {cx},{cy}; gates {gates}; offset {goff} cells = {goff*cell_m} m")
print("FAIL\n - " + "\n - ".join(fails) if fails else "OK")
sys.exit(1 if fails else 0)
