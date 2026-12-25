// What a bot city or Corinth does with the holy places and the old buildings (docs/features/seat-bots.md): now and then
// a Trader takes an offering to a shrine, and one spare hand walks the riddle stones or calls at a village, a temple or
// a tower near home.
#include <algorithm>
#include <vector>

#include "gorgo/game/bots.h"

namespace gorgo::game {

namespace {
constexpr double kFirstOffering = 150.0, kOfferingEvery = 150.0, kOfferingGivesUp = 120.0;
constexpr double kFirstErrand = 90.0, kErrandEvery = 30.0, kErrandGivesUp = 150.0;
constexpr float kShrineFromHome = 320.0f, kStonesFromHand = 300.0f, kSiteFromHome = 220.0f;

Vec2 home_of(const Sim& sim, Faction f) {
    return f == Faction::Merchants && sim.shop().exists() ? sim.shop().pos : sim.map().start(f == Faction::Athens ? "athens" : "thebes");
}

void walk(Sim& sim, uint8_t player, uint32_t unit, Vec2 to) {
    Command c;
    c.type = Command::Type::Move;
    c.units = {unit};
    c.target = to;
    sim.command(player, c);
}
}  // namespace

void Bot::make_offerings(Sim& sim, uint8_t player) {
    const Player& p = *sim.player(player);
    const auto release = [&] {
        if (sim.units().count(offering_cart_)) {
            Command stop;  // clears its route: the usual routing takes it back
            stop.type = Command::Type::Stop;
            stop.units = {offering_cart_};
            sim.command(player, stop);
        }
        offering_cart_ = 0;
    };
    if (offering_cart_) {
        const auto s = sim.shrines().find(offering_shrine_);
        if (!sim.units().count(offering_cart_) || s == sim.shrines().end() || sim.favoured(player, s->second.god) || clock_ > offering_until_) release();
        return;
    }
    const bool apollo = pact_wants(sim, player, PactTask::Apollo);  // a pact does not wait for the usual time
    if (clock_ < std::max(apollo ? 0.0 : kFirstOffering, next_offering_)) return;
    next_offering_ = clock_ + 10.0;
    const int cost = sim.offering_cost(player);
    // Only what can be spared, and somewhere to fetch it from.
    bool stocked = false;
    if (p.faction == Faction::Merchants) {
        stocked = p.bronze >= cost + 15;
    } else {
        for (const auto& [id, b] : sim.buildings()) {
            if (b.owner != player || b.hp <= 0 || b.build_left > 0) continue;
            if (p.faction == Faction::Athens) stocked |= b.kind == BuildingKind::Farm && b.stock >= cost;
            else stocked |= b.kind == BuildingKind::Sawmill && p.wood >= cost + 3;
        }
    }
    if (!stocked) return;
    int traders = 0;
    uint32_t cart = 0;
    for (const auto& [id, u] : sim.units()) {
        if (u.owner != player || u.kind != UnitKind::Trader || u.hp <= 0) continue;
        ++traders;
        if (!cart && u.empty_handed() && u.route[1] != Sim::kOreRun && u.route[1] != Sim::kFireRun) cart = id;
    }
    if (traders < 2 || !cart) return;  // never the only cart
    const Vec2 home = home_of(sim, p.faction);
    const Shrine* to = nullptr;
    for (const auto& [id, s] : sim.shrines())
        if (s.cooldown <= 0 && (!apollo || s.god == Favour::Apollo) && !sim.favoured(player, s.god) && (apollo || distance(s.pos, home) < kShrineFromHome) && (!to || distance(s.pos, home) < distance(to->pos, home))) to = &s;
    if (!to) return;
    offering_cart_ = cart, offering_shrine_ = to->id;
    offering_until_ = clock_ + kOfferingGivesUp;
    next_offering_ = clock_ + kOfferingEvery;
    walk(sim, player, cart, to->pos);
}

void Bot::walk_the_land(Sim& sim, uint8_t player) {
    const Player& p = *sim.player(player);
    const Vec2 home = home_of(sim, p.faction);
    const auto release = [&] {
        dispatched_.erase(hand_);
        if (sim.units().count(hand_)) walk(sim, player, hand_, home);
        hand_ = 0;
        next_errand_ = clock_ + kErrandEvery;
    };
    const auto lit = [&] { return int(std::count_if(sim.stones().begin(), sim.stones().end(), [](const Stone& s) { return s.lit; })); };
    const auto site = [&](uint32_t id) -> const Site* {
        for (const Site& s : sim.sites())
            if (s.id == id) return &s;
        return nullptr;
    };
    // Silver burning on a city's tripod is worth Corinth's walk, wherever it is, and does not wait.
    const Site* burning = nullptr;
    if (p.faction == Faction::Merchants)
        for (const Site& s : sim.sites())
            if (s.kind == SiteKind::Tripod && s.view_left > 0) burning = &s;
    if (hand_ && burning && hand_site_ != burning->id) hand_site_ = burning->id, hand_until_ = clock_ + kErrandGivesUp;
    if (hand_) {
        const auto u = sim.units().find(hand_);
        if (u == sim.units().end() || clock_ > hand_until_) return release();
        if (clock_ < next_step_) return;
        next_step_ = clock_ + 1.0;
        Vec2 to{};
        float near = 0;
        bool waits = false;  // a mouth pays only one who stays at it
        if (hand_site_) {
            const Site* s = site(hand_site_);
            if (!s || s->rest > 0) return release();  // somebody has had it
            waits = s->kind == SiteKind::Mouth;
            if (waits && p.delve_cd > 0) return release();  // had from another mouth
            to = s->kind == SiteKind::Village ? s->doors.front() : s->pos;
            near = waits ? sim.config().scenery.mouth_radius * 0.5f : 1.0f;
        } else {
            if (sim.riddle_cooldown() > 0 || sim.stones().empty()) return release();
            for (const Stone& s : sim.stones())
                if (s.order == lit() + 1) to = s.pos;
            near = sim.config().objectives.riddle_stone_radius;
        }
        // Only stepping in counts: one already standing there steps off and comes again.
        if (distance(u->second.pos, to) <= near) {
            if (!waits) walk(sim, player, hand_, sim.map().nearest_walkable(to + Vec2{0.0f, 7.0f}));
        } else if (u->second.order != Unit::Order::Move || distance(u->second.goal, to) > 1.0f) walk(sim, player, hand_, to);
        return;
    }
    const bool asked_riddle = pact_wants(sim, player, PactTask::Riddle), asked_visit = pact_wants(sim, player, PactTask::Visit);
    if (!burning && clock_ < std::max(asked_riddle || asked_visit ? 0.0 : kFirstErrand, next_errand_)) return;
    next_errand_ = clock_ + 5.0;
    // Where to: the nearest building with something to give, else the stones.
    const Site* want = nullptr;
    const bool spartan_below = std::any_of(sim.heroes().begin(), sim.heroes().end(), [](const auto& h) { return h.second.alive && in_maze(h.second.pos); });
    for (const Site& s : sim.sites()) {
        if (s.rest > 0 || distance(s.pos, home) > kSiteFromHome) continue;
        if (s.kind == SiteKind::Village && (p.faction == Faction::Thebes || p.faction == Faction::Athens) && sim.population(player) >= sim.population_cap(player)) continue;
        if (s.kind == SiteKind::Tower && p.faction != Faction::Merchants && !asked_visit) continue;  // a bot sees the whole map already
        if (asked_visit && !is_old_building(s.kind)) continue;
        if (s.kind == SiteKind::Tripod) continue;  // inside a city: a city has no use for one
        if (s.kind == SiteKind::Mouth && (p.delve_cd > 0 || spartan_below)) continue;  // nothing to bring up
        if (!want || distance(s.pos, home) < distance(want->pos, home)) want = &s;
    }
    // The stones take turns with the buildings, or with something always to give the riddle would never be tried.
    const bool riddle = !sim.stones().empty() && sim.riddle_cooldown() <= 0;
    if (riddle && !burning && (asked_riddle || (!asked_visit && (tried_stones_ = !tried_stones_)))) want = nullptr;
    if (burning) want = burning;
    Vec2 to{};
    if (want) to = want->pos;
    else if (riddle) to = sim.stones().front().pos;
    else return;
    // Who: a fighter with nothing to do; Corinth, with none, sends a second caravan.
    uint32_t who = 0, cart = 0;
    int carts = 0;
    float best = 0;
    for (const auto& [id, u] : sim.units()) {
        if (u.owner != player || u.hp <= 0 || u.stone > 0 || id == offering_cart_) continue;
        if (u.kind == UnitKind::Trader) {
            ++carts;
            if (u.empty_handed()) cart = id;
            continue;
        }
        if (u.kind == UnitKind::Worker || u.kind == UnitKind::Drummer || u.order != Unit::Order::Idle || u.escort || u.job) continue;
        if (dispatched_.count(id) || star_squad_.count(id) || answerers_.count(id) || relic_party_.count(id)) continue;
        if (!who || distance(u.pos, to) < best) who = id, best = distance(u.pos, to);
    }
    if (!who && p.faction == Faction::Merchants && carts >= 2) who = cart;
    if (!who || (!want && distance(sim.units().at(who).pos, to) > kStonesFromHand)) return;
    hand_ = who;
    hand_site_ = want ? want->id : 0;
    hand_until_ = clock_ + kErrandGivesUp;
    next_step_ = clock_;
    dispatched_.insert(who);
}

}  // namespace gorgo::game
