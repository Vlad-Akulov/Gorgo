#include "bridge_pocket.h"

namespace gorgo::game::bridge {

namespace {

void kv(std::string& s, const char* k, long long v, bool comma = true) {
    s += '"';
    s += k;
    s += "\":";
    s += std::to_string(v);
    if (comma) s += ',';
}

std::string bits(const std::vector<uint8_t>& m) {
    std::string s(m.size(), '0');
    for (size_t i = 0; i < m.size(); ++i)
        if (m[i]) s[i] = '1';
    return s;
}

std::optional<long long> int_in(const Json& j, const char* key, long long lo, long long hi) {
    const Json* v = j.find(key);
    if (!v) return std::nullopt;
    auto n = v->as_int();
    if (!n || *n < lo || *n > hi) return std::nullopt;
    return n;
}

}  // namespace

std::string pocket_arena_json(const PocketArenaMsg& a) {
    std::string s = "{\"t\":\"pocket_arena\",";
    kv(s, "cx_cm", a.centre_x_cm), kv(s, "cy_cm", a.centre_y_cm), kv(s, "radius_cm", a.radius_cm);
    kv(s, "opened_tick", (long long)a.opened_tick);
    kv(s, "open_ticks", a.open_ticks), kv(s, "turn_ticks", a.argo_turn_ticks);
    kv(s, "ap", a.ap_per_turn), kv(s, "attack_ap", a.attack_ap), kv(s, "overwatch_ap", a.overwatch_ap);
    kv(s, "range", a.range_cells), kv(s, "hit_pct", a.hit_pct), kv(s, "overwatch_hit_pct", a.overwatch_hit_pct);
    kv(s, "cover_hit_penalty_pct", a.cover_hit_penalty_pct), kv(s, "cover_damage_cut_pct", a.cover_damage_cut_pct);
    kv(s, "intruder_speed_pct", a.intruder_speed_pct);
    kv(s, "objective_x", a.objective_x), kv(s, "objective_y", a.objective_y), kv(s, "units", a.units), kv(s, "patron", a.patron);
    s += "\"blocked\":\"" + bits(a.blocked) + "\",\"cover\":\"" + bits(a.cover) + "\"}";
    return s;
}

std::string pocket_state_json(const PocketStateMsg& m) {
    std::string s = "{\"t\":\"pocket_state\",";
    kv(s, "status", m.status), kv(s, "tick", (long long)m.tick), kv(s, "turns_held", m.turns_held);
    s += "\"units\":[";
    for (size_t i = 0; i < m.units.size(); ++i) {
        const auto& u = m.units[i];
        if (i) s += ',';
        s += '{';
        kv(s, "cx", u.cx), kv(s, "cy", u.cy), kv(s, "hp", u.hp), kv(s, "ap", u.ap), kv(s, "alive", u.flags & 1), kv(s, "armed", (u.flags >> 1) & 1, false);
        s += '}';
    }
    s += "],\"intruders\":[";
    for (size_t i = 0; i < m.intruders.size(); ++i) {
        const auto& e = m.intruders[i];
        if (i) s += ',';
        s += '{';
        kv(s, "id", e.id), kv(s, "cx", e.cx), kv(s, "cy", e.cy, false);
        s += '}';
    }
    s += "],\"hits\":[";
    for (size_t i = 0; i < m.hits.size(); ++i) {
        const auto& h = m.hits[i];
        if (i) s += ',';
        s += '{';
        kv(s, "unit", h.unit), kv(s, "target", h.target), kv(s, "damage", h.damage), kv(s, "capped", h.flags & 1), kv(s, "overwatch", (h.flags >> 1) & 1, false);
        s += '}';
    }
    s += "]}";
    return s;
}

std::optional<PocketOrdersMsg> parse_pocket_orders(const Json& j) {
    auto unit = int_in(j, "unit", 0, pocket::kMaxUnits);
    const Json* list = j.find("orders");
    if (!unit || !list || !list->as_array() || list->as_array()->size() > size_t(pocket::kMaxOrders)) return std::nullopt;
    PocketOrdersMsg m;
    m.unit = uint8_t(*unit);
    for (const Json& o : *list->as_array()) {
        const Json* k = o.find("k");
        if (!o.is_object() || !k || !k->as_string()) return std::nullopt;
        pocket::Order out;
        if (*k->as_string() == "move") {
            auto x = int_in(o, "x", 0, pocket::kGrid - 1), y = int_in(o, "y", 0, pocket::kGrid - 1);
            if (!x || !y) return std::nullopt;
            out.kind = pocket::OrderKind::kMove, out.cx = uint8_t(*x), out.cy = uint8_t(*y);
        } else if (*k->as_string() == "attack") {
            auto id = int_in(o, "id", 0, 65535);
            if (!id) return std::nullopt;
            out.kind = pocket::OrderKind::kAttack, out.target = uint16_t(*id);
        } else if (*k->as_string() == "overwatch") {
            out.kind = pocket::OrderKind::kOverwatch;
        } else {
            return std::nullopt;
        }
        m.orders.push_back(out);
    }
    return m;
}

}  // namespace gorgo::game::bridge
