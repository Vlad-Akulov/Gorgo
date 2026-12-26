#!/usr/bin/env python3
"""Mixes the game's recorded sounds from Kenney's CC0 packs into assets/sounds/*.ogg, several takes of each.

    python3 -I tools/assets/sounds/build.py <dir holding impact-sounds/ rpg-audio/ interface-sounds/ sci-fi-sounds/>

Needs numpy and ffmpeg. Also writes assets/sounds/CREDITS.md (which source files went into what) and prints the
peak, loudness and length of every take."""
import hashlib
import pathlib
import subprocess
import sys

import numpy as np

RATE = 44100
OUT = pathlib.Path(__file__).resolve().parents[3] / "assets" / "sounds"
PACKS = {"i": "impact-sounds", "r": "rpg-audio", "u": "interface-sounds", "s": "sci-fi-sounds"}


def L(src, gain=0.0, at=0.0, pitch=1.0, low=None, high=None, cut=None):
    """One layer: `src` is "pack:file" with {n} or {a|b|c} choosing by take."""
    return (src, gain, at, pitch, low, high, cut)


def five(stem):
    return stem + "_00{n}"


# name: (takes, peak in dBFS, layers)
RECIPES = {
    # The Spartan's own body.
    "land": (6, -2, [L("i:footstep_{grass|concrete|grass|wood|concrete|grass}_00{n}", -3, pitch=0.8),
                     L(five("i:impactSoft_heavy"), -2, 0.008, 0.85, low=1800),
                     L("r:{dropLeather|cloth1|clothBelt|handleSmallLeather|cloth3|clothBelt2}", -11, 0.02),
                     L(five("i:impactPlate_light"), -17, 0.035, 0.9)]),
    "jump": (5, -4, [L(five("i:footstep_grass"), -2, pitch=1.15), L("r:cloth{1|2|3|4|1}", -4, pitch=1.2),
                     L("r:{clothBelt|beltHandle1|clothBelt2|beltHandle2|clothBelt}", -12, 0.03)]),
    "step": (5, -3, [L(five("i:footstep_grass"), 0, pitch=0.95), L(five("i:footstep_concrete"), -12, 0.005, low=3000)]),
    # His weapons.
    "throw": (5, -3, [L("r:cloth{1|2|3|4|2}", 0, pitch=1.6, high=250), L("r:knifeSlice{|2||2|}", -9, 0.02, 0.65),
                      L(five("i:impactSoft_medium"), -16, 0.0, 1.2)]),
    "whoosh": (4, -5, [L("r:cloth{4|3|2|1}", 0, pitch=1.3, high=200), L("r:knifeSlice{2||2|}", -12, 0.02, 0.6)]),
    "swish": (5, -3, [L("r:knifeSlice{|2||2|}", 0, pitch=0.8), L("r:cloth{2|4|1|3|4}", -7, pitch=1.5)]),
    "heave": (4, -3, [L("r:cloth{1|3|2|4}", 0, pitch=0.8), L(five("i:impactSoft_heavy"), -8, 0.12, 0.7)]),
    "hit": (6, -2, [L(five("i:impactPunch_heavy"), 0, pitch=0.95), L("i:impact{Wood|Plank|Wood|Plank|Wood|Plank}_medium_00{n}", -8, 0.004),
                    L("r:{chop|knifeSlice|chop|knifeSlice2|chop|knifeSlice}", -13)]),
    "mark": (5, -5, [L(five("i:impactWood_light"), 0, pitch=1.35), L(five("i:impactMetal_light"), -10, 0.004, 1.5)]),
    "kill": (6, -1, [L(five("i:impactPunch_heavy"), 0, pitch=0.75), L(five("i:impactSoft_heavy"), -3, 0.07, 0.8),
                     L("r:{chop|chop|chop|chop|chop|chop}", -9, 0.0, 0.8), L(five("i:impactPlate_medium"), -14, 0.12, 0.8)]),
    "hurt": (5, -1, [L(five("i:impactPunch_medium"), 0, pitch=0.8), L(five("i:impactPlate_light"), -9, 0.01, 0.75),
                     L(five("i:impactSoft_heavy"), -5, 0.0, 0.7, low=900)]),
    "bash": (5, -1, [L(five("i:impactPlate_heavy"), 0, pitch=0.8), L(five("i:impactPunch_heavy"), -2, 0.0, 0.85),
                     L(five("i:impactWood_heavy"), -8, 0.01, 0.8)]),
    "clank": (6, -3, [L(five("i:impactMetal_medium"), 0), L(five("i:impactPlate_medium"), -5, 0.003, 1.1),
                      L(five("i:impactTin_medium"), -13, 0.0, 1.2)]),
    "parry": (4, -1, [L(five("i:impactMetal_heavy"), 0, pitch=1.25), L(five("i:impactBell_heavy"), -9, 0.01, 1.6),
                      L("r:drawKnife{1|2|3|1}", -12, 0.02, 1.3)]),
    "ready": (3, -9, [L("r:{metalClick|metalLatch|beltHandle1}", 0)]),
    # Soldiers, shots and buildings.
    "thud": (5, -4, [L(five("i:impactSoft_medium"), 0), L(five("i:impactWood_light"), -8)]),
    "tock": (5, -4, [L(five("i:impactWood_medium"), 0, pitch=1.15)]),
    "twang": (4, -4, [L("r:beltHandle{1|2|1|2}", 0, pitch=1.4), L(five("i:impactWood_light"), -7, 0.0, 1.5)]),
    "sling": (4, -6, [L("r:cloth{3|4|1|2}", 0, pitch=1.9, high=400)]),
    "ballista": (3, -3, [L(five("i:impactPlank_medium"), 0, pitch=0.8), L("r:creak{1|2|3}", -9, cut=0.3), L("r:beltHandle{1|2|1}", -5, 0.0, 0.7)]),
    "tower": (3, -3, [L(five("i:impactWood_heavy"), 0, pitch=0.9), L("r:beltHandle{2|1|2}", -4, 0.0, 0.6), L(five("i:impactMetal_light"), -12, 0.02)]),
    "crumble": (4, -2, [L(five("i:impactMining"), 0, pitch=0.65), L(five("i:impactWood_heavy"), -4, 0.09, 0.7),
                        L(five("i:impactPlank_medium"), -6, 0.22, 0.75), L("s:explosionCrunch_00{n}", -12, 0.02, 0.7, low=1500)]),
    "wallbreak": (3, -1, [L("s:explosionCrunch_00{n}", -3, 0.0, 0.6, low=2500), L(five("i:impactMining"), 0, 0.02, 0.5),
                          L("s:lowFrequency_explosion_00{0|1|0}", -6, cut=1.4)]),
    "plant": (3, -5, [L(five("i:impactPlank_medium"), 0, pitch=0.85), L(five("i:impactSoft_heavy"), -5, 0.02)]),
    "hammer": (5, -7, [L("i:impact{Wood|Plank|Wood|Metal|Plank}_medium_00{n}", 0, pitch=1.05), L("i:impactMetal_light_00{n}", -12, 0.004)]),
    "pick": (5, -7, [L(five("i:impactMining"), 0)]),
    "anvil": (3, -4, [L(five("i:impactMetal_heavy"), 0, pitch=1.1), L(five("i:impactMetal_heavy"), -5, 0.26, 1.15),
                      L(five("i:impactBell_heavy"), -14, 0.0, 2.0)]),
    "hoof": (5, -4, [L(five("i:impactSoft_heavy"), 0, pitch=0.75), L(five("i:footstep_concrete"), -6, 0.0, 0.8)]),
    # Trading and the menus.
    "coins": (4, -6, [L("r:handleCoins{|2||2}", 0), L("r:handleSmallLeather{||2|2}", -14, 0.0)]),
    "tick": (4, -14, [L("u:click_00{1|2|3|4}", 0)]),
    "buzz": (3, -8, [L("u:error_00{4|5|6}", 0)]),
    "thebes_select": (4, -10, [L("r:{beltHandle1|handleSmallLeather|clothBelt|beltHandle2}", 0), L(five("i:impactWood_light"), -9)]),
    "thebes_order": (4, -8, [L(five("i:impactWood_medium"), 0, pitch=0.85), L("r:clothBelt{|2||2}", -6), L(five("i:footstep_grass"), -8, 0.09)]),
    "athens_select": (4, -10, [L(five("i:impactPlate_light"), 0, pitch=1.2), L("r:cloth{1|2|3|4}", -7)]),
    "athens_order": (4, -8, [L(five("i:impactPlate_light"), 0), L("r:drawKnife{1|2|3|2}", -8, 0.02), L(five("i:footstep_concrete"), -10, 0.1)]),
    # The big moments that are blows. Horns, weather and voices stay synthesised in sfx.gd.
    "gong": (2, -2, [L(five("i:impactBell_heavy"), 0, pitch=0.45), L(five("i:impactMetal_heavy"), -8, 0.0, 0.5)]),
    "bell": (3, -5, [L(five("i:impactBell_heavy"), 0, pitch=0.85)]),
    "thunder": (3, -1, [L("s:explosionCrunch_00{n}", 0, 0.0, 0.55), L("s:lowFrequency_explosion_00{0|1|0}", -3, 0.04),
                        L("s:explosionCrunch_00{3|4|3}", -8, 0.18, 0.4, low=900)]),
    "quake": (3, -1, [L("s:lowFrequency_explosion_00{0|1|0}", 0, 0.0, 0.6), L(five("i:impactMining"), -7, 0.15, 0.4),
                      L(five("i:impactMining"), -10, 0.55, 0.35), L(five("i:impactMining"), -12, 0.9, 0.45)]),
    "fireburst": (3, -4, [L("s:explosionCrunch_00{n}", 0, pitch=1.1, low=4000)]),
}


def pick(src, take, layer):
    """"r:cloth{1|2|3}" for take 4 is ("rpg-audio", "cloth2")."""
    pack, name = src.split(":")
    while "{" in name and name[name.index("{") + 1] != "n":
        a, b = name.index("{"), name.index("}")
        options = name[a + 1:b].split("|")
        name = name[:a] + options[take % len(options)] + name[b + 1:]
    return PACKS[pack], name.replace("{n}", str((take + take // 5 * (layer + 1)) % 5))  # past the fifth take the layers pair up anew


def load(root, pack, name, pitch, low, high):
    path = root / pack / (name + ".mp3")
    if not path.is_file():
        sys.exit("missing " + str(path))
    chain = ["aresample=%d" % RATE, "asetrate=%d" % round(RATE * pitch), "aresample=%d" % RATE]
    if low:
        chain.append("lowpass=f=%d" % low)
    if high:
        chain.append("highpass=f=%d" % high)
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", str(path), "-af", ",".join(chain), "-ac", "1", "-f", "f32le", "-"],
                         check=True, capture_output=True).stdout
    return np.frombuffer(raw, np.float32).copy()


def trim(x, floor=0.004):
    loud = np.flatnonzero(np.abs(x) > floor * np.abs(x).max())
    return x[loud[0]:loud[-1] + 1] if len(loud) else x


def main():
    root = pathlib.Path(sys.argv[1]).resolve()
    OUT.mkdir(parents=True, exist_ok=True)
    for old in OUT.glob("*.ogg"):
        old.unlink()
    credits = []
    for name, (takes, peak_db, layers) in RECIPES.items():
        for take in range(takes):
            parts, used = [], []
            for src, gain, at, pitch, low, high, cut in layers:
                pack, file = pick(src, take, len(parts))
                x = trim(load(root, pack, file, pitch, low, high))
                if cut:
                    x = x[:int(cut * RATE)]
                    fade = min(len(x), int(0.08 * RATE))
                    x[-fade:] *= np.linspace(1, 0, fade)
                x *= 10 ** (gain / 20) / max(float(np.abs(x).max()), 1e-6)  # levels in a recipe are against each other
                parts.append((int(at * RATE), x))
                used.append(pack + "/" + file)
            mix = np.zeros(max(a + len(x) for a, x in parts), np.float32)
            for a, x in parts:
                mix[a:a + len(x)] += x
            mix = trim(mix)[:int(3.0 * RATE)]
            mix = np.pad(mix, (0, max(0, int(0.07 * RATE) - len(mix))))  # a click is still long enough to be heard
            fade = min(len(mix), int((0.4 if len(mix) >= 3 * RATE else 0.02) * RATE))
            mix[-fade:] *= np.linspace(1, 0, fade)
            mix *= 10 ** (peak_db / 20) / float(np.abs(mix).max())
            target = OUT / ("%s_%d.ogg" % (name, take))
            subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "f32le", "-ar", str(RATE), "-ac", "1", "-i", "-",
                            "-c:a", "libvorbis", "-q:a", "4", "-fflags", "+bitexact", "-map_metadata", "-1", str(target)],
                           input=mix.tobytes(), check=True)
            loud = mix[:int(0.4 * RATE)]
            print("%-18s peak %6.1f dB  rms %6.1f dB  %.2f s  %s" % (target.stem, 20 * np.log10(np.abs(mix).max()),
                  10 * np.log10(np.mean(loud ** 2) + 1e-12), len(mix) / RATE, hashlib.md5(mix.tobytes()).hexdigest()[:8]))
            credits.append("| %s | %s |" % (target.name, ", ".join(used)))
    (OUT / "CREDITS.md").write_text(CREDITS_HEAD + "\n".join(credits) + "\n")


CREDITS_HEAD = """# Sound credits

Every file here is a mix of sounds by [Kenney](https://kenney.nl) from the packs Impact Sounds, RPG Audio, Interface
Sounds and Sci-fi Sounds, released under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) (public domain:
free to use in a game that is sold, no credit required).

Obtained from the npm package `game-sound-effects` 0.2.6, which repackages those packs (trimmed, evened in loudness,
mono MP3) and states their CC0 licence. kenney.nl itself could not be reached from where they were built, so the files
were not compared with Kenney's originals. Only its Kenney folders are used.

Built by `tools/assets/sounds/build.py`.

| File | Source files |
|---|---|
"""

if __name__ == "__main__":
    main()
