#include "gorgo/net/connection.h"

#include <algorithm>
#include <cmath>

namespace gorgo::net {

namespace {

constexpr uint8_t kFlagHasAck = 0x01;
constexpr size_t kHeaderSize = 1 + 2 + 2 + 4;

// Bytes before a message's data: channel, length, and the id if the channel has one.
size_t message_header_size(ChannelType t) { return t == ChannelType::Unreliable ? 3 : 5; }

// A sent packet this many sequences old is past every ack the peer could
// still send for it, so if it is still unacked we count it as lost.
constexpr uint16_t kLossHorizon = 64;
static_assert(kLossHorizon > 33 && kLossHorizon < Connection::kPacketHistory);

constexpr double kInitialResendTimeout = 0.25;
constexpr double kMinResendTimeout = 0.05;
constexpr double kMaxResendTimeout = 1.0;

}  // namespace

Connection::Connection(const ConnectionConfig& config) : config_(config) {
    channels_.reserve(config_.channels.size());
    for (ChannelType t : config_.channels) {
        channels_.emplace_back();
        channels_.back().type = t;
    }
}

bool Connection::send(size_t channel, std::span<const uint8_t> message) {
    if (channel >= channels_.size() || message.size() > kMaxMessageSize) return false;
    Channel& ch = channels_[channel];

    if (ch.type == ChannelType::Reliable) {
        if (seq_distance(ch.oldest_unacked, ch.next_send_id) >= kReliableWindow) return false;
        ReliableSend* e = ch.send_buffer.insert(ch.next_send_id);
        e->data.assign(message.begin(), message.end());
        e->last_sent = -1.0;
        ++ch.next_send_id;
        return true;
    }

    if (ch.unreliable_queue.size() >= config_.max_unreliable_queue) {
        ch.unreliable_queue.pop_front();
        ++stats_.unreliable_dropped;
    }
    ch.unreliable_queue.emplace_back(message.begin(), message.end());
    return true;
}

double Connection::resend_timeout() const {
    if (!have_rtt_) return kInitialResendTimeout;
    return std::clamp(stats_.rtt + 4.0 * stats_.rtt_variance, kMinResendTimeout, kMaxResendTimeout);
}

void Connection::write_payload(double now, ByteWriter& w, size_t budget) {
    const uint16_t seq = next_packet_seq_++;

    if (const SentPacket* old = sent_packets_.find(uint16_t(seq - kLossHorizon))) {
        const double lost = old->acked ? 0.0 : 1.0;
        stats_.packet_loss += (lost - stats_.packet_loss) * 0.05;
    }

    SentPacket* sp = sent_packets_.insert(seq);
    sp->time = now;

    uint8_t flags = 0;
    uint16_t ack = 0;
    uint32_t ack_bits = 0;
    if (received_any_) {
        flags |= kFlagHasAck;
        ack = uint16_t(received_packets_.next_sequence() - 1);
        for (uint16_t i = 0; i < 32; ++i) {
            if (received_packets_.contains(uint16_t(ack - 1 - i))) ack_bits |= (1u << i);
        }
    }
    w.u8(flags);
    w.u16(seq);
    w.u16(ack);
    w.u32(ack_bits);

    size_t remaining = budget > kHeaderSize ? budget - kHeaderSize : 0;
    const double rto = resend_timeout();

    // Reliable first, oldest message first, so the receiver's in-order queue
    // is unblocked as early as possible.
    for (size_t c = 0; c < channels_.size(); ++c) {
        Channel& ch = channels_[c];
        if (ch.type != ChannelType::Reliable) continue;
        for (uint16_t id = ch.oldest_unacked; id != ch.next_send_id; ++id) {
            if (sp->num_refs == kMaxReliablePerPacket) break;
            ReliableSend* e = ch.send_buffer.find(id);
            if (!e) continue;  // already acked
            if (e->last_sent >= 0.0 && now - e->last_sent < rto) continue;
            const size_t need = message_header_size(ch.type) + e->data.size();
            if (need > remaining) continue;  // a smaller message later on may still fit

            w.u8(uint8_t(c));
            w.u16(uint16_t(e->data.size()));
            w.u16(id);
            w.bytes(e->data);
            remaining -= need;

            if (e->last_sent >= 0.0) ++stats_.reliable_resends;
            e->last_sent = now;
            sp->refs[sp->num_refs++] = MessageRef{uint8_t(c), id};
        }
    }

    for (size_t c = 0; c < channels_.size(); ++c) {
        Channel& ch = channels_[c];
        if (ch.type == ChannelType::Reliable) continue;
        while (!ch.unreliable_queue.empty()) {
            const auto& msg = ch.unreliable_queue.front();
            const size_t need = message_header_size(ch.type) + msg.size();
            if (need > remaining) break;  // keep it for the next packet
            w.u8(uint8_t(c));
            w.u16(uint16_t(msg.size()));
            if (ch.type == ChannelType::UnreliableSequenced) w.u16(ch.next_sequenced_id++);
            w.bytes(msg);
            remaining -= need;
            ch.unreliable_queue.pop_front();
        }
    }

    ++stats_.packets_sent;
}

bool Connection::read_payload(double now, ByteReader& r) {
    const uint8_t flags = r.u8();
    const uint16_t seq = r.u16();
    const uint16_t ack = r.u16();
    const uint32_t ack_bits = r.u32();

    auto reject = [this] {
        ++stats_.packets_rejected;
        return false;
    };

    if (!r.ok() || (flags & ~kFlagHasAck) != 0) return reject();
    if (received_packets_.contains(seq)) return reject();  // duplicate
    if (received_any_ && seq_less(seq, uint16_t(received_packets_.next_sequence() - kPacketHistory))) return reject();

    // Parse every message before acting on any of them. A packet is either
    // applied completely or not at all; a half-applied packet that we then
    // ack would silently lose the reliable messages we skipped.
    struct Staged {
        uint8_t channel;
        uint16_t id;
        std::span<const uint8_t> data;
    };
    std::array<Staged, kMaxPacketSize / 3> staged;
    size_t num_staged = 0;

    while (r.remaining() > 0) {
        const uint8_t c = r.u8();
        const uint16_t len = r.u16();
        if (!r.ok() || c >= channels_.size() || len > kMaxMessageSize) return reject();
        const Channel& ch = channels_[c];
        uint16_t id = 0;
        if (ch.type != ChannelType::Unreliable) id = r.u16();
        auto data = r.bytes(len);
        if (!r.ok() || num_staged == staged.size()) return reject();

        if (ch.type == ChannelType::Reliable && !seq_less(id, ch.next_receive_id) &&
            seq_distance(ch.next_receive_id, id) >= kReliableWindow) {
            // The sender never runs more than one window ahead of what we have
            // delivered, so this can only come from a broken or hostile peer.
            failed_ = true;
            return reject();
        }
        staged[num_staged++] = Staged{c, id, data};
    }
    if (!r.at_end()) return reject();

    received_packets_.insert(seq);
    received_any_ = true;
    ++stats_.packets_received;

    if (flags & kFlagHasAck) {
        on_packet_acked(ack, now);
        for (uint16_t i = 0; i < 32; ++i) {
            if (ack_bits & (1u << i)) on_packet_acked(uint16_t(ack - 1 - i), now);
        }
    }

    for (size_t i = 0; i < num_staged; ++i) {
        const Staged& m = staged[i];
        Channel& ch = channels_[m.channel];
        switch (ch.type) {
            case ChannelType::Reliable: {
                if (seq_less(m.id, ch.next_receive_id) || ch.receive_buffer.contains(m.id)) break;  // duplicate
                if (auto* slot = ch.receive_buffer.insert(m.id)) slot->assign(m.data.begin(), m.data.end());
                while (auto* next = ch.receive_buffer.find(ch.next_receive_id)) {
                    ch.delivered.push_back(std::move(*next));
                    ch.receive_buffer.remove(ch.next_receive_id);
                    ++ch.next_receive_id;
                }
                break;
            }
            case ChannelType::UnreliableSequenced:
                if (ch.have_sequenced && !seq_greater(m.id, ch.last_sequenced_id)) break;  // stale
                ch.have_sequenced = true;
                ch.last_sequenced_id = m.id;
                ch.delivered.emplace_back(m.data.begin(), m.data.end());
                break;
            case ChannelType::Unreliable:
                ch.delivered.emplace_back(m.data.begin(), m.data.end());
                break;
        }
    }
    return true;
}

bool Connection::receive(size_t channel, std::vector<uint8_t>& out) {
    if (channel >= channels_.size()) return false;
    auto& q = channels_[channel].delivered;
    if (q.empty()) return false;
    out = std::move(q.front());
    q.pop_front();
    return true;
}

void Connection::on_packet_acked(uint16_t seq, double now) {
    SentPacket* sp = sent_packets_.find(seq);
    if (!sp || sp->acked) return;
    sp->acked = true;
    ++stats_.packets_acked;
    on_rtt_sample(now - sp->time);
    for (uint8_t i = 0; i < sp->num_refs; ++i) {
        const MessageRef& ref = sp->refs[i];
        on_reliable_acked(channels_[ref.channel], ref.id);
    }
}

void Connection::on_rtt_sample(double sample) {
    if (sample < 0) sample = 0;
    // RFC 6298 smoothing: the variance term keeps the resend timeout above the
    // normal spread of round trips, so jitter alone does not cause resends.
    if (!have_rtt_) {
        stats_.rtt = sample;
        stats_.rtt_variance = sample / 2.0;
        have_rtt_ = true;
        return;
    }
    stats_.rtt_variance = 0.75 * stats_.rtt_variance + 0.25 * std::fabs(stats_.rtt - sample);
    stats_.rtt = 0.875 * stats_.rtt + 0.125 * sample;
}

void Connection::on_reliable_acked(Channel& ch, uint16_t id) {
    if (!ch.send_buffer.contains(id)) return;  // acked earlier through another packet
    ch.send_buffer.remove(id);
    while (ch.oldest_unacked != ch.next_send_id && !ch.send_buffer.contains(ch.oldest_unacked)) ++ch.oldest_unacked;
}

}  // namespace gorgo::net
