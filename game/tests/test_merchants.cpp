// The Merchants' seat: markup, boycott, cut, ships, guards, and the profit Deed (merchants.h).
#include <cmath>
#include <memory>

#include "gorgo/game/sim.h"
#include "gorgo/game/athens.h"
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
    uint8_t sp = 0, th = 0, mc = 0;
    uint32_t hero = 0;
    static SimConfig cfg(SimConfig c) {
        c.trade.season_seconds = 20.0f;
        c.match_seconds = 900.0f;
        return c;
    }
    explicit Rig(SimConfig c = SimConfig{}) : sim(arena(), cfg(c)) {
        sp = sim.add_player(Faction::Sparta, "s", false);
        th = sim.add_player(Faction::Thebes, "t", false);
        mc = sim.add_player(Faction::Merchants, "m", false);
        sim.begin_match();
        hero = sim.player(sp)->hero;
    }
    CommandResult act(MerchantAction a, float x = 0, float y = 0) {
        Command c;
        c.type = Command::Type::Trade;
        c.building = uint32_t(a);
        c.target = {x, y};
        return sim.command(mc, c);
    }
    CommandResult buy(uint32_t item) {
        Command c;
        c.type = Command::Type::Buy;
        c.building = item;
        return sim.command(sp, c);
    }
    Player& purse(uint8_t i) { return *const_cast<Player*>(sim.player(i)); }
    void to_shop() { CHECK(sim.teleport_hero(hero, sim.shop().pos)); }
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

}  // namespace

TEST(merchants_one_seat_and_a_starting_purse) {
    Rig r;
    CHECK(r.sim.has_merchants());
    CHECK_EQ(r.sim.add_player(Faction::Merchants, "again", false), uint8_t(255));
    CHECK_EQ(r.purse(r.mc).bronze, double(r.sim.config().merchants.start_silver));
    CHECK(r.sim.command(r.sp, [] { Command c; c.type = Command::Type::Trade; c.building = 4; return c; }()) == CommandResult::NotAllowed);
}

TEST(merchants_markup_changes_the_price_and_the_cut_pays_them) {
    Rig r;
    r.purse(r.sp).drachma = 2000;
    r.to_shop();
    const int list = item_info(uint32_t(Item::HeroHp))->cost[0];
    CHECK(r.act(MerchantAction::SetPrice, 1, 200) == CommandResult::Ok);
    const double silver0 = r.purse(r.mc).bronze;
    CHECK(r.buy(uint32_t(Item::HeroHp)) == CommandResult::Ok);
    CHECK_EQ(int(2000 - r.purse(r.sp).drachma), list * 2);
    CHECK_EQ(int(std::lround(r.purse(r.mc).bronze - silver0)), list * 2 * r.sim.config().merchants.cut_pct / 100);
    CHECK(r.act(MerchantAction::SetPrice, 1, 20) == CommandResult::Invalid);  // below the floor
    CHECK(r.act(MerchantAction::SetPrice, 6, 100) == CommandResult::Invalid);  // no such group
}

TEST(merchants_shop_prices_say_what_the_counter_will_charge) {
    Rig r;
    r.purse(r.sp).drachma = 2000;
    r.to_shop();
    CHECK(r.act(MerchantAction::SetPrice, 1, 160) == CommandResult::Ok);
    CHECK(r.act(MerchantAction::SetPrice, 3, 70) == CommandResult::Ok);
    CHECK(r.act(MerchantAction::Withhold, 1, 1) == CommandResult::Ok);
    const Sim::ShopPrices p = r.sim.shop_prices();
    CHECK_EQ(p.sparta_pct, 160);
    CHECK_EQ(p.weapon_pct, 70);
    CHECK_EQ(p.thebes_pct, 100);
    CHECK_EQ(int(p.withheld), 2);
    CHECK(r.buy(uint32_t(Item::HeroHp)) == CommandResult::Ok);
    CHECK_EQ(int(2000 - r.purse(r.sp).drachma), item_info(uint32_t(Item::HeroHp))->cost[0] * p.sparta_pct / 100);
}

TEST(merchants_can_withhold_a_group_and_a_weapon) {
    Rig r;
    r.purse(r.sp).drachma = 2000;
    r.to_shop();
    CHECK(r.act(MerchantAction::Withhold, 3, 1) == CommandResult::Ok);  // the Spartan upgrades
    CHECK(r.buy(uint32_t(Item::HeroHp)) == CommandResult::ShopClosed);
    CHECK(r.act(MerchantAction::Withhold, 3, 0) == CommandResult::Ok);
    CHECK(r.buy(uint32_t(Item::HeroHp)) == CommandResult::Ok);
    CHECK(r.act(MerchantAction::Withhold, 0, 1) == CommandResult::Ok);  // weapon slot 0
    CHECK(r.buy(kWeaponItemBase) == CommandResult::ShopClosed);
    CHECK(r.buy(kWeaponItemBase + 1) == CommandResult::Ok);
}

TEST(merchants_ships_cost_silver_come_home_with_profit_and_earn_kleos) {
    Rig r;
    const MerchantConfig& m = r.sim.config().merchants;
    r.purse(r.mc).bronze = 1000;
    CHECK(r.act(MerchantAction::Ship) == CommandResult::Ok);
    CHECK(r.act(MerchantAction::Ship) == CommandResult::Ok);
    CHECK(r.act(MerchantAction::Ship) == CommandResult::QueueFull);  // two ships at most
    CHECK_EQ(int(r.purse(r.mc).bronze), 1000 - 2 * m.ship_cost);
    run(r.sim, m.ship_s + 1);
    CHECK_EQ(int(r.purse(r.mc).bronze), 1000 + 2 * (m.ship_pay - m.ship_cost));
    CHECK_EQ(r.sim.kleos(Faction::Merchants), 2 * (m.ship_pay - m.ship_cost) / m.silver_per_kleos);
    // Too poor to fit one out, they are not stuck: one ship sails on credit and brings home the difference.
    r.purse(r.mc).bronze = 10;
    CHECK(r.act(MerchantAction::Ship) == CommandResult::Ok);
    CHECK(r.act(MerchantAction::Ship) == CommandResult::CannotAfford);
    run(r.sim, m.ship_s + 1);
    CHECK_EQ(int(r.purse(r.mc).bronze), 10 + m.ship_pay - m.ship_cost);
}

TEST(merchants_no_ship_earns_more_than_the_ceiling) {
    SimConfig c;
    c.merchants.ship_pay = 500;
    Rig r(c);
    const MerchantConfig& m = r.sim.config().merchants;
    r.purse(r.mc).bronze = 1000;
    CHECK(r.act(MerchantAction::Ship) == CommandResult::Ok);
    run(r.sim, m.ship_s + 1);
    CHECK_EQ(int(r.purse(r.mc).bronze), 1000 + m.ship_profit_max);
    CHECK_EQ(r.sim.kleos(Faction::Merchants), m.ship_profit_max / m.silver_per_kleos);
}

TEST(merchants_a_ship_earns_more_when_the_port_was_busy_while_it_was_out) {
    Rig r;
    const MerchantConfig& m = r.sim.config().merchants;
    r.purse(r.mc).bronze = 1000;
    CHECK(r.act(MerchantAction::Ship) == CommandResult::Ok);
    const uint32_t cart = r.sim.spawn_unit(r.mc, UnitKind::Trader, r.sim.port().pos);
    r.sim.give_cargo_for_tests(cart, 8);
    Command send;
    send.type = Command::Type::Move;
    send.units = {cart};
    send.target = r.sim.port().pos;
    CHECK(r.sim.command(r.mc, send) == CommandResult::Ok);
    run(r.sim, 1.0);
    CHECK_EQ(r.sim.port().sold, 8);
    const double before = r.purse(r.mc).bronze;
    run(r.sim, m.ship_s);
    CHECK(r.sim.merchant().ships.empty());
    CHECK(r.purse(r.mc).bronze >= before + m.ship_pay + 8 * m.ship_share);
}

TEST(merchants_guards_blunt_a_loot_and_the_loot_costs_them) {
    Rig r;
    r.purse(r.sp).drachma = 3000;
    r.purse(r.mc).bronze = 500;
    r.to_shop();
    CHECK(r.buy(uint32_t(Item::HeroHp)) == CommandResult::Ok);
    CHECK(r.buy(uint32_t(Item::JavelinDamage)) == CommandResult::Ok);
    CHECK(r.act(MerchantAction::Guard) == CommandResult::Ok);
    CHECK(r.act(MerchantAction::Guard) == CommandResult::Ok);
    const int till = r.sim.shop().till;
    run(r.sim, 3 * 20 + 1);
    r.to_shop();
    const double d0 = r.purse(r.sp).drachma, s0 = r.purse(r.mc).bronze;
    Command c;
    c.type = Command::Type::Loot;
    CHECK(r.sim.command(r.sp, c) == CommandResult::Ok);
    const int expect = till * r.sim.config().trade.loot_percent / 100 * (100 - 2 * r.sim.config().merchants.guard_loot_cut_pct) / 100;
    CHECK_EQ(int(r.purse(r.sp).drachma - d0), expect);
    CHECK(r.purse(r.mc).bronze < s0);
}

TEST(a_ship_takes_the_warehouse_goods_and_pays_for_each) {
    Rig r;
    const MerchantConfig m = r.sim.config().merchants;
    r.purse(r.mc).bronze = 1000;
    const_cast<MerchantState&>(r.sim.merchant()).warehouse = m.ship_hold + 3;
    r.act(MerchantAction::Ship);
    CHECK_EQ(r.sim.merchant().warehouse, 3);  // what did not fit stays
    r.act(MerchantAction::Ship);
    CHECK_EQ(r.sim.merchant().warehouse, 0);
    run(r.sim, m.ship_s + 1);
    CHECK_EQ(int(r.purse(r.mc).bronze), 1000 + 2 * (m.ship_pay - m.ship_cost) + (m.ship_hold + 3) * m.ship_good_pay);
}

TEST(merchants_reaching_the_goal_in_profit_wins) {
    SimConfig c;
    c.kleos_goal = 3;  // two empty ships clear 60 Silver
    Rig r(c);
    r.purse(r.mc).bronze = 1000;
    r.act(MerchantAction::Ship);
    r.act(MerchantAction::Ship);
    run(r.sim, r.sim.config().merchants.ship_s + 1);
    CHECK(r.sim.phase() == kPhaseOver);
    CHECK(r.sim.winner() == Faction::Merchants);
}

TEST(merchants_buy_the_spartans_goods_and_resell_them_to_a_trader_at_the_shop) {
    Rig r;
    const MerchantConfig& m = r.sim.config().merchants;
    r.to_shop();
    r.sim.give_goods_for_tests(r.sp, 6);
    const double silver0 = r.purse(r.mc).bronze;
    Command sell;
    sell.type = Command::Type::Sell;
    sell.building = 0;
    CHECK(r.sim.command(r.sp, sell) == CommandResult::Ok);
    CHECK_EQ(r.sim.goods(r.sp), 0);
    CHECK_EQ(r.sim.merchant().warehouse, 6);
    CHECK_EQ(int(silver0 - r.purse(r.mc).bronze), 6 * m.goods_buy_silver);
    // A Trader at the shop buys them at the goods price (markup applied) and carries them off.
    CHECK(r.act(MerchantAction::SetPrice, 4, 150) == CommandResult::Ok);
    r.purse(r.th).bronze = 500;
    const uint32_t tr = r.sim.spawn_unit(r.th, UnitKind::Trader, r.sim.shop().pos + Vec2{2.0f, 0});
    const double silver1 = r.purse(r.mc).bronze;
    run(r.sim, 0.5);
    const int price = m.goods_sell_bronze * 150 / 100;
    CHECK_EQ(r.sim.merchant().warehouse, 0);
    CHECK_EQ(r.sim.units().at(tr).cargo, 6);
    CHECK_EQ(int(std::lround(r.purse(r.mc).bronze - silver1)), 6 * price);
    int announced = 0;  // both sides hear of it: a negative GoodsSold names the Trader, its owner and what it paid
    for (const Event& e : r.sim.take_events())
        if (e.type == Event::Type::GoodsSold && e.value < 0) {
            CHECK(e.a == tr && e.b == r.th && e.value == -6 * price);
            ++announced;
        }
    CHECK_EQ(announced, 1);
    CHECK(r.sim.kleos(Faction::Merchants) >= 0);
}

TEST(merchants_withholding_goods_keeps_the_trader_away_and_a_poor_merchant_cannot_buy) {
    Rig r;
    r.to_shop();
    r.sim.give_goods_for_tests(r.sp, 10);
    r.purse(r.mc).bronze = 3;  // one good's worth
    Command sell;
    sell.type = Command::Type::Sell;
    sell.building = 0;
    CHECK(r.sim.command(r.sp, sell) == CommandResult::Ok);
    CHECK_EQ(r.sim.merchant().warehouse, 1);
    CHECK_EQ(r.sim.goods(r.sp), 9);
    CHECK(r.sim.command(r.sp, sell) == CommandResult::CannotAfford);
    CHECK(r.act(MerchantAction::Withhold, 5, 1) == CommandResult::Ok);
    r.purse(r.th).bronze = 500;
    const uint32_t tr = r.sim.spawn_unit(r.th, UnitKind::Trader, r.sim.shop().pos + Vec2{2.0f, 0});
    run(r.sim, 0.5);
    CHECK_EQ(r.sim.units().at(tr).cargo, 0);
}

namespace {
SimConfig with_post(Vec2 post, Vec2 port) {
    SimConfig c;
    c.trade.post_spots = {post};
    c.trade.has_port_spot = true;
    c.trade.port_spot = port;
    c.world_events.enabled = false;  // scripted trade: no fair or storm in the middle of it
    return c;
}
}  // namespace

TEST(posts_grow_goods_and_an_idle_trader_runs_post_to_port_for_profit) {
    Rig r(with_post({100.0f, 100.0f}, {100.0f, 130.0f}));
    CHECK_EQ(r.sim.posts().size(), size_t(1));
    const TradeConfig& t = r.sim.config().trade;
    const int start_stock = r.sim.posts()[0].stock;
    run(r.sim, t.post_regen_s * 2 + 0.5);
    CHECK(r.sim.posts()[0].stock > start_stock);
    const uint32_t tr = r.sim.spawn_unit(r.th, UnitKind::Trader, {105.0f, 100.0f});
    r.purse(r.th).bronze = 100;
    run(r.sim, 1.0);
    CHECK_EQ(r.sim.units().at(tr).cargo, 0);  // not sent yet
    order(r.sim, r.th, tr, r.sim.posts()[0].pos);
    run(r.sim, 1.0);  // it is at the post: buys what is there
    CHECK(r.sim.units().at(tr).cargo > 0);
    const int bought = r.sim.units().at(tr).cargo;
    CHECK(r.purse(r.th).bronze < 100);  // it paid (the Theban income trickles in meanwhile)
    run(r.sim, 30.0);  // walks to the port and sells
    CHECK(r.sim.port().sold >= bought);
    run(r.sim, 90.0);  // and it keeps to the route
    CHECK(r.sim.port().sold >= bought * 2);
}

TEST(merchants_caravans_are_units_that_load_at_the_shop_and_sell_at_the_port) {
    Rig r(with_post({100.0f, 100.0f}, {100.0f, 130.0f}));
    const MerchantConfig& m = r.sim.config().merchants;
    r.purse(r.mc).bronze = 500;
    CHECK(r.act(MerchantAction::Caravan) == CommandResult::Ok);
    CHECK_EQ(int(r.purse(r.mc).bronze), 500 - m.caravan_cost);
    int caravans = 0;
    for (const auto& [id, u] : r.sim.units()) caravans += u.owner == r.mc && u.kind == UnitKind::Trader;
    CHECK_EQ(caravans, 1);
    CHECK(r.act(MerchantAction::Caravan) == CommandResult::Ok);
    CHECK(r.act(MerchantAction::Caravan) == CommandResult::Ok);
    CHECK(r.act(MerchantAction::Caravan) == CommandResult::QueueFull);  // three at most
    // Goods in the warehouse ride out free and come back as Silver at the port.
    r.sim.give_goods_for_tests(r.sp, 8);
    r.to_shop();
    Command sell;
    sell.type = Command::Type::Sell;
    CHECK(r.sim.command(r.sp, sell) == CommandResult::Ok);
    CHECK_EQ(r.sim.merchant().warehouse, 8);
    Command send;  // a caravan waits to be told: the Exchange, then (by itself) on to the port
    send.type = Command::Type::Move;
    for (const auto& [id, u] : r.sim.units())
        if (u.owner == r.mc && u.kind == UnitKind::Trader) send.units.push_back(id);
    send.target = r.sim.shop().pos;
    const double silver = r.purse(r.mc).bronze;
    CHECK(r.sim.command(r.mc, send) == CommandResult::Ok);
    run(r.sim, 30.0);
    CHECK(r.sim.merchant().warehouse < 8);
    CHECK(r.purse(r.mc).bronze > silver);
    CHECK(r.sim.port().sold > 0);
}

TEST(posts_the_spartan_hero_raids_a_post_for_goods) {
    Rig r(with_post({100.0f, 100.0f}, {100.0f, 130.0f}));
    const int stock = r.sim.posts()[0].stock;
    CHECK(stock >= 4);
    const int k0 = r.sim.kleos(Faction::Sparta);
    CHECK(r.sim.teleport_hero(r.hero, {102.0f, 100.0f}));
    run(r.sim, 0.2);
    CHECK_EQ(r.sim.goods(r.sp), stock);
    CHECK_EQ(r.sim.posts()[0].stock, 0);
    CHECK_EQ(r.sim.kleos(Faction::Sparta), k0 + r.sim.config().trade.post_raid_kleos);
}

TEST(merchants_guards_are_real_units_the_merchants_steer_and_they_fight_heroes) {
    Rig r;
    r.purse(r.mc).bronze = 500;
    CHECK(r.act(MerchantAction::Guard) == CommandResult::Ok);
    uint32_t gid = 0;
    for (const auto& [id, u] : r.sim.units())
        if (u.kind == UnitKind::Guard) gid = id;
    CHECK(gid != 0);
    CHECK(stats_of(UnitKind::Guard).speed < 12.0f);  // quick, but slower than a hero
    CHECK(stats_of(UnitKind::Guard).speed > stats_of(UnitKind::Brute).speed);
    CHECK(stats_of(UnitKind::Guard).hp > stats_of(UnitKind::Cutthroat).hp);  // the mercenary stands, the knife runs
    CHECK(stats_of(UnitKind::Cutthroat).speed > stats_of(UnitKind::Guard).speed);
    Command mv;
    mv.type = Command::Type::AttackMove;
    mv.units = {gid};
    mv.target = r.sim.units().at(gid).pos + Vec2{20.0f, 0};
    CHECK(r.sim.command(r.mc, mv) == CommandResult::Ok);
    CHECK(r.sim.command(r.th, mv) == CommandResult::Invalid);  // not Thebes' unit: ignored
    Command sow;
    sow.type = Command::Type::Sow;
    CHECK(r.sim.command(r.mc, sow) == CommandResult::NotAllowed);  // orders only
    const Vec2 p0 = r.sim.units().at(gid).pos;
    run(r.sim, 3);
    CHECK(distance(r.sim.units().at(gid).pos, p0) > 5.0f);
    // a hero that comes close is attacked
    CHECK(r.sim.teleport_hero(r.hero, r.sim.units().at(gid).pos + Vec2{3.0f, 0}));
    const int hp0 = r.sim.heroes().at(r.hero).hp;
    run(r.sim, 2);
    CHECK(r.sim.heroes().at(r.hero).hp < hp0 || !r.sim.heroes().at(r.hero).alive);
}

TEST(merchants_hire_as_many_blades_as_they_can_pay_for) {
    Rig r;
    const MerchantConfig& m = r.sim.config().merchants;
    r.purse(r.mc).bronze = m.cutthroat_cost + 11 * m.guard_cost;
    CHECK(r.act(MerchantAction::Guard, 1.0f) == CommandResult::Ok);
    CHECK_EQ(int(r.purse(r.mc).bronze), 11 * m.guard_cost);
    for (int i = 0; i < 11; ++i) CHECK(r.act(MerchantAction::Guard) == CommandResult::Ok);
    CHECK(r.act(MerchantAction::Guard, 1.0f) == CommandResult::CannotAfford);
    int knives = 0, spears = 0;
    for (const auto& [id, u] : r.sim.units()) knives += u.kind == UnitKind::Cutthroat, spears += u.kind == UnitKind::Guard;
    CHECK_EQ(knives, 1);
    CHECK_EQ(spears, 11);
}

TEST(merchants_a_city_hires_a_guard_of_its_own_outside_the_cap) {
    SimConfig c;
    c.economy.scarce = true;
    Rig r(c);
    Command hire;
    hire.type = Command::Type::Trade;
    hire.building = kHireGuardAct;
    r.purse(r.th).bronze = 10;
    CHECK(r.sim.command(r.th, hire) == CommandResult::CannotAfford);
    r.purse(r.th).bronze = 500;
    const size_t pop = r.sim.population(r.th);
    const double theirs = r.purse(r.mc).bronze;
    CHECK(r.sim.command(r.th, hire) == CommandResult::Ok);
    CHECK(r.sim.command(r.th, hire) == CommandResult::Ok);
    CHECK(r.sim.command(r.th, hire) == CommandResult::QueueFull);  // two at most
    CHECK_EQ(r.sim.population(r.th), pop);
    CHECK_EQ(r.purse(r.th).bronze, 500.0 - 2 * r.sim.config().merchants.hire_cost);
    CHECK_EQ(r.purse(r.mc).bronze, theirs + 2 * r.sim.config().merchants.hire_cost);
    r.sim.tick();
    CHECK_EQ(r.sim.merchant().guards, 0);  // hired out: not at the counter
    CHECK(r.sim.command(r.sp, hire) != CommandResult::Ok);
}

TEST(merchants_a_city_pays_their_blade_over_face_to_face) {
    SimConfig c;
    c.economy.tiered = c.economy.scarce = true;
    Rig r(c);
    const MerchantConfig& m = r.sim.config().merchants;
    r.purse(r.mc).bronze = 1000;
    CHECK(r.act(MerchantAction::Guard, 1.0f) == CommandResult::Ok);
    uint32_t knife = 0;
    for (const auto& [id, u] : r.sim.units())
        if (u.kind == UnitKind::Cutthroat) knife = id;
    Command offer;
    offer.type = Command::Type::Trade;
    offer.building = kPoachAct;
    offer.target = {float(knife), 0.0f};
    r.purse(r.th).bronze = 500;
    CHECK(r.sim.command(r.th, offer) == CommandResult::OutOfReach);  // nobody there to make the offer
    r.sim.spawn_unit(r.th, UnitKind::Runner, r.sim.units().at(knife).pos + Vec2{3.0f, 0});
    const double before = r.purse(r.mc).bronze;
    CHECK(r.sim.command(r.th, offer) == CommandResult::Ok);
    CHECK_EQ(r.sim.units().at(knife).owner, r.th);
    CHECK_EQ(int(r.purse(r.th).bronze), 500 - m.cutthroat_hire - m.poach_premium);
    CHECK_EQ(r.purse(r.mc).bronze, before);  // Corinth sees none of it
    CHECK(r.sim.command(r.th, offer) == CommandResult::Invalid);  // no longer theirs to sell
}

TEST(merchants_ship_supplies_a_city_for_glory_not_silver) {
    SimConfig c;
    c.economy.scarce = true;
    Rig r(c);
    r.purse(r.mc).bronze = 300;
    CHECK(r.act(MerchantAction::Import, 2) == CommandResult::Invalid);  // no Athens in this match
    CHECK(r.act(MerchantAction::Import, 1) == CommandResult::Ok);
    CHECK(std::lround(r.sim.player(r.mc)->bronze) == 200);
    const int kleos = r.sim.kleos(Faction::Merchants), arms = r.sim.player(r.th)->arms;
    run(r.sim, c.merchants.ship_s + 1);
    CHECK(r.sim.player(r.th)->arms == arms + c.merchants.import_arms);
    CHECK(r.sim.kleos(Faction::Merchants) == kleos + c.merchants.import_kleos);
    // with their stores full the ship sells abroad, so the money is not simply lost
    r.purse(r.th).arms = r.sim.config().athens.theban_arms_cap;
    const double before = r.sim.player(r.mc)->bronze;
    CHECK(r.act(MerchantAction::Import, 1) == CommandResult::Ok);
    run(r.sim, c.merchants.ship_s + 1);
    CHECK(std::lround(r.sim.player(r.mc)->bronze - before) == c.merchants.ship_pay - c.merchants.import_cost);
}

TEST(a_spartan_does_not_stand_up_among_the_army_that_killed_him) {
    Rig r;
    const Vec2 home = r.sim.map().start("sparta");
    for (int i = 0; i < 6; ++i) r.sim.spawn_unit(r.th, UnitKind::Runner, home + Vec2{float(i), 1.0f});
    CHECK(r.sim.hurt_hero(r.hero, 100000));
    for (int i = 0; i < int(60 * r.sim.config().tick_hz) && !r.sim.heroes().at(r.hero).alive; ++i) r.sim.tick();
    const Hero& h = r.sim.heroes().at(r.hero);
    CHECK(h.alive);
    for (const auto& [id, u] : r.sim.units()) CHECK(u.hp <= 0 || distance(u.pos, h.pos) > 10.0f);
}

TEST(merchants_guards_leave_a_spartan_at_the_counter_alone_until_he_strikes) {
  for (const float knife : {0.0f, 1.0f}) {
    Rig r;
    r.purse(r.mc).bronze = 1000;
    CHECK(r.act(MerchantAction::Guard, knife) == CommandResult::Ok);
    uint32_t guard = 0;
    for (const auto& [id, u] : r.sim.units())
        if (is_hired(u.kind)) guard = id;
    r.purse(r.mc).toward[size_t(Faction::Sparta)] = Stance::Enemy;
    r.to_shop();
    const int hp = r.sim.heroes().at(r.hero).hp;
    run(r.sim, 6);
    CHECK_EQ(r.sim.heroes().at(r.hero).hp, hp);
    r.sim.damage_unit_for_tests(guard, 5, r.sp);
    run(r.sim, 6);
    CHECK(r.sim.heroes().at(r.hero).hp < hp);
  }
}

TEST(merchants_what_the_screen_is_told_a_sale_will_move_is_what_it_moves) {
    SimConfig c;
    c.economy.scarce = true;
    Rig r(c);
    r.to_shop();
    r.sim.give_goods_for_tests(r.sp, 6);
    r.sim.give_pelts_for_tests(r.sp, 3);
    r.sim.give_adamant_for_tests(r.sp, 2);
    r.purse(r.mc).bronze = 7;  // two goods' worth
    r.purse(r.th).bronze = 5;  // two pelts' worth, and nothing left over for a bar
    const Sim::SaleRoom room = r.sim.sale_room(r.sp);
    CHECK_EQ(room.goods, 2);
    CHECK_EQ(room.pelts[0], 2);
    CHECK_EQ(room.bars[0], 1);
    CHECK_EQ(room.bars_after[0], 0);
    CHECK_EQ(room.pelts[1], 0);  // no Athens in this match
    CHECK(!room.lean);
    Command sell;
    sell.type = Command::Type::Sell;
    CHECK(r.sim.command(r.sp, sell) == CommandResult::Ok);
    sell.building = kPeltsToThebes;
    CHECK(r.sim.command(r.sp, sell) == CommandResult::Ok);
    sell.building = kAdamantToThebes;
    CHECK(r.sim.command(r.sp, sell) == CommandResult::CannotAfford);
    CHECK_EQ(r.sim.player(r.sp)->goods, 4);
    CHECK_EQ(r.sim.player(r.sp)->pelts, 1);
}
