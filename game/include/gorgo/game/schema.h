// What the server replicates: the entity types and the layout of their state.
//
// All positions are signed 32 bit centimetres from the map's top-left corner,
// so there is no floating point to disagree about between machines. Angles are
// whole turns divided into 256 (heading) or 65536 (yaw) steps.
//
// Entity names for the asset stream (docs/prototype.md):
//   Unit kind 1 theban_runner, 2 theban_shieldwall, 3 theban_brute, 4 theban_sower (worker)
//   Building kind 1 lambda_standard, 2 tooth_field
//   Hero: spartan_hero.   Node: bronze_mine.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>

#include "gorgo/net/replication.h"

namespace gorgo::game {

enum class Faction : uint8_t { None = 0, Sparta = 1, Thebes = 2, Argo = 3, Gods = 4, Merchants = 5, Spectator = 6, Athens = 8 };  // Argo: the pocket's turn-based player, no sim player (docs/pocket.md). Athens: the second RTS seat; its units and buildings carry Faction::Thebes on the wire, the owner tells them apart
const char* to_string(Faction f);

// Replication entity types.
inline constexpr uint8_t kTypeUnit = 1;
inline constexpr uint8_t kTypeHero = 2;
inline constexpr uint8_t kTypeBuilding = 3;
inline constexpr uint8_t kTypeNode = 4;
inline constexpr uint8_t kTypePlayer = 5;  // private: only its owner receives it
inline constexpr uint8_t kTypeMatch = 6;   // public score and clock
inline constexpr uint8_t kTypeAttackFx = 8; // a monster's special attack in flight or just landed, see AttackFxState
inline constexpr uint8_t kTypeShrine = 9;  // a neutral objective, NodeState layout: progress = capture percent, reserved[0] = cooldown seconds left (cap 255)
inline constexpr uint8_t kTypeShop = 10;   // the neutral trading post, NodeState layout: owner = 1 when open, progress = season (cap 255), reserved = the till (u16 little endian, cap 65535)
inline constexpr uint8_t kTypePort = 13;      // the neutral port, NodeState layout: x_cm, y_cm
inline constexpr uint8_t kTypeGodFx = 12;     // the Gods' lingering effects, NodeState layout: x_cm = lame foot cs left, y_cm = bad harvest cs left, owner = market fever s left (cap 255), progress = stillness s left (cap 100)
inline constexpr uint8_t kTypeObjective = 11; // bounty beast / relic / riddle stone, NodeState layout: owner = ObjectiveKind, progress and reserved by kind (see game_server.cpp publish)
inline constexpr uint8_t kObjBeast = 1, kObjRelic = 2, kObjStone = 3, kObjPost = 4;  // post: progress = stock percent, reserved[0] = stock
inline constexpr uint8_t kObjOmen = 13;  // a god power on its way: progress = warning left percent, reserved[0] = Power id, reserved[1] = radius in metres (0 = the sky alone)
inline constexpr uint8_t kObjTile = 14;  // a tile the Gods reshaped: x, y = its middle, reserved[0] = its terrain legend character now
inline constexpr uint8_t kObjExit = 15;  // Labyrinth: the way out with a prize (reserved[0] = 1 while it rests after someone took it)
// Which Labyrinth hallways are open, as bits: x_cm = 0..31, y_cm = 32..63, progress = 64..71, reserved = 72..87. Not a place.
inline constexpr uint8_t kObjShift = 16;
// What the Exchange's prices are multiplied by just now (the Merchants' markup and Market fever), so a shop can show what
// will be charged: x = percent for Spartan upgrades | Theban upgrades << 16, y = percent for weapons | boycott bits << 16
// (bits 0..2 the weapons, 3 Spartan upgrades, 4 Theban upgrades). Not a place; the bridge folds it into "shop".
inline constexpr uint8_t kObjPrices = 20;
inline constexpr uint8_t kObjShip = 21;  // a merchant ship at sea, where it can be seen (and struck)
inline constexpr uint8_t kObjShade = 22, kObjThrone = 23, kObjHadesMouth = 24;  // Hades: a dead soldier (reserved[0] = its city's faction, reserved[1] = unit kind, progress = 1 while it follows), the throne, a way down/up
inline constexpr uint8_t kObjStar = 26;  // the Argo's star (the middle of its pocket): progress = turns held, reserved[0] = the Faction it sails for
inline constexpr uint8_t kObjTrap = 25;  // Labyrinth: a trap room's middle, progress = where its beat stands (0 = the strike), reserved[0] = 1 for fire
// A Hydra's head: x, y = where it hangs, or where its blow or fire is going while it winds up and strikes;
// progress = its health percent (0 = cut off), reserved[0] = which of the five (8 = burnt shut), reserved[1] = 1 winding up, 2 just struck.
inline constexpr uint8_t kObjHydraHead = 27;
// The Spartan's Standards: reserved[0] = 1 planted, else Banner (2 waiting at the dock, 3 carried, 4 fallen),
// reserved[1] = the seat (a planted one: bits 0-3, and what it holds in bits 4-5, sim.h Claim), progress = percent taken.
inline constexpr uint8_t kObjBanner = 33;
// The port under blockade, or being taken: progress = percent taken, reserved[0] = the blockader's Faction, reserved[1] = 1 once it bites.
inline constexpr uint8_t kObjBlockade = 41;
// An old building (scenery.cpp): reserved[0] = SiteKind, reserved[1] = seconds of rest left, halved (0 = ready),
// progress = the player watching from a tower, plus one (0 = none).
inline constexpr uint8_t kObjScenery = 34;
inline constexpr uint8_t kObjFlood = 28;  // ground a river is about to take: x, y = the tile's middle, progress = warning left percent
inline constexpr uint8_t kObjWork = 29;  // the site of a great work under way: progress = percent done, reserved[0] = PactTask, reserved[1] = the seat
inline constexpr uint8_t kWorkBearer = 0x80;  // on kObjWork's seat: this row is where a quest's prize is being carried
inline constexpr uint8_t kWorkDropped = 0x40;  // ... this row is a torch lying where its runner fell
inline constexpr uint8_t kObjFire = 30;  // a tile the wildfire has alight
// Labyrinth: the king's gold (progress = how long he has stood for it, percent; reserved[0] = 1 once taken, 2 while a hero
// below carries it) and the sown field (progress likewise; reserved[0] = waves beaten, reserved[1] = 1 while one is up).
inline constexpr uint8_t kObjKing = 31, kObjSown = 32;
// Ares' altar: progress = how long he has stood on it, percent; reserved[0] = gifts given, reserved[1] = 1 while whoever
// stands there is too weak to give. Hermes' race: reserved[0] = 0 idle (progress = the start held), 1..9 the lit stone
// plus one (progress = its time left), 10 won; reserved[1] = stones touched.
inline constexpr uint8_t kObjBlood = 35, kObjRace = 36;
inline constexpr uint8_t kObjLode = 19;  // ore laid bare in a cleaved pass
inline constexpr uint8_t kObjAltar = 17, kObjHoard = 18;  // Labyrinth rooms: a shrine (reserved[0] = 1 while it rests), a treasure (1 once taken)
inline constexpr uint8_t kObjWorldEvent = 12;  // a world event: progress = time left percent, reserved[0] = WorldEventKind, reserved[1] = seconds left (cap 255), x, y = where
// Typhon, the Gods' Giant (reserved[0] = kTyphonStomp.. what he is winding up, reserved[1] = percent of it done), and a
// Labyrinth cue heard at x, y
inline constexpr uint8_t kObjGiant = 10, kObjWhisper = 11;
inline constexpr uint8_t kObjGold = 38;  // a heap of Midas' gold lying on the ground
inline constexpr uint8_t kObjTreasure = 39;  // a treasure to carry: reserved[0] = 1 fleece, 2 thunderbolt, 3 apple; reserved[1] = 1 while carried
inline constexpr uint8_t kObjRelicDrop = 40;  // where the Palladium's bearer has to take it, while a soldier carries it: reserved[1] = the Faction carrying
// The one way up out of the Labyrinth: progress = what became of the last prizes (1 brought home, 2 lost), reserved[0] =
// Kleos a Spartan carries from below and has not got home (cap 255). Always there, for everyone.
inline constexpr uint8_t kObjWayHome = 43;
inline constexpr uint8_t kObjCamp = 44;  // the Spartan's camp, only while there is something to bring to it
inline constexpr uint8_t kObjTyphonRock = 37;  // where a mountain he throws will stand: progress = percent of the way, reserved[0] = 1 once in the air
inline constexpr uint8_t kTyphonStomp = 1, kTyphonBrood = 2, kTyphonRock = 3;
inline constexpr uint8_t kObjDeal = 9;  // a pact: x = the seat's player index (metres), y = pact id, progress = time left percent, reserved[0] = 0 offered / 1 under way / 2 done (+4: the Gods offered it), reserved[1] = how much of the task is done
inline constexpr uint8_t kObjVault = 7, kObjHeart = 8;  // Labyrinth: a Thread shard vault (reserved[0] = 1 once taken), the chamber prize (reserved[0] = 1 once claimed)
inline constexpr uint8_t kObjSlowField = 42;  // an Athenian priest's slowing field: progress = time left percent, reserved[0] = radius in metres, reserved[1] = the seat
inline constexpr uint8_t kObjBeacon = 6;  // beacon (6): progress = percent lit, reserved[0] = 1 lit, reserved[1] = douse percent
inline constexpr uint8_t kTypeMonster = 7; // a roaming neutral monster (world/wander), see monsters.h

enum class UnitKind : uint8_t { Runner = 1, Shieldwall = 2, Brute = 3, Worker = 4, Slinger = 5, Drummer = 6, Trader = 7, Guard = 8, Hoplite = 9, Ballista = 10, Cutthroat = 11, Priest = 12 };
// The Merchants' hired blades: Guard is the mercenary, Cutthroat the knife.
inline bool is_hired(UnitKind k) { return k == UnitKind::Guard || k == UnitKind::Cutthroat; }
// Everyone but the two who work for their living: who holds ground, carries the relic and can be sent to fight.
inline bool is_fighter(UnitKind k) { return k != UnitKind::Worker && k != UnitKind::Trader; }
enum class BuildingKind : uint8_t { Standard = 1, ToothField = 2, Tower = 3, Sawmill = 4, Barracks = 5, Pit = 6, Farm = 7, Workshop = 8, Tannery = 9, Craftsman = 10, Forge = 11, Library = 12, House = 13 };  // Farm and Workshop are Athens': BuildingState.queued = queue length (low nibble) | stock (high nibble: grain on a Farm, arms in a Workshop, raw ore at a Craftsman, whose progress is the refining)

inline constexpr size_t kUnitStateSize = 16;
inline constexpr size_t kHeroStateSize = 32;
inline constexpr size_t kBuildingStateSize = 16;
inline constexpr size_t kNodeStateSize = 12;
inline constexpr size_t kPlayerStateSize = 33;
inline constexpr size_t kMatchStateSize = 81;
// MatchState::relations: one row per faction, in this order. Two bits per faction of the same list (0 neutral,
// 1 friendly, 2 enemy) and kRelationPresent when that faction is in the match.
inline constexpr int kRelationRows = 5;
inline constexpr Faction kRelationFactions[kRelationRows] = {Faction::Sparta, Faction::Thebes, Faction::Athens, Faction::Merchants, Faction::Gods};
inline constexpr uint16_t kRelationPresent = 0x8000;
inline constexpr int relation_row(Faction f) {
    for (int i = 0; i < kRelationRows; ++i)
        if (kRelationFactions[i] == f) return i;
    return -1;
}
inline constexpr size_t kMonsterStateSize = 16;
inline constexpr size_t kAttackFxSize = 16;

// Flag bits shared by units, heroes and buildings.
inline constexpr uint8_t kFlagHurt = 0x01;      // took damage very recently (flash)
inline constexpr uint8_t kFlagAttacking = 0x02; // mid attack
inline constexpr uint8_t kFlagMoving = 0x04;
inline constexpr uint8_t kFlagDead = 0x08;      // hero waiting to respawn
inline constexpr uint8_t kFlagStrike = 0x08;    // a unit about to land its next blow (heroes use the bit for kFlagDead)
inline constexpr float kStrikeLead = 0.3f;      // seconds ahead of the blow, so the swing lands with it
inline constexpr uint8_t kFlagAirborne = 0x10;  // hero off the ground
inline constexpr uint8_t kFlagChilled = 0x10;   // a unit slowed by a chilling weapon
inline constexpr uint8_t kFlagBurning = 0x20;   // a unit on fire
inline constexpr uint8_t kFlagLoaded = 0x40;    // trader carrying goods
inline constexpr uint8_t kFlagWindup = 0x80;    // a unit gathering itself to leap or charge
// Heroes only (the same bit as a building's below): the bash button was down on the last input applied. The bash starts on
// the press, so the bridge's replay must know whether it has already seen one.
inline constexpr uint8_t kFlagBashHeld = 0x20;
inline constexpr uint8_t kFlagFreezing = 0x40;  // a hero out in Boreas' cold
inline constexpr uint8_t kFlagBuilding = 0x20;  // tooth field still being raised (progress = percent built)

// UnitState::order on the wire, beyond Unit::Order: standing, but a Worker with a job or a Trader with a route.
inline constexpr uint8_t kOrderBusy = 4;
inline constexpr uint8_t kOrderOre = 0x10;  // set over a unit's order: it carries raw adamantium, which every client draws
inline constexpr uint8_t kOrderBar = 0x20;  // ... a finished bar
inline constexpr uint8_t kOrderFire = 0x40; // ... the sacred fire
inline constexpr uint8_t kOrderGiant = 0x08;  // one of Corinth's Cyclopes
inline constexpr uint8_t kOrderStone = 0x80;  // turned to stone by the Gorgon
inline constexpr uint8_t kUnitSickBit = 0x80;  // over UnitState::faction: it has Apollo's plague (flags and order are full)
inline constexpr int kUnitPostureShift = 4;  // ... and its Unit::Posture, two bits
inline constexpr uint8_t kUnitShadeBit = 0x40;  // ... and it is a shade: a soldier Dragon's Teeth brought up
inline constexpr uint8_t kWireHind = 13;  // the beast kind sent for Artemis' golden deer
inline constexpr uint8_t kWireJar = 14, kWireBull = 15;  // ... for Pandora's jar and Ares' bronze bull
inline constexpr uint8_t kWireShade = 11;       // the beast kind sent for one of the restless dead (objectives.h kShade)
inline constexpr uint8_t kHeroSickBit = 0x02;  // in HeroState::reserved, beside the bash held

struct UnitState {
    int32_t x_cm = 0, y_cm = 0;
    uint16_t hp = 0;
    uint8_t heading = 0;
    uint8_t kind = 0;
    uint8_t faction = 0;
    uint8_t flags = 0;
    uint8_t order = 0;  // 0 idle, 1 move, 2 attack-move, 3 attacking, kOrderBusy
    uint8_t owner = 0;  // player index
    void pack(std::span<uint8_t> out) const;
    static std::optional<UnitState> unpack(std::span<const uint8_t> in);
};

struct HeroState {
    int32_t x_cm = 0, y_cm = 0;
    int16_t z_cm = 0;
    uint16_t yaw = 0;
    int16_t pitch = 0;
    uint16_t hp = 0;
    uint8_t rage = 0;
    uint8_t flags = 0;
    uint8_t cooldown = 0;  // javelin cooldown, 0 (ready) to 255 (just fired)
    uint8_t owner = 0;
    int16_t vx_cms = 0, vy_cms = 0;
    // For the owner's client-side prediction (see game_client.h): the input the
    // server last applied to this hero, and the movement state that is not
    // visible in the fields above.
    uint16_t input_seq = 0;  // low 16 bits of HeroInput::seq of the last input applied
    int16_t vz_cms = 0;      // vertical speed, cm/s
    uint8_t dash_ms = 0;     // time left in a bash dash, milliseconds
    uint8_t bash_cd_cs = 0;  // bash cooldown left, centiseconds (0..250)
    uint8_t slow_pct = 0;  // movement slow in percent (0 = none), e.g. inside an Argo turn; the predictor applies it too
    uint8_t reserved = 0;  // flags for the HUD (kHeroSickBit)
    void pack(std::span<uint8_t> out) const;
    static std::optional<HeroState> unpack(std::span<const uint8_t> in);
};

struct BuildingState {
    int32_t x_cm = 0, y_cm = 0;
    uint16_t hp = 0;
    uint8_t kind = 0;
    uint8_t faction = 0;
    uint8_t progress = 0;  // tooth field: percent of the unit being sown; standard: unused
    uint8_t flags = 0;
    uint8_t owner = 0;
    uint8_t queued = 0;    // tooth field: units waiting to be sown
    void pack(std::span<uint8_t> out) const;
    static std::optional<BuildingState> unpack(std::span<const uint8_t> in);
};

struct NodeState {
    int32_t x_cm = 0, y_cm = 0;
    uint8_t owner = 0;     // a Faction value: who is harvesting it (0 = nobody)
    uint8_t progress = 0;  // percent toward the next change of owner
    uint8_t reserved[2] = {};
    void pack(std::span<uint8_t> out) const;
    static std::optional<NodeState> unpack(std::span<const uint8_t> in);
};

struct PlayerState {
    uint32_t bronze = 0;
    uint16_t kleos = 0;
    uint8_t faction = 0;
    uint8_t seat = 0;
    uint8_t hero_alive = 0;
    uint8_t respawn_ds = 0;  // tenths of a second until respawn
    uint8_t standards = 0;   // Standards currently held
    uint8_t reserved[5] = {};
    uint8_t goods = 0;       // a Spartan's carried goods (monster materials)
    uint8_t pelts = 0;       // a Spartan: pelts carried. A city: waiting pelts (low nibble, capped 15) | tannery gear (high nibble)
    uint8_t adamant = 0;     // adamantium bars held
    uint8_t city_gear = 0;   // a Spartan: what his buyers already have, gear (low nibble Thebes, high nibble Athens)
    uint8_t city_pelts = 0;  // ...and pelts still waiting for their Tanneries (same layout)
    // A Spartan's weapons: bits 0-14 = effect of each bought kind (3 bits each, Bow first, 0 = not owned), bits 15-17 =
    // the kind in hand (0 javelin), bits 18-21 = while fallen, which spawn places have enemies close, bits 24-31 = what the next reroll of the shop costs, in tens of Drachma.
    uint32_t armory = 0;
    // A Spartan: how many the buyer beside him would take now, in the order of Sim::SaleRoom (the trading screen).
    uint8_t takes[8] = {};
    void pack(std::span<uint8_t> out) const;
    static std::optional<PlayerState> unpack(std::span<const uint8_t> in);
};

// What a side's Kleos came from: fights and deeds, what it holds (mines, buildings, Standards), trade, pacts, world events.
enum class KleosFrom : uint8_t { Deeds, Holdings, Trade, Pacts, Events };
inline constexpr size_t kKleosSources = 5;

struct MatchState {
    uint16_t sparta_kleos = 0;
    uint16_t thebes_kleos = 0;
    uint16_t seconds_left = 0;
    uint8_t phase = 0;   // 0 waiting, 1 running, 2 over
    uint8_t winner = 0;  // a Faction value, 0 if none
    uint16_t kleos_goal = 0;
    uint16_t athens_kleos = 0;     // the other two who can win: everyone sees their scores too
    uint16_t merchant_kleos = 0;
    uint8_t reserved[8] = {};  // Arms policy, doctrine in force, Theban growth Kleos (halves), Theban mines held,
                               // pact (bits 0-1 state, bit 2 kind, bit 3 Thebes signed, bit 4 Athens signed), pact done, pact seconds left,
                               // loaded carts on the road (low half Theban, high half Athenian)
    uint16_t relations[kRelationRows] = {};
    // Filled once the match is over, for the result screen: Sparta, Thebes, Athens, the Merchants.
    uint16_t from[4][kKleosSources] = {};  // Kleos by KleosFrom: a side's row adds up to its score
    uint8_t events_won[4] = {};
    // Bits 4 and 5: Thebes will not sell timber to Athens, to Corinth.
    // Corinth's loans, Thebes then Athens: the LoanState in bits 0-1 and 2-3, what is owed, and seconds left of the offer or term.
    uint8_t loan_state = 0;
    uint8_t loan_owed[2] = {};
    uint8_t loan_left[2] = {};
    void pack(std::span<uint8_t> out) const;
    static std::optional<MatchState> unpack(std::span<const uint8_t> in);
};

// A roaming monster: world/wander PackedState in the sim's centimetre frame, minus the tick (the snapshot
// carries it). `id` is the monster's agent id (1 + its index in the map's monsters[]).
inline constexpr uint8_t kMonsterMoving = 1, kMonsterSwing = 2;

struct MonsterState {
    int32_t x_cm = 0, y_cm = 0;
    uint16_t heading = 0;  // 65536 == a full turn, 0 = +x, turning toward +y (wander.h)
    uint16_t id = 0;
    uint8_t mode = 0;      // wander.h Mode: 0 patrol, 1 chase, 2 return
    uint8_t flags = 0;     // bit0 moving, bit1 swinging (attack wind-up under way)
    uint8_t kind = 0;      // 0 routed, 1 lair, 2 anchored zone, 3 the Labyrinth's Minotaur (shifted frame, maze_host.h; mode is nav.h Mode)
    uint8_t reserved = 0;
    void pack(std::span<uint8_t> out) const;
    static std::optional<MonsterState> unpack(std::span<const uint8_t> in);
};

// A monster's special attack, for the client to draw (the damage itself is applied on the server). Short-lived:
// a projectile lives until it hits or runs out of range, the others half a second.
enum class FxShape : uint8_t { Projectile = 0, Cone = 1, Ring = 2, Streak = 3 };
struct AttackFxState {
    int32_t x_cm = 0, y_cm = 0;  // projectile: where it is now; cone/streak: the apex; ring: the centre
    uint16_t heading = 0;        // direction of travel / of the cone / of the streak (65536 == a turn)
    uint16_t owner = 0;          // agent id of the monster that made it
    uint16_t size_cm = 0;        // cone: length; ring: radius; streak: length; projectile: speed in cm/s
    uint8_t shape = 0;           // FxShape
    uint8_t age = 0;             // 20 Hz ticks since it appeared (saturates at 255)
    void pack(std::span<uint8_t> out) const;
    static std::optional<AttackFxState> unpack(std::span<const uint8_t> in);
};

inline constexpr uint8_t kPhaseWaiting = 0, kPhaseRunning = 1, kPhaseOver = 2;

// The schema both ends must use.
gorgo::net::Schema make_schema();

// Conversions.
inline int32_t to_cm(float meters) { return int32_t(meters * 100.0f + (meters >= 0 ? 0.5f : -0.5f)); }
inline float from_cm(int32_t cm) { return float(cm) * 0.01f; }

}  // namespace gorgo::game
