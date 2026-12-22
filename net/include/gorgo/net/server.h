// Authoritative game server endpoint: accepts clients and runs one Connection each.
//
// Handshake (all handshake packets from the client are padded to
// kHandshakePaddedSize, so nothing the server sends back is larger):
//
//   client                                      server
//   ConnectionRequest(client_salt)    ----->
//                                     <-----    Challenge(client_salt, token)
//   ChallengeResponse(salt, token)    ----->    verify token, take a slot
//                                     <-----    ConnectionAccepted(salt, server_salt, index)
//
// The token is a keyed hash of the client's address, its salt and a coarse
// timestamp. The server stores nothing until a valid token comes back, so
// spoofed requests cannot fill the slot table, and only a client that really
// receives packets at its claimed address can connect.
//
// After that, every packet in both directions carries the session id
// (client_salt ^ server_salt), and packets with the wrong id are ignored, so an
// off-path attacker cannot inject into or tear down a session.
//
// This is authentication of the address, not encryption. Encrypting payloads
// is a separate decision for a later pass.
#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <span>
#include <unordered_map>
#include <vector>

#include "gorgo/net/address.h"
#include "gorgo/net/connection.h"
#include "gorgo/net/hash.h"
#include "gorgo/net/protocol.h"
#include "gorgo/net/transport.h"

namespace gorgo::net {

struct NetEvent {
    enum class Type : uint8_t { Connected, Disconnected };
    Type type = Type::Connected;
    uint16_t client = 0;  // always 0 on the client side
    DisconnectReason reason = DisconnectReason::None;
};

// Send rates are clamped to this range. A packet acknowledges the peer's last
// 33 packets, so if one side sent more than 33 packets for each packet the
// other side sent, some would never be acked and their reliable messages would
// be resent for nothing. Clamping keeps the worst ratio at 128 / 10 = 12.8.
inline constexpr double kMinSendRate = 10.0;
inline constexpr double kMaxSendRate = 128.0;

struct ServerConfig {
    uint32_t protocol_id = 0;
    uint16_t max_clients = 8;
    ConnectionConfig connection;
    double timeout = 10.0;   // seconds without a valid packet before a client is dropped
    double send_rate = 60.0; // default packets per second to each client (see kMinSendRate)
    // Key for challenge tokens. Left at zero, a random key is generated.
    SipKey secret{};
    // Cap on handshake replies (challenges, denials, repeated accepts) per
    // second, across all addresses. Bounds the CPU and outgoing traffic a
    // flood of fake connection requests can cost. Real clients retry, so
    // under a flood they connect a little more slowly instead of not at all.
    double max_handshake_replies_per_second = 1000.0;
};

class Server {
public:
    Server(Transport& transport, const ServerConfig& config);

    // Receives everything waiting, applies timeouts, and sends due packets.
    // Call once per server tick, with a time that never goes backwards.
    void update(double now);

    bool poll_event(NetEvent& out);

    bool send(uint16_t client, size_t channel, std::span<const uint8_t> message);
    bool receive(uint16_t client, size_t channel, std::vector<uint8_t>& out);

    // Sends a few Disconnect packets and frees the slot.
    void disconnect(uint16_t client);

    // Per-client packet rate, so a fast-paced client can get 60 updates a
    // second while a strategy client gets 10. Clamped to [kMinSendRate, kMaxSendRate].
    void set_send_rate(uint16_t client, double packets_per_second);

    // Per-client bandwidth limit in bytes per second, overhead included. 0 removes it.
    void set_bandwidth(uint16_t client, double bytes_per_second);

    bool is_connected(uint16_t client) const;
    size_t connected_count() const;
    uint16_t max_clients() const { return config_.max_clients; }
    const Address* client_address(uint16_t client) const;
    const ConnectionStats* client_stats(uint16_t client) const;
    // Seconds since the client was last heard from (0 if it is not connected). A crashed client goes silent long before it times out.
    double silence(uint16_t client) const { return is_connected(client) ? now_ - slots_[client].last_receive : 0.0; }
    // Connection requests from clients built with another protocol id.
    uint64_t other_version_requests() const { return other_version_requests_; }
    // Handshake replies skipped because of max_handshake_replies_per_second.
    uint64_t handshake_replies_dropped() const { return handshake_replies_dropped_; }

private:
    enum class SlotState : uint8_t { Free, Connected, Closing };
    struct Slot {
        SlotState state = SlotState::Free;
        Address address;
        uint64_t client_salt = 0;
        uint64_t server_salt = 0;
        uint64_t session = 0;
        double last_receive = 0.0;
        double next_send = 0.0;
        double send_interval = 0.0;
        std::unique_ptr<Connection> connection;
    };

    void handle_packet(const Address& from, std::span<const uint8_t> datagram);
    void on_other_version(const Address& from, std::span<const uint8_t> datagram);
    void on_connection_request(const Address& from, ByteReader& r, size_t datagram_size);
    void on_challenge_response(const Address& from, ByteReader& r, size_t datagram_size);
    void on_payload(const Address& from, ByteReader& r);
    void on_disconnect(const Address& from, ByteReader& r);

    uint64_t make_token(const Address& addr, uint64_t client_salt, uint64_t bucket) const;
    void send_accepted(const Slot& slot, uint16_t index);
    void send_denied(const Address& to, uint64_t client_salt, DenyReason reason);
    void send_payload(Slot& slot);
    void close_slot(uint16_t index, DisconnectReason reason, bool notify_peer);
    Slot* find_session(const Address& from, uint64_t session, uint16_t* index_out = nullptr);
    bool take_handshake_token();

    Transport& transport_;
    ServerConfig config_;
    double now_ = 0.0;
    std::vector<Slot> slots_;
    std::unordered_map<Address, uint16_t, AddressHash> by_address_;
    std::deque<NetEvent> events_;
    double handshake_tokens_ = 0.0;
    double handshake_refill_time_ = 0.0;
    uint64_t handshake_replies_dropped_ = 0;
    uint64_t other_version_requests_ = 0;
};

}  // namespace gorgo::net
