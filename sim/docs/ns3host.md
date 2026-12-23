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
object of the 249 objects against `sim/third_party/ns3/tools/static-inventory.tsv`; one that no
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

## Not done

- ns-3 models exchange packets with netlab models only as `sim/modules/ns3dev`'s devices do:
  one world per owning process model, packets crossing as sizes over packet streams.
- The subset is the closure of the two gate models. A model that reaches further (a TCP/IP stack,
  `SpectrumWifiPhy` with a spectrum channel, mobility) needs the closure measured again with
  `tools/closure.py` and its globals classified.
- `ScheduleWithContext` from another thread (ns-3's real-time path) has no meaning here: a world
  runs on whichever thread runs its partition, one event at a time.
