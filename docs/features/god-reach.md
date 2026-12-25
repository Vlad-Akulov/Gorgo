# Who the Gods' powers reach

Every side: the Spartan, Thebes, Athens (with its Traders), the Merchants' caravans, guards and ships, and the beasts.

| Power | What it does to everyone |
|---|---|
| Smite, Earthquake, both Giants' stomps | hurt whoever is in the mark: heroes, units, beasts and buildings; a merchant ship caught in it sinks with its cargo |
| Raise a crag, Loose a river | hurt heroes, units and beasts beside them (buildings are never buried or flooded) |
| Lame foot | slows the hero, every unit and every beast |
| Bad harvest | halves Theban and Athenian income, the Merchants' sales and ships, and the Spartan's Drachma |
| Stillness | no unit is raised, no Grain grown or Arm forged, ships lie becalmed, the war cry does not recharge |
| Market fever | dearer at the Exchange for whoever buys |

**When a Giant may come** (`GodConfig`): only after 10 minutes, only while the leading side is at least 50 Kleos ahead of
the next, one at a time, and not against the same side again within 5 minutes. Its mark is never laid near the town of
a side far behind (below), and it does not trample that side.

**Giant: hunt** is aimed: it goes after whoever stands nearest the mark, and when that one falls, another of the same side.

Merchant ships sail from the water nearest the port, out and back, so the Gods can see them and lead them with a bolt.

**Pacts** (`god-pacts.md`) go to the Spartan, Thebes, Athens and the Merchants. A missed pact of the Gods' falls on that seat
alone: a slowed hero, a halved income or dearer prices.

## Sides far behind

The Gods leave a side alone while it is at least 40 Kleos behind the leader and either last or on less than half the
leader's score (`GodConfig::pity_*`, unplayed guesses). No harmful power hurts, slows or cheats it, map-wide curses
included. No mark is laid over its town, and no crag, river or summoned beast comes within 30 m of its buildings, even
if the leader is standing there. Seal the shrines, a pass, and a missed pact's curse are unchanged. So are the disasters,
the Tremors among them, which hit everyone.

## Left limited on purpose or for now

- **Wake the Minotaur, Turn the Labyrinth, the whispers** act underground, where only the Spartan goes. No surface blow reaches down there.
- **Seal the shrines** matters to the Spartan alone, the only one who claims them.
- **Roaming monsters** (the wandering creatures outside the four beast kinds) cannot be hurt by anything yet, the Gods included.

## The opening

While anyone in either city is alive the followers pray at least 0.6 Devotion a second (`prayers_min_per_s`). In a
full match played as the Gods, the first six minutes were the empty stretch: young cities are a handful of units, and
a power could be afforded only every two minutes or so from them. Past twenty followers nothing changes.
