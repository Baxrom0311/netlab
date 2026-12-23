# ns3dev module (netlab::ns3dev) - ns-3 devices a network document places

Library `netlab_ns3dev` (issue #297, step 4). Depends on `process`; privately on `ns3host` and
`packet`, and through `ns3host` on the vendored ns-3.46 subset (`sim/third_party/ns3`,
GPL-2.0-only). Linked into `registry`, so its models are in every registry: `netlab run`, the
interface and every document see them as they see our own.

`sim/modules/ns3host` runs an ns-3 model on our kernel and holds it to native ns-3.46, trace for
trace. This module makes such a model a **device**: a process model that a node model places, that
takes its attributes from the document, exchanges packets with our own modules over packet
streams, and writes statistics a user reads under its own names. The first is the 802.11ax pair:

| process model | what it is |
|---|---|
| `ns3_wifi_ax_ap` | an 802.11ax access point of ns-3.46 and the BSS it owns: its own `WifiNetDevice` (`ApWifiMac`, `HePhy` on a Yans channel) and every associated station's |
| `ns3_wifi_ax_sta` | an 802.11ax station of that BSS: the place where its packets enter and leave our network |

## Layout

| File | Contents |
|---|---|
| `include/netlab/ns3dev/models.hpp` | the model, ICI-format and statistic-group names; `register_models` |
| `src/bss.hpp` | the BSS, in ns-3 API only: shared unchanged with the native driver |
| `src/wifi_ax.cpp` | the two process models |
| `tests/bss_document.hpp` | the test document: IP host - access point - station - IP host |
| `tests/native_bss.hpp` | the same BSS with packet-socket traffic, for the native comparison |
| `tests/test_wifi_ax_doc.cpp` | the gates below |

## The boundary

**Who owns what.** An ns-3 simulation keeps every device of a channel in one object graph, and
ns-3's devices reach each other by calls, not messages: a station's PHY receives inside the
access point's transmit event. So the BSS cannot be split over modules (or partitions) the way our
own nodes are. The access point's module owns the whole BSS: one `ns3host::World` whose events are
that module's own procedure interrupts (`op_intrpt_schedule_call`, through an `ns3host::EventPort`,
"Time" below). A station module is a port: the place where the station's traffic enters and
leaves our network, and where its statistics are written. Its MAC and PHY run in the access
point's world.

**Association is a pair of streams.** A station is associated with an access point by two
packet streams of zero delay, access point stream *k* to station stream 1 and back, *k* >= 1.
Stream 0 of the access point is its wired side; stream 0 of a station is its upper side (in the
test, an IP module). The access point finds its stations at begin-simulation by walking its
streams (`op_topo_assoc`, `op_topo_connect`), in the order of the stream index. Zero-delay
streams pin the stations' nodes into the access point's partition (`registry::instantiate`
unites the ends of every zero-delay stream), which is what lets a station's packet be handed into
the access point's world synchronously.

**Packets.** Our packet does not cross into ns-3; its size does. A packet arriving on the wired
side, or from a station, becomes an ns-3 `Packet` of ceil(bits / 8) zero bytes handed to the
sending device's `WifiNetDevice::Send` with EtherType 0x0800; our packet waits in the access point,
keyed by the ns-3 packet's uid. When ns-3 hands an MSDU up at the receiving device, the packet
with that uid goes out on the receiving side's stream: stream 0 at the access point, the
station's stream otherwise, with an ICI (`ns3_wifi_rx_ind`) that says what the PHY saw. An MSDU
the MAC drops (`DroppedMpdu` for data, `MacTxDrop`) releases its packet and counts a drop. So
our IP layer sees an interface whose datagrams arrive whole, with the MAC's delay, loss and
reordering, and ns-3 sees an MSDU of the right length - which is all its MAC and PHY read.

**Time.** ns-3 counts time in steps of 1 ns; the kernel in picoseconds. A world's events are at
whole steps. A packet that arrives between two steps (a wire of 1 us starting at an
ns-3 time is on the grid; one whose delay is not a whole number of nanoseconds is not) is held and
handed to ns-3 at the next step, by a procedure interrupt at that time. At one kernel time, the
order between an ns-3 event and a stream interrupt is the kernel's (the access point's module
runs both); within one interrupt, ns-3's order is ns-3's.

**Statistics**, group `802.11ax (ns-3)` (`sim/docs/results.md` for how a statistic is read):

| model | statistic | what |
|---|---|---|
| access point | `Data Sent (bits/sec)` | packets from the wired side handed to the access point's MAC |
| | `Data Received (bits/sec)` | MSDUs from stations handed up to the wired side |
| | `Data Dropped (packets)` | MSDUs the access point's or a station's MAC dropped |
| | `Tx MCS` | HE MCS of every data PSDU the access point transmits |
| station | `Data Received (bits/sec)` | MSDUs the station's MAC handed up |
| | `Data Sent (bits/sec)` | packets handed to the station's MAC |
| | `Rx MCS` | HE MCS of the PPDU that carried each MSDU received (-1: not HE single-user) |
| | `Rx Signal (dBm)` | the station manager's most recent RSSI from the access point, at each MSDU |

A rate statistic is written as the packet's size in bits followed by 0 at the same time, as our
own MACs write theirs.

**Attributes.** Access point: `SSID`, `Channel Settings` (ns-3's `WifiPhy::ChannelSettings`
string), `Rate Control` (`ns3::IdealWifiManager`, `ns3::ConstantRateWifiManager`,
`ns3::MinstrelHtWifiManager`), `Data Mode` (for the constant-rate manager), `RNG Seed`, `RNG Run`
(ns-3's `RngSeedManager`), `ns-3 Trace File`, `Position X/Y/Z (m)`. Station: `SSID`,
`Position X/Y/Z (m)`. The seed and run are the world's own, not the scenario's: two access points
in one network with the same seed and run draw the same numbers, as two native ns-3 processes
would.

## Refused by name

Everything the build cannot do is refused at begin-simulation with `op_sim_error` (abort), whose
message names the access point model and the reason; the run ends with that error:

- a station whose `SSID` is not the access point's ("station `<h>` looks for SSID `x` and this
  access point's is `y`");
- a `Rate Control` this build does not link and has not tested;
- `RNG Seed` outside 1 to 2^32 - 1, a negative `RNG Run`;
- no station, or more than one ("this build ... has no address resolution to choose among
  several": a datagram from the wired side goes to the one station);
- a module on stream 1 and up that is not an `ns3_wifi_ax_sta`; a stream to a station with none
  back;
- an `ns-3 Trace File` that cannot be written.

`tests/test_wifi_ax_doc.cpp` runs the first two from a document and requires the run to end with
that message.

## Shared state

The access point builds its BSS at begin-simulation, as ns-3 code in its world (`World::call`),
while other partitions may already be running. A build writes state every world shares (the TypeId
registry, WifiMode tables, attribute checkers on first use); `ns3host` aborts every such write
while any hosted event runs (`sim/docs/ns3host.md`, "Shared state"), so a first build during a run
would abort, deterministically, rather than race. The first access point's factory - called by
`process::Network::add_module`, while the network is set up - therefore builds and destroys one
one-station BSS natively, once per process, and every write a build makes is made then. A program
that places no access point does not pay for it.

## A network document

Two things a document could not say until this module needed them (format minor 3,
`sim/docs/model.md`):

- **Stream attributes.** Our IP layer recognises an interface by the stream that reaches it, which
  carries `ip addr index` (`ip/src/dispatch.cpp`). `Connection.attrs` and `Stream.attrs` carry
  them now.
- **Compound attributes.** `ip host parameters` (interfaces, addresses, masks), `ip processing
  information`, `Traffic Generation Parameters` are compound and list values; `registry::instantiate`
  skipped them. It writes them now as the compound objects a process model reads: a compound value
  becomes one compound object with the fields as its attributes, a list one compound with a row per
  element; nesting recurses. A list of plain values, and a compound value for an attribute the
  process model declares as a plain one, are refused with the attribute's path.

`tests/bss_document.hpp` is the test document: node models `wired_ip_host` (`ip_dispatch`,
`ip_encap_v4`, `ip_traf_gen`, wired as `ppp_ip_station_adv`'s IP layer), `wifi_ip_station` (the same
IP layer above an `ns3_wifi_ax_sta`) and `wifi_ax_access_point`; nodes `hostA` (10.0.0.1), `ap`,
`hostB` (10.0.0.2); an inter-node stream of 1 us from `hostA`'s IP to the access point, the
association pair, and `hostA`'s traffic generator sending to 10.0.0.2.

## Build

`sim/modules/registry` links this module, so every program that links the registry links ns-3.
The vendored subset is therefore one shared library, `libnetlab_ns3.so` (`netlab_ns3_shared`,
`sim/third_party/ns3/CMakeLists.txt`): one copy per process, loaded once, where objects would
have put a static copy of all of ns-3 in every such executable - and most of ns-3 is reached only
by name through static registrars, so all of its objects would have had to go in each.

## The test

`tests/test_wifi_ax_doc.cpp`. The document goes through the file format before it runs: written,
loaded (format minor 3), built by `registry::instantiate`, run on `process::Network`.

**Against native ns-3.46, on the radio.** `hostA`'s traffic generator sends 1480-byte payloads
every 40 us; its IP layer makes 1500-byte datagrams of them, which reach the access point at
0.5 s and every 40 us after, as the #297 802.11ax gate's packet-socket client offers them; the
station is at 5, 20 or 40 m. The access point's `ns-3 Trace File` records every PSDU put on the
air and every MSDU handed up, in the gate's format. The test requires that trace to be, line for
line, the trace of the same BSS (`src/bss.hpp`, unchanged) built natively with the gate's
packet sockets (`tests/native_bss.hpp`) in a `NativeWorld`, and both to be the gate's native
ns-3.46 model trace (`sim/docs/ns3host.md`, "802.11ax": 14 693, 9 072 and 5 663 lines, digests
`c015a7e9cb6d1bc0`, `aa2ba0fe92684aea`, `ffa3dc140e467d92`). The native oracle is
`~/netlab-oracles/ns3/ns3dev-wifi/bss_native`, which compiles the same two headers against
upstream's ns-3.46 shared libraries and gives the same three digests.

Measured 2026-12-23, GCC 15.2 Debug (ASan, UBSan), `netlab_ns3dev_tests "[native]"`; goodput in
[1, 2) s from the product's statistics:

| station | station's `Data Received` (MAC) | `hostB`'s `IP Traffic Generator.Traffic Received` | MCS (AP `Tx MCS`, station `Rx MCS`) | native ns-3.46 |
|---|---|---|---|---|
| 5 m | 112.008 Mbit/s | 110.515 Mbit/s | 11 | 112.008 Mbit/s, MCS 11 |
| 20 m | 68.100 Mbit/s | 67.192 Mbit/s | 7 | 68.100 Mbit/s, MCS 7 |
| 40 m | 40.788 Mbit/s | 40.244 Mbit/s | 4 | 40.788 Mbit/s, MCS 4 |

The MAC figure is the datagrams, 1500 bytes each, the IP-host figure their 1480-byte payloads:
the same packets, 1480/1500 of the rate. The test requires both exactly (station bits = native
bytes x 8; IP-host bits = native packets x 1480 x 8). The wireless leg is ns-3's, so the goodput
is native ns-3's to the packet, not near it.

**Across partitions and threads.** The document with the receiving host's traffic generator
left out (`receiver_traf_gen = false`; the reference's `ip_traf_gen` runs in one partition only,
finding K50) runs on 1, 2 and 4 partitions and 1, 2 and 4 threads: `hostA` in one partition, the
access point and `hostB` (pinned together by the association's zero-delay streams) in the other.
Every statistic sample of every module, the radio's trace and the kernel's event count are the
same in all nine runs, and `hostB`'s IP counts what it received.

**Refusals.** A station whose SSID is not the access point's, and a rate manager this build does
not have, each end the run with their message.

## Cost

`bench/ns3dev_bench.cpp`, measured 2026-12-24 at `106ebdb0`: the test document at 5 and 40 m,
2 s simulated, against the same BSS with the gate's packet-socket traffic in a `NativeWorld` of
the same binary, interleaved, each the best of 7 on core 6 (`taskset -c 6`), the machine shared
(load average 37-46). Release (`-O3`, no sanitizers), GCC 15.2, configured as
`sim/docs/ns3host.md`, "Cost", says (GCC's `-O3`-only warnings not errors). "run" is
`run_until` (the document) or `Simulator::Run` (native); every timed run gave the gate's radio
digests.

| station | the document (IP hosts, kernel, hosted BSS) | native BSS, in-process | ratio |
|---|---|---|---|
| 5 m | 0.667 s (241 021 kernel events) | 0.235 s | 2.8 |
| 40 m | 0.727 s (186 310 kernel events) | 0.235 s | 3.1 |

The document is not the native BSS plus a toll: it also runs two IP hosts (the reference's
`ip_traf_gen` and `ip_encap_v4`, our `ip_dispatch`) for every datagram (one each 40 us from 0.5 s), and a
stream hop to the access point, where the native run has a packet-socket client inside ns-3. The
hosting itself costs about 2 % (`sim/docs/ns3host.md`, "Cost"). The timing program is 11.7 MB of
text, because it links the registry and so every module.

## Not done

- One station per access point (no address resolution on the wired side), downlink and uplink
  both carried but only downlink measured.
- The BSS is one partition: an ns-3 channel is one object graph. Several BSSs are several access
  points, each its own world, and run in parallel.
- Only the access point's devices and its stations are ns-3; a station cannot roam to another
  access point's BSS.
