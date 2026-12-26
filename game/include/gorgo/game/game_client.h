// The client side of the game protocol, with no graphics in it. The Godot
// front end talks to this through the bridge; tests and bot clients use it
// directly. It owns the connection and the replicated copy of the world.
#pragma once

#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "rooms.h"
#include "gorgo/game/messages.h"
#include "gorgo/game/pocket_wire.h"
#include "gorgo/game/predictor.h"
#include "gorgo/net/client.h"

namespace gorgo::game {

struct GameClientConfig {
    Faction faction = Faction::Sparta;  // None: join nothing, only ask who holds the seats (the menu)
    std::string name = "player";
    bool auto_rejoin = true;  // reconnect after a disconnect (the server restarts the match between games)
    uint64_t key = 0;         // Join::key: keep it between runs to get your seat back after a crash
};

// Why there is no connection, for telling the player.
enum class LinkProblem : uint8_t {
    None,
    NoAnswer,      // nothing at that address answers
    HostClosed,    // the host ended the game (kept until a server is there again)
    WrongVersion,  // a server answered, built from a different version
    Lost,          // we were connected and stopped hearing from the server
    ServerFull,
};

// The world as last received, decoded.
struct WorldView {
    struct U { uint32_t id; UnitState s; };
    struct H { uint32_t id; HeroState s; };
    struct B { uint32_t id; BuildingState s; };
    struct N { uint32_t id; NodeState s; };
    struct M { uint32_t id; MonsterState s; };
    struct F { uint32_t id; AttackFxState s; };
    std::vector<F> fx;  // monsters' special attacks in sight
    std::vector<U> units;
    std::vector<H> heroes;
    std::vector<B> buildings;
    std::vector<N> nodes;
    std::optional<NodeState> port;   // the neutral port (kTypePort)
    std::optional<NodeState> godfx;  // lingering god effects (kTypeGodFx)
    std::vector<N> objectives;  // beasts, the relic and riddle stones (kTypeObjective)
    std::vector<N> shrines;  // neutral objectives (kTypeShrine)
    std::optional<NodeState> shop;  // the trading post (kTypeShop)
    std::vector<M> monsters;  // roaming monsters in interest; empty when the server hosts none
    std::optional<PlayerState> me;
    std::optional<MatchState> match;
    uint32_t tick = 0;
};

// The boxes a hero walks into, as the server has them: the buildings and mines of a replicated world.
std::vector<GameMap::Block> solid_blocks(const WorldView& world);

class GameClient {
public:
    // Which Labyrinth hallways are open now.
    const labyrinth::rooms::Links& maze_links() const { return maze_links_; }
    uint8_t maze_build() const { return maze_build_; }
    GameClient(net::Transport& transport, const GameClientConfig& config);

    void connect(const net::Address& server, double now);
    void update(double now);
    void disconnect() { client_.disconnect(); }  // leave the seat at once (the bridge does this when Godot picks another)

    bool connected() const { return client_.connected(); }
    LinkProblem link_problem() const { return problem_; }
    const std::optional<Welcome>& welcome() const { return welcome_; }
    std::optional<DenyReason> denied() const { return denied_; }
    // Who holds each seat; only filled for a client with faction None.
    const std::optional<std::vector<SeatInfo>>& seats() const { return seats_; }

    // The map, for predicting the local hero. Without it the hero is shown where the
    // server last said it was. Can be called any time; takes effect from the next snapshot.
    void set_map(std::shared_ptr<const GameMap> map);
    // The Labyrinth layer's map (maze_layer.h builds it from the match seed in the Welcome), so prediction holds inside it.
    void set_maze(std::shared_ptr<const GameMap> maze);

    // Hero input: call whenever it changes, or every frame. It is the held input; the client
    // samples it at the tick rate (60 Hz), stamps each sample with a sequence number, predicts
    // the hero with it, and sends it (with the two before it, for loss).
    void set_input(HeroInput input);
    // The locally predicted hero, once the first hero snapshot has arrived and a map is set.
    std::optional<PredictedHero> predicted_hero() const;
    const HeroPredictor* predictor() const { return predictor_.get(); }
    const GameMap* ground() const { return ground_.get(); }  // the surface the prediction walks on, as it stands now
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
    void input_tick();
    void reconcile_hero();

    GameClientConfig config_;
    net::Schema schema_;
    net::Client client_;
    std::unique_ptr<net::ReplicationReader> reader_;
    net::Address server_;
    bool have_server_ = false, joined_sent_ = false;
    std::optional<Welcome> welcome_;
    std::optional<DenyReason> denied_;
    std::optional<std::vector<SeatInfo>> seats_;
    double next_lobby_ = 0;
    LinkProblem problem_ = LinkProblem::None;
    WorldView world_;
    std::deque<HeroInput> recent_inputs_;
    HeroInput held_input_;
    bool have_input_ = false;
    double next_input_tick_ = 0, last_update_ = 0;
    std::unique_ptr<HeroPredictor> predictor_;
    std::shared_ptr<const GameMap> map_, maze_;
    // The surface as it stands now, which the prediction walks on: map_ plus what the server has put there this match
    // (mines and buildings, ground the Gods have reshaped).
    std::shared_ptr<GameMap> ground_;
    std::vector<Vec2> gates_;  // the Labyrinth's doorways up here
    void refresh_ground();
    labyrinth::rooms::Links maze_links_;
    uint8_t maze_build_ = 0;
    uint32_t input_seq_ = 0;
    std::vector<Event> events_;
    std::vector<CommandResult> results_;
    std::optional<PocketArenaMsg> pocket_arena_;
    std::vector<PocketStateMsg> pocket_states_;
    double now_ = 0, retry_at_ = 0;
    uint32_t applied_ticks_seen_ = ~0u;
};

}  // namespace gorgo::game
