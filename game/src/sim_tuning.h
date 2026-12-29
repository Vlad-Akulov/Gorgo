// The fixed numbers of the simulation's moment-to-moment play, shared by the files that make up Sim (sim.cpp,
// units.cpp). What a match may set differently lives in SimConfig instead.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>

#include "gorgo/game/sim.h"

namespace gorgo::game::tuning {
inline constexpr float kBurnSeconds = 3.0f;  // how long a man burns

inline constexpr float kPi = 3.14159265358979f;
inline constexpr float kHeroRadius = 0.5f;
inline constexpr float kHeroSpeed = 12.0f;  // strictly faster than every unit (fastest is the runner at 10.5): a lone hero can always walk away
inline constexpr float kJumpSpeed = 7.5f;
inline constexpr float kGravity = 22.0f;
inline constexpr float kRespawnSeconds = 5.0f;
inline constexpr float kBashTime = 0.18f;
inline constexpr float kBashJumpGrace = 0.158f;  // a jump this soon after a bash still takes its dash (9 ticks; between ticks, so a rounded cooldown agrees)
inline constexpr float kFieldRadius = 5.0f;    // metres: an Athenian priest's slowing field ...
inline constexpr float kFieldS = 6.0f;         // ... how long it lies ...
inline constexpr float kPriestRestS = 9.0f;    // ... how long before he can throw another ...
inline constexpr float kFieldRenewS = 1.5f;    // ... and no second one goes on a spot until the first is this close to gone
inline constexpr float kSlingerCrowded = 7.0f;   // metres: nearer than this a slinger gives ground between stones
inline constexpr float kBackpedal = 0.7f;        // of walking speed while facing the hero
inline constexpr float kDrummerCrowded = 10.0f;  // metres: an idle drummer keeps this far from the hero
inline constexpr float kBallistaMuzzle = 1.0f;  // metres above the ground its bolt leaves from
inline constexpr float kSlingLead = 0.5f;        // of the stone's flight: half of where a running hero will be
inline constexpr float kFanFrom = 4.0f, kFanTo = 25.0f, kFanWidth = 6.0f, kFanPack = 8.0f;  // a pack comes in from the sides
inline constexpr float kWallFrom = 5.0f, kWallTo = 25.0f;  // Shieldwalls this far out form up before closing
inline constexpr float kWallMates = 8.0f, kWallGap = 1.3f, kWallStep = 2.0f;
inline constexpr float kGuardSpeed = 0.6f;    // of walking speed with the shield up: still 7 m/s
inline constexpr float kTowerMuzzle = 6.0f;   // metres above the ground a tower's bolt leaves from
inline constexpr int kTowerOffOneIn = 3;      // this share of a tower's bolts is not aimed at where he is heading,
inline constexpr int kTowerOffLeadPct = 60;   // but at most this far of the way there
inline constexpr float kTowerOpeningGap = 0.6f;  // seconds between the first bolts of two towers
inline constexpr float kBashSpeed = 22.0f;
inline constexpr float kBashReach = 3.0f;
inline constexpr float kBodyGap = 0.55f;    // metres kept between a unit and the Spartan (less than the slack in its reach)
inline constexpr float kBodyShove = 0.2f;   // and how fast, per tick, one that is inside him gives way
// Shieldwall counterplay: the shield stops 45% of a javelin from the front, a bash breaks it for a while
// (full damage and slowed), and a hit in the back does double.
inline constexpr float kShieldBreakTime = 3.0f;
inline constexpr float kSeenLag = 0.15f;  // how far behind Unit::seen trails, in seconds
inline constexpr float kBrokenSpeedFactor = 0.5f;
inline constexpr float kBashKnockback = 3.0f;
inline constexpr float kPlantPeriod = 8.0f;
inline constexpr float kStandardSpacing = 40.0f;
inline constexpr int kMaxStandards = 3;           // with all of them up, only Sparta earns Kleos
inline constexpr int kStandardPrice = 40;          // Drachma, ordered at the counter
inline constexpr float kStandardDeliveryS = 25.0f;  // ordered to landed at the dock
inline constexpr float kStandardHoldS = 6.0f;       // a foe holding its ground this long takes it down
inline constexpr float kStandardReach = 8.0f;       // that ground, and how near the hero must stand to guard it
inline constexpr float kStandardPickup = 3.0f;      // this near a waiting or fallen Standard, the hero takes it up
inline constexpr float kStandardMineM = 14.0f;    // planted this near a mine, it holds the mine (half its silver stops)
inline constexpr float kStandardPostM = 15.0f;    // ... a trade post: every Trader passing pays a toll
inline constexpr float kStandardTownM = 30.0f;    // ... a city's buildings: the town pays tribute
inline constexpr int kStandardMineDrachma = 2;    // to the Spartan each payout from a worked mine
inline constexpr int kStandardTributeDrachma = 3, kStandardTributeEvery = 5;  // each payout; 1 silver every fifth
inline constexpr int kStandardTollDrachma = 5;
inline constexpr float kStandardTollRest = 30.0f;  // one Trader pays no oftener than this
inline constexpr float kStandardFallenS = 90.0f;    // one left lying is lost after this long
inline constexpr int kStandardHp = 500;
inline constexpr float kStandardRadius = 1.0f;
inline constexpr int kToothFieldHp = 500;
inline constexpr float kVillageRadius = 26.0f;   // Theban-side mines are pulled to within this of the start
inline constexpr float kToothFieldRadius = 2.0f;
inline constexpr int kBuildingArmourPct = 50;  // how much of the hero's blows, thrown or swung, a building turns aside
inline constexpr size_t kSowQueueMax = 4;
inline constexpr size_t kMaxPlayers = 8;
inline constexpr float kAggroIdle = 30.0f;
inline constexpr float kAggroAttackMove = 20.0f;
inline constexpr float kLeash = 60.0f;
// A player's fighters and the spot they stand on (docs/features/troop-orders.md): how far from it they will go after
// what they took on unasked, and how far they can be moved off it before they walk back.
inline constexpr float kGuardLeash = 10.0f;     // no order: a short way, then back
inline constexpr float kDefendRadius = 16.0f;   // told to defend: anywhere within this of the spot
inline constexpr float kSpotSlack = 2.0f;
inline constexpr float kJostleSlack = 5.0f;    // ... or this far, if it was only shoved there
// Soldiers ordered out together march at the slowest one's pace.
inline constexpr float kBreakM = 20.0f;        // this near an enemy they were sent at, each charges at its own
inline constexpr float kMarchAhead = 5.0f;     // one this far ahead of the rearmost slows, so they close up
inline constexpr float kMarchDawdle = 0.6f;    // ... to this much of the pace
inline constexpr float kMarchLost = 25.0f;     // one this far behind the middle of them is not waited for
inline constexpr float kWatchFacing = 25.0f;    // one holding turns its front to an enemy this near
inline constexpr float kCitySight = 45.0f;  // how far a city's units and buildings see (GameServerConfig::theban_view_m)
inline constexpr float kBeastNotice = 12.0f;   // a soldier goes for a monster this close on its own
inline constexpr float kBeastDefend = 30.0f;   // ... and this far off for one that is biting Workers or Traders
inline constexpr float kBeastRaidS = 6.0f;     // how long after a bite it still counts
inline constexpr float kFoeClick = 1.2f;      // the same for an enemy unit or the Spartan: he has moved a little since the click was aimed
inline constexpr float kBeastClick = 0.6f;     // how far past its body an order still means the monster
inline constexpr float kBeastChase = 40.0f;    // a soldier who went unasked gives up this far from where they stood
inline constexpr float kBeastSpurnS = 8.0f;    // ... and, still marching, leaves monsters alone this long
// A Move/AttackMove ends when the unit is this close to its goal, or when it has been unable to make
// progress for kStallTime seconds while within kCrowdArrive of it (a crowd fills the destination, so
// the rear units can never get within kArriveRadius), or for kGiveUpTime seconds anywhere else.
inline constexpr float kArriveRadius = 1.5f;
inline constexpr float kCrowdArrive = 10.0f;
inline constexpr float kStallTime = 1.2f;
inline constexpr float kStallWindow = 0.4f;
inline constexpr float kGiveUpTime = 4.0f;
inline constexpr float kBaseBronzePerSecond = 2.0f;   // a trickle: real income comes from workers
inline constexpr int kWorkersPerMine = 3;             // more than this at one mine add nothing
inline constexpr float kMineRadius = 8.0f;        // who is "at" a mine
inline constexpr float kJobPick = 5.0f;           // nothing is built within a metre more than this of a mine
inline constexpr float kWorkRing = 3.5f;          // how far out a Worker stands when sent onto its job
inline constexpr int kTimberStack = 12;            // wood a Workshop can stack
inline constexpr size_t kMaxQueuedJobs = 4;       // what a builder can be given to do after its site
inline constexpr float kBuildWorkReach = 6.0f;    // how close a builder stands to a site
inline constexpr float kBuildCrewMax = 3.0f;      // more builders on a site are quicker (the root of their number), up to this
inline constexpr float kNextSiteM = 15.0f;         // a builder that finishes goes on to an unfinished building this near
inline constexpr float kMineClaimTime = 6.0f;     // Thebans alone at a mine that is nobody's
inline constexpr float kMineRaidTime = 4.0f;      // the hero alone at a Theban mine
inline constexpr int kKleosMineRaid = 3;
inline constexpr int kFieldCost = 90;
inline constexpr float kFieldBuildTime = 10.0f;
inline constexpr float kTowerBuildTime = 90.0f;  // long on purpose: a Spartan who sees it going up has time to come and stop it
inline constexpr size_t kMaxFields = 4;           // tooth fields per Theban player, the two starting ones included
inline constexpr float kFieldReach = 30.0f;       // a new field goes up within this of something already theirs
inline constexpr int kKleosHeroKill = 30;        // first hero death; each later one is worth kKleosHeroKillStep less ...
inline constexpr int kKleosHeroKillStep = 14;
inline constexpr int kKleosHeroKillMin = 4;      // ... down to this, so hunting the hero is not a quick win
// Dying costs him this share of his drachma, goods, pelts and adamantium (rounded up) and these Kleos; more below ground.
inline constexpr int kDeathLossPct = 60, kDeathLossPctBelow = 80;
inline constexpr int kDeathKleos = 20, kDeathKleosBelow = 40;
inline constexpr float kRespawnShield = 3.0f;    // seconds a respawned hero cannot be hurt
inline constexpr size_t kPopCap = 80;            // live plus queued Theban units per player
inline constexpr int kKleosStandardKill = 10;     // to whoever takes one down, any faction
inline constexpr int kKleosToothFieldKill = 15;
inline constexpr float kStandardKleosPeriod = 8.0f;
inline constexpr size_t kMaxCommandUnits = 64;
// Routes worked out in one tick, so that an army ordered at once does not hold the tick up: the rest get theirs in the
// next few. One that has waited kPathWaitS is served whatever the count, so nobody is passed over for good.
inline constexpr int kPathsPerTick = 32;
inline constexpr float kPathWaitS = 0.15f;
inline constexpr size_t kMaxQueuedInputs = 6;
inline constexpr size_t kDrainAbove = 2;      // more waiting than this: apply an extra input now and then
inline constexpr uint64_t kDrainEvery = 6;    // ... on every sixth tick, so at most about 17% faster than real time

inline float yaw_to_radians(uint16_t yaw) { return float(yaw) * (2.0f * kPi / 65536.0f); }
inline Vec2 direction_of(float angle) { return {std::cos(angle), std::sin(angle)}; }
inline float dot(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }

inline constexpr int kPierceMax = 3;  // how many a piercing throw goes through
}  // namespace gorgo::game::tuning
