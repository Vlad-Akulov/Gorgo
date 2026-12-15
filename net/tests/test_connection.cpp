// Connection-level behaviour, driven directly without sockets or handshakes.
#include <array>
#include <deque>
#include <iterator>
#include <stdexcept>
#include <vector>

#include "gorgo/net/connection.h"
#include "gorgo/net/hash.h"
#include "test.h"

using namespace gorgo::net;

namespace {

constexpr size_t kBudget = 1187;  // what a real packet has left after the envelope and session id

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
    CHECK(!c.send(1, std::vector<uint8_t>(kMaxMessageSize + 1)));          // too big for unreliable
    CHECK(c.send(1, std::vector<uint8_t>(kMaxMessageSize)));
    CHECK(!c.send(0, std::vector<uint8_t>(kMaxReliableMessageSize + 1)));  // too big even fragmented
    CHECK(c.send(0, std::vector<uint8_t>(kMaxReliableMessageSize)));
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

// ---- pass 2: fragmentation, priorities, bandwidth --------------------------

namespace {

std::vector<uint8_t> pattern(size_t size, uint32_t seed) {
    std::vector<uint8_t> m(size);
    Rng rng(seed);
    for (auto& b : m) b = uint8_t(rng.next());
    return m;
}

// Exchanges packets both ways with independent loss in each direction.
void pump(Connection& a, Connection& b, double& now, Rng& rng, double loss, int rounds) {
    for (int i = 0; i < rounds; ++i) {
        auto pa = write(a, now);
        if (rng.uniform() >= loss) (void)read(b, pa, now + 0.02);
        auto pb = write(b, now + 0.02);
        if (rng.uniform() >= loss) (void)read(a, pb, now + 0.04);
        now += 1.0 / 60.0;
    }
}

// Writes one raw reliable message (optionally a fragment) into a packet body.
std::vector<uint8_t> raw_packet(uint16_t seq, uint8_t channel_byte, uint16_t id, std::span<const uint8_t> data,
                                int frag_index = -1, int frag_last = -1) {
    std::vector<uint8_t> buf(kMaxPacketSize);
    ByteWriter w(buf);
    w.u8(0);
    w.u16(seq);
    w.u16(0);
    w.u32(0);
    w.u8(channel_byte);
    w.u16(uint16_t(data.size()));
    w.u16(id);
    if (frag_index >= 0) {
        w.u8(uint8_t(frag_index));
        w.u8(uint8_t(frag_last));
    }
    w.bytes(data);
    buf.resize(w.size());
    return buf;
}

}  // namespace

TEST(fragmented_messages_round_trip_under_loss) {
    Connection a(three_channels()), b(three_channels());
    // Sizes around every boundary: one byte over a single message, exactly
    // two fragments, odd remainders, and the largest allowed message.
    const size_t sizes[] = {kMaxMessageSize, kMaxMessageSize + 1, 2 * kMaxMessageSize, 5000, 77777, kMaxReliableMessageSize};
    double now = 0.0;
    Rng rng(11);
    std::vector<uint8_t> out;
    for (size_t i = 0; i < std::size(sizes); ++i) {
        const auto m = pattern(sizes[i], uint32_t(i));
        CHECK(a.send(0, m));
        CHECK(a.send(0, msg(uint32_t(i))));  // a small message right behind it
        bool got_big = false, got_small = false;
        for (int round = 0; round < 3000 && !got_small; ++round) {
            pump(a, b, now, rng, 0.2, 1);
            if (!got_big && b.receive(0, out)) {
                CHECK(out == m);
                got_big = true;
            }
            if (got_big && b.receive(0, out)) {
                CHECK_EQ(value_of(out), uint32_t(i));
                got_small = true;
            }
        }
        CHECK(got_big && got_small);
        CHECK(!b.failed() && !a.failed());
    }
}

TEST(fragmented_message_needs_window_room) {
    Connection a(three_channels());
    // Fill all but 3 slots of the window, then ask for a 4-fragment message.
    for (size_t i = 0; i < Connection::kReliableWindow - 3; ++i) CHECK(a.send(0, msg(uint32_t(i))));
    CHECK(!a.send(0, std::vector<uint8_t>(4 * kMaxMessageSize)));
    CHECK(a.send(0, std::vector<uint8_t>(3 * kMaxMessageSize)));
}

TEST(fragment_protocol_violations_fail_the_connection) {
    const auto full = std::vector<uint8_t>(kMaxMessageSize, 1);
    const auto shortp = std::vector<uint8_t>(10, 1);

    {  // fragment flag on an unreliable channel: malformed packet
        Connection b(three_channels());
        CHECK(!read(b, raw_packet(0, 0x80 | 1, 0, shortp, 0, 1), 0.0));
    }
    {  // index greater than last: malformed packet
        Connection b(three_channels());
        CHECK(!read(b, raw_packet(0, 0x80, 0, full, 3, 1), 0.0));
    }
    {  // a middle fragment that is not full
        Connection b(three_channels());
        CHECK(read(b, raw_packet(0, 0x80, 0, shortp, 0, 2), 0.0));
        CHECK(b.failed());
    }
    {  // a "fragmented" message with only one piece
        Connection b(three_channels());
        CHECK(read(b, raw_packet(0, 0x80, 0, shortp, 0, 0), 0.0));
        CHECK(b.failed());
    }
    {  // skipping a fragment index
        Connection b(three_channels());
        CHECK(read(b, raw_packet(0, 0x80, 0, full, 0, 3), 0.0));
        CHECK(read(b, raw_packet(1, 0x80, 1, full, 2, 3), 0.0));
        CHECK(b.failed());
    }
    {  // a whole message inside a fragmented one
        Connection b(three_channels());
        CHECK(read(b, raw_packet(0, 0x80, 0, full, 0, 1), 0.0));
        CHECK(read(b, raw_packet(1, 0x00, 1, shortp), 0.0));
        CHECK(b.failed());
    }
    {  // fragments with a different count than the first one announced
        Connection b(three_channels());
        CHECK(read(b, raw_packet(0, 0x80, 0, full, 0, 2), 0.0));
        CHECK(read(b, raw_packet(1, 0x80, 1, full, 1, 3), 0.0));
        CHECK(b.failed());
    }
    {  // and the valid version of the same thing works
        Connection b(three_channels());
        CHECK(read(b, raw_packet(0, 0x80, 0, full, 0, 1), 0.0));
        CHECK(read(b, raw_packet(1, 0x80, 1, shortp, 1, 1), 0.0));
        CHECK(!b.failed());
        std::vector<uint8_t> out;
        CHECK(b.receive(0, out) && out.size() == kMaxMessageSize + 10);
    }
}

TEST(channel_priorities_share_packet_space) {
    ConnectionConfig cfg;
    cfg.channels = {{ChannelType::Unreliable, 3.0}, {ChannelType::Unreliable, 1.0}};
    Connection a(cfg), b(cfg);
    std::vector<uint8_t> out;
    size_t got[2] = {0, 0};
    // Both channels always have more than one packet's worth waiting, and each
    // message fills most of a packet, so each packet carries one channel.
    for (int i = 0; i < 400; ++i) {
        for (size_t c = 0; c < 2; ++c)
            for (int k = 0; k < 4; ++k) a.send(c, std::vector<uint8_t>(600, 0));
        auto p = write(a, i * 0.01);
        CHECK(read(b, p, i * 0.01));
        for (size_t c = 0; c < 2; ++c)
            while (b.receive(c, out)) ++got[c];
    }
    // Expect about 3:1. The low-priority channel must not be starved.
    const double ratio = double(got[0]) / double(got[1]);
    CHECK(got[1] > 50);
    CHECK(ratio > 2.5 && ratio < 3.5);
}

TEST(reliable_flood_does_not_starve_unreliable) {
    Connection a(three_channels()), b(three_channels());
    std::vector<uint8_t> out;
    size_t unreliable = 0;
    double now = 0.0;
    for (int i = 0; i < 300; ++i) {
        while (a.send(0, std::vector<uint8_t>(900, 1))) {}  // keep the reliable window full
        a.send(1, msg(uint32_t(i), 400));
        CHECK(read(b, write(a, now), now));
        CHECK(read(a, write(b, now), now + 0.001));
        while (b.receive(0, out)) {}
        while (b.receive(1, out)) ++unreliable;
        now += 1.0 / 60.0;
    }
    // With equal priority the unreliable channel goes first every other packet.
    CHECK(unreliable > 140);
}

TEST(bandwidth_limit_is_respected) {
    ConnectionConfig cfg = three_channels();
    cfg.max_bytes_per_second = 20000;
    Connection a(cfg), b(cfg);
    std::vector<uint8_t> out;
    double now = 0.0;
    const int ticks = 60 * 10;
    for (int i = 0; i < ticks; ++i) {
        for (int k = 0; k < 10; ++k) a.send(1, std::vector<uint8_t>(200, 1));
        CHECK(read(b, write(a, now), now));
        while (b.receive(1, out)) {}
        now += 1.0 / 60.0;
    }
    // 10 s at 20 kB/s, plus the initial burst: the bucket starts full, and
    // holds 0.1 s of budget (2000 bytes here).
    const double sent = double(a.stats().bytes_sent);
    CHECK(sent <= 200000.0 + 2000.0);
    CHECK(sent >= 190000.0);

    // Raising the limit takes effect at once.
    a.set_max_bytes_per_second(0);
    const auto before = a.stats().bytes_sent;
    for (int i = 0; i < 60; ++i) {
        for (int k = 0; k < 10; ++k) a.send(1, std::vector<uint8_t>(200, 1));
        CHECK(read(b, write(a, now), now));
        now += 1.0 / 60.0;
    }
    CHECK(a.stats().bytes_sent - before > 60000);
}

TEST(invalid_configs_are_refused) {
    auto refused = [](ConnectionConfig cfg) {
        try {
            Connection c(cfg);
        } catch (const std::invalid_argument&) {
            return true;
        }
        return false;
    };
    ConnectionConfig none;
    none.channels.clear();
    CHECK(refused(none));
    ConnectionConfig too_many;
    too_many.channels.assign(kMaxChannels + 1, ChannelType::Reliable);
    CHECK(refused(too_many));
    ConnectionConfig zero_priority;
    zero_priority.channels = {{ChannelType::Reliable, 0.0}};
    CHECK(refused(zero_priority));
    ConnectionConfig negative_rate;
    negative_rate.max_bytes_per_second = -1;
    CHECK(refused(negative_rate));
    ConnectionConfig max_ok;
    max_ok.channels.assign(kMaxChannels, ChannelType::Unreliable);
    CHECK(!refused(max_ok));
}
