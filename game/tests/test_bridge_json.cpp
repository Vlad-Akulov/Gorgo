#include <cmath>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>

#include "bridge_json.h"
#include "gorgo/game/messages.h"
#include "test.h"

using namespace gorgo::game;
using namespace gorgo::game::bridge;

TEST(bridge_world_json_is_valid_json_with_the_right_numbers) {
    WorldView w;
    w.tick = 77;
    UnitState u;
    u.x_cm = 12345, u.y_cm = -50, u.hp = 30, u.heading = 64, u.kind = 1, u.owner = 1;
    w.units.push_back({9, u});
    HeroState h;
    h.x_cm = 100, h.y_cm = 200, h.z_cm = 50, h.yaw = 16384, h.hp = 100, h.cooldown = 255, h.vx_cms = -300;
    w.heroes.push_back({3, h});
    BuildingState b;
    b.kind = 2, b.queued = 4;
    w.buildings.push_back({5, b});
    w.nodes.push_back({6, NodeState{1000, 2000}});
    PlayerState p;
    p.bronze = 80, p.kleos = 12;
    p.reserved[2] = 41, p.reserved[3] = 80;  // pop, pop_cap
    w.me = p;
    MatchState m;
    m.sparta_kleos = 7, m.seconds_left = 540, m.kleos_goal = 150;
    w.match = m;

    std::string err;
    auto j = Json::parse(world_json(w), &err);
    CHECK(j.has_value());
    CHECK(*j->find("t")->as_string() == "world");
    CHECK_EQ(j->find("tick")->as_int().value(), 77);
    CHECK_EQ(j->find("me")->find("bronze")->as_int().value(), 80);
    CHECK_EQ(j->find("me")->find("pop")->as_int().value(), 41);
    CHECK_EQ(j->find("me")->find("pop_cap")->as_int().value(), 80);
    CHECK_EQ(j->find("match")->find("left")->as_int().value(), 540);
    const auto& unit = (*j->find("units")->as_array())[0].as_array();
    CHECK(unit && unit->size() == 12);
    CHECK_EQ((*unit)[0].as_int().value(), 9);
    CHECK(std::fabs(*(*unit)[1].as_number() - 123.45) < 1e-6);
    CHECK(std::fabs(*(*unit)[2].as_number() + 0.5) < 1e-6);
    CHECK(std::fabs(*(*unit)[4].as_number() - 1.5708) < 1e-3);  // 64/256 of a turn
    const auto& hero = (*j->find("heroes")->as_array())[0].as_array();
    CHECK(hero && hero->size() == 13);
    CHECK(std::fabs(*(*hero)[4].as_number() - 1.5708) < 1e-3);  // 16384/65536 of a turn
    CHECK_EQ((*hero)[8].as_int().value(), 255);
    CHECK(std::fabs(*(*hero)[10].as_number() + 3.0) < 1e-6);
    CHECK_EQ((*(*j->find("buildings")->as_array())[0].as_array())[9].as_int().value(), 4);
    CHECK_EQ((*j->find("nodes")->as_array())[0].as_array()->size(), size_t(7));
    for (Faction f : {Faction::Thebes, Faction::Merchants}) {  // both halves of the sacred fire see it burn
        WorldView fw;
        PlayerState fp;
        fp.faction = uint8_t(f);
        fp.takes[0] = 90, fp.takes[3] = 12;
        fw.me = fp;
        auto fj = Json::parse(world_json(fw), &err);
        CHECK_EQ(fj->find("me")->find("fire_left")->as_int().value(), 90);
        CHECK_EQ(fj->find("me")->find("fire_due")->as_int().value(), 12);
        CHECK_EQ(fj->find("me")->find("fire_road")->as_int().value(), 0);
    }
    // an empty world is still valid
    CHECK(Json::parse(world_json(WorldView{})).has_value());
}

TEST(bridge_other_messages_are_valid_json) {
    Welcome w;
    w.map = "pro\"to\\0";
    w.player = 1;
    auto j = Json::parse(welcome_json(w));
    CHECK(j && *j->find("map")->as_string() == "pro\"to\\0");

    Event e;
    e.type = Event::Type::StandardPlanted, e.a = 4, e.pos = {1.5f, 2.5f}, e.dir = {0, 1}, e.value = -3;
    auto ev = Json::parse(events_json({e, e}));
    CHECK(ev && ev->find("list")->as_array()->size() == 2);
    CHECK(*(*ev->find("list")->as_array())[0].find("type")->as_string() == "standard_planted");
    CHECK_EQ((*ev->find("list")->as_array())[0].find("value")->as_int().value(), -3);

    CHECK(*Json::parse(cmd_result_json(CommandResult::CannotAfford))->find("result")->as_string() == "cannot_afford");
    auto st = Json::parse(status_json(false, DenyReason::SeatTaken));
    CHECK(st && st->find("connected")->as_bool() == false && *st->find("denied")->as_string() == "seat_taken");
    CHECK(Json::parse(status_json(true, std::nullopt))->find("denied")->is_null());
    auto rows = Json::parse(seats_json({{Faction::Sparta, SeatState::Player}, {Faction::Athens, SeatState::Bot}}));
    CHECK(rows && *rows->find("seats")->find("1")->as_string() == "player" && *rows->find("seats")->find("8")->as_string() == "bot");
    auto old = Json::parse(status_json(false, DenyReason::SeatHeld, LinkProblem::WrongVersion));
    CHECK(old && *old->find("denied")->as_string() == "seat_held" && *old->find("problem")->as_string() == "wrong_version");
}

TEST(bridge_parses_input_and_commands_strictly) {
    auto in = parse_input(*Json::parse(R"({"t":"input","mx":-127,"my":127,"yaw":65535,"pitch":-32767,"b":9})"));
    CHECK(in && in->move_x == -127 && in->move_y == 127 && in->yaw == 65535 && in->pitch == -32767 && in->buttons == 9);
    CHECK(!parse_input(*Json::parse(R"({"mx":128,"my":0,"yaw":0,"pitch":0,"b":0})")));
    CHECK(!parse_input(*Json::parse(R"({"mx":0,"my":0,"yaw":65536,"pitch":0,"b":0})")));
    CHECK(!parse_input(*Json::parse(R"({"mx":0.5,"my":0,"yaw":0,"pitch":0,"b":0})")));
    CHECK(!parse_input(*Json::parse(R"({"mx":0})")));

    auto c = parse_command(*Json::parse(R"({"t":"cmd","type":"attack_move","units":[4,5],"x":10.5,"y":20})"));
    CHECK(c && c->type == Command::Type::AttackMove && c->units.size() == 2 && c->target.x == 10.5f);
    auto s = parse_command(*Json::parse(R"({"type":"sow","building":7,"kind":3})"));
    CHECK(s && s->type == Command::Type::Sow && s->building == 7 && s->kind == UnitKind::Brute);
    CHECK(parse_command(*Json::parse(R"({"type":"stop","units":[1]})")).has_value());
    CHECK(!parse_command(*Json::parse(R"({"type":"move","units":[],"x":1,"y":1})")));
    CHECK(!parse_command(*Json::parse(R"({"type":"move","units":["a"],"x":1,"y":1})")));
    CHECK(!parse_command(*Json::parse(R"({"type":"move","units":[1],"x":1})")));
    CHECK(!parse_command(*Json::parse(R"({"type":"fly","units":[1]})")));
    std::string many = R"({"type":"stop","units":[)";
    for (int i = 1; i <= 65; ++i) many += (i > 1 ? "," : "") + std::to_string(i);
    many += "]}";
    CHECK(!parse_command(*Json::parse(many)));
}

TEST(bridge_world_json_carries_the_predicted_hero) {
    PredictedHero p;
    p.bash_cd = 2.5f, p.dashing = true;
    p.pos = {12.5f, 34.25f};
    p.z = 1.5f;
    p.seq = 77;
    p.correction_m = 0.01f;
    std::string err;
    auto j = Json::parse(world_json(WorldView{}, p), &err);
    CHECK(j.has_value());
    const Json* local = j->find("local");
    CHECK(local != nullptr);
    CHECK(std::fabs(local->find("x")->as_number().value() - 12.5) < 0.001);
    CHECK_EQ(local->find("seq")->as_int().value(), 77);
    CHECK(local->find("alive")->as_bool().value());
    CHECK(Json::parse(world_json(WorldView{}))->find("local") == nullptr);  // absent without prediction
}

TEST(bridge_parses_a_build_command) {
    auto j = gorgo::game::Json::parse(R"({"t":"cmd","type":"build","x":120.5,"y":60})");
    CHECK(j.has_value());
    auto c = gorgo::game::bridge::parse_command(*j);
    CHECK(c && c->type == gorgo::game::Command::Type::Build);
    CHECK(c && std::fabs(c->target.x - 120.5f) < 0.01f);
    auto bad = gorgo::game::Json::parse(R"({"t":"cmd","type":"build","x":-5,"y":1})");
    CHECK(!gorgo::game::bridge::parse_command(*bad).has_value());
}

TEST(bridge_world_json_puts_the_shop_prices_in_the_shop) {
    WorldView w;
    w.shop = NodeState{};
    NodeState pr;
    pr.owner = kObjPrices;
    pr.x_cm = 160 | 100 << 16, pr.y_cm = 70 | 2 << 16;
    w.objectives.push_back({5, pr});
    std::string err;
    auto j = Json::parse(world_json(w), &err);
    CHECK(j.has_value());
    CHECK(world_json(w).find("\"markup\":[160,100,70],\"withheld\":2") != std::string::npos);
    CHECK(world_json(w).find("\"objectives\":[]") != std::string::npos);
}

TEST(bridge_parses_the_shift_order_that_sets_a_routes_other_end) {
    for (const auto& [text, then] : {std::pair{R"({"t":"cmd","type":"move","units":[4],"x":1,"y":2})", 0u},
                                     std::pair{R"({"t":"cmd","type":"move","units":[4],"x":1,"y":2,"then":1})", 1u}}) {
        auto j = gorgo::game::Json::parse(text);
        CHECK(j.has_value());
        auto c = gorgo::game::bridge::parse_command(*j);
        CHECK(c && c->type == gorgo::game::Command::Type::Move);
        CHECK(c && c->building == then);
    }
}

// The client smooths what moves between snapshots, and slides what is thrown. It once knew nothing of the monsters,
// which popped across the ground whenever a shot moved them. So client/scripts/interp.gd must say, for every list the
// bridge sends and every kind of objective, whether it moves or stands.
TEST(bridge_every_position_is_named_in_the_client_smoothing) {
    const std::string root = std::string(GORGO_MAPS_DIR) + "/..";
    const auto read = [&](const char* file) {
        std::ifstream in(root + file);
        std::stringstream all;
        all << in.rdbuf();
        return all.str();
    };
    const std::string interp = read("/client/scripts/interp.gd"), schema = read("/game/include/gorgo/game/schema.h");
    CHECK(!interp.empty());
    CHECK(!schema.empty());

    const std::string world = world_json(WorldView{});
    const std::regex list("\"(\\w+)\":\\[");
    int lists = 0;
    for (std::sregex_iterator it(world.begin(), world.end(), list), end; it != end; ++it, ++lists)
        if (interp.find("\"" + (*it)[1].str() + "\"") == std::string::npos) gorgo::test::fail(__FILE__, __LINE__, "interp.gd does not name the list " + (*it)[1].str());
    CHECK(lists >= 8);

    std::set<int> named;
    for (const char* which : {"const MOVING_KINDS := [", "const STILL_KINDS := ["}) {
        const size_t at = interp.find(which);
        CHECK(at != std::string::npos);
        std::stringstream in(interp.substr(at + std::string(which).size(), interp.find(']', at + std::string(which).size()) - at - std::string(which).size()));
        for (std::string n; std::getline(in, n, ',');) named.insert(std::stoi(n));
    }
    const std::regex kind("(kObj\\w+) = (\\d+)");
    int kinds = 0;
    for (std::sregex_iterator it(schema.begin(), schema.end(), kind), end; it != end; ++it, ++kinds)
        if (!named.count(std::stoi((*it)[2].str()))) gorgo::test::fail(__FILE__, __LINE__, (*it)[1].str() + " is in neither MOVING_KINDS nor STILL_KINDS of interp.gd");
    CHECK(kinds >= 20);
}

// Every order a player can give must survive both hops: Godot's JSON through the bridge, and the bridge to the server.
// A limit too tight on either once dropped the Ballista without a word. The numbers (which unit, building, item,
// action) are swept over everything a byte holds: saying which of them mean something is the sim's job, not the wire's.
TEST(bridge_and_wire_carry_every_order_a_player_can_give) {
    std::set<Command::Type> seen;
    int sent = 0, lost = 0;
    std::string first_lost;
    const auto carry = [&](const std::string& json) {
        ++sent;
        const auto parsed = parse_command(*Json::parse(json));
        std::optional<Command> arrived;
        if (parsed) arrived = decode_command(encode_command(*parsed));
        const bool whole = arrived && arrived->type == parsed->type && arrived->kind == parsed->kind && arrived->building == parsed->building &&
                           arrived->units == parsed->units && std::fabs(arrived->target.x - parsed->target.x) < 0.02f &&
                           std::fabs(arrived->target.y - parsed->target.y) < 0.02f;
        if (whole) seen.insert(arrived->type);
        else if (lost++ == 0) first_lost = json;
    };
    std::string units = "[";
    for (int i = 1; i <= 64; ++i) units += (i > 1 ? "," : "") + std::to_string(1000 * i);
    units += "]";
    for (const char* type : {"move", "attack_move"}) {
        carry(std::string(R"({"type":")") + type + R"(","units":)" + units + R"(,"x":500.5,"y":499})");
        carry(std::string(R"({"type":")") + type + R"(","units":[3],"x":1,"y":2,"then":1})");
    }
    carry(R"({"type":"stop","units":)" + units + "}");
    carry(R"({"type":"hold","units":)" + units + "}");
    carry(R"({"type":"defend","units":[3],"x":500.5,"y":499})");
    carry(R"({"type":"disband","units":[3]})");
    carry(R"({"type":"escort","units":[3],"id":900000})");
    carry(R"({"type":"loot"})");
    carry(R"({"type":"rally","building":900000,"x":500.5,"y":499})");
    carry(R"({"type":"sell"})");
    carry(R"({"type":"sell","target":900000})");
    for (const int city : {2, 8}) {
        carry(R"({"type":"sell","pelts":)" + std::to_string(city) + "}");
        carry(R"({"type":"sell","adamant":)" + std::to_string(city) + "}");
    }
    for (int f = 1; f <= 8; ++f)
        for (int stance = 0; stance <= 2; ++stance) carry(R"({"type":"relation","faction":)" + std::to_string(f) + R"(,"stance":)" + std::to_string(stance) + "}");
    for (int n = 1; n <= 255; ++n) {
        const std::string v = std::to_string(n);
        carry(R"({"type":"sow","building":900000,"kind":)" + v + "}");       // every unit
        if (n >= 2) carry(R"({"type":"build","x":10,"y":20,"kind":)" + v + "}");  // every building, towers too
        carry(R"({"type":"buy","item":)" + v + "}");                          // upgrades, weapons, rerolls, where to respawn
        carry(R"({"type":"trade","act":)" + v + R"(,"a":19000,"b":140})");   // hiring and paying over blades, pacts, the counter
        carry(R"({"type":"power","id":)" + v + R"(,"x":10,"y":20})");         // powers, and taking or refusing a deal
    }
    // Paying a blade over names it by number where a position goes: the same number must come out, not one short of it.
    // (The wire holds positions to 20 000, far past the ids of one match.)
    int wrong_blade = 0;
    for (uint32_t id = 1; id <= 20000; ++id) {
        const auto parsed = parse_command(*Json::parse(R"({"type":"trade","act":35,"a":)" + std::to_string(id) + "}"));
        const auto arrived = parsed ? decode_command(encode_command(*parsed)) : std::nullopt;
        wrong_blade += !arrived || uint32_t(arrived->target.x) != id;
    }
    CHECK_EQ(wrong_blade, 0);
    if (lost) std::fprintf(stderr, "      %d of %d orders lost, the first: %s\n", lost, sent, first_lost.c_str());
    CHECK_EQ(lost, 0);
    // All sixteen kinds of order went through. A new one needs its line above: this fails until the list here grows too.
    CHECK_EQ(seen.size(), size_t(16));
    Command beyond;
    beyond.type = Command::Type(17);
    CHECK(!decode_command(encode_command(beyond)).has_value());
}

// The sim has its own gate on what may be raised: nothing a building makes may fall outside it.
TEST(bridge_no_building_raises_a_troop_the_sim_would_turn_away) {
    SimConfig c;
    c.economy.tiered = c.economy.scarce = true;
    auto map = GameMap::load_file(std::string(GORGO_TEST_DATA) + "/test_arena.json");
    CHECK(map.has_value());
    Sim sim(std::make_shared<const GameMap>(std::move(*map)), c);
    const uint8_t th = sim.add_player(Faction::Thebes, "t", false), at = sim.add_player(Faction::Athens, "a", false);
    for (const uint8_t owner : {th, at})
        for (int bk = 1; bk <= 255; ++bk)
            for (int k = 0; k <= 255; ++k) {
                Building b;
                b.owner = owner, b.kind = BuildingKind(bk);
                if (sim.can_make(b, UnitKind(k))) CHECK((k >= int(UnitKind::Runner) && k <= int(UnitKind::Ballista) && k != int(UnitKind::Guard)) || k == int(UnitKind::Priest));
            }
}
