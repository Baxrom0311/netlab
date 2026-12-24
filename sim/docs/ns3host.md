# ns3host module (netlab::ns3host) - ns-3.46 models run by netlab's kernel

Library `netlab_ns3host` (issue #297). Depends on `core`, `kernel`, privately on `rng`, and on
the third-party subset `netlab_ns3` (`sim/third_party/ns3`, ns-3.46, GPL-2.0-only).

ns-3 is not a reference this product is held to 1:1; it is a source of models. What this module
is held to: a hosted ns-3 model must be **ns-3 itself** - the same events, in the same order, at
the same times, with the same random numbers, as the model run by native ns-3.46 - and it must
keep this product's determinism contract, which ns-3 as shipped (one simulation per process, in
globals) does not.

Issue #297 itself could not be read while this was written (no `gh`, no local copy); the brief
it was built to is the coordinator's: the seam (ns-3's `SimulatorImpl` over our kernel), the
determinism gate on a small model against native ns-3.46, then `WifiNetDevice` with
`HeMac`/`HePhy`, measured, with its cost.

## Layout

| File | Contents |
|---|---|
| `include/netlab/ns3host/world.hpp` | `World` (a hosted ns-3 simulation), `NativeWorld` (the in-process oracle), `Uniform`, `EventRecord` |
| `src/world.cpp` | `KernelSimulatorImpl`, ns-3's `SimulatorImpl` over the kernel; the uniform sources |
| `tests/scenarios/*.hpp` | the gate models, shared unchanged with the native drivers in `~/netlab-oracles/ns3/host-*/` |
| `tests/hosted_runs.hpp` | running a scenario hosted or natively, with the native drivers' trace records |
| `tests/test_seam.cpp`, `test_rng.cpp`, `test_p2p.cpp`, `test_wifi.cpp` | the gates below |
| `bench/ns3host_bench.cpp` | the timings of "Cost" |

`sim/third_party/ns3/PROVENANCE.md` says what was taken from ns-3, how the set was measured, and
every change; `netlab-changes.patch` there is the whole difference from upstream.

## The seam

A `World` is one kernel module in one partition. ns-3 code reaches the simulator only through
`Simulator::`, which reaches the implementation the selected world holds; a hosted world holds
`KernelSimulatorImpl`, and ns-3's scheduler (`MapScheduler`) is never made.

- **Every ns-3 event is a kernel event the world's module schedules for itself**
  (`Context::schedule_self`), at kernel time `origin + ts * ps_per_step`, where `origin` is the
  kernel's time when the world was made and `ps_per_step` is 1000 at ns-3's default resolution
  (a resolution finer than a picosecond is refused). The message carries the slot of the
  in-flight `EventImpl` and its uid.
- **Order.** ns-3 orders events by (timestamp, uid) and uids increase in scheduling order. One
  module's self-scheduled events of one time are ordered by scheduling order under all three of
  the kernel's event orders, so the kernel runs ns-3's events in ns-3's order; the gate checks
  it under each order.
- **Outside a dispatch** (building the model, or reading it between runs) a schedule is held,
  and a flush event is posted at the kernel's present time with priority -1, ahead of the
  world's own events (priority 0) of that time; the flush schedules what was held, in uid order.
- **The rest is DefaultSimulatorImpl's semantics, reproduced, not copied:** uids start at
  `EventId::UID::VALID`; `ScheduleDestroy` gives uid 2, keeps a list, and still advances the uid
  counter; `IsExpired` is (no impl) or (ts < now) or (ts = now and uid <= current uid) or
  cancelled; `Cancel` marks; `Remove` releases the event, which never counts; `GetEventCount`
  counts every event that comes due, cancelled ones included; `Stop(delay)` schedules
  `Simulator::Stop`. After `Stop` the world's remaining events are dropped as they come due and
  nothing new is made, so the kernel's run completes. `Simulator::Run()` in a hosted world aborts:
  the kernel runs it. `GetSystemId` is 0, as for the default implementation.
- `Remove` finds the slot by uid with a scan (models cancel far more than they remove), and
  cancels the kernel event when inside a dispatch; otherwise the event is skipped when due.

`tests/test_seam.cpp` runs one program that uses every operation - same-time events scheduled
from inside an event, `ScheduleNow`, `ScheduleWithContext`, cancel and remove of pending events,
remove in the scheduling event, destroy events (one removed), an event after the stop - hosted
and in a `NativeWorld`, and requires the two traces, the expiry answers and the counts to be
equal line for line.

## A world on an EventPort

A world need not be a kernel module of its own. `World(EventPort&)` makes one whose events are
run by an owner that already is one - a process model, in `sim/modules/ns3dev` - through three
calls: `now()`, `schedule(slot, at)` and `cancel(slot)`. The owner runs a due event with
`World::fire(slot)`. Everything above is unchanged: the same `KernelSimulatorImpl`, the same uid
order (the owner's events of one time run in the order it scheduled them, which the kernel
guarantees for one module's self-scheduled events), the same flush of what is scheduled outside a
dispatch. `origin` is the owner's time when the world is made.

`World::call(context, f)` runs `f` as ns-3 code at the port's present time: the world is selected
on the calling thread, a dispatch is open (so a shared-state write aborts, as in an event), and
`Simulator::Now()` and `GetContext()` answer for that time and context. It is how an owner hands
ns-3 a packet that arrived at it. The present time must be on ns-3's grid (`on_grid`;
`next_step` gives the next time that is); `call` off the grid aborts. An event `f` schedules
for the present time runs after `f`, as one scheduled by an event would.

`tests/test_seam.cpp` runs the seam program on a port and requires native's lines and counts;
`tests/test_port.cpp` runs the point-to-point gate (two seed/run pairs) and the 802.11ax gate at
5 m on a port and requires the digests of the world that is its own module.

**One copy of ns-3 per process.** The subset is linked as one shared library,
`libnetlab_ns3.so` (`netlab_ns3_shared`, from the same objects, compiled position-independent),
not as objects in each executable. Since `sim/modules/registry` links `ns3dev`, every program
that links the registry links ns-3; as objects, each such executable carried its own 8.5 MB of
ns-3 text and every test binary relinked them.

## Shared state

ns-3 keeps one simulation per process in globals. Each global of the subset is one of five
kinds, and `netlab_ns3_static_inventory` (ctest) checks every writable or thread-local static
object of the 249 objects (418 since the 5G-LENA import, "5G NR") against `sim/third_party/ns3/tools/static-inventory.tsv`; one that no
rule classifies fails it, so a new global is a decision, not an accident. Measured 2026-12-23 in
the Debug builds (ASan, UBSan): GCC 15.2, 2 591 symbols; Clang 21.1.8, 3 372 (Clang's sanitizer
emits more bookkeeping symbols, and tags variable names with `[abi:cxx11]`, which the check
ignores); none unclassified.

| kind | what | examples |
|---|---|---|
| world | moved into `ns3::host::World`; the upstream definition that remains is unused | simulator, stop event, seed, run, stream counter, NodeList, ChannelList, Names, Config root, packet/chunk/PPDU/spectrum-model uids, MAC allocators, wifi spectrum-model cache |
| thread | `thread_local` | buffer, byte-tag and metadata free lists; hashers; `EmptyAttributeChecker`'s value |
| setup | shared, written only before any world runs | the TypeId registry, GlobalValues, LogComponents, WifiMode factory, time resolution, static registrars |
| const | written once at initialisation | wifi tables, MCS and address constants |
| tool, host | compiler/sanitizer bookkeeping; netlab's own (`t_world`, the dispatch count, the process world) | |

"Setup" is not argued, it is checked: every write to that state calls `host::AssertSetup`, which
aborts while any hosted event is executing on any thread. Running the gates found two upstream
habits that break it, both now fixed and both invisible to a model:

- **TypeIds registered on first use.** Five classes (`SocketPriorityTag`, `SocketIpTosTag`,
  `SocketIpv6TclassTag`, `NetDeviceQueue`, `WifiActionHeader`) registered their TypeId the first
  time a packet used them, inside an event. They are registered at static initialisation now.
  TypeId uids are visible only to packet metadata, which is off.
- **Address types numbered in first-use order** (`Address::Register`), at run time - a
  `PacketSocketServer` starting, for one. Across worlds on several threads that order is a race;
  each address type has a fixed number now. Nothing in the subset orders addresses by type.

A third was ours, found by `sim/modules/ns3dev`'s determinism case (**finding T22**, 2026-12-23;
kept here and not in `reference-findings.md`, which registers disagreements with the reference
and has no side for it): the buffer free list made per thread above is, upstream, a pointer made
on the first `Buffer::Create`, and `Buffer::Recycle` assumed it existed. A world runs on whichever
thread runs its partition, so a packet made on one thread can be freed on a worker that has never
made one, and read through a null list - `AddressSanitizer: SEGV` in `Buffer::Recycle` on a
kernel worker, from a `WifiMpdu` freeing its packet, on 4 partitions and 4 threads, once in four
runs (GCC 15.2 Debug). The gate's multi-thread cases had passed because each worker happened to
make a packet first. Such a buffer is deallocated directly now; `test_seam.cpp` frees a packet on
a fresh thread (SEGV without the change, passes with it).

The reference count of `SimpleRefCount` is atomic: what the shared registries hold (attribute
values, checkers, accessors, constructor callbacks) is reference counted and copied by worlds on
different threads at once.

A thread with no world selected uses the process's own world - what static initialisation and a
plain ns-3 program see - except while a hosted event executes somewhere, when it aborts. A new
world starts from the counters the process world reached during static initialisation, as a
fresh native process would.

## Random numbers

ns-3 draws every random number from `RngStream(seed, stream, run)`, MRG32k3a. In a hosted world
`RngStream` draws from the world's uniform source (`WorldOptions::uniform`):

| `Uniform` | source | equals native |
|---|---|---|
| `mrg32k3a` (default) | `netlab::rng::Mrg32k3a`, our own integer implementation of MRG32k3a with ns-3's seeding (all six words = seed, advanced by stream * 2^127 and substream * 2^76 steps) | yes, bit for bit |
| `ns3` | ns-3.46's own `RngStream` code | yes (it is native) |
| `xoshiro` | `netlab::rng::Rng(seed, stream, run)` | no; deterministic, netlab's generator |

`test_rng.cpp` draws 20 000 numbers from each of nine (seed, stream, substream) triples, including
a stream above 2^63 and a substream of 2^40, from ns-3's `RngStream` and from `Mrg32k3a`, and
requires every pair to be equal. The p2p gate runs with both `mrg32k3a` and `ns3` against the
same native digests.

## The gate (#297, step 2)

`p2p_scenario.hpp`: two nodes, 5 Mbit/s point-to-point at 2 ms, a 2 % packet error model on one
receiver, packet-socket traffic both ways, every MAC/PHY trace source and both applications
recorded, stop at 2 s. Two digests: the event trace (timestamp, context, uid of every executed
event, as `PreEventHook` sees it) and the model trace. `test_p2p.cpp`:

- hosted equals native ns-3.46 (`~/netlab-oracles/ns3/host-p2p/p2p_native`, upstream's shared
  libraries) trace for trace, for seed/run 1/1, 3/7 and 1/2, with both uniform sources, and so
  does the vendored subset run natively in a `NativeWorld`;
- two runs give identical digests (also with `xoshiro`, whose model digest differs, as it must);
- eight worlds with different seeds, spread over 1, 2, 4 or 8 partitions on 1, 2, 3, 4 or 8
  threads, under each of the Source, Bounded and Lineage event orders, each give exactly the
  digests they give alone.

Native ns-3.46, seed 1 run 1: 7 393 events, event digest `827dd3a073c49aac`, 9 197 model lines,
model digest `1fbbbb9dc12abc90` (measured 2026-12-23, Release, GCC 15.2).

## 802.11ax (#297, step 3)

`wifi_he_scenario.hpp`: `WIFI_STANDARD_80211ax`, Yans channel (log-distance loss), channel 36,
20 MHz, `IdealWifiManager`, one AP and one station at a fixed distance, the AP sending 1500-byte
packets every 40 us from 0.5 s; goodput is counted from 1 s to 2 s; every PSDU on the air is
recorded with its MCS. `test_wifi.cpp` requires hosted to equal native in received packets and
bytes, goodput, dominant MCS, the event digest and the model digest:

| distance | goodput | MCS | events | event digest | model digest |
|---|---|---|---|---|---|
| 5 m | 112.008 Mbit/s | 11 | 110 028 | `5b3323282eeb5087` | `c015a7e9cb6d1bc0` |
| 20 m | 68.100 Mbit/s | 7 | 97 688 | `3db52bff7fdabadb` | `aa2ba0fe92684aea` |
| 40 m | 40.788 Mbit/s | 4 | 90 909 | `aca84cf273944976` | `ffa3dc140e467d92` |

(native ns-3.46, seed 1 run 1, `~/netlab-oracles/ns3/host-wifi/wifi_native`, 2026-12-23; the
hosted runs give the same numbers.) Two wifi worlds in two partitions on two threads give what
each gives alone.

## 5G NR through 5G-LENA (#297, item 2)

**Scope, measured first.** 5G-LENA is CTTC's `nr` module, an ns-3 contrib module built by ns-3's
own CMake. The release for ns-3.46 is **v4.1.1** (tag `v4.1.1`, commit
`f29ebd33450c49af934ea5dde8606f855c22c2a6`, 2025-10-16; its release notes name ns-3.46; the
v5.x releases are for ns-3.47 and 3.48). Built natively with ns-3.46 (Release, GCC 15.2, Eigen
and SQLite off), `nr` needs 18 of ns-3's modules (antenna, applications, bridge, buildings,
config-store, core, csma, flow-monitor, internet, internet-apps, mobility, network,
point-to-point, propagation, spectrum, stats, traffic-control, virtual-net-device): 20 shared
libraries, 29.7 MB of text (38.9 MB on disk), of which `libns3.46-nr.so` is 11.6 MB; the build
took 6 min 58 s wall and 1.57 GB peak memory. 5G-LENA's `model`, `helper` and `utils` are 410
files, 120 897 lines of `.cc` and 52 480 of headers.

A minimal gNB+UE scenario needs much less than the modules: `tests/scenarios/nr_scenario.hpp`
is one gNB and one UE, no EPC (so none of ns-3's IP stack runs: IPv4 datagrams are handed to the
gNB's `NetDevice` with the bearer tag, as 5G-LENA's RAN-only examples do), 3.5 GHz, 20 MHz,
numerology 1, 3GPP UMi with LOS forced and no shadowing, ideal direct-path beamforming,
isotropic 1x1 antennas, 1000-byte datagrams every 200 us from 0.4 s; goodput is counted from
0.5 s to 1 s. Without an EPC two of NrHelper's defaults have to be set by hand, as it sets them
itself when it has one: RLC UM on the gNB's bearers (its default, RLC saturation mode, has no
PDCP and carries nothing) and no RLC saturation mode at the UE (it generates uplink filler the
gNB cannot hand up). Its link closure (`sim/third_party/ns3/PROVENANCE.md`, "5G-LENA") is 253
objects, 169 of them not already vendored - 127 of 5G-LENA, 42 of ns-3 - and 218 new headers:
**160 948 non-blank lines** added to the subset (5G-LENA 131 432, ns-3 29 516).

What hosting it took, beyond copying: five more globals per world (the phased-array id counter
and its matrix of out-of-date antenna pairs, BuildingList, the NR spectrum-model cache, the UE
MAC's random-access preamble counter, the ideal RRC's handover maps); NrHelper's file traces
(`NrPhyRxTrace`, `NrMacRxTrace`, whose files are static members written while running) refused
in a world by name; seven name tables made `const` and read with `find` instead of `operator[]`;
a static `ObjectFactory` in `TcpOption::CreateOption` made the call's own; two includes of
`*-module.h` aggregates replaced by the headers used (with them the header closure was 671, not
218). Every static of the 169 new objects is classified in `tools/static-inventory.tsv`.

Two more upstream habits of the kind "Shared state" describes turned up on the first hosted run
and are fixed the same way: twelve classes registered their TypeId on first use (the gNB RRC
makes an `NrDataRadioBearerInfo` when the bearer is set up, inside an event) and are registered at
static initialisation now; and three of the seven name tables above (the TDD pattern's, which a
UE's PHY reads when the gNB's pattern reaches it) were found by the inventory of the Debug build,
where they are not inlined away.

**The result.** `test_nr.cpp` requires hosted to equal native ns-3.46 + 5G-LENA v4.1.1 in
datagrams sent, transport blocks decoded and lost, packets and bytes received, goodput, dominant
MCS, the event digest and the model digest (every downlink transport block the gNB's MAC
schedules, every one the UE's PHY decodes with its SINR and TBLER, every datagram handed to the
gNB and up from the UE):

| distance | goodput | MCS | TBs lost | events | event digest | model lines | model digest |
|---|---|---|---|---|---|---|---|
| 20 m | 40.000 Mbit/s (all offered) | 28 | 0 of 1 198 | 53 318 | `fc43c695a9a5a283` | 8 386 | `891ef234132c3ed7` |
| 300 m | 8.224 Mbit/s | 6 | 0 of 1 198 | 53 314 | `87afb3921d5f0c4a` | 6 010 | `a9911eb639a0cfca` |
| 600 m | 1.040 Mbit/s | 0 | 600 of 1 198 | 52 139 | `00be5384b100a52b` | 4 875 | `a2a72e4756af4f9f` |

(native: `~/netlab-oracles/ns3/nr/minimal/nr_native --distance=<d>`, seed 1 run 1, ns-3.46 +
5G-LENA v4.1.1 Release shared libraries, GCC 15.2, run 2026-12-23; the hosted runs, GCC 15.2 Debug
with ASan and UBSan, give the same numbers.) Two NR worlds in two partitions on two threads give
what each gives alone, and so do an NR world and an 802.11ax world side by side. The three cases
take 57.9 s in the Debug build (17.0, 15.2 and 25.1 s).

**What it cost.** The import is 937 vendored files (was 550) and one shared library for all
three models: `libnetlab_ns3.so` is 281 MB of text in the Debug build (ASan, UBSan, `-g`). The
static inventory now checks 418 objects and 4 532 symbols (GCC 15.2 Debug), none unclassified.
Run time against native is in "Cost".


## Cost

Measured 2026-12-23 at `0f83686f` plus the timing program as committed with this text, on this
machine, with the machine shared (load average 23-37): every figure is the best of 7 or 9 runs
pinned to one core (`taskset -c 6`). netlab: Release (`-O3`, no sanitizers), GCC 15.2. Native:
ns-3.46 Release (`-O3`), GCC 15.2, upstream's shared libraries. "run" is the simulation alone
(the kernel's `run_to_completion`; native `Simulator::Run`), as the native drivers' `run_s`
measures it.

| scenario | native ns-3.46 (shared libraries) | native, in-process (`NativeWorld`) | hosted | hosted / native |
|---|---|---|---|---|
| wifi 5 m (110 028 events) | 0.185 s | 0.184-0.189 s | 0.189-0.191 s | 1.02-1.03 |
| wifi 40 m (90 909 events) | 0.124-0.125 s | 0.126-0.129 s | 0.130-0.131 s | 1.04-1.06 |
| p2p (7 393 events) | 0.007-0.010 s | 0.008-0.012 s | 0.008-0.013 s | too short to resolve on a shared machine |

The hosted run costs 2-6 % over native on the wifi model. Up to 2 % of it is the subset itself
(the in-process native run: the same ns-3 code with atomic reference counts, linked statically);
the rest is the kernel event behind every ns-3 event. Building
and destroying the model adds under 1 ms either way. Every timed run gave the gate digests.

Size: the 249 vendored objects are 8.51 MB of text (Release); the timing program, which links
them with the kernel, is 8.23 MB of text (11.5 MB on disk). Native ns-3.46 for the same models
loads 11 shared libraries with 18.87 MB of text (24.9 MB on disk): the subset is the measured
closure, not the modules. Source: 97 980 lines of ns-3 C++ and 80 275 of headers (non-blank).

In the Debug build with ASan and UBSan (the development build), `netlab_ns3host_tests` takes
104 s, almost all of it the 802.11ax worlds (26 s and 22 s for the two wifi cases) and the 128
p2p worlds of the partition test (9 s).

**With 5G-LENA** (measured 2026-12-24 at `106ebdb0`, the same way: `netlab_ns3host_bench 7` twice,
each scenario's figure the best of 7 runs on core 6, the machine shared at load average about 21).
netlab: Release (`-O3`, no sanitizers), GCC 15.2; for this timing tree GCC's `-O3`-only
warnings were not errors (see the note below). Native: ns-3.46 + 5G-LENA v4.1.1 Release, GCC
15.2, upstream's shared libraries (`nr_native`, best of 7, interleaved with the two bench runs).

| scenario | native ns-3.46 + 5G-LENA (shared libraries) | native, in-process (`NativeWorld`) | hosted | hosted / in-process |
|---|---|---|---|---|
| nr 20 m (53 318 events) | 0.066-0.139 s | 0.0741-0.0752 s | 0.0755-0.0767 s | 1.02 |
| nr 600 m (52 139 events) | 0.099-0.111 s | 0.0619-0.0629 s | 0.0628-0.0639 s | 1.02 |
| wifi 40 m (90 909 events) | | 0.1169-0.1173 s | 0.1198-0.1206 s | 1.03 |
| p2p (7 393 events) | | 0.0115-0.0122 s | 0.0118-0.0125 s | 1.02-1.03 |

Hosting the NR model costs about 2 % over the same code run natively in the same process, as for
wifi. Against upstream's shared libraries the machine was too loaded to resolve a ratio: the same
native binary gave 0.066 s and 0.139 s for the 20 m run in two batches minutes apart (wifi 5 m
was as unstable in the bench itself and is left out). Every timed run gave the digests of
"5G NR" and "802.11ax".

Size: the 418 vendored objects are one library, `libnetlab_ns3.so`, of 21.50 MB of text (27.3 MB
on disk) in Release; native ns-3.46 with 5G-LENA is 20 shared libraries of 29.7 MB of text
(38.9 MB). Building the 418 objects took 241 s of wall time with 8 jobs on the shared machine
(Release); in the Debug build the library is 281 MB of text. `netlab_ns3host_tests` took 310 s
in the Debug suite run with five other suites beside it, of which the three NR cases are 58 s
alone.

A note on the Release build: GCC 15.2 at `-O3` reports warnings `-O0` does not, and `-Werror`
makes them errors - `maybe-uninitialized` in `sim/modules/atm/src/attributes.cpp`,
`stringop-overflow` in `sim/modules/bgp/src/formats.cpp`, and in the reference C of
`sim/modules/refport` `maybe-uninitialized`, `stringop-truncation`, `unused-result` and a
redefinition of `NDEBUG` (the reference defines it; CMake's Release flags do too). None is in this module. The timing tree was
configured with those warnings demoted and the reference C built without `-DNDEBUG`.

## Not done

- ns-3 models exchange packets with netlab models only as `sim/modules/ns3dev`'s devices do:
  one world per owning process model, packets crossing as sizes over packet streams.
- The subset is the closure of the three gate models. A model that reaches further (a TCP/IP
  stack, `SpectrumWifiPhy` with a spectrum channel, mobility, 5G-LENA with an EPC, handover, or
  its file traces) needs the closure measured again with `tools/closure.py` and its globals
  classified; NrHelper's file traces are refused in a world by name.
- 5G-LENA is hosted at the ns-3 level only: there is no `sim/modules/ns3dev` device for a gNB or
  a UE yet, so a network document cannot place one.
- `ScheduleWithContext` from another thread (ns-3's real-time path) has no meaning here: a world
  runs on whichever thread runs its partition, one event at a time.
