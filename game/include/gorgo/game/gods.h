// The Gods: a power the game itself plays (bots.cpp think_gods); no person sits in their seat.
//
// Devotion is their currency. It flows in from Theban followers (every living Theban unit pays a trickle, every new unit a
// lump, every follower that dies takes a lump away) and from the Spartan's deeds (a share of every Drachma a hunt, a
// shrine, the relic or the riddle pays). They spend it on powers that hinder whoever leads. Every number is a guess for the playtest to move.
#pragma once

#include <cstdint>

#include "gorgo/game/map.h"

namespace gorgo::game {

struct GodConfig {
    float start_devotion = 40.0f;
    float devotion_cap = 400.0f;
    float per_follower_per_s = 0.03f;   // each living Theban unit
    float prayers_min_per_s = 0.6f;     // the least any followers pray: young cities are few, and the Gods had nothing to do
    float per_new_follower = 2.0f;
    float per_follower_lost = 4.0f;     // taken away when a Theban unit dies (never below 0)
    int deed_share_pct = 50;            // of the Drachma a Spartan deed pays
    // More ways to earn: the Spartan dying pleases them, and a tithe of every shop sale.
    int hero_death_devotion = 15;
    int tithe_pct = 25;                 // of what either side spends at the shop
    // Lame foot: the Spartan hero is slowed.
    int lame_speed_pct = 55;
    float lame_s = 8.0f;
    // Bad harvest: the Theban Bronze income is cut.
    int harvest_income_pct = 50;
    float harvest_s = 30.0f;
    // Market fever: shop prices rise for both sides.
    int market_price_pct = 50;
    float market_s = 45.0f;
    // Earthquake at a point: units, the hero and buildings in the radius are hurt, units are stunned.
    float quake_radius = 14.0f;
    int quake_unit_damage = 45;
    int quake_hero_damage = 25;
    int quake_building_damage = 80;
    float quake_stun_s = 2.0f;
    float crag_reach = 9.0f;          // a crag bursting up, and a river breaking out, hit whoever is inside the mark (guesses)
    int crag_unit_damage = 40, crag_hero_damage = 25;
    float river_reach = 6.0f, river_stun_s = 2.5f;
    int river_unit_damage = 20, river_hero_damage = 15;
    float lode_s = 120.0f, lode_reach = 3.0f;  // the ore a cleaved pass lays bare
    int lode_drachma = 60, lode_goods = 2, lode_bronze = 120;
    // Summon beast at a point (a hostile extra beast with the same bounty; at most `summon_max` alive).
    int summon_max = 4;
    // Stillness: every tooth field stops raising units.
    float stillness_s = 20.0f;
    // Whisper: mislead. For this long the runner sounds loud to the Minotaur, who hears them from twice as far.
    float lure_s = 8.0f;
    // Rouse the beasts: dead beasts return at once, and for a while every beast notices and chases from twice as far.
    float rouse_s = 30.0f;
    float rouse_aggro_mult = 2.0f;
    // Seal the shrines: every shrine rests for this long (and loses anyone's progress).
    float seal_s = 60.0f;
    // Smite at a point: after the warning the bolt kills every hero and unit in the area. Easy to walk out of, deadly to stand in.
    float smite_radius = 8.0f;
    int smite_hero_damage = 1000;
    int smite_unit_damage = 1000;
    int smite_building_damage = 200;
    float reach = 1.0e9f;               // the Gods can aim anywhere
    // Every power but the whispers is an omen first: the sky gathers and the ground is marked for warn_s
    // seconds before anything happens (docs/features/god-omens.md).
    float warn_s = 2.5f;
    // A side far behind is left alone (docs/features/god-reach.md): behind the leader by at least pity_gap Kleos, and
    // either last or with less than pity_pct of the leader's. No harmful power touches it, and none is aimed near its town.
    int pity_gap = 40;
    int pity_pct = 50;
    float pity_clear_m = 30.0f;       // no crag, river or summoned beast within this of its buildings
    float giant_warn_s = 4.0f;
    // Pacts (docs/features/god-pacts.md): a task for a lasting boon. The oracle offers them to every seat for free; the Gods
    // may offer one of their choosing, which carries a curse if the task is not done in time.
    bool oracle_pacts = true;
    float pact_first_s = 45.0f;         // when the oracle first speaks
    float pact_gap_s = 25.0f;           // after a pact of its ends, lapses or is refused
    float deal_offer_s = 40.0f;         // how long an offer stands before it lapses
    float deal_vow_s = 300.0f;          // time to do the task
    int deal_cost = 30;                 // the Gods' price for offering one (back if it is refused or ignored)
    int deal_taken_devotion = 10;       // to the Gods whenever any pact is accepted
    int deal_kept_devotion = 45;        // ... when one they offered is completed
    int oracle_kept_devotion = 15;      // ... when one of the oracle's is
    int deal_broken_devotion = 20;      // ... when one they offered runs out (and the seat is cursed)
    int deal_kept_kleos = 2;            // to the seat that completes a pact
    float deal_cooldown_s = 15.0f;      // between the Gods' offers
    // The Giant (a late-game power): descends for giant_s seconds, cannot be hurt, and stomps every giant_stomp_s.
    // Crush walks to the aimed point and then on to the nearest Theban units and buildings; Hunt tracks the Spartan.
    float giant_after_s = 600.0f;       // not before this much of the match has passed
    int giant_lead = 50;                // and only against a side this many Kleos ahead of the next
    float giant_again_s = 300.0f;       // the same side is not sent one twice within this
    float giant_s = 30.0f;
    float crush_speed = 7.0f, hunt_speed = 10.5f;  // the hero runs 12: he can outrun a Hunt he sees coming, but not by much
    float giant_stomp_s = 0.6f;
    float giant_radius = 4.5f;
    int giant_unit_damage = 150, giant_building_damage = 100, giant_hero_damage = 60;
    // He is Typhon (typhon.cpp): every attack is gathered in plain sight first. All guesses.
    float typhon_stomp_wind = 0.5f, typhon_brood_wind = 1.2f, typhon_rock_wind = 1.8f, typhon_rock_flight = 1.0f;
    float typhon_brood_every = 7.0f, typhon_rock_every = 9.0f;
    float typhon_reach = 55.0f;         // how far off he throws at his quarry
    int brood_count = 4, brood_max = 8;
    float brood_speed = 15.0f;          // the hero runs 12
    float brood_life_s = 8.0f;
    int brood_hero_damage = 10, brood_unit_damage = 25;
    // Cast below (docs/features/cast-below.md): after a longer warning, everyone in the ring falls into the Labyrinth.
    float cast_warn_s = 4.0f;
    float cast_radius = 6.0f;
    int cast_max = 8;                   // units taken at once, the nearest to the mark first
    float cast_stun_s = 1.5f;           // dazed by the fall
    float cast_lost_s = 8.0f;           // left without orders this long below, a unit looks for the way out
    float cast_minotaur_reach = 3.0f, cast_minotaur_dps = 120.0f;
    // Whispers: a cue (sound and a pointer) heard by the Spartan inside the Labyrinth. Guide points at the nearest goal
    // (an unopened vault or the heart), Mislead at the Minotaur. The cue is the same either way.
    float whisper_s = 3.0f;
    float whisper_distance_m = 12.0f;
};

enum class Power : uint8_t { LameFoot = 1, BadHarvest = 2, MarketFever = 3, Earthquake = 4, Summon = 5, Stillness = 6, RouseBeasts = 7, WakeMinotaur = 8, SealShrines = 10, Smite = 11, GiantCrush = 15, GiantHunt = 16, Guide = 17, Mislead = 18, RaiseCrag = 19, River = 20, Pass = 21, Turn = 22, CastBelow = 23 };

// Pacts ride the Power command: the Gods offer with `building` = kDealOffer + the seat (the order of kPactSeats), any
// other seat answers with kDealAccept or kDealRefuse. They replicate as objective rows of kind 9 (see game_server.cpp).
inline constexpr uint32_t kDealOffer = 101, kDealAccept = 200, kDealRefuse = 201;
inline constexpr Faction kPactSeats[] = {Faction::Sparta, Faction::Thebes, Faction::Athens, Faction::Merchants};
enum class PactTask : uint8_t { Monsters, Soldiers, Douse, Loot, BeaconLit, Cargo, Standards, Raise, ArmsForged, Counter,
                                // The newer features: the Palladium (Athena), the riddle (Hera's Sphinx), the old buildings
                                // (Hermes), Apollo's shrine, and a Standard by a mine (Ares).
                                Relic, Riddle, Visit, Apollo, MineStandard,
                                // Great works (great_works.cpp): never rolled, offered by name on a nation's turn.
                                ShrineWood, Sacrifice, Muster, Tithe, BloodPrice, WallArms, TollSilver, HidePelts,
                                // Quests (quests.cpp): offered like great works, and each with its own way of being done.
                                NightRaid, BoarHunt, Necklace, Lyre, TorchRace, League, ChimeraHunt, Isthmian };
enum class PactBoon : uint8_t { ExtraShot, Damage, Armour, Health, PopRoom, SalesGold, SoldierHealth, ForgeSpeed, March,
                                Builders, SureBolts, Swift, Cyclopes, Titan, Walls, Sisyphus, Nemean,
                                Thunder, Teeth, Bounty, Monopoly,
                                Homecoming, Hunter, HarmoniaGift, AmphionWalls, Firebrands, Tribute, Pegasus, Crown };
// A pact is rolled when it is offered (docs/features/god-pacts.md): a boon worth some points, and a task worth the same.
struct PactTerms {
    PactTask task = PactTask::Monsters;
    int goal = 1;        // of the task's unit: kills, seconds, cargo ...
    PactBoon boon = PactBoon::Damage;
    int amount = 1;      // of the boon's unit: extra shots, people, percent
};
// What one unit of a task is worth to a seat, in points: about what makes 27 points a minute's work, so that a pact of a
// given size takes each seat about as long. From all-bot matches (the Spartan's while it goes after the pact).
struct TaskPrice {
    Faction who;
    PactTask task;
    float points;
    int most;  // never ask for more than this
};
inline constexpr TaskPrice kTaskPrices[] = {
    {Faction::Sparta, PactTask::Monsters, 22, 7},    {Faction::Sparta, PactTask::Soldiers, 12, 25},
    {Faction::Sparta, PactTask::Douse, 150, 2},       {Faction::Sparta, PactTask::Loot, 60, 3},
    {Faction::Sparta, PactTask::Relic, 2.5f, 60},     {Faction::Sparta, PactTask::Riddle, 130, 1},
    {Faction::Sparta, PactTask::Visit, 40, 3},        {Faction::Sparta, PactTask::Apollo, 115, 1},
    {Faction::Sparta, PactTask::MineStandard, 150, 1},
    {Faction::Thebes, PactTask::BeaconLit, 1, 180},  {Faction::Thebes, PactTask::Cargo, 10, 14},
    {Faction::Thebes, PactTask::Standards, 120, 2},  {Faction::Thebes, PactTask::Raise, 10, 18},
    {Faction::Athens, PactTask::Raise, 10, 18},      {Faction::Athens, PactTask::Cargo, 5, 28},
    {Faction::Athens, PactTask::ArmsForged, 14, 10},  {Faction::Merchants, PactTask::Cargo, 4, 35},
    {Faction::Merchants, PactTask::Raise, 2, 40},  // (blades are cheap: a quarter of a city's recruit and less)
    {Faction::Thebes, PactTask::Relic, 2.5f, 60},     {Faction::Thebes, PactTask::Riddle, 130, 1},
    {Faction::Thebes, PactTask::Visit, 40, 3},        {Faction::Thebes, PactTask::Apollo, 115, 1},
    {Faction::Athens, PactTask::Relic, 2.5f, 60},     {Faction::Athens, PactTask::Riddle, 130, 1},
    {Faction::Athens, PactTask::Visit, 40, 3},        {Faction::Athens, PactTask::Apollo, 115, 1},
    {Faction::Merchants, PactTask::Relic, 2.5f, 60},  {Faction::Merchants, PactTask::Riddle, 130, 1},
    {Faction::Merchants, PactTask::Visit, 40, 3},     {Faction::Merchants, PactTask::Apollo, 115, 1},
};
// What one unit of a boon is worth, the most a seat may hold of it over a match, and the step amounts come in.
struct BoonPrice {
    Faction who;
    PactBoon boon;
    float points;
    int most, step;
};
inline constexpr BoonPrice kBoonPrices[] = {
    {Faction::Sparta, PactBoon::ExtraShot, 150, 2, 1},     {Faction::Sparta, PactBoon::Damage, 2.4f, 75, 5},
    {Faction::Sparta, PactBoon::Armour, 6, 40, 5},         {Faction::Sparta, PactBoon::Health, 4, 60, 5},
    {Faction::Thebes, PactBoon::PopRoom, 12, 24, 1},       {Faction::Thebes, PactBoon::SalesGold, 3, 60, 5},   
    {Faction::Thebes, PactBoon::SoldierHealth, 4, 60, 5},  {Faction::Athens, PactBoon::PopRoom, 12, 24, 1},
    {Faction::Athens, PactBoon::SalesGold, 3, 60, 5},       {Faction::Athens, PactBoon::SoldierHealth, 4, 60, 5},
    {Faction::Athens, PactBoon::ForgeSpeed, 2.4f, 100, 5}, {Faction::Merchants, PactBoon::SalesGold, 3, 60, 5},
    {Faction::Merchants, PactBoon::SoldierHealth, 4, 60, 5}, {Faction::Merchants, PactBoon::March, 4, 60, 5},
};
inline constexpr int kPactMinSoldiers = 12;                     // fewer enemy soldiers than this: killing them is not asked
inline constexpr int kPactPointsMin = 90, kPactPointsMax = 180;  // how big a pact comes, in steps of 10

struct PowerInfo {
    Power id;
    int cost;           // Devotion
    float cooldown_s;
    bool targeted;      // needs a point on the map
    const char* name;
    const char* what;
};

// nullptr for an unknown id.
const PowerInfo* power_info(uint32_t id);

}  // namespace gorgo::game
