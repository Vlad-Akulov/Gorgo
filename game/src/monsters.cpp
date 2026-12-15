#include "gorgo/game/monsters.h"

#include <algorithm>
#include <cmath>

namespace gorgo::game {

std::shared_ptr<MonsterHost> MonsterHost::load(const std::string& map_json, const std::string& behavior_dir, std::string* err) {
    auto h = std::make_shared<MonsterHost>();
    h->map_json_ = map_json;
    if (!wander::load_behavior_dir(behavior_dir, h->behaviors_, err)) return nullptr;
    // Layered maps have terrain to keep lair monsters on their ground; grid maps do not, so lairs roam freely there.
    std::string ignore;
    h->have_ground_ = wander::load_ground_mask(map_json, wander::GroundKind::kLand, h->land_, &ignore) &&
                      wander::load_ground_mask(map_json, wander::GroundKind::kSea, h->sea_, &ignore);
    if (!h->reset(0, err)) return nullptr;
    return h;
}

bool MonsterHost::reset(uint64_t match_seed, std::string* err) {
    wander::SpawnPlan plan;
    if (!wander::plan_spawns(map_json_, behaviors_, match_seed, plan, err)) return false;
    std::vector<Entry> out;
    for (const wander::SpawnSpec& s : plan.spawns) {
        Entry e;
        e.agent_id = s.agent_id, e.kind = 0, e.map_id = s.map_id, e.behavior = s.behavior_name;
        e.route = s.route, e.seed = s.seed, e.beh = s.behavior;
        e.pos = s.route_cfg.points.front();
        out.push_back(std::move(e));
    }
    for (const wander::LairSpec& l : plan.lairs) {
        const wander::GroundMask* g = have_ground_ ? (l.layer == "sea" ? &sea_ : &land_) : nullptr;
        std::string lerr;
        auto w = wander::make_lair(l, g, &lerr);
        if (!w) {
            if (err) *err = lerr;
            return false;
        }
        Entry e;
        e.agent_id = l.agent_id, e.kind = 1, e.map_id = l.map_id, e.behavior = l.behavior_name;
        e.lair = std::move(w), e.seed = l.seed, e.pos = l.pos, e.beh = l.behavior, e.ground = g;
        out.push_back(std::move(e));
    }
    for (const wander::ZoneSpec& z : plan.zones) {
        Entry e;
        e.agent_id = z.agent_id, e.kind = 2, e.map_id = z.map_id, e.behavior = z.behavior_name, e.pos = z.pos, e.beh = z.behavior;
        out.push_back(std::move(e));
    }
    std::sort(out.begin(), out.end(), [](const Entry& a, const Entry& b) { return a.agent_id < b.agent_id; });
    entries_ = std::move(out);  // (the labyrinth monster is not roaming: left to the labyrinth code)
    for (Entry& e : entries_) {  // after the sort: an Agent points at its own entry's route
        const MonsterState s0 = pure_state(e, 0);
        e.here = {s0.x_cm, s0.y_cm};
        if (e.route) e.agent.emplace(&*e.route, e.seed, e.agent_id, e.beh.aggro, 0);
    }
    stepped_ = 0;
    return true;
}

MonsterState MonsterHost::state(size_t i, uint64_t tick20) const {
    const Entry& e = entries_[i];
    MonsterState s = e.mode != 0 ? e.cur : pure_state(e, tick20);
    if (e.windup > 0) s.flags |= kMonsterSwing;
    return s;
}

namespace {
uint64_t dist_cm(wander::Point a, wander::Point b) {
    const double dx = double(a.x) - double(b.x), dy = double(a.y) - double(b.y);
    return uint64_t(std::sqrt(dx * dx + dy * dy));
}
}  // namespace

// The Agent's machine (wander.cpp), around a lair's schedule instead of a Route. Floating point is fine here: only
// the server computes chase, clients are sent the result.
void MonsterHost::step_lair(Entry& e, uint64_t tick, const Target* t) {
    const wander::AggroConfig& a = e.beh.aggro;
    const wander::LairSample sched = e.lair->sample(e.seed, tick);
    auto cur = [&] { return wander::Point{int32_t(e.qx >> 8), int32_t(e.qy >> 8)}; };
    auto toward = [&](wander::Point g, uint32_t speed, uint32_t stop) {
        const double dx = (double(g.x) * 256 - double(e.qx)) / 256, dy = (double(g.y) * 256 - double(e.qy)) / 256;
        const double d = std::sqrt(dx * dx + dy * dy);
        if (d <= double(stop) || d < 1e-9) { e.moving = false; return; }
        const double step = std::min(d - double(stop), double(speed) / double(wander::kSpawnTickHz));
        const int64_t nx = e.qx + int64_t(dx / d * step * 256), ny = e.qy + int64_t(dy / d * step * 256);
        const wander::Point np{int32_t(nx >> 8), int32_t(ny >> 8)};
        e.heading = wander::atan2_turns(int64_t(dy), int64_t(dx));
        if (e.ground && !e.ground->at(np)) { e.moving = false; return; }  // never off its ground
        e.qx = nx, e.qy = ny, e.moving = true;
    };
    const wander::Point me = cur();
    const uint64_t tdist = t ? dist_cm(me, t->pos) : UINT64_MAX;
    const uint64_t sdist = dist_cm(me, sched.pos);
    auto snap_to_schedule = [&] {
        e.mode = 0, e.qx = int64_t(sched.pos.x) * 256, e.qy = int64_t(sched.pos.y) * 256;
        e.heading = sched.heading, e.moving = sched.moving;
    };
    switch (e.mode) {
        case 0:
            if (t && tdist < a.aggro_radius_cm) {
                e.mode = 1;
                toward(t->pos, a.chase_speed_cmps, a.melee_radius_cm);
            } else {
                e.qx = int64_t(sched.pos.x) * 256, e.qy = int64_t(sched.pos.y) * 256;
                e.heading = sched.heading, e.moving = sched.moving;
            }
            break;
        case 1:
            if (!t || tdist > a.leash_radius_cm || sdist > a.tether_radius_cm) {
                e.mode = 2;
                toward(sched.pos, a.return_speed_cmps, 0);
            } else {
                toward(t->pos, a.chase_speed_cmps, a.melee_radius_cm);
            }
            break;
        default:
            if (t && tdist < a.reaggro_radius_cm && sdist <= a.tether_radius_cm) {
                e.mode = 1;
                toward(t->pos, a.chase_speed_cmps, a.melee_radius_cm);
            } else if (sdist <= a.snap_radius_cm) {
                snap_to_schedule();
            } else {
                toward(sched.pos, a.return_speed_cmps, 0);
            }
    }
}

namespace {
const MonsterHost::Target* nearest(const std::vector<MonsterHost::Target>& ts, wander::Point p, uint64_t max_cm) {
    const MonsterHost::Target* best = nullptr;
    uint64_t bd = max_cm;
    for (const auto& t : ts) {
        const uint64_t d = dist_cm(p, t.pos);
        if (d <= bd && (!best || d < bd)) best = &t, bd = d;
    }
    return best;
}
}  // namespace

MonsterState MonsterHost::pure_state(const Entry& e, uint64_t tick20) const {
    MonsterState s;
    s.id = e.agent_id;
    s.kind = e.kind;
    s.x_cm = e.pos.x;
    s.y_cm = e.pos.y;
    if (e.route) {
        wander::Sample p = e.route->sample(e.seed, tick20);
        s.x_cm = p.pos.x, s.y_cm = p.pos.y, s.heading = p.heading;
        s.flags = p.moving ? kMonsterMoving : 0;
    } else if (e.lair) {
        wander::LairSample p = e.lair->sample(e.seed, tick20);
        s.x_cm = p.pos.x, s.y_cm = p.pos.y, s.heading = p.heading;
        s.flags = p.moving ? kMonsterMoving : 0;
    }
    return s;
}

std::vector<MonsterHost::Hit> MonsterHost::step(uint64_t tick20, const std::vector<Target>& targets) {
    std::vector<Hit> hits;
    if (tick20 <= stepped_) return hits;
    if (tick20 - stepped_ > 400) stepped_ = tick20 - 400;
    constexpr int kHz = 20;
    for (uint64_t t = stepped_ + 1; t <= tick20; ++t) {
        for (Entry& e : entries_) {
            const wander::Attack& at = e.beh.attack;
            const wander::Point here = e.here;
            // what it hunts: the nearest target for a mobile monster; an anchored one only what is within reach
            const Target* tg = nearest(targets, here, e.kind == 2 ? uint64_t(at.range_cm) : UINT64_MAX);
            if (e.agent) {
                std::optional<wander::Point> tp;
                if (tg) tp = tg->pos;
                e.agent->step(tp);
                e.mode = int(e.agent->mode());
                if (e.mode != 0) {
                    const wander::PackedState ps = e.agent->pack_state();
                    e.cur = pure_state(e, t);
                    e.cur.x_cm = ps.x, e.cur.y_cm = ps.y, e.cur.heading = ps.heading, e.cur.mode = uint8_t(e.mode);
                    e.cur.flags = (ps.flags & wander::kFlagMoving) ? kMonsterMoving : 0;
                }
            } else if (e.lair) {
                if (e.mode == 0) {  // not engaged: the lair's pure position
                    const wander::LairSample p = e.lair->sample(e.seed, t);
                    e.qx = int64_t(p.pos.x) * 256, e.qy = int64_t(p.pos.y) * 256;
                }
                step_lair(e, t, tg);
                if (e.mode != 0) {
                    e.cur = pure_state(e, t);
                    e.cur.x_cm = int32_t(e.qx >> 8), e.cur.y_cm = int32_t(e.qy >> 8), e.cur.heading = e.heading;
                    e.cur.mode = uint8_t(e.mode), e.cur.flags = e.moving ? kMonsterMoving : 0;
                }
            }
            const MonsterState now = e.mode != 0 ? e.cur : pure_state(e, t);
            e.here = {now.x_cm, now.y_cm};

            // the strike cycle: only a monster in chase (or an anchored one) swings
            if (e.cooldown > 0) --e.cooldown;
            if (at.kind == wander::AttackKind::kNone || at.damage == 0) continue;
            if (e.windup > 0) {
                if (--e.windup == 0) {
                    const Target* victim = nullptr;  // still there? reach plus 3 m of grace: stepping away dodges it
                    for (const Target& c : targets)
                        if (c.id == e.wtarget && c.hero == e.whero) victim = &c;
                    if (victim && dist_cm(e.here, victim->pos) <= uint64_t(at.range_cm) + 300)
                        hits.push_back({victim->id, victim->hero, int(uint64_t(at.damage) * uint64_t(damage_pct_) / 100), e.agent_id});
                    e.cooldown = int((uint64_t(at.cooldown_cs) * kHz + 99) / 100);
                }
                continue;
            }
            const bool can = e.kind == 2 || e.mode == 1;
            if (!can || !tg || e.cooldown > 0) continue;
            if (dist_cm(e.here, tg->pos) > uint64_t(at.range_cm) + 100) continue;
            e.windup = int(std::max<uint64_t>(1, (uint64_t(at.windup_cs) * kHz + 99) / 100));
            e.wtarget = tg->id, e.whero = tg->hero;
        }
    }
    stepped_ = tick20;
    return hits;
}

}  // namespace gorgo::game
