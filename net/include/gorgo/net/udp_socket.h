// Non-blocking UDP socket implementing Transport.
#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "gorgo/net/transport.h"

namespace gorgo::net {

class UdpSocket final : public Transport {
public:
    struct Options {
        int send_buffer_bytes = 1 << 20;
        int receive_buffer_bytes = 1 << 20;
        // For IPv6 sockets: also accept IPv4 traffic (dual stack).
        bool dual_stack = true;
    };

    // Binds to `bind_address`. Port 0 picks a free port. Returns nullopt and
    // fills `error` on failure.
    static std::optional<UdpSocket> open(const Address& bind_address, const Options& options, std::string* error = nullptr);
    static std::optional<UdpSocket> open(const Address& bind_address, std::string* error = nullptr) {
        return open(bind_address, Options{}, error);
    }

    UdpSocket(UdpSocket&& other) noexcept;
    UdpSocket& operator=(UdpSocket&& other) noexcept;
    UdpSocket(const UdpSocket&) = delete;
    UdpSocket& operator=(const UdpSocket&) = delete;
    ~UdpSocket() override;

    bool send(const Address& to, std::span<const uint8_t> data) override;
    int receive(Address& from, std::span<uint8_t> buffer) override;

    // The address actually bound, with the real port if 0 was requested.
    const Address& local_address() const { return local_; }

private:
    UdpSocket() = default;
    void close();

    uintptr_t handle_ = ~uintptr_t(0);
    Address local_;
};

}  // namespace gorgo::net
