#include "gorgo/game/messages.h"
#include "test.h"

#include <random>

using namespace gorgo::game;

TEST(messages_round_trip) {
    Join j{Faction::Thebes, "Leonidas"};
    auto jd = decode_join(encode(j));
    CHECK(jd && jd->faction == Faction::Thebes && jd->name == "Leonidas");

    Command c;
    c.type = Command::Type::AttackMove;
    c.units = {5, 9, 77};
    c.target = {123.45f, -3.0f};
    auto cd = decode_command(encode_command(c));
    CHECK(cd && cd->units == c.units);
    CHECK(std::fabs(cd->target.x - 123.45f) < 0.01f);

    std::vector<HeroInput> in(5);
    for (size_t i = 0; i < in.size(); ++i) in[i].seq = uint32_t(i + 1), in[i].move_y = -100, in[i].buttons = kBtnFire;
    auto id = decode_inputs(encode_inputs(in));
    CHECK(id && id->size() == kInputRepeats);
    CHECK_EQ(id->back().seq, 5u);
    CHECK_EQ(int(id->back().move_y), -100);

    Welcome w;
    w.player = 1, w.faction = Faction::Sparta, w.map = "proto0", w.kleos_goal = 150;
    auto wd = decode_welcome(encode(w));
    CHECK(wd && wd->map == "proto0" && wd->kleos_goal == 150);

    Event e;
    e.type = Event::Type::Kill, e.a = 12, e.pos = {10, 20}, e.value = 3;
    auto ed = decode_events(encode_events(std::vector<Event>{e, e}));
    CHECK(ed && ed->size() == 2 && (*ed)[1].a == 12 && (*ed)[0].value == 3);
}

TEST(messages_reject_garbage_and_never_crash) {
    std::mt19937 rng(7);
    for (int round = 0; round < 20000; ++round) {
        std::vector<uint8_t> m(rng() % 80);
        for (auto& b : m) b = uint8_t(rng());
        if (!m.empty() && round % 2) m[0] = uint8_t(1 + rng() % 4);
        (void)decode_join(m);
        (void)decode_command(m);
        (void)decode_inputs(m);
        (void)decode_welcome(m);
        (void)decode_events(m);
        (void)decode_command_reply(m);
        (void)decode_denied(m);
    }
    // truncations of a valid message are all rejected
    Command c;
    c.type = Command::Type::Move;
    c.units = {1, 2, 3};
    auto good = encode_command(c);
    for (size_t n = 0; n < good.size(); ++n) CHECK(!decode_command({good.data(), n}).has_value());
    // a faction that does not exist cannot join
    auto bad = encode(Join{Faction::Sparta, "x"});
    bad[1] = 9;
    CHECK(!decode_join(bad).has_value());
}

TEST(messages_welcome_carries_the_match_seed) {
    Welcome w;
    w.map = "proto0";
    w.seed = 0xDEADBEEF;
    auto d = decode_welcome(encode(w));
    CHECK(d && d->seed == 0xDEADBEEFu);
}

TEST(messages_command_reply_carries_the_population_cap_result) {
    auto d = decode_command_reply(encode_command_reply(CommandResult::PopulationCap));
    CHECK(d && *d == CommandResult::PopulationCap);
    std::vector<uint8_t> bad = {uint8_t(DownMessage::CommandReply), uint8_t(uint8_t(CommandResult::OnCooldown) + 1)};
    CHECK(!decode_command_reply(bad).has_value());
}

TEST(messages_hero_input_keeps_the_ability_buttons) {
    std::vector<HeroInput> in(1);
    in[0].seq = 1;
    in[0].buttons = kBtnFire | kBtnCry | kBtnVolley;
    auto back = decode_inputs(encode_inputs(in));
    CHECK(back && !back->empty());
    CHECK_EQ(int(back->back().buttons), int(kBtnFire | kBtnCry | kBtnVolley));
}

// Every button bit survives the trip to the server, one at a time and together. A mask in the decoder once ate Tab.
TEST(every_hero_button_reaches_the_server) {
    for (int bits : {1, 2, 4, 8, 16, 32, 64, 128, 255}) {
        std::vector<HeroInput> in(1);
        in[0].seq = 1;
        in[0].buttons = uint8_t(bits);
        const auto out = decode_inputs(encode_inputs(in));
        CHECK(out.has_value());
        CHECK_EQ(int((*out)[0].buttons), bits);
    }
}
