#include "gorgo/net/address.h"

#include <charconv>
#include <cstring>

#include "platform.h"

namespace gorgo::net {

Address Address::ipv4(uint8_t a, uint8_t b, uint8_t c, uint8_t d, uint16_t port) {
    Address r;
    r.family_ = Family::IPv4;
    r.port_ = port;
    r.bytes_[0] = a;
    r.bytes_[1] = b;
    r.bytes_[2] = c;
    r.bytes_[3] = d;
    return r;
}

Address Address::ipv6(const std::array<uint8_t, 16>& bytes, uint16_t port) {
    Address r;
    r.family_ = Family::IPv6;
    r.port_ = port;
    r.bytes_ = bytes;
    return r;
}

std::optional<Address> Address::parse(std::string_view text) {
    std::string host;
    uint16_t port = 0;
    bool is_v6 = false;

    auto parse_port = [](std::string_view s, uint16_t& out) {
        if (s.empty()) return false;
        auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), out);
        return ec == std::errc() && ptr == s.data() + s.size();
    };

    if (!text.empty() && text.front() == '[') {
        const size_t close = text.find(']');
        if (close == std::string_view::npos) return std::nullopt;
        host = std::string(text.substr(1, close - 1));
        is_v6 = true;
        std::string_view rest = text.substr(close + 1);
        if (!rest.empty()) {
            if (rest.front() != ':' || !parse_port(rest.substr(1), port)) return std::nullopt;
        }
    } else {
        const size_t first = text.find(':');
        const size_t last = text.rfind(':');
        if (first != std::string_view::npos && first != last) {
            host = std::string(text);  // bare IPv6, no port
            is_v6 = true;
        } else if (first != std::string_view::npos) {
            host = std::string(text.substr(0, first));
            if (!parse_port(text.substr(first + 1), port)) return std::nullopt;
        } else {
            host = std::string(text);
        }
    }

    if (is_v6) {
        std::array<uint8_t, 16> b{};
        if (inet_pton(AF_INET6, host.c_str(), b.data()) != 1) return std::nullopt;
        return ipv6(b, port);
    }
    uint8_t b[4];
    if (inet_pton(AF_INET, host.c_str(), b) != 1) return std::nullopt;
    return ipv4(b[0], b[1], b[2], b[3], port);
}

std::string Address::to_string() const {
    char buf[INET6_ADDRSTRLEN] = {};
    switch (family_) {
        case Family::IPv4:
            inet_ntop(AF_INET, bytes_.data(), buf, sizeof buf);
            return std::string(buf) + ":" + std::to_string(port_);
        case Family::IPv6:
            inet_ntop(AF_INET6, bytes_.data(), buf, sizeof buf);
            return "[" + std::string(buf) + "]:" + std::to_string(port_);
        case Family::None:
            break;
    }
    return "none";
}

size_t AddressHash::operator()(const Address& a) const {
    // FNV-1a over family, port and address bytes.
    uint64_t h = 1469598103934665603ull;
    auto mix = [&h](uint8_t v) {
        h ^= v;
        h *= 1099511628211ull;
    };
    mix(uint8_t(a.family()));
    mix(uint8_t(a.port()));
    mix(uint8_t(a.port() >> 8));
    for (uint8_t b : a.bytes()) mix(b);
    return size_t(h);
}

}  // namespace gorgo::net
