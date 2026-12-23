#include "gorgo/game/sim.h"

#include <algorithm>
#include <cmath>

namespace gorgo::game {

namespace {

constexpr float kPi = 3.14159265358979f;
constexpr float kHeroRadius = 0.5f;
constexpr float kHeroSpeed = 12.0f;  // strictly faster than every unit (fastest is the runner at 10.5): a lone hero can always walk away
constexpr float kJumpSpeed = 7.5f;
constexpr float kGravity = 22.0f;
constexpr float kRespawnSeconds = 5.0f;
constexpr float kBashTime = 0.18f;
constexpr float kSlingerCrowded = 7.0f;   // metres: nearer than this a slinger gives ground between stones
constexpr float kBackpedal = 0.7f;        // of walking speed while facing the hero
constexpr float kDrummerCrowded = 10.0f;  // metres: an idle drummer keeps this far from the hero
constexpr float kSlingLead = 0.5f;        // of the stone's flight: half of where a running hero will be
constexpr float kFanFrom = 4.0f, kFanTo = 25.0f, kFanWidth = 6.0f, kFanPack = 8.0f;  // a pack comes in from the sides
constexpr float kWallFrom = 5.0f, kWallTo = 25.0f;  // Shieldwalls this far out form up before closing
constexpr float kWallMates = 8.0f, kWallGap = 1.3f, kWallStep = 2.0f;
constexpr float kGuardSpeed = 0.6f;    // of walking speed with the shield up: still 7 m/s
constexpr float kTowerMuzzle = 6.0f;   // metres above the ground a tower's bolt leaves from
constexpr float kBashSpeed = 22.0f;
constexpr float kBashReach = 3.0f;
constexpr float kBodyGap = 0.15f;    // metres kept between a unit and the Spartan (less than the slack in its reach)
constexpr float kBodyShove = 0.2f;   // and how fast, per tick, one that is inside him gives way
// Shieldwall counterplay: the shield stops 45% of a javelin from the front, a bash breaks it for a while
// (full damage and slowed), and a hit in the back does double.
constexpr float kShieldBreakTime = 3.0f;
constexpr float kSeenLag = 0.15f;  // how far behind Unit::seen trails, in seconds
constexpr float kBrokenSpeedFactor = 0.5f;
constexpr float kBashKnockback = 3.0f;
constexpr float kPlantPeriod = 8.0f;
constexpr float kStandardSpacing = 20.0f;
constexpr int kMaxStandards = 2;
constexpr int kStandardHp = 500;
constexpr float kStandardRadius = 1.0f;
constexpr int kToothFieldHp = 500;
constexpr float kVillageRadius = 26.0f;   // Theban-side mines are pulled to within this of the start
constexpr int kTowerHp = 600;             // the village tower: a hero has to bring it down with javelins
constexpr float kTowerRange = 42.0f;      // metres; needs a clear line to the hero
constexpr float kTowerPeriod = 0.9f;      // seconds between shots
constexpr int kTowerDamage = 40;          // a hero has 100 hp: three shots, about 2 seconds, and he is dead
constexpr int kTowerDamageEarly = 100;    // in the build-up window a single bolt kills
constexpr float kTowerEarlySeconds = 240.0f;
constexpr float kToothFieldRadius = 2.0f;
constexpr size_t kSowQueueMax = 4;
constexpr size_t kMaxPlayers = 8;
constexpr float kAggroIdle = 30.0f;
constexpr float kAggroAttackMove = 20.0f;
constexpr float kLeash = 60.0f;
// A Move/AttackMove ends when the unit is this close to its goal, or when it has been unable to make
// progress for kStallTime seconds while within kCrowdArrive of it (a crowd fills the destination, so
// the rear units can never get within kArriveRadius), or for kGiveUpTime seconds anywhere else.
constexpr float kArriveRadius = 1.5f;
constexpr float kCrowdArrive = 10.0f;
constexpr float kStallTime = 1.2f;
constexpr float kStallWindow = 0.4f;
constexpr float kGiveUpTime = 4.0f;
constexpr float kBaseBronzePerSecond = 2.0f;   // a trickle: real income comes from workers
constexpr int kWorkersPerMine = 3;             // more than this at one mine add nothing
constexpr float kMineRadius = 8.0f;        // who is "at" a mine
constexpr float kMineClaimTime = 6.0f;     // Thebans alone at a mine that is nobody's
constexpr float kMineRaidTime = 4.0f;      // the hero alone at a Theban mine
constexpr int kKleosMineRaid = 3;
constexpr int kFieldCost = 90;
constexpr float kFieldBuildTime = 10.0f;
constexpr size_t kMaxFields = 4;           // tooth fields per Theban player, the two starting ones included
constexpr float kFieldReach = 30.0f;       // a new field goes up within this of something already theirs
constexpr int kKleosHeroKill = 40;        // first hero death; each later one is worth kKleosHeroKillStep less ...
constexpr int kKleosHeroKillStep = 14;
constexpr int kKleosHeroKillMin = 4;      // ... down to this, so hunting the hero is not a quick win
constexpr float kRespawnShield = 3.0f;    // seconds a respawned hero cannot be hurt
constexpr size_t kPopCap = 80;            // live plus queued Theban units per player
constexpr int kKleosStandardKill = 50;
constexpr int kKleosToothFieldKill = 15;
constexpr float kStandardKleosPeriod = 5.0f;
constexpr size_t kMaxCommandUnits = 64;
constexpr size_t kMaxQueuedInputs = 6;
constexpr size_t kDrainAbove = 2;      // more waiting than this: apply an extra input now and then
constexpr uint64_t kDrainEvery = 6;    // ... on every sixth tick, so at most about 17% faster than real time

const UnitStats kStats[] = {
    {},                                                // index 0 unused
    {40, 10.5f, 0.4f, 10, 0.45f, 0.5f, 15, 1.5f, 1},     // runner: fast and fragile
    {200, 4.5f, 0.55f, 12, 0.9f, 0.6f, 30, 3.0f, 1},   // shieldwall: hold ground
    {400, 3.5f, 0.8f, 30, 1.4f, 0.8f, 60, 5.0f, 2},    // brute: slow anchor
    {40, 5.5f, 0.4f, 0, 1.0f, 0.5f, 12, 1.5f, 1},      // worker: mines Bronze, cannot fight
    {30, 7.5f, 0.4f, 11, 1.6f, 15.0f, 40, 2.5f, 2},    // slinger: fragile, hits from 15 m (needs a clear line)
    {80, 5.0f, 0.5f, 0, 1.0f, 0.5f, 70, 4.0f, 3},      // drummer: no attack, its beat speeds and strengthens the units near it
    {60, 5.5f, 0.45f, 0, 1.0f, 0.5f, 25, 3.0f, 2},     // trader: buys goods from the Spartan and carries them to the port
    {600, 9.0f, 0.6f, 35, 0.8f, 0.8f, 70, 3.0f, 3},    // guard: the Merchants' hired blade. Tough and hits hard, quick but slower than a hero (12 m/s)
    {320, 6.5f, 0.5f, 18, 1.0f, 0.7f, 70, 4.5f, 2},    // hoplite: Athens' citizen soldier, solid and quick enough to chase; costs an Arm as well as Bronze
};

float yaw_to_radians(uint16_t yaw) { return float(yaw) * (2.0f * kPi / 65536.0f); }
Vec2 direction_of(float angle) { return {std::cos(angle), std::sin(angle)}; }
float dot(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }

}  // namespace

HeroStep hero_step_in(const GameMap& surface, const GameMap* maze, HeroBody& b, const HeroInput& in, float dt) {
    if (maze && in_maze(b.pos)) {
        b.pos.x -= kMazeWorldX;
        const HeroStep r = hero_step(*maze, b, in, dt);
        b.pos.x += kMazeWorldX;
        return r;
    }
    return hero_step(surface, b, in, dt);
}

Vec2 unstick_hero(const GameMap& surface, const GameMap* maze, Vec2 pos) {
    const bool below = maze && in_maze(pos);
    const GameMap& m = below ? *maze : surface;
    const float shift = below ? kMazeWorldX : 0.0f;
    auto open = [&](Vec2 p) {  // the four corners are enough: the hero is narrower than a tile
        for (float dx : {-kHeroRadius, kHeroRadius})
            for (float dy : {-kHeroRadius, kHeroRadius})
                if (!m.walkable_tile(m.tile_of(p.x - shift + dx), m.tile_of(p.y + dy))) return false;
        return true;
    };
    if (open(pos)) return pos;
    for (float dy : {0.0f, -0.006f, 0.006f})
        for (float dx : {0.0f, -0.006f, 0.006f})
            if (open({pos.x + dx, pos.y + dy})) return {pos.x + dx, pos.y + dy};
    return pos;
}

HeroStep hero_step(const GameMap& map, HeroBody& b, const HeroInput& in, float dt) {
    HeroStep out;
    b.bash_cd = std::max(0.0f, b.bash_cd - dt);
    const float yaw = yaw_to_radians(in.yaw);
    const Vec2 forward = direction_of(yaw);
    const Vec2 right{-forward.y, forward.x};
    Vec2 wish = forward * (float(std::max<int>(in.move_y, -127)) / 127.0f) + right * (float(std::max<int>(in.move_x, -127)) / 127.0f);
    if (length(wish) > 1.0f) wish = normalized(wish);
    Vec2 vel = wish * kHeroSpeed;
    if (b.dash_left > 0) {
        b.dash_left -= dt;
        vel = forward * kBashSpeed;
    } else if (in.buttons & kBtnBash) {
        vel = vel * kGuardSpeed;  // behind a raised shield
    }
    // z is the height above sea level: the hero stands on the ground, which rises and falls under hills.
    const bool grounded = b.z <= map.ground_height(b.pos) + 0.05f && b.vz <= 0.0f;
    if (grounded && (in.buttons & kBtnJump)) b.vz = kJumpSpeed;
    b.pos = map.move_and_slide(b.pos, vel * dt, kHeroRadius);
    const float ground = map.ground_height(b.pos);
    if (grounded && b.vz <= 0) {
        b.z = ground, b.vz = 0;  // walking: follow the slope
    } else {
        b.vz -= kGravity * dt;
        b.z += b.vz * dt;
        if (b.z <= ground) b.z = ground, b.vz = 0;
    }
    const bool bash_down = (in.buttons & kBtnBash) != 0;
    if (bash_down && !b.bash_held && b.bash_cd <= 0) {
        b.bash_cd = kBashPeriod;
        b.dash_left = kBashTime;
        out.bash_started = true;
    }
    b.bash_held = bash_down;
    out.vel = vel;
    return out;
}

const UnitStats& stats_of(UnitKind kind) { return kStats[size_t(kind)]; }

Sim::Sim(std::shared_ptr<const GameMap> map, const SimConfig& config) : map_(std::make_shared<GameMap>(*map)), config_(config) {
    pact_.left = config_.pact.first_s;
    if (config_.economy.scarce) apply_scarce(config_);
    seconds_left_ = config_.match_seconds;
    match_entity_ = new_id();
    const Vec2 sparta = map_->start("sparta"), thebes = map_->start("thebes");
    for (const Feature* f : map_->features_of("bronze_mine")) {
        Node n;
        n.id = new_id();
        n.pos = map_->tile_center(f->tx, f->ty);
        n.side = distance(n.pos, thebes) <= distance(n.pos, sparta) ? Faction::Thebes : Faction::Sparta;
        // The Theban mines sit close to the village, so the towers cover them and workers stay safe.
        if (n.side == Faction::Thebes && distance(n.pos, thebes) > kVillageRadius)
            n.pos = map_->nearest_walkable(thebes + normalized(n.pos - thebes) * kVillageRadius);
        n.owner = n.side == Faction::Thebes ? Faction::Thebes : Faction::None;
        nodes_[n.id] = n;
    }
    init_trade();
    init_objectives();
    world_rng_ = 0x9E3779B97F4A7C15ull ^ (uint64_t(config_.weapon_seed) * 0xBF58476D1CE4E5B9ull);
    next_world_event_ = config_.world_events.first_s;
}

uint8_t Sim::add_player(Faction faction, const std::string& name, bool bot) {
    if (players_.size() >= kMaxPlayers || (faction != Faction::Sparta && faction != Faction::Thebes && faction != Faction::Gods && faction != Faction::Merchants && faction != Faction::Athens)) return 255;
    if (faction != Faction::Gods && faction != Faction::Merchants && faction != Faction::Athens && !map_->has_start(to_string(faction))) return 255;
    if (faction == Faction::Athens && (athens_present() || !map_->has_start("thebes"))) return 255;
    if (faction == Faction::Gods && has_gods()) return 255;  // one set of gods
    if (faction == Faction::Merchants && has_merchants()) return 255;
    Player p;
    p.index = uint8_t(players_.size());
    p.faction = faction;
    p.name = name;
    p.bot = bot;
    p.bronze = config_.start_bronze;
    if (config_.economy.tiered) p.wood = config_.economy.start_wood;
    p.entity = new_id();
    players_.push_back(p);
    Player& player = players_.back();
    if (faction == Faction::Gods) {
        player.devotion = config_.gods.start_devotion;
        return player.index;
    }
    if (faction == Faction::Merchants) {
        player.bronze = config_.merchants.start_silver;
        return player.index;
    }
    if (faction == Faction::Athens) {
        player.bronze = config_.athens.start_bronze;
        player.wood = 0;
        // A map with a start for Athens puts the two cities apart, so that what they trade has to cross open ground. On one
        // without, Athens settle beside Thebes, off to the side of the road to the Spartan.
        const Vec2 thebes = map_->start("thebes");
        const bool own = map_->has_start("athens");
        const Vec2 beside = normalized(map_->start("sparta") - thebes);
        const Vec2 start = own ? map_->start("athens") : map_->nearest_walkable(thebes + Vec2{-beside.y, beside.x} * 45.0f);
        const Vec2 toward = normalized(map_->start("sparta") - (own ? start : thebes));
        auto raise = [&](BuildingKind kind, Vec2 at, bool tower) {
            Building b;
            b.id = new_id();
            b.kind = kind;
            b.faction = Faction::Thebes;
            b.owner = player.index;
            b.pos = map_->nearest_walkable(at);
            b.hp = tower ? kTowerHp : kToothFieldHp;
            if (tower) b.kleos_in = kTowerPeriod;
            buildings_[b.id] = b;
        };
        raise(BuildingKind::ToothField, start + Vec2{-4.0f, -6.0f}, false);
        raise(BuildingKind::ToothField, start + Vec2{-4.0f, 6.0f}, false);
        raise(BuildingKind::Farm, start + Vec2{-12.0f, -2.0f}, false);
        raise(BuildingKind::Workshop, start + Vec2{4.0f, 0.0f}, false);
        raise(BuildingKind::Tower, start + toward * 12.0f, true);
        if (config_.economy.scarce) {  // two to work the Farm, one to carry
            const uint8_t me = player.index;
            for (float dx : {-8.0f, -6.0f}) spawn_unit(me, UnitKind::Worker, map_->nearest_walkable(start + Vec2{dx, 2.0f}));
            spawn_unit(me, UnitKind::Trader, map_->nearest_walkable(start + Vec2{0.0f, 6.0f}));
        }
        return uint8_t(players_.size() - 1);
    }
    const Vec2 start = map_->start(to_string(faction));
    if (faction == Faction::Sparta) {
        spawn_hero(player);
    } else {
        for (float dy : {-6.0f, 6.0f}) {
            Building b;
            b.id = new_id();
            b.kind = BuildingKind::ToothField;
            b.faction = Faction::Thebes;
            b.owner = player.index;
            b.pos = map_->nearest_walkable(start + Vec2{-4.0f, dy});
            b.hp = kToothFieldHp;
            buildings_[b.id] = b;
        }
        // A tower on each side of the approach keeps the village from being ransacked in one dash.
        const Vec2 toward = normalized(map_->start("sparta") - start);  // the way the hero comes from
        const Vec2 side{-toward.y, toward.x};
        for (float lateral : {-13.0f, 13.0f}) {
            Building t;
            t.id = new_id();
            t.kind = BuildingKind::Tower;
            t.faction = Faction::Thebes;
            t.owner = player.index;
            t.pos = map_->nearest_walkable(start + toward * 12.0f + side * lateral);
            t.hp = kTowerHp;
            t.kleos_in = kTowerPeriod;
            buildings_[t.id] = t;
        }
        if (config_.economy.scarce) {  // two workers and a runner
            const uint8_t me = player.index;
            for (float dy : {-2.0f, 2.0f}) spawn_unit(me, UnitKind::Worker, map_->nearest_walkable(start + Vec2{0.0f, dy}));
            spawn_unit(me, UnitKind::Runner, map_->nearest_walkable(start + Vec2{3.0f, 0.0f}));
        }
    }
    return uint8_t(players_.size() - 1);
}

void Sim::set_bot(uint8_t player, bool bot) {
    if (player >= players_.size()) return;
    players_[player].bot = bot;
}

const Player* Sim::player(uint8_t index) const { return index < players_.size() ? &players_[index] : nullptr; }

void Sim::begin_match() {
    if (phase_ == kPhaseWaiting) {
        phase_ = kPhaseRunning;
        seconds_left_ = config_.match_seconds;
    }
}

void Sim::spawn_hero(Player& p) {
    Hero h;
    h.id = new_id();
    h.owner = p.index;
    h.pos = map_->nearest_walkable(map_->start("sparta") + Vec2{2.0f * float(p.index), 0});
    h.hp = hero_max_hp(p.index);
    heroes_[h.id] = h;
    p.hero = h.id;
}

Hero* Sim::hero_of(uint8_t player) {
    if (player >= players_.size() || players_[player].faction != Faction::Sparta) return nullptr;
    auto it = heroes_.find(players_[player].hero);
    return it == heroes_.end() ? nullptr : &it->second;
}

void Sim::set_hero_input(uint8_t player, const HeroInput& input) {
    Hero* h = hero_of(player);
    if (!h) return;
    h->inputs.push_back(input);
    while (h->inputs.size() > kMaxQueuedInputs) h->inputs.pop_front();  // a client that runs ahead loses the oldest
}

Unit* Sim::find_unit(uint32_t id) {
    auto it = units_.find(id);
    return it == units_.end() ? nullptr : &it->second;
}

bool Sim::locate(uint32_t id, Vec2& out) const {
    if (auto it = units_.find(id); it != units_.end()) return out = it->second.pos, true;
    if (auto it = heroes_.find(id); it != heroes_.end()) return out = it->second.pos, true;
    if (auto it = buildings_.find(id); it != buildings_.end()) return out = it->second.pos, true;
    if (auto it = nodes_.find(id); it != nodes_.end()) return out = it->second.pos, true;
    return false;
}

std::vector<Event> Sim::take_events() {
    std::vector<Event> out;
    out.swap(events_);
    return out;
}

// ---- commands ------------------------------------------------------------------

CommandResult Sim::command(uint8_t player_index, const Command& c) {
    if (player_index >= players_.size()) return CommandResult::NotAllowed;
    Player& p = players_[player_index];
    if (phase_ != kPhaseRunning) return CommandResult::MatchNotRunning;
    if (c.type == Command::Type::Buy || c.type == Command::Type::Loot || c.type == Command::Type::Sell) return trade_command(player_index, c);
    if (c.type == Command::Type::Power && (c.building == kDealAccept || c.building == kDealRefuse)) return deal_reply(player_index, c.building == kDealAccept);
    if (c.type == Command::Type::Power) return god_command(player_index, c);
    if (c.type == Command::Type::Trade && p.faction == Faction::Athens) return arms_policy_command(player_index, c);
    if (c.type == Command::Type::Trade) return p.faction == Faction::Thebes ? doctrine_command(player_index, c) : merchant_command(player_index, c);
    if (c.type == Command::Type::Disband) return disband_command(player_index, c);
    if (c.type == Command::Type::Escort) return escort_command(player_index, c);
    const bool orders_only = c.type == Command::Type::Move || c.type == Command::Type::AttackMove || c.type == Command::Type::Stop;
    if (p.faction != Faction::Thebes && p.faction != Faction::Athens && !(p.faction == Faction::Merchants && orders_only)) return CommandResult::NotAllowed;  // the Merchants steer their guards, nothing else
    if (c.type == Command::Type::Build && p.faction == Faction::Athens) return build_athenian(player_index, c);

    if (c.type == Command::Type::Sow) {
        auto it = buildings_.find(c.building);
        if (it == buildings_.end() || !raises_units(it->second.kind)) return CommandResult::Invalid;
        Building& field = it->second;
        if (field.owner != player_index) return CommandResult::NotAllowed;
        if (!can_make(field, c.kind)) return CommandResult::Invalid;
        if (field.build_left > 0) return CommandResult::Invalid;  // still being raised
        if (c.kind < UnitKind::Runner || c.kind > UnitKind::Hoplite || c.kind == UnitKind::Guard) return CommandResult::Invalid;
        if (!unit_unlocked(player_index, c.kind)) return CommandResult::Locked;
        if (field.queue.size() >= kSowQueueMax) return CommandResult::QueueFull;
        const bool elite = config_.economy.scarce && price_of(c.kind, p.faction == Faction::Athens).adamant > 0;
        if (population(player_index) >= population_cap() + (elite ? size_t(config_.economy.scarce_elite_room) : 0)) return CommandResult::PopulationCap;
        // Tiered: the Barracks and Pit troops also cost wood (a third of the Bronze price: spears and shields are timber).
        const bool athenian = p.faction == Faction::Athens;
        const UnitPrice price = price_of(c.kind, athenian);
        // A Theban buys timber troops with wood, or with one Arm from Athens instead (the Arm is bought first).
        const bool with_arm = !athenian && price.wood > 0 && p.arms > 0 && p.wood < double(price.wood);
        const double wood = with_arm ? 0.0 : double(price.wood);
        const int arms_needed = athenian && c.kind == UnitKind::Hoplite ? 1 : 0;
        if (arms_needed && field.stock < arms_needed) return CommandResult::CannotAfford;
        if (p.bronze < price.silver || p.wood < wood || p.adamant < price.adamant) return CommandResult::CannotAfford;
        p.bronze -= price.silver;
        p.adamant -= price.adamant;
        p.wood -= wood;
        if (with_arm) --p.arms;
        field.stock -= arms_needed;
        field.queue.push_back(c.kind);
        return CommandResult::Ok;
    }

    if (c.type == Command::Type::Build) {  // c.building = the kind to raise (0 = a tooth field); the others need the tiered economy
        if (!std::isfinite(c.target.x) || !std::isfinite(c.target.y) || !map_->walkable(c.target)) return CommandResult::Invalid;
        const EconomyConfig& ec = config_.economy;
        BuildingKind kind = BuildingKind::ToothField;
        if (c.building != 0) {
            if (c.building < 2 || c.building == 3 || c.building == 7 || c.building == 8 || c.building > 9) return CommandResult::Invalid;
            kind = BuildingKind(c.building);
            if (kind != BuildingKind::ToothField && !ec.tiered) return CommandResult::Invalid;
        }
        size_t fields = 0, of_kind = 0;
        bool near_own = false;
        for (const auto& [id, b] : buildings_) {
            if (!raises_units(b.kind) && b.kind != BuildingKind::Sawmill && b.kind != BuildingKind::Tannery) continue;
            if (b.owner != player_index || b.hp <= 0) continue;
            if (b.kind == BuildingKind::ToothField) ++fields;
            if (b.kind == kind) ++of_kind;
            near_own |= distance(b.pos, c.target) <= kFieldReach;
        }
        for (const auto& [id, u] : units_) near_own |= u.owner == player_index && u.hp > 0 && distance(u.pos, c.target) <= kFieldReach;
        if (!near_own) return CommandResult::Invalid;
        if (kind == BuildingKind::ToothField && fields >= kMaxFields) return CommandResult::Invalid;
        if (kind == BuildingKind::Sawmill && int(of_kind) >= ec.max_sawmills) return CommandResult::Invalid;
        if (kind == BuildingKind::Tannery && of_kind >= 1) return CommandResult::Invalid;
        if (kind == BuildingKind::Barracks && int(of_kind) >= ec.max_barracks) return CommandResult::Invalid;
        if (kind == BuildingKind::Pit && int(of_kind) >= ec.max_pits) return CommandResult::Invalid;
        for (const auto& [id, b] : buildings_)
            if (b.hp > 0 && distance(b.pos, c.target) < 2.0f * kToothFieldRadius + 1.0f) return CommandResult::Invalid;  // not on top of something
        const double field = ec.scarce ? 6.0 : kFieldCost;
        double bronze = field, wood = 0;
        if (ec.tiered) {
            if (kind == BuildingKind::ToothField) bronze = field, wood = ec.field_wood;
            else if (kind == BuildingKind::Sawmill) bronze = ec.sawmill_bronze;
            else if (kind == BuildingKind::Tannery) bronze = config_.tannery.tannery_bronze, wood = config_.tannery.tannery_wood;
            else if (kind == BuildingKind::Barracks) {
                if (!ec.scarce && upgrade_level(player_index, Item::ShieldwallDrill) == 0) return CommandResult::Locked;  // the blueprint
                bronze = ec.barracks_bronze, wood = ec.barracks_wood;
            } else {
                if (!ec.scarce && upgrade_level(player_index, Item::BruteDrill) == 0) return CommandResult::Locked;
                bronze = ec.pit_bronze, wood = ec.pit_wood;
            }
        }
        if (p.bronze < bronze || p.wood < wood) return CommandResult::CannotAfford;
        p.bronze -= bronze;
        p.wood -= wood;
        Building b;
        b.id = new_id();
        b.kind = kind;
        b.faction = Faction::Thebes;
        b.owner = player_index;
        b.pos = c.target;
        b.hp = kToothFieldHp;
        b.build_left = kFieldBuildTime;
        buildings_[b.id] = b;
        return CommandResult::Ok;
    }

    if (c.type != Command::Type::Move && c.type != Command::Type::AttackMove && c.type != Command::Type::Stop) return CommandResult::Invalid;
    if (c.units.empty() || c.units.size() > kMaxCommandUnits) return CommandResult::Invalid;
    if (c.type != Command::Type::Stop && (!std::isfinite(c.target.x) || !std::isfinite(c.target.y))) return CommandResult::Invalid;

    const bool deep = maze_ && in_maze(c.target);  // an order given on the Labyrinth's map moves only those below
    Vec2 target{std::clamp(c.target.x, 0.0f, map_->world_width() - 0.01f), std::clamp(c.target.y, 0.0f, map_->world_height() - 0.01f)};
    if (deep) target = {std::clamp(c.target.x, kMazeWorldX, kMazeWorldX + maze_->world_width() - 0.01f), std::clamp(c.target.y, 0.0f, maze_->world_height() - 0.01f)};
    int applied = 0;
    for (uint32_t id : c.units) {
        Unit* u = find_unit(id);
        if (!u || u->owner != player_index) continue;  // not theirs: ignored, never an error that leaks what exists
        if (c.type != Command::Type::Stop && in_maze(u->pos) != deep) continue;  // no walking between the two
        u->target = 0;
        u->resume_attack_move = false;
        u->path.clear();
        u->path_index = 0;
        u->escort = 0;  // a new order ends the escort
        if (c.type == Command::Type::Stop) {
            u->order = Unit::Order::Idle;
        } else {
            u->order = c.type == Command::Type::Move ? Unit::Order::Move : Unit::Order::AttackMove;
            // A goal inside a wall, water or off the map would never be reached: aim at the nearest ground.
            u->goal = nearest_open(target);
            u->stall = 0;
            u->stall_clock = 0;
            u->stall_ref = u->pos;
            u->repath_in = 0;
        }
        ++applied;
    }
    return applied > 0 ? CommandResult::Ok : CommandResult::Invalid;
}

// Fighters walk with a city's Trader (their own or the other city's) until it dies or they get another order.
// c.building = the Trader's unit id.
CommandResult Sim::escort_command(uint8_t player_index, const Command& c) {
    const Faction f = players_[player_index].faction;
    if (f != Faction::Thebes && f != Faction::Athens) return CommandResult::NotAllowed;
    const Unit* cart = find_unit(c.building);
    if (!cart || cart->kind != UnitKind::Trader || cart->hp <= 0 || cart->owner >= players_.size()) return CommandResult::Invalid;
    const Faction theirs = players_[cart->owner].faction;
    if (theirs != Faction::Thebes && theirs != Faction::Athens) return CommandResult::Invalid;
    int applied = 0;
    for (uint32_t id : c.units) {
        Unit* u = find_unit(id);
        if (!u || u->owner != player_index || u->kind == UnitKind::Trader || u->kind == UnitKind::Worker) continue;
        u->escort = cart->id;
        u->order = Unit::Order::Idle;
        u->target = 0;
        u->path.clear();
        ++applied;
    }
    return applied > 0 ? CommandResult::Ok : CommandResult::Invalid;
}

// An escort that has fallen behind its Trader heads for it, fighting what it meets on the way.
void Sim::follow_escort(Unit& u) {
    constexpr float kEscortSlack = 5.0f, kEscortRepath = 4.0f;
    const Unit* cart = find_unit(u.escort);
    if (!cart || cart->hp <= 0 || in_maze(cart->pos) != in_maze(u.pos)) {  // no walking with a cart through the rock
        u.escort = 0;
        return;
    }
    if (u.order == Unit::Order::Attack) return;  // busy defending it
    if (distance(u.pos, cart->pos) <= kEscortSlack) return;
    if (u.order == Unit::Order::Idle || distance(u.goal, cart->pos) > kEscortRepath) {
        u.order = Unit::Order::AttackMove;
        u.goal = cart->pos;
        u.path.clear(), u.path_index = 0, u.repath_in = 0, u.stall = 0, u.stall_clock = 0, u.stall_ref = u.pos;
    }
}

// A city sends its own units home: no refund, and whatever Kleos one earned for being raised goes with it, so that
// disbanding and raising another kind scores nothing.
CommandResult Sim::disband_command(uint8_t player_index, const Command& c) {
    const Faction f = players_[player_index].faction;
    if (f != Faction::Thebes && f != Faction::Athens) return CommandResult::NotAllowed;
    if (c.units.empty() || c.units.size() > kMaxCommandUnits) return CommandResult::Invalid;
    int gone = 0;
    for (uint32_t id : c.units) {
        Unit* u = find_unit(id);
        if (!u || u->owner != player_index || u->hp <= 0) continue;
        u->hp = 0;  // not a kill: nobody is paid for it
        ++gone;
        const size_t k = size_t(u->kind);
        if (f != Faction::Thebes || k >= 8 || best_units_[k] <= start_units_[k]) continue;
        --best_units_[k];
        const int halves = config_.trade.goals.unit_halves[k], before = growth_halves_ / 2;
        growth_halves_ -= halves;
        add_kleos(Faction::Thebes, growth_halves_ / 2 - before);
    }
    return gone > 0 ? CommandResult::Ok : CommandResult::Invalid;
}

// ---- the tick ------------------------------------------------------------------

void Sim::tick() {
    if (phase_ != kPhaseRunning) return;
    const float dt = float(1.0 / config_.tick_hz);
    ++tick_count_;
    refresh_blocks();
    for (auto& [id, h] : heroes_) tick_hero(h, dt);
    tick_projectiles(dt);
    tick_units(dt);
    tick_status(dt);
    tick_buildings(dt);
    tick_mines(dt);
    tick_trade(dt);
    tick_objectives(dt);
    tick_world_events(dt);
    tick_theban_goals(dt);
    tick_gods(dt);
    if (hades_open()) tick_hades(dt);
    tick_merchants(dt);
    tick_athens(dt);
    tick_rations(dt);
    tick_seizures();
    tick_pact(dt);
    tick_doctrine(dt);
    tick_tannery(dt);
    tick_economy(dt);
    tick_match(dt);

    for (auto it = units_.begin(); it != units_.end();) it = it->second.hp <= 0 ? units_.erase(it) : std::next(it);
    for (auto it = buildings_.begin(); it != buildings_.end();) it = it->second.hp <= 0 ? buildings_.erase(it) : std::next(it);
}

// What the mines and standing buildings take up of the ground this tick.
void Sim::refresh_blocks() {
    std::vector<GameMap::Block> blocks;
    blocks.reserve(buildings_.size() + nodes_.size());
    for (const auto& [id, b] : buildings_) {
        const Vec2 half = building_half(int(b.kind), b.owner < players_.size() && players_[b.owner].faction == Faction::Athens);
        if (b.hp > 0 && half.x > 0) blocks.push_back({b.pos, half});
    }
    for (const auto& [id, n] : nodes_) blocks.push_back({n.pos, kMineHalf});
    map_->set_blocks(std::move(blocks));
}

void Sim::add_kleos(Faction f, int amount) { kleos_[size_t(f)] += amount; }

uint32_t Sim::spawn_unit(uint8_t owner, UnitKind kind, Vec2 pos) {
    Unit u;
    u.id = new_id();
    u.kind = kind;
    u.owner = owner;
    u.pos = map_->nearest_walkable(pos);
    u.hp = stats_of(kind).hp;
    units_[u.id] = u;
    return u.id;
}

void Sim::damage_hero_for_tests(uint32_t hero_id, int amount) {
    if (auto it = heroes_.find(hero_id); it != heroes_.end()) damage_hero(it->second, amount);
}

size_t Sim::population(uint8_t player) const {
    size_t n = 0;
    const bool city = player < players_.size() && (players_[player].faction == Faction::Thebes || players_[player].faction == Faction::Athens);
    for (const auto& [id, u] : units_) n += u.owner == player && u.hp > 0 && !(city && u.kind == UnitKind::Guard);  // hired guards are not citizens
    for (const auto& [id, b] : buildings_)
        if (raises_units(b.kind) && b.owner == player) n += b.queue.size();
    return n;
}

size_t Sim::population_cap() const { return config_.economy.scarce ? size_t(config_.economy.scarce_pop_cap) : size_t(kPopCap); }

// Where a fallen Spartan stands up: at home, unless enemies are waiting there; then the nearest clear ground around it
// that he can walk home from. Without this an army parked on the spot killed him again and again.
Vec2 Sim::spartan_spawn(uint8_t owner) const {
    constexpr float kClear = 35.0f;
    const Vec2 home = map_->nearest_walkable(map_->start("sparta") + Vec2{2.0f * float(owner), 0});
    const auto nearest_foe = [this](Vec2 p) {
        float d = 1e9f;
        for (const auto& [id, u] : units_)
            if (u.hp > 0) d = std::min(d, distance(u.pos, p));
        return d;
    };
    Vec2 best = home;
    float room = nearest_foe(home);
    for (const float ring : {50.0f, 90.0f, 130.0f}) {
        if (room >= kClear) break;
        for (int i = 0; i < 8; ++i) {
            const float a = float(i) * 0.785398f;
            const Vec2 p = map_->nearest_walkable(home + Vec2{std::cos(a), std::sin(a)} * ring);
            const float d = nearest_foe(p);
            if (d > room && !map_->find_path(p, home).empty()) best = p, room = d;
        }
    }
    return best;
}

void Sim::tick_hero(Hero& h, float dt) {
    h.hurt = std::max(0.0f, h.hurt - dt);
    h.shield = std::max(0.0f, h.shield - dt);
    if (!h.alive) {
        // The player's inputs keep arriving; discard them but keep the sequence number current.
        for (const HeroInput& in : h.inputs) h.applied_seq = in.seq, h.input = in;
        h.inputs.clear();
        h.respawn_in -= dt;
        if (h.respawn_in <= 0) {
            h.alive = true;
            h.hp = hero_max_hp(h.owner);
            h.pos = spartan_spawn(h.owner);
            h.vel = {};
            h.z = in_maze(h.pos) ? 0.0f : map_->ground_height(h.pos), h.vz = 0;
            h.shield = kRespawnShield;
            emit({Event::Type::HeroRespawned, h.id, h.owner, h.pos, {}, 0});
        }
        return;
    }
    h.since_hurt += dt;
    if (h.since_hurt >= config_.trade.regen_delay_s && h.hp < hero_max_hp(h.owner)) {
        h.regen_acc += regen_per_s(h.owner) * dt;
        const int whole = int(h.regen_acc);
        if (whole > 0) h.hp = std::min(hero_max_hp(h.owner), h.hp + whole), h.regen_acc -= float(whole);
    }

    // Movement: one queued input per tick (extra ones when a backlog has built up).
    size_t steps = h.inputs.empty() ? 0 : 1;
    if (h.inputs.size() > kDrainAbove && tick_count_ % kDrainEvery == 0) steps = 2;
    bool bash = false;
    for (size_t i = 0; i < steps && !h.inputs.empty(); ++i) {
        h.input = h.inputs.front();
        h.inputs.pop_front();
        h.applied_seq = h.input.seq;
        HeroBody body{h.pos, h.z, h.vz, h.dash_left, h.bash_cd, h.bash_held};
        const HeroStep r = hero_step_in(*map_, maze_.get(), body, with_speed(h.input, hero_speed_pct(h)), dt);
        h.pos = body.pos, h.z = body.z, h.vz = body.vz, h.dash_left = body.dash_left, h.bash_cd = body.bash_cd, h.bash_held = body.bash_held;
        h.vel = r.vel;
        bash |= r.bash_started;
    }
    if (steps == 0) h.vel = {};  // nothing to apply: stand still, buttons stay held
    const HeroInput& in = h.input;
    h.yaw = yaw_to_radians(in.yaw);
    h.pitch = float(in.pitch) * (kPi / 2.0f / 32767.0f);
    h.guarding = (in.buttons & kBtnBash) != 0 && h.dash_left <= 0;
    h.guard_for = (in.buttons & kBtnBash) != 0 ? h.guard_for + dt : 0;  // from the press, the bash's dash included
    h.javelin_cd = std::max(0.0f, h.javelin_cd - dt);
    h.plant_cd = std::max(0.0f, h.plant_cd - dt);

    if (stillness_left_ <= 0) {  // the Gods' stillness: nothing recharges
        h.cry_cd = std::max(0.0f, h.cry_cd - dt);
        h.volley_cd = std::max(0.0f, h.volley_cd - dt);
    }
    const bool next_down = (in.buttons & kBtnNextWeapon) != 0;
    if (next_down && !h.next_weapon_was_down) cycle_weapon(h);
    h.next_weapon_was_down = next_down;
    h.combo_left = std::max(0.0f, h.combo_left - dt);
    if (!tick_bow(h, (in.buttons & kBtnFire) != 0, dt) && (in.buttons & kBtnFire) && h.javelin_cd <= 0 && !h.guarding) {  // no throwing from behind the shield
        use_weapon(h);
    }
    if ((in.buttons & kBtnCry) && h.cry_cd <= 0 && !in_maze(h.pos)) war_cry(h);
    if ((in.buttons & kBtnVolley) && h.volley_cd <= 0 && !in_maze(h.pos)) {
        h.volley_cd = config_.abilities.volley_cooldown_s;
        const float a = h.yaw, spread = config_.abilities.volley_spread;
        for (float off : {-spread, 0.0f, spread}) fire_javelin_dir(h, direction_of(a + off), config_.abilities.volley_damage_pct);
    }
    if (bash) bash_hit(h);
    const bool plant_down = (in.buttons & kBtnPlant) != 0;
    if (plant_down && !h.plant_was_down && !in_maze(h.pos)) plant_standard(h);
    h.plant_was_down = plant_down;
    const bool use_down = (in.buttons & kBtnUse) != 0;
    if (use_down && !h.use_was_down) use_portal(h);
    h.use_was_down = use_down;
}

void Sim::set_maze(std::shared_ptr<const GameMap> maze, std::vector<MazePortal> portals) {
    maze_ = std::move(maze);
    portals_ = std::move(portals);
    boss_ = Boss{};
    boss_.hp = config_.objectives.minotaur_hp;
}

// Voluntary: only on a press, only within reach of a portal. Entering lands on the Labyrinth's entrance cell, leaving
// on the surface spot of the portal. Either way the hero's dash and velocity stop; its health and cooldowns stay.
void Sim::use_portal(Hero& h) {
    if (!maze_) return;
    if (hades_open() && use_hades(h)) return;
    const bool inside = in_maze(h.pos);
    for (const MazePortal& p : portals_) {
        if (distance(h.pos, inside ? p.inside : p.surface) > kPortalReachM) continue;
        h.pos = inside ? p.surface : p.inside;
        h.vel = {};
        h.dash_left = 0;
        return;
    }
}

void Sim::fire_javelin(Hero& h) {
    h.javelin_cd = javelin_period(h.owner);
    fire_javelin_dir(h, direction_of(h.yaw), 100);
}

void Sim::fire_javelin_dir(Hero& h, Vec2 dir, int damage_pct, const WeaponDef& w) {
    if (!in_maze(h.pos)) {  // on the surface the volley's javelins are real projectiles too
        launch_projectile(h, w, std::atan2(dir.y, dir.x), damage_pct);
        return;
    }
    // Inside the Labyrinth javelins are still instant rays, against the Labyrinth's own (shifted) walls.
    const bool inside = maze_ != nullptr;
    const float wall = inside ? maze_->ray_distance(h.pos - Vec2{kMazeWorldX, 0}, dir, javelin_range(h.owner)) : map_->ray_distance(h.pos, dir, javelin_range(h.owner));

    struct Hit {
        float t = 1e30f;
        uint32_t id = 0;
        bool unit = false;
        bool beast = false;
        bool boss = false;
    } best;
    auto consider = [&](uint32_t id, Vec2 center, float radius, bool is_unit, bool is_beast = false, bool is_boss = false) {
        const Vec2 v = center - h.pos;
        const float t = dot(v, dir);
        if (t < 0 || t > wall) return;
        const float perp = std::fabs(v.x * dir.y - v.y * dir.x);
        const float reach = radius + 0.25f;  // a little forgiveness
        if (perp > reach) return;
        const float hit_t = t - std::sqrt(reach * reach - perp * perp);
        if (hit_t < best.t) best = {std::max(0.0f, hit_t), id, is_unit, is_beast, is_boss};
    };
    for (auto& [id, u] : units_)
        if (u.hp > 0) consider(id, u.pos, stats_of(u.kind).radius, true);
    for (auto& [id, b] : buildings_)
        if (b.hp > 0 && b.faction == Faction::Thebes) consider(id, b.pos, kToothFieldRadius, false);

    for (auto& [id, b] : beasts_)
        if (b.hp > 0) consider(id, b.pos, beast_radius(b), false, true);

    if (inside && boss_.alive && boss_.hp > 0) consider(kMinotaurEventId, boss_.pos, 0.9f, false, false, true);

    const float travelled = best.id ? best.t : wall;
    emit({Event::Type::Fire, h.id, h.owner, h.pos, dir, int(travelled * 100.0f)});
    if (!best.id) return;

    const int dmg = javelin_damage(h.owner) * damage_pct / 100;
    const Vec2 at = h.pos + dir * travelled;
    if (best.boss) {
        hit_boss(dmg, h.owner);
    } else if (best.beast) {
        strike_beast(best.id, w, dmg, dir, h.owner);
    } else if (best.unit) {
        apply_weapon_hit(units_[best.id], w, dmg, dir, h.owner, true);  // shields, backs and the weapon's effect
    } else {
        damage_building(buildings_[best.id], dmg, h.owner);
    }
    if (w.effect == WeaponEffect::Whirl) splash(at, kWhirlRadius, dmg * kWhirlPct / 100, w, h.owner, best.id);
}

void Sim::bash_hit(Hero& h) {
    const Vec2 dir = direction_of(h.yaw);
    bashes_.push_back({h.id, h.pos, dir, kBashReach, bash_damage(h.owner)});
    for (auto& [id, u] : units_) {
        if (u.hp <= 0) continue;
        const Vec2 v = u.pos - h.pos;
        const float d = length(v);
        if (d > kBashReach + stats_of(u.kind).radius || dot(normalized(v), dir) < 0.35f) continue;
        u.pos = slide(u.pos, dir * kBashKnockback, stats_of(u.kind).radius);
        u.path.clear();
        if (u.kind == UnitKind::Shieldwall) {  // rammed: stunned and spun round, so its back is to the Spartan
            u.shield_broken = u.stun = kShieldBreakTime;
            u.heading = std::atan2(dir.y, dir.x);
        }
        damage_unit(u, bash_damage(h.owner), h.owner);  // a shield does not help against being rammed
    }
    for (auto& [id, b] : beasts_) {  // a bash up close sears the Hydra's stumps shut
        if (b.kind != kHydra || b.hp <= 0) continue;
        const Vec2 v = b.pos - h.pos;
        if (length(v) <= kBashReach + beast_radius(b) && dot(normalized(v), dir) >= 0.35f) sear_hydra(b);
    }
}

void Sim::plant_standard(Hero& h) {
    Player& p = players_[h.owner];
    if (h.plant_cd > 0 || p.standards >= kMaxStandards) return;
    if (!map_->walkable(h.pos)) return;
    for (auto& [id, b] : buildings_)
        if (b.kind == BuildingKind::Standard && distance(b.pos, h.pos) < kStandardSpacing) return;
    Building b;
    b.id = new_id();
    b.kind = BuildingKind::Standard;
    b.faction = Faction::Sparta;
    b.owner = h.owner;
    b.pos = h.pos + direction_of(h.yaw) * 1.5f;
    if (!map_->walkable(b.pos)) b.pos = h.pos;
    b.hp = kStandardHp;
    h.plant_cd = kPlantPeriod;
    for (Player& q : players_)
        if (q.conduct) q.conduct_broken = kConductBrokenS;  // a Standard is an act of war: nobody's protection covers it
    ++p.standards;
    emit({Event::Type::StandardPlanted, b.id, h.owner, b.pos, {}, 0});
    buildings_[b.id] = b;
}

void Sim::damage_unit(Unit& u, int amount, uint8_t attacker_player) {
    if (u.hp <= 0) return;
    if (attacker_player < players_.size() && players_[attacker_player].faction == Faction::Sparta && u.owner < players_.size() && players_[u.owner].faction != Faction::Merchants) {
        if (players_[u.owner].conduct) players_[u.owner].conduct_broken = kConductBrokenS;  // he drew blood under their protection
        if (players_[u.owner].faction == Faction::Thebes) intel_[0] += float(amount);  // the Thebes' scouts are watching
        if (doctrine_of(u.owner) == 1) {  // Phalanx
            const int blunted = std::max(1, amount * config_.doctrine.phalanx_taken_pct / 100);
            players_[u.owner].doctrine_tally += float(std::max(0, std::min(amount, u.hp) - blunted));
            amount = blunted;
        }
    }
    if (is_spearman(u.kind)) amount = std::max(1, amount * (100 - config_.tannery.armour_pct_per_level * armour_level(u.owner)) / 100);  // leather from the Tannery
    u.hp -= amount;
    u.hurt = 0.15f;
    emit({Event::Type::Hit, u.id, attacker_player, u.pos, {}, amount});
    if (u.hp <= 0) {
        if (hades_open()) add_shade(u);
        if (u.kind == UnitKind::Trader) emit({Event::Type::Raided, u.id, u.owner, u.pos, {}, u.cargo + u.timber});
        emit({Event::Type::Kill, u.id, attacker_player, u.pos, {}, int(u.kind)});
        add_devotion(-config_.gods.per_follower_lost);  // a follower lost
        if (attacker_player < players_.size() && players_[attacker_player].faction == Faction::Sparta) {
            Player& sp = players_[attacker_player];
            sp.goods = std::min(config_.trade.goods_cap, sp.goods + u.cargo + u.timber);  // a loaded trader's cargo is plunder
            u.cargo = 0, u.timber = 0;
            add_kleos(players_[attacker_player].faction, stats_of(u.kind).kleos);
            players_[attacker_player].drachma += spartan_income(attacker_player, config_.trade.kill_drachma);
        }
    }
}

void Sim::damage_building(Building& b, int amount, uint8_t attacker_player) {
    if (b.hp <= 0) return;
    if (b.kind == BuildingKind::Standard && attacker_player < players_.size() && doctrine_of(attacker_player) == 2) {  // Sappers
        const int heavy = amount * config_.doctrine.sapper_standard_pct / 100;
        players_[attacker_player].doctrine_tally += float(std::max(0, std::min(heavy, b.hp) - amount));
        amount = heavy;
    }
    b.hp -= amount;
    b.hurt = 0.15f;
    emit({Event::Type::Hit, b.id, attacker_player, b.pos, {}, amount});
    if (b.hp > 0) return;
    if (b.kind == BuildingKind::Standard) {
        if (b.owner < players_.size()) players_[b.owner].standards = std::max(0, players_[b.owner].standards - 1);
        add_kleos(Faction::Thebes, kKleosStandardKill);
        emit({Event::Type::StandardLost, b.id, b.owner, b.pos, {}, 0});
    } else {
        if ((b.kind == BuildingKind::Farm || b.kind == BuildingKind::Workshop) && attacker_player < players_.size() && players_[attacker_player].faction == Faction::Sparta) {
            // The hero plunders what was stored: Grain and Arms become goods, to sell at the Exchange or back to a Theban Trader.
            Player& sp = players_[attacker_player];
            sp.goods = std::min(config_.trade.goods_cap, sp.goods + b.stock + b.input / 2);
        }
        add_kleos(Faction::Sparta, kKleosToothFieldKill);
        emit({Event::Type::Kill, b.id, attacker_player, b.pos, {}, 100 + int(b.kind)});
    }
}

bool Sim::hurt_hero(uint32_t hero_id, int amount, int kleos_pct) {
    auto it = heroes_.find(hero_id);
    if (it == heroes_.end()) return false;
    damage_hero(it->second, std::max(0, amount), kleos_pct);
    return true;
}

bool Sim::teleport_hero(uint32_t hero_id, Vec2 pos) {
    auto it = heroes_.find(hero_id);
    if (it == heroes_.end()) return false;
    it->second.pos = pos;
    it->second.vel = {};
    return true;
}

bool Sim::teleport_unit(uint32_t unit_id, Vec2 pos) {
    auto it = units_.find(unit_id);
    if (it == units_.end()) return false;
    it->second.pos = pos;
    it->second.path.clear();
    return true;
}

bool Sim::hurt_unit(uint32_t unit_id, int amount, uint8_t attacker_player) {
    auto it = units_.find(unit_id);
    if (it == units_.end() || it->second.hp <= 0) return false;
    damage_unit(it->second, std::max(0, amount), attacker_player);
    return true;
}

std::vector<Sim::BashRam> Sim::take_bashes() {
    std::vector<BashRam> out;
    out.swap(bashes_);
    return out;
}

bool Sim::set_hero_speed_pct(uint32_t hero_id, int pct) {
    auto it = heroes_.find(hero_id);
    if (it == heroes_.end()) return false;
    it->second.speed_pct = std::clamp(pct, 0, 100);
    return true;
}

void Sim::damage_hero(Hero& h, int amount, int kleos_pct, bool armored) {
    if (!h.alive || h.shield > 0) return;
    if (armored && amount > 0) amount = std::max(1, amount * (100 - armor_pct(h.owner)) / 100);
    h.since_hurt = 0;
    h.regen_acc = 0;
    h.hp -= amount;
    h.hurt = 0.2f;
    emit({Event::Type::Hit, h.id, 255, h.pos, {}, amount});
    if (h.hp <= 0) {
        h.alive = false;
        h.hp = 0;
        h.respawn_in = std::min(12.0f, kRespawnSeconds + 1.5f * float(h.deaths)) * respawn_mult(h.owner);  // slower each time
        h.vel = {};
        h.dash_left = 0;
        add_kleos(Faction::Thebes, std::max(kKleosHeroKillMin, kKleosHeroKill - kKleosHeroKillStep * h.deaths) * std::clamp(kleos_pct, 0, 100) / 100);
        ++h.deaths;
        if (config_.economy.scarce && h.owner < players_.size()) {  // whoever brings him down spills half of what he carries
            Player& p = players_[h.owner];
            p.pelts -= (p.pelts + 1) / 2;
            p.adamant -= (p.adamant + 1) / 2;
            p.delve = 0;
        }
        add_devotion(config_.gods.hero_death_devotion);  // the gods are pleased
        emit({Event::Type::HeroDied, h.id, h.owner, h.pos, {}, 0});
    }
}

// ---- units ---------------------------------------------------------------------

bool Sim::find_target(const Unit& u, float range, uint32_t& out) const {
    float best = 1e30f;
    bool found = false;
    for (const auto& [id, h] : heroes_) {
        if (!h.alive || h.shield > 0 || spares(u.owner, h)) continue;
        const float d = distance(u.pos, h.pos) - kHeroRadius;
        if (d <= range && d < best && (!in_maze(u.pos) || distance(u.pos, h.pos) < 0.1f || sight(u.pos, normalized(h.pos - u.pos), distance(u.pos, h.pos)) >= distance(u.pos, h.pos) - 0.1f))
            best = d, out = id, found = true;
    }
    // Down below a den's beast is as much an enemy as the Spartan; up here fighters go for the Hydra on sight
    // (its adamantium is worth it), and leave the lesser beasts until one bites them.
    for (const auto& [id, b] : beasts_) {
        if (b.hp <= 0 || u.kind == UnitKind::Worker || in_maze(u.pos) != in_maze(b.pos) || (!in_maze(u.pos) && b.kind != kHydra)) continue;
        const float away = distance(u.pos, b.pos), d = away - (beast_radius(b) - 0.1f);
        if (d <= range && d < best && (away < 0.1f || sight(u.pos, normalized(b.pos - u.pos), away) >= away - 0.1f)) best = d, out = id, found = true;
    }
    for (const auto& [id, b] : buildings_) {
        if (b.faction != Faction::Sparta || b.hp <= 0) continue;
        const float d = distance(u.pos, b.pos) - kStandardRadius;
        if (d <= range && d < best) best = d, out = id, found = true;
    }
    return found;
}

// A drummer left to itself edges away from the hero, so he has to get past the others to silence it.
void Sim::keep_clear(Unit& u, float dt) {
    for (const auto& [id, h] : heroes_) {
        if (!h.alive || spares(u.owner, h) || distance(u.pos, h.pos) >= kDrummerCrowded) continue;
        const float speed = stats_of(u.kind).speed * kBackpedal * (u.chill > 0 ? 0.5f : 1.0f) * god_pace();
        const Vec2 next = slide(u.pos, normalized(u.pos - h.pos) * (speed * dt), stats_of(u.kind).radius);
        u.moving = distance(next, u.pos) > 1e-3f;
        u.heading = std::atan2(h.pos.y - u.pos.y, h.pos.x - u.pos.x);
        u.pos = next;
        return;
    }
}

// Runners and hoplites that hunt the hero together do not queue up behind one another: some swing left, some right,
// and they close in as they arrive. One on its own comes straight.
Vec2 Sim::flank_point(const Unit& u, Vec2 prey) const {
    if (u.kind == UnitKind::Shieldwall) return wall_point(u, prey);
    if (u.kind != UnitKind::Runner && u.kind != UnitKind::Hoplite) return prey;
    const float d = distance(u.pos, prey);
    const int side = int(u.id % 3) - 1;
    if (side == 0 || d < kFanFrom || d > kFanTo) return prey;
    bool pack = false;
    for (const auto& [id, o] : units_)
        if (id != u.id && o.hp > 0 && o.owner == u.owner && o.order == Unit::Order::Attack && o.target == u.target && distance(o.pos, u.pos) < kFanPack) {
            pack = true;
            break;
        }
    if (!pack) return prey;
    const Vec2 to = (prey - u.pos) * (1.0f / d);
    const float wide = std::min(d * 0.45f, kFanWidth) * float(side);
    const Vec2 spot = push_clear(prey + Vec2{-to.y, to.x} * wide, stats_of(u.kind).radius);
    const float reach = distance(prey, spot);  // never a flank on the far side of a wall from him
    return reach > 0.1f && sight(prey, (spot - prey) * (1.0f / reach), reach) >= reach - 0.1f ? spot : prey;
}

// Shieldwalls after the same hero advance abreast: each takes its place in a line across the way to him, a step ahead
// of where the group is now. Close up, every one goes straight at him.
Vec2 Sim::wall_point(const Unit& u, Vec2 prey) const {
    const float d = distance(u.pos, prey);
    if (d < kWallFrom || d > kWallTo) return prey;
    Vec2 sum{0, 0};
    int count = 0, place = 0;
    for (const auto& [id, o] : units_) {
        if (o.hp <= 0 || o.kind != UnitKind::Shieldwall || o.owner != u.owner || distance(o.pos, u.pos) > kWallMates) continue;
        if (id != u.id && (o.order != Unit::Order::Attack || o.target != u.target)) continue;
        sum = sum + o.pos, ++count;
        if (id < u.id) ++place;
    }
    if (count < 2) return prey;
    const Vec2 middle = sum * (1.0f / float(count));
    const Vec2 front = normalized(prey - middle);
    const float across = (float(place) - 0.5f * float(count - 1)) * kWallGap;
    const Vec2 spot = push_clear(middle + front * kWallStep + Vec2{-front.y, front.x} * across, stats_of(u.kind).radius);
    const float reach = distance(u.pos, spot);
    return reach > 0.1f && sight(u.pos, (spot - u.pos) * (1.0f / reach), reach) >= reach - 0.1f ? spot : prey;
}

void Sim::follow_path(Unit& u, float speed, float dt) {
    float budget = speed * dt;
    u.moving = false;
    while (budget > 1e-4f && u.path_index < u.path.size()) {
        const Vec2 wp = u.path[u.path_index];
        const Vec2 to = wp - u.pos;
        const float d = length(to);
        // A corner of the route can be held by a neighbour who wants the same spot: once progress has stalled, being
        // close is enough to go on to the next one (never for the last, the destination itself).
        if (d <= 0.05f || (u.stall > 0 && d <= kArriveRadius && u.path_index + 1 < u.path.size())) {
            ++u.path_index;
            continue;
        }
        const float step = std::min(budget, d);
        const Vec2 dir = to * (1.0f / d);
        const Vec2 next = slide(u.pos, dir * step, stats_of(u.kind).radius);
        u.heading = std::atan2(dir.y, dir.x);
        u.moving = true;
        if (distance(next, u.pos) < step * 0.25f) {  // blocked: ask for a new path soon
            u.repath_in = std::min(u.repath_in, 0.1f);
            u.pos = next;
            return;
        }
        u.pos = next;
        budget -= step;
        if (step >= d - 1e-4f) ++u.path_index;
    }
}

void Sim::tick_units(float dt) {
    const float catch_up = std::min(1.0f, dt / kSeenLag);
    for (auto& [id, u] : units_) {
        if (distance(u.seen, u.pos) > 4.0f) u.seen = u.pos;  // new, or moved in one jump
        else u.seen = u.seen + (u.pos - u.seen) * catch_up;
        tick_unit(u, dt);
    }
    separate_units();
}

bool Sim::drum_near(const Unit& u) const {
    if (u.kind == UnitKind::Drummer) return false;
    const float r = config_.abilities.drum_radius;
    for (const auto& [id, d] : units_)
        if (d.kind == UnitKind::Drummer && d.hp > 0 && d.owner == u.owner && distance(d.pos, u.pos) <= r) return true;
    return false;
}

bool Sim::drummed(uint32_t unit_id) const {
    auto it = units_.find(unit_id);
    return it != units_.end() && drum_near(it->second);
}

void Sim::war_cry(Hero& h) {
    h.cry_cd = config_.abilities.cry_cooldown_s;
    int stunned = 0;
    for (auto& [id, u] : units_) {
        if (u.hp <= 0 || distance(u.pos, h.pos) > config_.abilities.cry_radius) continue;
        u.stun = config_.abilities.cry_stun_s;
        u.path.clear();
        ++stunned;
    }
    emit({Event::Type::WarCry, h.id, h.owner, h.pos, {}, stunned});
    // The Spartan's answer to a doctrine of the field (Phalanx, Sappers, Hounds): catch enough of those holding it.
    for (Player& p : players_) {
        if (p.faction != Faction::Thebes || p.doctrine_left <= 0 || p.doctrine > 3) continue;
        int caught = 0;
        for (const auto& [id, u] : units_) caught += u.owner == p.index && u.hp > 0 && distance(u.pos, h.pos) <= config_.abilities.cry_radius;
        if (caught >= config_.doctrine.cry_breaks_units) end_doctrine(p, true);
    }
}

void Sim::tick_unit(Unit& u, float dt) {
    if (u.hp <= 0) return;
    const UnitStats& s = stats_of(u.kind);
    u.cooldown = std::max(0.0f, u.cooldown - dt);
    u.hurt = std::max(0.0f, u.hurt - dt);
    u.shield_broken = std::max(0.0f, u.shield_broken - dt);
    u.stun = std::max(0.0f, u.stun - dt);
    u.repath_in -= dt;
    u.moving = false;
    u.rush_cd = std::max(0.0f, u.rush_cd - dt);
    if (u.stun > 0) {  // a war cry rooted it
        u.windup = u.rush_left = 0;
        return;
    }
    const bool deep = maze_ && in_maze(u.pos);
    if (deep && !tick_below(u, dt)) return;
    if (tick_rush(u, dt)) return;
    if (u.escort) follow_escort(u);
    const bool beat = drum_near(u);  // inside a friendly drummer's aura
    const float beat_speed = beat ? 1.0f + 0.01f * float(config_.abilities.drum_speed_pct) : 1.0f;
    const int beat_damage = beat ? s.damage * (100 + config_.abilities.drum_damage_pct) / 100 : s.damage;

    if (deep && (u.kind == UnitKind::Worker || u.kind == UnitKind::Trader)) {  // no work down here: orders only
        if (u.order == Unit::Order::Idle) return;
    } else if (u.kind == UnitKind::Worker) {  // workers never fight: no aggro, they go to work when idle
        if (u.order == Unit::Order::Idle) {
            u.cooldown -= 0;  // (cooldown unused by workers; the repath timer paces the search)
            if (u.repath_in <= 0) {
                assign_worker(u);
                u.repath_in = 1.0f;
            }
            if (u.order == Unit::Order::Idle) return;
        }
    } else if (u.kind == UnitKind::Trader) {  // traders never fight; loaded and idle they go to the port
        tick_trader(u);
    } else if (u.kind != UnitKind::Drummer && (u.order == Unit::Order::Idle || u.order == Unit::Order::AttackMove)) {
        uint32_t t;
        if (find_target(u, u.order == Unit::Order::Idle ? kAggroIdle : kAggroAttackMove, t)) {
            u.resume_attack_move = u.order == Unit::Order::AttackMove;
            u.order = Unit::Order::Attack;
            u.target = t;
            u.path.clear();
            u.repath_in = 0;
        }
    }

    switch (u.order) {
        case Unit::Order::Idle:
            if (u.kind == UnitKind::Drummer) keep_clear(u, dt);
            return;
        case Unit::Order::Move:
        case Unit::Order::AttackMove: {
            const Vec2 goal = push_clear(u.goal, s.radius);  // an order onto a building means up to its wall
            const float to_goal = distance(u.pos, goal);
            if (to_goal <= kArriveRadius) {
                u.order = Unit::Order::Idle;
                u.path.clear();
                return;
            }
            if (u.path_index >= u.path.size() && u.repath_in <= 0) {
                u.path = path_between(u.pos, goal, s.radius);
                u.path_index = 0;
                u.repath_in = 0.5f;
                if (u.path.empty()) {
                    u.order = Unit::Order::Idle;  // no way there
                    return;
                }
            }
            follow_path(u, s.speed * beat_speed * (u.kind == UnitKind::Guard ? 1.0f : unit_speed_mult(u.owner) * (is_spearman(u.kind) ? 1.0f + 0.01f * float(config_.tannery.march_pct_per_level * march_level(u.owner)) : 1.0f)) * (u.shield_broken > 0 ? kBrokenSpeedFactor : 1.0f) * (u.chill > 0 ? 0.5f : 1.0f) * god_pace(), dt);
            // Progress is judged on net displacement over short windows: a unit shoving into a crowd moves
            // every tick and is pushed back every tick, so per-tick movement would look like progress.
            u.stall_clock += dt;
            if (u.stall_clock >= kStallWindow) {
                if (distance(u.pos, u.stall_ref) < 0.25f * s.speed * u.stall_clock) u.stall += u.stall_clock;
                else u.stall = 0;
                u.stall_clock = 0;
                u.stall_ref = u.pos;
            }
            if (u.stall >= kGiveUpTime || (u.stall >= kStallTime && distance(u.pos, u.goal) <= kCrowdArrive)) {
                u.order = Unit::Order::Idle;
                u.path.clear();
                u.stall = 0;
            }
            return;
        }
        case Unit::Order::Attack: {
            Vec2 tpos;
            float tradius = 0;
            Hero* hero = nullptr;
            Building* building = nullptr;
            if (auto h = heroes_.find(u.target); h != heroes_.end() && h->second.alive && !spares(u.owner, h->second)) {
                hero = &h->second, tpos = hero->pos, tradius = kHeroRadius;
            } else if (auto b = buildings_.find(u.target); b != buildings_.end() && b->second.hp > 0) {
                building = &b->second, tpos = building->pos, tradius = kStandardRadius;
            }
            Beast* beast = nullptr;
            if (auto b = beasts_.find(u.target); b != beasts_.end() && b->second.hp > 0) beast = &b->second, tpos = beast->pos, tradius = beast_radius(*beast) - 0.1f;
            if ((!hero && !building && !beast) || distance(u.pos, tpos) > kLeash) {
                u.target = 0;
                u.path.clear();
                u.order = u.resume_attack_move ? Unit::Order::AttackMove : Unit::Order::Idle;
                u.repath_in = 0;
                u.stall = 0;
                return;
            }
            const float edge = distance(u.pos, tpos) - tradius - s.radius;
            // A ranged unit (slinger) needs a clear line; the others reach only a few steps.
            const bool clear = s.reach < 4.0f || sight(u.pos, normalized(tpos - u.pos), distance(u.pos, tpos)) >= distance(u.pos, tpos) - 0.1f;
            if (hero) {
                maybe_rush(u, *hero);
                if (u.windup > 0) return;
            }
            if (edge <= s.reach + 0.35f && clear) {  // a little slack so a crowd's shoving does not flip it between hit and step
                u.heading = std::atan2(tpos.y - u.pos.y, tpos.x - u.pos.x);
                if (u.cooldown <= 0) {
                    u.cooldown = s.period;
                    if (s.reach >= 4.0f) emit({Event::Type::Fire, u.id, u.owner, u.pos, normalized(tpos - u.pos), int(distance(u.pos, tpos) * 100.0f)});  // the sling stone, for the client's tracer
                    if (beast) hit_beast(beast->id, beast->kind == kHydra ? beat_damage * kHydraHide / 100 : beat_damage, u.owner);
                    else if (hero && s.reach >= 4.0f) launch_at_hero(*hero, u.pos, 1.5f, u.owner, kStoneCode, beat_damage, kSlingLead * distance(u.pos, hero->pos) / kStone.speed, 100, true);
                    else if (hero) damage_hero(*hero, shield_faces(*hero, normalized(hero->pos - u.pos)) ? beat_damage / 2 : beat_damage);
                    else damage_building(*building, beat_damage, 255);
                }
                if (hero && u.kind == UnitKind::Slinger && edge < kSlingerCrowded) {  // slower backwards than he is forwards
                    const Vec2 away = normalized(u.pos - tpos);
                    const Vec2 next = slide(u.pos, away * (s.speed * kBackpedal * beat_speed * (u.chill > 0 ? 0.5f : 1.0f) * god_pace() * dt), s.radius);
                    u.moving = distance(next, u.pos) > 1e-3f;
                    u.pos = next;
                }
                return;
            }
            if (u.repath_in <= 0 || u.path_index >= u.path.size()) {
                // A straight line is the common case; only use the grid search when something is in the way.
                u.path = path_between(u.pos, hero ? flank_point(u, tpos) : tpos, s.radius);
                u.path_index = 0;
                u.repath_in = 0.4f;
            }
            follow_path(u, s.speed * beat_speed * unit_speed_mult(u.owner) * (is_spearman(u.kind) ? 1.0f + 0.01f * float(config_.tannery.march_pct_per_level * march_level(u.owner)) : 1.0f) * (u.shield_broken > 0 ? kBrokenSpeedFactor : 1.0f) * (u.chill > 0 ? 0.5f : 1.0f) * god_pace(), dt);
            if (hero && u.kind == UnitKind::Shieldwall && distance(u.pos, tpos) < kWallTo) u.heading = std::atan2(tpos.y - u.pos.y, tpos.x - u.pos.x);  // shields front, whichever way the feet go
            return;
        }
    }
}

void Sim::separate_units() {
    // Units must not stack on one point. Every overlap adds a push to each unit; the pushes are summed,
    // softened and capped, then applied once. Resolving pair by pair at full strength made big crowds
    // vibrate: each unit was shoved by many neighbours in turn and walked back the next tick.
    std::vector<Unit*> list;
    list.reserve(units_.size());
    for (auto& [id, u] : units_)
        if (u.hp > 0) list.push_back(&u);
    std::vector<Vec2> push(list.size(), Vec2{0, 0});
    for (size_t i = 0; i < list.size(); ++i) {
        for (size_t j = i + 1; j < list.size(); ++j) {
            const Unit &a = *list[i], &b = *list[j];
            const float min_d = stats_of(a.kind).radius + stats_of(b.kind).radius;
            Vec2 d = b.pos - a.pos;
            if (std::abs(d.x) >= min_d || std::abs(d.y) >= min_d) continue;
            const float dist = length(d);
            if (dist >= min_d) continue;
            d = dist < 1e-4f ? Vec2{1, 0} : d * (1.0f / dist);
            const float p = (min_d - dist) * 0.25f;
            push[i] = push[i] + d * -p;
            push[j] = push[j] + d * p;
        }
    }
    constexpr float kMaxPush = 0.06f;  // metres per tick: a crowd drifts apart, it does not snap
    for (size_t i = 0; i < list.size(); ++i) {
        const float len = length(push[i]);
        if (len < 1e-5f) continue;
        if (len > kMaxPush) push[i] = push[i] * (kMaxPush / len);
        list[i]->pos = slide(list[i]->pos, push[i], stats_of(list[i]->kind).radius);
    }
    // Nor may one stand inside the Spartan, where it fills his whole view. Only the unit gives way, so what the
    // Spartan's own client predicts stays true.
    for (const auto& [hid, h] : heroes_) {
        if (!h.alive || (!in_maze(h.pos) && h.z - map_->ground_height(h.pos) > 1.5f)) continue;  // (not while he sails over)
        for (Unit* u : list) {
            const float radius = stats_of(u->kind).radius;
            const float min_d = radius + kHeroRadius + kBodyGap;
            const Vec2 d = u->pos - h.pos;
            const float dist = length(d);
            if (dist >= min_d) continue;
            const Vec2 away = dist < 1e-4f ? Vec2{std::cos(h.yaw), std::sin(h.yaw)} : d * (1.0f / dist);
            u->pos = slide(u->pos, away * std::min(min_d - dist, kBodyShove), radius);
        }
    }
}

// ---- buildings, economy, match ----------------------------------------------------

void Sim::tick_buildings(float dt) {
    for (auto& [id, b] : buildings_) {
        b.hurt = std::max(0.0f, b.hurt - dt);
        if (b.hp <= 0) continue;
        if (b.kind == BuildingKind::Standard) {
            b.kleos_in -= dt;
            if (b.kleos_in <= 0) {
                b.kleos_in += kStandardKleosPeriod;
                add_kleos(Faction::Sparta, 1);
            }
            continue;
        }
        if (b.kind == BuildingKind::Tower) {  // kleos_in doubles as the reload timer
            b.kleos_in -= dt;
            if (b.kleos_in > 0) continue;
            Hero* target = nullptr;
            float best = kTowerRange;
            for (auto& [hid, h] : heroes_) {
                if (!h.alive || spares(b.owner, h)) continue;
                const float d = distance(h.pos, b.pos);
                if (d >= best) continue;
                const Vec2 dir = normalized(h.pos - b.pos);
                if (map_->ray_distance(b.pos, dir, d) < d - 0.5f) continue;  // a wall is in the way
                best = d, target = &h;
            }
            if (!target) { b.kleos_in = 0.2f; continue; }
            b.kleos_in = kTowerPeriod;
            emit({Event::Type::Fire, b.id, b.owner, b.pos, normalized(target->pos - b.pos), int(best * 100.0f)});  // the far views' tracer
            const bool early = in_buildup() || config_.match_seconds - seconds_left_ < kTowerEarlySeconds;
            // bronze bolts punch through armor, but a shield turns them
            launch_at_hero(*target, b.pos, kTowerMuzzle, b.owner, kBoltCode, early ? kTowerDamageEarly : kTowerDamage, 0.15f, 100, false);
            continue;
        }
        if (b.build_left > 0) {
            b.build_left -= dt;
            continue;
        }
        if (b.queue.empty()) {
            b.sow_left = 0;
            continue;
        }
        if (b.sow_left <= 0) {
            b.sow_left = stats_of(b.queue.front()).sow_time;
            continue;
        }
        if (stillness_left_ > 0) continue;  // the Gods hold every field still
        b.sow_left -= dt;
        if (b.sow_left > 0) continue;
        Unit u;
        u.id = new_id();
        u.kind = b.queue.front();
        u.owner = b.owner;
        const float angle = float(spawn_counter_++) * 2.39996f;
        u.pos = map_->nearest_walkable(b.pos + direction_of(angle) * 3.2f);
        u.hp = stats_of(u.kind).hp + unit_hp_bonus(b.owner, u.kind);
        u.heading = angle;
        emit({Event::Type::UnitSown, u.id, b.owner, u.pos, {}, int(u.kind)});
        add_devotion(config_.gods.per_new_follower);  // a new follower for the Gods
        units_[u.id] = u;
        b.queue.pop_front();
        b.sow_left = 0;
    }
}

// Workers standing at a Theban-owned mine produce Bronze; the third worker at a mine is the last
// that adds anything. Everything else is a small flat trickle.
int Sim::workers_near(Vec2 at, float radius, uint32_t except, Faction who) const {
    int count = 0;
    for (const auto& [id, u] : units_)
        if (id != except && u.kind == UnitKind::Worker && u.hp > 0 && players_[u.owner].faction == who && distance(u.pos, at) <= radius) ++count;
    return count;
}

int Sim::workers_at(const Node& n, uint32_t except) const { return workers_near(n.pos, kMineRadius, except); }

float Sim::bronze_income() const {
    float income = config_.economy.tiered ? config_.economy.base_bronze : kBaseBronzePerSecond;
    for (const auto& [id, n] : nodes_)
        if (n.owner == Faction::Thebes) income += config_.economy.bronze_per_worker * float(std::min(workers_at(n), kWorkersPerMine));
    if (world_event_active(WorldEventKind::RichVein)) income *= float(config_.world_events.vein_pct) / 100.0f;
    return harvest_left_ > 0 ? income * float(config_.gods.harvest_income_pct) / 100.0f : income;
}

void Sim::tick_economy(float dt) {
    const float income = bronze_income();
    for (Player& p : players_) {
        if (p.faction == Faction::Athens) p.bronze += double(config_.athens.base_bronze * athens_mult() * dt);
        if (p.faction == Faction::Thebes) {
            p.bronze += double(income * dt);
            if (config_.economy.tiered) p.wood += double(wood_income(p.index) * dt);
        }
    }
}

// Workers within a Sawmill's yard cut wood: three at most per mill.
float Sim::wood_income(uint8_t player) const {
    const EconomyConfig& ec = config_.economy;
    if (!ec.tiered) return 0;
    float income = 0;
    for (const auto& [id, b] : buildings_)
        if (b.kind == BuildingKind::Sawmill && b.owner == player && b.hp > 0 && b.build_left <= 0)
            income += ec.wood_per_worker * float(std::min(workers_near(b.pos, ec.sawmill_radius), ec.workers_per_sawmill));
    return income;
}

bool Sim::can_make(const Building& b, UnitKind kind) const {
    if (b.owner < players_.size() && players_[b.owner].faction == Faction::Athens) {
        if (b.kind == BuildingKind::Workshop) return kind == UnitKind::Hoplite || (config_.economy.scarce && kind == UnitKind::Brute);  // Athens' champion
        return b.kind == BuildingKind::ToothField && (kind == UnitKind::Worker || kind == UnitKind::Trader || kind == UnitKind::Slinger);
    }
    if (b.kind == BuildingKind::Workshop) return false;
    if (!config_.economy.tiered) return b.kind == BuildingKind::ToothField;
    switch (b.kind) {
        case BuildingKind::ToothField: return kind == UnitKind::Runner || kind == UnitKind::Worker || kind == UnitKind::Trader;
        case BuildingKind::Barracks: return kind == UnitKind::Shieldwall || kind == UnitKind::Slinger;
        case BuildingKind::Pit: return kind == UnitKind::Brute || kind == UnitKind::Drummer;
        default: return false;
    }
}

// An idle worker walks to the nearest Theban mine with a free slot and stays there. Players can
// still move workers wherever they like; once idle somewhere useless they go back to work.
void Sim::assign_worker(Unit& u) {
    if (players_[u.owner].faction == Faction::Athens) {  // Athenian workers tend the Farms
        const Building* farm = nullptr;
        for (const auto& [bid, b] : buildings_) {
            if (b.kind != BuildingKind::Farm || b.owner != u.owner || b.hp <= 0 || b.build_left > 0) continue;
            const float r = config_.athens.tend_radius;
            int load = workers_near(b.pos, r, u.id, Faction::Athens);
            for (const auto& [uid, o] : units_)
                if (uid != u.id && o.kind == UnitKind::Worker && o.hp > 0 && o.order == Unit::Order::Move && distance(o.goal, b.pos) <= r && distance(o.pos, b.pos) > r) ++load;
            if (load >= config_.athens.workers_per_farm) continue;
            if (!farm || distance(u.pos, b.pos) < distance(u.pos, farm->pos)) farm = &b;
        }
        if (!farm || distance(u.pos, farm->pos) <= config_.athens.tend_radius) return;
        u.order = Unit::Order::Move;
        u.goal = map_->nearest_walkable(farm->pos + direction_of(float(u.id) * 2.1f) * 3.5f);
        u.path.clear();
        u.path_index = 0;
        u.repath_in = 0;
        return;
    }
    if (config_.economy.scarce) {  // a steady third of the workers cut wood: purses this small swing too fast to chase
        const float r = config_.economy.sawmill_radius;
        auto at_or_heading = [&](const Unit& o, Vec2 p) { return distance(o.pos, p) <= r || (o.order == Unit::Order::Move && distance(o.goal, p) <= r); };
        int workers = 0, cutting = 0;
        for (const auto& [uid, o] : units_) {
            if (o.kind != UnitKind::Worker || o.hp <= 0 || o.owner != u.owner) continue;
            ++workers;
            if (uid == u.id) continue;
            for (const auto& [bid, b] : buildings_)
                if (b.kind == BuildingKind::Sawmill && b.owner == u.owner && b.hp > 0 && b.build_left <= 0 && at_or_heading(o, b.pos)) { ++cutting; break; }
        }
        if (cutting < (workers + 1) / 3) {
            const Building* mill = nullptr;
            for (const auto& [bid, b] : buildings_) {
                if (b.kind != BuildingKind::Sawmill || b.owner != u.owner || b.hp <= 0 || b.build_left > 0) continue;
                int load = 0;
                for (const auto& [uid, o] : units_) load += uid != u.id && o.kind == UnitKind::Worker && o.hp > 0 && at_or_heading(o, b.pos);
                if (load >= config_.economy.workers_per_sawmill) continue;
                if (!mill || distance(u.pos, b.pos) < distance(u.pos, mill->pos)) mill = &b;
            }
            if (mill) {
                if (distance(u.pos, mill->pos) <= r) return;
                u.order = Unit::Order::Move;
                u.goal = map_->nearest_walkable(mill->pos + direction_of(float(u.id) * 2.1f) * 3.5f);
                u.path.clear();
                u.path_index = 0;
                u.repath_in = 0;
                return;
            }
        }
    } else if (config_.economy.tiered) {  // wood first while it is short of the gold
        const Player& pl = players_[u.owner];
        const Building* mill = nullptr;
        if (pl.wood < pl.bronze * 0.6 + 40.0) {
            for (const auto& [bid, b] : buildings_) {
                if (b.kind != BuildingKind::Sawmill || b.owner != u.owner || b.hp <= 0 || b.build_left > 0) continue;
                const float r = config_.economy.sawmill_radius;
                int load = workers_near(b.pos, r, u.id);
                for (const auto& [uid, o] : units_)
                    if (uid != u.id && o.kind == UnitKind::Worker && o.hp > 0 && o.order == Unit::Order::Move && distance(o.goal, b.pos) <= r && distance(o.pos, b.pos) > r) ++load;
                if (load >= config_.economy.workers_per_sawmill) continue;
                if (!mill || distance(u.pos, b.pos) < distance(u.pos, mill->pos)) mill = &b;
            }
        }
        if (mill) {
            if (distance(u.pos, mill->pos) <= config_.economy.sawmill_radius) return;
            u.order = Unit::Order::Move;
            u.goal = map_->nearest_walkable(mill->pos + direction_of(float(u.id) * 2.1f) * 3.5f);
            u.path.clear();
            u.path_index = 0;
            u.repath_in = 0;
            return;
        }
    }
    const Node* best = nullptr;
    int best_load = 0;
    for (const auto& [id, n] : nodes_) {
        if (n.owner != Faction::Thebes) continue;
        int load = workers_at(n, u.id);
        for (const auto& [uid, o] : units_)  // workers already heading there count too
            if (uid != u.id && o.kind == UnitKind::Worker && o.hp > 0 && o.order == Unit::Order::Move && distance(o.goal, n.pos) <= kMineRadius &&
                distance(o.pos, n.pos) > kMineRadius)
                ++load;
        if (load >= kWorkersPerMine) continue;
        if (!best || distance(u.pos, n.pos) < distance(u.pos, best->pos)) best = &n, best_load = load;
    }
    if (!best) return;
    if (distance(u.pos, best->pos) <= kMineRadius) return;  // already there
    const float angle = float(best_load) * 2.1f;
    u.order = Unit::Order::Move;
    u.goal = map_->nearest_walkable(best->pos + direction_of(angle) * 3.0f);
    u.path.clear();
    u.path_index = 0;
    u.repath_in = 0;
}

// A mine belongs to the Thebans while nobody has taken it. Theban units standing at a mine that is
// nobody's, with no hero there, claim it; the hero standing alone at a Theban mine raids it (the
// Thebans lose the income and Sparta earns Kleos). If both are there, nothing changes hands.
void Sim::tick_mines(float dt) {
    for (auto& [id, n] : nodes_) {
        bool theban = false, hero = false;
        for (const auto& [uid, u] : units_) theban |= u.hp > 0 && distance(u.pos, n.pos) <= kMineRadius;
        for (const auto& [hid, h] : heroes_) hero |= h.alive && distance(h.pos, n.pos) <= kMineRadius;
        const bool claiming = theban && !hero && n.owner != Faction::Thebes;
        const bool raiding = hero && !theban && n.owner == Faction::Thebes;
        if (!claiming && !raiding) {
            n.capture = std::max(0.0f, n.capture - 0.5f * dt);
            continue;
        }
        n.capture += dt;
        if (n.capture < (claiming ? kMineClaimTime : kMineRaidTime)) continue;
        n.capture = 0;
        n.owner = claiming ? Faction::Thebes : Faction::None;
        if (raiding) add_kleos(Faction::Sparta, kKleosMineRaid), intel_[2] += 1.0f;
        if (raiding)
            for (Player& q : players_)
                if (q.faction == Faction::Thebes && q.doctrine_left > 0 && q.doctrine == 3) q.doctrine_tally += 1;
        if (raiding)
            for (Player& q : players_)
                if (q.faction == Faction::Thebes && q.conduct) q.conduct_broken = kConductBrokenS;
        emit({Event::Type::MineChanged, n.id, uint32_t(n.owner), n.pos, {}, 0});
    }
}

void Sim::tick_match(float dt) {
    seconds_left_ -= dt;
    const bool sparta_goal = kleos_[size_t(Faction::Sparta)] >= config_.kleos_goal;
    const bool thebes_goal = kleos_[size_t(Faction::Thebes)] >= config_.kleos_goal;
    const bool merchant_goal = kleos_[size_t(Faction::Merchants)] >= config_.kleos_goal;
    const bool athens_goal = kleos_[size_t(Faction::Athens)] >= config_.kleos_goal;
    if (!sparta_goal && !thebes_goal && !merchant_goal && !athens_goal && seconds_left_ > 0) return;

    seconds_left_ = std::max(0.0f, seconds_left_);
    phase_ = kPhaseOver;
    const int s = kleos_[size_t(Faction::Sparta)], t = kleos_[size_t(Faction::Thebes)];
    winner_ = s == t ? Faction::None : (s > t ? Faction::Sparta : Faction::Thebes);
    // The gods want nothing to change: if the clock ran out before either side reached the goal, they win.
    // The merchants' Deed: profit. They win by reaching the goal ahead of both sides' Kleos.
    if (merchant_goal && kleos_[size_t(Faction::Merchants)] > std::max(s, t)) winner_ = Faction::Merchants;
    if (!sparta_goal && !thebes_goal && !merchant_goal && !athens_goal && has_gods()) winner_ = Faction::Gods;
    // The Athenian Deed is trade, and the race is the same: first to the goal, ahead of both sides' Kleos.
    if (athens_goal && kleos_[size_t(Faction::Athens)] > std::max(s, t) && winner_ != Faction::Merchants) winner_ = Faction::Athens;
    emit({Event::Type::MatchOver, 0, 0, {}, {}, int(winner_)});
}

}  // namespace gorgo::game
