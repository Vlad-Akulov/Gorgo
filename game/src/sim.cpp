#include "gorgo/game/sim.h"

#include <algorithm>
#include <cmath>

#include "sim_tuning.h"

namespace gorgo::game {

using namespace tuning;

namespace {

const UnitStats kStats[] = {
    {},                                                // index 0 unused
    {40, 10.5f, 0.4f, 10, 0.45f, 0.5f, 15, 1.5f, 1},     // runner: fast and fragile
    {60, 4.5f, 0.55f, 12, 0.9f, 0.6f, 30, 3.0f, 1},   // shieldwall: hold ground
    {400, 3.5f, 0.8f, 30, 1.4f, 0.8f, 60, 5.0f, 2},    // brute: slow anchor
    {40, 5.5f, 0.4f, 0, 1.0f, 0.5f, 12, 1.5f, 1},      // worker: mines Bronze, cannot fight
    {30, 7.5f, 0.4f, 11, 1.6f, 15.0f, 40, 2.5f, 2},    // slinger: fragile, hits from 15 m (needs a clear line)
    {80, 5.0f, 0.5f, 0, 1.0f, 0.5f, 70, 4.0f, 3},      // drummer: no attack, its beat speeds and strengthens the units near it
    {60, 5.5f, 0.45f, 0, 1.0f, 0.5f, 25, 3.0f, 2},     // trader: buys goods from the Spartan and carries them to the port
    {240, 7.5f, 0.5f, 24, 0.9f, 1.0f, 70, 3.0f, 3},    // mercenary (Guard): the Merchants' hired spear. Solid and hits hard
    {160, 4.5f, 0.55f, 10, 0.9f, 1.6f, 70, 4.5f, 1},   // pikeman (Hoplite): long pike, no shield, hits less hard than the spearman, tougher and dearer
    {200, 3.0f, 0.9f, 35, 3.5f, 55.0f, 80, 8.0f, 3},    // ballista: slow, outranges his 45 m throw, costs a bar of adamantium (guess)
    {110, 10.0f, 0.4f, 18, 0.55f, 0.6f, 40, 2.0f, 2},  // cutthroat: hired knife, fast and frail, quick strikes (slower than a hero, 12 m/s)
    {70, 5.5f, 0.45f, 0, 1.0f, 14.0f, 80, 4.0f, 3},    // Athenian priest: no blow; `reach` is how far he throws his slowing field
};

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
    const bool jumped = grounded && (in.buttons & kBtnJump) != 0;
    if (jumped) b.vz = kJumpSpeed;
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
    // The ram and the shield work anywhere; only a bash off the ground carries you forward. A jump on this very input
    // counts, and so does one that comes a moment after the bash: the two keys are rarely pressed on the same tick.
    const bool airborne = b.vz > 0.0f || b.z > map.ground_height(b.pos) + 0.05f;
    if (bash_down && !b.bash_held && b.bash_cd <= 0) {
        b.bash_cd = kBashPeriod;
        if (airborne) b.dash_left = kBashTime;
        out.bash_started = true;
    } else if (jumped && b.bash_cd > kBashPeriod - kBashJumpGrace) {
        b.dash_left = kBashTime;
    }
    b.bash_held = bash_down;
    out.vel = vel;
    return out;
}

const UnitStats& stats_of(UnitKind kind) { return kStats[size_t(kind)]; }

Sim::Sim(std::shared_ptr<const GameMap> map, const SimConfig& config) : map_(std::make_shared<GameMap>(*map)), config_(config) {
    pact_.left = config_.pact.first_s;
    for (float& w : oracle_wait_) w = config_.gods.pact_first_s;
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
    init_scenery();
    for (const Feature* f : map_->features_of("chokepoint")) gates_.push_back(map_->tile_center(f->tx, f->ty));
    world_rng_ = 0x9E3779B97F4A7C15ull ^ (uint64_t(config_.weapon_seed) * 0xBF58476D1CE4E5B9ull);
    ore_rng_ = world_rng_ * 0x94D049BB133111EBull | 1;
    ore_next_ = config_.adamant.ore_dig_s;
    pact_rng_ = world_rng_ ^ 0x6A09E667F3BCC908ull;  // every match rolls its own pacts
    tower_rng_ = world_rng_ ^ 0xBB67AE8584CAA73Bull;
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
    if (!config_.neutral_start && (faction == Faction::Thebes || faction == Faction::Athens || faction == Faction::Merchants)) p.toward[size_t(Faction::Sparta)] = Stance::Enemy;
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
            b.hp = tower ? config_.tower.hp : kToothFieldHp;
            if (tower) b.kleos_in = config_.tower.period;
            buildings_[b.id] = b;
        };
        // Laid out with its back to the Spartan's side, so the tower on his road never stands on a field: a city with him
        // to its west is the other hand of one with him to its east.
        const float hand = own && toward.x < 0 ? -1.0f : 1.0f;
        raise(BuildingKind::ToothField, start + Vec2{-4.0f * hand, -6.0f}, false);
        raise(BuildingKind::ToothField, start + Vec2{-4.0f * hand, 6.0f}, false);
        raise(BuildingKind::Farm, start + Vec2{-12.0f * hand, -2.0f}, false);
        raise(BuildingKind::Workshop, start + Vec2{4.0f * hand, 0.0f}, false);
        // Two towers, one on each side of the approach, as Thebes have.
            for (float lateral : {-13.0f, 13.0f}) raise(BuildingKind::Tower, start + toward * 12.0f + Vec2{-toward.y, toward.x} * lateral, true);
        if (config_.economy.scarce) {  // two to work the Farm, one to carry
            const uint8_t me = player.index;
            for (float dx : {-8.0f, -6.0f}) spawn_unit(me, UnitKind::Worker, map_->nearest_walkable(start + Vec2{dx * hand, 2.0f}));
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
            t.hp = config_.tower.hp;
            t.kleos_in = config_.tower.period;
            buildings_[t.id] = t;
        }
        if (config_.economy.scarce) {  // two workers and a runner
            const uint8_t me = player.index;
            for (float dy : {-2.0f, 2.0f}) spawn_unit(me, UnitKind::Worker, map_->nearest_walkable(start + Vec2{0.0f, dy}));
            spawn_unit(me, UnitKind::Runner, map_->nearest_walkable(start + Vec2{3.0f, 0.0f}));
        }
        if (config_.economy.tiered) raise_start_sawmill(uint8_t(players_.size() - 1), start, toward);
    }
    return uint8_t(players_.size() - 1);
}

// The Sawmill a city starts with: behind the village (away from the Spartan) where there is room for it, clear of the
// other buildings and of the mines.
void Sim::raise_start_sawmill(uint8_t player, Vec2 start, Vec2 toward) {
    const Vec2 side{-toward.y, toward.x};
    auto clear = [&](Vec2 at) {
        if (!map_->walkable(at)) return false;
        for (const auto& [id, b] : buildings_)
            if (distance(b.pos, at) < 2.0f * kToothFieldRadius + 1.0f) return false;
        for (const auto& [id, n] : nodes_)
            if (distance(n.pos, at) < kJobPick + 1.0f) return false;
        return true;
    };
    Vec2 at = map_->nearest_walkable(start);
    bool found = false;
    for (float out = 12.0f; out <= 28.0f && !found; out += 4.0f)
        for (float lateral : {0.0f, -8.0f, 8.0f, -16.0f, 16.0f}) {
            const Vec2 spot = start - toward * out + side * lateral;
            if (clear(spot)) { at = spot, found = true; break; }
        }
    Building b;
    b.id = new_id();
    b.kind = BuildingKind::Sawmill;
    b.faction = Faction::Thebes;
    b.owner = player;
    b.pos = at;
    b.hp = kToothFieldHp;
    buildings_[b.id] = b;
}

bool Sim::free_build(uint8_t player, BuildingKind kind) const {
    if (!config_.economy.tiered || player >= players_.size()) return false;
    const Faction f = players_[player].faction;
    if (kind == BuildingKind::Sawmill ? f != Faction::Thebes : kind != BuildingKind::ToothField || (f != Faction::Thebes && f != Faction::Athens)) return false;
    for (const auto& [id, b] : buildings_)
        if (b.owner == player && b.hp > 0 && b.kind == kind) return false;
    if (kind == BuildingKind::ToothField)
        for (const auto& [id, u] : units_)
            if (u.owner == player && u.kind == UnitKind::Worker && u.hp > 0) return false;
    return true;
}

bool Sim::stranded(uint8_t player) const {
    for (const auto& [id, u] : units_)
        if (u.owner == player && u.kind == UnitKind::Worker && u.hp > 0) return false;
    for (const auto& [id, b] : buildings_)
        if (b.owner == player && b.hp > 0 && b.kind == BuildingKind::ToothField && b.build_left <= 0) return false;
    return true;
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
    if (c.type == Command::Type::Stance) return set_stance(player_index, Faction(c.building & 0xFF), Stance((c.building >> 8) & 0xFF));
    if (c.type == Command::Type::Buy || c.type == Command::Type::Loot || c.type == Command::Type::Sell) return trade_command(player_index, c);
    if (c.type == Command::Type::Power && (c.building == kDealAccept || c.building == kDealRefuse)) return deal_reply(player_index, c.building == kDealAccept);
    if (c.type == Command::Type::Power) return god_command(player_index, c);
    if (c.type == Command::Type::Trade && c.building == kLoanAct && (p.faction == Faction::Thebes || p.faction == Faction::Athens)) return loan_reply(player_index);
    if (c.type == Command::Type::Trade && p.faction == Faction::Athens) return arms_policy_command(player_index, c);
    if (c.type == Command::Type::Trade) return p.faction == Faction::Thebes ? doctrine_command(player_index, c) : merchant_command(player_index, c);
    if (c.type == Command::Type::Disband) return disband_command(player_index, c);
    if (c.type == Command::Type::Escort) return escort_command(player_index, c);
    const bool orders_only = c.type == Command::Type::Move || c.type == Command::Type::AttackMove || c.type == Command::Type::Stop ||
                             c.type == Command::Type::Hold || c.type == Command::Type::Defend;
    if (p.faction != Faction::Thebes && p.faction != Faction::Athens && !(p.faction == Faction::Merchants && orders_only)) return CommandResult::NotAllowed;  // the Merchants steer their guards, nothing else
    if (c.type == Command::Type::Build && p.faction == Faction::Athens) return build_athenian(player_index, c);

    if (c.type == Command::Type::Rally) {
        const auto it = buildings_.find(c.building);
        if (it == buildings_.end() || it->second.owner != player_index || it->second.hp <= 0 || !raises_units(it->second.kind)) return CommandResult::Invalid;
        if (!std::isfinite(c.target.x) || !std::isfinite(c.target.y) || c.target.x < 0 || c.target.y < 0 || c.target.x >= map_->world_width() || c.target.y >= map_->world_height())
            return CommandResult::Invalid;
        it->second.rallies = distance(c.target, it->second.pos) > kToothFieldRadius + 1.0f;
        it->second.rally = c.target;
        return CommandResult::Ok;
    }

    if (c.type == Command::Type::Sow) {
        auto it = buildings_.find(c.building);
        if (it == buildings_.end() || !raises_units(it->second.kind)) return CommandResult::Invalid;
        Building& field = it->second;
        if (field.owner != player_index) return CommandResult::NotAllowed;
        if (!can_make(field, c.kind)) return CommandResult::Invalid;
        if (field.build_left > 0) return CommandResult::Invalid;  // still being raised
        if (c.kind < UnitKind::Runner || (c.kind > UnitKind::Ballista && c.kind != UnitKind::Priest) || c.kind == UnitKind::Guard) return CommandResult::Invalid;
        if (!unit_unlocked(player_index, c.kind)) return CommandResult::Locked;
        if (field.queue.size() >= kSowQueueMax) return CommandResult::QueueFull;
        const bool elite = config_.economy.scarce && price_of(c.kind, p.faction == Faction::Athens).adamant > 0;
        if (population(player_index) >= population_cap(player_index) + (elite ? size_t(config_.economy.scarce_elite_room) : 0)) return CommandResult::PopulationCap;
        // Tiered: the Barracks and Pit troops also cost wood (a third of the Bronze price: spears and shields are timber).
        const bool athenian = p.faction == Faction::Athens;
        UnitPrice price = price_of(c.kind, athenian);
        price.silver = price.silver * event_pct(WorldEventKind::Forge) / 100;  // Hephaestus' forge
        price.wood = price.wood * event_pct(WorldEventKind::Forge) / 100;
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
            if (c.building < 2 || c.building == 7 || c.building == 8 || c.building == 10 || c.building > 13) return CommandResult::Invalid;
            kind = BuildingKind(c.building);
            if (kind != BuildingKind::ToothField && !ec.tiered) return CommandResult::Invalid;
            if (kind == BuildingKind::Forge && !ec.scarce) return CommandResult::Invalid;  // only the scarce economy has raw ore
        }
        size_t fields = 0, of_kind = 0;
        bool near_own = false;
        for (const auto& [id, b] : buildings_) {
            if (!raises_units(b.kind) && b.kind != BuildingKind::Sawmill && b.kind != BuildingKind::Tannery && b.kind != BuildingKind::Forge && b.kind != BuildingKind::Library && b.kind != BuildingKind::House) continue;
            if (b.owner != player_index || b.hp <= 0) continue;
            if (b.kind == BuildingKind::ToothField) ++fields;
            if (b.kind == kind) ++of_kind;
            near_own |= distance(b.pos, c.target) <= kFieldReach;
        }
        for (const auto& [id, u] : units_) near_own |= u.owner == player_index && u.hp > 0 && distance(u.pos, c.target) <= kFieldReach;
        near_own |= distance(map_->start("thebes"), c.target) <= kFieldReach;  // a town with nothing left can still rebuild at home
        if (!near_own) return CommandResult::Invalid;
        if (kind == BuildingKind::ToothField && fields >= kMaxFields) return CommandResult::Invalid;
        if (kind == BuildingKind::Sawmill && int(of_kind) >= ec.max_sawmills) return CommandResult::Invalid;
        if ((kind == BuildingKind::Tannery || kind == BuildingKind::Forge || kind == BuildingKind::Library) && of_kind >= 1) return CommandResult::Invalid;
        if (kind == BuildingKind::House && int(of_kind) >= ec.max_houses) return CommandResult::Invalid;
        if (kind == BuildingKind::Barracks && int(of_kind) >= ec.max_barracks) return CommandResult::Invalid;
        if (kind == BuildingKind::Pit && int(of_kind) >= ec.max_pits) return CommandResult::Invalid;
        for (const auto& [id, b] : buildings_)
            if (b.hp > 0 && distance(b.pos, c.target) < 2.0f * kToothFieldRadius + 1.0f) return CommandResult::Invalid;  // not on top of something
        const double field = ec.scarce ? 6.0 : kFieldCost;
        double bronze = field, wood = 0;
        if (ec.tiered) {
            if (kind == BuildingKind::ToothField) bronze = field, wood = ec.field_wood;
            else if (kind == BuildingKind::Sawmill) bronze = ec.sawmill_bronze;
            else if (kind == BuildingKind::Forge) bronze = ec.forge_bronze, wood = ec.forge_wood;
            else if (kind == BuildingKind::Library) bronze = ec.library_bronze, wood = ec.library_wood;
            else if (kind == BuildingKind::House) bronze = ec.house_bronze, wood = ec.house_wood;
            else if (kind == BuildingKind::Tannery) bronze = config_.tannery.tannery_bronze, wood = config_.tannery.tannery_wood;
            else if (kind == BuildingKind::Barracks) {
                if (!ec.scarce && upgrade_level(player_index, Item::ShieldwallDrill) == 0) return CommandResult::Locked;  // the blueprint
                bronze = ec.barracks_bronze, wood = ec.barracks_wood;
            } else if (kind == BuildingKind::Tower) {
                bronze = ec.tower_bronze, wood = ec.tower_wood;
            } else {
                if (!ec.scarce && upgrade_level(player_index, Item::BruteDrill) == 0) return CommandResult::Locked;
                bronze = ec.pit_bronze, wood = ec.pit_wood;
            }
        }
        if (free_build(player_index, kind)) bronze = 0, wood = 0;
        const int bars = kind == BuildingKind::Tower || kind == BuildingKind::House ? 1 : 0;
        if (p.bronze < bronze || p.wood < wood || p.adamant < bars) return CommandResult::CannotAfford;
        p.bronze -= bronze;
        p.wood -= wood;
        p.adamant -= bars;
        Building b;
        b.id = new_id();
        b.kind = kind;
        b.faction = Faction::Thebes;
        b.owner = player_index;
        b.pos = c.target;
        b.hp = kind == BuildingKind::Tower ? config_.tower.hp : kToothFieldHp;
        if (kind == BuildingKind::Tower) b.kleos_in = config_.tower.period;
        b.build_left = build_time(kind);
        buildings_[b.id] = b;
        return CommandResult::Ok;
    }

    if (c.type == Command::Type::Hold || c.type == Command::Type::Defend) return posture_command(player_index, c);
    if (c.type != Command::Type::Move && c.type != Command::Type::AttackMove && c.type != Command::Type::Stop) return CommandResult::Invalid;
    if (c.units.empty() || c.units.size() > kMaxCommandUnits) return CommandResult::Invalid;
    if (c.type != Command::Type::Stop && (!std::isfinite(c.target.x) || !std::isfinite(c.target.y))) return CommandResult::Invalid;

    if (c.type == Command::Type::Stop && gaze() != 0) {  // eyes shut: they hold, and carry on with their orders after
        for (uint32_t id : c.units)
            if (const auto it = units_.find(id); it != units_.end() && it->second.owner == player_index) it->second.braced = true;
        return CommandResult::Ok;
    }
    if (c.type != Command::Type::Stop)
        for (uint32_t id : c.units)
            if (const auto it = units_.find(id); it != units_.end() && it->second.owner == player_index) it->second.braced = false;
    const bool deep = maze_ && in_maze(c.target);  // an order given on the Labyrinth's map moves only those below
    Vec2 target{std::clamp(c.target.x, 0.0f, map_->world_width() - 0.01f), std::clamp(c.target.y, 0.0f, map_->world_height() - 0.01f)};
    if (deep) target = {std::clamp(c.target.x, kMazeWorldX, kMazeWorldX + maze_->world_width() - 0.01f), std::clamp(c.target.y, 0.0f, maze_->world_height() - 0.01f)};
    // A mine, Sawmill or Farm takes as many Workers as it can use, whether they come together or one at a time: the rest
    // keep what they were doing, and the answer says it was full. (A builder queuing it for later is not counted yet.)
    const auto queues = [&](const Unit& u) {
        if (c.type == Command::Type::Stop || c.building != 1 || u.kind != UnitKind::Worker || deep) return false;
        const auto site = buildings_.find(u.job);
        return site != buildings_.end() && site->second.build_left > 0;
    };
    std::vector<uint32_t> surplus;
    if (c.type != Command::Type::Stop && !deep) {
        std::vector<uint32_t> now;
        for (uint32_t id : c.units)
            if (const Unit* u = find_unit(id); u && !queues(*u)) now.push_back(id);
        surplus = surplus_workers(player_index, now, target);
    }
    if (c.type != Command::Type::Stop) form_march(player_index, c.units);
    int applied = 0;
    for (uint32_t id : c.units) {
        if (std::find(surplus.begin(), surplus.end(), id) != surplus.end()) continue;
        Unit* u = find_unit(id);
        if (!u || u->owner != player_index) continue;  // not theirs: ignored, never an error that leaks what exists
        if (c.type != Command::Type::Stop && in_maze(u->pos) != deep) continue;  // no walking between the two
        // Shift on a builder: this is what it does after the site it is on, which it does not leave.
        if (queues(*u)) {
            const uint32_t job = job_at(player_index, target);
            if (job && job != u->job && u->next_jobs.size() < kMaxQueuedJobs && std::find(u->next_jobs.begin(), u->next_jobs.end(), job) == u->next_jobs.end())
                u->next_jobs.push_back(job), ++applied;
            if (job) continue;
        }
        u->next_jobs.clear();
        u->target = 0;
        u->resume_attack_move = false;
        u->hunting = false;  // an order from the player is followed as far as it goes
        u->spurn = 0;
        u->path.clear();
        u->path_index = 0;
        u->escort = 0;  // a new order ends the escort
        u->posture = Unit::Posture::Guard, u->anchored = u->returning = false;  // ... and any post: it stands where it ends up
        if (c.type == Command::Type::Stop) u->march = 0, u->march_cap = 0;
        u->job = 0;     // ... and the job
        const Faction city = players_[player_index].faction;
        if (u->kind == UnitKind::Trader && (city == Faction::Thebes || city == Faction::Athens || city == Faction::Merchants) && !deep) {
            if (c.type == Command::Type::Stop) set_route(*u, 0, false);
            else set_route(*u, place_at(player_index, target), c.building == 1);  // onto a place: trade there; elsewhere: just go
        }
        if (c.type == Command::Type::Stop) {
            u->order = Unit::Order::Idle;
        } else {
            u->order = c.type == Command::Type::Move ? Unit::Order::Move : Unit::Order::AttackMove;
            // A goal inside a wall, water or off the map would never be reached: aim at the nearest ground.
            u->goal = nearest_open(target);
            if (!deep && is_fighter(u->kind) && u->kind != UnitKind::Drummer) {
                // An order onto a monster is an order to kill it (standing beside one is not enough to notice it).
                float nearest = 1e30f;
                for (const auto& [beast, b] : beasts_) {
                    const float d = distance(target, b.pos);
                    if (b.hp > 0 && !in_maze(b.pos) && d <= beast_kind(b.kind).body + kBeastClick && d < nearest) nearest = d, u->target = beast;
                }
                if (!u->target) {  // or onto an enemy this city can see: Spartan or unit
                    nearest = 1e30f;
                    const auto consider = [&](uint32_t foe, uint8_t owner, Vec2 pos, float body) {
                        const float d = distance(target, pos);
                        if (players_[player_index].bot && truce_holds(player_index, owner)) return;  // a bot keeps the oath
                        if (hostile(player_index, owner) && !in_maze(pos) && d <= body + kFoeClick && d < nearest && city_sees(player_index, pos))
                            nearest = d, u->target = u->ordered = foe, u->post = pos;
                    };
                    for (const auto& [hid, h] : heroes_)
                        if (h.alive) consider(hid, h.owner, h.pos, kHeroRadius);
                    for (const auto& [uid, o] : units_)
                        if (o.hp > 0) consider(uid, o.owner, o.pos, stats_of(o.kind).radius);
                    if (u->target) u->resume_attack_move = c.type == Command::Type::AttackMove;
                }
                if (u->target) u->order = Unit::Order::Attack;
            }
            if (u->kind == UnitKind::Worker && !deep) {
                u->job = job_at(player_index, target);
                Vec2 pos;
                float reach = 0;
                if (u->job && job_spot(*u, pos, reach)) {
                    // To the side it was sent to, close enough to work from; sent onto the thing itself, round it, not on one point.
                    const float d = distance(pos, target);
                    const Vec2 off = d >= kWorkRing ? (target - pos) * (std::min(d, reach - kArriveRadius) / d)
                                                    : direction_of(float(u->id) * 2.1f) * kWorkRing;
                    u->goal = nearest_open(pos + off);
                }
            }
            if (u->route[1] == kOreRun || u->route[1] == kFireRun) {
                if (Vec2 at; ore_stop(*u, at)) u->goal = nearest_open(at);
            } else if (u->route[0]) {
                u->goal = nearest_open(place_pos(u->route[u->leg] == kForgeOrPort ? u->route[0] : u->route[u->leg]));
            }
            u->stall = 0;
            u->stall_clock = 0;
            u->stall_ref = u->pos;
            u->repath_in = 0;
        }
        ++applied;
    }
    if (!surplus.empty()) return CommandResult::QueueFull;  // some found no room (any others have their order)
    return applied > 0 ? CommandResult::Ok : CommandResult::Invalid;
}

// Hold: stand on the spot where it is. Defend: go to the spot clicked and fight whatever comes near it. Only fighters
// take these; whoever else is picked keeps its order.
CommandResult Sim::posture_command(uint8_t player_index, const Command& c) {
    const bool hold = c.type == Command::Type::Hold;
    if (c.units.empty() || c.units.size() > kMaxCommandUnits) return CommandResult::Invalid;
    if (!hold && (!std::isfinite(c.target.x) || !std::isfinite(c.target.y))) return CommandResult::Invalid;
    const bool deep = !hold && maze_ && in_maze(c.target);
    if (!hold) form_march(player_index, c.units);
    int applied = 0;
    for (uint32_t id : c.units) {
        Unit* u = find_unit(id);
        if (!u || u->owner != player_index || !is_fighter(u->kind)) continue;
        if (!hold && in_maze(u->pos) != deep) continue;
        u->posture = hold ? Unit::Posture::Hold : Unit::Posture::Defend;
        u->target = 0;
        u->resume_attack_move = u->hunting = u->braced = false;
        u->escort = 0;
        if (hold) u->march = 0;
        u->path.clear(), u->path_index = 0, u->repath_in = 0;
        u->stall = u->stall_clock = 0, u->stall_ref = u->pos;
        u->anchored = true;
        if (hold) {
            u->order = Unit::Order::Idle, u->anchor = u->pos, u->returning = false;
        } else {
            Vec2 spot{std::clamp(c.target.x, 0.0f, map_->world_width() - 0.01f), std::clamp(c.target.y, 0.0f, map_->world_height() - 0.01f)};
            if (deep) spot = {std::clamp(c.target.x, kMazeWorldX, kMazeWorldX + maze_->world_width() - 0.01f), std::clamp(c.target.y, 0.0f, maze_->world_height() - 0.01f)};
            u->anchor = u->goal = nearest_open(spot);
            u->order = Unit::Order::Move, u->returning = true;
        }
        ++applied;
    }
    return applied > 0 ? CommandResult::Ok : CommandResult::Invalid;
}

// Fighters walk with a city's Trader (their own or the other city's) until it dies or they get another order.
// c.building = the Trader's unit id.
CommandResult Sim::escort_command(uint8_t player_index, const Command& c) {
    const Faction f = players_[player_index].faction;
    if (f != Faction::Thebes && f != Faction::Athens && f != Faction::Merchants) return CommandResult::NotAllowed;
    const Unit* cart = find_unit(c.building);
    if (!cart || cart->kind != UnitKind::Trader || cart->hp <= 0 || cart->owner >= players_.size()) return CommandResult::Invalid;
    const Faction theirs = players_[cart->owner].faction;
    // (Corinth's hired blades ride with their own chariots only.)
    if (f == Faction::Merchants ? cart->owner != player_index : theirs != Faction::Thebes && theirs != Faction::Athens) return CommandResult::Invalid;
    int applied = 0;
    for (uint32_t id : c.units) {
        Unit* u = find_unit(id);
        if (!u || u->owner != player_index || !is_fighter(u->kind)) continue;
        u->escort = cart->id;
        u->posture = Unit::Posture::Guard, u->anchored = u->returning = false;
        u->order = Unit::Order::Idle;
        u->target = 0;
        u->hunting = false;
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
    const bool shield = u.kind == UnitKind::Shieldwall;  // it stays close, so that the cart is covered
    if (u.order == Unit::Order::Attack && !(shield && distance(u.pos, cart->pos) > kShieldAura)) return;  // busy defending it
    if (u.order == Unit::Order::Attack) u.order = Unit::Order::Idle, u.target = 0;
    if (distance(u.pos, cart->pos) <= (shield ? 2.5f : kEscortSlack)) return;
    if (u.order == Unit::Order::Idle || distance(u.goal, cart->pos) > (shield ? 1.5f : kEscortRepath)) {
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
        if (f != Faction::Thebes || k >= 11 || best_units_[k] <= start_units_[k]) continue;
        --best_units_[k];
        const int halves = config_.trade.goals.unit_halves[k], before = growth_halves_ / 2;
        growth_halves_ -= halves;
        add_kleos(Faction::Thebes, growth_halves_ / 2 - before, "unit disbanded (growth taken back)", KleosFrom::Holdings);
    }
    return gone > 0 ? CommandResult::Ok : CommandResult::Invalid;
}

// ---- the tick ------------------------------------------------------------------

void Sim::tick() {
    if (phase_ != kPhaseRunning) return;
    const float dt = float(1.0 / config_.tick_hz);
    ++tick_count_;
    path_turns_ = kPathsPerTick;
    refresh_blocks();
    for (auto& [id, h] : heroes_) tick_hero(h, dt);
    tick_projectiles(dt);
    tick_fields(dt);
    tick_units(dt);
    tick_status(dt);
    const bool swine = pigs();  // nobody works, keeps watch or takes a mine as a pig
    tick_standards(dt);
    tick_relic(dt);
    log_relic();
    if (!swine) tick_buildings(dt), tick_mines(dt);
    tick_trade(dt);
    tick_objectives(dt);
    tick_scenery(dt);
    tick_world_events(dt);
    tick_great_works(dt);
    tick_returns(dt);
    tick_theban_goals(dt);
    tick_gods(dt);
    if (hades_open()) tick_hades(dt);
    tick_blockade(dt);
    tick_merchants(dt);
    if (!swine) tick_athens(dt);
    tick_rations(dt);
    tick_pact(dt);
    tick_loans(dt);
    tick_doctrine(dt);
    if (!swine) tick_tannery(dt), tick_ore(dt);
    tick_economy(dt);
    tick_prizes();
    tick_match(dt);

    for (auto it = units_.begin(); it != units_.end();) it = it->second.hp <= 0 ? units_.erase(it) : std::next(it);
    for (auto it = buildings_.begin(); it != buildings_.end();) it = it->second.hp <= 0 ? buildings_.erase(it) : std::next(it);
}

// What the mines and standing buildings take up of the ground this tick.
void Sim::refresh_blocks() {
    std::vector<GameMap::Block> blocks;
    blocks.reserve(buildings_.size() + nodes_.size());
    for (const auto& [id, b] : buildings_) {
        const bool athens = b.owner < players_.size() && players_[b.owner].faction == Faction::Athens;
        if (b.hp > 0) GameMap::add_building_blocks(blocks, int(b.kind), athens, b.pos);
    }
    const auto put = [&](int kind, Vec2 at) { GameMap::add_building_blocks(blocks, kind, false, at); };
    for (const auto& [id, n] : nodes_) put(0, n.pos);
    for (const auto& [id, s] : shrines_) put(GameMap::kShrine, s.pos);
    for (const TradePost& p : posts_) put(GameMap::kTradePost, p.pos);
    for (const Beacon& b : beacons_) put(GameMap::kWatchFire, b.pos);
    for (const Stone& s : stones_) put(GameMap::kRiddleStone, s.pos);
    if (shop_.exists()) put(GameMap::kExchange, shop_.pos);
    for (const MazePortal& p : portals_) put(GameMap::kMazeGate, p.surface);
    for (const WorldEvent& we : world_events_) {
        if (we.kind == WorldEventKind::WolfPack) put(GameMap::kWolfDen, we.pos);
        if (we.kind == WorldEventKind::MarketDay) put(GameMap::kFair, we.pos);
    }
    map_->set_blocks(std::move(blocks));
}

void Sim::corinth_carry(double silver, KleosWhy why) {
    merchant_.kleos_carry += silver;
    if (config_.kleos_log && silver != 0)
        kleos_log_.push_back({match_elapsed(), Faction::Merchants, silver / std::max(1, config_.merchants.silver_per_kleos), silver, 0, KleosFrom::Trade, why.what, why.other, why.item});
}

void Sim::add_kleos(Faction f, int amount, KleosWhy why, KleosFrom from) {
    // All three watch-fires lit: only Thebes earn. All three Standards up: only Sparta does. Both at once cancel.
    const bool fires = all_fires_lit(), banners = all_standards_up();
    const bool refused = amount > 0 && fires != banners && f != (fires ? Faction::Thebes : Faction::Sparta);
    if (config_.kleos_log && amount != 0) {
        if (why.what)
            kleos_log_.push_back({match_elapsed(), f, double(refused ? 0 : amount), 0, refused ? amount : 0, from, why.what, why.other, why.item});
        else if (refused)  // the silver was entered as it came in: take back what it never became
            kleos_log_.push_back({match_elapsed(), f, double(-amount), 0, amount, from, "silver that paid nothing (every other side was shut out)", Faction::None, nullptr});
    }
    if (refused) return;
    kleos_[size_t(f)] += amount;
    kleos_from_[size_t(f)][size_t(from)] += amount;
}

uint32_t Sim::spawn_unit(uint8_t owner, UnitKind kind, Vec2 pos) {
    Unit u;
    u.id = new_id();
    u.kind = kind;
    u.owner = owner;
    u.pos = map_->nearest_walkable(pos);
    u.hp = stats_of(kind).hp;
    u.chariot = kind == UnitKind::Trader && owner < players_.size() && players_[owner].faction == Faction::Merchants;
    units_[u.id] = u;
    return u.id;
}

void Sim::damage_hero_for_tests(uint32_t hero_id, int amount) {
    if (auto it = heroes_.find(hero_id); it != heroes_.end()) damage_hero(it->second, amount);
}

size_t Sim::population(uint8_t player) const {
    size_t n = 0;
    const bool city = player < players_.size() && (players_[player].faction == Faction::Thebes || players_[player].faction == Faction::Athens);
    for (const auto& [id, u] : units_) n += u.owner == player && u.hp > 0 && !(city && is_hired(u.kind));  // hired guards are not citizens
    for (const auto& [id, b] : buildings_)
        if (raises_units(b.kind) && b.owner == player) n += b.queue.size();
    return n;
}

size_t Sim::population_cap(uint8_t player) const {
    int houses = 0;
    for (const auto& [id, b] : buildings_) houses += b.kind == BuildingKind::House && b.owner == player && b.hp > 0 && b.build_left <= 0;
    return population_cap() + size_t(boon(player, PactBoon::PopRoom) + houses * config_.economy.house_room);
}

size_t Sim::population_cap() const { return config_.economy.scarce ? size_t(config_.economy.scarce_pop_cap) : size_t(kPopCap); }

// How near the closest thing that would hurt a Spartan standing at `p` is.
float Sim::foe_distance(Vec2 p) const {
    float d = 1e9f;
    for (const auto& [id, u] : units_)
        if (u.hp > 0) d = std::min(d, distance(u.pos, p));
    for (const auto& [id, b] : beasts_)
        if (b.hp > 0) d = std::min(d, distance(b.pos, p));
    for (const auto& [id, b] : buildings_)
        if (b.hp > 0 && b.kind == BuildingKind::Tower && b.faction == Faction::Thebes) d = std::min(d, distance(b.pos, p));
    return d;
}

Vec2 Sim::spawn_anchor(uint8_t owner, int place) const {
    const Vec2 home = map_->start("sparta") + Vec2{2.0f * float(owner), 0};
    if (place == 2 && port_.exists()) return port_.pos;
    if (place == 3 && shop_.exists()) return shop_.pos;
    if (place != 4) return home;
    Vec2 best = home;  // the edge of the map: whichever stretch of it is quietest
    float room = -1;
    const float w = map_->world_width(), h = map_->world_height();
    for (const float t : {0.25f, 0.5f, 0.75f})
        for (const Vec2 p : {Vec2{12.0f, h * t}, Vec2{w - 12.0f, h * t}, Vec2{w * t, 12.0f}, Vec2{w * t, h - 12.0f}}) {
            const Vec2 q = map_->nearest_walkable(p);
            const float d = std::min(foe_distance(q), 200.0f);
            if (d > room) best = q, room = d;
        }
    return best;
}

// Clear ground at or around `anchor` that he can walk home from: not in rock, water or a building, and as far from foes
// as the nearest ring allows.
Vec2 Sim::spawn_near(Vec2 anchor, Vec2 home, float& room) const {
    Vec2 best = map_->nearest_walkable(anchor);
    room = -1;
    for (const float ring : {0.0f, 7.0f, 18.0f, 32.0f, 50.0f, 90.0f, 130.0f}) {
        for (int i = 0; i < (ring > 0 ? 8 : 1); ++i) {
            const float a = float(i) * 0.785398f;
            const Vec2 p = map_->push_out(map_->nearest_walkable(anchor + Vec2{std::cos(a), std::sin(a)} * ring), kHeroRadius + 0.3f);
            if (!map_->walkable(p) || map_->in_solid(p)) continue;
            const float d = foe_distance(p);
            if (d > room && !map_->find_path(p, home).empty()) best = p, room = d;
        }
        if (room >= kSpawnClear) break;
    }
    return best;
}

// The place he chose; with none chosen, home if it is clear, else the quietest of them all. An army parked on one spot
// cannot catch him again and again.
Vec2 Sim::spartan_spawn(uint8_t owner, int place) const {
    const Vec2 home = map_->nearest_walkable(spawn_anchor(owner, 1));
    float room = 0;
    if (place >= 1 && place <= kSpawnPlaces) return spawn_near(spawn_anchor(owner, place), home, room);
    Vec2 best = home;
    float most = -1;
    for (int p = 1; p <= kSpawnPlaces; ++p) {
        const Vec2 at = spawn_near(spawn_anchor(owner, p), home, room);
        if (p == 1 && room >= kSpawnClear) return at;
        if (room > most) best = at, most = room;
    }
    return best;
}

uint8_t Sim::spawn_danger(uint8_t owner) const {
    uint8_t mask = 0;
    for (int p = 1; p <= kSpawnPlaces; ++p)
        if (foe_distance(map_->nearest_walkable(spawn_anchor(owner, p))) < kSpawnClear) mask |= uint8_t(1 << (p - 1));
    return mask;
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
            h.pos = spartan_spawn(h.owner, h.spawn_choice);
            h.vel = {};
            h.z = in_maze(h.pos) ? 0.0f : map_->ground_height(h.pos), h.vz = 0;
            h.shield = kRespawnShield;
            emit({Event::Type::HeroRespawned, h.id, h.owner, h.pos, {}, 0});
        }
        return;
    }
    h.since_hurt += dt;
    if (relic_blesses(h.owner) && h.since_hurt >= config_.objectives.relic_sparta_calm_s && h.hp < hero_max_hp(h.owner)) {
        h.relic_acc += config_.objectives.relic_sparta_heal * dt;
        const int whole = int(h.relic_acc);
        if (whole > 0) h.hp = std::min(hero_max_hp(h.owner), h.hp + whole), h.relic_acc -= float(whole);
    }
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
        if (pigs() && !in_maze(h.pos)) h.input.buttons &= kBtnJump;  // a pig can walk and hop
        if (h.stone > 0) h.input.buttons = 0;
        HeroBody body{h.pos, h.z, h.vz, h.dash_left, h.bash_cd, h.bash_held};
        const HeroStep r = hero_step_in(*map_, maze_.get(), body, with_speed(h.input, hero_speed_pct(h)), dt);
        h.pos = body.pos, h.z = body.z, h.vz = body.vz, h.dash_left = body.dash_left, h.bash_cd = body.bash_cd, h.bash_held = body.bash_held;
        h.vel = r.vel;
        bash |= r.bash_started;
    }
    if (steps == 0) h.vel = {};  // nothing to apply: stand still, buttons stay held
    h.stone = std::max(0.0f, h.stone - dt);
    if (h.stone <= 0 && gaze() == 2 && !in_maze(h.pos) && std::hypot(h.vel.x, h.vel.y) > 1.0f) h.stone = config_.world_events.stone_hero_s;
    const HeroInput& in = h.input;
    h.yaw = yaw_to_radians(in.yaw);
    h.pitch = float(in.pitch) * (kPi / 2.0f / 32767.0f);
    h.guarding = (in.buttons & kBtnBash) != 0 && h.dash_left <= 0;
    h.guard_for = (in.buttons & kBtnBash) != 0 ? h.guard_for + dt : 0;  // from the press, the bash's dash included
    h.javelin_cd = std::max(0.0f, h.javelin_cd - dt);
    h.plant_cd = std::max(0.0f, h.plant_cd - dt);

    const bool next_down = (in.buttons & kBtnNextWeapon) != 0;
    if (next_down && !h.next_weapon_was_down) cycle_weapon(h);
    h.next_weapon_was_down = next_down;
    h.combo_left = std::max(0.0f, h.combo_left - dt);
    if (!tick_bow(h, (in.buttons & kBtnFire) != 0, dt) && (in.buttons & kBtnFire) && h.javelin_cd <= 0 && !h.guarding) {  // no throwing from behind the shield
        use_weapon(h);
    }
    if (bash) bash_hit(h);
    const bool plant_down = (in.buttons & kBtnPlant) != 0;
    if (plant_down && !h.plant_was_down && !in_maze(h.pos)) plant_standard(h);
    h.plant_was_down = plant_down;
    // Out of the Labyrinth, by whatever way (a gate, the way out, death): the gates are barred for a while.
    h.below_cd = std::max(0.0f, h.below_cd - dt);
    if (h.was_below && !in_maze(h.pos)) h.below_cd = config_.maze_rest_s;
    h.was_below = in_maze(h.pos);
    const bool use_down = (in.buttons & kBtnUse) != 0;
    if (use_down && !h.use_was_down) use_portal(h);
    h.use_was_down = use_down;
}

void Sim::set_maze(std::shared_ptr<const GameMap> maze, std::vector<MazePortal> portals) {
    maze_ = std::move(maze);
    portals_ = std::move(portals);
    choose_way_home();
    std::erase_if(sites_, [](const Site& s) { return s.kind == SiteKind::Mouth; });
    for (const MazePortal& m : portals_) {
        Site s;
        s.id = new_id();
        s.kind = SiteKind::Mouth;
        s.pos = m.surface;
        sites_.push_back(s);
    }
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
        if (!inside && h.below_cd > 0) return;
        h.pos = inside ? way_home_ : p.inside;  // whichever gate he takes below, there is one way up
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
    if (!in_maze(h.pos)) {  // on the surface javelins are real projectiles
        launch_projectile(h, w, std::atan2(dir.y, dir.x), damage_pct);
        return;
    }
    // Inside the Labyrinth javelins are still instant rays, against the Labyrinth's own walls.
    const float wall = sight(h.pos, dir, javelin_range(h.owner));

    struct Hit {
        float t = 0;
        uint32_t id = 0;
        bool unit = false;
        bool beast = false;
        bool boss = false;
    };
    std::vector<Hit> hits;
    auto consider = [&](uint32_t id, Vec2 center, float radius, bool is_unit, bool is_beast = false, bool is_boss = false) {
        const Vec2 v = center - h.pos;
        const float t = dot(v, dir);
        if (t < 0 || t > wall) return;
        const float perp = std::fabs(v.x * dir.y - v.y * dir.x);
        const float reach = radius + 0.25f;  // a little forgiveness
        if (perp > reach) return;
        hits.push_back({std::max(0.0f, t - std::sqrt(reach * reach - perp * perp)), id, is_unit, is_beast, is_boss});
    };
    for (auto& [id, u] : units_)
        if (u.hp > 0 && !friendly(h.owner, u.owner)) consider(id, u.pos, hit_radius(u), true);
    for (auto& [id, b] : buildings_)
        if (b.hp > 0 && b.faction == Faction::Thebes && !friendly(h.owner, b.owner)) consider(id, b.pos, kToothFieldRadius, false);

    for (auto& [id, b] : beasts_)
        if (b.hp > 0) consider(id, b.pos, beast_radius(b), false, true);

    if (maze_ && boss_.alive && boss_.hp > 0) consider(kMinotaurEventId, boss_.pos, 0.9f, false, false, true);
    std::stable_sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.t < b.t; });

    // It stops in the first it meets; a piercing one goes on through men and beasts, as on the surface. A shield's aura,
    // a building and the Minotaur stop it.
    size_t struck = 0;
    bool stopped = false;
    while (struck < hits.size() && !stopped && int(struck) < (w.effect == WeaponEffect::Pierce ? tuning::kPierceMax : 1)) {
        const Hit& hit = hits[struck++];
        stopped = hit.unit ? shielded(units_.at(hit.id)) : !hit.beast;
    }
    const bool passes = w.effect == WeaponEffect::Pierce && !stopped && int(struck) < tuning::kPierceMax;
    const Hit last = struck > 0 && !passes ? hits[struck - 1] : Hit{wall};
    const float travelled = last.t;
    emit({Event::Type::Fire, h.id, h.owner, h.pos, dir, int(travelled * 100.0f)});
    const int dmg = javelin_damage(h.owner) * damage_pct / 100;
    const Vec2 at = h.pos + dir * travelled;
    const uint32_t end_id = struck > 0 ? hits[struck - 1].id : 0;  // (what it struck last is not burst on twice)
    const bool turned = struck > 0 && hits[struck - 1].unit && shielded(units_.at(end_id));
    if (blessed(h.owner, PactBoon::Thunder)) {  // Zeus' Javelins strike down here too: where the throw ends, hit or not
        const bool boss_struck = struck > 0 && hits[struck - 1].boss;
        splash(at, config_.world_events.thunder_radius, dmg, {w.base, WeaponEffect::None}, h.owner, turned ? 0 : end_id, false);
        if (maze_ && boss_.alive && boss_.hp > 0 && !boss_struck && distance(boss_.pos, at) <= config_.world_events.thunder_radius + 0.9f) hit_boss(dmg, h.owner);
        emit({Event::Type::ProjLand, 0, 8, at, {}, 100});
    }
    for (size_t i = 0; i < struck; ++i) {
        const Hit& hit = hits[i];
        if (hit.boss) {
            strike_boss(w, dmg, h.owner);
        } else if (hit.beast) {
            const auto it = beasts_.find(hit.id);
            if (it != beasts_.end() && it->second.hp > 0)
                strike_beast(hit.id, w, dmg, dir, h.owner, it->second.kind == kHydra ? hydra_head_toward(it->second, h.pos, dir) : -1);
        } else if (hit.unit) {
            const auto it = units_.find(hit.id);
            if (it != units_.end() && it->second.hp > 0 && !shielded(it->second)) apply_weapon_hit(it->second, w, dmg, dir, h.owner, false);  // backs and the weapon's effect
        } else if (const auto it = buildings_.find(hit.id); it != buildings_.end()) {
            damage_building(it->second, dmg, h.owner);
        }
    }
    if (w.effect == WeaponEffect::Whirl) splash(at, kWhirlRadius, dmg * kWhirlPct / 100, w, h.owner, end_id, true);
}

void Sim::bash_hit(Hero& h) {
    const Vec2 dir = direction_of(h.yaw);
    bashes_.push_back({h.id, h.pos, dir, kBashReach, bash_damage(h.owner)});
    for (auto& [id, u] : units_) {
        if (u.hp <= 0 || friendly(h.owner, u.owner)) continue;
        const Vec2 v = u.pos - h.pos;
        const float d = length(v);
        if (d > kBashReach + hit_radius(u) || dot(normalized(v), dir) < 0.35f) continue;
        u.pos = slide(u.pos, dir * kBashKnockback, stats_of(u.kind).radius);
        u.path.clear();
        if (is_spearman(u.kind)) {  // rammed: stunned and spun round, so its back is to the Spartan
            u.shield_broken = u.stun = kShieldBreakTime;
            u.heading = std::atan2(dir.y, dir.x);
        }
        damage_unit(u, bash_damage(h.owner), h.owner);  // a shield does not help against being rammed
    }
    for (auto& [id, b] : beasts_) {  // a bash up close sears the Hydra's stumps shut, and scatters a Spartos's bones
        if ((b.kind != kHydra && b.pile <= 0) || b.hp <= 0 || in_maze(b.pos) != in_maze(h.pos)) continue;
        const Vec2 v = b.pos - h.pos;
        if (length(v) > kBashReach + beast_radius(b) || dot(normalized(v), dir) < 0.35f) continue;
        if (b.kind == kHydra) sear_hydra(b);
        else scatter_bones(b, h.owner);
    }
}

void Sim::plant_standard(Hero& h) {
    Player& p = players_[h.owner];
    if (h.plant_cd > 0 || p.banner != Banner::Carried || p.standards >= kMaxStandards) return;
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
    for (const Player& q : players_)  // a Standard is an act of war on the cities; it claims nothing of Corinth's
        if (q.faction != Faction::Merchants) provoke(q.index, h.owner);
    ++p.standards;
    p.banner = Banner::None;
    b.row = new_id();
    emit({Event::Type::StandardPlanted, b.id, h.owner, b.pos, {}, 0});
    if (standard_claim(b) == Claim::Mine) pact_progress(h.owner, PactTask::MineStandard);
    buildings_[b.id] = b;
}

void Sim::damage_unit(Unit& u, int amount, uint8_t attacker_player) {
    if (u.stone > 0) amount *= 2;  // stone breaks
    if (u.hp <= 0 || friendly(attacker_player, u.owner)) return;
    if (favoured(attacker_player, Favour::Ares)) amount = amount * (100 + config_.trade.ares_pct) / 100;
    if (favoured(u.owner, Favour::Athena) && amount > 0) amount = std::max(1, amount * (100 - config_.trade.athena_pct) / 100);
    if (amount > 0 && in_gate(u.pos)) amount = std::max(1, amount * (100 - config_.scenery.gate_cut_pct) / 100);
    if (u.kind == UnitKind::Trader && u.owner < players_.size() && players_[u.owner].faction == Faction::Merchants) caravan_struck(attacker_player, u.owner);  // (before the blow sours them)
    provoke(u.owner, attacker_player);
    if (untouchable(u)) {  // nor its carts (b = who struck, so that they are told why)
        emit({Event::Type::Hit, u.id, attacker_player, u.pos, {}, kHitWarded});
        return;
    }
    if (attacker_player < players_.size() && players_[attacker_player].faction == Faction::Sparta && u.owner < players_.size() && players_[u.owner].faction != Faction::Merchants) {
        if (players_[u.owner].faction == Faction::Thebes) intel_[0] += float(amount);  // the Thebes' scouts are watching
        if (doctrine_of(u.owner) == 1) {  // Phalanx
            const int blunted = std::max(1, amount * config_.doctrine.phalanx_taken_pct / 100);
            players_[u.owner].doctrine_tally += float(std::max(0, std::min(amount, u.hp) - blunted));
            amount = blunted;
        }
    }
    if (is_spearman(u.kind)) amount = std::max(1, amount * (100 - config_.tannery.armour_pct_per_level * armour_level(u.owner)) / 100);  // leather from the Tannery
    if (u.kind == UnitKind::Trader && amount > 0 && blessed(u.owner, PactBoon::Crown)) amount = std::max(1, amount * config_.world_events.crown_pct / 100);
    u.hp -= amount;
    u.hurt = 0.15f;
    if (u.chariot && amount > 0 && attacker_player < players_.size()) u.limp = config_.merchants.chariot_limp_s;  // a wounded horse (not plague or cold)
    emit({Event::Type::Hit, u.id, attacker_player, u.pos, {}, amount});
    if (u.hp <= 0) {
        if (hades_open()) add_shade(u);
        refund(u);
        cheat_death(u);
        bury(u.pos);
        if (u.kind == UnitKind::Trader) {  // the owner's news says who did it (0: a beast, fire, the gods) and what went with it
            const float by = attacker_player < players_.size() ? float(int(players_[attacker_player].faction)) : 0.0f;
            emit({Event::Type::Raided, u.id, u.owner, u.pos, {by, 0}, u.cargo + u.timber});
        }
        if (u.bar && attacker_player < players_.size() && players_[attacker_player].faction != Faction::Merchants && players_[attacker_player].adamant < 255) {
            players_[attacker_player].adamant = std::min(255, players_[attacker_player].adamant + u.bar);  // finished bars are loot
            u.bar = 0;
            emit({Event::Type::Adamant, kBarRobbed, attacker_player, u.pos, {}, int(players_[u.owner].faction)});
        }
        // A city that cuts down an enemy's loaded Trader keeps the load: Grain sells for silver, timber goes on the pile.
        if (u.kind == UnitKind::Trader && (u.cargo > 0 || u.timber > 0) && attacker_player < players_.size() &&
            (players_[attacker_player].faction == Faction::Thebes || players_[attacker_player].faction == Faction::Athens)) {
            Player& thief = players_[attacker_player];
            thief.bronze += double(u.cargo * config_.trade.port_bronze);
            thief.wood += u.timber;
            emit({Event::Type::CartSeized, u.id, attacker_player, u.pos, {}, u.cargo + u.timber});
            u.cargo = 0, u.timber = 0;
        }
        if (u.ore && attacker_player < players_.size() && players_[attacker_player].faction == Faction::Sparta) {  // a fence at Corinth takes it
            const int pay = config_.scenery.ore_fence_drachma;
            pay_spartan(attacker_player, pay, 0, "fence");
            emit({Event::Type::SceneryFound, 0, attacker_player, u.pos, {}, scenery_value(SiteKind::Fence, pay)});
        }
        if (attacker_player < players_.size() && players_[attacker_player].faction == Faction::Sparta && u.owner < players_.size()) collect_debt(u, attacker_player);
        emit({Event::Type::Kill, u.id, attacker_player, u.pos, {}, int(u.kind)});
        hunter_heal(attacker_player);
        add_devotion(-config_.gods.per_follower_lost);  // a follower lost
        if (attacker_player < players_.size() && u.owner < players_.size() && players_[attacker_player].faction != players_[u.owner].faction && is_fighter(u.kind))
            pact_progress(attacker_player, PactTask::Soldiers);
        if (attacker_player < players_.size() && u.owner < players_.size() && players_[attacker_player].faction != players_[u.owner].faction &&
            is_fighter(u.kind) && blessed(attacker_player, PactBoon::Teeth))
            sow_teeth(attacker_player, u.pos);
        if (attacker_player < players_.size() && players_[attacker_player].faction == Faction::Sparta) {
            Player& sp = players_[attacker_player];
            sp.goods = std::min(config_.trade.goods_cap, sp.goods + u.cargo + u.timber);  // a loaded trader's cargo is plunder
            u.cargo = 0, u.timber = 0;
            add_kleos(players_[attacker_player].faction, stats_of(u.kind).kleos, {"killed a unit", faction_of(u.owner), unit_label(u.kind)});
            players_[attacker_player].drachma += spartan_income(attacker_player, config_.trade.kill_drachma);
        }
    }
}

// A tower guards itself and every building of its city within its range. What it guards can only be harmed by a throw
// made from close enough that the tower has a real shot back: within `guard_m` of it, with a clear line.
bool Sim::towers_guard(const Building& b, Vec2 from) const {
    if (b.kind == BuildingKind::Standard) return false;
    bool guarded = false;
    for (const auto& [id, t] : buildings_) {
        if (t.kind != BuildingKind::Tower || t.hp <= 0 || t.build_left > 0 || t.owner != b.owner || distance(t.pos, b.pos) > config_.tower.range) continue;
        guarded = true;
        const float d = distance(t.pos, from);
        if (d <= config_.tower.guard_m && (d < 0.1f || map_->ray_distance(t.pos, normalized(from - t.pos), d) >= d - 0.5f)) return false;
    }
    return guarded;
}

void Sim::damage_building(Building& b, int amount, uint8_t attacker_player) {
    if (b.hp <= 0 || friendly(attacker_player, b.owner)) return;
    provoke(b.owner, attacker_player);
    if (untouchable(b)) {  // the city that holds it cannot fall
        emit({Event::Type::Hit, b.id, attacker_player, b.pos, {}, kHitWarded});
        return;
    }
    if (b.kind == BuildingKind::Standard) return;  // not struck down: taken, by holding its ground (standard.cpp)
    if (amount > 0 && blessed(b.owner, PactBoon::AmphionWalls)) amount = std::max(1, amount * config_.world_events.amphion_pct / 100);
    b.hp -= amount;
    b.hurt = 0.15f;
    emit({Event::Type::Hit, b.id, attacker_player, b.pos, {}, amount});
    if (b.hp > 0) return;
    if ((b.kind == BuildingKind::Farm || b.kind == BuildingKind::Workshop) && attacker_player < players_.size() && players_[attacker_player].faction == Faction::Sparta) {
        // The hero plunders what was stored: Grain and Arms become goods, to sell at the Exchange or back to a Theban Trader.
        Player& sp = players_[attacker_player];
        sp.goods = std::min(config_.trade.goods_cap, sp.goods + b.stock + b.input / 2);
    }
    add_kleos(Faction::Sparta, kKleosToothFieldKill, {"destroyed a building", faction_of(b.owner), building_label(b.kind)});
    emit({Event::Type::Kill, b.id, attacker_player, b.pos, {}, 100 + int(b.kind)});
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

void Sim::damage_hero(Hero& h, int amount, int kleos_pct, bool armored, uint8_t attacker) {
    if (!h.alive || h.shield > 0 || friendly(attacker, h.owner)) return;
    provoke(h.owner, attacker);
    if (favoured(attacker, Favour::Ares)) amount = amount * (100 + config_.trade.ares_pct) / 100;
    if (armored && amount > 0) amount = std::max(1, amount * (100 - armor_pct(h.owner)) / 100);
    if (amount > 0 && in_gate(h.pos)) amount = std::max(1, amount * (100 - config_.scenery.gate_cut_pct) / 100);
    h.since_hurt = 0;
    h.regen_acc = 0;
    h.hp -= amount;
    h.hurt = 0.2f;
    emit({Event::Type::Hit, h.id, 255, h.pos, {}, amount});
    if (h.hp <= 0) {
        h.alive = false;
        h.hp = 0;
        bury(h.pos);
        h.spawn_choice = 0;
        h.respawn_in = std::min(12.0f, kRespawnSeconds + 1.5f * float(h.deaths)) * respawn_mult(h.owner);  // slower each time
        h.vel = {};
        h.dash_left = 0;
        // Paid to the side that struck him down. A death no player dealt (a beast, the server's monsters) stays Thebes'.
        add_kleos(attacker < players_.size() ? players_[attacker].faction : Faction::Thebes,
                  std::max(kKleosHeroKillMin, kKleosHeroKill - kKleosHeroKillStep * h.deaths) * std::clamp(kleos_pct, 0, 100) / 100,
                  {"the Spartan died", faction_of(h.owner)});
        ++h.deaths;
        if (h.owner < players_.size()) {  // and costs him: most of what he carries, and some of his name
            Player& p = players_[h.owner];
            const bool below = in_labyrinth(h.pos);
            const int pct = below ? kDeathLossPctBelow : kDeathLossPct;
            const auto lose = [pct](int& n) { n -= (n * pct + 99) / 100; };
            if (!blessed(h.owner, PactBoon::Homecoming)) {  // Athena brings him home with what he carried (not his name)
                lose(p.goods), lose(p.pelts), lose(p.adamant);
                p.drachma = p.drachma * (100 - pct) / 100;
            }
            p.delve = 0;
            if (const int lost = carried_kleos(h.owner); lost > 0) {
                if (config_.kleos_log) kleos_log_.push_back({match_elapsed(), p.faction, 0, 0, lost, KleosFrom::Deeds, "Labyrinth prizes lost on the way home", Faction::None, nullptr});
                p.prizes.clear();
                p.prize_fate = 2;
            }
            add_kleos(p.faction, -std::min(kleos(p.faction), below ? kDeathKleosBelow : kDeathKleos), {below ? "died in the Labyrinth" : "died"});
        }
        add_devotion(config_.gods.hero_death_devotion);  // the gods are pleased
        emit({Event::Type::HeroDied, h.id, h.owner, h.pos, {}, 0});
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
                add_kleos(Faction::Sparta, 1, "Standard standing", KleosFrom::Holdings);
                if (b.owner < players_.size()) standard_pays(b);
            }
            continue;
        }
        if (b.kind == BuildingKind::Tower && b.build_left <= 0) {  // kleos_in doubles as the reload timer
            b.kleos_in -= dt;
            if (b.kleos_in > 0) continue;
            if (world_event_active(WorldEventKind::HypnosSleep)) { b.heat = 0, b.kleos_in = 0.5f; continue; }  // Hypnos: the watch sleeps
            Hero* target = nullptr;
            float best = config_.tower.range;
            for (auto& [hid, h] : heroes_) {
                if (!h.alive || !at_arms(b.owner, h.owner)) continue;
                const float d = distance(h.pos, b.pos);
                if (d >= best) continue;
                const Vec2 dir = normalized(h.pos - b.pos);
                if (map_->ray_distance(b.pos, dir, d) < d - 0.5f) continue;  // a wall is in the way
                best = d, target = &h;
            }
            Unit* foe = nullptr;
            if (!target) {  // with no hero in sight, the bolts are for enemy units
                for (auto& [uid, o] : units_) {
                    if (o.hp <= 0 || !at_arms(b.owner, o.owner) || untouchable(o)) continue;
                    const float d = distance(o.pos, b.pos);
                    if (d >= best || d < 0.1f || map_->ray_distance(b.pos, normalized(o.pos - b.pos), d) < d - 0.5f) continue;
                    best = d, foe = &o;
                }
            }
            if (!target && b.heat > 0) --b.heat;
            if (!target && !foe) { b.kleos_in = 0.2f; continue; }
            if (target && b.heat == 0) {  // towers do not open fire on him as one: there is time to move after the first bolt
                float wait = 0.0f;
                for (const Projectile& p : projectiles_)
                    if (p.at_hero && p.hero_damage > 0) wait = std::max(wait, tuning::kTowerOpeningGap - p.age);
                if (wait > 0) { b.kleos_in = wait; continue; }
            }
            b.kleos_in = config_.tower.period;
            if (target) {  // the longer it sees him the faster it shoots, so standing his ground never works for long
                const float wait = std::max(config_.tower.period_min, config_.tower.period * std::pow(config_.tower.quicken, float(b.heat)));
                const float luck = float(splitmix64(tower_rng_) % 201) / 100.0f - 1.0f;  // -1..1
                b.kleos_in = wait * (1.0f + config_.tower.jitter * luck);
                b.heat = std::min(b.heat + 1, config_.tower.heat_max);
            }
            emit({Event::Type::Fire, b.id, b.owner, b.pos, normalized((target ? target->pos : foe->pos) - b.pos), int(best * 100.0f)});  // the far views' tracer
            const bool early = in_buildup() || config_.match_seconds - seconds_left_ < config_.tower.early_seconds;
            // bronze bolts punch through armor, but a shield turns them
            if (foe) {
                damage_unit(*foe, early ? config_.tower.damage_early : config_.tower.damage, b.owner);
                continue;
            }
            // Most bolts fly to where he will be if he holds his course; the rest fall short of it, so that stopping or
            // doubling back is not a sure escape either.
            float flight = 0.0f;
            for (int i = 0; i < 3; ++i) flight = distance(b.pos, target->pos + target->vel * flight) / kBolt.speed;
            const uint64_t roll = splitmix64(tower_rng_);
            const float share = roll % tuning::kTowerOffOneIn ? 1.0f : float((roll >> 8) % (tuning::kTowerOffLeadPct + 1)) / 100.0f;
            launch_at_hero(*target, b.pos, kTowerMuzzle, b.owner, kBoltCode, early ? config_.tower.damage_early : config_.tower.damage, flight * share, 100, false);
            // one bolt never takes him from full health, however early and however little health he has
            const int hurt = early ? config_.tower.damage_early_hero : config_.tower.damage;
            projectiles_.back().hero_damage = std::min(hurt, hero_max_hp(target->owner) - 1);
            continue;
        }
        if (b.build_left > 0) {  // it goes up only while a builder is at it
            const int builders = workers_on(id, b.pos, kBuildWorkReach);
            if (builders > 0) b.build_left -= dt * std::min(std::sqrt(float(builders)), kBuildCrewMax);
            else if (b.kind == BuildingKind::ToothField && stranded(b.owner)) b.build_left -= dt;
            if (b.build_left <= 0) builders_done(b);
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
        if (stillness_left_ > 0 && !gods_spare(b.owner)) continue;  // the Gods hold every field still
        b.sow_left -= dt;
        if (b.sow_left > 0) continue;
        Unit u;
        u.id = new_id();
        u.kind = b.queue.front();
        u.owner = b.owner;
        const float angle = float(spawn_counter_++) * 2.39996f;
        u.pos = map_->nearest_walkable(b.pos + direction_of(angle) * 3.2f);
        // Not wedged among footprints: one stood between two that overlap could never walk out again.
        const float body = stats_of(u.kind).radius;
        for (int k = 0; k < 24; ++k) {  // all round the yard, then farther out
            const Vec2 out = map_->push_out(map_->nearest_walkable(b.pos + direction_of(angle + 0.7854f * float(k)) * (3.2f + 2.0f * float(k / 8))), body);
            if (map_->walkable(out) && !map_->in_block(out, body)) {
                u.pos = out;
                break;
            }
        }
        u.hp = stats_of(u.kind).hp + unit_hp_bonus(b.owner, u.kind);
        u.heading = angle;
        emit({Event::Type::UnitSown, u.id, b.owner, u.pos, {}, int(u.kind)});
        add_devotion(config_.gods.per_new_follower);  // a new follower for the Gods
        pact_progress(b.owner, PactTask::Raise);
        units_[u.id] = u;
        b.queue.pop_front();
        // The relic in Thebes: every soldier comes up with a twin, while there is room (not the bronze-fed heavies).
        const bool soldier = is_fighter(u.kind) && price_of(u.kind, false).adamant == 0;
        if (soldier && b.owner < players_.size() && players_[b.owner].faction == Faction::Thebes && relic_blesses(b.owner) && population(b.owner) < population_cap(b.owner)) {
            Unit twin = u;
            twin.id = new_id();
            emit({Event::Type::UnitSown, twin.id, b.owner, twin.pos, {}, int(twin.kind)});
            units_[twin.id] = twin;
        }
        b.sow_left = 0;
        if (b.rallies) {  // the order its owner would give: a Worker rallied onto a yard or mine with room goes to work there
            Command walk;
            walk.type = Command::Type::Move;
            walk.units = {u.id};
            walk.target = b.rally;
            command(b.owner, walk);
        }
    }
}

// Workers ordered to a Theban-owned mine produce Bronze; the third at a mine is the last that adds anything. Everything
// else is a small flat trickle.
int Sim::workers_on(uint32_t job, Vec2 at, float radius) const {
    int count = 0;
    for (const auto& [id, u] : units_)
        if (u.kind == UnitKind::Worker && u.hp > 0 && u.job == job && distance(u.pos, at) <= radius) ++count;
    return count;
}

int Sim::workers_at(const Node& n) const { return workers_on(n.id, n.pos, kMineRadius); }

float Sim::bronze_income() const {
    float income = config_.economy.tiered ? config_.economy.base_bronze : kBaseBronzePerSecond;
    for (const auto& [id, n] : nodes_) {
        if (n.owner != Faction::Thebes) continue;
        float held = 1.0f;  // a Standard planted by the mine stops half of what comes out of it
        for (const auto& [bid, b] : buildings_)
            if (b.kind == BuildingKind::Standard && b.hp > 0 && distance(b.pos, n.pos) <= kStandardMineM) held = 0.5f;
        income += held * config_.economy.bronze_per_worker * float(std::min(workers_at(n), kWorkersPerMine));
    }
    return harvest_left_ > 0 ? income * float(config_.gods.harvest_income_pct) / 100.0f : income;
}

void Sim::tick_economy(float dt) {
    const float income = bronze_income();
    for (Player& p : players_) {
        if (p.faction == Faction::Athens) p.bronze += double(config_.athens.base_bronze * athens_mult(p.index) * dt);
        if (p.faction == Faction::Thebes) {
            p.bronze += double(income * dt);
            if (config_.economy.tiered) p.wood += double(wood_income(p.index) * dt);
        }
    }
}

// Workers ordered to a Sawmill and in its yard cut wood: three at most per mill.
float Sim::wood_income(uint8_t player) const {
    const EconomyConfig& ec = config_.economy;
    if (!ec.tiered) return 0;
    float income = 0;
    for (const auto& [id, b] : buildings_)
        if (b.kind == BuildingKind::Sawmill && b.owner == player && b.hp > 0 && b.build_left <= 0)
            income += ec.wood_per_worker * float(std::min(workers_on(id, b.pos, ec.sawmill_radius), ec.workers_per_sawmill));
    return income;
}

float Sim::build_time(BuildingKind kind) { return kind == BuildingKind::Tower ? kTowerBuildTime : kFieldBuildTime; }

bool Sim::can_make(const Building& b, UnitKind kind) const {
    if (b.owner < players_.size() && players_[b.owner].faction == Faction::Athens) {
        if (b.kind == BuildingKind::Workshop) return kind == UnitKind::Hoplite || (config_.economy.scarce && kind == UnitKind::Brute);  // Athens' champion
        return b.kind == BuildingKind::ToothField && (!is_fighter(kind) || kind == UnitKind::Slinger || kind == UnitKind::Priest);
    }
    if (b.kind == BuildingKind::Workshop || kind == UnitKind::Priest) return false;  // priests serve Athena alone
    if (!config_.economy.tiered) return b.kind == BuildingKind::ToothField;
    switch (b.kind) {
        case BuildingKind::ToothField: return kind == UnitKind::Runner || !is_fighter(kind);
        case BuildingKind::Barracks: return kind == UnitKind::Shieldwall || kind == UnitKind::Slinger;
        case BuildingKind::Pit: return kind == UnitKind::Brute || kind == UnitKind::Drummer || kind == UnitKind::Ballista;
        default: return false;
    }
}

// How close a Worker has to be to a building to count as working it.
float Sim::work_reach(const Building& b) const {
    if (b.build_left > 0) return kBuildWorkReach;
    return b.kind == BuildingKind::Sawmill ? config_.economy.sawmill_radius : config_.athens.tend_radius;
}

// An order anywhere around a building still going up, a Sawmill, a Farm or a mine (as far out as a Worker can work it
// from) puts a Worker to it, a site first.
uint32_t Sim::job_at(uint8_t player, Vec2 at) const {
    uint32_t job = 0;
    float best = 1e30f;
    for (const auto& [id, b] : buildings_) {
        if (b.owner != player || b.hp <= 0) continue;
        const bool site = b.build_left > 0;
        if (!site && !takes_workers(b.kind)) continue;
        const float d = distance(b.pos, at), score = d - (site ? kMineRadius : 0.0f);
        if (d <= work_reach(b) && score < best) best = score, job = id;
    }
    if (job || players_[player].faction != Faction::Thebes) return job;
    for (const auto& [id, n] : nodes_)
        if (const float d = distance(n.pos, at); d <= kMineRadius && d < best) best = d, job = id;
    return job;
}

// Workers a mine, Sawmill or Farm can use; 0 for anything else (a building site takes any number).
int Sim::job_room(uint32_t job) const {
    if (nodes_.count(job)) return kWorkersPerMine;
    const auto b = buildings_.find(job);
    if (b == buildings_.end() || b->second.hp <= 0 || b->second.build_left > 0) return 0;
    if (b->second.kind == BuildingKind::Farm) return config_.athens.workers_per_farm;
    if (b->second.kind == BuildingKind::Craftsman) return config_.adamant.craftsman_workers;
    if (b->second.kind == BuildingKind::Forge) return config_.adamant.forge_workers;
    return b->second.kind == BuildingKind::Sawmill ? config_.economy.workers_per_sawmill : 0;
}

// The living Workers given this job, at it or still on their way.
int Sim::hands_on(uint32_t job) const {
    int n = 0;
    for (const auto& [id, u] : units_) n += u.kind == UnitKind::Worker && u.hp > 0 && u.job == job;
    return n;
}

// Of the Workers in one order, those a mine, Sawmill or Farm has no room for. The ones already on it go first, then
// those with no job, then the nearest.
std::vector<uint32_t> Sim::surplus_workers(uint8_t player, const std::vector<uint32_t>& ordered, Vec2 at) const {
    const uint32_t job = job_at(player, at);
    if (!job) return {};
    int room = job_room(job);
    if (room <= 0) return {};
    const Vec2 pos = nodes_.count(job) ? nodes_.at(job).pos : buildings_.at(job).pos;
    struct Hand {
        int rank;
        float away;
        uint32_t id;
    };
    std::vector<Hand> hands;
    for (uint32_t id : ordered) {
        const auto it = units_.find(id);
        if (it == units_.end() || it->second.owner != player || it->second.kind != UnitKind::Worker) continue;
        const Unit& u = it->second;
        hands.push_back({u.job == job ? 0 : u.job == 0 ? 1 : 2, distance(u.pos, pos), id});
    }
    for (const auto& [id, u] : units_)  // those there already and not part of this order hold their places
        if (u.owner == player && u.hp > 0 && u.job == job && std::find(ordered.begin(), ordered.end(), id) == ordered.end()) --room;
    std::sort(hands.begin(), hands.end(), [](const Hand& a, const Hand& b) { return a.rank != b.rank ? a.rank < b.rank : a.away != b.away ? a.away < b.away : a.id < b.id; });
    std::vector<uint32_t> out;
    for (size_t i = size_t(std::max(0, room)); i < hands.size(); ++i) out.push_back(hands[i].id);
    return out;
}

bool Sim::job_spot(const Unit& u, Vec2& pos, float& reach) const {
    if (auto n = nodes_.find(u.job); n != nodes_.end()) {
        pos = n->second.pos, reach = kMineRadius;
        return true;
    }
    const auto b = buildings_.find(u.job);
    if (b == buildings_.end() || b->second.hp <= 0) return false;
    pos = b->second.pos;
    reach = work_reach(b->second);
    return true;
}

void Sim::next_job(Unit& u) {
    u.job = 0;
    while (!u.job && !u.next_jobs.empty()) {
        const uint32_t job = u.next_jobs.front();
        u.next_jobs.erase(u.next_jobs.begin());
        const auto b = buildings_.find(job);
        const bool site = b != buildings_.end() && b->second.hp > 0 && b->second.build_left > 0;
        const bool yard = b != buildings_.end() && b->second.hp > 0 && takes_workers(b->second.kind);
        const bool room = site || hands_on(job) < job_room(job);  // (others may have taken the places meanwhile)
        if ((site || yard || nodes_.count(job)) && room) u.job = job;  // (one that another builder finished is no longer work)
    }
    u.repath_in = 0;
}

// What a building's builders do when it is finished: what was queued for them (Shift) comes first. Failing that they work
// a Sawmill or Farm they built, if it has room, or else move on to an unfinished building standing beside it. With
// neither they wait for an order.
void Sim::builders_done(const Building& done) {
    std::vector<Unit*> spare;
    for (auto& [id, u] : units_) {
        if (u.job != done.id) continue;
        next_job(u);
        if (!u.job) spare.push_back(&u);
    }
    for (Unit* u : spare) {
        if ((done.kind == BuildingKind::Sawmill || done.kind == BuildingKind::Farm) && hands_on(done.id) < job_room(done.id)) {
            u->job = done.id;
            continue;
        }
        float best = kNextSiteM;
        for (const auto& [id, b] : buildings_)
            if (const float d = distance(b.pos, done.pos); b.owner == done.owner && b.hp > 0 && b.build_left > 0 && d <= best) best = d, u->job = id;
        if (u->job) u->order = Unit::Order::Idle, u->path.clear(), u->path_index = 0;  // set off for it now
    }
}

// A Worker goes back to the job it was given whenever something has moved it off; with no job it waits.
void Sim::work(Unit& u) {
    Vec2 pos;
    float reach = 0;
    if (!job_spot(u, pos, reach)) {
        u.job = 0;
        return;
    }
    if (distance(u.pos, pos) <= reach) return;
    u.order = Unit::Order::Move;
    u.goal = map_->nearest_walkable(pos + direction_of(float(u.id) * 2.1f) * kWorkRing);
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
        uint8_t raider = 255;
        for (const auto& [hid, h] : heroes_)
            if (h.alive && distance(h.pos, n.pos) <= kMineRadius) hero = true, raider = h.owner;
        const bool claiming = theban && !hero && n.owner != Faction::Thebes;
        const bool raiding = hero && !theban && n.owner == Faction::Thebes;
        if (!claiming && !raiding) {
            n.capture = drained(n.capture, dt);
            continue;
        }
        n.capture += dt;
        if (n.capture < (claiming ? kMineClaimTime : kMineRaidTime)) continue;
        n.capture = 0;
        n.owner = claiming ? Faction::Thebes : Faction::None;
        if (raiding) add_kleos(Faction::Sparta, kKleosMineRaid, {"mine raided", Faction::Thebes}), intel_[2] += 1.0f;
        if (raiding)
            for (Player& q : players_)
                if (q.faction == Faction::Thebes && q.doctrine_left > 0 && q.doctrine == 3) q.doctrine_tally += 1;
        if (raiding)
            for (const Player& q : players_)
                if (q.faction == Faction::Thebes) provoke(q.index, raider);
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
    // Whoever has the most Kleos, whether it reached the goal or the clock ran out; a tie at the top is nobody's.
    winner_ = Faction::None;
    int top = -1;
    for (const Faction f : {Faction::Sparta, Faction::Thebes, Faction::Athens, Faction::Merchants}) {
        const int k = kleos_[size_t(f)];
        if (k > top) top = k, winner_ = f;
        else if (k == top) winner_ = Faction::None;
    }
    emit({Event::Type::MatchOver, 0, 0, {}, {}, int(winner_)});
}

}  // namespace gorgo::game
