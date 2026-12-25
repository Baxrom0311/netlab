# Case notes: `wlan-dcf-two-station`

Status: **measured 2026-12-23. All 29 numbers agree** (22 agreed, 5 failed and 2 were
inconclusive at the capture; findings W47, W40, W41, W42 and W43 have been fixed since, on branch
`sim/wlan-dcf-fixes`, measured there 2026-12-24 on the Debug build with ASan and UBSan). `state = CaseState::Ready`, with a gate of its own
(`netlab_validate_case_wlan_dcf_two_station`) that demands exactly that outcome.

This file was a specification until that day, written before any reference data existed. The
capture replaced most of it, and section 6 lists what the specification predicted wrongly, because
those predictions are the best record of what could not be known without running the reference.

Every figure below is from one of three sources, and says which:

* **the capture** - twenty runs of the reference simulator, `-kernel_type development`, 100.005 s
  each, reduced by `netlab-validate parse-export --case wlan-dcf-two-station` into
  `sim/validation/reference/wlan-dcf-two-station/opnet.ref`;
* **our run** - `netlab-validate run wlan-dcf-two-station`, Debug build with ASan and UBSan,
  GCC 15.2.0, on this machine, 2026-12-23: at the capture on branch `sim/wlan-dcf-two-station`,
  and after each fix on `sim/wlan-dcf-fixes` (section 4 gives both where they differ);
* **the probe** - one more reference run at a second operating point, for finding W40.

---

## 1. What the case is

Two 802.11b stations, `a` at x = 0 and `b` at x = 10 m, in one subnet on a metre grid. No access
point, so an independent BSS. `a` offers one 1000-bit MSDU every 10 ms to `b` from t = 0.1 s; `b`
offers nothing and acknowledges. Nothing ever contends.

| parameter | value | where the reference has it |
|---|---|---|
| node model | `wlan_station_adv`, both stations | the installation's, as a private copy (section 2) |
| physical characteristics | Direct Sequence | the model's default, not set |
| data rate | 11 Mbit/s | the model's default, not set |
| channel | 1: 2401 to 2423 MHz | automatic assignment; printed by the channel-match stage |
| transmit power | 0.005 W | default |
| reception-power threshold | -95 dBm | default |
| RTS and fragmentation thresholds | none | default |
| short and long retry limits | 7 and 4 | default |
| buffer | 256 000 bits | default |
| MAC addresses | 1 and 2 | promoted `Wireless LAN MAC Address` |
| destination | 2 at `a`, 1 at `b` | promoted `Destination Address` |
| traffic at `a` | start 0.1 s, ON constant (1e+06), OFF constant (0), interarrival constant (0.01), size constant (125) - the attribute is in BYTES | `Traffic Generation Parameters` |
| traffic at `b` | none | the default, which never starts |
| simulation attributes | `Closure Method (non-TMM)` = No Occlusion, `WLAN Transmission Candidacy` = Objects Across Entire Network, `WLAN Beacon Transmission Count` = Periodic | **on the command line** (section 2) |
| seeds | twenty four-digit blocks of the decimals of pi | |
| window | [10.005, 100.005) s | half a millisecond off the arrival grid: 9000 arrivals |

On our side the same network is `WlanBuilder::add_station` twice
(`sim/modules/validate/src/case_wlan_dcf.cpp`), with `PhyType::DsssLong`, channel 1 and the same
numbers.

## 2. How the reference side was built

`NLWDmk.em.c` (in `sim/tools/opnet/probes/wlan-dcf-two-station/`, with the capture script and the
record of every file the runs created) is an External Model Access program. It does three things a
GUI-built scenario would not need, and each is there for a measured reason.

**It runs private copies of every WLAN model.** No WLAN process model, pipeline stage or support
file of the installation had ever been compiled: a listing of the installation's object files
before the first run shows none for `wlan_dispatch`, `wlan_mac`, `wlan_mac_hcf`,
`wlan_mac_interface`, `wlan_support` or any `wlan_*` stage. The simulator compiles a model where
it finds it, so running `wlan_station_adv` as it stands would have written about fifteen object
files into the installation. The program therefore writes the five process models and the node
model under the prefix `NLWD` into the user model directory, changed in nothing but the names they
call each other by - five references in the dispatcher, one in each MAC, nine stage attributes in
the node model - and `make_copies.sh` writes the nine `wlan_*` stages and `wlan_support` beside
them, the stages with their entry point renamed and the support file byte for byte (`fc /b` in the
VM: no differences). The fourteen `dra_*` default stages the node model also uses were already
compiled in the installation and are used from there. **The installation's listing - 13 101 lines
of name, size and write time - is byte-identical before and after every run.**

**It repairs the sink.** The installation's `sink` process model has two transitions out of
DISCARD that are true together; the copy drops one. Nothing compared in this case comes from the
sink.

**The run names three simulation attributes.** The WLAN models declare simulation attributes, and
in a batch run an attribute that is not on the command line does not exist - the model's default
is not applied. Without `Closure Method (non-TMM)` the default closure stage falls back to an
earth line-of-sight test, and two stations at altitude 0 never reach each other: in the first
trial `a` retried every frame seven times and dropped it, and `b` received nothing. That was
diagnosed with three stages instrumented to print (`diag.patch`): the receiver group accepted both
directions and the channel-match stage was never called. The three attributes are given their
documented default symbols, and they are recorded in the reference file's
`meta simulation-attributes` line and in the case (`opnet_sim_attrs`).

The runs use `-kernel_type development`, because that is the kernel the installed objects the
models link against are compiled for.

## 3. What the reference does at this operating point

All MEASURED in the capture; times are those of the reference's vectors.

* **The frame.** A data frame starts at 0.1 + 0.01 k s exactly and is 3336 bits and 303.273 us
  long: 1000 bits of MSDU, a 224-bit header, and the 192 us long PLCP preamble and header carried
  **as bits at the frame's own rate**, 2112 of them at 11 Mbit/s. The ACK is 304 bits and 304 us:
  112 bits and the same 192 us at the 1 Mbit/s it is sent at. These totals are what `Data Traffic
  Sent/Rcvd` and `Control Traffic Sent/Rcvd` are written with.
* **The crossing** is 33.333 ns: 10 m at 3.0e8 m/s, the constant of every reference pipeline
  stage. The power stage reads the distance as 9.9999999999990745 m.
* **The link.** Received power 4.8982e-9 W (path loss 9.7964e-7 at the channel's centre,
  2412 MHz), SNR 47.4565 dB on every frame in every run.
* **The exchange.** The ACK starts 10 us after the frame's last bit arrives. `Wireless Lan.Delay`
  at `b` is 303.306 us: the air time plus the crossing.
* **Media access delay is 0 on every frame.** The statistic is written when a frame is first
  handed to the transmitter, and every MSDU arrives at an idle station.
* **A contention window follows every acknowledged frame.** `Backoff Slots` is written once per
  frame, 50 us after the ACK ends (0.100667339 s for the first), with a value uniform on 0 to 31:
  mean 15.48 over the twenty windows' 180 002 samples, against 15.5. The queue is empty while this
  happens (finding W40).
* **Queue size** is 1 from the arrival to the end of the ACK and 0 otherwise.
* **Two frames in 180 000 carried a bit error**, one in each of seeds 3846 and 7950, both data
  frames at `b`. `bit errors per packet` was 1 and `bit error rate` 1/3336 on each; the frame was
  not acknowledged, `a` began the retransmission 1.81 and 1.51 ms after the first attempt, and `Retransmission Attempts` read 1
  for that MSDU. That rate is the `cck_11` curve's last sample, 5.6e-9 at 10 dB, held for every
  higher SNR: 3336 x 5.6e-9 = 1.9e-5 a frame, 3.4 expected in 180 000. **No ACK carried one**: an
  ACK is judged by the 1 Mbit/s curve, which is exactly zero here (finding W47).
* **`AP Connectivity`** is one sample, -1, at t = 0.
* **`Management Traffic Sent`** does not exist on either station (finding W46, closed: ours now
  registers it on access points only).
* 100.005 s is about 260 000 events.

## 4. The twenty-nine numbers

Reference and ours are the means over the twenty runs; the band is the half-width in the
statistic's own unit. From our run and the capture. Where a fix moved our figure, the cell gives
the figure at the capture, an arrow, and the figure after the fix named in brackets.

Two of those moves are AWAY from the reference, and both are one event: W40's fix moved `Delay`
mean and `Queue Size` in seed 3846 alone, each by 0.92 ms of one frame's time (46 slots). That
seed holds our only retransmission, and the window that now follows every frame takes draws from
the same stream, so the retransmission's backoff is a different draw. Each figure is still inside
its band by more than twenty times the move.

| owner | statistic | reduction | reference | ours | band | verdict |
|---|---|---|---|---|---|---|
| `a.wireless_lan_mac` | `Wireless Lan.Load (bits/sec)` | sum-per-time | 100000 | 100000 | 0.0001 | pass |
| `a.wireless_lan_mac` | `Wireless Lan.Load (packets/sec)` | sum-per-time | 100 | 100 | 1e-07 | pass |
| `a.wireless_lan_mac` | `Wireless Lan.Media Access Delay (sec)` | max | 0 | 0 | 1e-09 | pass |
| `a.wireless_lan_mac` | `Wireless Lan.Retransmission Attempts (packets)` | mean | 1.111111111e-05 | 3.333333333e-05 -> 5.555555556e-06 (W47) | 0.0001 | pass |
| `a.wireless_lan_mac` | `Wireless Lan.Queue Size (packets)` | time-average | 0.06173578081 | 0.06173963595 -> 0.06173496556 (W47) -> 0.06173445445 (W40) | 6.173578081e-05 | pass |
| `a.wireless_lan_mac` | `Wireless Lan.Data Traffic Sent (bits/sec)` | sum-per-time | 333603.7067 | 122404.08 -> 122400.68 (W47) -> 333601.8533 (W41) | 333.6037067 | pass (failed before W41's fix) |
| `a.wireless_lan_mac` | `Wireless Lan.Data Traffic Sent (packets/sec)` | sum-per-time | 100.0011111 | 100.0033333 -> 100.0005556 (W47) | 0.1000011111 | pass |
| `a.wireless_lan_mac` | `Wireless Lan.Control Traffic Rcvd (bits/sec)` | sum-per-time | 30400 | 334400 -> 30400 (W42) | 3.04e-05 | pass (failed before W42's fix) |
| `a.wireless_lan_mac` | `Wireless Lan.Control Traffic Rcvd (packets/sec)` | sum-per-time | 100 | 100 | 1e-07 | pass |
| `a.wireless_lan_mac` | `Wireless Lan.Backoff Slots (slots)` | count-per-time | 100.0011111 | 0.003333333333 -> 0.0005555555556 (W47) -> 100.0005556 (W40) | 0.1000011111 | pass (failed before W40's fix) |
| `a.wireless_lan_mac` | `Wireless Lan.AP Connectivity` | time-average | -1 | 0, now -1 | 1e-09 | pass since W43 (fail at the capture) |
| `b.wireless_lan_mac` | `Wireless Lan.Throughput (bits/sec)` | sum-per-time | 100000 | 100000 | 0.0001 | pass |
| `b.wireless_lan_mac` | `Wireless Lan.Delay (sec)` | min | 0.0003033060606 | 0.00030330606 | 2e-12 | pass |
| `b.wireless_lan_mac` | `Wireless Lan.Delay (sec)` | mean | 0.0003033244748 | 0.0003033163226 -> 0.0003033112115 (W40) | 3.033244748e-07 | pass |
| `b.wireless_lan_mac` | `Wireless Lan.Data Traffic Rcvd (bits/sec)` | sum-per-time | 333600 | 333609.2667 -> 333600 (W47) | 0.0003336 | pass (inconclusive before W47's fix) |
| `b.wireless_lan_mac` | `Wireless Lan.Control Traffic Sent (bits/sec)` | sum-per-time | 30400 | 11200.31111 -> 11200 (W47) -> 30400 (W41) | 3.04e-05 | pass (failed before W41's fix) |
| `b.wireless_lan_mac` | `Wireless Lan.Control Traffic Sent (packets/sec)` | sum-per-time | 100 | 100.0027778 -> 100 (W47) | 1e-07 | pass (inconclusive before W47's fix) |
| `(global)` | `Wireless LAN.Delay (sec)` | mean | 0.0003033244748 | 0.0003033163226 -> 0.0003033112115 (W40) | 3.033244748e-07 | pass |
| `(global)` | `Wireless LAN.Throughput (bits/sec)` | sum-per-time | 100000 | 100000 | 0.0001 | pass |
| `(global)` | `Wireless LAN.Load (bits/sec)` | sum-per-time | 100000 | 100000 | 0.0001 | pass |
| `(global)` | `Wireless LAN.Network Load (bits/sec)` | sum-per-time | 100000 | 100000 | 0.0001 | pass |
| `(global)` | `Wireless LAN.Media Access Delay (sec)` | max | 0 | 0 | 1e-09 | pass |
| `(global)` | `Wireless LAN.Retransmission Attempts (packets)` | mean | 1.111111111e-05 | 3.333333333e-05 -> 5.555555556e-06 (W47) | 0.0001 | pass |
| `b.ra_rx` | `radio receiver.received power (W)` | max | 4.89821878e-09 | 4.898218777e-09 | 4.89821878e-17 | pass |
| `b.ra_rx` | `radio receiver.signal/noise ratio (dB)` | mean | 47.45652148 | 47.45652148 | 1e-06 | pass |
| `b.ra_rx` | `radio receiver.busy` | time-average | 0.0303276097 | 0.03032828361 -> 0.03032744118 (W47) | 3.03276097e-05 | pass |
| `a.ra_rx` | `radio receiver.busy` | time-average | 0.0304 | 0.03040084444 -> 0.0304 (W47) | 3.04e-05 | pass |
| `a.ra_tx` | `radio transmitter.busy` | time-average | 0.03032760969 | 0.03032828361 -> 0.03032744118 (W47) | 3.032760969e-05 | pass |
| `b.ra_tx` | `radio transmitter.busy` | time-average | 0.0304 | 0.03040084444 -> 0.0304 (W47) | 3.04e-05 | pass |

The bands are four, and `sim/modules/validate/src/case_wlan_dcf.cpp` states each once:

* **exact, 1e-9 relative** - a quantity nothing random touches;
* **two picoseconds** - the one single time, `Delay|min`. Our kernel counts picoseconds and the
  reference keeps a double; the delay is two terms, each rounded down to a whole picosecond here,
  and ours is 0.61 ps short of the reference's 303 306 060.61 ps;
* **rare, 1e-3 relative** - a quantity a retransmission moves. One retransmission moves a 9000-frame
  window's value by about 1.1e-4 of itself;
* **1e-4 retransmissions a frame, absolute** - five times the 1.9e-5 the curve's floor implies.

The received power has its own, 1e-8: the converter prints 17 decimal places and not 17 digits,
so 4.89821878e-09 is all the reference file holds of it.

Nineteen of the twenty-nine have a closed form, in `analytic.ref` and recomputed independently in
`sim/modules/validate/tests/test_cases.cpp`. The other ten are moved by a retransmission, and say
so in the case, in the file and in the test.

## 5. The lines that do not pass, and the findings behind them

Seven at the capture; none since W47, W40, W41, W42 and W43 were fixed (2026-12-24). The rows are
kept below, marked closed.

| line | reference | ours | finding |
|---|---|---|---|
| `a` Data Traffic Sent (bits/sec) | 333 604 | 122 404, now 333 602 | **W41, closed**: the Sent statistics were written with the MAC frame's bits, without the PLCP overhead the reference's packet carries |
| `b` Control Traffic Sent (bits/sec) | 30 400 | 11 200, now 30 400 | **W41, closed** |
| `a` Control Traffic Rcvd (bits/sec) | 30 400 | 334 400, now 30 400 | **W42, closed**: a received frame was counted at the size the medium charged, which for an ACK was its air time at the channel's 11 Mbit/s |
| `a` Backoff Slots, samples a second | 100.001 | 0.0033, now 100.0006 | **W40, closed**: no contention window followed an acknowledged frame when the queue was empty |
| `a` AP Connectivity | -1 | 0, now -1 | **W43, closed**: it was a flag here and an identifier there |
| `b` Control Traffic Sent (packets/sec) | 100 exactly | 100.003, now 100 | **W47, closed**: ours judged an ACK by the 11 Mbit/s curve and lost five in 180 005; it now reads the 1 Mbit/s rate the ACK carries |
| `b` Data Traffic Rcvd (bits/sec) | 333 600 exactly | 333 609, now 333 600 | **W47, closed**: the frame retransmitted after a lost ACK was received twice |

Three more findings came out of the capture and are not lines of the case, because there is
nothing on our side to reduce: **W44** (nine of the thirteen statistics a reference radio channel
produces do not exist on our transceivers), **W45** (the reference's SNR vector is undefined
between receptions) and **W46** (`Management Traffic Sent` is registered on access points only).
All three are closed since 2026-12-24: the nine statistics exist with the shapes the capture
shows, the SNR vector is a value dated each reception's start and no value at its end, and no
line of the case moved for either (the same per-run values).

**W40 is the one that changes behaviour**, and this operating point hides it: 10 ms is longer
than any contention window, so apart from the statistic the two sides agree. The probe - the same
network at one MSDU every 800 us, seed 1415, 2 s - shows what it does when an MSDU arrives inside
the window: the reference delivered 1945 of 2376 with a media access delay rising to 0.2532 s,
and ours delivered 2375 with a media access delay of 0. Since the fix (2026-12-24, our run as in
the header) ours delivers 1951, with a media access delay rising to 0.2547 s (0.2543 s since
W32), and writes `Backoff Slots` 1950 times against the reference's 1944. The reference's own MAC
in this kernel (section 9), run at the same point the same day with the case edited for the
probe and not committed (`netlab-validate run-stats wlan-dcf-two-station-refmac --seed 1415`),
delivers 1963, writes 1963 and rises to 0.2506 s: the three agree to within a draw. Beside it
ours showed one difference that was not a draw, finding W32: its queue reached 257 MSDUs where
the reference's and the reference's MAC's stop at 256. A saturation case would measure it
properly.

All eight are in `sim/docs/reference-findings.md` with both sides cited, and
`netlab_wireless_tests "[w40],[w41],[w42],[w43],[w44],[w45],[w46],[w47]"` pins our side of each with the
reference's figure beside it.

## 6. What the specification predicted, and what the capture found

* **"Nine of the fourteen stages are WLAN-specific overrides whose sources are nowhere on this
  machine."** They were recovered on 2026-12-20 (finding W18) and are at
  `~/opnet_std/pipeline_stages/`; this case compiles them.
* **Media access delay 360 us** (a DIFS plus the mean backoff). It is 0: the frame is sent the
  instant it arrives.
* **`Retransmission Attempts` 1 per frame** (attempts). It is 0: the statistic counts retries.
* **The backoff distribution as the case's one three-way comparison.** The reference does produce
  it - 100 samples a second, mean 15.48 - through the post-transmission window this module did
  not have until W40 was fixed; the case compares the count (100.0006 a second since the fix),
  and the distribution is not one of its lines yet.
* **A deterministic case.** Not quite: the reference's error curve has a floor, and one
  9000-frame window in six carries a retransmission on either side.

## 7. What the case does not test

Contention, the hidden terminal, RTS/CTS, fragmentation, rate adaptation, an access point, a
beacon, roaming, 802.11a/g, any SNR at which the error curve is not at its floor, and any
propagation model but free space at 10 m. It exercises one frame exchange, 180 000 times.

## 8. Reproducing it

    # the reference side, in the VM (about 16 s a seed)
    cd sim/tools/opnet/probes/wlan-dcf-two-station
    ./make_copies.sh .
    ./nlwd_capture.sh gen
    ./nlwd_capture.sh seeds 100.005 1415 9265 3589 7932 3846 2643 3832 7950 2884 1971 \
                                    6939 9375 1058 2097 4944 5923 781 6406 2862 899
    ./nlwd_capture.sh stage 100.005 1415 9265 ...            # one staging file per seed
    netlab-validate parse-export --case wlan-dcf-two-station \
        --out sim/validation/reference/wlan-dcf-two-station/opnet.ref <staging>/seed-*.txt
    NLWD_BASELINE=<listing from before gen> ./nlwd_capture.sh clean

    # our side
    netlab-validate run wlan-dcf-two-station

## 9. The reference's own MAC in this kernel (`wlan-dcf-two-station-refmac`)

The second case of this scenario, added 2026-12-24, reads the same `opnet.ref`
(`ValidationCase::reference_case`) and replaces the wireless module's MAC with the reference's:
`wlan_dispatch`, which creates `wlan_mac` by name, and `wlan_mac_interface`, verbatim in
`sim/modules/refport/ref/src/`, in the reference's `wlan_station_adv` node layout
(`WlanBuilder`'s `reference_layout`), over this product's radio medium and pipeline. That makes
three columns against one file: the reference in its simulator, the reference's code here, and
our model here.

**All 29 agree** (`summary: 29 pass, 0 fail, 0 inconclusive`, GCC 15.2 Debug with ASan and UBSan,
2026-12-24, gate `netlab_validate_case_wlan_dcf_two_station_refmac`). So every line of section 5
is a difference of the wireless module's MAC: W40, W41, W42, W43 and W47 pass with the
reference's MAC over the same kernel, medium and pipeline. The reference's MAC writes 100 backoffs
a second, 304 control bits a frame, 3336 data bits a frame and -1 for AP Connectivity, and loses
no ACK.

Two differences of OURS had to be answered first, and the case would not have agreed without them:

| line, before | reference | reference's MAC here | finding |
|---|---|---|---|
| `a` Queue Size, time average | 0.0617 | 0.0341 | **K113**: the reference's MAC sends its ACK at 1 Mbit/s and says so only in the frame's `Tx Data Rate` field. This product's txdel divides by the channel's 11 Mbit/s, so the ACK took 27.6 us on the air, not 304, and the frame left a's queue 276 us early |
| `a.ra_rx`, `b.ra_tx` busy | 0.0304 | 0.00276 | **K113** |
| global Network Load | 100 000 | not found | **K114**: dimension 0 of a statistic `wlan_dispatch.pr.m` declares with 8. The dispatcher's declarations were missing, and this product names a dimension `[0]` where the reference names it by its annotation |

The answer to K113 is the reference's own `wlan_txdel` and `wlan_ber` stages
(`sim/modules/refport/src/ref_wlan_stages.cpp`), installed in this case's pipeline. The wireless
module's MAC does not need them: it carries each frame's rate in a zero-width `tx_data_rate` field
and its own txdel and BER stages read it (findings W47, W41 and W42, closed on 2026-12-24), the
same device as the reference's `Tx Data Rate`. Since K115 the stations'
transmitter-busy wire fires on its falling edge only, as `wlan_station_adv.nd.m` stores it; the
case agreed on all 29 before and after that change (gate runs at `9cb17b23` and `adf99bab`), and
it is what lets the reference's HCF MAC wait for its ACK at all. The run needs the
reference's order of one instant, which is the kernel's since finding K72 closed (2026-12-23).
When this case was written it was not: the old order is what stopped the first run -- station b
looked up a BSS list that station a had already destroyed -- two reference WLAN MACs were
refused by name under it (K72, the WLAN MAC among its observables), and the case ran under an
environment switch that no longer exists.

    netlab-validate run wlan-dcf-two-station-refmac
