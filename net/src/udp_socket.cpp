#include "gorgo/net/udp_socket.h"

#include <cstring>

#include "platform.h"

namespace gorgo::net {

namespace {

constexpr uintptr_t kNoHandle = ~uintptr_t(0);

#ifdef _WIN32
// Winsock must be initialised once per process before any socket call.
struct WinsockInit {
    bool ok = false;
    WinsockInit() {
        WSADATA data;
        ok = WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }
    ~WinsockInit() {
        if (ok) WSACleanup();
    }
};
bool ensure_winsock() {
    static WinsockInit init;
    return init.ok;
}
int last_error() { return WSAGetLastError(); }
bool would_block(int e) { return e == WSAEWOULDBLOCK; }
// A previous send to a closed port makes the next recvfrom fail with this.
bool is_connreset(int e) { return e == WSAECONNRESET; }
void close_handle(socket_handle s) { closesocket(s); }
#else
bool ensure_winsock() { return true; }
int last_error() { return errno; }
bool would_block(int e) { return e == EAGAIN || e == EWOULDBLOCK; }
bool is_connreset(int e) { return e == ECONNREFUSED; }
void close_handle(socket_handle s) { ::close(s); }
#endif

socklen_type to_sockaddr(const Address& a, sockaddr_storage& ss) {
    std::memset(&ss, 0, sizeof ss);
    if (a.family() == Address::Family::IPv4) {
        auto* sin = reinterpret_cast<sockaddr_in*>(&ss);
        sin->sin_family = AF_INET;
        sin->sin_port = htons(a.port());
        std::memcpy(&sin->sin_addr, a.bytes().data(), 4);
        return sizeof(sockaddr_in);
    }
    auto* sin6 = reinterpret_cast<sockaddr_in6*>(&ss);
    sin6->sin6_family = AF_INET6;
    sin6->sin6_port = htons(a.port());
    std::memcpy(&sin6->sin6_addr, a.bytes().data(), 16);
    return sizeof(sockaddr_in6);
}

Address from_sockaddr(const sockaddr_storage& ss) {
    if (ss.ss_family == AF_INET) {
        const auto* sin = reinterpret_cast<const sockaddr_in*>(&ss);
        const auto* b = reinterpret_cast<const uint8_t*>(&sin->sin_addr);
        return Address::ipv4(b[0], b[1], b[2], b[3], ntohs(sin->sin_port));
    }
    if (ss.ss_family == AF_INET6) {
        const auto* sin6 = reinterpret_cast<const sockaddr_in6*>(&ss);
        std::array<uint8_t, 16> b{};
        std::memcpy(b.data(), &sin6->sin6_addr, 16);
        // Unwrap IPv4-mapped addresses (::ffff:a.b.c.d) from dual-stack sockets
        // so the same peer always has the same Address.
        static constexpr uint8_t kMapped[12] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xFF};
        if (std::memcmp(b.data(), kMapped, 12) == 0) return Address::ipv4(b[12], b[13], b[14], b[15], ntohs(sin6->sin6_port));
        return Address::ipv6(b, ntohs(sin6->sin6_port));
    }
    return {};
}

void set_error(std::string* error, const char* what) {
    if (error) *error = std::string(what) + " failed (os error " + std::to_string(last_error()) + ")";
}

}  // namespace

std::optional<UdpSocket> UdpSocket::open(const Address& bind_address, const Options& options, std::string* error) {
    if (!ensure_winsock()) {
        set_error(error, "WSAStartup");
        return std::nullopt;
    }
    if (!bind_address.valid()) {
        if (error) *error = "invalid bind address";
        return std::nullopt;
    }
    const int family = bind_address.family() == Address::Family::IPv4 ? AF_INET : AF_INET6;
    socket_handle s = ::socket(family, SOCK_DGRAM, IPPROTO_UDP);
    if (s == kInvalidSocket) {
        set_error(error, "socket");
        return std::nullopt;
    }

    UdpSocket sock;
    sock.handle_ = uintptr_t(s);

    if (family == AF_INET6) {
        int v6only = options.dual_stack ? 0 : 1;
        setsockopt(s, IPPROTO_IPV6, IPV6_V6ONLY, reinterpret_cast<const char*>(&v6only), sizeof v6only);
    }
    setsockopt(s, SOL_SOCKET, SO_SNDBUF, reinterpret_cast<const char*>(&options.send_buffer_bytes), sizeof(int));
    setsockopt(s, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const char*>(&options.receive_buffer_bytes), sizeof(int));

#ifdef _WIN32
    u_long nonblocking = 1;
    if (ioctlsocket(s, FIONBIO, &nonblocking) != 0) {
        set_error(error, "ioctlsocket(FIONBIO)");
        return std::nullopt;
    }
#else
    const int flags = fcntl(s, F_GETFL, 0);
    if (flags < 0 || fcntl(s, F_SETFL, flags | O_NONBLOCK) != 0) {
        set_error(error, "fcntl(O_NONBLOCK)");
        return std::nullopt;
    }
#endif

    sockaddr_storage ss;
    const socklen_type len = to_sockaddr(bind_address, ss);
    if (::bind(s, reinterpret_cast<const sockaddr*>(&ss), len) != 0) {
        set_error(error, "bind");
        return std::nullopt;
    }

    sockaddr_storage bound;
    socklen_type bound_len = sizeof bound;
    if (::getsockname(s, reinterpret_cast<sockaddr*>(&bound), &bound_len) != 0) {
        set_error(error, "getsockname");
        return std::nullopt;
    }
    sock.local_ = from_sockaddr(bound);
    return sock;
}

UdpSocket::UdpSocket(UdpSocket&& other) noexcept : handle_(other.handle_), local_(other.local_) {
    other.handle_ = kNoHandle;
}

UdpSocket& UdpSocket::operator=(UdpSocket&& other) noexcept {
    if (this != &other) {
        close();
        handle_ = other.handle_;
        local_ = other.local_;
        other.handle_ = kNoHandle;
    }
    return *this;
}

UdpSocket::~UdpSocket() { close(); }

void UdpSocket::close() {
    if (handle_ != kNoHandle) {
        close_handle(socket_handle(handle_));
        handle_ = kNoHandle;
    }
}

bool UdpSocket::send(const Address& to, std::span<const uint8_t> data) {
    if (handle_ == kNoHandle || !to.valid()) return false;
    sockaddr_storage ss;
    Address target = to;
    // An IPv6 socket must address IPv4 peers in their mapped form.
    if (local_.family() == Address::Family::IPv6 && to.family() == Address::Family::IPv4) {
        std::array<uint8_t, 16> mapped{};
        mapped[10] = mapped[11] = 0xFF;
        std::memcpy(mapped.data() + 12, to.bytes().data(), 4);
        target = Address::ipv6(mapped, to.port());
    }
    const socklen_type len = to_sockaddr(target, ss);
    const auto sent = ::sendto(socket_handle(handle_), reinterpret_cast<const char*>(data.data()), int(data.size()), 0,
                               reinterpret_cast<const sockaddr*>(&ss), len);
    return sent >= 0 && size_t(sent) == data.size();
}

int UdpSocket::receive(Address& from, std::span<uint8_t> buffer) {
    if (handle_ == kNoHandle) return -1;
    for (;;) {
        sockaddr_storage ss;
        socklen_type len = sizeof ss;
        const auto n = ::recvfrom(socket_handle(handle_), reinterpret_cast<char*>(buffer.data()), int(buffer.size()), 0,
                                  reinterpret_cast<sockaddr*>(&ss), &len);
        if (n >= 0) {
            from = from_sockaddr(ss);
            return int(n);
        }
        const int e = last_error();
        if (would_block(e)) return -1;
        // ICMP "port unreachable" from an earlier send surfaces here on some
        // platforms. It says nothing about this datagram, so keep reading.
        if (is_connreset(e)) continue;
#ifdef _WIN32
        if (e == WSAEMSGSIZE) continue;  // oversized datagram, already discarded
#endif
        return -1;
    }
}

}  // namespace gorgo::net
