// Bounty beasts, the relic and the riddle (objectives.h).
#include <algorithm>
#include <cmath>
#include <iterator>

#include "gorgo/game/sim.h"
#include "sim_tuning.h"

namespace gorgo::game {

using namespace tuning;

namespace {
constexpr float kRightBeside = 8.0f;  // a monster turns on anyone this close, wherever they stand
constexpr float kSettledRadius = 30.0f;
constexpr float kWorkedRadius = 15.0f;
constexpr float kStartClear = 70.0f;     // a beast never appears this near a side's starting ground
constexpr float kUnseenFrom = 60.0f;     // nor this near a Spartan
constexpr float kUnseenTown = 60.0f, kUnseenUnit = 40.0f;  // nor where a city is likely to be looking
constexpr float kHopMin = 40.0f, kHopMax = 140.0f;         // a leg of its wandering: long hops would all cross the middle
constexpr float kWanderPace = 1.6f;      // of the pacing speed, for one crossing the map
constexpr float kWanderStuck = 60.0f;    // seconds without reaching the next corner of its way before it picks another
uint32_t scatter(uint32_t x) {  // splitmix-like, the same everywhere
    x = (x ^ (x >> 16)) * 0x45d9f3bu;
    x = (x ^ (x >> 16)) * 0x45d9f3bu;
    return x ^ (x >> 16);
}
}

// Beasts have no country of their own: unless a match names spots for them, they turn up anywhere out in the wilds.
bool Sim::roams_free(const Beast& b) const {
    return !b.summoned && config_.objectives.beast_roam_radius > 0 && config_.objectives.beast_spots.empty() && !(maze_ != nullptr && in_maze(b.home));
}

Vec2 Sim::wild_spot(uint32_t salt, Vec2 otherwise, bool appearing) const {
    for (uint32_t i = 0; i < 64; ++i) {
        const uint32_t h = scatter(config_.weapon_seed * 2654435761u + salt * 40503u + i * 97u + 1u);
        const Vec2 p{float(h & 0xFFFFu) / 65536.0f * map_->world_width(), float(h >> 16) / 65536.0f * map_->world_height()};
        if (!map_->walkable(p) || settled(p) || (shop_open() && distance(p, shop_.pos) < 25.0f)) continue;
        if (!appearing && (distance(p, otherwise) < kHopMin || distance(p, otherwise) > kHopMax)) continue;  // the next leg
        bool clear = true;
        for (const char* side : {"sparta", "thebes", "athens"})
            clear = clear && (!map_->has_start(side) || distance(p, map_->start(side)) > kStartClear);
        if (appearing) {  // out of everyone's sight
            for (const auto& [id, hero] : heroes_) clear = clear && (!hero.alive || distance(p, hero.pos) > kUnseenFrom);
            for (const auto& [id, b] : buildings_) clear = clear && (b.hp <= 0 || distance(p, b.pos) > kUnseenTown);
            for (const auto& [id, u] : units_) clear = clear && (u.hp <= 0 || distance(p, u.pos) > kUnseenUnit);
        }
        if (clear && !map_->find_path(map_->start("sparta"), p).empty()) return p;  // somewhere that can be walked to
    }
    return otherwise;
}

void Sim::init_objectives() {
    const ObjectiveConfig& c = config_.objectives;
    const float w = map_->world_width(), h = map_->world_height();
    std::vector<Vec2> beasts = c.beast_spots;
    const bool anywhere = beasts.empty() && c.beast_roam_radius > 0;
    if (beasts.empty()) {
        const Vec2 frac[] = {{0.15f, 0.8f}, {0.85f, 0.8f}, {0.3f, 0.62f}, {0.7f, 0.6f}, {0.5f, 0.74f}, {0.1f, 0.55f}};
        for (int i = 0; i < c.beast_count && i < 6; ++i) beasts.push_back({frac[i].x * w, frac[i].y * h});
    }
    for (const Vec2& s : beasts) {
        Beast b;
        b.id = new_id();
        b.home = b.pos = map_->nearest_walkable(s);
        if (anywhere) b.home = b.pos = wild_spot(b.id, b.pos);
        b.kind = uint8_t(beasts_.size() % 4);
        if (anywhere) b.kind = kWildKinds[((config_.weapon_seed ? scatter(config_.weapon_seed + 7u) : 0u) + beasts_.size()) % std::size(kWildKinds)];  // no two alike
        b.hp = beast_max_hp(b.kind);
        b.angle = float(beasts_.size()) * 1.7f;
        beasts_[b.id] = b;
    }
    if (c.relic_enabled) {
        relic_.id = new_id();
        relic_.home = relic_.pos = map_->nearest_walkable(c.has_relic_spot ? c.relic_spot : Vec2{0.9f * w, 0.5f * h});
    }
    if (c.riddle_enabled) {
        std::vector<Vec2> spots = c.riddle_spots;
        if (spots.size() != 3) {
            const Vec2 o = {0.12f * w, 0.62f * h};
            spots = {o, o + Vec2{7.0f, 4.0f}, o + Vec2{14.0f, -1.0f}};
        }
        for (int i = 0; i < 3; ++i) {
            Stone s;
            s.id = new_id();
            s.pos = map_->nearest_walkable(spots[size_t(i)]);
            s.order = i + 1;
            stones_.push_back(s);
        }
    }
}

void Sim::summon_beast(Vec2 at) {
    Beast b;
    b.id = new_id();
    b.home = b.pos = at;
    b.kind = uint8_t(b.id % 4);
    b.hp = beast_max_hp(b.kind);
    b.summoned = true;
    beasts_[b.id] = b;
}

uint32_t Sim::add_maze_beast(Vec2 at, uint8_t kind) {
    Beast b;
    b.id = new_id();
    b.home = b.pos = at;
    b.kind = kind;
    b.hp = beast_max_hp(kind);
    if (kind == kHydra) grow_hydra(b);
    b.angle = float(beasts_.size()) * 1.7f;
    beasts_[b.id] = b;
    return b.id;
}

void Sim::reset_maze_beast(uint32_t id, Vec2 at) {
    const auto it = beasts_.find(id);
    if (it == beasts_.end()) return;
    Beast b;
    b.id = id;
    b.home = b.pos = at;
    b.kind = it->second.kind;
    b.hp = beast_max_hp(b.kind);
    b.angle = it->second.angle;
    it->second = b;
}

void Sim::wake_sown(uint32_t id, Vec2 at) {
    reset_maze_beast(id, at);
    if (const auto it = beasts_.find(id); it != beasts_.end()) it->second.sown = true, it->second.rush_cd = 1.2f;
}

void Sim::sleep_sown(uint32_t id) {
    if (const auto it = beasts_.find(id); it != beasts_.end())
        it->second.sown = true, it->second.hp = 0, it->second.pile = 0, it->second.chasing = false;
}

void Sim::revive_boss() {
    boss_.alive = true, boss_.respawn = 0;
    boss_.hp = config_.objectives.minotaur_hp + 100 * std::min(boss_.deaths, 5);
}

void Sim::set_maze_map(std::shared_ptr<const GameMap> maze) {
    maze_ = std::move(maze);
    for (auto& [id, b] : beasts_)  // a beast that had wandered into a hallway must not end up inside the rock
        if (in_maze(b.home) && !b.chasing) b.pos = b.home;
    for (auto& [id, u] : units_) {  // the same for units down there: out of the rock, and a new way found
        if (!in_maze(u.pos)) continue;
        if (!open_at(u.pos)) u.pos = nearest_open(u.pos);
        u.path.clear(), u.path_index = 0, u.repath_in = 0;
    }
}

void Sim::heal_hero(uint32_t hero_id) {
    if (auto it = heroes_.find(hero_id); it != heroes_.end() && it->second.alive) it->second.hp = hero_max_hp(it->second.owner);
}

void Sim::mend_hero(uint32_t hero_id, int hp) {
    if (auto it = heroes_.find(hero_id); it != heroes_.end() && it->second.alive) it->second.hp = std::min(it->second.hp + hp, hero_max_hp(it->second.owner));
}

void Sim::pay_spartan(uint8_t player, int drachma, int kleos, KleosWhy why, KleosFrom from) {
    if (player >= players_.size()) return;
    players_[player].drachma += spartan_income(player, drachma);
    gods_share(drachma);
    add_kleos(players_[player].faction, kleos, why, from);
}

void Sim::pay_maze_loot(uint32_t row_id, uint8_t player, int drachma, int kleos, int goods, bool adamantium, bool deed, KleosWhy why) {
    if (deed) pact_progress(player, PactTask::Loot);
    if (player >= players_.size()) return;
    pay_spartan(player, drachma, 0, why);
    carry_prize(player, kleos, why.what);
    players_[player].goods += goods;
    if (adamantium) players_[player].adamant = std::min(15, players_[player].adamant + config_.adamant.per_vault);
    const Hero* h = hero_of(player);
    emit({Event::Type::ObjectiveDone, row_id, player, h ? h->pos : Vec2{}, {}, drachma});
}

void Sim::maze_find(uint32_t row_id, uint8_t player) {
    pact_progress(player, PactTask::Loot);
    if (player >= players_.size()) return;
    const Hero* h = hero_of(player);
    emit({Event::Type::ObjectiveDone, row_id, player, h ? h->pos : Vec2{}, {}, 0});
}

void Sim::tick_objectives(float dt) {
    tick_boss(dt);
    const ObjectiveConfig& c = config_.objectives;
    // ---- beasts
    if (!hydra_come_ && c.hydra_at > 0 && c.beast_count > 0 && config_.match_seconds - seconds_left_ >= c.hydra_at * config_.match_seconds) wake_hydra();
    for (auto& [id, b] : beasts_) {
        if (b.feast || b.brood || (b.prize && b.prize != kPrizeSwarm)) continue;  // Circe's feeding monsters and Typhon's runners move to their own rules
        if (b.hp <= 0) {
            if (b.sown) continue;
            b.respawn -= dt;
            if (b.respawn <= 0) {
                if (roams_free(b)) {  // back somewhere else, and as something else
                    b.home = wild_spot(b.id + uint32_t(tick_count_), b.home);
                    b.kind = kWildKinds[scatter(config_.weapon_seed + b.id + uint32_t(tick_count_)) % std::size(kWildKinds)];
                }
                b.hp = beast_max_hp(b.kind), b.pos = b.home, b.respawn = 0, b.chasing = false;
                b.rock_left = b.flee_left = b.stare = 0, b.quills = 0, b.loot_drachma = b.loot_pelts = 0;
                b.pile = 0, b.risen = false, b.alt = 0;
                b.path.clear();
                b.rest = 0;
            }
            continue;
        }
        if (distance(b.seen, b.pos) > 4.0f) b.seen = b.pos;
        else b.seen = b.seen + (b.pos - b.seen) * std::min(1.0f, dt / 0.15f);
        b.bite_cd = std::max(0.0f, b.bite_cd - dt);
        b.raiding = std::max(0.0f, b.raiding - dt);
        b.grudge = std::max(0.0f, b.grudge - dt);
        if (b.kind == kHydra) tick_hydra_heads(b, dt);
        if (b.pile > 0) {
            tick_pile(b, dt);
            continue;
        }
        for (const auto& [hid, h] : heroes_) {  // the Spartan walking into it shoulders it back, so he is never looking out from inside
            const float d = distance(h.pos, b.pos);
            const float body = b.size * beast_kind(b.kind).body;
            if (!h.alive || d >= body || b.rush_left > 0 || b.alt >= 2 || in_maze(h.pos) != in_maze(b.pos)) continue;
            const Vec2 away = d > 0.01f ? normalized(b.pos - h.pos) : Vec2{1, 0};
            b.pos = slide(b.pos, away * std::min(body - d, kBeastYield * dt), beast_girth(b));
        }
        Hero* prey = nullptr;
        const BeastKind& bk = beast_kind(b.kind);
        float best = c.beast_aggro * bk.aggro * (rouse_left_ > 0 ? config_.gods.rouse_aggro_mult : 1.0f);
        const bool below = maze_ != nullptr && in_maze(b.home);  // a Labyrinth room's beast: its own walls and prey
        const bool free = roams_free(b);
        const float leash = c.beast_leash * (rouse_left_ > 0 ? config_.gods.rouse_aggro_mult : 1.0f);
        // Roused beasts look no farther than usual for those the Gods are sparing.
        const auto unroused = [&](uint8_t owner, Vec2 at, float d) {
            return rouse_left_ > 0 && gods_spare(owner) && (d >= c.beast_aggro * bk.aggro || (!free && distance(at, b.home) >= c.beast_leash));
        };
        for (auto& [hid, h] : heroes_) {
            if (!h.alive || h.shield > 0 || in_maze(h.pos) != below || favoured(h.owner, Favour::Artemis)) continue;
            const float d = distance(h.pos, b.pos);
            if (below && d > 0.1f && sight(b.pos, (h.pos - b.pos) * (1.0f / d), d) < d - 0.1f) continue;  // not through walls
            if (unroused(h.owner, h.pos, d)) continue;
            if (d < best && (free || distance(h.pos, b.home) < leash)) best = d, prey = &h;
        }
        // Every side's units are prey too: the nearest of hero or unit wins.
        Unit* meat = nullptr;
        for (auto& [uid, u] : units_) {
            if (in_maze(u.pos) != below || u.hp <= 0 || favoured(u.owner, Favour::Artemis) || fire_wards(u) || untouchable(u)) continue;
            if (!below && free && config_.match_seconds - seconds_left_ < c.beast_peace_s) continue;  // the cities get their start in peace
            const float d = distance(u.pos, b.pos);
            // It does not come looking among buildings and mines, but whoever is right beside it there is fair game.
            if (!below && d > kRightBeside && settled(u.pos)) continue;
            if (below && d > 0.1f && sight(b.pos, (u.pos - b.pos) * (1.0f / d), d) < d - 0.1f) continue;
            if (unroused(u.owner, u.pos, d)) continue;
            if (d < best && (free || distance(u.pos, b.home) < leash)) best = d, meat = &u, prey = nullptr;
        }
        // Hurt, it goes for whoever did it: past its usual range and leash, into town, and in spite of anything that
        // would otherwise keep it off them.
        Hero* sore_hero = nullptr;
        Unit* sore_unit = nullptr;
        beast_foe(b, sore_hero, sore_unit);
        if (sore_hero || sore_unit) {
            prey = sore_hero, meat = sore_unit;
            best = distance(prey ? prey->pos : meat->pos, b.pos);
        }
        b.chasing = prey != nullptr || meat != nullptr;
        if (b.kind == kHydra) {
            tick_hydra_attacks(b, prey, meat, dt);  // and it walks on as they swing
        } else if (b.kind == kSpartos) {
            if (tick_spartos(b, prey, meat, dt)) continue;
        } else if (beast_flies(b.kind)) {
            if (tick_flier(b, prey, meat, dt)) continue;
        } else if (b.kind == kChimera || b.kind == kManticore || b.kind == kCyclops) {
            if (tick_monster_move(b, prey, meat, dt)) continue;
        } else if (!below && tick_beast_rush(b, prey, dt)) {
            continue;
        }
        Vec2 target;
        float speed;
        const int bite = int(float(c.beast_bite) * bk.bite) * (world_event_active(WorldEventKind::BloodMoon) ? config_.world_events.moon_bite_pct : 100) / 100;
        if (prey || meat) {
            b.path.clear();
            target = prey ? prey->pos : meat->pos, speed = c.beast_chase_speed * bk.speed;
            // A wolf circles the Spartan between darts. A flier circles whatever it hunts between swoops, and draws off
            // from anything right under it: it needs the run-up, and hung overhead it could be neither hurt nor hurt.
            const bool circles = beast_flies(b.kind) ? best < 9.0f && (b.rush_cd > 0.3f || best < 3.5f)
                                                     : prey && b.kind == 1 && best < 9.0f && best > 0.5f;  // (it never settles in front of him: its darts are its bite)
            // The manticore keeps its distance and shoots: it gives ground until he is on it.
            const bool shoots = b.kind == kManticore && !below && best < 11.0f && best > beast_stand(b.kind);
            if (shoots) target = best < 8.0f ? b.pos + normalized(b.pos - target) * 4.0f : b.pos;
            if (circles && !below) {
                const Vec2 at = target;
                const Vec2 out = best > 0.1f ? (b.pos - at) * (1.0f / distance(b.pos, at)) : Vec2{1, 0};
                target = at + Vec2{out.x * 0.76f - out.y * 0.65f, out.x * 0.65f + out.y * 0.76f} * 5.5f;
            }
            if (b.kind != kHydra && !beast_flies(b.kind) && best <= std::max(c.beast_reach, b.size * (prey && b.kind != 1 ? beast_stand(b.kind) : bk.body) + 0.3f) && b.bite_cd <= 0) {
                b.bite_cd = c.beast_bite_period;
                if (prey) hurt_hero(prey->id, bite, 0);  // an animal's kill gives Thebes nothing
                else bite_unit(b, *meat, bite);
            }
        } else if (below || c.beast_roam_radius <= 0) {
            b.angle += 0.4f * dt;
            target = b.home + Vec2{std::cos(b.angle), std::sin(b.angle)} * (below ? 3.0f : c.beast_pace_radius);
            speed = c.beast_pace_speed;
        } else {
            target = roam_target(b, dt);
            speed = c.beast_pace_speed * (free ? kWanderPace : 1.0f);
        }
        // Fresh from a blow at the Spartan it draws back to where he can see it, unless a charge has left it spent.
        const bool recoils = prey && !beast_flies(b.kind) && b.kind != kHydra && b.kind != 1 && best < beast_stand(b.kind) - 0.2f && best > 0.1f &&
                             b.bite_cd > c.beast_bite_period - 0.6f;
        if (recoils) target = b.pos + normalized(b.pos - prey->pos) * 4.0f, speed = 4.0f;
        const float halt = b.size * (prey && b.kind != 1 ? beast_stand(b.kind) : bk.body);
        Vec2 d = target - b.pos;
        float len = length(d);
        // A straight line may end in a mountain, a river or a crag the Gods raised: go round it.
        if (!below && (prey || meat) && len > 1.0f && !(b.kind == kManticore && best < 11.0f) && !recoils) {
            bool blocked = false;
            for (float t = 1.0f; t < std::min(len, 24.0f) && !blocked; t += 1.0f) blocked = !map_->walkable(b.pos + d * (t / len));
            if (blocked)
                for (const Vec2 step : map_->find_path(b.pos, target))
                    if (distance(step, b.pos) > 0.3f) {
                        d = step - b.pos, len = length(d);
                        break;
                    }
        }
        speed *= god_pace(255) * chill_pace(b.chill) * field_pace(b.pos, 255);
        if (len > 0.05f && !((prey || meat) && !recoils && !beast_flies(b.kind) && best <= halt)) b.pos = slide(b.pos, d * (std::min(len, speed * dt) / len), beast_girth(b));
        // caught on a corner of the land while wandering (stopped, or sliding to and fro): choose another way
        if (!free || b.chasing || b.path_index >= b.path.size()) {
            b.snagged = 0, b.anchor = b.pos;
        } else if ((b.snagged += dt) >= 5.0f) {
            if (distance(b.anchor, b.pos) < 4.0f) b.path.clear(), b.rest = 0;
            b.snagged = 0, b.anchor = b.pos;
        }
    }
    for (auto it = beasts_.begin(); it != beasts_.end();) it = ((it->second.summoned || it->second.kind == kHydra) && it->second.hp <= 0) ? beasts_.erase(it) : std::next(it);
    tick_riddle(dt);
}

// Where a wandering beast is heading now: a path to some spot in its country, a short rest, then another.
Vec2 Sim::roam_target(Beast& b, float dt) {
    const bool free = roams_free(b);
    while (b.path_index < b.path.size() && distance(b.pos, b.path[b.path_index]) < 1.0f) ++b.path_index, b.rest = 0;
    if (b.path_index < b.path.size()) {
        // stuck against something for long enough: think again
        b.rest -= dt;
        if (b.rest > -(free ? kWanderStuck : 20.0f)) return b.path[b.path_index];
        b.path.clear();
    }
    if (b.rest > 0) {
        b.rest -= dt;
        return b.pos;
    }
    const uint32_t h = (b.id * 2654435761u) ^ (++b.roams * 40503u * 2246822519u);
    const float angle = float(h % 6283u) / 1000.0f;
    const float reach = config_.objectives.beast_roam_radius * (0.35f + 0.65f * float((h >> 13) % 1000u) / 1000.0f);
    const Vec2 goal = free ? wild_spot(b.id * 131u + b.roams, b.pos, false) : b.home + Vec2{std::cos(angle), std::sin(angle)} * reach;
    b.path.clear();
    b.path_index = 0;
    b.rest = float(1 + (h >> 23) % 3u);
    if (!map_->walkable(goal) || (shop_open() && distance(goal, shop_.pos) < 25.0f)) return b.pos;
    if (settled(goal)) return b.pos;  // they keep to the wilds
    b.path = map_->find_path(b.pos, goal);
    return b.pos;
}

bool Sim::settled(Vec2 p) const {
    for (const auto& [id, b] : buildings_)
        if (b.hp > 0 && b.kind != BuildingKind::Standard && distance(p, b.pos) < kSettledRadius) return true;
    for (const auto& [id, n] : nodes_)
        if (distance(p, n.pos) < kWorkedRadius) return true;  // miners are a crowd of their own
    return false;
}

// A bitten fighter that is not under orders to march turns on the beast.
void Sim::bite_unit(const Beast& b, Unit& u, int damage) {
    damage_unit(u, damage, 255);
    if (!is_fighter(u.kind))
        if (const auto it = beasts_.find(b.id); it != beasts_.end()) it->second.raiding = kBeastRaidS;
    const bool fights = is_fighter(u.kind) && u.kind != UnitKind::Drummer;
    if (u.hp <= 0 || !fights || u.order == Unit::Order::Move || u.order == Unit::Order::Attack) return;
    u.hunting = true, u.post = u.pos;
    u.resume_attack_move = u.order == Unit::Order::AttackMove;
    u.order = Unit::Order::Attack;
    u.target = b.id;
    u.path.clear();
    u.repath_in = 0;
}

// A javelin that hit beast `id`: returns true if it was a beast.
void Sim::beast_foe(const Beast& b, Hero*& hero, Unit*& unit) {
    hero = nullptr, unit = nullptr;
    if (b.grudge <= 0) return;
    const auto reachable = [&](Vec2 at) {
        if (in_maze(at) != in_maze(b.pos)) return false;
        const float d = distance(at, b.pos);  // below, its walls still hide whoever it was
        return !in_maze(at) || d <= 0.1f || sight(b.pos, (at - b.pos) * (1.0f / d), d) >= d - 0.1f;
    };
    if (const auto h = heroes_.find(b.foe); h != heroes_.end()) {
        if (h->second.alive && h->second.shield <= 0 && reachable(h->second.pos)) hero = &h->second;
    } else if (const auto u = units_.find(b.foe); u != units_.end()) {
        if (u->second.hp > 0 && !untouchable(u->second) && reachable(u->second.pos)) unit = &u->second;
    }
}

bool Sim::hit_beast(uint32_t id, int damage, uint8_t attacker, int head, uint32_t by) {
    auto it = beasts_.find(id);
    if (it == beasts_.end() || it->second.hp <= 0) return false;
    Beast& b = it->second;
    if (b.pile > 0) return true;  // nothing but a shield does anything to a heap of bones
    if (b.winded > 0) damage *= 2;
    if (b.kind == kHydra) {  // every blow lands on one head, and only that one feels it
        if (head < 0 || head >= kHydraHeads || b.heads[head].hp <= 0) head = hydra_head_near(b, b.pos);
        HydraHead& struck = b.heads[head];
        damage = std::min(damage, struck.hp);
        struck.hp -= damage;
        if (struck.hp <= 0) {  // off: the clock to grow them back starts again
            struck.windup = struck.struck = 0;
            b.regrow = kHydraRegrow;
        }
    }
    b.hp -= damage;
    emit({Event::Type::Hit, id, attacker, b.pos, {}, damage});
    if (const Hero* h = hero_of(attacker); by == 0 && h) by = h->id;
    if (by != 0) {  // it turns on whoever struck, unless it is already after someone nearer
        const auto where = [&](uint32_t who) {
            if (const auto h = heroes_.find(who); h != heroes_.end()) return distance(h->second.pos, b.pos);
            const auto u = units_.find(who);
            return u != units_.end() ? distance(u->second.pos, b.pos) : 1e30f;
        };
        Hero* sore_hero = nullptr;
        Unit* sore_unit = nullptr;
        beast_foe(b, sore_hero, sore_unit);
        if ((!sore_hero && !sore_unit) || where(by) <= where(b.foe)) b.foe = by;
        b.grudge = kBeastGrudge;
    }
    if (b.prize == kPrizeBull && attacker < players_.size()) b.mad_at = attacker;
    if (b.hp <= 0 && b.prize) {  // an event's creature: no pelts and no coming back
        b.hp = 0;
        if (b.prize != kPrizeSwarm) prize_taken(Beast(b), attacker);  // (a copy: the swarm joins the beasts)
        return true;
    }
    if (b.hp <= 0 && b.kind == kSpartos && !b.risen) {
        b.hp = 1, b.pile = kPileTime, b.risen = true, b.alt = 2, b.chasing = false;
        b.windup = b.rush_left = b.winded = b.burn = b.chill = 0;
        b.combo = 0, b.combo_bit = false, b.rock_left = 0;
        return true;
    }
    if (b.hp <= 0 && (b.restless || b.brood)) {  // back to bones: no bounty for the already dead, nor for a runner
        b.hp = 0, b.chasing = false;
        return true;
    }
    if (b.hp <= 0) {
        if (attacker < players_.size() && players_[attacker].faction == Faction::Sparta) {  // what a harpy took falls with it
            players_[attacker].drachma += b.loot_drachma;
            players_[attacker].pelts = std::min(15, players_[attacker].pelts + b.loot_pelts);
        }
        b.loot_drachma = b.loot_pelts = 0, b.flee_left = 0, b.quills = 0, b.rock_left = 0, b.raiding = 0;
        b.hp = 0, b.respawn = config_.objectives.beast_respawn_s, b.chasing = false, b.grudge = 0;
        if (b.kind == kHydra && attacker < players_.size())  // adamantium from its belly, for whoever killed it
            players_[attacker].adamant = std::min(15, players_[attacker].adamant + (players_[attacker].faction == Faction::Sparta ? kHydraBarsHero : kHydraBarsCity));
        pact_progress(attacker, PactTask::Monsters);
        hunter_heal(attacker);
        if (b.quarry) quarry_down(id, attacker);
        if (attacker >= players_.size() || players_[attacker].faction != Faction::Sparta) {  // no bounty for a city or Corinth, but the hide sells
            const Faction f = attacker < players_.size() ? players_[attacker].faction : Faction::None;
            if (b.kind != kHydra && (f == Faction::Thebes || f == Faction::Athens || f == Faction::Merchants)) {
                players_[attacker].bronze += double(config_.scenery.hide_silver);
                emit({Event::Type::SceneryFound, id, attacker, b.pos, {}, scenery_value(SiteKind::Hide, config_.scenery.hide_silver)});
            }
            return true;
        }
        const float pay = beast_kind(b.kind).reward * (world_event_active(WorldEventKind::BloodMoon) ? float(config_.world_events.moon_bounty_pct) / 100.0f : 1.0f);
        const int drachma = int(float(config_.objectives.beast_drachma) * pay);
        pay_spartan(attacker, drachma, int(float(config_.objectives.beast_kleos) * pay), "beast killed");
        if (attacker < players_.size() && players_[attacker].faction == Faction::Sparta)
            players_[attacker].goods = std::min(config_.trade.goods_cap, players_[attacker].goods + config_.trade.goods_per_beast);
        if (attacker < players_.size() && players_[attacker].faction == Faction::Sparta) players_[attacker].pelts = std::min(15, players_[attacker].pelts + config_.tannery.pelts_per_beast);
        emit({Event::Type::ObjectiveDone, id, attacker, b.pos, {}, drachma});
    }
    return true;
}

// The Minotaur: killed by javelins, pays the Spartan, shares with the Gods, then returns after a while (the server
// rebuilds it a level stronger per death when `alive` flips back).
bool Sim::hit_boss(int damage, uint8_t attacker) {
    if (!maze_ || !boss_.alive || boss_.hp <= 0) return false;
    boss_.hp -= damage;
    if (attacker < players_.size()) boss_.angry_at = attacker, boss_.anger = kBeastGrudge;
    emit({Event::Type::Hit, kMinotaurEventId, attacker, boss_.pos, {}, damage});
    if (boss_.hp > 0) return true;
    boss_.hp = 0, boss_.alive = false, boss_.respawn = config_.objectives.minotaur_respawn_s;
    ++boss_.deaths;
    pact_progress(attacker, PactTask::Monsters);
    const ObjectiveConfig& c = config_.objectives;
    const bool carried = attacker < players_.size() && players_[attacker].faction == Faction::Sparta;
    pay_spartan(attacker, c.minotaur_drachma, carried ? 0 : c.minotaur_kleos, "Minotaur killed");  // (shares with the Gods, like every deed)
    if (carried) carry_prize(attacker, c.minotaur_kleos, "Minotaur killed");
    if (attacker < players_.size() && players_[attacker].faction == Faction::Sparta)
        players_[attacker].goods = std::min(config_.trade.goods_cap, players_[attacker].goods + c.minotaur_goods);
    if (attacker < players_.size() && players_[attacker].faction == Faction::Sparta) players_[attacker].pelts = std::min(15, players_[attacker].pelts + config_.tannery.pelts_minotaur);
    if (attacker < players_.size() && players_[attacker].faction == Faction::Sparta) players_[attacker].adamant = std::min(15, players_[attacker].adamant + config_.adamant.per_minotaur);
    emit({Event::Type::ObjectiveDone, kMinotaurEventId, attacker, boss_.pos, {}, c.minotaur_drachma});
    return true;
}

void Sim::tick_boss(float dt) {
    boss_.anger = boss_.alive ? std::max(0.0f, boss_.anger - dt) : 0.0f;
    if (!maze_ || boss_.alive) return;
    boss_.respawn -= dt;
    if (boss_.respawn <= 0) boss_.alive = true, boss_.hp = config_.objectives.minotaur_hp + 100 * std::min(boss_.deaths, 5);
}

}  // namespace gorgo::game
