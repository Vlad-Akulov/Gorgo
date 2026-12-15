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
//   u8   channel
//   u16  length
//   u16  id          only on Reliable and UnreliableSequenced channels
//   ...  bytes[length]
//
// Every packet acknowledges the newest 33 packets the peer sent, so an ack is
// lost only if 33 consecutive packets in the other direction are lost.
//
// Reliable messages are acknowledged through the packets that carried them:
// when a packet is acked, every reliable message inside it is done. A message
// that has not been acked within one retransmission timeout is sent again in
// the next packet. The receiver releases reliable messages strictly in order.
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

struct ConnectionConfig {
    // Both ends must use the same list. Up to 255 channels.
    std::vector<ChannelType> channels = {ChannelType::Reliable, ChannelType::Unreliable};

    // Unsent unreliable messages beyond this count are dropped, oldest first,
    // so a stalled link cannot grow memory without bound.
    size_t max_unreliable_queue = 1024;
};

struct ConnectionStats {
    double rtt = 0.0;              // smoothed round-trip time, seconds
    double rtt_variance = 0.0;
    double packet_loss = 0.0;      // smoothed fraction of our packets never acked
    uint64_t packets_sent = 0;
    uint64_t packets_received = 0;
    uint64_t packets_acked = 0;
    uint64_t packets_rejected = 0;     // malformed, duplicate or too old
    uint64_t reliable_resends = 0;
    uint64_t unreliable_dropped = 0;   // dropped from a full send queue
};

class Connection {
public:
    // Reliable messages that can be in flight (sent but not acked) per channel.
    static constexpr size_t kReliableWindow = 1024;
    // How many sent and received packets we remember.
    static constexpr size_t kPacketHistory = 256;
    // Upper bound on reliable messages tracked per packet.
    static constexpr size_t kMaxReliablePerPacket = 64;

    explicit Connection(const ConnectionConfig& config);

    // Queues a message. Returns false if the channel does not exist, the
    // message is larger than kMaxMessageSize, or the reliable window is full.
    // A full reliable window means the peer has stopped acknowledging; the
    // caller should treat it as a fatal condition for this connection.
    bool send(size_t channel, std::span<const uint8_t> message);

    // Writes the payload body (header and as many queued messages as fit).
    void write_payload(double now, ByteWriter& w, size_t budget);

    // Reads a payload body. Returns false if it was rejected: malformed,
    // duplicate or too old. A rejected packet has no effect at all; in
    // particular it is not acked, so the peer will resend what it carried.
    bool read_payload(double now, ByteReader& r);

    // Pops the next delivered message on `channel`. Returns false if none.
    bool receive(size_t channel, std::vector<uint8_t>& out);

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

    struct ReliableSend {
        std::vector<uint8_t> data;
        double last_sent = -1.0;  // < 0: never sent
    };

    struct Channel {
        ChannelType type;

        // Reliable sender
        SequenceBuffer<ReliableSend, kReliableWindow> send_buffer;
        uint16_t next_send_id = 0;
        uint16_t oldest_unacked = 0;

        // Reliable receiver
        SequenceBuffer<std::vector<uint8_t>, kReliableWindow> receive_buffer;
        uint16_t next_receive_id = 0;

        // Unreliable sender
        std::deque<std::vector<uint8_t>> unreliable_queue;
        uint16_t next_sequenced_id = 0;

        // Unreliable sequenced receiver
        bool have_sequenced = false;
        uint16_t last_sequenced_id = 0;

        // Messages ready for the application, in delivery order.
        std::deque<std::vector<uint8_t>> delivered;
    };

    void on_packet_acked(uint16_t seq, double now);
    void on_rtt_sample(double sample);
    void on_reliable_acked(Channel& ch, uint16_t id);

    ConnectionConfig config_;
    std::vector<Channel> channels_;

    uint16_t next_packet_seq_ = 0;
    SequenceBuffer<SentPacket, kPacketHistory> sent_packets_;
    SequenceBuffer<ReceivedPacket, kPacketHistory> received_packets_;
    bool received_any_ = false;

    bool have_rtt_ = false;
    bool failed_ = false;
    ConnectionStats stats_;
};

}  // namespace gorgo::net
