# Pacts: a task for a lasting boon

A pact asks a seat to do something, and pays with a boon that lasts the rest of the match. (These are the Gods' pacts.
The delivery contract between Thebes and Athens is `pacts.md`.)

## How they are offered

- **The oracle** offers one to every seat (Spartan, Thebes, Athens, Merchants) from 45 s in, and another 25 s after the
  last one is done, passed or run out. It costs nothing and there is no penalty. No Gods player is needed.
- **The Gods** may offer one of their choosing for 30 Devotion, on top of the oracle's. If it is taken and missed, the
  seat is cursed.
- **Enter** takes an offer and **\\** passes. An offer stands 40 s; a taken pact allows 5 minutes.

| Seat | Pact | Task | Boon |
|---|---|---|---|
| Spartan | Artemis' Hunt | Slay 10 beasts or monsters | A second javelin or arrow beside every shot; a blade cuts a second time at half strength |
| Spartan | Ares' Wrath | Slay 15 soldiers | 50% more damage |
| Spartan | Athena's Aegis | Put out 2 beacons | 20% less damage taken |
| Spartan | Minos' Descent | Take 2 Labyrinth treasures (dropped in at once) | 30% more health |
| Thebes | Hestia's Flame | Keep a beacon lit 60 s | +10 population |
| Thebes, Athens, Merchants | Hermes' Road | Deliver cargo: Thebes 20, Athens 40, Merchants 30 | What the Spartan sells you pays back 1.5x its price |
| Thebes | Ares' Banner | Raze a Standard | Soldiers +30% health |
| Athens | Athena's Olive | Raise 12 people | +10 population |
| Athens | Hephaestus' Forge | Forge 16 Arms | Workshops 50% faster |
| Merchants | Poseidon's Tide | Earn 150 silver from the counter cut | Caravans and guards 30% faster |
| Merchants | Zeus Xenios | Take on 4 caravans or guards | Guards +30% health |

**What the Gods get:** 10 Devotion whenever any pact is taken; 45 when one of theirs is done (15 for the oracle's); 20
and the curse when one of theirs is missed; their 30 back if it is passed.

Bots take every pact but the Descent. All numbers are guesses (`GodConfig`, `kDeals` in `gods.h`); code
`game/src/god_pacts.cpp`, `client/scripts/deal_popup.gd`.
