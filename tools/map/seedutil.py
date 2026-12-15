"""Seed helpers for per-monster seeds in map.json (stdlib only)."""

M64 = (1 << 64) - 1


def fnv1a64(s):
    """FNV-1a 64-bit hash of the UTF-8 bytes of s."""
    h = 0xcbf29ce484222325
    for b in s.encode("utf-8"):
        h = ((h ^ b) * 0x100000001b3) & M64
    return h


def splitmix64(x):
    """Standard splitmix64 output for state x (one step)."""
    x = (x + 0x9e3779b97f4a7c15) & M64
    z = x
    z = ((z ^ (z >> 30)) * 0xbf58476d1ce4e5b9) & M64
    z = ((z ^ (z >> 27)) * 0x94d049bb133111eb) & M64
    return z ^ (z >> 31)


def monster_seed(map_seed, monster_id):
    """Decimal string of splitmix64(map_seed ^ fnv1a64(monster_id))."""
    return str(splitmix64((map_seed & M64) ^ fnv1a64(monster_id)))
