// Server-side players for empty seats. They use the same inputs and commands a
// person would (set_hero_input, command), so a bot can never do anything a
// human cannot; they only see the whole world instead of one screen of it.
//
// A bot is deterministic for a given seed. The seed picks a playstyle (how big
// a wave the Theban gathers, how often the Spartan plants first, how good the
// aim is), so the balance tool can measure the game against a spread of
// opponents instead of one script.
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <vector>

#include "gorgo/game/sim.h"

namespace gorgo::game {

struct BotStyle {
    // Spartan
    float skill = 1.0f;          // 0..1: aim error shrinks and decisions get sharper as it grows
    float retreat_hp = 35.0f;    // fall back toward our Standards/start below this hp
    float hold_min = 14.0f;      // back off when an enemy is closer than this
    float hold_max = 28.0f;      // close in when farther than this
    bool plant_first = true;     // head for the chokepoint and plant before fighting
    bool raid = true;            // once a Standard is down, go and strip Theban mines
    // Theban
    int wave_size = 7;           // units gathered before the wave leaves
    float order_period = 3.0f;   // seconds between orders
    bool flank = true;           // runners swing wide while shields and brutes hold the front
    int brute_every = 5;         // every Nth unit raised is a brute (0 = never)
    bool expand = true;          // raise a third tooth field and send runners to claim mines on the far half

    static BotStyle from_seed(uint64_t seed);
};

// What a bot Spartan can see of the Labyrinth: the things a person finds on the panel and the floor. The server fills it.
struct MazeSight {
    struct Trap { Vec2 pos; int phase = 0; bool fire = false; };
    std::vector<Vec2> treasure, vaults;  // not yet emptied, world frame
    Vec2 exit;
    bool exit_open = false;
    Vec2 minotaur;
    bool minotaur_alive = false;
    std::vector<Trap> traps;
    std::optional<Vec2> altar, race;  // Ares' altar, no gift given yet; Hermes' race: its middle, or the lit stone
    bool racing = false;
    int rooms = 0;  // treasure rooms this Spartan has emptied on this visit
};

class Bot {
public:
    explicit Bot(uint64_t seed = 0) : style_(BotStyle::from_seed(seed)), rng_(seed * 0x9E3779B97F4A7C15ull + 0x1234567ull) {}
    explicit Bot(const BotStyle& style, uint64_t seed = 0) : style_(style), rng_(seed * 0x9E3779B97F4A7C15ull + 0x1234567ull) {}
    const BotStyle& style() const { return style_; }

    // Call once per sim tick, before Sim::tick(), for a seat held by a bot.
    void think(Sim& sim, uint8_t player);
    // With this a bot Spartan walks into the Labyrinth for real; without it, it only delves at a mouth (tannery.h).
    void see_maze(std::optional<MazeSight> sight) { sight_ = std::move(sight); }

private:
    std::set<uint32_t> standard_party_;  // fighters sent to take a Standard down
    double next_relic_ = 0;
    std::set<uint32_t> relic_party_;  // soldiers sent after the relic, or to stand by ours
    void run_from_the_feast(Sim& sim, uint8_t player);
    void huddle(Sim& sim, uint8_t player);       // Boreas: bring everyone in
    void flee_flames(Sim& sim, uint8_t player);  // Prometheus: step off the burning ground
    double next_flight_ = 0, next_huddle_ = 0;
    void think_sparta(Sim& sim, uint8_t player);
    void fighting_retreat(Sim& sim, uint8_t player, const Hero& h, Vec2 way, HeroInput& in);
    void walk_maze(Sim& sim, uint8_t player, const Hero& h);
    std::optional<MazeSight> sight_;
    bool below_ = false, going_below_ = false;  // in the Labyrinth; pressed Use at a mouth to get there
    // A raid on a city's building: now and then, while he is fresh and has spent something on his arms.
    void plan_raid(const Sim& sim, uint8_t player, const Hero& h);
    bool press_raid(Sim& sim, uint8_t player, const Hero& h, HeroInput& in);
    uint32_t raid_ = 0;  // the building he is after (0 = none)
    // Where he last had to get away from (a tower's reach, a crowd): for a while the way anywhere goes round it, or he
    // walks straight back in and paces at its edge.
    Vec2 shy_at_{};
    float shy_radius_ = 0;
    double shy_until_ = 0;
    Vec2 raid_from_;     // where he shoots it from
    double raid_until_ = 0, raid_next_ = 0;
    int want_rooms_ = 0;                        // treasure rooms it means to empty before turning back
    double below_since_ = 0;
    std::optional<Vec2> below_goal_;
    const GameMap* below_map_ = nullptr;        // the walls the route was found on: they move
    void think_thebes(Sim& sim, uint8_t player);
    void waylay(Sim& sim, uint8_t player);       // the Spartan is carrying Labyrinth Kleos home: head him off
    std::set<uint32_t> waylayers_;
    double next_waylay_ = 0;
    void break_fires(Sim& sim, uint8_t player);
    void break_standards(Sim& sim, uint8_t player);
    void seek_relic(Sim& sim, uint8_t player);
    double fires_since_ = -1;  // when all the watch-fires were last found lit (-1: they are not)
    void think_gods(Sim& sim, uint8_t player);
    void think_merchants(Sim& sim, uint8_t player);
    static bool pact_wants(const Sim& sim, uint8_t player, PactTask task);  // it has a pact under way for this
    void route_caravans(Sim& sim, uint8_t player);  // send idle caravans out
    static bool caravan_needed(const Sim& sim, uint8_t player);  // paid cargo waits and none is left to fetch it
    void think_athens(Sim& sim, uint8_t player);
    // bot_errands.cpp: a Trader to a shrine now and then, and one spare hand to the stones and old buildings.
    void make_offerings(Sim& sim, uint8_t player);
    void walk_the_land(Sim& sim, uint8_t player);
    uint32_t offering_cart_ = 0, offering_shrine_ = 0;  // the Trader away with an offering (0: none): routing leaves it be
    double next_offering_ = 0, offering_until_ = 0;
    uint32_t hand_ = 0, hand_site_ = 0;  // the one out walking, and to which building (0: the stones)
    bool tried_stones_ = false;
    double next_errand_ = 0, hand_until_ = 0, next_step_ = 0;
    void thebes_escorts(Sim& sim, uint8_t player);  // a Shieldwall walks with each Trader: its aura covers the cart
    void thebes_tower(Sim& sim, uint8_t player);    // spare adamantium goes into a tower on the Spartan's side of town
    void seek_cure(Sim& sim, uint8_t player);       // Apollo's plague: open the hearth, and send the sick to one
    std::map<uint8_t, Stance> before_plague_;       // the stances it changed to do so, by faction
    double next_cure_ = 0;
    void answer_raid(Sim& sim, uint8_t player);     // a city sends a few nearby fighters at a hero striking its buildings
    std::map<uint32_t, int> building_hp_;           // as last seen, to notice a blow
    std::map<uint32_t, Vec2> answerers_;            // the fighters sent, and where each was taken from
    uint32_t attacker_ = 0;                         // the hero they are after (0: nobody)
    Vec2 struck_at_{};
    double answer_until_ = 0, next_answer_ = 0;
    std::set<uint32_t> escorts_;
    int towers_raised_ = 0;
    bool tower_wanted_ = false;
    void thebes_arms(Sim& sim, uint8_t player);  // a Theban unit walks to an Athenian Workshop to buy Arms
    void thebes_raid(Sim& sim, uint8_t player);  // while Athens shut Thebes out, two units go after a loaded cart
    void thebes_doctrine(Sim& sim, uint8_t player);
    bool saving_ = false;
    uint32_t arms_runner_ = 0;
    std::vector<uint32_t> raiders_;
    double next_athens_ = 0;
    void answer_deals(Sim& sim, uint8_t player);
    float noise();  // uniform in [-1, 1], deterministic

    BotStyle style_;
    uint64_t rng_;
    double clock_ = 0;
    double next_decision_ = 0;
    double next_reshape_ = 0;  // the Gods: when the ground may be reshaped again
    double next_pass_ = 240.0;
    double next_power_ = 0, next_patron_ = 0;
    double saving_since_ = 0;            // the Gods: when they began to save for a power they cannot yet pay
    std::array<double, 32> used_{};     // the Gods: when each power was last cast (by its number)
    double next_orders_ = 0;
    int sow_counter_ = 0;
    double strafe_flip_ = 0;
    float strafe_ = 1;
    std::vector<Vec2> route_;
    size_t route_index_ = 0;
    Vec2 route_goal_;
    double route_age_ = 0;
    struct Wave {
        std::vector<uint32_t> anchors, swarm;  // shields and brutes hold the front; runners swing wide
        std::vector<uint32_t> drums;           // Drummers walk together behind them
        Vec2 stage, stage_flank;
        double t0 = 0;
        bool launched = false;
    };
    std::vector<Wave> waves_;
    std::set<uint32_t> star_squad_;  // a city's units sent to a world event
    std::map<uint32_t, uint32_t> mine_guards_;  // mine id -> the runner keeping it (Thebes' standing goals)
    std::set<uint32_t> claimers_;    // runners sent to claim mines
    std::map<uint32_t, std::set<uint32_t>> beacon_squads_;  // beacon id -> units sent to hold it
    std::set<uint32_t> dispatched_;  // Theban units already sent out
    // Spartan errands: the systems beyond fighting (shop, goods, shrines, beasts, relic, riddle, trade posts).
    enum class Errand : uint8_t { None, Shop, Shrine, Beast, Relic, Stone, Post, Beacon, Star, Delve, Raid, Banner, Site, Hunt };
    struct Plan { Errand kind = Errand::None; Vec2 pos; float reach = 3.0f; uint32_t id = 0; };
    Plan choose_errand(const Sim& sim, uint8_t player, const Hero& h) const;
    void shop_actions(Sim& sim, uint8_t player);
    void contest_event(Sim& sim, uint8_t player);
    double delve_next_ = 0, next_conduct_ = 0;
    void hired_guard(Sim& sim, uint8_t player);
    void safe_passage(Sim& sim, uint8_t player);
    double next_shop_ = 0, shop_block_until_ = 0, shop_idle_ = 0;  // (a visit that buys nothing for a while pauses shop errands)
    // Theban: the unit sent to the shop to buy upgrades.
    uint32_t buyer_ = 0;
    void thebes_shop(Sim& sim, uint8_t player);
    void thebes_build(Sim& sim, uint8_t player);
    void hold_still(Sim& sim, uint8_t player);
    void do_works(Sim& sim, uint8_t player);
    void do_quest(Sim& sim, uint8_t player, const Sim::Deal& d);  // send who a great work needs to where it is done
    double next_works_ = 0;
    std::set<uint32_t> work_hands_;               // who it sent
    void task_workers(Sim& sim, uint8_t player);  // send builders to sites and put idle Workers to work
    void take_loan(Sim& sim, uint8_t player);
    void route_traders(Sim& sim, uint8_t player);  // give Traders their routes
    void rivalry(Sim& sim, uint8_t player);        // a city or Corinth turns on whichever of the other two runs away with the match
    void war_party(Sim& sim, uint8_t player);      // and goes for what earns it: its Traders, then mines, then buildings
    void defend_port(Sim& sim, uint8_t player);   // Corinth: the blades go and clear a blockade off the port
    std::set<uint32_t> port_party_;
    double next_port_ = 0;
    double next_rivalry_ = 0, next_war_ = 0;
    Faction war_ = Faction::Spectator;             // whom it turned on (Spectator: nobody)
    std::set<uint32_t> fire_party_;  // sent to put a watch-fire out while all of them burn
    uint32_t fire_target_ = 0;
    bool fire_war_ = false;  // war on Thebes declared for that alone
    double next_fire_ = 0, peace_until_ = 0;
    std::set<uint32_t> war_party_;
    float aim_error_ = 0;
    double aim_resample_ = 0;
};

uint16_t yaw_for(Vec2 direction);

}  // namespace gorgo::game
