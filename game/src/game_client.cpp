#include "gorgo/game/game_client.h"
#include "gorgo/game/maze_host.h"

namespace gorgo::game {

namespace {
net::ClientConfig make_net_config() {
    net::ClientConfig c;
    c.protocol_id = kProtocolId;
    c.connection.channels = game_channels();
    return c;
}
}  // namespace

GameClient::GameClient(net::Transport& transport, const GameClientConfig& config)
    : config_(config), schema_(make_schema()), client_(transport, make_net_config()), reader_(std::make_unique<net::ReplicationReader>(schema_)) {}

void GameClient::connect(const net::Address& server, double now) {
    server_ = server;
    have_server_ = true;
    now_ = now;
    reset_for_new_connection();
    client_.connect(server, now);
}

void GameClient::reset_for_new_connection() {
    reader_ = std::make_unique<net::ReplicationReader>(schema_);
    welcome_.reset();
    denied_.reset();
    seats_.reset();
    next_lobby_ = 0;
    pocket_arena_.reset();
    pocket_states_.clear();
    world_ = {};
    if (ground_) *ground_ = *map_;  // a new match: unbuilt and unreshaped
    joined_sent_ = false;
    recent_inputs_.clear();
    have_input_ = false;
    next_input_tick_ = 0;
    if (predictor_) predictor_->reset();
    applied_ticks_seen_ = ~0u;
}

void GameClient::update(double now) {
    const double elapsed = std::max(0.0, now - last_update_);
    last_update_ = now;
    now_ = now;
    client_.update(now);
    net::NetEvent ev;
    while (client_.poll_event(ev)) {
        if (ev.type == net::NetEvent::Type::Disconnected) {
            welcome_.reset();
            joined_sent_ = false;
            retry_at_ = now + 0.5;
            // A clean goodbye from the server (a new match) is not a problem.
            if (ev.reason == net::DisconnectReason::TimedOut && problem_ != LinkProblem::HostClosed) problem_ = LinkProblem::Lost;
            else if (ev.reason == net::DisconnectReason::WrongVersion) problem_ = LinkProblem::WrongVersion;
            else if (ev.reason == net::DisconnectReason::Denied) problem_ = LinkProblem::ServerFull;
            else if (ev.reason == net::DisconnectReason::ConnectTimedOut && problem_ != LinkProblem::Lost && problem_ != LinkProblem::HostClosed)
                problem_ = LinkProblem::NoAnswer;
        } else {
            problem_ = LinkProblem::None;
        }
    }
    if (!client_.connected()) {
        if (have_server_ && config_.auto_rejoin && client_.state() == net::Client::State::Disconnected && now >= retry_at_) {
            reset_for_new_connection();
            client_.connect(server_, now);
            retry_at_ = now + 1.0;
        }
        return;
    }
    if (config_.faction == Faction::None) {
        if (now >= next_lobby_) {
            client_.send(kChannelReliable, encode_lobby());
            next_lobby_ = now + 0.5;
        }
    } else if (!joined_sent_) {
        client_.send(kChannelReliable, encode(Join{config_.faction, config_.name, config_.key}));
        joined_sent_ = true;
    }

    std::vector<uint8_t> m;
    while (client_.receive(kChannelReliable, m)) on_reliable(m);
    while (client_.receive(kChannelInput, m))
        if (auto e = decode_events(m)) events_.insert(events_.end(), e->begin(), e->end());

    bool changed = false;
    while (client_.receive(kChannelSnapshot, m)) changed |= reader_->apply(m);
    if (predictor_) predictor_->advance_view(elapsed);

    if (welcome_ && have_input_) {
        const double dt = 1.0 / double(welcome_->tick_hz);
        if (next_input_tick_ <= 0 || now - next_input_tick_ > 0.25) next_input_tick_ = now;
        for (int steps = 0; now - next_input_tick_ >= dt && steps < 6; ++steps) {
            next_input_tick_ += dt;
            input_tick();
        }
    }
    if (changed) {
        rebuild_world();
        refresh_ground();
        reconcile_hero();
        uint8_t ack[16];
        const size_t n = reader_->make_ack(ack);
        if (n) client_.send(kChannelSnapshot, {ack, n});
    }
}

void GameClient::set_maze(std::shared_ptr<const GameMap> maze) {
    maze_ = std::move(maze);
    if (predictor_) predictor_->set_maze(maze_);
}

void GameClient::set_map(std::shared_ptr<const GameMap> map) {
    map_ = std::move(map);
    gates_.clear();
    ground_ = map_ ? std::make_shared<GameMap>(*map_) : nullptr;
    predictor_ = map_ ? std::make_unique<HeroPredictor>(ground_, welcome_ ? double(welcome_->tick_hz) : 60.0) : nullptr;
    if (predictor_) predictor_->set_maze(maze_);
}

std::vector<GameMap::Block> solid_blocks(const WorldView& world) {
    constexpr uint8_t kAthensPlayer = 4;  // Athenian buildings carry the Theban side's tag (athens.cpp): tell them by owner
    std::vector<GameMap::Block> blocks;
    for (const auto& b : world.buildings) {
        if (b.s.hp > 0) GameMap::add_building_blocks(blocks, int(b.s.kind), b.s.owner == kAthensPlayer, {from_cm(b.s.x_cm), from_cm(b.s.y_cm)});
    }
    const auto put = [&](int kind, const NodeState& s) { GameMap::add_building_blocks(blocks, kind, false, {from_cm(s.x_cm), from_cm(s.y_cm)}); };
    for (const auto& n : world.nodes) put(0, n.s);
    for (const auto& s : world.shrines) put(GameMap::kShrine, s.s);
    if (world.shop) put(GameMap::kExchange, *world.shop);
    for (const auto& o : world.objectives) {
        if (o.s.owner == kObjPost) put(GameMap::kTradePost, o.s);
        if (o.s.owner == kObjBeacon) put(GameMap::kWatchFire, o.s);
        if (o.s.owner == kObjStone) put(GameMap::kRiddleStone, o.s);
        if (o.s.owner == kObjWorldEvent && o.s.reserved[0] == uint8_t(WorldEventKind::WolfPack)) put(GameMap::kWolfDen, o.s);
        if (o.s.owner == kObjWorldEvent && o.s.reserved[0] == uint8_t(WorldEventKind::MarketDay)) put(GameMap::kFair, o.s);
    }
    return blocks;
}

void GameClient::refresh_ground() {
    if (!ground_) return;
    std::vector<GameMap::Block> blocks = solid_blocks(world_);
    // The Labyrinth's doorways stand where the server puts them (maze_server.cpp): the same from the same map and seed.
    if (gates_.empty() && welcome_ && welcome_->maze)
        gates_ = default_maze_gates(*map_, maze_entrances(maze_layout(welcome_->seed, welcome_->maze_season, maze_links_)).size());
    for (const Vec2 at : gates_) GameMap::add_building_blocks(blocks, GameMap::kMazeGate, false, at);
    ground_->set_blocks(std::move(blocks));
    for (const auto& o : world_.objectives) {
        if (o.s.owner != kObjTile) continue;
        const int tx = ground_->tile_of(from_cm(o.s.x_cm)), ty = ground_->tile_of(from_cm(o.s.y_cm));
        const TerrainType* now = ground_->terrain_at_tile(tx, ty);
        if (now && ground_->terrain_code(now->name) != char(o.s.reserved[0])) ground_->set_terrain(tx, ty, char(o.s.reserved[0]));
    }
}

void GameClient::reconcile_hero() {
    if (!predictor_ || !welcome_) return;
    for (const auto& h : world_.heroes)
        if (h.s.owner == welcome_->player) {
            predictor_->reconcile(h.s);
            return;
        }
}

std::optional<PredictedHero> GameClient::predicted_hero() const {
    if (!predictor_ || !predictor_->ready()) return std::nullopt;
    return predictor_->view();
}

void GameClient::on_reliable(const std::vector<uint8_t>& m) {
    const auto kind = message_kind(m);
    if (!kind) return;
    switch (DownMessage(*kind)) {
        case DownMessage::Welcome:
            if (auto w = decode_welcome(m)) {
                welcome_ = *w;
                maze_links_ = w->maze ? labyrinth::rooms::initial(w->seed, w->maze_season) : labyrinth::rooms::Links{};
                maze_build_ = 0;
                gates_.clear();
                set_maze(w->maze ? build_maze_map(maze_layout(w->seed, w->maze_season, maze_links_), w->hades) : nullptr);
            }
            break;
        case DownMessage::CommandReply:
            if (auto r = decode_command_reply(m)) results_.push_back(*r);
            break;
        case DownMessage::Events:
            if (auto e = decode_events(m)) events_.insert(events_.end(), e->begin(), e->end());
            break;
        case DownMessage::Denied:
            denied_ = decode_denied(m);
            break;
        case DownMessage::Closing:
            problem_ = LinkProblem::HostClosed;
            break;
        case DownMessage::Seats:
            if (auto s = decode_seats(m)) seats_ = std::move(*s);
            break;
        case DownMessage::PocketArena:
            if (auto a = decode_pocket_arena(m)) pocket_arena_ = std::move(*a);
            break;
        case DownMessage::PocketState:
            // Only meaningful once the arena is known; a backlog is bounded.
            if (auto st = decode_pocket_state(m); st && pocket_arena_ && pocket_states_.size() < 64) pocket_states_.push_back(std::move(*st));
            break;
    }
}

void GameClient::rebuild_world() {
    WorldView w;
    w.tick = reader_->latest_tick();
    reader_->for_each([&](net::EntityId id, const net::ReplicationReader::View& v) {
        switch (v.type) {
            case kTypeUnit:
                if (auto s = UnitState::unpack(v.data)) w.units.push_back({id, *s});
                break;
            case kTypeHero:
                if (auto s = HeroState::unpack(v.data)) w.heroes.push_back({id, *s});
                break;
            case kTypeBuilding:
                if (auto s = BuildingState::unpack(v.data)) w.buildings.push_back({id, *s});
                break;
            case kTypeNode:
                if (auto s = NodeState::unpack(v.data)) w.nodes.push_back({id, *s});
                break;
            case kTypeShrine:
                if (auto s = NodeState::unpack(v.data)) w.shrines.push_back({id, *s});
                break;
            case kTypePort:
                w.port = NodeState::unpack(v.data);
                break;
            case kTypeGodFx:
                w.godfx = NodeState::unpack(v.data);
                break;
            case kTypeObjective:
                if (auto s = NodeState::unpack(v.data)) {
                    w.objectives.push_back({id, *s});
                    if (s->owner == kObjShift && welcome_ && welcome_->maze && (!(links_from_row(*s) == maze_links_) || build_from_row(*s) != maze_build_)) {
                        maze_build_ = build_from_row(*s);
                        maze_links_ = links_from_row(*s);  // the hallways moved: predict against the new walls
                        set_maze(build_maze_map(maze_layout(welcome_->seed, welcome_->maze_season, maze_links_, maze_build_), welcome_->hades));
                    }
                }
                break;
            case kTypeShop:
                w.shop = NodeState::unpack(v.data);
                break;
            case kTypeMonster:
                if (auto s = MonsterState::unpack(v.data)) w.monsters.push_back({id, *s});
                break;
            case kTypeAttackFx:
                if (auto s = AttackFxState::unpack(v.data)) w.fx.push_back({id, *s});
                break;
            case kTypePlayer:
                w.me = PlayerState::unpack(v.data);
                break;
            case kTypeMatch:
                w.match = MatchState::unpack(v.data);
                break;
        }
    });
    world_ = std::move(w);
}

void GameClient::set_input(HeroInput input) {
    held_input_ = input;
    have_input_ = true;
}

// One input sample per tick, whatever the frame rate: the server applies exactly one input per
// tick, so predicting at the same rate keeps the two in step.
void GameClient::input_tick() {
    HeroInput in = held_input_;
    if (predictor_) in = predictor_->step(in);
    else in.seq = ++input_seq_;
    recent_inputs_.push_back(in);
    while (recent_inputs_.size() > kInputRepeats) recent_inputs_.pop_front();
    const std::vector<HeroInput> v(recent_inputs_.begin(), recent_inputs_.end());
    client_.send(kChannelInput, encode_inputs(v));
}

void GameClient::send_command(const Command& c) {
    if (client_.connected() && welcome_) client_.send(kChannelReliable, encode_command(c));
}

void GameClient::send_pocket_orders(const PocketOrdersMsg& m) {
    if (client_.connected() && welcome_) client_.send(kChannelReliable, encode(m));
}

std::vector<PocketStateMsg> GameClient::take_pocket_states() {
    std::vector<PocketStateMsg> out;
    out.swap(pocket_states_);
    return out;
}

std::vector<Event> GameClient::take_events() {
    std::vector<Event> out;
    out.swap(events_);
    return out;
}

std::vector<CommandResult> GameClient::take_command_results() {
    std::vector<CommandResult> out;
    out.swap(results_);
    return out;
}

}  // namespace gorgo::game
