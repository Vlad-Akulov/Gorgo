// Bounty beasts, the relic and the riddle (objectives.h).
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"

namespace gorgo::game {

void Sim::init_objectives() {
    const ObjectiveConfig& c = config_.objectives;
    const float w = map_->world_width(), h = map_->world_height();
    std::vector<Vec2> beasts = c.beast_spots;
    if (beasts.empty()) {
        const Vec2 frac[] = {{0.15f, 0.8f}, {0.85f, 0.8f}, {0.3f, 0.62f}, {0.7f, 0.6f}, {0.5f, 0.74f}, {0.1f, 0.55f}};
        for (int i = 0; i < c.beast_count && i < 6; ++i) beasts.push_back({frac[i].x * w, frac[i].y * h});
    }
    for (const Vec2& s : beasts) {
        Beast b;
        b.id = new_id();
        b.home = b.pos = map_->nearest_walkable(s);
        b.kind = uint8_t(beasts_.size() % 4);
        b.hp = int(float(c.beast_hp) * beast_kind(b.kind).hp);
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
    b.hp = int(float(config_.objectives.beast_hp) * beast_kind(b.kind).hp);
    b.summoned = true;
    beasts_[b.id] = b;
}

void Sim::add_maze_beast(Vec2 at, uint8_t kind) {
    Beast b;
    b.id = new_id();
    b.home = b.pos = at;
    b.kind = kind;
    b.hp = int(float(config_.objectives.beast_hp) * beast_kind(kind).hp);
    b.angle = float(beasts_.size()) * 1.7f;
    beasts_[b.id] = b;
}

void Sim::set_maze_map(std::shared_ptr<const GameMap> maze) {
    maze_ = std::move(maze);
    for (auto& [id, b] : beasts_)  // a beast that had wandered into a hallway must not end up inside the rock
        if (in_maze(b.home) && !b.chasing) b.pos = b.home;
}

void Sim::heal_hero(uint32_t hero_id) {
    if (auto it = heroes_.find(hero_id); it != heroes_.end() && it->second.alive) it->second.hp = hero_max_hp(it->second.owner);
}

void Sim::pay_spartan(uint8_t player, int drachma, int kleos) {
    if (player >= players_.size()) return;
    players_[player].drachma += spartan_income(player, drachma);
    gods_share(drachma);
    add_kleos(players_[player].faction, kleos);
}

void Sim::pay_maze_loot(uint32_t row_id, uint8_t player, int drachma, int kleos, int goods, bool adamantium) {
    if (player >= players_.size()) return;
    pay_spartan(player, drachma, kleos);
    players_[player].goods += goods;
    if (adamantium) players_[player].adamant = std::min(15, players_[player].adamant + config_.adamant.per_vault);
    const Hero* h = hero_of(player);
    emit({Event::Type::ObjectiveDone, row_id, player, h ? h->pos : Vec2{}, {}, drachma});
}

void Sim::tick_objectives(float dt) {
    tick_boss(dt);
    const ObjectiveConfig& c = config_.objectives;
    // ---- beasts
    for (auto& [id, b] : beasts_) {
        if (b.hp <= 0) {
            b.respawn -= dt;
            if (b.respawn <= 0) b.hp = int(float(c.beast_hp) * beast_kind(b.kind).hp), b.pos = b.home, b.respawn = 0, b.chasing = false;
            continue;
        }
        b.bite_cd = std::max(0.0f, b.bite_cd - dt);
        Hero* prey = nullptr;
        const BeastKind& bk = beast_kind(b.kind);
        float best = c.beast_aggro * bk.aggro * (rouse_left_ > 0 ? config_.gods.rouse_aggro_mult : 1.0f);
        const bool below = maze_ != nullptr && in_maze(b.home);  // a Labyrinth room's beast: its own walls and prey
        const Vec2 shift = below ? Vec2{kMazeWorldX, 0} : Vec2{};
        for (auto& [hid, h] : heroes_) {
            if (!h.alive || h.shield > 0 || in_maze(h.pos) != below) continue;
            const float d = distance(h.pos, b.pos);
            if (below && d > 0.1f && maze_->ray_distance(b.pos - shift, (h.pos - b.pos) * (1.0f / d), d) < d - 0.1f) continue;  // not through walls
            if (d < best && distance(h.pos, b.home) < c.beast_leash * (rouse_left_ > 0 ? config_.gods.rouse_aggro_mult : 1.0f)) best = d, prey = &h;
        }
        // Traders (Theban or a merchants' caravan) walking the wilds are prey too: the nearest of hero or Trader wins.
        Unit* trader = nullptr;
        for (auto& [uid, u] : units_) {
            if (below || u.kind != UnitKind::Trader || u.hp <= 0) continue;
            const float d = distance(u.pos, b.pos);
            if (d < best && distance(u.pos, b.home) < c.beast_leash * (rouse_left_ > 0 ? config_.gods.rouse_aggro_mult : 1.0f)) best = d, trader = &u, prey = nullptr;
        }
        b.chasing = prey != nullptr || trader != nullptr;
        Vec2 target;
        float speed;
        if (prey || trader) {
            target = prey ? prey->pos : trader->pos, speed = c.beast_chase_speed * bk.speed;
            if (best <= c.beast_reach && b.bite_cd <= 0) {
                b.bite_cd = c.beast_bite_period;
                if (prey) hurt_hero(prey->id, int(float(c.beast_bite) * bk.bite), 0);  // an animal's kill gives Thebes nothing
                else damage_unit(*trader, int(float(c.beast_bite) * bk.bite), 255);
            }
        } else {
            b.angle += 0.4f * dt;
            target = b.home + Vec2{std::cos(b.angle), std::sin(b.angle)} * (below ? 3.0f : c.beast_pace_radius);
            speed = c.beast_pace_speed;
        }
        Vec2 d = target - b.pos;
        float len = length(d);
        // Once the Gods have reshaped the ground, a straight line may end in a new crag or river: go round it.
        if (!below && !edits_.empty() && len > 1.0f) {
            bool blocked = false;
            for (float t = 1.0f; t < std::min(len, 24.0f) && !blocked; t += 1.0f) blocked = !map_->walkable(b.pos + d * (t / len));
            if (blocked)
                for (const Vec2 step : map_->find_path(b.pos, target))
                    if (distance(step, b.pos) > 0.3f) {
                        d = step - b.pos, len = length(d);
                        break;
                    }
        }
        if (len > 0.05f && !((prey || trader) && best <= c.beast_reach * 0.8f)) b.pos = (below ? *maze_ : *map_).move_and_slide(b.pos - shift, d * (std::min(len, speed * dt) / len), 0.6f) + shift;
    }
    for (auto it = beasts_.begin(); it != beasts_.end();) it = (it->second.summoned && it->second.hp <= 0) ? beasts_.erase(it) : std::next(it);
    // ---- relic
    if (relic_.id) {
        relic_.cooldown = std::max(0.0f, relic_.cooldown - dt);
        auto carrier = heroes_.find(relic_.carrier);
        if (relic_.carrier && (carrier == heroes_.end() || !carrier->second.alive || in_maze(carrier->second.pos))) {
            if (carrier != heroes_.end()) relic_.pos = carrier->second.pos;
            relic_.carrier = 0, relic_.dropped = 0;
        } else if (relic_.carrier) {
            relic_.pos = carrier->second.pos;
            if (shop_open() && distance(relic_.pos, shop_.pos) <= config_.trade.shop_reach) {
                pay_spartan(carrier->second.owner, c.relic_drachma, c.relic_kleos);
                emit({Event::Type::ObjectiveDone, relic_.id, carrier->second.owner, relic_.pos, {}, c.relic_drachma});
                relic_.carrier = 0, relic_.pos = relic_.home, relic_.cooldown = c.relic_cooldown_s, relic_.dropped = 0;
            }
        } else if (relic_.cooldown <= 0) {
            if (distance(relic_.pos, relic_.home) > 0.5f) {
                relic_.dropped += dt;
                if (relic_.dropped >= c.relic_drop_return_s) relic_.pos = relic_.home;
            }
            for (auto& [hid, h] : heroes_)
                if (h.alive && !in_maze(h.pos) && distance(h.pos, relic_.pos) <= c.relic_pickup) {
                    relic_.carrier = hid;
                    break;
                }
        }
    }
    // ---- riddle
    if (!stones_.empty()) {
        riddle_cooldown_ = std::max(0.0f, riddle_cooldown_ - dt);
        if (riddle_cooldown_ > 0) return;
        if (riddle_next_ > 1) {
            riddle_time_ += dt;
            if (riddle_time_ > c.riddle_window_s) riddle_reset();
        }
        for (auto& [hid, h] : heroes_) {
            if (!h.alive || in_maze(h.pos)) continue;
            for (Stone& s : stones_) {
                if (distance(h.pos, s.pos) > c.riddle_stone_radius) continue;
                if (s.order == riddle_next_) {
                    s.lit = true;
                    if (++riddle_next_ > 3) {
                        pay_spartan(h.owner, c.riddle_drachma, c.riddle_kleos);
                        emit({Event::Type::ObjectiveDone, s.id, h.owner, s.pos, {}, c.riddle_drachma});
                        riddle_reset();
                        riddle_cooldown_ = c.riddle_cooldown_s;
                    }
                } else if (!s.lit) {
                    riddle_reset();  // a wrong stone: back to the start
                }
                break;
            }
        }
    }
}

void Sim::riddle_reset() {
    for (Stone& s : stones_) s.lit = false;
    riddle_next_ = 1;
    riddle_time_ = 0;
}

// A javelin that hit beast `id`: returns true if it was a beast.
bool Sim::hit_beast(uint32_t id, int damage, uint8_t attacker) {
    auto it = beasts_.find(id);
    if (it == beasts_.end() || it->second.hp <= 0) return false;
    Beast& b = it->second;
    b.hp -= damage;
    emit({Event::Type::Hit, id, attacker, b.pos, {}, damage});
    if (b.hp <= 0) {
        b.hp = 0, b.respawn = config_.objectives.beast_respawn_s, b.chasing = false;
        const float pay = beast_kind(b.kind).reward;
        const int drachma = int(float(config_.objectives.beast_drachma) * pay);
        pay_spartan(attacker, drachma, int(float(config_.objectives.beast_kleos) * pay));
        if (attacker < players_.size() && players_[attacker].faction == Faction::Sparta) players_[attacker].maze_map = true;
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
    emit({Event::Type::Hit, kMinotaurEventId, attacker, boss_.pos, {}, damage});
    if (boss_.hp > 0) return true;
    boss_.hp = 0, boss_.alive = false, boss_.respawn = config_.objectives.minotaur_respawn_s;
    ++boss_.deaths;
    const ObjectiveConfig& c = config_.objectives;
    pay_spartan(attacker, c.minotaur_drachma, c.minotaur_kleos);  // (shares with the Gods, like every deed)
    if (attacker < players_.size() && players_[attacker].faction == Faction::Sparta)
        players_[attacker].goods = std::min(config_.trade.goods_cap, players_[attacker].goods + c.minotaur_goods);
    if (attacker < players_.size() && players_[attacker].faction == Faction::Sparta) players_[attacker].pelts = std::min(15, players_[attacker].pelts + config_.tannery.pelts_minotaur);
    if (attacker < players_.size() && players_[attacker].faction == Faction::Sparta) players_[attacker].adamant = std::min(15, players_[attacker].adamant + config_.adamant.per_minotaur);
    emit({Event::Type::ObjectiveDone, kMinotaurEventId, attacker, boss_.pos, {}, c.minotaur_drachma});
    return true;
}

void Sim::tick_boss(float dt) {
    if (!maze_ || boss_.alive) return;
    boss_.respawn -= dt;
    if (boss_.respawn <= 0) boss_.alive = true, boss_.hp = config_.objectives.minotaur_hp + 100 * std::min(boss_.deaths, 5);
}

}  // namespace gorgo::game
