// Checksums, keyed hashing and random numbers used by the protocol.
#pragma once

#include <cstdint>
#include <span>

namespace gorgo::net {

// CRC-32 (IEEE 802.3, the same polynomial as zlib). Detects corruption and
// mismatched protocol versions. It is not a security measure.
uint32_t crc32(std::span<const uint8_t> data, uint32_t crc = 0);

// SipHash-2-4: a keyed pseudo-random function. Used to mint connection
// challenge tokens that only the server can produce, so the server can stay
// stateless until a client proves it owns its source address.
struct SipKey {
    uint64_t k0 = 0;
    uint64_t k1 = 0;
};
uint64_t siphash24(const SipKey& key, std::span<const uint8_t> data);

// 64 bits from the operating system's secure random source.
uint64_t secure_random_u64();

// Small, fast, deterministic generator for simulation and tests (xoshiro256**).
class Rng {
public:
    explicit Rng(uint64_t seed);
    uint64_t next();
    // Uniform in [0, 1).
    double uniform();

private:
    uint64_t s_[4];
};

}  // namespace gorgo::net
