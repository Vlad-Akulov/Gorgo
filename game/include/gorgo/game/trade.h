// The build-up opening and the neutral trading post (docs/prototype.md, "Seasons, objectives and the shop").
//
// Seasons: the match clock is cut into seasons of `season_seconds`. During the first `buildup_seasons` the Thebes
// player has only Runners and Workers (Shieldwall and Brute are locked until the shop sells their drill, or the build-up
// ends), and the Spartan hero collects Drachma and Kleos from neutral Shrines. Drachma buys hero upgrades at the shop; the
// Thebes player buys unit upgrades (and the drills) there with Bronze by standing a unit at the shop. Every price paid goes
// into the shop's till; from `loot_season` on a Spartan hero at the shop can take the till and close the shop for a while.
//
// Every number here is a guess for the playtest to move (the person said so: HP and prices are tunable later).
#pragma once

#include <cstdint>
#include <vector>

#include "gorgo/game/map.h"
#include "gorgo/game/schema.h"

namespace gorgo::game {

// Beacons (Thebes swarm objective, docs/prototype.md "Beacons"): neutral watch-fires. Four or more Theban fighting units standing
// at one for `light_s` light it (more are quicker); a lit beacon pays the Thebes Bronze and Kleos until the Spartan hero stands at it with no Theban
// unit near for `douse_s`. A swarm has to split to hold them and fight to keep them.
struct BeaconConfig {
    int count = 3;
    float radius = 8.0f;
    int min_units = 4;
    float crew_bonus = 0.25f;         // each fighter past `min_units`, lighting or dousing, adds this much speed
    float crew_max = 2.0f;            // and never faster than this many times
    float light_s = 8.0f;
    float douse_s = 5.0f;
    float kleos_period_s = 20.0f;     // a lit beacon gives the Thebes 1 Kleos per this
    float bronze_per_s = 1.5f;        // and this much Bronze
    int douse_kleos = 2;              // the Spartan's reward for putting one out
    std::vector<Vec2> spots;          // overrides (tests); empty = derived
};
struct Beacon {
    uint32_t id = 0;
    Vec2 pos;
    float light = 0;    // seconds of Theban presence toward lighting
    float douse = 0;    // seconds of lone Spartan presence toward dousing
    float tick = 0;     // toward the next Kleos
    bool lit = false;
};

// How Thebes score besides hunting (docs/features/thebes-scoring.md): steady Kleos for mines they keep men at, once the
// build-up is over, and points for growing: each building finished and unit raised. Points are in halves. A side is paid
// only for having more of a kind than it ever had, so replacing what was lost pays nothing. Every number is a guess.
struct ThebanGoalsConfig {
    float mine_period_s = 60.0f;   // each Theban mine with a Theban unit at it gives 1 Kleos per this
    int mine_from_season = 1;      // from the start; 3 would hold it back until the build-up is over
    // Halves of a Kleos by UnitKind: -, Runner, Shieldwall, Brute (adamantium), Worker, Slinger, Drummer, Trader, then
    // Guard (hired: nothing), Hoplite (Athens'), Ballista (adamantium)
    int unit_halves[11] = {0, 1, 1, 6, 1, 2, 3, 1, 0, 0, 6};
    // Halves by BuildingKind: -, -, Tooth field, Tower, Sawmill, Barracks, Pit, -, -, Tannery, -, Forge, Library, House
    int building_halves[14] = {0, 0, 6, 6, 2, 6, 10, 0, 0, 4, 0, 4, 4, 2};
    int buildings_paid = 3;       // only the first few of a kind, or spare silver would buy the match
};

struct TradeConfig {
    float season_seconds = 180.0f;  // 3 minutes; two of them are the 6-minute build-up
    int buildup_seasons = 2;
    int loot_season = 4;            // the shop can be looted from this season on
    // Shrines: stand within `shrine_radius` for `shrine_capture_s` with no Theban unit nearby, get the reward, wait.
    int shrine_count = 5;
    float shrine_radius = 5.0f;
    float shrine_capture_s = 6.0f;
    float shrine_cooldown_s = 100.0f;
    int shrine_drachma = 30;
    int shrine_kleos = 3;
    int kill_drachma = 2;           // per Theban unit the hero kills
    // Holy places (docs/features/holy-places.md). A city's Trader carries an offering to a shrine; the Spartan claims it.
    // Either way that shrine's god blesses the side for a while.
    float favour_s = 60.0f;
    int offer_wood = 3;             // Thebes
    int offer_grain = 4;            // Athens
    int offer_silver = 6;           // Corinth
    int offer_kleos = 1;
    int ares_pct = 25;              // harder blows on soldiers and the hero
    int athena_pct = 20;            // less harm taken
    float apollo_hp_per_s = 2.0f;   // the side's people and hero mend
    int hermes_pct = 25;            // more for what it sells
    float brand_s = 30.0f;          // the Spartan who puts a watch-fire out: his javelins set alight this long
    int douse_athens_kleos = 2;     // Athens, on top of what anyone gets for putting one out
    int douse_silver = 8;           // Corinth
    float fire_ward_m = 14.0f;      // monsters leave Theban people this close to a lit fire alone
    float gorgon_s = 6.0f;          // the riddle's Gorgon answer
    float all_gods_s = 30.0f;       // ... and its All-the-gods answer
    // The shop.
    float shop_reach = 8.0f;        // metres: a hero, or a Theban unit, this close can trade
    int loot_percent = 60;          // of the till the Spartan takes
    int loot_kleos = 10;
    float shop_closed_s = 90.0f;    // after a loot
    // Upgrade effects per level.
    int hero_hp_per_level = 20;
    int javelin_damage_per_level = 6;
    int javelin_cooldown_cut_pct = 8;  // per level
    int unit_speed_pct_per_level = 5;
    int unit_hp_pct_per_level = 15;
    // The deeper Spartan tree (per level).
    int armor_pct_per_level = 6;       // hero damage taken, except tower bolts (they punch through)
    float regen_per_level = 1.0f;      // hp per second after `regen_delay_s` without being hurt
    float regen_delay_s = 4.0f;
    int bash_pct_per_level = 25;       // bash (ram) damage to units
    int spoils_pct_per_level = 10;     // more Drachma from shrines, beasts, the relic, the riddle and kills
    int respawn_cut_pct_per_level = 15;
    float range_per_level = 6.0f;      // metres of javelin range
    // The merchants' standing: every `standing_spend_per_pct` paid across their counter takes 1% off later prices, up to the cap.
    int standing_spend_per_pct = 40;
    int standing_max_pct = 15;
    // Overrides for tests and maps: where the shrines and the shop stand. Empty = derived from the map.
    std::vector<Vec2> shrine_spots;
    bool has_shop_spot = false;
    // Goods and the port (guesses): beasts drop goods; the Spartan sells them to the shop (worse) or to a Theban
    // Trader (better, the Thebes pay Bronze); a loaded Trader walks to the neutral port and sells for Bronze there.
    int goods_per_beast = 2;
    int goods_cap = 30;              // what a Spartan can carry (5 bits on the wire)
    int shop_goods_drachma = 4;      // per good at the shop
    int trader_goods_drachma = 7;    // per good to a Trader
    int trader_buy_bronze = 6;       // what the Thebes pay for each good they take
    int port_bronze = 12;            // what the port pays Thebes per good
    int trader_cargo_cap = 8;
    float trader_reach = 6.0f;       // how close the hero must be to sell to a Trader
    float port_reach = 4.0f;
    // Trade posts: neutral stalls that grow goods. A Trader (Theban or a merchants' caravan) buys them cheaply there and sells
    // them at the port for more: a route to run, and to raid.
    int post_count = 4;
    int post_stock_cap = 8;
    float post_regen_s = 12.0f;      // seconds per good
    int post_buy_price = 4;          // Bronze (Silver for caravans) per good
    float post_reach = 5.0f;
    int post_sell_drachma = 5;       // the Spartan sells goods at a post (they join its stock, for Traders to buy) ...
    int port_sell_drachma = 6;       // ... or at the dock (they leave the map)
    int post_stock_max = 16;         // how much a post will hold when goods are sold to it
    float spartan_market_reach = 8.0f;
    // Road silver (docs/features/trade-routes.md): a city Trader shuttling between two trade posts, or a post and the Exchange,
    // is paid on arriving from the other end: 1 silver for each whole stretch of this many metres between them.
    float road_post_m = 150.0f;      // post to post: closer pairs than this pay nothing
    float road_exchange_m = 60.0f;   // post to Exchange pays more: it is the road the Spartan crosses
    int road_traders = 3;            // only this many of a city's Traders on such roads are paid, as with workers at a mine
    float caravan_speed_pct = 75;    // a caravan plods: a quarter slower than a city's Trader
    int post_raid_kleos = 1;         // the hero emptying a post of four or more goods
    float post_search_m = 170.0f;    // how far an idle empty Trader will walk to a post (each city has one that near)
    std::vector<Vec2> post_spots;    // overrides (tests); empty = derived from the map
    bool has_port_spot = false;
    Vec2 port_spot;
    Vec2 shop_spot;
    BeaconConfig beacons;
    ThebanGoalsConfig goals;
};

// Item ids travel in Command::building.
enum class Item : uint8_t {
    HeroHp = 1,           // Spartan, Drachma, 3 levels
    JavelinDamage = 2,    // Spartan
    JavelinSpeed = 3,     // Spartan
    ShieldwallDrill = 11, // Thebes, Bronze, 1 level: Shieldwalls before the build-up ends
    BruteDrill = 12,      // Thebes
    ForcedMarch = 13,     // Thebes, 3 levels: unit speed
    BronzePlates = 14,    // Thebes, 3 levels: unit HP (for units sown afterwards)
    // The rest of the Spartan tree (Drachma; a level can be gated to a season, see item_info)
    Armor = 4,            // 4 levels: less damage from everything but towers
    Regen = 5,            // 3: health comes back when not hurt
    BashPower = 6,        // 3: the ram hits harder
    Spoils = 7,           // 3: more Drachma from every source
    Respawn = 8,          // 3: back on the field sooner
    JavelinRange = 9,     // 3: longer throw
};
inline constexpr size_t kItemSlots = 16;
inline constexpr int kMaxItemLevels = 5;

struct ItemInfo {
    Item id;
    Faction buyer;
    int max_level;
    int cost[kMaxItemLevels];         // per level, Drachma for Sparta and Bronze for Thebes (before the standing discount)
    int min_season[kMaxItemLevels];   // the season in which each level goes on sale (later tiers are pricier and come later)
    const char* name;
};
// nullptr for an unknown id.
const ItemInfo* item_info(uint32_t id);

// Whose shrine it is, in the order shrines are laid out, and so which blessing it gives.
enum class Favour : uint8_t { Ares = 0, Athena = 1, Apollo = 2, Hermes = 3, Artemis = 4 };
inline constexpr int kFavours = 5;

struct Shrine {
    uint32_t id = 0;
    Vec2 pos;
    float progress = 0;    // seconds of uncontested presence toward the reward
    float cooldown = 0;    // seconds until it can be taken again (0 = ready)
    Favour god = Favour::Ares;
};

// ---- the old buildings strewn about the map (scenery.cpp) ----
struct SceneryConfig {
    float village_span = 40.0f;   // houses this near a watch-tower are its village
    float door_radius = 5.0f;     // stepping this near a house calls on the village (the house itself is 2.3 m)
    float village_rest_s = 180.0f;
    int village_silver = 10;      // Corinth sell the villagers wares
    float tower_radius = 4.5f;
    float climb_s = 3.0f;
    float view_s = 45.0f;
    float tower_rest_s = 90.0f;
    float view_m = 110.0f;        // what a city sees round a tower it has climbed
    float spartan_view_m = 220.0f;
    int tower_silver = 8;         // Corinth, instead of the view
    float ruin_radius = 6.0f;
    float ruin_rest_s = 240.0f;
    int ruin_drachma = 40;        // Sparta
    int ruin_wood = 10;           // Thebes
    int ruin_silver = 12;         // Athens and Corinth
    float gate_radius = 10.0f;    // between the broken columns at the pass
    // A Labyrinth mouth: a city's or Corinth's unit that waits at it brings something up, unless a Spartan is below.
    float mouth_radius = 4.0f;
    float mouth_wait_s = 6.0f;
    float mouth_rest_s = 180.0f;  // for that mouth, and for that side at any mouth
    int mouth_wood = 8;           // Thebes
    int mouth_silver = 6;         // Athens
    int mouth_corinth = 10;
    int hide_silver = 3;          // a city or Corinth sells the hide of a monster its fighters kill
    int tripod_drachma = 15, tripod_silver = 5;  // from a city's offering tripod: the Spartan, Corinth
    int ore_fence_drachma = 20;                  // the Spartan, for the raw ore off a carrier he kills
    int broker_silver = 1;                       // Corinth, for each pelt sold over their counter
    int gate_cut_pct = 25;        // harm to anyone standing there is cut by this
};

// (3 is the broken gate, which only the client knows as a site. Hide is not a place: it is how a monster's hide is told.)
enum class SiteKind : uint8_t { Village = 0, Tower = 1, Ruin = 2, Mouth = 4, Hide = 5, Tripod = 6, Fence = 7, Collect = 8, Broker = 9 };
inline constexpr uint8_t kNoWatcher = 255;
// A village, watch-tower or fallen temple (not a Labyrinth mouth or anything set down during a match).
inline constexpr bool is_old_building(SiteKind k) { return k == SiteKind::Village || k == SiteKind::Tower || k == SiteKind::Ruin; }
// The value of an Event::Type::SceneryFound: the SiteKind, and what was got above it.
inline constexpr int scenery_value(SiteKind k, int got) { return int(k) | (got << 4); }

struct Site {
    uint32_t id = 0;
    SiteKind kind = SiteKind::Village;
    Vec2 pos;
    std::vector<Vec2> doors;      // a village's houses
    float rest = 0;               // seconds until it has something again
    float climb = 0;              // a tower: seconds someone has been climbing
    float view_left = 0;          // ... and seconds left of the view
    uint8_t watcher = kNoWatcher;    // ... whose it is
    std::vector<uint32_t> on;     // who was there last tick: only stepping in counts
};

struct TradePost {
    uint32_t id = 0;
    Vec2 pos;
    int stock = 0;
    int sold = 0;  // of the stock, what the Spartan sold here: his to sell once, not to help himself to again
    float regen = 0;
};

struct Port {
    uint32_t id = 0;
    Vec2 pos;
    int sold = 0;          // goods sold here so far
    bool exists() const { return id != 0; }
};

struct Shop {
    uint32_t id = 0;
    Vec2 pos;
    int till = 0;          // everything paid in, minus what was looted
    float closed = 0;      // seconds left shut after a loot
    int loots = 0;
    bool exists() const { return id != 0; }
};

}  // namespace gorgo::game
