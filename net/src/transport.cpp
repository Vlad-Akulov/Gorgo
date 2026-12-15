#include "gorgo/net/transport.h"

#include <algorithm>
#include <cstring>

namespace gorgo::net {

// ---- MemoryNetwork ---------------------------------------------------------

void MemoryNetwork::deliver(const Address& from, const Address& to, std::span<const uint8_t> data) {
    auto it = inboxes_.find(to);
    if (it == inboxes_.end()) return;
    it->second.push_back(Datagram{from, std::vector<uint8_t>(data.begin(), data.end())});
}

std::deque<MemoryNetwork::Datagram>* MemoryNetwork::inbox(const Address& addr) {
    auto it = inboxes_.find(addr);
    return it == inboxes_.end() ? nullptr : &it->second;
}

void MemoryNetwork::attach(const Address& addr) { inboxes_[addr]; }
void MemoryNetwork::detach(const Address& addr) { inboxes_.erase(addr); }

// ---- MemoryTransport -------------------------------------------------------

MemoryTransport::MemoryTransport(MemoryNetwork& network, const Address& self) : network_(network), self_(self) {
    network_.attach(self_);
}

MemoryTransport::~MemoryTransport() { network_.detach(self_); }

bool MemoryTransport::send(const Address& to, std::span<const uint8_t> data) {
    network_.deliver(self_, to, data);
    return true;
}

int MemoryTransport::receive(Address& from, std::span<uint8_t> buffer) {
    auto* q = network_.inbox(self_);
    while (q && !q->empty()) {
        MemoryNetwork::Datagram d = std::move(q->front());
        q->pop_front();
        if (d.data.size() > buffer.size()) continue;  // truncated datagrams are dropped, like a real socket
        if (!d.data.empty()) std::memcpy(buffer.data(), d.data.data(), d.data.size());
        from = d.from;
        return int(d.data.size());
    }
    return -1;
}

// ---- LinkConditioner -------------------------------------------------------

namespace {
// Min-heap ordering: earliest release time first, then send order.
bool later(const auto& a, const auto& b) {
    if (a.release_time != b.release_time) return a.release_time > b.release_time;
    return a.order > b.order;
}
}  // namespace

LinkConditioner::LinkConditioner(Transport& inner, Settings settings, uint64_t seed)
    : inner_(inner), settings_(settings), rng_(seed) {}

void LinkConditioner::enqueue(const Address& to, std::span<const uint8_t> data) {
    double delay = settings_.latency;
    if (settings_.jitter > 0) delay += (rng_.uniform() * 2.0 - 1.0) * settings_.jitter;
    if (delay < 0) delay = 0;
    pending_.push_back(Pending{now_ + delay, order_++, to, std::vector<uint8_t>(data.begin(), data.end())});
    std::push_heap(pending_.begin(), pending_.end(), [](const Pending& a, const Pending& b) { return later(a, b); });
}

bool LinkConditioner::send(const Address& to, std::span<const uint8_t> data) {
    ++sent_;
    if (rng_.uniform() < settings_.loss) {
        ++dropped_;
        return true;
    }
    enqueue(to, data);
    if (rng_.uniform() < settings_.duplicate) {
        ++duplicated_;
        enqueue(to, data);
    }
    return true;
}

int LinkConditioner::receive(Address& from, std::span<uint8_t> buffer) { return inner_.receive(from, buffer); }

void LinkConditioner::update(double now) {
    now_ = now;
    auto cmp = [](const Pending& a, const Pending& b) { return later(a, b); };
    while (!pending_.empty() && pending_.front().release_time <= now) {
        std::pop_heap(pending_.begin(), pending_.end(), cmp);
        Pending p = std::move(pending_.back());
        pending_.pop_back();
        inner_.send(p.to, p.data);
    }
    inner_.update(now);
}

}  // namespace gorgo::net
