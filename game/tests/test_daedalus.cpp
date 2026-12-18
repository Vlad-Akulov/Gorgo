// Daedalus, the maze keeper: traps, Cunning and Kleos from intruder time (sim.h DaedalusConfig).
#include <memory>

#include "gorgo/game/game_server.h"
#include "gorgo/game/maze_host.h"
#include "test.h"

using namespace gorgo::game;
using namespace gorgo::net;

namespace {

std::shared_ptr<const GameMap> arena() {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/test_arena.json", &err);
    if (!m) gorgo::test::fail(__FILE__, __LINE__, "cannot load arena: " + err);
    return std::make_shared<const GameMap>(std::move(*m));
}

struct Rig {
    MemoryNetwork net;
    MemoryTransport smem{net, Address::ipv4(10, 0, 0, 1, 7000)};
    std::unique_ptr<GameServer> server;
    double t_ = 0;
    uint8_t dd = 255;
    Rig() {
        GameServerConfig cfg;
        cfg.maze = true;
        cfg.bots_fill_seats = false;
        server = std::make_unique<GameServer>(smem, arena(), cfg);
        for (uint8_t i = 0; i < 8 && sim().player(i); ++i) {
            sim().set_bot(i, false);
            if (sim().player(i)->faction == Faction::Daedalus) dd = i;
        }
        sim().begin_match();
    }
    Sim& sim() { return server->sim_for_tests(); }
    void run(int ticks) { for (int i = 0; i < ticks; ++i) server->update(t_ += 1.0 / 60.0); }
    uint32_t hero() { return sim().heroes().begin()->first; }
    CommandResult trap(int kind, int cx, int cy) {
        Command c;
        c.type = Command::Type::Trade;
        c.building = uint32_t(kind);
        c.target = {float(cx), float(cy)};
        return sim().command(dd, c);
    }
};

}  // namespace

TEST(daedalus_has_a_purse_sets_one_trap_to_a_cell_and_it_costs) {
    Rig r;
    CHECK(r.dd != 255);
    const double c0 = r.sim().player(r.dd)->bronze;
    CHECK(r.trap(1, 20, 21) == CommandResult::Ok);
    CHECK(r.sim().player(r.dd)->bronze < c0);
    CHECK(r.trap(1, 20, 21) == CommandResult::Invalid);  // one to a cell
    CHECK(r.trap(1, 99, 3) == CommandResult::Invalid);
    CHECK(r.sim().traps().size() == 1);
}

TEST(daedalus_traps_hurt_hold_and_alarm_a_hero_once_and_pay_kleos) {
    Rig r;
    Sim& sim = r.sim();
    CHECK(r.trap(1, 20, 21) == CommandResult::Ok);  // spike
    CHECK(r.trap(2, 20, 22) == CommandResult::Ok);  // snare
    CHECK(r.trap(3, 20, 23) == CommandResult::Ok);  // alarm
    const int kleos0 = sim.kleos(Faction::Daedalus);
    const Hero& h = sim.heroes().begin()->second;
    const int hp0 = h.hp;
    CHECK(sim.teleport_hero(r.hero(), maze_to_world_pos(maze_cell_centre(20, 21))));
    r.run(3);
    CHECK(h.hp < hp0 || !h.alive);
    CHECK(sim.teleport_hero(r.hero(), maze_to_world_pos(maze_cell_centre(20, 23))));
    r.run(3);
    CHECK(h.alarm_left > 0 || !h.alive);
    CHECK(sim.traps().size() <= 1 || !h.alive);
    CHECK(sim.kleos(Faction::Daedalus) >= kleos0 + 2 * sim.config().daedalus.trap_kleos);
}

TEST(daedalus_earns_kleos_from_intruder_seconds) {
    Rig r;
    Sim& sim = r.sim();
    CHECK(sim.teleport_hero(r.hero(), maze_to_world_pos(maze_cell_centre(1, 1))));
    const int k0 = sim.kleos(Faction::Daedalus);
    const double c0 = sim.player(r.dd)->bronze;
    // Step the sim directly: a server with nobody connected restarts the match after 15 s.
    for (int i = 0; i < 1860; ++i) {
        if (i % 60 == 0) sim.teleport_hero(r.hero(), maze_to_world_pos(maze_cell_centre(1, 1)));
        sim.tick();
    }
    Sim& after = sim;
    CHECK(after.kleos(Faction::Daedalus) >= k0 + 1);
    CHECK(after.player(r.dd)->bronze > c0 || after.player(r.dd)->bronze >= after.config().daedalus.cap - 1e-6);
}

TEST(daedalus_lure_looks_like_a_shard_to_all_and_springs_everything_on_a_hero) {
    Rig r;
    Sim& sim = r.sim();
    CHECK(r.trap(5, 20, 21) == CommandResult::Ok);
    CHECK(sim.traps().size() == 1 && sim.traps()[0].kind == 4);
    const int k0 = sim.kleos(Faction::Daedalus);
    CHECK(sim.teleport_hero(r.hero(), maze_to_world_pos(maze_cell_centre(20, 21))));
    for (int i = 0; i < 30; ++i) sim.tick();
    const Hero& h = sim.heroes().begin()->second;
    CHECK(sim.traps().empty());
    CHECK(h.snare_left > 0 || h.alarm_left > 0 || !h.alive);
    CHECK(sim.kleos(Faction::Daedalus) >= k0 + sim.config().daedalus.lure_kleos);
}

TEST(gods_descent_deals_drop_a_solo_hero_into_the_labyrinth_for_a_lasting_buff) {
    Rig r;
    Sim& sim = r.sim();
    uint8_t gd = 255, sp = 255;
    for (uint8_t i = 0; i < 8 && sim.player(i); ++i) {
        if (sim.player(i)->faction == Faction::Gods) gd = i;
        if (sim.player(i)->faction == Faction::Sparta && sim.player(i)->role == 0) sp = i;
    }
    CHECK(gd != 255 && sp != 255);
    sim.add_devotion_for_tests(500);
    const int hp0 = sim.hero_max_hp(sp);
    Command offer;
    offer.type = Command::Type::Power;
    offer.building = uint32_t(DealId::MinosDescent);
    CHECK(sim.command(gd, offer) == CommandResult::Ok);
    Command yes;
    yes.type = Command::Type::Power;
    yes.building = kDealAccept;
    CHECK(sim.command(sp, yes) == CommandResult::Ok);
    const auto it = sim.heroes().find(sim.player(sp)->hero);
    CHECK(it != sim.heroes().end());
    CHECK(in_maze(it->second.pos));
    CHECK(sim.hero_max_hp(sp) > hp0);
    CHECK(sim.hero_max_hp(sp) == hp0 * (100 + sim.config().gods.descent_hp_pct) / 100);
}

TEST(daedalus_echo_costs_cunning_is_limited_and_fades) {
    Rig r;
    Sim& sim = r.sim();
    const double c0 = sim.player(r.dd)->bronze;
    CHECK(r.trap(6, 20, 21) == CommandResult::Ok);
    CHECK(sim.player(r.dd)->bronze < c0);
    CHECK(sim.echoes().size() == 1);
    CHECK(sim.traps().empty());  // an echo is not a trap
    CHECK(r.trap(6, 22, 21) == CommandResult::Ok);
    CHECK(r.trap(6, 24, 21) == CommandResult::Invalid);  // two at a time
    for (int i = 0; i < int((sim.config().daedalus.echo_s + 1.0f) * 60); ++i) sim.tick();
    CHECK(sim.echoes().empty());
}
