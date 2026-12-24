#include "gorgo/game/predictor.h"

#include <cmath>

namespace gorgo::game {

HeroBody body_from_state(const HeroState& s) {
    HeroBody b;
    b.pos = {from_cm(s.x_cm), from_cm(s.y_cm)};
    b.z = from_cm(s.z_cm);
    b.vz = float(s.vz_cms) * 0.01f;
    b.dash_left = float(s.dash_ms) * 0.001f;
    b.bash_cd = float(s.bash_cd_cs) * 0.01f;
    b.bash_held = (s.flags & kFlagBashHeld) != 0;
    return b;
}

namespace {
// What the server makes of an input while the hero is stone (the Gorgon): no button does anything. Its slow already
// comes as speed 0.
HeroInput as_applied(HeroInput in, int speed_pct, bool stone) {
    if (stone) in.buttons = 0;
    return with_speed(in, speed_pct);
}
}  // namespace

HeroPredictor::HeroPredictor(std::shared_ptr<const GameMap> map, double tick_hz) : map_(std::move(map)), dt_(float(1.0 / tick_hz)) {}

void HeroPredictor::reset() {
    history_.clear();
    offset_ = {};
    offset_z_ = 0;
    ready_ = false;
    alive_ = true;
    stone_ = false;
    last_correction_ = max_correction_ = 0;
    // next_seq_ keeps counting: a new connection never reuses numbers the server might still hold.
}

HeroInput HeroPredictor::step(HeroInput input) {
    input.seq = next_seq_++;
    if (ready_ && alive_) hero_step_in(*map_, maze_.get(), body_, as_applied(input, speed_pct_, stone_), dt_);
    history_.push_back({input.seq, input});
    while (history_.size() > kHistory) history_.pop_front();
    return input;
}

void HeroPredictor::reconcile(const HeroState& s) {
    HeroBody server = body_from_state(s);
    server.pos = unstick_hero(*map_, maze_.get(), server.pos);
    speed_pct_ = 100 - s.slow_pct;  // inputs in flight are replayed at the slow the server reports now
    stone_ = (s.flags & kFlagWindup) != 0;  // (for a hero that bit means stone)
    const bool alive = (s.flags & kFlagDead) == 0;

    auto adopt = [&](const HeroBody& b) {
        body_ = b;
        offset_ = {};
        offset_z_ = 0;
        ready_ = true;
    };

    if (!alive || !ready_) {
        // Dead heroes do not move, and the first state we ever see is simply the truth.
        alive_ = alive;
        adopt(server);
        // The inputs stay: the first living state names one from a round trip ago, and without it we would have lost our place.
        last_correction_ = 0;
        return;
    }
    alive_ = true;

    // Which of our inputs did the server's state include?
    size_t covered = 0;
    bool found = false;
    for (size_t i = history_.size(); i-- > 0;) {
        if (uint16_t(history_[i].seq & 0xFFFF) == s.input_seq) {
            covered = i + 1;
            found = true;
            break;
        }
    }
    if (!found && !history_.empty() && s.input_seq == uint16_t((history_.front().seq - 1) & 0xFFFF)) found = true;  // just before the oldest we kept: replay all
    // A number we do not know: none of ours applied yet (the seat still carries the bot's count), or the server is
    // further behind than we remember. While we hold every input we sent, replay them all. Once some are trimmed,
    // take its word. Either way keep them: the next states name them, and clearing them here never lets us catch up.
    if (!found && history_.size() >= kHistory) {
        const float jump = distance(body_.pos, server.pos);
        last_correction_ = jump;
        max_correction_ = std::max(max_correction_, jump);
        adopt(server);
        return;
    }

    // Covered inputs stay in the history (the ring trims it): the server repeats a seq whenever it
    // had no new input to apply, and a later snapshot may name an older one than the last.
    HeroBody replay = server;
    for (size_t i = covered; i < history_.size(); ++i) hero_step_in(*map_, maze_.get(), replay, as_applied(history_[i].input, speed_pct_, stone_), dt_);

    const Vec2 dp = body_.pos - replay.pos;
    const float dz = body_.z - replay.z;
    const float err = std::sqrt(dp.x * dp.x + dp.y * dp.y + dz * dz);
    last_correction_ = err;
    max_correction_ = std::max(max_correction_, err);
    if (err > kSnapMeters) {
        body_ = replay;
        offset_ = {};
        offset_z_ = 0;
    } else if (err >= kDeadbandMeters) {
        // Move to the replayed state, but keep showing where the hero was.
        offset_ = offset_ + dp;
        offset_z_ += dz;
        body_ = replay;
    } else {
        // Agrees: keep our own state (they differ only by the snapshot's rounding). Carry over
        // the discrete parts the server tracks exactly so they cannot drift.
        body_.dash_left = replay.dash_left;
        body_.bash_cd = replay.bash_cd;
        body_.bash_held = replay.bash_held;
        body_.vz = replay.vz;
    }
}

void HeroPredictor::advance_view(double dt) {
    const float k = std::exp(-float(dt) / kSmoothingSeconds);
    offset_ = offset_ * k;
    offset_z_ *= k;
    if (length(offset_) < 0.001f) offset_ = {};
    if (std::fabs(offset_z_) < 0.001f) offset_z_ = 0;
}

PredictedHero HeroPredictor::view() const {
    PredictedHero v;
    v.pos = body_.pos + offset_;
    v.z = std::max(0.0f, body_.z + offset_z_);
    v.seq = next_seq_ - 1;
    v.correction_m = last_correction_;
    v.alive = alive_;
    v.bash_cd = body_.bash_cd;
    v.dashing = body_.dash_left > 0;
    return v;
}

}  // namespace gorgo::game
