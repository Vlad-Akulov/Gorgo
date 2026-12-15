// The same client and server over real UDP sockets on the loopback interface.
#include <chrono>
#include <cstdio>
#include <thread>

#include "gorgo/net/client.h"
#include "gorgo/net/server.h"
#include "gorgo/net/udp_socket.h"
#include "sim.h"
#include "test.h"

using namespace gorgo::net;

namespace {

double wall_now() {
    using clock = std::chrono::steady_clock;
    static const auto start = clock::now();
    return std::chrono::duration<double>(clock::now() - start).count();
}

void run_loopback(const Address& bind_server, const Address& bind_client) {
    std::string err;
    auto server_sock = UdpSocket::open(bind_server, &err);
    CHECK(server_sock.has_value());
    auto client_sock = UdpSocket::open(bind_client, &err);
    CHECK(client_sock.has_value());
    CHECK(server_sock->local_address().port() != 0);

    ServerConfig sc;
    sc.protocol_id = gorgo::test::kTestProtocol;
    sc.connection = gorgo::test::test_channels();
    Server server(*server_sock, sc);
    ClientConfig cc;
    cc.protocol_id = gorgo::test::kTestProtocol;
    cc.connection = gorgo::test::test_channels();
    Client client(*client_sock, cc);

    Address target = server_sock->local_address();
    client.connect(target, wall_now());

    std::vector<uint8_t> got;
    bool sent = false, echoed = false;
    const double deadline = wall_now() + 3.0;
    while (wall_now() < deadline && !echoed) {
        const double now = wall_now();
        server.update(now);
        client.update(now);
        if (client.connected() && !sent) sent = client.send(0, std::vector<uint8_t>{1, 2, 3});
        while (server.receive(0, 0, got)) server.send(0, 0, got);
        echoed = client.receive(0, got);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    CHECK(echoed);
    CHECK((got == std::vector<uint8_t>{1, 2, 3}));
}

}  // namespace

TEST(udp_loopback_ipv4) {
    run_loopback(Address::ipv4(127, 0, 0, 1, 0), Address::ipv4(127, 0, 0, 1, 0));
}

TEST(udp_loopback_ipv6) {
    auto any = Address::parse("[::1]:0");
    CHECK(any.has_value());
    std::string err;
    if (!UdpSocket::open(*any, &err)) {
        std::printf("         (skipped: no IPv6 loopback here: %s)\n", err.c_str());
        return;
    }
    run_loopback(*any, *any);
}
