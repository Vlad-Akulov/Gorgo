#include "gorgo/game/bots.h"

#include "gorgo/game/maze_host.h"

#include <tuple>
#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>

#include "bot_util.h"
#include "sim_tuning.h"
#include "gorgo/game/weapons.h"

namespace gorgo::game {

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
    if (p->faction == Faction::Thebes || p->faction == Faction::Athens || p->faction == Faction::Merchants) rivalry(sim, player), war_party(sim, player);
    if (p->faction == Faction::Thebes || p->faction == Faction::Athens) answer_raid(sim, player);
    if (p->faction == Faction::Sparta) think_sparta(sim, player);
    else if (p->faction == Faction::Thebes) think_thebes(sim, player);
    else if (p->faction == Faction::Gods) think_gods(sim, player);
    else if (p->faction == Faction::Merchants) think_merchants(sim, player);
    else if (p->faction == Faction::Athens) think_athens(sim, player);
    if (p->faction == Faction::Thebes || p->faction == Faction::Athens || p->faction == Faction::Merchants) break_standards(sim, player);
    if (p->faction == Faction::Merchants) contest_event(sim, player);  // (the cities call it from their own turns)
    if (p->faction == Faction::Thebes || p->faction == Faction::Athens || p->faction == Faction::Merchants) seek_relic(sim, player);
    if (p->faction == Faction::Thebes || p->faction == Faction::Athens || p->faction == Faction::Merchants) make_offerings(sim, player), walk_the_land(sim, player);
    if (p->faction == Faction::Athens || p->faction == Faction::Merchants) break_fires(sim, player);  // after the rest: it takes their fighters
    if (p->faction == Faction::Merchants) defend_port(sim, player);  // the trade comes before the fires and the errands
    seek_cure(sim, player);
    if (p->faction == Faction::Thebes || p->faction == Faction::Athens || p->faction == Faction::Merchants) waylay(sim, player);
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
        if (u.owner != player || !is_hired(u.kind) || u.hp <= 0 || u.escort || !cart || fire_party_.count(id)) continue;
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

// A city, or Corinth, that sees one of the other two running away with the match makes war on it: its Traders become fair
// game and trade shuts. Peace once the gap has closed, or when somebody else has run further. Only the front runner is
// ever picked, so a side far behind is not ganged up on. A war a person started with their own blows is left alone.
void Bot::rivalry(Sim& sim, uint8_t player) {
    if (clock_ < next_rivalry_ || sim.world_event_active(WorldEventKind::ApolloPlague)) return;
    next_rivalry_ = clock_ + 5.0;
    constexpr int kWarGap = 50, kPeaceGap = 20;
    const Faction mine = sim.player(player)->faction;
    const int own = sim.kleos(mine);
    const auto rival_side = [&](Faction f) { return f != mine && (f == Faction::Thebes || f == Faction::Athens || f == Faction::Merchants); };
    Faction leader = Faction::Spectator;
    for (size_t i = 0; i < sim.player_count(); ++i) {
        const Faction f = sim.player(uint8_t(i))->faction;
        if (rival_side(f) && (leader == Faction::Spectator || sim.kleos(f) > sim.kleos(leader))) leader = f;
    }
    if (leader == Faction::Spectator) return;
    if (war_ != Faction::Spectator && !(fire_war_ && war_ == Faction::Thebes) && (sim.kleos(war_) - own < kPeaceGap || sim.kleos(leader) - sim.kleos(war_) >= kPeaceGap)) {
        sim.set_stance(player, war_, Stance::Neutral);
        war_ = Faction::Spectator;
    }
    for (size_t i = 0; i < sim.player_count(); ++i) {  // blows traded with a bot that is about level are forgotten
        const Player& o = *sim.player(uint8_t(i));
        if (rival_side(o.faction) && o.faction != war_ && !(fire_war_ && o.faction == Faction::Thebes) && o.bot && sim.stance(player, o.faction) == Stance::Enemy &&
            (std::abs(sim.kleos(o.faction) - own) < kPeaceGap || (mine == Faction::Thebes && sim.stance(o.index, mine) == Stance::Neutral)))
            sim.set_stance(player, o.faction, Stance::Neutral);
    }
    const bool pact_partner = sim.pact().state == PactState::Running && mine != Faction::Merchants && leader != Faction::Merchants;
    if (war_ == Faction::Spectator && sim.kleos(leader) - own >= kWarGap && sim.kleos(leader) >= sim.config().kleos_goal / 4 && !sim.truce_on() && !pact_partner)
        if (sim.set_stance(player, leader, Stance::Enemy) == CommandResult::Ok) war_ = leader;
}

// Some of the fighters leave what they were doing for whatever earns the enemy its Kleos, and come home at the peace.
void Bot::war_party(Sim& sim, uint8_t player) {
    if (clock_ < next_war_) return;
    next_war_ = clock_ + 2.0;
    constexpr size_t kParty = 8;
    const Faction mine = sim.player(player)->faction;
    const Vec2 home = mine == Faction::Merchants ? sim.shop().pos : sim.map().start(mine == Faction::Athens ? "athens" : "thebes");
    std::erase_if(war_party_, [&](uint32_t id) {
        const bool gone = !sim.units().count(id);
        if (gone) dispatched_.erase(id);
        return gone;
    });
    uint8_t foe = 255;
    for (size_t i = 0; i < sim.player_count(); ++i)
        if (sim.player(uint8_t(i))->faction == war_) foe = uint8_t(i);
    std::optional<Vec2> goal;
    Command::Type how = Command::Type::AttackMove;
    bool blockading = false;
    if (foe != 255 && sim.hostile(player, foe) && !sim.truce_holds(player, foe) && !(mine != Faction::Thebes && sim.all_fires_lit())) {  // (the fires come first)
        float best = 1e30f;
        // Against Corinth the port is the thing to take (docs/features/blockade.md).
        if (war_ == Faction::Merchants && sim.port().exists()) goal = sim.port().pos, blockading = true;
        for (const auto& [id, u] : sim.units()) {
            if (blockading) break;
            if (u.owner != foe || u.kind != UnitKind::Trader || u.hp <= 0 || sim.untouchable(u)) continue;
            const float rank = distance(u.pos, home) - (u.cargo > 0 || u.timber > 0 ? 10000.0f : 0.0f);  // the loaded ones first
            if (rank < best) best = rank, goal = u.pos;
        }
        if (!goal && war_ == Faction::Thebes)
            for (const auto& [id, n] : sim.nodes())
                if (n.owner == Faction::Thebes && distance(n.pos, home) < best) best = distance(n.pos, home), goal = n.pos, how = Command::Type::Move;
        if (!goal)
            for (const auto& [id, b] : sim.buildings())
                if (b.owner == foe && b.hp > 0 && b.kind != BuildingKind::Standard && !sim.untouchable(b) && distance(b.pos, home) < best)
                    best = distance(b.pos, home), goal = b.pos, how = Command::Type::AttackMove;
    }
    if (!goal) {
        if (war_party_.empty()) return;
        Command back;
        back.type = Command::Type::Move;
        back.units.assign(war_party_.begin(), war_party_.end());
        back.target = home;
        sim.command(player, back);
        for (uint32_t id : war_party_) dispatched_.erase(id);
        war_party_.clear();
        return;
    }
    // Muster up to half the fighters (Corinth: of its hired blades), taking them out of any gathering wave.
    size_t fighters = 0;
    std::vector<std::pair<float, uint32_t>> free;
    for (const auto& [id, u] : sim.units()) {
        if (u.owner != player || u.hp <= 0 || !is_fighter(u.kind) || u.kind == UnitKind::Drummer) continue;
        if (is_hired(u.kind) != (mine == Faction::Merchants)) continue;
        ++fighters;
        bool busy = u.escort || u.stone > 0 || war_party_.count(id) || star_squad_.count(id) || answerers_.count(id) || standard_party_.count(id) || relic_party_.count(id) || fire_party_.count(id) || port_party_.count(id);
        busy |= claimers_.count(id) > 0;
        for (const auto& [mine_id, guard] : mine_guards_) busy |= guard == id;
        for (const auto& [beacon, squad] : beacon_squads_) busy |= squad.count(id) > 0;
        if (!busy) free.emplace_back(distance(u.pos, *goal), id);
    }
    std::sort(free.begin(), free.end());
    // (A blockade needs numbers to take and to keep: more go, even from a small army.)
    const size_t want = blockading ? std::min(kParty + 4, std::max((fighters + 1) / 2, std::min<size_t>(fighters, size_t(sim.config().merchants.blockade_fighters) + 2)))
                                   : mine == Faction::Merchants ? (fighters + 1) / 2 : std::min(kParty, (fighters + 1) / 2);  // (Corinth's horde has no cap)
    for (size_t i = 0; i < free.size() && war_party_.size() < want; ++i) {
        const uint32_t id = free[i].second;
        war_party_.insert(id), dispatched_.insert(id);
        for (Wave& w : waves_) std::erase(w.anchors, id), std::erase(w.swarm, id);
    }
    Command go;
    go.type = how;
    go.target = *goal;
    for (uint32_t id : war_party_) {
        const Unit& u = sim.units().at(id);
        if (u.order == Unit::Order::Attack || sim.burning(u.pos) || (u.order != Unit::Order::Idle && distance(u.goal, go.target) <= 3.0f)) continue;
        go.units.push_back(id);
    }
    if (!go.units.empty()) sim.command(player, go);
}

// Corinth clears its port: every hired blade goes, and more are taken on while there are not enough of them.
void Bot::defend_port(Sim& sim, uint8_t player) {
    if (clock_ < next_port_ || !sim.shop().exists()) return;
    next_port_ = clock_ + 2.0;
    std::erase_if(port_party_, [&](uint32_t id) {
        const bool gone = !sim.units().count(id);
        if (gone) dispatched_.erase(id);
        return gone;
    });
    Command go;
    if (sim.merchant().blockader >= sim.player_count() || sim.friendly(player, sim.merchant().blockader)) {
        if (port_party_.empty()) return;
        go.type = Command::Type::Move;
        go.units.assign(port_party_.begin(), port_party_.end());
        go.target = sim.shop().pos;
        sim.command(player, go);
        for (uint32_t id : port_party_) dispatched_.erase(id);
        port_party_.clear();
        return;
    }
    go.type = Command::Type::AttackMove;
    go.target = sim.port().pos;
    int blades = 0;
    for (const auto& [id, u] : sim.units()) {
        if (u.owner != player || u.hp <= 0 || !is_fighter(u.kind) || u.escort) continue;
        ++blades;
        port_party_.insert(id), dispatched_.insert(id);
        war_party_.erase(id), relic_party_.erase(id), standard_party_.erase(id), star_squad_.erase(id), answerers_.erase(id), fire_party_.erase(id);
        if (u.order == Unit::Order::Attack || (u.order != Unit::Order::Idle && distance(u.goal, go.target) <= 3.0f) || distance(u.pos, go.target) <= 6.0f) continue;
        go.units.push_back(id);
    }
    if (!go.units.empty()) sim.command(player, go);
    constexpr int kPortBlades = 8;
    if (blades < kPortBlades) {
        Command hire;
        hire.type = Command::Type::Trade;
        hire.building = uint32_t(MerchantAction::Guard);
        sim.command(player, hire);
    }
}

// ---- Athens: tend the farms, haul grain, make arms, raise hoplites, and answer a hero who comes near ----------------------

// A fallen star on the city's own side of the map: a few fighters walk there and stand, and rejoin the rest once it is
// gone.
void Bot::contest_event(Sim& sim, uint8_t player) {
    for (auto it = star_squad_.begin(); it != star_squad_.end();)
        it = sim.units().count(*it) ? std::next(it) : star_squad_.erase(it);
    const bool athens = sim.player(player)->faction == Faction::Athens;
    const bool corinth = sim.player(player)->faction == Faction::Merchants;  // two guards are enough for Corinth
    const Vec2 home = corinth && sim.shop().exists() ? sim.shop().pos : sim.map().start(athens && sim.map().has_start("athens") ? "athens" : "thebes");
    const WorldEvent* want = nullptr;
    for (const WorldEvent& e : sim.world_events()) {
        if (e.left <= 8.0f) continue;
        const bool star = e.kind == WorldEventKind::FallenStar && !e.claimed && (corinth || distance(e.pos, home) < distance(e.pos, sim.map().start("sparta")));
        if (star) want = &e;
    }
    if (!want) {
        for (uint32_t id : star_squad_) dispatched_.erase(id);  // it is over: they are fresh recruits again
        if (corinth && !star_squad_.empty()) {  // nothing else would call Corinth's guards back
            Command back;
            back.type = Command::Type::Move;
            back.units.assign(star_squad_.begin(), star_squad_.end());
            back.target = sim.map().nearest_walkable(home + Vec2{0.0f, 8.0f});
            sim.command(player, back);
        }
        star_squad_.clear();
        return;
    }
    for (const auto& [id, u] : sim.units()) {
        if (star_squad_.size() >= (corinth ? 2u : 4u)) break;
        if (u.owner == player && is_fighter(u.kind) && u.hp > 0 && !u.escort && !dispatched_.count(id) && distance(u.pos, want->pos) < 600.0f)  // (the cities stand on opposite sides of a wide map)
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
            if (!is_fighter(u.kind) || u.kind == UnitKind::Drummer) continue;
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

// A Spartan Standard within reach: a few fighters go and hold its ground until it is taken, or stand over one that fell
// with him. (Theban waves go for the planted ones themselves.)
// A Spartan with Labyrinth Kleos to get home: fighters near enough go to meet him, at his own throat if he is close and
// else ahead of him on the way to his camp (nobody outruns him). While he is still below, they wait at the way up.
void Bot::waylay(Sim& sim, uint8_t player) {
    if (clock_ < next_waylay_) return;
    next_waylay_ = clock_ + 0.5;
    constexpr int kWorthIt = 15;          // Kleos: less is not worth a march
    constexpr size_t kSend = 8;
    constexpr float kCallM = 220.0f, kCloseM = 35.0f, kAheadM = 70.0f;
    const Hero* quarry = nullptr;
    int carried = 0;
    for (const auto& [id, h] : sim.heroes())
        if (h.alive && sim.carried_kleos(h.owner) > carried && !sim.friendly(player, h.owner) && !sim.truce_holds(player, h.owner))
            quarry = &h, carried = sim.carried_kleos(h.owner);
    if (carried < kWorthIt || !sim.map().has_start("sparta")) {
        for (uint32_t id : waylayers_) dispatched_.erase(id);
        waylayers_.clear();
        return;
    }
    std::erase_if(waylayers_, [&](uint32_t id) { return !sim.units().count(id); });
    // Where on his way: a stretch ahead of him. From below, the way starts at the one place he can come up.
    const bool below = in_maze(quarry->pos);
    const Vec2 from = below ? sim.way_home() : quarry->pos;
    Vec2 ahead = from;
    if (!below) {
        float walked = 0;
        for (const Vec2& at : sim.map().find_path(from, sim.map().start("sparta"))) {
            walked += distance(ahead, at);
            ahead = at;
            if (walked >= kAheadM) break;
        }
    }
    if (waylayers_.empty()) {
        std::vector<std::pair<float, uint32_t>> near;
        for (const auto& [id, u] : sim.units()) {
            if (u.owner != player || u.hp <= 0 || u.stone > 0 || u.escort || !is_fighter(u.kind) || u.kind == UnitKind::Drummer) continue;
            if (dispatched_.count(id) || id == arms_runner_ || in_labyrinth(u.pos)) continue;
            if (const float d = distance(u.pos, ahead); d < kCallM) near.emplace_back(d, id);
        }
        std::sort(near.begin(), near.end());
        near.resize(std::min(near.size(), kSend));
        for (const auto& [d, id] : near) {
            waylayers_.insert(id), dispatched_.insert(id);
            for (Wave& w : waves_) std::erase(w.anchors, id), std::erase(w.swarm, id);
        }
    }
    for (uint32_t id : waylayers_) {
        const Unit& u = sim.units().at(id);
        if (u.order == Unit::Order::Attack || sim.burning(u.pos)) continue;
        Command go;
        go.type = Command::Type::AttackMove;
        go.units = {id};
        go.target = !below && distance(u.pos, quarry->pos) < kCloseM ? quarry->pos : ahead;
        if (u.order != Unit::Order::AttackMove || distance(u.goal, go.target) > 4.0f) sim.command(player, go);
    }
}

void Bot::break_standards(Sim& sim, uint8_t player) {
    const Faction f = sim.player(player)->faction;
    const Vec2 home = sim.map().start(f == Faction::Athens ? "athens" : "thebes");
    std::optional<Vec2> banner;
    float close = 6.0f;  // near enough that it counts
    const auto consider = [&](Vec2 at, float within) {
        if (distance(at, home) < 260.0f && (!banner || distance(at, home) < distance(*banner, home))) banner = at, close = within;
    };
    if (f != Faction::Thebes)
        for (const auto& [id, bld] : sim.buildings())
            if (bld.kind == BuildingKind::Standard && bld.hp > 0) consider(bld.pos, 6.0f);
    for (size_t i = 0; i < sim.player_count(); ++i)
        if (const Player& q = *sim.player(uint8_t(i)); q.faction == Faction::Sparta && q.banner == Banner::Fallen) consider(q.banner_at, 3.0f);
    for (auto it = standard_party_.begin(); it != standard_party_.end();) {
        const auto u = sim.units().find(*it);
        if (banner && u != sim.units().end() && !u->second.escort) ++it;
        else dispatched_.erase(*it), it = standard_party_.erase(it);
    }
    if (!banner) return;
    for (const auto& [id, u] : sim.units()) {
        if (standard_party_.size() >= 3) break;
        if (u.owner != player || u.hp <= 0 || u.escort || !is_fighter(u.kind) || dispatched_.count(id) || star_squad_.count(id) || answerers_.count(id) || relic_party_.count(id)) continue;
        standard_party_.insert(id), dispatched_.insert(id);
    }
    Command c;
    c.type = Command::Type::AttackMove;
    c.target = *banner;
    for (uint32_t id : standard_party_) {
        const Unit& u = sim.units().at(id);
        if (distance(u.pos, *banner) <= close || u.order == Unit::Order::Attack) continue;
        if (u.order != Unit::Order::AttackMove || distance(u.goal, *banner) > 2.0f) c.units.push_back(id);
    }
    if (!c.units.empty()) sim.command(player, c);
}

// The relic (relic.cpp): carry it home, stand by it there, or send a party for it. It runs after the seat's other
// orders, so that the party's and the bearer's orders are the ones that stand.
void Bot::seek_relic(Sim& sim, uint8_t player) {
    const Relic& r = sim.relic();
    if (!r.id || sim.relic_wait() > 0 || clock_ < next_relic_) return;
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
        if (u.owner != player || u.hp <= 0 || u.escort || !is_fighter(u.kind) || id == r.bearer) continue;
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

// With all the watch-fires lit only Thebes earn, so putting one out comes before everything else for Athens and Corinth:
// war on Thebes if need be, and every fighter but a small home guard to the fire that is cheapest to take. An unguarded
// fire is worth a single fighter. A guarded one they first try in enough strength to win; if the fires have burned a while
// and that strength has not come, they go with what they have, home guard and all.
void Bot::break_fires(Sim& sim, uint8_t player) {
    if (clock_ < next_fire_) return;
    next_fire_ = clock_ + 1.0;
    const Faction mine = sim.player(player)->faction;
    const Vec2 home = mine == Faction::Merchants ? sim.shop().pos : sim.map().start("athens");
    uint8_t thebes = 255;
    for (size_t i = 0; i < sim.player_count(); ++i)
        if (sim.player(uint8_t(i))->faction == Faction::Thebes) thebes = uint8_t(i);
    std::erase_if(fire_party_, [&](uint32_t id) {
        const bool gone = !sim.units().count(id);
        if (gone) dispatched_.erase(id);
        return gone;
    });
    const auto stand_down = [&] {
        if (fire_party_.empty()) return;
        Command back;
        back.type = Command::Type::Move;
        back.units.assign(fire_party_.begin(), fire_party_.end());
        back.target = home;
        sim.command(player, back);
        for (uint32_t id : fire_party_) dispatched_.erase(id);
        fire_party_.clear();
    };
    if (!sim.all_fires_lit() || thebes == 255 || sim.truce_holds(player, thebes)) {
        stand_down();
        fire_target_ = 0;
        fires_since_ = -1;
        // The peace afterwards, held to for a little so that the last blows of the fight do not start it again.
        if (fire_war_) fire_war_ = false, peace_until_ = clock_ + 20.0;
        if (clock_ < peace_until_ && war_ != Faction::Thebes && thebes != 255) sim.set_stance(player, Faction::Thebes, Stance::Neutral);
        return;
    }
    // Which fire: the one with fewest Thebans by it, then the nearest; and no changing for a small difference.
    const auto guards = [&](Vec2 at) {
        int n = 0;
        for (const auto& [id, u] : sim.units()) n += u.owner == thebes && u.hp > 0 && is_fighter(u.kind) && distance(u.pos, at) <= 16.0f;
        return n;
    };
    const Beacon* target = nullptr;
    float best = 1e30f;
    for (const Beacon& bc : sim.beacons()) {
        const float cost = float(guards(bc.pos)) * 40.0f + distance(bc.pos, home) - (bc.id == fire_target_ ? 60.0f : 0.0f);
        if (cost < best) best = cost, target = &bc;
    }
    if (!target) return;
    fire_target_ = target->id;
    const int held = guards(target->pos);
    if (fires_since_ < 0) fires_since_ = clock_;
    constexpr double kPatienceS = 40.0;
    constexpr size_t kLeastBand = 3;  // against guards, never fewer
    const bool desperate = clock_ - fires_since_ > kPatienceS;
    std::vector<std::pair<float, uint32_t>> free;
    for (const auto& [id, u] : sim.units()) {
        if (u.owner != player || u.hp <= 0 || u.stone > 0 || !is_fighter(u.kind) || u.kind == UnitKind::Drummer) continue;
        if ((mine == Faction::Merchants && !is_hired(u.kind)) || fire_party_.count(id) || id == sim.relic().bearer || id == hand_) continue;
        free.emplace_back(distance(u.pos, home), id);
    }
    std::sort(free.begin(), free.end());
    const size_t keep = !fire_party_.empty() || held == 0 || desperate ? 0u : (mine == Faction::Merchants ? 1u : 2u);  // left at home, the nearest of them
    const size_t spare = free.size() > keep ? free.size() - keep : 0;
    const size_t need = held == 0 ? 1u : desperate ? kLeastBand : size_t(std::max(3, held + held / 2 + 2));
    // Short of fighters: Corinth buys blades, and Athens hires one of Corinth's.
    if (fire_party_.size() + spare < std::max(need, kLeastBand)) {
        Command hire;
        hire.type = Command::Type::Trade;
        hire.building = mine == Faction::Merchants ? uint32_t(MerchantAction::Guard) : kHireGuardAct;
        hire.target = {1.0f, 0.0f};  // cutthroats: the cheaper
        sim.command(player, hire);
    }
    // Too few to win: wait at home for more. A party worn down below half of what holds the fire comes back for them.
    if (fire_party_.empty() ? spare < need : fire_party_.size() + spare < need && fire_party_.size() * 2 < size_t(held)) return stand_down();
    if (sim.stance(player, Faction::Thebes) != Stance::Enemy) {
        if (sim.set_stance(player, Faction::Thebes, Stance::Enemy) != CommandResult::Ok) return;
        fire_war_ = true;
    }
    for (size_t i = keep; i < free.size(); ++i) {
        const uint32_t id = free[i].second;
        fire_party_.insert(id), dispatched_.insert(id);
        war_party_.erase(id), relic_party_.erase(id), standard_party_.erase(id), star_squad_.erase(id), answerers_.erase(id);
        for (Wave& w : waves_) std::erase(w.anchors, id), std::erase(w.swarm, id);
    }
    Command go;
    go.type = Command::Type::AttackMove;
    go.target = target->pos;
    for (uint32_t id : fire_party_) {
        const Unit& u = sim.units().at(id);
        if (u.order == Unit::Order::Attack || sim.burning(u.pos) || distance(u.pos, target->pos) <= sim.config().trade.beacons.radius * 0.5f) continue;
        if (u.escort || u.order != Unit::Order::AttackMove || distance(u.goal, target->pos) > 3.0f) go.units.push_back(id);
    }
    if (!go.units.empty()) sim.command(player, go);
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
    int priests = 0;
    std::vector<uint32_t> hoplites;
    Vec2 base{};
    for (const auto& [id, u] : sim.units()) {
        if (u.owner != player || u.hp <= 0) continue;
        workers += u.kind == UnitKind::Worker;
        traders += u.kind == UnitKind::Trader;
        priests += u.kind == UnitKind::Priest;
        if (u.kind == UnitKind::Hoplite && !star_squad_.count(id) && !answerers_.count(id) && !standard_party_.count(id) && !war_party_.count(id) && !fire_party_.count(id)) hoplites.push_back(id);  // (those away at a world event stay there)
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
    else if (p.adamant > 0 && p.bronze >= a.house_silver && sim.population(player) + 3 >= sim.population_cap(player)) build(BuildingKind::House);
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
    else if (priests < 3 && sim.population(player) >= 8 && sow(BuildingKind::ToothField, UnitKind::Priest)) {}  // a few, once there is an army to make use of them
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
    if (war_ != Faction::Athens && sim.stance(player, Faction::Athens) == Stance::Enemy && !sim.truce_on())  // (in an open war the war party does it)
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
        may(!sim.slowed(), Power::Smite, ahead);  // no bolt on someone who cannot get out from under it
        may(!sim.slowed(), Power::Earthquake, ahead);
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
        may(army && !sim.slowed(), Power::Smite, crowd);
        may(army && !sim.slowed(), Power::Earthquake, crowd);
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
    // Cargo already paid for (the sacred fire, a raw ore, bars waiting at the forge) with no caravan left to fetch it:
    // a new one comes before anything else the silver could buy, or ships and blades eat it for minutes on end.
    if (caravan_needed(sim, player) && !act(MerchantAction::Caravan)) return;
    // A pact to raise caravans or guards is met by raising them, whatever the till holds.
    constexpr int kBotBlades = 24;  // the seat can hire without end: the bot stops at a horde it can still steer
    if (pact_wants(sim, player, PactTask::Raise) && sim.merchant().guards < kBotBlades)
        act(MerchantAction::Guard, 1.0f);  // (a cutthroat: the cheaper)
    if (sim.shop().till >= 150 && sim.merchant().guards < 3 && act(MerchantAction::Guard, sim.merchant().guards == 1 ? 1.0f : 0.0f)) return;
    // With every fire lit nothing Corinth sells can earn: the silver for ships and feasts is kept for blades (break_fires).
    const bool earns = !sim.all_fires_lit();
    // Lend to a city that has run short (it chooses whether to take it).
    for (size_t i = 0; i < sim.player_count(); ++i) {
        const Player& city = *sim.player(uint8_t(i));
        if ((city.faction == Faction::Thebes || city.faction == Faction::Athens) && city.bronze < 6 && sim.player(player)->bronze >= 2 * sim.config().loan.silver)
            act(MerchantAction::Lend, city.faction == Faction::Thebes ? 1.0f : 2.0f);
    }
    // Silver to spare: supply whichever city is further behind, so the leader has company
    if (earns && sim.player(player)->bronze >= sim.config().merchants.import_cost * 2)
        act(MerchantAction::Import, sim.kleos(Faction::Thebes) <= sim.kleos(Faction::Athens) ? 1.0f : 2.0f);
    if (earns) act(MerchantAction::Ship);
    if (earns && sim.player(player)->bronze >= sim.festival_price() + 100) act(MerchantAction::Festival);  // Silver to spare
    if (earns && sim.player(player)->bronze >= sim.config().merchants.ship_cost) act(MerchantAction::Caravan);  // before the horde takes the spare  // a caravan or two keep the posts and the port busy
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
    // The horde: whatever is left over a ship's price goes on blades, two knives to each spear.
    if (const int n = sim.merchant().guards; n < kBotBlades && sim.player(player)->bronze >= sim.config().merchants.ship_cost + sim.config().merchants.guard_cost)
        act(MerchantAction::Guard, n % 3 == 2 ? 0.0f : 1.0f);
    route_caravans(sim, player);
}

bool Bot::caravan_needed(const Sim& sim, uint8_t player) {
    for (const auto& [id, u] : sim.units())
        if (u.owner == player && u.hp > 0 && u.kind == UnitKind::Trader) return false;
    const Building* forge = theban_forge(sim);
    const bool fire = forge && sim.trade_open(Faction::Merchants, Faction::Thebes) &&
                      (sim.merchant().fire_at_dock || sim.merchant().fire_due > 0 || forge->bars_merchants > 0);
    const bool ore = sim.craftsman() && sim.trade_open(Faction::Merchants, Faction::Athens) &&
                     (sim.merchant().ore_at_dock > 0 || sim.merchant().ore_due > 0);
    return fire || ore;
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
        if (b.kind == BuildingKind::Sawmill && f == Faction::Thebes && !sim.timber_refused(Faction::Merchants)) mills.push_back(id);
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

}  // namespace gorgo::game
