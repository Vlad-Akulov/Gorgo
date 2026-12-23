// The Gods: a third seat that wants the match to drag on (docs/prototype.md, "The Gods").
//
// Devotion is their currency. It flows in from Theban followers (every living Theban unit pays a trickle, every new unit a
// lump, every follower that dies takes a lump away) and from the Spartan's deeds (a share of every Drachma a hunt, a
// shrine, the relic or the riddle pays). They spend it on powers that hinder both sides. If the clock runs out before either
// side reaches the Kleos goal, the Gods win. Every number is a guess for the playtest to move.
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
    // Plague: every Theban unit loses this share of its maximum health.
    int plague_pct = 25;
    // Seal the shrines: every shrine rests for this long (and loses anyone's progress).
    float seal_s = 60.0f;
    // Smite at a point: after the warning the bolt kills every hero and unit in the area. Easy to walk out of, deadly to stand in.
    float smite_radius = 8.0f;
    int smite_hero_damage = 1000;
    int smite_unit_damage = 1000;
    int smite_building_damage = 200;
    // Daimons: divine units. Sent to a point, one stands there and blesses (heals) the most wounded unit or hero in reach, Theban
    // or Spartan, whichever the Gods placed it beside. Each blessing spends aura; a spent Daimon walks to the nearest shrine to
    // restore it, then returns to its post. A blessing pays a little Devotion; a Daimon slain costs some. Sending again when
    // `daimon_max` stand moves the one that has been there longest.
    int daimon_max = 3;
    int daimon_hp = 300;                // tougher than a Theban runner many times over: it takes a pack to bring one down
    float daimon_speed = 9.5f;          // and nearly as quick as the hero (12), so a hunted one can run
    float daimon_flee_s = 3.0f;         // after a hit it runs from whoever is near for this long
    float bless_radius = 10.0f;
    float bless_period_s = 3.0f;
    int bless_heal_pct = 25;            // of the target's maximum health
    float aura_max = 100.0f;
    float bless_aura_cost = 25.0f;
    float aura_seek_below = 25.0f;      // go to a shrine when the aura falls under this
    float aura_full_at = 90.0f;         // and head back at this
    float shrine_aura_per_s = 14.0f;    // restored within `shrine_reach` of a shrine
    float shrine_reach = 4.0f;
    int bless_devotion = 2;
    int daimon_lost_devotion = 10;
    float reach = 1.0e9f;               // the Gods can aim anywhere
    // Every power but the Daimon and the whispers is an omen first: the sky gathers and the ground is marked for warn_s
    // seconds before anything happens (docs/features/god-omens.md).
    float warn_s = 2.5f;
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
    // The boons.
    int pact_damage_pct = 50;           // Ares' Wrath: javelins hit harder
    int descent_hp_pct = 30;            // Minos' Descent: the hero's health
    int pact_armour_pct = 20;           // Athena's Aegis: damage the hero shrugs off
    int pact_pop = 10;                  // room for more people
    int pact_sales_pct = 150;           // gold a buyer makes from what the Spartan sells it, percent of what it paid
    int pact_soldier_hp_pct = 30;       // Ares' Banner
    int pact_forge_pct = 150;           // Hephaestus' Forge: Workshop speed
    int pact_march_pct = 130;           // Poseidon's Tide: caravan and guard speed
    // The Giant (a late-game power): descends for giant_s seconds, cannot be hurt, and stomps every giant_stomp_s.
    // Crush walks to the aimed point and then on to the nearest Theban units and buildings; Hunt tracks the Spartan.
    float giant_after_s = 360.0f;       // not before this much of the match has passed
    float giant_s = 30.0f;
    float crush_speed = 7.0f, hunt_speed = 10.5f;  // the hero runs 12: he can outrun a Hunt he sees coming, but not by much
    float giant_stomp_s = 0.6f;
    float giant_radius = 4.5f;
    int giant_unit_damage = 150, giant_building_damage = 100, giant_hero_damage = 60;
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

enum class Power : uint8_t { LameFoot = 1, BadHarvest = 2, MarketFever = 3, Earthquake = 4, Summon = 5, Stillness = 6, RouseBeasts = 7, WakeMinotaur = 8, Plague = 9, SealShrines = 10, Smite = 11, Daimon = 12, GiantCrush = 15, GiantHunt = 16, Guide = 17, Mislead = 18, RaiseCrag = 19, River = 20, Pass = 21, Turn = 22, CastBelow = 23 };

// Pacts ride the Power command: the Gods offer with `building` = a DealId, any other seat answers with kDealAccept or
// kDealRefuse. They replicate as objective rows of kind 9 (see schema.h).
enum class DealId : uint8_t {
    ArtemisHunt = 101, AresWrath = 102, AthenasAegis = 103, MinosDescent = 104,
    HestiasFlame = 105, ThebanRoad = 106, AresBanner = 107,
    AthenasOlive = 108, AthenianRoad = 109, HephaestusForge = 110,
    MerchantRoad = 111, PoseidonsTide = 112, ZeusXenios = 113,
};
inline constexpr uint32_t kDealAccept = 200, kDealRefuse = 201;
enum class PactTask : uint8_t { Monsters, Soldiers, Douse, Loot, BeaconLit, Cargo, Standards, Raise, ArmsForged, Counter };
enum class PactBoon : uint8_t { ExtraShot, Damage, Armour, Health, PopRoom, SalesGold, SoldierHealth, ForgeSpeed, March };
struct DealInfo {
    DealId id;
    Faction target;  // whose seat it is offered to
    const char* name;
    PactTask task;
    int goal;        // of the task's unit: kills, seconds, cargo ...
    PactBoon boon;
};
// Goals are guesses (client/scripts/pacts.gd says the same in words).
inline constexpr DealInfo kDeals[] = {
    {DealId::ArtemisHunt, Faction::Sparta, "Artemis' Hunt", PactTask::Monsters, 10, PactBoon::ExtraShot},
    {DealId::AresWrath, Faction::Sparta, "Ares' Wrath", PactTask::Soldiers, 15, PactBoon::Damage},
    {DealId::AthenasAegis, Faction::Sparta, "Athena's Aegis", PactTask::Douse, 2, PactBoon::Armour},
    {DealId::MinosDescent, Faction::Sparta, "Minos' Descent", PactTask::Loot, 2, PactBoon::Health},
    {DealId::HestiasFlame, Faction::Thebes, "Hestia's Flame", PactTask::BeaconLit, 60, PactBoon::PopRoom},
    {DealId::ThebanRoad, Faction::Thebes, "Hermes' Road", PactTask::Cargo, 20, PactBoon::SalesGold},
    {DealId::AresBanner, Faction::Thebes, "Ares' Banner", PactTask::Standards, 1, PactBoon::SoldierHealth},
    {DealId::AthenasOlive, Faction::Athens, "Athena's Olive", PactTask::Raise, 12, PactBoon::PopRoom},
    {DealId::AthenianRoad, Faction::Athens, "Hermes' Road", PactTask::Cargo, 40, PactBoon::SalesGold},
    {DealId::HephaestusForge, Faction::Athens, "Hephaestus' Forge", PactTask::ArmsForged, 16, PactBoon::ForgeSpeed},
    {DealId::MerchantRoad, Faction::Merchants, "Hermes' Road", PactTask::Cargo, 30, PactBoon::SalesGold},
    {DealId::PoseidonsTide, Faction::Merchants, "Poseidon's Tide", PactTask::Counter, 150, PactBoon::March},
    {DealId::ZeusXenios, Faction::Merchants, "Zeus Xenios", PactTask::Raise, 4, PactBoon::SoldierHealth},
};
inline const DealInfo* deal_info(uint32_t id) {
    for (const DealInfo& d : kDeals)
        if (uint32_t(d.id) == id) return &d;
    return nullptr;
}

// A divine unit (see GodConfig, Daimons). Replicated as an objective row of kind 5.
struct Divine {
    uint32_t id = 0;
    Vec2 pos, post;
    int hp = 0;
    float aura = 100.0f;
    float bless_cd = 0;
    float flash = 0;      // seconds left of the blessing glow
    float age = 0;
    bool restoring = false;  // walking to or standing at a shrine
    uint8_t mask = 7;        // whom it blesses: bit0 Theban units, bit1 the Spartan hero, bit2 the Merchants' caravans (Daimon orders, power ids 13 and 14)
    float hurt = 0;          // seconds left of running away
    Vec2 away;              // the direction it flees
};
inline constexpr uint32_t kDaimonMove = 13, kDaimonHeal = 14;  // orders to one Daimon: Command::units = {its id}; move: target = the new post; heal: target.x = the mask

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
