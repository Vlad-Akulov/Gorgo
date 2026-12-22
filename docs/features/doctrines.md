# Thebes' counter doctrines

Thebes are the counter faction: the scouts report what the hero is doing, and Thebes answer it with Arms bought from Athens.

| Scouts report | Doctrine (key) | Effect for 60 s |
|---|---|---|
| the hero is picking units off (90+ damage in the last ~45 s) | Phalanx (Z) | hero damage to Theban units is 65% |
| Standards are planted | Sappers (X) | Theban units deal 220% damage to Standards |
| a mine was just raided | Hounds (C) | Theban units move at 130% |
| the Gods cursed the harvest | Hecatomb (T) | lifts the curse and holds it off |
| the Merchants mark Thebes up or boycott them | Smugglers (R) | no markup, no boycott for Thebes |

2 Arms each, then 25 s of rest. Sent as `Command::Type::Trade` with `building` = 1..3 (bridge `{"type":"trade","act":n}`).
Player state: `standards` bits 0-3 merchant discount, 4-6 active doctrine, 7 resting; the threat is `reserved[4]` bits 6-7 plus bit 7 of `reserved[3]`.
Numbers are guesses (`DoctrineConfig`, `athens.h`). Code `game/src/doctrine.cpp`, tests `test_doctrine.cpp`.
Arms come only from an Athenian Workshop, so doctrines make Thebes depend on Athens, and a hero raiding Athens disarms Thebes.
