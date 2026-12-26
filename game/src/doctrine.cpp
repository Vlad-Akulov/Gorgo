// Thebes' counter doctrines: scout the Spartan's habit, answer it with Arms. See athens.h (DoctrineConfig).
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"

namespace gorgo::game {

int Sim::threat() const {
    const DoctrineConfig& d = config_.doctrine;
    if (harvest_left_ > 0) return 4;  // the Gods have cursed the harvest
    if (has_merchants() && (merchant_.price_pct[2] > 100 || merchant_.price_pct[4] > 100 || merchant_.price_pct[5] > 100 || (merchant_.withheld & 0x30))) return 5;  // the Merchants are squeezing Thebes
    int standards = 0;
    for (const Player& p : players_)
        if (p.faction == Faction::Sparta) standards += p.standards;
    if (standards > 0) return 2;
    if (intel_[2] >= d.raid_threshold) return 3;
    if (intel_[0] >= d.ranged_threshold) return 1;
    return 0;
}

void Sim::tick_doctrine(float dt) {
    const float fade = std::max(0.0f, 1.0f - dt / config_.doctrine.intel_window_s);
    for (float& v : intel_) v *= fade;
    for (Player& p : players_) {
        if (p.faction != Faction::Thebes && p.faction != Faction::Athens) continue;
        if (p.doctrine == kPublicPorters && p.doctrine_left > 0) tick_porters(p, dt);
        if (p.doctrine_left > 0) {
            if (p.doctrine == 4) p.doctrine_tally += std::max(0.0f, harvest_left_), harvest_left_ = 0;  // Hecatomb: the gods are bought off
            p.doctrine_left -= dt;
            if (p.doctrine_left <= 0) end_doctrine(p);
        } else if (p.doctrine_cd > 0) {
            p.doctrine_cd = std::max(0.0f, p.doctrine_cd - dt);
        }
    }
}

void Sim::end_doctrine(Player& p) {
    emit({Event::Type::Doctrine, p.doctrine, p.index, {}, {}, 0});
    emit({Event::Type::DoctrineResult, p.doctrine, p.index, {}, {}, int(std::lround(p.doctrine_tally))});
    p.doctrine_left = 0, p.doctrine = 0, p.doctrine_cd = config_.doctrine.cooldown_s;
}

// Command::Type::Trade from a Theban player: building = the doctrine (1 Phalanx, 2 Sappers, 3 Hounds, 4 Hecatomb, 5 Smugglers).
CommandResult Sim::doctrine_command(uint8_t player_index, const Command& c) {
    Player& p = players_[player_index];
    if (c.building == kPactAct) return pact_command(player_index);
    if (c.building == kAskFireAct) return ask_fire(player_index);
    if (c.building == kHireGuardAct) return hire_guard(player_index, c.target.x == 1.0f);
    if (c.building == kPoachAct) return poach_guard(player_index, uint32_t(std::max(0.0f, c.target.x)));
    if (c.building == kOfferingAct) return offering(player_index);
    if (c.building == kRationsAct || c.building == kRationsAct + 1) {  // what becomes of Athenian Grain
        p.wants_rations = c.building == kRationsAct + 1;
        return CommandResult::Ok;
    }
    if (c.building >= kTimberAct && c.building < kTimberAct + 4) {  // who may buy our timber
        const uint32_t n = c.building - kTimberAct;
        const Faction buyer = n < 2 ? Faction::Athens : Faction::Merchants;
        const uint8_t bit = uint8_t(n < 2 ? 1 : 2), was = p.timber_refused;
        p.timber_refused = uint8_t((n & 1) ? was | bit : was & ~bit);
        if (p.timber_refused != was) emit({Event::Type::TimberRefused, uint32_t(buyer), p.index, {}, {}, int(n & 1)});
        return CommandResult::Ok;
    }
    if (c.building < 1 || c.building > 5) return CommandResult::Invalid;
    if (!may_order_city(player_index)) return CommandResult::Locked;  // doctrines are taken at the Library
    if (p.doctrine_left > 0 || p.doctrine_cd > 0) return CommandResult::QueueFull;
    if (p.arms < config_.doctrine.arms_cost) return CommandResult::CannotAfford;
    p.arms -= config_.doctrine.arms_cost;
    p.doctrine = uint8_t(c.building);
    p.doctrine_left = config_.doctrine.duration_s;
    p.doctrine_tally = 0;
    if (p.doctrine == 4) p.doctrine_tally = std::max(0.0f, harvest_left_), harvest_left_ = 0;
    emit({Event::Type::Doctrine, p.doctrine, p.index, {}, {}, 1});
    return CommandResult::Ok;
}

// Command::Type::Trade from Athens: building = the stratagem. The tally is what it did: Corinth's cargoes turned away
// (Decree), Grain carried (Porters).
CommandResult Sim::stratagem_command(uint8_t player_index, const Command& c) {
    Player& p = players_[player_index];
    const StratagemConfig& s = config_.stratagem;
    if (!may_order_city(player_index)) return CommandResult::Locked;
    if (p.doctrine_left > 0 || p.doctrine_cd > 0) return CommandResult::QueueFull;
    if (c.building == kArmsConvoy) {
        Player* thebes = nullptr;
        for (Player& q : players_)
            if (q.faction == Faction::Thebes) thebes = &q;
        if (!thebes || !trade_open(Faction::Athens, Faction::Thebes)) return CommandResult::NotAllowed;
        const int price = workshop_arm_price();
        const int n = config_.doctrine.arms_cost - thebes->arms;  // only what Thebes are short of for a doctrine
        int stored = 0;
        for (const auto& [id, b] : buildings_)
            if (b.kind == BuildingKind::Workshop && b.owner == player_index && b.hp > 0 && b.build_left <= 0) stored += b.stock;
        if (n <= 0) return CommandResult::Invalid;
        if (stored < n || thebes->bronze < double(n * price)) return CommandResult::CannotAfford;
        int left = n;
        Vec2 from{};
        for (auto& [id, b] : buildings_) {
            if (b.kind != BuildingKind::Workshop || b.owner != player_index || b.hp <= 0 || b.build_left > 0) continue;
            const int k = std::min(left, b.stock);
            b.stock -= k, left -= k;
            if (k > 0) from = b.pos;
        }
        thebes->arms += n;
        thebes->bronze -= double(n * price);
        p.bronze += double(n * price);
        athens_sale(0, n);
        pact_delivery(PactKind::Arms, n);
        emit({Event::Type::ArmsBought, 0, thebes->index, from, {}, price});
        p.doctrine_cd = config_.doctrine.cooldown_s;
        emit({Event::Type::Doctrine, kArmsConvoy, player_index, {}, {}, 1});
        return CommandResult::Ok;
    }
    if (c.building == kMegarianDecree && !has_merchants()) return CommandResult::NotAllowed;
    const int price = c.building == kMegarianDecree ? s.decree_silver : s.porters_silver;
    if (p.bronze < price) return CommandResult::CannotAfford;
    p.bronze -= price;
    p.doctrine = uint8_t(c.building);
    p.doctrine_left = config_.doctrine.duration_s;
    p.doctrine_tally = 0;
    p.porter_acc = 0;
    emit({Event::Type::Doctrine, p.doctrine, p.index, {}, {}, 1});
    return CommandResult::Ok;
}

// One Grain off each Farm: into a Workshop with room, or (while the market comes first) sold at the port.
void Sim::tick_porters(Player& p, float dt) {
    p.porter_acc += dt;
    if (p.porter_acc < config_.stratagem.porter_s) return;
    p.porter_acc = 0;
    for (auto& [id, farm] : buildings_) {
        if (farm.kind != BuildingKind::Farm || farm.owner != p.index || farm.hp <= 0 || farm.stock <= 0) continue;
        if (const uint32_t forge = hungry_forge(p.index, farm.pos)) {
            --farm.stock, ++buildings_.at(forge).input;
        } else if (p.market_first && port_.exists() && !world_event_active(WorldEventKind::SeaStorm)) {
            --farm.stock;
            city_port_sale(p.index, 1, true);
        } else {
            continue;
        }
        p.doctrine_tally += 1;
    }
}

bool Sim::decreed() const {
    for (const Player& p : players_)
        if (p.faction == Faction::Athens && p.doctrine_left > 0 && p.doctrine == kMegarianDecree) return true;
    return false;
}

bool Sim::smuggling() const {
    for (const Player& p : players_)
        if (p.faction == Faction::Thebes && p.doctrine_left > 0 && p.doctrine == 5) return true;
    return false;
}

}  // namespace gorgo::game
