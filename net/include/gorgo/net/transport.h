// The datagram layer underneath a connection.
//
// The protocol never talks to sockets directly. It talks to a Transport, so
// the same client and server code runs over a real UDP socket, over an
// in-memory network in tests, or through a LinkConditioner that injects lag,
// jitter, loss, duplication and reordering.
#pragma once

#include <cstdint>
#include <deque>
#include <memory>
#include <span>
#include <unordered_map>
#include <vector>

#include "gorgo/net/address.h"
#include "gorgo/net/hash.h"

namespace gorgo::net {

class Transport {
public:
    virtual ~Transport() = default;

    // Fire-and-forget. Returns false only on a local error (for example, the
    // OS send buffer is full). Delivery is never guaranteed.
    virtual bool send(const Address& to, std::span<const uint8_t> data) = 0;

    // Copies the next waiting datagram into `buffer`. Returns its length, or
    // -1 if nothing is waiting. Datagrams larger than the buffer are dropped.
    virtual int receive(Address& from, std::span<uint8_t> buffer) = 0;

    // Called once per update with the current time, for transports that need
    // to release delayed packets.
    virtual void update(double /*now*/) {}
};

// A loss-free network that lives in memory. Each MemoryTransport registers an
// address; sends to an unregistered address are silently dropped, like UDP.
class MemoryNetwork {
public:
    struct Datagram {
        Address from;
        std::vector<uint8_t> data;
    };

    void deliver(const Address& from, const Address& to, std::span<const uint8_t> data);
    std::deque<Datagram>* inbox(const Address& addr);
    void attach(const Address& addr);
    void detach(const Address& addr);

private:
    std::unordered_map<Address, std::deque<Datagram>, AddressHash> inboxes_;
};

class MemoryTransport final : public Transport {
public:
    MemoryTransport(MemoryNetwork& network, const Address& self);
    ~MemoryTransport() override;
    MemoryTransport(const MemoryTransport&) = delete;
    MemoryTransport& operator=(const MemoryTransport&) = delete;

    bool send(const Address& to, std::span<const uint8_t> data) override;
    int receive(Address& from, std::span<uint8_t> buffer) override;
    const Address& address() const { return self_; }

private:
    MemoryNetwork& network_;
    Address self_;
};

// Wraps another transport and makes its outgoing traffic worse, in a
// reproducible way (seeded). Incoming traffic passes through unchanged, so put
// a conditioner on both ends to degrade both directions.
//
// Delayed packets are released from update(), so even with zero latency a
// packet leaves on the owner's next update. In tests that is one tick of
// extra delay per direction.
class LinkConditioner final : public Transport {
public:
    struct Settings {
        double latency = 0.0;          // one-way delay, seconds
        double jitter = 0.0;           // +/- uniform extra delay, seconds; causes reordering
        double loss = 0.0;             // probability [0, 1] a packet is dropped
        double duplicate = 0.0;        // probability [0, 1] a packet is sent twice
    };

    LinkConditioner(Transport& inner, Settings settings, uint64_t seed);

    void set_settings(const Settings& s) { settings_ = s; }
    const Settings& settings() const { return settings_; }

    bool send(const Address& to, std::span<const uint8_t> data) override;
    int receive(Address& from, std::span<uint8_t> buffer) override;
    void update(double now) override;

    uint64_t sent() const { return sent_; }
    uint64_t dropped() const { return dropped_; }
    uint64_t duplicated() const { return duplicated_; }

private:
    struct Pending {
        double release_time;
        uint64_t order;  // tie-breaker so equal times keep send order
        Address to;
        std::vector<uint8_t> data;
    };
    void enqueue(const Address& to, std::span<const uint8_t> data);

    Transport& inner_;
    Settings settings_;
    Rng rng_;
    double now_ = 0.0;
    uint64_t order_ = 0;
    std::vector<Pending> pending_;  // kept as a min-heap on release_time
    uint64_t sent_ = 0, dropped_ = 0, duplicated_ = 0;
};

}  // namespace gorgo::net
