// What gorgo_sim writes down about a match: every event in words, every task offered to a side and what became of it, and
// the Kleos record. See docs/features/mass-sim.md.
#pragma once

#include <cstdio>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "gorgo/game/athens.h"
#include "gorgo/game/sim.h"

namespace gorgo::game::massim {

inline constexpr size_t kSides = 4;
inline constexpr Faction kFactions[kSides] = {Faction::Sparta, Faction::Thebes, Faction::Athens, Faction::Merchants};

inline int side_index(Faction f) {
    for (size_t i = 0; i < kSides; ++i)
        if (kFactions[i] == f) return int(i);
    return -1;
}

template <size_t N>
const char* pick(const char* const (&names)[N], uint32_t i) {
    return i < N && names[i][0] ? names[i] : "?";
}

// PactTask, PactBoon and WorldEventKind, in their order (the client's words for them: deal_popup.gd, world_events_hud.gd).
inline constexpr const char* kTaskNames[] = {
    "Slay beasts", "Slay soldiers", "Put out watch-fires", "Labyrinth treasures", "Keep a watch-fire burning", "Deliver goods", "Raze Standards",
    "Raise people", "Forge Arms", "Earn silver at the counter", "Keep the Palladium", "Answer the Sphinx", "Visit old buildings",
    "Apollo's blessing", "Standard by a mine", "Wood to the shrine", "Sacrifice Brutes", "Muster Pikemen", "Tithe of hired blades",
    "Blood price", "Arms to the shrine", "Silver to the shrine", "Lay down pelts", "Night raid", "Calydonian Boar", "Harmonia's Necklace",
    "March the Drummers", "Torch race", "Hold three places", "Slay the Chimera", "Isthmian Games"};
static_assert(std::size(kTaskNames) == size_t(PactTask::Isthmian) + 1, "a new task needs a name here");
inline constexpr const char* kBoonNames[] = {
    "Artemis' Hunt", "Ares' Wrath", "Athena's Aegis", "Asclepius' Vigour", "Hestia's Hearth", "Hermes' Road", "Ares' Banner", "Hephaestus' Forge",
    "Poseidon's Tide", "Hades' Commission", "Ares' Sure Bolts", "Hermes' Sandals", "Hephaestus' Cyclopes", "Atlas' Bargain", "Athena's Long Walls",
    "Thanatos in Chains", "Heracles' Nemean Hide", "Zeus' Javelins", "Ares' Dragon Teeth", "Demeter's Bounty", "Hermes' Monopoly",
    "Athena's Homecoming", "Artemis' Favour", "Hephaestus' Necklace", "Apollo's Walls", "Prometheus' Fire", "Apollo's Tribute", "Athena's Bridle",
    "Poseidon's Crown"};
static_assert(std::size(kBoonNames) == size_t(PactBoon::Crown) + 1, "a new boon needs a name here");
inline constexpr const char* kWorldNames[] = {
    "", "Wolf pack", "Fallen moonstone", "Festival", "", "Sea storm", "Downpour", "", "Market day", "", "Blood moon", "", "Hecatomb", "Tremors",
    "Poseidon's wrath", "Circe's draught", "Gorgon's eye", "Restless dead", "Dionysus' revel", "Wildfire", "Boreas' winter", "Apollo's plague",
    "Olympic truce", "Hypnos' sleep", "Winged sandals", "Hephaestus' forge", "Midas' gold", "Golden deer", "Pandora's jar", "Bronze bull",
    "Golden fleece", "Thunderbolt", "Apple of Eris"};
// Power, by its number (gods.cpp).
inline constexpr const char* kPowerNames[] = {"", "Lame foot", "Bad harvest", "Market fever", "Earthquake", "Summon beast", "Stillness", "Rouse the beasts",
                                              "Wake the Minotaur", "", "Seal the shrines", "Smite", "", "", "", "Typhon: crush", "Typhon: hunt",
                                              "Whisper: guide", "Whisper: mislead", "Raise crag", "River", "Pass", "Turn the Labyrinth", "Cast below"};
// Event::Type, in its order.
inline constexpr const char* kEventNames[] = {
    "Shot", "Hit", "Kill", "Standard planted", "Standard lost", "Hero died", "Hero respawned", "Unit raised", "Match over", "Mine changed hands",
    "Shrine taken", "Shop purchase", "Port sale", "Goods sold", "Shop looted", "God power", "Objective done", "Projectile launched",
    "Projectile landed", "Weapon swung", "World event", "Doctrine", "Grain delivered", "Grain sold", "Arms bought", "Caravan raided", "Pelts sold",
    "Tannery gear", "Adamantium sold", "Doctrine result", "Arms policy", "Thebes scored for growing", "Timber sold", "Rations eaten", "Trade pact",
    "Port festival", "Stance changed", "Cart seized", "Harbour fee", "Guard hired", "Import landed", "Adamantium and fire", "Delphi offering",
    "Argo voyage", "Loan", "Shrine blessing", "Watch-fire spoils", "Riddle answered", "Old building found", "Timber refused", "Port blockade"};
static_assert(std::size(kEventNames) == size_t(Event::Type::Blockade) + 1, "a new event needs a name here");

inline bool shot_by_shot(Event::Type t) {
    return t == Event::Type::Fire || t == Event::Type::Hit || t == Event::Type::ProjLaunch || t == Event::Type::ProjLand || t == Event::Type::Swing;
}

struct EventRow {
    float time = 0;
    uint8_t type = 0;
    Faction side = Faction::None;  // whose doing it was, where the event says
    std::string detail;
    int value = 0;
    uint32_t a = 0, b = 0;
    float x = 0, y = 0;
};

inline EventRow describe(const Sim& sim, const Event& e) {
    using T = Event::Type;
    EventRow r;
    r.time = sim.match_elapsed();
    r.type = uint8_t(e.type);
    r.value = e.value;
    r.a = e.a, r.b = e.b;
    r.x = e.pos.x, r.y = e.pos.y;
    const auto player = [&](uint32_t i) {
        const Player* p = i < sim.player_count() ? sim.player(uint8_t(i)) : nullptr;
        return p ? p->faction : Faction::None;
    };
    const auto unit = [](int k) { return std::string(unit_label(UnitKind(k))); };
    switch (e.type) {
        case T::Kill:
            r.side = player(e.b);
            r.detail = e.value >= 100 ? std::string(building_label(BuildingKind(e.value - 100))) : unit(e.value);
            break;
        case T::UnitSown: r.side = player(e.b), r.detail = unit(e.value); break;
        case T::StandardPlanted: case T::StandardLost: r.side = player(e.b); break;
        case T::HeroDied: case T::HeroRespawned: case T::ShrineTaken: case T::Bought: case T::GoodsSold: case T::ShopLooted: case T::ObjectiveDone:
        case T::Doctrine: case T::GrainDelivered: case T::GrainSold: case T::ArmsBought: case T::Tanned: case T::DoctrineResult: case T::ArmsPolicy:
        case T::KleosGoal: case T::TimberSold: case T::RationsIn: case T::CartSeized: case T::GuardHired: case T::ImportLanded: case T::Offering:
        case T::ShrineBlessing: case T::FireSpoils: case T::RiddleAnswered: case T::SceneryFound: case T::TimberRefused: case T::GodPower:
            r.side = player(e.b);
            break;
        case T::Raided: r.side = player(e.b); break;  // whose caravan it was
        case T::MineChanged: r.side = Faction(e.b); break;
        case T::PeltsSold: case T::AdamantSold: r.side = Faction(e.b); break;  // the buyer
        case T::MatchOver: r.side = Faction(e.value); break;
        case T::Stance: r.side = Faction(e.a); break;
        case T::Voyage: r.side = Faction(e.b); break;
        case T::Loan: r.side = player(e.b); break;
        case T::Blockade: r.side = Faction(e.b); break;
        case T::WorldEvent:
            r.detail = std::string(pick(kWorldNames, e.a)) + (e.value == 1 ? " began" : e.value == 2 ? " ended" : " claimed");
            if (e.value == 3) r.side = Faction(e.b);
            break;
        default: break;
    }
    if (e.type == T::Stance) {
        const char* stance[] = {"neutral", "friendly", "enemy"};
        r.detail = std::string("towards ") + side_label(Faction(e.b)) + ": " + pick(stance, uint32_t(e.value) & 3u) + (e.value & kStanceByBlow ? " (by a blow)" : "");
    } else if (e.type == T::Pact) {
        const char* kinds[] = {"Arms", "Timber", "Grain"};
        const char* what[] = {"", "offered", "signed", "met", "Thebes paid", "Athens paid", "lapsed"};
        r.detail = std::string(pick(kinds, e.a)) + " " + pick(what, e.b);
    } else if (e.type == T::Loan) {
        const char* what[] = {"", "offered", "taken", "paid back", "defaulted"};
        r.detail = pick(what, e.a);
    } else if (e.type == T::GodPower) {
        r.detail = std::string(pick(kPowerNames, e.a)) + (e.value == 2 ? " strikes" : " cast");
    }
    return r;
}

inline std::string clock_text(float s) {
    char out[16];
    std::snprintf(out, sizeof out, "%d:%02d", int(s) / 60, int(s) % 60);
    return out;
}

inline std::string events_csv(const std::vector<EventRow>& rows) {
    std::string out = "seconds,match_time,event,side,detail,value,a,b,x,y\n";
    for (const EventRow& r : rows) {
        char line[256];
        std::snprintf(line, sizeof line, "%.1f,%s,%s,%s,\"%s\",%d,%u,%u,%.0f,%.0f\n", double(r.time), clock_text(r.time).c_str(), kEventNames[r.type], side_label(r.side),
                      r.detail.c_str(), r.value, r.a, r.b, double(r.x), double(r.y));
        out += line;
    }
    return out;
}

// A task offered to a side: by the oracle, by the Gods, or as a great work or quest on its turn.
struct Offer {
    Faction side = Faction::None;
    PactTask task{};
    PactBoon boon{};
    bool from_gods = false;
    int goal = 0, amount = 0;
    float offered = 0, taken = -1, ended = -1, done = 0;
    bool finished = false;

    const char* from() const {
        return from_gods ? "Gods" : task >= PactTask::NightRaid ? "quest" : task >= PactTask::ShrineWood ? "great work" : "oracle";
    }
    const char* outcome() const { return finished ? "finished" : ended < 0 ? "unfinished at match end" : taken >= 0 ? "failed" : "not taken"; }
};

// The Sim raises no event for an offer, so this watches its list of them after every tick.
class OfferWatch {
public:
    void look(const Sim& sim) {
        const float now = sim.match_elapsed();
        ++look_;
        for (const Sim::Deal& d : sim.deals()) {
            auto [it, fresh] = open_.try_emplace(d.row);
            Open& o = it->second;
            o.seen = look_;
            if (fresh) {
                o.index = all_.size();
                const Player* p = sim.player(d.target);
                all_.push_back({p ? p->faction : Faction::None, d.terms.task, d.terms.boon, d.from_gods, d.terms.goal, d.terms.amount, now});
            }
            Offer& a = all_[o.index];
            if (d.active && a.taken < 0) a.taken = now;
            a.done = d.done;
        }
        for (auto it = open_.begin(); it != open_.end();) {
            if (it->second.seen == look_) {
                ++it;
                continue;
            }
            Offer& a = all_[it->second.index];
            a.ended = now;
            for (const Sim::Blessing& b : sim.blessings()) a.finished |= b.row == it->first;
            if (a.finished) a.done = float(a.goal);
            it = open_.erase(it);
        }
    }
    const std::vector<Offer>& offers() const { return all_; }

private:
    struct Open {
        size_t index = 0;
        uint64_t seen = 0;
    };
    std::map<uint32_t, Open> open_;
    std::vector<Offer> all_;
    uint64_t look_ = 0;
};

}  // namespace gorgo::game::massim
