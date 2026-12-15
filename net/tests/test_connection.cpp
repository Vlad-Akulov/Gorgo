// Connection-level behaviour, driven directly without sockets or handshakes.
#include <array>
#include <deque>
#include <vector>

#include "gorgo/net/connection.h"
#include "gorgo/net/hash.h"
#include "test.h"

using namespace gorgo::net;

namespace {

constexpr size_t kBudget = 1000;

std::vector<uint8_t> write(Connection& c, double now) {
    std::vector<uint8_t> buf(kBudget);
    ByteWriter w(buf);
    c.write_payload(now, w, kBudget);
    CHECK(w.ok());
    buf.resize(w.size());
    return buf;
}

bool read(Connection& c, const std::vector<uint8_t>& packet, double now) {
    ByteReader r(packet);
    return c.read_payload(now, r);
}

std::vector<uint8_t> msg(uint32_t value, size_t size = 8) {
    std::vector<uint8_t> m(size, uint8_t(value * 31));
    for (size_t i = 0; i < 4 && i < size; ++i) m[i] = uint8_t(value >> (8 * i));
    return m;
}

uint32_t value_of(const std::vector<uint8_t>& m) {
    uint32_t v = 0;
    for (size_t i = 0; i < 4 && i < m.size(); ++i) v |= uint32_t(m[i]) << (8 * i);
    return v;
}

ConnectionConfig three_channels() {
    ConnectionConfig cfg;
    cfg.channels = {ChannelType::Reliable, ChannelType::Unreliable, ChannelType::UnreliableSequenced};
    return cfg;
}

}  // namespace

TEST(connection_rejects_bad_sends) {
    Connection c(three_channels());
    CHECK(!c.send(3, msg(1)));                                   // no such channel
    CHECK(!c.send(0, std::vector<uint8_t>(kMaxMessageSize + 1)));  // too big
    CHECK(c.send(0, std::vector<uint8_t>(kMaxMessageSize)));
}

TEST(connection_reliable_window_fills_when_peer_is_silent) {
    Connection c(three_channels());
    size_t accepted = 0;
    while (c.send(0, msg(uint32_t(accepted)))) ++accepted;
    CHECK_EQ(accepted, Connection::kReliableWindow);
}

TEST(connection_duplicate_packet_is_rejected) {
    Connection a(three_channels()), b(three_channels());
    a.send(1, msg(5));
    auto p = write(a, 0.0);
    CHECK(read(b, p, 0.0));
    CHECK(!read(b, p, 0.0));  // replayed
    std::vector<uint8_t> out;
    CHECK(b.receive(1, out) && value_of(out) == 5);
    CHECK(!b.receive(1, out));  // unreliable message delivered once, not twice
}

TEST(connection_malformed_packet_has_no_effect) {
    Connection a(three_channels()), b(three_channels());
    a.send(0, msg(1));
    auto p = write(a, 0.0);
    // Truncate in the middle of the message: the whole packet must be ignored
    // and must not be acked, or the reliable message would be lost for good.
    auto truncated = p;
    truncated.resize(p.size() - 2);
    CHECK(!read(b, truncated, 0.0));
    std::vector<uint8_t> out;
    CHECK(!b.receive(0, out));

    // b has received nothing valid, so its packet must not ack anything.
    auto reply = write(b, 0.01);
    CHECK(read(a, reply, 0.02));
    CHECK_EQ(a.stats().packets_acked, uint64_t(0));

    // The full packet still goes through afterwards.
    CHECK(read(b, p, 0.03));
    CHECK(b.receive(0, out) && value_of(out) == 1);
}

TEST(connection_reliable_resend_until_acked) {
    Connection a(three_channels()), b(three_channels());
    a.send(0, msg(42));
    (void)write(a, 0.0);  // lost
    // Not resent before the timeout...
    auto p1 = write(a, 0.01);
    CHECK(read(b, p1, 0.01));
    std::vector<uint8_t> out;
    CHECK(!b.receive(0, out));
    // ...and resent after it.
    auto p2 = write(a, 0.3);
    CHECK(read(b, p2, 0.3));
    CHECK(b.receive(0, out) && value_of(out) == 42);
    CHECK_EQ(a.stats().reliable_resends, uint64_t(1));

    // Once b's ack arrives, a stops resending.
    CHECK(read(a, write(b, 0.31), 0.32));
    const auto before = a.stats().reliable_resends;
    for (int i = 0; i < 10; ++i) (void)write(a, 1.0 + i);
    CHECK_EQ(a.stats().reliable_resends, before);
}

TEST(connection_unreliable_sequenced_drops_stale) {
    Connection a(three_channels()), b(three_channels());
    a.send(2, msg(1));
    auto p1 = write(a, 0.0);
    a.send(2, msg(2));
    auto p2 = write(a, 0.01);
    CHECK(read(b, p2, 0.02));
    CHECK(read(b, p1, 0.03));  // arrives late
    std::vector<uint8_t> out;
    CHECK(b.receive(2, out) && value_of(out) == 2);
    CHECK(!b.receive(2, out));  // message 1 was older, dropped
}

TEST(connection_rtt_converges) {
    Connection a(three_channels()), b(three_channels());
    double now = 0.0;
    const double one_way = 0.05;
    for (int i = 0; i < 200; ++i) {
        auto pa = write(a, now);
        CHECK(read(b, pa, now + one_way));
        auto pb = write(b, now + one_way);
        CHECK(read(a, pb, now + 2 * one_way));
        now += 1.0 / 60.0;
    }
    CHECK(a.stats().rtt > 0.095 && a.stats().rtt < 0.105);
    CHECK(a.resend_timeout() >= 0.1);
}

TEST(connection_messages_larger_than_budget_wait_for_space) {
    Connection a(three_channels()), b(three_channels());
    // Three 600-byte reliable messages cannot share one 1000-byte packet.
    for (uint32_t i = 0; i < 3; ++i) CHECK(a.send(0, msg(i, 600)));
    std::vector<uint8_t> out;
    std::vector<uint32_t> got;
    double now = 0.0;
    for (int i = 0; i < 6; ++i) {
        CHECK(read(b, write(a, now), now));
        CHECK(read(a, write(b, now), now));
        while (b.receive(0, out)) got.push_back(value_of(out));
        now += 0.02;
    }
    CHECK_EQ(got.size(), size_t(3));
    for (uint32_t i = 0; i < got.size(); ++i) CHECK_EQ(got[i], i);
}

TEST(connection_reliable_out_of_window_is_protocol_error) {
    // Hand-craft a packet claiming reliable message id 5000 when 0 is expected.
    Connection b(three_channels());
    std::array<uint8_t, 64> buf{};
    ByteWriter w(buf);
    w.u8(0);      // flags
    w.u16(0);     // seq
    w.u16(0);     // ack
    w.u32(0);     // ack bits
    w.u8(0);      // channel 0 (reliable)
    w.u16(1);     // length
    w.u16(5000);  // id
    w.u8(9);
    ByteReader r(w.written());
    CHECK(!b.read_payload(0.0, r));
    CHECK(b.failed());
}

TEST(connection_bad_second_message_rejects_whole_packet) {
    // A valid reliable message followed by one on a channel that does not
    // exist. Neither may be delivered, and the packet may not be acked.
    Connection b(three_channels());
    std::array<uint8_t, 64> buf{};
    ByteWriter w(buf);
    w.u8(0);
    w.u16(0);
    w.u16(0);
    w.u32(0);
    w.u8(0);   // channel 0, reliable
    w.u16(1);
    w.u16(0);  // id 0, exactly what b expects
    w.u8(7);
    w.u8(9);   // channel 9: invalid
    w.u16(1);
    w.u8(7);
    ByteReader r(w.written());
    CHECK(!b.read_payload(0.0, r));
    std::vector<uint8_t> out;
    CHECK(!b.receive(0, out));
    CHECK_EQ(b.stats().packets_received, uint64_t(0));
}
