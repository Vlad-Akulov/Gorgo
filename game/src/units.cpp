// Sim's units: who they go for, how they walk and crowd, and what each does in a tick.
#include <algorithm>
#include <cmath>
#include <map>

#include "gorgo/game/sim.h"
#include "sim_tuning.h"

namespace gorgo::game {

using namespace tuning;

// ---- units ---------------------------------------------------------------------

bool Sim::in_field(Vec2 at, uint8_t owner) const {
    for (const SlowField& f : fields_)
        if (distance(f.pos, at) <= kFieldRadius && (owner >= players_.size() || (f.owner != owner && at_arms(f.owner, owner)))) return true;
    return false;
}

bool Sim::field_thrown(Vec2 at, uint8_t owner) const {
    for (const SlowField& f : fields_)
        if (f.left > kFieldRenewS && distance(f.pos, at) <= 0.5f * kFieldRadius && (f.owner == owner || friendly(f.owner, owner))) return true;
    return false;
}

// The same pace as the Gods' Lame foot, and no slower for standing in both.
float Sim::field_pace(Vec2 at, uint8_t owner) const {
    if (slow_left_ > 0 && !gods_spare(owner)) return 1.0f;
    return in_field(at, owner) ? float(config_.gods.lame_speed_pct) / 100.0f : 1.0f;
}

void Sim::tick_fields(float dt) {
    for (SlowField& f : fields_) f.left -= dt;
    std::erase_if(fields_, [](const SlowField& f) { return f.left <= 0; });
}

// Whether a city has eyes on a spot: a unit or building of its own, or of the other city while the two are not at war.
bool Sim::city_sees(uint8_t owner, Vec2 at) const {
    const auto city = [](Faction f) { return f == Faction::Thebes || f == Faction::Athens; };
    if (owner >= players_.size() || !city(players_[owner].faction)) return true;  // only the cities live in fog
    const Faction mine = players_[owner].faction;
    const auto ours = [&](uint8_t p) {
        if (p >= players_.size()) return false;
        const Faction f = players_[p].faction;
        return f == mine || (city(f) && trade_open(mine, f));
    };
    for (const auto& [id, u] : units_)
        if (u.hp > 0 && ours(u.owner) && distance(u.pos, at) <= (u.kind == UnitKind::Ballista ? reach_of(u) + 3.0f : kCitySight)) return true;
    for (const auto& [id, b] : buildings_)
        if (ours(b.owner) && distance(b.pos, at) <= kCitySight) return true;
    return false;
}

bool Sim::find_target(const Unit& u, float range, uint32_t& out, bool anywhere) const {
    float best = 1e30f;
    bool found = false;
    const auto minds = [&](Vec2 at, float radius) { return anywhere || !u.anchored || within_leash(u, at, radius, 0.0f); };
    for (const auto& [id, h] : heroes_) {
        if (!h.alive || h.shield > 0 || !at_arms(u.owner, h.owner) || counter_peace(u, h)) continue;
        const float d = distance(u.pos, h.pos) - kHeroRadius;
        if (d <= range && d < best && minds(h.pos, kHeroRadius) && (!in_maze(u.pos) || distance(u.pos, h.pos) < 0.1f || sight(u.pos, normalized(h.pos - u.pos), distance(u.pos, h.pos)) >= distance(u.pos, h.pos) - 0.1f))
            best = d, out = id, found = true;
    }
    // Monsters are nobody's friends, whatever the relations menu says. Fighters go for one that comes near, from
    // farther off for one that has just bitten a Worker or a Trader, and for the Hydra or a den's beast on sight.
    for (const auto& [id, b] : beasts_) {
        if (b.hp <= 0 || u.spurn > 0 || !is_fighter(u.kind) || in_maze(u.pos) != in_maze(b.pos)) continue;
        if (beast_aloft(b) && stats_of(u.kind).reach < 4.0f) continue;  // high on the wing: no blade reaches it yet
        const float away = distance(u.pos, b.pos), d = away - (beast_radius(b) - 0.1f);
        const float notice = in_maze(u.pos) || b.kind == kHydra ? range : b.raiding > 0 ? kBeastDefend : kBeastNotice;
        if (d <= std::min(range, notice) && d < best && (comes_to_help(u, b) || minds(b.pos, beast_radius(b) - 0.1f)) && (away < 0.1f || sight(u.pos, normalized(b.pos - u.pos), away) >= away - 0.1f)) best = d, out = id, found = true;
    }
    // Another seat's fighters and workers, if it is an enemy. Workers leave armies to the fighters.
    if (u.kind != UnitKind::Worker)
        for (const auto& [id, o] : units_) {
            if (o.hp <= 0 || !at_arms(u.owner, o.owner) || untouchable(o) || in_maze(u.pos) != in_maze(o.pos)) continue;
            const float away = distance(u.pos, o.pos), d = away - stats_of(o.kind).radius;
            if (d <= range && d < best && minds(o.pos, stats_of(o.kind).radius) && (away < 0.1f || sight(u.pos, normalized(o.pos - u.pos), away) >= away - 0.1f)) best = d, out = id, found = true;
        }
    for (const auto& [id, b] : buildings_) {
        if (u.kind == UnitKind::Priest || b.kind != BuildingKind::Standard || b.hp <= 0 || !at_arms(u.owner, b.owner) || untouchable(b)) continue;
        const float d = distance(u.pos, b.pos) - kStandardRadius;
        if (d <= range && d < best && minds(b.pos, kStandardRadius)) best = d, out = id, found = true;
    }
    // Walls and yards last: only when there is nobody left to fight.
    if (!found && u.kind != UnitKind::Worker && u.kind != UnitKind::Priest)
        for (const auto& [id, b] : buildings_) {
            if (b.kind == BuildingKind::Standard || b.hp <= 0 || !at_arms(u.owner, b.owner) || untouchable(b) || in_maze(u.pos)) continue;
            const float d = distance(u.pos, b.pos) - kToothFieldRadius;
            if (d <= range && d < best && minds(b.pos, kToothFieldRadius)) best = d, out = id, found = true;
        }
    return found;
}

// The Exchange's own guards let a Spartan at the counter be, unless he has just struck at Corinth.
bool Sim::counter_peace(const Unit& guard, const Hero& h) const {
    if (!is_hired(guard.kind) || guard.owner >= players_.size() || players_[guard.owner].faction != Faction::Merchants) return false;
    return players_[guard.owner].struck <= 0 && shop_.exists() && !in_maze(h.pos) && distance(h.pos, shop_.pos) <= config_.trade.shop_reach + 2.0f;
}

namespace {
constexpr float kEscortPace = 1.1f;  // of a cart's own speed: enough to make good a step lost
}  // namespace

float Sim::city_pace(const Unit& u) const {
    const float march = is_spearman(u.kind) ? 1.0f + 0.01f * float(config_.tannery.march_pct_per_level * march_level(u.owner)) : 1.0f;
    return unit_speed_mult(u.owner) * march;
}

// A spearman walking with a cart keeps the cart's pace, or it would fall behind and leave it.
float Sim::walk_speed(const Unit& u) const {
    const MerchantConfig& m = config_.merchants;
    float base = u.chariot ? m.chariot_speed : stats_of(u.kind).speed;
    if (is_hired(u.kind) && blessed(u.owner, PactBoon::Pegasus)) base *= float(config_.world_events.pegasus_pct) / 100.0f;
    if (u.chariot && u.limp > 0) base *= 0.5f;
    if (u.ore || u.bar) return base * 0.5f;  // adamantium is heavy: whoever carries it goes at half pace
    if (u.escort) {
        const auto cart = units_.find(u.escort);
        if (cart != units_.end() && cart->second.chariot) return m.chariot_speed * kEscortPace;  // a blade riding with a chariot keeps up
        if (is_spearman(u.kind)) return stats_of(UnitKind::Trader).speed * kEscortPace;
    }
    return base;
}

// A drummer left to itself edges away from the hero, so he has to get past the others to silence it.
void Sim::keep_clear(Unit& u, float dt) {
    for (const auto& [id, h] : heroes_) {
        if (!h.alive || !hostile(u.owner, h.owner) || distance(u.pos, h.pos) >= kDrummerCrowded) continue;
        const float speed = stats_of(u.kind).speed * kBackpedal * chill_pace(u.chill) * god_pace(u.owner) * field_pace(u.pos, u.owner);
        const Vec2 next = slide(u.pos, normalized(u.pos - h.pos) * (speed * dt), stats_of(u.kind).radius);
        u.moving = distance(next, u.pos) > 1e-3f;
        u.heading = std::atan2(h.pos.y - u.pos.y, h.pos.x - u.pos.x);
        u.pos = next;
        return;
    }
}

// Runners that hunt the hero together do not queue up behind one another: some swing left, some right,
// and they close in as they arrive. One on its own comes straight.
Vec2 Sim::flank_point(const Unit& u, Vec2 prey) const {
    if (is_spearman(u.kind)) return wall_point(u, prey);
    if (u.kind != UnitKind::Runner) return prey;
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

// Spearmen after the same hero advance abreast: each takes its place in a line across the way to him, a step ahead
// of where the group is now. Close up, every one goes straight at him.
Vec2 Sim::wall_point(const Unit& u, Vec2 prey) const {
    const float d = distance(u.pos, prey);
    if (d < kWallFrom || d > kWallTo) return prey;
    Vec2 sum{0, 0};
    int count = 0, place = 0;
    for (const auto& [id, o] : units_) {
        if (o.hp <= 0 || !is_spearman(o.kind) || o.owner != u.owner || distance(o.pos, u.pos) > kWallMates) continue;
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

bool Sim::take_path_turn(const Unit& u) {
    if (path_turns_ <= 0 && u.repath_in > -kPathWaitS) return false;
    --path_turns_;
    return true;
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

// How fast it walks right now: its kind, a drummer's beat, its city, and whatever is on it.
float Sim::stride(const Unit& u) const {
    const float beat_speed = 1.0f + 0.01f * float(config_.abilities.drum_speed_pct) * drum_strength(u);
    return walk_speed(u) * beat_speed * (is_hired(u.kind) ? 1.0f : city_pace(u)) * (u.shield_broken > 0 ? kBrokenSpeedFactor : 1.0f) * chill_pace(u.chill) * god_pace(u.owner) * field_pace(u.pos, u.owner);
}

float Sim::marched(const Unit& u) const { return u.march_cap > 0 ? std::min(stride(u), u.march_cap) : stride(u); }

// The soldiers among those a player has just sent off together are one group (bots' units walk as they always did).
void Sim::form_march(uint8_t player_index, const std::vector<uint32_t>& ids) {
    if (player_index >= players_.size() || players_[player_index].bot) return;
    std::vector<Unit*> group;
    for (uint32_t id : ids)
        if (Unit* u = find_unit(id); u && u->owner == player_index && is_fighter(u->kind)) group.push_back(u);
    // (An army too big for one command arrives in several on the same tick: they are still one group.)
    const uint32_t name = uint32_t(tick_count_ + 1) * 16u + player_index;
    // (All of one speed, they need no holding back.)
    bool mixed = false;
    for (const Unit* u : group) mixed |= stats_of(u->kind).speed != stats_of(group.front()->kind).speed;
    for (Unit* u : group) u->march = mixed ? name : 0;
}

void Sim::set_march_paces() {
    struct Step {
        Unit* u;
        float left, speed;
    };
    std::map<uint32_t, std::vector<Step>> groups;
    for (auto& [id, u] : units_) {
        u.march_cap = 0;
        if (u.march == 0 || u.hp <= 0 || u.stun > 0 || u.stone > 0 || u.stall > 0) continue;  // one that is stuck holds nobody up
        if (u.order == Unit::Order::Move || u.order == Unit::Order::AttackMove) {
            // (Near the end of the road each goes as it likes, and a crowd settles as it always did.)
            if (distance(u.pos, u.goal) > kBreakM) groups[u.march].push_back({&u, distance(u.pos, u.goal), stride(u)});
        } else if (u.order == Unit::Order::Attack) {
            Vec2 at;
            float radius = 0;
            if (target_spot(u.target, at, radius) && distance(u.pos, at) > kBreakM) groups[u.march].push_back({&u, distance(u.pos, at), stride(u)});
        }
    }
    for (auto& [name, steps] : groups) {
        std::sort(steps.begin(), steps.end(), [](const Step& a, const Step& b) { return a.left < b.left; });
        const float middle = steps[steps.size() / 2].left;
        float pace = 1e9f, rear = 0;
        for (const Step& s : steps)
            if (s.left <= middle + kMarchLost) pace = std::min(pace, s.speed), rear = std::max(rear, s.left);
        for (const Step& s : steps)
            if (s.left <= middle + kMarchLost) s.u->march_cap = s.left < rear - kMarchAhead ? pace * kMarchDawdle : pace;
    }
}

void Sim::tick_units(float dt) {
    set_march_paces();
    const float catch_up = std::min(1.0f, dt / kSeenLag);
    for (auto& [id, u] : units_) {
        if (distance(u.seen, u.pos) > 4.0f) u.seen = u.pos;  // new, or moved in one jump
        else u.seen = u.seen + (u.pos - u.seen) * catch_up;
        if (u.stone > 0) {
            u.stone -= dt, u.moving = false, u.hurt = std::max(0.0f, u.hurt - dt);
            continue;
        }
        if (u.braced && gaze() == 0) u.braced = false;
        if (u.braced) {
            u.moving = false;
            continue;
        }
        const Vec2 before = u.pos;
        tick_unit(u, dt);
        // Walking while her eye is open. (A shove from a neighbour comes after this, so it does not count.)
        const bool caravan = u.kind == UnitKind::Trader && u.owner < players_.size() && players_[u.owner].faction == Faction::Merchants;  // blinkered: nobody steers them
        if (gaze() == 2 && !caravan && !(maze_ && in_maze(u.pos)) && distance(before, u.pos) > 0.5f * dt) {
            u.stone = config_.world_events.stone_s;
            u.order = Unit::Order::Idle;  // it forgets its march, so it does not walk into the next opening by itself
            u.path.clear();
            u.windup = u.rush_left = 0;
        }
    }
    separate_units();
}

// One drummer is worth less than the usual bonus and each more adds less than the last, with no ceiling:
// 0.6 of it for one, 1 + ln(n / 2) of it for n of them (2: 1, 3: 1.4, 4: 1.7, 5: 1.9, 10: 2.6).
float Sim::drum_strength(const Unit& u) const {
    if (u.kind == UnitKind::Drummer) return 0.0f;
    const float r = config_.abilities.drum_radius;
    int n = 0;
    for (const auto& [id, d] : units_)
        if (d.kind == UnitKind::Drummer && d.hp > 0 && d.owner == u.owner && distance(d.pos, u.pos) <= r) ++n;
    if (n == 0) return 0.0f;
    return n == 1 ? 0.6f : 1.0f + std::log(float(n) / 2.0f);
}

bool Sim::drummed(uint32_t unit_id) const {
    auto it = units_.find(unit_id);
    return it != units_.end() && drum_strength(it->second) > 0;
}

// A player's fighter has a spot it minds. Bots' units, escorts and everyone else have none.
void Sim::mind_spot(Unit& u) {
    if (!is_fighter(u.kind) || u.escort || u.owner >= players_.size() || players_[u.owner].bot) return;
    // A drummer left alone steps back from the hero, so it has a spot only when told to.
    if (u.kind == UnitKind::Drummer && u.posture == Unit::Posture::Guard) return;
    if (u.order == Unit::Order::Idle) {
        u.returning = false;
        // New here, or carried far off (down to the Labyrinth and out, say): this is the spot now.
        if (!u.anchored || in_maze(u.anchor) != in_maze(u.pos) || distance(u.pos, u.anchor) > kLeash) u.anchor = u.pos, u.anchored = true;
        // Jostled by its own crowd it lets be; walking back for that would set the whole crowd churning.
        const float slack = u.posture == Unit::Posture::Defend ? kDefendRadius : u.strayed ? kSpotSlack : kJostleSlack;
        if (distance(u.pos, u.anchor) <= kSpotSlack) u.strayed = false;
        if (distance(u.pos, u.anchor) > slack && u.repath_in <= 0) {  // moved off it: back
            u.order = Unit::Order::Move, u.returning = true, u.goal = u.anchor;
            u.path.clear(), u.path_index = 0, u.stall = u.stall_clock = 0, u.stall_ref = u.pos;
        }
    }
}

// It cannot get back (a crowd holds the place, say): where it is will do, or, guarding an area, it tries again later.
void Sim::give_up_spot(Unit& u) {
    u.returning = u.strayed = false;
    if (u.posture == Unit::Posture::Defend) u.repath_in = 3.0f;
    else u.anchor = u.pos;
}

float Sim::leash_of(const Unit& u) const {
    return u.posture == Unit::Posture::Hold ? 0.0f : u.posture == Unit::Posture::Defend ? kDefendRadius : kGuardLeash;
}

// Whether it can strike at this without going farther from its spot than it may.
bool Sim::within_leash(const Unit& u, Vec2 at, float radius, float slack) const {
    const float spare = u.posture == Unit::Posture::Hold ? 0.35f : 0.0f;  // the same slack as a blow has
    return distance(u.anchor, at) - radius - stats_of(u.kind).radius <= leash_of(u) + reach_of(u) + spare + slack;
}

// With no order, a soldier still runs to a monster that is biting Workers or Traders: that is no lure of the Spartan's.
bool Sim::comes_to_help(const Unit& u, const Beast& b) const { return u.posture == Unit::Posture::Guard && b.raiding > 0; }

// Where a target stands and how wide it is; false if it is none.
bool Sim::target_spot(uint32_t id, Vec2& at, float& radius) const {
    if (const auto h = heroes_.find(id); h != heroes_.end()) at = h->second.pos, radius = kHeroRadius;
    else if (const auto o = units_.find(id); o != units_.end()) at = o->second.pos, radius = hit_radius(o->second);
    else if (const auto b = beasts_.find(id); b != beasts_.end()) at = b->second.pos, radius = std::max(beast_radius(b->second) - 0.1f, beast_kind(b->second.kind).body - 1.0f);
    else if (const auto y = buildings_.find(id); y != buildings_.end()) at = y->second.pos, radius = y->second.kind == BuildingKind::Standard ? kStandardRadius : kToothFieldRadius;
    else return false;
    return true;
}

void Sim::tick_unit(Unit& u, float dt) {
    if (u.hp <= 0) return;
    const UnitStats& s = stats_of(u.kind);
    u.cooldown = std::max(0.0f, u.cooldown - dt);
    u.hurt = std::max(0.0f, u.hurt - dt);
    u.shield_broken = std::max(0.0f, u.shield_broken - dt);
    u.loading = std::max(0.0f, u.loading - dt);
    u.limp = std::max(0.0f, u.limp - dt);
    u.stun = std::max(0.0f, u.stun - dt);
    u.repath_in -= dt;
    u.spurn = std::max(0.0f, u.spurn - dt);
    u.moving = false;
    u.rush_cd = std::max(0.0f, u.rush_cd - dt);
    if (u.stun > 0) {  // stunned
        u.windup = u.rush_left = 0;
        return;
    }
    const bool deep = maze_ && in_maze(u.pos);
    if (deep && !tick_below(u, dt)) return;
    if (!deep && pigs()) return tick_pig(u, dt);
    if (tick_rush(u, dt)) return;
    if (u.escort) follow_escort(u);
    mind_spot(u);
    const float beat = drum_strength(u);  // friendly drummers in earshot
    const float beat_speed = 1.0f + 0.01f * float(config_.abilities.drum_speed_pct) * beat;
    const int beat_damage = int(float(s.damage) * (1.0f + 0.01f * float(config_.abilities.drum_damage_pct) * beat)) * (u.giant ? config_.world_events.cyclops_hit_times : 1);

    if (deep && !is_fighter(u.kind)) {  // no work down here: orders only
        if (u.order == Unit::Order::Idle) return;
    } else if (u.kind == UnitKind::Worker) {  // workers never fight and never choose: idle, they only go back to their job
        if (u.order == Unit::Order::Idle) {
            if (u.job && u.repath_in <= 0) {
                work(u);
                u.repath_in = 1.0f;
            }
            if (u.order == Unit::Order::Idle) return;
        }
    } else if (u.kind == UnitKind::Trader) {  // traders never fight; loaded and idle they go to the port
        tick_trader(u);
    } else if (u.kind != UnitKind::Drummer && (u.order == Unit::Order::Idle || u.order == Unit::Order::AttackMove || (u.order == Unit::Order::Move && u.returning))) {
        uint32_t t;
        const float notice = u.escort && is_spearman(u.kind) ? 3.0f : u.kind == UnitKind::Ballista || u.kind == UnitKind::Priest ? reach_of(u) : u.order == Unit::Order::Idle ? kAggroIdle : kAggroAttackMove;  // a ballista shoots whatever it can reach
        const bool found = find_target(u, notice, t);  // (with a spot: only what it can deal with from around it)
        // One holding still turns its front (and its shield) to whoever is about.
        if (!found && u.posture == Unit::Posture::Hold && u.order == Unit::Order::Idle)
            if (uint32_t near; find_target(u, kWatchFacing, near, true)) {
                Vec2 at;
                float radius = 0;
                if (target_spot(near, at, radius)) u.heading = std::atan2(at.y - u.pos.y, at.x - u.pos.x);
            }
        if (found) {
            u.returning = false;
            u.strayed = true;
            u.resume_attack_move = u.order == Unit::Order::AttackMove;
            u.order = Unit::Order::Attack;
            u.target = t;
            u.hunting = beasts_.count(t) > 0, u.post = u.pos;
            u.path.clear();
            u.repath_in = 0;
        }
    }

    switch (u.order) {
        case Unit::Order::Idle:
            if (u.kind == UnitKind::Drummer && u.posture == Unit::Posture::Guard) keep_clear(u, dt);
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
            if (u.path_index >= u.path.size() && u.repath_in <= 0 && take_path_turn(u)) {
                u.path = path_between(u.pos, goal, s.radius);
                u.path_index = 0;
                u.repath_in = 0.5f;
                if (u.path.empty()) {
                    u.order = Unit::Order::Idle;  // no way there
                    if (u.returning) give_up_spot(u);
                    return;
                }
            }
            follow_path(u, marched(u), dt);
            // Progress is judged on net displacement over short windows: a unit shoving into a crowd moves
            // every tick and is pushed back every tick, so per-tick movement would look like progress.
            u.stall_clock += dt;
            if (u.stall_clock >= kStallWindow) {
                // (In the crowd at the far end, only getting nearer is progress: units can circle each other there for ever.)
                const float made = distance(u.pos, u.goal) <= kCrowdArrive ? distance(u.stall_ref, u.goal) - distance(u.pos, u.goal) : distance(u.pos, u.stall_ref);
                if (made < 0.25f * (u.march_cap > 0 ? std::min(s.speed, u.march_cap) : s.speed) * u.stall_clock) u.stall += u.stall_clock;
                else u.stall = 0;
                // Caught between a tree and a shrine, say: find the way out on a fine grid.
                if (u.stall > 0 && u.path_index < u.path.size() && !(maze_ && in_maze(u.pos))) {
                    Vec2 next = u.path[u.path_index];
                    if (u.path_index + 1 < u.path.size() && distance(u.pos, next) < 3.0f) next = u.path[++u.path_index];
                    if (distance(u.pos, next) > 9.0f) next = u.pos + normalized(next - u.pos) * 9.0f;
                    const std::vector<Vec2> way = map_->way_round(u.pos, next, s.radius);
                    if (!way.empty()) u.path.insert(u.path.begin() + long(u.path_index), way.begin(), way.end()), u.stall = 0;
                }
                u.stall_clock = 0;
                u.stall_ref = u.pos;
            }
            if (u.stall >= kGiveUpTime || (u.stall >= kStallTime && distance(u.pos, u.goal) <= kCrowdArrive)) {
                u.order = Unit::Order::Idle;
                u.path.clear();
                u.stall = 0;
                if (u.returning) give_up_spot(u);
            }
            return;
        }
        case Unit::Order::Attack: {
            Vec2 tpos;
            float tradius = 0;
            Hero* hero = nullptr;
            Building* building = nullptr;
            if (auto h = heroes_.find(u.target); h != heroes_.end() && h->second.alive && hostile(u.owner, h->second.owner) && !counter_peace(u, h->second)) {
                hero = &h->second, tpos = hero->pos, tradius = kHeroRadius;
            } else if (auto b = buildings_.find(u.target); b != buildings_.end() && b->second.hp > 0 && hostile(u.owner, b->second.owner)) {
                building = &b->second, tpos = building->pos, tradius = building->kind == BuildingKind::Standard ? kStandardRadius : kToothFieldRadius;
            }
            Unit* foe = nullptr;
            if (auto o = units_.find(u.target); o != units_.end() && o->second.hp > 0 && hostile(u.owner, o->second.owner)) foe = &o->second, tpos = foe->pos, tradius = hit_radius(*foe);
            // While razing a yard, a defender close by comes first.
            if (building && building->kind != BuildingKind::Standard && u.repath_in <= 0) {
                uint32_t t = 0;
                if (find_target(u, kAggroAttackMove, t) && !buildings_.count(t)) {
                    u.target = t;
                    u.hunting = beasts_.count(t) > 0, u.post = u.pos;
                    u.path.clear();
                    return;
                }
            }
            Beast* beast = nullptr;
            if (auto b = beasts_.find(u.target); b != beasts_.end() && b->second.hp > 0) beast = &b->second, tpos = beast->pos, tradius = std::max(beast_radius(*beast) - 0.1f, beast_kind(beast->kind).body - 1.0f);
            const bool ordered = u.ordered == u.target;
            // What the relic shelters: one who chose it himself turns elsewhere; one sent at it by his player stays, and holds his blow.
            const bool shielded_target = (building && untouchable(*building)) || (foe && untouchable(*foe));
            if (shielded_target && !ordered) building = nullptr, foe = nullptr;
            if ((!hero && !building && !beast && !foe) || (!ordered && distance(u.pos, tpos) > kLeash)) {
                u.target = 0;
                u.path.clear();
                u.order = u.resume_attack_move ? Unit::Order::AttackMove : Unit::Order::Idle;
                u.repath_in = 0;
                u.stall = 0;
                // The monster they went for is dead or gone: back to where they stood.
                if (u.hunting && !u.anchored && !u.resume_attack_move && !u.escort && !deep && distance(u.pos, u.post) > kArriveRadius) u.order = Unit::Order::Move, u.goal = u.post, u.stall_clock = 0, u.stall_ref = u.pos;
                u.hunting = false;
                return;
            }
            // It was drawn too far from its spot (or the target never was in range of it): let it go, and go back.
            if (u.anchored && !ordered && !(beast && comes_to_help(u, *beast)) && (!within_leash(u, tpos, tradius, 1.5f) || distance(u.pos, u.anchor) > leash_of(u) + kSpotSlack + 1.0f)) {
                u.target = 0;
                u.hunting = false;
                u.path.clear();
                u.order = Unit::Order::Idle;
                u.repath_in = 0;
                u.stall = 0;
                return;
            }
            // A city cannot follow what it can no longer see: it makes for where that was last seen, and no farther.
            if ((hero || foe) && distance(u.pos, tpos) > kCitySight && !city_sees(u.owner, tpos)) {
                u.target = 0;
                u.hunting = false;
                u.path.clear();
                u.repath_in = 0;
                u.stall = 0;
                if (u.resume_attack_move) u.order = Unit::Order::AttackMove;
                else if (u.anchored && !ordered) u.order = Unit::Order::Idle;
                else u.order = Unit::Order::Move, u.goal = nearest_open(ordered ? u.post : u.pos + normalized(tpos - u.pos) * kCitySight);  // where it left their sight
                u.stall_clock = 0, u.stall_ref = u.pos;
                return;
            }
            if (ordered) u.post = tpos;  // where it was last seen
            // A monster can run or wander a long way: one who went for it unasked does not follow it over the whole map.
            if (beast && u.hunting && !deep) {
                const Unit* cart = u.escort ? find_unit(u.escort) : nullptr;
                if (distance(u.pos, cart ? cart->pos : u.post) > kBeastChase) {
                    u.target = 0;
                    u.hunting = false;
                    u.spurn = kBeastSpurnS;
                    u.path.clear();
                    u.repath_in = 0;
                    u.stall = 0;
                    if (u.resume_attack_move) u.order = Unit::Order::AttackMove;
                    else if (u.escort) u.order = Unit::Order::Idle;  // back to the cart
                    else u.order = Unit::Order::Move, u.goal = u.post;
                    u.stall_clock = 0, u.stall_ref = u.pos;
                    return;
                }
            }
            const float edge = distance(u.pos, tpos) - tradius - s.radius;
            // A ranged unit (slinger) needs a clear line; the others reach only a few steps.
            const bool clear = s.reach < 4.0f || sight(u.pos, normalized(tpos - u.pos), distance(u.pos, tpos)) >= distance(u.pos, tpos) - 0.1f;
            if (hero && !(u.anchored && u.posture == Unit::Posture::Hold)) {
                maybe_rush(u, *hero);
                if (u.windup > 0) return;
            }
            if (edge <= reach_of(u) + 0.35f && clear) {  // a little slack so a crowd's shoving does not flip it between hit and step
                u.heading = std::atan2(tpos.y - u.pos.y, tpos.x - u.pos.x);
                if (u.kind == UnitKind::Priest) {  // no blow: a field where the foe stands, which nothing turns aside
                    if (u.cooldown <= 0 && (hero || foe || beast) && !deep && !field_thrown(tpos, u.owner)) {
                        u.cooldown = kPriestRestS;
                        fields_.push_back({new_id(), tpos, kFieldS, u.owner});
                    }
                } else if (u.cooldown <= 0 && !shielded_target) {
                    u.cooldown = s.period;
                    if (s.reach >= 4.0f) emit({Event::Type::Fire, u.id, u.owner, u.pos, normalized(tpos - u.pos), int(distance(u.pos, tpos) * 100.0f)});  // the sling stone, for the client's tracer
                    if (beast && beast_aloft(*beast) && s.reach < 4.0f) {}  // out of a blade's reach: they wait under it
                    else if (beast) hit_beast(beast->id, beast->kind == kHydra ? beat_damage * kHydraHide / 100 : beat_damage, u.owner, beast->kind == kHydra ? hydra_head_near(*beast, u.pos) : -1, u.id);
                    else if (hero && u.kind == UnitKind::Ballista) launch_at_hero(*hero, u.pos, kBallistaMuzzle, u.owner, blessed(u.owner, PactBoon::SureBolts) ? kSureBoltCode : kBoltCode, beat_damage, kSlingLead * distance(u.pos, hero->pos) / kBolt.speed, 100, false);
                    else if (hero && s.reach >= 4.0f) launch_at_hero(*hero, u.pos, 1.5f, u.owner, kStoneCode, beat_damage, kSlingLead * distance(u.pos, hero->pos) / kStone.speed, 100, true);
                    else if (hero) damage_hero(*hero, shield_faces(*hero, normalized(hero->pos - u.pos)) ? beat_damage / 2 : beat_damage, 100, true, u.owner);
                    else if (foe) {
                        damage_unit(*foe, beat_damage, u.owner);
                        if (foe->hp > 0 && blessed(u.owner, PactBoon::Firebrands) && !friendly(u.owner, foe->owner)) foe->burn = tuning::kBurnSeconds, foe->burn_owner = u.owner;
                    }
                    else damage_building(*building, beat_damage, u.owner);
                }
                if (hero && (u.kind == UnitKind::Slinger || u.kind == UnitKind::Priest) && edge < kSlingerCrowded && !(u.anchored && u.posture == Unit::Posture::Hold)) {  // slower backwards than he is forwards
                    const Vec2 away = normalized(u.pos - tpos);
                    const Vec2 next = slide(u.pos, away * (s.speed * kBackpedal * beat_speed * chill_pace(u.chill) * god_pace(u.owner) * field_pace(u.pos, u.owner) * dt), s.radius);
                    u.moving = distance(next, u.pos) > 1e-3f;
                    u.pos = next;
                }
                return;
            }
            if (u.anchored && !ordered && u.posture == Unit::Posture::Hold) {  // it does not take a step: look again for one in reach
                u.order = Unit::Order::Idle;
                u.target = 0;
                return;
            }
            if ((u.repath_in <= 0 || u.path_index >= u.path.size()) && take_path_turn(u)) {
                // A straight line is the common case; only use the grid search when something is in the way.
                u.path = path_between(u.pos, hero ? flank_point(u, tpos) : tpos, s.radius);
                u.path_index = 0;
                u.repath_in = 0.4f;
            }
            follow_path(u, marched(u), dt);
            if (hero && is_spearman(u.kind) && distance(u.pos, tpos) < kWallTo) u.heading = std::atan2(tpos.y - u.pos.y, tpos.x - u.pos.x);  // shields and points to the front, whichever way the feet go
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

}  // namespace gorgo::game
