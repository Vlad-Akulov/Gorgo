// Robustness against garbage. These tests only prove something when run under
// AddressSanitizer and UndefinedBehaviorSanitizer (the CI "sanitize" job does).
// Without them they still catch crashes and broken invariants.
#include <array>
#include <iterator>
#include <vector>

#include "gorgo/net/connection.h"
#include "sim.h"
#include "test.h"

using namespace gorgo::net;
using gorgo::test::Sim;
using gorgo::test::kTestProtocol;

namespace {

// Seals a packet with a correct checksum so a mutated packet gets past the
// envelope and exercises the parsers behind it. body_with_type[0] is the type.
std::vector<uint8_t> sealed(std::vector<uint8_t> body_with_type) {
    std::vector<uint8_t> out(4 + body_with_type.size());
    ByteWriter w(out);
    w.u32(0);
    w.bytes(body_with_type);
    const auto s = finish_packet(w, kTestProtocol);
    out.assign(s.begin(), s.end());
    return out;
}

void mutate(std::vector<uint8_t>& p, Rng& rng) {
    const int ops = 1 + int(rng.next() % 4);
    for (int i = 0; i < ops && !p.empty(); ++i) {
        switch (rng.next() % 5) {
            case 0: p[rng.next() % p.size()] ^= uint8_t(1u << (rng.next() % 8)); break;
            case 1: p[rng.next() % p.size()] = uint8_t(rng.next()); break;
            case 2: p.resize(rng.next() % (p.size() + 1)); break;
            case 3:
                if (p.size() < kMaxPacketSize - 4)
                    for (int k = 0; k < 4; ++k) p.push_back(uint8_t(rng.next()));
                break;
            case 4: {  // interesting values in a random 16-bit field
                if (p.size() < 2) break;
                static constexpr uint16_t kInteresting[] = {0, 1, 0x7FFF, 0x8000, 0xFFFF, 1024, 1025};
                const size_t at = rng.next() % (p.size() - 1);
                const uint16_t v = kInteresting[rng.next() % std::size(kInteresting)];
                p[at] = uint8_t(v);
                p[at + 1] = uint8_t(v >> 8);
                break;
            }
        }
    }
}

}  // namespace

TEST(fuzz_connection_parser_random_bytes) {
    Rng rng(1);
    ConnectionConfig cfg = gorgo::test::test_channels();
    Connection c(cfg);
    std::vector<uint8_t> buf;
    for (int i = 0; i < 200000; ++i) {
        buf.resize(rng.next() % 64);
        for (auto& b : buf) b = uint8_t(rng.next());
        ByteReader r(buf);
        (void)c.read_payload(i * 0.001, r);
        std::vector<uint8_t> out;
        for (size_t ch = 0; ch < c.channel_count(); ++ch)
            while (c.receive(ch, out)) {}
        if (c.failed()) c = Connection(cfg);
    }
}

TEST(fuzz_mutated_real_traffic_into_server_and_client) {
    Sim sim;
    auto& victim = sim.add_client();
    auto& bystander = sim.add_client();
    victim.client->connect(sim.server_addr, sim.now);
    bystander.client->connect(sim.server_addr, sim.now);
    CHECK(sim.run_until([&] { return sim.all_connected(); }, 1.0));

    Rng rng(2);
    std::vector<uint8_t> m;
    for (int round = 0; round < 3000; ++round) {
        for (auto& c : sim.clients) {
            c.client->send(0, std::vector<uint8_t>(1 + rng.next() % 40, uint8_t(round)));
            c.client->send(2, std::vector<uint8_t>(8, 1));
            if (round % 25 == 0) c.client->send(0, std::vector<uint8_t>(3500, uint8_t(round)));  // fragments
        }
        sim.server->send(0, 0, std::vector<uint8_t>(16, 2));
        if (round % 25 == 0) sim.server->send(0, 0, std::vector<uint8_t>(3500, uint8_t(round)));
        sim.server->send(1, 1, std::vector<uint8_t>(16, 3));

        // Copy what is about to reach the server and the victim, mutate it,
        // reseal it, and inject it from the real sender's address so it passes
        // the address and (usually) the session checks.
        std::vector<std::vector<uint8_t>> to_server, to_victim;
        if (auto* q = sim.network.inbox(sim.server_addr))
            for (auto& d : *q)
                if (d.from == victim.memory->address()) to_server.push_back(d.data);
        if (auto* q = sim.network.inbox(victim.memory->address()))
            for (auto& d : *q) to_victim.push_back(d.data);

        for (auto& p : to_server) {
            mutate(p, rng);
            if (p.size() >= 5) {
                auto s = sealed(std::vector<uint8_t>(p.begin() + 4, p.end()));
                sim.network.deliver(victim.memory->address(), sim.server_addr, s);
            }
            sim.network.deliver(victim.memory->address(), sim.server_addr, p);  // unsealed too
        }
        for (auto& p : to_victim) {
            mutate(p, rng);
            if (p.size() >= 5) {
                auto s = sealed(std::vector<uint8_t>(p.begin() + 4, p.end()));
                sim.network.deliver(sim.server_addr, victim.memory->address(), s);
            }
        }

        sim.step();
        for (uint16_t i = 0; i < 2; ++i)
            for (size_t ch = 0; ch < 3; ++ch)
                while (sim.server->receive(i, ch, m)) {}
        for (auto& c : sim.clients)
            for (size_t ch = 0; ch < 3; ++ch)
                while (c.client->receive(ch, m)) {}

        // The victim may legitimately be dropped for protocol errors; let it rejoin.
        if (victim.client->state() == Client::State::Disconnected) victim.client->connect(sim.server_addr, sim.now);
        NetEvent e;
        while (sim.server->poll_event(e)) {}
        while (victim.client->poll_event(e)) {}
    }
    // Whatever happened to the victim, the bystander's session is untouched.
    CHECK(bystander.client->connected());
    NetEvent e;
    while (bystander.client->poll_event(e)) CHECK(e.type == NetEvent::Type::Connected);
}

TEST(fuzz_random_sealed_packets_of_every_type) {
    Sim sim;
    auto& c = sim.add_client();
    c.client->connect(sim.server_addr, sim.now);
    CHECK(sim.run_until([&] { return sim.all_connected(); }, 1.0));
    Rng rng(3);
    for (int i = 0; i < 50000; ++i) {
        std::vector<uint8_t> body(1 + rng.next() % 300);
        for (auto& b : body) b = uint8_t(rng.next());
        body[0] = uint8_t(1 + rng.next() % 7);  // a valid packet type
        auto p = sealed(body);
        sim.network.deliver(Address::ipv4(10, 7, 7, uint8_t(rng.next()), 1234), sim.server_addr, p);
        sim.network.deliver(sim.server_addr, c.memory->address(), p);
        if (i % 50 == 0) sim.step();
    }
    sim.run_until([] { return false; }, 0.5);
    CHECK(c.client->connected());
    CHECK_EQ(sim.server->connected_count(), size_t(1));
}
