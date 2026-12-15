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
  corrupted packets are dropped before any parsing.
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
   can read and change traffic. Pass 4 decides on encryption, which probably
   means libsodium with keys exchanged by a matchmaking service.
2. **Messages are copied into `std::vector`.** This is simple and correct.
   The benchmark shows the server is nowhere near CPU-bound at 256 clients, so
   pooled buffers wait until a measurement says they matter.
3. **Send rates are clamped to 10-128 Hz.** Acks cover 33 packets, so neither
   side may send more than 33 packets for every one it receives.
4. **The bandwidth limit does not adapt.** It is a fixed number set by the
   application. Congestion-aware throttling from the measured loss and RTT is
   a possible later addition.
5. **Reliable messages share one window per channel.** A very large transfer
   delays other messages on the same channel (not other channels). Give bulk
   transfers their own channel.
6. **The benchmark runs in memory.** It measures our code, not the sockets.

## Roadmap

- **Pass 2: transport hardening.** Done: see above.
- **Pass 3: replication.** A shared world model, delta-compressed snapshots
  acknowledged per client (the Quake 3 model), and interest management per
  faction. Each genre gets its own profile: shooter prediction and lag
  compensation (server rewind for hit checks), RTS order streams, and
  turn-action validation for tactics.
- **Pass 4: production concerns.** Encryption and authentication, rejoining a
  match after a drop, recording and replaying matches from the command log,
  and soak tests with bot clients over real networks.
