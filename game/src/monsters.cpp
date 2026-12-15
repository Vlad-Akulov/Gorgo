#include "gorgo/game/monsters.h"

#include <algorithm>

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
        e.route = s.route, e.seed = s.seed;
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
        e.lair = std::move(w), e.seed = l.seed, e.pos = l.pos;
        out.push_back(std::move(e));
    }
    for (const wander::ZoneSpec& z : plan.zones) {
        Entry e;
        e.agent_id = z.agent_id, e.kind = 2, e.map_id = z.map_id, e.behavior = z.behavior_name, e.pos = z.pos;
        out.push_back(std::move(e));
    }
    std::sort(out.begin(), out.end(), [](const Entry& a, const Entry& b) { return a.agent_id < b.agent_id; });
    entries_ = std::move(out);  // (the labyrinth monster is not roaming: left to the labyrinth code)
    return true;
}

MonsterState MonsterHost::state(size_t i, uint64_t tick20) const {
    const Entry& e = entries_[i];
    MonsterState s;
    s.id = e.agent_id;
    s.kind = e.kind;
    s.x_cm = e.pos.x;
    s.y_cm = e.pos.y;
    if (e.route) {
        wander::Sample p = e.route->sample(e.seed, tick20);
        s.x_cm = p.pos.x, s.y_cm = p.pos.y, s.heading = p.heading;
        s.flags = p.moving ? 1 : 0;
    } else if (e.lair) {
        wander::LairSample p = e.lair->sample(e.seed, tick20);
        s.x_cm = p.pos.x, s.y_cm = p.pos.y, s.heading = p.heading;
        s.flags = p.moving ? 1 : 0;
    }
    return s;
}

}  // namespace gorgo::game
