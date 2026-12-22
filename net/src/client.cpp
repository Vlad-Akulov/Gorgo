#include "gorgo/net/client.h"

#include <algorithm>
#include <array>

namespace gorgo::net {

namespace {
constexpr int kMaxPacketsPerUpdate = 1024;
constexpr int kDisconnectRedundancy = 3;
double interval_for(double rate) { return 1.0 / std::clamp(rate, kMinSendRate, kMaxSendRate); }
}  // namespace

Client::Client(Transport& transport, const ClientConfig& config)
    : transport_(transport), config_(config), send_interval_(interval_for(config.send_rate)) {
    config_.connection.validate();
}

void Client::set_bandwidth(double bytes_per_second) {
    if (connection_) connection_->set_max_bytes_per_second(bytes_per_second);
}

void Client::connect(const Address& server, double now) {
    if (state_ != State::Disconnected) close(DisconnectReason::LocalRequest, true);
    connection_.reset();
    server_ = server;
    now_ = now;
    connect_start_ = now;
    handshake_sent_ = false;
    client_salt_ = secure_random_u64();
    token_ = 0;
    saw_other_version_ = false;
    session_ = 0;
    last_reason_ = DisconnectReason::None;
    state_ = State::SendingRequest;
}

void Client::disconnect() {
    if (state_ != State::Disconnected) close(DisconnectReason::LocalRequest, true);
}

void Client::update(double now) {
    now_ = now;
    transport_.update(now);

    std::array<uint8_t, kMaxPacketSize> buffer;
    for (int i = 0; i < kMaxPacketsPerUpdate; ++i) {
        Address from;
        const int n = transport_.receive(from, buffer);
        if (n < 0) break;
        if (state_ == State::Disconnected || from != server_) continue;
        handle_packet(std::span<const uint8_t>(buffer.data(), size_t(n)));
    }

    switch (state_) {
        case State::Disconnected:
            break;
        case State::SendingRequest:
        case State::SendingResponse:
            if (now - connect_start_ > config_.connect_timeout) {
                close(saw_other_version_ ? DisconnectReason::WrongVersion : DisconnectReason::ConnectTimedOut, false);
            } else if (!handshake_sent_ || now - last_handshake_send_ >= config_.handshake_interval) {
                send_handshake();
            }
            break;
        case State::Connected:
            if (connection_->failed()) {
                close(DisconnectReason::ProtocolError, true);
            } else if (now - last_receive_ > config_.timeout) {
                close(DisconnectReason::TimedOut, false);
            } else if (now >= next_send_) {
                send_payload();
                next_send_ += send_interval_;
                if (next_send_ < now) next_send_ = now + send_interval_;
            }
            break;
    }
}

bool Client::poll_event(NetEvent& out) {
    if (events_.empty()) return false;
    out = events_.front();
    events_.pop_front();
    return true;
}

bool Client::send(size_t channel, std::span<const uint8_t> message) {
    return state_ == State::Connected && connection_->send(channel, message);
}

bool Client::receive(size_t channel, std::vector<uint8_t>& out) {
    return connection_ && connection_->receive(channel, out);
}

void Client::set_send_rate(double packets_per_second) {
    send_interval_ = interval_for(packets_per_second);
    next_send_ = std::min(next_send_, now_ + send_interval_);
}

void Client::handle_packet(std::span<const uint8_t> datagram) {
    ByteReader r(std::span<const uint8_t>{});
    const auto type = open_packet(datagram, config_.protocol_id, r);
    if (!type) {
        ByteReader notice(std::span<const uint8_t>{});
        if (open_packet(datagram, kVersionNoticeId, notice) == PacketType::VersionNotice && notice.u64() == client_salt_ && notice.ok())
            saw_other_version_ = true;
        return;
    }

    switch (*type) {
        case PacketType::Challenge: {
            const uint64_t salt = r.u64();
            const uint64_t token = r.u64();
            if (!r.ok() || !r.at_end() || salt != client_salt_) return;
            if (state_ != State::SendingRequest && state_ != State::SendingResponse) return;
            token_ = token;
            if (state_ == State::SendingRequest) {
                state_ = State::SendingResponse;
                send_handshake();  // answer right away instead of waiting for the resend timer
            }
            break;
        }
        case PacketType::ConnectionAccepted: {
            const uint64_t salt = r.u64();
            const uint64_t server_salt = r.u64();
            const uint16_t index = r.u16();
            if (!r.ok() || !r.at_end() || salt != client_salt_) return;
            if (state_ != State::SendingResponse) return;  // duplicates after connecting are ignored
            session_ = client_salt_ ^ server_salt;
            client_index_ = index;
            connection_ = std::make_unique<Connection>(config_.connection);
            last_receive_ = now_;
            next_send_ = now_;
            state_ = State::Connected;
            events_.push_back(NetEvent{NetEvent::Type::Connected, 0, DisconnectReason::None});
            break;
        }
        case PacketType::ConnectionDenied: {
            const uint64_t salt = r.u64();
            (void)r.u8();
            if (!r.ok() || !r.at_end() || salt != client_salt_) return;
            if (state_ == State::SendingRequest || state_ == State::SendingResponse) close(DisconnectReason::Denied, false);
            break;
        }
        case PacketType::Payload: {
            const uint64_t session = r.u64();
            if (!r.ok() || state_ != State::Connected || session != session_) return;
            if (connection_->read_payload(now_, r)) last_receive_ = now_;
            break;
        }
        case PacketType::Disconnect: {
            const uint64_t session = r.u64();
            if (!r.ok() || !r.at_end() || state_ != State::Connected || session != session_) return;
            close(DisconnectReason::RemoteRequest, false);
            break;
        }
        default:
            break;  // client-to-server types are ignored
    }
}

void Client::send_handshake() {
    std::array<uint8_t, kHandshakePaddedSize> buf;
    ByteWriter w(buf);
    if (state_ == State::SendingRequest) {
        begin_packet(w, PacketType::ConnectionRequest);
        w.u64(client_salt_);
    } else {
        begin_packet(w, PacketType::ChallengeResponse);
        w.u64(client_salt_);
        w.u64(token_);
    }
    w.zeros(w.remaining());
    if (auto bytes = finish_packet(w, config_.protocol_id); !bytes.empty()) transport_.send(server_, bytes);
    handshake_sent_ = true;
    last_handshake_send_ = now_;
}

void Client::send_payload() {
    std::array<uint8_t, kMaxPacketSize> buf;
    ByteWriter w(buf);
    begin_packet(w, PacketType::Payload);
    w.u64(session_);
    connection_->write_payload(now_, w, w.remaining());
    if (auto bytes = finish_packet(w, config_.protocol_id); !bytes.empty()) transport_.send(server_, bytes);
}

void Client::send_disconnect_packets() {
    std::array<uint8_t, 16> buf;
    ByteWriter w(buf);
    begin_packet(w, PacketType::Disconnect);
    w.u64(session_);
    if (auto bytes = finish_packet(w, config_.protocol_id); !bytes.empty()) {
        for (int i = 0; i < kDisconnectRedundancy; ++i) transport_.send(server_, bytes);
    }
}

void Client::close(DisconnectReason reason, bool notify_peer) {
    if (notify_peer && state_ == State::Connected) send_disconnect_packets();
    state_ = State::Disconnected;
    last_reason_ = reason;
    events_.push_back(NetEvent{NetEvent::Type::Disconnected, 0, reason});
}

}  // namespace gorgo::net
