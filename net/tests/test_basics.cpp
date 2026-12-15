// Building blocks: byte streams, sequence math, hashes, addresses, packet envelope.
#include <array>
#include <cstring>
#include <string_view>

#include "gorgo/net/address.h"
#include "gorgo/net/byte_stream.h"
#include "gorgo/net/hash.h"
#include "gorgo/net/protocol.h"
#include "gorgo/net/sequence.h"
#include "test.h"

using namespace gorgo::net;

TEST(byte_stream_round_trip) {
    std::array<uint8_t, 32> buf{};
    ByteWriter w(buf);
    w.u8(0xAB);
    w.u16(0x1234);
    w.u32(0xDEADBEEF);
    w.u64(0x0102030405060708ull);
    const uint8_t tail[3] = {7, 8, 9};
    w.bytes(tail);
    CHECK(w.ok());
    CHECK_EQ(w.size(), size_t(18));
    // Little-endian on the wire regardless of host.
    CHECK_EQ(buf[1], uint8_t(0x34));
    CHECK_EQ(buf[2], uint8_t(0x12));

    ByteReader r(w.written());
    CHECK_EQ(r.u8(), uint8_t(0xAB));
    CHECK_EQ(r.u16(), uint16_t(0x1234));
    CHECK_EQ(r.u32(), 0xDEADBEEFu);
    CHECK_EQ(r.u64(), 0x0102030405060708ull);
    auto t = r.bytes(3);
    CHECK(t.size() == 3 && t[2] == 9);
    CHECK(r.at_end());
}

TEST(byte_stream_overflow_latches) {
    std::array<uint8_t, 3> buf{};
    ByteWriter w(buf);
    w.u16(1);
    w.u16(2);  // does not fit
    CHECK(!w.ok());
    w.u8(3);   // still failed, writes nothing
    CHECK(!w.ok());
    CHECK_EQ(w.size(), size_t(2));

    const uint8_t data[3] = {1, 2, 3};
    ByteReader r(data);
    (void)r.u16();
    CHECK(r.ok());
    CHECK_EQ(r.u32(), 0u);  // past the end: returns zero
    CHECK(!r.ok());
    CHECK_EQ(r.u8(), uint8_t(0));
    CHECK(r.bytes(1).empty());
    CHECK_EQ(r.remaining(), size_t(0));

    // Huge lengths must not overflow the bounds check.
    ByteReader r2(data);
    CHECK(r2.bytes(size_t(-1)).empty());
    CHECK(!r2.ok());
}

TEST(sequence_wraparound) {
    CHECK(seq_greater(1, 0));
    CHECK(!seq_greater(0, 1));
    CHECK(seq_greater(0, 65535));       // 0 comes right after 65535
    CHECK(seq_greater(100, 65000));
    CHECK(!seq_greater(65000, 100));
    CHECK(seq_less(65535, 0));
    CHECK(!seq_greater(5, 5));
    CHECK_EQ(seq_distance(65530, 4), uint16_t(10));
}

TEST(sequence_buffer_basics) {
    SequenceBuffer<int, 16> b;
    *b.insert(0) = 10;
    *b.insert(1) = 11;
    CHECK(b.contains(0) && b.contains(1));
    CHECK_EQ(*b.find(1), 11);
    CHECK(!b.contains(16));  // same slot as 0, different sequence
    *b.insert(16) = 26;      // overwrites slot 0 and clears 2..15
    CHECK(!b.contains(0));
    CHECK(b.contains(16));
    CHECK(b.find(0) == nullptr);
    CHECK_EQ(b.next_sequence(), uint16_t(17));
    CHECK(b.insert(0) == nullptr);  // too old for the window
    b.remove(16);
    CHECK(!b.contains(16));
}

TEST(sequence_buffer_clears_skipped_slots_across_wrap) {
    SequenceBuffer<int, 16> b;
    uint16_t s = 0;
    for (int i = 0; i < 70000; ++i) *b.insert(s++) = i;  // wraps past 65535
    CHECK(b.contains(uint16_t(s - 1)));
    // A jump forward clears everything it skipped, so nothing stale survives.
    *b.insert(uint16_t(s + 40)) = 1;
    for (uint16_t k = 0; k < 16; ++k) {
        if (uint16_t(s + 40 - k) != uint16_t(s + 40)) CHECK(!b.contains(uint16_t(s + 40 - k)));
    }
}

TEST(crc32_known_vector) {
    const std::string_view text = "123456789";
    CHECK_EQ(crc32(std::span(reinterpret_cast<const uint8_t*>(text.data()), text.size())), 0xCBF43926u);
}

TEST(siphash_reference_vectors) {
    // From the SipHash paper: key = 00..0f, message = 00..(n-1).
    const SipKey key{0x0706050403020100ull, 0x0F0E0D0C0B0A0908ull};
    std::array<uint8_t, 15> msg{};
    for (uint8_t i = 0; i < msg.size(); ++i) msg[i] = i;
    CHECK_EQ(siphash24(key, std::span(msg.data(), 0)), 0x726FDB47DD0E0E31ull);
    CHECK_EQ(siphash24(key, std::span(msg.data(), 15)), 0xA129CA6149BE45E5ull);
}

TEST(rng_is_deterministic) {
    Rng a(42), b(42), c(43);
    for (int i = 0; i < 100; ++i) CHECK_EQ(a.next(), b.next());
    CHECK(a.next() != c.next());
    for (int i = 0; i < 1000; ++i) {
        const double u = a.uniform();
        CHECK(u >= 0.0 && u < 1.0);
    }
}

TEST(address_parse_and_print) {
    auto a = Address::parse("127.0.0.1:4000");
    CHECK(a.has_value());
    CHECK(a->family() == Address::Family::IPv4);
    CHECK_EQ(a->port(), uint16_t(4000));
    CHECK(a->to_string() == "127.0.0.1:4000");

    auto b = Address::parse("[::1]:5000");
    CHECK(b.has_value() && b->family() == Address::Family::IPv6 && b->port() == 5000);
    CHECK(b->to_string() == "[::1]:5000");

    auto c = Address::parse("::1");
    CHECK(c.has_value() && c->family() == Address::Family::IPv6 && c->port() == 0);

    CHECK(!Address::parse("999.0.0.1:1").has_value());
    CHECK(!Address::parse("1.2.3.4:70000").has_value());
    CHECK(!Address::parse("1.2.3.4:").has_value());
    CHECK(!Address::parse("[::1").has_value());
    CHECK(!Address::parse("").has_value());

    CHECK(*a == Address::ipv4(127, 0, 0, 1, 4000));
    CHECK(!(*a == Address::ipv4(127, 0, 0, 1, 4001)));
}

TEST(packet_envelope_rejects_wrong_protocol_and_corruption) {
    std::array<uint8_t, 64> buf{};
    ByteWriter w(buf);
    begin_packet(w, PacketType::Disconnect);
    w.u64(77);
    auto bytes = finish_packet(w, 0x1234);
    CHECK(!bytes.empty());

    ByteReader body(std::span<const uint8_t>{});
    auto t = open_packet(bytes, 0x1234, body);
    CHECK(t.has_value() && *t == PacketType::Disconnect);
    CHECK_EQ(body.u64(), uint64_t(77));

    CHECK(!open_packet(bytes, 0x1235, body).has_value());  // other protocol version

    std::array<uint8_t, 64> copy{};
    std::memcpy(copy.data(), bytes.data(), bytes.size());
    copy[7] ^= 0x01;  // single bit flip in the body
    CHECK(!open_packet(std::span(copy.data(), bytes.size()), 0x1234, body).has_value());

    CHECK(!open_packet(bytes.first(4), 0x1234, body).has_value());  // too short
}
