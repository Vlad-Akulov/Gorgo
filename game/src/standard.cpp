// The Spartan's Standard (docs/features/standards.md): ordered at the counter, landed at the dock, carried out and
// planted. Planted, it earns while it stands, and any foe can take it down by holding its ground, as a watch-fire is
// put out.
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"
#include "sim_tuning.h"

namespace gorgo::game {

using namespace tuning;

CommandResult Sim::order_standard(uint8_t player_index, bool present) {
    Player& p = players_[player_index];
    if (p.faction != Faction::Sparta || p.banner != Banner::None || p.standards >= kMaxStandards) return CommandResult::Invalid;
    if (!present) return CommandResult::OutOfReach;
    if (shop_.closed > 0) return CommandResult::ShopClosed;
    if (p.drachma < kStandardPrice) return CommandResult::CannotAfford;
    p.drachma -= kStandardPrice;
    p.spent += kStandardPrice;
    add_devotion(double(kStandardPrice) * config_.gods.tithe_pct / 100.0);  // the gods take their tithe
    shop_.till += kStandardPrice;
    merchant_sale(kStandardPrice, false);
    p.banner = Banner::Coming;
    p.banner_left = kStandardDeliveryS;
    p.banner_at = port_.pos;
    p.banner_id = new_id();
    return CommandResult::Ok;
}

// A fighter of anyone at odds with `owner` stands there, and the Spartan himself does not.
bool Sim::foe_holds(uint8_t owner, Vec2 at, float radius, uint8_t& who) const {
    if (pigs()) return false;
    for (const auto& [id, h] : heroes_)
        if (h.owner == owner && h.alive && !in_maze(h.pos) && distance(h.pos, at) <= radius) return false;
    for (const auto& [id, u] : units_) {
        if (u.hp <= 0 || u.kind == UnitKind::Worker || u.kind == UnitKind::Trader || u.owner >= players_.size() || friendly(u.owner, owner)) continue;
        if (distance(u.pos, at) > radius) continue;
        who = u.owner;
        return true;
    }
    return false;
}

void Sim::tick_standards(float dt) {
    for (Player& p : players_) {
        if (p.faction != Faction::Sparta || p.banner == Banner::None) continue;
        const Hero* h = hero_of(p.index);
        if (p.banner == Banner::Coming) {
            p.banner_left -= dt;
            if (p.banner_left <= 0) p.banner = Banner::Waiting;
            continue;
        }
        if (p.banner == Banner::Carried) {
            if (h && h->alive) continue;
            // Cut down with it on his back: it lies where he fell. Below ground nobody could reach it, so it goes back to the dock.
            const bool below = !h || in_maze(h->pos);
            p.banner = below ? Banner::Waiting : Banner::Fallen;
            p.banner_at = below ? port_.pos : h->pos;
            p.banner_left = kStandardFallenS;
            p.banner_held = 0;
            continue;
        }
        const float reach = p.banner == Banner::Waiting ? config_.trade.port_reach : kStandardPickup;
        if (h && h->alive && !in_maze(h->pos) && distance(h->pos, p.banner_at) <= reach) {
            p.banner = Banner::Carried;
            continue;
        }
        if (p.banner != Banner::Fallen) continue;
        uint8_t who = 255;
        if (foe_holds(p.index, p.banner_at, kStandardReach / 2, who)) p.banner_held += dt;
        else p.banner_held = std::max(0.0f, p.banner_held - 0.5f * dt);
        p.banner_left -= dt;
        if (p.banner_held >= kStandardHoldS) {
            p.banner = Banner::None;
            add_kleos(players_[who].faction, kKleosStandardKill);
            emit({Event::Type::StandardLost, p.banner_id, p.index, p.banner_at, {}, 0});
        } else if (p.banner_left <= 0) {
            p.banner = Banner::None;
        }
    }
    for (auto& [id, b] : buildings_) {
        if (b.kind != BuildingKind::Standard || b.hp <= 0 || b.owner >= players_.size()) continue;
        uint8_t who = 255;
        if (foe_holds(b.owner, b.pos, kStandardReach, who)) {
            const bool sappers = doctrine_of(who) == 2;
            const float rate = sappers ? float(config_.doctrine.sapper_standard_pct) / 100.0f : 1.0f;
            if (sappers) players_[who].doctrine_tally += dt * (rate - 1.0f);
            b.held += dt * rate;
        } else {
            b.held = std::max(0.0f, b.held - 0.5f * dt);
        }
        // Its health is what is left of the hold, so every view shows the taking with the bar it already has.
        b.hp = std::max(1, int(std::lround(float(kStandardHp) * std::max(0.0f, 1.0f - b.held / kStandardHoldS))));
        if (b.held < kStandardHoldS) continue;
        b.hp = 0;
        Player& p = players_[b.owner];
        p.standards = std::max(0, p.standards - 1);
        provoke(b.owner, who);
        add_kleos(players_[who].faction, kKleosStandardKill);
        pact_progress(who, PactTask::Standards);
        emit({Event::Type::StandardLost, b.id, b.owner, b.pos, {}, 0});
    }
}

bool Sim::all_standards_up() const {
    int up = 0;
    for (const auto& [id, b] : buildings_) up += b.kind == BuildingKind::Standard && b.hp > 0;
    return up >= kMaxStandards;
}

}  // namespace gorgo::game
