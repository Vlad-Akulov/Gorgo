// GameServer's pocket hooks, kept out of game_server.cpp so that file stays
// small. The demo hosts one mission near the middle of the map for the whole
// match. The Argo player joins as Faction::Argo (a seat with no sim player: it
// gets only pocket messages) and is the only one who may give orders.
//
// How the pocket meets the sim (all guesses are marked in docs/pocket.md):
//  - heroes standing in the disc are the pocket's intruders;
//  - Thebes units standing in the disc are intruders too (the Argo can shoot them; Sim::hurt_unit), and strike an
//    Argo unit within their reach, once per attack period, for their normal damage (guess: they do not chase Argo
//    units by themselves, the Thebes player has to send them);
//  - a hero's bash that reaches an Argo unit rams it for the bash damage (no knockback: units sit on grid cells);
//  - an Argo hit on an intruder hurts that hero through Sim::hurt_hero;
//  - a javelin thrown by a hero inside the disc that passes an Argo unit hurts it;
//  - during the Argo turn heroes inside the disc move at intruder_speed_pct.
#include <algorithm>
#include <cmath>

#include "gorgo/game/game_server.h"
#include "gorgo/game/pocket_host.h"

namespace gorgo::game {

namespace {
constexpr int kJavelinDamageOnArgo = 20;  // below the javelin's 30 in sim.cpp: armour (guess, tuned in playtest)
constexpr float kUnitHitRadiusM = 1.0f;   // a javelin passing within this of a unit's cell centre hits it
constexpr size_t kMaxPocketIntruders = 64;
constexpr float kArgoUnitRadiusM = 0.7f;  // melee reach is measured to the edge of this
// The guardians (guesses): three of the Argo's hits fell one, and four at once are a fight for the whole crew.
constexpr uint16_t kGuardianId = 0xF000;  // and up: no sim unit or hero gets this far
constexpr int kGuardianHp = 100;
constexpr int kGuardianStrike = 40;
constexpr float kGuardianSpeed = 2.5f;    // m/s
constexpr float kGuardianReach = 2.9f;    // the next cell, the corners too
constexpr float kGuardianWake = 26.0f;    // it stays by the star until the crew comes this near
constexpr int kMaxGuardians = 6;
}  // namespace

void GameServer::pocket_reset() {
    pocket_.reset();
    pocket_ticks_ = 0;
    pocket_dirty_ = false;
    pocket_melee_next_.clear();
    guardians_.clear();
    voyage_ = stars_won_ = 0;
    star_id_ = 0;
    next_star_tick_ = 0;
    patron_ = next_patron_ = Faction::Athens;
    if (!config_.pocket_demo) return;
    pocket_open();
}

// A new star. The first rises a little off the middle of the map (not on the chokepoint); later ones at one trade
// post after another, out where the others have business (guesses).
void GameServer::pocket_open() {
    const uint64_t seed = 0x9E3779B97F4A7C15ull * (matches_started_ + 1) + 0xD1B54A32D192ED03ull * uint64_t(voyage_);
    star_ = {map_->world_width() * 0.5f + 24.0f, map_->world_height() * 0.5f};
    if (voyage_ > 0 && sim_ && !sim_->posts().empty())
        star_ = sim_->posts()[(matches_started_ + uint32_t(voyage_)) % sim_->posts().size()].pos;
    patron_ = next_patron_;
    next_star_tick_ = 0;
    star_told_ = false;
    star_ = map_->nearest_walkable(star_);  // others have to be able to stand on it
    pocket_ = PocketHost::create(seed, to_cm(star_.x), to_cm(star_.y));
    pocket_dirty_ = true;
    pocket_melee_next_.clear();
    guardians_.clear();
    const int n = config_.pocket_guards > 0 ? std::min(kMaxGuardians, config_.pocket_guards + stars_won_) : 0;
    const PocketArenaMsg a = pocket_->arena_msg();
    for (int i = 0, tried = 0; i < n && tried < 64; ++tried) {  // on open ground round the star
        const float turn = float(tried) * 2.39996f;
        const int cx = a.objective_x + int(std::lround(std::cos(turn) * float(3 + tried % 4)));
        const int cy = a.objective_y + int(std::lround(std::sin(turn) * float(3 + tried % 4)));
        if (!pocket_->mission().pocket().walkable(cx, cy)) continue;
        const auto at = pocket_->cell_centre_cm(cx, cy);
        guardians_.push_back({uint16_t(kGuardianId + i), {float(at.first) / 100.0f, float(at.second) / 100.0f}, kGuardianHp, 0});
        ++i;
    }
}

void GameServer::pocket_send_arena() {
    PocketArenaMsg m = pocket_->arena_msg();
    m.patron = uint8_t(patron_);
    const auto bytes = encode(m);
    for (uint16_t c = 0; c < peers_.size(); ++c)
        if (peers_[c].connected && (peers_[c].player != kNone || peers_[c].argo)) server_.send(c, kChannelReliable, bytes);
}

bool GameServer::pocket_serves(uint8_t owner) const {
    const Player* p = sim_->player(owner);
    return p && p->faction == patron_;
}

// Whom the computer captain sails for next: whoever has the least Kleos, so the star keeps the race close.
Faction GameServer::pocket_neediest() const {
    Faction best = Faction::Athens;
    for (const Faction f : {Faction::Thebes, Faction::Merchants, Faction::Sparta})
        if (sim_->kleos(f) < sim_->kleos(best)) best = f;
    return best;
}

// Each pocket step: a guardian near the crew walks round the walls to the nearest of them and strikes it.
void GameServer::pocket_guardians() {
    const pocket::Pocket& p = pocket_->mission().pocket();
    if (p.status() != pocket::Status::kOpen) return;
    const uint64_t now = sim_->tick_count();
    const float step = kGuardianSpeed * float(p.intruder_speed_pct()) / 100.0f / float(PocketHost::kPocketHz);
    for (Guardian& g : guardians_) {
        int best = -1;
        float best_d = kGuardianWake;
        Vec2 prey;
        for (unsigned a = 0; a < pocket::kMaxUnits; ++a) {
            const auto at = pocket_->unit_pos_cm(a);
            if (!at) continue;
            const Vec2 v{float(at->first) / 100.0f, float(at->second) / 100.0f};
            if (const float d = distance(g.pos, v); d < best_d) best = int(a), best_d = d, prey = v;
        }
        if (best < 0) continue;
        if (best_d <= kGuardianReach) {
            if (now < g.next_strike) continue;
            pocket_->damage_unit(unsigned(best), kGuardianStrike);
            g.next_strike = now + uint64_t(std::lround(1.5 * config_.sim.tick_hz));
            pocket_dirty_ = true;
            continue;
        }
        const auto from = p.cell_of(to_cm(g.pos.x), to_cm(g.pos.y)), to = p.cell_of(to_cm(prey.x), to_cm(prey.y));
        if (!from || !to) continue;
        // Flood from the prey until the guardian's cell is reached: the cell it was reached from is the way there.
        constexpr int kG = pocket::kGrid;
        std::vector<int> came(size_t(kG) * kG, -1), open{to->second * kG + to->first};
        const int start = from->second * kG + from->first;
        came[size_t(open[0])] = open[0];
        for (size_t i = 0; i < open.size() && came[size_t(start)] < 0; ++i) {
            const int x = open[i] % kG, y = open[i] / kG;
            for (const auto& [nx, ny] : {std::pair{x + 1, y}, {x - 1, y}, {x, y + 1}, {x, y - 1}}) {
                if (!p.walkable(nx, ny) || came[size_t(ny * kG + nx)] >= 0) continue;
                came[size_t(ny * kG + nx)] = open[i];
                open.push_back(ny * kG + nx);
            }
        }
        if (came[size_t(start)] < 0) continue;
        const int next = came[size_t(start)];
        const auto c = pocket_->cell_centre_cm(next % kG, next / kG);
        const Vec2 v{float(c.first) / 100.0f - g.pos.x, float(c.second) / 100.0f - g.pos.y};
        if (const float d = length(v); d > 1e-3f) g.pos = g.pos + v * (std::min(step, d) / d);
    }
}

void GameServer::pocket_welcome(uint16_t client) {
    if (!pocket_) return;
    PocketArenaMsg m = pocket_->arena_msg();
    m.patron = uint8_t(patron_);
    server_.send(client, kChannelReliable, encode(m));
}

void GameServer::pocket_join_argo(uint16_t client) {
    bool taken = false;
    for (uint16_t c = 0; c < peers_.size(); ++c) taken |= c != client && peers_[c].connected && peers_[c].argo;
    if (!pocket_ || taken) {
        server_.send(client, kChannelReliable, encode_denied(DenyReason::SeatTaken));
        return;
    }
    peers_[client].argo = true;
    next_patron_ = patron_;  // a new captain's view shows this voyage's patron as the next one, so it is
    Welcome w;
    w.player = 255;  // no sim player
    w.faction = Faction::Argo;
    w.tick_hz = uint16_t(config_.sim.tick_hz);
    w.kleos_goal = uint16_t(config_.sim.kleos_goal);
    w.match_seconds = uint16_t(config_.sim.match_seconds);
    w.map = config_.map_name;
    w.seed = match_seed_;
    server_.send(client, kChannelReliable, encode(w));
    pocket_welcome(client);
    if (sim_->phase() == kPhaseWaiting) sim_->begin_match();  // alone or not, the mission's clock has to run
}

void GameServer::pocket_orders(uint16_t client, const std::vector<uint8_t>& m) {
    if (!pocket_) return;
    const auto orders = decode_pocket_orders(m);
    if (!orders) return;
    if (orders->unit == pocket::kMaxUnits) {  // whom to sail for, from the next star on: target = the Faction
        if (!peers_[client].argo || orders->orders.size() != 1) return;
        const Faction f = Faction(orders->orders[0].target);
        if (f == Faction::Sparta || f == Faction::Thebes || f == Faction::Athens || f == Faction::Merchants) next_patron_ = f;
        return;
    }
    pocket_->submit(*orders);
    pocket_dirty_ = true;
}

// Javelins thrown by heroes inside the disc can hit Argo units: the segment from the thrower along its
// direction for the distance it travelled, against each unit's cell centre.
void GameServer::pocket_events(const std::vector<Event>& events, const std::vector<Sim::BashRam>& bashes) {
    if (!pocket_ || pocket_->mission().pocket().status() != pocket::Status::kOpen) return;
    for (const Sim::BashRam& b : bashes) {
        if (patron_ == Faction::Sparta) break;  // his own crew
        if (!pocket_->inside(to_cm(b.pos.x), to_cm(b.pos.y))) continue;
        for (unsigned u = 0; u < pocket::kMaxUnits; ++u) {
            const auto p = pocket_->unit_pos_cm(u);
            if (!p) continue;
            const Vec2 v{float(p->first) / 100.0f - b.pos.x, float(p->second) / 100.0f - b.pos.y};
            const float d = length(v);
            // Same test as the sim's own units: within reach plus the target's radius, and in front (cone).
            if (d > b.reach + kArgoUnitRadiusM || (d > 1e-3f && (v.x * b.dir.x + v.y * b.dir.y) / d < 0.35f)) continue;
            pocket_->damage_unit(u, b.damage);
            pocket_dirty_ = true;
        }
    }
    for (const Event& e : events) {
        if (patron_ == Faction::Sparta || e.type != Event::Type::Fire || !pocket_->inside(to_cm(e.pos.x), to_cm(e.pos.y))) continue;
        const float len = float(e.value) / 100.0f;
        const float dl = std::sqrt(e.dir.x * e.dir.x + e.dir.y * e.dir.y);
        if (len <= 0 || dl < 1e-3f) continue;
        const Vec2 d{e.dir.x / dl, e.dir.y / dl};
        int best = -1;
        float best_t = 1e30f;
        for (unsigned u = 0; u < pocket::kMaxUnits; ++u) {
            const auto p = pocket_->unit_pos_cm(u);
            if (!p) continue;
            const float rx = float(p->first) / 100.0f - e.pos.x, ry = float(p->second) / 100.0f - e.pos.y;
            const float t = rx * d.x + ry * d.y;  // along the throw
            if (t < 0 || t > len) continue;
            const float off = std::fabs(rx * d.y - ry * d.x);
            if (off <= kUnitHitRadiusM && t < best_t) best = int(u), best_t = t;
        }
        if (best >= 0) {
            pocket_->damage_unit(unsigned(best), kJavelinDamageOnArgo);
            pocket_dirty_ = true;
        }
    }
}

// Thebes units in contact with an Argo unit strike it, once per attack period.
void GameServer::pocket_melee() {
    if (pocket_->mission().pocket().status() != pocket::Status::kOpen) return;
    const uint64_t now = sim_->tick_count();
    for (const auto& [id, u] : sim_->units()) {
        if (u.hp <= 0 || pocket_serves(u.owner) || !pocket_->inside(to_cm(u.pos.x), to_cm(u.pos.y))) continue;
        auto next = pocket_melee_next_.find(id);
        if (next != pocket_melee_next_.end() && now < next->second) continue;
        const UnitStats& s = stats_of(u.kind);
        int best = -1;
        float best_d = 1e30f;
        for (unsigned a = 0; a < pocket::kMaxUnits; ++a) {
            const auto p = pocket_->unit_pos_cm(a);
            if (!p) continue;
            const float d = distance(u.pos, Vec2{float(p->first) / 100.0f, float(p->second) / 100.0f});
            if (d <= s.reach + s.radius + kArgoUnitRadiusM && d < best_d) best = int(a), best_d = d;
        }
        if (best < 0) continue;
        pocket_->damage_unit(unsigned(best), s.damage);
        pocket_melee_next_[id] = now + uint64_t(std::lround(double(s.period) * config_.sim.tick_hz));
        pocket_dirty_ = true;
    }
    for (auto it = pocket_melee_next_.begin(); it != pocket_melee_next_.end();)
        it = sim_->units().count(it->first) ? std::next(it) : pocket_melee_next_.erase(it);
}

void GameServer::pocket_tick() {
    if (!pocket_) return;
    const uint32_t period = std::max<uint32_t>(1, uint32_t(config_.sim.tick_hz) / PocketHost::kPocketHz);
    if (sim_->phase() != kPhaseRunning || sim_->tick_count() % period != 0) return;
    bool captain = false;  // a person in the Argo seat; without one the computer plays it
    for (const Peer& peer : peers_) captain |= peer.connected && peer.argo;
    if (next_star_tick_ && sim_->tick_count() >= next_star_tick_) {
        ++voyage_;
        if (!captain) next_patron_ = pocket_neediest();
        pocket_open();
        pocket_send_arena();
    }
    if (!star_told_ && config_.pocket_rest_s > 0) sim_->voyage(1, patron_, star_, 0), star_told_ = true;
    std::vector<pocket::Intruder> in;
    for (const auto& [id, h] : sim_->heroes())
        if (h.alive && patron_ != Faction::Sparta) in.push_back({uint16_t(id), to_cm(h.pos.x), to_cm(h.pos.y)});
    // Thebes units in the disc are targets too (ids above 65535 cannot be named in an order, so they are left out).
    for (const auto& [id, u] : sim_->units())
        if (u.hp > 0 && id < kGuardianId && !pocket_serves(u.owner) && in.size() < kMaxPocketIntruders && pocket_->inside(to_cm(u.pos.x), to_cm(u.pos.y)))
            in.push_back({uint16_t(id), to_cm(u.pos.x), to_cm(u.pos.y)});
    for (const Guardian& g : guardians_) in.push_back({g.id, to_cm(g.pos.x), to_cm(g.pos.y)});
    pocket_melee();
    pocket_guardians();
    // Provisions: the Argo eats Athenian Grain. A fed turn has more action points; razed or empty Farms starve them.
    const bool was_turn = pocket_->intruder_speed_pct() != 100;
    const bool fed = sim_->argo_provisions(false);
    pocket_->mission().pocket().set_bonus_ap(fed ? uint8_t(config_.sim.athens.argo_bonus_ap) : 0);
    if (!captain) pocket_->plan_bot(in);
    if (pocket_->step(in)) pocket_dirty_ = true;
    if (fed && !was_turn && pocket_->intruder_speed_pct() != 100 && pocket_->mission().pocket().status() == pocket::Status::kOpen) sim_->argo_provisions(true);
    for (const pocket::Hit& h : pocket_->fresh_hits()) {
        if (h.damage <= 0) continue;
        if (h.target >= kGuardianId) {
            for (Guardian& g : guardians_)
                if (g.id == h.target) g.hp -= h.damage;
            std::erase_if(guardians_, [](const Guardian& g) { return g.hp <= 0; });
            continue;
        }
        if (!sim_->hurt_hero(h.target, h.damage)) sim_->hurt_unit(h.target, h.damage);
    }
    // The turn slows heroes inside the disc, never freezes them. Not the Argo's own patron, and not once the star is
    // settled (its clock stops, and can stop in the middle of a turn).
    const bool slowing = patron_ != Faction::Sparta && pocket_->mission().pocket().status() == pocket::Status::kOpen;
    const uint32_t speed = slowing ? pocket_->intruder_speed_pct() : 100;
    for (const auto& [id, h] : sim_->heroes()) sim_->set_hero_speed_pct(id, pocket_->inside(to_cm(h.pos.x), to_cm(h.pos.y)) ? int(speed) : 100);
    // The star settled: the seat the Argo sailed for has its glory, and another star is on the way.
    const pocket::Status status = pocket_->mission().pocket().status();
    if (status != pocket::Status::kOpen && !next_star_tick_ && config_.pocket_rest_s > 0) {
        const bool won = status == pocket::Status::kWon;
        stars_won_ += won;
        sim_->voyage(won ? 2 : 3, patron_, star_, won ? config_.pocket_prize_kleos : 0);
        next_star_tick_ = sim_->tick_count() + uint64_t(std::lround(double(config_.pocket_rest_s) * config_.sim.tick_hz));
        pocket_dirty_ = true;
    }
    // About 10 Hz, or at once when something happened.
    if (!pocket_dirty_ && ++pocket_ticks_ % 2 != 0) return;
    pocket_dirty_ = false;
    const auto bytes = encode(pocket_->take_state_msg());
    for (uint16_t c = 0; c < peers_.size(); ++c)
        if (peers_[c].connected && (peers_[c].player != kNone || peers_[c].argo)) server_.send(c, kChannelReliable, bytes);
}

}  // namespace gorgo::game
