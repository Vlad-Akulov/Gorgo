#include "behavior.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>

namespace gorgo::wander {
namespace {

// ---------------------------------------------------------------- JSON ----
// Minimal strict parser: RFC 8259 grammar, no comments, no trailing commas,
// no trailing garbage, duplicate object keys rejected, depth-limited.
struct JV {
    enum Type { kNull, kBool, kNum, kStr, kArr, kObj } t = kNull;
    bool b = false;
    double n = 0;
    std::string s;
    std::vector<JV> a;
    // Object members as two parallel vectors: std::pair<std::string, JV> would need JV complete here.
    std::vector<std::string> ok;
    std::vector<JV> ov;
    const JV* get(const std::string& k) const {
        for (size_t i = 0; i < ok.size(); ++i) if (ok[i] == k) return &ov[i];
        return nullptr;
    }
};

constexpr int kMaxDepth = 64;

class Parser {
public:
    explicit Parser(const std::string& s) : s_(s) {}
    bool parse(JV& out, std::string& err) {
        if (!value(out, 0) ) { err = err_ + " at offset " + std::to_string(pos_); return false; }
        ws();
        if (pos_ != s_.size()) { err = "trailing garbage at offset " + std::to_string(pos_); return false; }
        return true;
    }
private:
    const std::string& s_;
    size_t pos_ = 0;
    std::string err_;
    bool fail(const char* m) { err_ = m; return false; }
    void ws() { while (pos_ < s_.size() && (s_[pos_] == ' ' || s_[pos_] == '\t' || s_[pos_] == '\n' || s_[pos_] == '\r')) ++pos_; }
    bool lit(const char* w) {
        size_t n = std::char_traits<char>::length(w);
        if (s_.compare(pos_, n, w) != 0) return false;
        pos_ += n;
        return true;
    }
    bool value(JV& v, int depth) {
        if (depth > kMaxDepth) return fail("nesting too deep");
        ws();
        if (pos_ >= s_.size()) return fail("unexpected end of input");
        char c = s_[pos_];
        if (c == '{') return object(v, depth);
        if (c == '[') return array(v, depth);
        if (c == '"') { v.t = JV::kStr; return string(v.s); }
        if (c == 't') { v.t = JV::kBool; v.b = true; return lit("true") || fail("bad literal"); }
        if (c == 'f') { v.t = JV::kBool; v.b = false; return lit("false") || fail("bad literal"); }
        if (c == 'n') { v.t = JV::kNull; return lit("null") || fail("bad literal"); }
        return number(v);
    }
    bool number(JV& v) {
        size_t st = pos_;
        if (pos_ < s_.size() && s_[pos_] == '-') ++pos_;
        if (pos_ >= s_.size()) return fail("bad number");
        if (s_[pos_] == '0') ++pos_;
        else if (s_[pos_] >= '1' && s_[pos_] <= '9') { while (pos_ < s_.size() && isdigit((unsigned char)s_[pos_])) ++pos_; }
        else return fail("unexpected character");
        if (pos_ < s_.size() && s_[pos_] == '.') {
            ++pos_;
            size_t d = pos_;
            while (pos_ < s_.size() && isdigit((unsigned char)s_[pos_])) ++pos_;
            if (d == pos_) return fail("bad number");
        }
        if (pos_ < s_.size() && (s_[pos_] == 'e' || s_[pos_] == 'E')) {
            ++pos_;
            if (pos_ < s_.size() && (s_[pos_] == '+' || s_[pos_] == '-')) ++pos_;
            size_t d = pos_;
            while (pos_ < s_.size() && isdigit((unsigned char)s_[pos_])) ++pos_;
            if (d == pos_) return fail("bad number");
        }
        std::string tok = s_.substr(st, pos_ - st);
        v.t = JV::kNum;
        v.n = std::strtod(tok.c_str(), nullptr);
        if (!std::isfinite(v.n)) return fail("number out of range");
        return true;
    }
    static void utf8(std::string& o, uint32_t cp) {
        if (cp < 0x80) o += char(cp);
        else if (cp < 0x800) { o += char(0xC0 | (cp >> 6)); o += char(0x80 | (cp & 0x3F)); }
        else if (cp < 0x10000) { o += char(0xE0 | (cp >> 12)); o += char(0x80 | ((cp >> 6) & 0x3F)); o += char(0x80 | (cp & 0x3F)); }
        else { o += char(0xF0 | (cp >> 18)); o += char(0x80 | ((cp >> 12) & 0x3F)); o += char(0x80 | ((cp >> 6) & 0x3F)); o += char(0x80 | (cp & 0x3F)); }
    }
    bool hex4(uint32_t& u) {
        if (pos_ + 4 > s_.size()) return fail("bad \\u escape");
        u = 0;
        for (int i = 0; i < 4; ++i) {
            char c = s_[pos_++];
            u <<= 4;
            if (c >= '0' && c <= '9') u |= uint32_t(c - '0');
            else if (c >= 'a' && c <= 'f') u |= uint32_t(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') u |= uint32_t(c - 'A' + 10);
            else return fail("bad \\u escape");
        }
        return true;
    }
    bool string(std::string& out) {
        ++pos_;  // opening quote
        out.clear();
        while (true) {
            if (pos_ >= s_.size()) return fail("unterminated string");
            unsigned char c = (unsigned char)s_[pos_++];
            if (c == '"') return true;
            if (c < 0x20) return fail("control character in string");
            if (c != '\\') { out += char(c); continue; }
            if (pos_ >= s_.size()) return fail("unterminated string");
            char e = s_[pos_++];
            switch (e) {
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                case '/': out += '/'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                case 'u': {
                    uint32_t u;
                    if (!hex4(u)) return false;
                    if (u >= 0xD800 && u < 0xDC00) {
                        uint32_t lo;
                        if (s_.compare(pos_, 2, "\\u") != 0) return fail("lone surrogate");
                        pos_ += 2;
                        if (!hex4(lo)) return false;
                        if (lo < 0xDC00 || lo > 0xDFFF) return fail("bad surrogate pair");
                        u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00);
                    } else if (u >= 0xDC00 && u <= 0xDFFF) {
                        return fail("lone surrogate");
                    }
                    utf8(out, u);
                    break;
                }
                default: return fail("bad escape");
            }
        }
    }
    bool array(JV& v, int depth) {
        v.t = JV::kArr;
        ++pos_;
        ws();
        if (pos_ < s_.size() && s_[pos_] == ']') { ++pos_; return true; }
        while (true) {
            v.a.emplace_back();
            if (!value(v.a.back(), depth + 1)) return false;
            ws();
            if (pos_ >= s_.size()) return fail("unterminated array");
            if (s_[pos_] == ',') { ++pos_; continue; }
            if (s_[pos_] == ']') { ++pos_; return true; }
            return fail("expected , or ]");
        }
    }
    bool object(JV& v, int depth) {
        v.t = JV::kObj;
        ++pos_;
        ws();
        if (pos_ < s_.size() && s_[pos_] == '}') { ++pos_; return true; }
        while (true) {
            ws();
            if (pos_ >= s_.size() || s_[pos_] != '"') return fail("expected string key");
            std::string k;
            if (!string(k)) return false;
            for (auto& key : v.ok) if (key == k) return fail("duplicate key");
            ws();
            if (pos_ >= s_.size() || s_[pos_] != ':') return fail("expected :");
            ++pos_;
            v.ok.push_back(std::move(k));
            v.ov.emplace_back();
            if (!value(v.ov.back(), depth + 1)) return false;
            ws();
            if (pos_ >= s_.size()) return fail("unterminated object");
            if (s_[pos_] == ',') { ++pos_; continue; }
            if (s_[pos_] == '}') { ++pos_; return true; }
            return fail("expected , or }");
        }
    }
};

bool read_file(const std::string& path, std::string& out, std::string& err) {
    std::ifstream f(path, std::ios::binary);
    if (!f) { err = path + ": cannot open file"; return false; }
    std::ostringstream ss;
    ss << f.rdbuf();
    if (f.bad()) { err = path + ": read error"; return false; }
    out = ss.str();
    return true;
}

bool parse_file(const std::string& path, JV& out, std::string& err) {
    std::string text;
    if (!read_file(path, text, err)) return false;
    std::string perr;
    if (!Parser(text).parse(out, perr)) { err = path + ": invalid JSON: " + perr; return false; }
    return true;
}

// ------------------------------------------------------------ converters ----
struct Ctx {
    std::string where;  // "file: entity"
    std::string* err;
    bool bad(const std::string& m) const { if (err && err->empty()) *err = where + ": " + m; return false; }
};

bool num_field(const Ctx& c, const JV& o, const char* k, const char* path, double& v) {
    const JV* f = o.get(k);
    if (!f) return c.bad(std::string("missing ") + path + k);
    if (f->t != JV::kNum) return c.bad(std::string(path) + k + " must be a number");
    v = f->n;
    return true;
}

// Number -> non-negative hundredths as uint32.
bool cs_field(const Ctx& c, const JV& o, const char* k, const char* path, uint32_t& out) {
    double d;
    if (!num_field(c, o, k, path, d)) return false;
    auto h = to_hundredths(d);
    if (!h || *h < 0 || *h > int64_t(UINT32_MAX)) return c.bad(std::string(path) + k + " out of range");
    out = uint32_t(*h);
    return true;
}

template <class E, size_t N>
bool enum_field(const Ctx& c, const JV& o, const char* k, const char* const (&names)[N], E& out) {
    const JV* f = o.get(k);
    if (!f) return c.bad(std::string("missing ") + k);
    if (f->t != JV::kStr) return c.bad(std::string(k) + " must be a string");
    for (size_t i = 0; i < N; ++i)
        if (f->s == names[i]) { out = E(i); return true; }
    return c.bad(std::string("bad ") + k + " '" + f->s + "'");
}

const char* const kTierNames[] = {"legend", "heroic", "minor", "common"};
const char* const kGaitNames[] = {"biped", "quadruped", "serpent", "winged", "hover", "stationary", "multi_headed", "swimmer"};
const char* const kAttackNames[] = {"melee", "ranged", "charge", "stomp", "breath", "none"};
const char* const kWaterNames[] = {"none", "shore", "sea"};

bool str_list(const Ctx& c, const JV& o, const char* k, std::vector<std::string>& out) {
    const JV* f = o.get(k);
    if (!f || f->t != JV::kArr || f->a.empty()) return c.bad(std::string("habitat.") + k + " must be a non-empty list");
    for (auto& e : f->a) {
        if (e.t != JV::kStr) return c.bad(std::string("habitat.") + k + " entries must be strings");
        out.push_back(e.s);
    }
    return true;
}

bool parse_entry(const Ctx& c, const std::string& name, const JV& e, MonsterBehavior& m) {
    if (e.t != JV::kObj) return c.bad("entry is not an object");
    m.name = name;
    if (!enum_field(c, e, "tier", kTierNames, m.tier)) return false;
    if (!enum_field(c, e, "gait", kGaitNames, m.gait)) return false;

    const JV* h = e.get("habitat");
    if (!h || h->t != JV::kObj) return c.bad("missing habitat object");
    if (!str_list(c, *h, "terrain", m.terrain) || !str_list(c, *h, "regions", m.regions)) return false;
    if (!enum_field(c, *h, "water", kWaterNames, m.water)) return false;
    const JV* noc = h->get("nocturnal");
    if (!noc || noc->t != JV::kBool) return c.bad("habitat.nocturnal must be bool");
    m.nocturnal = noc->b;

    const JV* g = e.get("group");
    if (!g || g->t != JV::kObj) return c.bad("missing group object");
    double gmin, gmax;
    if (!num_field(c, *g, "min", "group.", gmin) || !num_field(c, *g, "max", "group.", gmax)) return false;
    if (gmin != std::floor(gmin) || gmax != std::floor(gmax) || gmin < 1 || gmax < gmin || gmax > 1000)
        return c.bad("group min/max must be ints with 1 <= min <= max <= 1000");
    m.group_min = uint32_t(gmin);
    m.group_max = uint32_t(gmax);
    const JV* fl = g->get("flock");
    if (!fl || fl->t != JV::kBool) return c.bad("group.flock must be bool");
    m.flock = fl->b;

    const JV* sp = e.get("speed_mps");
    if (!sp || sp->t != JV::kObj) return c.bad("missing speed_mps object");
    if (!cs_field(c, *sp, "patrol", "speed_mps.", m.patrol_cmps) ||
        !cs_field(c, *sp, "chase", "speed_mps.", m.chase_cmps) ||
        !cs_field(c, *sp, "return", "speed_mps.", m.return_cmps))
        return false;
    m.anchored = m.patrol_cmps == 0;

    const JV* ag = e.get("aggro");
    if (!ag || ag->t != JV::kObj) return c.bad("missing aggro object");
    if (!cs_field(c, *ag, "aggro_m", "aggro.", m.aggro.aggro_radius_cm) ||
        !cs_field(c, *ag, "leash_m", "aggro.", m.aggro.leash_radius_cm) ||
        !cs_field(c, *ag, "tether_m", "aggro.", m.aggro.tether_radius_cm) ||
        !cs_field(c, *ag, "reaggro_m", "aggro.", m.aggro.reaggro_radius_cm) ||
        !cs_field(c, *ag, "melee_m", "aggro.", m.aggro.melee_radius_cm))
        return false;
    m.aggro.snap_radius_cm = kSnapRadiusCm;
    m.aggro.chase_speed_cmps = m.chase_cmps;
    m.aggro.return_speed_cmps = m.return_cmps;

    const JV* ps = e.get("pause_s");
    if (!ps) return c.bad("missing pause_s");
    auto pause = [&](const JV& v, uint32_t& out) {
        if (v.t != JV::kNum) return c.bad("pause_s must be a number or [min, max]");
        auto q = to_hundredths(v.n);
        if (!q || *q < 0 || *q > int64_t(1) << 31) return c.bad("pause_s out of range");
        out = uint32_t(*q);
        return true;
    };
    if (ps->t == JV::kArr) {
        if (ps->a.size() != 2) return c.bad("pause_s range must have 2 entries");
        if (!pause(ps->a[0], m.pause_min_cs) || !pause(ps->a[1], m.pause_max_cs)) return false;
        if (m.pause_min_cs > m.pause_max_cs) return c.bad("pause_s min > max");
    } else {
        if (!pause(*ps, m.pause_min_cs)) return false;
        m.pause_max_cs = m.pause_min_cs;
    }

    const JV* at = e.get("attack");
    if (!at || at->t != JV::kObj) return c.bad("missing attack object");
    if (!enum_field(c, *at, "kind", kAttackNames, m.attack.kind)) return false;
    uint32_t dmg;
    if (!cs_field(c, *at, "range_m", "attack.", m.attack.range_cm) ||
        !cs_field(c, *at, "windup_s", "attack.", m.attack.windup_cs) ||
        !cs_field(c, *at, "cooldown_s", "attack.", m.attack.cooldown_cs) ||
        !cs_field(c, *at, "damage", "attack.", dmg))
        return false;
    m.attack.damage = dmg / 100;  // damage is a plain number; to_hundredths/100 keeps ints exact
    if (m.attack.kind != AttackKind::kNone && m.attack.damage == 0) return c.bad("attack.damage must be > 0 unless kind is none");

    double hp;
    if (!num_field(c, e, "health", "", hp)) return false;
    if (hp != std::floor(hp) || hp <= 0 || hp > 4e9) return c.bad("health must be a positive integer");
    m.health = uint32_t(hp);

    if (m.anchored) {
        if (m.aggro.aggro_radius_cm == 0) return c.bad("anchored monster needs aggro_m > 0 (zone radius)");
    } else {
        // Same clauses as the server will apply to the real route.
        RouteConfig rc;
        rc.points = {{0, 0}, {1000, 0}};
        rc.speed_cmps = m.patrol_cmps;
        RouteError re;
        auto r = Route::make(rc, &re);
        if (!r) return c.bad("patrol speed out of range (0 < v <= 1000 m/s)");
        if (!valid(m.aggro, *r)) return c.bad("aggro/speeds fail valid(AggroConfig, Route)");
    }
    return true;
}

const char* route_error_name(RouteError e) {
    switch (e) {
        case RouteError::kOk: return "ok";
        case RouteError::kTooFewPoints: return "too few points";
        case RouteError::kTooManyPoints: return "too many points";
        case RouteError::kOutOfRange: return "coordinate out of range";
        case RouteError::kZeroLengthSegment: return "zero-length segment";
        case RouteError::kBadSpeed: return "bad speed";
        case RouteError::kBadTickHz: return "bad tick rate";
        case RouteError::kBadPause: return "bad pause";
    }
    return "unknown";
}

}  // namespace

std::optional<int64_t> to_hundredths(double x) {
    if (!std::isfinite(x) || std::fabs(x) > 1e7) return std::nullopt;
    return int64_t(std::llround(x * 100.0));  // llround: half away from zero
}

const char* tier_name(Tier t) { return kTierNames[size_t(t)]; }
const char* gait_name(Gait g) { return kGaitNames[size_t(g)]; }
const char* attack_name(AttackKind k) { return kAttackNames[size_t(k)]; }

bool load_behavior_dir(const std::string& dir, std::map<std::string, MonsterBehavior>& out, std::string* err) {
    std::string e;
    namespace fs = std::filesystem;
    std::vector<fs::path> files;
    std::error_code ec;
    if (!fs::is_directory(dir, ec)) {
        if (err) *err = dir + ": not a directory";
        return false;
    }
    for (auto& de : fs::directory_iterator(dir, ec)) {
        std::string fn = de.path().filename().string();
        if (de.is_regular_file() && fn.rfind("monsters_", 0) == 0 && de.path().extension() == ".json") files.push_back(de.path());
    }
    if (ec) { if (err) *err = dir + ": " + ec.message(); return false; }
    std::sort(files.begin(), files.end());
    if (files.empty()) {
        if (err) *err = dir + ": no monsters_*.json files";
        return false;
    }
    std::map<std::string, MonsterBehavior> res;
    std::map<std::string, std::string> owner;
    for (auto& p : files) {
        JV root;
        std::string fname = p.filename().string();
        if (!parse_file(p.string(), root, e)) { if (err) *err = e; return false; }
        if (root.t != JV::kObj) { if (err) *err = fname + ": top level must be an object"; return false; }
        for (size_t i = 0; i < root.ok.size(); ++i) {
            const std::string& key = root.ok[i];
            const JV& val = root.ov[i];
            if (owner.count(key)) {
                if (err) *err = fname + ": " + key + ": duplicate (also in " + owner[key] + ")";
                return false;
            }
            owner[key] = fname;
            Ctx c{fname + ": " + key, &e};
            MonsterBehavior m;
            if (!parse_entry(c, key, val, m)) { if (err) *err = e; return false; }
            res.emplace(key, std::move(m));
        }
    }
    out = std::move(res);
    return true;
}

namespace {

bool point_cm(const JV& v, Point& p) {
    if (v.t != JV::kArr || v.a.size() != 2 || v.a[0].t != JV::kNum || v.a[1].t != JV::kNum) return false;
    auto x = to_hundredths(v.a[0].n), y = to_hundredths(v.a[1].n);
    if (!x || !y || std::abs(*x) > kCoordLimit || std::abs(*y) > kCoordLimit) return false;
    p = {int32_t(*x), int32_t(*y)};
    return true;
}

}  // namespace

bool plan_spawns(const std::string& map_json_path, const std::map<std::string, MonsterBehavior>& behaviors,
                 uint64_t seed, SpawnPlan& out, std::string* err) {
    std::string e;
    JV root;
    if (!parse_file(map_json_path, root, e)) { if (err) *err = e; return false; }
    const JV* mons = root.t == JV::kObj ? root.get("monsters") : nullptr;
    if (!mons || mons->t != JV::kArr) { if (err) *err = map_json_path + ": missing 'monsters' array"; return false; }
    if (mons->a.size() > 65534) { if (err) *err = map_json_path + ": too many monsters"; return false; }

    SpawnPlan plan;
    for (size_t idx = 0; idx < mons->a.size(); ++idx) {
        const JV& m = mons->a[idx];
        auto fail = [&](const std::string& why) {
            if (err) *err = map_json_path + ": monsters[" + std::to_string(idx) + "]: " + why;
            return false;
        };
        if (m.t != JV::kObj) return fail("not an object");
        auto sfield = [&](const char* k) -> std::string {
            const JV* f = m.get(k);
            return f && f->t == JV::kStr ? f->s : std::string();
        };
        std::string id = sfield("id"), species = sfield("species"), layer = sfield("layer"), home = sfield("home");
        if (id.empty() || species.empty()) return fail("missing id/species");
        const std::string label = id + " (" + species + ")";
        const uint16_t agent_id = uint16_t(idx + 1);
        const JV* route = m.get("route");
        const JV* position = m.get("position");
        const JV* bf = m.get("behavior");
        if (!bf || bf->t != JV::kStr || bf->s.empty()) return fail(label + ": missing 'behavior' field");
        auto bit = behaviors.find(bf->s);
        if (bit == behaviors.end()) return fail(label + ": unknown behavior '" + bf->s + "'");
        const MonsterBehavior* b = &bit->second;

        if (layer == "labyrinth" || home == "labyrinth") {
            Point p;
            if (!position || !point_cm(*position, p)) return fail(label + ": labyrinth monster needs a valid position");
            plan.labyrinth.push_back({agent_id, id, species, b->name, p, *b, true});
            continue;
        }

        if (!route) {
            Point p;
            if (!position || !point_cm(*position, p)) return fail(label + ": monster without a route needs a valid position");
            if (!b->anchored) {
                // Position-only mobile monster: a lair it wanders around within its tether radius.
                uint64_t lseed = splitmix64(seed ^ splitmix64(uint64_t(agent_id) * 0x9E3779B97F4A7C15ull));
                plan.lairs.push_back({agent_id, id, species, b->name, layer, p, b->aggro.tether_radius_cm, lseed, *b});
                continue;
            }
            plan.zones.push_back({agent_id, id, species, b->name, layer, p, b->aggro.aggro_radius_cm, *b});
            continue;
        }

        if (b->anchored) return fail(label + ": has a route but behavior '" + b->name + "' is anchored (patrol speed 0)");
        const JV* closed = m.get("route_closed");
        if (closed && !(closed->t == JV::kBool && closed->b)) return fail(label + ": only closed routes are supported");
        if (route->t != JV::kArr) return fail(label + ": route must be an array");

        SpawnSpec s;
        s.agent_id = agent_id;
        s.map_id = id;
        s.species = species;
        s.behavior_name = b->name;
        s.behavior = *b;
        s.aggro = b->aggro;
        for (auto& pv : route->a) {
            Point p;
            if (!point_cm(pv, p)) return fail(label + ": bad route waypoint");
            s.route_cfg.points.push_back(p);
        }
        s.route_cfg.speed_cmps = b->patrol_cmps;
        s.route_cfg.tick_hz = kSpawnTickHz;
        // Per-monster seed: independent of array order changes elsewhere only via agent_id.
        s.seed = splitmix64(seed ^ splitmix64(uint64_t(agent_id) * 0x9E3779B97F4A7C15ull));
        // A monster with a canonical `seed` string in map.json uses the shared per-match scheme
        // (splitmix64(base ^ match_seed), `seed` here being the match seed): that is the value the Godot
        // client derives from the welcome's match seed, so server and client walk the same route.
        if (const JV* ms = m.get("seed")) {
            bool seed_ok = false;
            uint64_t base = ms->t == JV::kStr ? parse_seed(ms->s, &seed_ok) : 0;
            if (!seed_ok) return fail(label + ": 'seed' must be a canonical decimal u64 string");
            s.seed = effective_route_seed(base, seed);
        }
        auto ticks = [](uint32_t cs) { return uint32_t((uint64_t(cs) * kSpawnTickHz + 50) / 100); };
        uint32_t lo = ticks(b->pause_min_cs), hi = ticks(b->pause_max_cs);
        if (lo == hi) {
            s.route_cfg.pause_ticks = lo;
        } else {
            // Seeded per-waypoint pause in [lo, hi].
            for (size_t i = 0; i < s.route_cfg.points.size(); ++i)
                s.route_cfg.pause_per_waypoint.push_back(lo + uint32_t(splitmix64(s.seed + 0x51ED + i) % (uint64_t(hi - lo) + 1)));
        }
        RouteError re = RouteError::kOk;
        s.route = Route::make(s.route_cfg, &re);
        if (!s.route) return fail(label + ": invalid route: " + route_error_name(re));
        if (!valid(s.aggro, *s.route)) return fail(label + ": valid(AggroConfig, Route) failed");

        const JV* si = m.get("start_index");
        if (!si || (si->t == JV::kStr && si->s == "seeded")) {
            s.start_index = s.route->start_index(s.seed);
        } else if (si->t == JV::kNum && si->n >= 0 && si->n == std::floor(si->n) && si->n < double(s.route->waypoint_count())) {
            s.start_index = uint16_t(si->n);
            // An explicit start is expressed by shifting the seed until start_index matches.
            // Seeds are only consumed through Route::start_index, so search deterministically.
            uint64_t cand = s.seed;
            for (uint64_t i = 0; s.route->start_index(cand) != s.start_index; ++i) cand = splitmix64(s.seed + i + 1);
            s.seed = cand;
        } else {
            return fail(label + ": start_index must be \"seeded\" or a valid waypoint index");
        }
        plan.spawns.push_back(std::move(s));
    }
    out = std::move(plan);
    return true;
}

bool load_ground_mask(const std::string& map_json_path, GroundKind kind, GroundMask& out, std::string* err) {
    std::string e;
    JV root;
    auto fail = [&](const std::string& why) {
        if (err) *err = map_json_path + ": " + why;
        return false;
    };
    if (!parse_file(map_json_path, root, e)) { if (err) *err = e; return false; }
    if (root.t != JV::kObj) return fail("not an object");
    const JV* size = root.get("size_tiles");
    const JV* tile_m = root.get("tile_m");
    const JV* types = root.get("terrain_types");
    const JV* layers = root.get("layers");
    const JV* tl = layers && layers->t == JV::kObj ? layers->get("terrain") : nullptr;
    const JV* file = tl && tl->t == JV::kObj ? tl->get("file") : nullptr;
    if (!size || size->t != JV::kArr || size->a.size() != 2 || size->a[0].t != JV::kNum || size->a[1].t != JV::kNum ||
        !tile_m || tile_m->t != JV::kNum || !types || types->t != JV::kArr || !file || file->t != JV::kStr)
        return fail("not a layered map (needs size_tiles, tile_m, terrain_types, layers.terrain.file)");
    const double w = size->a[0].n, h = size->a[1].n, tm = tile_m->n;
    if (w < 1 || h < 1 || w > 4096 || h > 4096 || w != std::floor(w) || h != std::floor(h) || tm < 1 || tm > 1000 ||
        tm != std::floor(tm))
        return fail("bad size_tiles / tile_m");
    std::vector<uint8_t> allowed(256, 0);
    for (const JV& t : types->a) {
        const JV* id = t.t == JV::kObj ? t.get("id") : nullptr;
        const JV* wk = t.t == JV::kObj ? t.get("walkable") : nullptr;
        const JV* sl = t.t == JV::kObj ? t.get("sailable") : nullptr;
        if (!id || id->t != JV::kNum || id->n < 0 || id->n > 255 || !wk || wk->t != JV::kBool || !sl || sl->t != JV::kBool)
            return fail("bad terrain_types entry");
        allowed[size_t(id->n)] = kind == GroundKind::kSea ? sl->b : (wk->b && !sl->b);
    }
    const std::string name = file->s;
    if (name.empty() || name.find('/') != std::string::npos || name.find('\\') != std::string::npos || name.find("..") != std::string::npos)
        return fail("terrain file must be a plain relative name");
    std::string bytes;
    auto dir = std::filesystem::path(map_json_path).parent_path();
    if (!read_file((dir / name).string(), bytes, e)) { if (err) *err = e; return false; }
    if (bytes.size() != size_t(w) * size_t(h)) return fail("terrain file length does not match size_tiles");
    GroundMask m;
    m.width = int32_t(w);
    m.height = int32_t(h);
    m.tile_cm = int32_t(tm * 100);
    m.ok.resize(bytes.size());
    for (size_t i = 0; i < bytes.size(); ++i) m.ok[i] = allowed[uint8_t(bytes[i])];
    out = std::move(m);
    return true;
}

std::optional<LairWander> make_lair(const LairSpec& spec, const GroundMask* ground, std::string* err) {
    LairConfig c;
    c.center = spec.pos;
    c.radius_cm = spec.wander_radius_cm;
    c.speed_cmps = spec.behavior.patrol_cmps;
    c.tick_hz = kSpawnTickHz;
    c.pause_ticks = (spec.behavior.pause_min_cs * kSpawnTickHz + 50) / 100;
    c.ground = ground;
    LairError le = LairError::kOk;
    auto w = LairWander::make(c, &le);
    if (!w && err) *err = spec.map_id + ": invalid lair config (error " + std::to_string(int(le)) + ")";
    return w;
}

}  // namespace gorgo::wander
