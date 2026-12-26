#include "gorgo/game/kleos_log.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>

#include "gorgo/game/sim.h"

namespace gorgo::game {

const char* unit_label(UnitKind k) {
    switch (k) {
        case UnitKind::Runner: return "Runner";
        case UnitKind::Shieldwall: return "Shieldwall";
        case UnitKind::Brute: return "Brute";
        case UnitKind::Worker: return "Worker";
        case UnitKind::Slinger: return "Slinger";
        case UnitKind::Drummer: return "Drummer";
        case UnitKind::Trader: return "Trader";
        case UnitKind::Guard: return "Guard";
        case UnitKind::Hoplite: return "Hoplite";
        case UnitKind::Ballista: return "Ballista";
        case UnitKind::Cutthroat: return "Cutthroat";
        case UnitKind::Priest: return "Priest";
    }
    return "unit";
}

const char* building_label(BuildingKind k) {
    switch (k) {
        case BuildingKind::Standard: return "Standard";
        case BuildingKind::ToothField: return "tooth field";
        case BuildingKind::Tower: return "Tower";
        case BuildingKind::Sawmill: return "Sawmill";
        case BuildingKind::Barracks: return "Barracks";
        case BuildingKind::Pit: return "Pit";
        case BuildingKind::Farm: return "Farm";
        case BuildingKind::Workshop: return "Workshop";
        case BuildingKind::Tannery: return "Tannery";
        case BuildingKind::Craftsman: return "Craftsman";
        case BuildingKind::Forge: return "Forge";
        case BuildingKind::Library: return "Library";
        case BuildingKind::House: return "house";
    }
    return "building";
}

const char* side_label(Faction f) {
    switch (f) {
        case Faction::Sparta: return "Sparta";
        case Faction::Thebes: return "Thebes";
        case Faction::Athens: return "Athens";
        case Faction::Merchants: return "Corinth";
        case Faction::Argo: return "Argo";
        case Faction::Gods: return "Gods";
        default: return "";
    }
}

namespace {

const char* from_label(KleosFrom f) {
    switch (f) {
        case KleosFrom::Deeds: return "deeds";
        case KleosFrom::Holdings: return "holdings";
        case KleosFrom::Trade: return "trade";
        case KleosFrom::Pacts: return "pacts";
        case KleosFrom::Events: return "events";
    }
    return "";
}

std::string clock_text(float s) {
    char out[16];
    std::snprintf(out, sizeof out, "%d:%02d", int(s) / 60, int(s) % 60);
    return out;
}

std::string number(double v) {
    char out[32];
    std::snprintf(out, sizeof out, "%.2f", v);
    std::string s = out;
    while (s.back() == '0') s.pop_back();
    if (s.back() == '.') s.pop_back();
    return s == "-0" ? "0" : s;
}

std::string source_text(const KleosRow& r) {
    std::string s = r.what;
    if (r.item) s += std::string(": ") + r.item;
    return s;
}

}  // namespace

std::string kleos_csv(const std::vector<KleosRow>& rows) {
    std::string out = "seconds,match_time,side,kleos,category,source,detail,other_side,silver,refused\n";
    for (const KleosRow& r : rows) {
        char head[64];
        std::snprintf(head, sizeof head, "%.1f,%s,", double(r.time), clock_text(r.time).c_str());
        out += head;
        out += std::string(side_label(r.side)) + "," + number(r.kleos) + "," + (r.relic ? "palladium" : from_label(r.from)) + ",\"" + r.what + "\"," + (r.item ? r.item : "") + "," +
               side_label(r.other) + "," + (r.silver != 0 ? number(r.silver) : "") + "," + (r.refused ? std::to_string(r.refused) : "") + "\n";
    }
    return out;
}

std::string kleos_summary(const Sim& sim) {
    const std::vector<KleosRow>& rows = sim.kleos_log();
    const float elapsed = sim.match_elapsed();
    static constexpr Faction kSides[] = {Faction::Sparta, Faction::Thebes, Faction::Athens, Faction::Merchants};
    std::string out = "Kleos log\nMatch time " + clock_text(elapsed) + (sim.phase() == kPhaseOver ? ", match finished" : ", match NOT finished") +
                      ", goal " + std::to_string(sim.config().kleos_goal) + "\n";
    char line[200];
    for (Faction side : kSides) {
        std::snprintf(line, sizeof line, "\n%s: %d Kleos\n", side_label(side), sim.kleos(side));
        out += line;
        struct Sum { double kleos = 0, silver = 0; int times = 0, refused = 0; };
        std::map<std::string, Sum> by_source;
        for (const KleosRow& r : rows) {
            if (r.side != side || r.relic) continue;
            std::string key = source_text(r);
            if (r.other != Faction::None) key += std::string(" (") + side_label(r.other) + ")";
            Sum& s = by_source[key];
            s.kleos += r.kleos, s.silver += r.silver, s.refused += r.refused, ++s.times;
        }
        std::vector<std::pair<std::string, Sum>> sorted(by_source.begin(), by_source.end());
        std::stable_sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) { return a.second.kleos > b.second.kleos; });
        for (const auto& [name, s] : sorted) {
            std::snprintf(line, sizeof line, "  %8s  %-58s x%d", number(s.kleos).c_str(), name.c_str(), s.times);
            out += line;
            if (s.silver != 0) out += "  (" + number(s.silver) + " silver)";
            if (s.refused) out += "  (" + std::to_string(s.refused) + " refused)";
            out += "\n";
        }
    }
    out += "\nThe Palladium, each time it changed hands\n";
    for (const KleosRow& r : rows) {
        if (!r.relic) continue;
        std::snprintf(line, sizeof line, "  %6s  %s%s%s\n", clock_text(r.time).c_str(), side_label(r.side), r.side == Faction::None ? "" : ": ", r.what);
        out += line;
    }
    out += "\nBy minute (Kleos gained minus lost in that minute, then each side's running total)\n";
    out += "  minute   Sparta          Thebes          Athens          Corinth\n";
    const int last = std::max(0, int(std::ceil(elapsed / 60.0f - 0.001f)) - 1);
    const auto minute = [&](float t) { return std::min(int(t) / 60, last); };  // (the final bell's rows count in the last minute)
    double total[4] = {};
    for (int m = 0; m <= last; ++m) {
        double got[4] = {};
        for (const KleosRow& r : rows)
            for (int i = 0; i < 4; ++i)
                if (r.side == kSides[i] && minute(r.time) == m) got[i] += r.kleos;
        std::snprintf(line, sizeof line, "  %6d", m + 1);
        out += line;
        for (int i = 0; i < 4; ++i) {
            total[i] += got[i];
            const std::string cell = number(got[i]) + " / " + number(total[i]);
            std::snprintf(line, sizeof line, "   %-13s", cell.c_str());
            out += line;
        }
        out += "\n";
    }
    out += "\nCorinth is paid Kleos for silver, so its rows are fractions and can add to a little more than its score\n";
    out += "(silver not yet worth a whole point). Every row is in the .csv file beside this one.\n";
    return out;
}

std::string save_kleos_log(const std::string& dir, const Sim& sim) {
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    const std::time_t now = std::time(nullptr);
    char stamp[32] = "unknown";
    std::tm local{};
#ifdef _WIN32
    const bool told = localtime_s(&local, &now) == 0;
#else
    const bool told = localtime_r(&now, &local) != nullptr;
#endif
    if (told) std::strftime(stamp, sizeof stamp, "%Y-%m-%d_%H-%M-%S", &local);
    std::string base = dir + "/kleos_" + stamp;
    for (int n = 2; std::filesystem::exists(base + ".csv", ec) || std::filesystem::exists(base + ".txt", ec); ++n)
        base = dir + "/kleos_" + stamp + "_" + std::to_string(n);
    std::ofstream csv(base + ".csv", std::ios::binary), txt(base + ".txt", std::ios::binary);
    csv << kleos_csv(sim.kleos_log());
    txt << kleos_summary(sim);
    csv.close(), txt.close();
    return csv && txt ? base + ".txt" : std::string();
}

}  // namespace gorgo::game
