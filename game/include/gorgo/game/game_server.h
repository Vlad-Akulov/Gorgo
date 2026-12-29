// The authoritative game server: a Sim driven at a fixed rate, the network
// layer, and the rules for who sees what.
//
// What each player is told (interest management):
//   Spartan  all buildings, heroes, nodes, match state; units within 120 m of
//            their hero (or of their Standards).
//   Theban   all of their own units and tooth fields; the Spartan hero and
//            Standards only while within 45 m of one of their units or
//            buildings (fog of war). Thebes and Athens see through each other's
//            units and buildings, unless either holds the other enemy.
// Snapshot rates: Spartan 60 Hz, Theban 20 Hz.
//
// Empty seats are played by bots. A person who joins takes a bot's seat; if
// they leave the bot takes it back.
#pragma once

#include <set>
#include <array>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "gorgo/game/bots.h"
#include "gorgo/game/messages.h"
#include "gorgo/game/monsters.h"
#include "gorgo/game/sim.h"
#include "gorgo/net/server.h"

namespace gorgo::game {

class PocketHost;
class MazeHost;

struct GameServerConfig {
    SimConfig sim;
    std::string map_name = "proto0";
    std::string kleos_log_dir;  // debug: write each match's Kleos record here (docs/features/kleos-log.md); "" = off
    bool fresh_maps = false;  // every match gets its own generated map (docs/features/fresh-maps.md)
    uint16_t max_clients = 16;  // the seats, spectators, and people still choosing one in the menu
    net::SipKey secret{};
    double result_screen_seconds = 10.0;  // how long a finished match stays up before the next one
    double join_timeout = 5.0;            // a connection that does not say who it is gets dropped
    bool bots_fill_seats = true;
    // A player who drops without leaving (crash, lost network) has their seat held this long; a bot plays it meanwhile.
    double seat_hold_seconds = 60.0;
    bool gods_bot = true;            // an unseated Gods seat casts powers by itself (off for tests that need an undisturbed hero)
    uint32_t base_seed = 1;  // match n gets a seed derived from this and n
    float spartan_view_m = 120.0f;
    float theban_view_m = 45.0f;
    bool pocket_demo = false;             // host one Argo pocket (docs/pocket.md); see pocket_server.cpp
    int pocket_guards = 0;                // guardians of the first star, one more for each the Argo wins (docs/features/argo-voyages.md)
    float pocket_rest_s = 0;              // after a star is settled another rises this much later (0 = the one star only)
    int pocket_prize_kleos = 12;          // what a won star is worth to the seat the Argo sails for
    // The enterable Labyrinth layer (docs/labyrinth.md, "Entering the Labyrinth"): heroes press Use at a gate to go in.
    bool maze = false;
    bool hades = false;  // the trial underworld (--hades); needs the maze
    uint32_t maze_season = 0;
    // Kleos the Spartans earn the first time a hero reaches the chamber on a visit (guess).
    int maze_chamber_kleos = 20;
    // Each Thread shard vault (four per Labyrinth): Kleos, Drachma and monster goods for the Spartan who opens it (guesses).
    int maze_vault_kleos = 20, maze_vault_drachma = 120, maze_vault_goods = 4;
    int maze_exit_kleos = 35, maze_exit_drachma = 250, maze_exit_goods = 8;  // finding the way out (guesses)
    int maze_deed_drachma = 75, maze_deed_kleos = 8;  // on top, per den beast slain and hoard or vault emptied that visit (guesses)
    int maze_unit_hoard_silver = 8;  // to the owner of a unit cast below that reaches a treasure room (guess)
    int maze_hoard_drachma = 40, maze_hoard_goods = 3, maze_shrine_kleos = 3;  // treasure and shrine rooms (guesses)
    // The king's gold pays at the way out only, and there makes everything else carried worth this much. (guesses)
    int maze_king_drachma = 150, maze_king_kleos = 25, maze_king_haul_pct = 200;
    // The sown field's first wave; the second is worth twice this and the third four times. Carried like a hoard. (guesses)
    int maze_sown_drachma = 60, maze_sown_goods = 2, maze_sown_kleos = 3;
    // Ares' altar, the first gift; the second is worth twice this and the third three times. Carried. (guesses)
    int maze_blood_drachma = 40, maze_blood_goods = 1, maze_blood_kleos = 3;
    // Hermes' race, once a visit. Carried. (guesses)
    int maze_race_drachma = 100, maze_race_goods = 4, maze_race_kleos = 6;
    // A hero's treasure is carried, not paid: each further room on a visit is worth another share (up to
    // maze_haul_shares of them), a gate banks it, the way out adds to it, a goring spills some and death all (guesses).
    int maze_haul_shares = 3, maze_haul_exit_pct = 150, maze_haul_spill_pct = 50;
    // A Minotaur catch takes this share of the hero's maximum health (100 = the old instant kill). It then feeds for 2 s.
    int maze_trap_pct = 35;  // of his full health, what a trap room's spikes take (guess)
    int maze_catch_pct = 60;
    // Surface spots of the entrances (gate N, gate S, then the open shafts); empty = spread around the chokepoint.
    std::vector<Vec2> maze_gates;
    // Roaming neutral monsters (world/wander), replicated as kTypeMonster entities with the same interest rules as
    // units. Their map must share the sim map's coordinate frame. Planned again for every match with its seed.
    std::shared_ptr<MonsterHost> monsters;
    // Percent of the usual Kleos Thebes earns when a monster kills a hero (design call: 100 = counts as a hero kill).
    int monster_hero_kill_kleos_pct = 100;
};

// The rules every real match is played by, for --pace quick, standard or long. gorgo_server and gorgo_sim both use it, so
// simulated matches are the same game. False: not a pace.
bool apply_match_rules(GameServerConfig& config, const std::string& pace, bool classic_economy = false);

class GameServer {
public:
    GameServer(net::Transport& transport, std::shared_ptr<const GameMap> map, const GameServerConfig& config);

    // Call often (every frame or every millisecond or two). Runs the network
    // and as many fixed ticks as `now` calls for (at most a few, so that one
    // slow moment cannot turn into a spiral).
    void update(double now);
    // The host is ending the game. announce_closing() tells everyone why the goodbye is coming; keep calling update() for
    // a moment so that it arrives, then close() drops them all. A crashed server does neither, and clients keep trying.
    void announce_closing();
    void close();
    // The debug Kleos record of the current match, written once into config.kleos_log_dir ("" = off, or nothing to write).
    void save_kleos_log_once();

    // One tick with bots in every seat and nothing sent to anybody: a match as fast as the processor goes (gorgo_sim).
    // Starts the match on the first call. False once it is over; it is never reset.
    bool step_headless();
    const std::vector<Event>& headless_events() const { return tick_events_; }  // what happened in that tick
    uint32_t match_seed() const { return match_seed_; }

    const Sim& sim() const { return *sim_; }
    Sim& sim_for_tests() { return *sim_; }
    const MazeHost* maze_for_tests() const { return maze_.get(); }
    // Rows the replication writer would not take (an id older than one already sent): nobody ever sees such a thing.
    uint32_t refused_rows_for_tests() const { return refused_rows_; }
    struct Haul { int drachma = 0, goods = 0, kleos = 0, rooms = 0; };  // treasure a hero below has not yet got out
    Haul maze_haul(uint32_t hero) const { const auto it = maze_haul_.find(hero); return it == maze_haul_.end() ? Haul{} : it->second; }
    net::Server& net() { return server_; }
    size_t humans() const;
    uint64_t matches_started() const { return matches_started_; }
    const net::ReplicationWriterStats& replication_stats() const { return writer_->stats(); }

private:
    static constexpr uint8_t kNone = 255;
    struct Vis {
        uint8_t type = 0;
        Vec2 pos;
        uint8_t owner = 0;
        Faction faction = Faction::None;
        float eyes = 0;  // sees farther than a city's usual fog radius (a ballista, out to its shot)
        bool fogged = false;  // an objective row that is only sent to those who can see the spot (something carried)
        int tell = -1;        // a seat that is sent it wherever it is (the Palladium's thief, to those robbed)
    };
    struct Seat {
        uint16_t client = 0xFFFF;
        bool human() const { return client != 0xFFFF; }
        uint64_t key = 0;        // Join::key of the last person to sit here
        double held_until = 0;   // nobody else may take it before this time
        Bot bot;
    };
    struct Peer {
        bool connected = false;
        double connected_at = 0;
        uint8_t player = kNone;
        uint32_t last_input = 0;
        bool have_input = false;
        bool argo = false;  // the Argo seat: no sim player, only pocket messages
        bool spectator = false;  // watches everything, holds no seat, sends nothing
        std::optional<Join> waiting;  // asked for their own seat while the old connection may still be alive
    };

    void reset_match();
    // Argo pocket hosting, all in pocket_server.cpp.
    void pocket_reset();
    void pocket_welcome(uint16_t client);
    void pocket_tick();
    void pocket_orders(uint16_t client, const std::vector<uint8_t>& m);
    void pocket_join_argo(uint16_t client);
    void pocket_events(const std::vector<Event>& events, const std::vector<Sim::BashRam>& bashes);
    void pocket_melee();
    void pocket_open();
    void pocket_send_arena();
    void pocket_guardians();
    Faction pocket_neediest() const;
    bool pocket_serves(uint8_t owner) const;  // is this player the seat the Argo sails for?
    // The Labyrinth layer, all in maze_server.cpp.
    void maze_reset();
    void maze_rebuild();
    void new_minotaur_entity();
    std::set<uint32_t> maze_below_;  // the heroes in the Labyrinth at the last tick
    void maze_tick();
    int blood_price(uint8_t owner) const;  // health Ares takes per gift
    void maze_publish();
    MazeSight maze_sight(uint32_t hero) const;  // for a bot Spartan
    void maze_bank(uint32_t hero, int pct);  // pays what `hero` carries, at pct percent, and empties it
    void handle_net_events();
    void handle_messages(uint16_t client);
    void on_join(uint16_t client, const Join& j);
    void drop_client(uint16_t client, net::DisconnectReason reason);
    void send_seats(uint16_t client);
    void step();
    void advance();  // bots, monsters, the Sim and the other layers: everything in a tick but telling the clients
    void step_monsters();
    void publish();
    void send_snapshots();
    void send_events();
    bool interested(uint16_t client, const net::EntityInfo& e) const;
    bool rival_city(uint8_t player, uint8_t owner) const;  // `owner` is the other city, and the two are at war
    struct Pending {
        uint32_t id = 0;
        uint8_t type = 0;
        uint32_t tag = 0;
        std::vector<uint8_t> state;
    };
    void flush_pending();
    void upsert(uint32_t id, uint8_t type, const uint8_t* state, size_t size, Vec2 pos, uint8_t owner, Faction f);

    std::shared_ptr<const GameMap> map_;
    GameServerConfig config_;
    net::Schema schema_;
    net::Server server_;
    std::unique_ptr<Sim> sim_;
    std::unique_ptr<net::ReplicationWriter> writer_;
    std::vector<Seat> seats_;
    std::vector<Peer> peers_;
    uint32_t refused_rows_ = 0;
    uint32_t relic_seen_id_ = 0, relic_bearer_ = 0, relic_drop_id_ = 0;  // the row that shows who is carrying the Palladium, and for whom it was made
    std::vector<Vis> vis_;  // rebuilt every tick; an entity's tag indexes into it
    std::vector<uint32_t> live_, previous_live_;
    std::vector<Pending> pending_;
    std::vector<Event> tick_events_;
    double now_ = 0, tick_clock_ = -1, over_since_ = -1, empty_since_ = -1;
    bool kleos_log_saved_ = false;
    uint32_t over_ticks_ = 0;  // ticks the finished match has stayed up: snapshots go on counting
    uint64_t matches_started_ = 0;
    std::shared_ptr<PocketHost> pocket_;
    uint32_t pocket_ticks_ = 0;
    bool pocket_dirty_ = false;
    struct Guardian {  // the star's own defenders: they live in the pocket only
        uint16_t id = 0;
        Vec2 pos;
        int hp = 0;
        uint64_t next_strike = 0;
    };
    std::vector<Guardian> guardians_;
    Faction patron_ = Faction::Athens, next_patron_ = Faction::Athens;  // whom this voyage sails for, and the next
    Vec2 star_;
    int voyage_ = 0, stars_won_ = 0;
    bool star_told_ = false;             // the seats have heard of this star
    uint64_t next_star_tick_ = 0;       // sim tick (0: none coming)
    std::map<uint32_t, uint64_t> pocket_melee_next_;  // Thebes unit id -> sim tick it may strike an Argo unit again
    std::shared_ptr<MazeHost> maze_;
    uint32_t maze_entity_ = 0;
    uint32_t maze_vault_first_ = 0;  // ids of the four vault rows, then the heart row
    int maze_turns_ = 0;             // the Gods' turns already carried out
    std::vector<uint32_t> maze_dens_;  // the beasts of the den rooms, in MazeHost::dens() order
    bool maze_boss_alive_ = true;
    int maze_wakes_ = 0;  // Gods' wake-the-Minotaur casts already applied to it
    uint32_t maze_casts_ = 0;  // Cast below, as last seen
    std::map<uint32_t, Haul> maze_haul_;
    std::vector<uint32_t> maze_sown_;  // the sown field's Spartoi: one rises in the first wave, two, then three
    uint32_t match_seed_ = 0;
    uint32_t god_fx_id_ = 0;         // the Gods' lingering-effects entity
    uint32_t prices_id_ = 0;         // the shop's price multipliers (kObjPrices)
    std::map<uint32_t, uint32_t> work_ids_;  // a great work's deal row -> its site's row
    std::map<uint32_t, uint32_t> bearer_ids_;
    uint32_t star_id_ = 0;           // the Argo's star while one is up
    uint32_t monster_first_id_ = 0;  // entity id of monster 0 (consecutive after it)
};

}  // namespace gorgo::game
