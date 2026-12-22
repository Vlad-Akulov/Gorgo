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
    const int room = t.max_gear - city->gear - city->pelts;  // nobody pays for skins their spearmen can never wear
    if (room <= 0) return CommandResult::Invalid;
    const int n = std::min({p.pelts, room, int(city->bronze) / std::max(1, t.pelt_price)});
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

// Bots cannot walk the Labyrinth or plan a hunt, so a bot Spartan's goods arrive on a timer: the cities still have to
// buy them from it at the Exchange.
void Sim::tick_bot_supply(float dt) {
    const AdamantConfig& a = config_.adamant;
    if (!config_.economy.scarce) return;
    for (Player& p : players_) {
        if (p.faction != Faction::Sparta || !p.bot) continue;
        p.pelt_wait += dt, p.bar_wait += dt;
        if (p.pelt_wait >= a.bot_pelt_s) p.pelt_wait = 0, p.pelts = std::min(15, p.pelts + 1);
        if (p.bar_wait >= a.bot_bar_s) p.bar_wait = 0, p.adamant = std::min(15, p.adamant + 1);
        // It sends them to whichever city is behind (arming the leader would be folly), as soon as that city can pay.
        const Faction first = kleos(Faction::Thebes) <= kleos(Faction::Athens) ? Faction::Thebes : Faction::Athens;
        const Faction second = first == Faction::Thebes ? Faction::Athens : Faction::Thebes;
        if (p.adamant > 0 && sell_adamant(p.index, first) != CommandResult::Ok) sell_adamant(p.index, second);
        if (p.pelts > 0 && sell_pelts(p.index, first) != CommandResult::Ok) sell_pelts(p.index, second);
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
