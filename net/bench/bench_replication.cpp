// Replication load benchmark: one world, many clients, each seeing part of it.
// Measures the server's cost of building every client's snapshot each tick,
// the size of those snapshots, and the client's cost of applying them. No
// network is involved; snapshots go straight to readers, and every ack is
// delivered one tick late.
//
//   gorgo_net_bench_replication [entities=2000] [clients=32] [changing_percent=10] [ticks=300]
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "gorgo/net/hash.h"
#include "gorgo/net/replication.h"

using namespace gorgo::net;
using Clock = std::chrono::steady_clock;

int main(int argc, char** argv) {
    const int entities = argc > 1 ? std::atoi(argv[1]) : 2000;
    const int clients = argc > 2 ? std::atoi(argv[2]) : 32;
    const double changing = (argc > 3 ? std::atof(argv[3]) : 10.0) / 100.0;
    const int ticks = argc > 4 ? std::atoi(argv[4]) : 300;
    if (entities < 1 || entities > 65536 || clients < 1 || clients > 1024 || changing < 0 || changing > 1 || ticks < 1) {
        std::fprintf(stderr, "usage: gorgo_net_bench_replication [entities] [clients] [changing_percent] [ticks]\n");
        return 2;
    }

    Schema schema;
    schema.add(1, 24);  // a unit: position, heading, health
    ReplicationWriter writer(schema);
    Rng rng(1);
    for (int i = 0; i < entities; ++i) {
        std::array<uint8_t, 24> init{};
        for (auto& b : init) b = uint8_t(rng.next());
        // Each entity is visible to a random quarter of the clients.
        writer.spawn(1, init, uint32_t(rng.next()));
    }
    // Interest: client c sees entities whose tag hashes to its bucket. About
    // 25% of the world per client.
    InterestFn interest = [](uint16_t c, const EntityInfo& e) {
        return ((e.tag >> (c % 28)) & 0x3) == 0x3 || ((e.tag * 2654435761u) >> 30) == (c & 3u);
    };

    std::vector<ReplicationReader> readers;
    std::vector<std::vector<uint8_t>> pending_acks;
    pending_acks.resize(size_t(clients));
    for (int c = 0; c < clients; ++c) {
        writer.add_client(uint16_t(c));
        readers.emplace_back(schema);
    }

    std::vector<double> build_us, apply_us;
    uint64_t bytes = 0, snapshots = 0;
    for (int t = 1; t <= ticks; ++t) {
        for (EntityId id = 1; id <= EntityId(entities); ++id) {
            if (rng.uniform() < changing) {
                auto d = writer.state(id);
                d[0] = uint8_t(d[0] + 1);  // position
                d[1] = uint8_t(rng.next());
            }
        }
        double build = 0, apply = 0;
        for (int c = 0; c < clients; ++c) {
            if (!pending_acks[size_t(c)].empty()) writer.on_ack(uint16_t(c), pending_acks[size_t(c)]);
            const auto t0 = Clock::now();
            auto snap = writer.build_snapshot(uint16_t(c), uint32_t(t), interest);
            const auto t1 = Clock::now();
            const bool ok = readers[size_t(c)].apply(snap);
            const auto t2 = Clock::now();
            build += std::chrono::duration<double, std::micro>(t1 - t0).count();
            apply += std::chrono::duration<double, std::micro>(t2 - t1).count();
            bytes += snap.size();
            ++snapshots;
            std::array<uint8_t, 8> a{};
            pending_acks[size_t(c)].clear();
            if (ok) pending_acks[size_t(c)].assign(a.begin(), a.begin() + long(readers[size_t(c)].make_ack(a)));
        }
        build_us.push_back(build);
        apply_us.push_back(apply);
    }
    auto stat = [](std::vector<double>& v, double p) {
        std::sort(v.begin(), v.end());
        return v[size_t(p * double(v.size() - 1))];
    };
    const double hz = 60.0;
    std::printf("entities=%d clients=%d changing=%.0f%%/tick ticks=%d (about a quarter of the world visible per client)\n",
                entities, clients, changing * 100, ticks);
    std::printf("server: build all %d snapshots per tick: p50 %.0f us, p99 %.0f us  (%.1f%% of a 60 Hz tick at p50)\n", clients,
                stat(build_us, 0.5), stat(build_us, 0.99), 100.0 * stat(build_us, 0.5) / (1e6 / hz));
    std::printf("client: apply one snapshot: about %.1f us\n", stat(apply_us, 0.5) / clients);
    std::printf("snapshot size: mean %.0f bytes (%.1f kB/s per client at 60 Hz); full world per client would be about %d bytes\n",
                double(bytes) / double(snapshots), double(bytes) / double(snapshots) * hz / 1000.0, entities / 4 * 30);
    return 0;
}
