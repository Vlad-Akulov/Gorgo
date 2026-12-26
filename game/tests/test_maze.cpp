// The enterable Labyrinth layer: the tile map, entering and leaving by choice, prediction inside the walls, and the
// Minotaur's reach into the sim through the server.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <set>

#include "bridge_json.h"
#include "gorgo/game/game_client.h"
#include "gorgo/game/game_server.h"
#include "gorgo/game/messages.h"
#include "test.h"
#include "gorgo/game/maze_host.h"
#include "gorgo/game/predictor.h"

using namespace gorgo::game;
using namespace gorgo::net;

namespace {

std::shared_ptr<const GameMap> arena() {
    std::string err;
    auto m = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/test_arena.json", &err);
    if (!m) { std::fprintf(stderr, "cannot load arena: %s\n", err.c_str()); std::abort(); }
    return std::make_shared<const GameMap>(std::move(*m));
}

HeroInput walk(float dir_x, float dir_y, uint8_t buttons = 0) {
    HeroInput in;
    in.buttons = buttons;
    const float yaw = std::atan2(dir_y, dir_x);
    in.yaw = uint16_t(int(std::lround(yaw * (65536.0f / 6.2831853f))) & 0xFFFF);
    in.move_y = 127;
    return in;
}

// A running server with one human Spartan, driven by hand through the sim (no network needed for hero input).
struct MazeRig {
    MemoryNetwork net;
    MemoryTransport smem{net, Address::ipv4(10, 0, 0, 1, 7000)};
    std::unique_ptr<GameServer> server;
    MazeRig() {
        GameServerConfig cfg;
        cfg.maze = true;
        cfg.sim.objectives.minotaur_hp = 20;  // one javelin
        cfg.sim.objectives.minotaur_respawn_s = 5.0f;
        server = std::make_unique<GameServer>(smem, arena(), cfg);
        server->sim_for_tests().set_bot(0, false);
        server->sim_for_tests().set_bot(1, false);
        server->sim_for_tests().begin_match();
    }
    Sim& sim() { return server->sim_for_tests(); }
    double t_ = 0;  // continuous, so a run(1) loop really advances the clock
    void run(int ticks) {
        for (int i = 0; i < ticks; ++i) server->update(t_ += 1.0 / 60.0);
    }
    uint32_t hero() { return sim().heroes().begin()->first; }
    // In by a gate and a moment there: the Labyrinth is built as a hero walks in, so look at its rooms only after.
    void walk_in() {
        sim().teleport_hero(hero(), sim().maze_portals()[0].inside);
        run(6);
    }
};

}  // namespace

TEST(maze_maze_map_shape) {
    const auto layout = gorgo::labyrinth::fair::generate(5, 0);
    auto map = build_maze_map(layout);
    CHECK(map != nullptr);
    CHECK(map->width() == 165 && map->height() == 165);
    // Every entrance cell is floor and can walk to the chamber centre.
    const Vec2 centre = maze_cell_centre(20, 20);
    for (const MazeCell& e : maze_entrances(layout)) {
        const Vec2 p = maze_cell_centre(e.x, e.y);
        CHECK(map->walkable(p));
        CHECK(map->path_length(p, centre) > 0);
    }
    CHECK(maze_entrances(layout).size() == 4);  // two gates and two open shafts
    // A closed edge is a wall: the tile between two cells whose passage bit is clear.
    int walls = 0;
    for (int cy = 0; cy < 41; ++cy)
        for (int cx = 0; cx + 1 < 41; ++cx)
            if (!((layout.walls[size_t(cy * 41 + cx)] >> 1) & 1)) {
                for (int d = 1; d <= 3; ++d) CHECK(!map->walkable_tile(4 * cx + 4, 4 * cy + d));
                ++walls;
            }
    CHECK(walls > 0);
    // An open passage is 3 m wide, a post is solid.
    for (int cy = 0; cy < 41; ++cy)
        for (int cx = 0; cx + 1 < 41; ++cx)
            if ((layout.walls[size_t(cy * 41 + cx)] >> 1) & 1)
                for (int d = 1; d <= 3; ++d) CHECK(map->walkable_tile(4 * cx + 4, 4 * cy + d));
    CHECK(!map->walkable_tile(0, 0) && !map->walkable_tile(4, 4));
}

TEST(maze_enter_and_leave_by_choice) {
    MazeRig r;
    Sim& sim = r.sim();
    CHECK(sim.maze() != nullptr && sim.portals().size() == 4);
    const MazePortal portal = sim.portals()[0];
    const Hero& h = sim.heroes().begin()->second;
    // Far from a portal, Use does nothing.
    HeroInput use = walk(1, 0, kBtnUse);
    use.move_y = 0;
    sim.set_hero_input(0, use);
    sim.tick();
    CHECK(!in_maze(h.pos));
    // Next to one it takes the hero in, on the entrance cell. Holding Use does not bounce it straight back out.
    CHECK(sim.teleport_hero(r.hero(), portal.surface));
    HeroInput idle = use;
    idle.buttons = 0;
    sim.set_hero_input(0, idle);
    sim.tick();
    for (int i = 0; i < 3; ++i) sim.set_hero_input(0, use), sim.tick();
    CHECK(in_maze(h.pos));
    CHECK(distance(h.pos, portal.inside) < 0.5f);
    CHECK(sim.teleport_hero(r.hero(), portal.inside));  // (the hero may have moved a hair)
    // Leaving needs a fresh press at an entrance.
    sim.set_hero_input(0, idle);
    sim.tick();
    sim.set_hero_input(0, use);
    for (int i = 0; i < 2; ++i) sim.tick();
    CHECK(!in_maze(h.pos));
    CHECK(distance(h.pos, sim.way_home()) < 0.5f);  // one way up, whichever gate he takes below
}

// docs/features/labyrinth-prizes.md: Kleos won below is paid at the camp, and lost with him on the way there.
TEST(maze_prizes_are_paid_at_the_camp_and_lost_on_the_way) {
    MazeRig r;
    Sim& sim = r.sim();
    const Vec2 camp = arena()->start("sparta"), home = sim.way_home();
    CHECK(distance(home, camp) > Sim::kCampReachM * 3);
    for (const MazePortal& p : sim.portals()) CHECK(distance(home, p.surface) > 20.0f);
    const int kleos0 = sim.kleos(Faction::Sparta);
    sim.carry_prize(0, 30, "a test");
    CHECK(sim.teleport_hero(r.hero(), home));
    r.run(5);
    CHECK(sim.carried_kleos(0) == 30);
    CHECK(sim.kleos(Faction::Sparta) == kleos0);
    CHECK(sim.teleport_hero(r.hero(), camp));
    r.run(5);
    CHECK(sim.carried_kleos(0) == 0);
    CHECK(sim.kleos(Faction::Sparta) == kleos0 + 30);
    // Struck down on the road: it is gone, and the camp pays nothing for it afterwards.
    sim.carry_prize(0, 50, "a test");
    CHECK(sim.teleport_hero(r.hero(), home));
    CHECK(sim.hurt_hero(r.hero(), 100000, 0));
    const int fallen = sim.kleos(Faction::Sparta);
    CHECK(sim.carried_kleos(0) == 0);
    r.run(60 * 15);  // up again
    const int before = sim.kleos(Faction::Sparta);
    CHECK(before >= fallen);  // (other things may pay him meanwhile)
    CHECK(sim.teleport_hero(r.hero(), camp));
    r.run(1);
    CHECK(sim.kleos(Faction::Sparta) < before + 50);
}

TEST(maze_walls_hold_inside) {
    MazeRig r;
    Sim& sim = r.sim();
    const MazePortal portal = sim.portals()[0];  // gate N: the top edge of the maze
    CHECK(sim.teleport_hero(r.hero(), portal.inside));
    HeroInput north = walk(0, -1);  // straight into the outer wall
    for (int i = 0; i < 120; ++i) sim.set_hero_input(0, north), sim.tick();
    const Hero& h = sim.heroes().begin()->second;
    CHECK(in_maze(h.pos));
    CHECK(h.pos.y > 1.0f);  // never past the outer wall tile
    // Walking east or west from a cell with a wall each side stays between the walls, and the predictor agrees.
    auto maze = sim.portals().empty() ? nullptr : std::shared_ptr<const GameMap>(r.sim().maze(), [](const GameMap*) {});
    HeroPredictor pred(arena(), 60.0);
    pred.set_maze(maze);
    HeroState s;
    s.x_cm = int32_t(portal.inside.x * 100.0f), s.y_cm = int32_t(portal.inside.y * 100.0f);
    pred.reconcile(s);
    for (int i = 0; i < 120; ++i) pred.step(north);
    CHECK(pred.view().pos.y > 1.0f);
    CHECK(pred.view().pos.x > 4000.0f);
}

TEST(maze_minotaur_catch_and_chamber_reward) {
    MazeRig r;
    Sim& sim = r.sim();
    CHECK(sim.maze() != nullptr);
    const int kleos0 = sim.kleos(Faction::Sparta);
    // Stepping into the chamber pays once.
    const Vec2 chamber = maze_to_world_pos(maze_cell_centre(20, 20));
    CHECK(sim.teleport_hero(r.hero(), chamber));
    r.run(60);
    CHECK(sim.carried_kleos(0) == GameServerConfig{}.maze_chamber_kleos);
    const int after = sim.kleos(Faction::Sparta);
    CHECK(after == kleos0);  // carried, not yet paid
    CHECK(sim.teleport_hero(r.hero(), maze_to_world_pos(maze_cell_centre(20, 21))));
    CHECK(sim.teleport_hero(r.hero(), chamber));
    r.run(60);
    CHECK(sim.kleos(Faction::Sparta) == after - std::min(after, 40));  // dying below costs him his name too
    CHECK(sim.carried_kleos(0) == 0);                                  // and what he had on him
    // The Minotaur lives in the chamber at the start; a hero there is within its reach soon enough to be killed.
    const Hero& h = sim.heroes().begin()->second;
    for (int i = 0; i < 20 * 60 && h.alive; ++i) {
        sim.teleport_hero(r.hero(), chamber);
        r.run(1);
    }
    CHECK(!h.alive);
    // A dead hero comes back on the surface.
    r.run(60 * 12);
    CHECK(h.alive);
    CHECK(!in_maze(h.pos));
}

TEST(maze_monster_entity_is_replicated_far_from_the_surface) {
    MazeRig r;
    MazeHost host(1, 0);
    const MonsterState m = host.monster_state();
    CHECK(m.kind == kMonsterKindMinotaur && m.id == kMinotaurMonsterId);
    CHECK(from_cm(m.x_cm) >= kMazeWorldX && from_cm(m.x_cm) < kMazeWorldX + 170.0f);
    uint8_t buf[kMonsterStateSize];
    m.pack(buf);
    auto back = MonsterState::unpack(buf);
    CHECK(back && back->x_cm == m.x_cm && back->y_cm == m.y_cm);
}


TEST(maze_welcome_and_bridge_message_carry_the_layer) {
    Welcome w;
    w.seed = 77;
    w.map = "test_arena";
    w.maze = true;
    w.maze_season = 2;
    auto back = decode_welcome(encode(w));
    CHECK(back && back->maze && back->maze_season == 2 && back->seed == 77);
    auto off = decode_welcome(encode(Welcome{}));
    CHECK(off && !off->maze);
    auto map = arena();
    CHECK(bridge::maze_json(Welcome{}, *map).empty());  // no maze, no message
    const std::string text = bridge::maze_json(w, *map);
    auto j = Json::parse(text);
    CHECK(j.has_value());
    CHECK(j->find("walls")->as_string()->size() == size_t(41 * 41 * 2));
    CHECK(j->find("portals")->as_array()->size() == 4);
    const auto& p = (*j->find("portals")->as_array())[0];
    CHECK(*(*p.as_array())[2].as_number() > kMazeWorldX);  // inside is shifted
}

TEST(maze_the_minotaur_dies_to_a_javelin_pays_the_spartan_and_comes_back_stronger) {
    MazeRig r;
    Sim& sim = r.sim();
    r.run(10);  // the server tells the sim where the Minotaur stands
    CHECK(sim.boss().alive);
    const Vec2 minotaur = sim.boss().pos;
    const Vec2 cell = maze_cell_centre(20, 20);
    CHECK(std::fabs(minotaur.x - (cell.x + kMazeWorldX)) < 8.0f);
    // Stand in the chamber, in line with it, and throw.
    const float drachma0 = float(sim.player(0)->drachma);
    const int kleos0 = sim.kleos(Faction::Sparta);
    const Vec2 from = {minotaur.x - 6.0f, minotaur.y};
    CHECK(sim.teleport_hero(r.hero(), from));
    CHECK(sim.hit_boss_for_tests(1, 0));  // a scratch is not a kill
    CHECK(sim.boss().alive);
    CHECK(sim.hit_boss_for_tests(100000, 0));
    CHECK(!sim.boss().alive);
    CHECK(sim.player(0)->drachma >= drachma0 + sim.config().objectives.minotaur_drachma);
    CHECK(sim.carried_kleos(0) == sim.config().objectives.minotaur_kleos);
    CHECK(sim.kleos(Faction::Sparta) == kleos0);
    CHECK(sim.goods(0) == sim.config().objectives.minotaur_goods);
    CHECK(!sim.hit_boss_for_tests(1, 0));  // already dead
    r.run(60 * 6);
    CHECK(sim.boss().alive);  // back, with more health
    CHECK(sim.boss().hp > sim.config().objectives.minotaur_hp);
}

TEST(maze_a_javelin_thrown_inside_the_labyrinth_hits_the_minotaur) {
    MazeRig r;
    Sim& sim = r.sim();
    r.run(10);
    const Vec2 m = sim.boss().pos;
    CHECK(sim.teleport_hero(r.hero(), {m.x - 6.0f, m.y}));
    const Hero& h = sim.heroes().begin()->second;
    CHECK(in_maze(h.pos));
    for (int i = 0; i < 3 && sim.boss().alive; ++i) sim.set_hero_input(0, walk(1.0f, 0.0f, 1)), sim.tick();
    CHECK(h.alive);
    CHECK(!sim.boss().alive);
}

TEST(maze_the_gods_can_wake_a_dead_minotaur_at_once_and_stronger) {
    MazeRig r;
    Sim& sim = r.sim();
    r.run(10);
    CHECK(sim.hit_boss_for_tests(100000, 0));
    CHECK(!sim.boss().alive);
    uint8_t gods = 255;
    for (uint8_t i = 0; i < 4; ++i)
        if (sim.player(i) && sim.player(i)->faction == Faction::Gods) gods = i;
    CHECK(gods != 255);
    const_cast<Player*>(sim.player(gods))->devotion = 300;
    Command c;
    c.type = Command::Type::Power;
    c.building = uint32_t(Power::WakeMinotaur);
    CHECK(sim.command(gods, c) == CommandResult::Ok);
    r.run(int(sim.config().gods.warn_s * 60) + 30);
    CHECK(sim.boss().alive);  // back within half a second of the omen striking, not after its 5 s respawn timer
    CHECK(sim.boss().hp > sim.config().objectives.minotaur_hp);
}

TEST(maze_a_misleading_whisper_has_the_minotaurs_ear_for_a_while) {
    MazeRig r;
    Sim& sim = r.sim();
    r.run(5);
    sim.teleport_hero(r.hero(), r.server->maze_for_tests()->entrance_positions()[0]);
    r.run(2);
    uint8_t gods = 255;
    for (uint8_t i = 0; i < 4; ++i)
        if (sim.player(i) && sim.player(i)->faction == Faction::Gods) gods = i;
    CHECK(gods != 255);
    const_cast<Player*>(sim.player(gods))->devotion = 300;
    Command c;
    c.type = Command::Type::Power;
    c.building = uint32_t(Power::Mislead);
    CHECK(!sim.maze_lured());
    CHECK(sim.command(gods, c) == CommandResult::Ok);
    CHECK(sim.maze_lured());
    r.run(int(sim.config().gods.lure_s * 60) + 5);
    CHECK(!sim.maze_lured());
}

TEST(maze_vaults_pay_once_and_a_catch_no_longer_kills_outright) {
    MazeRig r;
    Sim& sim = r.sim();
    const MazeHost& host = *r.server->maze_for_tests();
    CHECK(host.vaults().size() == 4);
    // One vault per quarter, none in the chamber, all on floor the Minotaur's map can walk.
    for (const auto& v : host.vaults()) {
        CHECK(!host.in_chamber(v.pos));
        CHECK(sim.maze()->walkable(v.pos - Vec2{kMazeWorldX, 0}));
    }
    // Opening a vault pays Kleos, Drachma and goods, once.
    const int kleos0 = sim.kleos(Faction::Sparta);
    const int goods0 = sim.goods(0);
    r.walk_in();
    CHECK(sim.teleport_hero(r.hero(), host.vaults()[0].pos));
    r.run(5);
    CHECK(sim.carried_kleos(0) == GameServerConfig{}.maze_vault_kleos);
    CHECK(sim.kleos(Faction::Sparta) == kleos0);
    CHECK(sim.goods(0) == goods0 + GameServerConfig{}.maze_vault_goods);
    CHECK(sim.teleport_hero(r.hero(), host.vaults()[0].pos));
    r.run(5);
    CHECK(sim.carried_kleos(0) == GameServerConfig{}.maze_vault_kleos);
    // The first catch hurts but does not kill: the hero is still alive one second after reaching the chamber.
    const Hero& h = sim.heroes().begin()->second;
    const Vec2 chamber = maze_to_world_pos(maze_cell_centre(20, 20));
    int caught_at = -1;
    for (int i = 0; i < 20 * 60 && caught_at < 0; ++i) {
        sim.teleport_hero(r.hero(), chamber);
        r.run(1);
        if (h.hp < sim.hero_max_hp(0)) caught_at = i;
    }
    CHECK(caught_at >= 0);
    CHECK(h.alive);
}

TEST(maze_rooms_are_joined_shift_out_of_sight_and_lead_to_a_prize) {
    namespace rooms = gorgo::labyrinth::rooms;
    // Every room can be walked to, whatever the seed and after many redraws; rooms are clear, pillared or walled inside.
    for (uint64_t seed = 1; seed <= 20; ++seed) {
        rooms::Links links = rooms::initial(seed, 0);
        for (int turn = 0; turn < 5; ++turn) {
            auto map = build_maze_map(maze_layout(seed, 0, links));
            CHECK(map != nullptr);
            const Vec2 centre = maze_cell_centre(20, 20);
            for (int room = 0; room < rooms::kRoomCount; ++room)
                CHECK(map->path_length(maze_cell_centre(rooms::centre_cell(room % 7), rooms::centre_cell(room / 7)), centre) >= 0);
            links = rooms::reshuffle(links, rooms::Links{}, seed * 100 + uint64_t(turn));
        }
    }
    NodeState row;
    const rooms::Links some = rooms::initial(9, 0);
    links_to_row(some, row);
    CHECK(links_from_row(row) == some);

    // A hero walking in makes far hallways move; the ones around them stay.
    MazeHost host(3, 0);
    const Vec2 here = maze_to_world_pos(maze_cell_centre(rooms::centre_cell(1), rooms::centre_cell(1)));
    const rooms::Links before = host.links();
    const MazeHost::Outcome out = host.step({{1, here, false}});
    CHECK(out.shifted);
    for (int k = 0; k < rooms::kLinks; ++k) {
        const rooms::Ends e = rooms::ends(k);
        if (e.a == rooms::room_index(1, 1) || e.b == rooms::room_index(1, 1)) CHECK(host.links().get(k) == before.get(k));
    }
    // Standing still changes nothing more.
    CHECK(!host.step({{1, here, false}}).shifted);
    // The exit pays once, then rests somewhere else.
    const Vec2 door = host.exit_pos();
    CHECK(host.step({{1, door, false}}).escaped.size() == 1);
    CHECK(host.exit_resting() && host.step({{1, door, false}}).escaped.empty());
    for (int i = 0; i < MazeHost::kExitRestTicks; ++i) host.step({});
    CHECK(!host.exit_resting() && distance(host.exit_pos(), door) > 10.0f);
}

TEST(maze_rooms_hold_dens_shrines_and_treasure) {
    MazeRig r;
    Sim& sim = r.sim();
    int dens = 0;
    for (const auto& [id, b] : sim.beasts()) dens += in_maze(b.home) && b.hp <= 0;  // nothing stands in a room nobody is in
    CHECK(dens == MazeHost::kDens + MazeHost::kWaves);

    MazeHost host(3, 0);
    CHECK(host.shrines().size() == MazeHost::kShrines && host.hoards().size() == MazeHost::kHoards);
    for (const Vec2 den : host.dens())  // the way out is never a filled room
        CHECK(distance(den, host.exit_pos()) > 5.0f);
    // A treasure room empties once.
    const Vec2 gold = host.hoards()[0].pos;
    CHECK(host.step({{1, gold, false}}).hoards.size() == 1);
    CHECK(host.step({{1, gold, false}}).hoards.empty());
    // A shrine heals after three seconds beside it, then rests.
    const Vec2 altar = host.shrines()[0].pos;
    int healed_after = -1;
    for (int t = 1; t <= 2 * MazeHost::kShrineTicks && healed_after < 0; ++t)
        if (!host.step({{1, altar, false}}).blessed.empty()) healed_after = t;
    CHECK(healed_after == MazeHost::kShrineTicks);
    for (int t = 0; t < 2 * MazeHost::kShrineTicks; ++t) CHECK(host.step({{1, altar, false}}).blessed.empty());

    // A den's beast fights a hero in its room and can be killed there; surface heroes never draw it.
    const Beast* lair = nullptr;
    for (const auto& [id, b] : sim.beasts())
        if (in_maze(b.home)) { lair = &b; break; }
    CHECK(lair != nullptr);
    sim.wake_sown(lair->id, lair->home);
    CHECK(sim.teleport_hero(r.hero(), lair->home + Vec2{1.0f, 0}));
    const Hero& h = sim.heroes().begin()->second;
    const int full = h.hp;
    for (int i = 0; i < 120 && h.hp == full; ++i) sim.tick();
    CHECK(h.hp < full);
    sim.heal_hero(r.hero());
    CHECK(h.hp == full);
}

TEST(maze_rooms_are_dealt_the_same_for_the_server_and_the_clients) {
    const MazeHost host(12345, 0);
    const RoomPlan plan = maze_room_plan(12345, 0);
    int kinds[int(RoomKind::Race) + 1] = {};
    for (const RoomKind k : plan.kind) ++kinds[int(k)];
    CHECK_EQ(kinds[int(RoomKind::Den)], MazeHost::kDens);
    CHECK_EQ(kinds[int(RoomKind::Shrine)], MazeHost::kShrines);
    CHECK_EQ(kinds[int(RoomKind::Treasure)], MazeHost::kHoards);
    CHECK_EQ(kinds[int(RoomKind::Trap)], MazeHost::kTraps);
    CHECK_EQ(kinds[int(RoomKind::King)], 1);
    CHECK_EQ(kinds[int(RoomKind::Sown)], 1);
    CHECK_EQ(kinds[int(RoomKind::Blood)], 1);
    CHECK_EQ(kinds[int(RoomKind::Race)], 1);
    for (int k = int(RoomKind::Flooded); k <= int(RoomKind::Lamps); ++k) CHECK(kinds[k] >= 2);
    CHECK_EQ(host.dens().size(), plan.dens.size());
    for (size_t i = 0; i < plan.dens.size(); ++i) CHECK_EQ(plan.dens[i] >= 0 && plan.kind[size_t(plan.dens[i])] == RoomKind::Den, true);
}

TEST(maze_a_den_shuts_its_hallways_until_the_beast_is_slain) {
    MazeHost host(3, 0);
    const Vec2 den = host.dens()[0];
    const RoomPlan plan = maze_room_plan(3, 0);
    const int room = plan.dens[0];
    const auto open_here = [&] {
        int n = 0;
        for (int l = 0; l < gorgo::labyrinth::rooms::kLinks; ++l) {
            const auto e = gorgo::labyrinth::rooms::ends(l);
            if ((e.a == room || e.b == room) && host.links().get(l)) ++n;
        }
        return n;
    };
    host.step({{1, den + Vec2{5.2f, 0}, false}});  // in the doorway: nothing closes on the hero, nothing rises
    CHECK_EQ(host.sealed_room(), -1);
    const MazeHost::Outcome in = host.step({{1, den, false}});
    CHECK(in.sealed && in.shifted && in.roused == 0);
    CHECK_EQ(host.sealed_room(), room);
    CHECK_EQ(open_here(), 0);
    CHECK(!host.step({{1, den, false}}).shifted);
    // Slain: the hallways come back and the deed counts towards the way out.
    host.set_den_beast(0, false, den);
    CHECK(host.step({{1, den, false}}).shifted);
    CHECK_EQ(host.sealed_room(), -1);
    CHECK(open_here() > 0);
    CHECK_EQ(host.deeds(1), 1);
    // Slain, it stays empty. A beast nobody slew lies down again when the hero dies, and rises for the next one in.
    for (int i = 0; i < MazeHost::kDenRestTicks; ++i) host.step({});
    CHECK(!host.step({{1, den, false}}).sealed);
    MazeHost again(3, 0);
    CHECK(again.step({{1, den, false}}).roused == 0);
    const MazeHost::Outcome gone = again.step({});
    CHECK(gone.shifted && gone.dozed == 0);
    for (int i = 0; i < MazeHost::kDenRestTicks; ++i) again.step({});
    CHECK(again.step({{1, den, false}}).roused == 0);
}

TEST(maze_the_gods_can_turn_it_on_the_runner) {
    MazeHost host(3, 0);
    const Vec2 room = maze_to_world_pos(maze_cell_centre(gorgo::labyrinth::rooms::centre_cell(1), gorgo::labyrinth::rooms::centre_cell(1)));
    const gorgo::labyrinth::rooms::Links before = host.links();
    CHECK(host.turn({{1, room, false}}));
    CHECK_EQ(host.sealed_room(), gorgo::labyrinth::rooms::room_index(1, 1));
    CHECK(!host.turn({{1, room, false}}));  // one shutting at a time
    for (int i = 0; i < MazeHost::kTurnTicks; ++i) host.step({{1, room, false}});
    CHECK_EQ(host.sealed_room(), -1);
    CHECK(!(host.links() == before));
}

TEST(maze_gardens_mend) {
    MazeHost host(3, 0);
    const RoomPlan plan = maze_room_plan(3, 0);
    const auto middle = [&](RoomKind kind) {
        for (int room = 0; room < gorgo::labyrinth::rooms::kRoomCount; ++room)
            if (plan.kind[size_t(room)] == kind)
                return maze_to_world_pos(maze_cell_centre(gorgo::labyrinth::rooms::centre_cell(room % 7), gorgo::labyrinth::rooms::centre_cell(room / 7)));
        return Vec2{};
    };
    int mended = 0;
    for (int i = 0; i < 4 * MazeHost::kMendTicks; ++i) mended += int(host.step({{1, middle(RoomKind::Garden), false}}).mended.size());
    CHECK_EQ(mended, 4);
}

TEST(maze_the_minotaurs_hall_shuts_on_you_both_and_opens_when_it_falls) {
    MazeHost host(3, 0);
    const Vec2 hall = host.heart_pos();  // where the Minotaur starts
    const MazeHost::Outcome in = host.step({{1, hall + Vec2{5.0f, 0}, false}});
    CHECK(in.sealed);
    CHECK_EQ(host.sealed_room(), gorgo::labyrinth::rooms::room_index(3, 3));
    host.set_minotaur_alive(false);
    CHECK(host.step({{1, hall + Vec2{5.0f, 0}, false}}).shifted);
    CHECK_EQ(host.sealed_room(), -1);
    CHECK_EQ(host.deeds(1), 1);
    // A dead Minotaur leaves the rest of the Labyrinth working.
    CHECK(host.step({{1, host.hoards()[0].pos, false}}).hoards.size() == 1);
}

TEST(maze_a_catch_bursts_the_shut_doors) {
    MazeHost host(3, 0);
    const Vec2 hall = host.heart_pos();
    CHECK(host.step({{1, hall + Vec2{5.0f, 0}, false}}).sealed);
    bool caught = false;
    for (int i = 0; i < MazeHost::kChamberTicks - 1 && !caught; ++i) caught = !host.step({{1, hall, false}}).caught.empty();
    CHECK(caught);
    host.step({{1, hall, false}});
    CHECK_EQ(host.sealed_room(), -1);
}

TEST(maze_a_gate_stays_barred_for_a_while_after_coming_up) {
    MazeRig r;
    Sim& sim = r.sim();
    const MazePortal portal = sim.portals()[0];
    const Hero& h = sim.heroes().begin()->second;
    HeroInput idle = walk(1, 0);
    idle.move_y = 0;
    HeroInput use = idle;
    use.buttons = kBtnUse;
    const auto press = [&] {
        sim.set_hero_input(0, idle), sim.tick();
        sim.set_hero_input(0, use), sim.tick();
    };
    CHECK(sim.teleport_hero(r.hero(), portal.surface));
    press();
    CHECK(in_maze(h.pos));
    CHECK(sim.teleport_hero(r.hero(), portal.inside));
    press();  // out again
    CHECK(!in_maze(h.pos));
    sim.tick();
    CHECK(h.below_cd > 0);
    press();
    CHECK(!in_maze(h.pos));
    for (int i = 0; i < int(sim.config().maze_rest_s * 60.0f) + 2; ++i) sim.set_hero_input(0, idle), sim.tick();
    CHECK(sim.teleport_hero(r.hero(), portal.surface));
    press();
    CHECK(in_maze(h.pos));
}

TEST(maze_trap_spikes_strike_the_middle_on_the_beat_and_never_the_rim) {
    MazeHost host(3, 0);
    CHECK(host.traps().size() == MazeHost::kTraps);
    const Vec2 pit = host.traps()[0];
    const Vec2 rim = pit + Vec2{MazeHost::kTrapHalfM + 1.0f, 0};
    int struck = 0, rim_struck = 0;
    for (int t = 0; t < 3 * MazeHost::kTrapBeat; ++t)
        for (uint32_t id : host.step({{1, pit, false}, {2, rim, false}}).spiked) (id == 1 ? struck : rim_struck) += 1;
    CHECK(struck == 3);
    CHECK(rim_struck == 0);
}

TEST(maze_fire_traps_burn_one_half_and_then_the_other) {
    MazeHost host(3, 0);
    const Vec2 pit = host.traps()[MazeHost::kFireFrom];
    const Vec2 west = pit + Vec2{-1.5f, 0}, east = pit + Vec2{1.5f, 0};
    int w = 0, e = 0, together = 0;
    for (int t = 0; t < 3 * MazeHost::kTrapBeat; ++t) {
        const auto out = host.step({{1, west, false}, {2, east, false}});
        together += out.spiked.size() == 2;
        for (uint32_t id : out.spiked) (id == 1 ? w : e) += 1;
    }
    CHECK_EQ(w, 3);
    CHECK_EQ(e, 3);
    CHECK_EQ(together, 0);  // there is always a half to stand on
}

TEST(maze_a_unit_cast_below_finds_treasure_and_mending_for_its_city) {
    MazeRig r;
    Sim& sim = r.sim();
    uint8_t th = 255;
    for (uint8_t i = 0; i < 8 && sim.player(i); ++i)
        if (sim.player(i)->faction == Faction::Thebes) th = i;
    CHECK(th != 255);
    r.run(3);
    const Vec2 gold = r.server->maze_for_tests()->hoards()[0].pos;
    const uint32_t id = sim.spawn_unit(th, UnitKind::Brute, {10, 10});
    sim.place_unit_for_tests(id, gold);
    const double before = sim.player(th)->bronze;
    r.run(6);
    CHECK(sim.player(th)->bronze >= before + 8);
    CHECK(r.server->maze_for_tests()->hoards()[0].taken);
}

TEST(maze_each_visit_draws_its_prize_and_fills_the_hoards_again) {
    MazeHost host(3, 0);
    const Vec2 gold = host.hoards()[0].pos;
    std::set<int> prizes, kinds;
    for (int visit = 0; visit < 40; ++visit) {
        CHECK(host.step({{1, gold, false}}).hoards.size() == 1);  // full again on every visit
        prizes.insert(host.prize(1));
        kinds.insert(host.hoard_kind(0));
        host.step({});  // up and out
    }
    CHECK(prizes.size() == MazeHost::kPrizes);
    CHECK(kinds.size() == MazeHost::kPrizes);
}

TEST(maze_treasure_is_carried_until_it_is_got_out) {
    MazeRig r;
    Sim& sim = r.sim();
    const MazeHost& host = *r.server->maze_for_tests();
    const auto silver = [&] { return sim.player(sim.heroes().begin()->second.owner)->drachma; };
    const auto take = [&](size_t i) {
        CHECK(sim.teleport_hero(r.hero(), host.hoards()[i].pos));
        r.run(6);
    };
    const auto before = silver();
    r.walk_in();
    take(0);
    const GameServer::Haul one = r.server->maze_haul(r.hero());
    CHECK(one.rooms == 1 && one.drachma + one.goods + one.kleos > 0);
    CHECK(silver() == before);  // carried, not paid
    take(1);
    CHECK(r.server->maze_haul(r.hero()).rooms == 2);
    const GameServer::Haul two = r.server->maze_haul(r.hero());
    CHECK(two.drachma + two.goods + two.kleos > one.drachma + one.goods + one.kleos);
    const auto kleos = sim.kleos(Faction::Sparta);
    CHECK(sim.teleport_hero(r.hero(), sim.maze_portals()[0].surface));  // out by a gate
    r.run(6);
    CHECK(r.server->maze_haul(r.hero()).rooms == 0);
    CHECK(silver() == before + two.drachma);
    CHECK(sim.kleos(Faction::Sparta) == kleos + two.kleos);
    // Dying below loses it.
    r.walk_in();
    take(2);
    CHECK(r.server->maze_haul(r.hero()).rooms == 1);
    const auto held = silver();
    sim.hurt_hero(r.hero(), 100000, 255);
    r.run(6);
    CHECK(r.server->maze_haul(r.hero()).rooms == 0);
    CHECK(silver() <= held);  // and most of what he had already banked
}

TEST(maze_the_panel_is_told_all_the_kleos_carried) {
    MemoryNetwork net;
    MemoryTransport smem{net, Address::ipv4(10, 0, 0, 1, 7000)}, cmem{net, Address::ipv4(10, 0, 0, 2, 7001)};
    GameServerConfig cfg;
    cfg.maze = true;
    cfg.maze_shrine_kleos = 20;  // large, so a capped or rounded figure shows
    GameServer server(smem, arena(), cfg);
    GameClientConfig cc;
    cc.faction = Faction::Sparta;
    GameClient client(cmem, cc);
    double t = 0;
    const auto run = [&](int ticks) {
        for (int i = 0; i < ticks; ++i) t += 1.0 / 60.0, server.update(t), client.update(t);
    };
    client.connect(Address::ipv4(10, 0, 0, 1, 7000), t);
    run(240);  // past the spawn protection
    Sim& sim = server.sim_for_tests();
    const uint32_t hero = sim.heroes().begin()->first;
    const MazeHost& host = *server.maze_for_tests();
    // What a hoard holds is drawn each visit: go in again until one pays well in Kleos (more than the panel's first bits).
    GameServer::Haul haul;
    for (int visit = 0; visit < 30 && haul.kleos <= 45; ++visit) {
        CHECK(sim.teleport_hero(hero, sim.maze_portals()[0].surface));
        run(12);
        CHECK(sim.teleport_hero(hero, sim.maze_portals()[0].inside));  // the rooms are dealt as he walks in
        run(12);
        for (size_t i = 0; i < host.hoards().size(); ++i) {
            CHECK(sim.teleport_hero(hero, host.hoards()[i].pos));
            run(12);
        }
        run(30);
        haul = server.maze_haul(hero);
        CHECK(haul.rooms == MazeHost::kHoards);
    }
    CHECK(haul.kleos > 45);
    CHECK(host.build_number() > 0 && client.maze_build() == host.build_number());  // the client predicts in the same building
    bool told = false;
    for (const auto& [id, o] : client.world().objectives)
        if (o.owner == kObjHeart) {
            told = true;
            CHECK((o.reserved[0] >> 1) == std::min(127, haul.kleos));
            CHECK(o.reserved[1] == haul.goods);
        }
    CHECK(told);
}

// A bot Spartan goes down for real: it empties something there and comes back up alive.
TEST(maze_a_bot_spartan_visits_and_gets_out) {
    MemoryNetwork net;
    MemoryTransport smem{net, Address::ipv4(10, 0, 0, 1, 7000)}, cmem{net, Address::ipv4(10, 0, 0, 2, 7001)};
    GameServerConfig cfg;
    cfg.maze = true;
    // Nothing to hunt up top: a bot chasing a far beast for minutes is not what this is about, and ate most of the time.
    cfg.sim.objectives.beast_count = 0;
    cfg.sim.objectives.hydra_at = 0;
    GameServer server(smem, arena(), cfg);
    GameClientConfig cc;
    cc.faction = Faction::Spectator;  // someone watching keeps a match of bots going
    GameClient client(cmem, cc);
    double t = 0;
    client.connect(Address::ipv4(10, 0, 0, 1, 7000), t);
    const auto step = [&] { t += 1.0 / 60.0, server.update(t), client.update(t); };
    for (int i = 0; i < 120; ++i) step();
    Sim& sim = server.sim_for_tests();
    sim.begin_match();
    for (size_t i = 1; i < sim.player_count(); ++i) sim.set_bot(uint8_t(i), false);  // nobody to fight up here
    const uint32_t hero = sim.heroes().begin()->first;
    const auto found = [&] {
        int n = 0;
        for (const auto& h : server.maze_for_tests()->hoards()) n += h.taken;
        for (const auto& v : server.maze_for_tests()->vaults()) n += v.taken;
        return n;
    };
    bool went = false, came_back = false;
    for (int i = 0; i < 60 * 600 && !came_back; ++i) {
        step();
        const Hero& h = sim.heroes().at(hero);
        went |= h.alive && in_maze(h.pos);
        came_back = went && h.alive && !in_maze(h.pos) && found() > 0;
    }
    CHECK(went);
    CHECK(came_back);
}

// And the rooms where he chooses his risk: over a few visits it gives blood at Ares' altar or runs Hermes' race.
TEST(maze_a_bot_spartan_tries_the_altar_and_the_race) {
    MemoryNetwork net;
    MemoryTransport smem{net, Address::ipv4(10, 0, 0, 1, 7000)}, cmem{net, Address::ipv4(10, 0, 0, 2, 7001)};
    GameServerConfig cfg;
    cfg.maze = true;
    cfg.sim.objectives.beast_count = 0;
    cfg.sim.objectives.hydra_at = 0;
    cfg.sim.match_seconds = 7200.0f;  // many visits: which rooms he reaches is luck, and differs by compiler
    cfg.sim.kleos_goal = 100000;
    cfg.sim.world_events.enabled = false;  // a long run: no event should drag him off or turn him to stone
    GameServer server(smem, arena(), cfg);
    GameClientConfig cc;
    cc.faction = Faction::Spectator;
    GameClient client(cmem, cc);
    double t = 0;
    client.connect(Address::ipv4(10, 0, 0, 1, 7000), t);
    const auto step = [&] { t += 1.0 / 60.0, server.update(t), client.update(t); };
    for (int i = 0; i < 120; ++i) step();
    Sim& sim = server.sim_for_tests();
    sim.begin_match();
    for (size_t i = 1; i < sim.player_count(); ++i) sim.set_bot(uint8_t(i), false);
    bool gave = false, ran = false;
    int i = 0;
    for (; i < 60 * 7200 && !(gave && ran); ++i) {  // (usually done well inside half an hour)
        step();
        // He goes down for bars while he has none: spend them, so that he keeps visiting and the rooms are not down to luck.
        if (const Hero& h = sim.heroes().begin()->second; !in_maze(h.pos)) const_cast<Player*>(sim.player(h.owner))->adamant = 0;
        else sim.heal_hero(sim.heroes().begin()->first);  // and whole: the altar is for a Spartan with blood to spare
        gave |= server.maze_for_tests()->blood_given() > 0;
        ran |= server.maze_for_tests()->race_touched() > 0;
    }
    CHECK(gave);
    CHECK(ran);  // (it wins too when it gets there, but this stops at the first stone)
}

TEST(maze_each_building_is_different_and_keeps_its_gates) {
    MazeHost host(12345, 0);
    const auto gates = host.entrance_positions();
    const auto first = host.layout().walls;
    for (int i = 0; i < kMazeBuilds + 2; ++i) {
        host.regenerate();
        CHECK(host.entrance_positions().size() == gates.size());
        for (size_t g = 0; g < gates.size(); ++g) {
            CHECK(distance(host.entrance_positions()[g], gates[g]) < 0.01f);
            const Vec2 at = gates[g] - Vec2{kMazeWorldX, 0};
            CHECK(!host.map()->find_path(at, host.heart_pos() - Vec2{kMazeWorldX, 0}, 0.4f).empty());
        }
        CHECK(host.shrines().size() == size_t(MazeHost::kShrines));
        CHECK(host.hoards().size() == size_t(MazeHost::kHoards));
    }
    CHECK(host.build_number() == 2);
    CHECK(host.layout().walls != first);
    NodeState row;
    links_to_row(host.links(), row, host.build_number());
    CHECK(links_from_row(row) == host.links());
    CHECK(build_from_row(row) == host.build_number());
}

TEST(maze_every_visit_is_to_a_new_labyrinth_with_the_taken_vaults_still_empty) {
    MazeRig r;
    Sim& sim = r.sim();
    const MazeHost& host = *r.server->maze_for_tests();
    r.walk_in();
    const uint8_t first = host.build_number();
    CHECK(sim.teleport_hero(r.hero(), host.vaults()[0].pos));
    r.run(6);
    CHECK(host.vaults()[0].taken);
    CHECK(host.build_number() == first);  // walking about inside changes nothing but the hallways
    uint32_t lair = 0;
    for (const auto& [id, b] : sim.beasts())
        if (in_maze(b.home)) { lair = id; break; }
    CHECK(sim.teleport_hero(r.hero(), sim.maze_portals()[0].surface));
    r.run(6);
    CHECK(host.build_number() == first);  // nor does leaving
    r.walk_in();
    CHECK(host.build_number() == first + 1);
    CHECK(host.vaults()[0].taken && !host.vaults()[1].taken);
    for (const auto& h : host.hoards()) CHECK(!h.taken);
    const Beast& beast = sim.beasts().at(lair);
    bool in_a_den = false;
    for (const Vec2 den : host.dens()) in_a_den = in_a_den || distance(den, beast.home) < 0.1f;
    CHECK(in_a_den && beast.hp <= 0);
    for (const auto& [id, b] : sim.beasts())  // nothing from the surface lives down here
        CHECK(!in_maze(b.home) || b.kind == kSpartos);
}

TEST(maze_units_below_keep_their_footing_and_way_out_through_a_rebuild) {
    MazeRig r;
    Sim& sim = r.sim();
    const MazeHost& host = *r.server->maze_for_tests();
    uint8_t th = 255;
    for (uint8_t i = 0; i < 8 && sim.player(i); ++i)
        if (sim.player(i)->faction == Faction::Thebes) th = i;
    // Someone has to be watching, or the server starts the match afresh after a quarter of a minute.
    MemoryTransport cmem{r.net, Address::ipv4(10, 0, 0, 2, 7001)};
    GameClientConfig cc;
    cc.faction = Faction::Sparta;
    GameClient client(cmem, cc);
    const auto run = [&](int ticks) {
        for (int i = 0; i < ticks; ++i) r.run(1), client.update(r.t_);
    };
    client.connect(Address::ipv4(10, 0, 0, 1, 7000), r.t_);
    run(240);
    const Vec2 shift{kMazeWorldX, 0};
    const Vec2 gate_up = sim.maze_portals()[0].surface;
    uint64_t s = 99;
    const auto somewhere = [&] {  // an open spot anywhere on the present map, hallways included
        s = s * 6364136223846793005ull + 1442695040888963407ull;
        const Vec2 p{float(int((s >> 20) % 1600) - 800) / 10.0f, float(int((s >> 40) % 1600) - 800) / 10.0f};
        return host.map()->nearest_walkable(p) + shift;
    };
    std::vector<uint32_t> ids;
    for (int i = 0; i < 24; ++i) ids.push_back(sim.spawn_unit(th, UnitKind::Brute, {10, 10}));
    int visits = 0;
    for (int visit = 0; visit < 8; ++visit) {
        for (size_t i = 0; i < ids.size(); ++i) {
            sim.place_unit_for_tests(ids[i], somewhere());
            Unit& u = const_cast<Unit&>(sim.units().at(ids[i]));
            u.order = i % 2 ? Unit::Order::Move : Unit::Order::Idle;  // half are on their way somewhere
            u.goal = somewhere();
        }
        sim.heal_hero(r.hero());
        const int before = host.build_number();
        r.walk_in();
        visits += host.build_number() != before;
        for (uint32_t id : ids) {
            if (!in_maze(sim.units().at(id).pos)) continue;  // near a gate, and already out
            const Vec2 p = sim.units().at(id).pos - shift;
            CHECK(host.map()->walkable(p));
            CHECK(host.map()->path_length(p, sim.maze_portals()[0].inside - shift) >= 0);
        }
        CHECK(sim.teleport_hero(r.hero(), gate_up));
        r.run(6);
    }
    CHECK(visits == 8);
    sim.hit_boss_for_tests(100000, 255);  // out of the way for the walk home
    int still_below = int(ids.size());
    for (int sec = 0; sec < 600 && still_below; ++sec) {
        run(60);
        still_below = 0;
        for (uint32_t id : ids) {
            const auto it = sim.units().find(id);
            still_below += it != sim.units().end() && in_maze(it->second.pos);
        }
    }
    CHECK(still_below == 0);
    int out = 0;
    for (uint32_t id : ids) out += int(sim.units().count(id));
    CHECK(out >= 20);  // a den beast or the Minotaur may take one, as on any visit
}

// An entity that has gone cannot come back under its old id once younger ones exist (GameServer::flush_pending), so
// each new Minotaur needs a new one, or nobody sees it.
TEST(maze_a_new_minotaur_is_seen_by_the_players) {
    MemoryNetwork net;
    MemoryTransport smem{net, Address::ipv4(10, 0, 0, 1, 7000)}, cmem{net, Address::ipv4(10, 0, 0, 2, 7001)};
    GameServerConfig cfg;
    cfg.maze = true;
    cfg.sim.objectives.minotaur_respawn_s = 2.0f;
    cfg.sim.kleos_goal = 10000;  // two slain Minotaurs must not end the match
    cfg.maze_catch_pct = 1;  // the hero stands beside it to look
    GameServer server(smem, arena(), cfg);
    GameClientConfig cc;
    cc.faction = Faction::Sparta;
    GameClient client(cmem, cc);
    double t = 0;
    const auto run = [&](int ticks) {
        for (int i = 0; i < ticks; ++i) t += 1.0 / 60.0, server.update(t), client.update(t);
    };
    client.connect(Address::ipv4(10, 0, 0, 1, 7000), t);
    run(240);
    Sim& sim = server.sim_for_tests();
    sim.begin_match();
    const uint32_t hero = sim.heroes().begin()->first;
    const auto seen = [&] {
        for (const auto& m : client.world().monsters)
            if (m.s.kind == kMonsterKindMinotaur) return true;
        return false;
    };
    const auto go_in = [&] {  // to the hall, where it stands
        CHECK(sim.teleport_hero(hero, sim.maze_portals()[0].inside));
        run(6);
        CHECK(sim.teleport_hero(hero, server.maze_for_tests()->heart_pos() + Vec2{6.0f, 0}));
        run(30);
    };
    go_in();
    CHECK(sim.boss().alive && seen());
    CHECK(sim.hit_boss_for_tests(100000, 0));
    sim.spawn_unit_for_tests(1, UnitKind::Brute, {40.0f, 40.0f});  // a younger entity than the old Minotaur
    run(30);
    CHECK(!seen());
    run(60 * 3);
    CHECK(sim.boss().alive && seen());
    // Killed again, it is back the moment a hero walks in anew (long before its own time).
    CHECK(sim.hit_boss_for_tests(100000, 0));
    CHECK(sim.teleport_hero(hero, sim.maze_portals()[0].surface));
    run(12);
    go_in();
    CHECK(sim.boss().alive && seen());
}

namespace {
// A Labyrinth where no hallway leads east from the Minotaur's hall, and where a hero stands in the room beyond.
struct RamSetup {
    MazeHost maze;
    int link = -1;
    Vec2 room, hall;
    explicit RamSetup(uint64_t seed) : maze(seed, 0) {}
};
std::unique_ptr<RamSetup> ram_setup() {
    namespace rooms = gorgo::labyrinth::rooms;
    for (uint64_t seed = 1; seed < 200; ++seed) {
        auto s = std::make_unique<RamSetup>(seed);
        const int chamber = rooms::room_index(3, 3), east = rooms::room_index(4, 3);
        for (int k = 0; k < rooms::kLinks; ++k)
            if (const rooms::Ends e = rooms::ends(k); e.a == chamber && e.b == east && !s->maze.links().get(k)) s->link = k;
        if (s->link < 0) continue;
        s->hall = s->maze.heart_pos();
        s->room = {s->hall.x + 24.0f, s->hall.y};
        return s;
    }
    return nullptr;
}
bool gored(const MazeHost::Outcome& o) { return !o.caught.empty(); }
}  // namespace

TEST(maze_the_minotaur_smashes_through_the_wall_to_the_room_next_door) {
    auto s = ram_setup();
    CHECK(s != nullptr);
    if (!s) return;
    MazeHost& maze = s->maze;
    const std::vector<MazeHost::Body> in_lane{{7, s->room, false}};
    const Vec2 wall{s->hall.x + 12.0f, s->hall.y};  // the rock between the two rooms
    const auto solid = [&] { return !maze.map()->walkable_tile(maze.map()->tile_of(wall.x - kMazeWorldX), maze.map()->tile_of(wall.y)); };
    CHECK(solid());
    maze.step(in_lane);
    CHECK(maze.minotaur().mode == gorgo::labyrinth::Mode::kRam);  // he paws at the wall: time to get out of the way
    uint8_t wire[kMonsterStateSize];
    maze.monster_state().pack(wire);
    CHECK(MonsterState::unpack(wire).has_value());  // the clients must be told, or they get no warning
    for (int t = 0; t < MazeHost::kRamTicks - 1; ++t) maze.step(in_lane);
    CHECK(!maze.links().get(s->link));
    CHECK(solid());
    const MazeHost::Outcome broke = maze.step(in_lane);
    CHECK(broke.shifted);
    CHECK(maze.links().get(s->link));
    CHECK(maze.broken().get(s->link));
    CHECK(!solid());
    bool caught = false;
    for (int t = 0; t < 60 && !caught; ++t) caught = gored(maze.step(in_lane));
    CHECK(caught);  // whoever stayed in the way
    // The hallways move as he walks about; the hole is not built up again.
    for (int i = 0; i < 6; ++i) maze.step({{7, {s->hall.x + (i % 2 ? 72.0f : -72.0f), s->hall.y}, false}});
    CHECK(maze.links().get(s->link));
    maze.regenerate();
    CHECK(maze.broken() == gorgo::labyrinth::rooms::Links{});
}

TEST(maze_stepping_aside_dodges_the_wall_charge) {
    auto s = ram_setup();
    CHECK(s != nullptr);
    if (!s) return;
    MazeHost& maze = s->maze;
    std::vector<MazeHost::Body> hero{{7, s->room, false}};
    maze.step(hero);
    CHECK(maze.minotaur().mode == gorgo::labyrinth::Mode::kRam);
    hero[0].pos.y += 4.0f;  // a cell to the side, well within the two seconds
    bool caught = false;
    for (int t = 0; t < MazeHost::kRamTicks + 60 && maze.minotaur().mode != gorgo::labyrinth::Mode::kStunned; ++t)
        caught = gored(maze.step(hero)) || caught;
    CHECK(maze.broken().get(s->link));
    CHECK(maze.minotaur().mode == gorgo::labyrinth::Mode::kStunned);
    CHECK(!caught);
}

TEST(maze_the_kings_gold_is_taken_by_standing_for_it_and_marks_the_hero) {
    MazeHost host(3, 0);
    const Vec2 gold = host.king_pos();
    for (int t = 0; t < MazeHost::kKingTicks - 1; ++t) CHECK_EQ(host.step({{1, gold, false}}).gilded, 0u);
    host.step({});  // stepped away: it starts over
    for (int t = 0; t < MazeHost::kKingTicks - 1; ++t) CHECK_EQ(host.step({{1, gold, false}}).gilded, 0u);
    CHECK_EQ(host.step({{1, gold, false}}).gilded, 1u);
    CHECK(host.gilded(1) && host.king_taken());
    host.forget(1);
    CHECK(!host.gilded(1) && host.king_taken());  // once a visit
    host.regenerate();
    CHECK(!host.king_taken());
}

TEST(maze_the_sown_field_shuts_wave_by_wave_and_pays_only_a_beaten_one) {
    MazeHost host(3, 0);
    host.set_minotaur_alive(false);
    const Vec2 field = host.sown_pos();
    const auto sow = [&] {
        for (int t = 0; t < 2 * MazeHost::kSowTicks; ++t)
            if (host.step({{1, field, false}}).woke == 1) return true;
        return false;
    };
    for (int wave = 0; wave < MazeHost::kWaves; ++wave) {
        CHECK(sow());
        CHECK(host.wave_up());
        CHECK(host.step({{1, field, false}}).reaped.empty());  // the dead still stand
        host.set_sown_alive(0);
        const auto out = host.step({{1, field, false}});
        CHECK(out.reaped.size() == 1 && out.reaped[0].second == wave);
        CHECK(!host.wave_up());
    }
    CHECK(!sow());  // reaped out until the next visit
    host.regenerate();
    host.set_minotaur_alive(false);
    const Vec2 next = host.sown_pos();
    for (int t = 0; t < 2 * MazeHost::kSowTicks && !host.wave_up(); ++t) host.step({{1, next, false}});
    CHECK(host.wave_up());
    bool slept = false;
    for (int t = 0; t < MazeHost::kWaveTicks && !slept; ++t) slept = host.step({{1, next, false}}).slept;
    CHECK(slept);
    CHECK_EQ(host.sown_waves(), 0);
}

TEST(maze_the_kings_gold_pays_at_the_way_out_and_doubles_the_haul) {
    MazeRig r;
    Sim& sim = r.sim();
    const MazeHost& host = *r.server->maze_for_tests();
    const uint8_t sp = sim.heroes().begin()->second.owner;
    const auto silver = [&] { return sim.player(sp)->drachma; };
    r.walk_in();
    CHECK(sim.teleport_hero(r.hero(), host.hoards()[0].pos));
    r.run(6);
    const GameServer::Haul haul = r.server->maze_haul(r.hero());
    CHECK(haul.rooms == 1);
    CHECK(sim.teleport_hero(r.hero(), host.king_pos()));
    r.run(3 * 60);
    CHECK(host.gilded(r.hero()));
    const auto before = silver();
    CHECK(sim.teleport_hero(r.hero(), host.exit_pos()));
    r.run(6);
    const GameServerConfig c;
    CHECK(silver() >= before + c.maze_king_drachma + haul.drachma * c.maze_king_haul_pct / 100);
    CHECK(r.server->maze_haul(r.hero()).rooms == 0);
}

TEST(maze_the_sown_dead_rise_one_more_each_wave_and_stay_down) {
    MazeRig r;
    Sim& sim = r.sim();
    const MazeHost& host = *r.server->maze_for_tests();
    const uint8_t sp = sim.heroes().begin()->second.owner;
    const auto standing = [&] {
        std::vector<uint32_t> out;
        for (const auto& [id, b] : sim.beasts())
            if (b.sown && b.hp > 0) out.push_back(id);
        return out;
    };
    r.walk_in();
    CHECK(standing().empty());
    for (int wave = 0; wave < 2; ++wave) {
        sim.heal_hero(r.hero());
        CHECK(sim.teleport_hero(r.hero(), host.sown_pos()));
        for (int i = 0; i < 60 && !host.wave_up(); ++i) r.run(3);
        r.run(3);
        CHECK_EQ(int(standing().size()), wave + 1);
        for (uint32_t id : standing()) {
            sim.hit_beast_for_tests(id, 10000, sp);  // down into a heap ...
            CHECK(sim.teleport_hero(r.hero(), sim.beasts().at(id).pos + Vec2{-2.0f, 0}));
        }
        r.run(int(60 * (kPileTime + 0.3)));  // ... up once, and down for good
        for (uint32_t id : standing()) sim.hit_beast_for_tests(id, 10000, sp);
        r.run(12);
        CHECK(standing().empty());
        CHECK(!host.wave_up());
        CHECK_EQ(host.sown_waves(), wave + 1);
    }
    const GameServer::Haul haul = r.server->maze_haul(r.hero());
    const GameServerConfig c;
    CHECK_EQ(haul.drachma, c.maze_sown_drachma * 3);
}

TEST(maze_the_kings_gold_is_left_behind_at_a_gate_and_pays_only_once) {
    MazeRig r;
    Sim& sim = r.sim();
    const MazeHost& host = *r.server->maze_for_tests();
    const uint8_t sp = sim.heroes().begin()->second.owner;
    const auto silver = [&] { return sim.player(sp)->drachma; };
    const auto take_both = [&] {
        CHECK(sim.teleport_hero(r.hero(), host.hoards()[0].pos));
        r.run(6);
        CHECK(sim.teleport_hero(r.hero(), host.king_pos()));
        r.run(3 * 60);
        CHECK(host.gilded(r.hero()));
    };
    r.walk_in();
    take_both();
    const GameServer::Haul haul = r.server->maze_haul(r.hero());
    const auto before = silver();
    CHECK(sim.teleport_hero(r.hero(), sim.maze_portals()[0].surface));
    r.run(12);
    CHECK_EQ(silver(), before + haul.drachma);  // no gold, no doubling
    CHECK(!host.gilded(r.hero()));
    // The next visit starts clean, and its way out pays the gold and the doubling once, with no adamantium of its own.
    r.walk_in();
    CHECK(!host.king_taken() && r.server->maze_haul(r.hero()).rooms == 0);
    take_both();
    const int bars = sim.player(sp)->adamant;
    CHECK(sim.teleport_hero(r.hero(), host.exit_pos()));
    r.run(12);
    const GameServerConfig c;
    CHECK(sim.player(sp)->adamant <= bars + sim.config().adamant.per_vault);  // the way out's own share only
    const auto paid = silver();
    r.run(60);
    CHECK_EQ(silver(), paid);
    CHECK(c.maze_king_haul_pct == 200);
}

TEST(maze_ares_takes_blood_three_times_and_only_from_one_who_can_give) {
    MazeHost host(3, 0);
    host.set_minotaur_alive(false);
    const Vec2 altar = host.blood_pos();
    for (int t = 0; t < 2 * MazeHost::kBloodTicks; ++t) CHECK_EQ(host.step({{1, altar, false, false}}).bled, 0u);
    CHECK(host.blood_refused());
    for (int gift = 0; gift < MazeHost::kGifts; ++gift) {
        host.step({{1, altar + Vec2{4.0f, 0}, false}});  // stepped off: the next one is chosen afresh
        int taken = 0;
        for (int t = 0; t < 3 * MazeHost::kBloodTicks; ++t) taken += host.step({{1, altar, false}}).bled == 1u;
        CHECK_EQ(taken, 1);  // standing on does not give twice
    }
    host.step({{1, altar + Vec2{4.0f, 0}, false}});
    for (int t = 0; t < 2 * MazeHost::kBloodTicks; ++t) CHECK_EQ(host.step({{1, altar, false}}).bled, 0u);
    CHECK_EQ(host.blood_given(), MazeHost::kGifts);
    host.regenerate();
    CHECK_EQ(host.blood_given(), 0);
}

TEST(maze_hermes_race_is_won_by_touching_every_stone_in_time) {
    MazeHost host(3, 0);
    host.set_minotaur_alive(false);
    const Vec2 mid = host.race_pos();
    const auto start = [&] {
        host.step({});
        for (int t = 0; t < MazeHost::kRaceStartTicks; ++t) host.step({{1, mid, false}});
        return host.race_stone();
    };
    CHECK(start() >= 0 && host.race_stone() != 4);
    for (int t = 0; t < 20 * 10 && host.race_stone() >= 0; ++t) host.step({{1, mid, false}});  // too slow: dark
    CHECK(host.race_stone() < 0 && !host.race_won());
    for (int t = 0; t < 2 * MazeHost::kRaceStartTicks; ++t) host.step({{1, mid, false}});
    CHECK(host.race_stone() < 0);  // step off the middle first
    CHECK(start() >= 0);
    uint32_t raced = 0;
    for (int i = 0; i < MazeHost::kStones; ++i) {
        const int lit = host.race_stone();
        CHECK(lit >= 0 && lit != 4);
        raced = host.step({{1, host.stone_pos(lit), false}}).raced;
        CHECK(host.race_stone() != lit);
    }
    CHECK_EQ(raced, 1u);
    CHECK(host.race_won());
    CHECK_EQ(host.deeds(1), 1);
    CHECK(start() < 0);  // once a visit
}

TEST(maze_a_gift_of_blood_costs_health_and_is_carried) {
    MazeRig r;
    Sim& sim = r.sim();
    const MazeHost& host = *r.server->maze_for_tests();
    r.walk_in();
    const int before = sim.heroes().begin()->second.hp;
    CHECK(sim.teleport_hero(r.hero(), host.blood_pos()));
    for (int i = 0; i < 60 && host.blood_given() == 0; ++i) r.run(3);
    CHECK_EQ(host.blood_given(), 1);
    const GameServerConfig c;
    CHECK_EQ(r.server->maze_haul(r.hero()).drachma, c.maze_blood_drachma);
    CHECK(sim.heroes().begin()->second.hp < before);
}

// The stones allow for a slow start: over many buildings, one who sets off half a second late wins, and one who takes a
// second and a half does not.
TEST(maze_hermes_race_forgives_half_a_second_and_not_one_and_a_half) {
    const auto wins = [](float late_s) {
        int won = 0;
        for (uint64_t seed = 1; seed <= 40; ++seed) {
            MazeHost host(seed, 0);
            host.set_minotaur_alive(false);
            const Vec2 shift{kMazeWorldX, 0};
            HeroBody body;
            body.pos = host.race_pos() - shift;
            for (int t = 0; t < MazeHost::kRaceStartTicks; ++t) host.step({{1, body.pos + shift, false}});
            int lit = -1;
            float since = 0;
            for (int tick = 0; host.race_stone() >= 0; ++tick, since += 1.0f / 60.0f) {
                if (lit != host.race_stone()) lit = host.race_stone(), since = 0;
                const Vec2 goal = host.stone_pos(lit) - shift;
                Vec2 next = goal;
                for (const Vec2& at : host.map()->find_path(body.pos, goal, 0.5f))
                    if (distance(at, body.pos) > 0.8f) {
                        next = at;
                        break;
                    }
                HeroInput in;
                if (since >= late_s) {
                    const float turns = std::atan2(next.y - body.pos.y, next.x - body.pos.x) / 6.2831853f;
                    in.yaw = uint16_t(int32_t(turns * 65536.0f) & 0xFFFF);
                    in.move_y = 127;
                }
                hero_step(*host.map(), body, in, 1.0f / 60.0f);
                if (tick % 3 == 2) host.step({{1, body.pos + shift, false}});  // the host runs at 20 Hz
            }
            won += host.race_won();
        }
        return won;
    };
    CHECK_EQ(wins(0.5f), 40);
    CHECK(wins(1.5f) < 4);
}
