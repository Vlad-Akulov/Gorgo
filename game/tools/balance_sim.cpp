// Plays many bot-vs-bot matches headless and prints what happened, so balance
// changes are judged on numbers instead of feel.
//
//   gorgo_balance [--map maps/proto0.json] [--matches 100] [--seconds 600] [--seed0 1]
//   gorgo_balance --rush [--skill 0.3..1] [--wave 8]     one Theban wave vs a hero
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <cstring>
#include <memory>
#include <string>

#include "gorgo/game/bots.h"

using namespace gorgo::game;

struct Result {
    Faction winner = Faction::None;
    double seconds = 0;
    int kills = 0, hero_deaths = 0, standards = 0, standards_lost = 0, bronze_spent = 0;
    int kleos_s = 0, kleos_t = 0;
    bool by_goal = false;
    double held[4] = {0, 0, 0, 0};  // Bronze in hand at 120, 240, 360, 480 s
    int mines_claimed = 0, mines_raided = 0;
};

static Result play(std::shared_ptr<const GameMap> map, uint64_t seed_s, uint64_t seed_t, float seconds, int goal) {
    SimConfig cfg;
    cfg.match_seconds = seconds;
    cfg.kleos_goal = goal;
    Sim sim(map, cfg);
    sim.add_player(Faction::Sparta, "s", true);
    sim.add_player(Faction::Thebes, "t", true);
    Bot sb(seed_s), tb(seed_t);
    sim.begin_match();
    Result r;
    const int max_ticks = int(seconds * 60) + 120;
    for (int i = 0; i < max_ticks && sim.phase() == kPhaseRunning; ++i) {
        if (i % (120 * 60) == 0 && i > 0 && i / (120 * 60) <= 4) r.held[i / (120 * 60) - 1] = sim.player(1)->bronze;
        sb.think(sim, 0);
        tb.think(sim, 1);
        sim.tick();
        for (const Event& e : sim.take_events()) {
            if (e.type == Event::Type::Kill && e.value < 100) ++r.kills;
            if (e.type == Event::Type::HeroDied) ++r.hero_deaths;
            if (e.type == Event::Type::StandardPlanted) ++r.standards;
            if (e.type == Event::Type::StandardLost) ++r.standards_lost;
            if (e.type == Event::Type::MineChanged) (e.b == uint32_t(Faction::Thebes) ? r.mines_claimed : r.mines_raided)++;
            if (e.type == Event::Type::UnitSown) r.bronze_spent += stats_of(UnitKind(e.value)).cost;
        }
    }
    r.winner = sim.winner();
    r.seconds = double(sim.tick_count()) / 60.0;
    r.kleos_s = sim.kleos(Faction::Sparta);
    r.kleos_t = sim.kleos(Faction::Thebes);
    r.by_goal = sim.seconds_left() > 0.5f;
    return r;
}

// One wave of N mixed Theban units against a hero of a given skill: how often the hero survives and kills most of the wave.
static void rush(std::shared_ptr<const GameMap> map, float skill, int wave, int trials) {
    int hero_wins = 0, hero_deaths_total = 0;
    double mean_left = 0;
    for (int t = 0; t < trials; ++t) {
        SimConfig cfg;
        Sim sim(map, cfg);
        sim.add_player(Faction::Sparta, "s", true);
        sim.add_player(Faction::Thebes, "t", true);
        BotStyle style;
        style.skill = skill;
        Bot sb(style, uint64_t(t) + 1);
        sim.begin_match();
        // Put a ready wave in the middle of the map, between the starts, near the hero's side of the chokepoint.
        const Vec2 s = map->start("sparta"), th = map->start("thebes");
        const Vec2 mid = map->nearest_walkable(s + (th - s) * 0.45f);
        // The hero holds at the point the bot picks; units come from the Theban side at a fixed distance.
        const Vec2 spawn = map->nearest_walkable(mid + normalized(th - s) * 55.0f);
        const UnitKind kinds[] = {UnitKind::Runner, UnitKind::Shieldwall, UnitKind::Runner, UnitKind::Brute, UnitKind::Runner, UnitKind::Shieldwall, UnitKind::Runner, UnitKind::Shieldwall};
        Hero& h = const_cast<Hero&>(sim.heroes().begin()->second);
        h.pos = mid;
        // Raise units cheaply: give the Theban bronze and sow, then teleport.
        // (const_cast: this test harness is allowed to poke the world.)
        Player& tp = const_cast<Player&>(*sim.player(1));
        tp.bronze = 100000;
        std::vector<uint32_t> field_ids;
        for (const auto& [id, b] : sim.buildings())
            if (b.kind == BuildingKind::ToothField) field_ids.push_back(id);
        int sown = 0;
        for (int tick = 0; tick < 60 * 120 && sown < wave; ++tick) {
            if (tick % 30 == 0)
                for (uint32_t fid : field_ids) {
                    Command c;
                    c.type = Command::Type::Sow;
                    c.building = fid;
                    c.kind = kinds[size_t(sown) % std::size(kinds)];
                    if (sim.command(1, c) == CommandResult::Ok) ++sown;
                    if (sown >= wave) break;
                }
            sim.tick();
            sim.take_events();
        }
        for (int tick = 0; tick < 60 * 40 && int(sim.units().size()) < wave; ++tick) sim.tick();
        // Teleport the wave and send it at the hero.
        Command atk;
        atk.type = Command::Type::AttackMove;
        atk.target = mid;
        int k = 0;
        for (auto& [id, u] : const_cast<std::map<uint32_t, Unit>&>(sim.units())) {
            u.pos = map->nearest_walkable(spawn + Vec2{float(k % 4) * 1.6f, float(k / 4) * 1.6f});
            u.path.clear();
            atk.units.push_back(id);
            ++k;
        }
        sim.command(1, atk);
        int deaths = 0;
        for (int tick = 0; tick < 60 * 45; ++tick) {
            sb.think(sim, 0);
            if (std::getenv("RUSH_TRACE") && t == 1 && tick % 60 == 0) {
                const Hero& hh = sim.heroes().begin()->second;
                float nd = 1e9f;
                for (auto& [id, u] : sim.units()) nd = std::min(nd, distance(u.pos, hh.pos));
                std::printf("    t=%d hero(%.0f,%.0f) hp%d nearest %.1f buttons %d my %d units %zu\n", tick / 60, double(hh.pos.x), double(hh.pos.y), hh.hp, double(nd), int(hh.input.buttons), int(hh.input.move_y), sim.units().size());
            }
            sim.tick();
            for (const Event& e : sim.take_events()) deaths += e.type == Event::Type::HeroDied;
            if (sim.units().empty()) break;
            if (deaths > 0) break;
        }
        if (std::getenv("RUSH_DEBUG")) {
            std::printf("  trial %d hero(%.0f,%.0f): t=%.1fs deaths=%d left:", t, double(sim.heroes().begin()->second.pos.x), double(sim.heroes().begin()->second.pos.y), double(sim.tick_count()) / 60.0, deaths);
            for (auto& [id, u] : sim.units()) std::printf(" k%d/hp%d@(%.0f,%.0f)o%d", int(u.kind), u.hp, double(u.pos.x), double(u.pos.y), int(u.order));
            std::printf("\n");
        }
        hero_deaths_total += deaths;
        if (deaths == 0 && int(sim.units().size()) <= wave - (wave * 3) / 4) ++hero_wins;  // survived and killed at least 3/4 of the wave
        mean_left += double(sim.units().size());
    }
    std::printf("rush wave=%d skill=%.2f: hero survived and killed >= 3/4 of the wave in %d/%d trials (hero deaths %d, mean units left %.1f)\n", wave, double(skill), hero_wins, trials,
                hero_deaths_total, mean_left / trials);
}

int main(int argc, char** argv) {
    std::string map_path = "maps/proto0.json";
    int matches = 60, goal = SimConfig{}.kleos_goal;
    float seconds = 600;
    uint64_t seed0 = 1;
    bool do_rush = false;
    float skill = 1.0f;
    int wave = 8;
    for (int i = 1; i < argc; ++i) {
        auto arg = [&](const char* name) { return std::strcmp(argv[i], name) == 0 && i + 1 < argc; };
        if (arg("--map")) map_path = argv[++i];
        else if (arg("--matches")) matches = std::atoi(argv[++i]);
        else if (arg("--seconds")) seconds = float(std::atof(argv[++i]));
        else if (arg("--goal")) goal = std::atoi(argv[++i]);
        else if (arg("--seed0")) seed0 = uint64_t(std::atoll(argv[++i]));
        else if (arg("--skill")) skill = float(std::atof(argv[++i]));
        else if (arg("--wave")) wave = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--rush") == 0) do_rush = true;
        else {
            std::fprintf(stderr, "unknown argument %s\n", argv[i]);
            return 2;
        }
    }
    std::string err;
    auto m = GameMap::load_file(map_path, &err);
    if (!m) {
        std::fprintf(stderr, "cannot load %s: %s\n", map_path.c_str(), err.c_str());
        return 1;
    }
    auto map = std::make_shared<const GameMap>(std::move(*m));
    if (do_rush) {
        rush(map, skill, wave, 12);
        return 0;
    }

    int sparta = 0, thebes = 0, draws = 0, by_goal = 0;
    double held[4] = {0, 0, 0, 0}, claimed = 0, raided = 0;
    double secs = 0, kills = 0, hd = 0, st = 0, stl = 0, bronze = 0, ks = 0, kt = 0;
    for (int i = 0; i < matches; ++i) {
        const Result r = play(map, seed0 + uint64_t(i), seed0 + 1000 + uint64_t(i), seconds, goal);
        sparta += r.winner == Faction::Sparta;
        thebes += r.winner == Faction::Thebes;
        draws += r.winner == Faction::None;
        by_goal += r.by_goal;
        secs += r.seconds, kills += r.kills, hd += r.hero_deaths, st += r.standards, stl += r.standards_lost, bronze += r.bronze_spent;
        ks += r.kleos_s, kt += r.kleos_t;
        for (int k = 0; k < 4; ++k) held[k] += r.held[k];
        claimed += r.mines_claimed, raided += r.mines_raided;
    }
    const double n = double(matches);
    std::printf("%d matches on %s (goal %d, clock %.0f s)\n", matches, map_path.c_str(), goal, double(seconds));
    std::printf("  wins: Sparta %.0f%%  Thebes %.0f%%  draws %.0f%%   (ended by Kleos goal: %.0f%%)\n", 100.0 * sparta / n, 100.0 * thebes / n, 100.0 * draws / n, 100.0 * by_goal / n);
    std::printf("  mean length %.0f s   kills %.1f   hero deaths %.1f   standards planted %.1f lost %.1f   bronze spent %.0f   kleos S %.0f T %.0f\n", secs / n, kills / n, hd / n, st / n,
                stl / n, bronze / n, ks / n, kt / n);
    std::printf("  mines claimed by Thebes %.1f  raided by the hero %.1f per match\n", claimed / n, raided / n);
    std::printf("  Theban Bronze in hand at 120/240/360/480 s: %.0f / %.0f / %.0f / %.0f\n", held[0] / n, held[1] / n, held[2] / n, held[3] / n);
    return 0;
}
