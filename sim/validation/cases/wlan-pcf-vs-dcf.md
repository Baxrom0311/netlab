# Case notes: `wlan-pcf-vs-dcf`

**State: built, gated and compared (2026-12-30): 21 of 21 statistics pass against the reference's
twenty runs.** The `ValidationCase` is `wlan-pcf-vs-dcf` (`sim/modules/validate/src/case_wlan_pcf.cpp`),
its bands are set by the rule of section 2 from both sides' measured spread (section 5), its
reference file `opnet.ref` was derived from the staged capture (section 3), and its gate is
registered (section 6). Sections 1 to 3 were written before our side existed and are kept as they
were, except where they said what was not built yet.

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

On our side it is built from the reference's own `wlan_dispatch`, `wlan_mac` and
`wlan_mac_interface` in this kernel (refport), as `wlan-dcf-two-station-refmac` is (section 4).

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
(`~/netlab-oracles/opnet/ema/refroot/validation-candidates/cap5-2026-12-24/`).

**The reference file (2026-12-30).** `sim/validation/reference/wlan-pcf-vs-dcf/opnet.ref` was
derived from the twenty staging files of that capture, `staging/seed-<seed>.txt`, 159 MB together,
by this command, run in the `staging/` directory with the files in the case's seed order:

```sh
netlab-validate parse-export --case wlan-pcf-vs-dcf \
    --out <repository>/sim/validation/reference/wlan-pcf-vs-dcf/opnet.ref \
    seed-1415.txt seed-9265.txt seed-3589.txt seed-7932.txt seed-3846.txt \
    seed-2643.txt seed-3832.txt seed-7950.txt seed-2884.txt seed-1971.txt \
    seed-6939.txt seed-9375.txt seed-1058.txt seed-2097.txt seed-4944.txt \
    seed-5923.txt seed-781.txt seed-6406.txt seed-2862.txt seed-899.txt
```

It was first written by the build of `20623882` (GCC 15.2 Debug with ASan and UBSan). The
input files' sha256 are kept beside it, in `sim/validation/reference/wlan-pcf-vs-dcf/staging.sha256`,
in the same order (a document of this tree holds no digest; `sha256sum -c --quiet` on that file in
the `staging/` directory checks all twenty). The build of `a24c47ae`, which carries the order fix
below, wrote the same file byte for byte twice: from that command, and from the glob `seed-*.txt`.

**One difference before landing, and its fix.** A scratch copy derived on 2026-12-29 from the glob
`seed-*.txt` (lexical order: 1058, 1415, 1971, ...) did not match the first file derived from the
command above: every `sample` line was equal, but 11 of the 21 twenty-run means differed by one
ulp, because the mean is a floating-point sum and the documents were summed in the order given, and
the `exported` and `command` lines named different runs, because they are copied from the first
document. `parse-export --case` now reduces in the case's seed order whatever order its command line
gives (`sim/docs/validation.md` section 5, "One capture, one file", which also lists seven
shipped references derived out of order).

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

## 4. Our side

Nine `wlan_station_adv` devices of the device library, placed and configured as the attribute dump
of section 1 says, by `build_wlan_pcf_vs_dcf` (`sim/modules/validate/src/case_wlan_pcf.cpp`). Each
node's MAC is the reference's own `wlan_dispatch`, which creates `wlan_mac`, with
`wlan_mac_interface` and the on/off source the node model names, over this product's radio medium
with the reference's `wlan_txdel`, `wlan_ber` and `wlan_power` pipeline stages. All nine share one
partition, because the medium does (`WirelessShared`) and the reference's WLAN MAC refuses a second
(finding K50).

Two findings were needed before one second of it ran:

- **W34**: the access point's `OFF State Time` is `exponential (0)`, which the reference loads as a
  distribution that always draws 0 and ours refused. Fixed in `op_dist_load`.
- **W35**: nothing on our side wrote the MAC's `rx_end_time`, which only the reference's
  `wlan_power` stage writes; during a collision the receiver read idle at the first frame's end, a
  station ran two backoffs at once and the run crashed at 0.294 s (seed 1415). The stage is ported
  (`sim/modules/refport/src/ref_wlan_power.c`) and installed by this case's builder; since
  2026-12-30 every pipeline carrying the reference's MAC installs it, and W35 is closed
  (`sim/docs/reference-findings.md`).

The statistics' owners are `(global)` and `<node>.wireless_lan_mac`, where `<node>` is the
scenario's own node name, so a statistic's key and its reference-side pattern
(`Independent BSS.<node>.Wireless Lan.<statistic>`) name the same node. All 21 are declared without
a closed form, and `analytic.ref` holds no number: every one is a random variable of a run, even the
offered load, and an expectation is not shipped as a reference number.

## 5. The bands, measured (2026-12-30)

Our twenty runs by the gate's twenty per-seed tests, built at `7bfac881` (GCC 15.2 Debug with ASan
and UBSan); the reference's twenty from the staged capture through `parse-export --case`; both
reduced over [10 s, 60 s) by the harness. "ours" and "ref" are the twenty-run means; the sds are
per-run sample standard deviations relative to each side's own mean; "4 SE" is four standard errors
of the difference relative to the reference's mean, and the band is that rounded up to one
significant figure; z is the difference over one standard error. The reduction is
`sim/tools/opnet/band_rule.py` over the two sets of per-run values (2026-12-30), and
the numbers can be reproduced from the gate's `measured.tsv` files and the staging.

| statistic | ours | ref | diff | sd ours | sd ref | 4 SE | band | z |
|---|---|---|---|---|---|---|---|---|
| global load (bit/s) | 330 134 | 331 357 | -0.37 % | 1.00 % | 0.89 % | 1.19 % | 0.02 | -1.24 |
| global throughput (bit/s) | 330 080 | 331 336 | -0.38 % | 0.99 % | 0.90 % | 1.19 % | 0.02 | -1.27 |
| global delay (s) | 0.025188 | 0.026188 | -3.82 % | 9.66 % | 9.79 % | 12.07 % | 0.2 | -1.27 |
| global media access delay (s) | 0.012246 | 0.012765 | -4.07 % | 10.27 % | 10.52 % | 12.89 % | 0.2 | -1.26 |
| `PCF_wkstn 1` delay | 0.013450 | 0.013393 | 0.43 % | 3.60 % | 2.97 % | 4.19 % | 0.05 | 0.41 |
| `PCF_wkstn 1` media access delay | 0.0038106 | 0.0038198 | -0.24 % | 3.24 % | 1.84 % | 3.33 % | 0.04 | -0.29 |
| `PCF_wkstn 2` delay | 0.010439 | 0.010315 | 1.20 % | 4.11 % | 2.72 % | 4.45 % | 0.05 | 1.08 |
| `PCF_wkstn 2` media access delay | 0.0036789 | 0.0036796 | -0.02 % | 3.04 % | 3.27 % | 3.99 % | 0.04 | -0.02 |
| `DCF_wkstn 3` delay | 0.044988 | 0.049989 | -10.00 % | 17.39 % | 18.38 % | 21.59 % | 0.3 | -1.85 |
| `DCF_wkstn 3` media access delay | 0.012753 | 0.012589 | 1.30 % | 10.68 % | 9.12 % | 12.66 % | 0.2 | 0.41 |
| `DCF_wkstn 4` delay | 0.045098 | 0.048569 | -7.15 % | 17.06 % | 18.62 % | 21.86 % | 0.3 | -1.31 |
| `DCF_wkstn 4` media access delay | 0.012578 | 0.013293 | -5.38 % | 12.70 % | 9.33 % | 13.61 % | 0.2 | -1.58 |
| `PCF_wkstn 5` delay | 0.016325 | 0.016280 | 0.28 % | 2.94 % | 2.87 % | 3.68 % | 0.04 | 0.30 |
| `PCF_wkstn 5` media access delay | 0.0037085 | 0.0036934 | 0.41 % | 3.09 % | 2.54 % | 3.59 % | 0.04 | 0.46 |
| `PCF_wkstn 6` delay | 0.012705 | 0.012608 | 0.76 % | 3.26 % | 3.10 % | 4.03 % | 0.05 | 0.76 |
| `PCF_wkstn 6` media access delay | 0.0039479 | 0.0039718 | -0.60 % | 3.57 % | 3.91 % | 4.72 % | 0.05 | -0.51 |
| `PCF_wkstn 7` delay | 0.024263 | 0.024150 | 0.47 % | 4.14 % | 3.82 % | 5.05 % | 0.06 | 0.37 |
| `PCF_wkstn 7` media access delay | 0.0048344 | 0.0048581 | -0.49 % | 5.03 % | 5.63 % | 6.74 % | 0.07 | -0.29 |
| `PCF_wkstn 8` delay | 0.034379 | 0.034382 | -0.01 % | 11.61 % | 10.82 % | 14.19 % | 0.2 | -0.00 |
| `PCF_wkstn 8` media access delay | 0.0062950 | 0.0062908 | 0.07 % | 6.27 % | 6.53 % | 8.10 % | 0.09 | 0.03 |
| `AP` media access delay | 0.017404 | 0.018322 | -5.01 % | 12.03 % | 12.86 % | 15.39 % | 0.2 | -1.30 |

No difference reaches two standard errors. The two contending stations and the access point read
low on ours in five of their six numbers (z -1.30 to -1.85), and so do the four globals (z about
-1.25 each, but those four are one effect: the global delays are dominated by the same contending
traffic, and load and throughput move together). That is a pattern worth watching across a second
capture, not a finding: at twenty runs a side it is inside the rule, and the rule is not changed to
make it one. The scenario's own point is reproduced: a contending station waits 0.045 s end to end
on ours where a polled one waits 0.010 to 0.034 s.

### 5.1 Under the name key (2026-12-31)

Since 2026-12-31 a module's random stream is keyed by its name and not by its object id
(`sim/docs/rng.md`), so the declared twenty seeds are another draw on our side and every figure
of ours above moved. The table above stays as the draw the bands were derived with; the bands
were not re-derived. Our twenty runs again, GCC 15.2 Release built at `8ec794b9`, the gate's
own comparison (`ctest -j4 -L "long|agreement"`, one run):

| statistic | ours | ref | diff | verdict |
|---|---|---|---|---|
| global load | 3.291e+05 | 3.3136e+05 | -0.68 % | pass |
| global throughput | 3.2911e+05 | 3.3134e+05 | -0.67 % | pass |
| global delay | 0.025347 | 0.026188 | -3.21 % | pass |
| global media access delay | 0.012333 | 0.012765 | -3.38 % | pass |
| `PCF_wkstn 1` delay | 0.013248 | 0.013393 | -1.08 % | pass |
| `PCF_wkstn 1` media access delay | 0.0038071 | 0.0038198 | -0.33 % | pass |
| `PCF_wkstn 2` delay | 0.01024 | 0.010315 | -0.73 % | pass |
| `PCF_wkstn 2` media access delay | 0.0036348 | 0.0036796 | -1.22 % | pass |
| `DCF_wkstn 3` delay | 0.046659 | 0.049989 | -6.66 % | pass |
| `DCF_wkstn 3` media access delay | 0.012855 | 0.012589 | +2.11 % | pass |
| `DCF_wkstn 4` delay | 0.047183 | 0.048569 | -2.85 % | pass |
| `DCF_wkstn 4` media access delay | 0.012602 | 0.013293 | -5.20 % | pass |
| `PCF_wkstn 5` delay | 0.015929 | 0.01628 | -2.16 % | pass |
| `PCF_wkstn 5` media access delay | 0.0036748 | 0.0036934 | -0.50 % | pass |
| `PCF_wkstn 6` delay | 0.01242 | 0.012608 | -1.50 % | pass |
| `PCF_wkstn 6` media access delay | 0.0038405 | 0.0039718 | -3.30 % | inconclusive |
| `PCF_wkstn 7` delay | 0.02375 | 0.02415 | -1.66 % | pass |
| `PCF_wkstn 7` media access delay | 0.0048884 | 0.0048581 | +0.62 % | pass |
| `PCF_wkstn 8` delay | 0.033406 | 0.034382 | -2.84 % | pass |
| `PCF_wkstn 8` media access delay | 0.0061985 | 0.0062908 | -1.47 % | pass |
| `AP` media access delay | 0.01758 | 0.018322 | -4.05 % | pass |

`summary: 20 pass, 0 fail, 1 inconclusive`. Whether that is the key or the draw was measured
before it was accepted, by re-drawing both keys: the name key with a salt mixed into the hash
(16 salts) and the old object-id key at `cae27278` with a salt mixed into the stream id (17),
twenty seeds each, GCC 15.2 Release. Old key: 13 runs read 21 pass, 2 read 20 and 2 read 19.
Name key: 14 read 21 and 2 read 20. No fail and no error in the 33. In 32 of them (16 a key)
no statistic of the 21 differs between the two keys by two standard errors (largest Welch t
1.77). The eight inconclusives are all media access delays: `PCF_wkstn 6` four times,
`PCF_wkstn 2` twice, `PCF_wkstn 8` and `DCF_wkstn 3` once each. Six runs of the 33 fell below
21 pass. So main's 21 was one favourable draw and this 20 is another draw, not a change.

What the 32 runs show besides is that ours reads LOW under both keys: the global load 0.56 %
(old key) and 0.57 % (name key) under the reference's on average and under it in 32 of 32,
the global delay 3.45 and 3.20 % under, the access point's media access delay 4.56 and 4.28 %.
That is no longer "a pattern worth watching": it is finding K212 of
`sim/docs/reference-findings.md`, opened that day with its cause unknown and closed on
2027-01-01 on a second capture of the reference (section 5.2): the lean was that capture's draw.

### 5.2 A second reference capture, and the draw order (2027-01-01)

Finding K212 asked whether the low lean above is ours. Two things were measured.

**The draw order.** `bursty_source` drew each packet's size before the next interarrival; the
reference's draws the interarrival first (`bursty_source.pr.c:392-400`), from the same stream.
It is fixed, red first (`netlab_apps_tests`, "bursty_source draws the interarrival before the
packet size, as the reference does (K212)"), and it moves every figure of ours above by one more
re-pairing of the draws. The twenty seeds once, GCC 15.2 Release at `de103cb1`, the gate's own
comparison: `summary: 21 pass, 0 fail, 0 inconclusive`. Under 16 salts of the name key, with the
fix and without it, paired: global load -0.50 ± 0.15 % against -0.62 ± 0.17 % of the reference,
16 of 16 low both times, paired difference +0.12 ± 0.30 % (t 1.59); no statistic of the 21 moves
by a paired t of 2. With the fix 14 salts read 21 pass, one 20 and one 19. The order was not the
cause.

**The declared load, and a second capture.** Every node's source is `bursty_source` at 50 packets
a second with `Packet Size` `exponential (92)` floored to whole bytes, so the declared offered
load is 9 x 50 x 8 x 91.501 = 329 403 bit/s (91.501 = E[floor X]). Ours offers about 329 700. The
capture of section 3 offers 331 357, because its packets average 91.863 bytes, 3.6 of its
standard errors above 91.501 while its packet rate is the declared one. To tell a draw from
something systematic the scenario was captured again on twenty fresh seeds (e's digits in fours:
7182 8182 8459 452 3536 287 4713 5266 2497 7572 4709 3699 9595 7496 6967 6277 2407 6630 3535
4759), by the method of section 3 on private copies (`NLVC7`, the nine nodes on `NLWDsta`), one
visit on 2027-01-01: every run ended by itself (5.30 to 5.34 million events), the installation's
listing did not change, op_models and its directories came back to the base listing exactly, and
op_admin's `tmp` lost two files the reference's own tools removed during generation
(`bind_err_1940`, `bind_err_2736`). The script is
`sim/tools/opnet/probes/wlan-pcf-vs-dcf/cap7.sh`; the series, listings and a reference file derived
from them by `netlab-validate parse-export --case wlan-pcf-vs-dcf` (`opnet7.ref`) are outside this
repository (`~/netlab-oracles/opnet/ema/refroot/validation-candidates/cap7-2027-01-01/`).

That capture's packets average 91.525 bytes (+0.03 %, 0.19 standard errors, 10 of 20 runs above),
no node's mean stands out (none beyond 1.2 standard errors), and the sources' bits equal the MAC's
load exactly (330 161 264 bits in 450 915 packets). Ours against both captures, the 16 salts with
the fix:

| statistic | against section 3 | against the second capture |
|---|---|---|
| global load | -0.50 % | -0.14 % |
| global delay | -3.01 % | -1.16 % |
| global media access delay | -3.21 % | -1.23 % |
| `AP` media access delay | -4.04 % | -1.13 % |
| `DCF_wkstn 3` delay | -5.82 % | -1.71 % |
| `DCF_wkstn 4` media access delay | -2.06 % | -3.92 % |
| `PCF_wkstn 8` delay | -3.79 % | -3.55 % |

So the lean was the first capture's draw, and K212 is closed on it. The gate stays on section 3's
capture and the declared twenty seeds: the second capture was taken because of the lean, and
folding it into the gate afterwards would be choosing data after seeing it. It is kept as a
replication. A case that wants a forty-run reference declares that before it measures.

## 6. The gate

A long gate, of one test per seed and one comparison:

- `netlab_validate_suite_long_wlan_pcf_vs_dcf_seed_<seed>`, twenty of them, each running
  `netlab-validate run-seed wlan-pcf-vs-dcf --seed <seed>` and keeping what that seed measured, at 17
  significant digits, in the build tree;
- `netlab_validate_suite_long_wlan_pcf_vs_dcf`, which runs `netlab-validate run wlan-pcf-vs-dcf
  --measured-from` over those files, runs no simulation, and requires the twenty through a ctest
  fixture.

All 21 carry the label `long`, and their names contain `validate_suite`, so the quick-run exclusion
`-E "collisions|validate_suite"` leaves them out. They are run before merging anything that touches
wlan or refport (`CLAUDE.md`, Building). Until 2026-12-30 they ran the same ASan and UBSan binary as
every other test. Since then they run from a Release tree with the other long gates
(`ctest -L "long|agreement"`), because a Release build was measured to keep every number of every
validate case bit for bit (`sim/docs/validation.md`, section 7.3). That day, on `c65d0da1`, each seed
took 3.5-6.2 s in Release against 257-330 s in Debug. The figures that follow are Debug.
MEASURED 2026-12-30, GCC 15.2 Debug with ASan and UBSan built at `7bfac881`,
`ctest -j4 -L long` with the machine shared (load 14 to 27): 21 of 21 passed in 1 248 s of wall
time, each seed between 220 and 286 s and the comparison 0.17 s. That run had no `opnet.ref` yet
and read "21 without reference". MEASURED again 2026-12-30 on the merge with main, `a24c47ae` (GCC
15.2 Debug with ASan and UBSan), against the `opnet.ref` of section 3, `ctest -j4 -L long` at load 7 to
12: 21 of 21 passed in 1 528 s of wall time, each seed between 261 and 329 s, and the comparison
read "21 pass, 0 fail, 0 inconclusive, 0 without reference, 0 error". Our twenty runs gave the
numbers of section 5 to the digits shown there.

**What the comparison must read, since 2026-12-31.** Until then
`netlab_validate_suite_long_wlan_pcf_vs_dcf` demanded exactly 21 pass. It now demands no fail,
no error and at most 2 inconclusive, which is what the 33 runs of section 5.1 gave: 27 read 21
pass, 4 read 20 and 2 read 19 (old key 13, 2 and 2 of 17; name key 14, 2 and 0 of 16), every
inconclusive a media access delay. A fail, an error or a third inconclusive fails the gate.

Two shorter tests stay in the normal suite: `netlab_wlan_pcf_smoke` (two seconds of seed 1415, every
MAC delivering) and `netlab_wlan_pcf_determinism` (the same two seconds at 1, 2 and 4 threads, the
same event count and the same samples bit for bit in every series the case compares).

## 7. What is left

Nothing for the case itself. W35's stage is in every refmac pipeline and W35 is closed
(2026-12-30). The DCF-low pattern of section 5 was a note to recheck against a second capture;
on 2026-12-31 it became finding K212, measured under 32 re-draws (section 5.1), and on
2027-01-01 the second capture was taken and closed it (section 5.2): the capture the gate
compares against drew packets 0.40 % larger than the scenario declares, and a fresh one did not.
