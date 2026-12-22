// End-to-end client/server behaviour over a simulated network.
#include <array>
#include <map>
#include <stdexcept>
#include <vector>

#include "sim.h"
#include "test.h"

using namespace gorgo::net;
using gorgo::test::Sim;

namespace {

// Message body: u32 sender-side counter, then bytes derived from it, so the
// receiver can check order and content without keeping a copy.
std::vector<uint8_t> make_msg(uint32_t counter, Rng& rng) {
    const size_t size = 4 + size_t(rng.next() % 200);
    std::vector<uint8_t> m(size);
    ByteWriter w(m);
    w.u32(counter);
    for (size_t i = 4; i < size; ++i) m[i] = uint8_t(counter * 131 + i);
    return m;
}

bool check_msg(const std::vector<uint8_t>& m, uint32_t expected_counter) {
    if (m.size() < 4) return false;
    ByteReader r(m);
    if (r.u32() != expected_counter) return false;
    for (size_t i = 4; i < m.size(); ++i)
        if (m[i] != uint8_t(expected_counter * 131 + i)) return false;
    return true;
}

}  // namespace

TEST(handshake_connects_on_clean_network) {
    Sim sim;
    auto& c = sim.add_client();
    c.client->connect(sim.server_addr, sim.now);
    CHECK(sim.run_until([&] { return sim.all_connected(); }, 1.0));
    CHECK(sim.now < 0.2);  // two round trips plus a tick or two

    NetEvent e;
    CHECK(sim.server->poll_event(e) && e.type == NetEvent::Type::Connected && e.client == 0);
    CHECK(c.client->poll_event(e) && e.type == NetEvent::Type::Connected);
    CHECK(sim.server->client_address(0) && *sim.server->client_address(0) == c.memory->address());
}

TEST(reliable_round_trip) {
    Sim sim;
    auto& c = sim.add_client();
    c.client->connect(sim.server_addr, sim.now);
    CHECK(sim.run_until([&] { return sim.all_connected(); }, 1.0));

    const std::vector<uint8_t> hello = {'h', 'i'};
    CHECK(c.client->send(0, hello));
    std::vector<uint8_t> got;
    CHECK(sim.run_until([&] { return sim.server->receive(0, 0, got); }, 1.0));
    CHECK(got == hello);

    CHECK(sim.server->send(0, 0, got));
    std::vector<uint8_t> echo;
    CHECK(sim.run_until([&] { return c.client->receive(0, echo); }, 1.0));
    CHECK(echo == hello);
}

TEST(server_full_denies_extra_client) {
    Sim sim(2);
    for (int i = 0; i < 3; ++i) sim.add_client();
    sim.clients[0].client->connect(sim.server_addr, sim.now);
    sim.clients[1].client->connect(sim.server_addr, sim.now);
    CHECK(sim.run_until([&] { return sim.server->connected_count() == 2; }, 1.0));
    sim.clients[2].client->connect(sim.server_addr, sim.now);
    CHECK(sim.run_until([&] { return sim.clients[2].client->state() == Client::State::Disconnected; }, 1.0));
    CHECK(sim.clients[2].client->last_disconnect_reason() == DisconnectReason::Denied);
    CHECK_EQ(sim.server->connected_count(), size_t(2));
}

TEST(connect_times_out_without_server) {
    Sim sim;
    auto& c = sim.add_client();
    c.client->connect(Address::ipv4(10, 9, 9, 9, 1), sim.now);  // nobody there
    CHECK(sim.run_until([&] { return !c.client->connected() && c.client->state() == Client::State::Disconnected; }, 6.0));
    CHECK(c.client->last_disconnect_reason() == DisconnectReason::ConnectTimedOut);
}

TEST(both_sides_time_out_when_link_dies) {
    Sim sim;
    auto& c = sim.add_client();
    c.client->connect(sim.server_addr, sim.now);
    CHECK(sim.run_until([&] { return sim.all_connected(); }, 1.0));
    LinkConditioner::Settings dead;
    dead.loss = 1.0;
    sim.set_link(dead);
    const double cut = sim.now;
    CHECK(sim.run_until([&] { return !c.client->connected() && sim.server->connected_count() == 0; }, 12.0));
    CHECK(sim.now - cut > 9.9);  // not before the configured 10 s timeout
    CHECK(c.client->last_disconnect_reason() == DisconnectReason::TimedOut);
    NetEvent e;
    bool saw = false;
    while (sim.server->poll_event(e))
        if (e.type == NetEvent::Type::Disconnected) saw = e.reason == DisconnectReason::TimedOut;
    CHECK(saw);
}

TEST(disconnect_is_seen_by_the_other_side) {
    Sim sim;
    auto& c = sim.add_client();
    c.client->connect(sim.server_addr, sim.now);
    CHECK(sim.run_until([&] { return sim.all_connected(); }, 1.0));
    c.client->disconnect();
    CHECK(sim.run_until([&] { return sim.server->connected_count() == 0; }, 0.5));

    c.client->connect(sim.server_addr, sim.now);
    CHECK(sim.run_until([&] { return sim.all_connected(); }, 1.0));
    sim.server->disconnect(0);
    CHECK(sim.run_until([&] { return !c.client->connected(); }, 0.5));
    CHECK(c.client->last_disconnect_reason() == DisconnectReason::RemoteRequest);
}

TEST(restarted_client_replaces_its_old_session) {
    Sim sim;
    auto& c = sim.add_client();
    c.client->connect(sim.server_addr, sim.now);
    CHECK(sim.run_until([&] { return sim.all_connected(); }, 1.0));
    // A fresh Client on the same address, as if the game crashed and restarted.
    ClientConfig cc;
    cc.protocol_id = gorgo::test::kTestProtocol;
    cc.connection = gorgo::test::test_channels();
    c.client = std::make_unique<Client>(*c.link, cc);
    c.client->connect(sim.server_addr, sim.now);
    CHECK(sim.run_until([&] { return c.client->connected(); }, 1.0));
    sim.run_until([] { return false; }, 0.1);
    CHECK_EQ(sim.server->connected_count(), size_t(1));
}

TEST(handshake_survives_heavy_loss) {
    LinkConditioner::Settings bad;
    bad.loss = 0.5;
    bad.latency = 0.1;
    bad.jitter = 0.05;
    for (uint64_t seed = 1; seed <= 20; ++seed) {
        Sim sim(8, bad, seed);
        auto& c = sim.add_client();
        c.client->connect(sim.server_addr, sim.now);
        CHECK(sim.run_until([&] { return sim.all_connected(); }, 5.0));
    }
}

TEST(spoofed_packets_are_ignored) {
    Sim sim;
    auto& c = sim.add_client();
    c.client->connect(sim.server_addr, sim.now);
    CHECK(sim.run_until([&] { return sim.all_connected(); }, 1.0));

    // An attacker who can forge the client's source address but does not know
    // the session id tries to disconnect it.
    std::array<uint8_t, 16> buf{};
    ByteWriter w(buf);
    begin_packet(w, PacketType::Disconnect);
    w.u64(0x1234567890ull);
    auto bytes = finish_packet(w, gorgo::test::kTestProtocol);
    sim.network.deliver(c.memory->address(), sim.server_addr, bytes);

    // And a challenge response with a made-up token from a new address.
    std::array<uint8_t, kHandshakePaddedSize> hb{};
    ByteWriter hw(hb);
    begin_packet(hw, PacketType::ChallengeResponse);
    hw.u64(1);
    hw.u64(2);
    hw.zeros(hw.remaining());
    sim.network.deliver(Address::ipv4(6, 6, 6, 6, 666), sim.server_addr, finish_packet(hw, gorgo::test::kTestProtocol));

    sim.run_until([] { return false; }, 0.5);
    CHECK(c.client->connected());
    CHECK_EQ(sim.server->connected_count(), size_t(1));
}

TEST(per_client_send_rate) {
    Sim sim;
    auto& fast = sim.add_client();
    auto& slow = sim.add_client();
    fast.client->connect(sim.server_addr, sim.now);
    slow.client->connect(sim.server_addr, sim.now);
    CHECK(sim.run_until([&] { return sim.all_connected(); }, 1.0));
    sim.server->set_send_rate(1, 10.0);
    const auto f0 = sim.server->client_stats(0)->packets_sent;
    const auto s0 = sim.server->client_stats(1)->packets_sent;
    sim.run_until([] { return false; }, 2.0);
    const auto f = sim.server->client_stats(0)->packets_sent - f0;
    const auto s = sim.server->client_stats(1)->packets_sent - s0;
    CHECK(f >= 118 && f <= 122);  // 60 Hz
    CHECK(s >= 19 && s <= 22);    // 10 Hz
}

// The main stress test: several clients exchanging thousands of reliable
// messages in both directions over a network with heavy loss, latency,
// jitter (so reordering) and duplication. Every message must arrive exactly
// once, intact and in order, and no connection may drop.
TEST(reliable_ordered_delivery_under_bad_network) {
    LinkConditioner::Settings bad;
    bad.latency = 0.08;
    bad.jitter = 0.04;
    bad.loss = 0.25;
    bad.duplicate = 0.05;
    constexpr int kClients = 4;
    constexpr uint32_t kMessages = 3000;

    Sim sim(8, bad, 99);
    for (int i = 0; i < kClients; ++i) sim.add_client();
    for (auto& c : sim.clients) c.client->connect(sim.server_addr, sim.now);
    CHECK(sim.run_until([&] { return sim.all_connected(); }, 5.0));

    Rng rng(7);
    std::vector<uint32_t> client_sent(kClients, 0), server_sent(kClients, 0);
    std::vector<uint32_t> server_got(kClients, 0), client_got(kClients, 0);
    std::vector<uint8_t> m;

    auto done = [&] {
        for (int i = 0; i < kClients; ++i)
            if (server_got[i] < kMessages || client_got[i] < kMessages) return false;
        return true;
    };

    const double end = sim.now + 120.0;
    while (!done() && sim.now < end) {
        for (int i = 0; i < kClients; ++i) {
            // Send a few per tick, as fast as the reliable window allows.
            for (int k = 0; k < 8 && client_sent[i] < kMessages; ++k) {
                if (!sim.clients[i].client->send(0, make_msg(client_sent[i], rng))) break;
                ++client_sent[i];
            }
            for (int k = 0; k < 8 && server_sent[i] < kMessages; ++k) {
                if (!sim.server->send(uint16_t(i), 0, make_msg(server_sent[i], rng))) break;
                ++server_sent[i];
            }
            // Unreliable noise alongside, which must not disturb the reliable stream.
            sim.clients[i].client->send(1, make_msg(0, rng));
            sim.server->send(uint16_t(i), 2, make_msg(0, rng));
        }
        sim.step();
        for (int i = 0; i < kClients; ++i) {
            while (sim.server->receive(uint16_t(i), 0, m)) {
                CHECK(check_msg(m, server_got[i]));
                ++server_got[i];
            }
            while (sim.clients[i].client->receive(0, m)) {
                CHECK(check_msg(m, client_got[i]));
                ++client_got[i];
            }
            while (sim.server->receive(uint16_t(i), 1, m)) {}
            while (sim.clients[i].client->receive(2, m)) {}
        }
        CHECK(sim.all_connected());
    }
    CHECK(done());
    for (int i = 0; i < kClients; ++i) {
        CHECK_EQ(server_got[i], kMessages);
        CHECK_EQ(client_got[i], kMessages);
    }
    // Loss estimate should be in the right neighbourhood of the configured 25%.
    const double loss = sim.server->client_stats(0)->packet_loss;
    CHECK(loss > 0.15 && loss < 0.35);
}

// Pushes more than 65536 reliable messages through one connection, one per
// tick, so both 16-bit counters (packet sequence and message id) wrap.
TEST(sequence_numbers_wrap_cleanly) {
    LinkConditioner::Settings link;
    link.latency = 0.03;
    link.jitter = 0.01;
    link.loss = 0.05;
    Sim sim(1, link, 5);
    sim.dt = 1.0 / 128.0;
    auto& c = sim.add_client();
    c.client->connect(sim.server_addr, sim.now);
    CHECK(sim.run_until([&] { return sim.all_connected(); }, 2.0));
    c.client->set_send_rate(128);
    sim.server->set_send_rate(0, 128);

    constexpr uint32_t kTotal = 70000;
    uint32_t sent = 0, got = 0;
    std::vector<uint8_t> m(4);
    const double end = sim.now + 900.0;
    while (got < kTotal && sim.now < end) {
        if (sent < kTotal) {
            ByteWriter w(m);
            w.u32(sent);
            CHECK(c.client->send(0, m));
            ++sent;
        }
        sim.step();
        while (sim.server->receive(0, 0, m)) {
            ByteReader r(m);
            CHECK_EQ(r.u32(), got);
            ++got;
        }
        CHECK(sim.all_connected());
    }
    CHECK_EQ(got, kTotal);
    CHECK(sim.server->client_stats(0)->packets_received > 65536);
}

// ---- pass 2 ----------------------------------------------------------------

TEST(large_messages_cross_a_lossy_link_in_both_directions) {
    LinkConditioner::Settings bad;
    bad.latency = 0.05;
    bad.jitter = 0.02;
    bad.loss = 0.15;
    bad.duplicate = 0.03;
    Sim sim(8, bad, 21);
    auto& c = sim.add_client();
    c.client->connect(sim.server_addr, sim.now);
    CHECK(sim.run_until([&] { return sim.all_connected(); }, 5.0));

    // A late joiner's world state, for example: 200 KB down, 50 KB up.
    std::vector<uint8_t> down(200000), up(50000);
    for (size_t i = 0; i < down.size(); ++i) down[i] = uint8_t(i * 7 + (i >> 8));
    for (size_t i = 0; i < up.size(); ++i) up[i] = uint8_t(i * 13 + (i >> 8));
    CHECK(sim.server->send(0, 0, down));
    CHECK(c.client->send(0, up));

    std::vector<uint8_t> got_down, got_up, m;
    bool have_down = false, have_up = false;
    CHECK(sim.run_until(
        [&] {
            if (!have_down && c.client->receive(0, m)) { got_down = m; have_down = true; }
            if (!have_up && sim.server->receive(0, 0, m)) { got_up = m; have_up = true; }
            return have_down && have_up;
        },
        60.0));
    CHECK(got_down == down);
    CHECK(got_up == up);
    CHECK(sim.all_connected());
}

TEST(handshake_flood_is_rate_limited_and_real_clients_still_connect) {
    Sim sim;
    auto& c = sim.add_client();
    // Each packet is a valid, correctly padded request from a different
    // spoofed address, which is all an attacker needs to make the server reply.
    Rng rng(4);
    auto flood = [&](int count) {
        for (int i = 0; i < count; ++i) {
            std::array<uint8_t, kHandshakePaddedSize> buf{};
            ByteWriter w(buf);
            begin_packet(w, PacketType::ConnectionRequest);
            w.u64(rng.next());
            w.zeros(w.remaining());
            sim.network.deliver(Address::ipv4(66, 1, uint8_t(i >> 8), uint8_t(i), 9), sim.server_addr,
                                finish_packet(w, gorgo::test::kTestProtocol));
        }
    };
    flood(20000);
    for (int i = 0; i < 6; ++i) sim.step();  // the server reads at most 4096 packets per update
    // The server answered about its configured burst (1000), not 20,000.
    CHECK(sim.server->handshake_replies_dropped() >= 18000);
    // The tokens refill, so a real client gets through within a second or two.
    c.client->connect(sim.server_addr, sim.now);
    CHECK(sim.run_until([&] { return sim.all_connected(); }, 3.0));
}

TEST(server_bandwidth_limit_applies_per_client) {
    Sim sim;
    auto& limited = sim.add_client();
    auto& free = sim.add_client();
    limited.client->connect(sim.server_addr, sim.now);
    free.client->connect(sim.server_addr, sim.now);
    CHECK(sim.run_until([&] { return sim.all_connected(); }, 1.0));
    sim.server->set_bandwidth(0, 10000);

    std::vector<uint8_t> m;
    const auto b0 = sim.server->client_stats(0)->bytes_sent;
    const auto f0 = sim.server->client_stats(1)->bytes_sent;
    for (int i = 0; i < 60 * 5; ++i) {
        for (uint16_t id = 0; id < 2; ++id)
            for (int k = 0; k < 5; ++k) sim.server->send(id, 1, std::vector<uint8_t>(300, 1));
        sim.step();
        while (limited.client->receive(1, m)) {}
        while (free.client->receive(1, m)) {}
    }
    const double limited_rate = double(sim.server->client_stats(0)->bytes_sent - b0) / 5.0;
    const double free_rate = double(sim.server->client_stats(1)->bytes_sent - f0) / 5.0;
    CHECK(limited_rate < 10000.0 * 1.1);
    CHECK(limited_rate > 9000.0);
    CHECK(free_rate > 50000.0);
}

TEST(bad_connection_config_is_refused_at_startup) {
    Sim sim;
    ServerConfig sc;
    sc.protocol_id = gorgo::test::kTestProtocol;
    sc.connection.channels.clear();
    bool threw = false;
    try {
        Server s(*sim.server_link, sc);
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
}

TEST(client_of_another_version_is_told_so) {
    MemoryNetwork net;
    const Address server_addr = Address::ipv4(10, 0, 0, 1, 7000);
    MemoryTransport server_mem{net, server_addr}, client_mem{net, Address::ipv4(10, 0, 0, 2, 9000)};
    ServerConfig sc;
    sc.protocol_id = gorgo::test::kTestProtocol;
    Server server(server_mem, sc);
    ClientConfig cc;
    cc.protocol_id = gorgo::test::kTestProtocol + 1;
    Client client(client_mem, cc);
    client.connect(server_addr, 0.0);
    for (int i = 0; i < 400; ++i) {
        server.update(i / 60.0);
        client.update(i / 60.0);
    }
    CHECK(client.state() == Client::State::Disconnected);
    CHECK(client.last_disconnect_reason() == DisconnectReason::WrongVersion);
    CHECK(server.other_version_requests() > 0);
    CHECK_EQ(server.connected_count(), size_t(0));
}
