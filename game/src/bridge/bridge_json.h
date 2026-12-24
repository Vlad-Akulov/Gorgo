// JSON text for the Godot front end: encoding of the world and events, and
// parsing of what Godot sends. Protocol: docs/bridge.md.
#pragma once

#include "rooms.h"
#include <optional>
#include <string>
#include <vector>

#include "gorgo/game/game_client.h"
#include "gorgo/game/json.h"

namespace gorgo::game::bridge {

// `local`, when given, is the client's prediction of its own hero: sent as a "local" object.
std::string world_json(const WorldView& w, const std::optional<PredictedHero>& local = std::nullopt);
std::string welcome_json(const Welcome& w);
// The Labyrinth layer for the Godot client: the season's passage bits (hex, row-major, N=1 E=2 S=4 W=8), the chamber,
// the entrance cells (gate N, gate S, then open shafts) and the portals as [surface x, surface y, inside x, inside y] in world metres (inside is already shifted by kMazeWorldX).
// Empty when the server has no maze.
// `links`: the hallways open now; null for the ones the match started with.
std::string maze_json(const Welcome& w, const GameMap& surface, const labyrinth::rooms::Links* links = nullptr,
                      uint8_t build = 0);
std::string events_json(const std::vector<Event>& events);
std::string cmd_result_json(CommandResult r);
// Bump with any change to the JSON below that Godot must follow (client/scripts/net.gd has the same number).
inline constexpr int kBridgeVersion = 27;
std::string seats_json(const std::vector<SeatInfo>& seats);
std::string status_json(bool connected, std::optional<DenyReason> denied, LinkProblem problem = LinkProblem::None);

const char* event_name(Event::Type t);
const char* result_name(CommandResult r);

// Both return nullopt for anything malformed or out of range.
std::optional<HeroInput> parse_input(const Json& j);
std::optional<Command> parse_command(const Json& j);

}  // namespace gorgo::game::bridge
