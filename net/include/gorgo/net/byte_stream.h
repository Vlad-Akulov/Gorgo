// Bounds-checked little-endian byte reader and writer.
//
// Every read and write checks bounds. On the first failure the stream latches
// into an error state, and all later operations become no-ops that return
// zero. Callers parse a whole packet and then check ok() once, instead of
// checking after every field. This keeps decoders short while making it
// impossible to read past the end of a buffer, which is the main way a
// hostile or corrupted packet could crash the server.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

namespace gorgo::net {

class ByteWriter {
public:
    explicit ByteWriter(std::span<uint8_t> buffer) : buf_(buffer) {}

    void u8(uint8_t v) { put(&v, 1); }
    void u16(uint16_t v) {
        uint8_t b[2] = {uint8_t(v), uint8_t(v >> 8)};
        put(b, 2);
    }
    void u32(uint32_t v) {
        uint8_t b[4] = {uint8_t(v), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24)};
        put(b, 4);
    }
    void u64(uint64_t v) {
        u32(uint32_t(v));
        u32(uint32_t(v >> 32));
    }
    void bytes(std::span<const uint8_t> data) { put(data.data(), data.size()); }
    void zeros(size_t n) {
        if (!reserve(n)) return;
        std::memset(buf_.data() + pos_, 0, n);
        pos_ += n;
    }

    // Overwrites 2 bytes at an earlier position, used to patch in a count.
    void patch_u16(size_t at, uint16_t v) {
        if (!ok_ || at + 2 > pos_) {
            ok_ = false;
            return;
        }
        buf_[at] = uint8_t(v);
        buf_[at + 1] = uint8_t(v >> 8);
    }

    // Overwrites 4 bytes at an earlier position, used to patch in a checksum.
    void patch_u32(size_t at, uint32_t v) {
        if (!ok_ || at + 4 > pos_) {
            ok_ = false;
            return;
        }
        uint8_t* p = buf_.data() + at;
        p[0] = uint8_t(v);
        p[1] = uint8_t(v >> 8);
        p[2] = uint8_t(v >> 16);
        p[3] = uint8_t(v >> 24);
    }

    size_t size() const { return pos_; }
    size_t remaining() const { return buf_.size() - pos_; }
    bool ok() const { return ok_; }
    std::span<const uint8_t> written() const { return buf_.first(pos_); }

private:
    bool reserve(size_t n) {
        if (!ok_ || n > buf_.size() - pos_) {
            ok_ = false;
            return false;
        }
        return true;
    }
    void put(const void* src, size_t n) {
        if (!reserve(n)) return;
        if (n) std::memcpy(buf_.data() + pos_, src, n);
        pos_ += n;
    }

    std::span<uint8_t> buf_;
    size_t pos_ = 0;
    bool ok_ = true;
};

class ByteReader {
public:
    explicit ByteReader(std::span<const uint8_t> buffer) : buf_(buffer) {}

    uint8_t u8() {
        uint8_t b[1]{};
        get(b, 1);
        return b[0];
    }
    uint16_t u16() {
        uint8_t b[2]{};
        get(b, 2);
        return uint16_t(b[0] | (b[1] << 8));
    }
    uint32_t u32() {
        uint8_t b[4]{};
        get(b, 4);
        return uint32_t(b[0]) | (uint32_t(b[1]) << 8) | (uint32_t(b[2]) << 16) | (uint32_t(b[3]) << 24);
    }
    uint64_t u64() {
        uint64_t lo = u32();
        uint64_t hi = u32();
        return lo | (hi << 32);
    }
    // Returns a view into the underlying buffer, or an empty span on failure.
    std::span<const uint8_t> bytes(size_t n) {
        if (!ok_ || n > buf_.size() - pos_) {
            ok_ = false;
            return {};
        }
        auto out = buf_.subspan(pos_, n);
        pos_ += n;
        return out;
    }
    void skip(size_t n) { (void)bytes(n); }

    size_t position() const { return pos_; }
    size_t remaining() const { return ok_ ? buf_.size() - pos_ : 0; }
    bool ok() const { return ok_; }
    bool at_end() const { return ok_ && pos_ == buf_.size(); }

private:
    void get(void* dst, size_t n) {
        if (!ok_ || n > buf_.size() - pos_) {
            ok_ = false;
            return;
        }
        std::memcpy(dst, buf_.data() + pos_, n);
        pos_ += n;
    }

    std::span<const uint8_t> buf_;
    size_t pos_ = 0;
    bool ok_ = true;
};

}  // namespace gorgo::net
