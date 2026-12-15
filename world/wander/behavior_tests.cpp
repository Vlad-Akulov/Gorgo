#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>

#include "behavior.h"

using namespace gorgo::wander;
namespace fs = std::filesystem;

static int g_fail = 0;
#define CHECK(...)                                                                \
    do {                                                                          \
        if (!(__VA_ARGS__)) {                                                     \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #__VA_ARGS__);    \
            ++g_fail;                                                             \
        }                                                                         \
    } while (0)

static const std::string kRoot = GORGO_REPO_ROOT;
static const std::string kBehaviorDir = kRoot + "/assets/behavior";
static const std::string kMap = kRoot + "/maps/crete_proto/map.json";
static const std::string kTroyMap = kRoot + "/maps/troy_proto/map.json";

static std::map<std::string, MonsterBehavior> load_real() {
    std::map<std::string, MonsterBehavior> b;
    std::string err;
    bool ok = load_behavior_dir(kBehaviorDir, b, &err);
    if (!ok) std::printf("load error: %s\n", err.c_str());
    CHECK(ok);
    return b;
}

static void write(const fs::path& p, const std::string& s) {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << s;
}

static const char* kGood = R"({"m1":{"tier":"minor","gait":"biped",
 "habitat":{"terrain":["plain"],"regions":["wild_"],"water":"none","nocturnal":false},
 "group":{"min":1,"max":2,"flock":false},
 "speed_mps":{"patrol":1.5,"chase":5,"return":3},
 "aggro":{"aggro_m":20,"leash_m":35,"tether_m":50,"reaggro_m":12,"melee_m":2.5},
 "pause_s":[1,2],"attack":{"kind":"melee","range_m":2,"windup_s":0.8,"cooldown_s":3,"damage":40},
 "health":1000,"notes":"x"}})";

static std::string with(const std::string& from, const std::string& to) {
    std::string s = kGood;
    size_t p = s.find(from);
    if (p == std::string::npos) std::printf("test bug: %s\n", from.c_str());
    s.replace(p, from.size(), to);
    return s;
}

static bool load_text(const std::string& text, std::string* err, const char* sub = "t") {
    fs::path d = fs::temp_directory_path() / (std::string("gorgo_beh_") + sub);
    fs::remove_all(d);
    write(d / "monsters_a.json", text);
    std::map<std::string, MonsterBehavior> b;
    bool ok = load_behavior_dir(d.string(), b, err);
    fs::remove_all(d);
    return ok;
}

static void test_rounding() {
    CHECK(*to_hundredths(1.5) == 150);
    CHECK(*to_hundredths(2676.9) == 267690);
    CHECK(*to_hundredths(0.005) == 1);    // half away from zero
    CHECK(*to_hundredths(-0.005) == -1);
    CHECK(*to_hundredths(2.5e-3) == 0);
    CHECK(!to_hundredths(1e300));
    CHECK(!to_hundredths(std::nan("")));
}

static void test_load_real() {
    auto b = load_real();
    CHECK(b.size() >= 70);
    for (auto& kv : b) {
        const MonsterBehavior& m = kv.second;
        CHECK(m.name == kv.first);
        CHECK(m.anchored == (m.patrol_cmps == 0));
        CHECK(m.health > 0);
        CHECK(m.aggro.snap_radius_cm == 100);
    }
    CHECK(b.at("talos").patrol_cmps == 100);
    CHECK(b.at("talos").pause_min_cs == 800);
    CHECK(b.at("cretan_bull").aggro.aggro_radius_cm == 2500);
    CHECK(b.at("cretan_bull").attack.kind == AttackKind::kCharge);
    CHECK(b.at("scylla").anchored);
    CHECK(b.at("minotaur").tier == Tier::kLegend);
    CHECK(b.at("harpy").gait == Gait::kWinged);
}

static void test_plan_real() {
    auto b = load_real();
    SpawnPlan plan;
    std::string err;
    bool ok = plan_spawns(kMap, b, 42, plan, &err);
    if (!ok) std::printf("plan error: %s\n", err.c_str());
    CHECK(ok);

    std::set<std::string> routed;
    for (auto& s : plan.spawns) {
        routed.insert(s.map_id);
        CHECK(s.route.has_value());
        CHECK(s.route->speed_cmps() == s.behavior.patrol_cmps);
        CHECK(s.route->tick_hz() == 20);
        CHECK(valid(s.aggro, *s.route));
        CHECK(s.start_index < s.route->waypoint_count());
        CHECK(s.start_index == s.route->start_index(s.seed));
        CHECK(s.agent_id != 0);
        CHECK(!s.behavior.anchored);
    }
    CHECK(routed.count("talos") && routed.count("cretan_bull"));
    for (auto& s : plan.spawns)
        if (s.map_id == "talos") {
            CHECK(s.route->waypoint_count() == 16);
            CHECK(s.route_cfg.points[0] == (Point{267690, 114760}));
            CHECK(s.route_cfg.pause_ticks == 160);  // 8 s * 20 Hz
            CHECK(s.route_cfg.speed_cmps == 100);
        } else if (s.map_id == "cretan_bull") {
            CHECK(s.route_cfg.speed_cmps == 200);
            CHECK(s.route_cfg.pause_ticks == 100);
        }

    std::set<std::string> zones;
    for (auto& z : plan.zones) {
        zones.insert(z.map_id);
        CHECK(z.behavior.anchored && z.radius_cm == z.behavior.aggro.aggro_radius_cm && z.radius_cm > 0);
    }
    CHECK(zones.count("scylla") && zones.count("charybdis"));
    CHECK(zones.count("harpies_nw") && zones.count("harpies_se"));  // species harpy_flock -> harpy_flock_roost
    CHECK(plan.labyrinth.size() == 1 && plan.labyrinth[0].map_id == "minotaur" && plan.labyrinth[0].labyrinth);
    CHECK(plan.labyrinth[0].pos == (Point{156000, 100000}));
    CHECK(plan.lairs.empty());
    CHECK(plan.spawns.size() == 2 && plan.zones.size() == 6);

    // Determinism and seed sensitivity.
    SpawnPlan again, other;
    CHECK(plan_spawns(kMap, b, 42, again, &err));
    CHECK(again.spawns.size() == plan.spawns.size());
    for (size_t i = 0; i < plan.spawns.size(); ++i) {
        CHECK(again.spawns[i].seed == plan.spawns[i].seed);
        CHECK(again.spawns[i].start_index == plan.spawns[i].start_index);
        CHECK(again.spawns[i].route_cfg.points == plan.spawns[i].route_cfg.points);
    }
    bool differs = false;
    for (uint64_t sd = 43; sd < 53 && !differs; ++sd) {
        CHECK(plan_spawns(kMap, b, sd, other, &err));
        for (size_t i = 0; i < plan.spawns.size(); ++i)
            if (other.spawns[i].seed != plan.spawns[i].seed || other.spawns[i].start_index != plan.spawns[i].start_index)
                differs = true;
    }
    CHECK(differs);
    // Distinct monsters get distinct seeds.
    if (plan.spawns.size() > 1) CHECK(plan.spawns[0].seed != plan.spawns[1].seed);
}

static void test_plan_troy() {
    auto b = load_real();
    SpawnPlan plan;
    std::string err;
    bool ok = plan_spawns(kTroyMap, b, 42, plan, &err);
    if (!ok) std::printf("troy plan error: %s\n", err.c_str());
    CHECK(ok);
    std::set<std::string> routed, zones, lairs;
    for (auto& s : plan.spawns) routed.insert(s.map_id);
    for (auto& z : plan.zones) zones.insert(z.map_id);
    for (auto& l : plan.lairs) lairs.insert(l.map_id);
    CHECK(routed == (std::set<std::string>{"wolves_ida", "harpies_ida"}));
    CHECK(zones == (std::set<std::string>{"xanthus", "harpies_cliff"}));
    CHECK(lairs == (std::set<std::string>{"chimaera", "porkes", "ketos", "crabs_marsh"}));
    CHECK(plan.labyrinth.empty());
    for (auto& s : plan.spawns) {
        CHECK(valid(s.aggro, *s.route));
        CHECK(s.route_cfg.points.size() == 6);
    }
    for (auto& l : plan.lairs) {
        CHECK(!l.behavior.anchored);
        CHECK(l.wander_radius_cm == l.behavior.aggro.tether_radius_cm && l.wander_radius_cm > 0);
        CHECK(l.seed != 0);
        if (l.map_id == "chimaera") {
            CHECK(l.behavior_name == "chimera" && l.pos == (Point{280800, 109600}) && l.wander_radius_cm == 6500);
        } else if (l.map_id == "porkes" || l.map_id == "ketos") {
            CHECK(l.behavior_name == "cetus_sea_beast" && l.layer == "sea" && l.wander_radius_cm == 21000);
        } else if (l.map_id == "crabs_marsh") {
            CHECK(l.behavior_name == "giant_crab_karkinos" && l.wander_radius_cm == 5100);
        }
    }
    CHECK(plan.lairs.size() == 4);
    for (auto& l : plan.lairs) CHECK(l.agent_id != 0);
    CHECK(plan.lairs[0].seed != plan.lairs[1].seed);
}

static void test_load_errors() {
    std::map<std::string, MonsterBehavior> b;
    std::string err;
    CHECK(!load_behavior_dir("/nonexistent/dir/xyz", b, &err) && !err.empty());
    CHECK(!load_behavior_dir("/nonexistent/dir/xyz", b, nullptr));

    fs::path empty = fs::temp_directory_path() / "gorgo_beh_empty";
    fs::remove_all(empty);
    fs::create_directories(empty);
    err.clear();
    CHECK(!load_behavior_dir(empty.string(), b, &err) && !err.empty());
    fs::remove_all(empty);

    CHECK(load_text(kGood, &err));
    const char* bad_json[] = {"", "{", "{\"a\":}", "{\"a\":1,}", "[1,2,]", "{} x", "{\"a\":01}", "{\"a\":\"\\q\"}",
                              "{\"a\":1,\"a\":2}", "nul", "{\"a\":\"\\ud800\"}", "{\"a\":1e}", "{\"a\":\"\n\"}"};
    for (const char* t : bad_json) {
        err.clear();
        CHECK(!load_text(t, &err));
        CHECK(!err.empty());
    }
    // Depth limit.
    std::string deep(200, '['), deepc(200, ']');
    err.clear();
    CHECK(!load_text("{\"a\":" + deep + deepc + "}", &err) && err.find("deep") != std::string::npos);

    // Semantic errors.
    struct Case { const char* from; const char* to; };
    const Case cases[] = {
        {"\"minor\"", "\"epic\""},
        {"\"biped\"", "\"flying\""},
        {"\"patrol\":1.5", "\"patrol\":\"fast\""},
        {"\"chase\":5", "\"chase\":0"},
        {"\"return\":3", "\"return\":1"},               // return <= patrol
        {"\"leash_m\":35", "\"leash_m\":20"},           // leash <= aggro
        {"\"melee_m\":2.5", "\"melee_m\":25"},          // melee >= aggro
        {"\"reaggro_m\":12", "\"reaggro_m\":21"},
        {"\"aggro_m\":20", "\"aggro_m\":0"},
        {"\"patrol\":1.5", "\"patrol\":-1"},
        {"\"patrol\":1.5", "\"patrol\":2000"},          // > kMaxSpeedCmps
        {"\"min\":1,\"max\":2", "\"min\":3,\"max\":2"},
        {"\"pause_s\":[1,2]", "\"pause_s\":[2,1]"},
        {"\"pause_s\":[1,2]", "\"pause_s\":[1]"},
        {"\"kind\":\"melee\"", "\"kind\":\"laser\""},
        {"\"damage\":40", "\"damage\":0"},
        {"\"health\":1000", "\"health\":0"},
        {"\"health\":1000", "\"health\":1.5"},
        {"\"nocturnal\":false", "\"nocturnal\":1"},
        {"\"terrain\":[\"plain\"]", "\"terrain\":[]"},
        {"\"water\":\"none\"", "\"water\":\"lava\""},
        {"\"aggro_m\":20", "\"aggro_m\":1e300"},
    };
    for (auto& c : cases) {
        err.clear();
        bool ok = load_text(with(c.from, c.to), &err);
        if (ok) std::printf("expected failure: %s -> %s\n", c.from, c.to);
        CHECK(!ok);
        CHECK(err.find("m1") != std::string::npos);
    }
    // Missing field.
    err.clear();
    CHECK(!load_text(with("\"health\":1000,", ""), &err));

    // Duplicate across files.
    fs::path d = fs::temp_directory_path() / "gorgo_beh_dup";
    fs::remove_all(d);
    write(d / "monsters_a.json", kGood);
    write(d / "monsters_b.json", kGood);
    write(d / "other.json", "garbage");  // ignored: wrong prefix
    err.clear();
    CHECK(!load_behavior_dir(d.string(), b, &err) && err.find("duplicate") != std::string::npos);
    fs::remove_all(d);
}

static void test_plan_errors() {
    auto real = load_real();
    SpawnPlan plan;
    std::string err;
    CHECK(!plan_spawns("/nonexistent/map.json", real, 1, plan, &err) && !err.empty());
    CHECK(!plan_spawns("/nonexistent/map.json", real, 1, plan, nullptr));

    fs::path d = fs::temp_directory_path() / "gorgo_beh_map";
    fs::remove_all(d);
    auto run = [&](const std::string& mapjson) {
        write(d / "map.json", mapjson);
        err.clear();
        return plan_spawns((d / "map.json").string(), real, 1, plan, &err);
    };
    auto mon = [](const std::string& body) { return "{\"monsters\":[{" + body + "}]}"; };
    CHECK(!run("{") && !err.empty());
    CHECK(!run("{\"monsters\":3}"));
    CHECK(!run("{\"monsters\":[1]}"));
    CHECK(!run(mon("\"id\":\"x\"")));
    // Missing / unknown / non-string behavior: error naming the monster id and behavior.
    CHECK(!run(mon("\"id\":\"zz\",\"species\":\"talos\",\"position\":[1,2]")) && err.find("zz") != std::string::npos &&
          err.find("behavior") != std::string::npos);
    CHECK(!run(mon("\"id\":\"zz\",\"species\":\"talos\",\"behavior\":\"nope\",\"route\":[[0,0],[10,0]]")) &&
          err.find("zz") != std::string::npos && err.find("'nope'") != std::string::npos);
    CHECK(!run(mon("\"id\":\"zz\",\"species\":\"talos\",\"behavior\":7,\"position\":[1,2]")));
    // The species is not used as a fallback.
    CHECK(!run(mon("\"id\":\"talos\",\"species\":\"talos\",\"behavior\":\"harpy_flock\",\"position\":[1,2]")));
    // Position-only mobile monster -> lair; no position -> error.
    CHECK(run(mon("\"id\":\"c\",\"species\":\"x\",\"behavior\":\"talos\",\"position\":[1,2]")) &&
          plan.lairs.size() == 1 && plan.spawns.empty() && plan.zones.empty() &&
          plan.lairs[0].wander_radius_cm == plan.lairs[0].behavior.aggro.tether_radius_cm && plan.lairs[0].pos == (Point{100, 200}));
    CHECK(!run(mon("\"id\":\"c\",\"species\":\"x\",\"behavior\":\"talos\"")));
    // Zero-length segment.
    CHECK(!run(mon("\"id\":\"talos\",\"species\":\"talos\",\"behavior\":\"talos\",\"route\":[[0,0],[0,0]]")) && err.find("zero-length") != std::string::npos);
    // Too few points.
    CHECK(!run(mon("\"id\":\"talos\",\"species\":\"talos\",\"behavior\":\"talos\",\"route\":[[0,0]]")));
    // Out of range coordinate.
    CHECK(!run(mon("\"id\":\"talos\",\"species\":\"talos\",\"behavior\":\"talos\",\"route\":[[0,0],[1e9,0]]")));
    // Bad waypoint.
    CHECK(!run(mon("\"id\":\"talos\",\"species\":\"talos\",\"behavior\":\"talos\",\"route\":[[0,0],[1]]")));
    // Anchored behaviour with a route; roaming behaviour without one; open route.
    CHECK(!run(mon("\"id\":\"s\",\"species\":\"scylla\",\"behavior\":\"scylla\",\"route\":[[0,0],[10,0]]")));
    CHECK(run(mon("\"id\":\"t\",\"species\":\"talos\",\"behavior\":\"talos\",\"position\":[1,2]")) && plan.lairs.size() == 1);
    CHECK(!run(mon("\"id\":\"t\",\"species\":\"talos\",\"behavior\":\"talos\",\"route\":[[0,0],[10,0]],\"route_closed\":false")));
    // Explicit and invalid start_index.
    CHECK(run(mon("\"id\":\"t\",\"species\":\"talos\",\"behavior\":\"talos\",\"route\":[[0,0],[10,0],[10,10]],\"start_index\":2")));
    CHECK(plan.spawns.size() == 1 && plan.spawns[0].start_index == 2 && plan.spawns[0].route->start_index(plan.spawns[0].seed) == 2);
    CHECK(!run(mon("\"id\":\"t\",\"species\":\"talos\",\"behavior\":\"talos\",\"route\":[[0,0],[10,0]],\"start_index\":5")));
    // Labyrinth without position.
    CHECK(!run(mon("\"id\":\"minotaur\",\"species\":\"minotaur\",\"behavior\":\"minotaur\",\"layer\":\"labyrinth\"")));
    fs::remove_all(d);
}

int main() {
    test_rounding();
    test_load_real();
    test_plan_real();
    test_plan_troy();
    test_load_errors();
    test_plan_errors();
    if (g_fail) { std::printf("%d check(s) FAILED\n", g_fail); return 1; }
    std::printf("behavior_tests: all passed\n");
    return 0;
}
