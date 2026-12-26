// What every side can do at the shrines and the riddle stones, and what the watch-fires leave behind
// (docs/features/holy-places.md). Numbers are in TradeConfig and ObjectiveConfig; all are unplayed guesses.
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"

namespace gorgo::game {

bool Sim::favoured(uint8_t player, Favour f) const { return player < players_.size() && players_[player].favour[size_t(f)] > 0; }

void Sim::bless(uint8_t player, Favour f, float seconds) {
    if (player >= players_.size()) return;
    float& left = players_[player].favour[size_t(f)];
    left = std::max(left, seconds);
}

// Blessings and firebrands run out; Apollo's mend as they go.
void Sim::tick_favours(float dt) {
    const TradeConfig& t = config_.trade;
    for (Player& p : players_) {
        p.brand = std::max(0.0f, p.brand - dt);
        if (p.favour[size_t(Favour::Apollo)] > 0) {
            p.mend_acc += t.apollo_hp_per_s * dt;
            const int whole = int(p.mend_acc);
            if (whole > 0) {
                p.mend_acc -= float(whole);
                for (auto& [id, u] : units_)
                    if (u.owner == p.index && u.hp > 0) u.hp = std::max(u.hp, std::min(u.hp + whole, stats_of(u.kind).hp + unit_hp_bonus(u.owner, u.kind)));
                if (Hero* h = hero_of(p.index); h && h->alive) h->hp = std::max(h->hp, std::min(h->hp + whole, hero_max_hp(p.index)));
            }
        }
        for (float& left : p.favour) left = std::max(0.0f, left - dt);
    }
}

// ---- offerings: a city's Trader carries its own goods to a shrine -----------------------------------------------------

int Sim::offering_cost(uint8_t player) const {
    if (player >= players_.size()) return 0;
    switch (players_[player].faction) {
        case Faction::Thebes: return config_.trade.offer_wood;
        case Faction::Athens: return config_.trade.offer_grain;
        case Faction::Merchants: return config_.trade.offer_silver;
        default: return 0;
    }
}

// At the shrine. False while the Trader has to wait there: the god rests, or (Corinth) the purse is short.
bool Sim::make_offering(Unit& u, uint32_t id) {
    Shrine& s = shrines_.at(id);
    Player& owner = players_[u.owner];
    const int cost = offering_cost(u.owner);
    // A cart that arrives short goes back for the rest.
    if (owner.faction == Faction::Thebes && u.timber < cost) return true;
    if (owner.faction == Faction::Athens && (!u.grain || u.cargo < cost)) return true;
    if (s.cooldown > 0 || pigs()) return false;
    if (owner.faction == Faction::Merchants) {
        if (int(owner.bronze) < cost) return false;
        owner.bronze -= double(cost);
    } else if (owner.faction == Faction::Thebes) {
        u.timber -= cost;
    } else {
        u.cargo -= cost;
        if (u.cargo <= 0) u.cargo = 0, u.grain = false, u.from = 0;
    }
    s.cooldown = config_.trade.shrine_cooldown_s;
    s.progress = 0;
    bless(u.owner, s.god, config_.trade.favour_s);
    add_kleos(owner.faction, config_.trade.offer_kleos, "goods offered at a shrine", KleosFrom::Holdings);
    if (s.god == Favour::Apollo) pact_progress(u.owner, PactTask::Apollo);
    emit({Event::Type::ShrineBlessing, s.id, u.owner, s.pos, {}, int(s.god)});
    return true;
}

// ---- watch-fires: what putting one out leaves for whoever did it ------------------------------------------------------

void Sim::fire_spoils(uint8_t player, uint32_t beacon, Vec2 at) {
    if (player >= players_.size()) return;
    Player& p = players_[player];
    const TradeConfig& t = config_.trade;
    int value = 0;
    switch (p.faction) {
        case Faction::Sparta: p.brand = t.brand_s, value = int(t.brand_s); break;  // a burning brand for his javelins
        case Faction::Athens: add_kleos(p.faction, t.douse_athens_kleos, {"watch-fire doused", Faction::Thebes}), value = t.douse_athens_kleos; break;  // the city sings of it
        case Faction::Merchants: p.bronze += double(t.douse_silver), value = t.douse_silver; break;  // the ash, sold
        default: return;
    }
    emit({Event::Type::FireSpoils, beacon, player, at, {}, value});
}

// Monsters keep their distance from a burning watch-fire while Theban people stand by it.
bool Sim::fire_wards(const Unit& u) const {
    if (u.owner >= players_.size() || players_[u.owner].faction != Faction::Thebes) return false;
    for (const Beacon& b : beacons_)
        if (b.lit && distance(u.pos, b.pos) <= config_.trade.fire_ward_m) return true;
    return false;
}

// ---- the riddle stones ------------------------------------------------------------------------------------------------
// One lock for everyone: whoever touches the next stone in order lights it, and whoever lights the third takes the answer.
// A city's people light a stone by stepping onto it (standing on it does nothing), so a picket cannot sit and collect.

void Sim::riddle_reset() {
    for (Stone& s : stones_) s.lit = false;
    riddle_next_ = 1;
    riddle_time_ = 0;
}

void Sim::tick_riddle(float dt) {
    if (stones_.empty()) return;
    const ObjectiveConfig& c = config_.objectives;
    std::vector<std::pair<Stone*, uint8_t>> steps;  // who has just stepped onto which stone
    for (Stone& s : stones_) {
        std::vector<uint32_t> now;
        for (const auto& [uid, u] : units_) {
            if (u.hp <= 0 || u.owner >= players_.size() || distance(u.pos, s.pos) > c.riddle_stone_radius) continue;
            now.push_back(uid);
            if (std::find(s.on.begin(), s.on.end(), uid) == s.on.end()) steps.push_back({&s, u.owner});
        }
        s.on = std::move(now);
    }
    riddle_cooldown_ = std::max(0.0f, riddle_cooldown_ - dt);
    if (riddle_cooldown_ > 0) return;
    if (riddle_next_ > 1) {
        riddle_time_ += dt;
        if (riddle_time_ > c.riddle_window_s) riddle_reset();
    }
    for (const auto& [hid, h] : heroes_) {
        if (!h.alive || in_maze(h.pos)) continue;
        for (Stone& s : stones_) {
            if (distance(h.pos, s.pos) > c.riddle_stone_radius) continue;
            if (s.order == riddle_next_) steps.push_back({&s, h.owner});
            else if (!s.lit) riddle_reset();  // the Spartan's wrong stone: back to the start
            break;
        }
    }
    for (const auto& [s, player] : steps) {
        if (s->order != riddle_next_ || pigs()) continue;
        s->lit = true;
        if (++riddle_next_ <= 3) continue;
        answer_riddle(player, *s);
        riddle_reset();
        riddle_cooldown_ = c.riddle_cooldown_s;
        break;
    }
}

void Sim::answer_riddle(uint8_t player, const Stone& last) {
    const ObjectiveConfig& c = config_.objectives;
    const TradeConfig& t = config_.trade;
    const RiddleAnswer answer = riddle_answer_;
    riddle_answer_ = RiddleAnswer((int(answer) + 1) % kRiddleAnswers);
    Player& p = players_[player];
    int paid = 0;
    switch (answer) {
        case RiddleAnswer::Hoard:
            if (p.faction == Faction::Sparta) {
                paid = c.riddle_drachma;
            } else if (p.faction == Faction::Thebes) {  // men sown from the stones
                for (int i = 0; i < c.riddle_men; ++i) {
                    const uint32_t id = spawn_unit(player, UnitKind::Runner, map_->nearest_walkable(last.pos + Vec2{float(i) * 1.5f, 3.0f}));
                    units_.at(id).sown = true;
                }
            } else if (p.faction == Faction::Athens) {
                p.bronze += double(c.riddle_athens_silver);
            } else {
                p.bronze += double(c.riddle_corinth_silver);
            }
            break;
        case RiddleAnswer::Gorgon:  // everyone else's fighters, and the Spartan if he did not ask, turn to stone
            for (auto& [id, u] : units_)
                if (u.owner != player && !friendly(player, u.owner)) u.stone = std::max(u.stone, t.gorgon_s);
            for (auto& [id, h] : heroes_)
                if (h.owner != player && !friendly(player, h.owner) && h.alive && !in_maze(h.pos)) h.stone = std::max(h.stone, t.gorgon_s);
            break;
        case RiddleAnswer::AllGods:
            for (int f = 0; f < kFavours; ++f) bless(player, Favour(f), t.all_gods_s);
            break;
    }
    pact_progress(player, PactTask::Riddle);
    pay_spartan_riddle(player, paid, c.riddle_kleos, "riddle stones solved");
    emit({Event::Type::ObjectiveDone, last.id, player, last.pos, {}, paid});
    emit({Event::Type::RiddleAnswered, last.id, player, last.pos, {}, int(answer)});
}

// The Spartan's share goes through his usual income (Merchant's eye, the Gods' share); a city just earns the Kleos.
void Sim::pay_spartan_riddle(uint8_t player, int drachma, int kleos, KleosWhy why) {
    if (players_[player].faction == Faction::Sparta) pay_spartan(player, drachma, kleos, why);
    else add_kleos(players_[player].faction, kleos, why);
}

}  // namespace gorgo::game
