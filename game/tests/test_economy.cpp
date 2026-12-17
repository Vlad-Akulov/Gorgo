// The tiered Theban economy: wood from Sawmills, buildings that cost wood, blueprints from the shop, one building per troop kind.
#include <cmath>
#include <memory>

#include "gorgo/game/bots.h"
#include "gorgo/game/sim.h"
#include "test.h"

using namespace gorgo::game;

namespace {
std::shared_ptr<const GameMap> proto() {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load proto0: " + err);
    return std::make_shared<const GameMap>(std::move(*m));
}
}  // namespace

TEST(economy_shieldwalls_need_a_barracks_and_a_barracks_needs_the_blueprint) {
    SimConfig cfg;
    cfg.economy.tiered = true;
    cfg.start_bronze = 1000;
    Sim sim(proto(), cfg);
    sim.add_player(Faction::Sparta, "s", false);
    const uint8_t th = sim.add_player(Faction::Thebes, "t", false);
    sim.begin_match();
    uint32_t field = 0;
    Vec2 at;
    for (const auto& [id, b] : sim.buildings())
        if (b.owner == th && b.kind == BuildingKind::ToothField) field = id, at = b.pos;
    CHECK(field != 0);
    Command sow;
    sow.type = Command::Type::Sow;
    sow.building = field;
    sow.kind = UnitKind::Shieldwall;
    CHECK(sim.command(th, sow) == CommandResult::Invalid);  // a tooth field raises runners, workers and traders
    sow.kind = UnitKind::Runner;
    CHECK(sim.command(th, sow) == CommandResult::Ok);
    Command build;
    build.type = Command::Type::Build;
    build.building = uint32_t(BuildingKind::Barracks);
    build.target = sim.map().nearest_walkable(at + Vec2{9, 0});
    CHECK(sim.command(th, build) == CommandResult::Locked);  // no blueprint yet
    build.building = uint32_t(BuildingKind::Sawmill);
    CHECK(sim.command(th, build) == CommandResult::Ok);
    CHECK(sim.player(th)->wood == 60.0);                    // a sawmill costs Bronze only
    build.building = uint32_t(BuildingKind::ToothField);
    bool raised = false;
    for (int i = 0; i < 12 && !raised; ++i) {
        build.target = sim.map().nearest_walkable(at + Vec2{std::cos(float(i)), std::sin(float(i))} * 13.0f);
        raised = sim.command(th, build) == CommandResult::Ok;
    }
    CHECK(raised);
    CHECK(sim.player(th)->wood == 30.0);                    // a field costs 30 wood
}

TEST(economy_a_bot_match_cuts_wood_buys_blueprints_and_raises_a_barracks) {
    SimConfig cfg;
    cfg.economy.tiered = true;
    cfg.match_seconds = 420.0f;
    cfg.kleos_goal = 100000;
    cfg.weapon_seed = 5;
    Sim sim(proto(), cfg);
    const uint8_t sp = sim.add_player(Faction::Sparta, "s", true);
    const uint8_t th = sim.add_player(Faction::Thebes, "t", true);
    const uint8_t gd = sim.add_player(Faction::Gods, "g", true);
    const uint8_t mc = sim.add_player(Faction::Merchants, "m", true);
    sim.begin_match();
    Bot bs(1), bt(1), bg(1), bm(1);
    double wood_cut = 0;
    int sawmills = 0, barracks = 0, shields = 0;
    for (int i = 0, n = int(cfg.match_seconds * cfg.tick_hz); i < n && sim.phase() == kPhaseRunning; ++i) {
        bs.think(sim, sp), bt.think(sim, th), bg.think(sim, gd), bm.think(sim, mc);
        sim.tick();
        wood_cut += double(sim.wood_income(th)) / cfg.tick_hz;
        if (i % (60 * 30) == 0) {
            int bs_ = 0, br = 0, sw = 0;
            for (const auto& [id, b] : sim.buildings()) bs_ += b.owner == th, br += b.owner == th && b.kind == BuildingKind::Barracks, sw += b.owner == th && b.kind == BuildingKind::Sawmill;
            std::fprintf(stderr, "  t=%ds bronze %.0f wood %.0f bp %d buildings %d barracks %d sawmills %d pop %zu\n", i / 60, sim.player(th)->bronze, sim.player(th)->wood, int(sim.player(th)->upgrades[11]), bs_, br, sw, sim.population(th));
        }
        for (const Event& e : sim.take_events()) shields += e.type == Event::Type::UnitSown && e.value == int(UnitKind::Shieldwall);
    }
    for (const auto& [id, b] : sim.buildings()) {
        sawmills += b.owner == th && b.kind == BuildingKind::Sawmill;
        barracks += b.owner == th && b.kind == BuildingKind::Barracks;
    }
    std::fprintf(stderr, "economy: bronze %.0f wood %.0f pop %zu; wood cut %.0f, sawmills %d, barracks %d, shieldwalls sown %d\n", sim.player(th)->bronze, sim.player(th)->wood, sim.population(th), wood_cut, sawmills, barracks, shields);
    CHECK(sawmills >= 1);
    CHECK(wood_cut > 50);
    CHECK(sim.player(th)->upgrades[size_t(Item::ShieldwallDrill)] > 0);
    CHECK(barracks >= 1);
    CHECK(shields >= 3);
    CHECK(shields > 0);
}

TEST(beacons_theban_fighters_light_them_and_a_lone_hero_puts_them_out) {
    SimConfig cfg;
    cfg.trade.beacons.spots = {{100, 100}};
    Sim sim(proto(), cfg);
    const uint8_t sp = sim.add_player(Faction::Sparta, "s", false);
    const uint8_t th = sim.add_player(Faction::Thebes, "t", false);
    sim.begin_match();
    CHECK(sim.beacons().size() == 1);
    const Vec2 at = sim.beacons()[0].pos;
    for (int i = 0; i < 4; ++i) sim.spawn_unit_for_tests(th, UnitKind::Shieldwall, at + Vec2{float(i), 0});
    sim.spawn_unit_for_tests(th, UnitKind::Worker, at);  // workers do not count
    sim.teleport_hero(sim.player(sp)->hero, {5, 5});
    for (int i = 0; i < 60 * 12; ++i) sim.tick();
    CHECK(sim.beacons()[0].lit);
    const double bronze = sim.player(th)->bronze;
    for (int i = 0; i < 60 * 4; ++i) sim.tick();
    CHECK(sim.player(th)->bronze > bronze + 3.0);  // a lit beacon pays
    // The fighters leave, the hero stands alone: out it goes.
    std::vector<uint32_t> ids;
    for (const auto& [id, u] : sim.units()) ids.push_back(id);
    for (uint32_t id : ids) sim.teleport_unit(id, {at.x + 60, at.y});
    sim.teleport_hero(sim.player(sp)->hero, at);
    const int kleos = sim.kleos(Faction::Sparta);
    for (int i = 0; i < 60 * 7; ++i) sim.tick();
    CHECK(!sim.beacons()[0].lit);
    CHECK(sim.kleos(Faction::Sparta) > kleos);
}

TEST(markets_the_spartan_sells_at_a_post_and_at_the_dock_and_caravans_plod) {
    SimConfig cfg;
    cfg.trade.post_spots = {{100, 100}};
    cfg.trade.has_port_spot = true;
    cfg.trade.port_spot = {300, 300};
    Sim sim(proto(), cfg);
    const uint8_t sp = sim.add_player(Faction::Sparta, "s", false);
    sim.add_player(Faction::Thebes, "t", false);
    sim.begin_match();
    auto* p = const_cast<Player*>(sim.player(sp));
    const Vec2 post = sim.posts()[0].pos;
    p->goods = 6;
    sim.teleport_hero(p->hero, post);
    const int stock = sim.posts()[0].stock;
    Command sell;
    sell.type = Command::Type::Sell;
    sell.building = 0;
    const double before = p->drachma;
    CHECK(sim.command(sp, sell) == CommandResult::Ok);
    CHECK(sim.posts()[0].stock > stock);                       // the goods now wait there for a Trader
    CHECK(p->drachma > before);
    p->goods = 4;
    sim.teleport_hero(p->hero, sim.port().pos);
    const double before2 = p->drachma;
    CHECK(sim.command(sp, sell) == CommandResult::Ok);          // and the dock buys them for good
    CHECK(p->drachma > before2);
    CHECK_EQ(p->goods, 0);
}
