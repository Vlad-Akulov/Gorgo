// Server load benchmark: N clients in one process over the in-memory network,
// each exchanging traffic shaped like a game (small unreliable inputs up,
// state snapshots down, occasional reliable orders). Reports CPU time per
// server tick and bytes per client, so changes can be judged by numbers.
//
//   gorgo_net_bench [clients=64] [seconds=20] [tick_hz=60]
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>

#include "gorgo/net/client.h"
#include "gorgo/net/server.h"
#include "gorgo/net/transport.h"

using namespace gorgo::net;
using Clock = std::chrono::steady_clock;

int main(int argc, char** argv) {
    const int clients = argc > 1 ? std::atoi(argv[1]) : 64;
    const double seconds = argc > 2 ? std::atof(argv[2]) : 20.0;
    const double hz = argc > 3 ? std::atof(argv[3]) : 60.0;
    if (clients < 1 || clients > 4096 || seconds <= 0 || hz < 10 || hz > 128) {
        std::fprintf(stderr, "usage: gorgo_net_bench [clients 1-4096] [seconds] [tick_hz 10-128]\n");
        return 2;
    }
    constexpr uint32_t kProtocol = 0xBE9C4001;

    ConnectionConfig cc;
    cc.channels = {{ChannelType::Reliable, 2.0}, {ChannelType::UnreliableSequenced, 1.0}};

    MemoryNetwork net;
    const Address server_addr = Address::ipv4(10, 0, 0, 1, 40000);
    MemoryTransport server_transport(net, server_addr);
    ServerConfig sc;
    sc.protocol_id = kProtocol;
    sc.max_clients = uint16_t(clients);
    sc.connection = cc;
    sc.send_rate = hz;
    Server server(server_transport, sc);

    struct Peer {
        std::unique_ptr<MemoryTransport> transport;
        std::unique_ptr<Client> client;
    };
    std::vector<Peer> peers;
    peers.resize(size_t(clients));
    for (int i = 0; i < clients; ++i) {
        peers[size_t(i)].transport = std::make_unique<MemoryTransport>(
            net, Address::ipv4(10, 1, uint8_t(i >> 8), uint8_t(i), 50000));
        ClientConfig ccfg;
        ccfg.protocol_id = kProtocol;
        ccfg.connection = cc;
        ccfg.send_rate = hz;
        peers[size_t(i)].client = std::make_unique<Client>(*peers[size_t(i)].transport, ccfg);
        peers[size_t(i)].client->connect(server_addr, 0.0);
    }

    const double dt = 1.0 / hz;
    double now = 0.0;
    auto all_connected = [&] { return server.connected_count() == size_t(clients); };
    while (!all_connected() && now < 10.0) {
        now += dt;
        server.update(now);
        for (auto& p : peers) p.client->update(now);
    }
    if (!all_connected()) {
        std::fprintf(stderr, "only %zu of %d clients connected\n", server.connected_count(), clients);
        return 1;
    }

    std::vector<uint8_t> snapshot(300, 7), input(24, 3), order(40, 9), sink;
    std::vector<double> tick_us;
    const int ticks = int(seconds * hz);
    tick_us.reserve(size_t(ticks));
    const auto stats0 = [&] {
        uint64_t sent = 0, received = 0;
        for (uint16_t i = 0; i < clients; ++i) {
            sent += server.client_stats(i)->bytes_sent;
            received += server.client_stats(i)->bytes_received;
        }
        return std::pair{sent, received};
    }();

    for (int t = 0; t < ticks; ++t) {
        now += dt;
        for (auto& p : peers) {
            p.client->send(1, input);
            if (t % 30 == 0) p.client->send(0, order);
            p.client->update(now);
            while (p.client->receive(0, sink)) {}
            while (p.client->receive(1, sink)) {}
        }
        // Only the server's own work is timed.
        for (uint16_t i = 0; i < clients; ++i) server.send(i, 1, snapshot);
        const auto t0 = Clock::now();
        server.update(now);
        for (uint16_t i = 0; i < clients; ++i) {
            while (server.receive(i, 0, sink)) {}
            while (server.receive(i, 1, sink)) {}
        }
        tick_us.push_back(std::chrono::duration<double, std::micro>(Clock::now() - t0).count());
    }

    uint64_t sent = 0, received = 0;
    for (uint16_t i = 0; i < clients; ++i) {
        sent += server.client_stats(i)->bytes_sent;
        received += server.client_stats(i)->bytes_received;
    }
    sent -= stats0.first;
    received -= stats0.second;

    std::sort(tick_us.begin(), tick_us.end());
    auto pct = [&](double p) { return tick_us[size_t(p * double(tick_us.size() - 1))]; };
    double sum = 0;
    for (double v : tick_us) sum += v;
    const double budget_us = 1e6 / hz;
    std::printf("clients=%d tick=%.0f Hz duration=%.0f s\n", clients, hz, seconds);
    std::printf("server CPU per tick: mean %.0f us, p50 %.0f, p99 %.0f, max %.0f  (budget %.0f us, mean uses %.1f%%)\n",
                sum / double(tick_us.size()), pct(0.5), pct(0.99), tick_us.back(), budget_us,
                100.0 * sum / double(tick_us.size()) / budget_us);
    std::printf("per client: %.1f kB/s down, %.1f kB/s up\n", double(sent) / clients / seconds / 1000.0,
                double(received) / clients / seconds / 1000.0);
    return 0;
}
