#include <algorithm>
// The bots use every system of their seat: a full bot-only match on the prototype map, checked for what each one touched.
#include <memory>
#include <set>

#include "gorgo/game/bots.h"
#include "gorgo/game/sim.h"
#include "test.h"

using namespace gorgo::game;

TEST(bots_every_seat_touches_its_systems_in_a_full_match) {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_MAPS_DIR) + "/proto0.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load proto0: " + err);
    auto map = std::make_shared<const GameMap>(std::move(*m));
    SimConfig cfg;
    cfg.match_seconds = 420.0f;
    cfg.kleos_goal = 100000;  // let the clock decide: we want the whole match played
    cfg.weapon_seed = 5;
    Sim sim(map, cfg);
    const uint8_t sp = sim.add_player(Faction::Sparta, "s", true);
    const uint8_t th = sim.add_player(Faction::Thebes, "t", true);
    const uint8_t gd = sim.add_player(Faction::Gods, "g", true);
    const uint8_t mc = sim.add_player(Faction::Merchants, "m", true);
    sim.begin_match();
    Bot bs(1), bt(1), bg(1), bm(1);
    int shrine_takes = 0;
    int casts = 0, ship_or_caravan = 0;
    std::vector<Event> events;
    std::set<uint32_t> powers;
    for (int i = 0, n = int(cfg.match_seconds * cfg.tick_hz); i < n && sim.phase() == kPhaseRunning; ++i) {
        bs.think(sim, sp);
        bt.think(sim, th);
        bg.think(sim, gd);
        bm.think(sim, mc);
        sim.tick();
        for (const Event& e : sim.take_events()) {
            shrine_takes += e.type == Event::Type::ShrineTaken;
            casts += e.type == Event::Type::GodPower;
            if (e.type == Event::Type::GodPower && e.value != 2) powers.insert(e.a);  // (2 is a strike landing, not a cast)
            events.push_back(e);
        }
    }
    const Player& s = *sim.player(sp);
    const Player& t = *sim.player(th);
    int spartan_levels = 0, theban_levels = 0;
    for (int id = 1; id <= 9; ++id) spartan_levels += s.upgrades[size_t(id)];
    for (int id = 11; id <= 14; ++id) theban_levels += t.upgrades[size_t(id)];
    ship_or_caravan = sim.merchant().trips;
    int bought = 0, port_sales = 0, goods_sold = 0, objectives = 0;
    for (const Event& e : events) {
        bought += e.type == Event::Type::Bought;
        port_sales += e.type == Event::Type::PortSale;
        goods_sold += e.type == Event::Type::GoodsSold;
        objectives += e.type == Event::Type::ObjectiveDone;
    }
    std::fprintf(stderr, "bots: spartan levels %d, weapons %d, shrines %d, objectives %d, goods events %d; theban levels %d, port sales %d; god casts %d; merchant trips %d, earned %.0f\n",
                 spartan_levels, int(std::count_if(s.arsenal.begin(), s.arsenal.end(), [](uint8_t fx) { return fx != 0; })), shrine_takes, objectives, goods_sold, theban_levels, port_sales, casts, ship_or_caravan, sim.merchant().earned);
    CHECK(shrine_takes > 0);          // the Spartan walks to shrines
    CHECK(spartan_levels + int(std::any_of(s.arsenal.begin(), s.arsenal.end(), [](uint8_t fx) { return fx != 0; })) > 0 || s.spent > 0);  // and spends at the shop
    CHECK(bought > 0);
    CHECK(theban_levels > 0 || port_sales > 0);  // Thebes shops or trades
    CHECK(powers.size() >= 8);        // the gods cast, and not the same few cheap powers over and over
    CHECK(sim.merchant().trips > 0);  // the merchants' ships come home
}
