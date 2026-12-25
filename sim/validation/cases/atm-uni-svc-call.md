# Case notes: `atm-uni-svc-call`

Status: **captured; 16 pass of 16 (2026-12-25).** `sim/modules/validate/src/case_atm_svc_call.cpp`
defines the case, its seeds and its bands. `sim/validation/reference/atm-uni-svc-call/analytic.ref`
holds the eight numbers with a closed form, and `opnet.ref` holds all sixteen as the reference's
kernel gave them (section 4.8). The capture first disagreed on every time and delay. The cause
was ours, finding K124: an ATM cell charged 808 bits instead of 424 (section 4.9). With that
fixed, every number is within its band, and every time within 0.83 ps.

Every figure below says where it comes from. "Ours" means `netlab-validate run atm-uni-svc-call`,
GCC 15.2.0 Debug with ASan and UBSan, on this machine. Figures before K124 were measured on
`a402cccd` (2026-12-24); figures after it, on this branch with K124 in (2026-12-25).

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

"Ours" here is after K124. The reference column is `opnet.ref`; all four seeds gave the same
values on both sides.

| owner | statistic | reduction | closed form | ours | reference |
|---|---|---|---|---|---|
| `src.ATM_call_control` | `ATM.Call Setup Time (sec)` | mean | none | 2.7604650000012665e-05 s | 2.7604650205749998e-05 s |
| `src.ATM_call_control` | `ATM.Call Blocking Ratio (%)` | mean | 0 | 0 | 0 |
| `dst.traf_sink` | `ATM.Throughput (pkts)` | first-time | none | 0.11004416853599999 s | 0.11004416853599999 s |
| `src.traf_src` | `ATM.Load (bits)` | sum-per-time | 99000 | 99000 | 99000 |
| `dst.traf_sink` | `ATM.Throughput (pkts)` | count | 990 | 990 | 990 |
| `dst.traf_sink` | `ATM.Throughput (bits)` | sum-per-time | 99000 | 99000 | 99000 |
| `dst.ATM_layer` | `ATM.UBR Cell Delay (sec)` | count | 2970 | 2970 | 2970 |
| `src.ATM_layer` | `ATM VC.Load (cells) [0]` | sum-per-time | 297 | 297 | 297 |
| `dst.ATM_layer` | `ATM VC.Throughput (cells) [0]` | sum-per-time | 297 | 297 | 297 |
| `dst.ATM_layer` | `ATM VC.Throughput (bits) [0]` | sum-per-time | 125928 | 125928 | 125928 |
| `dst.AAL` | `ATM.AAL5 Delay (sec)` | mean / min / max | none | 1.5988094049494412e-05 / 1.4650592999210232e-05 / 1.732549100097458e-05 s | 1.5988094360221968e-05 / 1.4650593724850001e-05 / 1.7325491221239999e-05 s |
| `dst.ATM_layer` | `ATM.UBR Cell Delay (sec)` | mean / min / max | none | 1.3259756603028714e-05 / 9.196917998721688e-06 / 1.732249100072636e-05 s | 1.325975691150635e-05 / 9.1969188282799995e-06 / 1.7322491220989999e-05 s |

The VC's bits gained a closed form on 2026-12-25: 297 cells/s x 424 bits = 125928 bit/s. That is
the cell `atm/ams_atm_cell.pk.m` declares, and the capture measured it (section 4.9). Before K124,
ours read 239976 = 297 x 808.

The bands are declared in the case, before any capture, as section 8 step 5 of
`sim/docs/validation.md` requires:

- a count must agree to within 0.5;
- a sum over the window must agree to a relative 1e-12;
- the blocking ratio must agree to 1e-12 absolute;
- a time or a delay must agree to within 100 ps absolute (`tick`).

The `tick` band comes from the kernels. Every delay in our kernel is a whole picosecond, while the
reference's is a double. The call's signalling and a packet's three cells are a few dozen such
delays, so each number in the chain can differ by up to a picosecond per delay. The capture says
whether that bound holds. It did: the largest difference is 0.83 ps (UBR cell delay, min), and the
call setup time differs by 0.21 ps.

The delays are not one value. They form a sawtooth: 10 ms is 3667.9245 cell times of 424 bits at
155.52 Mbit/s, so the source's start wait rises by 0.2058 us from one packet to the next and falls
back by one cell time every 13 to 14 packets. A min, a mean and a max of that sawtooth are three
independent checks of the cell timing.

`ATM VC.*` became observable with finding K122. Before it, the per-VC statistics were never
written on our side (`sim/docs/reference-findings.md`).

## 3. What our run does at this operating point

These are measurements, seed 1415, 52905 events:

- **The call.** It completes 27.605 us after its 100 ms start (43.705 us before K124). The cross-connect never queues a data
  cell: its switch statistics stop at 2.05 s, and `src.ATM_switch [1]` (the source's data queue) is
  the only switch statistic that carries the data VC.
- **The VC's bits.** `ATM VC.Throughput (bits) [0]` counts 424 bits a cell: the 40-bit header and
  the 384-bit `payload_bits` the format declares set. The 384-bit segment the layer puts in
  `payload` (`ams_atm_layer_v3.pr.c:1417`) charges nothing, because the format declares that field
  of size 0. Until K124 ours declared it inherited and counted 808 bits a cell.
- **Determinism.** `netlab_validate_tests "[atm][determinism]"` runs the case over seeds {1415,
  9265, 3589} and configurations {1p/1t, 1p/2t, 2p/4t, 4p/8t}. That is four effective
  configurations, because the ATM models need one partition (K50). All numbers were identical
  (3m11s). The test was shown failing once with a thread-dependent perturbation of the link delay.

## 4. The reference side: the batch plan, and the four batches that ran it

`sim/tools/opnet/probes/atm-uni-svc-call/nlac_capture.sh` implements every step below. It follows
the standard method of `~/netlab-oracles/opnet/ema/README.md`: private `NL*` copies (rules 1-9),
the dry run and own stop for a process we write (rules 10 and 11), the in-batch deadline (rule 12,
the `bound.sh` recipe), the clean that diffs the listings against the baselines (rule 13), and the
poller check (rule 14).

**Rule 12 since 2026-12-25.** `op_runsim.exe` is only a wrapper. The simulation runs in a child,
`op_runsim_dev.exe` or `op_runsim_opt.exe`, which a kill of the wrapper's image leaves running;
the figures agent found one writing 5.68 GB for ten minutes after the deadline. So each bounded
run now refuses to start, and stops the batch, while any `op_runsim*` image is alive. It polls
until no `op_runsim*` image is left. At the deadline it kills all three images with their trees
and waits up to 60 s for them to go. The four batches of sections 4.5 to 4.8 ran before this change; every run
in them ended by itself, so none was exposed.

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
| 1 | `nlac_capture.sh check` | 2 | 30 s, 1800 s | `NL_POLLER_OK`; 0 `op_runsim*` images running |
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

### 4.6 The second batch (2026-12-24): two deviations, the K2 kind table, and a link failure

The coordinator chose the first option of section 4.5. It made two deviations from the reference
setup, both recorded here. The first is also the one allowance beyond renaming in the oracle
README's rule 2. The second changes no copy, only NLAC1, our own network. Evidence is in
`~/netlab-oracles/opnet/ema/refroot/atm-uni-svc-call/batch2/`.

**Deviation 1: the prune.** `NLACams_atm_rte`'s declared child list drops `pnni_node_mgr` and
`pnni_rte`, approved by the coordinator. The change is made only in the private copy in
`op_models`, never in the installed model. Its `op_pro_create` strings keep the renamed names, so
a run that took a PNNI state would fail there by name. `NLACmk proc ... drop=<name>` prints
"DROPPED from the declared list" and counts an error unless each name matches exactly once; gen
printed it for both. The copy carries 6 renames, where without the prune it would carry 8.

**Deviation 2: the network's external files.** The prune also takes the pruned children's
external files out of the link. The try run (seed 1415) failed in the binder: `NLACpnni_support`,
which `ams_atm_rte` declares, has five unresolved `pnni_tdb_*` symbols (`vm3-try.txt`).
`pnni_tdb_api` was declared only by the pruned `pnni_node_mgr`, and `pnni_tdb_translate` only by
`pnni_nbr_fsm`, a model below it. The coordinator approved adding both to NLAC1's own
network-level list, which held only `link_delay`, so the run links exactly what the unpruned
closure links. NLAC1 is our network, not an edited copy of a reference model.
- `ext_sets.py` computes the two names. It reads the installed `.pr.m` strings that name an
  installed `.ex.c`, because the protected models cannot be read through EMA; on
  `ams_atm_rte` that reading gives the four names `Ema_Model_Read` printed.
- **The guard.** `NLACmk extcheck` runs last in gen. It reads back every copy and the network as
  written, and passes only if the union of their lists equals the copies' lists, plus everything
  the pruned models declare, plus `link_delay`. Anything else prints `EXTCHECK FAIL`. gen, try
  and seeds then refuse to go on.

**The routing protocol, shown in the capture.** The network carries one more node, `drp`
(node model `NLAK3N`, process `NLAK3`, unconnected), whose begin-simulation state prints:
- `NLAK D1: simulation attribute ATM Dynamic Routing Protocol exists=<0|1>`
- `NLAK D2: ams_atm_DRP_sim_attr_get=<n>`

It calls the same function `ams_atm_rte` branches on. `try` prints both lines. Ours answers
`exists=0` and `0` (`netlab_refport_tests "[atm]"`). This batch's run aborted before T = 0. Batch 3's
try printed the reference's lines, `exists=0` and `0` (section 4.7). That is the proof rule 2 asks
of the run itself, that the pruned branch is not taken.

**The probe, measured.** All three probe networks ran and ended by themselves (`vm3-k121.txt`).
Every unset attribute whose format declares no default reads SUCCESS on the reference's
kernel, with 0 or nil:

| line | format, attribute | kind | declared default | reference | ours |
|---|---|---|---|---|---|
| I2 | `atm_conn_ici` `payload type` | integer | none | SUCCESS, 0 | FAILURE, untouched |
| K1 | `ip_encap_req_v4` `dest_addr` | integer | none | SUCCESS, 0 | FAILURE, untouched |
| K2 | `ip_encap_req_v4` `multicast_major_port` | integer | none | SUCCESS, 0 | FAILURE, untouched |
| K5 | `ip_encap_ind_v4` `iface_load` | double | none | SUCCESS, 0 | FAILURE, untouched |
| K9 | `udp_command_inet` `rem_addr` | structure | none | SUCCESS, nil | FAILURE, untouched |
| S1 | `ams_aal_handle` (K121) | structure | none | SUCCESS, nil | SUCCESS, nil |
| K10 | `udp_command_inet` `src_addr` | structure | `OPC_NIL` | SUCCESS, nil | SUCCESS, a partial write: udp's default is an empty string, and its NUL is copied over 1 byte of the 8-byte pointer (a defect of ours, K144) |
| K3, K7, I1, S3 | four declared defaults | integer | 32, 0, -1, 0 | SUCCESS, the default | the same |
| K6, S2 | set, then got | double, structure | | SUCCESS, the value | the same |

No string, toggle or object-id row exists: the installation's 138 `.ic.m` files declare only
integer, double and structure attributes. Finding K2 carries the table. Ours is unchanged on
this branch.

**The clean** deleted 212 names by exact name, plus the run's `2264_...ot` leftover (315 bytes,
named in `NLAC_ALSO`). Afterwards the `op_models` listing and its directory listing equal the
baselines, and the installation listing is unchanged. `op_admin` holds 1357 names against 1359:
`bind_err_2704` and `so_syms.2400` vanished during the batch, before the clean ran, and were not
deleted by the clean. The coordinator accepted 1357 as the new baseline.

### 4.7 The third batch (2026-12-24): the first capture, with one series empty

Evidence is in `~/netlab-oracles/opnet/ema/refroot/atm-uni-svc-call/batch3/`, and the submission
output in `~/.cache/atmcall/vm4-*.txt`.

- **Poller and baseline.** The poller answered. The baseline `b2` held 868 files in `op_models`,
  29 directories, 1357 names under `op_admin`, and the installation listing unchanged.
- **gen** printed `IDENTICAL: 15 of 15`, wrote 26 of 26 outputs and printed `EXTCHECK PASS`.
- **try** (seed 1415) ran to the end: 58 920 events. It printed the routing lines as
  `NLAK D1: ... exists=0` and `NLAK D2: ams_atm_DRP_sim_attr_get=0`, which is distance vector,
  as ours answers. No PNNI state is taken.
- **Four seeds** ran and each ended by itself, in 0.08 to 0.11 s and 58 920 events each. Patterns
  1 to 7 gave full series, identical across seeds.
- **The three ATM VC patterns (8 to 10) exported nothing.** The pattern ended in `...`, and op_cvov does not match
  a trailing `...` (README line 576). The exact hierarchical name is needed. The VC's name carries
  its annotation, `<[SVC (UBR / VPI : 0 / VCI : 0 / Call# : 0)] net_src --> net_dst>`, which
  `NLAChdr-try.txt` printed. The driver's patterns 8 to 10 were rewritten with it, and so were the
  case's own patterns, because `parse-export` matches a trailing `...` only on whole name items.
- **The clean** deleted 171 names by exact name (`clean_c3.bat`). The `.olf.dir` directories of the
  four seeds were left behind: the tree listing had trailing blanks, so they did not match. The
  listing match was fixed, and a second clean (`clean_c4.bat`, 12 names) removed them. Afterwards
  `op_models` and its directories equal the baseline, and the installation is unchanged.
  `op_admin` held one name fewer: `bind_err_792` vanished during the batch, and the clean did not
  delete it. The coordinator accepted 1356.

### 4.8 The fourth batch (2026-12-25): the capture

Evidence is in `~/netlab-oracles/opnet/ema/refroot/atm-uni-svc-call/batch4/`, the staging in its
`staging-vm5/`, and the submission output in `~/.cache/atmcall/vm5-*.txt`.

- **Poller and baseline.** The poller answered. The baseline `b3` held 868 files, 29 directories
  and 1355 `op_admin` names (`so_syms.2496` vanished before the batch). The installation listing
  was unchanged.
- **gen** printed `IDENTICAL: 15 of 15` and `NLACmk DONE: 26 of 26`. Extcheck covered 20 copies,
  87 files in their lists and 3 in the network's, and printed `EXTCHECK PASS`. The output is
  identical to batch 3's.
- **try** (seed 1415) printed the same `D1`/`D2` lines and ran 58 920 events in 52 s on a loaded
  VM. Its ATM VC export held 2972 values, each cell 424 bits.
- **Four seeds** (1415, 9265, 3589, 7932) each ended by itself within the 300 s deadline: 58 920
  events, 5.6 to 11 s. All 40 series were full, identical across seeds, and patterns 1 to 7 were
  identical to batch 3's. The staging was written with that deadline, and `parse-export` wrote
  `opnet.ref` from it: 16 statistics, 4 runs.
- **The clean** deleted 182 names by exact name (`clean_c5.bat`). `op_models`, its directories,
  `op_admin` and the installation listing all equal the baseline, with 0 differing lines each.

The reference ran 58 920 events and ours 52 905. Events are not a compared quantity: the two
kernels count different things as an event, and the reference run also carries the `drp` probe
node. The difference is not investigated here.

### 4.9 What the capture showed: finding K124, and the comparison after it

Against the capture, the counts, loads, cell counts and blocking ratio agreed at once. Every time
and delay was later on ours, by whole 424-bit slots less 40 bits:

- the call setup by 16.1008 us;
- the first packet by 27.006 us;
- the AAL5 delay by 10.6465 us on average;
- the cell delay by 7.920148 us on average.

The VC's bits read 424 a cell on the reference and 808 on ours.

The cause is our declaration of the cell (finding K124). `atm/ams_atm_cell.pk.m` sizes its
`payload` field 0, and ours declared it inherited. That made an 808-bit cell, which the
reference's queue manager counts and serves as two 424-bit slots. The register entry derives
every gap from that, to the picosecond. A throwaway tree with only that declaration changed
matched every sample of the nine captured series within 0.95 ps before the fix was made. With
the fix, `netlab-validate run atm-uni-svc-call` gives:

    summary: 16 pass, 0 fail, 0 inconclusive, 0 without reference, 0 error

K121 stands verified, from section 4.5. K2 stays open: the kind table above is its evidence, and
the change to ours is a separate branch.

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

    # the reference side: section 4.4, in order, when the coordinator has scheduled it; then
    netlab-validate parse-export --case atm-uni-svc-call \
        --out sim/validation/reference/atm-uni-svc-call/opnet.ref <staging>/seed-*.txt
    cd sim/tools/opnet/probes/atm-uni-svc-call && ./nlac_capture.sh check
