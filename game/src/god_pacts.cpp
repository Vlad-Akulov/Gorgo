// Pacts (docs/features/god-pacts.md): a task, and a boon that lasts the match once it is done.
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"
#include "sim_tuning.h"

namespace gorgo::game {

namespace {
bool plays(Faction f) { return f == Faction::Sparta || f == Faction::Thebes || f == Faction::Athens || f == Faction::Merchants; }
}  // namespace

int Sim::deal_progress(const Deal& d) const { return int(d.done); }

int Sim::boon(uint8_t player, PactBoon boon) const {
    if (player >= players_.size()) return 0;
    int sum = 0;
    for (const Blessing& b : blessings_)
        if (b.target == player && b.terms.boon == boon) sum += b.terms.amount;
    for (const BoonPrice& p : kBoonPrices)  // two pacts under way at once cannot pass the most a seat may hold
        if (p.boon == boon && p.who == players_[player].faction) return std::min(sum, p.most);
    return sum;
}

// The most of a task that can be asked now: what the board holds. 0: not asked at all.
int Sim::pact_most(uint8_t player, const TaskPrice& p) const {
    int room = p.most;
    switch (p.task) {
        case PactTask::Standards: {  // only while there is one to raze
            int standing = 0;
            for (const auto& [id, b] : buildings_) standing += b.kind == BuildingKind::Standard;
            room = standing;
            break;
        }
        case PactTask::Douse:  // only while a beacon burns
            room = int(std::count_if(beacons_.begin(), beacons_.end(), [](const Beacon& b) { return b.lit; }));
            break;
        case PactTask::Soldiers: {  // only once there is an army to cut into
            int soldiers = 0;
            for (const auto& [id, u] : units_)
                soldiers += u.hp > 0 && u.owner != player && is_fighter(u.kind);
            room = soldiers >= kPactMinSoldiers ? soldiers : 0;
            break;
        }
        case PactTask::Raise:
            if (players_[player].faction == Faction::Merchants) {  // caravans and blades have their own limits
                int caravans = 0;
                for (const auto& [id, u] : units_) caravans += u.owner == player && u.hp > 0 && u.kind == UnitKind::Trader;
                room = config_.merchants.max_caravans - caravans + config_.merchants.max_guards - merchant_.guards - int(returns_.size());
            }
            break;
        case PactTask::Relic:  // only while it is not already theirs
            room = relic_.id && relic_wait() <= 0 && relic_side() != players_[player].faction ? room : 0;
            break;
        case PactTask::Riddle: room = stones_.empty() ? 0 : room; break;
        case PactTask::Visit:
            room = std::any_of(sites_.begin(), sites_.end(), [](const Site& s) { return is_old_building(s.kind); }) ? room : 0;
            break;
        case PactTask::Apollo:
            room = std::any_of(shrines_.begin(), shrines_.end(), [](const auto& s) { return s.second.god == Favour::Apollo; }) ? room : 0;
            break;
        case PactTask::MineStandard: {  // he can still plant one, and a mine has none by it
            const Player& pl = players_[player];
            const bool can = pl.standards < tuning::kMaxStandards && std::any_of(nodes_.begin(), nodes_.end(), [&](const auto& n) {
                                 return std::none_of(buildings_.begin(), buildings_.end(), [&](const auto& b) {
                                     return b.second.kind == BuildingKind::Standard && distance(b.second.pos, n.second.pos) <= tuning::kStandardMineM;
                                 });
                             });
            room = can ? room : 0;
            break;
        }
        default: break;
    }
    return std::clamp(room, 0, p.most);
}

// The boon first, among those the seat can still take more of, then a task of the same worth. The Descent's task (the
// Labyrinth's treasures) needs a Labyrinth.
std::optional<PactTerms> Sim::roll_pact(uint8_t player) {
    if (player >= players_.size()) return std::nullopt;
    const Faction f = players_[player].faction;
    const auto draw = [&](size_t n) { return size_t(splitmix64(pact_rng_) % n); };
    std::vector<const BoonPrice*> boons;
    for (const BoonPrice& p : kBoonPrices)
        if (p.who == f && this->boon(player, p.boon) + p.step <= p.most) boons.push_back(&p);
    std::vector<const TaskPrice*> tasks;
    for (const TaskPrice& p : kTaskPrices)
        if (p.who == f && (p.task != PactTask::Loot || !portals_.empty()) && pact_most(player, p) > 0) tasks.push_back(&p);
    if (boons.empty() || tasks.empty()) return std::nullopt;
    const BoonPrice& b = *boons[draw(boons.size())];
    const float size = float(kPactPointsMin + 10 * int(draw((kPactPointsMax - kPactPointsMin) / 10 + 1)));
    PactTerms t;
    t.boon = b.boon;
    const auto amount_for = [&](float points) {
        return std::clamp(int(std::lround(points / b.points / float(b.step))) * b.step, b.step, b.most - this->boon(player, b.boon));
    };
    const TaskPrice& task = *tasks[draw(tasks.size())];
    t.task = task.task;
    const int most = pact_most(player, task);
    t.goal = std::clamp(int(std::lround(float(amount_for(size)) * b.points / task.points)), 1, most);
    if (t.goal >= 20) t.goal = (t.goal + 2) / 5 * 5;
    t.goal = std::min(t.goal, most);
    t.amount = amount_for(float(t.goal) * task.points);  // tasks come in bigger lumps than boons: the boon is matched to it
    return t;
}

void Sim::push_offer(uint8_t player, const PactTerms& terms, bool from_gods) {
    Deal d;
    d.row = new_id();
    d.terms = terms;
    d.target = player;
    d.from_gods = from_gods;
    d.left = config_.gods.deal_offer_s;
    deals_.push_back(d);
}

// A seat has at most one offer to answer, one of the Gods' pacts and one of the oracle's.
CommandResult Sim::deal_offer(Player& gods, uint32_t id) {
    if (id < kDealOffer || id >= kDealOffer + std::size(kPactSeats)) return CommandResult::Invalid;
    int target = -1;
    for (uint8_t i = 0; i < players_.size(); ++i)
        if (players_[i].faction == kPactSeats[id - kDealOffer]) { target = i; break; }
    if (target < 0) return CommandResult::Invalid;
    for (const Deal& d : deals_)
        if (d.target == target && d.from_gods) return CommandResult::Invalid;
    if (deal_cd_ > 0) return CommandResult::OnCooldown;
    if (gods.devotion < config_.gods.deal_cost) return CommandResult::CannotAfford;
    const std::optional<PactTerms> terms = roll_pact(uint8_t(target));
    if (!terms) return CommandResult::Invalid;
    gods.devotion -= config_.gods.deal_cost;
    deal_cd_ = config_.gods.deal_cooldown_s;
    // The Gods speak over the oracle: its unanswered offer gives way.
    deals_.erase(std::remove_if(deals_.begin(), deals_.end(), [&](const Deal& d) { return d.target == target && !d.active; }), deals_.end());
    push_offer(uint8_t(target), *terms, true);
    return CommandResult::Ok;
}

CommandResult Sim::deal_reply(uint8_t player, bool accept) {
    for (size_t i = 0; i < deals_.size(); ++i) {
        Deal& d = deals_[i];
        if (d.target != player || d.active) continue;
        if (!accept) {
            if (d.from_gods) add_devotion(config_.gods.deal_cost);  // refused: the Gods get their Devotion back
            else oracle_wait_[player] = config_.gods.pact_gap_s;
            end_deal(i);
            return CommandResult::Ok;
        }
        d.active = true;
        d.left = vow_s(d.terms.task);
        begin_quest(d);
        add_devotion(config_.gods.deal_taken_devotion);
        if (d.terms.task == PactTask::Loot) {  // taken at its word: down into the Labyrinth, whole
            if (Hero* h = hero_of(player); h && h->alive && !portals_.empty()) {
                h->pos = portals_.front().inside;
                h->vel = {};
                h->dash_left = 0;
                h->hp = hero_max_hp(player);
            }
        }
        return CommandResult::Ok;
    }
    return CommandResult::Invalid;
}

void Sim::pact_progress(uint8_t player, PactTask task, float n) {
    for (Deal& d : deals_)
        if (d.active && d.target == player && d.terms.task == task) d.done += n;
}

void Sim::complete_deal(size_t index) {
    const Deal d = deals_[index];
    const PactBoon boon = d.terms.boon;
    std::vector<std::pair<uint32_t, int>> before;
    for (const auto& [id, u] : units_)
        if (u.owner == d.target) before.push_back({id, unit_hp_bonus(u.owner, u.kind)});
    blessings_.push_back({d.row, d.terms, d.target});
    for (const auto& [id, bonus] : before)  // the new strength is felt at once
        if (Unit& u = units_.at(id); u.hp > 0) u.hp += unit_hp_bonus(u.owner, u.kind) - bonus;
    if (boon == PactBoon::Health)
        if (Hero* h = hero_of(d.target); h && h->alive) h->hp = hero_max_hp(d.target);
    add_devotion(d.from_gods ? config_.gods.deal_kept_devotion : config_.gods.oracle_kept_devotion);
    add_kleos(players_[d.target].faction, config_.gods.deal_kept_kleos, "god pact kept", KleosFrom::Pacts);
    if (!d.from_gods) oracle_wait_[d.target] = config_.gods.pact_gap_s;
    end_deal(index);
    finish_great_work(d);
}

// A missed pact of the Gods': the oath-breaker's own curse (the same ones the Gods cast by hand).
void Sim::apply_deal_wrath(const Deal& d) {
    const GodConfig& g = config_.gods;
    switch (players_[d.target].faction) {
        case Faction::Sparta: lame_left_ = std::max(lame_left_, g.lame_s); break;
        case Faction::Thebes: harvest_left_ = std::max(harvest_left_, g.harvest_s); break;
        case Faction::Athens: forge_wrath_left_ = std::max(forge_wrath_left_, g.harvest_s); break;
        default: market_left_ = std::max(market_left_, g.market_s); break;
    }
}

void Sim::end_deal(size_t index) {
    end_quest(deals_[index]);
    deals_.erase(deals_.begin() + std::ptrdiff_t(index));
}

// The oracle: every playing seat without a free pact hears of a fresh one.
void Sim::tick_oracle(float dt) {
    if (!config_.gods.oracle_pacts) return;
    if (config_.world_events.enabled && config_.world_events.take_turns) return;  // the nations take turns (great_works.cpp)
    for (uint8_t i = 0; i < players_.size() && i < 8; ++i) {
        if (!plays(players_[i].faction)) continue;
        bool busy = false;
        for (const Deal& d : deals_) busy |= d.target == i && (!d.active || !d.from_gods);
        if (busy || (oracle_wait_[i] -= dt) > 0) continue;
        if (const std::optional<PactTerms> terms = roll_pact(i)) push_offer(i, *terms, false);
    }
}

void Sim::tick_deals(float dt) {
    deal_cd_ = std::max(0.0f, deal_cd_ - dt);
    tick_quest_boons(dt);
    tick_oracle(dt);
    for (size_t i = deals_.size(); i-- > 0;) {
        Deal& d = deals_[i];
        d.left -= dt;
        if (d.active && d.terms.task == PactTask::Relic && relic_master() == int(d.target)) d.done += dt;  // kept, in all
        if (!d.active) {
            if (players_[d.target].bot) {  // a bot seat takes what it is offered
                deal_reply(d.target, true);
            } else if (d.left <= 0) {  // it lapsed
                if (d.from_gods) add_devotion(config_.gods.deal_cost);
                else oracle_wait_[d.target] = config_.gods.pact_gap_s;
                end_deal(i);
            }
            continue;
        }
        if (d.done >= float(d.terms.goal)) {
            complete_deal(i);
        } else if (d.left <= 0) {
            if (d.from_gods) apply_deal_wrath(d), add_devotion(config_.gods.deal_broken_devotion);
            else oracle_wait_[d.target] = config_.gods.pact_gap_s;
            end_deal(i);
        }
    }
}

// A sale of the seat's own (at the port, a post, or a ship home) pays more while Hermes' Road is theirs.
int Sim::sale_pay(uint8_t player, int pay) const { return pay * (100 + boon(player, PactBoon::SalesGold) + (favoured(player, Favour::Hermes) ? config_.trade.hermes_pct : 0)) / 100; }

}  // namespace gorgo::game
