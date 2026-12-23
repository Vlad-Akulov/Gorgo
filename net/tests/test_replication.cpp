// Replication: snapshots, deltas, interest, removals, budgets, hostile input.
#include <array>
#include <map>
#include <set>
#include <vector>

#include "gorgo/net/replication.h"
#include "sim.h"
#include "test.h"

using namespace gorgo::net;
using gorgo::test::Sim;

namespace {

constexpr uint8_t kSmall = 1;   // 16 bytes
constexpr uint8_t kLarge = 2;   // 40 bytes
constexpr uint8_t kUrgent = 3;  // 8 bytes, high priority

Schema make_schema() {
    Schema s;
    CHECK(s.add(kSmall, 16));
    CHECK(s.add(kLarge, 40));
    CHECK(s.add(kUrgent, 8, 4.0));
    return s;
}

std::vector<uint8_t> random_bytes(size_t n, Rng& rng) {
    std::vector<uint8_t> v(n);
    for (auto& b : v) b = uint8_t(rng.next());
    return v;
}

// Wire everything for one client by hand: no transport, so tests control
// exactly which snapshots and acks get through.
struct Pair {
    const Schema& schema;
    ReplicationWriter writer;
    std::vector<ReplicationReader> readers;
    explicit Pair(const Schema& s, size_t clients = 1, ReplicationWriterConfig cfg = {})
        : schema(s), writer(s, cfg) {
        for (size_t i = 0; i < clients; ++i) {
            writer.add_client(uint16_t(i));
            readers.emplace_back(s);
        }
    }
    // Builds a snapshot for the client, delivers it, and returns the ack (or empty).
    std::vector<uint8_t> round(uint16_t c, uint32_t tick, const InterestFn& interest = {}, bool deliver = true) {
        auto snap = writer.build_snapshot(c, tick, interest);
        if (!deliver) return {};
        if (!readers[c].apply(snap)) return {};
        std::array<uint8_t, 8> ack{};
        const size_t n = readers[c].make_ack(ack);
        return std::vector<uint8_t>(ack.begin(), ack.begin() + long(n));
    }
};

// The reader holds exactly the entities `client` may see, with the server's
// current state, and nothing else. `ever` lists every id ever spawned.
void expect_in_sync(ReplicationWriter& w, const ReplicationReader& r, const std::vector<EntityId>& ever,
                    const InterestFn& interest, uint16_t client) {
    size_t expected = 0;
    for (EntityId id : ever) {
        const EntityInfo* info = w.info(id);
        const bool should_have = info && (!interest || interest(client, *info));
        auto view = r.find(id);
        CHECK_EQ(view.has_value(), should_have);
        if (!should_have || !view) continue;
        ++expected;
        auto data = w.state(id);
        CHECK(std::equal(view->data.begin(), view->data.end(), data.begin(), data.end()));
    }
    CHECK_EQ(r.entity_count(), expected);
}

}  // namespace

TEST(schema_validation) {
    Schema s;
    CHECK(s.add(1, 10));
    CHECK(!s.add(1, 10));                          // duplicate
    CHECK(!s.add(2, 0));                           // empty
    CHECK(!s.add(2, kMaxEntityStateSize + 1));     // too big
    CHECK(!s.add(2, 8, 0.0));                      // bad priority
    CHECK(s.add(2, kMaxEntityStateSize));
    CHECK_EQ(s.size_of(1), size_t(10));
    CHECK_EQ(s.size_of(99), size_t(0));

    ReplicationWriter w(s);
    CHECK(!w.spawn(99, std::vector<uint8_t>(10)).has_value());  // unknown type
    CHECK(!w.spawn(1, std::vector<uint8_t>(9)).has_value());    // wrong size
    CHECK(w.spawn(1, std::vector<uint8_t>(10)).has_value());
}

TEST(first_snapshot_is_full_then_deltas_are_small) {
    Schema schema = make_schema();
    Pair p(schema);
    Rng rng(1);
    std::vector<EntityId> ids;
    for (int i = 0; i < 15; ++i) ids.push_back(*p.writer.spawn(kLarge, random_bytes(40, rng)));

    auto ack = p.round(0, 1);
    CHECK(!ack.empty());
    expect_in_sync(p.writer, p.readers[0], ids, {}, 0);
    CHECK_EQ(p.writer.stats().full_updates, uint64_t(15));
    CHECK_EQ(p.writer.stats().delta_updates, uint64_t(0));
    CHECK(p.writer.on_ack(0, ack));

    // Nothing changed: the next snapshot says nothing.
    auto quiet = p.writer.build_snapshot(0, 2, {});
    CHECK(quiet.size() < 16);
    CHECK(p.readers[0].apply(quiet));
    CHECK(p.writer.on_ack(0, [&] {
        std::array<uint8_t, 8> a{};
        auto n = p.readers[0].make_ack(a);
        return std::vector<uint8_t>(a.begin(), a.begin() + long(n));
    }()));

    // One byte changes in one entity: a delta of a handful of bytes.
    p.writer.state(ids[7])[13] ^= 0xFF;
    auto one = p.writer.build_snapshot(0, 3, {});
    CHECK(one.size() < 30);
    CHECK_EQ(p.writer.stats().delta_updates, uint64_t(1));
    CHECK(p.readers[0].apply(one));
    expect_in_sync(p.writer, p.readers[0], ids, {}, 0);
    CHECK_EQ(p.readers[0].find(ids[7])->tick, 3u);
    CHECK_EQ(p.readers[0].find(ids[8])->tick, 1u);  // untouched entities keep their tick
}

TEST(an_idle_entity_still_gets_a_delta_after_a_long_quiet_spell) {
    Schema schema = make_schema();
    Pair p(schema);
    Rng rng(20);
    EntityId id = *p.writer.spawn(kLarge, random_bytes(40, rng));
    EntityId other = *p.writer.spawn(kSmall, random_bytes(16, rng));
    CHECK(p.writer.on_ack(0, p.round(0, 1)));
    // 100 snapshots in which `id` does not change; `other` keeps the stream going.
    for (uint32_t t = 2; t < 102; ++t) {
        p.writer.state(other)[0] = uint8_t(t);
        CHECK(p.writer.on_ack(0, p.round(0, t)));
    }
    const auto full_before = p.writer.stats().full_updates;
    p.writer.state(id)[5] ^= 0x10;
    CHECK(p.writer.on_ack(0, p.round(0, 102)));
    // The confirmed state is old in snapshot ids, but the client still holds
    // it, so one changed byte costs a delta, not 40 bytes.
    CHECK_EQ(p.writer.stats().full_updates, full_before);
    expect_in_sync(p.writer, p.readers[0], {id, other}, {}, 0);
}

TEST(a_base_the_client_may_have_lost_is_not_used) {
    Schema schema = make_schema();
    Pair p(schema);
    Rng rng(21);
    EntityId id = *p.writer.spawn(kLarge, random_bytes(40, rng));
    CHECK(p.writer.on_ack(0, p.round(0, 1)));
    // 20 updates in a row that are never acknowledged. The client may have
    // received any of them and thrown the confirmed state out of its history.
    for (uint32_t t = 2; t < 22; ++t) {
        p.writer.state(id)[0] = uint8_t(t);
        p.round(0, t);  // delivered, ack withheld
    }
    const auto full_before = p.writer.stats().full_updates;
    p.writer.state(id)[0] = 99;
    p.round(0, 22);
    CHECK_EQ(p.writer.stats().full_updates, full_before + 1);
    expect_in_sync(p.writer, p.readers[0], {id}, {}, 0);
}

TEST(unacked_change_is_not_repeated_but_lost_one_is) {
    Schema schema = make_schema();
    Pair p(schema);
    Rng rng(2);
    EntityId id = *p.writer.spawn(kSmall, random_bytes(16, rng));
    CHECK(p.writer.on_ack(0, p.round(0, 1)));

    p.writer.state(id)[0] ^= 1;
    auto lost = p.writer.build_snapshot(0, 2, {});  // never delivered
    (void)lost;
    // While the lost one might still be in flight, the same data is not resent.
    auto next = p.writer.build_snapshot(0, 3, {});
    CHECK(p.readers[0].apply(next));  // an empty update list, still valid
    CHECK(!p.readers[0].find(id)->data.empty());
    CHECK(p.readers[0].find(id)->data[0] != p.writer.state(id)[0]);
    std::array<uint8_t, 8> a{};
    CHECK(p.writer.on_ack(0, std::span<const uint8_t>(a.data(), p.readers[0].make_ack(a))));
    // Snapshot 2 is now known lost (a later one was acked), so the data goes out again.
    auto resend = p.writer.build_snapshot(0, 4, {});
    CHECK(p.readers[0].apply(resend));
    expect_in_sync(p.writer, p.readers[0], {id}, {}, 0);
}

TEST(interest_removal_is_repeated_until_acked_and_reentry_cancels_it) {
    Schema schema = make_schema();
    Pair p(schema);
    Rng rng(3);
    EntityId e = *p.writer.spawn(kSmall, random_bytes(16, rng), 1);
    EntityId stays = *p.writer.spawn(kSmall, random_bytes(16, rng), 1);
    bool visible = true;
    InterestFn interest = [&](uint16_t, const EntityInfo& i) { return i.id != e || visible; };

    CHECK(p.writer.on_ack(0, p.round(0, 1, interest)));
    CHECK(p.readers[0].find(e).has_value());

    visible = false;
    p.round(0, 2, interest, /*deliver=*/false);                      // removal lost
    auto ack = p.round(0, 3, interest);                              // repeated, delivered
    CHECK(!p.readers[0].find(e).has_value());
    CHECK(p.readers[0].find(stays).has_value());
    CHECK(p.writer.on_ack(0, ack));
    auto after = p.writer.build_snapshot(0, 4, interest);            // acked: no more removals
    CHECK_EQ(after[7], uint8_t(0));
    CHECK(p.readers[0].apply(after));

    visible = true;
    CHECK(p.writer.on_ack(0, p.round(0, 5, interest)));              // full state again
    CHECK(p.readers[0].find(e).has_value());
    expect_in_sync(p.writer, p.readers[0], {e, stays}, interest, 0);

    // Hidden, removal lost, visible again before any ack: the pending removal
    // must be cancelled, or a later repeat would delete a live entity.
    visible = false;
    p.round(0, 6, interest, false);
    visible = true;
    auto snap = p.writer.build_snapshot(0, 7, interest);
    CHECK_EQ(snap[7], uint8_t(0));
    CHECK(p.readers[0].apply(snap));
    for (int t = 8; t < 14; ++t) CHECK(p.writer.on_ack(0, p.round(0, uint32_t(t), interest)));
    expect_in_sync(p.writer, p.readers[0], {e, stays}, interest, 0);
}

TEST(a_late_ack_for_an_old_removal_does_not_cancel_a_newer_one) {
    Schema schema = make_schema();
    Pair p(schema);
    Rng rng(22);
    EntityId e = *p.writer.spawn(kSmall, random_bytes(16, rng));
    bool visible = true;
    InterestFn interest = [&](uint16_t, const EntityInfo&) { return visible; };
    auto ack_bytes = [&] {
        std::array<uint8_t, 8> a{};
        const size_t n = p.readers[0].make_ack(a);
        return std::vector<uint8_t>(a.begin(), a.begin() + long(n));
    };

    CHECK(p.writer.on_ack(0, p.round(0, 1, interest)));
    visible = false;
    auto s1 = p.writer.build_snapshot(0, 2, interest);  // removal queued here
    CHECK(p.readers[0].apply(s1));
    const auto ack_for_s1 = ack_bytes();                // held back: arrives late
    visible = true;
    CHECK(p.readers[0].apply(p.writer.build_snapshot(0, 3, interest)));  // it comes back
    CHECK(p.readers[0].find(e).has_value());
    visible = false;
    p.writer.build_snapshot(0, 4, interest);            // hidden again; this removal is lost
    CHECK(p.writer.on_ack(0, ack_for_s1));              // the old ack finally arrives

    // The client still has the entity, so the second removal must keep being sent.
    for (uint32_t t = 5; t < 12; ++t) CHECK(p.writer.on_ack(0, p.round(0, t, interest)));
    CHECK(!p.readers[0].find(e).has_value());
}

TEST(a_late_ack_from_before_an_entity_left_does_not_become_its_base) {
    Schema schema = make_schema();
    Pair p(schema);
    Rng rng(23);
    EntityId e = *p.writer.spawn(kLarge, random_bytes(40, rng));
    bool visible = true;
    InterestFn interest = [&](uint16_t c, const EntityInfo& i) { return i.id != e || visible; (void)c; };
    EntityId other = *p.writer.spawn(kSmall, random_bytes(16, rng));  // keeps the stream busy

    auto s0 = p.writer.build_snapshot(0, 1, interest);
    CHECK(p.readers[0].apply(s0));
    std::array<uint8_t, 8> a{};
    const std::vector<uint8_t> ack_for_s0(a.begin(), a.begin() + long(p.readers[0].make_ack(a)));  // held back

    visible = false;
    CHECK(p.readers[0].apply(p.writer.build_snapshot(0, 2, interest)));  // entity removed
    CHECK(!p.readers[0].find(e).has_value());
    visible = true;
    p.writer.state(e)[0] ^= 0x77;
    p.writer.build_snapshot(0, 3, interest);                             // full state again, lost
    CHECK(p.writer.on_ack(0, ack_for_s0));                               // says nothing about the new incarnation
    CHECK(p.writer.on_ack(0, p.round(0, 4, interest)));                  // later traffic makes snapshot 3 count as lost
    // The resend must be a full state: a delta against the old confirmed
    // state would refer to something the client no longer has.
    CHECK(p.readers[0].apply(p.writer.build_snapshot(0, 5, interest)));
    expect_in_sync(p.writer, p.readers[0], {e, other}, interest, 0);
}

// A long session: the 16-bit snapshot ids go round several times while an entity lives. Its acks must go on counting,
// or its deltas end up cut against a state the client dropped long ago and every snapshot is thrown away.
TEST(acks_still_count_after_the_snapshot_ids_wrap) {
    const Schema schema = make_schema();
    Pair p(schema);
    Rng rng(7);
    const std::vector<EntityId> ever{*p.writer.spawn(kSmall, random_bytes(16, rng)), *p.writer.spawn(kSmall, random_bytes(16, rng))};
    std::vector<uint8_t> ack;
    for (uint32_t tick = 1; tick <= 150000; ++tick) {
        p.writer.state(ever[0])[0] = uint8_t(tick);
        ack = p.round(0, tick);
        CHECK(!ack.empty());
        CHECK(p.writer.on_ack(0, ack));
    }
    expect_in_sync(p.writer, p.readers[0], ever, {}, 0);
    const uint64_t full = p.writer.stats().full_updates;
    CHECK(full < 10);  // small deltas throughout, not whole states
}

TEST(spawn_as_uses_the_callers_ids_and_never_reuses_one) {
    Schema schema = make_schema();
    ReplicationWriter w(schema);
    std::vector<uint8_t> data(16);
    CHECK(!w.spawn_as(0, kSmall, data).has_value());       // 0 is never an id
    CHECK_EQ(*w.spawn_as(10, kSmall, data), EntityId(10));
    CHECK(!w.spawn_as(10, kSmall, data).has_value());      // already used
    CHECK(!w.spawn_as(7, kSmall, data).has_value());       // older than one already used
    CHECK(!w.spawn_as(11, 99, data).has_value());          // unknown type
    CHECK_EQ(*w.spawn_as(25, kSmall, data), EntityId(25));
    CHECK_EQ(*w.spawn(kSmall, data), EntityId(26));        // automatic ids continue after it
    CHECK(w.destroy(25));
    CHECK(!w.spawn_as(25, kSmall, data).has_value());      // not even after it is destroyed
}

TEST(destroyed_entities_are_removed) {
    Schema schema = make_schema();
    Pair p(schema);
    Rng rng(4);
    EntityId a = *p.writer.spawn(kSmall, random_bytes(16, rng));
    EntityId b = *p.writer.spawn(kSmall, random_bytes(16, rng));
    CHECK(p.writer.on_ack(0, p.round(0, 1)));
    CHECK(p.writer.destroy(a));
    CHECK(!p.writer.destroy(a));
    CHECK(p.writer.on_ack(0, p.round(0, 2)));
    CHECK(!p.readers[0].find(a).has_value());
    CHECK(p.readers[0].find(b).has_value());
    // Ids are not reused.
    EntityId c = *p.writer.spawn(kSmall, random_bytes(16, rng));
    CHECK(c != a && c != b);
}

TEST(snapshot_budget_is_respected_and_nothing_starves) {
    Schema schema = make_schema();
    ReplicationWriterConfig cfg;
    cfg.max_snapshot_bytes = 1000;
    Pair p(schema, 1, cfg);
    Rng rng(5);
    constexpr int kEntities = 2000;
    for (int i = 0; i < kEntities; ++i) CHECK(p.writer.spawn(kSmall, random_bytes(16, rng)).has_value());

    const int ticks = 300;
    for (int t = 1; t <= ticks; ++t) {
        // Every entity changes completely every tick: far more than fits.
        for (EntityId id = 1; id <= kEntities; ++id)
            for (auto& b : p.writer.state(id)) b = uint8_t(rng.next());
        auto snap = p.writer.build_snapshot(0, uint32_t(t), {});
        CHECK(snap.size() <= 1000);
        CHECK(p.readers[0].apply(snap));
        std::array<uint8_t, 8> a{};
        CHECK(p.writer.on_ack(0, std::span<const uint8_t>(a.data(), p.readers[0].make_ack(a))));
    }
    CHECK(p.writer.stats().skipped_for_budget > 0);
    // About 45 entities fit per snapshot, so a full cycle is about 45 ticks.
    // Everything must have been refreshed recently, none starved.
    CHECK_EQ(p.readers[0].entity_count(), size_t(kEntities));
    uint32_t oldest = ticks;
    p.readers[0].for_each([&](EntityId, const ReplicationReader::View& v) { oldest = std::min(oldest, v.tick); });
    CHECK(oldest + 100 >= uint32_t(ticks));
}

TEST(type_priority_gives_urgent_entities_more_of_a_tight_budget) {
    Schema schema = make_schema();
    ReplicationWriterConfig cfg;
    cfg.max_snapshot_bytes = 300;
    Pair p(schema, 1, cfg);
    Rng rng(6);
    std::vector<EntityId> urgent, normal;
    for (int i = 0; i < 100; ++i) urgent.push_back(*p.writer.spawn(kUrgent, random_bytes(8, rng)));
    for (int i = 0; i < 100; ++i) normal.push_back(*p.writer.spawn(kSmall, random_bytes(16, rng)));
    double age_urgent = 0, age_normal = 0;
    int samples = 0;
    for (int t = 1; t <= 400; ++t) {
        for (EntityId id : urgent) for (auto& b : p.writer.state(id)) b = uint8_t(rng.next());
        for (EntityId id : normal) for (auto& b : p.writer.state(id)) b = uint8_t(rng.next());
        auto snap = p.writer.build_snapshot(0, uint32_t(t), {});
        CHECK(p.readers[0].apply(snap));
        std::array<uint8_t, 8> a{};
        CHECK(p.writer.on_ack(0, std::span<const uint8_t>(a.data(), p.readers[0].make_ack(a))));
        if (t > 100) {
            for (EntityId id : urgent) age_urgent += double(uint32_t(t) - p.readers[0].find(id)->tick);
            for (EntityId id : normal) age_normal += double(uint32_t(t) - p.readers[0].find(id)->tick);
            ++samples;
        }
    }
    CHECK(age_urgent < age_normal);  // the priority 4 type is kept fresher
    CHECK(age_normal > 0);
}

TEST(reader_rejects_bad_snapshots_without_changing_anything) {
    Schema schema = make_schema();
    Rng rng(7);
    Pair q(schema);
    for (int i = 0; i < 5; ++i) q.writer.spawn(kLarge, random_bytes(40, rng));
    auto snap0 = q.writer.build_snapshot(0, 1, {});
    std::vector<uint8_t> bytes(snap0.begin(), snap0.end());

    ReplicationReader r(schema);
    // Truncated anywhere: rejected, and no half-applied state.
    for (size_t cut = 0; cut < bytes.size(); ++cut) {
        CHECK(!r.apply(std::span<const uint8_t>(bytes.data(), cut)));
        CHECK_EQ(r.entity_count(), size_t(0));
    }
    // Trailing junk is rejected too.
    auto junk = bytes;
    junk.push_back(0);
    CHECK(!r.apply(junk));
    CHECK_EQ(r.entity_count(), size_t(0));
    std::array<uint8_t, 8> ack_buf{};
    CHECK_EQ(r.make_ack(ack_buf), size_t(0));
    // Unknown entity type.
    auto bad_type = bytes;
    bad_type[7 + 2 + 4 + 1] = 200;  // header(7) + update_count(2), then id(4), flags(1), type
    CHECK(!r.apply(bad_type));
    CHECK_EQ(r.entity_count(), size_t(0));
    // The good one still applies afterwards.
    CHECK(r.apply(bytes));
    CHECK_EQ(r.entity_count(), size_t(5));
}

TEST(reader_rejects_delta_without_its_base) {
    Schema schema = make_schema();
    Pair p(schema);
    Rng rng(8);
    EntityId id = *p.writer.spawn(kSmall, random_bytes(16, rng));
    CHECK(p.writer.on_ack(0, p.round(0, 1)));
    p.writer.state(id)[3] ^= 0x55;
    auto delta = p.writer.build_snapshot(0, 2, {});
    std::vector<uint8_t> bytes(delta.begin(), delta.end());

    ReplicationReader fresh(schema);  // never saw the full state
    CHECK(!fresh.apply(bytes));
    CHECK_EQ(fresh.entity_count(), size_t(0));
    CHECK_EQ(fresh.stats().snapshots_rejected, uint64_t(1));
    std::array<uint8_t, 8> a{};
    CHECK_EQ(fresh.make_ack(a), size_t(0));  // and it does not claim to have applied it
}

TEST(reader_ignores_stale_and_duplicate_snapshots) {
    Schema schema = make_schema();
    Pair p(schema);
    Rng rng(9);
    EntityId id = *p.writer.spawn(kSmall, random_bytes(16, rng));
    auto s0 = p.writer.build_snapshot(0, 1, {});
    std::vector<uint8_t> b0(s0.begin(), s0.end());
    p.writer.state(id)[0] ^= 1;
    auto s1 = p.writer.build_snapshot(0, 2, {});
    std::vector<uint8_t> b1(s1.begin(), s1.end());

    ReplicationReader r(schema);
    CHECK(r.apply(b1));
    CHECK(!r.apply(b0));  // older than one already applied
    CHECK(!r.apply(b1));  // duplicate
    CHECK_EQ(r.stats().snapshots_stale, uint64_t(2));
    CHECK_EQ(r.latest_tick(), 2u);
}

TEST(writer_rejects_bad_acks) {
    Schema schema = make_schema();
    Pair p(schema);
    p.writer.spawn(kSmall, std::vector<uint8_t>(16));
    p.round(0, 1);  // snapshot id 0 sent
    std::array<uint8_t, 7> ack{};
    ByteWriter w(ack);
    w.u8(2);
    w.u16(5);  // never sent
    w.u32(0);
    CHECK(!p.writer.on_ack(0, ack));
    CHECK(!p.writer.on_ack(0, std::span<const uint8_t>(ack.data(), 3)));  // truncated
    CHECK(!p.writer.on_ack(7, ack));                                      // unknown client
    CHECK(p.writer.build_snapshot(7, 1, {}).empty());
    ack[0] = 9;
    CHECK(!p.writer.on_ack(0, ack));  // wrong kind
}

// Convergence under every kind of network misbehaviour at once, with a strict
// check at every step: whatever a client holds for an entity must be exactly
// what the server had for that entity at the tick the client says it is from.
TEST(replication_converges_under_loss_reordering_and_churn) {
    Schema schema = make_schema();
    constexpr int kClients = 3;
    Pair p(schema, kClients);
    Rng rng(10);

    std::vector<EntityId> live, ever;
    auto spawn = [&] {
        const uint8_t type = uint8_t(1 + rng.next() % 3);
        const size_t size = schema.size_of(type);
        live.push_back(*p.writer.spawn(type, random_bytes(size, rng), uint32_t(1 + rng.next() % 7)));
        ever.push_back(live.back());
    };
    for (int i = 0; i < 150; ++i) spawn();
    InterestFn interest = [](uint16_t c, const EntityInfo& i) { return (i.tag & (1u << c)) != 0; };

    std::map<uint32_t, std::map<EntityId, std::vector<uint8_t>>> history;

    struct InFlight {
        int deliver_at;
        std::vector<uint8_t> bytes;
        uint32_t tick = 0;
    };
    std::vector<std::vector<InFlight>> snapshots(kClients), acks(kClients);

    auto step_network = [&](int now, double loss, int max_delay, uint32_t tick) {
        for (uint16_t c = 0; c < kClients; ++c) {
            auto snap = p.writer.build_snapshot(c, tick, interest);
            CHECK(snap.size() <= 1000);
            if (rng.uniform() >= loss)
                snapshots[c].push_back({now + int(rng.next() % uint64_t(max_delay + 1)), {snap.begin(), snap.end()}, tick});
            // Deliver what is due, in arbitrary order.
            auto& q = snapshots[c];
            for (size_t i = 0; i < q.size();) {
                if (q[i].deliver_at > now) { ++i; continue; }
                if (p.readers[c].apply(q[i].bytes)) {
                    // Strict check against the server's state at that tick.
                    p.readers[c].for_each([&](EntityId id, const ReplicationReader::View& v) {
                        auto h = history.find(v.tick);
                        CHECK(h != history.end());
                        if (h == history.end()) return;
                        auto e = h->second.find(id);
                        CHECK(e != h->second.end());
                        if (e == h->second.end()) return;
                        CHECK(std::equal(e->second.begin(), e->second.end(), v.data.begin(), v.data.end()));
                    });
                    std::array<uint8_t, 8> a{};
                    const size_t n = p.readers[c].make_ack(a);
                    if (rng.uniform() >= loss) acks[c].push_back({now + int(rng.next() % uint64_t(max_delay + 1)), {a.begin(), a.begin() + long(n)}});
                }
                q.erase(q.begin() + long(i));
            }
            auto& aq = acks[c];
            for (size_t i = 0; i < aq.size();) {
                if (aq[i].deliver_at > now) { ++i; continue; }
                CHECK(p.writer.on_ack(c, aq[i].bytes));
                aq.erase(aq.begin() + long(i));
            }
        }
    };

    auto record_history = [&](uint32_t tick) {
        auto& h = history[tick];
        for (EntityId id : live) {
            auto d = p.writer.state(id);
            h[id] = std::vector<uint8_t>(d.begin(), d.end());
        }
    };

    int now = 0;
    for (; now < 1500; ++now) {
        const uint32_t tick = uint32_t(now + 1);
        // Churn: edits, spawns, destroys, visibility changes.
        for (EntityId id : live)
            if (rng.next() % 10 == 0) {
                auto d = p.writer.state(id);
                for (uint64_t k = 0, n = 1 + rng.next() % 4; k < n; ++k) d[rng.next() % d.size()] = uint8_t(rng.next());
            }
        if (rng.next() % 20 == 0) spawn();
        if (rng.next() % 30 == 0 && live.size() > 20) {
            const size_t i = rng.next() % live.size();
            p.writer.destroy(live[i]);
            live.erase(live.begin() + long(i));
        }
        if (rng.next() % 15 == 0) p.writer.set_tag(live[rng.next() % live.size()], uint32_t(1 + rng.next() % 7));
        record_history(tick);
        step_network(now, 0.3, 6, tick);
    }
    CHECK(p.writer.stats().delta_updates > 0 && p.writer.stats().full_updates > 0);

    // Freeze the world, clean the network, and the clients must match exactly.
    for (int k = 0; k < 200; ++k, ++now) {
        record_history(uint32_t(now + 1));
        step_network(now, 0.0, 0, uint32_t(now + 1));
    }
    for (uint16_t c = 0; c < kClients; ++c) expect_in_sync(p.writer, p.readers[c], ever, interest, c);
}

TEST(replication_survives_garbage_in_both_directions) {
    Schema schema = make_schema();
    Pair p(schema);
    Rng rng(11);
    for (int i = 0; i < 60; ++i) p.writer.spawn(uint8_t(1 + i % 3), random_bytes(schema.size_of(uint8_t(1 + i % 3)), rng));
    CHECK(p.writer.on_ack(0, p.round(0, 1)));

    std::vector<std::vector<uint8_t>> corpus;
    for (int t = 2; t < 30; ++t) {
        for (EntityId id = 1; id <= 60; ++id)
            if (rng.next() % 3 == 0) p.writer.state(id)[0] ^= uint8_t(rng.next());
        auto s = p.writer.build_snapshot(0, uint32_t(t), {});
        corpus.emplace_back(s.begin(), s.end());
    }

    ReplicationReader r(schema);
    auto check_invariants = [&] {
        r.for_each([&](EntityId, const ReplicationReader::View& v) {
            CHECK_EQ(v.data.size(), schema.size_of(v.type));
        });
    };
    for (int i = 0; i < 100000; ++i) {
        std::vector<uint8_t> m;
        switch (rng.next() % 3) {
            case 0:
                m = random_bytes(1 + rng.next() % 80, rng);
                m[0] = 1;  // the snapshot kind, so it gets past the first check
                break;
            case 1: {
                m = corpus[rng.next() % corpus.size()];
                for (uint64_t k = 0, n = 1 + rng.next() % 4; k < n && !m.empty(); ++k) m[rng.next() % m.size()] = uint8_t(rng.next());
                break;
            }
            default:
                m = corpus[rng.next() % corpus.size()];
                m.resize(rng.next() % (m.size() + 1));
        }
        r.apply(m);
        if (i % 1000 == 0) check_invariants();
        // Acks from the other direction.
        std::vector<uint8_t> a = random_bytes(rng.next() % 10, rng);
        if (!a.empty() && rng.next() % 2) a[0] = 2;
        p.writer.on_ack(0, a);
        if (i % 50 == 0) (void)p.writer.build_snapshot(0, uint32_t(i), {});
    }
    check_invariants();
}

// The same thing end to end: a real server and clients over a link with loss,
// latency and jitter, one snapshot per tick, acks coming back on the same channel.
TEST(replication_over_a_lossy_connection) {
    LinkConditioner::Settings bad;
    bad.latency = 0.05;
    bad.jitter = 0.02;
    bad.loss = 0.15;
    bad.duplicate = 0.02;
    Sim sim(8, bad, 31);
    constexpr int kClients = 3;
    for (int i = 0; i < kClients; ++i) sim.add_client();
    for (auto& c : sim.clients) c.client->connect(sim.server_addr, sim.now);
    CHECK(sim.run_until([&] { return sim.all_connected(); }, 5.0));

    Schema schema = make_schema();
    ReplicationWriter writer(schema);
    std::vector<ReplicationReader> readers;
    for (uint16_t i = 0; i < kClients; ++i) {
        writer.add_client(i);
        readers.emplace_back(schema);
    }
    Rng rng(12);
    std::vector<EntityId> live;
    for (int i = 0; i < 200; ++i) {
        const uint8_t type = uint8_t(1 + i % 3);
        live.push_back(*writer.spawn(type, random_bytes(schema.size_of(type), rng), uint32_t(1 + rng.next() % 7)));
    }
    InterestFn interest = [](uint16_t c, const EntityInfo& i) { return (i.tag & (1u << c)) != 0; };

    std::vector<uint8_t> m;
    auto tick_once = [&](bool mutate) {
        if (mutate) {
            for (EntityId id : live)
                if (rng.next() % 8 == 0) {
                    auto d = writer.state(id);
                    d[rng.next() % d.size()] = uint8_t(rng.next());
                }
            if (rng.next() % 40 == 0) writer.set_tag(live[rng.next() % live.size()], uint32_t(1 + rng.next() % 7));
        }
        // The server numbers clients in the order their handshakes arrive,
        // which is not the order the test created them in.
        for (uint16_t c = 0; c < kClients; ++c) {
            const uint16_t slot = sim.clients[c].client->client_index();
            auto snap = writer.build_snapshot(slot, uint32_t(sim.now * 60), interest);
            CHECK(sim.server->send(slot, 2, snap));
        }
        sim.step();
        for (uint16_t c = 0; c < kClients; ++c) {
            const uint16_t slot = sim.clients[c].client->client_index();
            while (sim.clients[c].client->receive(2, m)) {
                if (readers[c].apply(m)) {
                    std::array<uint8_t, 8> a{};
                    const size_t n = readers[c].make_ack(a);
                    sim.clients[c].client->send(2, std::span<const uint8_t>(a.data(), n));
                }
            }
            while (sim.server->receive(slot, 2, m)) writer.on_ack(slot, m);
            while (sim.server->receive(slot, 0, m)) {}
            while (sim.server->receive(slot, 1, m)) {}
        }
        CHECK(sim.all_connected());
    };
    for (int t = 0; t < 900; ++t) tick_once(true);
    LinkConditioner::Settings clean;
    sim.set_link(clean);
    for (int t = 0; t < 300; ++t) tick_once(false);
    for (uint16_t c = 0; c < kClients; ++c)
        expect_in_sync(writer, readers[c], live, interest, sim.clients[c].client->client_index());
    // Delta compression is doing its job: far fewer full updates than deltas.
    CHECK(writer.stats().delta_updates > 3 * writer.stats().full_updates);
}
