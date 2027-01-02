# Case notes

A validation case *is* `sim/modules/validate/src/cases.cpp`: the harness reads a `ValidationCase`
value and nothing else, and `tests/test_cases.cpp` recomputes every checked-in analytic number from
the case's own parameters. Nothing here is read by any program.

This directory holds the long form of a case's justification, for cases whose argument does not fit
in a comment: why each parameter has the value it has, why the operating point was chosen, how to
reach a different one, and the recipe for building the matching scenario inside the reference
simulator. One file per case, named after its id.

| file | case |
|---|---|
| `aloha-bus-collisions.md` | 120 transmit-only stations and one monitor on a shared bus, at three offered loads: which ALOHA the scenario realises and how that was established, the bands re-derived from the measured spread on both sides, and the second reading on collision behaviour - the one that found E-V6 confined to deference |
| `dist-outcome-visualizer.md` | the reference's own example scenario, unchanged, run on our side by the reference's own `dist_source`: the means of gamma, exponential and normal outcomes over twenty seeds, and the reference gamma's finite support (finding N10) |
| `eth-coax-bus-csmacd.md` | shared coaxial Ethernet segment, four stations, collision-free operating point |
| `mm1-queue.md` | the textbook single-server queue: closed form, reference simulator and us on the same six numbers, and why the queue is M/G/1 rather than M/M/1 |
| `udp-app-throughput.md` | one application's traffic over UDP over IP across a router: the whole stack above the link |
| `rip-convergence.md` | RIP on a line of five routers: converged tables, a mid-run link break read while the poisoned routes are still held, update traffic |
| `ospf-convergence.md` | four routers in one OSPF area over five point-to-point links; one link fails at 120 s and the network re-converges |
| `ptp-link-throughput-delay.md` | one periodic source over one point-to-point link: the smallest case in the suite, and the one that settled how a duplex link statistic is named |
| `atm-uni-svc-call.md` | one ATM switched call from a UNI source through a cross-connect to a UNI destination, built from the reference's own process models: sixteen numbers, eight with a closed form. Captured 2026-12-25 in the fourth VM batch, after one pruned child list and two network-level external files (section 4.6). The capture found finding K124, our ATM cell charged as 808 bits, not 424. With it fixed, 16 pass of 16 (section 4.9). The batches also verified K121 and measured K2 wrong for every attribute kind |
| `atm-cbr-ubr-priority.md` | a CBR and a UBR call into one ATM switch port, the reference's own process models: why CBR and not rt-VBR reaches the queue manager's priority path at the default configuration (the two-level pool), twenty-two numbers, eight with a closed form, declared 2026-12-25 before its capture and captured the same day: 22 pass of 22, the delays within 21 ps (our picosecond grid along a cell train). Finding K125, the switch's port rows. |
| `stb-stp-vs-rstp-failover.md` | **declared and captured on the reference side 2026-12-25, not built on ours**: the reference's own `STB/STP_vs_RSTP_1D` and `_1w`, a ring of four bridges with a link failure at 60 s and recovery at 140 s: delivery to three destinations in twenty ten-second windows under each protocol. Its section 4 names every way the private copies of these three cases differ from the installed scenarios |
| `rpg-self-similar-vs-exponential.md` | **built and compared 2027-01-01** as `rpg-self-similar-vs-exponential` (eighty runs a side, 17 of 17 inside their bands; the self-similar pair's bands are wide, see section 7): the reference's own `RPG_Traf_Gen/self_similar_vs_exponential`: a self-similar and an exponential source at nearly the same mean rate, told apart by the queue in front of each sender |
| `stb-root-and-path-cost.md` | **built and compared 2026-12-30** as `stb-initial`, `stb-new-root` and `stb-new-port-path-cost` (17, 19 and 21 pass of 21, the rest inconclusive, none failing; open finding W50): the reference's own `STB/initial`, `new_root` and `new_port_path_cost`: which ring link the tree blocks as a bridge priority and then a port cost are changed, read through switch and hub rates |

The other cases' arguments live in their `description`, `comment` and `opnet_note` fields and in
the `meta` lines of their reference file, which is enough for them; a case only needs a file here
once its justification is longer than that.

## Specifications: cases that do not exist yet

The files below are a different kind of document and are labelled as such in their own first line.
They are **specifications written before any reference data exists**, one per module that had no
OPNET comparison case at all as of 2026-12-17: `bgp`, `eigrp`, `isis`, `mpls`, `multicast`, `arp`,
`atm`, `framerelay`, `wireless`. None of them has a `ValidationCase` in `cases.cpp`, a runner, an
`analytic.ref` or an `opnet.ref`. Each says what topology and configuration is to be run on both
sides, which statistics are to be compared by their exact registered names and at what dimension,
what the acceptance band is and where that number comes from, what would make the case inconclusive
rather than failing, and what the case does **not** test.

They are written down in advance on purpose. `sim/docs/validation.md` section 8 step 5 requires a
seed list and a band to be declared before a capture, so that the history shows the order; these
files extend that discipline to the whole case definition. Several of them conclude that a quantity
a reader would expect to be compared **cannot** be - and say so in writing rather than carrying a
target that could never pass.

| file | module | the comparison, and its honest limit |
|---|---|---|
| `eigrp-line-convergence.md` | `eigrp` | five routers in a line, one AS, a link broken at 60 s: traffic rates, routing-table size and the forwarding table at three instants. Nearly deterministic on both sides - the protocol draws one jitter of at most 1e-5 s - so almost everything is exact. **Convergence duration is not comparable**: neither of our two Duration series is ever written |
| `isis-l1-l2-convergence.md` | `isis` | four routers, one level-1 area, five links, one failure: the forwarding tables at two instants and **nothing else**. The first case whose entire evidence would come through the OT routing-table channel. **No traffic comparison is possible**: the reference registers none of its nine declared statistics, so it writes no sample, and the PDU wire size is unsettled by a factor of up to nine. Corrects two claims of `sim/docs/spec-isis.md` section 18.1 |
| `bgp-two-as-prefix-exchange.md` | `bgp` | four routers, two ASes, one eBGP and two iBGP sessions, ten prefixes each: message counts per type index, and the Loc-RIB read through the OT channel. **Blocked structurally**: the `tcp`/`ip_encap` ICI mismatch means BGP has no real forwarding path, and a case on the relay stub is not a parity claim. **Convergence duration is impossible** - the four names are declared and never registered |
| `mpls-rsvp-te-signalling.md` | `mpls` | four label-switching routers in a line, one RSVP-TE LSP: Path and Resv message rates and the path, reservation and blockade state counts. **The data plane is unreachable** - `ip` never invokes the MPLS manager - so no label operation is observed. Asks for three repairs first, including `LSP.Setup Time (seconds)`, which is registered by a function nothing in `src/` calls |
| `igmp-pim-sparse-join.md` | `multicast` | a source, an RP, two routers and two receivers on two segments: the IGMP exchange, the PIM control and register traffic, and the replication ratio at the IP layer. **The four `IP Interface.*` names are not comparable** - a measured group/name composition mismatch plus the reference's background traffic in the same series - and the two network-wide convergence series are not registered here |
| `arp-resolution-and-ageing.md` | `arp` | four stations and a learning bridge, `eth-switched-lan`'s topology with a real IP stack, the cache timing out repeatedly. **ARP registers no statistic on either side** - not one - so the case is built entirely out of Ethernet and IP statistics, including a station nobody addresses whose received traffic is purely flooded ARP requests. **Blocked structurally**: ARP cannot run next to the real `ip` or `ethernet` modules today |
| `atm-aal5-pvc-switching.md` | `atm` | two hosts, one switch, one CBR PVC, AAL5, at a lossless uncongested point: the cell and AAL5 delays, the per-class delays, the cell-loss ratio and the switch's per-port rates. Our two process models against the reference's twenty-one, of which sixteen have no counterpart. **`ATM Switch.Cell Latency (secs)` is a different quantity under the same name**, the nine `ATM VC.*` names are never written, and the loaded regime is where four structural differences live, so it is named as not writable today |
| `framerelay-pvc-cir-policing.md` | `framerelay` | two FRADs and one switch, offered above Bc and below Bc+Be, so the policer tags and discards nothing: seventeen per-PVC numbers including the discard-eligible fraction recovered as a `mean` over a 0/1 status series. All 35 names attested verbatim, both directions. **The two network-wide series are not comparable** (scope and write trigger), and the reference installs its hops with in-band administrative frames our side does not model |
| `wlan-dcf-two-station.md` | `wireless` | **measured 2026-12-23, no longer a specification**: two stations ten metres apart, no AP, clean channel, against twenty runs of the reference's own WLAN models. All 29 numbers agree since W47, W40, W41, W42 and W43 were fixed (measured 2026-12-24; 22 at the capture), and the file maps each line that did not to its finding. It also records what the specification predicted wrongly (the media access delay, the attempt count, that the stage sources could not be had) |

**Clean-room check run on the nine.** `sim/tools/opnet/cleanroom_scan.py` was run over all nine
files against the whole of the reference install (`/home/user/opnet_std/std`, every tree). It
reports **96 overlapping windows and no other overlap**: every one of them is a run of words inside
a registered **statistic name**, except three that are runs of words inside an **attribute** name -
the Frame Relay switch's congestion-ladder thresholds, the ATM switch's ABR allowed-cell-rate
series, and EIGRP's K-value list. Statistic and attribute names are facts and have to be exact,
because the harness compares by name; there is no prose, code or comment overlap of any kind. That
is the same result, and the same explanation, as the check recorded in `sim/docs/atm.md`, whose 54
hits were all runs of words inside its per-class statistic-name tables.

Five of the nine - `eigrp`, `isis`, `atm`, `framerelay` and (bar two naming repairs) `wireless` -
are blocked only by mechanical work: a library on `netlab_validate`'s link line, a runner, a case
entry, a raised `--require-pass` and an EMA generator outside the repository. Four - `bgp`, `mpls`,
`arp`, and `multicast` for part of its compared set - are blocked by a structural gap that each file
names in its second section.

**Clean-room rule**, as everywhere under `sim/`: a note here may describe the reference
simulator's behaviour in our own words and quote numbers we measured, with their provenance. It may
not contain its model files, its project files or its documentation text.
