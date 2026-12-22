# Gorgo network layer

Gorgo is one shared world played through several different games at once: a
shooter, a real-time strategy game, a turn-based tactics game, an economy game.
The network layer has to serve all of them from one source of truth. This
document says how, what is built so far, and what comes next.

## Decisions

| Decision | Choice | Why |
|---|---|---|
| Authority | One dedicated server owns the world. Clients send intents, never state. | Four genres touch the same units. Only one place can decide what happened. It also makes cheating far harder. |
| Synchronisation model | Server snapshots plus client prediction, not lockstep. | Lockstep (Age of Empires) needs every client to simulate everything in step at the speed of the slowest one. That cannot work with a shooter in the same world. |
| Language | C++20 for the server and the shared simulation. | The person's choice, for control over performance. The same code can run inside the Godot client through GDExtension for prediction. |
| Engine | Godot as the client front end only: rendering, audio, input, UI. | The network layer and simulation are ours. The engine's own multiplayer system is not used. |
| Transport | Our own protocol on plain UDP. | TCP stalls every message behind a lost packet, which is fatal for a shooter. Owning the protocol lets each genre get the delivery rules it needs. |

## How one world serves four genres

Every client talks to the same server over the same protocol. What differs is
the *profile* each client gets:

| Genre | Sends to server | Receives | Rate |
|---|---|---|---|
| Shooter | Inputs every tick (unreliable sequenced) | Snapshots of nearby entities, own-player corrections | 60 Hz |
| RTS | Orders (reliable) | Snapshots of everything its fog of war reveals | 20 Hz |
| Tactics | Discrete actions (reliable) | Events and state of its squad's area | 10 Hz |
| Economy | Build and trade decisions (reliable) | Economy state, events | 10 Hz |

Per-client send rates already exist (`Server::set_send_rate`). Snapshots,
interest management and prediction are later passes (see the roadmap).

Interest management is also the anti-cheat rule: a client is only ever sent
what its faction can see. You cannot wallhack data you never received.

## What pass 1 built (`net/`)

The transport and reliability layer. It has no game knowledge.

- **Packet envelope.** Every packet carries a CRC-32 over the protocol id and
  its contents. The id itself is never sent, so mismatched builds and
  corrupted packets are dropped before any parsing. The one exception is a
  connection request of another version, which is answered with a
  `VersionNotice` (see [features/joining.md](features/joining.md)).
- **Bounds-checked parsing.** All decoding goes through `ByteReader`, which
  cannot read out of bounds. A packet is parsed completely before any of it
  is applied, so a malformed packet has no effect at all.
- **Handshake.** Request, challenge, response, accepted. The challenge token is
  a SipHash of the client's address, so the server keeps no state for
  unverified clients, and spoofed addresses cannot connect. Requests are padded
  so the server's replies are never larger, which means it cannot be abused to
  amplify a flood.
- **Sessions.** Every packet after the handshake carries a 64-bit session id.
  Forged disconnects and injected packets without it are ignored.
- **Acks and RTT.** Each packet acknowledges the peer's latest 33 packets. The
  round-trip time is smoothed the same way TCP does it (RFC 6298), and it
  drives the resend timeout.
- **Channels.** Reliable (in order, exactly once), unreliable, and unreliable
  sequenced (newest only). Channels are configured per game, and both ends use
  the same list. Each channel has a priority (see pass 2).
- **Timeouts and disconnects.** Both sides time out after 10 s of silence.
  Disconnects are sent three times, because they are not acknowledged. A client
  that restarts on the same address replaces its old session.
- **Transports.** The protocol talks to a `Transport` interface: real UDP
  (IPv4 and IPv6, Windows and POSIX), an in-memory network for tests, and a
  `LinkConditioner` that adds seeded latency, jitter, loss and duplication.

All time is passed in by the caller. The library never reads a clock, so every
test is deterministic and can simulate minutes of play in milliseconds.

## What pass 2 added

- **Channel priorities.** Each channel has a priority. When several have data
  waiting, packet space is shared in proportion to priority, using an
  accumulator: every packet each waiting channel adds its priority to its
  score, and the highest score is packed first, then resets. So a flood on one
  channel (for example a big reliable transfer) cannot starve another, and a
  priority 3 channel gets about three times the space of a priority 1 channel.
- **Bandwidth limit.** `max_bytes_per_second` per connection, enforced with a
  token bucket that holds at most 0.1 s of budget, so bursts stay small. The
  limit counts everything on the wire, including headers. Packets that carry
  only acks still go out, and their cost is charged against the next messages.
  `Server::set_bandwidth` changes it per client while connected, so a strategy
  client can be given a lower ceiling than a shooter client.
- **Large reliable messages.** Up to 256 KB. They are split into 1 KB fragments,
  each sent as an ordinary reliable message with its own id, so loss, resend
  and ordering come for free. The receiver joins them, and rejects anything
  inconsistent (skipped or out-of-range fragments, a short fragment in the
  middle, a message inside a message) by failing the connection. A message is
  only accepted if all its fragments fit in the send window at once, so a large
  send either queues completely or not at all.
- **Handshake flood limit.** The server answers at most 1,000 handshake replies
  per second (configurable), across all addresses. A flood of fake requests can
  no longer make the server spend unbounded CPU and bandwidth replying to them,
  and real clients, which retry, still get through.
- **Config validation.** Bad channel lists, priorities and limits throw at
  startup instead of misbehaving mid-match.
- **Benchmark.** `gorgo_net_bench [clients] [seconds] [hz]` runs the real server
  and clients in one process over the in-memory network with game-shaped
  traffic.

Numbers on one core of the build machine (Release, GCC 13, 60 Hz, each client
sends 24-byte inputs 60 times a second and receives 300-byte snapshots 60 times
a second):

| Clients | Server CPU per tick (mean / p99) | Share of a 16.7 ms tick |
|---|---|---|
| 8 | 9 / 21 us | 0.1% |
| 64 | 91 / 134 us | 0.5% |
| 256 | 627 / 1,037 us | 3.8% |

Each client costs about 20 kB/s down and 3 kB/s up in this scenario. The
snapshots themselves are 18 kB/s of that, so headers and acks add under 10%. The benchmark does not
include the operating system's socket calls, which will add to the real cost
per packet. Measuring those means running the benchmark over real UDP, which is
left for a later pass.

## What pass 3 added: replication

Everything above moves bytes. Replication decides which bytes: it keeps each
client's picture of the world in step with the server's, for as little
bandwidth as possible. It knows nothing about game rules. The world is a set
of entities, each with an id, a type, and a fixed-size block of state bytes
whose size comes from a `Schema` shared by server and client. What the bytes
mean is up to each game. (`net/include/gorgo/net/replication.h` has the wire
format and the full rules.)

- **Snapshots per client.** The server builds a separate snapshot for each
  client every tick it chooses to send one, from what that client can see and
  what that client is known to have.
- **Deltas against confirmed state.** Snapshots travel on an unreliable
  sequenced channel, and a lost one is never resent. The client acknowledges
  what it applied (7 bytes). For each entity the server remembers the last
  state the client confirmed and sends only the bytes that differ from it. If
  nothing is confirmed, or the client might no longer hold the confirmed
  state, it sends the whole thing. Since the server never assumes delivery, a
  burst of loss costs a little bandwidth and never causes drift.
- **Interest management.** The game supplies a function saying whether a client
  may see an entity. Entities that are not visible are never sent, so fog of
  war cannot be cheated by reading memory or the wire. When an entity leaves a
  client's view or is destroyed, a removal is repeated in every snapshot until
  one carrying it is acknowledged.
- **Byte budget with fairness.** A snapshot has a size cap (default 1000
  bytes). When more changed than fits, the entities that have waited longest
  go first, weighted by a per-type priority, so nothing starves and urgent
  types stay fresher.
- **All or nothing on the client.** A snapshot is parsed completely before any
  of it is applied. If any part is malformed, or refers to a state the client
  does not hold, nothing changes and it is not acknowledged.

Bugs the tests caught while building this, now covered by their own tests:

1. The first version only allowed a delta if the confirmed state was less than
   16 snapshots old. An entity that sat still for a quarter of a second then
   got its whole state resent for a one-byte change. The real limit is how many
   newer versions the client may have received, so that is what is counted now.
   In the lossy end-to-end test, full updates dropped from 23,637 to 840, and
   bytes sent fell by 40%.
2. A late acknowledgement for an old removal could cancel a newer removal of the
   same entity, leaving a hidden entity on the client forever.
3. A late acknowledgement from before an entity left could become the base of
   its next delta, which the client could not apply.

Numbers (Release, one core, 60 Hz; each client sees about a quarter of the
world; 10% of entities change each tick):

| Entities | Clients | Server: build every client's snapshot | Snapshot size |
|---|---|---|---|
| 1,000 | 4 | 63 us (0.4% of a tick) | 563 bytes |
| 5,000 | 8 | 1.1 ms (6.7%) | 995 bytes (at the cap) |
| 20,000 | 8 | 2.9 ms (17.5%) | 999 bytes (at the cap) |

Where snapshots are at the cap, the world changes faster than a client can be
told, and the priority rules decide who is told first. Applying a snapshot on
the client takes 15 to 100 us.

The cost grows with entities times clients (the server visits every entity for
every client), so 5,000 entities with 64 clients costs 15 ms, which is too
slow, but a game of this kind has a handful of players. If it ever matters,
the next steps are a spatial grid so a client only visits entities near its
view, and building clients' snapshots on several threads (they share nothing
but read-only world data).

## How we know it works

`net/tests` runs on every push. CI covers Linux (GCC with AddressSanitizer and
UndefinedBehaviorSanitizer, and Clang), macOS and Windows (MSVC).

- **Stress.** Four clients exchange 3,000 reliable messages each way with 25%
  loss, 80 ms latency, ±40 ms jitter and 5% duplication, with unreliable
  traffic alongside. Every message must arrive intact, exactly once, in order,
  and no connection may drop.
- **Wraparound.** 70,000 reliable messages over a lossy link, so both 16-bit
  counters wrap.
- **Large messages.** Messages from 1 KB up to the 256 KB maximum, including
  every size boundary, cross a 15-20% loss link in both directions intact. Each
  kind of broken fragment sequence is rejected.
- **Priorities and limits.** The 3:1 split between channels holds within a
  tolerance, a reliable flood leaves an unreliable channel its share, the
  bandwidth limit is never exceeded over 10 s, and a 20,000-packet handshake
  flood is cut to about 1,000 replies.
- **Fuzzing.** Random bytes into the parser, mutated real traffic injected into
  live connections (with correct checksums, so it reaches the parsers), and
  random packets of every type. A bystander client must stay connected.
- **Replication.** Three clients with different views of a changing world (edits,
  spawns, destroys, entities moving in and out of view) over 30% loss with
  reordering. At every step, whatever a client holds for an entity must equal
  exactly what the server had for that entity at the tick the client says it is
  from. After the world freezes, every client must match the server exactly.
  The same is repeated end to end over a real `Server`/`Client` pair, plus
  garbage in both directions, budgets, priorities, and each rule above in a
  hand-built scenario.
- **Handshake.** Connects through 50% loss each way, across 20 seeds.
  Server-full, connect timeouts, link death, spoofing and restarts are all covered.
- **Real sockets.** Loopback over UDP for IPv4, and IPv6 where available.

The tests were checked by breaking the code on purpose (removing resends,
duplicate filtering and whole-packet validation) and confirming they fail.

Build and run:

```
cmake -S net -B build -DGORGO_NET_SANITIZE=ON
cmake --build build
./build/gorgo_net_tests            # or pass a name filter
```

## Known limits

These are deliberate, and each one belongs to a later pass:

1. **No encryption.** Sessions stop off-path attackers, but anyone on the path
   can read and change traffic. Pass 5 decides on encryption, which probably
   means libsodium with keys exchanged by a matchmaking service.
2. **Messages are copied into `std::vector`.** This is simple and correct.
   The benchmark shows the server is nowhere near CPU-bound at 256 clients, so
   pooled buffers wait until a measurement says they matter.
3. **Send rates are clamped to 10-128 Hz.** Acks cover 33 packets, so neither
   side may send more than 33 packets for every one it receives.
4. **Replication visits every entity for every client.** See the numbers above.
5. **Entity state is a fixed-size block of bytes per type**, up to 128 bytes.
   Fields that change independently should be split into separate entities or
   types, or they will be sent together.
6. **The bandwidth limit does not adapt.** It is a fixed number set by the
   application. Congestion-aware throttling from the measured loss and RTT is
   a possible later addition.
7. **Reliable messages share one window per channel.** A very large transfer
   delays other messages on the same channel (not other channels). Give bulk
   transfers their own channel.
8. **The benchmarks run in memory.** They measure our code, not the sockets.

## Roadmap

- **Pass 2: transport hardening.** Done.
- **Pass 3: replication.** Done: snapshots, deltas, interest, budgets.
- **Pass 4: playing it.** What the client does with snapshots and how input
  gets back: interpolation, shooter-style client prediction with reconciliation,
  server-side rewind for hit checks, command streams for RTS orders, and turn
  actions for tactics. These need decisions about the games themselves (how the
  turn-based player shares time with the shooter), so they are best done
  against a first playable prototype.
- **Pass 5: production concerns.** Encryption and authentication, rejoining a
  match after a drop, recording and replaying matches, and soak tests with bot
  clients over real networks.

## Wandering monsters (entity type 7)

`game/monsters.h` `MonsterHost` plans the roster from a map's `monsters[]` with `world/wander` and the match seed (the `seed` in Welcome). Each monster is a replicated entity of type 7 (`MonsterState`, 16 bytes: x/y cm, 16-bit heading, agent id, mode, flags, kind), upserted every sim tick from a 20 Hz time `tick*20/tick_hz`, and filtered by the normal interest rules (Spartan view around the hero, Theban fog). Because the seed is public and the paths are pure functions of it, clients can predict them and treat snapshots as correction. The monster map must share the sim map's coordinate frame; the prototype server has no layered map, so lairs there roam without a ground mask (the client does the same for grid maps). Start with `gorgo_server --monsters maps/<name>/map.json --behavior-dir assets/behavior`. Live demo: `game/tools/live_wander.sh <build-dir> <godot> <out-dir>`.

### Aggro, chase, return and damage

`GameServer::step_monsters()` runs after each sim tick, only while the match runs. Targets are living Spartan heroes without respawn protection and Theban units (not buildings). Each 20 Hz tick `MonsterHost::step()` moves every monster by the behaviour data: a routed monster runs `wander::Agent`, a lair monster the same machine around its lair schedule (never leaving its ground mask), an anchored one stands. Patrol enters chase inside `aggro_m` of the nearest target; chase turns to return beyond `leash_m` from the target or `tether_m` from the schedule point; return re-aggroes inside `reaggro_m`, and snaps back onto the pure patrol path within 1 m of the schedule point, where clients predict it again.

A monster in chase (an anchored one: anything within `attack.range_m`) with a target within `range_m` (+1 m) starts a swing (`windup_s`, flag bit1 of `MonsterState.flags` while it runs). When the wind-up ends the hit lands only if the target is still within range + 3 m (stepping away dodges), for `attack.damage` HP (`--monster-damage-pct` scales it; a hero has 100 HP, units less), then `cooldown_s` passes. Hits go through `Sim::hurt_hero` and `Sim::hurt_unit`, so respawn rules and kill events are the sim's own. `attack.kind` picks the strike, all aimed at the target's direction when the wind-up *starts* (moving out of it dodges; the swing flag shows the wind-up):
- melee: hits the chosen target if it is still within `range_m` + 3 m.
- ranged: a projectile (entity type 8, `AttackFxState`, 24 m/s, 1 m hit radius, flies range + 3 m, stops at terrain that blocks sight, i.e. blocked tiles but not water) along the locked line; it hits the first target it touches.
- breath: a 30 degree cone `range_m` long hits every target inside it with a clear line (no blocked terrain between) at the end of the wind-up.
- stomp: every target within `range_m` of the monster at the end of the wind-up.
- charge: starts from up to 2 x `range_m` away; after the wind-up the monster dashes along the locked line 2.5 x `range_m` at 14 m/s and hits each target it brushes (within 2 m) once; it stops at blocked tiles.
- none never strikes. Anchored monsters (no legs) use the same rules; an anchored charge degrades to melee.
Ranged, breath and stomp monsters stop closing in at 70% of their range instead of at `melee_m`. Cones, rings and streaks are replicated for half a second, projectiles until they hit or run out of range.

A chase that has lasted 20 s is given up: the monster walks home and ignores every target for 10 s (`MonsterHost::kMaxChaseTicks/kEvadeTicks`), so one monster cannot farm a hero forever or be kited across the map. Hits are applied before the sim tick, so a unit a monster kills is swept out by that same tick.

The server hands its sim map to the `MonsterHost` (`set_map`), so these checks use the sim's own terrain (the prototype maps have no height field, only blocked tiles). `--monster-kleos-pct N` scales the Kleos Thebes earns when a monster kills a hero (default 100); see docs/monster-design-calls.md.
