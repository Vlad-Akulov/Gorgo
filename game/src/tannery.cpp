// Pelts and tanneries. See gorgo/game/tannery.h.
#include <algorithm>

#include "gorgo/game/sim.h"

namespace gorgo::game {

bool Sim::offers_conduct(uint8_t city) const {
    return config_.economy.scarce && city < players_.size() && players_[city].conduct && players_[city].conduct_broken <= 0;
}

bool Sim::spares(uint8_t city, const Hero& h) const {
    if (!offers_conduct(city) || h.owner >= players_.size()) return false;
    const Player& spartan = players_[h.owner];
    return spartan.pelts > 0 || spartan.adamant > 0;
}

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
    const int room = t.max_gear + t.spare_pelts - city->gear - city->pelts;  // past full gear, only a few for shields
    if (room <= 0) return CommandResult::Invalid;
    const bool safe = offers_conduct(city->index);
    const int price = t.pelt_price * (safe ? 2 : 1);
    const int n = std::min({p.pelts, room, int(city->bronze) / std::max(1, price)});
    if (n <= 0) return CommandResult::CannotAfford;  // that city cannot pay for even one
    city->bronze -= double(n) * price;
    city->pelts += n;
    sale_to(*city, double(n) * price);
    p.pelts -= n;
    const int pay = n * t.pelt_drachma * (100 + (safe ? kConductPayPct : 0)) / 100;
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
    const bool safe = offers_conduct(city->index);
    const int price = a.price * (safe ? 2 : 1);
    const int n = std::min(p.adamant, int(city->bronze) / std::max(1, price));
    if (n <= 0) return CommandResult::CannotAfford;
    city->bronze -= double(n) * price;
    city->adamant = std::min(255, city->adamant + n);
    p.adamant -= n;
    sale_to(*city, double(n) * price);
    const int pay = n * a.drachma * (100 + (safe ? kConductPayPct : 0)) / 100;
    p.drachma += spartan_income(player_index, pay);
    gods_share(pay);
    emit({Event::Type::AdamantSold, uint32_t(n), uint32_t(to), shop_.pos, {}, pay});
    return CommandResult::Ok;
}

bool Sim::delve_at_mouth(uint8_t player, float dt) {
    if (!config_.economy.scarce || player >= players_.size()) return false;
    Player& p = players_[player];
    if (p.faction != Faction::Sparta || !p.bot) return false;
    auto it = heroes_.find(p.hero);
    if (it == heroes_.end() || !it->second.alive) return false;
    bool there = false;
    for (const MazePortal& m : maze_portals()) there |= distance(m.surface, it->second.pos) <= kPortalReachM + 1.0f;
    if (!there) return false;
    p.delve += dt;
    if (p.delve < config_.adamant.bot_delve_s) return false;
    p.delve = 0;
    p.adamant = std::min(15, p.adamant + config_.adamant.per_vault);
    return true;
}

void Sim::tick_tannery(float dt) {
    for (Player& p : players_) p.conduct_broken = std::max(0.0f, p.conduct_broken - dt);
    for (const auto& [id, b] : buildings_) {
        if (b.kind != BuildingKind::Tannery || b.hp <= 0 || b.build_left > 0 || b.owner >= players_.size()) continue;
        Player& p = players_[b.owner];
        if (p.pelts <= 0) continue;
        // Spearmen fully geared, a spare hide is stretched into a shield: an Arm, if there is room for one.
        const bool full = p.gear >= config_.tannery.max_gear;
        Building* rack = nullptr;  // where Athens keeps its Arms
        if (full && p.faction == Faction::Athens)
            for (auto& [wid, w] : buildings_)
                if (!rack && w.kind == BuildingKind::Workshop && w.owner == p.index && w.hp > 0 && w.build_left <= 0 && w.stock < config_.athens.arms_cap) rack = &w;
        if (full && (p.faction == Faction::Athens ? !rack : p.arms >= config_.athens.theban_arms_cap)) continue;
        p.tan += dt;
        if (p.tan < config_.tannery.tan_s) continue;
        p.tan = 0;
        --p.pelts;
        if (!full) ++p.gear;
        else if (rack) ++rack->stock;
        else ++p.arms;
        emit({Event::Type::Tanned, id, p.index, b.pos, {}, full ? 0 : p.gear});  // (0: it made an Arm, not gear)
    }
}

}  // namespace gorgo::game
