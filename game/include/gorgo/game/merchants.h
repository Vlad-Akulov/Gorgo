// The Corinthian merchants: a fourth seat that runs the shop (docs/prototype.md, "The Merchants").
//
// They own the counter. They set the markup on three groups of goods (Spartan upgrades, Theban upgrades, the match's three
// weapons), can withhold any group (a boycott costs them sales but starves a side), keep a cut of everything paid over the
// counter, send cargo ships to the neutral port for a profit, and hire guards that blunt a Spartan loot. Their Deed is
// profit: every `silver_per_kleos` earned (cuts and ship profits) is one Kleos, and reaching the goal first wins.
// Every number is a guess for the playtest to move.
#pragma once

#include <cstdint>
#include <vector>

namespace gorgo::game {

struct MerchantConfig {
    float start_silver = 150.0f;
    int cut_pct = 40;               // of every price paid at the counter
    int min_markup_pct = 50, max_markup_pct = 200;
    int ship_cost = 80;
    int ship_pay = 110;             // paid on return: profit is the difference
    int ship_hold = 8;              // a trading ship takes this many of the warehouse's goods with it ...
    int ship_good_pay = 10;         // ... and brings this home for each: the same goods Theban Traders would buy at your price
    int ship_share = 2;             // ... and this much more for each good brought to the port while it was out,
    int ship_share_max = 40;        //     up to this (the cities' trade and their own caravans': docs/features/charters.md)
    // The most one trading ship can earn over its cost, Palladium and all: full holds and a doubled price piled up to
    // several times an ordinary sailing late in a match.
    int ship_profit_max = 90;
    float ship_s = 60.0f;
    int max_ships = 2;
    int guard_cost = 18;            // a mercenary for the counter: cheap, so Corinth can raise a horde of poor fighters
    int cutthroat_cost = 10;
    // Mercenaries and cutthroats together. Silver is meant to be the only limit: this is the ceiling that keeps a
    // snapshot within one datagram to the client (under 60000 bytes), far past what a match can pay for.
    int max_guards = 200;
    int hire_cost = 120;            // a city's price for a mercenary of its own, paid to the Merchants
    int cutthroat_hire = 70;        // ...and for a cutthroat
    int poach_premium = 40;         // paid on top of that to take one of the Merchants' own
    float poach_reach = 15.0f;      // a unit of the city must be this near to make the offer
    int hired_guards = 2;           // as many as one city keeps at once; they take no room under its population cap
    int guard_loot_cut_pct = 20;    // each guard takes this much off a loot
    int guard_loot_max = 4;         // ... up to this many of them: however big the band, a loot is still worth something
    int loot_loss_pct = 50;         // of what the Spartan takes, the merchants lose from their purse too (never below 0)
    int silver_per_kleos = 20;
    // Goods: the Spartan sells beast goods across the counter (the merchants pay `goods_buy_silver` each, the Spartan still gets the
    // usual shop price), and a Theban Trader standing at the shop buys from the warehouse at `goods_sell_bronze` x markup.
    int goods_buy_silver = 3;
    int goods_sell_bronze = 8;
    int warehouse_cap = 120;
    int caravan_cost = 10;          // Silver: a caravan is a Trader unit the merchants own (it runs the posts and the port by itself)
    int max_caravans = 3;
    // The caravans are chariots (docs/features/chariots.md). The Spartan runs at 12 m/s: he catches one while it loads,
    // or slows it with a hit.
    float chariot_speed = 20.0f;    // metres a second (a city's Trader walks at 5.5)
    float chariot_load_s = 3.0f;    // it stands this long at each end of its route
    float chariot_limp_s = 4.0f;    // struck, it goes at half speed this long
    // A festival at the port (docs/features/festival.md): a use for Silver. Whatever the cities' Traders bring to sell there
    // pays double while it lasts, and the Merchants earn Kleos from it.
    int festival_cost = 100;         // the first
    int festival_step = 25;          // each one after costs this much more, four times at most (kept near what an import is worth)
    float festival_s = 90.0f, festival_rest_s = 60.0f;
    int festival_load_per_kleos = 2;
    // Imports (docs/features/imports.md): a ship that brings a city goods instead of Silver home. No profit, but glory.
    int import_cost = 100;
    int import_kleos = 8;
    int import_arms = 4;             // to Thebes, up to what they can hold
    int import_timber = 6;           // to Athens' Workshops
    // A blockade of the port (docs/features/blockade.md): a rival's fighters stand on it and Corinth earns nothing there.
    float blockade_radius = 22.0f;   // metres round the port: the quay, the piers and the ground before them
    int blockade_fighters = 4;       // as many as it takes; the Spartan counts as this many by himself
    float blockade_take_s = 10.0f;   // held this long before it bites; it is lost in half the time
    int blockade_lead = 50;          // Corinth this many Kleos ahead of the blockader: Kleos are seized too
    float blockade_seize_s = 6.0f;
    int blockade_seize_kleos = 4;
};

enum class Import : uint8_t { Silver = 0, ArmsForThebes = 1, TimberForAthens = 2 };

// Command::building values for Command::Type::Trade; the arguments ride in Command::target.
enum class MerchantAction : uint8_t {
    SetPrice = 1,  // target.x = group (1 Spartan upgrades, 2 Theban upgrades, 3 weapons, 4 goods sold to Traders,
                   // 5 the harbour fee on what the cities sell at the port), target.y = percent
    Withhold = 2,  // target.x = bit (0..2 weapon slots, 3 Spartan upgrades, 4 Theban upgrades, 5 goods for Traders), target.y = 1 withhold, 0 sell again
    Ship = 3,      // send a cargo ship to the port
    Guard = 4,     // hire a blade for the counter: target.x = 1 a cutthroat, else a mercenary
    Caravan = 5,   // raise a caravan (a Trader unit) at the shop
    Festival = 6,  // hold a festival at the port
    Import = 7,    // send a ship for goods: target.x = 1 Arms for Thebes, 2 timber for Athens
    Ore = 8,       // pay for a raw adamantium ore to be shipped to the dock
    SellBar = 9,   // sell a bar of adamantium to a city: target.x = 1 Thebes, 2 Athens
    Fire = 10,     // pay for the sacred fire to be shipped to the dock
    Lend = 11,     // offer a city a loan: target.x = 1 Thebes, 2 Athens
    Standing = 12,  // keep the ships sailing: whenever a berth is free and the price is in the purse (again to stop)
};

// The bit of MerchantState::withheld (after the six boycott bits) that holds the standing order for ships: it rides to the
// client with the rest of the byte.
inline constexpr uint8_t kStandingShips = 0x40;

// One sailing of Corinth's, out and back.
struct Ship {
    uint32_t id = 0;              // the entity it is drawn as
    float left = 0;               // seconds until it is home
    Import cargo{};               // what it will bring
    int sailed_at = 0;            // goods the port had taken in when it left
    int aboard = 0;               // warehouse goods in the hold
    bool on_credit = false;       // its cost comes out of what it brings home
};
struct MerchantState {
    bool fire_asked = false;                  // Thebes have asked for the sacred fire and none has been ordered since
    int price_pct[6] = {100, 100, 100, 100, 100, 100};  // indexed by group 1..5 (5 = the harbour fee)
    int warehouse = 0;                        // goods bought from the Spartan, waiting for a Trader
    uint8_t withheld = 0;                     // bits as in MerchantAction::Withhold
    int guards = 0;
    std::vector<Ship> ships;                  // at sea
    double earned = 0;                        // profit so far
    double kleos_carry = 0;
    int trips = 0;
    float festival_left = 0, festival_rest = 0;  // seconds of the festival running, and until another may be held
    int festival_load = 0;                       // goods and Grain brought to this one
    int festivals = 0;                           // held so far: the price rises with each
    int ore_at_dock = 0;                         // raw ore waiting for a caravan
    float ore_due = 0;                           // seconds until the one on the way lands (0: none on the way)
    bool fire_at_dock = false;                   // the sacred fire, not yet picked up (it burns down only once carried)
    float fire_due = 0;                          // seconds until the one on the way lands
    // The blockade: who is at the port in numbers (a player index, 255 nobody), how long they have held it, and whether it bites.
    uint8_t blockader = 255;
    float blockade_held = 0, seize_in = 0;
    bool blockaded = false;
    int seized = 0;                              // Kleos taken by the blockade now on
    uint32_t blockade_row = 0;                   // the entity the views hear of it by
};

}  // namespace gorgo::game
