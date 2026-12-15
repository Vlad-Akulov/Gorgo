// JSON for the Argo pocket on the Godot bridge (docs/bridge.md, "Pocket").
#pragma once

#include <optional>
#include <string>

#include "gorgo/game/json.h"
#include "gorgo/game/pocket_wire.h"

namespace gorgo::game::bridge {

std::string pocket_arena_json(const PocketArenaMsg& a);
std::string pocket_state_json(const PocketStateMsg& s);
// {"t":"pocket_orders","unit":N,"orders":[{"k":"move","x":cx,"y":cy},{"k":"attack","id":N},{"k":"overwatch"}]}
// Nullopt for anything malformed or out of range. An empty list is valid: it clears the queue.
std::optional<PocketOrdersMsg> parse_pocket_orders(const Json& j);

}  // namespace gorgo::game::bridge
