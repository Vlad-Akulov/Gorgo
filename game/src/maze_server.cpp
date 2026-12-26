// GameServer's Labyrinth hooks (kept out of game_server.cpp, like the pocket's). The layer is a second tile map the
// Sim knows (Sim::set_maze); this file builds it for the match, runs the Minotaur at 20 Hz against the heroes inside,
// and replicates the Minotaur as a monster entity (MonsterState::kind 3) in the shifted world frame.
//
//  - A hero enters and leaves on its own: Use at a portal (Sim::use_portal). Nothing pulls a hero in.
//  - The Minotaur kills a hero it catches (Sim::hurt_hero, no Kleos for Thebes: a monster kill; guess) and grows
//    stronger with every catch (nav.h levels).
//  - The first time each hero steps into the 5x5 chamber it earns the Spartans `maze_chamber_kleos` (guess).
#include <algorithm>

#include "gorgo/game/game_server.h"
#include "gorgo/game/maze_host.h"

namespace gorgo::game {

void GameServer::maze_reset() {
    maze_.reset();
    maze_entity_ = 0;
    maze_boss_alive_ = true;
    maze_wakes_ = 0;
    maze_turns_ = 0;
    maze_casts_ = 0;
    maze_haul_.clear();
    maze_below_.clear();
    if (!config_.maze) return;
    maze_ = std::make_shared<MazeHost>(match_seed_, config_.maze_season, config_.hades);
    if (!maze_->map()) {
        maze_.reset();
        return;
    }
    maze_entity_ = sim_->reserve_ids(1);
    maze_vault_first_ = sim_->reserve_ids(uint32_t(maze_->vaults().size() + 3 + MazeHost::kShrines + MazeHost::kHoards + MazeHost::kTraps + 6));  // vaults, heart, exit, hallways, shrines, hoards, traps, king, field, altar, race, way home, camp
    const std::vector<Vec2> inside = maze_->entrance_positions();
    std::vector<Vec2> surface = config_.maze_gates;
    if (surface.empty()) surface = default_maze_gates(*map_, inside.size());  // (guess: placement belongs to the map later)
    std::vector<MazePortal> portals;
    for (size_t i = 0; i < inside.size() && i < surface.size(); ++i) portals.push_back({surface[i], inside[i]});
    sim_->set_maze(maze_->map(), std::move(portals));
    if (config_.hades) sim_->open_hades(hades_mouth(*map_));
    std::vector<Vec2> pits;  // Cast below drops into the vaults' dead ends: as far from the gates as there is
    for (const auto& v : maze_->vaults()) pits.push_back(v.pos);
    sim_->set_maze_pits(std::move(pits));
    const std::vector<Vec2> dens = maze_->dens();
    maze_dens_.clear();
    for (size_t i = 0; i < dens.size(); ++i) {
        maze_dens_.push_back(sim_->add_maze_beast(dens[i], kSpartos));  // the Labyrinth's own: nothing from the surface
        sim_->sleep_sown(maze_dens_.back());                            // nothing to shoot from a doorway
    }
    maze_sown_.clear();
    for (int i = 0; i < MazeHost::kWaves; ++i) {
        maze_sown_.push_back(sim_->add_maze_beast(maze_->sown_pos(), kSpartos));
        sim_->sleep_sown(maze_sown_.back());
    }
}

// An entity that has gone cannot return under its old id once younger ones exist (flush_pending): a new one each time.
void GameServer::new_minotaur_entity() {
    maze_entity_ = sim_->reserve_ids(1);
    maze_boss_alive_ = true;
}

void GameServer::maze_rebuild() {
    maze_->regenerate();
    sim_->set_maze_map(maze_->map());
    std::vector<Vec2> pits;
    for (const auto& v : maze_->vaults()) pits.push_back(v.pos);
    sim_->set_maze_pits(std::move(pits));
    const std::vector<Vec2> dens = maze_->dens();
    for (size_t i = 0; i < maze_dens_.size() && i < dens.size(); ++i) {
        sim_->reset_maze_beast(maze_dens_[i], dens[i]);
        sim_->sleep_sown(maze_dens_[i]);
    }
    for (uint32_t id : maze_sown_) sim_->sleep_sown(id);
    // The Minotaur is there again on every visit, whole, and as strong as its deaths have made it.
    if (!sim_->boss().alive) {
        maze_->respawn(sim_->boss().deaths + sim_->boss().wakes);
        new_minotaur_entity();
    }
    sim_->revive_boss();
    maze_->set_minotaur_alive(true);
    sim_->set_boss_pos({from_cm(maze_->monster_state().x_cm), from_cm(maze_->monster_state().y_cm)});
    sim_->set_maze_exit(maze_->exit_pos(), !maze_->exit_resting());
}

void GameServer::maze_tick() {
    if (!maze_ || sim_->phase() != kPhaseRunning) return;
    const uint64_t every = std::max<uint64_t>(1, uint64_t(config_.sim.tick_hz / 20.0));
    if (sim_->tick_count() % every != 0) return;
    // The Minotaur is a javelin target (Sim::boss): the sim learns where it stands; when it was killed and comes back,
    // the host builds a new one (a level stronger for each death).
    if (sim_->boss().alive && !maze_boss_alive_) {
        maze_->respawn(sim_->boss().deaths + sim_->boss().wakes);
        new_minotaur_entity();
    } else if (sim_->boss().alive && sim_->boss().wakes > maze_wakes_) maze_->enrage(sim_->boss().wakes - maze_wakes_);  // woken while alive: stronger now
    maze_wakes_ = sim_->boss().wakes;
    maze_boss_alive_ = sim_->boss().alive;
    const MonsterState ms = maze_->monster_state();
    sim_->set_boss_pos({from_cm(ms.x_cm), from_cm(ms.y_cm)});
    std::vector<Vec2> goals;  // what a Guide whisper points at: unopened vaults, and the heart until someone reaches it
    for (const auto& v : maze_->vaults())
        if (!v.taken) goals.push_back(v.pos);
    if (!maze_->exit_resting()) goals.push_back(maze_->exit_pos());
    if (!maze_->heart_claimed()) goals.push_back(maze_->heart_pos());
    sim_->set_maze_goals(std::move(goals));
    sim_->set_maze_exit(maze_->exit_pos(), !maze_->exit_resting());
    maze_->set_minotaur_alive(maze_boss_alive_);
    maze_->chill_minotaur(sim_->boss().chill > 0);
    if (sim_->take_boss_stagger()) maze_->stagger_minotaur();
    // Every visit is to a new Labyrinth: built as a hero walks in, unless another is already below (it is never pulled
    // out from round anyone). Units the Gods cast down are set back on open floor by set_maze_map.
    std::set<uint32_t> below_now;
    for (const auto& [id, h] : sim_->heroes())
        if (h.alive && in_labyrinth(h.pos)) below_now.insert(id);
    bool entered = false, stayed = false;
    for (uint32_t id : below_now) (maze_below_.count(id) ? stayed : entered) = true;
    maze_below_ = std::move(below_now);
    if (entered && !stayed) maze_rebuild();
    std::vector<MazeHost::Body> bodies;
    for (const auto& [id, h] : sim_->heroes())
        if (h.alive && h.shield <= 0 && in_labyrinth(h.pos))
            bodies.push_back({id, h.pos, h.javelin_cd > kJavelinPeriod * 0.5f || h.dash_left > 0 || sim_->maze_lured(), h.hp > blood_price(h.owner),
                              sim_->boss().anger > 0 && sim_->boss().angry_at == h.owner});
    for (size_t i = 0; i < maze_dens_.size(); ++i)
        if (const auto it = sim_->beasts().find(maze_dens_[i]); it != sim_->beasts().end()) maze_->set_den_beast(i, it->second.hp > 0, it->second.pos);
    for (const auto& [id, h] : sim_->heroes())
        if (!h.alive || !in_labyrinth(h.pos)) {
            if (h.alive) maze_bank(id, 100);  // out by a gate with what it carried
            maze_haul_.erase(id);             // or dead, and it stays below
            maze_->forget(id);
        }
    int sown_alive = 0;
    for (uint32_t id : maze_sown_)
        if (const auto it = sim_->beasts().find(id); it != sim_->beasts().end() && it->second.hp > 0) ++sown_alive;
    maze_->set_sown_alive(sown_alive);
    const MazeHost::Outcome out = maze_->step(bodies);
    const bool turned = sim_->maze_turns() > maze_turns_ && maze_->turn(bodies);
    maze_turns_ = sim_->maze_turns();
    if (out.shifted || turned) sim_->set_maze_map(maze_->map());
    if (out.roused >= 0 && size_t(out.roused) < maze_dens_.size()) sim_->wake_sown(maze_dens_[size_t(out.roused)], maze_->dens()[size_t(out.roused)]);
    if (out.dozed >= 0 && size_t(out.dozed) < maze_dens_.size()) sim_->sleep_sown(maze_dens_[size_t(out.dozed)]);
    const uint32_t rooms_first = maze_vault_first_ + uint32_t(maze_->vaults().size() + 3);
    for (uint32_t id : out.blessed) {
        sim_->heal_hero(id);
        if (const auto h = sim_->heroes().find(id); h != sim_->heroes().end()) sim_->carry_prize(h->second.owner, config_.maze_shrine_kleos, "Labyrinth shrine");
    }
    for (uint32_t id : out.mended) sim_->mend_hero(id, 1);
    const uint32_t king_row = rooms_first + uint32_t(MazeHost::kShrines + MazeHost::kHoards + MazeHost::kTraps);
    if (out.woke) {
        const Vec2 spot[3] = {{4.0f, 0}, {-4.0f, -4.0f}, {-4.0f, 4.0f}};  // middles of floor cells: never inside a room's short walls
        for (int i = 0; i <= maze_->sown_waves() && i < int(maze_sown_.size()); ++i) sim_->wake_sown(maze_sown_[size_t(i)], maze_->sown_pos() + spot[i]);
    }
    if (out.slept)
        for (uint32_t id : maze_sown_) sim_->sleep_sown(id);
    for (const auto& [id, wave] : out.reaped)
        if (const auto it = sim_->heroes().find(id); it != sim_->heroes().end()) {
            Haul& haul = maze_haul_[id];
            haul.drachma += config_.maze_sown_drachma << wave;
            haul.goods += config_.maze_sown_goods << wave;
            haul.kleos += config_.maze_sown_kleos << wave;
            sim_->maze_find(king_row + 1, it->second.owner);
        }
    if (const auto it = sim_->heroes().find(out.bled); it != sim_->heroes().end()) {  // Ares pays for what he drinks
        const uint8_t owner = it->second.owner;
        Haul& haul = maze_haul_[out.bled];
        haul.drachma += config_.maze_blood_drachma * maze_->blood_given();
        haul.goods += config_.maze_blood_goods * maze_->blood_given();
        haul.kleos += config_.maze_blood_kleos * maze_->blood_given();
        sim_->hurt_hero(out.bled, blood_price(owner), 0);
        sim_->maze_find(king_row + 2, owner);
    }
    if (const auto it = sim_->heroes().find(out.raced); it != sim_->heroes().end()) {
        Haul& haul = maze_haul_[out.raced];
        haul.drachma += config_.maze_race_drachma, haul.goods += config_.maze_race_goods, haul.kleos += config_.maze_race_kleos;
        sim_->maze_find(king_row + 3, it->second.owner);
    }
    if (out.gilded && !sim_->boss().alive) {  // the gold wakes him, even if he has been killed on this visit
        maze_->respawn(sim_->boss().deaths + sim_->boss().wakes);
        new_minotaur_entity();
        sim_->revive_boss();
        maze_->set_minotaur_alive(true);
        maze_boss_alive_ = true;
    }
    for (const auto& [id, h] : out.hoards)
        if (const auto it = sim_->heroes().find(id); it != sim_->heroes().end())
        {  // silver, bales, a bit of both, or honour: what this visit's hoard holds, and more for each one already carried
            struct Share { int drachma, goods, kleos; };  // percent of the configured silver and goods, times the shrine's Kleos
            constexpr Share kShares[MazeHost::kPrizes] = {{100, 100, 0}, {300, 0, 0}, {0, 300, 0}, {0, 0, 2}};
            const Share k = kShares[maze_->hoard_kind(h)];
            Haul& haul = maze_haul_[id];
            const int times = std::clamp(++haul.rooms, 1, config_.maze_haul_shares);
            haul.drachma += times * config_.maze_hoard_drachma * k.drachma / 100;
            haul.goods += times * config_.maze_hoard_goods * k.goods / 100;
            haul.kleos += times * config_.maze_shrine_kleos * k.kleos;
            sim_->maze_find(rooms_first + uint32_t(MazeHost::kShrines + h), it->second.owner);
        }
    // Whoever the Gods cast down has something to find too: treasure for their city, and the shrines' mending.
    if (sim_->casts() != maze_casts_) maze_casts_ = sim_->casts(), maze_->refill();
    std::vector<std::pair<uint32_t, Vec2>> below;
    for (const auto& [id, u] : sim_->units())
        if (u.hp > 0 && in_labyrinth(u.pos)) below.push_back({id, u.pos});
    for (const auto& [id, at] : below) {
        if (maze_->raid(at) >= 0) sim_->unit_finds(id, config_.maze_unit_hoard_silver);
        const Unit& u = sim_->units().at(id);
        if (u.hp < stats_of(u.kind).hp && maze_->drink(at)) sim_->heal_unit(id);
    }
    for (uint32_t id : out.escaped) {
        const auto it = sim_->heroes().find(id);
        if (it == sim_->heroes().end() || sim_->portals().empty()) continue;
        const int deeds = maze_->deeds(id);
        // Percent of the configured prize: the old even share, a silver chest, the bull's glory, a merchant's bales.
        struct Share { int drachma, kleos, goods; };
        constexpr Share kShares[MazeHost::kPrizes] = {{100, 100, 100}, {225, 50, 34}, {50, 200, 34}, {50, 50, 234}};
        const Share k = kShares[maze_->prize(id)];
        sim_->pay_maze_loot(maze_vault_first_ + uint32_t(maze_->vaults().size() + 1), it->second.owner,
                            config_.maze_exit_drachma * k.drachma / 100 + deeds * config_.maze_deed_drachma,
                            config_.maze_exit_kleos * k.kleos / 100 + deeds * config_.maze_deed_kleos, config_.maze_exit_goods * k.goods / 100, true, true, "Labyrinth way out");
        const bool gold = maze_->gilded(id);
        if (gold) {
            maze_bank(id, config_.maze_king_haul_pct);
            sim_->pay_maze_loot(king_row, it->second.owner, config_.maze_king_drachma, config_.maze_king_kleos, 0, false, false, "Labyrinth King's gold");
        } else {
            maze_bank(id, config_.maze_haul_exit_pct);
        }
        maze_->forget(id);
        sim_->teleport_hero(id, sim_->way_home());
    }
    for (const auto& [id, v] : out.looted) {
        if (const auto it = sim_->heroes().find(id); it != sim_->heroes().end())
            sim_->pay_maze_loot(maze_vault_first_ + uint32_t(v), it->second.owner, config_.maze_vault_drachma, config_.maze_vault_kleos, config_.maze_vault_goods, true, true, "Labyrinth vault");
    }
    for (uint32_t id : out.caught) {
        const auto it = sim_->heroes().find(id);
        if (it == sim_->heroes().end()) continue;
        const int max_hp = sim_->hero_max_hp(it->second.owner);
        const int dmg = config_.maze_catch_pct >= 100 ? 100000 : std::max(1, max_hp * config_.maze_catch_pct / 100);
        if (const auto h = maze_haul_.find(id); h != maze_haul_.end()) {  // the goring knocks some of it loose
            const int keep = 100 - config_.maze_haul_spill_pct;
            h->second.drachma = h->second.drachma * keep / 100, h->second.goods = h->second.goods * keep / 100, h->second.kleos = h->second.kleos * keep / 100;
        }
        sim_->hurt_hero(id, dmg, 0);  // a catch hurts; the Minotaur then feeds for 2 s, which is the runner's chance
    }
    for (uint32_t id : out.spiked)
        if (const auto it = sim_->heroes().find(id); it != sim_->heroes().end())
            sim_->hurt_hero(id, std::max(1, sim_->hero_max_hp(it->second.owner) * config_.maze_trap_pct / 100), 0);
    for (uint32_t id : out.reached)
        if (const auto h = sim_->heroes().find(id); h != sim_->heroes().end()) sim_->carry_prize(h->second.owner, config_.maze_chamber_kleos, "Labyrinth chamber reached");
}

int GameServer::blood_price(uint8_t owner) const { return std::max(1, sim_->hero_max_hp(owner) * MazeHost::kBloodPct / 100); }

MazeSight GameServer::maze_sight(uint32_t hero) const {
    MazeSight s;
    for (const auto& h : maze_->hoards())
        if (!h.taken) s.treasure.push_back(h.pos);
    for (const auto& v : maze_->vaults())
        if (!v.taken) s.vaults.push_back(v.pos);
    s.exit = maze_->exit_pos();
    s.exit_open = !maze_->exit_resting();
    const MonsterState bull = maze_->monster_state();
    s.minotaur = {from_cm(bull.x_cm), from_cm(bull.y_cm)};
    s.minotaur_alive = maze_boss_alive_;
    const std::vector<Vec2> traps = maze_->traps();
    for (size_t i = 0; i < traps.size(); ++i) s.traps.push_back({traps[i], maze_->trap_phase(i), i >= MazeHost::kFireFrom});
    s.rooms = maze_haul(hero).rooms;
    if (maze_->blood_given() == 0) s.altar = maze_->blood_pos();
    s.racing = maze_->race_stone() >= 0;
    if (!maze_->race_won()) s.race = s.racing ? maze_->stone_pos(maze_->race_stone()) : maze_->race_pos();
    return s;
}

void GameServer::maze_bank(uint32_t hero, int pct) {
    const auto haul = maze_haul_.find(hero);
    const auto h = sim_->heroes().find(hero);
    if (haul == maze_haul_.end() || h == sim_->heroes().end()) return;
    const Haul& c = haul->second;
    if (c.drachma > 0 || c.goods > 0 || c.kleos > 0)
        sim_->pay_maze_loot(maze_vault_first_ + uint32_t(maze_->vaults().size() + 1), h->second.owner, c.drachma * pct / 100, c.kleos * pct / 100,
                            c.goods * pct / 100, false, false, "Labyrinth treasure carried out");
    maze_haul_.erase(haul);
}

void GameServer::maze_publish() {
    if (!maze_) return;
    // The goals, for the Spartan's HUD and markers: a row per vault (reserved[0] = 1 once taken) and the heart of the maze.
    uint8_t vbuf[net::kMaxEntityStateSize];
    for (size_t i = 0; i <= maze_->vaults().size(); ++i) {
        const bool heart = i == maze_->vaults().size();
        const Vec2 p = heart ? maze_->heart_pos() : maze_->vaults()[i].pos;
        NodeState s;
        s.x_cm = to_cm(p.x), s.y_cm = to_cm(p.y);
        s.owner = heart ? kObjHeart : kObjVault;
        s.reserved[0] = heart ? maze_->heart_claimed() : maze_->vaults()[i].taken;
        if (heart && !maze_haul_.empty()) {  // what the hero carries, for its panel: silver in fives, bales, and (above the taken bit) Kleos
            const Haul& c = maze_haul_.begin()->second;
            s.progress = uint8_t(std::min(255, c.drachma / 5));
            s.reserved[0] = uint8_t(s.reserved[0] | std::min(127, c.kleos) << 1);
            s.reserved[1] = uint8_t(std::min(255, c.goods));
        }
        s.pack(std::span<uint8_t>(vbuf, net::kMaxEntityStateSize));
        upsert(maze_vault_first_ + uint32_t(i), kTypeObjective, vbuf, kNodeStateSize, p, 0, Faction::None);
    }
    const auto row = [&](size_t i, Vec2 at, NodeState& s) {
        s.pack(std::span<uint8_t>(vbuf, net::kMaxEntityStateSize));
        upsert(maze_vault_first_ + uint32_t(maze_->vaults().size() + i), kTypeObjective, vbuf, kNodeStateSize, at, 0, Faction::None);
    };
    for (uint8_t i = 0; i < sim_->player_count(); ++i) {  // the way up, and what is being carried home from it
        const Player& p = *sim_->player(i);
        if (p.faction != Faction::Sparta) continue;
        const int carried = sim_->carried_kleos(i);
        const size_t home = maze_->vaults().size() + 3 + MazeHost::kShrines + MazeHost::kHoards + MazeHost::kTraps + 4;
        NodeState s;
        s.x_cm = to_cm(sim_->way_home().x), s.y_cm = to_cm(sim_->way_home().y);
        s.owner = kObjWayHome, s.progress = p.prize_fate;
        s.reserved[0] = uint8_t(std::min(255, carried));
        s.pack(std::span<uint8_t>(vbuf, net::kMaxEntityStateSize));
        upsert(maze_vault_first_ + uint32_t(home), kTypeObjective, vbuf, kNodeStateSize, sim_->way_home(), 0, Faction::None);
        if (carried > 0 && map_->has_start("sparta")) {
            const Vec2 camp = map_->start("sparta");
            s.x_cm = to_cm(camp.x), s.y_cm = to_cm(camp.y);
            s.owner = kObjCamp;
            s.pack(std::span<uint8_t>(vbuf, net::kMaxEntityStateSize));
            upsert(maze_vault_first_ + uint32_t(home + 1), kTypeObjective, vbuf, kNodeStateSize, camp, 0, Faction::None);
        }
        break;
    }
    NodeState exit;
    exit.x_cm = to_cm(maze_->exit_pos().x), exit.y_cm = to_cm(maze_->exit_pos().y);
    exit.owner = kObjExit, exit.reserved[0] = maze_->exit_resting();
    exit.reserved[1] = uint8_t(maze_->latest_prize());  // so the hero can be told what this visit's way out holds
    row(1, maze_->exit_pos(), exit);
    NodeState halls;
    halls.owner = kObjShift;
    links_to_row(maze_->links(), halls, maze_->build_number());
    row(2, maze_->heart_pos(), halls);
    for (int i = 0; i < MazeHost::kShrines + MazeHost::kHoards; ++i) {
        const bool altar = i < MazeHost::kShrines;
        const Vec2 at = altar ? maze_->shrines()[size_t(i)].pos : maze_->hoards()[size_t(i - MazeHost::kShrines)].pos;
        NodeState s;
        s.x_cm = to_cm(at.x), s.y_cm = to_cm(at.y);
        s.owner = altar ? kObjAltar : kObjHoard;
        s.reserved[0] = altar ? maze_->shrines()[size_t(i)].rest > 0 : maze_->hoards()[size_t(i - MazeHost::kShrines)].taken;
        row(size_t(3 + i), at, s);
    }
    const std::vector<Vec2> traps = maze_->traps();
    for (size_t i = 0; i < traps.size(); ++i) {
        NodeState s;
        s.x_cm = to_cm(traps[i].x), s.y_cm = to_cm(traps[i].y);
        s.owner = kObjTrap;
        s.progress = uint8_t(maze_->trap_phase(i));
        s.reserved[0] = i >= MazeHost::kFireFrom;
        row(size_t(3 + MazeHost::kShrines + MazeHost::kHoards) + i, traps[i], s);
    }
    {
        const size_t after = size_t(3 + MazeHost::kShrines + MazeHost::kHoards + MazeHost::kTraps);
        NodeState king;
        king.x_cm = to_cm(maze_->king_pos().x), king.y_cm = to_cm(maze_->king_pos().y);
        king.owner = kObjKing;
        king.progress = uint8_t(maze_->king_hold_pct());
        king.reserved[0] = maze_->king_taken() ? 1 : 0;
        for (uint32_t id : maze_below_)
            if (maze_->gilded(id)) king.reserved[0] = 2;
        row(after, maze_->king_pos(), king);
        NodeState field;
        field.x_cm = to_cm(maze_->sown_pos().x), field.y_cm = to_cm(maze_->sown_pos().y);
        field.owner = kObjSown;
        field.progress = uint8_t(maze_->sow_hold_pct());
        field.reserved[0] = uint8_t(maze_->sown_waves()), field.reserved[1] = maze_->wave_up() ? 1 : 0;
        row(after + 1, maze_->sown_pos(), field);
        NodeState altar;
        altar.x_cm = to_cm(maze_->blood_pos().x), altar.y_cm = to_cm(maze_->blood_pos().y);
        altar.owner = kObjBlood;
        altar.progress = uint8_t(maze_->blood_hold_pct());
        altar.reserved[0] = uint8_t(maze_->blood_given()), altar.reserved[1] = maze_->blood_refused() ? 1 : 0;
        row(after + 2, maze_->blood_pos(), altar);
        NodeState race;
        race.x_cm = to_cm(maze_->race_pos().x), race.y_cm = to_cm(maze_->race_pos().y);
        race.owner = kObjRace;
        race.progress = uint8_t(maze_->race_pct());
        race.reserved[0] = uint8_t(maze_->race_stone() >= 0 ? maze_->race_stone() + 1 : (maze_->race_won() ? 10 : 0));
        race.reserved[1] = uint8_t(maze_->race_touched());
        row(after + 3, maze_->race_pos(), race);
    }
    if (!maze_boss_alive_) return;  // (a dead Minotaur vanishes from the clients' world)
    uint8_t buf[net::kMaxEntityStateSize];
    const MonsterState s = maze_->monster_state();
    s.pack(std::span<uint8_t>(buf, net::kMaxEntityStateSize));
    upsert(maze_entity_, kTypeMonster, buf, kMonsterStateSize, {from_cm(s.x_cm), from_cm(s.y_cm)}, 0, Faction::None);
}

}  // namespace gorgo::game
