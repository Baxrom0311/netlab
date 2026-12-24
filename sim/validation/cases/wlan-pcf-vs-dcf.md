# Case notes: `wlan-pcf-vs-dcf`

**State: declared and captured on the reference side; not yet built on ours.** There is no
`ValidationCase` of this name yet. This file exists first so that the seed list, the statistics,
the window and the band rule are in the history before the capture (`sim/docs/validation.md`
section 8, step 5).

## 1. What the case is

The reference's own example scenario `WLAN/PCF_vs_DCF`, unchanged: one independent BSS of nine
`wlan_station_adv` nodes - an access point, six stations with the point coordination function
enabled (`PCF_wkstn 1`, `2`, `5`, `6`, `7`, `8`) and two without (`DCF_wkstn 3`, `4`). Frequency
hopping, 2 Mbit/s, 0.005 W, beacon interval 0.02 s, a 2 024 000-bit buffer. Every station's source
starts at 0.02 s and stays on: interarrival `exponential (0.020)`, packet size `exponential (92)`
bytes. The PCF stations and the access point carry `PCF Parameters` with `CFP Beacon Multiple` 1,
`CFP Offset` 0, `Max Failed Polls` 2 and a `CFP Interval` of 0.018 s on five stations and 0.01 s on
the sixth and on the access point. One minute; the scenario's own seed is 128. Read from the
attribute dump of the installed network model, taken through the reference's model library on
2026-12-24 (producer: `nlgen net`, the dump kept outside this repository).

On our side it is to be built from the reference's own `wlan_dispatch`, `wlan_mac` and
`wlan_mac_interface` in this kernel (refport), as `wlan-dcf-two-station-refmac` is.

## 2. Declared before the capture (2026-12-24)

**What had been seen when this was written.** Two runs of the reference with the scenario's own
seed 128, which is not in the list below, through the scenario's own probe list, which records a
hundred buckets a vector and not the samples: 5 300 995 events each, global means
`Wireless LAN.Delay (sec)` 0.0234 and `Media Access Delay (sec)` 0.0113, `Load` and `Throughput`
about 328 kbit/s (producer: `op_cvov -vector_header` on that run, 2026-12-24). The two runs
differed only in `WLAN Beacon Transmission Count` (Periodic and 10) and their vector headers are
byte-identical.

**Seeds.** The first twenty four-digit blocks of the decimals of pi, in order:
1415 9265 3589 7932 3846 2643 3832 7950 2884 1971 6939 9375 1058 2097 4944 5923 0781 6406 2862 0899.

**Run.** 60 s, the scenario's own length. Simulation attributes: `WLAN Beacon Transmission Count`
Periodic, `Closure Method (non-TMM)` No Occlusion, `WLAN Transmission Candidacy` Objects Across
Entire Network, `WLAN AP Connectivity Check Interval` 10 - the four the single-seed runs used.

**The one change to the reference side: the probes record every value.** The scenario's probe list
is copied with each probe's capture mode set to `normal`, as every other case's probe list has it,
so that a mean is the mean of the samples on both sides and not a mean of bucket means. The
scenario, its node models and its attributes are not touched.

**Window.** [10 s, 60 s): ten seconds of warm-up. The compared statistics are written at packet
arrivals, which are Poisson, so no sample sits on an edge with positive probability.

**Statistics, 21.** Global: `Wireless LAN.Load (bits/sec)` and `Wireless LAN.Throughput (bits/sec)`
as sum per time; `Wireless LAN.Delay (sec)` and `Wireless LAN.Media Access Delay (sec)` as means.
Per station, for each of the eight non-AP stations: `Wireless Lan.Delay (sec)` and
`Wireless Lan.Media Access Delay (sec)` as means. For the access point:
`Wireless Lan.Media Access Delay (sec)` as a mean (it records no delay). These are the numbers the
scenario exists to show: what a polled station waits against what a contending one waits.

**Bands.** The rule of `sim/validation/cases/mm1-queue.md`: a band is four times the standard error
of the difference of the two twenty-run means, each side's standard error being its own measured
per-run standard deviation over sqrt(20), the two added in quadrature, rounded UP to one
significant figure, relative to the reference's mean. The numbers can only be filled in when both
sides have run; the rule is fixed now and a band is never loosened afterwards.

## 3. The reference side, captured (2026-12-24)

Twenty runs, one per seed, of a private copy of the scenario (`NLVC5`: the nine nodes' `model`
renamed to a private copy of `wlan_station_adv` that runs private copies of the WLAN process
models, because the installation holds no compiled object of them; the copy's dump differs from
the installed scenario's only in those names). Each run was bounded from inside its batch and ended
by itself, 5 256 067 to 5 362 663 events; the installation's listing did not change. The probe list
is the scenario's own 28 probes with capture mode `normal`. The 21 vectors of every run were
exported with `op_cvov -vector_data` at 17 digits. Everything is outside this repository
(`~/netlab-oracles/opnet/ema/refroot/validation-candidates/cap5-2026-12-24/`), and `opnet.ref` is
not written yet: `netlab-validate parse-export --case` needs the case, which needs the owners our
side gives these statistics.

Reduced over [10 s, 60 s) by a script of ours over the exported series (not by the harness, so
these are a preview and not the reference file): the mean over the twenty runs, and the per-run
standard deviation the band rule will use.

| statistic | mean of 20 runs | per-run sd |
|---|---|---|
| `Wireless LAN.Load (bits/sec)` | 331 341 | 0.89 % |
| `Wireless LAN.Throughput (bits/sec)` | 331 336 | 0.90 % |
| `Wireless LAN.Delay (sec)` | 0.026188 | 9.8 % |
| `Wireless LAN.Media Access Delay (sec)` | 0.012765 | 10.5 % |
| `PCF_wkstn 1` delay / media access delay | 0.013393 / 0.003820 | 3.0 % / 1.8 % |
| `PCF_wkstn 2` | 0.010315 / 0.003680 | 2.7 % / 3.3 % |
| `PCF_wkstn 5` | 0.016280 / 0.003693 | 2.9 % / 2.5 % |
| `PCF_wkstn 6` | 0.012608 / 0.003972 | 3.1 % / 3.9 % |
| `PCF_wkstn 7` | 0.024150 / 0.004858 | 3.8 % / 5.6 % |
| `PCF_wkstn 8` | 0.034382 / 0.006291 | 10.8 % / 6.5 % |
| `DCF_wkstn 3` | 0.049989 / 0.012589 | 18.4 % / 9.1 % |
| `DCF_wkstn 4` | 0.048569 / 0.013293 | 18.6 % / 9.3 % |
| `AP` media access delay | 0.018322 | 12.9 % |

The scenario's point is in the table: a contending station waits about 0.049 s end to end where a
polled one waits 0.010 to 0.034 s, and three times as long for the medium.

## 4. What is left

The builder and the `ValidationCase` on our side (the reference's `wlan_dispatch` as access point
with `PCF Parameters`, frequency hopping at 2 Mbit/s, and the on/off source the node model names),
then `opnet.ref` from the staging files, the bands by the rule of section 2, and the gate.
