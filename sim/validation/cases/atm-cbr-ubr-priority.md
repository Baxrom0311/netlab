# Case notes: `atm-cbr-ubr-priority`

Status: **captured; 22 pass of 22 (2026-12-25).** `sim/modules/validate/src/case_atm_cbr_ubr.cpp`
defines the case, its parameters, seeds, window, statistics and bands. They were committed before
any capture of the reference (`0544a52a`), and the capture changed none of them.
`sim/validation/reference/atm-cbr-ubr-priority/analytic.ref` holds the eight numbers with a closed
form, and `opnet.ref` holds all twenty-two as the reference's kernel gave them (section 4.1). Every
number is within its band. The setup times agree within 0.45 ps. The delays are 9 to 21 ps later
on our side, and section 4.2 traces that to our picosecond grid.

Every figure below says where it comes from. "Ours" means `netlab-validate run atm-cbr-ubr-priority`
or `run-stats`, GCC 15.2.0 Debug with ASan and UBSan, on this machine, on branch
`sim/validate-atm-cbr-ubr` (2026-12-25).

## 1. What the case is

There are four devices, each built from its document in the device library. Every module runs the
reference's own process model, compiled in `sim/modules/refport`:

- two `atm_uni_src_adv`, `ubr` and `cbr`;
- an `atm4_crossconn_adv`, `sw`;
- an `atm_uni_dest_adv`, `dst`.

`ubr` reaches switch port 0 and `cbr` port 2, each on a 155.52 Mbit/s duplex link. `dst` hangs off
port 1 on a 77.76 Mbit/s link. Every link has a 1 us propagation delay. The switch's output port 1
is therefore where the two sources' cells meet, and it drains at half the rate they arrive at.

- `ubr` asks for a UBR call at 100 ms. Once the call is up, it sends a 9180-byte packet every 10 ms.
  With the 8-byte AAL5 trailer that is 9188 bytes, 192 cells.
- `cbr` asks for a CBR call at 100.5 ms. Once the call is up, it sends a 40-byte packet every 10 ms.
  With the trailer that is 48 bytes, one cell.

The CBR call completes about 0.5 ms after the UBR call, so each CBR cell is made half a millisecond
into a UBR train. By then the switch's UBR queue at port 1 holds about 90 cells.

Every attribute but those named in the case is the reference's default: the generator's `.pr.m`
defaults for both applications, and the layer's default queue configuration. `Transmission Size` is
1000 MB, so neither application stops. Its default, 1 MB, would stop the UBR application after
14 packets.

Nothing in the scenario is random. Seeds 1415 and 9265 gave byte-identical statistics and the same
279 282 events, so the four seeds prove reproducibility and estimate nothing.

The switch carries its node model's four `Per-Port Configuration` rows (finding K125, section 3).

## 2. Why CBR and not rt-VBR: the two-level pool

The case exists to put the reference's queue manager's priority path under a capture. Which
service category reaches that path depends on the queue configuration. The run uses the default
configuration, so the choice was read off that default and off the code that builds the queues.

- **The default makes CBR the low-latency queue.** In `ams_atm_layer_v3`, `ATM Parameters`
  declares `Queue Configuration` with the symbol `All Categories` as its default, and the case's
  node models assign that same symbol. This was read from `atm/ams_atm_layer_v3.pr.m` with
  `sim/tools/opnet/prm_attrs.py --full`, and from the strings of `atm/atm4_crossconn_adv.nd.m`.
  The symbol's five class-based queues have these weights:

  | class | weight |
  |---|---|
  | CBR | `Low Latency Queue`, -1 (`AMSC_LOW_LATENCY_QUEUE`, `ref/include/ams_atm_interfaces_v3.h:71`) |
  | RT_VBR | 16 |
  | NRT_VBR | 2 |
  | ABR | 2 |
  | UBR | 2 |

  Every port's `Queuing Scheme` is `Round Robin` (5, `OmsC_Qm_RR_Queuing`, `ref/include/oms_qm.h:125`).
  That holds in the per-port rows, and in the default a port without a row takes
  (`ref/src/ams_tm_support.ex.c:453`).
- **A low-latency queue under a non-priority scheme builds two levels.** Line numbers below are
  those of the copy in `sim/modules/refport`.
  - `ref/src/ams_tm_support.ex.c` counts the low-latency queue (`:559-575`).
  - For a port with no per-VC queue, it then takes the hierarchical branch (`:702-703`; the else is
    at `:746`).
  - The root pool is set to priority queuing (`:750`), with two sub-pools, and the first is served
    before the second (`:769`, `:775`).
  - The first sub-pool holds the signalling queue and the low-latency queue. It is itself
    priority-queued, signalling first (`:783`, `:800`, `:806`).
  - The second sub-pool holds every other data queue, served by the port's own scheme, here round
    robin (`:818`).
- **So CBR is strictly ahead of UBR, and rt-VBR is not.** At the default, a CBR cell waits only for
  signalling and for the cell in service. rt-VBR shares the round-robin sub-pool with nrt-VBR, ABR
  and UBR. Its weight of 16 is read only when a port's scheme is `Priority Queuing`
  (`ams_qm_prio_array_create` and `ams_qm_pq_priority_mapping_obtain`,
  `ref/src/ams_qm_support.ex.c:203-284`), and the default never sets that. A CBR-against-UBR case
  therefore exercises the priority path with every attribute at the reference's default. An rt-VBR
  case would exercise round robin, unless the case changed a port's scheme.
- **What the numbers can and cannot separate.**
  - They separate class-based queueing from one shared queue. A CBR cell that met the ~90-cell UBR
    backlog in a single FIFO would wait about 90 cell times, 490 us. Here it waits at most the cell
    in service (section 3).
  - They do not, by themselves, separate strict priority from a round robin between two queues. With
    only one other non-empty queue, both serve the CBR cell within about one cell time.
  - What the capture compares is the reference's timing of every cell on this path, to its 100 ps
    band. A third active class would separate the two policies. It is not in this case.

## 3. What our run does at this operating point

These are measurements, seed 1415, 279 282 events in the 1.005 s run, the same for all four seeds.

**Since finding K192 (2026-12-31) the run executes 279 281 events**, and every number below is
unchanged. The device documents now list a node's modules in the node model's object order, so the
switch's `ATM_trans` misses one invocation: `atm4_crossconn_adv` lists `ATM_switch` and
`ATM_trans` first, and the switch has set `vp_state_configured` before the translator's neighbour
notification would run it again (`ams_atm_trans_v3.pr.c:1251-1259`). MEASURED 2026-12-31, GCC 15.2
Debug ASan/UBSan, seed 1415: the same build run with this case's document in name order and in
object order. The switch's `ATM_trans` root is invoked 17 388 and 17 387 times, every other
module's as often in both, and every statistic `netlab-validate run-stats` prints is identical.
atm-uni-svc-call, on the same switch device, likewise executes 52 904 events where it executed
52 905, with every statistic identical.

- **The calls.**
  - The UBR call completes 41.236337 us after its start. That is atm-uni-svc-call's call on the
    same ports, which takes 27.60465 us there; here the trunk is 77.76 Mbit/s.
  - The CBR call completes 37.429753 us after its 100.5 ms start, at 100.537429753 ms.
  - Both blocking ratios are 0.
- **Where the cells queue.** These figures are from the switch's own statistics, which the case does
  not compare, in `run-stats`'s run directory.
  - `ubr.ATM_switch [1]`: the UBR source's own data queue reaches 191 cells. All 192 cells of a
    packet are made at once, and leave at 155.52 Mbit/s.
  - `sw.ATM_switch [3]`, port 1's UBR queue: it reaches 98 cells (mean 48.3) and 531 us of
    queueing.
  - `sw.ATM_switch [4]`, port 1's CBR queue: no CBR cell waits more than 4.45 us. One 424-bit cell
    time at 77.76 Mbit/s is 5.45 us.
- **The delays.**

  | | count | mean | min | max |
  |---|---|---|---|---|
  | CBR cell, dst | 90 | 14.561583 us | 11.923266 us | 17.273060 us |
  | UBR cell, dst | 17280 | 538.06487 us | 11.923257 us | 1063.9957 us |
  | CBR packet, `cbr.traf_src` | 90 | 14.572583 us | 11.934266 us | 17.284060 us |
  | UBR packet, `ubr.traf_src` | 90 | 1061.4862 us | 1058.8479 us | 1064.1977 us |

  A CBR run with no UBR train to meet (the CBR call at 0.2 s, 0.3 s run) gave 11.92 to 17.17 us. The
  UBR backlog adds at most the cell in service.
- **Delay Variance is not a shared static.** Both generators' `ATM.Delay Variance (secs) -->` agree
  to 4.6e-22. The suspicion was a shared store, and it is false.
  - Each generator keeps its own `delay_stat_data_ptr` as a state variable
    (`ref/src/ams_traf_gen_v3.pr.c:196`, `:1133-1134`) and sends it in field 2 of every packet
    (`:1179`, `:1241`).
  - The sink adds to the store the packet names (`ref/src/ams_traf_sink_v3.pr.c:240-258`).
  - `ref/src/oms_stat_support.ex.c` keeps no state of its own.
  - Measured: each source's series is bit for bit the running variance of its own delay samples.
    The two variances agree because the UBR delay series is the CBR one plus 1.0469135910 ms,
    packet for packet, constant to 2.2e-16 s.
  - The statistic is left out of the declared set because it adds nothing the delay series does
    not hold.
- **Finding K125.** A library `atm4_crossconn_adv` has one `Per-Port Configuration` row where its
  node model has four.
  - Without the rows, ports 1-3 read their supported QoS values into uninitialised locals, and the
    CBR call was refused at port 1 ("Supported pCDV: nan").
  - With the rows, which `refport::add_atm_switch_port_rows` gives the switch, it completes.
  - Both calls at the same instant (0.1 s) were both refused without the rows. With them, both
    complete (UBR 41.236337 us, CBR 52.141687 us).
  - `sim/docs/reference-findings.md` has the evidence, the UBR half of it, and the remaining work.
- **Determinism.** `netlab_validate_tests "[atm][determinism]"` runs the first 0.305 s over seeds
  {1415, 9265, 3589} and configurations {1p/1t, 1p/2t, 2p/4t, 4p/8t}. That is four effective
  configurations, because the ATM models need one partition (K50). It was shown failing once with
  a thread-dependent perturbation of the access links' delay: the CBR setup time read
  37.429753 us at one thread and 37.431753 us at two. The pin test
  (`tests/test_case_atm_cbr_ubr.cpp`) was shown failing once with the switch's port rows taken
  out: in that build the run stopped at 0 s on the reference's "Error with the configuration of IMA
  link group!", a second effect of K125.

## 4. The reference side: the plan, and the capture

The capture uses atm-uni-svc-call's private copies and method unchanged (that case's section 4:
the NLAC closure of 20 copied and 7 renamed process models, the 15 external files, the three node
models and the link model). `sim/tools/opnet/probes/atm-uni-svc-call/nlac_capture.sh` runs it with
`NLAC_CASE=cbr`. What this case adds:

- **The network NLAC2.** `NLACmk.em.c net2` writes it: nodes `ubr`, `cbr`, `sw` and `dst`, created
  in that order; links `ubr_sw` (155.52 Mbit/s), `sw_dst` (77.76 Mbit/s) and `cbr_sw`
  (155.52 Mbit/s), each 1 us; and the applications UBR and CBR with this case's parameters. Its
  arguments, in the script, are the case's parameters as the generator spells them:
  `155520000 77760000 1e-06 "constant (0.01)" "constant (1000)" "constant (0.1)" "constant (9180)"
  "constant (0.1005)" "constant (40)"`.
- **The probe list.** `NLACmk.em.c probe2` writes it: per source, the setup time, blocking ratio,
  load and `Delay (secs) -->`; at `dst`, the sink's packets and bits, the AAL5 delay, and the CBR,
  UBR and cell delays; and the VC and switch statistics of all four nodes.
- **Twelve patterns, none annotated**, so no step waits on a header. The trial run on the first seed
  exports the CBR setup time, the UBR packet delay and the sink's packets (`TRY_IDX=(1 8 10)`).
  Then one run of 1.005 s per seed (1415, 9265, 3589, 7932), and one `op_cvov` per pattern.
- **The method's rules, unchanged.** Private `NL*` copies only. Rule 12's deadline kills
  `op_runsim.exe`, `op_runsim_dev.exe` and `op_runsim_opt.exe`, and a run refuses to start while
  any `op_runsim*` image is alive. Rule 13 cleans by exact names, rule 14 checks the poller first,
  no wildcard reaches `del`, and every `op_cvov` pattern is an exact hierarchical name.
- **The node models are the installation's own**, so the reference's `atm4_crossconn_adv` has its
  four port rows. The capture is the reference with the rows, and ours is run with them.

### 4.1 The capture (2026-12-25)

The coordinator gave the go once the declaration was committed, with nobody else on the VM. The
script ran in this order, every step from `sim/tools/opnet/probes/atm-uni-svc-call/nlac_capture.sh`
with `NLAC_CASE=cbr`:

1. `check`: the poller answered, and no `op_runsim` image was alive.
2. `base cbr0`: the baseline listings. No NLAC or NLAK name was in `op_models`.
3. `gen`: all 15 external files identical to the installation's, and 26 of 26 models written (20
   process models, 3 node models, the link, NLAC2 and its probe list). `extcheck` passed. The
   recoverable errors are atm-uni-svc-call's, in kind and in number: 28 "Invalid port assignment"
   from `Vos_Tfile_Sec_Fl_Init`, and 2 for the probe node's model before it is written.
4. `try 1415`: one bounded run, which ended by itself in about 15 s. The installation listing did
   not change. The three trial series already matched ours: the CBR setup time 37.4297530864 us,
   and the sink's first packet at 0.110553993639 s.
5. `seeds 1415 9265 3589 7932`: four bounded runs. Each ended by itself within 10 s, under the
   900 s deadline, with 314 101 events. Then 12 `op_cvov` exports per seed, 48 in all; with the 3
   trial exports, 51. The installation listing did not change.
6. `stage`: one staging file per seed, then `netlab-validate parse-export --case
   atm-cbr-ubr-priority` wrote `opnet.ref`: 22 statistics, 4 runs.
7. `clean cbr0 cbr1`: 179 names deleted, each spelled out. `op_models` and its directories match
   the baseline, and the installation has 0 differing lines. `op_admin` differs by 2 names, both
   `op_admin\tmp` files that were in the baseline and have gone since. Neither is in the clean's
   list, so OPNET removed them itself.

The run's log shows the recoverable errors of a link model with no point-to-point statistics, as
in atm-uni-svc-call. The capture's files are kept outside the tree, in
`~/netlab-oracles/opnet/ema/refroot/atm-cbr-ubr-priority/`.

Every seed gave the same numbers on the reference's kernel, as on ours. The CBR call was admitted
there with the node model's own four port rows, which is the configuration ours runs with since
K125.

### 4.2 The comparison: 22 pass, and a picosecond grid along the train

`netlab-validate run atm-cbr-ubr-priority` against the capture gives 22 pass, 0 fail.

| number | reference | ours | ours - reference |
|---|---|---|---|
| UBR setup time | 41.23633744854 us | 41.236337000011 us | -0.45 ps |
| CBR setup time | 37.4297530864 us | 37.429753000001 us | -0.09 ps |
| UBR packet delay, mean | 1061.4861540031 us | 1061.4861743111 us | +20.3 ps |
| CBR packet delay, mean | 14.5725737546 us | 14.5725833111 us | +9.6 ps |
| CBR cell delay, min / max | 11.92325638 / 17.27305084 us | 11.92326600 / 17.27306000 us | +9.6 / +9.2 ps |
| UBR cell delay, min / max | 11.92325638 / 1063.99563110 us | 11.92325700 / 1063.99565100 us | +0.6 / +19.9 ps |

The counts, loads and blocking ratios are equal.

**Where the picoseconds come from.** One 424-bit cell at 77.76 Mbit/s takes 5 452 674.897 ps. Our
kernel holds time as whole picoseconds (`SimTime`), so each such transmission takes 5 452 675 ps,
0.1029 ps more. Measured cell by cell for seed 1415, ours minus the reference's UBR cell delay grows
by 0.1034 ps per cell within every packet: about 0.1 to 1.0 ps on its first cell, and 19.9 to
20.7 ps on its 192nd. The CBR cells are 9.1 to 10.0 ps later, the same grid over the roughly 90 UBR
cells ahead of each one at the trunk port. The setup times cross a handful of cell times and agree
within half a picosecond.

This is the kernel's documented time resolution, and not a finding. It is within the case's
100 ps band. The band holds while a train's tail is fewer than about 970 cells behind its head at a
port with this cell time (100 / 0.103). A case with a longer train or a slower link would have to
widen the band or say why.

**The event counts.** The reference executed 314 101 events per run; ours executed 279 282 (279 281 since K192, section 3), a ratio
of 1.125. atm-uni-svc-call's were 58 920 and 52 905, a ratio of 1.114. The open question below now
has a second pair of counts, and still no split.

## 5. What the case does not test

- **Strict priority against round robin**, beyond one cell time (section 2).
- **rt-VBR, nrt-VBR or ABR**, and any queue configuration but the default.
- **Policing, the CAC's bandwidth bookkeeping or cell loss.** Neither call is refused, no cell is
  dropped, and the CBR call's contract is the generator's default.
- **A PVC or SPVC, call release, PNNI or a second switch**, as in atm-uni-svc-call.
- **More than one partition** (K50).
- **The switch's own statistics.** They show the mechanism directly (section 3), but their vectors
  are named by annotations that only a header capture gives, and none is compared.

**An open question, not a finding: the event counts.** atm-uni-svc-call's reference run executed
58 920 events, and ours executes 52 905. All 16 numbers agree to 0.83 ps, so the difference is in
events that move no compared statistic. Splitting the gap needs per-module event counts on both
sides. Ours has no per-module counter, and the reference's run log gives only the total. So the
gap has not been split. This case's reference runs gave a second pair: 314 101 against
279 282 (section 4.2).

## 6. Reproducing it

    # our side
    netlab-validate run atm-cbr-ubr-priority
    ctest --test-dir build -R netlab_validate_case_atm_cbr_ubr_priority
    netlab_validate_tests "[atm]"

    # the reference side (section 4.1), when the coordinator has scheduled the VM
    cd sim/tools/opnet/probes/atm-uni-svc-call
    NLAC_CASE=cbr ./nlac_capture.sh check
    NLAC_CASE=cbr ./nlac_capture.sh base cbr0
    NLAC_CASE=cbr ./nlac_capture.sh gen
    NLAC_CASE=cbr ./nlac_capture.sh try 1415
    NLAC_CASE=cbr ./nlac_capture.sh seeds 1415 9265 3589 7932
    NLAC_CASE=cbr ./nlac_capture.sh stage 1415 9265 3589 7932
    NLAC_CASE=cbr ./nlac_capture.sh clean cbr0 cbr1
    netlab-validate parse-export --case atm-cbr-ubr-priority \
        --out sim/validation/reference/atm-cbr-ubr-priority/opnet.ref <staging>/seed-*.txt
