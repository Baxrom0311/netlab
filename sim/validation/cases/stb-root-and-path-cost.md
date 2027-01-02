# Case notes: `stb-root-and-path-cost`

**State: built and compared (section 7, 2026-12-30).** Three cases, one per scenario:
`stb-initial`, `stb-new-root` and `stb-new-port-path-cost`, 21 numbers each. The tree, both hubs,
the ten stations and the frame delay agree with the reference in all three. Six switch frame
rates, four in `stb-initial` and two in `stb-new-root`, are INCONCLUSIVE inside their bands: open
finding W50 (`sim/docs/reference-findings.md`). This file was written before any capture, so that
the seed list, the run, the window, the statistics and the band rule are in the history first
(`sim/docs/validation.md` section 8, step 5); sections 6 and 7 were added when our side was built.

## 1. What the case is

Three of the reference's own example scenarios, `STB/initial`, `STB/new_root` and
`STB/new_port_path_cost`: one ring of four switches whose spanning tree is moved twice by
configuration, first by a bridge priority and then by a port cost. Read from the attribute dumps of
the three installed network models, taken through the reference's model library on 2026-12-24
(producer: `nlgen net`, the dumps kept outside this repository):

* Four `ethernet16_switch` switches, all `RSTP (802.1w)` with default timers, and two
  `ethernet16_hub` hubs, `node_4` and `node_5`. The ring, with the names of `initial`:
  `SWITCH A` - `SWITCH B` - `node_4` - `ROOT` - `node_5` - `SWITCH C` - `SWITCH A`. The two links
  through `node_5` are `10BaseT`; the other fourteen links are `100BaseT`.
* Ten `ethernet_station_adv` stations, full duplex, four on `SWITCH A` (`node_14` to `node_17`) and
  six on the switch opposite it (`node_20` to `node_25`). Each: start `constant (10.0)`, ON
  `constant (119.9)`, OFF `constant (0.1)`, interarrival `exponential (0.5)`, size
  `uniform (46, 1500)`, destination range from the minimum to the maximum address.

| scenario | what it sets | names |
|---|---|---|
| `initial` | every switch at bridge priority 32768, every port cost link-speed based | `SWITCH A`, `SWITCH B`, `SWITCH C`, `ROOT` |
| `new_root` | the switch `initial` calls `SWITCH C` at priority 30000 | that switch is now named `ROOT`, and the one `initial` calls `ROOT` is `SWITCH D` |
| `new_port_path_cost` | as `new_root`, and port `P2` of `SWITCH D` at cost 50; by its index that is the port on the 10 Mbit/s link to `node_5` | as `new_root` |

The scenarios' own run is 120 s with seed 128, and their simulation sequences set the same sixteen
simulation attributes with the same values in all three, among them `Switch Sim Efficiency`
`Enabled` and `Eth Hub Optimization` `disabled`.

What the three exist to show is which ring link the tree blocks in each configuration. The
reference publishes no port role as a statistic, so it is read where the scenarios' own probe
lists read it: in what each switch receives and forwards and in what crosses each side of the ring.

## 2. Declared before the capture (2026-12-25)

**What had been seen when this was written.** One run of each of the three private copies (section
4) with the scenarios' own seed 128, which is not in the list below, **without** the simulation
attributes on the command line, through the scenarios' own probe lists, which record a hundred
buckets a vector and not the samples: 101 630 events (`initial`) and 101 635 (`new_root`,
`new_port_path_cost`), each ended by itself at 120 s (producer: the runs' own summaries and
`op_cvov -vector_header`, 2026-12-25). In the `initial` run the link `SWITCH A <-> SWITCH C`
carried 359 and 24 bit/s in its two directions where `SWITCH A <-> SWITCH B` carried 31 383 and
32 981, and `SWITCH C` forwarded nothing. Whether those runs' attribute values equal the
scenarios' was not checked, so they are not quoted as the scenario. No band below was sized from
them: the bands are a rule.

**Seeds.** The first twenty four-digit blocks of the decimals of pi, in order:
1415 9265 3589 7932 3846 2643 3832 7950 2884 1971 6939 9375 1058 2097 4944 5923 0781 6406 2862 0899.
The same list for the three scenarios.

**Run.** 120 s, the scenarios' own length, with the sixteen simulation attributes of each
scenario's own sequence file.

**The probes record every value.** Each scenario's probe list is copied with each probe's capture
mode set to `normal`, as every other case's probe list has it, so that a reduction is taken over
the samples on both sides and not over bucket means.

**Window.** [40 s, 120 s). The sources start at 10 s; thirty seconds are left out so that the
window holds the settled tree and not its formation, which is `stb-stp-vs-rstp-failover`'s
subject. Every compared statistic is written at a packet event of a Poisson source, so no sample
sits on an edge with positive probability.

**Statistics, 21 per scenario, 63 in all** (amended 2026-12-25 before any run of this case; see below).

| what | statistic | reduction | numbers |
|---|---|---|---|
| each of the four switches | `Switch.Traffic Received (packets/sec)` and `Switch.Traffic Forwarded (packets/sec)` | sum per time | 8 |
| each of the two hubs, `node_4` and `node_5` | `Ethernet.Traffic Received (bits/sec)` | sum per time | 2 |
| each of the ten stations | `Ethernet.Traffic Received (bits/sec)` | sum per time | 10 |
| the network | global `Ethernet.Delay (sec)` | mean | 1 |

Each hub sits on one of the two paths round the ring - `node_4` between `SWITCH B` and the switch
opposite `SWITCH A`, `node_5` between that switch and the fourth - so what a hub receives reads
whether its path is open, and the two links at `SWITCH A` are read through what `SWITCH B` and the
fourth switch receive and forward.

**The amendment.** As first committed this section declared twelve link numbers,
`point-to-point.throughput (bits/sec)` in both directions of the six ring links, as sum per time.
The first run made with probes in `normal` mode - `NLVC1D`, seed 1415, of
`stb-stp-vs-rstp-failover`, see section 4.5 of its notes - showed that a link statistic stays
bucketed at 101 values whatever its probe says, and a bucketed series cannot be reduced as sum per
time. The twelve were replaced by the two hub statistics, which that run shows to be written per
sample. No run of this case over the seed list existed when the change was made.

**Bands.** The rule of `sim/validation/cases/mm1-queue.md`: four times the standard error of the
difference of the two twenty-run means, each side's standard error being its own measured per-run
standard deviation over sqrt(20), the two added in quadrature, rounded UP to one significant
figure, relative to the reference's mean. Two cases the rule does not reach are fixed now, as in
`stb-stp-vs-rstp-failover`:

* a number that is the same in all twenty runs on both sides is deterministic and is compared as
  one, with the absolute band 1e-9 the harness's other exact comparisons carry;
* a number that is zero in all twenty reference runs is compared as zero with that same band.

The numbers can only be filled in when both sides have run. The rule is fixed now, and a band is
never loosened afterwards.

**The reading that matters is not a close one.** A blocked ring link carries spanning-tree frames
only and an open one carries the stations' traffic, a factor of 87 apart in the run seen (the two
links at `SWITCH A`, bucketed vectors). With two
packets a second per station the per-run spread of a rate over eighty seconds is expected to be
several per cent, so the bands will be wide; they are wide against a difference of that factor. What the bands are too wide to see is said in section 3.

**What a failure would mean.** A hub or a switch carrying traffic on one side and none on the other
is a different tree: the root election or a path-cost comparison. A switch whose received and forwarded
rates disagree with the reference's while the hubs agree is a difference in filtering or
flooding. Either goes to `sim/docs/reference-findings.md` under its own name.

## 3. What the case does not test

* Convergence timing. The window starts after it; `stb-stp-vs-rstp-failover` measures it.
* Small differences in rate. Twenty runs of eighty seconds at this load resolve a tree, not a
  per-cent difference in flooding.
* `Switch.Traffic Filtered (packets)` and `Switch.Traffic Dropped (packets)`: what their
  unbucketed series hold has not been established, and a reduction declared blind would be a
  guess. Received less forwarded carries the same information. They can be added only by a new
  declaration.
* The `VLAN` statistic group and the six global `Http` probes of the probe lists.
* The spanning tree after set-up. With `Switch Sim Efficiency` enabled, as these scenarios have
  it, the reference stops running the protocol once the tree is built.

## 4. The reference side's setup

The scenarios do not run from the installation as it stands. They are run as the private copies
`NLVC4a` (`initial`), `NLVC4b` (`new_root`) and `NLVC4c` (`new_port_path_cost`), and every way in
which a copy is not the installed scenario is named in section 4 of
`sim/validation/cases/stb-stp-vs-rstp-failover.md`, which this case shares:

* the hub's process model (`ethernet_hub_v2`) and node model are private copies (4.1);
* the ten stations run `NLVCsink`, the installed sink with one transition removed (4.2);
* the gate passed for all three with only `model` differing, on the 2 hubs and 10 stations (4.3);
* the sixteen simulation attributes go on the command line as generated from each `.seq` and are
  checked against each run's own record (4.5);
* one word of `ethernet/ethernet16_hub.nd.d` (offset 2672, 5 against the parent's 0) is unread
  (4.6).

## 5. The reference side, captured (2026-12-25)

Twenty runs of each scenario, one per seed, of the private copies, rebuilt with every probe in
`normal` mode and gated again before the first run; the amendment of section 2 was committed
before the first run of this case. Every run ended by itself inside its bound and was accepted by
the attribute check (section 4.5 of `stb-stp-vs-rstp-failover`: two attributes recorded and equal,
fourteen unrecorded and on the command line); the installation's listing was identical around
each. Events per run: 94 821 to 102 670 (`initial`), 94 889 to 105 062 (`new_root`),
95 171 to 105 545 (`new_port_path_cost`). The 21 declared vectors of every run were exported with
`op_cvov -vector_data` at 17 digits; everything is outside this repository
(`~/netlab-oracles/opnet/ema/refroot/validation-candidates/cap124-2026-12-25/`). The three
`opnet.ref` files were written from it on 2026-12-26 by `netlab-validate parse-export --case`, from
one staging file per seed holding that run's 21 exported series with carriage returns removed.

Reduced over [40 s, 120 s) by a script of ours over the exported series (`red124.py`; not the
harness, so a preview and not the reference file). Means of twenty runs:

| scenario | each switch, received packets/s | `node_4` bit/s | `node_5` bit/s | the ten stations, bit/s (per-run sd) | delay, s |
|---|---|---|---|---|---|
| `initial` | `SWITCH A` 13.59, `SWITCH B` 10.88, `SWITCH C` 0.00, `ROOT` 17.60 | 69884 | 0 | 12283 to 12827 (7 to 9 %) | 0.000201 |
| `new_root` | `SWITCH A` 13.51, `SWITCH B` 10.87, `ROOT` 0.00, `SWITCH D` 17.61 | 69537 | 0 | 12176 to 12779 (7 to 10 %) | 0.000201 |
| `new_port_path_cost` | `SWITCH A` 13.46, `SWITCH B` 0.00, `ROOT` 10.77, `SWITCH D` 17.50 | 0 | 68871 | 12142 to 12772 (8 to 13 %) | 0.000509 |

In every scenario each switch's forwarded rate has the same twenty-run mean as its received rate.
A zero is zero in all twenty runs. Read as the scenarios intend: in `initial` and in `new_root` the stations'
traffic goes round through `SWITCH B` and `node_4`, and the path through `node_5` and the third
switch carries none - lowering that switch's priority to 30000 changes its name and not where the
traffic flows; in `new_port_path_cost` it is the other way round, through the third switch and
`node_5`, the 10 Mbit/s side, and the mean delay is two and a half times as long.

## 6. Our side, and where it is not the reference's scenario

One builder, `stb-ring`, for the three cases
(`sim/modules/validate/src/case_stb_root_and_path_cost.cpp`): this product's own switch, hub, MAC and ON/OFF source, wired
port for port as the three network models have it - sixteen-port switches and sixteen-port hubs,
the stations' explicit addresses, `Priority` 30000 on the third switch and `Cost` 50 on port 2 of
the fourth where the scenarios set them, and the four port P0 addresses the scenarios configure.
The first bullet below was the first of three things on our side not read from the reference until
finding W70; the other two still are not:

* **Which switch is the root in `initial`** is now read from the reference, not assumed. With
  every priority at 32768 the root is the bridge with the lowest address, and the scenarios
  configure the address of port P0 on each switch: 0000.0000.0000 on the fourth switch (the one
  `initial` names `ROOT`), 0.0.2 on the third, 0.0.a on SWITCH A and 0.0.29 on SWITCH B. The
  reference's bridge takes its address from the lowest configured row, connected or not, so the
  order is D < C < A < B. Ours sets the same four since finding W70 (2027-01-02). Until then ours
  drew them from our automatic pool in the order the builder makes the switches, D < C < B < A:
  the same root, with A and B the other way round. The fix moved nothing: Release GCC 15.2, 20
  seeds a case, the three reports before and after were byte-identical (`sim/docs/reference-findings.md`,
  W70). So the reference's own assignment, which this bullet used to call "not established",
  is now both read and built.
* **The link delays.** All sixteen links have `delay` `Distance Based`. The node positions are
  taken as metres and the propagation speed as c; neither the unit nor the speed was
  established. At these distances the term is under a quarter of a microsecond a link, against a
  frame delay of 200 microseconds.
* **The attribute dumps truncate long lists**, so the dumps of `new_root` and
  `new_port_path_cost` read the same; the port cost was read from that model's EMA text
  instead.

Two defects of ours were found by this case and fixed before the comparison below: a hub with
unlinked ports ended the run (W48), and a frame a hub repeated was charged a second transmission
time (W49).

## 7. The comparison (2026-12-30)

`netlab-validate run` of the three cases, twenty seeds, branch
`sim/validate-stb-root-and-path-cost` at `12ccbb3f`, GCC 15.2 Debug with ASan and UBSan, against
the capture of section 5.

**The bands** are the rule of section 2 applied to the two sides' twenty-run spreads (producer:
the same run at `640b3c7f` under placeholder bands, 2026-12-29; our numbers are identical in the
two runs): 4 or 5 % on a switch rate, 6 % on the carrying hub, 9 to 20 % on a station, 3 % on the
delay (4 % in `new_port_path_cost`), and 1e-9 absolute on the three numbers of the blocked side.
They are in `sim/modules/validate/src/case_stb_root_and_path_cost_bands.inc` and were not changed
after the comparison under them was read.

| case | pass | fail | inconclusive |
|---|---|---|---|
| `stb-initial` | 17 | 0 | 4 |
| `stb-new-root` | 19 | 0 | 2 |
| `stb-new-port-path-cost` | 21 | 0 | 0 |

**The tree is the reference's in all three.** The blocked side reads zero on both sides in every
run: the third switch and `node_5` in `initial` and `new_root`, `SWITCH B` and `node_4` in
`new_port_path_cost`.

**The delay is the reference's.** Twenty-run means, ours against the reference's: 0.000200311 s
against 0.000201030 s (`initial`), 0.000200311 against 0.000200956 (`new_root`), 0.000507296
against 0.000509006 (`new_port_path_cost`), each within 0.4 %. Before W49 one seed of
`new_port_path_cost` read 0.000846 s.

**The six inconclusive numbers** are the received and forwarded rates of `SWITCH A` and
`SWITCH B` in `initial` and of `SWITCH B` in `new_root`, 3.3 to 3.4 % under the reference's inside
a 5 % band. Every switch rate on the carrying side is low by 1.7 to 3.4 %, passing or not. The
stations already differ: the reference's deliver 1 to 1.6 % more frames than the configured two
a second over these seeds, and ours, measured over 200 other seeds, deliver 1.9993. Whether the
reference's source runs high or its twenty runs drew high is not established; finding W50 has
both sides' numbers and what would settle it. Section 3 said this case does not resolve a
per-cent difference in rate, and it does not.

**The gates.** `netlab_validate_case_stb_initial`, `netlab_validate_case_stb_new_root` and
`netlab_validate_case_stb_new_port_path_cost` each demand their line above exactly, so a number that moves in either
direction fails one.


**Under the name key (2026-12-31).** A module's random stream is keyed by its name since that
day (`sim/docs/rng.md`), so the declared seeds are another draw on our side. The three cases at
`8ec794b9` (GCC 15.2 Release, one run) read 21 pass each: `SWITCH A` 13.294 frames a second
against the reference's 13.593, 13.505 and 13.465 (2.19, 1.56 and 1.27 % under), `SWITCH B`
10.615 against 10.881 and 10.868 (2.45 and 2.33 % under), the delay 0.000199934 s, 0.000199934 s
and 0.000507137 s. The table and "the six inconclusive numbers" above are the old key's draw.
What does not depend on the draw is W50: over 16 re-draws of every stream the switch rates on
the carrying side are under the reference's in 16 of 16. How many numbers the bands call
inconclusive does: `stb-initial` 0 in 14 re-draws, 2 in one and 7 in one; `stb-new-root` 0 in 15
and 2 in one; `stb-new-port-path-cost` 0 in 14, 2 in one and 4 in one; no fail in any of the 48
runs. The gates no longer demand their line exactly: each demands no fail, no error and at most
7, 2 and 4 inconclusive, caps that are as wide as one re-draw of the 16.