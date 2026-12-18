// World events (world_events.h): the timer that starts them, what each one does, and when it ends.
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"

namespace gorgo::game {

float Sim::world_rand() {  // splitmix64: deterministic from the match seed
    world_rng_ += 0x9E3779B97F4A7C15ull;
    uint64_t z = world_rng_;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    z ^= z >> 31;
    return float(double(z >> 11) / double(1ull << 53));
}

bool Sim::world_event_active(WorldEventKind k) const {
    for (const WorldEvent& e : world_events_)
        if (e.kind == k) return true;
    return false;
}

void Sim::start_world_event(WorldEventKind k) {
    const WorldEventConfig& c = config_.world_events;
    WorldEvent e;
    e.id = new_id();
    e.kind = k;
    const float w = map_->world_width(), h = map_->world_height();
    e.pos = {0.5f * w, 0.5f * h};
    switch (k) {
        case WorldEventKind::WolfPack:
        case WorldEventKind::FallenStar: {
            // somewhere in the open country, away from the map edge
            const Vec2 at = {(0.15f + 0.7f * world_rand()) * w, (0.2f + 0.65f * world_rand()) * h};
            e.pos = map_->nearest_walkable(at);
            break;
        }
        case WorldEventKind::SeaStorm:
            if (port_.exists()) e.pos = port_.pos;
            break;
        default: break;
    }
    switch (k) {
        case WorldEventKind::WolfPack: e.total = c.wolves_s; break;
        case WorldEventKind::FallenStar: e.total = c.star_s; break;
        case WorldEventKind::Festival: e.total = c.festival_s; break;
        case WorldEventKind::RichVein: e.total = c.vein_s; break;
        case WorldEventKind::SeaStorm: e.total = c.storm_s; break;
        default: return;
    }
    e.left = e.total;
    if (k == WorldEventKind::WolfPack) {
        for (int i = 0; i < c.wolves; ++i) {
            const float a = 6.2831853f * (float(i) / float(std::max(1, c.wolves)) + 0.1f * world_rand());
            Beast b;
            b.id = new_id();
            b.home = b.pos = map_->nearest_walkable(e.pos + Vec2{std::cos(a), std::sin(a)} * 5.0f);
            b.kind = 1;  // wolves
            b.hp = int(float(config_.objectives.beast_hp) * beast_kind(b.kind).hp);
            b.summoned = true;
            beasts_[b.id] = b;
        }
    }
    world_events_.push_back(e);
    ++world_event_count_;
    emit({Event::Type::WorldEvent, uint32_t(k), uint32_t(std::clamp(int(e.total), 0, 255)), e.pos, {}, 1});
}

void Sim::tick_world_events(float dt) {
    const WorldEventConfig& c = config_.world_events;
    if (!c.enabled || phase_ != kPhaseRunning) return;
    for (WorldEvent& e : world_events_) {
        e.left -= dt;
        if (e.kind == WorldEventKind::FallenStar && !e.claimed) {
            uint8_t hero_player = 255;
            for (const auto& [hid, h] : heroes_)
                if (h.alive && !in_maze(h.pos) && distance(h.pos, e.pos) <= c.star_radius) hero_player = h.owner;
            int theban_units = 0;
            uint8_t theban_player = 255;
            for (const auto& [uid, u] : units_) {
                if (u.hp <= 0 || u.owner >= players_.size() || players_[u.owner].faction != Faction::Thebes) continue;
                if (distance(u.pos, e.pos) <= c.star_radius) ++theban_units, theban_player = u.owner;
            }
            if (hero_player != 255) {  // a hero at the crater wins it outright
                e.claimed = true;
                pay_spartan(hero_player, c.star_drachma, c.star_kleos);
                emit({Event::Type::WorldEvent, uint32_t(e.kind), uint32_t(Faction::Sparta), e.pos, {}, 3});
            } else if (theban_units >= c.star_units && theban_player != 255) {
                e.claimed = true;
                players_[theban_player].bronze += double(c.star_bronze);
                add_kleos(Faction::Thebes, 1);
                emit({Event::Type::WorldEvent, uint32_t(e.kind), uint32_t(Faction::Thebes), e.pos, {}, 3});
            }
            if (e.claimed) e.left = std::min(e.left, 4.0f);  // the crater fades shortly after
        }
    }
    for (auto it = world_events_.begin(); it != world_events_.end();) {
        if (it->left > 0) {
            ++it;
            continue;
        }
        emit({Event::Type::WorldEvent, uint32_t(it->kind), 0, it->pos, {}, 2});
        it = world_events_.erase(it);
        next_world_event_ = c.gap_min_s + (c.gap_max_s - c.gap_min_s) * world_rand();
    }
    if (!world_events_.empty()) return;
    next_world_event_ -= dt;
    if (next_world_event_ > 0) return;
    // the next kind: never the same twice in a row, and the port storm only when there is a port
    WorldEventKind k = WorldEventKind::None;
    for (int tries = 0; tries < 8 && k == WorldEventKind::None; ++tries) {
        const auto pick = WorldEventKind(1 + int(world_rand() * float(kWorldEventKinds)) % kWorldEventKinds);
        if (pick == last_world_event_ || (pick == WorldEventKind::SeaStorm && !port_.exists())) continue;
        k = pick;
    }
    if (k == WorldEventKind::None) k = WorldEventKind::Festival;
    last_world_event_ = k;
    start_world_event(k);
}

}  // namespace gorgo::game
