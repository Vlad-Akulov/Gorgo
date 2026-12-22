#include "gorgo/net/protocol.h"

#include "gorgo/net/hash.h"

namespace gorgo::net {

namespace {
uint32_t packet_checksum(uint32_t protocol_id, std::span<const uint8_t> after_checksum) {
    const uint8_t id[4] = {uint8_t(protocol_id), uint8_t(protocol_id >> 8), uint8_t(protocol_id >> 16),
                           uint8_t(protocol_id >> 24)};
    return crc32(after_checksum, crc32(id));
}
}  // namespace

std::span<const uint8_t> finish_packet(ByteWriter& w, uint32_t protocol_id) {
    if (!w.ok() || w.size() < 5) return {};
    const auto bytes = w.written();
    w.patch_u32(0, packet_checksum(protocol_id, bytes.subspan(4)));
    return w.ok() ? w.written() : std::span<const uint8_t>{};
}

std::optional<PacketType> open_packet(std::span<const uint8_t> datagram, uint32_t protocol_id, ByteReader& body) {
    if (datagram.size() < 5 || datagram.size() > kMaxPacketSize) return std::nullopt;
    ByteReader r(datagram);
    const uint32_t checksum = r.u32();
    if (checksum != packet_checksum(protocol_id, datagram.subspan(4))) return std::nullopt;
    const uint8_t type = r.u8();
    if (type < uint8_t(PacketType::ConnectionRequest) || type > uint8_t(PacketType::VersionNotice)) return std::nullopt;
    body = ByteReader(datagram.subspan(5));
    return PacketType(type);
}

const char* to_string(DisconnectReason r) {
    switch (r) {
        case DisconnectReason::None: return "none";
        case DisconnectReason::LocalRequest: return "local request";
        case DisconnectReason::RemoteRequest: return "remote request";
        case DisconnectReason::TimedOut: return "timed out";
        case DisconnectReason::ConnectTimedOut: return "connect timed out";
        case DisconnectReason::Denied: return "denied";
        case DisconnectReason::ProtocolError: return "protocol error";
        case DisconnectReason::WrongVersion: return "wrong version";
    }
    return "unknown";
}

}  // namespace gorgo::net
