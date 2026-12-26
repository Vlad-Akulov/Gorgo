// The relic, the Palladium (docs/features/relic.md): the wooden Athena that Troy could not fall without, until she was
// carried off. It lies out in the country. The Spartan picks it up by walking to it, and keeps it or hands it to a city
// at the Exchange; a city's soldier sent to it carries it home. Where it stands, its boon is that side's, until a foe
// takes it: by standing at it unguarded, or by cutting down whoever carries it.
#include <algorithm>

#include "gorgo/game/sim.h"
#include "sim_tuning.h"

namespace gorgo::game {

namespace {
// Who can carry it for a city or for Corinth.
bool bears(const Unit& u) { return u.hp > 0 && is_fighter(u.kind); }
}  // namespace

int Sim::relic_master() const {
    if (!relic_.id) return -1;
    if (relic_.carrier) {
        const auto h = heroes_.find(relic_.carrier);
        return h == heroes_.end() ? -1 : int(h->second.owner);
    }
    return relic_.bearer ? -1 : relic_.shrine;  // on a soldier's back it does nothing: it has to get home
}

Faction Sim::relic_side() const {
    int seat = relic_master();
    if (relic_.bearer) {
        const auto u = units_.find(relic_.bearer);
        if (u != units_.end()) seat = u->second.owner;
    }
    return seat >= 0 && size_t(seat) < players_.size() ? players_[size_t(seat)].faction : Faction::None;
}

// Each side's own spot: a city's just out from its door, Corinth's in the ring of their market stalls, a few steps
// from the counter.
Vec2 Sim::relic_shrine_of(uint8_t player) const {
    const Faction f = player < players_.size() ? players_[player].faction : Faction::None;
    if (f == Faction::Merchants) return map_->nearest_walkable(shop_.pos + Vec2{0.0f, -5.0f});  // in the middle of the market, in plain sight
    const char* start = f == Faction::Athens && map_->has_start("athens") ? "athens" : f == Faction::Sparta ? "sparta" : "thebes";
    return map_->nearest_walkable(map_->start(start) + Vec2{0.0f, -7.0f});
}

CommandResult Sim::give_relic(uint8_t player, Faction to, bool present) {
    Player& p = players_[player];
    const auto h = heroes_.find(relic_.carrier);
    if (p.faction != Faction::Sparta || h == heroes_.end() || h->second.owner != player) return CommandResult::Invalid;
    if (to != Faction::Thebes && to != Faction::Athens && to != Faction::Merchants) return CommandResult::Invalid;
    if (!present) return CommandResult::OutOfReach;
    if (shop_.closed > 0) return CommandResult::ShopClosed;
    for (const Player& q : players_) {
        if (q.faction != to) continue;
        relic_.carrier = 0, relic_.shrine = q.index, relic_.pos = relic_shrine_of(q.index), relic_.taking = 0, relic_.robbed = -1;
        pay_spartan(player, config_.objectives.relic_drachma, config_.objectives.relic_kleos, "Palladium taken");
        emit({Event::Type::ObjectiveDone, relic_.id, player, shop_.pos, {}, config_.objectives.relic_drachma});
        return CommandResult::Ok;
    }
    return CommandResult::Invalid;
}

void Sim::log_relic() {
    if (!config_.kleos_log || !relic_.id) return;
    const RelicState state = relic_.state();
    const Faction side = relic_side();
    const int now = int(state) * 16 + int(side);
    if (now == relic_logged_) return;
    const bool first = relic_logged_ < 0;
    relic_logged_ = now;
    if (first && state == RelicState::Loose) return;  // (where the match found it)
    KleosRow row;
    row.time = match_elapsed();
    row.side = side;
    row.relic = true;
    row.what = state == RelicState::Hero ? "the Spartan is carrying it" : state == RelicState::Unit ? "a soldier is carrying it home"
               : state == RelicState::Enshrined ? "it stands at home, its boon is theirs" : "it lies free";
    kleos_log_.push_back(row);
}

void Sim::tick_relic(float dt) {
    Relic& r = relic_;
    if (!r.id) return;
    const ObjectiveConfig& c = config_.objectives;
    auto lie = [&](Vec2 at) {  // set down where its carrier fell; from below ground nobody could reach it
        r.pos = in_maze(at) ? r.home : at;
        r.carrier = r.bearer = 0, r.shrine = -1, r.dropped = 0, r.taking = 0;
    };
    if (r.carrier) {
        const auto h = heroes_.find(r.carrier);
        if (h == heroes_.end()) lie(r.home);
        else if (!h->second.alive || in_maze(h->second.pos)) lie(h->second.pos);
        else r.pos = h->second.pos;
        return;
    }
    if (r.bearer) {
        const auto u = units_.find(r.bearer);
        if (u == units_.end()) lie(r.pos);
        else if (u->second.hp <= 0 || in_maze(u->second.pos)) lie(u->second.pos);
        else {
            r.pos = u->second.pos;
            // (A walker stopped by a stall or a wall counts itself arrived up to tuning::kCrowdArrive short: if it was
            // walking here, that is near enough.)
            const Vec2 home = relic_shrine_of(u->second.owner);
            const bool stopped = u->second.order == Unit::Order::Idle && distance(u->second.goal, home) <= c.relic_shrine_reach;
            if (distance(r.pos, home) <= (stopped ? tuning::kCrowdArrive : c.relic_shrine_reach))
                r.shrine = u->second.owner, r.pos = relic_shrine_of(u->second.owner), r.bearer = 0, r.taking = 0, r.robbed = -1;
        }
        return;
    }
    if (pigs() || relic_wait() > 0) return;

    // Lying free, any taker picks it up; enshrined, a foe must hold the ground with its keepers gone.
    uint32_t hero = 0, unit = 0;
    bool guarded = false;
    const float reach = r.shrine < 0 ? c.relic_pickup : c.relic_shrine_reach;
    // (Under the Olympic truce nobody takes her from a shrine: a picket standing by would break the oath unasked.)
    auto foe = [&](uint8_t who) { return r.shrine < 0 || (who != uint8_t(r.shrine) && !friendly(who, uint8_t(r.shrine)) && !truce_holds(who, uint8_t(r.shrine))); };
    for (const auto& [id, h] : heroes_) {
        if (!h.alive || in_maze(h.pos)) continue;
        guarded |= int(h.owner) == r.shrine && distance(h.pos, r.pos) <= c.relic_guard_reach;
        if (foe(h.owner) && distance(h.pos, r.pos) <= reach) hero = id;
    }
    for (const auto& [id, u] : units_) {
        if (!bears(u) || u.owner >= players_.size()) continue;
        guarded |= int(u.owner) == r.shrine && distance(u.pos, r.pos) <= c.relic_guard_reach;
        // Only one sent for it lifts it: a column marching past does not.
        // (In Corinth's market one has to be sent right onto it: a buyer at the counter beside it lifts nothing.)
        const bool in_market = r.shrine >= 0 && players_[size_t(r.shrine)].faction == Faction::Merchants;
        const bool meant = in_market ? distance(u.goal, r.pos) <= 2.5f : u.order == Unit::Order::Idle || distance(u.goal, r.pos) <= 6.0f;
        if (!unit && meant && foe(u.owner) && distance(u.pos, r.pos) <= reach) unit = id;
    }
    if (r.shrine >= 0) {
        if (guarded || (!hero && !unit)) {
            r.taking = drained(r.taking, dt);
            return;
        }
        r.taking += dt;
        if (r.taking < c.relic_take_s) return;
        provoke(uint8_t(r.shrine), hero ? heroes_.at(hero).owner : units_.at(unit).owner);
    } else if (!hero && !unit) {
        if (distance(r.pos, r.home) > 0.5f && (r.dropped += dt) >= c.relic_drop_return_s) r.pos = r.home, r.dropped = 0;
        return;
    }
    if (r.shrine >= 0) r.robbed = r.shrine;
    r.shrine = -1, r.taking = 0, r.dropped = 0;
    if (hero) {
        r.carrier = hero;
        return;
    }
    r.bearer = unit;
    Command home;  // he turns for home with it (his owner may send him another way)
    home.type = Command::Type::Move;
    home.units = {unit};
    home.target = relic_shrine_of(units_.at(unit).owner);
    command(units_.at(unit).owner, home);
}

}  // namespace gorgo::game
