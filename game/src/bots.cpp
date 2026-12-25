#include "gorgo/game/bots.h"

#include "gorgo/game/maze_host.h"

#include <tuple>
#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>

#include "sim_tuning.h"
#include "gorgo/game/weapons.h"

namespace gorgo::game {

namespace {
uint64_t splitmix(uint64_t& s) {
    uint64_t z = (s += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}
float unit(uint64_t& s) { return float(double(splitmix(s) >> 11) * (1.0 / 9007199254740992.0)); }
constexpr float kTwoPi = 6.2831853f;
// Thebes' finished forge, for the sacred fire. null: they have none.
const Building* theban_forge(const Sim& sim) {
    for (const auto& [id, b] : sim.buildings())
        if (b.kind == BuildingKind::Forge && b.hp > 0 && b.build_left <= 0 && b.owner < sim.player_count() && sim.player(b.owner)->faction == Faction::Thebes) return &b;
    return nullptr;
}

}  // namespace

BotStyle BotStyle::from_seed(uint64_t seed) {
    BotStyle b;
    if (seed == 0) return b;  // the reference style
    uint64_t s = seed * 7919 + 17;
    b.skill = 0.55f + 0.45f * unit(s);
    b.retreat_hp = 20.0f + 30.0f * unit(s);
    b.hold_min = 10.0f + 8.0f * unit(s);
    b.hold_max = b.hold_min + 8.0f + 12.0f * unit(s);
    b.plant_first = unit(s) < 0.75f;
    b.wave_size = 6 + int(unit(s) * 5.0f);
    b.order_period = 2.0f + 2.0f * unit(s);
    b.flank = unit(s) < 0.6f;
    b.brute_every = unit(s) < 0.15f ? 0 : 3 + int(unit(s) * 3.0f);
    b.expand = unit(s) < 0.5f;
    b.raid = unit(s) < 0.6f;
    return b;
}

float Bot::noise() { return unit(rng_) * 2.0f - 1.0f; }

uint16_t yaw_for(Vec2 d) {
    float a = std::atan2(d.y, d.x);
    if (a < 0) a += kTwoPi;
    return uint16_t(int(std::lround(a * (65536.0f / kTwoPi))) & 0xFFFF);
}

void Bot::think(Sim& sim, uint8_t player) {
    clock_ += sim.dt();
    const Player* p = sim.player(player);
    if (!p || sim.phase() != kPhaseRunning) return;
    if (sim.pigs()) return run_from_the_feast(sim, player);
    if (sim.gaze() != 0) return hold_still(sim, player);
    if (sim.wintering() && p->faction != Faction::Sparta && p->faction != Faction::Gods) {
        answer_deals(sim, player);
        huddle(sim, player);
        return flee_flames(sim, player);
    }
    answer_deals(sim, player);
    if (clock_ >= next_works_) next_works_ = clock_ + 0.5, do_works(sim, player);
    if (p->faction == Faction::Thebes || p->faction == Faction::Athens) safe_passage(sim, player), hired_guard(sim, player);
    if (p->faction == Faction::Merchants) safe_passage(sim, player);
    if (p->faction == Faction::Thebes || p->faction == Faction::Athens) rivalry(sim, player);
    if (p->faction == Faction::Thebes || p->faction == Faction::Athens) answer_raid(sim, player);
    if (p->faction == Faction::Sparta) think_sparta(sim, player);
    else if (p->faction == Faction::Thebes) think_thebes(sim, player);
    else if (p->faction == Faction::Gods) think_gods(sim, player);
    else if (p->faction == Faction::Merchants) think_merchants(sim, player);
    else if (p->faction == Faction::Athens) think_athens(sim, player);
    if (p->faction == Faction::Athens || p->faction == Faction::Merchants) break_fires(sim, player), break_standards(sim, player);
    if (p->faction == Faction::Thebes || p->faction == Faction::Athens || p->faction == Faction::Merchants) seek_relic(sim, player);
    if (p->faction == Faction::Thebes || p->faction == Faction::Athens || p->faction == Faction::Merchants) make_offerings(sim, player), walk_the_land(sim, player);
    seek_cure(sim, player);
    flee_flames(sim, player);  // last: it overrides wherever anyone was being sent
}

// Whoever is out in the cold goes to the nearest fire; whoever is in the warm is not sent out of it.
void Bot::huddle(Sim& sim, uint8_t player) {
    if (clock_ < next_huddle_) return;
    next_huddle_ = clock_ + 1.0;
    for (const auto& [id, u] : sim.units()) {
        if (u.owner != player || u.hp <= 0 || u.stone > 0) continue;
        const bool walking = u.order == Unit::Order::Move || u.order == Unit::Order::AttackMove;
        if (walking && sim.warm(u.goal)) continue;
        Command c;
        c.units = {id};
        if (sim.warm(u.pos)) {
            if (!walking) continue;
            c.type = Command::Type::Stop;
        } else {
            const Vec2 fire = sim.shelter(player, u.pos);
            c.type = Command::Type::Move;
            c.target = sim.map().nearest_walkable(fire + normalized(u.pos - fire) * 6.0f);
        }
        sim.command(player, c);
    }
}

void Bot::flee_flames(Sim& sim, uint8_t player) {
    if (sim.fires().empty()) return;
    const auto clear = [&](Vec2 from) {
        for (float r = 8.0f; r <= 40.0f; r += 8.0f)
            for (int i = 0; i < 8; ++i) {
                const float a = kTwoPi * float(i) / 8.0f;
                const Vec2 at = from + Vec2{std::cos(a), std::sin(a)} * r;
                if (sim.map().walkable(at) && !sim.burning(at)) return at;
            }
        return from;
    };
    for (const auto& [id, h] : sim.heroes()) {
        if (h.owner != player || !h.alive || !sim.burning(h.pos)) continue;
        HeroInput in;
        in.seq = uint32_t(sim.tick_count());
        in.yaw = yaw_for(clear(h.pos) - h.pos);
        in.move_y = 127;
        sim.set_hero_input(player, in);
    }
    if (clock_ < next_flight_) return;
    next_flight_ = clock_ + 0.4;
    for (const auto& [id, u] : sim.units()) {
        if (u.owner != player || u.hp <= 0 || u.stone > 0 || !sim.burning(u.pos)) continue;
        if (u.order == Unit::Order::Move && !sim.burning(u.goal)) continue;
        Command c;
        c.type = Command::Type::Move;
        c.units = {id};
        c.target = clear(u.pos);
        sim.command(player, c);
    }
}

// Circe's draught: whoever has a feeding monster near steps directly away from it.
void Bot::run_from_the_feast(Sim& sim, uint8_t player) {
    const auto nearest = [&](Vec2 at, float within) -> const Beast* {
        const Beast* found = nullptr;
        for (const auto& [id, b] : sim.beasts())
            if (b.feast && b.hp > 0 && distance(b.pos, at) < within) within = distance(b.pos, at), found = &b;
        return found;
    };
    if (sim.player(player)->faction == Faction::Sparta) {
        const Hero* h = nullptr;
        for (const auto& [id, hero] : sim.heroes())
            if (hero.owner == player && hero.alive) h = &hero;
        if (!h) return;
        HeroInput in;
        in.seq = uint32_t(sim.tick_count());
        if (const Beast* b = nearest(h->pos, 30.0f)) in.yaw = yaw_for(h->pos - b->pos), in.move_y = 127;
        sim.set_hero_input(player, in);
        return;
    }
    if (clock_ < next_orders_) return;
    next_orders_ = clock_ + 0.6;
    for (const auto& [id, u] : sim.units()) {
        if (u.owner != player || u.hp <= 0) continue;
        const Beast* b = nearest(u.pos, 18.0f);
        if (!b) continue;
        Command c;
        c.type = Command::Type::Move;
        c.units = {id};
        c.target = sim.map().nearest_walkable(u.pos + normalized(u.pos - b->pos) * 14.0f);
        sim.command(player, c);
    }
}

// A full city with Silver piling up hires guards, and walks them with its Traders.
void Bot::hired_guard(Sim& sim, uint8_t player) {
    if (!sim.config().economy.scarce) return;
    const Player& p = *sim.player(player);
    uint32_t cart = 0;
    for (const auto& [id, u] : sim.units())
        if (u.owner == player && u.kind == UnitKind::Trader && u.hp > 0) cart = id;
    for (const auto& [id, u] : sim.units()) {
        if (u.owner != player || !is_hired(u.kind) || u.hp <= 0 || u.escort || !cart) continue;
        Command c;
        c.type = Command::Type::Escort;
        c.building = cart;
        c.units = {id};
        sim.command(player, c);
        dispatched_.insert(id);
    }
    if (p.offering_cd <= 0 && p.bronze >= 2 * sim.config().athens.offering_silver) {
        Command c;
        c.type = Command::Type::Trade;
        c.building = kOfferingAct;
        sim.command(player, c);  // refused without the goods: it tries again
    }
    // One of Corinth's blades close by and silver to spare: pay them over (refused while the city keeps its two).
    const MerchantConfig& mc = sim.config().merchants;
    if (p.bronze >= 2 * (mc.hire_cost + mc.poach_premium)) {
        for (const auto& [id, u] : sim.units()) {
            if (!is_hired(u.kind) || u.hp <= 0 || sim.player(u.owner)->faction != Faction::Merchants) continue;
            Command c;
            c.type = Command::Type::Trade;
            c.building = kPoachAct;
            c.target.x = float(id);
            if (sim.command(player, c) == CommandResult::Ok) break;
        }
    }
    if (p.bronze >= 2 * sim.config().merchants.hire_cost && sim.population(player) + 3 >= sim.population_cap(player)) {
        Command c;
        c.type = Command::Type::Trade;
        c.building = kHireGuardAct;
        for (const auto& [id, u] : sim.units()) c.target.x += u.owner == player && u.hp > 0 && u.kind == UnitKind::Guard;  // a mercenary first, then a knife
        c.target.x = c.target.x > 0 ? 1.0f : 0.0f;
        sim.command(player, c);
    }
}

// A bot city is the Spartan's enemy, unless it is not ahead, can pay and has a use for what he carries: then it is his
// friend, for the safe-passage price. A friend that he strikes takes it back for a while.
void Bot::safe_passage(Sim& sim, uint8_t player) {
    if (clock_ < next_conduct_ || sim.world_event_active(WorldEventKind::ApolloPlague)) return;  // seek_cure holds them
    next_conduct_ = clock_ + 3.0;
    const Player& p = *sim.player(player);
    const Faction rival = p.faction == Faction::Thebes ? Faction::Athens : Faction::Thebes;
    bool want = false;
    if (sim.config().economy.scarce && p.faction != Faction::Merchants) {
        for (size_t i = 0; i < sim.player_count(); ++i) {
            const Player& s = *sim.player(uint8_t(i));
            if (s.faction != Faction::Sparta) continue;
            bool tannery = false;
            for (const auto& [id, bd] : sim.buildings()) tannery |= bd.owner == player && bd.kind == BuildingKind::Tannery && bd.hp > 0;
            want |= s.pelts > 0 && tannery && p.gear + p.pelts < sim.config().tannery.max_gear + sim.config().tannery.spare_pelts && p.bronze >= 2 * sim.config().tannery.pelt_price;
            want |= s.adamant > 0 && p.adamant == 0 && p.bronze >= 2 * sim.config().adamant.price;
        }
        want &= sim.kleos(p.faction) <= sim.kleos(rival) + 10 && p.wronged <= 0;
    }
    const Stance stance = want ? Stance::Friendly : Stance::Enemy;
    if (sim.stance(player, Faction::Sparta) != stance) sim.set_stance(player, Faction::Sparta, stance);
}

// A city that sees the other running away with the match makes war on it: its Traders become fair game and trade shuts.
// It makes peace once the gap has closed. A war a person started with their own blows is left alone.
void Bot::rivalry(Sim& sim, uint8_t player) {
    if (clock_ < next_rivalry_ || sim.world_event_active(WorldEventKind::ApolloPlague)) return;
    next_rivalry_ = clock_ + 5.0;
    const Faction mine = sim.player(player)->faction;
    const Faction them = mine == Faction::Thebes ? Faction::Athens : Faction::Thebes;
    const Player* rival = nullptr;
    for (size_t i = 0; i < sim.player_count(); ++i)
        if (sim.player(uint8_t(i))->faction == them) rival = sim.player(uint8_t(i));
    if (!rival) return;
    const int gap = sim.kleos(them) - sim.kleos(mine), near = sim.config().kleos_goal * 6 / 10;
    const bool hostile = sim.stance(player, them) == Stance::Enemy;
    if (!hostile && gap >= 50 && sim.kleos(them) >= near && sim.pact().state != PactState::Running) {
        if (sim.set_stance(player, them, Stance::Enemy) == CommandResult::Ok) at_war_ = true;
    } else if (hostile && gap < 20 && (at_war_ || (rival->bot && sim.kleos(mine) - sim.kleos(them) < 20))) {
        if (sim.set_stance(player, them, Stance::Neutral) == CommandResult::Ok) at_war_ = false;
    }
}

// ---- Athens: tend the farms, haul grain, make arms, raise hoplites, and answer a hero who comes near ----------------------

// A fallen star on the city's own side of the map: a few fighters walk there and stand, and rejoin the rest once it is
// gone.
void Bot::contest_event(Sim& sim, uint8_t player) {
    for (auto it = star_squad_.begin(); it != star_squad_.end();)
        it = sim.units().count(*it) ? std::next(it) : star_squad_.erase(it);
    const bool athens = sim.player(player)->faction == Faction::Athens;
    const Vec2 home = sim.map().start(athens && sim.map().has_start("athens") ? "athens" : "thebes");
    const WorldEvent* want = nullptr;
    for (const WorldEvent& e : sim.world_events()) {
        if (e.left <= 8.0f) continue;
        const bool star = e.kind == WorldEventKind::FallenStar && !e.claimed && distance(e.pos, home) < distance(e.pos, sim.map().start("sparta"));
        if (star) want = &e;
    }
    if (!want) {
        for (uint32_t id : star_squad_) dispatched_.erase(id);  // it is over: they are fresh recruits again
        star_squad_.clear();
        return;
    }
    for (const auto& [id, u] : sim.units()) {
        if (star_squad_.size() >= 4) break;
        if (u.owner == player && u.kind != UnitKind::Worker && u.kind != UnitKind::Trader && u.hp > 0 && !dispatched_.count(id) && distance(u.pos, want->pos) < 600.0f)  // (the cities stand on opposite sides of a wide map)
            star_squad_.insert(id), dispatched_.insert(id);
    }
    Command c;
    c.type = Command::Type::Move;
    c.target = want->pos;
    for (uint32_t id : star_squad_)
        if (distance(sim.units().at(id).pos, want->pos) > sim.config().world_events.star_radius * 0.6f) c.units.push_back(id);
    if (!c.units.empty()) sim.command(player, c);
}

// While the plague runs a bot offers its hearth to everyone but a runaway leader (the host is paid in Kleos, and can
// hardly ask for help it will not give), and walks its sick to the nearest hearth open to them. Afterwards it goes back
// to where it stood with each.
void Bot::seek_cure(Sim& sim, uint8_t player) {
    const Player& p = *sim.player(player);
    if (!sim.world_event_active(WorldEventKind::ApolloPlague)) {
        for (const auto& [faction, was] : before_plague_)
            if (sim.stance(player, Faction(faction)) == Stance::Friendly) sim.set_stance(player, Faction(faction), was);
        before_plague_.clear();
        return;
    }
    if (clock_ < next_cure_ || p.faction == Faction::Gods) return;
    next_cure_ = clock_ + 2.0;
    for (size_t i = 0; i < sim.player_count(); ++i) {
        const Faction f = sim.player(uint8_t(i))->faction;
        if (f == p.faction || f == Faction::Gods || before_plague_.count(uint8_t(f)) || sim.stance(player, f) == Stance::Friendly) continue;
        if (sim.kleos(f) > sim.kleos(p.faction) + 40) continue;
        before_plague_[uint8_t(f)] = sim.stance(player, f);
        sim.set_stance(player, f, Stance::Friendly);
    }
    for (const auto& [id, u] : sim.units()) {
        Vec2 at{};
        uint8_t host = 255;
        if (u.owner != player || !u.sick || u.hp <= 0 || !sim.hearth(player, u.pos, at, host)) continue;
        if ((u.order == Unit::Order::Move) && distance(u.goal, at) < 8.0f) continue;
        Command c;
        c.type = Command::Type::Move;
        c.units = {id};
        c.target = sim.map().nearest_walkable(at + normalized(u.pos - at) * 5.0f);
        sim.command(player, c);
    }
}

// A javelin reaches further than a tower, so a building struck from outside the tower's reach needs somebody to walk out.
// A few fighters standing nearby go after the hero, no further than a short way from what he struck, and go back to where
// they were once he is off or has stopped.
void Bot::answer_raid(Sim& sim, uint8_t player) {
    if (clock_ < next_answer_) return;
    next_answer_ = clock_ + 0.5;
    constexpr size_t kSend = 6;
    constexpr float kNoticeM = 60.0f;  // the one who struck is a hero this near the building
    constexpr float kCallM = 120.0f;   // only fighters this near it are called: nobody crosses the map
    constexpr float kChaseM = 70.0f;   // they follow him this far from it
    constexpr double kQuietS = 12.0;   // and turn back once nothing has been struck for this long
    for (const auto& [id, b] : sim.buildings()) {
        if (b.owner != player) continue;
        const auto seen = building_hp_.find(id);
        if (seen != building_hp_.end() && b.hp < seen->second)
            for (const auto& [hid, h] : sim.heroes())
                if (h.alive && sim.hostile(player, h.owner) && distance(h.pos, b.pos) < kNoticeM) attacker_ = hid, struck_at_ = b.pos, answer_until_ = clock_ + kQuietS;
        building_hp_[id] = b.hp;
    }
    for (auto it = answerers_.begin(); it != answerers_.end();)
        if (sim.units().count(it->first)) ++it;
        else dispatched_.erase(it->first), it = answerers_.erase(it);
    if (!attacker_) return;
    const auto h = sim.heroes().find(attacker_);
    if (h == sim.heroes().end() || !h->second.alive || clock_ > answer_until_ || distance(h->second.pos, struck_at_) > kChaseM) {
        for (const auto& [id, from] : answerers_) {  // back to where they were, and free to be called on again
            Command back;
            back.type = Command::Type::Move;
            back.units = {id};
            back.target = from;
            sim.command(player, back);
            dispatched_.erase(id);
        }
        answerers_.clear();
        attacker_ = 0;
        return;
    }
    if (answerers_.empty()) {
        std::set<uint32_t> forming;  // a wave still gathering can spare some; one on the march cannot
        for (const Wave& w : waves_)
            if (!w.launched) forming.insert(w.anchors.begin(), w.anchors.end()), forming.insert(w.swarm.begin(), w.swarm.end());
        std::vector<std::pair<float, uint32_t>> near;
        for (const auto& [id, u] : sim.units()) {
            if (u.owner != player || u.hp <= 0 || u.stone > 0 || u.escort || is_hired(u.kind)) continue;
            if (u.kind == UnitKind::Worker || u.kind == UnitKind::Trader || u.kind == UnitKind::Drummer) continue;
            if (dispatched_.count(id) && !forming.count(id)) continue;  // away on another errand
            if (id == arms_runner_ || std::find(raiders_.begin(), raiders_.end(), id) != raiders_.end()) continue;
            const float d = distance(u.pos, struck_at_);
            if (d < kCallM) near.emplace_back(d, id);
        }
        std::sort(near.begin(), near.end());
        near.resize(std::min(near.size(), kSend));  // (once per raid: the fallen are not replaced by a trickle)
        for (const auto& [d, id] : near) {
            answerers_[id] = sim.units().at(id).pos;
            dispatched_.insert(id);
            for (Wave& w : waves_) std::erase(w.anchors, id), std::erase(w.swarm, id);
        }
    }
    Command go;
    go.type = Command::Type::AttackMove;
    go.target = h->second.pos;
    for (const auto& [id, from] : answerers_) {
        const Unit& u = sim.units().at(id);
        if (u.order == Unit::Order::Attack) continue;  // already at blows: a fresh order would only restart the swing
        if (sim.burning(u.pos)) continue;              // flee_flames is getting them out: do not send them back in
        if (u.order != Unit::Order::AttackMove || distance(u.goal, go.target) > 3.0f) go.units.push_back(id);
    }
    if (!go.units.empty()) sim.command(player, go);
}

// A Spartan Standard within reach: a few fighters with nothing to do go and hold its ground until it is taken.
void Bot::break_standards(Sim& sim, uint8_t player) {
    const Building* banner = nullptr;
    const Vec2 home = sim.map().start(sim.player(player)->faction == Faction::Athens ? "athens" : "thebes");
    for (const auto& [id, bld] : sim.buildings())
        if (bld.kind == BuildingKind::Standard && bld.hp > 0 && distance(bld.pos, home) < 260.0f && (!banner || distance(bld.pos, home) < distance(banner->pos, home))) banner = &bld;
    if (!banner) return;
    Command c;
    c.type = Command::Type::AttackMove;
    c.target = banner->pos;
    size_t there = 0;
    for (const auto& [id, u] : sim.units()) {
        if (u.owner != player || u.hp <= 0 || u.escort || u.kind == UnitKind::Worker || u.kind == UnitKind::Trader || dispatched_.count(id)) continue;
        if (distance(u.pos, banner->pos) <= 6.0f) ++there;
        else if (u.order == Unit::Order::Idle && c.units.size() < 4) c.units.push_back(id);
    }
    if (there < 2 && !c.units.empty()) sim.command(player, c);
}

// The relic (relic.cpp): carry it home, stand by it there, or send a party for it. It runs after the seat's other
// orders, so that the party's and the bearer's orders are the ones that stand.
void Bot::seek_relic(Sim& sim, uint8_t player) {
    const Relic& r = sim.relic();
    if (!r.id || clock_ < next_relic_) return;
    next_relic_ = clock_ + 1.0;
    auto order = [&](const std::vector<uint32_t>& who, Command::Type type, Vec2 at) {
        if (who.empty()) return;
        Command c;
        c.type = type;
        c.units = who;
        c.target = at;
        sim.command(player, c);
    };
    const Vec2 shrine = sim.relic_shrine_of(player);
    if (const auto u = sim.units().find(r.bearer); u != sim.units().end() && u->second.owner == player) {
        if (u->second.order != Unit::Order::Move || distance(u->second.goal, shrine) > 2.0f) order({r.bearer}, Command::Type::Move, shrine);
        return;
    }
    const bool ours = r.shrine == int(player);
    const Vec2 at = ours ? shrine : r.pos;
    std::vector<std::pair<float, uint32_t>> free;
    size_t fighters = 0, out = 0;
    for (auto it = relic_party_.begin(); it != relic_party_.end();) it = sim.units().count(*it) ? std::next(it) : relic_party_.erase(it);
    for (const auto& [id, u] : sim.units()) {
        if (u.owner != player || u.hp <= 0 || u.escort || u.kind == UnitKind::Worker || u.kind == UnitKind::Trader || id == r.bearer) continue;
        ++fighters;
        if (relic_party_.count(id)) ++out;
        else if (u.order == Unit::Order::Idle && !dispatched_.count(id) && !star_squad_.count(id) && !answerers_.count(id)) free.push_back({distance(u.pos, at), id});
    }
    // Lying free it is worth a run from the first; in another's keeping it takes an army and a settled city.
    const bool loose = r.shrine < 0 && !r.carrier && !r.bearer;
    const size_t want = ours ? 3 : loose ? 3 : fighters >= 6 && clock_ > 180.0 ? 6 : 0;
    if (want == 0) {
        relic_party_.clear();
        return;
    }
    std::sort(free.begin(), free.end());
    for (size_t i = 0; i < free.size() && out < want && (ours ? out * 3 < fighters : out * 2 < fighters + 1); ++i, ++out) relic_party_.insert(free[i].second);
    std::vector<uint32_t> late;
    for (uint32_t id : relic_party_) {
        const Unit& u = sim.units().at(id);
        const float off = distance(u.pos, at);
        if (ours ? off > 7.0f && (u.order == Unit::Order::Idle) : off > 1.5f && (u.order == Unit::Order::Idle || distance(u.goal, at) > 4.0f)) late.push_back(id);
    }
    order(late, ours ? Command::Type::Move : Command::Type::AttackMove, at);
}

// With all the watch-fires lit only Thebes earn: the other cities send every fighter they have to the one nearest them.
void Bot::break_fires(Sim& sim, uint8_t player) {
    if (!sim.all_fires_lit()) return;
    Command c;
    c.type = Command::Type::AttackMove;
    Vec2 middle{};
    for (const auto& [id, u] : sim.units()) {
        if (u.owner != player || u.hp <= 0 || u.kind == UnitKind::Worker || u.kind == UnitKind::Trader || c.units.size() >= 64) continue;
        c.units.push_back(id);
        middle = middle + u.pos;
    }
    if (c.units.empty()) return;
    middle = middle * (1.0f / float(c.units.size()));
    const Beacon* near = nullptr;
    for (const Beacon& bc : sim.beacons())
        if (!near || distance(bc.pos, middle) < distance(near->pos, middle)) near = &bc;
    c.target = near->pos;
    bool far = false;
    for (uint32_t id : c.units) far |= distance(sim.units().at(id).pos, near->pos) > 6.0f && sim.units().at(id).order == Unit::Order::Idle;
    if (far) sim.command(player, c);
}

void Bot::think_athens(Sim& sim, uint8_t player) {
    if (clock_ < next_athens_) return;
    next_athens_ = clock_ + 2.0;
    contest_event(sim, player);
    task_workers(sim, player);
    route_traders(sim, player);
    take_loan(sim, player);
    const AthensConfig& a = sim.config().athens;
    const Player& p = *sim.player(player);
    // Arm a rival that is pulling ahead less cheaply. (A bot never refuses outright: Arms sold are its own Kleos too.)
    const ArmsPolicy want = sim.kleos(Faction::Thebes) > sim.kleos(Faction::Athens) + 30 ? ArmsPolicy::Dear : ArmsPolicy::Fair;
    if (want != p.arms_policy && p.arms_policy_cd <= 0) {
        Command ask;
        ask.type = Command::Type::Trade;
        ask.building = kArmsPolicyAct + uint32_t(want);
        sim.command(player, ask);
    }
    // The Library's stratagems (one at a time, after a rest): shut the port on a Corinth that is level or ahead, send a
    // short Thebes their Arms, or set the porters on full Farms.
    if (sim.may_order_city(player) && p.doctrine_left <= 0 && p.doctrine_cd <= 0) {
        int grain = 0;
        for (const auto& [id, b] : sim.buildings()) grain += b.owner == player && b.hp > 0 && b.kind == BuildingKind::Farm ? b.stock : 0;
        auto order = [&](uint32_t which) {
            Command c;
            c.type = Command::Type::Trade;
            c.building = which;
            return sim.command(player, c) == CommandResult::Ok;
        };
        const StratagemConfig& st = sim.config().stratagem;
        const bool rival = sim.kleos(Faction::Merchants) > 0 && sim.kleos(Faction::Merchants) >= sim.kleos(Faction::Athens);
        bool done = rival && p.bronze >= 2 * st.decree_silver && order(kMegarianDecree);
        if (!done && sim.kleos(Faction::Thebes) <= sim.kleos(Faction::Athens) + 30) done = order(kArmsConvoy);
        if (!done && grain >= 6 && p.bronze >= 2 * st.porters_silver) order(kPublicPorters);
    }
    // A festival run by a harmless Corinth is worth selling into.
    const bool market = sim.merchant().festival_left > 0 && sim.kleos(Faction::Merchants) <= sim.kleos(Faction::Athens);
    if (p.market_first != market) {
        Command ask;
        ask.type = Command::Type::Trade;
        ask.building = kForgeAct + uint32_t(market);
        sim.command(player, ask);
    }
    int workers = 0, traders = 0, farms = 0, workshops = 0, agoras = 0;
    if (const Pact& pact = sim.pact(); pact.state == PactState::Offered && !pact.athens_signed) {
        bool able = false;
        for (const auto& [id, b] : sim.buildings()) able |= pact.kind == PactKind::Arms && b.owner == player && b.hp > 0 && b.kind == BuildingKind::Workshop && b.build_left <= 0;
        for (const auto& [id, u] : sim.units()) able |= pact.kind == PactKind::Timber && u.owner == player && u.hp > 0 && u.kind == UnitKind::Trader;
        able |= pact.kind == PactKind::Grain;
        if (able) {
            Command c;
            c.type = Command::Type::Trade;
            c.building = kPactAct;
            sim.command(player, c);
        }
    }
    std::vector<uint32_t> hoplites;
    Vec2 base{};
    for (const auto& [id, u] : sim.units()) {
        if (u.owner != player || u.hp <= 0) continue;
        workers += u.kind == UnitKind::Worker;
        traders += u.kind == UnitKind::Trader;
        if (u.kind == UnitKind::Hoplite && !star_squad_.count(id) && !answerers_.count(id)) hoplites.push_back(id);  // (those away at a world event stay there)
    }
    for (const auto& [id, b] : sim.buildings()) {
        if (b.owner != player || b.hp <= 0) continue;
        farms += b.kind == BuildingKind::Farm;
        workshops += b.kind == BuildingKind::Workshop;
        agoras += b.kind == BuildingKind::ToothField;
        if (b.kind == BuildingKind::Workshop) base = b.pos;
    }
    // Build: a farm first, then a second workshop, then more farms (each beside what stands).
    auto build = [&](BuildingKind kind) {
        for (const auto& [id, b] : sim.buildings()) {
            if (b.owner != player || b.hp <= 0 || b.kind == BuildingKind::Tower) continue;
            for (float k = 0; k < 6; ++k) {
                Command c;
                c.type = Command::Type::Build;
                c.building = uint32_t(kind);
                const float ang = 1.1f * k + float(id);
                c.target = sim.map().nearest_walkable(b.pos + Vec2{std::cos(ang), std::sin(ang)} * 9.0f);
                if (sim.command(player, c) == CommandResult::Ok) return true;
            }
        }
        return false;
    };
    const double k = sim.config().economy.scarce ? 1.0 / 15.0 : 1.0;  // the bot's spare-change thresholds, in this economy's money
    int tanneries = 0;
    for (const auto& [id, bl] : sim.buildings()) tanneries += bl.owner == player && bl.hp > 0 && bl.kind == BuildingKind::Tannery;
    bool shop_going_up = false, ore_partner = false, library = false;
    for (const auto& [id, bl] : sim.buildings()) library |= bl.owner == player && bl.hp > 0 && bl.kind == BuildingKind::Library;
    for (const auto& [id, bl] : sim.buildings()) shop_going_up |= bl.owner == player && bl.hp > 0 && bl.kind == BuildingKind::Craftsman;
    for (size_t i = 0; i < sim.player_count(); ++i) {
        const Faction f = sim.player(uint8_t(i))->faction;
        ore_partner |= sim.config().economy.scarce && (f == Faction::Thebes || f == Faction::Merchants);
    }
    if (tanneries == 0 && p.pelts > 0 && p.bronze >= sim.config().tannery.athens_tannery_bronze) build(BuildingKind::Tannery);
    else if (farms < 2 && p.bronze >= a.farm_cost) build(BuildingKind::Farm);
    else if (workshops < 2 && p.bronze >= a.workshop_cost + 120 * k) build(BuildingKind::Workshop);
    else if (ore_partner && !sim.craftsman() && !shop_going_up && p.bronze >= sim.config().adamant.craftsman_silver) build(BuildingKind::Craftsman);
    else if (sim.config().economy.scarce && !library && workshops > 0 && p.bronze >= a.library_silver) build(BuildingKind::Library);
    else if (farms < a.max_farms && p.bronze >= a.farm_cost + 150 * k) build(BuildingKind::Farm);
    // Put silver by while the Spartan carries something worth buying.
    bool save = false;
    for (size_t i = 0; i < sim.player_count(); ++i) {
        const Player& s = *sim.player(uint8_t(i));
        if (s.faction != Faction::Sparta) continue;
        save |= sim.config().economy.scarce && workers >= 3 && ((s.adamant > 0 && p.bronze < sim.config().adamant.price) || (s.pelts > 0 && p.bronze < sim.config().tannery.pelt_price));
    }
    // Raise: workers for the farms, two traders, then hoplites (and now and then a slinger).
    auto sow = [&](BuildingKind at, UnitKind kind) {
        for (const auto& [id, b] : sim.buildings()) {
            if (b.owner != player || b.kind != at || b.hp <= 0 || b.build_left > 0 || b.queue.size() >= 2) continue;
            Command c;
            c.type = Command::Type::Sow;
            c.building = id;
            c.kind = kind;
            if (sim.command(player, c) == CommandResult::Ok) return true;
        }
        return false;
    };
    if (save) {}
    else if (traders == 0 && sim.config().economy.scarce) sow(BuildingKind::ToothField, UnitKind::Trader);  // nothing moves without one
    else if (workers < std::min(3 * farms, 8)) sow(BuildingKind::ToothField, UnitKind::Worker);
    else if (traders < (sim.config().economy.scarce ? 3 : 2) + (farms >= 3)) sow(BuildingKind::ToothField, UnitKind::Trader);
    else if (!(p.adamant > 0 && sow(BuildingKind::Workshop, UnitKind::Brute)) && !sow(BuildingKind::Workshop, UnitKind::Hoplite) && p.bronze > (sim.config().economy.scarce ? 12 : 250) && ++sow_counter_ % 3 == 0) sow(BuildingKind::ToothField, UnitKind::Slinger);
    // Defend: hoplites go for a hero near anything of ours, otherwise stand by the workshop.
    const Hero* hero = nullptr;
    for (const auto& [id, h] : sim.heroes())
        if (h.alive && !sim.truce_holds(player, h.owner) && distance(h.pos, base) < 70.0f) hero = &h;
    // Every Trader walks with a pair of pikemen to see off raiders.
    std::map<uint32_t, int> walking;
    std::erase_if(hoplites, [&](uint32_t id) {
        const uint32_t cart = sim.units().at(id).escort;
        if (cart) ++walking[cart];
        return cart != 0;
    });
    for (const auto& [id, u] : sim.units()) {
        if (u.owner != player || u.kind != UnitKind::Trader || u.hp <= 0) continue;
        const size_t need = size_t(std::max(0, 2 - walking[id]));
        if (need == 0 || hoplites.size() < need) continue;
        std::sort(hoplites.begin(), hoplites.end(), [&](uint32_t a_, uint32_t b_) { return distance(sim.units().at(a_).pos, u.pos) < distance(sim.units().at(b_).pos, u.pos); });
        Command guard;
        guard.type = Command::Type::Escort;
        guard.building = id;
        guard.units.assign(hoplites.begin(), hoplites.begin() + long(need));
        if (sim.command(player, guard) == CommandResult::Ok) hoplites.erase(hoplites.begin(), hoplites.begin() + long(need));
    }
    if (!hoplites.empty()) {
        Command c;
        c.type = hero ? Command::Type::AttackMove : Command::Type::Move;
        c.units.assign(hoplites.begin(), hoplites.begin() + long(std::min<size_t>(hoplites.size(), 60)));
        c.target = hero ? hero->pos : base + Vec2{6.0f, 8.0f};
        sim.command(player, c);
    }
    (void)agoras;
}

// Answer what the scouts report: the doctrine number is the threat number (1..5).
void Bot::thebes_doctrine(Sim& sim, uint8_t player) {
    const Player& p = *sim.player(player);
    int t = sim.threat();
    if (t == 0 && p.arms >= 4) t = 1;  // a full armoury is no use on the shelf
    if (t == 0 || p.arms < sim.config().doctrine.arms_cost || p.doctrine_left > 0 || p.doctrine_cd > 0) return;
    Command c;
    c.type = Command::Type::Trade;
    c.building = uint32_t(t);
    sim.command(player, c);
}

// At war with Athens, two Runners go after a loaded cart: the one who cuts it down keeps the load.
void Bot::thebes_raid(Sim& sim, uint8_t player) {
    uint32_t cart = 0;
    if (sim.stance(player, Faction::Athens) == Stance::Enemy && !sim.truce_on())
        for (const auto& [id, u] : sim.units())
            if (u.kind == UnitKind::Trader && u.hp > 0 && !sim.untouchable(u) && (u.cargo > 0 || u.timber > 0) && sim.player(u.owner)->faction == Faction::Athens) {
                cart = id;
                break;
            }
    std::erase_if(raiders_, [&](uint32_t id) {
        const auto it = sim.units().find(id);
        const bool gone = it == sim.units().end() || it->second.hp <= 0;
        if (gone || !cart) dispatched_.erase(id);  // back to the army
        return gone || !cart;
    });
    if (!cart) return;
    for (const auto& [id, u] : sim.units()) {
        if (raiders_.size() >= 2) break;
        if (u.owner == player && u.hp > 0 && u.kind == UnitKind::Runner && !dispatched_.count(id)) raiders_.push_back(id), dispatched_.insert(id);
    }
    Command c;
    c.type = Command::Type::AttackMove;
    c.target = sim.units().at(cart).pos;
    c.units = raiders_;
    if (!c.units.empty()) sim.command(player, c);
}

void Bot::thebes_escorts(Sim& sim, uint8_t player) {
    for (auto it = escorts_.begin(); it != escorts_.end();) {  // its cart is gone (or so is it): back to the army
        const auto u = sim.units().find(*it);
        if (u == sim.units().end() || !u->second.escort) dispatched_.erase(*it), it = escorts_.erase(it);
        else ++it;
    }
    size_t shields = 0;  // half of them walk with carts, the rest stay with the army
    for (const auto& [id, u] : sim.units()) shields += u.owner == player && u.kind == UnitKind::Shieldwall && u.hp > 0;
    if (escorts_.size() >= (shields + 1) / 2) return;
    for (const auto& [cart, t] : sim.units()) {
        if (t.owner != player || t.kind != UnitKind::Trader || t.hp <= 0) continue;
        bool guarded = false;
        for (uint32_t id : escorts_) guarded |= sim.units().at(id).escort == cart;
        if (guarded) continue;
        uint32_t near = 0;
        float best = 1e9f;
        for (const auto& [id, u] : sim.units()) {
            if (u.owner != player || u.kind != UnitKind::Shieldwall || u.hp <= 0 || u.escort || answerers_.count(id)) continue;  // (not one sent after a raider)
            if (distance(u.pos, t.pos) < best) best = distance(u.pos, t.pos), near = id;
        }
        if (!near) return;
        Command c;
        c.type = Command::Type::Escort;
        c.building = cart;
        c.units = {near};
        if (sim.command(player, c) != CommandResult::Ok) continue;
        escorts_.insert(near), dispatched_.insert(near);
        for (Wave& w : waves_) w.anchors.erase(std::remove(w.anchors.begin(), w.anchors.end(), near), w.anchors.end());
        for (auto& [beacon, squad] : beacon_squads_) squad.erase(near);
        star_squad_.erase(near);
        return;  // one order per thought
    }
}

// The first bar goes to a Ballista; after that a tower or two, out on the side the Spartan comes from.
void Bot::thebes_tower(Sim& sim, uint8_t player) {
    const Player& p = *sim.player(player);
    int ballistas = 0;
    for (const auto& [id, u] : sim.units()) ballistas += u.owner == player && u.kind == UnitKind::Ballista && u.hp > 0;
    tower_wanted_ = sim.config().economy.tiered && towers_raised_ < 2 && ballistas > 0 && p.adamant > 0;
    if (!tower_wanted_) return;
    const Vec2 home = sim.map().start("thebes");
    const Vec2 toward = normalized(sim.map().start("sparta") - home);
    for (int i = 0; i < 8; ++i) {
        const float aside = float((i + 1) / 2) * (i % 2 ? 9.0f : -9.0f);
        Command c;
        c.type = Command::Type::Build;
        c.building = uint32_t(BuildingKind::Tower);
        c.target = sim.map().nearest_walkable(home + toward * 22.0f + Vec2{-toward.y, toward.x} * aside);
        const CommandResult r = sim.command(player, c);
        if (r == CommandResult::Ok) ++towers_raised_, tower_wanted_ = false;
        if (r != CommandResult::Invalid) return;  // (Invalid: something stands there, try beside it)
    }
}

// A Theban unit goes to the Workshop that has Arms while Thebes hold few: an Arm stands in for the wood of a troop.
void Bot::thebes_arms(Sim& sim, uint8_t player) {
    const Player& p = *sim.player(player);
    auto release = [&] {
        if (arms_runner_) dispatched_.erase(arms_runner_);  // back to the army
        arms_runner_ = 0;
    };
    const bool refused = !sim.trade_open(Faction::Athens, Faction::Thebes);
    const int price = refused ? sim.config().athens.smuggled_arm_price : sim.workshop_arm_price();
    const bool owed = sim.pact().state == PactState::Running && sim.pact().kind == PactKind::Arms;  // a pact wants them fetched
    if (!sim.has_athens() || p.arms >= (refused ? sim.config().doctrine.arms_cost : owed ? sim.config().athens.theban_arms_cap : 3) || p.bronze < (sim.config().economy.scarce ? 2 : 80) + price) return release();
    const Building* shop = nullptr;
    for (const auto& [id, b] : sim.buildings())
        if (b.kind == BuildingKind::Workshop && b.hp > 0 && b.build_left <= 0 && b.stock > 0) shop = &b;
    if (refused ? !sim.shop_open() : !shop) return release();
    const Vec2 counter = refused ? sim.shop().pos : shop->pos + Vec2{2.0f, 0};
    const Unit* u = nullptr;
    if (auto it = sim.units().find(arms_runner_); it != sim.units().end() && it->second.hp > 0 && it->second.owner == player) u = &it->second;
    if (!u)
        for (const auto& [id, o] : sim.units())  // a runner no other errand holds: the waves must not call it back
            if (o.owner == player && o.hp > 0 && o.kind == UnitKind::Runner && !dispatched_.count(id)) { u = &o; break; }
    if (!u) return;
    arms_runner_ = u->id;
    dispatched_.insert(u->id);
    Command c;
    c.type = Command::Type::Move;
    c.units = {u->id};
    c.target = counter;
    sim.command(player, c);
}

// The Gorgon's eye is stirring: everyone stops until it shuts.
void Bot::hold_still(Sim& sim, uint8_t player) {
    Command halt;
    halt.type = Command::Type::Stop;
    for (const auto& [id, u] : sim.units())
        if (u.owner == player && u.hp > 0 && !u.braced && u.stone <= 0) {
            halt.units.push_back(id);
            if (halt.units.size() == tuning::kMaxCommandUnits) sim.command(player, halt), halt.units.clear();
        }
    if (!halt.units.empty()) sim.command(player, halt);
}

bool Bot::pact_wants(const Sim& sim, uint8_t player, PactTask task) {
    for (const auto& d : sim.deals())
        if (d.active && d.target == player && d.terms.task == task) return true;
    return false;
}

// ---- Pacts: a bot takes any it is offered -----------

void Bot::answer_deals(Sim& sim, uint8_t player) {
    for (const auto& d : sim.deals()) {
        if (d.target != player || d.active) continue;
        Command c;
        c.type = Command::Type::Power;
        c.building = kDealAccept;
        sim.command(player, c);
        return;
    }
}

// ---- Gods: wait for Devotion, then use whatever hinders the side that is winning -------------------------------------

void Bot::think_gods(Sim& sim, uint8_t player) {
    if (clock_ < next_decision_) return;
    next_decision_ = clock_ + 2.0;
    const bool grace = clock_ < 90.0;  // the first minute and a half belong to the build-up
    const Player* me = sim.player(player);
    uint32_t hero_id = 0;
    Vec2 hero_pos{};
    bool hero_alive = false;
    for (const auto& [id, h] : sim.heroes())
        if (h.alive) hero_id = id, hero_pos = h.pos, hero_alive = true;
    // Whoever leads is the one to hinder: any of the four playing sides.
    Faction leader = Faction::Sparta;
    for (const Faction f : {Faction::Thebes, Faction::Athens, Faction::Merchants})
        if (sim.kleos(f) > sim.kleos(leader)) leader = f;
    const auto leads = [&](const Unit& u) { const Player* o = sim.player(u.owner); return o && o->faction == leader; };
    // Where the leader's units cluster (anyone's, when the Spartan leads): the unit with the most neighbours within 14 m.
    Vec2 crowd{};
    int best = 0;
    for (const auto& [id, u] : sim.units()) {
        if (leader != Faction::Sparta && !leads(u)) continue;
        int n = 0;
        for (const auto& [id2, v] : sim.units()) n += u.hp > 0 && v.hp > 0 && distance(u.pos, v.pos) <= 14.0f;
        if (n > best) best = n, crowd = u.pos;
    }
    if (grace) return;
    // Patron: whoever is last is offered a task with a boon, so the help goes where the match needs it (any of the four).
    bool patron = false;
    for (const auto& d : sim.deals()) patron |= d.from_gods;
    if (!patron && clock_ >= next_patron_ && me->devotion >= 90) {
        const Faction seats[] = {Faction::Sparta, Faction::Thebes, Faction::Athens, Faction::Merchants};  // the order of kDealOffer
        uint32_t last = 0;
        for (uint32_t i = 1; i < 4; ++i)
            if (sim.kleos(seats[i]) < sim.kleos(seats[last])) last = i;
        Command dc;
        dc.type = Command::Type::Power;
        dc.building = kDealOffer + last;
        if (sim.command(player, dc) == CommandResult::Ok) {
            next_patron_ = clock_ + 90.0;
            return;
        }
    }
    if (clock_ < next_power_) return;  // a breath between acts, so that each one is noticed

    // What could be done right now, and where. Targeted powers aim where the leader is busy.
    const bool sparta_ahead = leader == Faction::Sparta;
    const auto hh = sim.heroes().find(hero_id);
    const bool hero_up = hero_alive && hh != sim.heroes().end() && !in_maze(hero_pos);
    const bool hero_below = hero_alive && in_maze(hero_pos);
    const Vec2 hero_vel = hero_up ? hh->second.vel : Vec2{};
    std::vector<std::pair<Power, Vec2>> options;
    const auto may = [&](bool when, Power pw, Vec2 at = {}) {
        if (when) options.push_back({pw, at});
    };
    if (hero_below) {
        may(sparta_ahead, Power::Turn);       // shut him in and move the ways
        may(sparta_ahead, Power::Mislead);    // a whisper that points him at the Minotaur
        may(sparta_ahead, Power::WakeMinotaur);
        may(!sparta_ahead, Power::Guide);     // behind, and in the dark: show him the way
    }
    if (sparta_ahead && hero_up) {
        bool shrine_near = false, beast_near = false;
        for (const auto& [sid, sh] : sim.shrines()) shrine_near |= distance(sh.pos, hero_pos) <= 10.0f && sh.cooldown <= 0;
        for (const auto& [bid, b] : sim.beasts()) beast_near |= b.hp > 0 && distance(b.pos, hero_pos) <= 40.0f;
        const Vec2 ahead = hero_pos + hero_vel * (sim.config().gods.warn_s * 0.5f);  // part of the way ahead of him
        may(true, Power::GiantHunt, hero_pos);
        may(true, Power::LameFoot);
        may(true, Power::MarketFever);
        may(true, Power::Smite, ahead);
        may(true, Power::Earthquake, ahead);
        may(true, Power::Summon, hero_pos + Vec2{18.0f, 0});
        may(true, Power::CastBelow, hero_pos);
        may(shrine_near, Power::SealShrines);
        may(beast_near, Power::RouseBeasts);
        if (length(hero_vel) > 3.0f) {  // change the ground under him: a crag across the way he is running
            const Vec2 across = hero_pos + normalized(hero_vel) * (length(hero_vel) * sim.config().gods.warn_s + 8.0f);
            may(clock_ >= next_reshape_, Power::RaiseCrag, across);
            may(clock_ >= next_reshape_, Power::River, across);
        }
    } else if (!sparta_ahead) {
        const bool army = best >= (leader == Faction::Merchants ? 1 : 3);
        may(true, Power::MarketFever);
        may(true, Power::BadHarvest);
        may(true, Power::Stillness);
        may(best >= 4, Power::LameFoot);
        may(army, Power::GiantCrush, crowd);
        may(army, Power::GiantHunt, crowd);
        may(army, Power::Smite, crowd);
        may(army, Power::Earthquake, crowd);
        may(army, Power::Summon, crowd + Vec2{12.0f, 0});
        may(best >= 4, Power::CastBelow, crowd);
        may(army && clock_ >= next_reshape_, Power::River, crowd);
        may(army && clock_ >= next_reshape_, Power::RaiseCrag, crowd);
    }
    // A pass is cleft where the action is, through whatever ridge stands nearest: the ore it lays bare is worth a fight.
    const Vec2 action = best > 0 ? crowd : hero_pos;
    if ((best > 0 || hero_alive) && clock_ >= next_pass_)
        for (int i = 0; i < 40; ++i) {
            const Vec2 at = action + Vec2{noise(), noise()} * 90.0f;
            if (sim.can_terraform(Power::Pass, at)) {
                options.push_back({Power::Pass, at});
                break;
            }
        }
    // The one not used for longest goes first, and dear ones are saved for: otherwise the cheap powers, always affordable,
    // are all anyone ever sees.
    std::stable_sort(options.begin(), options.end(), [&](const auto& a, const auto& b) { return used_[size_t(a.first)] < used_[size_t(b.first)]; });
    for (const auto& [pw, at] : options) {
        Command c;
        c.type = Command::Type::Power;
        c.building = uint32_t(pw);
        c.target = at;
        const CommandResult r = sim.command(player, c);
        if (r == CommandResult::Ok) {
            used_[size_t(pw)] = clock_;
            saving_since_ = 0;
            next_power_ = clock_ + 18.0;
            if (pw == Power::RaiseCrag || pw == Power::River) next_reshape_ = clock_ + 90.0;  // they stay for the match
            if (pw == Power::Pass) next_pass_ = clock_ + 180.0;
            return;
        }
        if (r == CommandResult::CannotAfford) {
            if (saving_since_ <= 0) saving_since_ = clock_;
            if (clock_ - saving_since_ < 60.0) return;  // hold on for it
            used_[size_t(pw)] = clock_;                 // waited long enough: something else
            saving_since_ = 0;
            return;
        }
    }
}

// ---- Merchants: keep a ship or two at sea, hire guards once the shop has something worth taking -------------------

void Bot::think_merchants(Sim& sim, uint8_t player) {
    if (clock_ < next_decision_) return;
    next_decision_ = clock_ + 3.0;
    auto act = [&](MerchantAction a, float x = 0, float y = 0) {
        Command c;
        c.type = Command::Type::Trade;
        c.building = uint32_t(a);
        c.target = {x, y};
        return sim.command(player, c) == CommandResult::Ok;
    };
    // Prices follow the race: the side that leads pays a little more (the merchants like a close game), and a Spartan about to win
    // is refused upgrades altogether; weapons cost extra once everyone has had time to shop.
    {
        const int s = sim.kleos(Faction::Sparta), th = sim.kleos(Faction::Thebes), goal = sim.config().kleos_goal;
        auto price = [&](int group, int pct) { act(MerchantAction::SetPrice, float(group), float(pct)); };
        price(1, s > th + 10 ? 125 : 100);
        price(2, th > s + 10 ? 125 : 100);
        price(3, sim.season() >= 3 ? 115 : 100);
        price(4, 100);
        price(5, std::min(sim.kleos(Faction::Thebes), sim.kleos(Faction::Athens)) > sim.kleos(Faction::Merchants) ? 130 : 100);  // trailing both: take more at the dock
        act(MerchantAction::Withhold, 3.0f, s >= goal * 8 / 10 && s > th ? 1.0f : 0.0f);
    }
    // A pact to raise caravans or guards is met by raising them, whatever the till holds.
    if (pact_wants(sim, player, PactTask::Raise) && sim.merchant().guards < sim.config().merchants.max_guards)
        act(MerchantAction::Guard, 1.0f);  // (a cutthroat: the cheaper)
    if (sim.shop().till >= 150 && sim.merchant().guards < 3 && act(MerchantAction::Guard, sim.merchant().guards == 1 ? 1.0f : 0.0f)) return;
    // Lend to a city that has run short (it chooses whether to take it).
    for (size_t i = 0; i < sim.player_count(); ++i) {
        const Player& city = *sim.player(uint8_t(i));
        if ((city.faction == Faction::Thebes || city.faction == Faction::Athens) && city.bronze < 6 && sim.player(player)->bronze >= 2 * sim.config().loan.silver)
            act(MerchantAction::Lend, city.faction == Faction::Thebes ? 1.0f : 2.0f);
    }
    // Silver to spare: supply whichever city is further behind, so the leader has company
    if (sim.player(player)->bronze >= sim.config().merchants.import_cost * 2)
        act(MerchantAction::Import, sim.kleos(Faction::Thebes) <= sim.kleos(Faction::Athens) ? 1.0f : 2.0f);
    act(MerchantAction::Ship);
    if (sim.player(player)->bronze >= sim.festival_price() + 100) act(MerchantAction::Festival);  // Silver to spare
    if (sim.player(player)->bronze >= 100) act(MerchantAction::Caravan);  // a caravan or two keep the posts and the port busy
    // Raw ore: ship one in while there is a Craftsman to take it, and sell the bar it makes to whoever can pay.
    if (sim.craftsman() && sim.merchant().ore_at_dock == 0 && sim.player(player)->adamant < 2 && sim.player(player)->bronze >= sim.config().adamant.ore_price + 40)
        act(MerchantAction::Ore);
    // The sacred fire: buy one while Thebes has ore waiting in their forge to smelt on it.
    bool firing = sim.merchant().fire_at_dock || sim.merchant().fire_due > 0;
    for (const auto& [id, u] : sim.units()) firing |= u.owner == player && u.hp > 0 && (u.fire > 0 || u.bar);
    const Building* forge = theban_forge(sim);
    // Asked for it by Thebes, they buy as soon as they can pay.
    const bool asked = sim.merchant().fire_asked;
    if (!firing && forge && forge->fire <= 0 && sim.trade_open(Faction::Merchants, Faction::Thebes) &&
        (asked ? sim.player(player)->bronze >= sim.config().adamant.fire_price
               : forge->ore_thebes > 0 && sim.player(player)->adamant < 2 && sim.player(player)->bronze >= sim.config().adamant.fire_price + 40))
        act(MerchantAction::Fire);
    if (sim.player(player)->adamant > 0) {
        const float first = sim.kleos(Faction::Thebes) <= sim.kleos(Faction::Athens) ? 1.0f : 2.0f;
        if (!act(MerchantAction::SellBar, first)) act(MerchantAction::SellBar, 3.0f - first);
    }
    route_caravans(sim, player);
}

// Idle caravans are sent out, one kind of goods each while there are places to fetch them: Athenian Grain, Theban timber,
// then a trade post. Each runs to the port and back.
void Bot::route_caravans(Sim& sim, uint8_t player) {
    std::vector<uint32_t> farms, mills, posts;
    for (const auto& [id, b] : sim.buildings()) {
        if (b.hp <= 0 || b.build_left > 0 || b.owner >= sim.player_count()) continue;
        const Faction f = sim.player(b.owner)->faction;
        if (!sim.trade_open(Faction::Merchants, f)) continue;
        if (b.kind == BuildingKind::Farm && f == Faction::Athens) farms.push_back(id);
        if (b.kind == BuildingKind::Sawmill && f == Faction::Thebes) mills.push_back(id);
    }
    uint32_t fire_runner = 0;
    // One caravan fetches any raw ore shipped in; with none to fetch it goes back to goods.
    const uint32_t shop = sim.craftsman();
    const bool ore_coming = sim.merchant().ore_at_dock > 0 || sim.merchant().ore_due > 0;
    bool fetching = false;
    for (const auto& [id, u] : sim.units())
        fetching |= u.owner == player && u.hp > 0 && u.kind == UnitKind::Trader && (u.ore || (u.route[1] == Sim::kOreRun && ore_coming));
    // ... and one takes the sacred fire to the Theban forge whenever one has been bought.
    const Building* forge = theban_forge(sim);
    const bool fire_coming = sim.merchant().fire_at_dock || sim.merchant().fire_due > 0;
    for (const auto& [id, u] : sim.units())
        if (u.owner == player && u.hp > 0 && u.kind == UnitKind::Trader && u.route[1] == Sim::kFireRun && (fire_coming || u.fire > 0 || u.bar || (forge && (forge->fire > 0 || forge->bars_merchants > 0)))) fire_runner = id;
    int n = 0;
    for (const auto& [id, u] : sim.units()) {
        if (u.owner != player || u.kind != UnitKind::Trader || u.hp <= 0) continue;
        const int slot = n++;
        if (id == offering_cart_ || id == hand_) continue;
        if ((u.ore && u.route[1] == Sim::kOreRun) || u.bar || u.fire > 0 || id == fire_runner) continue;
        if (forge && (fire_coming || forge->bars_merchants > 0) && !fire_runner && !u.ore && sim.trade_open(Faction::Merchants, Faction::Thebes)) {
            fire_runner = id;
            Command c;
            c.type = Command::Type::Move;
            c.units = {id};
            c.target = forge->pos;
            sim.command(player, c);
            continue;
        }
        if (shop && (u.ore || (ore_coming && !fetching && u.cargo == 0 && u.timber == 0))) {
            fetching = true;
            Command c;
            c.type = Command::Type::Move;
            c.units = {id};
            c.target = sim.place_pos(shop);
            sim.command(player, c);
            continue;
        }
        const bool done = (u.route[1] == Sim::kOreRun && !ore_coming) || u.route[1] == Sim::kFireRun;
        if (!done && (u.route[0] || u.order != Unit::Order::Idle)) continue;
        Vec2 to{};
        bool have = false;
        if (slot % 3 == 0 && !farms.empty()) to = sim.buildings().at(farms.front()).pos, have = true;
        else if (slot % 3 == 1 && !mills.empty()) to = sim.buildings().at(mills.front()).pos, have = true;
        else {
            float best = 0;
            for (const TradePost& tp : sim.posts()) {
                const float d = distance(u.pos, tp.pos);
                if (!have || d < best) to = tp.pos, best = d, have = true;
            }
        }
        if (!have) continue;
        Command c;
        c.type = Command::Type::Move;
        c.units = {id};
        c.target = to;
        sim.command(player, c);
    }
}

// ---- Thebes at the shop: drills and upgrades, bought by sending one unit there ----------------------------------------

void Bot::thebes_shop(Sim& sim, uint8_t player) {
    const Player& p = *sim.player(player);
    if (!sim.shop().exists() || !sim.shop_open()) return;
    static const Item kWishes[] = {Item::ShieldwallDrill, Item::ForcedMarch, Item::BronzePlates, Item::BruteDrill};
    const double keep = double(100 - sim.standing_pct(player)) / 100.0;
    const Item* wish = nullptr;
    for (const Item& w : kWishes) {
        const ItemInfo* it = item_info(uint32_t(w));
        if (!it) continue;
        const int level = p.upgrades[size_t(w)];
        if (level >= it->max_level || sim.season() < it->min_season[level]) continue;
        if ((w == Item::ShieldwallDrill || w == Item::BruteDrill) && (sim.config().economy.scarce || (!sim.in_buildup() && !sim.config().economy.tiered))) continue;
        if (p.bronze >= (sim.config().economy.scarce ? std::max(1, it->cost[level] / 12) + 6.0 : it->cost[level] * keep + 40.0)) {  // keep a little for units
            wish = &w;
            break;
        }
    }
    if (!wish) {  // nothing to buy: the buyer goes home and joins the next wave
        if (buyer_) dispatched_.erase(buyer_);
        buyer_ = 0;
        return;
    }
    Command buy;
    buy.type = Command::Type::Buy;
    buy.building = uint32_t(*wish);
    const CommandResult r = sim.command(player, buy);
    if (r != CommandResult::OutOfReach) return;  // bought (or refused for another reason): nothing to walk for
    if (buyer_ && sim.units().count(buyer_) == 0) buyer_ = 0;
    if (!buyer_)
        for (const auto& [id, u] : sim.units())
            if (u.owner == player && u.kind == UnitKind::Runner && u.hp > 0 && !dispatched_.count(id)) {
                buyer_ = id;
                dispatched_.insert(id);
                break;
            }
    if (buyer_) {
        Command mv;
        mv.type = Command::Type::Move;
        mv.target = sim.shop().pos;
        mv.units = {buyer_};
        sim.command(player, mv);
    }
}

// Tiered economy: a Sawmill first (wood), the blueprints are bought in thebes_shop, then a Barracks and a Pit once they are on offer.
void Bot::thebes_build(Sim& sim, uint8_t player) {
    const Player& p = *sim.player(player);
    int count[16] = {};
    int workers = 0;
    Vec2 anchor = sim.map().start("thebes");
    for (const auto& [id, b] : sim.buildings())
        if (b.owner == player && b.hp > 0) ++count[int(b.kind) & 15], anchor = b.pos;
    for (const auto& [id, u] : sim.units()) workers += u.owner == player && u.kind == UnitKind::Worker && u.hp > 0;
    BuildingKind want = BuildingKind::ToothField;
    bool any = false;
    const EconomyConfig& ec = sim.config().economy;
    auto has = [&](int bronze, int wood) { return p.bronze >= bronze && p.wood >= wood; };
    // (No blueprints in the scarce economy.)
    const bool may_barracks = ec.scarce || p.upgrades[size_t(Item::ShieldwallDrill)];
    const bool may_pit = ec.scarce || p.upgrades[size_t(Item::BruteDrill)];
    const TanneryConfig& tc = sim.config().tannery;
    bool corinth_plays = false, athens_plays = false;
    for (size_t i = 0; i < sim.player_count(); ++i) {
        corinth_plays |= sim.player(uint8_t(i))->faction == Faction::Merchants;
        athens_plays |= sim.player(uint8_t(i))->faction == Faction::Athens;
    }
    if (count[int(BuildingKind::ToothField)] == 0 && (sim.free_build(player, BuildingKind::ToothField) || has(ec.scarce ? 6 : 90, ec.field_wood))) any = true;  // nothing trains without one
    else if (count[int(BuildingKind::Tannery)] == 0 && p.pelts > 0 && ec.tiered && has(tc.tannery_bronze, tc.tannery_wood)) want = BuildingKind::Tannery, any = true;
    else if (count[int(BuildingKind::Sawmill)] == 0 && workers >= 2 && (sim.free_build(player, BuildingKind::Sawmill) || has(ec.sawmill_bronze, 0))) want = BuildingKind::Sawmill, any = true;
    else if (count[int(BuildingKind::Barracks)] == 0 && may_barracks && has(ec.barracks_bronze, ec.barracks_wood)) want = BuildingKind::Barracks, any = true;
    else if (count[int(BuildingKind::Pit)] == 0 && may_pit && has(ec.pit_bronze, ec.pit_wood) && (!ec.scarce || count[int(BuildingKind::Barracks)] > 0)) want = BuildingKind::Pit, any = true;
    else if (ec.scarce && count[int(BuildingKind::Forge)] == 0 && count[int(BuildingKind::Barracks)] > 0 && corinth_plays && has(ec.forge_bronze, ec.forge_wood)) want = BuildingKind::Forge, any = true;
    // (The doctrines are bought with Athens' Arms, so the Library is for a match they are in.)
    else if (ec.scarce && count[int(BuildingKind::Library)] == 0 && count[int(BuildingKind::Barracks)] > 0 && athens_plays && has(ec.library_bronze, ec.library_wood)) want = BuildingKind::Library, any = true;
    // (The first Tannery is worth Kleos, so it goes up once the town stands, pelts or no pelts.)
    else if (ec.scarce && count[int(BuildingKind::Tannery)] == 0 && count[int(BuildingKind::Barracks)] > 0 && sim.population(player) >= 14 && has(tc.tannery_bronze, tc.tannery_wood)) want = BuildingKind::Tannery, any = true;
    else if (count[int(BuildingKind::Sawmill)] == 1 && workers >= 6 && has(ec.scarce ? 10 : 200, 0)) want = BuildingKind::Sawmill, any = true;
    // Scarce: hold the fighters back until the wood and the spear house stand.
    saving_ = ec.scarce && workers >= 2 && (count[int(BuildingKind::Sawmill)] == 0 || (count[int(BuildingKind::Barracks)] == 0 && workers >= 3));
    if (ec.scarce && p.arms < sim.config().doctrine.arms_cost && sim.population(player) >= 12 && p.bronze < 2 * sim.config().athens.arm_price + 4)  // an army stands: put the price of two Arms by
        for (const auto& [id, b] : sim.buildings()) saving_ |= b.kind == BuildingKind::Workshop && b.hp > 0 && b.stock > 0;
    for (size_t i = 0; i < sim.player_count(); ++i) {  // and put silver by for what the Spartan is selling
        const Player& s = *sim.player(uint8_t(i));
        if (s.faction != Faction::Sparta || !ec.scarce || sim.population(player) < 8) continue;
        saving_ |= (s.adamant > 0 && p.bronze < sim.config().adamant.price) || (s.pelts > 0 && p.bronze < sim.config().tannery.pelt_price);
    }
    if (ec.scarce && p.adamant > 0 && count[int(BuildingKind::Pit)] > 0 && p.bronze < sim.price_of(UnitKind::Brute, false).silver) saving_ = true;  // a bar waits: put a Brute's silver by
    if (!any) return;
    for (int i = 0; i < 8; ++i) {
        Command c;
        c.type = Command::Type::Build;
        c.building = uint32_t(want);
        const float ang = float(i) * 0.9f + float(sow_counter_);
        c.target = sim.map().nearest_walkable(anchor + Vec2{std::cos(ang), std::sin(ang)} * 9.0f);
        if (sim.command(player, c) == CommandResult::Ok) return;
    }
}

// Workers only do what they are told, so a bot tells them: one to each site going up, the rest to the Farms, or to the
// mines with a third of them on wood.
void Bot::task_workers(Sim& sim, uint8_t player) {
    const Player& p = *sim.player(player);
    const EconomyConfig& ec = sim.config().economy;
    std::vector<const Unit*> workers;
    std::map<uint32_t, int> on;  // Workers tasked to each job
    for (const auto& [id, u] : sim.units())
        if (u.owner == player && u.kind == UnitKind::Worker && u.hp > 0 && !work_hands_.count(id)) workers.push_back(&u), ++on[u.job];
    auto send = [&](const Unit& u, Vec2 to) {
        Command c;
        c.type = Command::Type::Move;
        c.units = {u.id};
        c.target = to;
        sim.command(player, c);
    };
    for (const auto& [id, b] : sim.buildings()) {
        if (b.owner != player || b.hp <= 0 || b.build_left <= 0 || on[id] > 0) continue;
        const Unit* pick = nullptr;
        auto rank = [&](const Unit& u) { return distance(u.pos, b.pos) + (u.job ? 1000.0f : 0.0f); };  // the idle before the busy
        for (const Unit* u : workers)
            if (!pick || rank(*u) < rank(*pick)) pick = u;
        if (pick) {
            --on[pick->job], ++on[id];
            send(*pick, b.pos);
            return;  // one order per thought: the next look sees it
        }
    }
    auto finished = [&](uint32_t job, BuildingKind kind) {
        const auto it = sim.buildings().find(job);
        return it != sim.buildings().end() && it->second.kind == kind && it->second.build_left <= 0 && it->second.hp > 0;
    };
    // The nearest of this kind of place with room for another Worker.
    auto open_building = [&](const Unit& u, BuildingKind kind, int room) {
        const Building* best = nullptr;
        for (const auto& [id, b] : sim.buildings())
            if (b.owner == player && b.hp > 0 && b.kind == kind && b.build_left <= 0 && on[id] < room && (!best || distance(u.pos, b.pos) < distance(u.pos, best->pos))) best = &b;
        return best;
    };
    auto open_mine = [&](const Unit& u) {
        const Node* best = nullptr;
        for (const auto& [id, n] : sim.nodes())
            if (n.owner == Faction::Thebes && on[id] < tuning::kWorkersPerMine && (!best || distance(u.pos, n.pos) < distance(u.pos, best->pos))) best = &n;
        return best;
    };
    int cutting = 0;
    for (const Unit* u : workers) cutting += finished(u->job, BuildingKind::Sawmill);
    const bool short_of_wood = ec.scarce ? cutting < int(workers.size() + 1) / 3 : ec.tiered && p.wood < p.bronze * 0.6 + 40.0;
    for (const Unit* u : workers) {
        const bool idle = u->job == 0 && u->order == Unit::Order::Idle;
        if (p.faction == Faction::Athens) {
            const auto shop = sim.buildings().find(sim.craftsman());
            const bool ore = shop != sim.buildings().end() && shop->second.ore_thebes + shop->second.ore_merchants > 0;
            const bool at_shop = shop != sim.buildings().end() && u->job == shop->first;
            if (ore && !at_shop && on[shop->first] < sim.config().adamant.craftsman_workers) {  // the bar comes before the Grain
                send(*u, shop->second.pos), ++on[shop->first];
                return;
            }
            if (!idle && !(at_shop && !ore)) continue;
            if (const Building* farm = open_building(*u, BuildingKind::Farm, sim.config().athens.workers_per_farm)) send(*u, farm->pos), ++on[farm->id];
            continue;
        }
        // A fire in the forge and ore to smelt on it: hands to the forge while it burns, and back to work after.
        const Building* forge = theban_forge(sim);
        const bool fire_here = forge && forge->fire > 0 && forge->ore_thebes > 0;
        if (forge && forge->ore_thebes > 0 && forge->fire <= 0 && !sim.merchant().fire_asked) {  // ore and no fire: ask Corinth
            Command ask;
            ask.type = Command::Type::Trade;
            ask.building = kAskFireAct;
            sim.command(player, ask);
        }
        if (fire_here && u->job != forge->id && on[forge->id] < sim.config().adamant.forge_workers) {
            send(*u, forge->pos), ++on[forge->id];
            return;
        }
        if (forge && u->job == forge->id) {
            if (fire_here) continue;
            if (const Node* mine = open_mine(*u)) send(*u, mine->pos), ++on[mine->id];
            continue;
        }
        const bool mining = sim.nodes().count(u->job) > 0;
        if (!idle && !(mining && short_of_wood)) continue;
        if (short_of_wood)
            if (const Building* mill = open_building(*u, BuildingKind::Sawmill, ec.workers_per_sawmill)) {
                send(*u, mill->pos), ++on[mill->id];
                return;  // one miner to the saws at a time
            }
        if (!idle) continue;
        if (const Node* mine = open_mine(*u)) send(*u, mine->pos), ++on[mine->id];
        else if (const Building* mill = open_building(*u, BuildingKind::Sawmill, ec.workers_per_sawmill)) send(*u, mill->pos), ++on[mill->id];
    }
}

// A city takes Corinth's loan when it is short of Silver and has a Trader out to earn it back with.
void Bot::take_loan(Sim& sim, uint8_t player) {
    const Player& p = *sim.player(player);
    if (sim.loan(p.faction).state != LoanState::Offered || p.bronze >= 8) return;
    for (const auto& [id, u] : sim.units()) {
        if (u.owner != player || u.kind != UnitKind::Trader || u.hp <= 0) continue;
        Command c;
        c.type = Command::Type::Trade;
        c.building = kLoanAct;
        sim.command(player, c);
        return;
    }
}

// Traders only run the routes they are given, so a bot gives them: Athens' carry Grain from a Farm, or one goes for
// timber when a forge is bare; Thebes' first buys Athenian Grain, the next works the Exchange or a post.
void Bot::route_traders(Sim& sim, uint8_t player) {
    using Place = Sim::PlaceKind;
    const Player& p = *sim.player(player);
    const AthensConfig& a = sim.config().athens;
    bool bare_forge = false;
    for (const auto& [id, b] : sim.buildings())
        bare_forge |= b.kind == BuildingKind::Workshop && b.owner == player && b.hp > 0 && b.build_left <= 0 && b.timber <= 0 && (b.input >= a.grain_per_arm || b.stock > 0);
    bare_forge |= sim.pact().state == PactState::Running && sim.pact().kind == PactKind::Timber;
    // Thebes sell wood that is piling up, while Athens can pay and have a Workshop short of it.
    bool sell_wood = false;
    if (p.faction == Faction::Thebes && p.wood >= a.timber_reserve + 2 && sim.trade_open(Faction::Thebes, Faction::Athens))
        for (const auto& [id, b] : sim.buildings())
            sell_wood |= b.kind == BuildingKind::Workshop && b.hp > 0 && b.build_left <= 0 && b.timber < a.timber_wanted && sim.player(b.owner)->faction == Faction::Athens &&
                         sim.player(b.owner)->bronze >= a.timber_silver_kept + a.timber_price;
    // Thebes: one Trader runs raw ore while there is any to carry: a couple banked in the forge for the sacred fire,
    // the rest to Athens' Craftsman.
    uint32_t ore_runner = 0, shop = 0;
    if (p.faction == Faction::Thebes) {
        const Building* forge = theban_forge(sim);
        const uint32_t craftsman = sim.trade_open(Faction::Thebes, Faction::Athens) ? sim.craftsman() : 0;
        shop = forge && (forge->ore_thebes < 2 || !craftsman) ? forge->id : craftsman;
    }
    if (shop)
        for (const auto& [id, u] : sim.units()) {
            if (u.owner != player || u.kind != UnitKind::Trader || u.hp <= 0) continue;
            if (u.ore || (u.route[1] == Sim::kOreRun && sim.ore_at_mines() > 0)) {
                ore_runner = id;
                break;
            }
            if (!ore_runner && sim.ore_at_mines() > 0 && u.cargo == 0 && u.timber == 0) ore_runner = id;
        }
    int n = 0;
    for (const auto& [id, u] : sim.units()) {
        if (u.owner != player || u.kind != UnitKind::Trader || u.hp <= 0 || id == offering_cart_ || id == hand_) continue;
        if (id == ore_runner) {
            if (u.route[1] != Sim::kOreRun || (!u.ore && u.route[0] != shop)) {
                Command c;
                c.type = Command::Type::Move;
                c.units = {id};
                c.target = sim.place_pos(shop);
                sim.command(player, c);
            }
            continue;
        }
        const int k = n++;
        const bool hauling = pact_wants(sim, player, PactTask::Cargo);
        const bool on_road = u.route[0] && u.route[1] && Place(u.kinds[0]) == Place::Post && Place(u.kinds[1]) != Place::Port;
        if ((u.cargo > 0 || u.timber > 0) && u.route[0] && !(hauling && on_road)) continue;  // finish the run first
        // The road between a post and the Exchange pays for the walking: the Traders past those with other work run it.
        // (Scarce economy only: a couple of silver is nothing in classic money.)
        // A pact for cargo wants loads delivered, and the road back and forth delivers none: everyone to the port runs.
        const bool road = !hauling && sim.config().economy.scarce && sim.shop().exists() && (p.faction == Faction::Athens ? k >= 2 : k >= 1 && !(k == 1 && sim.pact().state == PactState::Running && sim.pact().kind == PactKind::Grain));
        if (road) {
            if (u.route[0] && Place(u.kinds[0]) == Place::Post && Place(u.kinds[1]) == Place::Exchange) continue;
            if (const uint32_t post = sim.nearest_place(player, Place::Post, u.pos)) {
                Command c;
                c.type = Command::Type::Move;
                c.units = {id};
                c.target = sim.place_pos(post);
                sim.command(player, c);
                c.target = sim.shop().pos;
                c.building = 1;  // (the second end, as Shift does)
                sim.command(player, c);
                continue;
            }
        }
        std::vector<Place> wants;
        if (p.faction == Faction::Athens) {
            if (k == 0 && bare_forge && p.bronze >= a.timber_price) wants = {Place::Sawmill, Place::Farm};
            else wants = {Place::Farm, Place::Post};
        } else {
            const bool hungry = p.wants_rations || (sim.pact().state == PactState::Running && sim.pact().kind == PactKind::Grain);
            if (k == 0 && !hauling && sell_wood && !(sim.pact().state == PactState::Running && sim.pact().kind == PactKind::Grain)) wants = {Place::Sawmill, Place::Farm};
            else if (hauling) wants = {Place::Post, Place::Farm};  // the short run, and the most loads
            else if (k == 0 || hungry) wants = {Place::Farm, Place::Post};
            else if (sim.merchant().warehouse > 0) wants = {Place::Exchange, Place::Post};
            else wants = {Place::Post, Place::Farm};
        }
        for (Place kind : wants) {
            const uint32_t to = sim.nearest_place(player, kind, u.pos);
            if (!to) continue;
            if (u.route[0] && Place(u.kinds[0]) == kind && !(hauling && on_road)) break;  // already on it
            Command c;
            c.type = Command::Type::Move;
            c.units = {id};
            c.target = sim.place_pos(to);
            sim.command(player, c);
            break;
        }
    }
}

// ---- Thebes: raise units, gather a wave, send shields and brutes at the front, runners wide --------

void Bot::do_works(Sim& sim, uint8_t player) {
    const Sim::Deal* work = nullptr;
    for (const auto& d : sim.deals())
        if (d.active && d.target == player && d.terms.task >= PactTask::ShrineWood && d.terms.task != PactTask::BloodPrice && d.terms.task != PactTask::HidePelts) work = &d;  // (the Spartan's is an errand)
    const PactTask task = work ? work->terms.task : PactTask::ShrineWood;
    const bool altar = task == PactTask::Sacrifice || task == PactTask::Tithe;
    for (auto it = work_hands_.begin(); it != work_hands_.end();) {
        const auto u = sim.units().find(*it);
        if (!work || u == sim.units().end() || u->second.hp <= 0) dispatched_.erase(*it), it = work_hands_.erase(it);
        else ++it;
    }
    if (!work) return;
    const size_t want = altar ? size_t(std::max(0.0f, float(work->terms.goal) - work->done)) : task == PactTask::Muster ? size_t(work->terms.goal) : 3;
    const auto fits = [&](const Unit& u) {
        if (task == PactTask::Sacrifice) return u.kind == UnitKind::Brute;
        if (task == PactTask::Tithe) return (u.kind == UnitKind::Guard || u.kind == UnitKind::Cutthroat) && !u.giant;
        if (task == PactTask::Muster) return u.kind == UnitKind::Shieldwall || u.kind == UnitKind::Hoplite;
        if (task == PactTask::TollSilver) return is_hired(u.kind);
        return u.kind == UnitKind::Worker;
    };
    for (const auto& [id, u] : sim.units())
        if (work_hands_.size() < want && u.owner == player && u.hp > 0 && fits(u)) work_hands_.insert(id), dispatched_.insert(id);
    const Vec2 site = sim.work_site(work->terms.task);
    for (uint32_t id : work_hands_) {
        const Unit& u = sim.units().at(id);
        if (distance(u.pos, site) <= sim.config().world_events.work_reach - 2.0f) continue;
        if (u.order == Unit::Order::Move && distance(u.goal, site) < 6.0f) continue;  // already on the way
        Command c;
        c.type = Command::Type::Move;
        c.units = {id};
        c.target = site;
        sim.command(player, c);
    }
}

void Bot::think_thebes(Sim& sim, uint8_t player) {
    if (clock_ < next_decision_) return;
    next_decision_ = clock_ + 0.5;
    task_workers(sim, player);
    route_traders(sim, player);
    take_loan(sim, player);
    thebes_arms(sim, player);
    thebes_raid(sim, player);
    thebes_doctrine(sim, player);
    // Sign a pact it can meet: silver for the Arms, or a Sawmill (and wood it is willing to sell) for the timber.
    if (const Pact& pact = sim.pact(); pact.state == PactState::Offered && !pact.thebes_signed) {
        bool mill = false;
        for (const auto& [id, b] : sim.buildings()) mill |= b.owner == player && b.hp > 0 && b.kind == BuildingKind::Sawmill;
        bool cart = false;
        for (const auto& [id, u] : sim.units()) cart |= u.owner == player && u.hp > 0 && u.kind == UnitKind::Trader;
        const bool able = pact.kind == PactKind::Arms     ? sim.player(player)->bronze >= 2 * sim.workshop_arm_price()
                          : pact.kind == PactKind::Timber ? mill
                                                          : cart && sim.player(player)->bronze >= double(pact.need * sim.config().athens.farm_price);
        if (able) {
            Command c;
            c.type = Command::Type::Trade;
            c.building = kPactAct;
            sim.command(player, c);
        }
    }
    // An army in the field wants feeding; otherwise the Grain is worth more sold.
    // Unless there is a festival on and Corinth is no threat: then it sells for double.
    const bool festival = sim.merchant().festival_left > 0 && sim.kleos(Faction::Merchants) <= sim.kleos(Faction::Thebes);
    if (const bool eat = sim.population(player) >= 12 && !festival && !pact_wants(sim, player, PactTask::Cargo); eat != sim.player(player)->wants_rations) {
        Command c;
        c.type = Command::Type::Trade;
        c.building = eat ? kRationsAct + 1 : kRationsAct;
        sim.command(player, c);
    }

    // Workers first: Bronze comes from them. Four early, up to six once the mines are ours.
    {
        int workers = 0, queued = 0;
        for (const auto& [id, u] : sim.units())
            if (u.owner == player && u.kind == UnitKind::Worker) ++workers;
        for (const auto& [id, b] : sim.buildings())
            if (b.owner == player)
                for (const auto& q : b.queue) queued += q == UnitKind::Worker;
        const int want = sim.config().economy.scarce ? (saving_ ? 3 : 6) : (clock_ < 120 ? 5 : 8);
        if (workers + queued < want) {
            for (const auto& [id, b] : sim.buildings()) {
                if (b.kind != BuildingKind::ToothField || b.owner != player || b.build_left > 0 || b.queue.size() >= 2) continue;
                Command c;
                c.type = Command::Type::Sow;
                c.building = id;
                c.kind = UnitKind::Worker;
                if (sim.command(player, c) == CommandResult::Ok) break;
            }
        }
    }

    if (sim.config().economy.tiered) thebes_build(sim, player);
    thebes_tower(sim, player);
    thebes_escorts(sim, player);
    thebes_shop(sim, player);

    // Trade: one Trader for Grain and one on the paying road, once there is Bronze to spare; a third when the purse is fat.
    const double k = sim.config().economy.scarce ? 1.0 / 15.0 : 1.0;
    if (sim.player(player)->bronze >= 60 * k && sim.port().exists()) {
        int traders = 0;
        for (const auto& [uid, u] : sim.units()) traders += u.owner == player && u.hp > 0 && u.kind == UnitKind::Trader;
        for (const auto& [bid, b] : sim.buildings())
            if (b.owner == player)
                for (const auto& q : b.queue) traders += q == UnitKind::Trader;
        const int few = sim.config().economy.scarce ? 2 : 1;  // the second runs the paying road
        const bool have = traders >= (sim.player(player)->bronze >= 160 * k ? few + 1 : few);
        if (!have)
            for (const auto& [id, b] : sim.buildings()) {
                if (b.kind != BuildingKind::ToothField || b.owner != player || b.build_left > 0 || b.queue.size() >= 2) continue;
                Command c;
                c.type = Command::Type::Sow;
                c.building = id;
                c.kind = UnitKind::Trader;
                if (sim.command(player, c) == CommandResult::Ok) break;
            }
    }

    // Mix: mostly runners and shieldwalls, a brute now and then to anchor.
    for (const auto& [id, b] : sim.buildings()) {
        if ((saving_ && !(b.kind == BuildingKind::Pit && sim.player(player)->adamant > 0)) || !Sim::raises_units(b.kind) || b.owner != player || b.build_left > 0 || b.queue.size() >= 2) continue;
        Command c;
        c.type = Command::Type::Sow;
        c.building = id;
        const int n = sow_counter_;
        if (sim.config().economy.tiered) {  // each building raises its own troops
            if (b.kind == BuildingKind::ToothField) {
                if (!sim.config().economy.scarce && (sim.player(player)->bronze < 200 || sim.population(player) >= 36) && (sim.upgrade_level(player, Item::ShieldwallDrill) == 0 || sim.upgrade_level(player, Item::BruteDrill) == 0)) continue;  // saving for a sawmill, blueprints and troop houses
                c.kind = UnitKind::Runner;
                int runners = 0;
                bool pit = false;
                for (const auto& [uid, u] : sim.units()) runners += u.owner == player && u.kind == UnitKind::Runner;
                for (const auto& [bid, o] : sim.buildings()) pit |= o.owner == player && (o.kind == BuildingKind::Pit || o.kind == BuildingKind::Barracks) && o.build_left <= 0;
                if (pit && runners >= 12) continue;  // leave room in the city for spears and the Pit's troops
            }
            else if (b.kind == BuildingKind::Barracks) {  // a Slinger to every three spears, counted: the shared sow counter can stick on one
                int spears = 0, slings = 0;
                for (const auto& [uid, u] : sim.units()) spears += u.owner == player && u.kind == UnitKind::Shieldwall, slings += u.owner == player && u.kind == UnitKind::Slinger;
                bool pit = false;
                int drummers = 0;
                for (const auto& [bid, o] : sim.buildings()) pit |= o.owner == player && o.kind == BuildingKind::Pit && o.build_left <= 0;
                for (const auto& [uid, u] : sim.units()) drummers += u.owner == player && u.kind == UnitKind::Drummer;
                if (pit && spears >= 4 && drummers < 3 && sim.unit_unlocked(player, UnitKind::Drummer)) continue;  // the next place is a Drummer's
                c.kind = (spears >= 3 * (slings + 1) && sim.unit_unlocked(player, UnitKind::Slinger)) ? UnitKind::Slinger : UnitKind::Shieldwall;
            }
            else {  // the Pit: three Drummers first, then what adamantium buys (two Ballistas, then Brutes; a waiting tower comes before both)
                int engines = 0, drummers = 0;
                for (const auto& [uid, u] : sim.units()) engines += u.owner == player && u.kind == UnitKind::Ballista, drummers += u.owner == player && u.kind == UnitKind::Drummer;
                const bool drum = sim.unit_unlocked(player, UnitKind::Drummer);
                const bool bar = !sim.config().economy.scarce || (sim.player(player)->adamant > 0 && !tower_wanted_);
                if (drum && (drummers < 3 || (!bar && drummers < 6))) c.kind = UnitKind::Drummer;
                else if (bar) c.kind = engines < 2 && sim.player(player)->adamant > 0 ? UnitKind::Ballista : UnitKind::Brute;
                else continue;
            }
            if (sim.command(player, c) == CommandResult::Ok) ++sow_counter_;
            continue;
        }
        if (style_.brute_every > 0 && n % style_.brute_every == style_.brute_every - 1) c.kind = UnitKind::Brute;
        else if (n % 7 == 3 && sim.unit_unlocked(player, UnitKind::Slinger)) c.kind = UnitKind::Slinger;   // support troops once the build-up is over
        else if (n % 11 == 5 && sim.unit_unlocked(player, UnitKind::Drummer)) c.kind = UnitKind::Drummer;
        else c.kind = (n % 2 == 0) ? UnitKind::Runner : UnitKind::Shieldwall;
        if (sim.command(player, c) == CommandResult::Ok) ++sow_counter_;
    }

    // Expand: a third tooth field once there is Bronze to spare, beside the first one.
    if (style_.expand && sim.player(player)->bronze >= (sim.config().economy.scarce ? 14 : 150)) {
        size_t fields = 0;
        Vec2 anchor;
        for (const auto& [id, b] : sim.buildings())
            if (b.kind == BuildingKind::ToothField && b.owner == player) ++fields, anchor = b.pos;
        if (fields >= 2 && fields < 3) {
            Command c;
            c.type = Command::Type::Build;
            c.target = sim.map().nearest_walkable(anchor + Vec2{noise() > 0 ? 9.0f : -9.0f, 8.0f});
            sim.command(player, c);
        }
    }

    // Beacons: a small squad of fighters holds each one, so the swarm splits into a few posts and a main body.
    if (!sim.beacons().empty() && clock_ > 60) {
        // With a pact for a lit beacon, one squad gets the men first, and more of them: the one nearest home.
        const Beacon* sworn = nullptr;
        if (pact_wants(sim, player, PactTask::BeaconLit))
            for (const Beacon& bc : sim.beacons())
                if (!sworn || distance(bc.pos, sim.map().start("thebes")) < distance(sworn->pos, sim.map().start("thebes"))) sworn = &bc;
        if (sworn)
            for (auto& [id, squad] : beacon_squads_)
                if (id != sworn->id)
                    for (uint32_t u : squad) dispatched_.erase(u);
        if (sworn)
            for (auto& [id, squad] : beacon_squads_)
                if (id != sworn->id) squad.clear();
        // All of them at once stops everyone else scoring: a comeback, so the last is only taken while Thebes are behind.
        const int ours = sim.kleos(Faction::Thebes);
        const bool behind = ours < std::max({sim.kleos(Faction::Sparta), sim.kleos(Faction::Athens), sim.kleos(Faction::Merchants)});
        const Beacon* spare = nullptr;
        if (!behind)
            for (const Beacon& bc : sim.beacons())
                if (!spare || distance(bc.pos, sim.map().start("thebes")) > distance(spare->pos, sim.map().start("thebes"))) spare = &bc;
        if (spare) {
            for (uint32_t u : beacon_squads_[spare->id]) dispatched_.erase(u);
            beacon_squads_[spare->id].clear();
        }
        for (const Beacon& bc : sim.beacons()) {
            if ((sworn && &bc != sworn) || &bc == spare) continue;
            auto& squad = beacon_squads_[bc.id];
            for (auto it = squad.begin(); it != squad.end();) it = (sim.units().count(*it) && sim.units().at(*it).hp > 0) ? std::next(it) : squad.erase(it);
            for (const auto& [id, u] : sim.units()) {
                if (squad.size() >= (sworn ? 10u : 5u)) break;
                if (u.owner != player || u.hp <= 0 || dispatched_.count(id)) continue;
                if (u.kind != UnitKind::Shieldwall && u.kind != UnitKind::Runner && u.kind != UnitKind::Brute) continue;
                squad.insert(id), dispatched_.insert(id);
            }
            if (squad.empty()) continue;
            Command c;
            c.type = Command::Type::AttackMove;
            c.target = bc.pos;
            c.units.assign(squad.begin(), squad.end());
            if (!bc.lit || bc.light > 0) sim.command(player, c);
            else {  // lit: stand guard, reissued so a squad pushed off comes back
                bool far = false;
                for (uint32_t id : squad) far |= distance(sim.units().at(id).pos, bc.pos) > 6.0f;
                if (far) sim.command(player, c);
            }
        }
    }

    // Hold: a runner stands at each mine of ours that nobody works, since only a held mine counts toward Kleos.
    if (sim.season() > sim.config().trade.buildup_seasons) {
        for (const auto& [id, n] : sim.nodes()) {
            uint32_t& guard = mine_guards_[id];
            const auto it = sim.units().find(guard);
            if (guard && (it == sim.units().end() || it->second.hp <= 0 || n.owner != Faction::Thebes)) dispatched_.erase(guard), guard = 0;
            if (n.owner != Faction::Thebes) continue;
            if (!guard) {
                bool held = false;
                for (const auto& [uid, u] : sim.units()) held |= u.owner == player && u.hp > 0 && distance(u.pos, n.pos) <= 8.0f;
                if (held) continue;
                for (const auto& [uid, u] : sim.units())
                    if (u.owner == player && u.kind == UnitKind::Runner && u.hp > 0 && !dispatched_.count(uid)) {
                        guard = uid, dispatched_.insert(uid);
                        break;
                    }
            }
            if (!guard || distance(sim.units().at(guard).pos, n.pos) <= 5.0f) continue;
            Command c;
            c.type = Command::Type::Move;
            c.target = n.pos;
            c.units = {guard};
            sim.command(player, c);
        }
    }

    // Claim: a pair of runners walks to the nearest mine that is nobody's (the far half of the map).
    if (style_.expand) {
        for (auto it = claimers_.begin(); it != claimers_.end();)
            it = sim.units().count(*it) ? std::next(it) : claimers_.erase(it);
        const Vec2 home0 = sim.map().start("thebes");
        const Node* target = nullptr;
        for (const auto& [id, n] : sim.nodes())
            if (n.owner != Faction::Thebes && (!target || distance(n.pos, home0) < distance(target->pos, home0))) target = &n;
        if (target && claimers_.size() < 2) {
            for (const auto& [id, u] : sim.units())
                if (u.owner == player && u.kind == UnitKind::Runner && !dispatched_.count(id) && claimers_.size() < 2) {
                    claimers_.insert(id);
                    dispatched_.insert(id);
                }
        }
        if (target && !claimers_.empty()) {
            Command c;
            c.type = Command::Type::Move;
            c.target = target->pos;
            c.units.assign(claimers_.begin(), claimers_.end());
            sim.command(player, c);
        } else if (!target && !claimers_.empty()) {
            Command c;  // everything is claimed: come home and join the next wave
            c.type = Command::Type::Move;
            c.target = sim.map().start("thebes");
            c.units.assign(claimers_.begin(), claimers_.end());
            sim.command(player, c);
            for (uint32_t id : claimers_) dispatched_.erase(id);
            claimers_.clear();
        }
    }

    contest_event(sim, player);

    if (clock_ < next_orders_) return;
    next_orders_ = clock_ + style_.order_period;

    // Go for the nearest Spartan Standard; otherwise take the nearest mine Thebes does not hold, or the middle of the
    // map. (Never the Spartan's start: armies parked there killed him as fast as he stood up.)
    const Vec2 home = sim.map().start("thebes");
    Vec2 goal = sim.shop().exists() ? sim.shop().pos : (home + sim.map().start("sparta")) * 0.5f;
    float near_mine = 1e30f;
    for (const auto& [nid, n] : sim.nodes())
        if (n.owner != Faction::Thebes && distance(n.pos, home) < near_mine) near_mine = distance(n.pos, home), goal = n.pos;
    float best = 1e30f;
    for (const auto& [id, b] : sim.buildings()) {
        if (b.kind != BuildingKind::Standard) continue;
        const float d = distance(b.pos, home);
        if (d < best) best = d, goal = b.pos;
    }

    auto send = [&](const std::vector<uint32_t>& ids, Command::Type type, Vec2 target) {
        for (size_t i = 0; i < ids.size(); i += 64) {
            Command c;
            c.type = type;
            c.target = target;
            c.units.assign(ids.begin() + long(i), ids.begin() + long(std::min(ids.size(), i + 64)));
            sim.command(player, c);
        }
    };
    auto alive = [&](std::vector<uint32_t>& ids) {
        ids.erase(std::remove_if(ids.begin(), ids.end(), [&](uint32_t id) { return sim.units().count(id) == 0; }), ids.end());
    };

    // A Drummer raised after its wave was mustered joins one still forming, or one near enough to catch: it never
    // crosses the map alone.
    for (auto w = waves_.rbegin(); w != waves_.rend(); ++w) {
        const std::vector<uint32_t>& front = w->anchors.empty() ? w->swarm : w->anchors;
        const auto lead = front.empty() ? sim.units().end() : sim.units().find(front.front());
        if (lead == sim.units().end()) continue;
        for (const auto& [id, u] : sim.units())
            if (u.owner == player && u.kind == UnitKind::Drummer && !dispatched_.count(id) && (!w->launched || distance(u.pos, lead->second.pos) < 40.0f))
                w->drums.push_back(id), dispatched_.insert(id);
    }

    // Waves in flight: march to a staging point (units are different speeds, so they would
    // otherwise arrive one at a time and die one at a time), then hit together.
    for (Wave& w : waves_) {
        alive(w.anchors);
        alive(w.swarm);
        alive(w.drums);
        const std::vector<uint32_t>& front = w.anchors.empty() ? w.swarm : w.anchors;
        if (!front.empty() && !w.drums.empty()) {  // well inside earshot, and the fighters between them and trouble
            Vec2 middle{0, 0};
            for (uint32_t id : front) middle = middle + sim.units().at(id).pos;
            middle = middle * (1.0f / float(front.size()));
            send(w.drums, Command::Type::Move, sim.map().nearest_walkable(middle - normalized(goal - middle) * 7.0f));
        }
        if (w.launched) {
            // The army marches at the Drummers' pace: whoever has got well ahead of them stops until they are up.
            std::set<uint32_t> waiting;
            if (!w.drums.empty()) {
                Vec2 beat{0, 0};
                for (uint32_t id : w.drums) beat = beat + sim.units().at(id).pos;
                beat = beat * (1.0f / float(w.drums.size()));
                Command halt;
                halt.type = Command::Type::Stop;
                for (auto* ids : {&w.anchors, &w.swarm})
                    for (uint32_t id : *ids) {
                        const Unit& u = sim.units().at(id);
                        const float lead = distance(beat, goal) - distance(u.pos, goal);
                        if (lead <= 10.0f || distance(u.pos, beat) > 120.0f) continue;  // (too far gone to be worth waiting)
                        waiting.insert(id);
                        if (u.order == Unit::Order::AttackMove && halt.units.size() < 64) halt.units.push_back(id);
                    }
                if (!halt.units.empty()) sim.command(player, halt);
            }
            // stragglers that went idle join the attack
            Command regroup;
            regroup.type = Command::Type::AttackMove;
            regroup.target = goal;
            for (auto* ids : {&w.anchors, &w.swarm})
                for (uint32_t id : *ids)
                    if (sim.units().at(id).order == Unit::Order::Idle && !waiting.count(id) && regroup.units.size() < 64) regroup.units.push_back(id);
            if (!regroup.units.empty()) sim.command(player, regroup);
            continue;
        }
        int total = 0, ready = 0;
        for (uint32_t id : w.anchors) ++total, ready += distance(sim.units().at(id).pos, w.stage) < 16.0f;
        for (uint32_t id : w.swarm) ++total, ready += distance(sim.units().at(id).pos, w.stage_flank) < 16.0f;
        bool drums_up = true;  // and it does not set out ahead of its Drummers
        for (uint32_t id : w.drums) drums_up &= distance(sim.units().at(id).pos, w.stage) < 24.0f;
        if (total > 0 && ((ready * 10 >= total * 8 && drums_up) || clock_ - w.t0 > (w.drums.empty() ? 45.0 : 90.0))) {
            w.launched = true;
            send(w.anchors, Command::Type::AttackMove, goal);
            send(w.swarm, Command::Type::AttackMove, goal);
        }
    }
    for (const Wave& w : waves_)
        if (w.anchors.empty() && w.swarm.empty())
            for (uint32_t id : w.drums) dispatched_.erase(id);  // nobody left to drum for: they join the next wave
    waves_.erase(std::remove_if(waves_.begin(), waves_.end(), [](const Wave& w) { return w.anchors.empty() && w.swarm.empty(); }), waves_.end());

    // A new wave forms once enough units stand at home.
    std::vector<uint32_t> fresh;
    for (const auto& [id, u] : sim.units())
        if (u.owner == player && u.kind != UnitKind::Worker && u.kind != UnitKind::Trader && !dispatched_.count(id)) fresh.push_back(id);  // Traders stay at their trade
    if (int(fresh.size()) < style_.wave_size) return;

    Wave w;
    w.t0 = clock_;
    for (uint32_t id : fresh) {
        const UnitKind kind = sim.units().at(id).kind;
        (kind == UnitKind::Runner ? w.swarm : kind == UnitKind::Drummer ? w.drums : w.anchors).push_back(id);
        dispatched_.insert(id);
    }
    // Staging point: 60 m short of the goal along the real route.
    w.stage = goal;
    {
        const auto route = sim.map().find_path(home, goal);
        float remaining = 60.0f;
        Vec2 at = goal;
        for (size_t i = route.size(); i-- > 0;) {
            const Vec2 from = i > 0 ? route[i - 1] : home;
            const float seg = distance(route[i], from);
            if (seg >= remaining) {
                at = route[i] + normalized(from - route[i]) * remaining;
                break;
            }
            remaining -= seg;
            at = from;
        }
        w.stage = sim.map().nearest_walkable(at);
    }
    w.stage_flank = w.stage;
    if (style_.flank) {
        const Vec2 dir = normalized(goal - w.stage);
        const Vec2 side{-dir.y, dir.x};
        const float sgn = noise() > 0 ? 1.0f : -1.0f;
        const Vec2 wp = sim.map().nearest_walkable(w.stage + side * (sgn * 24.0f));
        if (sim.map().path_length(w.stage, wp) >= 0 && sim.map().path_length(w.stage, wp) < 80.0f) w.stage_flank = wp;
    }
    send(w.anchors, Command::Type::Move, w.stage);
    send(w.swarm, Command::Type::Move, w.stage_flank);
    send(w.drums, Command::Type::Move, w.stage);
    waves_.push_back(std::move(w));
}

// ---- Sparta: take ground, plant, fight what comes ----------------------------------

namespace {
// What the Spartan would like from the shop, in order. Tried every second while standing at it; the server refuses what is
// locked, maxed or too dear.
const uint32_t kSpartanWishes[] = {21, 1, 4, 2, 22, 3, 5, 7, 8, 9, 6, 23};  // weapon 1, hero hp, armor, javelin damage, weapon 2, ...
// Which city a bot Spartan would sell to (the one behind on Kleos, unless only the other can take the goods); kSpectator
// when neither can.
Faction buyer_of(const Sim& sim, bool bars) {
    const Faction behind = sim.kleos(Faction::Thebes) <= sim.kleos(Faction::Athens) ? Faction::Thebes : Faction::Athens;
    const Faction ahead = behind == Faction::Thebes ? Faction::Athens : Faction::Thebes;
    for (const bool safe_only : {true, false})  // a city that offers safe passage pays more
    for (const Faction f : {behind, ahead})
        for (size_t i = 0; i < sim.player_count(); ++i) {
            const Player& c = *sim.player(uint8_t(i));
            if (c.faction != f || (safe_only && !sim.offers_conduct(uint8_t(i)))) continue;
            if (bars ? c.bronze >= sim.config().adamant.price : c.bronze >= sim.config().tannery.pelt_price && c.gear + c.pelts < sim.config().tannery.max_gear + sim.config().tannery.spare_pelts) return f;
        }
    return Faction::Spectator;
}
// Enemy fighters within `range` of a spot, and their middle.
int crowd_at(const Sim& sim, Vec2 at, float range, Vec2* middle = nullptr, const Hero* spared = nullptr) {
    int n = 0;
    Vec2 sum{0, 0};
    for (const auto& [id, u] : sim.units())
        if (u.hp > 0 && u.kind != UnitKind::Worker && u.kind != UnitKind::Trader && distance(u.pos, at) < range && !(spared && sim.friendly(u.owner, spared->owner))) ++n, sum = sum + u.pos;
    if (n > 0 && middle) *middle = sum * (1.0f / float(n));
    return n;
}
// When raids happen and how hard he presses one.
constexpr float kRaidAfterS = 300.0f;    // none in the opening minutes
constexpr double kRaidRestS = 150.0;     // between raids, and up to a minute more
constexpr double kRaidLastsS = 60.0;
constexpr int kRaidStartPct = 80, kRaidLeavePct = 60;  // of his full health
constexpr int kRaidMayStand = 2, kRaidFlees = 4;       // fighters by the building: to set out, and to give up
constexpr float kRaidStandoffM = 20.0f, kRaidWatchM = 20.0f;  // and how near a building its defence counts
constexpr size_t kRaidSpares = 2;        // a city this low on buildings is left what it has
constexpr int kRaidBehindFrom = 60;      // Spartan Kleos from which a city with under half of it counts as far behind
// The city's people who would fight him, within `radius` of a place.
int defenders(const Sim& sim, Vec2 at, float radius, uint8_t owner) {
    int n = 0;
    for (const auto& [id, u] : sim.units())
        n += u.hp > 0 && u.owner == owner && u.kind != UnitKind::Worker && u.kind != UnitKind::Trader && distance(u.pos, at) < radius;
    return n;
}
// How many of a city's finished towers reach a place.
int towers_over(const Sim& sim, Vec2 at, uint8_t owner) {
    int n = 0;
    for (const auto& [id, t] : sim.buildings())
        n += t.kind == BuildingKind::Tower && t.hp > 0 && t.build_left <= 0 && t.owner == owner && distance(t.pos, at) < sim.config().tower.range + 2.0f;
    return n;
}
// How far a goods errand feels: the walk, plus a long detour for every fighter standing about there.
float risk(const Sim& sim, Vec2 to, Vec2 from) { return distance(to, from) + 12.0f * float(crowd_at(sim, to, 30.0f)); }
// Ground an enemy tower shoots over: no errand there is worth it.
bool covered(const Sim& sim, Vec2 at, uint8_t player) {
    for (const auto& [id, b] : sim.buildings())
        if (b.kind == BuildingKind::Tower && b.hp > 0 && b.build_left <= 0 && sim.hostile(b.owner, player) && distance(b.pos, at) < sim.config().tower.range + 4.0f) return true;
    return false;
}
}  // namespace

void Bot::plan_raid(const Sim& sim, uint8_t player, const Hero& h) {
    const int full = sim.hero_max_hp(player);
    const float elapsed = sim.config().match_seconds - sim.seconds_left();
    const auto spared = [&](uint8_t owner) {  // friends, and a city already far behind
        const Player& p = *sim.player(owner);
        return sim.friendly(player, owner) || sim.friendly(owner, player) ||
               (sim.kleos(Faction::Sparta) >= kRaidBehindFrom && sim.kleos(p.faction) * 2 < sim.kleos(Faction::Sparta));
    };
    const auto standing = [&](uint8_t owner) {
        size_t n = 0;
        for (const auto& [id, b] : sim.buildings()) n += b.owner == owner && b.hp > 0 && b.kind != BuildingKind::Tower;
        return n;
    };
    if (raid_) {
        const auto it = sim.buildings().find(raid_);
        const bool over = it == sim.buildings().end() || it->second.hp <= 0 || clock_ > raid_until_ || h.hp * 100 < full * kRaidLeavePct ||
                          spared(it->second.owner) || sim.untouchable(it->second) || defenders(sim, it->second.pos, kRaidWatchM, it->second.owner) >= kRaidFlees;
        if (over) raid_ = 0, route_.clear(), raid_next_ = clock_ + kRaidRestS + 60.0 * double(unit(rng_));
        return;
    }
    const Player& me = *sim.player(player);
    bool armed = me.spent > 0;
    for (uint8_t fx : me.arsenal) armed |= fx != 0;
    if (!style_.raid || !armed || elapsed < kRaidAfterS || clock_ < raid_next_ || h.hp * 100 < full * kRaidStartPct || sim.wintering()) return;
    raid_next_ = clock_ + 10.0;  // nothing to be had now: look again shortly
    float best = 1e30f;
    for (const auto& [id, b] : sim.buildings()) {
        if (b.hp <= 0 || b.faction != Faction::Thebes || b.kind == BuildingKind::Tower || sim.untouchable(b) || spared(b.owner) || standing(b.owner) <= kRaidSpares) continue;
        const int guards = defenders(sim, b.pos, kRaidWatchM, b.owner);
        if (guards > kRaidMayStand) continue;
        // Shot from the spot with the fewest towers over it, as far back as a throw reaches well; one is the most he takes on.
        Vec2 from{};
        int towers = 99;
        float walk = 1e30f;
        for (const float out : {kRaidStandoffM + 14.0f, kRaidStandoffM + 7.0f, kRaidStandoffM})
            for (int k = 0; k < 16; ++k) {
                const float a = float(k) * kTwoPi / 16.0f;
                const Vec2 at = b.pos + Vec2{std::cos(a), std::sin(a)} * out;
                if (!sim.map().walkable(at) || sim.map().ray_distance(at, normalized(b.pos - at), out) < out - 2.5f) continue;
                const int over = towers_over(sim, at, b.owner);
                if (over < towers || (over == towers && distance(h.pos, at) < walk)) from = at, towers = over, walk = distance(h.pos, at);
            }
        if (towers > 1) continue;
        const float cost = distance(h.pos, from) + 200.0f * float(towers) + 40.0f * float(guards);
        if (cost < best) best = cost, raid_ = id, raid_from_ = from;
    }
    if (raid_) raid_until_ = clock_ + kRaidLastsS + double(distance(h.pos, raid_from_)) / 10.0, route_.clear();
}

// Walk to the spot, then knock the building down from it. False: something is on top of him, fight that first.
bool Bot::press_raid(Sim& sim, uint8_t player, const Hero& h, HeroInput& in) {
    const Building& b = sim.buildings().at(raid_);
    const GameMap& map = sim.map();
    const WeaponStats& w = weapon_stats(WeaponBase(h.weapon));
    const float d = distance(h.pos, b.pos);
    const bool there = w.melee ? d < w.reach + 1.5f
                               : d < kRaidStandoffM + 16.0f && distance(h.pos, raid_from_) < 4.0f && map.ray_distance(h.pos, normalized(b.pos - h.pos), d) >= d - 2.5f;
    if (there) {
        const Vec2 to = b.pos - h.pos;
        const float flight = d / std::max(1.0f, w.melee ? 60.0f : w.speed);
        const float drop = w.melee ? 0.0f : std::max(0.0f, 0.5f * w.gravity * flight * flight - 0.4f);
        in.pitch = int16_t(std::clamp(std::atan2(drop, std::max(1.0f, d)) * (32767.0f / 1.5707963f), 0.0f, 12000.0f));
        const float ang = std::atan2(to.y, to.x) + aim_error_ * 0.3f;
        in.yaw = yaw_for({std::cos(ang), std::sin(ang)});
        in.buttons = kBtnFire;
        if (clock_ > strafe_flip_) strafe_flip_ = clock_ + 0.3 + 0.4 * double(unit(rng_)), strafe_ = -strafe_;
        in.move_x = int8_t(90 * strafe_);
        if (w.melee && d > w.reach) in.move_y = 127;
    } else {
        const Vec2 goal = w.melee ? map.nearest_walkable(b.pos) : raid_from_;
        route_age_ += sim.dt();
        if (route_.empty() || route_index_ >= route_.size() || distance(route_goal_, goal) > 1.0f || route_age_ > 2.0) {
            route_ = map.find_path(h.pos, goal);
            route_index_ = 0, route_goal_ = goal, route_age_ = 0;
        }
        while (route_index_ < route_.size() && distance(h.pos, route_[route_index_]) < 1.2f) ++route_index_;
        const Vec2 next = route_index_ < route_.size() ? route_[route_index_] : goal;
        Vec2 way = normalized(next - h.pos);
        // Round a tower's reach rather than through it: along its edge until the straight way to the spot is clear of it.
        const float edge = sim.config().tower.range + 4.0f;
        const Vec2 straight = raid_from_ - h.pos;
        for (const auto& [tid, t] : sim.buildings()) {
            if (t.kind != BuildingKind::Tower || t.hp <= 0 || t.build_left > 0 || t.owner != b.owner) continue;
            const float far = distance(h.pos, t.pos);
            if (far < 0.1f || far > edge + 6.0f || distance(raid_from_, t.pos) < sim.config().tower.range) continue;
            const float share = std::clamp(tuning::dot(t.pos - h.pos, straight) / std::max(1.0f, tuning::dot(straight, straight)), 0.0f, 1.0f);
            if (distance(h.pos + straight * share, t.pos) >= edge - 3.0f) continue;
            const Vec2 out = (h.pos - t.pos) * (1.0f / far);
            Vec2 round{-out.y, out.x};
            if (tuning::dot(round, raid_from_ - t.pos) < 0) round = round * -1.0f;
            const Vec2 bent = normalized(round + out * std::clamp((edge - far) / 4.0f, -0.5f, 1.0f));
            if (map.ray_distance(h.pos, bent, 8.0f) >= 7.5f) way = bent;
            break;
        }
        in.yaw = yaw_for(way);
        in.move_y = 127;
    }
    sim.set_hero_input(player, in);
    return true;
}

// Where to go when nothing is in the way: the first of shop errands (spend, sell, loot), the relic and its delivery, shrines, the
// riddle stones, trade posts and beasts that is worth the walk. Fighting always comes first (think_sparta handles targets).
Bot::Plan Bot::choose_errand(const Sim& sim, uint8_t player, const Hero& h) const {
    const Player& p = *sim.player(player);
    const TradeConfig& t = sim.config().trade;
    Plan plan;
    auto at = [&](Errand k, Vec2 pos, float reach, uint32_t id = 0) {
        plan.kind = k, plan.pos = pos, plan.reach = reach, plan.id = id;
    };
    const bool shop_ok = sim.shop().exists() && sim.shop_open();
    const bool scarce = sim.config().economy.scarce;
    // His Standard: fetch the one waiting or fallen; with it on his back, nothing but planting; else order the next.
    if (p.banner == gorgo::game::Banner::Waiting || p.banner == gorgo::game::Banner::Fallen) return at(Errand::Banner, p.banner_at, 1.5f), plan;
    if (p.banner == gorgo::game::Banner::Carried) return plan;
    if (p.banner == gorgo::game::Banner::None && shop_ok && clock_ >= shop_block_until_ &&
        ((p.standards == 0 && p.drachma >= tuning::kStandardPrice) || (p.standards < tuning::kMaxStandards && p.drachma >= 4 * tuning::kStandardPrice)))
        return at(Errand::Shop, sim.shop().pos, t.shop_reach * 0.6f), plan;
    // 0. Carry pelts and bars to the Exchange and sell them.
    if (scarce && shop_ok && ((p.pelts > 0 && buyer_of(sim, false) != Faction::Spectator) || (p.adamant > 0 && buyer_of(sim, true) != Faction::Spectator))) {
        at(Errand::Shop, sim.shop().pos, t.shop_reach * 0.6f);
        return plan;
    }
    // Apollo's plague: to a hearth that will have him.
    if (Vec2 at_hearth{}; h.sick) {
        if (uint8_t host = 255; sim.hearth(player, h.pos, at_hearth, host)) return at(Errand::Beacon, at_hearth, 8.0f, 1), plan;
    }
    // Boreas: he waits it out by a fire.
    if (sim.wintering()) {
        const Vec2 fire = sim.shelter(player, h.pos);
        return at(Errand::Beacon, fire, 6.0f, 1), plan;
    }
    // 0a. A pact he has taken comes before wandering: hunt for it, raid for it, or put its beacons out.
    for (const Sim::Deal& d : sim.deals()) {
        if (d.target != player || !d.active) continue;
        const Vec2 none{};
        Vec2 spot = none;
        float best = 1e30f;
        uint32_t id = 0;
        const auto nearer = [&](Vec2 pos, uint32_t which) {
            if (const float r = risk(sim, pos, h.pos); r < best && !covered(sim, pos, player)) best = r, spot = pos, id = which;
        };
        if (d.terms.task == PactTask::Monsters) {
            for (const auto& [bid, b] : sim.beasts())
                if (b.respawn <= 0 && b.hp > 0 && b.kind != kHydra && !in_maze(b.pos)) nearer(b.pos, bid);
            if (id) return at(Errand::Beast, spot, 22.0f, id), plan;
        } else if (d.terms.task == PactTask::Soldiers) {  // the thinnest crowd within a walk: he does not stand against armies
            for (const auto& [uid, u] : sim.units())
                if (u.hp > 0 && !sim.friendly(u.owner, h.owner) && !sim.truce_holds(h.owner, u.owner) && !sim.shielded(u)) nearer(u.pos, uid);
            if (id) return at(Errand::Raid, spot, 14.0f, id), plan;
        } else if (d.terms.task == PactTask::BloodPrice || (d.terms.task == PactTask::HidePelts && p.pelts > 0)) {
            return at(Errand::Beacon, sim.work_site(d.terms.task), 3.0f, 1), plan;
        } else if (d.terms.task == PactTask::Douse) {
            for (const Beacon& bc : sim.beacons())
                if (bc.lit && crowd_at(sim, bc.pos, 14.0f, nullptr, &h) <= 4) nearer(bc.pos, bc.id);
            if (id) return at(Errand::Beacon, spot, 2.5f, id), plan;
        } else if (d.terms.task == PactTask::Loot && sight_ && h.below_cd <= 0 && h.hp * 2 >= sim.hero_max_hp(player)) {
            for (const MazePortal& m : sim.maze_portals()) nearer(m.surface, 1);
            if (id) return at(Errand::Delve, spot, kPortalReachM * 0.8f), plan;
        }
    }
    // 0b. The scarce economy's goods are worth a long walk: hunt the nearest beast for pelts, or delve at a mouth of the
    // Labyrinth for a bar.
    // With the rooms in sight it goes down for real, when it is fresh, the gates are open to it and its Standards are not
    // under attack.
    if (sight_ && clock_ >= std::max(delve_next_, 90.0) && sim.seconds_left() > 60.0f && h.below_cd <= 0 && h.hp * 5 >= sim.hero_max_hp(player) * 4 && (!scarce || p.adamant == 0)) {
        bool needed = false;
        for (const auto& [id, b] : sim.buildings()) needed |= b.kind == BuildingKind::Standard && b.owner == player && crowd_at(sim, b.pos, 25.0f, nullptr, &h) > 0;
        const MazePortal* mouth = nullptr;
        for (const MazePortal& m : sim.maze_portals())
            if (!covered(sim, m.surface, player) && (!mouth || risk(sim, m.surface, h.pos) < risk(sim, mouth->surface, h.pos))) mouth = &m;
        if (!needed && mouth) return at(Errand::Delve, mouth->surface, kPortalReachM * 0.8f), plan;
    }
    if (scarce) {
        const MazePortal* mouth = nullptr;
        if (!sight_ && p.adamant == 0 && clock_ >= delve_next_)
            for (const MazePortal& m : sim.maze_portals())
                if (!covered(sim, m.surface, player) && (!mouth || risk(sim, m.surface, h.pos) < risk(sim, mouth->surface, h.pos))) mouth = &m;
        if (mouth) return at(Errand::Delve, mouth->surface, kPortalReachM), plan;
        const Beast* prey = nullptr;
        if (p.pelts == 0)
            for (const auto& [id, b] : sim.beasts())
                if (b.respawn <= 0 && b.hp > 0 && !b.summoned && b.kind != kHydra && !in_maze(b.home) && !covered(sim, b.pos, player) && (!prey || risk(sim, b.pos, h.pos) < risk(sim, prey->pos, h.pos))) prey = &b;
        if (prey) return at(Errand::Beast, prey->pos, 22.0f, prey->id), plan;
    }
    // A village binds his wounds.
    if (h.hp * 10 < sim.hero_max_hp(player) * 7)
        for (const Site& s : sim.sites())
            if (s.kind == SiteKind::Village && s.rest <= 0 && distance(s.pos, h.pos) < 200.0f && !covered(sim, s.doors.front(), player)) return at(Errand::Site, s.doors.front(), 1.0f, s.id), plan;
    // 1. Spend: any wished item whose next tier is on sale and affordable at the best discount.
    if (shop_ok && clock_ >= shop_block_until_) {
        bool can_buy = false;
        const double keep = double(100 - sim.standing_pct(player)) / 100.0;
        for (uint32_t id : kSpartanWishes) {
            if (id >= kWeaponItemBase) {
                const int slot = int(id - kWeaponItemBase);
                static constexpr int price[kWeaponOffers] = {70, 110, 150};
                can_buy |= !p.owns(sim.weapon_on_sale(slot)) && p.drachma >= price[slot] * keep;
                continue;
            }
            const ItemInfo* it = item_info(id);
            if (!it) continue;
            const int level = p.upgrades[size_t(id)];
            if (level >= it->max_level || sim.season() < it->min_season[level]) continue;
            can_buy |= p.drachma >= it->cost[level] * keep;
        }
        const bool loot = sim.season() >= t.loot_season && sim.shop().till >= 120;
        if (can_buy || p.goods >= 6 || loot ) {
            at(Errand::Shop, sim.shop().pos, t.shop_reach * 0.6f);
            return plan;
        }
    }
    // 2. The relic: he keeps it once he has it (no tower shoots at him, and he heals); otherwise go and pick it up,
    // or stand it out of its keepers' hands.
    const Relic& r = sim.relic();
    if (r.id && !r.carrier && !r.bearer && distance(r.pos, h.pos) < (r.shrine < 0 ? 160.0f : 260.0f) && !covered(sim, r.pos, player)) return at(Errand::Relic, r.pos, 1.5f), plan;
    for (const WorldEvent& e : sim.world_events())  // a fallen star: the first to stand there is paid
        if (e.kind == WorldEventKind::FallenStar && !e.claimed &&
            e.left > 6.0f && distance(e.pos, h.pos) < 220.0f && !covered(sim, e.pos, player)) return at(Errand::Star, e.pos, 2.5f), plan;
    // 3. Shrines ready to take (the nearest).
    const Shrine* shrine = nullptr;
    for (const auto& [id, s] : sim.shrines())
        if (s.cooldown <= 0 && !covered(sim, s.pos, player) && (!shrine || distance(s.pos, h.pos) < distance(shrine->pos, h.pos))) shrine = &s;
    if (shrine && distance(shrine->pos, h.pos) < 150.0f) return at(Errand::Shrine, shrine->pos, 2.0f, shrine->id), plan;
    for (const Site& s : sim.sites())  // the old altar's gift, when it is not far out of his way
        if (s.kind == SiteKind::Ruin && s.rest <= 0 && distance(s.pos, h.pos) < 110.0f && !covered(sim, s.pos, player)) return at(Errand::Site, s.pos, 1.0f, s.id), plan;
    // 4. The riddle: the next stone in order.
    if (!sim.stones().empty() && sim.riddle_cooldown() <= 0) {
        int lit = 0;
        for (const Stone& s : sim.stones()) lit += s.lit;
        for (const Stone& s : sim.stones())
            if (s.order == lit + 1 && distance(s.pos, h.pos) < 120.0f && !covered(sim, s.pos, player)) return at(Errand::Stone, s.pos, 1.0f, s.id), plan;
    }
    // 4b. A lit Theban beacon with no fighters beside it: put it out. With all of them lit nobody else earns a thing, so
    // any of them will do, however far and however guarded: the least guarded, then the nearest.
    const Beacon* fire = nullptr;
    for (const Beacon& bc : sim.beacons()) {
        if (!bc.lit || distance(bc.pos, h.pos) > 140.0f || covered(sim, bc.pos, player)) continue;
        int fighters = 0;
        for (const auto& [uid, u] : sim.units()) fighters += u.hp > 0 && distance(u.pos, bc.pos) <= 14.0f;
        if (fighters <= 2 && (!fire || distance(bc.pos, h.pos) < distance(fire->pos, h.pos))) fire = &bc;
    }
    if (!fire && sim.all_fires_lit()) {
        int best = 0;
        for (const Beacon& bc : sim.beacons()) {
            int fighters = 0;
            for (const auto& [uid, u] : sim.units()) fighters += u.hp > 0 && distance(u.pos, bc.pos) <= 14.0f;
            if (!fire || fighters < best) fire = &bc, best = fighters;
        }
    }
    if (fire) return at(Errand::Beacon, fire->pos, 2.5f, fire->id), plan;
    // 5. A trade post with goods worth taking.
    const TradePost* post = nullptr;
    for (const TradePost& tp : sim.posts())
        if (tp.stock - tp.sold >= 4 && !covered(sim, tp.pos, player) && (!post || distance(tp.pos, h.pos) < distance(post->pos, h.pos))) post = &tp;
    if (post && distance(post->pos, h.pos) < 130.0f) return at(Errand::Post, post->pos, 2.5f, post->id), plan;
    // 6. A beast (goods and Drachma), shot from a distance.
    const Beast* beast = nullptr;
    for (const auto& [id, b] : sim.beasts())
        if (b.respawn <= 0 && b.hp > 0 && !b.summoned && b.kind != kHydra && !in_maze(b.home) && !covered(sim, b.pos, player) && (!beast || distance(b.pos, h.pos) < distance(beast->pos, h.pos))) beast = &b;
    if (beast && distance(beast->pos, h.pos) < 110.0f) return at(Errand::Beast, beast->pos, 22.0f, beast->id), plan;
    return plan;
}

// Standing at the shop: buy what is wished for, sell goods, loot a full till.
void Bot::shop_actions(Sim& sim, uint8_t player) {
    if (clock_ < next_shop_) return;
    next_shop_ = clock_ + 0.6;
    bool did = false;
    Command order;
    order.type = Command::Type::Buy;
    order.building = kStandardItem;
    // The first Standard comes before anything on the shelves; more only with money to spare.
    if (sim.player(player)->standards == 0) did = sim.command(player, order) == CommandResult::Ok;
    for (uint32_t id : kSpartanWishes) {
        if (did) break;
        Command c;
        c.type = Command::Type::Buy;
        c.building = id;
        if (sim.command(player, c) == CommandResult::Ok) {
            did = true;
            break;  // one purchase a tick keeps the order of wishes
        }
    }
    if (!did && sim.player(player)->drachma >= 4 * tuning::kStandardPrice) did = sim.command(player, order) == CommandResult::Ok;
    Command sell;
    sell.type = Command::Type::Sell;
    sell.building = 0;
    did |= sim.command(player, sell) == CommandResult::Ok;
    if (sim.config().economy.scarce)
        for (const bool bars : {true, false}) {
            const Faction to = buyer_of(sim, bars);
            const Player& p = *sim.player(player);
            if (to == Faction::Spectator || (bars ? p.adamant : p.pelts) <= 0) continue;
            sell.building = to == Faction::Thebes ? (bars ? kAdamantToThebes : kPeltsToThebes) : (bars ? kAdamantToAthens : kPeltsToAthens);
            did |= sim.command(player, sell) == CommandResult::Ok;
        }
    // All three weapons on the counter are his and there is money over: ask for three others.
    {
        const Player& p = *sim.player(player);
        bool all = true;
        for (int slot = 0; slot < kWeaponOffers; ++slot) all &= p.owns(sim.weapon_on_sale(slot));
        if (all && p.drachma >= sim.reroll_price() + 100) {
            Command again;
            again.type = Command::Type::Buy;
            again.building = kRerollItem;
            did |= sim.command(player, again) == CommandResult::Ok;
        }
    }
    Command loot;
    loot.type = Command::Type::Loot;
    if (sim.shop().till >= 120) did |= sim.command(player, loot) == CommandResult::Ok;
    shop_idle_ = did ? 0.0 : shop_idle_ + 0.6;
    if (shop_idle_ >= 4.0) shop_block_until_ = clock_ + 45.0, shop_idle_ = 0;  // nothing to be had: go and do something else
}

// Down in the Labyrinth: empty the nearest treasure rooms and vaults, wait out the traps, run from the Minotaur, and
// leave by a gate or the way out once it has enough or is hurt. One cast down (or blind to the rooms) just leaves.
void Bot::walk_maze(Sim& sim, uint8_t player, const Hero& h) {
    const Player& p = *sim.player(player);
    const GameMap& maze = *sim.maze();
    const Vec2 shift{kMazeWorldX, 0};
    const Vec2 here = h.pos - shift;
    if (!below_) {
        below_ = true;
        below_since_ = clock_;
        want_rooms_ = going_below_ ? 1 + int(unit(rng_) * 2.999f) : 0;
        going_below_ = false;
        below_goal_.reset();
        route_.clear();
    }
    HeroInput in;
    in.seq = uint32_t(sim.tick_count());

    // Hades has no gates, and a bot only finds itself there by taking the seat over: straight back up the way down.
    if (in_hades(h.pos)) {
        const Vec2 up = Vec2{hades::kArriveX, hades::kArriveY} + shift;
        if (distance(h.pos, up) <= 2.0f) {
            in.buttons = (sim.tick_count() & 1) ? kBtnUse : 0;
        } else {
            for (const Vec2& at : maze.find_path(here, up - shift))
                if (distance(at, here) > 0.8f) {
                    in.yaw = yaw_for(at - here);
                    in.move_y = 127;
                    break;
                }
        }
        sim.set_hero_input(player, in);
        return;
    }

    const bool hurt = h.hp * 100 < sim.hero_max_hp(player) * 55;
    const bool leaving = !sight_ || want_rooms_ == 0 || hurt || sight_->rooms >= want_rooms_ || clock_ - below_since_ > 90.0;
    const bool bull = sight_ && sight_->minotaur_alive;
    const auto gate_cost = [&](const MazePortal& m) {  // near, and not past the Minotaur
        return distance(m.inside, h.pos) + (bull ? std::max(0.0f, 40.0f - distance(sight_->minotaur, m.inside)) : 0.0f);
    };
    const MazePortal* gate = &sim.maze_portals().front();
    for (const MazePortal& m : sim.maze_portals())
        if (gate_cost(m) < gate_cost(*gate)) gate = &m;

    // Where to: the best thing still to be had, keeping to the last choice while it is still there.
    std::vector<std::pair<Vec2, float>> wanted;  // place, how far off it feels
    if (!leaving) {
        for (const Vec2& at : sight_->treasure) wanted.push_back({at, distance(at, h.pos)});
        for (const Vec2& at : sight_->vaults) wanted.push_back({at, distance(at, h.pos) * (p.adamant == 0 ? 0.6f : 1.2f)});
        if (sight_->exit_open) wanted.push_back({sight_->exit, distance(sight_->exit, h.pos)});
    }
    Vec2 goal = gate->inside;
    if (!wanted.empty()) {
        float best = 1e30f;
        for (const auto& [at, cost] : wanted)
            if (cost < best) best = cost, goal = at;
        for (const auto& [at, cost] : wanted)
            if (below_goal_ && distance(at, *below_goal_) < 0.5f) goal = at;
        below_goal_ = goal;
    } else {
        below_goal_.reset();
        if (sight_ && want_rooms_ > 0 && !hurt && sight_->exit_open && distance(sight_->exit, h.pos) < distance(gate->inside, h.pos) + 20.0f) goal = sight_->exit;
    }
    const auto seen = [&](Vec2 at, float d) { return d > 0.1f && maze.ray_distance(here, (at - h.pos) * (1.0f / d), d) >= d - 0.1f; };
    // The Minotaur near (its hooves carry): make for the gate whose way does not lead past it.
    if (bull && distance(sight_->minotaur, h.pos) < 22.0f) {
        const Vec2 it = sight_->minotaur - shift;
        float best = 1e30f;
        for (const MazePortal& m : sim.maze_portals()) {
            float cost = 0;
            Vec2 from = here;
            bool past = false;
            for (const Vec2& to : maze.find_path(here, m.inside - shift)) {
                const Vec2 leg = to - from;
                const float len = length(leg);
                if (len > 0.01f) past |= distance(it, from + leg * (std::clamp(((it.x - from.x) * leg.x + (it.y - from.y) * leg.y) / (len * len), 0.0f, 1.0f))) < 7.0f && (it.x - here.x) * leg.x + (it.y - here.y) * leg.y > 0;
                cost += len, from = to;
            }
            cost += past ? 500.0f : 0.0f;
            if (cost > 0 && cost < best) best = cost, gate = &m;
        }
        goal = gate->inside;
    }
    if (distance(goal, gate->inside) < 0.5f && distance(h.pos, gate->inside) <= kPortalReachM * 0.8f) {
        in.buttons = (sim.tick_count() & 1) ? kBtnUse : 0;  // a press, not a held key
        sim.set_hero_input(player, in);
        return;
    }

    route_age_ += sim.dt();
    if (route_.empty() || below_map_ != &maze || distance(route_goal_, goal) > 1.0f || route_age_ > 0.5) {
        route_ = maze.find_path(here, goal - shift);
        route_goal_ = goal;
        route_age_ = 0;
        below_map_ = &maze;
    }
    std::optional<Vec2> next;  // none while a den has shut the ways: it stands and fights
    for (const Vec2& at : route_)
        if (distance(at, here) > 0.8f) {
            next = at;
            break;
        }
    Vec2 way = next ? normalized(*next - here) : Vec2{0, 0};

    // Traps: do not step onto a floor about to strike, and get off one that is.
    bool wait = false;
    if (sight_)
        for (const MazeSight::Trap& t : sight_->traps) {
            const auto over = [&](Vec2 at) { return std::abs(at.x - t.pos.x) <= MazeHost::kTrapHalfM && std::abs(at.y - t.pos.y) <= MazeHost::kTrapHalfM; };
            const auto soon = [&](Vec2 at, int ticks) {  // fire takes the west half on the beat and the east half a half beat later
                const int strike = t.fire && at.x >= t.pos.x ? MazeHost::kTrapBeat / 2 : 0;
                return (strike - t.phase + MazeHost::kTrapBeat) % MazeHost::kTrapBeat < ticks;
            };
            if (over(h.pos) && soon(h.pos, 24)) {
                const Vec2 off = h.pos - t.pos;
                way = std::abs(off.x) > std::abs(off.y) ? Vec2{off.x < 0 ? -1.0f : 1.0f, 0} : Vec2{0, off.y < 0 ? -1.0f : 1.0f};
            } else if (!over(h.pos) && over(h.pos + way * 1.2f) && soon(h.pos + way * 1.2f, 30)) {
                wait = true;
            }
        }

    float near = 14.0f;
    std::optional<Vec2> foe;
    const auto look = [&](Vec2 at) {
        const float d = distance(at, h.pos);
        if (d < near && seen(at, d)) near = d, foe = at;
    };
    for (const auto& [id, u] : sim.units())
        if (u.hp > 0 && !sim.friendly(h.owner, u.owner)) look(u.pos);
    for (const auto& [id, b] : sim.beasts())
        if (b.hp > 0) look(b.pos);
    if (bull && distance(sight_->minotaur, h.pos) < 22.0f && near > 6.0f) foe.reset();  // throwing is loud: not with it about
    const bool moving = !wait && (way.x != 0 || way.y != 0);
    const Vec2 face = foe ? *foe - h.pos : (way.x != 0 || way.y != 0 ? way : Vec2{1, 0});
    in.yaw = yaw_for(face);
    if (moving) {  // the feet keep to the way while he looks at what he throws at
        const float turn = std::atan2(way.y, way.x) - std::atan2(face.y, face.x);
        in.move_y = int8_t(std::lround(std::cos(turn) * 127.0f));
        in.move_x = int8_t(std::lround(std::sin(turn) * 127.0f));
    }
    if (foe) in.buttons = kBtnFire;
    sim.set_hero_input(player, in);
}

void Bot::think_sparta(Sim& sim, uint8_t player) {
    const Player& p = *sim.player(player);
    auto hit = sim.heroes().find(p.hero);
    if (hit == sim.heroes().end()) return;
    if (!hit->second.alive) {
        // Fallen with something to sell or spend: stand up by the Exchange, where the roads meet, if it is clear.
        const bool business = p.pelts > 0 || p.adamant > 0 || p.goods > 0 || p.drachma >= 80;
        if (hit->second.spawn_choice == 0 && business && sim.shop().exists() && !(sim.spawn_danger(player) & (1 << 2))) {
            Command c;
            c.type = Command::Type::Buy;
            c.building = kSpawnItemBase + 2;
            sim.command(player, c);
        }
        return;
    }
    const Hero& h = hit->second;
    const GameMap& map = sim.map();

    // Goods: sell to a Trader in reach, else at the shop if standing at it (the bot does not hunt for goods itself:
    // they come from plundered cargo).
    if (p.goods > 0) {
        Command c;
        c.type = Command::Type::Sell;
        for (const auto& [uid, u] : sim.units())
            if (u.kind == UnitKind::Trader && u.hp > 0 && distance(u.pos, h.pos) <= sim.config().trade.trader_reach) c.building = uid;
        sim.command(player, c);  // refusals (not at the shop, nothing to buy with) are fine
    }

    HeroInput in;
    in.seq = uint32_t(sim.tick_count());

    // The sky is about to strike where he stands: get out from under it.
    for (const Sim::Omen& o : sim.omens()) {
        if (o.power != Power::Smite && o.power != Power::Earthquake && o.power != Power::RaiseCrag && o.power != Power::River && o.power != Power::CastBelow) continue;
        if (distance(h.pos, o.aim) > o.radius + 1.0f) continue;
        const Vec2 away = distance(h.pos, o.aim) < 0.1f ? Vec2{1, 0} : normalized(h.pos - o.aim);
        const float base = std::atan2(away.y, away.x);
        Vec2 way = away;
        for (const float turn : {0.0f, 0.6f, -0.6f, 1.2f, -1.2f, 1.9f, -1.9f, 2.6f, -2.6f}) {
            way = {std::cos(base + turn), std::sin(base + turn)};
            if (map.ray_distance(h.pos, way, 9.0f) >= 8.5f) break;
        }
        in.yaw = yaw_for(way);
        in.move_y = 127;
        route_.clear();
        sim.set_hero_input(player, in);
        return;
    }

    if (below_ && !in_maze(h.pos)) {  // up again (or dead and back): not straight down once more
        below_ = false;
        delve_next_ = clock_ + 150.0 + 90.0 * double(unit(rng_));
    }
    if (in_maze(h.pos) && sim.maze() && !sim.maze_portals().empty()) return walk_maze(sim, player, h);

    // Aim error is re-drawn a few times a second (a hand, not a tremor).
    if (clock_ >= aim_resample_) {
        aim_resample_ = clock_ + 0.25;
        aim_error_ = noise() * (1.0f - style_.skill) * 0.12f;
    }

    // Pick a target among what we can see: close ones first, but do not waste javelins on
    // a shield held up to us when something softer is in range; a brute that is not the
    // closest comes after runners (they are the ones that close fast).
    bool jink = false;
    const Unit* target = nullptr;
    float best = 1e30f, best_score = 1e30f;
    int near_count = 0;
    for (const auto& [id, u] : sim.units()) {
        if (sim.friendly(u.owner, h.owner) || sim.truce_holds(h.owner, u.owner) || sim.untouchable(u)) continue;  // friends, the truce and the sheltered: leave them be
        const float d = distance(u.pos, h.pos);
        if (d < 12.0f) ++near_count;
        if (d > 40.0f) continue;
        if (map.ray_distance(h.pos, normalized(u.pos - h.pos), d) < d - 0.5f) continue;
        float score = d;
        if (u.kind == UnitKind::Shieldwall) {
            const Vec2 facing{std::cos(u.heading), std::sin(u.heading)};
            const float front = -(facing.x * (h.pos.x - u.pos.x) + facing.y * (h.pos.y - u.pos.y)) / std::max(d, 0.1f);
            if (front < -0.5f) score += 25.0f * style_.skill;  // its shield faces us
        }
        // Under a shield nothing thrown lands: take something in the open, else go for the shield itself.
        if (sim.shielded(u)) score += u.kind == UnitKind::Shieldwall ? 8.0f : 16.0f;
        if (u.kind == UnitKind::Runner) score -= 6.0f * style_.skill;
        if (score < best_score) best_score = score, best = d, target = &u;
    }

    plan_raid(sim, player, h);
    if (sim.truce_on()) raid_ = {};

    // A tower that has him in sight leads its shots. He stays only while he is fresh and has something in the open to cut
    // down; else he gets out, never on a straight line for long.
    {
        Vec2 away{0, 0};
        for (const auto& [id, b] : sim.buildings()) {
            if (b.kind != BuildingKind::Tower || b.hp <= 0 || b.build_left > 0 || !sim.at_arms(b.owner, player)) continue;
            const float d = distance(b.pos, h.pos);
            if (d < sim.config().tower.range + 2.0f && d > 0.1f && map.ray_distance(b.pos, normalized(h.pos - b.pos), d) >= d - 0.5f)
                away = away + normalized(h.pos - b.pos);
        }
        const bool under = length(away) > 0;
        const bool worth = raid_ ? h.hp * 100 >= sim.hero_max_hp(player) * kRaidLeavePct
                                 : target && best < 14.0f && !sim.shielded(*target) && near_count < 6 && h.hp * 10 >= sim.hero_max_hp(player) * 7;
        if (under && !worth) {
            if (clock_ > strafe_flip_) strafe_flip_ = clock_ + 0.3 + 0.4 * double(unit(rng_)), strafe_ = -strafe_;
            const float base = std::atan2(away.y, away.x);
            Vec2 way = normalized(away);
            for (const float turn : {0.0f, 0.6f, -0.6f, 1.2f, -1.2f, 1.9f, -1.9f, 2.6f, -2.6f}) {  // straight out, else the nearest open way
                way = {std::cos(base + turn), std::sin(base + turn)};
                if (map.ray_distance(h.pos, way, 9.0f) >= 8.5f) break;
            }
            const float ang = std::atan2(way.y, way.x) + 0.7f * strafe_;
            in.yaw = yaw_for({std::cos(ang), std::sin(ang)});
            in.move_y = 127;
            if (target && best < 3.5f && h.bash_cd <= 0) in.buttons = kBtnBash;
            route_.clear();
            sim.set_hero_input(player, in);
            return;
        }
        jink = under;
    }

    if (sim.config().economy.scarce) {
        Vec2 middle{0, 0};
        const int crowd = crowd_at(sim, h.pos, 18.0f, &middle, &h);
        if (crowd >= (float(h.hp) < style_.retreat_hp ? 2 : 6)) {
            const Vec2 away = normalized(h.pos - middle);
            const float base = std::atan2(away.y, away.x);
            Vec2 way = away;
            for (const float turn : {0.0f, 0.6f, -0.6f, 1.2f, -1.2f, 1.9f, -1.9f, 2.6f, -2.6f}) {  // straight away, else the nearest open way
                way = {std::cos(base + turn), std::sin(base + turn)};
                if (map.ray_distance(h.pos, way, 9.0f) >= 8.5f) break;
            }
            in.yaw = yaw_for(way);
            in.move_y = 127;
            route_.clear();
            sim.set_hero_input(player, in);
            return;
        }
    }
    // Something gathering itself to rush, or already coming: step out of its line, throwing as he goes.
    {
        Vec2 from{};
        bool coming = false;
        for (const auto& [id, u] : sim.units())
            if (u.owner != player && u.hp > 0 && (u.windup > 0 || u.rush_left > 0) && distance(u.pos, h.pos) < 18.0f) from = u.pos, coming = true;
        for (const auto& [id, b] : sim.beasts())
            if (b.hp > 0 && (b.windup > 0 || b.rush_left > 0) && distance(b.pos, h.pos) < 16.0f) from = b.pos, coming = true;
        if (coming) {
            in.yaw = yaw_for(from - h.pos);
            in.move_x = int8_t(127 * (strafe_ < 0 ? -1 : 1));
            in.buttons = kBtnFire;
            sim.set_hero_input(player, in);
            return;
        }
    }
    if (raid_ && !(target && best < 10.0f) && press_raid(sim, player, h, in)) return;

    // A Spartan on his way for goods (or to sell them) does not stop for every fight: only for what is on top of him.
    const bool scarce = sim.config().economy.scarce;
    if (target && best > 12.0f && scarce) {
        const Plan goods = choose_errand(sim, player, h);
        const bool selling = goods.kind == Errand::Shop && (p.pelts > 0 || p.adamant > 0);
        if (selling || goods.kind == Errand::Delve || (goods.kind == Errand::Beast && p.pelts == 0)) target = nullptr;
    }

    // Hurt: fall back toward home (our start), shooting whatever is close enough to matter.
    const bool hurt = float(h.hp) < style_.retreat_hp;
    // Backing straight away from something far off is not going home: it can lead the other way, and he would pace to
    // and fro at the edge of his sight for the rest of the match. So only what is near is fought off.
    if (hurt && best > 20.0f) target = nullptr;

    // Under a tower he changes his step often, and never stands.
    if (clock_ > strafe_flip_) strafe_flip_ = clock_ + (jink ? 0.3 + 0.4 * double(unit(rng_)) : 0.8 + 0.8 * double(unit(rng_))), strafe_ = -strafe_;

    if (target) {
        // A javelin takes time to arrive and falls on the way: lead a moving target and aim a little high.
        const float flight = std::min(1.0f, distance(target->pos, h.pos) / 60.0f);
        Vec2 aim_at = target->pos;
        if (target->moving) aim_at = aim_at + Vec2{std::cos(target->heading), std::sin(target->heading)} * (stats_of(target->kind).speed * flight * 0.9f);
        const Vec2 to = aim_at - h.pos;
        const float drop = std::max(0.0f, 0.5f * 9.0f * flight * flight - 0.4f);
        in.pitch = int16_t(std::clamp(std::atan2(drop, std::max(1.0f, length(to))) * (32767.0f / 1.5707963f), 0.0f, 12000.0f));
        const float yaw_err = aim_error_;
        const float ang = std::atan2(to.y, to.x) + yaw_err;
        in.yaw = yaw_for({std::cos(ang), std::sin(ang)});
        in.buttons = kBtnFire;
        if (best < 3.5f && h.bash_cd <= 0) in.buttons |= kBtnBash;  // a press, not a held guard
        if (near_count >= 3) in.buttons |= kBtnCry;  // root the crowd (the server holds the cooldown)
        const float want_min = style_.hold_min + 3.0f * float(near_count > 3);
        if (sim.shielded(*target) && !hurt) {
            in.move_y = best > 2.5f ? int8_t(127) : int8_t(0);  // close in and bash the shield aside
        } else if (hurt) {
            in.move_y = best < 12.0f ? int8_t(-127) : int8_t(0);  // give ground, then stand and see it off
        } else {
            in.move_y = best < want_min ? int8_t(-127) : (best > style_.hold_max ? int8_t(70) : int8_t(0));
        }
        in.move_x = int8_t((jink ? 127 : 100) * strafe_);
        // jump now and then: an airborne target is no easier to hit, but it dodges melee
        if (best < 8.0f && (uint32_t(clock_ * 2.5) % 5) == 0) in.buttons |= kBtnJump;
        sim.set_hero_input(player, in);
        return;
    }

    // No enemy in sight: run an errand (shop, relic, shrines, riddle, trade posts, beasts) before the standing plan.
    // (A hurt one goes home, except in the scarce economy: nothing there heals him, and he would stand there all match.)
    const Plan plan = hurt && !scarce ? Plan{} : choose_errand(sim, player, h);
    Vec2 goal = map.start("sparta");
    const auto chokes = map.features_of("chokepoint");
    if (!hurt && style_.plant_first && !chokes.empty()) {
        const Vec2 choke = map.tile_center(chokes[0]->tx, chokes[0]->ty);
        goal = choke + normalized(map.start("sparta") - choke) * 12.0f;
    }
    // Standards worth defending: stay near the one we hold, if any.
    for (const auto& [id, b] : sim.buildings())
        if (b.kind == BuildingKind::Standard && b.owner == player) goal = b.pos + normalized(map.start("sparta") - b.pos) * 3.0f;
    // Raid: with a Standard down, go and stand on the nearest Theban mine until it is stripped.
    if (style_.raid && !hurt && sim.player(player)->standards > 0) {
        const Node* mine = nullptr;
        for (const auto& [id, n] : sim.nodes())
            if (n.owner == Faction::Thebes && !covered(sim, n.pos, player) && (!mine || distance(n.pos, h.pos) < distance(mine->pos, h.pos))) mine = &n;
        if (mine) goal = mine->pos;
    }
    if (sim.player(player)->banner == gorgo::game::Banner::Carried && !hurt) {
        // Plant it on ground worth holding: the nearest mine or trade post with no Standard of ours close by.
        float best_spot = 1e30f;
        auto consider = [&](Vec2 at) {
            for (const auto& [id, b] : sim.buildings())
                if (b.kind == BuildingKind::Standard && distance(b.pos, at) < tuning::kStandardSpacing + 4.0f) return;
            if (distance(at, h.pos) < best_spot && !covered(sim, at, player)) best_spot = distance(at, h.pos), goal = at;
        };
        for (const auto& [id, n] : sim.nodes()) consider(n.pos);
        for (const TradePost& tp : sim.posts()) consider(tp.pos);
        if (!chokes.empty()) consider(map.tile_center(chokes[0]->tx, chokes[0]->ty));
    }
    if (plan.kind != Errand::None) goal = plan.pos;
    goal = map.nearest_walkable(goal);

    if (plan.kind != Errand::None && distance(h.pos, plan.pos) < plan.reach + (plan.kind == Errand::Shop || plan.kind == Errand::Deliver ? 0.0f : 0.0f)) {
        // Arrived: do the errand's part. Shrines, posts, the relic and the stones work by standing on them.
        if (plan.kind == Errand::Shop || plan.kind == Errand::Deliver) shop_actions(sim, player);
        if (plan.kind == Errand::Delve && sight_) {
            going_below_ = true;
            in.buttons = (sim.tick_count() & 1) ? kBtnUse : 0;
        } else if (plan.kind == Errand::Delve && sim.delve_at_mouth(player, float(sim.dt()))) {
            delve_next_ = clock_ + sim.config().adamant.bot_bar_s;
        }
        if (plan.kind == Errand::Beast) {  // shoot it from here, a little high
            const float flight = std::min(1.0f, distance(plan.pos, h.pos) / 60.0f);
            const Vec2 to = plan.pos - h.pos;
            const float drop = std::max(0.0f, 0.5f * 9.0f * flight * flight - 0.4f);
            in.pitch = int16_t(std::clamp(std::atan2(drop, std::max(1.0f, length(to))) * (32767.0f / 1.5707963f), 0.0f, 12000.0f));
            const float ang = std::atan2(to.y, to.x) + aim_error_;
            in.yaw = yaw_for({std::cos(ang), std::sin(ang)});
            in.buttons = kBtnFire;
        }
        sim.set_hero_input(player, in);
        return;
    }
    if (plan.kind == Errand::None && distance(h.pos, goal) < 4.0f) {
        in.buttons = (uint32_t(clock_ * 2.0) % 2) ? kBtnPlant : 0;
        in.yaw = yaw_for(map.start("thebes") - h.pos);
        sim.set_hero_input(player, in);
        return;
    }

    route_age_ += sim.dt();
    if (route_.empty() || route_index_ >= route_.size() || distance(route_goal_, goal) > 1.0f || route_age_ > 2.0) {
        route_ = map.find_path(h.pos, goal);
        route_index_ = 0;
        route_goal_ = goal;
        route_age_ = 0;
    }
    while (route_index_ < route_.size() && distance(h.pos, route_[route_index_]) < 1.2f) ++route_index_;
    if (route_index_ < route_.size()) {
        in.yaw = yaw_for(route_[route_index_] - h.pos);
        in.move_y = 127;
    }
    sim.set_hero_input(player, in);
}

}  // namespace gorgo::game
