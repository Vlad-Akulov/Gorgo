#include "gorgo/game/schema.h"

#include "gorgo/net/byte_stream.h"

namespace gorgo::game {

using gorgo::net::ByteReader;
using gorgo::net::ByteWriter;

const char* to_string(Faction f) {
    switch (f) {
        case Faction::Sparta: return "sparta";
        case Faction::Thebes: return "thebes";
        case Faction::Argo: return "argo";
        case Faction::Gods: return "gods";
        case Faction::Merchants: return "merchants";
        case Faction::Spectator: return "spectator";
        case Faction::Athens: return "athens";
        case Faction::None: break;
    }
    return "none";
}

namespace {
void put_i32(ByteWriter& w, int32_t v) { w.u32(uint32_t(v)); }
void put_i16(ByteWriter& w, int16_t v) { w.u16(uint16_t(v)); }
int32_t get_i32(ByteReader& r) { return int32_t(r.u32()); }
int16_t get_i16(ByteReader& r) { return int16_t(r.u16()); }
}  // namespace

void UnitState::pack(std::span<uint8_t> out) const {
    ByteWriter w(out);
    put_i32(w, x_cm); put_i32(w, y_cm);
    w.u16(hp); w.u8(heading); w.u8(kind); w.u8(faction); w.u8(flags); w.u8(order); w.u8(owner);
}
std::optional<UnitState> UnitState::unpack(std::span<const uint8_t> in) {
    if (in.size() != kUnitStateSize) return std::nullopt;
    ByteReader r(in);
    UnitState s;
    s.x_cm = get_i32(r); s.y_cm = get_i32(r);
    s.hp = r.u16(); s.heading = r.u8(); s.kind = r.u8(); s.faction = r.u8(); s.flags = r.u8(); s.order = r.u8(); s.owner = r.u8();
    return r.ok() ? std::optional<UnitState>(s) : std::nullopt;
}

void HeroState::pack(std::span<uint8_t> out) const {
    ByteWriter w(out);
    put_i32(w, x_cm); put_i32(w, y_cm); put_i16(w, z_cm);
    w.u16(yaw); put_i16(w, pitch); w.u16(hp);
    w.u8(rage); w.u8(flags); w.u8(cooldown); w.u8(owner);
    put_i16(w, vx_cms); put_i16(w, vy_cms);
    w.u16(input_seq); put_i16(w, vz_cms); w.u8(dash_ms); w.u8(bash_cd_cs); w.u8(slow_pct); w.u8(reserved);
}
std::optional<HeroState> HeroState::unpack(std::span<const uint8_t> in) {
    if (in.size() != kHeroStateSize) return std::nullopt;
    ByteReader r(in);
    HeroState s;
    s.x_cm = get_i32(r); s.y_cm = get_i32(r); s.z_cm = get_i16(r);
    s.yaw = r.u16(); s.pitch = get_i16(r); s.hp = r.u16();
    s.rage = r.u8(); s.flags = r.u8(); s.cooldown = r.u8(); s.owner = r.u8();
    s.vx_cms = get_i16(r); s.vy_cms = get_i16(r);
    s.input_seq = r.u16(); s.vz_cms = get_i16(r); s.dash_ms = r.u8(); s.bash_cd_cs = r.u8(); s.slow_pct = r.u8(); s.reserved = r.u8();
    if (s.slow_pct > 100) return std::nullopt;
    return r.ok() ? std::optional<HeroState>(s) : std::nullopt;
}

void BuildingState::pack(std::span<uint8_t> out) const {
    ByteWriter w(out);
    put_i32(w, x_cm); put_i32(w, y_cm);
    w.u16(hp); w.u8(kind); w.u8(faction); w.u8(progress); w.u8(flags); w.u8(owner); w.u8(queued);
}
std::optional<BuildingState> BuildingState::unpack(std::span<const uint8_t> in) {
    if (in.size() != kBuildingStateSize) return std::nullopt;
    ByteReader r(in);
    BuildingState s;
    s.x_cm = get_i32(r); s.y_cm = get_i32(r);
    s.hp = r.u16(); s.kind = r.u8(); s.faction = r.u8(); s.progress = r.u8(); s.flags = r.u8(); s.owner = r.u8(); s.queued = r.u8();
    return r.ok() ? std::optional<BuildingState>(s) : std::nullopt;
}

void NodeState::pack(std::span<uint8_t> out) const {
    ByteWriter w(out);
    put_i32(w, x_cm); put_i32(w, y_cm);
    w.u8(owner); w.u8(progress); w.u8(reserved[0]); w.u8(reserved[1]);
}
std::optional<NodeState> NodeState::unpack(std::span<const uint8_t> in) {
    if (in.size() != kNodeStateSize) return std::nullopt;
    ByteReader r(in);
    NodeState s;
    s.x_cm = get_i32(r); s.y_cm = get_i32(r);
    s.owner = r.u8(); s.progress = r.u8(); s.reserved[0] = r.u8(); s.reserved[1] = r.u8();
    return r.ok() ? std::optional<NodeState>(s) : std::nullopt;
}

void PlayerState::pack(std::span<uint8_t> out) const {
    ByteWriter w(out);
    w.u32(bronze); w.u16(kleos); w.u8(faction); w.u8(seat); w.u8(hero_alive); w.u8(respawn_ds); w.u8(standards);
    for (uint8_t b : reserved) w.u8(b);
    w.u8(goods); w.u8(pelts); w.u8(adamant); w.u8(city_gear); w.u8(city_pelts); w.u32(armory);
    for (uint8_t b : takes) w.u8(b);
}
std::optional<PlayerState> PlayerState::unpack(std::span<const uint8_t> in) {
    if (in.size() != kPlayerStateSize) return std::nullopt;
    ByteReader r(in);
    PlayerState s;
    s.bronze = r.u32(); s.kleos = r.u16(); s.faction = r.u8(); s.seat = r.u8(); s.hero_alive = r.u8(); s.respawn_ds = r.u8(); s.standards = r.u8();
    for (auto& b : s.reserved) b = r.u8();
    s.goods = r.u8(); s.pelts = r.u8(); s.adamant = r.u8(); s.city_gear = r.u8(); s.city_pelts = r.u8(); s.armory = r.u32();
    for (auto& b : s.takes) b = r.u8();
    return r.ok() ? std::optional<PlayerState>(s) : std::nullopt;
}

void MatchState::pack(std::span<uint8_t> out) const {
    ByteWriter w(out);
    w.u16(sparta_kleos); w.u16(thebes_kleos); w.u16(seconds_left); w.u8(phase); w.u8(winner); w.u16(kleos_goal); w.u16(athens_kleos); w.u16(merchant_kleos);
    for (uint8_t b : reserved) w.u8(b);
    for (uint16_t b : relations) w.u16(b);
    for (const auto& side : from)
        for (uint16_t b : side) w.u16(b);
    for (uint8_t b : events_won) w.u8(b);
    w.u8(loan_state);
    for (uint8_t b : loan_owed) w.u8(b);
    for (uint8_t b : loan_left) w.u8(b);
}
std::optional<MatchState> MatchState::unpack(std::span<const uint8_t> in) {
    if (in.size() != kMatchStateSize) return std::nullopt;
    ByteReader r(in);
    MatchState s;
    s.sparta_kleos = r.u16(); s.thebes_kleos = r.u16(); s.seconds_left = r.u16(); s.phase = r.u8(); s.winner = r.u8(); s.kleos_goal = r.u16(); s.athens_kleos = r.u16(); s.merchant_kleos = r.u16();
    for (auto& b : s.reserved) b = r.u8();
    for (auto& b : s.relations) b = r.u16();
    for (auto& side : s.from)
        for (auto& b : side) b = r.u16();
    for (auto& b : s.events_won) b = r.u8();
    s.loan_state = r.u8();
    for (auto& b : s.loan_owed) b = r.u8();
    for (auto& b : s.loan_left) b = r.u8();
    return r.ok() ? std::optional<MatchState>(s) : std::nullopt;
}

void MonsterState::pack(std::span<uint8_t> out) const {
    ByteWriter w(out);
    put_i32(w, x_cm); put_i32(w, y_cm);
    w.u16(heading); w.u16(id); w.u8(mode); w.u8(flags); w.u8(kind); w.u8(reserved);
}
std::optional<MonsterState> MonsterState::unpack(std::span<const uint8_t> in) {
    if (in.size() != kMonsterStateSize) return std::nullopt;
    ByteReader r(in);
    MonsterState s;
    s.x_cm = get_i32(r); s.y_cm = get_i32(r);
    s.heading = r.u16(); s.id = r.u16(); s.mode = r.u8(); s.flags = r.u8(); s.kind = r.u8(); s.reserved = r.u8();
    if (s.kind > 3 || s.mode > (s.kind == 3 ? 4 : 2) || (s.flags & ~3u) != 0) return std::nullopt;  // kind 3 is the Labyrinth Minotaur (nav.h modes 0..4)
    return r.ok() ? std::optional<MonsterState>(s) : std::nullopt;
}

void AttackFxState::pack(std::span<uint8_t> out) const {
    ByteWriter w(out);
    put_i32(w, x_cm); put_i32(w, y_cm);
    w.u16(heading); w.u16(owner); w.u16(size_cm); w.u8(shape); w.u8(age);
}
std::optional<AttackFxState> AttackFxState::unpack(std::span<const uint8_t> in) {
    if (in.size() != kAttackFxSize) return std::nullopt;
    ByteReader r(in);
    AttackFxState s;
    s.x_cm = get_i32(r); s.y_cm = get_i32(r);
    s.heading = r.u16(); s.owner = r.u16(); s.size_cm = r.u16(); s.shape = r.u8(); s.age = r.u8();
    if (s.shape > uint8_t(FxShape::Streak)) return std::nullopt;
    return r.ok() ? std::optional<AttackFxState>(s) : std::nullopt;
}

gorgo::net::Schema make_schema() {
    gorgo::net::Schema s;
    // Heroes and units are what the shooter most needs fresh, so they carry the most weight.
    s.add(kTypeHero, kHeroStateSize, 4.0);
    s.add(kTypeUnit, kUnitStateSize, 2.0);
    s.add(kTypeBuilding, kBuildingStateSize, 1.0);
    s.add(kTypeNode, kNodeStateSize, 0.2);
    s.add(kTypeShrine, kNodeStateSize, 0.2);
    s.add(kTypeObjective, kNodeStateSize, 0.2);
    s.add(kTypeGodFx, kNodeStateSize, 0.2);
    s.add(kTypePort, kNodeStateSize, 0.2);
    s.add(kTypeShop, kNodeStateSize, 0.2);
    s.add(kTypePlayer, kPlayerStateSize, 3.0);
    s.add(kTypeMatch, kMatchStateSize, 3.0);
    s.add(kTypeAttackFx, kAttackFxSize, 1.0);  // brief and fast: refreshed every snapshot
    s.add(kTypeMonster, kMonsterStateSize, 0.5);  // slow movers: low weight, refreshed when there is room
    return s;
}

}  // namespace gorgo::game
