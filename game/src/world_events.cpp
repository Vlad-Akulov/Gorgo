// World events (world_events.h): the timer that starts them, what each one does, and when it ends.
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"

namespace gorgo::game {

uint64_t splitmix64(uint64_t& state) {
    uint64_t z = (state += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

float Sim::world_rand() {  // deterministic from the match seed
    return float(double(splitmix64(world_rng_) >> 11) / double(1ull << 53));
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
        case WorldEventKind::WingedSandals: return c.sandals_pct;
        case WorldEventKind::Forge: return c.forge_pct;
        case WorldEventKind::MarketDay: return c.market_pct;
        case WorldEventKind::OlympusFavor: return c.favor_pct;
        default: return 100;
    }
}

// This match's events: every kind there is room for (count_min to count_max of them), shuffled by the match seed.
void Sim::draw_world_events() {
    const WorldEventConfig& c = config_.world_events;
    std::vector<WorldEventKind> pool;
    for (int i = 1; i <= kWorldEventKinds; ++i) {
        const auto k = WorldEventKind(i);
        if ((k == WorldEventKind::SeaStorm || k == WorldEventKind::MarketDay) && !port_.exists()) continue;
        if (k == WorldEventKind::OlympusFavor && !has_gods()) continue;
        if (world_event_retired(k)) continue;
        if (world_event_is_disaster(k) && config_.match_seconds < 300.0f) continue;  // no room for one (test matches)
        if (k == WorldEventKind::ErisApple && players_.size() < 3) continue;  // no two others to set at odds
        if ((k == WorldEventKind::OlympicTruce || k == WorldEventKind::ApolloPlague) && players_.size() < 2) continue;  // nobody to deal with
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

// The match is cut into equal slices of about `spacing_s`, one event in each, with quiet after it. A deck has more kinds
// than a match has slices, so matches differ; a short deck goes round again, never past max_each.
int Sim::world_event_count() const {
    const WorldEventConfig& c = config_.world_events;
    if (world_deck_.empty()) return 0;
    const float window = config_.match_seconds - c.first_s - c.tail_s;
    const int deck = int(world_deck_.size());
    return std::clamp(int(window / std::max(1.0f, c.spacing_s)), 1, deck * std::max(1, c.max_each));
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
        case WorldEventKind::SeaStorm: return c.storm_s;
        case WorldEventKind::Downpour: return c.downpour_s;
        case WorldEventKind::MarketDay: return c.market_s;
        case WorldEventKind::BloodMoon: return c.moon_s;
        case WorldEventKind::OlympusFavor: return c.favor_s;
        case WorldEventKind::Tremors: return c.tremors_s;
        case WorldEventKind::PoseidonWrath: return c.flood_warn_s;
        case WorldEventKind::CirceDraught: return c.circe_warn_s + c.pigs_s;
        case WorldEventKind::GorgonGaze: return c.gorgon_warn_s + c.gaze_s;
        case WorldEventKind::RestlessDead: return c.dead_warn_s + c.dead_s;
        case WorldEventKind::DionysusRevel: return c.revel_warn_s + c.revel_s;
        case WorldEventKind::Wildfire: return c.fire_warn_s + c.fire_s;
        case WorldEventKind::BoreasWinter: return c.winter_warn_s + c.winter_s;
        case WorldEventKind::ApolloPlague: return c.plague_warn_s + c.plague_s;
        case WorldEventKind::OlympicTruce: return c.truce_warn_s + c.truce_s;
        case WorldEventKind::HypnosSleep: return c.sleep_s;
        case WorldEventKind::WingedSandals: return c.sandals_s;
        case WorldEventKind::Forge: return c.forge_s;
        case WorldEventKind::MidasGold: return c.gold_s;
        case WorldEventKind::GoldenHind: return c.hind_s;
        case WorldEventKind::PandoraJar: return c.jar_s;
        case WorldEventKind::BronzeBull: return c.bull_s;
        case WorldEventKind::GoldenFleece: return c.fleece_s;
        case WorldEventKind::Thunderbolt: return c.bolt_s;
        case WorldEventKind::ErisApple: return c.apple_s;
        default: return 0;
    }
}

// Midas' gold: a heap at a time near somebody of every side, so each has as much within reach. Whoever walks over one
// takes it: the Spartan his drachma, the others silver.
void Sim::tick_gold(WorldEvent& e, float dt) {
    const WorldEventConfig& c = config_.world_events;
    std::erase_if(gold_, [&](const Gold& g) {
        for (auto& [id, h] : heroes_)
            if (h.alive && !in_maze(h.pos) && distance(h.pos, g.pos) <= c.gold_reach) {
                pay_spartan(h.owner, c.gold_drachma, 0, "Midas' gold", KleosFrom::Events);
                emit({Event::Type::WorldEvent, uint32_t(e.kind), uint32_t(Faction::Sparta), g.pos, {}, 3});
                return true;
            }
        for (const auto& [id, u] : units_) {
            if (u.hp <= 0 || u.owner >= players_.size() || distance(u.pos, g.pos) > c.gold_reach) continue;
            players_[u.owner].bronze += double(c.gold_silver);
            emit({Event::Type::WorldEvent, uint32_t(e.kind), uint32_t(players_[u.owner].faction), g.pos, {}, 3});
            return true;
        }
        return false;
    });
    if ((gold_in_ -= dt) > 0) return;
    gold_in_ = c.gold_every_s;
    std::vector<Vec2> of(players_.size());
    std::vector<int> seen(players_.size(), 0);
    const auto pick = [&](uint8_t owner, Vec2 at) {
        if (owner < of.size() && !in_maze(at) && world_rand() < 1.0f / float(++seen[owner])) of[owner] = at;
    };
    for (const auto& [id, u] : units_) pick(u.owner, u.pos);
    for (const auto& [id, h] : heroes_)
        if (h.alive) pick(h.owner, h.pos);
    for (size_t p = 0; p < of.size(); ++p) {
        if (!seen[p] || gold_.size() >= size_t(c.gold_max)) continue;
        const float a = 6.2831853f * world_rand(), far = 10.0f + 8.0f * world_rand();
        gold_.push_back({map_->nearest_walkable(of[p] + Vec2{std::cos(a), std::sin(a)} * far), new_id()});
    }
}

// Artemis' golden deer: it harms nobody. It runs from whoever comes near, stops to graze, and runs again.
void Sim::tick_hind(float dt) {
    const WorldEventConfig& c = config_.world_events;
    for (auto& [id, b] : beasts_) {
        if (b.prize != kPrizeHind || b.hp <= 0) continue;
        float near = 24.0f;
        Vec2 from{};
        bool chased = false;
        const auto look = [&](Vec2 at) {
            if (const float d = distance(at, b.pos); d < near && !in_maze(at)) near = d, from = at, chased = true;
        };
        for (const auto& [hid, h] : heroes_)
            if (h.alive) look(h.pos);
        for (const auto& [uid, u] : units_)
            if (u.hp > 0) look(u.pos);
        b.rest -= dt;
        if (b.rest <= -c.hind_run_s) b.rest = c.hind_graze_s;  // winded: it stands, and can be caught up with
        b.chasing = chased && b.rest <= 0;
        if (!b.chasing) continue;
        const float way = std::atan2(b.pos.y - from.y, b.pos.x - from.x);
        const float step = c.hind_speed * god_pace(255) * chill_pace(b.chill) * field_pace(b.pos, 255) * dt;
        for (const float turn : {0.0f, 0.8f, -0.8f, 1.6f, -1.6f, 2.4f, -2.4f}) {  // round whatever is in the way
            const Vec2 to = map_->move_and_slide(b.pos, Vec2{std::cos(way + turn), std::sin(way + turn)} * step, kBeastGirth);
            if (distance(to, b.pos) < step * 0.7f) continue;
            b.pos = to;
            break;
        }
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

void Sim::event_won(WorldEvent& e, Faction side) {
    const uint16_t bit = uint16_t(1u << size_t(side));
    if (e.won & bit) return;
    e.won |= bit;
    ++events_won_[size_t(side)];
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
        default: break;
    }
    e.total = std::min(world_event_length(k), at_most);
    if (e.total <= 0) return;
    if (k == WorldEventKind::PoseidonWrath) {
        if (flood_done_) return;  // the rivers are there already
        flood_ = plan_flood();
        if (flood_.empty()) return;
        for (TileEdit& t : flood_) t.id = new_id();
        flood_done_ = true;
    }
    if (world_event_is_disaster(k)) e.total = world_event_length(k);  // never cut short, warning and all
    if (k == WorldEventKind::RestlessDead) raise_dead();
    if (k == WorldEventKind::OlympicTruce) oath_broken_ = 0;
    if (k == WorldEventKind::MidasGold) gold_in_ = 0;
    if (k == WorldEventKind::GoldenHind) {
        Beast b;
        b.id = new_id();
        b.kind = 1;  // moves and is struck as a small beast; drawn as the deer
        b.home = b.pos = e.pos = map_->nearest_walkable({(0.3f + 0.4f * world_rand()) * w, (0.3f + 0.4f * world_rand()) * h});
        b.hp = c.hind_hp;
        b.summoned = true;
        b.prize = kPrizeHind;
        beasts_[b.id] = b;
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
    if (int(k) >= int(WorldEventKind::PandoraJar)) start_prize(e);
    world_events_.push_back(e);
    ++world_event_count_;
    emit({Event::Type::WorldEvent, uint32_t(k), uint32_t(std::clamp(int(e.total), 0, 255)), e.pos, {}, 1});
}

void Sim::tick_world_events(float dt) {
    const WorldEventConfig& c = config_.world_events;
    if (!c.enabled || phase_ != kPhaseRunning) return;
    if (!world_drawn_) draw_world_events(), schedule_world_event();
    world_clock_ += dt;
    if (strife_left_ > 0 && (strife_left_ -= dt) <= 0) end_strife();
    if (c.take_turns && nation_turn_at_ > 0 && world_clock_ >= nation_turn_at_) nation_turn_at_ = world_clock_ + c.turn_s, nation_turn();
    for (WorldEvent& e : world_events_) {
        e.left -= dt;
        if (e.kind == WorldEventKind::FallenStar && !e.claimed) {
            uint8_t hero_player = 255;
            for (const auto& [hid, h] : heroes_)
                if (h.alive && !in_maze(h.pos) && distance(h.pos, e.pos) <= c.star_radius) hero_player = h.owner;
            // A city holds it with three or more units while the other city has fewer: with both there it is nobody's yet.
            int held[2] = {0, 0};  // Thebes, Athens
            uint8_t city_player[2] = {255, 255};
            int corinth = 0;  // Corinth have few to send: two will do, if neither city holds it
            uint8_t corinth_player = 255;
            for (const auto& [uid, u] : units_) {
                if (u.hp <= 0 || u.owner >= players_.size() || distance(u.pos, e.pos) > c.star_radius) continue;
                const Faction f = players_[u.owner].faction;
                if (f == Faction::Merchants) ++corinth, corinth_player = u.owner;
                if (f != Faction::Thebes && f != Faction::Athens) continue;
                const int city = f == Faction::Athens;
                ++held[city], city_player[city] = u.owner;
            }
            // Whoever claims the piece of moon carries off a bar of adamantium with the rest.
            if (hero_player != 255) {  // a hero at the crater wins it outright
                e.claimed = true;
                ++players_[hero_player].adamant;
                pay_spartan(hero_player, c.star_drachma, c.star_kleos, "moonstone claimed", KleosFrom::Events);
                event_won(e, Faction::Sparta);
                emit({Event::Type::WorldEvent, uint32_t(e.kind), uint32_t(Faction::Sparta), e.pos, {}, 3});
            } else if (corinth >= 2 && held[0] < c.star_units && held[1] < c.star_units) {
                e.claimed = true;
                ++players_[corinth_player].adamant;
                players_[corinth_player].bronze += double(c.star_bronze);
                add_kleos(Faction::Merchants, 1, "moonstone claimed", KleosFrom::Events);
                event_won(e, Faction::Merchants);
                emit({Event::Type::WorldEvent, uint32_t(e.kind), uint32_t(Faction::Merchants), e.pos, {}, 3});
            } else if (corinth < 2 && (held[0] >= c.star_units) != (held[1] >= c.star_units)) {
                const int city = held[1] >= c.star_units;
                const Faction f = city ? Faction::Athens : Faction::Thebes;
                e.claimed = true;
                ++players_[city_player[city]].adamant;
                players_[city_player[city]].bronze += double(c.star_bronze);
                add_kleos(f, 1, "moonstone claimed", KleosFrom::Events);
                event_won(e, f);
                emit({Event::Type::WorldEvent, uint32_t(e.kind), uint32_t(f), e.pos, {}, 3});
            }
            if (e.claimed) e.left = std::min(e.left, 4.0f);  // the crater fades shortly after
        }
        if (e.kind == WorldEventKind::CirceDraught) tick_circe(e, dt);
        if (e.kind == WorldEventKind::RestlessDead) tick_feast(dt);
        if (e.kind == WorldEventKind::DionysusRevel) tick_revel(e, dt);
        if (e.kind == WorldEventKind::Wildfire) tick_fire(e, dt);
        if (e.kind == WorldEventKind::BoreasWinter) tick_winter(e, dt);
        if (e.kind == WorldEventKind::ApolloPlague) tick_plague(e, dt);
        if (e.kind == WorldEventKind::OlympicTruce) tick_truce(e);
        if (e.kind == WorldEventKind::MidasGold) tick_gold(e, dt);
        if (e.kind == WorldEventKind::PandoraJar) {
            bool there = false;
            for (const auto& [id, b] : beasts_) there |= b.hp > 0 && (b.prize == kPrizeJar || b.prize == kPrizeSwarm);
            if (!there) e.left = std::min(e.left, 0.0f);
        }
        if (e.kind == WorldEventKind::BronzeBull) {
            tick_bull(dt);
            bool there = false;
            for (const auto& [id, b] : beasts_)
                if (b.prize == kPrizeBull && b.hp > 0) there = true, e.pos = b.pos;
            if (!there) e.left = std::min(e.left, 0.0f);
        }
        if (e.kind == WorldEventKind::GoldenFleece || e.kind == WorldEventKind::Thunderbolt || e.kind == WorldEventKind::ErisApple) tick_treasure(e, dt);
        if (e.kind == WorldEventKind::GoldenHind) {
            tick_hind(dt);
            bool loose = false;
            for (const auto& [id, b] : beasts_) {
                if (b.prize != kPrizeHind || b.hp <= 0) continue;
                loose = true;
                e.pos = b.pos;  // the minimap's star follows it
            }
            if (!loose) e.left = std::min(e.left, 0.0f);  // brought down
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
        if (it->kind == WorldEventKind::PoseidonWrath) flood();
        if (it->kind == WorldEventKind::Wildfire) fires_.clear();
        if (it->kind == WorldEventKind::ApolloPlague) {
            for (auto& [id, u] : units_) u.sick = false;
            for (auto& [id, h] : heroes_) h.sick = false;
        }
        if (it->kind == WorldEventKind::OlympicTruce) end_truce();
        if (it->kind == WorldEventKind::MidasGold) gold_.clear();
        if (it->kind == WorldEventKind::PandoraJar) std::erase_if(beasts_, [](const auto& b) { return b.second.prize == kPrizeJar || b.second.prize == kPrizeSwarm; });
        if (it->kind == WorldEventKind::BronzeBull) std::erase_if(beasts_, [](const auto& b) { return b.second.prize == kPrizeBull; });
        if (it->kind == WorldEventKind::GoldenFleece || it->kind == WorldEventKind::Thunderbolt || it->kind == WorldEventKind::ErisApple) treasure_ = {};
        if (it->kind == WorldEventKind::GoldenHind) std::erase_if(beasts_, [](const auto& b) { return b.second.prize == kPrizeHind; });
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
    if (nation_turn_at_ <= 0) nation_turn_at_ = world_clock_ + 0.5f * config_.world_events.turn_s;
    ++world_next_;
    schedule_world_event();
}

}  // namespace gorgo::game
