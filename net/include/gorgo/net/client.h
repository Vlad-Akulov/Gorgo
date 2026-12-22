// Client endpoint: performs the handshake with a Server and then runs one Connection.
// See server.h for the handshake and session rules.
#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <span>
#include <vector>

#include "gorgo/net/address.h"
#include "gorgo/net/connection.h"
#include "gorgo/net/protocol.h"
#include "gorgo/net/server.h"
#include "gorgo/net/transport.h"

namespace gorgo::net {

struct ClientConfig {
    uint32_t protocol_id = 0;
    ConnectionConfig connection;
    double timeout = 10.0;            // seconds without a valid packet once connected
    double connect_timeout = 5.0;     // seconds for the whole handshake
    double handshake_interval = 0.1;  // resend interval for handshake packets
    double send_rate = 60.0;          // packets per second once connected
};

class Client {
public:
    enum class State : uint8_t { Disconnected, SendingRequest, SendingResponse, Connected };

    Client(Transport& transport, const ClientConfig& config);

    // Starts a new handshake. Any existing connection is closed first.
    void connect(const Address& server, double now);
    void disconnect();

    void update(double now);
    bool poll_event(NetEvent& out);

    bool send(size_t channel, std::span<const uint8_t> message);
    // Messages received before a disconnect stay readable until the next connect().
    bool receive(size_t channel, std::vector<uint8_t>& out);

    void set_send_rate(double packets_per_second);
    // Bandwidth limit in bytes per second, overhead included. 0 removes it.
    // Applies to the current connection; later connections use the config value.
    void set_bandwidth(double bytes_per_second);

    State state() const { return state_; }
    bool connected() const { return state_ == State::Connected; }
    uint16_t client_index() const { return client_index_; }
    DisconnectReason last_disconnect_reason() const { return last_reason_; }
    const ConnectionStats* stats() const { return connection_ ? &connection_->stats() : nullptr; }

private:
    void handle_packet(std::span<const uint8_t> datagram);
    void send_handshake();
    void send_payload();
    void send_disconnect_packets();
    void close(DisconnectReason reason, bool notify_peer);

    Transport& transport_;
    ClientConfig config_;
    State state_ = State::Disconnected;
    DisconnectReason last_reason_ = DisconnectReason::None;
    Address server_;
    double now_ = 0.0;
    double connect_start_ = 0.0;
    double last_handshake_send_ = 0.0;
    bool handshake_sent_ = false;
    bool saw_other_version_ = false;
    double last_receive_ = 0.0;
    double next_send_ = 0.0;
    double send_interval_ = 0.0;
    uint64_t client_salt_ = 0;
    uint64_t token_ = 0;
    uint64_t session_ = 0;
    uint16_t client_index_ = 0;
    std::unique_ptr<Connection> connection_;
    std::deque<NetEvent> events_;
};

}  // namespace gorgo::net
