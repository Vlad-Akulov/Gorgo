// The infiltrator seat: a frail Sparta-faction hero with a Veil, a decoy and sabotage (docs/prototype.md).
#include <cstdio>
#include <memory>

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

struct Rig {
    Sim sim;
    uint8_t sp = 0, th = 0, od = 0;
    explicit Rig(SimConfig c = SimConfig{}) : sim(arena(), c) {
        sp = sim.add_player(Faction::Sparta, "s", false);
        th = sim.add_player(Faction::Thebes, "t", false);
        od = sim.add_player(Faction::Odysseus, "o", true);
        sim.begin_match();
    }
    void run(int ticks) { for (int i = 0; i < ticks; ++i) sim.tick(); }
    void hold(uint8_t buttons, int ticks) {
        for (int i = 0; i < ticks; ++i) {
            HeroInput in;
            in.seq = ++seq;
            in.buttons = buttons;
            sim.set_hero_input(od, in);
            sim.tick();
        }
    }
    uint32_t seq = 0;
    const Hero* hero() {
        const auto it = sim.heroes().find(sim.player(od)->hero);
        return it == sim.heroes().end() ? nullptr : &it->second;
    }
};

}  // namespace

TEST(infiltrator_has_no_hero_until_a_human_sits_and_is_frail) {
    Rig r;
    CHECK(r.sim.is_infiltrator(r.od));
    CHECK(r.sim.player(r.od)->faction == Faction::Sparta);
    CHECK(r.hero() == nullptr);
    r.sim.set_bot(r.od, false);
    CHECK(r.hero() != nullptr);
    CHECK(r.hero()->hp == r.sim.hero_max_hp(r.od));
    CHECK(r.sim.hero_max_hp(r.od) < r.sim.hero_max_hp(r.sp) / 2 + 1);
    r.sim.set_bot(r.od, true);
    CHECK(r.hero() == nullptr);
}

TEST(infiltrator_veil_hides_him_leaves_a_ghost_and_rests) {
    Rig r;
    r.sim.set_bot(r.od, false);
    const Vec2 far = r.hero()->pos + Vec2{20, 0};
    r.hold(kBtnCry, 2);
    CHECK(r.hero()->veil_left > 0);
    CHECK(r.sim.decoys().size() == 1);
    CHECK(r.sim.hidden_from(*r.hero(), far));
    CHECK(!r.sim.hidden_from(*r.hero(), r.hero()->pos + Vec2{2, 0}));
    CHECK(r.sim.effective_speed_pct(r.hero()->id) == 50);
    const uint32_t ghost = r.sim.decoys()[0].id;
    r.hold(kBtnCry, 30);  // the Veil is resting: no second ghost
    CHECK(r.sim.decoys().size() == 1 && r.sim.decoys()[0].id == ghost);
    r.hold(0, int(6 * r.sim.config().tick_hz));  // the Veil and the ghost fade
    CHECK(r.hero()->veil_left <= 0);
    CHECK(r.sim.decoys().empty());
}

TEST(infiltrator_is_pinned_by_several_units) {
    Rig r;
    r.sim.set_bot(r.od, false);
    const uint32_t id = r.hero()->id;
    CHECK(r.sim.effective_speed_pct(id) == 100);
    const Vec2 at = r.hero()->pos;
    r.sim.spawn_unit_for_tests(r.th, UnitKind::Runner, at + Vec2{1.5f, 0});
    CHECK(r.sim.effective_speed_pct(id) == 75);
    r.sim.spawn_unit_for_tests(r.th, UnitKind::Runner, at + Vec2{-1.5f, 0});
    r.sim.spawn_unit_for_tests(r.th, UnitKind::Runner, at + Vec2{0, 1.5f});
    CHECK(r.sim.effective_speed_pct(id) == 25);
}

TEST(infiltrator_sabotage_hurts_a_theban_building_and_pays_sparta) {
    SimConfig c;
    c.infil.hp_pct = 100000;  // the village towers would kill a real infiltrator before the 3 s are up
    Rig r(c);
    r.sim.set_bot(r.od, false);
    uint32_t bid = 0;
    Vec2 at;
    int hp0 = 0;
    for (const auto& [id, b] : r.sim.buildings())
        if (b.faction == Faction::Thebes && b.kind == BuildingKind::ToothField) { bid = id, at = b.pos, hp0 = b.hp; break; }
    CHECK(bid != 0);
    auto hp_now = [&]() {
        const auto it = r.sim.buildings().find(bid);
        return it == r.sim.buildings().end() ? 0 : it->second.hp;  // destroyed buildings leave the map
    };
    const int kleos0 = r.sim.kleos(Faction::Sparta);
    r.hold(0, 1);
    CHECK(r.sim.teleport_hero(r.hero()->id, at + Vec2{1.0f, 0}));
    r.hold(kBtnUse, int(2.0 * r.sim.config().tick_hz));  // not long enough yet
    CHECK(hp_now() == hp0);
    r.hold(kBtnUse, int(1.5 * r.sim.config().tick_hz));
    CHECK(hp_now() == std::max(0, hp0 - r.sim.config().infil.heist_damage));
    CHECK(r.sim.kleos(Faction::Sparta) >= kleos0 + r.sim.config().infil.heist_kleos);
}

TEST(infiltrator_under_the_veil_is_ignored_by_towers_and_units) {
    Rig r;
    r.sim.set_bot(r.od, false);
    uint32_t bid = 0;
    Vec2 at;
    for (const auto& [id, b] : r.sim.buildings())
        if (b.faction == Faction::Thebes && b.kind == BuildingKind::Tower) { bid = id, at = b.pos; break; }
    CHECK(bid != 0);
    r.hold(0, 1);
    CHECK(r.sim.teleport_hero(r.hero()->id, at + Vec2{15.0f, 0}));  // well inside tower range, beyond the 4 m reveal
    r.hold(kBtnCry, 1);
    const int hp = r.hero()->hp;
    r.hold(0, int(2.0 * r.sim.config().tick_hz));
    CHECK(r.hero()->alive && r.hero()->hp == hp);
}
