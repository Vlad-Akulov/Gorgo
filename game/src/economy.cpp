// The scarce economy: the cities start with two or three people, gather slowly and pay in small change, so every coin,
// and who the Spartan and the traders deliver to, matters. Prices live here; see docs/features/scarce-economy.md.
#include <algorithm>

#include "gorgo/game/sim.h"

namespace gorgo::game {

void apply_scarce(SimConfig& c) {
    c.start_bronze = 4;
    EconomyConfig& e = c.economy;
    e.tiered = true;
    e.start_wood = 4;
    e.base_bronze = 0.05f;          // never quite stuck: a lost town can buy a worker again in about a minute
    e.bronze_per_worker = 0.045f;   // about one silver every twenty-two seconds
    e.wood_per_worker = 0.04f;
    e.field_wood = 3;
    e.sawmill_bronze = 4;
    e.barracks_bronze = 5, e.barracks_wood = 4;
    e.pit_bronze = 9, e.pit_wood = 6;
    e.tower_bronze = 8, e.tower_wood = 8;
    e.forge_bronze = 5, e.forge_wood = 4;
    e.library_bronze = 5, e.library_wood = 3;
    e.house_bronze = 4, e.house_wood = 4;
    AthensConfig& a = c.athens;
    a.start_bronze = 4;
    a.library_silver = 8;
    a.house_silver = 8;
    c.stratagem.decree_silver = 8, c.stratagem.porters_silver = 5;
    // Corinth's blades at this scale: a city here holds a handful of silver, not hundreds.
    c.merchants.hire_cost = 12, c.merchants.cutthroat_hire = 7, c.merchants.poach_premium = 4;
    a.base_bronze = 0.05f;
    a.agora_cost = 6, a.farm_cost = 5, a.workshop_cost = 10;
    a.farm_price = 1, a.arm_price = 4, a.argo_price = 1, a.timber_price = 1, a.timber_reserve = 2;
    c.pact.forfeit = 5;
    a.dear_arm_price = 6, a.smuggled_arm_price = 8;  // small change, like everything else here
    c.tannery.pelt_price = 2;
    c.tannery.tannery_bronze = 4, c.tannery.tannery_wood = 3, c.tannery.athens_tannery_bronze = 6;
    c.adamant.price = 3;
    TradeConfig& t = c.trade;
    t.trader_buy_bronze = 1, t.port_bronze = 2, t.post_buy_price = 1;
    t.beacons.bronze_per_s = 0.1f;
    // Kleos for trade. Thebes score for what stands and the Spartan for what falls; these two seats have only their sales, and
    // the trade here is small, so each sale counts for more. All three are unplayed guesses (docs/features/scarce-economy.md).
    a.grain_per_kleos = 1;                // Athens: Grain sold, per Kleos
    a.arm_kleos = 4;                      // Athens: Kleos for each Arm sold to Thebes
    a.grain_weight = 1.25f;               // Athens: 4 Grain sold are 5 Kleos
    c.merchants.silver_per_kleos = 6;     // Merchants: Silver of profit per Kleos
    c.world_events.star_bronze /= 8;
    c.gods.lode_bronze /= 8;
    a.offering_silver = 25;               // a couple of minutes' saving: 80 was nearly all a city earns in seven
    c.merchants.goods_sell_bronze = std::max(1, c.merchants.goods_sell_bronze / 6);
}

UnitPrice Sim::price_of(UnitKind kind, bool athenian) const {
    if (!config_.economy.scarce) {
        const int cost = stats_of(kind).cost;
        const bool timber = !athenian && config_.economy.tiered && kind != UnitKind::Runner && is_fighter(kind);
        return {cost, timber ? cost / 3 : 0, kind == UnitKind::Ballista ? 1 : 0};
    }
    switch (kind) {
        case UnitKind::Worker: return {2, 0};
        case UnitKind::Runner: return {2, 0};
        case UnitKind::Slinger: return athenian ? UnitPrice{3, 0} : UnitPrice{3, 1};  // the archer
        case UnitKind::Shieldwall: return {1, 2};                                     // the spearman
        case UnitKind::Trader: return athenian ? UnitPrice{3, 0} : UnitPrice{2, 1};
        case UnitKind::Brute: return athenian ? UnitPrice{4, 0, 1} : UnitPrice{4, 3, 1};           // and a bar of adamantium
        case UnitKind::Drummer: return {4, 2};
        case UnitKind::Ballista: return {2, 4, 1};                                    // timber, and a bar of adamantium
        case UnitKind::Hoplite: return {3, 0};                                        // and one Arm
        case UnitKind::Priest: return {5, 0};
        default: return {stats_of(kind).cost, 0};
    }
}

}  // namespace gorgo::game
