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

// The percent an event applies while it runs, or 100.
int Sim::event_pct(WorldEventKind k) const {
    if (!world_event_active(k)) return 100;
    const WorldEventConfig& c = config_.world_events;
    switch (k) {
        case WorldEventKind::Festival: return c.festival_pct;
        case WorldEventKind::RichVein: return c.vein_pct;
        case WorldEventKind::Downpour: return c.downpour_pct;
        case WorldEventKind::MarketDay: return c.market_pct;
        case WorldEventKind::Harvest: return c.harvest_pct;
        case WorldEventKind::AresGames: return c.ares_pct;
        case WorldEventKind::OlympusFavor: return c.favor_pct;
        default: return 100;
    }
}

// This match's events: between count_min and count_max different kinds, shuffled by the match seed.
void Sim::draw_world_events() {
    const WorldEventConfig& c = config_.world_events;
    std::vector<WorldEventKind> pool;
    for (int i = 1; i <= kWorldEventKinds; ++i) {
        const auto k = WorldEventKind(i);
        if (k == WorldEventKind::SeaStorm && !port_.exists()) continue;
        if (k == WorldEventKind::OlympusFavor && !has_gods()) continue;
        pool.push_back(k);
    }
    for (size_t i = pool.size(); i > 1; --i) std::swap(pool[i - 1], pool[std::min(i - 1, size_t(world_rand() * float(i)))]);
    const int lo = std::max(0, c.count_min), hi = std::max(lo, c.count_max);
    const int n = lo + std::min(hi - lo, int(world_rand() * float(hi - lo + 1)));
    pool.resize(std::min(pool.size(), size_t(n)));
    world_deck_ = std::move(pool);
    world_drawn_ = true;
}

// Each event has an equal slice of the match and starts somewhere in it, leaving room to finish.
float Sim::world_event_slot() const {
    const WorldEventConfig& c = config_.world_events;
    return std::max(1.0f, config_.match_seconds - c.first_s - c.tail_s) / float(std::max<size_t>(1, world_deck_.size()));
}

void Sim::schedule_world_event() {
    if (world_next_ >= world_deck_.size()) return;
    const WorldEventConfig& c = config_.world_events;
    const float slot = world_event_slot();
    const float spare = std::max(0.0f, slot - std::min(world_event_length(world_deck_[world_next_]), slot - c.gap_s) - c.gap_s);
    next_world_event_ = c.first_s + float(world_next_) * slot + spare * world_rand();
}

float Sim::world_event_length(WorldEventKind k) const {
    const WorldEventConfig& c = config_.world_events;
    switch (k) {
        case WorldEventKind::WolfPack: return c.wolves_s;
        case WorldEventKind::FallenStar: return c.star_s;
        case WorldEventKind::Festival: return c.festival_s;
        case WorldEventKind::RichVein: return c.vein_s;
        case WorldEventKind::SeaStorm: return c.storm_s;
        case WorldEventKind::Downpour: return c.downpour_s;
        case WorldEventKind::Springs: return c.springs_s;
        case WorldEventKind::MarketDay: return c.market_s;
        case WorldEventKind::Harvest: return c.harvest_s;
        case WorldEventKind::BloodMoon: return c.moon_s;
        case WorldEventKind::AresGames: return c.ares_s;
        case WorldEventKind::OlympusFavor: return c.favor_s;
        case WorldEventKind::Tremors: return c.tremors_s;
        default: return 0;
    }
}

// One quake at a place people fight over, marked like any god power before it hits.
void Sim::mark_tremor() {
    std::vector<Vec2> places;
    for (const auto& [id, n] : nodes_) places.push_back(n.pos);
    for (const auto& [id, s] : shrines_) places.push_back(s.pos);
    if (port_.exists()) places.push_back(port_.pos);
    if (places.empty()) return;
    const Vec2 at = places[std::min(places.size() - 1, size_t(world_rand() * float(places.size())))];
    Omen o = make_omen(Power::Earthquake, 255, at);
    o.total = o.left = config_.world_events.tremor_warn_s;
    omens_.push_back(o);
}

void Sim::mend_all(int hp) {
    for (auto& [id, u] : units_) {
        const int full = stats_of(u.kind).hp + unit_hp_bonus(u.owner, u.kind);
        if (u.hp > 0 && u.hp < full) u.hp = std::min(full, u.hp + hp);
    }
    for (auto& [id, h] : heroes_)
        if (h.alive && !in_maze(h.pos) && h.hp < hero_max_hp(h.owner)) h.hp = std::min(hero_max_hp(h.owner), h.hp + hp);
}

void Sim::start_world_event(WorldEventKind k, float at_most) {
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
    e.total = std::min(world_event_length(k), at_most);
    if (e.total <= 0) return;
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
    if (!world_drawn_) draw_world_events(), schedule_world_event();
    world_clock_ += dt;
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
        if (e.kind == WorldEventKind::Springs) {
            for (e.tick += dt; e.tick >= 1.0f; e.tick -= 1.0f) mend_all(c.springs_hp_per_s);
        }
        if (e.kind == WorldEventKind::Tremors && e.quakes < c.tremors && e.total - e.left >= float(e.quakes) * e.total / float(std::max(1, c.tremors))) {
            ++e.quakes;
            mark_tremor();
        }
    }
    for (auto it = world_events_.begin(); it != world_events_.end();) {
        if (it->left > 0) {
            ++it;
            continue;
        }
        emit({Event::Type::WorldEvent, uint32_t(it->kind), 0, it->pos, {}, 2});
        it = world_events_.erase(it);
    }
    if (!world_events_.empty() || world_next_ >= world_deck_.size()) return;
    if (world_clock_ < next_world_event_) return;
    // a short slice cuts an event short, so that the whole deck fits in the match
    start_world_event(world_deck_[world_next_++], std::max(1.0f, world_event_slot() - c.gap_s));
    schedule_world_event();
}

}  // namespace gorgo::game
