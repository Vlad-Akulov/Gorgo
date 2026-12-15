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

    bool is_connected(uint16_t client) const;
    size_t connected_count() const;
    uint16_t max_clients() const { return config_.max_clients; }
    const Address* client_address(uint16_t client) const;
    const ConnectionStats* client_stats(uint16_t client) const;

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

    Transport& transport_;
    ServerConfig config_;
    double now_ = 0.0;
    std::vector<Slot> slots_;
    std::unordered_map<Address, uint16_t, AddressHash> by_address_;
    std::deque<NetEvent> events_;
};

}  // namespace gorgo::net
