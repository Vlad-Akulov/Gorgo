#include "gorgo/game/messages.h"

#include <algorithm>
#include <cmath>

#include "gorgo/net/byte_stream.h"

namespace gorgo::game {

using net::ByteReader;
using net::ByteWriter;

namespace {

constexpr size_t kMaxName = 24;
constexpr size_t kBuf = net::kMaxMessageSize;

struct Out {
    std::array<uint8_t, kBuf> buf{};
    ByteWriter w{buf};
    std::vector<uint8_t> done() const { return {buf.begin(), buf.begin() + long(w.size())}; }
};

void put_string(ByteWriter& w, const std::string& s, size_t max) {
    const size_t n = std::min(s.size(), max);
    w.u8(uint8_t(n));
    w.bytes({reinterpret_cast<const uint8_t*>(s.data()), n});
}

std::optional<std::string> get_string(ByteReader& r, size_t max) {
    const size_t n = r.u8();
    if (n > max) return std::nullopt;
    auto b = r.bytes(n);
    if (!r.ok()) return std::nullopt;
    return std::string(reinterpret_cast<const char*>(b.data()), b.size());
}

int32_t clamp_cm(float meters) {
    if (!std::isfinite(meters)) return 0;
    return to_cm(std::clamp(meters, -20000.0f, 20000.0f));
}

}  // namespace

std::vector<net::ChannelConfig> game_channels() {
    net::ChannelConfig snapshots(net::ChannelType::UnreliableSequenced, 3.0);
    snapshots.latest_only = true;  // only the newest picture of the world is worth sending
    return {net::ChannelConfig(net::ChannelType::Reliable, 2.0), net::ChannelConfig(net::ChannelType::UnreliableSequenced, 1.0), snapshots};
}

std::optional<uint8_t> message_kind(std::span<const uint8_t> m) {
    if (m.empty()) return std::nullopt;
    return m[0];
}

std::vector<uint8_t> encode(const Join& m) {
    Out o;
    o.w.u8(uint8_t(UpMessage::Join));
    o.w.u8(uint8_t(m.faction));
    put_string(o.w, m.name, kMaxName);
    o.w.u64(m.key);
    return o.done();
}

std::optional<Join> decode_join(std::span<const uint8_t> m) {
    ByteReader r(m);
    if (r.u8() != uint8_t(UpMessage::Join)) return std::nullopt;
    Join j;
    const uint8_t f = r.u8();
    if (f != uint8_t(Faction::Sparta) && f != uint8_t(Faction::Thebes) && f != uint8_t(Faction::Argo) && f != uint8_t(Faction::Gods) && f != uint8_t(Faction::Merchants) && f != uint8_t(Faction::Spectator) && f != uint8_t(Faction::Athens)) return std::nullopt;
    j.faction = Faction(f);
    auto name = get_string(r, kMaxName);
    j.key = r.u64();
    if (!name || !r.ok() || !r.at_end()) return std::nullopt;
    j.name = *name;
    return j;
}

std::vector<uint8_t> encode_command(const Command& c) {
    Out o;
    o.w.u8(uint8_t(UpMessage::Command));
    o.w.u8(uint8_t(c.type));
    o.w.u8(uint8_t(c.kind));
    o.w.u32(c.building);
    o.w.u32(uint32_t(clamp_cm(c.target.x)));
    o.w.u32(uint32_t(clamp_cm(c.target.y)));
    const size_t n = std::min<size_t>(c.units.size(), 64);
    o.w.u8(uint8_t(n));
    for (size_t i = 0; i < n; ++i) o.w.u32(c.units[i]);
    return o.done();
}

std::optional<Command> decode_command(std::span<const uint8_t> m) {
    ByteReader r(m);
    if (r.u8() != uint8_t(UpMessage::Command)) return std::nullopt;
    Command c;
    const uint8_t type = r.u8(), kind = r.u8();
    if (type < 1 || type > 16) return std::nullopt;
    c.type = Command::Type(type);
    c.kind = UnitKind(kind);
    c.building = r.u32();
    c.target.x = from_cm(int32_t(r.u32()));
    c.target.y = from_cm(int32_t(r.u32()));
    const size_t n = r.u8();
    if (n > 64 || r.remaining() != n * 4) return std::nullopt;
    for (size_t i = 0; i < n; ++i) c.units.push_back(r.u32());
    if (!r.at_end()) return std::nullopt;
    return c;
}

std::vector<uint8_t> encode_inputs(std::span<const HeroInput> in) {
    Out o;
    o.w.u8(uint8_t(UpMessage::Input));
    const size_t n = std::min(in.size(), kInputRepeats);
    o.w.u8(uint8_t(n));
    for (const HeroInput& i : in.last(n)) {
        o.w.u32(i.seq);
        o.w.u8(uint8_t(i.move_x));
        o.w.u8(uint8_t(i.move_y));
        o.w.u16(i.yaw);
        o.w.u16(uint16_t(i.pitch));
        o.w.u8(i.buttons);
    }
    return o.done();
}

std::optional<std::vector<HeroInput>> decode_inputs(std::span<const uint8_t> m) {
    ByteReader r(m);
    if (r.u8() != uint8_t(UpMessage::Input)) return std::nullopt;
    const size_t n = r.u8();
    if (n == 0 || n > kInputRepeats || r.remaining() != n * 11) return std::nullopt;
    std::vector<HeroInput> out(n);
    for (HeroInput& i : out) {
        i.seq = r.u32();
        i.move_x = int8_t(r.u8());
        i.move_y = int8_t(r.u8());
        i.yaw = r.u16();
        i.pitch = int16_t(r.u16());
        i.buttons = r.u8();  // all eight bits are keys: a mask here has silently dropped a new one before (Tab)
    }
    return out;
}

std::vector<uint8_t> encode(const Welcome& m) {
    Out o;
    o.w.u8(uint8_t(DownMessage::Welcome));
    o.w.u8(m.player);
    o.w.u8(uint8_t(m.faction));
    o.w.u16(m.tick_hz);
    o.w.u16(m.kleos_goal);
    o.w.u16(m.match_seconds);
    o.w.u32(m.seed);
    put_string(o.w, m.map, 64);
    o.w.u8(m.maze ? (m.hades ? 2 : 1) : 0);
    o.w.u32(m.maze_season);
    return o.done();
}

std::optional<Welcome> decode_welcome(std::span<const uint8_t> m) {
    ByteReader r(m);
    if (r.u8() != uint8_t(DownMessage::Welcome)) return std::nullopt;
    Welcome w;
    w.player = r.u8();
    w.faction = Faction(r.u8());
    w.tick_hz = r.u16();
    w.kleos_goal = r.u16();
    w.match_seconds = r.u16();
    w.seed = r.u32();
    auto map = get_string(r, 64);
    const uint8_t maze = r.u8();
    w.maze_season = r.u32();
    if (!map || maze > 2 || !r.at_end()) return std::nullopt;
    w.map = *map;
    w.maze = maze >= 1;
    w.hades = maze == 2;
    return w;
}

std::vector<uint8_t> encode_command_reply(CommandResult res) {
    return {uint8_t(DownMessage::CommandReply), uint8_t(res)};
}

std::optional<CommandResult> decode_command_reply(std::span<const uint8_t> m) {
    if (m.size() != 2 || m[0] != uint8_t(DownMessage::CommandReply) || m[1] > uint8_t(CommandResult::OnCooldown)) return std::nullopt;
    return CommandResult(m[1]);
}

std::vector<uint8_t> encode_denied(DenyReason r) { return {uint8_t(DownMessage::Denied), uint8_t(r)}; }

std::vector<uint8_t> encode_closing() { return {uint8_t(DownMessage::Closing)}; }

std::optional<DenyReason> decode_denied(std::span<const uint8_t> m) {
    if (m.size() != 2 || m[0] != uint8_t(DownMessage::Denied) || m[1] < 1 || m[1] > 3) return std::nullopt;
    return DenyReason(m[1]);
}

std::vector<uint8_t> encode_lobby() { return {uint8_t(UpMessage::Lobby)}; }

std::vector<uint8_t> encode_seats(std::span<const SeatInfo> seats) {
    std::vector<uint8_t> m{uint8_t(DownMessage::Seats), uint8_t(std::min(seats.size(), kMaxSeatRows))};
    for (size_t i = 0; i < m[1]; ++i) {
        m.push_back(uint8_t(seats[i].faction));
        m.push_back(uint8_t(seats[i].state));
    }
    return m;
}

std::optional<std::vector<SeatInfo>> decode_seats(std::span<const uint8_t> m) {
    if (m.size() < 2 || m[0] != uint8_t(DownMessage::Seats) || m[1] > kMaxSeatRows || m.size() != 2 + 2 * size_t(m[1])) return std::nullopt;
    std::vector<SeatInfo> out;
    for (size_t i = 0; i < m[1]; ++i) {
        const uint8_t f = m[2 + 2 * i], s = m[3 + 2 * i];
        if (f > uint8_t(Faction::Athens) || s > uint8_t(SeatState::Held)) return std::nullopt;
        out.push_back({Faction(f), SeatState(s)});
    }
    return out;
}

std::vector<uint8_t> encode_events(std::span<const Event> events) {
    Out o;
    o.w.u8(uint8_t(DownMessage::Events));
    const size_t n = std::min(events.size(), kMaxEventsPerMessage);
    o.w.u8(uint8_t(n));
    for (size_t i = 0; i < n; ++i) {
        const Event& e = events[i];
        o.w.u8(uint8_t(e.type));
        o.w.u32(e.a);
        o.w.u8(uint8_t(e.b));
        o.w.u32(uint32_t(clamp_cm(e.pos.x)));
        o.w.u32(uint32_t(clamp_cm(e.pos.y)));
        // direction as an angle: 16 bits is a hundredth of a degree
        const float ang = std::atan2(e.dir.y, e.dir.x);
        o.w.u16(uint16_t(int(std::lround((ang + 3.14159265f) * (65535.0f / 6.2831853f)))));
        o.w.u32(uint32_t(e.value));
    }
    return o.done();
}

std::optional<std::vector<Event>> decode_events(std::span<const uint8_t> m) {
    ByteReader r(m);
    if (r.u8() != uint8_t(DownMessage::Events)) return std::nullopt;
    const size_t n = r.u8();
    constexpr size_t kEventSize = 1 + 4 + 1 + 4 + 4 + 2 + 4;
    if (n > kMaxEventsPerMessage || r.remaining() != n * kEventSize) return std::nullopt;
    std::vector<Event> out(n);
    for (Event& e : out) {
        const uint8_t t = r.u8();
        if (t > uint8_t(Event::Type::SceneryFound)) return std::nullopt;  // (the last kind there is)
        e.type = Event::Type(t);
        e.a = r.u32();
        e.b = r.u8();
        e.pos.x = from_cm(int32_t(r.u32()));
        e.pos.y = from_cm(int32_t(r.u32()));
        const float ang = float(r.u16()) * (6.2831853f / 65535.0f) - 3.14159265f;
        e.dir = {std::cos(ang), std::sin(ang)};
        e.value = int(int32_t(r.u32()));
    }
    return out;
}

}  // namespace gorgo::game
