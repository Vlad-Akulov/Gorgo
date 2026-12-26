// The bot Spartan (bots.h): what he goes after, how he fights, shops and walks the Labyrinth.
#include "gorgo/game/bots.h"
#include "gorgo/game/maze_host.h"
#include <tuple>
#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>
#include "bot_util.h"
#include "sim_tuning.h"
#include "gorgo/game/weapons.h"

namespace gorgo::game {

// ---- Sparta: take ground, plant, fight what comes ----------------------------------

namespace {
// What the Spartan would like from the shop, in order. Tried every second while standing at it; the server refuses what is
// locked, maxed or too dear.
const uint32_t kSpartanWishes[] = {21, 1, 4, 2, 22, 3, 5, 7, 8, 9, 6, 23};  // weapon 1, hero hp, armor, javelin damage, weapon 2, ...
// Which city a bot Spartan would sell to (the one behind on Kleos, unless only the other can take the goods); kSpectator
// when neither can.
Faction buyer_of(const Sim& sim, bool bars) {
    const Faction behind = sim.kleos(Faction::Thebes) <= sim.kleos(Faction::Athens) ? Faction::Thebes : Faction::Athens;
    const Faction ahead = behind == Faction::Thebes ? Faction::Athens : Faction::Thebes;
    for (const bool safe_only : {true, false})  // a city that offers safe passage pays more
    for (const Faction f : {behind, ahead})
        for (size_t i = 0; i < sim.player_count(); ++i) {
            const Player& c = *sim.player(uint8_t(i));
            if (c.faction != f || (safe_only && !sim.offers_conduct(uint8_t(i)))) continue;
            if (bars ? c.bronze >= sim.config().adamant.price : c.bronze >= sim.config().tannery.pelt_price && c.gear + c.pelts < sim.config().tannery.max_gear + sim.config().tannery.spare_pelts) return f;
        }
    return Faction::Spectator;
}
// How far a walker setting off that way really gets: water and buildings stop him, though nothing is stopped from being
// seen across them, so ray_distance will not do for feet.
float run_along(const GameMap& map, Vec2 from, Vec2 way, float length) {
    return tuning::dot(map.move_and_slide(from, way * length, tuning::kHeroRadius) - from, way);
}
// The way to get out of something's reach: straight `away`, else the nearest way round to it that is open. With none
// open, whichever gets furthest.
Vec2 escape_way(const GameMap& map, Vec2 from, Vec2 away) {
    const float base = std::atan2(away.y, away.x);
    Vec2 best = away;
    float most = -1.0f;
    for (const float turn : {0.0f, 0.6f, -0.6f, 1.2f, -1.2f, 1.9f, -1.9f, 2.6f, -2.6f}) {
        const Vec2 way{std::cos(base + turn), std::sin(base + turn)};
        const float got = run_along(map, from, way, 9.0f);
        if (got >= 8.5f) return way;
        if (got > most) most = got, best = way;
    }
    return best;
}
// The way to take instead of `way` so as to pass `danger` by at `radius`, not walk into it: along its edge, on the side
// nearer `goal`, else the other. `way` itself if it leads clear, or if neither side is open.
Vec2 way_past(const GameMap& map, Vec2 from, Vec2 way, Vec2 goal, Vec2 danger, float radius) {
    const float far = distance(from, danger);
    if (far < 0.1f || far > radius + 6.0f) return way;
    const float share = std::clamp(tuning::dot(danger - from, way), 0.0f, distance(from, goal));
    if (distance(from + way * share, danger) >= radius - 1.0f) return way;
    const Vec2 out = (from - danger) * (1.0f / far);
    Vec2 round{-out.y, out.x};
    if (tuning::dot(round, goal - danger) < 0) round = round * -1.0f;
    for (const Vec2 side : {round, round * -1.0f}) {
        const Vec2 bent = normalized(side + out * std::clamp((radius - far) / 4.0f, -0.5f, 1.0f));
        if (run_along(map, from, bent, 6.0f) >= 5.5f) return bent;
    }
    return way;
}
// A step `way` while facing `face`: the movement keys are read against the way he looks.
void step_facing(HeroInput& in, Vec2 face, Vec2 way) {
    const Vec2 f = normalized(face), right{-f.y, f.x};
    in.yaw = yaw_for(f);
    in.move_y = int8_t(std::lround(127.0f * std::clamp(tuning::dot(way, f), -1.0f, 1.0f)));
    in.move_x = int8_t(std::lround(127.0f * std::clamp(tuning::dot(way, right), -1.0f, 1.0f)));
}
constexpr float kDashFromM = 16.0f;   // chasers this near are worth a dash
constexpr float kShootBackM = 30.0f;  // and this near a javelin over the shoulder
// Enemy fighters within `range` of a spot, and their middle.
int crowd_at(const Sim& sim, Vec2 at, float range, Vec2* middle = nullptr, const Hero* spared = nullptr) {
    int n = 0;
    Vec2 sum{0, 0};
    for (const auto& [id, u] : sim.units())
        if (u.hp > 0 && is_fighter(u.kind) && distance(u.pos, at) < range && !(spared && sim.friendly(u.owner, spared->owner))) ++n, sum = sum + u.pos;
    if (n > 0 && middle) *middle = sum * (1.0f / float(n));
    return n;
}
// When raids happen and how hard he presses one.
constexpr float kRaidAfterS = 300.0f;    // none in the opening minutes
constexpr double kRaidRestS = 150.0;     // between raids, and up to a minute more
constexpr double kRaidLastsS = 60.0;
constexpr int kRaidStartPct = 80, kRaidLeavePct = 60;  // of his full health
constexpr int kRaidMayStand = 2, kRaidFlees = 4;       // fighters by the building: to set out, and to give up
constexpr float kRaidStandoffM = 20.0f, kRaidWatchM = 20.0f;  // and how near a building its defence counts
constexpr size_t kRaidSpares = 2;        // a city this low on buildings is left what it has
constexpr int kRaidBehindFrom = 60;      // Spartan Kleos from which a city with under half of it counts as far behind
// The city's people who would fight him, within `radius` of a place.
int defenders(const Sim& sim, Vec2 at, float radius, uint8_t owner) {
    int n = 0;
    for (const auto& [id, u] : sim.units())
        n += u.hp > 0 && u.owner == owner && is_fighter(u.kind) && distance(u.pos, at) < radius;
    return n;
}
// How many of a city's finished towers reach a place.
int towers_over(const Sim& sim, Vec2 at, uint8_t owner) {
    int n = 0;
    for (const auto& [id, t] : sim.buildings())
        n += t.kind == BuildingKind::Tower && t.hp > 0 && t.build_left <= 0 && t.owner == owner && distance(t.pos, at) < sim.config().tower.range + 2.0f;
    return n;
}
// How far a goods errand feels: the walk, plus a long detour for every fighter standing about there.
float risk(const Sim& sim, Vec2 to, Vec2 from) { return distance(to, from) + 12.0f * float(crowd_at(sim, to, 30.0f)); }
// Ground an enemy tower shoots over: no errand there is worth it.
bool covered(const Sim& sim, Vec2 at, uint8_t player) {
    for (const auto& [id, b] : sim.buildings())
        if (b.kind == BuildingKind::Tower && b.hp > 0 && b.build_left <= 0 && sim.hostile(b.owner, player) && distance(b.pos, at) < sim.config().tower.range + 4.0f) return true;
    return false;
}
}  // namespace

// Getting away from a crowd: he dashes (a jump and a bash together) whenever that is ready and they are close, and
// between dashes runs facing back at the nearest of them, throwing as he goes. He is no slower backwards.
void Bot::fighting_retreat(Sim& sim, uint8_t player, const Hero& h, Vec2 way, HeroInput& in) {
    const GameMap& map = sim.map();
    const Unit* mark = nullptr;     // the nearest a javelin can hurt
    float near = 1e30f, open = kShootBackM;
    for (const auto& [id, u] : sim.units()) {
        if (u.hp <= 0 || !is_fighter(u.kind) || sim.friendly(u.owner, player) || sim.truce_holds(player, u.owner)) continue;
        const float d = distance(u.pos, h.pos);
        near = std::min(near, d);
        if (d < open && !sim.shielded(u) && !sim.untouchable(u) && map.ray_distance(h.pos, normalized(u.pos - h.pos), d) >= d - 0.5f) open = d, mark = &u;
    }
    const bool grounded = h.z <= map.ground_height(h.pos) + 0.05f;
    const bool dash = grounded && h.bash_cd <= 0 && !h.bash_held && near < kDashFromM && run_along(map, h.pos, way, 6.0f) >= 4.0f;
    if (dash || h.dash_left > 0 || !mark) {  // a dash goes the way he faces
        step_facing(in, way, way);
        if (dash) in.buttons = kBtnJump | kBtnBash;
        return;
    }
    const float flight = std::min(1.0f, open / 60.0f);
    Vec2 aim_at = mark->pos;
    if (mark->moving) aim_at = aim_at + Vec2{std::cos(mark->heading), std::sin(mark->heading)} * (sim.pace_of(*mark) * flight * 0.9f);
    const Vec2 to = aim_at - h.pos;
    const float drop = std::max(0.0f, 0.5f * 9.0f * flight * flight - 0.4f);
    in.pitch = int16_t(std::clamp(std::atan2(drop, std::max(1.0f, length(to))) * (32767.0f / 1.5707963f), 0.0f, 12000.0f));
    const float ang = std::atan2(to.y, to.x) + aim_error_;
    step_facing(in, {std::cos(ang), std::sin(ang)}, way);
    if (h.draw < kBowFull) in.buttons = kBtnFire;
}

void Bot::plan_raid(const Sim& sim, uint8_t player, const Hero& h) {
    const int full = sim.hero_max_hp(player);
    const float elapsed = sim.config().match_seconds - sim.seconds_left();
    const auto spared = [&](uint8_t owner) {  // friends, and a city already far behind
        const Player& p = *sim.player(owner);
        return sim.friendly(player, owner) || sim.friendly(owner, player) ||
               (sim.kleos(Faction::Sparta) >= kRaidBehindFrom && sim.kleos(p.faction) * 2 < sim.kleos(Faction::Sparta));
    };
    const auto standing = [&](uint8_t owner) {
        size_t n = 0;
        for (const auto& [id, b] : sim.buildings()) n += b.owner == owner && b.hp > 0 && b.kind != BuildingKind::Tower;
        return n;
    };
    if (raid_) {
        const auto it = sim.buildings().find(raid_);
        const bool over = it == sim.buildings().end() || it->second.hp <= 0 || clock_ > raid_until_ || h.hp * 100 < full * kRaidLeavePct ||
                          spared(it->second.owner) || sim.untouchable(it->second) || defenders(sim, it->second.pos, kRaidWatchM, it->second.owner) >= kRaidFlees;
        if (over) raid_ = 0, route_.clear(), raid_next_ = clock_ + kRaidRestS + 60.0 * double(unit(rng_));
        return;
    }
    const Player& me = *sim.player(player);
    bool armed = me.spent > 0;
    for (uint8_t fx : me.arsenal) armed |= fx != 0;
    if (!style_.raid || !armed || elapsed < kRaidAfterS || clock_ < raid_next_ || h.hp * 100 < full * kRaidStartPct || sim.wintering()) return;
    raid_next_ = clock_ + 10.0;  // nothing to be had now: look again shortly
    float best = 1e30f;
    for (const auto& [id, b] : sim.buildings()) {
        if (b.hp <= 0 || b.faction != Faction::Thebes || b.kind == BuildingKind::Tower || sim.untouchable(b) || spared(b.owner) || standing(b.owner) <= kRaidSpares) continue;
        const int guards = defenders(sim, b.pos, kRaidWatchM, b.owner);
        if (guards > kRaidMayStand) continue;
        // Shot from the spot with the fewest towers over it, as far back as a throw reaches well; one is the most he takes on.
        Vec2 from{};
        int towers = 99;
        float walk = 1e30f;
        for (const float out : {kRaidStandoffM + 14.0f, kRaidStandoffM + 7.0f, kRaidStandoffM})
            for (int k = 0; k < 16; ++k) {
                const float a = float(k) * kTwoPi / 16.0f;
                const Vec2 at = b.pos + Vec2{std::cos(a), std::sin(a)} * out;
                if (!sim.map().walkable(at) || sim.map().ray_distance(at, normalized(b.pos - at), out) < out - 2.5f) continue;
                if (sim.towers_guard(b, at)) continue;  // too far off to harm it
                const int over = towers_over(sim, at, b.owner);
                if (over < towers || (over == towers && distance(h.pos, at) < walk)) from = at, towers = over, walk = distance(h.pos, at);
            }
        if (towers > 1) continue;
        const float cost = distance(h.pos, from) + 200.0f * float(towers) + 40.0f * float(guards);
        if (cost < best) best = cost, raid_ = id, raid_from_ = from;
    }
    if (raid_) raid_until_ = clock_ + kRaidLastsS + double(distance(h.pos, raid_from_)) / 10.0, route_.clear();
}

// Walk to the spot, then knock the building down from it. False: something is on top of him, fight that first.
bool Bot::press_raid(Sim& sim, uint8_t player, const Hero& h, HeroInput& in) {
    const Building& b = sim.buildings().at(raid_);
    const GameMap& map = sim.map();
    const WeaponStats& w = weapon_stats(WeaponBase(h.weapon));
    const float d = distance(h.pos, b.pos);
    const bool there = w.melee ? d < w.reach + 1.5f
                               : d < kRaidStandoffM + 16.0f && distance(h.pos, raid_from_) < 4.0f && !sim.towers_guard(b, h.pos) && map.ray_distance(h.pos, normalized(b.pos - h.pos), d) >= d - 2.5f;
    if (there) {
        const Vec2 to = b.pos - h.pos;
        const float flight = d / std::max(1.0f, w.melee ? 60.0f : w.speed);
        const float drop = w.melee ? 0.0f : std::max(0.0f, 0.5f * w.gravity * flight * flight - 0.4f);
        in.pitch = int16_t(std::clamp(std::atan2(drop, std::max(1.0f, d)) * (32767.0f / 1.5707963f), 0.0f, 12000.0f));
        const float ang = std::atan2(to.y, to.x) + aim_error_ * 0.3f;
        in.yaw = yaw_for({std::cos(ang), std::sin(ang)});
        in.buttons = kBtnFire;
        if (clock_ > strafe_flip_) strafe_flip_ = clock_ + 0.3 + 0.4 * double(unit(rng_)), strafe_ = -strafe_;
        in.move_x = int8_t(90 * strafe_);
        if (w.melee && d > w.reach) in.move_y = 127;
    } else {
        const Vec2 goal = w.melee ? map.nearest_walkable(b.pos) : raid_from_;
        route_age_ += sim.dt();
        if (route_.empty() || route_index_ >= route_.size() || distance(route_goal_, goal) > 1.0f || route_age_ > 2.0) {
            route_ = map.find_path(h.pos, goal);
            route_index_ = 0, route_goal_ = goal, route_age_ = 0;
        }
        while (route_index_ < route_.size() && distance(h.pos, route_[route_index_]) < 1.2f) ++route_index_;
        const Vec2 next = route_index_ < route_.size() ? route_[route_index_] : goal;
        Vec2 way = normalized(next - h.pos);
        // Round a tower's reach rather than through it: along its edge until the straight way to the spot is clear of it.
        const float edge = sim.config().tower.range + 4.0f;
        const Vec2 straight = raid_from_ - h.pos;
        for (const auto& [tid, t] : sim.buildings()) {
            if (t.kind != BuildingKind::Tower || t.hp <= 0 || t.build_left > 0 || t.owner != b.owner) continue;
            const float far = distance(h.pos, t.pos);
            if (far < 0.1f || far > edge + 6.0f || distance(raid_from_, t.pos) < sim.config().tower.range) continue;
            const float share = std::clamp(tuning::dot(t.pos - h.pos, straight) / std::max(1.0f, tuning::dot(straight, straight)), 0.0f, 1.0f);
            if (distance(h.pos + straight * share, t.pos) >= edge - 3.0f) continue;
            const Vec2 out = (h.pos - t.pos) * (1.0f / far);
            Vec2 round{-out.y, out.x};
            if (tuning::dot(round, raid_from_ - t.pos) < 0) round = round * -1.0f;
            const Vec2 bent = normalized(round + out * std::clamp((edge - far) / 4.0f, -0.5f, 1.0f));
            if (run_along(map, h.pos, bent, 8.0f) >= 7.5f) way = bent;
            break;
        }
        in.yaw = yaw_for(way);
        in.move_y = 127;
    }
    sim.set_hero_input(player, in);
    return true;
}

// Where to go when nothing is in the way: the first of shop errands (spend, sell, loot), the relic and its delivery, shrines, the
// riddle stones, trade posts and beasts that is worth the walk. Fighting always comes first (think_sparta handles targets).
Bot::Plan Bot::choose_errand(const Sim& sim, uint8_t player, const Hero& h) const {
    const Player& p = *sim.player(player);
    const TradeConfig& t = sim.config().trade;
    Plan plan;
    if (sim.carried_kleos(player) > 0) return plan;  // Labyrinth Kleos on his back: nothing but home
    auto at = [&](Errand k, Vec2 pos, float reach, uint32_t id = 0) {
        plan.kind = k, plan.pos = pos, plan.reach = reach, plan.id = id;
    };
    const bool shop_ok = sim.shop().exists() && sim.shop_open();
    const bool scarce = sim.config().economy.scarce;
    // With every watch-fire burning only Thebes earn: put one out before anything else. The least guarded, then the
    // nearest, and one out of a tower's reach if there is one.
    if (sim.all_fires_lit() && h.hp * 100 >= sim.hero_max_hp(player) * 50) {
        const Beacon* fire = nullptr;
        float best = 1e30f;
        for (const Beacon& bc : sim.beacons()) {
            int fighters = 0;
            for (const auto& [uid, u] : sim.units()) fighters += u.hp > 0 && is_fighter(u.kind) && !sim.friendly(u.owner, player) && distance(u.pos, bc.pos) <= 16.0f;
            const float cost = float(fighters) * 40.0f + distance(bc.pos, h.pos) + (covered(sim, bc.pos, player) ? 10000.0f : 0.0f);
            if (cost < best) best = cost, fire = &bc;
        }
        if (fire) return at(Errand::Beacon, fire->pos, 3.0f, fire->id), plan;
    }
    // His Standard: fetch the one waiting or fallen; with it on his back, nothing but planting; else order the next.
    if (p.banner == gorgo::game::Banner::Waiting || p.banner == gorgo::game::Banner::Fallen) return at(Errand::Banner, p.banner_at, 1.5f), plan;
    if (p.banner == gorgo::game::Banner::Carried) return plan;
    if (p.banner == gorgo::game::Banner::None && shop_ok && clock_ >= shop_block_until_ &&
        ((p.standards == 0 && p.drachma >= tuning::kStandardPrice) || (p.standards < tuning::kMaxStandards && p.drachma >= 4 * tuning::kStandardPrice)))
        return at(Errand::Shop, sim.shop().pos, t.shop_reach * 0.6f), plan;
    // 0. Carry pelts and bars to the Exchange and sell them.
    if (scarce && shop_ok && ((p.pelts > 0 && buyer_of(sim, false) != Faction::Spectator) || (p.adamant > 0 && buyer_of(sim, true) != Faction::Spectator))) {
        at(Errand::Shop, sim.shop().pos, t.shop_reach * 0.6f);
        return plan;
    }
    // The side that leads has the Palladium at home: take it from them before anything that can wait, unless a crowd
    // stands by it. (Lower down his list it was never reached while there was anything to hunt, sell or buy.)
    if (const Relic& r = sim.relic(); r.id && r.shrine >= 0 && !r.carrier && !r.bearer && h.hp * 100 >= sim.hero_max_hp(player) * 60) {
        const uint8_t keeper = uint8_t(r.shrine);
        const int theirs = sim.kleos(sim.player(keeper)->faction);
        bool leads = keeper != player;
        for (const Faction f : {Faction::Sparta, Faction::Thebes, Faction::Athens, Faction::Merchants}) leads = leads && theirs >= sim.kleos(f);
        if (leads && !sim.friendly(keeper, player) && !sim.truce_holds(player, keeper) && !covered(sim, r.pos, player) &&
            defenders(sim, r.pos, kRaidWatchM, keeper) <= kRaidMayStand)
            return at(Errand::Relic, r.pos, 1.5f), plan;
    }
    const int corinth = sim.kleos(Faction::Merchants);
    // A Corinth far ahead and its port thinly held: stand on it, and take their Kleos (docs/features/blockade.md).
    if (sim.port().exists() && corinth - sim.kleos(Faction::Sparta) >= sim.config().merchants.blockade_lead && corinth >= sim.kleos(Faction::Thebes) &&
        corinth >= sim.kleos(Faction::Athens) && h.hp * 100 >= sim.hero_max_hp(player) * 60) {
        uint8_t them = 255;
        for (size_t i = 0; i < sim.player_count(); ++i)
            if (sim.player(uint8_t(i))->faction == Faction::Merchants) them = uint8_t(i);
        if (them != 255 && !sim.friendly(them, player) && !sim.truce_holds(player, them) && defenders(sim, sim.port().pos, sim.config().merchants.blockade_radius, them) < sim.config().merchants.blockade_fighters)
            return at(Errand::Beacon, sim.port().pos, sim.config().merchants.blockade_radius * 0.5f, 1), plan;
    }
    // A Corinth running away with the match: hunt its caravans, where no crowd stands by one. (Fighting does the rest.)
    if (corinth >= sim.kleos(Faction::Sparta) + 30 && corinth >= sim.kleos(Faction::Thebes) && corinth >= sim.kleos(Faction::Athens) && h.hp * 100 >= sim.hero_max_hp(player) * 60) {
        const Unit* cart = nullptr;
        for (const auto& [id, u] : sim.units()) {
            if (u.kind != UnitKind::Trader || u.hp <= 0 || u.owner >= sim.player_count() || sim.player(u.owner)->faction != Faction::Merchants) continue;
            if (sim.friendly(u.owner, player) || sim.truce_holds(player, u.owner) || sim.untouchable(u) || defenders(sim, u.pos, kRaidWatchM, u.owner) > kRaidMayStand) continue;
            if (!cart || distance(u.pos, h.pos) < distance(cart->pos, h.pos)) cart = &u;
        }
        if (cart) return at(Errand::Hunt, cart->pos, 12.0f, cart->id), plan;
    }
    // Apollo's plague: to a hearth that will have him.
    if (Vec2 at_hearth{}; h.sick) {
        if (uint8_t host = 255; sim.hearth(player, h.pos, at_hearth, host)) return at(Errand::Beacon, at_hearth, 8.0f, 1), plan;
    }
    // Boreas: he waits it out by a fire.
    if (sim.wintering()) {
        const Vec2 fire = sim.shelter(player, h.pos);
        return at(Errand::Beacon, fire, 6.0f, 1), plan;
    }
    // 0a. A pact he has taken comes before wandering: hunt for it, raid for it, or put its beacons out.
    for (const Sim::Deal& d : sim.deals()) {
        if (d.target != player || !d.active) continue;
        const Vec2 none{};
        Vec2 spot = none;
        float best = 1e30f;
        uint32_t id = 0;
        const auto nearer = [&](Vec2 pos, uint32_t which) {
            if (const float r = risk(sim, pos, h.pos); r < best && !covered(sim, pos, player)) best = r, spot = pos, id = which;
        };
        if (d.terms.task == PactTask::NightRaid) {
            return at(Errand::Beacon, sim.deal_site(d), 3.0f, 1), plan;
        } else if (d.terms.task == PactTask::BoarHunt) {
            return at(Errand::Beast, sim.deal_site(d), 22.0f, d.bearer), plan;
        } else if (d.terms.task == PactTask::Monsters) {
            for (const auto& [bid, b] : sim.beasts())
                if (b.respawn <= 0 && b.hp > 0 && b.kind != kHydra && !in_maze(b.pos)) nearer(b.pos, bid);
            if (id) return at(Errand::Beast, spot, 22.0f, id), plan;
        } else if (d.terms.task == PactTask::Soldiers) {  // the thinnest crowd within a walk: he does not stand against armies
            for (const auto& [uid, u] : sim.units())
                if (u.hp > 0 && !sim.friendly(u.owner, h.owner) && !sim.truce_holds(h.owner, u.owner) && !sim.shielded(u)) nearer(u.pos, uid);
            if (id) return at(Errand::Raid, spot, 14.0f, id), plan;
        } else if (d.terms.task == PactTask::BloodPrice || (d.terms.task == PactTask::HidePelts && p.pelts > 0)) {
            return at(Errand::Beacon, sim.work_site(d.terms.task), 3.0f, 1), plan;
        } else if (d.terms.task == PactTask::Douse) {
            for (const Beacon& bc : sim.beacons())
                if (bc.lit && crowd_at(sim, bc.pos, 14.0f, nullptr, &h) <= 4) nearer(bc.pos, bc.id);
            if (id) return at(Errand::Beacon, spot, 3.0f, id), plan;
        } else if (d.terms.task == PactTask::Loot && sight_ && h.below_cd <= 0 && h.hp * 2 >= sim.hero_max_hp(player)) {
            for (const MazePortal& m : sim.maze_portals()) nearer(m.surface, 1);
            if (id) return at(Errand::Delve, spot, kPortalReachM * 0.9f), plan;
        }
    }
    // 0b. The scarce economy's goods are worth a long walk: hunt the nearest beast for pelts, or delve at a mouth of the
    // Labyrinth for a bar.
    // With the rooms in sight it goes down for real, when it is fresh, the gates are open to it and its Standards are not
    // under attack.
    if (sight_ && clock_ >= std::max(delve_next_, 90.0) && sim.seconds_left() > 60.0f && h.below_cd <= 0 && h.hp * 5 >= sim.hero_max_hp(player) * 4 && (!scarce || p.adamant == 0)) {
        bool needed = false;
        for (const auto& [id, b] : sim.buildings()) needed |= b.kind == BuildingKind::Standard && b.owner == player && crowd_at(sim, b.pos, 25.0f, nullptr, &h) > 0;
        const MazePortal* mouth = nullptr;
        for (const MazePortal& m : sim.maze_portals())
            if (!covered(sim, m.surface, player) && (!mouth || risk(sim, m.surface, h.pos) < risk(sim, mouth->surface, h.pos))) mouth = &m;
        if (!needed && mouth) return at(Errand::Delve, mouth->surface, kPortalReachM * 0.9f), plan;
    }
    if (scarce) {
        const MazePortal* mouth = nullptr;
        if (!sight_ && p.adamant == 0 && clock_ >= delve_next_)
            for (const MazePortal& m : sim.maze_portals())
                if (!covered(sim, m.surface, player) && (!mouth || risk(sim, m.surface, h.pos) < risk(sim, mouth->surface, h.pos))) mouth = &m;
        if (mouth) return at(Errand::Delve, mouth->surface, kPortalReachM), plan;
        const Beast* prey = nullptr;
        if (p.pelts == 0)
            for (const auto& [id, b] : sim.beasts())
                if (b.respawn <= 0 && b.hp > 0 && !b.summoned && b.kind != kHydra && !in_maze(b.home) && !covered(sim, b.pos, player) && (!prey || risk(sim, b.pos, h.pos) < risk(sim, prey->pos, h.pos))) prey = &b;
        if (prey) return at(Errand::Beast, prey->pos, 22.0f, prey->id), plan;
    }
    // A village binds his wounds.
    if (h.hp * 10 < sim.hero_max_hp(player) * 7)
        for (const Site& s : sim.sites())
            if (s.kind == SiteKind::Village && s.rest <= 0 && distance(s.pos, h.pos) < 200.0f && !covered(sim, s.doors.front(), player)) return at(Errand::Site, s.doors.front(), 1.0f, s.id), plan;
    // 1. Spend: any wished item whose next tier is on sale and affordable at the best discount.
    if (shop_ok && clock_ >= shop_block_until_) {
        bool can_buy = false;
        const double keep = double(100 - sim.standing_pct(player)) / 100.0;
        for (uint32_t id : kSpartanWishes) {
            if (id >= kWeaponItemBase) {
                const int slot = int(id - kWeaponItemBase);
                static constexpr int price[kWeaponOffers] = {70, 110, 150};
                can_buy |= !p.owns(sim.weapon_on_sale(slot)) && p.drachma >= price[slot] * keep;
                continue;
            }
            const ItemInfo* it = item_info(id);
            if (!it) continue;
            const int level = p.upgrades[size_t(id)];
            if (level >= it->max_level || sim.season() < it->min_season[level]) continue;
            can_buy |= p.drachma >= it->cost[level] * keep;
        }
        const bool loot = sim.season() >= t.loot_season && sim.shop().till >= 120;
        if (can_buy || p.goods >= 6 || loot ) {
            at(Errand::Shop, sim.shop().pos, t.shop_reach * 0.6f);
            return plan;
        }
    }
    // 2. The relic: he keeps it once he has it (he heals out of a fight); otherwise go and pick it up,
    // or stand it out of its keepers' hands.
    const Relic& r = sim.relic();
    if (sim.relic_wait() <= 0 && r.id && !r.carrier && !r.bearer && distance(r.pos, h.pos) < (r.shrine < 0 ? 160.0f : 260.0f) && !covered(sim, r.pos, player)) return at(Errand::Relic, r.pos, 1.5f), plan;
    for (const WorldEvent& e : sim.world_events())  // a fallen star: the first to stand there is paid
        if (e.kind == WorldEventKind::FallenStar && !e.claimed &&
            e.left > 6.0f && distance(e.pos, h.pos) < 220.0f && !covered(sim, e.pos, player)) return at(Errand::Star, e.pos, 2.5f), plan;
    // 3. Shrines ready to take (the nearest).
    const Shrine* shrine = nullptr;
    for (const auto& [id, s] : sim.shrines())
        if (s.cooldown <= 0 && !covered(sim, s.pos, player) && (!shrine || distance(s.pos, h.pos) < distance(shrine->pos, h.pos))) shrine = &s;
    if (shrine && distance(shrine->pos, h.pos) < 150.0f) return at(Errand::Shrine, shrine->pos, 3.5f, shrine->id), plan;
    for (const Site& s : sim.sites())  // the old altar's gift, when it is not far out of his way
        if ((s.kind == SiteKind::Ruin ? s.rest <= 0 : s.kind == SiteKind::Tripod && s.view_left > 0) && distance(s.pos, h.pos) < 110.0f && !covered(sim, s.pos, player)) return at(Errand::Site, s.pos, 3.0f, s.id), plan;
    // 4. The riddle: the next stone in order.
    if (!sim.stones().empty() && sim.riddle_cooldown() <= 0) {
        int lit = 0;
        for (const Stone& s : sim.stones()) lit += s.lit;
        for (const Stone& s : sim.stones())
            if (s.order == lit + 1 && distance(s.pos, h.pos) < 120.0f && !covered(sim, s.pos, player)) return at(Errand::Stone, s.pos, 2.0f, s.id), plan;
    }
    // 4b. A lit Theban beacon with no fighters beside it: put it out.
    const Beacon* fire = nullptr;
    for (const Beacon& bc : sim.beacons()) {
        if (!bc.lit || distance(bc.pos, h.pos) > 140.0f || covered(sim, bc.pos, player)) continue;
        int fighters = 0;
        for (const auto& [uid, u] : sim.units()) fighters += u.hp > 0 && distance(u.pos, bc.pos) <= 14.0f;
        if (fighters <= 2 && (!fire || distance(bc.pos, h.pos) < distance(fire->pos, h.pos))) fire = &bc;
    }
    if (fire) return at(Errand::Beacon, fire->pos, 3.0f, fire->id), plan;
    // 5. A trade post with goods worth taking.
    const TradePost* post = nullptr;
    for (const TradePost& tp : sim.posts())
        if (tp.stock - tp.sold >= 4 && !covered(sim, tp.pos, player) && (!post || distance(tp.pos, h.pos) < distance(post->pos, h.pos))) post = &tp;
    if (post && distance(post->pos, h.pos) < 130.0f) return at(Errand::Post, post->pos, 4.0f, post->id), plan;
    // 6. A beast (goods and Drachma), shot from a distance.
    const Beast* beast = nullptr;
    for (const auto& [id, b] : sim.beasts())
        if (b.respawn <= 0 && b.hp > 0 && !b.summoned && b.kind != kHydra && !in_maze(b.home) && !covered(sim, b.pos, player) && (!beast || distance(b.pos, h.pos) < distance(beast->pos, h.pos))) beast = &b;
    if (beast && distance(beast->pos, h.pos) < 110.0f) return at(Errand::Beast, beast->pos, 22.0f, beast->id), plan;
    return plan;
}

// Standing at the shop: buy what is wished for, sell goods, loot a full till.
void Bot::shop_actions(Sim& sim, uint8_t player) {
    if (clock_ < next_shop_) return;
    next_shop_ = clock_ + 0.6;
    bool did = false;
    Command order;
    order.type = Command::Type::Buy;
    order.building = kStandardItem;
    // The first Standard comes before anything on the shelves; more only with money to spare.
    if (sim.player(player)->standards == 0) did = sim.command(player, order) == CommandResult::Ok;
    for (uint32_t id : kSpartanWishes) {
        if (did) break;
        Command c;
        c.type = Command::Type::Buy;
        c.building = id;
        if (sim.command(player, c) == CommandResult::Ok) {
            did = true;
            break;  // one purchase a tick keeps the order of wishes
        }
    }
    if (!did && sim.player(player)->drachma >= 4 * tuning::kStandardPrice) did = sim.command(player, order) == CommandResult::Ok;
    Command sell;
    sell.type = Command::Type::Sell;
    sell.building = 0;
    did |= sim.command(player, sell) == CommandResult::Ok;
    if (sim.config().economy.scarce)
        for (const bool bars : {true, false}) {
            const Faction to = buyer_of(sim, bars);
            const Player& p = *sim.player(player);
            if (to == Faction::Spectator || (bars ? p.adamant : p.pelts) <= 0) continue;
            sell.building = to == Faction::Thebes ? (bars ? kAdamantToThebes : kPeltsToThebes) : (bars ? kAdamantToAthens : kPeltsToAthens);
            did |= sim.command(player, sell) == CommandResult::Ok;
        }
    // All three weapons on the counter are his and there is money over: ask for three others.
    {
        const Player& p = *sim.player(player);
        bool all = true;
        for (int slot = 0; slot < kWeaponOffers; ++slot) all &= p.owns(sim.weapon_on_sale(slot));
        if (all && p.drachma >= sim.reroll_price() + 100) {
            Command again;
            again.type = Command::Type::Buy;
            again.building = kRerollItem;
            did |= sim.command(player, again) == CommandResult::Ok;
        }
    }
    Command loot;
    loot.type = Command::Type::Loot;
    if (sim.shop().till >= 120) did |= sim.command(player, loot) == CommandResult::Ok;
    shop_idle_ = did ? 0.0 : shop_idle_ + 0.6;
    if (shop_idle_ >= 4.0) shop_block_until_ = clock_ + 45.0, shop_idle_ = 0;  // nothing to be had: go and do something else
}

// Down in the Labyrinth: empty the nearest treasure rooms and vaults, wait out the traps, run from the Minotaur, and
// leave by a gate or the way out once it has enough or is hurt. One cast down (or blind to the rooms) just leaves.
void Bot::walk_maze(Sim& sim, uint8_t player, const Hero& h) {
    const Player& p = *sim.player(player);
    const GameMap& maze = *sim.maze();
    const Vec2 shift{kMazeWorldX, 0};
    const Vec2 here = h.pos - shift;
    if (!below_) {
        below_ = true;
        below_since_ = clock_;
        want_rooms_ = going_below_ ? 1 + int(unit(rng_) * 2.999f) : 0;
        going_below_ = false;
        below_goal_.reset();
        route_.clear();
    }
    HeroInput in;
    in.seq = uint32_t(sim.tick_count());

    // Hades has no gates, and a bot only finds itself there by taking the seat over: straight back up the way down.
    if (in_hades(h.pos)) {
        const Vec2 up = Vec2{hades::kArriveX, hades::kArriveY} + shift;
        if (distance(h.pos, up) <= 2.0f) {
            in.buttons = (sim.tick_count() & 1) ? kBtnUse : 0;
        } else {
            for (const Vec2& at : maze.find_path(here, up - shift))
                if (distance(at, here) > 0.8f) {
                    in.yaw = yaw_for(at - here);
                    in.move_y = 127;
                    break;
                }
        }
        sim.set_hero_input(player, in);
        return;
    }

    const bool hurt = h.hp * 100 < sim.hero_max_hp(player) * 55;
    const bool leaving = !sight_ || want_rooms_ == 0 || hurt || sim.all_fires_lit() || sight_->rooms >= want_rooms_ || clock_ - below_since_ > 90.0;
    const bool bull = sight_ && sight_->minotaur_alive;
    const auto gate_cost = [&](const MazePortal& m) {  // near, and not past the Minotaur
        return distance(m.inside, h.pos) + (bull ? std::max(0.0f, 40.0f - distance(sight_->minotaur, m.inside)) : 0.0f);
    };
    const MazePortal* gate = &sim.maze_portals().front();
    for (const MazePortal& m : sim.maze_portals())
        if (gate_cost(m) < gate_cost(*gate)) gate = &m;

    // Where to: the best thing still to be had, keeping to the last choice while it is still there.
    std::vector<std::pair<Vec2, float>> wanted;  // place, how far off it feels
    if (!leaving) {
        for (const Vec2& at : sight_->treasure) wanted.push_back({at, distance(at, h.pos)});
        for (const Vec2& at : sight_->vaults) wanted.push_back({at, distance(at, h.pos) * (p.adamant == 0 ? 0.6f : 1.2f)});
        if (sight_->exit_open) wanted.push_back({sight_->exit, distance(sight_->exit, h.pos)});
        // Ares' altar once, while he is all but whole; Hermes' race whenever it is still to be won.
        if (sight_->altar && h.hp * 10 >= sim.hero_max_hp(player) * 9) wanted.push_back({*sight_->altar, distance(*sight_->altar, h.pos) * 0.5f});
        if (sight_->race) wanted.push_back({*sight_->race, sight_->racing ? 0.0f : distance(*sight_->race, h.pos) * 0.5f});  // a lit stone does not wait
    }
    Vec2 goal = gate->inside;
    if (!wanted.empty()) {
        float best = 1e30f;
        for (const auto& [at, cost] : wanted)
            if (cost < best) best = cost, goal = at;
        for (const auto& [at, cost] : wanted)
            if (below_goal_ && distance(at, *below_goal_) < 0.5f) goal = at;
        below_goal_ = goal;
    } else {
        below_goal_.reset();
        if (sight_ && want_rooms_ > 0 && !hurt && sight_->exit_open && distance(sight_->exit, h.pos) < distance(gate->inside, h.pos) + 20.0f) goal = sight_->exit;
    }
    const auto seen = [&](Vec2 at, float d) { return d > 0.1f && maze.ray_distance(here, (at - h.pos) * (1.0f / d), d) >= d - 0.1f; };
    // The Minotaur near (its hooves carry): make for the gate whose way does not lead past it.
    if (bull && distance(sight_->minotaur, h.pos) < 22.0f) {
        const Vec2 it = sight_->minotaur - shift;
        float best = 1e30f;
        for (const MazePortal& m : sim.maze_portals()) {
            float cost = 0;
            Vec2 from = here;
            bool past = false;
            for (const Vec2& to : maze.find_path(here, m.inside - shift)) {
                const Vec2 leg = to - from;
                const float len = length(leg);
                if (len > 0.01f) past |= distance(it, from + leg * (std::clamp(((it.x - from.x) * leg.x + (it.y - from.y) * leg.y) / (len * len), 0.0f, 1.0f))) < 7.0f && (it.x - here.x) * leg.x + (it.y - here.y) * leg.y > 0;
                cost += len, from = to;
            }
            cost += past ? 500.0f : 0.0f;
            if (cost > 0 && cost < best) best = cost, gate = &m;
        }
        goal = gate->inside;
    }
    if (distance(goal, gate->inside) < 0.5f && distance(h.pos, gate->inside) <= kPortalReachM * 0.8f) {
        in.buttons = (sim.tick_count() & 1) ? kBtnUse : 0;  // a press, not a held key
        sim.set_hero_input(player, in);
        return;
    }

    route_age_ += sim.dt();
    if (route_.empty() || below_map_ != &maze || distance(route_goal_, goal) > 1.0f || route_age_ > 0.5) {
        route_ = maze.find_path(here, goal - shift);
        route_goal_ = goal;
        route_age_ = 0;
        below_map_ = &maze;
    }
    std::optional<Vec2> next;  // none while a den has shut the ways: it stands and fights
    for (const Vec2& at : route_)
        if (distance(at, here) > 0.8f) {
            next = at;
            break;
        }
    Vec2 way = next ? normalized(*next - here) : Vec2{0, 0};

    // Traps: do not step onto a floor about to strike, and get off one that is.
    bool wait = false;
    if (sight_)
        for (const MazeSight::Trap& t : sight_->traps) {
            const auto over = [&](Vec2 at) { return std::abs(at.x - t.pos.x) <= MazeHost::kTrapHalfM && std::abs(at.y - t.pos.y) <= MazeHost::kTrapHalfM; };
            const auto soon = [&](Vec2 at, int ticks) {  // fire takes the west half on the beat and the east half a half beat later
                const int strike = t.fire && at.x >= t.pos.x ? MazeHost::kTrapBeat / 2 : 0;
                return (strike - t.phase + MazeHost::kTrapBeat) % MazeHost::kTrapBeat < ticks;
            };
            if (over(h.pos) && soon(h.pos, 24)) {
                const Vec2 off = h.pos - t.pos;
                way = std::abs(off.x) > std::abs(off.y) ? Vec2{off.x < 0 ? -1.0f : 1.0f, 0} : Vec2{0, off.y < 0 ? -1.0f : 1.0f};
            } else if (!over(h.pos) && over(h.pos + way * 1.2f) && soon(h.pos + way * 1.2f, 30)) {
                wait = true;
            }
        }

    float near = 14.0f;
    std::optional<Vec2> foe;
    const auto look = [&](Vec2 at) {
        const float d = distance(at, h.pos);
        if (d < near && seen(at, d)) near = d, foe = at;
    };
    for (const auto& [id, u] : sim.units())
        if (u.hp > 0 && !sim.friendly(h.owner, u.owner)) look(u.pos);
    for (const auto& [id, b] : sim.beasts())
        if (b.hp > 0) look(b.pos);
    if (bull && distance(sight_->minotaur, h.pos) < 22.0f && near > 6.0f) foe.reset();  // throwing is loud: not with it about
    const bool moving = !wait && (way.x != 0 || way.y != 0);
    const Vec2 face = foe ? *foe - h.pos : (way.x != 0 || way.y != 0 ? way : Vec2{1, 0});
    in.yaw = yaw_for(face);
    if (moving) {  // the feet keep to the way while he looks at what he throws at
        const float turn = std::atan2(way.y, way.x) - std::atan2(face.y, face.x);
        in.move_y = int8_t(std::lround(std::cos(turn) * 127.0f));
        in.move_x = int8_t(std::lround(std::sin(turn) * 127.0f));
    }
    if (foe && h.draw < kBowFull) in.buttons = kBtnFire;  // a bow is let go once full (other weapons never draw)
    sim.set_hero_input(player, in);
}

void Bot::think_sparta(Sim& sim, uint8_t player) {
    const Player& p = *sim.player(player);
    auto hit = sim.heroes().find(p.hero);
    if (hit == sim.heroes().end()) return;
    if (!hit->second.alive) {
        // Fallen with something to sell or spend: stand up by the Exchange, where the roads meet, if it is clear.
        const bool business = p.pelts > 0 || p.adamant > 0 || p.goods > 0 || p.drachma >= 80;
        if (hit->second.spawn_choice == 0 && business && sim.shop().exists() && !(sim.spawn_danger(player) & (1 << 2))) {
            Command c;
            c.type = Command::Type::Buy;
            c.building = kSpawnItemBase + 2;
            sim.command(player, c);
        }
        return;
    }
    const Hero& h = hit->second;
    const GameMap& map = sim.map();

    // Goods: sell to a Trader in reach, else at the shop if standing at it (the bot does not hunt for goods itself:
    // they come from plundered cargo).
    if (p.goods > 0) {
        Command c;
        c.type = Command::Type::Sell;
        for (const auto& [uid, u] : sim.units())
            if (u.kind == UnitKind::Trader && u.hp > 0 && distance(u.pos, h.pos) <= sim.config().trade.trader_reach) c.building = uid;
        sim.command(player, c);  // refusals (not at the shop, nothing to buy with) are fine
    }

    HeroInput in;
    in.seq = uint32_t(sim.tick_count());

    // The sky is about to strike where he stands: get out from under it.
    for (const Sim::Omen& o : sim.omens()) {
        if (o.power != Power::Smite && o.power != Power::Earthquake && o.power != Power::RaiseCrag && o.power != Power::River && o.power != Power::CastBelow) continue;
        if (distance(h.pos, o.aim) > o.radius + 1.0f) continue;
        const Vec2 away = distance(h.pos, o.aim) < 0.1f ? Vec2{1, 0} : normalized(h.pos - o.aim);
        in.yaw = yaw_for(escape_way(map, h.pos, away));
        in.move_y = 127;
        route_.clear();
        sim.set_hero_input(player, in);
        return;
    }

    if (below_ && !in_maze(h.pos)) {  // up again (or dead and back): not straight down once more
        below_ = false;
        delve_next_ = clock_ + 150.0 + 90.0 * double(unit(rng_));
    }
    if (in_maze(h.pos) && sim.maze() && !sim.maze_portals().empty()) return walk_maze(sim, player, h);

    // Aim error is re-drawn a few times a second (a hand, not a tremor).
    if (clock_ >= aim_resample_) {
        aim_resample_ = clock_ + 0.25;
        aim_error_ = noise() * (1.0f - style_.skill) * 0.12f;
    }

    // Pick a target among what we can see: close ones first, but do not waste javelins on
    // a shield held up to us when something softer is in range; a brute that is not the
    // closest comes after runners (they are the ones that close fast).
    bool jink = false;
    const Unit* target = nullptr;
    float best = 1e30f, best_score = 1e30f;
    int near_count = 0;
    for (const auto& [id, u] : sim.units()) {
        if (sim.friendly(u.owner, h.owner) || sim.truce_holds(h.owner, u.owner) || sim.untouchable(u)) continue;  // friends, the truce and the sheltered: leave them be
        const float d = distance(u.pos, h.pos);
        if (d < 12.0f) ++near_count;
        if (d > 40.0f) continue;
        // With every watch-fire lit, a rival's soldier on its way to one is doing his work for him: only one at his side.
        if (sim.all_fires_lit() && d > 8.0f && sim.player(u.owner)->faction != Faction::Thebes) continue;
        if (map.ray_distance(h.pos, normalized(u.pos - h.pos), d) < d - 0.5f) continue;
        float score = d;
        if (u.kind == UnitKind::Shieldwall) {
            const Vec2 facing{std::cos(u.heading), std::sin(u.heading)};
            const float front = -(facing.x * (h.pos.x - u.pos.x) + facing.y * (h.pos.y - u.pos.y)) / std::max(d, 0.1f);
            if (front < -0.5f) score += 25.0f * style_.skill;  // its shield faces us
        }
        // Under a shield nothing thrown lands: take something in the open, else go for the shield itself.
        if (sim.shielded(u)) score += u.kind == UnitKind::Shieldwall ? 8.0f : 16.0f;
        if (u.kind == UnitKind::Runner) score -= 6.0f * style_.skill;
        if (score < best_score) best_score = score, best = d, target = &u;
    }

    plan_raid(sim, player, h);
    if (sim.truce_on() || sim.all_fires_lit()) raid_ = {};

    // A tower that has him in sight leads its shots. He stays only while he is fresh and has something in the open to cut
    // down; else he gets out, never on a straight line for long.
    {
        Vec2 away{0, 0};
        for (const auto& [id, b] : sim.buildings()) {
            if (b.kind != BuildingKind::Tower || b.hp <= 0 || b.build_left > 0 || !sim.at_arms(b.owner, player)) continue;
            const float d = distance(b.pos, h.pos);
            if (d < sim.config().tower.range + 2.0f && d > 0.1f && map.ray_distance(b.pos, normalized(h.pos - b.pos), d) >= d - 0.5f)
                away = away + normalized(h.pos - b.pos), shy_at_ = b.pos, shy_radius_ = sim.config().tower.range + 4.0f;
        }
        const bool under = length(away) > 0;
        const bool worth = raid_ ? h.hp * 100 >= sim.hero_max_hp(player) * kRaidLeavePct
                                 : target && best < 14.0f && !sim.shielded(*target) && near_count < 6 && h.hp * 10 >= sim.hero_max_hp(player) * 7;
        if (under && !worth) {
            if (clock_ > strafe_flip_) strafe_flip_ = clock_ + 0.3 + 0.4 * double(unit(rng_)), strafe_ = -strafe_;
            const Vec2 way = escape_way(map, h.pos, normalized(away));
            shy_until_ = clock_ + 20.0;
            const float ang = std::atan2(way.y, way.x) + 0.7f * strafe_;
            in.yaw = yaw_for({std::cos(ang), std::sin(ang)});
            in.move_y = 127;
            if (target && best < 3.5f && h.bash_cd <= 0) in.buttons = kBtnBash;
            route_.clear();
            sim.set_hero_input(player, in);
            return;
        }
        jink = under;
    }

    if (sim.config().economy.scarce) {
        Vec2 middle{0, 0};
        const int crowd = crowd_at(sim, h.pos, 18.0f, &middle, &h);
        if (crowd >= (float(h.hp) < style_.retreat_hp ? 2 : 6)) {
            const Vec2 away = normalized(h.pos - middle);
            fighting_retreat(sim, player, h, escape_way(map, h.pos, away), in);
            shy_at_ = middle, shy_radius_ = 24.0f, shy_until_ = clock_ + 20.0;
            route_.clear();
            sim.set_hero_input(player, in);
            return;
        }
    }
    // Something gathering itself to rush, or already coming: step out of its line, throwing as he goes.
    {
        Vec2 from{};
        bool coming = false;
        for (const auto& [id, u] : sim.units())
            if (u.owner != player && u.hp > 0 && (u.windup > 0 || u.rush_left > 0) && distance(u.pos, h.pos) < 18.0f) from = u.pos, coming = true;
        for (const auto& [id, b] : sim.beasts())
            if (b.hp > 0 && (b.windup > 0 || b.rush_left > 0) && distance(b.pos, h.pos) < 16.0f) from = b.pos, coming = true;
        if (coming) {
            in.yaw = yaw_for(from - h.pos);
            in.move_x = int8_t(127 * (strafe_ < 0 ? -1 : 1));
            in.buttons = kBtnFire;
            sim.set_hero_input(player, in);
            return;
        }
    }
    // With Labyrinth Kleos to get home he only fights what is in his way.
    const bool homing = sim.carried_kleos(player) > 0;
    if (homing) {
        raid_ = 0;
        if (target && best > 9.0f) target = nullptr;
    }
    if (raid_ && !(target && best < 10.0f) && press_raid(sim, player, h, in)) return;

    // A Spartan on his way for goods (or to sell them) does not stop for every fight: only for what is on top of him.
    const bool scarce = sim.config().economy.scarce;
    if (target && best > 12.0f && scarce) {
        const Plan goods = choose_errand(sim, player, h);
        const bool selling = goods.kind == Errand::Shop && (p.pelts > 0 || p.adamant > 0);
        if (selling || goods.kind == Errand::Delve || (goods.kind == Errand::Beast && p.pelts == 0)) target = nullptr;
    }

    // Hurt: fall back toward home (our start), shooting whatever is close enough to matter.
    const bool hurt = float(h.hp) < style_.retreat_hp;
    // Backing straight away from something far off is not going home: it can lead the other way, and he would pace to
    // and fro at the edge of his sight for the rest of the match. So only what is near is fought off.
    if (hurt && best > 20.0f) target = nullptr;

    // Under a tower he changes his step often, and never stands.
    if (clock_ > strafe_flip_) strafe_flip_ = clock_ + (jink ? 0.3 + 0.4 * double(unit(rng_)) : 0.8 + 0.8 * double(unit(rng_))), strafe_ = -strafe_;

    if (target) {
        // A javelin takes time to arrive and falls on the way: lead a moving target and aim a little high.
        const float flight = std::min(1.0f, distance(target->pos, h.pos) / 60.0f);
        Vec2 aim_at = target->pos;
        if (target->moving) aim_at = aim_at + Vec2{std::cos(target->heading), std::sin(target->heading)} * (sim.pace_of(*target) * flight * 0.9f);
        const Vec2 to = aim_at - h.pos;
        const float drop = std::max(0.0f, 0.5f * 9.0f * flight * flight - 0.4f);
        in.pitch = int16_t(std::clamp(std::atan2(drop, std::max(1.0f, length(to))) * (32767.0f / 1.5707963f), 0.0f, 12000.0f));
        const float yaw_err = aim_error_;
        const float ang = std::atan2(to.y, to.x) + yaw_err;
        in.yaw = yaw_for({std::cos(ang), std::sin(ang)});
        in.buttons = kBtnFire;
        if (best < 3.5f && h.bash_cd <= 0) in.buttons |= kBtnBash;  // a press, not a held guard
        const float want_min = style_.hold_min + 3.0f * float(near_count > 3);
        if (sim.shielded(*target) && !hurt) {
            in.move_y = best > 2.5f ? int8_t(127) : int8_t(0);  // close in and bash the shield aside
        } else if (hurt) {
            in.move_y = best < 12.0f ? int8_t(-127) : int8_t(0);  // give ground, then stand and see it off
        } else {
            in.move_y = best < want_min ? int8_t(-127) : (best > style_.hold_max ? int8_t(70) : int8_t(0));
        }
        in.move_x = int8_t((jink ? 127 : 100) * strafe_);
        // jump now and then: an airborne target is no easier to hit, but it dodges melee
        if (best < 8.0f && (uint32_t(clock_ * 2.5) % 5) == 0) in.buttons |= kBtnJump;
        sim.set_hero_input(player, in);
        return;
    }

    // No enemy in sight: run an errand (shop, relic, shrines, riddle, trade posts, beasts) before the standing plan.
    // (A hurt one goes home, except in the scarce economy: nothing there heals him, and he would stand there all match.)
    const Plan plan = hurt && !scarce ? Plan{} : choose_errand(sim, player, h);
    Vec2 goal = map.start("sparta");
    const auto chokes = map.features_of("chokepoint");
    if (!hurt && style_.plant_first && !chokes.empty()) {
        const Vec2 choke = map.tile_center(chokes[0]->tx, chokes[0]->ty);
        goal = choke + normalized(map.start("sparta") - choke) * 12.0f;
    }
    // Standards worth defending: stay near the one we hold, if any.
    for (const auto& [id, b] : sim.buildings())
        if (b.kind == BuildingKind::Standard && b.owner == player) goal = b.pos + normalized(map.start("sparta") - b.pos) * 3.0f;
    // Raid: with a Standard down, go and stand on the nearest Theban mine until it is stripped.
    if (style_.raid && !hurt && sim.player(player)->standards > 0) {
        const Node* mine = nullptr;
        for (const auto& [id, n] : sim.nodes())
            if (n.owner == Faction::Thebes && !covered(sim, n.pos, player) && (!mine || distance(n.pos, h.pos) < distance(mine->pos, h.pos))) mine = &n;
        if (mine) goal = mine->pos;
    }
    if (sim.player(player)->banner == gorgo::game::Banner::Carried && !hurt) {
        // Plant it on ground worth holding: the nearest mine or trade post with no Standard of ours close by.
        float best_spot = 1e30f;
        auto consider = [&](Vec2 at) {
            for (const auto& [id, b] : sim.buildings())
                if (b.kind == BuildingKind::Standard && distance(b.pos, at) < tuning::kStandardSpacing + 4.0f) return;
            if (distance(at, h.pos) < best_spot && !covered(sim, at, player)) best_spot = distance(at, h.pos), goal = at;
        };
        for (const auto& [id, n] : sim.nodes()) consider(n.pos);
        const bool by_mine = pact_wants(sim, player, PactTask::MineStandard);
        if (!by_mine)
            for (const TradePost& tp : sim.posts()) consider(tp.pos);
        if (!by_mine && !chokes.empty()) consider(map.tile_center(chokes[0]->tx, chokes[0]->ty));
    }
    if (plan.kind != Errand::None) goal = plan.pos;
    if (homing) goal = map.start("sparta");
    goal = map.nearest_walkable(goal);

    if (plan.kind != Errand::None && distance(h.pos, plan.pos) < plan.reach) {
        // Arrived: do the errand's part. Shrines, posts, the relic and the stones work by standing on them.
        if (plan.kind == Errand::Shop) shop_actions(sim, player);
        if (plan.kind == Errand::Delve && sight_) {
            going_below_ = true;
            in.buttons = (sim.tick_count() & 1) ? kBtnUse : 0;
        } else if (plan.kind == Errand::Delve && sim.delve_at_mouth(player, float(sim.dt()))) {
            delve_next_ = clock_ + sim.config().adamant.bot_bar_s;
        }
        if (plan.kind == Errand::Beast) {  // shoot it from here, a little high
            const float flight = std::min(1.0f, distance(plan.pos, h.pos) / 60.0f);
            const Vec2 to = plan.pos - h.pos;
            const float drop = std::max(0.0f, 0.5f * 9.0f * flight * flight - 0.4f);
            in.pitch = int16_t(std::clamp(std::atan2(drop, std::max(1.0f, length(to))) * (32767.0f / 1.5707963f), 0.0f, 12000.0f));
            const float ang = std::atan2(to.y, to.x) + aim_error_;
            in.yaw = yaw_for({std::cos(ang), std::sin(ang)});
            in.buttons = kBtnFire;
        }
        sim.set_hero_input(player, in);
        return;
    }
    if (!homing && plan.kind == Errand::None && distance(h.pos, goal) < 4.0f) {
        in.buttons = (uint32_t(clock_ * 2.0) % 2) ? kBtnPlant : 0;
        in.yaw = yaw_for(map.start("thebes") - h.pos);
        sim.set_hero_input(player, in);
        return;
    }

    route_age_ += sim.dt();
    if (route_.empty() || route_index_ >= route_.size() || distance(route_goal_, goal) > 1.0f || route_age_ > 2.0) {
        route_ = map.find_path(h.pos, goal);
        route_index_ = 0;
        route_goal_ = goal;
        route_age_ = 0;
    }
    while (route_index_ < route_.size() && distance(h.pos, route_[route_index_]) < 1.2f) ++route_index_;
    if (route_index_ < route_.size()) {
        Vec2 way = normalized(route_[route_index_] - h.pos);
        if (clock_ < shy_until_) way = way_past(map, h.pos, way, goal, shy_at_, shy_radius_);
        in.yaw = yaw_for(way);
        in.move_y = 127;
    }
    sim.set_hero_input(player, in);
}

}  // namespace gorgo::game
