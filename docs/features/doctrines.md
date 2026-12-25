# Thebes' counter doctrines

In the scarce economy a doctrine is taken at the Theban Library ([library.md](library.md)).

Thebes are the counter faction: the scouts report what the hero is doing, and Thebes answer it with Arms bought from Athens.

| Scouts report | Doctrine (key) | Effect for 60 s |
|---|---|---|
| the hero is picking units off (90+ damage in the last ~45 s) | Phalanx (Z) | hero damage to Theban units is 65% |
| Standards are planted | Sappers (X) | Theban units deal 220% damage to Standards |
| a mine was just raided | Hounds (C) | Theban units move at 130% |
| the Gods cursed the harvest | First Fruits (T) | lifts the curse and holds it off |
| the Merchants mark Thebes up or boycott them | Smugglers (R) | no markup, raised harbour fee or boycott for Thebes |

2 Arms each, then 25 s of rest. Sent as `Command::Type::Trade` with `building` = 1..3 (bridge `{"type":"trade","act":n}`).
Player state: `standards` bits 0-3 merchant discount, 4-6 active doctrine, 7 resting; the threat is `reserved[4]` bits 6-7 plus bit 7 of `reserved[3]`.
Numbers are guesses (`DoctrineConfig`, `athens.h`). Code `game/src/doctrine.cpp`, tests `test_doctrine.cpp`.
Arms come only from an Athenian Workshop, so doctrines make Thebes depend on Athens, and a hero raiding Athens disarms Thebes.

## The hero's last known place

When the hero leaves Theban sight, a red ring marks where he was last seen, with its age (and a "?" on the minimap), for
60 s or until Thebes can see the spot again. It is kept by the client, so a rejoin starts without it; bots do not use it.

## Answering a doctrine

The Spartan is told which doctrine is up (top right, from `MatchState`). A war cry that catches 3 or more Theban units
breaks a Phalanx, Sappers or Hounds: the Arms are lost and the scholars rest as usual. First Fruits and Smugglers are not on
the field and cannot be broken. The Spartan bot cries in any crowd of 3, so it does this without being told.

## What the player sees

- The panel says what the scouts see, which doctrine answers it, its effect and price (2 Arms, 22 silver each at
  Athens), then the seconds left while it holds or while the scholars rest.
- Every Theban unit wears a ring in the doctrine's colour while it holds.
- When it ends, the panel keeps what it achieved until the next one (`Event::Type::DoctrineResult`): Phalanx damage
  turned aside, Sappers extra damage to Standards, Hounds mines still raided, First Fruits seconds of curse lifted.
  Smugglers has no tally.
- Athens has a market line in the same place (what Thebes and the port will pay), and each city has its own selection
  and order sound (drum for Thebes, lyre for Athens).
