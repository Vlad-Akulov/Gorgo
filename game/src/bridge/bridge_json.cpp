#include "bridge_json.h"

#include "gorgo/game/maze_host.h"

#include <cmath>
#include <cstdarg>
#include <cstdio>

namespace gorgo::game::bridge {

namespace {

constexpr double kTwoPi = 6.283185307179586;

#if defined(__GNUC__)
void put(std::string& s, const char* fmt, ...) __attribute__((format(printf, 2, 3)));
#endif
void put(std::string& s, const char* fmt, ...) {
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    const int n = vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (n > 0) s.append(buf, size_t(std::min<int>(n, sizeof buf - 1)));
}

std::string metres(int32_t cm) {
    char b[32];
    snprintf(b, sizeof b, "%.2f", double(cm) / 100.0);
    return b;
}

std::string fnum(double v) {
    if (!std::isfinite(v)) v = 0;
    char b[32];
    snprintf(b, sizeof b, "%.4f", v);
    return b;
}

std::string escape(const std::string& in) {
    std::string out;
    for (unsigned char c : in) {
        if (c == '"' || c == '\\') out += '\\', out += char(c);
        else if (c < 0x20) put(out, "\\u%04x", c);
        else out += char(c);
    }
    return out;
}

}  // namespace

const char* event_name(Event::Type t) {
    switch (t) {
        case Event::Type::Fire: return "fire";
        case Event::Type::Hit: return "hit";
        case Event::Type::Kill: return "kill";
        case Event::Type::StandardPlanted: return "standard_planted";
        case Event::Type::StandardLost: return "standard_lost";
        case Event::Type::HeroDied: return "hero_died";
        case Event::Type::HeroRespawned: return "hero_respawned";
        case Event::Type::UnitSown: return "unit_sown";
        case Event::Type::MatchOver: return "match_over";
        case Event::Type::MineChanged: return "mine_changed";
        case Event::Type::ShrineTaken: return "shrine_taken";
        case Event::Type::ObjectiveDone: return "objective_done";
        case Event::Type::GodPower: return "god_power";
        case Event::Type::Bought: return "bought";
        case Event::Type::PortSale: return "port_sale";
        case Event::Type::GoodsSold: return "goods_sold";
        case Event::Type::ShopLooted: return "shop_looted";
        case Event::Type::ProjLaunch: return "proj_launch";
        case Event::Type::ProjLand: return "proj_land";
        case Event::Type::Swing: return "swing";
        case Event::Type::WorldEvent: return "world_event";
        case Event::Type::Doctrine: return "doctrine";
        case Event::Type::DoctrineResult: return "doctrine_result";
        case Event::Type::ArmsPolicy: return "arms_policy";
        case Event::Type::TimberSold: return "timber_sold";
        case Event::Type::RationsIn: return "rations_in";
        case Event::Type::Pact: return "pact";
        case Event::Type::Festival: return "festival";
        case Event::Type::Stance: return "relation";
        case Event::Type::CartSeized: return "cart_seized";
        case Event::Type::HarbourFee: return "harbour_fee";
        case Event::Type::Blockade: return "blockade";
        case Event::Type::GuardHired: return "guard_hired";
        case Event::Type::ImportLanded: return "import_landed";
        case Event::Type::Offering: return "offering";
        case Event::Type::KleosGoal: return "kleos_goal";
        case Event::Type::GrainDelivered: return "grain_delivered";
        case Event::Type::GrainSold: return "grain_sold";
        case Event::Type::ArmsBought: return "arms_bought";
        case Event::Type::Voyage: return "voyage";
        case Event::Type::Loan: return "loan";
        case Event::Type::TimberRefused: return "timber_refused";
        case Event::Type::ShrineBlessing: return "blessing";
        case Event::Type::FireSpoils: return "fire_spoils";
        case Event::Type::RiddleAnswered: return "riddle";
        case Event::Type::SceneryFound: return "scenery";
        case Event::Type::Adamant: return "adamant";
        case Event::Type::Raided: return "raided";
        case Event::Type::PeltsSold: return "pelts_sold";
        case Event::Type::Tanned: return "tanned";
        case Event::Type::AdamantSold: return "adamant_sold";
    }
    return "unknown";
}

const char* result_name(CommandResult r) {
    switch (r) {
        case CommandResult::Ok: return "ok";
        case CommandResult::NotAllowed: return "not_allowed";
        case CommandResult::Invalid: return "invalid";
        case CommandResult::CannotAfford: return "cannot_afford";
        case CommandResult::QueueFull: return "queue_full";
        case CommandResult::MatchNotRunning: return "match_not_running";
        case CommandResult::PopulationCap: return "population_cap";
        case CommandResult::Locked: return "locked";
        case CommandResult::OutOfReach: return "out_of_reach";
        case CommandResult::ShopClosed: return "shop_closed";
        case CommandResult::OnCooldown: return "on_cooldown";
    }
    return "invalid";
}

std::string world_json(const WorldView& w, const std::optional<PredictedHero>& local) {
    std::string s;
    s.reserve(4096);
    put(s, "{\"t\":\"world\",\"tick\":%u", w.tick);
    if (w.me) {
        const PlayerState& m = *w.me;
        const bool merchants = m.faction == uint8_t(Faction::Merchants);
        const bool gods = m.faction == uint8_t(Faction::Gods) || merchants;  // both carry their own purse and counters in the reserved bytes
        const bool sparta = m.faction == uint8_t(Faction::Sparta);  // a Spartan's reserved bytes are upgrade levels (game_server.cpp), not income and pop
        put(s, ",\"me\":{\"bronze\":%u,\"drachma\":%u,\"kleos\":%u,\"faction\":%u,\"standards\":%u,\"hero_alive\":%u,\"respawn_ds\":%u,\"income\":%s,\"pop\":%u,\"pop_cap\":%u", (sparta || gods) ? 0u : m.bronze,
            sparta ? m.bronze : 0u, m.kleos, m.faction, m.standards, m.hero_alive, (sparta && m.hero_alive) ? 0u : unsigned(m.respawn_ds),
            (sparta || gods) ? "0" : fnum(double(m.reserved[0] | (m.reserved[1] << 8)) / 10.0).c_str(), (sparta || gods) ? 0u : unsigned(m.reserved[2]), (sparta || gods) ? 0u : unsigned(m.reserved[3] & 127));
        if (sparta) {
            put(s, ",\"below_cd\":%u", m.hero_alive ? unsigned(m.respawn_ds) : 0u);  // the Labyrinth's gates
            // Levels of the Spartan shop items 1..9 (3 bits each in reserved[0..3]) and the merchants' discount percent.
            const uint32_t packed = uint32_t(m.reserved[0]) | uint32_t(m.reserved[1]) << 8 | uint32_t(m.reserved[2]) << 16 | uint32_t(m.reserved[3]) << 24;
            s += ",\"lv\":[";
            for (int id = 1; id <= 9; ++id) put(s, "%s%u", id > 1 ? "," : "", unsigned((packed >> (3 * (id - 1))) & 7));
            const unsigned held = (m.armory >> 15) & 7;
            std::string mine;
            for (unsigned k = 1; k <= 5; ++k)
                if (const unsigned fx = (m.armory >> (3 * (k - 1))) & 7) mine += (mine.empty() ? "" : ",") + std::to_string(k * 8 + fx);
            const unsigned in_hand = held ? held * 8 + ((m.armory >> (3 * (held - 1))) & 7) : 0;
            put(s, "],\"spawn_danger\":%u,\"weapon\":%u,\"arsenal\":[%s],\"reroll\":%u,\"standing\":%u,\"goods\":%u,\"pelts\":%u,\"adamant\":%u", unsigned((m.armory >> 18) & 15), in_hand, mine.c_str(), unsigned(m.armory >> 24) * 10, unsigned(m.reserved[4] & 0x7f), unsigned(m.goods), unsigned(m.pelts), unsigned(m.adamant));
            put(s, ",\"takes\":[%u,%u,%u,%u,%u,%u,%u,%u]", unsigned(m.takes[0]), unsigned(m.takes[1]), unsigned(m.takes[2]), unsigned(m.takes[3]), unsigned(m.takes[4]), unsigned(m.takes[5]), unsigned(m.takes[6]), unsigned(m.takes[7]));  // Sim::SaleRoom
            put(s, ",\"city_safe\":[%u,%u]", unsigned((m.city_gear >> 3) & 1), unsigned((m.city_gear >> 7) & 1));
            put(s, ",\"city_gear\":[%u,%u],\"city_pelts\":[%u,%u]", unsigned(m.city_gear & 7), unsigned((m.city_gear >> 4) & 7), unsigned(m.city_pelts & 7), unsigned((m.city_pelts >> 4) & 7));  // Thebes, Athens
            put(s, ",\"city_broke\":[%u,%u]", unsigned((m.city_pelts >> 3) & 1), unsigned(m.city_pelts >> 7));
        } else if (!gods) put(s, ",\"arms\":%u,\"grain\":%u,\"pelts\":%u,\"gear\":%u,\"adamant\":%u", unsigned(m.goods), m.faction == uint8_t(Faction::Athens) ? unsigned(m.reserved[4]) : 0u, unsigned(m.pelts & 15), unsigned(m.pelts >> 4), unsigned(m.adamant));
        if (!sparta && !gods && !merchants) put(s, ",\"conduct\":%u,\"conduct_broken\":%u", unsigned(m.city_gear & 1), unsigned((m.city_gear >> 1) & 1));
        if (!sparta && !gods) put(s, ",\"doctrine\":%u,\"doctrine_cd\":%u,\"threat\":%u", unsigned((m.standards >> 4) & 7), unsigned(m.standards >> 7), unsigned((m.reserved[4] >> 6) | ((m.reserved[3] >> 7) << 2)));
        if (!sparta && !gods) put(s, ",\"standing\":%u,\"shield_drill\":%u,\"brute_drill\":%u,\"march_lvl\":%u,\"plates_lvl\":%u,\"wood\":%u", unsigned(m.standards & 15), unsigned(m.reserved[4] & 1), unsigned((m.reserved[4] >> 1) & 1), unsigned((m.reserved[4] >> 2) & 3), unsigned((m.reserved[4] >> 4) & 3), unsigned(m.hero_alive | (m.respawn_ds << 8)));
        if (!sparta && m.faction != uint8_t(Faction::Gods)) put(s, ",\"fire_left\":%u,\"fire_smelt\":%u,\"fire_dock\":%u,\"fire_due\":%u,\"fire_road\":%u,\"fire_ore\":%u", unsigned(m.takes[0]), unsigned(m.takes[1]), unsigned(m.takes[2]), unsigned(m.takes[3]), unsigned(m.takes[4]), unsigned(m.takes[5]));
        if (!sparta && m.faction != uint8_t(Faction::Gods)) put(s, ",\"fire_asked\":%u", unsigned(m.takes[6]));
        if (!sparta && m.faction != uint8_t(Faction::Gods)) put(s, ",\"forge_up\":%u,\"craftsman_up\":%u,\"carts_up\":%u,\"fire_cart\":%u", unsigned(m.takes[7] & 1), unsigned((m.takes[7] >> 1) & 1), unsigned((m.takes[7] >> 2) & 1), unsigned((m.takes[7] >> 3) & 1));
        if (merchants) {  // `bronze` carried Silver; see game_server.cpp for the byte layout
            put(s, ",\"silver\":%u,\"price\":[%u,%u,%u],\"withheld\":%u,\"ship_s\":%u,\"guards\":%u,\"ships\":%u,\"trips\":%u,\"warehouse\":%u,\"goods_price\":%u", m.bronze, unsigned(m.reserved[0]), unsigned(m.reserved[1]),
                unsigned(m.reserved[2]), unsigned(m.reserved[3]), unsigned(m.reserved[4]), unsigned(m.standards & 3), unsigned((m.standards >> 2) & 3), unsigned(m.standards >> 4), unsigned(m.hero_alive), unsigned(m.respawn_ds));
            put(s, ",\"festivals\":%u,\"harbour_price\":%u", unsigned(m.adamant), unsigned(m.city_gear));
            put(s, ",\"adamant\":%u,\"ore_dock\":%u,\"ore_due\":%u", unsigned(m.pelts), unsigned(m.goods & 3), unsigned(m.goods >> 2));
        } else if (gods) {  // `bronze` carries Devotion; the cooldowns (powers 1..11, 5 bits each in steps of 2 s) ride in reserved/standards/goods
            put(s, ",\"devotion\":%u,\"cd\":[", m.bronze);
            uint64_t bits = 0;
            for (int b = 0; b < 5; ++b) bits |= uint64_t(m.reserved[size_t(b)]) << (8 * b);
            bits |= uint64_t(m.standards) << 40 | uint64_t(m.goods) << 48;
            for (int k = 0; k < 11; ++k) put(s, "%s%u", k ? "," : "", unsigned((bits >> (5 * k)) & 31) * 2);  // seconds, in steps of 2
            s += "]";
        }
        s += "}";
    }
    if (w.port) put(s, ",\"port\":{\"x\":%s,\"y\":%s}", metres(w.port->x_cm).c_str(), metres(w.port->y_cm).c_str());
    if (w.godfx) put(s, ",\"curses\":{\"lame\":%s,\"harvest\":%s,\"market\":%u,\"stillness\":%u}", fnum(double(w.godfx->x_cm) / 100.0).c_str(), fnum(double(w.godfx->y_cm) / 100.0).c_str(),
                         unsigned(w.godfx->owner), unsigned(w.godfx->progress));
    if (w.match) {
        const MatchState& m = *w.match;
        put(s, ",\"match\":{\"sparta\":%u,\"thebes\":%u,\"left\":%u,\"phase\":%u,\"winner\":%u,\"goal\":%u,\"athens\":%u,\"merchants\":%u", m.sparta_kleos, m.thebes_kleos, m.seconds_left,
            m.phase, m.winner, m.kleos_goal, m.athens_kleos, m.merchant_kleos);
        // (two calls: put() writes 256 bytes at most)
        put(s, ",\"doctrine\":%u,\"arms_policy\":%u,\"timber_refused\":%u,\"rations\":%u,\"fed\":%u,\"growth\":%u,\"mines\":%u", unsigned(m.reserved[1] & 7), unsigned(m.reserved[0] & 3),
            unsigned(m.reserved[0] >> 7), unsigned((m.reserved[1] >> 3) & 1), unsigned((m.reserved[1] >> 4) * 8), unsigned(m.reserved[2]), unsigned(m.reserved[3]));
        put(s, ",\"pact\":%u,\"pact_done\":%u,\"pact_left\":%u,\"carts\":%u,\"festival\":%u,\"grain_kept\":%u,\"market_first\":%u,\"pact_grain\":%u,\"pact_streak\":%u", unsigned(m.reserved[4] & 0x1f), unsigned(m.reserved[5]),
            unsigned(m.reserved[6]), unsigned(m.reserved[7]), unsigned((m.reserved[4] >> 5) * 15), unsigned((m.reserved[0] >> 2) & 1), unsigned((m.reserved[0] >> 3) & 1), unsigned((m.reserved[0] >> 4) & 1), unsigned((m.reserved[0] >> 5) & 3));
        put(s, ",\"relations\":[%u,%u,%u,%u,%u]", m.relations[0], m.relations[1], m.relations[2], m.relations[3], m.relations[4]);  // schema.h MatchState::relations
        put(s, ",\"timber_barred\":%u", unsigned((m.loan_state >> 4) & 3));
        put(s, ",\"loans\":[%u,%u,%u,%u,%u,%u]", unsigned(m.loan_state & 3), unsigned(m.loan_owed[0]), unsigned(m.loan_left[0]), unsigned((m.loan_state >> 2) & 3), unsigned(m.loan_owed[1]), unsigned(m.loan_left[1]));
        if (m.phase == 2) {  // where each side's Kleos came from: Sparta, Thebes, Athens, the Merchants
            put(s, ",\"from\":[");
            for (int k = 0; k < 4; ++k)
                put(s, "%s[%u,%u,%u,%u,%u]", k ? "," : "", unsigned(m.from[k][0]), unsigned(m.from[k][1]), unsigned(m.from[k][2]), unsigned(m.from[k][3]), unsigned(m.from[k][4]));
            put(s, "],\"events_won\":[%u,%u,%u,%u]", unsigned(m.events_won[0]), unsigned(m.events_won[1]), unsigned(m.events_won[2]), unsigned(m.events_won[3]));
        }
        put(s, "}");
    }
    s += ",\"units\":[";
    bool first = true;
    for (const auto& u : w.units) {
        const UnitState& v = u.s;
        if (!first) s += ',';
        first = false;
        put(s, "[%u,%s,%s,%u,%s,%u,%u,%u,%u,%u,%u,%u]", u.id, metres(v.x_cm).c_str(), metres(v.y_cm).c_str(), v.hp, fnum(double(v.heading) * kTwoPi / 256.0).c_str(), v.kind,
            v.flags, v.order, v.owner, unsigned((v.faction & kUnitSickBit) != 0), unsigned((v.faction & kUnitShadeBit) != 0), unsigned((v.faction >> kUnitPostureShift) & 3));
    }
    s += "],\"heroes\":[";
    first = true;
    for (const auto& h : w.heroes) {
        const HeroState& v = h.s;
        if (!first) s += ',';
        first = false;
        put(s, "[%u,%s,%s,%s,%s,%s,%u,%u,%u,%u,%s,%s,%u]", h.id, metres(v.x_cm).c_str(), metres(v.y_cm).c_str(), metres(v.z_cm).c_str(),
            fnum(double(v.yaw) * kTwoPi / 65536.0).c_str(), fnum(double(v.pitch) * (kTwoPi / 4.0) / 32767.0).c_str(), v.hp, v.flags, v.cooldown, v.owner,
            metres(v.vx_cms).c_str(), metres(v.vy_cms).c_str(), unsigned(v.reserved));
    }
    s += "],\"buildings\":[";
    first = true;
    for (const auto& b : w.buildings) {
        const BuildingState& v = b.s;
        if (!first) s += ',';
        first = false;
        put(s, "[%u,%s,%s,%u,%u,%u,%u,%u,%u,%u,%u]", b.id, metres(v.x_cm).c_str(), metres(v.y_cm).c_str(), v.hp, v.kind, v.faction, v.progress, v.flags, v.owner, v.queued & 15u, v.queued >> 4);
    }
    s += "],\"nodes\":[";
    first = true;
    for (const auto& n : w.nodes) {
        if (!first) s += ',';
        first = false;
        put(s, "[%u,%s,%s,%u,%u,%u,%u]", n.id, metres(n.s.x_cm).c_str(), metres(n.s.y_cm).c_str(), n.s.owner, n.s.progress, n.s.reserved[0], n.s.reserved[1]);
    }
    // Neutral objectives: [id, x, y, capture percent, cooldown seconds left]; the shop: {x, y, open, season, till}.
    s += "],\"shrines\":[";
    first = true;
    for (const auto& n : w.shrines) {
        if (!first) s += ',';
        first = false;
        put(s, "[%u,%s,%s,%u,%u,%u]", n.id, metres(n.s.x_cm).c_str(), metres(n.s.y_cm).c_str(), n.s.progress, unsigned(n.s.reserved[0]), unsigned(n.s.reserved[1]));
    }
    // Beasts, relic, riddle stones: [id, kind (1 beast, 2 relic, 3 stone), x, y, progress, aux0, aux1] (game_server.cpp publish).
    s += "],\"objectives\":[";
    first = true;
    for (const auto& n : w.objectives) {
        if (n.s.owner == kObjPrices) continue;  // goes out with "shop" below
        if (n.s.owner == kObjShift) continue;  // bits, not a place: it reaches Godot as a new "maze" message
        if (!first) s += ',';
        first = false;
        put(s, "[%u,%u,%s,%s,%u,%u,%u]", n.id, unsigned(n.s.owner), metres(n.s.x_cm).c_str(), metres(n.s.y_cm).c_str(), unsigned(n.s.progress), unsigned(n.s.reserved[0]), unsigned(n.s.reserved[1]));
    }
    s += "]";
    if (w.shop) {
        put(s, ",\"shop\":{\"x\":%s,\"y\":%s,\"open\":%u,\"season\":%u,\"till\":%u", metres(w.shop->x_cm).c_str(), metres(w.shop->y_cm).c_str(), unsigned(w.shop->owner),
            unsigned(w.shop->progress), unsigned(w.shop->reserved[0] | (w.shop->reserved[1] << 8)));
        for (const auto& n : w.objectives)
            if (n.s.owner == kObjPrices)
                put(s, ",\"markup\":[%u,%u,%u],\"withheld\":%u,\"offers\":[%u,%u,%u]", unsigned(n.s.x_cm & 0xFFFF), unsigned(n.s.x_cm >> 16), unsigned(n.s.y_cm & 0xFFFF), unsigned(n.s.y_cm >> 16),
                    unsigned(n.s.progress), unsigned(n.s.reserved[0]), unsigned(n.s.reserved[1]));
        s += "}";
    }
    // Roaming monsters: [agent_id, x_cm, y_cm, heading (65536 = a turn), mode, flags, kind], integers so the client
    // feeds them to its wander code unchanged. Wander time is 20 Hz: tick * 20 / tick_hz.
    s += ",\"monsters\":[";
    first = true;
    for (const auto& m : w.monsters) {
        if (!first) s += ',';
        first = false;
        put(s, "[%u,%d,%d,%u,%u,%u,%u]", unsigned(m.s.id), int(m.s.x_cm), int(m.s.y_cm), unsigned(m.s.heading), unsigned(m.s.mode), unsigned(m.s.flags),
            unsigned(m.s.kind));
    }
    // Monsters' special attacks: [entity_id, shape (0 projectile, 1 cone, 2 ring, 3 streak), x_cm, y_cm, heading, owner agent id,
    // size_cm (cone length, ring radius, streak length, projectile speed cm/s), age (20 Hz ticks)].
    s += "],\"fx\":[";
    first = true;
    for (const auto& f : w.fx) {
        if (!first) s += ',';
        first = false;
        put(s, "[%u,%u,%d,%d,%u,%u,%u,%u]", f.id, unsigned(f.s.shape), int(f.s.x_cm), int(f.s.y_cm), unsigned(f.s.heading), unsigned(f.s.owner),
            unsigned(f.s.size_cm), unsigned(f.s.age));
    }
    s += "]";
    if (local) put(s, ",\"local\":{\"x\":%s,\"y\":%s,\"z\":%s,\"seq\":%u,\"corr\":%s,\"alive\":%s,\"bash\":%s,\"dash\":%s}", fnum(double(local->pos.x)).c_str(), fnum(double(local->pos.y)).c_str(),
                   fnum(double(local->z)).c_str(), local->seq, fnum(double(local->correction_m)).c_str(), local->alive ? "true" : "false",
                   fnum(double(local->bash_cd)).c_str(), local->dashing ? "true" : "false");
    s += "}";
    return s;
}

std::string welcome_json(const Welcome& w) {
    std::string s;
    put(s, "{\"t\":\"welcome\",\"player\":%u,\"faction\":%u,\"map\":\"%s\",\"tick_hz\":%u,\"kleos_goal\":%u,\"match_seconds\":%u,\"seed\":%u,\"maze\":%u,\"maze_season\":%u,\"hades\":%u,\"weapons\":[%u,%u,%u]}", w.player,
        unsigned(w.faction), escape(w.map).c_str(), w.tick_hz, w.kleos_goal, w.match_seconds, w.seed, w.maze ? 1u : 0u, w.maze_season, w.hades ? 1u : 0u,
        unsigned(weapon_code(weapon_offer(w.seed, 0))), unsigned(weapon_code(weapon_offer(w.seed, 1))), unsigned(weapon_code(weapon_offer(w.seed, 2))));
    return s;
}

std::string maze_json(const Welcome& w, const GameMap& surface, const labyrinth::rooms::Links* links, uint8_t build) {
    if (!w.maze) return {};
    const auto layout = maze_layout(w.seed, w.maze_season, links ? *links : labyrinth::rooms::initial(maze_seed(w.seed, build), w.maze_season), build);
    const auto entrances = maze_entrances(layout);
    const auto gates = default_maze_gates(surface, entrances.size());
    std::string s = "{\"t\":\"maze\",\"size\":" + std::to_string(labyrinth::fair::kSize) + ",\"walls\":\"";
    static const char* hex = "0123456789abcdef";
    for (uint8_t b : layout.walls) s += hex[b >> 4], s += hex[b & 15];
    put(s, "\",\"chamber\":[%d,%d,%d],\"entrances\":[", labyrinth::fair::kCentre, labyrinth::fair::kCentre, labyrinth::fair::kChamberR);
    for (size_t i = 0; i < entrances.size(); ++i) put(s, "%s[%d,%d]", i ? "," : "", entrances[i].x, entrances[i].y);
    s += "],\"portals\":[";
    for (size_t i = 0; i < entrances.size() && i < gates.size(); ++i) {
        const Vec2 in = maze_to_world_pos(maze_cell_centre(entrances[i].x, entrances[i].y));
        put(s, "%s[%s,%s,%s,%s]", i ? "," : "", fnum(gates[i].x).c_str(), fnum(gates[i].y).c_str(), fnum(in.x).c_str(), fnum(in.y).c_str());
    }
    s += "],\"rooms\":\"";  // one digit per room (0-9, a-g), row by row (maze_host.h RoomKind)
    for (const RoomKind k : maze_room_plan(w.seed, w.maze_season, build).kind) s += "0123456789abcdefg"[int(k)];
    s += "\"}";
    return s;
}

std::string events_json(const std::vector<Event>& events) {
    std::string s = "{\"t\":\"events\",\"list\":[";
    bool first = true;
    for (const Event& e : events) {
        if (!first) s += ',';
        first = false;
        put(s, "{\"type\":\"%s\",\"a\":%u,\"b\":%u,\"x\":%s,\"y\":%s,\"dx\":%s,\"dy\":%s,\"value\":%d}", event_name(e.type), e.a, e.b, fnum(e.pos.x).c_str(),
            fnum(e.pos.y).c_str(), fnum(e.dir.x).c_str(), fnum(e.dir.y).c_str(), e.value);
    }
    s += "]}";
    return s;
}

std::string cmd_result_json(CommandResult r) {
    std::string s;
    put(s, "{\"t\":\"cmd_result\",\"result\":\"%s\"}", result_name(r));
    return s;
}

std::string seats_json(const std::vector<SeatInfo>& seats) {
    std::string s = "{\"t\":\"seats\",\"seats\":{";
    for (size_t i = 0; i < seats.size(); ++i) {
        const char* state = seats[i].state == SeatState::Player ? "player" : seats[i].state == SeatState::Held ? "held" : "bot";
        put(s, "%s\"%d\":\"%s\"", i ? "," : "", int(seats[i].faction), state);
    }
    s += "}}";
    return s;
}

std::string status_json(bool connected, std::optional<DenyReason> denied, LinkProblem problem) {
    const char* refused = !denied ? "null" : *denied == DenyReason::SeatTaken ? "\"seat_taken\"" : *denied == DenyReason::SeatHeld ? "\"seat_held\"" : "\"bad_request\"";
    const char* link = problem == LinkProblem::NoAnswer      ? "\"no_answer\""
                       : problem == LinkProblem::WrongVersion ? "\"wrong_version\""
                       : problem == LinkProblem::Lost         ? "\"lost\""
                       : problem == LinkProblem::ServerFull   ? "\"server_full\""
                       : problem == LinkProblem::HostClosed   ? "\"host_closed\""
                                                              : "null";
    std::string s;
    put(s, "{\"t\":\"status\",\"v\":%d,\"connected\":%s,\"denied\":%s,\"problem\":%s}", kBridgeVersion, connected ? "true" : "false", refused, link);
    return s;
}

namespace {
std::optional<long long> int_in(const Json& j, const char* key, long long lo, long long hi) {
    const Json* v = j.find(key);
    if (!v) return std::nullopt;
    auto n = v->as_int();
    if (!n || *n < lo || *n > hi) return std::nullopt;
    return n;
}
std::optional<double> num_in(const Json& j, const char* key) {
    const Json* v = j.find(key);
    if (!v) return std::nullopt;
    auto n = v->as_number();
    if (!n || !std::isfinite(*n) || std::fabs(*n) > 1e6) return std::nullopt;
    return n;
}
}  // namespace

std::optional<HeroInput> parse_input(const Json& j) {
    auto mx = int_in(j, "mx", -127, 127), my = int_in(j, "my", -127, 127), yaw = int_in(j, "yaw", 0, 65535), pitch = int_in(j, "pitch", -32767, 32767),
         b = int_in(j, "b", 0, 255);
    if (!mx || !my || !yaw || !pitch || !b) return std::nullopt;
    HeroInput in;
    in.move_x = int8_t(*mx);
    in.move_y = int8_t(*my);
    in.yaw = uint16_t(*yaw);
    in.pitch = int16_t(*pitch);
    in.buttons = uint8_t(*b);
    return in;
}

std::optional<Command> parse_command(const Json& j) {
    const Json* t = j.find("type");
    if (!t || !t->as_string()) return std::nullopt;
    Command c;
    const std::string& ty = *t->as_string();
    if (ty == "move") c.type = Command::Type::Move;
    else if (ty == "attack_move") c.type = Command::Type::AttackMove;
    else if (ty == "stop") c.type = Command::Type::Stop;
    else if (ty == "hold") c.type = Command::Type::Hold;
    else if (ty == "defend") c.type = Command::Type::Defend;
    else if (ty == "disband") c.type = Command::Type::Disband;
    else if (ty == "escort") c.type = Command::Type::Escort;
    else if (ty == "rally") c.type = Command::Type::Rally;
    else if (ty == "sow") c.type = Command::Type::Sow;
    else if (ty == "build") c.type = Command::Type::Build;
    else if (ty == "buy") c.type = Command::Type::Buy;
    else if (ty == "loot") c.type = Command::Type::Loot;
    else if (ty == "sell") c.type = Command::Type::Sell;
    else if (ty == "power") c.type = Command::Type::Power;
    else if (ty == "trade") c.type = Command::Type::Trade;
    else if (ty == "relation") c.type = Command::Type::Stance;
    else return std::nullopt;

    if (c.type == Command::Type::Loot) return c;
    if (c.type == Command::Type::Stance) {  // {"type":"relation","faction":n,"stance":0 neutral|1 friendly|2 enemy}
        auto f = int_in(j, "faction", 1, 8), st = int_in(j, "stance", 0, 2);
        if (!f || !st) return std::nullopt;
        c.building = uint32_t(*f) | (uint32_t(*st) << 8);
        return c;
    }
    if (c.type == Command::Type::Trade) {  // {"type":"trade","act":n,"a":x,"b":y}: a merchants' action (merchants.h MerchantAction)
        auto act = int_in(j, "act", 1, 255);
        if (!act) return std::nullopt;
        c.building = uint32_t(*act);
        auto a = num_in(j, "a"), bb = num_in(j, "b");
        c.target = {a ? float(*a) : 0.0f, bb ? float(*bb) : 0.0f};
        return c;
    }
    if (c.type == Command::Type::Power) {  // {"type":"power","id":n,"x":m,"y":m}: a god power (gods.h Power); x and y for targeted ones
        auto id = int_in(j, "id", 1, 255);
        if (!id) return std::nullopt;
        c.building = uint32_t(*id);
        if (auto x = num_in(j, "x"), y = num_in(j, "y"); x && y) c.target = {float(*x), float(*y)};
        return c;
    }
    if (c.type == Command::Type::Sell) {  // {"type":"sell"}: all goods to the shop; {"type":"sell","target":unit_id}: to that Trader
        c.building = 0;
        if (j.find("pelts")) {  // {"type":"sell","pelts":2|8}: the pelts go to Thebes (2) or Athens (8)
            auto f = int_in(j, "pelts", 2, 8);
            if (!f || (*f != int(Faction::Thebes) && *f != int(Faction::Athens))) return std::nullopt;
            c.building = *f == int(Faction::Thebes) ? kPeltsToThebes : kPeltsToAthens;
        }
        if (j.find("adamant")) {
            auto f = int_in(j, "adamant", 2, 8);
            if (!f || (*f != int(Faction::Thebes) && *f != int(Faction::Athens))) return std::nullopt;
            c.building = *f == int(Faction::Thebes) ? kAdamantToThebes : kAdamantToAthens;
        }
        if (j.find("target")) {
            auto tgt = int_in(j, "target", 1, 0xFFFFFFFFLL);
            if (!tgt) return std::nullopt;
            c.building = uint32_t(*tgt);
        }
        return c;
    }
    if (c.type == Command::Type::Buy) {  // {"type":"buy","item":id}: at the shop (trade.h Item)
        auto it = int_in(j, "item", 1, 255);
        if (!it) return std::nullopt;
        c.building = uint32_t(*it);
        return c;
    }

    if (c.type == Command::Type::Build) {  // {"type":"build","x":m,"y":m,"kind":k}: a new building there (kind 2 tooth field, the default; 4 sawmill, 5 barracks, 6 pit)
        const Json* x = j.find("x");
        const Json* y = j.find("y");
        if (!x || !y || !x->as_number() || !y->as_number()) return std::nullopt;
        const double dx = *x->as_number(), dy = *y->as_number();
        if (!(dx >= 0 && dx <= 100000 && dy >= 0 && dy <= 100000)) return std::nullopt;
        c.target = {float(dx), float(dy)};
        if (auto k = int_in(j, "kind", 2, 255)) c.building = uint32_t(*k);  // (the sim refuses what it cannot build)  // 2 field (default), 4 sawmill, 5 barracks, 6 pit; Athens: 7 farm, 8 workshop
        return c;
    }

    if (c.type == Command::Type::Sow) {
        auto b = int_in(j, "building", 1, 0xFFFFFFFFLL), k = int_in(j, "kind", 1, 255);  // (the sim says which building raises which)
        if (!b || !k) return std::nullopt;
        c.building = uint32_t(*b);
        c.kind = UnitKind(*k);
        return c;
    }
    if (c.type == Command::Type::Rally) {  // {"type":"rally","building":id,"x":m,"y":m}: where its new units walk
        auto b = int_in(j, "building", 1, 0xFFFFFFFFLL);
        auto x = num_in(j, "x"), y = num_in(j, "y");
        if (!b || !x || !y) return std::nullopt;
        c.building = uint32_t(*b);
        c.target = {float(*x), float(*y)};
        return c;
    }
    const Json* us = j.find("units");
    if (!us || !us->as_array() || us->as_array()->empty() || us->as_array()->size() > 64) return std::nullopt;
    for (const Json& u : *us->as_array()) {
        auto id = u.as_int();
        if (!id || *id < 1 || *id > 0xFFFFFFFFLL) return std::nullopt;
        c.units.push_back(uint32_t(*id));
    }
    if ((c.type == Command::Type::Move || c.type == Command::Type::AttackMove) && int_in(j, "then", 1, 1)) c.building = 1;  // Shift: a Trader route's other end
    if (c.type == Command::Type::Escort) {  // {"type":"escort","units":[..],"id":trader}
        auto cart = int_in(j, "id", 1, 0xFFFFFFFFLL);
        if (!cart) return std::nullopt;
        c.building = uint32_t(*cart);
    } else if (c.type != Command::Type::Stop && c.type != Command::Type::Disband && c.type != Command::Type::Hold) {
        auto x = num_in(j, "x"), y = num_in(j, "y");
        if (!x || !y) return std::nullopt;
        c.target = {float(*x), float(*y)};
    }
    return c;
}

}  // namespace gorgo::game::bridge
