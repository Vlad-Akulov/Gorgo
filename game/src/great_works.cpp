// The nations' turns and their great works (docs/features/great-works.md). World events and the nations take turns:
// after each event one seat is offered a pact, in a fixed order round the table. A nation's first turns bring its great
// works: a heavy price for a power that lasts the match.
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"

namespace gorgo::game {

namespace {
struct Work {
    Faction who;
    PactTask task;
    PactBoon boon;
};
constexpr Work kWorks[] = {
    {Faction::Thebes, PactTask::ShrineWood, PactBoon::Builders},
    {Faction::Thebes, PactTask::Sacrifice, PactBoon::SureBolts},
};
}  // namespace

// The far shrine is the one nearest the map's bottom left; the sacrifice is made on the open ground before Athens.
Vec2 Sim::work_site(PactTask task) const {
    if (task == PactTask::Sacrifice) {
        const Vec2 camp = map_->has_start("athens") ? map_->start("athens") : map_->start("thebes");
        return map_->nearest_walkable(camp + Vec2{0.0f, 20.0f});
    }
    Vec2 best{};
    float score = 1e30f;
    for (const auto& [id, s] : shrines_)
        if (s.pos.x - s.pos.y < score) score = s.pos.x - s.pos.y, best = s.pos;
    return best;
}

bool Sim::offer_great_work(uint8_t player) {
    if (player >= players_.size() || player >= 8) return false;
    std::vector<int> open;
    for (int i = 0; i < int(std::size(kWorks)); ++i) {
        const Work& w = kWorks[i];
        if (w.who != players_[player].faction || (works_offered_[player] & (1 << i))) continue;
        if (w.task == PactTask::ShrineWood && (shrines_.empty() || !config_.economy.tiered)) continue;
        open.push_back(i);
    }
    if (open.empty()) return false;
    const int pick = open[std::min(open.size() - 1, size_t(world_rand() * float(open.size())))];
    works_offered_[player] = uint8_t(works_offered_[player] | (1 << pick));
    PactTerms t;
    t.task = kWorks[pick].task;
    t.boon = kWorks[pick].boon;
    t.goal = t.task == PactTask::ShrineWood ? config_.world_events.shrine_wood : config_.world_events.sacrifice_brutes;
    t.amount = 1;  // there or not: the boon has no size
    push_offer(player, t, false);
    return true;
}

// The next seat in the order that has nothing on offer or under way: its great work, or else a pact.
void Sim::nation_turn() {
    if (turn_order_.empty()) {
        for (uint8_t i = 0; i < players_.size() && i < 8; ++i)
            for (Faction f : kPactSeats)
                if (players_[i].faction == f) turn_order_.push_back(i);
        for (size_t i = turn_order_.size(); i > 1; --i) std::swap(turn_order_[i - 1], turn_order_[std::min(i - 1, size_t(world_rand() * float(i)))]);
    }
    for (size_t tries = 0; tries < turn_order_.size(); ++tries) {
        const uint8_t seat = turn_order_[turns_taken_++ % turn_order_.size()];
        if (std::any_of(deals_.begin(), deals_.end(), [&](const Deal& d) { return d.target == seat; })) continue;
        if (offer_great_work(seat)) return;
        if (const std::optional<PactTerms> terms = roll_pact(seat)) push_offer(seat, *terms, false);
        return;
    }
}

// Wood is carried up by whoever stands at the shrine; Brutes who reach the altar are taken.
void Sim::tick_great_works(float dt) {
    const WorldEventConfig& c = config_.world_events;
    for (Deal& d : deals_) {
        if (!d.active || (d.terms.task != PactTask::ShrineWood && d.terms.task != PactTask::Sacrifice)) continue;
        const Vec2 site = work_site(d.terms.task);
        for (auto& [id, u] : units_) {
            if (u.owner != d.target || u.hp <= 0 || distance(u.pos, site) > c.work_reach || d.done >= float(d.terms.goal)) continue;
            if (d.terms.task == PactTask::Sacrifice) {
                if (u.kind != UnitKind::Brute) continue;
                u.hp = 0;  // given, not lost: nothing comes back for it
                d.done += 1.0f;
            } else if (u.kind == UnitKind::Worker || u.kind == UnitKind::Trader) {
                Player& p = players_[d.target];
                const double give = std::min({p.wood, double(c.shrine_wood_per_s * dt), double(float(d.terms.goal) - d.done)});
                if (give <= 0) continue;
                p.wood -= give;
                d.done += float(give);
                if (float(d.terms.goal) - d.done < 0.01f) d.done = float(d.terms.goal);
            }
        }
    }
}

// What a finished work leaves standing. (The Builders' Road is a trade post as well as a boon.)
void Sim::finish_great_work(const Deal& d) {
    if (d.terms.task != PactTask::ShrineWood) return;
    TradePost post;
    post.id = new_id();
    post.pos = map_->nearest_walkable(work_site(d.terms.task) + Vec2{10.0f, 0.0f});
    post.stock = config_.trade.post_stock_cap / 2;
    posts_.push_back(post);
}

// The Builders' Road: a Theban who falls gives back what they cost.
void Sim::refund(const Unit& u) {
    if (u.owner >= players_.size() || !blessed(u.owner, PactBoon::Builders)) return;
    const UnitPrice price = price_of(u.kind, false);
    Player& p = players_[u.owner];
    p.bronze += double(price.silver);
    p.wood += double(price.wood);
    p.adamant = std::min(15, p.adamant + price.adamant);
}

float Sim::reach_of(const Unit& u) const {
    return stats_of(u.kind).reach * (u.kind == UnitKind::Ballista && blessed(u.owner, PactBoon::SureBolts) ? 2.0f : 1.0f);
}

}  // namespace gorgo::game
