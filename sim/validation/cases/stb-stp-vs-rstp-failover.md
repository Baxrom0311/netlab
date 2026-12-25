# Case notes: `stb-stp-vs-rstp-failover`

**State: declared; not captured on the reference side, not built on ours.** There is no
`ValidationCase` of this name yet. This file exists first so that the seed list, the run, the
windows, the statistics and the band rule are in the history before any capture
(`sim/docs/validation.md` section 8, step 5). Section 4, the reference side's setup, is shared with
`rpg-self-similar-vs-exponential` and `stb-root-and-path-cost`, which point here.

## 1. What the case is

Two of the reference's own example scenarios, `STB/STP_vs_RSTP_1D` and `STB/STP_vs_RSTP_1w`: one
topology run once under each spanning-tree protocol. Read from the attribute dumps of the two
installed network models, taken through the reference's model library on 2026-12-24 (producer:
`nlgen net`, the dumps kept outside this repository):

* Four bridges, `BRIDGE 1`, `BRIDGE 3`, `BRIDGE 4` and `BRIDGE 5` (`ethernet16_bridge_adv`;
  `BRIDGE 3` is the derived `ethernet16_bridge`), every one at bridge priority 0 with default
  timers. `Spanning Tree Protocol` is `STP (802.1D)` on all four in `_1D` and `RSTP (802.1w)` on all
  four in `_1w`. A textual comparison of the two dumps' attribute listings shows those four lines
  and nothing else.
* Two hubs, `LAN B` and `LAN E` (`ethernet16_hub`), and ten `100BaseT` links that close one ring:
  `BRIDGE 3` - `LAN B` - `BRIDGE 1` - `BRIDGE 4` - `LAN E` - `BRIDGE 5` - `BRIDGE 3`. Port costs are
  set on some ports (5 and 100 appear) and left link-speed based on the others.
* Four `ethernet_station_adv` stations, full duplex. `Source` (address 0, on `BRIDGE 3`) sends to
  addresses 1 to 3: start `constant (5.0)`, ON `constant (99.9)`, OFF `constant (0.01)`,
  interarrival `exponential (0.01)`, size `uniform (46, 1500)`. `Dest_1` (on `BRIDGE 5`), `Dest_2`
  (on `LAN E`) and `Dest_3` (on `BRIDGE 1`) send nothing.
* One `Failure Recovery` node: the link `BRIDGE 4 <-> LAN E` fails at 60 s and recovers at 140 s.

The scenario's own run is 200 s with seed 128, and its simulation sequence sets sixteen simulation
attributes (section 4.5), of which `Switch Sim Efficiency` = `Disabled` is the one that matters
here: with it enabled the bridges stop running the spanning tree after the initial set-up, and the
failure at 60 s is never answered.

What the scenario exists to show is **when** traffic reaches each destination: after the start,
after the failure and after the recovery, under the timer ladder of 802.1D against the rapid
transitions of 802.1w. The existing `eth-switched-lan` case steps over convergence; this one is
about it.

## 2. Declared before the capture (2026-12-25)

**What had been seen when this was written.** One run of each of the two private copies (section
4) with the scenario's own seed 128, which is not in the list below, **without** the simulation
attributes, through the scenario's own probe list, which records a hundred buckets a vector and not
the samples: 1 744 090 events (`_1D`) and 1 744 123 (`_1w`), each ended by itself at 200 s
(producer: the runs' own summaries and `op_cvov -vector_header`, 2026-12-25). Their log says the
bridges stopped the spanning tree after set-up, so these two runs are **not** the scenario and no
number of theirs is quoted as one; they showed that the copies compile, link and run, and which
vectors the probe list writes. No run with the scenario's attributes has been made. No band below
was sized from them: the bands are a rule.

**Seeds.** The first twenty four-digit blocks of the decimals of pi, in order:
1415 9265 3589 7932 3846 2643 3832 7950 2884 1971 6939 9375 1058 2097 4944 5923 0781 6406 2862 0899.
The same list for both scenarios.

**Run.** 200 s, the scenario's own length, with the sixteen simulation attributes of the scenario's
own sequence file (section 4.5).

**The probes record every value.** The scenario's probe list is copied with each probe's capture
mode set to `normal`, as every other case's probe list has it, so that a reduction is taken over
the samples on both sides and not over bucket means.

**Statistics and windows, 85 per scenario, 170 in all.**

| what | statistic | reduction | windows | numbers |
|---|---|---|---|---|
| delivery to each destination | `Ethernet.Traffic Received (bits/sec)` of `Dest_1`, `Dest_2`, `Dest_3` | sum per time | the twenty windows [10k s, 10k + 10 s), k = 0 to 19 | 60 |
| spanning-tree traffic of each bridge | `Bridge.BPDU Traffic Sent (bits/sec)` and `Bridge.BPDU Traffic Received (bits/sec)` of the four bridges | sum per time | [0, 60), [60, 140), [140, 200) | 24 |
| delay | global `Ethernet.Delay (sec)` | mean | [5, 200) | 1 |

The ten-second grid is fixed by the run and by nothing seen in it: its edges fall on the failure
(60 s) and the recovery (140 s), and it is the same for both protocols. A window in which a
destination is cut off reads zero, one in which it is served reads the source's rate to that
destination, and the window holding a transition reads the fraction of it that was served, so the
instant of each transition is resolved to well under ten seconds by one number.

**Window edges.** The delivery statistics are written at packet arrivals, which are Poisson, so no
sample sits on an edge with positive probability. The BPDU statistics are written on timers and may
sit on an edge. If any reference run holds a BPDU sample within 1 ms of an edge of its window, that
statistic in the two windows sharing the edge is taken out of the comparison and named here; the
window is not moved.

**Bands.** The rule of `sim/validation/cases/mm1-queue.md`: four times the standard error of the
difference of the two twenty-run means, each side's standard error being its own measured per-run
standard deviation over sqrt(20), the two added in quadrature, rounded UP to one significant
figure, relative to the reference's mean. Two cases the rule does not reach are fixed now:

* a number that is the same in all twenty runs on both sides is deterministic and is compared as
  one, with the absolute band 1e-9 the harness's other exact comparisons carry;
* a window in which the reference delivers nothing in all twenty runs is compared as zero with
  that same band: our side delivering anything there is a failure, not a small difference.

The numbers can only be filled in when both sides have run. The rule is fixed now, and a band is
never loosened afterwards.

**What would make a number inconclusive rather than failing.** A transition window whose per-run
spread on either side is so wide that the equivalence test cannot conclude; the report then says
inconclusive and the neighbouring windows carry the reading.

**What a failure would mean.** A delivery window outside its band is a difference in when a port
starts or stops forwarding: a timer value, a transition the protocol takes or does not take, the
detection of the failure. It goes to `sim/docs/reference-findings.md` under its own name and the
gate pins the verdict until it is settled.

## 3. What the case does not test

* Port roles and states directly. The reference publishes neither as a statistic; they are read
  through where traffic flows. `stb-root-and-path-cost` reads the tree itself the same way.
* The `Switch` and `VLAN` statistic groups of the probe list. The two runs seen so far wrote no
  vector of either group for a bridge, and what they hold under the scenario's attributes has not
  been seen; they can be added only by a new declaration.
* The six global `Http` probes of the probe list. No application is present.
* MSTP, PVST and link aggregation: the scenarios configure neither.

## 4. The reference side's setup, shared by the three cases

Cases `stb-stp-vs-rstp-failover`, `rpg-self-similar-vs-exponential` and `stb-root-and-path-cost`
run six of the reference's scenarios. None of the six runs from the installation as it stands, and
nothing may be compiled into the installation, so each is run as a private copy. This section
names every way in which a copy is not the installed scenario. Everything it cites is outside this
repository, under `~/netlab-oracles/opnet/ema/` (scripts in `src/nlvc/`, evidence in
`refroot/validation-candidates/rebuild124b-2026-12-25/` and `probe2-2026-12-25/`).

### 4.1 The hub and the RPG station are private copies

The installation holds no compiled object of the process model `ethernet_hub_v2`, nor of
`rpg_dispatcher`, `rpg_flow`, `rpg_mgr`, `rpg_onoff_source` and `rpg_source`. They are copied under
private names (`NLVChubp`, `NLVCrdis`, `NLVCrflo`, `NLVCrmgr`, `NLVCronf`, `NLVCrsrc`), with the
names by which they call each other rewritten (seven places in `rpg_mgr`, two in
`rpg_dispatcher`). The node models that run them are copied as `NLVChuba` (from
`ethernet16_hub_adv`) and `NLVCrpgs` (from `ethernet_rpg_station_adv`), and the hub and RPG-station
nodes of the six networks name those.

### 4.2 The stations run `NLVCsink`, the installed sink with one transition removed

`ethernet_station_adv` runs the process model `sink`, and the installation's `sink` carries a local
edit: a second, unconditional transition out of its `DISCARD` state. With it a run aborts at the
first delivered packet with "Multiple true transitions from state (DISCARD)" (seen: `_1D`, 60 s,
seed 128, at 5.01004 s in `Dest_1.sink`). The stations therefore run `NLVCstaa`, a copy of
`ethernet_station_adv` whose sink is `NLVCsink`: the installed `sink` with that one transition
removed, which is the stock behaviour.

Measured on the dumps of the installed `sink` and of `NLVCsink` (`sinkdiff.py`): one transition
removed, `DISCARD` to another state; one transition left out of `DISCARD`, to `DISCARD` itself,
with an empty condition; 16 of 16 model-level attributes equal. This is a deviation of the
reference setup from the installation, made to restore the behaviour the model ships with.

### 4.3 The gate: only `model` differs

A copy is accepted only if a dump of it, taken through the reference's model library, equals the
dump of the installed scenario in every component of every node, except the `model` value along
the stated renames (`gate124d.py`). Result for the six networks (2026-12-25): pass for all.

| network | scenario | nodes | `model` renamed on |
|---|---|---|---|
| `NLVC1D`, `NLVC1w` | `STP_vs_RSTP_1D`, `_1w` | 11 | 2 hubs, 4 stations |
| `NLVC2` | `self_similar_vs_exponential` | 7 | 2 hubs, 2 RPG stations, 2 stations |
| `NLVC4a`, `NLVC4b`, `NLVC4c` | `initial`, `new_root`, `new_port_path_cost` | 16 | 2 hubs, 10 stations |

The gate is rerun on the networks as rebuilt for the capture, and a capture does not start on a
network that fails it.

**One accepted difference, case 2 only.** On `central_switch` 50 leaves under
`Switch Port Configuration` differ in their *intended* flag and in no value. A control copy made
with no rename at all shows the same change, so it is an effect of reading and writing the model
through the library and not of the renames. It was accepted on a condition measured in a run:
section 4.4.

**Drawing-only differences.** The same read and write changes annotation, subnet-view and link
drawing components: defaults written out, intended flags dropped, the links' arrowhead, line-style
and symbol components gone, one view origin moved. The node-model copies write out the defaults of
`delay`, `ecc threshold`, `doc file`, `icon name` and `tooltip` and drop the intended flag of
`color`. None of these is read by a simulation. Node positions, which decide the distance-based
link delays, are unchanged.

### 4.4 The probe node of case 2

To settle the `central_switch` difference, one run of case 2 carried an extra node, `NLVCspy`,
whose process reads the switch's effective `Switch Port Configuration` at time 0 through the
kernel's attribute interface and prints it. 753 values were compared with the values the installed
scenario's dump declares: 753 equal, 0 differing (`spy2cmp.py`, run of 2026-12-25, 100 s, seed 128,
with the scenario's four simulation attributes; 5 953 749 events). The limit of that check: it
reads the copy's effective values in a run and compares them with what the original *declares*; no
run of the original exists to read.

The probe node belongs to that one run. **The capture runs do not carry it**: they run `NLVC2`,
the seven-node copy the gate passed.

### 4.5 The simulation attributes: on the command line, checked against the run's own record

A scenario's simulation sequence file sets simulation attributes, and a bare batch run does not
apply them. They are read from each scenario's `.seq` by a script (`seqattrs.py`) and passed on the
command line as generated, never typed.

| scenarios | attributes set | the ones named after a model present here |
|---|---|---|
| `STP_vs_RSTP_1D`, `_1w` | 16, the same in both | `Switch Sim Efficiency` `Disabled`, `Eth Hub Optimization` `disabled` |
| `initial`, `new_root`, `new_port_path_cost` | the same 16 names; one value differs from the two above | `Switch Sim Efficiency` `Enabled`, `Eth Hub Optimization` `disabled` |
| `self_similar_vs_exponential` | 4 | `Eth Hub Optimization` `Enabled`, `RPG Flow Info File` `Not Used`, `RPG Start Time` `0.0`, `Switch Sim Efficiency` `Enabled` |

The other fourteen names of the STB sequence files are, by their names, those of IP, RIP, RSVP,
IGMP, ARP, label switching, background traffic and the tracer; the scenarios' process models are
Ethernet, bridge and failure-recovery models only.

**The check.** Every capture run keeps its output-vector file, and a decoder of ours
(`ovattrs.py`) reads back from it the seed, the duration and every simulation attribute the run
recorded. A run counts as a capture only if every attribute its `.seq` sets is there with the
`.seq`'s value (`run124.sh`); otherwise it is refused. The decoder was validated on the case-2
probe run's file: seed 128, duration 100, the four attributes equal to the `.seq`, `RPG Start Time`
read as 0.0.

**Open when this was written.** Whether a run records an attribute that no model in it declares -
the fourteen above - is not known; the first STB capture run shows it. If it does not, the rule for
those names is decided before the remaining captures and written here.

**Measured on the first run (2026-12-25, after the declaration was committed).** `NLVC1D`, seed
1415, 200 s, the sixteen attributes on the command line as generated; the six networks had been
rebuilt with every probe's capture mode `normal` and had passed the gate again. The run ended by
itself, 1 540 492 events, and the installation's listing did not change. Its output-vector file
records two simulation attributes and no more:

| recorded as | number | symbol | the `.seq` sets |
|---|---|---|---|
| `Simulation Efficiency.Switch Sim Efficiency` | 0.0 | `Disabled` | `Disabled` |
| `Simulation Efficiency.Eth Hub Optimization` | 0.0 | none | `disabled` |

So a run records the attributes a model in it declares, and the fourteen others are not recorded.
The check therefore refused the run as a capture, as it is written to, and **no vector of it was
exported and no further run was made**. Two things are open and are decided before any capture:

* the fourteen unrecorded names. They are on the run's generated command line, which is kept. In
  the reference's source, searched for the quoted names, thirteen of them appear only in files of
  IP and the routing protocols, RSVP, MPLS, the application layer, UMTS and the background-traffic
  source. The fourteenth, `Traffic Scaling Factor`,
  is also read by `oms_bgutil.ex.c`, `oms_bkg_util.ex.c` and `oms_sim_attr_cache.ex.c`, which serve
  the `*_bgutil` pipeline stages these scenarios' links name; each of the three falls back to 1.0
  when the attribute does not exist, and 1.0 is what the `.seq` sets;
* `Eth Hub Optimization`. The `.seq` holds `disabled` in lower case, the declaring model
  (`ethernet_hub_v2`) spells its two symbols `Disabled` and `Enabled`, and the run records the
  number 0.0 with no symbol. In the case-2 probe run the same attribute, set to `Enabled`, is
  recorded as 1.0 with the symbol. That 0.0 is `Disabled` is therefore an inference from the
  attribute being a toggle, not a reading.

The private copies were removed from the reference machine after the run and its three listings
equal the ones taken before.

### 4.6 Two words of two derived node models are unread

The installed scenarios name derived node models that the library cannot read: `ethernet16_hub`
(derived from `ethernet16_hub_adv`) and `ethernet_rpg_station` (from `ethernet_rpg_station_adv`).
The copies are made from the parents, and the gate of 4.3 compares the *nodes'* effective
attributes, which is where a derived model's overrides arrive. Two words of the derived files'
self-description remain that we cannot interpret and that differ from the parent's:

| file | offset | value | parent's value |
|---|---|---|---|
| `ethernet/ethernet16_hub.nd.d` | 2672 | 5 | 0 |
| `traf_gen/ethernet_rpg_station.nd.d` | 2401 | 1 | 0 |

Across the 480 derived node models of the installation that have their parent beside them, neither
word tracks anything we could count. They are recorded as unread, not as harmless.
