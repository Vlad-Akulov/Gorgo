#include "gorgo/game/game_client.h"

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
    pocket_arena_.reset();
    pocket_states_.clear();
    world_ = {};
    joined_sent_ = false;
    recent_inputs_.clear();
    applied_ticks_seen_ = ~0u;
}

void GameClient::update(double now) {
    now_ = now;
    client_.update(now);
    net::NetEvent ev;
    while (client_.poll_event(ev)) {
        if (ev.type == net::NetEvent::Type::Disconnected) {
            welcome_.reset();
            joined_sent_ = false;
            retry_at_ = now + 0.5;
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
    if (!joined_sent_) {
        client_.send(kChannelReliable, encode(Join{config_.faction, config_.name}));
        joined_sent_ = true;
    }

    std::vector<uint8_t> m;
    while (client_.receive(kChannelReliable, m)) on_reliable(m);
    while (client_.receive(kChannelInput, m))
        if (auto e = decode_events(m)) events_.insert(events_.end(), e->begin(), e->end());

    bool changed = false;
    while (client_.receive(kChannelSnapshot, m)) changed |= reader_->apply(m);
    if (changed) {
        rebuild_world();
        uint8_t ack[16];
        const size_t n = reader_->make_ack(ack);
        if (n) client_.send(kChannelSnapshot, {ack, n});
    }
}

void GameClient::on_reliable(const std::vector<uint8_t>& m) {
    const auto kind = message_kind(m);
    if (!kind) return;
    switch (DownMessage(*kind)) {
        case DownMessage::Welcome:
            if (auto w = decode_welcome(m)) welcome_ = *w;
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
    if (!client_.connected() || !welcome_) return;
    input.seq = ++input_seq_;
    recent_inputs_.push_back(input);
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
