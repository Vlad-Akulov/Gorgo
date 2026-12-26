// Athens: the producing RTS seat (athens.h): farms, workers, traders, workshop, arms, and what Thebes buy.
#include <fstream>
#include <sstream>
#include <algorithm>
#include <map>
#include <cstdio>
#include <memory>

#include "gorgo/game/bots.h"
#include "gorgo/game/sim.h"
#include "test.h"

using namespace gorgo::game;

namespace {

std::shared_ptr<const GameMap> arena() {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/test_arena.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load arena: " + err);
    return std::make_shared<const GameMap>(std::move(*m));
}

void run(Sim& s, double seconds) {
    for (int i = 0, n = int(seconds * s.config().tick_hz); i < n; ++i) s.tick();
}

struct Rig {
    Sim sim;
    uint8_t sp = 0, th = 0, at = 0;
    static SimConfig cfg(SimConfig c) {
        c.match_seconds = 3000.0f;
        c.kleos_goal = 100000;
        return c;
    }
    explicit Rig(SimConfig c = SimConfig{}) : sim(arena(), cfg(c)) {
        sp = sim.add_player(Faction::Sparta, "s", false);
        th = sim.add_player(Faction::Thebes, "t", false);
        at = sim.add_player(Faction::Athens, "a", false);
        sim.begin_match();
    }
    const Building* find(uint8_t owner, BuildingKind k) const {
        for (const auto& [id, b] : sim.buildings())
            if (b.owner == owner && b.kind == k) return &b;
        return nullptr;
    }
    CommandResult sow(uint8_t who, const Building& field, UnitKind k) {
        Command c;
        c.type = Command::Type::Sow;
        c.building = field.id;
        c.kind = k;
        return sim.command(who, c);
    }
};

// A city's Trader does nothing until ordered: onto a place, and it works that route.
void order(Sim& s, uint8_t player, uint32_t unit, Vec2 to, bool then = false) {
    Command c;
    c.type = Command::Type::Move;
    c.units = {unit};
    c.target = to;
    c.building = then;
    CHECK(s.command(player, c) == CommandResult::Ok);
}

// Run on, ordering every Athenian Worker without a job to the Farm (nobody starts work unasked).
void tend(Rig& r, double seconds) {
    for (double t = 0; t < seconds; t += 1.0) {
        Command c;
        c.type = Command::Type::Move;
        for (const auto& [id, u] : r.sim.units())
            if (u.owner == r.at && u.kind == UnitKind::Worker && !u.job) c.units.push_back(id);
        c.target = r.find(r.at, BuildingKind::Farm)->pos;
        if (!c.units.empty()) CHECK(r.sim.command(r.at, c) == CommandResult::Ok);
        for (const auto& [id, u] : r.sim.units())
            if (u.owner == r.at && u.kind == UnitKind::Trader && !u.route[0]) order(r.sim, r.at, id, c.target);
        run(r.sim, 1.0);
    }
}

}  // namespace

TEST(athens_starts_with_its_own_town) {
    Rig r;
    CHECK(r.at != 255);
    CHECK(r.find(r.at, BuildingKind::Farm) != nullptr);
    CHECK(r.find(r.at, BuildingKind::Workshop) != nullptr);
    CHECK(r.find(r.at, BuildingKind::ToothField) != nullptr);
    CHECK(r.sim.add_player(Faction::Athens, "again", false) == 255);  // one Athens
}

TEST(athens_cannot_sow_thebes_troops_and_thebes_cannot_build_farms) {
    Rig r;
    const Building* agora = r.find(r.at, BuildingKind::ToothField);
    CHECK(r.sow(r.at, *agora, UnitKind::Brute) == CommandResult::Invalid);
    CHECK(r.sow(r.at, *agora, UnitKind::Runner) == CommandResult::Invalid);
    Command b;
    b.type = Command::Type::Build;
    b.building = uint32_t(BuildingKind::Farm);
    b.target = r.find(r.th, BuildingKind::ToothField)->pos + Vec2{6.0f, 0};
    CHECK(r.sim.command(r.th, b) == CommandResult::Invalid);
}

TEST(hostile_commands_from_either_city_are_refused) {
    Rig r;
    const Building* agora = r.find(r.at, BuildingKind::ToothField);
    for (int k = 0; k < 256; ++k)
        if (k != int(UnitKind::Worker) && k != int(UnitKind::Trader) && k != int(UnitKind::Hoplite) && k != int(UnitKind::Slinger) && k != int(UnitKind::Priest)) CHECK(r.sow(r.at, *agora, UnitKind(k)) != CommandResult::Ok);
    CHECK(r.sow(r.th, *agora, UnitKind::Worker) != CommandResult::Ok);  // someone else's building
    Command t;
    t.type = Command::Type::Trade;
    for (int act : {0, 6, 99, 255, 100000}) {
        t.building = uint32_t(act);
        CHECK(r.sim.command(r.th, t) != CommandResult::Ok);
    }
    t.building = 1;
    CHECK(r.sim.command(r.at, t) != CommandResult::Ok);  // doctrines are Theban
    Command b;
    b.type = Command::Type::Build;
    b.target = r.find(r.at, BuildingKind::Farm)->pos + Vec2{9.0f, 9.0f};
    for (uint32_t k : {9u, 100u, 255u, 100000u}) {
        b.building = k;
        CHECK(r.sim.command(r.at, b) != CommandResult::Ok);
    }
}

TEST(grain_flows_from_farm_to_workshop_to_hoplite) {
    Rig r;
    const Building* agora = r.find(r.at, BuildingKind::ToothField);
    for (int i = 0; i < 3; ++i) CHECK(r.sow(r.at, *agora, UnitKind::Worker) == CommandResult::Ok);
    CHECK(r.sow(r.at, *agora, UnitKind::Trader) == CommandResult::Ok);
    tend(r, 240);
    const Building* workshop = r.find(r.at, BuildingKind::Workshop);
    // Workers tended the farm, the trader carried grain over, the workshop turned it into arms.
    CHECK(workshop->stock > 0 || workshop->input > 0);
    CHECK(r.find(r.at, BuildingKind::Farm)->stock >= 0);
    // A Hoplite needs an Arm.
    const int arms = workshop->stock;
    if (arms > 0) {
        CHECK(r.sow(r.at, *workshop, UnitKind::Hoplite) == CommandResult::Ok);
        CHECK(r.find(r.at, BuildingKind::Workshop)->stock == arms - 1);
    }
}

TEST(a_hoplite_without_arms_is_refused) {
    Rig r;
    const Building* workshop = r.find(r.at, BuildingKind::Workshop);
    CHECK(r.sow(r.at, *workshop, UnitKind::Hoplite) == CommandResult::CannotAfford);
}

TEST(thebes_buy_arms_by_standing_at_the_workshop) {
    Rig r;
    const Building* w = r.find(r.at, BuildingKind::Workshop);
    const Building* agora = r.find(r.at, BuildingKind::ToothField);
    for (int i = 0; i < 3; ++i) r.sow(r.at, *agora, UnitKind::Worker);
    r.sow(r.at, *agora, UnitKind::Trader);
    tend(r, 300);
    CHECK(w->stock > 0);
    const double before = r.sim.player(r.at)->bronze;
    r.sim.spawn_unit(r.th, UnitKind::Runner, w->pos + Vec2{2.0f, 0});
    run(r.sim, 2);
    CHECK(r.sim.player(r.th)->arms >= 1);
    CHECK(r.sim.player(r.at)->bronze > before);
}

TEST(bots_run_an_athenian_economy_and_thebes_buy_its_arms) {
    SimConfig cfg;
    cfg.match_seconds = 3000.0f;
    cfg.kleos_goal = 100000;
    Sim sim(arena(), cfg);
    const uint8_t sp = sim.add_player(Faction::Sparta, "s", true), th = sim.add_player(Faction::Thebes, "t", true), at = sim.add_player(Faction::Athens, "a", true);
    sim.begin_match();
    Bot bs(1), bt(2), ba(3);
    int hoplites = 0, arms_peak = 0, doctrine_ticks = 0;
    for (int i = 0, n = int(900 * sim.config().tick_hz); i < n; ++i) {
        bs.think(sim, sp);
        bt.think(sim, th);
        ba.think(sim, at);
        sim.tick();
        doctrine_ticks += sim.doctrine_of(th) > 0;
        if (i % 60 == 0) {
            int h = 0;
            for (const auto& [id, u] : sim.units()) h += u.owner == at && u.kind == UnitKind::Hoplite && u.hp > 0;
            hoplites = std::max(hoplites, h);
            arms_peak = std::max(arms_peak, sim.player(th)->arms);
        }
    }
    CHECK(sim.kleos(Faction::Athens) > 0);  // it traded
    CHECK(hoplites > 0);
    std::printf("athens kleos %d, hoplites %d, theban arms peak %d, doctrine ticks %d\n", sim.kleos(Faction::Athens), hoplites, arms_peak, doctrine_ticks);
    CHECK(arms_peak >= 3);  // the Arms runner keeps fetching; the waves do not call it back
    CHECK(doctrine_ticks > 2 * 60 * 60);  // doctrines kept coming all match, not just once
}

TEST(razing_a_stocked_workshop_gives_the_hero_its_goods) {
    Rig r;
    const Building* agora = r.find(r.at, BuildingKind::ToothField);
    for (int i = 0; i < 3; ++i) r.sow(r.at, *agora, UnitKind::Worker);
    r.sow(r.at, *agora, UnitKind::Trader);
    tend(r, 300);
    const Building* w = r.find(r.at, BuildingKind::Workshop);
    CHECK(w->stock > 0);
    r.sim.damage_building_for_tests(w->id, 100000, r.sp);
    CHECK(r.sim.player(r.sp)->goods > 0);
}

TEST(the_argo_draws_provisions_from_athenian_farms) {
    Rig r;
    CHECK(!r.sim.argo_provisions(false));  // empty Farms: a hungry Argo
    const Building* agora = r.find(r.at, BuildingKind::ToothField);
    for (int i = 0; i < 3; ++i) r.sow(r.at, *agora, UnitKind::Worker);
    tend(r, 90);
    const Building* farm = r.find(r.at, BuildingKind::Farm);
    CHECK(farm->stock >= 2);
    const int before = farm->stock;
    const double bronze = r.sim.player(r.at)->bronze;
    CHECK(r.sim.argo_provisions(true));
    CHECK(farm->stock == before - 2);
    CHECK(r.sim.player(r.at)->bronze > bronze);
}

TEST(doctrines_and_raided_traders_are_announced) {
    Rig r;
    r.sim.give_arms_for_tests(r.th, 2);
    Command t;
    t.type = Command::Type::Trade;
    t.building = 1;
    r.sim.take_events();
    CHECK(r.sim.command(r.th, t) == CommandResult::Ok);
    bool began = false, ended = false;
    auto collect = [&] {
        for (const Event& e : r.sim.take_events())
            if (e.type == Event::Type::Doctrine) (e.value ? began : ended) = true;
    };
    collect();
    run(r.sim, 61);
    collect();
    CHECK(began);
    CHECK(ended);
    const uint32_t id = r.sim.spawn_unit(r.at, UnitKind::Trader, r.find(r.at, BuildingKind::Farm)->pos + Vec2{12.0f, 0});
    r.sim.damage_unit_for_tests(id, 100000, r.sp);
    bool raided = false;
    for (const Event& e : r.sim.take_events()) raided |= e.type == Event::Type::Raided && e.b == r.at;
    CHECK(raided);
}

TEST(the_two_cities_stand_apart_with_the_port_between_them) {
    std::string err;
    auto loaded = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    CHECK(loaded.has_value());
    auto map = std::make_shared<const GameMap>(std::move(*loaded));
    CHECK(map->prototype_problems().empty());
    const Vec2 thebes = map->start("thebes"), athens = map->start("athens");
    CHECK(distance(thebes, athens) > 240.0f);
    Sim sim(map, SimConfig{});
    const Vec2 port = sim.port().pos;
    CHECK(std::abs(distance(port, thebes) - distance(port, athens)) < 30.0f);
    CHECK(map->path_length(thebes, athens) > 0 && map->path_length(athens, port) > 0 && map->path_length(thebes, port) > 0);
    for (const auto& [id, n] : sim.nodes())
        if (n.side == Faction::Thebes) CHECK(distance(n.pos, thebes) <= 30.0f);
}

TEST(an_athenian_trader_fetches_theban_timber_and_the_workshop_makes_two_arms) {
    Rig r;
    const AthensConfig& a = r.sim.config().athens;
    Building mill;
    mill.id = 9000, mill.kind = BuildingKind::Sawmill, mill.faction = Faction::Thebes, mill.owner = r.th, mill.hp = 500;
    uint32_t workshop = 0;
    for (const auto& [id, b] : r.sim.buildings())
        if (b.owner == r.at && b.kind == BuildingKind::Workshop) workshop = id;
    CHECK(workshop != 0);
    mill.pos = r.sim.buildings().at(workshop).pos + Vec2{0.0f, 14.0f};
    r.sim.add_building_for_tests(mill);
    r.sim.give_wood_for_tests(r.th, 20);
    r.sim.give_grain_to_workshop_for_tests(workshop, 4);
    CHECK(r.sim.set_stance(r.th, Faction::Athens, Stance::Enemy) == CommandResult::Ok);
    CHECK(!r.sim.trade_open(Faction::Thebes, Faction::Athens));
    const uint32_t cart = r.sim.spawn_unit(r.at, UnitKind::Trader, mill.pos);
    uint32_t sawmill = 0;
    for (const auto& [id, b] : r.sim.buildings())
        if (b.kind == BuildingKind::Sawmill) sawmill = id;
    order(r.sim, r.at, cart, r.sim.buildings().at(sawmill).pos);
    run(r.sim, 0.1);  // (a moment: any longer and the Thebans reach the cart)
    CHECK(r.sim.units().at(cart).route[0] == 0);  // Thebes are not selling: no other market, so it waits
    CHECK(r.sim.athens_timber(r.at) == 0);  // Thebes keep their wood
    CHECK(r.sim.set_stance(r.th, Faction::Athens, Stance::Neutral) == CommandResult::Ok);
    const double wood = r.sim.player(r.th)->wood;
    order(r.sim, r.at, cart, r.sim.buildings().at(sawmill).pos);
    CHECK(r.sim.units().at(cart).route[1] == workshop);
    run(r.sim, 30);
    CHECK(r.sim.player(r.th)->wood < wood + double(a.timber_load));  // some left the Sawmill
    CHECK(r.sim.buildings().at(workshop).stock >= 3);                // more Arms than the 2 the Grain alone gives
}

TEST(thebes_can_refuse_timber_to_one_buyer_without_going_to_war) {
    Rig r;
    Building mill;
    mill.id = 9000, mill.kind = BuildingKind::Sawmill, mill.faction = Faction::Thebes, mill.owner = r.th, mill.hp = 500;
    uint32_t workshop = 0;
    for (const auto& [id, b] : r.sim.buildings())
        if (b.owner == r.at && b.kind == BuildingKind::Workshop) workshop = id;
    mill.pos = r.sim.buildings().at(workshop).pos + Vec2{0.0f, 14.0f};
    r.sim.add_building_for_tests(mill);
    r.sim.give_wood_for_tests(r.th, 20);
    Command c;
    c.type = Command::Type::Trade;
    c.building = kTimberAct + 1;  // not to Athens
    CHECK(r.sim.command(r.th, c) == CommandResult::Ok);
    CHECK(r.sim.timber_refused(Faction::Athens));
    CHECK(!r.sim.timber_refused(Faction::Merchants));
    CHECK(r.sim.trade_open(Faction::Thebes, Faction::Athens));  // still at peace
    const uint32_t cart = r.sim.spawn_unit(r.at, UnitKind::Trader, mill.pos);
    order(r.sim, r.at, cart, mill.pos);
    run(r.sim, 1.0);
    CHECK(r.sim.units().at(cart).route[0] == 0);
    CHECK(r.sim.units().at(cart).timber == 0);
    c.building = kTimberAct;  // sell again
    CHECK(r.sim.command(r.th, c) == CommandResult::Ok);
    const double wood = r.sim.player(r.th)->wood;
    order(r.sim, r.at, cart, mill.pos);
    run(r.sim, 1.0);
    CHECK(r.sim.player(r.th)->wood < wood);
}

TEST(thebes_can_eat_athenian_grain_and_a_fed_army_heals) {
    Rig r;
    Command eat;
    eat.type = Command::Type::Trade;
    eat.building = kRationsAct + 1;
    CHECK(r.sim.command(r.th, eat) == CommandResult::Ok);
    uint32_t field = 0;
    for (const auto& [id, b] : r.sim.buildings())
        if (b.owner == r.th && b.kind == BuildingKind::ToothField) field = id;
    const Vec2 home = r.sim.buildings().at(field).pos;
    const uint32_t hurt = r.sim.spawn_unit(r.th, UnitKind::Runner, home);
    r.sim.damage_unit_for_tests(hurt, 20, 255);
    const int before = r.sim.units().at(hurt).hp;
    r.sim.give_silver_for_tests(r.th, 500);
    const uint32_t trader = r.sim.spawn_unit(r.th, UnitKind::Trader, home);
    r.sim.set_grain_for_tests(trader, 3);
    order(r.sim, r.th, trader, home);
    run(r.sim, 3);
    CHECK(r.sim.units().at(trader).cargo == 0);
    CHECK(r.sim.fed_left() > 20.0f);
    CHECK(r.sim.units().at(hurt).hp > before);
}

TEST(fighters_escort_either_citys_trader_until_told_otherwise) {
    Rig r;
    uint32_t field = 0;
    for (const auto& [id, b] : r.sim.buildings())
        if (b.owner == r.th && b.kind == BuildingKind::ToothField) field = id;
    const Vec2 home = r.sim.buildings().at(field).pos;
    const uint32_t cart = r.sim.spawn_unit(r.at, UnitKind::Trader, home + Vec2{30.0f, 0.0f});  // Athens'
    const uint32_t guard = r.sim.spawn_unit(r.th, UnitKind::Runner, home);                      // a Theban
    Command go;
    go.type = Command::Type::Escort;
    go.building = cart;
    go.units = {guard};
    CHECK(r.sim.command(r.th, go) == CommandResult::Ok);
    run(r.sim, 12);
    CHECK(distance(r.sim.units().at(guard).pos, r.sim.units().at(cart).pos) <= 8.0f);
    Command stop;
    stop.type = Command::Type::Stop;
    stop.units = {guard};
    CHECK(r.sim.command(r.th, stop) == CommandResult::Ok);
    CHECK(r.sim.units().at(guard).escort == 0);
    go.building = guard;  // not a Trader
    CHECK(r.sim.command(r.th, go) == CommandResult::Invalid);
}

TEST(a_pact_needs_both_signatures_and_whoever_holds_it_up_pays) {
    Rig r;
    const PactConfig& c = r.sim.config().pact;
    run(r.sim, c.first_s + 1);
    CHECK(r.sim.pact().state == PactState::Offered);
    Command sign;
    sign.type = Command::Type::Trade;
    sign.building = kPactAct;
    CHECK(r.sim.command(r.th, sign) == CommandResult::Ok);
    CHECK(r.sim.pact().state == PactState::Offered);
    CHECK(r.sim.command(r.at, sign) == CommandResult::Ok);
    CHECK(r.sim.pact().state == PactState::Running && r.sim.pact().kind == PactKind::Arms);
    // Nothing forged in time: Athens pay.
    r.sim.give_silver_for_tests(r.th, 0);
    r.sim.give_silver_for_tests(r.at, 500);
    run(r.sim, c.run_s + 1);
    CHECK(r.sim.pact().state == PactState::Resting);
    CHECK(r.sim.player(r.th)->bronze >= double(c.forfeit));
    // The next one is for timber: Thebes cannot sign with the Sawmills shut, and shutting them after signing breaks it at once.
    run(r.sim, c.rest_s);
    CHECK(r.sim.pact().state == PactState::Offered && r.sim.pact().kind == PactKind::Timber);
    CHECK(r.sim.set_stance(r.th, Faction::Athens, Stance::Enemy) == CommandResult::Ok);
    CHECK(r.sim.command(r.th, sign) == CommandResult::NotAllowed);
    CHECK(r.sim.set_stance(r.th, Faction::Athens, Stance::Neutral) == CommandResult::Ok);
    CHECK(r.sim.command(r.th, sign) == CommandResult::Ok);
    CHECK(r.sim.command(r.at, sign) == CommandResult::Ok);
    r.sim.give_silver_for_tests(r.th, 500);
    const double athens = r.sim.player(r.at)->bronze;
    CHECK(r.sim.set_stance(r.th, Faction::Athens, Stance::Enemy) == CommandResult::Ok);
    run(r.sim, 1);
    CHECK(r.sim.pact().state == PactState::Resting);
    CHECK(r.sim.player(r.at)->bronze >= athens + double(c.forfeit) - 1.0);
}

TEST(a_met_pact_pays_kleos_to_both_cities) {
    Rig r;
    run(r.sim, r.sim.config().pact.first_s + 1);
    Command sign;
    sign.type = Command::Type::Trade;
    sign.building = kPactAct;
    CHECK(r.sim.command(r.th, sign) == CommandResult::Ok);
    CHECK(r.sim.command(r.at, sign) == CommandResult::Ok);
    Vec2 shop{};
    for (const auto& [id, b] : r.sim.buildings())
        if (b.owner == r.at && b.kind == BuildingKind::Workshop) shop = b.pos, r.sim.give_stock_for_tests(id, 3);
    r.sim.give_silver_for_tests(r.th, 500);
    const int thebes = r.sim.kleos(Faction::Thebes), athens = r.sim.kleos(Faction::Athens);
    r.sim.spawn_unit(r.th, UnitKind::Runner, shop + Vec2{3.0f, 0.0f});
    run(r.sim, 1);
    CHECK(r.sim.pact().state == PactState::Resting);
    CHECK(r.sim.kleos(Faction::Thebes) >= thebes + r.sim.config().pact.kleos);
    CHECK(r.sim.kleos(Faction::Athens) >= athens + r.sim.config().pact.kleos);
    CHECK_EQ(r.sim.pact().streak, 1);

    // The next one met is worth more; one nobody signs starts the row again.
    const PactConfig& c = r.sim.config().pact;
    run(r.sim, c.rest_s + 1);
    CHECK(r.sim.pact().state == PactState::Offered);
    run(r.sim, c.offer_s + 1);
    CHECK(r.sim.pact().state == PactState::Resting);
    CHECK_EQ(r.sim.pact().streak, 0);
}

TEST(a_merchant_festival_pays_double_for_loads_and_gives_corinth_kleos) {
    Rig r;
    const uint8_t mc = r.sim.add_player(Faction::Merchants, "m", false);
    Command hold;
    hold.type = Command::Type::Trade;
    hold.building = uint32_t(MerchantAction::Festival);
    CHECK(r.sim.command(r.th, hold) != CommandResult::Ok);
    const double silver = r.sim.player(mc)->bronze;
    CHECK(r.sim.command(mc, hold) == CommandResult::Ok);
    CHECK(r.sim.player(mc)->bronze == silver - r.sim.config().merchants.festival_cost);
    CHECK(r.sim.command(mc, hold) == CommandResult::OnCooldown);
    const int before = r.sim.kleos(Faction::Merchants);
    const double bronze = r.sim.player(r.th)->bronze;
    const uint32_t trader = r.sim.spawn_unit(r.th, UnitKind::Trader, r.sim.port().pos);
    r.sim.set_grain_for_tests(trader, 6);
    order(r.sim, r.th, trader, r.sim.port().pos);
    run(r.sim, 1);
    CHECK(r.sim.units().at(trader).cargo == 0);
    CHECK(r.sim.player(r.th)->bronze >= bronze + 1.8 * 6 * r.sim.config().trade.port_bronze - 1.0);  // (the harbour fee comes off the first half)
    CHECK(r.sim.kleos(Faction::Merchants) == before + 3);
    const uint32_t goods = r.sim.spawn_unit(r.th, UnitKind::Trader, r.sim.port().pos);  // not only Grain
    r.sim.set_cargo_for_tests(goods, 2);
    order(r.sim, r.th, goods, r.sim.port().pos);
    run(r.sim, 1);
    CHECK(r.sim.kleos(Faction::Merchants) == before + 4);
    run(r.sim, r.sim.config().merchants.festival_s);
    CHECK(r.sim.merchant().festival_left == 0);
    CHECK(r.sim.command(mc, hold) != CommandResult::Ok);  // resting
    CHECK(r.sim.festival_price() == r.sim.config().merchants.festival_cost + r.sim.config().merchants.festival_step);
}

TEST(athens_can_close_the_farms_to_thebes_and_send_grain_to_market) {
    Rig r;
    uint32_t farm = 0, shop = 0;
    for (const auto& [id, b] : r.sim.buildings()) {
        if (b.owner == r.at && b.kind == BuildingKind::Farm) farm = id;
        if (b.owner == r.at && b.kind == BuildingKind::Workshop) shop = id;
    }
    CHECK(r.sim.set_stance(r.at, Faction::Thebes, Stance::Enemy) == CommandResult::Ok);
    Command c;
    c.type = Command::Type::Trade;
    r.sim.give_silver_for_tests(r.th, 500);
    r.sim.give_grain_to_farm_for_tests(farm, 6);
    const uint32_t theban = r.sim.spawn_unit(r.th, UnitKind::Trader, r.sim.buildings().at(farm).pos);
    order(r.sim, r.th, theban, r.sim.buildings().at(farm).pos);
    run(r.sim, 0.1);  // (a moment: any longer and the Athenians reach the cart)
    CHECK(r.sim.units().at(theban).cargo == 0);
    CHECK(r.sim.set_stance(r.at, Faction::Thebes, Stance::Neutral) == CommandResult::Ok);
    c.building = kForgeAct + 1;
    CHECK(r.sim.command(r.at, c) == CommandResult::Ok);
    const int input = r.sim.buildings().at(shop).input;
    order(r.sim, r.at, r.sim.spawn_unit(r.at, UnitKind::Trader, r.sim.buildings().at(farm).pos), r.sim.buildings().at(farm).pos);
    run(r.sim, 20);
    CHECK(r.sim.buildings().at(shop).input <= input);
}

TEST(a_city_keeps_the_load_of_an_enemy_cart_it_cuts_down) {
    Rig r;
    const Vec2 road = r.sim.map().start("sparta");
    const uint32_t cart = r.sim.spawn_unit(r.at, UnitKind::Trader, road);
    r.sim.set_grain_for_tests(cart, 4);
    r.sim.spawn_unit(r.th, UnitKind::Runner, road + Vec2{1.5f, 0.0f});
    run(r.sim, 2);
    CHECK(r.sim.units().count(cart) == 1 && r.sim.units().at(cart).cargo == 4);  // neutral: they hold fire
    CHECK(r.sim.set_stance(r.th, Faction::Athens, Stance::Enemy) == CommandResult::Ok);
    const double silver = r.sim.player(r.th)->bronze;
    run(r.sim, 20);
    CHECK(r.sim.units().count(cart) == 0 || r.sim.units().at(cart).hp <= 0);
    CHECK(r.sim.player(r.th)->bronze > silver);
    CHECK(r.sim.stance(r.at, Faction::Thebes) == Stance::Enemy);  // the blow made it war
}

TEST(the_third_pact_is_for_grain_and_theban_traders_meet_it_at_the_farms) {
    Rig r;
    const PactConfig& c = r.sim.config().pact;
    run(r.sim, c.first_s + 1);
    for (int k = 0; k < 2; ++k) run(r.sim, c.offer_s + c.rest_s);  // let Arms and timber lapse
    CHECK(r.sim.pact().state == PactState::Offered && r.sim.pact().kind == PactKind::Grain);
    Command sign;
    sign.type = Command::Type::Trade;
    sign.building = kPactAct;
    CHECK(r.sim.command(r.th, sign) == CommandResult::Ok);
    CHECK(r.sim.command(r.at, sign) == CommandResult::Ok);
    uint32_t farm = 0;
    for (const auto& [id, b] : r.sim.buildings())
        if (b.owner == r.at && b.kind == BuildingKind::Farm) farm = id;
    r.sim.give_silver_for_tests(r.th, 500);
    r.sim.give_grain_to_farm_for_tests(farm, c.grain_need);
    const int before = r.sim.kleos(Faction::Athens);
    order(r.sim, r.th, r.sim.spawn_unit(r.th, UnitKind::Trader, r.sim.buildings().at(farm).pos), r.sim.buildings().at(farm).pos);
    run(r.sim, 1);
    CHECK(r.sim.pact().state == PactState::Resting);
    CHECK(r.sim.kleos(Faction::Athens) >= before + c.kleos);
}

TEST(corinth_sets_the_harbour_fee_the_cities_pay_at_the_port) {
    Rig r;
    const uint8_t mc = r.sim.add_player(Faction::Merchants, "m", false);
    Command c;
    c.type = Command::Type::Trade;
    c.building = uint32_t(MerchantAction::SetPrice);
    c.target = {5.0f, 200.0f};
    CHECK(r.sim.command(mc, c) == CommandResult::Ok);
    r.sim.give_silver_for_tests(mc, 0);
    r.sim.give_silver_for_tests(r.th, 0);
    const uint32_t cart = r.sim.spawn_unit(r.th, UnitKind::Trader, r.sim.port().pos);
    r.sim.set_cargo_for_tests(cart, 10);
    order(r.sim, r.th, cart, r.sim.port().pos);
    run(r.sim, 1);
    const int pay = 10 * r.sim.config().trade.port_bronze;
    CHECK(r.sim.player(mc)->bronze >= double(pay * r.sim.config().athens.harbour_fee_pct * 2 / 100));
    // Smugglers bring the raised fee back down to the usual one for Thebes
    r.sim.give_silver_for_tests(mc, 0);
    const_cast<Player*>(r.sim.player(r.th))->arms = r.sim.config().doctrine.arms_cost;
    Command d;
    d.type = Command::Type::Trade;
    d.building = 5;
    CHECK(r.sim.command(r.th, d) == CommandResult::Ok);
    const double had = r.sim.player(mc)->bronze;
    const uint32_t again = r.sim.spawn_unit(r.th, UnitKind::Trader, r.sim.port().pos);
    r.sim.set_cargo_for_tests(again, 10);
    order(r.sim, r.th, again, r.sim.port().pos);
    run(r.sim, 1);
    CHECK(r.sim.player(mc)->bronze - had == double(pay * r.sim.config().athens.harbour_fee_pct / 100));
}

TEST(athens_imported_timber_is_stacked_at_a_workshop) {
    SimConfig c;
    c.economy.scarce = true;
    Sim sim(arena(), c);
    const uint8_t at = sim.add_player(Faction::Athens, "a", false), mc = sim.add_player(Faction::Merchants, "m", false);
    sim.begin_match();
    const_cast<Player*>(sim.player(mc))->bronze = 200;
    Command cmd;
    cmd.type = Command::Type::Trade;
    cmd.building = uint32_t(MerchantAction::Import);
    cmd.target = {2, 0};
    CHECK(sim.command(mc, cmd) == CommandResult::Ok);
    for (int i = 0; i < int((c.merchants.ship_s + 1) * sim.config().tick_hz); ++i) sim.tick();
    int stacked = 0;
    for (const auto& [id, b] : sim.buildings())
        if (b.kind == BuildingKind::Workshop && b.owner == at) stacked += b.timber;
    CHECK(stacked == c.merchants.import_timber);
    CHECK(sim.player(at)->wood == 0);
}

TEST(athens_offering_takes_the_other_citys_goods_and_rests) {
    SimConfig c;
    c.economy.scarce = true;
    Sim sim(arena(), c);
    const uint8_t th = sim.add_player(Faction::Thebes, "t", false), at = sim.add_player(Faction::Athens, "a", false);
    sim.begin_match();
    auto offer = [&](uint8_t who) {
        Command cmd;
        cmd.type = Command::Type::Trade;
        cmd.building = kOfferingAct;
        return sim.command(who, cmd);
    };
    for (uint8_t i : {th, at}) const_cast<Player*>(sim.player(i))->bronze = 500;
    CHECK(offer(th) == CommandResult::CannotAfford);  // no Athenian Arms
    CHECK(offer(at) == CommandResult::CannotAfford);  // no Theban timber
    const_cast<Player*>(sim.player(th))->arms = 5;
    const int before = sim.kleos(Faction::Thebes);
    CHECK(offer(th) == CommandResult::Ok);
    CHECK(sim.player(th)->arms == 1);
    CHECK(sim.kleos(Faction::Thebes) == before + c.athens.offering_kleos);
    CHECK(offer(th) == CommandResult::OnCooldown);
    for (const auto& [id, b] : sim.buildings())
        if (b.kind == BuildingKind::Workshop && b.owner == at) const_cast<Building&>(b).timber = 3;
    CHECK(offer(at) == CommandResult::Ok);
    CHECK(sim.kleos(Faction::Athens) >= c.athens.offering_kleos);
}

// Road silver: paid on arrival from the other end, more on the Exchange road, nothing between neighbouring posts.
TEST(trader_roads_pay_by_distance_only_on_arrival) {
    const Rig probe;
    const Vec2 a = probe.sim.posts()[0].pos, b = probe.sim.posts()[1].pos, shop = probe.sim.shop().pos;
    // Three minutes of `traders` on the road from a to `to`: what each was paid. `post_m` = metres per silver, post to post.
    const auto earned = [&](Vec2 to, int traders, float post_m) {
        SimConfig c;
        c.trade.post_stock_cap = 0;  // no goods to buy, so every payment seen is the road's
        c.trade.road_post_m = post_m;
        c.objectives.beast_count = 0;  // the arena is small: beasts would eat the Traders
        c.trade.road_exchange_m = distance(a, shop) / 3.5f;
        Rig r(c);
        r.sim.give_silver_for_tests(r.th, 0);  // a broke city: the road needs no capital
        std::vector<uint32_t> carts;
        for (int i = 0; i < traders; ++i) {
            carts.push_back(r.sim.spawn_unit(r.th, UnitKind::Trader, a));
            order(r.sim, r.th, carts.back(), a);
            order(r.sim, r.th, carts.back(), to, true);
        }
        std::map<uint32_t, int> got;
        for (int i = 0; i < 60 * 180; ++i) {
            r.sim.tick();
            for (const Event& e : r.sim.take_events())
                if (e.type == Event::Type::PortSale && std::count(carts.begin(), carts.end(), e.a) ) got[e.a] += e.value;
        }
        return got;
    };
    const float far = distance(a, b) / 1.5f;  // one silver a leg
    CHECK(earned(b, 1, far).size() == 1);
    CHECK(earned(b, 1, distance(a, b) + 1.0f).empty());  // side by side: nothing
    CHECK(earned(b, 3 + 2, far).size() == 3);            // only so many of a city's Traders are paid
    const auto posts = earned(b, 1, far), exchange = earned(shop, 1, far);
    CHECK(!posts.empty() && !exchange.empty());
    CHECK(exchange.begin()->second > posts.begin()->second);
}

TEST(a_route_between_two_posts_trades_at_both_ends_and_finds_another_market_or_waits) {
    SimConfig quiet;
    quiet.world_events.enabled = false;  // the route is the subject: a plague or a flood would take the cart or the road
    Rig r(quiet);
    const TradeConfig& t = r.sim.config().trade;
    CHECK(r.sim.posts().size() >= 2);
    const TradePost a = r.sim.posts()[0], b = r.sim.posts()[1];
    r.sim.give_silver_for_tests(r.th, 500);
    run(r.sim, t.post_regen_s * 4);
    const uint32_t cart = r.sim.spawn_unit(r.th, UnitKind::Trader, a.pos);
    order(r.sim, r.th, cart, a.pos);
    order(r.sim, r.th, cart, b.pos, true);
    CHECK(r.sim.units().at(cart).route[0] == a.id);
    CHECK(r.sim.units().at(cart).route[1] == b.id);
    int sales = 0;
    for (int i = 0; i < 60 * 180; ++i) {
        r.sim.tick();
        for (const Event& e : r.sim.take_events())
            if (e.type == Event::Type::PortSale && e.a == cart) sales |= distance(e.pos, a.pos) < 1.0f ? 1 : distance(e.pos, b.pos) < 1.0f ? 2 : 0;
    }
    CHECK(sales == 3);  // it sold at each end
    // Its far end burns: it takes another place of the kind, or stops.
    uint32_t farm = 0;
    for (const auto& [id, bl] : r.sim.buildings())
        if (bl.owner == r.at && bl.kind == BuildingKind::Farm) farm = id;
    const uint32_t athenian = r.sim.spawn_unit(r.at, UnitKind::Trader, r.sim.buildings().at(farm).pos);
    order(r.sim, r.at, athenian, r.sim.buildings().at(farm).pos);
    CHECK(r.sim.units().at(athenian).route[0] == farm);
    r.sim.damage_building_for_tests(farm, 100000, r.sp);
    run(r.sim, 20);
    CHECK(r.sim.units().at(athenian).route[0] != farm);
    CHECK(r.sim.units().at(athenian).route[0] == 0);  // there was only the one Farm
    CHECK(r.sim.units().at(athenian).order == Unit::Order::Idle);
    // A plain order elsewhere ends a route.
    const uint32_t other = r.sim.spawn_unit(r.th, UnitKind::Trader, a.pos);  // (beasts may have had the first)
    order(r.sim, r.th, other, a.pos);
    CHECK(r.sim.units().at(other).route[0] == a.id);
    order(r.sim, r.th, other, r.sim.map().start("thebes"));
    CHECK(r.sim.units().at(other).route[0] == 0);
    // So does a Shift click on nothing: the Trader goes where it was sent, not off to the corner of the map.
    order(r.sim, r.th, other, a.pos);
    order(r.sim, r.th, other, r.sim.map().start("thebes"), true);
    CHECK(r.sim.units().at(other).route[0] == 0);
    CHECK(distance(r.sim.units().at(other).goal, r.sim.map().start("thebes")) < 6.0f);
}

TEST(corinths_caravans_buy_no_grain_across_an_enmity) {
    Rig r;
    const uint8_t mc = r.sim.add_player(Faction::Merchants, "m", false);
    const Building* farm = r.find(r.at, BuildingKind::Farm);
    Command grow;
    grow.type = Command::Type::Move;
    for (const auto& [id, u] : r.sim.units())
        if (u.owner == r.at && u.kind == UnitKind::Worker) grow.units.push_back(id);
    grow.units.push_back(r.sim.spawn_unit(r.at, UnitKind::Worker, farm->pos + Vec2{3.0f, 0.0f}));
    grow.target = farm->pos;
    CHECK(r.sim.command(r.at, grow) == CommandResult::Ok);
    run(r.sim, 60);  // Grain on the Farm
    CHECK(farm->stock > 0);
    CHECK(r.sim.set_stance(r.at, Faction::Merchants, Stance::Enemy) == CommandResult::Ok);
    r.sim.give_silver_for_tests(mc, 100);
    Command send;
    send.type = Command::Type::Move;
    send.units = {r.sim.spawn_unit(mc, UnitKind::Trader, farm->pos + Vec2{3.0f, 0.0f})};
    send.target = farm->pos;
    CHECK(r.sim.command(mc, send) == CommandResult::Ok);
    (void)r.sim.take_events();
    run(r.sim, 2);
    for (const Event& e : r.sim.take_events()) CHECK(e.type != Event::Type::GrainSold);
    // At peace the same order buys Grain, and the port pays it back double on the margin.
    CHECK(r.sim.set_stance(r.at, Faction::Merchants, Stance::Neutral) == CommandResult::Ok);
    CHECK(r.sim.set_stance(mc, Faction::Athens, Stance::Neutral) == CommandResult::Ok);  // (the fighting made it mutual)
    send.units = {r.sim.spawn_unit(mc, UnitKind::Trader, farm->pos + Vec2{3.0f, 0.0f})};
    CHECK(r.sim.command(mc, send) == CommandResult::Ok);
    bool bought = false;
    for (int i = 0; i < 600 && !bought; ++i) {
        r.sim.tick();
        for (const Event& e : r.sim.take_events()) bought |= e.type == Event::Type::GrainSold;
    }
    CHECK(bought);
}

TEST(a_shieldwall_keeps_pace_with_the_cart_it_walks_with_and_keeps_it_covered) {
    Rig r;
    uint32_t field = 0;
    for (const auto& [id, b] : r.sim.buildings())
        if (b.owner == r.th && b.kind == BuildingKind::ToothField) field = id;
    const Vec2 home = r.sim.buildings().at(field).pos;
    const uint32_t cart = r.sim.spawn_unit(r.th, UnitKind::Trader, home);
    const uint32_t shield = r.sim.spawn_unit(r.th, UnitKind::Shieldwall, home);
    Command go;
    go.type = Command::Type::Escort;
    go.building = cart;
    go.units = {shield};
    CHECK(r.sim.command(r.th, go) == CommandResult::Ok);
    order(r.sim, r.th, cart, home + Vec2{40.0f, 0.0f});
    for (int s = 0; s < 8; ++s) {
        run(r.sim, 1);
        CHECK(distance(r.sim.units().at(shield).pos, r.sim.units().at(cart).pos) <= kShieldAura);
    }
}

TEST(athenian_pikemen_stop_nothing_hit_less_and_are_tougher_and_dearer_than_the_theban_spearman) {
    Rig r;
    uint32_t field = 0;
    for (const auto& [id, b] : r.sim.buildings())
        if (b.owner == r.th && b.kind == BuildingKind::ToothField) field = id;
    const Vec2 home = r.sim.buildings().at(field).pos;
    const uint32_t cart = r.sim.spawn_unit(r.at, UnitKind::Trader, home + Vec2{20.0f, 0.0f});
    const uint32_t one = r.sim.spawn_unit(r.at, UnitKind::Hoplite, home + Vec2{22.0f, 0.0f});
    r.sim.spawn_unit(r.at, UnitKind::Hoplite, home + Vec2{23.5f, 0.0f});
    CHECK(!r.sim.shielded(r.sim.units().at(cart)));
    CHECK(!r.sim.shielded(r.sim.units().at(one)));
    const UnitStats &pike = stats_of(UnitKind::Hoplite), &spear = stats_of(UnitKind::Shieldwall);
    CHECK_EQ(pike.hp, 160);
    CHECK(pike.hp > spear.hp);
    CHECK(pike.damage < spear.damage);
    CHECK(pike.cost > spear.cost);
}

TEST(a_theban_trader_sells_spare_wood_to_an_athenian_workshop) {
    SimConfig c;
    c.economy.scarce = true;
    apply_scarce(c);
    Rig r{c};
    const AthensConfig& a = r.sim.config().athens;
    Building mill;
    mill.id = 9000, mill.kind = BuildingKind::Sawmill, mill.faction = Faction::Thebes, mill.owner = r.th, mill.hp = 500;
    mill.pos = r.find(r.th, BuildingKind::ToothField)->pos + Vec2{8, 0};
    const_cast<std::map<uint32_t, Building>&>(r.sim.buildings())[mill.id] = mill;
    const uint32_t cart = r.sim.spawn_unit_for_tests(r.th, UnitKind::Trader, mill.pos);
    Player& th = const_cast<Player&>(*r.sim.player(r.th));
    Player& at = const_cast<Player&>(*r.sim.player(r.at));
    th.wood = 20, th.bronze = 0, at.bronze = 20;
    order(r.sim, r.th, cart, mill.pos);
    run(r.sim, 180);
    const Building& wk = *r.find(r.at, BuildingKind::Workshop);
    CHECK(wk.timber == a.timber_wanted);  // stacked no higher
    CHECK(th.bronze >= double(a.timber_wanted * a.timber_price));
    CHECK(th.wood >= 20 - a.timber_wanted - a.timber_load);

    // Athens nearly broke: nothing more is taken from them.
    const_cast<Building&>(wk).timber = 0;
    at.bronze = 0;
    run(r.sim, 30);
    CHECK(wk.timber == 0);

    // A route from the Sawmill to anywhere else carries no wood off: it would ride on the cart for good.
    const uint32_t other = r.sim.spawn_unit_for_tests(r.th, UnitKind::Trader, mill.pos);
    order(r.sim, r.th, other, mill.pos);
    Command second;
    second.type = Command::Type::Move;
    second.units = {other};
    second.target = r.sim.port().pos;
    second.building = 1;
    CHECK(r.sim.command(r.th, second) == CommandResult::Ok);
    int carried = 0, seconds = 0;
    for (; seconds < 180 && r.sim.units().count(other); ++seconds) {
        run(r.sim, 1);
        if (r.sim.units().count(other)) carried = std::max(carried, r.sim.units().at(other).timber);
    }
    CHECK(carried == 0);
}

// A scarce-economy city earns about 150 silver in ten minutes (Corinth about 1,000): a price left at the old scale shows here.
TEST(no_scarce_price_or_reward_is_beyond_what_its_seat_earns) {
    SimConfig c;
    c.economy.scarce = c.economy.tiered = true;
    apply_scarce(c);
    const EconomyConfig& e = c.economy;
    const AthensConfig& a = c.athens;
    const MerchantConfig& m = c.merchants;
    for (const int silver : {e.sawmill_bronze, e.barracks_bronze, e.pit_bronze, e.tower_bronze, e.forge_bronze, e.library_bronze, a.agora_cost, a.farm_cost, a.workshop_cost,
                             a.library_silver, a.offering_silver, a.arm_price, a.dear_arm_price, a.smuggled_arm_price, c.stratagem.decree_silver, c.stratagem.porters_silver,
                             m.hire_cost + m.poach_premium, m.cutthroat_hire + m.poach_premium, c.tannery.tannery_bronze, c.tannery.athens_tannery_bronze, c.tannery.pelt_price,
                             c.adamant.price, c.adamant.craftsman_silver, c.adamant.ore_price, c.adamant.fire_price, c.adamant.bar_sale, c.pact.forfeit,
                             c.world_events.star_bronze, c.gods.lode_bronze})
        CHECK(silver <= 30);
    for (const int silver : {m.ship_cost, m.import_cost, m.guard_cost, m.cutthroat_cost, m.caravan_cost, m.festival_cost + 4 * m.festival_step}) CHECK(silver <= 300);
}

struct LoanRig {
    Sim sim;
    uint8_t th, mc;
    static SimConfig cfg() {
        SimConfig c;
        c.match_seconds = 3000.0f, c.kleos_goal = 100000;
        c.economy.scarce = true;
        apply_scarce(c);
        c.loan.first_s = 0;
        return c;
    }
    LoanRig() : sim(arena(), cfg()) {
        sim.add_player(Faction::Sparta, "s", false);
        th = sim.add_player(Faction::Thebes, "t", false);
        mc = sim.add_player(Faction::Merchants, "m", false);
        sim.begin_match();
    }
    Player& player(uint8_t i) { return const_cast<Player&>(*sim.player(i)); }
    CommandResult trade(uint8_t who, uint32_t act, float x = 0) {
        Command c;
        c.type = Command::Type::Trade;
        c.building = act;
        c.target = {x, 0};
        return sim.command(who, c);
    }
    LoanState state() const { return sim.loan(Faction::Thebes).state; }
    void borrow() {
        CHECK(trade(mc, uint32_t(MerchantAction::Lend), 1) == CommandResult::Ok);
        CHECK(trade(th, kLoanAct) == CommandResult::Ok);
    }
};

TEST(a_loan_is_offered_taken_and_paid_off) {
    LoanRig r;
    const LoanConfig& c = r.sim.config().loan;
    r.player(r.th).bronze = 1;
    const double corinth = r.player(r.mc).bronze;
    CHECK(r.trade(r.th, kLoanAct) == CommandResult::Invalid);  // nothing on offer
    r.borrow();
    CHECK(r.player(r.th).bronze == 1 + c.silver);
    CHECK(r.player(r.mc).bronze == corinth - c.silver);
    CHECK(r.trade(r.mc, uint32_t(MerchantAction::Lend), 1) == CommandResult::OnCooldown);  // one at a time
    CHECK(r.trade(r.th, kLoanAct) == CommandResult::CannotAfford);                          // 11 held, 13 owed
    r.player(r.th).bronze = 20;
    CHECK(r.trade(r.th, kLoanAct) == CommandResult::Ok);
    CHECK(r.state() == LoanState::None);
    CHECK(r.player(r.th).bronze == 20 - c.owed);
    CHECK(r.player(r.mc).bronze == corinth - c.silver + c.owed);
}

TEST(a_loan_not_paid_in_time_takes_what_the_city_holds_and_then_its_income) {
    LoanRig r;
    const LoanConfig& c = r.sim.config().loan;
    r.borrow();
    r.player(r.th).bronze = 0;
    run(r.sim, c.run_s - 1);
    r.player(r.th).bronze = 3;
    run(r.sim, 2);
    CHECK(r.state() == LoanState::Defaulted);
    CHECK(r.sim.loan(Faction::Thebes).owed == 15);  // 13 owed, 3 taken, half again on the other 10
    r.player(r.th).bronze = 7;
    run(r.sim, 0.1);
    CHECK(r.player(r.th).bronze < 1);
    r.player(r.th).bronze = 30;
    run(r.sim, 0.1);
    CHECK(r.state() == LoanState::None);
}

TEST(the_spartan_is_paid_for_a_defaulted_citys_people) {
    LoanRig r;
    const uint8_t sp = r.sim.add_player(Faction::Sparta, "s", false);
    r.borrow();
    r.player(r.th).bronze = 0;
    run(r.sim, r.sim.config().loan.run_s + 1);
    CHECK(r.state() == LoanState::Defaulted);
    const double before = r.player(sp).drachma;
    const uint32_t a = r.sim.spawn_unit_for_tests(r.th, UnitKind::Runner, r.sim.units().begin()->second.pos + Vec2{0, 6});
    r.sim.damage_unit_for_tests(a, 100000, sp);
    CHECK(r.player(sp).drachma >= before + r.sim.config().trade.kill_drachma + kCollectorDrachma);
}

TEST(a_debtor_who_strikes_a_caravan_defaults) {
    LoanRig r;
    r.borrow();
    const Vec2 at = r.sim.units().begin()->second.pos + Vec2{0, 6};
    r.sim.spawn_unit_for_tests(r.mc, UnitKind::Trader, at);
    const uint32_t spear = r.sim.spawn_unit_for_tests(r.th, UnitKind::Runner, at + Vec2{1, 0});
    Command war;
    war.type = Command::Type::Stance;
    war.building = uint32_t(Faction::Merchants) | (uint32_t(Stance::Enemy) << 8);
    CHECK(r.sim.command(r.th, war) == CommandResult::Ok);
    Command strike;
    strike.type = Command::Type::AttackMove;
    strike.units = {spear};
    strike.target = at;
    CHECK(r.sim.command(r.th, strike) == CommandResult::Ok);
    run(r.sim, 10);
    CHECK(r.state() == LoanState::Defaulted);
}

TEST(athens_the_offering_tripods_silver_can_be_taken_once) {
    SimConfig c;
    c.economy.scarce = true;
    Sim sim(arena(), c);
    const uint8_t th = sim.add_player(Faction::Thebes, "t", false), sp = sim.add_player(Faction::Sparta, "s", false);
    sim.begin_match();
    const_cast<Player*>(sim.player(th))->bronze = 500;
    const_cast<Player*>(sim.player(th))->arms = 5;
    Command cmd;
    cmd.type = Command::Type::Trade;
    cmd.building = kOfferingAct;
    CHECK(sim.command(th, cmd) == CommandResult::Ok);
    Vec2 at{};
    for (const Site& s : sim.sites())
        if (s.kind == SiteKind::Tripod) at = s.pos;
    const double before = sim.player(sp)->drachma;
    sim.teleport_hero(sim.player(sp)->hero, at);
    sim.tick();
    CHECK(sim.player(sp)->drachma == before + sim.config().scenery.tripod_drachma);
    for (const Site& s : sim.sites()) CHECK(s.kind != SiteKind::Tripod);  // gone once taken
}

TEST(client_health_bars_measure_every_unit_against_its_real_health) {
    std::ifstream in(std::string(GORGO_MAPS_DIR) + "/../client/scripts/models.gd");
    std::string line;
    while (std::getline(in, line) && line.rfind("const UNIT_HP := [", 0) != 0) {}
    std::istringstream list(line.substr(std::min(line.size(), line.find('[') + 1)));
    for (int k = 1; k <= int(UnitKind::Cutthroat); ++k) {
        int hp = 0;
        char comma = 0;
        list >> hp >> comma;
        CHECK_EQ(hp, stats_of(UnitKind(k)).hp);
    }
}

TEST(a_priest_lays_a_field_that_slows_the_spartan_and_it_fades) {
    Rig r;
    const Building* agora = r.find(r.at, BuildingKind::ToothField);
    CHECK(r.sim.spawn_unit_for_tests(r.at, UnitKind::Priest, agora->pos + Vec2{6.0f, 0.0f}) != 0);
    const uint32_t hero = r.sim.player(r.sp)->hero;
    r.sim.place_hero_for_tests(hero, agora->pos + Vec2{14.0f, 0.0f});
    CHECK(r.sim.set_stance(r.at, Faction::Sparta, Stance::Neutral) == CommandResult::Ok);
    run(r.sim, 1.0);
    CHECK(r.sim.slow_fields().empty());  // a city at peace with him throws nothing
    CHECK(r.sim.set_stance(r.at, Faction::Sparta, Stance::Enemy) == CommandResult::Ok);
    r.sim.place_hero_for_tests(hero, agora->pos + Vec2{14.0f, 0.0f});
    run(r.sim, 0.5);
    CHECK_EQ(r.sim.slow_fields().size(), size_t(1));
    CHECK_EQ(r.sim.effective_speed_pct(hero), r.sim.config().gods.lame_speed_pct);
    r.sim.place_hero_for_tests(hero, agora->pos + Vec2{60.0f, 0.0f});  // out of it he walks as before
    CHECK_EQ(r.sim.effective_speed_pct(hero), 100);
    run(r.sim, 7.0);
    CHECK(r.sim.slow_fields().empty());
}

TEST(only_athens_raise_priests) {
    Rig r;
    r.sim.give_silver_for_tests(r.at, 1000);
    CHECK(r.sow(r.at, *r.find(r.at, BuildingKind::ToothField), UnitKind::Priest) == CommandResult::Ok);
    r.sim.give_silver_for_tests(r.th, 1000);
    CHECK(r.sow(r.th, *r.find(r.th, BuildingKind::ToothField), UnitKind::Priest) != CommandResult::Ok);
}
