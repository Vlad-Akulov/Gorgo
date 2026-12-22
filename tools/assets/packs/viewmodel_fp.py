"""First-person Spartan viewmodel, split in two so the client can animate them apart.

  spartan_fp_shield  left hand + aspis. Origin = centre of the shield face.
  spartan_fp_spear   right hand + spear. Origin = the grip (the fist), the spear runs on
                     through it: butt 0.4 m behind, head 1.5 m ahead (view-length spear).

Both point -Z (forward) after the flip and use +x = the player's right.

REST_OFFSET is where the model origin sits relative to the camera at rest (Godot axes: -Z is
forward). tools/assets/check_fp_view.py projects both models at these offsets and fails if
anything covers the lower-left third of the screen (x < 1/3 W and y > 2/3 H) at 16:10 or wider
(fov 78 vertical, the Godot default keep-height).

The game draws both at half size with its own rest offsets (client/scripts/fps/fps_view.gd,
VM_SCALE, SHIELD_REST, SPEAR_REST); these offsets only describe the authored assets.
"""
import math

from registry import asset
from packs.units_c import R, aspis, lambda_mark, spear, tube

REST_OFFSET = {
    "spartan_fp_shield": (-0.07, 0.02, -0.62),
    "spartan_fp_spear": (0.30, -0.19, -0.55),
}


@asset("spartan_fp_shield", "sparta",
       "First-person viewmodel, left hand: small aspis held up and centre-left, origin at the shield "
       "centre. Place at camera offset (-0.07, 0.02, -0.62); keeps the lower-left third clear",
       R[0], R[1], 0.25, floating=True)
def spartan_fp_shield(m, A, B):
    # builder frame: +Z forward, builder +x = final left
    aspis(m, A, B, (0, 0, 0), 0.19, tilt=-0.12)
    lambda_mark(m, B, 0.0, 0.0, 0.07, 0.15, 0.022)
    # the hand grips the porpax behind the face; the arm drops steeply toward the camera so it
    # leaves the screen at the bottom edge, not the left
    hand = (0.0, -0.03, -0.1)
    m.sphere(B, hand, 0.05, 2, 6)
    tube(m, B, hand, (0.0, -0.3, -0.34), 0.042, 0.048)          # forearm
    tube(m, A, (0.0, -0.3, -0.34), (0.0, -0.55, -0.5), 0.062, 0.07)  # crimson sleeve


@asset("spartan_fp_spear", "sparta",
       "First-person viewmodel, right hand: spear held low-right, origin at the grip. Place at camera "
       "offset (0.30, -0.19, -0.55); the head ends near screen centre-right",
       R[0], R[1], 0.15, floating=True)
def spartan_fp_spear(m, A, B):
    # builder frame: +Z forward, builder -x = final right
    tilt = 0.09 / 1.5                       # head rises 9 cm over its 1.5 m
    base = (0.0, -0.4 * tilt, -0.4)
    tip = (0.0, 1.5 * tilt, 1.5)
    spear(m, A, B, base, tip, 0.26, 0.04)
    m.sphere(B, (0, 0, 0), 0.055, 2, 6)                             # fist
    m.box(B, (0, -0.005, 0.0), (0.1, 0.07, 0.12), y0=False)
    tube(m, B, (0, -0.03, -0.04), (-0.07, -0.3, -0.34), 0.042, 0.048)       # forearm
    tube(m, A, (-0.07, -0.3, -0.34), (-0.1, -0.55, -0.45), 0.062, 0.07)     # crimson sleeve
