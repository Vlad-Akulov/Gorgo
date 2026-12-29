// What the simulation keeps: units, heroes, buildings, mines and the seats. Part of sim.h.
#pragma once

#include <utility>
#include <vector>
#include "gorgo/game/sim_types.h"

namespace gorgo::game {

// A hold on a spot (a shrine, a mine, a fire, a Standard, the relic) slips back at half speed once nobody is holding it.
inline float drained(float held, float dt) { return std::max(0.0f, held - 0.5f * dt); }

struct Unit {
    uint32_t id = 0;
    UnitKind kind = UnitKind::Runner;
    uint8_t owner = 0;
    Vec2 pos;
    float heading = 0;
    int hp = 0;
    enum class Order : uint8_t { Idle = 0, Move = 1, AttackMove = 2, Attack = 3 } order = Order::Idle;
    Vec2 goal;                 // where a Move or AttackMove is going
    std::vector<Vec2> path;
    size_t path_index = 0;
    float repath_in = 0;
    float stall = 0;           // seconds spent unable to make progress toward a Move/AttackMove goal
    float stall_clock = 0;     // progress is checked in windows: time since this window began
    Vec2 stall_ref;            // where the unit was when this window began
    uint32_t target = 0;       // while attacking
    uint32_t ordered = 0;      // the enemy the player pointed at: followed past the leash while it can be seen (post: where it was)
    bool resume_attack_move = false;  // go back to the AttackMove in `goal` when the target is gone
    // How a fighter stands when it is not under way (docs/features/troop-orders.md). `anchor` is its spot: what it
    // takes on unasked it may follow only so far from there, and it walks back after.
    enum class Posture : uint8_t { Guard = 0, Hold = 1, Defend = 2 } posture = Posture::Guard;
    Vec2 anchor;
    bool anchored = false;
    bool returning = false;    // walking to its spot, ready to fight on the way
    bool strayed = false;      // it left the spot after an enemy, so it goes right back to it
    uint32_t march = 0;        // the group it was ordered out with (0: alone)
    float march_cap = 0;       // ... and the pace that group holds it to this tick (0: its own)
    bool hunting = false;      // went for a monster unasked: only so far from `post`, the spot it left
    Vec2 post;
    float spurn = 0;           // seconds left ignoring monsters, after giving up on one
    float cooldown = 0;
    float hurt = 0;
    float stun = 0;            // seconds left stunned: no moving, no attacking
    float stone = 0;           // seconds left as stone (Gorgon's gaze)
    bool sick = false;         // Apollo's plague
    bool giant = false;        // one of Corinth's Cyclopes
    bool sown = false;         // came up from Dragon's Teeth: paid nothing for
    bool returned = false;     // cheated death once already (Sisyphus): the next one holds
    float swing = 0;           // drunk: seconds to its next blow at a neighbour
    bool braced = false;       // told to stop while her eye stirred: holds still, then carries on with its order
    float burn = 0, burn_acc = 0;  // seconds of burning left, and damage not yet dealt
    uint8_t burn_owner = 0;
    float chill = 0;           // seconds left slowed to half speed
    Vec2 cold_at{};  // where Boreas' winter last looked: whoever has not moved since freezes
    float shield_broken = 0;   // shieldwall: seconds left with the shield knocked aside by a bash
    // The rush at the Spartan (rush.cpp): a Runner leaps, a Brute charges.
    float rush_cd = 0;         // until it may try again
    float windup = 0;          // gathering itself: the moment to step aside, raise the shield or shoot
    float rush_left = 0;       // seconds of the rush still to run
    Vec2 rush_dir;             // fixed when it sets off
    Vec2 seen;                 // where it was a moment ago: where a player still sees it, so a shot there counts
    bool moving = false;
    int cargo = 0;             // goods a Trader carries
    int timber = 0;            // Theban wood an Athenian Trader carries
    bool grain = false;        // a Theban Trader's cargo is Athenian Grain (it can be eaten)
    bool chariot = false;      // one of Corinth's caravans: fast, and wider to strike
    float loading = 0;         // a chariot standing at an end of its route: seconds before it sets off
    float limp = 0;            // a chariot that was struck: seconds left at half speed
    float toll_rest = 0;       // Trader: seconds before a Standard can take another toll of it
    uint32_t escort = 0;       // the Trader this unit walks with
    bool ore = false;          // a Trader carrying a raw adamantium ore (lost if it dies)
    bool turned_away = false;  // Corinth's caravan waiting out the Megarian Decree (counted once)
    int bar = 0;         // Corinth's finished bars it carries home: heavy, and whoever cuts it down takes them
    float fire = 0;      // the sacred fire it carries: seconds it will burn once in a forge (0: none); it does not burn on the road
    uint32_t job = 0;          // the mine or building a Worker was ordered to work at or to raise
    std::vector<uint32_t> next_jobs;  // queued with Shift while raising a building, taken up one by one as each is done
    uint32_t route[2] = {0, 0};  // a city Trader's ordered route: place ids (Sim::place_kind); 0 = none
    uint8_t kinds[2] = {0, 0};   // ... and what each was, so another can be found if it goes
    uint8_t leg = 0;             // the end it is bound for
    uint8_t blocked = 0;         // walks toward it that got no nearer
    float tried = 0;             // how far off it was at the last one
    uint32_t road_from = 0;      // the end of a paying road it was last at
    uint32_t from = 0;           // where the cargo was bought
    float lost = 0;            // in the Labyrinth: seconds without orders (then it looks for the way out)
    float maul = 0;            // the Minotaur's harm not yet dealt
    bool empty_handed() const { return cargo == 0 && timber == 0 && !ore && !bar && fire <= 0; }  // a cart free for a new job
};
// How wide a unit is to anything that strikes it (it walks and stands at its ordinary kind's width).
inline constexpr float kChariotRadius = 0.9f;  // the horse and car, as drawn
inline float hit_radius(const Unit& u) { return u.giant ? kGiantRadius : u.chariot ? kChariotRadius : stats_of(u.kind).radius; }

// A thrown weapon in flight: it has a position in the air, falls, and hits what it meets.
struct Projectile {
    uint32_t id = 0;
    uint8_t owner = 0;
    WeaponDef weapon;
    Vec2 pos, vel;        // metres, m/s along the ground
    float z = 0, vz = 0;  // height and vertical speed
    int damage = 0;
    int hero_damage = 0;    // ... what it does to the Spartan instead, when that is less (a tower's bolt)
    float from_ground = 0;  // height of the ground it was thrown from: a throw down from a hill hits harder
    bool at_hero = false;   // an enemy's stone or bolt: hits only the Spartan
    uint8_t shot = 0;       // ... and which (kStoneCode, kBoltCode)
    int kleos_pct = 100;    // of the hero-kill reward, for an at_hero shot
    bool armored = true;    // the hero's armour counts against it
    Vec2 from;              // where an enemy threw it: a well-timed shield sends it back there
    float age = 0;
    int pierced = 0;      // targets already passed through (Piercing)
    std::vector<uint32_t> passed;
};

struct Hero {
    bool freezing = false;     // out in Boreas' cold
    float stone = 0;           // seconds left as stone (Gorgon's gaze)
    bool sick = false;         // Apollo's plague
    uint32_t id = 0;
    uint8_t owner = 0;
    Vec2 pos, vel;
    float z = 0, vz = 0;
    float yaw = 0, pitch = 0;
    int hp = 0;
    int rage = 0;
    bool alive = true;
    int speed_pct = 100;  // movement axes are scaled by this (the Argo pocket's turn slows heroes inside it)
    float respawn_in = 0;
    uint8_t spawn_choice = 0;  // while fallen: the SpawnPlace picked, 0 = none
    float shield = 0;  // seconds of respawn protection left: cannot be hurt, units ignore the hero
    float guard_for = 0;  // seconds since the bash button went down, while it stays down
    int deaths = 0;    // this match, for the diminishing reward
    float relic_acc = 0;  // the relic's healing not yet given
    float javelin_cd = 0, bash_cd = 0, dash_left = 0, plant_cd = 0, hurt = 0;
    uint8_t weapon = 0;               // in hand: 0 = javelin, else the WeaponBase of a bought weapon (Player::arsenal)
    bool next_weapon_was_down = false;
    bool bash_held = false;  // see HeroBody
    bool guarding = false;   // shield up: stops shots from the front and halves blows
    float draw = 0;          // seconds the bow has been drawn (the arrow goes when fire is let go)
    int combo = 0;           // sword cuts landed in quick succession
    float combo_left = 0;    // seconds the next cut has to keep the run going
    float since_hurt = 99.0f, regen_acc = 0;  // seconds since the last damage taken; health regained but not yet whole
    HeroInput input;           // the last input applied (held for buttons when none is waiting)
    std::deque<HeroInput> inputs;  // received, not yet applied: one is applied per tick
    uint32_t applied_seq = 0;  // seq of the last input applied to movement
    bool plant_was_down = false;
    bool use_was_down = false;
    bool was_below = false;
    float below_cd = 0;  // seconds until a gate lets him down again
};

struct Building {
    uint32_t id = 0;
    BuildingKind kind = BuildingKind::Standard;
    float held = 0;  // Standard: seconds a foe has held its ground (hp shows what is left)
    uint32_t row = 0;  // Standard: its objective row's id, which every seat is sent
    int paid = 0;      // Standard: payouts made
    Faction faction = Faction::None;
    uint8_t owner = 0;
    Vec2 pos;
    int hp = 0;
    float hurt = 0;
    std::deque<UnitKind> queue;  // tooth field
    float sow_left = 0;
    float kleos_in = 5.0f;       // standard: time until it next earns Kleos
    int heat = 0;                // tower: how fast it has worked itself up to shoot at a hero it keeps seeing
    float build_left = 0;        // tooth field: seconds until it can sow (a new one is raised, not bought finished)
    int stock = 0;               // Athens: Grain on a Farm, Arms in a Workshop
    int input = 0;               // Athens: Grain a Workshop is waiting to work
    int timber = 0;              // Athens: Theban wood a Workshop holds; each batch it uses gives two Arms
    float prod = 0;              // Athens: seconds of work toward the next Grain / Arm
    int ore_thebes = 0, ore_merchants = 0;  // Craftsman: raw ore waiting, by who shares the bar it makes; Forge: ore stored (ore_thebes)
    float fire = 0;                         // Forge: seconds the sacred fire still burns in it
    int bars_merchants = 0;                 // Forge: Corinth's share of what was smelted, waiting for a caravan
    bool rallies = false;         // its new units are ordered to `rally` as they come out
    Vec2 rally;
};

struct Node {
    uint32_t id = 0;
    Vec2 pos;
    Faction side = Faction::None;  // whose half it is in; Theban-side mines start owned by Thebes
    Faction owner = Faction::None; // who is harvesting it now: Thebes, or nobody
    float capture = 0;             // seconds of uncontested presence toward the next change of owner
    bool ore = false;              // a raw adamantium ore dug up here, waiting for a Theban Trader
};

// Where the Spartan's next Standard is: ordered at the counter, landed at the dock, carried, or dropped where he fell.
enum class Banner : uint8_t { None = 0, Coming = 1, Waiting = 2, Carried = 3, Fallen = 4 };

// What a planted Standard holds, by where it stands (docs/features/standards.md).
enum class Claim : uint8_t { None = 0, Mine = 1, Post = 2, Town = 3 };

struct Player {
    Banner banner = Banner::None;
    Vec2 banner_at;          // where it waits or lies
    float banner_left = 0;   // Coming: seconds to the dock; Fallen: seconds before it is lost
    float banner_held = 0;   // Fallen: how long a foe has stood over it
    uint32_t banner_id = 0;  // its row id on the wire
    uint8_t index = 0;
    Faction faction = Faction::None;
    std::string name;
    bool bot = false;
    double bronze = 0;
    double wood = 0;                    // tiered economy: Sawmill workers cut it, buildings cost it
    double devotion = 0;                // the Gods' purse (gods.h)
    double spent = 0;                   // paid across the merchants' counter: earns the standing discount
    int goods = 0;                      // monster materials the Spartan carries
    int arms = 0;                       // Thebes: Arms bought from Athens (they stand in for wood)
    uint8_t doctrine = 0;               // Thebes: the active counter doctrine (1 Phalanx, 2 Sappers, 3 Hounds), 0 none
    float doctrine_left = 0, doctrine_cd = 0;
    ArmsPolicy arms_policy = ArmsPolicy::Fair;  // Athens: what it asks of Thebes for an Arm
    float arms_policy_cd = 0;
    float offering_cd = 0;              // a city: seconds until Delphi will take another offering
    float delve_cd = 0;                 // seconds until a Labyrinth mouth gives this side anything again
    bool market_first = false;          // Athens: Grain goes to the port, not the Workshop
    bool wants_rations = false;         // Thebes: Traders bring Athenian Grain home instead of selling it
    float fed_left = 0;                 // Thebes: seconds the army stays fed
    float ration_acc = 0;
    float porter_acc = 0;               // Athens: toward the next load of the Public Porters
    float doctrine_tally = 0;           // what the doctrine in force has achieved (Event::Type::DoctrineResult)
    float favour[kFavours] = {};        // seconds left of each god's blessing (holy.cpp)
    float mend_acc = 0;                 // Apollo's mending, in part points of health
    float brand = 0;                    // the Spartan: seconds his javelins still set alight
    int pelts = 0;                      // the Spartan: skins he carries. A city: skins waiting for its Tannery
    int gear = 0;                       // a city: pelts its Tannery has worked into gear for its spearmen (tannery.h)
    float tan = 0;                      // seconds worked on the next one
    // Labyrinth Kleos on his back, by what it was for (docs/features/labyrinth-prizes.md): paid at his camp, lost with him.
    std::vector<std::pair<const char*, int>> prizes;
    uint8_t prize_fate = 0;             // the last of them: 0 none yet, 1 brought home, 2 lost
    int adamant = 0;                    // bars: carried by the Spartan, or held by a city for its heaviest troops
    std::array<Stance, kStanceSlots> toward{};  // toward each faction (relations.cpp)
    uint16_t by_blow = 0;                         // ... and which of those are enemies only because they struck first
    uint8_t timber_refused = 0;                 // Thebes: who may not buy at their Sawmills (bit 0 Athens, bit 1 Corinth)
    float wronged = 0;                  // seconds left of a grievance against a friend who hit it
    float struck = 0;  // Merchants: seconds the guards go on defending the counter after a Spartan struck something of theirs
    float delve = 0;                    // a bot Spartan's time spent delving at a mouth of the Labyrinth (tannery.h)
    double drachma = 0;                 // Spartan money (shrines, kills), spent at the shop
    uint8_t upgrades[kItemSlots] = {};  // levels bought, indexed by Item
    std::array<uint8_t, kWeaponBases> arsenal{};  // bought weapons, one of each kind: its WeaponEffect, 0 = not owned
    uint8_t rerolls = 0;                // how often the Spartan has had the shop's offers replaced
    bool owns(const WeaponDef& w) const { return arsenal[size_t(w.base)] == uint8_t(w.effect) && w.effect != WeaponEffect::None; }
    uint32_t hero = 0;  // Spartan players
    uint32_t entity = 0;  // id of the player's private state entity
    int standards = 0;
};

}  // namespace gorgo::game
