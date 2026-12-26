// The authoritative game simulation: the shared world, with no networking in it.
//
// Every seat acts on these same objects: the Spartan's javelins damage the
// units the cities command, and the cities' fighters take his Standard by
// holding the ground round it. Everything here is deterministic given the same inputs and
// map, which makes it testable without any network.
//
// Units: metres and seconds, positions from the map's top-left corner. Angles
// are radians; yaw 0 faces +x, and a positive yaw turns toward +y (clockwise
// on a map drawn with y down).
#pragma once

#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "gorgo/game/sim_state.h"
#include "gorgo/game/kleos_log.h"

namespace gorgo::game {

class Sim {
public:
    Sim(std::shared_ptr<const GameMap> map, const SimConfig& config = {});

    const GameMap& map() const { return *map_; }
    const SimConfig& config() const { return config_; }

    // Adds a player. Spartans get a hero; Thebans get two tooth fields and
    // Bronze. Returns the player index, or 255 if the match is full or the
    // map has no start for that faction.
    uint8_t add_player(Faction faction, const std::string& name, bool bot);
    // Turns a human's seat into a bot's (they left), or back.
    void set_bot(uint8_t player, bool bot);
    const Player* player(uint8_t index) const;
    size_t player_count() const { return players_.size(); }

    // Starts the clock. Until then the world is built but nothing moves.
    void begin_match();

    // Queues an input for the hero. Each tick applies one queued input to
    // movement (a few more when the queue has built up, so it drains), and with
    // an empty queue the hero stands still while its buttons stay held. So a
    // hero's movement depends on the sequence of inputs, never on when they
    // arrived, which is what lets the owner's client predict it exactly.
    void set_hero_input(uint8_t player, const HeroInput& input);
    CommandResult command(uint8_t player, const Command& command);
    // Hooks for the Argo pocket (game/src/pocket_server.cpp): damage from outside the sim's own rules,
    // and a movement slow for one hero. Both ignore unknown ids and return whether the hero exists.
    // `kleos_pct` scales the Kleos Thebes earns if this kills the hero (100 = a normal hero kill; monsters pass their setting).
    bool hurt_hero(uint32_t hero_id, int amount, int kleos_pct = 100);
    bool set_hero_speed_pct(uint32_t hero_id, int pct);
    // Installs the Labyrinth layer (map in local coordinates) and the portals into it. Heroes use a portal with kBtnUse.
    // The hallways moved: the same Labyrinth with other walls (portals and the Minotaur stay).
    void set_maze_map(std::shared_ptr<const GameMap> maze);
    // A beast that lives in a Labyrinth room (`at` in the shifted frame). Javelins, pay and respawn are as outside.
    uint32_t add_maze_beast(Vec2 at, uint8_t kind);
    void reset_maze_beast(uint32_t id, Vec2 at);  // whole again, in a new den
    void wake_sown(uint32_t id, Vec2 at);         // a sown Spartos rises at `at`; it takes a moment before it can leap
    void sleep_sown(uint32_t id);                 // ... and lies unseen until then
    void revive_boss();         // whole again, dead or alive (a new visit to the Labyrinth), a level up per death
    void heal_hero(uint32_t hero_id);  // back to full health
    bool heal_unit(uint32_t unit_id);  // back to full health; false if it had no wound
    // A unit below came on a treasure room: its owner is paid in silver.
    void unit_finds(uint32_t unit_id, int silver);
    uint32_t casts() const { return casts_; }  // how many groups the Gods have dropped below
    void mend_hero(uint32_t hero_id, int hp);  // a little back, up to full
    void set_maze(std::shared_ptr<const GameMap> maze, std::vector<MazePortal> portals);
    const GameMap* maze() const { return maze_.get(); }
    // Hades, the trial layer: opened after set_maze with the surface place of its mouth.
    void open_hades(Vec2 mouth);
    bool hades_open() const { return hades_ids_ != 0; }
    Vec2 hades_mouth_pos() const { return hades_mouth_; }
    uint32_t hades_ids() const { return hades_ids_; }  // the throne's row; +1 the mouth above, +2 the way up
    const std::vector<Shade>& shades() const { return shades_; }
    const std::vector<MazePortal>& maze_portals() const { return portals_; }
    // Bots cannot walk the Labyrinth: a bot Spartan standing at one of its mouths for long enough comes away with a bar
    // of adamantium (true the moment it does). Anyone may catch them there.
    bool delve_at_mouth(uint8_t player, float dt);
    // ---- relations (docs/features/relations.md); `from` and `to` are player indices
    Stance stance(uint8_t from, Faction to) const;
    bool hostile(uint8_t from, uint8_t to) const;   // `from` holds `to` an enemy: attacked on sight
    bool friendly(uint8_t from, uint8_t to) const;  // ...a friend: never attacked, never hurt
    // The Olympic truce (world_events.h): while it holds between two sides, nobody's weapons go to them on their own.
    bool truce_on() const;
    bool truce_holds(uint8_t a, uint8_t b) const;
    bool at_arms(uint8_t from, uint8_t to) const { return hostile(from, to) && !truce_holds(from, to); }  // may be attacked unbidden
    // Apollo's plague: the nearest place where `guest` would be cured (a friendly stranger's hearth), if there is one.
    bool hearth(uint8_t guest, Vec2 from, Vec2& at, uint8_t& host) const;
    bool trade_open(Faction a, Faction b) const;    // neither side holds the other an enemy
    bool timber_refused(Faction buyer) const;       // Thebes will not sell this side timber (kTimberAct)
    // A city friendly to the Spartan pays him the safe-passage price for what he brings.
    bool offers_conduct(uint8_t city) const;
    CommandResult set_stance(uint8_t player, Faction to, Stance want);
    const std::vector<MazePortal>& portals() const { return portals_; }
    // Kleos from outside the sim's own rules (a reward the server grants, e.g. the Labyrinth's chamber).
    void award_kleos(Faction f, int amount, KleosWhy why = "award") { add_kleos(f, amount, why); }
    // The debug record (empty unless SimConfig::kleos_log), and the match clock its rows use.
    const std::vector<KleosRow>& kleos_log() const { return kleos_log_; }
    float match_elapsed() const { return std::max(0.0f, config_.match_seconds - seconds_left_); }
    // The Argo pocket is the server's, not the sim's: it reports what happens to its star here.
    void voyage(uint32_t what, Faction patron, Vec2 at, int kleos) {
        if (kleos > 0) add_kleos(patron, kleos, "Argo star won");
        emit({Event::Type::Voyage, what, uint32_t(patron), at, {}, kleos});
    }
    // The Labyrinth's prizes are carried home: up by one place (chosen in set_maze, away from the gates and far from his
    // camp), then overland. The Kleos is paid within kCampReachM of the camp and lost if he falls first.
    static constexpr float kCampReachM = 14.0f;
    Vec2 way_home() const { return way_home_; }
    void carry_prize(uint8_t player, int kleos, const char* why);
    int carried_kleos(uint8_t player) const;
    // A Labyrinth vault opened by the Spartan player's hero: Drachma (Gods get their share), Kleos and monster goods.
    void pay_maze_loot(uint32_t row_id, uint8_t player, int drachma, int kleos, int goods, bool adamantium = true, bool deed = true,
                       KleosWhy why = "Labyrinth prize");
    // A treasure room emptied into the hero's arms: it counts as a deed now, and is paid when it gets out.
    void maze_find(uint32_t row_id, uint8_t player);
    // Puts a hero somewhere (tests, and later mission drop-ins); clears its velocity.
    bool teleport_hero(uint32_t hero_id, Vec2 pos);
    bool teleport_unit(uint32_t unit_id, Vec2 pos);
    // A Thebes unit hurt from outside (the Argo's shots); false for an unknown id.
    bool hurt_unit(uint32_t unit_id, int amount, uint8_t attacker_player = 255);
    // Bashes since the last call: the sim applies them to its own units, and this lets the Argo pocket (which the
    // sim knows nothing about) apply the same ram to Argo units. Not replicated.
    struct BashRam {
        uint32_t hero = 0;
        Vec2 pos, dir;   // dir is a unit vector
        float reach = 0; // metres from the hero (the target's own radius is extra)
        int damage = 0;
    };
    std::vector<BashRam> take_bashes();
    // Is this unit under a friendly shield: a Shieldwall close by (or itself) whose shield a bash has not knocked aside.
    bool shielded(const Unit& u) const;

    // Advances the world by one tick (1 / tick_hz seconds).
    void tick();

    // Events since the last call.
    std::vector<Event> take_events();

    // ---- read access -------------------------------------------------------------
    const std::map<uint32_t, Unit>& units() const { return units_; }
    const std::map<uint32_t, Hero>& heroes() const { return heroes_; }
    const std::map<uint32_t, Building>& buildings() const { return buildings_; }
    const std::map<uint32_t, Node>& nodes() const { return nodes_; }
    int kleos(Faction f) const { return kleos_[size_t(f)]; }
    bool far_behind(Faction f) const;  // so far behind that the Gods leave this side alone
    CommandResult deal_reply_for_tests(uint8_t player, bool accept) { return deal_reply(player, accept); }
    void give_standard_for_tests(uint8_t player) { players_[player].banner = Banner::Carried, players_[player].banner_id = new_id(); }
    void give_drachma_for_tests(uint8_t player, double n) { players_[player].drachma = n; }
    void add_kleos_for_tests(Faction f, int n) { add_kleos(f, n, "test"); }
    int kleos_from(Faction f, KleosFrom from) const { return kleos_from_[size_t(f)][size_t(from)]; }
    int events_won(Faction f) const { return events_won_[size_t(f)]; }
    uint8_t phase() const { return phase_; }
    Faction winner() const { return winner_; }
    float seconds_left() const { return seconds_left_; }
    uint64_t tick_count() const { return tick_count_; }
    uint32_t match_entity() const { return match_entity_; }
    // Hands out `n` consecutive entity ids for objects the server replicates itself (monsters); returns the first.
    uint32_t reserve_ids(uint32_t n) { uint32_t first = next_id_; next_id_ += n; return first; }
    // Bronze per second the Theban side earns right now.
    float bronze_income() const;
    float wood_income(uint8_t player) const;
    // Which buildings raise which units (tiered economy: field = Runner, Worker, Trader; Barracks = Shieldwall, Slinger;
    // Pit = Brute, Drummer; classic: every unit comes from a tooth field).
    UnitPrice price_of(UnitKind kind, bool athenian) const;
    int armour_level(uint8_t player) const;  // tannery gear on this city's spearmen
    int march_level(uint8_t player) const;
    bool can_make(const Building& b, UnitKind kind) const;
    static float build_time(BuildingKind kind);  // seconds of a Worker's work to raise one
    // Athenian priests' slowing fields (docs/features/athens.md): whoever is at arms with the thrower walks at the Gods'
    // lame pace inside one.
    struct SlowField {
        uint32_t id = 0;
        Vec2 pos{};
        float left = 0;
        uint8_t owner = 0;
    };
    const std::vector<SlowField>& slow_fields() const { return fields_; }
    static bool is_spearman(UnitKind k) { return k == UnitKind::Shieldwall || k == UnitKind::Hoplite; }
    static bool takes_workers(BuildingKind k) { return k == BuildingKind::Sawmill || k == BuildingKind::Farm || k == BuildingKind::Craftsman || k == BuildingKind::Forge; }
    static bool raises_units(BuildingKind k) { return k == BuildingKind::ToothField || k == BuildingKind::Barracks || k == BuildingKind::Pit || k == BuildingKind::Workshop; }
    void tick_tannery(float dt);
    CommandResult sell_pelts(uint8_t player, Faction to);
    CommandResult sell_adamant(uint8_t player, Faction to);
    int workers_on(uint32_t job, Vec2 at, float radius) const;  // Workers tasked to it and there
    int workers_at(const Node& mine) const;
    int job_room(uint32_t job) const;  // Workers a mine, Sawmill or Farm can use; 0 for anything else
    int hands_on(uint32_t job) const;  // living Workers given this job, there or walking
    // Test hook: hurts a hero as an enemy would (respawn protection and the diminishing reward apply).
    void damage_hero_for_tests(uint32_t hero_id, int amount);
    void shoot_hero_for_tests(uint32_t hero_id, uint8_t owner, int damage) {
        const Hero& h = heroes_.at(hero_id);
        launch_at_hero(h, h.pos - Vec2{6.0f, 0.0f}, 1.5f, owner, 0, damage, 0.0f, 0, false);
    }
    void place_hero_for_tests(uint32_t hero_id, Vec2 at) { heroes_.at(hero_id).pos = at; }
    // Puts a unit on the map without going through a tooth field (tests only).
    void give_goods_for_tests(uint8_t player, int n) { if (player < players_.size()) players_[player].goods = n; }
    void place_unit_for_tests(uint32_t id, Vec2 at) { units_.at(id).pos = units_.at(id).seen = at; }
    void summon_beast_for_tests(Vec2 at) { summon_beast(at); }
    void make_giant_for_tests(uint32_t id) { units_.at(id).giant = true; }
    uint32_t spawn_unit_for_tests(uint8_t owner, UnitKind kind, Vec2 at) { return spawn_unit(owner, kind, at); }
    bool hit_beast_for_tests(uint32_t id, int damage, uint8_t attacker, uint32_t by = 0) { return hit_beast(id, damage, attacker, -1, by); }
    void set_cargo_for_tests(uint32_t unit_id, int cargo) { if (auto it = units_.find(unit_id); it != units_.end()) it->second.cargo = cargo; }
    void set_grain_for_tests(uint32_t id, int n) { units_.at(id).cargo = n, units_.at(id).grain = true; }
    void give_stock_for_tests(uint32_t id, int n) { buildings_.at(id).stock = n; }
    void give_cargo_for_tests(uint32_t unit, int n) { units_.at(unit).cargo = n; }
    void add_building_for_tests(const Building& b) { buildings_[b.id] = b; }
    void give_wood_for_tests(uint8_t player, double n) { players_[player].wood = n; }
    void give_grain_to_workshop_for_tests(uint32_t id, int n) { buildings_.at(id).input = n; }
    void give_grain_to_farm_for_tests(uint32_t id, int n) { buildings_.at(id).stock = n; }
    void give_arms_for_tests(uint8_t player, int n) { if (player < players_.size()) players_[player].arms = n; }
    void give_pelts_for_tests(uint8_t player, int n) { players_[player].pelts = n; }
    void give_adamant_for_tests(uint8_t player, int n) { players_[player].adamant = n; }
    void give_kleos_for_tests(Faction f, int n) { kleos_[size_t(f)] += n; }
    void give_silver_for_tests(uint8_t player, double n) { players_[player].bronze = n; }
    void burn_unit_for_tests(uint32_t id, float seconds, uint8_t by) { if (Unit* u = find_unit(id)) u->burn = seconds, u->burn_owner = by; }
    void harm_unit_for_tests(uint32_t id, int amount) { if (Unit* u = find_unit(id)) harm_unit(*u, amount); }
    void damage_unit_for_tests(uint32_t id, int amount, uint8_t attacker) { if (Unit* u = find_unit(id)) damage_unit(*u, amount, attacker); }
    void damage_building_for_tests(uint32_t id, int amount, uint8_t attacker) { if (auto it = buildings_.find(id); it != buildings_.end()) damage_building(it->second, amount, attacker); }
    uint32_t spawn_unit(uint8_t owner, UnitKind kind, Vec2 pos);  // puts one on the map (starting people, tests)
    // Live plus queued units of a Theban player, and the cap Sow enforces.
    size_t population(uint8_t player) const;
    size_t population_cap() const;
    // A city's way out of a dead end: a first Sawmill, or a tooth field when it has neither one nor a Worker, costs nothing.
    bool free_build(uint8_t player, BuildingKind kind) const;
    // No Worker alive and no finished tooth field to train one: a tooth field then raises itself.
    bool stranded(uint8_t player) const;
    size_t population_cap(uint8_t player) const;  // with any pact's extra room
    double dt() const { return 1.0 / config_.tick_hz; }

    // ---- seasons, shrines and the shop (trade.h, game/src/trade.cpp) ----------------
    int season() const;        // 1-based
    bool in_buildup() const;
    bool unit_unlocked(uint8_t player, UnitKind kind) const;
    int upgrade_level(uint8_t player, Item item) const;
    int hero_max_hp(uint8_t player) const;
    int javelin_damage(uint8_t player) const;
    float javelin_period(uint8_t player) const;
    float javelin_range(uint8_t player) const;
    int armor_pct(uint8_t player) const;
    float regen_per_s(uint8_t player) const;
    int bash_damage(uint8_t player) const;
    float respawn_mult(uint8_t player) const;
    uint8_t spawn_danger(uint8_t owner) const;  // bit n-1: enemies are close to SpawnPlace n
    double spartan_income(uint8_t player, int base) const;  // Drachma a Spartan earns from `base`, Merchant's eye applied
    int standing_pct(uint8_t player) const;                 // discount at the merchants for what the player has spent
    int item_price(uint8_t player, const ItemInfo& item, int level) const;
    float unit_speed_mult(uint8_t player) const;
    int unit_hp_bonus(uint8_t player, UnitKind kind) const;
    float pace_of(const Unit& u) const { return walk_speed(u); }  // metres a second, for anyone who leads a throw
    bool drummed(uint32_t unit_id) const;  // inside a living drummer's aura (own side)
    float drum_strength_for_tests(uint32_t unit_id) const { return drum_strength(units_.at(unit_id)); }
    const std::map<uint32_t, Shrine>& shrines() const { return shrines_; }
    // ---- holy places (holy.cpp)
    bool favoured(uint8_t player, Favour f) const;
    void bless(uint8_t player, Favour f, float seconds);  // shrines and the riddle call this; tests may too
    int offering_cost(uint8_t player) const;               // wood, Grain or Silver by faction; 0 for the Spartan
    RiddleAnswer riddle_answer() const { return riddle_answer_; }
    const std::vector<Site>& sites() const { return sites_; }  // scenery.cpp
    std::vector<Vec2> scenery_places() const;  // old buildings, the gate and the port: reshaped ground goes round them
    void add_site_for_tests(const Site& s) { sites_.push_back(s); }
    bool in_gate(Vec2 p) const;                                // at the broken gate, where harm is cut
    void set_riddle_answer_for_tests(RiddleAnswer a) { riddle_answer_ = a; }
    bool hit_unit_for_tests(uint32_t id, int amount, uint8_t attacker) { return hurt_unit(id, amount, attacker); }
    const Shop& shop() const { return shop_; }
    // What a sale by this Spartan would move now: goods to the buyer beside him, pelts and bars to each city (Thebes,
    // Athens). The last pair is the bars each could still pay for after buying the pelts, as "Sell everything" does.
    struct SaleRoom {
        int goods = 0, pelts[2] = {}, bars[2] = {}, bars_after[2] = {};
        bool lean = false;  // the Gods' bad harvest has his earnings cut just now (not the same clock as the Thebans')
    };
    SaleRoom sale_room(uint8_t player) const;
    const Port& port() const { return port_; }
    const std::vector<TradePost>& posts() const { return posts_; }
    // ---- trade routes (game/src/routes.cpp)
    enum class PlaceKind : uint8_t { None, Post, Port, Exchange, Farm, Workshop, Sawmill, Home, Craftsman, Mine, Forge, Shrine };
    static constexpr uint32_t kForgeOrPort = 0xFFFFFFFFu;  // the far end of an Athenian Farm run
    static constexpr uint32_t kOreRun = 0xFFFFFFFEu;      // the far end of a run to a Craftsman: wherever raw ore waits
    static constexpr uint32_t kFireRun = 0xFFFFFFFDu;     // the far end of a run to a Theban forge: the sacred fire at the dock
    PlaceKind place_kind(uint8_t player, uint32_t id) const;  // what this place is to that player's Traders
    Vec2 place_pos(uint32_t id) const;
    bool place_closed(uint8_t player, uint32_t id) const;
    uint32_t place_at(uint8_t player, Vec2 at) const;  // the place an order onto this spot means; 0 for none
    uint32_t nearest_place(uint8_t player, PlaceKind kind, Vec2 from, uint32_t not_a = 0, uint32_t not_b = 0) const;
    const std::vector<Beacon>& beacons() const { return beacons_; }
    const std::vector<WorldEvent>& world_events() const { return world_events_; }
    bool slowed() const { return slow_left_ > 0 || world_event_active(WorldEventKind::Downpour); }  // nobody can hurry
    bool world_event_active(WorldEventKind k) const;
    void start_world_event(WorldEventKind k, float at_most = 1e9f);  // the timer calls this; tests and tools may too
    static constexpr uint8_t kCarryFleece = 1, kCarryBolt = 2, kCarryApple = 3;
    struct Treasure {
        uint32_t id = 0, carrier = 0;  // carrier: a hero or a unit, 0 = it lies on the ground
        uint8_t kind = 0;
        Vec2 pos;
        float since = 0;  // carried this long by the one who has it
        float held[8] = {};  // ... and by each faction, all told
    };
    const Treasure& treasure() const { return treasure_; }
    struct Gold {
        Vec2 pos;
        uint32_t id = 0;
    };
    const std::vector<Gold>& gold() const { return gold_; }
    const std::vector<WorldEventKind>& world_event_deck() const { return world_deck_; }  // this match's, once it runs
    int god_price(int cost) const { return cost * event_pct(WorldEventKind::OlympusFavor) / 100; }
    // The Labyrinth's Minotaur as a javelin target: the server tells the sim where it stands (world frame) at 20 Hz.
    struct Boss {
        Vec2 pos;
        int hp = 0;
        bool alive = true;
        float respawn = 0;
        int deaths = 0;
        int wakes = 0;  // times the Gods woke it (each makes the next Minotaur one level stronger)
        float burn = 0, burn_acc = 0, chill = 0;  // weapon effects on it
        uint8_t burn_owner = 255;
        bool stagger = false;  // a heavy blow the Labyrinth has yet to act on
        float anger = 0;       // seconds it still hunts whoever hurt it, wherever they are
        uint8_t angry_at = 255;
    };
    const Boss& boss() const { return boss_; }
    bool take_boss_stagger() { return std::exchange(boss_.stagger, false); }
    void set_boss_pos(Vec2 p) { boss_.pos = p; }
    bool hit_boss_for_tests(int damage, uint8_t attacker) { return hit_boss(damage, attacker); }
    int goods(uint8_t player) const { return player < players_.size() ? players_[player].goods : 0; }
    bool shop_open() const;
    // ---- raw adamantium (game/src/adamant.cpp)
    uint32_t craftsman() const;  // Athens' finished Craftsman, or 0
    uint32_t forge_of_thebes() const;  // a finished Theban forge, or 0
    uint32_t library_of(uint8_t player) const;  // their finished Library, or 0
    // Whether a city may give the orders its Library holds: Thebes' doctrines and Athens' price of Arms.
    bool may_order_city(uint8_t player) const { return !config_.economy.scarce || library_of(player) != 0; }
    bool ore_stop(const Unit& u, Vec2& at) const;  // where a Trader on an ore or fire run is bound just now; false: it waits
    int ore_at_mines() const;
    void dig_ore_for_tests(uint32_t node) { nodes_.at(node).ore = true; }
    void give_ore_for_tests(uint32_t unit) { units_.at(unit).ore = true; }
    // ---- the Merchants (merchants.h)
    bool has_merchants() const;
    bool has_athens() const { return athens_present(); }
    int theban_growth_halves() const { return growth_halves_; }  // Kleos from building and raising, in halves
    int manned_mines() const;                                // Theban mines with a Theban unit at them
    ArmsPolicy arms_policy() const;  // Athens' (Fair without one)
    int athens_timber(uint8_t player) const;  // wood waiting in that player's Workshops
    bool rations_wanted() const;              // by the Thebes
    float fed_left() const;                   // seconds the Theban army stays fed
    const Pact& pact() const { return pact_; }
    // Corinth's loan to a city (0 Thebes, 1 Athens).
    const Loan& loan(Faction city) const { return loans_[city == Faction::Athens ? 1 : 0]; }
    int loaded_carts(Faction city) const;     // that city's Traders on the road with something aboard
    int workshop_arm_price() const { return arms_policy() == ArmsPolicy::Dear ? config_.athens.dear_arm_price : config_.athens.arm_price; }
    // The Argo's provisions: with `consume` false, only whether the Farms hold enough; with true, take it and pay Athens.
    bool argo_provisions(bool consume);
    // What the Thebes' scouts report the hero is doing: 1 picking units off at range, 2 planting Standards, 3 raiding mines, 0 quiet.
    int threat() const;  // ... 4 the Gods cursed the harvest, 5 the Merchants are squeezing Thebes
    struct ShopPrices {
        int sparta_pct = 100, thebes_pct = 100, weapon_pct = 100;  // markup, with Market fever on the upgrades
        uint8_t withheld = 0;                                      // bits 0..2 the weapons, 3 Spartan upgrades, 4 Theban upgrades
    };
    ShopPrices shop_prices() const;
    bool blockaded() const { return merchant_.blockaded; }  // rivals hold the port: Corinth earns nothing there
    bool decreed() const;    // the Megarian Decree stands: Corinth cannot use the port
    bool smuggling() const;  // the Smugglers doctrine: Thebes pay no markup and feel no boycott
    int doctrine_of(uint8_t player) const { return player < players_.size() && players_[player].doctrine_left > 0 ? players_[player].doctrine : 0; }
    const MerchantState& merchant() const { return merchant_; }
    bool ship_at(size_t i, Vec2& out) const;  // where the i-th sailing is on the water
    int festival_price() const { return config_.merchants.festival_cost + config_.merchants.festival_step * std::min(merchant_.festivals, 4); }
    // ---- the Gods
    bool has_gods() const;
    double devotion() const;
    bool maze_lured() const { return lure_left_ > 0; }  // a misleading whisper has the Minotaur's ear
    int maze_turns() const { return maze_turns_; }  // how often the Gods have turned the Labyrinth
    float god_cooldown(Power p) const { return god_cd_[size_t(p)]; }
    struct Giant {
        uint32_t id = 0;
        Vec2 pos, goal;
        float left = 0, stomp = 0;
        bool hunt = false;
        uint32_t prey = 0;                  // hunting: the hero, unit or beast it walks after
        Faction side = Faction::None;       // ... and whose it was, so it takes another of theirs when that one falls (None: beasts)
        uint8_t act = 0;                    // Typhon (typhon.cpp): what he is gathering himself for (kTyphonStomp ..), 0 walking
        float act_left = 0;                 // seconds of that wind-up left
        float brood_in = 3.0f, rock_in = 6.0f;
        float rock_left = 0;                // a mountain in the air: seconds until it lands
        Vec2 aim;                           // where that mountain is going
        uint32_t rock_row = 0;              // the replication id of its mark
    };
    struct Whisper {
        uint32_t id = 0;
        Vec2 pos;  // where the cue is heard (a few metres from the hero, toward its subject)
        float left = 0;
    };
    // A power on its way: marked on the ground until `left` runs out, then it strikes.
    struct Omen {
        uint32_t id = 0;  // replication id
        Power power = Power::Smite;
        uint8_t caster = 0;
        Vec2 aim;         // where the caster pointed
        Vec2 pos;         // where the warning is shown (Lame foot's follows the hero)
        float left = 0, total = 0, radius = 0;  // radius 0: nowhere in particular, the sky alone
    };
    const std::vector<Omen>& omens() const { return omens_; }
    bool can_terraform(Power power, Vec2 at) const { return !plan_terraform(power, at).empty(); }  // would it change anything there?
    // Tiles the Gods have reshaped this match (game/src/terraform.cpp).
    struct TileEdit {
        int tx = 0, ty = 0;
        char code = 0;    // the terrain it is now
        uint32_t id = 0;  // replication id
    };
    const std::vector<TileEdit>& tile_edits() const { return edits_; }
    const std::vector<TileEdit>& flood_marks() const { return flood_; }  // ground the rivers are about to take
    struct Fire {
        int tx = 0, ty = 0;
        float left = 0;
        uint32_t id = 0;  // replication id
    };
    const std::vector<Fire>& fires() const { return fires_; }
    bool burning(Vec2 at) const;               // in the flames, or a step from them
    bool wintering() const;                    // Boreas is warned of or blowing
    bool warm(Vec2 at) const;                  // out of his reach
    Vec2 shelter(uint8_t owner, Vec2 from) const;  // the nearest warm spot worth walking to
    int gaze() const;   // Gorgon's eye: 0 shut (or no gaze on), 1 stirring, 2 open
    bool pigs() const;  // Circe's draught has taken hold: everyone above ground is a pig
    Vec2 quest_stop(PactTask task, int leg) const;    // the places a quest goes by
    Vec2 work_site(PactTask task) const;          // where a great work is done
    float vow_s(PactTask task) const { return task == PactTask::Sacrifice ? config_.world_events.sacrifice_vow_s : task >= PactTask::NightRaid ? config_.world_events.quest_vow_s : config_.gods.deal_vow_s; }
    bool offer_great_work(uint8_t player);        // the next one the seat has not been offered; false: it has none left
    // Ore laid bare where the Gods cleaved a pass: the first hero or soldier to reach it takes it.
    struct Lode {
        uint32_t id = 0;
        Vec2 pos;
        float left = 0;  // seconds before the rubble buries it again
    };
    const std::vector<Lode>& lodes() const { return lodes_; }
    const std::vector<Giant>& giants() const { return giants_; }
    const std::vector<Whisper>& whispers() const { return whispers_; }
    // Where the Labyrinth's unopened goals are (the server tells the sim each tick; world frame): what Guide points at.
    void set_maze_goals(std::vector<Vec2> goals) { maze_goals_ = std::move(goals); }
    // Where the Gods' Cast below drops people (deep rooms), and the Labyrinth's green exit (another way out).
    void set_maze_pits(std::vector<Vec2> pits) { maze_pits_ = std::move(pits); }
    void set_maze_exit(Vec2 at, bool open) { maze_exit_ = at, maze_exit_open_ = open; }
    struct Deal {
        uint32_t row = 0;       // replication id
        PactTerms terms;
        uint8_t target = 0;     // player index
        bool active = false;    // accepted: the task is under way
        bool from_gods = false; // the Gods offered it (else the oracle): missing it brings a curse
        float left = 0;         // offer or task time left
        float done = 0;         // of the task's goal
        uint32_t bearer = 0;    // a quest's carrier, raider or quarry (quests.cpp)
        Vec2 drop;              // where the carrier was last seen
    };
    struct Blessing {           // a completed pact: its boon lasts the match
        uint32_t row = 0;
        PactTerms terms;
        uint8_t target = 0;
        float acc = 0;          // a boon that pays by the clock: time towards the next
    };
    const std::vector<Deal>& deals() const { return deals_; }
    Vec2 deal_site(const Deal& d) const;          // where a great work or a quest is to be gone to now
    std::optional<Vec2> carried(const Deal& d) const;  // where a quest's prize is being carried
    const std::vector<Blessing>& blessings() const { return blessings_; }
    int deal_progress(const Deal& d) const;
    int boon(uint8_t player, PactBoon boon) const;  // how much of it the seat has won (PactTerms::amount, added up)
    bool blessed(uint8_t player, PactBoon b) const { return boon(player, b) > 0; }
    // A pact as it would be offered to this seat now, or nothing when it has all it can hold.
    std::optional<PactTerms> roll_pact(uint8_t player);
    // For tests and tools: put these terms to a seat, as the oracle would.
    void offer_pact(uint8_t player, const PactTerms& terms, bool from_gods = false) { push_offer(player, terms, from_gods); }
    // Something a pact may be counting was done by `player`.
    void pact_progress(uint8_t player, PactTask task, float n = 1);
    float lame_left() const { return lame_left_; }
    float harvest_left() const { return harvest_left_; }
    void add_devotion_for_tests(double amount) { add_devotion(amount); }
    float market_left() const { return market_left_; }
    float stillness_left() const { return stillness_left_; }
    float rouse_left() const { return rouse_left_; }
    int effective_speed_pct(uint32_t hero_id) const { auto it = heroes_.find(hero_id); return it == heroes_.end() ? 100 : hero_speed_pct(it->second); }
    // ---- bounty beasts, the relic and the riddle (objectives.h, game/src/objectives.cpp)
    const std::map<uint32_t, Beast>& beasts() const { return beasts_; }
    static Vec2 hydra_head_pos(const Beast& b, int head);  // where that head hangs (hydra.cpp)
    int hydra_head_hp() const { return std::max(1, beast_max_hp(kHydra) / kHydraHeads); }
    const std::vector<Projectile>& projectiles() const { return projectiles_; }
    WeaponDef weapon_on_sale(int slot) const;  // the counter's offers: new ones after each reroll
    int reroll_price() const;
    const Relic& relic() const { return relic_; }
    Faction relic_side() const;  // whose it is, carried or enshrined (None: lying free)
    int relic_master() const;                     // the seat whose boon it is now (-1: nobody's)
    // Seconds until it can first be taken.
    bool towers_guard(const Building& b, Vec2 from) const;  // a throw from there would do it no harm
    float relic_wait() const { return std::max(0.0f, std::min(config_.objectives.relic_wake_s, config_.match_seconds * 0.2f) - (config_.match_seconds - seconds_left_)); }
    bool relic_blesses(uint8_t player) const { return relic_master() == int(player); }
    // Athens with the relic: its buildings and carts cannot be harmed, so nobody who picks a target picks them.
    bool sheltered(uint8_t owner) const { return owner < players_.size() && players_[owner].faction == Faction::Athens && relic_blesses(owner); }
    bool untouchable(const Unit& u) const { return u.kind == UnitKind::Trader && sheltered(u.owner); }
    bool untouchable(const Building& b) const { return sheltered(b.owner); }
    Vec2 relic_shrine_of(uint8_t player) const;   // where that city sets it down
    CommandResult give_relic(uint8_t player, Faction to, bool present);  // the Spartan hands it on at the counter
    const std::vector<Stone>& stones() const { return stones_; }
    int riddle_next() const { return riddle_next_; }  // the stone to step on next (1..3)
    float riddle_cooldown() const { return riddle_cooldown_; }

    // Whether any entity with this id exists, and where.
    bool locate(uint32_t id, Vec2& out) const;

private:
    uint32_t new_id() { return next_id_++; }
    uint32_t match_entity_ = 0;
    Hero* hero_of(uint8_t player);
    void spawn_hero(Player& p);
    void raise_start_sawmill(uint8_t player, Vec2 start, Vec2 toward);
    // Where a fallen Spartan stands up (docs/features/respawn.md): `place` is a SpawnPlace he chose, or 0 for the safest.
    Vec2 spartan_spawn(uint8_t owner, int place) const;
    Vec2 spawn_anchor(uint8_t owner, int place) const;
    Vec2 spawn_near(Vec2 anchor, Vec2 home, float& room) const;  // clear ground by `anchor`; room = metres to a foe
    float foe_distance(Vec2 p) const;
    void tick_hero(Hero& h, float dt);
    CommandResult deal_offer(Player& gods, uint32_t id);
    CommandResult deal_reply(uint8_t player, bool accept);
    void tick_deals(float dt);
    void tick_giants(float dt);
    bool typhon_acts(Giant& gt, Vec2 quarry, bool have, float dt);  // true while a wind-up holds him still
    void tick_brood(float dt);
    CommandResult cast_whisper(bool guide);
    void complete_deal(size_t index);
    void tick_oracle(float dt);
    void push_offer(uint8_t player, const PactTerms& terms, bool from_gods);
    uint64_t pact_rng_ = 0;
    // What Corinth's trading gains are paid at: double while the relic is theirs.
    double corinth_mult() const { const int m = relic_master(); return m >= 0 && players_[size_t(m)].faction == Faction::Merchants ? config_.objectives.relic_corinth_pct / 100.0 : 1.0; }
    int sale_pay(uint8_t player, int pay) const;  // a sale of the seat's own, with any pact's bonus
    void monopoly_cut(uint8_t seller, int paid);           // Corinth's share of a city's sale, once theirs
    void sow_teeth(uint8_t player, Vec2 at);                // a foe's teeth come up a soldier of the city's
    int pact_most(uint8_t player, const TaskPrice& p) const;  // the most of a task the board allows now
    void apply_deal_wrath(const Deal& d);
    void end_deal(size_t index);
    void fire_javelin(Hero& h);
    // combat.cpp: projectiles, melee weapons and their effects
    std::vector<float> shot_fan(uint8_t player) const;
    void use_weapon(Hero& h);
    bool tick_bow(Hero& h, bool held, float dt);  // true when the weapon in hand is a bow (which it then handles)
    void launch_projectile(Hero& h, const WeaponDef& w, float yaw, int damage_pct, float speed_scale = 1.0f);
    void swing_weapon(Hero& h, const WeaponDef& w);
    void tick_projectiles(float dt);
    void tick_status(float dt);
    void apply_weapon_hit(Unit& u, const WeaponDef& w, int damage, Vec2 dir, uint8_t owner, bool flat_front_block);
    void return_shot(Projectile& p, const Hero& h);
    void arc_from(Vec2 at, uint32_t struck, int damage, uint8_t owner);
    void slake(uint8_t owner);  // a thirsting weapon's kill heals its wielder
    void strike_beast(uint32_t id, const WeaponDef& w, int damage, Vec2 dir, uint8_t owner, int head = -1);  // hit_beast plus the effect
    void strike_boss(const WeaponDef& w, int damage, uint8_t owner);  // the same for the Minotaur
    void splash(Vec2 at, float radius, int damage, const WeaponDef& w, uint8_t owner, uint32_t except, bool thrown = false);
    void cycle_weapon(Hero& h);
    WeaponDef hero_weapon(const Hero& h) const;
    void fire_javelin_dir(Hero& h, Vec2 dir, int damage_pct, const WeaponDef& w = {});
    float walk_speed(const Unit& u) const;
    int pelts_taken(const Player& seller, const Player& city) const;
    int bars_taken(const Player& seller, const Player& city, double already_spent) const;
    int goods_to_merchants(const Player& seller) const;
    int goods_to_trader(const Player& seller, const Unit& trader) const;
    const TradePost* post_in_reach(Vec2 at) const;  // the post that would buy there, if it is nearer than the dock
    float city_pace(const Unit& u) const;  // what its city adds to a unit's step: upgrades, and a spearman's sandals
    bool counter_peace(const Unit& guard, const Hero& h) const;  // a Merchant guard leaving a Spartan to trade
    float drum_strength(const Unit& u) const;  // how much of the drummers' bonus it has: 0 with none near
    void bash_hit(Hero& h);
    void plant_standard(Hero& h);
    void tick_standards(float dt);
    void tick_relic(float dt);
    void log_relic();               // a row in the debug log each time the Palladium changes hands
    int relic_logged_ = -1;         // its state and side as last logged
    void standard_pays(Building& b);
    bool foe_holds(uint8_t owner, Vec2 at, float radius, uint8_t& who) const;
    void use_portal(Hero& h);
    void init_trade();
    void tick_trader(Unit& u);
    bool on_road(const Unit& u) const;                // its route is post to post, or post to Exchange
    void pay_road(Unit& u, uint32_t here);
    void run_route(Unit& u);
    void run_ore(Unit& u);
    void tick_ore(float dt);
    CommandResult order_ore(uint8_t player_index);
    CommandResult order_fire(uint8_t player_index);
    void run_fire(Unit& u);
    void tick_fire(float dt);
    CommandResult ask_fire(uint8_t player_index);
    CommandResult sell_bar(uint8_t player_index, Faction to);
    void set_route(Unit& u, uint32_t place, bool second);
    uint32_t other_end(uint8_t player, uint32_t place) const;
    uint32_t substitute(const Unit& u, uint32_t lost, PlaceKind kind) const;
    bool trade_at(Unit& u, uint32_t place);
    int post_price(uint32_t from, Vec2 here) const;
    uint32_t hungry_forge(uint8_t player, Vec2 from) const;
    bool forge_wants(uint8_t player) const;
    void init_objectives();
    CommandResult arms_policy_command(uint8_t player, const Command& c);
    // ---- Thebes' doctrines (game/src/doctrine.cpp)
    void tick_doctrine(float dt);
    CommandResult doctrine_command(uint8_t player, const Command& c);
    CommandResult stratagem_command(uint8_t player, const Command& c);  // Athens'
    void tick_porters(Player& p, float dt);
    CommandResult hire_guard(uint8_t player_index, bool knife);
    CommandResult poach_guard(uint8_t player_index, uint32_t unit);
    int hired_alive(uint8_t player_index) const;
    CommandResult disband_command(uint8_t player, const Command& c);
    void end_doctrine(Player& p);
    float intel_[3] = {0, 0, 0};   // recent: hero damage dealt to units, Standards held (instant), mine raids
    // ---- Athens (athens.h, game/src/athens.cpp)
    void tick_athens(float dt);
    void provoke(uint8_t victim, uint8_t attacker);
    bool gods_spare(uint8_t owner) const;
    bool gods_friend(uint8_t owner) const;                // spared for friendship alone
    bool spared_town_within(Vec2 at, float reach) const;  // a building of a side that is far behind
    CommandResult offering(uint8_t player_index);
    bool land_import(Import cargo);
    int stack_timber(uint8_t owner, int n);
    void festival_sale(Player& seller, int load);
    void tick_blockade(float dt);
    void seize_kleos(float dt);
    CommandResult posture_command(uint8_t player_index, const Command& c);
    CommandResult escort_command(uint8_t player, const Command& c);
    void follow_escort(Unit& u);
    bool bring_rations(Unit& u);
    void tick_rations(float dt);
    void tick_pact(float dt);
    void pact_delivery(PactKind kind, int n);
    CommandResult pact_command(uint8_t player);
    void pact_event(uint32_t what);
    Pact pact_;
    CommandResult build_athenian(uint8_t player, const Command& c);
    bool athens_present() const;
    int city_port_sale(uint8_t player, int load, bool grain);
    int harbour_fee(int pay, Faction seller);  // what is left of a port sale after the Merchants' fee
    void athens_sale(int grain, int arms);   // trade that counts toward the Athenian Deed
    double athens_grain_progress_ = 0;  // Grain toward the next Kleos, weighted

    // ---- the Merchants (merchants.h, game/src/merchants.cpp)
    void tick_merchants(float dt);
    CommandResult send_ship(uint8_t player);
    CommandResult merchant_command(uint8_t player_index, const Command& c);
    CommandResult offer_loan(uint8_t lender, Faction to);
    CommandResult loan_reply(uint8_t player_index);        // the city takes the offer, or pays off what it owes
    void repay_from_sale(uint8_t seller, int got);         // half of each sale goes to the loan
    void caravan_struck(uint8_t city, uint8_t corinth);    // a debtor that attacks a caravan has defaulted
    void loan_default(Loan& l, uint8_t city);
    void loan_paid(Loan& l, uint8_t city, int silver);
    void tick_loans(float dt);
    Loan loans_[2];
    void merchant_sale(int paid, KleosWhy why, bool deed = true);      // the counter took `paid`: the merchants keep their cut
    int markup_pct(bool weapon, Faction buyer) const;  // the merchants' price setting for what that buyer wants (100 = list price)
    bool withheld(bool weapon, int slot, Faction buyer) const;
    MerchantState merchant_;
    // ---- the Gods (gods.h, game/src/gods.cpp)
    void tick_gods(float dt);
    CommandResult god_command(uint8_t player_index, const Command& c);
    void add_devotion(double amount);
    void gods_share(int drachma);
    void summon_beast(Vec2 at);
    int hero_speed_pct(const Hero& h) const;
    float god_cd_[24] = {};
    int maze_turns_ = 0;
    float lure_left_ = 0;
    // The parts of a curse that fall on every side (lame_left_ and harvest_left_ also serve a broken vow's lone oath-breaker).
    float slow_left_ = 0;  // Lame foot: every unit and beast
    std::vector<SlowField> fields_;
    void tick_fields(float dt);
    bool in_field(Vec2 at, uint8_t owner) const;      // of a seat at arms with `owner` (255: a beast, any field)
    bool field_thrown(Vec2 at, uint8_t owner) const;  // `owner`'s side already covers this spot
    float field_pace(Vec2 at, uint8_t owner) const;   // what a field adds to a unit's or beast's pace
    float lean_left_ = 0;  // Bad harvest: the Spartan's and the Merchants' earnings
    // (What the Gods lay on everyone passes their friends by; a broken vow's curse does not.)
    bool gods_spare_side(Faction f) const;
    float god_pace(uint8_t owner) const { return (owner < players_.size() && blessed(owner, PactBoon::Swift) ? float(config_.world_events.muster_speed_pct) / 100.0f : 1.0f) * (slow_left_ > 0 && !gods_spare(owner) ? float(config_.gods.lame_speed_pct) / 100.0f : 1.0f) * float(event_pct(WorldEventKind::Downpour)) / 100.0f * float(event_pct(WorldEventKind::WingedSandals)) / 100.0f; }
    float forge_wrath_left_ = 0;  // Athens broke a vow: theirs alone is halved
    float athens_mult(uint8_t owner) const { return (lean_left_ > 0 && !gods_spare(owner)) || forge_wrath_left_ > 0 ? float(config_.gods.harvest_income_pct) / 100.0f : 1.0f; }
    std::vector<Vec2> sea_lane_;  // the water the Merchants' ships sail: from the port's berth out to sea (empty: no water there)
    void chart_sea_lane();
    float lean_mult(uint8_t owner) const { return lean_left_ > 0 && !gods_spare(owner) ? float(config_.gods.harvest_income_pct) / 100.0f : 1.0f; }
    // A blow from the sky at `at`: everyone of every side on the surface within `radius`, beasts and buildings included.
    bool find_prey(Vec2 from, const Faction* side, uint32_t& id, Faction& whose, Vec2& pos) const;
    bool stomp_lands(Vec2 at) const;  // is anything the Giant would hurt under its foot?
    void god_blow(Vec2 at, float radius, int unit_damage, int hero_damage, int beast_damage, int building_damage, float stun_s, bool for_all = false);
    std::vector<Giant> giants_;
    // The side a Giant may be sent against now: the leader by giant_lead or more, not sent one lately. None if nobody.
    Faction giant_target() const;
    float giant_again_[size_t(Faction::Athens) + 1] = {};  // seconds before each side may be sent another
    std::vector<Whisper> whispers_;
    std::vector<Vec2> maze_goals_;
    std::vector<Deal> deals_;
    std::vector<Blessing> blessings_;
    float oracle_wait_[8] = {};
    float deal_cd_ = 0;
    float lame_left_ = 0, harvest_left_ = 0, market_left_ = 0, stillness_left_ = 0, rouse_left_ = 0;
    std::vector<Omen> omens_;
    std::vector<TileEdit> edits_;
    std::vector<Lode> lodes_;
    void tick_lodes(float dt);
    // The ground does not change gently: whoever stands within `reach` of the tile is hurt and dazed.
    void heave(Vec2 at, float reach, int unit_damage, int hero_damage, float stun_s);
    std::vector<TileEdit> plan_terraform(Power power, Vec2 aim, std::vector<Vec2> also = {}) const;  // also: who must not be walled in
    void terraform(Power power, Vec2 aim, std::vector<Vec2> also = {});
    void settle_ground();
    // ---- disasters (game/src/disasters.cpp)
    std::vector<TileEdit> plan_flood();
    void trim_flood(std::vector<TileEdit>& plan) const;
    void flood();
    std::vector<Fire> fires_;
    std::vector<TileEdit> flood_;  // where the rivers are about to run
    size_t flooded_tiles_ = 0;
    bool flood_done_ = false;
    void tick_revel(WorldEvent& e, float dt);
    void share_out(int of);      // larder_: each side may lose one in `of` of its people
    struct Return {              // one of Corinth's who cheated death, on the way back
        uint8_t owner = 0;
        UnitKind kind = UnitKind::Guard;
        float left = 0;
    };
    std::vector<Return> returns_;
    void cheat_death(const Unit& u);
    void tick_returns(float dt);
    void plan_walls();           // Athens' Long Walls go up at once
    void raise_ground(std::vector<TileEdit>& plan);
    void change_tile(const TileEdit& e);  // one tile, for good, and told to the clients
    void tick_fire(WorldEvent& e, float dt);
    bool kindle(int tx, int ty);
    void tick_winter(WorldEvent& e, float dt);
    float fire_spread_in_ = 0, fire_spark_in_ = 0, scorch_in_ = 0, cold_in_ = 0;
    void raise_dead();
    void bury(Vec2 at);          // remember where someone fell
    std::vector<Vec2> graves_;   // the latest `dead_max` of them
    void tick_circe(WorldEvent& e, float dt);
    void call_feast();
    void end_circe();
    void tick_feast(float dt);
    void tick_pig(Unit& u, float dt);
    // ---- the nations' turns and great works (game/src/great_works.cpp)
    void nation_turn();
    void tick_great_works(float dt);
    void finish_great_work(const Deal& d);
    bool quest_open(uint8_t player, PactTask task) const;
    void begin_quest(Deal& d);
    void end_quest(const Deal& d);
    void tick_quest(Deal& d);
    void tick_quest_boons(float dt);
    void quarry_down(uint32_t beast, uint8_t attacker);
    void hunter_heal(uint8_t player);
    void refund(const Unit& u);
    float reach_of(const Unit& u) const;
    std::vector<uint8_t> turn_order_;  // the seats, in the order their turns come round
    size_t turns_taken_ = 0;
    float nation_turn_at_ = 0;         // on the world events' clock; 0: none pending
    uint32_t works_offered_[8] = {};    // per seat: a bit for each great work it has been offered
    std::vector<int> larder_;  // per seat: how many more of its people the feeding monsters may finish off
    void tick_omens(float dt);
    void strike(const Omen& o);
    Omen make_omen(Power power, uint8_t caster, Vec2 aim);
    void tick_objectives(float dt);
    void riddle_reset();
    // `by` is the unit that struck; without one it was `attacker`'s hero.
    bool hit_beast(uint32_t id, int damage, uint8_t attacker, int head = -1, uint32_t by = 0);
    // The one a hurt beast is after, if it can still be got at: at most one of the two is set.
    void beast_foe(const Beast& b, Hero*& hero, Unit*& unit);
    void pay_spartan(uint8_t player, int drachma, int kleos, KleosWhy why, KleosFrom from = KleosFrom::Deeds);
    void event_won(struct WorldEvent& e, Faction side);  // counts an event once for each side it paid
    void tick_plague(struct WorldEvent& e, float dt);
    void tick_gold(WorldEvent& e, float dt);
    void tick_hind(float dt);
    void start_prize(WorldEvent& e);
    void tick_bull(float dt);
    void tick_treasure(WorldEvent& e, float dt);
    void prize_taken(const Beast& b, uint8_t attacker);
    void loose_swarm(Faction breaker);
    void end_strife();
    Treasure treasure_;
    struct Strife {
        uint8_t player = 0;
        Faction toward = Faction::None;
        Stance was = Stance::Neutral;
    };
    std::vector<Strife> strife_;
    float strife_left_ = 0;
    std::vector<Gold> gold_;  // Midas' heaps lying about
    float gold_in_ = 0;
    void tick_truce(struct WorldEvent& e);
    void end_truce();
    void break_oath(uint8_t victim, uint8_t attacker);
    int sale_pct() const;          // what a sale at the port or a post pays just now, in percent
    float plague_in_ = 0;
    uint16_t oath_broken_ = 0;     // factions that broke the truce under way
    void tick_trade(float dt);
    void tick_beacons(float dt);

public:
    bool all_fires_lit() const;
    bool all_standards_up() const;
    Claim standard_claim(const Building& b) const;
    CommandResult order_standard(uint8_t player, bool present);
    void light_beacon_for_tests(size_t i) { beacons_.at(i).lit = true; }

private:
    void tick_theban_goals(float dt);
    CommandResult trade_command(uint8_t player, const Command& c);
    CommandResult loot_shop(uint8_t player);  // the shop's till, for whoever is standing there (the Spartan's Loot, the Spartan's Loot)
    void tick_units(float dt);
    // The ground under a position: the surface, or the Labyrinth for positions down there (below.cpp).
    bool open_at(Vec2 p) const;
    Vec2 nearest_open(Vec2 p) const;
    Vec2 slide(Vec2 pos, Vec2 delta, float radius) const;
    Vec2 push_clear(Vec2 p, float radius) const;
    float sight(Vec2 from, Vec2 dir, float range) const;
    std::vector<Vec2> path_between(Vec2 from, Vec2 to, float radius = 0.55f) const;
    bool take_path_turn(const Unit& u);  // may this unit have its route worked out now (kPathsPerTick)
    int path_turns_ = 0;                 // how many more may this tick
    int cast_below(Vec2 at);
    bool tick_below(Unit& u, float dt);
    std::vector<Vec2> maze_pits_;
    void choose_way_home();
    void tick_prizes();
    Vec2 way_home_{};
    Vec2 maze_exit_{};
    bool maze_exit_open_ = false;
    uint32_t casts_ = 0;
    void tick_unit(Unit& u, float dt);
    void mind_spot(Unit& u);
    void form_march(uint8_t player_index, const std::vector<uint32_t>& ids);
    void set_march_paces();
    float stride(const Unit& u) const;   // how fast it walks right now, on its own
    float marched(const Unit& u) const;  // ... and held to its group's pace
    void give_up_spot(Unit& u);
    bool comes_to_help(const Unit& u, const Beast& b) const;
    float leash_of(const Unit& u) const;
    bool within_leash(const Unit& u, Vec2 at, float radius, float slack) const;
    bool target_spot(uint32_t id, Vec2& at, float& radius) const;
    void tick_buildings(float dt);
    void tick_economy(float dt);
    std::vector<uint32_t> surplus_workers(uint8_t player, const std::vector<uint32_t>& ordered, Vec2 at) const;
    float work_reach(const Building& b) const;       // how close a Worker must be to count as working it
    uint32_t job_at(uint8_t player, Vec2 at) const;  // what an order onto this spot puts a Worker to; 0 for nothing
    bool job_spot(const Unit& u, Vec2& pos, float& reach) const;  // false once there is no such job any more
    void work(Unit& u);
    void builders_done(const Building& done);  // the building just finished: who works it, who moves on
    void next_job(Unit& u);  // the building it was raising is done
    void tick_mines(float dt);
    void tick_match(float dt);
    void damage_unit(Unit& u, int amount, uint8_t attacker_player);
    void harm_unit(Unit& u, int amount, bool spare = false);  // damage from events and the gods (disasters.cpp)
    void damage_building(Building& b, int amount, uint8_t attacker_player);
    void damage_hero(Hero& h, int amount, int kleos_pct = 100, bool armored = true, uint8_t attacker = 255);
    // An enemy's shot in flight, aimed at where the hero is now (`lead` seconds of his movement ahead).
    bool tick_rush(Unit& u, float dt);             // true while winding up or rushing (nothing else happens to it)
    void maybe_rush(Unit& u, const Hero& h);
    bool tick_beast_rush(Beast& b, const Hero* prey, float dt);  // as tick_rush, for a beast hunting the Spartan
    int beast_max_hp(uint8_t kind) const;
    void wake_hydra();
    void tick_hydra_heads(Beast& b, float dt);
    void tick_hydra_attacks(Beast& b, const Hero* prey, const Unit* meat, float dt);  // each head on its own
    static int hydra_head_near(const Beast& b, Vec2 to);                        // the living head nearest a fighter
    static int hydra_head_toward(const Beast& b, Vec2 from, Vec2 dir);          // ... the one a blow is aimed at
    static int hydra_head_on_line(const Beast& b, const Projectile& p, float ground);  // ... the one a throw is flying at
    void grow_hydra(Beast& b);                                                        // all five heads, whole
    void spit_fire(Vec2 from, float from_height, Vec2 at, float at_z);
    void sear_hydra(Beast& b);
    bool hydra_come_ = false;
    bool beast_dodges(Beast& b, const Projectile& p);       // start one, if this kind can from here
    bool tick_monster_move(Beast& b, const Hero* prey, const Unit* meat, float dt);  // a chimera's fire, a manticore's tail; true: it stands to do it
    void roll_rock(Beast& b, float dt);
    void fly_quills(Beast& b, float dt);
    bool tick_spartos(Beast& b, const Hero* prey, const Unit* meat, float dt);  // the leaping chop
    void tick_pile(Beast& b, float dt);                                          // lying as bones, until bashed or risen
    void scatter_bones(Beast& b, uint8_t by);
    void snatch(Beast& b, const Hero& h);  // the cyclops's boulder on its way
    bool tick_flier(Beast& b, const Hero* prey, const Unit* meat, float dt);  // a harpy's or griffin's swoop
    void launch_at_hero(const Hero& h, Vec2 from, float from_height, uint8_t owner, uint8_t code, int damage, float lead, int kleos_pct, bool armored);
    static bool shield_faces(const Hero& h, Vec2 travel);  // is the raised shield between him and something moving along `travel`?
    void add_kleos(Faction f, int amount, KleosWhy why, KleosFrom from = KleosFrom::Deeds);
    // Silver that counts toward Corinth's Deed; the Kleos follow once it adds up (tick_merchants).
    void corinth_carry(double silver, KleosWhy why);
    Faction faction_of(uint8_t player) const { return player < players_.size() ? players_[player].faction : Faction::None; }
    void emit(Event e) { events_.push_back(e); }
    Vec2 flank_point(const Unit& u, Vec2 prey) const;
    void keep_clear(Unit& u, float dt);
    Vec2 wall_point(const Unit& u, Vec2 prey) const;
    void follow_path(Unit& u, float speed, float dt);
    bool city_sees(uint8_t owner, Vec2 at) const;
    bool find_target(const Unit& u, float range, uint32_t& out, bool anywhere = false) const;  // anywhere: whatever its spot
    void separate_units();
    Unit* find_unit(uint32_t id);

    std::shared_ptr<GameMap> map_;  // the sim's own copy: buildings block it, and the Gods can reshape it
    std::shared_ptr<const GameMap> maze_;
    bool use_hades(Hero& h);
    void add_shade(const Unit& u);
    void tick_hades(float dt);
    std::vector<Shade> shades_;
    Vec2 hades_mouth_{};
    uint32_t hades_ids_ = 0;
    int shades_taken_ = 0;  // for spacing where the next one stands
    void refresh_blocks();
    Vec2 roam_target(Beast& b, float dt);
    bool roams_free(const Beast& b) const;           // no home: starts, wanders and returns anywhere in the wilds
    // A walkable spot out of the towns and away from the starts. Appearing there must be unseen; else it is a next leg.
    Vec2 wild_spot(uint32_t salt, Vec2 otherwise, bool appearing = true) const;
    bool settled(Vec2 p) const;  // within a town's noise: beasts keep out and leave its units alone
    void bite_unit(const Beast& b, Unit& u, int damage);
    std::vector<MazePortal> portals_;
    SimConfig config_;
    std::vector<Player> players_;
    std::map<uint32_t, Unit> units_;
    std::map<uint32_t, Hero> heroes_;
    std::map<uint32_t, Building> buildings_;
    std::map<uint32_t, Node> nodes_;
    std::map<uint32_t, Shrine> shrines_;
    std::map<uint32_t, Beast> beasts_;
    Relic relic_;
    std::vector<Stone> stones_;
    RiddleAnswer riddle_answer_ = RiddleAnswer::Hoard;
    void tick_favours(float dt);
    bool make_offering(Unit& u, uint32_t shrine);
    void fire_spoils(uint8_t player, uint32_t beacon, Vec2 at);
    bool fire_wards(const Unit& u) const;
    std::vector<Site> sites_;
    std::vector<Vec2> gates_;
    void init_scenery();
    void found(const Site& s, uint8_t player, int got);
    void tick_scenery(float dt);
    bool at_site(const Site& s, Vec2 p) const;
    bool visit_village(Site& s, uint8_t player);
    bool delve_mouth(Site& s, uint8_t player);          // false when a Spartan is below
    bool take_tripod(Site& s, uint8_t player);
    void collect_debt(const Unit& u, uint8_t spartan);
    bool search_ruin(Site& s, uint8_t player);
    void look_out(Site& s, uint8_t player);
    void tick_riddle(float dt);
    void answer_riddle(uint8_t player, const Stone& last);
    void pay_spartan_riddle(uint8_t player, int drachma, int kleos, KleosWhy why);
    int riddle_next_ = 1;
    float riddle_time_ = 0, riddle_cooldown_ = 0;
    Shop shop_;
    Port port_;
    std::vector<TradePost> posts_;
    std::vector<Beacon> beacons_;
    int growth_halves_ = 0;
    int best_units_[11] = {}, best_buildings_[14] = {};  // the most of each kind Thebes have had at once
    bool growth_started_ = false;                       // what a city starts with pays nothing
    int start_units_[11] = {};                           // ...and so takes nothing back when disbanded
    float mine_kleos_ = 0;  // seconds banked toward the mines' next Kleos, summed over manned mines
    std::vector<WorldEvent> world_events_;
    float next_world_event_ = 0;
    uint64_t world_rng_ = 0;
    uint64_t tower_rng_ = 0;  // which bolts are aimed off
    uint64_t ore_rng_ = 0;
    float ore_work_ = 0, ore_next_ = 0;  // Theban Worker-seconds since the last ore, and how many the next one takes
    uint32_t world_event_count_ = 0;
    std::vector<WorldEventKind> world_deck_;
    size_t world_next_ = 0;
    bool world_drawn_ = false;
    float world_clock_ = 0;
    int event_pct(WorldEventKind k) const;
    float world_event_length(WorldEventKind k) const;
    int world_event_count() const;
    float world_event_slot() const;
    void draw_world_events();
    void schedule_world_event();
    void mark_tremor();
    float world_rand();
    void tick_world_events(float dt);
    Boss boss_;
    bool hit_boss(int damage, uint8_t attacker);
    void tick_boss(float dt);
    std::vector<Event> events_;
    std::vector<BashRam> bashes_;
    std::vector<Projectile> projectiles_;
    uint32_t next_projectile_ = 1;
    int kleos_[9] = {};
    std::vector<KleosRow> kleos_log_;
    int kleos_from_[9][kKleosSources] = {};  // where each side's Kleos came from, for the result screen
    int events_won_[9] = {};
    uint32_t next_id_ = 1;
    uint8_t phase_ = kPhaseWaiting;
    Faction winner_ = Faction::None;
    float seconds_left_ = 0;
    uint64_t tick_count_ = 0;
    uint32_t spawn_counter_ = 0;
};

}  // namespace gorgo::game
