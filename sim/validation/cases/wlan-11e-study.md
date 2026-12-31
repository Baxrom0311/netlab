# Case notes: `WLAN-11e_study`

**State: built and run, not compared (2026-12-30).** The reference's example network
`WLAN-11e_study` is built in this kernel from the reference's own `wlan_dispatch`, `wlan_mac_hcf`,
`wlan_mac` and `wlan_mac_interface` (`sim/modules/validate/src/case_wlan_11e.cpp`). Two seconds of
it run clean and give one result at 1, 2 and 4 threads. No `ValidationCase` exists and nothing of
the reference has been captured for it: this is the HCF MAC's first run, not a comparison.

## 1. What the network is

Eleven `wlan_station_adv` nodes, as the installation's `example_networks/WLAN-11e_study.nt.m` gives
them: three access points and eight stations. All are DSSS at 5.5 Mbit/s and 0.003 W, with a
2 024 000-bit buffer.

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

Two things are ours. Positions are taken as flat metres on the scenario's plane. A station's
trajectory is the `.trj` file's four waypoints, relative to where it starts.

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
