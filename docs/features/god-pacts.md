# Pacts: a task for a lasting boon

A pact asks a seat to do something, and pays with a boon that lasts the rest of the match. (These are the Gods' pacts.
The delivery contract between Thebes and Athens is `pacts.md`.)

## How they are offered

- **The oracle** offers one to every seat (Spartan, Thebes, Athens, Merchants) from 45 s in, and another 25 s after the
  last one is done, passed or run out. It costs nothing and there is no penalty. No Gods player is needed.
  In real matches the seats take turns instead, between world events, and a nation's first turns bring its great works
  ([great-works.md](great-works.md)).
- **The Gods** may offer one of their choosing for 30 Devotion, on top of the oracle's. If it is taken and missed, the
  seat is cursed.
- **Enter** takes an offer and **\\** passes. An offer stands 40 s; a taken pact allows 5 minutes (the Brute sacrifice has no time limit).

## What is in one

Every offer is rolled fresh. First the reward, then a task worth about the same number of points (90 to 180 a pact).

| Seat | Rewards (points each, most a seat can hold) | Tasks (points each) |
|---|---|---|
| Spartan | extra javelin or cut (150, 2) · damage (2.4 per %, 75%) · armour (6 per %, 40%) · health (4 per %, 60%) | beast or monster 22 · soldier 12 · beacon put out 150 · Labyrinth treasure 60 (you are dropped in) |
| Thebes | room for people (12, 24) · better sales (3 per %, 60%: port, posts and ships pay more) · soldier health (4 per %, 60%) | second of lit beacon 1 · cargo 10 · Standard razed 120 (only asked while one stands) · person raised 10 |
| Athens | room for people · better sales · soldier health · Workshop speed (2.4 per %, 100%) | person 10 · cargo 5 · Arm forged 14 |
| Merchants | better sales · guard health · caravan and guard speed (4 per %, 60%) | cargo 4 · caravan or guard 20 (no more than there is room for) |

Every side can also draw four tasks from the newer features, and the Spartan a fifth:

| Task | God | Points | Counts when |
|---|---|---|---|
| keep the Palladium (up to 60 s in all) | Athena | 2.5 a second | it is yours: on the Spartan, or enshrined |
| answer the riddle stones | Hera, who sent the Sphinx | 130 | your side lights the third |
| call at old buildings (up to 3) | Hermes | 40 each | a village, watch-tower or fallen temple gives you something |
| win Apollo's blessing | Apollo | 115 | by claiming his shrine, or offering there |
| Spartan only: plant a Standard by a mine | Ares | 150 | planted within 14 m of one |

Apollo's golden arrow (hold R) points the Spartan to each of them; to a mine only once he carries a Standard, and not to
villages, which give an unhurt Spartan nothing. Bot cities go for the riddle, the buildings and the shrine; no bot goes
out of its way for the other two beyond what it does anyway.

**Only what can be done is asked.** Each task has a ceiling that fits in the five minutes (measured with scripted
play: e.g. one Athenian Trader brings about 30 cargo, a Workshop holds 10 Arms). Soldiers are only asked once 12 enemy
soldiers stand, a beacon only while one burns, a Standard only while one is planted.

**What the Gods get:** 10 Devotion whenever any pact is taken; 45 when one of theirs is done (15 for the oracle's); 20
and the curse when one of theirs is missed; their 30 back if it is passed.

Bots take every pact and go after it: the Spartan hunts, raids, puts out beacons or goes below; Thebes send their
Traders on port runs for cargo and mass on one beacon; Merchants buy guards when the pact counts them.
Task prices are set so that 27 points is about a minute's work for each seat, measured in all-bot matches. All prices
are guesses (`kTaskPrices` and `kBoonPrices` in `gods.h`); code
`game/src/god_pacts.cpp`, `client/scripts/deal_popup.gd`.
