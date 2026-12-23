#include "gorgo/game/weapons.h"

#include <algorithm>
#include <array>

namespace gorgo::game {

namespace {
// name, melee, period, damage%, speed, gravity, reach, arc, knock
constexpr WeaponStats kStats[kWeaponBases] = {
    {"Javelin", false, 0.75f, 100, 62.0f, 9.0f, 0, 0, 0.0f},   // the starting weapon: a balanced throw
    {"Bow", false, 0.42f, 55, 88.0f, 5.0f, 0, 0, 0.0f},        // fast and flat, light hits, a shield stops it dead
    {"Axe", false, 1.25f, 200, 40.0f, 17.0f, 0, 0, 2.0f},      // a heavy lob that comes down steeply, over shields
    {"Maul", true, 1.15f, 210, 0, 0, 3.4f, 110.0f, 6.0f},      // wide, slow, throws units about, breaks shields
    {"Sword", true, 0.36f, 65, 0, 0, 2.5f, 130.0f, 1.2f},      // fast and short: many small cuts
    {"Spear", true, 0.7f, 135, 0, 0, 4.8f, 28.0f, 2.5f},       // a long thrust in a narrow line
};
constexpr const char* kEffects[kWeaponEffects] = {"", "Spinning", "Piercing", "Burning", "Chilling", "Heavy", "Arcing", "Thirsting"};

// splitmix64: small, deterministic and the same everywhere.
uint64_t mix(uint64_t& s) {
    uint64_t z = (s += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}
template <size_t N>
void shuffle(std::array<int, N>& a, uint64_t& s) {
    for (size_t i = N; i > 1; --i) std::swap(a[i - 1], a[size_t(mix(s) % i)]);
}
}  // namespace

const WeaponStats& weapon_stats(WeaponBase base) { return kStats[std::min<size_t>(size_t(base), kWeaponBases - 1)]; }
const char* effect_name(WeaponEffect e) { return kEffects[std::min<size_t>(size_t(e), kWeaponEffects - 1)]; }

std::string weapon_name(const WeaponDef& d) {
    std::string n = effect_name(d.effect);
    if (!n.empty()) n += ' ';
    return n + weapon_stats(d.base).name;
}

uint8_t weapon_code(const WeaponDef& d) { return uint8_t(uint8_t(d.base) * 8 + uint8_t(d.effect)); }
WeaponDef weapon_from_code(uint8_t c) {
    return {WeaponBase(std::min<int>(c / 8, kWeaponBases - 1)), WeaponEffect(std::min<int>(c % 8, kWeaponEffects - 1))};
}

WeaponDef weapon_offer(uint32_t seed, int slot) {
    slot = std::clamp(slot, 0, kWeaponOffers - 1);
    uint64_t s = uint64_t(seed) * 0x2545F4914F6CDD1Dull + 0x1234ABCDull;
    std::array<int, 2> ranged{int(WeaponBase::Bow), int(WeaponBase::Axe)};
    std::array<int, 3> melee{int(WeaponBase::Maul), int(WeaponBase::Sword), int(WeaponBase::Spear)};
    shuffle(ranged, s);
    shuffle(melee, s);
    // slot 2 is the other ranged weapon or another melee one
    const bool third_ranged = (mix(s) & 1) != 0;
    const int bases[kWeaponOffers] = {ranged[0], melee[0], third_ranged ? ranged[1] : melee[1]};
    std::array<int, kWeaponEffects - 1> fx{1, 2, 3, 4, 5, 6, 7};
    shuffle(fx, s);
    return {WeaponBase(bases[slot]), WeaponEffect(fx[size_t(slot)])};
}

}  // namespace gorgo::game
