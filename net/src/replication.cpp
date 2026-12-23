#include "gorgo/net/replication.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <unordered_set>

#include "gorgo/net/byte_stream.h"

namespace gorgo::net {

namespace {

constexpr uint8_t kKindSnapshot = 1;
constexpr uint8_t kKindAck = 2;
constexpr uint8_t kFlagFull = 0x01;

// A snapshot not acknowledged after this many newer ones is assumed lost.
constexpr uint16_t kLossHorizon = 64;
static_assert(kLossHorizon <= 128, "the acked_ids window must cover the loss horizon");

constexpr size_t kSnapshotHeader = 1 + 2 + 4 + 1;  // kind, id, tick, removed_count
constexpr size_t kUpdateCountSize = 2;
constexpr size_t kAckSize = 1 + 2 + 4;
// Smallest possible update: id, flags, base id, one mask byte, one changed byte.
constexpr size_t kMinUpdateSize = 4 + 1 + 2 + 1 + 1;

size_t mask_bytes(size_t size) { return (size + 7) / 8; }

}  // namespace

// ---- Schema ----------------------------------------------------------------

bool Schema::add(uint8_t type, size_t size, double priority) {
    if (sizes_[type] != 0 || size == 0 || size > kMaxEntityStateSize) return false;
    if (!(priority > 0.0) || !std::isfinite(priority)) return false;
    sizes_[type] = uint16_t(size);
    priorities_[type] = priority;
    return true;
}

// ---- ReplicationWriter -----------------------------------------------------

ReplicationWriter::ReplicationWriter(const Schema& schema, const ReplicationWriterConfig& config)
    : schema_(schema), config_(config) {
    config_.max_snapshot_bytes = std::clamp<size_t>(config_.max_snapshot_bytes, kSnapshotHeader + kUpdateCountSize + 16, kMaxMessageSize);
}

std::optional<EntityId> ReplicationWriter::spawn(uint8_t type, std::span<const uint8_t> initial, uint32_t tag) {
    if (next_id_ == 0) return std::nullopt;  // ids exhausted
    return spawn_as(next_id_, type, initial, tag);
}

std::optional<EntityId> ReplicationWriter::spawn_as(EntityId id, uint8_t type, std::span<const uint8_t> initial, uint32_t tag) {
    if (schema_.size_of(type) == 0 || initial.size() != schema_.size_of(type)) return std::nullopt;
    if (slot_of_.size() >= config_.max_entities) return std::nullopt;
    if (id == 0 || id < next_id_) return std::nullopt;  // never reused; 0 is never handed out
    next_id_ = id + 1;  // wraps to 0 after the last id, which spawn() treats as exhausted
    uint32_t slot;
    if (!free_slots_.empty()) {
        slot = free_slots_.back();
        free_slots_.pop_back();
    } else {
        slot = uint32_t(slots_.size());
        slots_.emplace_back();
    }
    Entity& e = slots_[slot];
    e.info = EntityInfo{id, type, tag};
    e.data.assign(initial.begin(), initial.end());
    slot_of_[id] = slot;
    return id;
}

bool ReplicationWriter::destroy(EntityId id) {
    auto it = slot_of_.find(id);
    if (it == slot_of_.end()) return false;
    slots_[it->second].info = EntityInfo{};
    free_slots_.push_back(it->second);
    slot_of_.erase(it);
    return true;
}

std::span<uint8_t> ReplicationWriter::state(EntityId id) {
    auto it = slot_of_.find(id);
    return it == slot_of_.end() ? std::span<uint8_t>{} : std::span<uint8_t>(slots_[it->second].data);
}

const EntityInfo* ReplicationWriter::info(EntityId id) const {
    auto it = slot_of_.find(id);
    return it == slot_of_.end() ? nullptr : &slots_[it->second].info;
}

void ReplicationWriter::set_tag(EntityId id, uint32_t tag) {
    if (auto it = slot_of_.find(id); it != slot_of_.end()) slots_[it->second].info.tag = tag;
}

void ReplicationWriter::add_client(uint16_t client) {
    if (clients_.size() <= client) clients_.resize(size_t(client) + 1);
    clients_[client] = ClientState{};
    clients_[client].active = true;
}

void ReplicationWriter::remove_client(uint16_t client) {
    if (client < clients_.size()) clients_[client] = ClientState{};
}

ReplicationWriter::ClientState* ReplicationWriter::client_state(uint16_t client) {
    return client < clients_.size() && clients_[client].active ? &clients_[client] : nullptr;
}

ReplicationWriter::Status ReplicationWriter::status_of(const ClientState& cs, uint16_t snapshot) const {
    if (cs.acked_ids.contains(snapshot)) return Status::Acked;
    if (seq_distance(snapshot, cs.next_snapshot_id) > kLossHorizon) return Status::Lost;
    // The client has confirmed something newer without confirming this one.
    if (cs.have_ack && seq_less(snapshot, cs.latest_ack)) return Status::Lost;
    return Status::Pending;
}

std::span<const uint8_t> ReplicationWriter::build_snapshot(uint16_t client, uint32_t tick, const InterestFn& interest) {
    ClientState* cs = client_state(client);
    if (!cs) return {};
    const uint16_t sid = cs->next_snapshot_id++;
    Record* record = cs->sent.insert(sid);
    if (!record) return {};  // cannot happen: sid is always the newest

    // 1. Work out what this client can see now, and what it must forget.
    candidates_.clear();
    if (cs->table.size() < slots_.size()) cs->table.resize(slots_.size());
    for (size_t slot = 0; slot < slots_.size(); ++slot) {
        const Entity& entity = slots_[slot];
        ClientEntity& ce = cs->table[slot];
        const EntityId id = entity.info.id;  // 0 for a free slot
        const bool present = ce.id != 0 && ce.id == id;
        if (ce.id != 0 && ce.id != id) {
            // The entity this record was for has been destroyed.
            if (ce.has_sent) cs->pending_removals.push_back({ce.id, sid});
            ce = ClientEntity{};
        }
        if (id == 0) continue;
        const bool visible = !interest || interest(client, entity.info);
        if (!visible) {
            if (present) {
                if (ce.has_sent) cs->pending_removals.push_back({id, sid});
                ce = ClientEntity{};
            }
            continue;
        }
        if (!present) {
            // New to this client (or back in view). Any removal still being
            // repeated for it is cancelled: the full state we send now
            // supersedes it, and a stale removal arriving alongside a delta
            // later would make the client drop an entity it should keep.
            if (!cs->pending_removals.empty())
                std::erase_if(cs->pending_removals, [id](const auto& pr) { return pr.id == id; });
            ce = ClientEntity{};
            ce.id = id;
            ce.created_at = sid;
        } else if (seq_distance(ce.created_at, sid) > kLossHorizon) {
            // Keep it just behind every snapshot an ack can still name. Left at the real creation, it would look newer
            // than them once the 16-bit ids had gone half way round, and no ack for this entity would ever count again.
            ce.created_at = uint16_t(sid - kLossHorizon);
        }

        bool dirty = true;
        if (ce.has_sent && ce.last_sent_data == entity.data) {
            const Status st = status_of(*cs, ce.last_sent_snapshot);
            dirty = st == Status::Lost;  // identical and confirmed or in flight: nothing to say
        }
        if (dirty) {
            ce.accumulator += schema_.priority_of(entity.info.type);
            candidates_.emplace_back(&ce, &entity);
        } else {
            ce.accumulator = 0.0;
        }
    }

    // 2. Header and removals.
    ByteWriter w(std::span<uint8_t>(buffer_.data(), config_.max_snapshot_bytes));
    w.u8(kKindSnapshot);
    w.u16(sid);
    w.u32(tick);
    const size_t removal_count = std::min(cs->pending_removals.size(), kMaxRemovalsPerSnapshot);
    w.u8(uint8_t(removal_count));
    for (size_t i = 0; i < removal_count; ++i) {
        w.u32(cs->pending_removals[i].id);
        record->removals.push_back(cs->pending_removals[i].id);
    }
    stats_.removals_sent += removal_count;
    const size_t count_at = w.size();
    w.u16(0);

    // 3. Updates, most overdue first, as many as fit. Candidates are ordered
    // in chunks: an update is at least kMinUpdateSize bytes, so only about
    // budget / kMinUpdateSize of them can possibly fit, and sorting the whole
    // list for that would be wasted work.
    const auto more_overdue = [](const auto& a, const auto& b) {
        if (a.first->accumulator != b.first->accumulator) return a.first->accumulator > b.first->accumulator;
        return a.second->info.id < b.second->info.id;
    };
    const size_t chunk = w.remaining() / kMinUpdateSize + 8;
    uint16_t update_count = 0;
    for (size_t pos = 0; pos < candidates_.size() && w.remaining() >= kMinUpdateSize;) {
        const size_t end = std::min(candidates_.size(), pos + chunk);
        std::partial_sort(candidates_.begin() + long(pos), candidates_.begin() + long(end), candidates_.end(), more_overdue);
        for (; pos < end; ++pos) {
            ClientEntity& ce = *candidates_[pos].first;
            const Entity& entity = *candidates_[pos].second;
            const size_t size = entity.data.size();

            const size_t full_size = 4 + 1 + 1 + size;
            size_t delta_size = SIZE_MAX;
            std::array<uint8_t, kMaxEntityStateSize / 8> mask{};
            size_t changed = 0;
            // How many newer states than the confirmed one may have reached the client.
            size_t newer_sent = 0;
            for (size_t k = 0; k < ce.recent_count; ++k) newer_sent += seq_greater(ce.recent_sent[k], ce.acked_snapshot) ? 1 : 0;
            const bool base_usable = ce.has_acked && newer_sent < kReplicationHistory && ce.acked_data.size() == size;
            if (base_usable) {
                for (size_t i = 0; i < size; ++i) {
                    if (entity.data[i] != ce.acked_data[i]) {
                        mask[i / 8] |= uint8_t(1u << (i % 8));
                        ++changed;
                    }
                }
                delta_size = 4 + 1 + 2 + mask_bytes(size) + changed;
            }
            const bool use_delta = delta_size < full_size;
            const size_t need = use_delta ? delta_size : full_size;
            if (need > w.remaining() || update_count == UINT16_MAX) {
                ++stats_.skipped_for_budget;
                continue;
            }

            w.u32(entity.info.id);
            if (use_delta) {
                w.u8(0);
                w.u16(ce.acked_snapshot);
                w.bytes(std::span<const uint8_t>(mask.data(), mask_bytes(size)));
                for (size_t i = 0; i < size; ++i)
                    if (mask[i / 8] & (1u << (i % 8))) w.u8(entity.data[i]);
                ++stats_.delta_updates;
            } else {
                w.u8(kFlagFull);
                w.u8(entity.info.type);
                w.bytes(entity.data);
                ++stats_.full_updates;
            }
            ++update_count;
            ce.has_sent = true;
            ce.last_sent_snapshot = sid;
            if (ce.recent_count == kReplicationHistory) {
                std::copy(ce.recent_sent.begin() + 1, ce.recent_sent.end(), ce.recent_sent.begin());
                --ce.recent_count;
            }
            ce.recent_sent[ce.recent_count++] = sid;
            ce.last_sent_data = entity.data;
            ce.accumulator = 0.0;
            record->updates.emplace_back(entity.info.id, entity.data);
        }
    }
    w.patch_u16(count_at, update_count);
    ++stats_.snapshots;
    stats_.bytes += w.size();
    return w.ok() ? w.written() : std::span<const uint8_t>{};
}

bool ReplicationWriter::on_ack(uint16_t client, std::span<const uint8_t> ack) {
    ClientState* cs = client_state(client);
    if (!cs) return false;
    ByteReader r(ack);
    if (r.u8() != kKindAck) return false;
    const uint16_t latest = r.u16();
    const uint32_t mask = r.u32();
    if (!r.at_end()) return false;
    // It must acknowledge something we sent: not the future, and not so far
    // back that we no longer remember it.
    const uint16_t age = seq_distance(latest, cs->next_snapshot_id);
    if (age == 0 || age > 32768) return false;

    ack_one(*cs, latest);
    for (uint16_t i = 0; i < 32; ++i)
        if (mask & (1u << i)) ack_one(*cs, uint16_t(latest - 1 - i));
    return true;
}

void ReplicationWriter::ack_one(ClientState& cs, uint16_t id) {
    const uint16_t age = seq_distance(id, cs.next_snapshot_id);
    if (age == 0 || age > kLossHorizon) return;  // future, or too old to matter
    if (cs.acked_ids.contains(id)) return;
    if (!cs.acked_ids.insert(id)) return;
    if (!cs.have_ack || seq_greater(id, cs.latest_ack)) {
        cs.have_ack = true;
        cs.latest_ack = id;
    }

    Record* record = cs.sent.find(id);
    if (!record) return;
    for (auto& [entity_id, data] : record->updates) {
        auto slot = slot_of_.find(entity_id);
        if (slot == slot_of_.end() || slot->second >= cs.table.size()) continue;  // destroyed since
        ClientEntity& ce = cs.table[slot->second];
        if (ce.id != entity_id) continue;  // no longer in this client's view
        // An ack for a snapshot from before this entity's current incarnation
        // says nothing about what the client holds now.
        if (seq_less(id, ce.created_at)) continue;
        if (ce.has_acked && !seq_greater(id, ce.acked_snapshot)) continue;
        ce.has_acked = true;
        ce.acked_snapshot = id;
        ce.acked_data = data;
    }
    // Acknowledging this snapshot confirms the removals queued up to it. One
    // queued later for the same entity (it came back and left again) is a
    // different removal, and stays until a snapshot carrying it is acknowledged.
    for (EntityId removed : record->removals) {
        std::erase_if(cs.pending_removals, [&](const ClientState::PendingRemoval& pr) {
            return pr.id == removed && !seq_greater(pr.queued_at, id);
        });
    }
}

// ---- ReplicationReader -----------------------------------------------------

ReplicationReader::ReplicationReader(const Schema& schema, const ReplicationReaderConfig& config)
    : schema_(schema), config_(config) {}

bool ReplicationReader::apply(std::span<const uint8_t> snapshot) {
    ByteReader r(snapshot);
    auto reject = [this] {
        ++stats_.snapshots_rejected;
        return false;
    };

    if (r.u8() != kKindSnapshot) return reject();
    const uint16_t sid = r.u16();
    const uint32_t tick = r.u32();
    const uint8_t removed_count = r.u8();
    if (!r.ok() || removed_count > kMaxRemovalsPerSnapshot) return reject();

    if (have_any_ && !seq_greater(sid, latest_snapshot_)) {
        ++stats_.snapshots_stale;
        return false;
    }

    std::vector<EntityId> removed;
    removed.reserve(removed_count);
    for (uint8_t i = 0; i < removed_count; ++i) removed.push_back(r.u32());
    const uint16_t update_count = r.u16();
    if (!r.ok()) return reject();

    // Parse and resolve everything first. Nothing is changed until the whole
    // snapshot is known to be good.
    struct Staged {
        EntityId id;
        uint8_t type;
        bool is_new;
        std::vector<uint8_t> data;
    };
    std::vector<Staged> staged;
    staged.reserve(std::min<size_t>(update_count, 256));
    std::unordered_set<EntityId> seen;
    size_t new_entities = 0;

    for (uint16_t i = 0; i < update_count; ++i) {
        const EntityId id = r.u32();
        const uint8_t flags = r.u8();
        if (!r.ok() || (flags & ~kFlagFull) != 0 || id == 0 || !seen.insert(id).second) return reject();
        if (std::find(removed.begin(), removed.end(), id) != removed.end()) return reject();

        if (flags & kFlagFull) {
            const uint8_t type = r.u8();
            const size_t size = schema_.size_of(type);
            if (!r.ok() || size == 0) return reject();
            auto bytes = r.bytes(size);
            if (!r.ok()) return reject();
            const bool is_new = !entities_.contains(id);
            if (is_new) ++new_entities;
            staged.push_back(Staged{id, type, is_new, std::vector<uint8_t>(bytes.begin(), bytes.end())});
        } else {
            const uint16_t base = r.u16();
            if (!r.ok()) return reject();
            auto it = entities_.find(id);
            if (it == entities_.end()) return reject();  // a delta for something we do not have
            const Known& known = it->second;
            const Version* base_version = nullptr;
            for (const Version& v : known.versions)
                if (v.snapshot == base) base_version = &v;
            if (!base_version) return reject();  // the state it was cut against is gone
            const size_t size = base_version->data.size();
            auto mask = r.bytes(mask_bytes(size));
            if (!r.ok()) return reject();
            std::vector<uint8_t> data = base_version->data;
            for (size_t b = 0; b < mask.size() * 8; ++b) {
                if (!(mask[b / 8] & (1u << (b % 8)))) continue;
                if (b >= size) return reject();  // a bit beyond the end of the state
                data[b] = r.u8();
            }
            if (!r.ok()) return reject();
            staged.push_back(Staged{id, known.type, false, std::move(data)});
        }
    }
    if (!r.at_end()) return reject();

    size_t removed_known = 0;
    for (EntityId id : removed) removed_known += entities_.contains(id) ? 1 : 0;
    if (entities_.size() - removed_known + new_entities > config_.max_entities) return reject();

    // Commit.
    for (EntityId id : removed) entities_.erase(id);
    for (Staged& s : staged) {
        Known& k = entities_[s.id];
        if (s.is_new) k = Known{};
        k.type = s.type;
        k.tick = tick;
        k.versions.push_back(Version{sid, std::move(s.data)});
        while (k.versions.size() > kReplicationHistory) k.versions.pop_front();
    }
    have_any_ = true;
    latest_snapshot_ = sid;
    latest_tick_ = tick;
    applied_.insert(sid);
    ++stats_.snapshots_applied;
    return true;
}

size_t ReplicationReader::make_ack(std::span<uint8_t> out) const {
    if (!have_any_ || out.size() < kAckSize) return 0;
    uint32_t mask = 0;
    for (uint16_t i = 0; i < 32; ++i)
        if (applied_.contains(uint16_t(latest_snapshot_ - 1 - i))) mask |= (1u << i);
    ByteWriter w(out);
    w.u8(kKindAck);
    w.u16(latest_snapshot_);
    w.u32(mask);
    return w.size();
}

std::optional<ReplicationReader::View> ReplicationReader::find(EntityId id) const {
    auto it = entities_.find(id);
    if (it == entities_.end()) return std::nullopt;
    const Known& k = it->second;
    return View{k.type, k.tick, k.versions.back().data};
}

void ReplicationReader::for_each(const std::function<void(EntityId, const View&)>& fn) const {
    for (const auto& [id, k] : entities_) fn(id, View{k.type, k.tick, k.versions.back().data});
}

}  // namespace gorgo::net
