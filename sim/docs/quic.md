# quic module (netlab::quic) - QUIC on picoquic, over our UDP, on our kernel's time

Library `netlab_quic` (issue #298). Depends on `core`, `kernel`, `packet`, `netaddr`, `process`,
`rng`, `udp`, `apps`, and privately on the third-party library `netlab_picoquic`.

The reference simulator has no QUIC model, so this module has no reference to be 1:1 with. What it
is held to instead: it must be **picoquic itself** - the same datagrams, byte for byte, as
picoquic run natively on its own simulated link - and it must keep this product's determinism
contract, which picoquic as shipped does not.

## Layout

| File | Contents |
|---|---|
| `include/netlab/quic/constants.hpp` | commands, indications, statuses, format names, module attributes, the refusal names, statistic names |
| `include/netlab/quic/quic.hpp` | `QuicProcess` (process model `quic`), `register_quic`, the message board |
| `include/netlab/quic/api.hpp` | `QuicApi`: the application side, in the shape of `tcp::TcpApi` |
| `include/netlab/quic/tpal_quic.hpp` | `TpalQuicTransport`: QUIC as a transport the apps module's TPAL can select |
| `src/endpoint.hpp`, `src/endpoint.cpp` | the only code that talks to picoquic: one `picoquic_quic_t` per module |
| `src/quic.cpp` | the process model: UDP below, applications above, wake-ups, statistics |
| `src/cert.cpp` | the certificate and key every server presents (in memory) |
| `tests/harness.cpp` | end nodes (app, quic, udp, an ip stand-in) and the shared bottleneck router |

## Third-party code (sim/CONTRACT.md)

Two permissive libraries, each isolated under `sim/third_party/<name>/` with its licence verbatim
and a `PROVENANCE.md` that says where every file came from, how the set was chosen and what was
changed. They are compiled as their own C targets and never merged into model code; only
`src/endpoint.cpp` includes their headers.

| directory | upstream | commit | licence | what |
|---|---|---|---|---|
| `sim/third_party/picoquic` | github.com/private-octopus/picoquic | `55c35533` (55c3553324cec2a93c5910957b9fd1bc03e49f60) | MIT | 35 of the 61 files of `picoquic-core`: the measured link closure |
| `sim/third_party/picotls` | github.com/h2o/picotls | `e446233b` (e446233b4100ebcdec60901c05bfb7f4cd369c5d) | MIT; cifra CC0 1.0; micro-ecc BSD-2 | `picotls-core` and the `minicrypto` binding (no OpenSSL) |

The closure was measured before anything was planned around it (sim/CONTRACT.md): the native
oracle linked against upstream's own archives with `-Wl,-Map` pulled in 36 picoquic objects (the
35 plus `sim_link.c`) and the picotls members `sim/third_party/picotls/PROVENANCE.md` lists. Vendored: 70 701 lines (picoquic's
C 43 977, picotls's 13 263), 2026-12-23.

**Two changes, both for determinism, both marked `NETLAB MODIFICATION` in the file:**

- **P1, picotls `lib/cifra/random.c`.** `ptls_minicrypto_random_bytes` - every TLS context's
  random source, and what x25519 key generation calls directly - drew from a thread-local DRBG
  seeded from `/dev/urandom`. It now forwards to a function the caller selects for the thread
  (`include/picotls/netlab_random.h`), and aborts when none is selected.
- **Q1, picoquic `picoquic/tls_api.c`.** picoquic's public (non-cryptographic) generator - packet
  number skipping, connection ids, BBR's cycle phase - kept its state in process-wide statics that
  every context wrote. It is now one state per endpoint (`picoquic/picoquic_netlab.h`), selected
  the same way; upstream's arithmetic unchanged.

`picoquic_crypto_random_provider_fn` (`tls_api.c`) is left as upstream has it: a process-wide
pointer set once, to `ptls_minicrypto_random_bytes`, whose target P1 makes per endpoint. micro-ecc's
RNG pointer is set once to the same hook. Every other process-wide write in the closure is a
registration done once under `std::call_once` before any endpoint exists (PROVENANCE.md lists
them).

One build flag is not a code change but changes cost: cifra's `CF_SIDE_CHANNEL_PROTECTION` is 0.
With it on, every AES S-box lookup reads all 256 entries; gprof on the oracle (2026-12-23) put 96 %
of a transfer's run time there, and the output is the same either way.

## How picoquic runs inside the kernel

**Time.** picoquic is given time explicitly, in microseconds; each endpoint is created with
`p_simulated_time` pointing at a field the module sets to `floor(now / 1 us)` before every call.
The kernel's time is picoseconds; picoquic never sees a finer clock than its own unit. Wake-ups are
self interrupts at `picoquic_get_next_wake_time`, never earlier than one microsecond after a drain
that sent nothing.

**The order of one microsecond.** A wake-up runs after every other event of its instant
(`op_intrpt_priority_set(Self, wake, -1)`): a datagram arriving at the same microsecond is handed to
picoquic first and picoquic then decides what to send knowing it - the order a socket loop and the
oracle have. Without it the kernel's tie-break by source put the module's wake-up before the
router's delivery, and the run was a different (equally deterministic) one: the oracle comparison
below found it as one extra 55-byte ACK at 2.265792 s.

**Datagrams.** Every QUIC datagram picoquic prepares becomes one `quic_dgram` packet (its bytes,
charged what they hold) sent to the node's `udp` module with a `udp_command_inet` ICI; arriving
datagrams come back up from `udp` and go to `picoquic_incoming_packet_ex`, then the endpoint is
drained. IPv4 only; the UDP port is `QUIC Port` (4433).

**Randomness.** Each endpoint has its own stream: splitmix64, seeded from the module's own random
stream (so it follows the simulation seed), or from `QUIC Random Seed` when that is set (`-1`,
the default: from the stream). Before every call into picoquic the module selects that stream for
P1 and the endpoint's public random state for Q1; after it, nothing is selected, so a draw from
anywhere else aborts instead of silently sharing.

**Security.** Every server presents one P-256 certificate (`src/cert.cpp`, CN `netlab.quic.test`,
made for this module; its key is not a secret of anything). The client does not verify it:
minicrypto signs ECDSA but cannot verify it, and a simulation has no trust to establish.

## Application data

QUIC carries bytes; this product's applications send packets. Every application packet handed to
the module is a **message**: on the wire it is its own size in bytes (at least 16), of which the
first 16 are its length and a key, little-endian; the packet object itself waits on a per-network
**message board** under that key, `(module objid << 32) | counter`. When the message's last byte
arrives, the receiving module takes the object and delivers it, with a `quic_ind` ICI. Ordering and
loss are QUIC's: the bytes are on one bidirectional stream per connection and direction, so a
message is delivered exactly once, in order, after all of its bytes arrived. The board is a mutex-
guarded map, and a take cannot run before its put in any partitioning: the put happens before the
first byte is sent, the take only after the last byte has crossed the network.

## Interfaces

**`QuicApi`** (`api.hpp`), in `tcp::TcpApi`'s shape: `attach`, `open` (remote address and port),
`listen`, `close`, `abort` as forced remote interrupts with a `quic_command` ICI, each answered
synchronously (connection id, status, refusal text); `send` puts a packet on the application's
stream towards the module with the connection id (and two optional application ports) in the ICI.
Indications `QUICC_IND_ESTABLISHED` (client, handshake done), `QUICC_IND_OPEN` (server, a
connection accepted), `QUICC_IND_CLOSED` come as remote interrupts; an `indications = false` open or
listen suppresses them.

**Under TPAL** (`tpal_quic.hpp`). `TpalQuicTransport` is a TPAL transport interface child named
`quic`, in the place the reference's `tpal_intf_tcp_v3` / `tpal_intf_udp_v3` occupy. An application
of the apps module selects it by naming `quic` as its session's protocol, as it names `udp` or
`ddp`. One QUIC connection per active session, opened with the session and closed with it; the
passive side listens once and answers on the connection a session arrived on; TPAL's session ports
travel with every message, so TPAL matches sessions exactly as over UDP. As for UDP, the open is
complete for TPAL at once (`CONF_OPEN` at the open's instant); what the application sends before the
handshake is done waits in the module. The (TPAL address -> IPv4) binding is read-only data the
scenario supplies, as for the validation harness's UDP transport
(`sim/modules/validate/src/udp_app_bridge.hpp`). `register_quic` registers the UDP process and its
formats only - not the udp module's own `tpal_v3`, whose name the apps module's TPAL holds.

**Module attributes:** `QUIC Congestion Control` (any picoquic algorithm id; `newreno` default,
`cubic`, `bbr` (picoquic's BBRv3), `bbr1`, and the others picoquic registers), `QUIC Port`,
`QUIC ALPN`, `QUIC Random Seed`, and the four refusals below.

**Statistics** (local): `QUIC.Traffic Received (bytes)`, `QUIC.Traffic Sent (bytes)` (stream
bytes), `QUIC Connection.Congestion Window Size (bytes)` and `QUIC Connection.Smoothed RTT (sec)`
of the first client connection, written when the window changes.

## Refused, by name

Asked for by an open, or by a module attribute set to `Enabled` (then every open of that module is
refused), each is refused with its name in the reply and counted:

| refused | why |
|---|---|
| `0-RTT` | needs a session-ticket store carried between connections, and its replay semantics; not built |
| `connection migration` | needs an address change in the network model; nothing here moves |
| `multipath` | picoquic's multipath draft extension; not exposed |
| `datagrams (RFC 9221)` | an unreliable message service would need its own delivery path to applications; not built |

## Oracle: picoquic on its own link

The oracle is `~/netlab-oracles/picoquic/quic_dumbbell.c` (outside the repository: an oracle, not
an import), built by `build.sh` beside it with `gcc (Ubuntu 15.2.0-16ubuntu1) 15.2.0`,
`-std=gnu11 -O2`, against upstream picoquic `55c35533` and picotls `e446233b` built Release with
minicrypto only. It runs one client and one server on picoquic's own `sim_link.c` - c2s 10 Mbit/s
in sim_link's units, 21 ms, drop on arrival at 50 ms of queue delay; s2c no rate, 21 ms - with the
event loop this module follows (arrivals before wake-ups, drain after each). The client opens at
1 s and keeps stream 0 full until 60 s; goodput is what the server received in [20, 60) s.
`make_ref.sh` wrote `sim/validation/reference/quic-dumbbell/picoquic.ref` on 2026-12-23 from two
builds of it: **upstream** (picoquic and picotls unmodified) and **q1** (netlab's `tls_api.c`, change
Q1, linked in place of upstream's - the only difference from upstream that this module runs).

Ours: `netlab_quic_oracle` (`tests/test_oracle.cpp`), the same transfer on the shared bottleneck
router in its sim_link mode (`sim/testing/include/netlab/testing/bottleneck_router.hpp`:
picosec_per_byte, transmit time and the drop rule as `sim_link.c` computes them), client 10.0.0.1:1234
and server 10.0.0.2:4433 as in the oracle, `QUIC Random Seed` 2 and 3 (the oracle's seed 1), and
the oracle given the 16 bytes our stream starts with (`--prefix`). GCC 15.2 Debug ASan/UBSan,
2026-12-23, the tree of `ea249f56`.

| 60 s, [20, 60) s | newreno | cubic | bbr (BBRv3) |
|---|---|---|---|
| goodput, ours (bit/s) | 9 627 382.0 | 9 771 516.8 | 9 523 199.4 |
| goodput, q1 oracle | 9 627 382.0 | 9 771 516.8 | 9 523 199.4 |
| goodput, upstream oracle | 9 635 260.0 (+0.08 %) | 9 769 005.6 (-0.03 %) | 9 523 202.4 (+0.00003 %) |
| drops at the bottleneck, ours = q1 / upstream | 100 / 107 | 1019 / 988 | 5 / 5 |
| retransmissions, ours = q1 | 100 | 1019 | 5 |
| handshake done / first byte at the server (s), all three | 1.086004 / 1.065003 | 1.086004 / 1.065003 | 1.086004 / 1.065003 |
| client wire digest, ours = q1 | 74d81b42e6a124f2 | ef75ccd23a4b04b0 | 4f1f139fbf74d823 |

- **Q-1. The bridge adds nothing.** Against the q1 oracle, every datagram of the minute - its send
  time, its length and every byte, both directions - is the same: the wire digests (FNV-1a 64 over
  time, length and bytes of each datagram sent) and every counter agree, for all three algorithms,
  and again at 2 and 3 partitions on 2 and 4 threads (10 s runs), and in a Clang 21.1.8 Debug
  ASan/UBSan build as in the GCC one (both 2026-12-23, the tree of `6dbfc734`). Kernel time, UDP,
  the router and the order of an instant together reproduce picoquic's own harness exactly.
- **Q-2. Change Q1 changes a draw, not the transfer.** Upstream picoquic shares one public random
  state between the two endpoints (seeded by both, drawn by both in turn), so its run is a
  different draw of the same transfer: goodput within 0.08 %, the handshake to the microsecond.

## QUIC and TCP on one link

The TCP dumbbell's link (`sim/modules/tcp/tests/dumbbell.cpp`, now the shared router's frames
mode): 10 Mbit/s counted in frames of packet + 20 + 2 bytes, a 50-frame drop-tail FIFO, 1 ms +
20 ms each way, the transfer as above. QUIC: `netlab_quic_oracle`, GCC 15.2 Debug ASan/UBSan,
2026-12-23, the tree of `ea249f56`. TCP: the figures of `sim/docs/tcp.md` (`netlab_tcp_cc_oracle`,
same link, same window, 2026-12-23).

| [20, 60) s | QUIC newreno | QUIC cubic | QUIC bbr (v3) | TCP CUBIC, SACK | TCP BBRv1, SACK |
|---|---|---|---|---|---|
| goodput (bit/s) | 9 485 431.6 | 9 567 706.0 | 9 293 239.6 | 9 720 388 | 9 489 708 |
| of the most the payload can be (9.5714 / 9.7204 Mbit/s) | 99.10 % | 99.96 % | 97.09 % | 100.00 % | 97.63 % |
| retransmissions (whole run) | 92 | 734 | 4 | 141 | 44 |
| datagrams / segments the sender sent | 49 842 | 50 914 | 56 156 | | |

What a full-size packet carries differs, so the second row divides by each protocol's own ceiling:
TCP's 1460 bytes ride a 1502-byte frame (9.7204 Mbit/s at most); a 1440-byte QUIC datagram carries
1407 bytes of stream data (1 + an 8-byte connection id + a 2-byte packet number + the 16-byte tag + a
6-byte STREAM frame header; the cubic run's goodput implies at least 1406.4) on a 1470-byte frame
(9.5714 Mbit/s at most). On that measure QUIC's loss-based algorithms fill the link as TCP CUBIC
does - picoquic's CUBIC to 99.96 % with 734 retransmissions where our TCP CUBIC needed 141 - and
picoquic's BBR (v3) leaves as much unused as our BBRv1 (97.1 % against 97.6 %), with four losses in
the minute. picoquic's BBR sends 13 % more datagrams than its NewReno for 2 % less data - 1217 stream bytes
per datagram sent against 1400 - so its smaller packets, not its losses, are what it leaves unused;
why it sends them (its pacing, presumably) was not traced.

## Tests

`netlab_quic_tests` (`tests/test_handshake.cpp`, `tests/test_determinism.cpp`,
`tests/test_tpal.cpp`): a handshake and a ten-message transfer application to application with the
very packets delivered in order; the refusals by name; newreno, cubic, bbr and bbr1 each carrying a
megabyte; a cubic transfer through the 50-frame FIFO (losses included) byte-identical across two
runs and across 1, 2 and 3 partitions on 1, 2, 4 and 8 threads, and different under another seed;
the apps module's TPAL test application over QUIC, its request and response on two sessions, and
the same results at 1, 2 and 3 partitions. `netlab_quic_oracle` (hidden cases `[oracle]` of the same
binary): the oracle comparison and the TCP-link runs above.

## Deviations and limits

1. **Microsecond time.** picoquic is given `floor(now / 1 us)`. A datagram arriving at a
   fractional microsecond (the frames-mode router serialises at 0.8 us per byte) is handed over at
   that instant with the time truncated; picoquic's own simulations have the same unit.
2. **One stream each way per connection.** Every message of a connection is on one bidirectional
   stream, so a lost datagram holds back every later message of that connection (head-of-line
   blocking, as on one TCP connection). Several streams per connection are not exposed.
3. **A message is at least 16 bytes on the wire** (its header). Smaller packets cost 16.
4. **No 0-RTT, migration, multipath or datagrams** - refused by name, above.
5. **No certificate verification** - above. Connection setup costs exactly what TLS 1.3 with a
   P-256 certificate costs on the wire.
6. **The TPAL open completes at once,** as for UDP, not at the end of the handshake.
