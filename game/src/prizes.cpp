// World events that put a thing on the map to be fought over (docs/features/world-events.md): Pandora's jar, the bronze
// bull, and the three treasures that are picked up and carried.
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"

namespace gorgo::game {

void Sim::start_prize(WorldEvent& e) {
    const WorldEventConfig& c = config_.world_events;
    const float w = map_->world_width(), h = map_->world_height();
    e.pos = map_->nearest_walkable({(0.3f + 0.4f * world_rand()) * w, (0.3f + 0.4f * world_rand()) * h});
    if (e.kind == WorldEventKind::PandoraJar || e.kind == WorldEventKind::BronzeBull) {
        const bool jar = e.kind == WorldEventKind::PandoraJar;
        Beast b;
        b.id = new_id();
        b.kind = jar ? 1 : 2;  // struck as a small beast or a lion; drawn as what it is
        b.home = b.pos = e.pos;
        b.hp = jar ? c.jar_hp : c.bull_hp;
        b.summoned = true;
        b.prize = jar ? kPrizeJar : kPrizeBull;
        beasts_[b.id] = b;
        return;
    }
    treasure_ = {};
    treasure_.id = new_id();
    treasure_.pos = e.pos;
    treasure_.kind = e.kind == WorldEventKind::GoldenFleece ? kCarryFleece : e.kind == WorldEventKind::Thunderbolt ? kCarryBolt : kCarryApple;
}

// The bull stands until somebody strikes it, then charges after whoever did so last, through anything on the way.
void Sim::tick_bull(float dt) {
    const WorldEventConfig& c = config_.world_events;
    for (auto& [id, b] : beasts_) {
        if (b.prize != kPrizeBull || b.hp <= 0 || b.mad_at >= players_.size()) continue;
        float best = 1e30f;
        Vec2 to = b.pos;
        const auto look = [&](Vec2 at) {
            if (const float d = distance(at, b.pos); d < best && !in_maze(at)) best = d, to = at;
        };
        for (const auto& [hid, h] : heroes_)
            if (h.alive && h.owner == b.mad_at) look(h.pos);
        for (const auto& [uid, u] : units_)
            if (u.hp > 0 && u.owner == b.mad_at) look(u.pos);
        b.chasing = best < 1e30f;
        if (b.chasing && best > 1.0f) {
            b.repath_in -= dt;
            if (b.repath_in <= 0 || b.path.empty()) b.path = map_->find_path(b.pos, to, kBeastGirth), b.repath_in = 0.6f;
            const Vec2 next = b.path.empty() ? to : b.path.front();
            const Vec2 d = next - b.pos;
            const float len = length(d), step = c.bull_speed * chill_pace(b.chill) * field_pace(b.pos, 255) * dt;
            if (len <= step && !b.path.empty()) b.path.erase(b.path.begin());
            if (len > 0.05f) b.pos = map_->move_and_slide(b.pos, d * (std::min(len, step) / len), kBeastGirth);
        }
        b.bite_cd = std::max(0.0f, b.bite_cd - dt);
        if (b.bite_cd > 0) continue;
        std::vector<uint32_t> hit;
        for (const auto& [uid, u] : units_)
            if (u.hp > 0 && distance(u.pos, b.pos) <= c.bull_reach) hit.push_back(uid);
        for (uint32_t uid : hit)
            if (Unit* u = find_unit(uid)) harm_unit(*u, c.bull_damage), b.bite_cd = 1.0f;
        for (auto& [hid, h] : heroes_)
            if (h.alive && h.shield <= 0 && !in_maze(h.pos) && distance(h.pos, b.pos) <= c.bull_reach) damage_hero(h, c.bull_hero_damage, 0, false, 255), b.bite_cd = 1.0f;
        hit.clear();
        for (const auto& [bid, bl] : buildings_)
            if (bl.hp > 0 && distance(bl.pos, b.pos) <= c.bull_reach + 1.5f) hit.push_back(bid);
        for (uint32_t bid : hit)
            if (auto it = buildings_.find(bid); it != buildings_.end()) damage_building(it->second, c.bull_building_damage, 255), b.bite_cd = 1.0f;
    }
}

// What a jar or a bull gives whoever finished it.
void Sim::prize_taken(const Beast& b, uint8_t attacker) {
    if (attacker >= players_.size()) return;
    const WorldEventConfig& c = config_.world_events;
    const Faction f = players_[attacker].faction;
    const WorldEventKind kind = b.prize == kPrizeHind ? WorldEventKind::GoldenHind : b.prize == kPrizeJar ? WorldEventKind::PandoraJar : WorldEventKind::BronzeBull;
    if (b.prize == kPrizeJar) {
        if (f == Faction::Sparta) pay_spartan(attacker, c.jar_silver, c.jar_kleos, "Pandora's jar broken", KleosFrom::Events);
        else players_[attacker].bronze += double(c.jar_silver), add_kleos(f, c.jar_kleos, "Pandora's jar broken", KleosFrom::Events);
        loose_swarm(f);
    } else {
        players_[attacker].adamant = std::min(15, players_[attacker].adamant + 1);
        const bool hind = b.prize == kPrizeHind;
        add_kleos(f, hind ? c.hind_kleos : c.bull_kleos, hind ? "golden deer taken" : "bronze bull felled", KleosFrom::Events);
    }
    emit({Event::Type::WorldEvent, uint32_t(kind), uint32_t(f), b.pos, {}, 3});
}

// Out of the jar, at the people of whoever leads among the others.
void Sim::loose_swarm(Faction breaker) {
    const WorldEventConfig& c = config_.world_events;
    std::vector<Vec2> at;
    int best = -1;
    for (const Player& p : players_) {
        if (p.faction == breaker || p.faction == Faction::Gods || kleos(p.faction) <= best) continue;
        std::vector<Vec2> theirs;
        for (const auto& [id, u] : units_)
            if (u.owner == p.index && u.hp > 0 && !in_maze(u.pos)) theirs.push_back(u.pos);
        for (const auto& [id, h] : heroes_)
            if (h.owner == p.index && h.alive && !in_maze(h.pos)) theirs.push_back(h.pos);
        if (!theirs.empty()) best = kleos(p.faction), at = theirs;
    }
    if (at.empty()) return;
    const Vec2 near = at[std::min(at.size() - 1, size_t(world_rand() * float(at.size())))];
    for (int i = 0; i < c.jar_swarm; ++i) {
        const float a = 6.2831853f * float(i) / float(std::max(1, c.jar_swarm));
        Beast b;
        b.id = new_id();
        b.kind = 1;  // wolves
        b.home = b.pos = map_->nearest_walkable(near + Vec2{std::cos(a), std::sin(a)} * 9.0f);
        b.hp = beast_max_hp(b.kind);
        b.summoned = b.chasing = true;
        b.prize = kPrizeSwarm;
        beasts_[b.id] = b;
    }
    for (WorldEvent& e : world_events_)
        if (e.kind == WorldEventKind::PandoraJar) e.left = c.swarm_s;
}

// A treasure lies until one of anybody's people walks onto it, goes where they go, and drops where they fall.
void Sim::tick_treasure(WorldEvent& e, float dt) {
    const WorldEventConfig& c = config_.world_events;
    Treasure& t = treasure_;
    if (!t.id) return;
    uint8_t owner = 255;
    if (const auto h = heroes_.find(t.carrier); h != heroes_.end() && h->second.alive) {
        owner = h->second.owner;
        if (!in_maze(h->second.pos)) t.pos = h->second.pos;
    } else if (const auto u = units_.find(t.carrier); u != units_.end() && u->second.hp > 0) {
        owner = u->second.owner;
        t.pos = u->second.pos;
    }
    if (owner >= players_.size()) {
        t.carrier = 0, t.since = 0;
        for (const auto& [hid, h] : heroes_)
            if (h.alive && !in_maze(h.pos) && distance(h.pos, t.pos) <= c.treasure_reach) t.carrier = hid, owner = h.owner;
        if (!t.carrier)
            for (const auto& [uid, u] : units_)
                if (u.hp > 0 && u.owner < players_.size() && distance(u.pos, t.pos) <= c.treasure_reach) t.carrier = uid, owner = u.owner;
        if (!t.carrier) {
            e.pos = t.pos;
            return;
        }
        emit({Event::Type::WorldEvent, uint32_t(e.kind), uint32_t(players_[owner].faction), t.pos, {}, 3});
    }
    e.pos = t.pos;  // everyone's map follows it
    t.since += dt;
    const Faction f = players_[owner].faction;
    const auto done = [&] {
        t = {};
        e.left = std::min(e.left, 0.0f);
    };
    if (t.kind == kCarryFleece) {
        if ((t.held[size_t(f)] += dt) < c.fleece_hold_s) return;
        if (f == Faction::Sparta) pay_spartan(owner, c.fleece_silver, c.fleece_kleos, "Golden Fleece brought off", KleosFrom::Events);
        else players_[owner].bronze += double(c.fleece_silver), add_kleos(f, c.fleece_kleos, "Golden Fleece brought off", KleosFrom::Events);
        done();
    } else if (t.kind == kCarryBolt) {
        if (t.since < c.bolt_charge_s) return;
        // It strikes the nearest foe of whoever carries it, far enough off that the carrier stands clear.
        const float clear = config_.gods.smite_radius + 3.0f;
        float best = c.bolt_reach;
        Vec2 at{};
        const auto look = [&](uint8_t who, Vec2 pos) {
            if (who == owner || who >= players_.size() || friendly(owner, who) || in_maze(pos)) return;
            if (const float d = distance(pos, t.pos); d > clear && d < best) best = d, at = pos;
        };
        for (const auto& [hid, h] : heroes_)
            if (h.alive) look(h.owner, h.pos);
        for (const auto& [uid, u] : units_)
            if (u.hp > 0) look(u.owner, u.pos);
        for (const auto& [bid, b] : buildings_)
            if (b.hp > 0) look(b.owner, b.pos);
        if (best >= c.bolt_reach) return;
        omens_.push_back(make_omen(Power::Smite, 255, at));
        done();
    } else {  // Eris' apple: the two strongest of the others are at each other's throats for a while
        std::vector<Faction> others;
        for (const Player& p : players_)
            if (p.faction != f && p.faction != Faction::Gods && std::find(others.begin(), others.end(), p.faction) == others.end()) others.push_back(p.faction);
        std::stable_sort(others.begin(), others.end(), [&](Faction a, Faction b) { return kleos(a) > kleos(b); });
        if (others.size() >= 2) {
            end_strife();
            for (const Player& p : players_) {
                if (p.faction != others[0] && p.faction != others[1]) continue;
                const Faction foe = p.faction == others[0] ? others[1] : others[0];
                strife_.push_back({p.index, foe, stance(p.index, foe)});
                set_stance(p.index, foe, Stance::Enemy);
            }
            strife_left_ = c.strife_s;
        }
        done();
    }
}

void Sim::end_strife() {
    for (const Strife& s : strife_)
        if (stance(s.player, s.toward) == Stance::Enemy) set_stance(s.player, s.toward, s.was);
    strife_.clear();
    strife_left_ = 0;
}

}  // namespace gorgo::game
