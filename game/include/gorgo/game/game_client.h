// The client side of the game protocol, with no graphics in it. The Godot
// front end talks to this through the bridge; tests and bot clients use it
// directly. It owns the connection and the replicated copy of the world.
#pragma once

#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "gorgo/game/messages.h"
#include "gorgo/game/pocket_wire.h"
#include "gorgo/net/client.h"

namespace gorgo::game {

struct GameClientConfig {
    Faction faction = Faction::Sparta;
    std::string name = "player";
    bool auto_rejoin = true;  // reconnect after a disconnect (the server restarts the match between games)
};

// The world as last received, decoded.
struct WorldView {
    struct U { uint32_t id; UnitState s; };
    struct H { uint32_t id; HeroState s; };
    struct B { uint32_t id; BuildingState s; };
    struct N { uint32_t id; NodeState s; };
    std::vector<U> units;
    std::vector<H> heroes;
    std::vector<B> buildings;
    std::vector<N> nodes;
    std::optional<PlayerState> me;
    std::optional<MatchState> match;
    uint32_t tick = 0;
};

class GameClient {
public:
    GameClient(net::Transport& transport, const GameClientConfig& config);

    void connect(const net::Address& server, double now);
    void update(double now);

    bool connected() const { return client_.connected(); }
    const std::optional<Welcome>& welcome() const { return welcome_; }
    std::optional<DenyReason> denied() const { return denied_; }

    // Hero input: call every frame. Sends the newest input plus repeats of the last two.
    void set_input(HeroInput input);
    void send_command(const Command& c);

    const WorldView& world() const { return world_; }
    const net::ReplicationReader& replication() const { return *reader_; }
    // Events since the last call (hits, kills, ...); results of commands.
    std::vector<Event> take_events();
    std::vector<CommandResult> take_command_results();
    // Argo pocket (only present when the server hosts one): the arena once per
    // connection, then state messages. Orders replace one unit's queue.
    const std::optional<PocketArenaMsg>& pocket_arena() const { return pocket_arena_; }
    std::vector<PocketStateMsg> take_pocket_states();
    void send_pocket_orders(const PocketOrdersMsg& m);
    const net::ConnectionStats* stats() const { return client_.stats(); }

private:
    void on_reliable(const std::vector<uint8_t>& m);
    void rebuild_world();
    void reset_for_new_connection();

    GameClientConfig config_;
    net::Schema schema_;
    net::Client client_;
    std::unique_ptr<net::ReplicationReader> reader_;
    net::Address server_;
    bool have_server_ = false, joined_sent_ = false;
    std::optional<Welcome> welcome_;
    std::optional<DenyReason> denied_;
    WorldView world_;
    std::deque<HeroInput> recent_inputs_;
    uint32_t input_seq_ = 0;
    std::vector<Event> events_;
    std::vector<CommandResult> results_;
    std::optional<PocketArenaMsg> pocket_arena_;
    std::vector<PocketStateMsg> pocket_states_;
    double now_ = 0, retry_at_ = 0;
    uint32_t applied_ticks_seen_ = ~0u;
};

}  // namespace gorgo::game
