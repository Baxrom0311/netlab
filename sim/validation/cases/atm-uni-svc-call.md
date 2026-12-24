# Case notes: `atm-uni-svc-call`

Status: **reference-less; the capture is blocked (section 4.5).** `sim/modules/validate/src/case_atm_svc_call.cpp` defines the case, its
seeds and its bands; `sim/validation/reference/atm-uni-svc-call/analytic.ref` holds the seven
numbers with a closed form. The other nine wait for the reference simulator's capture. Section 4
is the plan for that capture. It has **not** been submitted: the VM is shared, and the coordinator
sequences the batches.

Every figure below says where it comes from. "Ours" means `netlab-validate run atm-uni-svc-call`
on `a402cccd`, GCC 15.2.0 Debug with ASan and UBSan, on this machine, 2026-12-24.

## 1. What the case is

There are three devices, each built from its document in the device library, and every module
runs the reference's own process model compiled in `sim/modules/refport`:

- an `atm_uni_src_adv` (`src`);
- an `atm4_crossconn_adv` (`sw`);
- an `atm_uni_dest_adv` (`dst`).

They are joined by two duplex links of 155.52 Mbit/s with a 1 us propagation delay
(`src.pt_0/pr_0` to `sw.pt_0/pr_0`, and `sw.pt_1/pr_1` to `dst.pt_0/pr_0`).

The source's one application asks for a UBR switched call at 100 ms. The call is signalled through
the switch: UNI SETUP and CONNECT, over SSCOP and AAL5. Once the call is up, the generator sends
one 125-byte packet every 10 ms. Each packet is an AAL5 PDU of three cells.

Nothing in the scenario is random. The one draw is the call control's uniform choice among its AAL
clients, `ams_atm_call_control.pr.c:615`, and there is only one client, so it always answers 0.
The four seeds (1415, 9265, 3589, 7932) therefore show that the run reproduces. They estimate
nothing.

The window is [0.005, 10.005) s. It holds the call and exactly 990 packets, and each edge is
4.96 ms from the nearest packet.

## 2. The sixteen numbers

| owner | statistic | reduction | closed form | ours |
|---|---|---|---|---|
| `src.ATM_call_control` | `ATM.Call Setup Time (sec)` | mean | none | 4.3705473000005268e-05 s |
| `src.ATM_call_control` | `ATM.Call Blocking Ratio (%)` | mean | 0 | 0 |
| `dst.traf_sink` | `ATM.Throughput (pkts)` | first-time | none | 0.11007117470899999 s |
| `src.traf_src` | `ATM.Load (bits)` | sum-per-time | 99000 | 99000 |
| `dst.traf_sink` | `ATM.Throughput (pkts)` | count | 990 | 990 |
| `dst.traf_sink` | `ATM.Throughput (bits)` | sum-per-time | 99000 | 99000 |
| `dst.ATM_layer` | `ATM.UBR Cell Delay (sec)` | count | 2970 | 2970 |
| `src.ATM_layer` | `ATM VC.Load (cells) [0]` | sum-per-time | 297 | 297 |
| `dst.ATM_layer` | `ATM VC.Throughput (cells) [0]` | sum-per-time | 297 | 297 |
| `dst.ATM_layer` | `ATM VC.Throughput (bits) [0]` | sum-per-time | none | 239976 |
| `dst.AAL` | `ATM.AAL5 Delay (sec)` | mean / min / max | none | 2.6634579835347542e-05 / 2.5298741999080221e-05 / 2.7973639000755668e-05 s |
| `dst.ATM_layer` | `ATM.UBR Cell Delay (sec)` | mean / min / max | none | 2.1179904938049078e-05 / 1.4392391999962229e-05 / 2.7970639000507447e-05 s |

The bands are declared in the case, before any capture, as section 8 step 5 of
`sim/docs/validation.md` requires:

- a count must agree to within 0.5;
- a sum over the window must agree to a relative 1e-12;
- the blocking ratio must agree to 1e-12 absolute;
- a time or a delay must agree to within 100 ps absolute (`tick`).

The `tick` band comes from the kernels. Every delay in our kernel is a whole picosecond, while the
reference's is a double. The call's signalling and a packet's three cells are a few dozen such
delays, so each number in the chain can differ by up to a picosecond per delay. The capture says
whether that bound holds.

The delays are not one value. They form a sawtooth: 10 ms is 3667.9245 cell times of 424 bits at
155.52 Mbit/s, so the source's start wait rises by 0.2058 us from one packet to the next and falls
back by one cell time every 13 to 14 packets. A min, a mean and a max of that sawtooth are three
independent checks of the cell timing.

`ATM VC.*` became observable with finding K122. Before it, the per-VC statistics were never
written on our side (`sim/docs/reference-findings.md`).

## 3. What our run does at this operating point

These are measurements, seed 1415, 52905 events:

- **The call.** It completes 43.705 us after its 100 ms start. The cross-connect never queues a data
  cell: its switch statistics stop at 2.05 s, and `src.ATM_switch [1]` (the source's data queue) is
  the only switch statistic that carries the data VC.
- **The VC's bits.** `ATM VC.Throughput (bits) [0]` counts 808 bits a cell. That is the 40-bit
  header, plus the 384-bit segment the layer puts in `payload` (`ams_atm_layer_v3.pr.c:1417`), plus
  the 384-bit `payload_bits` that the format declares set. A 53-byte cell is 424 bits. Which size
  the reference's kernel charges is what this number settles, so it carries no closed form.
- **Determinism.** `netlab_validate_tests "[atm][determinism]"` runs the case over seeds {1415,
  9265, 3589} and configurations {1p/1t, 1p/2t, 2p/4t, 4p/8t}. That is four effective
  configurations, because the ATM models need one partition (K50). All numbers were identical
  (3m11s). The test was shown failing once with a thread-dependent perturbation of the link delay.

## 4. The reference side: the batch plan (NOT submitted)

`sim/tools/opnet/probes/atm-uni-svc-call/nlac_capture.sh` implements every step below. It follows
the standard method of `~/netlab-oracles/opnet/ema/README.md`: private `NL*` copies (rules 1-9),
the dry run and own stop for a process we write (rules 10 and 11), the in-batch deadline (rule 12,
the `bound.sh` recipe), the clean that diffs the listings against the baselines (rule 13), and the
poller check (rule 14).

The script and both generators syntax-check against stub headers. A dry run with submission
stubbed out writes the batch files; the clean was dry-run against made-up listings, once with a
name that lacks the prefix, which it refused.

### 4.1 The closure

The closure starts from the nine node-level process models of the three node models. It follows
`child processes`, `op_pro_create` strings and `ext fileset`, and checks each name against the
installation's `dev32` objects. The result is in `/home/user/.cache/atmcall-closure.txt`.

**27 process models have no object:**

- `ams_aal1_conn_v3`, `ams_aal2_conn_v3`, `ams_aal34_conn_v3`, `ams_aal5_conn_v3`, `ams_aal_disp_v3`, `ams_aal_sscop`;
- `ams_atm_call_control`, `ams_atm_call_dst_v3`, `ams_atm_call_net_v3`, `ams_atm_call_src_v3`;
- `ams_atm_dr_v3`, `ams_atm_layer_v3`, `ams_atm_rte`, `ams_atm_signaling`, `ams_atm_sw_v3`, `ams_atm_trans_v3`;
- `ams_basetraf`, `ams_traf_gen_v3`, `ams_traf_sink_v3`, `atm_spvx_conf`;
- the seven `pnni_*` process models.

**15 external files have no object:**

- `ams_arp_sup_v2`, `ams_atm_address_support`, `ams_atm_ima_support`, `ams_atm_rte_support`, `ams_sscop_support`;
- `ipv6_dest_cache`, `oms_atm_pvc_notif_log_support`;
- eight `pnni_*` support files.

**Four process models with objects are used as installed:** `oms_basetraf_src`, `ip_rte_slot`,
`ipv6_nd` and `sink`. None of them names a closure file. No external file creates a closure process
by name. Every `op_pro_create` in the closure has its literal on the same line.

Each copy must make a known number of renames. That number is counted from the `.pr.m` and the
`.pr.c`, and `NLACmk` writes nothing when the count differs. The counts total 89 across the 27
copies, and each node copy makes 7.

### 4.2 Does renaming change behaviour? Checked: not at this operating point

Some code reads a module's own `"process model"` attribute. Each such reader was checked (copy line
numbers of `sim/modules/refport/ref/src`):

- **`ams_atm_api.ex.c:176-195`** is installed and compiled. It compares the name with
  `AMSC_MOD_NAME_CALL_CONTROL` (`ams_interfaces_v2.h:146`, `"ams_atm_call_control"`). Inside a
  renamed call-control module, a connection handle would look up its call control among the
  neighbours instead of taking `op_id_self`.
  - The only handles created inside that module are `ams_atm_call_control.pr.c:827`, `:1270` and
    `:3029`. All three are on the PVC/SPVX paths, which run only on an ICI from `atm_spvx_conf`
    or a PVC configuration node.
  - `atm_spvx_conf` is created only when the network holds demand objects (`:1404-1410`). NLAC1
    holds none, and no PVC configuration node.
  - The SVC's handles are created by `ams_traf_gen_v3` (`:1050`), `ams_atm_signaling` (`:1428`) and
    `ams_atm_call_dst_v3` (`:649`). `ams_atm_call_dst_v3` is a child of `ams_atm_signaling` (`:1127`),
    so it runs in the signalling module. All three take the neighbour branch under either name.
- **`atm_spvx_conf.pr.c:3030`** makes the same comparison and is never created here.
- **`ams_atm_gw.ex.c:400`, `:455`, `:510`, `:597`** read the name and never use it. The decision is
  made by the registry's `protocol` attribute.
- **`oms_basetraf.ex.c:151`** compares with `tpal_v3`, which is unequal under either name.
- **Six models register their own name** with `oms_pr_process_register`. The only discovery by
  process name looks for `oms_atm_spvx_conf` (`ams_atm_call_control.pr.c:1422`,
  `ams_atm_global_support.ex.c:366`).

**One consequence did need a change: two buffers.** `op_ima_obj_attr_get` copies the name with no
length:

- `ams_traf_gen_v3.pr.c:209` declares `char proc_model_name[15]`. The installed name fills it, with
  its NUL in the padding.
- `ams_atm_signaling.pr.c:135` declares `char proc_model_name[20]`.

`NLAC` plus the full name would run 4 bytes into `own_process_record_handle` and 2 bytes into
`pid_string`. Those two copies are named `NLACtrafgen` and `NLACatmsig` instead. Every other
reader's buffer is 64 or 128 bytes.

### 4.3 Why the K121 probe goes first

`ams_aal_disp_v3.pr.c:919-924` reads `sscop prohandle` from each data VC's `ams_aal_handle`. It ends
the run if the get fails, and nothing ever sets that attribute on a data VC (K121). Our kernel
answers nil. If the reference's kernel answers failure instead, the reference cannot run this
scenario as built, and the ATM capture would be wasted. The probe costs two one-second runs.

The probe is `sim/tools/opnet/probes/k121-ici-struct/NLAKmk.em.c`, two networks (`NLAK0`, `NLAK1`):

- **`s`:**
  - S1 is K121's question: an unset `sscop prohandle`.
  - S2 is a control: `aal prohandle` set and read back.
  - S3 is a control: `sscop connection exists`, whose default is 0.
- **`i`:**
  - I2 is K2's question: an unset `payload type` of `atm_conn_ici`, whose default is empty.
  - I1 is a control: `primitive`, whose default is -1.

Ours is pinned by `netlab_refport_tests "[k121],[k2]"`, which runs the same text compiled against
our kernel (rule 10):

- `S1: rc=-1 untouched=0 nil=1`
- `S2: rc_set=-1 rc_get=-1 same=1`
- `S3: rc=-1 value=0`
- `I1: rc=-1 value=-1`
- `I2: rc=0 untouched=1 value=-7`

`OPC_COMPCODE_SUCCESS` is -1 in both kernels. The process schedules nothing, so rule 11 has nothing
to bound. Its node, network and state machine are the K6 probe's, which ran in the VM on 2026-12-23.

### 4.4 The submissions, in order

| # | command | submissions | timeout | what it must show |
|---|---|---|---|---|
| 1 | `nlac_capture.sh check` | 2 | 30 s, 1800 s | `NL_POLLER_OK`; 0 `op_runsim.exe` running |
| 2 | `nlac_capture.sh base b0` | 1 | 1800 s | the baselines: `mod_b0`, `moddirs_b0`, `admin_b0`, `inst_b0`, `tree_b0` |
| 3 | `nlac_capture.sh k121` | 1 | 1200 s | op_mkema clean; each run ENDED by itself; the S and I lines (section 4.3) |
| 4 | **stop if S1 reads `rc=0`**: report, do not go on | | | |
| 5 | `nlac_capture.sh gen` | 1 | 3600 s | `IDENTICAL: 15 of 15`, `NLACmk DONE: 33 of 33` |
| 6 | `nlac_capture.sh try 1415` | 1 | 1500 s | ENDED by itself; INSTALLATION UNCHANGED; the vector header |
| 7 | the gate, on the host (below) | 0 | | |
| 8 | `nlac_capture.sh seeds 1415 9265 3589 7932` | 1 | 5400 s | four runs ENDED; 40 series files; INSTALLATION UNCHANGED |
| 9 | `nlac_capture.sh stage 1415 9265 3589 7932` | 0 | | four staging files, no MISSING line |
| 10 | `nlac_capture.sh clean b0 c1` | 3 | 1800 s each | nothing refused; `mod`, `admin`, `moddirs`: 0 differing; `inst`: 0 differing lines |

That is ten submissions in all. Each run has a 900 s deadline (`NLAC_DEADLINE`). The reference's
speed on this network is not known. `try` is the measurement, and it sets the deadline for `seeds`.

**The gate at step 7 has three parts:**

1. **The application's parameters were applied.** The setup time's first write must be near 0.1 s.
   The installed node model assigns the source's `ATM Application Parameters` the symbol
   `Persistent` (`~/netlab-oracles/opnet/ema/nodes/atm_uni_src_adv.em.c`, obj[82], the EMA dump of the installed node model). If NLAC1's compound were not applied, the
   call would follow that symbol rather than start at 0.1 s.
2. **The names.** The header shows what the reference names each dimensioned `ATM VC` vector. The
   three `...` patterns in the case are UNVERIFIED until then. A pattern that matches nothing is a
   named error in `parse-export`, not silent data loss.
3. **The size.** Each series must be the size ours is, about 2970 rows. If one is not, stop and
   look before running four seeds.

**No ATM simulation attribute goes on the command line.** Each is read through
`ams_atm_sim_attr_cache.ex.c`, which falls back to a compiled-in default when the attribute does
not exist, and our run takes the same default.

### 4.5 What the batch of 2026-12-24 found: the capture is blocked by seven protected models

The coordinator gave the VM over and the batch ran from step 1 to step 6, then stopped. Evidence
is in `~/netlab-oracles/opnet/ema/refroot/atm-uni-svc-call/`: the output of each submission
(`vm-*.txt`), every listing, `clean_c1.bat`.

1. **Poller and baselines.** The poller answered. No `op_runsim` was running. The baselines are
   868 files in `op_models`, 29 directories, 1359 names under `op_admin` and 13 101 installation
   listing lines; `op_admin` holds one name fewer than before because `so_syms.2948` vanished
   before this batch. `dir /b NLAC* NLAK*` also listed `NLENCm6.nt.m`, a match on its 8.3 short
   name, which is why the clean deletes from listing diffs and never by wildcard.
2. **The K121/K2 probe** ran in about 5 s a network, each run ended by itself.
   - S1 reads `rc=-1 untouched=0 nil=1`, SUCCESS and nil, the same as ours. **K121 is
     verified.**
   - I2 reads `rc=-1 untouched=0 value=0`, SUCCESS and zero. Ours fails the get. **K2 is reopened**:
     the rule it introduced is wrong for this integer attribute.
   - The controls (S2, S3, I1) agree with ours.
3. **gen** copied the 15 external files byte for byte (`IDENTICAL 15 of 15`) and wrote 26 of its
   33 outputs, each with the expected rename count. **The seven `pnni_*` process models cannot be
   read**: "This model is a protected model, and it cannot be read" (`Ema_Model_Read`). The
   installation has no object of any kind for them.
4. **The try run** (seed 1415) aborted at T = 0 in `sim_load_repos_load`: "Unable to read process
   model: NLACpnni_node_mgr", the same for `NLACpnni_rte`, then "Unable to construct lists of
   constituent models". The kernel resolves every declared child process before the run starts,
   whether or not any is ever created. The two are `ams_atm_rte`'s children. They are created only
   in its `Exp_PNNI` and `FM_PNNI` states, and the routing protocol's fallback is distance vector
   (`AMSC_DYN_RTE_PTOTOCOL_DEFAULT`, `ams_atm_sim_attr_cache.ex.c:26`), so this run would never
   create them. The installation listing was identical before and after.
5. **The clean** deleted 91 names by exact name. One of them had no prefix:
   `1048_12-25-2026_01.58.01.ot`, 315 bytes, written at 17:58 by the aborted run (pid 1048). It
   was checked by size and time and named in `NLAC_ALSO`. The `op_models` listing, its directory
   listing and the `op_admin` listing then equal the baselines, and the installation listing is
   unchanged.

**What would unblock it.** None of these is in the standard method, so the choice is not made
here:

- **Drop the two declared children from `NLACams_atm_rte`'s child list only.** The copy would
  keep its `op_pro_create ("NLACpnni_...")` strings, and a run that took a PNNI state would fail
  there by name. This changes a copy beyond its names, which rule 2 does not provide for.
- **Run the reference's own `ams_atm_rte` closure in place.** The kernel would compile the
  protected PNNI models where it finds them, which is a write to the installation and is
  refused.
- **Choose a scenario without `ams_atm_rte`.** Every one of the three node models carries it
  (section 1), so this means different devices.

### 4.6 After the capture

    netlab-validate parse-export --case atm-uni-svc-call \
        --out sim/validation/reference/atm-uni-svc-call/opnet.ref <staging>/seed-*.txt
    netlab-validate run atm-uni-svc-call

Then the case changes state, its ctest gate demands the line the comparison gives, and K121 and K2
are closed or reopened with the probe's lines as evidence.

## 5. What the case does not test

- **A loaded VC.** Nothing queues at the switch, and no cell is lost.
- **Any QoS class but UBR.**
- **A PVC or SPVC.** Section 4.2 is the reason this matters for the capture: those paths are where
  the call-control name is compared.
- **Call release.** The call stays up to the end.
- **PNNI or a second switch.**
- **More than one partition** (K50).
- **The switch's own statistics.** The cross-connect never queues a data cell, so they say nothing
  about the data VC here, and none is compared.

## 6. Reproducing it

    # our side
    netlab-validate run atm-uni-svc-call
    ctest --test-dir build -R netlab_validate_case_atm_uni_svc_call

    # the reference side: section 4.4, in order, when the coordinator has scheduled it
    cd sim/tools/opnet/probes/atm-uni-svc-call && ./nlac_capture.sh check
