// 16-bit wrapping sequence numbers and a fixed-size ring buffer indexed by them.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace gorgo::net {

// True if a is newer than b, treating the 16-bit space as a circle.
// Valid as long as the two numbers are less than half the space (32768) apart.
constexpr bool seq_greater(uint16_t a, uint16_t b) {
    return ((a > b) && (a - b <= 32768)) || ((a < b) && (b - a > 32768));
}
constexpr bool seq_less(uint16_t a, uint16_t b) { return seq_greater(b, a); }

// Number of steps from `from` forward to `to`, modulo 2^16.
constexpr uint16_t seq_distance(uint16_t from, uint16_t to) { return uint16_t(to - from); }

// Ring buffer of N entries keyed by a 16-bit sequence number.
//
// Each slot remembers which sequence it holds, so a lookup for a sequence that
// was overwritten (or never stored) misses instead of returning stale data.
// When a newer sequence is inserted, every slot it skipped over is cleared, so
// an entry from 65536 sequences ago can never be mistaken for a current one.
template <typename T, size_t N>
class SequenceBuffer {
    static_assert(N > 0 && 65536 % N == 0, "N must divide 65536 so slots stay consistent across wraparound");
    static constexpr uint32_t kEmpty = 0xFFFFFFFFu;

public:
    SequenceBuffer() { reset(); }

    void reset() {
        next_ = 0;
        keys_.fill(kEmpty);
        for (auto& e : entries_) e = T{};
    }

    // One past the newest sequence inserted so far.
    uint16_t next_sequence() const { return next_; }

    // Returns nullptr if `seq` is too old to fit in the window.
    T* insert(uint16_t seq) {
        if (seq_less(seq, uint16_t(next_ - N))) return nullptr;
        if (seq_greater(uint16_t(seq + 1), next_)) {
            clear_range(next_, seq);
            next_ = uint16_t(seq + 1);
        }
        const size_t i = seq % N;
        keys_[i] = seq;
        entries_[i] = T{};
        return &entries_[i];
    }

    void remove(uint16_t seq) {
        const size_t i = seq % N;
        if (keys_[i] == seq) {
            keys_[i] = kEmpty;
            entries_[i] = T{};
        }
    }

    bool contains(uint16_t seq) const { return keys_[seq % N] == seq; }

    T* find(uint16_t seq) { return contains(seq) ? &entries_[seq % N] : nullptr; }
    const T* find(uint16_t seq) const { return contains(seq) ? &entries_[seq % N] : nullptr; }

private:
    // Clears slots for sequences in [from, to), at most N of them.
    void clear_range(uint16_t from, uint16_t to) {
        const uint16_t count = seq_distance(from, to);
        if (count >= N) {
            keys_.fill(kEmpty);
            for (auto& e : entries_) e = T{};
            return;
        }
        for (uint16_t k = 0; k < count; ++k) {
            const size_t i = uint16_t(from + k) % N;
            keys_[i] = kEmpty;
            entries_[i] = T{};
        }
    }

    uint16_t next_ = 0;
    std::array<uint32_t, N> keys_{};
    std::array<T, N> entries_{};
};

}  // namespace gorgo::net
