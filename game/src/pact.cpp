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
    if (pact_.state == PactState::Resting) {
        if (pact_.left > 0) return;
        pact_.state = PactState::Offered;
        pact_.kind = pact_.next;
        pact_.next = pact_.next == PactKind::Arms ? PactKind::Timber : PactKind::Arms;
        pact_.need = pact_.kind == PactKind::Arms ? c.arms_need : c.timber_need;
        pact_.done = 0;
        pact_.thebes_signed = pact_.athens_signed = false;
        pact_.left = c.offer_s;
        pact_event(kPactOffered);
        return;
    }
    if (pact_.left > 0) return;
    if (pact_.state == PactState::Offered) {
        pact_event(kPactLapsed);
        pact_.state = PactState::Resting;
        pact_.left = c.rest_s;
        return;
    }
    // Out of time. Whoever had it in their power to finish, and did not, is to blame.
    bool thebes_held_it_up;
    const int owed = pact_.need - pact_.done;
    if (pact_.kind == PactKind::Arms) {  // the Arms were forged and waiting: Thebes did not fetch them
        int waiting = 0;
        for (const auto& [id, b] : buildings_)
            if (b.kind == BuildingKind::Workshop && b.owner == athens->index && b.hp > 0) waiting += b.stock;
        thebes_held_it_up = waiting >= owed;
    } else {  // Thebes would not sell, or had no wood to spare
        thebes_held_it_up = !thebes->sells_timber || thebes->wood < double(config_.athens.timber_reserve + owed);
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
    add_kleos(Faction::Thebes, config_.pact.kleos);
    add_kleos(Faction::Athens, config_.pact.kleos);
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
