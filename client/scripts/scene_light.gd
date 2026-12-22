class_name SceneLight
## The light of both views, in one place so it can be tuned (or put back) easily.
## Low on purpose: the Compatibility renderer adds a shadowed sun on top in sRGB space, which is far brighter than the
## energies suggest. With more light (or the filmic curve) rock clipped to white and the grass went neon.
## Before this: top-down sun 0.85, ambient 0.5, filmic at exposure 0.8; first person sun 0.7, ambient 0.45.

const MAP_SUN := 0.5
const MAP_AMBIENT := 0.38
const HERO_SUN := 0.48
const HERO_AMBIENT := 0.5
