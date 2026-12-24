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
        case WorldEventKind::Downpour: return c.downpour_pct;
        case WorldEventKind::MarketDay: return c.market_pct;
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
        if ((k == WorldEventKind::SeaStorm || k == WorldEventKind::MarketDay) && !port_.exists()) continue;
        if (k == WorldEventKind::OlympusFavor && !has_gods()) continue;
        // The "hold this ring for a reward" events are retired from the deck: they changed nothing about a match.
        if (k == WorldEventKind::RichVein || k == WorldEventKind::Springs || k == WorldEventKind::Harvest || k == WorldEventKind::AresGames) continue;
        if (world_event_is_disaster(k) && config_.match_seconds < 300.0f) continue;  // no room for one (test matches)
        pool.push_back(k);
    }
    for (size_t i = pool.size(); i > 1; --i) std::swap(pool[i - 1], pool[std::min(i - 1, size_t(world_rand() * float(i)))]);
    const std::vector<WorldEventKind> shuffled = pool;
    const int lo = std::max(0, c.count_min), hi = std::max(lo, c.count_max);
    const int n = lo + std::min(hi - lo, int(world_rand() * float(hi - lo + 1)));
    pool.resize(std::min(pool.size(), size_t(n)));
    // A disaster every other event, starting with the second: all of them before any comes round again.
    std::vector<WorldEventKind> big, small;
    for (WorldEventKind k : shuffled)
        if (world_event_is_disaster(k)) big.push_back(k);
    for (WorldEventKind k : pool)
        if (!world_event_is_disaster(k)) small.push_back(k);
    pool.clear();
    for (size_t i = 0; pool.size() < size_t(n) && (i < big.size() || i < small.size()); ++i) {
        if (i < small.size()) pool.push_back(small[i]);
        if (i < big.size() && pool.size() < size_t(n)) pool.push_back(big[i]);
    }
    world_deck_ = std::move(pool);
    world_drawn_ = true;
}

// The match is cut into equal slices, one event in each: at least one for every kind in the deck, and more (going round
// the deck again) when the match is long enough that the deck alone would leave it quiet.
int Sim::world_event_count() const {
    const WorldEventConfig& c = config_.world_events;
    if (world_deck_.empty()) return 0;
    const float window = config_.match_seconds - c.first_s - c.tail_s;
    return std::max(int(world_deck_.size()), int(window / std::max(1.0f, c.spacing_s)));
}

float Sim::world_event_slot() const {
    const WorldEventConfig& c = config_.world_events;
    return std::max(1.0f, config_.match_seconds - c.first_s - c.tail_s) / float(std::max(1, world_event_count()));
}

// An event runs for at most 7/10 of its slice, and starts early in what is left of it.
void Sim::schedule_world_event() {
    if (world_next_ >= size_t(world_event_count())) return;
    const WorldEventConfig& c = config_.world_events;
    const float slot = world_event_slot();
    const float spare = std::max(0.0f, slot - std::min(world_event_length(world_deck_[world_next_ % world_deck_.size()]), slot * 0.7f));
    next_world_event_ = c.first_s + float(world_next_) * slot + spare * 0.5f * world_rand();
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
        case WorldEventKind::PoseidonWrath: return c.flood_warn_s;
        case WorldEventKind::CirceDraught: return c.circe_warn_s + c.pigs_s;
        case WorldEventKind::GorgonGaze: return c.gorgon_warn_s + c.gaze_s;
        case WorldEventKind::RestlessDead: return c.dead_warn_s + c.dead_s;
        case WorldEventKind::DionysusRevel: return c.revel_warn_s + c.revel_s;
        case WorldEventKind::Wildfire: return c.fire_warn_s + c.fire_s;
        case WorldEventKind::BoreasWinter: return c.winter_warn_s + c.winter_s;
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

// Open ground about as far from the Spartan's start as from each city's: the best of a handful of tries.
Vec2 Sim::fair_spot() {
    const float w = map_->world_width(), h = map_->world_height();
    std::vector<Vec2> homes;
    for (const char* side : {"sparta", "thebes", "athens"})
        if (map_->has_start(side)) homes.push_back(map_->start(side));
    Vec2 best{0.5f * w, 0.5f * h};
    float best_spread = 1e30f;
    for (int i = 0; i < 24; ++i) {
        const Vec2 at = map_->nearest_walkable({(0.15f + 0.7f * world_rand()) * w, (0.2f + 0.65f * world_rand()) * h});
        float near = 1e30f, far = 0;
        for (const Vec2& home : homes) near = std::min(near, distance(at, home)), far = std::max(far, distance(at, home));
        if (!homes.empty() && far - near < best_spread) best = at, best_spread = far - near;
    }
    return best;
}

// A place to hold: the side with people in its ring, and no other side, holds it and is paid for staying.
void Sim::tick_site(WorldEvent& e, float dt) {
    const WorldEventConfig& c = config_.world_events;
    int hero_player = -1, city_player[3] = {-1, -1, -1}, hands[3] = {0, 0, 0};  // 0 = Thebes, 1 = Athens, 2 = the Merchants
    for (const auto& [id, h] : heroes_)
        if (h.alive && !in_maze(h.pos) && distance(h.pos, e.pos) <= c.site_radius) hero_player = h.owner;
    for (const auto& [id, u] : units_) {
        if (u.hp <= 0 || u.owner >= players_.size() || distance(u.pos, e.pos) > c.site_radius) continue;
        const Faction f = players_[u.owner].faction;
        if (f == Faction::Thebes) city_player[0] = u.owner, ++hands[0];
        if (f == Faction::Athens) city_player[1] = u.owner, ++hands[1];
        if (f == Faction::Merchants) city_player[2] = u.owner, ++hands[2];
    }
    const int sides = (hero_player >= 0) + (hands[0] > 0) + (hands[1] > 0) + (hands[2] > 0);
    const Faction now = sides != 1 ? Faction::Spectator : hero_player >= 0 ? Faction::Sparta : hands[0] > 0 ? Faction::Thebes : hands[1] > 0 ? Faction::Athens : Faction::Merchants;
    if (sides > 1) add_devotion(c.ring_fight_devotion * dt);  // the Gods love a contest
    if (now != e.holder) {
        e.holder = now, e.held = 0, e.tick = 0;
        emit({Event::Type::WorldEvent, uint32_t(e.kind), uint32_t(now), e.pos, {}, 4});
    }
    if (now == Faction::Spectator) return;
    const int city = now == Faction::Thebes ? 0 : now == Faction::Athens ? 1 : 2;
    const int payee = now == Faction::Sparta ? hero_player : city_player[city];
    e.held += dt;
    switch (e.kind) {
        case WorldEventKind::Springs:
            for (e.tick += dt; e.tick >= 1.0f; e.tick -= 1.0f) mend_side(now, e.pos, c.springs_hp_per_s);
            break;
        case WorldEventKind::RichVein:
            if (e.held < c.vein_dig_s) break;
            e.held = 0;
            players_[payee].adamant = std::min(15, players_[payee].adamant + 1);
            event_won(e, now);
            emit({Event::Type::WorldEvent, uint32_t(e.kind), uint32_t(now), e.pos, {}, 3});
            break;
        case WorldEventKind::Harvest: {
            if (e.held < c.harvest_reap_s) break;
            e.held = 0;
            event_won(e, now);
            if (now == Faction::Sparta) {
                pay_spartan(uint8_t(payee), c.harvest_drachma, 0);
                break;
            }
            const int n = std::min(hands[city], c.harvest_hands) * (config_.economy.scarce ? 1 : 8);  // (scarce prices are a few coins)
            players_[payee].bronze += double(n);
            if (now == Faction::Thebes) players_[payee].wood += double(n);
            break;
        }
        case WorldEventKind::AresGames:
            if (e.held < c.ares_hold_s) break;
            e.held = 0;
            add_kleos(now, 1, KleosFrom::Events);
            event_won(e, now);
            break;
        default: break;
    }
}

void Sim::event_won(WorldEvent& e, Faction side) {
    const uint16_t bit = uint16_t(1u << size_t(side));
    if (e.won & bit) return;
    e.won |= bit;
    ++events_won_[size_t(side)];
}

void Sim::mend_side(Faction side, Vec2 at, int hp) {
    const float radius = config_.world_events.site_radius;
    for (auto& [id, u] : units_) {
        if (u.hp <= 0 || u.owner >= players_.size() || players_[u.owner].faction != side || distance(u.pos, at) > radius) continue;
        const int full = stats_of(u.kind).hp + unit_hp_bonus(u.owner, u.kind);
        if (u.hp < full) u.hp = std::min(full, u.hp + hp);
    }
    for (auto& [id, h] : heroes_)
        if (side == Faction::Sparta && h.alive && !in_maze(h.pos) && distance(h.pos, at) <= radius && h.hp < hero_max_hp(h.owner))
            h.hp = std::min(hero_max_hp(h.owner), h.hp + hp);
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
        case WorldEventKind::MarketDay:
            if (port_.exists()) e.pos = port_.pos;
            break;
        default:
            if (world_event_is_site(k)) e.pos = fair_spot();
            break;
    }
    e.total = std::min(world_event_length(k), at_most);
    if (e.total <= 0) return;
    if (k == WorldEventKind::PoseidonWrath) {
        if (flood_done_) return;  // the rivers are there already
        e.total = c.flood_warn_s;  // the warning is never cut short
        flood_ = plan_flood();
        if (flood_.empty()) return;
        for (TileEdit& t : flood_) t.id = new_id();
        flood_done_ = true;
    }
    if (k == WorldEventKind::CirceDraught) e.total = c.circe_warn_s + c.pigs_s;  // never cut short
    if (k == WorldEventKind::GorgonGaze) e.total = c.gorgon_warn_s + c.gaze_s;
    if (k == WorldEventKind::DionysusRevel) e.total = c.revel_warn_s + c.revel_s;
    if (k == WorldEventKind::Wildfire) e.total = c.fire_warn_s + c.fire_s;
    if (k == WorldEventKind::BoreasWinter) e.total = c.winter_warn_s + c.winter_s;
    if (k == WorldEventKind::RestlessDead) e.total = c.dead_warn_s + c.dead_s, raise_dead();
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
    if (c.take_turns && nation_turn_at_ > 0 && world_clock_ >= nation_turn_at_) nation_turn_at_ = 0, nation_turn();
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
                pay_spartan(hero_player, c.star_drachma, c.star_kleos, KleosFrom::Events);
                event_won(e, Faction::Sparta);
                emit({Event::Type::WorldEvent, uint32_t(e.kind), uint32_t(Faction::Sparta), e.pos, {}, 3});
            } else if (theban_units >= c.star_units && theban_player != 255) {
                e.claimed = true;
                players_[theban_player].bronze += double(c.star_bronze);
                add_kleos(Faction::Thebes, 1, KleosFrom::Events);
                event_won(e, Faction::Thebes);
                emit({Event::Type::WorldEvent, uint32_t(e.kind), uint32_t(Faction::Thebes), e.pos, {}, 3});
            }
            if (e.claimed) e.left = std::min(e.left, 4.0f);  // the crater fades shortly after
        }
        if (world_event_is_site(e.kind)) tick_site(e, dt);
        if (e.kind == WorldEventKind::CirceDraught) tick_circe(e, dt);
        if (e.kind == WorldEventKind::RestlessDead) tick_feast(dt);
        if (e.kind == WorldEventKind::DionysusRevel) tick_revel(e, dt);
        if (e.kind == WorldEventKind::Wildfire) tick_fire(e, dt);
        if (e.kind == WorldEventKind::BoreasWinter) tick_winter(e, dt);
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
        if (it->kind == WorldEventKind::PoseidonWrath) flood();
        if (it->kind == WorldEventKind::Wildfire) fires_.clear();
        if (it->kind == WorldEventKind::BoreasWinter)
            for (auto& [id, h] : heroes_) h.freezing = false;
        if (it->kind == WorldEventKind::CirceDraught || it->kind == WorldEventKind::RestlessDead) end_circe();  // the conjured go
        emit({Event::Type::WorldEvent, uint32_t(it->kind), 0, it->pos, {}, 2});
        it = world_events_.erase(it);
    }
    if (!world_events_.empty() || world_next_ >= size_t(world_event_count())) return;
    if (world_clock_ < next_world_event_) return;
    WorldEventKind next = world_deck_[world_next_ % world_deck_.size()];
    for (size_t i = 1; flood_done_ && next == WorldEventKind::PoseidonWrath && i < world_deck_.size(); ++i)
        next = world_deck_[(world_next_ + i) % world_deck_.size()];  // the rivers come only once
    // a short slice cuts an event short, so that there is a quiet spell before the next
    start_world_event(next, std::max(1.0f, world_event_slot() * 0.7f));
    nation_turn_at_ = world_clock_ + 0.5f * world_event_slot();
    ++world_next_;
    schedule_world_event();
}

}  // namespace gorgo::game
