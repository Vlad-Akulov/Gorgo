// The Labyrinth layer: the fair seasonal maze (world/labyrinth) as a second tile map heroes can enter on purpose,
// and the Minotaur that hunts them in it. See docs/labyrinth.md, "Entering the Labyrinth".
//
// Geometry: the maze is a 41x41 cell grid of 4 m cells, built exactly like the kit (docs/labyrinth.md): 1 m wall posts
// on the 4 m lattice, 3 m clear passages. The tile map is 1 m tiles, 165 x 165: cell (x, y) is the 3 x 3 floor tiles
// 4x+1..4x+3, 4y+1..4y+3, an open passage is the 3 tiles of the lattice line between two cells, everything else is wall.
// The map is the kit's frame shifted by half a metre (so tiles line up), so a cell centre is at (4x+2.5, 4y+2.5) m, and
// the Minotaur's own frame (centimetres, origin at the NW corner of cell 0) is the map's minus 0.5 m.
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <vector>

#include "fair_labyrinth.h"
#include "nav.h"
#include "rooms.h"

#include "gorgo/game/map.h"
#include "gorgo/game/schema.h"
#include "gorgo/game/sim.h"

namespace gorgo::game {

inline constexpr uint16_t kMinotaurMonsterId = 0xFFF0;  // MonsterState::id of the Labyrinth's Minotaur
inline constexpr uint8_t kMonsterKindMinotaur = 3;      // MonsterState::kind

struct MazeCell { int x = 0, y = 0; };

// Local (unshifted) map position of a cell's centre, metres.
inline Vec2 maze_to_world_pos(Vec2 local) { return {local.x + kMazeWorldX, local.y}; }
inline Vec2 maze_cell_centre(int cx, int cy) { return {4.0f * float(cx) + 2.5f, 4.0f * float(cy) + 2.5f}; }

// Where the entrances stand on the surface when the server is not told: out on the flanks, away from the chokepoint (
// the map's middle), `n` of them, in maze_entrances() order. Server and client bridge both use it, so both agree.
std::vector<Vec2> default_maze_gates(const GameMap& map, size_t n);

// The tile map of a layout. Never null for a valid layout.
std::shared_ptr<const GameMap> build_maze_map(const labyrinth::fair::Layout& layout, bool with_hades = false);
// The Labyrinth is built anew for each visit. Which building this is travels as a number, 0..15; this is the seed its
// rooms, hallways and contents come from (the match's own for the first). The corner shafts, and so the gates, never change.
inline constexpr uint8_t kMazeBuilds = 16;
uint64_t maze_seed(uint64_t match_seed, uint8_t build);
// The room-and-hallway layout (world/labyrinth/rooms.h) for a match with these hallways open. Server and client both.
labyrinth::fair::Layout maze_layout(uint64_t match_seed, uint32_t season, const labyrinth::rooms::Links& links, uint8_t build = 0);
// The open hallways and the building's number as they travel in their objective row (schema.h kObjShift).
void links_to_row(const labyrinth::rooms::Links& links, NodeState& row, uint8_t build = 0);
labyrinth::rooms::Links links_from_row(const NodeState& row);
uint8_t build_from_row(const NodeState& row);
// What each of the 49 rooms is, dealt from the match seed and season: the server fills them, the clients dress them.
enum class RoomKind : uint8_t {
    Chamber, Door, Vault, Den, Shrine, Treasure,
    Flooded, Garden, Ossuary, BullHall, Starlit, Lamps,  // quiet rooms: only their looks differ
    Trap,                                                // spikes under the floor, on a beat
    King,                                                // the king's gold: take it and the Minotaur hunts you
    Sown,                                                // dragon's teeth in the earth: wake them, wave by wave
    Blood,                                               // Ares' altar: give health for silver, up to three times
    Race,                                                // Hermes' stones: touch each lit one before it goes dark
};
struct RoomPlan {
    std::array<RoomKind, size_t(labyrinth::rooms::kRoomCount)> kind{};
    std::vector<int> vaults, dens, shrines, hoards, traps, kings, sown, altars, races;  // room indices, in the order the server numbers them
    uint64_t rng = 0;                                // the deal's state afterwards, for the server's later draws
};
RoomPlan maze_room_plan(uint64_t match_seed, uint32_t season, uint8_t build = 0);
// The entrance cells in a fixed order: gate N, gate S, then each open shaft (NW, NE, SE, SW).
std::vector<MazeCell> maze_entrances(const labyrinth::fair::Layout& layout);

class MazeHost {
public:
    MazeHost(uint64_t match_seed, uint32_t season, bool with_hades = false);

    // A new Labyrinth: other rooms, hallways and contents, a Minotaur as strong as before at its post. What stays: the
    // gates, which shard vaults have been taken, who has been paid for the chamber, and the way out's rest.
    void regenerate();
    uint8_t build_number() const { return build_; }
    const labyrinth::fair::Layout& layout() const { return layout_; }
    std::shared_ptr<const GameMap> map() const { return map_; }
    // World-frame (shifted) position of every entrance, in maze_entrances() order.
    std::vector<Vec2> entrance_positions() const;

    struct Body {
        uint32_t id = 0;
        Vec2 pos;          // world frame (shifted by kMazeWorldX)
        bool loud = false; // fighting or throwing
        bool can_bleed = true;  // has health enough to give Ares some and live
        bool angered = false;   // hurt the Minotaur a moment ago: it knows where they are
    };
    // A Thread shard vault: one in a dead end of each quarter of the maze, deep (far from the entrances). The first hero
    // within kVaultReachM takes it. Deterministic from the match seed and season, so the clients need nothing but the row.
    struct Vault {
        Vec2 pos;         // world frame (shifted)
        bool taken = false;
    };
    static constexpr float kVaultReachM = 2.4f;
    const std::vector<Vault>& vaults() const { return vaults_; }
    Vec2 heart_pos() const;          // centre of the chamber, world frame
    bool heart_claimed() const { return !rewarded_.empty(); }
    struct Outcome {
        std::vector<std::pair<uint32_t, size_t>> looted;  // (hero, vault index) taken this step
        std::vector<uint32_t> caught;   // heroes the Minotaur reached this step
        std::vector<uint32_t> reached;  // heroes that stepped into the chamber for the first time
        std::vector<uint32_t> escaped;  // heroes that found the way out (the prize): the server takes them to the surface
        bool shifted = false;           // hallways moved: map() is a new one
        std::vector<uint32_t> blessed;  // heroes a shrine room healed
        std::vector<std::pair<uint32_t, size_t>> hoards;  // (hero, hoard index) emptied
        bool sealed = false;            // a den shut its hallways on a hero this step
        int roused = -1;                // the den whose beast rises now, the doors shut behind the hero
        int dozed = -1;                 // the den whose doors opened on a beast nobody slew: it lies down again
        std::vector<uint32_t> mended;   // heroes a garden room's herbs gave a point of health
        std::vector<uint32_t> spiked;   // heroes standing on a trap when it struck
        uint32_t gilded = 0;            // took the king's gold this step
        uint32_t woke = 0;              // woke the sown field this step (its wave is sown_waves())
        std::vector<std::pair<uint32_t, int>> reaped;  // (hero, wave 0..2) who outlived a wave: the doors are open again
        bool slept = false;             // a wave ended unbeaten: its bones lie down again
        uint32_t bled = 0;              // gave blood at Ares' altar (which gift it was is blood_given())
        uint32_t raced = 0;             // touched the last stone in time
    };
    // The king's gold: stand by it for kKingTicks and it is yours. Only the way out pays for it (and pays more for
    // everything else carried); a gate leaves it behind. From then on the Minotaur knows where you are.
    static constexpr float kKingReachM = 2.0f;
    static constexpr int kKingTicks = 20 * 2;
    bool gilded(uint32_t hero) const { return gilded_.count(hero) != 0; }
    bool king_taken() const { return king_taken_; }
    Vec2 king_pos() const;
    int king_hold_pct() const { return king_hold_ * 100 / kKingTicks; }
    // The sown field: stand in its middle for kSowTicks and the doors shut while the dead rise, one more each wave. Doors
    // open between waves, so every wave is a fresh choice. A wave not beaten in kWaveTicks pays nothing.
    static constexpr int kWaves = 3;
    static constexpr float kSowReachM = 2.5f;
    static constexpr int kSowTicks = 30, kWaveTicks = 20 * 60;
    Vec2 sown_pos() const;
    int sown_waves() const { return waves_done_; }  // waves beaten on this visit
    bool wave_up() const { return sealed_ >= 0 && sealed_den_ == kByBones; }
    int sow_hold_pct() const { return sow_hold_ * 100 / kSowTicks; }
    void set_sown_alive(int alive) { sown_alive_ = alive; }
    // Ares' altar: stand on it for kBloodTicks and it takes blood (kBloodPct of full health) for silver to carry. Each
    // gift is worth more than the last; step off between them, so every one is chosen. Never takes the last of anyone.
    static constexpr int kGifts = 3, kBloodPct = 30, kBloodTicks = 30;
    static constexpr float kBloodReachM = 2.0f;
    Vec2 blood_pos() const;
    int blood_given() const { return gifts_; }
    int blood_hold_pct() const { return blood_hold_ * 100 / kBloodTicks; }
    bool blood_refused() const { return blood_weak_; }  // someone stands there with too little left to give
    // Hermes' race: stand in the middle for kRaceStartTicks and stones light one at a time among the other eight. Each
    // must be touched before it goes dark; the time allowed grows with the walk there. Step off the middle to try again.
    static constexpr int kStones = 8, kRaceStartTicks = 20, kStoneBaseTicks = 22, kStoneStepTicks = 8;
    static constexpr float kStoneReachM = 1.3f, kStoneGapM = 4.0f;
    Vec2 race_pos() const;
    Vec2 stone_pos(int stone) const;  // 0..8 row by row, 4 the middle
    int race_stone() const { return stone_; }       // the lit one, -1 when no race is on
    int race_touched() const { return touched_; }
    bool race_won() const { return race_won_; }
    // Idle: how far the start is held. Running: how much of the lit stone's time is left.
    int race_pct() const {
        return stone_ >= 0 ? stone_left_ * 100 / std::max(1, stone_time_) : race_hold_ * 100 / kRaceStartTicks;
    }
    // A den stands empty until a hero is well inside: then its beast rises and every hallway into the room shuts. They
    // open when the beast dies (the den stays empty for the rest of the visit), the hero does, or after kSealTicks (the
    // beast lies down again). Either way it lets the next one pass for kDenRestTicks.
    static constexpr int kSealTicks = 20 * 90, kDenRestTicks = 20 * 90;
    // One quiet room is worth finding: resting in a garden heals.
    static constexpr float kGardenReachM = 5.0f;
    static constexpr int kMendTicks = 10;
    static constexpr float kSealInsideM = 4.0f;  // this far inside, so a closing wall is never on top of the hero
    void set_den_beast(size_t den, bool alive, Vec2 pos);
    int sealed_room() const { return sealed_; }
    // The Gods turn it (Power::Turn): a hero well inside a room is shut in for kTurnTicks, otherwise the hallways move at
    // once, all but those right beside a hero. True when the walls changed.
    static constexpr int kTurnTicks = 20 * 10;
    // The climax: walk into the Minotaur's hall while it stands there and the doors shut on you both, until one of you
    // falls or kChamberTicks pass. Then the hall lets heroes pass for kDenRestTicks.
    static constexpr int kChamberTicks = 20 * 20;
    static constexpr float kChamberInsideM = 7.0f;
    void set_minotaur_alive(bool alive) { beast_alive_ = alive; }  // dead: the rest of the Labyrinth carries on
    // Weapon effects on the Minotaur (Sim::Boss).
    void chill_minotaur(bool chilled) { minotaur_->set_chilled(chilled); }
    void stagger_minotaur() { minotaur_->stagger(12); }  // 0.6 s at 20 Hz, as for a beast
    bool turn(const std::vector<Body>& heroes);
    // A hero in the room next to the Minotaur's, with no hallway between them, is no safer for it: he paws and bellows
    // for kRamTicks, then smashes a way through and charges down it. The hole stays for the rest of the visit.
    static constexpr int kRamTicks = 40, kRamRestTicks = 20 * 12;
    static constexpr int kScentTicks = 20 * 10;  // patrolling this long with someone below, he smells them out
    const labyrinth::rooms::Links& broken() const { return broken_; }
    // Deeds done on this visit (a den beast slain, a hoard or vault emptied): the way out pays for each.
    int deeds(uint32_t hero) const { const auto it = deeds_.find(hero); return it == deeds_.end() ? 0 : it->second; }
    void forget(uint32_t hero) { deeds_.erase(hero), prizes_.erase(hero), gilded_.erase(hero); }  // it died or left
    static constexpr float kExitReachM = 3.0f;
    // A trap room's spikes strike everyone on the middle of its floor once a beat; the floor glows for the last part of
    // the beat before. Its rim, where the hallways open, is always safe. (The client draws from the same numbers.)
    static constexpr int kTraps = 4, kTrapBeat = 100, kTrapWarn = 30;  // Minotaur ticks: 5 s, the last 1.5 s glowing
    static constexpr float kTrapHalfM = 3.5f;
    std::vector<Vec2> traps() const;
    // The first two trap rooms have spikes, which strike the whole plate at phase 0. The others breathe fire, one half of
    // the plate at a time: the west at phase 0, the east half a beat later.
    static constexpr size_t kFireFrom = 2;
    int trap_phase(size_t i) const { return int((beat_ + i * 25) % kTrapBeat); }  // 0 = the strike
    // What each visit pays is drawn when the hero walks in: the way out's prize (0..kPrizes-1) and, when nobody else
    // is below, what every hoard holds (they are filled again).
    static constexpr int kPrizes = 4;
    int prize(uint32_t hero) const { const auto it = prizes_.find(hero); return it == prizes_.end() ? 0 : it->second; }
    int latest_prize() const { return latest_prize_; }
    int hoard_kind(size_t i) const { return i < hoard_kinds_.size() ? hoard_kinds_[i] : 0; }
    static constexpr float kShiftKeepM = 28.0f;  // hallways this near a hero never change
    static constexpr float kStirKeepM = 8.0f;    // ... but emptying a hoard moves all except the ones at its room
    static constexpr int kExitRestTicks = 20 * 180;  // the prize includes adamantium: not too often
    // Some rooms hold something: dens (a beast), shrines (stand by the altar to be healed) and treasure rooms. The rest are quiet.
    static constexpr int kDens = 6, kShrines = 3, kHoards = 5;
    static constexpr float kShrineReachM = 3.0f, kHoardReachM = 2.4f;
    static constexpr int kShrineTicks = 20 * 3, kShrineRestTicks = 20 * 60;
    struct Altar { Vec2 pos; int rest = 0; std::map<uint32_t, int> standing; };
    std::vector<Vec2> dens() const;
    const std::vector<Altar>& shrines() const { return shrines_; }
    const std::vector<Vault>& hoards() const { return hoards_; }
    const labyrinth::rooms::Links& links() const { return links_; }
    Vec2 exit_pos() const;           // the middle of the exit's room, world frame
    bool exit_resting() const { return exit_rest_ > 0; }
    // One Minotaur tick (20 Hz).
    Outcome step(const std::vector<Body>& heroes);
    // Units cast down here use the rooms too: the hoard one stands at is emptied (-1: none), a rested shrine mends it,
    // and a fresh fall fills the hoards again when no hero is below to have them.
    int raid(Vec2 at);
    bool drink(Vec2 at);
    void refill();

    const labyrinth::MinotaurState& minotaur() const { return minotaur_->state(); }
    unsigned level() const { return minotaur_->level(); }
    // The Minotaur as the monster entity clients draw (world frame, centimetres).
    MonsterState monster_state() const;
    // A new Minotaur (after a kill), `deaths` levels stronger.
    void respawn(int deaths);
    // Escalate it by `levels` (the Gods woke it).
    void enrage(int levels);
    // Whether a world position is inside the 5x5 goal chamber.
    bool in_chamber(Vec2 world) const;

private:
    bool hades_ = false;  // the trial layer is stamped beside the maze (hades.h)
    uint8_t build_ = 0;
    std::array<bool, 4> shafts_{};
    void furnish();  // the rooms' contents for this building
    // Redraws the hallways that no hero can see.
    void shift(const std::vector<Body>& heroes, float keep_m);
    void move_exit();
    void apply(const labyrinth::rooms::Links& links);
    void aim_ram(const std::vector<Body>& heroes);
    labyrinth::rooms::Links broken_;  // hallways he has smashed open on this visit
    int ram_link_ = -1, ram_rest_ = 0, quiet_ = 0;
    bool step_seal(const std::vector<Body>& heroes, Outcome& out);  // true when the walls changed
    struct Den { bool alive = false, slain = false; Vec2 pos; int rest = 0; };
    std::array<Den, size_t(kDens)> den_state_{};
    RoomPlan plan_;
    std::map<uint32_t, int> resting_;  // ticks a hero has spent in a garden
    std::set<uint32_t> gilded_;
    bool king_taken_ = false;
    void step_altar(const std::vector<Body>& heroes, Outcome& out);
    void step_race(const std::vector<Body>& heroes, Outcome& out);
    int steps_to_stone(int from, int to) const;  // cells walked, round the room's short walls
    void light_stone(int from);
    int gifts_ = 0, blood_hold_ = 0;
    bool blood_wait_ = false, blood_weak_ = false;
    int stone_ = -1, stone_left_ = 0, stone_time_ = 0, touched_ = 0, race_hold_ = 0;
    uint32_t racer_ = 0;
    bool race_won_ = false, race_wait_ = false;
    int king_hold_ = 0, sow_hold_ = 0, waves_done_ = 0, sown_alive_ = 0;
    int sealed_ = -1, seal_left_ = 0;  // the shut room, or -1
    static constexpr int kByGods = -1, kByChamber = -2, kByBones = -3;
    int sealed_den_ = kByGods;         // the den that shut it, or one of the above
    int chamber_rest_ = 0;
    bool beast_alive_ = true;
    bool shut(int room, int den, int ticks, const std::vector<Body>& heroes, float inside_m = kSealInsideM, float doorway_m = 16.0f);
    labyrinth::rooms::Links before_seal_;
    std::map<uint32_t, int> deeds_, prizes_;
    int latest_prize_ = 0;
    std::array<int, size_t(kHoards)> hoard_kinds_{};
    uint32_t beat_ = 0;
    std::vector<int> den_rooms_, feature_rooms_;
    std::vector<Altar> shrines_;
    std::vector<Vault> hoards_;
    labyrinth::rooms::Links links_;
    std::map<uint32_t, int> in_room_;  // the room each hero was last nearest to
    std::vector<int> vault_rooms_;
    int exit_room_ = 0, exit_rest_ = 0;
    uint64_t rng_ = 0;
    labyrinth::fair::Layout layout_;
    labyrinth::NavGraph graph_;
    std::shared_ptr<const GameMap> map_;
    std::unique_ptr<labyrinth::Minotaur> minotaur_;
    std::set<uint32_t> rewarded_;
    std::vector<Vault> vaults_;
    uint64_t match_seed_ = 0;
    uint32_t layout_season_ = 0;
    uint32_t respawns_ = 0;
};

}  // namespace gorgo::game
