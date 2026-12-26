// Hades, the trial layer (docs/features/hades.md). Every soldier of either city who falls waits there as a shade. The
// Spartan goes down, gathers them, and either leads them up to be bought back by their city or gives them to Hades.
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"

namespace gorgo::game {

namespace {
const Vec2 kShift{kMazeWorldX, 0};
const Vec2 kArrive = Vec2{hades::kArriveX, hades::kArriveY} + kShift;
const Vec2 kThrone = Vec2{hades::kThroneX, hades::kThroneY} + kShift;
constexpr size_t kShadesMax = 24;   // the oldest one waiting drifts away (guess)
constexpr int kLead = 6;            // how many the Spartan can lead at once (guess)
constexpr float kCallM = 2.5f, kFollowM = 1.6f, kShadeSpeed = 10.0f, kReachM = 3.0f;
}  // namespace

Vec2 hades_mouth(const GameMap& map) {
    const Vec2 from = map.has_start("sparta") ? map.start("sparta") : Vec2{map.world_width() * 0.5f, map.world_height() * 0.5f};
    const float toward = from.y < map.world_height() * 0.5f ? 1.0f : -1.0f;  // a short walk inland from his camp
    return map.nearest_walkable(from + Vec2{14.0f, 26.0f * toward});
}

void Sim::open_hades(Vec2 mouth) {
    if (!maze_) return;
    hades_mouth_ = mouth;
    hades_ids_ = reserve_ids(3);
    shades_.clear();
    const uint32_t hound = add_maze_beast(Vec2{hades::kHoundX, hades::kHoundY} + kShift, 2);
    beasts_[hound].hp *= 3;  // Cerberus
}

void Sim::add_shade(const Unit& u) {
    if (u.owner >= players_.size() || in_hades(u.pos)) return;
    // The sown cost nothing, so there is nothing to buy back; and under Hades' Commission he lets that city's dead go.
    if (u.sown || blessed(u.owner, PactBoon::Builders)) return;
    const Faction f = players_[u.owner].faction;
    if ((f != Faction::Thebes && f != Faction::Athens) || is_hired(u.kind)) return;
    if (shades_.size() >= kShadesMax) {
        const auto old = std::find_if(shades_.begin(), shades_.end(), [](const Shade& s) { return s.follows == 0; });
        if (old != shades_.end()) shades_.erase(old);
    }
    Shade s;
    s.id = new_id();
    s.owner = u.owner;
    s.kind = u.kind;
    const int n = shades_taken_++;  // spread over the meadow between the river and the throne
    s.rest = kShift + Vec2{float(hades::kX0) + 6.0f + float((n * 17) % 48), float(hades::kY0) + 12.0f + float((n * 11) % 26)};
    s.pos = s.rest;
    shades_.push_back(s);
}

void Sim::tick_hades(float dt) {
    for (Shade& s : shades_) {
        const Hero* leader = nullptr;
        if (s.follows) {
            const auto it = heroes_.find(s.follows);
            if (it != heroes_.end() && it->second.alive && in_hades(it->second.pos)) leader = &it->second;
            else s.follows = 0, s.pos = s.rest;  // he fell, or left without it
        }
        if (leader) {
            const float d = distance(s.pos, leader->pos);
            if (d > kFollowM) s.pos = s.pos + (leader->pos - s.pos) * (std::min(d - kFollowM, kShadeSpeed * dt) / d);  // the dead cross water and walls
            continue;
        }
        for (const auto& [hid, h] : heroes_) {
            if (!h.alive || !in_hades(h.pos) || distance(h.pos, s.pos) > kCallM) continue;
            const auto led = std::count_if(shades_.begin(), shades_.end(), [leader_id = hid](const Shade& o) { return o.follows == leader_id; });
            if (led < kLead) s.follows = hid;
        }
    }
}

// Use at Hades' places: the mouth above, the way up (where led shades are sold back), and the throne (where they are given).
bool Sim::use_hades(Hero& h) {
    const auto leave = [&](Vec2 to) {
        h.pos = to;
        h.vel = {};
        h.dash_left = 0;
    };
    if (!in_maze(h.pos)) {
        if (distance(h.pos, hades_mouth_) > kPortalReachM) return false;
        leave(kArrive);
        return true;
    }
    if (!in_hades(h.pos)) return false;
    if (distance(h.pos, kThrone) <= kReachM) {
        const auto given = std::remove_if(shades_.begin(), shades_.end(), [&](const Shade& s) { return s.follows == h.id; });
        const int n = int(shades_.end() - given);
        shades_.erase(given, shades_.end());
        if (n > 0) award_kleos(Faction::Sparta, n, "Hades: dead led out");
        return true;
    }
    if (distance(h.pos, kArrive) > kReachM) return false;
    // Up into the light: each city buys back what it can pay for, at half what the soldier cost to raise.
    for (auto it = shades_.begin(); it != shades_.end();) {
        if (it->follows != h.id) {
            ++it;
            continue;
        }
        Player& city = players_[it->owner];
        const bool athenian = city.faction == Faction::Athens;
        const int ransom = std::max(1, price_of(it->kind, athenian).silver / 2);
        if (city.bronze >= ransom && population(it->owner) < population_cap(it->owner)) {
            city.bronze -= ransom;
            players_[h.owner].drachma += ransom;
            const Vec2 home = map_->start(athenian ? "athens" : "thebes");
            spawn_unit(it->owner, it->kind, home + Vec2{float(shades_taken_ % 5) - 2.0f, 6.0f});
            it = shades_.erase(it);
        } else {
            it->follows = 0, it->pos = it->rest;  // nobody will pay: it goes back to wait
            ++it;
        }
    }
    leave(hades_mouth_);
    return true;
}

}  // namespace gorgo::game
