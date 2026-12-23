// Pacts between the two cities (docs/features/pacts.md): a delivery one owes the other within a time, signed by both.
// Met, both gain Kleos; missed, whoever was holding it up pays the other.
#include <algorithm>

#include "gorgo/game/sim.h"

namespace gorgo::game {

namespace {
Player* city(std::vector<Player>& players, Faction f) {
    for (Player& p : players)
        if (p.faction == f) return &p;
    return nullptr;
}
}  // namespace

void Sim::tick_pact(float dt) {
    const PactConfig& c = config_.pact;
    Player* thebes = city(players_, Faction::Thebes);
    Player* athens = city(players_, Faction::Athens);
    if (!thebes || !athens) return;
    pact_.left -= dt;
    // A city's side is shut: Athens sell Thebes no Arms during an Arms pact, or Thebes keep their wood during a timber one.
    const bool athens_shut = (pact_.kind == PactKind::Arms && arms_policy() == ArmsPolicy::Refuse) || (pact_.kind == PactKind::Grain && grain_kept());
    const bool thebes_shut = pact_.kind == PactKind::Timber && !thebes->sells_timber;
    if (pact_.state == PactState::Offered) {  // a signature does not survive shutting that side
        if (athens_shut) pact_.athens_signed = false;
        if (thebes_shut) pact_.thebes_signed = false;
    }
    if (pact_.state == PactState::Resting) {
        if (pact_.left > 0) return;
        pact_.state = PactState::Offered;
        pact_.kind = pact_.next;
        pact_.next = PactKind((int(pact_.next) + 1) % 3);  // Arms, timber, Grain, and round again
        pact_.need = pact_.kind == PactKind::Arms ? c.arms_need : pact_.kind == PactKind::Timber ? c.timber_need : c.grain_need;
        pact_.done = 0;
        pact_.thebes_signed = pact_.athens_signed = false;
        pact_.left = c.offer_s;
        pact_event(kPactOffered);
        return;
    }
    // Shutting your side of a signed pact breaks it on the spot, so that nobody can reopen it just before the time runs out.
    const bool broken = pact_.state == PactState::Running && (athens_shut || thebes_shut);
    if (pact_.left > 0 && !broken) return;
    if (pact_.state == PactState::Offered) {
        pact_event(kPactLapsed);
        pact_.state = PactState::Resting;
        pact_.left = c.rest_s;
        return;
    }
    // Out of time. Whoever had it in their power to finish, and did not, is to blame.
    bool thebes_held_it_up = thebes_shut;
    const int owed = pact_.need - pact_.done;
    if (broken) {
    } else if (pact_.kind == PactKind::Arms) {  // the Arms were forged and waiting: Thebes did not fetch them
        int waiting = 0;
        for (const auto& [id, b] : buildings_)
            if (b.kind == BuildingKind::Workshop && b.owner == athens->index && b.hp > 0) waiting += b.stock;
        thebes_held_it_up = waiting >= owed;
    } else if (pact_.kind == PactKind::Grain) {  // the Grain stood on the Farms: Thebes did not come for it
        int standing = 0;
        for (const auto& [id, b] : buildings_)
            if (b.kind == BuildingKind::Farm && b.owner == athens->index && b.hp > 0) standing += b.stock;
        thebes_held_it_up = standing >= owed;
    } else {  // Thebes had no Sawmill to sell from, or no wood to spare
        bool mill = false;
        for (const auto& [id, b] : buildings_)
            mill |= b.kind == BuildingKind::Sawmill && b.owner == thebes->index && b.hp > 0 && b.build_left <= 0;
        thebes_held_it_up = !mill || thebes->wood < double(config_.athens.timber_reserve + owed);
    }
    Player& payer = thebes_held_it_up ? *thebes : *athens;
    Player& payee = thebes_held_it_up ? *athens : *thebes;
    const double fine = std::min(payer.bronze, double(c.forfeit));
    payer.bronze -= fine;
    payee.bronze += fine;
    pact_event(thebes_held_it_up ? kPactThebesPaid : kPactAthensPaid);
    pact_.state = PactState::Resting;
    pact_.left = c.rest_s;
}

// A delivery of this kind was made: it counts toward a running pact for it.
void Sim::pact_delivery(PactKind kind, int n) {
    if (pact_.state != PactState::Running || pact_.kind != kind) return;
    pact_.done = std::min(pact_.need, pact_.done + n);
    if (pact_.done < pact_.need) return;
    add_kleos(Faction::Thebes, config_.pact.kleos, KleosFrom::Pacts);
    add_kleos(Faction::Athens, config_.pact.kleos, KleosFrom::Pacts);
    pact_event(kPactMet);
    pact_.state = PactState::Resting;
    pact_.left = config_.pact.rest_s;
}

// Command::Type::Trade with building = kPactAct, from either city: sign the pact on offer.
CommandResult Sim::pact_command(uint8_t player_index) {
    const Faction f = players_[player_index].faction;
    if (pact_.state != PactState::Offered) return CommandResult::Invalid;
    bool& mine = f == Faction::Thebes ? pact_.thebes_signed : pact_.athens_signed;
    if (mine) return CommandResult::Ok;
    const bool shut = f == Faction::Athens ? (pact_.kind == PactKind::Arms && arms_policy() == ArmsPolicy::Refuse) || (pact_.kind == PactKind::Grain && grain_kept())
                                           : pact_.kind == PactKind::Timber && !players_[player_index].sells_timber;
    if (shut)
        return CommandResult::NotAllowed;  // open your side first
    mine = true;
    if (pact_.thebes_signed && pact_.athens_signed) {
        pact_.state = PactState::Running;
        pact_.left = config_.pact.run_s;
        pact_event(kPactSigned);
    }
    return CommandResult::Ok;
}

void Sim::pact_event(uint32_t what) {
    emit({Event::Type::Pact, uint32_t(pact_.kind), what, {}, {}, pact_.need});
}

}  // namespace gorgo::game
