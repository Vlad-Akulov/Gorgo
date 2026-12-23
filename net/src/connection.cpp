#include "gorgo/net/connection.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace gorgo::net {

namespace {

constexpr uint8_t kFlagHasAck = 0x01;
constexpr uint8_t kFragmentBit = 0x80;
constexpr size_t kHeaderSize = 1 + 2 + 2 + 4;

// Bytes before a message's data: channel, length, the id if the channel has
// one, and the fragment index and count if it is a fragment.
size_t message_header_size(ChannelType t, bool fragment) {
    if (t == ChannelType::Unreliable) return 3;
    return fragment ? 7 : 5;
}

// A sent packet this many sequences old is past every ack the peer could
// still send for it, so if it is still unacked we count it as lost.
constexpr uint16_t kLossHorizon = 64;
static_assert(kLossHorizon > 33 && kLossHorizon < Connection::kPacketHistory);

constexpr double kInitialResendTimeout = 0.25;
constexpr double kMinResendTimeout = 0.05;
constexpr double kMaxResendTimeout = 1.0;

// The bandwidth bucket holds at most this many seconds of budget (and never
// less than one full packet), which bounds how bursty a limited link can be.
constexpr double kBurstSeconds = 0.1;

static_assert(kMaxFragments <= 256, "fragment index must fit in a byte");
static_assert(kMaxFragments < Connection::kReliableWindow, "a whole message must fit in the window");

}  // namespace

void ConnectionConfig::validate() const {
    if (channels.empty() || channels.size() > kMaxChannels)
        throw std::invalid_argument("ConnectionConfig: need 1 to 127 channels");
    for (const ChannelConfig& c : channels) {
        if (!(c.priority > 0.0) || !std::isfinite(c.priority))
            throw std::invalid_argument("ConnectionConfig: channel priority must be a positive number");
    }
    if (!(max_bytes_per_second >= 0.0) || !std::isfinite(max_bytes_per_second))
        throw std::invalid_argument("ConnectionConfig: max_bytes_per_second must be >= 0");
    if (max_unreliable_queue == 0) throw std::invalid_argument("ConnectionConfig: max_unreliable_queue must be > 0");
}

bool Connection::Channel::has_pending() const {
    if (config.type == ChannelType::Reliable) return oldest_unacked != next_send_id;
    return !unreliable_queue.empty();
}

Connection::Connection(const ConnectionConfig& config) : config_(config) {
    config_.validate();
    channels_.resize(config_.channels.size());
    for (size_t i = 0; i < channels_.size(); ++i) channels_[i].config = config_.channels[i];
}

bool Connection::send(size_t channel, std::span<const uint8_t> message) {
    if (channel >= channels_.size()) return false;
    Channel& ch = channels_[channel];

    if (ch.config.type == ChannelType::Reliable) {
        if (message.size() > kMaxReliableMessageSize) return false;
        const size_t pieces = message.size() <= kMaxMessageSize ? 1 : (message.size() + kMaxMessageSize - 1) / kMaxMessageSize;
        if (seq_distance(ch.oldest_unacked, ch.next_send_id) + pieces > kReliableWindow) return false;
        for (size_t i = 0; i < pieces; ++i) {
            const size_t begin = i * kMaxMessageSize;
            const size_t end = std::min(message.size(), begin + kMaxMessageSize);
            ReliableEntry* e = ch.send_buffer.insert(ch.next_send_id);
            e->data.assign(message.begin() + begin, message.begin() + end);
            e->fragment = pieces > 1;
            e->frag_index = uint8_t(i);
            e->frag_last = uint8_t(pieces - 1);
            ++ch.next_send_id;
        }
        return true;
    }

    if (message.size() > kMaxMessageSize) return false;
    if (ch.config.latest_only) {
        stats_.unreliable_dropped += ch.unreliable_queue.size();
        ch.unreliable_queue.clear();
    }
    if (ch.unreliable_queue.size() >= config_.max_unreliable_queue) {
        ch.unreliable_queue.pop_front();
        ++stats_.unreliable_dropped;
    }
    ch.unreliable_queue.emplace_back(message.begin(), message.end());
    return true;
}

void Connection::set_max_bytes_per_second(double bytes_per_second) {
    config_.max_bytes_per_second = std::isfinite(bytes_per_second) ? std::max(0.0, bytes_per_second) : 0.0;
    refilled_once_ = false;  // start the new limit with a full bucket
}

double Connection::resend_timeout() const {
    if (!have_rtt_) return kInitialResendTimeout;
    return std::clamp(stats_.rtt + 4.0 * stats_.rtt_variance, kMinResendTimeout, kMaxResendTimeout);
}

void Connection::write_payload(double now, ByteWriter& w, size_t budget) {
    const size_t start = w.size();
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

    const double rate = config_.max_bytes_per_second;
    if (rate > 0.0) {
        const double burst = std::max(rate * kBurstSeconds, double(kMaxPacketSize));
        if (!refilled_once_) {
            tokens_ = burst;
            refilled_once_ = true;
        } else {
            tokens_ = std::min(burst, tokens_ + rate * std::max(0.0, now - last_refill_));
        }
        last_refill_ = now;
        const double for_messages = tokens_ - double(kEnvelopeSize + kHeaderSize);
        remaining = for_messages <= 0.0 ? 0 : std::min(remaining, size_t(for_messages));
    }

    // Order channels by accumulated priority. Fixed array: at most 127 channels.
    std::array<uint8_t, kMaxChannels> order;
    size_t n = 0;
    for (size_t c = 0; c < channels_.size(); ++c) {
        Channel& ch = channels_[c];
        if (!ch.has_pending()) {
            ch.accumulator = 0.0;
            continue;
        }
        ch.accumulator += ch.config.priority;
        order[n++] = uint8_t(c);
    }
    std::stable_sort(order.begin(), order.begin() + n,
                     [this](uint8_t a, uint8_t b) { return channels_[a].accumulator > channels_[b].accumulator; });

    const double rto = resend_timeout();
    for (size_t i = 0; i < n && remaining > 0; ++i) {
        if (pack_channel(order[i], now, rto, w, remaining, *sp) > 0) channels_[order[i]].accumulator = 0.0;
    }

    const size_t packet_bytes = kEnvelopeSize + (w.size() - start);
    if (rate > 0.0) tokens_ -= double(packet_bytes);
    stats_.bytes_sent += packet_bytes;
    ++stats_.packets_sent;
}

size_t Connection::pack_channel(size_t c, double now, double rto, ByteWriter& w, size_t& remaining, SentPacket& sp) {
    Channel& ch = channels_[c];
    size_t written = 0;

    if (ch.config.type == ChannelType::Reliable) {
        // Oldest first, so the receiver's in-order queue unblocks as early as possible.
        for (uint16_t id = ch.oldest_unacked; id != ch.next_send_id; ++id) {
            if (sp.num_refs == kMaxReliablePerPacket) break;
            ReliableEntry* e = ch.send_buffer.find(id);
            if (!e) continue;  // already acked
            if (e->last_sent >= 0.0 && now - e->last_sent < rto) continue;
            const size_t need = message_header_size(ch.config.type, e->fragment) + e->data.size();
            if (need > remaining) continue;  // a smaller message later on may still fit

            w.u8(uint8_t(c) | (e->fragment ? kFragmentBit : 0));
            w.u16(uint16_t(e->data.size()));
            w.u16(id);
            if (e->fragment) {
                w.u8(e->frag_index);
                w.u8(e->frag_last);
            }
            w.bytes(e->data);
            remaining -= need;
            ++written;

            if (e->last_sent >= 0.0) ++stats_.reliable_resends;
            e->last_sent = now;
            sp.refs[sp.num_refs++] = MessageRef{uint8_t(c), id};
        }
        return written;
    }

    while (!ch.unreliable_queue.empty()) {
        const auto& msg = ch.unreliable_queue.front();
        const size_t need = message_header_size(ch.config.type, false) + msg.size();
        if (need > remaining) break;  // keep it for the next packet
        w.u8(uint8_t(c));
        w.u16(uint16_t(msg.size()));
        if (ch.config.type == ChannelType::UnreliableSequenced) w.u16(ch.next_sequenced_id++);
        w.bytes(msg);
        remaining -= need;
        ++written;
        ch.unreliable_queue.pop_front();
    }
    return written;
}

bool Connection::read_payload(double now, ByteReader& r) {
    const size_t body_size = r.remaining();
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
        bool fragment;
        uint8_t frag_index;
        uint8_t frag_last;
        uint16_t id;
        std::span<const uint8_t> data;
    };
    std::array<Staged, kMaxPacketSize / 3> staged;
    size_t num_staged = 0;

    while (r.remaining() > 0) {
        const uint8_t tag = r.u8();
        const uint16_t len = r.u16();
        const uint8_t c = tag & uint8_t(~kFragmentBit);
        const bool fragment = (tag & kFragmentBit) != 0;
        if (!r.ok() || c >= channels_.size() || len > kMaxMessageSize) return reject();
        const Channel& ch = channels_[c];
        if (fragment && ch.config.type != ChannelType::Reliable) return reject();
        uint16_t id = 0;
        uint8_t frag_index = 0, frag_last = 0;
        if (ch.config.type != ChannelType::Unreliable) id = r.u16();
        if (fragment) {
            frag_index = r.u8();
            frag_last = r.u8();
            if (frag_index > frag_last) return reject();
        }
        auto data = r.bytes(len);
        if (!r.ok() || num_staged == staged.size()) return reject();

        if (ch.config.type == ChannelType::Reliable && !seq_less(id, ch.next_receive_id) &&
            seq_distance(ch.next_receive_id, id) >= kReliableWindow) {
            // The sender never runs more than one window ahead of what we have
            // delivered, so this can only come from a broken or hostile peer.
            failed_ = true;
            return reject();
        }
        staged[num_staged++] = Staged{c, fragment, frag_index, frag_last, id, data};
    }
    if (!r.at_end()) return reject();

    received_packets_.insert(seq);
    received_any_ = true;
    ++stats_.packets_received;
    stats_.bytes_received += kEnvelopeSize + body_size;

    if (flags & kFlagHasAck) {
        on_packet_acked(ack, now);
        for (uint16_t i = 0; i < 32; ++i) {
            if (ack_bits & (1u << i)) on_packet_acked(uint16_t(ack - 1 - i), now);
        }
    }

    for (size_t i = 0; i < num_staged; ++i) {
        const Staged& m = staged[i];
        Channel& ch = channels_[m.channel];
        switch (ch.config.type) {
            case ChannelType::Reliable: {
                if (seq_less(m.id, ch.next_receive_id) || ch.receive_buffer.contains(m.id)) break;  // duplicate
                if (ReliableEntry* slot = ch.receive_buffer.insert(m.id)) {
                    slot->data.assign(m.data.begin(), m.data.end());
                    slot->fragment = m.fragment;
                    slot->frag_index = m.frag_index;
                    slot->frag_last = m.frag_last;
                }
                while (!failed_) {
                    ReliableEntry* next = ch.receive_buffer.find(ch.next_receive_id);
                    if (!next) break;
                    deliver_reliable(ch, *next);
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

void Connection::deliver_reliable(Channel& ch, ReliableEntry& e) {
    if (!e.fragment) {
        if (ch.assembling) {
            failed_ = true;  // a whole message in the middle of a fragmented one
            return;
        }
        ch.delivered.push_back(std::move(e.data));
        return;
    }

    if (e.frag_index == 0) {
        // A fragmented message has at least two pieces, and cannot start inside another.
        if (ch.assembling || e.frag_last == 0) {
            failed_ = true;
            return;
        }
        ch.assembling = true;
        ch.assembly_next = 0;
        ch.assembly_last = e.frag_last;
        ch.assembly.clear();
        ch.assembly.reserve((size_t(e.frag_last) + 1) * kMaxMessageSize);
    } else if (!ch.assembling || e.frag_index != ch.assembly_next || e.frag_last != ch.assembly_last) {
        failed_ = true;
        return;
    }

    // Every fragment but the last is exactly full; the last is not empty.
    const bool last = e.frag_index == e.frag_last;
    if ((!last && e.data.size() != kMaxMessageSize) || (last && e.data.empty())) {
        failed_ = true;
        return;
    }

    ch.assembly.insert(ch.assembly.end(), e.data.begin(), e.data.end());
    ++ch.assembly_next;
    if (last) {
        ch.delivered.push_back(std::move(ch.assembly));
        ch.assembly = {};
        ch.assembling = false;
    }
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
