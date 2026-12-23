// The Gods' Devotion and powers (gods.h).
#include <algorithm>
#include <cmath>

#include "gorgo/game/sim.h"

namespace gorgo::game {

namespace {
const PowerInfo kPowers[] = {
    {Power::LameFoot, 40, 20.0f, false, "Lame foot", "slows everyone on the map"},
    {Power::BadHarvest, 60, 45.0f, false, "Bad harvest", "halves every side's income"},
    {Power::MarketFever, 40, 40.0f, false, "Market fever", "everything at the Exchange costs more"},
    {Power::Earthquake, 80, 30.0f, true, "Earthquake", "hurts and stuns everything in an area"},
    {Power::Summon, 70, 25.0f, true, "Summon beast", "a hostile beast appears"},
    {Power::Stillness, 60, 40.0f, false, "Stillness", "nothing is raised, grown, forged, sailed or recharged"},
    {Power::RouseBeasts, 50, 40.0f, false, "Rouse the beasts", "dead beasts return and every beast hunts from farther"},
    {Power::WakeMinotaur, 90, 60.0f, false, "Wake the Minotaur", "the Labyrinth's Minotaur returns now, stronger"},
    {Power::Plague, 70, 45.0f, false, "Plague", "every fighter and beast on the map loses a quarter of its health"},
    {Power::SealShrines, 50, 40.0f, false, "Seal the shrines", "every shrine rests for a minute"},
    {Power::Smite, 120, 35.0f, true, "Smite", "a thunderbolt kills everything in a marked area"},
    {Power::Daimon, 40, 10.0f, true, "Send a Daimon", "a divine unit that heals the wounded near it; it restores its aura at shrines"},
    {Power::GiantCrush, 200, 240.0f, true, "Giant: crush", "a giant descends and tramples whatever it finds"},
    {Power::GiantHunt, 220, 240.0f, true, "Giant: hunt", "a giant descends and tracks down whoever you point at"},
    {Power::Guide, 25, 10.0f, false, "Whisper: guide", "a cue in the Labyrinth that points at the nearest goal"},
    {Power::Mislead, 25, 10.0f, false, "Whisper: mislead", "the same cue, pointing at the Minotaur, who hears it too"},
    {Power::RaiseCrag, 60, 20.0f, true, "Raise a crag", "a mountain bursts from the ground"},
    {Power::River, 100, 45.0f, true, "Loose a river", "water runs from the nearest shore to the point"},
    {Power::Pass, 80, 45.0f, true, "Cleave a pass", "a way opens through the mountain at the point"},
    {Power::Turn, 70, 45.0f, false, "Turn the Labyrinth", "the room the runner is in shuts; then the hallways around him move"},
    {Power::CastBelow, 140, 90.0f, true, "Cast below", "everyone in the ring falls into the Labyrinth"},
};
}  // namespace

const PowerInfo* power_info(uint32_t id) {
    for (const PowerInfo& p : kPowers)
        if (uint32_t(p.id) == id) return &p;
    return nullptr;
}

// Devotion the Gods hold: the Gods seat's own purse.
double Sim::devotion() const {
    for (const Player& p : players_)
        if (p.faction == Faction::Gods) return p.devotion;
    return 0;
}

bool Sim::has_gods() const {
    for (const Player& p : players_)
        if (p.faction == Faction::Gods) return true;
    return false;
}

void Sim::add_devotion(double amount) {
    for (Player& p : players_)
        if (p.faction == Faction::Gods) p.devotion = std::clamp(p.devotion + amount, 0.0, double(config_.gods.devotion_cap));
}

// Followers are the living Theban units; they pay the Gods a trickle.
void Sim::tick_gods(float dt) {
    if (!has_gods()) {
        tick_omens(dt);  // a world event's earthquake needs no god (world_events.cpp)
        return;
    }
    int followers = 0;
    for (const auto& [id, u] : units_) followers += u.hp > 0 && (players_[u.owner].faction == Faction::Thebes || players_[u.owner].faction == Faction::Athens);  // both cities pray
    add_devotion(double(followers) * config_.gods.per_follower_per_s * dt);
    for (float& c : god_cd_) c = std::max(0.0f, c - dt);
    tick_divines(dt);
    tick_deals(dt);
    tick_giants(dt);
    lame_left_ = std::max(0.0f, lame_left_ - dt);
    harvest_left_ = std::max(0.0f, harvest_left_ - dt);
    market_left_ = std::max(0.0f, market_left_ - dt);
    stillness_left_ = std::max(0.0f, stillness_left_ - dt);
    lure_left_ = std::max(0.0f, lure_left_ - dt);
    slow_left_ = std::max(0.0f, slow_left_ - dt);
    lean_left_ = std::max(0.0f, lean_left_ - dt);
    forge_wrath_left_ = std::max(0.0f, forge_wrath_left_ - dt);
    rouse_left_ = std::max(0.0f, rouse_left_ - dt);
    tick_omens(dt);
    tick_lodes(dt);
}

// Daimons: bless, restore at shrines, and die to javelins.
void Sim::tick_divines(float dt) {
    const GodConfig& g = config_.gods;
    for (auto& [id, d] : divines_) {
        d.age += dt, d.bless_cd = std::max(0.0f, d.bless_cd - dt), d.flash = std::max(0.0f, d.flash - dt);
        Vec2 goal = d.post;
        if (d.hurt > 0) {  // hit: run from the nearest hero or unit, blessings wait
            d.hurt -= dt;
            goal = d.pos + d.away * 30.0f;
        }
        if (d.hurt <= 0 && (d.restoring || d.aura < g.aura_seek_below)) {
            d.restoring = true;
            const Shrine* nearest = nullptr;
            for (const auto& [sid, sh] : shrines_)
                if (!nearest || distance(sh.pos, d.pos) < distance(nearest->pos, d.pos)) nearest = &sh;
            if (nearest) {
                goal = nearest->pos;
                if (distance(nearest->pos, d.pos) <= g.shrine_reach) d.aura = std::min(g.aura_max, d.aura + g.shrine_aura_per_s * dt);
            } else {
                d.aura = std::min(g.aura_max, d.aura + 2.0f * dt);  // no shrine on the map: it recovers slowly where it stands
            }
            if (d.aura >= g.aura_full_at) d.restoring = false;
        }
        const Vec2 v = goal - d.pos;
        const float len = length(v);
        if (len > 0.5f) d.pos = map_->move_and_slide(d.pos, v * (std::min(len, g.daimon_speed * dt) / len), 0.5f);
        if (d.hurt > 0 || d.restoring || d.bless_cd > 0 || d.aura < g.bless_aura_cost) continue;
        // The most wounded (lowest share of health) living unit or hero in reach.
        float worst = 0.999f;
        Unit* unit = nullptr;
        Hero* hero = nullptr;
        for (auto& [uid, u] : units_) {
            if (u.hp <= 0 || distance(u.pos, d.pos) > g.bless_radius) continue;
            const bool caravan = u.owner < players_.size() && players_[u.owner].faction == Faction::Merchants;
            if (!((d.mask >> (caravan ? 2 : 0)) & 1)) continue;
            const float f = float(u.hp) / float(std::max(1, stats_of(u.kind).hp + unit_hp_bonus(u.owner, u.kind)));
            if (f < worst) worst = f, unit = &u, hero = nullptr;
        }
        for (auto& [hid, h] : heroes_) {
            if (!(d.mask & 2) || !h.alive || in_maze(h.pos) || distance(h.pos, d.pos) > g.bless_radius) continue;
            const float f = float(h.hp) / float(std::max(1, hero_max_hp(h.owner)));
            if (f < worst) worst = f, hero = &h, unit = nullptr;
        }
        if (!unit && !hero) continue;
        if (unit) {
            const int cap = stats_of(unit->kind).hp + unit_hp_bonus(unit->owner, unit->kind);
            unit->hp = std::min(cap, unit->hp + cap * g.bless_heal_pct / 100);
        } else {
            const int cap = hero_max_hp(hero->owner);
            hero->hp = std::min(cap, hero->hp + cap * g.bless_heal_pct / 100);
        }
        d.aura -= g.bless_aura_cost, d.bless_cd = g.bless_period_s, d.flash = 0.7f;
        add_devotion(double(g.bless_devotion));
        emit({Event::Type::GodPower, uint32_t(Power::Daimon), 0, unit ? unit->pos : hero->pos, {}, 3});  // 3 = a blessing
    }
}

// A javelin or blow that hit Daimon `id`: returns true if it was one.
bool Sim::hit_divine(uint32_t id, int damage, uint8_t attacker) {
    auto it = divines_.find(id);
    if (it == divines_.end()) return false;
    it->second.hp -= damage;
    emit({Event::Type::Hit, id, attacker, it->second.pos, {}, damage});
    {  // run from whatever is nearest: the Spartan hero or a Theban unit
        Vec2 from = it->second.pos + Vec2{1, 0};
        float best = 1e9f;
        for (const auto& [hid, h] : heroes_)
            if (h.alive && distance(h.pos, it->second.pos) < best) best = distance(h.pos, it->second.pos), from = h.pos;
        for (const auto& [uid, u] : units_)
            if (u.hp > 0 && distance(u.pos, it->second.pos) < best) best = distance(u.pos, it->second.pos), from = u.pos;
        Vec2 away = it->second.pos - from;
        it->second.away = length(away) < 0.05f ? Vec2{1, 0} : normalized(away);
        it->second.hurt = config_.gods.daimon_flee_s;
    }
    if (it->second.hp <= 0) {
        add_devotion(-double(config_.gods.daimon_lost_devotion));
        emit({Event::Type::GodPower, uint32_t(Power::Daimon), 0, it->second.pos, {}, 4});  // 4 = a Daimon fell
        divines_.erase(it);
    }
    return true;
}

// A share of what a Spartan deed pays goes to the Gods as Devotion.
void Sim::gods_share(int drachma) { add_devotion(double(drachma) * config_.gods.deed_share_pct / 100.0); }

int Sim::hero_speed_pct(const Hero& h) const {
    int pct = lame_left_ > 0 ? std::min(h.speed_pct, config_.gods.lame_speed_pct) : h.speed_pct;
    return std::min(pct, event_pct(WorldEventKind::Downpour));
}

CommandResult Sim::god_command(uint8_t player_index, const Command& c) {
    Player& p = players_[player_index];
    if (p.faction != Faction::Gods) return CommandResult::NotAllowed;
    if (c.building >= uint32_t(DealId::AthenasAegis) && c.building <= uint32_t(DealId::HephaestusForge)) return deal_offer(p, c.building);
    if (c.building == kDaimonMove || c.building == kDaimonHeal) {  // free orders to a standing Daimon
        if (c.units.size() != 1) return CommandResult::Invalid;
        auto it = divines_.find(c.units[0]);
        if (it == divines_.end()) return CommandResult::Invalid;
        if (!std::isfinite(c.target.x) || !std::isfinite(c.target.y)) return CommandResult::Invalid;
        if (c.building == kDaimonHeal) {
            it->second.mask = uint8_t(int(c.target.x) & 7);
        } else {
            it->second.post = map_->nearest_walkable({std::clamp(c.target.x, 0.0f, map_->world_width() - 0.01f), std::clamp(c.target.y, 0.0f, map_->world_height() - 0.01f)});
            it->second.restoring = false;  // an order beats the shrine walk (it will still go when the aura falls again)
        }
        return CommandResult::Ok;
    }
    const PowerInfo* info = power_info(c.building);
    if (!info) return CommandResult::Invalid;
    if (info->targeted && (!std::isfinite(c.target.x) || !std::isfinite(c.target.y) || c.target.x < 0 || c.target.y < 0 || c.target.x > map_->world_width() ||
                           c.target.y > map_->world_height()))
        return CommandResult::Invalid;
    if (god_cd_[size_t(info->id)] > 0) return CommandResult::OnCooldown;
    if (p.devotion < god_price(info->cost)) return CommandResult::CannotAfford;
    const GodConfig& g = config_.gods;
    int effect = 0;  // for the event: units hit, beasts summoned
    const bool giant = info->id == Power::GiantCrush || info->id == Power::GiantHunt;
    bool giant_coming = false;
    int summons_coming = 0;
    for (const Omen& o : omens_) {
        giant_coming = giant_coming || o.power == Power::GiantCrush || o.power == Power::GiantHunt;
        summons_coming += o.power == Power::Summon;
    }
    if (giant && (!giants_.empty() || giant_coming || config_.match_seconds - seconds_left_ < g.giant_after_s)) return CommandResult::Invalid;  // late game only, one at a time
    if (info->id == Power::WakeMinotaur && !maze_) return CommandResult::Invalid;
    if (info->id == Power::Summon) {
        for (const auto& [id, b] : beasts_) summons_coming += b.summoned && b.hp > 0;
        if (summons_coming >= g.summon_max) return CommandResult::Invalid;
    }
    if ((info->id == Power::RaiseCrag || info->id == Power::River || info->id == Power::Pass) && plan_terraform(info->id, c.target).empty())
        return CommandResult::Invalid;  // nothing would change there, or it would bury or cut off something
    if (info->id == Power::Turn && std::none_of(heroes_.begin(), heroes_.end(), [](const auto& h) { return h.second.alive && in_labyrinth(h.second.pos); }))
        return CommandResult::Invalid;  // nobody to turn it on
    if (info->id == Power::CastBelow && (!maze_ || maze_pits_.empty())) return CommandResult::Invalid;
    if (info->id == Power::Guide || info->id == Power::Mislead) {
        const CommandResult r = cast_whisper(info->id == Power::Guide);
        if (r != CommandResult::Ok) return r;  // nothing spent when nobody is inside the Labyrinth
        if (info->id == Power::Mislead) lure_left_ = g.lure_s;
        effect = 1;
    }
    switch (info->id) {
        case Power::Guide:
        case Power::Mislead: break;  // a sound cue: nothing to warn of
        case Power::Daimon: {
            const Vec2 at = map_->nearest_walkable(c.target);
            int stand = 0;
            Divine* oldest = nullptr;
            for (auto& [id, d] : divines_) {
                ++stand;
                if (!oldest || d.age > oldest->age) oldest = &d;
            }
            if (stand >= g.daimon_max) {
                oldest->post = at;  // sent again: the longest-standing Daimon is moved
                oldest->age = 0;
            } else {
                Divine d;
                d.id = new_id();
                d.pos = d.post = at;
                d.hp = g.daimon_hp;
                divines_[d.id] = d;
            }
            effect = 1;
            break;
        }
        default:  // everything else gathers first and strikes when the warning runs out
            omens_.push_back(make_omen(info->id, player_index, info->targeted ? c.target : Vec2{}));
            effect = 1;
            break;
    }
    p.devotion -= god_price(info->cost);
    god_cd_[size_t(info->id)] = info->cooldown_s;
    emit({Event::Type::GodPower, uint32_t(info->id), player_index, info->targeted ? c.target : (omens_.empty() ? c.target : omens_.back().pos), {}, effect});  // 1 = cast
    return CommandResult::Ok;
}

bool Sim::find_prey(Vec2 from, const Faction* side, uint32_t& id, Faction& whose, Vec2& pos) const {
    float best = 1e30f;
    const auto offer = [&](uint32_t who, Faction f, Vec2 at) {
        if ((!side || *side == f) && distance(at, from) < best) best = distance(at, from), id = who, whose = f, pos = at;
    };
    for (const auto& [hid, h] : heroes_)
        if (h.alive && !in_maze(h.pos)) offer(hid, Faction::Sparta, h.pos);
    for (const auto& [uid, u] : units_)
        if (u.hp > 0 && u.owner < players_.size()) offer(uid, players_[u.owner].faction, u.pos);
    for (const auto& [bid, b] : beasts_)
        if (b.hp > 0 && !in_maze(b.pos)) offer(bid, Faction::None, b.pos);
    return best < 1e30f;
}

void Sim::god_blow(Vec2 at, float radius, int unit_damage, int hero_damage, int beast_damage, int building_damage, float stun_s) {
    std::vector<uint32_t> hit;
    for (const auto& [id, u] : units_)
        if (u.hp > 0 && !gods_spare(u.owner) && distance(u.pos, at) <= radius) hit.push_back(id);
    for (uint32_t id : hit) {
        Unit& u = units_[id];
        if (stun_s > 0) u.stun = std::max(u.stun, stun_s), u.path.clear();
        damage_unit(u, unit_damage, 255);
    }
    for (auto& [id, h] : heroes_)
        if (h.alive && !gods_spare(h.owner) && !in_maze(h.pos) && distance(h.pos, at) <= radius) damage_hero(h, hero_damage, 0, false);
    hit.clear();
    for (const auto& [id, b] : beasts_)
        if (b.hp > 0 && !in_maze(b.pos) && distance(b.pos, at) <= radius) hit.push_back(id);
    for (uint32_t id : hit) hit_beast(id, beast_damage, 255);  // no bounty: nobody's javelin did it
    hit.clear();
    for (const auto& [id, b] : buildings_)
        if (b.hp > 0 && !gods_spare(b.owner) && distance(b.pos, at) <= radius) hit.push_back(id);
    for (uint32_t id : hit) {
        const auto it = buildings_.find(id);
        if (it != buildings_.end() && building_damage > 0) damage_building(it->second, building_damage, 255);
    }
    for (size_t i = merchant_.ships.size(); i-- > 0;) {  // a ship caught under it goes down with its cargo
        Vec2 ship;
        if (unit_damage <= 0 || !ship_at(i, ship) || distance(ship, at) > radius + 2.0f) continue;
        emit({Event::Type::Hit, merchant_.ship_ids[i], 255, ship, {}, unit_damage});
        merchant_.ships.erase(merchant_.ships.begin() + long(i));
        merchant_.ship_ids.erase(merchant_.ship_ids.begin() + long(i));
        merchant_.cargo.erase(merchant_.cargo.begin() + long(i));
    }
}

// Where a power will be felt, and how wide: what the warning marks.
Sim::Omen Sim::make_omen(Power power, uint8_t caster, Vec2 aim) {
    const GodConfig& g = config_.gods;
    Omen o;
    o.id = new_id();
    o.power = power;
    o.caster = caster;
    o.aim = o.pos = aim;
    o.total = o.left = power == Power::GiantCrush || power == Power::GiantHunt ? g.giant_warn_s : power == Power::CastBelow ? g.cast_warn_s : g.warn_s;
    const Vec2 middle{map_->world_width() * 0.5f, map_->world_height() * 0.5f};
    Vec2 city{0, 0};
    int n = 0;
    for (const auto& [id, b] : buildings_)
        if (b.hp > 0) city = city + b.pos, ++n;
    city = n ? city * (1.0f / float(n)) : middle;
    switch (power) {
        case Power::Smite: o.radius = g.smite_radius; break;
        case Power::CastBelow: o.radius = g.cast_radius; break;
        case Power::Earthquake: o.radius = g.quake_radius; break;
        case Power::Summon: o.radius = 4.0f; break;
        case Power::GiantCrush: o.radius = g.giant_radius; break;
        case Power::GiantHunt: o.radius = g.giant_radius; break;
        case Power::RaiseCrag: o.radius = g.crag_reach; break;  // the mark is as wide as the harm
        case Power::River: o.radius = g.river_reach; break;
        case Power::Pass: o.radius = map_->tile_size() * 0.7f; break;
        case Power::LameFoot:
            o.pos = middle;
            for (const auto& [id, h] : heroes_)
                if (h.alive) o.pos = h.pos, o.radius = 4.0f;
            break;
        case Power::MarketFever: o.pos = shop_.exists() ? shop_.pos : middle, o.radius = 10.0f; break;
        case Power::BadHarvest:
        case Power::Stillness: o.pos = city, o.radius = 20.0f; break;
        case Power::Plague: {
            Vec2 crowd{0, 0};
            int m = 0;
            for (const auto& [id, u] : units_)
                if (u.hp > 0) crowd = crowd + u.pos, ++m;
            o.pos = m ? crowd * (1.0f / float(m)) : city, o.radius = 20.0f;
            break;
        }
        default: o.pos = middle, o.radius = 0.0f; break;
    }
    return o;
}

void Sim::tick_omens(float dt) {
    for (size_t i = 0; i < omens_.size();) {
        Omen& o = omens_[i];
        o.left -= dt;
        if (o.power == Power::LameFoot)
            for (const auto& [id, h] : heroes_)
                if (h.alive && !in_maze(h.pos)) o.pos = h.pos;
        if (o.left > 0) {
            ++i;
            continue;
        }
        const Omen due = o;
        omens_.erase(omens_.begin() + long(i));
        strike(due);
    }
}

void Sim::strike(const Omen& o) {
    const GodConfig& g = config_.gods;
    int effect = 0;
    switch (o.power) {
        case Power::Guide:
        case Power::Mislead:
        case Power::Daimon: break;  // immediate
        case Power::GiantCrush:
        case Power::GiantHunt: {
            Giant gt;
            gt.id = new_id();
            gt.hunt = o.power == Power::GiantHunt;
            gt.goal = gt.pos = map_->nearest_walkable(o.aim);
            if (gt.hunt) {  // its quarry: whoever stands nearest the mark
                Vec2 at;
                if (find_prey(o.aim, nullptr, gt.prey, gt.side, at)) gt.goal = at;
            }
            gt.left = g.giant_s;
            if (gt.hunt) {  // it lands in the middle of the map, far enough to be seen coming
                gt.pos = {map_->world_width() * 0.5f, map_->world_height() * 0.5f};
            }
            giants_.push_back(gt);
            effect = 1;
            break;
        }
        case Power::RaiseCrag:
        case Power::River:
        case Power::Pass: terraform(o.power, o.aim); break;
        case Power::CastBelow: effect = cast_below(o.aim); break;
        case Power::LameFoot: lame_left_ = slow_left_ = g.lame_s; break;
        case Power::BadHarvest: harvest_left_ = lean_left_ = g.harvest_s; break;
        case Power::MarketFever: market_left_ = g.market_s; break;
        case Power::Stillness: stillness_left_ = g.stillness_s; break;
        case Power::Earthquake:
            god_blow(o.aim, g.quake_radius, g.quake_unit_damage, g.quake_hero_damage, g.quake_unit_damage, g.quake_building_damage, g.quake_stun_s);
            break;
        case Power::RouseBeasts:
            rouse_left_ = g.rouse_s;
            for (auto& [id, b] : beasts_) {
                if (b.hp > 0) continue;
                b.hp = beast_max_hp(b.kind), b.pos = b.home, b.respawn = 0, b.chasing = false;
                ++effect;
            }
            break;
        case Power::Turn:
            ++maze_turns_;  // the Labyrinth itself belongs to the server (maze_server.cpp)
            effect = 1;
            break;
        case Power::WakeMinotaur:
            if (!maze_) break;
            ++boss_.wakes;
            if (!boss_.alive) boss_.respawn = 0;  // back at once (tick_boss)
            effect = 1;
            break;
        case Power::Plague: {
            for (auto& [id, u] : units_) {
                if (u.hp <= 0 || gods_spare(u.owner)) continue;
                damage_unit(u, std::max(1, stats_of(u.kind).hp * g.plague_pct / 100), 255);
                ++effect;
            }
            for (auto& [id, h] : heroes_)
                if (h.alive && !gods_spare(h.owner) && !in_maze(h.pos)) damage_hero(h, std::max(1, hero_max_hp(h.owner) * g.plague_pct / 100), 0, false);
            std::vector<std::pair<uint32_t, int>> sick;
            for (const auto& [id, b] : beasts_)
                if (b.hp > 0 && !in_maze(b.pos)) sick.push_back({id, std::max(1, beast_max_hp(b.kind) * g.plague_pct / 100)});
            for (const auto& [id, dmg] : sick) hit_beast(id, dmg, 255);
            break;
        }
        case Power::SealShrines:
            for (auto& [id, s] : shrines_) {
                s.cooldown = std::max(s.cooldown, g.seal_s);
                s.progress = 0;
                ++effect;
            }
            break;
        case Power::Smite:
            god_blow(o.aim, g.smite_radius, g.smite_unit_damage, g.smite_hero_damage, g.smite_unit_damage, g.smite_building_damage, 0);
            break;
        case Power::Summon: summon_beast(map_->nearest_walkable(o.aim)); break;
    }
    (void)effect;
    emit({Event::Type::GodPower, uint32_t(o.power), o.caster, o.pos, {}, 2});  // 2 = it strikes
}


// ---- Deals: the Gods as patrons -------------------------------------------------------------------------------------

int Sim::deal_progress(const Deal& d) const {
    if (d.target >= players_.size()) return 0;
    return std::max(0, kleos_[size_t(players_[d.target].faction)] - d.kleos_at);
}

// The seat a deal goes to: the Spartan hero seat the Thebes player, or the merchants.
static int deal_target(const Sim& sim, Faction f) {
    for (uint8_t i = 0; i < 8; ++i) {
        const Player* p = sim.player(i);
        if (p && p->faction == f) return i;
    }
    return -1;
}

CommandResult Sim::deal_offer(Player& gods, uint32_t id) {
    const DealInfo* info = nullptr;
    for (const DealInfo& d : kDeals)
        if (uint32_t(d.id) == id) info = &d;
    if (!info) return CommandResult::Invalid;
    const int target = deal_target(*this, info->target);
    if (id == uint32_t(DealId::MinosDescent) && portals_.empty()) return CommandResult::Invalid;  // no Labyrinth to drop into
    if (target < 0) return CommandResult::Invalid;
    for (const Deal& d : deals_)
        if (d.target == target) return CommandResult::Invalid;  // one deal at a time per seat
    if (deal_cd_ > 0) return CommandResult::OnCooldown;
    if (gods.devotion < config_.gods.deal_cost) return CommandResult::CannotAfford;
    gods.devotion -= config_.gods.deal_cost;
    deal_cd_ = config_.gods.deal_cooldown_s;
    Deal d;
    d.row = new_id();
    d.id = info->id;
    d.target = uint8_t(target);
    d.left = config_.gods.deal_offer_s;
    deals_.push_back(d);
    return CommandResult::Ok;
}

void Sim::apply_deal_boon(const Deal& d) {
    const GodConfig& g = config_.gods;
    Player& p = players_[d.target];
    switch (d.id) {
        case DealId::AthenasAegis:
            if (Hero* h = hero_of(d.target)) h->shield = std::max(h->shield, g.aegis_s), h->hp = hero_max_hp(d.target);
            break;
        case DealId::HermesPurse: p.drachma += g.hermes_drachma; break;
        case DealId::DemetersHarvest: p.bronze += g.demeter_bronze, p.wood += g.demeter_wood; break;
        case DealId::AresBanner:
            for (auto& [id, u] : units_)
                if (u.owner == d.target && u.hp > 0) u.hp = stats_of(u.kind).hp + unit_hp_bonus(u.owner, u.kind);
            break;
        case DealId::PoseidonsTide: p.bronze += g.poseidon_silver; break;
        case DealId::HephaestusForge:
            p.bronze += g.forge_bronze;
            for (auto& [id, b] : buildings_)
                if (b.owner == d.target && b.kind == BuildingKind::Farm && b.hp > 0 && b.build_left <= 0) b.stock = config_.athens.farm_cap;
            break;
        case DealId::MinosDescent:
        // Dropped into the Labyrinth at its entrance, healed, and stronger for good
            p.descended = true;
            if (Hero* h = hero_of(d.target); h && h->alive && !portals_.empty()) {
                h->pos = portals_.front().inside;
                h->vel = {};
                h->dash_left = 0;
                h->hp = hero_max_hp(d.target);
            }
            break;
    }
}

// A broken vow: the oath-breaker's own curse (the same ones the Gods cast by hand).
void Sim::apply_deal_wrath(const Deal& d) {
    const GodConfig& g = config_.gods;
    switch (players_[d.target].faction) {
        case Faction::Sparta: lame_left_ = std::max(lame_left_, g.lame_s); break;
        case Faction::Thebes: harvest_left_ = std::max(harvest_left_, g.harvest_s); break;
        case Faction::Athens: forge_wrath_left_ = std::max(forge_wrath_left_, g.harvest_s); break;
        default: market_left_ = std::max(market_left_, g.market_s); break;
    }
}

void Sim::end_deal(size_t index) { deals_.erase(deals_.begin() + std::ptrdiff_t(index)); }

CommandResult Sim::deal_reply(uint8_t player, bool accept) {
    for (Deal& d : deals_) {
        if (d.target != player || d.active) continue;
        if (!accept) {  // refused: the Gods get their Devotion back
            add_devotion(config_.gods.deal_cost);
            end_deal(size_t(&d - deals_.data()));
            return CommandResult::Ok;
        }
        d.active = true;
        d.left = config_.gods.deal_vow_s;
        d.kleos_at = kleos_[size_t(players_[player].faction)];
        apply_deal_boon(d);
        return CommandResult::Ok;
    }
    return CommandResult::Invalid;
}

void Sim::tick_deals(float dt) {
    deal_cd_ = std::max(0.0f, deal_cd_ - dt);
    for (size_t i = deals_.size(); i-- > 0;) {
        Deal& d = deals_[i];
        d.left -= dt;
        if (!d.active) {
            if (players_[d.target].bot) deal_reply(d.target, true);  // a bot seat always takes the offer
            else if (d.left <= 0) add_devotion(config_.gods.deal_cost), end_deal(i);  // it lapsed: refunded
            continue;
        }
        if (deal_progress(d) >= config_.gods.deal_vow_kleos) {  // kept
            add_devotion(config_.gods.deal_kept_devotion);
            add_kleos(players_[d.target].faction, config_.gods.deal_kept_kleos);
            end_deal(i);
        } else if (d.left <= 0) {  // broken
            apply_deal_wrath(d);
            end_deal(i);
        }
    }
}


// ---- The Giant and the whispers -------------------------------------------------------------------------------------

void Sim::tick_giants(float dt) {
    const GodConfig& g = config_.gods;
    for (Whisper& w : whispers_) w.left -= dt;
    whispers_.erase(std::remove_if(whispers_.begin(), whispers_.end(), [](const Whisper& w) { return w.left <= 0; }), whispers_.end());
    for (Giant& gt : giants_) {
        gt.left -= dt;
        // Where it is going: Hunt, the Spartan; Crush, the aimed point and then the nearest Theban unit or building.
        bool have = false;
        Vec2 goal = gt.goal;
        if (gt.hunt) {
            if (const auto u = units_.find(gt.prey); u != units_.end() && u->second.hp > 0) goal = u->second.pos, have = true;
            else if (const auto h = heroes_.find(gt.prey); h != heroes_.end() && h->second.alive && !in_maze(h->second.pos)) goal = h->second.pos, have = true;
            else if (const auto b = beasts_.find(gt.prey); b != beasts_.end() && b->second.hp > 0 && !in_maze(b->second.pos)) goal = b->second.pos, have = true;
            else {  // it fell, or went underground: another of the same side, else anyone
                const Faction side = gt.side;
                have = find_prey(gt.pos, &side, gt.prey, gt.side, goal) || find_prey(gt.pos, nullptr, gt.prey, gt.side, goal);
            }
        } else {
            have = distance(gt.pos, gt.goal) > 2.0f;
            if (!have) {
                float best = 1e30f;
                for (const auto& [id, u] : units_)
                    if (u.hp > 0 && distance(u.pos, gt.pos) < best) best = distance(u.pos, gt.pos), goal = u.pos, have = true;
                for (const auto& [id, b] : buildings_)
                    if (b.hp > 0 && distance(b.pos, gt.pos) < best) best = distance(b.pos, gt.pos), goal = b.pos, have = true;
                for (const auto& [id, h] : heroes_)
                    if (h.alive && !in_maze(h.pos) && distance(h.pos, gt.pos) < best) best = distance(h.pos, gt.pos), goal = h.pos, have = true;
                for (const auto& [id, b] : beasts_)
                    if (b.hp > 0 && !in_maze(b.pos) && distance(b.pos, gt.pos) < best) best = distance(b.pos, gt.pos), goal = b.pos, have = true;
                gt.goal = goal;
            }
        }
        if (have) {
            const float step = std::min(distance(goal, gt.pos), (gt.hunt ? g.hunt_speed : g.crush_speed) * dt);
            gt.pos = gt.pos + normalized(goal - gt.pos) * step;
        }
        gt.stomp -= dt;
        if (gt.stomp > 0) continue;
        gt.stomp = g.giant_stomp_s;
        god_blow(gt.pos, g.giant_radius, g.giant_unit_damage, g.giant_hero_damage, g.giant_unit_damage, g.giant_building_damage, 0);
        emit({Event::Type::GodPower, uint32_t(gt.hunt ? Power::GiantHunt : Power::GiantCrush), 0, gt.pos, {}, 2});  // 2 = a stomp
    }
    giants_.erase(std::remove_if(giants_.begin(), giants_.end(), [](const Giant& gt) { return gt.left <= 0; }), giants_.end());
}

// A cue for every hero inside the Labyrinth: heard a few metres off in the direction of the nearest goal (Guide) or of the
// Minotaur (Mislead). The cue itself is the same either way: the Spartan has to decide whether to believe it.
CommandResult Sim::cast_whisper(bool guide) {
    bool any = false;
    for (const auto& [id, h] : heroes_) {
        if (!h.alive || !in_maze(h.pos)) continue;
        Vec2 subject = boss_.pos;
        if (guide) {
            float best = 1e30f;
            bool found = false;
            for (const Vec2& goal : maze_goals_)
                if (distance(goal, h.pos) < best) best = distance(goal, h.pos), subject = goal, found = true;
            if (!found) continue;
        } else if (!boss_.alive) {
            continue;
        }
        if (distance(subject, h.pos) < 1.0f) continue;
        Whisper w;
        w.id = new_id();
        w.pos = h.pos + normalized(subject - h.pos) * std::min(config_.gods.whisper_distance_m, distance(subject, h.pos));
        w.left = config_.gods.whisper_s;
        whispers_.push_back(w);
        any = true;
    }
    return any ? CommandResult::Ok : CommandResult::Invalid;
}

}  // namespace gorgo::game
