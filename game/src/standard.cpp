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
    merchant_sale(kStandardPrice, {"shop counter cut: Standard ordered", Faction::Sparta}, false);
    p.banner = Banner::Coming;
    p.banner_left = kStandardDeliveryS;
    p.banner_at = port_.pos;
    return CommandResult::Ok;
}

// A fighter of anyone at odds with `owner` stands there, and the Spartan himself does not.
bool Sim::foe_holds(uint8_t owner, Vec2 at, float radius, uint8_t& who) const {
    if (pigs()) return false;
    for (const auto& [id, h] : heroes_)
        if (h.owner == owner && h.alive && !in_maze(h.pos) && distance(h.pos, at) <= radius) return false;
    for (const auto& [id, u] : units_) {
        if (u.hp <= 0 || !is_fighter(u.kind) || u.owner >= players_.size() || friendly(u.owner, owner)) continue;
        if (truce_holds(u.owner, owner)) continue;  // standing by it is no blow anyone chose to strike
        if (distance(u.pos, at) > radius) continue;
        who = u.owner;
        return true;
    }
    return false;
}

Claim Sim::standard_claim(const Building& b) const {
    for (const auto& [id, n] : nodes_)
        if (distance(n.pos, b.pos) <= kStandardMineM) return Claim::Mine;
    for (const TradePost& post : posts_)
        if (distance(post.pos, b.pos) <= kStandardPostM) return Claim::Post;
    for (const auto& [id, o] : buildings_)
        if (o.kind != BuildingKind::Standard && o.hp > 0 && distance(o.pos, b.pos) <= kStandardTownM) return Claim::Town;
    return Claim::None;
}

// What a planted Standard brings in each payout, on top of its Kleos: the mine's share, a town's tribute. (A post's
// toll is taken as Traders pass, below.)
void Sim::standard_pays(Building& b) {
    ++b.paid;
    const Claim claim = standard_claim(b);
    if (claim == Claim::Mine) {
        for (const auto& [id, n] : nodes_)
            if (n.owner == Faction::Thebes && distance(n.pos, b.pos) <= kStandardMineM && workers_at(n) > 0) {
                players_[b.owner].drachma += spartan_income(b.owner, kStandardMineDrachma);
                return;
            }
    }
    if (claim == Claim::Town) {
        for (const auto& [id, o] : buildings_) {
            if (o.kind == BuildingKind::Standard || o.hp <= 0 || o.owner >= players_.size() || distance(o.pos, b.pos) > kStandardTownM) continue;
            Player& city = players_[o.owner];
            players_[b.owner].drachma += spartan_income(b.owner, kStandardTributeDrachma);
            if (b.paid % kStandardTributeEvery == 0) city.bronze = std::max(0.0, city.bronze - 1.0);
            return;
        }
    }
}

void Sim::tick_standards(float dt) {
    for (Player& p : players_) {
        if (p.faction != Faction::Sparta || p.banner == Banner::None) continue;
        const Hero* h = hero_of(p.index);
        if (p.banner == Banner::Coming) {
            p.banner_left -= dt;
            if (p.banner_left <= 0) p.banner = Banner::Waiting, p.banner_id = new_id();  // (its row starts now: ids on the wire only go up)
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
        else p.banner_held = drained(p.banner_held, dt);
        p.banner_left -= dt;
        if (p.banner_held >= kStandardHoldS) {
            p.banner = Banner::None;
            add_kleos(players_[who].faction, kKleosStandardKill, {"fallen Standard taken", faction_of(p.index)});
            emit({Event::Type::StandardLost, p.banner_id, p.index, p.banner_at, {}, int(players_[who].faction)});
        } else if (p.banner_left <= 0) {
            p.banner = Banner::None;
        }
    }
    for (auto& [id, u] : units_) u.toll_rest = std::max(0.0f, u.toll_rest - dt);
    for (auto& [id, b] : buildings_) {
        if (b.kind != BuildingKind::Standard || b.hp <= 0 || b.owner >= players_.size()) continue;
        if (standard_claim(b) == Claim::Post && !pigs())
            for (auto& [uid, u] : units_) {
                if (u.hp <= 0 || u.kind != UnitKind::Trader || u.toll_rest > 0 || u.owner >= players_.size() || friendly(u.owner, b.owner) || truce_holds(u.owner, b.owner) || distance(u.pos, b.pos) > kStandardPostM) continue;
                u.toll_rest = kStandardTollRest;
                players_[u.owner].bronze = std::max(0.0, players_[u.owner].bronze - 1.0);
                players_[b.owner].drachma += spartan_income(b.owner, kStandardTollDrachma);
                provoke(u.owner, b.owner);  // Corinth takes this as it takes any blow: its guards come for the Standard
            }
        uint8_t who = 255;
        if (foe_holds(b.owner, b.pos, kStandardReach, who)) {
            const bool sappers = doctrine_of(who) == 2;
            const float rate = sappers ? float(config_.doctrine.sapper_standard_pct) / 100.0f : 1.0f;
            if (sappers) players_[who].doctrine_tally += dt * (rate - 1.0f);
            b.held += dt * rate;
        } else {
            b.held = drained(b.held, dt);
        }
        // Its health is what is left of the hold, so every view shows the taking with the bar it already has.
        b.hp = std::max(1, int(std::lround(float(kStandardHp) * std::max(0.0f, 1.0f - b.held / kStandardHoldS))));
        if (b.held < kStandardHoldS) continue;
        b.hp = 0;
        Player& p = players_[b.owner];
        p.standards = std::max(0, p.standards - 1);
        provoke(b.owner, who);
        add_kleos(players_[who].faction, kKleosStandardKill, {"planted Standard taken", faction_of(b.owner)});
        pact_progress(who, PactTask::Standards);
        emit({Event::Type::StandardLost, b.id, b.owner, b.pos, {}, int(players_[who].faction)});
    }
}

bool Sim::all_standards_up() const {
    int up = 0;
    for (const auto& [id, b] : buildings_) up += b.kind == BuildingKind::Standard && b.hp > 0;
    return up >= kMaxStandards;
}

}  // namespace gorgo::game
