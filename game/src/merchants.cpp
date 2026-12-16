// The Merchants' seat: markup, boycott, ships, guards. See merchants.h.
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"

namespace gorgo::game {

bool Sim::has_merchants() const {
    for (const Player& p : players_)
        if (p.faction == Faction::Merchants) return true;
    return false;
}

int Sim::markup_pct(bool weapon, Faction buyer) const {
    return merchant_.price_pct[weapon ? 3 : (buyer == Faction::Sparta ? 1 : 2)];
}

bool Sim::withheld(bool weapon, int slot, Faction buyer) const {
    const uint8_t w = merchant_.withheld;
    if (weapon) return (w >> std::clamp(slot, 0, 2)) & 1;
    return (w >> (buyer == Faction::Sparta ? 3 : 4)) & 1;
}

// The counter took `paid`; the merchants keep their cut and the profit counts toward their Deed.
void Sim::merchant_sale(int paid) {
    for (Player& p : players_) {
        if (p.faction != Faction::Merchants) continue;
        const double cut = double(paid) * config_.merchants.cut_pct / 100.0;
        p.bronze += cut;
        merchant_.earned += cut;
        merchant_.kleos_carry += cut;
    }
}

void Sim::tick_merchants(float dt) {
    if (!has_merchants()) return;
    const MerchantConfig& m = config_.merchants;
    for (size_t i = 0; i < merchant_.ships.size();) {
        merchant_.ships[i] -= dt;
        if (merchant_.ships[i] > 0) {
            ++i;
            continue;
        }
        merchant_.ships.erase(merchant_.ships.begin() + long(i));
        ++merchant_.trips;
        for (Player& p : players_)
            if (p.faction == Faction::Merchants) p.bronze += m.ship_pay;
        const double profit = m.ship_pay - m.ship_cost;
        merchant_.earned += profit;
        merchant_.kleos_carry += profit;
    }
    const int k = int(merchant_.kleos_carry / std::max(1, m.silver_per_kleos));
    if (k > 0) {
        merchant_.kleos_carry -= double(k) * m.silver_per_kleos;
        add_kleos(Faction::Merchants, k);
    }
}

CommandResult Sim::merchant_command(uint8_t player_index, const Command& c) {
    Player& p = players_[player_index];
    if (p.faction != Faction::Merchants) return CommandResult::NotAllowed;
    const MerchantConfig& m = config_.merchants;
    switch (MerchantAction(c.building)) {
        case MerchantAction::SetPrice: {
            const int group = int(std::lround(c.target.x)), pct = int(std::lround(c.target.y));
            if (!std::isfinite(c.target.x) || !std::isfinite(c.target.y) || group < 1 || group > 3 || pct < m.min_markup_pct || pct > m.max_markup_pct) return CommandResult::Invalid;
            merchant_.price_pct[group] = pct;
            return CommandResult::Ok;
        }
        case MerchantAction::Withhold: {
            const int bit = int(std::lround(c.target.x));
            if (!std::isfinite(c.target.x) || bit < 0 || bit > 4) return CommandResult::Invalid;
            if (c.target.y >= 0.5f) merchant_.withheld = uint8_t(merchant_.withheld | (1u << bit));
            else merchant_.withheld = uint8_t(merchant_.withheld & ~(1u << bit));
            return CommandResult::Ok;
        }
        case MerchantAction::Ship:
            if (int(merchant_.ships.size()) >= m.max_ships) return CommandResult::QueueFull;
            if (p.bronze < m.ship_cost) return CommandResult::CannotAfford;
            p.bronze -= m.ship_cost;
            merchant_.ships.push_back(m.ship_s);
            return CommandResult::Ok;
        case MerchantAction::Guard:
            if (merchant_.guards >= m.max_guards) return CommandResult::Invalid;
            if (p.bronze < m.guard_cost) return CommandResult::CannotAfford;
            p.bronze -= m.guard_cost;
            ++merchant_.guards;
            return CommandResult::Ok;
    }
    return CommandResult::Invalid;
}

}  // namespace gorgo::game
