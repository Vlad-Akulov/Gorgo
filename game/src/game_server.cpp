#include "gorgo/game/game_server.h"
#include "sim_tuning.h"
#include "gorgo/game/kleos_log.h"
#include "gorgo/game/pocket_host.h"
#include "gorgo/game/mapgen.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>

namespace gorgo::game {

namespace {
}

namespace {
// A live client sends many packets a second, so one this long without a word has crashed or lost its network.
constexpr double kDeadSilence = 1.0;
// How long a returning player's join waits for that silence before being refused.
constexpr double kRejoinWait = 2.0;
net::ServerConfig make_net_config(const GameServerConfig& c) {
    net::ServerConfig n;
    n.protocol_id = kProtocolId;
    n.max_clients = c.max_clients;
    n.secret = c.secret;
    n.connection.channels = game_channels();
    n.send_rate = 60.0;
    return n;
}
constexpr double kThebanSnapshotHz = 20.0;
constexpr double kWatcherSnapshotHz = 30.0;
}  // namespace

GameServer::GameServer(net::Transport& transport, std::shared_ptr<const GameMap> map, const GameServerConfig& config)
    : map_(std::move(map)), config_(config), schema_(make_schema()), server_(transport, make_net_config(config)) {
    peers_.resize(config_.max_clients);
    reset_match();
}

size_t GameServer::humans() const {
    size_t n = 0;
    for (const Seat& s : seats_) n += s.human();
    return n;
}

void GameServer::save_kleos_log_once() {
    if (config_.kleos_log_dir.empty() || !sim_ || kleos_log_saved_ || sim_->kleos_log().empty()) return;
    kleos_log_saved_ = true;
    const std::string path = save_kleos_log(config_.kleos_log_dir, *sim_);
    if (path.empty()) std::fprintf(stderr, "gorgo_server: could not write the Kleos log into %s\n", config_.kleos_log_dir.c_str());
    else std::printf("gorgo_server: Kleos log saved: %s (and .csv)\n", path.c_str());
    std::fflush(stdout);
}

void GameServer::reset_match() {
    save_kleos_log_once();  // (a match left before its end)
    kleos_log_saved_ = false;
    // A new world. Anyone still connected is disconnected: they reconnect and are
    // welcomed into the new match, which keeps old and new snapshots apart.
    for (uint16_t c = 0; c < peers_.size(); ++c)
        if (peers_[c].connected) server_.disconnect(c);
    ++matches_started_;
    match_seed_ = uint32_t((uint64_t(config_.base_seed) * 2654435761u + matches_started_ * 40503u) & 0xFFFFFFFFu);
    SimConfig match_config = config_.sim;
    match_config.kleos_log = !config_.kleos_log_dir.empty();
    match_config.weapon_seed = match_seed_;  // the shop's weapons differ every match
    if (config_.fresh_maps) {
        if (auto m = generate_map(match_seed_)) map_ = std::make_shared<const GameMap>(std::move(*m));
    }
    sim_ = std::make_unique<Sim>(map_, match_config);
    writer_ = std::make_unique<net::ReplicationWriter>(schema_);
    seats_.clear();
    seats_.resize(5);
    sim_->add_player(Faction::Sparta, "Sparta", true);
    sim_->add_player(Faction::Thebes, "Thebes", true);
    sim_->add_player(Faction::Gods, "Gods", true);
    sim_->add_player(Faction::Merchants, "Merchants", true);
    sim_->add_player(Faction::Athens, "Athens", true);
    for (Peer& p : peers_) p = Peer{};
    live_.clear();
    previous_live_.clear();
    work_ids_.clear();  // ids start again with the new world
    relic_seen_id_ = relic_bearer_ = relic_drop_id_ = 0;
    over_since_ = empty_since_ = -1;
    over_ticks_ = 0;
    tick_clock_ = -1;
    if (config_.monsters) {
        std::string err;
        config_.monsters->set_map(map_);
        if (!config_.monsters->reset(match_seed_, &err)) std::fprintf(stderr, "monsters: %s\n", err.c_str());
        monster_first_id_ = sim_->reserve_ids(uint32_t(config_.monsters->size()));
    }
    god_fx_id_ = sim_->reserve_ids(1);
    prices_id_ = sim_->reserve_ids(1);
    pocket_reset();
    maze_reset();
}

void GameServer::announce_closing() {
    for (uint16_t c = 0; c < peers_.size(); ++c)
        if (peers_[c].connected) server_.send(c, kChannelReliable, encode_closing());
}

void GameServer::close() {
    for (uint16_t c = 0; c < peers_.size(); ++c)
        if (peers_[c].connected) server_.disconnect(c);
}

void GameServer::update(double now) {
    now_ = now;
    server_.update(now);
    handle_net_events();
    for (uint16_t c = 0; c < peers_.size(); ++c) {
        if (!peers_[c].connected) continue;
        handle_messages(c);
        if (peers_[c].waiting) {
            const Join again = *peers_[c].waiting;
            peers_[c].waiting.reset();
            on_join(c, again);
        }
        if (peers_[c].player == kNone && !peers_[c].argo && !peers_[c].spectator && now - peers_[c].connected_at > config_.join_timeout) server_.disconnect(c);
    }

    if (tick_clock_ < 0) tick_clock_ = now;
    const double dt = sim_->dt();
    int steps = 0;
    while (now - tick_clock_ >= dt) {
        tick_clock_ += dt;
        if (++steps > 5) {  // we fell behind: drop the backlog rather than chase it
            tick_clock_ = now;
            break;
        }
        step();
    }

    if (sim_->phase() == kPhaseOver) {
        if (over_since_ < 0) over_since_ = now;
        save_kleos_log_once();
        if (now - over_since_ >= config_.result_screen_seconds) reset_match();
    }
    bool watched = humans() > 0;
    for (const Peer& pr : peers_) watched |= pr.connected && (pr.spectator || pr.argo);  // a spectator or the Argo keeps an all-bot match going
    for (const Seat& s : seats_) watched |= now < s.held_until;              // and so does a seat waiting for its player
    if (!watched && sim_->phase() != kPhaseWaiting) {
        if (empty_since_ < 0) empty_since_ = now;
        if (now - empty_since_ > 15.0) reset_match();  // nobody is watching: start fresh
    } else {
        empty_since_ = -1;
    }
}

void GameServer::handle_net_events() {
    net::NetEvent e;
    while (server_.poll_event(e)) {
        if (e.client >= peers_.size()) continue;
        if (e.type == net::NetEvent::Type::Connected) {
            peers_[e.client] = Peer{};
            peers_[e.client].connected = true;
            peers_[e.client].connected_at = now_;
        } else {
            drop_client(e.client, e.reason);
        }
    }
}

void GameServer::drop_client(uint16_t client, net::DisconnectReason reason) {
    Peer& p = peers_[client];
    if (p.spectator) writer_->remove_client(client);
    if (p.player != kNone) {
        Seat& s = seats_[p.player];
        s.client = 0xFFFF;
        const bool lost = reason == net::DisconnectReason::TimedOut || reason == net::DisconnectReason::ProtocolError;
        if (lost && s.key != 0) s.held_until = now_ + config_.seat_hold_seconds;
        sim_->set_bot(p.player, config_.bots_fill_seats);
        writer_->remove_client(client);
    }
    p = Peer{};
}

void GameServer::on_join(uint16_t client, const Join& j) {
    Peer& peer = peers_[client];
    if (peer.player != kNone || peer.argo || peer.spectator) return;  // already seated
    if (j.faction == Faction::Argo) return pocket_join_argo(client);
    if (j.faction == Faction::Gods) {  // the game runs the Gods itself: nobody sits there
        server_.send(client, kChannelReliable, encode_denied(DenyReason::SeatTaken));
        return;
    }
    if (j.faction == Faction::Spectator) {  // no seat: the bots play, the spectator sees everything
        peer.spectator = true;
        writer_->add_client(client);
        Welcome w;
        w.player = 255;
        w.faction = Faction::Spectator;
        w.tick_hz = uint16_t(config_.sim.tick_hz);
        w.kleos_goal = uint16_t(config_.sim.kleos_goal);
        w.match_seconds = uint16_t(config_.sim.match_seconds);
        w.seed = match_seed_;
        w.map = config_.fresh_maps ? std::string(kFreshMapName) : config_.map_name;
        w.maze = maze_ != nullptr;
        w.maze_season = config_.maze_season;
        w.hades = w.maze && config_.hades;
        server_.send(client, kChannelReliable, encode(w));
        server_.set_send_rate(client, 30.0);
        if (sim_->phase() == kPhaseWaiting) sim_->begin_match();
        return;
    }
    DenyReason refusal = DenyReason::SeatTaken;
    for (uint8_t i = 0; i < seats_.size(); ++i) {
        const Player* pl = sim_->player(i);
        if (pl->faction != j.faction) continue;
        Seat& seat = seats_[i];
        const bool theirs = j.key != 0 && seat.key == j.key;
        if (seat.human()) {
            if (!theirs) continue;
            // Their own seat, still attached to an old connection. Take it over once that one has gone quiet; a player
            // who is still there (a second copy started with the same key) keeps it.
            if (server_.silence(seat.client) < kDeadSilence) {
                if (now_ - peer.connected_at < kRejoinWait) {
                    peer.waiting = j;
                    return;
                }
                continue;
            }
            const uint16_t old = seat.client;
            drop_client(old, net::DisconnectReason::LocalRequest);
            server_.disconnect(old);
        } else if (!theirs && now_ < seat.held_until) {
            refusal = DenyReason::SeatHeld;
            continue;
        }
        seat.client = client;
        seat.key = j.key;
        seat.held_until = 0;
        peer.player = i;
        sim_->set_bot(i, false);
        writer_->add_client(client);
        Welcome w;
        w.player = i;
        w.faction = j.faction;
        w.tick_hz = uint16_t(config_.sim.tick_hz);
        w.kleos_goal = uint16_t(config_.sim.kleos_goal);
        w.match_seconds = uint16_t(config_.sim.match_seconds);
        w.seed = match_seed_;
        w.map = config_.fresh_maps ? std::string(kFreshMapName) : config_.map_name;
        w.maze = maze_ != nullptr;
        w.maze_season = config_.maze_season;
        w.hades = w.maze && config_.hades;
        server_.send(client, kChannelReliable, encode(w));
        server_.set_send_rate(client, j.faction == Faction::Sparta ? 60.0 : 30.0);
        pocket_welcome(client);
        if (sim_->phase() == kPhaseWaiting) sim_->begin_match();
        return;
    }
    server_.send(client, kChannelReliable, encode_denied(refusal));
}

void GameServer::send_seats(uint16_t client) {
    std::vector<SeatInfo> rows;
    for (uint8_t i = 0; i < seats_.size(); ++i) {
        const Seat& s = seats_[i];
        SeatState state = SeatState::Bot;
        // A seat whose connection has gone quiet is as good as dropped: its player can already take it back.
        if (s.human()) state = server_.silence(s.client) < kDeadSilence ? SeatState::Player : SeatState::Held;
        else if (now_ < s.held_until) state = SeatState::Held;
        rows.push_back({sim_->player(i)->faction, state});
    }
    server_.send(client, kChannelReliable, encode_seats(rows));
}

void GameServer::handle_messages(uint16_t client) {
    std::vector<uint8_t> m;
    Peer& peer = peers_[client];
    // Reliable: join and commands. A flood is bounded by the net layer; we also cap per call.
    for (int n = 0; n < 64 && server_.receive(client, kChannelReliable, m); ++n) {
        const auto kind = message_kind(m);
        if (!kind) continue;
        if (*kind == uint8_t(UpMessage::Join)) {
            if (auto j = decode_join(m)) on_join(client, *j);
            else server_.send(client, kChannelReliable, encode_denied(DenyReason::BadRequest));
        } else if (*kind == uint8_t(UpMessage::Lobby) && peer.player == kNone && !peer.argo && !peer.spectator) {
            peer.connected_at = now_;  // someone reading the menu: not the silent stranger join_timeout is for
            send_seats(client);
        } else if (*kind == uint8_t(UpMessage::Command) && peer.player != kNone) {
            if (auto c = decode_command(m)) server_.send(client, kChannelReliable, encode_command_reply(sim_->command(peer.player, *c)));
        } else if (*kind == uint8_t(UpMessage::PocketOrders) && peer.argo) {
            pocket_orders(client, m);
        }
    }
    for (int n = 0; n < 16 && server_.receive(client, kChannelInput, m); ++n) {
        if (peer.player == kNone) continue;
        auto inputs = decode_inputs(m);
        if (!inputs) continue;
        // Each message repeats recent inputs; apply the newest one we have not applied.
        for (const HeroInput& in : *inputs) {
            if (peer.have_input && int32_t(in.seq - peer.last_input) <= 0) continue;
            peer.have_input = true;
            peer.last_input = in.seq;
            sim_->set_hero_input(peer.player, in);
        }
    }
    for (int n = 0; n < 16 && server_.receive(client, kChannelSnapshot, m); ++n)
        if (peer.player != kNone || peer.spectator) writer_->on_ack(client, m);
}

void GameServer::advance() {
    if (sim_->phase() == kPhaseRunning)
        for (uint8_t i = 0; i < seats_.size(); ++i)
            if (!seats_[i].human() && sim_->player(i)->bot && (config_.gods_bot || sim_->player(i)->faction != Faction::Gods)) {
                if (maze_ && sim_->player(i)->faction == Faction::Sparta) seats_[i].bot.see_maze(maze_sight(sim_->player(i)->hero));
                seats_[i].bot.think(*sim_, i);
            }
    step_monsters();  // before the tick, so a unit it kills is swept out by this tick instead of lingering at 0 hp
    sim_->tick();
    std::vector<Event> fresh = sim_->take_events();
    for (const Event& e : fresh) tick_events_.push_back(e);
    pocket_events(fresh, sim_->take_bashes());
    pocket_tick();
    maze_tick();
}

void GameServer::step() {
    advance();
    publish();
    send_snapshots();
    send_events();
}

bool GameServer::step_headless() {
    if (sim_->phase() == kPhaseWaiting) sim_->begin_match();
    tick_events_.clear();
    advance();
    return sim_->phase() == kPhaseRunning;
}

bool apply_match_rules(GameServerConfig& cfg, const std::string& pace, bool classic_economy) {
    // One setting for the length of a match: the Kleos goal and the clock scale together (earn rates are the same, so a longer
    // match is a bigger goal). quick = the old test pace (180 Kleos, 15 min), standard = 2x, long = 3x.
    if (pace == "quick") cfg.sim.kleos_goal = 180, cfg.sim.match_seconds = 900.0f;
    else if (pace == "long") cfg.sim.kleos_goal = 540, cfg.sim.match_seconds = 2100.0f;
    else if (pace == "standard") cfg.sim.kleos_goal = 360, cfg.sim.match_seconds = 1500.0f;
    else return false;
    cfg.sim.world_events.take_turns = true;  // the nations are offered pacts in turn
    cfg.sim.economy.tiered = !classic_economy;  // wood, sawmills and blueprints (docs/prototype.md)
    cfg.sim.economy.scarce = !classic_economy;  // small prices and a slow start (docs/features/scarce-economy.md)
    cfg.sim.neutral_start = true;  // nobody is at war until they say so or are hit (docs/features/relations.md)
    return true;
}

// Monsters think at 20 Hz of match time. They hunt living heroes (not on respawn protection) and Theban units, and
// only while the match runs; before and after that they just patrol.
void GameServer::step_monsters() {
    if (!config_.monsters) return;
    const uint64_t t20 = sim_->tick_count() * 20 / uint64_t(config_.sim.tick_hz);
    std::vector<MonsterHost::Target> targets;
    if (sim_->phase() == kPhaseRunning) {
        for (const auto& [id, h] : sim_->heroes())
            if (h.alive && h.shield <= 0) targets.push_back({id, true, {to_cm(h.pos.x), to_cm(h.pos.y)}});
        for (const auto& [id, u] : sim_->units())
            if (u.hp > 0) targets.push_back({id, false, {to_cm(u.pos.x), to_cm(u.pos.y)}});
    }
    for (const MonsterHost::Hit& h : config_.monsters->step(t20, targets)) {
        if (h.hero) sim_->hurt_hero(h.target, h.damage, config_.monster_hero_kill_kleos_pct);
        else sim_->hurt_unit(h.target, h.damage);
    }
}

void GameServer::upsert(uint32_t id, uint8_t type, const uint8_t* state, size_t size, Vec2 pos, uint8_t owner, Faction f) {
    const uint32_t tag = uint32_t(vis_.size());
    vis_.push_back({type, pos, owner, f});
    if (const Relic& r = sim_->relic(); r.id && (id == r.carrier || id == r.bearer)) vis_.back().tell = r.robbed;
    live_.push_back(id);
    Pending p;
    p.id = id, p.type = type, p.tag = tag;
    p.state.assign(state, state + size);
    pending_.push_back(std::move(p));
}

void GameServer::flush_pending() {
    // New entities must be created in increasing id order (ids are never reused,
    // and spawn_as refuses to go backwards), so apply everything sorted by id.
    std::sort(pending_.begin(), pending_.end(), [](const Pending& a, const Pending& b) { return a.id < b.id; });
    for (const Pending& p : pending_) {
        if (!writer_->info(p.id)) {
            if (!writer_->spawn_as(p.id, p.type, p.state, p.tag)) ++refused_rows_;
        } else {
            auto dst = writer_->state(p.id);
            std::copy(p.state.begin(), p.state.end(), dst.begin());
            writer_->set_tag(p.id, p.tag);
        }
    }
    pending_.clear();
}

void GameServer::publish() {
    vis_.clear();
    previous_live_.swap(live_);
    live_.clear();
    uint8_t buf[net::kMaxEntityStateSize];
    std::span<uint8_t> out(buf, net::kMaxEntityStateSize);

    for (const auto& [id, u] : sim_->units()) {
        UnitState s;
        s.x_cm = to_cm(u.pos.x), s.y_cm = to_cm(u.pos.y);
        s.hp = uint16_t(std::max(0, u.hp));
        s.heading = uint8_t(int(std::lround((u.heading < 0 ? u.heading + 6.2831853f : u.heading) * (255.0f / 6.2831853f))) & 0xFF);
        s.kind = uint8_t(u.kind);
        s.faction = uint8_t(uint8_t(Faction::Thebes) | (u.sick ? kUnitSickBit : 0) | (u.sown ? kUnitShadeBit : 0) | uint8_t(uint8_t(u.posture) << kUnitPostureShift));
        s.flags = (u.hurt > 0 ? kFlagHurt : 0) | (u.moving ? kFlagMoving : 0) | (u.cargo > 0 || u.timber > 0 || u.ore || u.bar || u.fire > 0 ? kFlagLoaded : 0) | (u.order == Unit::Order::Attack && u.cooldown > 0 ? kFlagAttacking : 0) | (u.windup > 0 ? kFlagWindup : 0) |
                  (u.order == Unit::Order::Attack && u.cooldown > 0 && u.cooldown <= kStrikeLead ? kFlagStrike : 0) |
                  (u.chill > 0 ? kFlagChilled : 0) | (u.burn > 0 ? kFlagBurning : 0);
        s.order = uint8_t((u.order == Unit::Order::Idle && (u.job || u.route[0]) ? kOrderBusy : uint8_t(u.order)) | (u.ore ? kOrderOre : 0) | (u.bar ? kOrderBar : 0) | (u.fire > 0 ? kOrderFire : 0));
        if (u.giant) s.order |= kOrderGiant;
        if (u.stone > 0) s.order |= kOrderStone, s.flags = uint8_t(s.flags & ~(kFlagMoving | kFlagAttacking | kFlagStrike | kFlagWindup));
        s.owner = u.owner;
        s.pack(out);
        upsert(id, kTypeUnit, buf, kUnitStateSize, u.pos, u.owner, Faction::Thebes);
        if (u.kind == UnitKind::Ballista) vis_.back().eyes = stats_of(u.kind).reach + 3.0f;
    }
    for (const auto& [id, h] : sim_->heroes()) {
        HeroState s;
        s.x_cm = to_cm(h.pos.x), s.y_cm = to_cm(h.pos.y);
        s.z_cm = int16_t(std::clamp(to_cm(h.z), -32000, 32000));
        s.yaw = uint16_t(int(std::lround(h.yaw * (65536.0f / 6.2831853f))) & 0xFFFF);
        s.pitch = int16_t(std::clamp(int(h.pitch * (32767.0f / 1.5707963f)), -32767, 32767));
        s.hp = uint16_t(std::max(0, h.hp));
        s.rage = uint8_t(std::clamp(h.rage, 0, 255));
        s.flags = (h.hurt > 0 ? kFlagHurt : 0) | (h.alive ? 0 : kFlagDead) | (h.z > sim_->map().ground_height(h.pos) + 0.05f ? kFlagAirborne : 0) | (length(h.vel) > 0.5f ? kFlagMoving : 0) | (h.bash_held ? kFlagBashHeld : 0) | (h.stone > 0 ? kFlagWindup : 0) | (h.freezing ? kFlagFreezing : 0);  // (for a hero the windup bit means stone)
        // while the bow is drawn the same bar fills with the draw
        s.cooldown = uint8_t(std::clamp(int((h.draw > 0 ? std::max(0.0f, 1.0f - h.draw / kBowFull) : h.javelin_cd / kJavelinPeriod) * 255.0f), 0, 255));
        s.owner = h.owner;
        s.vx_cms = int16_t(std::clamp(to_cm(h.vel.x), -32000, 32000));
        s.vy_cms = int16_t(std::clamp(to_cm(h.vel.y), -32000, 32000));
        s.input_seq = uint16_t(h.applied_seq & 0xFFFF);
        s.vz_cms = int16_t(std::clamp(to_cm(h.vz), -32000, 32000));
        s.slow_pct = uint8_t(std::clamp(100 - sim_->effective_speed_pct(id), 0, 100));  // the pocket's slow and Lame foot
        s.dash_ms = uint8_t(std::clamp(int(std::lround(std::max(0.0f, h.dash_left) * 1000.0f)), 0, 255));
        s.bash_cd_cs = uint8_t(std::clamp(int(std::lround(std::max(0.0f, h.bash_cd) * 100.0f)), 0, 255));
        s.reserved = h.bash_held ? 1 : 0;
        s.reserved = uint8_t(h.sick ? kHeroSickBit : 0);
        s.pack(out);
        upsert(id, kTypeHero, buf, kHeroStateSize, h.pos, h.owner, Faction::Sparta);
    }
    for (const auto& [id, b] : sim_->buildings()) {
        BuildingState s;
        s.x_cm = to_cm(b.pos.x), s.y_cm = to_cm(b.pos.y);
        s.hp = uint16_t(std::max(0, b.hp));
        s.kind = uint8_t(b.kind);
        s.faction = uint8_t(b.faction);
        if (Sim::raises_units(b.kind) && !b.queue.empty()) {
            const float total = stats_of(b.queue.front()).sow_time;
            s.progress = uint8_t(std::clamp(int((1.0f - std::max(0.0f, b.sow_left) / total) * 100.0f), 0, 100));
        }
        s.flags = b.hurt > 0 ? kFlagHurt : 0;
        if (b.build_left > 0) {
            s.flags |= kFlagBuilding;
            s.progress = uint8_t(std::clamp(int((1.0f - b.build_left / Sim::build_time(b.kind)) * 100.0f), 0, 100));
        }
        if (b.kind == BuildingKind::Craftsman && b.build_left <= 0)
            s.progress = uint8_t(std::clamp(int(b.prod / config_.sim.adamant.refine_s * 100.0f), 0, 100));
        if (b.kind == BuildingKind::Forge && b.build_left <= 0) {
            s.progress = uint8_t(std::clamp(int(b.prod / config_.sim.adamant.smelt_s * 100.0f), 0, 100));
            if (b.fire > 0) s.flags |= kFlagLoaded;  // the sacred fire is burning in it
        }
        if (b.kind == BuildingKind::Workshop && b.timber > 0) s.flags |= kFlagLoaded;  // Theban timber waiting: a log pile
        s.owner = b.owner;
        // A Sawmill or Farm raises nothing: its queue count carries the Workers it has instead.
        const bool yard = Sim::takes_workers(b.kind);
        s.queued = uint8_t(std::min<size_t>(yard ? size_t(sim_->hands_on(id)) : b.queue.size(), 15) | (b.kind == BuildingKind::Farm || b.kind == BuildingKind::Workshop ? std::clamp(b.stock, 0, 15) << 4 : 0) |
                           (b.kind == BuildingKind::Craftsman || b.kind == BuildingKind::Forge ? std::clamp(b.ore_thebes + b.ore_merchants, 0, 15) << 4 : 0));
        s.pack(out);
        upsert(id, kTypeBuilding, buf, kBuildingStateSize, b.pos, b.owner, b.faction);
    }
    for (const auto& [id, n] : sim_->nodes()) {
        NodeState s;
        s.x_cm = to_cm(n.pos.x), s.y_cm = to_cm(n.pos.y);
        s.owner = uint8_t(n.owner);
        s.progress = uint8_t(std::clamp(int(n.capture / (n.owner == Faction::Thebes ? 4.0f : 6.0f) * 100.0f), 0, 100));
        s.reserved[0] = uint8_t(std::min(sim_->hands_on(id), 255));  // Workers given this mine
        s.reserved[1] = n.ore;                                        // raw adamantium lying there
        s.pack(out);
        upsert(id, kTypeNode, buf, kNodeStateSize, n.pos, 0, Faction::None);
    }
    for (const auto& [id, sh] : sim_->shrines()) {
        NodeState s;
        s.x_cm = to_cm(sh.pos.x), s.y_cm = to_cm(sh.pos.y);
        s.progress = uint8_t(std::clamp(int(sh.progress / std::max(0.1f, config_.sim.trade.shrine_capture_s) * 100.0f), 0, 100));
        s.reserved[0] = uint8_t(std::clamp(int(std::ceil(sh.cooldown)), 0, 255));
        s.reserved[1] = uint8_t(sh.god);
        s.pack(out);
        upsert(id, kTypeShrine, buf, kNodeStateSize, sh.pos, 0, Faction::None);
    }
    // Objectives: owner = kind. Beast: progress = hp percent, reserved[0] = 1 while it is dead (waiting to return),
    // reserved[1] = 1 while it chases. Relic: see below.
    // Stone: progress = its number 1..3, reserved[0] = 1 when lit, reserved[1] = 1 while the riddle rests.
    for (const auto& [id, b] : sim_->beasts()) {
        static_assert(kWireShade == kShade);
        NodeState s;
        s.x_cm = to_cm(b.pos.x), s.y_cm = to_cm(b.pos.y);
        s.owner = kObjBeast;
        const int whole_hp = b.prize == kPrizeHind ? config_.sim.world_events.hind_hp : b.prize == kPrizeJar ? config_.sim.world_events.jar_hp : b.prize == kPrizeBull ? config_.sim.world_events.bull_hp : b.restless ? config_.sim.world_events.dead_hp : int(float(config_.sim.objectives.beast_hp) * beast_kind(b.kind).hp * b.might);
        s.progress = uint8_t(std::clamp(b.hp * 100 / std::max(1, whole_hp), 0, 100));
        // reserved[0]: 1 = dead, 2 = its jaws have just closed (the client lunges), 4|8 = a flier's height level, high four bits = a kind past the Hydra
        s.reserved[0] = uint8_t(int(b.hp <= 0) | (b.hp > 0 && b.bite_cd > config_.sim.objectives.beast_bite_period - 0.35f ? 2 : 0) | (b.prize == kPrizeHind ? kWireHind << 4 : b.prize == kPrizeJar ? kWireJar << 4 : b.prize == kPrizeBull ? kWireBull << 4 : b.kind > kHydra ? b.kind << 4 : 0) | ((b.alt & 3) << 2));
        s.reserved[1] = uint8_t(int(b.chasing) | ((int(b.kind) & 3) << 1) | (b.windup > 0 ? 8 : 0) | ((b.kind == kHarpy ? b.loot_drachma + b.loot_pelts > 0 : b.winded > 0) ? 16 : 0) | (b.burn > 0 ? 32 : 0) | (b.chill > 0 ? 64 : 0));
        if (b.kind == kHydra)  // bit 128 marks it (the kind bits hold 0 to 3); 16 = stumps open
            s.reserved[1] = uint8_t(128 | int(b.chasing) | (std::any_of(std::begin(b.heads), std::end(b.heads), [](const HydraHead& h) { return h.windup > 0; }) ? 8 : 0) | (b.regrow > 0 ? 16 : 0) | (b.burn > 0 ? 32 : 0) | (b.chill > 0 ? 64 : 0));
        if (b.kind == kHydra)  // no flight and no other kind to tell: bits 4 to 252 hold which way its body is turned, in 64ths of a turn
            s.reserved[0] = uint8_t(int(b.hp <= 0) | (int(std::lround(b.facing / 6.2831853f * 64.0f)) & 63) << 2);
        s.pack(out);
        upsert(id, kTypeObjective, buf, kNodeStateSize, b.pos, 0, Faction::None);
        if (b.kind != kHydra) continue;
        const int whole = sim_->hydra_head_hp();
        for (int i = 0; i < kHydraHeads; ++i) {
            const HydraHead& h = b.heads[i];
            const Vec2 at = h.windup > 0 || h.struck > 0 ? h.aim : Sim::hydra_head_pos(b, i);
            NodeState head;
            head.x_cm = to_cm(at.x), head.y_cm = to_cm(at.y);
            head.owner = kObjHydraHead;
            head.progress = uint8_t(std::clamp((h.hp * 100 + whole - 1) / whole, 0, 100));
            head.reserved[0] = uint8_t(i | (h.seared ? 8 : 0));
            head.reserved[1] = uint8_t(h.windup > 0 ? 1 : h.struck > 0 ? 2 : 0);
            head.pack(out);
            upsert(h.id, kTypeObjective, buf, kNodeStateSize, b.pos, 0, Faction::None);
        }
    }
    if (sim_->relic().id) {
        const Relic& r = sim_->relic();
        NodeState s;
        s.x_cm = to_cm(r.pos.x), s.y_cm = to_cm(r.pos.y);
        s.owner = kObjRelic;
        // progress = how far a foe is through taking it, reserved[0] = RelicState, reserved[1] = whose (Faction; 0 nobody's)
        s.progress = uint8_t(std::clamp(int(r.taking / std::max(0.1f, config_.sim.objectives.relic_take_s) * 100.0f), 0, 100));
        if (r.state() == RelicState::Loose && sim_->relic_wait() > 0)  // loose and not yet to be taken: progress = half the seconds left
            s.progress = uint8_t(std::clamp(int(std::ceil(sim_->relic_wait() / 2.0f)), 1, 255));
        s.reserved[0] = uint8_t(r.state());
        s.reserved[1] = uint8_t(sim_->relic_side());
        // Everyone is told whose it is; where it is only while it stands or lies somewhere. On somebody's back it has
        // no place in the row everyone gets, and a soldier carrying it shows it to those who can see him.
        if (r.carrier || r.bearer) s.x_cm = s.y_cm = 0;
        s.pack(out);
        upsert(r.id, kTypeObjective, buf, kNodeStateSize, r.pos, 0, Faction::None);
        if (const uint32_t holder = r.bearer ? r.bearer : r.carrier; holder && (r.bearer || r.robbed >= 0)) {  // a second row with its place
            if (relic_bearer_ != holder) relic_bearer_ = holder, relic_seen_id_ = sim_->reserve_ids(1);
            s.x_cm = to_cm(r.pos.x), s.y_cm = to_cm(r.pos.y);
            s.pack(out);
            upsert(relic_seen_id_, kTypeObjective, buf, kNodeStateSize, r.pos, 0, Faction::None);
            vis_.back().fogged = true;
            vis_.back().tell = r.robbed;
        } else {
            relic_bearer_ = 0;
        }
        if (const auto u = sim_->units().find(r.bearer); r.bearer && u != sim_->units().end()) {  // where he has to take it
            if (!relic_drop_id_) relic_drop_id_ = sim_->reserve_ids(1);
            const Vec2 drop = sim_->relic_shrine_of(u->second.owner);
            s.x_cm = to_cm(drop.x), s.y_cm = to_cm(drop.y);
            s.owner = kObjRelicDrop, s.progress = 0;
            s.pack(out);
            upsert(relic_drop_id_, kTypeObjective, buf, kNodeStateSize, drop, 0, Faction::None);
        } else {
            relic_drop_id_ = 0;
        }
    }
    for (const Site& site : sim_->sites()) {
        NodeState s;
        s.x_cm = to_cm(site.pos.x), s.y_cm = to_cm(site.pos.y);
        s.owner = kObjScenery;
        s.progress = uint8_t(site.watcher == kNoWatcher ? 0 : site.watcher + 1);
        s.reserved[0] = uint8_t(site.kind);
        s.reserved[1] = uint8_t(std::clamp(int(std::ceil(site.rest / 2.0f)), 0, 255));
        s.pack(out);
        upsert(site.id, kTypeObjective, buf, kNodeStateSize, site.pos, 0, Faction::None);
    }
    for (const Stone& st : sim_->stones()) {
        NodeState s;
        s.x_cm = to_cm(st.pos.x), s.y_cm = to_cm(st.pos.y);
        s.owner = kObjStone;
        s.progress = uint8_t(st.order);
        s.reserved[0] = st.lit, s.reserved[1] = uint8_t((sim_->riddle_cooldown() > 0 ? 1 : 0) | (int(sim_->riddle_answer()) << 1));
        s.pack(out);
        upsert(st.id, kTypeObjective, buf, kNodeStateSize, st.pos, 0, Faction::None);
    }
    for (const TradePost& tp : sim_->posts()) {
        NodeState s;
        s.x_cm = to_cm(tp.pos.x), s.y_cm = to_cm(tp.pos.y);
        s.owner = kObjPost;
        s.progress = uint8_t(std::clamp(tp.stock * 100 / std::max(1, config_.sim.trade.post_stock_cap), 0, 100));
        s.reserved[0] = uint8_t(std::clamp(tp.stock, 0, 255));
        s.pack(out);
        upsert(tp.id, kTypeObjective, buf, kNodeStateSize, tp.pos, 0, Faction::None);
    }
    for (const Beacon& bc : sim_->beacons()) {
        NodeState s;
        s.x_cm = to_cm(bc.pos.x), s.y_cm = to_cm(bc.pos.y);
        s.owner = kObjBeacon;
        s.progress = uint8_t(std::clamp(int(bc.lit ? 100.0f : bc.light / std::max(0.1f, config_.sim.trade.beacons.light_s) * 100.0f), 0, 100));
        s.reserved[0] = bc.lit;
        s.reserved[1] = uint8_t(std::clamp(int(bc.douse / std::max(0.1f, config_.sim.trade.beacons.douse_s) * 100.0f), 0, 100));
        s.pack(out);
        upsert(bc.id, kTypeObjective, buf, kNodeStateSize, bc.pos, 0, Faction::None);
    }
    for (uint8_t i = 0; i < sim_->player_count(); ++i) {  // a Standard not yet planted
        const Player& sp = *sim_->player(i);
        if (sp.banner == Banner::None || sp.banner == Banner::Coming) continue;
        Vec2 at = sp.banner_at;
        if (sp.banner == Banner::Carried) {
            const auto hh = sim_->heroes().find(sp.hero);
            if (hh == sim_->heroes().end()) continue;
            at = hh->second.pos;
        }
        NodeState s;
        s.x_cm = to_cm(at.x), s.y_cm = to_cm(at.y);
        s.owner = kObjBanner;
        s.progress = uint8_t(std::clamp(int(sp.banner_held / 6.0f * 100.0f), 0, 100));
        s.reserved[0] = uint8_t(sp.banner);
        s.reserved[1] = i;
        s.pack(out);
        upsert(sp.banner_id, kTypeObjective, buf, kNodeStateSize, at, 0, Faction::None);
        if (sp.banner == Banner::Carried) vis_.back().fogged = true;  // it shows where he is: only for those who can see him
    }
    for (const auto& [id, b] : sim_->buildings()) {  // planted ones: like the watch-fires, everyone knows where
        if (b.kind != BuildingKind::Standard || b.hp <= 0) continue;
        NodeState s;
        s.x_cm = to_cm(b.pos.x), s.y_cm = to_cm(b.pos.y);
        s.owner = kObjBanner;
        s.progress = uint8_t(std::clamp(int(b.held / 6.0f * 100.0f), 0, 100));
        s.reserved[0] = 1;
        s.reserved[1] = uint8_t((b.owner & 15) | (uint8_t(sim_->standard_claim(b)) << 4));  // bits 4-5: what it holds
        s.pack(out);
        upsert(b.row, kTypeObjective, buf, kNodeStateSize, b.pos, 0, Faction::None);
    }
    for (const Sim::SlowField& f : sim_->slow_fields()) {  // the priests' slowing fields
        NodeState s;
        s.x_cm = to_cm(f.pos.x), s.y_cm = to_cm(f.pos.y);
        s.owner = kObjSlowField;
        s.progress = uint8_t(std::clamp(int(f.left / tuning::kFieldS * 100.0f), 0, 100));
        s.reserved[0] = uint8_t(tuning::kFieldRadius);
        s.reserved[1] = f.owner;
        s.pack(out);
        upsert(f.id, kTypeObjective, buf, kNodeStateSize, f.pos, 0, Faction::None);
    }
    for (const Sim::Giant& gt : sim_->giants()) {  // the Giant: kind 10, progress = time left percent, reserved[0] = 1 when hunting
        NodeState s;
        s.x_cm = to_cm(gt.pos.x), s.y_cm = to_cm(gt.pos.y);
        s.owner = kObjGiant;
        s.progress = uint8_t(std::clamp(int(gt.left / std::max(1.0f, config_.sim.gods.giant_s) * 100.0f), 0, 100));
        const GodConfig& g = config_.sim.gods;
        const float wind = gt.act == kTyphonStomp ? g.typhon_stomp_wind : gt.act == kTyphonBrood ? g.typhon_brood_wind : g.typhon_rock_wind;
        s.reserved[0] = gt.act;
        s.reserved[1] = gt.act ? uint8_t(std::clamp(int((1.0f - gt.act_left / wind) * 100.0f), 0, 100)) : 0;
        s.pack(out);
        upsert(gt.id, kTypeObjective, buf, kNodeStateSize, gt.pos, 0, Faction::None);
        if (gt.act != kTyphonRock && gt.rock_left <= 0) continue;
        NodeState mark;
        mark.x_cm = to_cm(gt.aim.x), mark.y_cm = to_cm(gt.aim.y);
        mark.owner = kObjTyphonRock;
        const float total = g.typhon_rock_wind + g.typhon_rock_flight;
        const float left = gt.act == kTyphonRock ? gt.act_left + g.typhon_rock_flight : gt.rock_left;
        mark.progress = uint8_t(std::clamp(int((1.0f - left / total) * 100.0f), 0, 100));
        mark.reserved[0] = gt.rock_left > 0;
        mark.pack(out);
        upsert(gt.rock_row, kTypeObjective, buf, kNodeStateSize, gt.aim, 0, Faction::None);
    }
    for (const Sim::Omen& o : sim_->omens()) {  // a god power on its way: kind 13, see schema.h
        NodeState s;
        s.x_cm = to_cm(o.pos.x), s.y_cm = to_cm(o.pos.y);
        s.owner = kObjOmen;
        s.progress = uint8_t(std::clamp(int(std::ceil(o.left / std::max(0.1f, o.total) * 100.0f)), 0, 100));
        s.reserved[0] = uint8_t(o.power);
        s.reserved[1] = uint8_t(std::clamp(int(std::lround(o.radius)), 0, 255));
        s.pack(out);
        upsert(o.id, kTypeObjective, buf, kNodeStateSize, o.pos, 0, Faction::None);
    }
    if (sim_->shop().exists()) {  // what the counter charges just now: kind 20, see schema.h
        const Sim::ShopPrices pr = sim_->shop_prices();
        NodeState s;
        s.x_cm = pr.sparta_pct | pr.thebes_pct << 16, s.y_cm = pr.weapon_pct | pr.withheld << 16;
        s.owner = kObjPrices;
        s.progress = weapon_code(sim_->weapon_on_sale(0));  // what is on the counter now (the Spartan can reroll it)
        s.reserved[0] = weapon_code(sim_->weapon_on_sale(1)), s.reserved[1] = weapon_code(sim_->weapon_on_sale(2));
        s.pack(out);
        upsert(prices_id_, kTypeObjective, buf, kNodeStateSize, {0, 0}, 0, Faction::None);
    }
    for (const Sim::TileEdit& e : sim_->tile_edits()) {  // reshaped ground: kind 14, see schema.h
        const Vec2 at = sim_->map().tile_center(e.tx, e.ty);
        NodeState s;
        s.x_cm = to_cm(at.x), s.y_cm = to_cm(at.y);
        s.owner = kObjTile;
        s.reserved[0] = uint8_t(e.code);
        s.pack(out);
        upsert(e.id, kTypeObjective, buf, kNodeStateSize, at, 0, Faction::None);
    }
    for (size_t i = 0; i < sim_->merchant().ships.size(); ++i) {  // merchant ships, out on the water
        Vec2 at;
        if (!sim_->ship_at(i, at)) continue;
        NodeState s;
        s.x_cm = to_cm(at.x), s.y_cm = to_cm(at.y);
        s.owner = kObjShip;
        s.reserved[0] = uint8_t(sim_->merchant().ships[i].cargo);  // an Import, or 0 for Silver
        s.pack(out);
        upsert(sim_->merchant().ships[i].id, kTypeObjective, buf, kNodeStateSize, at, 0, Faction::None);
    }
    if (sim_->hades_open()) {
        const auto row = [&](uint32_t id, uint8_t kind, Vec2 at, uint8_t a, uint8_t b, uint8_t progress) {
            NodeState s;
            s.x_cm = to_cm(at.x), s.y_cm = to_cm(at.y);
            s.owner = kind;
            s.progress = progress;
            s.reserved[0] = a, s.reserved[1] = b;
            s.pack(out);
            upsert(id, kTypeObjective, buf, kNodeStateSize, at, 0, Faction::None);
        };
        const Vec2 shift{kMazeWorldX, 0};
        row(sim_->hades_ids(), kObjThrone, Vec2{hades::kThroneX, hades::kThroneY} + shift, 0, 0, 0);
        row(sim_->hades_ids() + 1, kObjHadesMouth, sim_->hades_mouth_pos(), 0, 0, 0);
        row(sim_->hades_ids() + 2, kObjHadesMouth, Vec2{hades::kArriveX, hades::kArriveY} + shift, 0, 0, 1);
        for (const Shade& d : sim_->shades())
            row(d.id, kObjShade, d.pos, uint8_t(sim_->player(d.owner) ? uint8_t(sim_->player(d.owner)->faction) : 0), uint8_t(d.kind), d.follows ? 1 : 0);
    }
    for (const Sim::Lode& l : sim_->lodes()) {
        NodeState s;
        s.x_cm = to_cm(l.pos.x), s.y_cm = to_cm(l.pos.y);
        s.owner = kObjLode;
        s.pack(out);
        upsert(l.id, kTypeObjective, buf, kNodeStateSize, l.pos, 0, Faction::None);
    }
    for (const Sim::Deal& d : sim_->deals()) {  // kind 29: where a great work is being done
        if (!d.active || d.terms.task < PactTask::ShrineWood) continue;
        const Vec2 at = sim_->deal_site(d);
        NodeState s;
        s.x_cm = to_cm(at.x), s.y_cm = to_cm(at.y);
        s.owner = kObjWork;
        s.progress = uint8_t(std::clamp(int(100.0f * d.done / float(std::max(1, d.terms.goal))), 0, 100));
        s.reserved[0] = uint8_t(d.terms.task);
        s.reserved[1] = d.target;
        // A torch whose runner fell is not one of the race's stops: it lies where they dropped it.
        if (d.terms.task == PactTask::TorchRace && !d.bearer && d.done >= 1) s.reserved[1] |= kWorkDropped;
        s.pack(out);
        if (work_ids_.find(d.row) == work_ids_.end()) work_ids_[d.row] = sim_->reserve_ids(1);
        upsert(work_ids_[d.row], kTypeObjective, buf, kNodeStateSize, at, 0, Faction::None);
        if (const std::optional<Vec2> held = sim_->carried(d)) {  // whoever is carrying a quest's prize is seen to
            s.x_cm = to_cm(held->x), s.y_cm = to_cm(held->y);
            s.reserved[1] = uint8_t(d.target | kWorkBearer);
            s.pack(out);
            if (bearer_ids_.find(d.row) == bearer_ids_.end()) bearer_ids_[d.row] = sim_->reserve_ids(1);
            upsert(bearer_ids_[d.row], kTypeObjective, buf, kNodeStateSize, *held, 0, Faction::None);
        } else {
            bearer_ids_.erase(d.row);  // that row is destroyed, and ids are never reused: the next carrier takes a fresh one
        }
    }
    if (const Sim::Treasure& t = sim_->treasure(); t.id) {  // kind 39
        NodeState s;
        s.x_cm = to_cm(t.pos.x), s.y_cm = to_cm(t.pos.y);
        s.owner = kObjTreasure;
        s.reserved[0] = t.kind;
        s.reserved[1] = t.carrier != 0;
        s.pack(out);
        upsert(t.id, kTypeObjective, buf, kNodeStateSize, t.pos, 0, Faction::None);
    }
    for (const Sim::Gold& g : sim_->gold()) {  // kind 38
        NodeState s;
        s.x_cm = to_cm(g.pos.x), s.y_cm = to_cm(g.pos.y);
        s.owner = kObjGold;
        s.pack(out);
        upsert(g.id, kTypeObjective, buf, kNodeStateSize, g.pos, 0, Faction::None);
    }
    for (const Sim::Fire& f : sim_->fires()) {  // kind 30
        const Vec2 at = sim_->map().tile_center(f.tx, f.ty);
        NodeState s;
        s.x_cm = to_cm(at.x), s.y_cm = to_cm(at.y);
        s.owner = kObjFire;
        s.pack(out);
        upsert(f.id, kTypeObjective, buf, kNodeStateSize, at, 0, Faction::None);
    }
    for (const Sim::TileEdit& e : sim_->flood_marks()) {  // kind 28; the same id then carries the flooded tile
        const Vec2 at = sim_->map().tile_center(e.tx, e.ty);
        NodeState s;
        s.x_cm = to_cm(at.x), s.y_cm = to_cm(at.y);
        s.owner = kObjFlood;
        for (const WorldEvent& we : sim_->world_events())
            if (we.kind == WorldEventKind::PoseidonWrath) s.progress = uint8_t(std::clamp(int(we.left / std::max(1.0f, we.total) * 100.0f), 0, 100));
        s.pack(out);
        upsert(e.id, kTypeObjective, buf, kNodeStateSize, at, 0, Faction::None);
    }
    for (const WorldEvent& we : sim_->world_events()) {  // kind 12: where and for how long, see schema.h
        NodeState s;
        s.x_cm = to_cm(we.pos.x), s.y_cm = to_cm(we.pos.y);
        s.owner = kObjWorldEvent;
        s.progress = uint8_t(std::clamp(int(we.left / std::max(1.0f, we.total) * 100.0f), 0, 100));
        if (we.kind == WorldEventKind::GorgonGaze) s.progress = uint8_t(sim_->gaze());
        s.reserved[0] = uint8_t(we.kind);
        s.reserved[1] = uint8_t(std::clamp(int(std::ceil(we.left)), 0, 255));
        s.pack(out);
        upsert(we.id, kTypeObjective, buf, kNodeStateSize, we.pos, 0, Faction::None);
    }
    if (pocket_ && config_.pocket_rest_s > 0 && !next_star_tick_) {  // the Argo's star, for every seat to find
        NodeState s;
        s.x_cm = to_cm(star_.x), s.y_cm = to_cm(star_.y);
        s.owner = kObjStar;
        s.progress = uint8_t(std::min<uint32_t>(pocket_->mission().turns_held(), 255));
        s.reserved[0] = uint8_t(patron_);
        s.pack(out);
        // Each star takes a fresh id as it rises: the writer only creates ids in increasing order, so a fixed high one
        // would leave every unit raised after it unseen, and no second star could follow the first.
        if (!star_id_) star_id_ = sim_->reserve_ids(1);
        upsert(star_id_, kTypeObjective, buf, kNodeStateSize, star_, 0, Faction::None);
    } else {
        star_id_ = 0;
    }
    for (const Sim::Whisper& w : sim_->whispers()) {  // a Labyrinth cue: kind 11 at the place it is heard
        NodeState s;
        s.x_cm = to_cm(w.pos.x), s.y_cm = to_cm(w.pos.y);
        s.owner = kObjWhisper;
        s.progress = uint8_t(std::clamp(int(w.left / std::max(0.1f, config_.sim.gods.whisper_s) * 100.0f), 0, 100));
        s.pack(out);
        upsert(w.id, kTypeObjective, buf, kNodeStateSize, w.pos, 0, Faction::None);
    }
    // Pacts: kind 9, x = the seat, y = the terms (task | boon << 5 | goal << 10 | amount << 20 | the seat's faction << 28, in hundredths), progress =
    // time left, reserved[0] = 0 offered / 1 under way / 2 done (+4 if the Gods offered it), reserved[1] = the task's count.
    const auto pact_row = [&](uint32_t row, uint8_t target, const PactTerms& t, int left_pct, int state, int done) {
        NodeState s;
        s.x_cm = to_cm(float(target));
        s.y_cm = int32_t(uint32_t(t.task) | uint32_t(t.boon) << 5 | uint32_t(std::clamp(t.goal, 0, 1023)) << 10 | uint32_t(std::clamp(t.amount, 0, 255)) << 20 |
                         uint32_t(sim_->player(target)->faction) << 28);
        s.owner = kObjDeal;
        s.progress = uint8_t(std::clamp(left_pct, 0, 100));
        s.reserved[0] = uint8_t(state);
        s.reserved[1] = uint8_t(std::clamp(done, 0, 255));
        s.pack(out);
        upsert(row, kTypeObjective, buf, kNodeStateSize, {float(target), 0}, 0, Faction::None);
    };
    for (const Sim::Deal& d : sim_->deals()) {
        const float total = d.active ? sim_->vow_s(d.terms.task) : config_.sim.gods.deal_offer_s;
        pact_row(d.row, d.target, d.terms, int(d.left / std::max(1.0f, total) * 100.0f), (d.active ? 1 : 0) | (d.from_gods ? 4 : 0), sim_->deal_progress(d));
    }
    for (const Sim::Blessing& b : sim_->blessings()) pact_row(b.row, b.target, b.terms, 0, 2, 0);
    if (sim_->port().exists()) {
        NodeState s;
        s.x_cm = to_cm(sim_->port().pos.x), s.y_cm = to_cm(sim_->port().pos.y);
        s.pack(out);
        upsert(sim_->port().id, kTypePort, buf, kNodeStateSize, sim_->port().pos, 0, Faction::None);
    }
    if (const MerchantState& m = sim_->merchant(); m.blockade_held > 0 && m.blockader < sim_->player_count()) {
        NodeState s;
        s.x_cm = to_cm(sim_->port().pos.x), s.y_cm = to_cm(sim_->port().pos.y);
        s.owner = kObjBlockade;
        s.progress = uint8_t(std::clamp(int(m.blockade_held / std::max(0.1f, config_.sim.merchants.blockade_take_s) * 100.0f), 0, 100));
        s.reserved[0] = uint8_t(sim_->player(m.blockader)->faction);
        s.reserved[1] = m.blockaded;
        s.pack(out);
        upsert(m.blockade_row, kTypeObjective, buf, kNodeStateSize, sim_->port().pos, 0, Faction::None);
    }
    if (sim_->shop().exists()) {
        const Shop& sp = sim_->shop();
        NodeState s;
        s.x_cm = to_cm(sp.pos.x), s.y_cm = to_cm(sp.pos.y);
        s.owner = sim_->shop_open() ? 1 : 0;
        s.progress = uint8_t(std::clamp(sim_->season(), 0, 255));
        const int till = std::clamp(sp.till, 0, 65535);
        s.reserved[0] = uint8_t(till & 0xFF), s.reserved[1] = uint8_t(till >> 8);
        s.pack(out);
        upsert(sp.id, kTypeShop, buf, kNodeStateSize, sp.pos, 0, Faction::None);
    }
    {  // the Gods' lingering effects, public so every HUD can show them
        NodeState s;
        s.x_cm = int32_t(std::lround(sim_->lame_left() * 100.0f)), s.y_cm = int32_t(std::lround(sim_->harvest_left() * 100.0f));
        s.owner = uint8_t(std::clamp(int(std::ceil(sim_->market_left())), 0, 255));
        s.progress = uint8_t(std::clamp(int(std::ceil(sim_->stillness_left())), 0, 100));
        s.pack(out);
        upsert(god_fx_id_, kTypeGodFx, buf, kNodeStateSize, {0, 0}, 0, Faction::None);
    }
    maze_publish();
    if (config_.monsters) {
        // Wander runs at 20 Hz: the state changes every third sim tick at 60 Hz, which delta coding makes free.
        const uint64_t t20 = sim_->tick_count() * 20 / uint64_t(config_.sim.tick_hz);
        for (size_t i = 0; i < config_.monsters->size(); ++i) {
            const MonsterState s = config_.monsters->state(i, t20);
            s.pack(out);
            upsert(monster_first_id_ + uint32_t(i), kTypeMonster, buf, kMonsterStateSize, {from_cm(s.x_cm), from_cm(s.y_cm)}, 0, Faction::None);
        }
        for (MonsterHost::Fx& f : config_.monsters->effects()) {  // special attacks, until they are spent
            if (f.id == 0) f.id = sim_->reserve_ids(1);
            AttackFxState s;
            s.x_cm = f.pos.x, s.y_cm = f.pos.y, s.heading = f.heading, s.owner = f.owner, s.size_cm = f.size_cm, s.shape = f.shape;
            s.age = uint8_t(std::min(f.age, 255));
            s.pack(out);
            upsert(f.id, kTypeAttackFx, buf, kAttackFxSize, {from_cm(s.x_cm), from_cm(s.y_cm)}, 0, Faction::None);
        }
    }
    for (uint8_t i = 0; i < seats_.size(); ++i) {
        const Player* p = sim_->player(i);
        PlayerState s;
        s.bronze = uint32_t(std::max(0.0, p->faction == Faction::Sparta ? p->drachma : p->bronze));  // a Spartan's purse is Drachma
        s.kleos = uint16_t(std::clamp(sim_->kleos(sim_->player(i)->faction), 0, 65535));
        s.faction = uint8_t(p->faction);
        s.seat = i;
        s.standards = uint8_t(p->standards);
        if (p->faction == Faction::Sparta)  // bits 0-1 planted, bits 2-4 the next one (Banner)
            s.standards = uint8_t((p->standards & 3) | (uint8_t(p->banner) << 2));
        s.goods = uint8_t(std::clamp(p->goods, 0, 255));
        s.adamant = uint8_t(std::clamp(p->adamant, 0, 255));
        s.pelts = uint8_t(p->faction == Faction::Sparta ? std::clamp(p->pelts, 0, 255) : std::min(p->pelts, 15) | std::min(p->gear, 15) << 4);
        if (p->faction == Faction::Thebes || p->faction == Faction::Athens) {  // Bronze income per second, tenths, in reserved[0..1] (little endian)
            const int tenths = int(std::lround((p->faction == Faction::Athens ? config_.sim.athens.base_bronze : sim_->bronze_income()) * 10.0f));
            s.reserved[0] = uint8_t(tenths & 0xFF), s.reserved[1] = uint8_t((tenths >> 8) & 0xFF);
            s.reserved[2] = uint8_t(std::min<size_t>(sim_->population(i), 255));  // live plus queued units
            s.reserved[3] = uint8_t(std::min<size_t>(sim_->population_cap(i), 255));
            const int wood = int(std::clamp(p->wood, 0.0, 65535.0));  // hero_alive and respawn_ds carry no meaning for Thebes: wood, little endian
            s.hero_alive = uint8_t(wood & 0xFF), s.respawn_ds = uint8_t((wood >> 8) & 0xFF);
        }
        if (p->faction == Faction::Thebes) s.goods = uint8_t(std::clamp(p->arms, 0, 255));  // Arms bought from Athens
        if (p->faction == Faction::Athens) {  // reserved[4] = Grain waiting on the Farms, goods = Arms waiting in the Workshops (both cap 255); wood = timber in them
            const int timber = sim_->athens_timber(i);
            s.hero_alive = uint8_t(timber & 0xFF), s.respawn_ds = uint8_t((timber >> 8) & 0xFF);
            int grain = 0, arms = 0;
            for (const auto& [bid, b] : sim_->buildings()) {
                if (b.owner != i || b.hp <= 0) continue;
                if (b.kind == BuildingKind::Farm) grain += b.stock;
                if (b.kind == BuildingKind::Workshop) arms += b.stock;
            }
            s.reserved[4] = uint8_t(std::min(grain, 255)), s.goods = uint8_t(std::min(arms, 255));
        }
        if (p->faction == Faction::Gods) {
            // Devotion rides in `bronze`. The 11 cooldowns are 5 bits each (units of 2 s, rounded up, cap 62 s),
            // little endian across reserved[0..4], `standards` and `goods` (a Gods seat has no use for those two).
            s.bronze = uint32_t(std::max(0.0, p->devotion));
            uint64_t bits = 0;
            for (int k = 1; k <= 11; ++k) bits |= uint64_t(std::clamp(int(std::ceil(sim_->god_cooldown(Power(k)) / 2.0f)), 0, 31)) << (5 * (k - 1));
            for (int b = 0; b < 5; ++b) s.reserved[size_t(b)] = uint8_t(bits >> (8 * b));
            s.standards = uint8_t(bits >> 40);
            s.goods = uint8_t(bits >> 48);
        }
        if (p->faction == Faction::Merchants || p->faction == Faction::Thebes) {
            // The sacred fire, in the bytes only a Spartan's buyers use: takes[0] = seconds it still burns in the forge, [1] =
            // percent of the ore being smelted, [2] = one waits at the dock, [3] = seconds until one lands, [4] = a caravan
            // is bringing one, [5] = raw ore stored in the forge, [6] = Thebes have asked for one,
            // [7] = who can take a cargo from Corinth (bit 0 a Theban forge stands, bit 1 Athens' Craftsman), and who is there
            // to fetch a fire (bit 2 Corinth has a caravan, bit 3 one is on the fire run).
            for (const auto& [id, b] : sim_->buildings()) {
                if (b.kind != BuildingKind::Forge || b.hp <= 0) continue;
                s.takes[0] = uint8_t(std::clamp(int(std::ceil(b.fire)), 0, 255));
                s.takes[1] = uint8_t(std::clamp(int(b.prod / config_.sim.adamant.smelt_s * 100.0f), 0, 100));
                s.takes[5] = uint8_t(std::clamp(b.ore_thebes, 0, 255));
            }
            uint8_t carts = 0;
            for (const auto& [id, u] : sim_->units()) {
                if (u.hp <= 0) continue;
                if (u.fire > 0) s.takes[4] = 1;
                if (u.kind != UnitKind::Trader || sim_->player(u.owner)->faction != Faction::Merchants) continue;
                carts |= u.route[1] == Sim::kFireRun ? 4 | 8 : 4;
            }
            s.takes[2] = sim_->merchant().fire_at_dock;
            s.takes[6] = sim_->merchant().fire_asked;
            s.takes[7] = uint8_t((sim_->forge_of_thebes() ? 1 : 0) | (sim_->craftsman() ? 2 : 0) | carts);
            s.takes[3] = uint8_t(std::clamp(int(std::ceil(sim_->merchant().fire_due)), 0, 255));
        }
        if (p->faction == Faction::Merchants) {
            // Silver rides in `bronze`; reserved[0..2] = markup percent for groups 1..3, [3] = withheld bits, [4] = seconds to the first ship's return;
            // `standards` = guards (bits 0-1) | ships out (bits 2-3) | trips made (bits 4-7).
            const MerchantState& m = sim_->merchant();
            for (int k = 1; k <= 3; ++k) s.reserved[size_t(k - 1)] = uint8_t(std::clamp(m.price_pct[k], 0, 255));
            s.reserved[3] = m.withheld;
            s.adamant = uint8_t(std::min(m.festivals, 255));  // (the byte counts festivals, for their price ...
            s.pelts = uint8_t(std::clamp(p->adamant, 0, 255));  // ... and their bars ride where they have no pelts)
            const int due = m.ore_due > 0 ? std::clamp(int(std::ceil(m.ore_due)), 1, 63) : 0;
            s.goods = uint8_t(std::clamp(m.ore_at_dock, 0, 3) | due << 2);  // raw ore at the dock, and seconds to the next
            s.hero_alive = uint8_t(std::clamp(m.warehouse, 0, 255));  // (the merchants have no hero: the two spare bytes carry the warehouse and the goods price)
            s.respawn_ds = uint8_t(std::clamp(m.price_pct[4], 0, 255));
            float soon = 255.0f;
            for (const Ship& ship : m.ships) soon = std::min(soon, ship.left);
            s.reserved[4] = m.ships.empty() ? 0 : uint8_t(std::clamp(int(std::ceil(soon)), 1, 255));
            s.standards = uint8_t((std::min(m.guards, 3)) | (std::min<int>(int(m.ships.size()), 3) << 2) | (std::min(m.trips, 15) << 4));
        }
        // Upgrades bought: Sparta reserved[0..2] = hero HP, javelin damage, javelin speed levels. Thebes reserved[4] =
        // bit0 Shieldwall drill, bit1 Brute drill, bits2-3 forced march level, bits4-5 bronze plates level.
        if (p->faction == Faction::Sparta) {
            // Levels of items 1..9, 3 bits each, little endian across reserved[0..3]; reserved[4] = the merchants' discount percent.
            uint32_t packed = 0;
            for (int id = 1; id <= 9; ++id) packed |= uint32_t(std::min<int>(p->upgrades[size_t(id)], 7)) << (3 * (id - 1));
            for (int b = 1; b < kWeaponBases; ++b) s.armory |= uint32_t(p->arsenal[size_t(b)] & 7) << (3 * (b - 1));
            if (auto hh = sim_->heroes().find(p->hero); hh != sim_->heroes().end()) s.armory |= uint32_t(hh->second.weapon & 7) << 15;
            s.armory |= uint32_t(std::min(sim_->reroll_price() / 10, 255)) << 24;
            if (auto hh = sim_->heroes().find(p->hero); hh != sim_->heroes().end() && !hh->second.alive)
                s.armory |= uint32_t(sim_->spawn_danger(uint8_t(i))) << 18;  // bits 18-21: which spawn places are watched
            for (int b = 0; b < 4; ++b) s.reserved[b] = uint8_t(packed >> (8 * b));
            s.reserved[4] = uint8_t(sim_->standing_pct(i));
            const Sim::SaleRoom room = sim_->sale_room(i);
            const int takes[8] = {room.goods, room.pelts[0], room.pelts[1], room.bars[0], room.bars[1], room.bars_after[0], room.bars_after[1], room.lean};
            for (size_t k = 0; k < 8; ++k) s.takes[k] = uint8_t(std::clamp(takes[k], 0, 255));
        } else if (p->faction == Faction::Athens) {
            // Bits 4-6 = the stratagem in force (1 Decree, 2 Porters), 7 = resting, as a Theban's doctrine byte.
            const int held = sim_->doctrine_of(i);
            s.standards = uint8_t(((held >= int(kMegarianDecree) ? held - int(kMegarianDecree) + 1 : 0) << 4) | (p->doctrine_cd > 0 ? 128 : 0));
        } else if (p->faction == Faction::Thebes) {
            // A Theban has no Standards: bits 0-3 = merchants' discount percent, 4-6 = active doctrine, 7 = doctrine resting.
            s.standards = uint8_t((sim_->standing_pct(i) & 15) | (sim_->doctrine_of(i) << 4) | (p->doctrine_cd > 0 ? 128 : 0));
            s.reserved[4] = uint8_t((p->upgrades[size_t(Item::ShieldwallDrill)] ? 1 : 0) | (p->upgrades[size_t(Item::BruteDrill)] ? 2 : 0) |
                                    (std::min<int>(p->upgrades[size_t(Item::ForcedMarch)], 3) << 2) | (std::min<int>(p->upgrades[size_t(Item::BronzePlates)], 3) << 4) | ((sim_->threat() & 3) << 6));  // bits 6-7: the Intel (low two bits; the high bit rides atop the pop cap)
            if (sim_->threat() & 4) s.reserved[3] |= 0x80;
        }
        if (p->faction == Faction::Merchants)  // (no city's flags to carry: the byte is the harbour fee, as a percent of its usual rate)
            s.city_gear = uint8_t(std::clamp(sim_->merchant().price_pct[5], 0, 255));
        if (p->faction == Faction::Sparta) {  // what each city would gain from his pelts (tannery.h)
            for (uint8_t k = 0; k < sim_->player_count(); ++k) {
                const Player& c = *sim_->player(k);
                if (c.faction != Faction::Thebes && c.faction != Faction::Athens) continue;
                const int shift = c.faction == Faction::Thebes ? 0 : 4;
                s.city_gear |= uint8_t(std::clamp(c.gear, 0, 15) << shift);
                s.city_pelts |= uint8_t(std::clamp(c.pelts, 0, 7) << shift);
                if (c.bronze < sim_->config().tannery.pelt_price * (sim_->offers_conduct(k) ? 2 : 1)) s.city_pelts |= uint8_t(8 << shift);  // bit 3: cannot pay for a pelt
                if (sim_->offers_conduct(k)) s.city_gear |= uint8_t(8 << shift);  // (gear never passes 7: bit 3 = offers safe passage)
            }
        }
        if (p->faction == Faction::Sparta) {
            auto h = sim_->heroes().find(p->hero);
            if (h != sim_->heroes().end()) {
                s.hero_alive = h->second.alive;
                // While he lives the same byte says how long the Labyrinth's gates stay barred to him, in seconds.
                const Hero& hero = h->second;
                s.respawn_ds = uint8_t(std::clamp(hero.alive ? int(std::ceil(hero.below_cd)) : int(hero.respawn_in * 10.0f), 0, 255));
            }
        }
        s.pack(out);
        upsert(p->entity, kTypePlayer, buf, kPlayerStateSize, {}, i, p->faction);
    }
    {
        MatchState s;
        s.sparta_kleos = uint16_t(std::clamp(sim_->kleos(Faction::Sparta), 0, 65535));
        s.thebes_kleos = uint16_t(std::clamp(sim_->kleos(Faction::Thebes), 0, 65535));
        s.athens_kleos = uint16_t(std::clamp(sim_->kleos(Faction::Athens), 0, 65535));
        s.merchant_kleos = uint16_t(std::clamp(sim_->kleos(Faction::Merchants), 0, 65535));
        s.seconds_left = uint16_t(std::clamp(int(std::ceil(sim_->seconds_left())), 0, 65535));
        s.phase = sim_->phase();
        s.winner = uint8_t(sim_->winner());
        s.kleos_goal = uint16_t(sim_->config().kleos_goal);
        if (s.phase == kPhaseOver) {
            const Faction sides[4] = {Faction::Sparta, Faction::Thebes, Faction::Athens, Faction::Merchants};
            for (size_t i = 0; i < 4; ++i) {
                for (size_t k = 0; k < kKleosSources; ++k) s.from[i][k] = uint16_t(std::clamp(sim_->kleos_from(sides[i], KleosFrom(k)), 0, 65535));
                s.events_won[i] = uint8_t(std::clamp(sim_->events_won(sides[i]), 0, 255));
            }
        }
        for (uint8_t i = 0; i < seats_.size(); ++i)  // what the Thebes hold up is there for all to see
            if (sim_->player(i)->faction == Faction::Thebes) s.reserved[1] = uint8_t(sim_->doctrine_of(i));
        // bit 3: Thebes eat their Grain; bits 4-7: how long they stay fed, in steps of 8 s
        s.reserved[1] = uint8_t(s.reserved[1] | (sim_->rations_wanted() ? 8 : 0) | (std::min(15, int(std::ceil(sim_->fed_left() / 8.0f))) << 4));
        const Pact& pact = sim_->pact();
        s.reserved[4] = uint8_t(uint8_t(pact.state) | (pact.kind == PactKind::Timber ? 4 : 0) | (pact.thebes_signed ? 8 : 0) | (pact.athens_signed ? 16 : 0));
        s.reserved[4] = uint8_t(s.reserved[4] | (std::min(7, int(std::ceil(sim_->merchant().festival_left / 15.0f))) << 5));  // bits 5-7: festival, 15 s steps
        s.reserved[5] = uint8_t(pact.done);
        s.reserved[6] = uint8_t(std::clamp(int(std::ceil(pact.left)), 0, 255));
        s.reserved[7] = uint8_t(std::min(15, sim_->loaded_carts(Faction::Thebes)) | (std::min(15, sim_->loaded_carts(Faction::Athens)) << 4));
        const bool open = sim_->trade_open(Faction::Athens, Faction::Thebes);
        s.reserved[0] = uint8_t(open ? uint8_t(sim_->arms_policy()) : 2 | 4 | 0x80);  // shut: no Arms (2), no Grain (4), no timber (0x80)
        for (uint8_t i = 0; i < seats_.size(); ++i)  // bit 2: Athens keep their Grain from Thebes; bit 3: it goes to market first
            if (const Player& pl = *sim_->player(i); pl.faction == Faction::Athens)
                s.reserved[0] = uint8_t(s.reserved[0] | (pl.market_first ? 8 : 0));
        if (pact.kind == PactKind::Grain) s.reserved[0] = uint8_t(s.reserved[0] | 16);  // bit 4 (reserved[4] has room for two kinds)
        s.reserved[0] = uint8_t(s.reserved[0] | (std::min(3, pact.streak) << 5));      // bits 5-6: pacts met in a row
        for (size_t i = 0; i < sim_->player_count(); ++i) {  // who holds whom how: for every seat to see
            const Player& a = *sim_->player(uint8_t(i));
            const int row = relation_row(a.faction);
            if (row < 0) continue;
            uint16_t bits = kRelationPresent;
            for (int k = 0; k < kRelationRows; ++k) bits = uint16_t(bits | (uint16_t(sim_->stance(a.index, kRelationFactions[k])) << (2 * k)));
            s.relations[row] = bits;
        }
        s.loan_state = uint8_t((sim_->timber_refused(Faction::Athens) ? 16 : 0) | (sim_->timber_refused(Faction::Merchants) ? 32 : 0));
        for (int i = 0; i < 2; ++i) {
            const Loan& l = sim_->loan(i ? Faction::Athens : Faction::Thebes);
            s.loan_state = uint8_t(s.loan_state | (uint8_t(l.state) << (2 * i)));
            s.loan_owed[i] = uint8_t(std::clamp(l.owed, 0, 255));
            s.loan_left[i] = uint8_t(std::clamp(int(std::ceil(l.left)), 0, 255));
        }
        s.pack(out);
        upsert(sim_->match_entity(), kTypeMatch, buf, kMatchStateSize, {}, 0, Faction::None);
    }

    flush_pending();

    // Anything that was there last tick and is not now is gone.
    std::sort(live_.begin(), live_.end());
    std::sort(previous_live_.begin(), previous_live_.end());
    std::vector<uint32_t> gone;
    std::set_difference(previous_live_.begin(), previous_live_.end(), live_.begin(), live_.end(), std::back_inserter(gone));
    for (uint32_t id : gone) writer_->destroy(id);
}

bool GameServer::rival_city(uint8_t player, uint8_t owner) const {
    if (player >= sim_->player_count() || owner >= sim_->player_count()) return false;
    const Faction mine = sim_->player(player)->faction, theirs = sim_->player(owner)->faction;
    const auto city = [](Faction f) { return f == Faction::Thebes || f == Faction::Athens; };
    return city(mine) && city(theirs) && mine != theirs && !sim_->trade_open(mine, theirs);  // (trade shuts when either side is enemy)
}

bool GameServer::interested(uint16_t client, const net::EntityInfo& e) const {
    const Peer& peer = peers_[client];
    if (peer.spectator) return e.tag < vis_.size() && vis_[e.tag].type != kTypePlayer;  // everything public; nobody's private purse
    if (peer.player == kNone || e.tag >= vis_.size()) return false;
    const Vis& v = vis_[e.tag];
    if (v.tell == int(peer.player)) return true;
    if (!v.fogged && (v.type == kTypeMatch || v.type == kTypeNode || v.type == kTypeShrine || v.type == kTypeShop || v.type == kTypePort || v.type == kTypeObjective || v.type == kTypeGodFx)) return true;
    if (v.type == kTypePlayer) return v.owner == peer.player;
    const Faction mine = sim_->player(peer.player)->faction;
    if (mine == Faction::Gods || mine == Faction::Merchants) return true;  // the gods see everything, and the merchants see the whole road

    // A climbed watch-tower (scenery.cpp) shows its side everything far round it; cities not at war share the view.
    const float tower_m = mine == Faction::Sparta ? config_.sim.scenery.spartan_view_m : config_.sim.scenery.view_m;
    for (const Site& s : sim_->sites()) {
        if (s.watcher == kNoWatcher || distance(s.pos, v.pos) > tower_m) continue;
        const Faction theirs_eye = sim_->player(s.watcher)->faction;
        const bool shared = (mine == Faction::Thebes || mine == Faction::Athens) && (theirs_eye == Faction::Thebes || theirs_eye == Faction::Athens) && !rival_city(peer.player, s.watcher);
        if (s.watcher == peer.player || shared) return true;
    }

    if (mine == Faction::Sparta) {
        if (v.type == kTypeBuilding || v.type == kTypeHero) return true;
        // units: near our hero, or near one of our Standards
        const float r2 = config_.spartan_view_m * config_.spartan_view_m;
        const Player* me = sim_->player(peer.player);
        auto h = sim_->heroes().find(me->hero);
        if (h != sim_->heroes().end()) {
            const Vec2 d = v.pos - h->second.pos;
            if (d.x * d.x + d.y * d.y <= r2) return true;
        }
        for (const auto& [id, b] : sim_->buildings())
            if (b.kind == BuildingKind::Standard && b.owner == peer.player && distance(b.pos, v.pos) <= 45.0f) return true;
        return false;
    }

    // Thebes and Athens: own things always; everything else only inside the fog radius of something of theirs. The two
    // share that: unless they are at war, when the other's units are strangers and its units and buildings are no eyes of
    // ours. (Its buildings stay on the map, like any town.)
    if (v.type == kTypeBuilding && v.faction == Faction::Thebes) return true;
    if (v.type == kTypeUnit && v.faction == Faction::Thebes && !rival_city(peer.player, v.owner)) return true;
    const float r = config_.theban_view_m;
    for (const Vis& o : vis_) {
        if ((o.type != kTypeUnit && o.type != kTypeBuilding) || o.faction != Faction::Thebes || rival_city(peer.player, o.owner)) continue;
        const Vec2 d = v.pos - o.pos;
        const float see = std::max(r, o.eyes);
        if (d.x * d.x + d.y * d.y <= see * see) return true;
    }
    return false;
}

void GameServer::send_snapshots() {
    // The sim's clock stops when the match is over, but the snapshots' does not. A client's view only takes a world with
    // a newer tick (the bridge and Godot's interpolation both), and the throttle below counts in ticks.
    if (sim_->phase() == kPhaseOver) ++over_ticks_;
    const uint64_t t = sim_->tick_count() + over_ticks_;
    const uint64_t theban_every = std::max<uint64_t>(1, uint64_t(std::lround(config_.sim.tick_hz / kThebanSnapshotHz)));
    const uint64_t watcher_every = std::max<uint64_t>(1, uint64_t(std::lround(config_.sim.tick_hz / kWatcherSnapshotHz)));
    for (uint16_t c = 0; c < peers_.size(); ++c) {
        const Peer& peer = peers_[c];
        if (peer.player == kNone && !peer.spectator) continue;
        const bool throttled = peer.player != kNone && (sim_->player(peer.player)->faction == Faction::Thebes || sim_->player(peer.player)->faction == Faction::Athens);
        // Never more snapshots than packets: the Gods, the Merchants and spectators are sent 30 a second.
        const bool watcher = peer.spectator || sim_->player(peer.player)->faction != Faction::Sparta;
        const uint64_t every = throttled ? theban_every : watcher ? watcher_every : 1;
        if ((t + c) % every != 0) continue;
        auto snap = writer_->build_snapshot(c, uint32_t(t), [this](uint16_t client, const net::EntityInfo& e) { return interested(client, e); });
        if (!snap.empty()) server_.send(c, kChannelSnapshot, snap);
    }
}

void GameServer::send_events() {
    if (tick_events_.empty()) return;
    for (uint16_t c = 0; c < peers_.size(); ++c) {
        const Peer& peer = peers_[c];
        if (peer.player == kNone && !peer.spectator) continue;
        const Faction mine = peer.spectator ? Faction::Gods : sim_->player(peer.player)->faction;  // (a spectator sees as the gods do)
        std::vector<Event> reliable, cosmetic;
        for (const Event& e : tick_events_) {
            const bool important = e.type != Event::Type::Fire && e.type != Event::Type::Hit && e.type != Event::Type::ProjLaunch &&
                                   e.type != Event::Type::ProjLand && e.type != Event::Type::Swing;
            if (important) {
                reliable.push_back(e);
                continue;
            }
            // cosmetic: only what this player could see
            bool near = false;
            if (mine == Faction::Gods || mine == Faction::Merchants) {
                near = true;
            } else if (mine == Faction::Sparta) {
                for (const auto& [id, h] : sim_->heroes())
                    if (h.owner == peer.player && distance(h.pos, e.pos) <= config_.spartan_view_m) near = true;
            } else {
                for (const Vis& o : vis_)
                    if (o.faction == Faction::Thebes && !rival_city(peer.player, o.owner) && distance(o.pos, e.pos) <= config_.theban_view_m) { near = true; break; }
            }
            if (near) cosmetic.push_back(e);
        }
        // Kills, sales and the end of the match happen once: a tick with more of them than one message holds sends several.
        for (size_t i = 0; i < reliable.size(); i += kMaxEventsPerMessage)
            server_.send(c, kChannelReliable, encode_events(std::span(reliable).subspan(i, std::min(kMaxEventsPerMessage, reliable.size() - i))));
        if (!cosmetic.empty()) {
            if (cosmetic.size() > kMaxEventsPerMessage) cosmetic.resize(kMaxEventsPerMessage);
            server_.send(c, kChannelInput, encode_events(cosmetic));
        }
    }
    tick_events_.clear();
}

}  // namespace gorgo::game
