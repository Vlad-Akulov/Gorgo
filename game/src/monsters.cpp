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
        e.acfg = e.beh.aggro;
        const wander::AttackKind k = e.beh.attack.kind;
        if (k == wander::AttackKind::kRanged || k == wander::AttackKind::kBreath || k == wander::AttackKind::kStomp)  // stop at reach
            e.acfg.melee_radius_cm = std::min<uint32_t>(std::max(e.acfg.melee_radius_cm, e.beh.attack.range_cm * 7 / 10), e.acfg.aggro_radius_cm * 9 / 10);
        const MonsterState s0 = pure_state(e, 0);
        e.here = {s0.x_cm, s0.y_cm};
        if (e.route) e.agent.emplace(&*e.route, e.seed, e.agent_id, e.acfg, 0);
    }
    stepped_ = 0;
    fx_.clear();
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
    const wander::AggroConfig& a = e.acfg;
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

namespace {
constexpr int kHz = 20;
constexpr int64_t kProjectileCmps = 2400;   // a thrown or shot projectile: 24 m/s
constexpr uint32_t kProjectileRadiusCm = 100;
constexpr uint32_t kConeHalfTurns = 5461;   // 30 degrees either side of the aim
constexpr uint32_t kChargeCmps = 1400;      // a charge runs at 14 m/s ...
constexpr uint32_t kChargeContactCm = 200;  // ... and hits what it brushes within 2 m
constexpr int kFxTicks = 10;                // cones, rings and streaks stay half a second

uint64_t key_of(uint32_t id, bool hero) { return uint64_t(id) | (hero ? (1ull << 32) : 0); }

uint16_t heading_to(wander::Point from, wander::Point to) { return wander::atan2_turns(int64_t(to.y) - from.y, int64_t(to.x) - from.x); }

bool in_cone(wander::Point apex, uint16_t aim, uint32_t len_cm, wander::Point p) {
    if (dist_cm(apex, p) > uint64_t(len_cm) + 50) return false;
    if (apex.x == p.x && apex.y == p.y) return true;
    const uint32_t d = uint16_t(heading_to(apex, p) - aim);
    return std::min(d, 65536 - d) <= kConeHalfTurns;
}

// Distance (cm) from p to the segment a..b, all in Q8.
double seg_dist_cm(int64_t ax, int64_t ay, int64_t bx, int64_t by, wander::Point p) {
    const double px = double(p.x) * 256, py = double(p.y) * 256;
    const double dx = double(bx - ax), dy = double(by - ay);
    const double l2 = dx * dx + dy * dy;
    double t = l2 > 0 ? ((px - double(ax)) * dx + (py - double(ay)) * dy) / l2 : 0;
    t = std::clamp(t, 0.0, 1.0);
    return std::hypot(px - (double(ax) + t * dx), py - (double(ay) + t * dy)) / 256.0;
}
}  // namespace

std::vector<MonsterHost::Hit> MonsterHost::step(uint64_t tick20, const std::vector<Target>& targets) {
    std::vector<Hit> hits;
    if (tick20 <= stepped_) return hits;
    if (tick20 - stepped_ > 400) stepped_ = tick20 - 400;
    for (uint64_t t = stepped_ + 1; t <= tick20; ++t) {
        // projectiles in flight first: they were launched on an earlier tick
        for (Fx& f : fx_) {
            ++f.age;
            if (f.shape != uint8_t(FxShape::Projectile)) continue;
            int64_t nx = f.qx + f.vx, ny = f.qy + f.vy;
            bool walled = false;
            if (map_) {  // a wall or a hill in the way stops it where it meets the terrain
                const Vec2 a{float(f.qx) / 25600.0f, float(f.qy) / 25600.0f};
                const double len = std::hypot(double(f.vx), double(f.vy)) / 25600.0;  // metres this tick
                const Vec2 dir{float(double(f.vx) / 25600.0 / len), float(double(f.vy) / 25600.0 / len)};
                const float reach = map_->ray_distance(a, dir, float(len));
                if (reach < float(len) - 1e-4f) {
                    nx = f.qx + int64_t(std::llround(double(dir.x) * double(reach) * 25600.0));
                    ny = f.qy + int64_t(std::llround(double(dir.y) * double(reach) * 25600.0));
                    walled = true;
                }
            }
            const Target* hit = nullptr;
            double best = double(kProjectileRadiusCm);
            for (const Target& c : targets) {
                const double d = seg_dist_cm(f.qx, f.qy, nx, ny, c.pos);
                if (d <= best) best = d, hit = &c;
            }
            f.qx = nx, f.qy = ny;
            f.pos = {int32_t(nx >> 8), int32_t(ny >> 8)};
            if (hit) {
                hits.push_back({hit->id, hit->hero, f.damage, f.owner});
                f.age = f.life;  // spent
            } else if (walled) {
                f.age = f.life;  // splintered on the terrain
            }
        }
        fx_.erase(std::remove_if(fx_.begin(), fx_.end(), [](const Fx& f) { return f.age >= f.life; }), fx_.end());

        for (Entry& e : entries_) {
            const wander::Attack& at = e.beh.attack;
            const wander::Point here = e.here;
            // what it hunts: the nearest target for a mobile monster; an anchored one only what is within reach
            const Target* tg = e.evade > 0 ? nullptr : nearest(targets, here, e.kind == 2 ? uint64_t(at.range_cm) : UINT64_MAX);
            if (e.evade > 0) --e.evade;
            if (e.agent) {
                std::optional<wander::Point> tp;
                if (tg) tp = tg->pos;
                e.agent->step(tp);
                e.mode = int(e.agent->mode());
            } else if (e.lair) {
                if (e.mode == 0) {  // not engaged: the lair's pure position
                    const wander::LairSample p = e.lair->sample(e.seed, t);
                    e.qx = int64_t(p.pos.x) * 256, e.qy = int64_t(p.pos.y) * 256;
                }
                step_lair(e, t, tg);
            }
            e.chase_ticks = e.mode == 1 ? e.chase_ticks + 1 : e.mode == 0 ? 0 : e.chase_ticks;  // returning and re-aggroing keeps the clock running
            if (e.chase_ticks > kMaxChaseTicks) {  // too long: give up, go home, and ignore everyone for a while
                e.chase_ticks = 0, e.evade = kEvadeTicks, e.windup = 0, e.dash = 0;
                if (e.agent) e.agent->force_return(), e.mode = int(e.agent->mode());
                else e.mode = 2;
            }
            // a charge overrides where the chase put it
            if (e.dash > 0 && e.mode != 1) e.dash = 0;
            if (e.dash > 0) {
                --e.dash;
                const double rad = double(e.aim) * 6.283185307179586 / 65536.0;
                const wander::Point np{int32_t(std::lround(double(e.here.x) + std::cos(rad) * double(kChargeCmps) / kHz)),
                                       int32_t(std::lround(double(e.here.y) + std::sin(rad) * double(kChargeCmps) / kHz))};
                if ((e.ground && !e.ground->at(np)) || (map_ && !map_->walkable({from_cm(np.x), from_cm(np.y)}))) {
                    e.dash = 0;  // the ground ends here
                } else {
                    if (e.agent) e.agent->set_position(np), e.agent->set_heading(e.aim);
                    else e.qx = int64_t(np.x) * 256, e.qy = int64_t(np.y) * 256, e.heading = e.aim;
                    e.here = np;
                    for (const Target& c : targets)
                        if (dist_cm(np, c.pos) <= kChargeContactCm && std::find(e.dash_hit.begin(), e.dash_hit.end(), key_of(c.id, c.hero)) == e.dash_hit.end()) {
                            e.dash_hit.push_back(key_of(c.id, c.hero));
                            hits.push_back({c.id, c.hero, scaled(at.damage), e.agent_id});
                        }
                }
            }
            if (e.mode != 0) {
                if (e.agent) {
                    const wander::PackedState ps = e.agent->pack_state();
                    e.cur = pure_state(e, t);
                    e.cur.x_cm = ps.x, e.cur.y_cm = ps.y, e.cur.heading = ps.heading, e.cur.mode = uint8_t(e.mode);
                    e.cur.flags = (ps.flags & wander::kFlagMoving) ? kMonsterMoving : 0;
                } else {
                    e.cur = pure_state(e, t);
                    e.cur.x_cm = int32_t(e.qx >> 8), e.cur.y_cm = int32_t(e.qy >> 8), e.cur.heading = e.heading;
                    e.cur.mode = uint8_t(e.mode), e.cur.flags = e.moving ? kMonsterMoving : 0;
                }
                if (e.dash > 0) e.cur.flags = kMonsterMoving, e.cur.heading = e.aim;
            }
            const MonsterState now = e.mode != 0 ? e.cur : pure_state(e, t);
            e.here = {now.x_cm, now.y_cm};

            // the strike cycle: only a monster in chase (or an anchored one) swings
            if (e.cooldown > 0) --e.cooldown;
            if (at.kind == wander::AttackKind::kNone || at.damage == 0 || e.dash > 0) continue;
            if (e.windup > 0) {
                if (--e.windup == 0) {
                    release(e, targets, hits);
                    e.cooldown = int((uint64_t(at.cooldown_cs) * kHz + 99) / 100);
                }
                continue;
            }
            const bool can = e.kind == 2 || e.mode == 1;
            if (!can || !tg || e.cooldown > 0) continue;
            const bool charge = at.kind == wander::AttackKind::kCharge && e.kind != 2;  // a charge wants a run-up
            const uint64_t reach = charge ? uint64_t(at.range_cm) * 2 : uint64_t(at.range_cm) + 100;
            if (dist_cm(e.here, tg->pos) > reach) continue;
            e.windup = int(std::max<uint64_t>(1, (uint64_t(at.windup_cs) * kHz + 99) / 100));
            e.wtarget = tg->id, e.whero = tg->hero;
            e.aim = heading_to(e.here, tg->pos);  // the direction is committed now: moving out of it dodges
        }
        stepped_ = t;
    }
    return hits;
}

// Whether terrain that blocks sight lies between two points (water does not).
bool MonsterHost::clear_line(wander::Point a, wander::Point b) const {
    if (!map_) return true;
    const Vec2 from{from_cm(a.x), from_cm(a.y)}, to{from_cm(b.x), from_cm(b.y)};
    const float d = distance(from, to);
    if (d < 0.01f) return true;
    return map_->ray_distance(from, (to - from) * (1.0f / d), d) >= d - 0.3f;
}

int MonsterHost::scaled(uint32_t damage) const { return int(uint64_t(damage) * uint64_t(damage_pct_) / 100); }

// The end of a wind-up: what the attack kind does.
void MonsterHost::release(Entry& e, const std::vector<Target>& targets, std::vector<Hit>& hits) {
    const wander::Attack& at = e.beh.attack;
    auto add_fx = [&](FxShape shape, uint16_t size, int life) {
        Fx f;
        f.shape = uint8_t(shape), f.pos = e.here, f.heading = e.aim, f.owner = e.agent_id, f.size_cm = size, f.life = life;
        fx_.push_back(f);
        return &fx_.back();
    };
    switch (at.kind) {
        case wander::AttackKind::kRanged: {
            Fx* f = add_fx(FxShape::Projectile, uint16_t(kProjectileCmps), int((uint64_t(at.range_cm) + 300) * kHz / uint64_t(kProjectileCmps)) + 2);
            const double rad = double(e.aim) * 6.283185307179586 / 65536.0;
            f->qx = int64_t(e.here.x) * 256, f->qy = int64_t(e.here.y) * 256;
            f->vx = int64_t(std::lround(std::cos(rad) * double(kProjectileCmps) * 256 / kHz));
            f->vy = int64_t(std::lround(std::sin(rad) * double(kProjectileCmps) * 256 / kHz));
            f->damage = scaled(at.damage);
            break;
        }
        case wander::AttackKind::kBreath:
            add_fx(FxShape::Cone, uint16_t(std::min<uint32_t>(at.range_cm, 65535)), kFxTicks);
            for (const Target& c : targets)
                if (in_cone(e.here, e.aim, at.range_cm, c.pos) && clear_line(e.here, c.pos)) hits.push_back({c.id, c.hero, scaled(at.damage), e.agent_id});
            break;
        case wander::AttackKind::kStomp:
            add_fx(FxShape::Ring, uint16_t(std::min<uint32_t>(at.range_cm, 65535)), kFxTicks);
            for (const Target& c : targets)
                if (dist_cm(e.here, c.pos) <= uint64_t(at.range_cm) + 50) hits.push_back({c.id, c.hero, scaled(at.damage), e.agent_id});
            break;
        case wander::AttackKind::kCharge:
            if (e.kind != 2) {  // an anchored one cannot run: it strikes what is in reach like a melee monster
                const uint32_t len = at.range_cm * 5 / 2;
                e.dash = int((uint64_t(len) * kHz + kChargeCmps - 1) / kChargeCmps);
                e.dash_hit.clear();
                add_fx(FxShape::Streak, uint16_t(std::min<uint32_t>(len, 65535)), kFxTicks);
                break;
            }
            [[fallthrough]];
        default:  // melee: the target may have stepped away during the wind-up (reach plus 3 m of grace)
            for (const Target& c : targets)
                if (c.id == e.wtarget && c.hero == e.whero && dist_cm(e.here, c.pos) <= uint64_t(at.range_cm) + 300)
                    hits.push_back({c.id, c.hero, scaled(at.damage), e.agent_id});
    }
}

}  // namespace gorgo::game
