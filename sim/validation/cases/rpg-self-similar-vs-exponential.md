# Case notes: `rpg-self-similar-vs-exponential`

**State: declared and captured on the reference side (section 5); not built on ours.** There is no
`ValidationCase` of this name yet. This file exists first so that the seed list, the run, the
window, the statistics and the band rule are in the history before any capture
(`sim/docs/validation.md` section 8, step 5).

## 1. What the case is

The reference's own example scenario `RPG_Traf_Gen/self_similar_vs_exponential`: two pairs of
stations offering nearly the same mean packet rate across one switch, one pair from a self-similar
source and one from an exponential one. Read from the attribute dump of the installed network
model, taken through the reference's model library on 2026-12-24 (producer: `nlgen net`, the dump
kept outside this repository):

* `self_similar_1` and `self_similar_2` (`ethernet_rpg_station`), addresses 1 and 2, each sending
  to the other: arrival process `PowON-PowOFF`, average arrival rate 375, Hurst parameter 0.8,
  fractal onset time scale 0.001, source activity ratio 75.0, packet size `constant (8192)`, full
  duplex.
* `regular_3` and `regular_4` (`ethernet_station_adv`), addresses 3 and 4, each sending to the
  other: start `constant (0.0)`, ON `constant (100.0)`, OFF `constant (0.0)`, interarrival
  `exponential (0.00264)`, size `constant (1024)`, half duplex.
* `central_switch` (`ethernet16_switch_int`), `hub1` (`ethernet16_hub`) and `hub2`
  (`ethernet16_hub_adv`), and six `10BaseT_int` links: `self_similar_1` - `hub1` -
  `central_switch` - `hub2` - `regular_3`, with `self_similar_2` and `regular_4` on the switch
  directly.

The scenario's own run is 100 s with seed 128, and its simulation sequence sets four simulation
attributes: `Eth Hub Optimization` `Enabled`, `RPG Flow Info File` `Not Used`, `RPG Start Time`
`0.0`, `Switch Sim Efficiency` `Enabled`.

On our side the source is to be the reference's own five `rpg_*` process models in this kernel
(refport). The two sources offer about 375 and 1 / 0.00264 = 378.8 packets a second, so a
comparison of rates alone would not tell a self-similar source from a Poisson one; the queue in
front of each sender does.

## 2. Declared before the capture (2026-12-25)

**What had been seen when this was written.** Two runs of the private copy (section 4) with the
scenario's own seed 128, which is not in the list below, through the scenario's own probe list,
which records a hundred buckets for most vectors and not the samples:

* without the simulation attributes: 5 224 226 events; not the scenario, and nothing of it is
  quoted as one;
* with the four attributes, and with the probe node of section 4: 5 953 749 events, ended by itself
  at 100 s. Over the whole run, from the vector headers: `self_similar_1` sent 357.83 and
  `regular_3` 380.54 packets a second; the sample means of the senders' queue size were 6.95 and
  0.276 packets and of their queuing delay 0.0161 s and 0.000726 s; `Transmission Attempts` 1.41
  and 1.51. The run's log counts 13 Ethernet `Packet Drop` incidents - a frame given up after
  sixteen attempts, on `self_similar_1` - and 14 Ethernet `Performance` incidents on
  `central_switch`, and no drop on `regular_3`; the run without the attributes had 99 drop notices
  on `regular_3`. These were recorded and not investigated.

(Producer: the runs' own summaries and logs, and `op_cvov -vector_header`, 2026-12-25.) No band
below was sized from these numbers: the bands are a rule.

**Seeds.** The first twenty four-digit blocks of the decimals of pi, in order:
1415 9265 3589 7932 3846 2643 3832 7950 2884 1971 6939 9375 1058 2097 4944 5923 0781 6406 2862 0899.

**Run.** 100 s, the scenario's own length, with the four simulation attributes above. The capture
runs do not carry the probe node.

**The probes record every value.** The scenario's probe list is copied with each probe's capture
mode set to `normal`, as every other case's probe list has it, so that a reduction is taken over
the samples on both sides and not over bucket means.

**Window.** [10 s, 100 s): ten seconds of warm-up. Every compared statistic is written at a packet
event of a random source, so no sample sits on an edge with positive probability.

**Statistics, 17.**

| node | statistic | reduction |
|---|---|---|
| `self_similar_1` | `RPG.Traffic Sent (packets/sec)` | sum per time |
| | `RPG.Traffic Received (packets/sec)` | sum per time |
| | `RPG.Delay (secs)` | mean |
| | `Ethernet.Transmission Attempts` | mean |
| | `mac.queue.queue size (packets)` | time average |
| | `mac.queue.queuing delay (sec)` | mean |
| `self_similar_2` | `RPG.Traffic Sent (packets/sec)` | sum per time |
| | `RPG.Traffic Received (packets/sec)` | sum per time |
| | `RPG.Delay (secs)` | mean |
| `regular_3` | `mac.Ethernet.Load (packets/sec)` | sum per time |
| | `mac.Ethernet.Traffic Received (packets/sec)` | sum per time |
| | `mac.Ethernet.Delay (sec)` | mean |
| | `mac.Ethernet.Transmission Attempts` | mean |
| | `mac.queue.queue size (packets)` | time average |
| | `mac.queue.queuing delay (sec)` | mean |
| `regular_4` | `Ethernet.Load (packets/sec)` | sum per time |
| | `Ethernet.Traffic Received (packets/sec)` | sum per time |

The names are the ones the probe list writes, the module where it names one. The six rates say the
sources offer and the network carries what the reference's do; the two queue sizes and the two
queuing delays are where the arrival process shows, and are the numbers the scenario exists for.

**A second reading, reported and not gated.** For `RPG.Traffic Sent (packets/sec)` of
`self_similar_1` and `Ethernet.Load (packets/sec)` of `regular_3`: the variance of the number of
packets in consecutive intervals of 0.1 s, 1 s and 10 s over the window, divided by its mean, per
run, on both sides. A Poisson source reads about 1 at every scale and a self-similar one grows with
the scale. The harness has no such reduction, so this is computed by a script on the exported
series of both sides and printed in these notes; it carries no band and decides no verdict.

**Bands.** The rule of `sim/validation/cases/mm1-queue.md`: four times the standard error of the
difference of the two twenty-run means, each side's standard error being its own measured per-run
standard deviation over sqrt(20), the two added in quadrature, rounded UP to one significant
figure, relative to the reference's mean. The numbers can only be filled in when both sides have
run. The rule is fixed now, and a band is never loosened afterwards.

**What would make a number inconclusive rather than failing.** A self-similar source's averages
converge slowly, and twenty runs of ninety seconds may leave the queue statistics of
`self_similar_1` with a spread too wide for the equivalence test to conclude. That is reported as
inconclusive. More seeds are then the remedy, declared as an extension of the same list before they
are run; a wider band is not.

**What a failure would mean.** A rate outside its band is a difference in the source's mean. A
queue size or queuing delay outside its band with the rates inside theirs is a difference in the
arrival process itself - its burst structure - or in the MAC serving it. Either goes to
`sim/docs/reference-findings.md` under its own name.

## 3. What the case does not test

* `RPG.Flow Arrival Rate (flows/sec)` and `RPG.One-Packet-Flow Count`: zero throughout the run
  seen; `Ethernet.Burst Duration (sec)` and `Ethernet.Burst Size (packets)`: no sample written.
  The flow-based arrival processes are not what this scenario configures.
* `Ethernet.Collision Count` and the hubs' `Ethernet.Utilization`: what their unbucketed series
  hold has not been established on this MAC, and a reduction declared blind would be a guess. They
  can be added only by a new declaration.
* The frames given up after sixteen attempts, which the reference reports in its log and not as a
  statistic.
* The Hurst parameter as an estimate. The second reading shows growth of the variance with scale;
  it does not fit an exponent.

## 4. The reference side's setup

The scenario does not run from the installation as it stands. It is run as the private copy
`NLVC2`, and every way in which the copy is not the installed scenario is named in section 4 of
`sim/validation/cases/stb-stp-vs-rstp-failover.md`, which this case shares:

* the hub (`ethernet_hub_v2`) and the five `rpg_*` process models, and the node models that run
  them, are private copies (4.1);
* the two ordinary stations run `NLVCsink`, the installed sink with one transition removed (4.2);
* the gate passed with only `model` differing on the 2 hubs, 2 RPG stations and 2 stations, plus
  the one accepted difference on `central_switch`: 50 intended-flag leaves and no value (4.3);
* that difference was settled by the probe node in one run, 753 of 753 values equal; the capture
  runs do not carry the node (4.4);
* the four simulation attributes go on the command line as generated from the `.seq` and are
  checked against each run's own record (4.5);
* one word of `traf_gen/ethernet_rpg_station.nd.d` (offset 2401, 1 against the parent's 0) and one
  of `ethernet/ethernet16_hub.nd.d` (offset 2672, 5 against 0) are unread (4.6). `hub2` names
  `ethernet16_hub_adv` itself and is not affected.

## 5. The reference side, captured (2026-12-25)

Twenty runs, one per seed, of the private copy `NLVC2` without the probe node, rebuilt with every
probe in `normal` mode and gated again before the first run. Every run ended by itself inside its
bound and was accepted by the attribute check (the four attributes recorded and equal); the
installation's listing was identical around each. Events per run: 5 750 187 to 6 906 347. The 17 declared
vectors of every run were exported with `op_cvov -vector_data` at 17 digits; everything is outside
this repository (`~/netlab-oracles/opnet/ema/refroot/validation-candidates/cap124-2026-12-25/`).
`opnet.ref` was written from them on 2027-01-01 (section 7).

Reduced over [10 s, 100 s) by a script of ours over the exported series (`red124.py`; not the
harness, so a preview and not the reference file):

| node | statistic | mean of 20 runs | per-run sd |
|---|---|---|---|
| `self_similar_1` | `RPG.Traffic Sent (packets/sec)` | 406.987 | 17.35% |
| `self_similar_1` | `RPG.Traffic Received (packets/sec)` | 384.463 | 10.09% |
| `self_similar_1` | `RPG.Delay (secs)` | 0.0358637 | 93.03% |
| `self_similar_1` | `Ethernet.Transmission Attempts` | 1.39052 | 4.47% |
| `self_similar_1` | `mac.queue.queue size (packets)` | 13.9841 | 105.95% |
| `self_similar_1` | `mac.queue.queuing delay (sec)` | 0.0309471 | 82.79% |
| `self_similar_2` | `RPG.Traffic Sent (packets/sec)` | 384.969 | 10.24% |
| `self_similar_2` | `RPG.Traffic Received (packets/sec)` | 406.457 | 17.25% |
| `self_similar_2` | `RPG.Delay (secs)` | 0.0331368 | 77.26% |
| `regular_3` | `mac.Ethernet.Load (packets/sec)` | 378.901 | 0.53% |
| `regular_3` | `mac.Ethernet.Traffic Received (packets/sec)` | 378.073 | 0.48% |
| `regular_3` | `mac.Ethernet.Delay (sec)` | 0.00270867 | 2.21% |
| `regular_3` | `mac.Ethernet.Transmission Attempts` | 1.49689 | 0.51% |
| `regular_3` | `mac.queue.queue size (packets)` | 0.271642 | 7.53% |
| `regular_3` | `mac.queue.queuing delay (sec)` | 0.000716798 | 7.41% |
| `regular_4` | `Ethernet.Load (packets/sec)` | 378.075 | 0.48% |
| `regular_4` | `Ethernet.Traffic Received (packets/sec)` | 378.897 | 0.52% |

The exponential pair is steady to half a per cent in its rates. The self-similar pair is not: one
run's rate differs from another's by 10 to 17 per cent, and its queue size and delays have a
per-run spread about as large as their mean. That is what section 2 said could make those numbers
inconclusive with twenty runs; section 7 has what our side's runs made of it, and the second
reading of section 2.

## 6. Our side's builder (2026-12-31)

`sim/modules/validate/src/case_rpg_self_similar.cpp` builds the seven nodes and six links of the
scenario's attribute dump (`NLVCd2.attrs.txt`, outside this repository) in the dump's order, from
the device library's `ethernet.json` and `traf_gen.json`. The two self-similar stations run the
reference's own `rpg_dispatcher` and its children (refport) over our MAC; the destination row is
kept as captured, `MAC Address = 2` and `1`, and is resolved by the address pool of finding W53.

### 6.1 Three choices the dump does not make for us

* **Which port each link takes.** The dump names a link's two nodes and not their ports. Ours:
  `self_similar_1` - `hub1` port 0; `hub1` port 1 - `central_switch` port 0; `central_switch`
  port 1 - `hub2` port 0; `hub2` port 1 - `regular_3`; `central_switch` port 2 -
  `self_similar_2`; `regular_4` - `central_switch` port 3. The switch's port numbers enter its
  port identifiers and so the spanning tree's tie-breaks; with one switch there is no tie to break.
* **The link delay: no longer a choice (2027-01-01).** The reference's links say
  `delay = "Distance Based"`. Until this date the builder gave every link 0.1 microsecond. It now
  gives each the distance between its two nodes, from the positions in the scenario dump, over
  the link model's default velocity, the "Minimum Propagation Velocity" of 0.585 c: 0.0509,
  0.0527, 0.0612, 0.0472, 0.0715 and 0.0767 microseconds in the dump's order of links. Read off
  the reference's own run of seed 1415: the smallest `Ethernet.Delay` at `regular_3` is
  1682.18493 microseconds, and the three links of its path sum to 0.18506 by this rule beside the
  1682.0 our model has for everything else (ours read 1682.3 with 0.1 each).
* **The `_adv` node models in place of the three derived ones.** The scenario names
  `ethernet_rpg_station`, `ethernet16_hub` and `ethernet16_switch_int`; the library holds their
  parents `ethernet_rpg_station_adv`, `ethernet16_hub_adv` and `ethernet16_switch_adv`. Checked
  2026-12-31 against the installation's files: each of the three is a derived model (`.nd.d`)
  whose strings name that parent and no module, process model or attribute value
  (`traf_gen/ethernet_rpg_station.nd.d` 68 strings, `ethernet/ethernet16_hub.nd.d` 71,
  `ethernet/ethernet16_switch_int.nd.d` 112, 56 of them attribute names of the parent's
  interface); none of them matches `bridge_dispatch`, `ethernet_mac`, `rpg_dispatcher` or
  `eth_hub`. A derived model cannot add or replace a module, so no substitution changes one. What
  stays unread is what section 4 already names: one word of `ethernet_rpg_station.nd.d` and one of
  `ethernet16_hub.nd.d`. `regular_3`, `regular_4` and `hub2` name `_adv` models themselves.

### 6.2 The switch forwards from the first frame, by the reference's own attributes

In the capture a frame crosses `central_switch` in the first milliseconds (seed 1415:
`self_similar_2` receives at 0.0025 s, `self_similar_1` at 0.0056 s). That is not the spanning
tree being off. The dump has `Bridge Parameters = "Default"` on the switch and, on every row of
`Switch Port Configuration`, `Fast Start Mode = "Default"` and `Link Type = "Auto Detect"`. The
default of `Spanning Tree Protocol` in `bridges/bridge_dispatch_v2.pr.m` is `RSTP (802.1w)`, and
under RSTP `bridge_dispatch_v2.pr.c:1166` sets a port's `operEdge` true unless Fast Start is
`Disabled`; `bridge_protocol_entity.pr.c:473` then puts an `operEdge` designated port straight
into forwarding. Our bridge has the same two defaults and the same rule
(`sim/modules/ethernet/src/stp.cpp`, `p.oper_edge = rstp() && pi->fast_start != FastStart::Disabled`),
so the builder sets no spanning-tree or port attribute on the switch and nothing was changed in
the bridge. The four-second wait of `eth-switched-lan` belongs to ports whose Fast Start Mode is `Disabled`.

### 6.3 What the first listings found

Three things stood between the builder and a comparable run, each found from a one-seed listing
(seed 1415, GCC 15.2 Debug with ASan and UBSan, 2026-12-31):

* the switch's port MACs took no unicast frame: the library's `MAC Parameters` values
  ("Default (Switch)" on the sixteen port MACs, which makes them promiscuous) lived in a table
  beside the device documents and the builder did not apply it. Since #411 the documents carry
  those values and `instantiate_device` applies them, so the builder only loads its two
  documents (`case_device_documents`);
* the Raw Packet Generator's three models keep their state for the run and have no termination
  block; the four names are suppressed for LeakSanitizer in `netlab-validate` with the measured
  table beside them (`sim/modules/validate/src/main.cpp`);
* `regular_3`'s queue was fifty times the reference's: finding W54, an aborted transmission that
  never reached the far receiver on a link object. Fixed in the ethernet module (#408); the
  finding has both attempt histograms.

### 6.4 Sixty further seeds, declared 2027-01-01 before their capture

The twenty runs leave one question open that more of ours cannot close. Over 314 further seeds
of our side (pi blocks 21 to 340, GCC 15.2 Release at `481d1dde`) our mean of `regular_3`'s
`Ethernet.Transmission Attempts` is 1.50151 with a standard error of 0.03 per cent; the
reference's twenty runs give 1.49689 with 0.11 per cent. The difference is 0.31 per cent, 2.63
standard errors, nearly all of it the reference's. It is not established and it is not excluded.

So the case's list is extended on both sides by the next sixty values of the list it was drawn
from, the four-digit blocks 21 to 80 of pi's fractional digits, none of which repeats one of the
first twenty:

`8628 348 2534 2117 679 8214 8086 5132 8230 6647 938 4460 9550 5822 3172 5359 4081 2848 1117 4502`
`8410 2701 9385 2110 5559 6446 2294 8954 9303 8196 4428 8109 7566 5933 4461 2847 5648 2337 8678 3165`
`2712 190 9145 6485 6692 3460 3486 1045 4326 6482 1339 3607 2602 4914 1273 7245 8700 6606 3155 8817`

Declared before any of them is run on the reference: the same scenario, duration, window,
simulation attributes and seventeen statistics as the first twenty; the comparison is then over
all eighty runs on each side; the bands are the rule of section 2 applied to the eighty; and no
run is left out for what it shows. If a run is refused as a capture (its attributes do not read
back, or it overruns its bound) the capture stops there and the comparison uses the runs accepted
up to it, in the list's order.

## 7. Compared (2027-01-01)

`opnet.ref` is `netlab-validate parse-export --case rpg-self-similar-vs-exponential` over the
twenty staged exports (17 statistics, 20 runs); `analytic.ref` holds no number and declares all
17 without a closed form. Our side: `netlab-validate run rpg-self-similar-vs-exponential`, the
twenty seeds, at `63822c86` (main `cf8de170` merged, so with W54's fix), GCC 15.2 Debug with ASan
and UBSan, 3299 s of wall time for the twenty runs.

The band column is the declared rule applied to these two columns of spread: four standard
errors of the difference of the two means, relative to the reference's mean, rounded up to one
significant figure. "in SE" is the difference of the means in those standard errors.

| owner | statistic | reference mean | per-run sd | our mean | per-run sd | difference | in SE | rule, unrounded | band |
|---|---|---|---|---|---|---|---|---|---|
| `self_similar_1.rpg` | `RPG.Traffic Sent (packets/sec)` | 406.987 | 17.35% | 370.209 | 16.33% | -9.04% | -1.77 | 0.2043 | 0.3 |
| `self_similar_1.rpg` | `RPG.Traffic Received (packets/sec)` | 384.463 | 10.09% | 367.586 | 13.91% | -4.39% | -1.18 | 0.1494 | 0.2 |
| `self_similar_1.rpg` | `RPG.Delay (secs)` | 0.0358637 | 93.03% | 0.0264019 | 74.13% | -26.38% | -1.09 | 0.9647 | 1 |
| `self_similar_1.mac` | `Ethernet.Transmission Attempts` | 1.39052 | 4.47% | 1.40451 | 3.51% | +1.01% | +0.79 | 0.0510 | 0.06 |
| `self_similar_1.mac` | `queue.queue size (packets)` | 13.9841 | 105.95% | 9.26674 | 90.81% | -33.73% | -1.24 | 1.0898 | 2 |
| `self_similar_1.mac` | `queue.queuing delay (sec)` | 0.0309471 | 82.79% | 0.0235164 | 80.06% | -24.01% | -1.05 | 0.9190 | 1 |
| `self_similar_2.rpg` | `RPG.Traffic Sent (packets/sec)` | 384.969 | 10.24% | 367.981 | 14.12% | -4.41% | -1.16 | 0.1515 | 0.2 |
| `self_similar_2.rpg` | `RPG.Traffic Received (packets/sec)` | 406.457 | 17.25% | 369.971 | 16.26% | -8.98% | -1.77 | 0.2033 | 0.3 |
| `self_similar_2.rpg` | `RPG.Delay (secs)` | 0.0331368 | 77.26% | 0.0256987 | 73.37% | -22.45% | -1.05 | 0.8582 | 0.9 |
| `regular_3.mac` | `Ethernet.Load (packets/sec)` | 378.901 | 0.53% | 378.065 | 0.60% | -0.22% | -1.24 | 0.0071 | 0.008 |
| `regular_3.mac` | `Ethernet.Traffic Received (packets/sec)` | 378.073 | 0.48% | 378.196 | 0.45% | +0.03% | +0.22 | 0.0059 | 0.006 |
| `regular_3.mac` | `Ethernet.Delay (sec)` | 0.00270867 | 2.21% | 0.00273941 | 2.68% | +1.13% | +1.45 | 0.0313 | 0.04 |
| `regular_3.mac` | `Ethernet.Transmission Attempts` | 1.49689 | 0.51% | 1.49941 | 0.42% | +0.17% | +1.15 | 0.0059 | 0.006 |
| `regular_3.mac` | `queue.queue size (packets)` | 0.271642 | 7.53% | 0.280417 | 7.57% | +3.23% | +1.33 | 0.0971 | 0.1 |
| `regular_3.mac` | `queue.queuing delay (sec)` | 0.000716798 | 7.41% | 0.000741754 | 7.61% | +3.48% | +1.44 | 0.0968 | 0.1 |
| `regular_4.mac` | `Ethernet.Load (packets/sec)` | 378.075 | 0.48% | 378.198 | 0.45% | +0.03% | +0.22 | 0.0059 | 0.006 |
| `regular_4.mac` | `Ethernet.Traffic Received (packets/sec)` | 378.897 | 0.52% | 378.062 | 0.60% | -0.22% | -1.24 | 0.0071 | 0.008 |

No difference of means is beyond 1.8 of its standard errors, on either pair. What that is worth
differs by pair:

* **The exponential pair** is compared tightly. Its rates agree to a quarter of a per cent inside
  bands of 0.6 to 0.8 per cent, the attempts per frame to 0.17 per cent, the delay to 1.1 per
  cent, and the queue in front of `regular_3` - which is where a hub's contention shows, and
  which was fifty times too long before W54 - to 3.2 and 3.5 per cent inside a band of 10.
* **The self-similar pair** is compared loosely, as section 2 said it might be. One run's rate
  differs from another's by 10 to 17 per cent on both sides and the queue's size by about its own
  mean, so the rule gives bands of 20 to 30 per cent on the rates and of 90 to 200 per cent on the
  delays and the queue. A pass inside such a band says the two sides are not far apart; it does
  not say the two queues are the same. More seeds would narrow it, declared as an extension of the
  same list before they are run.

### 7.1 The second reading (reported, not gated)

The variance of the number of packets in consecutive intervals, divided by its mean, over
[10 s, 100 s), per run; the mean over the twenty runs and the smallest and largest run. Computed
by `scale124.py` (outside the repository) over the reference's exported series and over our kept
runs' series dumped with `results_dump`.

| series | interval | reference: mean (min - max) | ours: mean (min - max) |
|---|---|---|---|
| `self_similar_1` `RPG.Traffic Sent (packets/sec)` | 0.1 s | 9.72176 (4.2336 - 13.1863) | 10.6812 (8.41911 - 15.5976) |
| | 1 s | 40.8192 (15.6678 - 65.0359) | 44.8904 (26.6376 - 87.8212) |
| | 10 s | 134.322 (26.0851 - 344.405) | 151.741 (28.844 - 564.58) |
| `regular_3` `Ethernet.Load (packets/sec)` | 0.1 s | 0.983528 (0.925449 - 1.07403) | 1.00343 (0.929351 - 1.07746) |
| | 1 s | 0.952743 (0.80766 - 1.15705) | 0.965564 (0.785535 - 1.33798) |
| | 10 s | 0.968572 (0.279806 - 1.7756) | 0.989294 (0.521431 - 1.65085) |

The exponential source reads about 1 at every scale on both sides, and the self-similar one grows
about fourteenfold from 0.1 s to 10 s on both. At 10 s there are nine intervals a run, so those
figures are coarse. No exponent is fitted.

### 7.2 The gate

`netlab_validate_suite_long_rpg_self_similar_vs_exponential`, label `long`, demands
"17 pass, 0 fail, 0 inconclusive" (`sim/modules/validate/CMakeLists.txt`). It is left out of the
unit suite by name: the twenty runs take 3299 s in a Debug build.
