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
