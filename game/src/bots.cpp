#include "gorgo/game/bots.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace gorgo::game {

namespace {
uint64_t splitmix(uint64_t& s) {
    uint64_t z = (s += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}
float unit(uint64_t& s) { return float(double(splitmix(s) >> 11) * (1.0 / 9007199254740992.0)); }
constexpr float kTwoPi = 6.2831853f;
}  // namespace

BotStyle BotStyle::from_seed(uint64_t seed) {
    BotStyle b;
    if (seed == 0) return b;  // the reference style
    uint64_t s = seed * 7919 + 17;
    b.skill = 0.55f + 0.45f * unit(s);
    b.retreat_hp = 20.0f + 30.0f * unit(s);
    b.hold_min = 10.0f + 8.0f * unit(s);
    b.hold_max = b.hold_min + 8.0f + 12.0f * unit(s);
    b.plant_first = unit(s) < 0.75f;
    b.wave_size = 6 + int(unit(s) * 5.0f);
    b.order_period = 2.0f + 2.0f * unit(s);
    b.flank = unit(s) < 0.6f;
    b.brute_every = unit(s) < 0.15f ? 0 : 3 + int(unit(s) * 3.0f);
    b.expand = unit(s) < 0.5f;
    b.raid = unit(s) < 0.6f;
    return b;
}

float Bot::noise() { return unit(rng_) * 2.0f - 1.0f; }

uint16_t yaw_for(Vec2 d) {
    float a = std::atan2(d.y, d.x);
    if (a < 0) a += kTwoPi;
    return uint16_t(int(std::lround(a * (65536.0f / kTwoPi))) & 0xFFFF);
}

void Bot::think(Sim& sim, uint8_t player) {
    clock_ += sim.dt();
    const Player* p = sim.player(player);
    if (!p || sim.phase() != kPhaseRunning) return;
    if (p->faction == Faction::Sparta) think_sparta(sim, player);
    else if (p->faction == Faction::Thebes) think_thebes(sim, player);
    else if (p->faction == Faction::Gods) think_gods(sim, player);
    else if (p->faction == Faction::Merchants) think_merchants(sim, player);
}

// ---- Gods: wait for Devotion, then use whatever hinders the side that is winning -------------------------------------

void Bot::think_gods(Sim& sim, uint8_t player) {
    if (clock_ < next_decision_) return;
    next_decision_ = clock_ + 2.0;
    if (clock_ < 90.0) return;  // a grace period: the first minute and a half belong to the build-up
    const Player* me = sim.player(player);
    uint32_t hero_id = 0;
    Vec2 hero_pos{};
    bool hero_alive = false;
    for (const auto& [id, h] : sim.heroes())
        if (h.alive) hero_id = id, hero_pos = h.pos, hero_alive = true;
    // Where Theban units cluster: the unit with the most neighbours within 14 m.
    Vec2 crowd{};
    int best = 0;
    for (const auto& [id, u] : sim.units()) {
        int n = 0;
        for (const auto& [id2, v] : sim.units()) n += u.hp > 0 && v.hp > 0 && distance(u.pos, v.pos) <= 14.0f;
        if (n > best) best = n, crowd = u.pos;
    }
    auto cast = [&](Power pw, Vec2 at = {}) {
        Command c;
        c.type = Command::Type::Power;
        c.building = uint32_t(pw);
        c.target = at;
        return sim.command(player, c) == CommandResult::Ok;
    };
    const int s = sim.kleos(Faction::Sparta), t = sim.kleos(Faction::Thebes);
    const bool sparta_ahead = s >= t;
    // Daimons heal the side that is behind: beside the Theban crowd when the Spartan leads, beside the hero when Thebes does.
    if (sim.divines().size() < 2) {
        if (sparta_ahead && best >= 2 && cast(Power::Daimon, crowd)) return;
        if (!sparta_ahead && hero_alive && cast(Power::Daimon, hero_pos)) return;
    }
    // Hinder whoever is ahead; the dearer powers when Devotion allows.
    if (sparta_ahead) {
        if (hero_alive && sim.shop().exists() && distance(hero_pos, sim.shop().pos) <= 20.0f && cast(Power::MarketFever)) return;
        if (hero_alive && cast(Power::LameFoot)) return;
        if (hero_alive && in_maze(hero_pos) && cast(Power::WakeMinotaur)) return;  // the Labyrinth is where he hides
        if (hero_alive && !in_maze(hero_pos)) {
            for (const auto& [sid, sh] : sim.shrines())
                if (distance(sh.pos, hero_pos) <= 10.0f && sh.cooldown <= 0 && cast(Power::SealShrines)) return;
            for (const auto& [bid, b] : sim.beasts())
                if (b.hp > 0 && distance(b.pos, hero_pos) <= 40.0f && cast(Power::RouseBeasts)) return;
            const auto hh = sim.heroes().find(hero_id);
            if (hh != sim.heroes().end() && cast(Power::Smite, hero_pos + hh->second.vel * sim.config().gods.smite_delay_s)) return;  // where he will be
        }
        if (hero_alive && cast(Power::Summon, hero_pos + Vec2{18.0f, 0})) return;
    } else {
        if (best >= 6 && cast(Power::Plague)) return;
        if (best >= 3 && cast(Power::Smite, crowd)) return;
        if (best >= 4 && cast(Power::Earthquake, crowd)) return;
        if (cast(Power::BadHarvest)) return;
        if (cast(Power::Stillness)) return;
    }
    (void)hero_id;
    (void)me;
}

// ---- Merchants: keep a ship or two at sea, hire guards once the shop has something worth taking -------------------

void Bot::think_merchants(Sim& sim, uint8_t player) {
    if (clock_ < next_decision_) return;
    next_decision_ = clock_ + 3.0;
    auto act = [&](MerchantAction a, float x = 0, float y = 0) {
        Command c;
        c.type = Command::Type::Trade;
        c.building = uint32_t(a);
        c.target = {x, y};
        return sim.command(player, c) == CommandResult::Ok;
    };
    // Prices stay at the list price: the bot is a fixture of the world, not a balance lever.
    if (sim.shop().till >= 150 && sim.merchant().guards < 2 && act(MerchantAction::Guard)) return;
    act(MerchantAction::Ship);
    if (sim.player(player)->bronze >= 100) act(MerchantAction::Caravan);  // a caravan or two keep the posts and the port busy
}

// ---- Thebes: raise units, gather a wave, send shields and brutes at the front, runners wide --------

void Bot::think_thebes(Sim& sim, uint8_t player) {
    if (clock_ < next_decision_) return;
    next_decision_ = clock_ + 0.5;

    // Workers first: Bronze comes from them. Four early, up to six once the mines are ours.
    {
        int workers = 0, queued = 0;
        for (const auto& [id, u] : sim.units())
            if (u.owner == player && u.kind == UnitKind::Worker) ++workers;
        for (const auto& [id, b] : sim.buildings())
            if (b.owner == player)
                for (const auto& q : b.queue) queued += q == UnitKind::Worker;
        const int want = (clock_ < 120 ? 5 : 8);
        if (workers + queued < want) {
            for (const auto& [id, b] : sim.buildings()) {
                if (b.kind != BuildingKind::ToothField || b.owner != player || b.build_left > 0 || b.queue.size() >= 2) continue;
                Command c;
                c.type = Command::Type::Sow;
                c.building = id;
                c.kind = UnitKind::Worker;
                if (sim.command(player, c) == CommandResult::Ok) break;
            }
        }
    }

    // Trade: one Trader to carry the Spartan's goods to the port, once there is Bronze to spare.
    if (sim.player(player)->bronze >= 60 && sim.port().exists()) {
        bool have = false;
        for (const auto& [uid, u] : sim.units()) have |= u.owner == player && u.hp > 0 && u.kind == UnitKind::Trader;
        for (const auto& [bid, b] : sim.buildings())
            if (b.owner == player)
                for (const auto& q : b.queue) have |= q == UnitKind::Trader;
        if (!have)
            for (const auto& [id, b] : sim.buildings()) {
                if (b.kind != BuildingKind::ToothField || b.owner != player || b.build_left > 0 || b.queue.size() >= 2) continue;
                Command c;
                c.type = Command::Type::Sow;
                c.building = id;
                c.kind = UnitKind::Trader;
                if (sim.command(player, c) == CommandResult::Ok) break;
            }
    }

    // Mix: mostly runners and shieldwalls, a brute now and then to anchor.
    for (const auto& [id, b] : sim.buildings()) {
        if (b.kind != BuildingKind::ToothField || b.owner != player || b.build_left > 0 || b.queue.size() >= 2) continue;
        Command c;
        c.type = Command::Type::Sow;
        c.building = id;
        const int n = sow_counter_;
        if (style_.brute_every > 0 && n % style_.brute_every == style_.brute_every - 1) c.kind = UnitKind::Brute;
        else if (n % 7 == 3 && sim.unit_unlocked(player, UnitKind::Slinger)) c.kind = UnitKind::Slinger;   // support troops once the build-up is over
        else if (n % 11 == 5 && sim.unit_unlocked(player, UnitKind::Drummer)) c.kind = UnitKind::Drummer;
        else c.kind = (n % 2 == 0) ? UnitKind::Runner : UnitKind::Shieldwall;
        if (sim.command(player, c) == CommandResult::Ok) ++sow_counter_;
    }

    // Expand: a third tooth field once there is Bronze to spare, beside the first one.
    if (style_.expand && sim.player(player)->bronze >= 150) {
        size_t fields = 0;
        Vec2 anchor;
        for (const auto& [id, b] : sim.buildings())
            if (b.kind == BuildingKind::ToothField && b.owner == player) ++fields, anchor = b.pos;
        if (fields >= 2 && fields < 3) {
            Command c;
            c.type = Command::Type::Build;
            c.target = sim.map().nearest_walkable(anchor + Vec2{noise() > 0 ? 9.0f : -9.0f, 8.0f});
            sim.command(player, c);
        }
    }

    // Claim: a pair of runners walks to the nearest mine that is nobody's (the far half of the map).
    if (style_.expand) {
        for (auto it = claimers_.begin(); it != claimers_.end();)
            it = sim.units().count(*it) ? std::next(it) : claimers_.erase(it);
        const Vec2 home0 = sim.map().start("thebes");
        const Node* target = nullptr;
        for (const auto& [id, n] : sim.nodes())
            if (n.owner != Faction::Thebes && (!target || distance(n.pos, home0) < distance(target->pos, home0))) target = &n;
        if (target && claimers_.size() < 2) {
            for (const auto& [id, u] : sim.units())
                if (u.owner == player && u.kind == UnitKind::Runner && !dispatched_.count(id) && claimers_.size() < 2) {
                    claimers_.insert(id);
                    dispatched_.insert(id);
                }
        }
        if (target && !claimers_.empty()) {
            Command c;
            c.type = Command::Type::Move;
            c.target = target->pos;
            c.units.assign(claimers_.begin(), claimers_.end());
            sim.command(player, c);
        } else if (!target && !claimers_.empty()) {
            Command c;  // everything is claimed: come home and join the next wave
            c.type = Command::Type::Move;
            c.target = sim.map().start("thebes");
            c.units.assign(claimers_.begin(), claimers_.end());
            sim.command(player, c);
            for (uint32_t id : claimers_) dispatched_.erase(id);
            claimers_.clear();
        }
    }

    if (clock_ < next_orders_) return;
    next_orders_ = clock_ + style_.order_period;

    // Go for the nearest Spartan Standard; otherwise the Spartan start.
    const Vec2 home = sim.map().start("thebes");
    Vec2 goal = sim.map().start("sparta");
    float best = 1e30f;
    for (const auto& [id, b] : sim.buildings()) {
        if (b.kind != BuildingKind::Standard) continue;
        const float d = distance(b.pos, home);
        if (d < best) best = d, goal = b.pos;
    }

    auto send = [&](const std::vector<uint32_t>& ids, Command::Type type, Vec2 target) {
        for (size_t i = 0; i < ids.size(); i += 64) {
            Command c;
            c.type = type;
            c.target = target;
            c.units.assign(ids.begin() + long(i), ids.begin() + long(std::min(ids.size(), i + 64)));
            sim.command(player, c);
        }
    };
    auto alive = [&](std::vector<uint32_t>& ids) {
        ids.erase(std::remove_if(ids.begin(), ids.end(), [&](uint32_t id) { return sim.units().count(id) == 0; }), ids.end());
    };

    // Waves in flight: march to a staging point (units are different speeds, so they would
    // otherwise arrive one at a time and die one at a time), then hit together.
    for (Wave& w : waves_) {
        alive(w.anchors);
        alive(w.swarm);
        if (w.launched) {
            // stragglers that went idle join the attack
            Command regroup;
            regroup.type = Command::Type::AttackMove;
            regroup.target = goal;
            for (auto* ids : {&w.anchors, &w.swarm})
                for (uint32_t id : *ids)
                    if (sim.units().at(id).order == Unit::Order::Idle && regroup.units.size() < 64) regroup.units.push_back(id);
            if (!regroup.units.empty()) sim.command(player, regroup);
            continue;
        }
        int total = 0, ready = 0;
        for (uint32_t id : w.anchors) ++total, ready += distance(sim.units().at(id).pos, w.stage) < 16.0f;
        for (uint32_t id : w.swarm) ++total, ready += distance(sim.units().at(id).pos, w.stage_flank) < 16.0f;
        if (total > 0 && (ready * 10 >= total * 8 || clock_ - w.t0 > 45.0)) {
            w.launched = true;
            send(w.anchors, Command::Type::AttackMove, goal);
            send(w.swarm, Command::Type::AttackMove, goal);
        }
    }
    waves_.erase(std::remove_if(waves_.begin(), waves_.end(), [](const Wave& w) { return w.anchors.empty() && w.swarm.empty(); }), waves_.end());

    // A new wave forms once enough units stand at home.
    std::vector<uint32_t> fresh;
    for (const auto& [id, u] : sim.units())
        if (u.owner == player && u.kind != UnitKind::Worker && !dispatched_.count(id)) fresh.push_back(id);
    if (int(fresh.size()) < style_.wave_size) return;

    Wave w;
    w.t0 = clock_;
    for (uint32_t id : fresh) {
        (sim.units().at(id).kind == UnitKind::Runner ? w.swarm : w.anchors).push_back(id);
        dispatched_.insert(id);
    }
    // Staging point: 60 m short of the goal along the real route.
    w.stage = goal;
    {
        const auto route = sim.map().find_path(home, goal);
        float remaining = 60.0f;
        Vec2 at = goal;
        for (size_t i = route.size(); i-- > 0;) {
            const Vec2 from = i > 0 ? route[i - 1] : home;
            const float seg = distance(route[i], from);
            if (seg >= remaining) {
                at = route[i] + normalized(from - route[i]) * remaining;
                break;
            }
            remaining -= seg;
            at = from;
        }
        w.stage = sim.map().nearest_walkable(at);
    }
    w.stage_flank = w.stage;
    if (style_.flank) {
        const Vec2 dir = normalized(goal - w.stage);
        const Vec2 side{-dir.y, dir.x};
        const float sgn = noise() > 0 ? 1.0f : -1.0f;
        const Vec2 wp = sim.map().nearest_walkable(w.stage + side * (sgn * 24.0f));
        if (sim.map().path_length(w.stage, wp) >= 0 && sim.map().path_length(w.stage, wp) < 80.0f) w.stage_flank = wp;
    }
    send(w.anchors, Command::Type::Move, w.stage);
    send(w.swarm, Command::Type::Move, w.stage_flank);
    waves_.push_back(std::move(w));
}

// ---- Sparta: take ground, plant, fight what comes ----------------------------------

void Bot::think_sparta(Sim& sim, uint8_t player) {
    const Player& p = *sim.player(player);
    auto hit = sim.heroes().find(p.hero);
    if (hit == sim.heroes().end() || !hit->second.alive) return;
    const Hero& h = hit->second;
    const GameMap& map = sim.map();

    // Goods: sell to a Trader in reach, else at the shop if standing at it (the bot does not hunt for goods itself:
    // they come from plundered cargo).
    if (p.goods > 0) {
        Command c;
        c.type = Command::Type::Sell;
        for (const auto& [uid, u] : sim.units())
            if (u.kind == UnitKind::Trader && u.hp > 0 && distance(u.pos, h.pos) <= sim.config().trade.trader_reach) c.building = uid;
        sim.command(player, c);  // refusals (not at the shop, nothing to buy with) are fine
    }

    HeroInput in;
    in.seq = uint32_t(sim.tick_count());

    // Aim error is re-drawn a few times a second (a hand, not a tremor).
    if (clock_ >= aim_resample_) {
        aim_resample_ = clock_ + 0.25;
        aim_error_ = noise() * (1.0f - style_.skill) * 0.12f;
    }

    // Pick a target among what we can see: close ones first, but do not waste javelins on
    // a shield held up to us when something softer is in range; a brute that is not the
    // closest comes after runners (they are the ones that close fast).
    const Unit* target = nullptr;
    float best = 1e30f, best_score = 1e30f;
    int near_count = 0;
    for (const auto& [id, u] : sim.units()) {
        const float d = distance(u.pos, h.pos);
        if (d < 12.0f) ++near_count;
        if (d > 40.0f) continue;
        if (map.ray_distance(h.pos, normalized(u.pos - h.pos), d) < d - 0.5f) continue;
        float score = d;
        if (u.kind == UnitKind::Shieldwall) {
            const Vec2 facing{std::cos(u.heading), std::sin(u.heading)};
            const float front = -(facing.x * (h.pos.x - u.pos.x) + facing.y * (h.pos.y - u.pos.y)) / std::max(d, 0.1f);
            if (front < -0.5f) score += 25.0f * style_.skill;  // its shield faces us
        }
        if (u.kind == UnitKind::Runner) score -= 6.0f * style_.skill;
        if (score < best_score) best_score = score, best = d, target = &u;
    }

    if (clock_ > strafe_flip_) strafe_flip_ = clock_ + 0.8 + 0.8 * double(unit(rng_)), strafe_ = -strafe_;

    // Hurt: fall back toward home (our start), shooting whatever is in front if there is something.
    const bool hurt = float(h.hp) < style_.retreat_hp;

    if (target) {
        // A javelin takes time to arrive and falls on the way: lead a moving target and aim a little high.
        const float flight = std::min(1.0f, distance(target->pos, h.pos) / 60.0f);
        Vec2 aim_at = target->pos;
        if (target->moving) aim_at = aim_at + Vec2{std::cos(target->heading), std::sin(target->heading)} * (stats_of(target->kind).speed * flight * 0.9f);
        const Vec2 to = aim_at - h.pos;
        const float drop = std::max(0.0f, 0.5f * 9.0f * flight * flight - 0.4f);
        in.pitch = int16_t(std::clamp(std::atan2(drop, std::max(1.0f, length(to))) * (32767.0f / 1.5707963f), 0.0f, 12000.0f));
        const float yaw_err = aim_error_;
        const float ang = std::atan2(to.y, to.x) + yaw_err;
        in.yaw = yaw_for({std::cos(ang), std::sin(ang)});
        in.buttons = kBtnFire;
        if (best < 3.5f) in.buttons |= kBtnBash;
        const float want_min = style_.hold_min + 3.0f * float(near_count > 3);
        if (hurt) {
            // run away from the target, toward home, firing back
            in.move_y = -127;
        } else {
            in.move_y = best < want_min ? int8_t(-127) : (best > style_.hold_max ? int8_t(70) : int8_t(0));
        }
        in.move_x = int8_t(100 * strafe_);
        // jump now and then: an airborne target is no easier to hit, but it dodges melee
        if (best < 8.0f && (uint32_t(clock_ * 2.5) % 5) == 0) in.buttons |= kBtnJump;
        sim.set_hero_input(player, in);
        return;
    }

    // No enemy in sight.
    Vec2 goal = map.start("sparta");
    const auto chokes = map.features_of("chokepoint");
    if (!hurt && style_.plant_first && !chokes.empty()) {
        const Vec2 choke = map.tile_center(chokes[0]->tx, chokes[0]->ty);
        goal = choke + normalized(map.start("sparta") - choke) * 12.0f;
    }
    // Standards worth defending: stay near the one we hold, if any.
    for (const auto& [id, b] : sim.buildings())
        if (b.kind == BuildingKind::Standard && b.owner == player) goal = b.pos + normalized(map.start("sparta") - b.pos) * 3.0f;
    // Raid: with a Standard down, go and stand on the nearest Theban mine until it is stripped.
    if (style_.raid && !hurt && sim.player(player)->standards > 0) {
        const Node* mine = nullptr;
        for (const auto& [id, n] : sim.nodes())
            if (n.owner == Faction::Thebes && (!mine || distance(n.pos, h.pos) < distance(mine->pos, h.pos))) mine = &n;
        if (mine) goal = mine->pos;
    }
    goal = map.nearest_walkable(goal);

    if (distance(h.pos, goal) < 4.0f) {
        in.buttons = (uint32_t(clock_ * 2.0) % 2) ? kBtnPlant : 0;
        in.yaw = yaw_for(map.start("thebes") - h.pos);
        sim.set_hero_input(player, in);
        return;
    }

    route_age_ += sim.dt();
    if (route_.empty() || route_index_ >= route_.size() || distance(route_goal_, goal) > 1.0f || route_age_ > 2.0) {
        route_ = map.find_path(h.pos, goal);
        route_index_ = 0;
        route_goal_ = goal;
        route_age_ = 0;
    }
    while (route_index_ < route_.size() && distance(h.pos, route_[route_index_]) < 1.2f) ++route_index_;
    if (route_index_ < route_.size()) {
        in.yaw = yaw_for(route_[route_index_] - h.pos);
        in.move_y = 127;
    }
    sim.set_hero_input(player, in);
}

}  // namespace gorgo::game
