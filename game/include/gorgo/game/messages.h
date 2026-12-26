// What the game says over the network layer, and how it is encoded.
//
// Channels (both ends use the same list):
//   0  Reliable             Join/Welcome, RTS commands and their replies, key events.
//   1  UnreliableSequenced  Hero input going up (last 3 repeated); cosmetic events going down.
//   2  UnreliableSequenced  Snapshots going down; snapshot acks going up.
//
// Decoders never trust the bytes: they return nullopt for anything malformed.
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "gorgo/game/sim.h"
#include "gorgo/net/connection.h"

namespace gorgo::game {

// Change this whenever a message or a replicated state changes shape, so that a mismatched pair is told so instead of
// misreading each other.
inline constexpr uint32_t kProtocolId = 0x474F5255;  // "GORU" (the thirty-seventh)
inline constexpr size_t kChannelReliable = 0, kChannelInput = 1, kChannelSnapshot = 2;
std::vector<net::ChannelConfig> game_channels();

enum class UpMessage : uint8_t { Join = 1, Command = 2, Input = 3, PocketOrders = 4, Lobby = 5 };
enum class DownMessage : uint8_t { Welcome = 1, CommandReply = 2, Events = 3, Denied = 4, PocketArena = 5, PocketState = 6, Seats = 7, Closing = 8 };

struct Join {
    Faction faction = Faction::Sparta;
    std::string name;  // at most 24 bytes
    // A secret this player keeps between runs. It gets them their own seat back after a crash. 0 = none.
    uint64_t key = 0;
};

// Who holds each seat, for the seat picker of someone who has not joined. A client asks with an UpMessage::Lobby.
enum class SeatState : uint8_t { Bot = 0, Player = 1, Held = 2 };  // Held: its player dropped and may come back
struct SeatInfo {
    Faction faction = Faction::None;
    SeatState state = SeatState::Bot;
    bool operator==(const SeatInfo&) const = default;
};
inline constexpr size_t kMaxSeatRows = 16;

struct Welcome {
    uint8_t player = 0;
    Faction faction = Faction::None;
    uint16_t tick_hz = 60;
    uint16_t kleos_goal = 0;
    uint16_t match_seconds = 0;
    uint32_t seed = 0;  // this match's seed: clients derive monster routes and other cosmetic world detail from it
    std::string map;  // name of maps/<name>.json
    bool maze = false;       // the Labyrinth layer is on: clients build its map from `seed` and `maze_season`
    uint32_t maze_season = 0;
    bool hades = false;      // the trial layer beside the maze is on (hades.h)
};

enum class DenyReason : uint8_t { SeatTaken = 1, BadRequest = 2, SeatHeld = 3 };

// The most hero inputs one message carries (the newest, plus repeats for loss).
inline constexpr size_t kInputRepeats = 3;
inline constexpr size_t kMaxEventsPerMessage = 40;

std::vector<uint8_t> encode(const Join& m);
std::vector<uint8_t> encode_command(const Command& c);
std::vector<uint8_t> encode_inputs(std::span<const HeroInput> newest_last);
std::vector<uint8_t> encode(const Welcome& m);
std::vector<uint8_t> encode_command_reply(CommandResult r);
std::vector<uint8_t> encode_denied(DenyReason r);
std::vector<uint8_t> encode_lobby();
std::vector<uint8_t> encode_closing();  // the host is ending the game (no body)
std::vector<uint8_t> encode_seats(std::span<const SeatInfo> seats);
std::vector<uint8_t> encode_events(std::span<const Event> events);

// First byte of any message, or nullopt if empty.
std::optional<uint8_t> message_kind(std::span<const uint8_t> m);

std::optional<Join> decode_join(std::span<const uint8_t> m);
std::optional<Command> decode_command(std::span<const uint8_t> m);
std::optional<std::vector<HeroInput>> decode_inputs(std::span<const uint8_t> m);
std::optional<Welcome> decode_welcome(std::span<const uint8_t> m);
std::optional<CommandResult> decode_command_reply(std::span<const uint8_t> m);
std::optional<DenyReason> decode_denied(std::span<const uint8_t> m);
std::optional<std::vector<SeatInfo>> decode_seats(std::span<const uint8_t> m);
std::optional<std::vector<Event>> decode_events(std::span<const uint8_t> m);

}  // namespace gorgo::game
