"""Labyrinth generator tests. Run: python3 -m unittest discover tools/labyrinth"""
import json
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check  # noqa: E402
import gen  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
GOLDEN = os.path.join(HERE, "golden.json")
PAIRS = [(1, 0), (1, 1), (42, 0), (42, 5), (123456789, 3), (2**63 + 5, 9)]


def non_block(errs):
    return [e for e in errs if "2x2" not in e]


class Labyrinth(unittest.TestCase):
    def test_structure_and_fairness(self):
        for seed in (1, 2, 99, 2**40 + 7):
            for season in range(4):
                lab = gen.generate(seed, season)
                self.assertEqual(check.check_layout(lab, f"{seed}/{season}"), [])

    def test_no_open_2x2_blocks(self):
        for seed, season in PAIRS[:3]:
            lab = gen.generate(seed, season)
            self.assertEqual([e for e in check.check_layout(lab, f"{seed}/{season}") if "2x2" in e], [])

    def test_deterministic(self):
        for seed, season in PAIRS:
            self.assertEqual(gen.generate(seed, season)["hash"], gen.generate(seed, season)["hash"])

    def test_seasons_and_seeds_differ(self):
        a, b = gen.generate(5, 0), gen.generate(5, 1)
        self.assertGreaterEqual(check.diff_share(a, b), check.MIN_SEASON_DIFF)
        self.assertNotEqual(gen.generate(5, 0)["hash"], gen.generate(6, 0)["hash"])

    def test_shaft_pair_alternates(self):
        opens = [tuple(s["id"] for s in gen.generate(7, k)["shafts"] if s["open"]) for k in range(4)]
        self.assertNotEqual(opens[0], opens[1])
        self.assertEqual(opens[0], opens[2])

    def test_cpp_golden_matches_reference(self):
        """world/labyrinth/fair_golden.txt (checked by the C++ port) must match gen.py."""
        path = os.path.join(HERE, "..", "..", "world", "labyrinth", "fair_golden.txt")
        mask = (1 << 64) - 1
        for line in open(path):
            if not line.strip() or line.startswith("#"):
                continue
            seed, season, want = line.split()
            lab = gen.generate(int(seed), int(season))
            h = 0xcbf29ce484222325
            for b in lab["walls"] + [1 if s["open"] else 0 for s in lab["shafts"]]:
                h = ((h ^ b) * 0x100000001b3) & mask
            self.assertEqual(f"{h:016x}", want, line)

    def test_golden(self):
        with open(GOLDEN) as f:
            golden = json.load(f)
        for row in golden:
            self.assertEqual(gen.generate(row["seed"], row["season"])["hash"], row["hash"],
                             f"layout changed for seed={row['seed']} season={row['season']}; "
                             "regenerate golden.json only on purpose (bump the hash prefix)")


if __name__ == "__main__":
    unittest.main()
