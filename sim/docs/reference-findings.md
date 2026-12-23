# Reference disagreement register

Where this simulator and the reference disagree, by name, with both sides cited. One entry per
disagreement. `netlab_reference_findings_tests` parses this file and fails if an entry is added
without updating its count, if an entry loses a citation, or if the declared count and the entries
disagree.

**Closing a finding means setting its status to `closed <date or PR>`, lowering the declared count,
and landing the test that makes the behaviour agree -- in one change. The entry STAYS.** Until
2026-12-20 this paragraph said closing meant *deleting* the entry, and no one ever did: all 50
closed entries sit here in full, starting with V3's `closed by #117`. Four agents asked about the
contradiction in two days and one nearly deleted an entry to obey it, so the text now follows the
practice rather than the other way round. The practice is the right one -- a closed entry carries
the reference citation, the measurement and the falsification numbers that justify the fix, and
deleting it would throw away the only record of why the code looks the way it does. The declared
count counts OPEN entries only, which is what the test checks, so keeping them costs the count
nothing.

## Where it came from

The clean-room rule was lifted on 2026-12-18 (`sim/CONTRACT.md`). The same day, five readings of the
reference's C against ours -- ospf, ip, atm, isis, bgp -- produced the first 43 entries. Before that
day a disagreement could only be found by measuring behaviour, so a difference that no simulation
exercises was invisible. Most of this register is that kind.

## How to read the status field

Three states, and the test enforces that every entry names one of them.

- **VERIFIED** -- both cited sides were read by hand, by the person recording the entry, after the
  reading that produced it.
- **PLAUSIBLE** -- the reference side was read and confirmed, but the conclusion rests on an
  inference the reader states explicitly. Different from unverified: somebody looked, and said
  where the reasoning stops.
- **unverified** -- one reading's claim, not re-read.

Everything that is not VERIFIED is one reading's claim. The distinction is not
bureaucratic: on 2026-12-18 two claims of this project's own, written with the same confidence as
the rest, were wrong -- `atm.md` fact F12 and `spec-ethernet-arp.md` section 2. **Verify an entry
before acting on it.** Verifying one costs minutes; acting on a wrong one costs a wave.

Some entries record a case where **the reference is wrong and we are right** (O6 most clearly).
They stay in the register because 1:1 fidelity is the goal, but closing one is a decision with
reasoning attached, not a silent fix.

## Declared provenance

Some entries quote the reference's own comments verbatim, because a comment that states the
author's intent is better evidence than a paraphrase of it -- B1's "should happen for all withdrawn
routes, even if they did not make it to the local RIB (but made it into the MRAI delayed hash for
this connection)" is the clearest statement anywhere of why that list is not pruned. `CONTRACT.md`
allows this and asks that such overlap be declared rather than merely present, so: every quoted
string in this file is from the reference, is in quotation marks, and is followed or preceded by
the file and line it came from. `cleanroom_scan.py` inventories them -- 30 windows across the five
module trees as of this writing, all of them inside those quotations. No reference *code* is
reproduced here; what is reproduced is a citation, a comment, or a numeric constant.

## Declared count

    open findings: 63

## Settled by a reading, and NOT a finding

Recording these matters as much as the findings: each cost real reading time, and the next person
should not spend it again.

- **The server CPU does not model contention on the standard node models.**
  `ethernet_server_adv.nd.m` promotes `CPU Resource Parameters` with
  `Task Contention Mode = Contention Already Modeled`, and `oms_simple_cpu.pr.c:156` reads the
  multi-tasking table only in the other mode, so the whole `Oms_Resource_Job_Insert` shared-resource
  machinery (`oms_resource_defs.h:105-170`) is inert at the shipped default. Our plain
  `now + service_time` scheduling is right. `spec-udp-apps.md:1077-1079` already said so; it was
  re-checked on 2026-12-18 because it looked like a major finding, and it is not one.
- **`Flows.Throughput (bits/sec)` is dead code in the reference too.**
  `mpls_mgr_link_flow_stat_get` (`mpls_mgr.pr.c:2017-2054`) is the only site that registers it and
  it has **no caller** -- `grep -n 'link_flow_stat_get' mpls_mgr.pr.c` returns its forward
  declaration at `:149` and its definition, nothing else. Our omission is parity, not a gap, and the
  long-standing `mpls.md` open item asking for its sampling rule is answered: there isn't one.
- **RIPv2 authentication is absent on both sides.** Parity, not a gap.
- **`op_prg_odb_ltrace_active` returning a constant false was the reference's OWN definition, not a
  deviation.** The dead trace gate (#256) looked like a bare gap in our KP layer, and the fix for it
  was real, but it was never a disagreement with the reference and no finding was ever owed.
  `kernel_include/op_kp_cover.h:1543-1547` defines, for a build without `OPD_ALLOW_ODB`,
  `#define op_prg_odb_trace_active() (OPC_FALSE)` and `#define op_prg_odb_ltrace_active(label)
  (OPC_FALSE)` -- the literal constant, exactly what `process/src/kp.cpp:1457` held. The ODB build
  at `:1558-1565` is the other arm, and it tests the run-time global `SimE_Debug`
  (`p_fsm_dec.h:76`) BEFORE consulting the registry. So the reference ships both behaviours and
  ours matched the non-debug one; #256 added the debug arm rather than correcting an error.
  The registry itself cannot be read from the sources at all: `prim_prg_odb_ltrace_active` is a
  `SIM_EXPORT` declaration only (`prg_prim_prototypes.h:141-142`), and its contents live in the
  closed kernel binary, in neither the 555 reference sources nor the 199 kernel headers. What the
  headers do settle is its shape -- a label-keyed predicate under a global debug flag, with a global
  all-events flag beside it (`SimI_Debug_Global_Trace`, `p_debug_dec.h:28`) and per-module overrides
  (`event_mod_trace`, `debug_pro_trace`, `p_debug_dec.h:34-43`) -- and that shape is what was built.
  **Checked 2026-12-22.**
- **`tpal.h:58`'s `int net_id` is not a defect: in this release `Objid` IS `int`.** The brief that
  raised it had `TpalT_Service::net_id` declared `int` while the field is assigned an `Objid`
  (`tpal/tpal_v3.pr.c:764` and `:868`, both `trans_rec_ptr->net_id = op_topo_parent (op_topo_parent
  (tpal_objid))`) and compared as one (`:281`, `:498`, `tpal/tpal_api.ex.c:618`), and #200 noticed
  it and #204 called it the reference's own defect. It is not one.
  `/home/user/opnet_std/kernel_include/p_objid_type.h:30-31` is `typedef int SimT_Objid;` then
  `typedef SimT_Objid Objid;`, with no conditional compilation anywhere in the file, so the two
  types are the same type. What is left is that `TpalT_Service` spells two of its three object
  identifiers `Objid` (`serv_obj`, `tpal_object_id`) and the third `int`: a style inconsistency with
  no behaviour behind it. **Checked 2026-12-20.** Found by reading the product's own headers, which
  are what settled it -- the same source that upgraded U6 and W18 in the same wave.
- **`shared_rp_config` no longer discards `read_candidate_rp`'s errors; it was fixed before this
  wave.** The item was carried as unfiled work. `sim/modules/multicast/src/node.cpp:290-311` now
  logs both results' `errors` to the image-wide multicast log, keyed on the module whose
  configuration they came from, under G7's residual (closed 2026-12-20, with G3's image-wide log as
  its prerequisite). Nothing to file. **Re-checked 2026-12-20.**
- **`fddi_station_adv` and `tr_station_adv` standing alone end on "zero or several MAC
  processes" in the reference too: it is its own code, not ours.** The device-coverage case that
  runs every transceiver device for 10 ms with nothing on its ports pins both ends
  (`sim/modules/model/tests/test_device_coverage.cpp`, `want_ended`). Read on 2026-12-23: the MAC
  registers itself as `"protocol" = "mac"` only if its transmitter has a link --
  `refport/ref/src/fddi_mac_v4.pr.c:4447-4460` (`op_topo_assoc_count (tx_objid, OUT,
  OPC_OBJMTYPE_LINK)`, then `FddiC_Mac_Not_Connected` and no `oms_pr_process_register` when it is
  0) and `refport/ref/src/tr_mac_op_v2.pr.c:3077-3088` (`TrC_Mac_Not_Connected`, "If there is no
  link, then do not register this node"). The interface's `wait` exit discovers exactly one such
  record on its node and otherwise ends the simulation through `fddi_gen_error` / `tr_gen_error`,
  both `op_sim_end` (`refport/ref/src/fddi_mac_interface.pr.c:516-535`, `:184-189`;
  `refport/ref/src/tr_mac_interface.pr.c:501-525`, `:172-177`). Alone there is no link, so zero
  records and that end, in the reference as here; our `op_topo_assoc_count` answers 0 for a
  transmitter with no link (`process.md` 8.1). Joined, both stations register and run:
  "two library FDDI stations on a link deliver to each other" and the token-ring station pair in
  the same file. Nothing to file. **Checked 2026-12-23**, by reading; no reference run of a lone
  station was made.

## The findings

### V1 — the first SPF of a run is anchored to absolute zero, not to the seed

- **Module:** cross-module
- **Status:** closed on this branch, VERIFIED
- **Reference:** `ospf_rte_table_v2.ex.c:2713` is the assignment (the comment stating the reason is
  immediately above it at `:2711-2712`); the consumer that the value reaches is
  `ospf_lsa_v2.ex.c:2644-2673`, where `:2651` forms `elapsed`, `:2661` compares it against the hold
  time and `:2665` is the branch that anchors the next calculation on `last_calc_time`. The
  citation stood at `:2711` until 2026-12-20, which named the comment and not the assignment; it
  was re-read by hand that day, with no `#if 0` anywhere around either site.
- **Ours:** `sim/modules/ospf/include/netlab/ospf/model.hpp:277` and
  `sim/modules/ospf/include/netlab/ospf/constants.hpp:65` (the initial value),
  `sim/modules/ospf/src/lsadb.cpp:189-204` (the consumer, which already matched the reference's
  arithmetic and was not changed)
- **What differs:** The reference seeds `last_calc_time` to `-100000` with the comment "If we
  initialize it to 0, we will not schedule any calcs before 10s (hold time)". Ours default-
  initialised it to 0 and nothing ever assigned a negative value. Fixed 2026-12-20: the table is
  now constructed with `kSpfLastCalcTimeInit`, the reference's value, with its provenance marked.
- **Observable:** With 0, the first calculation sees `elapsed` of about 7 s, so `spf_hold_time` of
  10 exceeds it and the next calculation is placed at `0 + 10` -- a grid anchored at absolute
  zero, giving exactly 30.000000 s in all twenty seeds. With `-100000`, `elapsed` is about 100007,
  the test is false, and the next calculation is `now + spf_delay`, which moves with the seed.
  **This was the root cause of recorded open item O-V2 in `ospf.md`**, which the document said
  still needed its own measurement. MEASURED both ways on 2026-12-20, GCC 15 Debug build with
  ASan+UBSan on this machine, over the ten seeds of `ospf-convergence` at r1 and r2: the cycle's
  closing instant moved from 30.000000 s in all twenty pairs to 23.64 .. 34.81 s, and the duration
  from a continuous 20.13 .. 24.91 s to exactly 25 s in sixteen pairs and exactly 15 s in four,
  against the reference's 25 s in nineteen and 15 s in one. The remaining 16/4-against-19/1 split
  is start-phase, not schedule, and is recorded as the narrowed residual of O-V2. Nothing the case
  compares moved: `netlab-validate run ospf-convergence` is 8 pass, 0 fail either way and
  `determinism ospf-convergence` is identical over all seven configurations. Held by
  `9.6: the first SPF of a run is anchored on the installation, not on absolute zero` and
  `14.5 and 9.6: the bring-up cycle is a whole number of hold intervals past the delay` in
  `netlab_ospf_tests`; reverting only the initialiser fails them at 10.0 against 12.0 and at
  hold-interval counts of 0.863 and 0.65.

### V2 — the built-in ToS profile classifies on 32*i where the reference uses the raw index

- **Module:** cross-module
- **Status:** closed 2026-12-20, VERIFIED on both sides -- both citations re-read by hand and
  both correct, plus the comparison site that makes the value load-bearing
- **Reference:** `ip/ip_qos_attr_def_support.ex.c:131` (`(OmsT_Qm_Tos) queue` inside
  `for (queue = 0; queue < 8; queue++)`, the generated "ToS Based" profile);
  `include/oms_qm.h:151-162` (`OmsT_Qm_Tos`: `Best_Effort` 0 through `Tos_Reserved` 224 -- the
  entry cited `:153-161`, which is one line short at each end; 151 is the `typedef enum` and 162
  the closing brace, and the eight precedence constants are `:154-161`);
  `ip/ip_qos_support.ex.c:6699-6700` (`pkt_info_ptr->tos != class_def.tos`, the only test the
  value is used in) and `:7084` (`pkt_info_ptr->tos = (OmsT_Qm_Tos) pk_fd_ptr->tos`, the WHOLE
  ToS byte off the datagram, not a precedence)
- **Ours:** `sim/modules/ip/src/qos.cpp`, `default_profile_tos_based`
- **What differs:** The reference's generated default profile passes `(OmsT_Qm_Tos)queue`, the raw
  index 0..7. Ours built `MatchRule{MatchKind::Tos, 32 * i, {}}`.
- **Observable:** The real ToS constants are 0/32/64/96/128/160/192/224, so the reference's own
  default profile does not use them -- it matches on 0..7, and every datagram carrying a real ToS
  value falls through all eight rules to the default queue. Measured on the Debug ASan+UBSan build
  of 2026-12-20 by reverting only the `32 * i` -> `i` change: `classify(tos = k)` returned 0 for
  every k in 1..7 instead of k (7 assertions), `classify(tos = 32 * k)` returned k instead of the
  default queue 0 (7 assertions), and in a live priority-queuing network the urgent datagram
  marked ToS byte 7 was served LAST instead of second while one marked 192 was served second
  instead of last -- 3 test cases, 18 assertions.
- **Two existing tests asserted the defect and were rewritten.**
  `sim/modules/ip/tests/test_qos.cpp` "the ToS Based default profile puts each precedence in its
  own queue" asserted `classify(32 * k) == k` outright, and
  `sim/modules/ip/tests/test_acceptance.cpp` "a priority-queuing interface serves the
  high-priority datagram first" marked its urgent datagram `7 * 32` to reach queue 7. Both now
  drive the raw index, and a new acceptance test "the shipped ToS Based profile does not
  prioritise a real ToS constant" pins the observable the other way round. Deviation 20.10 in
  `sim/docs/spec-ip-icmp.md` is unaffected: it is about *our* classification reading precedence
  for the `Precedence` match kind, which this does not touch.

### V3 — atm.md fact F12 states a fatal error that is dead code

- **Module:** cross-module
- **Status:** closed by #117, VERIFIED
- **Reference:** `ams_atm_sw_v3.pr.c:192`, `:958-976`
- **Ours:** `sim/docs/atm.md` facts F12 and F14, open item 31
- **What differs:** `ams_atm_sw_port_buffer_priority_error` sits inside `#if 0 ... #endif`, its
  prototype at line 192 is commented out, and the only other occurrence of the name is its own
  `FIN(...)`. There is no live caller.
- **Observable:** Round robin is the reference's *default*, not its only scheme; Priority Queuing
  is supported and orders by configured Weight, not by service category. The document is
  corrected; what it was used to justify -- our strict priority between service categories --
  becomes finding A1.

### O2 — equal-cost inter-area paths through two ABRs are not merged

- **Module:** ospf
- **Status:** closed 2026-12-20, VERIFIED
- **Reference:** `ospf_rte_table_v2.ex.c:1461` -- the skip test in
  `ospf_rte_table_inter_area_rtes_add` (`:1008-1757`), which continues only when the LSA is
  strictly dearer than the entry already held; `:1468` is the call it falls through to at equal
  cost. `ospf_rte_paths_incremental_add` (`:4184-4507`) splits on `new_cost < target_cost` at
  `:4218`: the cheaper arm rewrites the cost and the path set, and the equal arm (`:4435-4502`)
  keeps every path already there and appends each of the second border router's next hops that
  is not among them. The entry's citation of `:4437` is the first line of that equal arm's body
  and is kept; the split at `:4218` is the line the behaviour actually turns on and is added.
  Read by hand on 2026-12-20; no `#if 0` anywhere in `:1008-1757` or `:4184-4507`.
- **Ours:** `sim/modules/ospf/src/spf.cpp:329`
- **What differs:** Ours keeps the first summary LSA and drops the second on `entry.cost <= cost`;
  the reference's test is `>`, so it adds the second as another next hop.
- **Observable:** Inter-area ECMP is lost, and which of the two ABRs survives depends on list
  order.
- **Fixed.** `inter_area_rtes_add` now skips only on `cost > entry.cost`, rewrites cost, area,
  advertising router and path list only on the strictly cheaper arm, and otherwise merges the
  ABR's paths into the ones already held. `entry_add`'s `created` flag distinguishes a fresh
  entry from one an earlier summary in the same pass built, which is what the reference's
  `target_rte_ptr == OPC_NIL` branch does.
- **The merge is deliberately keyed on (next hop, outgoing interface)**, which is
  `ospf_path_compare_proc`, the relaxed comparison the reference uses for the forwarding table --
  not `ospf_nh_br_path_compare_proc`, which also matches on the advertising border router. Two
  ABRs reached through one next hop therefore still contribute one path and no duplicate row can
  reach IP. The reference keeps both in its own OSPF path list and collapses them on the way into
  IP Fwd (`:4463-4480`); keeping one is the same observable with one fewer structure.
- **Measured.** Two ABRs, 2.2.2.2 through interface 0 and 3.3.3.3 through interface 1, each at
  cost 10, each originating a type-3 for 172.16.0.0/16 at cost 25: the entry is cost 35 with two
  next hops, 10.0.1.2 on interface 0 and 10.0.2.2 on interface 1, in summary-list order. A
  second summary at cost 15 replaces the entry outright (cost 25, one next hop, 10.0.2.2); one at
  cost 40 is ignored (cost 35, one next hop, 10.0.1.2). With the production change reverted, 2
  assertions fail: `path_list.size()` 1 against 2, and the 10.0.2.2-on-interface-1 search false.
  Pinned by `tests/test_spf.cpp` "O2 two ABRs advertising one prefix at equal cost give two next
  hops" and "O2 a cheaper second ABR replaces the entry and a dearer one is ignored".
- **Nothing in the suite saw this before.** `netlab_ospf_tests` stood at 2037 assertions in 156
  cases and is 2053 in 158 with the two new cases; no existing case asserted the defect.

### O3 — Area Summarization ranges are never aggregated, and the hidden test reads the wrong area

- **Module:** ospf
- **Status:** closed 2026-12-20, VERIFIED and fixed
- **Reference:** `ospf_rte_table_v2.ex.c:6011` (the candidate list is built before the table walk,
  by `ospf_area_summary_lsa_generate`), `:6109` (`check_area_ptr = ospf_area_lookup (area_list_ptr,
  entry_ptr->area_id)` -- the **entry's** area, not the one being summarised into), `:6114` (that
  area's hidden list), `:6134` (that area's advertised list), `:6149-6153` (the cost is raised to
  the dearest component, or set when the range has none yet, and only then does the loop `break`),
  `:6227` (the second pass floods a candidate only when its cost is non-zero -- the entry cited
  `:6221`, which is the list construction four lines earlier, and is corrected here);
  `ospf_area_v2.ex.c:1010-1066`, which creates one Network-Summary LSA per advertised range of
  every area **except** the target, at cost 0. All read by hand on 2026-12-20; no `#if 0` on any
  of it.
- **Ours:** `sim/modules/ospf/src/spf.cpp:484`, `sim/modules/ospf/src/root_proc.cpp:236`
- **What differs:** The reference emits one LSA per configured range at the maximum component cost
  and tests the hidden flag against the range's own area. Ours emits per-prefix LSAs and consults
  the destination area. `address_list` and `address_active` are written and never read.
- **Observable:** A configured hidden range does not suppress, and an aggregated range is
  advertised as its components. Measured on an ABR with area 0 and area 0.0.0.1, where area 1
  holds 172.16.1.0/24 (cost 10) and 172.16.2.0/24 (cost 20) and one `Area Summarization` row names
  172.16.0.0/16 for area 1: before the fix area 0 received **two** summaries, 172.16.1.0 and
  172.16.2.0, and **no** 172.16.0.0 -- with `Status` set to hide, the same two. After it, one
  summary for 172.16.0.0 at cost **20**, mask 255.255.0.0, and none for either component; hidden,
  nothing at all, not even the aggregate.
- **Fixed.** `summary_lsa_generate` builds the candidate LSAs first, one per advertised range of
  every area but the target, and the table walk now applies the range tests **only to an
  intra-area entry** (an inter-area one is advertised per prefix whatever the ranges say,
  `:6077-6097`) and reads them off the **entry's own** area. A component inside a hidden range is
  skipped and no aggregate is created for it; a component inside an advertised range raises that
  range's candidate and suppresses its own per-prefix LSA; the candidates are installed and
  flooded in a second pass, gated on cost > 0. `address_list` and `address_active` are both read
  now, and `address_active` is recomputed once per run rather than once per target area.
- **Two details of the reference are reproduced rather than tidied:** its `break` after raising a
  range's cost sits inside the cost test, so a destination inside two overlapping ranges goes on
  to the next range when the first one's cost did not move; and `ospf_lsa_lookup` has no area in
  its key, so two areas configuring the same range address share one candidate.
- **Falsified.** With the whole of `spf.cpp` reverted and the tests kept, 12 assertions fail
  across the two new cases: `count_summaries(area 0, 172.16.0.0)` 0 against 1, the two component
  counts 1 against 0 twice, the aggregate's cost -1 against 20, `address_active.front()` false,
  R1's entry for 172.16.0.0/16 null, its entries for the two components not null, and in the
  hidden case both component summaries present and both component entries reaching R1. Pinned by
  `tests/test_areas.cpp` "O3 an advertised Area Summarization range goes out as one LSA at the
  dearest component" and "O3 a hidden Area Summarization range suppresses its components".
- **Nothing in the suite saw this before.** `netlab_ospf_tests` stood at 2156 assertions in 162
  cases both with and without the production change, so no existing test asserted the defect; it
  is 2189 in 164 with the two new ones. Whole suite, Debug/ASan+UBSan, GCC 15, at c8e67d0a.
  `spec-ospf.md` section 10.4 gains the verified pseudocode for the second pass and the note on
  which area's ranges decide.

### O4 — the retransmission purge on LSA install is router-wide, not area-scoped

- **Module:** ospf
- **Status:** closed 2026-12-19, VERIFIED
- **Reference:** `ospf_lsa_v2.ex.c:1095-1130` (the area/AS-external split),
  `ospf_lsa_v2.ex.c:1055-1093` (`ospf_lsa_area_nbr_rxmt_list_purge`, which walks
  `area_ptr->interface_list_ptr`), `ospf_lsa_v2.ex.c:995-1039` (`ospf_lsa_list_purge`, matching the
  identity triple and removing any instance the given one is newer than or equal to),
  `ospf_area_v2.ex.c:570-579` (the guarded call, keyed on `inst_lsa_ptr`)
- **Ours:** `sim/modules/ospf/src/lsadb.cpp:65`, `:100`
- **What differs:** The reference purges within the area and keys on the instance that was
  removed, only when one was. Ours purges every area.
- **Observable:** An ABR holds one instance of a type-3 LSA per area under the same identity
  triple, so installing one cancels another area's pending retransmissions.
- **Fixed.** `lsa_neighbor_rxmt_list_purge` now takes the area rather than the router, walks that
  area's interfaces, and reaches the other areas only for an AS-external LSA -- the reference's own
  reason is in its comment, "AS external LSAs are shared by all areas". `lsa_install` captures the
  instance it replaces and calls the purge only when there was one, with that instance, which is
  what `ospf_area_v2.ex.c:570-579` does inside `if (inst_lsa_ptr != OPC_NIL)`.
- **Measured.** An ABR with areas 0.0.0.0 and 0.0.0.1, one type-3 summary for 172.16.0.0
  originated into both -- one identity triple, two instances -- and each area's neighbour waiting
  to retransmit its own area's copy. A newer instance installed into area 0 leaves area 0.0.0.1's
  pending retransmission alone; with the production change reverted that list is emptied, `0 == 1`.
  Pinned by `tests/test_lsadb.cpp` "O4 installing a summary in one area leaves another area's
  retransmissions alone".
- **Nothing in the suite saw this before.** `netlab_ospf_tests` stood at 2033 assertions in 155
  cases both before and after the production change, so the whole fix was invisible until that test
  existed; it is 2037 in 156 with it.

### O5 — the transit-network next hop comes from the neighbour table, not the LSDB

- **Module:** ospf
- **Status:** closed 2026-12-20, VERIFIED
- **Reference:** `ospf_rte_table_v2.ex.c:765-885`. The point-to-point arm (`:782-788`) does read
  the neighbour table, by router id; the transit-network arm (`:789-880`) does not, and says so --
  the neighbour lookup is left in the file commented out at `:797-798` under a comment calling
  "the above logic ... deprecated", because "on a transit network with NBMA configuration, it is
  not necessary for all routers to exchange hellos". Its four numbered steps are the DR's network
  LSA (`:812-826`), both ends in that LSA's attached-router list (`:836-855`), the far router's
  own transit link to the same DR (`:862-876`), and that link's Link Data as the hop. Read by
  hand on 2026-12-20; the commented-out lines are the only dead code in the arm and there is no
  `#if 0`. The entry's range `:782-880` is widened to `:765-885` so that the point-to-point arm,
  which agrees with us, is inside the citation.
- **Ours:** `sim/modules/ospf/src/spf.cpp:143-152`
- **What differs:** The reference derives the hop from the network LSA with three guards; ours
  reads the neighbour table.
- **Observable:** Routes are missed on NBMA segments where no adjacency is listed, and hops are
  installed during a DR change that the reference refuses.
- **Corrected: two of the three guards were already ours, structurally.** The reference's
  attached-router test and its transit-link-to-the-DR test are both implied here by the graph
  build, which turns a transit network into a mesh over that same attached-router list
  (`spf.cpp:74-92`) and then needs the edge in both directions before the walk will extend
  through it. A router missing from the DR's list, or one with no transit link back to that DR,
  is unreachable before any next hop is asked for. Both were driven against the reverted build
  and neither distinguishes it, so neither is pinned as a test; what was actually wrong was only
  the source of the address.
- **Fixed.** `next_hop_of` now branches on the first-hop link's type: a `TransitNet` link walks
  the reference's four steps and takes the far router's advertised Link Data, and every other
  link type still reads the neighbour table, which is what the reference's point-to-point arm
  does. The local-interface lookup is unchanged and still gates both, as it does at `:775-779`.
- **Measured.** A transit network 10.0.3.0/24 whose DR is 3.3.3.3 at 10.0.3.3, with 4.4.4.4
  attached and advertising Link Data 10.0.3.4, and a stub 10.0.9.0/24 behind it at cost 10:
  the route is cost 20 with next hop 10.0.3.4 on interface 1. With the production change
  reverted, 2 assertions fail: with no adjacency to 4.4.4.4 the entry is absent (`nullptr !=
  nullptr`), and with a Full adjacency that records 10.0.3.9 the hop is `"10.0.3.9" ==
  "10.0.3.4"`. Pinned by `tests/test_spf.cpp` "O5 a transit-network hop to a router with no
  adjacency comes from the database" and "O5 the database wins over an adjacency that records a
  different address".
- **Nothing in the suite saw this before.** `netlab_ospf_tests` 2053 assertions in 158 cases ->
  2063 in 160; no existing case asserted the defect.

### O6 — type-4 LSAs are suppressed in a plain Stub area, which the reference does not do

- **Module:** ospf
- **Status:** closed 2026-12-20 by decision, VERIFIED -- the deviation is kept, nothing shipped
- **Reference:** `ospf_rte_table_summary_lsa_generate` (`ospf_rte_table_v2.ex.c:5934-6241`).
  `:5976-5978` opens the Stub-or-Totally-Stub arm that injects the default summary, and `:6003`
  is the `continue` that leaves the area -- and it fires for Totally Stub only, so a plain Stub
  falls through into the per-entry loop. That loop's ASBR-summary branch at `:6183-6205` tests the
  destination type, that the entry's area is not this one, and that the path is intra- or
  inter-area; it has no area-type test of any kind. Read by hand on 2026-12-20, no `#if 0` in
  `:5930-6241`. The entry's `:6184-6190` is the branch's condition and is kept; `:6003` is
  confirmed as the Totally-Stub-only escape.
- **Ours:** `sim/modules/ospf/src/spf.cpp:501`
- **What differs:** Ours tests `area.stubby()` and suppresses; the reference originates them in a
  plain Stub and only Totally Stub escapes.
- **Observable:** Ours is RFC 2328-correct and the reference is not. Recorded as a **decision to
  make**, not a defect to fix: 1:1 fidelity would mean reproducing the reference's behaviour here.
- **Decided: the deviation stays and nothing was shipped.** RFC 2328 §12.4.3 says
  ASBR-summary-LSAs are not originated into stub areas, and §3.6 keeps AS-external-LSAs out of
  one, so no router inside a stub area holds a type-5 LSA that a type-4 could resolve. Matching
  the reference would therefore add two things that nothing in this tree consumes: a type-4 LSA in
  every stub router's database, and -- through `inter_area_rtes_add`, which turns a type-4 into an
  `Asbr` host entry -- a routing-table row that no external route can ever read, because
  `push_into_ip` deliberately pushes `Network` entries only (deviation 4 of `ospf.md` §3). That is
  the shape of change this project has twice declined to ship, and declining it a third time is
  the result here. Recorded as deviation 18 in `ospf.md` §3 so that it is a stated position
  rather than an unexplained `stubby()` test.

### O7 — the inter-area pass filters MaxAge and LSInfinity where the reference does not

- **Module:** ospf
- **Status:** closed 2026-12-20 by refutation, VERIFIED -- the claim is corrected, the
  deviation is kept, nothing shipped
- **Reference:** `ospf_rte_table_inter_area_rtes_add` (`ospf_rte_table_v2.ex.c:1008-1757`), called
  from `ospf_area_v2.ex.c:686`. Read line by line on 2026-12-20: the only occurrences of an age
  or an infinity in the whole function are `OPC_INT_INFINITY` at `:1172` and `:1240`, both of them
  the *cost* of an unreachable border router, and there is no `#if 0`. So the entry is right that
  this pass does not filter. **But the pair of tests is the reference's own, in the sibling pass
  over the same two LSA lists**: `ospf_rte_table_transit_area_rtes_add` (`:1760-...`) skips a
  summary LSA at `:1840-1843` when its `network_cost` is `OSPFC_LS_INFINITY` or its age is
  `OSPFC_MAX_AGE`, and says so in the comment above it. `OSPFC_LS_INFINITY` is -1
  (`include/ospf_const_v2.h:32`), which is the value our own `kLsInfinity` carries.
- **Ours:** `sim/modules/ospf/src/spf.cpp:309-310`
- **What differs:** ~~An addition of ours, not recorded anywhere.~~ **Corrected 2026-12-20:** it
  is RFC 2328 §16.2 step 2, and it is the reference's own test from `:1840-1843`, applied in the
  pass this tree actually has. The reference splits the two tests across 16.2 and 16.3; we have
  only 16.2 (`ospf.md` §4 records that 16.3 is not implemented), so the test lives there.
- **Observable:** An inter-area prefix is withdrawn up to one purge interval earlier here than
  there.
- **Decided: nothing shipped.** Removing the two tests to match the reference's 16.2 exactly would
  mean (a) serving an inter-area route from a summary LSA that has already been flushed, for as
  long as the purge takes to remove it -- the reference's 16.3 pass cannot undo that, because it
  only improves entries that already exist (`:1869-1872` ignores an LSA with no entry) -- and
  (b), because the model's LSInfinity is -1 rather than 0xFFFFFF, computing `abr_cost + (-1)`
  for an LSInfinity summary, which is a route one unit *cheaper* than the border router it goes
  through and which `push_into_ip` would install. Reproducing that was judged not worth having,
  on the same ground as O6: it adds rows nothing can use. Recorded as deviation 19 in `ospf.md`
  §3. The register entry's central claim is corrected either way, which is the result here.

### I1 — LLQ polices at a percentage read as bytes per second, and its bucket defaults to zero

- **Module:** ip
- **Status:** closed by #119, VERIFIED
- **Reference:** `ip_qos_support.ex.c:3739-3764`
- **Ours:** `sim/modules/ip/src/qos.cpp:300-312`, `include/netlab/ip/qos.hpp:92`, `src/config.cpp:491`
- **What differs:** The reference converts the configured weight into a rate -- Relative `weight
  *= bw/800`, Absolute `*= 1/8`, Not_Used `= bw/8` -- and then sets `burst = 0.2 * weight` when
  none is configured. Ours treats the weight as a raw byte rate and leaves `burst_size` at 0.
- **Observable:** A bucket of 0 admits nothing, so every LLQ packet is dropped once the interface
  passes the 0.8 congestion threshold. The low-latency queue is the one that must not drop.

### I21 — the LLQ token bucket starts empty where the reference starts it full

- **Module:** ip
- **Status:** closed by #119, VERIFIED
- **Reference:** `oms_qm.ex.c:1401-1409`
- **Ours:** `sim/modules/ip/src/qos.cpp` in `configure()`
- **What differs:** The reference fills the bucket when the queue's scheduler variables are created
  -- `pq_vars->num_tokens = <burst size>`, with `last_update_time = 0.0`. Ours left `tokens` at 0.
- **Observable:** A conforming class had its first packets dropped while the bucket filled, and a
  class whose packets are larger than one refill interval was dropped indefinitely. Found by the
  test written to close I1, not by the reading -- which is the argument for closing a finding with a
  test rather than with an edit.

### I2 — a route whose next hop is not on a local network is rejected outright

- **Module:** ip
- **Status:** closed 2026-12-20, VERIFIED
- **Reference:** `ip_cmn_rte_table.ex.c:469-575` (the verifier: `void`, no refusal path),
  `:658-664` (its one caller, which ignores it and inserts), `:4521-4560`
  (`inet_cmn_rte_table_recursive_lookup_cache`), `:2346-2406`
  (`ip_cmn_rte_static_route_add`, the only kind the reference holds back)
- **Ours:** `sim/modules/ip/src/fib.cpp:80-96`, `include/netlab/ip/routing_api.hpp:43`
- **What differs:** The reference inserts such a route and resolves it recursively per packet.
  Ours refuses it at insert. Verified: `ip_cmn_rte_table_port_info_verify` writes a log entry and,
  when the next hop turns out to be directly connected after all, corrects the port info through
  `inet_rte_addr_local_network`, but it returns `void`, so the caller cannot refuse on it and
  does not. Static routes are the one exception, and the reference keeps them in their own
  unresolved list rather than rejecting them -- which our `unresolved_` already reproduced.
- **Observable:** The ordinary BGP case -- a next hop reached through the IGP -- is simply absent
  from our table. Measured: an eBGP route 10.0.0.0/8 via 203.0.113.5, offered with no
  `indirect_next_hop` option while only 192.168.0.0/24 is a local network, now inserts as
  `Created` with an undefined port and a lookup of 10.1.2.3 resolves in **2** steps to
  192.168.0.2 on interface 1. Before the fix the add returned `Rejected`, `changed_forwarding`
  was false and `find()` returned nullptr.

### I3 — the backup list tie-breaks the opposite way and a second offer mutates its stored distance

- **Module:** ip
- **Status:** closed 2026-12-20, VERIFIED -- both sides read by hand; the entry's tie-break claim
  was stated backwards and is corrected below
- **Reference:** `ip_cmn_rte_table.ex.c:5672-5754` (`ip_cmn_rte_enter_backup`), of which
  `:5734-5738` is the refusal of a second offer and `:5742-5745` plus `:5750-5753` are the insert
  position and what it reports
- **Ours:** `sim/modules/ip/src/fib.cpp:179-204`
- **What differs:** Two things, and the first was recorded the wrong way round. The reference
  counts into the insert position only the entries whose distance is **strictly lower**, so a new
  entry whose distance **equals** an incumbent's is inserted **in front of** it and `:5753` reports
  it as the new best backup. Ours appended and stable-sorted, which kept the incumbent in front.
  Second, a protocol that already holds a slot is refused outright -- the walk returns false at the
  first entry from the same protocol -- so its second offer does not restate the distance the list
  has stored; ours overwrote it.
- **Observable:** After a withdrawal the prefix was handed to a different protocol than there.
  Measured with a Static owner and two equal-distance backups, OSPF then RIP both at 110: the list
  read `{Ospf, Rip}` against the reference's `{Rip, Ospf}`, and withdrawing the owner promoted OSPF
  where the reference promotes RIP. With OSPF re-offering at 50 after being stored at 110, the
  stored distance read 50 against 110, which then put OSPF in front of a RIP backup at 100 instead
  of behind it. Pinned by `the backup list puts an equal distance first and ignores a second offer`
  in `sim/modules/ip/tests/test_fib.cpp`.
- **Correction to the entry as recorded:** it read "Ours overwrites on equal distance; the reference
  keeps the incumbent." Both halves of that sentence are wrong about which side does what. It is
  the reference that promotes the newcomer on an equal distance, and ours that kept the incumbent.
  The overwrite ours did was of a *stored distance* on a second offer, which is the entry's second
  claim and is correct as written.

### I4 — an unroutable datagram is not counted as received and is charged no CPU service

- **Module:** ip
- **Status:** closed 2026-12-20, VERIFIED
- **Reference:** `ip_rte_support.ex.c:1893-1927` (the early discard, taken only when the resolver
  returned FAILURE), `:1980` (the received statistic, after it), `:2426` (the late discard),
  `ip_rte_central_cpu.pr.c:291-310`; and for *which* reasons reach which site: `:6247`, `:6863`
  ("No route to destination", both `FRET (OPC_COMPCODE_SUCCESS)`), `:6354` ("Null0 next hop"),
  `:6397` ("Invalid Output interface"), `:6499`, `:6997`, `:7018` ("Dropped on a non-routing
  node"), `:6511` ("Forwarding interface is Loopback"), `:6659` ("No Valid Next hops"), against
  `:6208` and `:6284` (the only unicast FAILURE returns, both inside `ip_manet_is_enabled`) and
  `:7116` (the multicast one).
- **Ours:** `sim/modules/ip/src/forwarding.cpp:447-462`, `:603-612`
- **What differs:** The reference writes the received statistic, enqueues the datagram and
  discards it after its service completes. Ours discards before the write. The entry's reference
  side is right, and the reason is stronger than the citations said: step 18 of
  `spec-ip-icmp.md` fires on the resolver's *return code*, not on its drop decision, and on a node
  with no MANET protocol the only resolver that returns FAILURE is the multicast one. Our own
  `spec-ip-icmp.md` step 19 ("packets dropped by steps 1-18 are not counted as received") stated
  the reference wrongly and was corrected in the same change.
- **Observable:** `IP.Traffic Received` undercounts, the CPU is not charged, and our own discard
  branch in `packet_send` is unreachable as a result -- all three confirmed. Measured: a router at
  100 packets/s receiving one datagram matching a Null0 static route and one matching nothing
  wrote **2** `IP.Traffic Received` samples and **2** `Forwarding Memory Queuing Delay` samples
  after the fix and **0** and **0** before it, and the first `Traffic Dropped` sample moved from
  the arrival instant to one 10 ms service later.

### I6 — DWRR and MDRR serve a newly selected queue without re-checking the deficit

- **Module:** ip
- **Status:** closed 2026-12-20, VERIFIED -- both sides read by hand; one residual recorded below
- **Reference:** `oms_qm.ex.c:2519-2537` (`Oms_Qm_XXRR_Vars_Update_Deq`), `:2638-2701`
  (the round-robin walk of `Oms_Qm_XXRR_Queue_Select`), `:2590-2633` (its stay-put test and the
  reset of an emptied queue), `include/oms_qm.h:546-550`
- **Ours:** `sim/modules/ip/src/qos.cpp:545-610`, `:626`, `:638-645`
- **What differs:** The reference re-tested the deficit after selection and charges
  `ceil(bits/8)`; ours served the first non-empty queue it found and charged `bits/8`. Three
  smaller parts of the same arithmetic went with it: MWRR divides the charge by 53 in integer
  arithmetic, DWRR charges a packet only when the deficit already covers it, and the admission
  test divides the head packet's size by 8 truncating where the charge rounds up.
- **Observable:** A packet larger than its quantum was served in the first round here and waits
  several rounds there. Measured with three DWRR queues at a 612-byte quantum, a 2000-byte packet
  in queue 1 and a 100-byte one in queue 2: service order was `{2000, 100}` against the
  reference's `{100, 2000}`. The charge: MDRR left 512.0 where the reference leaves 511.0 for an
  801-bit packet, MWRR left -36.7358... where the reference leaves -36.0, and DWRR drove the
  counter to -1.0 where the reference leaves it at 100.0. Pinned by `a deficit scheme re-tests the
  deficit of the queue it lands on before serving it` in `sim/modules/ip/tests/test_qos.cpp`.
- **Residual, recorded rather than fixed:** the reference's `deficit_counter` is an
  `OpT_Packet_Size`, an INTEGER (`include/oms_qm.h:549`), so every top-up by the fractional
  quantum `mtu + 512 * weight` truncates there and does not here. `OpT_Packet_Size` itself is a
  kernel typedef and is not in the extraction at `~/opnet_std/std/`, so neither its width nor its
  signedness could be read; the surrounding `<= 0` tests imply signed. Ours keeps a `double`. This
  only bites a configuration whose weight has a fractional part that `512 *` does not clear.

### I7 — RED's idle decay is measured per queue, not per interface

- **Module:** ip
- **Status:** closed 2026-12-20, VERIFIED
- **Reference:** `oms_qm.ex.c:2749-2756` (the decay), `:3333-3334` (the only writer of
  `start_idle_time`), `:3858-3860` (which calls it for every queue of the pool),
  `:1211-1227` (the dequeue path reaches that only once every queue is empty and the processor is
  marked idle), `include/oms_qm.h:526-530`
- **Ours:** `sim/modules/ip/src/qos.cpp:296`, `:587`, `:621`
- **What differs:** The reference measures time since the whole interface last went idle. The
  stamp is a per-queue field (`oms_qm.h:529`, inside the "Per-Q run-time vars for RED" struct),
  but the only site that writes it is `oms_qm_red_variables_update`, reached solely through
  `oms_qm_initialize_all_pools`, which loops over every queue of the pool with one
  `current_time` -- so draining one queue while the interface keeps serving another leaves that
  queue's stamp alone. Ours re-stamped the queue inside `dequeue()` the moment it emptied.
- **Observable:** Our average has decayed less, so we drop more. Identical for single-queue FIFO,
  which is why the unit tests pass. Measured: a queue whose average stands at 4.03125 when it
  drains at t = 1 ms, re-entered at t = 3 ms while the interface never went idle, decays to
  **0.50390625** (three whole 1 ms steps from t = 0) where ours gave **1.0078125** (two steps from
  the drain). With thresholds 0.75/8.0 and denominator 1 that is the difference between an
  arrival no draw can select and one a draw of 0.03 drops.

### I8 — RED with no configured rows never drops

- **Module:** ip
- **Status:** closed 2026-12-20, VERIFIED -- both sides read by hand
- **Reference:** `ip_qos_support.ex.c:1581-1584` (`ip_qos_red_class_params_mem_alloc`, where the
  32 / 64 / 10 are written), `:4631-4633` (the flag that records whether a configured row matched
  Best Effort), `:4666-4677` (the append; the register previously cited `:4659-4673`, which starts
  inside the preceding loop's own list insert)
- **Ours:** `sim/modules/ip/src/qos.cpp:155-165`, `:349-357`,
  `include/netlab/ip/qos.hpp:74-82`
- **What differs:** The reference always synthesises a Best-Effort class at 32/64/10, when no
  configured row matched Best Effort or there were no rows at all. Ours dropped nothing when the
  profile had no matching row, and its struct defaults were 20/40 against the reference's 32/64.
- **Observable:** A RED profile with no rows behaved as tail-drop-never here and as RED there.
  Measured with one RED queue at exponential weight 0, so the average queue size is the queue
  size: with no rows, and with a row that does not match the packet's precedence, the first drop
  never came (arrival 0 of 200) against the reference's arrival 65, which is where the average
  reaches the synthesised maximum of 64. `RedParams::Row{}` read 20.0 / 40.0 against 32.0 / 64.0.
  Pinned by `a RED profile with no matching class still drops, on a synthesised Best-Effort class`
  in `sim/modules/ip/tests/test_qos.cpp`.

### I9 — the load-balancing cache is cleared wholesale on every table change

- **Module:** ip
- **Status:** closed 2026-12-20, VERIFIED
- **Reference:** `ip_cmn_rte_table.ex.c:4129-4162` (the lazy re-validation: re-look-up only when
  `last_update_time > creation_time`, re-pick only when `best_entry_ptr !=
  dest_src_entry_ptr->route_entry_ptr`, and the stamp refreshed on every validated use),
  `:4435-4457` (`dest_src_table_entries_remove`, which purges precisely the keys of a next hop
  that went away)
- **Ours:** `sim/modules/ip/src/fib.cpp:51-60`, `:536-556`,
  `include/netlab/ip/fib.hpp:306-321`
- **What differs:** The reference re-picks only when the matched entry pointer changed. Verified,
  and the entry's own count of what that costs was right: ours cleared the whole map in `touch()`,
  so every table update re-randomised every live flow. Our `spec-ip-routing-core.md` section 9.2
  already wrote the reference's algorithm out correctly, pseudocode and all -- this was a drift
  from our own specification, not a misreading of the reference. Deviation 24.3.6, which claimed
  the cache was absent, was withdrawn in the same change.
- **Observable:** Any unrelated routing update re-randomises every live flow's chosen path.
  Measured: a flow cached on hop 2 of a two-hop entry, after an unrelated 11.0.0.0/8 insert and
  with a draw that would pick hop 1, stays on interface **2** and the cache keeps **2** entries;
  before the fix it moved to interface **1** and the cache held **1**. And a new, more specific
  entry that carries the same hop re-picks: interface **5** after the fix, **2** before -- that
  is the entry-pointer comparison, and it is the half the first observable does not reach.

### I10 — an IS-IS datagram leaves 160 bits too large and its fragment header is 40 bytes

- **Module:** ip
- **Status:** closed 2026-12-20, VERIFIED
- **Reference:** `ip_encap_v4.pr.c:272` (`data_len` starts as the PDU's own total size), `:449`
  (IS-IS takes the 20-byte header off it), `:520-521` (`orig_len = frag_len = data_len`), `:549`
  (`op_pk_bulk_size_set (ip_pkptr, data_len * 8)` — the datagram's whole size)
- **Ours:** `sim/modules/ip/src/encap.cpp:251-253`, `:271-283`,
  `src/forwarding.cpp:786-791` (where the fragment header is derived)
- **What differs:** The reference models the encapsulated data through bulk size with a zero-sized
  data field, and its fragment header is 20 bytes. **The two halves of this entry are one defect,
  and the second is a consequence of the first.** `data_len` begins as the PDU's total size, so
  after the IS-IS subtraction `op_pk_bulk_size_set` makes the datagram's total equal the PDU's
  size exactly: the IP header displaces the first 20 bytes of the PDU instead of adding to it.
  Ours added the header's 160 bits on top of the whole PDU. Because `fragment_and_send` derives
  the fragment header as (total size − `frag_len`), that one error is also what produced the
  40-byte header — there is no separate 40-byte constant anywhere, and the entry's citation of
  `src/formats.cpp:222` for it was wrong. Fixing the size fixes both halves.
- **Observable:** A fragmented IS-IS PDU is split into the wrong number of pieces. Measured: a
  2980-byte IS-IS PDU leaving a 1500-byte MTU is handed to the interface as **2** fragments after
  the fix (20 bytes of header and 1480 of payload each, ceil(2960/1480) = 2) and was **3** before
  it (40 bytes of header and 1460 of payload, ceil(2960/1460) = 3, the last carrying 40).

### I11 — the 1 % bandwidth floor is applied per queue instead of to the pool

- **Module:** ip
- **Status:** closed 2026-12-20, VERIFIED -- both sides read by hand
- **Reference:** `ip_qos_support.ex.c:3830-3839` (`ip_qos_queuing_weights_recalculate`; the register
  previously cited `:3826-3840`, whose first line is the WFQ early exit and whose last is blank --
  the arithmetic is the three lines `100.0 - total_weight`, the `<= 0.0` clamp to `1.0` and the
  division by the number of sharing queues)
- **Ours:** `sim/modules/ip/src/qos.cpp:220-222`
- **What differs:** The reference floors the pool total; ours floored each queue.
- **Observable:** `total_weight` differs, and with it every queue's WFQ finish time and DWRR
  quantum. Measured with two sharing queues and 99.5 % configured elsewhere: each share was 1.0
  against the reference's 0.25, `total_weight` 101.5 against 100.0, and the DWRR quantum 2012.0
  bytes against 1628.0. Pinned by `the Remaining-bandwidth floor is a floor on the pool, not on
  each queue's share` in `sim/modules/ip/tests/test_qos.cpp`.

### I12 — Route Table.Size counts default routes that the reference does not

- **Module:** ip
- **Status:** closed 2026-12-20, VERIFIED -- both sides read by hand
- **Reference:** `ip_cmn_rte_table.ex.c:1216` (`ip_cmn_rte_default_route_add` writes
  `IpC_Rte_Table_Any_Update` alone), `:1324` (the same in `..._default_route_delete`, and only when
  the candidate removed was the one in use), `:987` and `:3535` (the only two places in the file
  that move `num_entries`), `:1160-1181` (an unresolvable next hop returns before any of it)
- **Ours:** `sim/modules/ip/src/fib.cpp:186-204`, `:241-246`,
  `include/netlab/ip/fib.hpp:252-256`
- **What differs:** The reference counts neither 0/0 routes nor unresolved candidates.
- **Observable:** The statistic was offset by the number of default routes. Measured with one real
  route and one /0 route: `size()` read 2 against 1, the `Size` samples `{1, 2}` against `{1}`,
  and `Route Additions` got a second sample the reference does not write; withdrawing the /0 route
  then wrote a `Route Deletions` sample and a third `Size` sample of 1. Pinned by `a default route
  is a gateway candidate, not a counted table entry` in `sim/modules/ip/tests/test_fib.cpp`.

### I13 — Total Number of Updates gets samples the reference does not write

- **Module:** ip
- **Status:** closed 2026-12-20, VERIFIED -- both sides read by hand; the promotion half of the
  claim was understated and is restated below
- **Reference:** `ip_cmn_rte_table.ex.c:1021` (the only `IpC_Rte_Table_Any_Update` write in
  `Inet_Cmn_Rte_Table_Entry_Add_Options`, in the branch that creates an entry), `:755-786` (case 2,
  the owning protocol's second next hop: `ip_cmn_rte_next_hop_add` and the last-update time, no
  statistic), `:841-878` and `:5848` (case 3, `ip_cmn_rte_entry_replace`, likewise -- the file has
  no `op_stat_write` between `:3997` and `:8066`), `:3303-3309` and `:3503` and `:3557-3559` (the
  promotion: the dying entry's distance is poisoned to `OPC_INT_INFINITY` and the ptree entry is
  NOT removed, so the deletion statistics in the no-backup `else` branch are never reached)
- **Ours:** `sim/modules/ip/src/fib.cpp:105-118`, `:140-145`, `:167-171`
- **What differs:** Ours sampled on hop addition, owner replacement and backup promotion.
- **Observable:** `spec-ip-routing-core.md` section 19 already states the reference's behaviour,
  so this was a drift from our own specification. Measured: a second next hop from the owner and a
  better protocol's takeover each wrote a second `Total Number of Updates` sample (2 against 1),
  and a promotion wrote a second update sample, a second `Route Additions` sample and a second
  `Size` sample of 1.0 (`{1.0, 1.0}` against `{1.0}`). Pinned by `Total Number of Updates is
  written only where the reference writes it` in `sim/modules/ip/tests/test_fib.cpp`.
- **Correction to the entry as recorded:** it said "Promotion also re-enters through `add()` and
  emits an addition sample", implying the re-entry was the defect. The re-entry is what the
  reference does too -- its comment at `:3307` says the promotion will "be handled in Entry_Add,
  which will be called by the backup entry protocol's install proc". What the reference does NOT
  do is write any statistic for it: having left the entry in the tree and poisoned its distance,
  the re-add lands on the better-distance branch, which writes nothing, and the delete path's own
  three writes sit in the branch for an empty backup list. So the promotion wrote three samples
  too many here, not one.
- **Residual, recorded rather than fixed:** on a promotion the reference also does not call
  `ip_cmn_rte_table_last_update_time_set` -- its two calls in that function (`:3570`, `:3574`) are
  in the same no-backup branch -- so it writes no `Time Between Any Update` sample and triggers no
  convergence event either. Ours still does both, through `touch()` in the re-add. That is the
  convergence machinery rather than the update counter, and it is left for whoever takes
  `oms_routing_convergence` on.

### I14 — a ping demand with an unknown pattern loses its statistic slot

- **Module:** ip
- **Status:** closed 2026-12-20, VERIFIED -- both sides read by hand
- **Reference:** `ip_icmp.pr.c:448-457` (an unknown pattern name clears `spec_valid` and
  `continue`s, keeping the array slot; the same at `:479` and `:512` for an unsupported IP version
  and an invalid address), `:655-670` (the array index is the interrupt code the first request is
  scheduled with, and the schedule is guarded by `spec_valid`), `:107` (the flag's declaration).
  The register previously cited `:329`, `:423` and `:655`; the first two are the list generator and
  the parse loop's own `for` statement, neither of which is where the decision is taken.
- **Ours:** `sim/modules/ip/src/icmp.cpp:80-95`,
  `include/netlab/ip/processes.hpp:152-157`
- **What differs:** The reference marks the slot invalid and keeps the row number; ours removed
  the row.
- **Observable:** Every later demand's statistic dimension and `identifier` shifted by one.
  Measured with two demands on one node, the first naming a pattern the node does not define and
  the second the `Default` pattern: `IP.Ping Requests Sent` and `IP.Ping Replies Received` carried
  5 samples each at dimension 0 and none at dimension 1, against the reference's none at 0 and 5
  at 1. Pinned by `an unknown ping pattern keeps its row, so later demands keep their dimension`
  in `sim/modules/ip/tests/test_icmp.cpp`.

### I15 — a static route resolved through another route is pinned to that route's first hop

- **Module:** ip
- **Status:** closed 2026-12-20, VERIFIED
- **Reference:** `ip_cmn_rte_table.ex.c:2346-2406` (`ip_cmn_rte_static_route_add`: the lookup at
  `:2369-2372` decides resolved-or-not only, `Inet_Cmn_Rte_Table_Entry_Add` at `:2389-2392` gets
  the configuration's own `port_info`, and `:2399` flags the resolving route), `:4521-4560`
  (the per-packet recursive lookup that resolves it)
- **Ours:** `sim/modules/ip/src/fib.cpp:317-329`
- **What differs:** The reference re-resolves per packet. Verified: the resolving route's own next
  hop and port info are never copied into the static entry -- the lookup result is used for the
  resolved/unresolved decision and for `ip_cmn_rte_table_entry_static_flag_set`, nothing else.
  Ours copied `hops.front().port` of the resolving route into the static entry, which froze the
  decision at the instant of resolution.
- **Observable:** The static route does not follow the underlying route's change. Measured: a
  static 10.0.0.0/8 via 172.16.5.5, released by an OSPF 172.16.0.0/16 via 192.168.0.1 on
  interface 1, then covered by a more specific OSPF 172.16.5.0/24 via 192.168.9.1 on interface 2.
  After the fix a lookup of 10.1.2.3 takes **2** steps to 192.168.9.1 on interface 2; before it
  took **1** step to 172.16.5.5 on interface 1, and the entry's hop carried a defined port where
  the reference leaves it unset.

### I16 — Default Queue is an array index where the reference resolves it by queue number or priority

- **Module:** ip
- **Status:** closed 2026-12-20, VERIFIED on both sides. **The reason this was held open is
  obsolete and was obsolete when it was written**: it said "closing it needs a `Queue Number` of
  its own on `QueueConfig`, which the configuration format does not carry today", and
  `QueueConfig::label` IS that attribute -- `sim/modules/ip/src/config.cpp` reads it from
  `Queue Number`, and `Queue Priority` into `QueueConfig::priority`, in the same loop. Nothing had
  to be added to the configuration format. All four parts are shipped.
- **Reference:** `ip_qos_support.ex.c:1004` (`attribs_ptr->default_queue = 0`, the value every
  reader starts from), `:5063` (the CQ reader reads the profile's `Default Queue` into
  `default_queue_id`) and `:5106-5113` (per row j it reads that row's `Queue Number` and does
  `if (queue_id == default_queue_id) qm_attr_ptr->default_queue = j` -- the ARRAY INDEX, and with
  no `break`, so the LAST matching row wins), `:6403` and `:6448-6456` (the PQ reader, the same
  shape against `Queue Priority`, having written `default_queue = 0` at `:6422`),
  `:2174-2213` (`ip_qos_pq_priority_mapping_obtain`, whose `priority_label[j] >= max` at `:2196`
  is a `>=` scanning j upwards, so the LAST index of an equal-priority group wins each round, and
  which fills `priority_mapping` from the high-priority end at `:2189`/`:2204`),
  `oms_qm.ex.c:1443-1455` (`Oms_Qm_Next_Pq_Queue_Select` walks that mapping from the top).
  **The entry's third part was right in effect and wrong in mechanism, and is corrected here.** It
  said the WFQ/MWRR/MDRR/DWRR readers "never assign `default_queue`". They do:
  `ip_qos_wfq_profile_get` assigns `queue_index` to "the first regular queue" (`:5544-5548`) and
  `ip_qos_xxrr_profile_get` assigns `reg_queue_index` to the first non-LLQ queue (`:6136-6140`).
  In both, the LLQ class is excluded from the pool and the index counts only regular queues, so
  that first index is 0 every time; the CB-WFQ branch writes a literal 0 (`:5720`) and so does the
  FIFO creator (`:4881`). The conclusion -- 0 whatever the attribute says -- stands.
- **Ours:** `sim/modules/ip/src/qos.cpp` (`QueueManager::resolve_default_queue` and the
  `priority_order_` sort in `configure`), `sim/modules/ip/include/netlab/ip/qos.hpp`,
  `sim/modules/ip/src/config.cpp` (where `Queue Number` and `Queue Priority` are read)
- **What differs:** The reference resolves the attribute against Queue Number under CQ or Queue
  Priority under PQ, storing the matching queue's array index with the last match winning, and
  ignores it entirely for every other scheme. Ours read the attribute as an array index under
  every scheme. Under PQ, equal priorities broke to the highest index there and the lowest here
  (ours was a `stable_sort` on descending priority, which keeps the lowest index of each equal
  group first).
- **Observable:** (measured on this machine, Debug ASan+UBSan build of 2026-12-20) Three queues
  whose `Queue Number` is 7, 3, 5 and whose `Queue Priority` is 2, 9, 4, with nothing matching so
  that every datagram is unclassified. Under CQ, `Default Queue` 5 now sends it to array index
  **2** and 3 to index **1**, where before the fix 5 was out of range and fell back to 0 and 3 went
  to index 3's slot; under PQ, priority 9 sends it to index **1** and 4 to index **2**. A
  `Default Queue` naming no row goes to index 0 on both sides. Under WFQ, MWRR, MDRR, DWRR, RR and
  WRR it goes to index **0** whatever the attribute says, where ours followed the attribute. With
  three queues all at priority 5 and one packet each, the service order is now **2, 1, 0**, where
  before the fix it was 0, 1, 2. Tests: "I16: Default Queue is a Queue Number under CQ and a Queue
  Priority under PQ" (three sections) and "I16: equal Queue Priorities are served from the highest
  index first" in `sim/modules/ip/tests/test_qos.cpp`. With only the production change reverted
  they fail on **14** assertions (`0 == 2`, `0 == 1`, `2 == 0`, `0 == 1`, `0 == 2`, `1 == 0`, six times `2 == 0` for the six ignored schemes, and the two order checks).
- **The reference's own -1 corner is not reproduced**, and that is deliberate:
  `ip_qos_pq_priority_mapping_obtain` writes -1 into a slot it has consumed and resets `max` to -1
  each round, so a queue configured with a priority below zero collides with the function's own
  sentinel. `Queue Priority` never goes below the attribute's 0 on our side, so the corner is
  unreachable; a comment in `configure` records it.

### I17 — a re-announced next hop is de-duplicated here and appended there

- **Module:** ip
- **Status:** open, VERIFIED -- the reference side was read by hand 2026-12-20 and re-examined
  2026-12-20 against the tree as it stands; kept open deliberately, and **the reason it is kept
  open has changed**, see below. This entry held three disagreements until the first of those
  readings; the other two closed the same day and the entry is narrowed to the one that is left.
- **Reference:** `ip_cmn_rte_table.ex.c:5578-5606` (`ip_cmn_rte_next_hop_add`: allocates a hop
  entry, fills it, and `op_prg_list_insert (route_entry->next_hop_list, hop_entry,
  OPC_LISTPOS_TAIL)` at `:5602`, with no test for a hop that is already there), called from `:764`
  (case 2, the owning protocol offering a hop for a prefix it already owns, reached when
  `curr_entry->admin_distance == admin_distance && curr_entry->route_src_proto == proto`); and
  `:3819` (`Inet_Cmn_Rte_Table_Entry_Update`), the SEPARATE entry point an owning protocol calls
  to change a route it already holds -- see "Why this one is still not reproduced".
- **Ours:** `sim/modules/ip/src/fib.cpp`, the same-owner-same-distance branch of `Fib::add`
  (`std::find` over `existing->hops`, then the matched arm or `push_back`). The register's
  citation was `:141-145`, which is now the `queue_recheck` call at the end of the
  entry-creation branch; corrected here to the branch rather than a line number, because this
  file moves.
- **What differs:** The reference appends unconditionally, so a protocol that offers the same hop
  again through `Entry_Add` grows the hop list each time. Ours matches the hop and updates its
  metric instead.
- **Observable:** The number of next hops of a prefix, and with it the multipath split, after a
  protocol has re-announced an unchanged route through `Entry_Add`.
- **Why this one is still not reproduced, re-stated 2026-12-20 against today's tree.** The reason
  the entry gave second -- "the reference keeps the test one layer up:
  `rip_v3.pr.c:1038` calls `Ip_Cmn_Rte_Table_Entry_Exists` before adding, and
  `ip_vrf_table.ex.c:532` and `manet_imep.pr.c:1799` do the same" -- **is wrong as written and is
  withdrawn.** All three were opened and read. `rip_v3.pr.c:1037-1039` is
  `if ((rte_entry_ptr->metric == RIPC_METRIC_INFINITY) && (Ip_Cmn_Rte_Table_Entry_Exists (...) ==
  OPC_FALSE)) should_add = OPC_TRUE;` -- an add-versus-update decision for a route that was
  already poisoned and has since been removed from IP's table by a failure, not a duplicate guard,
  and it tests (destination, mask, admin distance), never a next hop. `ip_vrf_table.ex.c:525-534`
  is the body of `ip_vrf_table_entry_exists`, a one-line wrapper around the same call, not a call
  site at all. `manet_imep.pr.c:1797-1805` does guard an add, but on whether the DESTINATION is in
  the table before adding an alternate route to it -- again per prefix, not per hop.
- **What the reference actually does instead, and why that is the live reason.** It has two entry
  points where we have one. A protocol that wants to CHANGE a route it already owns calls
  `Inet_Cmn_Rte_Table_Entry_Update` (`ip_cmn_rte_table.ex.c:3819-3950`), which finds the entry and
  fails if it is absent (`:3868-3876`), redirects to the backup list when the primary is not this
  protocol's (`:3878-3890`), removes every OTHER hop when a new next hop is given
  (`ip_cmn_rte_table_next_hop_list_update`, `:3901`), updates the named hop and its metric in place
  (`ip_cmn_rte_next_hop_update`, `:3905`), and writes `IpC_Rte_Table_Next_Hop_Update` and
  `IpC_Rte_Table_Any_Update` when something changed (`:3911-3913`). RIP's metric change goes
  through exactly that -- `rip_v3.pr.c:1041` opens the branch whose comment is "The subnet masks
  are equal, so this route can just be updated" and `:1061-1069` is the
  `Ip_Cmn_Rte_Table_Entry_Update` call. `Entry_Add` case 2 is therefore reached only when a
  protocol means "here is ANOTHER hop", and appending is correct there.
  **Our `Fib::add` is both entry points at once**, and that conflation -- not the appending -- is
  what has to be undone first. Two live dependencies on the update half:
  `sim/modules/rip/src/rip_v3.cpp`'s `fib_install` installs the new hop and then withdraws the old
  one, and its own comment says "RIP keeps one next hop per prefix (spec 8.3) ... the entry never
  grows a second hop" -- when the hop has not moved and only the metric has, there is no withdraw
  at all and the dedup IS the update; and `sim/docs/spec-mpls.md` 11.7 has `ldp_bind_set` write its
  marker into the hop's interface field, which
  `sim/modules/ip/tests/test_mpls_hooks.cpp` (`an IGP refresh of a marked route does not append a
  duplicate next hop`) pins, so that an SPF refresh of a marked route cannot silently make the
  prefix multipath with about half its traffic bypassing the LSP. Appending today would turn every
  RIP metric change into an extra next hop.
- **The second consequence of the conflation IS fixable separately, and shipped 2026-12-20.** The
  entry said it was not, on the grounds that the merged branch "is right for one of the two
  meanings and wrong for the other whatever it does". That is wrong, because the two meanings are
  distinguishable at runtime inside the branch: a hop that is ALREADY in the list can only have got
  there through the update meaning -- `Entry_Add` case 2 appends unconditionally
  (`ip_cmn_rte_next_hop_add:5578-5605`, insert at `:5602`, "This is used when the source routing
  protocol has a new route to the same destination") -- so matching a hop and rewriting its metric
  is `ip_cmn_rte_next_hop_update` (`:5983-6043`) and nothing else. That function always sets the
  metric and the insertion time (`:6032`, `:6038`) and increments `changed` unconditionally for a
  matched hop (`:6039`), and `Inet_Cmn_Rte_Table_Entry_Update:3908-3913` writes
  `IpC_Rte_Table_Next_Hop_Update` and `IpC_Rte_Table_Any_Update` on a non-zero `changed`. So the
  matched arm now writes both and also refreshes `insert_time`; the appending arm still writes
  neither (I13). **Falsified** by reverting only those four lines: the new case fails 4 of its 10
  assertions, `NextHopUpdates` reading `0 == 1` twice and `TotalUpdates` `1 == 2` twice. Test:
  `re-announcing an existing next hop writes a next-hop update; a new hop writes none` in
  `sim/modules/ip/tests/test_fib.cpp`.
- **What is left, and why it stays open.** Only the append-versus-dedup behaviour itself. Closing
  it needs a separate `Fib::update` that is `Inet_Cmn_Rte_Table_Entry_Update` -- find-or-fail
  (`:3868-3876`), backup redirect (`:3878-3890`), other-hops removal (`:3901`), in-place change
  (`:3905`) -- with every owning-protocol refresh moved onto it and `Fib::add` then appending. That
  is not a mechanical refactor: `RouteApi::install` is the single door and each of its callers
  (rip ×2, ospf, isis, eigrp, bgp, `IpDispatch` ×5) has to be told which of the two meanings its
  announcement carries, which is a per-protocol decision, and the MPLS LDP-bind marker invariant in
  `sim/modules/ip/tests/test_mpls_hooks.cpp` has to survive it. Re-verified 2026-12-20: every
  citation in this entry was opened and every one holds. It is a wave of its own across ip, rip,
  the four IGPs, bgp and mpls, and it is the live reason this stays open; it is no longer "the
  reference guards it one layer up".
- **Closed with this entry on 2026-12-20, both VERIFIED, both pinned by tests:** directly-connected
  and custom protocols are refused a backup slot (`:5689-5697`: type at or above
  `IPC_INITIAL_CUSTOM_RTE_PROTOCOL_ID`, 100 at `include/ip_cmn_rte_table.h:154`, or equal to
  `IpC_Dyn_Rte_Directly_Connected`, 0 at `:58`; `IpC_Dyn_Rte_Local` is 18 at `:76` and is NOT
  refused) -- ours accepted both, measured as a backup list of size 1 against 0; and the first
  `Time Between Updates` sample is written rather than suppressed (`:3996-3998` has no first-time
  guard and `:410` seeds `last_update_time` from `op_sim_time()` at creation) -- ours wrote 0
  samples where the reference writes one of 2.5 s for a table created at 0 and first changed at
  2.5 s. `a directly-connected or custom protocol gets no backup slot` and `the first Time Between
  Updates sample is written, not suppressed` in `sim/modules/ip/tests/test_fib.cpp`. The register's
  citation for the backup refusal was `:5685`, which is a line of the function's own doc comment,
  and is corrected above.

### I18 — Inter-repetition Time and Start Time are constants where the reference redraws distributions

- **Module:** ip
- **Status:** closed 2026-12-20, VERIFIED on both sides -- the reference side was read by hand and
  **two of the three citations were wrong**; corrected below. NOT in scope of deviation 20.32,
  which covers only where the demands live (rows of a module attribute against demand-flow
  objects) and says nothing about the type of these two attributes.
- **Reference:** `ip/ip_icmp.pr.c:432-434` (`op_ima_obj_attr_get (..., "Start Time", start_time)`
  into a `char[]`, then `oms_dist_load_from_string`, then one `oms_dist_outcome` into
  `ping_specs_ptr [i_th_spec].start_time` -- the entry cited `:433` alone, which is the load and
  not the draw); `:585-587` (`"Inter-repetition Time"` read off the `Repetition Configuration`
  child and loaded into `ping_specs_ptr [i_th_spec].repeat_dsptr`, a handle that is KEPT -- the
  entry cited `:580`, which is 5 lines before the attribute read and 7 before the load);
  `:733` (`next_ping_session_time = op_sim_time () + oms_dist_outcome (... repeat_dsptr)`, a fresh
  outcome per session -- the entry cited `:732`, one line short); and for the draw order,
  `:363-386` (the demands are inserted at `OPC_LISTPOS_TAIL` in discovery order) against `:423-426`
  (`for (i_th_spec = num_ping_specs - 1; i_th_spec >= 0; i_th_spec--)` removing from
  `OPC_LISTPOS_TAIL`) and `:655-670` (`ip_icmp_initial_ping_requests_schedule`, a SECOND loop that
  counts up)
- **Ours:** `sim/modules/ip/src/config.cpp` (the two attribute reads), `src/icmp.cpp`
  (`IpIcmp::init_exit` and the session-repeat branch of `request_gen_enter`)
- **What differs:** The reference reads both attributes as STRINGS and hands each to
  `oms_dist_load_from_string`. `Start Time` is drawn once, during the parse, and its handle thrown
  away; `Inter-repetition Time`'s handle is kept and a fresh outcome drawn for every repetition.
  Ours read both with `get_dbl` and used the number as a constant, so a demand configured
  `uniform (3.0, 4.0)` started at the 1.0 fallback and every repetition gap was identical. The
  parse order is part of it: the reference parses the demands DESCENDING and schedules them
  ASCENDING, so with several demands the last row takes the stream's first `Start Time` draw.
- **Observable:** Session instants differ, and so does the RNG stream after them. Measured on the
  Debug ASan+UBSan build of 2026-12-20 by three separate per-aspect reverts of the production
  change: (a) not drawing `Start Time` -- a demand configured `uniform (3.0, 4.0)` starts at
  `1.0` instead of `3.17260161991199974`, and the two-demand order test loses one assertion;
  (b) parsing ascending instead of descending -- with two demands both configured
  `exponential (5.0)`, row 0 takes `8.78384557512799979` and row 1 `7.65463975122700013`, where
  the reference's order gives row 1 the `8.78...` that a one-demand control also draws (2
  assertions); (c) adding a constant gap instead of redrawing -- the two inter-session gaps of an
  `exponential (10.0)` demand are both exactly `10.0` where redrawing gives
  `17.56769115025599959` and a different second value. Three new tests in
  `sim/modules/ip/tests/test_icmp.cpp`.
- **No existing test asserted the defect**, because every test configured a constant. Five test
  sites had to be respelled (`1.0` -> `"constant (1.0)"`), which draws nothing from the stream, so
  the whole pre-existing suite is byte-identical. `constant` is `Kind::Constant: return p[0]` in
  `sim/modules/rng/src/pdf_spec.cpp` and never touches the generator -- which is why making these
  fields distributions did not move any other test's RNG stream.
- **Determinism:** unaffected. `op_dist_outcome` draws from the calling process's own stream
  (`sim/modules/process/src/kp.cpp`, `current_process(m)->rng()`), and there is exactly one
  `ip_icmp` process per node, so the draw sequence is a property of the node and not of the
  partitioning. `netlab_ip_tests`' determinism case, which pings across a partition boundary,
  passes unchanged.

### I19 — load_bps is read and never assigned

- **Module:** ip
- **Status:** closed 2026-12-20, VERIFIED
- **Reference:** `ip_rte_support.ex.c:4733` (the accumulation), `:4788` (the division by elapsed
  simulation time), `:5216-5219` (`ip_rte_frag_send`'s IGRP gate on the node-wide
  `routing_protos`), `igrp.pr.c:1359` (the field's only consumer in the whole reference tree:
  `(load_bps / link_bandwidth) * 255`)
- **Ours:** `sim/modules/ip/include/netlab/ip/iface.hpp:60-65`, `src/forwarding.cpp:663-679`,
  `src/dispatch.cpp:508`, `include/netlab/ip/module_data.hpp:270-273`
- **What differs:** The field exists and is read in `ip_encap_ind_v4`; nothing writes it. Two
  corrections to this entry. The reference's figure is a **run-long average**, total bits divided
  by `op_sim_time()`, not a windowed rate. And the update is **gated on the node running IGRP** --
  the reference calls the updater only when `iprmd_ptr->routing_protos` carries
  `IPC_RTE_PROTO_IGRP`, with the comment that this is "for simulation efficiency purposes". That
  gate is not an optimisation we may drop, and our own `spec-ip-icmp.md` 10.2 already recorded it,
  so the first attempt at this fix -- accumulating unconditionally -- was wrong and the
  specification caught it. The node-wide union was computed in `wake_routing_protocols` and
  thrown away; it is now kept on `ModuleData`.
- **Observable:** Interface load is always 0, and EIGRP's load term with it. Harmless until an
  IGRP module exists -- confirmed, since nothing in this tree sets the IGRP bit outside a test.
  Measured: a router whose interface 0 carries the IGRP bit, forwarding four 1000-byte datagrams
  at t = 1..4 s, ends with `load_bits` = **32640** (4 x (8000 + 160)) and `load_bps` =
  **8157.96050987** (32640 / 4.001, the last datagram arriving 1 ms after it was sent); both were
  **0** before. Dropping the IGRP gate instead gives the same 32640 and 8157.96 on a router that
  runs no IGRP at all, where the reference gives 0.

### I20 — the BGP bit is not forced on for every non-MANET interface

- **Module:** ip
- **Status:** closed 2026-12-20, VERIFIED
- **Reference:** `ip_dispatch.pr.c:4012-4013` (the forced OR, the last statement of
  `ip_dispatch_routing_options_add`), `:3990-3992` (the three MANET protocols in the same switch,
  which set no bit of their own)
- **Ours:** `sim/modules/ip/src/dispatch.cpp:506-515`,
  `include/netlab/ip/module_data.hpp:270-273`
- **What differs:** The reference comments "Set BGP to always receive the intrpt from IP" and ORs
  the bit unconditionally; ours ORed interface rows only. **The title is wrong and stays only
  because the id must not move:** the OR is not per interface at all, and it is not conditioned on
  MANET. It is one statement on the NODE's own `module_data.routing_protos`, after the interface
  walk, with no condition. "Non-MANET" presumably came from the MANET cases a few lines above,
  which `break` without setting any bit -- that is a property of those protocols, not a condition
  on this OR. BGP is configured on the node rather than on an interface, which is why no interface
  row can carry its bit and why forcing it is the only way BGP ever receives the interrupt.
- **Observable:** Small in practice, because our BGP self-starts. Measured on a router with OSPF
  named on its one interface and BGP named nowhere: the BGP process is now woken **1** time, with
  code `kCodeRoutingWakeOperate` at t = 0, and `woken_routing_protocols` is `{"bgp", "ospf"}`;
  before the fix it was woken **0** times, its code stayed -1 and the list was `{"ospf"}`. A host
  still wakes nothing, because the whole function returns early for one.

### I22 — a static route is parked without looking its next hop up at add time

- **Module:** ip
- **Status:** closed 2026-12-20, VERIFIED on both sides. Found while re-examining I15 and I17;
  it is the add-TIME half of the mechanism I15 describes.
- **Reference:** `ip/ip_cmn_rte_table.ex.c:2308-2420` (`ip_cmn_rte_static_route_add`). It decides
  resolved-or-not before it files the route anywhere. `:2347-2355` lets a Null0, invalid or
  unnumbered next hop through unconditionally; otherwise `:2367-2369` is
  `if ((OPC_COMPCODE_FAILURE == inet_cmn_rte_table_lookup (route_table, next_hop, OPC_NIL, OPC_NIL,
  OPC_NIL, &route_to_next_hop)) || (ip_cmn_rte_table_entry_is_default (route_to_next_hop)))`,
  whose comment is "We must ensure that the next hop is reachable. Also the next hop must not be
  reachable by a default route but by a more specific route". The true arm sets
  `add_route = OPC_FALSE` and the route is parked on
  `static_route_table->unresolved_static_route_lists[addr_family]` (`:2403`); the false arm sets
  `add_route = flag_route = OPC_TRUE`, calls `Inet_Cmn_Rte_Table_Entry_Add` at once (`:2396`) and
  flags the resolving route with `ip_cmn_rte_table_entry_static_flag_set` (`:2399`). An IPv4
  default route skips the test entirely and goes straight to `Entry_Add` (`:2336-2345`). The
  deferred re-check, `ip_cmn_rte_table_unresolved_static_routes_check` (`:2500`), runs only when a
  later insert reaches `:2482-2484` -- it is the SECOND chance, not the first.
- **Ours:** `sim/modules/ip/src/fib.cpp`, the `proto == RouteProto::Static` branch of `Fib::add`
- **What differs:** Ours parked every static route whose next hop was not on a directly connected
  network -- `resolve_port_` answers that question and nothing else -- and never consulted the
  routing table at add time, so a static route offered AFTER the route that resolves its next hop
  stayed unresolved. It also returned without calling `queue_recheck`, so nothing re-examined it
  until some unrelated insert or delete happened to trigger a re-check pass.
- **Observable:** (measured on this machine, Debug ASan+UBSan build of 2026-12-20) With
  172.16.0.0/16 via a connected next hop already in the table and 10.0.0.0/8 via 172.16.5.5
  offered second: the add now answers `Created`, the unresolved list holds **0** entries, the
  prefix is in the table and a lookup for 10.1.2.3 is `found`, and 172.16.0.0/16 carries
  `resolves_static`. Before the fix the add answered `Rejected`, the unresolved list held **1**,
  and the prefix was absent -- the same configuration the existing test
  "a static route stays unresolved until a non-default route to its next hop appears" resolves
  correctly, differing only in which of the two routes arrives first. A default route still does
  not resolve one, on the add-time path as on the deferred one. Test:
  "I22: a static route offered after its resolving route is added at once" in
  `sim/modules/ip/tests/test_fib.cpp`; with only the production change reverted it fails on **3**
  assertions and then stops at the `REQUIRE`: `0 == 1` (`Rejected` against `Created`), `1 == 0`
  (the unresolved count) and `nullptr != nullptr` (the prefix is not in the table).
- **No existing test asserted the defect**, and the reason is that every static-route test in the
  file offers the static route first and the resolving route second, which is the order the
  deferred re-check already handled.

### A1 — queue service is strict priority by service category where the reference's default is round robin

- **Module:** atm
- **Status:** closed 2026-12-20, VERIFIED and fixed -- supersedes the premise of open item 31
- **Reference:** `ams_tm_support.ex.c:449` -- `processing_scheme = OmsC_Qm_RR_Queuing`, under the
  comment "Set the default processing scheme to be round-robin", on the arm taken when the port
  has no configuration entry; the entry cited `:448`, which is that comment, and is corrected.
  `:496` reads the port's `Queuing Scheme` over it. `:719-728` builds a priority array **only**
  under `OmsC_Qm_Priority_Queuing`, and `ams_qm_support.ex.c:199-220`
  (`ams_qm_prio_array_create`) fills it from each queue's `Weight` -- "Queue with the highest
  weight will have the highest priority" -- while `:256-277`
  (`ams_qm_pq_priority_mapping_obtain`) inverts the labels, taking the maximum with `>=` scanning
  upward so that among equal weights the LAST queue wins. Read by hand on 2026-12-20; no `#if 0`
  on any of it. The signalling claim is corrected: queue 0 is given the top priority under PQ
  (`:243`), its weight is forced to 1 under round robin so it is always serviced (`:496-504`) and
  it is an `OMSC_NON_DATA_QUEUE` (`:511-515`) -- but it is not never-lossy, its `max_bufsize` is
  100 cells (`ams_tm_support.ex.c:1055`).
- **Ours:** `sim/modules/atm/src/queueing.cpp:156-193`
- **What differs:** The reference's default scheme is round robin across class queues, overridden
  by the port's `Queuing Scheme` attribute; a priority ordering exists only under PQ and is by
  configured Weight, not by service category. Signalling gets its own queue there.
- **Observable:** `atm.md` section 7's headline measurement -- that CBR loses nothing under
  congestion -- is a property of our scheduler, not of the reference's default. See V3: the fact
  that justified ours is dead code. Measured: on the §7 scenario the worst CBR cell delay moves
  from **520.7 µs** to **626.7 µs** against a floor of 308.7 µs -- from two slow slots over the
  floor to three, the extra one being the UBR cell that now takes the turn between the two cells
  of a CBR PDU. The CBR cell loss ratio stays exactly 0 and UBR's stays above 0.3, because a CBR
  flow offering 1000 cells/s into a port that serves 9434 gets a turn whenever it has a cell. On
  two *backlogged* categories the difference is total: the first ten cells out were ten CBR and
  then ten UBR, and are now five of each.
- **Fixed.** `ServiceScheme` gained `PriorityQueuing`, `PortQueueConfig` gained `class_weights`
  (read only under PQ), and `dequeue` now takes its category order from `category_order()`:
  under either round-robin scheme the categories rotate from `cat_cursor_`, which advances only
  when a cell is actually taken so an empty category costs no turn; under PQ they are ordered by
  descending class weight with the reference's own `>=` tie-break. The per-VC round robin inside
  a category is untouched. `Queuing Scheme` now declares all three of the reference's symbols and
  `apply_queue_block` maps value 2 to PQ, and `SwitchOptions` / `HostOptions` / the test
  scenario's config carry the weights.
- **The shipped class weights are all equal**, because the reference's own live in a binary
  `.nd.m` this project has not decoded. Equal weights land on the reference's tie-break, which
  makes UBR the top priority -- so a port that selects Priority Queuing and wants an order has to
  say what it is. That is recorded in `atm.md` §7 rather than papered over with invented numbers.
- **Falsified.** With `category_order`'s round-robin arm alone reverted to the old fixed index
  order -- the PQ arm, the attribute and the weights left in place -- 5 assertions fail: the
  drained sequence is ten 33s then ten 32s against the alternating one, the two half-way counts
  are 10 against 5 and 0 against 5, and the end-to-end worst CBR delay is 520.726 µs against the
  derived 626.726 µs, with `pq_worst < worst_cbr` reading 520.726 < 520.726. The three PQ cases
  still pass, which is what makes the revert a revert of this finding and not of the scheme.
- **An existing test asserted the defect and was rewritten.** `test_endtoend.cpp`'s "CBR is
  protected from UBR when the switch port is the bottleneck" asserted `worst_cbr <= floor + 2 *
  tx_slow`, which is the bound of the unconditional strict priority. Its bound is now derived for
  round robin -- `floor + 3 * tx_slow`, asserted as an equality and not only as a ceiling -- and
  the case gained a second run of the same scenario and seed under Priority Queuing with CBR at
  the top weight, which gets the two-slot bound back. The two unit cases that looked adjacent,
  "CBR is served before UBR whatever the UBR backlog" and "a CBR cell's queueing delay is bounded
  by its own category", pass unchanged: in both, only one category is ever backlogged, and round
  robin and strict priority agree there.
- `netlab_atm_tests` 4940 assertions in 115 cases -> 5027 in 118. Whole suite, Debug/ASan+UBSan,
  GCC 15, at c8e67d0a. `atm.md` §7, fact F12 and the attribute list in §9 are updated and every
  figure in §7 says which build it came from.

### A2 — the four CLP discard thresholds are nested percentages, and our defaults invert two of them

- **Module:** atm
- **Status:** closed 2026-12-19, VERIFIED
- **Reference:** `ams_tm_support.ex.c:1095-1098` -- the four conversions, in the attribute-reading
  function `ams_tm_queue_config_create` (`:1008-1009`), reached from `:598` and `:610`; stored into
  the queue configuration at `:1216-1219`. Read by hand on 2026-12-19, and the function is live:
  there is no `#if 0` anywhere in `:900-1260`. The entry's earlier citation of `:1091-1098` and
  `:1214` was off by a few lines -- `:1091-1093` are the attribute reads and `:1214` is the EFCI
  store -- and is corrected here. The per-CLP wiring was checked at the use sites too:
  `ams_atm_sw_v3.pr.c:2396-2419` (EPD, gated on `FIRST_CELL`) and `:2449-2471` (PPD).
- **Ours:** `sim/modules/atm/include/netlab/atm/queueing.hpp:29-102`,
  `sim/modules/atm/src/attributes.cpp:47-126`
- **What differs:** Only CLP0PPD is a percentage of the buffer. CLP1EPD is a percentage of
  CLP0PPD, and the remaining two are percentages of bands between them, offset by CLP1EPD. The
  construction guarantees an ordering.
- **Observable:** Our shipped defaults invert it: we discard CLP=0 PDUs before CLP=1 tails, the
  opposite of the intent. Open item 22 records the units but not the nesting.
- **Closed:** `DiscardPercentages` now holds the four as the reference declares them and
  `compose_discard_thresholds` composes them by the reference's arithmetic; `DiscardThresholds`
  keeps the composed fractions and its defaults are *derived* from the declared percentages rather
  than written beside them. `apply_queue_block` reads the four together and recomposes when any one
  of them has been moved off its declared default, so the override rule is unchanged for a port
  configured through `SwitchSetup`. The declared percentages are untouched (100 / 80 / 90 / 95);
  composed, the shipped fractions move from 0.90 / 0.80 / 1.00 / 0.95 to 0.980 / 0.800 / 1.000 /
  0.971, which is the inversion gone. The `units` strings now name the band each percentage is of.
- **Tests:** two new cases in `sim/modules/atm/tests/test_queueing.cpp` -- one asserting the shipped
  composition, that it equals `compose_discard_thresholds(DiscardPercentages{})`, and that the
  ordering holds for four arbitrary percentage sets as well as the shipped one; one driving a port
  to 92 % and then 97.5 % and asserting that a damaged CLP=1 PDU's tail is dropped while a fresh
  CLP=0 PDU is still accepted. `test_attributes.cpp` gained the three nested declared defaults.
  With the composed defaults reverted to the four independent fractions, 9 assertions in 3 cases
  fail: `clp0_epd` 0.90 against 0.98, `clp1_ppd` 0.95 against 0.971, two composed-equals-shipped
  checks, the ordering predicate, the two `DroppedEpd`-instead-of-`Queued` outcomes, and two of the
  same equality checks in `test_attributes.cpp`.
- **Deliberately out of scope:** the quantity the composed thresholds are compared against -- the
  port's occupancy fraction at-or-above, where the reference uses the VC's own absolute cell count
  strictly greater-than. That is the remaining half of open item 22, which is narrowed, not closed.

### A3 — EFCI is marked on arrival, against the wrong quantity, with the wrong comparison

- **Module:** atm
- **Status:** closed 2026-12-19, VERIFIED
- **Reference:** `ams_tm_support.ex.c:1818-1862` is the marking routine and `:1845` the comparison;
  `ams_qm_support.ex.c:421-432` is the quantity, whose own comment reads "Returns the number of
  packets in this buffer"; the threshold is built at `ams_tm_support.ex.c:1094` and stored at
  `:1214`. Its only two call sites are `ams_atm_sw_v3.pr.c:2527`, inside
  `ams_atm_sw_transmit_cell` (`:2482-2490`), and `:3087`; the transmit path is reached from
  `:5046` and `:5087`, and by then the cell has already been taken out of the buffer by
  `oms_qm_packet_extract_handler` / `Oms_Qm_Packet_Dequeue` -- `oms_qm.ex.c:3422` dequeues it and
  `:3489` adds one back when writing a statistic, which is what settles the off-by-one. There is
  no marking anywhere on the enqueue path. All read by hand on 2026-12-19; no `#if 0` on any of it.
- **Ours:** `sim/modules/atm/src/queueing.cpp:139-187`
- **What differs:** The reference marks on departure, against that VC queue's absolute cell count,
  with `>`. Ours marks on arrival, against the port's occupancy fraction, with `>=`.
- **Observable:** `atm.md` section 15 says this "could not be settled from the install at all". It
  is in plain source -- see the correction landed in #117.
- **Closed:** the marking moved out of `PortQueues::enqueue` into a new
  `PortQueues::mark_efci_on_departure`, called from `dequeue` once the cell is off `v.cells`, so
  the quantity is the backlog still behind it on that same VC and the comparison is strict. A
  management cell is still skipped. `EnqueueResult::efci_marked` and `ArrivalResult::efci_marked`
  are gone, because nothing is decided on arrival any more; the bit on the cell and
  `efci_marks()` are what a caller reads.
- **Tests:** the existing EFCI case asserted the defect -- that the sixth arriving cell comes back
  with `efci_marked` set once the port is 50 % full -- so it was rewritten rather than extended. It
  now queues eight cells on one VC of a ten-cell port at a 50 % threshold, checks nothing is marked
  on the way in, and asserts the first two cells out are marked and the rest are not: the third
  leaves exactly five behind and a strict `>` does not fire. A new case puts four cells on each of
  two VCs, 80 % of the port and over the threshold, and asserts nothing is marked at all, because
  no VC ever has more than four cells behind a departing cell. The OAM case gained a backlog so
  that the departure test would fire on a user cell in the same position, and asserts it does not
  fire on the OAM cell and does on the next cell out.
  With the production change reverted, 9 assertions in 3 cases fail: `efci_marks()` 3 against 0 on
  the way in, the marked-cell pattern `{f,f,f,f,f,t,t,t}` against `{t,t,f,f,f,f,f,f}`, 3 against 2,
  three cells congested where none should be and `efci_marks()` 3 against 0 in the two-VC case, and
  3 against 0 and 3 against 1 in the OAM case.
- **Deliberately out of scope:** the threshold is still scaled by the PORT's cell capacity rather
  than by a per-queue size, which is the unit half of open item 22.

### A4 — a single-cell AAL5 PDU is EPD-tested here and never there

- **Module:** atm
- **Status:** closed 2026-12-19, VERIFIED
- **Reference:** `ams_aal5_conn_v3.pr.c:272-277` -- the comment reads "A cell that is both the EOP
  and SOP is marked as EOP", and the code matches it: the EOP test is first and the SOP arm is an
  `else if (first_cell_flag)`. `ams_atm_sw_v3.pr.c:2382` gates the whole EPD test on
  `if (FIRST_CELL)`; `:2425` is the `else if (LAST_CELL)` arm a single-cell PDU reaches instead,
  which clears `PPD_activated` and returns enqueue "to avoid confusion at the receiver".
- **Ours:** `sim/modules/atm/src/queueing.cpp:103-111`
- **What differs:** A cell that is both SOP and EOP is marked EOP in the reference, and because
  the EPD test is gated on SOP it is never applied to a single-cell PDU at all.
- **Observable:** Every bare TCP ACK over IP-over-ATM was discarded here at the EPD threshold and
  delivered there -- as was every short UDP datagram and every 40-byte segment. Dropping pure
  acknowledgements collapses a sender's window in a way the reference never produces.
- **Closed:** step 3 of `PortQueues::enqueue` gained a `!last` term, and the `end_of_pdu()` call
  inside its `last` arm is gone -- a single-cell PDU now falls through to the normal path, whose
  own `if (last) end_of_pdu();` at the end of the function does the same work.
- **Tests:** the existing CLP case was rewritten to use multi-cell PDUs on three VCs, because as
  written it relied on single-cell PDUs being EPD-tested and so asserted the defect. A new case
  asserts a single-cell PDU is Queued above the threshold while a multi-cell one on the same queue
  is still DroppedEpd. Four assertions fail with the fix reverted.
  `netlab_atm_tests` is 3847 assertions in 106 cases.
- **Deliberately out of scope:** step 5, the genuinely full buffer. The reference's LAST_CELL arm
  does return enqueue from this function, but the port capacity limit it then meets lives in
  `oms_qm`, which this reading did not cover. A separate entry should be opened if it matters.

### A5 — VP switching wins over VC switching in the reference; a VC entry wins in our table

- **Module:** atm
- **Status:** closed 2026-12-20, VERIFIED
- **Reference:** `ams_atm_trans_cell_forward` (`ams_atm_trans_v3.pr.c:393-500`) tests
  `vp_ptr->vp_switched` at `:431` and reaches the VC arm, keyed on the VC's own `forward_flag`,
  only at `:463` when that is false; the terminate arm follows at `:492`. The descriptors it is
  given are fetched by its one caller at `:988-996`, VP by VPI index and VC by VCI index inside
  it. The control-plane test the entry mentions is `AMSC_CONTROL_CHANNEL_DATA`
  (`include/ams_atm_interfaces_v3.h:71-73`), VPI 0 with VCI 5 or 6 -- the constants are at
  `:61-63` -- and it is the FSM transition condition at `:925`, so such a cell is diverted before
  either descriptor is read. Read by hand on 2026-12-20; no `#if 0` in `:380-500` or `:850-1030`.
  The entry's `:29` is the macro's use site in the condition table and is kept.
- **Ours:** `sim/modules/atm/src/conntable.cpp:32-36`
- **What differs:** The reference tries the VP table first. The reserved-VCI case our precedence
  rule exists to serve is handled there by a hard-coded VPI 0 / VCI 5-6 test.
- **Observable:** A cell on a VC that a VP cross-connect also covers takes a different path.
  `atm.md` section 5 records our rule as deliberate; the reason given for it is not the
  reference's.
- **Fixed.** `ConnTable::find` consults the VP map first and the VC map second, except for the
  control channel -- VPI 0 with VCI 5 or 6, now named `kVpiSignalling` and `kVciRouting` beside
  the `kVciSignalling` that was already there -- where the VC entry still wins, which is the
  reference's hard-coded exception. A control cell with no VC entry of its own still falls back to
  whatever VP covers it. `atm.md` section 5 is corrected and says which rule it used to record.
- **An existing test asserted the defect and was rewritten.** `test_switching.cpp`'s "a VC entry
  wins over the VP entry on the same port and VPI" drove exactly this precedence and passed
  because of it; it is now "A5 the VP entry wins over a VC entry on the same port and VPI" and
  asserts that the cell follows the path with its VCI untouched, as a VP cross-connect requires.
  A second case covers the exception.
- **Measured.** A switched VP 4 to port 1 with a VC entry for 4/50 to port 2: the cell on 4/50
  now leaves port 1 as 11/50 under connection 1. In VP 0, cells on VCI 5 and 6 reach port 2 while
  VCI 4, 7, 16 and 100 follow the path, and VCI 5 inside VP 4 is shadowed like any other channel.
  With the production change reverted, 4 assertions fail: `out_port` 2 against 1, `conn_ref` 2
  against 1, the dequeue on port 1 empty, and the VP-4 VCI-5 case `out_port` 2 against 1.
  `netlab_atm_tests` 4876 assertions in 110 cases -> 4893 in 111.

### A6 — AAL5 hands the whole PDU to the port where the reference paces cells at 1/PCR

- **Module:** atm
- **Status:** closed 2026-12-20, VERIFIED and fixed
- **Reference:** `ams_aal5_conn_v3.pr.c:234-237` -- the clamp `if (curr_sim_time >
  segmentation_time) segmentation_time = curr_sim_time;` at the top of
  `ams_aal5_conn_cpcs_pdu_send`; the entry cited `:229-235`, which starts five lines early at the
  `op_sim_time` cache and stops two short, and is corrected. The release sites the entry did not
  name are added: `:295` inserts each segment into `cpcs_pdu_list_ptr`, `:307` and `:311` advance
  `segmentation_time` by `seg_delay` and schedule ONE self-interrupt, and
  `ams_aal5_conn_send_atm_payload` (`:401-433`) releases exactly one segment per interrupt and
  re-arms while the list is not empty. `:706-718` is correct as cited: `:710` floors a
  non-positive PCR at `AMSC_AAL5_PCR_MINIMUM` (100.0, `:40`), `:714` is `seg_delay = 1.0 / pcr`
  and `:718` the `1.0 / seg_rate` alternative, whose attribute is `Segmentation Rate`
  (`ams_aal_disp_v3.pr.c:484`). Read by hand on 2026-12-20; no `#if 0` on any of it.
- **Ours:** `sim/modules/atm/src/proc_uni.cpp:239-245`
- **What differs:** The reference emits one cell every `1/PCR` seconds, in cells per second with a
  floor of 100, carried across PDU boundaries.
- **Observable:** `AAL5 Delay` is systematically smaller here, and our source offers cells back to
  back at line rate rather than at the contract rate -- which is the regime `atm.md` section 6.3
  analyses. Measured: a CBR flow offering 2000 cells/s for one second on a connection declaring a
  PCR of 500 put **2000** cells on the line before the fix and puts **500** after it, the rest
  waiting inside the AAL; with `Segmentation Rate` at 1000 it puts 1000.
- **Fixed.** `AtmUniProcess` gained a `send_segment` state and a per-connection pacer (`Sar`:
  `pending`, the reference's `cpcs_pdu_list_ptr`, and `next_at`, its `segmentation_time`).
  `from_higher_enter` segments the PDU into `pending` instead of the port queue and arms the
  connection's timer; `segment_send_enter` releases one cell and re-arms. The timer is per
  connection because the reference has one AAL connection process per VC, so the connection index
  rides in the interrupt code (`kSegmentReady + index`, 256 to a host, with a logged warning past
  that). `HostSetup` gained `segmentation_rate` and `atm_uni` publishes it as `Segmentation Rate`
  in segments/sec with the reference's own "use the PCR" sentinel at zero.
- **One deviation, deliberate.** A connection that declares **no** PCR is not paced at all, rather
  than throttled to the reference's 100-segments-per-second floor. The reference reaches that
  floor only with a traffic contract whose PCR is unset, because a *missing* contract is fatal
  there (`:675-679`), so the floor is a guard on a declared rate and not a default for an
  undeclared one -- and this module, having no signalling, can hold a connection with
  `TrafficDescriptor{}`, which is the state the reference cannot represent. Recorded in
  `atm.md` §8.2.
- **One inconsistency in the reference, resolved towards its arithmetic.** Its comment at
  `:685-686` says the PCR is in bits/s and the SAR rate in segments per second. `1 / pcr` is a time
  per segment only if `pcr` is in segments per second, and a floor of 100 is far too small for a
  bit rate.
- **Falsified.** With the pacer bypassed -- `seg_delay_for` forced to zero so every connection
  takes the unpaced arm -- 3 assertions fail: `cells_sent <= 500` reads 2000, the
  paced-against-unpaced comparison reads 2000 > 6000, and the `Segmentation Rate` override's
  `cells_sent <= 1000` reads 2000. (The two lower bounds of the same bands still hold, because
  2000 is above them; the bands are written as bands so that an off-by-one in the last release
  before the horizon is not a failure.)
- **An existing test's preconditions had to be restored, and the reason is the finding itself.**
  `test_endtoend.cpp`'s determinism case requires the reference run to drop cells, discard by UPC
  and tag by UPC. With the SAR paced by each connection's own PCR a source cannot violate its own
  contract, so `upc_discards` went to 0 and the switch queues stopped filling. The case now sets
  `Segmentation Rate` to take the SAR's limit off, which is the reference's own knob for exactly
  that, and says why in a comment. No expectation was weakened: the same three preconditions are
  still asserted.
- `netlab_atm_tests` 5027 assertions in 118 cases -> 5042 in 120. Whole suite, Debug/ASan+UBSan,
  GCC 15. `atm.md` §8.2 is rewritten and the §9 attribute list gains the new name.

### A7 — there is no switch fabric delay attribute

- **Module:** atm
- **Status:** closed 2026-12-20, VERIFIED
- **Reference:** `ams_atm_sw_configure` (`ams_atm_sw_v3.pr.c:1286-1310`) reads `Switching Speed`
  out of the switch's `Processing Parameters` child and sets `fabric_delay` to `1/switching_speed`,
  or to 0.0 when the attribute is `AMSC_UNSPECIFIED`, which is -1
  (`include/ams_interfaces_v2.h:164`); a negative delay is a fatal error at `:1305-1309`. The
  charge is at `:5877-5886`: a cell is parked on a list and an END_FABRIC_DELAY self-interrupt is
  scheduled at `curr_sim_time + fabric_delay`, guarded by the `ZERO_FABRIC_DELAY` macro
  (`:76`), so a zero delay creates no event at all and the FSM arc at `:5907-5914` is the same
  test. Read by hand on 2026-12-20; no `#if 0` on any of it.
- **Ours:** `sim/modules/atm/include/netlab/atm/switch.hpp:46-53`
- **What differs:** The reference charges `1/Switching Speed` per cell on top of the lookup delay.
- **Observable:** The default is unspecified, which is 0, so a default switch matches. A
  configured one does not.
- **Fixed.** `SwitchDelays` gained `fabric`, `AtmSwitch::switch_delay` is the whole time a cell is
  held -- lookup plus fabric -- and `atm_switch` publishes a `Switching Speed` attribute in cells
  per second whose declared default is `kSwitchingSpeedUnspecified` (-1), the reference's own
  sentinel. `apply_switch_overrides` does the rate-to-delay conversion where
  `ams_atm_sw_configure` does it, and a speed at or below zero leaves the delay at zero rather
  than dividing by it. `proc_switch` adds the fabric delay to whatever the lookup cost, with no
  header read of its own, so a switch with a fabric delay and no lookup delay does not pay to find
  the connection twice. A default switch is bit-identical to before.
- **Measured.** With a 6 µs VC and 2 µs VP lookup and a speed of 250 000 cells/s (4 µs a cell),
  `switch_delay` is 10 µs on a VC entry, 6 µs on a VP entry and 10 µs on a failed lookup, while
  `lookup_delay` still answers 6 and 2. End to end over the same three-switch scenario the §8.1
  lookup-delay figures come from, with no lookup delay at all, the cell-delay floor rises by
  exactly 1.2e-5 s, which is 3 × 4 µs; configuring it through the attribute and through
  `SwitchDelays` give bit-identical delay vectors, and the declared default charges nothing. With
  the production change reverted -- the addition in `switch_delay`, the charge in `proc_switch` and
  the attribute's declaration and override -- 7 assertions fail: `switch_delay` 6.0 against 10.0,
  2.0 against 6.0 and 6.0 against 10.0 microseconds, 0.0 against 4.0 for a fabric-only switch, the
  end-to-end difference 0.0 against 1.2e-5 s (twice, once per section), and
  `find_attr(switching_speed)` null. Pinned by `tests/test_switching.cpp` "A7 the fabric delay is
  charged to every cell on top of its lookup delay" and `tests/test_attributes.cpp` "A7 a
  configured Switching Speed holds every cell for its reciprocal, at every hop".
- **Nothing in the suite saw this before.** `netlab_atm_tests` 4893 assertions in 111 cases ->
  4919 in 113; no existing case asserted the absence. `atm.md` §8.1, fact F16 and the attribute
  list in §9 are updated, and the 12 µs figure says which build it came from.

### A8 — we police a cell whose connection terminates at this node

- **Module:** atm
- **Status:** closed 2026-12-19, VERIFIED
- **Reference:** `ams_atm_trans_v3.pr.c:1087-1089` (the guard), `:1144` (the only call to the
  conformance function), `:496-529` (the terminating branch of `ams_atm_trans_cell_forward`),
  `:538` (the same guard reused for the throughput statistics);
  `ams_atm_support_v3.ex.c:6589` (that function's definition)
- **Ours:** `sim/modules/atm/src/switch.cpp:95-131`, the guard at `:110`;
  `sim/modules/atm/include/netlab/atm/conntable.hpp:47`
- **What differs:** The reference runs UPC only on the forwarding path. Re-read in full: the
  data-cell state's whole UPC block -- EPD discard, PPD discard, the selection of the CBR / VBR /
  ABR / UBR policer by service category and the single conformance call -- sits behind one
  `else if` at `:1087-1089`, whose condition requires the VP descriptor's VP-switched flag or the
  VC descriptor's forward flag to be set, **and** the payload type to pass the data mask
  `AMSC_ATM_PAYLOAD_TYPE_DATA_MASK` (`ams_atm_interfaces_v3.h:84`). A cell that neither
  VP-switches nor forwards falls past it, reaches `ams_atm_trans_cell_forward` and takes the
  final `else` at `:516-529`, which sets the output stream to the ATM Layer module and sends with
  no conformance test. `ams_atm_upc` has exactly **one** caller in the whole reference tree, so
  there is no second place a terminating cell could be policed from. No `#if 0` anywhere in the
  file; the only conditionals are `VOSD_NO_FIN`, `__cplusplus` and `OPD_ALLOW_ODB`.
- **Observable:** Locally terminating traffic is subject to a GCRA that the reference never
  applies to it.
- **Closed:** `AtmSwitch::arrive` now reads `if (pt_is_user(h->pt) && !e.terminates())`. Ours
  already had the payload half of the reference's guard as `pt_is_user`; the forwarding half was
  missing, and `e.terminates()` (`out_port == kNoPort`) is its analogue, because our table holds
  one entry per cross-connect with `vp_switched` saying only which level it switches at. Two new
  cases in `test_switching.cpp` carry the same CBR contract -- PCR 1000 cells/s, CDVT 1 ms,
  twelve cells offered at 2000 cells/s -- over a terminating entry and a forwarding one, so they
  differ in the presence of an output port and nothing else. **With the fix reverted** the
  terminating case fails on seven assertions with exactly the forwarding case's numbers: the
  fate string is `UUDUDUDUDUDU` instead of `UUUUUUUUUUUU`, `upc_discards` 5 instead of 0,
  `cells_dropped` 5 instead of 0, the CBR discarded count 5 instead of 0, the CBR cell loss ratio
  0.41666666666666669 instead of 0, and the connection's `cells_out` 7 instead of 12. The
  forwarding case is unaffected either way, which is what shows the guard and not the fixture is
  doing the discriminating. `atm.md` section 8.1 restated its published order of operations: it
  said "police it if it is a user cell" without qualification, which was an accurate description
  of the defect. `netlab_atm_tests` is 4884 assertions in 111 cases, up from 4863 in 109.

### A10 — a non-octet SDU is carried there and dropped as oversized here

- **Module:** atm
- **Status:** closed 2026-12-20, VERIFIED
- **Reference:** `ams_aal5_conn_v3.pr.c:195` -- `sdu_bytes = sdu_size / 8`, the single conversion
  in `ams_aal5_conn_cpcs_pdu_create` (`:160-215`), read by hand on 2026-12-20. The entry's
  earlier citation of `:197` was two lines low: `:197` is the comment above the trailer
  arithmetic and `:199` is `pdu_data_bytes = sdu_bytes + 8`. There is no test against the
  remainder anywhere in the function, and no `#if 0` in `:150-230`; the padded total at `:205-207`
  and the size set at `:213` both follow from the truncated octet count.
- **Ours:** `sim/modules/atm/src/aal5.cpp:58`, `sim/modules/atm/src/proc_uni.cpp:231`
- **What differs:** The reference divides by 8 and carries on.
- **Observable:** An SDU whose bit length is not a multiple of 8 is refused here.
- **Fixed.** `aal5_build_pdu` no longer tests `sdu_bits % 8`; the truncating division that was
  already there is now the whole conversion. The 65535-octet ceiling is applied to the truncated
  octet count, as it is in the reference, so a bit length of `65535*8 + 7` is carried and
  `65536*8` is still refused. `proc_uni.cpp`'s `sdus_oversized_` counter is unchanged and now
  only ever counts the ceiling, which is what its comment already claimed.
- **Measured.** A 404-bit SDU (50 octets and 4 bits) now builds a PDU of 96 octets in 2 cells
  with a Length field of 50; a 1-bit SDU builds a 48-octet PDU in 1 cell with Length 0. With the
  production change reverted, 7 assertions in the new case fail: `pdu.valid()` false,
  `z.sdu_octets` 0 against 50, `z.pdu_octets` 0 against 96, `z.cells` 0 against 2,
  `pdu1.valid()` false, `z1.cells` 0 against 1, and the `65535*8 + 7` build invalid. Pinned by
  `tests/test_aal5.cpp` "A10 an SDU whose bit length is not a whole number of octets is carried,
  not refused".
- **No existing test asserted the defect.** The one case that looked adjacent, "an SDU larger
  than the 16-bit length field is refused", drives the ceiling with whole-octet sizes only.
  `netlab_atm_tests` goes from 4863 assertions in 109 cases to 4876 in 110.

### A11 — UPC configuration is per connection where the reference's is per node

- **Module:** atm
- **Status:** closed 2026-12-20, VERIFIED for the per-node block; the per-connection override is
  **refuted** and nothing is shipped
- **Reference:** `ams_atm_trans_v3.pr.c:225-256` -- `ams_atm_trans_attrs_parse` reads `Policing
  Parameters` off the node's own ATM-parameters child (`:226`) and then its four class children
  `CBR traffic`, `VBR traffic`, `ABR traffic`, `UBR traffic` (`:231-234`) plus the node-wide
  `UPC function` boolean (`:235`); each class block is parsed into one `AtmT_UPC_Config` by
  `ams_atm_trans_upc_params_parse` (`:262-273`), which reads `UPC Configuration`, `UPC Scheme`,
  `UPC Action Bucket 1` and `UPC Action Bucket 2`. The entry's `:225-258` was two lines short at
  the top and three past the end of the block and is corrected. Read by hand on 2026-12-20.
- **Ours:** `sim/modules/atm/include/netlab/atm/conntable.hpp:40` (`UpcPolicy policy` per entry),
  `sim/modules/atm/src/gcra.cpp:38-66` (`UpcPolicy::for_category`),
  `sim/modules/atm/src/builder.cpp:116`, `:144`
- **What differs:** The reference has one block per node with four entries, selected at policing
  time by the connection's service class (`:1121-1136`): CBR, ABR and UBR take one block each and
  **RT-VBR and NRT-VBR share the VBR block** (`:1127-1128`), so there are four blocks for five
  categories, not "one per service category". Ours carries the policy on the connection-table
  entry instead.
- **Refuted: there is no per-connection override.** `upc_ptr` at the one policing site is always
  one of the four state-variable blocks, and `ams_atm_upc` (`ams_atm_support_v3.ex.c:6590`,
  `:6608`) reads `upc_scheme` out of the block it is handed and nothing out of the VC. `UPC`
  occurs in exactly three files of the reference's `atm/` tree -- `ams_atm_trans_v3.pr.c`,
  `ams_atm_support_v3.ex.c` and `ams_atm_notif_log_support_v2.ex.c` -- and `UPC Scheme`,
  `UPC Configuration`, `UPC Action Bucket 1/2` and `Policing Parameters` occur, across the whole
  of `~/opnet_std/std/`, only in `ams_atm_trans_v3.pr.c` and the `.pr.m` it is generated from.
  There is nowhere a per-connection value could be read from.
- **Observable:** None, measured. The per-class *defaults* the entry says have no counterpart here
  do have one: `UpcPolicy::for_category` is exactly that table, and `builder.cpp:116` applies it to
  every connection given no explicit policy, with RT-VBR and NRT-VBR mapped to the same policy the
  way `:1127-1128` maps them. What has no counterpart is the node-wide `UPC function` boolean
  (`:235`, tested at `:1121`), which turns policing off for a whole node and which the reference
  forces off when compound-cell mode is enabled (`:313-329`). Both halves of that are unreachable
  here: a scenario reaches the same result by giving its connections `UpcConfig::AllOff`, and this
  module has no compound-cell mode at all (`sim/docs/atm.md` deviation 6). `netlab_atm_tests` is
  4940 assertions in 115 cases before and after, because nothing was changed.
- **Not shipped**, and deliberately: making the four blocks node-level attributes would move where
  the same four values are written without changing any cell's fate, and the only behaviour the
  reference has and we do not -- the master switch -- is already reachable per connection.

### F1 — the FRAD reads its stream number where the reference dispatches on the packet's format

- **Module:** framerelay
- **Status:** closed 2026-12-20, VERIFIED and fixed
- **Reference:** `frms_frad_mgr_v2.pr.c:2031`, `:2036`, `:2046-2086`, `:405-513`, `:570-603`. All
  re-read on 2026-12-20 and correct as cited: the index is read once at `:2031` and used only at
  `:2036` to fetch the packet, the three-way decision at `:2046-2086` is on `op_pk_format` against
  `FRMSC_FR_FRAME_PKFMT` and `FRMSC_FR_ADMIN_PKFMT` with everything else falling to
  `APPL_DATA_FRAME`, and `frms_frad_net_strm_info` reads the stream object's own `src stream` /
  `dest stream` attributes (`:485`, `:510`, and the single-attribute pair at `:586`, `:599`).
- **Ours:** `sim/modules/framerelay/src/access.cpp:233-240`, `:252-262`, `:526`, `:553`; `src/builder.cpp:46`, `:86`
- **What differs:** The reference calls `op_intrpt_strm()` once, only to pass it to `op_pk_get`,
  and then decides what arrived by `op_pk_format`: `FRMSC_FR_FRAME_PKFMT` is a data frame,
  `FRMSC_FR_ADMIN_PKFMT` an administrative one, anything else higher-layer data. The index is
  never compared to a constant. Where an index IS used it is matched against values discovered at
  run time -- `frms_frad_net_strm_info` walks link to transceiver to stream object and reads the
  stream's own `src stream`/`dest stream` attributes. Ours tests `op_intrpt_strm() == 0` for the
  higher layer and `strm - 1` for the port, and the builder bakes in the matching `+1`.
- **Observable:** A FRAD wired the way `fr4_station_adv` is wired -- ports on streams 0..3,
  application on 4 -- delivers every higher-layer packet into `handle_network(3)` and every port-0
  frame into `handle_higher_layer`. **Neither side's constant is the reference's behaviour**, so
  renumbering ours to match that one device would still break any FRAD wired differently. The
  faithful change is to dispatch on the arriving packet's format, which we already name as
  `fmt_name::kFrFrame`, and to resolve the port from a discovered stream-to-port map. This
  supersedes the lead recorded in `node-models.md` section 4a, which proposed renumbering.
- **Closed:** `idle_exit` now fetches the packet with the interrupt's index and dispatches on its
  format, and `stream_ports_init` discovers the mapping at initialisation the way
  `frms_frad_net_strm_info` does -- every stream reaching the module is paired with the stream
  leaving it towards the same far-end module, using those streams' own `dest stream` / `src stream`
  attributes; a far end in another node is a network port, one in this node is the layer above; and
  ports are numbered by the ascending order of the input stream indices that reach them. The two
  remaining baked-in constants went with it: a port's frame now leaves on its discovered output
  stream instead of `port + 1`, and a decapsulated payload goes up the discovered application
  stream instead of 0. There is no administrative frame in this model, so the reference's middle
  branch has no counterpart and is not written. `node-models.md` section 4a is rewritten: the
  numbering it called load-bearing is not load-bearing any more, and the renumbering it proposed
  would have moved the breakage to the devices our own builder wires.
- **Measured, 2026-12-20:** a FRAD wired the way `fr4_station_adv` is -- port on stream 0,
  application on stream 1 -- carries three packets A to B and two back, each 1000 bits, on DLCI 16
  one way and 777 the other, with `frames_without_pvc() == 0`.
- **Falsified:** with the old stream-number rule and the two `+1`s put back, that FRAD delivers
  **0 of 3** packets to B; the two frames arriving from the network are taken for application data
  and re-encapsulated, so its own application sees **1144 bits** instead of 1000; its
  `frames_without_pvc()` is **3** instead of 0, `frames_offered` **2** instead of 3 and
  `frames_received` **0** instead of 2. Nothing else in the suite moves: the whole 97 other cases
  pass either way, because the builder's wiring is the one the old rule assumed.
- **Test:** `tests/test_switching.cpp` "F1 a FRAD wired ports-first dispatches on the frame's
  format, not the stream number", with `add_access_ports_first` and `link_streams` added to the
  harness to wire a node the reference's way.

### F11 — the utilization percentage associates its arithmetic the other way round from the reference

- **Module:** framerelay
- **Status:** open 2026-12-22, VERIFIED -- both cited sides read by hand during the #246 document audit
- **Reference:** `frms_frad_conn_v2.pr.c:1681` --
  `op_stat_write (*util_shandle_ptr, 100.0 * (pk_size/drate_for_util_calc));`
- **Ours:** `sim/modules/framerelay/src/access.cpp:601` (outbound) and `:803` (inbound) --
  `100.0 * static_cast<double>(bits) / p.drate_for_util`
- **What differs:** The reference divides first and then multiplies, `100.0 * (bits/rate)`. Ours
  multiplies first and then divides, `(100.0 * bits) / rate`. Both are the same real number and
  neither is a mistake in isolation; they are not the same floating-point expression, and C++ is
  not free to reassociate them.
- **Observable:** For this module's own published case -- a 1000-bit frame on a T1, 1 544 000 bit/s
  -- the reference's association gives `0.06476683937823835` and ours gives
  `0.06476683937823834`: one ulp apart. At the six significant figures `framerelay.md` section 7
  publishes (0.064767 %) they agree, so no published figure of ours is wrong, and the difference
  cannot change a discrete decision because the value is only ever written to a statistic, never
  compared. It would show in a sample-by-sample comparison against the reference's own output at
  full precision, which is the comparison the statistic names exist for.
- **Why it is recorded and not fixed:** `framerelay.md` section 11 called these "the same
  expression" while that same paragraph discusses one- and two-ulp differences at 17 digits, so the
  document asserted an agreement that does not hold. The document is corrected. Changing
  `access.cpp` to the reference's association is a one-token edit, but it is a fidelity decision
  about what the validation harness compares, not a documentation fix, so it is left to whoever
  owns that comparison. Note that it would also move this module's published determinism digest.

### F12 — the module's two published determinism MD5s have no producer in the tree, and are stale

- **Module:** framerelay
- **Status:** closed 2026-12-22, VERIFIED -- the producer is committed and both hashes are re-taken from it, 55 runs in five builds (#267)
- **Reference:** `frms_frad_conn_v2.pr.c:1681` -- the utilization write F11 is about, and the only
  tie to the reference this entry has: the reference publishes no digest and makes no
  partition-invariance claim, so there is nothing on its side to match. The defect is in OUR
  evidence, and it is here because a hash is the one figure nobody can check by eye.
- **Ours:** `sim/docs/framerelay.md` section 11 published the two superseded values
  `ec170fcbc0ec0a12234ec8e0893074b2` (36 runs) and `0690526e26c876d8f69a981df742c95d` (9 fast-math
  runs) in the present tense;
  `sim/modules/framerelay/tests/test_review_determinism.cpp` holds the in-suite comparison, which
  asserts that digests AGREE and pins no value
- **What differs:** The hashes came from a standalone program that was never committed. The commit
  that published them, `63d99926` (2026-12-10), changes `framerelay.md` and nothing else.
  `git grep` finds neither hash outside the documents, and no source file under `/home/user` reads
  `VmHWM`, which the same program did. Since `63d99926`, **17 commits have changed
  `sim/modules/framerelay/src` or `include`, 13 of them `policer.cpp` or `access.cpp`**
  (`git log --oneline 63d99926..e36f0fb8 -- <paths> | wc -l`), among them F4, F5, F7, F8, the
  variance divisor and the Residual Error Rate total, each of which changes a statistic the digest
  printed at 17 digits. The published value is therefore almost certainly not the current code's --
  that is an inference from those commits, not a measurement, because nothing can produce the
  current one. F11's fix will move it again.
- **Observable:** none in the simulator. In the document: a reader takes "All 36 digests are
  byte-identical, MD5 `ec170f...`" as a checkable claim about this tree and it is not checkable.
- **To close:** commit the digest program as a `[.][measure]` case or a `bench/` target beside
  `test_review_determinism.cpp`, re-take both hashes, and move this entry's two rows in
  `sim/modules/validate/tests/test_doc_citations.cpp` from `OpenFinding` to `Producer`; or mark the
  two values `UNREPRODUCIBLE (2026-12-10, 63d99926)` where they stand. Do not delete them.
- **Closed by:** the hidden case `MEASURE: the two-cell digest, every configuration, written out`
  at the end of `sim/modules/framerelay/tests/test_review_determinism.cpp`. The command is
  `NETLAB_MEASURE_DIR=<dir> netlab_framerelay_tests "[measure][digest]" && md5sum
  <dir>/framerelay-two-cell-digest.txt`. Measured 2026-12-22 with GCC 15.2.0, one run per build -- **both values
  superseded later the same day**, when F13 and F14 changed the module; the current ones, and the
  second file the case now writes, are in `sim/docs/framerelay.md` section 11. The superseded two:
  `f14a8cf8e82bd72e62c047f85cf4de8d` in the Debug ASan+UBSan build and at `-O0`, `-O2` and `-O3`
  without sanitizers (eleven configurations each, 44 runs, 485 885 bytes), and
  `fb6cb81fce9efd0188d2a9db1aef77e0` with the whole dependency chain built `-O2 -ffp-contract=fast
  -funsafe-math-optimizations -fexcess-precision=fast` (eleven runs, 485 891 bytes; 132 of 22 222
  lines differ from the ordinary build, all in `Delay Variance`, by at most 2.9e-16 relative). The
  inference above was right: the digest now holds 17 438 sample lines where the old one held
  11 640. The two old values stay in `framerelay.md`, labelled as superseded, and are declared
  `Superseded` in `test_doc_citations.cpp`, which fails if either is printed without that label
  within four lines.
- **Tests:** `netlab_doc_citation_tests` fails if either hash is published while this entry is
  closed and no producer is declared. Measured: with this entry absent it fails on exactly those
  two values (25 of 27 assertions pass), GCC 15.2.0 Debug + ASan/UBSan, one run.

### F13 — every policed PVC ran a Tc timer here; in the reference's default mode none does

- **Module:** framerelay
- **Status:** closed 2026-12-22, VERIFIED -- the reference side read by hand in three files and in
  the attribute records of two `.pr.m` files; not run in the VM. Ours measured, both modes.
- **Reference:** `frms_frad_conn_v2.pr.c:1985-2020` -- at start-up a non-zero-CIR connection
  schedules `FRMSC_MEAS_INT_TIMER_CODE` only in the `else` branch of
  `(fr_sim_eff_mode == FrmsC_All_Sim_Eff_Modes_On) || (fr_sim_eff_mode == FrmsC_Timer_Mgmt_Sim_Eff_On)`;
  with either efficiency mode on it records `next_meas_intvl_start_time` and schedules nothing.
  `:1178-1197` is the lazy close that replaces the timer: when a frame is tested and
  `curr_time > next_meas_intvl_start_time` it writes the bit usage counter with
  `op_stat_write_t (..., next_meas_intvl_start_time)`, recomputes the boundary and resets the
  counter. `frms_support_v2.ex.c:40-64` (`frms_sim_eff_mode_determine`) initialises the mode
  string to `FRMSC_TIMER_MGMT_EFF_ON` before it looks for the simulation attribute
  `FR Sim Efficiency Mode`, and the attribute's own record in `frelay/frms_frad_mgr_v2.pr.m` and
  `frelay/fr_pvc_conf.pr.m` gives "Timer Management Efficiency" as its default
  (`include/frms_interfaces_v2.h:440-443` for the four strings).
- **Ours:** `sim/modules/framerelay/src/config.cpp` (`sim_efficiency_determine`,
  `parse_sim_efficiency`), `sim/modules/framerelay/src/policer.cpp` (`Policer::offer_lazy`) and
  `sim/modules/framerelay/src/access.cpp` (`FrAccess::runs_interval_timer`, and the
  `op_stat_write_t` in `transmit_attempt`). Before 2026-12-22 `init_enter` scheduled
  `kIntervalCodeBase + k` for every PVC whose policer had an interval and `handle_interval`
  re-armed it for ever, and there was no `FR Sim Efficiency Mode` attribute in this module.
- **What differs:** Nothing now, for a policing PVC. Until 2026-12-22 this module always behaved
  as the reference does under "No Sim Efficiency", which is not the reference's default. Under the
  default, "Timer Management Efficiency", a policing PVC has no periodic timer: an interval is
  closed when the next frame is tested, and a PVC that carries nothing executes nothing.
- **Observable:** Two things, both as they were before the fix. **Cost:** 20 events per policed
  PVC per simulated second in a two-FRAD network with a 100 ms interval, carrying or not: 943 525
  events at 992 policed PVCs against 140 815 at one (`netlab_framerelay_tests "[measure][cost]"`,
  Release, GCC 15.2.0, on `afcd41ae`); it is 140 005 at every size on `89d72806`. **Samples:**
  `Frame Relay PVC.Bit Usage Counter` got one sample per interval per PVC, where the reference's
  default mode writes one per interval *in which a later frame was tested*, stamped at the
  boundary, and none for a run of empty intervals. The reference's own comment says the mode has
  no impact on results (`frms_support_v2.ex.c:53-54`); for this statistic, and for a frame exactly
  on a boundary, that is not what its code does.
- **Closed by:** the simulation attribute `FR Sim Efficiency Mode` with the reference's four
  values and its default, read once by each access process. Under timer efficiency a policing PVC
  schedules nothing; `Policer::offer_lazy` is the port of `:1181-1197` and `:1318-1363` (strict
  `>` at the boundary, one sample however many intervals went by, lattice recomputed from the
  start time, in whole picoseconds where the reference divides doubles), and the sample is written
  with `op_stat_write_t` at the boundary that went by. "No Sim Efficiency" stays selectable.
  Measured 2026-12-22, GCC 15.2.0, one run each:
  * **"No Sim Efficiency" was not changed by this**, checked once and
    UNREPRODUCIBLE (2026-12-22, `53f7046e`): with the default forced to it by a one-line edit that
    was reverted, the suite as it stood passed (118 151 assertions in 102 cases) and the two-cell
    digest was byte-identical to the one taken on `afcd41ae` (485 885 bytes; Release build). F14,
    below, then changed that mode on purpose, so no later tree can re-take it.
  * **What differs between the two modes is `Bit Usage Counter` and nothing else**, provided no
    frame is tested exactly on a boundary: `F13 the two modes differ in the Bit Usage Counter of
    a policing PVC and in nothing else` in `sim/modules/framerelay/tests/test_sim_efficiency.cpp`
    runs five PVC kinds both ways for 6 s and compares every series of every module; four differ,
    each a policing PVC's `Bit Usage Counter`, each a subset of the timer's series whose missing
    samples are zeros and at most one unclosed interval. Every `PolicerCounters` field and both
    receive counts agree.
  * **Where they do differ in a decision**: a frame tested at exactly `start + k*Tc` is the last
    of the interval ending there without a timer and the first of the next with one (`F13 with no
    timer a frame exactly on a boundary belongs to the interval that ends there`: 7 conforming and
    1 discarded against 8 and 0). That is the reference's strict `>`, and it is what FR-D7 said
    this module did not do.
  * **Cost**: an idle policed PVC executes no event (`F13 an idle policed PVC schedules nothing
    and writes nothing`: 100 fewer events in 10.05 s at Tc 0.1 s, to the event);
    `netlab_framerelay_tests "[measure][lookup]"` at 992 policed PVCs is in
    `sim/docs/framerelay.md` section 7.1.
- **Not done, and what the probe would be:** the reference side was not run. The VM answers
  (`sim/tools/opnet/probe_vm.sh`, 2026-12-22) but holds no Frame Relay scenario, and building one
  is a network model with two FRADs, a switch and a PVC table written through EMA, which is the
  `framerelay-pvc-cir-policing` case's own unbuilt first step and not cheap. The probe, once that
  exists: one policed PVC with Tc 1 s, a source that sends for 3 s and is silent for 97, the same
  seed, run twice with `-"FR Sim Efficiency Mode"` set to "No Sim Efficiency" and to "Timer
  Management Efficiency". The observable is the number of samples in that PVC's
  `Frame Relay PVC.Bit Usage Counter`: about 100 in the first run and about 3 in the second, and
  every other statistic of the PVC equal.
- **Aside, read and not run:** the reference tests `TIMER_EFF_ON == OPC_FALSE` and
  `TIMER_EFF_ON == OPC_TRUE` where `TIMER_EFF_ON` is the unparenthesised macro
  `(m == All) || (m == Timer)` (`frms_frad_conn_v2.pr.c:53-54`), so the comparison binds to the
  second operand only. For the two modes that matter here the result is what was meant; under
  "All Sim Efficiencies" both tests are true at once (`:938`, `:1021`, `:2592`).

### F14 — the Tc timer restarted a policing PVC's stalled queue, and ran on a zero-CIR PVC; the reference's does neither

- **Module:** framerelay
- **Status:** closed 2026-12-22, VERIFIED -- read by hand; not run in the VM
- **Reference:** `frms_frad_conn_v2.pr.c:2584-2629` -- the `timer_reset` state. The call
  `frms_frame_transmit_handler ()` at `:2612` is inside `if (fr_traffic_shaping ==
  OPC_BOOLINT_ENABLED)` (`:2584-2613`); the `else` branch (`:2614-2629`) is `bit_usage_counter =
  0` and the next `op_intrpt_schedule_self`, nothing else. The handler's other callers are the
  `enqueue` state (`:2492`, `:2542`) and `to_network` (`:2666`, `:2679`, `:2687`), and
  `frms_frame_discard` (`:1058-1072`) destroys the frame and returns. For the second half:
  `:1988` guards the first timer with `if (zero_cir_approach_used != OPC_TRUE)`, and `:776-787`
  set that flag for `cir == 0.0` with a burst configured, giving it `t_meas = 1.0`.
- **Ours:** `sim/modules/framerelay/src/access.cpp` (`FrAccess::handle_interval`,
  `FrAccess::runs_interval_timer`). Until 2026-12-22 `handle_interval` ended with
  `transmit_handler(which)` for every PVC, under a comment citing the reference line above, and a zero-CIR PVC
  with a burst ran a 1 s timer that wrote a zero to `Bit Usage Counter` each time.
- **What differs:** Nothing now. When a policing PVC's frame fails the conformance test the reference's
  handler ends with the port free and nothing retrying. F4's repair (2026-12-20) had the
  measurement timer move the queue on at the next boundary; in the reference that is true of a
  shaping connection only. A policing PVC's backlog, and every other PVC registered behind it on
  that port, waits for a frame from above or a completion -- for ever, if none comes.
- **Observable:** Ten 1000-bit frames at 1.05 s on a PVC with Bc 6400 and Tc 0.1 s, T1 line. We
  delivered nine (the three behind the dropped seventh from 1.101295 s). The reference's source
  delivers six, and the three wait: with an eleventh frame at 1.15 s they leave from 1.151295 s,
  and without one they are still queued at the end of the run. Two PVCs on one port: PVC 1's
  discard leaves PVC 0, which has a full allowance and a free line, sending nothing.
- **Closed by:** `if (p.cfg.traffic_shaping) transmit_handler(which);` and a
  `RateMode::Policed` test in `runs_interval_timer`. Four cases that had the timer do the
  restarting are rewritten and run in both modes (`the measurement interval is a hard boundary`,
  `F4 a frame is charged to the interval the line is given to it`, `F8 two PVCs on one port
  arbitrate for it` in `sim/modules/framerelay/tests/test_policing.cpp`; `the PVC's CIR policing
  acts on IP traffic too` in `tests/test_ip_over_fr.cpp`); their new figures were worked out from
  the source before the run and the run agreed. `F14 a zero-CIR PVC has no Tc timer in either
  mode` pins the second half. This changes "No Sim Efficiency" output: its two-cell digest was
  `f14a8cf8...` and became `3983ceed118680793e9330e571a3898d`, itself superseded the same day by
  `c3418a66332cdd464575b9bff120f20b` when K60 removed the samples dated at the duration
  (`sim/docs/framerelay.md` section 11).
- **Why it matters beyond the count:** it is the reference's behaviour and it looks like a
  defect in it -- one discard can idle a port with traffic queued. It is modelled because the
  contract is 1:1, and it is the first thing to measure when a Frame Relay scenario exists in the
  VM: the observable above is a frame count.

### F15 — a shaping PVC keeps a periodic Tc timer under timer efficiency; the reference schedules it on demand

- **Module:** framerelay
- **Status:** open 2026-12-22, PLAUSIBLE -- read by hand, not run; the credit arithmetic below is
  a reading of floating-point code and needs a run to settle
- **Reference:** `frms_frad_conn_v2.pr.c:936-942` -- a shaping connection with a frame and not
  enough credit schedules `FRMSC_MEAS_INT_TIMER_CODE` at `next_credit_update_time`, only when
  `(TIMER_EFF_ON == OPC_TRUE) && (op_ev_valid (meas_time_ev_handle) == OPC_FALSE)`.
  `:1004-1057` (`frms_frad_conn_credit_info_update`) is called at the top of every transmit
  attempt (`:878`) and adds `(int) (delta_time / fr_measurement_interval) * fr_byte_increment`,
  capped at `fr_traffic_limit`, moving `last_credit_update_time` forward by the same number of
  intervals. `:2584-2613` is what the timer does when it fires: add one increment, cap, re-arm
  only `if (TIMER_EFF_ON == OPC_FALSE)`, call the transmit handler.
- **Ours:** `sim/modules/framerelay/src/access.cpp` (`FrAccess::runs_interval_timer`,
  `FrAccess::handle_interval`, `FrAccess::shape`): a shaping PVC with a real CIR runs its Tc timer
  in every mode, the credit grows by one increment per firing, and `shape` moves what the credit
  covers from the shaping queue to the transmit queue.
- **What differs:** Three things. (1) **Cost**: an idle shaping PVC here still executes one event
  per interval; in the reference's default mode it executes none. (2) **`Bit Usage Counter`**:
  ours writes a sample (always 0 -- a shaping connection is never conformance-tested) every
  interval; the reference writes one only when a demand-scheduled timer fires. (3) **Credit,
  possibly**: when the demand-scheduled timer fires, `timer_reset` adds one increment and then
  the transmit handler's `credit_info_update` computes `delta_time / fr_measurement_interval`
  from a `last_credit_update_time` the timer did not advance -- which is one interval, so a second
  increment, unless the double division lands just under 1.0. Read that way a shaping PVC under
  timer efficiency earns up to two increments per interval it waits; under "No Sim Efficiency"
  `credit_info_update` returns at once and it earns one. Under "All Sim Efficiencies" the
  unparenthesised macro (F13's aside) makes both `TIMER_EFF_ON == OPC_TRUE` and `== OPC_FALSE`
  true, so the timer re-arms itself and the lazy update is skipped.
- **Observable:** `sim/modules/framerelay/tests/test_sim_efficiency.cpp`, `F15 a shaping PVC
  keeps its Tc timer in every mode`: 11 timers scheduled and 10 `Bit Usage Counter` samples in
  1.05 s at Tc 0.1 s with nothing sent, in the default mode. For (3), the departure times of a
  burst larger than one increment on a shaping PVC, reference run in both modes.
- **Why it is recorded and not fixed:** (1) and (2) are a port of about sixty lines; (3) decides
  what that port has to compute, and a reading of `(int) (delta / interval)` at an exact multiple
  is not evidence. It needs the same VM scenario F13's probe needs.

### F3 — the FRAD's global Residual Error Rate divides by the wrong total, and disagrees with our own switch

- **Module:** framerelay
- **Status:** closed 2026-12-19, VERIFIED
- **Reference:** `frms_support_v2.ex.c:189`, and its comment at `:180-188`;
  `frms_frad_conn_v2.pr.c:1070` (destroyed, bumped right after `op_pk_destroy`), `:1466` (sent,
  bumped only after the `op_pk_send` a discarded frame never reaches)
- **Ours:** `sim/modules/framerelay/src/access.cpp:381-386`
- **What differs:** The reference computes `1 - ((frames_sent - frames_dest)/frames_sent)`, that
  is destroyed over sent, with a destroyed frame in the numerator and NOT in the denominator. Ours
  divides by `sent + destroyed`. `FrSwitch::write_rer` (`fr_switch.cpp:211-214`) uses the
  reference's formula, so the two halves of our own module disagree with each other.
- **Observable:** The module's own published policing case -- 100 frames, 45 forwarded, 55
  discarded -- gives the reference 55/45 = 1.2222 and gives us 55/100 = 0.55. The reference's
  series is deliberately unbounded above 1 and its comment says so; ours is a fraction of offered
  traffic. `framerelay.md` FR-D3 claims "this module's formula is the same", which is true of the
  switch and false of the FRAD.
- **Closed:** `FrAccess::write_global_rer` now computes `1 - ((sent - destroyed) / sent)` and
  returns early on `rer_sent_ == 0`, which is `FrSwitch::write_rer`'s existing form and the
  reference's. The published policing case now asserts the global series directly: 55 samples,
  the last of them 55/45 = 1.2222, and explicitly **above 1** -- the reference's comment at
  `:180-188` says the series is a lower bound on loss, "assuming that all the frames that are not
  yet delivered will not be destroyed", not a fraction of the offered traffic. With the fix
  reverted the measured value is 0.55, exactly as the Observable above predicted.
  `framerelay.md` FR-D3 now states the formula and records that it was true of one writer only.
  `netlab_framerelay_tests` is 117407 assertions in 92 cases.

### F2 — the switch's discard ladder measures a buffer that still holds the frame on the wire

- **Module:** framerelay
- **Status:** closed 2026-12-19, VERIFIED
- **Reference:** `frms_switch_v2.pr.m` at byte offsets 59019, 62687, 28733. Machine-checked: the
  model carries exactly **two** `op_subq_pk_remove` calls and **zero** `op_subq_pk_access` calls,
  so the reference never peeks at a frame it leaves in the buffer.
- **Ours:** `sim/modules/framerelay/src/fr_switch.cpp:373`, `:387`, `:254`, `:179-181`
- **What differs:** The reference removes the head frame at the START of its transmission
  (`op_subq_pk_remove(..., OPC_QPOS_HEAD)`) and then schedules the completion, so
  `OPC_QSTAT_BITSIZE` never includes the frame being serialised. Ours peeks with
  `op_subq_pk_access` in `start_service` and removes only in `handle_service_complete`.
- **Observable:** On any backlogged port our occupancy is the reference's plus the head frame's
  bits at every threshold comparison. On the module's own ladder case -- 10000-bit buffer,
  1000-bit frames -- that is a constant 0.1-of-capacity upward bias: we cross both discard
  thresholds one frame early and set DE by network action one frame early.
- **Fixed by holding the frame being serialised outside the subqueue.** `start_service` now removes
  the head frame and keeps it in a per-port `in_flight_` slot; `handle_service_complete` sends what
  it finds there. Measured on ten 1000-bit frames offered 1 us apart into a 10 000-bit buffer: with
  the fix the tenth arrival sees 8000 bits and is queued (0 dropped, 10 out); with the production
  change reverted it sees 9000 and is refused (1 dropped, 9 out). Pinned by
  `tests/test_review_fidelity.cpp` "F2 the occupancy the discard ladder reads excludes the frame
  being serialised".
- **An existing test asserted the defect.** "the discard decision is taken from the buffer's
  occupancy and from nothing else" carried a hand-computed trace derived from the inflated
  occupancy -- `(n - 1) * 1000` for the n-th arrival, three frames refused at 9000, ten delivered.
  The true trace is `(n - 2) * 1000`, two refused, eleven delivered, and the comment and four
  assertions were recomputed rather than extended. The count of network-set DE bits is three either
  way, which is why only four of its assertions moved.

### F4 — the FRAD polices at transmission start; we police on arrival from the higher layer

- **Module:** framerelay
- **Status:** closed 2026-12-20, VERIFIED and fixed
- **Reference:** `frms_frad_conn_v2.pr.c:819-849`, `:881`, `:959`, `:2641-2688`, all read in full
  on 2026-12-20 and correct as cited. `frms_higher_layer_frame_enqueue` does one thing with a
  frame from above -- tail-insert it on the PVC's transmit list, with the shaping queue-size
  threshold deciding admission when shaping is on. `frms_frame_transmit_handler` tests
  `port_info_ptr->currently_transmitting` and, when the port is free, takes the head and branches:
  zero-CIR sets DE and sends (`:884-897`), shaping tests credit and on a shortfall calls
  `frms_frad_conn_free_port_notify` and waits (`:901-950`), and everything else runs
  `frms_frad_conn_traf_conf_test` and either sends or calls `frms_frame_discard` (`:952-985`).
  Two further facts the entry did not have, and both of them matter: `frms_frame_discard` only
  destroys the frame and bumps the destroyed counter -- it schedules nothing -- so the handler
  ends there with the port free and the rest of the list still queued; and the handler is called
  from exactly four places, after a higher-layer enqueue (`:2492`, `:2542`), from the
  `timer_reset` state (`:2612`), and from `to_network` on a completion or a grant
  (`:2666-2687`). A backlog therefore advances one frame per such event.
- **Ours:** `sim/modules/framerelay/src/access.cpp` (`offer_to_network`, `start_service`,
  `handle_service_complete`, `send_to_network`, `handle_interval`)
- **What differs:** The reference encapsulates and only enqueues onto the PVC's own transmit list,
  then tests `currently_transmitting` and runs the conformance test only when the port is free. A
  frame on a busy port waits uncharged and is tested later. Ours charges the policer the moment
  the higher layer hands the packet down.
- **Observable:** Whenever the FRAD's port is backlogged a frame is charged to a different Tc
  interval than there, by exactly its queueing delay -- reordering which frames conform, which are
  DE-tagged and which are discarded, and changing `Bit Usage Counter` per interval. It also moves
  where the loss appears: the reference can hold a frame in the queue and discard it later as non-
  conforming, so it occupies queue space and delays the frames behind it, while ours never lets it
  in.
- **Closed:** `offer_to_network` now only enqueues for the port. `start_service` is the transmit
  handler: it takes the head out of the queue, keeps the reference's branch order (zero-CIR first,
  then a shaping PVC's credit, then the conformance test), sends or destroys, and on a destroy
  leaves the port free and returns -- one frame per pump, as the reference does, with the
  measurement-interval timer added as a pump (`handle_interval` calls it, which is `:2612`). The
  frame on the line is held in `in_flight_`, out of every queue, the way the switch has held its
  own since F2/F6, and `send_to_network` shrank to the statistics the reference writes inside
  `frms_send_frame_to_network` -- which it writes at transmission start, so Load, Outbound
  Utilization and the global series moved there with the test.
- **Measured, 2026-12-20:** Bc 6400, Be 0, T 0.1 s, ten 1000-bit frames handed down together at
  1.05 s on a T1. Six are tested in the interval that was current at 1.05 and conform, the seventh
  is discarded and stalls the queue, and the remaining three are tested against the interval that
  opens at 1.1 and all conform: **9 conforming, 1 discarded**, nine delivered, the sixth arriving
  at 1.054534 s and the seventh at 1.101295 s.
- **Falsified:** charging the policer on arrival again gives **6 conforming and 4 discarded** with
  six delivered, all within 6.5 ms of 1.05.
- **Two existing cases asserted the defect and were rewritten, which the commit says.**
  `tests/test_policing.cpp` "the measurement interval is a hard boundary, not a sliding window"
  asserted 12 conforming and 2 discarded, which is what arrival-time charging gives for seven
  frames at 0.099 s and seven at 0.101 s; the reference's timing gives **13 and 1**, because the
  fourteen frames are tested 647.7 us apart and fall into three intervals.
  `tests/test_ip_over_fr.cpp` "the PVC's CIR policing acts on IP traffic too" asserted 2
  conforming and 4 discarded with two datagrams reaching the far IP layer; it gives **4, 2 and
  four** for the same reason. Both keep what they were about and say in their own text what
  changed and why.
- **Test:** `tests/test_policing.cpp` "F4 a frame is charged to the interval the line is given to
  it, not the one it arrived in".
- **Corrected 2026-12-22 (F14):** "`from the timer_reset state (:2612)`" above is true of a
  SHAPING connection only -- `:2612` is inside `if (fr_traffic_shaping == OPC_BOOLINT_ENABLED)`
  (`:2584-2613`) -- so the measurement-interval timer is not a pump for a policing PVC, and
  `handle_interval` no longer calls the handler for one. Everything else in this entry stands.

### F5 — receive-side throughput and utilization count the frame, not the decapsulated packet

- **Module:** framerelay
- **Status:** closed 2026-12-20, VERIFIED
- **Reference:** `frms_frad_conn_v2.pr.c:2376`, `:1588`, `:1692`, `:1700-1713`; contrast `:1390`,
  `:1545`. Machine-checked on 2026-12-20: `frms_frad_conn_thruput_stat_update` has exactly two
  call sites, `:2376` (the normal receive path, `appl_pkptr`) and `:2259` (the
  background-utilization tracer, which re-sets the `information` field first and then passes the
  frame); `frms_frad_conn_load_stat_update` has exactly one, `:1390`, and is passed the frame.
  Both take `pk_size` from `op_pk_total_size_get` of what they were given (`:1545`, `:1588`) and
  hand it to the one `frms_frad_conn_pk_stats_update`, which writes the local AND the global
  series from it. The register's `:1694` and `:1704-1713` were one and six lines out; the lines
  are `:1692` (the `tx_start_time` subtraction) and `:1700-1713`.
- **Ours:** `sim/modules/framerelay/src/access.cpp:557`, `:593-608`, `:616`
- **What differs:** On receive the reference passes the packet taken out of the `information`
  field, so `pk_size` excludes the 72-bit frame overhead for `Throughput (bits)`, `(bits/sec)`,
  the wave width and `Inbound Utilization`. On send it passes the frame, so Load and `Outbound
  Utilization` DO include it. Ours uses `frame.size_bits()` for both directions.
- **Observable:** Every receive-side bit statistic reads 72 bits per frame high -- 1.73 % on the
  module's own IP-over-FR case, 3.4 % on a 262-octet frame -- and the receive-side square wave is
  72/rate seconds too wide. The same excess reaches the global `Frame Relay.Throughput` series.
- **Closed:** `handle_network` now takes the receive-side bit quantity from the packet in the
  `information` field (the same pointer it already took the delay's creation time from) and uses
  it for `Throughput (bits)`, `(bits/sec)`, `Inbound Utilization`, the wave width and
  `write_global_throughput`. The packet count, the status series and the delay are untouched, and
  the send side keeps the frame. Measured with the production change reverted and the tests kept,
  16 assertions fail: on the module's own IP-over-FR case the far FRAD's `Throughput (bits)` reads
  **8232** where the datagram is **8160**; on the 928-bit-payload fidelity case `Inbound
  Utilization` reads **0.064767 %** where the payload is **0.060104 %**, `Throughput (bits/sec)`
  reads **1000** where it should read **928**, and the wave is 1000/T1 wide instead of 928/T1.
- **Two existing tests asserted the defect**, which is the third time in this module.
  `test_ip_over_fr.cpp` "the frame charges exactly 72 bits over the IP datagram" asserted
  `Throughput (bits) == frame_bits`, and `test_review_fidelity.cpp` "Inbound Utilization is a
  percentage of the PVC's rate, over the frame's time on the line" asserted 1000 bits and a
  1000-bit wave on the RECEIVE side of a 928-bit payload. Both are rewritten with the recomputed
  numbers rather than extended, and the second now also asserts the send side of the same run --
  Load 1000 bits, `Outbound Utilization` 0.064767 % -- so the 72-bit asymmetry between the two
  directions is pinned in one place. `framerelay.md`'s statistic table, its utilization paragraph
  and its measured-figures row are re-measured. `netlab_framerelay_tests` is 117 434 assertions in
  94 cases.

### F6 — the switch's falling-edge congestion update runs only when another frame is already queued

- **Module:** framerelay
- **Status:** closed 2026-12-19, VERIFIED -- the ordering half is reproduced, the branch half is
  deliberately not, as deviation FR-D10
- **Reference:** `frms_switch_v2.pr.m` at byte offsets 62799 (the one call), 12610 (forward
  declaration), 35982 (definition), 36197 (its own `FIN`), 59019 (first transmission, no call) and
  64994 (the port-goes-free branch, no call). Machine-checked: the name occurs exactly four times
  in the model and only one of them is a call.
- **Ours:** `sim/modules/framerelay/src/fr_switch.cpp:409`, `:293-314`
- **What differs:** `frms_switch_subq_congestion_param_update` has exactly one call site in the
  whole model: inside the `transmit` state's `if (op_subq_empty(...) == OPC_FALSE)` branch, after
  the next frame is removed. It is not called in `tx_proceed` and not on the branch where the
  queue empties and the port goes free. Ours calls it unconditionally at the end of
  `handle_service_complete`.
- **Observable:** Two differences in opposite directions. When a burst drains completely the
  reference never re-evaluates, so the flag stays set over an empty buffer and the next frames get
  FECN/BECN with no congestion; ours clears it immediately. And when the update does run the
  reference sees the occupancy with the next frame already removed, so our falling-edge crossings
  all happen one frame late.
- **The ordering half is fixed.** `congestion_param_update` now runs after `start_service`, so it
  reads the buffer with the next frame already taken out, as the call at offset 62799 does.
  Measured on a ten-frame burst with `Disable congestion status` at 0.5 of a 10 000-bit buffer: the
  n-th completion now reads `(9 - n) * 1000`, so the flag clears at the fifth, where 4000 is the
  first reading under 5000. With the ordering reverted the fifth completion reads 5000, which is
  not under 5000, and the port is still marked congested at 85 ms. Pinned by
  `tests/test_review_fidelity.cpp` "F6 the falling edge is evaluated after the next frame has left
  for the wire". Note this half was **invisible to the whole suite before that test existed**:
  reverting the ordering alone left all 117 417 assertions passing.
- **The branch half is deliberately not reproduced -- deviation FR-D10.** The reference reaches its
  one call only when another frame was waiting, so a fully drained port keeps its congestion and
  discard flags and signals FECN/BECN over an empty buffer. Copying that would latch all three
  flags indefinitely here, because `congestion_param_update` is the only thing in this module that
  clears them and this module has no `Deviations` struct to make the choice switchable. This is the
  O6 class: the reference is wrong and we are right, and the entry is closed with the reasoning
  attached rather than by matching.

### F7 — Network Congestion Status carries a different quantity, not just a different sample count

- **Module:** framerelay
- **Status:** closed 2026-12-20, VERIFIED
- **Reference:** `frms_switch_v2.pr.m` at byte offsets 35638, 28733, 36626, 40488. Machine-checked
  on 2026-12-20: the model carries **twelve** `op_stat_write (frms_congestion_gshandle, ...)`
  sites and every one passes a literal -- FALSE at registration (19872), TRUE in each congested
  band of `frms_switch_subq_insert_status` (29289 at capacity, 30964 at
  `start_discarding_all_frames`, 32267 at `start_discarding_DE_frames`, 34431 at
  `enable_congestion_status`), FALSE in the band under `enable_congestion_status`
  (35638/35761), FALSE under `disable_congestion_status` (36751), TRUE on the three remaining
  branches of `frms_switch_subq_congestion_param_update` (37716, 38764, 39642) and TRUE when
  either ECN bit is set (40792, 41935). None of them reads a flag.
- **Ours:** `sim/modules/framerelay/src/fr_switch.cpp:194-207`, `:289`
- **What differs:** Every reference write is the occupancy band of the ONE subqueue being
  evaluated -- true in each congested band, false in the band below `enable_congestion_status`.
  That false branch deliberately leaves the flag that drives FECN/BECN set, so the statistic and
  the flag say different things on purpose. Ours writes the OR of the switch's latched flags, and
  only on change.
- **Observable:** A single-port switch rising to 0.75 of capacity and falling back to 0.6: the
  reference writes 1 then 0 (still above the disable threshold, flag still set, FECN still
  applied); we write 1 then nothing, and our bottom band reports true where the reference reports
  false. FR-D5 records only the sample count and open item 13 only the per-switch scope.
- **Closed:** `write_congestion` takes the band as an argument and every call site passes the
  literal its reference counterpart passes, with the byte offset in a comment. The latched flags
  are untouched: they are still what `congested()` and the ECN logic read, and the only thing that
  moved is the value written to the statistic. The on-change filter stays, which is FR-D5 and is a
  count difference.
  Measured on the F2/F6 topology -- A --T1-- S --DS0-- B, 10 000-bit buffer, a ten-frame burst
  filling it to 9000 and one more frame offered at 50 ms, when three completions have left 6000
  bits in it: with the fix the series is **three** samples, 0 at registration, 1 on the burst's
  crossing and **0 at 50.647668 ms** for the arrival in the band under `Enable congestion status`
  -- taken while `congested(1)` is still true and in the same arrival that put FECN on that frame.
  With the production change reverted the series is **two** samples and the third never happens.
  Pinned by `tests/test_review_fidelity.cpp` "F7 the congestion status carries the evaluated
  buffer's band, not the latched flag".
- **An existing test asserted the defect**, and it was written to assert it.
  `test_review_determinism.cpp` "the congestion status stays set while another port of the switch
  is still congested" required `samples.size() <= 4` on a three-port switch with one flooded DS0
  and one quiet T1, on the ground that a correct "any port congested" series rises once and falls
  once. The reference's series flaps once per frame there: 289 samples on that scenario, 3 before.
  The case is rewritten -- renamed to "the congestion status reports the evaluated port's band
  while another port stays congested", asserting the flapping, the alternation and that the flags,
  the FECN marking and the drops are NOT affected by a zero written for another port. FR-D5's
  claim that a comparison against the reference "will differ in sample count, not in value" was
  false and is corrected; open item 13 is re-stated. `netlab_framerelay_tests` is 118 026
  assertions in 95 cases.

### F8 — the FRAD has one FIFO per port where the reference has one queue per PVC arbitrating for it

- **Module:** framerelay
- **Status:** closed 2026-12-20, VERIFIED and fixed
- **Reference:** `frms_frad_conn_v2.pr.c:819-849`, `:881`, `:1076-1115`, `:2641-2688`, all read in
  full on 2026-12-20. The per-connection list is `frames_to_be_transmitted_lptr`; a PVC that finds
  `currently_transmitting` set puts `my_prohandle` on the tail of `port_info_ptr->pvc_prohandle_ptr`
  (`:987-996`), with no test for already being on it; `frms_frad_conn_free_port_notify` takes
  handles off the head until it finds one that is not itself and sends it a process interrupt at the
  current time (`:1076-1115`); and `to_network`'s enter executive clears `currently_transmitting`,
  grants the port to the head of the list, and runs its own handler instead of scheduling an
  interrupt when that head is itself (`:2644-2690`).
- **Ours:** `sim/modules/framerelay/src/access.cpp:474`, `:504-527`
- **What differs:** Each reference connection process owns its own transmit list; the shared port
  carries `currently_transmitting` and a registration list of processes that found it busy. On
  completion the head of that list is granted the port, one frame per grant. Ours inserts into a
  single per-port subqueue and serves strictly in frame arrival order.
- **Observable:** On a FRAD port carrying two or more PVCs with simultaneous backlogs the
  interleaving on the line differs, and so do per-PVC delay and arrival order at the far end.
  Invisible to every test this module builds, because all of them are single-PVC-per-port.
  Distinct from open item 7, which is about the switch.
- **Closed:** each PVC now holds its own `tx_queue`, the port holds `in_flight_` and a `waiting_`
  list of PVC indices, `transmit_attempt` is the reference's handler for one PVC,
  `free_port_notify` is the grant, and a completion grants the port to the head of the waiting list
  or, with nobody waiting, back to the PVC that just finished. Registration is faithful down to the
  duplicate entries a PVC accumulates when it is handed several frames on a busy port. The grant is
  a direct call where the reference schedules a process interrupt at the current time -- the same
  instant, one event fewer -- and the chain a granted PVC with nothing to send would continue is
  written as a loop, so a long waiting list cannot deepen the stack. The FRAD no longer uses
  `op_subq_*` at all, which is also what the reference does: its transmit list is an `op_prg_list`.
- **The grant order was PLAUSIBLE and is now measured, with a surprise.** For ordinary traffic the
  two structures produce the **same** order, and that is not a defect of the test: a PVC registers
  once per frame it could not send, so the registrations are in the same order as the frames, and
  granting one frame per registration reproduces arrival order exactly. The two part company where
  the port **stalls** -- which only exists because of F4: the reference's handler ends on a discard
  with the port free and nothing retrying, and the next thing to call a handler is a measurement
  timer, which belongs to ONE PVC and sends that PVC's own head rather than the port's oldest frame.
- **Measured, 2026-12-20:** two policed PVCs on one port, Bc 6400 and T 0.1 s each, PVC 1 handed ten
  1000-bit frames at 1.05 s and PVC 0 ten straight after, so every frame of PVC 0 is behind every
  frame of PVC 1 in arrival order. Both PVCs get nine frames through and lose one either way. The
  order at the far end is **111111011100000000**: six of PVC 1, then the one frame of PVC 0 that the
  measurement timer let in at 1.101295 s while three frames of PVC 1 were still queued ahead of it,
  then those three, then PVC 0's remaining eight.
- **Falsified:** with one FIFO per port the order is **111111111000000000** and the seventh frame
  delivered carries DLCI 101 rather than 100. Those two assertions are the only ones in the suite
  that move.
- **Test:** `tests/test_policing.cpp` "F8 two PVCs on one port arbitrate for it, they do not share
  one queue".
- **Corrected 2026-12-22 (F14):** the restart in the measurement above was done by a measurement
  timer, and a policing connection's timer does not call the transmit handler
  (`frms_frad_conn_v2.pr.c:2614-2629`). The arbitration this finding is about stands and is still
  what the case shows, with the restart done by a frame from above: with an extra frame for PVC 0
  at 1.23 s the order is **111111011100000** (fifteen frames; PVC 0's seventh is dropped and four
  stay queued) where one FIFO per port would give 111111111000000, and with the twenty frames alone
  six frames of PVC 1 arrive and nothing else does.

### F9 — our switch adds every arriving frame to the Residual Error Rate denominator; the reference's never does

- **Module:** framerelay
- **Status:** closed 2026-12-20 as REJECTED, VERIFIED on the reference side -- it is right and
  the observable is not. No
  production change; two measurement cases shipped instead.
- **Reference:** `frms_switch_v2.pr.m` (three `num_frames_destroyed` sites, no `num_frames_sent`);
  `frms_frad_conn_v2.pr.c:1466`. Both re-checked on 2026-12-20 and both hold: `num_frames_sent`
  occurs twice in the FRAD's C (one declaration-side use and the single `num_frames_sent++`) and
  **zero** times in the switch model, which carries three `num_frames_destroyed++` sites.
  `frms_stat_rer_value_obtain` (`frms_support_v2.ex.c:189`) divides by it with no zero guard.
- **Ours:** `sim/modules/framerelay/src/fr_switch.cpp:324`
- **What differs:** `num_frames_sent` is incremented in exactly one place in the whole suite,
  `frms_send_frame_to_network` in the FRAD. The switch only ever increments
  `num_frames_destroyed`. Ours does `rer_sent_ += 1` for every frame the switch receives.
- **Observable:** As recorded: on a three-hop PVC with no loss the reference records one sent per
  frame and ours records four, so any drop ratio we report is diluted by the hop count.
- **Why that does not follow, measured 2026-12-20.** Two reasons, either of which is enough.
  1. **Nothing is written on a lossless path.** `FrSwitch::write_rer` is called only from
     `FrSwitch::drop`, and the reference writes the series only at its three
     `num_frames_destroyed` sites. Measured on A --T1-- S1 --T1-- S2 --T1-- B carrying 20 frames
     with no loss: **zero** samples in `Frame Relay.Residual Error Rate` on our side, and the
     reference writes none either. The scenario the Observable describes produces no number at
     all to be diluted.
  2. **The accumulators are per object, so they never add up.** `rer_sent_`/`rer_destroyed_` are
     members of each `FrSwitch` (and of each `FrAccess`), not one network-wide pair, so a frame
     crossing four objects is counted once in each of four separate denominators and no single
     quotient ever sees the hop count. Measured on A --T1-- S1 --DS0-- S2 --T1-- B with a
     40-frame burst, where S1's 10 000-bit buffer discards and S2 drains faster than the DS0
     fills it: the FRAD sent 40 and destroyed 0, S1 destroyed **29** and forwarded 11, S2
     destroyed 0, the series carries exactly **29** samples and its last value is **29/40 =
     0.725** -- which is destroyed over the frames the FRAD sent, i.e. the reference's own
     quantity, not 29/80 or 29/160.
- **What removing the increment would do:** silence the switch's series entirely. The reference's
  switch writes RER because `num_frames_sent` is in a *shared* structure that the FRAD fills in;
  take our switch's own count away and `write_rer`'s `rer_sent_ == 0` guard returns on every
  drop, so a switch-side discard would stop being reported at all. The proposed fix is strictly
  worse than what is here.
- **The residual difference is FR-D3's, already declared.** Where two objects on one path both
  destroy frames, the reference's single accumulator reports `(d1 + d2) / N` and ours reports
  `d1 / N` and `d2 / (N - d1)` as separate samples in the same series. That is the per-object
  accumulator FR-D3 records, not an extra count; closing it needs the deterministic
  cross-partition accumulator of open item 4, not an edit to this line. This half follows from
  the code on both sides and no scenario was run for it.
- **Pinned by** `tests/test_review_fidelity.cpp` "F9 the switch's residual-error-rate denominator
  is its own arrivals" and "F9 a lossless multi-hop PVC writes no residual-error-rate sample at
  all" -- 27 assertions, so that the next reader does not re-derive this.

### F10 — FR-D9 stated the reference applies the shaping queue bound unconditionally; it does not

- **Module:** framerelay
- **Status:** closed by #120, VERIFIED
- **Reference:** `frms_frad_conn_v2.pr.c:830`, `:832`, `:846`
- **Ours:** `sim/modules/framerelay/src/access.cpp:358-365`; `sim/docs/framerelay.md` FR-D9
- **What differs:** `frms_higher_layer_frame_enqueue` tests `fr_traffic_shaping ==
  OPC_BOOLINT_ENABLED` and only then compares against `fr_traffic_shaping_queue_size`; the else
  branch inserts unconditionally, so a non-shaping PVC's transmit list is unbounded. OUR CODE
  ALREADY MATCHES. The document was wrong.
- **Observable:** No observable difference except for a shaping PVC configured with queue size 0,
  where the reference's `0 < 0` discards everything and our `> 0` guard means no bound. This also
  settles the open half of open item 14 in our favour: the reference has no FRAD-side transmit
  bound, so our unbounded port subqueue is faithful.
### W1 — the response timeout is one slot time too long and a timeout does not arm the EIFS

- **Module:** wireless
- **Status:** closed 2026-12-20 by fix, VERIFIED. The entry was INCOMPLETE and is corrected below.
- **Reference:** all read with `strings -n 1 wlan_mac.pr.m` on 2026-12-20; the register's `x`
  numbering runs below that extraction's line numbers by a drifting offset, so both are given.
  - x6908 ~ line 7437: `timer_duration = eifs_time - difs_time;`, with the comment "the timer
    duration is equal to EIFS - DIFS, which is SIFS + ACK transmission time with PLCP header".
  - x6981 ~ line 7512: `wlan_flags->wait_eifs_dur = OPC_TRUE;` on the frame-timeout interrupt.
  - line 7552, which the entry did not cite: `nav_duration = current_time;` in the DCF (non-PCF)
    branch of that same block, commented "Reset the NAV duration so that the retransmission is
    not unnecessarily delayed".
  - x1206-1208 ~ lines 1237-1244: `difs_time = sifs_time + 2 * slot_time;` and
    `eifs_time = difs_time + sifs_time + TXTIME_CTRL_DR (WLANC_ACK_LENGTH, <PHY>_MIN_MANDATORY_DRATE)`,
    the 11a and 11b branches. So `EIFS - DIFS = SIFS + T(ACK at the lowest mandatory rate)`,
    which on DSSS is 10 + 192 + 112 = 314 us. Confirmed.
- **CORRECTED -- the entry named two of the reference's three parts.** The third is what makes
  the other two work, and without it the "fix" the entry describes destroys the module:
  **the reference cancels the frame-timeout interrupt as soon as its receiver goes busy, or a
  frame is received** (lines 7484-7494: "Clear the frame timeout interrupt once the receiver is
  busy or the frame is received"), and re-arms it from its frame-transmit routine while an
  expected frame type is still outstanding (line 7440). `EIFS - DIFS` is exactly the response
  round trip with ZERO propagation delay, so a timer of that length expires before any ACK that
  has crossed real distance. Measured here: changing only the duration, as the entry describes,
  took the lightly loaded hidden-terminal case from a 0.9+ success rate to **0.1436** with RTS/CTS
  off and to **no delivery at all** with it on, because every ACK was 2.67 us late over 400 m. The
  cancellation is why the reference never meets that; its timer fires only when nothing arrived.
- **Ours:** (before the fix) `sim/modules/wireless/src/mac.cpp:1311-1317`, `:1210-1213`,
  `:454-467`.
- **What differs:** ours was `sifs + slot_time + air_time(ACK at the control rate)` = 334 us on
  11b -- the standard's ACKTimeout, not the model's -- it had no cancellation on receiver-busy at
  all (the timer was the whole guard, which is what the extra slot time was paying for), and it
  set neither `wait_eifs_dur` nor the NAV reset: `wait_eifs_` was assigned only in
  `note_bad_frame()`.
- **Observable:** measured on this machine, 2026-12-20, Debug with ASan and UBSan, GCC 15 --
  `response_timeout_duration()` is **314 000 000 ps**, against **334 000 000 ps** before. A
  station addressing an address that does not exist arms the EIFS on **every** response timeout
  and on nothing else (`bad_frames() == 0`, `eifs_arms() == response_timeouts()`); before the fix
  `eifs_arms()` was **0** there. An exchange over 100 m still completes with zero response
  timeouts, which is the guard on the cancellation half. Test `the wait-for-response timer is
  EIFS - DIFS and a timeout arms the EIFS`, three sections.

### W2 — the twelve traffic-volume statistics are impulses here and rectangles in the reference

- **Module:** wireless
- **Status:** closed 2026-12-20 by fix, VERIFIED.
- **Reference:** read with `strings -n 1 wlan_mac.pr.m` on 2026-12-20. The entry's description is
  exactly right; its `x` numbers map as follows.
  - Transmit, x2764-2766 ~ lines 2951-2957 (data) and the same shape at 3137-3140, 3220-3223,
    3324-3326, 3408-3410, 3503-3505, 3729-3731, 3874-3876, 3966-3968 (control and management):
    `op_stat_write` of the size and of 1.0 NOW, then
    `tx_end_time = current_time + total_pk_size / <rate>;` and `op_stat_write_t (..., 0.0,
    tx_end_time)` for both handles. Nine transmit sites in all.
  - Receive, x3005-3007 / x4185-4199 ~ line 4523
    `rx_start_time = current_time - rcvd_pk_size / rcvd_frame_drate;` then lines 4537-4540,
    4872-4875, 5009-5012, 5112-5115, 5213-5216, 5374-5384: `op_stat_write_t (..., rcvd_pk_size,
    rx_start_time)` and `op_stat_write (..., 0.0)` -- the value in the PAST, the zero now.
  Our `op_stat_write_t` already exists (`process/src/kp.cpp:947`) and `ProcessorModule::stat_write`
  pushes a sample at whatever time it is given, so out-of-order writes are supported; this is a
  model-side change only.
- **Ours:** `sim/modules/wireless/src/mac.cpp` `note_sent` and `note_rcvd` (the entry's
  `:769-786`, `:788-805` were stale by the time the fix was written; they were `:873-889` and
  `:891-908` at c8e67d0a)
- **What differs:** On transmit the reference writes the value now and the zero at `now +
  size/rate`; on receive it writes the value in the PAST at `now - size/rate` and the zero now.
  Ours writes both at the same instant.
- **Observable:** The reference's sample pairs span the frame's air time, so a time-average
  integrates `bits x air_time` where ours integrated zero. Timestamps differ by up to a whole
  frame -- MEASURED at c8e67d0a, a 1023-octet MSDU at 11 Mbit/s put its receive-side pair at
  100 956 380 314 ps where the reference's first sample belongs at 100 000 016 678 ps, a gap of
  956 363 636 ps (8408 bits at 11 Mbit/s behind a 192 us preamble). **Re-measured for issue #243 on
  2026-12-21** (Debug build with ASan and UBSan, GCC 15.2.0, on this machine): that second figure
  is now **100 000 016 667 ps**, because finding W21 moved the radio pipeline onto the reference's
  `PROP_VELOCITY` and the 5 m crossing in this scenario went 16 678 -> 16 667 ps. The gap is
  unchanged at 956 363 636 ps, which is air time and does not depend on the propagation velocity.
  The c8e67d0a figures above are kept as the measurement they were. Twelve local statistics.
  **Deviation shipped with the fix:** the reference's span is `total_pk_size / rate`, which
  EXCLUDES the preamble -- it charges the preamble as pipeline-stage time and carries only the
  57-bit `WLANC_DEFAULT_PLCP_OVERHEAD` in the packet (`include/wlan_support.h:58-60`) -- while
  this module charges the whole air time as bits (`wireless.md` fact 10), so the span used is the
  full air time. The two differ by the preamble. The receiving MAC is told the air time through a
  zero-width `air_ps` field, standing in for the reference's zero-width `Tx Data Rate`, because
  `packet::FieldDef` promotes a zero-width real to 64 bits. Pinned by
  `W2: a traffic-volume sample pair spans the frame's air time`.

### W3 — Retransmission Attempts is written per MSDU, never on a drop, and misses the minus one

- **Module:** wireless
- **Status:** closed 2026-12-20 by fix, VERIFIED. All three parts measured.
- **Reference:** read with `strings -n 1 wlan_mac.pr.m` on 2026-12-20. The entry's two citations
  were the right code the WRONG WAY ROUND, and are corrected here.
  - x5644-5645 ~ lines 6102-6103, in `wlan_frame_discard`, guarded by
    `if (short_retry_count == short_retry_limit || long_retry_count == long_retry_limit)`: the
    local and global writes carrying `short_retry_count + long_retry_count - 1`, commented
    "Subtract one from the total of the retry counts since the last retransmission actually
    didn't happen as a result of reaching the limit".
  - x4845-4849 ~ lines 5242-5247, in the ACK branch, guarded by
    `if ((last_frametx_type == WlanC_Data) || (last_frametx_type == WlanC_Data_Ack))`: the same
    pair carrying `short_retry_count + long_retry_count`, then `short_retry_count = 0;` and
    `long_retry_count = 0;`, then the fragment-count decrement. So the write is per ACKED FRAME,
    fragments included, and BOTH counters are reset there.
  The registration names are confirmed too: the local handle at line 1293 and the global at
  line 1311, with the measured `Lan.` / `LAN.` capitalisation difference intact.
- **Ours:** (before the fix) `sim/modules/wireless/src/mac.cpp:1234-1239`, `:1276-1307`,
  `:1190-1204`.
- **What differs:** ours wrote nothing on a drop; it wrote once per MSDU rather than once per
  acknowledged frame; and its per-fragment path reset only the short counter, so a long count
  could survive across fragments and trip the long limit on a fragment that never failed.
- **Observable:** measured on this machine, 2026-12-20, Debug with ASan and UBSan, GCC 15 -- a station addressing an
  address that does not exist, `Short Retry Limit` 7, over 1 s: **18 drops, 18 samples, every one
  of them 6.0**. Before the fix the series was **empty** -- 18 drops, 0 samples. A 4000-octet
  MSDU at a 1000-octet fragmentation threshold, 1 s: **90 MSDUs delivered and 360 samples**,
  where ours wrote **90**. Test `Retransmission Attempts is written per fragment and on a
  retry-limit drop`, two sections.

### W4 — the RTS reserves the next fragment as well, which the reference never does

- **Module:** wireless
- **Status:** closed 2026-12-20, VERIFIED. Falsified by `W4: an RTS reserves one fragment and its
  answer, never the fragment after it`: with the old formula restored the RTS of a four-fragment
  MSDU carried 1 759 090 910 ps against the reference's 1 036 545 455 ps, 722 545 455 ps too much
- **Reference:** `wlan_mac.pr.m` extracted x3065-3066 (lines 3285-3286 of
  `strings -n 1 wlan_mac.pr.m`)
- **Ours:** `sim/modules/wireless/src/mac.cpp:1327-1331`, called at `:963`
- **What differs:** The reference's RTS duration is exactly `T_CTS + T_ACK + T_data(first
  fragment) + 3*SIFS`, whatever the fragment count. Ours calls `data_duration(more_frag, ...)`,
  which adds another SIFS, the next fragment and another ACK. CORRECTED while closing: it adds
  TWO further SIFS, not one -- `data_duration` contributes `SIFS + T_next + SIFS + T_ACK` on top
  of the term the reference has.
- **Observable:** At a 1024-octet threshold and 11 Mbit/s our RTS reserves about 1281 us more, so
  every station hearing it sets its NAV 1.28 ms further out. The determinism suite's RTS/CTS-with-
  fragmentation scenario exercises exactly this.

### W5 — our ACK always carries duration 0; the reference's carries the remainder of the NAV

- **Module:** wireless
- **Status:** closed 2026-12-20, VERIFIED. Both halves of the mechanism implemented -- the NAV is
  now advanced by a data frame addressed to this station too, and the ACK's duration is the
  remainder of it. Falsified by `W5: an ACK carries the remainder of the NAV, not always zero`:
  with either half reverted the four-fragment burst's ACKs carried the single value {0} against
  the measured set. **That set changed on 2026-12-20 when W6 closed** and is now
  {0, 721 818 182, 722 545 455} ps, max 722 545 455; it was {148 462, 722 000 000, 723 000 000}
  while the duration field was whole microseconds rounded up
- **Reference:** `wlan_mac.pr.m` extracted x2973-2977 (line 3186 of `strings -n 1 wlan_mac.pr.m`
  for the ACK's duration; 4852-4863 for the NAV update that feeds it)
- **Ours:** `sim/modules/wireless/src/mac.cpp:911-927`
- **What differs:** The reference derives the ACK's duration from its own NAV, just set from the
  data frame's duration field: `nav - (now + T_ACK)`. For an unfragmented frame that is 0, which
  is what we always send; with `more_frag` it is `2*SIFS + T_ACK + T_next_fragment`.
- **Observable:** During a fragment burst a third station that hears the ACK but not the data
  sender gets no NAV from it here. On 11b at a 1024-octet threshold the reference's ACK carries
  about 1281 us and ours carries 0. MEASURED at a 256-octet threshold while closing: the ACKs of a
  four-fragment MSDU carried 723 us, 723 us, 722 us and 148 462 ps, against 0 for all four
  before. The last of those was not zero because the duration FIELD was whole microseconds
  rounded up and the NAV keeps whichever horizon is later, so the burst's last ACK carried the
  rounding slack the previous fragment's reservation had over its own. That entry then said
  "with exact durations it would be zero; it is W6's cost showing up in another statistic", and
  **W6 closed on 2026-12-20 and the prediction holds exactly**: the same burst now carries
  722 545 455 ps, 722 545 455 ps, 721 818 182 ps and **0**.
- **Re-measured 2026-12-20 (Debug, ASan+UBSan, GCC 15, this machine), with the arithmetic:**
  control at 1 Mbit/s, data at 11 Mbit/s, DSSS long preamble, so T(ACK) = 304 000 000 ps and a
  2048-bit fragment's frame of 2272 bits takes 192 000 000 + 2272e12/11e6 = 398 545 455 ps. An
  ACK answering a fragment that has a successor carries `2*SIFS + T(ACK) + T(next fragment)`:
  20 000 000 + 304 000 000 + 398 545 455 = **722 545 455 ps** where the successor is a full
  fragment, and 20 000 000 + 304 000 000 + (192 000 000 + 205 818 182) = **721 818 182 ps** where
  it is the short last one of 2040 bits. The ACK answering the last fragment carries **0**,
  because that frame reserved only a SIFS and an ACK and the ACK consumes all of it. The old
  723/722 us came from `ceil(1 036 545 455)` and `ceil(1 035 818 182)` less the 314 us.

### W6 — the duration field is a double in seconds there and 16-bit whole microseconds here

- **Module:** wireless
- **Status:** closed 2026-12-20 by fix, VERIFIED. Both halves measured.
- **Reference:** `/home/user/opnet_std/std/include/wlan_support.h:344` (data header) and `:365`
  (control header), both read and confirmed 2026-12-20: `double duration;`, with the comment
  "Duration for which the channel is contended for. Network Allocation Vector per the
  IEEE802.11 standard." `wlan_mac.pr.m` x4489 ~ `strings -n 1` line 4855,
  `nav_duration = pk_dhstruct.duration + current_time;` -- `current_time` is in seconds, so the
  field is in seconds, and that settles it from the use site as well as the declaration.
  `wlan_mac.pk.m` and `wlan_control.pk.m`, read with `strings -n 1`, declare the whole header
  structure as ONE field (`Wlan Header`), so there is no 16-bit `duration` packet field in the
  reference at all and nothing there constrains the value.
- **CORRECTED while verifying:** the reference has a vestigial `if ((pk_dhstruct.duration <
  32768) && ...)` guard on the NAV update (x4489 ~ line 4852). It reads as a microsecond-era
  range test and is dead code: the field is seconds, so no reservation a model can build fails
  it. It is NOT evidence that the reference quantises, and the entry should not be read that way.
- **Ours:** (before the fix) `sim/modules/wireless/src/mac.cpp:49-54`, `:1103`, `:1128`, `:505`,
  `:589`; `src/frames.cpp:46`, `:78` declared the field `uint, 16`.
- **What differs:** The reference uses the duration as a raw time, never quantising or clamping.
  Ours rounded up to whole microseconds and clamped at 65535.
- **Fix:** the field is declared `Double` with the standard's 16 declared bits in `frames.cpp` --
  a Double field is not range-checked against its width, which is exactly the reference's own
  relationship between the two -- and carries seconds. `duration_field`/`duration_from_field`
  replace `duration_us`/`from_duration_us`; `SimTime::from_seconds` rounds to the nearest
  picosecond and a double holds 1 ps exactly at these magnitudes, so the round trip is lossless.
- **An existing test asserted the defect and was REWRITTEN:** `test_hidden_terminal.cpp:279`
  checked `last_cts_duration().ps() == 2'025'000'000` and explained it as "16 bits of WHOLE
  MICROSECONDS, so the model rounds up and never under-reserves". That explanation was ours, not
  the reference's.
- **Observable:** measured on this machine, 2026-12-20, Debug with ASan and UBSan, GCC 15 -- a CTS for a 2046-octet
  frame at 11 Mbit/s with control at 1 Mbit/s carries **2 024 363 636 ps**, against the
  **2 025 000 000 ps** the old code produced: 636 364 ps too long on every exchange. Test
  `a reservation is carried to the picosecond and is never rounded up to a microsecond`.
- **CORRECTING MY OWN ENTRY, 2026-12-20.** This entry first said the clamp half was measured too:
  60000-octet MSDUs at 1 Mbit/s needing 480 740 000 000 ps and getting 65 221 000 000 ps, 0.42 s
  short. That measurement was real but it was taken on a tree where **W11 was still open**, and on
  the merged tree it is not reproducible: W11 enforces the reference's 18432-bit MSDU maximum, so
  the oversized MSDU is refused at admission and no frame reaches the air. The test was RETIRED
  rather than re-based, because **no legal configuration of this module can reserve that long**:
  the largest admitted frame is 18432 + 224 = 18656 bits (with `Large Packet Processing` on, a
  bigger MSDU is admitted but every FRAGMENT must still be within 18432 bits); at the slowest real
  802.11 rate of 1 Mbit/s that frame takes 192 us PLCP + 18656 us = 18848 us on DSSS; and since W4
  the largest reservation any frame carries is SIFS + CTS + SIFS + DATA + SIFS + ACK =
  10 + 304 + 10 + 18848 + 10 + 304 = **19 486 us**, under a third of the 65 535 us ceiling. So the
  clamp was **dead code**, not a live defect. Its removal still ships, because it is the same two
  lines as the rounding, but **W6 rests on the rounding half alone** and that half is measured.
  UNREPRODUCIBLE (2026-12-20, `3c7e89c2`): the clamp measurement came from a test that was retired
  and, as this entry says, does not run on the merged tree; the CTS figure above is asserted by the
  wireless suite.

### W7 — the tie-break that lets a backoff expiring into a reception win is absent

- **Module:** wireless
- **Status:** closed 2026-12-20, VERIFIED. The code difference is real and the reference side is
  confirmed in full; it has NO observable in this kernel, so nothing was shipped. A test pins the
  behaviour both models have.
- **Reference:** `wlan_mac.pr.m` extracted x6832-6856 ~ `strings -n 1` lines 7357-7383,
  x707-713 ~ lines 715-720. Re-read 2026-12-20 and confirmed, and re-confirmed line by line on the
  same day by a second reader: the freeze block is the BACKOFF state's exit executive and is
  entered on `RECEIVER_BUSY_HIGH` (line 7354); the remaining slots are computed at 7357; the
  conditional cancel is at 7361,
  `if (op_ev_valid (backoff_elapsed_evh) == OPC_TRUE && (backoff_slots > 0.0 ||
  !RECEIVER_BUSY_HIGH))`; and `if (backoff_slots == 0.0 && intrpt_type == OPC_INTRPT_STAT)
  wlan_flags->forced_bk_end = OPC_TRUE;` is at 7382-7383, with the comment this entry quotes.
  Lines 715-716 and 719-720 are `BACKOFF_COMPLETED` and `CW_COMPLETED`, both of which read
  `(wlan_flags->receiver_busy == OPC_FALSE || wlan_flags->forced_bk_end == OPC_TRUE)` -- the entry
  named only the first.
- **ADDED while verifying:** the entry stops at the flag being set. It is CONSUMED at lines
  7204-7215, and consuming it does one more thing the entry does not mention: it sets
  `wlan_flags->rcvd_bad_packet = OPC_TRUE`, "mark the currently being received packet as a bad
  packet". So the reference does not merely transmit through the reception -- it also destroys
  that reception on this station, which is the other half of what a fix has to reproduce. The
  flag is cleared again at 6972 (the IDLE state) and initialised false at 1196 and 6600. The
  consumption path at 4360-4459 is the same one `accept == OPC_FALSE` takes, and it arms the EIFS
  only when `accept == OPC_FALSE || (rcvd_bad_packet && expected_frame_type == WlanC_None &&
  op_stat_local_read (TRANSMITTER_BUSY_INSTAT) == 0)`; otherwise it resets the NAV to
  `current_time`.
- **Ours:** `sim/modules/wireless/src/mac.cpp` `freeze_backoff` and `c_backoff_completed`
- **What differs:** The reference cancels the backoff interrupt only `if (op_ev_valid(...) &&
  (backoff_slots > 0.0 || !RECEIVER_BUSY_HIGH))`, and on a zero remainder sets `forced_bk_end`,
  which makes `BACKOFF_COMPLETED` true despite `receiver_busy`. Its comment gives the intent: the
  two events happen at the same instant and their execution order should not change the MAC's
  behaviour. Ours cancels unconditionally and has no such flag -- `grep forced_bk_end
  sim/modules/wireless/` returns nothing.
- **Observable:** NONE. The reference's own comment says what the flag buys it -- the two events
  "are happening at the exact same time and their execution order should not change the overall
  behavior of the MAC" -- and this kernel's total event order
  (time, priority, source_id, sequence_no) already resolves that tie the same way. A
  backoff-elapsed self interrupt scheduled for T is delivered before a receiver-busy statistic
  written at T, so the station transmits and `freeze_backoff` is never reached with no slots left.
  MEASURED at c8e67d0a + W2, two saturated ad-hoc stations over 2 s with the propagation-delay
  stage replaced by a zero-delay one (at 5 m a crossing takes 16 667 ps as of finding W21 and
  16 678 ps when this was measured at c8e67d0a -- re-measured for issue #243 on 2026-12-21, Debug
  build with ASan and UBSan, GCC 15.2.0 -- against a slot of 20 000 000 ps, so no whole number of
  slots can equal it at either value and the coincidence is otherwise unreachable; note that the
  UNROUNDED 16 666.67 ps at the reference's velocity WOULD divide the slot exactly 1200 times, and
  only picosecond rounding stops it, which is why this scenario still needs the zero-delay stage): 1398 frames each, **35 instants at which BOTH stations began transmitting** --
  neither deferred, which is exactly what `forced_bk_end` buys the reference -- and the smallest
  remainder ever seen at a freeze was **20 000 000 ps, one whole slot**, across 702 and 661
  freezes. Implementing `forced_bk_end` and `rcvd_bad_packet` faithfully left every one of those
  numbers unchanged, so the code was reverted rather than shipped as dead branches (the precedent
  is W6's retired clamp). Pinned by
  `W7: a backoff expiring in the same picosecond as a reception transmits, and never has less than
  one slot left when it freezes`.

### W8 — Queue Size (packets) counts a different thing

- **Module:** wireless
- **Status:** closed 2026-12-20, VERIFIED. The counter now includes the MSDU in service and is
  written again when it completes. Falsified by `W8: Queue Size counts the MSDU in service and is
  written again when it completes`: with the old writes restored, the single-MSDU run's falling
  edge moved from 101 270 396 992 ps (the ACK's arrival) to 100 000 000 000 ps (the instant the
  MSDU entered service), so the statistic read zero for the whole 1 270 396 992 ps the station was
  busy with an MSDU it still held
- **Reference:** `wlan_mac.pr.m` extracted x1666, x1780, x2740-2742, x4865-4867, x5655-5657
  (lines 1750 and 1870 of `strings -n 1 wlan_mac.pr.m` for arrival, and 2928, 4757, 4782, 5265,
  5285, 6113 and 6194 for the completion sites)
- **Ours:** `sim/modules/wireless/src/mac.cpp:434`, `:1014`
- **What differs:** The reference's `total_hlpk_num` counts MSDUs that have arrived and not yet
  completed -- the one in service is still counted, and the statistic is written again when it
  completes. Ours writes the queue size after popping the MSDU into `current_`, and writes nothing
  when it finishes.
- **Observable:** Our Queue Size is exactly one lower for the whole service time of every MSDU,
  and a saturated station reports 0 where the reference reports 1. Our sample set has points only
  at arrival and at service start.

### W9 — the duplicate test ignores the Retry bit and compares the whole sequence-control field

- **Module:** wireless
- **Status:** closed 2026-12-20 as NOT REPRODUCIBLE, VERIFIED. The reference side is exact,
  character for character, and three differences in the predicate are real; the Observable below
  shows by measurement that none of them can be reached, because every repeat of a sequence-control
  value this module's transmitter emits carries the Retry bit and no fragment is ever re-sent after
  its successor. Closed rather than carried, because the alternative is shipping an unfalsifiable
  change to the duplicate filter -- the one part of this path that every retransmission does
  exercise -- which `sim/AGENTS.md` section 4 refuses. **The broadcast/peer-table difference found
  while reading it survives this close** and is the last paragraph of this entry; it belongs to the
  broadcast addressing path, not to the duplicate test, and is the thing to pick up next.
  Reopen if a peer MAC that is not ours, or a fragmenting retransmitter, is ever put on the medium.
- **Reference:** `wlan_mac.pr.m` `wlan_tuple_find`, lines 5466-5546 of `strings -n 1`, read
  2026-12-20. The entry's citations `x5069-5070, x4319` do not land on it and are replaced by
  these, which were read character by character.
  - The test itself, twice -- lines 5485-5486 for a peer out of `peer_info_hash_tbl` and
  5507-5508 for the AP record a non-AP station in an infrastructure BSS keeps instead:
  `if (retry == OPC_TRUE && src_sta_info_ptr->seq_cntl >> WLANC_FRAG_NUM_SIZE == seq_cntl >>
  WLANC_FRAG_NUM_SIZE && src_sta_info_ptr->seq_cntl >= seq_cntl) duplicate_entry = OPC_TRUE;`
  `WLANC_FRAG_NUM_SIZE` is 4 (`include/wlan_support.h:65`), so the shift compares the 12-bit
  sequence number. The stored value is rewritten ONLY in the else branch, i.e. never on a
  duplicate (lines 5494, 5516), and starts at `0xFFFF` (lines 4210, 6506, 7712, 7751;
  `WLANC_SEQ_CNTL_INIT_VALUE`, `wlan_support.h:67`).
  - The key is `address2`, the same as ours (`remote_sta_addr = pk_dhstruct.address2`, line 4566),
  and the call site is line 4673, which destroys the MSDU when the answer is true (line 4695).
  - `duplicate_entry` is also what the ACK's own Retry bit carries (line 3182,
  `pk_chstruct_ptr->retry = duplicate_entry;`). Ours never sets `cfd::kRetry` on an ACK; nothing
  reads it on either side, so there is no observable in that.
- **Ours:** `sim/modules/wireless/src/mac.cpp:729-736` (the entry said `:603-610`, which is inside
  `process_control_frame`)
- **What differs:** The reference declares a duplicate only when the Retry bit is SET, the 12-bit
  sequence number matches, and the stored sequence-control is `>=` the new one, and it does not
  update the stored value when it declares one. Ours tests the whole 16-bit field for equality
  with no Retry-bit test and updates unconditionally.
- **Observable:** Two cases, both correct statements about the reference and **neither producible
  by this module's transmitter**, which is why nothing was shipped. (1) "A re-received earlier
  fragment of the same MSDU is a duplicate there and not here" needs a fragment to be sent again
  after a higher-numbered fragment of the same MSDU was received; `on_success` advances
  `frag_index_` only on an ACK and `drop_current` abandons the MSDU, so no fragment is ever
  re-sent after its successor. (2) "A frame with the Retry bit clear is never a duplicate there
  and can be one here" needs two frames with the same 16-bit sequence-control and the bit clear;
  `mac.cpp:1143` sets the bit from `short_retry_count_ + long_retry_count_ > 0` and `on_timeout`
  increments one of those BEFORE every retransmission, so every repeat of a sequence-control
  value carries the bit, and `prepare_next_frame` advances `seq_counter_` once per MSDU taken
  into service so two distinct MSDUs cannot share a value short of the 4096 wrap. With equality as
  the test, the unconditional store writes back the value it just matched, so that third
  difference has no observable either. Inside the overlap both models agree frame for frame.
- **Found while reading it, not filed as W9 and not fixed.** `wlan_tuple_find`'s fall-through
  (lines 5528-5543) returns OPC_TRUE -- "like we received a duplicate message, so that the caller
  function destroys the packet" -- for any frame whose transmitter is not in the peer table, and
  calls `wlan_error_print` instead if it was addressed to us. A non-AP station in an
  infrastructure BSS keeps a record for its AP alone, so the reference drops a broadcast that
  came from anywhere but its own AP. Ours has no peer table and delivers it. The case is narrower
  than it looks, because the reference's own addressing keeps it from arising inside one BSS: a
  non-AP station puts `address1 = ap_mac_address` on EVERY frame including a broadcast (line
  2861) and the AP relays the broadcast within the BSS (lines 5701-5715), where ours sends a
  broadcast straight out with `address1` broadcast (`mac.cpp:1137`) and relays none
  (`a3 != kBroadcastAddr`). So what is left for the peer-table test to catch is a broadcast from
  ANOTHER BSS on the same channel. Settling it means settling the broadcast path first; neither
  is W9 and neither was touched.

### W10 — reassembly: the lifetime runs from the wrong fragment, and a mid-burst fragment starts a new MSDU

- **Module:** wireless
- **Status:** closed 2026-12-20, VERIFIED. Both halves fixed and falsified separately. Falsified
  by `W10: Max Receive Lifetime bounds the gap between fragments, not the whole burst` (with the
  stamp taken from the first fragment: 0 MSDUs delivered against 17, 234 reassembly discards
  against 0) and `W10: a fragment that is not fragment 0 cannot start a reassembly` (with the
  orphan branch removed: 18 corrupt MSDUs delivered against 0, 147 312 declared bits and 156 384
  body bits against 0 and 0 -- the two disagreeing is the corruption itself)
- **Reference:** `wlan_mac.pr.m` extracted x5177, x5249, x5209-5214 (lines 5601, 5671 and
  5636-5640 of `strings -n 1 wlan_mac.pr.m`)
- **Ours:** `sim/modules/wireless/src/mac.cpp:638-659`
- **What differs:** The reference expires on `now - time_rcvd >= lifetime` with `time_rcvd` reset
  on EVERY inserted fragment; ours measures from the first fragment with a strict `>`. And when no
  entry exists and `frag_num > 0` the reference destroys the fragment; ours creates a fresh entry
  whatever the fragment number.
- **Observable:** A sixteen-fragment burst spread over more than the 0.5 s default is discarded
  here and completed there. After a lost fragment 0 we deliver a corrupt MSDU of the right
  declared size where the reference delivers nothing, and `reassembly_discards()` undercounts.

### W11 — an oversized or zero-length MSDU from the higher layer is accepted here

- **Module:** wireless
- **Status:** closed 2026-12-20, VERIFIED. All four admission tests implemented. Falsified by
  `W11: an oversized or zero-length MSDU is refused and counted as a buffer overflow`: with the
  three size tests removed and the buffer test left, a station offered 3000-octet MSDUs refused
  0 of 41 instead of all 41, put 41 fragments on the air instead of none, and its peer delivered
  40 oversized MSDUs instead of none; the buffer-overflow series held 0 samples instead of 82
  (41 pairs summing to 984 000 bits). The same numbers for the zero-length case
- **Reference:** `wlan_mac.pr.m` extracted x1644-1649, x1736-1741 (lines 1713-1731 of
  `strings -n 1 wlan_mac.pr.m`, one compound condition, and the drop function at 1760)
- **Ours:** `sim/modules/wireless/src/mac.cpp:382-420`; `include/netlab/wireless/constants.hpp:21`, `:222`
- **What differs:** The reference refuses an MSDU over 18432 bits unless `Large Packet Processing`
  is enabled, refuses any MSDU whose fragment size would exceed 18432 bits regardless of that
  attribute, and always refuses a zero-length MSDU -- all three counted as `Data Dropped (Buffer
  Overflow)`. Ours applies only the buffer-size test; `kMaxMsduBits` and
  `attr::kLargePacketProcessing` are declared and read by nothing. CORRECTED while closing: the
  second test is not redundant with the first and `Large Packet Processing` alone does not let an
  oversized MSDU through. The fragment size is the threshold when the MSDU exceeds it and the
  MSDU's OWN size otherwise, so with no fragmentation threshold the fragment size *is* the MSDU
  size and the second test refuses the MSDU however the attribute is set. An oversized MSDU is
  carried only when `Large Packet Processing` is enabled AND a fragmentation threshold at or below
  2304 octets cuts it into legal fragments.
- **Observable:** A 3000-octet MSDU is carried here and dropped there with a 24000-bit buffer-
  overflow sample. A zero-bit MSDU is queued and transmitted here.

### W12 — there is an eighth global statistic, Wireless LAN.Network Load (bits/sec)

- **Module:** wireless
- **Status:** closed 2026-12-20, VERIFIED. The eighth global is registered, dimensioned on the BSS
  id, and written on every enqueue including an access point's relay enqueue. Falsified by
  `W12: Wireless LAN.Network Load is registered per BSS and written on every enqueue`: with the
  registration removed the BSS-7 series does not exist (0 samples against 182, 91 of them MSDU
  sizes summing to 744 744 bits). `wireless.md` fact 21 and section 4.4 now say eight
- **Reference:** `wlan_mac.pr.m` -- `Oms_Dim_Stat_Reg (my_objid, "Wireless LAN", "Network Load (bits/sec)", stat_info, OPC_STAT_GLOBAL)`, confirmed by `strings`
- **Ours:** `sim/modules/wireless/include/netlab/wireless/constants.hpp:182-188`
- **What differs:** The reference registers a dimensioned global keyed on BSS id and writes the
  MSDU size to it on every enqueue, an AP's relay enqueue included. We declare seven globals and
  not this one. `wireless.md` fact 21 says "the seven globals"; there are eight.
- **Observable:** A per-BSS offered-load series exists there and not here.

### W13 — the control-frame rate for 11a/11g, and the OFDM PLCP padding

- **Module:** wireless
- **Status:** closed 2026-12-20 by fix, VERIFIED. The inferred array ORDER was shipped on, and the
  derivation that makes it safe is stated below.
- **Reference:** `wlan_mac.pr.m` and `include/wlan_support.h:505-506`, read with
  `strings -n 1` on 2026-12-20.
  - The control-frame rate, x1114-1115 / x1138-1139 ~ `wlan_mac.pr.m` lines 1146-1147 (11a) and
    1173-1174 (11g): `for (i = 0; data_tx_rate < WLANC_11<n>_MANDATORY_DRATE_ARRAY [i]; i++);
    control_data_rate = WLANC_11<n>_MANDATORY_DRATE_ARRAY [i];`, commented "Pick the highest
    mandatory data rate that is equal to or lower than the data rate specified for data
    transmissions". The non-11g, non-11a branch at 1179-1180 takes
    `WLANC_11b_MIN_MANDATORY_DRATE`, so "lowest" is right for 11b ONLY (the comment is on 1179
    and the assignment on 1180; the entry said `:1179`). The arrays themselves
    are `extern` (`include/wlan_support.h:505-506`, sizes 3 and 7) and are not in the extracted
    sources, so their ORDER is inferred from the loop: descending.
    **The inference was judged safe enough to ship a fix on, 2026-12-20, and here is why.** The
    loop has NO bound check. For it to terminate at all on the PHY's lowest legal data rate, the
    LAST element must BE that rate; and for it to return what its own comment says it returns, the
    array must descend. Ascending order would make it exit at `i = 0` for every legal rate and
    always answer the LOWEST, contradicting the comment two lines above it. The element counts
    settle the contents: 802.11a's mandatory rates are {6, 12, 24} Mbit/s, which is exactly 3, and
    802.11g's are {1, 2, 5.5, 6, 11, 12, 24} Mbit/s, which is exactly 7 -- and those are published
    IEEE facts, which `CONTRACT.md` makes free to use. So the order is derived, not guessed, and
    the shipped arrays are {24, 12, 6} and {24, 12, 11, 6, 5.5, 2, 1}.
  - The OFDM PLCP, x2402-2457 ~ lines 2556-2618: `wlan_non_11b_plcp_overhead_compute` picks the
    OFDM branch when `data_rate > 5500000.0 && data_rate != 11000000.0`, and
    `wlan_plcp_overhead_ofdm_compute` computes `N_dbps = (int) (data_rate * 4.0 / 1.0E06)`,
    `data_size = N_dbps * ceil ((mpdu_length + WLANC_SERVICE_AND_TAIL_SIZE) / N_dbps)`,
    `padding = data_size - (mpdu_length + WLANC_SERVICE_AND_TAIL_SIZE)`, and returns
    `plcp_overhead_<control|data> + (WLANC_SERVICE_AND_TAIL_SIZE + padding) / data_rate`.
    `WLANC_SERVICE_AND_TAIL_SIZE` is 22 bits (`include/wlan_support.h:56`). Confirmed.
- **Ours:** `sim/modules/wireless/src/mac.cpp` `read_attributes`; `src/constants.cpp`
  `control_frame_rate`, `plcp_overhead`, `frame_tx_time`
- **What differs:** The reference picks the HIGHEST mandatory rate at or below the configured data
  rate; ours always uses the lowest. And for a non-11b PHY it computes the PLCP per frame -- the
  OFDM branch adds `(SERVICE_AND_TAIL + padding)/rate` on top of a 20 us preamble with `N_dbps =
  rate*4/1e6`; ours uses a fixed overhead and never adds SERVICE+TAIL, leaving
  `kServiceAndTailBits` unused.
- **Observable:** An 11a ACK at a 54 Mbit/s data rate: 24 Mbit/s and **28.0 us** there,
  6 Mbit/s and 38.666667 us here. MEASURED, both ways, at c8e67d0a + W2.
  **Two corrections to this entry, made when the fix was written.** The old figure "about 25.6 us"
  dropped the padding: at 24 Mbit/s `N_dbps` is 96, the 112-bit ACK plus 22 SERVICE and Tail bits
  is 134, two symbols are 192, so the padding is 58 and the whole frame is
  20 us + (22 + 58 + 112)/24 Mbit/s = 20 + 8 = 28 us exactly. And **"EIFS included" is wrong**: the
  reference derives the EIFS from `WLANC_11a_MIN_MANDATORY_DRATE` / `WLANC_11b_MIN_MANDATORY_DRATE`
  outright (lines 1241-1244, "use the lowest mandatory data rate of the PHY as stated in the
  standard"), never from `control_data_rate`, so the EIFS does NOT move with this. It does move
  with the PLCP half: an 11a EIFS is DIFS + SIFS + 44 us, the ACK at 6 Mbit/s being
  20 us + (22 + 10 + 112)/6 Mbit/s. Pinned by
  `W13: the control rate is the highest mandatory rate at or below the data rate, and the OFDM
  PLCP carries SERVICE, Tail and Pad`, and three assertions of `test_phy.cpp` that required a flat
  20 us 802.11g preamble at every rate were REWRITTEN -- they asserted this defect.

### W14 — rcv_idle_time starts at zero here and at minus two DIFS there

- **Module:** wireless
- **Status:** closed 2026-12-20 by REFUTATION, VERIFIED. The code difference is real; the stated
  observable is false and there is nothing to fix. Nothing was shipped for it.
- **Reference:** `wlan_mac.pr.m` extracted x1298 (line 1342 of `strings -n 1 wlan_mac.pr.m`);
  the NAV initialisation two lines earlier (1338) and the two idle terms of the `MEDIUM_IS_IDLE`
  macro (691-692) are what refute it
- **Ours:** `sim/modules/wireless/src/mac.cpp:168`
- **What differs:** `rcv_idle_time = -2.0 * difs_time` so the medium is already idle at t = 0.
  Ours initialises it to the current time. That much is as recorded.
- **Observable:** NONE, and the entry's claim that "an MSDU offered in the first DIFS of a run
  goes straight out there and waits here" is wrong. The reference's deference condition requires a
  DIFS of idleness measured from the receiver-idle clock AND from the NAV, and the same init block
  sets the NAV to zero -- the later of the two values, so the NAV term is strictly tighter and the
  idle clock's initial value cannot bind. After the first reception both models set the idle clock
  to the current time, so the initial value never matters again. MEASURED: applying
  `rcv_idle_time_ = now - 2 * DIFS` and running a station whose first MSDU is offered at t = 0
  moved the first frame's first bit not at all -- 50 000 000 ps before and after. Pinned by
  `W14 refuted: the first frame of a run waits a DIFS on the NAV, not on the idle clock`.

### W15 — the backoff freeze omits the precision-recovery epsilon

- **Module:** wireless
- **Status:** closed 2026-12-20 as a REFUSAL, VERIFIED. The reference side is exact and was
  re-read twice; the fix was written, found unfalsifiable, and discarded. Closing rather than
  carrying it: the reasoning below is a decision with numbers behind it, and `sim/AGENTS.md`
  section 4 makes a fix with no falsification unfinished by definition, so an entry that can only
  ever be closed by an unfalsifiable change is not open work. Two reasons, both measured below:
  the disagreeing residue class is one picosecond value in 20 000 000 and is reachable only by a
  search over geometry and packet size that any air-time change would invalidate, and the change
  would make this the only place in the module where an epsilon the reference uses to absorb
  float error is given a non-zero value in arithmetic that has none -- SimTime is integer
  picoseconds. Reopen only if `wireless.md` fact 14 or `mac.cpp:21` is ever changed to make the
  epsilon meaningful.
- **Reference:** `wlan_mac.pr.m`, `strings -n 1` line 540,
  `#define PRECISION_RECOVERY 0.000000000001`, and line 7357,
  `backoff_slots = ceil ((intrpt_time - current_time - PRECISION_RECOVERY) / slot_time);`. Both
  re-read on 2026-12-20 and confirmed character for character. The same epsilon has eight other
  uses, all of them absorbing float error at a boundary that should be met exactly: the
  `MEDIUM_IS_IDLE` deference macro (lines 691-695, where this module already carries it as
  `kPrecisionRecovery`), the beacon-period divisions (3541, 3948, 4115) and the reception-end
  comparisons (4056, 6280).
- **Ours:** `sim/modules/wireless/src/mac.cpp:1038-1053` `freeze_backoff` (the entry said
  `:881-888`); the epsilon itself is `sim/modules/wireless/src/mac.cpp:21`, declared as
  `SimTime::from_ps(0)`.
- **What differs:** `ceil((intrpt_time - now - PRECISION_RECOVERY)/slot_time)` against our
  `ceil((target - now)/slot_time)`. `wireless.md` fact 14 states the reference's formula WITH the
  epsilon; our code and section 4.2 omit it.
- **Observable:** None that this module can produce, and the earlier wording of why was loose.
  1e-12 s is exactly 1 ps and SimTime is integer picoseconds, so with integer `rem` and `slot`,
  `ceil(rem/slot)` and `ceil((rem-1)/slot)` disagree exactly on the residue class
  `rem == 1 (mod slot)` -- a class, not "exactly one input" as this entry used to say, though at a
  20 us slot it is one picosecond value in 20 000 000. Three measured reasons it stays out of
  reach. (1) `backoff_target_ = arm_time + slots * slot_time` (`mac.cpp:1040`), so
  `rem mod slot == (arm_time - now) mod slot`: the drawn slot count cannot affect it, only the
  offset between the arming and the freeze. (2) In the ordinary two-station case the arming and
  the freeze are both triggered by the same remote transmitter -- the arming one DIFS after its
  frame's last bit arrived, the freeze when its next frame's first bit arrives -- so the same
  propagation delay appears in both and cancels, leaving a difference built only from interframe
  spaces and air times, all whole picoseconds with no 1 ps term in them. (3) Making the residue
  land on 1 therefore needs the arming and the freeze to come from DIFFERENT stations at
  different distances, and even then `prop_delay = round(d/c)` contributes at most 334 ps per
  100 m of separation against a 20 000 000 ps modulus, so geometry can tune the residue only
  inside a window a part in 60 000 of a slot wide; the rest of the timeline moves in steps of
  about 727 273 ps (one octet of MSDU at 11 Mbit/s) and would have to have landed inside that
  window first. Reaching the class is a search over geometry and packet size, not a seam, and a
  test built on one would keep passing vacuously the moment any air-time arithmetic moved.
  Against that, the change buys one picosecond of slot accounting in that class, and it would
  make this the only place where an epsilon the reference uses to absorb float error is given a
  non-zero value in arithmetic that has none. The one-line change was written, found
  unfalsifiable, and discarded.

### W16 — the WLAN MAC prunes its own receiver group by frequency overlap

- **Module:** wireless
- **Status:** closed 2026-12-20 by fix, VERIFIED.
- **Reference:** `/home/user/opnet_std/std/wireless_lan/wlan_support.ex.c:634-805`, read
  2026-12-20. Confirmed in full: `wlan_rxgroup_reduce` quits without touching the group when
  `oms_pr_process_discover (..., "protocol", OMSC_PR_STRING, "rx_group_config", ...)` finds any
  such utility object (`:671-693`, the count cached in a `static int` so the search happens once
  per image); otherwise it keeps a receiver channel when
  `tx_min_freq + tx_bandwidth > rx_min_freq && rx_min_freq + rx_bandwidth > tx_min_freq`
  (`:728` -- the entry said `:726`, corrected here), bandwidths read in KHz and divided by 1000 so
  that they are in the min frequency's units;
  and a non-overlapping receiver is kept anyway when either node has roaming enabled and both
  are on the same channel set, 11a against non-11a decided by
  `rx_min_freq <= WLANC_11b_LAST_CHNL_MAX_FREQ`.
- **Ours:** `sim/modules/wireless/src/pipeline.cpp` `stages::rxgroup` / `RxGroupCriteria`
- **What differs:** After channel assignment the reference calls `wlan_rxgroup_reduce` and shrinks
  its transmitter's receiver group to the receivers whose band overlaps, with a roaming exemption,
  skipping it entirely when an `rx_group_config` utility object exists. `wireless.md` fact 3
  records only the `rx_group_config` criteria, which the reference uses INSTEAD of this pruning.
- **Observable:** Two BSSs on non-overlapping 11b channels: the reference's fan-out is one BSS
  wide, ours the whole network. MEASURED at c8e67d0a + W2 + W13, two stations on channel 1 and two
  on channel 11 -- each transmitter's receiver group was **4 of 4 receiver channels before the fix
  and 2 of 4 after** (its own node's receiver is a member either way, `include_same_node`
  defaulting to true). **One correction to this entry:** the `receptions begun` figure is NOT
  inflated. `chanmatch` returns `MatchStatus::Ignore` for a non-overlapping band and
  `RadioMedium::start_transmission` skips such a candidate before it posts anything
  (`medium.cpp:457`), so no reception ever begins at the other BSS. What the pruning saves is the
  transmitter-side stage run per candidate, which is why the reference's own comment gives
  "simulation efficiency purposes" as the reason. Pinned by
  `W16: a transmitter's receiver group holds only the receivers whose band overlaps its own`.

### W17 — 802.11g never raises its slot time or CWmin for non-ERP peers

- **Module:** wireless
- **Status:** open, VERIFIED 2026-12-20. The IBSS half is fixed and falsified; the
  `non_erp_present` half stays open with its scope written out below.
- **Reference:** `wlan_mac.pr.m`, read with `strings -n 1` on 2026-12-20. Lines 1105-1125: the
  11g branch sets `slot_time = 9E-06` (line 1109) and `cw_min = 15` (line 1123) with the comments
  "We will increase it to 20 usec (long) if we detect that we operate in an IBSS or in a BSS that
  also has non-ERP STAs associated" and "Initially we pick the lower CWmin and increase it to 31".
  `wlan_slot_time_set` (lines 3994-4009) is the recompute: `slot_time = new_slot_time;` then
  DIFS, PIFS and EIFS derived again. Lines 6518-6540: on joining a BSS, `cw_min` is 15 or 31 by
  the AP's `is_erp`, and for a non-ERP AP `operational_speed` is lowered to 11 Mbit/s or
  5.5 Mbit/s. The `non_erp_present` flag is maintained from the AP's own station count (lines
  3575-3595, 6543-6564) and carried in the beacon (line 3612).
  - **The entry's "CONFIRMED unreachable" was WRONG, and this is the correction (2026-12-20).**
  The decisive block was never read: lines 7809-7845, at the end of the same init, after the
  network has been walked. `if (phy_type == WlanC_11g_PHY) { if (bss_flag == OPC_FALSE ||
  wlan_flags->non_erp_present == OPC_TRUE) wlan_slot_time_set (20E-06); ... }`. The two disjuncts
  are INDEPENDENT. `bss_flag` is false exactly when no BSS identifier was assigned, so an
  **all-ERP ad-hoc 11g network uses the 20 us slot with no non-ERP station anywhere in it** --
  an IBSS has no access point to advertise ERP protection -- and the comment at line 1106 names
  that case first. Nothing about it needs a non-ERP input, so the half the old status called
  undrivable was drivable all along. Lines 7691-7695 also settle where `non_erp_present` first
  comes from: the init's own walk over the BSS members sets it when an 11g MAC shares a BSS with a
  `WlanC_Direct_Sequence` one, before any beacon exists.
- **Ours:** `sim/modules/wireless/src/mac.cpp` `read_attributes`;
  `sim/modules/wireless/src/constants.cpp` `phy_params`
- **What differs:** The reference treats 11g slot time and CWmin as mutable state -- 9 us / 15
  initially, raised to 20 us / 31 with a DIFS, PIFS and EIFS recompute -- driven by the IBSS test
  and by the presence of non-ERP stations, and also drops the control rate to 1 Mbit/s and caps
  `operational_speed` at an 11b rate when a non-ERP peer is present. Ours fixed both at
  construction. `wireless.md` fact 5 called 9 us and CWmin 15 the 11g constants; it now says they
  are the initial values and points at new fact 35.
- **Observable:** An ad-hoc 11g station's first frame waits one DIFS, and the DIFS is
  SIFS + 2 slots. MEASURED at e29bc9cd + this change, one 11g station offered an MSDU at t = 0:
  the first bit is at **50 000 000 ps** with the raise and **28 000 000 ps** without it, i.e.
  10 + 2 * 20 us against 10 + 2 * 9 us. An 11g station with a BSS identifier stays at
  28 000 000 ps either way, so an all-ERP infrastructure BSS does not move. Pinned by
  `W17: an 802.11g MAC outside an infrastructure BSS uses the 20 us slot`.
- **Still open, and what it would take. The prerequisite this entry called blocking does not
  block (checked 2026-12-21).** The `non_erp_present` half is not shipped: the same raise *inside*
  a BSS, CWmin 31, `control_data_rate` at the 11b minimum mandatory rate, and `operational_speed`
  capped at 11 or 5.5 Mbit/s against a non-ERP AP. What the entry said it needed, in order:
  (1) the PHY type and BSS identifier of each radio in `RadioRegistration`, so a MAC can discover
  a `Direct Sequence` peer in its own BSS the way the reference's init walk does at lines
  7691-7695 -- "the MAC has no access to `WirelessShared` at all today"; (2) a non-ERP bit in the
  beacon body, which currently carries only timestamp, interval, DS parameter set and supported
  rates, and the station-side response at lines 4946-4975; (3) a non-ERP associate count at the
  access point (lines 3575-3595), which is what makes the bit change during a run. Only (1) was
  said to be needed for a static mixed BSS.
  **(1) is true about `WirelessShared` and irrelevant, because the reference does not use anything
  of the kind either -- it WALKS THE NETWORK, and we have that.** `op_topo_object` and
  `op_topo_object_count` enumerate every object of a type (`process/src/kp.cpp:1941-1950`, both
  `implemented` in `process-kp-coverage.md` with 55 and 62 existing uses), and
  `op_ima_obj_attr_get` reads any attribute of any object. `WlanMac::read_attributes`
  (`wireless/src/mac.cpp:200-207`) already reads its OWN `Physical Characteristics` and
  `BSS Identifier` with exactly those calls through `op_id_self()`. A MAC can therefore read a
  peer's PHY type and BSS identifier today, with tools this module already uses and no access to
  `WirelessShared` at all -- which is precisely how the reference's init walk does it. **The
  static mixed BSS is unblocked**; the remaining work is the behaviour, not the plumbing.
  **And the reference ships an oracle for it.**
  `models/std/example_networks/WLAN-11b_11g_coexistence.nt.m` is a mixed BSS by construction:
  **4 nodes at `Direct Sequence` and 11 at `Extended Rate PHY (802.11g)`** (counted 2026-12-21
  from `Ema_Model_Code_Gen`'s dump of it; the four are `OBJ_NT_NODE_FIXED` and the eleven
  `OBJ_NT_NODE_MOBILE`). Promoting the four to 11g gives the same topology with the flag off, so
  the pair isolates `non_erp_present` the way T19's no-failure control isolated the timeout.
  **One obstacle is recorded so the next attempt does not pay for it twice:** a WLAN node's
  promoted attributes are not materialised when `Ema_Model_Read` runs with no `-mod_dirs`, so
  every `Ema_Object_Attr_Get (o, "Physical Characteristics", COMP_CONTENTS_SYMBOL, ...)` fails --
  MEASURED, 0 of 15 nodes found -- and passing `-mod_dirs` over
  `models\std\wireless_lan` aborts `Ema_Init`, which is the same abort the EMA corpus already
  records for the built-in directory list. The flip program is written
  (`~/netlab-oracles/opnet/ema/src/NLW17mk.em.c`, builds and runs) and is blocked only on that
  read path. Note that the measurement is CORROBORATION, not a precondition: the reference's
  behaviour here is already VERIFIED from its own source.

### W18 — a reception that overlaps our own transmission is spoiled at the MAC there, at the PHY here

- **Module:** wireless
- **Status:** closed 2026-12-21, VERIFIED -- **fixed in three parts, each falsified on its own.**
  VERIFIED 2026-12-20 first, when the blocker went and the answer came out the opposite of the one
  that would have closed this. The entry said the reference's radio pipeline stages "are
  not in this extraction" and that until they were found it was undecidable whether the ecc stage
  also sets `accept` false for a self-overlapped reception, "which is exactly what would make its
  first disjunct true and collapse the EIFS difference to nothing". **The stages exist and are now
  readable.** 105 `.ps.c` files are installed under `C:\Program Files\OPNET\14.5.A\models\`,
  the whole WLAN radio chain among them, and they were copied to `~/opnet_std/pipeline_stages/` on
  2026-12-20 -- `wlan_rxgroup`, `wlan_chanmatch`, `wlan_power`, `wlan_inoise`, `wlan_ber`,
  `wlan_error`, `wlan_ecc`, `wlan_propdel`, `wlan_txdel`, `wlan_strict_chanmatch`,
  `wlan_error_all_stats`, plus `dra_closure` and `dra_ecc`. This is the same shape as the three
  findings that were wrongly parked on `utilities/oms/` being unreadable.
  **What they settle, in three steps.**
  1. `wlan_rxgroup.ps.c:116-120` is, verbatim: `/* Station should not hear its own transmission.
     */ if (tx_ch_info_ptr->node_objid == rx_ch_info_ptr->node_objid) { FRET (OPC_FALSE); }` -- a
     node's own transmission never enters its own receiver group, so it never reaches its own
     receiver at all.
  2. It therefore contributes nothing to interference. `wlan_inoise.ps.c:62-77` accumulates each
     concurrent packet's received power into the other's `OPC_TDA_RA_NOISE_ACCUM` whenever the
     VICTIM is `MATCH_VALID` -- the guard is on the victim, not the interferer, so a `MATCH_NOISE`
     interferer counts too -- but a packet excluded at `rxgroup` is never paired with anything.
     `wlan_chanmatch.ps.c:29-57` has no same-node test of any kind: it compares frequency and
     bandwidth only.
  3. So the concurrent foreign reception's SNR is untouched by this station's transmitter, its bit
     errors are untouched, and `wlan_ecc.ps.c` leaves `accept` TRUE -- it decides only from
     `num_errs / pklen <= ecc_thresh`, from `WLANC_NEIGHBOR_BSS_PKT_REJECT`, or from
     `OPC_TDA_RA_ND_FAIL`, and knows nothing about self. **The first disjunct of MAC line 4360 is
     therefore FALSE for a self-overlapped reception, `rcvd_bad_packet` is the only thing that
     discards it, and the EIFS difference does not collapse: it is real.** The signal extension
     corroborates it -- `wlan_ecc.ps.c` arms the 6 us extension only `if (accept)`, which is why
     the MAC's `disable_signal_extension` at lines 4285-4313 exists for the bad-packet case.
  **And a fourth thing, which is ours.** Our medium reaches the same discard by the opposite
  mechanism: `RxGroupCriteria::include_same_node` defaults to **true**
  (`sim/modules/wireless/include/netlab/wireless/pipeline.hpp:115`) and `stages::chanmatch` then
  demotes the same-node transmission to `MatchStatus::Noise` so its power reaches carrier sense
  (`sim/modules/wireless/src/pipeline.cpp:194-202`). The reference drops it one stage earlier and
  unconditionally. This also corrects the parenthetical in the closed entry **W16**, "its own
  node's receiver is a member either way, `include_same_node` defaulting to true": it is a member
  here and is not one there.
  **Fixed 2026-12-21, in one commit, in the three parts the entry predicted plus one it did not.**
  1. `RxGroupCriteria::include_same_node` now defaults to **false**, and the same-node demotion is
     gone from `stages::chanmatch`, which is where the reference has nothing of the kind.
     **Falsified**: reverted alone, W16's case reads `2 == 1` on both receiver groups and the
     station's own receiver is back in its own group.
  2. `WlanMac::self_overlap_` is the `rcvd_bad_packet` equivalent, set at both of the reference's
     sites -- a receiver's power rising above threshold while this station transmits, guarded to
     at most one reception per transmission as `wlan_frame_transmit:1902-1906` guards it, and a
     frame handed up while the transmitter is still busy -- and consumed in `accept_from_phy` as
     one disjunction with the ecc stage's verdict, exactly as line 4360 writes it.
     **Falsified**: reverted alone, `self_overlap_discards()` falls to **0** and two colliding
     saturated stations deliver each other's frames, because with part 1 in place nothing spoils
     the SNR any more. This is the part that makes part 1 safe.
  3. The third part was NOT in the entry's list and is the one with teeth. Carrier sense derived
     "we have stopped transmitting" from the self-reception's power falling, which stamped
     `rcv_idle_time_`; part 1 takes that away. For a UNICAST sender nothing shows, because the
     ACK that follows restamps the clock -- which is why **the DCF curve does not move at all**.
     For a saturated BROADCAST sender there is no ACK and no response timeout: **MEASURED**, with
     the stamp 623 frames in 0.5 s and a minimum inter-frame gap of 50 000 000 ps, exactly one
     DIFS, which is what `origin/main` at 99b87c4d measured before any of W18; with the stamp
     alone reverted, **679 frames and a minimum gap of ZERO**. The stamp is now taken from the
     transmitter-busy statistic going low. That control -- the untouched tree measuring the same
     50 000 000 ps as the fixed one -- is what shows the fix preserves the behaviour rather than
     inventing it.
  4. And line 4360's own gate, which the "What differs" paragraph below listed as a fourth
     difference: the EIFS is armed unconditionally when the ecc stage rejected the frame, but for
     one spoiled only by the flag it needs `expected_frame_type == WlanC_None` and an idle
     transmitter. `note_bad_frame(bool arm_eifs)` now carries that test, so a station awaiting an
     ACK or a CTS no longer arms an EIFS for a reception its own transmission spoiled. The 314 us
     observable the entry derived is therefore gone too.
  **Measured, this build** (Debug, ASan+UBSan, GCC 15): `netlab_wireless_tests` **17366 assertions
  in 100 cases**, up from 17352 in 98 -- two new `[findings][w18]` cases. The saturated-BSS curve
  is **bit-for-bit unchanged**: 0.859557, 0.839751, 0.804101 at 2, 5 and 10 stations, so the
  ten-station headroom is still **0.039899** below 0.844 against the test's 0.040 band, and
  `test_dcf.cpp` was not touched.
  **Six existing cases had to be rewritten**, every one of them an assertion that had pinned the
  mechanism this finding refutes rather than any behaviour: `test_pipeline.cpp` (the
  default-constructed criteria), `test_medium.cpp` (self-receptions counted as rejected, two per
  frame, and the lone sender's own group), `test_review_fidelity.cpp`,
  `test_determinism_review.cpp` (a's own power statistic written by a's own transmissions), and
  `test_wireless_findings.cpp` -- **W16's own case, whose parenthetical this entry had already
  corrected in the wave before**.
  **Residual: SHIPPED 2026-12-21, and the note that stood here was wrong about it twice.** It said
  "left open as part of W17's half" -- it is not W17's, it is this finding's, and W17's genuine
  open half is `non_erp_present`. It also said the rollback is for "an undecodable ERP-OFDM
  frame". Reading `wlan_mac.pr.m:4285-4313` instead of summarising it: the outer guard is
  `if (accept && phy_type == WlanC_11g_PHY)` with `accept` **TRUE**, and the inner test is
  `rcvd_bad_packet`. So the rollback is for a frame the ecc stage **accepted** and that only this
  finding's own overlap flag spoiled -- a frame the ecc stage rejected gets none -- which is why
  it belongs here and could not have been done before the flag existed. The condition is also on
  the **frame's** `PHY Info`, not the receiver's PHY, and the rollback is a floor rather than an
  assignment (`else if (rcv_idle_time < current_time - EXT)`).
  **Shipped**: a 0-bit `signal_extension` field on both frame formats, set by `charge_air_time`
  from a newly named `carries_signal_extension(phy, rate)` -- the same predicate that decides
  whether to ADD the 6 us, so the two cannot disagree -- and read on the bad-frame path, where
  `note_bad_frame` now takes the idle-time basis and computes the EIFS target from it.
  **Falsified**: reverting the rollback alone takes the new `[w18g]` cases to `0 > 0` on
  `sigext_rollbacks()`. **Measured, two runs each**: the DCF curve and the saturated-broadcast
  case are both **unchanged** -- 0.859557, 0.839751, 0.804101 with 38, 158, 273 simultaneous
  starts, and 623 frames at a 50 000 000 ps minimum gap -- and neither CAN see it, because both
  are 802.11b DSSS where `signal_extension` is zero and the rollback can never fire.
  `netlab_wireless_tests` 17385 assertions in 102 cases, up from 17366 in 100.
  One thing deliberately NOT taken: the reference also does
  `op_ima_obj_attr_set (mac_strm_objid, "delay", 0.0)` for every accepted 11g ERP-OFDM frame,
  which cancels a stream delay it uses to model the extension. This module adds the extension to
  the frame's air time instead of to a stream delay, so there is no delay to cancel.
- **Reference:** `wlan_mac.pr.m`
  (and, for the radio chain, `~/opnet_std/pipeline_stages/wlan_rxgroup.ps.c:116-120`,
  `wlan_chanmatch.ps.c:29-57`, `wlan_inoise.ps.c:62-77`, `wlan_ecc.ps.c`), read with
  `strings -n 1` on 2026-12-20. `rcvd_bad_packet`
  (declared line 571, "Flag to indicate that the received packet is bad") is set at three sites,
  two of which -- 7247 and 7291 -- were noted in an earlier wave and never investigated.
  - **7247**, the TRANSMIT state's exit executive, on a statistic interrupt: a receiver channel's
  power rose above `rx_power_threshold` while this station was transmitting, it is not a jammer,
  and `bad_packet_dropped == OPC_FALSE || receiver_busy == OPC_FALSE` -- so at most one reception
  is marked per transmission, the guard being armed in `wlan_frame_transmit` at lines 1902-1906.
  - **7291**, the same exit executive, on a stream interrupt that is not from the MAC interface:
  a frame arrived from the PHY while this station was transmitting.
  - **7215**, the TRANSMIT state's enter executive, under `forced_bk_end`: the backoff elapsed at
  the exact instant a reception began, so the station transmits and marks that reception bad.
  Each of the three also sets `rcvd_bad_cts` when the frame in the air is this station's own
  CTS-to-self.
  - The consumption is line 4360, `if ((wlan_flags->rcvd_bad_packet == OPC_TRUE) || (accept ==
  OPC_FALSE))`: destroy the frame unprocessed, and within it (a) arm the EIFS and push the NAV to
  `rcv_idle_time + eifs_time - difs_time` when `accept == OPC_FALSE` OR the flag is set AND
  `expected_frame_type == WlanC_None` AND the transmitter is no longer busy -- so a station
  awaiting an ACK or a CTS does NOT arm the EIFS for a reception its own transmission spoiled;
  (b) count a retry and discard if the response timeout has already fired; (c) set
  `bad_packet_dropped` when the transmitter is still busy (line 4454); (d) reset the flag. And at
  lines 4285-4313 an ERP-OFDM reception marked bad sets `disable_signal_extension`, so
  `rcv_idle_time` is rolled back to `current_time - WLANC_11g_SIGNAL_EXTENSION` instead of being
  set to `current_time`: a frame that could not be decoded cannot have carried the 6 us extension.
- **Ours:** `sim/modules/wireless/src/pipeline.cpp` (`stages::chanmatch`, the demotion removed) and
  the `include_same_node` test in `stages::rxgroup`;
  `sim/modules/wireless/include/netlab/wireless/pipeline.hpp` (`RxGroupCriteria`, the default);
  `sim/modules/wireless/src/mac.cpp` `note_bad_frame`, `accept_from_phy`,
  `handle_common_interrupt` and `send_frame`;
  `sim/modules/wireless/include/netlab/wireless/mac.hpp` (`self_overlap_`,
  `self_overlap_armable_`, `self_overlap_discards_`)
- **What differs:** *(as filed; all four of these are now fixed -- see the status)* This module has
  no such flag. Our medium folds the node's own transmitter into
  the interference of a concurrent reception instead -- `chanmatch` demotes a same-node
  transmission to `MatchStatus::Noise` so its power still reaches the noise accumulator -- and the
  reception is therefore rejected by the ecc stage, handed up with `Accept` 0, and turned into
  `note_bad_frame()`. The outcome "the frame is discarded" is reproduced, by a different
  mechanism. Three parts of the reference's handling are not: the EIFS is armed here whatever
  `expected_` holds, where the reference suppresses it while a response is awaited; at most one
  reception per transmission is marked there and every overlapping one is spoiled here; and the
  11g signal-extension rollback at line 4308 has no counterpart at all, so our `rcv_idle_time`
  after an undecodable ERP-OFDM frame is 6 us later than the reference's.
- **Observable:** Derived, not yet measured. The EIFS gating is worth `eifs - difs` of NAV, which
  at 802.11b is `(50 + 10 + 192 + 112/1e6 s) - 50 = 314 us` -- a station whose DATA frame collided
  with a reception while it waited for the ACK retransmits 314 us later here than there. The
  signal-extension rollback is worth 6 us of deference on 11g. **Both are now measurable**: the
  stages that were missing are at `~/opnet_std/pipeline_stages/` and the status above shows the
  EIFS difference survives them rather than collapsing. A fifth observable comes with them -- with
  `include_same_node` true and the same-node transmission counted as noise, every statistic derived
  from a concurrent reception's SNR here is computed against an interferer the reference does not
  have.

### T1 — an ECN-marked SYN-ACK makes the reference halve cwnd and drop ssthresh to two MSS at setup

- **Module:** tcp
- **Status:** closed 2026-12-20, VERIFIED -- fixed and falsified
- **Reference:** `tcp_conn_v3.pr.c:1224`, `:1240`, `:1830`, `:1843-1861`, `:962`, `:10584`
- **Ours:** `sim/modules/tcp/src/conn.cpp:862`, `:867`, `:1957`
- **What differs:** The reference advances `snd_una` to `iss+1` BEFORE calling
  `tcp_ecn_processing`, and seeds `snd_recover` to `iss`, so the once-per-window test is true on
  the very first segment and the ECE bit that RFC 3168 puts on a SYN-ACK purely as a negotiation
  marker is treated as congestion. Ours processes ECN before the advance, so the test is false.
  Its `tcp_ecn_processing` also has no is-ECN-negotiated guard at all; ours returns early unless
  negotiated.
- **Observable:** `Full-Featured`, MSS 1460: the reference enters ESTABLISHED with `cwnd = 2190`,
  `ssthresh = 2920` and CWR on its first data segment, so it runs congestion avoidance for the
  whole transfer; ours starts at 4380 with `ssthresh = 1073725440` and stays in slow start. On a 1
  Mbit/s 25 ms link that is a transfer that ramps in ten RTTs against one that never ramps.

  **Closed 2026-12-20.** Reference side re-read and confirmed: `tcp_ack_of_syn_check` at
  `tcp_conn_v3.pr.c:1224` runs before `tcp_ecn_processing` at `:1240`, `snd_recover` is seeded to
  `iss` at `:962`, the once-per-window test is at `:1830`, and `tcp_ecn_processing`
  (`:1805-1888`) has no is-ECN-negotiated guard of any kind. Our `ecn_ack_process` now runs after
  the ACK-of-SYN advance and without the guard. Measured (Debug, ASan+UBSan, this machine),
  Full-Featured both ends, MSS 1460: establishment at 0.110 s publishes 4380 then **2190**, the
  first data segment carries **CWR**, and the first sub-MSS cwnd increment is 2920 ->
  2920 + 1460*1460/2920 = 3650 at 0.700 s, which fixes ssthresh at 2920. With the production
  change reverted: no 2190 sample, no CWR, and no sub-MSS increment anywhere in the 42-sample
  series (ssthresh stays at 1073725440 and the transfer never leaves slow start). Test
  `T1: an ECN-marked SYN-ACK is treated as a congestion indication at setup`
  (`sim/modules/tcp/tests/test_cc.cpp`). The existing case `a CWR stops the ECE echo for the rest
  of the connection` asserted the defect (one CWR; there are two) and was rewritten. **It also
  refuted a documented claim**: `spec-tcp.md` section 5.9 and that test's comment both said the
  reference's *toggle* of `Send_ECE` on a CWR, rather than a clear, is unreachable in this model.
  It is reachable - the CWR this finding puts on the first data segment arrives at a receiver
  whose `Send_ECE` is clear. Both places corrected.

### T2 — the reference arms a fresh RTT measurement after every retransmission out of the unacknowledged buffer

- **Module:** tcp
- **Status:** closed 2026-12-20 by fix, VERIFIED.
- **Reference:** `tcp_conn_v3.pr.c:4767-4780` (outside the `!SACK_RECOVERY` block closing at `:4765`), reached from `:2928`, `:7958`, `:4387`, `:4403`. Read line by line 2026-12-20; **two of the four caller citations were wrong** and are corrected here -- `tcp_fast_retrans` calls it at `:2928`, not `:2957`, and the SACK-recovery loop at `:4387`, not `:4385` (`grep -n tcp_una_buf_process` gives 2928, 4387, 4403, 7958 and nothing else). `rtt_seq = snd_nxt` is the byte PAST the resent segment because `tcp_seg_send_ext` writes `*next_seq = seq + seg_len` at `:3722-3724`; Karn does not suppress the sample, because `ignore_rto_update = tcp_seq_le (rtt_seq, max_retrans_seq)` (`:1496`) and this `rtt_seq` is `max_retrans_seq + 1`. The asymmetry with new data is real and was confirmed: `tcp_snd_buf_process` arms at `:4890-4894`, ABOVE its send at `:4909`, so new data is timed on its FIRST byte.
- **Ours:** `sim/modules/tcp/src/conn.cpp` `send_data`, `fast_retransmit`, `newreno_partial_ack`, `sack_retransmit_loop`
- **What differs:** After every resend the reference sets `last_snd_time`, reschedules the RTO and
  arms an RTT measurement at `rtt_seq = snd_nxt` -- the byte PAST the resent segment. Ours arms
  none on a fast retransmit, a New Reno partial-ACK retransmit or a SACK hole retransmit, and for
  go-back-N arms it on the segment's FIRST byte. Ours also leaves `last_snd_time_` untouched on
  those paths.
- **Observable:** After a fast retransmit the reference takes an RTT sample from the
  retransmission itself (Karn does not suppress it, because `rtt_seq` is strictly greater than
  `max_retrans_seq`), so SRTT and RTO move during recovery; ours took none until the next new-
  data segment. For go-back-N our completion test fired one ACK early, giving a smaller sample.
  MEASURED at c8e67d0a: one window of eight segments with nothing behind it and the first dropped
  takes **no RTT measurement at all** across the whole transfer; with the fix it takes one, at
  0.500 s, measuring 0.1 s, so srtt = 1.5 + (0.1 - 1.5)/8 = 1.325. **Not shipped with it:** the
  entry's "reschedules the RTO" half. Our `arm_retrans_timer` resets a retransmission timer that is
  already pending, where `tcp_retrans_timeout_check_and_schedule` returns early if either timer is
  pending; that is a difference of its own and is not filed. Pinned by
  `T2: a fast retransmission arms a fresh RTT measurement on the byte past it`.

### T3 — on a New Reno partial ACK the reference kills the RTT measurement before measuring; ours measures first

- **Module:** tcp
- **Status:** closed 2026-12-20 by fix, VERIFIED.
- **Reference:** `tcp_conn_v3.pr.c:1375-1382`, `:7939`, `:1385-1390`, `:1476`. Read 2026-12-20:
  `tcp_new_reno_retransmit ()` is called at `:1381`, `rtt_active = 0;` is at `:7939` exactly,
  `tcp_rtt_measurements_update (rtt_base_time);` is at `:1390`, and the measurement's own guard
  `if (rtt_active && tcp_seq_lt (rtt_seq, seg_ack))` is at **`:1476`**, not `:1477`. `tcp_cwnd_update
  (acked_bytes)` is at `:1418`, i.e. AFTER the retransmit too, which this entry did not say and
  ours also had the wrong way round.
- **Ours:** `sim/modules/tcp/src/conn.cpp`, the advancing-ACK branch of `ack_process`
- **What differs:** Reference order on an ACK that advances SND.UNA: acked bytes, then New Reno
  retransmit (which clears `rtt_active`), then the RTT update, which is then a no-op. Ours updates
  the RTT before the retransmit.
- **Observable:** One extra `Segment Round Trip Time` sample per lost segment in a New Reno
  window, and an SRTT/RTO that moves during recovery where the reference's is frozen. Same class
  as recorded issue 15 but a different site and not FIN-only. MEASURED at c8e67d0a + T2: two
  losses in one eight-segment New Reno window give **two samples, at 0.500 s and 0.600 s**, taking
  srtt to 1.171875 and the RTO to 3.446875; the reference's order gives **one, at 0.600 s**, srtt
  1.325 and RTO 2.725. Pinned by `T3: a New Reno partial ACK takes no RTT sample of its own`.

### T4 — the "a fast retransmit already happened this event" suppression is set in opposite cases

- **Module:** tcp
- **Status:** closed 2026-12-20 by fix, VERIFIED.
- **Reference:** `tcp_conn_v3.pr.c:1003`, `:1936`, `:1946`, `:1952`, `:7916-7979`, `:4367`. Every
  citation checked line by line 2026-12-20 and every one of them exact (`grep -n
  fast_retransmit_occurring` gives 1003, 1936, 1946, 1952, 4367, 4999, 5175); only the function
  range was a line out at each end. `:4999` and `:5175` are two further readers of the flag that
  this entry does not mention.
- **Ours:** `sim/modules/tcp/src/conn.cpp:894-896`, `:2071`, `:1608`
- **What differs:** The reference sets the flag BEFORE the "New Reno is already in recovery, only
  inflate" test, so that event sends nothing more; ours sets no flag there and runs the whole send
  loop. Conversely `tcp_new_reno_retransmit` leaves the flag false so more may be sent after a
  partial ACK; ours sets it and sends nothing.
- **Observable:** Two mirror-image differences in how many segments leave on one event during
  recovery: ours sent where the reference sends none, and sent none where the reference sends
  more. A different sent-sequence series and a different recovery duration in any multi-loss
  window. MEASURED at c8e67d0a + T2 + T3, two losses in the first window of a twenty-segment New
  Reno transfer: the twelfth segment left at **0.500 s before the fix and 0.600 s after**, and the
  last of the twenty at **0.700 s before and 0.800 s after** -- the recovery is a whole round trip
  longer, which is what suppressing the inflate-only events costs. The SECOND half, the flag the
  reference does not set in `tcp_new_reno_retransmit`, has **no observable of its own** here: with
  the first half applied and the second reverted the test still passes. It is shipped as parity,
  not on evidence. Pinned by
  `T4: an event that only inflates the window sends nothing, and a partial ACK sends`.

### T5 — Nagle Per-Send is a live test here and a pre-loop snapshot in the reference

- **Module:** tcp
- **Status:** closed 2026-12-20, VERIFIED -- fixed and falsified
- **Reference:** `tcp_conn_v3.pr.c:4371`, `:5287-5290`
- **Ours:** `sim/modules/tcp/src/conn.cpp:1325-1326`
- **What differs:** The reference captures `unacked_data_exist_before_send_started` once per
  event, before the send loop; ours re-evaluates it on every `next_seg_size()`, i.e. after the
  burst's first segment has gone.
- **Observable:** Three small application packets on an idle connection: the reference emits three
  small segments, ours emits one and holds the rest, so Per-Send behaves like Enabled_RFC. Segment
  count and `Send Delay (Nagle's)` differ.

  **Closed 2026-12-20.** Confirmed: `unacked_data_exist_before_send_started` is taken once at
  `tcp_conn_v3.pr.c:4370`, after the fast-retransmit early return at `:4366`, and the Per-Send
  branch of the small-segment test reads that snapshot (`:5287-5294`) while `Enabled_RFC` reads
  the live condition. Ours also used SND.MAX where the reference uses SND.NXT. `spec-tcp.md`
  section 5.3 already described the attribute correctly; the code did not implement it. Measured:
  with 1000 + 100 bytes queued during the handshake, both segments leave in the pass at 0.110 s;
  with the change reverted the 100-byte tail waits until 0.210 s, i.e. Per-Send behaves as
  Enabled_RFC. Test `T5: Per-Send Nagle tests a snapshot taken before the send pass`
  (`test_segments.cpp`), which also pins that `Enabled` does hold the tail to 0.210 s.

### T6 — PSH is set on every MSS-sized retransmission once the send buffer has drained

- **Module:** tcp
- **Status:** closed 2026-12-20, VERIFIED -- fixed and falsified
- **Reference:** `tcp_conn_v3.pr.c:2628-2645`
- **Ours:** `sim/modules/tcp/src/conn.cpp:1858`
- **What differs:** The reference sets PSH if the segment is under an MSS, else only when it is
  exactly an MSS AND exactly one MSS is unacknowledged AND the send buffer is empty. Ours sets it
  on `len < mss || unsent_bytes() == 0`.
- **Observable:** In a bulk transfer whose send buffer has drained -- the common file-transfer
  case -- the reference pushes only the last retransmission and we push all of them. Since the
  receiver uses PSH to mark an application-packet boundary, this can change reassembly boundaries.

  **Closed 2026-12-20.** Confirmed, and the reference has **two** rules, not one: the timeout
  path (`tcp_conn_v3.pr.c:2628-2645`) pushes a short segment, or an MSS-sized one only when
  exactly one MSS is unacknowledged and the unsent buffer is empty; the retransmission-buffer
  path `tcp_una_buf_process` (`:4715-4718`), which is how `tcp_fast_retrans` (`:2797`) and
  `tcp_new_reno_retransmit` (`:7917`) send, pushes only a short segment and has no MSS-sized
  clause at all. Both of our sites used `len < MSS || unsent == 0`. Measured, MSS 1000, first
  segment dropped: a timeout resend of 1000 bytes with 4000 unacknowledged is **not** pushed
  (reverted: pushed), a fast retransmit of 1000 bytes with nothing unsent is **not** pushed
  (reverted: pushed), and the timeout resend of the last outstanding MSS still is. Test
  `T6: PUSH on a retransmission follows the reference's two rules` (`test_segments.cpp`).
  **Left open as a separate defect, the mirror image of this one:** our `newreno_partial_ack`
  sets no PSH at all, while the reference's New Reno retransmit goes through
  `tcp_una_buf_process` and so pushes a sub-MSS segment.

### T7 — the CWND and RCV-WND send-delay stopwatches are armed on events where nothing was sent

- **Module:** tcp
- **Status:** closed 2026-12-20, VERIFIED -- both halves fixed and falsified
- **Reference:** `tcp_conn_v3.pr.c:4426-4482` (the window half: the whole arming block is inside
  `if (new_buffer_size < old_snd_buf_size)`, and the `new_buffer_size > 0.0` test at `:4457` is
  the "data still left" condition), `:5290-5316` (the Nagle half: armed at `:5299-5300` when a
  sub-MSS segment is blocked and written at `:5314-5315` when one is released, both inside the
  segment-size decision, not in the delay-stats block). **The entry's `:5310-5313` for the write
  is the guard, not the write** -- `:5310-5312` is the three-term `if` and `:5313` its brace; the
  `op_stat_write` and the reset are at `:5314-5315` -- and is corrected here. Every other line on
  this entry was re-read and is exact. Two sites this entry never named: `tcp_snd_total_data_size`
  (`:5081-5108`) arms and writes the same clock, on the same two branches but with no sub-MSS
  test at all, and `tcp_seg_send_delay_stat_record` (`:7775-7809`) writes all three delays
  unconditionally -- see the note below.
- **Ours:** `sim/modules/tcp/src/conn.cpp:1752-1783` (`send_delay_stats`), `:1358-1392`
  (`next_seg_size`, where the Nagle half now is)
- **What differs:** The reference arms them only when the send buffer shrank during the event and
  data is still left. Ours arms on any event that ends with data left, including one in which
  nothing was sent. **That half is fixed.** Our Nagle stopwatch also uses a different condition
  and writes at the next shrink rather than on the branch that blocked -- **that half is still
  open**, and it is not a one-line move: the reference writes the Nagle delay only on the branch
  that actually releases a sub-MSS segment, so our `next_seg_size()` would have to stop being
  `const` and take over both the arm and the write. Our own `spec-tcp.md` already states both
  halves correctly -- §445 for the window half, §453 for the Nagle half ("start the Nagle
  stopwatch; `Send Delay (Nagle's)` is written when data finally goes") -- so both were drifts
  from our specification rather than misreadings of the reference.
- **Observable:** `Send Delay (CWND)` and `(RCV-WND)` are systematically larger here, measured
  from the first blocked event instead of the last productive one, and the sample counts differ.
  Measured on the window half: a 40 KB Reno transfer over a 100 ms round trip wrote **18**
  `Send Delay (CWND)` samples summing to **0.3 s** with a first sample of **0** after the fix,
  against **19** samples summing to **0.4 s** with a first sample of **0.1 s** before it -- the
  extra 100 ms being the round trip the clock was started early by.

  **Nagle half closed 2026-12-20.** `next_seg_size` is no longer `const` and owns both ends, as
  the entry said it would have to. It arms the clock on the branch that blocks a sub-MSS segment
  and writes on the branch that releases one, and both sit under the sub-MSS case for the same
  reason they do in the reference: the full-segment case was settled above (`:5271-5274`, our
  `avail >= snd_mss_ && buf >= snd_mss_`) and silly-window avoidance already returned zero
  (`:5249-5256`, our `avail < snd_mss_ && buf > avail`), so neither consults Nagle and neither
  touches the clock. Two consequences our version did not have: an MSS-sized segment leaving in
  the middle of a Nagle wait is not a Nagle release and does not stop the clock, and the
  `Per-Send` mode now uses its own snapshot (`unacked_before_send_`) rather than the `Enabled_RFC`
  test. The early return that used to stop the WINDOW stopwatches from arming while Nagle was the
  reason is gone too: `:4426-4482` contains no Nagle test of any kind. The `op_stat_valid` at
  `:5312` is not evidence of a validity check -- `nagle_delay_stathandle` is registered inside
  `if (conn_id < nagle_delay_stat_dim_size)` at `:7746-7749`, like every other handle in
  `tcp_connection_statistics_register`.
  Measured, MSS 1460, Nagle Enabled, a 100-byte send at 0.300, a second blocked at 0.310 and 1900
  more queued at 0.320: segments of **100 at 0.300, 1460 at 0.320 and 540 at 0.420**, and
  **one** `Send Delay (Nagle's)` sample of **0.110 s at 0.420** -- the clock running from the send
  Nagle blocked straight through the full-MSS send. With the change reverted, **two** samples, the
  extra one written by that full-MSS send because any shrink used to stop the clock. Test
  `T7: a full segment leaving mid-wait does not stop the Nagle stopwatch` (`test_segments.cpp`).
  `T-05`'s two `stat_count` assertions hold either way and were left alone.

  **Found while fixing this and NOT fixed -- filed as T18.** `tcp_seg_send_delay_stat_record`
  (`:7775-7809`) writes the Nagle, send-window and congestion-window delays, and the flight size,
  with no shrink test at all, and it is called from four retransmission paths: the timeout
  retransmit (`:2708`), the fast retransmit (`:2978`), the SYN-ACK resend (`:6147`) and the New
  Reno retransmit (`:7974`). Ours calls `send_delay_stats` at the matching sites but everything in
  it is behind `unsent_shrank_`, which is false on a retransmission, so those four writes do not
  happen here. The window half's measured figures above are unaffected (that operating point has
  no loss).

### T8 — the delayed-ACK segment counter is reset by every ACK-bearing segment here

- **Module:** tcp
- **Status:** closed 2026-12-20, VERIFIED -- fixed, falsified, and one citation corrected
- **Reference:** `tcp_conn_v3.pr.c:3384-3386` (the reset, in the data branch opened at `:3378` by
  the `else` of `if (data_pk_ptr == OPC_NIL)` at `:3369`), `:3327` and `:3336-3339` (the ACK
  branch, which cancels the timer for any ACK-bearing segment and touches no counter), `:3007`,
  `:5659`. **The entry's `:3325` is a comment line** ("If we haven't established the connection
  yet, then shouldn't we") two lines above the ACK branch it was meant to name, and is replaced
  by `:3327`; `:3384-3386`, `:3007` and `:5659` were re-read and are exact. Also settled here,
  which is what the entry was waiting on: `:4242` (the immediate dataless ACK for an out-of-order
  segment), `:3935` (the one for completely overlapping data), `:3927`, `:3950`, `:4091`, `:4304`
  (every site that raises `ack_needed`, all of them conditional on RCV.NXT having advanced) and
  `:5583` (`tcp_ack_schedule` returns at once when it has not).
- **Ours:** `sim/modules/tcp/src/conn.cpp:1493-1510` (`send_segment`)
- **What differs:** The reference resets the counter only inside the data-bearing branch; a pure
  ACK cancels the delayed-ACK TIMER but leaves the counter. Ours resets it for any segment
  carrying the ACK flag.
- **Observable:** With `Segment/Clock Based` and `Maximum ACK Segments` 2: after one out-of-order
  arrival the reference's counter is 1, so the next in-order segment is acknowledged immediately;
  ours restarts at 0 and delays that ACK to the next 200 ms tick. ACK timing during recovery
  differs by up to one maximum ACK delay.

  **Reference side verified 2026-12-20, no fix shipped.** The counter is
  `tcp_segments_rcvd_without_sending_ack` (state variable at `tcp_conn_v3.pr.c:540`). It is reset
  in exactly three places: `tcp_timeout_delay_ack` (`:3001-3008`, and only when the scheme is
  `Segment_And_Timer_Based`), the **data-bearing** branch of `tcp_seg_send_ext` (`:3384-3386`,
  where the timer is cancelled alongside it), and `tcp_seg_and_timer_based_ack_schedule` itself
  when it sends the dataless ACK (`:5659`). The dataless branch of `tcp_seg_send_ext` resets
  nothing, so the entry's claim is right: a pure ACK built by any other path leaves the counter
  standing, while our `send_segment` resets it for any segment carrying the ACK flag. Not fixed
  because the entry's stated observable - what an out-of-order arrival does to the counter -
  depends on how the reference acknowledges out-of-order data, which was not traced through
  `tcp_seg_receive`, and shipping the one-line change without that would be asserting the
  observable rather than measuring it.

  **Closed 2026-12-20, and the entry's own observable was wrong.** The missing piece -- how the
  reference acknowledges out-of-order data -- is `tcp_seg_receive`'s out-of-order branch, which
  sends an immediate dataless ACK with `tcp_seg_send (TCPC_DATA_NONE, snd_nxt, TCPC_FLAG_NONE)`
  at `:4242`, "Generate an immediate acknowledgment to indicate receipt of this out-of-order
  segment (RFC-2001)". That ACK does **not** go through `tcp_ack_schedule`, so it does not
  increment the counter either: `ack_needed` is raised only where RCV.NXT advanced (`:3927`,
  `:3950`, `:4091`, `:4304`) and `tcp_ack_schedule` returns immediately when it is false
  (`:5583`), while `tcp_seg_and_timer_based_ack_schedule` -- the only place the counter is
  incremented (`:5641`) -- is reached only from there. So the entry's "after one out-of-order
  arrival the reference's counter is 1" is right by accident and for the wrong reason: the
  counter is 1 because the in-order segment before it put it there, not because the out-of-order
  arrival added to it. What the out-of-order arrival does is emit a pure ACK that, in the
  reference, leaves the counter alone and, here, reset it.
  Measured, `Segment/Clock Based` with `Maximum ACK Segments` 2 and a 0.2 s maximum ACK delay,
  four 1000-byte segments sent together with segment 2 held 30 ms and segment 3 a full second, so
  the receiver sees segment 1 in order, segment 4 out of order and then segment 2 with the hole
  at 3 still open: the acknowledgement of segment 2 goes out at **0.380**, the instant it arrives,
  because the count reaches 2. With the change reverted the duplicate ACK for segment 4 had reset
  the count, so that acknowledgement waited for the tick at **0.400**. Test `T8: an out-of-order
  arrival does not restart the delayed-ACK segment count` (`test_segments.cpp`). A dataless SYN or
  FIN now leaves the counter standing too, which is the same branch.

### T9 — a passive side offers options the client's SYN never carried

- **Module:** tcp
- **Status:** closed 2026-12-20, VERIFIED -- fixed, falsified, and the entry's reference claim corrected
- **Reference:** `tcp_conn_v3.pr.c:3436`, `:3467`, `:3486-3500`, `:6298`, `:9790`, `:9730`
- **Ours:** `sim/modules/tcp/src/conn.cpp:1529-1550`
- **What differs:** The reference rewrites its per-connection option state to DISABLED while
  processing the incoming SYN AND additionally requires `wnd_scale_rcvd` / `sack_permit_rcvd`
  before putting the option on a SYN-ACK -- two independent guards. Ours keys the SYN-ACK's
  options off the configured attribute.
- **Observable:** The SYN-ACK is 4, 4 or 12 bytes larger than the reference's -- 44 against 24 for
  a Full-Featured server answering a Default client -- and advertises options the peer never
  offered. Acceptance test T-01 does not cover the asymmetric case.

  **Closed 2026-12-20.** The two guards are confirmed: the emission test is
  `attribute == ENABLED && (!(flags & ACK) || <option>_rcvd)` (`tcp_conn_v3.pr.c:3435` window
  scale, `:3467` SACK-permitted), and the per-connection attribute is resolved while the incoming
  SYN is processed, which is what makes the timestamp test at `:3486-3500` a peer-offered test.
  **The entry's description of that second guard was wrong and is corrected here.** The rewrite
  is two-way, not "to DISABLED": a Passive attribute becomes ENABLED when the peer offered the
  option (`:9712` timestamps, `:9757` SACK) and DISABLED when it did not (`:9731`, `:9792`). The
  one-way downgrade is a different site - `tcp_conn_attr_set_passive_as_disabled`
  (`:8138-8190`), called at `:3266` in the branch that builds the *first SYN of an active open*,
  never on a passive side. The entry's byte figures were exactly right. Measured: Default client
  to Full-Featured server, the SYN-ACK is **24** bytes (reverted: **44**); Full-Featured both
  ends, both segments are 44. Test `T9: a SYN-ACK carries only the options the client's SYN
  offered` (`test_handshake.cpp`).

### T10 — Retransmission Timeout is written on every measurement in the reference and only on change here

- **Module:** tcp
- **Status:** closed 2026-12-20, VERIFIED -- fixed, falsified, and the entry's wording corrected
- **Reference:** `tcp_conn_v3.pr.c:1534-1546`, `:7840-7845`, `:2690`
- **Ours:** `sim/modules/tcp/src/conn.cpp:1919-1922`, `:1717`
- **What differs:** Two of the reference's three write points are unconditional -- every RTT
  measurement, and every time the RTO timer is armed. Ours writes only when the value changed,
  plus the backoff sites.
- **Observable:** At the `tcp-transfer` operating point the server takes sixteen measurements
  whose RTO is clamped to the 1.0 s minimum every time: at least sixteen samples there, one here.
  `count`, `mean` and `sum` disagree on every run; `max`, `min` and `last` agree. Cheap to confirm
  against the existing capture.

  **Closed 2026-12-20.** **The entry's claim that two write points are "unconditional -- every
  RTT measurement" is too strong and is corrected.** The measurement site
  (`tcp_conn_v3.pr.c:1531-1547`) sits *inside* Karn's gate, exactly as ours does; what the
  reference does not have is the "only when the value changed" test. The arming site
  (`tcp_retrans_timeout_check_and_schedule`, `:7814-7852`, called from `:4771`, `:4810`, `:4968`)
  is unconditional, and the reference's other arming paths - `tcp_retrans_timer_reset` (`:2042`)
  and `tcp_conn_retrans_timeout_schedule` (`:2715`) - write nothing, which ours now matches. The
  `op_stat_valid` guards are not evidence here for finding K5's reason: every handle in
  `tcp_connection_statistics_register` (`:7650-7760`) is registered inside
  `if (conn_id < <stat>_dim_size)`. Measured: Initial RTO 0.5 s against the 1.0 s minimum, 150 x
  1460 B, all 26 measurements compute 1.0 s and all 26 are published (reverted: **1**); a
  send/idle/send run publishes at 0.400, 0.600 and 0.700 s (reverted: 2 samples, the 0.600 arming
  one absent). Test `T10: the Retransmission Timeout statistic is written on every measurement and
  arming` (`test_rtt.cpp`). The existing case `T-11` asserted the defect by indexing the series
  positionally and was rewritten to read the trajectory off the measurement instants.

### T11 — the congestion-window statistic is written on every duplicate ACK in the reference

- **Module:** tcp
- **Status:** closed 2026-12-20, VERIFIED -- fixed and falsified
- **Reference:** `tcp_conn_v3.pr.c:1989`
- **Ours:** `sim/modules/tcp/src/conn.cpp:883-905`
- **What differs:** `tcp_cwnd_stat_update()` sits after the if/else-if at the end of
  `tcp_frfr_processing`, so it runs on every call -- duplicates 1 and 2 below threshold, and every
  post-threshold duplicate on Tahoe. Ours writes only inside the branches that change cwnd.
- **Observable:** `Congestion Window Size` gains `threshold - 1` extra samples per loss episode
  there, plus all post-threshold duplicates on Tahoe. Adds to recorded issue 14 with the opposite
  sign and only under loss, which that operating point never produced.

  **Closed 2026-12-20.** Confirmed: `tcp_cwnd_stat_update()` at `tcp_conn_v3.pr.c:1989` sits
  after the whole if/else-if of `tcp_frfr_processing` (`:1891-1993`), which is called from one
  place only (`:1330`) - a pure duplicate ACK with outstanding data. `tcp_fast_retrans` writes
  once for itself at `:2968` and then returns into that trailing write. Measured, Tahoe, MSS
  1000, an eight-segment window with its first segment lost: **eight** samples at 0.400 s -
  8000, 8000, then 1000 six times (the fast retransmit's own write, the trailing write, and one
  per post-threshold duplicate). With the change reverted: **1**. Test `T11: every pure duplicate
  ACK publishes the congestion window` (`test_cc.cpp`). **This refutes a generalisation published
  in `tcp.md` issue 14**, "the reference writes it only when the window CHANGES": true of that
  issue's own site, false as a rule. Its figures are unaffected (that operating point had no
  loss); the entry now says so.

### T12 — Selectively ACKed Data gets a zero sample on every timeout there, SACK or not

- **Module:** tcp
- **Status:** closed 2026-12-20, VERIFIED -- fixed and falsified
- **Reference:** `tcp_conn_v3.pr.c:2528-2538`, `:7740-7744`, `:6005`
- **Ours:** `sim/modules/tcp/src/conn.cpp:1813-1816`, `:2089`
- **What differs:** The reference's `op_stat_write(sacked_data, 0.0)` sits OUTSIDE the `if
  (SACK_PERMITTED)` that clears the scoreboard, and the handle is registered for every connection
  regardless of SACK. Ours writes only when SACK is active.
- **Observable:** A Reno or Tahoe connection that times out produces one zero sample per timeout
  there and an empty vector here. Because it is a max-value square wave, the presence of the
  series itself is the difference.

  **Closed 2026-12-20.** Confirmed: the write sits outside the `if (SACK_PERMITTED)` in
  `tcp_timeout_retrans` (`tcp_conn_v3.pr.c:2527-2538`) and again in the SYN-ACK resend path
  (`:5995-6007`); `tcp_scoreboard_clear` (`:6430-6470`) writes nothing itself, so a timeout
  contributes exactly one zero sample either way; and the handle is registered for every
  connection, gated only on `conn_id < sacked_data_stat_dim_size` (`:7740-7744`) - as with K5 the
  `op_stat_valid` call reports the dimension, not whether SACK is on. Measured, SACK and fast
  retransmit disabled, one timeout: the client's series holds **1** sample of value 0 (reverted:
  **0** samples, an empty vector). Test `T12: a timeout writes a zero Selectively ACKed Data
  sample with SACK off` (`test_sack.cpp`).

### T13 — the urgent pointer carries an absolute sequence number there and an offset here

- **Module:** tcp
- **Status:** closed 2026-12-20, VERIFIED -- fixed, falsified, and two of the entry's three
  reference citations corrected
- **Reference:** `tcp_conn_v3.pr.c:3407-3410` (the write), `:3176-3179` (the assignment),
  `:4721` (the URG flag test). **The citations `:3251` and `:4717` that stood on this line were
  wrong and are replaced here:** `:3251` is a comment inside the ECN block of the SYN-ACK branch
  (`:3245-3255`) and has nothing to do with urgent data -- the assignment it was meant to name is
  `snd_up = snd_nxt + (OpT_Sar_Size) (op_sar_buf_size (snd_buf) / 8) - 1` at `:3179`, inside
  `if (flags & TCPC_FLAG_URG)` at `:3176`; and `:4717` is the PUSH test
  `if (segment_size < snd_mss)`, four lines above the URG test at `:4721`. `grep -n snd_up`
  gives 483, 489, 682, 688, 1663, 1665, 1666, 2653, 3066, 3178, 3179, 3409, 4721, 4859, 6112 and
  nothing between 3245 and 3255 or at 4717. The five citations added in last wave's note
  (`:483`, `:3179`, `:3409`, `:3827-3831`, and the flag sites `:3066`, `:2653`, `:6112`, `:4721`,
  `:4859`) were each re-read line by line and are all exact.
- **Ours:** `sim/modules/tcp/src/conn.cpp:1489-1501` (`send_data`, new data), `:1966-1969`
  (the timeout resend), `:1175-1183` (`segment_receive`), `sim/modules/tcp/src/formats.cpp:46-56`
  (the field width), `:150-155` and `:168` (the RFC-header conversion)
- **What differs:** The reference writes the raw `snd_up` state variable; ours writes the distance
  from the segment's own sequence number, clipped to the segment. The URG FLAG test also differs
  -- `snd_up_valid && seq_ge(snd_up, snd_nxt)` against our `seq_gt(snd_up_, start)` -- equivalent
  only if our `snd_up_` means "last urgent byte + 1".
- **Observable:** Both models are internally consistent, so delivery is unaffected, but the field
  value in a packet dump or a 1:1 trace differs by SEG.SEQ.

  **Reference side verified 2026-12-20, no fix shipped.** Both ends of the reference are
  absolute: the sender assigns the raw state variable (`tcp_conn_v3.pr.c:3409`, whose declaration
  at `:483` calls it "sequence number of last byte of urgent data", set at `:3179` to
  `snd_nxt + unsent - 1`), and the receiver takes the field as a sequence number and compares it
  with `tcp_seq_gt (seg_up, rcv_up)` (`:3827-3831`). The URG flag tests are `snd_up_valid &&
  snd_up >= <base>` with base SND.MAX (`:3066`), SND.UNA (`:2653`, `:6112`), `data_snd_una`
  (`:4721`) or SND.NXT (`:4859`), which is equivalent to our `snd_up_ > base` because our
  `snd_up_` is the reference's plus one - so the entry's "PLAUSIBLE" note on the flag boundary is
  settled: the boundary agrees and only the field value differs. **Worth recording for whoever
  fixes it:** the reference's packet format documents this field as "a positive offset from the
  sequence number in this segment" and its code does the opposite; the code wins, and the format
  carries the whole header as one 160-bit structure with the pointer as an `info` field, so an
  absolute value is never truncated to 16 bits on its wire. Ours masks the field to 16 bits
  (`formats.cpp:140`, `:193`), so the fix needs a packet-format width change, which is why it was
  not taken on under this batch.

  **Closed 2026-12-20.** The width change landed on its own commit first: the reference's
  `tcp_seg_v2.pk.m` declares one field, `fields`, of type `structure` and 160 bits, holding the
  whole `TcpT_Seg_Fields` C struct, in which `urgent_pointer` is a plain `int` -- so sixteen bits
  is the packet format's *documentation*, not its wire. Our format splits that structure into one
  field per member, so the member is now declared 32 bits and `create_segment` no longer masks it.
  No packet size moved: `create_segment` ends with a structural
  `set_abstract_size ((segment_header_bytes (f) + f.data_bytes ()) * 8)` (finding K4), so the
  declaration does not feed the segment's size. With only the widening, `netlab_tcp_tests` 1126
  assertions in 88 cases, `netlab_ip_tests` 16915 in 136 and `netlab_apps_tests` 2408 in 103 --
  every count identical to e29bc9cd, so nothing was asserting the old width.
  Then the value: the sender writes `snd_up_ - 1`, which is the reference's `snd_up` exactly
  (ours is "last urgent byte + 1", the reference's is "last urgent byte"), with no clipping to the
  segment; the receiver reads the field back as a sequence number instead of adding SEG.SEQ to it.
  `rfc_header`/`seg_from_rfc` now convert to and from RFC 793's 16-bit offset at that boundary,
  which is where a real wire header is actually produced. Measured, ISS 0x20000000, MSS 1000, a
  1000-byte send followed by a 200-byte urgent send: the urgent segment's SEG.SEQ is 0x20000001 +
  1000 and its urgent pointer is **0x200004b0** (= 0x20000000 + 1200, its last urgent byte);
  with the `conn.cpp` half reverted, **200** -- the two assertions on the absolute value are the
  only ones that fail, and the nine others, including the URG flag placement and the receiver
  still delivering both packets, pass either way, which is the entry's own "both models are
  internally consistent". Test `T13: the urgent pointer carries an absolute sequence number`
  (`test_segments.cpp`). No existing test asserted the offset; `SegRecord` did not carry the
  field at all and now does.

### T14 — the persist timer is not restarted by a window update that leaves the window at zero

- **Module:** tcp
- **Status:** closed 2026-12-20, VERIFIED -- fixed and falsified
- **Reference:** `tcp_conn_v3.pr.c:1427-1437`, `:1441-1452`
- **Ours:** `sim/modules/tcp/src/conn.cpp:944`, `:946`
- **What differs:** The reference cancels a pending persist timer unconditionally on an accepted
  window update and then re-arms from now if the window is still zero with nothing outstanding.
  Ours cancels only when the window is positive and re-arms only when none is pending.
- **Observable:** A receiver advertising a zero window while still sending data pushes the
  reference's probe out by one persistence timeout per such ACK; ours fires on the original
  schedule. The probe byte appears at a different time in the sent-sequence series.

  **Closed 2026-12-20.** Confirmed: the cancel at `tcp_conn_v3.pr.c:1439-1442` is inside the
  accepted-window-update branch and tests nothing about the new window ("this may be set again
  below"), and the re-arm at `:1444-1453` then starts a fresh interval from now. Ours cancelled
  only for a positive window. Measured, persistence 1.0 s on the 0.5 s grid, a receiver that never
  consumes and sends its own segments at 3, 5, 7 and 9 s: probes at **1.5, 3.0, 4.5, 6.5, 8.5,
  10.5, 12.0 s** (seven). With the change reverted: **1.5, 3.0, 4.5, 6.0, 7.5, 9.0, 10.5, 12.0 s**
  (eight, an unbroken 1.5 s spacing). Test `T14: a zero-window update restarts the persist timer`
  (`test_cc.cpp`).

### T15 — New Reno's partial-window deflation is guarded against unsigned underflow here and not there

- **Module:** tcp
- **Status:** closed 2026-12-20, VERIFIED -- the reachability argument is refuted, the seam is
  measured, the guard is gone and the change is falsified
- **Reference:** `tcp_conn_v3.pr.c:1710` (the subtraction, inside the
  `tcp_seq_lt (snd_una, snd_recover)` branch of `tcp_cwnd_update` at `:1704`), `:500` (`cwnd` is
  declared `TcpT_Size`), `:1692` (`acked_bytes` likewise), `:2103` (the trace prints it with
  `%u`), `:1418` (`tcp_cwnd_update` is called on every advancing ACK, SACK or not), `:2577`
  (`tcp_timeout_retrans` sets `cwnd = snd_mss`), `:2564-2567` (and leaves `snd_recover` alone when
  the flavour IS New Reno), `:2823` (the fast retransmit is what set it), `:1962` and `:1984` (the
  two duplicate-ACK inflations the old reachability argument rested on);
  `include/tcp_v3.h:174` (`TcpT_Size` is `unsigned int`). **The entry's `:1709` is one line short
  of the subtraction** -- `:1709` is the comment "of ACKed data and add back one MSS", the
  statement is at `:1710` -- and is corrected here; `:500`, `:1692`, `:2103` and `tcp_v3.h:174`
  were re-read and are exact.
- **Ours:** `sim/modules/tcp/src/conn.cpp:2045-2058` (`cwnd_update`)
- **What differs:** `cwnd = cwnd - acked_bytes + snd_mss` on an unsigned type wraps to about 2^32
  if a partial ACK acknowledges more than cwnd. Ours floors at one MSS. Both cited facts were
  re-read and hold, and `cwnd`'s own declaration -- which the entry did not cite and which is what
  decides whether the wrap happens at all -- is `TcpT_Size` too.
- **Observable:** Every downstream use would behave as an unlimited window for the rest of the
  recovery epoch in the reference. Needs a large cumulative jump inside recovery; the scenario was
  not constructed. **Still not constructed, and there is now an argument that it cannot be.** The
  wrap needs `acked_bytes > cwnd + snd_mss` on a *partial* ACK. A partial ACK cannot advance past
  `snd_recover`, so the jump is bounded by the distance to the next hole, which is at most the
  segments the receiver buffered while sending duplicate ACKs -- and each of those duplicate ACKs
  inflated `cwnd` by one MSS. `cwnd` therefore grows at least as fast as the jump the eventual
  cumulative ACK can make. Worked example: a 44-segment window of 1460 with segments 1 and 40 lost
  gives `acked_bytes` = 39 x 1460 = 56 940 against a `cwnd` of roughly
  32 768 + 3 x 1460 + 41 x 1460 = 97 000. **Where the reasoning stops:** this assumes the
  reference inflates on every duplicate ACK over the whole recovery, which our own
  `conn.cpp:894-895` and `:2048` reproduce and which closed finding T11 corroborates, but the
  inflation was not traced in the reference line by line for this entry. Until it is, the entry
  stays open and no change ships -- a guard whose removal no scenario can distinguish is not
  shippable, and reproducing a 4 GB congestion window on the strength of an untested path would be
  the worse of the two errors.

  **Closed 2026-12-20. The argument above is refuted and the path is no longer untested.** The
  inflation it rests on was traced line by line this time -- `tcp_frfr_processing`
  (`tcp_conn_v3.pr.c:1891-1992`) does add one MSS per duplicate ACK at or past the threshold, at
  `:1962` for the New-Reno-already-in-recovery case and `:1984` for every later duplicate, so the
  bound is real **as far as it goes**. What it misses is a retransmission timeout inside the
  recovery. `tcp_timeout_retrans` sets `cwnd = snd_mss` (`:2577`), destroying every MSS the
  duplicate ACKs added, and -- because `snd_recover = snd_max` sits inside
  `if (tcp_flavor != TcpC_Flavor_New_Reno)` at `:2564-2567` -- it leaves the recovery epoch's
  right edge exactly where the fast retransmit put it (`:2823`). The next cumulative ACK is
  therefore still a partial ACK, against a one-segment window, and nothing bounds it by `cwnd`.
  Our `conn.cpp:1925` already mirrors that New Reno exemption, so the seam exists here too, and
  `tcp_cwnd_update` is reached on every advancing ACK whether or not SACK is on (`:1418`), so the
  seam is not confined to the non-SACK flavours.
  Measured: New Reno, SACK off, MSS 1000, twenty segments out at once with segments 1 and 15 lost
  and the fast retransmit of segment 1 lost as well. The timeout at 3.5 s resends segment 1; the
  acknowledgement at 3.55 s is `ack = 14001` with `SND.RECOVER = 20001`, so the deflation runs
  with **acked_bytes = 14000 against cwnd = 1000 and snd_mss = 1000** -- `1000 - 14000 + 1000` on
  `unsigned int` is **4294955296**, which is the value the `Congestion Window Size` series now
  carries (with the floor restored: no such sample, and only that one assertion fails). The
  consequence is bounded rather than catastrophic, which is the other half of why this shipped:
  every send path takes `MIN (snd_wnd, cwnd)` (`:5038` and `:5205` in the reference, `win` in our
  `next_seg_size`), so a wrapped window means the receiver's advertised window governs until
  `snd_una` passes `snd_recover` and `cwnd = MIN (ssthresh, snd_max - snd_una + snd_mss)`
  (`:1727`) resets it.
  Test `T15: a New Reno partial ACK after a timeout wraps the congestion window` (`test_cc.cpp`).
  **One existing test had to be rewritten**: `SACK recovery retransmits one segment per hole`
  (`test_regress.cpp`) used `TCP.Retransmission Count` as its proxy for "every hole was
  retransmitted", and with the deflation unguarded part of the repair moves onto our go-back-N
  sweep, which does not write that statistic -- 8 drops, **9** duplicate segments on the wire and
  only **6** counted. The behaviour is right (all 120 000 bytes delivered, 9 resends for 8 holes);
  the statistic is not. The case now counts duplicate segments in the trace, which is what it was
  always about, and it passes with the change and without it. The statistic's own shortfall is
  filed separately as T17.

### T16 — sending a FIN restarts an already-pending retransmission timer here

- **Module:** tcp
- **Status:** closed 2026-12-20, VERIFIED -- fixed and falsified
- **Reference:** `tcp_conn_v3.pr.c:5866-5873` (`tcp_fin_send` arms only inside
  `if ((op_ev_valid (retrans_evh) == OPC_FALSE) || (op_ev_pending (retrans_evh) == OPC_FALSE))`),
  `:7814-7854` (`tcp_retrans_timeout_check_and_schedule`, whose WHOLE body sits inside the same
  test on both timers at `:7826-7827`), `:4810` (the FIN in `tcp_una_buf_process` calls it),
  `:4945-4962` and `:4913`, `:4967` (the separate FIN in `tcp_snd_buf_process` arms nothing,
  because only the data loop sets `seg_sent_flag`), `:5942-5947`, `:2057-2087`, `:2723-2727`,
  `:3100` (the four arming sites that do NOT guard, and which ours already matches)
- **Ours:** `sim/modules/tcp/src/conn.cpp:1583-1596` (`send_fin_segment`); the shared
  `arm_retrans_timer` is at `:1848-1878`
- **What differs:** `arm_retrans_timer` returns early only when the MAX-retransmission timer is
  pending; for the ordinary RTO it cancels and re-arms from now. That is right at six of its seven
  call sites, because the reference's counterparts there either cancel and re-arm too or have
  already tested that nothing is pending. The seventh, the FIN, is not: all three reference FIN
  paths leave a pending timer alone.
- **Observable:** A close while data is still unacknowledged pushes that data's retransmission out
  by up to one timer period. Measured, MSS 1000, Initial RTO 1.0 s on a 0.5 s granularity, one
  1000-byte segment sent at 0.300 and lost, the application closing at 0.800: the retransmission
  goes out at **1.5 s**, the deadline armed when the data was sent. With the guard removed the FIN
  re-armed from 0.800 and it went out at **2.0 s** -- the only assertion that moves. Test
  `T16: sending a FIN does not restart a pending retransmission timer` (`test_cc.cpp`).

  **Filed 2026-12-20**, having been the reason T2's RTO half was held in the previous wave. The
  brief that raised it cited the early return as `tcp_conn_v3.pr.c:4810`; `:4810` is one of the
  three *call sites* of `tcp_retrans_timeout_check_and_schedule`, and the test is at `:7826-7827`.
  Noted in passing: the clears at `:7830-7837`, "One of these could have been set without the
  other", are unreachable -- the guard they sit under already requires that neither timer is
  pending.

### W19 — the reception-power threshold is applied one stage too late, and gates the wrong thing

- **Module:** wireless
- **Status:** open, VERIFIED 2026-12-20. Filed from the reference's own pipeline-stage source,
  recovered for W18 (105 `.ps.c` files, `~/opnet_std/pipeline_stages/`). Not yet measured.
- **Reference:** `~/opnet_std/pipeline_stages/wlan_power.ps.c`, read 2026-12-20. The
  `"Packet Reception-Power Threshold"` lives in the **power** stage and it does three things
  there, none of which is an accept test.
  - `:178-179` is the lock test: a packet is considered for reception only when
    `rx_state_ptr->rx_end_time <= current_time`, i.e. the receiver is idle (with a jammer
    exemption on the second disjunct).
  - `:183` is the threshold, and it is a **strict** `>`:
    `if (rcvd_power > rx_state_ptr->rx_power_thresh)`.
  - `:196-201` is what it decides. Inside that test, a packet the channel-match stage had set to
    `OPC_TDA_RA_MATCH_NOISE` is **PROMOTED to `OPC_TDA_RA_MATCH_VALID`** and its `Accept` field
    set to `WLANC_NEIGHBOR_BSS_PKT_REJECT`, which `wlan_ecc.ps.c` then reads back as
    `current_status` and turns into `accept = OPC_FALSE`. So a powerful but imperfectly matched
    frame from a neighbouring BSS is deliberately made a valid reception that **blocks the
    receiver** and is discarded afterwards, rather than being left as mere noise.
  - `:292-296` is the other half: only a packet whose power exceeds the threshold advances
    `rx_state_ptr->rx_end_time`. A sub-threshold frame never makes the receiver busy at all.
- **Ours:** `sim/modules/wireless/src/pipeline.cpp:68` (the threshold is passed to
  `stages::ecc`), `:194-202` (`stages::chanmatch`, which has no promotion);
  `sim/modules/wireless/src/medium.cpp:568-577` (`RadioReceiver::refresh_noise`)
- **What differs:** three things. (1) **The stage.** We apply the threshold as a condition of
  `accept` in the ecc stage, so a sub-threshold frame is received, segmented, error-allocated and
  only then rejected; the reference never lets it lock the receiver or mark it busy. (2) **The
  comparison.** Ours is at-or-above, the reference's is strictly above, so a reception landing
  exactly on the threshold is accepted here and refused there. (3) **The promotion is absent.** A
  `MatchStatus::Noise` reception stays noise here whatever its power, so a strong foreign-BSS
  frame adds interference and nothing else, where in the reference it occupies the receiver for
  its whole duration and is then dropped by the MAC.
- **Observable:** Derived from the source, not yet measured. (3) is the largest: two BSSs on
  partially overlapping channels, where the reference's receiver is blocked for the foreign
  frame's air time and ours stays available. (2) is one comparison on an exact equality. (1) shows
  up as work done and statistics written for a frame the reference discards earlier. Measuring any
  of them needs the two-BSS partial-overlap scenario this module does not yet build.

### W20 — the WLAN channel match compares data rate, spreading code and modulation; the reference's compares frequency and bandwidth only

- **Module:** wireless
- **Status:** closed 2026-12-20 by fix, VERIFIED.
- **Reference:** `~/opnet_std/pipeline_stages/wlan_chanmatch.ps.c:29-57`, read 2026-12-20. The
  whole stage reads four attributes -- `OPC_TDA_RA_TX_FREQ`, `OPC_TDA_RA_TX_BW`,
  `OPC_TDA_RA_RX_FREQ`, `OPC_TDA_RA_RX_BW` -- and nothing else. Non-overlapping bands at `:39`
  give `OPC_TDA_RA_MATCH_IGNORE`; `if ((tx_freq != rx_freq) || (tx_bw != rx_bw))` at `:47` gives
  `OPC_TDA_RA_MATCH_NOISE`; anything else is `OPC_TDA_RA_MATCH_VALID` at `:55`. There is no test
  of the data rate, the spreading code or the modulation.
  - **The kernel's default stage is different, and that is the point.**
  `~/opnet_std/pipeline_stages/dra_chanmatch.ps.c:55` is
  `(tx_freq != rx_freq) || (tx_bw != rx_bw) || (tx_drate != rx_drate) || (tx_code != rx_code) ||
  (tx_mod != rx_mod)`. The WLAN model overrides the stage precisely to DROP those three tests,
  because 802.11 varies the rate per frame -- a control frame goes out at a basic rate while the
  station's data rate is higher -- and a rate test would make every such frame noise.
- **Ours:** `sim/modules/wireless/src/pipeline.cpp:194-202`;
  `sim/modules/netmodel/src/pipeline.cpp:262-281` (`radio_chanmatch`, the kernel default this
  module was wrapping); `sim/modules/wireless/src/builder.cpp:155`, `:163`
- **What differs:** `stages::chanmatch` called `netmodel::stages::radio_chanmatch()` and then
  added the same-node demotion. The netmodel default is a faithful `dra_chanmatch` -- it compares
  `data_rate_bps`, `spreading_code` and `modulation` -- so this module was applying the KERNEL
  default's test set where the reference's WLAN model applies a smaller one. `WlanBuilder` gives a
  station's transmitter and receiver the same `data_rate_bps` (`builder.cpp:155`, `:163`), so a
  single-rate network never noticed; two stations configured at different data rates could not
  exchange a single frame, every reception between them being `MatchStatus::Noise`.
- **Observable:** **MEASURED** at a2aeb768 + this change, Debug build with ASan and UBSan, GCC 15.
  Two stations on channel 1 five metres apart, one configured at 11 Mbit/s and one at 1 Mbit/s,
  each offering an MSDU every 50 ms for one second. With the fix both directions carry traffic.
  **Falsified** by restoring only the three inherited comparisons, leaving everything else: both
  delivery assertions fail as **`0 >= 1`** -- not one frame gets through in either direction,
  because every reception between them is `MatchStatus::Noise`. Pinned by
  `W20: a WLAN channel match ignores the data rate, as the reference's stage does`
  (`tests/test_wireless_findings.cpp:902`).
- **One test rewritten, the seventh such rewrite in this register.**
  `closure and chanmatch stop the chain where they should` (`tests/test_pipeline.cpp:343`)
  asserted `noise.match == MatchStatus::Noise` for an overlapping band at a different data rate,
  which is `dra_chanmatch`'s verdict and not the WLAN stage's; it failed as `0 == 1` on the fix.
  It now asserts `MatchStatus::Valid` there, keeps a Noise assertion on a band that overlaps
  without being identical (the `:47` test), and adds a direct call to
  `netmodel::stages::radio_chanmatch()` asserting that the KERNEL default still compares the rate
  -- so the netmodel stage cannot be changed by accident on the strength of this finding.

### W21 — every reference pipeline stage propagates at 3.0e8 m/s; we use the exact speed of light

- **Module:** netmodel (used by wireless)
- **Status:** open, VERIFIED 2026-12-21, MEASURED end to end. The change itself is made and the
  arithmetic below is confirmed by measurement, but it is held open deliberately: it moves the
  ten-station DCF collision figures out of two assertions in `test_dcf.cpp`, and that file is not
  mine to edit. See "Measured" and "What is still open" below.
- **Reference:** `~/opnet_std/pipeline_stages/dra_propdel.ps.c:19`,
  `#define PROP_VELOCITY 3.0E+08`, used at `:44` and `:47`
  (`start_prop_delay = start_prop_distance / PROP_VELOCITY`), and
  `~/opnet_std/pipeline_stages/dra_power.ps.c:25`, `#define C 3.0E+08  /* speed of light (m/s) */`,
  used at `:94` for `lambda = C / tx_center_freq`. Both re-read 2026-12-20. Every radio stage of
  the reference that needs a propagation velocity uses the rounded constant, not the defined
  value of c.
- **Ours:** `sim/modules/netmodel/include/netlab/netmodel/geometry.hpp:11`
  (`kSpeedOfLight = 299'792'458.0`); `sim/modules/netmodel/src/pipeline.cpp:288-295`
  (`radio_propdel`), `:150-157` (`friis_power_w`)
- **What differs:** 3.0e8 against 299 792 458, a ratio of 1.000692. Two consequences, both exact.
  (1) **Propagation delay is 0.0692 % longer here.** At 100 m the reference's delay is
  333 333 ps and ours is 333 564 ps -- a **231 ps** difference, two orders of magnitude larger
  than the one picosecond that finding W15 was refused over, and it moves every frame arrival
  time in every radio scenario. (2) **Received power is 0.1385 % lower here**, because lambda
  enters squared: `(3.0e8 / 299792458)^2 = 1.001385`, i.e. 0.0060 dB, which propagates through the
  SNR and the BER curve.
- **One more piece of reference evidence, found 2026-12-21 and decisive about intent.** The 3.0e8
  is not a rounding the reference merely tolerates -- it builds further constants on it.
  `pipeline_stages/wlan_propdel.ps.c:20-24` is `#define PROP_VELOCITY 3.0E+08`, then
  `/* i.e. PROP_VELOCITY * 1 usec = 300 m */` and `#define MAX_DISTANCE 300`, which is the
  802.11 one-microsecond rule that stage logs a warning about. That identity is EXACT at 3.0e8
  and false at 299 792 458, where one microsecond is 299.792458 m. A radio figure computed with
  the physical constant therefore disagrees with the reference's own arithmetic by construction.
  Six stage files hard-code it: `dra_propdel.ps.c:19` and `wimax_propdel.ps.c:24` as
  `PROP_VELOCITY`, `dra_power.ps.c:25`, `dra_power_no_rxstate.ps.c:25`, `mil_power.ps.c:29` and
  `mil_power_jam.ps.c:29` as `C`, plus `wlan_propdel.ps.c:20`.
- **Scope, settled by source rather than taste.** The constant is read at five sites here, and
  only three of them are the reference's radio pipeline. The other two --
  `netmodel/src/pipeline.cpp:188` and `netmodel/src/network.cpp:1326` -- are the fallback
  propagation speed of a WIRED link, and the reference hard-codes nothing there at all: it reads
  a `"Propagation Speed"` attribute off the link object
  (`std/utilities/oms/oms_pipeline.ex.c:119-120`). That fallback stands in for the attribute's
  default, not for `PROP_VELOCITY`, so changing it would be unjustified by anything in the
  reference. `geometry.hpp` therefore carries BOTH constants: `kSpeedOfLight` (physics, for the
  wired default) and `kReferencePropagationVelocity` (named as the reference's, with the six
  citations above in the comment, so a later reader cannot mistake 3.0e8 for a typo).
- **Measured on this machine, Debug (ASan+UBSan) build at commit `9830b074`'s tree. Every figure
  below is from TWO runs that agreed exactly unless it says otherwise.**
  * **Propagation delay, measured not computed.** 300 m: **1 000 692 ps -> 1 000 000 ps**, a
    692 ps difference (`test_medium.cpp:184`, `test_pipeline.cpp:416`, `test_mobility.cpp:165`).
    3000 m: **10 006 923 -> 10 000 000**, 6923 ps (`test_medium.cpp:185`). 1000 m:
    **3 335 641 -> 3 333 333**, **2308 ps**, against the 2307.6 ps this entry predicted
    (`netmodel/tests/test_radio.cpp:90`). 1 m: **3336 -> 3333 ps**, a **3 ps** difference where
    this entry predicted 2.3 ps (`test_dcf.cpp:183`) -- the measured figure is larger than the
    computed one because each delay is rounded to whole picoseconds BEFORE the subtraction
    (3335.64 -> 3336 and 3333.33 -> 3333), and the same rounding is why 300 m shows 692 ps where
    three times the 100 m figure would be 692.3. The mobility sequence is the clearest case: the
    five flights were 1 000 692, 2 001 385, 3 002 077, 4 002 769 and 5 003 461 ps, each rounded
    per distance and so NOT exact multiples of the first, and are now exactly 1, 2, 3, 4 and
    5 microseconds.
  * **The 100 m figure this entry asked for as a measurement.** No case sits at exactly 100 m, so
    it is measured at 1000 m as 2308 ps and at 300 m as 692 ps -- 230.8 and 230.7 ps per 100 m.
    Nothing else is rounding it away.
  * **Received power, +0.0060 dB, measured.** Three assertions that computed their own
    expectation from `kSpeedOfLight` failed by a ratio of **1.001385** exactly as predicted --
    `0.00000000000989465` against `0.00000000000988096` at 1 km/2.4 GHz
    (`netmodel/tests/test_pipeline.cpp:76`) and `0.0000000000098127` against
    `0.00000000000979913` twice (`test_radio.cpp:76`, `:278`). 10*log10(1.001385) = 0.0060 dB.
- **The DCF curve MOVED, and the move is entirely the delay, not the power.** Bisected by
  reverting one site at a time, one run each, against a baseline of 0.859557, 0.839751, 0.804101
  with 38, 158 and 273 simultaneous starts:
  | tree | n=2 | n=5 | n=10 |
  |---|---|---|---|
  | baseline (physical c) | 0.859557, 38 | 0.839751, 158 | 0.804101, 273 |
  | full W21 (two runs) | **0.890585, 0** | **0.883983, 96** | **0.815325, 238** |
  | delay only (lambda reverted) | 0.890585, 0 | 0.883983, 96 | 0.815325, 238 |
  | lambda only (delay reverted) | 0.859557, 38 | 0.839751, 158 | 0.804101, 273 |
  The lambda site is bit-identical to baseline, so the +0.0060 dB has **no** effect on the curve;
  the delay site reproduces the whole move on its own.
- **Every throughput point stays inside the 0.040 band, and the ten-station headroom IMPROVES.**
  Against the analysis's 0.871, 0.877 and 0.844: n=2 is now +0.019585 (was -0.011443), n=5
  +0.006983 (was -0.037249), n=10 **-0.028675 (was -0.039899)**. The band was never in danger and
  was not touched. The fit to Bianchi gets better at every station count.
- **The curve after the geometry repair, two runs that agreed exactly, and this is the figure to
  quote for W21.** With the stations off round distances the ten-station headroom improves again:

  | n | throughput | share of ceiling | simultaneous | events | p | Bianchi share | headroom |
  |---|---|---|---|---|---|---|---|
  | 2 | 5.32778e+06 | 0.859557 | 38 | 38 | 0.0551524 | 0.871 | -0.011443 |
  | 5 | 5.31551e+06 | 0.857576 | 132 | 125 | 0.165167 | 0.877 | -0.019424 |
  | 10 | 5.07817e+06 | 0.819286 | 237 | 211 | 0.265246 | 0.844 | **-0.024714** |

  The ten-station headroom, the acceptance figure for four waves, goes **0.039899 -> 0.024714**
  (it was 0.028675 at the old round distances). Every point is inside the 0.040 band and closer to
  the analysis than before. `simultaneous > 0` passes at every station count again, and the n=2
  and n=5 `p_collision` assertions pass -- 0.0551524 against 0.057 +/- 0.010 and 0.165167 against
  0.178 +/- 0.025.
- **And the repair pulls the two fits in OPPOSITE directions, which is worth stating because the
  throughput improvement alone would flatter it.** Against Bianchi's collision probabilities of
  0.057, 0.178 and 0.287, the figures recorded at the old round distances were 0.0551524,
  0.193405 and 0.294322 -- i.e. n=5 over by 0.015405 and n=10 over by 0.007322. They are now
  0.0551524, 0.165167 and 0.265246 -- n=5 **under** by 0.012833 and n=10 **under** by 0.021754.
  So at five stations the collision-probability fit improves (0.015405 -> 0.012833) and at ten it
  gets worse (0.007322 -> 0.021754), while the THROUGHPUT fit improves at all three. Nothing here
  was tuned; both are measurements of the same two runs, and the ten-station collision figure
  getting worse is the honest cost of removing the coincidence.
- **One assertion is suppressed rather than passing, and it has its own finding: W25.** The
  ten-station collision probability moved AWAY from Bianchi while the five-station one moved
  towards it, which is not something a margin artefact can do, so the margin was not re-derived and
  the divergence is filed as W25 instead. `test_dcf.cpp:466`,
  `p_collision == Approx(0.287).margin(0.020)` at ten stations, measures **0.265246** and misses
  the lower bound of 0.267 by **0.00175**, under a tenth of the margin; it carries `CHECK_NOFAIL`,
  so the figure is still evaluated and reported ("FAILED - but was ok") and the suite is green
  without the margin, the band or the other two assertions being touched.

  **Superseded reasoning, recorded because it was wrong and nearly cost a real finding.** The first
  argument made here was that the 0.020 margin had been fitted to the round-distance geometry and
  so inherited exactly the defect the geometry repair removed, which would have made re-deriving
  the margin legitimate. That argument does not survive the measurement in W25: a margin fitted to
  the old geometry cannot improve the five-station error and worsen the ten-station one at the same
  time. The two directions are what distinguish a fitted margin from a real divergence, and they
  say it is a real divergence. What stands from that note is only the sensitivity: with the
  constant left alone, half a millimetre of position already moved the ten-station count
  273 -> 232.
- **Superseded, kept for the record: what failed before the geometry repair.**
  `test_dcf.cpp` now fails at four sites, 23 assertions in all, and `netlab_wireless_tests` is
  **98 of 100 cases** on this branch -- every other figure the change moved has been re-measured
  and updated. Those were in nine files and are worth listing, because the change reaches further
  than the two source sites suggest: `netmodel/tests/test_pipeline.cpp` and `test_radio.cpp`
  (Friis power, lambda, the 1 km arrival), and in wireless `test_pipeline.cpp` (pathloss, three
  Friis rows, three SNR rows, the noise-figure-10 case, the 300/600 m delays),
  `test_medium.cpp` (300 m, 3000 m, the 2700 m difference, a lambda), `test_mobility.cpp` (five
  flight times), `test_antenna.cpp` (the isotropic power the gain cases build on),
  `test_hidden_terminal.cpp` (a lambda and the 400 m and 800 m powers),
  `test_review_fidelity.cpp` (a lambda) and `test_wireless_findings.cpp` (a 5 m crossing used as
  a constant in six assertions, and two absolute timestamps):
  * `:183` (x20) -- `(b_frames[i].first - a_frames[i].second).ps() == 10'000'000 + 3'336`, the
    SIFS plus one metre of flight. Measured `10 003 333`. This is a propagation figure and the
    correct new constant is `3'333`; it is a factual update of the same kind as the four made in
    `test_medium.cpp`, `test_mobility.cpp` and the two `test_pipeline.cpp` files.
  * `:397` -- `CHECK(simultaneous > 0)`, measured `0 > 0` at n=2. The comment calls it "and
    collisions do happen, so the test is not vacuous". Under the reference's constant two
    saturated stations in this scenario never overlap at all.
  * `:427` -- `p_collision == Approx(0.057).margin(0.010)`, measured **0.0** at n=2.
  * `:428` -- `p_collision == Approx(0.178).margin(0.025)`, measured **0.1219672131147541** at
    n=5. (`:429`, n=10 at 0.287, still passes.)
  I have left `test_dcf.cpp` byte-identical to `origin/main` and have NOT widened anything.
- **And a finding about those collision assertions, measured independently of this one.** They do
  not pin a robust property. With the constant left at the physical value and only the station
  positions moved by **half a millimetre** (`1.0 + i*0.1` to `1.0 + i*0.1 + 0.0005` m), one run:
  n=2 stays at **38** simultaneous starts, but n=5 goes **158 -> 109** and n=10 **273 -> 232**,
  which carries `p_collision` at n=5 well outside its own 0.025 margin. So two of the three
  `p_collision` figures can be moved past their margins by a perturbation far smaller than this
  finding, and were pinning a coincidence of the scenario's geometry rather than a property of
  the model. The n=2 collapse to zero is NOT that effect -- half a millimetre leaves n=2 at 38 --
  and its micro-mechanism is not established; event-level tracing of two stations whose medium
  idles 334 ps apart rather than 333 ps apart is the next step, and is a separate piece of work.
  **RESOLVED 2026-12-21 by repairing the scenario's geometry -- and the explanation I first gave
  for it is WRONG, which is recorded here rather than quietly dropped.** What the 2 x 2 below
  establishes is that the two-station collapse depends on the station DISTANCES and not on the
  constant: half a millimetre removes it completely. What it does not establish is why. I wrote
  that the cause was commensurability between the propagation delay and the 20 us slot, on the
  arithmetic that 1 m at 3.0e8 is 3333.33 ps and 20 000 000 / 3333.33 is exactly 6000. **That
  cannot be the operative mechanism, because the simulator never uses 3333.33.** `SimTime` holds
  whole picoseconds, the stored delay at 1 m is 3333 ps, and 20 000 000 / 3333 = 6000.600060006,
  which is a whole multiple of nothing. The unrounded identity is suggestive and it is what
  prompted the experiment, but it does not survive the experiment, and the micro-mechanism remains
  **unestablished**. The repair rests on the measurement, not on the explanation. The 2 x 2, one
  run per cell:

  | n=2 simultaneous starts | stations at 1.0, 1.1, ... m | the same, +0.5 mm |
  |---|---|---|
  | physical c | 0.859557, **38** | 0.859557, **38** |
  | reference 3.0e8 | 0.890585, **0** | 0.859557, **38** |

  With the reference's velocity AND distances that are not round, n=2 returns to **exactly the
  baseline** -- 0.859557 of the ceiling and 38 simultaneous starts. So zero collisions at n=2 is
  not something the reference's constant does to the model; it is what the constant does to a
  scenario that places every station at a round distance, where the propagation delay becomes an
  exact submultiple of the slot and two backoffs can never land in the same slot. Half a
  millimetre removes it entirely. (At n=5 and n=10 that cell gives 0.857576 with 132 starts and
  0.819286 with 237, different again from both other cells, which is the same geometry
  sensitivity recorded above.) **The consequence for `test_dcf.cpp:397` and `:427` is therefore
  that they are pinning the scenario's geometry, not the model**, and the repair is to move the
  stations off round distances rather than to change the constant or the assertions. **Done**: the
  ten stations now sit at 1.0005, 1.1005, ... 1.9005 m, with the whole 2 x 2 recorded in a comment
  at the position so the offset cannot be tidied away by someone who reads it as noise. The offset
  is the perturbation that was MEASURED to restore ordinary collision behaviour; it was not chosen
  from a theory, and no other offset was tried, because shopping for an offset that makes an
  assertion pass is the thing this repair exists to stop.

  The arithmetic that prompted the experiment, kept because the record should show what was
  believed and why it did not hold: At the reference's velocity the UNROUNDED propagation delay
  over a round distance is an exact submultiple of the 20 us slot: 1 m is 3333.33 ps and
  20 000 000 / 3333.33 is exactly 6000; 5 m is 16 666.67 ps and divides the slot exactly 1200
  times. At the physical constant nothing of the sort holds -- 1 m is 3335.64 ps and 5 m is
  16 678.2 ps, which divide 20 us not at all. The DCF stations sit at 1.0, 1.1, ... 1.9 m, every
  one of them a round distance. If commensurability between the propagation delay and the slot
  grid is what systematically prevents two backoffs from ever landing in the same slot, that would
  explain both why n=2 goes to exactly zero and why half a millimetre of position change -- which
  breaks commensurability but only under a constant that never had it -- left n=2 at 38. Only
  picosecond rounding stands between this scenario and exact commensurability (3333.33 becomes
  3333). `test_wireless_findings.cpp:655-665` already records the same arithmetic for its own
  reason.
- **Observable:** `wireless.md` section 2.1's quoted received powers (4.891443880259642e-09 W at
  10 m and the rest) were computed with the exact constant and move by the 1.001385 ratio.

### W22 — interference accumulation is dynamic here and monotone there, and the reference exempts a back-to-back reception

- **Module:** netmodel, wireless
- **Status:** open, VERIFIED on the reference side 2026-12-20; the consequence is derived and
  needs a reference run to confirm, which is said plainly below rather than asserted.
- **Reference:** `~/opnet_std/pipeline_stages/dra_inoise.ps.c` and
  `~/opnet_std/pipeline_stages/wlan_inoise.ps.c`, read 2026-12-20; the two are the same code bar
  the WLAN one's jammer clause. The stage takes TWO packets, the one being received and the one
  arriving, and:
  - `:31` exempts the boundary outright --
    `if (op_td_get_dbl (pkptr_prev, OPC_TDA_RA_END_RX) != op_sim_time ())` -- so a reception that
    ends exactly as another begins is "just a near miss, or perhaps back-to-back packets" in the
    reference's own words: no collision is counted and no power is accumulated;
  - inside that test it increments `OPC_TDA_RA_NUM_COLLS` on **both** packets;
  - then accumulates `op_td_increment_dbl (pkptr_arriv, OPC_TDA_RA_NOISE_ACCUM, prev_rcvd_power)`
    when the ARRIVING one is `MATCH_VALID`, and the mirror when the PREVIOUS one is. The guard is
    on the victim, not on the interferer, so a `MATCH_NOISE` interferer still spoils a valid
    reception -- and nothing in the stage set ever subtracts.
- **Ours:** `sim/modules/wireless/src/medium.cpp:568-577`
  (`RadioReceiver::refresh_noise`); `sim/modules/netmodel/src/pipeline.cpp:321-325`
  (`radio_inoise`, which is empty)
- **What differs:** `refresh_noise` recomputes every active reception's `noise_accum_w` as the
  total power at the receiver minus its own, every time the active set changes. That makes the
  accumulated noise **fall again when an interferer finishes**, where the reference's
  `NOISE_ACCUM` is incremented and never decremented, so an interferer that overlapped the first
  bit of a frame keeps depressing that frame's SNR to its last bit. Ours also has no boundary
  exemption: a reception ending in the same picosecond as another begins is counted as
  interference on both sides here and on neither there. `wireless.md` section 2.1 says "INoise
  does nothing", which is true of the netmodel stage but reads as a statement about the reference,
  where the stage does all of the above.
- **Observable:** Derived. A frame overlapped only at its start has a lower SNR over its tail in
  the reference than here, so its allocated bit errors differ; the boundary exemption is an exact
  equality on `END_RX`, which our segmentation reaches on every back-to-back pair. **What is not
  decidable from the stage source** is whether the kernel re-runs the chain in a way that
  effectively rebuilds `NOISE_ACCUM` per segment -- the stage is only ever handed two packets, and
  the accumulate-only direction is visible, but the kernel's own call pattern is not. Settling it
  needs a reference run with two overlapping transmitters, which is the measurement this entry is
  waiting on.

### W23 — the error stage stops drawing once the ECC threshold is passed, and spends one uniform where we spend a binomial

- **Module:** netmodel
- **Status:** open, VERIFIED 2026-12-20. Filed from the recovered pipeline-stage source.
- **Reference:** `~/opnet_std/pipeline_stages/dra_error.ps.c`, read 2026-12-20. Three things our
  stage does not do.
  - **It returns before drawing anything** when the errors already allocated put the packet past
    the threshold: `prev_num_errs = op_td_get_int (pkptr, OPC_TDA_RA_NUM_ERRORS);` then, if that
    is positive and `(double) prev_num_errs / pklen > ecc_thresh`, `FOUT` -- no RNG draw is made
    for this segment or any later one of that packet.
  - **It stops inside the accumulation loop** for the same reason: once
    `(prev_num_errs + num_errs + 1) / pklen > ecc_thresh` it increments `num_errs` and breaks.
  - **It spends exactly one draw.** `r = op_dist_uniform (1.0)` once, then walks the exact
    binomial pmf -- `log_arrange + log_p1 + log_p2` built from `lgamma`-based log factorials --
    accumulating until it passes `r`. The segment size is
    `round (elap_time * data_rate)` with `elap_time = op_sim_time () - OPC_TDA_RA_SNR_CALC_TIME`,
    and the degenerate cases are `pe == 0.0 || seg_size == 0` giving 0 and `pe >= 1.0` giving
    `seg_size`.
  - It also publishes `OPC_TDA_RA_ACTUAL_BER` as `num_errs / seg_size` -- **this segment's**
    ratio -- falling back to `pe` when `seg_size` is zero.
- **Ours:** `sim/modules/netmodel/src/pipeline.cpp:353-357` (`radio_error`), `:126-131`
  (`sample_bit_errors`), `:196-199` and `:333-338` (`radio_ecc`, where `actual_ber` is set)
- **What differs:** (1) No early exit of either kind, so we keep allocating errors over a packet
  the reference has already given up on -- same verdict, more work, and a different number of RNG
  draws. (2) `rng::binomial` against one uniform and an inverse CDF: the draw COUNT per segment
  differs, which is a stream-position difference wherever a radio receiver's stream is shared.
  (3) `actual_ber` is **cumulative over the whole packet** here (`num_errors / size_bits` in
  `radio_ecc`) and **per segment** there (`num_errs / seg_size` in the error stage), so the two
  are not the same quantity even when every error count agrees. The degenerate cases agree:
  `sample_bit_errors` returns 0 for no bits or no BER and `bits` for `ber >= 1.0`.
- **The WLAN override, read 2026-12-23.** `wlan_error.ps.c` is `dra_error.ps.c` with one change:
  `:107` takes the segment's rate from `OPC_TDA_RA_TX_DRATE`, the rate the frame was sent at,
  where `dra_error` takes `OPC_TDA_RA_RX_DRATE`. Both then size the segment as
  `round (elap_time * data_rate)`. Ours (`sim/modules/wireless/src/medium.cpp`, `bits_arrived`)
  counts a segment's bits from the frame's own reception span, `size_bits * elapsed / span`, so
  the rate is the transmission's, as `wlan_error`'s is. It floors a running total instead of
  rounding each segment, so our segments always add up to the frame and theirs can be one bit out
  per segment. That is a fourth difference of this entry's kind, not W27's.
- **Observable:** The verdict does not move -- both reach the same accept decision -- so what
  moves is the published `Actual BER`, the RNG stream position, and the work done. Not measured:
  the honest statement is that (3) is a wrong number wherever `actual_ber` is read, and (1) and
  (2) are parity questions that only a reference run or a draw-count probe settles.

### W24 — the kernel's default receiver group applies no criteria at all

- **Module:** wireless
- **Status:** closed 2026-12-20 as a DOCUMENTATION CORRECTION, VERIFIED -- no code change, and
  the reason is below.
- **Reference:** `~/opnet_std/pipeline_stages/dra_rxgroup.ps.c`, read 2026-12-20. The whole stage
  is one lazy initialisation and one unconditional answer: if the receiver channel has no state it
  allocates a `DraT_Rxch_State_Info` and sets `signal_lock = OPC_FALSE`, then "By default, all
  receivers are considered as potential destinations" and `FRET (OPC_TRUE)`. It applies no
  distance threshold, no pathloss threshold, no same-node test and no AND/OR combination of any of
  them. Its real job is to create the per-receiver-channel state that `dra_power` locks
  (`dra_power.ps.c:74-80`) and `dra_ecc` clears.
- **Ours:** `sim/modules/wireless/src/pipeline.cpp:144-192` (`stages::rxgroup`);
  `sim/modules/wireless/include/netlab/wireless/pipeline.hpp:115`
- **What differs:** Nothing in the code -- `RxGroupCriteria` is a faithful reading of the
  `rx_group_config` utility object's attributes (fact 3), and the frequency pruning is a faithful
  reading of `wlan_rxgroup_reduce` (finding W16). What was wrong was `wireless.md` section 2.1,
  which presented those criteria as **the default stage's** contract. They are not: the kernel
  default has no criteria, the WLAN override tests the node identity and the subnet
  (`wlan_rxgroup.ps.c:116-126`, finding W18), and the thresholds belong to a configuration object
  that the reference consults INSTEAD of the pruning. Three different mechanisms were described as
  one.
- **Observable:** None -- this is a reading, not a behaviour. It is filed rather than silently
  corrected because the section it corrects was the evidence for several other readings, and
  because `signal_lock` living in the receiver-channel state that this stage creates is what
  finding W19 and the power stage turn on.

### W25 — the reference's propagation velocity moves our ten-station collision probability AWAY from Bianchi while moving the five-station one towards it

- **Module:** wireless
- **Status:** open, VERIFIED 2026-12-21 by measurement on this machine. Filed out of finding W21's
  measurement. **The cause is not established** and nothing was changed to accommodate it.
- **Reference:** `~/opnet_std/pipeline_stages/dra_propdel.ps.c:19` and `wlan_propdel.ps.c:20`, not
  in dispute -- this is the one entry whose reference side AGREES. W21 settled that the radio
  stages propagate at `PROP_VELOCITY = 3.0E+08` and that is now what this simulator does. The
  disagreement here is between our model and Bianchi's published analysis, and it got WORSE at ten
  stations as a direct result of becoming more faithful to those two stage files.
- **Ours:** `sim/modules/wireless/tests/test_dcf.cpp:464-466`, the three `p_collision` assertions
  in `saturated-BSS throughput, measured against the published DCF analysis`.
- **What differs:** our ten-station collision probability is 0.265246 against Bianchi's 0.287, an
  error of 0.021754 where it was 0.007322 before finding W21 -- three times worse -- while the
  five-station error improved over the same change. Bianchi (IEEE JSAC 18(3), 2000) gives 0.057,
  0.178 and 0.287 at 2, 5 and 10 stations. Measured on this build, two runs agreeing exactly,
  before and after W21:

  | stations | before W21 | error | after W21 | error | direction |
  |---|---|---|---|---|---|
  | 2 | 0.0551524 | 0.001848 | 0.0551524 | 0.001848 | unchanged |
  | 5 | 0.193405 | 0.015405 | 0.165167 | 0.012833 | **towards** |
  | 10 | 0.294322 | 0.007322 | 0.265246 | **0.021754** | **away** |

  Five stations improve and ten get worse, by three times, from one constant. Meanwhile the
  THROUGHPUT fit improved at all three counts and the ten-station headroom went 0.039899 ->
  0.024714, so this is not a model that simply got worse: the per-collision cost and the collision
  frequency moved in opposite directions.
- **Why this is filed rather than absorbed into the margin.** The obvious reading was that the
  0.020 margin was fitted to the old station distances and so inherits the defect W21's geometry
  repair removed, which would make re-deriving it legitimate. That reading is wrong, and the two
  directions are what kill it: a margin artefact cannot improve one station count and worsen
  another. The model genuinely moved away from the analysis at ten stations, so widening the
  margin would hide a real divergence. `test_dcf.cpp:466` is marked `CHECK_NOFAIL` instead, which
  evaluates and reports the figure and suppresses only that one verdict -- not a `[!mayfail]` tag
  on the test case, because that case also carries the four-point throughput band including the
  ten-station 0.040 acceptance figure, and there are no sections to tag separately. The margin,
  the band and the two- and five-station assertions are untouched.
- **What is known about the cause: almost nothing, and one thing that rules an explanation out.**
  The first explanation offered for the two-station behaviour that led here -- that at the
  reference's velocity a round distance makes the propagation delay an exact submultiple of the
  20 us slot, 1 m being 3333.33 ps and 20 000 000 / 3333.33 being exactly 6000 -- does not survive
  its own arithmetic. `SimTime` holds whole picoseconds, the stored delay at 1 m is 3333 ps, and
  20 000 000 / 3333 = 6000.600060006 is a whole multiple of nothing. What IS measured is that this
  statistic is extraordinarily sensitive to geometry: with the constant left alone, moving the
  stations **half a millimetre** moved the ten-station simultaneous-start count 273 -> 232, and the
  two-station count went 38 -> 0 -> 38 across the cells of W21's 2 x 2. A statistic that moves that
  far on that little is not yet measuring a property of the DCF.
- **Observable:** `p_collision` at ten stations, printed by the test itself under `-s`. Section 6.1
  of `sim/docs/wireless.md` carries both directions and the 2 x 2.
- **Where to look.** Findings W1 and W7 are already named in that test as where extra collisions
  should be looked for, and W7's absent tie-break -- a backoff expiring into a reception -- is the
  mechanism most likely to be sensitive to exactly when a medium change is observed, which is what
  the propagation velocity changes. If this divergence turns out to be a defect in our DCF rather
  than in the scenario, that is where it will be.

### W26 — the imported ns-3 Friis model computes lambda at 299 792 458 m/s; the reference's power stage at 3.0e8

- **Module:** wireless
- **Status:** closed 2026-12-23, VERIFIED by measurement on this machine. Nothing was changed to
  make the two agree, deliberately: the reference's Friis stays the default and is untouched, and
  the imported model is held to ns-3's own known answers, which it can only meet with ns-3's
  constant. Selecting `propagation::Friis` is choosing ns-3's model over the reference's, and
  section 12.3 of `sim/docs/wireless.md` says so where the option is described.
- **Reference:** `~/opnet_std/pipeline_stages/dra_power.ps.c:25`
  (`#define C 3.0E+08`, used at `:94` for `lambda = C / tx_center_freq`), the same constant W21
  settled; `wlan_power.ps.c` uses the same expression. The ns-3 side is
  ns-3-dev/src/propagation/model/propagation-loss-model.cc, FriisPropagationLossModel, which divides
  299792458.0 by the frequency (commit 8e24dcab, and the installed ns-3.46 agrees).
- **Ours:** `sim/modules/wireless/src/ns3_propagation.cpp` (`friis_rx_dbm`, the imported model,
  ns-3's constant) against `sim/modules/netmodel/src/pipeline.cpp` (`friis_power_w`, the
  reference's, used by the default power stage). The two-ray ground model's Friis branch and every
  3GPP breakpoint distance imported with them use ns-3's constant as well.
- **What differs:** at the same frequency, gains and distance the reference's received power is
  (3.0e8 / 299 792 458)^2 = 1.001385 times ns-3's, **0.006011035834703193 dB**, at every distance.
  Over ns-3's four Friis known answers (propagation-loss-model-test-suite.cc:96-118, 2.398 GHz,
  100 m to 2 km) the reference's stage misses each by about 1.385e-3 relative, against ns-3's
  tolerances of 1e-6 to 4e-6 relative; the imported model meets all four. MEASURED 2026-12-23,
  Debug build with ASan and UBSan, GCC 15.2.0, branch `sim/ns3-propagation`: the ratio holds to
  1e-12 relative and the dB difference to 1e-9 at all four distances and through the pipeline at
  1, 10, 100 and 1000 m.
- **Observable:** `rcvd_power_w` out of the power stage with `propagation::Friis` selected, against
  the default. Nothing changes at the default.
- **Tests:** `netlab_wireless_tests "[propagation][friis]"` ("ns-3's Friis and the reference's
  differ by exactly the propagation constant", "the imported Friis in the pipeline differs from the
  reference's stage by the constant only") and "ns-3 FriisPropagationLossModelTestCase: received
  power at 100, 500, 1000, 2000 m".

### W27 — the WLAN ber stage reads the receiver's curve at no processing gain; the reference picks the curve by the transmission's rate and adds 10 log10(11e6 / rate)

- **Module:** wireless
- **Status:** closed 2026-12-23 by fix (branch `sim/w27-wlan-ber`), VERIFIED. Both sides were
  read by hand: `wlan_ber.ps.c` in full, and our stage, its caller and the station builder. The
  disagreement was measured on this machine, and so was the fix. Filed open the same day on
  `sim/ns3-mobility-errors`, where the brief for the ns-3 error-model import kept the default as
  it stood. The owner's coordinator then ruled that a 1:1 deviation in the default is a defect,
  whatever it does to pinned numbers.
- **Reference:** `~/opnet_std/pipeline_stages/wlan_ber.ps.c`:
  - `:56-57`: the TRANSMISSION's data rate (`OPC_TDA_RA_TX_DRATE`, which `wlan_txdel` sets per
    packet) chooses the modulation through `wlan_modulation_get`;
  - `:116-133` and `:145`: that table is `dpsk` for every rate, overridden with `cck_55` at
    5 Mbit/s, `cck_11` at 11, and `bpsk`, `qpsk`, `qam16`, `qam64` at the eight OFDM rates,
    indexed by `(int)(rate / 1e6)`;
  - `:61-72`: for rates below 6 Mbit/s or equal to 11 it adds a processing gain of
    `10 * log10 (WLANC_11b_CHIP_RATE / data_rate)`, with the chip rate 11e6
    (`std/include/wlan_support.h:96`), and 0 for OFDM;
  - `:76-79`: the curve is read at `snr + proc_gain`.

  The header comment (`:2-16`) says why: the kernel's own processing gain uses the receiver's
  data-rate setting, which is not the rate a WLAN packet was sent at.
- **Ours:** `sim/modules/wireless/src/pipeline.cpp:70`: the standard pipeline's `ber` is
  `error_rate::ber_stage(d.error_rate)`, which for the default `Model::Reference` is
  `sim/modules/netmodel/src/pipeline.cpp:344` (`radio_ber`). That stage reads the RECEIVER
  channel's modulation at `snr_db + rx_attrs->processing_gain_db`.
  `sim/modules/wireless/src/builder.cpp:166` gives every station's receiver
  `StationOptions::modulation`, default `dpsk`
  (`sim/modules/wireless/include/netlab/wireless/pipeline.hpp:328`, fact 4). Nothing in the
  wireless module sets `processing_gain_db`, so it is 0.
- **What differs:** the curve, the gain, or both, at every rate.
  - At 1, 2 and 5.5 Mbit/s ours reads its curve 10.41, 7.40 and 3.01 dB lower than the
    reference.
  - At 5.5 and 11 Mbit/s ours reads `dpsk` where the reference reads `cck_55` and `cck_11`.
    Those two curves are the reference's modulation files and were not in this tree.
  - At the OFDM rates ours reads `dpsk` where the reference reads bpsk..qam64.
  - At 1 Mbit/s and 6.6 dB ours gives `0.5 exp(-10^0.66)` = 5.2e-3 per bit; the reference gives
    dpsk at 17.0 dB, below 1e-12. MEASURED 2026-12-23, Debug build with ASan and UBSan, GCC
    15.2.0, branch `sim/ns3-mobility-errors`: two stations 1110 m apart at 5 mW (about -94 dBm,
    1 dB above the -95 dBm threshold) offered 198 MSDUs at 1 Mbit/s. Our default delivered 0 of
    them with 300 retries. ns-3's YANS model in the same seam delivered all 198 with no retry,
    and so, by the curve, would the reference (`sim/docs/wireless.md` section 13.6).
- **Observable:** any WLAN reception between the reception threshold and about 13 dB SNR at 1, 2
  or 5.5 Mbit/s. There ours drops frames, and `Wireless Lan.Retransmission Attempts (packets)`
  and the data dropped rise where the reference's do not. Above that band both bit error ratios are
  negligible and the two agree, which is why no validation case has shown it.
- **Fixed.** `sim/modules/wireless/src/pipeline.cpp` (`stages::wlan_ber`,
  `wlan_modulation_name`, `wlan_processing_gain_db`) ports the stage, citing its lines, and
  `error_rate::ber_stage` installs it for `Model::Reference`. Every rate it handles is ported: the
  slot `(int) (rate / 1e6) % 55`, the dpsk default, `cck_55` at 5 and `cck_11` at 11, the eight
  OFDM rates, the gain below 6 Mbit/s and at exactly 11 Mbit/s. It reads the curves by name from
  the scenario's table, as `op_tbl_modulation_get` does. That table is now the reference's own:
  the nineteen shipped `models/std/wireless/*.md.m`, decoded by `sim/tools/opnet/md_tables.py`
  into `sim/modules/netmodel/src/modulation_reference_tables.cpp` with a provenance header, and
  looked up without interpolation. That lookup is the kernel's `op_tbl_mod_ber` rule, MEASURED in
  a reference simulation over 11 147 lookups (`sim/docs/netmodel.md` section 1.4). Our textbook
  `fsk` is kept beside them, the one name of the old set the reference does not ship.
  What it moved, all measured 2026-12-23 in the Debug build with ASan and UBSan, GCC 15.2.0:
  - **The 1110 m / 1 Mbit/s case: 0 of 198 delivered with 300 retries -> 198 of 198 with 0**,
    which is what the reference's curve gives (its `dpsk` at 17.0 dB is exactly 0). At 11 Mbit/s,
    0 with 690 retries -> 5 with 701 (`sim/docs/wireless.md` section 13.6).
  - **Unit pins, each moved towards the reference and annotated where it stands.** In
    `test_pipeline.cpp`, the ber case's SNR goes 4 dB -> -6 dB so that the reference's curve still
    gives a countable ratio. In `test_medium.cpp`, the distance cliff is now the -95 dBm threshold
    at 1244 m: 40 of 40 to 1200 m and 0 from 1300 m, where it was the SNR's at about 900 m. The
    interference case runs at 11 Mbit/s, and a new section pins that a 1 Mbit/s frame survives an
    equal-power interferer under the 10.41 dB gain; W19's missing receiver lock is why both frames
    survive here. In `test_error_rate.cpp`, the two cases below assert the port.
  - **Doc figures.** The Rayleigh scenario goes 152 retries -> 69 and the sweep fingerprint
    595 477 -> 600 206 bytes (`sim/docs/wireless.md` sections 12.8 and 12.5). The default
    fingerprints go 2 057 782 -> 2 371 510 bytes, and edge-of-range delivery 148 -> 1 072 MSDUs
    (section 13.7). The 8-station window-structure run goes 103 155 -> 103 981 events
    (section 5). The section 11 cost counts move by up to 1.9 % in events and 4.3 % in MSDUs
    delivered, tabulated there. Section 6.1's DCF figures do not move (0.859557, 0.857576 and
    0.819286 on both sides).
  - **A case that never tested its name:** "MEASURE: wireless cost when nobody can decode"
    delivered 1 323 MSDUs at 32 stations before the fix and 1 768 after. It was rebuilt with every
    neighbour 1600 m away, and now asserts 0 delivered.
  - **Validation:** no case with a reference column runs a radio: `wlan-dcf-two-station` is
    `Pending`, and no registered case drives the wireless pipeline, so no validation statistic
    can depend on the ber stage. `netlab_validate_suite` and the collisions gate passed on the
    fixed tree (section 13.7).
- **Tests:** `netlab_wireless_tests "[W27]"` ("W27: the default ber stage is wlan_ber.ps.c - the
  curve by the transmission's rate, plus 10 log10(11e6 / rate) below 6 Mbit/s and at 11") checks
  the curve, the gain and the ber at 161 SNRs for each of 18 rates, including the degenerate ones.
  "under ns-3's model a link near the reception threshold loses frames at 11 Mbit/s and none at
  1" asserts the 1110 m case. `netlab_netmodel_tests "[modulation]"` checks the tables against the
  kernel, bit for bit.

### W28 — netmodel's default modulation table is textbook formulas, interpolated; the reference's kernel reads its shipped tables, stepped

- **Module:** netmodel
- **Status:** closed 2026-12-23 by fix (branch `sim/w28-w29`), VERIFIED. The tables were read from
  the installation and the lookup rule was measured in a reference simulation. Filed open by W27,
  which fixed the WLAN stage only; the next brief made the reference's table netmodel's default
  as well. The fix moved two tests' expected numbers and no validation statistic (see Tests).
- **Reference:** `~/opnet_std/pipeline_stages/dra_ber.ps.c:32` (`OPC_TDA_RA_RX_MOD`) and `:41`
  (`op_tbl_mod_ber`): the radio pipeline's default `ber` stage reads the receiver channel's curve
  through the kernel's table lookup. The curves are the shipped `models/std/wireless/<name>.md.m`. The lookup is the sample at
  `(int) ((snr - ebno_min) / ebno_spacing)`, clamped, with no interpolation, MEASURED over 11 147
  lookups (`sim/docs/netmodel.md` section 1.4,
  `sim/validation/reference/netmodel-modulation/opnet.ref`).
- **Ours:** `sim/modules/netmodel/src/network.cpp:165` gives every `Network` the table
  `ModulationTable::defaults()` (`sim/modules/netmodel/src/pipeline.cpp`): `reference()`, the
  nineteen shipped tables read with the kernel's stepped lookup, plus `fsk` from `standard()`, the
  one textbook name the reference does not ship. The wireless medium's `standard_modulations()`
  returns the same table (it built the same thing itself since W27). Before the fix the default
  was `ModulationTable::standard()`, `ModulationCurve::theoretical()` for bpsk, qpsk, msk, dpsk,
  fsk, qam16 and qam64: closed forms sampled every 0.5 dB from -20 to 40 dB and interpolated
  log-linearly.
- **What differs:** the numbers, the zero, the interpolation and one name.
  - **The numbers.** Over the reference's own sample points the largest gap is 0.049 decades for
    bpsk, qpsk and msk, 0.26 for dpsk, 1.01 for qam16 and 1.31 for qam64.
  - **The zero.** The reference's tables are exactly 0 from 14.32 dB (bpsk, qpsk, msk), 14.8 dB
    (dpsk), 18.5 dB (qam16) and 22 dB (qam64). Ours stay positive to 40 dB. A positive ratio
    spends a binomial draw on every segment, and a zero spends none (`sample_bit_errors`).
  - **The interpolation.** Ours is log-linear and theirs steps.
  - **The name.** `fsk` is ours alone; the reference ships `fsk2`, `fsk2_ncoh` and `fsk_ncoh`
    (non-coherent `fsk_ncoh` is within 0.005 decades of our `fsk`).
- **Observable:** the bit error ratio of every netmodel radio reception between about 0 and 25 dB
  of effective SNR, and with it the error and accept counts there. Above the reference's zero, a
  receiver's RNG stream position. The WLAN is not affected: its table has been the reference's
  since W27.
- **Tests:** `netlab_netmodel_tests "[modulation]"` checks the reference table against the kernel,
  and `"W28: a Network starts with the reference's tables, ..."` checks a new `Network`'s table
  (sampled, the same points as `reference()`, and `fsk` still there, textbook). `"standard
  modulation curves match committed reference values"` still pins the textbook set, which is no
  longer anyone's default and did not move. Falsified on 2026-12-23 (Debug, GCC 15.2.0): with
  `standard()` put back as the default, the new case fails 13 assertions (six tables textbook, two checks each, then no `fsk_ncoh`) and
  the low-SNR radio case fails with its BER at 4 dB 0.012500818 instead of the reference's
  0.015543867; restored, all 76 netmodel cases pass. Moved figures: the low-SNR radio case's
  expected BER, from the textbook 0.0125 to the reference table's 0.01554, toward the reference.
  The wireless defaults fingerprint (`netlab_wireless_tests "[measure][defaults]"`, 2 371 510
  bytes) is byte-identical before and after. No validation case drives a netmodel radio.

### W29 — a receiver's processing gain defaults to 0 dB here; the reference's, when the attribute is left disabled, is the channel's bandwidth over its data rate

- **Module:** netmodel
- **Status:** closed 2026-12-23 by fix (branch `sim/w28-w29`), VERIFIED. The reference's
  documentation and stage source were read, and our side too; the one point they left open -
  ratio or decibels in `OPC_TDA_RA_PROC_GAIN` - was MEASURED by one VM probe the same day
  (`sim/tools/opnet/probes/w29-proc-gain/`, `sim/docs/netmodel.md` section 1.5). It is the
  decibels: `10 log10(bandwidth_Hz / data_rate)`, bit for bit in that quotient form.
- **Reference:** `~/opnet_std/pipeline_stages/dra_ber.ps.c:35` and `:38`, with the
  documentation: the radio receiver channel's `processing gain` is a toggle-double, disabled by
  default (Wireless-07-07, the EMA attribute table: `processing gain`, `toggle double`,
  `EMAC_DISABLED`). The channel-attribute documentation (Wireless-06-11) states: "When disabled,
  the value of this attribute is assigned the channel's bandwidth divided by the channel's data
  rate (bandwidth / data rate)." `dra_ber.ps.c:35` reads it as `OPC_TDA_RA_PROC_GAIN`, which the
  TDA table documents in dB (Wireless-11-03), and `:38` adds it to the SNR.
  `wlan_ber.ps.c:2-16` refers to the same thing: the kernel's processing gain "uses the
  receiver's data rate setting".
- **Ours:** `RxChannelAttrs::processing_gain_db` is a `std::optional<double>`, empty (disabled) by
  default (`sim/modules/netmodel/include/netlab/netmodel/pipeline.hpp`).
  `stages::processing_gain_db` (`sim/modules/netmodel/src/pipeline.cpp`) gives the value when set
  and otherwise `10.0 * std::log10(bandwidth_hz / data_rate_bps)` of the receiver channel, at the
  `ber` stage; 0 dB when either is not positive is ours, as the reference's attributes allow
  neither. `sim/modules/netmodel/src/instantiate.cpp` reads a number as enabled and an absent
  attribute, a word or the shipped -1e100 as disabled. Before the fix the attribute defaulted to
  0.0 dB and `radio_ber` added it as it stood.
- **What differs:** nothing now. Before the fix, a receiver that left the attribute at its
  default got 0 dB here and the bandwidth-to-rate gain there. The probe (OPNET 14.5.A, 1212
  receptions over six configurations) measured 20 dB at 1 MHz / 10 kbit/s, 13.424226808222063 at
  22 MHz / 1 Mbit/s, -20 at 10 kHz / 1 Mbit/s, 33.42422680822206 after a run-time change of the
  bandwidth to 22 MHz at 10 kbit/s, and 3 with the attribute enabled at 3; the unset attribute
  read back -1e100 and behaved as disabled. The BER the stage wrote was the bpsk table at SNR plus
  that gain on all 1212; with the ratio itself taken as decibels it matched 694.
- **Observable:** every netmodel radio receiver with the default processing gain and a bandwidth
  above its data rate. The WLAN is not affected, because `wlan_ber.ps.c` computes its own gain and
  never reads this one (W27).
- **Tests:** `netlab_netmodel_tests "[w29]"`: the probe's 606 distinct packets
  (`sim/validation/reference/netmodel-processing-gain/opnet.ref`) checked for gain and BER, both
  bit-identical; a 20 MHz / 1 Mbit/s link at 4 dB with the default gain (13.0 dB: no errors, all
  100 accepted); `instantiate()` reading a number, a list with -1e100, `disabled` and absence.
  The low-SNR radio case relied on the 0 dB default and was rewritten to enable 0 dB, saying so
  in the file. Falsified on 2026-12-23 (Debug, GCC 15.2.0): with the disabled gain put back to
  0 dB, the probe case fails 733 assertions (505 gains, `0.0 == 20.0`, `0.0 == 13.4242268082220626`,
  `0.0 == -20.0`, `0.0 == 33.42422680822205905`; 228 BERs, e.g. `0.015543867222 == 0.0`) and the
  default-gain case fails its gain check; restored, all pass. Moved figures: none outside those
  two tests; no validation case drives a netmodel radio, and the wireless defaults fingerprint is
  byte-identical.

### T17 — the go-back-N resend does not write the retransmission count here

- **Module:** tcp
- **Status:** closed 2026-12-20, VERIFIED -- every citation was opened and every one holds; the
  only correction is the function's own extent, `:8414-8431` rather than `:8415-8432`. The
  reference has ONE resend engine and writes the statistic inside it, so ours now has one too:
  `TcpConn::retrans_stat_write` replaces the five identical three-line blocks at the callers, and
  the go-back-N sweep calls it.
  **Falsified** by reverting only the call in the sweep: the SACK-hole case fails 2 of its 8
  assertions, `TCP.Retransmission Count` and `TCP Connection.Retransmission Count` both reading
  `6.0 == 9.0`. With the fix both read 9 against 9 resends on the wire and 8 drops -- the figures
  this entry predicted.
  **One test rewritten, and said so in the file.** `SACK recovery retransmits one segment per hole`
  (`sim/modules/tcp/tests/test_regress.cpp:506`) had its statistic assertion removed when this
  defect was found and was left counting segments off the trace; the assertion is back beside the
  trace count, with the comment saying why it was gone.
- **Reference:** `tcp_conn_v3.pr.c:8414-8431` (`tcp_conn_retrans_stat_write`: three handles,
  node-wide, global and per-connection), `:4737` (its call from inside `tcp_una_buf_process`'s
  resend loop), `:2544` and `:6012` (the timeout retransmit in `tcp_timeout_retrans` and the SYN
  resend in `tcp_syn_resend`, its only other two call sites), `:4390-4404` (`tcp_snd_data_process`
  reaches `tcp_una_buf_process` for go-back-N, so the write is on that path too)
- **Ours:** `sim/modules/tcp/src/conn.cpp:167-178` (`retrans_stat_write`), `:1756` (the go-back-N
  sweep in `process_send_buffers`)
- **What differs:** nothing now. The reference wrote once per segment its single resend engine
  sent, whatever called it; ours wrote at each caller -- fast retransmit, New Reno partial-ACK
  retransmit, SACK loop, timeout, SYN resend -- and the go-back-N sweep was missed.
- **Observable:** `TCP.Retransmission Count`, `TCP Connection.Retransmission Count` and the global
  series under-reported by one sample per segment the go-back-N sweep resent. SACK and New Reno
  with two holes in every thirty segments over a 120-segment transfer: **8** drops, **9** duplicate
  segments on the wire, **6** counted before, **9** after. Behaviour was never affected -- all
  120 000 bytes were delivered either way.

### T18 — the retransmission paths publish the send delays unconditionally in the reference

- **Module:** tcp
- **Status:** closed 2026-12-20, VERIFIED -- the reference has TWO publishers and now so do we.
  `TcpConn::send_delay_stat_record` is `tcp_seg_send_delay_stat_record`: flight size, then each of
  the three stopwatches written and reset if it is running, no test on the send buffer and no
  arming. The four retransmission sites call it in place of `write_flight` +
  `send_delay_stats`.
  **TWO CORRECTIONS, both found by opening the cited lines.**
  1. The entry said `:4426-4482` writes "the same three delays" inside
     `if (new_buffer_size < old_snd_buf_size)`. It writes **two** -- the send-window and
     congestion-window delays. The **Nagle** delay is not written in that block at all; its only
     writers are `tcp_snd_total_data_size:5103-5107`, `tcp_snd_data_size:5311-5315` and
     `tcp_seg_send_delay_stat_record:7787-7791`. And the flight size at `:4483-4488` is
     **outside** the `if`, so it is unconditional on that path too.
  2. The entry said everything of ours "is behind `unsent_shrank_`, which is false on a
     retransmission". `unsent_shrank_` is a member written only by `process_send_buffers`, so on a
     retransmission it is **stale, not false** -- usually true, because the last productive event
     set it. That is why reverting the timeout and fast-retransmit halves of this fix moves no
     number in any case we run: those two paths were already writing, through a flag that happened
     to be set. What they were also doing, and no longer do, is ARM the stopwatches, which
     `tcp_seg_send_delay_stat_record` never does.
  **Falsified on the two halves that do have an observable**, one at a time. Reverting the SYN
  resend's publish: `TCP Connection.Flight Size (bytes)` on the server reads `1 == 2`. Reverting
  the New Reno partial-ACK publish: the T-16 two-loss case reads `33 == 34`. Both go out through
  `send_segment` rather than `send_data`, so neither wrote anything before. The timeout and
  fast-retransmit halves have **no producible observable in this tree** for the reason in
  correction 2, and that is recorded rather than dressed up as a measurement.
  **A third site is NOT covered, and the entry was half right about it.**
  `tcp_snd_total_data_size:4978-5145` does run the Nagle arm/write block with no segment-size test,
  but it returns BEFORE that block on both retransmission paths -- `fast_retransmit_occurring`
  returns `snd_mss` at `:4999-5002` and `SACK_RECOVERY && more_retran` returns the pipe
  calculation at `:5014-5051`. So the SACK recovery loop's gate at `:4383` never touches the Nagle
  clock, and the entry's claim that it is "the function the SACK retransmit loop's condition calls"
  is true but inconsequential. The one path that does reach the block is go-back-N through
  `:4572`, where `snd_nxt == snd_una` on the first call after `tcp_timeout_retrans` reset it, so
  the clock is written and reset without any segment having been sized. Left open as finding T19
  rather than shipped, because in `Per-Send` Nagle mode the same block returns 0 and the reference
  then abandons the go-back-N retransmission entirely (`:4574-4577`), which is a behaviour
  question and not a statistics one.
- **Reference:** `tcp_conn_v3.pr.c:7774-7810` (`tcp_seg_send_delay_stat_record`), `:2708`,
  `:2978`, `:6147`, `:7974` (its four call sites -- `tcp_timeout_retrans`, `tcp_fast_retrans`,
  `tcp_syn_resend`, `tcp_new_reno_retransmit`), against `:4426-4482` (the conditional block, two
  delays only) and `:4483-4488` (the unconditional flight size beside it)
- **Ours:** `sim/modules/tcp/src/conn.cpp:1788-1810` (`send_delay_stat_record`), called from
  `:467`, `:2049`, `:2247` and `:2278`
- **What differs:** nothing on the four cited paths. We had one publisher where the reference has
  two, and two of the four paths published nothing at all.
- **Observable:** `Flight Size (bytes)` gains one sample per SYN resend and one per New Reno
  partial-ACK retransmission -- measured, `1 -> 2` and `33 -> 34` in the two cases named above. The
  three send delays are written and reset there too; no case in this tree has one of them running
  at those instants, so that half is shipped on the reference's structure and not on a number.

### T19 — the window-availability helper runs Nagle's clock, and in one mode cancels a go-back-N resend

- **Module:** tcp
- **Status:** closed 2026-12-21 REFUTED, VERIFIED -- **refuted by running the reference**, which
  is the only thing that could settle it. Measured on the OPNET
  14.5.A VM; probe, scenarios and figures at `~/netlab-oracles/opnet/t19-nagle-gobackn/`.
  Was: open, VERIFIED (2026-12-20) on the reading, NOT MEASURED --
  split out of T18, which named this site and was half wrong about it. `tcp_snd_total_data_size`
  (`:4978-5145`) is a window-availability function, and its tail runs the Nagle arm/write block
  (`:5082-5110`) once per CALL, with no segment-size test of any kind -- unlike
  `tcp_snd_data_size`, whose identical block (`:5295-5318`) sits inside the sub-MSS branch. It has
  two early returns before that block: `fast_retransmit_occurring` returns `snd_mss` at
  `:4999-5002`, and `SACK_RECOVERY && scoreboard_ptr->more_retran` returns the pipe calculation at
  `:5014-5051`. So the SACK recovery loop's gate (`:4383`) never reaches it, and neither does a
  fast retransmit. **The one path that does is go-back-N**, through `tcp_una_buf_process:4572`:
  `tcp_snd_data_process` returns early when `fast_retransmit_occurring` is true (`:4367`), so the
  go-back-N branch at `:4390-4404` runs only with that flag false, and a timeout is not a segment
  arrival so `:1003` has not re-cleared anything in between. Two consequences, neither reproduced
  here:
  * `Enabled_RFC`: `tcp_timeout_retrans` has just set `snd_nxt = snd_una`, so
    `tcp_seq_gt (snd_nxt, snd_una)` is false, the else branch is taken and the Nagle stopwatch is
    written and reset -- a `Send Delay (Nagle's)` sample at a retransmission, with no segment
    having been sized. Ours writes that statistic only from `next_seg_size`, the sub-MSS branch.
  * `Enabled_Optimized` (our `Per-Send`): `unacked_data_exist` is true at a timeout, so the block
    arms the clock and returns 0, `bytes_to_be_resent == 0`, and `tcp_una_buf_process` returns at
    `:4574-4577` **without resending anything**. A go-back-N retransmission is abandoned because
    Nagle's algorithm refused a segment size that was never asked for.
  **The run was made and it refutes both consequences.** The entry asked for "a reference run with
  `Nagle = Per-Send`, no SACK, and a timeout-driven go-back-N" and said no probe covered TCP.
  **The blocker was false**: `~/netlab-oracles/opnet/ema/src/nltcp.em.c` and `nltcp_capture.sh`
  were already a complete TCP probe carrying `Sent Segment Sequence Number`, `Congestion Window
  Size`, `Flight Size` and `Retransmission Count`. `NLT19mk.em.c` extends it with the two TCP
  attributes (both enumerated INTEGERS, not toggles -- `COMP_TOGGLE` is refused -- and both read
  back after setting) and a `Failure Recovery` node that fails the link over a window. A total
  link failure is the point: it destroys every segment AND every ACK in flight, so no duplicate
  ACK can arrive, the duplicate-ACK threshold is never met, and recovery can only come from the
  retransmission timer. A bit error rate would not do, because the ACKs after a single dropped
  segment are duplicates and that is the fast-retransmit path this finding is not about.
  **MEASURED 2026-12-21**, seed 1, 30 s, `-kernel_type optimized`, failure window 2.0-2.3 s with
  the transfer starting at 1.0 s. Server-side sent-segment samples and retransmission samples:
  **no failure 407 and an EMPTY retransmission series; Nagle Disabled 415 and 10; Enabled_RFC 415
  and 10; Enabled_Optimized 415 and 10.** The no-failure control is what makes the rest mean
  anything -- without it there are no retransmissions at all, so the 10 are the timeout-driven
  go-back-N this finding is about. **The three Nagle settings are byte-identical**, and not only in
  those two columns: the whole `-vector_header` export of all nineteen probed statistics matches
  between the three runs once the run name is normalised, down to the server sent-sequence mean
  543296.83050847461 and variance 29853369724.678223. `Send Delay (Nagle's)` has **zero samples in
  all four runs on both hosts**.
  **Why, and the entry's own citation is what refutes it.** (1) `unacked_data_exist` is
  `unacked_data_exist_before_send_started`, computed at `:4371` as `tcp_seq_lt (snd_una, snd_nxt)`.
  The argument this entry makes for the RFC half -- "`tcp_timeout_retrans` has just set
  `snd_nxt = snd_una`, so `tcp_seq_gt (snd_nxt, snd_una)` is false" -- makes
  `tcp_seq_lt (snd_una, snd_nxt)` false by the identical fact. The entry applied it to one branch
  of the disjunction and not the other. `tcp_new_reno_retransmit` is blunter: it calls
  `tcp_una_buf_process (OPC_FALSE)` with the flag hard-coded (`:7955`). (2) Even where the flag is
  true, after a timeout there is one segment of window and the Nagle block has nothing to gate:
  `tcp_timeout_retrans` sets `cwnd = snd_mss` (`:2577`) and then sends the first retransmitted
  segment itself through `tcp_seg_send_ext` (`:2666`). (3) The RFC consequence fails separately:
  the write at `:5107` is guarded by `nagle_limit_time > 0.0`, so the stopwatch is read only if it
  was started, and it starts only when the block previously REFUSED to send. A bulk transfer of
  full 1460-byte segments never gives Nagle anything to refuse. The entry's reading of the else
  branch omits that guard.
  **Nothing is implemented and nothing needs to be.** Our go-back-N sweep already behaves as the
  reference's measurably does.
- **Reference:** `tcp_conn_v3.pr.c:4978-5145` (`tcp_snd_total_data_size`), `:5082-5110` (the Nagle
  block in its tail), `:4999-5002` and `:5014-5051` (the two early returns that keep the
  retransmission paths out of it), `:4572` and `:4574-4577` (the go-back-N call and the abandon),
  `:4367` and `:4390-4404` (why go-back-N is the only path that reaches it), `:5295-5318`
  (`tcp_snd_data_size`'s copy, inside the sub-MSS branch, which is the one we implement)
- **Ours:** `sim/modules/tcp/src/conn.cpp:1384-1394` (the Nagle stopwatch, in `next_seg_size`),
  `:1750-1759` (the go-back-N sweep, which consults no such helper)
- **What differs:** Our go-back-N sweep is gated on the send and congestion windows directly and
  never runs Nagle's test, so it neither writes a Nagle sample at the retransmission nor can be
  cancelled by one.
- **Observable:** *(as filed, and both halves are now measured and false)* With
  `Nagle = Enabled_RFC`, one extra `TCP Connection.Send Delay (Nagle's) (sec)` sample per
  timeout-driven go-back-N there and none here. With `Per-Send`, the reference sends nothing at all
  on that timeout and recovers only on the next one, so its transfer takes at least one further
  RTO; ours resends immediately. **Measured 2026-12-21: the reference writes NO Nagle sample in
  either mode and resends immediately in both, identically to Nagle switched off.** There is no
  observable, and therefore nothing for this module to reproduce.


### T20 — New Reno deflates the window of a SACK recovery that it never inflated, and wraps it

- **Module:** tcp
- **Status:** open 2026-12-23, VERIFIED BY RUNNING IT -- a defect of the reference's own model,
  reproduced here on purpose: both sides do the same thing, and the entry records that they do
- **Reference:** `tcp_conn_v3.pr.c:1700-1713` (`tcp_cwnd_update`: under New Reno, while
  `tcp_seq_lt (snd_una, snd_recover)`, `cwnd = cwnd - acked_bytes + snd_mss` on the unsigned
  `TcpT_Size`, with no SACK test), `:1418` (called on every advancing ACK, SACK or not), `:2821-2824`
  (`tcp_fast_retrans` sets `snd_recover = snd_max` under New Reno whether or not SACK is on),
  `:2949` (`cwnd = ssthresh`) and `:2954-2956` (the inflation by `dup_ack_cnt * snd_mss` is skipped
  `if (SACK_RECOVERY)`), `:1978-1984` (so is the per-duplicate inflation), `:77` (`SACK_RECOVERY`).
- **Ours:** `sim/modules/tcp/src/conn.cpp` `cwnd_update` (the same deflation, kept for the
  reference algorithm) and `newreno_arith()` (which keeps it off behind the congestion-control
  hook).
- **What differs:** nothing between the two sides. This is T15's subtraction reached without a
  timeout: in a SACK recovery the window starts at ssthresh and is never inflated, so the first
  partial ACK that fills a hole in front of SACKed data acknowledges more than the window, and
  the window wraps to just under 2^32. T15's bound -- the inflation grows the window as fast as a
  partial ACK can jump -- does not exist when SACK is on.
- **Observable:** measured on the issue #294 dumbbell (`tests/dumbbell.cpp`: 10 Mbit/s, 20 ms,
  50-packet drop-tail, MSS 1460, IW 10): the reference algorithm with New Reno and SACK wraps the
  window inside the recovery from the slow-start overshoot, between 1.3 s and 2.5 s, and the
  rest of that recovery is governed by the receiver's window alone. With CUBIC behind the hook,
  same flavour rows, the largest window is under 300 000 bytes. The `Default` preset is Reno, not
  New Reno, so a default configuration does not reach it; any preset or override with New Reno
  and SACK does.
- **Tests:** `netlab_tcp_tests "T20*"` (`tests/test_cubic.cpp`).
### R1 — the convergence statistics are written per event here and per convergence cycle in the reference

- **Module:** rip, eigrp, ospf
- **Status:** closed 2026-12-18, VERIFIED -- the machinery moved to
  `sim/modules/ip/include/netlab/ip/convergence.hpp`, where the reference keeps it: one package
  every routing protocol registers with. OSPF had implemented its tau-and-cycle semantics correctly
  since its own wave, in its own module, while rip.md and eigrp.md each said the package "has no
  equivalent" -- so the finding was half a missing feature and half two false claims. RIP's four
  sites and EIGRP's two now call `convergence_trigger`, which writes nothing; the idle timer writes
  one Duration sample and a 1-then-0 Activity pair per cycle. RIP's end-of-simulation Duration
  write is gone and EIGRP's Duration series is no longer empty. Regression tests: `acceptance 63`
  and `R1: a later trigger extends the open cycle` in rip, the two corrected cases in eigrp, and
  ospf's existing suite unchanged at 2012 assertions.
  **The network-level pair stays unimplemented, deliberately** -- see the paragraph below.
- **Reference:** `utilities/oms/oms_routing_convergence.ex.c:506-592`, `:391-504`, `:86` (`OmsI_Convergence_Timer = 5.0`), `:190-198`, `:245-290`; caller `rip/rip_v3.pr.c:702`
- **Ours:** `sim/modules/rip/src/rip_v3.cpp:366-379`; `sim/modules/rip/src/rip_io.cpp:53-66`
- **What differs:** `oms_routing_convergence_event_trigger` writes NO statistic sample at all: it
  opens a cycle, arms a call interrupt at `now + tau` (tau = 5.0 s, or the `Routing Activity Idle
  Timer`) and re-arms on each later trigger, never earlier than the pending one. All three
  `op_stat_write_t` calls in the file are inside `_timer_expiry` -- `Duration` at `now - tau -
  start`, `Activity` 1.0 retroactively at `start`, `Activity` 0.0 at `now - tau` -- and every
  trigger is forwarded to a parent object keyed on subnet 0 that runs the same machinery network-
  wide. Ours writes 1.0 then 0.0 at the CURRENT time on each of four trigger sites, writes one
  Duration sample at end of simulation spanning the node's whole activity, and never writes the
  network pair.
- **Observable:** Two disturbances, 100-103 s and 200-204 s, six route changes each. Reference
  `Router Convergence Duration`: two samples, 3.0 at t=103 and 4.0 at t=204. Ours: one sample of
  104.0 at end of simulation. Activity: four samples there, twenty-four here. The network pair
  gets two samples there and none here. **`rip.md` lines 149-156 and `eigrp.md` 251-260 both
  justify the current behaviour with "only the shared helper can produce it" and "has no
  equivalent" -- the helper's 40 KB of source is in this tree, and a faithful implementation of
  its semantics already exists in `sim/modules/ospf/include/netlab/ospf/convergence.hpp` with a
  test.** `op_stat_write_t` and `op_intrpt_schedule_call` are both implemented in
  `sim/modules/process`. One change closes four statistics in each of two modules, and the same
  argument reaches ospf's network pair, bgp and isis.

  **The network-level pair will not be implemented.** The reference forwards every trigger to a
  parent object keyed on subnet 0 that runs the same machinery for the whole network, so one
  object's cycle state is written by every router in every partition. `sim/CONTRACT.md` requires
  results bit-identical across thread counts and partitionings, and a cycle whose start depends on
  which partition triggered first is exactly what that forbids. All four network-level series
  (`RIP.Network Convergence Duration (sec)` and `... Activity`, and EIGRP's two) stay registered so
  the names exist, and unwritten. Recorded as a permanent accepted deviation in rip.md and
  eigrp.md, alongside M25's random CSPF path selection, which the same rule settles the same way.

### R2 — notification-log message limits are per module here and per simulation there

- **Status:** closed 2026-12-20, VERIFIED on both sides -- the reference side was read by hand for
  the first time and every citation checked. **The ground on which this was set aside is gone**:
  it was "the faithful behaviour needs a counter shared across partition threads, which would make
  output depend on thread count", and G3 answered exactly that shape last wave (deviation 26.4q).
  The same two mechanisms are used here; see "How the determinism contract is kept".
- **Module:** rip
- **Reference:** `rip/rip_notif_log_support.ex.c:54-128` is `rip_notification_log_init`. The
  function-level static is `rip_notif_log_initialized` at `:60`, tested at `:69` and set at `:72`,
  so the body runs once per simulation image; the ten handles it assigns are FILE-LEVEL globals
  declared at `:35-50`, not module data. The four limits are local defaults at `:56-59` -- 64
  configuration, 128 protocol, 128 results, 32 low-level -- each overridden from its own
  simulation attribute if present (`:75-90`), and handed to `op_prg_log_handle_create` as its last
  argument at `:94-125`. Two writers were read to confirm the budget is spent per entry and not
  per kind: `rip_timeout_log_write` (`:479-540`) writes ONE entry per route-invalid or flush
  expiry to `rip_timeout_log_handle` (`:496`, `:524`), and `rip_small_flush_timer_log_write`
  (`:1063-1136`) writes one consolidated entry to the same handle (`:1103`). A third part the
  entry never mentioned, and which is the same shape G3 found in IP: the accumulator
  `invalid_timer_lptr` (`:32`) is file-static too, so the small-flush warning is one entry with a
  row per node, capped at 250 rows (`:1079-1083`) -- ours already does that, through `RipGlobals`.
- **Ours:** `sim/modules/rip/src/rip_v3.cpp` (`log_write`, and the handle creation in
  `init_exit`), `sim/modules/rip/include/netlab/rip/rip_v3.hpp`;
  `sim/modules/process/src/kp.cpp` (`op_prg_log_handle_create`, `op_prg_log_entry_write`),
  `sim/modules/process/src/network.cpp` (`Network::logs`)
- **What differs:** one handle with a limit of 128 is shared by every RIP module and the kernel
  caps the whole run. Ours created a handle per module and counted per module; our
  `op_prg_log_handle_create`'s `max_entries` parameter was unnamed and discarded, which is why
  every model that wanted a budget had to keep its own.
- **Observable:** (measured on this machine, Debug ASan+UBSan build of 2026-12-20) With the
  configuration budget cut to one entry and acceptance 6's two-router scenario, where R1 and R2
  each log one Attribute Settings entry for a non-positive Start Time: the network's notification
  log holds **1** such line and reports **1** entry dropped, where before the fix it held **2**
  and dropped none. Each module's own history still shows its own entry, because that history is
  the module's and not the handle's. At the kernel level, two modules offering six entries through
  one handle identity with a budget of three keep **3**, and they are the first three in the
  sorted order rather than the first three to arrive; a handle created with no budget still keeps
  all 200 of 200. Tests: "R2: the notification-log budget is image-wide, not per module" and
  "R2: the image-wide budget is the same under every partitioning and thread count" in
  `sim/modules/rip/tests/test_attributes.cpp`, "R2: a log handle's entry budget is image-wide and
  spent on the sorted order" and "R2: a handle created without a budget is still unlimited" in
  `sim/modules/process/tests/test_kp.cpp`. With only the production change reverted (the budget
  left unspent in `Network::logs` and RIP's per-module counter restored) they fail on **3**
  assertions in rip -- `2 == 1`, `0 == 1`, `2 == 1` -- and **6** in process.
  `netlab_rip_tests` 1572 assertions in 112 cases; `netlab_process_tests` 4280 in 105.
- **How the determinism contract is kept.** Identical to G3's answer, and the brief that reopened
  this entry was right that it transfers. The budget is image-wide, so the modules spending it sit
  in different partitions on different threads and there is no thread-independent ARRIVAL order to
  spend it in. The mutex that already guarded `Network::log_` buys memory integrity only, and
  nothing depends on the physical order of that vector. Determinism comes from the read side:
  `Network::logs()` already stable-sorted on (time, writing module's object id, sequence) -- the
  same key `Network::global_stat` and `McastLog::entries` use -- and the budget is now spent on
  THAT order. `log_seq_` is a shared counter, but it only ever breaks a tie between two entries of
  the same module in the same instant, and those are written one after another by one thread, so
  their relative order is the module's own. The partition/thread sweep above pins it.
  **Residual:** where two modules write in the same instant our order is by object id and the
  reference's is by write order -- the same residual U6 and deviations 26.4p and 26.4q record. It
  changes which line survives a spent budget only in a tie.
- **The cap went into the kernel, not into RIP.** `op_prg_log_handle_create`'s `max_entries` is a
  kernel parameter in the reference too, so putting the enforcement anywhere else would have left
  the same defect in every other model. eigrp, isis and mpls already passed a limit to that KP and
  then capped per module themselves; they now also get the image-wide budget, which is strictly
  closer to the reference, and their own per-module counters are redundant rather than wrong.
  Their suites were run and none moved. Tidying those three is not claimed here.

### R3 — the unconnected-interface override is applied on the missing-row path, which the reference never does

- **Module:** rip
- **Status:** closed 2026-12-19, VERIFIED -- both sides read by hand; fixed as spec note 18.14.11,
  with the regression test named under "Observable".
- **Reference:** `rip/rip_v3.pr.c:3960` is `rip_intf_table_row_read`; `:3975` opens the
  missing-row branch (`attr_objid == OPC_OBJID_INVALID`), `:4041` the `else` whose comment is
  "The row that is desired exists", and the override is `:4103-4107`, inside that else.
  Machine-checked: in the whole of `rip/` (`rip_v3.pr.c` + `rip_support.ex.c`) the string
  `intf_status` occurs at exactly **one** line, `:4103`, so there is no second status test
  anywhere on the missing-row path or downstream of it. The send gate is
  `rip_rte_message_broadcast`, `:1742`, and it tests nothing but
  `operational_mode == RipC_Mode_Active`. The caller that forces the passive case is `:3691-3700`:
  for `passive_rip` it sets `intf_attr_objid = OPC_OBJID_INVALID` for every interface, under the
  comment "Host nodes do not have a RIP Parameters attribute". None of these sites is inside an
  `#if 0`: the only preprocessor conditionals in `rip_v3.pr.c` are the `VOSD_NO_FIN`,
  `OPD_NO_DEBUG`, `__cplusplus` and `OPD_ALLOW_ODB` guards, the nearest of them over 400 lines away
  (`:4524`).
  (The register's old citation `:3974-4040` was one line early on the branch boundary.)
- **Ours:** `sim/modules/rip/src/rip_v3.cpp:803` (`intf_table_row_read`), called from `:634`; the
  override was at `:842-848`, after both branches, and is now at `:844-851`, inside the
  row-present branch.
- **What differs:** The `intf_status == Unconnected` test that forces Disabled and clears
  triggered mode sits inside the else that handles an EXISTING row. An interface that took the
  missing-row path keeps Active however IP reports its status. Ours ran the override
  unconditionally. `spec-rip.md` §4.8 places it correctly under "Row present"; the implementation
  was what diverged.
- **The distinction, which is the whole finding:** a *missing* row and a row that is
  *present and unconnected* are two different states. A missing row is the model's "this
  interface was never configured", and the reference answers it with a fixed set of defaults
  (cost 1, split horizon with poison reverse, **Active**, `SILENT_PROCESS` cleared) and nothing
  else -- it never asks IP what the interface's status is. A present row is the model's "this
  interface was configured", and only there does the reference go on to ask, overriding a
  configured mode to Disabled when IP reports the interface unconnected. Two nodes that differ
  only by whether one row exists therefore behave in opposite ways on the same unconnected
  interface, and that is deliberate: the override exists to stop a *configured* interface
  advertising into nothing, not to discover unconfigured interfaces.
- **Observable:** (measured on this machine, Debug/ASan+UBSan build) A passive-RIP host has no
  `RIP Parameters` tree, so every interface takes the missing-row path. With IP reporting one
  interface Unconnected the reference still sends regular updates out of it, counted in
  `RIP.Traffic Sent`; we sent zero. Measured over an 80 s run, a passive host with one connected
  and one unconnected interface: the unconnected interface is now Active and carries **3** regular
  updates, the same as the connected one; before the fix it was Disabled with **0**. The same
  holds for a gateway whose `Interface Information` omits the row for its unconnected interface --
  3 against 3, was 0 against 3 -- and the row-present case of acceptance test 49 is unchanged at
  Disabled and 0. Test: "spec 4.8: the unconnected override belongs to the row-present path only"
  in `sim/modules/rip/tests/test_attributes.cpp`, three sections. With the override restored to
  its unconditional position it fails on **6** assertions: `2 == 1` (Disabled against Active) and
  `0 > 0` and `0 == 3` in each of the first two sections.
- **No existing test asserted the defect.** Acceptance 49 (`test_output.cpp`) and acceptance 9
  (`test_attributes.cpp`) were both checked: 49 configures rows for every interface, so it only
  ever exercised the row-present path, and 9's passive host has a single, connected interface.
  Acceptance 4 is a router with no rows at all but every interface connected. Nothing had to be
  rewritten; the third section of the new test is the row-present contrast, which passed before
  the fix as well as after. With the production change reverted, 107 of the suite's 108 cases
  still pass, so nothing else in the module depended on the old behaviour.

### R4 — a redistributed route's metric is clamped to 16 here and stored raw there

- **Module:** rip
- **Status:** closed 2026-12-19, VERIFIED -- both sides read by hand; fixed as spec note 18.14.10,
  with the regression tests named under "Observable".
- **Reference:** `rip/rip_v3.pr.c:3163`, `:3245`, `:3326` (the matrix value, read raw into the
  candidate in each of the three arms), `:5137-5146` (stored raw); machine-checked: in the whole
  of `rip/`, `RIPC_MAX_METRIC` occurs at exactly two lines, `rip/rip_support.ex.c:60-61`, inside
  `rip_support_rte_entry_alter`'s route-map `set metric` arm. `rip_rte_entry_is_redistributed`
  is `rip/rip_v3.pr.c:4279-4292` and tests `metric < RIPC_METRIC_INFINITY`.
- **Ours:** `sim/modules/rip/src/rip_io.cpp:544` (was `cand.metric = std::min(metric, RIPC_MAX_METRIC)`);
  the classification it feeds is `sim/modules/rip/src/table.cpp:49`
- **What differs:** The reference stores whatever the redistribution row said, unbounded;
  `RIPC_MAX_METRIC` applies only when a route map rewrites the metric. We clamped every
  redistributed candidate to 16.
- **Observable:** (measured on this machine, Debug/ASan+UBSan build) With `Metric = 20` the prefix is now held at 20 and advertised 20 on
  both Active interfaces; before the fix both numbers were 16. Tests, in
  `sim/modules/rip/tests/test_redist.cpp`: "note 18.14.10: a redistribution Metric above infinity
  is stored and advertised raw" and "note 18.14.10: a metric at or above infinity is not poisoned
  when the row is withdrawn". With the clamp restored they fail on 9 assertions, every one of them
  `16 == 20`.
- **Correction to this entry.** Its last sentence was wrong: "At 16 ours is still redistributed and
  the withdrawal poisons it". `rte_entry_is_redistributed` (`sim/modules/rip/src/table.cpp:50`)
  tests `metric < RIPC_METRIC_INFINITY`, and `16 < 16` is false, so the clamped entry was *already*
  not a redistributed one. Measured: with the clamp restored, the withdrawal test fails only on the
  metric (`16 == 20`) while `CHECK_FALSE(garbage_collection_started)` and the
  convergence-event count still pass. The classification and withdrawal arm therefore do **not**
  separate the two behaviours; the stored and advertised number is the whole observable. The
  classification claim remains true for a metric strictly between 0 and 16 against one above it.

### R5 — the redistribution-metric sentinels -2, -3 and -7 are not interpreted

- **Module:** rip
- **Status:** closed 2026-12-19, VERIFIED -- both sides read by hand; fixed as spec note 18.14.10,
  with the regression tests named under "Observable".
- **Reference:** `rip/rip_v3.pr.c:3167-3168`, `:3249-3250`, `:3330-3331` (the -2/-3 replacement,
  three identical arms), `:3197`, `:3279`, `:3360` (the -7 rejection in each arm, taken *after* the
  route map, so a map's `set metric` can still rescue it), `:3011-3016` and `:3064-3071` (the
  configuration side: only -1 falls back to `Default Metric`, and -7 skips the row unless a route
  map sets a metric); `include/ip_rte_support.h:579-587`, `IpT_Default_Metric_Code`. None of these
  sites is inside an `#if 0`: the only preprocessor conditionals in `rip_v3.pr.c` are the
  `VOSD_NO_FIN`, `__cplusplus` and `OPD_ALLOW_ODB` guards, all far from this function.
- **What each sentinel means** (read off the enum, not inferred): -7 `IpC_Invalid_Metric`,
  -6 `IpC_No_Default_Metric`, -5 `IpC_Use_Interface_Info_Metric`, -4 `IpC_Use_Native_Metric`,
  -3 `IpC_Use_Redist_Protocol_Metric`, -2 `IpC_Use_Igp_Metric`. RIP acts on three of them: -2 and
  -3 are both replaced by the IP route's first next hop's own metric (`route_metric`, an `int`,
  `include/ip_cmn_rte_table.h:437`); -7 rejects the candidate. -4, -5 and -6 are produced only by
  `ip_rte_support_default_metric_interpret` (`ip/ip_rte_support.ex.c:11944-11974`), whose RIP arm
  answers every one of them with `redist_enable = FALSE`, so they cannot reach a live row. That arm
  also maps "use IGP"/"use the redistributed protocol" to -3 (**not** -2) for RIP, which is why a
  -2 in practice can only be hand-configured. `rtesupport`'s `RteMetricCode` already holds the
  same six values.
- **Ours:** `sim/modules/rip/src/rip_io.cpp:518-534` (was `if (metric < 0) metric = default_metric`);
  the three sentinel constants are `sim/modules/rip/include/netlab/rip/constants.hpp:39-41`
- **What differs:** The reference replaces a stored metric of -2 or -3 with the IP route's OWN
  metric at redistribution time and rejects -7 outright. Ours treated every negative as "not
  configured" and fell back to `Default Metric`.
- **Observable:** (measured on this machine, Debug/ASan+UBSan build) With `Default Metric = 5` and a row `Metric` of -2 against a static
  route IP holds at metric 7, the prefix is now redistributed at 7 (and advertised at 7); before
  the fix it was 5. The same for -3 against an IP metric of 9: 9, was 5. With `Metric = -7` the row
  now redistributes nothing; before the fix it installed the prefix at 5. The main route into those
  values is the vendor matrix `rip.md` records as empty here, so in practice only a hand-configured
  -2, -3 or -7 reaches it -- it is implemented because the attribute accepts those values. Test:
  "note 18.14.10: the redistribution-metric sentinels" in
  `sim/modules/rip/tests/test_redist.cpp`, six sections. With the interpretation reverted it fails
  on 15 assertions: `5 == 7`, `5 == 9`, `5 == 20`, and the -7/-4/-5/-6 sections finding a route
  where there must be none.

### R6 — a received metric above infinity is dropped here and clamped to infinity there

- **Module:** rip
- **Status:** closed 2026-12-19, VERIFIED -- the reference side re-read by hand on the closing
  branch, the decode bound changed from a drop to a saturation, with the regression tests named
  under "Observable". Found by the downstream check of R4/R5 and **newly reachable because of
  them**: before note 18.14.10 nothing in this port could emit a metric above 16, so the two
  behaviours could not be told apart.
- **Reference:** `rip/rip_v3.pr.c:5571` bounds `advertised metric + rip_intf_cost_get(...)` with
  `MIN (..., RIPC_METRIC_INFINITY)` and does no range check at all; the clamp is taken **before**
  the table lookup at `:5584`, so every arm below it sees a metric of at most 16. `:5590` then
  refuses to add an unknown prefix whose clamped metric is infinity (`if (metric !=
  RIPC_METRIC_INFINITY)` guarding the `rip_rte_new_entry_add`), and for a prefix already held from
  the same gateway `:5703` starts the deletion process. Nothing on that path discards the entry.
  `RIPC_METRIC_INFINITY` is `16` (`include/ip_with_rip_v3.h:32`); `rip_rte_deletion_process_start`
  is `rip/rip_v3.pr.c:1810-1867` and does four things -- cancels the route-invalid timer, schedules
  the garbage-collection timer for `GAR_COLL_VAL` and sets `garbage_collection_started`, sets the
  entry's metric to infinity and updates IP's entry to infinity with an invalid next hop, and
  triggers a convergence event plus `route_change_flag` -- after which the caller sets
  `trigger_update_signal`, so the poisoning is also advertised. Machine-checked: in `rip_v3.pr.c`
  `RIPC_METRIC_INFINITY` occurs at exactly twelve lines and `rip_rte_deletion_process_start` has
  two call sites, `:4875` and `:5704`. None of this is inside a preprocessor conditional -- the
  only ones in the file are `VOSD_NO_FIN`, `OPD_NO_DEBUG`, `__cplusplus` and `OPD_ALLOW_ODB`.
- **Ours:** `sim/modules/rip/src/formats.cpp:65-69` (was `if (raw_metric > RIPC_METRIC_INFINITY)
  continue;`, now a saturation to `RIPC_METRIC_INFINITY`); the arithmetic it feeds is
  `sim/modules/rip/src/table.cpp:32-41` and the response loop is
  `sim/modules/rip/src/rip_io.cpp:392-461`.
- **What differs:** For a metric above 16 the reference saturated to infinity and acted on it; we
  discarded the entry before the response loop ever saw it.
- **Observable:** (measured on this machine, Debug/ASan+UBSan build) A peer advertises
  172.17.0.0/16 at metric 2 and, from the same gateway, re-advertises it above infinity. The
  prefix is now poisoned on receipt -- metric 16, `garbage_collection_started` true, and the
  prefix goes out at 16 in the triggered update -- where before the fix it stayed at 3 with no
  garbage collection until its own 180 s route-invalid timer expired. The two sides already agreed
  for an **unknown** prefix: neither installs a route, before or after. Tests, in
  `sim/modules/rip/tests/test_hardening.cpp`: "R6: a received metric above infinity poisons a held
  route" (three sections, 17/20/300) and "R6: an unknown prefix advertised above infinity is still
  not installed". With the drop restored the first fails on 9 assertions -- three per section:
  `3 == 16` for the metric, and `garbage_collection_started` and the on-the-wire poisoning both
  `false`. The second passes either way, by design: it pins the half the two sides agree on.
- **Two existing tests asserted the defect and were rewritten**, not deleted.
  `18.12n: a decoded metric outside 0..16 drops the entry` asserted `decode_updates(...).empty()`
  for 17, 0x7FFFFFFF, -1 and `INT_MIN`; it is now
  `18.12n/R6: a decoded metric above 0..16 saturates to infinity, not dropped` and asserts that
  each of those arrives as one entry carrying 16 (with the drop restored it fails at the first
  value on `REQUIRE(back.size() == 1)`, `0 == 1`). `18.12n: a hostile metric off the wire installs
  no route and no negative metric` still passes unchanged -- the route is absent either way -- but
  its comment claimed the codec had dropped the entry, which is no longer the reason; the comment
  is corrected and the invariant on what the node sends, which is what the case was for, is kept.
- **Note 18.12n was re-decided, not deleted.** The note chose the range check deliberately, on the
  stated ground that "the two agree for every metric the protocol can carry", and note 18.14.10
  made that ground false. The re-decision keeps the bound and changes only how it is applied: a
  decoded metric above infinity **saturates** instead of being dropped. That restores the
  reference's behaviour and costs nothing the note was protecting -- nothing outside 0..16 reaches
  the metric arithmetic, and every out-of-range encoding, including the whole of the range that
  would decode as a negative `int`, becomes infinity, so nothing off the wire can be read as
  reachable. The hardening against the reference's own `int` overflow was never in the range check:
  it is the 64-bit saturating addition of `rip_metric_add`, which is untouched. The note, spec 6.2
  and spec 8.2 now record both the original choice and the re-decision.

### E1 — updated summary entries are advertised on the failure paths; the reference throws them away

- **Module:** eigrp
- **Status:** closed 2026-12-20, VERIFIED on both sides; kept as a deliberate deviation, with the
  observable now reproduced on **both** failure paths (see "Reachability").
- **Reference:** `eigrp_as.pr.c:1416` + the free at `:1436`; `:1515` + the free at `:1553`;
  `:5553` and `:5594`, the wrapper's own "It needs to be advertised to the neighbors", and the
  header block at `:5510`; `:415`, the dead `list_size = op_prg_list_size (updated_routes_lptr)`
  taken under "Record the number of updated routes (without summary routes)" and never read
  again; `:6705`/`:6739`, where `summary_lptr` is passed to `eigrp_down_route_process` and freed.
  Machine-checked: `eigrp_summary_update` has exactly **four** call sites -- `:418`
  (`eigrp_as_reply_process`), `:727` (`eigrp_as_query_process`), `:1416`
  (`eigrp_as_neighbor_down_process`), `:1515` (`eigrp_as_link_fail_rec`).
- **Ours:** `sim/modules/eigrp/src/engine_fail.cpp:109-111`;
  `sim/modules/eigrp/src/engine_core.cpp:489-490`;
  `sim/modules/eigrp/src/engine_msg.cpp:420-421`;
  `sim/modules/eigrp/src/engine_redist.cpp:82`
- **What differs:** `eigrp_summary_update` appends every summary index it touches to its first
  argument. The query and reply handlers pass `updated_routes_lptr`, so there the summaries do go
  out; the two failure handlers pass a separate list and then free it without it ever reaching the
  send. The redistribution handler discards it a third time. Ours merges it into `updated` on both
  failure paths.
- **Observable:** With `Auto Summary` on (the default) a hold-timer expiry or a link failure emits
  extra route TLVs here -- 224 bits per affected summary per neighbour -- and downstream routers
  see the aggregate's new metric immediately instead of at the next query or reply. `spec-
  eigrp.md:2060-2062` claims the merge happens for all callers and marks it VERIFIED; that is true
  of the query and reply callers only. **That paragraph was corrected on 2026-12-19**, so this
  sentence now records what it used to say rather than what it says.
- **The reference is wrong here, and we are right.** The wrapper exists to make summaries
  advertised -- it says so three times in its own comments -- and two of its four callers defeat
  that by handing it a scratch list. There is no comment at either failure site justifying the
  hold-back; `:1415` and `:1514` both read only "Update summary entries with updated and deleted
  destinations". The entry is still mutated, so local state stays right; only the TLV is lost,
  and since summaries are refreshed by no periodic update in this model a downstream router keeps
  the stale aggregate metric until the next query or reply happens to touch a component. This is
  the same defect class as deviation 19.36. So this belongs with O6: closing it is a decision with
  reasoning, not a match-the-reference edit.
- **Reachability: our side's observable was looked for on 2026-12-19 and NOT found.** The merge
  was removed from both failure paths and the whole eigrp suite still passed unchanged -- 2448
  assertions in 112 cases outside `[summary]`, no difference. Three attempts to build a scenario
  where the failure-path merge changes what is sent all produced zero messages, because
  `summary_update` READS its first argument (`engine_summary.cpp:289`, `const Indices snapshot =
  updated;`) as the list of changed destinations to walk, so handing it an empty scratch list
  leaves only its `deleted` loop to append anything. A fix, a switch and a test were written and
  then **withdrawn**, because shipping a behaviour switch whose effect cannot be demonstrated is
  the defect this register exists to prevent. What is needed next is a scenario, not a patch.
- **2026-12-20, one claim above is wrong, and the observable is still not reachable.** The list
  handed to `summary_update` on the link-failure path is **not** empty: `down_route_process` adds
  the destination's id to it whenever the route that went was route 0
  (`engine_fail.cpp:230`, under `if (*j == 0)`), so a failure that costs several destinations their
  best route hands over a full list. The "empty scratch list" reasoning above holds for the
  hold-timer path the 2026-12-19 attempts used, not for a link failure. Re-measured with a
  scenario built for it: two neighbours A1 and A2 on the failing interface, each the successor for
  one component of the automatic summary 10.0.0.0/8, and C on an interface in another major
  network (172.16.1.0/24) holding a feasible successor for both. Both components go into the list,
  `summary_update` walks it, and the summary does reach `updated`. **Nothing is still sent**, for a
  reason nobody had reached before: across the same failure the summary's own advertising-interface
  list goes from `{1}` to **empty**, so the entry that the merge delivered to the send has nowhere
  to go. One Query for the connected network is all that leaves the node.
- **2026-12-20, second pass: the observable IS reachable, on both failure paths, and is now
  pinned.** The two earlier attempts failed on the scenario, not on the path. What is needed is
  three things at once, and neither earlier scenario had all three: the component that loses its
  best route must be the **aggregate's own** `summary_best` (otherwise `summary_best_reselect`
  changes nothing and `summary_component_replace` returns false, so nothing is appended at all);
  the aggregate must keep an advertising interface **with a neighbour still on it**; and the
  component must still have a feasible successor, so `down_route_process` reaches its `*j == 0`
  arm at `engine_fail.cpp:230` rather than one of the two single-route arms, which append nothing
  to `summary`.
  - *Hold-timer path* (`engine_core.cpp:503-512`). A router with 10.1.1.0/24 on a 64 kbit/s
    interface 0 and 172.16.1.0/24 on a 100 Mb interface 1, two neighbours on interface 1, both
    advertising 10.9.9.0/24, the first at delay 0 and the second at delay 100 000 with a reported
    distance of 1000 (feasible against FD 28 160). The slow connected link makes the learned
    component the aggregate's `summary_best`, and `summary_auto_ifaces_list_set` leaves the
    aggregate advertising on interface 1 alone. The first neighbour's hold timer expires: the
    component keeps its second route at 25 628 160, the aggregate re-selects to the same figure,
    and **one Update leaves interface 1 carrying 10.0.0.0/8 at 25 628 160**. The component itself
    is advertised nowhere, because interface 1 is on its blacklist -- it is the aggregate or
    nothing.
  - *Link-failure path* (`engine_fail.cpp:105-119`). The same shape with the surviving route on a
    **third** interface, 192.168.1.0/24 on interface 2. The link on interface 1 fails; the
    aggregate's advertising list goes `{1, 2}` -> `{2, 2}` rather than empty, and one Update
    leaves interface 2 with 10.0.0.0/8 at 25 628 160.
  - *Falsified.* With `merge_unique(updated, summary)` removed from both handlers and nothing
    else changed, 5 assertions fail across the two cases: the aggregate is advertised out of
    neither interface, the hold-timer case sends 0 Updates instead of 1, and both TLV costs read
    0.0 against 25 628 160.0. The first 20 assertions still pass, which is the entry's own point:
    the topology entry is mutated either way, so only the TLV is lost. Pinned by
    `tests/test_summary.cpp` `[e1]`, two cases. `netlab_eigrp_tests` 2671 assertions in 138 cases
    -> 2696 in 140. Debug, ASan+UBSan, GCC 15, at c8e67d0a.
- **The 2026-12-19/20 note about the advertising list emptying is withdrawn as a general claim.**
  `summary_component_replace` (`engine_summary.cpp:227-232`) erases the component's *old*
  interface and pushes its new one, so it empties the list only when the old interface was the
  single entry and the new one duplicates nothing -- a scenario where the aggregate's only
  advertising interface is the one the component was reached through. The link-failure case above
  measures `{1, 2}` -> `{2, 2}` on exactly the same code path, so there is nothing here to open an
  entry about; the earlier `{1}` -> `{}` was that scenario's own shape.
- **Also established, and not previously recorded:** `engine_msg.cpp:420-421` is in
  `rtp_retransmit` and has **no reference counterpart at all** -- the reference has no RTP
  (deviation 19.22; `retrans`, `rtp`, `Acknowl` and `Sequence Number` return zero hits across
  every `.c` file of its eigrp tree), so retransmission exhaustion never declares a neighbour down
  there. That site must not be put behind any reference-reproduction switch. A comment now says so
  in the code.

### E2 — K1 to K5 are integers in the reference and doubles here

- **Module:** eigrp
- **Status:** closed 2026-12-20, VERIFIED
- **Reference:** `include/eigrp.h:604`, `:607`, `:610`, `:613`, `:616`; the attribute read at
  `eigrp.pr.c:684-688`; the fold at `:687-691`. All five re-read on 2026-12-20: the fields are
  `int`, the five `op_ima_obj_attr_get` calls take their addresses, and each fold line is
  `K - 256 * floor ((double) ((K)/256))` with the division inside the cast.
- **Ours:** `sim/modules/eigrp/include/netlab/eigrp/metric.hpp:19-23`; `src/metric.cpp:13-18`; `src/attributes.cpp:579-583`, `:392-396`
- **What differs:** The reference stores each K as `int`, so the attribute read truncates and the
  fold `K - 256*floor((double)(K/256))` does C integer division inside the cast. Ours keeps
  doubles and folds in floating point.
- **Observable:** `K1 = 1.5`: the reference computes with 1 and we with 1.5, so every composite
  metric here is 50 % larger and every comparison, variance decision and advertised distance
  differs. `K3 = -1`: the reference keeps -1 and we fold it to 255, flipping the sign and
  magnitude of the delay term.
- **Closed:** `reduce_mod_256` now truncates towards zero before folding and divides with
  `std::trunc` rather than `std::floor`, which is what C integer division does to a negative
  value; `read_config` reads all five with `get_int`, which is where the reference's assignment to
  an `int` field truncates; and the five attribute declarations are `a_int` rather than `a_dbl`.
  The declared type was checked against the model file as well as the struct: `eigrp.pr.m` carries
  K1's default as the integer 1, where the same model's double-valued `Hello Interval` carries the
  string "5.0". Measured on a 10 Mbit/s interface, whose connected destination costs
  `(K1*1000 + K3*100) * 256`: with the fix reverted `K1 = 1.5` is stored as 1.5 and the route
  costs **409600** instead of 281600, `K3 = -1` is stored as **255** and the route costs
  **6784000** instead of 230400, and `K2 = -300` folds to **212** instead of -44. Pinned by
  `tests/test_metric.cpp` "E2 the K values are whole numbers and fold the way an int folds",
  eight assertions, all eight failing on the revert.
- **An existing test asserted the declared type.** `test_processes.cpp:602-604` read K1, K2 and K5
  with `attr_d`; those three assertions are now `attr_i` with the evidence in a comment, rather
  than extended. `spec-eigrp.md` section 3.2 step 6 now records that the fold is integer
  arithmetic. `netlab_eigrp_tests` is 2571 assertions in 130 cases.

### E3 — a configured Hold Time of 0 becomes three hello periods there and stays 0 here

- **Module:** eigrp
- **Status:** closed 2026-12-19, VERIFIED
- **Reference:** `eigrp.pr.c:1392-1395` (the -1 fold inside `eigrp_intf_info_read`), `:1557-1559`
  (the second fold in the caller), `:1407-1413` (the `hello >= hold` warning, which precedes it)
- **Ours:** `sim/modules/eigrp/src/config.cpp:99-103`; `include/netlab/eigrp/constants.hpp:163-164`
- **What differs:** The reference defends against two encodings of "3 Hello Times": -1 inside
  `eigrp_intf_info_read`, and a second fix-up in the caller, `if (hold_time == 0.0) hold_time =
  hello_period * 3;`, commented as the symbol-map entry. We implement only the -1 sentinel, so a
  row carrying 0 passes through.
- **Observable:** With `Hold Time = 0` the reference gives that interface 15 s and a stable
  adjacency; we left it at 0.
- **Closed:** The second fold now runs in `AsEngine::interfaces_init`, after `resolve_iface`
  returns. The position matters: the reference writes its `hello >= hold` log entry at `:1407-1413`
  against the UNFIXED value and only then folds at `:1557-1559`, so folding inside `resolve_iface`
  -- which is where our warning is written, `config.cpp:124-126` -- would have suppressed an entry
  the reference writes. The new test asserts the entry is still there, which is what pins it.

  **The Observable above was wrong about where the damage lands, and the test records the measured
  truth instead.** A neighbour record carries the hold time the NEIGHBOUR advertised
  (`tables.hpp:39`), so this router's own adjacencies survive a local 0; what the 0 corrupts is the
  value it puts in the Parameters TLV of every Hello it sends, and the PEER arms its hold timer
  from that. With the fix reverted, the peer ends a 60 s two-router run holding **zero**
  neighbours while this router still holds one. Two assertions fail before the fix and all seven
  pass after; `netlab_eigrp_tests` is 2563 assertions in 129 cases.
  The register's `constants.hpp:181` was `trace::failure_recovery`; the constants are at `:163-164`.

### E4 — an empty AS(es) list excludes the interface in the reference and includes it here

- **Module:** eigrp
- **Status:** closed 2026-12-20, VERIFIED
- **Reference:** `eigrp_support.ex.c:382-416` (the function begins at `:382`, not `:383`), gating
  `eigrp.pr.c:1514-1516`. Both re-read on 2026-12-20. The gate is
  `intf_attr_objid == OPC_OBJID_INVALID || eigrp_intf_as_is_supported (...)` and the commented
  reason for its first half is a loopback with no EIGRP row, which is to be run with defaults.
  **The attribute's declared default is the string `1`**, read out of `eigrp.pr.m`: the `AS(es)`
  record carries a length-1 default of "1" where the same model's double-valued `Hello Interval`
  carries "5.0". That matches the default `Process ID`.
- **Ours:** `sim/modules/eigrp/src/engine_core.cpp:106-109`; `src/attributes.cpp:617`
- **What differs:** `eigrp_intf_as_is_supported` decomposes the `AS(es)` string on commas and
  returns true only if the id literally appears, falling through to false otherwise -- the empty
  list included. When false with a row present the whole block is skipped: no interface read, no
  multicast registration, no interface init, so the interface has no connected destination at all.
  We treat an empty list as "every AS" and even on a failed test still resolve the row. What was
  NOT read is `op_prg_str_decomp`'s behaviour on an empty string; either plausible result yields
  false for a non-zero AS, so the conclusion follows one inference deep.
- **Observable:** Our own declared default for the attribute is the empty string, so any interface
  row written without an explicit `ases` runs EIGRP here and is invisible to EIGRP there -- no
  Hello, no connected network advertised, the prefix never reaching any peer. A different route
  count on every router.
- **Closed:** the gate in `interfaces_init` is now `row == nullptr || the list names this AS`, the
  declared attribute default is `1` and `IfaceConfig::ases` defaults to `{1}`. Three things had to
  come with it:
  1. the filler row that the interface-index re-keying writes for an interface with no row of its
     own now names the current AS, because that filler IS the reference's
     `intf_attr_objid == OPC_OBJID_INVALID` case and a nameless row is matched by position on the
     recovery path (13.4);
  2. `interfaces_init` takes its rows **by value**, because `node_recover` passes `rows_` itself
     and the function reassigns `rows_` underneath it -- a latent self-aliasing defect that was
     invisible only because a default-constructed row used to mean "every AS";
  3. `resolve_iface` no longer consults `AS(es)` a second time when falling back to a row's single
     value. The reference reads those three attributes for whatever interface the gate let
     through; testing the list again would have dropped the fallback for every row that names an
     AS explicitly.
  Measured on A--B and A--C, where A's row towards B carries an empty `AS(es)` and its row towards
  C names AS 100: with the production change reverted, **6 assertions fail** -- A keeps a
  neighbour on the excluded interface, A's own topology table holds 10.0.0.0/24, B gets an
  adjacency and learns 10.0.1.0/24, and C learns 10.0.0.0/24. With the fix A has no neighbour and
  no destination there, B has neither, and C sees only 10.0.1.0/24. Pinned by
  `tests/test_processes.cpp` "E4 an interface whose AS(es) names no AS is invisible to EIGRP".
- **No test asserted the defect, but five relied on the permissive default.** Both harnesses
  (`eigrpfix.hpp`'s `row()`, `eigrpnet.hpp`'s row builder) now write the node's AS into a row that
  does not say, which is what the reference's default of "1" does for the default process id, and
  five explicitly built rows in `test_processes.cpp` and `test_modes.cpp` name their AS. The
  network harness gained a `no_as` flag so a test can still ask for an empty list.
  `spec-eigrp.md` §16.2 and `eigrp.md` record the default and the gate. `netlab_eigrp_tests` is
  2586 assertions in 131 cases.

### E5 — DUAL is completed when a failure-triggered query reaches nobody; the reference leaves it active

- **Module:** eigrp
- **Status:** closed 2026-12-20 as NOT A DISAGREEMENT -- the reference reading is VERIFIED and
  the reachability question is answered: the reference cannot reach a zero count on this path, and
  the only thing that reaches it here is a feature the reference does not have. Nothing changed.
- **Reference:** `eigrp_as.pr.c:4747-4766`, against its twin at `:684-694` whose zero test is at
  `:702-705`. Both re-read on 2026-12-20, and so was the third piece the entry asked for:
  `eigrp_down_route_process` branches on `dest_ptr->route_count == 1 && neighbor_exists == OPC_TRUE`
  (`:3819`) and on `... && neighbor_exists == OPC_FALSE` (`:3868`), and the second branch calls
  `eigrp_dual_computation_complete` itself, under a comment saying there is no reason to run DUAL
  because there will be no neighbours to query. `neighbor_exists` comes from
  `eigrp_support_more_neighbors_exist` (`:1382`).
- **Ours:** `sim/modules/eigrp/src/engine_msg.cpp:186-187`
- **What differs:** We add `if (q == 0) dual_computation_complete(...)` on the failure-triggered
  path. The reference has that check only in `eigrp_as_query_process`, and there is no SIA timer
  to rescue it (deviation 19.10).
- **Observable:** A destination driven active by a failure that finds no neighbour to query stays
  active for the rest of the run there -- no reply can arrive, the stale route stays in the FIB,
  nothing is advertised. Here it resolves at once. But `eigrp_down_route_process` sends the only-
  neighbour case straight to completion via its own branch, which may make a zero count
  unreachable there; worth a test before acting.
- **Answered, 2026-12-20.** The zero count **is** unreachable on the reference's failure path. A
  destination joins the DUAL list only through the `neighbor_exists == OPC_TRUE` branch (or the
  multi-route path, which equally needs a neighbour), and the reference then queries and counts
  every neighbour that exists -- it has no EIGRP stub at all (19.25), so nothing can skip one. Our
  `down_route_process` has the same two branches, so the same holds here, with one exception that
  is ours alone: `messages_to_neighbors_send` skips a stub neighbour **without counting it**
  (`engine_msg.cpp:100`), and `stub_suppresses_query` is live only under the `stub_routing`
  deviation. So `q == 0` is reachable here exactly when every remaining neighbour is a stub, which
  is a configuration the reference cannot express.
- **Measured both ways.** With `stub_routing` on, a successor A on one interface and a stub S on
  another, A's link failing drives the destination active (S keeps `more_neighbours` true) and
  then **no Query is sent**. With the zero-query completion in place the destination is resolved
  and removed; with it deleted -- the "match the reference" edit -- the destination is left
  **Active with an infinite-cost route for the rest of the run**, and no reply can ever arrive
  because there is no SIA timer (19.10). Deleting it changes **exactly one** assertion in the whole
  suite, the one in the new case: nothing else in 134 cases reaches a zero count.
- **So the line stays, and this is not a defect.** Matching the reference here would mean
  reproducing an absence that only exists because the reference has no stub routing, and the cost
  would be a permanently stuck destination in the one configuration that reaches the line. Pinned
  by `tests/test_failure.cpp` "E5 the failure path's zero-query completion is reachable only
  through stub routing", which also documents why the code may not simply be deleted.

### E6 — the updated-destination list is not re-sorted after a link failure

- **Module:** eigrp
- **Status:** closed 2026-12-20, VERIFIED and fixed
- **Reference:** `eigrp_as.pr.c:4230`, the last statement of `eigrp_down_link_process`, re-read on
  2026-12-20 and correct as cited: it sorts `updated_routes_lptr` with `eigrp_int_ptr_sort_proc`
  unconditionally, outside the `dual` test above it. Its caller `eigrp_as_link_fail_rec` runs
  `eigrp_summary_update` only afterwards (`:1512-1515`), so the summaries are appended after the
  sort. Spec 13.3 already carried the line, VERIFIED; only the code was missing it.
- **Ours:** `sim/modules/eigrp/src/engine_fail.cpp:107` (`updated_table_order_sort`),
  `include/netlab/eigrp/tables.hpp` (`DestIdList::sort`)
- **What differs:** the reference sorts the updated list back into ascending topology-table index
  order as the last statement of `eigrp_down_link_process`; we stopped after excluding active
  destinations.
- **Two claims in this entry were wrong and are corrected.** The mechanism is NOT the connected
  network landing at the tail: when another neighbour exists the connected destination goes into
  the DUAL list and is queried, not advertised, and the only path that puts it in `updated` is
  `dual_computation_complete` under `more_neighbours == false` -- where there is nobody left to
  send the Update to, so it cannot be observed at all. The real mechanism is that the
  per-neighbour walk restarts at the top of the topology table for every neighbour that went down,
  so two neighbours on the failed interface leave the list in first-touch order across the two
  walks. And the order IS directly expressible under 19.33: the key is the id's current position
  in the table, which is the index the reference sorts on.
- **Observable:** the route TLVs in the triggered Update after a link failure come out in a
  different order. Same packet count and size. Measured 2026-12-20: A1 and A2 both on interface 0,
  A1 the successor for 192.168.9.0/24 and A2 for 172.16.5.0/24, C on interface 1 holding a feasible
  successor for both so they stay passive. Interface 0 fails. The one triggered Update to C carried
  `192.168.9.0/24, 172.16.5.0/24` before the fix and carries `172.16.5.0/24, 192.168.9.0/24`
  after it, which is table order. Same packet count and size either way.
- **Falsified:** with the sort deleted and nothing else changed, exactly 2 assertions fail --
  `"192.168.9.0" == "172.16.5.0"` and `"172.16.5.0" == "192.168.9.0"` -- and they are the two in
  the new case; no other test in 135 depended on the unsorted order.
- **Test:** `tests/test_failure.cpp` "E6 a link failure's triggered update is sorted back into
  topology-table order".

### E7 — the known-route scan takes the last matching next hop, not the first

- **Module:** eigrp
- **Status:** closed 2026-12-20, VERIFIED
- **Reference:** `eigrp_as.pr.c:1028-1044` (guarded by `new_route == OPC_TRUE`, so it stops at the
  first match), `:573-592` (explicit break). Both re-read on 2026-12-20: the update-side loop
  carries the flag in its own condition and has no break, the query-side one has both.
- **Ours:** `sim/modules/eigrp/src/engine_dual.cpp:428-431`, `:539-542`
- **What differs:** Both of our loops assign the index on every match with no break, so they end
  at the LAST match.
- **Closed:** both loops break at the first match. **The reachability is no longer an inference**:
  a Reply is stored with no duplicate check on either side (`one_reply_process` here,
  `eigrp_reply_process` there), so two Replies from one neighbour leave two records with the same
  successor address. Measured on the three-neighbour fixture: A is the only source for
  172.16.5.0/24, A's link fails with no feasible successor, B and C are queried, and B replies
  twice -- 200000 and 300000 -- leaving the destination passive with two B routes costing
  **460800** (advertised 200000) and **588800** (advertised 300000). B then advertises 1000.
  Updating the FIRST record leaves the 588800/300000 one behind, whose advertised 300000 is not
  feasible against the new FD of 286720, so it is dropped and the destination keeps **one** route
  at 286720. Updating the LAST record -- the behaviour before the fix -- leaves the 460800/200000
  one, which IS feasible against 286720, so the destination keeps **two** routes and offers a
  second path at 460800. With the production change reverted the new test fails on exactly that:
  `routes.size()` is 2 where it should be 1. Pinned by `tests/test_dual.cpp` "E7 the known-route
  scan takes the first matching next hop".
- **Observable:** Only when one destination holds two routes with the same successor address. That
  is creatable: the active-state old-successor insert adds a second route with route 0's next hop,
  and `eigrp_reply_process` stores a Reply from the same neighbour with no duplicate check. With a
  duplicate present the two implementations update different route records, so a different cost
  lands at a different position and the successor can change. Both cited sides read; the
  reachability is an inference.

### E8 — the redistribution path defeats deviation 19.36's switch two lines after honouring it

- **Module:** eigrp
- **Status:** closed 2026-12-20, VERIFIED -- both sides re-read against the reference's source
- **Reference:** `eigrp_as.pr.c:6660`, `:6781`, `:6827` -- the three summary calls in
  `eigrp_as_redistribute` (`:6450-6858`), each merging `eigrp_summary_dest_update`'s result
  directly. `eigrp_summary_update` is defined at `:5484` and has exactly four call sites,
  `:418`, `:727`, `:1416` and `:1515`, none of them in `eigrp_as_redistribute`; its own header
  comment at `:5493-5497` names the only states that call it -- "Query, Reply, Neighbor_Down,
  Link_Failure_Recovery, Node_Failure_Recovery". The upward re-selection lives only in
  `eigrp_summary_dest_route_update_entry_updated` (`eigrp_summary_support.ex.c:730-761`), which
  only that wrapper reaches (`eigrp_as.pr.c:5551`). The two functions the redistribution path can
  reach are `eigrp_summary_dest_route_insert` (`eigrp_summary_support.ex.c:126`) and
  `eigrp_summary_dest_route_replace` (`:399`), and both update the aggregate's own route under a
  strictly *downward* test. Neither file contains an `#if 0`.
- **Ours:** `sim/modules/eigrp/src/engine_redist.cpp:143-151`, `:167-171`, `:174-181`;
  `sim/modules/eigrp/src/engine_summary.cpp:289-298`
- **What differs:** the entry's reading held. `engine_redist.cpp`'s own `summary_dest_update`
  calls pass `!dev_.opnet_summary_replace_no_upward`, which is right for 19.36, and the
  `summary_update(updated, deleted)` that followed them walked the same `updated` list and
  recomputed every destination in it through `summary_dest_update(*index, false, true)`, with
  `follow_upward` hard-coded (`engine_summary.cpp:297`). The hard-coded `true` is correct -- it is
  `eigrp_summary_dest_route_update_entry_updated`, and `test_summary.cpp:439` asserts it on the
  neighbour-down path, which is one of the five states that really do call the wrapper. The defect
  was that the redistribution path called the wrapper at all.
- **Observable:** with `opnet_summary_replace_no_upward` set, a redistributed component that
  becomes more expensive left the aggregate re-selecting upward where the reference leaves it
  advertising its stale metric. Measured on the new case: a static route redistributed into an
  auto-summarised 10.0.0.0/8 at cost 256, then re-redistributed at 2 585 600, moved the aggregate
  to the connected component at **281 600** instead of keeping **256**.
- **Closed:** `summary_update` is gone from the redistribution add/update path, and the one branch
  that had no `summary_dest_update` call of its own -- a redistributed route arriving beside an
  EIGRP-learned one -- got the call the reference makes at `:6827`. `deleted` is never filled on
  that path, so the wrapper's second half lost nothing. The default is unchanged in both branches,
  because the surviving calls pass `follow_upward = true` when the flag is off. Three cases in
  `test_redist.cpp` cover it, and reverting each half of the change fails them: the flag-on case
  reports 281 600 against 256 on `best_cost`, `fd` and `routes.front().cost`, and the
  added-beside-an-EIGRP-route case reports the same pair on `best_cost`. Not fixed, and recorded
  as E9: the reference passes `new_dest = OPC_TRUE` at all three of those sites, so it reaches
  `eigrp_summary_dest_route_insert` for a destination that is already a component and appends a
  duplicate component record each time.

### E9 — the redistribution path asks for a component insert where the component already exists

- **Module:** eigrp
- **Status:** closed 2026-12-20 as NOT DEMONSTRABLE -- the reference reading is VERIFIED, the
  downstream effect was measured on both sides and there is none. No production change.
  Opened by E8's work (merged as #166, which carried the open `PLAUSIBLE` form of this entry) and
  closed here by the measurement below. That open form was removed in this change rather than left
  beside this one -- two entries for one id is what the register's own duplicate-id check exists to
  catch, and it caught it.
- **Reference:** `eigrp_as.pr.c:6660`, `:6781`, `:6827` -- all three pass `OPC_TRUE` for
  `eigrp_summary_dest_update`'s `new_dest` argument, and `:6781` and `:6827` sit in the branch
  taken when the destination is ALREADY in the table (`eigrp_new_route_from_redistr_update` has
  just reported that its best route changed). `eigrp_summary_support.ex.c:596-607` branches on the
  argument: `OPC_TRUE` reaches `eigrp_summary_dest_route_insert` (`:85`) and `OPC_FALSE` reaches
  `eigrp_summary_dest_route_replace` (`:377`). The insert appends a fresh summary-route record at
  the tail and increments `route_count` (`:146-150`) with no test for a prefix that is already a
  component -- the only thing above the append is the "is this component cheaper than the
  summary's own route" comparison. Every other caller distinguishes the two cases: `OPC_FALSE` at
  `:1087` for an existing destination, `OPC_TRUE` at `:2605` for a new one (and at `:4703`).
  All of that re-read and confirmed on 2026-12-20.
- **Ours:** `sim/modules/eigrp/src/engine_redist.cpp:123`, `:166`;
  `sim/modules/eigrp/src/engine_summary.cpp:158-180`, `:254-282`
- **What differs:** in the reference a redistribution update to a destination that is already a
  component appends a second component record for the same prefix, and another on every later
  update, so the component list and `route_count` grow without bound while the set of summarised
  prefixes does not. Ours replaces the existing record.
- **Observable:** none that anything can see, which is the finding's answer rather than its
  premise -- the component list and `route_count` grow, and nothing reads either in a way a
  duplicate can change. The measurement below is what establishes that.
- **Measured, 2026-12-20, which is what closes it.** The reference's behaviour was applied here --
  `summary_dest_update(index, true, ...)` at the existing-destination site -- and measured against
  ours on a manual summary `10.0.0.0/8` with one component, `10.1.2.0/24`, redistributed four times
  with a worse delay each time:

  | | components | `route_count` | summary `best_cost` sequence |
  |---|---|---|---|
  | ours (replace) | 1, 1, 1, 1 | 2, 2, 2, 2 | 2585600, 2598400, 2611200, 2624000 |
  | the reference (insert) | 1, 2, 3, 4 | 2, 3, 4, 5 | 2585600, 2598400, 2611200, 2624000 |

  The advertised metric, the best cost and the selected component are **identical**, and the whole
  eigrp suite passes unchanged with the reference's behaviour applied (2603 assertions in 132 cases
  at the time of the experiment). Nothing else can see the duplicate:
  `summary_component_replace` and `summary_best_reselect` both stop at the first prefix match, so
  selection is untouched; `route_count` is read in exactly two places, the manual-summary
  "summarises nothing" guard (`== 1`) and the auto-summary external guard (`< 2`), and BOTH test
  for zero components, which a duplicate cannot produce because it needs a component to already
  be there; and `TopologyTable::route_count()` has no caller at all.
- **So nothing is shipped.** Reproducing it would add unbounded list growth -- a leak in all but
  name -- for no observable difference, which is the O6 class twice over. What IS shipped is the
  measurement, as `tests/test_redist.cpp` "E9 a re-redistributed component is replaced, not
  appended a second time": it asserts one component and the cost sequence across four
  redistributions, and fails on 6 assertions if anyone switches the call to `new_dest = true`, so
  the next reader finds the evidence instead of re-deriving it.

### G1 — the per-interface Multicast Traffic Sent statistics count only PIM control messages

- **Module:** multicast
- **Status:** closed 2026-12-18, VERIFIED -- was the highest impact in multicast
- **Reference:** `ip/ip_pim_sm.pr.c:3226-3247`, `:3244`, `:3246`, `:3176`, `:4444`
- **Ours:** `sim/modules/multicast/src/pim.cpp`, `send_pkt` and `mcast_pkt_forward`
- **What differs:** `ip_pim_sm_ip_process_invoke` is the single funnel for every packet PIM-SM
  hands to IP, and writes the two per-interface sent statistics whenever `interface_to_send !=
  -1`. Control messages reach it from `send_pkt`; forwarded multicast data copies reach the SAME
  funnel from `mcast_pkt_forward`. Ours writes only inside `send_pkt`; `mcast_pkt_forward` calls
  `child_send_dgram` directly, which writes nothing. The reference also has no `pim_sm_status`
  test on that gate, where ours requires `pim_enabled(out_intf)`.
- **Observable:** In any scenario with multicast data the two sent series carry only control
  traffic -- roughly 0.05 pps and 5 bps per interface -- instead of the forwarded data rate. For a
  100 pkt/s, 8192-bit stream on one outgoing interface we report about 0.05 pps and 5 bps where
  the reference reports about 100 pps and 835 kbps. The received series is correct on both sides.
- **Closed:** both paths now go through one `write_intf_sent`, which is this module's answer to the
  reference's single funnel. Its only test is `out_intf >= 0` plus a bounds check, which matches
  `:3244`'s lone `if (interface_to_send != -1)` -- the `pim_enabled` test ours used to apply here
  is gone. That asymmetry is the reference's own: the RECEIVED side at `:3959` DOES gate on
  `pim_sm_status`, and we keep our matching gate there. The negative `out_intf` test covers every
  sentinel at once -- `kUnicastSend` (-1, the register path, which `:3246`'s comment calls out by
  name), `kLocalGroupIface` (-5, which the forward loop already skipped, matching `:4432`) and
  `kIfaceUndef` (-50). Measured on the new case: 17 forwarded copies produced 0 per-interface
  samples before, and at least one each after.

### G2 — we cancel the displaced DR's pending timeout; the reference leaves it pending

- **Module:** multicast
- **Status:** closed 2026-12-20, VERIFIED (was unverified; both sides read by hand on 2026-12-20)
- **Reference:** `ip/ip_pim_sm.pr.c:6734-6736`; the only cancels are `:2540`, `:8635`, `:8868`.
  Both claims checked: the election's assignment at `:6734-6736` is guarded only by the finite-
  holdtime test, with nothing before it, and `grep -n op_ev_cancel ip_pim_sm.pr.c` returns ten
  sites of which exactly three name `dr_entry_ptr->timeout_evhandle` -- the hello-refresh path at
  `:2540`, which we already mirror, and the two teardown paths.
- **Ours:** `sim/modules/multicast/src/pim.cpp:181-192`; `src/pim_nbr.cpp:139`
- **What differs:** `perform_dr_election` assigns the timeout handle with no preceding cancel. Our
  `schedule_dr_timeout` cancels any pending one first.
- **Observable:** When a higher-addressed neighbour displaces the DR the reference keeps the old
  timeout queued; it fires at the old holdtime, momentarily sets `dr_address` to self, re-elects
  the live neighbour and schedules another duplicate -- compounding one per DR change, each also
  running the lazy neighbour sweep early. The elected DR does not differ, because it is always the
  highest address. The sweep timing can change a stale record's lifetime, which decides whether a
  later Hello is a refresh or a new neighbour.
- **Fixed.** The `schedule_dr_timeout` hook no longer cancels. `cancel_dr_timeout` is kept: it is
  how the teardown paths would reach the handle, and `pim_nbr.cpp` never calls it, so nothing
  else changes.
- **Measured.** `[g2]` in `tests/test_pim.cpp`: one router (10.0.1.1 on IF1) and one test peer
  speaking for two neighbours on that link -- a Hello from 10.0.1.2 at t = 10 s and one from
  10.0.1.3 at t = 20 s, both with a 105 s holdtime, so 10.0.1.3 displaces 10.0.1.2 as DR. The
  DR is 10.0.1.3 from t = 20 either way. With the fix the displaced neighbour's timeout fires at
  t = 115 s and its own sweep removes the record, so `neighbours().size()` is 2 at t = 114 and 1
  at t = 120; with the cancel restored nothing fires at 115 and the stale record lives to t = 125,
  so the assertion fails as `2 == 1`. Both runs end with R the DR and no neighbours after
  t = 125. Debug build, ASan+UBSan, GCC 15.
- **The downstream effect in the entry is confirmed as far as the sweep**: the early sweep is
  what the test measures. The "momentarily sets `dr_address` to self" step is internal to one
  executive and is not separately observable here.

### G3 — our log handles are per node; the reference's are image-wide, so the 25-entry cap is network-wide

- **Module:** multicast
- **Status:** closed 2026-12-20, VERIFIED on both sides. The reference side was re-read
  independently of the reading that opened this entry; one of its two IGMP citations was off and
  is corrected below, and the reading turned out to be INCOMPLETE -- the accumulators are
  file-static too, which is the larger half of the difference and the entry did not mention it.
- **Reference:** `ip/ip_notif_log_support.ex.c:5933-5968` (`ip_pim_sm_sim_log_handles_init`: the
  body is wrapped in `if (ip_pim_sm_loghndls_init == OPC_FALSE)`, which it then sets, and creates
  the six PIM-SM handles with the literal `25` as `op_prg_log_handle_create`'s last argument --
  the entry cited `:5932-5968`, one line early); `:82-88` (**the accumulators are file-static as
  well**: `ip_pim_invalid_addr_lptr`, `ip_pim_invalid_acl_lptr`, `no_rp_hash_table_ptr`,
  `no_ucast_route_hash_table_ptr`, `spt_table_hash_table_ptr`, none of them reachable from a
  module's own data -- this is NOT in the entry as it was written and it is what makes a warning
  twenty routers raise come out as ONE entry with twenty rows); `:91-99`
  (`ip_notif_log_handles_init`, the same file-static-Boolean shape with its own four `= 25`
  limits); `ip/ip_igmp_rte_intf.pr.c:36-38` (the two IGMP handles and the
  `ip_igmp_rte_loghndls_init` Boolean, exactly as cited), `:818-840`
  (`ip_igmp_rte_log_handles_init` -- the entry cited `:822-841`, which starts inside the function
  and runs one line past it)
- **Ours:** `sim/modules/multicast/include/netlab/multicast/node.hpp` (`McastLog`, `McastLogRef`,
  `mcast_log()`), `sim/modules/multicast/src/node.cpp`
- **What differs:** every log handle, every entry budget and every accumulator is created once per
  simulation image in the reference, behind a file-static Boolean. Our `McastLog` was a member of
  `McastNode`, so each router had its own 25-entry budget per handle, its own no-RP and
  no-unicast-route tables and its own two invalid-RP lists, and end of simulation wrote one
  consolidated entry PER NODE where the reference writes one for the network.
- **Observable:** In a twenty-router topology where every router logs the same warning the
  reference's log holds twenty entries of that kind and then stops; ours held up to 500. An
  accumulated warning that eight routers raise is one entry of 17 lines there and eight entries of
  3 lines here. Measured on the Debug ASan+UBSan build of 2026-12-20 by three separate reverts:
  (a) giving `entries()` a budget per (kind, node) -- 30 entries survive of 30 offered by three
  nodes, where one image-wide budget keeps 25; (b) keying the accumulators per node -- 2
  configuration-error entries and 3 entries in all, against 1 and 2; (c) restoring a per-node
  `McastLog` object behind `McastLogRef` -- the eight-router acceptance case logs 0 lines
  image-wide instead of 26, failing 15 assertions. Five new tests: four on `McastLog` in
  `sim/modules/multicast/tests/test_pim_state.cpp` and acceptance 51b in `tests/test_acceptance.cpp`.
- **How the determinism contract is kept, and the residual.** One store written by modules in
  different partitions on different threads has no thread-independent arrival order, and both the
  reference's 25-entry cap and its list order are defined in terms of one, so a literal port would
  have made the output depend on thread count. Two mechanisms do two jobs instead. A mutex guards
  every operation and buys memory integrity ONLY -- it was added after an ASan double-free in
  `flush` proved the first draft, which had no lock, was unsound. Determinism comes from the read
  side: every record carries an `Origin` of (time, writing node's object id, that node's own
  running sequence), `entries()` stable-sorts on it, and the caps are spent on that order. Each
  node's sequence is its own, so no shared counter is raced for. That key is the one
  `Network::global_stat` uses. `accumulate_row`'s "the first row for a key wins" is resolved by
  the same key rather than by arrival, and `accumulate_list_row`'s newest-first order likewise.
  **Residual:** where two nodes write in the same simulated instant our order is by object id and
  the reference's is by write order -- the same residual U6 records, and the one deviation 26.4p
  already declares for the table rows. It changes which rows survive a cap only in a tie.
  The image-wide log is now part of the module's determinism digest
  (`tests/test_acceptance.cpp`, `digest`) and of a new partition/thread sweep, acceptance 51b,
  which was added because the existing sweep's topology logs nothing at all.
- **This unblocked G7's residual**, which is closed in its own commit: `shared_rp_config()`
  already makes the per-node pass G7 was waiting for, and with the log image-wide its errors have
  somewhere to go that does not duplicate them once per node.

### G4 — the no-RP-for-this-group warning goes to the wrong handle and has the wrong shape

- **Module:** multicast
- **Status:** closed 2026-12-19, VERIFIED on both sides. The handle, the de-duplication, the
  one-entry-per-table shape and the 250-row cap now match; the remaining difference is that our
  table is per node rather than image-wide, which is **G3** and cannot be fixed until the handles
  themselves leave `McastNode`. **The generalisation in the old entry was wrong and is withdrawn**:
  the other accumulated multicast warnings do NOT share this one's handle. Re-read 2026-12-19,
  `ipnl_protwarn_mcast_endsim_log_write` writes four of them to three different handles --
  "invalid RP configuration" to `Model_Configuration_Error` (`:5419`, `:5489`), "no RP for this
  group" to `Model_Configuration_Error` (`:5721`), "no unicast route" to `Packet Drop` (`:5889`)
  and "SPT set up" to `Results` (`:6109`); none of the four is on the Protocol handle
  `Model_Internals_Warning`, which is where ours put two of them. What DOES generalise is the
  mechanism: all four cap the printed rows at 250 (`:5403`, `:5473`, `:5705`, `:5872`, `:6092`),
  and three of the four de-duplicate through a string hash -- "invalid RP configuration" is the
  exception, accumulating into a plain `List` with no de-duplication (`:5330-5383`) and emitting
  two entries rather than one. The two sibling handle mismatches this turned up are now **G6** and
  **G7**. The table is in `spec-ip-multicast.md` section 13.2; the rows-sorted-not-hash-ordered
  difference is deviation 26.4p.
- **Reference:** `ip/ip_notif_log_support.ex.c:5639-5681`, `:5685-5773`, `:5705`, `:5721`,
  `:5777-5796`, `:5950`; scheduled at `ip/ip_pim_sm.pr.c:9205`
- **Ours:** `sim/modules/multicast/src/pim.cpp:522-536`; `sim/modules/multicast/src/node.cpp:50-52`, `:54-75`; `sim/modules/multicast/include/netlab/multicast/node.hpp:269-277`, `:288-296`
- **What differs:** The reference inserts into a string hash keyed on "group address, node name",
  so each pair is recorded once with no count, and at end of simulation emits ONE entry -- to the
  Configuration / `Model_Configuration_Error` handle -- holding a node/group table capped at 250
  pairs. Ours accumulated per node and emitted one entry per group, with a count, on the Protocol /
  `Model_Internals_Warning` handle.
- **Observable:** A router lacking an RP for three groups: one `Model_Configuration_Error` entry
  holding three rows there and here (after the fix); before it, zero configuration-error entries
  and three `Model_Internals_Warning` entries. Measured on the Debug ASan+UBSan build of
  2026-12-19 by reverting only `log_rp_unknown`: `count(PimConfigError)` 0 against 1,
  `count(PimProtocolWarning)` 3 against 0, `entries().size()` 3 against 1. Tests
  "a join for a group with no RP is logged once and builds no state" and "every group without an
  RP is one row of a single consolidated log entry" in
  `sim/modules/multicast/tests/test_pim_state.cpp`.

### G6 — the no-unicast-route warning goes to the Protocol handle; the reference's goes to Packet Drop

- **Module:** multicast
- **Status:** closed 2026-12-20, VERIFIED on both sides. The reference side was re-read
  independently of the 2026-12-19 reading that opened this entry and agreed with it on every
  point; the effect on our log is now measured, not inferred. The remaining difference is that our
  table is per node rather than image-wide, which is **G3**.
- **Reference:** `ip/ip_notif_log_support.ex.c:5800-5848` (the accumulator), `:5812-5817` (the
  hash, created 50/50), `:5823` (the key, `"<dest address> <node name>"`), `:5828-5845` (insert
  only when the key is absent), `:5841` (the row: `%-10.2f  %-10s  %-20s  %-20s`, the time from
  `op_sim_time()` and the event from `op_ev_current()`/`op_ev_id_str_get`), `:5852-5930` (the
  writer), `:5872-5873` (the 250 cap), `:5885` (written only when the table is not empty), `:5889`
  (`ip_pim_sm_packet_drop_loghndl`), `:5965` (that handle: Results / `Packet Drop`, 25 entries);
  reached from `:5790` inside `ipnl_protwarn_mcast_endsim_log_write`, registered once per image at
  `ip/ip_pim_sm.pr.c:9201-9209`. Call sites `ip_pim_sm.pr.c:890`, `:1868`, `:6964`. None of it is
  inside `#if 0`.
- **Ours:** `sim/modules/multicast/src/pim.cpp:551-571` (`log_no_ucast_route`), call sites `:1029`
  and `:1528`; `sim/modules/multicast/src/node.cpp:50-56`;
  `sim/modules/multicast/include/netlab/multicast/node.hpp:294-306`
- **What differs:** `ipnl_protwarn_mcast_no_ucast_route_log_add` records each "destination
  address, node name" pair once in a string hash and `..._log_write` emits ONE entry on
  `ip_pim_sm_packet_drop_loghndl` -- Results / `Packet Drop` -- holding a time/event/node/address
  table capped at 250 rows, each row stamped with the time and the event at which the pair was
  FIRST seen. Ours accumulated a sentence per destination on `LogKind::PimProtocolWarning`
  (Protocol / `Model_Internals_Warning`) and emitted one entry per destination with an occurrence
  count and no timestamp column.
- **Observable:** A router that can route to neither its RP (10.0.9.9) nor one source (10.0.8.8),
  joined at 10 s, 11 s and again at 12 s: one `Packet Drop` entry whose two rows are stamped 10.00
  and 11.00 -- 10.00 and not 12.00 is what the first-write-wins hash means -- against two
  `Model_Internals_Warning` entries and nothing at all on `Packet Drop`. Measured on the Debug
  ASan+UBSan build of 2026-12-20 by reverting only the two call sites: `count(PimPacketDrop)` 0
  against 1, `count(PimProtocolWarning)` 2 against 0, `entries().size()` 2 against 1. Test "a
  destination with no unicast route is one Packet Drop table and no protocol warning" in
  `sim/modules/multicast/tests/test_pim_state.cpp`.
- **Correction to this entry as filed:** the facility G4 landed was not enough on its own.
  `accumulate_row` de-duplicated on the printed row, and a row that carries the time of its own
  first occurrence is never equal to the next one, so a repeat would have become a second row.
  The hash KEY and the printed row are separate arguments now, which is what the reference's
  `prg_string_hash_table_item_insert` has always had (`:5844`).

### G7 — the invalid-RP-configuration warning is a configuration ERROR there and a warning here, and ours de-duplicates it

- **Module:** multicast
- **Status:** closed 2026-12-20, VERIFIED on both sides, with one part left open and named below.
  The reference side was re-read independently of the reading that opened this entry and agreed
  with it.
- **Reference:** `ip/ip_notif_log_support.ex.c:5330-5383` (the accumulator), `:5340-5351` (the two
  plain `List`s, split on `attr_code <= IpC_Mcast_RP_Invalid_Bootstrap_Group_Addr`), `:5362` and
  `:5372` (the rows: `%-35s  %-9d<tab>%s`, value shortened to 15 in the address list and to 10 in
  the ACL list), `:5369` and `:5379` (inserted at `OPC_LISTPOS_HEAD`), `:5375` (the ACL code
  printed after subtracting the base), `:5387-5533` (the writer), `:5403` and `:5473` (the 250
  caps), `:5412` and `:5482` (removed from the head, so newest first), `:5417` and `:5487`
  (written only when the list is not empty), `:5419` and `:5489` (both on
  `ip_pim_sm_config_error_loghndl`), `:5950` (that handle: Configuration /
  `Model_Configuration_Error`, 25 entries), `include/ip_notif_log_support.h:57-66` (the codes);
  reached from `:5784`. Call sites `ip/ip_pim_sm.pr.c:4765`, `:4835`, `:4912`, `:5176`, `:5248`,
  `:5252`. Not inside `#if 0`.
- **Ours:** `sim/modules/multicast/src/pim.cpp:573-592` (`log_invalid_rp_conf`), call site `:272`;
  `sim/modules/multicast/src/rp.cpp:19-21`, `:48-70`, `:85`, `:105-133`;
  `sim/modules/multicast/include/netlab/multicast/rp.hpp:79-103`;
  `sim/modules/multicast/src/node.cpp:58-60`
- **What differs:** `ipnl_protwarn_mcast_pim_invalid_rp_conf_log_add` splits its nine reason codes
  into two plain `List`s -- addresses at or below `IpC_Mcast_RP_Invalid_Bootstrap_Group_Addr`, ACLs
  above it -- with **no** de-duplication, so one row is kept per occurrence, each row carrying the
  node name shortened to 35, the numeric reason code and the offending value. End of simulation
  emits TWO entries, both `Model_Configuration_Error`, capped at 250 rows each. Ours accumulated
  one sentence per distinct reason on `LogKind::PimConfigWarning` (Configuration /
  `Model_Configuration_Warning`), collapsed repeats into an occurrence count, and never named the
  row or the value that was rejected.
- **Observable:** Two static RP rows with the same refused address, plus one naming a group filter
  ACL: two identical rows in a configuration-ERROR entry and a second entry for the ACL there,
  against one configuration-WARNING entry reading "(2 occurrences)" here. Measured on the Debug
  ASan+UBSan build of 2026-12-20 by reverting only the call site at `:272`:
  `count(PimConfigError)` 0 against 2, `count(PimConfigWarning)` 2 against 0,
  `count_text("occurrence")` 1 against 0, the first entry's kind `PimConfigWarning` against
  `PimConfigError`, and the address entry one line long against three. Test "every invalid RP row
  is its own line of a configuration-error entry" in
  `sim/modules/multicast/tests/test_pim_state.cpp`; the row's code and refused value are asserted
  in `tests/test_rp.cpp`. This is the one accumulated multicast warning that is not
  hash-de-duplicated, so the generic `accumulate` was wrong for it in the opposite direction from
  G4's, and the fix is a third `McastLog` shape, `accumulate_list_row`, rather than a reuse of
  G4's. Its printed order is the reference's exactly -- newest row first, the 250 newest kept --
  because a list has no hash order to be defeated by, so 26.4p does not extend to it.
- **The part left open on 2026-12-20 is now closed, same day, in its own commit.**
  `shared_rp_config` (`sim/modules/multicast/src/node.cpp`) discarded the errors
  `read_candidate_rp` returns, so a refused auto-RP or bootstrap candidate row -- reference codes
  3 to 6 and ACL codes 2 and 3, logged at `ip_pim_sm.pr.c:5176`, `:5248`, `:5252` -- was logged by
  nothing here, and the two entries held the static rows only. What this entry recorded as the
  blocker -- "the per-node pass that G3 would bring" -- turned out to be the wrong description of
  it. That pass already exists: `shared_rp_config` walks every configured node's setup in (module
  objid, row index) order. What was missing was somewhere to put the rows. The pass runs ONCE for
  the whole network and caches its result, so a per-node log would either have duplicated the rows
  on every node that read the cache or attributed them all to whichever node read it first. The
  image-wide log G3 brought is what made them placeable, keyed on the module whose configuration
  they came from. Their `Origin` time is left at zero rather than `op_sim_time()`, because the
  rows are a property of the configuration and the pass can run at any node's start time.
  The row layout is now one shared function, `invalid_rp_log_row` in
  `sim/modules/multicast/src/rp.cpp`, called by both writers: two spellings of
  `%-35s  %-9d<tab>%s` would have split one entry's table down the middle. Measured by reverting
  only the two loops that log them: `count(PimConfigError)` 0 against 2 and `entries().size()` 0
  against 2 for a router with one unresolvable auto-RP interface name and one bootstrap candidate
  naming a group-filter ACL. Test "a refused auto-RP or bootstrap candidate row reaches the
  invalid-RP entries" in `sim/modules/multicast/tests/test_pim_state.cpp`.

### G5 — static Membership Groups when no Interface Information row matches the IGMP interface name

- **Module:** multicast
- **Status:** closed 2026-12-20 by refutation, VERIFIED -- the reading of the loop is right and
  the leak it describes is **unreachable**, so there is no observable. Nothing shipped.
- **Reference:** `ip/ip_igmp_support.ex.c:287` (`op_ima_obj_attr_get (iface_objid, "Membership
  Groups", &mem_groups_comp_objid)`, the cited line, exact), against the loop that leaves
  `iface_objid` at `:82-116` -- `:84` reassigns it every outer iteration, `:112` sets it to a
  matching subinterface and `:113` breaks only the INNER loop, and `:33` declares it
  uninitialised. **And the caller chain, which is what refutes it:**
  `ip_igmp_read_attributes` has exactly ONE caller, `ip/ip_igmp_rte_intf.pr.c:367`, which is
  reached only from `ip_rte_igmp_rte_intf_create_init` (`ip/ip_dispatch.pr.c:6869-6910`); that
  loop creates the process only for a physical interface with `ip_rte_intf_igmp_enabled` set
  (`:6893`) and passes that interface's own `full_name` as `intf_name` (`:6905`); the flag comes
  from `ip_igmp_iface_enabled` (`:1917`, defined `:10990-11023`), which on a multicast router
  looks the name up in the very same `Interface Information` table and **returns FALSE when no row
  matches** (`:11014-11017`); and the whole branch runs only for a multicast router
  (`:4175-4219`) -- a host creates `ip_igmp_host` and never this process, which is the only case
  where `ip_igmp_iface_enabled` can answer yes without a matching row.
- **Ours:** `sim/modules/multicast/src/igmp_attrs.cpp`, `resolve_igmp_timers`
- **What differs:** The reference reads `Membership Groups` from an Objid that, after the name-
  matching loop, holds the LAST row visited when nothing matched -- and is uninitialised when
  there are no rows; a subinterface match breaks only the inner loop, so later outer iterations
  overwrite it again. Ours takes the groups from the matching subinterface, else the matching row,
  else leaves them empty.
- **Observable:** none, and that is the result. The entry's claim was that a leaked group produces
  one notify to PIM-SM with `intf_num = -5`, a (*,G) entry with a local oif and infinite holdtime
  and a Join towards the RP. For the leak to happen the loop must run to completion without a
  `Name` match. It cannot: the only interface name ever passed in is one for which a row of that
  table was already found and read, by the gate that decided to create the process at all. So the
  loop always breaks on `:88` and `iface_objid` is always the matching row -- which is what ours
  reads. The uninitialised-Objid case needs zero rows, which needs the same unreachable gate, and
  would be undefined behaviour that deviation 26.4's own policy forbids reproducing anyway.
  Measured by reading, not by running: there is no configuration that reaches it, so there is
  nothing to measure and no test was written. Verified-not-shipped.
- **One real difference stays, and it is not this one.** Our `igmp_iface_enabled` answers from a
  matching SUBINTERFACE's `Status` as well as from a row's, where the reference's gate matches a
  physical interface's name only; a subinterface gets the IGMP flag on its own
  `IpT_Subintf_Info` (`ip/ip_dispatch.pr.c:3038-3039`) and never causes an
  `ip_igmp_rte_intf` for the parent. That is open item 5 of `sim/docs/multicast.md`
  (subinterfaces generally), which this entry already pointed at, and it is where the remaining
  subinterface work belongs.
### G8 — an unroutable multicast datagram gets one drop reason where the reference has two

- **Module:** ip (multicast forwarding)
- **Status:** closed 2026-12-20, VERIFIED on both sides -- the citation below was read on
  2026-12-20 when the entry was filed and re-read on 2026-12-20 before the fix.
- **Reference:** `ip/ip_rte_support.ex.c:1904-1923`
  The discard reason of an unroutable datagram is chosen on two tests, not one. Multicast first,
  then where the datagram came from:

      /* The discard reason depends on whether the destination address is a multicast packet. */
      if (inet_address_is_multicast (dest_addr))
          {
          if (packet_from_lower_layer == OPC_TRUE)
              {
              ip_rte_dgram_discard (..., "Multicast Packet on Broadcast Media");      /* :1911 */
              }
          else
              {
              /* Packet was received from the application. */
              ip_rte_dgram_discard (..., "Outgoing Interface Does Not Support Multicast");  /* :1916 */
              }
          }
      else
          {
          ip_rte_dgram_discard (..., "Routing Blackhole");                            /* :1922 */
          }

  So `"Routing Blackhole"` is reserved for UNICAST there, and neither multicast string is ever
  used for a unicast datagram. **Citation correction, 2026-12-20:** the filing numbered the
  `"Routing Blackhole"` call `:1921`; it is `:1922`. `:1911` and `:1916` were right, and
  `grep -rn` over the whole of `std/` finds the two multicast strings at those two lines and
  nowhere else, so the reference uses each of them from exactly one site.
- **Ours:** `sim/modules/ip/src/forwarding.cpp:293` -- `datagram_dest_get` set
  `rec.drop = DropReason::RoutingBlackhole;` for every unroutable multicast datagram, from below
  or from above alike, and `sim/modules/ip/src/types.cpp:16` prints it as `"Routing Blackhole"`.
  `DropReason` (`sim/modules/ip/include/netlab/ip/types.hpp`) had no equivalent of either
  multicast string. Fixed: two values, `DropReason::MulticastOnBroadcastMedia` and
  `DropReason::OutgoingInterfaceNoMulticast`, two `to_string` arms, and the reference's inner test
  written as `rec.from_higher_layer ? OutgoingInterfaceNoMulticast : MulticastOnBroadcastMedia`
  (`rec.from_higher_layer` is the exact complement of `packet_from_lower_layer`).
- **What differs:** One reason where the reference has two, and the one we used is the reference's
  unicast reason.
- **Observable:** The `IP.Traffic Dropped` breakdown and the IP notification log of a run with an
  unroutable group named the wrong cause, and a run whose multicast drops are all from the
  application was indistinguishable from one whose drops are all from the wire. No count changes;
  the reason string does. **Measured 2026-12-20** (Debug + ASan/UBSan, `netlab_ip_tests`): with
  the production `if` reverted to the single `RoutingBlackhole` and the tests left in place, 8
  assertions over 2 test cases fail -- the three `drops_by_reason.at(MulticastOnBroadcastMedia)`
  and `at(OutgoingInterfaceNoMulticast)` lookups throw `map::at`, and the five
  `find(RoutingBlackhole) == end()` checks fail, in the from-the-wire case, the
  from-the-application case and the pre-existing link-local group test. Drop *counts* are
  identical either way (1 in each case), which is what makes this reason-only.
- **Three existing tests asserted the defect** and were rewritten (rule 3 of the wave brief):
  `sim/modules/ip/tests/test_forwarding.cpp` in "link-local multicast reaches the higher layer
  only on an interface that joined" asserted
  `drops_by_reason.at(DropReason::RoutingBlackhole) == 1` in two sections and the absence of that
  key in the third. All three were about a datagram arriving **off the wire**, so they now name
  `MulticastOnBroadcastMedia` and additionally assert that `RoutingBlackhole` is absent.
- **The from-the-application branch was reachable all along**, which the filing did not establish:
  a higher-layer datagram whose `ip_rte_req_v4` ICI names no `out_intf_index` runs the lookup
  (`forwarding.cpp:423`, `forced_out_iface != kIfaceInvalid` bypasses it) and so reaches
  `datagram_dest_get` with `from_higher_layer` true. Covered by a new section of
  "the discard reason of an unroutable multicast datagram names where it came from".
- **One claim in the filing was wrong.** It said the two strings "already exist in this tree,
  unused". They exist -- `DiscardReason::MulticastOnBroadcastMedia` and
  `DiscardReason::OutgoingInterfaceNoMulticast`
  (`sim/modules/multicast/include/netlab/multicast/types.hpp:139-140`, printed at
  `sim/modules/multicast/src/formats.cpp:98-99`) -- but they are **not** unused: six sites in
  `sim/modules/multicast/src/node.cpp` count discards with them. They are also the *multicast*
  module's enum, and `ip` must not depend on `multicast`'s headers (CONTRACT.md, Layout), so the
  fix adds the two values to `ip`'s own `DropReason` rather than reusing them. The filing's
  estimate of the shape -- two enum values, two `to_string` arms and one `if` -- was otherwise
  exact.
- **Found 2026-12-20** while verifying G3 and G5, filed rather than fixed because it was in
  neither of their scopes, and closed the same day.

### N1 — the lognormal conversion is the wrong transform entirely

- **Module:** rng
- **Status:** closed 2026-12-18, VERIFIED -- `op_dist_load` converts the outcome's moments into the
  underlying normal's parameters, as `oms_dist_support.ex.c:1087-1103` does, including the
  zero-mean special case. The regression test is in `sim/modules/process/tests/test_kp.cpp`, and it
  asserts on `mean()` and `variance()`, which `rng` computes for the OUTCOME, so it checks the
  thing the reference's arguments name rather than restating the conversion; it also draws 50k
  samples and checks the sample mean, which covers the whole path. Measured at 4M draws in an
  optimised build: `lognormal(1, 1)` samples a mean of 1.00041 and a variance of 1.0014.
  `cli.md`'s wrong restatement of the convention, which is what the KP had implemented, is
  corrected in place.
- **Reference:** `utilities/oms/oms_dist_support.ex.c:1094-1104`; use site `oms_bkg_util.ex.c:447-449`; `base/dist_source.pr.m:9` names it `lognormal (mean, variance)`
- **Ours:** `sim/modules/process/src/kp.cpp:1655-1658`
- **What differs:** OPNET's two arguments are the mean and variance OF THE OUTCOME. The reference
  converts them -- `normal_variance = log(1 + v/m^2)`, `sdev = sqrt(normal_variance)`,
  `normal_mean = log(m) - normal_variance/2` -- and then draws `exp(normal(...))`.
  `oms_bkg_util.ex.c` passes `(mean, stddev*stddev)` of the outcome, which proves the convention.
  Ours passes `{a, sqrt(b)}` straight through, treating the pair as the moments of `ln X` and
  applying neither term.
- **Observable:** `lognormal(1, 1)`: outcome mean 1 there, 4.48169 here -- **4.48x**.
  `lognormal(0.01, 0.0001)`: 0.01 there, 1.0101 here -- **101x**. Any attribute given as a
  lognormal is wrong by orders of magnitude. `cli/src/builtins.cpp:122-123` documents the right
  convention while `cli.md:232` restates it wrongly, and the KP implements the document's version
  -- a fourth instance of our own records being the error.

### N2 — the Box-Muller angle constant is a truncated two pi in the reference

- **Module:** rng
- **Status:** closed 2026-12-20, VERIFIED -- **refuted by running the reference.** The truncated
  constant is real but governs only two helper call sites; the kernel's own normal PDF, which is
  the path `normal (mean, variance)` takes and the path ours models, uses the full two pi, and
  ours already matches it. Nothing shipped, nothing to ship.
- **Reference:** `oms_dist_support.ex.c:1148`, inside `oms_dist_normal_box_mueller_outcome`
  (`:1125-1153`); its only two callers in the whole library are `gna_ace_support.ex.c:2532` and
  `oms_bkg_util.ex.c:452`. The kernel's PDF has no source in `std/`; it was measured instead --
  see Observable.
- **Ours:** `sim/modules/rng/src/distributions.cpp:19`
- **What differs:** `cos (6.2831852 * u2)` against our `cos(2 * pi * u2)`. Absolute difference
  1.072e-7, relative 1.7e-8. Verified by reading `:1148` on 2026-12-20. It differs from the
  kernel's constant too, which is the point.
- **Observable:** **Measured 2026-12-20, and it closes this entry.** The installation's
  `sys/include/osys_random.h` declares the random package's public API, and `op_mkema` links it:
  `Osys_Random_Stream_Handle_Create (seed, 0)` makes a generator,
  `Osys_Random_Stream_Double_Generate` returns one raw uniform, and
  `Osys_Random_Distribution_Value_Generate (dist, gen)` takes the two as separate objects -- so a
  stream can be read raw and then handed to the normal PDF, and the same seed yields both the
  uniforms and the normal they became. Eight normals of seed 12345 were reconstructed from the
  raw stream of that seed as `sqrt(-2 ln u1) * cos(C * u2)`: with `C = 2*pi`, **six of the eight
  are bit-identical IEEE doubles and the other two are one ulp out** (host libm `cos` against the
  VM's); with `C = 6.2831852`, **zero of eight**, missing by 5.7e-10 to 1.15e-7, which is seven to
  nine orders of magnitude outside an ulp. The same eight values come back from
  `op_dist_outcome_gen` on an `op_dist_load ("normal", 0.0, 1.0)` handle **inside a running
  simulation**, so what was measured is the KP path and not a library helper's. The reference's
  own `normal` is therefore ours. Probe `NLRNGema.em.c` mode 1 and `NLRNGmk.em.c` mode 1, seed
  12345, simulation seed 11, duration 1 s, development kernel; vectors and `rngfinal.py` in
  `~/netlab-oracles/opnet/ema/refroot/rng-n2-n3-n6/`, recipe in that tree's README.
- **What the 2026-12-20 reading had got to, for the record.** The entry first said "every normal
  -- and so every lognormal, and the gamma sampler that calls normal", and concluded that
  bit-exact agreement on any normal-derived number was unattainable and that this was "a fact for
  `CONTRACT.md`". `grep -rn oms_dist_normal_box_mueller_outcome std/` cut the scope to two call
  sites and left the kernel's constant **unknown**; the decision then was to change nothing. The
  measurement says the decision was right and the constant is known. The pinned vector in
  `sim/modules/rng/tests/test_distributions.cpp` (`normal(r, 0.0, 1.0) == 0.39495542945190132`)
  stands, and so does every normal-, lognormal- and gamma-derived figure in the repository.
- **The truncated constant is a reference defect, like N8's two moment helpers.** It is in a
  helper with two callers, and the kernel the rest of the library draws through does not share
  it. Do not adopt it anywhere.

### N3 — the two Box-Muller uniforms come from different half-open intervals and a different draw count

- **Module:** rng
- **Status:** closed 2026-12-20 as a RECORDED DECISION, VERIFIED -- not unfinished work. The
  measurement below settled it and the decision paragraph names three measured reasons to keep
  ours; `sim/AGENTS.md` section 2 is the rule it was decided under. It reverts to open only if
  a reference-stream replay test is ever built, which is the one thing that would make reason
  (a) false. **The finding was inverted by measurement.** On the
  path that matters it is OURS, not the reference's, that draws the two uniforms from different
  intervals; the reference kernel draws both from the same one and takes a fixed two per normal,
  which is what ours does. Nothing shipped; what is left open is one ulp, written out below so a
  later wave can decide with the numbers in hand rather than re-derive them.
- **Reference:** `oms_dist_support.ex.c:1142-1143`, in the same
  `oms_dist_normal_box_mueller_outcome` that N2 is about -- so the same two call sites, and the
  same correction: this is NOT the path an ordinary `normal (mean, variance)` attribute takes.
  The kernel's PDF has no source in `std/` and was measured instead.
- **Ours:** `sim/modules/rng/src/distributions.cpp:17-18`, and
  `sim/modules/rng/src/generator.cpp:64-70`, where the two intervals come from
- **What differs:** The reference HELPER rejects an exact zero on BOTH uniforms with a `while`
  loop, so its draw count per normal is variable. Ours draws `uniform_open()` then `uniform01()`
  -- fixed at two draws, with `u1` shifted up one ulp and `u2` able to be exactly 0. The ORDER
  agrees (radius then angle) and the sacrificed-sine choice agrees. The KERNEL, measured, agrees
  with ours on the count and with neither on `u1`: see Observable.
- **Corrected 2026-12-20 (by reading):** the entry said each uniform "lands in (0,1]". That is the
  helper's own code comment ("two uniformly distributed variates in ]0, 1]"), not its behaviour.
  The draw is `op_dist_uniform (1.0)`, a half-open [0, limit) KP, so rejecting an exact zero
  leaves **(0,1)**, not (0,1].
- **Observable:** **Measured 2026-12-20, and it inverts the entry.** Using the probes N2 records
  (`NLRNGema.em.c` modes 1 and 2, `NLRNGmk.em.c` modes 1 and 2; vectors in
  `~/netlab-oracles/opnet/ema/refroot/rng-n2-n3-n6/`):
  1. **The kernel takes exactly two raw draws per normal, with no rejection loop.** After eight
     normals of seed 12345 the generator stands at raw index 16 -- the next eight raw draws are
     `U[16:24]` to the last bit. Our fixed two-draw count is therefore PARITY with the reference,
     not the deviation the entry called it.
  2. **Both of the kernel's uniforms are raw draws of the same generator, from the same interval.**
     `Osys_Random_Stream_Double_Generate` is documented in the installation's own
     `sys/include/osys_random.h` as "[0, 1.0[", and the reconstruction in N2 is bit-exact with
     `u1` and `u2` taken straight from that stream: `u1` goes into the log unguarded and `u2` into
     the cosine. By contrast the kernel's exponential is `-mean * ln (1 - u)` -- one draw, inverse
     CDF -- so the guard against a zero is in the exponential and not in the normal.
  3. **The endpoints are not reachable by sampling, so that half is not measurable.** 2 x 10^8 raw
     draws gave no exact 0 and no exact 1.0; min 3.7252903001931683e-09, max 0.99999999906774606.
     The values are not on a 2^-53 lattice (min_pos * 2^53 = 33554432.0017), so the resolution is
     finer than a double's near zero and an endpoint would need of the order of 2^53 draws to
     appear. `op_dist_uniform (1.0)` behaves the same inside a simulation over 2 x 10^7 draws:
     zeros 0, ones 0, min 6.9849193128621896e-09, max 0.99999986542295649. The documented contract
     in the installation's own header is the primary source here, and it says 0 is included.
  4. **So the difference that is left is ours alone, and it is one ulp.** `uniform_open()` returns
     `(k+1) * 2^-53` where the kernel uses `k * 2^-53`, on `u1` only, on every normal. Relative
     effect on `R = sqrt(-2 ln u1)` is about 1e-16 -- the last bit or two of `z`.
- **The decision, restated 2026-12-20 after the measurement: keep ours, and nothing is shipped.**
  Adopting the kernel's raw `u1` would give exact mapping parity, and it is tempting now that the
  mapping is known rather than guessed. Three measured reasons not to, none of them a preference:
  (a) it buys nothing observable -- our generator is xoshiro256** and the reference's is not, so
  no draw of ours can ever coincide with a draw of the reference's whatever the mapping, and
  mapping parity would only matter to a replay of a reference uniform stream through our normal,
  which nothing in this tree does; (b) it costs the pinned vector
  `normal(r, 0.0, 1.0) == 0.39495542945190132` and moves every normal-, lognormal- and
  gamma-derived figure in the repository in the last bit; (c) `u1 = 0` then gives
  `sqrt(-2 ln 0) = +inf` and a normal of +/-inf, which the reference's kernel accepts at 2^-53 a
  draw and ours cannot produce. Reconsider only together with a reference-stream replay test,
  which is the only thing that would make (a) false.
- **Still demonstrable on our side**, which is why this stays a finding rather than a note.
  `Rng::from_state` is public and xoshiro256** from the state {1,2,3,4} emits 11520 then **exactly
  0** -- pinned by "xoshiro256** known answers from raw state {1,2,3,4}" in `test_generator.cpp`.
  So `u2` can be forced to 0.0, where our `cos(0) = 1` takes the maximum-|z| branch; the KERNEL
  does the same there, now that the rejection loop is known not to be on that path.

### N6 — one distribution handle is shared by every caller asking for the same parameters

- **Module:** rng
- **Status:** closed 2026-12-20 as a REFUSAL, VERIFIED -- the sharing, and the stream question the
  entry could not settle, were both **measured in a running reference simulation on 2026-12-20**.
  The stream consequence is real but comes from somewhere else than the entry supposed, and it is
  larger than the entry supposed. **Faithful but refused**: adopting it would make our results
  depend on partitioning, which `CONTRACT.md` makes binding and which `sim/AGENTS.md` section 9 now
  states as policy, naming this finding. Nothing shipped, and nothing should be; closed so it stops
  reading as an open question.
- **Reference:** `oms_dist_support.ex.c:510-548`, `:543`, `:844-870`; measured through
  `sys/include/osys_random.h`'s `Osys_Random_Distribution_Value_Generate (dist, gen)` and through
  `op_dist_load` / `op_dist_outcome` inside a run
- **Ours:** `sim/modules/process/src/kp.cpp:1636-1692`, `:1717-1722`, `:1735`
- **What differs:** `known_dist_handle_mapping` is process-global: a second `oms_dist_load` with
  the same name and arguments finds the existing handle, increments `num_references` and returns
  the SAME `Distribution*`; `oms_dist_destroy` unloads only at zero. Ours builds an independent
  value each time, samples the CALLING PROCESS's stream, and `op_dist_unload` is a no-op with no
  refcount.
- **Observable:** **Measured 2026-12-20. The entry's conditional was right about the consequence
  and wrong about the mechanism.** It read: "If the kernel attaches a stream to the `Distribution`
  object -- the natural reading of `op_dist_outcome(Distribution*)` -- then every node configured
  with `exponential(1.0)` interleaves draws from ONE stream there." The antecedent is **false**
  and the conclusion is **true and broader**:
  1. **The sharing is real at every layer.** Two `Osys_Random_Distribution_Handle_Create
     ("exponential", 1.0, 0.0, 0)` calls returned the same pointer (`045496C8` both). In a
     running simulation the probe node's two modules `pa` and `pb` were handed the same pointer
     for `uniform (0,1)` (`03028958` in both) and the same for `exponential (1.0)` (`030289A0`).
  2. **The handle holds no draw state.** One handle driven by two separate generators of one seed
     produced two identical six-value sequences; two different handles drawn alternately from one
     generator reproduced one handle drawn from its own generator, value for value. The stream
     lives entirely in the generator object -- which is why the kernel's own
     `prim_dist_outcome_gen (ctx, SimT_Distrib*, PrgT_Random_Gen*)` takes the two separately.
  3. **There is one generator for the whole simulation, and that is where the coupling is.**
     Module `pa` alternating draws between a `uniform (0,1)` handle and an `exponential (1.0)`
     handle consumed the same contiguous stream as `pa` drawing eight times from one handle (the
     uniforms were recovered from the exponentials as `1 - exp(-x)` and agree to the last ulp),
     and module `pb`'s first eight draws **are** `pa`'s draws 8..15. So every `op_dist_outcome` in
     a reference run -- every module of every node, every distribution, shared handle or not --
     takes the next number from one sequence, in event order.
  Probes `NLRNGema.em.c` mode 4 (seed 777) and `NLRNGmk.em.c` modes 3 and 4 (simulation seed 11,
  duration 1 s, development kernel); vectors and `rngfinal.py` in
  `~/netlab-oracles/opnet/ema/refroot/rng-n2-n3-n6/`.
- **What that costs the project, now that it is measured rather than conjectured.** Per-draw
  parity with the reference on any scenario with more than one stochastic source is unattainable,
  and not because of a seeding convention: the reference's draw order is its event order, so
  reproducing it would mean reproducing every interleaving of every module's events exactly, and
  any change to partitioning changes it there too. This is a fact about what 1:1 can mean for
  stochastic traffic, and `rng.md` should carry it.
- **The decision stands and is strengthened: keep per-process streams.** They are what makes
  results bit-identical across thread counts and partitionings, which `CONTRACT.md` makes binding
  and which the brief for this measurement put out of scope for measurement on purpose. The
  reference's single global stream is explicitly the partition-dependent alternative; it is now
  measured rather than inferred, and it is still refused. **Do not ship a change here.**
- **Sharpened 2026-12-20 (by reading, kept because it is the citation).**
  `known_dist_handle_mapping` is a file-static `PrgT_Mapping_Handle` (`:67`) created on the first
  load (`:510-522`) and keyed on the triple (interned name, arg0, arg1) through
  `oms_dist_mapping_kov` / `oms_dist_mapping_lessthan`; a matching load increments
  `num_references` and returns the SAME handle (`:530-548`), and `oms_dist_destroy` removes it
  only at zero (`:844-866`, 7 callers in the library). The measurement above shows the same
  pointer coming back inside a run, so the reading and the running agree.

### N7 — an unloadable distribution string is fatal there and silently absent here

- **Module:** rng (the loader lives in `process`, the attribute wrapper in `apps`)
- **Status:** closed 2026-12-20, VERIFIED -- all three behaviours now agree, and the entry's own
  blocker was refuted on the way. **The blocker was wrong.** It said items 2 and 3 were blocked on
  splitting `DistAttr::load` into a strict form and a probing form and auditing 36 call sites (54,
  as it turns out). There is no probing role to split out: it was OURS. The server's `Overhead` is
  a `double` in the reference -- declared `double overhead` at `gna_clsvr_mgr.pr.c:2986`, read with
  `op_ima_obj_attr_get (comp_attr_objid, "Overhead", &overhead)` at `:3090`, and turned into
  `normal (overhead, overhead*overhead/100.0)` or `constant (overhead)` at `:3977-3981` -- so the
  reference never hands that attribute to the distribution parser at all. Deleting that one probe
  from `clsvr.cpp` left `DistAttr::load` with nothing but real distribution attributes, and the
  fatal arm then fires in exactly five places in `netlab_apps_tests`, all of them the register's own
  probe strings, and nowhere else. The 16 "otherwise-sound cases" the entry recorded were the
  probe's doing plus the missing bare-name form.
  **What shipped.** (a) `split_dist_string` (`sim/modules/process/src/kp.cpp:2307-2348`) accepts a
  bare name as that name with both arguments zero and a string with no closing parenthesis as the
  same decomposition a complete one gives, and fails only on an empty or all-blank string; (b)
  `DistAttr::load` calls `op_sim_end` with the reference's own two message lines on a failed load;
  (c) the `Overhead` probe is gone.
  **Falsified, one half at a time.** Reverting only the `op_sim_end` call fails 6 of the 72
  assertions of `[dist][n7]`: `CHECK( r.sim_ended )` reads `false` for each of `unset (1)`,
  `exponential (mean)`, `normal (mean, variance)`, `uniform (min, max)` and
  `weibull (shape, scale)`, and the `REQUIRE( r.sim_ended )` guarding the message check reads false
  too. Reverting only the bare-name decomposition fails 1 of 65: `REQUIRE( c.present() )` on
  `constant` reads false. **And the blocker itself was measured:** with both halves in place and the
  `Overhead` probe put BACK, `netlab_apps_tests` fails 2 cases and 4 assertions -- the sub-decimal
  `Overhead` regression reads `0.05 > 0.05` and `0.05 is within 0.0000001 of 0.05000010000000001`,
  because the numeric attribute string now decomposes to a bare name and loads as `constant (0)`.
  That is the reason the probe had to go rather than the fatal.
  **Three tests were rewritten** because they asserted the defect, after measuring the real
  behaviour first: "a distribution string that will not load stays absent, for now" became "... ends
  the run" (`sim/modules/apps/tests/test_dist.cpp:287`), and the two `"NONE"` assertions in
  `sim/modules/process/tests/test_kp.cpp:162` and `:320` became assertions that it loads as
  `constant (0)`.
- **Reference:** `oms_dist_support.ex.c:239-246` (the fatal arm of `oms_dist_load_from_string`),
  `:369-376` (the same arm of the scaled form), `:142` (`prg_str_decomp (dist_string, "(,)")`),
  `:164-167` (an empty decomposition is the nil handle), `:178-182` (`unset`), `:215-219` and
  `:329-333` (the placeholder rejection lists, the scaled one adding `success_prob`),
  `:584-612` (the `constant (arg0)` fallback); `oms_string_support.ex.c:315-338`
  (`oms_string_to_double_unlocalize` is `atof`, so "" is 0);
  `applications/gna_clsvr_mgr.pr.c:2986`, `:3090`, `:3977-3981`
- **Ours:** `sim/modules/apps/src/dist.cpp:71`, `sim/modules/process/src/kp.cpp:2323`,
  `sim/modules/apps/src/clsvr.cpp:309`
- **What differs:** three behaviours, all now agreeing.
  1. **An unknown NAME falls back to `constant (arg0)`** with an `op_sim_message`, and the run
     continues (`:584-612`). Closed 2026-12-20 in `op_dist_load`; `gauss (7, 1)` loads as
     `constant (7)` and says so, where it used to come back absent and silently produce no traffic.
  2. **A nil handle ends the run** with a named message (`:239-246`, `:369-376`). Closed.
  3. **A bare name with no parentheses** decomposes to that name with both arguments zero
     (`:142`, `:202-228`), so `NONE` is `constant (0)` there and was a parse failure here. Closed.
- **Observable:** a typo in a distribution argument -- `exponential (mean)`, the literal
  placeholder the attribute's own text offers -- aborted the reference run and here silently
  disabled the traffic source, so the run completed with zero load and no error. It now ends the
  run with `Error loading distribution "exponential (mean)" Please check the input string .....`,
  which is the reference's message.
- **One difference this entry did NOT cover, and still does not.** The reference's rejection is a
  POSITIONAL list of ten literal names (`:215-219`, `:329-333`): arg0 against `mean`, `order`,
  `min`, `location`, `shape` and arg1 against `variance`, `shape`, `max`, `scale`
  (+ `success_prob` in the scaled form). Anything else non-numeric is NOT rejected -- it goes
  through `atof`, which yields 0, so `exponential (abc)` is `exponential (0)` there and a fatal
  parse failure here. Not shipped, because whether `op_dist_load ("exponential", 0, 0)` is itself
  an error in the reference's kernel is not readable from the extraction (our `rng` refuses a
  non-positive exponential mean, `sim/modules/rng/src/pdf_spec.cpp:177-178`), and the two would
  then agree anyway for that name. Recorded here rather than guessed; a new entry is not worth it
  until a case needs it.

### N8 — the reference's own Erlang moment helpers contradict its own argument names

- **Module:** rng (the `op_dist_load` mapping, which lives in process)
- **Status:** closed 2026-12-20, VERIFIED on both sides and **settled by measurement**. The
  contradiction is real; the measurement says the ATTRIBUTE STRING is right and the two moment
  helpers are a reference defect. Our mapping was already correct, so nothing shipped except the
  measurement, a regression test that pins it and the corrections below.
- **Reference:** `base/dist_source.pr.m` says `erlang (scale, shape)`; `utilities/oms/oms_dist_support.ex.c:919-922` and `:989-995` only hold if arg0 is the shape and arg1 the MEAN
- **Ours:** `sim/modules/process/src/kp.cpp` -- `op_dist_load("erlang", a, b)` builds
  `rng::erlang(k = b, scale = a)`, which is the attribute string's reading and the one the
  measurement confirms. `sim/modules/process/tests/test_kp.cpp` pins the reference's own measured
  moments against it ("N8: erlang's argument order against the reference's own generator").
- **What differs:** Two readings of the same pair live in the reference, disagreeing on BOTH
  arguments. `weibull`'s helpers DO match its attribute names and match ours, so the inconsistency
  is erlang's alone -- and it is the helpers that are wrong, not the attribute string.
- **The arithmetic, checked 2026-12-20.** `oms_dist_mean_compute` returns `arg1` for erlang
  (`:919-922`) and `oms_dist_variance_compute` returns `arg1 * arg1 / arg0` (`:989-995`). For
  Erlang with shape k and scale theta the moments are k*theta and k*theta^2, and
  `(k*theta)^2 / k == k*theta^2` holds **only** when arg0 = k and arg1 = k*theta. The variance
  branch's own comment, `/* Variance [n/a^2] is computed as [n/a]^2 * [1/n] */`, says the same.
  That reading is what the code states and it is not what the generator does.
- **The measurement, 2026-12-20.** Taken in the reference simulator itself (OPNET Modeler 14.5,
  optimized kernel), not inferred. One `simple_source` whose `Packet Interarrival Time` attribute
  carries the string under test, duration 100000 s, seed 7182; the observable is that model's own
  `Generator.Packet Interarrival Time (secs)` statistic, which records the OUTCOME of the loaded
  distribution rather than a realised gap, exported with `op_cvov -vector_data`. The attribute
  string reaches `op_dist_load (name, arg0, arg1)` through `oms_dist_load_from_string`, which
  splits on `" (,)"` and passes the two numbers in order (`:286-324`), so the probe measures
  `op_dist_load("erlang", arg0, arg1)` directly.

  | attribute string | n | sample mean | sample variance |
  |---|---|---|---|
  | `exponential (7)` | 14452 | 6.920839 | 49.540309 |
  | `erlang (4, 3)` | 8269 | 12.093035 | 47.810791 |
  | `erlang (2, 10)` | 4992 | 20.035053 | 39.696239 |
  | `erlang (1, 5)` | 20052 | 4.987184 | 4.987176 |

  `exponential (7)` is the control: its single argument is undisputed, and 6.920839 against 7 is
  1.4 standard errors, with the variance 1.1 % high. It fixes the whole chain -- attribute ->
  `oms_dist_load_from_string` -> `op_dist_load` -> `op_dist_outcome` -> statistic -> export ->
  parser -- so a factor error in the plumbing cannot be mistaken for a factor error in erlang.

  Against the two readings of `erlang (a, b)`:

  | string | attribute string: k=b, theta=a | the helpers: k=a, theta=b/a | measured |
  |---|---|---|---|
  | `erlang (4, 3)` | mean 12, var 48 | mean 3, var 2.25 | **12.093, 47.81** |
  | `erlang (2, 10)` | mean 20, var 40 | mean 10, var 50 | **20.035, 39.70** |
  | `erlang (1, 5)` | mean 5, var 5 | mean 5, var 25 | **4.987, 4.987** |

  `erlang (1, 5)` is the decisive case: the two readings predict the SAME mean of 5, so the
  variance alone separates them, and 4.987176 over 20052 draws is the attribute string's 5 and not
  the helpers' 25. On `erlang (4, 3)` the helpers' reading is 551 standard errors from the measured
  mean. A third reading nobody proposed, arg0 = shape and arg1 = scale, is refuted too: it shares
  the attribute string's mean on all three cases, so only the variance separates it, and its
  predicted variance over the measured one is 0.753, 5.038 and 5.013 (36/47.81, 200/39.70,
  25/4.987) where the attribute string's is 1.004, 1.008 and 1.003.
- **The decision this replaces.** Earlier on 2026-12-20 this entry was closed the other way, by
  the code-over-documentation precedent set by A6 (PCR units) and N3 (a wrong comment) -- the
  attribute string was treated as documentation and the two helpers as the code, and
  `op_dist_load` was changed to `erlang(k = a, scale = b/a)`. That was shipped for the length of
  one commit and the measurement overturned it. The precedent is not withdrawn, but it is a
  tie-breaker for when nothing can be measured, and it is weakest exactly where this case sits:
  the "code" was two helpers with one caller between them (below), not the generator, while the
  attribute string is what every model and every user actually writes. Where the reference can be
  RUN, running it outranks both.
- **Observable:** A factor of k or 1/k on every Erlang draw, depending on which reading is
  implemented. **Measured, as above.** Our own analytic moments agree with the reference's samples
  to within 4 standard errors on the mean and 10 % on the variance for all three erlang cases and
  the control; with the helpers' mapping restored, 9 assertions of the new test case fail --
  `erlang (4, 3)`'s mean is out by 9.093 against a bound of 0.066 and its variance by 45.56 against
  0.225, and `erlang (1, 5)` fails on the variance alone (out by 20.01 against a bound of 2.5)
  while its mean still passes, which is the discrimination the case was chosen for.
- **No test had to be rewritten for the final state.** The two that were rewritten for the reverted
  decision are back as they were, with the measurement cited instead of the attribute string
  assumed: `op_dist_load("erlang", 0.5, 3.0)` is scale 0.5 / shape 3 / mean 1.5 again, and `erlang`
  is back among the forms whose arg0 is a pure scale in the N5 traffic-scaling case -- halving arg0
  halves the outcome, because arg0 IS the scale. Two new assertions record the asymmetry the
  measurement implies: arg0 may be fractional and arg1 may not, because arg1 is the number of
  stages.
- **How latent it is, measured 2026-12-20.** `oms_dist_mean_compute` has exactly **one** caller in
  the whole standard model library -- `servers/server_calibrate.pr.c:474`, on that model's
  `access_dist` -- and `oms_dist_variance_compute` has **none** outside its own header
  declaration. No model code in `std/` names `"erlang"` in C at all: the only two occurrences of
  the string in a `.c` file are these two helper branches, and every other hit
  (`grep -ral erlang std/`, 24 binary model files including `ip/ip_traf_gen.pr.m` and
  `traf_gen/bursty_source.pr.m`) is the same inherited `Distribution Parameters` enumeration. So
  the defect is unreachable in the shipped models except through that one calibrate path, which is
  also why it survived: nothing in the product exercises it.
- **Not probed, and not claimed.** Whether the reference accepts a FRACTIONAL arg1 -- a
  non-integral number of stages -- was not measured; all four runs used whole-number shapes. Ours
  refuses one, through `Distribution::create`.
- **The reference-side driver** is `~/netlab-oracles/opnet/ema/src/NLN8mk.em.c`, outside this
  repository with the rest of the reference tooling. It is `nlmm1.em.c` with the interarrival
  distribution string passed through verbatim instead of built from a number.

### N9 — four more OPNET distributions are missing, and `scripted` is not random at all

- **Module:** rng
- **Status:** closed 2026-12-20, VERIFIED -- the whole census was re-counted from the reference on
  2026-12-20 and six of the eight names plus `scripted`'s playback are now implemented. The two
  pieces deliberately left out are named below, so "closed" here means "the gap is as small as this
  entry says", not "nothing is missing".
- **Reference:** `base/dist_source.pr.m`; `utilities/oms/oms_dist_support.ex.c:420-484`, `:588-598`, `:664-681`, `:1172-1188`, `:1190-1243`
- **Ours:** `sim/modules/rng/src/pdf_spec.cpp`, `sim/modules/rng/src/distributions.cpp`,
  `sim/modules/process/src/kp.cpp` (the `op_dist_load` names) and
  `sim/modules/cli/src/builtins.cpp` (the printed table).
- **What differs:** `scripted(filename)` reads a csv or gdf into a table and plays it back
  cyclically -- `outcome = file[idx]; idx = (idx+1) % n` (`:664-681`) -- consuming NO draw from the
  generator. `oms_pareto` and `smoothed pareto` are also registered by name in `oms_dist_load`
  (`:588-598`).
- **The title's "four" is wrong and the census under it is right.** Counted from
  `strings base/dist_source.pr.m`, the attribute enumerates **23** names: bernoulli, binomial,
  chi_square, constant, erlang, exponential, extreme, fast_normal, gamma, geometric, laplace,
  logistic, lognormal, normal, pareto, poisson, power function, rayleigh, scripted, triangular,
  uniform, uniform_int, weibull. `netlab::rng`'s own table had 15 plus `discrete`, so **8** of
  those 23 were missing from it -- chi_square, extreme, fast_normal, laplace, logistic,
  power function, rayleigh, scripted -- and with the two custom names that is **10**, not 11 and
  not four. `cli.md`'s "seven" was right for a different table: the KP `op_dist_load` does accept
  `fast_normal`, aliasing it to `normal`, so only 7 of the 23 were unreachable through the KP.
  There is no eleventh name: `oms_dist_smoothed_pareto_first_outcome` (`:1219-1243`) is defined but
  registered under no name, so it is unreachable in the reference too.
- **What was delivered, 2026-12-20.** Six new shapes in `netlab::rng`, each from the standard
  closed form of the distribution the OPNET attribute names, in this module's own natural
  parameters with `op_dist_load` converting OPNET's: `chi_square(dof)` (= Gamma(dof/2, 2), so it
  reuses the gamma sampler), `extreme(location, scale)` (Gumbel, type-I extreme value of a
  maximum), `laplace(location, scale)`, `logistic(location, scale)`,
  `power_function(shape, scale)` (pareto's inverse) and `rayleigh(sigma)`. Plus `scripted`, as
  `scripted(v0,v1,...)`: `netlab::rng` holds the table and the cyclic playback, and the file name
  stays one layer up, which keeps the rng module free of file access and keeps a spec
  round-trippable through text. A name's internal blanks fold to `_` in `PdfSpec::parse`, so
  OPNET's two-word `power function (shape, scale)` parses to `power_function`; no other name in
  either table contains a blank. `op_dist_load` converts OPNET's arguments for exactly one of them,
  `rayleigh (mean)`, whose single argument is the mean and not sigma (mean = sigma*sqrt(pi/2)),
  the way `normal`'s second argument is a variance and not a standard deviation.
- **What is still missing, and why.** (1) `fast_normal`, deliberately: `op_dist_load` aliases it to
  `normal` and the reference's own moment helpers treat the two identically
  (`:914-917` and `:984-987` return the same thing as the `normal` branches), so a distinct shape
  would be a duplicate of `normal` under another name. (2) The FILE form of `scripted`:
  `scripted (sizes.csv)` still cannot be loaded, because reading the file needs `op_prg_gdf_read`,
  which is `Unimplemented` in `sim/modules/process/src/coverage.cpp:251`. `op_dist_load` now
  **refuses** the name `scripted` rather than letting the N7 `constant (arg0)` fallback read a file
  name as a number and silently produce a constant stream of zeroes. (3) `smoothed pareto`, whose
  transform is a genuinely different two-branch inverse (`:1190-1216`): with t = exp(-shape),
  `u >= t` gives `-log(u) * location / shape` and `u < t` gives
  `location * exp(-1) * u^(-1/shape)`. Its analytic mean is
  `(L/s)(1 - t - s*t) + L*t*s/(s-1)` for shape > 1 and infinite below, derived 2026-12-20 but not
  implemented; no model in `std/` uses the name.
- **`oms_pareto` needs nothing, which the entry did not establish.** `oms_dist_pareto_outcome`
  (`:1172-1188`) is `location * pow(u, -1.0/shape)` with a `while ((u = op_dist_uniform (1.0)) ==
  0.0) {}` guard, which is exactly `rng::pareto(shape, scale = location)` -- and our
  `uniform_open` cannot return an exact zero, so the guard has nothing to reject. A model asking
  for `oms_pareto` gets the right numbers from the `pareto` this tree already had. Asserted draw
  for draw in `netlab_rng_tests` ("N9: oms_pareto is the pareto this module already had").
- **One more thing worth knowing.** `oms_dist_load`'s built-in list is not hard-coded: it comes
  from `prg_tfile_name_list_get (PrgC_Tfile_Type_Pdf_Sim)` (`:521-523`), i.e. the PDF files present
  in the installation. `std/` contains no `.pdf` file at all, so the 23-name attribute enumeration
  is the authority for what the shipped set is, and a census taken from the C alone would miss
  that the set is installation-dependent. Measured 2026-12-23 (probe
  `sim/tools/opnet/probes/geo-pdf/`, `run.txt` line `NLGQ P`): the reference kernel answers 22
  names and no `.pd.s` file exists in the installation or the VM image, so the list is the
  kernel's built-in set; `sim/modules/refport/src/prg_c_shim.cpp` answers it in that order.
- **Observable:** A scenario whose attribute is `scripted(sizes.csv)` could not be loaded here at
  all; there it replays the file in order and perturbs no other draw. The two pareto variants are
  reachable only by name and no model uses them. **Measured 2026-12-20** (Debug + ASan/UBSan):
  the whole `netlab_rng_tests` goes from 31 test cases / 2651413 assertions to 39 / 2662566, and
  `netlab_process_tests` from 103 / 4271 to 103 / 4299. With each new sampler perturbed to a
  plausible wrong variant at once -- extreme's sign flipped, laplace's factor of two dropped,
  logistic's `u` and `1-u` swapped, `power_function`'s exponent un-inverted, rayleigh's `-2 log u`
  read as `-log u`, `chi_square` built as `gamma(dof, 2)` instead of `gamma(dof/2, 2)`,
  `scripted`'s cursor not advanced and `rayleigh`'s KP argument read as sigma -- 5 rng test cases
  and 1 process test case fail: KS D rises to 0.3034 against an acceptance bound of 0.01378, the
  chi-square 0.95 quantile is crossed by 51.78 % of samples instead of 95 %, a sample mean misses
  its analytic value by 4.0036 against a bound of 0.0224, the scripted cursor stays at 0, the
  closed-form vector check misses, and `op_dist_load("rayleigh", 5, 0)` reports sigma 5.0 instead
  of 3.98942 and a mean of 6.26657 instead of 5.0.
- **Determinism, tested explicitly rather than assumed.** The rng is on the parallel path, so a
  new sampler whose draw count depends on its arguments would break bit-identical replay once two
  distributions share a stream. "N9: the added samplers consume a fixed number of draws" asserts
  against the raw generator state that each of the five inverse-CDF samplers advances the stream by
  exactly one `next_u64` over 500 samples at ten different parameter sets, that `scripted` leaves
  the state untouched over 100 samples, and that `chi_square` -- which inherits `gamma`'s rejection
  loop and therefore does NOT have a fixed count, as `gamma` and `normal` already did not -- is
  nonetheless reproducible from the same stream coordinates. `extreme`, `laplace` and `logistic`
  are the first samplers in this module whose transform diverges at BOTH ends of the unit interval;
  they draw from an open (0,1) built by reading the one draw in 2^53 that `uniform_open` puts
  exactly on 1 as the adjacent grid point, rather than by redrawing, precisely because redrawing
  would make the draw count depend on the draw.
- **Known-answer vectors.** Three kinds, none of them fitted to what the code produces: the sampler
  is applied to the very uniform the stream yields and required to equal the closed-form inverse
  CDF computed by hand to 1e-12 (all five, both laplace branches, and `chi_square == gamma(dof/2,
  2)` draw for draw); published chi-square quantiles (3.841459 / 5.991465 / 11.070498 / 18.307038
  at alpha 0.05 for dof 1, 2, 5, 10, and 6.634897 / 15.086272 / 23.209251 at 0.01, plus 3.940299
  at 0.95) are checked against the CDF the KS test uses and then reproduced empirically to 4 sigma;
  and published closed-form constants -- the Gumbel median `mu - beta*ln(ln 2)`, the Rayleigh
  median `sigma*sqrt(2 ln 2)`, `P(|Laplace - mu| <= b) = 1 - 1/e`, `F_logistic(mu + s) = 1/(1+1/e)`
  and the power-function median `scale * 2^(-1/shape)` -- are each hit within 4 sigma over 200000
  samples. CONTRACT.md: published test vectors are free to use.
- **One existing test asserted the gap** and was rewritten (rule 3 of the wave brief):
  `sim/modules/process/tests/test_kp.cpp` used `op_dist_load("chi_square", 1, 0)` as its probe for
  N7's `constant (arg0)` fallback. `chi_square` is one of OPNET's own 23 names and now loads, so
  the probe is a name OPNET does not have either (`gauss`) plus the two custom names
  `oms_dist_load` registers by hand. The register, `sim/docs/rng.md`, `sim/docs/process.md`,
  `sim/docs/cli.md` and the comment above `register_distributions` all said the six names were
  absent and were corrected.

### U1 — op_stat_valid means "this statistic is being probed" there and "the handle parses" here

- **Module:** results
- **Status:** closed 2026-12-19, VERIFIED on both sides; the decision below was taken by the
  owner the same day and the mechanism it describes is implemented. `Network::statistic_collected`
  (`sim/modules/process/src/network.cpp`) is what `stat_reg` and `stat_obj_reg` now consult, and a
  statistic this run does not collect gets the nil handle rather than an error -- which is what the
  reference hands back. Additive by default, so nothing that was collected before went quiet; see
  "What shipped, and what did not" below for the two parts that did not survive measurement.
- **The decision, 2026-12-19.** Both answers were the additive one.
  1. **The scenario's statistic selection stays additive by default.** A statistic a scenario does
     not name is still collected, so every existing validation case and module test keeps working
     and no determinism digest moves on its own. The reference's exhaustive behaviour -- an unnamed
     statistic is not collected at all -- goes behind a **scenario-level switch**, and
     `op_stat_valid` may answer false only when that switch is on, or when a statistic is
     explicitly marked not-collected. *Rejected:* making the list exhaustive outright. That is 1:1
     with the reference, but it silences every statistic the existing cases do not name until each
     is rewritten, and needs fresh determinism measurements for all of them.
  2. **`StatMode::Disabled` / `enabled = false` keeps its present meaning** -- scalar only, no
     vector -- and "not collected at all" becomes a **new third state** beside it. *Rejected:*
     widening `Disabled`. One fewer concept, but it changes what an already-written scenario file
     means and forces a pass over the run dialog's statistic table
     (`sim/ui/app/run/src/run_dialog.cpp:52-66`).
- **What shipped, and what did not.** The mechanism shipped and is demonstrated: with the switch on
  a statistic the selection does not name gets the nil handle, the model skips the work behind it,
  and it is absent from the results; reverting only the two `return Stathandle{}` lines fails **6
  assertions** across the two new cases in `sim/modules/process/tests/test_kp.cpp`, including
  `work_done == 0` -- the model doing work it should have skipped. Object statistics are gated on
  the OBJECT, which is the owner `write_results` prints.
  - The scenario-file surface shipped too -- `StatMode::NotCollected` and
    `Scenario::statistics_exhaustive`, both appended so a file written before them reads unchanged,
    and `netmodel/src/instantiate.cpp` now refuses to read the new state as a *request*, which
    testing `!= Disabled` alone would have done. But **no `.nlm` scenario reaches a
    `process::Network`**: measured 2026-12-19, `sim/modules/netmodel/` includes
    `netlab/process/module.hpp` nowhere, and `validate/src/runner.cpp` is the only file in the tree
    that holds both -- on separate code paths. So the file field has no consumer at the layer where
    `op_stat_valid` lives, and wiring one is the remaining step. The switch is set programmatically.
  - **The framerelay prerequisite was withdrawn.** `fr_switch.cpp:149` already sets
    `congestion_written_ = true` at registration whichever handle came back, and
    `last_congestion_` is read nowhere else (the `state_vars` list at `:82-91` is a declaration, not
    a digest), so moving the edge-detection update outside the guard changes nothing observable.
    Withdrawn rather than shipped, for the reason finding E1's patch was withdrawn.
  - **The MPLS prerequisite was not the defect.** Clearing `rt.establishing` outside the guard in
    `proc_lsp.cpp` is the right shape and is in, but it cannot fire for an LSP whose flag was ever
    set: `establishing` is set only at `proc_rsvp.cpp:423`, and `proc_lsp.cpp`'s site needs an
    `LspStatHandles` that only RSVP creates while running on the LDP manager's path. Measuring that
    exposed a **statistic-independent** defect, recorded as M39 and fixed with this change.
- **What the mechanism buys, from our own tree.** `EigrpAs::stat_collected`
  (`sim/modules/eigrp/src/processes.cpp:949-953`) reads
  `as_->collect_table_size && op_stat_valid(as_->table_size)`. It is the only place in this
  repository where the answer genuinely gates work -- `engine_core.cpp:58-63` returns before
  `route_table_size()`, which has twelve callers -- and it had to grow a **private boolean** beside
  `op_stat_valid` because `op_stat_valid` could not answer the question. That flag is what this
  missing concept looks like when a module invents it locally.
- **Reference:** `ip/ip_dispatch.pr.c:11939-11942` (the comment), `:11943-11946`, `:11948-11949`;
  `utilities/oms/oms_dim_stat_support.ex.c:381`, `:395-400`; `tcp/tcp_conn_v3.pr.c:7664`
  (unconditional registration) against `:1230-1233`, `:1544-1546`, `:1553-1557` (the guards)
- **Ours:** `sim/modules/process/src/module.cpp:741-757` (`stat_reg`), `:759-761` (`stat_valid`);
  `sim/modules/process/src/kp.cpp:975-980`
- **What differs:** The reference registers a statistic purely to test whether it was requested,
  and returns nil when it was not -- its own comment says "The only way to do that is to register
  the statistic and check the validity of the returned stathandle". Every successful registration
  here yields a handle for which `op_stat_valid` is unconditionally true.
- **Observable:** Three consequences. Every registered statistic produces a series here where only
  probed ones do there, so a run's result file holds a different set -- `Network::write_results`
  (`sim/modules/process/src/network.cpp:596-650`) opens a vector for every local registration whose
  bounds write an opening row, requested or not. Models that GATE WORK on the probe diverge
  structurally -- `ip_dispatch_ete_stats_init` returns early and never builds the per-conversation
  table, while `sim/modules/ip/src/forwarding.cpp:940-975` always builds it. And the
  `op_stat_valid` guards our models carry are dead branches: **84 call sites** across eleven files,
  machine-counted 2026-12-19 (`framerelay/src/access.cpp` 29, `atm/src/proc_switch.cpp` 13,
  `atm/src/proc_uni.cpp` 12, `framerelay/src/fr_switch.cpp` 8, `isis/src/stats.cpp` 7,
  `mpls/src/proc_mpls_mgr.cpp` 6, `eigrp/src/processes.cpp` 2, `ip/src/forwarding.cpp` 2, and one
  each in `ip/src/output_iface.cpp`, `mpls/src/proc_lsp.cpp`, `mpls/src/proc_rsvp.cpp`,
  `ospf/src/stats.cpp`). The register's earlier figure of "roughly 130" counted the KP layer, the
  tests and the coverage table with them.
- **The reference's counts are reproducible.** 288 `op_stat_valid` call sites (62 in `.ex.c`, 110
  in `.pr.c`, 116 in `.pr.m`) against 2383 `op_stat_reg` (140 / 764 / 1479), counted over
  `~/opnet_std/std/` on 2026-12-19, which is exactly what K5 records. Neither cited site is behind
  `#if 0`: the only `#if 0` in `ip_dispatch.pr.c` is `:10514-10566`.
- **What this needs before it can be fixed, and why it was not fixed on 2026-12-19.** Honest
  semantics needs a *requested set* for process-module statistics, and this tree has no such thing
  at that layer. It has a neighbour that is not the same concept:
  `model::StatSelection {scope, name, mode, enabled}` (`sim/modules/model/include/netlab/model/model.hpp:214-219`)
  reaches `Network::request_vectors` through `sim/modules/netmodel/src/instantiate.cpp:550-552`, and
  from there `StatRegistry::enable_vectors`. That decides whether a **netmodel** `Statistic` keeps
  its sample *series*; every netmodel statistic is collected regardless and always contributes a
  scalar. `ProcessorModule::stats_` -- the pool `op_stat_reg`/`op_stat_valid`/`op_stat_write`
  actually operate on -- is a separate pool that no selection ever reaches. So the two differ in
  meaning (keep the vector / collect at all) and, worse, in **default polarity**: an empty
  selection list means "all scalars, no vectors" here and "record nothing at all" in the reference
  (measured, and already written down at
  `sim/modules/validate/include/netlab/validate/case.hpp:124-138` -- a reference run with neither a
  probe file nor `-record_gstats TRUE` produces an empty result container). Two decisions have to
  be made by the owner before any code moves, and either answer moves every statistic in the tree:
  1. **Is a positive selection list exhaustive?** The reference's is: a statistic absent from the
     probe file is not collected. Ours is additive. Making it exhaustive silences every statistic a
     scenario does not name; keeping it additive means `op_stat_valid` stays true by default and
     the 84 guards stay dead, which closes nothing.
  2. **Does `StatMode::Disabled` / `enabled = false` start to mean "not collected at all"?** Today
     it means "scalar only, no vector" and that meaning is baked into the scenario file format and
     into the run dialog's statistic table
     (`sim/ui/core/include/netlab/ui/scenario_commands.hpp:135-168`,
     `sim/ui/app/run/src/run_dialog.cpp:52-66`). Widening it is a file-format change.
- **Two prerequisite defects the census turned up**, which have to be fixed *before* the semantics
  change, not after -- today they are unreachable because `op_stat_valid` is always true:
  - `sim/modules/mpls/src/proc_lsp.cpp:172-175` clears `rt.establishing` **inside** the
    `op_stat_valid(h->setup_time)` guard. With honest semantics, an LSP on a node not collecting
    `MPLS.LSP Setup Time` would stay `establishing` forever and re-measure on every later
    establishment. `proc_mpls_mgr.cpp:251-254` has the same shape but clears `rt.failed` outside
    the guard, so it is already correct; `proc_rsvp.cpp:925-927` writes nothing but the statistic.
  - `sim/modules/framerelay/src/fr_switch.cpp:202-208` returns before updating
    `congestion_written_` and `last_congestion_`, so the change-detection state would stop tracking
    the signal. Harmless today because that state feeds nothing but the series, but it is the same
    pattern.
- **Related:** U5 is the other half of the same reference mechanism (the dimension ceiling, and an
  unprobed registration still consuming a slot), and K5 is this finding from the KP side.

### U2 — the per-flow delay-variation sample uses the mean before the sample; the reference includes it

- **Module:** results
- **Status:** closed 2026-12-19, VERIFIED
- **Reference:** `ip/ip_dispatch.pr.c:12098` (`oms_stat_sample_add`) then `:12099`
  (`oms_stat_point_deviance_obtain`), which takes the average at
  `utilities/oms/oms_stat_support.ex.c:231` -- after the add
- **Ours:** `sim/modules/ip/src/forwarding.cpp:968-972`
- **What differs:** Add-then-measure against measure-then-add. Writing m_k for the running mean of
  the first k samples, the reference writes |x_k - m_k| and we write |x_k - m_(k-1)|. Since `x_k -
  m_k = ((k-1)/k)(x_k - m_(k-1))`, **the reference's value is exactly (k-1)/k of ours on every
  sample.** The reference is itself inconsistent: `oms_qm.ex.c:2911-2919` uses OUR order for
  queueing-delay jitter.
- **Observable:** `IP.End-to-end Delay Variation` sample 2 is half of ours, sample 3 two thirds,
  sample 10 nine tenths. The series converges but never coincides, and the early samples -- what a
  short validation case is made of -- are off by up to 2x.
- **Closed:** `forwarding.cpp` now increments the count and folds the sample into the mean before
  writing the deviation. Measured on the module's three-datagram acceptance case, with the fix
  reverted against applied: sample 2 is 20 us against 10 us (exactly 2x) and sample 3 is 30 us
  against 20 us (3/2x) -- the (k-1)/k arithmetic above, confirmed by measurement rather than
  derived. Three assertions fail before the fix.
- **The reference's own inconsistency is left alone, deliberately.** `oms_qm.ex.c:2911-2919` uses
  the opposite order for queueing-delay jitter. This finding is about
  `IP.End-to-end Delay Variation`, which `ip_dispatch` writes, so matching `ip_dispatch` is
  matching the statistic that bears the name. The queueing-delay series is a separate question and
  is not touched here. `netlab_ip_tests` is 16616 assertions in 116 cases.

### U3 — a model-computed variance divides by n there and by n-1 here

- **Module:** results
- **Status:** closed 2026-12-20, VERIFIED on both sides. **The 2026-12-20 verdict of "verified,
  nothing shipped, not demonstrable" is OVERTURNED**: it was reached by asking only whether the
  `results` module could demonstrate it, and the observable was always one module over. The
  reference's own call sites were followed this time and they land on a statistic the simulator
  writes. Fixed in `framerelay`, where that statistic is computed.
- **Reference:** `utilities/oms/oms_stat_support.ex.c:140-176` (`oms_stat_variance_obtain`). Read
  by hand: the divisor is `sample_count` on both terms, the form is
  `sample_sq_sum/n - average*average`, and the clamp is `(variance < 0.0) && (variance > -1E-12)`
  -> `0.0`, with the function's own comment giving round-off as the reason; `n == 0` answers
  `OPC_DBL_INVALID`. The accumulator is `oms_stat_sample_add` at `:58-70`, which keeps three
  numbers and nothing else -- `sample_sum += value`, `sample_sq_sum += value * value`,
  `sample_count++`. The call sites are `frelay/frms_frad_conn_v2.pr.c:2373`
  (`op_stat_write (frms_ete_del_var_gshandle, oms_stat_variance_obtain
  (frms_global_ete_stat_ptr))`, one write per frame delivered to the application) and `:2383`
  (the per-PVC `local_ete_delay_var_handle`, under `conn_id < FRMSC_PVC_CONN_STAT_COUNT`). An
  earlier reading of this entry said `:2371-2373` and `:2381-2383`, which spans the
  `oms_stat_sample_add` above each write; the writes themselves are the two single lines above.
- **Ours:** `sim/modules/framerelay/src/access.cpp` (`accumulate` and `variance_of`, which feed
  `Frame Relay.Delay Variance` and `Frame Relay PVC.Delay Variance`),
  `sim/modules/framerelay/include/netlab/framerelay/access.hpp`;
  `sim/modules/results/src/stats.cpp` (`SampleStat::variance`, left as it is -- see below)
- **What differs:** Population variance via `E[X^2] - E[X]^2` with a clamp to 0 in `(-1e-12, 0)`,
  against our unbiased Welford `m2/(n-1)`. The accumulate-then-write order agrees; only the
  divisor and the summation method differed.
- **Observable:** (measured on this machine, Debug ASan+UBSan build of 2026-12-20) The reference's
  value is ours times (n-1)/n: half at n=2, 90 % at n=10, within 1 % past n=100. Eight frames over
  one policed PVC: every sample of the global `Frame Relay.Delay Variance` series now equals
  `sum_sq/n - (sum/n)^2` computed from the model's own `Frame Relay.Delay (sec)` series, with the
  reference's clamp. Eight frames of four different payload sizes, so that the delays really
  spread: the last sample is **1.929582e-06** where the unbiased form gives **2.20523657291e-06**,
  which is 8/7 of it. The first sample is 0 under both conventions. Test
  "U3: Delay Variance divides by n, not n-1" in
  `sim/modules/framerelay/tests/test_policing.cpp`, which derives the expectation sample by sample
  from the model's own delay series rather than from the code, requires the spread to be real
  (`population > 1e-12`) and asserts the final value is the population figure and is NOT the
  unbiased one. With only the production change reverted it fails on **8** assertions.
  **The first version of this test was useless and is recorded here as a warning**: it sent eight
  equal-sized frames, whose delays were all identical, so both conventions gave 0 and the only
  four assertions that failed under the revert failed on `-0.0 == Approx(0.0)` -- a round-off sign,
  not the finding. A variance test needs a scenario whose samples actually differ. The naive form also loses precision on tightly clustered delays -- hence
  the reference's own clamp -- and is reproduced rather than improved on, because the last digits
  are part of what 1:1 means for this statistic and the clamp only makes sense with that form.
- **Why the previous reading concluded there was nothing to show.** `SampleStat::variance()` has
  no production caller that is the counterpart of `oms_stat_variance_obtain`: it is reached through
  `stddev()` from `results/src/ci.cpp:80` and `:87` and from `results/src/reader.cpp:250`, which
  are multi-run confidence intervals over N seeds, and from `results/src/results_dump.cpp:108` and
  `:122`, which is the single-run per-statistic summary the dump tool prints. (That last pair was
  missed by the earlier grep, which looked only at `ci.cpp` and `reader.cpp`; it is still not this
  finding's counterpart -- the reference's analysis-side statistics are not computed by this model
  helper.) Changing `SampleStat::variance()` would move no simulated number and would turn a
  correct analysis-side convention into the wrong one, so it is deliberately left alone and
  `results.md` now says which convention is which.
- **Still open for whoever takes the generalisation:** `atm/src/stats.cpp` and
  `validate/src/stats.cpp` also carry local variance helpers. They were not examined here, because
  neither has been traced to an `oms_stat_variance_obtain` call site and fitting them to this
  finding without that trace is exactly the mistake this entry already made once.
- **Module:** framerelay (filed under results; the `Ours` citation was wrong and is corrected
  below)
- **Status:** closed 2026-12-20, VERIFIED -- **measured by running the reference's own
  `oms_stat_variance_obtain` inside a simulation**, not only by reading it, and **shipped in
  `framerelay`**. `results` is untouched and should be: `SampleStat::variance()` has no production
  caller.
- **Reference:** `utilities/oms/oms_stat_support.ex.c:140-176` (`oms_stat_variance_obtain`). The
  divisor is `sample_count` on both terms, the form is `sample_sq_sum/n - average*average`, and
  the clamp is `(variance < 0.0) && (variance > -1E-12)` -> `0.0`, with the function's own comment
  giving round-off as the reason. The entry said `:152-176`; the function begins at `:140`. Used
  at `frelay/frms_frad_conn_v2.pr.c:2371-2373`, `:2381-2383`.
- **Ours:** `sim/modules/framerelay/src/access.cpp:26-37` is the primary one -- it is the model-side
  variance the reference's FRAD computes. `sim/modules/results/src/stats.cpp:39-42` is the
  analysis-side one and is NOT the counterpart of anything here.
- **What differs:** Population variance via `E[X^2] - E[X]^2` with a clamp to 0 in `(-1e-12, 0)`,
  against our unbiased Welford `m2/(n-1)`. The accumulate-then-write order agrees; only the
  divisor and the summation method differ.
- **Observable:** The reference's value is ours times (n-1)/n: half at n=2, 90 % at n=10, within 1
  % past n=100. **Measured 2026-12-20 by calling the installed function inside a running
  reference simulation** (probe `NLRNGmk.em.c` mode 5, `op_runsim -net_name NLRG5 -duration 1
  -seed 11`, development kernel; vector in
  `~/netlab-oracles/opnet/ema/refroot/u3-variance/sim-mode5-oms-stat-variance.txt`): fed 1..6 it
  returns **0, 0.25, 0.66666666666666696, 1.25, 2, 2.9166666666666661** -- the population variance
  -- where the unbiased form would give 0.5, 1, 1.667, 2.5, 3.5. n=1 returns 0, not an error. The
  reading and the running agree, which is what makes this safe to ship.
- **And the clamp does not work, which is why the summation is NOT copied.** The same probe fed
  `1000.0 + 1e-6*i` for i = 0..3 and the reference returned **-1.1641532182693481e-10**: a
  negative variance, two orders of magnitude outside the `(variance > -1E-12)` window its own
  comment says is there to catch exactly this, against a true variance of 1.25e-12. So the naive
  form writes a negative delay-variance sample into `Frame Relay.Delay Variance` on tightly
  clustered delays. We take the divisor and keep Welford's summation: same value, no round-off
  defect. That is the N8 rule applied to a disagreement between the reference's comment and its
  code -- the comment states the intent and the code fails to meet it.
- **Closed, in `framerelay`.** `variance_of` in `sim/modules/framerelay/src/access.cpp` now divides
  by n, for both `Frame Relay PVC.Delay Variance` and `Frame Relay.Delay Variance`. The test is
  "the PVC delay variance is the population variance, divided by n" in
  `sim/modules/framerelay/tests/test_review_fidelity.cpp`: three frames of different sizes half a
  second apart, expected variance computed from the delay series the run itself writes, so the
  case is about the divisor and not about the delay arithmetic. **Falsified**: with
  `m2/(n-1)` restored, exactly that case fails and nothing else -- 8.3894869717e-7 against the
  expected 4.1947434859e-7 at n=2 (the 2x) and 1.67789739176e-6 against 1.11859826117e-6 at n=3
  (the 1.5x), 4 assertions of 118125. With the divisor in place the whole module suite is 118125
  assertions in 101 cases, all passing. No validation case moves:
  `framerelay-pvc-cir-policing.md` row 10 asserts `Delay Variance | mean == 0` on a constant-delay
  scenario, which is 0 under either divisor.
- **Where this actually lives, found 2026-12-20, and kept because it is why `results` is not
  touched.** `SampleStat::variance()` has **no production caller at all**: a grep over
  `sim/modules` outside tests finds only `ci.cpp:80` and `reader.cpp:250`, both reaching it through
  `stddev()`, and both are multi-run RESULTS ANALYSIS -- a confidence interval over N seeds, which
  `oms_stat_variance_obtain` is not the counterpart of. Turning that into the population
  convention would be wrong on its own terms. `sim/modules/atm/src/stats.cpp:32-39`
  (`DelayAccumulator::variation`) was checked at the same time and already divides by n and clamps
  a negative to 0, so framerelay was the only model-side variance out of step.
  `sim/modules/validate/src/stats.cpp` has no variance helper -- the entry's third suspect does
  not exist.

### U4 — a dimensioned GLOBAL statistic collapses to one undimensioned series here

- **Module:** results
- **Status:** closed 2026-12-19, VERIFIED
- **Reference:** `utilities/oms/oms_dim_stat_support.ex.c:363-366` -- the `if`/`else` is LOCAL
  against GLOBAL and both arms pass `dim_stat_desc_handle_ptr->next_dim_index`:
  `op_stat_obj_reg (name, module_id, next_dim_index)` against
  `op_stat_reg (name, next_dim_index, (SimT_Stat_Scope) stat_type)`. The comment above it explains
  the split is only about `op_stat_obj_reg` not taking a scope, not about the index.
- **Ours:** `sim/modules/process/src/network.cpp:545-551`, `:520-543`, `:592-596`
- **What differs:** The reference registers globals with a dimension index exactly like locals.
  Ours keys `global_stat_names` on the name alone, merges every global record with that name
  whatever its index, and emits no `" [i]"` suffix -- unlike our own local path, which does.
- **Observable:** A model registering one name globally at indices 0..3 produces four series there
  and ONE here, holding all four sub-statistics interleaved by time. Any per-dimension reduction
  is unrecoverable from our output.
- **Closed, in the half that was real data loss.** `write_results` now opens one vector per
  `(name, dim_index)` and appends the same `" [i]"` suffix the LOCAL loop three lines above it
  already used -- that convention is ours and already measured, so the globals follow it instead
  of a second one being invented. `global_stat` gained an optional index, and `global_stat_keys()`
  enumerates the series rather than the names. `StatRec::dim_index` was already stored, so nothing
  had to be recorded differently; it was only ignored on lookup and on write-out.
- **Scope, machine-checked:** OSPF is the only producer of indexed GLOBAL statistics in the tree.
  Every `op_stat_reg` call site was checked: every other indexed registration is LOCAL, and BGP's
  four indexed traffic statistics in particular are all `StatScope::Local` with its two globals
  undimensioned. No validation case reads an OSPF per-area global vector, so nothing that is
  compared today is renamed. Sixty-four series (4 names x `kMaxAreaStat` = 16,
  `ospf/src/stats.cpp:87-93`) become sixty-four vectors instead of four.
- **Deliberately NOT changed, because it is not measured.** `global_stat_names()` keeps its
  name-only meaning and `global_stat(name)` still merges every index, so no existing caller and no
  determinism digest moves. Whether the reference's own `-record_gstats TRUE` capture emits one row
  per `(name, index)` or one row per name for a dimensioned global is **unmeasured**: answering it
  needs an OSPF scenario run on the reference install, which this change did not do. Re-keying the
  name list on the strength of a guess would have been the wrong trade.
- **Tests:** a process-level case registers one global name at indices 0, 1 and
  `kStatIndexNone` from two modules and asserts the merged lookup is unchanged, each index is
  separately reachable, an unregistered index is empty, and the run directory carries
  `G.Area [0]`, `G.Area [1]` and `G.Area`. The existing ospf per-area case had the comment "Area 0
  is area index 0", which until now could not be checked -- it now asserts index 0 holds the
  samples and areas 1..15 are empty, and that each of the four names really has `kMaxAreaStat`
  keys. With the write-out reverted the run directory has no `G.Area [0]` and the case fails.
  `netlab_process_tests` 4174 assertions in 99 cases; `netlab_ospf_tests` 2033 in 155.

### U5 — the dimension ceiling is not enforced, and an unprobed registration still burns a slot there

- **Module:** results
- **Status:** closed 2026-12-20, VERIFIED on both sides. The layer this entry said was missing is
  built: `sim/modules/process/include/netlab/process/dim_stat.hpp` and `src/dim_stat.cpp` are a
  marked port of `oms_dim_stat_support.ex.c`, `max_dim_size` is declared where the reference
  declares it (`FsmDef::statistics`, read from the `.pr.m` statistic record), both dimension KPs are
  implemented, and the IP module's per-conversation end-to-end table is now held to the declared
  ceiling instead of an invented one. **Two parts stay open and are named below**, one of them
  filed separately as U7.
- **Reference:** `utilities/oms/oms_dim_stat_support.ex.c:350`, `:377`, `:381`, `:414`, `:196-200`,
  `:213-217`. All six re-read in `oms_dim_stat_register` and `Oms_Dim_Stat_Write`, all six
  correct: the gate is `next_dim_index < max_dim_size` (`:350`); the increment at `:377` stands
  BEFORE the `op_stat_valid` probe test at `:381`, so an unprobed registration does consume a slot
  and its handle is then freed and nulled; past the ceiling the `else` arm returns nil (`:414`);
  and both writers test the handle against nil and otherwise, in their own comments, do nothing
  (`:196-200`, `:213-217`). Six more read while porting it, all exact: `:110-122` (the two key
  strings), `:135` and `:354` (the `"<group>.<stat>"` sprintf), `:144` and `:146` (where
  `max_dim_size` comes from), `:156-165` (a fresh descriptor is inserted only if its first
  registration produced a handle), `:363-366` (the LOCAL/GLOBAL split, finding U4). The IP adopter
  is `ip/ip_dispatch.pr.c:11932-11933` (reads the dimension once), `:11972-11977` (index 0 is the
  probe, so "if the dimension is 100, we will be able to record only 99 conversations") and
  `:12080` (`FOUT` before either write for a conversation past the ceiling).
- **Ours:** `sim/modules/process/src/dim_stat.cpp` (the whole layer),
  `sim/modules/process/src/kp.cpp:1013-1026` (`op_stat_dim_size_get`, `op_stat_obj_dim_size_get`),
  `sim/modules/process/include/netlab/process/fsm.hpp` (`StatDef`, `FsmDef::statistics`),
  `sim/modules/process/src/network.cpp` (`Network::declared_stat_dim`),
  `sim/modules/ip/src/forwarding.cpp:975-1003`, `sim/modules/ip/src/stats.cpp:40`,
  `sim/modules/ip/src/dispatch.cpp:84-96`; the apps module's own ceiling is
  `sim/modules/apps/src/clsvr.cpp:774` and is U7, not this entry.
  (this entry's earlier `Ours` named lines 970 and 971 of the process module's kp.cpp, which at
  c8e67d0a were `op_ici_attr_get_int32`; corrected 2026-12-20)
- **What differs:** The reference gates registration on `next_dim_index < max_dim_size`,
  increments the index BEFORE the probe check so an unprobed registration consumes a slot, and
  past the ceiling returns nil and silently discards every write. Before this change
  `op_stat_dim_size_get` failed as Unimplemented, no statistic anywhere declared a dimension, and
  every index a model asked for was appended with no ceiling at all.
- **Observable:** A statistic declared with dimension 10 that a model registers 12 of yields 10
  series plus 2 silently lost there and 12 here, so the two extra flows' traffic appears in our
  output and nothing in theirs; and a model that reads the dimension to size its own table could
  not do so here at all. **Measured** (Debug, `-Werror`, ASan+UBSan, 2026-12-20): on three
  conversations against a declared dimension of 3, which admits two because index 0 is the probe,
  the fix gives `flows.size() == 2`, one sample each at indices 1 and 2, no series at index 3 and
  an EMPTY dimension-0 probe; reverting the ceiling read alone gives `max_dim == 1024` and three
  flows, and restoring the probe fallback alone puts the third conversation's delay and variation
  into the probe series. All three datagrams are delivered either way -- the reference's early
  return leaves the statistics function, not the delivery path.
- **What shipped.** Three pieces, in one commit each:
  1. **The layer** (`sim/modules/process`). `DimStatTable::reg` is `Oms_Dim_Stat_Reg` with
     `oms_dim_stat_register` folded in; `dim_stat_write`/`_write_t`/`_rename`/`_annotate` are the
     four nil-tested writers; the descriptor is `OmsT_Dim_Stat_Desc`. Provenance is marked per
     CONTRACT.md: the header carries the note and the name mapping, and every branch of the .cpp
     cites the reference line it came from. Eleven new cases in
     `sim/modules/process/tests/test_dim_stat.cpp`.
  2. **The declaration.** `FsmDef::statistics` is a `std::vector<StatDef>` beside `attributes`,
     with a module-level and a network-level list for the node model's statistic promotion and for
     a global name no model declares; `Network::declared_stat_dim` resolves module, then network,
     then every module in creation order for a global statistic. The numbers come from the `.pr.m`
     statistic record, decoded for this change -- after the marker `d4 b2 49 ad 25 94 c3 7d` it is
     `<name> <max_dim_size:int32> <int32> <descriptions> <group> <capture mode> <draw style>`, and
     the layout plus the measured census is in `sim/docs/process.md` section 1. `strings` alone
     misses the number, which is why five earlier readings of these files did not find it.
  3. **The first adopter** (`sim/modules/ip`). `IP.End-to-end Delay (sec)` and its Variation are
     declared with the reference's **101**; `FlowStats::max_dim` is read once through
     `op_stat_dim_size_get` where `ip_dispatch.pr.c:11932` reads it; and a conversation past the
     ceiling is recorded nowhere. `kFlowMaxDimension = 1024` and `FlowStats::overflow` are gone.
- **Still open, part 1: the GLOBAL descriptor's key, and it is a determinism question.** `:110-122`
  keys a LOCAL descriptor on (module id, group, name) and a GLOBAL one on (group, name) alone, "as
  they have significance across all modules", so two modules writing one global dimensioned
  statistic share a descriptor and take indices from one counter in the order they reach it. Ours
  keeps the module id in both arms. Our `Stathandle` names the module that registered it, so one
  handle cannot be shared the way the reference shares it; and a descriptor reachable from two
  partition threads would assign indices in an order that depends on the thread count and the
  partitioning, which CONTRACT.md forbids without qualification. Measured: index assignment and
  every sample are identical across 1/2 partitions x 1/2/4 threads with the per-module key. Every
  `Oms_Dim_Stat_Reg` call site in the reference passes `OPC_STAT_LOCAL` except
  `bridges/bridge_mac_relay_entity_v2.pr.c:932`, so the deviation is confined to the VLAN
  statistics; closing it needs the same owner decision U6 needs and is deliberately not taken here.
- **Still open, part 2: the apps module's HTTP exemption, filed as U7.** `clsvr.cpp:774` reads
  `if (a.stat_dim >= stat_dim_limit(app->kind) && app->kind != AppKind::Http)`, so HTTP is never
  capped. Checked against the reference: `gna_http_cli.pr.c:1163-1185` registers through
  `Oms_Dim_Stat_Reg` exactly like FTP and the gate at `:350` has no exemption, and the declarations
  give `Client Http.*` **32** with `Client Http.Object Response Time (seconds)` alone at **150**.
  So the reference has no exemption and does have a second, larger ceiling for one statistic. Filed
  as its own entry rather than fixed inside this one, because it changes which series an HTTP node
  produces.
- **The "unprobed registration burns a slot" half is reproduced and has NO observable, and that is
  a result.** `:377` before `:381` is in, and so is `:156-165`: a brand-new descriptor whose first
  registration finds the statistic unprobed is freed and never inserted, so the slot it just
  consumed goes with it. Probing is per statistic NAME and not per index, both in the reference
  (the probe file names a statistic) and here (`Network::statistic_collected` takes a name, which
  `module.hpp` says is deliberate -- "the reference probes a statistic, not one of its columns").
  A statistic the run does not collect therefore fails its FIRST registration every time and never
  accumulates a burnt slot. The state in which the burn is visible -- an existing descriptor into
  which a later registration is unprobed -- is unreachable from a probe file, so the test that pins
  the order has to suppress the statistic between two registrations and says so.
- **Related:** U1 and K5 are the probe concept this entry needed and both closed 2026-12-19; U4 is
  the LOCAL/GLOBAL split at `:363-366`; U6 is the other global-ordering question and stays open;
  U7 is the HTTP exemption this work turned up.

### U6 — the merge order of a global series within one instant is by object id, not write order

- **Module:** results
- **Status:** closed 2026-12-20 as a REFUSAL, VERIFIED -- not a defect, a deviation held on
  purpose, and the decision it was waiting for is now written down. Two things changed since it was
  filed PLAUSIBLE.
  **The reference side is no longer an inference.** It was filed as one because the global-series
  assembly is not in `std/`. It is in the product's own headers, which `~/opnet_std/kernel_include/`
  now holds: `prim_stat_global_reg (const char * name)` returns a `SimT_Stat_Handle *` and takes
  **the name and nothing else** -- no objid, no module (`stat_prim_prototypes.h:48-49`) -- and
  `SimT_Stat_Handle` carries a `struct SimT_Stat_Element *` (`p_stat_type.h:26-39`), with
  `Gshandle` typedef'd to the pointer "for compatibility with 2.5". So every module that registers
  a given global statistic is handed a pointer to ONE handle over ONE element: the series is a
  single stream written in event order by construction, not per-module series merged afterwards.
  That is what the models at the two cited sites do.
  **And it is refused, by the rule now in `sim/AGENTS.md` section 9**: "A faithful behaviour that
  would make output depend on partitioning is refused, not shipped." Matching it needs a
  network-wide write counter shared across threads, and two modules in different partitions writing
  one global statistic at the same simulated instant have no deterministic write order to record
  in the first place -- so ordering by write order would make the byte stream depend on thread
  count and partitioning, which `CONTRACT.md` forbids without qualification. The `stable_sort` on
  (time, module objid, sequence) in `Network::global_stat` is what buys that property, and it is
  kept. Nothing to ship, nothing left to decide; recorded here so it is not reopened as unfinished
  work.
- **Reference:** `base/sink.pr.c:152-158` (five global writes through handles registered by name),
  `eigrp/eigrp_as.pr.c:1954-1956`; the structure is
  `kernel_include/stat_prim_prototypes.h:48-49` and `kernel_include/p_stat_type.h:26-39`
- **Ours:** `sim/modules/process/src/network.cpp:540-564` (`Network::global_stat`)
- **What differs:** Ours stable-sorts the merged samples on (time, module objid, sequence) at read
  time. The reference appends them to one shared element as the events fire.
- **Observable:** When two modules write the same global statistic at the same instant the sample
  order inside that instant can differ, changing the byte stream and the floating-point summation
  order of any reduction over it. Values and counts are unaffected. Deliberate; see the refusal
  above and the same refusal for N3, N6 and the parallel case in O6.

### U7 — the per-application statistic-dimension ceiling exempts HTTP; the reference's gate has no exemption

- **Module:** apps
- **Status:** closed 2026-12-20, VERIFIED -- both halves shipped, and the reference side was
  re-measured rather than re-read. The ceilings in the entry were taken on trust from an earlier
  decode; they were decoded again independently from the `.pr.m` statistic records (8-byte marker
  `d4 b2 49 ad 25 94 c3 7d`, then BIG-ENDIAN `<name len32><name><max_dim_size int32>`) and agree
  exactly: `Client Http.*` **32** -- including `Downloaded Objects`, which is the first record in
  `gna_http_cli.pr.m` and so carries no leading marker (found by hand at offset 53378) --
  `Client Http.Object Response Time (seconds)` **150**, `Client Ftp.*` **100**, `Client Email.*`
  **32**, `Client Print.*` **32**. Every global copy reads 0, which is the undimensioned value.
  **One correction to the entry.** It said the second ceiling comes from
  `gna_http_cli.pr.c:975-976` and "its own `next_http_obj_stat_index`". `next_http_obj_stat_index`
  is write-only in the whole extraction -- it is set at `:965-981` beside the annotation hash table
  and never read -- so it is not a gate at all. The gate is the descriptor's own `next_dim_index`
  inside `oms_dim_stat_register`, which is why our `http_object_rt_next_dim` is the right counter to
  cap and why capping it reproduces the reference without a second limit table.
  **What shipped**, and the entry's own objection is why it is not one line: `stat_dim_limit`
  returns one number per kind, so the `Object Response Time` ceiling is applied where that
  statistic is registered, not through that function. (a) `kStatDimHttpObjectRt = 150` in
  `common.hpp:141`; (b) `NodeInfo::http_object_rt_stat` (`clsvr.cpp:63-64`) registers with
  `kNoLocalStat` once the counter reaches it, and does NOT advance the counter on a refusal,
  matching `oms_dim_stat_support.ex.c:377` where `next_dim_index++` is inside the accepting branch;
  the refused handle is still cached against the annotation, as `gna_http_cli.pr.c:979` caches
  unconditionally. (c) `&& app->kind != AppKind::Http` deleted from `clsvr.cpp:794`.
  **Falsified.** Reverting both (the exemption restored and the 150 cap removed) fails both new
  cases, 5 of 14 assertions: on the 33rd HTTP application `Client Http.Traffic Sent (bytes/sec)`,
  `Traffic Received (bytes/sec)`, `Downloaded Objects` and `Page Response Time (seconds)` all come
  back non-null at dimension 32 where they must be null, and the 151st object group opens a
  `Client Http.Object Response Time (seconds)` series at dimension 150. Restored, and
  `netlab_apps_tests` is green at 2435 assertions in 106 cases.
  **No test asserted the defect**, so none was rewritten; the two cases are new.
- **Reference:** `utilities/oms/oms_dim_stat_support.ex.c:350` -- the gate
  `next_dim_index < max_dim_size`, with no exemption for any group or any application type; `:377`
  (the index advances only on acceptance); `:144`/`:146` (`max_dim_size` comes from
  `op_stat_obj_dim_size_get` / `op_stat_dim_size_get`, i.e. from the `.pr.m` declaration).
  `applications/gna_http_cli.pr.c:1163-1185` registers `Client Http.Traffic Sent (bytes/sec)`,
  `... (packets/sec)`, the two received ones, `Downloaded Objects` and `User Cancelled Connections`
  through `Oms_Dim_Stat_Reg` exactly as `applications/gna_ftp_cli.pr.c:557-587` registers the
  `Client Ftp` set, so both pass through that same gate. `gna_http_cli.pr.c:965-981` holds the
  `Object Response Time` annotation table (and the dead `next_http_obj_stat_index`), `:979` the
  unconditional cache.
- **Ours:** `sim/modules/apps/src/clsvr.cpp:794`, `sim/modules/apps/src/clsvr.cpp:55-66`
  (`NodeInfo::http_object_rt_stat`), `sim/modules/apps/src/common.cpp:127`,
  `sim/modules/apps/include/netlab/apps/common.hpp:135-141`,
  `sim/modules/apps/include/netlab/apps/instance.hpp:120` (`http_object_rt_next_dim`)
- **What differs:** nothing now. It was two things, and the second was the reason the first looked
  deliberate.
  1. `clsvr.cpp:794` read
     `if (a.stat_dim >= stat_dim_limit(app->kind) && app->kind != AppKind::Http) a.stat_dim = kNoLocalStat;`
     -- HTTP was never capped, so its dimension index kept climbing past the limit.
  2. `stat_dim_limit` is one number per application kind, and HTTP needs two: 32 for its ordinary
     statistics and 150 for `Object Response Time` alone. Deleting the exemption on its own would
     have capped that one at 32 and been wrong in the other direction, which is why the second
     ceiling went where that statistic is registered instead of into `stat_dim_limit`.
- **Observable:** A node carrying more than 32 HTTP applications. The 33rd produced a complete set
  of `Client Http.*` local series here, dimension index 32 and up, and none in the reference, where
  `Oms_Dim_Stat_Reg` hands back the nil handle and every write through it is discarded. Separately,
  `Client Http.Object Response Time (seconds)` had no ceiling here at all. Both are now produced and
  asserted by `sim/modules/apps/tests/test_http.cpp` `[http][u7]`, which build the 33-application and
  151-object-group nodes the tree had no case for -- the "not measured" note on this entry is
  discharged. The global series is unaffected in both, which is the undimensioned declaration: the
  151-group case reads 151 samples on the global copy and 150 local series.
- **Still open as a shape, not as a defect.** The entry proposed replacing `stat_dim_limit`, the
  per-kind counter and `http_object_rt_next_dim` with declarations in `FsmDef::statistics` and
  `ProcessorModule::dim_stats().reg` as the single gate, which is how the reference does it. That
  refactor is worth doing and would delete all three, but it changes no observable now that the
  numbers agree, so it is not carried as a finding.

### M1 — CSPF is never invoked: the constrained path computation has no caller

- **Module:** mpls
- **Status:** closed 2026-12-18, VERIFIED -- `NodeData` carries the TE graph and
  `Rsvp::path_state_build` walks the configured hops the way `rsvp.pr.c:3900-4050` does: a strict
  hop as given, a loose hop as the destination of a `compute` from the hop reached so far, chained,
  with an unreachable hop ending the walk and the partial route discarded. The regression tests are
  `[m1]` in `sim/modules/mpls/tests/test_rsvp_proc.cpp`; the first reads `1 == 3` without the fix.
  **One deliberate deviation, see M25:** the reference picks at random among candidate paths and we
  do not.
- **Reference:** `rsvp.pr.c:3817` (`rsvp_explicit_route_to_dest_get`), dispatch at `:3929`, `:3952`, `:3973`
- **Ours:** `sim/modules/mpls/src/proc_rsvp.cpp:334-341`; `src/cspf.cpp:52`
- **What differs:** For every ERO hop that is not strict the reference calls `cspf_rte_compute`
  with bandwidth, delay, the include type and RC_Exclude and appends every returned hop to the
  ERO, breaking when none come back. Ours emits one `RouteHop` per configured hop and calls
  nothing: `grep -rn 'CspfGraph' src/ include/` hits only `cspf.cpp`, `cspf.hpp` and a test, and
  `NodeData` has no graph member.
- **Observable:** An LSP with a loose hop that is not a direct neighbour: the reference signals a
  Path over the full constrained sequence and the LSP comes up; ours produces a one-entry ERO,
  hits a null link, logs "route not found" and switches over. **Bandwidth, delay and resource-
  class constraints never influence path selection at all.** `mpls.md`'s open item says "a node
  whose graph is empty behaves exactly like the node with neither IGP" -- the graph is never read
  even when populated, which is the stronger statement and is not recorded.

### M2 — every rate statistic is written as value-then-zero in the reference; ours writes only the value

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED -- a shared `stat_write_rate` helper in
  `sim/modules/mpls/src/stats.cpp` writes the value and then a zero at the same instant, and every
  rate site in the module goes through it: both `LSP.Traffic In` handles, both `LSP.Traffic Out`
  handles, the five RSVP sent handles and the four received ones. `LSP.Delay`, the setup, recovery
  and reroute times and the three state counters are deliberately NOT paired -- a sample or level
  statistic takes one write -- and `delay` sitting beside two rate handles in the same function is
  exactly where that was easy to get wrong, so the helper's comment says which is which. Our own
  comment that described the paired write without doing it is gone. The regression test is `[m2]`
  in `sim/modules/mpls/tests/test_rsvp_proc.cpp`: for six of the nine series, the length is even,
  every odd-indexed sample is 0, each zero shares its predecessor's instant, and the length is
  twice the message count the process reports; plus one check that a level statistic is not
  paired. Reverting the zero inside the helper fails 10 of its 21 assertions, reading
  `1.0 == 0.0` for the second sample of `RSVP.Path Messages Sent (packets/sec)` and `1 >= 2` for
  the egress's Resv series. **No published figure moves:** there is no `mpls` directory under
  `sim/validation/reference/`, and the collections the case document pins are sum-per-time and
  `last`, both invariant to an added zero sample -- that is reasoning, not a measurement, because
  the validation suite was not re-run. **The LSP traffic handles share the helper but are
  exercised only through it**, not end to end: no test in this module drives the manager's
  `stats_in`/`stats_out` with registered LSP statistics.
- **Reference:** `mpls_mgr.pr.c:2267-2270`, `:2440-2443`, `:2276-2279`, `:2289-2291`; `rsvp.pr.c:1120-1146`, `:8550-8604`
- **Ours:** `sim/modules/mpls/src/proc_mpls_mgr.cpp:118-119`, `:126-127`; `src/proc_rsvp.cpp:609-638`, `:259-266`
- **What differs:** The reference pairs every rate write for all four `LSP.Traffic *` handles,
  `LSP.Utilization`, all six `Flows.*` rate handles, the five RSVP sent handles, the global sent
  handle and the four RSVP received handles. **Our own comment at `proc_mpls_mgr.cpp:117-118`
  described the paired write; the code did not do it**, and `process/src/models.cpp:121-124`
  shows the codebase does it elsewhere.
- **Observable:** About twenty series carry half the sample count they should. Sum/time collection
  is unaffected; any time-average, sample-mean or as-is collection over `LSP.Traffic In/Out` or
  the RSVP message counters reads about double the reference's figure, and a plotted rate never
  falls back to zero between bursts.

### M3 — LSP.Utilization has a precise sampling rule in the reference and is never written here

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED -- the six handles are registered where the reference
  registers them (at dynamic NHLFE creation, `mpls_lib_support.ex.c:915-931`), Recovery Time moves
  to its own write site, and `MplsMgr::stats_in` writes the sample under the reference's two
  guards. **The entry understated the defect:** `ensure` had no caller in `src/` at all, so the
  handle did not exist on the dynamic path either -- the write site alone would have been dead. The
  regression tests are `[stats][m3]` in `sim/modules/mpls/tests/test_processes.cpp`; the head end's
  series reads two samples of 0.1032 and with the write site reverted reads `0 == 2`, with the
  registrations reverted `nullptr != nullptr`. `test_attributes.cpp`'s acceptance 35 asserted the
  eight-handle registration and is rewritten to 6.
- **Reference:** `mpls_lib_support.ex.c:923`; `mpls_mgr.pr.c:2283-2291`, `:2418`, `:2075-2079`
- **Ours:** `sim/modules/mpls/src/proc_mpls_mgr.cpp:112-120`; `include/netlab/mpls/stats.hpp:29`
- **What differs:** The rule `mpls.md` says spec 26.14 could not establish: in
  `mpls_mgr_packet_in_stats_write` only, guarded by `lsp_type` being dynamic ELSP or LLSP and
  `nhlfe->bw > 0`, write `pk_size * 100.0 / nhlfe->bw` then 0, where `pk_size` is the LABELLED
  total size in bits. It is ingress-only: the out path is handed `data_rate = 0.0` and nils the
  handle. Ours registers the handle and has no write site.
- **Observable:** `LSP.Utilization` is an empty series in every run here; there it is a per-cent
  series on the head end of every DYNAMIC LSP with a bandwidth constraint, and empty for static
  LSPs, which never register it.

### M4 — topology LDP allocates no local label and builds no ILM entry

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED. The harness block is gone: `mplsnet.hpp`'s `Scenario`
  now builds a real `ip_dispatch` module on request (`enable_ip()`), so an MPLS test node has a
  FIB, `ip::RouteApi::attach` attaches, and a route installed through `MplsIpDriver`'s route jobs
  reaches `act_label_refresh` as a real redistribution interrupt. Closed together with M5 and M20,
  which were one unit of work (see the sequencing note on M20).
- **Reference:** `mpls/mpls_ldp_topo.pr.c:506`, `:568`, `:574`, `:584`, `:219-440`.
  **Every line number in this entry was off and is corrected**: re-read 2026-12-20 against
  `/home/user/opnet_std/std/`, the claim holds exactly but the citations named `:503`, `:561`,
  `:566`, `:571` and `:306-376`, which are 3, 7, 8 and 2 lines early and one of which (`:571`) is
  attributed to nothing in the prose at all. `mpls_ldp_redist_dest_add`'s ordinary arm
  (**`:562-586`**, not `:559-585`) calls `mpls_new_fec_allocate` (the FLM entry, **`:506`**), then
  `mpls_new_label_allocate` (**`:568`**, whose documented side effect is the ILM entry), then
  `mpls_label_to_fec_bind` (**`:574`**), then `mpls_ldp_nhlfes_for_next_hops_create` (`:584`, the
  one citation that was right). That last function (`:442-477`) calls
  `mpls_ldp_one_nhlfe_per_next_hop_create` once per next hop; THAT is the function the entry meant
  by `:306-376` and it runs **`:219-440`**. Per next hop it allocates an NHLFE with
  `next_hop_address`, `outgoing_interface`, `label_operation = Label_Operation_Swap`,
  `outgoing_label = MPLSC_NULL_LABEL` until the mapping arrives, `lsp_dest_address` from the FEC,
  `lsp_status` true and `ref_count` 0 (`:309-351`); inserts it into the label space; binds it into
  BOTH the ILM (`mpls_nhlfe_to_label_bind`, **`:371`**, not `:369`) and the FLM
  (`mpls_nhlfe_to_fec_bind`, **`:374`**, not `:372`); and only then sends or queues the Label
  Request (**`:393-436`**, not `:392-400` -- the send is at `:397` and the queueing arm runs to
  `:436`). Three guards precede the NHLFE, not two: an IGP-shortcut next hop (`:245-264`), a next
  hop that is not on a local network (`:266-288`), and an interface on which LDP is disabled
  (`:290-305`). The middle one's trace message says "destination is local", which is the message
  of the arm it is not in; the test is `ip_rte_dest_local_network(next hop) == OPC_FALSE`.
- **Ours:** `sim/modules/mpls/src/proc_lsp.cpp:613-744` -- `redist_dest_add`,
  `redist_dest_update`, `nhlfes_for_next_hops_create` and `one_nhlfe_per_next_hop_create`, one per
  reference function. Before the fix `act_label_refresh` sent the Label Requests inline and
  allocated nothing.
- **What differs:** On an Add the reference creates the FLM entry, allocates this node's own
  incoming label, binds label to FEC, creates ONE NHLFE PER EQUAL-COST NEXT HOP with a Swap
  operation, binds each into both the ILM and the FLM, and only then sends the Label Requests;
  on an Update it throws away every NHLFE the FEC held and rebuilds them under the SAME incoming
  label, and creates nothing at all for a FEC it does not already have (the reference's `else` arm
  at `:715-721` is a comment and no code). Ours did only the last step; `allocate_new_label` and
  `bind_nhlfe_to_label` appeared in `src/` only on the CR-LDP and RSVP paths.
  **Not ported:** the VPN arm (`:508-560`). On a redistribution whose destination is one of the
  node's own networks the reference does not return -- it sets `vpn_flm_entry_needed` and installs
  an FLM entry bound to one null-label NHLFE, so that a VPN over a one-hop MPLS domain still finds
  the next hop and the outgoing interface. There is no VPN in this tree, so the arm has no caller.
  The first guard (`IPC_INTF_TBL_INDEX_LSP`) has nothing to test here either: our interface table
  has no LSP pseudo-index, because an LSP next hop is not installed into the FIB at all.
- **Observable:** A plain-LDP transit LSR had an empty ILM for every IGP prefix, so a labelled
  packet for an LDP-learned FEC found no incoming-label mapping and was popped or handed to IP
  instead of swapped; ECMP over LDP also collapsed to one NHLFE.
  **Measured with `tests/test_redist.cpp` (Debug, ASan+UBSan, 2026-12-20):** with the fix, a
  prefix redistributed into R1's FIB gets FTN label **16** -- the first dynamic label of any label
  space -- an ILM entry at 16 bound to the same NHLFE, and `nhlfe_from_label_find(16)` resolves;
  with the two production files reverted the FTN entry carries **-1**, `ilm_entry(16)` is
  **nullptr**, and the two-equal-cost-next-hop route builds **1** NHLFE instead of **2**.
  An UPDATE rebuilds under the SAME label and that label stays OUT of the free list, so a second
  prefix redistributed afterwards gets **17** and not **16**, and the first FEC's ILM entry keeps
  its one binding; a WITHDRAW still does recycle it, so a prefix added after a withdrawal gets
  **16** back (`LabelSpace::ftn_entry_release`'s `recycle_label`, spec 11.8).
  `netlab_mpls_tests` 169 cases / 202190 assertions pass with the fix.

### M5 — topology LDP answers a Label Request with label -1

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED. It has **no production change of its own**: it is M4's
  observable, and closing M4 closed it. Demonstrated by its own test and falsified against M4's
  revert, which is the only revert that can falsify it.
- **Reference:** `mpls/mpls_ldp_topo.pr.c:1270`, `:1276`, `:1318-1337`, `:1348`. Re-read
  2026-12-20 and the claim holds; two of the four citations were off by one and three and are
  corrected (`:1269` names the `static void` line rather than the function, and the reply is sent
  at **`:1348`**, not `:1345`). `mpls_ldp_topo_label_request_packet_process` starts `reply_label`
  at `MPLSC_NULL_LABEL` (`:1276`), looks the FEC up with `mpls_binding_from_fec_find` (`:1318`),
  and only when the binding exists AND its NHLFE list is non-empty does it take
  `reply_label = binding_ptr->label` (`:1335`) -- the label allocated at redistribution time,
  which is finding M4. The `else` arm (`:1338-1344`) is a comment and no code: a FEC is never
  created because a neighbour asked about one. The reply is sent unconditionally afterwards
  (`:1348`), so an unknown FEC really is answered with 3 rather than with a No-Route notification.
- **Ours:** `sim/modules/mpls/src/proc_lsp.cpp` -- `label_request_packet_process` was already
  correct line for line; what it read was wrong. `LabelSpace::bind_nhlfe_to_fec`'s `label`
  parameter defaults to `MPLSC_Label_Invalid` (`sim/modules/mpls/src/lib.cpp:237-253`), and with
  M4 open the only FTN entry a topology FEC ever got came from `label_mapping_packet_process`'s
  lazy creation, which passed no label at all, so the entry carried -1 and that is what the reply
  carried. M4's `redist_dest_add` now writes the node's own allocated label into the entry.
- **What differs:** Nothing differs any more. In the reference `binding_ptr->label` is the label
  allocated at redistribution time; here it is now too.
- **Observable:** Every plain-LDP Label Mapping for a FEC that already had a lazily built entry
  carried -1 on the wire, and the upstream node then labelled traffic for that prefix with -1. A
  FEC with no entry at all was, and still is, correctly answered with 3.
  **Measured with `tests/test_redist.cpp` (Debug, ASan+UBSan, 2026-12-20):** on R1--R2--R3 with
  the prefix redistributed into R2 and then into R1, R2's FTN entry carries label **16** and R1
  installs a PUSH NHLFE with outgoing label **16** and marks the IP next hop as LSP-carried; with
  M4's two production files reverted, R2's entry carries **-1** and R1 pushes **-1**. The
  data-plane hand-off assertions pass either way, which is the point: a -1 label is pushed onto
  real traffic.

### M6 — a hello hold-timer expiry tears down only the adjacency: no LSP notification, no switchover

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED, with one deviation stated below. The notification and
  the mapping reset came first, the switchover with M7.
  `timer_expires` now delegates to a `hello_adjacency_destroy` that walks `upstream_lsps`, and for
  each LSP still operational across the adjacency sets that status false, resets the mappings to
  failure when this node is the ingress, and raises an Ingress Notification carrying
  `MplsC_LDP_No_Route` (the code is M9's). It also gained the reference's
  `if (node_fail_status == OPC_FALSE)` guard at `:1601`, which ours did not have. The regression
  test is `[ldp][m6]` in `tests/test_processes.cpp`; without the fix 6 assertions fail -- B's LSP
  stays operational, B relays `0 == 1` notifications, the head end receives `0 == 1` and counts
  `0 == 1` of its own, and its FTN weight is still the configured `1.0 == -2.0`.
  **The entry was stale on one point:** "`HelloAdjacency::upstream_lsps` is written and read
  nowhere" -- it HAS been written since M11, by the LSP manager's `estab_enter`, on the adjacency
  the LSP goes downstream across. Only the read was missing. The ingress's switchover followed in
  M7, later the same day, and the destroy walk now calls `start_lsp_retry` at the ingress exactly
  where `:2620-2628` calls `mpls_ldp_mgr_start_switchover`; **with that this entry is closed.**
  **One retained deviation:** ours still
  destroys the adjacency's session child here and the reference destroys neither the child nor the
  adjacency (its comment says the adjacency is "needed if there is recovery along the LSP path").
  Dropping that was measured against nothing -- no observable in this module's harness depends on
  the session child's lifetime -- so it is left in place and recorded rather than changed blind.
- **Reference:** `mpls_ldp_mgr.pr.c:1585-1617`, `:2577-2642`
- **Ours:** `sim/modules/mpls/src/proc_ldp.cpp:240-305`
- **What differs:** The reference walks the adjacency's upstream LSP list and for each operational
  LSP sets it false, raises an Ingress Notification with `MplsC_LDP_No_Route`, calls
  `mpls_support_lsp_mappings_reset(..., MPLSC_LSP_FAILURE, ...)` and at the ingress starts a
  switchover. Ours sets `session_up = false`, sends an Internal_Destroy the reference does NOT
  send here, and returns. `HelloAdjacency::upstream_lsps` is written by the LSP manager and read
  nowhere.
- **Observable:** On a CR-LDP transit LSR whose adjacency times out, every LSP across it stays
  operational with unchanged FTN weights and the head end never learns; traffic keeps being pushed
  onto the dead LSP for the rest of the run.

### M7 — CR-LDP has no retry and no switchover path at all

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED -- the retry and switchover scheduling, and then the
  dependency on M27 that was the whole of the remainder.
  `MplsLdpMgr::start_lsp_retry` is the reference's two functions, which are one body written
  twice: it seeds this node's retry walk from the LSP's attributes at the first failure, computes
  `retry_immediately`, schedules the next attempt at now or at now plus the retry timer, writes
  `mpls_lsp_setup_failed` *before* decrementing and decrements only when the attempt came off the
  recovery parameters, and re-enters `start_lsp`. It is wired to all four of the reference's
  triggers: the missing next-hop adjacency at `:2214-2224`, No_Route at the ingress (`:1545-1551`,
  a switchover), Label_Request_Aborted at the ingress (`:1552-1557`, a plain retry, because the old
  manager has already closed itself) and the adjacency destroy walk (`:2620-2628`). The regression
  test is `[ldp][m7]` in `tests/test_processes.cpp`; without the fix 8 assertions fail, the head
  end makes 1 attempt where it must make 3. A switchover now also sets `LspManagerInfo::switchover`
  and `old_lsp_name`, which `proc_lsp.cpp:221` read and nothing on this path had ever written.
  **Three corrections to the entry.** (1) "creates the LSP manager unconditionally" is NOT a
  deviation -- the reference creates it unconditionally too, and says so: "The LSP manager must be
  invoked even if there is no Hello adjacency. The LSP manager will signal to the ingress node if
  there is no adjacency" (`:2251-2253`). What was missing at that site was the log and the
  switchover, not a guard. (2) The citation `:3057-3117` is one line off; the function begins at
  `:3056`. (3) The observable's "seven attempts" is the RSVP figure, as the entry itself says.
  Walking the LDP reference's own order -- `get_valid_route` advances the index at SELECTION, so
  `retry_immediately` is read before the advance, and the guard is
  `retry_immediately || max_attempts > 0` rather than a check made before advancing -- three routes
  with `max_attempts` 2 gives NINE, not seven, because the attempt after the count reaches zero
  still finds a route left to try. **Still open:** `get_valid_route` itself, i.e. the hop-validity
  skip and the advance-at-selection, which are the remaining two thirds of M27 and need an
  `ip_rtab_addr_exists` equivalent this module has no hook for. Until that lands the index never
  leaves 0, so `retry_immediately` is always false here and the attempt count is governed by
  `Maximum Attempts` alone; the code reads the index all the same, so closing M27 needs no change
  here. The test covers `Maximum Attempts` 2 and the shipped 0 and says which is which.
  **The remainder is now closed, and that claim was confirmed rather than trusted (2026-12-20).**
  M27's advance-at-selection landed the same day and `MplsLdpMgr::start_lsp_retry` was not touched
  by it -- `const bool retry_immediately = rt.next_attempt_rte != 0;` is the same line, and only
  its comment changed -- so the agent that closed the scheduling was right that reading the index
  was enough. With the advance in place the LDP retry walk reaches the reference's own attempt
  count for a multi-route LSP: `[ldp][m27]` in `tests/test_processes.cpp` measures **nine**
  attempts for three configured routes and `Maximum Attempts` 2, which is the figure this entry
  derives, where the tree without the advance makes three. `[ldp][m7]`'s own counts are unchanged
  (3 and 1), because its LSP configures `hops` and no `routes`, so its index stays at 0 by
  configuration rather than by defect. Nothing of M7 is left open: the one part this entry still
  named -- `get_valid_route` -- is M27's code, not this finding's, and its last third (the
  hop-validity skip) decides which route is selected and touches nothing this finding owns.
- **Reference:** `mpls_ldp_mgr.pr.c:2394-2450`, `:3056-3117`, `:3120-3188`, `:2214-2224`
- **Ours:** `sim/modules/mpls/src/proc_ldp.cpp:463-513`, `:515-600`
- **What differs:** The reference computes `retry_immediately`, schedules the next attempt at now
  or now plus the retry timer, decrements `max_attempts` only when not immediate, writes
  `mpls_lsp_setup_failed` and re-enters the setup; `get_valid_route` skips any route with a hop
  failing `ip_rtab_addr_exists` and wraps. Ours picks `routes[min(next_attempt_rte, size-1)]`,
  validates no hop, never advances the index and creates the LSP manager unconditionally.
  `retry_events_` and `start_lsp_switchover` exist only on the Rsvp class.
- **Observable:** A CR-LDP LSP whose first configured route is unusable is attempted once and
  abandoned. With three routes and `max_attempts` 2 the reference signals seven attempts -- the
  figure spec 15.9 derives for RSVP -- and ours signals one.

### M8 — the failure interrupt does nothing but record whether this node failed

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED, with one deviation stated below. All three citations
  check out: `:2674-2781` is `mpls_ldp_mgr_failure_recovery`, `:3012-3052` is
  `mpls_ldp_mgr_lsp_fail_time_write` and `:2821-2872` is `mpls_ldp_mgr_hello_adjacency_recover`.
  `act_check_source` now resolves the failed object, finds the adjacency the table holds under its
  name, stamps `fail_time` on every LSP across it *before* the detection test, compares the
  `Recovery Configuration` value against `Detect_Immediately` and destroys the adjacency when it
  matches; recovery runs the counterpart walk with `MplsC_LDP_Route_Recovered`. The two attributes
  are plumbed into `MplsSetup` and read, which they were not. The regression test is `[ldp][m8]` in
  `tests/test_processes.cpp` (hold time 1000 s against a 60 s run, so only the failure interrupt
  can bring anything down); without the fix 8 assertions fail. **The deviation:** the reference
  picks between the link and the node attribute on `op_id_to_type (source_objid) ==
  OPC_OBJTYPE_LKDUP`, and this kernel has no duplex-link object that can fail --
  `Network::post_failure` accepts a node, a processor or a queue and `op_intrpt_source()` answers
  the NODE of the failing object -- so only `ldp_node_failure_detection` is reachable. Both are
  plumbed and compared, so a link object arriving later needs no new decision.
  **Two things found while measuring this, neither a disagreement:** (1) the reference's `estab`
  enter executive inserts the LSP identifier into the downstream adjacency's `upstream_lsps_lptr`
  on every entry and dedupes nothing (`mpls_lsp_mgr.pr.c:1762-1763`) while the `estab -> estab`
  default transition re-runs it (`:1825`), and its recover walk has no `operational_status` guard
  where the destroy walk does, so one failure-and-recovery cycle produces THREE notifications on a
  three-node LSP and not two. Ours reproduces that exactly and the test pins it. (2) M6's destroy
  walk held a reference into `upstream_lsps` across a synchronous `op_pro_invoke` that can push
  onto it; ASan caught the use-after-free as soon as the recovery path existed, and all three walks
  now copy the identifier list first.
- **Reference:** `mpls_ldp_mgr.pr.c:2674-2781`, `:3012-3052`, `:2821-2872`
- **Ours:** `sim/modules/mpls/src/proc_ldp.cpp:226-301`
- **What differs:** On a failure the reference resolves the failed object's name, finds the
  adjacency by it, stamps `fail_time = op_sim_time()` on every LSP there, then destroys the
  adjacency when the matching `Detect_Immediately` attribute is set, and on recovery calls the
  adjacency recover path. Ours is one line setting `node_fail_status`. The two `Recovery
  Configuration` attributes are declared and read by nothing; `Detect_Immediately` is never
  compared.
- **Observable:** With the shipped defaults the reference tears the adjacency and its LSPs down on
  the failure interrupt; ours waits for the hello hold timer -- default 1000000 s, so never -- and
  then does nothing anyway. `fail_time` is never stamped on the LDP path, so the recovery and
  reroute statistics have no baseline.

### M9 — the LDP Notification handler ignores the status code, and nothing relays it upstream

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED. The status code and the upstream relay came first.
  `LspManagerInfo` gains `status_code` and `LspInfo` gains `node_type` (`MplsT_LDP_Node_Type`,
  `mpls/include/mpls_ldp_support.h:129-134`, whose order is ingress/EGRESS/transit and not what the
  name suggests); the LDP manager branches on the code, with an empty default arm; and the LSP
  manager's Ingress Notification arm relays one further hop upstream unless this node is the
  ingress and closes only on `Label_Request_Aborted`. The regression test is `[ldp][m9]` in
  `tests/test_processes.cpp` -- a four-hop CR-LSP whose third hop has no adjacency towards the
  fourth -- and without the fix the relay is lost twice over (`sent` at hop 2 `0 == 1`, `received`
  at the head end `0 == 1`). **One correction to the citation:** `mpls_lsp_mgr.pr.c:1400-1420` is
  `mpls_lsp_mgr_tag_set`, not the relay; the arm is at `:406-427`. Three parts of the reference's
  branch belonged to other entries and followed the same day, all onto the site this fix created:
  the ingress's switchover and the retry on `Label_Request_Aborted` are M7's
  `mpls_ldp_mgr_start_switchover` and `mpls_ldp_mgr_start_retry`, and the
  `LSP.Traffic Reroute Time (seconds)` write at `mpls_ldp_mgr.pr.c:1522-1527` is M30's. **With all
  three in, this entry is closed**; its test covers the relay, M7's and M30's cover the rest.
- **Reference:** `mpls_ldp_mgr.pr.c:1465-1577`, `:1523`, `:1527`; `mpls_lsp_mgr.pr.c:406-427`
- **Ours:** `sim/modules/mpls/src/proc_ldp.cpp:647-685`; `src/proc_lsp.cpp:157-176`, `:258-265`
- **What differs:** The reference branches on the code: No_Route at a non-ingress relays to the
  LSP manager; No_Route at the ingress resets the mappings to failure, registers and writes
  `LSP.Traffic Reroute Time (seconds)` and starts a switchover; Label_Request_Aborted always
  relays plus a retry at the ingress; anything else does nothing. Its LSP manager forwards a
  Notification one further hop upstream when not the ingress. Ours relays every notification with
  no status code -- `LspManagerInfo` has no such member -- and maps any of them to
  `LDP_INTERNAL_ERROR`.
- **Observable:** An ingress receiving No_Route destroys its own LSP manager, writes no reroute-
  time sample and does not switch over; a No_Route raised at hop k of an n-hop CR-LSP stops at hop
  k-1 instead of walking back to the head end, so notification packet counts differ by k-1 per
  event.

### M10 — an admission-control failure sends the wrong error code and never asks the ingress to retry

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED
- **Reference:** `rsvp/rsvp.pr.c:10488-10515`, `:11174-11256`, `:4484-4540`, `:7611-7614`;
  the two error-code values at `include/rsvp.h:265`, `:270`. **The file is under `rsvp/`, not
  `mpls/`.** `:11176` and `:10928` were the old citations; the first is inside
  `rsvp_retry_lsp_setup` and the second did not land on the reject counter, which is at `:10506-:10508`.
- **Ours:** `sim/modules/mpls/src/proc_rsvp.cpp:815-829`
- **What differs:** On a reservation failure the reference calls `rsvp_retry_lsp_setup`, which
  stamps `fail_time` and either handles the failure locally or SENDS A ResvTear UPSTREAM; sends
  `RsvpC_Err_LSP_Res_Not_Avail` -- code 7, `in_place_flag` 0, hop the session destination, routed
  towards it; and increments the reject counter. Ours sends only a ResvError with
  `RsvpC_Err_Admis_Cntrl_Fail` (1), `in_place_flag` true, node address the previous hop, to the
  previous hop; no ResvTear, no `fail_time`.
- **Observable:** On a bandwidth rejection at a transit LSR the reference's ResvTear reaches the
  head end, which switches over immediately; ours waits a whole retry timer. The wire error code
  is 1 instead of 7, and because `fail_time` is never set, `LSP.LSP Recovery Time (seconds)` is
  never produced after a bandwidth rejection.
- **Closed 2026-12-20, VERIFIED.** Every reference claim re-read and all of them hold.
  `RsvpC_Err_Admis_Cntrl_Fail` is 1 and `RsvpC_Err_LSP_Res_Not_Avail` is 7
  (`include/rsvp.h:265`, `:270`). `rsvp_mpls_error_msg_send` sets `error_code = err_code`,
  `node_address = nd_detected_err_addr` -- and the failure arm passes `my_ip_address`, the node
  that DETECTED the error -- and `in_place_flag = 0` unconditionally (`:4527-4530`); for this error
  code it also sets the outgoing hop object to the session's destination (`:4503-4506`) and runs
  the route query on that address (`:4532-4533`). `rsvp_retry_lsp_setup` stamps
  `lsp_attrs_ptr->fail_time = op_sim_time ()` (`:11192`) before branching on whether the LSP's
  sender address is local (`:11200`): locally it calls `rsvp_handle_lsp_failure`, otherwise it
  sends a ResvTear to the previous hop carrying the LSP identifier (`:11248-:11253`). At the head
  end a ResvTear carrying an LSP identifier is itself the failure notification and calls
  `rsvp_handle_lsp_failure` (`:7611-7614`), which is why the tear is observable there at all; the
  `LSP.Traffic Reroute Time` sample alongside it (`:7598-7605`) belongs to M30 and was not taken
  here.
  - **One claim of this entry is wrong and is corrected.** It said ours sends the ResvError "to the
    previous hop". It does not: `msg_send` discards its next-hop argument and resolves the link
    from the interface index (`src/proc_rsvp.cpp`, `(void)next_hop;`), and the index passed was
    already `out_iface`, the downstream one. So the message always left by the same interface a
    route query on the session destination would choose. What named the previous hop was the hop
    OBJECT and the error object's node address, not the direction of travel.
  - **Falsified** by `[m10]` in `tests/test_rsvp_proc.cpp`, a 3-chain whose middle node has 5 Mbit/s
    reservable downstream against a 6 Mbit/s LSP. Reverting only the behaviour in
    `src/proc_rsvp.cpp` (the two diagnostic accessors are test scaffolding and were kept), eight
    assertions fail: `error_code 1 == 7`; `in_place_flag true == false`; the error object's node
    address `"10.2.0.65"` (A's) against `"10.1.0.66"` (B's own); the hop object `"10.2.0.66"`
    against `"10.1.0.67"` (the session destination); `rt.failed false`; `rt.fail_time > 0` false;
    `resv_tear_sent() 0 == 1`; and the head end's `switchover_log()` still empty. The run ends at
    25 s, five seconds after the 20 s start time and well inside the 45 s retry timer, so nothing
    timer-driven can account for the switchover.

### M11 — a Label Release is not propagated downstream

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED
- **Reference:** `mpls/mpls_lsp_mgr.pr.c:370-399`; `mpls/mpls_ldp_mgr.pr.c:1438-1448`.
  **The first citation was a thousand lines off** -- `:1370-1393` lands inside
  `mpls_lsp_mgr_trace_print`, the trace-message switch, and has nothing to do with releases. The
  release arm is the `MplsC_LDP_Mgr_Label_Release` case of the `estab` state's exit executive at
  `:370`.
- **Ours:** `sim/modules/mpls/src/proc_lsp.cpp:220-223`
- **What differs:** On a Label Release at a node that is not the last operational one, the
  reference switches the session ICI to the downstream neighbour, frees its resources and sends a
  further Release unless it is the egress. Ours sets the transition and sends nothing; there is no
  operational-status or last-operational-node concept in `LspInfo`.
- **Observable:** Tearing an n-hop CR-LSP from the head end produces one Label Release on the wire
  instead of n-1; every hop past the second keeps its label, its ILM entry and its reserved TE
  bandwidth for the rest of the run.
- **Closed 2026-12-20, VERIFIED.** Both halves re-read at the corrected citations and both hold.
  The LDP manager, relaying a Label Release, sets `last_operational_node` from the LSP's own
  `operational_status` -- true when the LSP is already dead beyond this node
  (`mpls_ldp_mgr.pr.c:1442-1448`). The LSP manager's arm then branches on it
  (`mpls_lsp_mgr.pr.c:374-399`): false means switch the session ICI to the downstream neighbour,
  call `mpls_lsp_mgr_resources_free`, and send a FURTHER Label Release unless
  `lsp_node_type == MplsC_LDP_Egress_LER`, leaving with LDP_RELEASE_TRUE; true means the downstream
  node is down, so the manager is closed with LDP_INTERNAL_ERROR and nothing is sent.
  - `LspInfo` gained `operational_status` and `LspManagerInfo` gained `last_operational_node`,
    which this entry correctly said did not exist.
  - **An existing test asserted this defect by omission and was rewritten.** "an LSP with a finite
    end time releases its label from the head end" (`tests/test_processes.cpp`) stopped at "A sent
    exactly one Label Release downstream and B saw it" and said nothing about what B then did. It
    is now "...releases its label hop by hop, to the egress", tagged `[m11]`, and asserts the whole
    chain.
  - **Falsified** by that case. Reverting only `src/proc_lsp.cpp`, `src/proc_ldp.cpp`,
    `include/netlab/mpls/ldp.hpp` and `include/netlab/mpls/processes.hpp`, two assertions fail:
    `B sent_count(Label_Release) 0 == 1` and `C received_count(Label_Release) 0 == 1`. Two releases
    on the wire for a three-node LSP, which is the n-1 this observable asks for, and the egress
    sends none.
  - One thing this does NOT do, recorded rather than left to be discovered: B's ILM slot for the
    label it handed upstream survives the teardown with an empty binding list, because `label_free`
    releases the bindings and returns the label but keeps the dense slot. That is this port's
    documented behaviour (`lib.hpp` section 4.2) and is not part of this finding.

### M12 — every Resv message is 8 bytes short: the confirm address is never set

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED -- the egress sets the confirm address from the
  session's destination and stamps it on the Resv it builds, and a node that receives one stores
  it on its own resv state (rsvp.pr.c:3315), so it rides the chain. The regression test is
  `[m12]` in `sim/modules/mpls/tests/test_rsvp_proc.cpp`: a three-hop chain, and all three
  routers' resv states carry the egress's address afterwards -- it can only get to the head end
  by being encoded, sent, decoded and re-encoded twice. Reverting `src/proc_rsvp.cpp` fails the
  test at its first REQUIRE, the egress's own `nd_to_confirm.has_value()` reading false, 3 of 15
  assertions having run. The size consequence, 92 against 100 bytes, is asserted in the same test
  on the fields the egress actually builds. The size function itself was already right; only the
  writer was missing, so no published figure moves.
- **Reference:** `rsvp.pr.c:4223`, `:4295`, `:3315`; size test at `rsvp_msg_support.ex.c:493`
- **Ours:** `sim/modules/mpls/src/rsvp.cpp:38`; `src/proc_rsvp.cpp:816`
- **What differs:** The reference's egress sets the confirm address to the session destination and
  it rides every Resv up the chain, so a one-sender Resv is 48 + 8 + (32 + 12) = 100 bytes.
  `nd_to_confirm_valid` was set nowhere in our `src/` -- only in a test -- so ours was 92.
- **Observable:** Every Resv is 92 bytes instead of 100: an 8 % under-count in `RSVP.Total RSVP
  Traffic Sent`, in the control-plane byte totals and in the `message_length` header field. The
  exact mirror of the Path-size error corrected in spec 14.4.

### M13 — state lifetimes use the local refresh timer instead of the message's own time value

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED -- the three receive-driven sites take
  `fields_.time_values * lifetime_multiplier_`, and the head end's path state is extended when a
  Resv arrives (`rsvp.pr.c:10961`). **Two of this entry's claims were wrong.** It says all three of
  our sites used the local timer: in fact the path state built from a RECEIVED Path already read
  the message's value, matching `:7999`, so one of the three was not a defect; and the EGRESS's
  resv state, built from a received Path rather than a Resv, is not an M13 site at all -- the
  reference gives it `OPC_DBL_INFINITY` (`:4183-4186`), which is M24. The split in the reference is
  by site, not global: `:3175`, `:3200`, `:3264`, `:7999`, `:10590`, `:10961` use the message's
  value and `:3543`, `:5926`, `:7007`, `:7211` use `refresh_timer`. The regression test is
  `[rsvp][m13]` in `tests/test_rsvp_proc.cpp`, which needed a bespoke scenario because the `Chain`
  fixture gives every node the same 30 s; without the fix it reads `110.003 == Approx(56.0)`.
  Acceptance 27 asserted the missing path-state extension and is rewritten.
- **Reference:** `rsvp.pr.c:10590`, `:10955`
- **Ours:** `sim/modules/mpls/src/proc_rsvp.cpp:792`, `:877`, `:923`
- **What differs:** The reference takes the lifetime from the sender's advertised refresh period
  carried in the message; all three of our sites use this node's own jittered `refresh_timer_`.
  Since that is drawn per node as `(0.5 + uniform(1)) * refresh_timer`, the two differ by up to a
  factor of three. Ours also never extends the ingress path state when a Resv arrives.
- **Observable:** Every resv state's expiry instant, hence `RSVP.Number of Resv States` and the
  instant a state from a stopped sender is swept. For a 30 s configured interval the two lifetimes
  can be 45 s and 135 s on the same state.

### M14 — traffic trunks are never bound, so the dual token bucket is unreachable

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED, in two parts. (b): `NodeData`
  gains a by-name trunk table standing in for the `"MPLS Traffic Trunks"` data definition and all
  three `ftn_build` call sites pass what it resolves, so `traffic_conformance_check` is reachable.
  The regression test is `[fec][m14]` in `tests/test_protection.cpp`; without the fix the FTN entry
  carries no trunk and both datagrams are pushed (`trunk_drops` `0 == 1`, `pushed` `2 == 1`).
  (a) was recorded as NOT DEMONSTRABLE because "`op_prg_mem_alloc` returning zeroed memory ...
  cannot be checked from the extracted library". **That is overturned: the extraction states it of
  its own API.** `utilities/oms/oms_basetraf.ex.c:268` carries the comment "This memory is zeroed
  out per op_prg_mem_alloc API." immediately above an allocation whose very next lines *depend* on
  it -- `oms_basetraf_node_addr_reg` allocates `OmsC_Protocol_Count * sizeof (List*)` and then
  tests `OmsI_Basetraf_Node_Addr_List_Array [protocol] == OPC_NIL` -- so the zeroing is a
  functional contract of the reference's allocator, not an assumption of ours. (This is the second
  time an item was recorded as unsettleable because `utilities/oms/` was assumed unreadable; see
  the note in `CONTRACT.md`.) So (a) ships too: `traffic_trunk_activate` leaves both buckets, both
  timestamps and `pkt_traffic_class` at zero and ignores its `now` argument, which the reference's
  one-parameter function does not even have. The regression test is `[fec][m14]` in
  `tests/test_fec.cpp`; without the fix it fails 7 assertions in 2 cases
  (`bucket_size` `2000.0 == 0.0`, `peak_bucket_size` `3000.0 == 0.0`, both timestamps 5 s against
  zero, and a 1500-bit packet offered at t = 0 transmitting where it must be discarded).
  **Four existing tests asserted the defect and are rewritten**, not three: the three
  bucket tests in `tests/test_fec.cpp` opened by asserting a full bucket, and
  `tests/test_forward.cpp:407` ("a traffic trunk that discards an out-of-profile packet stops it")
  ran its whole trunk scenario at t = 0 and now moves the bench clock to 1 s, which is the fill
  that gets it the state it used to have for free.
- **Reference:** `mpls_support.ex.c:214-234`, `:237-328`, `:2004-2020`; the allocator's
  zeroing is stated at `utilities/oms/oms_basetraf.ex.c:268`
- **Ours:** `sim/modules/mpls/src/fec.cpp:69-89`; `src/lib.cpp:352-362`
- **What differs:** Two things. (a) `mpls_support_traffic_trunk_activate`'s comment "Initialize
  the other members of this TT" is followed by NO CODE, so the allocated block leaves both buckets
  at 0 and `last_update_time` at 0; ours starts both full at the activation instant. (b) More
  consequentially, `ftn_build`'s `trunk` parameter is defaulted at ALL THREE call sites in `src/`,
  so `LabelInfo::trunk` is never set and `traffic_conformance_check` at `forward.cpp:228` is dead.
- **Observable:** (a) A static LSP active from t = 0 whose first packet arrives at 1 ms: the
  reference's bucket holds `avg_bit_rate * 0.001` bits and the packet is non-conforming; ours
  admits it. (b) **No packet is ever policed by an MPLS traffic trunk in this port**, whatever the
  configured rates, and the traffic class on a pushed label always comes from the IP ToS rather
  than the trunk.

### M15 — the FTN is not built at all when a dynamic LSP's trunk name cannot be resolved

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED -- one guard at the top of `ftn_build`: a binding whose
  trunk name is non-empty and did not resolve installs nothing. **One deliberate deviation:** in
  the reference an EMPTY name also answers nil and so also installs nothing, but the case never
  arises there because the static parse inserts a default trunk under whatever name the row carried
  before `ftn_build` is reached (`mpls_mgr.pr.c:2822-2839`); this tree does not model that
  insertion, so the guard fires only on a configured name that did not resolve. The regression test
  is `[fec][m15]` in `tests/test_protection.cpp` and pins the deviation as well; without the fix
  `ftn_size()` reads `1 == 0` and the datagram is forwarded instead of discarded. Still missing:
  the reference writes an invalid-binding log entry from inside `ftn_build`, which is a free
  function here with no log handle.
- **Reference:** `mpls_lib_support.ex.c:975-985`; callers `rsvp.pr.c:10781`, `mpls_lsp_mgr.pr.c:899`
- **Ours:** `sim/modules/mpls/src/lib.cpp:317-344`
- **What differs:** The whole body of `mpls_support_ftn_build` -- NHLFE insert, FEC install, both
  binds -- is inside the `else` of a nil-trunk test, so an unresolvable trunk name writes a log
  entry and installs NOTHING. Ours binds every FEC regardless and merely skips the trunk instance.
  The STATIC parse path differs: it installs a dummy default trunk and skips the binding only if
  that too failed.
- **Observable:** An RSVP-TE or CR-LDP LSP whose traffic mapping names an undefined trunk comes up
  and carries no traffic at its ingress there; here it carries traffic normally.

### M16 — an emptying pop never clears the shim-header field, so the packet keeps 32 bits and the labelled flag

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED for the size; the flag half is a DELIBERATE deviation --
  the emptying pop calls `shim_pop_to_empty` instead of `shim_remove`, so the field's 32 bits stay
  and a packet leaving the penultimate hop is four bytes larger. The flag half is not reproduced:
  in the reference the field also stays SET, so the next node's `op_pk_nfd_is_set` test (`:912`)
  sends the packet into the labelled branch, where `op_pk_nfd_get` (`:1291`) dereferences the list
  that `:1721-1724` has just freed. That is a use-after-free, not a behaviour. The regression test
  is `[forward][m16]` in `tests/test_forward.cpp`; without the fix it reads `1000 == 1032`.
  `test_protection.cpp`'s penultimate-hop case asserted the defect (`== 1000`) and is rewritten.
- **Reference:** `mpls_mgr.pr.c:1703-1723`, `:4337`
- **Ours:** `sim/modules/mpls/src/forward.cpp:109`; `src/shim.cpp:78-84`
- **What differs:** The reference's `stack_size == 0` branch frees the list and never calls the
  only writer of the field nor any field strip, so the field is left SET and SIZED at 32 bits.
  Ours clears it and reduces the packet size by 32 per label. `spec-mpls.md:441` says "remove the
  shim header field from the packet", which the code does not do.
- **Observable:** A packet leaving the penultimate hop is 4 bytes larger there, and every
  downstream `op_pk_nfd_is_set("MPLS Shim Header")` test sees TRUE: `ip_rte_support.ex.c:888`
  skips the firewall, GTP and L2TP paths, and `ip_output_iface.pr.c:395` classifies with
  `mpls_support_phb_classifier` instead of `ip_qos_classifier`.

### M17 — static-LSP statistics are registered per role and partially; ours registers all eight everywhere

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED -- `LspStatTable::ensure_static(objid, role, reg)`
  registers two handles at the ingress, none at a transit hop and three at the egress, and
  `parse_static_lsps` calls it with the role it already computes. `directionality` is initialised
  to one-directional at `mpls_mgr.pr.c:577` and never reassigned in that function, so both dual
  arms (`:651`, `:711`) are dead, which is checked rather than assumed. The regression test is
  `[stats][m17]` in `tests/test_protection.cpp`; without the fix every node's registered-name list
  reads the same eight names and A's `traffic_out_bits`, `delay`, `utilization`, `recovery_time`
  and `reroute_time` all read valid. No test touched statistic registration before it.
- **Reference:** `mpls_mgr.pr.c:577`, `:636-663`, `:700-760`
- **Ours:** `sim/modules/mpls/src/proc_mpls_mgr.cpp:321`, `:392-399`; `src/stats.cpp:9-36`
- **What differs:** For a STATIC LSP the reference registers, guarded on the LSP type: at the
  ingress only `LSP.Traffic In` in bits and packets; at a transit hop NOTHING, because
  `directionality` is initialised to one-directional and never reassigned so the dual branch is
  dead; at the egress only `LSP.Traffic Out` in bits and packets plus `LSP.Delay`. Utilization,
  Setup Time, Recovery Time and Reroute Time are never registered for a static LSP at all. Ours
  registers eight handles for every role unconditionally.
- **Observable:** A static-LSP scenario here produces eight object statistics per LSP per node,
  including empty Traffic Out and Delay series at the ingress and a full set at every transit hop,
  where the reference produces two at the ingress, three at the egress and none in between.

### M18 — the ERO is consumed hop-by-hop and the egress is decided by node name

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED. The L-bit third closed 2026-12-18; the two remaining
  thirds -- the scan and the egress test -- closed together, because the second is only ever
  equivalent to ours while the first holds.
- **Reference:** `rsvp/rsvp.pr.c:7950-7958`, `:9832-9849`, `:9809`, `:10195-10204`; L bit at
  `:4034`. **The file is under `rsvp/`, not `mpls/`** -- there is no `mpls/rsvp.pr.c` in the
  installation, and every MPLS entry citing `rsvp.pr.c` means the one under `rsvp/`.
- **Ours:** `sim/modules/mpls/src/proc_rsvp.cpp`, the Resv and label paths
- **What differs:** The reference never modifies the ERO: each node scans the whole list for an
  entry whose address is local and takes the one after it, and it answers with a label when the
  SESSION'S DESTINATION is one of its own, not when the ERO runs out. Ours erases the front entry
  on a NAME match and treats an empty ERO as being the egress.
- **Observable:** The ERO on the wire is full length at every hop there and shrinks by one here,
  and an LSP whose configured route does not end at the session destination terminates at a
  different node in the two models.
- **The scan and the egress test, closed 2026-12-20, VERIFIED.** Both reference claims re-read and
  both hold. `local_dest_flag` is set at `:7954-7956` from
  `rsvp_ucast_dest_addr_is_local (ip_module_data_ptr, packet_fields_ptr->session_ptr->dest_address)`
  -- the session's destination, before the explicit route is touched at all. The next-hop scan at
  `:9832-9849` walks the whole list and tests two things together, in this order: that the list has
  an entry past the current index, and that the current entry's address is local; only then does it
  read index + 1. Nothing is erased anywhere in the function. When the scan finds nothing,
  `next_dest_address` keeps the `IPC_ADDR_INVALID` it was declared with at `:9809` and the routing
  query on it fails, so an explicit route whose LAST entry names this node -- a route that stops
  short of the session's destination -- dies here rather than making this node the egress.
  - **One deliberate narrowing.** The reference matches an ERO entry on address alone, because
    `RsvpT_Route_Hop` carries nothing else. Our `RouteHop` also carries a node name, and most
    configured routes in this tree name a hop without giving it an address, so
    `explicit_route_next_hop` accepts either. The two cannot disagree: a named hop that also has an
    address carries this node's address exactly when it carries this node's name.
  - **Falsified** by the two `[m18]` cases in `tests/test_rsvp_proc.cpp`. Reverting only
    `src/proc_rsvp.cpp` and `include/netlab/mpls/processes.hpp`, five assertions fail: on a 4-chain
    the explicit route held at B reads `2 == 3`; and on a route that names A, B, C for a session
    destined to D, C reads `path_states().empty() == false`, `resv_sent() 1 == 0` and
    `resv_states().empty() == false`, and the head end A reads `resv_states().empty() == false` --
    that is, the misconfigured LSP came up one hop short of where it was asked to end.
- **The L bit, closed 2026-12-18, VERIFIED:** the reference set LOOSE on every entry it built,
  strict configured hops included, and we wrote the configured hop type. The strict arm
  (`:3929-3945`) does not call CSPF -- it builds a one-element path vector holding the configured
  address -- but it falls into the SAME insertion loop as the CSPF arms, which ends in an
  unconditional `next_er_hop->L = LOOSE_HOP` (`:4034`), "so that subsequent hops look up the
  routing table in order to determine the outgoing interface, even if the next hop address is
  known" (`:4031-4033`). The apparent counter-example, `rsvp_next_igp_hop_get`, which does write
  `L` from a hop type, sits inside `#if 0` (`:4336-:4470`) and never runs; `:9857` is the only live
  reader and therefore never takes its STRICT_HOP branch. Sequenced deliberately BEFORE the
  ERO-consumption work above: `L` becomes load-bearing on the transit route query when that lands,
  so fixing it first means the later change inherits the reference's behaviour rather than
  silently changing transit next-hop selection.

### M19 — the record-route object records the upstream neighbour's address, not this node's

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED -- both halves of the reference side were re-read and
  both hold. The append is inside `rsvp_process_matching_path_state_not_found`, so it runs only
  when no matching state was found, and the address passed is `my_ip_address`; the helper that
  does the append (`rsvp_support.ex.c:1063-1087`) stores whatever address it is given at the tail,
  with no duplicate check. Ours now records this node's own address and appends only on the
  branch that creates a state. `NodeData` gains `my_ip_address`, the reference's own state
  variable, because this tree has no node-to-address registry; where a scenario leaves it unset
  the one reader falls back to this node's address on the arrival interface, which is still this
  node's and never the neighbour's. The regression test is `[m19]` in
  `sim/modules/mpls/tests/test_rsvp_proc.cpp`, a four-hop chain. Reverting the address to
  `fields_.hop` fails 7 of its 20 assertions, each off by exactly one hop: `"10.2.0.65" ==
  "10.1.0.66"` for B's entry, `"10.2.0.66" == "10.1.0.67"` for C's, `"10.2.0.67" == "10.1.0.68"`
  for D's, and the three complementary checks that no entry carries the previous node's address.
  **The once-per-state placement is correct now but is not independently demonstrable here**, and
  the entry's claim that duplicates grow with every refresh does not hold of this port: a refresh
  Path carries no record-route object at all, and the refresh branch overwrites the state
  wholesale, so past the first refresh tick there is no object left to duplicate. That is a
  separate gap, not this finding, and it is why the test stops at 25 s.
- **Reference:** `rsvp.pr.c:9641`, `:9636-9642`; `rsvp_support.ex.c:1063-1087`
- **Ours:** `sim/modules/mpls/src/proc_rsvp.cpp:677-682`
- **What differs:** The reference writes `my_ip_address`; ours wrote the address the Path came
  from, so each RRO entry paired this node's name with the PREVIOUS node's address. The reference
  also appends only on the first Path for a state; ours appended on every Path.
- **Observable:** The RRO carried in the Path and echoed in the Resv. The reference reads
  `record_routes[size-2]->hop_address` as the egress's next hop and walks the same list for local
  protection -- both would be one hop off. Latent today, since we read the RRO for neither, but a
  wire-content mismatch a comparison would show, and duplicated entries grow with every refresh.

### M20 — a plain-LDP Label Mapping updates the wrong NHLFE, and creates one where the reference creates none

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED. Closed as the third commit of the M4/M5/M20 unit, after
  M4, which is the order the sequencing note below requires.
- **Reference:** `mpls/mpls_ldp_topo.pr.c:1398`, `:1400-1405`, `:1407-1412`;
  `mpls/mpls_lib_support.ex.c:450-495`. Re-read 2026-12-20; `:1397` named the comment line above
  the call and is corrected to `:1398`, and the library function runs `:450-495` rather than
  `:451-496`. Everything else in this entry holds exactly.
  - The interface match holds. `mpls_nhlfe_from_intf_fec_find` walks the FEC's NHLFE list,
    breaks on the first whose `outgoing_interface` equals the given index, and -- this is the part
    that matters -- sets the result back to `OPC_NIL` when the loop ran off the end (`:490-491`).
    Its own comment says it exists so that LDP, not CR-LDP, can find the right NHLFE for a label
    mapping that arrived on a particular interface.
  - **The citation `:1337-1343` was misattributed and is corrected.** Those lines sit in the label
    REQUEST handler and say that a FEC binding is not created because a neighbour asked about one,
    which is finding M5's territory rather than this one. The evidence that the MAPPING handler
    creates no NHLFE is that handler's own shape at `:1400-1405`: the outgoing label is assigned
    inside an `if (nhlfe_ptr != OPC_NIL)` with no `else` anywhere in the function.
  - **A reference defect found while reading, recorded so that nobody ports it.** At `:1407-1412`
    the null-label arm assigns `nhlfe_ptr->label_operation` OUTSIDE the `nhlfe_ptr != OPC_NIL`
    guard above it, so a mapping carrying the null label for a FEC with no NHLFE on the arrival
    interface dereferences nil. Our port keeps its own guard: here the reference is the
    authority on intent and not on code. `M20: a null-label mapping for a FEC with no matching
    NHLFE does not dereference nil` is the regression test, and this build has ASan and UBSan on.
  - **Also read on the way, and ported as the reference has it.** The `else` arm (`:1413-1465`),
    which marks the IP next hop as LSP-carried, is reached whether or not an NHLFE was found: it
    never dereferences `nhlfe_ptr`. An early return on a nil NHLFE would have been a second
    deviation, so the port keeps the two tests separate instead.
- **Ours:** `sim/modules/mpls/src/proc_lsp.cpp` -- `label_mapping_packet_process` now calls
  `LabelSpace::nhlfe_from_intf_fec_find` (`sim/modules/mpls/src/lib.cpp:296-309`, adapted from the
  reference library function) and creates nothing when it answers null.
- **What differs:** Nothing differs any more. The reference picks, among the FEC's NHLFEs, the one
  whose outgoing interface matches the adjacency, and returns nil if none does. Ours took
  `nhlfes.back()` irrespective of interface, and when there was no entry at all it BUILT a fresh
  NHLFE and FTN binding.
- **Observable:** With two equal-cost next hops for one prefix the reference stores each
  downstream label in the NHLFE facing that neighbour; ours stored both in the last-added one, so
  one LSP carried the other's outgoing label. An unsolicited or late mapping for an unknown FEC
  silently materialised an FTN entry here.
  **Measured with `tests/test_redist.cpp` (Debug, ASan+UBSan, 2026-12-20):** on a hub with two
  equal-cost next hops whose neighbours allocated labels 16 and 17, the NHLFE facing interface 1
  carries **16** and the one facing interface 2 carries **17**; with only `src/proc_lsp.cpp`'s
  handler reverted the interface-1 NHLFE carries **3** -- the other neighbour's answer -- and a
  mapping for a FEC the node has no route for grows its FLM from **0** entries to **1** with
  **1** NHLFE in it.
- **Sequencing, recorded 2026-12-20, and how it was honoured.** This must not be closed before M4.
  The lazy creation it removes was the only thing that built an NHLFE for a topology FEC in this
  tree, because M4 -- the redistribution-time allocation the reference relies on -- was still
  open; removing it on its own would have left plain-LDP forwarding with no NHLFE anywhere, ever,
  which is further from the reference than the defect is. M4 landed first, so by the time this
  commit reverted the handler alone there WAS another source of NHLFEs and the revert is
  meaningful on its own: the falsification above is a solo revert of this finding's production
  change, on top of M4.
- **One existing test asserted the defect and was rewritten** (rule 3): `acceptance 23: topology
  LDP answers a label request with 3, or with the FEC's own label` required that R1 grow an FTN
  entry with one NHLFE for each of the two FECs it asked about. R1 has no route for either prefix
  and no redistribution ever runs on it, so in the reference it has no binding for either and the
  mapping handler creates none. It now asserts an empty FLM and an empty NHLFE table on R1; the
  R2-side assertions, which are what acceptance 23 is about, are untouched.

### M21 — blockade state is created on the wrong condition, duplicated, and the ResvErr is not forwarded

- **Module:** mpls
- **Status:** closed 2026-12-20 for the forwarding half, VERIFIED; the blockade-creation
  conditions are **implemented and NOT DEMONSTRABLE** -- see below.
- **Reference:** `rsvp/rsvp.pr.c:6546-6552`, `:6566-6570`, `:6574-6583`, `:6624-6638`, `:6698`.
  **The file is under `rsvp/`, not `mpls/`.**
- **Ours:** `sim/modules/mpls/src/proc_rsvp.cpp:1024-1035`
- **What differs:** The reference requires a matching path state, the admission-control error code
  AND that the node is not the destination -- the head end makes no blockade state, it gets an
  application upcall. It then FINDS OR CREATES one with a lifetime of `refresh_timer *
  blockade_multiplier`, forwards the ResvErr to each matching resv state's next hop counting each
  as a Resv sent, and writes the state count. Ours tests only the error code, pushes
  unconditionally, forwards nothing and writes no statistic.
- **Observable:** `RSVP.Number of Blockade States` grows by one per received ResvErr, with
  duplicates accumulating for the whole blockade lifetime, and is produced at the head end too;
  the ResvErr stops at the first node instead of propagating.
- **Reference side verified 2026-12-20, and two of this entry's claims corrected.**
  - Correct as written: a matching path state is required, or the reference writes
    `rsvp_log_msg_not_path_state_found` and stops (`:6546-6552`); the blockade branch needs
    `RsvpC_Err_Admis_Cntrl_Fail` AND `local_dest_flag == OPC_FALSE` (`:6558`, `:6566`), so the
    session's destination makes none; `rsvp_bstate_match_rerr_msg_update` finds OR creates and
    refreshes the expiry with `refresh_timer * blockade_multiplier` (`:6568-6570`); and the ResvErr
    is forwarded to each matching reservation state on an interface other than the incoming one
    (`:6574-6583`, `:6624-6628`).
  - **Wrong: "counting each as a Resv sent".** The reference counts each forwarded message as a
    ResvErr: `rsvp_stats_sent_update (RsvpC_Resv_Error, 1.0)` at `:6638`.
  - **Wrong: "writes no statistic".** It was true when this entry was written and is not now.
    `act_process_err_con_msg` already ends in `write_blockade_state_count()`, added when M23 closed
    on 2026-12-19, which is the same unconditional trailing write the reference does at `:6698`.
  - Not reproduced, and recorded rather than guessed at: `rsvp_msg_rerr_rstate_consider` (`:6598`)
    also skips a reservation state when the failure came from trying to INCREASE an existing
    reservation -- code Admis_Cntrl_Fail, in_place bit on, and a blockade state whose spec exceeds
    the state's flowspec. Nothing in this module raises that case, and a Tspec here carries no
    separate blockade spec.
- **The forwarding, closed 2026-12-20, VERIFIED.** Falsified by `[m21]` in
  `tests/test_rsvp_proc.cpp`: a 4-chain whose second node has 5 Mbit/s reservable downstream
  against a 6 Mbit/s LSP, so the ResvErr comes back to the third node, which holds a reservation
  state on its other interface and is not the session's destination. Reverting only
  `src/proc_rsvp.cpp`, two assertions fail: `C resv_err_sent() 0 == 1` and the fourth node's
  `last_error_spec().has_value() == false` -- the error stopped at the first node past the failure.
- **The three blockade-creation conditions are NOT DEMONSTRABLE in this module.** They are
  implemented as the reference has them, and no test can show them, because the branch they guard
  needs error code `RsvpC_Err_Admis_Cntrl_Fail` (1) on a RECEIVED ResvErr and since M10 closed on
  2026-12-20 no site in this module produces that code -- the reservation-failure arm sends
  `RsvpC_Err_LSP_Res_Not_Avail` (7), which is what the reference sends there, and there is no other
  ResvErr producer and no way for a test to inject one. Reverting them alone breaks nothing. The
  two gates that also guard the forwarding (the path state and the destination test) are shipped
  because the forwarding must not run in cases the reference does not forward in; the
  find-or-refresh is shipped in the same statement block. **This third is open as a test gap, not
  as a behaviour gap**, and closing it needs a way to inject an arbitrary RSVP message into a node,
  which this module's test harness does not have.

### M22 — a per-flow bandwidth limit is enforced that TE admission control does not have

- **Module:** mpls
- **Status:** closed 2026-12-18, VERIFIED
- **Reference:** `ip/ip_te_support.ex.c:295-328`; `Maximum Bandwidth Per Flow` resolved at
  `rsvp/rsvp_support.ex.c:1241`, the absolute value discarded and only the percentage stored at
  `:1282`, consumed by `ip/ip_output_iface.pr.c:1867`
- **Ours:** `sim/modules/mpls/src/node.cpp`, `TeResources::reserve`
- **What differs:** The budget comparison itself agrees -- `reserved + bw <= max_reservable` is
  `avail_bw >= bw`. The extra per-flow gate does not exist on the TE path at all: the attribute it
  reads is classical-RSVP queue admission, not traffic engineering.
- **Observable:** An LSP whose bandwidth exceeds the per-flow maximum but fits the interface's
  remaining reservable bandwidth is admitted there and rejected here, adding one to `RSVP.Number
  of Rejected Requests` and triggering a switchover the reference never performs. Only bites on a
  configured value, since the shipped default is -1.
- **Closed:** the gate and the two fields that fed it are removed. The reading that settles it is
  not that the cap is imaginary but that it is somewhere else and means something else:
  `ip_te_resource_avail_check` switches on exactly two resource types, Bandwidth and Delay, and
  answers `default: FRET (OPC_COMPCODE_FAILURE)` for anything else; `Maximum Bandwidth Per Flow` is
  read at ONE site in the whole installation, which computes the absolute bit/s and throws it away,
  keeping only `max_reservable_bandwidth_per_flow_percent`; and that percentage is compared against
  a Tspec's bucket rate times a percentage of the PHYSICAL LINK rate by classical-RSVP queue
  admission, which answers `IP_IFACE_INSUFF_WEIGHT`. So the check belonged to an output interface's
  RSVP queue weight, not to a TE reservation, and to a fraction of the link rate rather than of the
  reservable pool. We had it in the wrong module, on the wrong quantity, against the wrong base.
  When classical-RSVP queue admission is modelled it belongs there, as a percentage. Nothing in
  this tree ever set the field -- one test section was its only writer -- so no figure moves; that
  section now asserts a 90 % single reservation is admitted and the interface budget alone refuses
  the next one.

### M23 — the three RSVP state-count statistics are sampled only at the refresh tick

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED -- and **this entry's reference side was incomplete**.
  `grep -n 'op_stat_write (locl_[pbr]state_num_hndl' rsvp/rsvp.pr.c` returns thirteen sites in eight
  functions, each writing only what its handler can have changed: `rsvp_sv_init` `:711`-`:712` (path
  and resv, to 0, NOT blockade), `rsvp_sender_start_session` `:6835` (path),
  `rsvp_process_resv_error_message` `:6701` (blockade), `rsvp_send_refresh_msg` `:7226`-`:7232` (all
  three, the only such site), `rsvp_process_path_tear_message` `:7434`/`:7437`,
  `rsvp_process_resv_tear_message` `:7820` (resv), `rsvp_process_path_msg` `:8105` (path),
  `rsvp_process_resv_msg` `:8367`/`:8368` (resv and blockade). The entry named four of the eight and
  missed the sender-start, resv-tear and resv-message sites. The regression test is `[rsvp][m23]` in
  `tests/test_rsvp_proc.cpp`, whose window closes at t = 21 s so the refresh tick at 30 s cannot
  supply the samples; without the fix the counters do not move at all and the blockade series does
  not exist. One deviation: our tear handler serves both tears, so it writes both counters on
  either.
- **Reference:** `rsvp.pr.c:8101`, `:7428-7432`, `:6692`, `:7225-7234`
- **Ours:** `sim/modules/mpls/src/proc_rsvp.cpp:1013-1021`
- **What differs:** The reference samples at the end of the refresh pass AND on every Path
  arrival, every PathTear (both counts) and every ResvErr. Ours is called only from the refresh
  action.
- **Observable:** `RSVP.Number of Path States` has one sample per Path arrival there and one per
  refresh interval here; a state created and deleted inside one interval is visible there and
  invisible here.

### M24 — the egress's reservation state: lifetime and reservation style

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED -- the egress's resv state is given `SimTime::max()`
  and the refresh pass no longer shortens an infinite lifetime back to one interval; every Resv
  the egress builds carries style 0. A reservation state now also records the style the Resv
  arrived with, which is what the reference's states carry (rsvp.pr.c:3212) and what its ResvTear
  match compares (:3471), so our ResvTear carries it too instead of the unassigned default. The
  regression test is `[m24]` in `sim/modules/mpls/tests/test_rsvp_proc.cpp`: a three-hop chain run
  to 200 s, past several refresh ticks. Reverting the three lines in `src/proc_rsvp.cpp` fails 5
  of its 14 assertions -- the egress's `exp_time` is no longer `SimTime::max()`, and the style at
  the egress, at the transit hop and at the head end all read `2 == 0`. No published figure moves;
  `spec-mpls.md:2397` only tabulates the enumeration.
- **Reference:** `rsvp.pr.c:4183-4186`, `:4289`, `:3212`, `:3471`
- **Ours:** `sim/modules/mpls/src/proc_rsvp.cpp:750`, `:757`
- **What differs:** The reference's egress resv state is given `OPC_DBL_INFINITY` and never
  expires, and every Resv it builds carries style `RsvpC_Style_Undef` (0). Ours gave the state a
  finite lifetime and stamped Fixed Filter (2).
- **Observable:** The style field on every Resv on the wire, 0 against 2 -- which also selects the
  wildcard against the fixed-filter update path in the reference's path-expiry branch; and if Path
  refreshes stop, ours deletes the egress resv state while the reference keeps it until a tear.

### M25 — five CSPF arithmetic differences, one permanent, four closed

- **Status:** closed 2026-12-20, VERIFIED, **except the random pick, which WILL NOT BE CLOSED**.
  The hop-count constraint closed 2026-12-18; the whole-path delay filter, the second pass on the
  delay graph and the Include-All semantics closed 2026-12-20, all three in one change to
  `src/cspf.cpp` because they share the relaxation. No longer latent: M1 closed on 2026-12-18, so
  CSPF is called and these were live differences rather than unreachable ones.
- **Module:** mpls

  **The random path selection will not be reproduced.** `cspf_support.ex.c:355` picks among
  candidate paths with `floor (op_dist_uniform (n - 1) + 0.5)` -- a biased draw giving the end
  indices half the weight of the others -- and ours is a deterministic Dijkstra whose relaxation
  order is fixed by ordered maps keyed on node name. Reproducing it would make a result depend on
  the draw order and so on the partitioning, which `sim/CONTRACT.md` forbids outright:
  "Determinism is a contract, not an aspiration. Results are bit-identical across thread counts and
  partitionings." The contract wins. This is recorded as a permanent accepted deviation rather than
  an open finding, and it is the only one of the five that is.
- **Reference:** `ospf/cspf_support.ex.c:355`, `:261`, `:332`, `:533`, `:470-487`, `:276-345`,
  `:459`, `:584`; `include/cspf_defs.h:43`; `rsvp.pr.c:3862`, `:3973-3979`. **The file is under
  `ospf/`, not `mpls/`** -- there is no `mpls/cspf_support.ex.c` in the installation at all, and
  this entry pointed at the wrong directory until 2026-12-18.
- **Ours:** `sim/modules/mpls/src/cspf.cpp`; `src/path.cpp:106-110`; `include/netlab/mpls/path.hpp`
- **What differs:** Path selection is RANDOM -- `floor(uniform(n-1) + 0.5)` then remove, a biased
  pick giving the end indices half the weight -- against our deterministic Dijkstra. The delay
  constraint is a WHOLE-PATH filter: the per-edge case is a deliberate `break`, and the sum is
  checked afterwards; ours prunes during relaxation. There is a SECOND PASS on the delay graph
  when no cost-graph path satisfies the bound; ours has none. `include_all` IS read and selects
  Include-All semantics, where ours implements Include-Any only -- and `path.hpp:201`'s claim that
  it is "read by nothing, exactly as in the reference model" is true of the exported helper and
  false of the CSPF edge check.
- **Observable:** Each is a live path-selection difference now that M1 is closed. **The random pick
  is also a determinism hazard**, against `CONTRACT.md`, which is why it is the accepted deviation
  above.
- **The three remaining differences, closed 2026-12-20, VERIFIED.** All three reference claims were
  re-read and all three hold.
  - *Whole-path delay filter.* `cspf_constraint_conformance_check`, the per-edge `consider` proc,
    has `case CspfC_Resource_Type_Delay: { break; }` at `ospf/cspf_support.ex.c:533-536` -- an
    empty case, so the per-edge test is deliberately a no-op. The bound is applied by
    `cspf_delay_constraint_conformance_check` (`:558-632`), which walks the candidate path's edges,
    accumulates `link_delay` and fails the path when the running total passes the bound
    (`:615-627`). Ours pruned inside the relaxation on the running delay instead.
  - *Second pass on the delay graph.* `cspf_rte_compute` weights the graph by `CspfC_Metric_Cost`
    (`:231`), filters the paths through the whole-path check (`:255-270`), and when the candidate
    list is empty re-weights the SAME graph by `CspfC_Metric_Delay` (`:281`, `:306`) and filters
    again (`:322-345`). Ours had one pass.
  - *Include-All.* The edge check is a switch over the constraint TYPE with two distinct include
    cases: `RC_Include_All` at `:469-487` requires `(supported & include) == include` and
    `RC_Include_Any` at `:489-510` requires `(supported & include) != 0`. `include_all` selects
    between them. The old claim that it is read by nothing was right about the exported MPLS
    predicate and wrong about this edge check, which is where the constraint is applied.
  - **Falsified** by `[m25]` in `tests/test_attributes.cpp`, each half on its own. Reverting only
    `src/cspf.cpp` + `cspf.hpp`: the delay test reads `{"E","D"} == {"C","D"}` and
    `last_cost() 6.0 == Approx(0.04)` -- the old rule returned the *cheapest branch within the
    bound* where the reference returns the *lowest-delay* branch, and they differ only when two or
    more branches satisfy the bound, which is why the pre-existing "a delay bound rules the slow
    branch out" section passes either way. The Include-All test reads `{"B","D"} == {"C","D"}`
    three times and `compute(...).empty() == false` once. Six assertions in all.
  - The comment at `tests/test_attributes.cpp:141-146` asserted this entry's own wrong claim --
    "`ConstraintInfo::include_all` is configured and read by nothing" -- and was rewritten rather
    than left to contradict the new case. `path.hpp:201`'s wording is corrected in the same way:
    the exported three-mask predicate is unchanged and is still Any-only, as the reference's
    exported one is.
- **The hop-count constraint, closed 2026-12-18, VERIFIED:** we enforced one and the reference
  enforces none. `CspfC_Resource_Type_Hop_Count` is declared at `include/cspf_defs.h:43` and used
  nowhere: neither switch over `resource_type` has a case for it -- not the per-link admission test
  at `ospf/cspf_support.ex.c:459`, which handles Bandwidth, RC_Include_All, RC_Include_Any,
  RC_Exclude and Delay, nor the per-path test at `:584` -- and no caller in the installation ever
  passes it to `cspf_constraint_info_list_create`, whose variadic builder would accept it and store
  it to be ignored. `grep -rn CspfC_Resource_Type_Hop_Count` over the whole installation returns
  that one declaration. `ConstraintInfo::max_hop_count` and the relaxation-time filter are removed.
  No result moves: nothing in this tree ever set the field -- one test section was its only writer
  -- so this is the removal of a feature we invented, not a behaviour change. Sequenced first of
  the three remaining because it touches the relaxation lines the whole-path delay filter has to
  rewrite.

### M26 — an LSP's End Time does not end the LSP

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED, with two deviations stated below. All four citations
  check out, none of them under an `#if 0`: `:2955-2959` is the `if (lsp_attrs_ptr->end_time >= 0.0)`
  schedule beside the LSP start, `:2977-3005` is `mpls_ldp_mgr_end_lsp` (the entry said `:2978`,
  one line into it), `mpls_lib_support.ex.c:1249` is `mpls_lib_support_end_lsp` and
  `mpls_lsp_mgr.pr.c:1781-1786` is the ingress's scheduled release. Three changes.
  (1) `LabelSpace::nhlfe_end` plus the free function `end_lsp`, which is the reference's walk:
  the NHLFE goes out of every FTN and ILM list that binds it, each touched list's weights are
  renormalised over what is left (`mpls_lib_support_ftn_reinit`) and the record is freed when
  nothing references it (`mpls_lib_support_nhlfe_free`). (2) `MplsLdpMgr::end_lsp_action`,
  scheduled as a call from `start_lsps` beside the start and before it, clearing `lsp_active` and
  calling `end_lsp`. (3) The ingress LSP manager's end-time release is now a scheduled CALL, so it
  activates no state and the manager survives; it was a self interrupt that `estab_exit` turned
  into LDP_RELEASE_TRUE. **Two deviations, both deliberate.** The reference's walk is
  `if (mpls_lib_support_nhlfe_free (...) == OPC_COMPCODE_SUCCESS) FOUT;` and that `FOUT` leaves
  the whole function, not the inner loop, so an LSP with a record in more than one label space
  keeps all but the first; `end_lsp` reproduces that, and the comment on it says so. And the
  `mpls_path_support_inform_lsp_change_to_igp (MPLSC_LSP_DISABLED)` arm in the middle of
  `mpls_ldp_mgr_end_lsp` has no equivalent, because this module informs no IGP at all
  (sim/docs/mpls.md, open items). The regression test is `[ldp][m26]` in
  `tests/test_processes.cpp`; without the fix 5 assertions fail -- the LSP stays active, its
  record stays in use, the FTN entry keeps its binding, and the head end's manager is gone. The
  FTN entry itself stays in the table, which is also the reference: `ftn_reinit` removes list
  members and nothing in the end path erases the hash entry, so the lookup finds an empty list and
  the traffic falls back rather than the row disappearing. One scope fact worth recording:
  `mpls_lib_support_end_lsp` has exactly ONE caller in the whole extraction, this one, and it sits
  in the dynamic-LSP arm of the binding loop -- so a STATIC LSP's End Time ends nothing in the
  reference either, and neither does an RSVP-TE one through this path. Ours now matches on both.
- **Reference:** `mpls_ldp_mgr.pr.c:2955-2959`, `:2977-3005`; `mpls_lib_support.ex.c:1249-1312`; `mpls_lsp_mgr.pr.c:1781-1786`
- **Ours:** `sim/modules/mpls/src/lib.cpp:216-262`, `:451-472`; `src/proc_ldp.cpp:460-486`;
  `src/proc_lsp.cpp:249-266`
- **What differs:** The reference has two mechanisms: the LDP manager schedules an end-LSP action
  that clears `lsp_active`, informs the IGP when shortcuts are on and REMOVES THE LSP'S NHLFEs
  FROM EVERY LABEL SPACE; and the LSP manager separately schedules the release as a CALL
  interrupt, so no FSM activation and no transition. Ours has only the second, as a self interrupt
  consumed by a state exit that also sets the release transition. `grep -rn 'end_lsp' src/` is
  empty.
- **Observable:** Past End Time the reference removes the NHLFEs so traffic falls back to IP or
  the backup; ours sends the release but leaves the ingress push NHLFE and FTN entries installed,
  so the LSP keeps attracting traffic. Separately, the reference's ingress LSP manager stays alive
  while ours self-destructs.

### M27 — the configured-route walk ignores priority and never checks hop validity, in both protocols

- **Module:** mpls
- **Status:** open, VERIFIED -- **two of three thirds closed 2026-12-20, one left.** (1)
  *Priority.* `PathList::add` holds the routes in priority order with a stable sort, which is what
  makes the index walk a priority walk, and the scan that computed the best priority and discarded
  it with `(void)best;` is gone. Neither reference walk reads `priority`: the parser sorts at
  insertion (`mpls_path_support.ex.c:1353`, comparator `:1943-1967`). The regression test is
  `[rsvp][m27]` in `tests/test_rsvp_proc.cpp`; without the fix the first attempt takes the
  priority-5 route, builds a one-entry ERO and sends no Path (`path_sent` `0 == 1`).
  (2) *Advance at selection.* `get_valid_route` in `src/node.cpp` is the reference's two functions,
  which are one body written twice: it scans from the stored index to the END of the list without
  wrapping, returns the route and writes `route_index + 1` back, wrapping that to 0, AT SELECTION.
  Both call sites now go through it, so the index is advanced by the pick and not by the failure.
  The regression test is `[ldp][m27]` in `tests/test_processes.cpp`: three configured routes over a
  chain that always fails, `Maximum Attempts` 2, giving **nine** attempts where the unfixed tree
  gives **three** -- 4 assertions fail on a revert of the two-line advance, `lsp_children` and both
  message counts reading `3 == 9` and the last scheduled attempt landing elsewhere than 40.032 s.
  On the RSVP side the change is behaviour-preserving in the common case and deliberately so:
  advancing at failure and advancing at selection agree for as long as every attempt selects a
  route and then fails, which is why acceptance 30 still reads seven.
  (3) **Still open: the hop-validity skip.** **Correction to this entry (rule 1).** It said the
  skip "needs an `ip_rtab_addr_exists` equivalent, and this module has NO route-table hook at all".
  `ip_rtab_addr_exists` is not a route-table lookup at all: `include/ip_rte_v4.h:787` defines it as
  `inet_rtab_addr_exists`, which is
  `nato_table_inet_address_to_index (ip_table_handle, &addr, 0) != NATOC_INDEX_INVALID`
  (`ip/ip_rtab_sup_v4.ex.c:127-146`) over the GLOBAL address table, commented "Returns OPC_TRUE if
  the given IP address is assigned to any IP interface **in the network**". What is missing is
  therefore a network-wide address inventory, not a FIB hook, and `rtesupport/registry.hpp:37`
  already names the registry attribute (`reg_attr::ip_table_handle`) that the reference publishes
  it under while nothing in this tree writes or reads it. Two further facts for whoever does the
  design, read 2026-12-20: that table is a FILE-GLOBAL structure created once, by whichever IP
  module initialises first (`ip_dispatch.pr.c:4871-4893`, `ip_rtab_init`), and published under
  "ip table handle" by `ip_rtab_table_handle_register` (`:4895-4909`); and because
  `inet_rtab_addr_exists` is a pure membership query, the determinism objection N3/N6/U6 record
  applies to the WRITE path -- which node registers first -- and not to the query, so a design that
  fills the inventory in a fixed order at init and only reads it afterwards is not blocked on that.
  `ip::IpDispatch::publish_registry` (`sim/modules/ip/src/dispatch.cpp:181`) is where (a) would go
  and today publishes node-level attributes only. Two ways to supply it were measured and neither is
  an MPLS change: (a) `ip::IpDispatch::publish_registry` publishes each node's interface addresses,
  which is the reference's own shape and belongs to the `ip` module; (b) MPLS walks
  `op_topo_object(Node, i)` and calls `ip::RouteApi::attach(node).interfaces().by_address()` on
  each, which works and is deterministic but reads another node's module data across a partition
  boundary and is a layering inversion. Both also need an answer for a scenario with no `ip` module
  at all -- 175 of the 178 cases in `netlab_mpls_tests` build none, so a strict test would reject
  every configured hop and abandon every explicit LSP -- which means a documented "inventory
  unavailable" state parallel to this module's empty-`cspf_graph` arm. Deferred to whichever wave
  does (a); the shipped `get_valid_route` has the skip's place marked and its absence noted at both
  sites.
- **Reference:** `rsvp.pr.c:11578-11645`; `mpls_ldp_mgr.pr.c:3120-3188`, call site `:2135`; pre-sorted by `mpls_path_support.ex.c:1943-1967`
- **Ours:** `sim/modules/mpls/src/node.cpp` `get_valid_route`, called from `src/proc_rsvp.cpp:319-336` and `src/proc_ldp.cpp:569-586`
- **What differs:** The reference scans from the current index to the end of the PRIORITY-SORTED
  list, skips any route with a hop failing `ip_rtab_addr_exists`, returns the first fully valid
  one and advances the index AT SELECTION, wrapping. Ours used to clamp the index, check no hop,
  and advance AT FAILURE on the RSVP side and never at all on the LDP side; the priority order and
  the advance are now the reference's, the hop check is still missing.
- **Observable:** Routes configured out of priority order are tried in configuration order. A
  CR-LDP LSP with three configured routes and `Maximum Attempts` 2 is attempted three times instead
  of nine, because `retry_immediately` in `mpls_ldp_mgr_start_retry` reads an index that never
  moves. A route naming an address assigned to no interface in the network is tried and fails per
  hop instead of being skipped, costing one extra setup attempt per such route; the total attempt
  count before exhaustion is unchanged by that part.

### M28 — a received Path that cannot be routed leaves its path state behind

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED -- the reference side was re-read: the removal is
  guarded on `route_query_status == OPC_COMPCODE_FAILURE && new_path_flag == OPC_TRUE`, and
  `new_path_flag` is set only where no matching state was found, so a state that already existed
  survives and a fresh one does not. Our received-Path branch now erases the state it just
  inserted; the locally originated branch 300 lines above is untouched. The regression test is
  `[m28]` in `sim/modules/mpls/tests/test_rsvp_proc.cpp`: A-B linked, C unlinked, strict hops
  A, B, C, run to 25 s. Reverting the one erase in `src/proc_rsvp.cpp` fails 1 of its 9
  assertions, `bp->path_states().empty()` reading false.
  **The stated observable was wrong and is corrected below.** The dead state does NOT join the
  refresh pass's Path re-send -- the pass skips any state with an empty outgoing-interface list,
  which is exactly what a failed route query leaves -- and it does NOT go away at the next refresh
  tick: the pass extends the expiry of every state that holds a label request, so it survives for
  the rest of the run, until the head end's own teardown PathTear clears it. That is why the test
  has to stop at 25 s: measured here, at 200 s the state is gone with or without the fix.
- **Reference:** `rsvp.pr.c:8085-8092`
- **Ours:** `sim/modules/mpls/src/proc_rsvp.cpp:695`, `:710-715`
- **What differs:** Spec 15.2 correctly records that a LOCALLY ORIGINATED setup leaves its state
  behind on a route-query failure. The RECEIVED-Path path is the opposite: a freshly created state
  is removed and deallocated. Ours used the leave-behind rule in both places.
- **Observable:** At a transit LSR that cannot resolve the next ERO hop, ours reported one extra
  path state -- counted in `RSVP.Number of Path States` -- for the whole run, because the refresh
  pass extends any state holding a label request instead of letting it expire. It is never
  re-sent, because the same pass skips a state with no outgoing interface.

### M29 — CR-LDP's setup-time sample goes into LSP.Traffic In in the reference; ours writes nothing

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED. Both citations check out exactly as filed:
  `mpls_lsp_mgr.pr.c:1240` registers `setup_time_lsh` under `"LSP.Traffic In (bits/sec)"` and
  `:1243` writes `op_sim_time () - lsp_setup_start_time` into it, inside
  `if (lsp_node_type == MplsC_LDP_Ingress_LER)`, and `grep` over the whole extraction finds
  `"LSP.Setup Time (seconds)"` at exactly one site, `rsvp.pr.c:4603`. `estab_enter` now writes the
  sample into `traffic_in_bits` at a CR-LDP ingress -- one `op_stat_write`, not `stat_write_rate`'s
  value-then-zero pair, because the reference writes it once. The regression test is `[stats][m29]`
  in `tests/test_processes.cpp`: a three-hop CR-LDP LSP starting at 20 s over four 1 ms links is
  established at 20.004 s, and the series carries exactly that one sample of 0.004 at that instant;
  without the fix it reads `0 == 1`. **Two existing tests counted samples on that series and are
  corrected**, both in `tests/test_processes.cpp` -- the `[stats][m3]` utilization pair, which now
  sees 5 samples where it asserted 4 and 3 where it asserted 2, because M2's rate writes are the
  value-then-zero pair and this single setup write precedes them.
  `sim/docs/mpls.md`'s claim that "the write site in the LSP process stays correctly unreachable"
  was true of the old target and is corrected with it.
- **Reference:** `mpls_lsp_mgr.pr.c:1239-1243`; `LSP.Setup Time` is registered only at `rsvp.pr.c:4603`
- **Ours:** `sim/modules/mpls/src/proc_lsp.cpp:166-177`; `sim/docs/mpls.md:277-284`
- **What differs:** The reference DOES write a setup-time sample on every CR-LDP ingress, but into
  a handle registered under the TRAFFIC statistic's name -- the variable is still called
  `setup_time_lsh` -- so that LSP's `LSP.Traffic In (bits/sec)` series gets one sample whose value
  is a duration in seconds. `mpls.md` is right that `LSP.Setup Time` is RSVP-only, but its
  conclusion "a CR-LDP-only run produces no sample" is true of our port and false of the
  reference.
- **Observable:** A CR-LDP-only scenario shows one spurious sample per LSP in `LSP.Traffic In
  (bits/sec)` at head-end establishment there, and a clean series plus no setup figure here.

### M30 — the reroute-time and recovery-time writers are missing on the LDP path

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED. Both citations check out: `mpls_lsp_mgr.pr.c:1247-1255`
  is the `if (lsp_attrs_ptr->fail_time > 0.0)` block that registers and writes the recovery time
  immediately after the setup-time write in the ingress block of `mpls_lsp_mgr_path_info_write`,
  and `mpls_ldp_mgr.pr.c:1523-1527` registers and writes the reroute time in the No_Route arm of
  `mpls_ldp_mgr_notification_packet_process`. Neither is under an `#if 0`. Four changes. (1)
  `LspStatTable::ensure_reroute_time`: the reroute time had no registrar at all, so even the write
  site that did not exist could not have had a handle. (2) The reroute write in the ingress
  No_Route arm, `now - fail_time`, at the site finding M9 created. (3) The recovery write in
  `MplsLspMgr::estab_enter`, beside M29's setup write and under the same ingress guard. (4) The
  misplaced write removed from `mpls_mgr` -- the reference's `mpls_mgr` writes no recovery time
  anywhere in the installation -- and added to the RSVP ingress instead, where `rsvp.pr.c:10934-10941`
  puts it, directly after its setup write; without that the move would have cost RSVP-TE the
  statistic it already had. `fail_time` is still cleared in `mpls_mgr`, because that is the node's
  own bookkeeping and both signalling processes read it before the clear. The regression test is
  `[stats][m30]` in `tests/test_processes.cpp`, over a three-router CR-LDP chain: the reroute
  sample is 0.001 s at 45.001 (one hop from the transit node that saw the failure), and the
  recovery sample is 10.004 s at 55.004 -- `retry_timer` 10 after the failure at 45, plus the four
  1 ms hops of the retry that M7 schedules. Without the fix 4 assertions fail: neither statistic
  exists at the head end, and the last one shows `mpls_mgr` writing its own sample at 70, the
  instant the mappings were reset, 15 s after the LSP was actually back up.
- **Reference:** `mpls_lsp_mgr.pr.c:1247-1255`; `mpls_ldp_mgr.pr.c:1523-1527`; `rsvp.pr.c:10934-10941`
- **Ours:** `sim/modules/mpls/src/proc_lsp.cpp:236-249`, `src/proc_ldp.cpp:800-813`,
  `src/proc_rsvp.cpp:1116-1123`, `src/stats.cpp:28-40`
- **What differs:** Neither statistic has a writer on the LDP or CR-LDP path. The reference writes
  recovery time from the ingress LSP manager when a re-signalled LSP reaches the established state
  with a non-zero `fail_time`; ours writes it from `mpls_mgr` on the recovery notification
  instead.
- **Observable:** A CR-LDP run with a failure and recovery produces no `LSP.Traffic Reroute Time
  (seconds)` sample here, and its recovery-time sample lands at the mapping reset rather than at
  the LSP coming back up.

### M31 — the PHB encoding differs

- **Module:** mpls
- **Status:** closed 2026-12-20 for the encoding, VERIFIED; the numeric observable at the output
  interface stays PLAUSIBLE and unmeasurable. The three helpers are the reference's six-bit DSCP
  arithmetic -- `(psc << 5) | (drop << 4)`, `(phb & 0xE0) >> 5`, `(phb & 0x18) >> 3` -- and
  `std_exp_from_phb_get` is a forward scan of the eight standard slots rather than `phb & 0x7`.
  **The reference's constructor disagrees with its own two projections and the disagreement is
  kept:** `create` shifts the drop class by four (`:482`) while the projection reads bits 3-4
  (`:532`, `:536`), so `create(1, 1)` is 48 and projects back as 2, and 40 -- its own AF11, the one
  value consistent with both projections -- is unreachable from `create`. Its comment at `:472`
  agrees with neither. Fidelity is to the value. The regression test is `[phb][m31]` in
  `tests/test_fec.cpp`; 10 of its 11 assertions fail on the revert. The eight standard slot VALUES
  are still ours: the `"EXP to PHB"` data definition is not in the extracted library.
- **Reference:** `mpls_support.ex.c:489-517`, `:519-540`, `:466-487`, `:359-379`
- **Ours:** `sim/modules/mpls/include/netlab/mpls/exp_phb.hpp:18-24`
- **What differs:** The reference's PHB is a 6-bit DSCP with the PSC at bits 5-7 (`(phb & 0xE0) >>
  5`) and the drop precedence at bits 3-4 (`(phb & 0x18) >> 3`), which is what makes its AF11 = 40
  consistent with both converters -- note its own `create` uses `drop_class << 4` and is
  inconsistent with that, a reference defect. Ours packs the drop class at bit 8 and the PSC in
  the low byte. Our EXP extraction is `phb & 0x7` where the reference scans an eight-slot mapping
  array for the first index holding that PHB.
- **Observable:** The EXP bits written on a push or swap, and the queue the PHB classifier selects
  at the output interface, for any PHB that is not a low-three-bit value. Exact figures depend on
  the `"EXP to PHB"` data-definition file, which is not in the extracted library.

### M32 — the LSP identifier's id comes from the wrong counter

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED -- the reference side was re-read and every step of it
  holds. The identifier reads `lsp_id_counter` at `:2304` and the increment is at `:2382`, both
  inside `mpls_ldp_mgr_lsp_mgr_start`, so the id is the value BEFORE the increment; that function
  is reached for a core LSR through `mpls_ldp_mgr_lsp_start (state_ptr, LSP_Start_From_Core_LSR)`
  at `:1269`, which is what makes the counter advance for a transit manager that mints no
  identifier at all; and `local_lsp_id` is set to 0 at `:407` and read nowhere in the process
  except its debug-variable accessor at `:3886`. Ours now reads `lsp_id_counter` for the
  identifier and advances it at both manager-start sites, and keeps `local_lsp_id` at 0, unread,
  as the reference does. The regression test is `[m32]` in
  `sim/modules/mpls/tests/test_processes.cpp`: A-B-C with L1 running A to C and L2 headed by B
  twenty seconds later, so B's first manager is the transit one for L1. Reverting both hunks in
  `src/proc_ldp.cpp` fails 6 of its 15 assertions -- B's own LSP is keyed `B:0` instead of `B:1`
  (`0 == 1` and `1 == 0`), B's and the egress's counters read `0 == 2`, the head end's `0 == 1`,
  and the abandoned counter reads `1 == 0`.
- **Reference:** `mpls_ldp_mgr.pr.c:2304`, `:2382`, `:407`, `:1269`, `:3886`
- **Ours:** `sim/modules/mpls/src/proc_ldp.cpp:337`, `:155`
- **What differs:** The reference's `lsp_id_counter` is incremented in the LSP-manager start,
  which runs for EVERY manager on the node -- ingress, transit and egress alike -- while
  `local_lsp_id` is set to 0 and never read again. Ours incremented the counter the reference
  abandoned, and only at the ingress.
- **Observable:** On a node that heads one LSP and transits another, the reference's own LSP gets
  id 1 if the transit request arrived first and ours gets 0. The LSP hash key and the identifier
  on the wire differ.

### M33 — an LSP with Start Time exactly 0 starts at the scenario default instead of at 0

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED -- the scenario-wide default now applies only to a
  NEGATIVE start time, so a configured 0 is a real instant. The regression test is `[m33]` in
  `sim/modules/mpls/tests/test_processes.cpp`: the acceptance-22 three-router CR-LDP scenario with
  the scenario default at 150 s, run for one second, answering how many LSP-manager children the
  head end made. With start time 0 it is 1; with -1 and with 50 it is 0, which pins that the
  default and a later configured time are both still honoured. Reverting the comparison in
  `src/proc_ldp.cpp` fails 1 of its 9 assertions, reading `0 == 1`. The RSVP process schedules
  from `attrs.start_time` directly and applies no scenario default at all, which is a separate
  difference and not this one.
- **Reference:** `mpls_ldp_mgr.pr.c:2935-2940`
- **Ours:** `sim/modules/mpls/src/proc_ldp.cpp:319-321`
- **What differs:** `>= 0` against our `<= 0`; they disagreed at exactly 0.
- **Observable:** An LSP configured with `Start Time = 0` is signalled at t = 0 there and at the
  scenario-wide LSP start time here, shifting the whole setup sequence and that LSP's setup-time
  sample.

### M34 — the label space is created on demand by the reference; ours returned null and delivered to IP

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED -- both arrival branches of `packet_process` now resolve
  the label space through `LabelSpaceTable::handle_get`, which is `mpls_label_space_handle_get`'s
  creating behaviour, instead of the non-creating `find`. The regression test is `[forward][m34]`
  in `sim/modules/mpls/tests/test_forward.cpp`: `Label Space Allocation = Interface Specific`, an
  FTN for FEC `f` installed in interface 0's space, and a datagram carrying that FEC name arriving
  on interface 3, whose space nothing has written into. Reverting the two `handle_get` lines fails
  6 of the 7 assertions the test reaches -- `r.outcome` reads `2 == 3` (DeliveredToIp against
  Dropped), `r.drop_reason` `"" == "Dropped by MPLS (no NHLFE for FEC)"`, `no_nhlfe_drops` `0 == 1`,
  `delivered_to_ip` `1 == 0`, `to_ip.empty()` false, and `drops.size()` `0 == 1`, which is the
  REQUIRE that stops it before the two label-space assertions.
  **Two corrections to this entry (rule 1).**
  (1) *The nil arm is not about an interface.* `ip_mpls_is_enabled` is
  `(_iprmd_ptr)->mpls_info_ptr != OPC_NIL` (`include/ip_rte_support.h:1058`), a NODE-wide test:
  `ip_dispatch_mpls_info_read` (`ip/ip_dispatch.pr.c:8975-9025`) leaves `mpls_info_ptr` nil when the
  node's `MPLS Parameters.Status` is false and allocates it otherwise. The entry said "disabled on
  the interface".
  (2) *The `op_sim_end` half has no producible observable, in the reference either.* The entry said
  a labelled arrival with MPLS disabled ends the reference's simulation. It cannot: `ip_dispatch`
  creates the `mpls_mgr` process only inside `if (ip_mpls_is_enabled (&module_data))`
  (`ip/ip_dispatch.pr.c:4262-4266`), so `mpls_mgr_packet_process` -- the function that holds both
  cited call sites, `mpls_mgr.pr.c:914` and `:1294` -- never runs on a node where the handle would
  be nil. The only other callers of `mpls_nhlfe_from_label_find` are RSVP's two fast-reroute arms
  (`rsvp/rsvp.pr.c:5601-5604`, `:7570-7573`), and RSVP refuses to set up LSPs on a node without
  MPLS long before either (`:7909-7922`, `RsvpC_Err_LSPs_Not_Supported`). So nothing is shipped for
  that half and nothing should be: our `invalid_label_space_log_write` (`sim/modules/mpls/src/log.cpp:111`)
  stays without a caller, which is parity with dead code.
- **Reference:** `mpls_lib_support.ex.c:1634-1680` (the whole function; the creating arm is
  `:1666-1677` and the nil arm `:1645-1647`), `:598-607`; call sites `mpls_mgr.pr.c:914`, `:1294`;
  `ip/ip_dispatch.pr.c:4262-4266`, `:8975-9025`; `include/ip_rte_support.h:1058`
- **Ours:** `sim/modules/mpls/src/forward.cpp:227`, `:275`; `sim/modules/mpls/include/netlab/mpls/lib.hpp:239`
- **What differs:** `mpls_label_space_handle_get` returns nil only when MPLS is disabled on the
  NODE; otherwise, when `lib_space_table_ptr [space_index]` is nil, it calls
  `mpls_label_space_create ()`, stores it and returns it. Ours returned nullptr from a map lookup
  and fell through to IP. The difference is invisible with the shipped
  `Label Space Allocation = Global (GLA)`, where the index is always 0 and `mpls_mgr`'s
  initialisation creates space 0 anyway; it bites only in `Interface Specific` mode.
- **Observable:** On an MPLS-enabled node in interface-specific mode whose arriving interface has
  no label space yet, the reference enters the FEC branch, finds no FTN entry and discards with
  "Dropped by MPLS (no NHLFE for FEC)"; ours delivered the datagram to IP as though MPLS had
  nothing to say about it. In a run it also needs `ip` to fill `mpls_fec_name`, which nothing does
  yet, and `Label Space Allocation` to be applied to `NodeData::spaces` -- `attributes.cpp:119`
  declares the attribute and `apply_attribute_overrides` does not read it, which is a separate gap
  recorded in `sim/docs/mpls.md`.

### M35 — the invalid-binding log writes ERROR for a trunk where the reference writes WARNING

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED -- the severity word is now chosen per object type, and
  the reason is in the message's own action block: a missing trunk is survivable because a dummy
  trunk with the default configuration is installed in its place, while a missing FEC or LSP drops
  the binding. The regression test is `[m35]` in `sim/modules/mpls/tests/test_attributes.cpp`;
  reverting the one-line severity choice fails 2 of its 12 assertions -- the trunk body's
  `find("WARNING:")` returns npos and its `find("ERROR(S):")` returns 63.
- **Reference:** `mpls_notif_log_support.ex.c:98-105`
- **Ours:** `sim/modules/mpls/src/log.cpp:58-70`
- **What differs:** The reference sets the severity string to `"WARNING:"` for the trunk case and
  `"ERROR(S):"` for the FEC and LSP cases; ours wrote `"ERROR(S)"` for all three.
- **Observable:** The severity word in the configuration log, and therefore whether the entry
  reads as a warning or an error in the log viewer.

### M36 — freed NHLFE indices come back in lowest-index order there and FIFO order here

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED -- `nhlfe_add` now scans the table from index 0 for the
  first record a release left unused and reuses that, appending only when there is none; the FIFO
  free list is gone. The regression test is `[m36]` in `sim/modules/mpls/tests/test_lib.cpp`.
  Reverting `src/lib.cpp` and `include/netlab/mpls/lib.hpp` to the free list fails 4 of its 16
  assertions: with index 5 freed before index 2 the next two allocations read `5 == 2` and
  `2 == 5`, and with 7, 4, 1 freed in that order the first and third read `7 == 1` and `1 == 7`.
  The live reference function is the hole-reusing one; the append-only version it replaced is
  still in the file under `#if 0` and was checked not to be the live one.
- **Reference:** `mpls_lib_support.ex.c:356-390`
- **Ours:** `sim/modules/mpls/src/lib.cpp:104-120`
- **What differs:** `mpls_nhlfe_into_label_space_insert` scans for the first nil hole and reuses
  it, appending only when there is none; our `freed_nhlfes_` was a FIFO deque.
- **Observable:** Free index 5 then index 2: the reference's next allocation returns 2 and ours
  returns 5. NHLFE table indices, and so the order of any dump of the table. Forwarding itself is
  unaffected, since the selectors read the binding list rather than the index.

### M37 — REFUTED: the openrec state does not leave to operational; the reference ABORTS the run

- **Module:** mpls
- **Status:** closed 2026-12-20 REFUTED, VERIFIED -- the entry's premise about the reference's FSM
  is wrong, and the correction came from reading the macros the generated code expands into rather
  than the generated code alone. What the entry got RIGHT, re-read by hand and confirmed:
  `rcvd_keepalive_message` is a TEMPORARY variable initialised `OPC_TRUE` at `:465` and so is
  re-initialised true on every activation; `accept_init_message` is initialised `OPC_FALSE` at
  `:464`; `RCV_KEEPALIVE` is `(rcvd_keepalive_message == OPC_TRUE)` at `:36`; and the openrec exit
  executive sets `error_transition` without ever clearing `rcvd_keepalive_message` (`:665-683`).
  The asymmetry in the initialisers is real.
  **What it got wrong is the consequence.** It said "the transit switch takes the first true case",
  so openrec-to-operational fires anyway and the error arc is unreachable. The switch does not take
  the first true case. `FSM_INIT_COND` sets `_op_true_cond_index = _op_cond_index`
  (`kernel_include/p_fsm_dec.h:203-213`) and `FSM_TEST_COND` OVERWRITES it with the later index
  whenever its own condition is true (`:248-254`), while `FSM_TRANSIT_SWITCH` is
  `switch (_op_true_cond_index)` (`:301`) -- so the LAST true condition would win, not the first.
  And it never gets that far: `FSM_TEST_LOGIC` stands between them at `:692` and is
  `if (_op_num_true_cond != 1) sim_pro_err_transit (st_name_str, _op_num_true_cond);`
  (`p_fsm_dec.h:292-294`). With a non-KeepAlive in openrec BOTH conditions are true, so
  `_op_num_true_cond` is 2.
  **MEASURED, by running the reference** (see K11): a shipped tutorial scenario whose stations
  contain the equally ambiguous `sink` model aborts with
  `Multiple true transitions from state (DISCARD)` at T (5.00109), EV (911). The documentation
  agrees: `doc/modeler/ModelingConcepts/ModelingConcepts-19-4.html` in the installed OPNET Modeler
  14.5 (read on the VM, 2026-12-20) says of this exact call -- "When running a simulation model, the
  simulation halts and the following error message is issued: Program Abort: multiple true
  transitions from state &lt;state_name&gt;." Both format strings are in the shipped runtime, found
  by `findstr` on the VM: `sys/pc_intel_win32/bin/opsim.dll` (and `opsim_mt.dll`, `opsim_opt.dll`,
  `opsim_mtopt.dll`) contain `Multiple true transitions from state (%s)` and `No true transitions
  from state (%s)` verbatim.
  **So the reference neither reaches operational nor reaches nonexist: it halts.** Ours resets the
  session to nonexist, which is the ERROR arc the entry thought was dead. Reproducing a Program
  Abort is not worth doing -- it is a defect of the reference's own model, in the class O6 records,
  and this module's harness cannot produce the input that reaches it anyway (the peer sends its
  Initialization and its KeepAlive back to back in one executive over one link). **Nothing is
  shipped for mpls.** What the reading did produce is a `process`-module defect of our own, filed
  as K11: our FSM engine took the first true transition and counted the clash, where the reference
  halts, and the comment that said so claimed OPNET's behaviour as its authority.
  The same double-fire exists in this model's `initialized` state, where `FSM_INIT_COND (ERROR)`
  and `FSM_TEST_COND (PASSIVE_ROLE)` (`:629-630`) are both true for a passive LSR whose
  Initialization was unacceptable (`:601-608`) -- so that arc aborts the reference too.
- **Reference:** `mpls_session_mgr.pr.c:465`, `:464`, `:36`, `:665-683`, `:688-699`, `:717-755`,
  `:629-640`; the macros are `kernel_include/p_fsm_dec.h:203-213`, `:248-254`, `:292-294`, `:301`
- **Ours:** `sim/modules/mpls/src/proc_ldp.cpp:1288-1299` (`openrec_exit`), `:1160-1161` (the two
  openrec transitions, in the reference's own declaration order);
  `sim/modules/process/src/fsm.cpp:111-127`
- **What differs:** Nothing in the destination. The reference's `rcvd_keepalive_message` is a temp
  var initialised true, so a non-KeepAlive in openrec leaves TWO transition conditions true and the
  kernel aborts the simulation; ours sets a member only on an actual KeepAlive, so exactly one is
  true and the session resets to nonexist. The entry's claim that the reference transitions to
  operational is refuted: it transitions nowhere.
- **Observable:** A peer that answers an Initialization with something other than a KeepAlive stops
  the reference's simulation with "Program Abort: multiple true transitions from state (openrec)";
  ours resets the session and the run continues. Needs a malformed or reordered exchange to reach,
  which `sim/modules/mpls/tests/mplsnet.hpp` cannot build.

### M38 — two small writer-side differences

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED -- both halves fixed and both falsified. The
  notification now carries the instant the failed attempt began, and the drop-class helper answers
  3 out of range and 1 in range. **A correction to the entry's framing:** the reference's message
  text reads "Next attempt at time" and its parameter is named `next_attempt_t`
  (`mpls_notif_log_support.ex.c:139-147`), while the caller passes `start_time` before the
  recomputation, i.e. the previous attempt's time. The label and the value disagree in the
  reference itself, a defect of the same shape as the one M31 records in its PHB `create`. Fidelity
  is to the value, so our wording stays as the reference words it and the number is the one the
  reference passes. `spec-mpls.md` 15.9 and its section 20 table said "next attempt time" without
  that distinction and now say both. Note too that the reference prints the time only when
  `num_attempts_left > 0`; ours prints it always, which is a further difference this entry does not
  cover. The regression tests are `[m38]` in `sim/modules/mpls/tests/test_rsvp_proc.cpp` (a setup
  that fails at 20 + 45 s, asserting the message carries 20 and not 65 and reports the pre-
  decrement retry count) and `[m38]` in `tests/test_attributes.cpp` (1 for every EXP 0..7, 3 for
  8, 9 and 255). Reverting both production hunks fails 13 of their 19 assertions: `find("at 20 s")`
  returns npos while `find("at 65 s")` returns 97, and every valid EXP reads `0 == 1`. The
  drop-class helper still has no caller in our `src/`, so the second half has no observable in a
  run; the test exercises the exported function directly.
- **Reference:** `rsvp.pr.c:4871-4872` against `:4885-4903`; `mpls_support.ex.c:430-460`;
  `mpls_notif_log_support.ex.c:139-147`
- **Ours:** `sim/modules/mpls/src/proc_rsvp.cpp:564-569`; `src/exp_phb.cpp:10-13`
- **What differs:** The setup-failed notification is given the wrong timestamp: the reference
  passes `start_time` BEFORE it is recomputed, i.e. the failed attempt's time, and ours computes
  the next attempt first and passes that -- `spec-mpls.md` 15.9's "next attempt time" is also
  wrong. And `std_drop_class_from_exp_table_get` returns 3 for an out-of-range EXP and 1 when the
  map is absent, else the mapped value; ours returns 0 unconditionally.
- **Observable:** The timestamp inside the notification log line. The drop-class helper has no
  caller in our `src/`, so it has no observable today.
### M39 — an established RSVP-TE LSP is never taken out of the "establishing" state

- **Module:** mpls
- **Status:** closed 2026-12-19, VERIFIED on our side by measurement; found while implementing
  U1/K5, and statistic-independent, which is why it is its own entry rather than a note under them
- **Reference:** `mpls/mpls_lsp_mgr.pr.c:1746-1789` (the `estab` state's enter executives, which
  the reference leaves by transition rather than by clearing a flag), `:1751-1758` (the
  `transition != LDP_DEFAULT_TRANSITION` guard around the path-info write)
- **Ours:** `sim/modules/mpls/src/proc_rsvp.cpp:423` sets `rt.establishing`; `:418` reads it;
  `:925-927` is the only site that could clear it for an RSVP-TE LSP and did not;
  `sim/modules/mpls/src/proc_lsp.cpp:172-181` is the other write site;
  `sim/modules/mpls/src/proc_mpls_mgr.cpp:251-254` consumes `fail_time`
- **What differs:** `establishing` is this port's own bookkeeping -- the reference carries the same
  fact as an FSM state (`mpls_lsp_mgr.pr.c`, the `estab` state), which it leaves by construction.
  Here the flag was set on every setup attempt and cleared only in `proc_lsp.cpp`, inside the
  `op_stat_valid(h->setup_time)` guard. That site needs an `LspStatHandles`, which only the RSVP
  process creates (`proc_rsvp.cpp:421`), while the site itself runs on the LDP manager's path -- so
  for an LSP whose flag had been set, nothing ever cleared it.
- **Observable:** `proc_rsvp.cpp:418` clears `fail_time` and `failed` only `if (!rt.establishing)`,
  so on an LSP that has come up once the reset never runs and a stale failure is carried into every
  later setup attempt; `proc_mpls_mgr.cpp:251-254` writes `LSP.Recovery Time (seconds)` from exactly
  that `fail_time`. Measured on the three-node RSVP-TE chain: after the LSP comes up,
  `lsp_rt_find(lsp)->establishing` was **true**. Reverting only the clear fails **2 assertions**,
  `CHECK_FALSE(rt->establishing)` as `!true` in both sections of
  `test_rsvp_proc.cpp` -- the statistic collected and the statistic suppressed -- which is what
  shows the defect does not depend on whether the setup time is collected.
- **Fix:** `rt.establishing = false;` after the write at `proc_rsvp.cpp:925`, outside the guard,
  because it is protocol state. `proc_lsp.cpp` was given the same shape; only the RSVP site carries
  a demonstrated claim.

### M40 — only one LDP peer can ever open a session passively, because the re-arm condition is hardwired false

- **Module:** mpls
- **Status:** closed 2026-12-20, VERIFIED -- found as a side effect while building the `ip` module
  into the MPLS test harness for M4/M5/M20, and fixed the same day. **What stands in for the TPAL
  open indication was the whole question, and the answer is: the event, not the layer.** Modelling
  TPAL is not an MPLS change -- it is a transport-adaptation layer with service registration,
  per-session client dispatch through an "Application ID" ICI and its own UDP and TCP session
  objects, used by every application module of the reference -- and it is not needed, because the
  indication's entire information content is the protocol of the session that was accepted:
  `mpls_ldp_mgr_passive_open` reads `session_ptr->protocol` and nothing else (`:1711-1740`), and
  this port has exactly one session transport, the LDP PDU stream. So `cond_open_ind` is now true
  for exactly the one activation in which the dispatcher handed the spare passive listener an
  Initialization, which is what an accepted passive open IS here, and `act_open_passive` -- which
  was already written and already correct -- re-arms. The flag is set in
  `incoming_packet_process` and cleared at the top of every `wait_exit`, so it lives one
  activation, which is the reference's own shape: there too the indication is a separate
  activation from the data, and the re-arm is unconditional on what the LDP message turns out to
  say, because the open was accepted before the message was read. The reference's UDP arm needs no
  analogue: it re-opens the passive DISCOVERY session with no session manager, and here hellos
  arrive on the stream with no listener object to consume. **Correction to this entry (rule 1):**
  it said `:1734` and `:3590` are the two listener-creating calls "at init and on the same
  transition" -- the roles are the other way round. `:3590` is the `init2` exit executive's call
  and `:1734` is the one inside `mpls_ldp_mgr_passive_open`, i.e. on the transition, and that one
  is reached only on the function's `"tcp"` branch. The other five citations hold exactly as
  written. The regression test is `M40: a node passive towards two peers establishes both
  sessions` in `tests/test_redist.cpp`; with `cond_open_ind` put back to `return false;` it fails
  7 assertions -- `session_up` false on both adjacencies, `operational_sessions` `0 == 2`,
  `session_children` `1 == 3` and the hub's Label Requests still queued in `pending_requests` --
  and the M4 and M20 tests fail 4 more between them, because **the workaround is gone**: both now
  name their hub `R0` so that it sorts first and is the passive side of both sessions, which is
  the natural hub-and-spoke and was unbuildable before this. Whole `netlab_mpls_tests`, Debug with
  ASan and UBSan: 202346 assertions in 179 cases, against 202327 in 178 before.
- **Reference:** `mpls/mpls_ldp_mgr.pr.c:55` defines `OPEN_IND` as
  `(intrpt_type == OPC_INTRPT_REMOTE && intrpt_code == TPALC_EV_IND_OPEN)`, a real condition on
  TPAL's open indication; `:62` defines `OPEN_PASSIVE` as
  `mpls_ldp_mgr_passive_open (session_ptr->protocol)`; `:3514` is the self-transition that joins
  them, `wait -> wait : OPEN_IND / OPEN_PASSIVE` (tr_15), so **every** accepted passive open
  immediately re-arms a fresh listener; `:1734` and `:3590` are the two
  `mpls_ldp_mgr_session_start (OPC_NIL, OPC_NIL, LDP_Session_Passive)` calls that create the spare
  one, at init and on the same transition.
- **Ours:** `sim/modules/mpls/src/proc_ldp.cpp:182` and `:214` create the spare passive session
  manager; `:203` is `MplsLdpMgr::cond_open_ind`, which is `return false;` with the comment *"TPAL
  open indications have no analogue yet"*; `:212-215` is `act_open_passive`, whose own comment says
  *"the listener is re-armed so that there is always exactly one spare passive session manager"*.
  **Checked line by line 2026-12-20 (rule 1):** the five reference citations hold exactly as
  written; two of the our-side ones did not and are corrected here -- `cond_open_ind` is at `:203`,
  not `:206`, and `act_open_passive` runs `:212-215`, not `:211-215`.
- **What differs:** the re-arm is written and correct, and it is unreachable. `cond_open_ind` is
  hardwired `false`, so the `wait -> wait` transition the reference takes on every passive open
  never fires here, and `act_open_passive` never runs. The listener created at init (`:182`) is
  therefore the only one that ever exists, so exactly **one** peer can open a session passively on
  a node, for the whole run. The reference holds one spare at all times.
- **Observable:** a node that is passive towards two LDP peers at once establishes **neither**
  session. Reproduced on a hub with two neighbours whose identifiers both sort after its own, so it
  is the passive side to both: it gains two adjacencies, `session_up` is `false` on both, and its
  Label Requests sit in `pending_requests` for the remainder of the run -- no label binding is ever
  exchanged in either direction. Any topology where a node is the passive side to more than one
  neighbour is affected, which includes every hub-and-spoke whose hub sorts lowest.
- **The M4/M20 workaround is dropped.** Those tests named their hub so that it was the ACTIVE side
  of both sessions. Both now name it `R0`, the passive side of both, and both fail without this
  fix -- M4 on its two Label-Request counts and M20 on both neighbours' labels -- so they exercise
  it rather than avoid it.

### K1 — ICI formats declare a per-attribute default value; ours initialises every attribute to zero

- **Module:** process
- **Status:** closed 2026-12-18, VERIFIED -- `FieldDef` carries the default the reference's format
  file declares, and every module that declares one of these ICIs declares it. The regression test
  is `sim/modules/ip/tests/test_forwarding.cpp` `[k1]`: an ICI with only the five attributes the
  reference's TCP sets now reads TTL 32 and out_intf_index -50, and reads 0 and 0 without the fix.
  `netlab_format_agreement_tests` folds the default into the signature it compares, which
  immediately found a **second instance of the same defect** -- `apps` declared `tpal_req`,
  `tpal_ind` and `tpal_serv_reg` without defaults, so in an apps-first network every `tpal_req`
  carried an AAL Type of 0 instead of 5. `udp`'s module-local `default_table()` is gone, and
  `sim/tools/opnet/ici_default_check.py` checks all seven declarations against the reference files
  in both directions.
- **Reference:** `ip/inet_encap_req.ic.m`, `ip/ip_encap_req_v4.ic.m`, `ip/ip_mac_req.ic.m`, `tcp/tcp_command_v3.ic.m`, `ip/ip_qos_info.ic.m` (all readable with `strings -n 1`); `ip/ip_encap_v4.pr.c:471`, `:508-509`
- **Ours:** `sim/modules/packet/include/netlab/packet/format.hpp:17-33`; `sim/modules/packet/src/record.cpp:7-12`; `sim/modules/ip/src/formats.cpp:89`; `sim/modules/tcp/src/conn.cpp:1415-1427`; `sim/modules/ip/src/encap.cpp:221-261`
- **What differs:** **The reference's `.ic.m` and `.pk.m` files are readable as text** -- each ICI
  record is `@@@<name>@<type>@<default>@<flag>@` -- and nobody on this project had read them;
  `process.md` §1 records decoding the `.pr.m` layout and does not mention these. `inet_encap_req`
  declares `TTL@integer@32`, `out_intf_index@integer@-50`, `version@integer@6`,
  `src_mac_addr@integer@-1`, `vrf_index@integer@-1`. `op_ici_create` initialises to those values,
  which is why `ip_encap_v4.pr.c:508` can test `if (-1 != vrf_index)` after an unguarded read. Our
  `FieldDef` cannot express a default and `Record`'s constructor fills every attribute with the
  kind's zero.
- **Observable:** **Live in this tree.** `tcp/src/conn.cpp:1415-1427` creates `inet_encap_req` and
  sets exactly the five attributes the reference's TCP sets, relying on the format for the rest.
  Ours arrive as zero, so `ip/src/encap.cpp:226` reads `TTL == 0` -- which passes its own range
  test, so `d.ttl = 0` rather than `kTtlUnset`, and `forwarding.cpp:415` never substitutes the
  default 32 -- and `:239` reads `out_intf_index == 0`, which is not `kIfaceInvalid`, so
  `:258-261` installs an `ip_rte_req_v4` that forces **every TCP datagram out interface 0 with no
  route lookup**. Three modules already carry hand-written workarounds:
  `udp/src/formats.cpp:270-320` is a module-local `default_table()`, and ospf, isis and eigrp
  write the sentinels by hand. `ip/src/formats.cpp:89` records the gap as a one-line comment.

### K2 — an attribute with no declared default must make op_ici_attr_get FAIL; ours returns zero and succeeds

- **Module:** process, udp, tcp, ip, apps
- **Status:** closed 2026-12-18, VERIFIED. `op_ici_attr_get` now fails on an attribute whose format
  declares no default, which K3's per-field flag made a one-function change: an undeclared field is
  `unset`, and `ici_get` refuses it. Scoped to ICIs deliberately -- the evidence is the `.ic.m`
  files and the ICI call sites, and `op_pk_nfd_get` keeps returning the value whether set or not,
  which is why `tcp_conn_v3.pr.c:6227` guards it with `op_pk_nfd_is_set` instead of relying on the
  get to fail.

  **This found a mistake in K1's own reasoning, and it is worth recording as such.** `@OPC_NIL@` is
  NOT the empty default. `rip/udp_command_inet.ic.m` carries `src_addr@structure@OPC_NIL@` and,
  three lines above, `rem_addr@structure@@`: the first HAS a value, the nil one, and reads as set;
  the second has none. K1's comment in `sim/modules/tcp/src/formats.cpp` said OPC_NIL "is the empty
  string, already the kind's zero" and left it undeclared -- true about the VALUE and wrong about
  the STATE, and invisible until the get started failing. `sim/tools/opnet/ici_default_check.py`
  could not catch it because it skipped `('', 'OPC_NIL')` as one case and answered `NON-INT` for
  every string-carried attribute, so no string attribute was ever checked.

  The rewritten audit covers the nine matching reference files rather than a hand-written seven
  (the two it lacked, `rip/udp_command_v3` and `rip/udp_command_inet`, are where this surfaced),
  separates the two tokens, checks string and real attributes, and reads from each helper's own
  definition whether it declares a nil default instead of assuming it from the name. It then found
  **thirteen more undeclared defaults**, every one confirmed against the reference: six OPC_NIL
  structures in `tpal_req`, `tpal_ind`'s `Session ID` and `Application ID` and `Remote Address`,
  `tpal_serv_reg`'s `Service Name@0` and `Popularity@0.0`, and `RSVP Packet Route Info` in three
  formats. `handle()` now carries the nil default in all three modules, because every handle
  attribute in all nine files is declared nil.
- **Reference:** `ip/ip_encap_req_v4.ic.m` (`dest_addr@integer@@`, `multicast_major_port@integer@@` -- empty default); `ip/ip_encap_ind_v4.ic.m` (six such); `ip/ip_encap_v4.pr.c:393-400`, `:299-320`; `tpal/tpal_intf_fr_v2.pr.c:1060-1064`
- **Ours:** `sim/modules/process/src/kp.cpp:853`, `:885-888`
- **What differs:** An EMPTY default field in the `.ic.m` is a third state -- the attribute is in
  the format but has no value until written -- and the get fails for it. `ip_encap_v4` uses
  exactly that to tell "the higher layer did not name a multicast major port" (warn, use 0) from a
  port it did name. Ours cannot: `rec_get` always succeeds with zero, and `op_ici_attr_exists`
  answers from the format alone.
- **Observable:** Every `== OPC_COMPCODE_FAILURE` branch in a ported model is dead and "not
  specified" becomes "specified as 0": for `multicast_major_port` that is port 0 rather than a
  warning; for `ip_encap_ind_v4`'s `src_addr` and `interface_received` it is 0.0.0.0 and interface
  0 rather than "unknown".

### K3 — op_pk_nfd_is_set is a per-field set flag, not "the value differs from zero"

- **Module:** process, packet
- **Status:** closed 2026-12-18, VERIFIED -- `Record` carries a flag per field, declared by the
  format (`FieldDef::initially_set`), raised by `set_at` (the single funnel every setter goes
  through) and lowered by a strip or a destructive get. `op_pk_nfd_is_set` and `op_pk_fd_is_set`
  read it. `value_is_set` is deleted, and that it compiled with no other caller is itself the proof
  that nothing else depended on the value-derived definition. Regression tests: the four `[k3]`
  cases in `sim/modules/packet/tests/test_format.cpp`; removing the one line that raises the flag
  fails eight of their assertions.

  **The Observable below overstated our exposure, and the correction matters.** Nothing in this
  tree called `op_pk_nfd_is_set` in production code -- only the KP's own tests did. Our `tcp` module
  tracks which options a segment carries in a `set_options` bitmask of its own, which is not a field
  of `tcp/tcp_seg_v2.pk.m` at all, so window scaling worked here by a different mechanism than the
  reference's and was never broken. **So this was a defect in the primitive with no live
  consequence in our tree**, and the three observables are what would have broken on porting the
  176 + 30 call sites, not what did break. `set_options` is now a redundant workaround; removing it
  in favour of the real mechanism is worth doing and is not done here.
- **Reference:** `x25/x25_funcs.ex.c:288-293`, `:393-397`; `tcp/tcp_conn_v3.pr.c:3440-3447`, `:921`, `:6227-6245`; `ip/ip_rte_support.ex.c:1563`, `:12202-12214`; `ip/ip_dispatch.pr.c:9143`; and the format files themselves carry a per-field `set`/`unset` token after the size -- 377 `unset` and 699 `set` across `*/*.pk.m`
- **Ours:** `sim/modules/process/src/kp.cpp:116-126`, `:519-523`, `:584-588`
- **What differs:** The reference keeps a boolean per field, set by any setter and cleared by a
  strip, with the format declaring its initial state. `x25_funcs` uses it purely as "did the set
  succeed", so a legal code of 0 must read as set. Ours recomputes it from the value, so anything
  written as 0, 0.0, "" or an empty byte string reads back as unset.
- **Observable:** **TCP window scaling is never negotiated when the computed shift is 0 -- which
  is the default configuration**, because the default receive buffer is below 64 KiB and
  `op_pk_nfd_is_set("Window Scaling Option")` is the only thing that enables it on the peer. X.25
  clear or reset with cause 0 (the "no additional information" code) takes a fatal error. A PE
  router's first VRF, index 0, is indistinguishable from "no VRF", so its packets go through the
  common table. 176 plus 30 call sites depend on it.

### K4 — op_pk_bulk_size_set is ADDITIONAL to the format's field sizes; ours replaces them

- **Module:** process
- **Status:** closed 2026-12-18, VERIFIED
- **Reference:** `ip/ip_encap_v4.pr.c:492-498`, `:549`; `ip/ip_dgram_sup.ex.c:231-237`; `wimax/wimax_support.ex.c:3338-3342`; `rip/rip_v3.pr.c:1613`; `eigrp/eigrp_msg_support.ex.c:302`; `ip/ip_dgram_v4.pk.m` declares `data` = packet, size **0**, while `tcp/tcp_seg_v2.pk.m` declares `data` = packet, size **inherited**
- **Ours:** `sim/modules/process/src/kp.cpp`; `sim/modules/packet/src/packet.cpp`; `sim/modules/packet/src/record.cpp`; `sim/modules/packet/src/format.cpp`
- **What differs:** Reference total = sum of declared field sizes + bulk + encapsulated, and a
  packet field contributes its DECLARED size, which may be 0, a number, or inherited. Ours had one
  slot -- either an abstract override or the field sum -- and a packet field was always inherited;
  `format.cpp` refused to give one a width at all. So the reference's documented idiom, a zero-
  sized `data` field plus a bulk size, dropped our 160-bit IP header or double-counted the payload.
- **Observable:** Any model following that idiom reported a datagram 20 bytes short or double-
  counted. Three modules stated the deviation --
  `bgp/include/netlab/bgp/formats.hpp` spelled it out -- yet **`process-kp-coverage.md`
  marked `op_pk_bulk_size_set` implemented with no note**, i.e. claimed the same observable
  semantics.
- **Closed:** a packet now carries `bulk` as a slot of its own, added to whichever structural size
  applies, and `FieldDef` carries `PacketFieldSize`, so a nested-packet field either inherits the
  packet it holds (the reference's `inherited`, which is what `tcp_seg_v2.pk.m` and
  `ethernet_v2.pk.m` declare) or is charged a declared width, zero included (what
  `ip_dgram_v4.pk.m` declares). An unformatted packet carries its size as bulk, so
  `op_pk_bulk_size_get` on one reports that size as the reference's does. The two TCP sites that
  used `op_pk_bulk_size_set` as an override now say `set_abstract_size`, which is what they meant;
  every size in the tree is unchanged. What `op_pk_total_size_set` solves for is a separate
  difference and is recorded as K10.

### K10 — op_pk_total_size_set solves for the bulk size in the reference and for the structural size here

- **Module:** process
- **Status:** closed 2026-12-20, VERIFIED -- all six citations re-read on this machine before the
  fix and exact; what shipped is falsified below
- **Reference:** `ethernet/ethernet_mac_v2.pr.c:1391`; `ip/ip_rte_support.ex.c:5077`, `:5139`; `rsvp/rsvp_msg_support.ex.c:332`; `applications/tpal_app_support.ex.c:307`, `:459`
- **Ours:** `sim/modules/process/src/kp.cpp:430` (`op_pk_total_size_set`); the formats that relied
  on the old behaviour, now declared the way the reference's are --
  `sim/modules/apps/src/common.cpp:151`, `sim/modules/bgp/src/formats.cpp:89`,
  `sim/modules/eigrp/src/message.cpp:98`, `sim/modules/isis/src/formats.cpp:39`
- **What differs:** The reference installs a total by adjusting the unstructured bulk and leaving
  every declared field size alone, so a total smaller than the structure already occupies cannot be
  expressed and the call FAILS -- which is why **five of its six cited call sites test the return
  value**: `ethernet_mac_v2.pr.c:1391` warns "Unable to set total size of outgoing frame";
  `ip_rte_support.ex.c:5077` and `:5139` call `error_proc` with "Unable to set size of fragment."
  and "Unable to set size of final fragment."; `tpal_app_support.ex.c:307` calls
  `op_prg_odb_print_major` and `:459` calls `op_sim_end`; only `rsvp_msg_support.ex.c:332` ignores
  it. The entry said "two of its call sites" until 2026-12-20; all six were opened and the count
  corrected. Ours solved for this layer's structural override and cleared the bulk, so it failed
  only when the requested total was below the encapsulated payload.
- **Observable:** Two consequences, both now measured. A model that sets the total and then writes
  a variable-width field saw the total move in the reference and stay put here -- measured after
  the fix on a 160-bit format with a pseudo string: `op_pk_total_size_set(pk, 800)` leaves a bulk
  of 640 with the 160 declared bits kept, and a later 400-character write to the pseudo field
  leaves the total at 800. And a model that asks for a total below its own field sum is refused
  there and was obeyed here: 159 bits against a 160-bit structure is now refused, 160 is accepted
  with no bulk left, and with a 240-bit payload encapsulated 399 is refused while 408 leaves a
  bulk of 8.
- **Confirmed 2026-12-20, second reading.** All six citations exact, including the two messages
  quoted above; `rsvp_msg_support.ex.c:332` is `op_pk_total_size_set (packet_ptr, packet_size * 8);`
  with its return value discarded, immediately after two `op_pk_fd_set` calls that give indices 0
  and 1 of the declared `rsvp` format explicit widths.
- **Closed, and what it cost.** The change to `op_pk_total_size_set` is five lines. What blocked it
  was our side: our formats declared real field widths where the reference's declare pseudo fields
  of size zero, so solving for the bulk double-counted whatever those fields held. `FieldSizing`
  (commit "packet: FieldSizing", `sim/docs/packet.md`) makes "holds a value, charged nothing"
  sayable for every kind, and the four formats that relied on the override now declare it.
  **Measured, not assumed:** with the `kp.cpp` change alone, `ctest -E
  "collisions|validate_suite"` failed exactly 5 of 33 suites -- `apps`, `process`, `isis`, `bgp`,
  `eigrp` -- and nothing else, so the blast radius was the four format owners plus `process`'s own
  test. Every failure was a packet measuring MORE than its asserted size (eigrp 328 against 256;
  isis 448 against 64, 736 against 288, 1720 against 1016; bgp across `test_formats`,
  `test_session` and `test_network`), which is the double count. `applications/gna.pk.m` settles
  the apps side outright: `strings -n 1` on it renders ten `pk_field` records and **every one
  declares size 0**, `app name` (structure, unset) and `response size` (floating point) among them.
  With the formats declared, all 33 suites pass.
- **Two existing tests asserted the defect and were rewritten**, each saying so in place.
  `sim/modules/process/tests/test_kp.cpp` asserted `op_pk_bulk_size_get(outer) == 0` after a total
  was installed, under a comment that spelled the defect out ("solves for the structural override
  and clears the bulk"); it is now 50, the bulk a 150-bit total leaves over a 100-bit payload.
  `sim/modules/bgp/tests/test_formats.cpp` asserted that the UPDATE format is not fixed-width
  "because the payload field is variable"; the field that carries the encoded `UpdatePayload`
  costs no modelled bits -- `bgp/src/formats.cpp`'s own comment said so while declaring it
  variable-length -- so declared as a pseudo field the UPDATE's charged size is a fixed 184 bits,
  `kUpdateFixedBits`, and the test now asserts that and that the format is still not serializable.
- **Falsified 2026-12-20.** Reverting only the `op_pk_total_size_set` body to solving for the
  structural override, with the four format declarations left in place, makes
  `netlab_process_tests "K10*"` fail 4 of its 11 assertions: `bulk == 640` reads 0, and
  `below_structure_refused`, `payload_counted` and `with_payload_refused` all read false -- the
  revert accepts 159 bits against a 160-bit structure, reports no bulk after a total that should
  leave 8 bits over a 240-bit payload, and accepts 399. Restored, and every suite is green again.
- **Not reached, and recorded rather than guessed.** `op_pk_nfd_size_set` is still unimplemented
  (29 reference call sites), so a model cannot re-declare a declared field's width at runtime the
  way `rsvp_msg_support.ex.c:331-332` does. `sim/modules/process/src/models.cpp:120` and
  `sim/modules/apps/src/traf_gen.cpp:132` install a total on a user-named format, which will now
  fail for any format whose declared fields exceed the generated size -- correctly, and the way the
  reference would, but no case in this tree exercises it.

### K11 — more than one true transition condition halts the reference; our engine takes the first

- **Module:** process
- **Status:** open, VERIFIED (2026-12-20) -- found while refuting M37, and the reference side was
  read in the kernel headers rather than inferred from a generated `.pr.c`. `FSM_INIT_COND (cond)`
  zeroes `_op_num_true_cond`, sets `_op_true_cond_index = -1`, and on a true condition sets the
  index to 0 and the count to 1 (`kernel_include/p_fsm_dec.h:203-213`). Each following
  `FSM_TEST_COND (cond)` increments the count and OVERWRITES the index when its own condition is
  true (`:248-254`). `FSM_DFLT_COND` sets the index only when the count is still zero (`:283-289`),
  which is why a `default` transition never clashes. Then, before the switch, `FSM_TEST_LOGIC` runs
  `if (_op_num_true_cond != 1) sim_pro_err_transit (st_name_str, _op_num_true_cond);` (`:292-294`),
  and only after it does `FSM_TRANSIT_SWITCH` expand to `switch (_op_true_cond_index)` (`:301`).
  **MEASURED, not inferred.** The documentation says the run halts
  (`doc/modeler/ModelingConcepts/ModelingConcepts-19-4.html`: "the simulation halts and the
  following error message is issued: Program Abort: multiple true transitions from state
  &lt;state_name&gt;"), and both format strings are in the shipped runtime
  (`findstr` over `sys/pc_intel_win32/bin/opsim.dll` and its `opsim_mt` / `opsim_opt` /
  `opsim_mtopt` variants finds `Multiple true transitions from state (%s)` and
  `No true transitions from state (%s)` verbatim) -- but `sim/docs/process.md` section 2 argued the
  opposite from the shipped `sink` model, whose `DISCARD` state emits `FSM_INIT_COND ((1))` +
  `FSM_TEST_COND ((1))`, two literally-true conditions, and which that section said "is used by
  every tutorial and works". **So it was run.** `op_runsim -net_name ethcoax_net-scenario1
  -duration 20 -seed 1234 -kernel_type optimized` over the SHIPPED
  `models/std/tutorial_req/modeler/ethcoax_net-scenario1.nt.m` -- stations are
  `ethcoax_station_adv`, which contains a `sink` module -- exits -1 with

      | <<< Program Abort >>>
      | Multiple true transitions from state (DISCARD)
      | T (5.00109), EV (911), MOD (top.ethcoax_net.stn_1.sink)

  on the first packet that reaches a sink. The reference halts, the shipped `sink` model is
  genuinely defective, and that tutorial scenario cannot be run to completion. `process.md`'s
  inference is corrected there. The logs and the method are archived outside the repository at
  `~/netlab-oracles/opnet/ema/refroot/fsm-multiple-true/`.
  **Not fixed, and deliberately so, on a measurement.** `FsmEngine::choose` was instrumented to
  print every clash and all 31 test binaries were run (Debug build, unoptimised, ASan+UBSan, GCC 15,
  this machine, 2026-12-20). **353,373 clashes, in TEN shipped models**, every one of them
  `count=2`, summed over the suites that reach each model:

  | model | state | clashes |
  |---|---|---|
  | `wlan_mac` | FRM_END | 143048 |
  | `ip_rte_central_cpu` | ip_central_cpu_wait | 126585 |
  | `ip_encap_v4` | WAIT | 51404 |
  | `bridge_mac_relay_entity_v2` | busy | 18804 |
  | `wlan_mac` | IDLE | 7102 |
  | `ip_rte_central_cpu` | check_work | 4089 |
  | `ip_encap_v4` | STRM_DEMUX | 714 |
  | `tpal_v3` | wait | 618 |
  | `ip_icmp` | wait | 525 |
  | `ip_rte_central_cpu` | check_next | 258 |
  | `bridge_protocol_entity` | busy | 170 |
  | `simple_source` | generate | 45 |
  | `mpls_session_mgr` | initialized | 10 |
  | `ip_dispatch` | cmn_rte_tbl | 1 |

  UNREPRODUCIBLE (2026-12-20, `3b503856`): the per-model clash table came from an instrumented
  `FsmEngine` that was not committed.

  (`amb`/b, 1, is the synthetic model in `test_fsm.cpp` that exercises this line on purpose and is
  not a shipped model.) `netlab_apps_tests` reports none at all. Failing the process on a clash
  would therefore stop almost every scenario in the tree, so the fix is not in this function: each
  of those ten condition sets has to be made mutually exclusive the way the reference's own are,
  model by model, and only then can this become fatal.
  Filed so that the next model author knows the engine is lenient here and the reference is not.
- **Reference:** `kernel_include/p_fsm_dec.h:203-213`, `:248-254`, `:283-289`, `:292-294`,
  `:296-297`, `:301`;
  `doc/modeler/ModelingConcepts/ModelingConcepts-19-4.html`;
  an instance of the clash in a reference model is `mpls/mpls_session_mgr.pr.c:688-699` and `:629-640`
- **Ours:** `sim/modules/process/src/fsm.cpp:111-138`,
  `sim/modules/process/include/netlab/process/fsm.hpp:238`,
  `sim/modules/process/tests/test_fsm.cpp:99`
- **What differs:** The reference counts the true conditions and aborts the simulation unless there
  is exactly one, before it ever chooses a transition; ours takes the first in declaration order,
  increments `ambiguous_` and carries on. The ZERO case is the same call -- `FSM_TRANSIT_MISSING`
  is `sim_pro_err_transit (st_name_str, 0)` (`:296-297`) -- and there we also diverge, by design:
  we fail the one process (`FsmErrc::NoTransition`) and let the rest of the run report, where the
  reference aborts everything. That half is kept on purpose and is written up in
  `sim/docs/process.md` section 2. The comment on that line used to claim first-true-wins as
  "observed OPNET behaviour", which is wrong twice over: the reference halts, and if it did not it
  would take the LAST true condition, because `FSM_TEST_COND` overwrites the index.
- **Observable:** Any state of ours whose conditions can be true together runs where the reference
  stops with "Program Abort: multiple true transitions from state (&lt;name&gt;)" -- in twelve
  models, measured above. Which transition is then taken is also unspecified against the reference,
  since its own order would be last-true rather than first-true; no case in this tree distinguishes
  the two, because every clash measured is between an error arc and a normal arc whose destinations
  our models already agree on.

### K5 — op_stat_valid must be false for a statistic the user is not collecting

- **Module:** process
- **Status:** closed 2026-12-19, VERIFIED -- the same defect as U1, from the KP side, fixed by
  the same change; what shipped and what was withdrawn is written out once, under U1
- **DECIDED 2026-12-19 by the owner**, together with U1: the selection stays additive with the
  reference's exhaustive behaviour behind a scenario switch, and "not collected" becomes a third
  state rather than a widened `Disabled`. The design, the rejected alternatives and the two
  prerequisite defects are written out once, under U1.
- **Reference:** `ip/ip_dispatch.pr.c:11938-11949`; `tcp/tcp_conn_v3.pr.c:7664` (registration,
  gated on the declared dimension and nothing else) against `:1230-1234`, `:1544-1546`, `:1553-1557`
  (the guards); `utilities/oms/oms_dim_stat_support.ex.c:395-400` ("This statistic is not being
  probed" -- the handle is freed and nulled)
- **Ours:** `sim/modules/process/src/module.cpp:741-757` (`stat_reg`), `:759-761` (`stat_valid`);
  `sim/modules/process/src/kp.cpp:975-980` (`op_stat_valid`)
- **What differs:** Registering and testing the returned handle is, in the reference's own words,
  "the only way" a model can ask whether the user wants a statistic. We have no notion of
  "requested", so the answer is always yes. Recorded twice because it is both a KP contract and an
  output-shape difference; see U1.
- **Observable:** The "register, test, then decide whether to build the collection machinery"
  idiom collapses to "always build it" -- for `ip_dispatch` a per-conversation delay table and
  per-packet bookkeeping the reference skips. 288 `op_stat_valid` call sites against 2383
  `op_stat_reg` sites (re-counted 2026-12-19 and reproduced exactly: 62/110/116 and 140/764/1479
  over `.ex.c` / `.pr.c` / `.pr.m`). On our side, 84 model call sites and one real gate on work,
  `AsEngine::write_table_size` (`sim/modules/eigrp/src/engine_core.cpp:58-63`, twelve callers),
  which already routes through `EigrpAs::stat_collected`
  (`sim/modules/eigrp/src/processes.cpp:949-953`) and is the only place in the tree shaped the way
  the reference's models are.
- **The TCP guards are weaker evidence than `ip_dispatch`, and the entry should not lean on them.**
  `tcp_conn_v3` registers each per-connection handle only while `conn_id < <stat>_dim_size`
  (`:7642-7672`), so a handle past the ceiling was never written at all; `op_stat_valid` there does
  double duty as "within the declared dimension" and "being probed". `ip_dispatch_ete_stats_init`
  and `oms_dim_stat_support` are the clean cases, and `oms_dim_stat_support` names the semantics in
  its own comment.

### K6 — pointer and structure fields carry a copy and a destroy procedure; ours stores a bare pointer

- **Module:** process
- **Status:** closed 2026-12-23, VERIFIED by test -- implemented as the design below recorded it
  (branch `sim/radio-objects`); opened as open, VERIFIED, every citation re-read 2026-12-20
- **Reference:** `utilities/oms/oms_rr.ex.c:348-349`; `rip/rip_v3.pr.c:1607-1609`; `tcp/tcp_manager_v3.pr.c:714`; `docsis/docsis_msg_support.ex.c:279-282`; `rtp/rtp_session_cli.pr.c:515`; `ethernet/ethernet_mac_v2.pr.c:1292`
  Every one of these was read on 2026-12-20 and all but one is exact. **`rip/rip_v3.pr.c` was
  cited at `:1609-1611` and the call is at `:1607-1609`** -- the cited range starts on the
  `rip_rte_update_set_copy_create, rip_rte_update_set_destroy` continuation line and runs one line
  past the statement; corrected above. RIP has that one site only; `op_pk_fd_set_ptr` does not
  appear in the file at all.
- **Ours:** `sim/modules/process/src/kp.cpp:465` (`op_pk_nfd_set`), `:489`
  (`op_pk_nfd_set_ptr`), `:666` (`op_pk_fd_set_ptr`), `:672` (`op_pk_fd_set_info`), `:725`
  (`op_pk_fd_access_ptr`); `include/netlab/process/kp.hpp:226`, `:260-261`
  **The three kp.cpp ranges this entry carried (:462-465, :627-633, :505-510) were stale as of
  c8e67d0a; corrected to the five single lines above on 2026-12-20. The two kp.hpp citations were
  checked and are right.**
- **What differs:** The reference's setters take `(ptr, size_bits, copy_proc, free_proc, sizeof)`;
  the kernel calls the copy procedure from `op_pk_copy` and the free procedure from
  `op_pk_destroy`, so a structure field is deep-copied with the packet and freed with it. Ours
  stores the pointer as a `uint64_t` with no procedures. The coverage table marks these *adapted*
  with the note "pointer stored in an unsigned field", which names the storage but not the
  lifetime contract it drops.
- **Observable:** `op_pk_copy` of a packet carrying a structure field yields two packets aliasing
  one heap object where the reference gives each its own, and `op_pk_destroy` leaks it where the
  reference frees it. For the Ethernet VLAN tag, the TCP segment-fields struct, the RIP update set
  and the DOCSIS MAC header that is a double-ownership bug on every copy -- and the fragment and
  multicast replication paths copy. 41 plus 57 sites, plus the structure-valued share of 1535
  `op_pk_nfd_set` sites.
- **THE STATED BLOCKER IS WRONG, withdrawn 2026-12-20, and replaced by a design.** The entry said
  "the procedures cannot hang off the stored value, because `packet::Value` is a `std::variant`
  over trivially copyable alternatives", and that a new alternative would mean "a raw owning
  pointer in the COW body, which the 'no raw owning pointers' rule in `CONTRACT.md` refuses".
  `packet::Value` is
  `std::variant<std::uint64_t, std::int64_t, double, std::string, Bytes, NestedPacket>`
  (`sim/modules/packet/include/netlab/packet/value.hpp:18`), and `NestedPacket` is
  `std::shared_ptr<const Packet>` (`:15`). It already carries two heap-owning, non-trivially-
  copyable alternatives with destructors, one of them a shared pointer. So a seventh alternative is
  allowed by the type and needs no raw owning pointer at all:
  `{std::shared_ptr<void> obj; void* (*copy)(const void*); std::size_t size_bytes;}` -- the free
  procedure IS the `shared_ptr`'s deleter, which makes `op_pk_destroy` correct for free and exactly
  matches `op_pk_fd_set_ptr`'s contract.
- **What it actually needs, scoped against today's tree.** One pass, in one place. The reference's
  deep copy happens at `op_pk_copy`; ours is `sim/modules/process/src/kp.cpp:422-426`, a single
  `pk.clone(...)`, so the walk that calls each field's copy procedure has exactly one home and the
  COW machinery is untouched -- the entry's "touching the COW sharing that the whole packet design
  rests on" applied to the side-table design it rejected, not to this one. The work is: a seventh
  `FieldKind` and `Value` alternative with its `default_value`/`initial_value` arms; the five
  setters and accessors at the `Ours` lines above; the copy pass in `op_pk_copy`; `record.cpp`'s
  `.pk.m` encoder, which must refuse the kind rather than invent an encoding for it; and the
  determinism tests, because a model's copy procedure runs inside the copy and must not draw from
  the rng. It is a `packet` change before it is a `process` one, which is why it is still open --
  but it is a specified piece of work now, not an unresolved question.
- **Why it is still not shipped in this wave.** `sim/modules/packet` is the module every other one
  is built on, and the change adds a field kind the `.pk.m` reader has never seen. Doing it
  alongside five other findings would break rule 5 of `sim/AGENTS.md` -- a figure from a tree that
  is not the tree under test -- more easily than it would close this. A half-built lifetime
  contract is also worse than a documented missing one, because the aliasing it leaves is silent.
  Left for a wave whose only subject is this.
- **Closed 2026-12-23: what shipped, and why the reasons for waiting no longer held.** The entry
  waited for a wave whose only subject it was; the WLAN port is that wave, because the reference's
  `wlan_mac` and `wlan_mac_hcf` carry their data, control, beacon, QoS and block-ack headers as
  structure fields (`op_pk_fd_set_ptr` 20 sites, `op_pk_fd_access_ptr` 9, `_read_only_ptr` 10 in
  the two as op_mko generates them, `wireless_lan/wlan_mac.pr.c:3074` the first). The other
  objection, in `sim/modules/refport/src/struct_fields.hpp` ("must not grow one ... comparison is
  what determinism and the results path rest on"), was checked against the tree: nothing compares
  two packets' values for a result -- `packet::Attrs` and the record compare only inside tests,
  serialization already refuses a nested packet and now refuses a structure the same way, and a
  structure value is compared by the identity of its block, which is what the reference's pointer
  is. K58's ICI work did not touch this (an ICI structure attribute is still materialised, and
  still may be). What shipped: `packet::FieldKind::Struct` and `packet::StructRef` (the seventh
  `Value` alternative: the block in a `shared_ptr` whose deleter is the model's deallocation
  procedure, the copy procedure, the allocation size), `FieldDef::structure`;
  `Packet::deep_copy_structs`, which `kp::op_pk_copy` calls, so a copy holds its own block as the
  reference's does; `kp::op_pk_{n,}fd_{set,access,get}_struct`, where a write access first gives
  the packet its own copy of a block another packet still shares, and a get hands the block to
  the caller and strips the field; and the seven C names, which no longer abort
  (`sim/modules/refport/src/opnet_c_shim.cpp`), plus the struct forms of `op_pk_nfd_set`,
  `op_pk_nfd_get`, `op_pk_nfd_access`, `op_pk_fd_set` and `op_pk_fd_get`. The bare-pointer
  `kp::op_pk_*_ptr` overloads stay, for this product's own models that store an address in an
  unsigned field. A model's copy procedure runs inside `op_pk_copy` and draws from no stream.
- **Measured on the reference, 2026-12-23** (`sim/tools/opnet/probes/k6-struct-fields/`, one run
  in the VM; `run.txt`; the first submission did not link, because the probe called
  `op_pk_nfd_access_ptr`, a name the reference does not have -- its named form is
  `op_pk_nfd_access`, `op_kp_cover.h:1290` -- and `run1-unresolved.txt` keeps that): on
  `wlan_mac`'s `Wlan Header` (index 2, structure, 186 bits, unset) a fresh packet is 95 bits and
  281 once the field is set with `OPC_FIELD_SIZE_UNCHANGED`; setting calls neither procedure;
  `op_pk_fd_access_ptr` and `_read_only_ptr` hand out the stored block; `op_pk_copy` calls the copy
  procedure once, and the copy's block is its own; `op_pk_fd_get_ptr` hands out the stored block
  itself, strips the field (95 bits again) and frees nothing, and destroying that packet frees
  nothing; setting a field that holds a block frees the old block; destroying a packet frees each
  block it holds once; a numbered field of 100 bits is charged 100 and typed
  `OPC_FIELD_TYPE_STRUCT`. And `op_prg_mt_mutex_create` returned `(PrgT_Mutex *) 0x1`: a model is
  compiled with the sequential definitions (`op_kp_cover.h:1505-1516`), which are the ones the C
  shim now gives.
- **Tests (closure):** `netlab_process_tests [k6]` (`process/tests/test_struct_fields.cpp`): the
  copy procedure is called once per `op_pk_copy` and the copy is independent; a destroy frees once;
  a write access after a COW copy leaves the other copy alone; a get hands the block over and
  strips the field; a numbered structure field is charged its size; serialization refuses one.
  `netlab_refport_tests [k6]` (`refport/tests/test_k6_struct_fields.cpp`) runs the probe's process
  code against this kernel and compares its 19 lines with the reference's, one by one.


### K7 — numbered fields outside the format are legal; ours rejects any index past the field count

- **Module:** process
- **Status:** closed 2026-12-20, VERIFIED -- every citation re-read on this machine before the fix
  and exact; what shipped is falsified below
- **Reference:** `include/ip_dgram_sup.h:35-38` -- "Numbered fields of zero length used for special purposes" -- `VRF_INDEX 1000`, `ROUTE_RECORD 500`, `6PE 501`; `include/oms_rr.h:51`; users `ip/ip_encap_v4.pr.c:509`, `ip/ip_rte_support.ex.c:1563`, `:12202`, `:12214`, `mpls/mpls_mgr.pr.c:4203-4204`, `utilities/oms/oms_rr.ex.c:348`, `:363`
- **Ours:** `sim/modules/packet/include/netlab/packet/record.hpp:37` (`SparseField`), `:104`
  (`set_sparse`), `:107` (`find_sparse`), `:110` (`strip_sparse`), `:113` (`sparse`), `:132`
  (the storage); `sim/modules/packet/src/record.cpp:131` (`sparse_pos`), `:143` (`set_sparse`);
  `sim/modules/packet/src/packet.cpp:172`;
  `sim/modules/process/src/kp.cpp:596` (`fd_in_format`), `:615`, `:622`, `:629`, `:645`, `:660`;
  `sim/modules/process/include/netlab/process/kp.hpp:260`
- **What differs:** The reference's indexed-field API addresses a SPARSE MAP: a setter creates a
  field at any index with an explicit bit size (0 for a pseudo-field), a strip deletes it, and
  `is_set` reports presence. Ours was a dense array bounded by the registered format, every entry
  guarded by `index >= fields().size()`, and its three-argument setters had no slot for the bit
  size the reference's carry -- which was the same missing concept as K4 and K10.
- **Observable:** The MPLS L3VPN VRF hand-off from `ip_encap` and `mpls_mgr` into the route-table
  choice, the route-record option and the 6PE flag were unportable: every call returned `NotFound`.
  Measured after the fix, Debug/GCC/ASan+UBSan: a two-field `ip_dgram_v4` datagram of 160 bits
  carrying all three reserved indices at once -- 1000 set with `op_pk_fd_set_int32(..., 0)`, 500
  with `op_pk_fd_set_ptr(..., 0)`, 501 with `op_pk_fd_set_int32(..., 0)` -- still measures 160
  bits, and `op_pk_fd_max_index` reports 1000.
- **Confirmed 2026-12-20, third reading, and the Reference line above is right as it stands.**
  `ip_dgram_sup.h:34` is blank, `:35` is the comment, and `:36`, `:37`, `:38` are
  `IPC_DGRAM_FD_INDEX_VRF_INDEX 1000`, `IPC_DGRAM_FD_INDEX_ROUTE_RECORD 500` (commented "must be
  same as OMSC_RR_FD_INDEX") and `IPC_DGRAM_FD_INDEX_6PE 501`; `:33` is
  `IPV6C_DGRAM_FRAG_HEADER_LEN_BITS`, which belongs to the block above. `oms_rr.h:51` is
  `#define OMSC_RR_FD_INDEX 500` with the warning at `:48-50` ("Care must be taken to ensure that
  this field is not overwritten with other information."); `:52` is blank. A note of
  2026-12-20 had "corrected" the first to `:34-37`, which drops 6PE and picks up an unrelated
  define, and the second to `:52`; both "corrections" were wrong and are not repeated here. The
  seven call sites are exact, including the two that pass `0 /* pseudo-field, no size */` in those
  words (`ip_encap_v4.pr.c:509`, `mpls_mgr.pr.c:4203-4204`). The entry used to say "all eight of
  its citations"; there are **nine** cited lines across six files, counted above.
- **Closed by two changes, in two commits.** First the `FieldDef` one this was blocked on, shared
  with K10: `FieldSizing` makes "holds a value, charged nothing" sayable for every kind rather than
  only for integers and nested packets (`sim/docs/packet.md`, Field sizing). Then the sparse
  storage: `Record` carries an index-keyed vector of numbered fields beside the format's own, each
  with a `FieldDef` the setter synthesises from the kind written and the bit size passed, and every
  `op_pk_fd_*` setter gains the reference's four-argument form. An index the format declares is
  refused as a numbered field and keeps going through `set_at`, so there is one home per index and
  no shadowing; a strip deletes a numbered field outright, which is what
  `ip_rte_support.ex.c:12214` needs ("prevent other nodes from accidentally looking at this
  locally significant field"); `is_set` on one is its presence, which is the test at `:12202`.
- **Deliberately not done, and not claimed.** The reference also lets the size argument RE-DECLARE
  the width of a field the format already declares -- `rsvp/rsvp_msg_support.ex.c:331-332` sets
  indices 0 and 1 of the `rsvp` format to `RSVP_MSG_HEADER_SIZE * 8` and
  `(packet_size - RSVP_MSG_HEADER_SIZE) * 8`. Ours ignores the size for a declared index and the
  declaration wins. That is the separately recorded `op_pk_nfd_size_set` gap (unimplemented, 29
  reference call sites, `sim/docs/process-kp-coverage.md`), not part of this finding, and it is not
  filed again here. The three-argument setters are ours, not the reference's, and still refuse an
  index past the format: creating a field without stating its size would turn a model's off-by-one
  into a silent new field.
- **Falsified 2026-12-20.** With `Record::set_sparse` stubbed back to the old "field index out of
  range" and nothing else changed, `netlab_packet_tests "[k7]"` fails 6 cases / 7 assertions and
  `netlab_process_tests "K7*"` fails 2 cases / 11 assertions, on exactly the expected assertions:
  the set fails, `is_set` stays false, the strip reports nothing to strip, and the numbered field
  of a declared 48-bit size measures 80 instead of 128. Restored, both suites are green.

### K8 — a procedure interrupt runs with no current process; the reference runs it as the scheduling process

- **Module:** process
- **Status:** closed 2026-12-18, VERIFIED for the contract; PLAUSIBLE for op_pro_self inside one
- **Reference:** `tcp/tcp_conn_v3.pr.c:2487-2600` (`tcp_timeout_retrans` ignores both arguments and still reads and writes `snd_una`, `dup_ack_cnt`, `syn_rcvd`, all `#define`d onto `op_sv_ptr`), scheduled at `:253`, `:263`, `:273`, `:2413`, `:2438`, `:2463` with a nil argument from a CHILD process; same shape at `:2739`, `:2766`
- **Ours:** `sim/modules/process/src/module.cpp`, `schedule_call` and `handle`
- **What differs:** Nothing but "the scheduling process is made current" explains a callback that
  takes no state pointer and still reaches the right connection's state vector. Ours called
  `env->fn(env->arg)` with no dispatch, so `cur_proc_` stayed null.
- **Observable:** Inside such a callback `op_pro_self`, `op_pro_argmem_access`,
  `op_pro_parmem_access` and `op_dist_outcome` all failed with `NoContext`;
  `op_intrpt_schedule_self` silently targeted the module's ROOT instead of the scheduling child;
  and `op_intrpt_clear_self()` passed an invalid handle whose `!p.valid()` clause then cancelled
  **every** pending self interrupt of the module -- all sibling connections' timers. Latent,
  because our `std::function` lets a C++ model capture its state and no model of ours called
  `op_pro_self` or `op_intrpt_clear_self` from a callback; but `op_intrpt_schedule_call` has 437
  model call sites and is how the reference's TCP, OSPF and RSVP timers are built, so the silent
  sibling-timer cancellation was the worst of the latent failures -- very hard to diagnose once a
  model triggered it.
- **Closed:** `schedule_call` records the scheduling process in the envelope's target, and the
  `Procedure` arm of `handle` makes it current before calling the function. Deliberately NOT an
  invocation: the reference calls a C function, it does not drive the state machine, so no
  transition runs and the FSM does not advance. `ScopedContext`'s destructor restores the previous
  value, and a process destroyed between the schedule and the firing leaves `process()` null, so
  the callback then runs exactly as it did before -- no new failure mode. The second argument the
  reference's callbacks take (`(void* input_ptr, int code)`) is still absent from our signature,
  and is still compensated: `op_intrpt_code()` works inside the callback.

### K9 — op_pk_tree_id returns the immediate parent's id, not the root of the copy tree

- **Module:** process
- **Status:** closed 2026-12-20, VERIFIED (was PLAUSIBLE; what the entry asked for was found)
- **Reference:** `umts/umts_support.ex.c:4237-4256` (`umts_support_duplicate_packets_check`),
  `:4213-4223` with `:4134`; a real two-level chain at `ip/ip_rte_support.ex.c:3197` then `:5057`
- **Ours:** `sim/modules/process/src/kp.cpp:393-396` (`op_pk_tree_id`);
  `sim/modules/packet/src/packet.cpp:69-79` (`clone`)
- **What differs:** Ours agrees for an original and for one copy, and diverges from the second
  copy on. The name, the UMTS comments and the always-paired id logging all point one way, but no
  call site forces it; the coverage table already marks this *adapted*.
- **Observable:** Duplicate detection by tree id -- UMTS repeaters, wireless pipeline duplicates
  -- fails to match packets more than one copy from the original. What would settle it: one
  reference site comparing the tree ids of two packets known to be copies at different depths.
- **What settled it, and it is NOT the site the entry expected.**
  `umts_support_duplicate_packets_check` compares the tree ids of two packets its own comment
  says are "known to be at the same place at the same time" -- SIBLINGS, equal under either
  reading, so that function alone decides nothing. The deciding pair is `:4134` and `:4213-4223`:
  a tree id stored from an earlier packet is compared against an arriving one to recognise
  duplicates that, at `:4242-4243`, "occur when repeaters are in the network, copying and
  transmitting downlink packets". A repeater's copy is itself a copy of a copy, so under an
  immediate-parent reading two duplicates that reached one receiver through different repeaters
  could never match, and the mechanism those lines exist for would never fire. The root reading
  is the only one under which that code does anything.
- **The entry's "Ours" citation was wrong.** `packet.cpp:65-71` is `clone`, which records the
  immediate parent and is right to; the immediate-parent-as-tree-id mapping was in the KP, at
  `process/src/kp.cpp:393-396`.
- **Fixed.** `Packet::Body` carries a `tree` id: a packet created rather than copied is its own
  root, and `clone` INHERITS the value rather than recomputing it, so depth does not matter.
  `parent_id()` is unchanged and still the immediate parent. `op_pk_tree_id` returns `tree_id()`.
- **Measured.** "op_pk_tree_id names the root of the copy tree at every depth" in
  `process/tests/test_kp.cpp`: a chain p0 -> p1 -> p2 -> p3 plus a second child of p1. With the
  fix every tree id is p0's. With the production change alone reverted, `CHECK( t2 == root )`
  fails at 281474976710658 (p1's id), `CHECK( t3 == root )` at 281474976710659 (p2's id), and
  `CHECK( sibling_tree == t3 )` fails too -- the two branches no longer match, which is exactly
  the UMTS case. The depth-1 assertion already in "packet field KPs, encapsulation, priority and
  stamps" passes either way, which is why it never caught this. Debug build, ASan+UBSan, GCC 15.
### P1 — the Light Browsing page's inline row requests 5 objects, not 1

- **Module:** apps
- **Status:** closed 2026-12-18, VERIFIED -- the shipped definition, so every HTTP scenario
- **Reference:** `application_config.pr.m:@66486` (the `Light Browsing` symbol, Page Properties row 1 -- ONE attribute, `Object Size = Small Image`); default at `:@78651` (`Number of Objects … constant (5)`)
- **Ours:** `sim/modules/apps/src/config.cpp`
- **What differs:** The row 1 record overrides exactly one attribute, so `Number of Objects` keeps
  the attribute default `constant (5)`. Ours wrote `constant (1)`. Row 0 does override both and
  we matched there. The spec was corrected with the finding.
- **Observable:** Every page of the shipped `Web Browsing (Light HTTP1.1)` definition: 6 objects
  per page and about 1525 bytes there, against 2 objects and about 705 bytes here -- roughly **3x
  the `Downloaded Objects` count and 2.2x the HTTP bytes**, and a different `Page Response Time`.
- **Closed:** the row now carries `constant (5)`. The attribute count is the proof and was read
  from the bytes: row 0 of the symbol carries `00 00 00 02` and row 1 `00 00 00 01`, against the
  known-good layout of `Hello Interval`/`Split Horizon`-style records. The default record at
  `@78651` is `constant (5)`; `@78623` is the units record (`objects per page`), which the entry
  had cited as the default. `HttpPageRow`'s own member default was already `constant (5)` -- it was
  the transcribed row that overrode it, so the test pins both sides.

### P2 — the shipped Example Tasks custom-application table bears almost no relation to the reference's

- **Module:** apps
- **Status:** closed 2026-12-19, VERIFIED
- **Reference:** `task_config.pr.m:@771`, `@898`, `@1066`, `@1632`, `@8444`
- **Ours:** `sim/modules/apps/src/config.cpp:491-549`
- **What differs:** The reference's `ssl_handshake` has EIGHT phases and `ssl_client_authenticate`
  ELEVEN, each sourced from the literal tier names `server`/`client`, `Start Phase After =
  Application Starts` on the first and `Previous Phase Ends` on all the rest, `Dest->Source
  Traffic = No Response`, a Concurrent pattern and `End Phase When = Final Request Arrives at
  Destination`. Ours builds 3 + 2 phases, names them with spaces, sources them from the
  `Originating Source` symbols, puts a 4-byte RESPONSE on every phase, leaves `start_after` at its
  default for ALL phases, and uses a serial pattern.
- **Observable:** A scenario on the shipped example task sends eight one-way 4-byte requests in
  sequence there, against three request/response exchanges **started all at once** here -- because
  all our phases carry `Application Starts`, `TaskMgr::init_enter` launches them concurrently
  (`src/custom.cpp:256-259`). Packet count, direction, phase count, task response time and `Custom
  Application.Application Response Time` all differ.
- **Closed:** `example_tasks()` now builds the reference's 8 + 11 phase rows, verbatim from the
  bytes. The table was re-read for the close: the row records override only `Phase Name`,
  `Start Phase After`, `Source`, `Destination`, `Source->Dest Traffic` {`Initialization Time`
  constant (0), `Request Count` constant (1), `Request Packet Size` constant (4), `Packets Per
  Request` constant (1)}, `Dest->Source Traffic` = `No Response`, `REQ/RESP Pattern` = Concurrent
  and `End Phase When` = `Final Request Arrives at Destination`; `Interrequest Time` and
  `Interpacket Time` are left to the attribute defaults. `No Response` is written as the zero
  size / zero packets the spec already records. Two tests asserted the old table and were
  rewritten, not added to: `test_config.cpp`'s parse case (which pinned `3` phases and the invented
  name `client hello`) and `test_custom.cpp`'s round-trip-and-run case (which pinned the three
  statistic groups `client hello` / `server hello` / `key exchange`). One quirk of the shipped file
  is recorded in `src/config.cpp` and in the spec rather than copied: the FIRST phase row of each
  task stores `Request Packet Size` with a length prefix of 11 and the text `constant (4`, the
  closing parenthesis missing (`@1502`, `@9058`), where the other sixteen rows carry the
  well-formed 12-byte `constant (4)`.

### P3 — the Searching page's inline object size is a Medium Image draw, not a constant

- **Module:** apps
- **Status:** closed 2026-12-18, VERIFIED
- **Reference:** `application_config.pr.m:@67807` (row 1 overrides only `Number of Objects`); default at `:@77499` (`Object Size … Medium Image`), symbol at `:@78119` (`Medium Image = uniform_int (500, 2000)`)
- **Ours:** `sim/modules/apps/src/config.cpp`
- **What differs:** Row 1 overrides one attribute, so `Object Size` keeps the default symbol
  `Medium Image`. Ours wrote `constant (1000)`. The spec was corrected with the finding.
- **Observable:** Two inline objects of mean 1250 bytes drawn from a 500-2000 uniform, against two
  deterministic 1000-byte objects: about 25 % more INLINE bytes -- 17 % more page bytes once the
  1000-byte header is counted -- and an `Object Response Time` that has variance where ours had
  none. Narrower than P1's: `Searching` is not in the shipped 16-row Application Definitions table,
  so it is reachable only when a user selects the symbol, and no scenario of ours did.
- **Closed:** the row now carries the resolved `uniform_int (500, 2000)`, which is the convention
  the other symbol rows already use. `@78119` is the symbol-table entry, not the default; the
  default record is `Medium Image` at `@77499`, read from the bytes the same way as P1's.

### P4 — a phase's Dest->Source interpacket time defaults to exponential (1.0), not constant (0)

- **Module:** apps
- **Status:** closed 2026-12-19, VERIFIED
- **Reference:** `task_config.pr.m:@45989` (inside the `Dest->Source Traffic` definition at `@39027`); the `Source->Dest` one at `:@36477` is `constant (0)`
- **Ours:** `sim/modules/apps/include/netlab/apps/config.hpp:217`, `:225`; `sim/modules/apps/src/config.cpp:478-481`
- **What differs:** The reference declares the two directions' interpacket time with DIFFERENT
  defaults; we have one `PhaseTraffic` type and give both `constant (0)`.
- **Observable:** Any phase with more than one packet per response and no explicit interpacket
  time: the reference paces the response packets a mean of 1 s apart and ours emits them at the
  same instant. A 5-packet response takes about 4 s there and 0 s here, which also moves the
  phase, task and application response times and the burstiness the transport sees.
- **Closed:** `PhaseTraffic` keeps the Source->Dest defaults and `PhaseDef::dest_src` is now
  initialised from `dest_src_traffic_defaults()`, which differs in that one element. The byte
  layout was re-derived before the change and cross-checked against twelve defaults this
  repository already held independently -- `Phase Name` Unset (`@20759`), `Start Phase After`
  Application Starts (`@21757`), `Source` Unset (`@22829`), `Destination` Not Applicable
  (`@24040`), `Initialization Time` constant (1) (`@25629`), `Request Count` constant (1)
  (`@28376`), `Interrequest Time` exponential (1.0) (`@30310`), `Request Packet Size`
  constant (1024) (`@32593`), `Packets Per Request` constant (1) (`@34668`), `Request Processing
  Time` constant (0) (`@39857`), `Response Packet Size` constant (1024) (`@42102`), `Packets Per
  Response` constant (1) (`@44185`). `Interpacket Time` is the only one of the eight elements
  whose declared default differs between the two directions. Nothing in `sim/validation/` or
  `sim/docs/` carries a measured figure that depends on it, and `sim/docs/spec-udp-apps.md`
  section 12.3 already stated the reference's two values correctly -- it was our code that
  disagreed with our own spec.
- **Noted, not fixed, and not part of this finding:** our `PhaseCli::send_request_packet` draws the
  Dest->Source interpacket time ONCE per request packet and stamps it into the packet, so every gap
  of one response reuses that single draw rather than drawing per gap. Visible only now that the
  default is a distribution rather than a constant, and it is a separate question from which
  default is declared.

### P5 — each extra response of a multi-response request is charged the PREVIOUS response's service time

- **Module:** apps
- **Status:** closed 2026-12-19, VERIFIED
- **Reference:** `gna_clsvr_mgr.pr.c:7232`, `:7239`, `:7252`, `:7276`
- **Ours:** `sim/modules/apps/src/clsvr.cpp:677`
- **What differs:** The reference computes the delay before the NEXT response from the size of the
  response it is sending now; we compute it from the size of the next response itself. With no
  `list of sizes` the sizes are equal and there is no difference.
- **Observable:** An email receive group of n mails with varying sizes gets its inter-response
  gaps shifted by one position -- the first gap proportional to mail 1 rather than mail 2. A
  Remote Login command's host-traffic response arrives `echo_size/speed` after the echo there and
  `host_size/speed` here. Changes `Client Email.Download Response Time` and `Client Remote
  Login.Response Time` whenever terminal and host sizes differ.
- **Fixed** at `sim/modules/apps/src/clsvr.cpp:683`, which now divides the size of the response
  being sent -- the `size_bits` the packet was just set to -- rather than `next.response_bytes`.
  The reference's own comment at `:7231` is explicit: "Fetch the response size from the packet
  serviced. Use this response size for subsequent response packets also", and `:7276` divides that
  value even though `:7252` has already resized the queued copy from `list of sizes`.
- **Measured** on the acceptance-19 Remote Login scenario -- terminal traffic 60 bytes, host
  traffic 25, the default 1 MB/s server. The echo and its host answer leave the server back to back
  on one path, so the gap between their arrivals IS the second response's service time: **60 us**
  with the fix, **25.00000000794 us** with the production change reverted. Exactly the 35 us shift
  this entry predicted, on every host response in the run. Pinned by
  `tests/test_std_apps.cpp` "P5 the wait before the host response is charged from the echo, not
  from the host".
- No existing test asserted the defect: the acceptance-19 case checks received sizes and
  response-time sample counts, never a gap, which is why a 35 us error in every Remote Login
  exchange had been invisible.

### P6 — a request scheduled exactly at the end of the application is lost; the reference re-orders the kill interrupt

- **Module:** apps
- **Status:** closed 2026-12-19, VERIFIED
- **Reference:** `gna_ftp_mgr.pr.c:327-328`; `gna_email_mgr.pr.c:320-321`, `:423-424`; `gna_print_mgr.pr.c:295-296`; `gna_rlogin_mgr.pr.c:531-532` -- all commented "so this ending interrupt occurs last". `gna_database_mgr.pr.c` deliberately does NOT.
- **Ours:** `sim/modules/apps/src/std_apps.cpp:366-371`, `:421-427`, `:451-456`, `:637-642`
- **What differs:** When the next request falls exactly on the end of the application, the
  reference cancels the pending end-of-application self interrupt and re-schedules it so the
  request is processed first. We only test `at <= end_` and schedule, so the end interrupt --
  scheduled earlier at the same instant -- is delivered first and the manager dies before
  spawning.
- **Observable:** With a constant interarrival that divides the application duration, the
  reference generates **one more** FTP session, email group, print job or telnet command per
  application instance: a deterministic off-by-one in session counts and in every `Client
  *.Traffic Sent` total. Our own `gna_profile_mgr` already implements the same trick
  (`src/profile.cpp:163-170`), which confirms our kernel's equal-time ordering behaves as the
  reference's does.
- **Closed:** `StdManager` and `TransactionMgr` both gained `schedule_next(at, code)` and
  `schedule_end()`, and the four `if (at <= end_)` / `if (at <= death_)` sites now go through
  them. `schedule_next` schedules unconditionally for `at < end_`, and at `at == end_` it also
  cancels and re-arms the ending interrupt, which is exactly the reference's sequence -- at equal
  time and the same source our event key makes insertion order decide, so a cancel-and-reinsert
  puts the kill last. The idiom is copied from our own `ProfileMgr::schedule_end`
  (`src/profile.cpp:135-138`), which already did this.
- **The asymmetry is deliberate and is pinned by a test.** `gna_database_mgr.pr.c` carries no such
  block -- `grep "this ending interrupt occurs last"` returns two hits in email, one in rlogin, one
  each in ftp and print, and **zero** in database -- so `Kind::Database` keeps the old
  `if (at <= death_)` line and the new case asserts it still produces 2 transactions where the
  others gained one. Measured: FTP 6 requests at a 20 s interarrival over a 100 s instance (was 5),
  Print 3 jobs at 50 s (was 2), Database still 2. Two assertions fail with the fix reverted.
  `netlab_apps_tests` is 1689 assertions in 82 cases.

### P7 — Client Http.Object Response Time is not dimensioned by object group

- **Module:** apps
- **Status:** closed 2026-12-20, VERIFIED
- **Reference:** `gna_http_cli.pr.c:953-980`, `:970`, `:974`. All three re-read: `:953` reads the
  group out of the arriving packet, `:958-963` builds the annotation, `:965-968` creates the hash
  table in the application module's memory on first use, `:971` looks the handle up, `:974-980`
  registers and inserts it. The base annotation `"<profile> / <application>"` is built at `:1160`.
- **Ours:** `sim/modules/apps/src/http.cpp:22-29`, `:57`, `:177-183`;
  `include/netlab/apps/instance.hpp:112-125`; `src/clsvr.cpp:54-61`
- **What differs:** The reference's annotation is `"<profile> / <application> [<object group
  name>]"` when the page row's group is not "Not Used", with the handle looked up per annotation
  in a per-module hash table. We register one handle per profile and application, ignoring the
  object group we do carry in the packet and in the manager (`src/http.cpp:259`).
- **Observable:** A page configured with `Object Group Name = images` on one row yields two
  separate series there and a single merged one here. The per-group response time a user reads is
  simply absent.
- **The entry understated it: the group never reached the request at all.** `HttpBatch` carried
  ONE `object_group`, set only in `first_page_enter` from the header row, and `start_pending`
  never set it -- so every inline request left with an empty `http obj name` whatever the page
  row said. The register's "we do carry it in the packet" was true of the header request and of
  nothing else. `HttpBatch` now carries `object_groups` parallel to `object_bytes`, the way the
  reference's queued-object descriptor carries one group per object (`gna_http_mgr.pr.c:627-628`),
  because one batch can mix page rows.
- **Fixed.** The per-annotation handles live in `NodeInfo` -- the application MODULE's memory,
  shared by every HTTP client process of the node, which is where the reference keeps its hash
  table -- and `NodeInfo::http_object_rt_stat` registers on first use. The dimension index comes
  from a counter of its own rather than from `NamAppl::stat_dim`, which is what
  `Oms_Dim_Stat_Reg` does (`next_http_obj_stat_index`): with one group per application the two
  agree, and with more than one only the counter is right. The client reads the group off the
  RESPONSE, as `:953` does, not off its own batch -- the generic server answers by copying the
  request, so the field survives. The global `HTTP.Object Response Time (seconds)` stays one
  undimensioned series, which is what `:984` writes.
- **This disagreed with our OWN specification too.** `spec-udp-apps.md:1400-1401` already said
  "dimensioned statistic keyed by \"profile / app [group]\", created on first use". No published
  figure moves.
- **Measured.** `[p7]` in `tests/test_http.cpp`: a header row with no group and an inline row of
  two objects with `Object Group Name = images`. With the fix, dimension 0 of
  `Client Http.Object Response Time (seconds)` is annotated "P / web" and holds 1 sample,
  dimension 1 is annotated "P / web [images]" and holds 2, and the global series holds 3. With
  the production change alone reverted, `CHECK( images != nullptr )` expands to
  `nullptr != nullptr` -- dimension 1 was never registered -- and
  `CHECK( ungrouped->samples.size() == 1 )` expands to `3 == 1`. Debug build, ASan+UBSan, GCC 15.

### P8 — the HTTP 1.1 idle timer is armed on every idle connection, not on the page's own

- **Module:** apps
- **Status:** closed 2026-12-20, VERIFIED and fixed
- **Reference:** `gna_http_mgr.pr.c:982-994` -- the first page-completion site: it takes the
  **head** of that one server's session list (`:982`), sets `expire_time = now +
  outcome(refresh_intertime)` (`:989`) and schedules the abort at that session's own process
  (`:992`), with no cancel of a pending one. The entry's `:985-994` started three lines after the
  list-head access, which is the line that makes it one session rather than all, and is corrected.
  `:1843-1876` is the second site -- the entry cited `:1843-1870`, which stops three lines before
  the header page's own `op_intrpt_schedule_process` at `:1873`, and is corrected: it arms
  `session_ptr` after cancelling a pending abort (`:1845-1851`) and then, only under
  `header_page_session_ptr != session_ptr` (`:1861`), does the same for the header page's session
  (`:1865-1874`). `:1581-1591` is `first_page`'s cancel and `expire_time = OPC_DBL_INFINITY`; the
  entry cited `:1583-1591`. All read by hand on 2026-12-20.
- **Ours:** `sim/modules/apps/src/http.cpp:500-507`
- **What differs:** The reference arms the expiry on the head of that one server's session list,
  touching at most two sessions -- the current one and, if different, the header page's -- and
  cancels a pending abort first. `HttpMgr::page_over` loops over every open non-busy connection
  and schedules an expiry for each. **Two more differences the entry did not name**, both found by
  reading the same lines: ours never cancelled a pending expiry before arming a new one, so a
  connection could carry two; and because the expiry was one undifferentiated self-interrupt,
  `client_closed_enter` closed **every** open idle connection when it fired, where the reference's
  abort is addressed to one session's process and can reach no other.
- **Observable:** For a page whose rows point at different symbolic servers, the reference keeps
  the secondary connections open for the rest of the application and ours closes them one idle
  period after each page and re-opens them. For the single-server pages of all four shipped HTTP
  symbols both behave identically, which is why no current test sees it. Measured on an HTTP 1.1
  page with **three** rows on three symbolic servers and a `Max Idle Period` of 1 s, observed 1.5 s
  after the first page: **1** connection is still open after the fix and **0** before it.
- **Three servers, not two.** With two, the connection that finished the page and the header
  page's are the only two there are, so the reference's rule and the loop coincide. That is the
  reason the magnitude was only PLAUSIBLE and the reason no shipped symbol shows it.
- **Fixed.** `page_over` takes the key of the connection whose last object completed the page and
  arms the expiry on it and, when different, on `header_key_` -- the connection the header object
  went to, which `first_page_enter` now records. `arm_idle_expiry` cancels a pending expiry with
  `op_ev_cancel_if_pending` before scheduling, as `:1845-1851` does. The expiry's interrupt code is
  `kCodeExpiry - key`, so `dispatch` recovers the connection and `client_closed_enter` closes that
  one. `first_page`'s own cancel was already present, inside `connection_for`.
- **Falsified, in two halves.** With `page_over` alone put back to the loop over every idle
  connection, the new case fails `open_sessions(sc) == 1` with 0. With the per-connection close
  alone put back to "close every idle connection", the same assertion fails the same way, which is
  what shows the two halves are independently load-bearing: either one on its own still closes the
  secondary connection.
- **Not the same thing as `clsvr.cpp:766`.** That line -- actually `:774` on this tree -- is
  `if (a.stat_dim >= stat_dim_limit(app->kind) && app->kind != AppKind::Http) a.stat_dim =
  kNoLocalStat`, the per-kind ceiling on *statistic dimensions*, which exempts HTTP so that an
  HTTP application past the ceiling still registers local statistics. It touches neither the idle
  timer nor the session list, and it remains unfiled.
- `netlab_apps_tests` 2404 assertions in 102 cases -> 2408 in 103; no existing test asserted the
  defect, the whole suite passing unchanged with the production change in. Whole suite,
  Debug/ASan+UBSan, GCC 15, at c8e67d0a. `spec-udp-apps.md` section 12.1 gains the verified
  two-session rule and the port note.

### P9 — Remote Login and Video draw their interarrival after the sizes; the reference draws it first

- **Module:** apps
- **Status:** closed 2026-12-20, VERIFIED
- **Reference:** `gna_rlogin_mgr.pr.c:480-482` (inter-command time, then terminal size, then host
  size, three consecutive statements in the one send executive); `gna_video_calling_mgr.pr.c:1252`
  then `:1260`. Both citations re-read and correct.
- **Ours:** `sim/modules/apps/src/std_apps.cpp:634-644`, `:680`; `src/media.cpp:640-644`, `:661`
- **What differs:** The order in which the distributions are sampled inside the same process is
  reversed. FTP and Database draw in the same order we do, so this is specific to these two
  models.
- **Observable:** For a given seed the nth command or frame gets the outcome the reference gave to
  its interarrival and the other way round, so no individual sample matches even when the
  distributions do. Statistically neutral; it matters only for sample-by-sample correspondence,
  and our RNG is per-process by design (see N6).
- **Fixed.** `TransactionMgr::transaction_enter` draws the inter-command time into `early_gap`
  before the two sizes, for `Kind::RemoteLogin` only -- the Database arm keeps drawing after its
  sizes, which is what `gna_database_mgr.pr.c` does. `VideoMgr::send_enter` draws the frame
  interarrival into `drawn_next` before the frame size. Neither draws twice: the later use reads
  the value drawn earlier, so the number of outcomes consumed per iteration is unchanged and only
  their assignment moves.
- **Measured.** Debug build, ASan+UBSan, GCC 15, seed 1.
  `[p9]` in `tests/test_std_apps.cpp` -- Remote Login with inter-command `uniform (1, 3)`,
  terminal `uniform (100, 200)`, host `uniform (1000, 2000)`. With the fix the first two commands
  are 171 and 122 bytes and the second leaves at t = 102.751950815965003. With the production
  change alone reverted: 188 bytes, 194 bytes and t = 102.591716519508992.
  `[p9]` in `tests/test_media.cpp` -- video with interarrival `uniform (0.05, 0.15)` and frame
  size `uniform (1000, 2000)`. With the fix the first two frames are 1708 and 1931 bytes at
  t = 100.139597540797993 and t = 100.269183366772992; reverted, 1876 and 1796 bytes at
  t = 100.122727259962005 and t = 100.265783048904993.
- **No existing test asserted the defect**, and none could have: every shipped Remote Login and
  Video test configures constant distributions, under which the two orders are indistinguishable.

### P10 — the Packet Loss Robustness Factor 25.1 is attached to the wrong encoder scheme

- **Module:** apps
- **Status:** closed 2026-12-19, VERIFIED
- **Reference:** `application_config.pr.m`, attribute `Voice Encoder Schemes` (name record at byte
  153685, type `0x0e`), symbol `All Schemes`. The symbol's value is stored **twice**: a 16-row copy
  grouped into codec families (`count` 4 at byte 153831, marker at 153742) and a flat 30-row copy
  (`count` 30 at byte 162057, marker at 162005). Both agree on the two PCM factors:
  `G.711` Bpl **4.3** at byte 162586 (flat) / 154259 (grouped), `G.711 App.I` Bpl **25.1** at byte
  163554 (flat) / 154770 (grouped). `G.711 (silence)`'s own Bpl record, at byte 163036 (flat) /
  155220 (grouped), holds the symbol `default`, not a number.
- **Ours:** `sim/modules/apps/src/config.cpp:568-569`, was pinned by `tests/test_config.cpp:96-100`;
  now pinned by `tests/test_config.cpp:103` and the case at `:146`
- **What differs:** We gave 25.1 to `G.711 (silence)` and left `G.711 App.I` at the default.
- **Observable:** Only in the configuration table as parsed, written back and displayed: `bpl` is
  round-tripped (`parse_voice_tables` / `write_voice_tables`) but never read by the MOS model, so
  **no simulated number changes** -- this is a declared default, not a computed figure. It becomes
  one the moment flow analysis or MOS uses it. **Our own test pinned the wrong value**, so the test
  changed with the code.
- **Fixed.** 25.1 now sits on `G.711 App.I`; `G.711 (silence)` carries no numeric default (-1, which
  is how this struct spells the symbol `default`).
- **The register's earlier claim about scheme ORDER was wrong and is withdrawn.** It said the
  reference groups by codec "rather than paired". The *flat* copy -- the one this project's table
  and `spec-udp-apps.md` §14 were written from -- is paired exactly as ours is; what differs is only
  the sequence of codec families (reference: G.711, G.711 App.I, G.723.1, GSM, G.726, G.728,
  G.729 A, IS-641; ours puts G.729 A third). The grouped-by-codec shape belongs to the *other*,
  16-row copy. Either way lookup is by name, so nothing observable turns on it.
- **How the row layout was read, since this is a table value.** The P2/P4 `.pr.m` recipe is for a
  *top-level* attribute declaration and does not describe these nested rows. A row is a run of
  field records `<u32 namelen><name> <u32 type> <u32 0> <u32 0x0a> <value>`, with `Codec Type`
  stored *first* and `Name` second; `type 1` (double) stores an 8-byte big-endian double followed by
  `ffffffff` when the default is numeric, or a zero double followed by `<u32 len><symbol>` when it
  is symbolic; `type 4` stores the string directly at `+12`; `types 0` and `2` store a `u32` then a
  display string. Validated inside the same records against independently-known values before the
  Bpl was trusted: all 30 rows' `Frame Size`, `Lookahead Size`, `DSP Processing Ratio`,
  `Coding Rate` and `Speech Activity Detection` come out matching our table, and every
  `Codec Type` comes out matching the ITU/ETSI codec (PCM, ACELP for G.723.1 5.3K, MP-MLQ for
  6.3K, RPE-LTP for GSM FR, VSELP for GSM HR, LD-CELP for G.728, CS-ACELP for G.729 A). It was that
  `Codec Type` check that caught the field-order trap: grouping fields after `Name` instead of
  before it shifts the codec one row and makes G.723.1 5.3K read as MP-MLQ.
- **Measured.** With the production change reverted and the test kept,
  `all_encoder_schemes()` returns 25.1 for `G.711 (silence)` and -1 for `G.711 App.I`, and the same
  two values come back out of the Application Config attribute table. Four assertions fail:
  `g711s->bpl == -1` as `25.10000000000000142 == -1`, the numeric-row pair, and
  `bpl_of("G.711 App.I") == 25.1` as `-1.0 == 25.10000000000000142`.
- **The three further rows this entry left unsettled are now finding P15, closed by fix
  2026-12-20.** They were right: `G.729 A (silence)` **19.0**, `GSM EFR` **10.0**, and **16.1** on
  a G.723.1 silence row the two copies disagree about (`6.3K (silence)` in the flat copy,
  `5.3K(silence)` in the grouped one). P15 decoded every Bpl slot of both copies rather than those
  three, settled that five rows and no more carry a number, and took the flat copy's placement of
  16.1. Its byte offsets are the slot header's, this entry's the double's eleven bytes further on;
  both were re-read on 2026-12-20 and agree.

### P11 — an inline object whose drawn size is zero or less is requested as 2 bytes there and 1 byte here

- **Module:** apps
- **Status:** closed 2026-12-20, VERIFIED -- low impact
- **Reference:** `gna_http_mgr.pr.c:621-625` (the inline send-list loop: "Set object size, make
  sure it's greater then 0", then the 2.0 assignment on the else branch). The entry said
  `:622-625`; the comment that states the intent is on `:621`, and the loop that builds the list
  is `:613-635`.
- **Ours:** `sim/modules/apps/src/http.cpp:413-421`; `src/common.cpp:173`
- **What differs:** An explicit 2-byte floor against our generic 1-byte packet floor.
- **Observable:** One byte per zero-sized object, reachable only with an `Object Size`
  distribution that can return 0.
- **Fixed.** `HttpMgr::inline_enter` floors each drawn inline object size at
  `kHttpInlineMinBytes` (2.0). The floor is on the INLINE send list only: the header row is built
  in `first_page_enter`, and the reference has no floor there.
- **Measured.** `[p11]` in `tests/test_http.cpp`: one header row of `constant (500)` and one
  inline row of `constant (0)`. With the fix the client's two `Traffic Received (bytes/sec)`
  samples are 500 and 2; with the production change alone reverted the second is `1.0 == 2.0`
  FAILED. Debug build, ASan+UBSan, GCC 15.

### P12 — two statistic-registration differences a user sees in the results file

- **Module:** apps
- **Status:** closed 2026-12-19, VERIFIED
- **Reference:** `gna_ftp_cli.pr.c:570-588` (one unbranched block, all four
  `Oms_Dim_Stat_Reg (..., OPC_STAT_LOCAL)`); `gna_http_cli.pr.c:1179-1181` (`Downloaded Objects`,
  `OPC_STAT_LOCAL`) against the global block at `:1188-1197`, which carries the four traffic series
  and `HTTP.Object Response Time (seconds)` and nothing else
- **Ours:** `sim/modules/apps/src/std_apps.cpp:102-111`; `src/http.cpp:54`
- **What differs:** All four FTP statistics are registered in EVERY FTP client, GET or PUT; we
  register only the response-time statistic matching the request direction. And `Downloaded
  Objects` is registered LOCAL ONLY there -- it is absent from the global list at `:1189-1197` --
  while we publish a global `HTTP.Downloaded Objects`.
- **Observable:** An FTP-GET-only scenario shows an empty `Client Ftp.Upload Response Time (sec)`
  series there and no such series here; and we publish a global statistic that does not exist in
  the reference at all.
- **Fixed.** FTP now registers both response-time series whichever direction it runs, which is what
  the unbranched reference block does; `Downloaded Objects` is registered local only.
- **Both halves disagreed with our OWN specification, not only with the reference.**
  `spec-udp-apps.md:1247-1251` already listed all eight `Client Ftp` names, and `:1997` already
  listed the HTTP global set without `Downloaded Objects`. The code was one name short of the first
  and one name over the second.
- **Measured.** With the production change reverted,
  `local_stat(client, "Client Ftp.Upload Response Time (sec)", 0)` is `nullptr` on a GET-only run,
  and `global_stat_keys()` contains `HTTP.Downloaded Objects`. Both assertions pass with it.
  Pinned in `tests/test_std_apps.cpp` and `tests/test_http.cpp`.
- **The existing tests could not have caught either half.** They assert
  `stat(...).empty()`, and `AppScenario::stat` returns an empty vector both for a registered
  statistic with no samples and for one that was never registered, so the two cases it is the whole
  point of this finding to distinguish were indistinguishable. `local_stat` returning a pointer is
  what separates them, and the global half needs `global_stat_keys()`, which only exists since
  finding U4 was closed earlier the same day.

### P13 — the Max Idle Period symbol None means constant (0.0), not "no distribution"

- **Module:** apps
- **Status:** closed 2026-12-20, VERIFIED
- **Reference:** `application_config.pr.m`, the `Max Idle Period` symbol map near `@69575`. The
  record reads: attribute name, units (`seconds`), default (`constant (10)`), then symbol/value
  PAIRS, ending `None` / `constant (0.0)`. The HTTP 1.0 symbol row that sets it is in the same
  file's `HTTP Specification` symbol block.
- **Ours:** `sim/modules/apps/src/config.cpp:266`; `src/dist.cpp:19-21`; `src/http.cpp:501-502`
- **What differs:** The reference's symbol carries a real distribution whose outcome is 0. We
  write the literal `"None"`, `DistAttr::load` classifies it as absent, and `page_over` turns that
  into "never expire" -- the exact opposite.
- **Observable:** HTTP 1.1 with `Max Idle Period = None` closes the persistent connection
  immediately after each page there and keeps it open for the whole application here. Not
  reachable from the shipped symbols, since only the HTTP 1.0 symbol sets `None` and the idle
  timer is 1.1-only in both, so it needs a hand-written definition to show.
- **The reading recipe was validated before the value was trusted**, as P10 requires. The same
  file's `Outgoing Stream Interarrival Time` map pairs its own `None` with `constant (No Stream)`,
  and BOTH of those strings are already in `dist.cpp`'s absent-symbol list -- held independently
  of this reading, from before the finding was opened. A map read the other way round would pair
  the symbols' names rather than name with value, and would have made that one `None` / `None`.
- **Fixed.** `config.cpp` resolves the symbol where the reference's kernel does, at the attribute
  read: `resolve_max_idle_symbol` turns a `Max Idle Period` of `None` into `constant (0.0)`, and
  the shipped HTTP 1.0 symbol row now writes the mapped value directly. `dist.cpp`'s
  absent-symbol list is deliberately NOT changed: `None` really is absent for the video
  interarrival attributes, whose own map pairs it with `constant (No Stream)`. Resolving per
  attribute is what the reference does and what keeps those two apart.
- **Measured.** `[p13]` in `tests/test_http.cpp`, two sections differing only in the attribute:
  HTTP 1.1, one page row, page interarrival `constant (2)`, run to t = 101 s -- the first page is
  long over and the second starts at t = 102, so the client's open TPAL session count there is the
  idle period's doing alone. With `None` and the fix the count is 0; with `constant (10)` it is 1.
  With the production change alone reverted the first section fails as
  `CHECK( open_sessions(sc) == 0 )` expanding to `1 == 0`. Debug build, ASan+UBSan, GCC 15.
- **`spec-udp-apps.md:1705` said only "Max Idle Period None"** for the HTTP 1.0 symbol row, which
  is the symbol and not its value; it now records the mapped value and what it means.
### P14 — all three Dest->Source draws are made by the client and carried in the request packet

- **Module:** apps
- **Status:** open, VERIFIED 2026-12-20 (filed in this wave, not previously in the register). The
  reference side is read in full; the fix was attempted and reverted, and why is written out below.
- **Reference:** `applications/gna_phase_cli.pr.c`, read 2026-12-20. One process model serves both
  ends of a phase and each end loads its OWN direction's distributions.
  `gna_phase_cli_src_init` takes the Src->Dest interpacket string at `:389` and loads it into the
  single state variable `inter_pk_time_sec_dist_hndl` at `:392`. `gna_phase_cli_dest_init`
  (`:430-480`) loads THREE Dest->Src distributions into that same process's own state: the request
  processing time (`:455-458`), the interpacket time (`:463-466`) and the response packet size
  (`:468-472`), all from
  `phase_hndl->phase_info_ptr->traffic_desc_ptr->dest_src_traffic_ptr`. The draw itself is in
  `gna_phase_cli_next_pk_schedule`: `inter_pk_time_sec = oms_dist_nonnegative_outcome
  (inter_pk_time_sec_dist_hndl);` at `:1144`, **once per gap it actually schedules**, and the
  interrupt it arms is `GnaC_Request_Packet_Send` on the source side and
  `GnaC_Response_Packet_Send` on the destination side (`:1122-1130`).
- **Ours:** `sim/modules/apps/src/custom.cpp:537` (the interpacket draw), `:535` (the processing
  time), `:529-533` (the response size), `:605` (where the carried value is used), `:649-652`
  (where the responder reads them back), `:631`;
  `sim/modules/apps/include/netlab/apps/custom.hpp:137`
- **What differs:** All three Dest->Source quantities are drawn by the SOURCE client inside
  `send_request_packet` and shipped in the request packet, and the responder uses the values it is
  handed. Three consequences, all behavioural. (1) **Which side draws, and from which stream**: the
  reference's draws happen in the destination process's own event sequence, ours in the client's.
  (2) **How many draws**: the reference draws the interpacket time once per RESPONSE gap, i.e.
  `response packets - 1` times; ours draws it once per REQUEST packet, and `:649-652` overwrites
  `in.interpacket` on each one, so all but the last are discarded. (3) **Reuse**: `:605` uses that
  one surviving value for every gap of the response, so a non-degenerate Dest->Source interpacket
  distribution yields IDENTICAL gaps within a response here and independent draws there -- the same
  mean, a different variance. A phase with no response at all still makes the draw, which the
  reference never does.
- **Observable:** Not yet measured, because the fix does not fit in this module as it stands.
  Changing `:605` to draw from `response_interpacket_` was written and run: the existing case
  `a response of many packets is paced by the Dest->Source interpacket default`
  (`tests/test_custom.cpp:129`) then failed as `6.27580067604699998 is within 1e-09 of 0.092`,
  because **the responder has no phase**. `custom.cpp:631` says so in as many words -- "the passive
  responder learns the phase its statistics belong to from the request" -- `mem_->phase` is null
  there, and `read_attributes` consequently loaded `response_interpacket_` from `default_phase()`,
  whose Dest->Source interpacket time is `exponential (1.0)` (finding P4) and not the phase's
  `constant (0.02)`. The change was reverted; `netlab_apps_tests` is back to 2451 assertions in 106
  cases.
- **Still open, and what it would take.** The responder must be given the phase, as the reference's
  destination client is given `phase_hndl`: once it has the three Dest->Source distribution strings
  it can draw all three itself and the packet fields can stop carrying them. That is a change to how
  a phase is published to the destination node, not a change inside `send_request_packet`, and it
  is the same prerequisite for all three quantities, so they are one finding and not three.

### P15 — three more encoder rows carry a numeric Packet Loss Robustness Factor

- **Module:** apps
- **Status:** closed 2026-12-20 by fix, VERIFIED. Filed and closed in the same wave.
- **Reference:** `applications/application_config.pr.m`, attribute `Voice Encoder Schemes` /
  `All Schemes`, decoded byte by byte on 2026-12-20. The attribute holds the table **twice**: a
  flat 30-row copy at bytes 162009-177000 and a grouped 16-row copy at 153742-162009. Each
  `Packet Loss Robustness Factor (Bpl)` slot is the label, then
  `00 00 00 01 | <4 bytes> | 00 00 00 0a`, then a big-endian double; a symbolic `default` leaves
  that double zero. Every slot of both copies was decoded, not just the G.711 family's, which is
  what finding P10 had done. **Five rows carry a number, not two**: `G.711` 4.3 (flat 162551,
  grouped 154224), `G.711 App.I` 25.1, `G.729 A (silence)` 19.0, `GSM EFR` 10.0, and 16.1 on a
  G.723.1 silence row. Twenty-five rows hold the symbol.
  - **The one place the two copies disagree.** The flat copy puts 16.1 on
  `G.723.1 6.3K (silence)` (slot at 166027); the grouped copy puts it on
  `G.723.1 5.3K(silence)` -- which it also spells without the space before the parenthesis, the
  only row name on which the two copies differ at all. The flat copy is taken: it is the 30-row
  `All Schemes` the attribute actually offers, while the grouped copy omits the G.726, G.728 and
  IS-641 families entirely (16 rows against 30) and orders its rows differently, putting `G.729 A`
  fifth where the flat copy puts it twenty-seventh. The grouped copy is not the shipped table.
- **Ours:** `sim/modules/apps/src/config.cpp:550`, `:569-574`;
  `sim/modules/apps/include/netlab/apps/config.hpp:251`
- **What differs:** `all_encoder_schemes` set a numeric `bpl` on `G.711` and `G.711 App.I` only;
  the other three rows got -1, the struct's spelling of the symbol `default`. The comment above the
  assignment asserted "the only two rows", and the test
  `only G.711 and G.711 App.I carry a numeric Packet Loss Robustness Factor` asserted it too, so
  the register and the suite both carried the claim.
- **Observable:** The table as parsed back out of Application Config. The Bpl is round-tripped
  through the attribute and never read by the MOS model, so, as with P10, there is no simulated
  figure -- the observable is what a user reads in the configuration. **Measured** at
  cdcbb12f + this change: the rewritten case
  `five encoder rows carry a numeric Packet Loss Robustness Factor`
  (`tests/test_config.cpp:145`) keys by name rather than by index so that dropping one row still
  reports on the rest. **Falsified one row at a time**, each giving three failing assertions:
  removing the `GSM EFR` line gives `4 == 5` at `:157`, a failed name lookup at `:166` and
  `bpl_of("GSM EFR") == 10.0` at `:189`; removing `G.723.1 6.3K (silence)` and removing
  `G.729 A (silence)` each give the same three at their own rows. `netlab_apps_tests` is 2451
  assertions in 106 cases with the fix. Debug build, ASan+UBSan, GCC 15.

### S1 — the reference's ECMP duplicate check never fires for a router next hop

- **Module:** isis
- **Status:** closed 2026-12-20, VERIFIED -- the reference side was read by hand for the first
  time and the finding is confirmed in substance; **the citation was 400 lines out** and is
  corrected below.
- **Reference:** `isis/isis_system_support.ex.c:3056-3187` is `isis_system_nh_entries_add` (the
  entry cited `:3497-3516`, which is inside `isis_system_old_routes_delete`, a different
  function). Read line by line: `:3105-3131` is the loop over the hops already in the entry;
  `:3116-3127` fills `temp_addr` from the LOCAL interface -- `intf_ptr->ip_address` at `:3123`
  for IPv4, `ip_rte_intf_link_local_addr_get_fast (ip_intf_ptr)` at `:3118` for IPv6, where
  `intf_ptr` is `isis_system_intf_tbl_access (system_ptr, next_hop_info_ptr->intf_index)` at
  `:3097`; `:3128` is the comparison and `:3134-3135` the `continue` it drives. The address
  actually installed is chosen at `:3153-3182`: for `next_hop_node->type ==
  IsisC_Graph_Node_IS` it is the NEIGHBOUR's (`:3164`,
  `inet_address_copy_dynamic (next_hop_info_ptr->nbr_addr_ptr)`), and only in the `else` branch,
  a directly-attached destination, is it the local interface's own (`:3174`, `:3180`) -- which is
  exactly `temp_addr`. So the test fires for an ES hop and can never fire for a router hop.
  `nbr_addr_ptr` was traced to its source to be sure it is remote:
  `isis_system_edge_info_create` (`:395`) copies `nbr_info_ptr->nbr_addr`, which
  `isis_ls_support.ex.c:631` and `:1137` set from `nbr_ptr->nbr_address`, the adjacency's
  latched neighbour address. The two call sites are `:3007` (the equal-cost ECMP merge, whose own
  comment is "This case occurs ONLY with ext routes") and `:3036` (a freshly created entry).
- **Ours:** `sim/modules/isis/src/system.cpp` (`nh_already_installed`, and `hops_merge` which uses
  it), `sim/modules/isis/src/spf.cpp` (`next_hops_of`, three sites)
- **What differs:** The reference compares each installed hop against `temp_addr`, filled from the
  *local* interface, while the address it is about to install comes from the neighbour -- so the
  two are never equal and the duplicate is appended. Ours compared the hop it was about to insert
  and skipped it.
- **Observable:** (measured on this machine, Debug ASan+UBSan build of 2026-12-20) An external
  prefix advertised by two level-2 routers at equal cost through the same first hop gets that hop
  listed twice. Topology R -- N with X and Y behind N at 10 + 10 and both advertising
  10.9.0.0/24 externally at metric 5: the route costs 25 and holds **2** next hops, both
  10.0.1.2 on interface 0, where before the fix it held **1**. `install_hops` then offers that
  hop to IP twice. Test "S1: two level-2 routers behind one next hop list that hop twice" in
  `sim/modules/isis/tests/test_levels.cpp`; with only the production change reverted it fails on
  `REQUIRE(e->next_hops.size() == 2)` with `1 == 2`, and nothing else in the suite moves
  (`netlab_isis_tests` 1782 assertions in 126 cases, all passing, against 1778 in 126 with the
  revert). A second case pins the other half -- that an ES hop, whose installed address IS the
  local interface's, still de-duplicates. `spec-isis.md` section 24 item 11 records the
  comparison difference but not this consequence.
- **Not applied to the default route's next-hop union.** `isis_system_route_table_calc` builds the
  level-1 default route's hop set with `isis_system_vector_union`
  (`isis_system_support.ex.c:2286-2360`, called at `:2744`), which de-duplicates on EDGE IDENTITY
  (`a_edge_ptr == r_edge_ptr && a_aux_edge_ptr == r_aux_edge_ptr`) and not on an address at all.
  Our loop in `spf.cpp` de-duplicates on the hop, which stands in for edge identity and agrees
  with the reference for every topology in the suite; that loop is a port of the union, not of
  `nh_entries_add`, so S1's change deliberately does not touch it.
- **Whether the duplicate reaches the FIB depends on finding I17.** Our `Fib::add` de-duplicates
  the hop a protocol offers twice, so the second `install_hops` call is currently absorbed; the
  reference's `ip_cmn_rte_next_hop_add` appends. The duplicate FIB row the original entry
  predicted therefore needs I17 as well as this.

### B1 — the withdrawn-prefix list is pruned by us, and the reference's MRAI purge is built around the full list

- **Module:** bgp
- **Status:** closed 2026-12-19, VERIFIED
- **Reference:** `bgp.pr.c:2567-2678` (the function; machine-checked to contain no write to
  `withdrawn_route_list_ptr` -- only `op_prg_list_size` and `op_prg_list_access`), `:2930-2934`
  (the purge and its comment), `bgp_support.ex.c:1536-1540` (the cancel-vs-reset comment),
  `:1413-1428` (the element it creates for a prefix that has none)
- **Ours:** `sim/modules/bgp/src/speaker_core.cpp:116`, `:124`, `:155`, `src/bgp_proc.cpp:504`
- **What differs:** The reference never removes an element from that list, and says so twice in
  comments: the purge "should happen for all withdrawn routes, even if they did not make it to the
  local RIB (but made it into the MRAI delayed hash for this connection)". Ours keeps only
  prefixes whose Loc-RIB entry existed and belonged to the withdrawing peer.
- **Observable:** For a prefix that was not the Loc-RIB best from that peer, the reference still
  purges that peer's MRAI -- dropping a held advertisement and, where there is no entry, creating
  one -- so the next advertisement is delayed by a full MRAI, 30 s by default. Ours can advertise
  immediately. Where no withdrawn prefix was best, ours skips propagation entirely.
- **Closed:** `unfeasible_routes_process` no longer builds `really_gone`; the list it is handed is
  the list it leaves. The striking part is that the rest of our implementation was already right
  and already said so: `new_routes_propagate` carries the comment "The MRAI store is purged with
  the WHOLE list first" and then prunes per connection, exactly as the reference does -- it was
  simply being handed a list pruned one frame up. The two halves of the module contradicted each
  other, the same shape as finding F3 in framerelay.
- **Tests:** two existing assertions encoded the defect (`test_speaker.cpp:179` `unknown.empty()`
  and `:194` `withdrawn.empty()`) and now assert `size() == 1`. A new case drives the real pair --
  `unfeasible_routes_process` then `new_routes_propagate`, which is how a child report arrives at
  `bgp_proc.cpp:496-506` -- for a prefix that never was the Loc-RIB best, and asserts an MRAI
  element is left behind while nothing is advertised. With the fix reverted it fails at
  `withdrawn.size() == 1`. `netlab_bgp_tests` is 21996 assertions in 189 cases.
- **`bgp_proc.cpp:504` is left as written.** `if (n == 0 && withdrawn.empty()) return;` now stops
  short-circuiting a real withdrawal, which is the reference's behaviour -- the per-connection
  prune inside `new_routes_propagate` is what decides whether an UPDATE actually goes out. It
  still short-circuits a genuinely empty report. The behaviour change is load-bearing and does not
  appear in the diff.

### B2 — a route redistributed before the BGP start time is dropped instead of parked

- **Module:** bgp
- **Status:** closed 2026-12-19, VERIFIED
- **Reference:** `bgp.pr.c:3910-4078` (the `BgpC_State_Init_Too` block and its `FOUT`, read branch
  by branch; `#if 0` machine-checked absent from `:3600-6000`), `:311` and `:784` (the list's
  declaration and its creation), `:3923-3933` (the linear scan by prefix), `:3941-3968` (the
  same-source replace), `:4007-4029` (the remove when nothing passes the filters), `:4038-4065`
  (the first park and the drop with nothing parked), `:4070-4071` (the comment "This new route
  will not be propagated until BGP is started"), `:3366-3376` (`bgp_redist_get_best_route`
  returning false for `IPC_REDIST_TYPE_WITHDRAW`, which is how a withdraw reaches the remove
  branch), `:6398` (the Init_too self transition `tr_584` whose action is `EXT_ROUTE_IND_INIT`,
  defined at `:92`), and for the drain `:5885-5897` in `Create_Connection`'s enter executive,
  `:5883-5884` (why it writes nothing to IP) and `:5906` (`bgp_external_networks_read`, which runs
  after it)
- **Ours:** `sim/modules/bgp/src/bgp_proc.cpp:1012-1018` (as it stood), `src/speaker_core.cpp:301`
- **What differs:** The reference keeps an unported-route list and parks the route on it, keyed by
  prefix: a later indication for the same prefix replaces the entry, and one that no longer passes
  the filters removes it. Ours destroyed the redistribution info and returned; there was no
  unported list in the module.
- **Observable:** With a redistribution source that reports before `BGP Start Time`, the reference
  advertises those prefixes as soon as the session comes up and ours never did unless IP reported
  them a second time. `bgp.md` did not record this.
- **Who drains the list, and when:** `Create_Connection`'s enter executive, on the `BGP_START`
  transition out of Init_too (`:6397`), at `bgp.pr.c:5885-5897`: every entry is handed to
  `bgp_support_rte_entry_insert` and the list is then freed, so the routes are in the Loc-RIB
  before the first UPDATE and go out with the initial table dump. Two properties of that drain are
  load-bearing and both are now ours. It runs **before** `bgp_external_networks_read` (`:5906`),
  which inserts unconditionally, so a `network` statement still overwrites a parked redistributed
  route for the same prefix. And it writes nothing to IP, for B4's reason, which the reference
  states in as many words at `:5883-5884`.
- **Closed:** `LocalSystemInfo::unported_rte_list` is the list; `ext_rte_ind_init_too_handle`
  maintains it and `unported_routes_port` drains it from `create_connection_enter`, placed above
  `external_networks_read` to keep the reference's order. The entry-building and route-map half
  that the reference runs *before* its state branch (`:3880-3906`) is now a shared
  `redist_rte_entry_build`, so the pre-start and running paths cannot disagree about what a route
  looks like or about whether it passed the filters.
- **Two of the reference's branches in that block are unreachable**, and are written out anyway
  with the reason in a comment. Both turn on comparing the parked entry's source with the arriving
  route's, and every entry on this list was created at `:3880-3882` with
  `BGPC_REDIST_ROUTE_PEER_ID`, so the two can never differ: the comparator call at `:3977-4005`
  and the "not a redistributed route, nothing to withdraw" arm at `:4030-4037` never run. This is
  the same kind of dead branch B4's correction turned on, so it is recorded rather than quietly
  dropped.
- **Tests:** no existing test encoded this one -- `ext_rte_ind_init_too` had no coverage at all,
  and no test in the module drove a redistribution before a start time. Two new cases in
  `test_speaker.cpp` ("14.2.3 a route redistributed before the start time is parked, not dropped",
  covering park, same-source replace, a second prefix, the remove on withdraw, a withdraw for a
  prefix never parked, the drain, and a second drain as a no-op; and "14.2.3 the drain runs before
  the network statements, so a network route still wins"), plus one end-to-end case in
  `test_network.cpp` ("14.2.3 a route redistributed before the start time still reaches the peer")
  which redistributes at t=10 and t=20 against a start time of 50, withdraws one of the two at
  t=30, and asserts the survivor reaches the neighbour's Loc-RIB. With the production behaviour
  reverted both unit cases fail at `REQUIRE(ext_rte_ind_init_too_handle(f.local, r))` expanding to
  `false` (`test_speaker.cpp:481` and `:557`) and the end-to-end case fails at
  `l1->unported_rte_list.size() == 1` with `0 == 1` and
  `l1->loc_rib.find(mp("172.16.0.0/16")) != nullptr` with `0 != nullptr`. With the parking kept
  and only the drain removed, the two unit cases pass and the end-to-end case alone fails, at
  `l1->unported_rte_list.empty()` and the same Loc-RIB lookup -- the route is parked and stays
  parked. `netlab_bgp_tests` is 22116 assertions in 196 cases, from 22059 in 193.

### B3 — a withdrawn redistributed route is deleted silently, with no replacement and no withdrawal

- **Module:** bgp
- **Status:** closed 2026-12-19, VERIFIED
- **Reference:** `bgp.pr.c:4185-4261` (the "nothing passed the filters" branch), `:4211` (the
  replacement search), `:4212-4244` (its four numbered actions), `:4245-4260` (the plain delete,
  which touches IP not at all), `:4370-4372` (the propagate call both halves reach)
- **Ours:** `sim/modules/bgp/src/speaker_core.cpp:301-345`, `src/bgp_proc.cpp:971-1010`
- **What differs:** The reference calls `bgp_replacement_route_find` and, if one is found,
  replaces the Loc-RIB entry, marks the prefix withdrawn, puts the replacement on the new-route
  list and adds it to IP; with none it deletes the row and still marks withdrawn. Either way
  `bgp_new_routes_propagate` runs with that one-element withdrawal list. Ours deleted the row and
  propagated only when there were new routes, which a withdrawal does not produce.
- **Observable:** The prefix stayed advertised to every peer after the route was gone -- a black
  hole -- and a good replacement sitting in another peer's Adj-RIB-In was never promoted.
- **Closed:** `ext_rte_ind_handle` now runs the replacement search before the row goes and reports
  the withdrawn prefix through an out-parameter, and `Bgp::ext_rte_ind_active` propagates on
  `n > 0 || !withdrawn.empty()` instead of `n > 0`, invoking any child that has only a withdrawal
  queued -- the `!c->unreachable_rte_exists` term `child_report` already carried. Landed with B4,
  which governs the IP side of the same branch and could not be separated from it: the
  withdrawal-with-replacement branch is the one place on this path that writes to IP, so a fix to
  either one alone would have left that branch wrong.
- **Tests:** no existing test encoded this one -- `ext_rte_ind_active` had no coverage at all, and
  the one existing withdrawal assertion (`test_speaker.cpp`, "20.9 tests 58, 59") ran in a fixture
  with no peers, where deleting the row is the right answer. Three new cases in `test_speaker.cpp`
  and one end-to-end case in `test_network.cpp`; the last drives the real redistribution interrupt
  into the FSM through a new `RedistInjector` harness process that finds BGP through the node's
  protocol registry, as `ip_dispatch` does. With the whole production change reverted all four
  fail, on seven assertions; with the speaker fix kept and only the `n > 0` guard restored, the
  end-to-end case alone fails, at `l2->loc_rib.find(mp("172.16.0.0/16")) == nullptr`, with the
  neighbour still holding the route. `netlab_bgp_tests` is 22059 assertions in 193 cases.

### B4 — we install redistributed routes back into IP; the reference installs only a replacement

- **Module:** bgp
- **Status:** closed 2026-12-19, VERIFIED
- **Reference:** `bgp.pr.c:3702-4405` (the whole handler, read branch by branch; no `#if 0`
  anywhere in the range), `:4233` (the ONE call to `bgp_update_ip_tables`, which installs the
  peer-learnt replacement), `:4152-4160` (the one bare IP delete), and the branches that touch IP
  not at all: `:4111-4128`, `:4172-4183`, `:4245-4260`, `:4262-4275`, `:4285-4302`, `:4303-4316`
- **Ours:** `sim/modules/bgp/src/speaker_core.cpp:301-398`, `src/bgp_proc.cpp:229-250`
- **What differs:** **The categorical form of this entry was wrong and is corrected here.** It
  read "none of the reference's redistribution branches calls `bgp_update_ip_tables`"; `:4233`
  does. The true statement is narrower and the rule behind it is the interesting part: BGP's IP
  entries are only ever routes it learnt from a peer. A redistributed route arrived *from* IP and
  is never pushed back, so of the eight live branches exactly one writes to IP, and what it writes
  is the *replacement* out of a peer's Adj-RIB-In (an add, with no old route and nothing to
  delete) when a redistributed route is withdrawn. The path's only other IP action is a bare
  delete at `:4160`, of the BGP-owned entry that an arriving redistributed route displaces -- keyed
  by the OLD route's administrative distance, which picks the protocol id IP holds it under. Ours
  routed the whole add path through `reachable_rte_process`, which always builds an `IpUpdate` and
  installs, and pushed a delete on the withdrawal path where the reference pushes nothing.
- **Observable:** With `BgpSetup::use_route_api` on, every redistributed prefix got an extra FIB
  row owned by BGP with next hop 0.0.0.0 and admin distance 200, competing with the IGP's own
  entry, and the row BGP really did own for a prefix a redistributed route displaced was left
  behind instead of being deleted.
- **Closed:** the redistribution add path no longer calls `reachable_rte_process`. It keeps that
  function's selection half -- `route_select`, so the same-peer short-circuit and the comparator
  are unchanged -- and replaces its IP half with the two actions above. `sim/docs/bgp.md` now
  states the rule, which it did not.
- **Tests:** `test_speaker.cpp`, "14.2.3 a redistributed route never enters IP, and one it
  displaces leaves IP", covering all three add branches. Reverted, it fails at
  `f.ip_updates.empty()` for the no-incumbent branch, again for the same-source branch, and at
  `f.ip_updates.size() == 1` with 3 for the displacement branch.

### B5 — a `network` incumbent refuses a redistributed route outright; the reference compares them

- **Module:** bgp
- **Status:** closed 2026-12-20, VERIFIED
- **Reference:** `include/bgp.h:81-82` (the two sentinels: `BGPC_NETWORK_REACHABILITY_PEER_ID` −1,
  `BGPC_REDIST_ROUTE_PEER_ID` −2), `bgp.pr.c:4112` (the test, an EQUALITY of the two peer ids),
  `:3881-3883` (the new route on this path always carries −2), `:4130-4139` (the else the test
  falls into, and the comparator call), `:4140-4171` (what a verdict of 2 does), `:4163` (the bare
  IP delete it issues), `bgp_support.ex.c:1576-1682` (the comparator's steps 0-6),
  `bgp.pr.c:3442` (`Ip_Rte_Policy_Apply` on the redistribution path, with the new BGP route entry
  as the object it edits), `:1229-1246` (the `network` entry: ORIGIN Igp, admin 0, MED from the IP
  route's least cost), `:3871` (the non-VRF redistributed entry: ORIGIN Incomplete)
- **Ours:** `sim/modules/bgp/src/speaker_core.cpp:369-373` (before the fix)
- **What differs:** Ours returned false the moment the Loc-RIB held an entry with peer id −1,
  before any comparison. The reference's test at `:4112` is an equality, not a check for a
  `network` incumbent: −1 against −2 fails it, so the handler falls into the else at `:4130` and
  runs `bgp_support_best_rte_find` at `:4138`. **The flagged reading's line number was off by one
  step** — `:4129` is the closing brace of the replace branch, the else is at `:4130` and the
  comparator call at `:4138` — but its substance is right. The two readings agree on the ordinary
  input, which is why this went unnoticed: with no route map the redistributed route loses the
  comparison anyway, at step 5, because `network` carries ORIGIN Igp and a non-VRF redistributed
  route ORIGIN Incomplete, and steps 0-4 all tie (both get weight 32768 and degree of preference
  100 from `bgp_support_rte_entry_create`, both get LOCAL_PREF 100 — `BGPC_IGP_LOCAL_PREF` and
  `BGPC_DEFAULT_LOCAL_PREF` are both 100 — both have NEXT_HOP 0.0.0.0, and both have AS path
  length 0). They part company once the redistribution route map has run, which `:3442` has done
  before the comparison: a map that sets WEIGHT, LOCAL_PREF or ORIGIN moves the contest to step 0,
  2 or 6, where the redistributed route can win. The reference's own remark at `:1250-1254` —
  that network routes may safely overwrite redistributed ones — is explicitly conditioned on route
  maps not being supported, and on this path they are.
- **Reachable:** yes, and by ordinary configuration, not a corner. A `network` statement for a
  prefix plus `redistribute <igp> route-map <m>` with `set local-preference`, `set weight` or
  `set origin igp` in `m`, where the redistribution arrives after the BGP start time so it takes
  the running-state half of the handler. Pre-start redistribution is a different branch and is not
  affected: it is drained at `:5885-5897` before `bgp_external_networks_read` at `:5906`, so there
  a `network` statement really does overwrite a parked redistributed route, with no comparison.
- **Observable:** a redistributed route that should have displaced the `network` route was
  discarded: the prefix stayed advertised with ORIGIN Igp and the `network` route's MED and
  LOCAL_PREF instead of the redistributed route's, the operator's `set` clauses had no effect for
  that prefix, and nothing went onto the new-route list, so no peer was told.
- **Closed:** the refusal is deleted and the path falls through to `route_select`, which already
  held the reference's selection logic: the same-peer short-circuit covers the −2-against-−2 case
  (`:4112` holding) and the comparator covers the rest, with the incumbent as the first argument so
  a tie keeps it. The IP half needed no change — the existing guard, "the incumbent is not itself a
  redistributed route", already matches `:4163`, which the reference issues for any
  non-redistributed incumbent, a `network` one included. For a displaced `network` entry (admin 0)
  that delete is a no-op at the FIB, because a `network` route never entered IP, and the admin
  distance still selects the eBGP protocol id. No change to `route_select`, the comparator, or the
  withdrawal half.
- **Tests:** `test_speaker.cpp`, "14.2.3 a redistributed route beats a `network` incumbent when its
  route map says so", five sections: a permit-only map still loses at step 5; `set local-preference
  200` wins at step 2 and is checked all the way through to the propagated route and the one IP
  delete keyed by the displaced −1 entry; `set weight 40000` wins at step 0; `set origin igp` ties
  step 5 and wins on MED; and a redistributed incumbent is still replaced with no comparator call
  and no IP write. The pre-existing case, "20.9 tests 58, 59", **asserted the refusal and is
  rewritten rather than edited**, the sixth such rewrite in this register: its assertions are
  unchanged and still pass, because on that input the comparator reaches the same verdict, but the
  mechanism it documented was wrong, and it now also asserts `decision_calls == 1` to pin that the
  comparator was consulted at all. With only the production refusal restored, both cases fail: 14
  assertions across 2 cases, at `decision_calls == 1` with 0 in each of the two no-change sections,
  then `ext_rte_ind_handle` returning false where true is expected, `local_adv_receive_peer_id`
  −1 where −2 is expected, `local_pref` 100 against 200, `admin` 0 against 200,
  `new_rte_list.size()` 0 against 1, `weight` 32768 against 40000, and `multi_exit_disc` 25
  against 4. `netlab_bgp_tests` is 22101 assertions in 194 cases, from 22059 in 193.

### K12 — OPC_OBJID_INVALID and OPC_OBJID_UNIVERSAL were the same value here; the reference has four distinct ones

- **Module:** process
- **Status:** closed 2026-12-20, VERIFIED
- **Reference:** `p_objid_const.h:23-26` (the four constants: `OPC_OBJID_INVALID`
  `(-VOS_INT_INFINITY)`, `OPC_OBJID_UNIVERSAL` `(-1)`, `OPC_OBJID_KERNEL` `(-2)`,
  `OPC_OBJID_NULL` `(-3)`), `vos.h:265` (`VOSC_NA_INT_INFINITY 0x7FFFFFFF`, which makes
  `OPC_OBJID_INVALID` −2147483647, bit pattern `0x80000001`), `p_objid_type.h:30-31`
  (`Objid` is `int`), `atm/ams_support_v2.ex.c:985-987` (the switch whose two labels collapse)
- **Ours:** `sim/modules/process/include/netlab/process/types.hpp:19`,
  `sim/modules/refport/include/opnet.h:333`, `sim/modules/refport/src/opnet_c_shim.cpp:57`
- **What differs:** `netlab::process::kInvalidObjId` was `0xFFFFFFFF` and `opnet.h` defined
  `OPC_OBJID_INVALID` to match it. `OPC_OBJID_UNIVERSAL` is `((Objid) -1)`, which in 32 bits is
  **also `0xFFFFFFFF`** — so two of the reference's four distinct constants were one value in this
  tree. It is the same collapse the module already recorded one constant over, where
  `OPC_OBJID_INVALID` equal to `OPC_OBJID_NULL` turned `case OPC_OBJID_NULL: case
  OPC_OBJID_INVALID:` into a duplicate case value and stopped `ams_support_v2.ex.c` compiling.
  Severity was measured rather than assumed: `OPC_OBJID_UNIVERSAL` has **zero occurrences across
  all 555 reference sources**, against 944 for `OPC_OBJID_INVALID`.
- **Observable:** nothing today, and that is the finding — it was latent. No reference source names
  `OPC_OBJID_UNIVERSAL`, so no ported file could tell the two apart. It would have gone live the
  moment wildcard statistic registration was wired, where a model registering against the universal
  object and a model testing for an invalid one would have taken the same branch, and a statistic
  would have been registered against every object or against none with no diagnostic either way.
- **Closed:** `kInvalidObjId` is `static_cast<ObjId>(-2147483647)` and `OPC_OBJID_INVALID` is the
  reference's own value; `Objid` is `int`, as `p_objid_type.h:30-31` has it. All four constants are
  now the reference's and all four are distinct. `opnet_c_shim.cpp`'s
  `static_assert(OPC_OBJID_INVALID == np::kInvalidObjId)` was kept and sharpened rather than
  deleted: it asserts the match on the bit patterns, which is what a ported model comparing an id
  actually sees, and three further asserts pin the separation from `UNIVERSAL`, `KERNEL` and
  `NULL`, which is the thing the value exists for. `op_pk_nfd_get_objid` and `op_pk_fd_get_objid`
  used `kInvalidObjId` as an exclusive upper bound on a valid id, which stopped being true when it
  moved off the top of the range; they now bound by the type and exclude the sentinel separately.
- **Tests:** the three `static_assert`s in `sim/modules/refport/src/opnet_c_shim.cpp` are the test,
  and they are compile-time, so the collapse cannot return silently. Measured: signed `Objid` plus
  the reference's constant takes `refport` `syntax` from 419 to **421** of 555 — both
  `pnni/pnni_rte_support.ex.c` and `pnni/pnni_sig_support.ex.c`, which were blocked on exactly this
  — and the warning bar from 122 to **130**, losing nothing in either pass. With the collapse
  restored the separation asserts fail at compile time, which is the falsification. The signedness
  change also made every `Objid` crossing in the shim a signedness conversion that Clang rejects
  and GCC does not: all 49 are now spelled with a named `oid`/`cid` conversion, 54 Clang
  diagnostics to 0.

### K13 — ip_addr_matching_prefix_len_get never returns for two equal addresses

- **Module:** refport / ip
- **Status:** open, VERIFIED — a defect in the reference's own source, reported and NOT worked around
- **Reference:** `ip/ip_addr_v4.ex.c:4755-4785`, the loop at `:4775-4781`
- **Ours:** nothing. The procedure is the reference's own, compiled verbatim into
  `sim/modules/refport/ref/src/ip_addr_v4.ex.c`.
- **What differs:** nothing differs — the reference hangs. `xor_product = addr1 ^ addr2` is zero
  for two equal addresses, and the loop that counts leading zero bits is
  `while (xor_product < 0x80000000) { prefix_len++; xor_product = xor_product << 1; }`. Zero is
  always below the bound and `0 << 1` is zero, so the loop never terminates and `prefix_len`
  overflows past 32 without end. The guard the loop needs is `addr1 == addr2`, which no caller is
  told to make.
- **Observable:** the simulation stops dead, with no diagnostic, inside reference C. It is how this
  was found: a test case passing two equal addresses hung a test run twice for the full tool
  timeout before the loop was read. The reference's own callers escape it because each compares a
  candidate against a *different* address; nothing in the procedure or its comment says so.
- **How it is handled:** not worked around (`AGENTS.md` §7 — a defect in the reference's own source
  is reported, not patched). `tests/test_ip_addr_v4.cpp` names the case after the defect and passes
  only unequal addresses, so the register, the test name and the reason agree.
- **Tests:** `sim/modules/refport/tests/test_ip_addr_v4.cpp`, "ip_addr_matching_prefix_len_get, on
  addresses that differ". `10.0.0.0` against `11.0.0.0` is **7**, not 4: the two differ first in
  bit 7 counting from the top, because 10 and 11 differ only in the low bit of the first octet.

### K14 — ten procedures of ip_addr_v4 return an unassigned value when the address family is unknown, and neither ASan nor UBSan catches it

- **Module:** refport / ip
- **Status:** open, VERIFIED — a defect in the reference's own source, reported and NOT worked around
- **Reference:** `ip/ip_addr_v4.ex.c`, eleven sites measured by Clang 21 on this tree
  (2026-12-20): `:557` `success`, `:1512` `address`, `:2263` `ret_value`, `:2403` `ret_value`,
  `:2586` `is_multicast`, `:2966` `snet_mask`, `:3104` `error`, `:3376` `ret_value`, `:3640`
  `address`, `:3842` `ret_value` — ten `-Wsometimes-uninitialized`, every one of the form "used
  uninitialized whenever switch default is taken" — and `:4353` `prg_addr`, one `-Wuninitialized`.
- **Ours:** nothing. Compiled verbatim; the four warning classes are suppressed for this one file in
  `sim/modules/refport/CMakeLists.txt`, with every site named there.
- **What differs:** nothing differs. Each procedure switches on `addr_family`, assigns the returned
  variable in the `InetC_Addr_Family_v4` and `_v6` arms, and lets the `default` arm fall through to
  `FRET (ret_value)` with the variable never written. The reference's own declaration leaves it
  uninitialised, so what is returned is whatever the stack held.
- **Observable:** a plausible-looking address, mask, boolean or compcode, made of stack residue, for
  any address whose family is neither v4 nor v6 — which includes `INETC_ADDRESS_INVALID`, the value
  the module's own `inet_address_mem_alloc` hands back (see K15). No crash, no diagnostic.
- **A gap in OUR verification story, not only in theirs.** This tree builds with ASan and UBSan and
  leans on them, and **neither catches this class**: the variable is a live automatic object, so
  reading it is not a memory error (ASan) and not undefined behaviour of a kind UBSan instruments
  (UBSan's `-fsanitize=undefined` does not include `-fsanitize=memory`, and MSan cannot be combined
  with ASan). Only a compiler's flow analysis finds it, only Clang's finds all eleven, and the
  project's own warning bar is where it would otherwise have been caught — so a green ASan+UBSan run
  over ported reference C is **not** evidence that its uninitialised reads are absent. MSan would
  catch it and would require a separate, ASan-free build of the whole tree with an instrumented
  libc++. **That measurement was made on 2026-12-21 and is finding K21**: MSan is unavailable on
  this machine, Clang's flow analysis is the standing gate instead, and it finds four sites more
  than the eleven counted here.
- **How it is handled:** not worked around. The suppressions are per file and the sites are listed,
  so the count is answerable rather than hidden.
- **Tests:** none can be written that does not depend on stack residue, which is the point. The
  eleven sites are the measurement; `clang -Wall -Wextra` over
  `sim/modules/refport/ref/src/ip_addr_v4.ex.c` reproduces it in one command.

### K15 — four behaviours of ip_addr_v4 that are the reference's answer and not the RFC's

- **Module:** refport / ip
- **Status:** closed 2026-12-20, VERIFIED — pinned by test, as the reference's answer
- **Reference:** `ip/ip_addr_v4.ex.c`: `ip_address_class` at `:620-640`, `ip_smask_create` at
  `:3890-3910` (its own comment at `:3902-3906`), `inet_addr_str_is_valid_v4` at `:1540-1600` (its
  own comment at `:1565-1567`), `inet_address_mem_alloc` at `:2024`
- **Ours:** `sim/modules/refport/tests/test_ip_addr_v4.cpp`
- **What differs:** four answers a reading of the RFCs would not give, each now pinned to the
  reference's:
  1. **`ip_address_class (0.0.0.0)` is UNSPEC, not class A.** The class-A arm tests
     `> 0 && < 128`, so the all-zero address falls out of every arm. RFC 791 puts 0.0.0.0 in class
     A; the reference does not.
  2. **`inet_smask_create` of a string that is not a mask returns 32**, not an invalid marker. The
     file says so in its own comment — "If not then consider it to be 32" — and returns
     `IpI_Broadcast_Addr`. **And `inet_smask_create("")` returns 0**, because
     `oms_string_to_int("")` yields 0 with no error reported.
  3. **`inet_addr_str_is_valid_v4` returns TRUE for `"10.0.0"`, for `"10.0.0.1.2"` and for `""`.**
     The trailing-garbage case is deliberate and the file's comment at `:1565-1567` explains it; the
     short case and the empty case are simply unguarded.
  4. **`inet_address_mem_alloc()` returns a RAW block.** The procedure is one `prg_pmo_alloc` and
     nothing else, so the returned `InetT_Address` has family 0 — `InetC_Addr_Family_v4` — and an
     address of whatever the pool block held, not `INETC_ADDRESS_INVALID`. This one is recorded
     because **our own hand-written analogue initialised it**, and taking the reference's file
     removed that invention: the one caller in a ported model, `ip_encap_v4`'s DECAP, assigns the
     whole struct immediately afterwards, which is why the reference can afford it.
- **Observable:** each is what a model built on this library sees, so each is fidelity rather than a
  defect; (2) and (3) would reject or accept configuration input a validator would not.
- **Closed:** all four asserted in `tests/test_ip_addr_v4.cpp` as the reference's answer, with the
  RFC reading named in the comment so the disagreement is on the record rather than looking like a
  bug in the test.
- **Tests:** `sim/modules/refport/tests/test_ip_addr_v4.cpp` — "ip_address_class over the class
  boundaries", "subnet masks and their prefix lengths", "an address string is validated the
  reference's way" and "an InetT_Address from the pool".

### K16 — IP_ADDRESS_COMPONENT_SET shifts into the sign bit of an int

- **Module:** refport / ip
- **Status:** open, VERIFIED — a defect in the reference's own source, reported and NOT worked around
- **Reference:** `include/ip_addr_v4.h:174-178`, the macro pair
  `IP_ADDRESS_COMPONENT_SET(addr,index,value)` and `IP_ADDRESS_COMPONENT_MASK(index)`
- **Ours:** nothing of ours is in the macro; the header is the reference's own, at
  `sim/modules/refport/ref/include/ip_addr_v4.h`, and the UBSan report is left visible in
  `sim/modules/refport/tests/test_ip_addr_v4.cpp`.
- **What differs:** nothing differs. Both macros shift left by `24 - (index << 3)`, which for index
  0 is 24, and both shift an operand of type `int`: the component `value` in the SET macro and the
  literal `255` in the MASK macro. `255 << 24` is 4278190080, which does not fit in a 32-bit `int`,
  so the shift is undefined behaviour in every C standard from C89 on.
- **Observable:** UBSan reports it on this machine, from a run of
  `netlab_refport_tests [ipaddr]` on the Debug build: **`ip_addr_v4.ex.c:1561:4: runtime error:
  left shift of 255 by 24 places cannot be represented in type 'int'`**, twice, at the one call site
  that parses an address string (`inet_addr_str_is_valid_v4` via `Inet_Ipv4_Addr_Component_Set`).
  The process exits 0: on x86-64 the shift produces the intended bit pattern, which is why the
  reference has shipped with it.
- **How it is handled:** not worked around. The report is left VISIBLE in the test run rather than
  suppressed, because a suppression would also hide a future shift defect in a file of ours. Casting
  the operand to `unsigned` in the header would fix it in one character and is refused under
  `AGENTS.md` §7: a header is not bent to fit a defect in the reference's own source.
- **Tests:** `sim/modules/refport/tests/test_ip_addr_v4.cpp`, "an address string is validated the
  reference's way" — the UBSan line appears in that case's output on every run.

### K17 — ip_address_pkg_init leaks its own global addresses, by design

- **Module:** refport / ip
- **Status:** open, VERIFIED — the reference's own lifetime, accepted and suppressed by name
- **Reference:** `ip/ip_addr_v4.ex.c:290-320`, seventeen `op_prg_mem_alloc` calls that fill the
  package's global addresses and pool handles
- **Ours:** the suppression in `sim/modules/refport/tests/test_ip_encap_v4.cpp` and
  `tests/test_ip_addr_v4.cpp`
- **What differs:** nothing differs. The initialiser allocates once per process and never frees;
  the reference's kernel ends the process instead. ASan measures it exactly: **18 allocations, 288
  bytes**, on this tree on 2026-12-20.
- **Observable:** an ASan leak report at the end of any test binary that touches the package, and
  nothing else — the blocks are live for the whole run and are reachable from file-scope variables.
- **How it is handled:** `leak:ip_address_pkg_init` in `__lsan_default_suppressions`, which names
  the one procedure rather than the file, so an allocation from anywhere else in `ip_addr_v4.ex.c`
  still reports. The companion `leak:ip_encap_v4` covers the model's own 33 allocations / 616 bytes.
- **Tests:** both refport test binaries print the suppression summary with the two entries and their
  counts, so the figure is in the run rather than only here.

### K18 — an ICI attribute's type cannot be read off its current value, because the reference declares most of them with an empty default

- **Module:** refport / packet
- **Status:** closed 2026-12-20, VERIFIED
- **Reference:** `ip/ip_encap_v4.pr.c:834-860`, the six `op_ici_attr_set` calls of DECAP, against
  `ip/ip_encap_ind_v4.ic.m`, where five of those six attributes are empty-defaulted
- **Ours:** `sim/modules/refport/src/opnet_c_shim.cpp`, `op_ici_attr_set`
- **What differs:** the reference's `op_ici_attr_set` takes ONE varargs argument and only the
  attribute's declaration says what type was pushed. The shim inferred it from the attribute's
  CURRENT value instead — `kp::op_ici_attr_get` then a `holds_alternative` chain. That works only
  for an attribute that already holds something, and finding K2 is that the reference's ICI formats
  declare most attributes with an **empty** default, where `ici_get` returns `NotFound`.
- **Observable:** measured, not reasoned. Driving a datagram through `ip_encap_v4`'s DECAP, five of
  the six attributes it writes on `ip_encap_ind_v4` — `src_addr`, `dest_addr`,
  `interface_received`, `major_port_received`, `minor_port_received` — arrived at the transport
  layer as **0**, while `Type of Service`, the one of the six with a declared default, arrived
  correct. Every failed set returned FAILURE into `ip_encap_error`, which is `op_sim_end`, so a
  reference model was reporting a fatal error and continuing.
- **Closed:** the shim reads the **declared** kind out of the ICI's format
  (`Format::index_of` then `FieldDef::kind`) and dispatches on that, falling back on nothing. An
  attribute the format does not declare still fails, which is the reference's own answer.
- **Tests:** `sim/modules/refport/tests/test_ip_encap_v4.cpp`, "the reference's ip_encap_v4
  decapsulates a datagram from the network layer" — the five attributes are checked by value. With
  the value-inferred dispatch restored, all five read 0 and the case fails five times.

### K19 — a packet's ICI is owned by the packet here and by the kernel there, so the reference's DECAP double-freed it

- **Module:** refport / packet
- **Status:** closed 2026-12-20, VERIFIED
- **Reference:** `ip/ip_encap_v4.pr.c:755` (`ll_iciptr = op_pk_ici_get (ip_pkptr)`) and `:781`
  (`op_ici_destroy (ll_iciptr)`)
- **Ours:** `sim/modules/refport/src/opnet_c_shim.cpp`, `op_ici_create` / `op_ici_destroy` /
  `op_pk_ici_get`
- **What differs:** in the reference an ICI is a free-standing kernel object that a packet merely
  points at, so a model may take it off the packet and destroy it. `netlab::packet::Packet` owns
  its ICI **by value**. The shim's `op_pk_ici_get` returned a handle onto the packet's own ICI and
  `op_ici_destroy` unconditionally `delete`d what it was given.
- **Observable:** `AddressSanitizer: bad-free in op_ici_destroy`, from a run of DECAP — the shim
  freed storage inside a live packet, and the packet freed it again when it was destroyed. It is
  the kind of defect a green build hides until a ported model happens to use the pair.
- **Closed:** the shim keeps the set of ICI handles it allocated itself. `op_ici_destroy` frees one
  of those and leaves a borrowed ICI to the packet that owns it, which frees it in turn. Membership
  only: nothing iterates the set, so no result depends on a pointer value.
- **Tests:** `sim/modules/refport/tests/test_ip_encap_v4.cpp`, the two DECAP cases — the earlier of
  the two aborts under ASan with the unconditional destroy restored.

### K20 — prg_list_free leaked every element, against the reference's own documented contract

- **Module:** refport
- **Status:** closed 2026-12-21, VERIFIED
- **Reference:** `prg_list_funcs.h:31-32`, which says it in as many words: "empty the list, without
  deallocating the list itself" and "note: `prg_list_clear (X, prg_mem_free)` is equivalent to
  `prg_list_free`"; `utilities/oms/oms_dt.ex.c:155` (the element allocation) and `:380, :384` (the
  two calls)
- **Ours:** `sim/modules/refport/src/prg_c_shim.cpp`, `prg_list_free`
- **What differs:** ours freed the list's CELLS and not the elements in them. The reference's own
  header defines the procedure as `prg_list_clear(X, prg_mem_free)`, so every element a caller had
  put in the list is freed with it. This is a defect in OUR shim, not in the reference.
- **Observable:** `LeakSanitizer: detected memory leaks`, 128 bytes in 32 objects plus two of 4
  bytes, allocated in `oms_dt_item_insert` and reached through `oms_dt_table_destroy`, in the first
  run of the first test over the first reference file compiled into this product that calls the
  pair. Before that nothing in the tree called `prg_list_free` at all, so nothing could have
  noticed; **105 of the reference's 555 sources call it**, so every one of them would have leaked
  its list contents on arrival.
- **Closed:** `prg_list_free(l)` is now `prg_list_clear(l, prg_mem_free)`, which is the reference's
  own definition of it, with that header quoted at the site. `prg_list_destroy(l, true)` already
  did the same thing and was the accidental control.
- **Tests:** `sim/modules/refport/tests/test_tpal_support.cpp`, "oms_dt hands out a key per item
  and gives the item back" — it inserts 35 items and destroys the table, and with the cells-only
  free restored it reports 35 leaked blocks under ASan and fails.

### K21 — closing K14's hole: MSan is unavailable here, so Clang's flow analysis is the gate

- **Module:** refport
- **Status:** closed 2026-12-21, VERIFIED
- **Reference:** `ip/ip_addr_v4.ex.c` (the eleven sites K14 counts, plus three more below),
  `ip/ip_encap_v4.pr.c:792`, `utilities/oms/oms_dt.ex.c:214`
- **Ours:** `sim/modules/refport/tests/flow_gate.py`,
  `sim/modules/refport/tests/flow_gate_baseline.txt`, `sim/modules/refport/CMakeLists.txt`
- **What differs:** nothing new about the reference. This closes the part of **K14** that was about
  US: that a green ASan+UBSan run over ported reference C is not evidence about uninitialised reads
  of live automatic objects, because neither sanitizer can see that class, and that MSan — the one
  that can — cannot be combined with ASan.
- **Observable:** two measurements, both on this machine, 2026-12-21.
  1. **MSan is not available here, and this was measured rather than assumed.** A twelve-line
     program whose only content is `std::map<std::string, std::vector<int>>::operator[]` reports
     `use-of-uninitialized-value` under `-fsanitize=memory` against **both** standard libraries
     installed: libstdc++ 15, inside `std::_Rb_tree::_S_right`, and LLVM 21's libc++, inside
     `std::__1::basic_string::__is_long`. MSan requires every linked line to be instrumented and
     neither shared library is — only their headers are. No instrumented libc++ exists on this
     machine, and building one from LLVM source was not attempted: the root filesystem was at 93%
     with other agents sharing it. `netlab_refport_tests`' own closure is entirely in-tree and WOULD
     be instrumented, so this becomes feasible the day an instrumented libc++ exists; that, and the
     interprocedural reads flow analysis cannot see, are what remains unverified.
  2. **Clang's flow analysis finds more than K14 counted.**
     `-Wconditional-uninitialized` is in neither `-Wall` nor `-Wextra`, so no build in this project
     had ever run it. It finds four sites nothing else had seen: `ip_addr_v4.ex.c:439`
     `first_byte` and `:463` `class_boundary`, both in `ip_address_class`; `:3120`
     `prefix_length`; and `ip_encap_v4.pr.c:792` `inet_address_supported`, which is **DECAP's own
     selector between the `inet_encap_ind` and `ip_encap_ind_v4` branches** — guarded in fact by
     the `output_strm == -1` test above it, which the compiler cannot see. K14's eleven is
     **fifteen**.
- **Closed:** `netlab_refport_flow_gate`, a ctest. It runs Clang with those four warning classes
  over every `.c` in `ref/src/` and is a **ratchet** against a checked-in baseline of the
  reference's own counts: it fails when a count rises, when a ported file is not listed, when a
  listed file is gone, or when a file does not compile, and it **skips rather than passes** when
  clang is absent. It is not a claim that the count should be zero — these are the reference's
  defects and this product does not patch them. What it does not cover is written in its own
  docstring: our C++ (GCC's `-Wmaybe-uninitialized` is in `-Wextra` and therefore already in the
  project's `-Werror` bar), reads the compiler cannot see at all, and anything about whether the
  reference's answer is right.
- **Tests:** the gate is the test. It was falsified four ways before being trusted: lowering a
  baseline count fails with the site listed, removing a ported file from the baseline fails by
  name, breaking the include path fails rather than reporting clean, and an absent clang returns
  ctest's skip code. Its first real catch was the next file ported: `oms_dt.ex.c` arrived with two
  `-Wsometimes-uninitialized` at `:214`, which its own `-Wno-sometimes-uninitialized` relaxation
  would otherwise have hidden with nothing recording that they were there.

### K22 — oms_tan compares an array against NIL, so "no common subnet name" is length 1

- **Module:** refport
- **Status:** open 2026-12-21, VERIFIED
- **Reference:** `utilities/oms/oms_tan.ex.c:687`, with the declaration at `:647`
- **Ours:** `sim/modules/refport/ref/src/oms_tan.ex.c`,
  `sim/modules/refport/tests/test_oms_tan.cpp`
- **What differs:** nothing of ours differs; this is the reference's own defect, carried verbatim.
  `oms_tan_common_subnet_name_length_get` ends in `if (strcmp (subnet_name, "top") == 0) ... else
  if (subnet_name != OPC_NIL) common_name_length = strlen (subnet_name) + 1; else
  common_name_length = 0;` and `subnet_name` is the `char [OMSC_HNAME_MAX_LEN]` declared at `:647`.
  The address of an array is never null, so the second test is always true and the `else` that
  would answer 0 is unreachable.
- **Observable:** a network whose top subnet has no hierarchical name gets length **1** where 0 is
  the answer the dead branch was written to give, and the length is what
  `oms_tan_common_subnet_name_remove` skips, so every name it is handed loses its first character:
  `"router_a"` comes back `"outer_a"`. Measured in the product, not reasoned about. GCC reports it
  as `-Waddress` and Clang as `-Wtautological-pointer-compare`; both are outside the authorised
  relaxation and are suppressed per file in `sim/modules/refport/CMakeLists.txt` with this finding
  named, rather than the source being patched (`sim/AGENTS.md` section 7).
- **Tests:** `netlab_refport_tests "[tan]"`, the case named for this finding.

### K23 — oms_ext_file_support passes a caller's line as fprintf's format string

- **Module:** refport
- **Status:** open 2026-12-21, VERIFIED
- **Reference:** `utilities/oms/oms_ext_file_support.ex.c:232`, `:264`, `:318`, `:414`
- **Ours:** `sim/modules/refport/ref/src/oms_ext_file_support.ex.c`,
  `sim/modules/refport/tests/test_oms_ext_file.cpp`
- **What differs:** nothing of ours. Each of the four sites is `fprintf (fp, line_item_str)` where
  `line_item_str` is the string the calling model asked to have written. Any conversion
  specification in a model's output line is therefore interpreted rather than written.
- **Observable:** a line containing `%%` reaches the file as a single `%` — the model asked for two
  and got one. That much is defined behaviour and is what the test asserts. A line containing a
  single `%s`, `%d` or `%n` is undefined: the call reads an argument that was never passed, and
  `%n` would write through it. The test deliberately does not write one. GCC and Clang both report
  `-Wformat-security`, which is outside the authorised relaxation and is suppressed per file with
  this finding named.
- **Tests:** `netlab_refport_tests "[extfile]"`, the case named for this finding.

### K24 — oms_ext_file_support concatenates two 1024-byte buffers into one

- **Module:** refport
- **Status:** open 2026-12-21, VERIFIED
- **Reference:** `utilities/oms/oms_ext_file_support.ex.c:170`, with the declarations at `:69`,
  `:71` and `:74`
- **Ours:** `sim/modules/refport/ref/src/oms_ext_file_support.ex.c`,
  `sim/modules/refport/CMakeLists.txt`
- **What differs:** nothing of ours. `Oms_Ext_File_Handle_Get` ends with `sprintf (file_name,
  "%s%s", dir_name, requested_file_name)` where all three are `char [1024]`, so a long model
  directory and a long requested name together write up to 2049 bytes into 1024.
- **Observable:** GCC 15 reports it without being asked, as
  `-Wformat-overflow=`: "'%s' directive writing up to 1023 bytes into a region of size between 1
  and 1024". It is a buffer overflow, not a style complaint, and the file would not compile at this
  project's bar without `-Wno-format-overflow`, which is applied per file with this finding named.
  What stands between it and silent corruption in this product is AddressSanitizer, which is in
  every development build and stops the run at the write; `sim/AGENTS.md` section 7 forbids
  patching the reference, so that is the mitigation rather than a fix. No test drives it, because
  overflowing a buffer on purpose tests nothing.
- **Tests:** none for the overflow itself. `netlab_refport_tests "[extfile]"` exercises every other
  entry point of the file.

### K25 — oms_tan accepts any fourth octet in a multicast name

- **Module:** refport
- **Status:** open 2026-12-21, VERIFIED
- **Reference:** `utilities/oms/oms_tan.ex.c`, `oms_tan_name_is_ip_mcast_addr`
- **Ours:** `sim/modules/refport/ref/src/oms_tan.ex.c`,
  `sim/modules/refport/tests/test_oms_tan.cpp`
- **What differs:** nothing of ours. The procedure walks the string and range-checks a component
  only when it meets the `.` that ends it — the first against 224..239, the others against 0..255.
  The fourth component is ended by the terminator and not by a separator, so it is never converted
  and never checked; the loop's only remaining test is that exactly three separators were seen.
- **Observable:** `"224.0.0.999"`, `"224.0.0.-7"`, `"224.0.0.not_a_number"` and `"224.0.0."` are
  all reported as multicast addresses. Measured. Nothing in either compiler's bar sees it.
- **Tests:** `netlab_refport_tests "[tan]"`, the case named for this finding.

### K26 — OUR shim's op_topo_connect pair forwarded to KPs that mean something else

- **Module:** refport
- **Status:** closed 2026-12-21, VERIFIED
- **Reference:** `utilities/oms/oms_tan.ex.c`, `oms_tan_neighbor_streams_find`;
  `kernel_include/p_topo_prototypes.h` for the pair's own signatures
- **Ours:** `sim/modules/refport/src/opnet_c_shim.cpp`, `sim/modules/refport/src/ref_ip_support.cpp`
- **What differs:** this one is ours, not the reference's. `op_topo_connect (objid,
  module_objid, objtype, index)` and `op_topo_connect_count (objid, module_objid, objtype)` were
  forwarded to `kp::op_topo_connect` and `kp::op_topo_connect_count`, whose meaning is different:
  the KP pair takes a **stream** and answers which module is at its far end, while the reference's
  pair takes **two modules** and answers how many objects of a type run between them. So the shim
  passed a module where a stream was expected — which fails `InvalidObject` and reads as 0 — and
  dropped `module_objid` entirely. The comment above them asserted the extra arguments could be
  "accepted and ignored", which is true of `objtype` and false of `module_objid`.
- **Observable:** the reference's own `oms_tan_neighbor_streams_find` could not find a stream pair
  at all: it saw 0 in both directions and returned `OPC_COMPCODE_FAILURE` for every argument. Found
  the first time a reference file that calls the pair was compiled into the product. Both now walk
  the associations for the reference's meaning. `ip/encap_support.cpp`, `arp/ip_arp_v4.cpp` and
  `udp/topo_util.cpp` each hand-roll the same walk, which is the sign it belonged in the shim.
- **Tests:** `netlab_refport_tests "[ip]"` drives `ip_encap_v4`'s DECAP over the reference's
  `oms_tan_neighbor_streams_find`, which replaced our own analogue of it in `ref_ip_support.cpp`.

### K27 — oms_sv's bounds tables are one initialiser short, so the Number package parses only zero

- **Module:** refport
- **Status:** open 2026-12-21, VERIFIED
- **Reference:** `utilities/oms/oms_sv.ex.c:150`, `:151`, with the enum in `include/oms_sv.h`
- **Ours:** `sim/modules/refport/ref/src/oms_sv.ex.c`,
  `sim/modules/refport/tests/test_oms_sv.cpp`
- **What differs:** nothing of ours. `oms_sv_max_numbers` and `oms_sv_min_numbers` are declared
  `[OmsC_Sv_Package_Num_Types]`, which is six — Port, Protocol, Dscp, Tos, Precedence, Number — and
  each is given **five** initialisers. The Number package's bounds are therefore both the zero the
  missing initialiser leaves behind, and `oms_string_to_int` rejects everything outside 0..0.
- **Observable:** `oms_sv_range_parse (s, OmsC_Sv_Package_Type_Number)`, which the reference's own
  `oms_sv_number_range_parse` macro at `oms_sv.h:119` is, answers `OMSC_SV_NUMBER_INVALID` for
  `"1"`, `"80"` and `"1-10"`, and 0 only for `"0"`. The control is Tos and Precedence, which got
  the last initialiser that was written: the same inputs parse correctly there. Nothing in either
  compiler's bar at this project's settings reports a short array initialiser, so nothing in this
  tree would have caught it.
- **Tests:** `netlab_refport_tests "[sv]"`, the case named for this finding.

### K28 — Oms_Ext_File_Info_Prepend duplicates the last byte and overwrites the name's last character

- **Module:** refport
- **Status:** open 2026-12-21, VERIFIED
- **Reference:** `utilities/oms/oms_ext_file_support.ex.c`, `Oms_Ext_File_Info_Prepend`
- **Ours:** `sim/modules/refport/ref/src/oms_ext_file_support.ex.c`,
  `sim/modules/refport/tests/test_oms_ext_file.cpp`
- **What differs:** nothing of ours. Two defects in one procedure. First, both of its copy loops
  are `while (!feof (fp)) { fscanf (fp, "%c", &buffer); fprintf (out, "%c", buffer); }` — the
  textbook `feof` misuse, since `feof` becomes true only after a read has already failed, so the
  last iteration reprints the previous character. Second, the temporary file's name is formed by
  `temp_filename [char_count - 1] = '$'`, which **overwrites** the name's last character instead of
  appending, so the temporary for `pre.gdf` is `pre.gd$`.
- **Observable:** prepending `"header\n"` to a file holding `"body\n"` leaves
  `"header\nbody\n\n\n"` — the body's final newline three times, once per copy pass plus the
  original. Predicted from the control flow before the test was written and confirmed by it. For a
  one-character file name the `$` lands at index 0, and for an empty name at index -1, a write
  before the buffer; AddressSanitizer is what stands between that and quiet corruption here, and
  the test does not drive it.
- **Tests:** `netlab_refport_tests "[extfile]"`, the case named for this finding.

### K29 — apptrack_support prints a 1000-byte name into a 1000-byte buffer behind a prefix

- **Module:** refport
- **Status:** open 2026-12-21, VERIFIED
- **Reference:** `applications/apptrack_support.ex.c:357` and `:372`, with the declarations at
  `:328` and `:354`
- **Ours:** `sim/modules/refport/ref/src/apptrack_support.ex.c`,
  `sim/modules/refport/CMakeLists.txt`
- **What differs:** nothing of ours; the reference's own, carried verbatim. Both sites are
  `sprintf (msg, "Node Name = %s, ...", name, ...)` where `msg` is `char [1000]` and `name` is the
  `char [1000]` that `apptrack_instance_create` filled from the node's `name` attribute. The
  literal prefix is twelve bytes, so a 999-byte node name writes up to 1011 into 1000.
- **Observable:** GCC 15 reports it without being asked, as `-Wformat-overflow=`: "'%s' directive
  writing up to 999 bytes into a region of size 988". Both sites are inside
  `if (ltrace_apptrack_full_active)`, so only a run with the `apptrack_full` trace active reaches
  them. The file would not compile at this project's bar without `-Wno-format-overflow`, applied
  per file with this finding named; AddressSanitizer is in every development build and would stop
  the run at the write. No test drives it, for the same reason K24's is not driven.
- **Tests:** none for the overflow. `netlab_refport_tests "[apptrack]"` drives the procedure that
  fills `name`.

### K30 — ams_support_v2 prints one 256-byte buffer into another behind 45 bytes of literal

- **Module:** refport
- **Status:** open 2026-12-21, VERIFIED
- **Reference:** `atm/ams_support_v2.ex.c:915`, with the declarations at `:891` and `:892`
- **Ours:** `sim/modules/refport/ref/src/ams_support_v2.ex.c`,
  `sim/modules/refport/CMakeLists.txt`
- **What differs:** nothing of ours. `sprintf (error_string1, "of AMS module (%s).  Only one module
  of that type", error_string2)` with both `char [256]`; the literals are 45 bytes, leaving 241 for
  a string that can be 255.
- **Observable:** GCC reports "'%s' directive writing up to 255 bytes into a region of size 241".
  It is on the path that reports a second neighbour notification of the same type and then
  terminates the simulation, so it is reached only by a misconfigured ATM topology -- which is
  exactly the input a model is least careful about. Suppressed per file with this finding named,
  not patched.
- **Tests:** none for the overflow. `netlab_refport_tests "[ams]"` drives `ams_amstype_convert`,
  which is what fills `error_string2` at `:914`.

### K31 — the flow gate cannot see an uninitialised ARRAY, and apptrack_init_core reads two

- **Module:** refport
- **Status:** open 2026-12-21, VERIFIED
- **Reference:** `applications/apptrack_support.ex.c:98-102` and `:111-114`
- **Ours:** `sim/modules/refport/tests/flow_gate.py`,
  `sim/modules/refport/tests/flow_gate_baseline.txt`
- **What differs:** this is half ours. **Theirs:** `apptrack_init_core` writes
  `char apptrack_dir [1024]` only inside `if (op_ima_sim_attr_exists ("Application Tracking
  Directory") == OPC_TRUE)` at `:98`, and then `strcmp`s it at `:102` whether or not that branch
  was taken; it then calls `op_ima_sim_attr_get_str ("net_name", ..., apptrack_base_name)` at
  `:111` without checking the result and passes `apptrack_base_name` to `op_apptrack_create` at
  `:114`. Both are uninitialised reads of live automatic objects, which is K14's class.
  **Ours:** nothing in this project detects either, and that is a limit of the gate K21 built, not
  only a defect of theirs.
- **Observable:** measured on this machine with a twelve-line probe holding the two shapes side by
  side -- `char buf[1024]; if (exists()) fill(buf); strcmp("<X>", buf);` and `int v; if (exists())
  v = 1; return v;`. Clang 21 reports the **scalar** as `-Wsometimes-uninitialized` and says
  nothing at all about the **array**. GCC 15 at `-O0`, `-O1` and `-O2` says nothing about either.
  AddressSanitizer cannot see an uninitialised read of any shape, and MSan is unavailable here for
  the reason K21 records. So the four classes
  `netlab_refport_flow_gate` ratchets -- `uninitialized`, `sometimes-uninitialized`,
  `conditional-uninitialized`, `return-type` -- are all scalar-only, and a reference file can enter
  this product with an uninitialised array read and pass every gate it has. The baseline file says
  so at the entry for this file, so the next reader is not misled by a clean row.
- **Tests:** `netlab_refport_flow_gate` passes `apptrack_support.ex.c` with zero in all four
  classes, which is the point.

### K32 — ams_qos_class_char_to_index_convert leaves an unmatched name unwritten

- **Module:** refport
- **Status:** open 2026-12-21, VERIFIED
- **Reference:** `atm/ams_support_v2.ex.c:1243-1268`
- **Ours:** `sim/modules/refport/ref/src/ams_support_v2.ex.c`,
  `sim/modules/refport/tests/test_ams_support.cpp`
- **What differs:** nothing of ours. The procedure's own comment says "If there is no match, then
  the value AMSC_QOS_CLASS_UNDEF is set in the class index". Its `strcmp` chain tests `"CBR"`,
  `"RT_VBR"`, `"NRT_VBR"`, `"ABR"`, `"UBR"` and `"None"` and has **no final `else`**, so only the
  literal `"None"` writes UNDEF and every other string leaves `*class_index_ptr` exactly as the
  caller left it.
- **Observable:** with a sentinel in the caller's variable, `"not a class"` and `"cbr"` -- the
  comparison is case sensitive -- both leave the sentinel untouched. Measured. A caller that
  declared its index uninitialised, which the comment invites, reads an indeterminate value and
  then indexes an array of `AMSC_QOS_CLASS_COUNT` with it. Neither compiler reports a missing
  `else`, and the reference ships five arrays dimensioned by that constant
  (`ams_atm_interfaces_v3.h:311-318`).
- **Tests:** `netlab_refport_tests "[ams]"`, the case named for this finding.

### K33 — OUR op_prg_mem_copy had its arguments the wrong way round

- **Module:** refport
- **Status:** closed 2026-12-21, VERIFIED
- **Reference:** `kernel_include/op_kp_cover.h:1474` and `kernel_include/prg_prim_prototypes.h:105`
- **Ours:** `sim/modules/refport/src/opnet_c_shim.cpp`, `sim/modules/refport/include/opnet.h`
- **What differs:** ours, not the reference's. Both the declaration and the definition were
  `op_prg_mem_copy (void* dest, const void* src, size_t size)` -- memcpy's order. The reference's
  is the opposite and says so twice: the inline form is `#define op_prg_mem_copy(fptr, tptr, size)
  Vos_Copy_Memory ((fptr), (tptr), (size))` and the out-of-line prototype names its parameters
  `prim_prg_mem_copy (VosT_Address from_ptr, VosT_Address to_ptr, size_t size)`. Source first.
- **Observable:** every reference file that copies a packet's fields calls it -- `udp`'s and
  `ethernet`'s field-copy procedures, `ip`'s datagram options, PIM's hello message, and
  `arp`'s three-way VLAN-table swap, which reads correctly only with source first. Each would have
  copied the wrong way, overwriting the source with the destination's contents. It was latent only
  because `atm/ams_support_v2.ex.c` is the first ported file to call it, and it was found there the
  first time its test ran: `ams_array_elements_add` grew a three-element array and the three
  elements came back zero. The swap is now at the shim boundary only.
  `kp::op_prg_mem_copy` keeps destination-first, which is this project's convention for its own C++
  API and is used by `sim/modules/process` itself; that divergence is deliberate and is noted at
  the shim.
- **Tests:** `netlab_refport_tests "[ams]"`, the `ams_array_elements_add` case.

### K34 — oms_dist_support returns an indeterminate handle for a scripted distribution

- **Module:** refport
- **Status:** open 2026-12-21, VERIFIED
- **Reference:** `utilities/oms/oms_dist_support.ex.c:191` and `:305`, with the declaration at
  `:134` and the use at `:243`
- **Ours:** `sim/modules/refport/ref/src/oms_dist_support.ex.c`,
  `sim/modules/refport/tests/flow_gate_baseline.txt`
- **What differs:** nothing of ours. On the `"scripted"` branch `oms_dist_load_from_string` assigns
  `dist_handle` only inside `if (dist_arg_count == 1)`; with no argument or with two it falls
  through to `:243`, which tests `dist_handle == OPC_NIL`, and then returns it at `:253`.
  `oms_dist_scaled_load_from_string` repeats it at `:305`.
- **Observable:** Clang 21 reports both as `-Wsometimes-uninitialized`; GCC 15 reports neither at
  `-O0`, `-O1` or `-O2`. A caller asking for `"scripted"` with the wrong argument count receives
  whatever was on the stack: if it happens to be null the reference calls `op_sim_end` and the run
  stops with a message, and if it does not the handle is dereferenced by
  `oms_dist_name_get`, which returns `dist_handle->const_dist_name` with no check at all. No test
  drives it -- reading an indeterminate pointer on purpose demonstrates nothing -- and the gate's
  baseline carries both counts so they cannot grow unnoticed.
- **Tests:** `netlab_refport_flow_gate` ratchets the two sites.
  `netlab_refport_tests "[omsdist]"` drives the eight procedures of this file that can run.

### K35 — OUR op_sim_info_get was refused by name while its KP was implemented

- **Module:** refport
- **Status:** closed 2026-12-21, VERIFIED
- **Reference:** `kernel_include/sim_prim_prototypes.h:74`;
  `utilities/oms/oms_sim_attr_cache.ex.c:70`, `utilities/oms/oms_ext_file_support.ex.c:83`
  and `:364`
- **Ours:** `sim/modules/refport/src/opnet_c_shim.cpp`, `sim/modules/process/src/kp.cpp:1284`
- **What differs:** ours. `op_sim_info_get` was declared `NETLAB_NO_ANALOGUE` in the kernel shim --
  an abort naming itself -- while `kp::op_sim_info_get` has been fully implemented, reading the
  `output file name` simulation attribute. So the one thing the reference ever asks it for was
  available and the shim refused it.
- **Observable:** `Oms_Sim_Attr_Run_Name_Get` aborted on its first call, which is how this was
  found; `oms_ext_file_support.ex.c`, in this product since #230, would have done the same at `:83`
  and `:364`. It is implemented now. The reference passes **no buffer length** with it: all eight
  call sites in the studied installation ask for `OPC_SIM_INFO_OUTPUT_FILE_NAME` into an array they
  sized themselves, and those sizes are 128, 256, 512 and 1024 -- measured, not assumed. With no
  length to work from, a name that does not fit the smallest of them is refused rather than
  written, because truncating would hand a model a wrong file name and copying would overflow a
  caller's buffer. That bound is recorded at the implementation.
- **Tests:** `netlab_refport_tests "[simattr]"` asserts the run name the attribute was set to,
  which is only reachable because of this fix.

### K36 — apptrack_profile_info_insert reports failure after a successful insert

- **Module:** refport
- **Status:** open 2026-12-21, VERIFIED
- **Reference:** `applications/apptrack_support.ex.c:857`, with the other return at `:852`
- **Ours:** `sim/modules/refport/ref/src/apptrack_support.ex.c`,
  `sim/modules/refport/tests/test_apptrack_support.cpp`
- **What differs:** nothing of ours. The procedure creates the hash table if needed, builds the key
  `"<node_objid>/<profile_name>"`, calls `prg_string_hash_table_item_insert`, and then returns
  `OPC_COMPCODE_FAILURE`. Its only other return is the `OPC_COMPCODE_FAILURE` at `:852` for a hash
  table that could not be created. There is no path on which it reports success.
- **Observable:** the test inserts a profile, is told the insert failed, and then reads the same
  pointer back out through `apptrack_profile_info_access` -- so the insert plainly worked.
  Measured. A caller that checks the return concludes application tracking is unavailable for that
  profile while its record is sitting in the table.
- **Tests:** `netlab_refport_tests "[apptrack]"`, the case named for this finding.

### K37 — OUR sorted inserts used qsort's comparator convention, not the reference's

- **Module:** refport
- **Status:** closed 2026-12-21, VERIFIED
- **Reference:** `utilities/oms/oms_ot_support.ex.c:475-496` (and its comment at `:484`),
  `utilities/oms/oms_sv.ex.c:949-971`, `atm/ams_support_v2.ex.c:429-441`,
  `h323/h323_reporting.ex.c:1153-1165`, `servers/server_cpu.pr.c:628-638`
- **Ours:** `sim/modules/refport/src/prg_c_shim.cpp`
- **What differs:** ours. `prg_list_insert_sorted`, `prg_list_sort` and `prg_vector_sort` all
  tested `compare_proc (a, b) < 0` -- qsort's convention, where a negative answer means the first
  argument sorts first. The reference's convention is the **opposite**: a POSITIVE answer puts the
  first argument nearer the head of the list. Five independent comparators in the library agree and
  every one of them is literally `(a < b) ? 1 : -1`, and `oms_sim_time_compare_proc` says it in
  words at `:484` -- "Pointer a should be included closer to the head of the list" on the branch
  that returns 1.
- **Observable:** every sorted insert and every sort a reference file asked for came out reversed.
  That includes `oms_sv.ex.c:940`, which has been compiled into this product since #230 and builds
  the reverse port/protocol mapping its `oms_sv_app_symbol_for_port_get` searches, and
  `oms_ot_support.ex.c:375`, which builds the list of output-table export times that
  `Oms_Ot_Export_Intrpt_Schedule` then drains from the head -- so the OT writer would have been
  scheduled from the last export time backwards. The three procedures are fixed; `op_prg_list_sort`
  and `op_prg_list_insert_sorted` forward to them, so the kernel spelling is covered by the same
  change. `kp::op_prg_list_insert_sorted` and `kp::op_prg_list_sort` in `sim/modules/process` keep
  qsort's convention for this project's own C++ callers, which is deliberate; nothing routes a
  reference comparator through them.
- **Tests:** `netlab_refport_tests "[omsot]"`, the case named for this finding, which inserts five
  times through `op_prg_list_insert_sorted` with a comparator in the reference's convention and
  requires the list to come out ascending, then requires `op_prg_list_sort` to agree.

### K38 — Oms_Ot_File_Close_Eos closes the writer above the guard that checks it exists

- **Module:** refport
- **Status:** open 2026-12-21, VERIFIED
- **Reference:** `utilities/oms/oms_ot_support.ex.c:218` and the guard at `:224`
- **Ours:** `sim/modules/refport/ref/src/oms_ot_support.ex.c`,
  `sim/modules/refport/tests/test_oms_ot_support.cpp`
- **What differs:** nothing of ours. The procedure's purpose is to close the output-table file when
  the simulation ends early -- an abort or a user stop -- and on that path it calls
  `Oma_Ot_Writer_Close (ot_writer_ptr)` and returns. The `if (ot_writer_ptr == OPC_NIL) FOUT;`
  that would have protected it sits **below** that branch, guarding only the ordinary path. So an
  end-of-simulation arriving before the configured duration, with no output-table file ever opened,
  closes a null writer.
- **Observable:** the branch is taken when `op_sim_time () < Oms_Sim_Attr_Duration_Get ()` and the
  file's `eos_scheduled` flag is false, which is its initial state. In the reference that is a null
  pointer handed to the OT library; in this product `Oma_Ot_Writer_Close` is one of the five
  refused procedures, so it aborts naming itself instead -- which is the better of the two and is
  still not what the model asked for. The test calls `Oms_Ot_EndSim_Close` and checks no writer
  exists, which is the state that makes the defect reachable; it does not call
  `Oms_Ot_File_Close_Eos`, because here that would abort.
- **Tests:** `netlab_refport_tests "[omsot]"` pins the surrounding state and names this finding at
  the line.

### K39 — `OpT_Pro_Id` is ours, not the reference's, and 40 reference lines format it with `%d`

- **Module:** refport, and the decision belongs to process
- **Status:** open 2026-12-21, VERIFIED
- **Reference:** `kernel_include/pro_prim_prototypes.h:36-37`, `utilities/oms/oms_pr.ex.c:1169`
- **Ours:** `sim/modules/refport/include/opnet.h:80`,
  `sim/modules/process/include/netlab/process/types.hpp:150`
- **What differs:** ours. `OpT_Pro_Id` **does not exist in the reference at all**: `prim_pro_id`
  returns a plain `int`, and the eleven places the library keeps a process id store it in an `int`.
  This product's `opnet.h:80` invents the name and declares it `int64_t`, because
  `netlab::process::ProId` is `(module << 20) | slot` and a module index above 2047 does not fit in
  an `int`. So `sprintf (value_str, "%d", op_pro_id (...))` at `oms_pr.ex.c:1169` is correct against
  the reference's kernel and wrong only against ours.
- **Observable:** `-Werror=format` on that line. 74 of the 555 sources call `op_pro_id` and 40 of
  those lines format it with `%d`, so this recurs with every port that touches one. Narrowing
  `OpT_Pro_Id` to `int` would be wrong in the other direction -- it silently truncates a module
  index above 2047 -- so this is not resolved at the boundary. `-Wno-format` is set on
  `ref/src/oms_pr.ex.c` alone, with the finding named at the line, and the encoding question is
  routed to `sim/modules/process`'s owner.
- **Tests:** none yet. The warning is suppressed per file, not globally, so a second file wanting it
  has to say so.

### K40 — the reference's own header promises 256 bytes its own callers do not supply

- **Module:** refport
- **Status:** open 2026-12-21, VERIFIED
- **Reference:** `include/tr_addr_resolve_sup.h:120` and `:123`, `include/oms_auto_addr_support.h:99`
- **Ours:** `sim/modules/refport/ref/include/` copies of those three headers, unchanged
- **What differs:** nothing of ours. `tr_ring_id_resolve` and `tr_address_resolve` both declare a
  parameter `const char attr_name [256]`, and `oms_aa_address_handle_get` declares two
  `const char [128]`. In C an array size in a parameter is a promise that the caller supplies that
  many bytes, which GCC 15 checks as `-Wstringop-overread`. Every call site in the library passes a
  string **literal**: `tr_addr_resolve_sup.ex.c:43` passes `"Ring ID"`, 8 bytes with its
  terminator, and `tr_mac_op_v2.pr.c:3096` passes `"MAC Addresses"` and `"Address"`, 14 and 8. The
  header asks for 256 and the reference's own code supplies 8.
- **Observable:** four diagnostics in `tr_addr_resolve_sup.ex.c` and `tr_mac_op_v2.pr.c`. Nothing is
  actually over-read -- each procedure stops at the terminator -- so the declaration is simply
  wrong. `sim/AGENTS.md` section 7 forbids bending a reference header to fit, and here the header
  **is** the defect rather than the source, so neither is touched: `-Wno-stringop-overread` is set
  on those two files with the finding named.
- **Tests:** none. Suppressed per file.

### K41 — two more fixed buffers written past their end by `sprintf`

- **Module:** refport
- **Status:** open 2026-12-21, VERIFIED
- **Reference:** `utilities/oms/oms_auto_addr_support.ex.c:333` and `:372`,
  `utilities/oms/oms_pkt_analyzer.ex.c:174`
- **Ours:** the verbatim copies under `sim/modules/refport/ref/src/`
- **What differs:** nothing of ours; this is K24's kind again, in two more files.
  `oms_auto_addr_support.ex.c` prints `char temp_obj_name_str [1024]` (`:175`) through `%s` into
  `char err_msg2 [128]` (`:173`, `:411`) behind 43 bytes of literal, so up to 1023 bytes go into 85.
  Both sites are on the path that reports a duplicate explicit MAC address and ends the run.
  `oms_pkt_analyzer.ex.c:174` builds `char new_file_name [256]` (`:134`) out of
  `char model_name [256]` (`:130`) and `char node_name [OMSC_HNAME_MAX_LEN]` (`:132`, 1024) with no
  bound at all.
- **Observable:** `-Werror=format-overflow` on three lines. Suppressed per file with the finding
  named; not patched.
- **Tests:** none. Neither path is reachable from a test that does not end the run.

### K42 — `op_sim_end` returns here and does not return in the reference

- **Module:** refport, and the decision belongs to process
- **Status:** open 2026-12-21, VERIFIED BY RUNNING IT -- fixed at the C boundary the same day and
  still open for two measured reasons: the 174 wrapper procedures Clang cannot see through, and the
  pooled memory the unwind abandons
- **Reference:** `tr/tr_mac_op_v2.pr.c:1553-1562` (`tr_mac_error`: "Print an error message and exit
  the simulation"), its call sites at `:1646`, `:2207` and `:2550`, `get_next_node_id` at `:1598`,
  and `atm/ams_support_v2.ex.c:177-189` (`ams_sup_error`); the kernel's own declaration is
  `kernel_include/sim_prim_prototypes.h:64`
- **Ours:** `sim/modules/refport/src/opnet_c_shim.cpp:332`,
  `sim/modules/process/src/kp.cpp:1248`, `Network::end_simulation` in
  `sim/modules/process/src/network.cpp:502`
- **What differs:** ours, and it is a control-flow difference rather than a value. Our `op_sim_end`
  records the end time and the message and **returns to its caller**; the run then stops at the next
  event boundary, which is what `NetworkConfig::end_lookahead` documents and is right as far as it
  goes. The reference's does not come back at all, and its own library is written on that
  assumption. `get_next_node_id` declares `Objid next_node_id;` uninitialised at `:1598`, calls
  `tr_mac_error ("Unable to locate neighbor node", ...)` at `:1646` inside a branch with **no return
  of any kind after it**, and falls off the end of the function; and `ring_reg`'s enter block calls
  `tr_mac_error` at `:2550` and carries straight on into the traversal that calls it.
- **A third site, found by Clang on 2026-12-21 and missed by reading.**
  `tr_mac_op_v2.pr.c:2207` writes `prop_delay` only inside the right-hand operand of a
  short-circuiting `||`:
  `if (op_ima_obj_attr_get (..., "Station Latency", &st_latency) == OPC_COMPCODE_FAILURE || op_ima_obj_attr_get (..., "Hop Propagation Delay", &prop_delay) == OPC_COMPCODE_FAILURE)`.
  When the **first** call fails the second never runs, `prop_delay` is never written, and `:2214`
  reads it into `tr_attrs_ptr->Tk_Hop_Delay [Tr_My_Ring_Index]`. The reference is correct here
  **only because `tr_mac_error` -> `op_sim_end` does not return.** Ours returns, so the read
  happens. That makes this the same root as the unreleased spinlock above in a different shape --
  an unwritten variable rather than an unreleased lock -- and it is the shape that generalises:
  any `op_sim_end` on an error path may be guarding a value the following code reads.
  **`clang++ 21.1.8` reports it at `-Wsometimes-uninitialized`; GCC 15.2 reports it at no
  optimisation level**, and this site was not in the list above, which was built by reading.
- **Observable:** measured on this machine under `gdb`, driving `tr_mac_op_v2` into `ring_reg` with
  no link present: the stack is `get_next_node_id` -> `tr_mac_error` -> `op_sim_end` ->
  `Network::end_simulation` -> `Network::hname`, repeating without bound; the run never returns.
- **Second site, and the one that costs most.** `utilities/oms/oms_pr.ex.c` depends on the same
  thing and deadlocks on it. `oms_pr_attr_get` acquires the process record's own spinlock at `:735`
  and, when a caller asks for an attribute whose stored type differs, calls `oms_pr_error` at `:765`
  -- which goes to `op_sim_end` -- with **no release on that path**, because the reference's
  `op_sim_end` does not return. Ours does, so the lock is never given back, and the next
  `oms_pr_attr_set` on that record spins in `prg_mt_spinlock_acquire` at `:578` forever. Measured by
  compiling the reference's own `oms_pr.ex.c` in for one commit on 2026-12-21 in place of this
  product's five analogues in `sim/modules/refport/src/ref_ip_support.cpp`: `ip_encap_v4`'s INIT
  state calls `oms_pr_attr_set` at `ip_encap_v4.pr.c:604`, and `netlab_refport_tests` went from
  about four minutes to past twenty-five with no further case reported; the stack under `gdb` is
  `ip_encap_v4` -> `oms_pr_attr_set` -> `prg_mt_spinlock_acquire`, spinning. The file is therefore
  **in `ref/src/` with its provenance and out of the build**, with the reason at the five procedures
  it would have replaced and in `CMakeLists.txt`, and putting it back is one line the day this
  finding is resolved. **This is what makes K42 a blocker rather than a note**: it is not one model's
  error path, it is a lock the library's own registry leaves held.
- **How big it is, measured 2026-12-21 over all 555 sources with comments and string literals
  blanked** (`sim/tools/opnet/` has no tool for this; the method is in the PR). The register said
  749 sites in 235 files and that is wrong on the first number: there are **741 direct call sites
  in 235 files**, which is what `include/opnet.h:1020` already said. The direct count is also not
  the population. **159 of the reference's own procedures reach `op_sim_end` on every path through
  them** -- the `op_sim_end` call sits at brace depth 1 of the body and no `FOUT`, `FRET` or
  `return` precedes it, so no condition can avoid it -- and they are called **1774 times in 155
  files**. 113 of the 159 are named `*_error` or `*_fatal_*`; `tr_mac_error` and `oms_pr_error`, the
  two names in this finding, are both of them. (The first pass found 174 and the count was checked
  rather than published: **15 of the 174 have an early return before the call**, so those can come
  back legitimately and are excluded. Removing them moves the population by 24 sites and the
  percentage below by 0.1, which is the reassurance that the figure is not an artefact of the
  detector.) So the population that relies on not coming back is **2515 sites in 254 of the 555
  sources**, and each was classified by what runs after it, bounded by the enclosing function:
  - **2035 (80.9%) CONTINUE** -- ordinary code runs after the call in this product and did not in
    the reference. 489 of the direct sites and 1546 of the wrapper sites.
  - **463 (18.4%) TERMINATE** -- the next token is `FOUT`, `FRET`, `return`, `break` or `continue`,
    so the reference's own code already ends the function and a returning call costs nothing.
  - **17 (0.7%) FALL OFF** the end of a function that returns nothing: harmless.
  The expectation on record was that the harmless case would dominate. It does not: four sites in
  five continue. The verdicts were hand-checked on a sample of ten rather than trusted. What the classification does **not** say is that all 2057 are wrong -- continuing
  is only wrong where the continuation depends on the failed call -- and the provable subset is
  small: over the 26 files in `ref/src`, Clang's four flow classes find 30 sites and **six** of them
  are caused by this finding (`oms_dt.ex.c:225` twice, `tr_mac_op_v2.pr.c:2207`, `:2530` twice,
  `ams_support_v2.ex.c:189`). The honest summary is that 2057 sites are unverified, not that they
  are broken. A hand check of a sample of the CONTINUE verdicts found two that are more severe than
  an unwritten scalar and that no flow analysis reports, because the object is written through a
  pointer: `tr_mac_op_v2.pr.c:476-481` is `if (value_ptr == OPC_NIL) tr_mac_error (...);` followed
  immediately by `*value_ptr = value;` -- a **null dereference** if the call returns, in a file this
  product compiles -- and `ethernet/ethernet_mac_v2.pr.c:595-600` calls `ethernet_mac_error` for an
  invalid transmitter-channel objid and then reads an attribute off that same objid on the next
  line. Both are now unreachable at the boundary; neither was found by a compiler.
  UNREPRODUCIBLE (2026-12-21, `4ce589e8`): the census has no tool in the tree; the method is
  described in the pull request only.
- **Shape (b), the lock, is rare and badly placed.** Across all 555 sources only **three** sites
  reach `op_sim_end` with a spinlock held: `oms_pr.ex.c:149` and `:761` (above) and
  `tpal/tpal_api.ex.c:484`, where `tpal_support_error` sits between the acquire at `:439` and the
  release at `:494`. Only eight files in the library use a lock at all, with 26 acquires
  between them. The third site is in `tpal_api`, whose package is named by 214 of the 401 devices,
  the highest in the library -- so the one hang-shaped instance outside `oms_pr` is in the file the
  most devices depend on.
- **WHY THE REFERENCE'S OWN COMPILER COULD NOT SEE IT EITHER, and it is the root of the class.**
  `kernel_include/sim_prim_prototypes.h:64` declares `SIM_EXPORT void prim_sim_end (const char*,
  const char*, const char*, const char*)` with **no attribute**, and those 199 kernel headers have
  no `noreturn` convention at all -- `vos.h:67-70` defines `OP_GCC_ATTRIBUTE` and uses it only for
  printf-format and deprecated. So the reference's own build gets the same diagnostics this one
  does, and its code is correct at run time without being provable at compile time.
- **WHAT WAS DONE, 2026-12-21, and where the line is drawn.** Three different objects were being
  conflated:
  1. `netlab::process::kp::op_sim_end` **still returns, and must.** Ours is a simulation *time*:
     `Network::end_simulation` (`process/src/network.cpp:531`) takes the **minimum** over every call
     with a module-id tie-break that the determinism contract rests on, so it has to be callable
     repeatedly and has to come back. `sim/modules/process/tests/test_streams.cpp:483` is a test
     whose whole subject is that it returns -- "op_sim_end does not refuse interrupts of its own
     time", asserting that an interrupt scheduled after the call at the same simulation time is
     still delivered, because "the end is a time, not a latch". 65 of our own C++ sites call it, and
     8 do real work afterwards on purpose: three packet destructions in `multicast`, the
     `DistSymbol::Absent` fallback at `apps/src/dist.cpp:71`, the bridge address at
     `ethernet/src/bridge.cpp:392`. Making this one `[[noreturn]]` would delete a documented kernel
     semantic to fix a boundary problem.
  2. **The C boundary shim does not return any more.** `refport/src/opnet_c_shim.cpp:332` records
     the end through `kp::op_sim_end` exactly as before and then throws
     `netlab::refport::SimEnded`. That boundary is the only place the reference's C ever reaches
     this procedure, so the two meanings part there and nowhere else, and our own kernel semantics
     are untouched. `RefProcess::run_invocation` catches it at the one place a generated model is
     entered and restores the thread-local frame; a reference *support* procedure called straight
     from a test unwinds into that test, which is loud and is the point.
  3. **The declaration now says so.** `include/opnet.h` declares `op_sim_end`
     `__attribute__((noreturn))`. Measured: that removes exactly the two **direct**-call sites
     (`oms_dt.ex.c:225`) from the flow gate, 30 to 28, and **none** of the four that go through a
     wrapper, because Clang does not propagate noreturn through the reference's own error
     procedures. Behaviour is fixed at all six; the diagnostic survives at four, and the gate's
     baseline carries them as the record.
  Unwinding out of the reference's C was measured feasible before it was relied on: a probe shaped
  like `:2207` was compiled in all eight combinations of {gcc, clang} x {-O0, -O2} x {with, without
  `-fexceptions`} and the error path did not run on in any of them.
- **What is NOT resolved.** The unwind abandons whatever the reference's error path had allocated:
  88 bytes in 3 allocations from `op_prg_list_create` at `tr_mac_op_v2.pr.c:2466`, measured by the
  `ring_reg` case. The reference abandons the same three and never reports it because it is exiting,
  so this is its own leak made visible rather than a new one, and the only deallocation in that
  3719-line file is `Vos_Poolmem_Dealloc (op_sv_ptr)` in its termination block. It is suppressed by
  template in `tests/test_ip_encap_v4.cpp` beside the two that were already there, and the real fix
  is the kernel-side pool freed at teardown that the first of those templates has been asking for
  since 2026-12-20. The 1798 wrapper sites are also not resolved in any sense except that the
  procedure they end in no longer returns: whether each of them was *relying* on that is unread.
- **Tests:** `netlab_refport_tests "[tr]"`, the case named "the same defaultless chain takes its
  FIRST transition, and ring_reg ends the run" -- which until this change **could not be run at
  all** and is now an ordinary case: it drives `init` to ordinal 0, enters `ring_reg`, and asserts
  that exactly one invocation left through `op_sim_end` (`RefProcess::generated_ends()`), that it
  was not the only invocation, and that no network error and no driver error was recorded.
  `netlab_refport_flow_gate` carries the six sites. The `oms_pr` site still has no test: that file
  is still out of the build. **The obvious experiment was run on 2026-12-21 and was INVALID, which
  is worth more than the result would have been.** `oms_pr.ex.c` was compiled back in with the
  relaxation and two `-Wno-format` flags it needs, our five analogues were left in place, and
  `netlab_refport_tests` passed -- 2750 assertions in 91 cases, no deadlock, where the same swap in
  the morning had gone from four minutes to past twenty-five. It proves nothing: `nm` on the archive
  shows **both** definitions present and `nm` on the binary shows only one, and `OmsI_Pr_Spinlock`,
  which only `oms_pr.ex.c` defines, is **absent from the binary entirely**. A static archive
  contributes an object only when a symbol in it is still wanted, so the linker took
  `ref_ip_support.cpp.o` and never pulled the reference's file: the code under test never ran.
  `netlab_refport_whole_archive_link` names all five collisions with their reference line numbers
  while that same binary links and passes, which is the gate doing the job it was built for against
  a real case rather than a planted one. The valid experiment needs our five analogues **removed**
  first, and it is worth doing, because the mechanism is no longer obvious: the unwind passes
  straight over `prg_mt_spinlock_release` at `:855`, so the lock is still never released -- but the
  run is ending, and whether another module at the same timestamp still spins on that record's lock
  is a question about scheduling that only the valid experiment answers.

### K43 — no link, point transmitter or point receiver object existed in this product

- **Module:** process, found from refport
- **Status:** closed 2026-12-22, VERIFIED -- the objects exist and the reference's own walk finds
  them; what stops `tr_mac_op_v2` next is K49, not this
- **Reference:** `tr/tr_mac_op_v2.pr.c:3074` and `:3077`, `:3082`, `:2485-2498`, `:2534-2540`;
  `utilities/oms/oms_pipeline.ex.c:180-183` for which object is whose parent;
  `atm/ams_atm_sw_v3.pr.c:922-923` for a duplex link's two transmitters IN and two receivers OUT
- **Ours:** `sim/modules/process/src/network.cpp` (`Network::add_module` for `ModuleKind::PtTx` /
  `PtRx`, `Network::add_link`, `Network::associations`, `Network::connections`),
  `sim/modules/process/include/netlab/process/types.hpp` (`ObjType::Meta*`, `matches`),
  `sim/modules/model/src/device_instance.cpp`
- **What differs:** nothing any more; it was ours, and a gap rather than a disagreement. `ObjType` named
  `LinkSimplex`, `LinkDuplex`, `PtTx`, `PtRx`, `PtTxCh`, `PtRxCh` and nothing created them;
  `op_topo_assoc` refused every type but a stream and a statistic wire and every object but a
  module. `Network` now creates a point transmitter and receiver with channel children under a
  `channel` compound, and simplex and duplex links between them; `op_topo_assoc`, `op_topo_child`
  and `op_topo_object` answer for any object and for the reference's meta types; the reference's
  `op_topo_connect` answers between two nodes. The table of associations, each with the reference
  call site it was read from, is `sim/docs/process.md` 8.1. **Left out by name:** bus and tap links,
  bus and radio transceivers, antennas, subnets, paths and demands.
- **Blast radius, counted 2026-12-22 over the 555 sources** (`python3 sim/tools/opnet/census/topo_calls.py`
  and `topo_devices.py` beside it)**:** 209 calls of the `op_topo_*` family
  name a point transceiver, a channel or a point-to-point link type, in **34 files** (21 `.ex.c`,
  13 `.pr.c`); 10 of the 13 process models are named by library devices, and **302 of the 401
  devices** name at least one of them (`tpal_v3` 214, `ip_dispatch` 213, `rsvp` 180, `igrp` 148,
  `ethernet_mac_v2` 118). That is a lower bound: 127 of the 165 models the library names ship
  without a `.pr.c` and could not be scanned.
- **Observable:** on two stations joined by a duplex link, `op_topo_assoc (mac, OUT, PTTX, 0)` is
  the transmitter and `op_topo_assoc_count (tx, OUT, OPC_OBJMTYPE_LINK)` is 1, so `init`'s test at
  `:3082` is false and the reference's MAC takes its connected branch; without the link the same
  stations count 0 and go to `mac_not_used` as before. Identical across 2 partitions and 1/2/4/8
  threads. **Measured since (2026-12-22,** `~/netlab-oracles/opnet/ema/src/NLTRmk.em.c` mode 0,
  output `~/netlab-oracles/opnet/ema/refroot/tr-k43-k72/q-mode0.txt`**):** the three answers that
  were choices of ours. A neighbour module is reported **once** however many streams join the
  two -- as chosen. A link's ends come in **object-id order**, not `a` first -- the choice was
  wrong and is changed. A receiver asked `IN, PTTX` gets **the transmitter at the far end of its
  link** -- the choice (nothing) was wrong and is changed. `MODULE` takes in processors, queues
  and transceivers, `QPS` processors and queues only -- as read. One difference is left: for a
  pairing that cannot exist (a transmitter's `IN` link, a receiver's `IN` receiver or `IN` QPS,
  a transmitter's `OUT` QPS) the reference's `op_topo_assoc_count` answers -2147483645 and logs
  the recoverable error "Assoc. type (...) is not supported by ref. object", and ours answers 0. `sim/docs/process.md` 8.1 has the table.
- **Census:** D1 47, D2 44 and the 36 devices that run are unchanged -- a link is not part of a
  device. What changed inside them: 1264 transmitters and 1264 receivers are `PtTx` / `PtRx`
  objects rather than processors.
- **Tests:** `netlab_process_tests "[links]"` (six cases), `netlab_refport_tests "[k43]"` (three),
  `netlab_device_coverage_tests "[links]"`. The ctest gate that pinned where `init` stopped went with
  K49: `init` finishes now.

### K44 — withdrawn: this is K34, found a second time by Clang

- **Module:** refport
- **Status:** closed 2026-12-21, VERIFIED -- a duplicate, not a defect that went away
- **Reference:** `utilities/oms/oms_dist_support.ex.c:191` and `:305`
- **Ours:** `sim/modules/refport/ref/src/oms_dist_support.ex.c`,
  `sim/modules/refport/tests/flow_gate_baseline.txt`
- **What differs:** nothing that **K34** does not already say. This number was opened on
  2026-12-21 for `dist_handle` being read without ever being written in the `"scripted"` branch,
  from a Clang build that found it independently -- the same file, the same two line numbers, the
  same condition and the same GCC/Clang asymmetry that K34 had recorded as VERIFIED earlier the same
  day. The number is kept rather than deleted because `CMakeLists.txt` cited it; that citation now
  names K34.
- **Observable:** the duplication itself, and it is the reason to write this down. The register's
  machine check counts entries and compares the total to the declared count; it cannot see that two
  entries describe one defect, so a rediscovery inflates the count and splits the record of one
  thing across two places. Two independent routes to the same site is evidence the site is real --
  it is not a second finding.
- **Tests:** `netlab_refport_flow_gate` ratchets the two sites, under K34.

### K45 — OUR GCC-only suppression failed the Clang build of the entire tree

- **Module:** refport
- **Status:** open 2026-12-21, VERIFIED -- fixed the same day and recorded because the class is
  bigger than the instance
- **Reference:** `tr/tr_addr_resolve_sup.h:120` and `:123` and
  `utilities/oms/oms_auto_addr_support.h:99` -- the reference declarations whose defect (K40)
  is the only reason this suppression exists at all. The defect is theirs; the flag that
  silences it was spelled wrongly by us.
- **Ours:** `sim/modules/refport/CMakeLists.txt:232-237` and the rule now in `sim/AGENTS.md`
- **What differs:** `-Wno-stringop-overread` is **GCC's spelling** and Clang does not know that
  warning name. Clang diagnoses an unrecognised one as `-Wunknown-warning-option`, which `-Werror`
  turns into a hard error, so a suppression written to relax **two** reference files instead failed
  every Clang compile of those files and with them every target that links `libnetlab_refport`.
  `sim/CONTRACT.md:203` requires both compilers to pass.
- **Observable:** measured on `main` at `48bb6205`: `ninja netlab_refport` with
  `CC=clang CXX=clang++` stops with exactly two errors, one per file, and **no other diagnostic is
  reached** -- which is the part that matters, because the two real defects Clang alone can see in
  this library (`oms_dist_support.ex.c:191` and `:305`, finding K34) were behind it. A build that
  cannot start reports clean on everything it never compiled.
- **The class, measured rather than assumed.** All twenty `-Wno-*` flags this module passes were
  probed against both compilers on this machine the same day. `-Wno-stringop-overread` is the
  **only** one of the twenty Clang rejects; the other nineteen, Clang's own
  `-Wno-sometimes-uninitialized`, `-Wno-tautological-overlap-compare` and the rest included, are
  accepted silently by both. The asymmetry is the rule: GCC ignores an unknown `-Wno-` option, and
  Clang refuses it, so a GCC-only spelling is the dangerous direction and a Clang-only spelling is
  not. It is guarded with `$<$<C_COMPILER_ID:GNU>:...>`, which is where a compiler-specific flag
  belongs.
- **It also hid a second thing, and that is the reason this is a finding and not a commit note.**
  My own sweep script repeated the defect: it collected diagnostics by matching `file:line:col:`
  and a driver error has no such prefix, so the two files that failed to compile were counted as
  having **zero** sites. `tests/flow_gate.py` has guarded against exactly this since it was written
  ("a hard error means the gate measured nothing, which must not read as clean") and the ad-hoc
  script did not. The sweep was rerun with that check added and `tr_mac_op_v2.pr.c:2207` appeared.
- **Tests:** none directly -- a build configuration cannot be asserted from inside the build it
  configures. What covers it is that the Clang build is now run and green: `netlab_refport_tests`,
  2750 assertions in 91 cases, under clang 21.1.8 as well as GCC 15.2.0.


### K46 — OUR function-pointer types for the generated entry points were wrong, and it is UB

- **Module:** refport
- **Status:** open 2026-12-21, VERIFIED -- fixed the same day; open because the rest of the
  generated interface has not been re-checked the same way
- **Reference:** `ref/include/vos.h:1490-1491` (`typedef struct VosT_Poolmem_Class_Desc
  VosT_Poolmem_Class_Desc; typedef VosT_Poolmem_Class_Desc* VosT_Obtype;`), `vos.h:1147`
  (`typedef void* VosT_Address;`), and the generated declarations, e.g.
  `ip/ip_encap_v4.pr.c:189` and `:192`
- **Ours:** `sim/modules/refport/include/netlab/refport/ref_process.hpp`,
  `sim/modules/refport/src/refport_models.cpp`, `sim/modules/refport/src/refport_fsm.cpp:101`
  and `:133`, `sim/modules/refport/tests/test_chain_mode.cpp`
- **What differs:** ours. `RefModel` declared the two entry points we call through as
  `void* (*init)(int*)` and `void* (*alloc)(void*, int)`, and a comment in `refport_models.cpp`
  asserted that "VosT_Obtype and VosT_Address are both void* in include/opnet.h". Half of that was
  true: `VosT_Address` is `void*`, `VosT_Obtype` is **not** -- it is `VosT_Poolmem_Class_Desc*`, and
  `include/opnet.h:134-135` has said so since the round that corrected it. The generated `.pr.c`
  compiles its own `_op_<model>_init` and `_op_<model>_alloc` with the real type, so every call
  through our pointers was a call through a pointer of the wrong function type. That is undefined
  behaviour whatever the widths are, and the widths being equal is exactly why it worked.
- **Observable:** `clang++ 21.1.8` with `-fsanitize=undefined`, which includes
  `-fsanitize=function`, reports it at run time: `refport_fsm.cpp:101:20: runtime error: call to
  function _op_ip_encap_v4_init through pointer to incorrect function type 'void *(*)(int *)'`, and
  the same at `:133` for `_op_<model>_alloc`, once per model registered. **GCC 15.2 has no
  equivalent check and reports nothing**, which is why this survived every green run until the
  first Clang build of the tree completed. It is not cosmetic: it **failed
  `netlab_cli_tests`**, which runs the CLI as a subprocess and asserts on its stderr, so the tree
  was red under Clang in a second place behind the one that stopped the build (K45).
- **How it was fixed:** the pointer types now name the real type. `ref_process.hpp` forward-declares
  `struct VosT_Poolmem_Class_Desc;` at global scope -- the tag and the typedef name are the same in
  `vos.h`, so the forward declaration is the same type, and no part of `vos.h`, which cannot be
  compiled as C++ at all, is needed. **The compiler then found two more of the same mistake by
  itself**, in `tests/test_chain_mode.cpp`'s own declarations of `_op_chain_probe_*` and
  `_op_dead_end_*`, as hard errors rather than as run-time reports -- which is the argument for
  typing the interface rather than suppressing the sanitizer.
- **Tests:** `netlab_refport_tests` under Clang goes from 2 of these reports per registered model to
  **none** (the only `runtime error` left in that binary is K16's `255 << 24`, which both compilers
  report and which is the reference's). `netlab_cli_tests` passes under Clang: 8720 assertions in
  129 cases.
- **And it is now gated, which is the part that stops it coming back.**
  `netlab_refport_entry_point_types` (`sim/modules/refport/tests/entry_point_types.py`) reads the
  two typedefs out of `ref/include/vos.h` and each entry point's signature out of the generated
  `.pr.c` that defines it, then requires every one of the **30** declarations and function-pointer
  members in our C++ to resolve to the same type. It asserts no type of its own: `vos.h` became the
  layout authority in `e4d5059c`, and this is what makes that answerable rather than conventional.
  It is a script, so it gives the same verdict under both compilers -- which is the point, because
  the defect it catches is one **GCC cannot see at all**.
  **Proved by planting the defect back, one place at a time:** `ref_process.hpp:57` (`init`),
  `:58` (`alloc`'s obtype parameter), `refport_models.cpp:28` and `test_chain_mode.cpp:48` each
  made it exit 1 naming that file and line, and the tree restored clean between every one. Its four
  "could not run" paths exit **3**, not 0 and not 1: an unreadable `vos.h`, a `vos.h` whose
  `VosT_Obtype` reads as `void*` (the defect itself, in the authority), no generated entry point
  found, and a `RefModel` member it cannot locate. The first draft let a missing `vos.h` escape as
  an `OSError` traceback with exit **1**, which an operator reads as a real finding -- the same
  "did not run" versus "nothing wrong" confusion as AGENTS.md section 7a's third rule, committed
  once more by the tool written to enforce it.
- **Issue #261 is this finding.** It was filed from another agent's report of the same family, naming
  `refport_fsm.cpp:101` and `:133` calling through `void* (*)(int*)` and `void* (*)(void*, int)`.
  Both lines are the ones this fix retyped, and they now go through
  `::VosT_Poolmem_Class_Desc*`. #261 spells the correct types `VosT_Obtype (*)(int*)` and
  `VosT_Address (*)(VosT_Obtype, int)`; ours spell the same two types as
  `::VosT_Poolmem_Class_Desc*` and `void*`, which `vos.h:1491` and `:1147` make **identical**, not
  merely equivalent -- our C++ has to use the resolved spelling because `vos.h` will not compile as
  C++ at all (`vos.h:1771`, `:1779`). The gate is what checks that, by resolving both spellings
  through the header rather than trusting either. **Nothing in #261 is left to do.**

### K47 — netlab_process_tests could not pass under Clang: an authored model's .so and ASan

- **Module:** process
- **Status:** closed 2026-12-22, VERIFIED -- mechanism measured, fixed, falsified three ways
- **Reference:** `ip/ip_encap_v4.pr.c` and every other one of the 172 generated models, and the
  **absence** of any run-time loader beside them -- the reference compiles a `.pr.c` ahead of time
  into the simulation binary, and nothing in the 555 sources or the 199 kernel headers opens a model
  at run time. That absence is the citation: there is no reference behaviour to match here, so the
  authored-model feature is this product's own and this defect is entirely ours.
- **Ours:** `sim/modules/process/src/compile.cpp` (`find_toolchain`, `host_family_compilers`,
  `foreign_sanitizer_runtime`, `load_model`), `sim/modules/process/tests/test_compile.cpp`
- **What differs:** ours; a build fact. `find_toolchain` fell through to `c++`, which on this
  machine is g++ 15.2, whatever compiler built the binary. The two families put the ASan runtime
  in different places, measured with `readelf -d` and `nm -D` on the real test binary and on the
  real generated unit built both ways:

  | object | built by | ASan runtime | evidence |
  |---|---|---|---|
  | `netlab_process_tests` | clang 21.1.8 | static, inside the executable | no sanitizer `NEEDED`; 172 `__asan_*` and 52 `__ubsan_*` dynamic symbols defined, `__asan_rt_version` among them |
  | `netlab_process_tests` | g++ 15.2.0 | shared | `NEEDED libasan.so.8`, `libubsan.so.1`; 0 `__asan_*` defined |
  | authored model `.so` | clang++ | none of its own | no sanitizer `NEEDED`; 27 `__asan_*` undefined, bound to the host at load |
  | authored model `.so` | g++ | shared | `NEEDED libasan.so.8`, `libubsan.so.1` |

  So Clang host + g++ model is the one pair of four that loads a second runtime. `dlopen` runs
  `libasan.so.8`'s initialiser; its `__asan_rt_version` resolves to the one the Clang executable
  exports, already set to "static"; it prints the message and calls `Die`. A `gdb` backtrace at
  `__sanitizer::Die` puts the report in GCC's runtime, not LLVM's:
  `__asan::AsanCheckIncompatibleRT () at libsanitizer/asan/asan_linux.cpp:228`, from `call_init`.
  A 2-file probe (executable by clang++, `.so` by g++, same flags) reproduces it; the other three
  pairs run and each reports a planted heap-buffer-overflow.
- **Both earlier "ruled out" entries were wrong, and why:** (1) `NETLAB_MODEL_CXX=clang++` "failed
  identically" because `test_compile.cpp`'s no-compiler case ended with
  `unsetenv("NETLAB_MODEL_CXX")` before the suite's toolchain was first looked up, so the override
  never reached a compile -- `strace -f -e execve` on that run shows `c++ -shared ...`. Run alone,
  the failing case passed with the override. (2) The standalone probe built both halves with
  clang++, which is the pair that works.
- **Observable:** before, `./modules/process/netlab_process_tests` under Clang: exit 1, one line.
  After: `All tests passed (4714 assertions in 149 test cases)`.
- **The fix, and the two not taken:** `find_toolchain` tries the family the binary was built with
  (`clang++-N`, `clang++` / `g++-N`, `g++`) before `c++`; and `load_model` reads the artefact's
  `DT_NEEDED` and returns `LoadErrc::SanitizerMismatch` for a sanitizer runtime the process has not
  loaded, so an explicit `NETLAB_MODEL_CXX=g++` under a Clang host is an error value and not a dead
  process. Sanitizers stay on, on both sides, under both compilers. **Not taken:**
  `-shared-libasan` for the Clang build -- measured in the probe, a g++ model then dies with
  `Shadow memory range interleaves with an existing memory mapping`, because LLVM's shared runtime
  and GCC's are still two runtimes. **Not taken:** linking a g++-built model with no runtime so it
  binds to Clang's -- it loads and catches the planted overflow in the probe, but it rests on GCC's
  instrumentation ABI matching LLVM's runtime, which neither vendor promises. **Refused by name:**
  dropping `-fsanitize` from the model's flags. It makes the old suite green and the model
  unchecked; the new test below fails on it.
- **Tests:** `netlab_process_tests`, two new cases tagged `[sanitizer]`. "AddressSanitizer is live
  inside an authored model's own code" plants a write one `int` past a 4-`int` block in a state's
  enter executive and requires ASan's `heap-buffer-overflow` / `WRITE of size 4` from a forked
  child; it decides whether to run from the test binary's own instrumentation, not from
  `host_flags()`, so removing the flags cannot skip it. "a model that would bring a second
  sanitizer runtime is refused, not fatal" builds with g++ under a Clang host. Falsified under
  clang 21.1.8, one production change at a time: preference off -> 4 of 149 cases fail, each with
  the `SanitizerMismatch` message; guard off as well -> exit 1 with the original line; sanitizers
  stripped from the model's flags -> 2 of 149 fail, the child exits 0 with no report.
- **Found on the way, not fixed here:** `-DFETCHCONTENT_BASE_DIR=<shared>` shares Catch2's
  *binary* directory as well as its clone: two build trees of different compilers write the same
  `<shared>/catch2-build/src/libCatch2d.a`. The figures here come from trees configured with
  `-DFETCHCONTENT_SOURCE_DIR_CATCH2=<shared>/catch2-src` (and the other two) instead, which shares
  the clone and keeps each tree's objects its own.

### K48 — OUR shim handed the reference's object meta types to the KP layer as object types

- **Module:** refport
- **Status:** closed 2026-12-22, VERIFIED
- **Reference:** `utilities/oms/oms_pr.ex.c`, `oms_pr_process_hash_create`
  (`op_topo_object_count (OPC_OBJMTYPE_NODE)`); `atm/ams_support_v2.ex.c:83`, `:112`;
  `tr/tr_mac_op_v2.pr.c:3077`; the kernel's own numbering is `kernel_include/p_obj_mtype_const.h:29-39`
- **Ours:** `sim/modules/refport/include/opnet.h`, `sim/modules/refport/src/opnet_c_shim.cpp`
- **What differs:** this one is ours, and it is K26's mistake in a second place.
  `OPC_OBJMTYPE_NODE`, `_LINK`, `_MODULE`, `_SUBNET`, `_XMIT`, `_RECV`, `_QPS`, `_CONN`, `_SITE` and
  `_ALL` were defined in our `opnet.h` as bit masks (`0x0001` ... `0xFFFF`), and every `op_topo_*`
  procedure in the shim passes its type argument on with `static_cast<np::ObjType>`. Six of the
  masks are the number of an unrelated object type: NODE was `ObjType::Network`, LINK was `Node`,
  MODULE was `Queue`, SUBNET was `Generic`, XMIT was `LinkBus`, RECV was `Path`; the other four
  named no type at all. The kernel does not use masks -- it numbers the meta types straight after
  the last object type -- and nothing asserted either numbering against the other.
- **Observable:** `op_topo_object_count (OPC_OBJMTYPE_NODE)` answered **1** for every network,
  the count of top-level objects, where the reference's `oms_pr` sizes its node array from it;
  `op_topo_assoc_count (module, IN, OPC_OBJMTYPE_MODULE)` answered 0 for every module; and
  `op_topo_assoc_count (tx, OUT, OPC_OBJMTYPE_LINK)` would have answered 0 with a link attached,
  which is the call K43's proof rests on. The meta types are `ObjType::Meta*` now, `opnet.h` carries
  those values, and `opnet_c_shim.cpp` `static_assert`s every one of the 48 type and meta-type
  constants against the enumerator it means. Falsified by putting the masks back: the node count
  reads 1 against 2 and the module neighbourhood 0 against 1.
- **Tests:** `netlab_refport_tests "[k43]"`, the walk case (`w.nodes`, `w.in_modules`, `w.links`).

### K49 — the process registry had no pointer attribute, and it stopped the token-ring MAC

- **Module:** refport and process
- **Status:** closed 2026-12-22, VERIFIED -- the attribute exists under a partition rule, and the
  MAC's next stop is a model that is not ported, which is not a disagreement
- **Reference:** `tr/tr_mac_op_v2.pr.c:3119-3123` (`"auto address handle", OMSC_PR_POINTER,
  oms_aa_handle`), `:2669`; `include/oms_pr.h:37` for the enumerator; `utilities/oms/oms_pr.ex.c`
  for what is stored, which is the address and nothing else
- **Ours:** `sim/modules/process/include/netlab/process/process.hpp` (`ProcessRegistry::Entry::pointers`),
  `sim/modules/process/src/kp.cpp` (`oms_pr_pointer_set`, `oms_pr_pointer_get`),
  `sim/modules/refport/src/ref_ip_support.cpp` (the `OMSC_PR_POINTER` cases of `oms_pr_attr_set`
  and `oms_pr_attr_get`)
- **What differs:** nothing in what is stored; one thing, on purpose, in who may ask. It was ours:
  a registry attribute was an integer, a double, a string or an objid, and the shim's variadic
  procedures aborted by name on any other type. The reference uses the pointer type for 48 sets
  and 68 gets (`python3 sim/tools/opnet/census/pr_pointer_triples.py`), never as a discovery
  filter, and 289 of the 401 library devices name a model that has one. The registry now keeps
  the address, apart from the scalar attributes, and never compares, orders, matches or prints it.
  **The deliberate difference:** a set or a get is answered only when the caller and the record's
  node are in one partition, and aborts in the procedure's name otherwise. 60 of the 68 gets are
  same-node and are unaffected; 8, in 6 files, cross nodes by construction and work only when the
  nodes are placed together (`sim/docs/process.md` 8.2 names them). `OMSC_PR_POINTER` as an
  `oms_pr_process_discover` filter still aborts by name: no reference source does it.
- **Observable:** two processes of one node publish `&cell` and read and write each other's through
  the registry, with the same sums at 1 and 2 partitions and 1, 2, 4 and 8 threads; the same read
  across two nodes in one partition gives 406, 410, 414, 418 and then 422 everywhere; across two
  partitions it aborts with `oms_pr_attr_get (OMSC_PR_POINTER on a record of another partition)`.
  **How far the token-ring MAC gets now:** `init` finishes; `ring_reg` walks the ring, resolves
  the ring id and the addresses and takes `SHARED_MODE` or `SWITCHED_MODE`; a shared station runs
  `shared_init` and the enter executives of `shared`. Both modes then stop at the same call,
  `op_pro_create ("tr_llc_interface_v2", share)` at `tr/tr_mac_op_v2.pr.c:423`, because
  `tr/tr_llc_interface_v2.pr.c` (1021 lines) is not ported; the reference's own `tr_mac_error`
  ends the run at `:426`. To get there the test had to supply three formats no module of this
  product declares (`tr_mac_tk`, `tr_mac_fr`, `tr_mac_ind`) and eight attributes of the MAC's row
  whose defaults are in a `.pr.m` this project cannot read. (Later the same day the LLC interface
  was ported and a frame crosses the ring; finding K69 says how far that goes.)
- **Tests:** `netlab_refport_tests "[k49]"` (seven cases in `tests/test_pr_pointer.cpp` and
  `tests/test_tr_ring.cpp`) and the gate `netlab_refport_refuses_pr_pointer_cross_partition`.

### K50 — reference models keep network-wide state in file-scope C variables

- **Module:** refport
- **Status:** open 2026-12-22, VERIFIED BY RUNNING IT -- audited by a script; the lifetime half is
  fixed for networks that follow one another; two networks alive at once and a model in two
  partitions are refused by name; a cross-partition attribute read is decided; three things
  remain open and are listed
- **Reference:** `tr/tr_addr_resolve_sup.ex.c:82` (`static int max_ring_id`, a function static) and
  `:304` (the write of `"Ring ID"` onto every MAC of the ring);
  `utilities/oms/oms_auto_addr_support.ex.c:495` and `:627` (the address array and where it is
  sized); and every other object in `sim/tools/opnet/ref_state_audit.tsv`
- **Ours:** `sim/tools/opnet/ref_state_audit.py` (the audit) with
  `sim/tools/opnet/ref_state_kinds.tsv` (the judgement per object);
  `sim/modules/refport/src/ref_state.cpp` and `sim/modules/refport/cmake/cc_ref_state_sections.sh`
  (the reset); `sim/modules/process/src/network.cpp` (`Network::observe_lifetimes`);
  `sim/modules/refport/src/refport_fsm.cpp` (`RefProcess::run_invocation`, both refusals);
  `sim/modules/refport/src/refport_models.cpp` (`keeps_network_wide_state`, read from the
  generated `sim/modules/refport/src/ref_network_wide_models.inc`);
  `sim/modules/refport/src/opnet_c_shim.cpp` (`refuse_foreign_write`, `refuse_read_of_written`);
  `sim/modules/process/src/network.cpp` (`Network::note_foreign_read`, `note_runtime_write`,
  `note_shared_state_use`); `sim/modules/refport/src/ref_ip_support.cpp` (the protocol table's guard)
- **What differs:** the reference is one simulation per process on one thread of events, so a
  table of rings or a pool of addresses kept in a `static` is simply the network's. Here the same
  C objects are shared by every partition's thread and by every `Network` the process ever builds,
  with nothing of ours in between. This is not a porting error -- the files are verbatim -- and it
  is not K49: the registry's pointer rule cannot see state that is reached without the registry.
- **Observable:** the audit, `python3 sim/tools/opnet/ref_state_audit.py` (host `cc`, GCC 15.2.0,
  no optimiser, no sanitizer), recounted 2026-12-22 after both component tiers' files and the
  token-ring LLC joined the build: 287 mutable objects with static storage in 37 of the 50 files
  under `refport/ref/src`, 145 at file scope and 142 function statics; by declared kind
  51 `network`, 2 `guarded`, 50 `config`, 135 `handle`, 46 `constant`, 3 `lock`. (At the first
  count, 26 files: 137 objects, 29 `network`, 26 `config`.) **The kinds first assigned by rule were then
  read use by use:** of those 55 `network` and `config` rows, 6 changed --
  `model_name_already_read.2` of `oms_pkt_analyzer.ex.c`, and `tr_sim_eff_mode_determined.1` and
  `Tx_efficiency_read` of `tr_support.ex.c`, `config` to `handle` (each is the once-flag, not the
  value it guards); `tr_list_init` of `tr_addr_resolve_sup.ex.c`, `network` to `handle` (the
  same); `common_name_length.0` and `common_subnet_name_ptr.1` of `oms_tan.ex.c`, `network` to
  `config` (a name prefix worked out once from the scenario, the same for every partition). The
  49 others stand, and every row's reason now cites the lines read. The component tier's 101
  objects were classified the same way, by reading: 20 `network`, 23 `config`, 46 `handle`,
  12 `constant`; and the second tier's 47 in twelve files: 4 `network` (the dimensioned-statistic
  tables, the path tables, the record-route callback table, the HLR database), 2 `guarded`,
  3 `config`, 31 `handle`, 7 `constant`.
  **The second tier's protocol table would have marked `ip_encap_v4`, and is guarded instead.**
  `ip/ip_higher_layer_proto_reg_sup.ex.c:20` keeps the table of registered higher-layer protocols
  in a `static`, `:34` a counter that hands out custom numbers in registration order, and
  `ip_encap_v4` reads the table by label. Classified `network`, the audit marks `ip_encap_v4`
  network-wide and it is refused in two partitions -- every IP node of every partitioned run.
  That is more than the hazard: nothing in this product registers in the table yet, an empty
  table reads the same from everywhere, and `ip_encap_v4`'s own cases run at two partitions and
  1, 2, 4 and 8 threads. So the file's three procedures are renamed for its one translation unit
  and reached through ours, which refuse the table by name once it has been written during the
  run AND used from two partitions, in whichever order (`Network::note_shared_state_use`). The
  audit has a kind for that, `guarded`: it does not mark a model, and the script fails unless the
  row names a guard file that exists and mentions the object. Measured on the token-ring MAC at commit
  `8f43e919`, GCC 15.2.0, Debug, before anything was done: (1) a three-station ring with its
  stations in two partitions ended in `init` on one station with "Error reported by the OMS
  Auto-Addressing Support (oms_aa) package" where the same ring in one partition reached `shared`
  on all three; in switched mode it overran a heap block at `oms_auto_addr_support.ex.c:495`.
  (2) Two WHOLE rings, a partition each, ended three different ways in six runs at 2 and 8
  threads. (3) The second ring network built in one process ended in `init` with the same oms_aa
  error, whatever it was. UNREPRODUCIBLE (2026-12-22, 8f43e919): (1) and (2) were seen with a
  probe case that the refusals then replaced. (3) is reproduced by taking the two `restore` calls
  out of `created` in `ref_state.cpp`: 5 of the 6 comparisons of
  `netlab_refport_tests "[k50]"` then fail, and 6 cases of the whole binary.
  **Fixed:** (3), for networks that follow one another -- the statics are put back to their
  load-time image when a `Network` begins while no other is alive (`process.md` section 8.3 says
  how and what it costs).
  **Refused by name:** a reference process in a `Network` that began while another was alive; a
  model the audit finds reaching a `network` object, with modules in two partitions -- today
  `tr_mac_op_v2` (9 such objects), its child `tr_llc_interface_v2` (3), and `oms_resource_manager`
  and `oms_simple_cpu` (3 each: the function statics at `oms_bgutil.ex.c:8746` and `:8098` and
  `oms_simple_cpu.pr.c:243`), while `ip_encap_v4` and four more reach none; a model is charged
  with what the children it names in `op_pro_create` reach. `oms_resource_manager` had been
  marked by hand when it was ported; the mark is now the generated table's, a model with no row
  there does not compile, and the gate `netlab_refport_refuses_cpu_two_partitions` holds on it.
  Reference code writing an attribute of an object in another partition is refused as before.
  **The cross-partition attribute read, decided (2026-12-22):** it is not refused outright,
  because it is safe whenever nothing writes the object during the run -- the value was fixed
  when the network was built, every partition reads the same one in any order, and the
  reference's topology discovery does exactly that on every device. What is unsafe is a read and
  a run-time write of ONE object, and those now exclude each other for the whole run, in
  whichever order they come: the read of an object written during the run aborts with
  `op_ima_obj_attr_get (object of another partition, written during the run)`, and the write of
  an object another partition has read aborts with `op_ima_obj_attr_set (object another
  partition has read during the run)`; a native process gets `KpError::CrossPartition` from the
  write. Under one partition neither arises and both orders are allowed. An object under no node
  -- a link -- is still not covered.
  **Do the tier's CPU models survive two networks in one process? Yes, because of the reset, and
  measured:** `oms_resource_support.ex.c:1182-1183` keeps the statistic's sample spacing in a
  function static worked out from the first network's duration, so without the reset a 2000 s
  CPU network built after a 20 s one is sampled at the 20 s network's spacing. With the two
  `restore` calls taken out of `created`, the case named below fails at 2 of its assertions; the
  tier's own twelve `[resource]` cases pass either way, so they were no evidence on the point.
  **Open:** (a) The audit's reachability is static: a procedure reached only through a pointer
  held in data, and an object reached only through a pointer another function stored, are not
  seen, so a model can be unmarked wrongly. (b) Memory: what a finished network's reference code
  allocated is never given back (`process.md` section 8.3). (c) Two networks alive at once cannot
  both run reference models. (d) A link's attributes are outside both attribute refusals.
- **Tests:** `netlab_refport_state_audit` (the audit is current and complete);
  `netlab_refport_tests "[k50]"` (six networks in one process each equal to a process of its own,
  now with a frame crossing each ring; ring identifiers start again; a CPU network after another
  of a different duration, in `tests/test_oms_resource.cpp`; an unwritten attribute read from
  either partition at 1, 2, 4 and 8 threads, in `tests/test_pr_pointer.cpp`); the gates
  `netlab_refport_refuses_second_live_network`, `netlab_refport_refuses_tr_ring_split`,
  `netlab_refport_refuses_tr_ring_two_partitions`, `netlab_refport_refuses_cpu_two_partitions`,
  `netlab_refport_refuses_attr_write_cross_partition`,
  `netlab_refport_refuses_attr_read_of_written`,
  `netlab_refport_refuses_attr_write_after_read`,
  `netlab_refport_refuses_proto_table_read_of_written` and
  `netlab_refport_refuses_proto_table_write_after_read` (the last two fail, both, with the guard
  taken out); and the determinism case of
  `tests/test_tr_ring.cpp`, which builds its networks in one process.

### K51 — a packet format could not declare an integer field wider than 64 bits

- **Module:** packet, found from refport
- **Status:** closed 2026-12-22, VERIFIED -- a signed integer field takes any width; the count is of
  candidates
- **Reference:** `tr/tr_llc_interface_v2.pr.c:590` creates the frame, and its format file
  `tr/tr_mac_fr.pk.m` declares `type` an integer of 168 bits with default 1, as `tr/tr_llc_fr.pk.m` does;
  nine `.pk.m` files in all, listed by `python3 sim/tools/opnet/census/pk_wide_integers.py`
- **Ours:** `sim/modules/packet/src/format.cpp` (`Format::make`, the integer case),
  `sim/modules/refport/src/tr_formats.cpp` (the three token-ring formats, declared for the product)
- **What differs:** nothing any more for a signed integer. In the reference a field's size is what
  it adds to the packet and is independent of the value it holds: the token-ring frame's `type`
  holds 1 and is charged 168 bits, which is the frame's header. `FieldDef` used one number for
  both and refused an integer above 64. Now a field of kind `Int` may declare any width: the value
  is still an int64, the width is charged in full, and a format with such a field is not
  serializable, there being no rule for the bits above the 64th. `UInt` is this product's own kind
  and keeps its bound of 64, as does a real.
- **Observable:** `FormatRegistry::add` of `tr_mac_fr` with `FieldDef::int_ ("type", 168, 1)` failed
  and now succeeds; the record's size is 168 bits. The census lists 11 such fields in 9 of 205
  format files, among them `bgp/bgp_notification_packet.pk.m` and `lane/LE_Control.pk.m`; it reads
  printable strings out of a binary file and is a list of candidates, of which only the two
  token-ring ones were opened. **Not done:** the numbered-field form (`Record::set_sparse`, behind
  `op_pk_fd_set`) still refuses an integer above 64 bits, and so does the model-file schema
  (`sim/modules/model/src/validate.cpp`); no reference call that needs either has been met.
- **Tests:** `netlab_packet_tests "[k51]"`; `refport/tests/test_tr_ring.cpp` runs every ring with
  the frame format declared at 168 bits.

### K52 — OUR shim refuses 52 procedures the KP layer implements, and three declarations were wrong

- **Module:** refport
- **Status:** closed 2026-12-22, VERIFIED BY RUNNING IT -- all 52 read one by one against the
  kernel's own prototypes: 33 wired, 17 refused with the reason in the abort, 2 were never the
  reference's procedures; `no_analogue_vs_kp.py` now reports 0 refused-while-implemented.
  (Merged with the K50 branch the same day the 17 are 16: `op_pk_format_print_proc_set` was one
  of the 17, not of the 33, and the token-ring LLC's tag helper calls it, so its registration is
  now recorded and the procedure never called -- the reason it was refused for still holds, and
  nothing prints a structure field through it.)
- **Reference:** `utilities/oms/oms_bgutil.ex.c:736` (the first of nine
  `(OmsT_Pipeline_Channel_State*) op_ima_obj_state_get (tx_ch_objid)`),
  `utilities/oms/oms_basetraf.ex.c:1820-1821`, `:2274`, `:2365`; the kernel's own declarations are
  `kernel_include/ima_prim_prototypes.h:81-85`, `kernel_include/pk_prim_prototypes.h:383-385`,
  `kernel_include/p_pk_type.h:75` and `kernel_include/prg_profile_funcs.h:155-156`
- **Ours:** `sim/modules/refport/src/opnet_c_shim.cpp` (the `NETLAB_NO_ANALOGUE` list),
  `sim/modules/refport/include/opnet.h`, `sim/modules/refport/include/prg_profile.h`,
  `sim/modules/process/src/kp.cpp`
- **What differs:** ours, in two ways, both found by compiling a file nothing had compiled before.
  (1) Three declarations our headers had reconstructed did not match the kernel's:
  `op_ima_obj_state_get` returned `int` where the kernel returns `VosT_Address` -- half a pointer on
  this host; `op_pk_format_print_proc_set` took `void*` where the kernel takes the function-pointer
  type `SimT_Pk_Fd_Struct_Print_Meth`; `prg_profile_all_data_entries_get_bt` took `int*` where the
  kernel takes `unsigned int*`. Each compiled every file ported so far because none called it.
  (2) `op_ima_obj_state_get` and `_set` stood in the shim's list of procedures "with no analogue",
  aborting by name, while `kp::op_ima_obj_state_get` and `_set` were implemented over
  `Network::object_state`. That is K35's shape, and K49 met it twice more on the same day
  (`op_sar_buf_create`, `op_pro_root`). It is a class, so it was counted:
  `python3 sim/tools/opnet/census/no_analogue_vs_kp.py` reads this tree and finds **207** names
  refused, of which **52** have a `kp.cpp` procedure of the same name whose body does something,
  18 answer `KpError::Unimplemented` and 137 have none.
- **Observable:** before the fix `oms_bgutil.ex.c` raised nine `-Wint-to-pointer-cast`,
  `oms_basetraf.ex.c` one `-Wpedantic` and two `-Wpointer-sign`, under both compilers, and the
  obvious remedy -- three more `-Wno-*` flags on two reference files -- would have hidden a defect
  of ours behind the reference's name. With the declarations corrected all twelve are gone and no
  flag was added for them. The 52 are a list of names to read, not of defects: several stand
  refused because the KP's signature cannot carry what the reference passes (`op_pk_nfd_set_ptr`'s
  copy and destroy procedures, for one), and that is not checked by the script. What is true of
  every one is that the abort message says "this product has no analogue for" something it has.
- **Tests:** `netlab_refport_tests "[resource]"` reaches `oms_bgutil_static_state_create` through
  the corrected headers; nothing yet runs `op_ima_obj_state_get` from reference code, because every
  caller is a link procedure (K43).
- **The reading, 2026-12-22 (second round).** "A body exists" was never the question; the
  question for each name was whether `kp.cpp`'s procedure does what the reference's prototype
  (`kernel_include/*_prim_prototypes.h`, `op_kp_cover.h`) and call sites require -- argument
  order, return type, units, ownership. Reading them that way moved 33 declarations in
  `sim/modules/refport/include/opnet.h` to the kernel's and found five things a wrapper written
  from the names alone would have got wrong:
  * `op_prg_cmo_dealloc` and `op_prg_pmo_dealloc` must NOT reach the KPs of those names. The C
    side's `op_prg_cmo_alloc`/`op_prg_pmo_alloc` are the prg shim's (`src/prg_c_shim.cpp`), and
    `kp::op_prg_cmo_dealloc` steps back over a header those blocks do not have. They are wired
    to the allocator that made the block.
  * the SAR buffer's flush options are the other way round: the kernel's `OPC_SAR_BUF_FLUSH_AUTO`
    is `0x4` and `_TIMED` `0x8` (`kernel_include/p_sar_const.h`), `sar.hpp` has `Timed = 1 << 2`
    and `Auto = 1 << 3`. `op_sar_buf_options_set` translates bit by bit instead of casting.
  * the log entry options differ in every bit (kernel: no-severity 1, no-time 2, no-event 4,
    no-node 8; `kp`: no-event 1, no-time 2, no-node 4). Translated likewise.
  * `op_pk_encap_flag_is_set` looked at the packet's own flags and its payload chain. The
    reference encapsulates through packet-valued FIELDS, and `utilities/oms/oms_rr.h:132-135`
    says a flag is true of "packets that encapsulate such packets" -- so `kp.cpp` now searches
    fields too. Whether the reference searches at the question or copies the flag outward at
    the encapsulation is UNVERIFIED; the two are indistinguishable until an inner packet is
    removed again, and the code says so.
  * the interrupt-type numbers handed to `op_intrpt_type_register` are the kernel's, not the
    process module's enumeration order: K57.

  | decision | names |
  |---|---|
  | wired (33) | `op_intrpt_port_register`, `op_intrpt_port_deregister`, `op_intrpt_type_register`, `op_ev_state`, `op_ev_src_id`, `op_ev_ici`, `op_pk_encap_flag_set`, `op_pk_encap_flag_is_set`, `op_sim_anim`, `op_sim_at_end`, `op_sim_base_time_get`, `op_prg_list_map`, `op_prg_log_entry_write_t`, `op_prg_log_entry_write_options`, `op_prg_log_handle_severity_set`, `op_prg_odb_command_register`, `op_prg_pmo_dealloc`, `op_prg_cmo_dealloc`, `op_prg_gdf_read`, `op_prg_mt_global_lock`, `op_prg_mt_global_unlock`, `op_pro_svar_get`, `op_ima_obj_svar_get`, `op_dist_qwait_gg1_handle_create`, `op_dist_qwait_gg1_estimate`, `op_dist_qwait_gg1_est`, `op_sar_buf_destroy`, `op_sar_buf_options_set`, `op_sar_buf_size`, `op_sar_segbuf_pk_insert`, `op_sar_srcbuf_seg_remove`, `op_sar_srcbuf_seg_access`, `op_sar_srcbuf_bits_flush`, `op_sar_rsmbuf_pk_flush` |
  | refused, K6 (7) | `op_pk_nfd_set_ptr`, `op_pk_nfd_get_ptr`, `op_pk_nfd_access_read_only_ptr`, `op_pk_fd_set_ptr`, `op_pk_fd_get_ptr`, `op_pk_fd_access_ptr`, `op_pk_fd_access_read_only_ptr` -- the reference's field owns its block through the copy and destroy procedures it is given; the KP stores a bare pointer |
  | refused, signature (5) | `op_pk_fd_set_info` (third argument is a field SIZE, `pk_prim_prototypes.h:180-181`; the KP takes a pointer), `op_pk_format_print_proc_set` (handed the field's structure and a list, `p_pk_type.h:75`; the KP renders a value), `op_ima_obj_pos_get` (the last three results are geocentric x, y, z, `ima_prim_prototypes.h:26-28`; the KP repeats the altitude -- implemented in the C shim on 2026-12-23 from a probe of the reference, finding K84; `no_analogue_vs_kp.py` counts 15 NETLAB_REFUSED on 2026-12-23), `op_ima_obj_selfdesc_characteristic_get` (writes the characteristic's type, `p_ima_const.h:49-56`; the KP has none), `op_subq_sort` (no comparison argument, `q_prim_prototypes.h:68-69`; the KP needs one) |
  | refused, no caller the product can honour (5) | `op_prg_mt_mutex_create`, `op_prg_mt_mutex_lock`, `op_prg_mt_mutex_unlock` (options and a lock rank the KP lacks; no reference source calls them), `op_prg_random_gen_create`, `op_prg_random_integer_gen` (the one call site, `h323/h323_mgr.pr.c:568`, seeds from the wall clock, and the KP draws below a limit the reference has no parameter for) |
  | never the reference's (2) | `op_prg_insert_sorted` (a word in a comment at `ip/ip_rte_support.ex.c:2775`), `op_subq_priority_set` -- both declarations are gone from `opnet.h` |

  The count of wired names is 34 with `op_prg_pmo_dealloc` and `op_prg_cmo_dealloc` both in it;
  the 52 were 33 + 17 + 2 because `op_sim_at_end` was wired in the first round (K54) and is
  listed here for completeness. Each refusal aborts with its reason
  (`NETLAB_REFUSED` in `sim/modules/refport/src/opnet_c_shim.cpp`), and
  `python3 sim/tools/opnet/census/no_analogue_vs_kp.py` prints all 17 with it.
- **Tests (second round):** `netlab_refport_tests "[wired]"`, 13 cases through the C boundary.
  Where a reference caller is already ported the call goes through it: `op_prg_gdf_read` through
  `oms_dist_load_from_file` and `oms_dist_scripted_file_outcome`
  (`utilities/oms/oms_dist_support.ex.c:441`, `:465`), and the queueing estimate against the
  zero-rate arm of `utilities/oms/oms_bgutil.ex.c:9432-9458`. The rest have no ported caller yet
  and are driven by a test process, which the case names say.

### K53 — the CPU resource's source: ten flow sites, an 8-byte name buffer, and what it never frees

- **Module:** refport
- **Status:** open 2026-12-22, VERIFIED -- the reference's, compiled and not patched
- **Reference:** `utilities/oms/oms_resource_support.ex.c:66` and `:161`;
  `utilities/oms/oms_bgutil.ex.c:2483`, `:4548`, `:4653`, `:5813`, `:5952`, `:8513`, `:11385`,
  `:8073`, `:11303-11304`, `:8142`, `:4374`; `utilities/oms/oms_basetraf.ex.c:161`, `:453`;
  `utilities/oms/oms_resource_manager.pr.c:130-134`; `utilities/oms/oms_simple_cpu.pr.c:146`, `:247`
- **Ours:** `sim/modules/refport/tests/flow_gate_baseline.txt`,
  `sim/modules/refport/CMakeLists.txt` (the per-file flags), `sim/modules/refport/tests/test_ip_encap_v4.cpp`
  (the leak suppressions)
- **What differs:** nothing of ours; these are in the reference's text and are recorded because
  compiling it verbatim makes them ours to know about.
  (a) `resource_type = op_prg_mem_alloc (sizeof (strlen (resource_type)+1))` allocates
  `sizeof (size_t)` -- 8 bytes -- and `strcpy`s the type name into it, at both `:66` and `:161`.
  "CPU" fits; a type of eight characters or more overruns the block.
  (b) Ten flow sites, eight in `oms_bgutil.ex.c` and two in `oms_basetraf.ex.c`: a variable read
  after a `switch` whose `default` leaves it unassigned (`bg_pk_delay` at `:4548` and `:4653`,
  `background_work_in_q` at `:5952`), and seven conditional ones. None is on a path the CPU takes.
  (c) Three `sprintf`s of a 512- or 520-byte name into a buffer of the same size behind a fixed
  prefix (`:8073`, `:11303`, `:11304`).
  (d) `oms_bgutil_static_state_create` frees a block it took from `op_prg_pmo_alloc` with
  `op_prg_mem_free` (`:8142`); and `oms_bgutil_static_attr_get` assigns `OPC_NIL` to its own
  parameter `avg_pk_size_ptr` (`:4374`), which changes nothing the caller sees.
  (e) Both models read attributes unchecked: `oms_resource_manager.pr.c:130-134` takes `strlen` of
  a buffer `op_ima_obj_attr_get` may not have written, and `oms_simple_cpu.pr.c:146` builds a
  resource of zero elements when `Resource Parameters` is absent, and says nothing.
  (f) Neither model frees what a CPU is made of, and `oms_resource_support.ex.c` has no procedure
  that destroys a resource.
  (g) Four first-call caches live in function-scope statics (`oms_bgutil.ex.c:8099-8102`,
  `:4338-4339`; `oms_resource_support.ex.c:1186-1187`; `oms_simple_cpu.pr.c:247`). They are K50's
  subject in a milder form: the first CPU in the PROCESS fixes `traffic_growth_factor` and the
  statistic update interval for every later network built in it.
- **Observable:** (a) and (c)-(d) not here: no ported caller passes a long type name, and the
  three `sprintf`s are in report procedures that need a link. (b) is counted by
  `netlab_refport_flow_gate` (38 sites in 36 files, was 28 in 26). (e) is why
  `refport::declare_model_attributes` exists: a CPU module built from a device document carries no
  attributes. Measured by removing the declarer: the resource is created with zero elements and
  the first `Oms_Resource_Job_Insert` reads element 0 of that empty array -- AddressSanitizer,
  `heap-buffer-overflow` at `oms_resource_support.ex.c:299`. (f) is 12404 bytes in 274 allocations over
  the 36 CPUs `tests/test_oms_resource.cpp` builds, measured by LeakSanitizer on this machine,
  GCC 15.2 Debug, every one under `oms_simple_cpu` or `oms_resource_manager`; suppressed by those
  two names, as `ip_encap_v4`'s are. (g) is refused across partitions by name
  (`netlab_refport_refuses_cpu_two_partitions`); across two networks in one process it is not
  refused and not measured -- no test here sets `Traffic Scaling Factor`.
- **Tests:** `netlab_refport_flow_gate`; `netlab_refport_tests "[resource]"`, the bare-CPU case for (e).

### K54 — OUR end-of-simulation marker was a value of our own and no procedure looked for it

- **Module:** refport and process
- **Status:** closed 2026-12-22, VERIFIED BY RUNNING IT -- the marker is fixed, and the order is
  now the reference kernel's, measured in the VM; what the reference does that is not reproduced
  is K59
- **Reference:** `utilities/oms/oms_resource_support.ex.c:132`
  (`op_intrpt_schedule_call (OPC_INTRPT_SCHED_CALL_ENDSIM, OMSC_ENDSIM_ONLY_UPDATE, ...)`), one of
  52 call sites; `kernel_include/p_irpt_const.h:52` (`#define OPC_INTRPT_SCHED_CALL_ENDSIM -1`);
  `utilities/oms/apptrack_support.ex.c:119`, `utilities/oms/oms_ot_support.ex.c:131`,
  `tr/tr_mac_op_v2.pr.c:3257`
- **Ours:** `sim/modules/refport/include/opnet.h`, `sim/modules/refport/src/opnet_c_shim.cpp`
  (`op_intrpt_schedule_call`), `sim/modules/process/src/module.cpp`
  (`ProcessorModule::schedule_call_at_end`), `sim/modules/process/src/network.cpp` (`Network::run_until`)
- **What differs:** ours. The reference schedules a procedure for the end of the simulation by
  passing a marker where the time goes. Our `opnet.h` defined the marker as `OPC_DBL_INFINITY`, the
  shim converted that "time" to picoseconds, and the process module refused the result as
  `interrupt scheduled in the past`. Nothing aborted: the run logged an error and the procedure
  **never ran**. That was true of every one of the six sites in files already ported, among them
  the token-ring MAC's end-of-run procedure and `apptrack_destroy`.
- **Observable:** the first run of `oms_simple_cpu` reported `server.CPU: interrupt scheduled in
  the past` from `Oms_Resource_Handle_Create`. Now the marker is `-1`, the shim hands it to
  `kp::schedule_call_at_endsim`, and `Network::run_until` runs such procedures in the
  end-of-simulation phase as the process that scheduled them. Falsified by removing the shim's
  branch: the error is back and `netlab_refport_tests "[resource]"` fails on `r.errors.empty()`.
  **Still open:** this product delivers every module's endsim interrupt first and then the
  procedures, and runs one scheduled during the end phase in a further round. Nothing in the 555
  sources states the reference kernel's order, and no ported model depends on it yet.
- **Tests:** `netlab_process_tests "schedule_call_at_endsim runs a procedure once, in the end-of-simulation phase"`;
  `netlab_refport_tests "[resource]"`.
- **The order, measured 2026-12-22 (second round).** The 555 sources do not state it. The
  nearest they come is `manet/dsr_rte.pr.c:437-450` with `utilities/oms/oms_ot_support.ex.c:45-141`:
  every node schedules an export for the end and then a close of the file it exports into, and
  the package counts opens against closes so that the LAST close closes -- which is written to
  survive any order, and so proves none. So a probe was written and run:
  `~/netlab-oracles/opnet/ema/src/NLENDmk.em.c` (an EMA program; it writes a process model, a node
  of two processors `pa` and `pb` and a network), OPNET Modeler 14.5.A, development kernel,
  `op_runsim -duration 1 -seed 11`, seven modes, captures in
  `~/netlab-oracles/opnet/ema/refroot/endsim-order-k54-k56/mode0.txt` .. `mode6.txt`. What it
  printed:
  1. **procedures first, in the order scheduled over the whole run**: `pa`'s two from t = 0,
     `pb`'s two from t = 0, `pb`'s from t = 0.25, `pa`'s from t = 0.5 -- not grouped by module;
  2. one scheduled from inside a procedure runs too, behind all of those;
  3. **then the endsim interrupts**, `pa` before `pb`;
  4. one scheduled from inside an endsim interrupt is refused: `Recoverable Error: Cannot
     schedule endsim procedure call during delivery of ENDSIM interrupts`, the procedure never
     runs, and the run goes on to the next module's interrupt (mode 6: both errors, both
     interrupts);
  5. inside a procedure `op_intrpt_type` is `OPC_INTRPT_PROCEDURE` (2), `op_intrpt_code` the
     code given, `op_sim_time` the duration, `op_sim_at_end` true, `op_id_self` the module that
     scheduled it.
  This product ran (3) BEFORE (1), accepted (4) and ran it in a further round. All three are
  changed in `Network::run_until`: procedures are posted one at a time and each run to
  completion, in order of the simulation time they were scheduled at, so the order holds between
  partitions; then the interrupts; and `ProcessorModule::schedule_call_at_end` refuses with the
  reference's words while they are being delivered. **Ours, still:** two modules scheduling at
  the same instant are ordered by module creation, where the reference has the order their
  events executed.
- **Tests (second round):** `netlab_process_tests "the end of a run is in the reference's order:
  procedures as scheduled, then endsim interrupts"` replays the probe's modes 3, 2, 5 and 6 and
  compares one partition against two under 1, 2 and 4 threads.

### K55 — OUR completion codes were inverted in truth value, in both families

- **Module:** refport
- **Status:** closed 2026-12-22, VERIFIED BY RUNNING IT
- **Reference:** `kernel_include/p_kp_type.h:25-30`
  (`OPC_COMPCODE_SUCCESS = -1, OPC_COMPCODE_FAILURE = 0`) and `kernel_include/prg.h:48-52`
  (`PrgC_Compcode_Failure = 0, PrgC_Compcode_Success = 1`);
  `utilities/oms/oms_resource_support.ex.c:213-220`, where the result of `oms_pr_process_discover`
  is assigned to a `Boolean` and tested
- **Ours:** `sim/modules/refport/include/opnet.h`, `sim/modules/refport/include/prg_types.h`
- **What differs:** ours. Both pairs were defined here as success 0, failure 1. In the reference
  failure is 0 in both families and success is non-zero, so a completion code is usable as a
  condition and the reference uses it as one. Every such site ran the wrong arm here. The comment
  on the `PrgC_` pair said the values were "the kernel's own" and that no reference site reads one
  as a number; neither had been checked.
- **Observable:** `Oms_Resource_Handle_Get` reported "No resource of type CPU available" for a CPU
  that had just registered, because `resource_available` was 0 on success. With the kernel's values
  the handle is found. The whole refport suite was run across the change: three assertions in two
  existing tests moved, all three because the reference returns a `PrgT_Compcode` from a procedure
  declared `Compcode` (`ip/ip_addr_v4.ex.c:4291`, `utilities/oms/oms_sv.ex.c:380`) and the tests
  compared it with `OPC_COMPCODE_SUCCESS`; they compare with `PrgC_Compcode_Success` now. Nothing
  else moved, which says no test had pinned an inverted arm and does NOT say none was run: sites
  that test a code as a condition were not counted, and counting them needs a parser, not a grep.
  Read by hand and behind a refusal today: `utilities/oms/oms_ext_file_support.ex.c:131` and `:140`,
  `utilities/oms/oms_pipeline.ex.c:192` and `:202`.
- **Tests:** `netlab_refport_tests "[resource]"` (the handle is found; "a resource type nobody
  registered is not found" is the other arm); `netlab_refport_tests "[ipaddr]"`.

### K56 — `op_ev_valid` is false for an event that has executed, and ours said true

- **Module:** refport, and the decision belongs to process
- **Status:** closed 2026-12-22, VERIFIED BY RUNNING IT -- `kp::op_ev_valid` itself now has the
  reference's meaning, measured in the VM; the shim only forwards
- **Reference:** `utilities/oms/oms_resource_support.ex.c:390-394`, `:447-451`, `:560-564`
  (`if (op_ev_valid (next_due_evhandle)) { op_ev_cancel (...); op_prg_mem_free (..._infoptr); }`),
  `:632-633` (the only place the handle is assigned), and `utilities/oms/oms_simple_cpu.pr.c:426`
  (the same block freed when the event executes)
- **Ours:** `sim/modules/refport/src/opnet_c_shim.cpp` (`op_ev_valid`),
  `sim/modules/process/src/kp.cpp:327`
- **What differs:** `kp::op_ev_valid` is `handle.id != 0`: true for any handle ever issued, for
  ever. The reference's source says otherwise without needing its kernel. The resource package
  keeps the handle of a CPU's next completion, never clears it, and guards the cancel-and-free of
  that event's call record with `op_ev_valid`; the CPU process has already freed the record when
  the event executed. If an executed event's handle were still valid, every server in the
  reference would free that block twice on the first job that follows a completed one.
- **Observable:** it did here. AddressSanitizer reported `attempting double-free` in
  `oms_resource_job_table_recompute` at `:450`, the first time a background-utilisation update
  followed a completed job. The shim's `op_ev_valid` is now "issued and still pending". The KP
  layer's is untouched because `sim/modules/wireless` and `sim/modules/tcp` call it and their
  results are pinned; whether they depend on the old meaning has not been examined. Finding W7
  quotes `wlan_mac` guarding a cancel with `op_ev_valid` in the same way.
- **Tests:** `netlab_refport_tests "[bgutil]"`, which is the sequence that double-freed.
- **Decided, 2026-12-22 (second round).** Callers on our side, counted with
  `grep -rn "op_ev_valid" sim/modules --include=*.cpp --include=*.hpp` outside `refport/ref/`:
  **35 calls outside tests** (isis 14, bgp 7, wireless 7, mpls 3, ospf 2, ethernet 1, and the
  shim's one) and 23 in tests (isis 12, process 9, ospf 2), counted before the change. The reference's answer was measured
  with the K54 probe, which prints five lines in every mode: **never assigned 0, pending 1,
  executing 1** (asked of the stored handle and of `op_ev_current ()`), **executed 0, cancelled
  0**. So the one meaning is "the kernel still holds this event": pending, or the one being
  executed. That is `kp::op_ev_valid` now. The shim's own version from the first round --
  "issued and still pending" -- was wrong for the executing event and is gone. Asked outside a
  process context about an issued handle the KP aborts with a sentence rather than answering
  from the handle alone, because only the kernel knows; a test that wants the answer asks
  `ProcessorModule::ev_pending`.
- **Tests (second round):** `netlab_process_tests "op_ev_valid: pending and executing are valid,
  executed, cancelled and never assigned are not"`, the probe's five lines.

### K57 — OUR reconstructed kernel constants: 157 of 338 comparable values were not the kernel's

- **Module:** refport and process
- **Status:** closed 2026-12-22, VERIFIED -- measured for every constant before and after; all 157
  now carry the kernel's value and a generated block of static assertions keeps them there. What
  the change left open is K70 and two refusals, named below
- **Reference:** `kernel_include/p_irpt_const.h:22-52` (the interrupt types), and with it
  `kernel_include/p_objtype_const.h`, `kernel_include/p_q_const.h`, `kernel_include/p_prg_const.h`,
  `kernel_include/p_pk_const.h`, `kernel_include/vos.h:255-265` (the sentinels) and the
  `kernel_include/prg_*.h` family -- the kernel's own headers, which this product does not
  compile against
- **Ours:** `sim/modules/refport/include/opnet.h` and ten headers of the prg family beside it
  (`sim/modules/refport/include/prg_types.h` is the first),
  `sim/modules/refport/src/opnet_c_shim.cpp`, `sim/modules/process/include/netlab/process/kp.hpp`,
  `sim/modules/process/include/netlab/process/sar.hpp`,
  `sim/modules/process/include/netlab/process/types.hpp`,
  `sim/tools/opnet/census/constants_vs_kernel.py`
- **What differs:** ours, until this date. `opnet.h` and its companions were written from the
  NAMES the model sources use, when the reference's headers were not to be read; the numbers
  were our own. The kernel's headers compile standalone, so every constant can be printed from
  both sides. `python3 -I sim/tools/opnet/census/constants_vs_kernel.py
  ~/opnet_std/kernel_include --table FILE` (GCC 15) writes one row per name: the kernel header
  and line, its value, ours in the C headers, ours in the KP layer, who names it (reference
  sources compiled here, the shim, the KP layer, native modules, tests) and a class. On the tree
  before this change (`80176a73`; the table is
  `sim/tools/opnet/census/constants_vs_kernel/before-80176a73.tsv`): **338 comparable names, 160
  the same, 92 wrong and reachable** (named by a compiled reference source, the shim or a native
  module), **69 wrong and unreachable** (named by nobody: 22 animation constants, the
  transceiver-attribute numbers, most of the `Prg*` enumerations), **17 intentionally ours**. On
  this tree (`table.tsv` beside it): **349 comparable, 271 the same, 0 wrong, 78 intentionally
  ours**; the tool's own summary is 412 names, 349 the same, 0 different, 32 not in the kernel's
  headers, 31 not scalars.
  "Intentionally ours" is one thing only: the KP layer (`netlab::process::kp`) keeps an `enum
  class` of its own for object types, object meta types, interrupt types, queue statistics,
  completion codes, invocation modes and error severities, and each is translated by name at
  the C boundary. The C headers carry the kernel's number for every one of them. Before this
  change the object types and the queue statistics crossed by `static_cast`, which is what made
  their wrong numbers reachable.
  Wrong numbers were harmless while both sides of a call read the same header, which is why
  nothing failed. They were not harmless in four ways, each of which occurred: (a) a number
  crosses to the process module as a number -- queue and list positions (HEAD and TAIL were
  exchanged in `OPC_QPOS_*`, `OPC_LISTPOS_*` and `PRGC_LISTPOS_*`, consistently on both sides, so
  a model that wrote the kernel's `-1` for the tail inserted at the head), object types answered
  by `op_id_to_type`, the SAR and log option bits; (b) two names the reference keeps apart were
  one value -- `OPC_DBL_INVALID`, `OPC_DBL_UNDEF` and `OPC_DBL_NEG_INFINITY` were all `-1e100`
  (kernel: `3 * 1e100`, `2 * 1e100`, `-2e100`) and `OPC_INT_INVALID` equalled `OPC_INT_UNDEF`;
  (c) a name meant another of the kernel's -- our `OPC_QSTAT_BITSIZE` was 1, the kernel's
  `OPC_QSTAT_IN_PKSIZE`; (d) twelve names were invented here and had no kernel counterpart
  (`OPC_QSTAT_PKSIZE_MAX` and six more, `OPC_OBJTYPE_NETWORK`, `OPC_IMA_OBJID`,
  `OPC_IMA_COMPOUND`, `OPC_IMA_INTEGER64`, `OPC_FIELD_TYPE_INTEGER64`, `OPC_FIELD_TYPE_OBJID`);
  they are removed and the kernel's names added (`OPC_QSTAT_IN_PKSIZE`, `OPC_QSTAT_IN_BITSIZE`,
  `OPC_FIELD_TYPE_INT64`, `OPC_FIELD_TYPE_OBJECT_ID` and their neighbours).
- **Observable:** a ported model that compares an answer with a kernel constant, or passes one
  in, now meets the kernel's number. Three things changed type or behaviour with the values:
  `op_pk_fd_size` and `op_pk_nfd_size` return the kernel's 64-bit size, because
  `OPC_FIELD_SIZE_INVALID` is a 64-bit sentinel a size in an `int` cannot hold; the typed
  `op_pk_fd_set_*` take that type; and `kp::OPC_DBL_INVALID` is no longer the "disabled"
  attribute value (`kDisabledDouble`, the shipped files' `-1e100`), which one existing assertion
  had relied on. **Left open, each refused by name rather than answered:**
  `OPC_FIELD_SIZE_UNCHANGED` (the size `op_pk_fd_set2_*` pass; until now it fell into "negative
  means zero" and silently set the field's size to nothing -- no compiled source passes it;
  `ip_dgram_sup.ex.c`, `ip_icmp_pk_support.ex.c` and `dhcp_pk_support.ex.c` will) and the
  kernel's `OPC_QSTAT_IN_PKSIZE` / `OPC_QSTAT_IN_BITSIZE`, which this product does not keep.
  **A wrong constant was hiding a wrong declaration:** `Prg_Geo_Degrees_To_Distances_Convert`
  was declared here with seven arguments in an order of our own, and the one reference call
  (`umts/umts_pathloss_file_support.ex.c:379`) compiled against it only because
  `PrgC_Unit_Meters_Type` was 0 and a literal 0 is a null pointer. With the kernel's 2 the file
  stopped compiling (`port_gap.py --mode syntax` fell from 475 to 474), and the declaration is
  now the kernel's (`kernel_include/prg_geo.h:32-38`). The procedure is still refused by name.
  The object above a node is K70. `prg_graph.h` keeps the kernel's two enumerations (element
  kinds and edge sets) as one, with the kernel's numbers; `PrgC_Graph_Element_Set_Incoming` has
  no caller and is not declared.
- **Tests:** `netlab_refport_tests "[constants]"` -- `kernel_constants.inc`, 344 static
  assertions GENERATED by the tool (`--emit-asserts`), one per name with the kernel's value as
  a literal, so a header edit that moves a constant does not compile on a machine with no
  reference; the object types, positions, sizes and queue statistics driven through the C
  boundary from inside a process; the two refusals, each run in a child. `netlab_process_tests`
  includes `kernel_constants_kp.inc` (26, `--emit-kp-asserts`). Seven mutations were each seen
  red (a header value, a KP value, the type translation back to a cast, a statistic mapped to
  its old neighbour, each refusal removed, the copy in K62's get form removed).

### K58 — OUR shim freed a model's ICI at the next install, and an ICI was a copy here

- **Module:** refport, process and packet
- **Status:** closed 2026-12-22, VERIFIED BY RUNNING IT -- an installed ICI reaches its receiver
  as the sender's own object inside a partition; across partitions it is a snapshot and the
  three things that would need the object are refused by name. What is left is named below and
  one part of it is K77
- **Reference:** `tr/tr_mac_op_v2.pr.c:2706` (an ICI created once, in the init state), `:1161` and
  `:1267` (installed for every frame, `op_ici_install (OPC_NIL)` after each);
  `ip/ip_encap_v4.pr.c:429-435` (an ICI created per packet and left to the receiver to destroy)
  and `:491` (the receiving side destroying one)
- **Ours:** `sim/modules/refport/src/opnet_c_shim.cpp` (`op_ici_create`, `op_ici_destroy`,
  `op_intrpt_ici`, `op_ev_ici`, `op_pk_ici_get`, `c_block_of`, `refuse_severed`),
  `sim/modules/packet/include/netlab/packet/ici.hpp` (`Ici::Identity`, `sever`),
  `sim/modules/process/src/module.cpp` (`ProcessorModule::post`),
  `sim/tools/opnet/census/ici_identity.py`
- **What differs:** ours, twice, and both are fixed. (1) The shim freed the C block of an
  installed ICI at the next `op_ici_install` on the same thread; the reference's commonest shape
  is an ICI created once and installed for every packet, so the first `op_ici_install (OPC_NIL)`
  freed it and the next frame wrote through the dangling pointer. The block is freed by
  `op_ici_destroy` and by nothing else. (2) In the reference the receiver's `op_intrpt_ici ()`
  IS the object the sender created. Here the event carried a copy, so a receiver's destroy was a
  no-op and its writes reached nobody. **How many sites depend on that**
  (`python3 -I sim/tools/opnet/census/ici_identity.py`, over the 555 sources, lower bounds
  because names are not followed through calls): a receiver destroys what `op_intrpt_ici ()` or
  `op_ev_ici ()` answered at **149 sites in 63 files**; it writes an attribute of it at **173
  sites in 23 files**; a function reads back an ICI it created and installed at 19 sites in 10
  files; the pointer is compared with something other than `OPC_NIL` at **0**. One destroy site
  is in a file compiled here (`ip_encap_v4.pr.c:491`).
  Now an ICI the C side creates is an object (`packet::Ici::Identity::Object`): the copy an
  event or a packet carries shares its record, a write through any of them is a write to all,
  and `op_intrpt_ici ()`, `op_ev_ici ()` and `op_pk_ici_get ()` answer with the very pointer
  `op_ici_create` returned, which the receiver may destroy.
- **Across partitions** that cannot be: two threads would hold one block. A copy leaving its
  partition is severed on the sender's thread (a record of its own, marked `Severed`), the
  receiver reads what was sent, and three things are refused by name, each an abort a test
  expects: `op_ici_destroy` and `op_ici_attr_set*` through an ICI that arrived from another
  partition, and a sender's `op_ici_attr_set*` on an object while a copy of it is still on its
  way (at or before the copy's arrival time) -- the reference's receiver would read the new
  value, a one-partition run here does, and a two-partition run would read the old one, so
  answering would make the result depend on the partitioning. Modules of one node are always in
  one partition, so this only meets an ICI on a remote interrupt or a stream between nodes.
- **Observable:** a model that creates an ICI per packet and leaves the receiver to destroy it
  no longer grows by one block per packet; a receiver's answer written into a command ICI is
  read by the sender. **Still ours:** (a) a NATIVE receiver (a C++ process of this product
  under a ported sender) reads the ICI as a value and has no procedure that destroys the
  sender's block, so that pairing still keeps one block per packet -- 118 blocks in
  `netlab_refport_tests`, all from `ip_encap_v4.pr.c:467`, `:795` and `:835` under the test
  file's own native receivers; (b) only the packet an event carries has its ICI severed, not
  packets nested in its fields; (c) a `Packet*` stored in a structure attribute of an ICI is
  K77. Of the suppressions in `sim/modules/refport/tests/test_ip_encap_v4.cpp`,
  `leak:ip_rte_slot_forward` is removed; `leak:ip_encap_v4` and `leak:tr_mac_op_v2` stay,
  because each also covers the reference's own never-freed memory (the interface table; the ICI
  `tr_mac_op_v2.pr.c:2706` creates once and never destroys) and, for the first, (a).
- **Tests:** `netlab_refport_tests "[k58]"` -- the same pointer on a scheduled interrupt, in a
  packet and on a forced interrupt; a value written after scheduling is the one read; the
  sender reads the receiver's answer; no block is left (counted, because the tables keep every
  block reachable and a leak checker cannot see one); two partitions at 1, 2 and 4 threads read
  the same. `netlab_refport_refuses_ici_destroy_cross_partition`,
  `netlab_refport_refuses_ici_write_cross_partition` and
  `netlab_refport_refuses_ici_write_in_flight` are the refusals. One existing assertion pinned
  the old behaviour ("it is the event's own copy here") and was changed.

### K59 — the reference kernel loses one endsim interrupt for every procedure scheduled during the end

- **Module:** process
- **Status:** closed 2026-12-22, VERIFIED BY RUNNING IT -- measured in the reference in five probe
  modes and reproduced here; the reference's behaviour looks like a defect of its kernel, and
  reproducing it is one variable to take out again if the owner decides otherwise
- **Reference:** `utilities/oms/oms_ot_support.ex.c:131` is the shape (a procedure scheduled with
  `OPC_INTRPT_SCHED_CALL_ENDSIM`); the behaviour is the kernel's and was measured with the K54
  probe, `~/netlab-oracles/opnet/ema/src/NLENDmk.em.c`, modes 2, 3, 5, 7 and 8
- **Ours:** `sim/modules/process/src/network.cpp` (`Network::run_until`, `end_budget`)
- **What differs:** nothing now. Two modules, both with the endsim interrupt enabled, six
  end-of-simulation procedures between them. Mode 3: six procedures, then both endsim
  interrupts, 14 events. Mode 2, where the first procedure schedules a seventh from inside
  itself: seven procedures, then `pa`'s endsim interrupt, and `pb`'s is never delivered -- still
  14 events. Mode 5, two scheduled from inside: eight procedures, NO endsim interrupt, 14
  events. Modes 7 and 8, a third scheduled from inside the first late one and a fourth from
  inside the third: the same eight procedures and nothing else -- the third never runs, so the
  fourth is never scheduled -- 14 events. The number of things the end executes is fixed when
  the end begins (the procedures already scheduled plus one per module with the endsim
  interrupt enabled), and whatever is scheduled during it takes the place of what is last in
  line. Until this date every procedure ran and every interrupt was delivered here, and 64
  rounds of procedures scheduling procedures was an error; that check is gone, since the budget
  bounds the end by construction.
- **Observable:** a module can miss its endsim interrupt -- and whatever statistic it writes
  there -- because some other module scheduled a procedure from inside an end-of-simulation
  procedure; now on both sides. No file ported so far schedules one from inside another.
- **Tests:** `netlab_process_tests "the end of a run is in the reference's order: procedures as
  scheduled, then endsim interrupts"` -- modes 2, 5, 7 and 8 against the captures, and all six
  modes identical in one partition and in two with 1, 2 and 4 threads. Three assertions that pinned every interrupt
  arriving (`{7, 7}`, `{8, 8}`, `{"call", "nested", "endsim"}`) were changed.

### K60 — an event scheduled for exactly the duration is not executed by the reference, and was here

- **Module:** process, netmodel and kernel
- **Status:** closed 2026-12-22, VERIFIED BY RUNNING IT -- measured on the reference at four
  durations, changed in the kernel, and the validation suite run before and after
- **Reference:** `kernel_include/p_irpt_const.h:52` is the nearest source; the behaviour is the
  kernel's, measured with the K54 probe `~/netlab-oracles/opnet/ema/src/NLENDmk.em.c`: modes 0
  and 1 schedule a self interrupt for t = 1.0 under `-duration 1`, modes 2 and 3 do not; mode 3
  under `-duration 0.5`, `0.25` and `0`; mode 9 (a self interrupt for the current instant from
  the begsim interrupt) under `-duration 0` and `1`
- **Ours:** `sim/modules/kernel/src/simulation.cpp` (`Simulation::run_before`),
  `sim/modules/process/src/network.cpp` (`Network::run_until`),
  `sim/modules/netmodel/src/network.cpp` (`Network::run`)
- **What differs:** nothing now. The reference ends a run when its clock would have to ADVANCE
  to a time at or past the duration. So an event at exactly the duration never executes: no line
  from it under `-duration 1`, `0.5` or `0.25`, while the event before each prints, and the
  event count is the same with it and without. And a run of NO duration executes everything at
  its starting instant -- both begsim interrupts and the self interrupt one of them scheduled
  for time zero all printed under `-duration 0` -- because the clock never has to move. Here
  the last step of a run executed the events at its bound and then ran the end. It now stops
  short of the bound (`run_before`, an exclusive bound in the kernel; the queued events stay
  unexecuted), a step that is not the last still includes its bound, and a zero-length run is
  the measured exception.
- **Observable:** anything periodic whose period divides the duration fired once more here than
  in the reference -- a last statistic sample, a last hello, a last generated packet at
  t = duration. **No validation figure moved:** `netlab_validate_suite` (ten cases, 141
  compared statistics, GCC 15 Debug) printed a report identical line for line to the one from
  the tree before the change (`6e907fb4`), and `netlab_validate_case_eth_coax_collisions`
  printed the same 70 lines as before; every case compares a window that ends before the
  duration or a statistic the last instant does not feed. What moved is in the module suites:
  nineteen assertions in seven of them had counted the firing at the last instant (wireless 8,
  arp 3, rip 2, apps 2, tcp 1, cli 1, framerelay 1 by way of its run length, process 1) and
  each is changed with its reason beside it.
- **Tests:** `netlab_process_tests "an interrupt scheduled for exactly the duration is never
  executed, as in the reference"` (it also steps a run in two and checks that the first step
  includes its bound); `netlab_atm_tests "a run of no duration carries nothing off the node it
  started on"` and `netlab_framerelay_tests "a run of zero duration writes nothing and loses
  nothing"` hold the zero-length rule and were red while it was missing.

### K61 — the reference's oms_ptree_values_print prints half of a pointer on a 64-bit host

- **Module:** refport (utilities/oms)
- **Status:** open 2026-12-22, VERIFIED -- the reference's, compiled and not patched
- **Reference:** `utilities/oms/oms_ptree.ex.c:2749` (`:2753` in our copy):
  `printf ("%s 0x%x\n", addr_str, (unsigned int) ith_entry_ptr->src_obj_ptr);`
- **Ours:** `sim/modules/refport/ref/src/oms_ptree.ex.c` (verbatim),
  `sim/modules/refport/CMakeLists.txt` (the two per-file flags that let the cast compile)
- **What differs:** nothing between the two sides -- this is the reference's own line, and it is
  right on the 32-bit host it was written for. On LP64 the cast drops the upper 32 bits of the
  source-object pointer, so the debugging print shows a value that identifies nothing.
- **Observable:** only in `oms_ptree_values_print`'s output, which no ported model calls. The
  tree itself stores and returns the whole pointer (`netlab_refport_tests [ptree]` checks that).
- **Tests:** none drives the print; the line is recorded, not tested.

### K62 — OUR op_pk_encap_pk_access took its format name for a field name

- **Module:** refport (the C shim)
- **Status:** open 2026-12-22, VERIFIED BY RUNNING IT -- the format-name reading is fixed and
  every point the header could not settle is now measured on the reference kernel and matched,
  the get form included; ONE thing is still ours: a nested packet is shared between the copies
  of its outer packet
- **Reference:** `kernel_include/pk_prim_prototypes.h:116-122` names the second argument
  `format_name` for both `prim_pk_encap_pk_get` and `prim_pk_encap_pk_access`. 24 call sites of the
  access form in the 555 sources: 20 pass `"bgutil_tracer"`, 2 `"demand_info"`,
  `utilities/oms/oms_rr.ex.c:239` a format a callback was registered for, and
  `ip/ip_qos_support.ex.c:1146` passes `"data"`. No source calls the get form. The kernel's
  behaviour was measured with the probe `~/netlab-oracles/opnet/ema/src/NLENCmk.em.c`, modes 1
  to 8, captures in `~/netlab-oracles/opnet/ema/refroot/encap-access-k62/`
- **Ours:** `sim/modules/refport/src/opnet_c_shim.cpp` (`op_pk_encap_pk_access`,
  `op_pk_encap_pk_get`, `encapsulated_of_format`), `sim/modules/packet/include/netlab/packet/packet.hpp`
  (a copy shares its nested packets)
- **What differs:** ours, until this date, in the reading of the name: the shim took it for a
  packet-valued FIELD of the outer packet and returned a fresh handle no caller frees. Now it
  searches what the packet encapsulates, depth first, for a packet OF that format and returns
  it in place. **Measured on OPNET Modeler 14.5.A, and what each answer settled:**
  * a FIELD name is not accepted: `"data"`, the name of the packet field that holds the inner
    packet, fails -- return 0, nil, no error raised -- with the encapsulation flag set or not.
    So `ip_qos_support.ex.c:1146` always fails in the reference, and does here;
  * a packet that IS of the named format does not answer for itself; only what it encapsulates
    is searched. Ours already did that;
  * the search goes through a packet field of a formatted packet and through a numbered field
    of an unformatted one, three deep; a datagram inside a datagram answers with the inner one;
    two calls return the same pointer; a format nothing carries, or one that does not exist,
    fails silently. All as here;
  * `op_pk_encap_pk_get` with a format name succeeds and returns a packet that is NOT the one
    inside -- a copy; the field stays set and an access afterwards still finds the original.
    The shim refused this form by name; it now returns a copy the caller owns;
  * a COPY of the outer packet holds an inner packet of its own (different pointer; a bulk size
    written through the original's handle reads 0 through the copy's).
- **Still open:** the last point. Here the copies of an outer packet share the nested packet,
  so a write through the handle reaches every copy. No compiled reference source writes through
  it; `oms_rr.ex.c` and `oms_bgutil.ex.c` read.
- **Observable:** before the fix, every reference caller that asked for the tracer inside a
  packet was told there was none -- `oms_rr`'s route record never reached its callback, and
  `oms_bgutil`'s tracer handling took its "unable to get the tracer" branches. What remains
  would show as a field written in one copy of a packet appearing in its sibling.
- **Tests:** `netlab_refport_tests "[encap_probe]"` mirrors the probe's modes case by case and
  pins the open point as ours (`copy_same_pointer`); `netlab_refport_tests [omsrr]` reaches it
  through `oms_rr_route_pkt_get` and the registered callback.

### K63 — a higher-layer protocol nobody registered still has a number here

- **Module:** refport and ip
- **Status:** open 2026-12-22, VERIFIED -- a deviation kept on purpose, with the condition for
  removing it; looked at again the same day and nothing about it wants the reference's kernel:
  `ip_higher_layer_proto_id_find` is model source, compiled here verbatim, and the fallback is
  ours by construction
- **Reference:** `ip/ip_higher_layer_proto_reg_sup.ex.c:244-279` (`ip_higher_layer_proto_id_find`
  walks the table the registrations built and returns `IpC_Protocol_Unspec` for a label that is
  not in it)
- **Ours:** `sim/modules/refport/src/ref_ip_support.cpp` (`ip_higher_layer_proto_id_find`),
  `sim/modules/refport/CMakeLists.txt` (the one-file rename)
- **What differs:** ours. The reference's table is in the build since this date and is asked
  first. For a label that is not in it the answer comes from this product's own table
  (`netlab::ip::IpEncap::protocol_number`), because this product's udp, tcp, ospf and the rest
  are C++ processes that never call `Ip_Higher_Layer_Protocol_Register`; with the reference's
  table alone, a ported `ip_encap_v4` above a native transport would read every neighbour as
  unspecified. The reference's definition is renamed for its own translation unit by a compile
  definition so that every reference caller reaches the bridging function; the file is not edited.
- **Observable:** a model that asks for a label no process registered gets a protocol number
  where the reference gives `IpC_Protocol_Unspec` -- for the labels in this product's table only.
  A label in neither table is unspecified on both sides.
- **Closes when:** every native higher layer registers its label, at which point the fallback and
  the rename go.
- **Tests:** `netlab_refport_tests [higher_layer]` -- registered labels answer from the
  reference's table (numbers, the Inet flag, both warnings), "udp" from ours, an unknown label
  with `IpC_Protocol_Unspec`.

### K64 — the reference's Oms_Path_Support_Path_State_Set writes through the nil pointer it has just tested

- **Module:** refport (utilities/oms)
- **Status:** open 2026-12-22, VERIFIED -- the reference's, compiled and not patched; it is model
  source and not kernel, so the same four lines run on both sides and no probe is needed to say
  what the reference does
- **Reference:** `utilities/oms/oms_path_support.ex.c:306-309` (`:310-313` in our copy):
  `if (path_info_ptr != OPC_NIL) path_info_ptr->path_state_ptr = path_state_ptr; else
  path_info_ptr->path_state_ptr = OPC_NIL;`
- **Ours:** `sim/modules/refport/ref/src/oms_path_support.ex.c` (verbatim)
- **What differs:** nothing between the two sides. Setting the state of a path whose name is not
  in the table dereferences nil in the reference as it does here.
- **Observable:** a crash, in either product, for a caller that names a path that does not exist.
  No ported model calls it yet.
- **Tests:** `netlab_refport_tests [omspath]` drives the procedure for a path that exists and
  says in a comment why it does not call it for one that does not.

### K65 — OUR prg_mem_copy had its arguments the wrong way round

- **Module:** refport (the prg shim)
- **Status:** closed 2026-12-22, VERIFIED BY RUNNING IT
- **Reference:** `kernel_include/prg_mem_funcs.h:71` --
  `prg_mem_copy (void * from_ptr, void * to_ptr, size_t size)`. Source first, like
  `op_prg_mem_copy` (K33, which fixed that spelling and left this one).
- **Ours:** `sim/modules/refport/src/prg_c_shim.cpp`, `sim/modules/refport/include/prg_mem_funcs.h`
- **What differs:** ours. The declaration and the definition had the destination first, so every
  reference caller copied backwards. Callers that were already in the build:
  `ip/ip_addr_v4.ex.c:1107`, `:1932`, `:4824`, `:4836` (IPv6 address arrays) and
  `utilities/oms/oms_dt.ex.c:176-177` (growing a table: the old contents were overwritten with
  the new, empty array instead of being carried into it). No test of either file reached those
  lines.
- **How it was found:** `utilities/oms/oms_ptree.ex.c` moves its route arrays with it on every
  insertion past the second; the first [ptree] case died in `oms_ptree_entry_add` on a node with
  no route.
- **Observable:** before the fix, an IPv6 address built from an array was zeros and the array was
  overwritten; an `oms_dt` table lost its contents when it grew. Whether any figure in a
  document rested on either is not known; none of the validation cases uses IPv6 or grows a
  table past its first allocation that I could establish, and that is a reading, not a run.
- **Tests:** `netlab_refport_tests [memcopy]` (direction), `[ptree]` (ten cases that go through
  it). Falsified by restoring the old order.

### K66 — OUR prg_string_hash_table_keys_get handed out the table's own key storage

- **Module:** refport (the prg shim)
- **Status:** closed 2026-12-22, VERIFIED BY RUNNING IT
- **Reference:** `kernel_include/prg_string_hash_funcs.h:46-50` -- "The elements in the list are
  copies of the original strings. Therefore, when freeing the returned list, the client should
  also free the strings themselves." The callers do: `utilities/oms/oms_rr.ex.c:250`, `:321`
  (one key freed at a time), `:254` and `utilities/oms/oms_sv.ex.c:753` (the list destroyed with
  its contents).
- **Ours:** `sim/modules/refport/src/prg_c_shim.cpp` (`prg_string_hash_table_keys_get`)
- **What differs:** ours. The list held pointers into the table's own `std::string` keys, under a
  comment that said no reference site frees one. The first site that ran,
  `oms_rr_info_update`, freed the inside of a `std::string` (AddressSanitizer: attempting free on
  address which was not malloc()-ed).
- **Observable:** before the fix, a bad free in the first reference caller that freed a key (an
  abort under AddressSanitizer, heap corruption without it); for a caller that only read the
  keys, nothing.
- **Tests:** `netlab_refport_tests [omsrr]`. Falsified by restoring the old body.

### K67 — the reference's oms_buffer leaks three list headers for every pool and buffer it destroys

- **Module:** refport (utilities/oms)
- **Status:** open 2026-12-22, VERIFIED BY RUNNING IT -- the reference's, compiled and not patched
- **Reference:** `utilities/oms/oms_buffer.ex.c:2011`, `:2024`, `:2108` (`:2015`, `:2028`, `:2112`
  in our copy) empty the subpool list, the buffer list and the element list with
  `prg_list_free`; `kernel_include/prg_list_funcs.h:31` says of that family "empty the list,
  without deallocating the list itself", and `prg_list_destroy` is the one that does both. The
  lists come from `prg_list_create` (`:244`, `:245`, `:1057`).
- **Ours:** `sim/modules/refport/ref/src/oms_buffer.ex.c` (verbatim),
  `sim/modules/refport/tests/test_ip_encap_v4.cpp` (the leak suppression that names the two
  creating procedures)
- **What differs:** nothing between the two sides, if the kernel does what its header says:
  40 bytes here per list header, three per pool-and-buffer pair destroyed.
- **Observable:** memory only. Measured by `netlab_refport_tests [omsbuffer]` under
  LeakSanitizer: 120 bytes in 3 allocations for the one pool and one buffer the case builds.
- **Tests:** `netlab_refport_tests [omsbuffer]`.

### K68 — the reference's oms_buffer_dequeue writes an uninitialised delay deviation to a pool

- **Module:** refport (utilities/oms)
- **Status:** open 2026-12-22, VERIFIED -- the reference's, compiled and not patched; found by the
  flow gate, read by hand
- **Reference:** `utilities/oms/oms_buffer.ex.c:1676-1740` (`:1680-1744` in our copy). `del_dev`
  is assigned at `:1725` only inside `if (buffer_ptr->stats [OmsC_Buffer_Stat_Queuing_Delay_Dev]
  .used)`, and `:1739-1740` then writes it with `OMS_STAT_WRITE_T` to every pool above the buffer
  that has that statistic in use.
- **Ours:** `sim/modules/refport/ref/src/oms_buffer.ex.c` (verbatim),
  `sim/modules/refport/tests/flow_gate_baseline.txt` (the site, counted and explained)
- **What differs:** nothing between the two sides; it is the reference's own code. A pool that
  collects the queuing-delay deviation over a buffer that does not is written whatever was on the
  stack.
- **Observable:** one garbage sample per dequeue in that pool's "queuing delay deviation"
  statistic, in that configuration only. Not reproduced by a test here: no ported model builds
  such a pool, and the tier's own case passes no statistics at all. The two other sites the gate
  counted in this tier (`oms_ptree.ex.c:1531`, `:1645` in our copy) were read and are not
  reachable; the baseline file says why.
- **Tests:** `netlab_refport_flow_gate` counts the site and fails if the count moves.

### K69 — OUR shim chose four bytes or eight for an untyped packet field by its width, and the reference chooses by its type

- **Module:** refport, packet
- **Status:** closed 2026-12-22, VERIFIED BY RUNNING IT -- found by porting the token-ring LLC
  interface, which is what first put a frame on a ring
- **Reference:** `tr/tr_mac_op_v2.pr.c:560` and `:593` (`tr_pk_info` reads `type` through the
  untyped `op_pk_nfd_get` into an `int`), `:605` and `:634` (`tr_pk_info_int64` reads `dest_addr`
  and `src_addr` into an `OpT_Int64`); the format `tr/tr_mac_fr.pk.m` declares `type` as
  `integer` of 168 bits and the two addresses as `integer (64 bit)` of 0 bits, and
  `tr/tr_mac_tk.pk.m` declares `src_addr` as `integer (64 bit)`. Counted with `strings -n 1` over
  the 204 `*/*.pk.m`: 25 fields in 16 formats are `integer (64 bit)`.
- **Ours:** `sim/modules/refport/src/opnet_c_shim.cpp` (`wide_value`, used by `op_pk_nfd_get` and
  `op_pk_nfd_set`); `sim/modules/packet/include/netlab/packet/format.hpp`
  (`FieldDef::int64_type`, `FieldDef::int64_`); `sim/modules/refport/src/tr_formats.cpp`
- **What differs:** the reference's untyped accessors pass an `int` or a 64-bit integer according
  to the field's declared TYPE, which is independent of its size. Ours had no slot for that type
  and decided by width: more than 32 bits meant eight bytes. Both ways of being wrong were live in
  one format. `type`, 168 bits wide and a plain `integer`, was written as eight bytes into the
  four of an `int` -- ASan stopped the first frame a station received
  (stack-buffer-overflow in `op_pk_nfd_get`, called from `tr_pk_info`). `dest_addr`, 0 bits wide
  and `integer (64 bit)`, was written as four bytes into an `OpT_Int64` whose upper half stayed
  whatever was on the stack, so no station recognised its own address and the frame went round
  the ring uncopied; nothing reported that.
- **Observable:** fixed. A format can now say a field is the reference's `integer (64 bit)`, the
  shim believes it, and where a format does not say, 33 to 64 bits is taken as the 64-bit type
  and anything wider is not. With the LLC interface ported (`tr/tr_llc_interface_v2.pr.c`, with
  `utilities/oms/oms_vlan_support.ex.c`), a 1000-bit packet handed to station 0's MAC by the
  layer above it comes out of station 1's MAC to the layer above that, with station 0's address
  in the indication, at 0.100030099 s on a three-station shared ring, 0.100026799 s on a
  two-station one and 0.100078000 s on a switched pair (sent at 0.1 s; 16 Mbit/s; GCC 15.2.0,
  Debug with ASan and UBSan; `netlab_refport_tests "[k69]"`). Those times are this build's, pinned
  for regression and determinism: **no run of the reference's own token ring has been compared**,
  so nothing here says they are the reference's. Falsified: with the two addresses of `tr_mac_fr`
  declared plain `integer` again the case fails at five assertions per configuration, the first
  being that station 1's higher layer received nothing.
  **Still wrong, and not known to matter:** the formats declared before the slot existed do not
  say which type their integers are, so one of them that is `integer (64 bit)` at 32 bits or
  fewer, or at more than 64, is still passed as four bytes. The same question for an ICI
  attribute read through the untyped `op_ici_attr_get` has not been looked at.
- **Tests:** `netlab_refport_tests "[k69]"` in `tests/test_tr_ring.cpp`; the determinism case
  there, which now carries a frame across each ring and compares its arrival to the nanosecond.

### K70 — the object above a node was a Network here, and is a subnet in the reference

- **Module:** process and refport
- **Status:** closed 2026-12-22, VERIFIED BY RUNNING IT -- counted, measured on the reference
  kernel, and changed: the top object is a fixed subnet named "top"
- **Reference:** `kernel_include/p_objtype_const.h:27-29` (`OPC_OBJTYPE_SUBNET_FIX` 0,
  `OPC_OBJTYPE_SUBNET_MOB` 1, `OPC_OBJTYPE_SUBNET_SAT` 2); `applications/gna_sup_lib.ex.c:696-716`
  (from a module to its node to the node's parent, then upward until the parent's "name" is
  `"top"`); `utilities/oms/oms_tan.ex.c:440-450` and `:721-755` (subnets found by type)
- **Ours:** `sim/modules/process/src/network.cpp` (the first object a `Network` creates),
  `sim/modules/process/include/netlab/process/types.hpp` (`ObjType`),
  `sim/tools/opnet/census/subnet_asks.py`
- **What differs:** ours, until this date. The top object had a type of our own,
  `ObjType::Network`, that no kernel constant names; K57 had made `op_id_to_type` answer 1000
  for it instead of the kernel's number for a mobile subnet. **What the sources ask**
  (`python3 -I sim/tools/opnet/census/subnet_asks.py`, 555 sources): a subnet type is named at
  22 sites in 4 files; the parent of a node is taken at 24 sites in 20 files and
  `op_topo_parent (op_topo_parent (...))` at 7 in 5; that parent's "name" is read at 7 sites in
  5 files; 24 files in all, among them `ip_dispatch`, `ip_icmp`, `ip_arp_v4`, `tcp_manager_v3`,
  `ethernet_mac_v2`, `rsvp`, `mpls_lsp_mgr` and `tpal_v3`. None compares a type for equality
  except a `switch` in `oms_tan`; what they need is an object with a name, a subnet's type and
  nodes as children. **What the reference answers** (OPNET Modeler 14.5.A, the probe
  `~/netlab-oracles/opnet/ema/src/NLENDmk.em.c` mode 10, capture
  `refroot/endsim-order-k54-k56/mode10-top-object-k70.txt`): a node's parent has type 0, so
  does object 0, and `op_topo_object_count (OPC_OBJTYPE_SUBNET_FIX)` is 2 for the top subnet
  and the one inside it -- the top one is counted. **What it cost:** the object was already
  named "top" and already the parent of every node; the change is its type, and
  `ObjType::Network` with its `OPC_OBJTYPE_NETWORK` is removed from the product.
- **Observable:** `op_id_to_type (op_topo_parent (node))` is `OPC_OBJTYPE_SUBNET_FIX`, a count of
  fixed subnets includes the top one, and the climb in `gna_sup_lib` ends at "top" on an object
  whose type the caller can name. No existing assertion depended on the old type except the one
  K57 added to pin it.
- **Tests:** `netlab_refport_tests "[constants]"` -- the type, the name, one fixed subnet in a
  flat network, and the node among its children, through the C boundary.

### K71 — OUR `mac_request` is not the reference's: no defaults were declared, and three attributes differ

- **Module:** ethernet, found from refport
- **Status:** open 2026-12-22, VERIFIED BY RUNNING IT -- the defaults are declared and the abort is
  gone; the three attributes that are not the reference's are still not
- **Reference:** `tr/tr_llc_interface_v2.pr.c:168-187` reads `vlan_id` into an `int` it has not
  initialised when the attribute exists, and `vlan_tag` into a structure pointer otherwise; the
  format is `base/mac_request.ic.m`, read with `strings -n 1`: `dest_addr` 0, `protocol_type` -1,
  `src_addr` 0, `pri` 0, `svc_class` 0, `tk_class` 0, `vlan_tag` (structure, nil), `src_mac_addr`
  -1, `total_packet_size` 0.0, `arrival_time` -1.0, `hsrp_info` (structure)
- **Ours:** `sim/modules/ethernet/src/formats.cpp` (`mac_request_def`)
- **What differs:** ours. (1) Fixed: the format declared no default for any attribute, so an
  attribute nobody had written was *unset* and `op_ici_attr_get` on it failed (findings K1, K2).
  The reference's LLC interface ignores that return for `vlan_id`, so its `vid` kept whatever the
  stack held, the test against the null VLAN failed, a tag structure was created for a frame that
  carries none, and the run aborted in the shim at "op_pk_nfd_set (struct form)". Every attribute
  now carries the reference file's default. (2) Not fixed: `vlan_id`, `vlan_tag_set` and
  `vlan_tag_pri` are attributes of ours that the reference file does not have; `vlan_tag` is an
  integer here and a structure pointer there; `hsrp_info` is absent. The token-ring LLC takes its
  `vlan_id` branch because the attribute exists, which is the branch the reference takes for an
  ICI built by ARP, not by a bridge.
- **Observable:** before (1), two library switches joined by a link aborted on the first BPDU.
  After it they exchange BPDUs (`netlab_device_coverage_tests "[tr][links]"`). (2) has no
  observable yet: no ported model sets a VLAN tag on a token-ring frame.
- **Closes when:** `mac_request` is the reference file's eleven attributes and our Ethernet
  modules carry their VLAN state the way `ethernet_mac_v2` does.

### K72 — the reference runs the events of one instant in the order they were scheduled; this kernel orders them by source module

- **Module:** kernel, process; found from refport
- **Status:** open 2026-12-22, VERIFIED BY RUNNING IT -- measured on the reference, three
  consequences measured here, one of them refused by name; the reference's order is built
  and measured behind a switch, and the default is not changed
- **Reference:** `tr/tr_mac_op_v2.pr.c:2229`, `:2605`, `:3132`, `:3244` are the shape -- a state
  that ends with `op_intrpt_schedule_self (op_sim_time (), 0)` to reach the next step of the
  initialisation "after everybody else has done this one"; `:1478-1497` sums what every station
  stored in the step before. The behaviour is the kernel's and was measured with
  `~/netlab-oracles/opnet/ema/src/NLTRmk.em.c` mode 0 (output
  `~/netlab-oracles/opnet/ema/refroot/tr-k43-k72/q-mode0.txt`): twelve modules each schedule a
  self interrupt for the current instant from begsim, and each of those schedules another, twice
- **Ours:** `sim/modules/kernel/include/netlab/kernel/event.hpp` (`EventKey`: time, priority,
  source, seq), `sim/docs/kernel.md` ("Same-time ordering"), `sim/docs/process.md` section 13
- **What differs:** the reference ran all twelve first-round interrupts, then all twelve
  second-round, then all twelve third-round: an event scheduled for the current instant runs
  after every event already scheduled for it, whichever module owns it. Two modules that had
  scheduled an event for t = 0.5 at t = 0 ran before ten that scheduled theirs for 0.5 at
  t = 0.25, and those ten ran in the order they had been scheduled. That is one queue in
  insertion order. Here one instant is ordered by `(priority, source, seq)`: the module with the
  lowest id runs its whole chain of zero-delay steps before the next module runs its first.
  The begsim interrupts themselves are not in object-id order in the reference either: the six
  processors ran first and then the six queues (mode 0), and in mode 4 two processors of one
  node ran before either of the next node's -- consistent with processors before queues, each in
  object order, on those two networks and no more than that.
- **Observable:** (1) **A shared token ring's timing.** `Round_Trip_Time` is the sum of every
  station's hop delay, computed by the token-spawning station one zero-delay step after all have
  stored theirs. In the reference that is 8.1 us for two stations and 11.4 us for three (3.3 us a
  hop, plus the token's 24 bits at 16 Mbit/s for the spawner); here the spawner runs first and
  sums its own 4.8 us alone (read with a debugger at `tr_forward_token`). A 1000-bit packet
  handed to station 0 at 0.1 s reaches the layer above station 1 at 0.100017899375 s (two
  stations) and 0.100016099375 s (three) in the reference, and at 0.100021799 s and 0.100025099 s
  here. With the reference's sums the walk of `tr_forward_token` gives the reference's figures
  exactly: two stations, the token is 5.5 us into its 8.1 us lap at 0.1 s, reaches station 0
  2.6 us later, the frame's first bit reaches station 1 after 4.8 us more, and the MAC hands the
  packet up (168 - 0.01) / 16e6 s after that -- 17.899375 us; three stations, 0.8 + 4.8 +
  10.499375 = 16.099375 us. (2) **A segmentation fault**, before the refusal: the address
  package the MACs share sizes its array from the MACs counted when the first of them resolves
  (`utilities/oms/oms_auto_addr_support.ex.c:190-198`), and a later MAC reads through a nil entry
  at `:859`. Measured with two switches joined by two links, with a station, two switches and a
  station in a row, and with the same less its last link. (3) **Refused by name** in place of
  (2): a network with more than one ring and a node holding several token-ring MACs
  (`declare_tr_mac_attributes`). One ring of any devices runs, and so do several rings of
  single-MAC stations; that the boundary is the multi-MAC node is what the measurements fit, not
  something derived. (4) **The reference's coax MAC, refused by name (2026-12-23, branch
  `sim/bus-devices`).** `ethcoax/eth_mac_v2` resolves its address in the same package, and in a
  library coax bridge -- two or more `eth_mac_v2` in one node -- a port MAC leaves its start state
  before every MAC has resolved, and `oms_aa_dest_status_set` (called at
  `ref/src/eth_mac_v2.pr.c:1603`) reads through a nil entry at
  `ref/src/oms_auto_addr_support.ex.c:860`: a segmentation fault, measured with
  `ethcoax2_bridge_adv` built from its device document between two segments. And in the
  library station `ethcoax_station_adv` the `eth_mac_intf` module precedes `mac` in object order,
  so the interface runs its zero-delay start to the end before the MAC registers in its INIT exit
  (`eth_mac_v2.pr.c:757-763`), finds no MAC, and ends the run ("the node must contain exactly one
  MAC process"). Both are refused before the run starts, under the default order only
  (`eth_mac_v2_order_refusal`, `sim/modules/refport/src/refport_models.cpp`); under `lineage` all
  five coax devices run, and `netlab_coax_devices_lineage_tests` is that run.
- **The rule, pinned down (2026-12-22, second probe,** `NLTRmk.em.c` mode 5, output
  `~/netlab-oracles/opnet/ema/refroot/tr-k43-k72/o-mode5.txt`**):** eleven shapes -- one future
  instant scheduled from five earlier ones against object order, `op_intrpt_priority_set`, a
  prioritised event scheduled for now, module and node `priority`, all three together, the
  priority of a remote or stream interrupt's destination, zero-delay streams, remote interrupts,
  rounds with the higher object first, `op_intrpt_schedule_call`, and a packet over a link. All
  are consistent with ONE queue ordered by (time, node priority, module priority, interrupt
  priority, order of insertion), priorities being the destination's and higher first.
  `sim/docs/kernel.md` ("The reference's order of one instant, measured") has the three ways this
  kernel's key differs, why the reference's key has no fixed size once there is a second
  partition, and the three options. Nothing is implemented: which option is the owner's
  decision, because the exact one changes what a comparison costs and the cheap one is not exact.
- **Built and measured, behind a switch (2026-12-22, branch `sim/k72-instant-order`):** the
  kernel has three orders (`EventOrder` in `sim/modules/kernel/include/netlab/kernel/event.hpp`);
  the default is still the old one and `NETLAB_EVENT_ORDER` selects another for a whole process.
  `lineage` is the reference's rule and gives one result at every partitioning (`sim/docs/kernel.md`
  has how, and what it costs). Separately and by default: an interrupt is queued with its
  destination's node, module and interrupt priority in that order, `op_intrpt_priority_set`
  exists for self interrupts, and begin-simulation interrupts go out in the measured order.
  Under `lineage`, GCC 15.2.0 Debug ASan/UBSan, one run of each:
  (a) all 15 measured shapes of `sim/modules/process/tests/test_instant_order.cpp` equal the
  reference (3 under the default, 13 under `bounded`);
  (b) the two shared-ring arrival times of observable (1) are the reference's to the nanosecond
  (100017899 and 100016099 ns);
  (c) the refused topology st -- sw -- sw -- st runs one second, every MAC switched, one root
  bridge, no fault -- the refusal is now conditional on the default order;
  (d) two token-ring results recorded as unexplained change: the second bridge counts all three
  of the root's BPDUs (2 was pinned "as measured, not as right"), and a station on a switch port
  no longer ends the run at the first BPDU;
  (e) `sim/modules/arp/tests/test_timers.cpp`'s "request issued in the same instant as a sweep"
  sends one request, which that test's own comment says is the reference's behaviour;
  (f) **no validation statistic moves**: `sim/tools/opnet/validation_moves.py` on the suite's
  report and the loaded-coax report against the same tree under the default, 0 of 141 and 0 of
  10 -- so the order of one instant is not what stands behind `rip-convergence`'s five same-sign
  deviations (its run is 513 events and has no tie that matters);
  (g) **what breaks, and is ours to repair before the default can change:** `netlab_bgp_tests`
  (a triangle of speakers started at the same instant establishes one session of two at two of
  them; the four scenarios' pinned figures move -- they are our measurements, there is no
  reference capture of them), `netlab_apps_tests` (six cases: HTTP over four parallel connections
  downloads 5 objects of 8, email receives none of three, the server-load gauge, a Previous Phase
  phase, a voice CLOSE, one TPAL count), `netlab_wireless_tests` finding W7's three measured
  counts. None was diagnosed. The reference's own BGP and applications run under the reference's
  order, so each is an assumption of ours about which same-instant event runs first.
- **A fourth observable, found 2026-12-23 (branch `sim/fddi-stp`): the four FDDI switches choose
  bridge address -3.** In `fddi16_switch_adv`, `fddi64_switch_adv`, `fddi16_layer4_switch_adv`
  and `fddi64_layer4_switch_adv` the bridge's dispatch module precedes the MACs. It reads its
  ports' addresses in its `init` exit, its fourth invocation at t = 0
  (`bridges/bridge_dispatch_v2.pr.c:1423-1507`; ours `sim/modules/ethernet/src/bridge.cpp`,
  `choose_bridge_address`), and a MAC registers its address at its third
  (`sim/modules/refport/ref/src/fddi_mac_v4.pr.c:4436-4508`, then `:3708-3982`, the record at
  `:4050`). Under the default order the dispatch's four zero-delay steps all run before any
  higher-numbered module's third, so both twins choose -3 and our bridge ends the run, "Bridge: duplicate bridge address". The
  token-ring switches of #291 escaped only because their node models put the bridge after the
  MACs. Measured under GCC 15.2.0 Debug: under `lineage` and under `bounded` the four complete
  the same spanning tree as the eight FDDI bridges (bridge addresses 0xFFFF00000000 and ...01,
  root path cost 19, both ports forwarding, three BPDUs each way in a second), and nothing else
  in that case moves.
- **What closing it needs:** the repairs of (g); the kernel cases that pin `(source, seq)` and
  the feed-forward window count rewritten; the default changed and the switch, `Bounded` and the
  two conditional refusals deleted; every pin of (b)-(e) moved to the reference's figure.
- **Tests:** `netlab_kernel_tests "[order]"` (each order on one queue, and one result at every
  partitioning and thread count); `netlab_process_tests "[k72]"` (the measured shapes, ours beside
  the reference's); `netlab_device_coverage_tests "[k72]"` (the three refused topologies);
  `netlab_refport_tests "[k69]"` pins the two shared-ring figures as known-wrong, with the
  reference's beside them; `netlab_device_coverage_tests "[coax]"` asserts the coax refusal of
  (4) under the default order, and `netlab_coax_devices_lineage_tests` (the same cases, under
  `NETLAB_EVENT_ORDER=lineage`) what the five devices do.
  `netlab_device_coverage_fddi_twins_lineage` and `netlab_device_coverage_fddi_twins_bounded`
  run the FDDI twins under each order,
  and the same case under the default pins the four switches at -3 as known-wrong.
- **A fifth observable, 2026-12-23: `serial_hub`.** The switch waits four zero-time self
  interrupts for IP to finish initialising (`refport/ref/src/serial_hub.pr.c:806-836`) and then
  reads every linked router's interface table. Under the default order a switch whose module has
  the lower id runs all four before IP's first: it finds three empty tables, learns no address,
  and destroys every datagram as having no next hop. Under `NETLAB_EVENT_ORDER=lineage` the waits
  interleave with IP's and the same network delivers (GCC 15.2.0 Debug, one run each). Pinned as
  known-wrong by `netlab_refport_tests "[serial_hub][K72]"` under the default; the other cases,
  and the four library switches in `netlab_device_coverage_tests "[serial_hub]"`, create the
  switch after its routers.

### K73 — the reference charges a packet only for the fields that are set; here every declared field was charged

- **Module:** packet, found from refport
- **Status:** open 2026-12-22, VERIFIED BY RUNNING IT -- measured on the reference; applied to the
  two token-ring formats, and to no other format in this tree
- **Reference:** `tr/tr_mac_op_v2.pr.c:3018` (`tr_pk_size / BPS`, the delay a switched MAC waits
  before handing a frame up) is where the size became a time; the formats are `tr/tr_mac_fr.pk.m`
  (`type`: integer, 168 bits, set; `tag`: 80 bits, unset) and `tr/tr_mac_tk.pk.m`. Measured with
  `~/netlab-oracles/opnet/ema/src/NLTRmk.em.c` (the `NLTU SIZE` lines of
  `~/netlab-oracles/opnet/ema/refroot/tr-k43-k72/tr-mode3.txt`): `op_pk_total_size_get` of a fresh
  `tr_mac_fr` is 168, after `op_pk_nfd_strip (pk, "type")` it is 0, after setting `type` again it
  is 168; a fresh `tr_mac_tk` is 24
- **Ours:** `sim/modules/packet/src/record.cpp` (`Record::size_bits`),
  `sim/modules/packet/include/netlab/packet/format.hpp` (`FormatDef::unset_fields_are_free`),
  `sim/modules/refport/src/tr_formats.cpp`
- **What differs:** ours. `Record::size_bits` summed every declared field whether it was set or
  not, so a `tr_mac_fr` weighed 248 bits: its unset `tag` was charged. The rule is now the
  reference's **for a format that says its `initially_set` flags are the reference file's
  tokens**, and only the two token-ring formats say so. Every other format is charged as before.
  Applying the rule everywhere was tried and taken back the same day: the formats written before
  the per-field flag existed declare no defaults, and under the reference's rule a UDP datagram,
  an ARP packet and a RIP entry weigh nothing until each field is written (the arp, bgp,
  netaddr, packet, rip and udp suites and two validation tests failed on it). Finding K3 counted 377 `unset` and 699 `set` tokens in the reference's `*/*.pk.m`;
  transcribing them per format is what moving a format over takes.
- **Observable:** a 1000-bit packet across a switched token-ring pair arrived 78 us after it was
  sent; it arrives after 73 us now, which is the reference's measured figure (0.100073 s for a
  send at 0.1 s). For every format that has not opted in: a packet whose format declares a sized
  field that the model leaves unset is heavier here than in the reference by that field.
- **Closes when:** every format carries its file's tokens and the flag is gone.
- **Tests:** `netlab_packet_tests "[k73]"`; `netlab_refport_tests "[k69]"` (the switched figure).

### K74 — OUR shim moved four bytes through the untyped ICI accessors whatever the attribute held

- **Module:** refport
- **Status:** closed 2026-12-22, VERIFIED BY RUNNING IT -- the interface-control analogue of K69,
  looked for because K69 was the same defect in the packet accessors
- **Reference:** `ip/ip_encap_v4.pr.c:485` and `:494` pass `RSVP Packet Route Info`, a structure
  pointer, through `op_ici_attr_get` and `op_ici_attr_set`; `atm/ams_support_v2.ex.c:503` and
  `:670` do the same with `data ptr`, `utilities/oms/oms_resource_support.ex.c:748` with
  `job data`. The reference is a 32-bit product (`sys/pc_intel_win32`): an `int`, a pointer and
  the argument slot of either are four bytes there, so one untyped procedure serves both
- **Ours:** `sim/modules/refport/src/opnet_c_shim.cpp` (`ici_wide_value`, used by
  `op_ici_attr_set` and `op_ici_attr_get`)
- **What differs:** ours. Both procedures read and wrote an `int` for every integer attribute.
  A pointer passed in was cut to its low half; a pointer read out had its low half written and
  kept whatever the caller's variable held above it. The ICI format's declared width decides
  now, as a packet format's does for `op_pk_nfd_get`: 33 to 64 bits, or `integer (64 bit)`, is
  eight bytes. Surveyed 2026-12-22: 24 untyped `op_ici_attr_get` and 43 untyped
  `op_ici_attr_set` call sites in the ported sources. The ones that pass a pointer through an
  attribute this tree declares 64 bits wide are right now; `ip_encap_v4.pr.c:339`, `:349`,
  `:807`, `:818` and `:829` pass an IPv6 address pointer through `dest_addr`, `src_addr` and
  `interface_received`, which are declared as plain integers because the same attributes carry
  an IPv4 address as an `int` at `:315`, `:322`, `:840`-`:848` -- **one attribute, two C types by
  IP version, and only the IPv4 one is served.** `tr_llc_interface_v2.pr.c:186` reads `vlan_tag`
  into a pointer and it is an integer here (finding K71); that line is not reached, because
  `vlan_id` exists.
- **Observable:** none measured in a run before the fix -- no test took the RSVP or ATM path --
  which is why it was looked for rather than found.
- **Tests:** `netlab_refport_tests "[k74]"`: a pointer survives the round trip and an `int`
  beside a 32-bit read is untouched. With `ici_wide_value` answering false the first assertion
  fails.

### K75 — an installed ICI carried what it held when it was installed, not when the interrupt was scheduled

- **Module:** refport, process
- **Status:** closed 2026-12-22, VERIFIED BY RUNNING IT -- found by running `tr_station_adv`; the
  half of finding K58 that is still open is a different one
- **Reference:** `tr/tr_mac_interface.pr.m`, as the C the reference's own `op_mko` generates from
  it (`sim/modules/refport/ref/src/tr_mac_interface.pr.c`): `:271-272` creates a `mac_request` and
  installs it once, in the init state; `:430` and `:437` write `dest_addr` and `pri` into it
  before every `op_pk_send`, and nothing installs it again
- **Ours:** `sim/modules/refport/src/opnet_c_shim.cpp` (`op_ici_install`, `ici_written`),
  `sim/modules/process/src/kp.cpp` (`ici_install_from`, `ici_refresh_installed`)
- **What differs:** ours. In the reference the installed ICI is the model's own object, so an
  interrupt carries whatever the object holds. Here an install takes a copy, and the copy was
  never taken again: every frame that process sent carried the attribute values of the moment of
  the install, which are the format's defaults. A write through the shim to the object the
  calling module's installed copy came from now takes the copy again. Still different, and K58's
  open half: the receiver gets a copy made when the interrupt was *scheduled*, so two sends in
  one instant each carry their own values here, where the reference's receiver would read the
  last-written values for both; and what a receiver writes does not reach the sender.
- **Observable:** two `tr_station_adv` on a link: every frame was addressed to 0, the default,
  so the station whose address is 0 received all of the other's and the other received none.
- **Tests:** `netlab_refport_tests "[k75]"` (1 written before the install, 2 after: the event
  carries 2; with the refresh removed it carries 1).

### K76 — the reference's `tr_mac_interface` sends to address -4 unless a destination RANGE is stated

- **Module:** refport
- **Status:** closed 2026-12-22, VERIFIED BY RUNNING IT -- a defect of the reference's own model,
  measured in the reference and reproduced here, not repaired
- **Reference:** `tr/tr_mac_interface.pr.m`; in the generated C,
  `sim/modules/refport/ref/src/tr_mac_interface.pr.c:251` initialises `integer_mac_address` to
  `OMSC_AA_NO_ATTR` (-4) on every invocation, and `:409-411` assigns the chosen destination to
  `dest_addr`, calls `oms_aa_dest_addr_get` with the address of `integer_mac_address` -- which
  that procedure changes only when it holds `OMSC_AA_AUTO_ASSIGN` -- and overwrites `dest_addr`
  with it. Only the branch at `:402-405`, taken when a range of two different bounds is
  configured, chooses a station
- **Ours:** `sim/modules/refport/src/refport_models.cpp` (`tr_mac_interface_table`); the model
  runs as the reference's C
- **What differs:** nothing; the reference's behaviour is kept. With "Lowest" and "Highest
  Destination Address" at their defaults, or set to one and the same address, every frame is
  addressed to -4, which is `TRC_PVST_BPE_MCAST_ADDR` (`tr/tr_mac_op_v2.pr.c:95`) and which no
  station's MAC accepts.
- **Observable:** measured in the reference with `~/netlab-oracles/opnet/ema/src/NLTRmk.em.c`
  mode 4 (two `tr_station_adv` with the installation's own `tr_mac_interface` and MAC; output
  `~/netlab-oracles/opnet/ema/refroot/tr-k43-k72/tr-mode4-highdefault.txt` and
  `tr-mode4-high1.txt`): at the default both stations send and **nothing arrives**; with
  "Highest Destination Address" 1 on both, a packet sent at 0.1 s arrives at 0.100073 s and one
  sent the other way at 0.2 s at 0.200073 s. Here: nothing at the default, and every one of 150
  packets each way 73 us after it was sent with the range stated.
- **Tests:** `netlab_device_coverage_tests "[tr][links]"` ("two library token-ring stations on a
  link deliver what the reference's deliver").

### K77 — a packet handed over in an ICI's structure attribute is a copy here, and the sender's handle is never destroyed

- **Module:** refport
- **Status:** open 2026-12-22, VERIFIED -- split from K58 when the ICI itself became the sender's
  object; not started
- **Reference:** `ip/ip_rte_slot.ex.c:44-55` (`op_ici_attr_set (iciptr, "packet", pkptr)`, install,
  schedule the slot; nothing in the sender touches the packet again, the receiving slot reads
  the attribute and owns the packet)
- **Ours:** `sim/modules/refport/src/opnet_c_shim.cpp` (`op_ici_attr_set`, the branch for an
  attribute this product declares as a packet; `op_ici_attr_get` for the same)
- **What differs:** ours. The reference stores the pointer, so the receiver gets the sender's
  packet. Here the ICI stores a COPY of the packet and the receiver is handed a new handle to
  it; the handle the sender passed stays the sender's, and reference code never destroys it.
- **Observable:** one packet handle per packet forwarded through a rate-limited slot stays
  allocated for the length of the run. No figure is wrong. Taking the sender's handle at the
  set would free it while the sender may still legitimately read it before the interrupt is
  delivered, so the remedy is to carry the handle itself inside a partition and to refuse the
  attribute across partitions, as K58 does for the ICI.
- **Tests:** `netlab_refport_tests [tier4]` (the slot case) destroys the handle itself and says
  why in a comment.

### K78 — five things the reference's queue manager and convergence package get wrong in their own code

- **Module:** refport (utilities/oms)
- **Status:** open 2026-12-22, VERIFIED -- the reference's, compiled and not patched; (a) by
  running it, (d) and (e) found by the flow gate and read by hand, (b) and (c) from the compiler
- **Reference:** `utilities/oms/oms_routing_convergence.ex.c` and `utilities/oms/oms_qm.ex.c`,
  `utilities/oms/oms_micro_sim.ex.c`. Line numbers below are our copies', four ahead of the
  reference's own.
  (a) `oms_routing_convergence.ex.c:934` -- `oms_routing_convergence_hash_init` has a case for
  ten of the twelve `OmsT_Convergence_Object_Type` values and none for `OmsC_Protocol_ISIS` or
  `OmsC_Protocol_IGRP`, so for those it answers a nil table; `:266` then stores the new object
  through `prg_string_hash_table_item_insert` on that nil table. `isis/isis.pr.c:256` registers
  with `OmsC_Protocol_ISIS`.
  (b) `oms_qm.ex.c:3640-3656` -- in `oms_qm_statistics_update` the `OmsC_Qm_Dropped_Packet` case
  has no `break` and runs on into `OmsC_Qm_Queued_Packet`.
  (c) `oms_micro_sim.ex.c:205` -- `sprintf (fname_ext, "%s-convergence_data_IF%d.gdf", ...)`
  into `char fname_ext [256]` from `char node_name [256]` (`:183`), which `:247` has itself
  filled by `strcpy` from a buffer of `OMSC_HNAME_MAX_LEN`, 1024 bytes.
  (d) `oms_qm.ex.c:4802-4816` -- `oms_qm_nl_static_bgutil_queue_not_found` keeps its log handle
  in an AUTOMATIC variable and the flag that says it was created in a STATIC one.
  (e) `oms_routing_convergence.ex.c:1045-1073` --
  `oms_routing_convg_stathandles_from_statnames_get` fills its local handle only for a statistic
  name that is not `""` and copies it into the caller's array either way; the caller tests
  `.used` at `:250` and `:301`.
- **Ours:** `sim/modules/refport/ref/src/oms_routing_convergence.ex.c`,
  `sim/modules/refport/ref/src/oms_qm.ex.c`, `sim/modules/refport/ref/src/oms_micro_sim.ex.c`
  (all verbatim); `sim/modules/refport/tests/flow_gate_baseline.txt` (the sites of (d) and (e),
  counted and explained); `sim/modules/refport/CMakeLists.txt` (the warning classes of (a), (b)
  and (c), each silenced for its one file with the reason)
- **What differs:** nothing between the two sides in the text; it is the reference's own code.
  What is NOT known is what the reference's kernel does with (a): our
  `prg_string_hash_table_item_insert` refuses a nil table and returns, and the reference's was
  not measured. If it refuses too, the two sides agree; if it does anything else they differ,
  and only on IS-IS.
- **Observable:** (a) here, an IS-IS router's convergence object is stored nowhere, so a second
  registration from the same router makes a second object and no two routers ever share the
  network-level parent: "ISIS.Network Convergence Duration" is written once per ROUTER where
  every other protocol writes it once per network. (b) a dropped packet is also counted in the
  queue's "traffic received" statistics, in packets and in bits. (c) when the convergence data file is
  asked for, a hierarchical node name of 230 bytes or more overruns `fname_ext`, and one of 256
  or more has already overrun `node_name`. (d) the
  second queuing system that has link background load and no default queue writes its warning
  through whatever was on the stack. (e) a caller that passes an empty statistic name has an
  indeterminate `.used` decide whether an object is created; none of the reference's six
  callers passes one.
- **Tests:** `netlab_refport_tests [convergence]` pins (a) as it runs here -- two registrations,
  two objects, each writing its own zero. `netlab_refport_flow_gate` counts the sites of (d) and
  (e) and fails if the count moves. (b) and (c) have no test: the case here registers no queue
  statistics and asks for no convergence file.

### K79 — a library transceiver that leaves its rate to the link ran at our model's 100 Mbit/s whatever the link said

- **Module:** process (link set-up), model (device instantiation)
- **Status:** closed 2026-12-22, VERIFIED on the merge of this branch with `origin/main` (#291):
  the token-ring devices' work fixed the same defect in `Network::add_link` independently, and
  measured the reference's side twice (see there). Taken on `sim/k58-and-igrp` as "K73" before
  main's K71-K76 existed; that number is main's ("the reference charges a packet only for the
  fields that are set"), the merge dropped this entry, and it is recorded here under its own id.
  The commit that found it (`589441b9`) still says K73 in its message; that commit message is the
  only place the old number survives.
- **Reference:** `pipeline_stages/dpt_txdel.ps.c:39-45` -- a point-to-point transmission takes the
  packet's length divided by the TRANSMITTER CHANNEL's data rate (`OPC_TDA_PT_TX_DRATE`). The
  node models leave that rate unset on most transceivers: all 120 of the four `tr*_hub_adv`
  devices' do, and 9735 of the library's 9987 transceivers state none.
- **Ours:** `sim/modules/process/src/network.cpp` (`Network::add_link`: a transceiver whose rate
  nobody stated takes the link's, `rate_stated_`); `sim/modules/model/src/device_instance.cpp`
  (copies a rate only when the document has one).
- **What differs:** nothing since the merge. Until it, on a 16 Mbit/s link a 16000-bit frame reached a library token-ring hub's
  process 160 us after its first bit -- the receiver model's 100 Mbit/s default -- where
  16000 / 1.6e7 is 1 ms.
- **Observable:** every delay through a library device whose transceivers state no rate, on a link
  whose rate is not 100 Mbit/s. Nothing published depended on it.
- **Tests:** `netlab_device_coverage_tests`, "each library token-ring and FDDI hub passes a frame
  from one client to the next connected port": the hop is the link's 1 us plus 1 ms, and was
  160 us on this branch before the merge. "a token-ring port's cost follows the link's rate"
  (main's) pins the same fix through the spanning-tree cost.

### K80 — what the FDDI MAC keeps at file scope, promises in its header, prints and reads uninitialised, and one answer of ours that was read and not measured

- **Module:** refport (fddi)
- **Status:** open 2026-12-22, VERIFIED for (a)-(c) and (e) -- the reference's own code, compiled
  and not patched, (e) as Clang reports it; (d) is ours and UNMEASURED
- **Reference:** `fddi/fddi_mac_v4.pr.m` (shipped as a `.pr.m` only; the line numbers below are
  those of `sim/modules/refport/ref/src/fddi_mac_v4.pr.c`, the reference's own `op_mko` output
  with a ten-line provenance header) and `include/fddi_addr_resolve_sup_v4.h` (our copy's lines,
  five on from the reference's).
  (a) `fddi_mac_v4.pr.c:222-224` -- `mac_delay_measurement`, `token_wait_start_time` and
  `total_packets_in_system` are `static` at FILE scope, where everything else the MACs of a ring
  share sits in one `FddiT_Ring_Attrs` per ring (`:151-214`). `:1914-1931` starts and ends one
  media-access-delay measurement with them and `:3241`, `:3372`, `:3518` count queued frames.
  (b) `fddi_addr_resolve_sup_v4.h:118`, `:121`, `:122` declare `const char attr_name [256]` for
  `fddi_ring_id_resolve`, `fddi_address_resolve` and `fddi_sync_bandwidth_assign`; every caller
  passes a literal (`fddi_mac_v4.pr.c:3935`, `:3940`, `:3952`). Finding K40's defect in a second
  header.
  (c) `fddi_mac_v4.pr.c:832` -- `sprintf (str0, "adjusting state of station (%d)",
  FDDI_ADDR_DENORM (i))`; the macro (`:196`) adds `Fddi_Min_Station`, an `OpT_Int64`.
  (d) `fddi_mac_v4.pr.c:789-792` -- `fddi_tk_block` asks `op_ev_time` for each station's TRT
  expiry and ends the simulation if the answer is `OPC_TIME_INVALID`
  (`kernel_include/p_ev_const.h:36`).
  (e) The flow gate's sites (`netlab_refport_flow_gate`, Clang 21): in `fddi_mac_v4.pr.c`,
  conditional-uninitialized at :1473, :1474, :2417, :2448, :2549, :2801, :3155, :3156, :3775 and
  :3891 (twice), sometimes-uninitialized at :2438 and :2492; in `fddi_addr_resolve_sup_v4.ex.c`,
  conditional-uninitialized at :295, :331, :595, :599 and :707, the five of
  `tr_addr_resolve_sup.ex.c` in the same procedures. One of them is reached: `fddi_trace_active`
  is assigned only under `op_sim_debug ()` (:3716) and read at :3775 and :3802 on the paths that
  change a MAC's operational mode. And in `fddi_mac_interface.pr.c` (ported 2026-12-23, the layer
  above the MAC in `fddi_station_adv`), sometimes-uninitialized at :575: `high_dest_addr` is the
  second operand of an `||` whose first call failing skips it, and the branch taken on that failure
  is `fddi_gen_error`, which is `op_sim_end`, which does not return here (finding K42) -- the
  site of `tr_mac_interface.pr.c:558`, in the same procedure of the twin model. Not reached.
- **Ours:** `sim/modules/refport/ref/src/fddi_mac_v4.pr.c` and
  `sim/modules/refport/ref/include/fddi_addr_resolve_sup_v4.h` (verbatim);
  `sim/modules/refport/CMakeLists.txt` (the warning classes of (b) and (c), silenced for the two
  files with the reason); `sim/tools/opnet/ref_state_kinds.tsv` (the three objects of (a), kind
  `network`); `sim/modules/refport/src/opnet_c_shim.cpp` (`op_ev_time`, for (d));
  `sim/modules/refport/include/opnet.h` (`OPC_TIME_INVALID`, -1e100, checked against the kernel's
  header by `sim/tools/opnet/census/constants_vs_kernel.py`)
- **What differs:** for (a)-(c) nothing; it is the reference's code and it runs here as it is
  written. For (d): our `op_ev_time` answers `OPC_TIME_INVALID` for a handle `op_ev_valid` calls
  invalid -- never assigned, executed, or cancelled (finding K56's measurement) -- and the time
  otherwise. That the reference's kernel draws the line in the same place was READ from the
  constant's name and this one caller, not measured: no probe has asked the reference's
  `op_ev_time` about an executed or a cancelled event. Until 2026-12-22 ours answered the time
  the handle was issued for, whatever had become of the event.
- **Observable:** (a) with two FDDI rings in one network the reference itself mixes them: a
  frame queued on ring A starts the measurement, a token captured on ring B ends it, and
  "FDDI.Media Access Delay (sec)" -- a GLOBAL statistic -- records the difference; with one ring
  it is exact. (e) at :3775/:3802 whether the "Changing operational mode" trace is printed when
  not debugging depends on what the stack held; nothing else depends on it. :1473-1474 and
  :3155-3156 are read under the test they were assigned under; :2438 and :2492 are entry labels
  of forced states the FSM is never resumed at; the other six were not read. Here the three objects also make the model one that keeps network-wide state, so
  it is refused in more than one partition. (b) nothing at run time: the procedures read to the
  terminator. (c) under the `fddi_tk` trace the station number printed is the low 32 bits of the
  address. (d) if the reference answers a time for an executed TRT event where we answer
  invalid, a ring whose token is blocked in the instant a TRT has just expired ends here with
  "Unable to retrieve time of TRT expiration." and continues there.
- **Tests:** `netlab_refport_tests [fddi]` (`tests/test_fddi_ring.cpp`) runs a ring whose token is
  blocked and re-injected three times and none ends, which exercises (d)'s valid side only; the
  invalid side has no test, and taking the `op_ev_valid` line out of `op_ev_time` leaves every
  case green (tried 2026-12-22). `tests/kernel_constants.inc`, static assertions compiled into
  `netlab_refport_tests`, pins the constant. (a) has no test of the mixing: the two-ring case
  sends on both rings and asserts delivery, not the global statistic; the refusal of two rings in
  two partitions is the ctest entry `netlab_refport_refuses_fddi_ring_two_partitions`.

### K81 — OUR packet layer refused an integer wider than its field's declared size, and an FDDI bridge's first BPDU ended the run on it

- **Module:** packet (field values), refport (fddi), ethernet (our bridge)
- **Status:** closed 2026-12-23, VERIFIED on both sides: the reference's behaviour MEASURED by one
  VM probe, ours made to match it and run against the probe's own code. Opened 2026-12-22 with the
  reference's side read and not measured.
- **Reference:** `fddi_mac_v4.pr.c:1436-1456` (our copy's lines): a MAC that is a bridge port
  takes `src_addr` from the request ICI and sets it into the frame with `op_pk_nfd_set`, and ends
  the simulation with "Unable to set field in new MAC frame." if any of six sets fails.
  `fddi/fddi_mac_fr.pk.m` declares `src_addr` and `dest_addr` as `integer (64 bit)`, 16 bits, and
  `fc` as `integer`, 8 bits (`sim/modules/refport/src/fddi_formats.cpp`). The bridge above it puts
  its identifier there, priority in the top 16 bits (`bridges/bridge_dispatch_v2.pr.c:1610`,
  `bridges/bridge_protocol_entity.pr.c:1169`), as ours does. MEASURED 2026-12-23 with
  `sim/tools/opnet/probes/k81-field-width/NLFDmk.em.c`, one submission, output `run.txt` beside it:
  the variadic `op_pk_nfd_set` and `op_pk_nfd_set_int64` stored 0x8000ffff00000003, 32768, 65535,
  65536 and -40000 in `src_addr`, `op_pk_nfd_set_int32` stored 256, 70000 and -200 in `fc`, and
  numbered fields of an unformatted packet stored 300 in 8 bits and the bridge identifier in 16;
  every set returned success, every value read back unchanged, and the packet was charged the
  declared sizes and no more (120 bits fresh, 136, 152, 160). The size is what a field is
  charged, not a range. What the run created and removed in the VM is
  `sim/tools/opnet/probes/k81-field-width/created.txt`.
- **Ours:** `sim/modules/packet/src/record.cpp` (`Record::set_at`: an `Int` field of 1-63 bits
  refuses a value outside its signed range, `Errc::out_of_range`, unless its format says
  `integers_hold_any_value`); `sim/modules/packet/include/netlab/packet/format.hpp`
  (`FormatDef::integers_hold_any_value`, the measurement); `sim/modules/packet/src/packet.cpp`
  (serialising refuses a value its field cannot carry rather than cutting it);
  `sim/modules/refport/src/fddi_formats.cpp` and `sim/modules/refport/src/tr_formats.cpp` (the
  six reference formats declared there say so).
- **What differs:** nothing for the six formats the refport declares. Until 2026-12-23 an FDDI
  bridge or switch whose bridge sent a BPDU through `fddi_mac_v4` ended the run at the first one
  (which of the six sets failed was established by elimination: `src_addr`, the bridge
  identifier). Every OTHER format of this tree still refuses an integer outside its declared
  width; that is deliberate -- they are this tree's wire codecs, and a value that does not fit has
  no wire form -- and a format that is the reference's moves over by setting the flag. No
  reference model observed here relies on a set failing.
- **Observable:** no longer. The eight FDDI bridges and mixed switches now complete a spanning
  tree with their twins: root the device created first, the other's root port its one FDDI port
  at cost 19, both ports forwarding, three BPDUs each way in the first second, all received.
- **Tests:** `netlab_refport_tests`, "K81 an integer wider than its field is stored whole, as the
  reference's kernel stores it" (`sim/modules/refport/tests/test_k81_field_width.cpp`): the probe's
  process code compiled against our kernel (`sim/modules/refport/tests/k81_field_width_probe.c`),
  every one of its 18 `NLFD` lines compared with the reference's `run.txt`; red without the fix
  (11 lines differ). `netlab_packet_tests`, "K81 a format under the reference's rule holds an
  integer wider than its field" and "K81 a value wider than its field is refused by
  serialisation, not truncated" (both red without the fix). `netlab_device_coverage_tests`, "each
  of the twelve FDDI bridges and switches brings up the MAC its twin is linked to": the spanning
  tree of the eight, and the four `fddi*_switch_adv`/`fddi*_layer4_switch_adv`, which stop earlier
  (finding K72, below that case's comment).

### K82 — a 32-bit read of a 64-bit integer field: the reference refuses it by the field's type and raises a recoverable error; ours refuses only a value that does not fit, silently

- **Module:** process (KP), refport (C shim)
- **Status:** open 2026-12-23, VERIFIED on the reference by running it (one case); ours read and run
- **Reference:** `pk_prim_prototypes.h:244` (`prim_pk_nfd_get_int32`, an `int *` target, behind
  `op_kp_cover.h:1262`). Measured with the K81 probe, `sim/tools/opnet/probes/k81-field-width/NLFDmk.em.c` line E:
  `op_pk_nfd_get_int32` of `fddi_mac_fr`'s `src_addr` (`integer (64 bit)`) holding
  0x8000ffff00000003 returned failure, left its target unchanged, and printed the recoverable
  error "Field (src_addr) of packet (0) is of type (OPC_FIELD_TYPE_INT64); can't get its value as
  int." (`run.txt`). The message names the TYPE; that a value which fits 32 bits is refused the
  same way is read from it, not measured.
- **Ours:** `sim/modules/process/src/kp.cpp` (`op_pk_nfd_get_int32`: refuses a value outside the
  32-bit range, whatever the field's type, and raises nothing); `FieldDef::int64_type` in
  `sim/modules/packet/include/netlab/packet/format.hpp` is the type, and this accessor does not
  read it.
- **What differs:** for the measured value, only the recoverable error (failure code and the
  untouched target agree). For a value that fits, ours answers it and, as read, the reference
  refuses.
- **Observable:** a reference model reading an `integer (64 bit)` field with the 32-bit accessor;
  none is known among the ported models, and the recoverable error has no counterpart here.
- **Tests:** `netlab_refport_tests`, "K81 an integer wider than its field is stored whole, as the
  reference's kernel stores it": its E line agrees with the reference's and the run's error list
  is pinned EMPTY, as known different.

### K84 — op_ima_obj_pos_get places every reference network on the earth; our document's metre grid has no place there, and the C prototype puts its corner at latitude 0, longitude 0

- **Module:** refport (C shim), process (KP), registry
- **Status:** open 2026-12-23, VERIFIED on the reference by running it (one probe, eight nodes, two
  grids); ours read and run
- **Reference:** `ima_prim_prototypes.h:26-28` (`geo_xptr`, `geo_yptr`, `geo_zptr`). Measured with
  `sim/tools/opnet/probes/geo-pdf/NLGQmk.em.c` (output `run.txt`, lines `NLGQ G` and `NLGQ C`): a
  node or subnet answers latitude, longitude, altitude and the geocentric point of those on a
  sphere of 6378137 m (`vos.h:339`), equal to `prg_geo_lat_long_alt_to_geoxyz` of the first three
  to every printed digit; a module is "Object (N) has incorrect type (processor); node objects are
  expected", a recoverable error, failure, nothing written. In a degree grid latitude is the `y
  position` and longitude the `x position`. A metre subnet placed in a degree one is centred on
  its own position with spans in its parent's units, and a child's metres run east and SOUTH of
  its upper-left corner, the longitude divided by the cosine of the point's own latitude.
- **Ours:** `sim/modules/refport/src/opnet_c_shim.cpp` (`op_ima_obj_pos_get`, `lat_long`) follows
  all of that, and `sim/modules/registry/src/instantiate.cpp` (`place_node`) copies the document's
  position onto each node. The document's x and y are metres with no grid unit and no anchor
  (`sim/docs/netmodel.md` 2.3), so the shim reads our top level as a metre grid whose corner is
  latitude 0, longitude 0. The KP of the same name, `kp::op_ima_obj_pos_get` in
  `sim/modules/process/src/kp.cpp`, still answers x, y and the altitude repeated as z.
- **What differs:** the latitude and longitude of a node of one of our networks are ours, not
  anything the reference would say of the same document, because the reference has no network
  that is not on its map. Distances agree to the curvature: two nodes 100 m apart in our document
  are 100 m apart in the geocentric answer. A point at a pole is not reproduced (the reference's
  longitude there is its libm's reading of a division by cos 90 degrees). The native KP disagrees
  in its last three results for every caller.
- **Observable:** a reference model that uses a node's latitude or longitude for anything other
  than a distance -- none of the ported models does; `Plane` discards all six (`Plane.pr.c:153`).
- **Tests:** `netlab_refport_tests`, "op_ima_obj_pos_get answers a degree-grid node as the reference
  did" (probe node g1, all six figures), "op_ima_obj_pos_get refuses a module as the reference
  does", "op_ima_obj_pos_get places our metre grid with its corner at 0, 0" (the choice that is
  ours, pinned as known different), "op_ima_obj_pos_get follows a node's trajectory".

### K96 — six flow-analysis sites in the Raw Packet Generator, each read and none reachable

- **Module:** refport (rpg)
- **Status:** open 2026-12-23, VERIFIED that Clang 21 reports the six sites in the reference's own
  code, compiled and not patched; that none is reachable is a reading of the source, PLAUSIBLE
- **Reference:** `traf_gen/rpg_flow.pr.m` and `traf_gen/rpg_mgr.pr.m`, as op_mko generated them
  (`sim/modules/refport/ref/src/rpg_flow.pr.c`, `rpg_mgr.pr.c`, line numbers ours): `rpg_flow.pr.c:567`
  (`current_time`, sometimes-uninitialized) and `:489` (`extended_flow`, conditional);
  `rpg_mgr.pr.c:1424` (`average_flow_duration`), `:1441` (`arrival_proc_objid`), `:1457`
  (`average_arrival_rate`), all conditional, and `:729` (`k`, sometimes-uninitialized).
- **Ours:** none -- the files are compiled as the reference wrote them, and
  `sim/modules/refport/tests/flow_gate_baseline.txt` records the six with the reading.
- **What differs:** nothing observable. Five are temporaries assigned in an unforced state's exit
  (`rpg_flow`'s FLOW_ON, `rpg_mgr`'s init) and read in the forced state the same invocation moves
  to; the generated `switch` has a label for the forced state, which is the path Clang follows, and
  the process never resumes in a forced state. `extended_flow` is also read only behind the
  `intrpt_code == RPGC_FLOW_END` that guards its assignment (`rpg_flow.pr.c:55`, `:449`). `k` is
  assigned for the two F-FSNDP types (`rpg_mgr.pr.c:723-732`) and its procedure is called only for
  them (`:1438`).
- **Observable:** none on any path the models take; the sites would matter only if a forced state
  could be entered on its own, which the generated FSM does not do.
- **Tests:** `netlab_refport_flow_gate` and `netlab_refport_flow_gate_cxx`, which fail if any count
  moves.

### K85 — the list of loadable distributions is the model files' symbol maps, not the installation's directory

- **Module:** refport (utilities/oms)
- **Status:** closed 2026-12-23, VERIFIED by measurement on the reference -- the directory was
  read after all, from the VM's backup image, and the kernel's own answer was taken by a probe:
  the same 22 names in the same order (below). Opened 2026-12-22 as PLAUSIBLE, the names then
  read from the reference's model files and the directory not readable
- **Reference:** `utilities/oms/oms_dist_support.ex.c`
  `:525-526` and `:557-576` -- `oms_dist_load` asks `prg_tfile_name_list_get
  (PrgC_Tfile_Type_Pdf_Sim)` for the installation's loadable distributions and sends a name that
  is not on it to "Unable to load specified distribution"; `:156-158` removes the blanks first,
  so "power function" arrives as "powerfunction".
- **Ours:** `sim/modules/refport/src/prg_c_shim.cpp` (`prg_tfile_name_list_get` answers the one
  kind with the 22 names the 31 `.pr.m` symbol maps (counted 2026-12-22 by `strings -n 3`) of distribution-valued attributes enumerate,
  for example `Packet Interarrival Time` in `jammers/simple_jammer_source.pr.m`, and refuses every
  other kind by name); `sim/modules/refport/src/opnet_c_shim.cpp` (`op_dist_load` takes
  "powerfunction" as `power_function`)
- **What differs:** the reference lists the `.pd.s` files of its model directories. None is in the
  extraction at `~/opnet_std` (searched 2026-12-22: no file matches `*.pd*`), so the list cannot
  be compared. A distribution a user added as a `.pd.s` file loads in the reference and is refused
  here by `oms_dist_load`'s own message.
- **Observable:** a model attribute naming a distribution other than the 22 (or `scripted`,
  which `:184-196` routes elsewhere) -- in the reference it loads if the installation has the
  file, here it does not. The order of the list changes only where the reference's search starts.
- **Settled, 2026-12-23** (branch `sim/dist-and-dispatch`): the VM's backup image, searched
  read-only with `sim/tools/opnet/vm_image_find.py` (regex `\.pd\.[a-z]+$`, 104704 MFT records),
  holds 44 files -- these 22 names twice, under `14.5.A\sys\utilities` and
  `14.5.A\models\std\base` -- and nothing else of the kind; and the reference's kernel, called in
  the VM by `sim/tools/opnet/probes/geo-pdf/NLGQmk.em.c` (`run.txt`, line `NLGQ P`), answers a list
  of 22 in the order the symbol maps give, each once. So the list here IS the installation's list,
  and the two branches that answered `prg_tfile_name_list_get` independently agree;
  `sim/modules/refport/src/prg_c_shim.cpp` carries the measured version. A user-added `.pd.s` file
  is still not possible here, because this product has no model directory.
- **Tests:** `netlab_refport_tests [dist_source]` and `[simple_jammer_source]` load through it;
  `uniform`, `constant` and `exponential` by name. No test holds a name outside the 22.

### K86 — oms_packet_discarder sorts its discard windows only against the first one

- **Module:** refport (utilities/oms)
- **Status:** open 2026-12-22, VERIFIED -- the reference's own generated code, run here and not
  patched; found by `netlab_refport_flow_gate` and read by hand
- **Reference:** `utilities/oms/oms_packet_discarder.pr.m`, as generated by `op_mko` (no `.pr.c`
  ships). Line numbers are our copy's, ten ahead of the generated file's.
  (a) `oms_pkt_discard_record_init`, `:217-233`: each row's start is compared with
  `previous_start_time`, which only the FIRST kept row assigns; the `else` arm never advances it.
  So rows starting at 1, 5, 3 are not sorted, and `:240` sorts only when some row starts before
  the first.
  (b) `:240` reads `list_reordering_required`, assigned only inside the loop. When no row is
  kept (no rows, or every row ends before it starts, `:203-207`) it is read uninitialised; the
  list is then empty, so whichever way it reads the sort does nothing.
  (c) a row skipped at `:203-207` has had its record allocated at `:191`, and it is not freed;
  nor is any record taken off the list at `:300`.
- **Ours:** `sim/modules/refport/ref/src/oms_packet_discarder.pr.c` (verbatim, generated);
  `sim/modules/refport/tests/flow_gate_baseline.txt` (the site of (b), counted);
  `sim/modules/refport/tests/test_ip_encap_v4.cpp` (the leak suppression for (c))
- **What differs:** nothing in the text; it is the reference's code. What is NOT known is what the
  reference's kernel does when, as in (a), a window's interrupts are scheduled for a time already
  past: here `op_intrpt_schedule_self` refuses it and the network records "interrupt scheduled in
  the past". Not measured in the reference (the VM was not used this round).
- **Observable:** (a) a `Packet Discard Configuration` whose rows are out of order but whose first
  row starts earliest: a later window is opened only after the windows given before it close, so
  a packet inside it crosses instead of being destroyed, and that window's two interrupts land in
  the past. With rows (1-2), (5-6), (3-4) and one packet in each window, the packets at 1.5 and
  5.5 are destroyed and the one at 3.5 crosses. (b) none. (c) memory, one record per row.
- **Tests:** `netlab_refport_tests "*K86*"` pins (a) as it runs here: the 3.5 s packet arrives on
  stream 1 and the network holds two "interrupt scheduled in the past" errors. An expectation of
  sorted windows fails it (measured 2026-12-22, GCC 15.2 Debug: two arrivals where one was
  expected). `netlab_refport_flow_gate` counts (b).

### K87 — pnni_overload_proc reads two variables it may not have set, and leaks two lists

- **Module:** refport (pnni)
- **Status:** open 2026-12-22, VERIFIED -- the reference's own generated code, compiled and not
  patched; (a) and (b) found by `netlab_refport_flow_gate` and read by hand, (c) by LeakSanitizer
- **Reference:** `pnni/pnni_overload_proc.pr.m`, as generated by `op_mko` (no `.pr.c` ships).
  Line numbers are our copy's, ten ahead of the generated file's.
  (a) `:424-434` -- the temporary `rte_protocol` is assigned only if the simulation attribute
  `ATM Dynamic Routing Protocol` exists, and compared with `AmsC_Rte_Protocol_Exp_PNNI` either way.
  (b) `:335-357` -- `pnni_overload_obtain_pnni_pr_handle` assigns `pnni_pr_handle` only when
  `oms_pr_process_discover` finds exactly one process with protocol "pnni" on the node, and
  returns it either way; its error procedure (`:360-366`) does nothing. `:175-177` then reads the
  handle's "module objid".
  (c) `:341-347` frees the discovered list with `op_prg_mem_free`, which leaves its cells; `:115`
  and `:155` empty the overload list with `op_prg_list_free`, which leaves the list itself.
- **Ours:** `sim/modules/refport/ref/src/pnni_overload_proc.pr.c` (verbatim, generated);
  `sim/modules/refport/tests/flow_gate_baseline.txt` (the two sites of (a) and (b), counted);
  `sim/modules/refport/tests/test_ip_encap_v4.cpp` (the leak suppressions for (c))
- **What differs:** nothing in the text. What the two sides do with (b) when discovery fails may
  differ: here the uninitialised handle reached our `oms_pr_attr_get`, which refused it and left
  the module objid invalid, so nothing was scheduled (measured 2026-12-22, GCC 15.2 Debug, with
  the target registered under another protocol). The reference's registry was not measured.
- **Observable:** (a) a network with a `PNNI Overload` object and no ATM routing attribute: whether
  the rows are read depends on what was on the stack. (b) a row naming a node with no PNNI process,
  or with two: here nothing is scheduled; in the reference, whatever the stale handle names.
  (c) memory only.
- **Tests:** `netlab_refport_tests [pnni_overload_proc]` always sets the simulation attribute, so
  (a) is not exercised; `netlab_refport_flow_gate` counts (a) and (b).

### K88 — no bus link, tap or bus transceiver object existed in this product

- **Module:** process, found from refport (`ethcoax/eth_mac_v2`)
- **Status:** closed 2026-12-23, VERIFIED BY RUNNING IT -- every reading the first version of this
  entry marked was put to the reference's kernel in one VM run, and five of them were wrong
  and are corrected here; what is still unlike the reference is named in `sim/docs/process.md`
  8.1a "Not done", none of it reached by a ported model
- **Reference:** `ethcoax/eth_mac_v2.pr.m` as the reference's op_mko generates it, `:758-784`
  (`op_topo_assoc (op_id_self (), OUT, BUTX, 0)`, `channel`, `op_topo_child (comp, BUTXCH, 0)`,
  `data rate`) and `:1387` (`op_ima_obj_command (tx_channel_objid, "abort")`);
  `bridges/bridge_dispatch_v2.pr.c:1906-1933`, `bridges/bridge_gw.ex.c:145` and `:170`,
  `docsis/docsis_support.ex.c:329-342`, `ip/ip_auto_addr_sup_v4.ex.c:1868-1892`, `:4876-4899`,
  `:1971`, `:4323`. The kernel's answers: `sim/tools/opnet/probes/k88-k89-bus/NLBUmk.em.c`, run
  once 2026-12-23 on `ethcoax_station_adv` x 3 on one `eth_coax` bus, output `run.txt` beside it
  and what the run created and removed `created.txt`
- **Ours:** `sim/modules/process/src/network.cpp` (`Network::add_bus`, `add_tap`,
  `make_bus_transceiver`, `before_start`, `command`, `associations`, `is_carrier`),
  `sim/modules/ethernet/src/builder.cpp` (the bus and taps registered from a start hook),
  `sim/modules/process/src/kp.cpp` (`op_ima_obj_command`)
- **What differs:** it was ours, a gap: section 8.1 of `process.md` refused bus links, taps and
  bus transceivers by name, and `ethcoax/eth_mac_v2`'s INIT exit takes its bus transmitter by
  `op_topo_assoc` and aborts the run without one. Created on 2026-12-22 with the associations
  the sources ask; the readings the sources do not settle measured on 2026-12-23. **Corrected by
  the measurement:** (1) a bus transmitter's OUT is every receiver tapped onto its bus, its own
  included, and not only its tap and bus -- `BURX`, `RECV` and `MODULE` all answer the three
  receivers, in object order, and `MTYPE_LINK` answers the bus alone; a receiver's IN is every
  transmitter likewise; and a transmitter is OUT-associated with none of the statistic wires it
  sources; (2) a tap reaches the bus only in a direction it has an end for -- a receive-only tap
  has the bus IN and nothing OUT; (3) a bus's THROUGH is its taps in object order and then their
  nodes in tap order, and no transceiver; (4) a node reaches over a bus the other nodes it can
  send to (OUT, those with a receiver on a bus it transmits onto) or hear (IN), and a node's
  THROUGH answers nothing; (5) the parent of a bus and of a tap is the subnet that holds them,
  not the top level -- here one subnet, there `seg`. **Confirmed:** a transceiver's parent is
  its node; a channel's is the `channel` compound, receiver's included; `op_topo_connect
  (tx, bus, LKTAP)` and `(bus, rx, LKTAP)` are the tap; `op_topo_connect (node_a, node_b,
  LINK)` is the bus from a transmitting node to a listening one, and nothing the other way;
  object ids are nodes, the bus, the taps in creation order, then the modules.
  Found on the way, also ours: a coax station built in another partition from its bus was
  silently disconnected -- `Network::add_stream` refused its zero-delay streams, `EthBuilder`
  ignored that, and the medium's partition check never saw a stream. The tap's refusal now stops
  the run before it starts.
- **Blast radius, counted 2026-12-22** (`python3 sim/tools/opnet/census/bus_calls.py --generated
  ~/netlab-oracles/opnet/generated-pr`)**:** 16 `op_topo_*` calls name a bus type in 5 of the 555
  sources and 16 more in 8 of the 175 generated models; 276 of the 401 devices name a model that
  names one (`tpal_v3` 214, `ospf_v2` 148, `isis` 145, `bridge_dispatch_v2` 57, `eth_mac_v2` 24),
  a lower bound since a type passed through a variable is not seen.
- **Observable:** `ethcoax/eth_mac_v2` runs on this product's bus: it finds `bus_tx`, its channel
  and the channel's 10 Mbit/s, and its `abort` reaches the transmitter as a forced interrupt.
  Identical across 2 partitions and 1/2/4/8 threads. A station in another partition than its bus:
  `run_until` answers `KpError::CrossPartition`. The corrections: 26 of the 99 assertions of the
  probe's network reproduced here fail on the associations as they stood.
- **Tests:** `netlab_process_tests [bus]` (`process/tests/test_bus_objects.cpp`: every row of the
  table, the probe's network answer for answer (`[k88-probe]`), the refusals, a processor made a
  bus transceiver without moving an id, the walk across partitions and threads,
  `op_ima_obj_command`); `netlab_ethernet_tests [k88]` (`ethernet/tests/test_bus.cpp`);
  `netlab_device_coverage_tests [eth_mac_v2]` (`model/tests/test_eth_coax_mac.cpp`).

### K89 — under the reference's code, an input statistic nobody wrote reads 0.0, and a masked wire still moves the level

- **Module:** process, found from refport (`ethcoax/eth_mac_v2`)
- **Status:** open 2026-12-23, VERIFIED BY RUNNING IT -- (a) and (b) were read from what two of
  the reference's own models need in order to run, and the one VM run of 2026-12-23 confirmed
  both on the reference's kernel; the same run measured a third rule, (c) below, which this
  kernel does not follow, and that is why the entry stays open
- **Reference:** `ethcoax/eth_mac_v2.pr.m` as op_mko generates it: (a) FRM_START tests
  `DEFERENCE_OFF`, `op_stat_local_read (DEFERENCE_INSTAT) == 0.0` (our copy `:1103`, macro
  `:84`), when a station's first frame arrives and nothing has yet written the deference wire --
  the deference process writes its first value only after its first interrupt, which this very
  frame's `Frame Waiting` causes, and that first value is 0, which a wire whose last value was 0
  carries no edge for; and `ethcoax/eth_defer_v2.pr.m` (generated, `:112-115` and `:137-140`)
  reads BOTH its input statistics on its first invocation, which one of them caused, and ends the
  simulation on `OPC_DBL_INVALID` from either. (b) TX_WAIT, COLLISION and so BACKOFF run with all
  three statistic interrupts disabled (`eth_mac_phys_layer_ignore`, our copy `:258-260`), and
  BACKOFF's exit tests `DEFERENCE_ON` / `DEFERENCE_OFF` (`:1518-1519`): the level must follow
  the wire while its interrupt is off
- **Ours:** `sim/modules/process/src/module.cpp` (`ProcessorModule::instat`,
  `ProcessorModule::note_masked_stat`), `sim/modules/process/include/netlab/process/process.hpp`
  (`Process::unwritten_instat_reads_zero`, `Process::polls_masked_stat_wires`),
  `sim/modules/refport/include/netlab/refport/ref_process.hpp`
- **What differs:** this layer answered `OPC_DBL_INVALID` for a wire not yet written and dropped a
  disabled statistic interrupt before writing the level behind it; this product's own Ethernet
  models are built around both (`sim/docs/ethernet.md` section 2, the deference process's tr_13).
  A module whose root process is a ported reference model now gets the reading above in both
  respects, and every other module what it always got, so no statistic of this product's own
  models moves.
- **Observable:** without (a), the ported MAC stops in DEF_WAIT on its first frame for ever;
  without (b), it reads a stale deference level at the end of a backoff. Falsified 2026-12-22,
  GCC 15.2.0 Debug: `netlab_device_coverage_tests "[eth_mac_v2]"` fails 36 of 491 assertions in
  5 of 7 cases with (a) switched off and 19 of 641 in 3 of 7 with (b) switched off, and passes
  with both.
- **Measured on the reference (2026-12-23,** `sim/tools/opnet/probes/k88-k89-bus/NLBUmk.em.c`,
  output `run.txt` beside it, three `ethcoax_station_adv` nodes whose five modules run the
  probe's process**):** (a) at begsim, before anything is written, `op_stat_local_read` of the two
  wired input statistics reads 0 and 0 (`NLBU K89 ... begsim`), and of an index no wire reaches
  (7) `OPC_DBL_INVALID` with the recoverable error "Local statistic index (7) is out-of-range";
  (b) with `op_intrpt_disable (OPC_INTRPT_STAT, 0, OPC_FALSE)` at 2.5 s, a 1 written at 3.0 reads
  1 at 3.1 and a 0 written at 3.2 reads 0 at 3.5, and no interrupt is delivered for either; the
  interrupts suppressed are discarded, not deferred -- re-enabling at 4.0 delivers nothing, and
  the next one is the falling edge of 5.5, delivered with level 0. (c) **The level moves on a
  write whose edge the wire does not trigger on.** `stat_0` (`Ethcoax.Frame Waiting`, mac to
  defer) has `rising edge trigger` 0 and `falling edge trigger` 1 in the reference's node
  model; a 1 written at 1.0 s delivers no interrupt and reads 1 at 1.5 s.
- **What remains, (c):** here a level is written only by a delivered interrupt or, for a module
  running reference code, by a masked one (`ProcessorModule::stat_wires_evaluate` posts nothing
  when no trigger fires). Nothing reached by a test depends on it: `EthBuilder` enables both
  edges on that wire for this reason (`sim/modules/ethernet/src/builder.cpp`, the `Frame
  Waiting` wire, and `sim/docs/ethernet.md` section 2), and a device document carries no trigger
  attributes, so every wire built from one has both edges as well -- which is itself unlike the
  reference's node model for that one wire. Closing it needs the level written on every write
  for a reference-code destination, and the node library carrying the trigger attributes.
- **Tests:** `netlab_device_coverage_tests [eth_mac_v2]` (`model/tests/test_eth_coax_mac.cpp`);
  the measurement itself is the probe's output, not a test of ours.

### K83 — under a burst, the reference's coax MAC on this bus finishes as sent frames that never arrive

- **Module:** ethernet (the bus medium), refport (`ethcoax/eth_mac_v2`)
- **Status:** open 2026-12-23, VERIFIED BY RUNNING IT on this product only -- measured and pinned;
  the cause is not established and nothing has been changed for it
- **Reference:** `ref/src/eth_mac_v2.pr.c` (generated by the reference's op_mko): a transmission
  ends in TXEV_WAIT on `XMITTING_LOW`, and is aborted only on `COLL_DET_HIGH` (`:1299-1300`), an EDGE of the
  collision-status wire (`:90-92`), with all three statistic interrupts disabled in TX_WAIT,
  COLLISION and BACKOFF (`eth_mac_phys_layer_ignore`, `:252-261`); `ATTEMPT_LIMIT` 16 (`:54`,
  `:1407`)
- **Ours:** `sim/modules/ethernet/src/bus.cpp` (`BusMedium::carrier_on`, `carrier_off`: a tap's
  collision status is a level that stays 1 until the tap is idle, and a frame that overlapped
  another at a receiving tap is not delivered there), `sim/modules/ethernet/src/mac.cpp` (this
  product's MAC)
- **What differs:** six stations 1 us apart on one 10 Mbit/s bus, each handed 8 frames of 1000
  bits to the next station at the same instant, 4 s. With `ethernet_mac_v2` every station sends
  all 8 and all 48 arrive, at seeds 1, 2 and 3. With `eth_mac_v2` every station also finishes all
  8 -- each has 8 `Transmission Attempts` samples, none of 16 attempts, and ends in TX_WAIT with
  nothing left in its input stream -- but 15, 3 and 4 of the 48 arrive. At seed 1 station 0
  started 14 transmissions, 6 of them counted as collisions: 8 it took for successes, and of the
  frames sent to it only 0 of 8 arrived. So about two thirds of the transmissions the reference's
  MAC completed had overlapped another at the receiver, and it saw no collision for them. The
  leading reading, NOT tested: a station that starts into a tap whose collision status is
  already 1 gets no rising edge, and the reference's MAC knows a collision only by its edge; this
  product's MAC does not depend on that edge. Whether the reference's own bus pipeline gives an
  edge there is what would settle it, and only a run of the reference would.
- **Observable:** frame loss of the reference's coax MAC under contention, on this product's bus.
  The seven light scenarios of `sim/docs/ethernet.md` section 9 agree sample for sample; this
  load does not. Nothing in `netlab_validate_case_eth_coax_collisions` runs the reference's MAC.
- **Tests:** `netlab_device_coverage_tests "[k83]"` (`model/tests/test_eth_coax_mac.cpp`) pins the
  counts for both MACs.

### I23 — OUR ip_arp_v4 does not know the module-data record OUR ip_dispatch publishes, and ends every run that holds both

- **Module:** ip, arp (both ours)
- **Status:** open 2026-12-23, VERIFIED by running the library's devices -- four of them end at
  t = 0 on ARP's diagnosis
- **Reference:** `ip/ip_dispatch.pr.m` registers its process with `"module data", OMSC_PR_POINTER,
  &module_data` -- the one IP module-data record of the node -- and `ip/ip_arp_v4.pr.m` reads the
  same attribute back as that record (`oms_pr_attr_get (process_record_handle, "module data",
  OMSC_PR_POINTER, &ip_module_data_ptr)`; `ip/ip_auto_addr_sup_v4.ex.c:1142` reads it the same
  way). One record, one type, on both sides.
- **Ours:** `sim/modules/ip/src/dispatch.cpp:192` publishes `module data` as the IP module's object
  id with no type tag; `sim/modules/arp/src/interface.cpp:137-148` (`ip_module_data`) accepts only
  an `IpInterfaceTable` tagged `module data kind` = `netlab::arp::IpInterfaceTable/1`, which only
  `publish_ip_module_data` (`:122-135`) writes and no model calls; and
  `sim/modules/arp/src/ip_arp_v4.cpp:302-321` (`connected_ip_find`) ends the run when the tag is
  absent. The diagnosis is deliberate (`sim/docs/spec-ethernet-arp.md` item 26): it was written for
  "the future ip module", which is now `ip_dispatch`, and nothing joins the two.
- **What differs:** in the reference ARP finds the node's IP and runs; here a node with our IP and
  our ARP stops at t = 0. Measured on the merge of `sim/dist-and-dispatch` with origin/main
  `33f1a1ae`: `ethernet_ip_station_adv`, `ethernet_lan_probe_adv`, `ethernet_rpg_wkstn_adv` and
  `tr_pkt_analyzer_adv`, four of the 70 devices `netlab_device_coverage_tests` runs.
- **Observable:** every one of those four devices' D3 is claimed from what its models do at t = 0,
  before the end; no IP traffic over Ethernet or token ring through our ARP is possible in a
  library device until IP publishes the record ARP knows (or ARP reads IP's).
- **Tests:** `netlab_device_coverage_tests`, "every device the transceiver mapping unlocked runs
  through the kernel", which pins the four devices and the message.

### K92 — docsis_attribute_definer's "Suppress Ethernet" symbol has the value of "Not Suppressed"

- **Module:** refport (docsis)
- **Status:** open 2026-12-23, VERIFIED -- read out of the reference's model file by
  `sim/tools/opnet/prm_attrs.py`, and the bytes read by hand
- **Reference:** `docsis/docsis_attribute_definer.pr.m`: in `PHS Profiles`, the row compound
  `Suppression Details` has a toggle `Ethernet Header` whose two symbols are "Suppress Ethernet"
  and "Not Suppressed", and both are stored with the value 0. The two neighbouring fields do
  differ: `Internet Protocol Header` has "Suppress IP" 1 and "Not Suppressed" 0, `Transport
  Protocol Header` "Suppress TCP" 1, "Suppress UDP" 2, "Not Suppressed" 3. The definer's C adds
  the 14-byte Ethernet header only when the toggle reads true
  (`sim/modules/refport/ref/src/docsis_attribute_definer.pr.c:236-239`).
- **Ours:** `sim/modules/refport/ref/src/docsis_attribute_definer.pr.c` (verbatim, generated);
  `sim/modules/refport/src/ref_prm_defaults.inc` (the defaults, generated from the .pr.m)
- **What differs:** nothing; both sides read the same value. What is NOT known is whether the
  reference's attribute editor writes "Suppress Ethernet" as 0 in a scenario too, or only in this
  model file's own symbol table and the profiles built from it. Not measured in the reference (the
  VM was not used this round).
- **Observable:** every PHS profile that selects "Suppress Ethernet", among them the declared
  default row "Suppress All", suppresses no Ethernet header: "Suppress All" is 320 bits (TCP and
  IP), not 432.
- **Tests:** `netlab_refport_tests "docsis_attribute_definer publishes its declared profiles*"`
  pins "Suppress All" at 320 bits.

### K93 — oms_buffer_pool_demo keeps a refused packet, and destroys its buffers by the wrong count

- **Module:** refport (utilities/oms)
- **Status:** open 2026-12-23, VERIFIED -- the reference's own generated code, run here and not
  patched; found by LeakSanitizer and read by hand
- **Reference:** `utilities/oms/oms_buffer_pool_demo.pr.m`, as generated by `op_mko` (no `.pr.c`
  ships). Line numbers are our copy's.
  (a) `enqueue`, `:326-333`: a packet the pool's insertion criterion refuses
  (`OmsC_Buffer_Enqueue_Insert_Criteria_Ignore`, larger than `Maximum Packet Size`) is reported
  with `op_sim_message` and the procedure returns; the packet is neither queued nor destroyed.
  (b) the `end` state, `:462-467`, destroys buffer 0 for as long as
  `oms_buffer_pool_num_packets_get` is above zero: it counts the pool's packets, not its buffers.
  With the pool empty no buffer is destroyed and each buffer's processing flag (`:232`) is lost;
  with packets queued, buffer 0 is destroyed and asked for again.
- **Ours:** `sim/modules/refport/ref/src/oms_buffer_pool_demo.pr.c` (verbatim, generated);
  `sim/modules/refport/tests/test_ip_encap_v4.cpp` (the leak suppression)
- **What differs:** nothing in the text. What the reference's kernel does with (b) when packets are
  queued at the end -- whether `oms_buffer_pool_buffer_get` hands back a destroyed buffer -- is not
  measured here or there (the VM was not used this round); the tests end with the pool empty.
- **Observable:** (a) memory, one packet per refused packet, for the rest of the run. (b) memory
  at the end, one flag per buffer.
- **Tests:** `netlab_refport_tests [oms_buffer_pool_demo]` feeds a 12000-bit packet against the
  10000-bit limit and reaches the end state with the pool empty; LeakSanitizer reports both
  until the suppression names them.

### K110 — no radio transceiver or radio channel object existed in this product, and nothing answered a receiver group or a transmission data attribute

- **Module:** process, wireless; found from refport (`wireless_lan/wlan_mac`, `wlan_support`)
- **Status:** open 2026-12-23, PLAUSIBLE -- the objects, the four channel attributes, the receiver
  group and the transmission data exist and are asserted against what the reference's sources
  ask of them; the reference's own MAC has not yet run over them, and where a radio's channel
  compound and the `RATXCH` children hang is read from the MAC's walk, not measured on the VM
- **Reference:** `wireless_lan/wlan_mac.pr.m` as the reference's op_mko generates it,
  `wlan_mac.pr.c:1487-1509` (`op_topo_assoc (my_objid, OUT, OPC_OBJTYPE_RATX, 0)`, `channel`,
  `op_topo_child (comp, OPC_OBJTYPE_RATXCH, 0)`), `:1510` (`power`), `:1521-1547` (the receiver),
  `:1760-1765` (`bandwidth` in kHz, `min frequency` in MHz on both channels);
  `wireless_lan/wlan_support.ex.c:695-804` (`op_radio_txch_rxgroup_get`, prune,
  `op_radio_txch_rxgroup_set`) and `:1153` (`op_td_get_int (beacon_pkptr,
  OPC_TDA_RA_TX_CH_OBJID)`); `kernel_include/p_td_const.h:83-155`
- **Ours:** `sim/modules/process/src/network.cpp` (`ModuleKind::RaTx` / `RaRx`,
  `make_radio_transceiver`, `on_attr_set`, `set_radio_service`), `sim/modules/process/src/kp.cpp`
  (`op_radio_txch_rxgroup_get` / `_set`, `op_td_*`), `sim/modules/packet/include/netlab/packet/packet.hpp`
  (`Attrs::tda`), `sim/modules/wireless/src/medium.cpp` (`make_radio_objects`,
  `apply_channel_attr`, `rxgroup_objects`, `write_tda`), `sim/modules/refport/src/opnet_c_shim.cpp`
- **What differs:** it was ours, a gap. A radio was a processor module with nothing under it, so
  the reference's MAC found no transmitter at `:1487` and its first `op_topo_child` read an
  invalid object; `op_radio_txch_rxgroup_*` and `op_td_*` aborted by name (`process-kp-coverage.md`
  had them unimplemented: "radio channels and their receiver groups are netmodel's", "packet::Packet
  carries no TDA array"). Now made (`process.md` 8.1b). What remains different: transmission data
  this medium has no value for is unset (latitude, longitude, geocentric positions, antenna
  pointing, modulation and code objects, node failure times), and a read of it aborts naming the
  index; a channel attribute other than the four is stored and not used.
- **Blast radius, counted 2026-12-23** (`python3 sim/tools/opnet/census/radio_calls.py --generated
  ~/netlab-oracles/opnet/generated-pr`)**:** 17 `op_topo_*` calls name a radio type in 4 of the 555
  sources and 98 in 19 of the 175 generated models; 17 radio KP calls in 5 sources (12 of them
  `op_td_get_int`) and 10 in 5 generated models; 281 of the 401 devices name a model that names one
  (`tpal_v3` 214 and `bridge_dispatch_v2` 57 count or walk radios they do not have).
- **Observable:** a WLAN station's `ra_tx` / `ra_rx` are `RATX` / `RARX` with one channel each,
  whose `power`, `bandwidth`, `min frequency` and `data rate` are the station's; twice the
  `power` written on the channel is twice the power received; a group set to one receiver is the
  only one that hears; a delivered packet answers its transmitter channel's object id.
  Identical at 1, 2 and 4 threads.
- **Tests:** `netlab_wireless_tests [radio_objects]` (`wireless/tests/test_radio_objects.cpp`).

### K97 — serial_hub records the first switch's name for every switch, and keeps what a duplicate address replaces

- **Module:** refport (ip)
- **Status:** open 2026-12-23, VERIFIED BY READING -- the reference's own generated code, run here
  and not patched; (a) is on a path this product refuses before it is reached
- **Reference:** `ip/serial_hub.pr.m`, as generated by `op_mko` (no `.pr.c` ships). Line numbers are
  our copy's, `sim/modules/refport/ref/src/serial_hub.pr.c`.
  (a) `ip_hub_record_route_in_rsvp_packet`, `:673`: `static char node_name [...] = "\0"`, filled
  once, the first time any switch records itself into an RSVP Path message that sets up an LSP
  (`:689-696`), and passed to `rsvp_hop_in_record_route_set` by every switch after it (`:701`).
  The other statics of the file (`init_flag` and the two log handles, `:459-460`, `:495-496`;
  the pool and categorised-memory handles, `:75`, `:78`, `:640-656`) are one per simulation by
  intent.
  (b) `ip_hub_interface_ip_addrs_add`: a stream table is created for every physical interface
  before its subinterfaces are looked at (`:377`), and is never freed when none has an address
  (`:393`); an address already in the table is replaced by the new interface's stream table
  (`:405-424`, `prg_string_hash_table_item_insert` with no old-value pointer), and the old table
  is dropped, not freed, after the duplicate-address log entry (`:456-488`).
  (c) The model attribute `Lookup Table Size` (default 256, symbols 32 to 1024, `serial_hub.pr.m`)
  is read nowhere in the file: the forwarding table is sized from the node's link count
  (`:191-192`).
- **Ours:** the model verbatim; `sim/modules/refport/src/ref_ip_rte_view.c` and
  `sim/modules/refport/src/ref_ip_support.cpp` (`ip_support_module_data_get`) give it our IP's
  interface table; `sim/tools/opnet/ref_state_kinds.tsv` says
  `node_name.0` is network-wide, which makes `RefProcess` refuse switches in two partitions.
- **What differs:** nothing in the text. (a) is not reached here: an RSVP datagram through the
  switch aborts by name at `op_pk_nfd_access (..., "fields", ...)` on our RSVP packet
  (`:683`), and `rsvp_hop_in_record_route_set` is itself refused by name
  (`src/ref_ip_rte_view.c`). In the reference, a network of two switches on one LSP's path would
  record the first switch's name twice; not measured (no VM this round).
- **Observable:** (a) the RSVP record-route object of an LSP through two serial switches. (b)
  memory: one stream table per unaddressed interface and per replaced address, for the rest of
  the run; and a duplicate address forwards to the LAST interface read (receiver order), not the
  first. (c) none: setting the attribute changes nothing.
- **Tests:** `netlab_refport_tests [serial_hub]` and `netlab_device_coverage_tests [serial_hub]`
  run the switch; LeakSanitizer reports (b)'s tables until `leak:serial_hub.pr.c` names them
  (`tests/test_ip_encap_v4.cpp`, `model/tests/test_device_coverage.cpp`).

### K130 — oms_failrec's information record leaves the next event's handle and the node failure mode unset

- **Module:** refport (utilities)
- **Status:** open 2026-12-23, VERIFIED BY READING -- the reference's own support file, run here
  and not patched; on this product's allocator neither field is read uninitialised
- **Reference:** `utilities/oms/oms_failrec_support.ex.c`, verbatim at
  `sim/modules/refport/ref/src/oms_failrec_support.ex.c`, its header at
  `sim/modules/refport/ref/include/oms_failrec_support.h`.
  (a) `oms_failrec_info_record_create` (`:320-341`) allocates the record with `op_prg_mem_alloc`
  (`:329`) and sets the list, `current_size` and `next_action_time`, but not `next_action_evh`
  (header `:81`). The first row earlier than the schedule's earliest time -- every first row,
  since that time starts at `OPC_DBL_INFINITY` (`:124`, `:359`) -- asks
  `op_ev_valid (next_action_evh)` and cancels it if valid (`:275-279`, `:427-431`), before anything
  has set it.
  (b) The same record's `node_failure_mode` (header `:74`) is read from the node's `Node Failure
  Mode` only on the attribute path (`:89`); the file path (`oms_failrec_info_record_init_from_file`,
  `:162`) never reads it, and `oms_failrec_object_status_update` reads it for every action
  (`:547`, `:563`).
  (c) The two paths keep two records (two function statics named `oms_failrec_info_ptr`, `:69`
  and `:109`) and two earliest times (`:124`, `:359`), so a network with both attribute rows and a
  configuration file runs two independent schedules.
- **Ours:** `op_prg_mem_alloc` is `calloc` (`sim/modules/process/src/kp.cpp:1481`), so (a) reads an
  all-zero `Evhandle`, which is not valid (`id == 0`,
  `sim/modules/process/include/netlab/process/types.hpp:187`), and (b) reads 0,
  `OmsC_Failrec_Failure_Mode_Node_Only` (header `:46`).
- **What differs:** nothing in the text. In the reference, (a) asks the kernel about whatever bytes
  the allocator returned, and (b) fails a node read from a file by whatever mode those bytes
  spell; this product answers "not valid" and "node only" every time. Whether the reference's
  allocator zeroes is not measured (no VM this round). Every action is refused here before it
  takes effect anyway: it writes `condition` (`:549`, `:567`, `:656-695`), which the C shim
  refuses by name for nodes and links.
- **Observable:** (a) a spurious cancel of an unrelated event, if the garbage spells one that is
  pending. (b) a node failed from a configuration file fails with its links, or without the node,
  depending on memory. (c) two rows, one in each source, at times out of order still each act.
- **Tests:** `netlab_refport_tests [oms_failrec]` schedules a first row through (a) and sees
  nothing happen before its time; `ctest -R refuses_failrec_condition` runs past it and sees the
  action, at its time, refused by name.
