"""Tests for the fast fairness search: stdlib unittest, run with `python3 tools/map/test_fairness.py`."""
import math
import os
import random
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_crete  # noqa: E402
import map_fairness  # noqa: E402


class SearchDeterminism(unittest.TestCase):
    def test_jobs_do_not_change_result(self):
        (g1, d1, f1), t1 = gen_crete.search(30, 6, jobs=1)
        (g2, d2, f2), t2 = gen_crete.search(30, 6, jobs=2)
        self.assertEqual(t1, t2)
        self.assertEqual(d1["seed"], d2["seed"])
        self.assertEqual(f1, f2)
        self.assertEqual(bytes(g1.terrain), bytes(g2.terrain))
        self.assertEqual([r["seed"] for r in t1], list(range(30, 36)))


class DijkstraMatchesReference(unittest.TestCase):
    def test_random_grids(self):
        rng = random.Random(7)
        for trial in range(25):
            w, h = rng.randint(3, 14), rng.randint(3, 14)
            cells = [[rng.choice([None, None, 1.0, 1.0, 1.3, 1.6, 3.0]) for _ in range(w)] for _ in range(h)]
            srcs = [(rng.randrange(w), rng.randrange(h)) for _ in range(rng.randint(1, 2))]
            cost = lambda x, y: cells[y][x]
            got = map_fairness.dijkstra(w, h, cost, srcs)
            want = map_fairness.dijkstra_reference(w, h, cost, srcs)
            self.assertEqual(got, want)

    def test_early_exit_targets_are_exact(self):
        rng = random.Random(11)
        w, h = 20, 15
        cells = [[rng.choice([None, 1.0, 1.0, 1.6, 3.0]) for _ in range(w)] for _ in range(h)]
        want = map_fairness.dijkstra_reference(w, h, lambda x, y: cells[y][x], [(0, 0)])
        grid = map_fairness.pad_grid(w, h, cells)
        pw = w + 2
        tg = [(y + 1) * pw + x + 1 for x, y in [(19, 14), (10, 7), (3, 12)]]
        got = map_fairness.dijkstra_flat(w, h, grid, [pw + 1], tg)
        for (x, y), i in zip([(19, 14), (10, 7), (3, 12)], tg):
            self.assertEqual(got[i], want[y][x])


if __name__ == "__main__":
    unittest.main()
