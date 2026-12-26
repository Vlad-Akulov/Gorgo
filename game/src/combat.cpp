// Projectiles, melee weapons and their effects (see weapons.h and docs/prototype.md, "Weapons and projectiles").
#include <algorithm>
#include <cmath>

#include "sim_tuning.h"

#include "gorgo/game/sim.h"

namespace gorgo::game {

namespace {
constexpr float kPi = 3.14159265358979f;
constexpr float kEyeHeight = 1.5f;            // projectiles leave the hero at this height above his feet
constexpr float kProjMaxAge = 6.0f;
constexpr float kProjStep = 0.35f;            // metres per physics sub-step, small enough not to tunnel through a unit
constexpr float kReturnWindow = 0.3f;  // a shield raised this shortly before a stone or bolt lands sends it back
constexpr int kReturnDamage = 3;       // ... hitting this many times as hard
// The elevation that carries a throw of this speed and gravity `reach` metres out and `rise` up (the low arc).
float arc_pitch(float speed, float gravity, float reach, float rise) {
    const float v2 = speed * speed, root = v2 * v2 - gravity * (gravity * reach * reach + 2.0f * rise * v2);
    return root > 0 ? std::atan((v2 - std::sqrt(root)) / (gravity * reach)) : kPi / 4.0f;
}
constexpr float kSlamInto = 1.0f;     // metres of a shove cut short by rock or wall before it counts as a crash
constexpr float kCrashPerMetre = 12.0f;    // damage per metre of shove the obstacle stopped
constexpr float kCrashStun = 1.0f;
constexpr int kShieldFrontPct = 55;
constexpr float kBurnSeconds = tuning::kBurnSeconds, kBurnDps = 6.0f;
constexpr float kChillSeconds = 3.0f;
constexpr float kHeavyKnock = 4.0f, kHeavyStun = 0.6f;
constexpr float kArcRadius = 5.0f;  // how far lightning jumps from the unit struck
constexpr int kArcPct = 50, kThirstHeal = 8;
constexpr float kSlamReach = 4.5f, kSlamStun = 1.5f;
constexpr float kComboWindow = 0.8f;
constexpr float kHighGround = 1.2f;     // metres of hill between thrower and target ...
constexpr int kHighGroundPct = 150;     // ... make the throw land this much harder

Vec2 dir_of(float a) { return {std::cos(a), std::sin(a)}; }
float dot2(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }
float unit_height(float radius) { return radius * 3.6f + 0.65f; }  // a little over the model's head
float unit_height(UnitKind k) { return k == UnitKind::Ballista ? 1.5f : unit_height(stats_of(k).radius); }  // the ballista is long and low
constexpr float kTrunkHeight = 2.5f;
float segment_distance(Vec2 p, Vec2 a, Vec2 b) {
    const Vec2 ab = b - a;
    const float l2 = dot2(ab, ab);
    const float t = l2 > 0 ? std::clamp(dot2(p - a, ab) / l2, 0.0f, 1.0f) : 0.0f;
    return distance(p, a + ab * t);
}
}  // namespace

WeaponDef Sim::hero_weapon(const Hero& h) const {
    if (h.weapon == 0 || h.weapon >= kWeaponBases || h.owner >= players_.size()) return {};
    const uint8_t fx = players_[h.owner].arsenal[h.weapon];
    if (fx == 0) return {};
    return {WeaponBase(h.weapon), WeaponEffect(fx)};
}

void Sim::cycle_weapon(Hero& h) {
    if (h.owner >= players_.size()) return;
    const auto& owned = players_[h.owner].arsenal;
    for (int i = 1; i <= kWeaponBases; ++i) {
        const int next = (int(h.weapon) + i) % kWeaponBases;
        if (next == 0 || owned[size_t(next)] != 0) {
            h.weapon = uint8_t(next);
            return;
        }
    }
}

void Sim::use_weapon(Hero& h) {
    const WeaponDef w = hero_weapon(h);
    const WeaponStats& s = weapon_stats(w.base);
    // upgrades that speed the throw speed every weapon up by the same ratio
    h.javelin_cd = s.period * javelin_period(h.owner) / kJavelinPeriod;
    if (s.melee) swing_weapon(h, w);
    else
        for (float off : shot_fan(h.owner)) {
            if (in_maze(h.pos)) fire_javelin_dir(h, dir_of(h.yaw + off), s.damage_pct, w);  // flat and instant down there
            else launch_projectile(h, w, h.yaw + off, 100);
        }
}

// Which ways a throw goes: straight ahead, and once Artemis' Hunt is done a second one close beside it.
std::vector<float> Sim::shot_fan(uint8_t player) const {
    const int extra = boon(player, PactBoon::ExtraShot);
    if (extra >= 2) return {0.0f, 0.035f, -0.035f};
    return extra == 1 ? std::vector<float>{0.0f, 0.035f} : std::vector<float>{0.0f};
}

// The bow is drawn while fire is held and looses on release: a snatched shot is slow and weak, a full one hits hard.
bool Sim::tick_bow(Hero& h, bool held, float dt) {
    const WeaponDef w = hero_weapon(h);
    if (w.base != WeaponBase::Bow) {
        h.draw = 0;
        return false;
    }
    if (h.guarding) {
        h.draw = 0;  // raising the shield lets the string down
    } else if (held && h.javelin_cd <= 0 && h.draw < kBowTired) {
        h.draw += dt;
    } else if (h.draw > 0) {
        const float power = std::min(1.0f, h.draw / kBowFull);
        h.draw = 0;
        h.javelin_cd = weapon_stats(w.base).period * javelin_period(h.owner) / kJavelinPeriod;
        const int pct = int(std::lround(60.0f + 180.0f * power * power));
        for (float off : shot_fan(h.owner)) {
            if (in_maze(h.pos)) fire_javelin_dir(h, dir_of(h.yaw + off), pct, w);  // flat and instant down there
            else launch_projectile(h, w, h.yaw + off, pct, 0.55f + 0.6f * power);
        }
    }
    return true;
}

void Sim::launch_projectile(Hero& h, const WeaponDef& w, float yaw, int damage_pct, float speed_scale) {
    const WeaponStats& s = weapon_stats(w.base);
    Projectile p;
    p.id = next_projectile_++;
    p.owner = h.owner;
    p.weapon = w;
    const float range_scale = javelin_range(h.owner) / kJavelinBaseRange;  // the range upgrade makes every throw faster
    const float speed = s.speed * std::sqrt(range_scale) * speed_scale;
    const float pitch = std::clamp(h.pitch, -0.6f, 1.2f);
    const Vec2 d = dir_of(yaw);
    p.pos = h.pos + d * 0.8f;
    p.z = h.z + kEyeHeight;
    p.vel = d * (std::cos(pitch) * speed);
    p.vz = std::sin(pitch) * speed;
    p.damage = javelin_damage(h.owner) * s.damage_pct / 100 * damage_pct / 100;
    p.from_ground = map_->ground_height(h.pos);
    p.from = h.pos;
    projectiles_.push_back(p);
    // The hitscan-era Fire event stays: the Argo pocket's disc and the harness read it. Its length is the flat range.
    emit({Event::Type::Fire, h.id, h.owner, h.pos, d, int(std::lround(map_->ray_distance(h.pos, d, javelin_range(h.owner)) * 100.0f))});
    const int pitch_code = int(std::lround(pitch * 180.0f / kPi * 10.0f)) + 900;
    emit({Event::Type::ProjLaunch, p.id, weapon_code(w), p.pos, d, (pitch_code << 16) | int(std::lround(speed * 10.0f))});
}

bool Sim::shield_faces(const Hero& h, Vec2 travel) { return h.guarding && dot2(travel, dir_of(h.yaw)) < -0.4f; }

void Sim::launch_at_hero(const Hero& h, Vec2 from, float from_height, uint8_t owner, uint8_t code, int damage, float lead, int kleos_pct, bool armored) {
    const EnemyShot shot = enemy_shot(code);
    const Vec2 aim = h.pos + h.vel * lead;
    const float d = std::max(0.5f, distance(from, aim));
    const Vec2 dir = d > 0.5f ? (aim - from) * (1.0f / d) : Vec2{1, 0};
    Projectile p;
    p.id = next_projectile_++;
    p.owner = owner;
    p.at_hero = true;
    p.shot = code;
    p.damage = damage;
    p.kleos_pct = kleos_pct;
    p.armored = armored;
    p.pos = from + dir * 0.6f;
    p.z = map_->ground_height(from) + from_height;
    // the low arc that lands on his chest
    const float pitch = arc_pitch(shot.speed, shot.gravity, std::max(0.3f, d - 0.6f), h.z + 1.1f - p.z);
    p.from = from;
    p.vel = dir * (std::cos(pitch) * shot.speed);
    p.vz = std::sin(pitch) * shot.speed;
    projectiles_.push_back(p);
    const int pitch_code = int(std::lround(pitch * 180.0f / kPi * 10.0f)) + 900;
    emit({Event::Type::ProjLaunch, p.id, code, p.pos, dir, (pitch_code << 16) | int(std::lround(shot.speed * 10.0f))});
}

void Sim::spit_fire(Vec2 from, float from_height, Vec2 at, float at_z) {
    const float d = std::max(0.5f, distance(from, at));
    const Vec2 dir = (at - from) * (1.0f / d);
    Projectile p;
    p.id = next_projectile_++;
    p.owner = 255;  // nobody's: it burns every side
    p.at_hero = true;
    p.shot = kFireCode;
    p.damage = kFireHero;
    p.kleos_pct = 0;
    p.pos = p.from = from;
    p.z = map_->ground_height(from) + from_height;
    const float pitch = arc_pitch(kFireShot.speed, kFireShot.gravity, d, at_z - p.z);
    p.vel = dir * (std::cos(pitch) * kFireShot.speed);
    p.vz = std::sin(pitch) * kFireShot.speed;
    projectiles_.push_back(p);
    const int pitch_code = int(std::lround(pitch * 180.0f / kPi * 10.0f)) + 900;
    emit({Event::Type::ProjLaunch, p.id, kFireCode, p.pos, dir, (pitch_code << 16) | int(std::lround(kFireShot.speed * 10.0f))});
}

// A shot met by a freshly raised shield becomes the hero's own throw, aimed at where it was thrown from.
void Sim::return_shot(Projectile& p, const Hero& h) {
    emit({Event::Type::ProjLand, p.id, 6, p.pos, {}, int(p.z * 100.0f)});  // the clang; the old stone is gone
    const bool bolt = p.shot == kBoltCode;
    const EnemyShot shot = enemy_shot(p.shot);
    const float d = std::max(0.5f, distance(p.pos, p.from));
    const Vec2 dir = (p.from - p.pos) * (1.0f / d);
    const float pitch = arc_pitch(shot.speed, shot.gravity, std::max(0.3f, d), map_->ground_height(p.from) + 1.0f - p.z);
    p.id = next_projectile_++;
    p.owner = h.owner;
    p.at_hero = false;
    p.weapon = {bolt ? WeaponBase::Bow : WeaponBase::Javelin, WeaponEffect::None};  // flies under the same gravity
    p.damage *= kReturnDamage;
    p.from_ground = map_->ground_height(h.pos);
    p.age = 0;
    p.vel = dir * (std::cos(pitch) * shot.speed);
    p.vz = std::sin(pitch) * shot.speed;
    const int pitch_code = int(std::lround(pitch * 180.0f / kPi * 10.0f)) + 900;
    emit({Event::Type::ProjLaunch, p.id, p.shot, p.pos, dir, (pitch_code << 16) | int(std::lround(shot.speed * 10.0f))});
}

// What a hit does to a Theban unit beyond the damage: shields, the back, and the weapon's effect.
void Sim::apply_weapon_hit(Unit& u, const WeaponDef& w, int dmg, Vec2 dir, uint8_t owner, bool guarded) {
    const WeaponStats& s = weapon_stats(w.base);
    const float facing = dot2(dir, dir_of(u.heading));
    if (u.kind == UnitKind::Shieldwall && u.shield_broken <= 0) {
        if (guarded && facing < -0.5f) dmg = std::max(1, dmg * kShieldFrontPct / 100);
        else if (facing > 0.5f) dmg *= 2;  // the back is open
    } else if (u.kind == UnitKind::Shieldwall && facing > 0.5f) {
        dmg *= 2;
    }
    if (u.kind == UnitKind::Brute && facing > 0.5f) dmg *= 3;  // the back is soft
    // a maul smashes the shield aside, and so does a falling axe
    if ((w.base == WeaponBase::Maul || w.base == WeaponBase::Axe) && u.kind == UnitKind::Shieldwall) u.shield_broken = tuning::kShieldBreakTime;
    damage_unit(u, dmg, owner);
    if (w.effect == WeaponEffect::Arc) arc_from(u.pos, u.id, dmg * kArcPct / 100, owner);
    if (u.hp <= 0) {
        if (w.effect == WeaponEffect::Thirst) slake(owner);
        return;
    }
    float knock = s.knock;
    switch (w.effect) {
        case WeaponEffect::Burn: u.burn = kBurnSeconds, u.burn_owner = owner; break;
        case WeaponEffect::Chill: u.chill = kChillSeconds; break;
        case WeaponEffect::Heavy: knock += kHeavyKnock, u.stun = std::max(u.stun, kHeavyStun); break;
        default: break;
    }
    if (owner < players_.size() && players_[owner].brand > 0) u.burn = kBurnSeconds, u.burn_owner = owner;
    if (knock > 0) {
        const Vec2 from = u.pos;
        u.pos = slide(u.pos, dir * knock, stats_of(u.kind).radius);
        u.path.clear();
        const float stopped = knock - distance(from, u.pos);
        if (stopped >= kSlamInto) {  // hurled into rock or a wall
            u.stun = std::max(u.stun, kCrashStun);
            damage_unit(u, int(stopped * kCrashPerMetre), owner);
            if (u.hp <= 0 && w.effect == WeaponEffect::Thirst) slake(owner);  // the wall's kill is the thrower's too
        }
    }
}

void Sim::slake(uint8_t owner) {
    if (Hero* h = hero_of(owner); h && h->alive) h->hp = std::min(hero_max_hp(owner), h->hp + kThirstHeal);
}

// The weapon's effect tells on the Minotaur as on any beast. Heavy staggers him out of a rush, Chill slows him: the
// Labyrinth's host reads both off Boss.
void Sim::strike_boss(const WeaponDef& w, int damage, uint8_t owner) {
    if (!hit_boss(damage, owner)) return;
    if (w.effect == WeaponEffect::Arc) arc_from(boss_.pos, kMinotaurEventId, damage * kArcPct / 100, owner);
    if (boss_.hp <= 0) {
        if (w.effect == WeaponEffect::Thirst) slake(owner);
        return;
    }
    if (w.effect == WeaponEffect::Burn || (owner < players_.size() && players_[owner].brand > 0)) boss_.burn = kBurnSeconds, boss_.burn_owner = owner;
    if (w.effect == WeaponEffect::Chill) boss_.chill = kChillSeconds;
    if (w.effect == WeaponEffect::Heavy) boss_.stagger = true;
}

void Sim::strike_beast(uint32_t id, const WeaponDef& w, int damage, Vec2 dir, uint8_t owner, int head) {
    if (!hit_beast(id, damage, owner, head)) return;
    auto it = beasts_.find(id);
    if (it == beasts_.end()) return;
    Beast& b = it->second;
    if (w.effect == WeaponEffect::Arc) arc_from(b.pos, id, damage * kArcPct / 100, owner);
    if (b.hp <= 0) {
        if (w.effect == WeaponEffect::Thirst) slake(owner);
        return;
    }
    if (w.effect == WeaponEffect::Burn || (owner < players_.size() && players_[owner].brand > 0)) b.burn = kBurnSeconds, b.burn_owner = owner;
    if (w.effect == WeaponEffect::Chill) b.chill = kChillSeconds;
    if (w.effect == WeaponEffect::Heavy && b.kind != kHydra) {  // knocked back and off its stride: a rush it was gathering is lost
        if (!in_maze(b.pos)) b.pos = map_->move_and_slide(b.pos, dir * (kHeavyKnock * 0.5f), kBeastGirth);
        b.windup = b.rush_left = 0;
        b.winded = std::max(b.winded, kHeavyStun);
    }
}

// An arcing weapon: the blow jumps to the nearest other unit or beast. It does not jump again from there.
void Sim::arc_from(Vec2 at, uint32_t struck, int damage, uint8_t owner) {
    Unit* next = nullptr;
    float best = kArcRadius;
    for (auto& [id, o] : units_) {
        if (id == struck || o.hp <= 0 || o.owner == owner || friendly(owner, o.owner)) continue;
        const float d = distance(o.pos, at);
        if (d < best) best = d, next = &o;
    }
    uint32_t beast = 0;
    for (const auto& [id, b] : beasts_)
        if (id != struck && b.hp > 0 && distance(b.pos, at) < best) best = distance(b.pos, at), beast = id, next = nullptr;
    if (next) damage_unit(*next, damage, owner);
    else if (beast) hit_beast(beast, damage, owner);
}

// A Shieldwall covers what stands near it. A bash takes it out of it for a moment.
bool Sim::shielded(const Unit& u) const {
    for (const auto& [id, s] : units_) {
        if (s.kind != UnitKind::Shieldwall || s.hp <= 0 || s.shield_broken > 0 || (s.owner != u.owner && !friendly(s.owner, u.owner))) continue;
        if (distance(s.pos, u.pos) <= kShieldAura) return true;
    }
    return false;
}

void Sim::splash(Vec2 at, float radius, int damage, const WeaponDef& w, uint8_t owner, uint32_t except, bool thrown) {
    for (auto& [id, u] : units_) {
        if (u.hp <= 0 || id == except || friendly(owner, u.owner) || (thrown && shielded(u))) continue;
        const float d = distance(u.pos, at);
        if (d > radius + hit_radius(u)) continue;
        const Vec2 away = d > 0.01f ? normalized(u.pos - at) : Vec2{1, 0};
        WeaponDef plain = w;
        plain.effect = w.effect == WeaponEffect::Whirl ? WeaponEffect::None : w.effect;
        apply_weapon_hit(u, plain, damage, away, owner, false);
    }
    for (auto& [id, b] : beasts_) {
        if (b.hp <= 0 || id == except || beast_aloft(b) || distance(b.pos, at) > radius + beast_radius(b)) continue;
        strike_beast(id, {w.base, WeaponEffect::None}, damage, normalized(b.pos - at), owner);
    }
}

void Sim::swing_weapon(Hero& h, const WeaponDef& w) {
    const WeaponStats& s = weapon_stats(w.base);
    const Vec2 dir = dir_of(h.yaw);
    float reach = s.reach * (w.effect == WeaponEffect::Pierce ? 1.35f : 1.0f);
    bool full_circle = w.effect == WeaponEffect::Whirl;
    int pct = s.damage_pct;
    // Each melee weapon has its own trick (docs/features/weapon-tricks.md).
    const bool below = in_maze(h.pos);
    const bool slam = w.base == WeaponBase::Maul && h.z - (below ? 0.0f : map_->ground_height(h.pos)) > 0.15f;  // swung while off the ground
    const bool lance = w.base == WeaponBase::Spear && h.bash_cd > kBashPeriod - 0.7f;            // thrust out of a bash
    if (slam) reach = kSlamReach, full_circle = true;
    if (lance) reach *= 1.4f, pct = pct * 5 / 2;
    if (w.base == WeaponBase::Sword) {
        h.combo = h.combo_left > 0 ? h.combo + 1 : 1;
        h.combo_left = kComboWindow;
        if (h.combo >= 3) h.combo = 0, full_circle = true, pct *= 2;  // the third cut in a row sweeps all round
    }
    const float half_cos = full_circle ? -2.0f : std::cos(s.arc_deg * 0.5f * kPi / 180.0f);
    const int damage = javelin_damage(h.owner) * pct / 100;
    // value: the reach in cm, negative when the swing sweeps all round
    emit({Event::Type::Swing, h.id, weapon_code(w), h.pos, dir, int(std::lround(reach * 100.0f)) * (full_circle ? -1 : 1)});
    auto in_arc = [&](Vec2 at, float radius) {
        const Vec2 v = at - h.pos;
        const float d = length(v);
        if (d > reach + radius) return false;
        if (below && d > 0.3f && sight(h.pos, normalized(v), d) < d - radius) return false;  // a wall is in the way
        return d < 0.3f || dot2(normalized(v), dir) >= half_cos;
    };
    auto strike = [&](int amount) {
        for (auto& [id, u] : units_) {
            if (u.hp <= 0 || friendly(h.owner, u.owner) || !in_arc(u.pos, hit_radius(u))) continue;
            const Vec2 away = normalized(u.pos - h.pos);
            // a swing guarded by a shield from the front: a sword is turned aside, a maul is not
            apply_weapon_hit(u, w, amount, full_circle ? away : dir, h.owner, w.base != WeaponBase::Maul);
            if (slam && u.hp > 0) u.stun = std::max(u.stun, kSlamStun);
        }
        for (auto& [id, b] : beasts_)
            if (b.hp > 0 && !beast_aloft(b) && in_arc(b.pos, beast_radius(b))) strike_beast(id, w, amount, normalized(b.pos - h.pos), h.owner,
                                                                              b.kind == kHydra ? hydra_head_toward(b, h.pos, dir) : -1);
        if (below && boss_.alive && boss_.hp > 0 && in_arc(boss_.pos, 0.9f)) strike_boss(w, amount, h.owner);
        for (auto& [id, b] : buildings_)
            if (b.hp > 0 && b.faction == Faction::Thebes && !friendly(h.owner, b.owner) && in_arc(b.pos, 2.0f)) damage_building(b, amount * (100 - tuning::kBuildingArmourPct) / 100, h.owner);
    };
    strike(damage);
    if (blessed(h.owner, PactBoon::ExtraShot)) {  // Artemis' Hunt for a blade: a second cut follows at half the strength
        emit({Event::Type::Swing, h.id, weapon_code(w), h.pos, dir_of(h.yaw + 0.3f), int(std::lround(reach * 100.0f)) * (full_circle ? -1 : 1)});
        strike(damage / 2);
    }
}

void Sim::tick_status(float dt) {
    for (auto& [id, u] : units_) {
        if (u.hp <= 0) continue;
        u.chill = std::max(0.0f, u.chill - dt);
        if (u.burn > 0) {
            u.burn -= dt;
            u.burn_acc += kBurnDps * dt;
            if (u.burn_acc >= 3.0f) {
                const int dmg = int(u.burn_acc);
                u.burn_acc -= float(dmg);
                // (a fire lit before the Olympic truce is nobody's blow once it holds)
                damage_unit(u, dmg, truce_holds(u.burn_owner, u.owner) ? 255 : u.burn_owner);
            }
        } else {
            u.burn_acc = 0;
        }
    }
    for (auto& [id, b] : beasts_) {
        if (b.hp <= 0) {
            b.burn = b.chill = 0;
            continue;
        }
        b.chill = std::max(0.0f, b.chill - dt);
        if (b.burn > 0) {
            b.burn -= dt;
            b.burn_acc += kBurnDps * dt;
            if (b.burn_acc >= 3.0f) {
                const int dmg = int(b.burn_acc);
                b.burn_acc -= float(dmg);
                hit_beast(id, dmg, b.burn_owner);
            }
        } else {
            b.burn_acc = 0;
        }
    }
    if (!boss_.alive || boss_.hp <= 0) {
        boss_.burn = boss_.burn_acc = boss_.chill = 0;
        boss_.stagger = false;
        return;
    }
    boss_.chill = std::max(0.0f, boss_.chill - dt);
    if (boss_.burn > 0) {
        boss_.burn -= dt;
        boss_.burn_acc += kBurnDps * dt;
        if (boss_.burn_acc >= 3.0f) {
            const int dmg = int(boss_.burn_acc);
            boss_.burn_acc -= float(dmg);
            hit_boss(dmg, boss_.burn_owner);
        }
    } else {
        boss_.burn_acc = 0;
    }
}

void Sim::tick_projectiles(float dt) {
    for (size_t i = 0; i < projectiles_.size();) {
        Projectile& p = projectiles_[i];
        const bool sure = p.at_hero && p.shot == kSureBoltCode;
        const float gravity = sure ? 0.0f : !p.at_hero ? weapon_stats(p.weapon.base).gravity : enemy_shot(p.shot).gravity;
        if (sure)  // it turns after him as he moves; a shield or a wall still stops it
            for (const auto& [hid, hero] : heroes_) {
                if (!hero.alive || friendly(p.owner, hero.owner)) continue;
                const float dx = hero.pos.x - p.pos.x, dy = hero.pos.y - p.pos.y, dz = hero.z + 1.1f - p.z;
                const float len = std::max(0.01f, std::sqrt(dx * dx + dy * dy + dz * dz));
                p.vel = {dx / len * kBolt.speed, dy / len * kBolt.speed};
                p.vz = dz / len * kBolt.speed;
                break;
            }
        const float speed = std::max(1.0f, std::sqrt(p.vel.x * p.vel.x + p.vel.y * p.vel.y + p.vz * p.vz));
        const int steps = std::max(1, int(std::ceil(speed * dt / kProjStep)));
        const float h = dt / float(steps);
        bool done = false;
        int what = 0;
        uint32_t hit_unit = 0;
        for (int k = 0; k < steps && !done; ++k) {
            p.vz -= gravity * h;
            p.pos = p.pos + p.vel * h;
            p.z += p.vz * h;
            p.age += h;
            const Vec2 flat = normalized(p.vel);
            if (p.age > kProjMaxAge || p.pos.x < 0 || p.pos.y < 0 || p.pos.x > map_->world_width() || p.pos.y > map_->world_height()) {
                done = true, what = 0;
                break;
            }
            if (p.z <= map_->ground_height(p.pos)) {
                done = true, what = 0;
                break;
            }
            if (p.z < map_->blocker_height_tile(map_->tile_of(p.pos.x), map_->tile_of(p.pos.y)) ||
                (p.z - map_->ground_height(p.pos) < kTrunkHeight && map_->in_solid(p.pos))) {
                done = true, what = 1;
                break;
            }
            if (p.at_hero) {
                for (auto& [hid, hero] : heroes_) {
                    if (!hero.alive || friendly(p.owner, hero.owner) || distance(hero.pos, p.pos) > 0.75f) continue;
                    if (p.z < hero.z - 0.2f || p.z > hero.z + 2.0f) continue;
                    const bool fresh = hero.guard_for > 0 && hero.guard_for <= kReturnWindow;  // bashing into it counts
                    if (fresh && dot2(flat, dir_of(hero.yaw)) < -0.4f) {
                        return_shot(p, hero);  // met just in time: it flies back the way it came
                    } else if (shield_faces(hero, flat)) {
                        done = true, what = 6;  // rang off the shield
                    } else {
                        const bool hide = blessed(hero.owner, PactBoon::Nemean);  // the lion's hide turns most of it
                        const int hit = p.hero_damage ? p.hero_damage : p.damage;
                        damage_hero(hero, hide ? std::max(1, hit * config_.world_events.hide_pct / 100) : hit, p.kleos_pct, p.armored, p.owner);
                        done = true, what = 7;
                    }
                    hit_unit = hid;
                    break;
                }
                continue;  // it hurts nobody else
            }
            for (auto& [id, u] : units_) {
                if (u.hp <= 0 || u.owner == p.owner || friendly(p.owner, u.owner)) continue;
                const float r = hit_radius(u) + 0.3f;
                // anywhere it has been in the last moment counts: the player aims at a slightly old picture
                if (segment_distance(p.pos, u.seen, u.pos) > r) continue;
                if (p.z - map_->ground_height(u.pos) > (u.giant ? kGiantHeight : unit_height(u.kind))) continue;  // sailed over its head
                if (std::find(p.passed.begin(), p.passed.end(), id) != p.passed.end()) continue;
                int dmg = p.damage;
                if (p.from_ground - map_->ground_height(u.pos) > kHighGround) dmg = dmg * kHighGroundPct / 100;
                // a shield's aura stops everything thrown or shot, from any side: to hurt what stands in it he has to go in
                const bool blocked = shielded(u);
                if (blocked) {
                    emit({Event::Type::Hit, id, p.owner, u.pos, {}, 0});
                    done = true, what = 3;
                    break;
                }
                apply_weapon_hit(u, p.weapon, dmg, flat, p.owner, false);  // no shield in the way, or it would have stopped
                hit_unit = id;
                p.passed.push_back(id);
                if (p.weapon.effect == WeaponEffect::Pierce && ++p.pierced < tuning::kPierceMax) continue;
                done = true, what = 2;
                break;
            }
            if (done) break;
            for (auto& [id, b] : buildings_) {
                if (b.hp <= 0 || b.faction != Faction::Thebes || friendly(p.owner, b.owner) || p.z - map_->ground_height(b.pos) > 5.0f) continue;
                if (distance(b.pos, p.pos) > 2.2f) continue;
                if (towers_guard(b, p.from)) emit({Event::Type::Hit, b.id, p.owner, b.pos, {}, kHitGuarded});
                else damage_building(b, p.damage * (100 - tuning::kBuildingArmourPct) / 100, p.owner);
                done = true, what = 4;
                break;
            }
            if (done) break;
            for (auto& [id, b] : beasts_) {
                if (b.hp <= 0 || !beast_at_height(b, p.z - map_->ground_height(b.pos)) || segment_distance(p.pos, b.seen, b.pos) > beast_radius(b) + 0.3f) continue;
                if (std::find(p.passed.begin(), p.passed.end(), id) != p.passed.end() || beast_dodges(b, p)) continue;
                strike_beast(id, p.weapon, p.damage, flat, p.owner, b.kind == kHydra ? hydra_head_on_line(b, p, map_->ground_height(b.pos)) : -1);
                hit_unit = id;  // (a burst on landing does not hit it twice)
                p.passed.push_back(id);
                if (p.weapon.effect == WeaponEffect::Pierce && ++p.pierced < tuning::kPierceMax) continue;
                done = true, what = 5;
                break;
            }
            if (done) break;
        }
        if (!done) {
            ++i;
            continue;
        }
        if (p.at_hero && p.shot == kFireCode && what != 6) {  // a fireball bursts over whatever stands where it comes down
            for (auto& [id, u] : units_)
                if (u.hp > 0 && distance(u.pos, p.pos) <= kFireBurst + hit_radius(u) && p.z - map_->ground_height(u.pos) < 2.5f) damage_unit(u, kFireUnit, p.owner);
        }
        if (!p.at_hero && p.weapon.effect == WeaponEffect::Whirl) splash(p.pos, kWhirlRadius, p.damage * kWhirlPct / 100, p.weapon, p.owner, hit_unit, true);
        if (!p.at_hero && blessed(p.owner, PactBoon::Thunder)) {  // Zeus' Javelins: a bolt where it lands, through any shield
            splash(p.pos, config_.world_events.thunder_radius, p.damage, {p.weapon.base, WeaponEffect::None}, p.owner, hit_unit, false);
            what = 8;
        }
        emit({Event::Type::ProjLand, p.id, uint32_t(what), p.pos, {}, int(std::lround(std::max(0.0f, p.z) * 100.0f))});
        projectiles_.erase(projectiles_.begin() + std::ptrdiff_t(i));
    }
}

}  // namespace gorgo::game
