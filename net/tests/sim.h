// A small simulated world: one server and N clients over an in-memory network,
// each side behind its own LinkConditioner. Fully deterministic for a given seed.
#pragma once

#include <deque>
#include <memory>
#include <vector>

#include "gorgo/net/client.h"
#include "gorgo/net/server.h"
#include "gorgo/net/transport.h"

namespace gorgo::test {

using namespace gorgo::net;

inline constexpr uint32_t kTestProtocol = 0x60260001;

inline ConnectionConfig test_channels() {
    ConnectionConfig cfg;
    cfg.channels = {ChannelType::Reliable, ChannelType::Unreliable, ChannelType::UnreliableSequenced};
    return cfg;
}

struct SimClient {
    std::unique_ptr<MemoryTransport> memory;
    std::unique_ptr<LinkConditioner> link;
    std::unique_ptr<Client> client;
};

class Sim {
public:
    explicit Sim(uint16_t max_clients = 8, LinkConditioner::Settings link = {}, uint64_t seed = 1)
        : link_(link), seed_(seed) {
        server_addr = Address::ipv4(10, 0, 0, 1, 40000);
        server_memory = std::make_unique<MemoryTransport>(network, server_addr);
        server_link = std::make_unique<LinkConditioner>(*server_memory, link, seed);
        ServerConfig sc;
        sc.protocol_id = kTestProtocol;
        sc.max_clients = max_clients;
        sc.connection = test_channels();
        server = std::make_unique<Server>(*server_link, sc);
    }

    SimClient& add_client(uint8_t host_byte = 0) {
        SimClient c;
        const uint8_t host = host_byte ? host_byte : uint8_t(100 + clients.size());
        c.memory = std::make_unique<MemoryTransport>(network, Address::ipv4(10, 0, 1, host, 50000));
        c.link = std::make_unique<LinkConditioner>(*c.memory, link_, seed_ * 7919 + clients.size() + 1);
        ClientConfig cc;
        cc.protocol_id = kTestProtocol;
        cc.connection = test_channels();
        c.client = std::make_unique<Client>(*c.link, cc);
        clients.push_back(std::move(c));
        return clients.back();
    }

    void set_link(const LinkConditioner::Settings& s) {
        server_link->set_settings(s);
        for (auto& c : clients) c.link->set_settings(s);
    }

    void step(bool update_server = true) {
        now += dt;
        if (update_server) server->update(now);
        for (auto& c : clients) c.client->update(now);
    }

    // Steps until pred() is true or `seconds` of simulated time pass.
    template <typename Pred>
    bool run_until(Pred pred, double seconds) {
        const double end = now + seconds;
        while (now < end) {
            step();
            if (pred()) return true;
        }
        return pred();
    }

    bool all_connected() const {
        for (auto& c : clients)
            if (!c.client->connected()) return false;
        return server->connected_count() == clients.size();
    }

    double now = 0.0;
    double dt = 1.0 / 60.0;
    MemoryNetwork network;
    Address server_addr;
    std::unique_ptr<MemoryTransport> server_memory;
    std::unique_ptr<LinkConditioner> server_link;
    std::unique_ptr<Server> server;
    std::deque<SimClient> clients;  // deque: references stay valid as clients are added

private:
    LinkConditioner::Settings link_;
    uint64_t seed_;
};

}  // namespace gorgo::test
