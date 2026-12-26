// Corinth's loans to the cities (docs/features/loans.md).
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"

namespace gorgo::game {

CommandResult Sim::offer_loan(uint8_t lender, Faction to) {
    if (!config_.economy.scarce) return CommandResult::Invalid;
    const LoanConfig& c = config_.loan;
    Loan& l = loans_[to == Faction::Athens ? 1 : 0];
    for (const Player& q : players_) {
        if (q.faction != to) continue;
        if (!trade_open(to, Faction::Merchants)) return CommandResult::NotAllowed;
        if (config_.match_seconds - seconds_left_ < c.first_s || l.state != LoanState::None || l.left > 0) return CommandResult::OnCooldown;
        if (players_[lender].bronze < c.silver) return CommandResult::CannotAfford;
        l = {LoanState::Offered, c.owed, c.offer_s};
        emit({Event::Type::Loan, kLoanOffered, q.index, {}, {}, c.silver});
        return CommandResult::Ok;
    }
    return CommandResult::Invalid;  // nobody in that seat
}

CommandResult Sim::loan_reply(uint8_t player_index) {
    Player& p = players_[player_index];
    Loan& l = loans_[p.faction == Faction::Athens ? 1 : 0];
    if (l.state == LoanState::None) return CommandResult::Invalid;
    for (Player& lender : players_) {
        if (lender.faction != Faction::Merchants) continue;
        if (l.state == LoanState::Offered) {
            if (!trade_open(p.faction, Faction::Merchants)) return CommandResult::NotAllowed;
            if (lender.bronze < config_.loan.silver) return CommandResult::CannotAfford;
            lender.bronze -= config_.loan.silver;
            p.bronze += config_.loan.silver;
            l.state = LoanState::Running, l.left = config_.loan.run_s;
            emit({Event::Type::Loan, kLoanTaken, player_index, {}, {}, l.owed});
            return CommandResult::Ok;
        }
        if (p.bronze < l.owed) return CommandResult::CannotAfford;  // pay it all off early
        loan_paid(l, player_index, l.owed);
        return CommandResult::Ok;
    }
    return CommandResult::Invalid;
}

// `silver` of what the city holds goes to Corinth, against the debt.
void Sim::loan_paid(Loan& l, uint8_t city, int silver) {
    players_[city].bronze -= silver;
    l.owed -= silver;
    for (Player& p : players_)
        if (p.faction == Faction::Merchants) p.bronze += silver;
    if (l.owed > 0) return;
    merchant_.earned += config_.loan.owed - config_.loan.silver;
    add_kleos(Faction::Merchants, config_.loan.kleos, "loan repaid", KleosFrom::Trade);
    l = {LoanState::None, 0, config_.loan.rest_s};
    emit({Event::Type::Loan, kLoanPaid, city, {}, {}, config_.loan.kleos});
}

void Sim::repay_from_sale(uint8_t seller, int got) {
    if (seller >= players_.size() || got <= 0) return;
    const Faction f = players_[seller].faction;
    if (f != Faction::Thebes && f != Faction::Athens) return;
    Loan& l = loans_[f == Faction::Athens ? 1 : 0];
    if (l.state != LoanState::Running) return;
    const int take = std::min({(got + 1) / 2, l.owed, int(players_[seller].bronze)});
    if (take > 0) loan_paid(l, seller, take);
}

void Sim::loan_default(Loan& l, uint8_t city) {
    l.owed += (l.owed * config_.loan.penalty_pct + 99) / 100;
    l.state = LoanState::Defaulted, l.left = 0, l.collected = 0;
    emit({Event::Type::Loan, kLoanDefaulted, city, {}, {}, l.owed});
}

// Corinth pay the Spartan to make an example of a debtor in default.
void Sim::collect_debt(const Unit& u, uint8_t spartan) {
    const Faction f = players_[u.owner].faction;
    if (f != Faction::Thebes && f != Faction::Athens) return;
    Loan& l = loans_[f == Faction::Athens ? 1 : 0];
    if (l.state != LoanState::Defaulted || l.collected >= kCollectorMost) return;
    ++l.collected;
    pay_spartan(spartan, kCollectorDrachma, 0, "debt collected");
    emit({Event::Type::SceneryFound, 0, spartan, u.pos, {}, scenery_value(SiteKind::Collect, kCollectorDrachma)});
}

// Only the city that starts it: fighting back once Corinth has made them an enemy breaks nothing.
void Sim::caravan_struck(uint8_t city, uint8_t corinth) {
    if (city >= players_.size()) return;
    const Faction f = players_[city].faction;
    if (f != Faction::Thebes && f != Faction::Athens) return;
    Loan& l = loans_[f == Faction::Athens ? 1 : 0];
    if (l.state == LoanState::Running && stance(corinth, f) != Stance::Enemy) loan_default(l, city);
}

void Sim::tick_loans(float dt) {
    for (const Player& p : players_) {
        if (p.faction != Faction::Thebes && p.faction != Faction::Athens) continue;
        Loan& l = loans_[p.faction == Faction::Athens ? 1 : 0];
        if (l.state == LoanState::None) {
            l.left = std::max(0.0f, l.left - dt);
        } else if (l.state == LoanState::Offered) {
            if ((l.left -= dt) <= 0) l = {LoanState::None, 0, config_.loan.rest_s};
        } else if (l.state == LoanState::Running) {
            if ((l.left -= dt) > 0) continue;
            const int take = std::min(l.owed, int(p.bronze));  // the term is up: what the city holds is taken
            if (take > 0) loan_paid(l, p.index, take);
            if (l.state == LoanState::Running) loan_default(l, p.index);
        } else {  // in default: every whole Silver the city comes by goes to Corinth until it is paid
            const int take = std::min(l.owed, int(p.bronze));
            if (take > 0) loan_paid(l, p.index, take);
        }
    }
}

}  // namespace gorgo::game
