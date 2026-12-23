// A freshly generated surface map for one match (docs/features/fresh-maps.md). Server and bridge run this from the match
// seed, so both hold the same ground without sending it. Integer arithmetic decides everything, on every platform.
#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "gorgo/game/map.h"

namespace gorgo::game {

// The map name a server announces when each match gets its own map.
inline constexpr const char* kFreshMapName = "fresh";

// The map as a document in the format of maps/proto0.json, with one addition: "props", the solid things standing on it
// as [model, x_cm, y_cm, yaw_degrees, scale_percent]. The client draws exactly these.
std::string generate_map_json(uint32_t seed);

// The same map, ready to play: parsed, with its solid things added.
std::optional<GameMap> generate_map(uint32_t seed);

// The map in a document made by generate_map_json.
std::optional<GameMap> parse_generated_map(const std::string& document, std::string* error = nullptr);

// Writes the match's map to <maps_dir>/generated/ for the client to load, removes earlier ones, and returns the name to
// give it ("generated/fresh-<seed>"), or an empty string if it cannot be written.
std::string write_generated_map(const std::string& maps_dir, uint32_t seed);

// Radius in metres, at scale 1, of the solid part of a model the generator places (0 if it places none).
// The same numbers as PropPlacer.SOLID in the client.
float solid_model_radius(const std::string& model);

}  // namespace gorgo::game
