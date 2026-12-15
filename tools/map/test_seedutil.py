#!/usr/bin/env python3
"""Known-answer tests for seedutil (python3 -I tools/map/test_seedutil.py)."""
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import seedutil  # noqa: E402


class SeedUtil(unittest.TestCase):
    def test_fnv1a64(self):
        # published FNV-1a 64 test vectors
        self.assertEqual(seedutil.fnv1a64(""), 0xcbf29ce484222325)
        self.assertEqual(seedutil.fnv1a64("a"), 0xaf63dc4c8601ec8c)
        self.assertEqual(seedutil.fnv1a64("foobar"), 0x85944171f73967e8)

    def test_fnv1a64_utf8(self):
        self.assertEqual(seedutil.fnv1a64("\u00e9"), 775207407765167617)  # utf-8 bytes c3 a9

    def test_splitmix64(self):
        # reference splitmix64 stream seeded with 0: first output
        self.assertEqual(seedutil.splitmix64(0), 0xe220a8397b1dcdaf)
        self.assertEqual(seedutil.splitmix64(1), 0x910a2dec89025cc1)
        self.assertLess(seedutil.splitmix64((1 << 64) - 1), 1 << 64)

    def test_monster_seed(self):
        self.assertEqual(seedutil.monster_seed(46, "erymanthian_boar"), "9937320443671997089")
        s = seedutil.monster_seed(46, "x")
        self.assertTrue(s.isdigit() and int(s) < 1 << 64)


if __name__ == "__main__":
    unittest.main()
