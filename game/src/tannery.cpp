// Pelts and tanneries. See gorgo/game/tannery.h.
#include <algorithm>

#include "gorgo/game/sim.h"

namespace gorgo::game {

int Sim::armour_level(uint8_t player) const { return player < players_.size() ? (std::min(players_[player].gear, config_.tannery.max_gear) + 1) / 2 : 0; }
int Sim::march_level(uint8_t player) const { return player < players_.size() ? std::min(players_[player].gear, config_.tannery.max_gear) / 2 : 0; }

CommandResult Sim::sell_pelts(uint8_t player_index, Faction to) {
    Player& p = players_[player_index];
    if (p.pelts <= 0) return CommandResult::Invalid;
    Player* city = nullptr;
    for (Player& q : players_)
        if (q.faction == to) city = &q;
    if (!city) return CommandResult::Invalid;
    const TanneryConfig& t = config_.tannery;
    const int n = std::min(p.pelts, int(city->bronze) / std::max(1, t.pelt_price));
    if (n <= 0) return CommandResult::CannotAfford;  // that city cannot pay for even one
    city->bronze -= double(n) * t.pelt_price;
    city->pelts += n;
    p.pelts -= n;
    const int pay = n * t.pelt_drachma;
    p.drachma += spartan_income(player_index, pay);
    gods_share(pay);
    emit({Event::Type::PeltsSold, uint32_t(n), uint32_t(to), shop_.pos, {}, pay});  // (b names the city, so every client can say which)
    return CommandResult::Ok;
}

CommandResult Sim::sell_adamant(uint8_t player_index, Faction to) {
    Player& p = players_[player_index];
    if (p.adamant <= 0) return CommandResult::Invalid;
    Player* city = nullptr;
    for (Player& q : players_)
        if (q.faction == to) city = &q;
    if (!city) return CommandResult::Invalid;
    const AdamantConfig& a = config_.adamant;
    const int n = std::min(p.adamant, int(city->bronze) / std::max(1, a.price));
    if (n <= 0) return CommandResult::CannotAfford;
    city->bronze -= double(n) * a.price;
    city->adamant = std::min(255, city->adamant + n);
    p.adamant -= n;
    const int pay = n * a.drachma;
    p.drachma += spartan_income(player_index, pay);
    gods_share(pay);
    emit({Event::Type::AdamantSold, uint32_t(n), uint32_t(to), shop_.pos, {}, pay});
    return CommandResult::Ok;
}

// Bots have no way through the Labyrinth, so a bot Spartan brings a bar up by holding a mouth of it for a while.
void Sim::tick_delve(float dt) {
    const AdamantConfig& a = config_.adamant;
    for (Player& p : players_) {
        if (p.faction != Faction::Sparta || !p.bot) continue;
        p.delve_cd = std::max(0.0f, p.delve_cd - dt);
        const Hero* h = hero_of(p.index);
        bool at_mouth = false;
        for (const MazePortal& m : portals_) at_mouth |= h && h->alive && distance(h->pos, m.surface) <= 4.0f;
        p.delve = at_mouth && p.delve_cd <= 0 ? p.delve + dt : 0.0f;
        if (p.delve < a.bot_delve_s) continue;
        p.delve = 0, p.delve_cd = a.bot_delve_cd_s;
        ++p.adamant;
    }
}

void Sim::tick_tannery(float dt) {
    for (const auto& [id, b] : buildings_) {
        if (b.kind != BuildingKind::Tannery || b.hp <= 0 || b.build_left > 0 || b.owner >= players_.size()) continue;
        Player& p = players_[b.owner];
        if (p.pelts <= 0 || p.gear >= config_.tannery.max_gear) continue;
        p.tan += dt;
        if (p.tan < config_.tannery.tan_s) continue;
        p.tan = 0;
        --p.pelts;
        ++p.gear;
        emit({Event::Type::Tanned, id, p.index, b.pos, {}, p.gear});
    }
}

}  // namespace gorgo::game
