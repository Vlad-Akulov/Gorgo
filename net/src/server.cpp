#include "gorgo/net/server.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace gorgo::net {

namespace {

// Challenge tokens are valid for the current and the previous bucket, so a
// token lives between kTokenBucketSeconds and twice that.
constexpr double kTokenBucketSeconds = 10.0;
// Bounds the work one update can do, so a packet flood cannot stall a tick.
constexpr int kMaxPacketsPerUpdate = 4096;
constexpr int kDisconnectRedundancy = 3;

double interval_for(double rate) { return 1.0 / std::clamp(rate, kMinSendRate, kMaxSendRate); }

}  // namespace

Server::Server(Transport& transport, const ServerConfig& config) : transport_(transport), config_(config) {
    if (config_.secret.k0 == 0 && config_.secret.k1 == 0) {
        config_.secret = SipKey{secure_random_u64(), secure_random_u64()};
    }
    config_.connection.validate();
    slots_.resize(config_.max_clients);
    handshake_tokens_ = config_.max_handshake_replies_per_second;
}

bool Server::take_handshake_token() {
    const double rate = config_.max_handshake_replies_per_second;
    if (rate <= 0.0) return true;
    handshake_tokens_ = std::min(rate, handshake_tokens_ + rate * std::max(0.0, now_ - handshake_refill_time_));
    handshake_refill_time_ = now_;
    if (handshake_tokens_ < 1.0) {
        ++handshake_replies_dropped_;
        return false;
    }
    handshake_tokens_ -= 1.0;
    return true;
}

void Server::update(double now) {
    now_ = now;
    transport_.update(now);

    // Slots closed during the previous update become free only now, so the
    // application had a full tick to drain their last messages.
    for (Slot& s : slots_) {
        if (s.state == SlotState::Closing) s.state = SlotState::Free;
    }

    std::array<uint8_t, kMaxPacketSize> buffer;
    for (int i = 0; i < kMaxPacketsPerUpdate; ++i) {
        Address from;
        const int n = transport_.receive(from, buffer);
        if (n < 0) break;
        handle_packet(from, std::span<const uint8_t>(buffer.data(), size_t(n)));
    }

    for (uint16_t i = 0; i < slots_.size(); ++i) {
        Slot& s = slots_[i];
        if (s.state != SlotState::Connected) continue;
        if (s.connection->failed()) {
            close_slot(i, DisconnectReason::ProtocolError, true);
        } else if (now - s.last_receive > config_.timeout) {
            close_slot(i, DisconnectReason::TimedOut, false);
        }
    }

    for (Slot& s : slots_) {
        if (s.state != SlotState::Connected || now < s.next_send) continue;
        send_payload(s);
        s.next_send += s.send_interval;
        // After a long stall, resume the normal rate instead of bursting to catch up.
        if (s.next_send < now) s.next_send = now + s.send_interval;
    }
}

bool Server::poll_event(NetEvent& out) {
    if (events_.empty()) return false;
    out = events_.front();
    events_.pop_front();
    return true;
}

bool Server::send(uint16_t client, size_t channel, std::span<const uint8_t> message) {
    if (!is_connected(client)) return false;
    return slots_[client].connection->send(channel, message);
}

bool Server::receive(uint16_t client, size_t channel, std::vector<uint8_t>& out) {
    if (client >= slots_.size() || slots_[client].state == SlotState::Free || !slots_[client].connection) return false;
    return slots_[client].connection->receive(channel, out);
}

void Server::disconnect(uint16_t client) {
    if (is_connected(client)) close_slot(client, DisconnectReason::LocalRequest, true);
}

void Server::set_bandwidth(uint16_t client, double bytes_per_second) {
    if (is_connected(client)) slots_[client].connection->set_max_bytes_per_second(bytes_per_second);
}

void Server::set_send_rate(uint16_t client, double packets_per_second) {
    if (!is_connected(client)) return;
    Slot& s = slots_[client];
    s.send_interval = interval_for(packets_per_second);
    s.next_send = std::min(s.next_send, now_ + s.send_interval);
}

bool Server::is_connected(uint16_t client) const {
    return client < slots_.size() && slots_[client].state == SlotState::Connected;
}

size_t Server::connected_count() const {
    return size_t(std::count_if(slots_.begin(), slots_.end(), [](const Slot& s) { return s.state == SlotState::Connected; }));
}

const Address* Server::client_address(uint16_t client) const {
    return is_connected(client) ? &slots_[client].address : nullptr;
}

const ConnectionStats* Server::client_stats(uint16_t client) const {
    return is_connected(client) ? &slots_[client].connection->stats() : nullptr;
}

// ---- incoming --------------------------------------------------------------

void Server::handle_packet(const Address& from, std::span<const uint8_t> datagram) {
    ByteReader body(std::span<const uint8_t>{});
    const auto type = open_packet(datagram, config_.protocol_id, body);
    if (!type) return on_other_version(from, datagram);
    switch (*type) {
        case PacketType::ConnectionRequest: on_connection_request(from, body, datagram.size()); break;
        case PacketType::ChallengeResponse: on_challenge_response(from, body, datagram.size()); break;
        case PacketType::Payload: on_payload(from, body); break;
        case PacketType::Disconnect: on_disconnect(from, body); break;
        default: break;  // server-to-client types are ignored
    }
}

// A packet that fails our checksum but is shaped like a connection request: most likely a client of another version. Tell
// it so (it only believes this if nothing else ever answers). The reply is far smaller than the request.
void Server::on_other_version(const Address& from, std::span<const uint8_t> datagram) {
    constexpr size_t kHeader = 5, kSalt = 8;  // checksum and type, then the client's salt
    if (datagram.size() < kHandshakePaddedSize || datagram[4] != uint8_t(PacketType::ConnectionRequest)) return;
    if (!take_handshake_token()) return;
    ++other_version_requests_;
    ByteReader r(datagram.subspan(kHeader, kSalt));
    std::array<uint8_t, 32> buffer;
    ByteWriter w(buffer);
    begin_packet(w, PacketType::VersionNotice);
    w.u64(r.u64());
    if (auto bytes = finish_packet(w, kVersionNoticeId); !bytes.empty()) transport_.send(from, bytes);
}

void Server::on_connection_request(const Address& from, ByteReader& r, size_t datagram_size) {
    if (datagram_size < kHandshakePaddedSize) return;
    const uint64_t client_salt = r.u64();
    if (!r.ok()) return;

    if (!take_handshake_token()) return;
    if (connected_count() >= config_.max_clients && !by_address_.contains(from)) {
        send_denied(from, client_salt, DenyReason::ServerFull);
        return;
    }

    const uint64_t bucket = uint64_t(std::max(0.0, now_) / kTokenBucketSeconds);
    std::array<uint8_t, 32> buf;
    ByteWriter w(buf);
    begin_packet(w, PacketType::Challenge);
    w.u64(client_salt);
    w.u64(make_token(from, client_salt, bucket));
    if (auto bytes = finish_packet(w, config_.protocol_id); !bytes.empty()) transport_.send(from, bytes);
}

void Server::on_challenge_response(const Address& from, ByteReader& r, size_t datagram_size) {
    if (datagram_size < kHandshakePaddedSize) return;
    const uint64_t client_salt = r.u64();
    const uint64_t token = r.u64();
    if (!r.ok()) return;

    const uint64_t bucket = uint64_t(std::max(0.0, now_) / kTokenBucketSeconds);
    const bool valid = token == make_token(from, client_salt, bucket) ||
                       (bucket > 0 && token == make_token(from, client_salt, bucket - 1));
    if (!valid) return;

    if (auto it = by_address_.find(from); it != by_address_.end()) {
        Slot& existing = slots_[it->second];
        if (existing.client_salt == client_salt) {
            // Our ConnectionAccepted was lost; say it again.
            if (take_handshake_token()) send_accepted(existing, it->second);
            return;
        }
        // Same address, new salt: the client restarted. Replace the old session.
        close_slot(it->second, DisconnectReason::RemoteRequest, false);
    }

    uint16_t index = 0;
    while (index < slots_.size() && slots_[index].state != SlotState::Free) ++index;
    if (index == slots_.size()) {
        if (take_handshake_token()) send_denied(from, client_salt, DenyReason::ServerFull);
        return;
    }

    Slot& s = slots_[index];
    s.state = SlotState::Connected;
    s.address = from;
    s.client_salt = client_salt;
    s.server_salt = secure_random_u64();
    s.session = client_salt ^ s.server_salt;
    s.last_receive = now_;
    s.send_interval = interval_for(config_.send_rate);
    s.next_send = now_;
    s.connection = std::make_unique<Connection>(config_.connection);
    by_address_[from] = index;

    send_accepted(s, index);
    events_.push_back(NetEvent{NetEvent::Type::Connected, index, DisconnectReason::None});
}

void Server::on_payload(const Address& from, ByteReader& r) {
    const uint64_t session = r.u64();
    if (!r.ok()) return;
    Slot* s = find_session(from, session);
    if (!s) return;
    if (s->connection->read_payload(now_, r)) s->last_receive = now_;
}

void Server::on_disconnect(const Address& from, ByteReader& r) {
    const uint64_t session = r.u64();
    if (!r.ok() || !r.at_end()) return;
    uint16_t index = 0;
    if (find_session(from, session, &index)) close_slot(index, DisconnectReason::RemoteRequest, false);
}

Server::Slot* Server::find_session(const Address& from, uint64_t session, uint16_t* index_out) {
    auto it = by_address_.find(from);
    if (it == by_address_.end()) return nullptr;
    Slot& s = slots_[it->second];
    if (s.state != SlotState::Connected || s.session != session) return nullptr;
    if (index_out) *index_out = it->second;
    return &s;
}

// ---- outgoing --------------------------------------------------------------

uint64_t Server::make_token(const Address& addr, uint64_t client_salt, uint64_t bucket) const {
    std::array<uint8_t, 1 + 2 + 16 + 8 + 8> buf;
    ByteWriter w(buf);
    w.u8(uint8_t(addr.family()));
    w.u16(addr.port());
    w.bytes(addr.bytes());
    w.u64(client_salt);
    w.u64(bucket);
    return siphash24(config_.secret, w.written());
}

void Server::send_accepted(const Slot& slot, uint16_t index) {
    std::array<uint8_t, 32> buf;
    ByteWriter w(buf);
    begin_packet(w, PacketType::ConnectionAccepted);
    w.u64(slot.client_salt);
    w.u64(slot.server_salt);
    w.u16(index);
    if (auto bytes = finish_packet(w, config_.protocol_id); !bytes.empty()) transport_.send(slot.address, bytes);
}

void Server::send_denied(const Address& to, uint64_t client_salt, DenyReason reason) {
    std::array<uint8_t, 16> buf;
    ByteWriter w(buf);
    begin_packet(w, PacketType::ConnectionDenied);
    w.u64(client_salt);
    w.u8(uint8_t(reason));
    if (auto bytes = finish_packet(w, config_.protocol_id); !bytes.empty()) transport_.send(to, bytes);
}

void Server::send_payload(Slot& s) {
    std::array<uint8_t, kMaxPacketSize> buf;
    ByteWriter w(buf);
    begin_packet(w, PacketType::Payload);
    w.u64(s.session);
    s.connection->write_payload(now_, w, w.remaining());
    if (auto bytes = finish_packet(w, config_.protocol_id); !bytes.empty()) transport_.send(s.address, bytes);
}

void Server::close_slot(uint16_t index, DisconnectReason reason, bool notify_peer) {
    Slot& s = slots_[index];
    if (s.state != SlotState::Connected) return;
    if (notify_peer) {
        // Disconnect is not acknowledged. Sending it a few times makes it very
        // likely to arrive; if it does not, the client times out anyway.
        std::array<uint8_t, 16> buf;
        ByteWriter w(buf);
        begin_packet(w, PacketType::Disconnect);
        w.u64(s.session);
        if (auto bytes = finish_packet(w, config_.protocol_id); !bytes.empty()) {
            for (int i = 0; i < kDisconnectRedundancy; ++i) transport_.send(s.address, bytes);
        }
    }
    by_address_.erase(s.address);
    s.state = SlotState::Closing;
    events_.push_back(NetEvent{NetEvent::Type::Disconnected, index, reason});
}

}  // namespace gorgo::net
