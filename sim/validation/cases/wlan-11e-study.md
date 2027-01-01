# Case notes: `WLAN-11e_study`

**State: run for the scenario's 720 s and compared with a capture of the reference
(2026-12-31).** The reference's example network `WLAN-11e_study` is built in this kernel from the
reference's own `wlan_dispatch`, `wlan_mac_hcf`, `wlan_mac` and `wlan_mac_interface`
(`sim/modules/validate/src/case_wlan_11e.cpp`). It runs its 720 s clean, the stations roam from BSS
1 to BSS 2 to BSS 3, and it gives one result at 1, 2 and 4 threads (sections 7 to 9). Over the
twenty declared seeds, of the 79 statistics compared 9 are equal to the reference's, 53 inside
their bands, 10 outside and 7 invalid on our side, filed as W63 to W66 (sections 10 and 11). With
W65 closed the 7 compare: 57 inside, 13 outside (section 14); with W63 closed as well, 63 inside
and 7 outside, all seven W64's, under both stream keys (section 13); with W64 and W66 closed, the
stations' buffer (section 15), 9 equal and 70 inside, none outside. No `ValidationCase` exists yet.
Sections 3 to 5 are the first run of 2026-12-30, kept as they were.

## 1. What the network is

Eleven `wlan_station_adv` nodes, as the installation's `example_networks/WLAN-11e_study.nt.m` gives
them: three access points and eight stations. All are DSSS at 5.5 Mbit/s and 0.003 W. The access
points have a 2 024 000-bit buffer; the stations keep `wlan_dispatch`'s default of 256 000 bits,
which their records in the `.nt.m` do not set. Until 2027-01-01 the builder gave every node
2 024 000 bits; that was finding W64 (section 15).

| node | role | BSS | HCF | type of service | traffic |
|---|---|---|---|---|---|
| `nQAP` | access point | 1 | Not Supported (so `wlan_mac`) | - | none |
| `QAP with Default AC Config` | access point | 2 | Default (QAP) | - | none |
| `QAP with Reversed AC Config` | access point, beacon 0.015 s | 3 | 49 EDCA values of its own | - | none |
| `Voice-1`, `Voice-2` | station | 1 | Default | Interactive Voice (6) | to each other |
| `Video-1`, `Video-2` | station | 1 | Default | Interactive Multimedia (5) | to each other |
| `Best Effort-1`, `-2` | station | 1 | Default | Best Effort (0) | to each other |
| `Background-1`, `-2` | station | 1 | Default | Background (1) | to each other |

Each station's source starts at 0.02 s and stays on, sending `uniform (1000, 2000)`-byte packets at
`exponential (0.125)` intervals. Every station has roaming enabled and follows the trajectory
`WLAN-11e_study.trj`: it waits 180 s, moves 1600 m east over 120 s, waits 120 s, then moves another
1600 m. The access points are 1600 m apart along the same line, which takes the stations from BSS 1
past BSS 2 to BSS 3. A BSS's channel is "Auto Assigned", which `wlan_mac_hcf.pr.c:1996-2006` turns
into `(5 x BSS) mod 11 + 1`: channels 6, 11 and 5. The scenario runs 720 s with seed 128 (from
`WLAN-11e_study.seq`).

## 2. How the attributes were read

No attribute dump of this network was taken from the reference. Its `.nt.m` was read instead, by
`sim/tools/opnet/ntm_attrs.py`, which decodes the attribute records of a network model file. The
decoder was checked against the reference's own dump of `WLAN-PCF_vs_DCF` (`nlgen net`, 2026-12-24,
the dump kept outside this repository). On 2026-12-30, every one of the 154 values that both the
`.nt.m` and the dump hold agreed, and none differed. The 79 values the decoder reads that the dump
lacks are bookkeeping (icon, documentation, creation stamps) or sit where the dump cuts its long
lines.

The HCF settings come as symbols ("Default", "Default (QAP)", "Not Supported"). The rows each
symbol stands for are read from `wlan_dispatch.pr.m`'s symbol map, through
`sim/tools/opnet/prm_attrs.py`. The Reversed QAP carries no symbol: its 49 values are written out
in the `.nt.m` and are copied into the builder as they are.

One thing is ours: a station's trajectory is the `.trj` file's four waypoints, relative to where it
starts. Until 2026-12-31 positions were also taken as flat metres on the scenario's plane; since
then the network declares where the reference puts it on the earth, the upper-left corner of the
metre subnet `WLAN Network` (centre -53.21227373068434, 24.87070640176599 and spans
0.679249448123602 by 0.4961147902869619 degrees, read from the `.nt.m`'s subnet record), and every
distance is the reference's geocentric chord. That was finding W63 (section 13).

**The guard, since 2027-01-01.** Before a new case of this kind is banded, every per-node attribute
its builder sets is held against the node records of its `.nt.m` by
`sim/tools/opnet/probes/ntm_attr_check.py` (`paths`, then the hidden `[.attr-dump]` case of the
builder's test binary, then `check`), and every value it calls SUSPECT is settled first. It catches
the mistake W64 was: an attribute copied network-wide from one kind of node. Run on this case at
`16b408f8` (GCC 15.2 Release) it reads 968 values, 790 found in their node's record, 167 equal to
the declared default, 0 suspect; on the builder as it was before W64, 8 suspect, each station's
`Buffer Size` of 2 024 000, a value only the three access points' records hold. On `WLAN-PCF_vs_DCF`
it reads 792 values, 0 suspect.

## 3. The first run (2026-12-30)

`netlab_wlan_11e_tests "[w11e][smoke]"` (`netlab_wlan_11e_smoke`), GCC 15.2.0 Debug with ASan and
UBSan, built at `66408c5a`, run through `nl-heavy` at load 13-21. Seed 1415, two seconds:
35 961 events, 1.8 s of wall time, every check passed.

| node | MAC | media access delay: samples, mean | delay: samples, mean | packets received |
|---|---|---|---|---|
| QAP with Reversed AC Config | `wlan_mac_hcf` | 133, 0 s | 0 | 0 |
| QAP with Default AC Config | `wlan_mac_hcf` | 100, 0 s | 0 | 0 |
| nQAP | `wlan_mac` | 136, 3.939 ms | 0 | 0 |
| Voice-1 | `wlan_mac_hcf` | 23, 2.086 ms | 14, 12.77 ms | 14 |
| Voice-2 | `wlan_mac_hcf` | 14, 1.115 ms | 23, 13.58 ms | 23 |
| Video-1 | `wlan_mac_hcf` | 18, 1.449 ms | 11, 12.83 ms | 11 |
| Video-2 | `wlan_mac_hcf` | 11, 1.764 ms | 18, 10.37 ms | 18 |
| Background-1 | `wlan_mac_hcf` | 16, 0.393 ms | 16, 12.18 ms | 16 |
| Best Effort-1 | `wlan_mac_hcf` | 27, 1.754 ms | 11, 9.721 ms | 11 |
| Best Effort-2 | `wlan_mac_hcf` | 11, 0.756 ms | 27, 10.30 ms | 27 |
| Background-2 | `wlan_mac_hcf` | 16, 1.138 ms | 16, 8.637 ms | 16 |

The counts agree with one another, which is the check the run can make without the reference:

- each station's sample count of media access delay equals the delay and reception count of its
  partner;
- the nQAP relays the eight stations' 136 frames, so nothing was lost through it;
- the two QAPs carry no traffic, and their 133 and 100 samples are their beacons over two seconds
  at 0.015 s and 0.02 s.

No figure here is compared with the reference.

`netlab_wlan_11e_tests "[w11e][determinism]"` (`netlab_wlan_11e_determinism`), the same build and
run: the same two seconds at 1, 2 and 4 threads. The test compares the four global `Wireless LAN`
series, and each node's delay, media access delay, AP connectivity and received-packet series
where the node records them, 1973 samples in all. The event count and every sample are identical, bit for bit.

## 4. What the first run changed in refport

Its first attempt, at `54eed959`, stopped at once on a refusal. The wlan_power stage
(`sim/modules/refport/src/ref_wlan_stages.cpp`) refused the beacon reliability evaluation of
`wlan_power.ps.c:250-259` and `:275-284`, because no case before this one enabled roaming. The
stage now runs it. A beacon that did not lock the receiver, at a station that roams by scanning
beacons, is handed to the reference's own `wlan_ap_reliability_eval`, as the reference's stage does
(`nl_wlan_power_beacon_eval` in `sim/modules/refport/src/ref_wlan_power.c`). In scan mode that
function reads `OPC_TDA_RA_TX_CH_OBJID`. This medium writes transmission data only at delivery, so
the stage sets that one attribute first, to the value delivery would give it. With the port, the
same smoke run passes (section 3).

## 5. What is left

*As of 2026-12-30. The capture and the movement have since been done (sections 7 to 11); what is
left now is section 12.*

- **A reference capture.** Comparing the two sides needs runs of the reference, from the VM, and
  none has been asked for. Until then no number here has a reference figure.
- **Movement, roaming and the other two BSSs.** Two seconds end long before the stations move at
  180 s. When they do, the frames of the Reversed QAP on channel 5 overlap channel 6. A promoted
  neighbour-BSS frame's `Accept` field (`wlan_power.ps.c:194-201`) is still refused, so the stage
  will stop the run the first time such a frame is strong enough to lock a receiver. At the first
  run's positions that cannot happen: the Reversed QAP is 3200 m away, and its frames arrive at
  about -105 dBm in free space, below the stations' -95 dBm threshold.
- **The HCF statistics.** The run reads the `Wireless Lan` statistics that `wlan_mac` registers
  too. The `WLAN (Per HCF Access Category)` series are registered and not yet read by any test.

## 6. Declared before the capture (2026-12-31)

Written before any run of the reference with this network, and before our side had run past two
seconds. Nothing of the reference's behaviour on it had been seen.

**Seeds.** The twenty of `wlan-pcf-vs-dcf`, the first twenty four-digit blocks of the decimals of
pi, in order: 1415 9265 3589 7932 3846 2643 3832 7950 2884 1971 6939 9375 1058 2097 4944 5923 0781
6406 2862 0899.

**Run.** 720 s, the scenario's own length. Simulation attributes, as in `WLAN-11e_study.seq`:
`Closure Method (non-TMM)` No Occlusion, `WLAN Transmission Candidacy` Objects Across Entire
Network, `WLAN Beacon Transmission Count` Periodic, `WLAN AP Connectivity Check Interval` 0.5. The
other 55 attributes of the `.seq` belong to protocols the network does not carry; no WLAN model
reads `WLAN Beacon Efficiency Mode`.

**The reference side.** A private copy of the scenario, `NLVC11`, whose eleven nodes run `NLWDsta`
(a copy of `wlan_station_adv` running private copies of the WLAN process models, as for
`wlan-pcf-vs-dcf`) and whose probe list is the scenario's own with every capture mode set to
`normal`. Nothing else is touched. Script: `sim/tools/opnet/probes/wlan-11e-study/cap11e.sh`.

**Windows.** [10 s, 180 s), the stations standing still, and [180 s, 720 s), the stations moving
and roaming.

**Statistics.** In each window: the global `Wireless LAN` load and throughput (sum over the window
over its length) and delay and media access delay (means); for each of the eleven nodes its
`Wireless Lan` load and throughput (the same), and for each station its delay (mean). For each
station, from `Wireless Lan.AP Connectivity`: the time of its first roam, and the BSS it ends in
(reported, not banded). One reducer reads both sides
(`sim/tools/opnet/probes/wlan-11e-study/reduce11e.py`); our side writes its series in the layout of
the reference's export (`netlab_wlan_11e_tests "[.w11e-seed]"`).

**Bands.** The rule of `sim/validation/cases/mm1-queue.md`, applied by
`sim/tools/opnet/band_rule.py`: four standard errors of the difference of the two twenty-run means,
each side's standard error its per-run standard deviation over the square root of its run count,
the two added in quadrature, rounded up to one significant figure, relative to the reference's
mean. A statistic whose reference mean is zero is compared for equality to zero instead. The rule
is fixed now; a band is never loosened afterwards. A number outside its band is a disagreement and
gets a finding, W60 to W69.

## 7. Past 180 s: the `Accept` field (2026-12-31)

The test came first: `netlab_wlan_11e_moving` runs 300 s of seed 1415 and requires a clean run.
On `877e2494` (the first-run branch's tip with only this test added; Clang 21.1.8 Debug with ASan
and UBSan, 2026-12-31) it stopped on the refusal section 5 predicted, "reference code called
wlan_power.ps.c:199-201 (a promoted neighbour-BSS frame's Accept field)", exit status 134.

The wlan_power stage now makes the reference's write itself (`nl_wlan_power_neighbor_reject` in
`sim/modules/refport/src/ref_wlan_power.c`, `wlan_power.ps.c:199-201` verbatim), and
`install_wlan_stages` installs a wlan_ecc stage after it that reads the field back and rejects the
frame, as `wlan_ecc.ps.c:59-63` does (`nl_wlan_ecc_neighbor_reject`;
`sim/modules/refport/src/ref_wlan_stages.cpp`). Test: `netlab_refport_tests "[w35][accept]"`.
Finding W35 records the stage this completes.

With the write in place the refusal went, and the 300 s run reached the stations' first move. It
did not yet run clean: nQAP reported 4486 interrupts scheduled in the past (`44d8c484`, the same
build and date). That took three fixes, section 8.

## 8. What the moving run needed: W60, W61, W62

Each was found by tracing the 300 s run of seed 1415 under gdb on the Clang Debug build, and each
has its own entry in `sim/docs/reference-findings.md`, with its test and its falsification.

- **W60, receiver groups.** Our medium pruned a transmitter's receiver group by band (W16) with
  no exemption for roaming nodes, under the reference's MAC as well, whose own
  `wlan_rxgroup_reduce` keeps a roaming node's receivers. A station that lost BSS 1 then scanned
  channel 11 and never heard BSS 2's QAP. `install_wlan_stages` now turns the medium's pruning
  off, leaving the band test to the ported MAC's reduce, as in the reference.
- **W61, silent access points.** The reference's three access points send nothing ("None" in
  `Traffic Generation Parameters`); ours ran this product's `bursty_source` defaults. Their
  `Start Time` is now `Never`.
- **W62, received power.** Our receiver's `received power` statistic summed every reception in
  progress, including the frames the channel match had made noise. At nQAP the Reversed QAP's
  beacons from channel 5 then carried a frame just under the threshold over it, with nothing
  locked, and the reference's MAC, which senses the carrier on that statistic, stopped
  transmitting. With the reference's stages installed the statistic now sums the channel-matched
  receptions only.

**A detour that was reverted.** The first attempt at W62 summed only the receptions that end
Valid. It ended the stall here and broke `wlan-pcf-vs-dcf`'s long gate from a Release tree
(`b14c2c2c`, 2026-12-31): seed 1971's global throughput fell to 0 and nine more seeds to 0.2 to
78 % of the reference's 331 336 bit/s. A frame made noise because the receiver was already locked
then leaves the statistic high after the locked frame ends. W62 records it as ruled out.

## 9. The runs at the tip

All on 2026-12-31, with the builds named.

- **300 s, `netlab_wlan_11e_moving`** (Clang 21.1.8 Debug with ASan and UBSan, `eb3bc344`):
  passes in 156 s of wall time, 4 658 186 events, no error. On the tip with main `d9620672`
  merged (`46eaeb48`, same build): passes in 166 s. Every station leaves BSS 1 and joins
  BSS 2; the access points send nothing. It carries no ctest label, so every ordinary `ctest` runs
  it (why not `long`: the comment at its `add_test` in `sim/modules/validate/CMakeLists.txt`).
- **720 s, the twenty declared seeds** (`netlab_wlan_11e_tests "[.w11e-seed]"`, GCC 15.2 Release,
  four at a time): at `46eaeb48` all twenty run clean, no interrupt in the past, 11 120 229 to
  11 268 808 events and 9.9 to 16.0 s of wall time each, the machine shared. At `eb3bc344`, before
  main `d9620672` was merged, the same, with 11 119 313 to 11 271 205 events: that merge moves every
  run a little (which of main's changes does was not traced). The reference's runs: 12 268 654 to
  12 383 228 events (`sim/tools/opnet/probes/wlan-11e-study/run.txt`).
- **The label `extended`.** The whole 720 s once, and at 1, 2 and 4 threads compared bit for bit,
  are `netlab_validate_suite_extended_wlan_11e_full` and
  `netlab_validate_suite_extended_wlan_11e_determinism`, label `extended`: `ctest -L extended`
  runs exactly these and `-LE extended` leaves them out; their names carry `validate_suite`, so
  the usual `-E "collisions|validate_suite"` leaves them out too. Both passed in 25 s from the
  Release tree of `eb3bc344`, and in 31 s from that of `46eaeb48`. The first label was `xlong`, which `ctest -L "long|agreement"`
  matched, because `-L` is a regular expression: the long gate of `86ef6c5e`'s Release tree ran
  the 720 s test with the others. A label containing `long` is not usable.
- **The other cases.** W60 and W62 change the run path of every refport WLAN case, so the long
  gate (`wlan-pcf-vs-dcf`, 21 tests) and the agreement tests were run from Release trees of the
  tip and of main, and their reports compared. From GCC 15.2 Release trees of the tip (`46eaeb48`,
  all targets built) and of main `d9620672` (`netlab-validate` built), `ctest -j4 -L
  "long|agreement"` passed 33 of 33 on each, and the 12 report files the two runs wrote (the ten
  suite cases, the coax gate, `wlan-pcf-vs-dcf`; 19 732 JSON leaves) are byte-identical
  (2026-12-31). Nothing outside this case moved.

## 10. The capture (2026-12-31)

One visit to the reference's VM, by `sim/tools/opnet/probes/wlan-11e-study/cap11e.sh`, as section 6
declared: the twenty seeds, 720 s each. What was run, how, and what came back is in
`sim/tools/opnet/probes/wlan-11e-study/PROVENANCE.txt`; the run log is `run.txt` beside it, the
reduced values `ref.samples`, each station's AP connectivity `ref-roam.txt`. The raw exports are
kept outside the repository, their checksums in `raw.SHA256SUMS`. Each run ended by itself with
three log entries, all notices; every station roamed twice, to BSS 2 and then BSS 3.

## 11. The comparison (2026-12-31)

`reduce11e.py ours` on the twenty runs of section 9 (`46eaeb48`, GCC 15.2 Release), then
`sim/tools/opnet/band_rule.py` against `ref.samples`, with the band rule of section 6 unchanged.
Of 79 statistics: 9 equal (zero on both sides: the access points' loads, and their throughput
while the stations stand still), 53 inside their bands, 10 outside, 7 invalid. The runs of
`eb3bc344` gave 52, 11 and 7: Background-2's delay, there just outside its band (W66).

| statistic, window [180, 720) | ours | reference | difference | band | finding |
|---|---|---|---|---|---|
| global media access delay | 0.0318 s | 0.0110 s | +189 % | 20 % | W64 |
| Reversed QAP throughput | 14 920 bit/s | 10 505 bit/s | +42.0 % | 7 % | W64 |
| Default QAP throughput | 24 274 bit/s | 19 739 bit/s | +23.0 % | 6 % | W64 |
| global throughput | 756 771 bit/s | 746 440 bit/s | +1.38 % | 0.7 % | W64 |
| first roam, six stations | 0.02 to 0.12 s later | | | | W63 |
| Background-2 delay (inside, at 4.6 standard errors) | 0.008373 s | 0.008093 s | +3.46 % | 4 % | W66 |

The first roams were declared reported, not banded; the tool bands them anyway, and Voice-1's and
Video-2's fall inside only because the reference's seed 6939 has an extra early roam for both (W63).
The 7 invalid statistics are the delays over [180, 720) of the two QAPs, Background-1, Voice-2,
Best Effort-1, Video-1 and the global delay: our runs recorded 66 samples of about -3e100 s in
them, frames that reached `op_pk_stamp_time_get` never stamped (W65). `band_rule.py` marks a
statistic with such a run INVALID since this comparison; before, four of the seven came out
inside bands that those runs had widened past any value.

Every statistic of [10, 180), the stations standing still, is equal or inside its band, and so is
every station's load and throughput over [180, 720).

### 11.1 Under the name key (2027-01-01)

Since 2026-12-31 a module's random stream is keyed by its name and not by its object id
(`sim/docs/rng.md`), so the twenty seeds are another draw on our side and every figure of ours
in sections 11 and 14, which are the old key's, moved. The same comparison at `24784f33`, the
merge of that change with main `e2ace695` (W65's fix included; GCC 15.2 Release,
`netlab_wlan_11e_tests "[.w11e-seed]"`, `reduce11e.py ours`, `band_rule.py`, one run,
2027-01-01): of 79 statistics 9 equal, 57 inside, 13 outside, none invalid -- the counts of
section 14, and the same thirteen statistics. With W63 the first roams go inside under this key as
under the old one (section 13).

| statistic, window [180, 720) | ours | reference | difference | band | finding |
|---|---|---|---|---|---|
| global media access delay | 0.0324 s | 0.0110 s | +194 % | 20 % | W64 |
| global delay | 0.1262 s | 0.04489 s | +181 % | 20 % | W64 |
| Reversed QAP delay | 2.887 s | 1.237 s | +133 % | 20 % | W64 |
| Default QAP delay | 1.869 s | 0.6826 s | +174 % | 30 % | W64 |
| Reversed QAP throughput | 14 869 bit/s | 10 505 bit/s | +41.5 % | 6 % | W64 |
| Default QAP throughput | 24 339 bit/s | 19 739 bit/s | +23.3 % | 5 % | W64 |
| global throughput | 755 383 bit/s | 746 440 bit/s | +1.20 % | 0.7 % | W64 |
| first roam, six stations | 0.02 to 0.12 s later | | | | W63 |
| Background-2 delay (inside, at 4.1 standard errors) | 0.008232 s | 0.008093 s | +1.71 % | 2 % | W66 |

**Does the verdict spread move with the key?** Measured the way `wlan-pcf-vs-dcf` was: the
twenty seeds under 8 re-draws of each key besides its own draw, the name key at `24784f33`
with a salt mixed into the name hash and the old object-id key at main `e2ace695` with a salt
mixed into the stream id, GCC 15.2 Release, neither salt committed. Inside / outside over the
nine runs of a key, 9 equal and none invalid in every one:

- object id (main `e2ace695`): 5 of 9 read 56 / 14; 3 read 57 / 13; 1 read 58 / 12.
- name (`24784f33`): 4 of 9 read 57 / 13; 4 read 56 / 14; 1 read 61 / 9.

The spread does not move. What the three open findings rest on holds under both keys in every
run (mean difference and its range over the nine runs):

| | object id, 9 runs | name, 9 runs |
|---|---|---|
| W64, global media access delay | +191.8 % (186.7 to 195.7), outside in 9 | +191.4 % (186.1 to 197.4), outside in 9 |
| W64, global delay | +178.7 % (174.0 to 182.2), outside in 9 | +178.2 % (173.2 to 184.1), outside in 9 |
| W64, Reversed QAP delay | +130.5 % (123.5 to 134.6), outside in 9 | +133.0 % (128.1 to 136.4), outside in 9 |
| W64, Default QAP delay | +171.7 % (167.7 to 175.8), outside in 9 | +168.4 % (156.6 to 175.8), outside in 9 |
| W64, Reversed QAP throughput | +42.4 % (41.0 to 43.9), outside in 9 | +42.2 % (41.5 to 43.9), outside in 9 |
| W64, Default QAP throughput | +23.1 % (21.4 to 24.6), outside in 9 | +22.8 % (21.7 to 24.4), outside in 9 |
| W64, global throughput | +1.37 % (1.19 to 1.59), outside in 9 | +1.32 % (1.09 to 1.56), outside in 9 |
| W63, the six banded first roams | outside in 9, 9, 9, 9, 9 and 8 | outside in 9, 9, 8, 8, 8 and 8 |
| W66, Background-2 delay | +2.77 % (1.79 to 3.47), mean z 4.86, outside in 5 | +2.55 % (1.71 to 3.09), mean z 4.72, outside in 4 |

W65 stays closed under both: no run of the 18 has an invalid statistic. (Before #407 the same
18 runs, at `afe64421` and main `1dd46a8c`, had the same seven invalid in every run and an
eighth, Best Effort-2's delay, in one run of the name key.)

Two things the re-draws add. W66's difference is there in all 18 runs at more than four
standard errors on average, and whether the band calls it outside is the draw's (9 of 18);
the old key's own draw read +3.46 %, the top of its range. And a first roam that falls inside
its band does so because one of our seeds has an early extra roam, as the reference's seed
6939 has: it happens under both keys (one station in one run of the old key, four in one run
of the name key, which is that key's 61 / 9), and in the other runs the six read late by the
same 0.02 to 0.12 s.

**The tests.** No test of this case was pinned to an old-key draw: at `24784f33` (GCC 15.2
Release, one run) `netlab_wlan_11e_moving` passed in 9.3 s inside `ctest -j4 -LE
"long|extended"` (129 of 129), and `ctest -j4 -L extended` passed 2 of 2 in 19 s.

## 12. What is left

- **No finding of this case is open.** W63, the late roams, is closed (section 13); so is W65, the
  stamp of an unstamped packet (section 14); and so are W64 and W66, the stations' buffer (section
  15).
- **The HCF statistics.** The `WLAN (Per HCF Access Category)` series are still read by no test.
- **A `ValidationCase`.** The comparison is a script run by hand (`reduce11e.py`, `band_rule.py`);
  it can become a gate now that W64 is settled.

## 13. W63: the reference measures distances on the earth (2026-12-31)

Each station's first loss of BSS 1 was traced on both sides in seed 1415: ours from our run, the
reference's from the capture's own series at full precision. The roam is the same code on both
sides. A beacon under -95 dBm is evaluated as not received (`wlan_power.ps.c:223-259`), each miss
multiplies the reliability by 0.8, and the fourth in a row takes it under 0.5
(`wlan_support.ex.c:1099-1172`); the -1 is then written when that fourth beacon ends, which puts
it on the 0.02 s beacon grid plus the beacon's airtime, 0.65 ms (0.81 ms for BSS 2), on both sides.
What differed is which beacon was the first under the threshold.

In free space with c = 3e8 at 2.437 GHz the threshold is 954.150 m from the access point. Measured
on flat metres that predicts all sixteen of our losses (BSS 1 and BSS 2) to the beacon. The
reference places the metre subnet on the earth (section 2) and measures the chord between
geocentric points, each point's longitude divided by the cosine of its own latitude (finding K84).
Thirty kilometres east of the subnet's corner that stretches the distance between two points that
differ in latitude by about x tan(latitude) dy / R. That is up to 1.2 m at the threshold, so the
reference's stations cross it earlier; the effect grows with a station's north-south offset from
the access point. Measured that way, the same formula predicts all sixteen of the reference's
losses to the beacon. The flat prediction less the earth one, which is what our times less the
reference's were to the beacon, in seconds, as printed by
`sim/tools/opnet/probes/wlan-11e-study/w63_earth.py` (2026-12-31):

| station | BSS 1 | BSS 2 |
|---|---|---|
| Voice-1 | 0.080 | 0.080 |
| Voice-2 | 0.040 | 0.060 |
| Video-1 | 0.120 | 0.120 |
| Video-2 | 0.040 | 0.040 |
| Background-1 | 0.100 | 0.120 |
| Best Effort-1 | 0.080 | 0.080 |
| Best Effort-2 | 0.020 | 0.000 |
| Background-2 | 0.080 | 0.100 |

The network now declares its placement, and the medium measures through it (finding W63).

The twenty seeds with it, twice (Release GCC 15.2, `netlab_wlan_11e_tests "[.w11e-seed]"`;
`reduce11e.py`, `band_rule.py` and `roamcmp.py` against the capture, 2027-01-01): on the merge with
main `e2ace695` (`024c8971`, W65 included, the object-id stream key; 47 s for the twenty at load
14-22), and on the merge with main `dbcce7d4` (`5fde1109`, the name key of section 11.1; 55 s at
load 12-22). The key re-draws every run, so the two columns on the right are two draws of the
same code; the left one is the old key's without W63.

| | before W63, object-id key (`bdcb0a90`) | with W63, object-id key (`024c8971`) | with W63, name key (`5fde1109`) |
|---|---|---|---|
| station-runs through the reference's sequence of BSSs | 158 of 160 | 155 of 160 | 158 of 160 |
| changes of BSS at the reference's time to 1e-9 s | 10 | 160 | 160 |
| within one beacon interval, 20 ms, not exact | 54 | 442 | 450 |
| further | 568 | 18 | 22 |
| first loss of BSS 1 within one beacon | 12 of 158 | 152 of 155 | 155 of 158 |
| first-roam statistics inside their bands | 2 of 8 | 8 of 8 | 8 of 8 |
| all statistics: equal, inside, outside | 9, 57, 13 | 9, 63, 7 | 9, 63, 7 |

The changes that are not exact are beacons sent when the medium let the access point send, which
each run's traffic decides. Seed 1415 is the reference's to within one beacon for every station
under both keys (to 0.1 s for every change under the old one). What is left of the roams is a burst
of beacons missed together, on one side only: in the reference's seed 6939 two stations lose BSS 1
at 253.98 s and rejoin it 0.55 s later; under the old key five of our stations lost BSS 2 together
at 477.96 s in seed 4944, under the name key none of ours does. The seven statistics outside are
W64's under both keys, section 11.1's thirteen less W63's six first roams (its entry has the
re-reading): the Default and Reversed QAPs' throughput, their delay, the global throughput, delay
and media access delay. Background-2's delay (W66) is inside, at +2.65 % under the old key and
+2.48 % under the name key.

## 14. W65: the reference's kernel stamps a packet when it creates it (2026-12-31)

A probe in the reference (`sim/tools/opnet/probes/w65-pk-stamp/`, one VM visit) read the stamp
of packets nothing stamped, of copies, and of segments through segmentation and reassembly
buffers. A packet reads its creation time and module; a segment is created, and stamped, when it is
taken out of the buffer; reassembling a whole segment gives back the packet that was inserted. Our
packet layer now does the same (finding W65), and the frame a station recovers after a roam, a
segment made before the roam, has a delay measured from when that segment was taken out.

The twenty seeds at the fix (`bdcb0a90`, Release GCC 15.2, `netlab_wlan_11e_tests
"[.w11e-seed]"` at load 16-27, about 10 s each; `reduce11e.py` and `band_rule.py` against the
capture, 2026-12-31): no sample of about -3e100 s is left, and the seven statistics W65 made
invalid compare.

| statistic, window [180, 720) | ours | reference | difference | band | verdict |
|---|---|---|---|---|---|
| Voice-2 delay | 0.01266 s | 0.01386 s | -8.66 % | 30 % | in |
| Video-1 delay | 0.009125 s | 0.008861 s | +2.98 % | 10 % | in |
| Background-1 delay | 0.01033 s | 0.01027 s | +0.65 % | 9 % | in |
| Best Effort-1 delay | 0.008029 s | 0.007932 s | +1.23 % | 2 % | in |
| Reversed QAP delay | 2.804 s | 1.237 s | +127 % | 20 % | OUT (W64) |
| Default QAP delay | 1.851 s | 0.6826 s | +171 % | 20 % | OUT (W64) |
| global delay | 0.1240 s | 0.04489 s | +176 % | 20 % | OUT (W64) |

Of 79 statistics: 9 equal, 57 inside their bands, 13 outside. Nothing else moved: 70 of the 960
series files differ from those of `46eaeb48`, every one a delay series, and every seed's event
count is the same.


## 15. W64 and W66: the stations' buffer (2027-01-01)

The `.nt.m` sets `Buffer Size` to 2 024 000 bits in the records of the three access points only;
the eight stations' records do not set it, so they keep `wlan_dispatch`'s declared default of
256 000 bits (`ref_prm_defaults.inc`; `wlan_station_adv.nd.m` does not promote it). The builder
gave every node 2 024 000. `wlan_mac_hcf.pr.c:2466-2471` drops a packet from the higher layer when
the queue's bits plus the packet's would pass the buffer, so while a station scans for a new BSS,
about 20 seconds around each roam, the reference's station keeps about 21 of its 12 000-bit
packets and ours kept about eight times as many, sending them after it joined with delays of many
seconds. That was W64's excess in the media access delay, the QAPs' throughput and delay and the
global delay, and it was W66, Background-2's delay, too.

The builder now sets 256 000 on a station and 2 024 000 on an access point, red first
(`netlab_wlan_11e_tests`, "WLAN-11e_study: each node's buffer is the .nt.m's, 2 024 000 bits at an
access point and 256 000 at a station"). The twenty declared seeds at `16b408f8`, the merge with
main `71a68ab4` (which carries K212's draw order for `bursty_source`, the stations' source too),
Release GCC 15.2, `reduce11e.py` and `band_rule.py` against the capture, 2027-01-01: of the 79
statistics 9 equal and 70 inside their bands, none outside.

| statistic, window [180, 720) | ours | reference | difference | band | verdict |
|---|---|---|---|---|---|
| global media access delay | 0.010840 s | 0.011010 s | -1.54 % | 4 % | in |
| global delay | 0.04443 s | 0.04489 s | -1.04 % | 3 % | in |
| Reversed QAP delay | 1.228 s | 1.237 s | -0.71 % | 8 % | in |
| Default QAP delay | 0.6740 s | 0.6826 s | -1.26 % | 5 % | in |
| Reversed QAP throughput | 10 569 bit/s | 10 505 bit/s | +0.61 % | 6 % | in |
| Default QAP throughput | 19 715 bit/s | 19 739 bit/s | -0.12 % | 5 % | in |
| global throughput | 746 830 bit/s | 746 440 bit/s | +0.05 % | 0.7 % | in |
| Background-2 delay | 0.008155 s | 0.008093 s | +0.76 % | 2 % | in |

In seed 1415 (`long_mad.py`) 88 of our media access delay samples are over 1 s, summing to
1 209 s, against the reference's 84 summing to 1 147 s, with as many in each 10 s bin (21, 24, 22
and 21 here against 22, 21, 22 and 19 in [240, 250), [250, 260), [480, 490), [490, 500)) and the
longest at the same instant (17.07 s here, 16.92 s there, at 256.061 s); before the fix ours had
502, summing to 4 007 s. The roams (`roamcmp.py`): 158 of 160 station-runs have the reference's
sequence, and of their changes 178 are exact, 438 within a beacon and 16 further.

**Under other draws.** The twenty seeds again under 8 salts of the name key (`NL_SALT`, the
measurement patch of `sim/docs/rng.md`, not committed), at `3ad80159`, Release GCC 15.2,
2027-01-01: every salt reads 9 equal and 70 inside, none outside. Over the 8, the mean difference
from the reference and its range:

| statistic, window [180, 720) | mean difference | range | mean z |
|---|---|---|---|
| global media access delay | -0.83 % | -1.55 to +0.56 % | -0.82 |
| global delay | -0.48 % | -1.09 to +0.24 % | -0.68 |
| Reversed QAP delay | +0.93 % | -0.34 to +1.86 % | +0.54 |
| Default QAP delay | -0.83 % | -2.47 to +0.62 % | -0.58 |
| Reversed QAP throughput | -0.24 % | -1.31 to +0.80 % | -0.19 |
| Default QAP throughput | +0.04 % | -1.06 to +0.96 % | +0.03 |
| global throughput | +0.22 % | +0.04 to +0.50 % | +1.23 |
| Background-2 delay | +0.85 % | +0.63 to +1.10 % | +1.92 |

Seed 1415 has 85 to 91 media access delays over 1 s in the 8, summing to 1 165 to 1 239 s (the
reference's 84 and 1 147 s). Two statistics keep one sign in all 9 draws, the global throughput
and Background-2's delay, each inside its band every time. Every draw is compared with the same
twenty reference runs, whose own mean is one draw (finding K212 was exactly that), so a lean of
one sign across our draws at a mean z under 2 is what one reference draw gives; it is recorded
here and not filed. **What would reopen it:** if a fresh capture of the reference, on seeds other
than the declared twenty, leaves Background-2's delay leaning high at a mean z of 2 or more across
our draws, it is filed then.
