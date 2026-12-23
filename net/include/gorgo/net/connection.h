// One end of an established connection: packet acks, RTT, and message channels.
//
// A Connection knows nothing about addresses, handshakes or sockets. Client
// and Server own one per peer, hand it incoming payload bodies, and ask it to
// fill outgoing ones. That keeps the reliability logic testable on its own.
//
// Payload body layout (after the envelope and session id):
//
//   u8   flags       bit 0: the ack fields are valid (we have received something)
//   u16  sequence    this packet's sequence number
//   u16  ack         newest sequence received from the peer
//   u32  ack_bits    bit i set => (ack - 1 - i) was also received
//   then zero or more messages until the end of the packet:
//   u8   channel     bits 0-6: channel index; bit 7: this is a fragment
//   u16  length
//   u16  id          only on Reliable and UnreliableSequenced channels
//   u8   frag_index  only on fragments
//   u8   frag_last   only on fragments: index of the final fragment
//   ...  bytes[length]
//
// Every packet acknowledges the newest 33 packets the peer sent, so an ack is
// lost only if 33 consecutive packets in the other direction are lost.
//
// Reliable messages are acknowledged through the packets that carried them:
// when a packet is acked, every reliable message inside it is done. A message
// that has not been acked within one retransmission timeout is sent again in
// the next packet. The receiver releases reliable messages strictly in order.
//
// A reliable message larger than kMaxMessageSize is split into fragments of
// kMaxMessageSize bytes. Each fragment is an ordinary reliable message with
// its own id, so loss and resending need no extra logic. Because delivery is
// in order, the fragments of one message always come out back to back, and
// the receiver joins them before handing the message to the application.
//
// Which channel goes first in a packet is decided by a priority accumulator:
// every packet, each channel with something to send adds its priority to its
// score; channels are packed highest score first, and a channel that got
// space resets to zero. A busy channel therefore cannot starve another one.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <span>
#include <vector>

#include "gorgo/net/byte_stream.h"
#include "gorgo/net/protocol.h"
#include "gorgo/net/sequence.h"

namespace gorgo::net {

enum class ChannelType : uint8_t {
    // Every message arrives, exactly once, in the order sent.
    // For orders, chat, turn actions, purchases: anything that must not be lost.
    Reliable,
    // Each message is sent once. It may be lost, duplicated packets are
    // filtered, and messages may arrive out of order.
    Unreliable,
    // Like Unreliable, but a message older than one already delivered on the
    // same channel is discarded. For inputs and state where only the newest matters.
    UnreliableSequenced,
};

struct ChannelConfig {
    ChannelType type = ChannelType::Reliable;
    // Relative share of packet space when several channels have data waiting.
    // A channel with priority 3 gets packed first about three times as often
    // as one with priority 1. Must be greater than zero.
    double priority = 1.0;
    // Unreliable channels only: a new message replaces one still waiting to go. For state that the next message
    // supersedes: queued, it would be sent ever later once messages are made faster than packets leave.
    bool latest_only = false;

    ChannelConfig() = default;
    ChannelConfig(ChannelType t, double p = 1.0) : type(t), priority(p) {}  // implicit on purpose
};

// Largest single reliable message, after fragmentation.
inline constexpr size_t kMaxFragments = 256;
inline constexpr size_t kMaxReliableMessageSize = kMaxFragments * kMaxMessageSize;

// Channels are numbered 0..126; the top bit of the channel byte marks fragments.
inline constexpr size_t kMaxChannels = 127;

struct ConnectionConfig {
    // Both ends must use the same list. 1 to kMaxChannels channels.
    std::vector<ChannelConfig> channels = {ChannelType::Reliable, ChannelType::Unreliable};

    // Unsent unreliable messages beyond this count are dropped, oldest first,
    // so a stalled link cannot grow memory without bound.
    size_t max_unreliable_queue = 1024;

    // Upper limit on bytes sent per second, packet overhead included.
    // 0 means no limit. Acks always go out, even when the budget is spent.
    double max_bytes_per_second = 0.0;

    // Throws std::invalid_argument if the config cannot work. Called by the
    // Connection constructor, so a bad config fails at startup, not mid-game.
    void validate() const;
};

struct ConnectionStats {
    double rtt = 0.0;              // smoothed round-trip time, seconds
    double rtt_variance = 0.0;
    double packet_loss = 0.0;      // smoothed fraction of our packets never acked
    uint64_t packets_sent = 0;
    uint64_t packets_received = 0;
    uint64_t packets_acked = 0;
    uint64_t packets_rejected = 0;     // malformed, duplicate or too old
    uint64_t bytes_sent = 0;           // whole packets, envelope included
    uint64_t bytes_received = 0;       // accepted packets only, envelope included
    uint64_t reliable_resends = 0;
    uint64_t unreliable_dropped = 0;   // dropped from a full send queue
};

class Connection {
public:
    // Reliable messages (fragments count one each) that can be in flight per channel.
    static constexpr size_t kReliableWindow = 1024;
    // How many sent and received packets we remember.
    static constexpr size_t kPacketHistory = 256;
    // Upper bound on reliable messages tracked per packet.
    static constexpr size_t kMaxReliablePerPacket = 64;
    // Bytes in front of a payload body: checksum, type and session id.
    // Counted against the bandwidth limit along with the body.
    static constexpr size_t kEnvelopeSize = 4 + 1 + 8;

    explicit Connection(const ConnectionConfig& config);

    // Queues a message. Returns false if the channel does not exist, the
    // message is too large (kMaxMessageSize on unreliable channels,
    // kMaxReliableMessageSize on reliable ones), or the reliable window has no
    // room. A full reliable window means the peer has stopped acknowledging;
    // the caller should treat it as fatal for this connection.
    bool send(size_t channel, std::span<const uint8_t> message);

    // Writes the payload body: the header, then as many queued messages as
    // fit in `budget` bytes and in the bandwidth limit.
    void write_payload(double now, ByteWriter& w, size_t budget);

    // Reads a payload body. Returns false if it was rejected: malformed,
    // duplicate or too old. A rejected packet has no effect at all; in
    // particular it is not acked, so the peer will resend what it carried.
    bool read_payload(double now, ByteReader& r);

    // Pops the next delivered message on `channel`. Returns false if none.
    bool receive(size_t channel, std::vector<uint8_t>& out);

    // Changes the bandwidth limit. 0 removes it.
    void set_max_bytes_per_second(double bytes_per_second);

    // Set when the peer broke the protocol in a way we cannot recover from.
    bool failed() const { return failed_; }

    // Current retransmission timeout for reliable messages, seconds.
    double resend_timeout() const;

    const ConnectionStats& stats() const { return stats_; }
    size_t channel_count() const { return channels_.size(); }

private:
    struct MessageRef {
        uint8_t channel;
        uint16_t id;
    };
    struct SentPacket {
        double time = 0.0;
        bool acked = false;
        uint8_t num_refs = 0;
        std::array<MessageRef, kMaxReliablePerPacket> refs{};
    };
    struct ReceivedPacket {};

    struct ReliableEntry {
        std::vector<uint8_t> data;
        double last_sent = -1.0;  // sender only; < 0: never sent
        bool fragment = false;
        uint8_t frag_index = 0;
        uint8_t frag_last = 0;
    };

    struct Channel {
        ChannelConfig config;
        double accumulator = 0.0;

        // Reliable sender
        SequenceBuffer<ReliableEntry, kReliableWindow> send_buffer;
        uint16_t next_send_id = 0;
        uint16_t oldest_unacked = 0;

        // Reliable receiver
        SequenceBuffer<ReliableEntry, kReliableWindow> receive_buffer;
        uint16_t next_receive_id = 0;
        std::vector<uint8_t> assembly;  // fragments joined so far
        bool assembling = false;
        uint8_t assembly_next = 0;
        uint8_t assembly_last = 0;

        // Unreliable sender
        std::deque<std::vector<uint8_t>> unreliable_queue;
        uint16_t next_sequenced_id = 0;

        // Unreliable sequenced receiver
        bool have_sequenced = false;
        uint16_t last_sequenced_id = 0;

        // Messages ready for the application, in delivery order.
        std::deque<std::vector<uint8_t>> delivered;

        bool has_pending() const;
    };

    // Writes as much of channel c as fits. Returns the number of messages written.
    size_t pack_channel(size_t c, double now, double rto, ByteWriter& w, size_t& remaining, SentPacket& sp);
    void deliver_reliable(Channel& ch, ReliableEntry& e);
    void on_packet_acked(uint16_t seq, double now);
    void on_rtt_sample(double sample);
    void on_reliable_acked(Channel& ch, uint16_t id);

    ConnectionConfig config_;
    std::vector<Channel> channels_;

    uint16_t next_packet_seq_ = 0;
    SequenceBuffer<SentPacket, kPacketHistory> sent_packets_;
    SequenceBuffer<ReceivedPacket, kPacketHistory> received_packets_;
    bool received_any_ = false;

    // Bandwidth token bucket, in bytes. May go negative: a packet's fixed
    // overhead is always paid, and the debt delays the next messages.
    double tokens_ = 0.0;
    double last_refill_ = 0.0;
    bool refilled_once_ = false;

    bool have_rtt_ = false;
    bool failed_ = false;
    ConnectionStats stats_;
};

}  // namespace gorgo::net
