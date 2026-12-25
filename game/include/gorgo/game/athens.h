// Athens: the second RTS seat (docs/features/athens.md). Where Thebes win by sowing a horde out of Bronze and wood, Athens
// win by producing: Farms grow Grain (workers tend them), Traders haul it, Workshops turn Grain into Arms, Arms raise
// Hoplites, and the surplus feeds the other seats. Thebes pay Athens for Grain (at the farm) and for Arms (at the workshop;
// an Arm replaces the wood of a Barracks or Pit troop); the port pays for Grain; the Spartan raids all of it.
// Athens' Deed is trade: reach the Kleos goal first. Every number is a guess for a playtest to move.
#pragma once

namespace gorgo::game {

struct AthensConfig {
    double start_bronze = 160.0;
    float base_bronze = 0.8f;          // per second, a trickle (Thebes' mines give far more; Athens live off trade)
    int agora_cost = 90, farm_cost = 100, workshop_cost = 160;
    int library_silver = 100;   // the Library, where the price of Arms is set (needed in the scarce economy)
    int max_farms = 5, max_workshops = 2, max_agoras = 3;
    float tend_radius = 7.0f;          // workers this close to a Farm tend it
    int workers_per_farm = 3;
    float grain_s = 14.0f;             // seconds per Grain at one worker; more workers are faster
    int farm_cap = 12;
    int workshop_grain_cap = 8;        // Grain a Workshop holds, waiting to be worked
    int grain_per_arm = 2;
    float arm_s = 7.0f;                // seconds to make one Arm
    int arms_cap = 10;
    float reach = 7.0f;                // a Trader this close can load, unload and sell
    float farm_search_m = 800.0f;      // how far a Trader walks for Grain or timber: anywhere on the map
    int port_load = 4;                 // Grain an Athenian Trader waits for before making the long walk to the port
    // Theban timber: an Athenian Trader fetches it from a Sawmill; a Workshop that has it gets two Arms from a batch.
    int timber_price = 12;             // what Athens pay Thebes per wood
    int timber_load = 3;               // wood one Trader carries, and one Arm's batch uses one
    int timber_reserve = 4;            // Thebes never sell below this
    int timber_wanted = 6;             // a Theban delivery stacks a Workshop no higher than this
    int timber_silver_kept = 1;        // ...and never takes Athens' last Silver
    // Rations: a Theban Trader can bring Athenian Grain home instead of to the port. A fed army heals.
    float ration_s_per_grain = 12.0f;
    float ration_cap_s = 120.0f;
    int ration_heal = 2;               // health a second for every Theban unit while fed
    float guard_reach = 9.0f;          // unless an Athenian fighter is this close to it
    int farm_price = 5;                // Bronze a Thebes Trader pays per Grain at an Athenian Farm (Athens keeps it)
    int arm_price = 22;                // Bronze a Theban pays per Arm at a Workshop
    int theban_arms_cap = 6;           // Arms a Theban can hold
    // Athens' say over Thebes (ArmsPolicy): a dearer price, or none at all. Thebes then buy at the Exchange instead.
    int dear_arm_price = 33;
    int smuggled_arm_price = 44;       // at the Exchange, only while Athens refuses; the Merchants take the money
    float arms_policy_cooldown_s = 20.0f;
    int grain_per_kleos = 2;           // Grain sold at the port or to Thebes, per Kleos
    int arm_kleos = 1;                 // Kleos for each Arm sold to Thebes
    float grain_weight = 1.0f;         // each Grain sold counts for this many toward the next Kleos
    int port_bonus_pct = 25;           // Athenian ships get this much more at the port
    int argo_grain = 2;                // the Argo draws this much Grain per turn from Athenian Farms ...
    int argo_bonus_ap = 3;             // ... for this many extra action points per unit
    int argo_price = 5;                // Bronze the Argo's charter pays Athens per Grain drawn
    int harbour_fee_pct = 15;          // the Merchants' cut of any city's sale at the port (only when they are seated)
    // The offering at Delphi (docs/features/offering.md): late Silver for Kleos, paid with the other city's goods.
    int offering_silver = 80;
    int offering_arms = 4;             // Thebes: Athenian Arms
    int offering_timber = 3;           // Athens: Theban timber stacked at a Workshop
    int offering_kleos = 10;
    float offering_rest_s = 120.0f;
};

}  // namespace gorgo::game

namespace gorgo::game {

// Athens' stratagems (docs/features/library.md), taken at their Library: Command::Type::Trade with building = one of these.
// They follow the doctrines' numbers (1 to 5), share their one-at-a-time rule, length and rest, and every number is a guess.
inline constexpr uint32_t kMegarianDecree = 6;  // the port is shut to Corinth, and Athens' sales there pay no fee
inline constexpr uint32_t kPublicPorters = 7;   // Grain carries itself from the Farms to the Workshops or to market
inline constexpr uint32_t kArmsConvoy = 8;      // at once: Arms from the Workshops to Thebes, up to one doctrine's worth
struct StratagemConfig {
    int decree_silver = 90, porters_silver = 60;
    float porter_s = 2.0f;             // a Farm's Grain leaves one at a time, this often
};

enum class ArmsPolicy : uint8_t { Fair = 0, Dear = 1 };
inline constexpr uint32_t kArmsPolicyAct = 11;  // Command::Type::Trade from Athens: building = this + ArmsPolicy
inline constexpr uint32_t kRationsAct = 23;     // ... : this = sell Athenian Grain at the port, this + 1 = bring it home to eat

// Corinth's loans (docs/features/loans.md). Corinth earn far more than the cities do, so they can lend; a city takes the
// offer or lets it lapse. Every number is a guess.
struct LoanConfig {
    int silver = 10;           // lent, out of Corinth's own purse
    int owed = 13;             // to be paid back
    float first_s = 120.0f;    // no loans in the first two minutes
    float offer_s = 40.0f;     // an offer lapses
    float run_s = 240.0f;      // to pay it back
    float rest_s = 60.0f;      // between a loan (or a lapsed offer) and the next
    int penalty_pct = 50;      // added to what is still owed on a default
    int kleos = 3;             // to Corinth, for a loan paid back
};
enum class LoanState : uint8_t { None = 0, Offered = 1, Running = 2, Defaulted = 3 };
struct Loan {
    LoanState state = LoanState::None;
    int owed = 0;
    float left = 0;            // of the offer, the term or the rest
    int collected = 0;         // in default: how many of the debtor's people the Spartan has been paid for
};
// Event::Type::Loan, field a.
enum LoanStep : uint32_t { kLoanOffered = 1, kLoanTaken = 2, kLoanPaid = 3, kLoanDefaulted = 4 };
inline constexpr int kCollectorDrachma = 3, kCollectorMost = 5;  // the Spartan's fee for each of a defaulted city's people
inline constexpr uint32_t kLoanAct = 37;  // Command::Type::Trade from a city: take the loan on offer, or pay off the debt

// Pacts (docs/features/pacts.md): a delivery one city owes the other in a set time, signed by both.
struct PactConfig {
    float first_s = 90.0f, rest_s = 60.0f, offer_s = 45.0f, run_s = 180.0f;
    int arms_need = 3;      // Arms Thebes fetch from a Workshop
    int timber_need = 6;    // wood Athenian Traders buy at a Sawmill
    int grain_need = 6;     // Grain Theban Traders buy at Athenian Farms
    int kleos = 4;          // to each city when it is met
    int forfeit = 60;       // Bronze the city that held it up pays the other
    int streak_kleos = 3;   // each pact met in a row makes the next worth this much more to both ...
    int streak_max = 3;     // ... up to this many times; an offer that lapses or a pact missed starts again from nothing
};
enum class PactKind : uint8_t { Arms = 0, Timber = 1, Grain = 2 };
enum class PactState : uint8_t { Resting = 0, Offered = 1, Running = 2 };
struct Pact {
    PactState state = PactState::Resting;
    PactKind kind = PactKind::Arms, next = PactKind::Arms;
    bool thebes_signed = false, athens_signed = false;
    int need = 0, done = 0;
    int streak = 0;         // pacts met in a row, at most PactConfig::streak_max
    float left = 90.0f;     // seconds until the state changes
};
inline constexpr uint32_t kForgeAct = 27;       // ... : this = Grain feeds the Workshop first, this + 1 = it all goes to market (the port)
inline constexpr uint32_t kOfferingAct = 34;    // Command::Type::Trade from either city: make an offering at Delphi
inline constexpr uint32_t kHireGuardAct = 33;   // Command::Type::Trade from either city: hire one of the Merchants' blades (target.x = 1: a cutthroat) (docs/features/hired-guards.md)
inline constexpr uint32_t kPoachAct = 35;       // ...: pay one of the Merchants' own blades to change sides (target.x = its unit id)
inline constexpr uint32_t kAskFireAct = 36;    // Command::Type::Trade from Thebes: ask Corinth for the sacred fire (again takes it back)
inline constexpr uint32_t kPactAct = 31;  // Command::Type::Trade from either city: sign the pact on offer
// Event::Type::Pact, field b.
inline constexpr uint32_t kPactOffered = 1, kPactSigned = 2, kPactMet = 3, kPactThebesPaid = 4, kPactAthensPaid = 5, kPactLapsed = 6;

// Thebes' counter doctrines (docs/features/doctrines.md): Thebes read the Spartan's habits (the Intel line) and spend Arms,
// bought from Athens, on a 60 s answer to the threat. Every number is a guess.
struct DoctrineConfig {
    int arms_cost = 2;
    float duration_s = 60.0f;
    float cooldown_s = 25.0f;          // after one ends
    int phalanx_taken_pct = 65;        // Phalanx: damage the hero deals to Theban units, in percent
    int sapper_standard_pct = 220;     // Sappers: damage Theban units deal to Standards, in percent
    int hounds_speed_pct = 130;        // Hounds: Theban unit speed, in percent
    int cry_breaks_units = 3;          // a war cry catching this many units breaks a Phalanx, Sappers or Hounds
    float intel_window_s = 45.0f;      // the Intel memory fades over about this long
    float ranged_threshold = 90.0f;    // hero damage to units within the window that reads as "picking us off"
    float raid_threshold = 0.9f;       // mine raids within the window
};

}  // namespace gorgo::game
