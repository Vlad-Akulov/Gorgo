// Wire-level constants and the packet envelope shared by client and server.
//
// Every datagram looks like this:
//
//   u32  checksum   CRC-32 of (protocol_id || everything after this field)
//   u8   type       PacketType
//   ...  body       depends on type
//
// The protocol id is never sent. It is folded into the checksum, so a client
// built for a different protocol version produces packets whose checksum does
// not match, and they are dropped before any parsing happens.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "gorgo/net/byte_stream.h"

namespace gorgo::net {

// Fits in one Ethernet frame through common tunnels (IPv6 + UDP + VPN overhead),
// so packets are never IP-fragmented. Fragmented UDP is lost far more often.
inline constexpr size_t kMaxPacketSize = 1200;

// Largest single message. Bigger payloads (for example, the full world state
// a late joiner needs) will go through a fragmentation layer in a later pass.
inline constexpr size_t kMaxMessageSize = 1024;

// The id that VersionNotice packets are sealed with. It must never change.
inline constexpr uint32_t kVersionNoticeId = 0x56455253;  // "VERS"

// Connection requests are padded to this size so that the server's reply is
// never larger than the request. That stops the server being used to amplify
// traffic towards a spoofed victim address.
inline constexpr size_t kHandshakePaddedSize = 256;

enum class PacketType : uint8_t {
    ConnectionRequest = 1,   // C->S  u64 client_salt, padding
    Challenge = 2,           // S->C  u64 client_salt, u64 token
    ChallengeResponse = 3,   // C->S  u64 client_salt, u64 token, padding
    ConnectionAccepted = 4,  // S->C  u64 client_salt, u64 server_salt, u16 client_index
    ConnectionDenied = 5,    // S->C  u64 client_salt, u8 reason
    Payload = 6,             // both  u64 session, then the connection's ack header and messages
    Disconnect = 7,          // both  u64 session
    // S->C  u64 client_salt. Sealed with kVersionNoticeId instead of the protocol id, so that a client of any version can read it.
    VersionNotice = 8,
};

enum class DenyReason : uint8_t {
    ServerFull = 1,
};

enum class DisconnectReason : uint8_t {
    None = 0,
    LocalRequest,      // we called disconnect()
    RemoteRequest,     // the peer sent a Disconnect packet
    TimedOut,          // nothing received for ServerConfig/ClientConfig::timeout
    ConnectTimedOut,   // handshake did not finish in time
    Denied,            // server refused the connection (for example, it is full)
    ProtocolError,     // the peer broke the protocol (for example, overflowed a reliable window)
    WrongVersion,      // no connection: the server is built with another protocol id
};

const char* to_string(DisconnectReason r);

// Starts a packet: reserves the checksum, writes the type.
inline void begin_packet(ByteWriter& w, PacketType type) {
    w.u32(0);
    w.u8(uint8_t(type));
}

// Seals a packet by computing its checksum. Returns the bytes to send, or an
// empty span if the writer overflowed.
std::span<const uint8_t> finish_packet(ByteWriter& w, uint32_t protocol_id);

// Verifies the checksum and returns the packet type with a reader positioned
// at the body. Returns nullopt for anything malformed or from another protocol.
std::optional<PacketType> open_packet(std::span<const uint8_t> datagram, uint32_t protocol_id, ByteReader& body);

}  // namespace gorgo::net
