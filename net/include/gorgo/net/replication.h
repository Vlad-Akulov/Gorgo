// State replication: keeps each client's picture of the world in step with the server's.
//
// This layer knows nothing about game rules. The world is a set of entities;
// each has an id, a type, and a fixed-size block of bytes of state whose size
// is set by the type in a Schema. What the bytes mean (position, health, a
// building's queue) is up to the game. Both ends must be built with the same
// Schema.
//
// How it works (the model Quake 3 used, adapted to partial snapshots):
//
//  - The server builds a separate snapshot for each client, from what that
//    client may see (the interest function) and what that client is known to
//    have already.
//  - Snapshots go over an UnreliableSequenced channel. A lost snapshot is
//    never resent; the next one simply carries whatever is still out of date.
//  - The client acknowledges snapshots it applied (7 bytes, same channel in
//    the other direction). For each entity the server remembers the last state
//    the client confirmed, and sends only the bytes that differ from it. If
//    nothing is confirmed yet, or the confirmed state is too old for the client
//    to still hold, it sends the whole state.
//  - A snapshot has a byte budget. When more entities changed than fit, those
//    that have waited longest (weighted by type priority) go first, so
//    everything is refreshed eventually, and nothing blocks the rest.
//  - An entity that leaves a client's interest, or is destroyed, is removed on
//    that client. Removals are repeated in every snapshot until one of them is
//    acknowledged.
//  - Entity ids are never reused within a session, which is what makes
//    repeated removals safe.
//
// Fog of war falls out of the interest function: an entity a client may not
// see is never sent to it, so it cannot be read from memory or from the wire.
//
// Snapshot wire format (little endian):
//
//   u8   kind = 1
//   u16  snapshot_id       counts up per client; wraps
//   u32  tick              the server's simulation tick
//   u8   removed_count     at most kMaxRemovalsPerSnapshot
//   u32  removed ids[removed_count]
//   u16  update_count
//   then update_count updates:
//   u32  entity id
//   u8   flags             bit 0: full state
//     full:  u8 type, then size_of(type) bytes
//     delta: u16 base_snapshot_id, then ceil(size/8) mask bytes (bit i set =
//            byte i changed), then one byte per set bit
//
// Ack wire format:
//
//   u8   kind = 2
//   u16  latest            newest snapshot id applied
//   u32  mask              bit i set => snapshot (latest - 1 - i) was applied too
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

#include "gorgo/net/protocol.h"
#include "gorgo/net/sequence.h"

namespace gorgo::net {

using EntityId = uint32_t;

inline constexpr size_t kMaxEntityStateSize = 128;
// The client keeps this many past states of each entity. A confirmed state can
// be used as the base of a delta only while fewer than this many newer states
// have been sent for that entity, so the client is sure to still hold it.
inline constexpr size_t kReplicationHistory = 16;
inline constexpr size_t kMaxRemovalsPerSnapshot = 32;

// Entity types and the size of each type's state.
class Schema {
public:
    // Returns false if the type is already defined, the size is zero or over
    // kMaxEntityStateSize, or the priority is not a positive number.
    bool add(uint8_t type, size_t size, double priority = 1.0);
    // 0 for a type that is not defined.
    size_t size_of(uint8_t type) const { return sizes_[type]; }
    double priority_of(uint8_t type) const { return priorities_[type]; }

private:
    std::array<uint16_t, 256> sizes_{};
    std::array<double, 256> priorities_{};
};

struct EntityInfo {
    EntityId id = 0;
    uint8_t type = 0;
    // Free for the game: a faction mask, an owner id, anything the interest
    // function wants to look at without a lookup.
    uint32_t tag = 0;
};

// Whether `client` may see the entity. Called for every entity, for every
// snapshot, so keep it cheap. An empty function means everyone sees everything.
using InterestFn = std::function<bool(uint16_t client, const EntityInfo&)>;

struct ReplicationWriterConfig {
    // Largest snapshot to build. At most kMaxMessageSize, and it must fit one
    // unreliable message.
    size_t max_snapshot_bytes = 1000;
    size_t max_entities = 65536;
};

struct ReplicationWriterStats {
    uint64_t snapshots = 0;
    uint64_t full_updates = 0;
    uint64_t delta_updates = 0;
    uint64_t bytes = 0;
    uint64_t removals_sent = 0;
    uint64_t skipped_for_budget = 0;  // dirty entities that did not fit this snapshot
};

class ReplicationWriter {
public:
    explicit ReplicationWriter(const Schema& schema, const ReplicationWriterConfig& config = {});

    // ---- the world ---------------------------------------------------------

    // Creates an entity. `initial` must be exactly the type's size. Returns
    // nullopt for an unknown type, a wrong size, or a full world.
    std::optional<EntityId> spawn(uint8_t type, std::span<const uint8_t> initial, uint32_t tag = 0);
    // Like spawn, but with an id the caller chose, for a simulation that
    // numbers its own objects. Ids must keep increasing: it fails if `id` is
    // not greater than every id used so far, since ids are never reused.
    std::optional<EntityId> spawn_as(EntityId id, uint8_t type, std::span<const uint8_t> initial, uint32_t tag = 0);
    bool destroy(EntityId id);
    // The entity's state, to be changed in place. Empty if there is no such entity.
    std::span<uint8_t> state(EntityId id);
    const EntityInfo* info(EntityId id) const;
    void set_tag(EntityId id, uint32_t tag);
    size_t entity_count() const { return slot_of_.size(); }

    // ---- clients -----------------------------------------------------------

    // Call when a client connects. Starts it from nothing, whatever it had before.
    void add_client(uint16_t client);
    void remove_client(uint16_t client);

    // Builds the next snapshot for `client`. The returned bytes stay valid
    // until the next call. Send them on an UnreliableSequenced channel.
    std::span<const uint8_t> build_snapshot(uint16_t client, uint32_t tick, const InterestFn& interest);

    // Feeds an ack received from `client`. Returns false for a malformed ack
    // or one for a snapshot that was never sent.
    bool on_ack(uint16_t client, std::span<const uint8_t> ack);

    const ReplicationWriterStats& stats() const { return stats_; }

private:
    struct Entity {
        EntityInfo info;  // info.id == 0: this slot is free
        std::vector<uint8_t> data;
    };
    // One per entity slot, per client. `id` says which entity the slot's
    // record belongs to: 0 for none, and a record whose id no longer matches
    // the slot's entity is left over from one that was destroyed.
    struct ClientEntity {
        EntityId id = 0;
        uint16_t created_at = 0;  // snapshot id when the client first became eligible to see it
        bool has_sent = false;
        uint16_t last_sent_snapshot = 0;
        std::vector<uint8_t> last_sent_data;
        std::array<uint16_t, kReplicationHistory> recent_sent{};  // snapshot ids of the last updates sent, oldest first
        uint8_t recent_count = 0;
        bool has_acked = false;
        uint16_t acked_snapshot = 0;
        std::vector<uint8_t> acked_data;
        double accumulator = 0.0;
    };
    struct Record {
        std::vector<std::pair<EntityId, std::vector<uint8_t>>> updates;
        std::vector<EntityId> removals;
    };
    struct ClientState {
        bool active = false;
        uint16_t next_snapshot_id = 0;
        std::vector<ClientEntity> table;  // indexed by entity slot
        SequenceBuffer<Record, 64> sent;
        SequenceBuffer<char, 128> acked_ids;
        bool have_ack = false;
        uint16_t latest_ack = 0;
        struct PendingRemoval {
            EntityId id;
            uint16_t queued_at;  // snapshot id in which it was first queued
        };
        std::vector<PendingRemoval> pending_removals;  // oldest first
    };
    enum class Status { Pending, Acked, Lost };

    ClientState* client_state(uint16_t client);
    Status status_of(const ClientState& cs, uint16_t snapshot) const;
    void ack_one(ClientState& cs, uint16_t id);

    const Schema& schema_;
    ReplicationWriterConfig config_;
    EntityId next_id_ = 1;
    // Entities live in slots, so a snapshot walks contiguous memory. Slots are
    // reused after a destroy, entity ids are not.
    std::vector<Entity> slots_;
    std::vector<uint32_t> free_slots_;
    std::unordered_map<EntityId, uint32_t> slot_of_;
    std::vector<ClientState> clients_;
    std::array<uint8_t, kMaxMessageSize> buffer_{};
    std::vector<std::pair<ClientEntity*, const Entity*>> candidates_;  // scratch, reused per snapshot
    ReplicationWriterStats stats_;
};

struct ReplicationReaderConfig {
    size_t max_entities = 65536;
};

struct ReplicationReaderStats {
    uint64_t snapshots_applied = 0;
    uint64_t snapshots_rejected = 0;  // malformed or inconsistent
    uint64_t snapshots_stale = 0;     // older than one already applied, or a duplicate
};

class ReplicationReader {
public:
    struct View {
        uint8_t type = 0;
        uint32_t tick = 0;  // tick of the snapshot that last changed this entity
        std::span<const uint8_t> data;
    };

    explicit ReplicationReader(const Schema& schema, const ReplicationReaderConfig& config = {});

    // Applies a snapshot. Returns true if applied. A snapshot is applied
    // completely or not at all: if any part of it is malformed, or a delta
    // refers to a state this client no longer holds, nothing changes and the
    // snapshot is not acknowledged (so the server keeps sending from what is
    // confirmed).
    bool apply(std::span<const uint8_t> snapshot);

    // Writes the ack for the snapshots applied so far into `out` (at least 7
    // bytes). Returns the length, or 0 if no snapshot has been applied.
    size_t make_ack(std::span<uint8_t> out) const;

    std::optional<View> find(EntityId id) const;
    size_t entity_count() const { return entities_.size(); }
    // Calls fn(id, view) for every entity, in id order.
    void for_each(const std::function<void(EntityId, const View&)>& fn) const;
    // Tick of the newest applied snapshot, 0 if none.
    uint32_t latest_tick() const { return latest_tick_; }

    const ReplicationReaderStats& stats() const { return stats_; }

private:
    struct Version {
        uint16_t snapshot = 0;
        std::vector<uint8_t> data;
    };
    struct Known {
        uint8_t type = 0;
        uint32_t tick = 0;
        std::deque<Version> versions;  // oldest first; the last one is current
    };

    const Schema& schema_;
    ReplicationReaderConfig config_;
    std::map<EntityId, Known> entities_;
    bool have_any_ = false;
    uint16_t latest_snapshot_ = 0;
    uint32_t latest_tick_ = 0;
    SequenceBuffer<char, 128> applied_;
    ReplicationReaderStats stats_;
};

}  // namespace gorgo::net
