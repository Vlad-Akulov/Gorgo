// The blockade of the port (docs/features/blockade.md): the answer to a Corinth running away with the match, open to
// every other seat. Fighters stand on the port; while they outnumber Corinth's own there, Corinth earns nothing from it,
// and a Corinth far ahead of the blockader has Kleos seized as well. Corinth breaks it by driving them off.
#include <algorithm>
#include <array>

#include "gorgo/game/sim.h"

namespace gorgo::game {

void Sim::tick_blockade(float dt) {
    MerchantState& m = merchant_;
    const MerchantConfig& c = config_.merchants;
    uint8_t corinth = 255;
    for (const Player& p : players_)
        if (p.faction == Faction::Merchants) corinth = p.index;
    if (corinth == 255 || !port_.exists()) return;

    std::array<int, 256> strength{};
    for (const auto& [id, u] : units_)
        if (u.hp > 0 && u.owner < players_.size() && is_fighter(u.kind) && !in_maze(u.pos) && distance(u.pos, port_.pos) <= c.blockade_radius) ++strength[u.owner];
    for (const auto& [id, h] : heroes_)
        if (h.alive && h.owner < players_.size() && !in_maze(h.pos) && distance(h.pos, port_.pos) <= c.blockade_radius) strength[h.owner] += c.blockade_fighters;

    // Whoever is there in numbers, is not Corinth's friend and outnumbers its own. The one already at it keeps it while he can.
    const auto can = [&](uint8_t i) {
        return i < players_.size() && i != corinth && strength[i] >= c.blockade_fighters && strength[i] > strength[corinth] &&
               !friendly(i, corinth) && !truce_holds(i, corinth) && !pigs();
    };
    uint8_t who = 255;
    if (can(m.blockader)) who = m.blockader;
    else
        for (const Player& p : players_)
            if (can(p.index) && (who == 255 || strength[p.index] > strength[who])) who = p.index;

    const auto say = [&](int what, int value) { emit({Event::Type::Blockade, uint32_t(what), uint8_t(faction_of(m.blockader)), port_.pos, {}, value}); };
    if (who != 255 && who != m.blockader && !m.blockaded) m.blockader = who, m.blockade_held = 0;
    if (who != 255 && who == m.blockader) {
        if (m.blockade_held <= 0) {
            m.blockade_row = new_id();
            say(1, 0);
        }
        m.blockade_held = std::min(c.blockade_take_s, m.blockade_held + dt);
        if (!m.blockaded && m.blockade_held >= c.blockade_take_s) {
            m.blockaded = true, m.seize_in = c.blockade_seize_s, m.seized = 0;
            say(2, 0);
            provoke(corinth, m.blockader);  // Corinth takes this as it takes any blow: its blades may strike back
        }
    } else if (m.blockader != 255) {
        m.blockade_held -= 2.0f * dt;
        if (m.blockade_held <= 0) {
            if (m.blockaded) say(3, m.seized);
            m.blockaded = false, m.blockade_held = 0, m.blockader = 255;
        }
    }
    if (m.blockaded && who == m.blockader) seize_kleos(dt);
}

void Sim::seize_kleos(float dt) {
    const MerchantConfig& c = config_.merchants;
    if ((merchant_.seize_in -= dt) > 0) return;
    merchant_.seize_in += c.blockade_seize_s;
    const Faction to = players_[merchant_.blockader].faction;
    if (kleos(Faction::Merchants) - kleos(to) < c.blockade_lead) return;
    // (All the fires or all the Standards lit: only one side can gain, and nothing is taken that cannot be given.)
    if (all_fires_lit() != all_standards_up() && to != (all_fires_lit() ? Faction::Thebes : Faction::Sparta)) return;
    const int n = std::min(c.blockade_seize_kleos, kleos(Faction::Merchants));
    add_kleos(to, n, {"Kleos seized at the blockade", Faction::Merchants}, KleosFrom::Holdings);
    add_kleos(Faction::Merchants, -n, {"Kleos lost to a blockade", to}, KleosFrom::Trade);
    merchant_.seized += n;
}

}  // namespace gorgo::game
