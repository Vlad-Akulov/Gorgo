// Hosts one Argo pocket inside the game server (docs/pocket.md). The server
// owns the clock: the pocket runs at 20 Hz and is stepped every tick_hz/20 sim
// ticks with the heroes' positions. This class only knows pockets and wire
// messages, so the shared GameServer needs just a few hook lines.
#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "gorgo/game/pocket_wire.h"
#include "mission.h"

namespace gorgo::game {

class PocketHost {
public:
    static constexpr uint32_t kPocketHz = 20;

    // Opens a mission at the site (world cm). Nullopt when the arena cannot be built.
    static std::unique_ptr<PocketHost> create(uint64_t seed, int32_t site_x_cm, int32_t site_y_cm, unsigned units = 4);

    // One pocket tick. Returns true when something clients should hear about happened now.
    bool step(std::span<const pocket::Intruder> intruders);

    PocketArenaMsg arena_msg() const;
    // Builds the current state and clears the hits gathered since the last call.
    PocketStateMsg take_state_msg();
    pocket::Submit submit(const PocketOrdersMsg& m);

    const pocket::Mission& mission() const { return mission_; }
    pocket::Mission& mission() { return mission_; }
    uint32_t intruder_speed_pct() const { return mission_.pocket().intruder_speed_pct(); }

private:
    explicit PocketHost(pocket::Mission m) : mission_(std::move(m)) {}
    pocket::Mission mission_;
    std::vector<pocket::Hit> hits_;
    std::vector<pocket::Intruder> inside_;
    std::vector<uint8_t> loud_;
};

}  // namespace gorgo::game
