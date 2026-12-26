#pragma once
// Debug record of where every Kleos point came from (docs/features/kleos-log.md). Off unless SimConfig::kleos_log.

#include <string>
#include <vector>

#include "gorgo/game/schema.h"

namespace gorgo::game {

enum class KleosFrom : uint8_t;

// Why Kleos moved. The strings must be literals (rows keep the pointers).
struct KleosWhy {
    const char* what;              // the exact source; null: a conversion whose silver is already on record
    Faction other = Faction::None;  // against whom, or who paid
    const char* item = nullptr;     // which unit or building
    KleosWhy(const char* w, Faction o = Faction::None, const char* i = nullptr) : what(w), other(o), item(i) {}
};

struct KleosRow {
    float time = 0;  // seconds into the match
    Faction side = Faction::None;
    double kleos = 0;    // Corinth's silver rows are fractions: silver / silver_per_kleos
    double silver = 0;   // the silver behind them
    int refused = 0;     // Kleos that would have come, but the fires or Standards shut this side out
    KleosFrom from{};
    const char* what = "";
    Faction other = Faction::None;
    const char* item = nullptr;
    bool relic = false;  // not Kleos: the Palladium changing hands (`side` is who has it now, None: nobody)
};

const char* unit_label(UnitKind k);
const char* building_label(BuildingKind k);
const char* side_label(Faction f);

class Sim;
std::string kleos_csv(const std::vector<KleosRow>& rows);
std::string kleos_summary(const Sim& sim);
// Writes kleos_<date>_<time>.csv and .txt into `dir`, never over an older file. Returns the .txt path, or "" on failure.
std::string save_kleos_log(const std::string& dir, const Sim& sim);

}  // namespace gorgo::game
