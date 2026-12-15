// JSON text for the Godot front end: encoding of the world and events, and
// parsing of what Godot sends. Protocol: docs/bridge.md.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "gorgo/game/game_client.h"
#include "gorgo/game/json.h"

namespace gorgo::game::bridge {

// `local`, when given, is the client's prediction of its own hero: sent as a "local" object.
std::string world_json(const WorldView& w, const std::optional<PredictedHero>& local = std::nullopt);
std::string welcome_json(const Welcome& w);
std::string events_json(const std::vector<Event>& events);
std::string cmd_result_json(CommandResult r);
std::string status_json(bool connected, std::optional<DenyReason> denied);

const char* event_name(Event::Type t);
const char* result_name(CommandResult r);

// Both return nullopt for anything malformed or out of range.
std::optional<HeroInput> parse_input(const Json& j);
std::optional<Command> parse_command(const Json& j);

}  // namespace gorgo::game::bridge
