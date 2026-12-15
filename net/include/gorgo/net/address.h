// An IPv4 or IPv6 endpoint (address + port), independent of OS socket headers.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace gorgo::net {

class Address {
public:
    enum class Family : uint8_t { None, IPv4, IPv6 };

    Address() = default;
    static Address ipv4(uint8_t a, uint8_t b, uint8_t c, uint8_t d, uint16_t port);
    // `bytes` is the 16-byte address in network order.
    static Address ipv6(const std::array<uint8_t, 16>& bytes, uint16_t port);

    // Parses "1.2.3.4:5000", "[::1]:5000", or a bare address with port 0.
    static std::optional<Address> parse(std::string_view text);

    Family family() const { return family_; }
    bool valid() const { return family_ != Family::None; }
    uint16_t port() const { return port_; }
    // First 4 bytes for IPv4, all 16 for IPv6, in network order.
    const std::array<uint8_t, 16>& bytes() const { return bytes_; }

    std::string to_string() const;

    friend bool operator==(const Address&, const Address&) = default;

private:
    Family family_ = Family::None;
    uint16_t port_ = 0;
    std::array<uint8_t, 16> bytes_{};
};

struct AddressHash {
    size_t operator()(const Address& a) const;
};

}  // namespace gorgo::net
