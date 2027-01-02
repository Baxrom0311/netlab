# Node models: reading the reference's device structure

A protocol module is only half of a device. The other half is the *node model* -- which modules a
router, switch, workstation or server contains, what process model each one runs, and how the
packet streams and statistic wires between them are indexed. A process model that is right in
every state and transition still does nothing useful in a node wired differently from the one the
reference ships.

This document records how that structure is obtained, what the 401 extracted devices contain, and
what we are missing before we can build them.

## 1. How the structure is read

The reference's node models are binary (`MIL_3_Tfile_Hdr_`), and no text converter ships with the
installation. The reference's own **External Model Access** API provides one anyway:
`Ema_Model_Code_Gen` reads any model and emits a C program that *recreates* it. Running that over
a node model yields its complete structure as source.

The driver and the extractor live outside this repository, under `~/netlab-oracles/opnet/ema/`,
because the generated program is the reference's own output and may not enter the product. What
enters the product is what the extractor prints: the module list, the process model each module
runs, the stream wiring with its source and destination indices, the statistic wires with their
source statistic, destination instat index and triggers, the transmitter and receiver channel counts, and
the number of promoted attributes. Those are structural facts of the same kind as the packet field
layouts and pipeline-stage orderings that `CONTRACT.md` already admits, and they are
re-implemented in our own code, never copied.

`tools/nd-batch.sh` runs that over a list of models, one VM job per chunk, and `tools/nd-json.py`
turns each extracted source into one staging JSON file of those facts.
`sim/tools/opnet/nodelib_import.py` is the repository's own half: it reads the staging directory
and writes `sim/modules/model/library/devices/`, one `.nlm` JSON document per model family plus
`index.tsv`, the census, and `skipped.tsv`. Measured 2026-12-20 on this machine: **1.5 to 27 s per
model** in the VM depending on the model's size, 393 models in about 35 minutes of VM time across
14 jobs of 30, and the nine that needed a second attempt in one 6 s job.

**Module order (2026-12-30, finding K192).** A document lists a node's modules in the node model's
object order, the `obj [N]` index the generated program creates each one under: `ndstruct.py`
reports it as each module's `object` (its list stays in name order, so the field is the only change
to an extract), and `nodelib_import.py` sorts by it. `device_instance.cpp` creates the modules in
the order the document lists them, and the kernel keeps creation order: one instant's begsim
interrupts go processors before queues, each kind in creation order (`Network::begsim_order`, a
stable sort), and failure interrupts go to the modules in creation order. So a library device now
takes both in the reference's order: `ethernet_station_adv` is `eth_mac_intf`,
`bursty_gen`, `sink`, `mac`, `hub_rx0`, `hub_tx0`, where it was in name order until this change.
Measured: the reordering changed the module order of 333 of the library's 401 node models, in 35
family documents, and nothing else in them: the regenerated library equals the name-ordered one
module for module once each list is sorted by name.

**Stream order (2027-01-01, finding K191).** The streams follow the same rule. `ndstruct.py`
reports each stream's `object` too (its list stays in source order), and `nodelib_import.py` lists
a node model's streams by it; an extract without it is refused by name. `device_instance.cpp`
creates the streams in the document's order, and `op_topo_assoc` answers a module's streams in
creation order, which is how the reference answers them (`ethernet_station_adv`'s `mac` takes its
input streams 3, 0, 2, 5, 4, `sim/tools/opnet/probes/node-link-fail/run.txt` :319). Measured: 352
of the 401 node models in 36 documents change the order of their streams, and nothing else in
them changes -- every module, every statistic wire and every stream's fields are as before, checked
by script on the regenerated library; `netlab_device_store` dumps the same 238,592 lines (243
devices built, 158 refused) before and after, GCC 15.2 Release at `764f6ca5` and `118623cd`.

## 1a. Statistic-wire triggers (2026-12-24, finding K115)

A statistic wire in the reference's node model stores which changes of its source statistic
interrupt the destination: an `OPC_TRIG_*` bit set (`opnet_constants.h`: rising edge 0x1, falling
edge 0x2, repeated 0x4, zero crossing 0x8, high threshold 0x10, low threshold 0x20), with a low
and a high threshold beside it. The EMA export carries them as the wire's `trigger`, `low thresh`
and `high thresh` attributes. Until this date the extractor read neither threshold (it asked for
attributes named `low bound` and `high bound`, which no wire has), the importer dropped the bit
set, and every wire built from a device document fired on both edges.

**How a wire is decoded.** `nodelib_import.py` (`wire_triggers`) turns the bit set into the six
fields of the document's `triggers` object. A threshold is live **only when its bit is set**; its
number is then kept, and otherwise the threshold is absent (`null`). The distinction matters at
zero: `wlan_station_adv`'s `rxstat` stores bits 0x30 with a low threshold of 0.0, and that 0.0 is
a live trigger, not "off" -- a disabled threshold reads `OPC_BOOLDBL_DISABLED` on the reference,
which prints as `-1e+100`. A bit no constant names, a non-integer bit set, or a live threshold with
no number is refused by name and the import exits 1. The known answers are in
`sim/tools/opnet/test_nodelib_import.py` (`check_triggers`): `ethcoax_station_adv`'s `stat_0`
(`Frame Waiting`) decodes as falling edge only, which the K88 probe printed as "rising=0
falling=1" on all three nodes (`sim/tools/opnet/probes/k88-k89-bus/run.txt`), and the WLAN
station's two wires decode as the VM probe of 2026-12-24 read them at run time
(`sim/tools/opnet/probes/statwire-triggers-wlan/begsim-node-a.txt`): `txstat` falling edge only,
`rxstat` no edge, low threshold 0.0, high threshold 3.1622776601683797e-13.

**The census of the 3039 library wires**, asserted by `netlab_model_tests [k115]`
(`tests/test_device_library.cpp`):

| bit set | meaning | wires | which |
|---|---|---|---|
| 0x3 | both edges | 1652 | |
| 0x2 | falling edge only | 1285 | `point-to-point transmitter.busy` 1092, ethcoax `Frame Waiting` and `Deference Variable` 110, `bus transmitter.busy` 55, `radio transmitter.busy` 24, `point-to-point transmitter.queue size (packets)` 2, `bus receiver.busy` 1, `radio receiver.busy` 1 |
| 0x0 | nothing | 25 | `point-to-point transmitter.queue size (bits)` into `Starburst_hub` 24, `radio receiver.received power` into `802_15_4_mac` 1 |
| 0x10 | high threshold | 55 | `bus receiver.collision status`, high threshold 1 |
| 0x30 | low and high thresholds | 22 | `radio receiver.received power`, a low threshold of 0 and a high one |

**Format.** The triggers are format minor 5 (`sim/docs/model.md`; minor 3 is the self description,
1b, and 4 the inter-node streams' attributes): a document that declares an older minor reads every
wire as both edges, and one that declares an older minor and carries other triggers is refused. A stream carrying triggers, and a non-finite threshold, are refused by
`validate`.

**Where they are honoured.** `model::instantiate_device` (`src/device_instance.cpp`, `triggers_of`)
gives every wire, the bus taps included, the document's triggers; an absent threshold becomes the
kernel's `kDisabledDouble`. `netmodel::instantiate` has no triggers on its statistic wires and
refuses a document wire whose triggers are not both edges, by name
(`sim/modules/netmodel/src/instantiate.cpp`, `[instantiate][k115]`), rather than build it wrong.

**What moved.** No census figure: the triggers change no module, model or transceiver. Behaviour
did: every device MAC that reads `transmitter.busy` is now interrupted on the falling edge only,
as on the reference, and the ethcoax MAC and deference processes see `Frame Waiting` and
`Deference Variable` falling edge only. That last needs the kernel to move a wire's level on a
write the wire does not trigger on, which the reference does (K89 (c)) and this kernel did not;
without it, two library `ethcoax_station_adv` stations on one segment deliver 41 and 32 of
the 50 frames each sends the other, and with it all 50 (`netlab_device_coverage_tests`,
`tests/test_coax_devices.cpp:317-318`; measured 2026-12-24, GCC Debug ASan/UBSan, on the merged
tree `2f4e2a08` with the three kernel files of K89 (c) put back as they were).
Measured 2026-12-24, GCC Debug ASan/UBSan, on main `0726a5b9` and on `71856fd5`: the validation
suite's 141 statistics are unchanged (`validation_moves.py`: 0 moved), and every assertion the D3
device cases held on main holds on the branch. The WLAN AP's case (`wlan_eth_bridge_adv`) is the
device-level consequence: with both edges on its `txstat` wire it takes the wire's rising edge for
the end of its beacon and acknowledges frames that collided with it, 32 ACKs instead of the 21 the
probe's triggers give (measured on `sim/wlan-devices`, the radio branch). With the library's own
triggers and no help from the test, the access point acknowledges 21
(`netlab_device_coverage_tests "[wlan_devices]"`, `tests/test_wlan_devices.cpp`).

## 1b. The self description (2026-12-23)

A node model also carries a *self description*: characteristics such as `machine type` and
`Vendor`, each stored with a comparator code and a value. `op_ima_obj_selfdesc_characteristic_get`
answers from it, and five reference sources ask (`ams_atm_layer_v3.pr.c:254`,
`bridge_dispatch_v2.pr.c:1721`, `bridge_mac_relay_entity_v2.pr.c:3133`, `ospf_lsa_v3.ex.c:294`,
`ip_dispatch.pr.c:909-916`).

**Where it is.** In the EMA export the model attribute `selfdescription` names an
`OBJ_ND_SELFDESC`, whose `selfdesc core` (`OBJ_SELFDESC_CORE`) lists `requirements`
(`OBJ_SELFDESC_REQ`), each with `characteristic`, `comparator` and `value`. The port groups
(`OBJ_ND_SELFDESC_PORTGROUP`, `interface type` and the like) are per port group and are not
carried; the call takes a node and a name, not a port. `ndstruct.py` prints the core's
requirements as `selfdesc`, `nodelib_import.py` writes them into the library as
`NodeModel.selfdesc` (format minor 3), `instantiate_device` copies them onto the node
(`process::Network::set_selfdesc`), and the KP and the refport shim read them there.

**Checked against the bytes.** In the `.nd.m` the same block is a big-endian count followed by
(length-prefixed name, u32 comparator, length-prefixed value). A scanner over all 384 `.nd.m`
files agrees with the EMA reading on 381 of the 382 models that both cover. The one
disagreement is the scanner's own: it looked only for lower-case `machine type`, and
`Mainframe_Config` says `Machine Type`. 390 library models carry a self description and 11
carry none (`zigbee_station_adv` among them). The four that carry a vendor are
`ethernet4_slip4_srp_router_adv` and `atm_ethernet4_slip4_srp_router_adv` (`Vendor`), and
`srp_station` and `srp_tos_station` (lower-case `vendor`); all four say `Cisco Systems`.

**The comparator is the type.** The stored u32 is the comparator code: `ema.h:291-296` and
`opnet_constants.h:284-289` give equals, one of, range, contains and is (0-4).
`OpT_Sim_Selfdesc_Characteristic_Type` (`p_ima_const.h:49-56`) has the first four, in the same
order. The library uses `equals` and `is`; `is` appears 326 times, mostly on `Model Attributes`
and five times on an empty `machine type`.

**What the headers do not settle, and what we do.**
- *A missing characteristic.* `ima_prim_prototypes.h:133-135` documents only the Compcode. Every
  caller reads the buffers only after SUCCESS, and `ip_dispatch.pr.c:909-916` writes `""` after
  FAILURE. We answer FAILURE and touch neither buffer.
- *Case.* The name is matched exactly. `srp_station` says `vendor`, and a `Vendor` lookup on it
  fails. Whether the reference ignores case is not documented.
- *Refused by name:* an object that is not a node; a characteristic stored with `is`, for which
  the type enum has no member; and a value that does not fit `dest_buffer_len`, because the
  reference's truncation is not documented.

## 2. The device census (2026-12-20)

**401 of the 404 node models are in the library**, in `sim/modules/model/library/devices/`,
one document per model family. Per-device numbers are in `index.tsv` there; this is the per-family
summary. "modules" counts processors and queues; transceivers are counted separately because they
are distinct object kinds in the reference, not processors running a model.

| family | in library | in the installation | modules | tx/rx | streams | stat wires | promoted attrs |
|---|---|---|---|---|---|---|---|
| `inet` | 61 | 62 | 2642 | 2110 | 6954 | 542 | 5860 |
| `umts` | 25 | 25 | 825 | 324 | 2000 | 54 | 1641 |
| `bridges` | 24 | 24 | 538 | 1028 | 2056 | 564 | 634 |
| `ethcoax` | 24 | 24 | 669 | 398 | 1484 | 275 | 1647 |
| `ethernet` | 23 | 23 | 517 | 1764 | 2738 | 1256 | 1042 |
| `ip` | 22 | 22 | 193 | 930 | 1238 | 2 | 919 |
| `fc` | 18 | 18 | 361 | 250 | 882 | 6 | 843 |
| `tr` | 15 | 15 | 174 | 356 | 672 | 0 | 406 |
| `atm` | 14 | 14 | 117 | 278 | 467 | 0 | 223 |
| `frelay` | 13 | 13 | 72 | 352 | 459 | 0 | 273 |
| `utilities` | 11 | 11 | 29 | 24 | 109 | 18 | 109 |
| `fddi` | 10 | 10 | 126 | 288 | 518 | 0 | 300 |
| `lane` | 10 | 10 | 196 | 40 | 390 | 6 | 474 |
| `llm` | 9 | 9 | 90 | 480 | 642 | 0 | 583 |
| `tdma` | 9 | 9 | 118 | 36 | 220 | 8 | 494 |
| `wimax` | 9 | 9 | 300 | 148 | 682 | 42 | 787 |
| `wireless_lan` | 9 | 9 | 166 | 48 | 335 | 26 | 591 |
| `3dnv_examples` | 8 | 8 | 8 | 0 | 0 | 0 | 54 |
| `applications` | 8 | 8 | 174 | 104 | 424 | 58 | 471 |
| `docsis` | 8 | 8 | 105 | 48 | 324 | 2 | 436 |
| `mobile_ip` | 7 | 7 | 186 | 162 | 512 | 72 | 577 |
| `pricing` | 7 | 7 | 6 | 330 | 330 | 0 | 0 |
| `wireless` | 7 | 7 | 57 | 18 | 112 | 2 | 265 |
| `sna` | 5 | 5 | 80 | 46 | 176 | 12 | 318 |
| `srp` | 5 | 5 | 91 | 56 | 213 | 18 | 263 |
| `xdsl` | 5 | 5 | 164 | 172 | 450 | 4 | 413 |
| `example_networks` | 4 | 4 | 31 | 94 | 140 | 32 | 93 |
| `jammers` | 4 | 4 | 4 | 5 | 5 | 3 | 27 |
| `base` | 3 | 3 | 2 | 0 | 0 | 0 | 5 |
| `haipe` | 3 | 3 | 13 | 4 | 22 | 4 | 47 |
| `traf_gen` | 3 | 3 | 12 | 6 | 20 | 4 | 76 |
| `x25` | 3 | 3 | 12 | 44 | 60 | 4 | 64 |
| `h323` | 2 | 2 | 48 | 8 | 88 | 8 | 188 |
| `mainframe` | 2 | 2 | 33 | 16 | 74 | 8 | 103 |
| `manet` | 2 | 2 | 32 | 14 | 66 | 6 | 131 |
| `atv` | 1 | 1 | 1 | 0 | 0 | 0 | 14 |
| `gdc` | 1 | 1 | 13 | 2 | 26 | 2 | 71 |
| `mpls` | 1 | 1 | 1 | 0 | 0 | 0 | 5 |
| `pnni` | 1 | 1 | 1 | 0 | 0 | 0 | 1 |
| `pstn` | 1 | 3 | 0 | 0 | 0 | 0 | 0 |
| `servers` | 1 | 1 | 1 | 0 | 0 | 0 | 4 |
| `tcp` | 1 | 1 | 1 | 2 | 2 | 0 | 4 |
| `tutorial_req` | 1 | 1 | 1 | 0 | 0 | 0 | 0 |
| `zigbee` | 1 | 1 | 3 | 2 | 6 | 1 | 15 |
| **total** | **401** | **404** | **8213** | **9987** | **24896** | **3039** | **20471** |

The 401 devices name **165** distinct process models between them. The four the most devices want
are `tpal_v3` (214), `ip_encap_v4` (213), `ip_dispatch` (213) and `rip_udp_v3` (206).

**How many of the 401 can actually run is settled in section 2a**, not here. (As of 2026-12-21:
33 model-complete, 30 of them instantiated, run and exercised.) This paragraph used to
say "9 are registered in this product today ... so **28** of the 401 are working devices", counted
against a hand-written list of nine names that was incomplete, and against no stated definition of
"working". Section 2a replaces it with four definitions, a registry measured by building it, and
`netlab_device_coverage_tests` asserting every figure: **33** of the 401 are model-complete, **8**
of those can be built in a `process::Network` today, and the gap between the two is one missing
piece of work - a transmitter and receiver object.

**What is NOT in the library.** The promoted attributes are counted, not typed: the reference
carries each one's data type and symbol map, and nothing of that is extracted, so a device's
`attributes` list is empty and a scenario cannot yet override anything on one. The promoted
statistics are counted the same way (64203 across the 401) and nothing more. Radio devices carry
their antennas as `other` modules and the **100** streams that join a radio transceiver to an
antenna are counted in `index.tsv` (`omitted_streams`) rather than written, because our
`ModuleKind` has no kind that is both a stream source and a stream destination.

**Three facts the extraction corrected or found.** The extractor's object-kind table spelt the
bus transceiver kinds `OBJ_ND_BUS_TX`/`_RX` and the antenna kind `OBJ_ND_ANT`; the installation
spells them `OBJ_ND_BU_TX`/`_RX` and `OBJ_ND_ANTENNA`, so every bus transceiver and every antenna
was invisible to the first reading -- which is why the table above gives `ethcoax_station_adv` two
transceivers where the 2026-12-18 table gave it none. `fddi2_gtwy_adv` ships **two processors both
named `rsvp`**, which our validator refuses as a duplicate name, so it is the one entry in
`skipped.tsv` rather than being renamed. Three models wire a stream to channel 1 of a transceiver
that declares **one** channel (`atm4_ethcoax_tr_slip8_gtwy_adv`, `atm_ethernet4_slip4_srp_router_adv`,
`ethernet_slip_firewall_adv`); they are carried as they stand and named in the library's test.

**FDDI and Token Ring switch with our bridge.** `fddi16_switch_adv` and `tr16_switch_adv` have
the same seventeen-module shape as `ethernet16_switch_adv` and run the very same
`bridge_dispatch_v2` as their switch module; only the per-port MAC differs (`fddi_mac_v4`,
`tr_mac_op_v2`). Our bridge and spanning tree therefore already cover three media, and what those
two devices need from us is a MAC, not a switch. Of the two, **`tr_mac_op_v2` ships as `.pr.c` and
compiles clean** while `fddi_mac_v4` ships only as a `.pr.m` binary: see 2a, "What porting the next
model would actually buy", where `tr_mac_op_v2` turns out to be the one reachable model in the
whole library that completes a material number of devices on its own.

**402 of 404 is the ceiling of this method.** `Ema_Model_Code_Gen` **crashes** on
`pstn_switch_adv` and `pstn_traffic_region` -- `nlgen.dev32.i0.em.x has stopped working`, a modal
Windows dialog, reproducibly and on every attempt, with the batch size and the timeout ruled out.
The reference's own extractor cannot read two of its own node models, so those two are not
unfinished work and no amount of running the batch will produce them; another route into a `.nd.m`
would be needed. The crash is also what made the guest look hung on 2026-12-20: the dialog is
modal, so it blocks the job poller and every agent's queue behind it until somebody dismisses it.

Of the 402 the extractor can read, **401 are in the library** and one, `fddi2_gtwy_adv`, is
refused (above). Nine arrived only on the second attempt: their base names contain spaces
(`IP Attribute Config`, `IP VPN Config`, `QoS Attribute Config`, `Dist Outcome Visualizer`,
`Failure Recovery`, `Memory Usage`, `Packet Discarder`, `Simulation Info Export`,
`PNNI Overload`), and while `nlgen` wrote all nine the first time, the batch's unquoted `copy`
destination read `IP Attribute Config.em.c` as three arguments and the unconditional `del` that
followed then threw each generated file away. Both are fixed in `tools/nd-batch.sh`: the
destination is quoted, and the `del` is conditional on the `copy`, so a copy that fails now costs
a retry rather than the file.

## 2a. Device coverage: the definition, and the census against it (2026-12-20)

**Why this section exists.** The figure "N of the 401 devices have a process model for every
module" has been published from this tree twice, as **28** (section 2, below, before this date) and
as **4** (a recount against `register_std_models`). Neither statement said which registry it was
counted against, so the two could not be compared, and both were right under their own reading.
The fix is not a better number. It is a definition with a test behind it:
`sim/modules/model/tests/test_device_coverage.cpp` states the definitions as predicates
(`netlab/model/coverage.hpp`), **measures the registry by building it** rather than by listing it
from memory, and asserts each figure. Moving one of these numbers now means moving a test.

### The four definitions

| | name | what it means |
|---|---|---|
| **D0** | module-less | the device names **no** process model at all. Covered by every registry, including the empty one. |
| **D1** | model-complete | every process model its modules name is in the registry. Vacuously true of a D0 device. |
| **D2** | buildable | D1, **and** `instantiate_device` builds it in a `process::Network` as the tree stands - which today means no transmitters and no receivers. |
| **D3** | exercised | D2, and a test instantiates it and runs it through the kernel. |

D0 ⊆ D1, D2 ⊆ D1, D3 ⊆ D2. "Partially covered" means some of its models are available and some are
not; "no model at all" means it names models and none of them is available. Model-complete,
partially covered and no-model-at-all partition the 401 exactly, and the test asserts that.

**Where the two old figures came from, settled.** **4** is D0 - `flan_config`, `import_info`,
`pricing_preference` and `pstn_flan_config`, the four configuration nodes with no modules. A
registry holding none of the 165 answers 4, and so does `register_std_models` **on its own**,
because not one of its four names (`simple_source`, `acb_fifo`, `sink`, `pc_fifo`) appears in any
device in the library - it raises D1 by nothing at all. **28** was D1 of its day, counted against a
list of nine registered names that was itself incomplete; the list omitted the three `apps`
configuration models and a dozen others.

### The host models (2026-12-23)

**Two are ported, `dhcp_mgr` and `server_mgr`** (`src/refport_host_models.cpp`, run by
`netlab_refport_tests [host]`): the `dhcp` and `CPU` modules of the library's workstations and
servers, named by 187 and 69 devices. Both ship as `.pr.c` and are in `ref/src` verbatim, with the
four support files their own text calls -- `dhcp/dhcp_pk_support.ex.c`,
`servers/server_support.ex.c`, `servers/server_log_support.ex.c`,
`utilities/oms/oms_tps_ia_support.ex.c` -- and four headers. The link closure `port_rank.py`
measures for them is 28 and 36 files, because it follows `dhcp_client`, `dhcp_server` and the
advanced server's children by name. Measured per file instead, the six need exactly two
procedures this product does not carry, both of the IP support layer that section 2a says lands
together or not at all: `inet_rte_is_local_intf_name` (called only on the DHCP client's and
server's paths) and `ip_qos_tos_value_to_tos_name_convert` (`ref/src/server_mgr.pr.c:693`, a trace
print in the `Detailed` mode). Until 2026-12-23 a C file of ours, `ref_host_shim.c`, since deleted, refused each in its own name;
since then the layer is in the build (below, "The IP support layer") and the reference's own
`ip_rte_support.ex.c` and `ip_qos_support.ex.c` define them.

| model | what it does with the `.pr.m`'s defaults, asserted | refused, by name |
|---|---|---|
| `dhcp_mgr` | both `Status` attributes off: no child, and `Idle` absorbs every interrupt | `dhcp_client` or `dhcp_server` when a status is on (`ctest -R refuses_dhcp_`) |
| `server_mgr` | `Simple` mode: creates the `oms_simple_cpu` child that is the module's CPU, yields once to its own self interrupt, and publishes "server process function" = "manager"; `register` has no way out | `mframe_base` in `Mainframe` mode; a second partition (`ctest -R refuses_server_mgr`) |

The defaults are what a library device runs here, because the device documents carry no module
attribute values. The reference's node files promote the DHCP parameter sets to the node
(`dhcp.DHCPv6 Client Parameters` and `dhcp.DHCPv6 Server Parameters` in
`ethernet/ethernet_wkstn_adv.nd.m`). So a scenario that turns either on reaches the refusal by
name, not a silent default.

**`op_pro_create` now refuses a model the registry does not hold, in that model's name**
(`src/opnet_c_shim.cpp`). None of the 555 reference sources tests the handle it returns
(`op_prohandle_valid` within three lines of an `op_pro_create`: 0 sites), so an invalid handle
only moved the abort one call on and into another procedure's name -- `op_intrpt_type_register`,
for `dhcp_client`. What the reference's kernel does for an unknown name was not measured (no VM
this round).

**The census move**, measured by `netlab_device_coverage_tests` (GCC 15.2.0, Debug, ASan and
UBSan, branch `sim/host-models` on `sim/bus-k83`):

| | before, the merge of `sim/bus-devices` with #308 | `dhcp_mgr` alone | `server_mgr` alone | **both, this branch** |
|---|---|---|---|---|
| process models in the registry | 121 | 122 | 122 | **123** |
| **D1** model-complete | 101 | 101 | 101 | **119** |
| **D2** buildable today | 95 | 95 | 95 | **113** |
| **D3** exercised by a test | 95 | 95 | 95 | **113**; the two coax hosts only under the reference's order of one instant |
| partially covered | 233 | 233 | 233 | **215** |
| no model at all | 67 | 67 | 67 | 67 |
| exactly one model short | 41 | 81 | 61 | **79** |
| ...of which D2 the moment that model lands | 32 | 69 | 52 | **67** |
| ...of which transceiver-free | **23** | 23 | 23 | **23** |

**Neither model completes a device on its own**, measured with the other left out of
`register_host_models` in a build that was not committed: the 18 lack both, so each alone moves only
"one short" -- 18 devices short of the other model, and 22 (`dhcp_mgr`) or 2 (`server_mgr`) short
of one model elsewhere, `igrp` first. Together they complete the 18: Ethernet's
`ethernet_wkstn_adv`, `ethernet_server_adv`, `ethernet_cache_server_adv`, `ethernet_printer_adv` and
`ethernet_ace_wkstn_adv`; FDDI's `fddi_wkstn_adv`, `fddi_server_adv` and `fddi_cache_server_adv`;
PPP's `ppp_wkstn_adv`, `ppp_server_adv`, `ppp_printer_adv` and `ppp_ace_wkstn_adv`; token ring's
`tr_wkstn_adv`, `tr_server_adv` and `tr_printer_adv`; `Host_adv`; and coax's `ethcoax_wkstn_adv`
and `ethcoax_server_adv`. All 18 carry transceivers that map, so D2 moves with D1. None of the 41
devices that were one short leaves, and 38 arrive, 19 of them short of `igrp` alone. The control
does not move: every one of the 18 has transceivers. Measured by `netlab_device_coverage_tests`,
GCC 15.2.0 Debug ASan/UBSan, on this branch at `103edc59` and its parent.

**The coax hosts found a gap in the registry.** `eth_mac_v2` asks the `arp` record it discovers
for its "module objid" (`ref/src/eth_mac_v2.pr.c:946-951`) and ends the run when the record
lacks one. `utilities/oms/oms_pr.ex.c:129-134` sets that attribute, with "node objid", "process
handle" and "process name", on every record. This product set them only for records that reference
code registered (`src/ref_ip_support.cpp`), and `ip_arp_v4` is ours, so the two coax hosts, the
first devices to put the reference's coax MAC beside this product's ARP, ended at their MAC's
`INIT` exit. `oms_pr_process_register` (`sim/modules/process/src/kp.cpp`) now sets three of the four
for every caller; "process handle" stays unset, because a handle is not a value this registry's
attributes hold. `netlab_process_tests` "oms_pr_* process registry is scoped to a node" asserts
it and was shown red without it.

**D3.** `netlab_device_coverage_tests` "the devices dhcp_mgr and server_mgr completed run them
as their sources say" runs each of the 16 with no coax MAC alone for one simulated second, with IP,
TCP and the applications beside the two models. It asserts each model's state, the CPU child
alive, both process-registry entries, and no error. The two coax hosts, `ethcoax_server_adv` and
`ethcoax_wkstn_adv`, run the same assertions in a case of their own, "the two coax hosts" (on
`sim/host-models` under the reference's order of one instant, by a ctest that set it, since their
`eth_mac_v2` was refused under the default, finding K83; under the default since finding K72
closed).

**Finding K98** has three parts:
- `server_mgr.pr.c:2136` and `:2394` can `sprintf` past a 512-byte message.
- `server_support.ex.c`'s `update_server_benchmark_string` builds a 1024-byte result with
  `strncat` bounds that bound nothing.
- A trace procedure at `server_mgr.pr.c:517` prints through a stale or uninitialised pointer. It is
  the flow gate's one new site, and the baseline lists it.

None of the three paths runs here. GCC's two warning classes are off for those two files alone
(`refport/CMakeLists.txt`).

**Not ported, by name.** Each was measured before it was recorded: the file was compiled against
this tree, and its needs were read against what the tree defines.

| model | devices | why | where |
|---|---:|---|---|
| `igrp` | 148 | its own text needs some fifty procedures of the IP routing layer -- the common route table, route maps, ACLs, `ip_support_module_data_get` -- and its link closure is section 2a's 27 files and 7 `Oma_Ot_*` | `~/opnet_std/std/igrp/igrp.pr.c:609`, `:4076`, `:4850` |
| `rrp_mgr` | 105 | ported 2026-12-23 ("The router redundancy models", below); completes no device without `igrp` | `~/opnet_std/std/rrp/rrp_mgr.pr.c` |
| `frms_frad_mgr_v2`, `frms_fr_ipif_v3` | 35, 29 | complete no device without `igrp` and `rrp_mgr`, which every one of the six `fr4_*` gateways also lacks; their own text needs 18 and 13 names of `frms_support`, `frms_topo`, the frame-relay notification log and the IP layer, and the FRAD creates `fr_pvc_conf`, `frms_frad_conn_v2` and `oms_basetraf_src` | `~/opnet_std/std/frelay/frms_frad_mgr_v2.pr.c:914`, `:1861`, `:1923` |

The ATM pieces of the six `atm4_*` gateways are the ATM branch's (`sim/atm-closure`). **Of the 19
bus devices that map but lacked models** ("The bus-devices column" below), this round completes
the two coax hosts. The remaining 17, read from `sim/modules/model/library/devices/ethcoax.json`
against this registry:
- the five `ethcoax*_slip*_gtwy_adv` now lack `igrp` and `rrp_mgr` only (since the router
  redundancy models, below, `igrp` alone);
- the six `fr4_ethcoax*` lack those two and the two frame-relay models;
- the six `atm4_ethcoax*` lack those two, the six `ams_atm_*` models and `ams_ipif_v4`.

### The IP support layer (2026-12-23)

**The reference's IP routing support layer is in the build, as itself**: the 23 files of
`sim/tools/opnet/README.md` component 26, one strongly connected cycle (70,680 lines), copied
verbatim with the provenance header into `ref/src` and compiled with the relaxation block
(`refport/CMakeLists.txt`, every extra warning named per file). With them come four reference
headers their includes reach (`eigrp.h`, `eigrp_metric_support.h`, `ip_auto_addr_sup_v4.h`,
`rip_ng.h`). It is the layer 80 of the library's 347 process models call into, 66 of them shipped
as `.pr.c`: by file, `ip_rte_support` is named by 64, `ip_support` by 35, `ip_cmn_rte_table` by 16,
`ip_dgram_sup` by 14, `ip_notif_log_support` by 13, `ip_rtab_sup_v4` by 12, `ip_observer` by 11.

**What it displaced.** Eleven names this product had defined as stand-ins are defined by the
layer. Five retire and the reference's own definitions run: `inet_support_node_id_from_ip_address_get`
and `inet_address_to_nodename` (`ip_support.ex.c`), `ipnl_protwarn_mcast_no_major_port_specified`
(`ip_notif_log_support.ex.c`), and the two our deleted `ref_host_shim.c` refused by name,
`inet_rte_is_local_intf_name` and `ip_qos_tos_value_to_tos_name_convert`. The first two read the
reference's network-wide address table, `ip_table_handle`, which the reference's `ip_dispatch`
builds and this product's IP does not, and the reference's lookup dereferences it unchecked. So
`src/ip_rte_bridge.c` answers "absent" (`OPC_OBJID_INVALID`, and the reference's own "Unknown"
from `ip_support.ex.c:95`) while the table does not exist, which is what the stand-ins answered,
and calls the reference's otherwise. This was missed in the first commit of the layer and found
by reading the bridge's needs: no test reaches either name, and the one caller in a ported file
(`oms_pkt_analyzer.ex.c:453`) runs only with a packet capture configured. `netlab_refport_tests
[ip_bridge]` drives both outcomes, and without the guard the first case fails with an ASan SEGV in
`nato_table_inet_address_to_index`. Six stay ours on the outside: the datagram constructors of `ip_dgram_sup.ex.c` (`ip_dgram_create`,
`ip_dgram_fdstruct_create`, `ip_dgram_fields_set`, `ip_dgram_option_name_find`,
`ip_rte_ind_ici_fdstruct_create`, `_destroy`). The reference stores the header in one structure field
(`ip_dgram_sup.ex.c:155`) where this product's `ip_dgram_v4` declares the members as named fields
(`sim/docs/spec-ip-icmp.md` 20.23). So the reference's six are compiled under renamed names on that
file alone, the precedent `ip_higher_layer_proto_reg_sup.ex.c` set, and `src/ref_ip_support.cpp`
keeps the translation. Seven `Oma_Ot_*` reader procedures, from `ip_ot_support.ex.c`, are refused
by name in `src/oma_ot_shim.c`; their one caller reaches them only past `prg_tfile_path_get`, which
is already refused.

**No behaviour moved**, measured on `build-ipsup-gcc` (GCC 15.2.0, Debug, ASan and UBSan), before at
`5382777a` (the layer in `ref/src`, not built) and after with it built. `netlab_refport_tests` ran
245 cases and 8,370 assertions both times, `ip_encap_v4`'s ten cases among them, and
`netlab_ip_tests` passed both times. The validation reports of `ip-forward-chain`,
`rip-convergence` and `ospf-convergence` are identical, every field except the wall-clock
`duration_s`. `ref_state_audit.py` counts 733 objects in 115 files. The network-wide count rises for
two models, `server_mgr` 5 to 6 (`ip_qos_support.ex.c`'s `tos_name`) and `tr_mac_op_v2` 9 to 11.
Both were already above zero, which is all `keeps_network_wide_state` reads.

**Findings.** K100: 57 flow-analysis sites in 17 files, one definite: the CAR policer's compounded
debt at `ip_qos_support.ex.c:417` is never initialised. K101: 25 fixed-buffer formats that can
overrun, and a 15-byte array parameter given 14.

**The bridge (2026-12-23).** `ip::Fib` owns forwarding; the reference's common route table is
its mirror, on the nodes that need one. A node that holds a module of a client model of the bridge
(`ip_bridge_client`: the layer's routing models, and a test's driver) gets the reference's
`IpT_Rte_Module_Data` when its IP has built its interface table: `src/ip_rte_bridge.c` fills the
fields the layer and its routing models read from this product's interface table, creates the
route table with the reference's own `ip_cmn_rte_table_create`, and registers it where
`ip_support_module_data_get` finds it. The two are kept in step call by call, inside the event that
makes the call, the reference's table first. The four public mutators of `ip_cmn_rte_table.ex.c`
(`Inet_Cmn_Rte_Table_Entry_Add_Options`, `_Entry_Delete`, `_Route_Delete`, `_Entry_Update`) are
renamed on that file alone, and their wrappers run the reference's procedure, then the same call
into `ip::Fib` through `ip::RouteApi` under the protocol's `RouteProto`, AS number and distance.
Every call into `ip::Fib` is seen by a call observer before the table acts on it, and made into the
reference's table by its renamed name. Neither comes back: the reference's half calls past the
wrappers, and this product's half mutes the observer for the one call it makes. The mirror's six
"Route Table" statistics are switched off, because `ip::Fib` writes them already. Backup promotion
in the mirror finds the protocols' registry records as `ip_dispatch` would, and for a protocol of
this product's it is handed an install record that installs nothing, because `ip::Fib` promotes
in the same call. Clients in two partitions, or in a second live Network, are refused by name.

What it changes where no client is present: nothing. No module data is built and `ip::Fib` has no
observer. Measured on `build-ipsup-gcc` (GCC 15.2.0, Debug, ASan and UBSan): the validation reports
of `ip-forward-chain`, `rip-convergence` and `ospf-convergence` are identical to the ones before the
layer was built, every field except `duration_s`. With a client present, the same RIP network gives
the same `ip::Fib`, and the same route-table statistics on every node, as without one.
`netlab_refport_tests "[ip_bridge]"` runs real routers (this product's IP and RIP, from the RIP
suite's harness) and asserts four things. The mirror holds every `ip::Fib` entry with its
protocol, source, distance and hops. A reference protocol's add, update, second hop, hop delete
and withdrawal reach `ip::Fib` with nothing pushed back. A client changes nothing. One thread and
two, over two partitions, give the same tables and the same mirror at every step. Each was
shown red once: with the observer off the mirror is empty; with the mute off the update fails in
the reference's own procedure; with the statistics left on the "nothing changes" case and the
statistics check fail; with the partition check off the refusal case runs. Findings K102 (module
data only on client nodes, other IP nodes refused), K103 (interface metrics at their defaults,
load zero) and K104 (IPv4 only, integer metrics, 32-bit process numbers).

### The router redundancy models (2026-12-23)

**`rrp_mgr`, `hsrp` and `hsrp_group` run, as themselves.** `rrp/rrp_mgr.pr.c`, `rrp/hsrp.pr.c`,
`rrp/hsrp_group.pr.c` and `rrp/hsrp_support.ex.c` are copied verbatim with the provenance header
into `ref/src`, and so is `ip/ip_observer.ex.c`, the one file of the IP layer `hsrp` needed that
the layer's 23 did not bring (`ip_observer_client_register`). Headers: `rrp.h`, `ip_observer.h` and
`bridge_support.h`. The three machines are read from their `.pr.c` by
`sim/tools/opnet/pr_fsm_table.py` into `src/refport_rrp_models.cpp`. The interrupt settings
come from the `.pr.m`s: `rrp_mgr` begsim on, the two children off. So do the nine statistics `hsrp`
declares, with their dimensions: 100 for the traffic statistics and 200 for the local Router
Status. Without the dimensions every `Oms_Dim_Stat_Reg` fails and no HSRP statistic is
written; that was found by a test and is the first thing it was red for. All three are clients of
the bridge (above), because `hsrp` asks for its node's module data while it parses its interfaces.

Two pieces outside the reference files were needed, and both are ours:
- **The early module data.** `hsrp_group` reads its node's module data at begsim
  (`ref/src/hsrp_group.pr.c:3391`), before this product's IP has built its interface table.
  `ip_dispatch` publishes the address of its module data when it initialises and fills the
  structure over its wake-up phases. So the bridge gives the first reader an empty shell, and
  later builds the module data in that same shell. Without it, `inet_rte_is_local_intf_name`
  reads through a null pointer (`ip_rte_support.ex.c:8671`).
- **The IP observer's relay.** The reference's `ip_dispatch` creates an `ip_observer` child
  (`ip/ip_dispatch.pr.c:2751`). That child hands every failure and recovery to the clients
  registered with `ip_observer_client_register` as a forced remote interrupt, with the client's
  record as the event state. This product's IP has no such child. It now calls a hook after
  relaying to its own clients (`sim/docs/ip.md`), and the bridge runs the reference's relay,
  `ip_observer_fail_rec_handle` and `ip_observer_client_invoke`. Those are copied from
  `ip/ip_observer.pr.c:81-245` and `:296-322` into `src/ip_rte_bridge.c`, fenced as a reference
  copy, with each adaptation marked. The relay needed one kernel fix: `op_ev_state
  (op_ev_current ())` during a forced interrupt answered nothing, because a forced interrupt has
  no event record of the scheduler's. It now answers the state installed for it
  (`netlab_process_tests` "op_ev_state of a forced interrupt...", shown red without the fix).

**What the tests assert** (`netlab_refport_tests "[rrp]"`, on S1 of the RIP suite, with an `rrp`
module on R1 joined to `udp` as every gateway of the library joins them):
- With `HSRP Parameters` at the `.pr.m`'s default, `rrp_mgr` registers protocol "rrp" with its
  "RRP Status" pointer and creates `hsrp`, which finds no group and destroys itself
  (`hsrp.pr.c:203-212`).
- With one group configured, the group is Standby at 29.5 s and Active at 30.5 s: three hold
  times, as its timers give (`hsrp_group.pr.c:2290-2302`, `:3264-3280`, `:3012-3030`,
  `:2644-2666`). It sends hellos, which write the HSRP statistics.
- One thread and two, over one partition and over two (R2 and H2 in the second), give the same
  global statistics and the same group state.
- A failure of the group's interface reaches the group through the relay. The group goes to
  Initial at the failure and is Active again three hold times after the recovery
  (`hsrp_group.pr.c:1652-1658`, `:1751-1801`).

Each case was shown red once:
- the "not configured" case, when it first expected `hsrp` to stay: the source destroys it;
- the group case with no shell (the null read above), and with no statistics declared;
- the failure case with the relay but without the kernel fix (the group stays Active).

**The networks table.** When a RIP or IGRP backup route is promoted in the mirror, the
reference's network-wide networks table is read. Until that table was built (below), the lookup
was refused by name (finding K106). The failure case therefore ran with no RIP process, because
R1's own RIP backs every connected route. A fifth case now runs the same failure with RIP on.
The connected route's deletion promotes the RIP backup through the table: one lookup, at the
failure and not before. The promoted route goes over the failed interface too, so IP's removal of
that interface's routes deletes it in the same event. The mirror and ip::Fib agree on the network
before, during and after the failure. Until 2026-12-24 that case expected the promoted route
still installed at 45 s, and it was committed red. The promotion leaks the backup entry and a
redistribution list, both the reference's own (finding K109). Finding K105 records the three
files' trace-format defects.

**The census move**, measured by `netlab_device_coverage_tests` (GCC 15.2.0, Debug, ASan and
UBSan, branch `sim/ip-support`), from the host models' figures:

| | before (`sim/host-models`) | **`rrp_mgr`, `hsrp`, `hsrp_group`, this branch** |
|---|---|---|
| process models in the registry | 123 | **126** |
| **D1** model-complete | 119 | 119 |
| **D2** buildable today | 113 | 113 |
| partially covered | 215 | 215 |
| no model at all | 67 | 67 |
| exactly one model short | 79 | **111** |
| ...of which D2 the moment that model lands | 67 | **99** |
| ...of which transceiver-free | **23** | **23** |

**`rrp_mgr` completes no device on its own.** Every one of the 105 devices that name it lacks
another model too, `igrp` first. So D1, D2 and partial do not move, and 32 devices that lacked
`rrp_mgr` and exactly one other model arrive in "one short". `igrp` is now the model 51 devices are
exactly one short of, the five `ethcoax*_slip*_gtwy_adv` among them. The control does not move
(23), because none of the arrivals is transceiver-free. `hsrp` and `hsrp_group` are named by no
device; they are `rrp_mgr`'s children, and they are what makes it run. No device moved, so no D3
case is added; the rrp cases above are the models' tests.

### The IP networks table (2026-12-24)

**The reference's network-wide table of IP networks is built before the run**, for a network that
holds a client model of the bridge (`src/ip_rte_bridge.cpp`, `networks_init`, a
`ProcessModelRegistry::add_network_init`, `sim/docs/process.md` 8.4). The reference's
`ip_dispatch` builds the table in its wake-up phase 2:
- each numbered interface's network (`ip/ip_dispatch.pr.c:2177-2184`);
- on a gateway or a passive-RIP node, its static routes' destinations (`:2664`);
- the first read appends the classful network of every subnetted one (`nato.ex.c`,
  `nato_table_build_complete`).

`igrp` sizes its route table by it and addresses it by network index throughout
(`igrp/igrp.pr.c:1140`, `:4145`, `:4839`, `:5361`), and the mirror's promotion of a RIP or IGRP
backup looks networks up in it. The procedures are the reference's. `ip_rtab_init`,
`ip_rtab_local_network_register` and the call at `:2664` are copied into `src/ip_rte_bridge.c`
and marked. `ip_rte_add_routes_to_nato_table` runs as itself, reading the node's `Static Routing
Table` through `Network::read_as`.

**The order is the reference's, by rule.**
- **Across IP modules:** the order their begin-simulation interrupts are delivered in, i.e. node
  priority, module priority, then object id (`Network::begsim_order`; measured, finding K72).
  Every step from `ip_dispatch`'s begsim to `ip_dispatch_init_phase_2` is a self interrupt at the
  same instant (`init -> wait -> wait_1 -> wait_2 -> cmn_rte_tbl`, `:12817-13111`), so each
  module's phase 2 runs in its begsim's order.
- **Within a module:** interface-table order, i.e. physical rows, then loopbacks
  (`ip_dispatch_intf_info_objid_get`, `:9332-9380`; aggregates and tunnels this product's IP does
  not have), then the static routes.
- **Duplicates:** a network already registered is not registered again (`:5449-5450`).
- **Completion:** the first reader in the reference is a routing protocol woken by a remote
  interrupt that phase 2 schedules at the same instant (`:5345`), a generation after every
  module's phase 2. So the bridge completes the table itself, and no reader writes it during the
  run.

**What a module registers is decided by one procedure.** This product's IP decides its interfaces
in phase 2, and that decision is now a pure function of configuration and streams,
`ip::plan_interfaces` (`sim/docs/ip.md`). Phase 2 and the bridge both call it. The bridge then
keeps the reference's view: the reference leaves out a physical interface with no output stream
(`:1585-1592`), so the interface table mirrored into the reference's module data leaves it out
too, and the networks table does not register it. This product's IP keeps such a row for itself,
as Unconnected or Shutdown. Interface indices are mapped across the bridge wherever one crosses:
- a route of ip::Fib, into the mirror, unless it leaves through an interface the reference does
  not have;
- a reference route, into ip::Fib;
- a failure's interface, into the IP observer's relay;
- the first loopback.

The reference also leaves out a Shutdown interface with no link (`:1863`). This product's
interface knows no link, so that rule is not applied (finding K107).

**Only the networks table.** The address table `ip_table` is not built (finding K106, narrowed).
`hsrp_group` writes it during the run and ends the simulation if it is complete; and the
reference's order for it needs sites this product's IP has no counterpart for.

**Partitions.** The table is written before the run and only read during it. Its three reference
procedures are renamed on their files and wrapped, and a use from a second partition once the
table has been written during the run is refused by name (finding K50).
`ref_state_kinds.tsv` marks `ip_networks_table_handle` `guarded`.

**What the tests assert** (`netlab_refport_tests "[ip_bridge]"`, on a five-node network: three
routers, with one of them first by node priority; interfaces with no stream; a Shutdown interface
with one; a /32 loopback; two static routes):
- **Contents and order.** The table holds the networks in the reference's order: R2's first, then
  R1's, its loopback and static destinations after its interfaces, then R3's, then the classful
  networks. It holds none of the stream-less interfaces' networks, and igrp's lookup answers each
  network's index. The table is the same at one thread and two, over one partition and over two.
- **Against phase 2 itself** ("the networks table built before the run is what each phase 2
  registers"; on this branch until the merge with finding K72's closing a ctest of its own that set
  the reference's order of one instant, which is now the kernel's): in one partition, the table is what registering at each module's phase 2, in the
  order phase 2 runs, gives. The bridge logs each phase 2 as it happens; this product's IP runs
  R2's phase 2 first.
- **Index mapping.** On R3, whose IF1 has no stream, a reference route out of the reference's
  index 2 reaches ip::Fib out of this product's 3, and the mirror holds 4 interfaces to this
  product's 5.

Each was shown red once: the order by creation instead of begsim order (both order cases), and
the mirror unfiltered (the mapping case).

### IGRP (2026-12-24)

**`igrp` runs as itself.** `igrp/igrp.pr.c`, `igrp/igrp_support.ex.c` and
`igrp/igrp_ot_support.ex.c` are copied verbatim with the provenance header into `ref/src`, with
`igrp_ot_support.h`. Its machine is read from its `.pr.c` by `pr_fsm_table.py`, and its
interrupt settings and attribute defaults from `igrp.pr.m` by `prm_attrs.py`
(`src/refport_igrp_models.cpp`). It is a client of the bridge, so it runs on this product's IP:
it reads the node's reference module data and the mirror route table, and its routes reach
ip::Fib through the mirror. It reaches 20 objects of the reference's network-wide state
(`ref_state_audit.tsv`), so it is refused in more than one partition (finding K50).

What igrp needed that is ours:
- **Its packet and ICI formats** (`src/igrp_formats.cpp`), from `igrp_message.pk.m` and
  `igrp_timer.ic.m`. Without them `op_pk_create_fmt` answered no packet, and igrp counted every
  update it sent and sent none.
- **A structure field.** igrp sets and gets `routing information` in the struct form of
  `op_pk_nfd_set`/`_get`, which the shim refused. A field may now register a store and a take
  (`struct_fields.hpp`): the store takes the model's `IgrpT_Rte_Update_Set` apart into the
  packet's content, and the take builds the struct again for the model's own destroy procedure
  (`src/igrp_struct.c`). A copied packet carries the same content. Any other struct field is
  still refused by name.
- **Its delay table.** The reference's `igrp_metric_compute_support.gdf` was read once from the
  installation with `winrun 'type ...'` (2026-12-24, approved, read-only) and is in `ref/data`
  with its provenance. `op_prg_gdf_read` now finds a file in that directory and with its `.gdf`
  suffix, as the reference resolves names against its model directories.
- **IP's "ip route table" pointer**, which igrp reads from IP's process record
  (`igrp.pr.c:4073`): the mirror route table.
- **Its attribute tree, decoded.** `igrp.pr.m`'s compound rows close with a list of key columns
  (one, `Name`), which `prm_attrs.py` read as the end of the record. It reads them now, and with
  that 349 of the library's 353 process models decode, 17 more than before, with 25 known answers
  (`--check`); the four that do not are named in the script.

**Refused by name:** an igrp with an `Interface Information` row in a network whose delay table
has no row. Every interface the bridge builds has the delay "Default", which igrp looks up in the
table by the interface's speed, reading its first row unchecked (`igrp.pr.c:1592`). The network
is refused before the run (`igrp_delay_table_check`), not read out of bounds.

**What the tests assert** (`netlab_refport_tests "[igrp]"`; H1 - R1 - R2 - R3 - H3, every link its
own classful network, because igrp installs every destination with its natural mask: R1-R2
10.0.0.0/8 at 10 Mbit/s, R2-R3 172.16.0.0/16 on a T1, the host links at 100 Mbit/s):
- **Every network, at the reference's metric.** Each router's IGRP routes are exactly the
  networks it is not on, at administrative distance 100, through the right neighbour, at the
  metric `igrp_metric_compute` gives with the default coefficients: 10^7 over the slowest link's
  kbit/s, fraction dropped, plus the delays from the reference's table -- 10, 100 and 2000 for
  100 Mbit/s, 10 Mbit/s and the T1. R1 reaches 192.168.4.0 at 6476 + 2110 = 8586.
- **The determinism gate.** The three routers in partition 0, the hosts in partition 1, and each
  host sending 40 datagrams to the other, which only IGRP's routes carry. Both hosts receive all
  40. The route tables, sampled every 10 s, and every IP packet statistic of every node, sample by
  sample, are the same at one thread and two, and at two partitions on one thread.
- **The structure field** round-trips a copied packet, is emptied by the get, and is charged
  nothing (the packet stays 96 bits), outside igrp, so the leak checker sees our half alone.
- igrp in two partitions, and a missing delay table, are refused by name
  (`netlab_refport_refuses_igrp_split`, `netlab_refport_refuses_igrp_no_delay_table`).

Each was shown red once, with breaks made on purpose and then removed. In one build, the
bridge's interface delays set to 0 instead of "Default" and the structure's hop count rebuilt one
too high: the metric case (R2's route to 192.168.1.0 at 1000, the bandwidth term alone), the
round trip (the hop counts), and the gate, where R1 learned no route and no datagram arrived --
which of the two breaks emptied R1 was not separated. In another, the delay-table check removed:
the refusal case, where the run then stops in AddressSanitizer's heap-buffer-overflow at
`igrp.pr.c:1592`, the read the refusal names.

igrp keeps its run-long allocations, as the reference does; the leak suppression names its file,
with what was measured. Clang's flow analysis finds eight sites in `igrp.pr.c` (finding K170).
Link failures are not exercised: igrp detects them through link objects, and this product's
topology has streams, not links. Node failure is.

**The census move**, measured by `netlab_device_coverage_tests` (GCC 15.2.0, Debug, ASan and
UBSan, branch `sim/ip-support`), from the router redundancy models' figures:

| | before (`rrp_mgr`, `hsrp`, `hsrp_group`) | **`igrp`, this branch** |
|---|---|---|
| process models in the registry | 126 | **127** |
| **D1** model-complete | 119 | **170** |
| **D2** buildable today | 113 | **164** |
| partially covered | 215 | **164** |
| no model at all | 67 | 67 |
| exactly one model short | 111 | **74** |
| ...of which D2 the moment that model lands | 99 | **57** |
| ...of which transceiver-free | **23** | **23** |

**`igrp` completes the 51 devices that were exactly one model short of it**, and no other: the
97 other devices that name it lack two models or more, so none arrives in "one short". All 51 have
mapped transceivers, so D2 moves with D1, and the control does not move. They are:
- gateways: `ethernet2_gtwy_adv`, `ethernet_fddi_gtwy_adv`, `slip2_gtwy_adv`, `slip4_gtwy_adv`,
  `slip8_gtwy_adv`, `slip16_gtwy_adv`, and the `*_slip*_gtwy_adv` of Ethernet, FDDI and token ring
  (`ethernet2_slip8`, `ethernet4_slip8`, `ethernet_slip8`, `ethernet_fddi_slip8`,
  `ethernet_fddi_tr_slip4`, `ethernet_tr_slip8`, `fddi2_slip8`, `fddi_slip8`, `fddi_tr_slip8`,
  `tr2_slip8`, `tr_slip8`);
- the five coax gateways, `ethcoax2_slip8_gtwy_adv`, `ethcoax_slip8_gtwy_adv`,
  `ethcoax_fddi_slip8_gtwy_adv`, `ethcoax_fddi_tr_slip4_gtwy_adv` and
  `ethcoax_tr_slip8_gtwy_adv`;
- firewalls: `ethernet2_slip8_firewall_adv`, `ethernet8_slip2_firewall_adv`,
  `ethernet_slip_firewall_adv`, `fddi2_slip8_firewall_adv`, `tr2_slip8_firewall_adv`;
- clouds: `eth64_sl64_cloud_adv`, `ethernet4_slip8_cloud_adv`, `tr4_slip8_cloud_adv`,
  `ip8_cloud_adv`, `ip32_cloud_adv`, `ip64_cloud_adv`;
- one-armed routers (`ethernet_`, `fddi_`, `tr_one_armed_router_adv`), the four
  `ethernet*_switch_with_layer3_adv`, the two `eth4_slip4_multihomed_*_adv`;
- the four LLMs (`sl16_llm_adv`, `sl16_shared_llm_adv`, `sl64_llm_adv`, `sl64_shared_llm_adv`),
  the two serial hubs (`serial4_hub_adv`, `serial64_hub_adv`), `load_balancer_e16`,
  `xDSL_modem_adv` and `WLAN-NY_hot_spots_ISP_router_adv`.

They are D3 by the case that runs every D2 device: each is instantiated with its transceivers --
881 point transmitters and as many receivers, and six bus transmitters and receivers on the coax
five -- and run for 10 ms, and the statistics of its transceivers are asked of the running
modules. On this branch the five coax gateways were counted for their refusal under the
kernel's old default order of one instant (finding K72), as the other coax devices were; since the
merge with that finding's closing all 51 run. In 10 ms igrp runs
its begsim and initial states and sends nothing (its first update is at 5 s), so in those devices
it is started, not exercised; the igrp cases above are its test.

### The LAN model (2026-12-25)

**`llm_mac` runs as itself.** `llm/llm_mac.pr.c`, verbatim in `sim/modules/refport/ref/src/` since
#345, joins the build now that `ip/ip_support.ex.c` does (#346). Its table is read off the file by
`pr_fsm_table.py` and its interrupt settings and attribute defaults off `llm/llm_mac.pr.m` by
`prm_attrs.py` (`src/refport_tail_models.cpp`, `llm_mac_table`; `src/ref_prm_defaults.inc`). A whole
LAN is one node: `number_of_workstations` internal members behind the node's IP and ARP, and one
external member at the far end of each linked port.

**It completes nine devices, all D2:** the nine the census named one model short of it
(`eth10T64_lan_adv`, `eth10T64_shared_lan_adv`, `eth_shared_lan_adv`, `eth_switched_lan_adv`,
`fddi_shared_lan_adv`, `fddi_switched_lan_adv`, `llm_lan_adv`, `tr_shared_lan_adv`,
`tr_switched_lan_adv`). The block below is `netlab_census --write` on the branch after the merge
with main `9b891423`, GCC 15.2.0 Debug ASan/UBSan: registry 157 -> 158, D1 213 -> 222, D2 210 ->
219, run with transceivers 188 -> 197, point-to-point transmitters and receivers 3265 -> 3505 each
(two devices of 64 ports, seven of 16).

**They all run as a 10BaseT switched LAN (finding K133).** The library gives the `llm_mac` module no
attributes, so every one of the nine runs with the `.pr.m`'s defaults: Ethernet (10BaseT),
switched, ten workstations, `eth_lan_performance` "Load Based". The node models set their own; the
library drops them, as it drops the ATM switch's port rows (K125). Decoding node-level attribute
assignments from the `.nd.m` files closes both, and is not done here.

**D3** (`netlab_device_coverage_tests "[llm]"`, `sim/modules/model/tests/test_llm_devices.cpp`)
asserts only what holds under the defaults. Each of the nine holds our `ip_dispatch` and
`ip_arp_v4`; on this branch's tree before the merge with `df06bc7d` (#353) each ended at t = 0 on
finding I23 (85 devices did, 76 before the nine), and since #353 closed I23 each runs the whole
10 ms, idle as far as IP goes. Each case asserts the running module's record -- one process
under protocol "mac", node_type "lan_mac", "wkstn count" 10, an auto-assigned address that is not
negative, no "sub_protocol" (written for a shared LAN only) -- its state `idle`, that nothing
ended the run, IP in `inactive` and ARP in `WAIT`. IP is inactive because the node has no IP
interface: the library carries no `Interface Information` rows (`test_ip_arp_devices.cpp` writes
its stations' rows with `ip::apply_config`), and ip_dispatch with none goes to `inactive`, "the
node has no active interface" (`sim/modules/ip/src/dispatch.cpp:29`, `:96`). Since main #361
closed K174 the nine's streams carry `ip addr index` (two each); on the merge of `2d5b7cbd` that
changed none of the above. None of the nine is K173's: none holds `eth_mac_v2`, `ams_ipif_v4` or
`wlan_dispatch`. Two of the nine run at 1, 2 and 4 threads with the same result.

**On a shared LAN, finding K131 is measured** (`netlab_refport_tests "[llm]"`,
`sim/modules/refport/tests/test_llm_mac.cpp`). The library cannot set a LAN to Shared (K133), and
when this was written I23 ended every library run at t = 0, so the nodes are built by hand: llm_mac and one port, `LAN_technology`
Shared, every other attribute the default, each port linked (1 ms each way) to an endpoint of the
test's that sends 12000-bit ethernet_v2 frames and records each frame the LAN sends back to it.
Measured on the GCC 15.2.0 Debug ASan/UBSan build of `a100913f`:

| | B's frame at 1.2 s | B's frame at 1.6 s |
|---|---|---|
| LAN A idle in its first bin | 2.000 ms | 2.000 ms |
| LAN A at 3 Mbit/s in its first bin (250 frames) | 2.000 ms | 2.0011545 ms |

2.000 ms is the two link delays: with no load in the previous bin the contention delay is exactly
zero (`llm_mac.pr.c:4175-4179`). B's second frame is in the same bin as its first, so it reads the
function static that A's frame at 1.5 s has just set to A's first-bin load (`:4104`, `:4147`), and
waits 1.15 us of contention drawn at 3 Mbit/s, though nothing of A's ever reaches B. The idle case
runs after the loaded one in the same process, which also shows that the static is put back
between runs. The two LANs give the same echoes, to the bit, at 1, 2 and 4 threads; in two
partitions the model is refused by name (ctest `netlab_refport_refuses_llm_mac_two_partitions`).

### The UMTS core network (2026-12-30)

**`umts_gtp` and `umts_sgsn` run as themselves.** `umts/umts_gtp.pr.c` and `umts/umts_sgsn.pr.c`,
verbatim in `sim/modules/refport/ref/src/` (provenance headers), with the one support file their
closure lacked, `umts/umts_logical_ch_support.ex.c`; the other three (`umts_support`,
`umts_pathloss_file_support`, `oms_wireless_support`) were already built for `umts_layer1_mgr`.
Their tables are `pr_fsm_table.py`'s and their defaults `prm_attrs.py`'s
(`src/refport_tail_models.cpp`, `umts_gtp_table`, `umts_sgsn_table`). Both reach network-wide state
and are refused in more than one partition (finding K50). The registry's `OMSC_PR_PROHANDLE`
attribute "process handle", which the GGSN sets and the SGSN reads, is carried
(`tests/test_pr_prohandle.cpp`).

**They complete six devices, all D2:** the three GGSNs (`umts_ggsn_slip8_adv`,
`umts_ggsn_ethernet2_slip8_adv`, `umts_ggsn_atm8_ethernet8_slip8_adv`) and the three SGSN gateways
(`umts_sgsn_ethernet9_atm_slip_adv`, `umts_sgsn_ethernet_atm9_slip_adv`,
`umts_sgsn_ethernet_atm_slip9_adv`), which need both models. `netlab_census --write` on the branch
merged with main `839cd425`, GCC 15.2.0 Debug ASan/UBSan: registry 177 -> 179, D1 237 -> 243, D2
234 -> 240. `umts_sgsn_adv` (it needs `umts_atm_iface`) and the RNCs stay short.

**D3** (`netlab_device_coverage_tests "[umts]"`, `sim/modules/model/tests/test_umts_devices.cpp`):
every one of the six ends at t = 0, and on causes of ours. Since finding K192 closed (the documents'
modules start in the node model's object order, `udp` and `ip` before `gtp`), UDP and IP have
started when the GTP needs them, and what stops the runs is that the documents' module values are
carried and not applied (K181): a GGSN runs as an SGSN and its GTP reads a nil process handle
looking for the node's SGSN process (K179, refused by name); the gateways, and the GGSNs given
their node type, end when the GTP reads no loopback address. Given a loopback too, the two GGSNs
without ATM reach their tunnel setup and end on the reference's own check that the network holds an
SGSN; the atm8 GGSN and the gateways fault in `ams_ipif_v4` on the network-wide address table this
product's IP does not build (`nato.ex.c:607`); branch `sim/ip-address-table` builds it. Until K192
closed, all six ended one step earlier, the GTP asking UDP for its ports before UDP had started.

### The census

**The figures, generated.** The block below is written by `netlab_census --write`
(`sim/modules/model/tests/census_tool.cpp`) on the tree it is built from: the registry measured by
building it (`registry::register_all_process_models`), against the device documents of
`sim/modules/model/library/devices`. The same figures, with the registry's names, every D1 device
and each refusal's reason, are in `sim/modules/model/tests/census.expected`.
`netlab_device_coverage_tests` compares its own measurement with that file exactly, and ctest
`netlab_census_current` fails when the file or this block is not what the tree measures. They are
counts over documents and a registry, so they do not depend on the compiler or the build type.
A change that moves them regenerates both and says below, by hand, what moved and why. **A merge
conflict in either file: take either side, run `netlab_census --write`, review the diff, commit.**

<!-- census:begin -- generated by `netlab_census --write` (sim/modules/model/tests/census_tool.cpp); do not edit by hand -->

| | devices, this tree |
|---|---|
| process models in the registry | **199** |
| in the library | **401**, naming 165 process models |
| **D0** module-less | **4** |
| **D1** model-complete | **257** |
| **D2** buildable today | **249** |
| ...of which with transceivers, each run through the kernel by the D3 case | 217, holding 3609 / 3609 point-to-point, 47 / 47 bus and 11 / 11 radio transmitters / receivers |
| ...of which naming a bulk-imported model, smoke-tested only (sim/docs/bulk-import.md) | 23, through 35 models |
| model-complete and refused by name | 8 |
| partially covered | 122 |
| no model at all | 22 |
| exactly one model short | 53 |
| ...of which D2 the moment that model lands | 30 |
| ...of which transceiver-free | **12** |

Refused by name although model-complete: `CS_uBR7223_docsis2_slip_gtwy_adv`,
`CS_uBR7246_docsis4_slip2_gtwy_adv`, `comm_station_adv`, `docsis2_slip8_gtwy_adv`,
`docsis_cmts_server_adv`, `ethernet2_bridge_adv`, `jam_pulsed_adv`, `jam_sb_adv`. One model short,
by the model, where it would complete more than one device (devices/of which D2 at once): `tdma_mac`
7/0, `wimax_mac` 7/0, `docsis_cm` 3/0, `frms_frad_mgr_v2` 3/3, `smart_mac` 3/0, `srp_mac_v2` 3/3,
`h323_mgr` 2/2, `tpal_aal5_if_v2` 2/2. The registry's names, every D1 device and each refusal's
reason are in `sim/modules/model/tests/census.expected`.

<!-- census:end -->

**D3 is not generated**: it is a claim about each device, made by a named case. Every D2 device is
D3 today: those with transceivers are run by the case the table names
(`netlab_device_coverage_tests`, "every device the transceiver mapping unlocked runs through the
kernel"), the five coax devices on buses by the `[coax]` cases of the same binary
(`sim/modules/model/tests/test_coax_devices.cpp`; they needed the reference's order of one instant,
which is the kernel's since finding K72 closed), and each transceiver-free device by the case its own
paragraph below names. A change that makes a device D2 without a test that runs it says so here.
The bulk import's D2 devices are run by `netlab_device_coverage_tests`, "every device a
bulk-imported model completed runs 10 ms with no error", and that is all that runs them: the models
they name have a smoke test only (`sim/docs/bulk-import.md`).
**The nine ATM devices are D2 and D3.** Since K72 closed, the case the table names runs all nine
for 10 ms, where under the old default it counted them for a refusal by name. `[atm]`
(`sim/modules/model/tests/test_atm_devices.cpp`) runs `atm_uni_src_adv`, `atm4_crossconn_adv` and
`atm_uni_dest_adv` linked, and asserts where each of their modules stands at 40 ms. Since
2026-12-24 it also asserts what they do. The source's call goes through the switch and completes,
and its packets reach the destination's sink: one call setup sample at 100.027605 ms, and three
packets by 300 ms (`sim/docs/atm.md`, "A call completes and its packets arrive"). The other six
(`atm8_crossconn_adv`, `atm16_crossconn_adv`, the three clouds and `atm_station_adv`) are run
only by the census case.

#### How the census moved (by hand)

Everything from here to "The tail" is history, kept as written. The tables in it are snapshots,
each measured on the tree it names; a later move adds a paragraph that cites the block above, not
a column.

**The ATM SPVC configuration (`sim/atm-spvc`, on main `b137b080`), 2027-01-02:** the block above is
`netlab_census --write` on that tree (GCC 15.2.0 Debug ASan/UBSan). Four models land:
`oms_atm_spvx_conf` and its parser `atm_spvx_conf`, and the background-traffic pair
`ams_basetraf` and `oms_basetraf_src` (`sim/docs/atm.md`, section 20). From main's block:
registry 188 -> 192, D1 251 -> 252, D2 243 -> 244, no model 28 -> 27, one short 58 -> 57 (D2 at
once 36 -> 35, transceiver-free 18 -> 17). **One device moves: `ATM_SPVx_Config` is D2**, and it is
transceiver-free. `netlab_refport_tests "[spvc_order]"` runs it with three `atm4_crossconn_adv` to
0.5 s and asserts what it does there: every switch's call control reads the sequencing mode it sets,
and the network's PVX list holds the demands it parsed.

**The bulk import's third landing (`sim/bulk-import-3`, on main `5c394002`), 2026-12-31:** the
block above is `netlab_census --write` on that tree (GCC 15.2.0 Debug ASan/UBSan). Three models
that first passed on #394's shim fixes land as they stand, with the children they create:
`comm_station`, `docsis_cmts` (`docsis_cmts_rtp`, `docsis_cmts_txctl`, `docsis_cmts_usg`) and
`random_mobility_mgr` (`random_waypoint`). From main's block: registry 181 -> 188, D1 245 -> 251,
D2 242 -> 243, refused by name 3 -> 8, partially covered 126 -> 122, no model 30 -> 28, one short
64 -> 58 (D2 at once 37 -> 36, transceiver-free 19 -> 18), bulk models 21 -> 28, bulk devices run
17 -> 18. **Six devices become model-complete, and one of them is D2.** `random_mobility_config` is
D2 and is run 10 ms by the bulk case of `netlab_device_coverage_tests`. It does nothing a test can
see: `random_mobility_mgr` creates one `random_waypoint` per profile, and each moves only the nodes
whose `Mobility Profile Name` names its profile, which no node in that run does. The other five
are D1 and are refused by name, as `jam_pulsed_adv` and `jam_sb_adv` already were.
`comm_station_adv`'s radio serves a jammer-family process and not a WLAN MAC. The four DOCSIS
gateways (`CS_uBR7223_docsis2_slip_gtwy_adv`, `CS_uBR7246_docsis4_slip2_gtwy_adv`,
`docsis2_slip8_gtwy_adv`, `docsis_cmts_server_adv`) each have an 8-channel bus transceiver, and
our bus transceiver models carry one channel. So no device this landing completes does any work
yet. The models are smoke-tested only (`sim/docs/bulk-import.md`).

**The bulk import (`sim/bulk-import`, on its merge with main at `86158b6b`, #363), 2026-12-28:** the
block above is `netlab_census --write` on the merged tree (GCC 15.2.0 Debug ASan/UBSan).
`sim/tools/opnet/bulk_import.py` measured the 286 reference process models not in refport: 39
compile, link, run alone for 10 ms and give identical results at 1 and 2 threads. Of those, 11 are
names the product already registers, 1 is another branch's (`oms_atm_spvx_conf`, sim/atm-spvc),
8 first passed after this landing was verified and are deferred to the next one (`pnni_rte`,
`docsis_standalone_cm`, and six the IP support cycle of #346 had blocked), and the other 19 are
landed unchanged, with the child model one of them creates (`csma_ca`): 20 models. On main at
`86158b6b` the block reads registry 157, D1 213, D2 210, partial 144, no model 44, one short 79
(62 of them D2 at once), transceiver-free 22, 188 devices run with 3265 point-to-point and 3 radio
objects; with the landing it reads 177, 228, 225, 145, 28, 77 (50), 21, 202 with 3294 and 11.
Fifteen devices become model-complete, all D2: `sna_mainframe`, `wimax_attr_definer_adv`,
`eth4_slip4_discovery_server_adv` (`gna_discv_mgr`), and twelve Mobile IP and WLAN hosts and
routers that `mobile_ip_reg_mgr` completes. **Those 20
models, and the fifteen devices, are smoke-tested only**: each model reaches its wait state with
no error, each device runs 10 ms (the eight without a radio in the bulk case of
`netlab_device_coverage_tests`, the seven with one in its transceiver case, radios on a medium),
and nothing asserts what any of them does. No run opened a reference data file the export lacks
(`sim/docs/bulk-import.md` lists the nine its sources name, the three of them the full export of
2026-12-24 holds, and every model's cause). On its merge with `b508a437` (#368, `llm_mac`,
2026-12-30) the block above is `netlab_census --write` on the merged tree: main's block there reads
registry 158, D1 222, D2 219, partial 135, no model 44, one short 70 (53), transceiver-free 22, 197
devices run with 3505 point-to-point and 3 radio objects; with the landing 178, 237, 234, 136, 28,
68 (41), 21, 211 with 3534 and 11. The same fifteen devices move, and nothing else.

**Twelve of those fifteen are D2 by the census, and their Mobile IP cannot be reached yet** (finding
K162, 2026-12-30). `mip_ppp_wkstn_adv`, `mip_wlan_ethernet_slip4_adv`, the four `mipv6_*` hosts and
servers, and the six `wlan*_adv` routers and hosts are model-complete because `mobile_ip_reg_mgr`
is registered, and D2 means exactly that: every module's process model is registered. It does not
mean the module does anything. `mobile_ip_reg_mgr` waits until the node's `mobile_ip_mgr` wakes it,
and nothing in this product creates `mobile_ip_mgr`. The reference's IP creates it only when Mobile
IPv4 is configured on the node (`ip/ip_dispatch.pr.c:4491-4498`). So with Mobile IPv4 configured,
these devices send no registration. At their defaults the module stays idle in the reference as
well: on the four `mipv6_*` devices the attribute is absent, and on the other eight it is
`Disabled`. The census definition is unchanged. What the module does once woken is checked on its
own by `netlab_refport_tests "[mobile_ip]"`, between two stubs.

**Branch `sim/llm-mac-register` (`llm_mac`), on main `45aefdb7` (#346) and its merge with
`9b891423` (#347), 2026-12-25:** the block above is `netlab_census --write` on that tree, GCC 15.2.0
Debug ASan/UBSan. From main's block at `45aefdb7`: registry 157 -> 158, D1 213 -> 222, D2 210 ->
219, run 188 -> 197, point-to-point 3265 -> 3505, partially covered 144 -> 135, one short 79 -> 70
(of which D2 at once 62 -> 53). Exactly the nine devices `short llm_mac 9 9` named; no other line
moved. "The LAN model", above, says what each of them does. On its merge with `df06bc7d` (#352,
#353, 2026-12-26) `netlab_census --check` reports the block current, and the nine join the devices
#353 found running: of the 197 the transceiver case runs, the same 24 end on K173 and the token-ring
and FDDI stations end as before; the nine run the 10 ms. On its merge with `86158b6b` (#363, K173
closed) the block is still current and none of the 197 ends on K173: the two that end are the
token-ring and FDDI stations, by the reference's own code.

**Branch `sim/refport-discover-neighbour` (finding K173 closed), 2026-12-26:** no census figure
moves; what moves is what the devices do when run. Measured on this branch over main `df06bc7d`,
GCC 15.2.0 Debug ASan/UBSan, `netlab_device_coverage_tests`, "every device the transceiver mapping
unlocked runs through the kernel": the 24 devices that ended at t = 0 on K173 -- the 18 four-port
ATM gateways, `DSLAM_atm8_ip8_adv`, `ethcoax2_slip8_gtwy_adv`, `ethcoax_fddi_slip8_gtwy_adv`,
`ethcoax_fddi_tr_slip4_gtwy_adv`, `ethcoax_tr_slip8_gtwy_adv` and
`manet_gtwy_wlan_ethernet_slip4_adv` -- all run the 10 ms now, and none is left: the C shim's
process discovery keeps only the records whose module is connected to the searching one, as
`utilities/oms/oms_pr.ex.c:473-497` does. Of the 188 devices the loop runs, two end, the
token-ring and FDDI stations, by the reference's own code as before.

**Branch `sim/ip-arp-dispatch-i23` (finding I23 closed), 2026-12-25:** no census figure moves,
since no process model is added and none removed; what moves is what the devices do when run.
Measured on this branch over main `89b8d9a7`, GCC 15.2.0 Debug ASan/UBSan,
`netlab_device_coverage_tests`, "every device the transceiver mapping unlocked runs through the
kernel": none of the 188 ends on our ARP, where 76 did. 53 of those 76 run the 10 ms; 23 end on
finding K173 (ours: the C shim's process discovery drops the reference's neighbour test), and with
`DSLAM_atm8_ip8_adv` 24 do. That DSLAM was recorded below as ended by the reference's own code;
it is K173's. The token-ring and FDDI stations end as before. The 53 run idle as far as IP goes,
because the library's streams carry no `ip addr index` (finding K174); D3 for them is
`sim/modules/model/tests/test_ip_arp_devices.cpp`: two `ethernet_ip_station_adv`, the two
streams tagged by the test, resolve each other by ARP, and B receives A's three datagrams.
(K174 closed 2026-12-26 on branch `sim/device-stream-attrs`: the library's streams carry the node
models' `ip addr index`, 4022 streams in 214 devices, and the test no longer tags them.)

**The merge of `sim/ip-support` with main at `ebc859f7` (#337-#342, the multichannel
point-to-point mapping among them), 2026-12-25:** the block above is `netlab_census --write` on the
merged tree, GCC 15.2.0 Debug ASan/UBSan. Main's block at `ebc859f7` had registry 151, D1 120, D2
117, refused 3, partially covered 237, one short 31 (D2 at once 25), 95 devices run with 2130 /
2130 point-to-point, 31 / 31 bus and 2 / 2 radio objects. This branch's six models give registry
157, **D1 120 -> 213, D2 117 -> 210**, refused 3, partially covered 144, one short 79 (D2 at once
62), 188 devices run with 3265 / 3265, 47 / 47 and 3 / 3: the same 93 devices, all of them D2, as
on the merge with `2f9ccd69` below. The control, transceiver-free one-short devices, DID NOT
MOVE, 22. Run, 76 of the 188 end at t = 0 on finding I23: the 75 below and
`ethernet_pkt_analyzer_adv`, which main's #342 made buildable and which holds both our
`ip_dispatch` and our `ip_arp_v4`.

**The merge of `sim/ip-support` with main at `2f9ccd69` (#331-#336: the WLAN devices, SAR, the
ns-3 devices, the release build), 2026-12-25:** the block above is `netlab_census --write` on the
merged tree, GCC 15.2.0 Debug ASan/UBSan. Main's block at `2f9ccd69` had registry 151, D1 120,
D2 113, refused 7, partially covered 237, one short 31 (D2 at once 25), 91 devices run with
2119 / 2119 point-to-point, 31 / 31 bus and 2 / 2 radio objects. This branch's six models give
registry 157, **D1 120 -> 213, D2 113 -> 206**, partially covered 144, one short 79 (D2 at once
62), 184 devices run with 3254 / 3254, 47 / 47 and 3 / 3. The 93 devices are the 93 of the
paragraph below, by the same grouping. Two things differ from that merge, both main's #331: the
radio transceiver mapping now serves `manet_gtwy_wlan_ethernet_slip4_adv`'s radio statistic wires,
so the MANET gateway is D2 and runs, carrying the third radio pair, and refused stays 7 where it
was 9 -> 10; and the two WLAN devices are main's D2 already. The control, transceiver-free one-short
devices, DID NOT MOVE, 22. Run, the gateway holds our `ip_dispatch` and `ip_arp_v4` and ends at
t = 0 on finding I23 like the 74 below, so 75 of the 184 do.

**The merge of `sim/ip-support` with main at `2b2585c8` (#328-#330: the reference's WLAN MAC,
`manet_rte_mgr`, the ATM devices), 2026-12-24:** the block above is `netlab_census --write` on the
merged tree, GCC 15.2.0 Debug ASan/UBSan. Main's block had registry 149, D1 120, D2 111, refused 9,
partially covered 237, 89 devices run with 2118 / 2118 point-to-point and 31 / 31 bus objects. This
branch's six models (`dhcp_mgr`, `server_mgr`, `rrp_mgr`, `hsrp`, `hsrp_group`, `igrp`) give
registry 155, **D1 120 -> 213, D2 111 -> 203**, refused 9 -> 10, partially covered 144, 181 devices
run with 3248 / 3248 and 47 / 47. The 93 devices that became model-complete, by which of the six
their documents name (`hsrp` and `hsrp_group` are named by none; `rrp_mgr` creates them):
- 53 name `dhcp_mgr`, `igrp` and `rrp_mgr`: the gateways, layer-3 switches, one-armed routers,
  serial hubs and LLMs of the IGRP section, and with main's ATM models the eighteen
  `atm4_*_gtwy_adv`, the two `DSLAM_*` and `xDSL_ATM_uplink_adv`;
- 20 name `dhcp_mgr` and `server_mgr`: the eighteen hosts of "The host models", and with main's
  ATM models `atm_server_adv` and `atm_wkstn_adv`;
- 10 name `dhcp_mgr` and `igrp`: the clouds and the like;
- 8 name `dhcp_mgr`, `igrp` and `server_mgr`: the firewalls and the multihomed client and server;
- 1 names `igrp` alone, `serial64_hub_adv`; and 1 names `igrp` and `rrp_mgr`,
  `manet_gtwy_wlan_ethernet_slip4_adv`, with main's `manet_rte_mgr`.
So 69 of the 93 are this branch's alone (the paragraph below) and 24 need a model of main's as
well: 23 ATM devices and the MANET gateway. That gateway is D1 and not D2, the tenth refused by
name: its first radio statistic wire ("radio receiver.received power (W)") is refused as the two
WLAN devices' are. One short 31 -> 79 and its D2 share 25 -> 54; the control, transceiver-free
one-short devices, DID NOT MOVE, 22.
Running them (2026-12-25, GCC 15.2.0 Debug ASan/UBSan, `netlab_device_coverage_tests`, "every
device the transceiver mapping unlocked runs through the kernel"): within the case's 10 ms, 74 of
the 181 end at t = 0 on our ARP, every one holding both our `ip_dispatch` and our `ip_arp_v4`
(finding I23, four before this merge); the token-ring and FDDI stations end as before; and
`DSLAM_atm8_ip8_adv` ends by `ams_ipif_v4`'s own check, which finds eight call controls on its node
(`ams_ipif_v4.pr.c:4201-4207`; `sim/docs/atm.md`, "Where IP over ATM finds IP's module data").
Corrected 2026-12-25: that end is not the reference's own code. The search names the module it is
made from, and the reference keeps only processes in modules connected to it
(`utilities/oms/oms_pr.ex.c:473-497`), one call control; our C shim drops that test and finds all
eight (finding K173, ours; closed 2026-12-26, and the DSLAM runs).

**The merge of `sim/ip-support` (over `sim/host-models` and `sim/bus-k83`) with main #326,
2026-12-24:** the block above is `netlab_census --write` on the merged tree, from main's 128 / 109 /
102 / 80. Six models arrive: `dhcp_mgr` and `server_mgr` (the
host models, together) complete 18 devices, `igrp` completes 51, and `rrp_mgr`, `hsrp` and
`hsrp_group` complete none (every device naming `rrp_mgr` lacks another model). So registry 128 ->
134, D1 109 -> 178 and D2 102 -> 171 (all 69 have mapped transceivers), partial 230 -> 161, and
the devices run with transceivers 80 -> 149, holding 1983 -> 2880 point-to-point objects of each
kind (the 16 hosts with no coax MAC one apiece, igrp's 51 881) and 31 -> 39 bus ones (the two
coax hosts one apiece, the five coax gateways six). Under main's order of one instant, the
reference's since finding K72 closed, the seven coax devices among the 69 run like the rest:
on `sim/host-models` and `sim/ip-support` they had been refused by name under the old default
order. One short 33 -> 66 and its D2 share 25 -> 50 are devices that lacked two or more of the
six models and another, and now lack only the other (the branch sections name them); the control, transceiver-free one-short devices, DID NOT MOVE, 22. Each model's own
move, measured on its branch, is in its section above: "The host models", "The router
redundancy models", "IGRP".
**Branch `sim/ptp-multichannel` (point-to-point transceivers of several channels), 2026-12-24.**
The block above is `netlab_census --write` on this branch merged with main `8913dc99`. Against
main's block there (registry 151, D2 113, refused 7, 91 devices run, 2119 / 2119 point-to-point
objects): **D2 +4 and
refused -4**, the four devices whose point-to-point transceivers declare four channels and were
refused at `coverage.cpp:72` until this branch -- `ethernet_station_adv`, `ethernet_rpg_station_adv`,
`ethernet_pkt_analyzer_adv`, `ethernet8_switched_pkt_analyzer_adv`; **run with transceivers 91 ->
95**, and **2130 / 2130 point-to-point objects** (+11: one transmitter and one receiver object per
port, 1 + 1 + 1 + 8 ports; each object holds four channels). Registry, D1, partial, uncovered and
one short do not move: no process model was added. D3, each linked to a station, is
`sim/modules/model/tests/test_ptp_multichannel_devices.cpp`: the two stations and the RPG station
take every frame on channel 0, the switched analyzer forwards a station's frames to another on
channel 0 only, at one result for 1/2 partitions and 1/2/4 threads, and the packet analyzer's IP
stack ends the run at t = 0 (finding I23, as the device loop records for four other devices); on
every one, channels 1 to 3 are registered and never busy, which is what section 3 reads off the
reference's MAC. Refused 3 left: `ethernet2_bridge_adv` and the two jammers.

**The merge of `sim/ns3-devices` with main #331 (`cd13ea2c`, `sim/wlan-devices`), 2026-12-24:**
the block above is `netlab_census --write` on the merged tree, GCC 15.2.0 Debug. Main's block at
`cd13ea2c` (registry 149; #331 adds no model) with this branch's two process models,
`ns3_wifi_ax_ap` and `ns3_wifi_ax_sta`: registry 151, as before the merge, and every device figure
main's (D2 113, refused 7, 91 run with transceivers, 2 / 2 radio objects), since no device of the
library names either model.

**The merge of `sim/ns3-devices` with main #330 (`2b2585c8`), 2026-12-24:** the block above is
`netlab_census --write` on the merged tree, GCC 15.2.0 Debug: main's 149 and the same two
process models, `ns3_wifi_ax_ap` and `ns3_wifi_ax_sta`, so registry 151, and nothing else moves.

**The merge of `sim/ns3-devices` with main #328 (`bbf9565e`), 2026-12-24:** the block above is
`netlab_census --write` on the merged tree, GCC 15.2.0 Debug: main's 132 and the two process
models of `sim/docs/ns3dev.md`, `ns3_wifi_ax_ap` and `ns3_wifi_ax_sta`, so registry 134, and
nothing else. They are not the reference's models and no device of its library names either, so
no device figure moves. (The same two moved the registry 128 -> 130 on the branch's merge with
#326 (`0726a5b9`), and 121 -> 123 on the branch before that.)

**The merge of `sim/wlan-devices` with main at `2b2585c8` (#329 `manet_rte_mgr`, #330 the ATM
devices), 2026-12-24:** the block above is `netlab_census --write` on the merged tree. Against
main's block at `2b2585c8` (registry 149, D1 120, D2 111, refused 9, 89 devices run, 2118 / 2118
point-to-point objects) exactly this branch's moves, the same as in the paragraph below: D2 +2
and refused -2 (`wlan_station_adv`, `wlan_eth_bridge_adv`), run with transceivers +2, one more
point-to-point pair (the bridge's Ethernet port) and the 2 / 2 radio objects. Registry, D1,
partial, uncovered and one short are main's: this branch adds no model main lacks.

**Branch `sim/wlan-devices` (the library's WLAN devices), 2026-12-24.** Its figures are
`netlab_census --write` on this branch at `9ce09339`, before the merge above: `sim/wlan-mac` at
`627374eb` with main at `85aeb705` (#324, #325) merged in. Before it, main's block at `85aeb705`: registry 128, D1 109, D2
102, partial 230, one short 33, refused 7, 80 devices run, 1983 / 1983 point-to-point objects.
- **Registry +4 and D1 +2 are `sim/wlan-mac`'s** (its paragraph below): `wlan_dispatch`,
  `wlan_mac_hcf`, `ref:wlan_mac`, `ref:wlan_mac_interface`, and the two WLAN devices
  model-complete. Partial -2 and one short -2 are the same two devices leaving those rows.
- **D2 +2, and neither device is refused, where on `sim/wlan-mac` both were:**
  `wlan_station_adv` and `wlan_eth_bridge_adv`. A radio transceiver whose stream peer runs
  `wlan_dispatch` or `wlan_mac` maps to `wlan_radio_tx` / `wlan_radio_rx`, which register what the
  documents' radio statistic wires name (`radio transmitter.busy`, `radio receiver.received power
  (W)`, `.busy`, `.signal/noise ratio (dB)`), and it is created as a RATX / RARX object. Refused
  stays 7: the jammers' two reasons are reworded (below).
- **Run with transceivers 80 -> 82; 1984 / 1984 point-to-point (the bridge's Ethernet port) and a
  new column, 2 / 2 radio transmitters / receivers.** The D3 loop puts each WLAN device's radios
  on a radio medium of its own and runs it.
- **D3, each from its device document** (`sim/modules/model/tests/test_wlan_devices.cpp`): two
  `wlan_station_adv` deliver 41 of 41 frames over the medium, out of range deliver none, and give
  one result at 1, 2 and 4 threads; `wlan_eth_bridge_adv` is no destination of its own
  (`wlan_mac.pr.c:8415-8420`, the run ends in `oms_auto_addr_support` as the reference's does),
  drops what its WLAN port receives when it is no access point (`:6202-6219`), and as an access
  point bridges a station's 21 broadcasts to a library `ethernet4_switch_adv` (`:6094-6199`; the
  bridge's WLAN port, `ethernet.md` section 10), at one result per thread count. All of it under
  the kernel's default order of one instant, which since #326 is the reference's (K72, closed).
- **Rule (A), `process.md` section 5:** a device document's module runs `ref:<name>` where the
  registry holds it beside ours. It moves `wlan_mac_interface` and `wlan_mac`, pinned by a test;
  no figure moves, both names being registered either way.
- **Refused, by name, unchanged:** the two jammers (`jam_pulsed_adv`, `jam_sb_adv`), whose radio
  is served by a jammer process with the generic `dra_*` stages, not the WLAN pipeline.
- **The rest of the WLAN family, per model** (the registry of this block, 149 models, on the
  merge with main `2b2585c8`; `ref:<name>` counts): what each device still lacks before it is
  model-complete, and how many distinct process models it names.

  | device | models | lacks |
  |---|---|---|
  | `wlan_server_adv`, `wlan_wkstn_adv` | 13 | `dhcp_mgr`, `mobile_ip_reg_mgr`, `server_mgr` |
  | `wlan_ethernet_slip4_adv`, `wlan_fddi2_tr2_router_adv`, `mip_wlan_ethernet_slip4_adv`, `wlan_ethernet_router_adv`, `wlan2_router_adv` | 21-23 | `dhcp_mgr`, `igrp`, `mobile_ip_reg_mgr`, `rrp_mgr` |
  | `manet_gtwy_wlan_ethernet_slip4_adv`, `tdma_wlan_router_adv` | 20-21 | `igrp`, `rrp_mgr` |
  | `wimax_ss_wlan_router_adv`, `wimax3_bs_atm2_ethernet2_slip4_wlan_router_adv` | 21, 28 | `igrp`, `rrp_mgr`, `wimax_mac` |
  | `wimax_ss_ethernet_slip_wlan_router_adv` | 22 | `igrp`, `mobile_ip_reg_mgr`, `rrp_mgr`, `wimax_mac` |
  | `wimax_3sector_bs_atm2_ethernet2_slip4_wlan_router_adv` | 30 | the same and `oms_mux_demux_mac_interface` |
  | `wlan_fr2_a_router_adv` | 30 | the two frame-relay models (`frms_fr_ipif_v3`, `frms_frad_mgr_v2`), `dhcp_mgr`, `igrp`, `mobile_ip_reg_mgr`, `rrp_mgr` |
  | `a4_eth4_f2_fr4_slip4_tr4_w4_discovery_server_adv` | 26 | the two frame-relay models, `dhcp_mgr`, `gna_discv_mgr`, `igrp`, `server_mgr` |

  The IP stack, TCP, the routing protocols, the WLAN MAC and (since #330) the ATM models are all
  there; what is left is mostly the managers, and `manet_rte_mgr` is no longer among them (#329).
  Across the whole library on this registry, `dhcp_mgr` with `server_mgr` would complete 22
  devices, with `mobile_ip_reg_mgr` too 30, with `rrp_mgr` and `igrp` instead 98, and with all
  five 112. `dhcp_mgr` and `server_mgr` are ported on `sim/host-models`, which `sim/ip-support`
  carries with `igrp` and `rrp_mgr`; none of the four is on main at `2b2585c8`. In the reference,
  `mobile_ip_reg_mgr` is 620 lines with `mobile_ip_support.ex.c` 1570.

**The merge of `sim/atm-devices` with main at `ffccb44b` (#329, `manet_rte_mgr`), 2026-12-24:** the
block above is `netlab_census --write` on the merged tree. Main's block had registry 133 and the
rest as at `bbf9565e`; the branch's sixteen ATM models add what they added there, so registry 149
and every other figure as in the paragraph below.

**The merge of `sim/atm-devices` with main at `bbf9565e` (#327-#328, `sim/wlan-mac` among them),
2026-12-24:** the block above is `netlab_census --write` on the merged tree, GCC 15.2.0 Debug
ASan/UBSan. Main's block had registry 132, D1 111, D2 102, refused 9, partially covered 228, no
model at all 62, 80 devices run with 1983 / 1983. The branch's sixteen ATM models add what they
added on the earlier merges and nothing else: registry 148, D1 120, D2 111, partially covered 237,
no model at all 44, 89 devices run with 2118 / 2118. The one-short figures (31, 25, 22) and the
nine refused are main's.

**The merge of `sim/atm-devices` with main at `0726a5b9` (#326, finding K72 closed), 2026-12-24:**
`netlab_census --write` on the merged tree gives the same block as the merge below. Main's #326
moved no census figure of its own (registry 128, D1 109, D2 102, 80 devices run). What changed is
how the nine ATM devices are counted among the 89 run: under the lineage order, now the default,
the census case runs them for 10 ms instead of counting their layer's refusal by name.

**The merge of `sim/atm-devices` with main at `85aeb705` (#324-#325, `sim/tail-models-2` among
them), 2026-12-24:** the block above is `netlab_census --write` on the merged tree, GCC 15.2.0
Debug ASan/UBSan. Main's block had registry 128, D1 109, D2 102, partially covered 230, no model at
all 62, 80 devices run with 1983 / 1983 point-to-point objects. The branch's sixteen ATM models add
what they added on the merge below and nothing else: registry 144, D1 118, D2 111, partially
covered 239, no model at all 44, 89 devices run with 2118 / 2118. The one-short figures (33, 25,
22) are main's.

**The merge of `sim/atm-devices` with main at `baab1e51` (#320-#323), 2026-12-24:** the block
above is `netlab_census --write` on the merged tree, GCC 15.2.0 Debug ASan/UBSan. Main's block
had registry 126, D1 104, D2 97, 76 devices run with 1855 / 1855 point-to-point objects. The
branch adds its sixteen ATM models (the three of `sim/atm-k94-k95` and the thirteen of
`sim/atm-devices`) and nothing else: registry 142, D1 113, D2 106, partially covered 239, no model
at all 49, 85 devices run with 1990 / 1990. The nine are the ATM devices of
"The ATM devices' own models" below. The one-short figures (38, 30, 23) are main's: the
branch's models moved none of them on its own tree either (41, 32, 23 before and after them).

**Branch `sim/llm-manet` (`manet_rte_mgr`), 2026-12-24.** The block above is `netlab_census
--write` on this branch, which is `main` at `bbf9565e` (#328) plus the port (GCC 15 Debug).
Before it: registry 132, D1 111, D2 102, refused 9.
- **Registry +1:** `manet_rte_mgr`, generated by `op_mko` from `manet/manet_rte_mgr.pr.m` and
  carried verbatim (`sim/modules/refport/ref/src/manet_rte_mgr.pr.c`; its table and what this
  product does with it in `sim/modules/refport/src/refport_tail_models.cpp`). Its include closure
  added one header, `ip_observer.h`, and no support file.
- **Nothing else moves: D1 111, D2 102, one short 31, refused 9.** Fourteen library devices name
  the model and every one of them lacks at least two more: `dhcp_mgr`, `igrp`, `rrp_mgr`,
  `server_mgr` (branch `sim/ip-support`), `mobile_ip_reg_mgr`, `manet_dispatcher`, `wimax_mac`,
  `smart_mac`, `tdma_mac` (no branch). The nearest is `manet_gtwy_wlan_ethernet_slip4_adv`, which
  lacks only `igrp` and `rrp_mgr` beside it and is complete once `sim/ip-support` lands. So **no
  device document builds the model yet and it is not D3**: it is run on a node built by hand.
- **What it does with its defaults is wait.** `init` registers the process under protocol
  "manet_rte_mgr" and it blocks in `wait_for_ip` until IP notifies it, which the reference's IP
  does only on a node with OLSR enabled (`ip/ip_dispatch.pr.c:4436-4446`); with `AD-HOC Routing
  Protocol` None it stays there for the run. `netlab_refport_tests [manet_rte_mgr]`
  (`sim/modules/refport/tests/test_tail_models.cpp`) asserts that, the registry record as IP
  looks for it, the `.pr.m`'s `OLSR Parameters` defaults, the no-transition stop for any other
  interrupt in that state, and the same result at 1, 2 and 4 threads over one and two partitions.
- **Not reached, by name.** The child `olsr_rte` is not ported, and op_pro_create of it would be
  refused by the registry; but nothing in this product gets that far: our IP does not read
  `manet_mgr.AD-HOC Routing Protocol` and sends no notification, and the reference-layout view of
  its module data (`sim/modules/refport/src/ref_ip_rte_view.c`) leaves `manet_info_ptr` nil, which
  `manet_rte_mgr.pr.c:122` dereferences unchecked. OLSR on a device is therefore not refused by
  name today, it is silently not started -- the open item of this port.

**Branch `sim/wlan-mac` (the reference's WLAN MAC), 2026-12-24.** The block above is
`netlab_census --write` on this branch, which is `main` at `d9088eb6` (#322) plus
`sim/wlan-dcf-two-station` at `eef8adf2`. Before it: registry 126, D1 104, D2 97, refused 7.
- **Registry +4:** `wlan_dispatch`, `wlan_mac_hcf`, and the reference's `wlan_mac` and
  `wlan_mac_interface`. The last two are registered as `ref:wlan_mac` and
  `ref:wlan_mac_interface`, because the wireless module owns both names; reference code that
  creates a model by name gets `ref:<name>` first.
- **D1 +2:** `wlan_dispatch` was the one model short for `wlan_station_adv` and
  `wlan_eth_bridge_adv`, and the "one model short" line for it is gone.
- **D2 does not move, and the refused list grows by both devices.** The device builder refuses
  each at its first radio statistic wire ("radio receiver.received power (W)"): the device
  document cannot carry a radio medium, and the same reason already stands against `jam_sb_adv`.
- **`wlan_station_adv`'s layout does run, built by `WlanBuilder`'s reference layout.** In
  `netlab_validate_case_wlan_dcf_two_station_refmac` it agrees with the reference's capture on
  all 29 statistics, but under the reference's order of one instant only (finding K72). The
  census does not count it D3, because no device document builds it.
- **Unchanged:** D2 97, 76 devices run, 1855 / 1855.

**The merge of `sim/dist-and-dispatch` (staged at `1c2e7649`, with main #316-#318) with main #319,
2026-12-23:** the block above is `netlab_census --write` on the merged tree, and it is the
branch's own measurement on its merge with `eb39edd2`, below -- registry 126, D1 104, D2 97,
refused 7, 76 devices run with 1855 / 1855 point-to-point objects -- unchanged: #313-#319 moved no
figure. Main's last generated block had 121 / 101 / 95 / refused 6 / 74 and 1853; the difference is
the Raw Packet Generator's five models and the three devices they complete (two of them D2; the
third, `ethernet_rpg_station_adv`, refused for its four-channel transceivers).

**The merge of branch `sim/dist-and-dispatch` with `main` at `eb39edd2` (after #311-#312, which
brought `sim/bus-devices`),** measured on the merged tree on 2026-12-23 by
`netlab_device_coverage_tests`, GCC 15.2.0 Debug ASan/UBSan, and not added up: the five coax
devices whose bus transceivers `sim/bus-devices` maps are not the Raw Packet Generator's, so this
branch's figures in the left-hand column of the first table below, with D2 and D3 92 -> 97 and
nothing else moving. The refused list is seven.

| | this merge | `main` at `eb39edd2` | this branch before it |
|---|---|---|---|
| process models in the registry | **126** | 121 | 126 |
| **D1** model-complete | **104** | 101 | 104 |
| **D2** buildable today | **97** | 95 | 92 |
| **D3** exercised by a test | **97**; the five coax devices are exercised only under the reference's order of one instant | 95 | 92 |
| partially covered | 230 | 233 | 230 |
| no model at all | 67 | 67 | 67 |
| exactly one model short | 38 | 41 | 38 |
| ...of which D2 the moment that model lands | 30 | 32 | 30 |
| ...of which transceiver-free | **23** | **23** | **23** |

**Main's own account of #312:** the merge of branch `sim/bus-devices` (bus transceivers in device
documents) with `main` at `1fb33b5d` (#308, the tail), measured on that merged tree, had main's
figures of the day with D2 and D3 90 -> 95 -- the five coax devices -- and nothing else moving.

**Branch `sim/atm-devices` (the ATM devices' own models), off `sim/atm-k94-k95` at `d022b7dc`,**
measured on the branch's tree by `netlab_device_coverage_tests`, GCC 15.2.0 Debug ASan/UBSan. Two
steps: first `ams_aal_disp_v3`, `ams_atm_call_control`, `ams_atm_signaling` and `ams_atm_rte`, then
`ams_ipif_v4`, `ams_traf_gen_v3` and `ams_traf_sink_v3`. Six more models no document names --
the router's distance-vector child and the five a signalled call creates -- take the registry to
137 and move nothing else. They move `d022b7dc`'s figures (the merge paragraph under the second
table below) as follows:

| | after the seven | after the four | `d022b7dc` |
|---|---|---|---|
| process models in the registry | **131** (137 with the six) | 128 | 124 |
| **D1** model-complete | **110** | 107 | 101 |
| **D2** buildable today | **104** | 101 | 95 |
| partially covered | 242 | 245 | 251 |
| no model at all | 49 | 49 | 49 |
| exactly one model short | 41 | 43 | 41 |
| ...of which D2 the moment that model lands | 32 | 34 | 32 |
| ...of which transceiver-free | **23** | **23** | **23** |

The four complete the ATM switches and clouds, and the three the two UNI devices and the ATM
station; "The ATM devices' own models" below has the move per model.

**The merge of branch `sim/bus-devices` (bus transceivers in device documents) with `main` at
`1fb33b5d` (#308, the tail),** measured on the merged tree on 2026-12-23 by
`netlab_device_coverage_tests`, GCC 15.2.0 Debug ASan/UBSan, and not added up: `main`'s figures
in the left-hand column of the first table below, with D2 and D3 90 -> 95 -- the five coax
devices, whose bus transceivers that branch maps -- and nothing else moving.

| | this merge | `main` at `1fb33b5d` |
|---|---|---|
| process models in the registry | **121** | 121 |
| **D1** model-complete | **101** | 101 |
| **D2** buildable today | **95** | 90 |
| **D3** exercised by a test | **95**; the five coax devices are exercised only under the reference's order of one instant | 90 |
| partially covered | 233 | 233 |
| no model at all | 67 | 67 |
| exactly one model short | 41 | 41 |
| ...of which D2 the moment that model lands | 32 | 32 |
| ...of which transceiver-free | **23** | **23** |

The left-hand column is the MERGE of branch `sim/dist-and-dispatch` (the Raw Packet Generator's
five models, below) with main at `1b2e0c4f` (after #308-#310), measured on the merged tree on
2026-12-23 and not added up: the three devices that name `rpg_dispatcher` are none of the tail's,
so from the next column registry 121 -> 126, D1 +3, D2 and D3 +2 (the two workstations;
`ethernet_rpg_station_adv` is refused for its four-channel transceivers), one short and partially
covered -3, and no model at all and the control unchanged. The refused list is twelve.
The second column is the MERGE of the tail branch with main at `33f1a1ae` (after #307,
`sim/bus-objects` and `eth_mac_v2`), measured on the merged tree on 2026-12-23 and not added up:
the five coax devices `eth_mac_v2` completes are none of the tail's, so registry, D1, one short
and partially covered move by main's five and D2, D3, no model at all and the control do not (all
five carry bus transceivers; main's own account follows the table).
The third column is the MERGE of the tail branch with main at `0a688ca3` (after #304-#306),
measured on the merged tree on 2026-12-23 and not added up: main's four models since the
previous merge (`fddi_mac_interface`, `Plane`, `ip_traf_gen`, `ip_vpn_config`, six devices, in
"Four moves on 2026-12-23" below) and the tail's thirteen devices share none, and no device lacked
a model of each. The fourth column is the MERGE of the tail branch (`sim/tail-models`, both rounds) with main
after `fddi_mac_v4` (#301), measured on the merged tree on 2026-12-23 and not added up: the
twelve FDDI bridges and switches and the tail's thirteen devices share none, no device lacked a
model of each, and the figures came out the sum of the two moves -- which running the test, not
arithmetic, is what showed. Main's own figures for `fddi_mac_v4` alone are in "The fifth
2026-12-22 move" below (D1 77, D2 73). The fifth and sixth columns are the tail branch measured on its
own tree, after its second round and its first; "The tail" and "The tail, second round" below say
what moved and why. Measured by `netlab_device_coverage_tests` on this machine, GCC 15.2.0, the development build
(`-DCMAKE_BUILD_TYPE=Debug`, ASan and UBSan on). The seventh column is the MERGE of the two
branches that moved the census on 2026-12-22 -- `tr_mac_interface` (tree `14d76db8`, one device)
and the three models generated by `op_mko` (branch `sim/k58-and-igrp`, fourteen devices) -- and
it was measured on the merged tree, not added up; the eighth column is where both started. The
test prints the whole census, so these figures are reproduced by running it.

| | devices, `sim/dist-and-dispatch` merged with main at `1b2e0c4f` | the merge with main at `33f1a1ae` | the merge with main at `0a688ca3` | the merge with `fddi_mac_v4` | the tail's second round | the tail's first round | before the tail, the merge below | earlier on 2026-12-22, tree `3e82bf15` | on 2026-12-21, tree `21cbca89` |
|---|---|---|---|---|---|---|---|---|---|
| in the library | **401** | 401 | 401 | 401 | 401 | 401 | 401 | 401 | 401 |
| **D0** module-less | **4** | 4 | 4 | 4 | 4 | 4 | 4 | 4 | 4 |
| **D1** model-complete | **104** | 101 | 96 | 90 | 78 | 73 | 65 | 50 | 47 (33 before `tr_mac_op_v2`) |
| **D2** buildable today | **92** | 90 | 90 | 84 | 72 | 67 | 61 | 46 | 44 (30; 8 before the transceiver mapping, below) |
| **D3** exercised by a test | **92**: the next column's 90 and the two RPG workstations, each run to `sink` (below) | 90: the next column's 90; the five coax devices main's `eth_mac_v2` completes are not D2 (below) | 90: the next column's 84 and main's six (below); eight of the twelve FDDI bridges and switches now complete a spanning tree with their twin (finding K81, closed) | 84: the next column's 72 and the twelve FDDI bridges and switches, run joined to their twin, which did not then complete a spanning tree (finding K81) | 72, of which 6 telecom devices have no exchange to make and the 11 tail devices are run alone (below) | 67 | 61 | 46 | 44 |
| partially covered | **230** | 233 | 238 | 241 | 253 | 254 | 254 | 255 | 257 |
| no model at all | **67** | 67 | 67 | 70 | 70 | 74 | 82 | 96 | 97 |
| exactly one model short | **38** | 41 | 46 | 52 (the 65 of `fddi_mac_v4` less the tail's 13) | 63 | 68 | 76 | 91 | 87 |
| ...of which transceiver-free | **23** | 23 | 23 (26 less main's three: `Plane`, `ip_vpn_config`, `IP VPN Config`) | 26 | 26 (31 less the five the second round completed) | 31 | 36 | **36** | **36** |

On the merge of that tree with branch `sim/atm-k94-k95` (the ATM family's three models,
2026-12-23, measured): registry 124, partially covered **251**, no model at all **49**, and every
other row of the left-hand column unchanged. Merged again with `main` at `eb39edd2` (#310-#312,
`sim/bus-devices` among them), measured: the same, and D2 **95** from `sim/bus-devices`' five coax
devices, which share none with the ATM family's seventy. The ATM paragraph below has the move.

The tail's third round (`sim/tail-models-2`, `serial_hub` and then `oms_failrec`) had its own
left-hand column in this table on its branch, measured on its merge with `main` at `eb39edd2`; when
that branch met `sim/dist-and-dispatch` (2026-12-23) both had replaced the same column, so the tail's
is kept here as a paragraph: D1 **106**, D2 **100**, D3 **100** (the next column's 90, the five coax
devices of `sim/bus-devices`, exercised under the reference's order of one instant, the four serial
switches, each joined to three routers of this product's IP, and `Failure Recovery`), partially
covered 233, no model at all 62, one short 36, transceiver-free **22**. "The tail, third round"
below says what moved; the block above is the two branches together.

The census of branch `sim/bus-devices` before this merge, measured on that branch and its merges
with `sim/bus-objects` (kept as it was written):

Measured by `netlab_device_coverage_tests` on this machine, GCC 15.2.0, the development build
(`-DCMAKE_BUILD_TYPE=Debug`, ASan and UBSan on). The left-hand column is branch
`sim/bus-devices` (bus transceivers in device documents) merged with the second column, which is
the MERGE of `main` at `0a688ca3` (`fddi_mac_v4`, then `fddi_mac_interface`, `Plane`,
`ip_traf_gen` and `ip_vpn_config`) with branch `sim/bus-objects` (`eth_mac_v2`); both were
measured on their merged trees on 2026-12-23 and not added up. The third column is `main` at
`0a688ca3`; the fourth `sim/bus-devices` merged with the previous `main`, `e1029afa`, earlier the
same day; the fifth and sixth the two branches on their own. The test prints the whole census,
so these figures are reproduced by running it.

| | devices | `sim/bus-objects` merged with `main` at `0a688ca3` | `main` at `0a688ca3` | `sim/bus-devices` merged with `main` at `e1029afa` | bus transceivers in device documents, branch `sim/bus-devices`, alone | with `eth_mac_v2`, branch `sim/bus-objects`, alone | earlier on 2026-12-22, tree `3e82bf15` | on 2026-12-21, tree `21cbca89` |
|---|---|---|---|---|---|---|---|---|
| process models in the registry | **108** | 108 | 107 | 104 | 103 | 103 | 98 | - |
| in the library | **401** | 401 | 401 | 401 | 401 | 401 | 401 | 401 |
| **D0** module-less | **4** | 4 | 4 | 4 | 4 | 4 | 4 | 4 |
| **D1** model-complete | **88** | 88 | 83 | 82 | 70 | 70 | 50 | 47 (33 before `tr_mac_op_v2`) |
| **D2** buildable today | **84** | 79 | 79 | 78 | 66 | 61 | 46 | 44 (30; 8 before the transceiver mapping, below) |
| **D3** exercised by a test | **84**, of which 6 have no exchange to make and the five coax devices are exercised only under the reference's order of one instant (below) | 79 | 79 | 78 | 66 | 61 | 46 | 44 |
| partially covered | 234 | 234 | 239 | 237 | 249 | 249 | 255 | 257 |
| no model at all | 79 | 79 | 79 | 82 | 82 | 82 | 96 | 97 |
| exactly one model short | 54 | 54 | 59 | 60 | 71 | 71 | 91 | 87 |
| ...of which D2 the moment that model lands | 43 | 43 | 43 | 49 | 60 | 60 | 75 | - |
| ...of which transceiver-free | **33** | **33** | **33** | **36** | **36** | **36** | **36** | **36** |

**The left-hand column is `sim/bus-devices` merged with the second, measured on the merged tree
(2026-12-23), not added.** It is the second column with D2 and D3 79 -> 84, the five coax
devices, and nothing else moving; the control 33, as on `main` (moved there by `Plane` and
`ip_vpn_config`, which have no transceivers; the five coax devices have bus transceivers).

**The second column is `main`'s figures and the five coax devices, and that it is was found by
running it.** Against `main` at `0a688ca3`: registry 107 -> 108, D1 83 -> 88, one short 59 -> 54 and
partially covered 239 -> 234 -- `ethcoax_station_adv` and the four `ethcoax<N>_bridge_adv`, which
share no device with the models `main` added -- and D2, one-short D2, no model at all and the
control (33, moved on `main` by `Plane` and `ip_vpn_config`) unchanged, because all five coax
devices carry bus transceivers.

**The bus-devices column (branch `sim/bus-devices`, 2026-12-23, measured on that branch from the
`eth_mac_v2` column, before the merge, by `netlab_device_coverage_tests`, GCC 15.2.0 Debug ASan/UBSan; the
coordinator re-measures on the merge).** A bus transceiver in a device document now maps
(`model/src/coverage.cpp`, `transceiver_model`, the `Medium::Bus` case): one channel whose packet
formats include `ethernet` is `eth_bus_tx` / `eth_bus_rx`, and anything else is refused by name
-- a channel count other than one, or no `ethernet` format (the DOCSIS cable transceivers).
`model::instantiate_device` builds such a device with its transceivers on no bus, and
`model::instantiate_network` builds the bus link objects a network document names, the medium
behind each, and the taps, putting a segment and every device tapped onto it in one partition.
**D2 61 -> 66: exactly the five coax devices.** Nothing else moves -- D1, one short, one-short D2,
partially covered and no model at all are unchanged, because no model landed -- and **the
control did not move: 36.** Of the 31 library devices with bus transceivers, the other 26 are not
model-complete: 19 have transceivers that map and lack models (`dhcp_mgr`, `igrp`, `rrp_mgr`,
`server_mgr`, the ATM and Frame Relay stacks), and 7 are DOCSIS devices whose
transceivers are refused as well as lacking `docsis_cm` / `docsis_cmts`. So the unlock beyond
the five is **0 now**; when their models land, those 19 are not blocked by the transceivers. Any of
the 276 devices `bus_calls.py` counts as naming a bus-asking model that is not among these 31 has
no bus transceiver, and this mapping does not touch it.

**D3 for the five is claimed on what they do, under one condition.** `model/tests/test_coax_devices.cpp`:
three `ethcoax_station_adv` built from their device document on one segment from a network
document, 50 frames each, every frame received where it was addressed, collisions on every
station, the receive-only listener receiving nothing and its deference following the carrier;
each of the four `ethcoax<N>_bridge_adv` between two segments, every frame from a station on the
first segment forwarded to a station on the second, after it was sent, the bridge's own
`Traffic Forwarded` counting each; and the bridged network identical at 1, 2, 4 and 8 threads and
1, 2 and 4 partitions. **These needed the reference's order of one instant, which is the
kernel's since 2026-12-23** (finding K72, closed). Until then they ran under a switch, and under
the kernel's own order the reference's coax MAC was refused by name before the run: in a bridge
it segfaulted in the address package, and in the library station the MAC interface, created
before the MAC, ended the run for want of one. The refusal and the switch are deleted. A queue now gets the subqueues its process model declares
(`bridge_dispatch_v2`: 2), without which every data frame a document-built bridge received was
dropped at the insert; the token-ring bridges, which also run `bridge_dispatch_v2`, kept every
pin.

**The `eth_mac_v2` column (branch `sim/bus-objects`, measured on that branch from the left-hand
column; the coordinator re-measures on the merge).** The coax MAC, generated from
`ethcoax/eth_mac_v2.pr.m` by the reference's `op_mko`, is the last model `ethcoax_station_adv`
and the four `ethcoax<N>_bridge_adv` lacked: registry 102 -> 103, D1 65 -> 70, one short
76 -> 71, partially covered 254 -> 249. **D2 does not move, and neither does D3**: all five carry
bus transceivers, and `model/src/coverage.cpp` (`transceiver_model`, the `Medium::Bus` case)
refuses a bus transceiver in a device document, because the medium the taps share is a network
object the document cannot carry. The MAC itself is exercised -- on this product's bus, built
by `ethernet::EthBuilder::add_coax_station` with `StationOptions::mac_model`, by
`model/tests/test_eth_coax_mac.cpp` (deference, collision and jam, backoff, late collision, and
an agreement with `ethernet_mac_v2` over seven scenarios) -- but that is a station built by the
builder, not one of the five library devices. **The control did not move: 36.**

The three paragraphs that follow each describe one branch's move from the seventh column, with
that branch's own intermediate figures (54, 64 and 51 for D1); the sixth column is what the
two give together, 50 + 14 + 1.

**The third 2026-12-22 move is `tr_hub_proc`, and it is the first model ported from C the
reference's own tool generated** (see "The models that ship without C" below). It is the only
process of the four `tr*_hub_adv` devices, which is the whole move: D1 50 -> 54, D2 46 -> 50,
no model at all 96 -> 92, one short 91 -> 87 with nothing joining the list because no other
device names the model, and the registry 98 -> 99. **The control did not move**: 36
transceiver-free one-short devices before and after, as it must be when every device that moved
has transceivers. D3 46 -> 50 is claimed on an exchange and not on a run: a case of
`netlab_device_coverage_tests` joins each of the four library hubs by duplex links to three
clients on its first, second and last port and asserts where each client's frame arrives, when,
and what the hub's own `Traffic Forwarded` statistic recorded -- port 0 to port 1, port 1 past
every unconnected port to the last, the last wrapping to port 0, each hop the link's 1 us and
the 1 ms a 16000-bit frame takes at the link's 16 Mbit/s. (On the branch alone that pin was
160 us: a library transceiver that states no rate ran at the receiver model's 100 Mbit/s,
finding K79, now closed. The
token-ring devices' work found and fixed the same thing in `Network::add_link` first, and on
the merge the pin became the 1 ms without a line of the hub changing.) One limit, asserted
rather than left out: a hub with a client in another partition is refused by name
(`refport/tests/test_tr_hub.cpp`), because under the reference's default "transmission
efficiency" the hub hands a frame to the far module directly.

**The fourth move, the same day, is `fddi_hub_proc` and `telecom_switch`**, both generated the
same way: registry 99 -> 101, D1 54 -> 64, D2 50 -> 60, no model at all 92 -> 82, one short
87 -> 77, and the control 36 -> **36**. Measured in two steps, each by
`netlab_device_coverage_tests`, and the intermediate figures are the ones in the paragraph above.

- **The four `fddi*_hub_adv` hubs are D3 on the same exchange as the token-ring ones** -- the
  same case, the same three clients, the frame followed from port to port and the hub's
  statistic read. `fddi_hub_proc` brought two of the reference's support files with it
  (`fddi_notif_log_support`, `fddi_support`). What it is NOT is evidence about FDDI: there is no
  `fddi_mac_v4` here, the clients are the test's and the frame is a format the test declares
  with the one field the hub reads. It differs from the token-ring hub in one observable way,
  asserted in `refport/tests/test_tr_hub.cpp`: its statistics divide by a literal 100 Mbit/s
  and ignore the link's rate, which it reads and never uses.
- **The six `telecom_*` devices are counted D3 by this document's definition and exchange
  nothing, because in the reference they do nothing.** `telecom_switch` is one state with no
  executives; the devices exist for the reference's pricing views. The case that runs them
  sends a frame down a link into each and asserts that the device's own receiver takes it in,
  that the process is invoked for it and ends where it began, and that nothing leaves. Anyone
  reading "61 devices exercised" should subtract these six before concluding anything about
  traffic: **the devices that pass traffic a test follows are the eight hubs here and the
  token-ring devices of "The token-ring devices on a link" below.** The rest are as they
  were -- run standing alone.

**The fifth 2026-12-22 move is `fddi_mac_v4`, the FDDI MAC**, generated by `op_mko` like the
hubs (its blocker was `OPC_TIME_INVALID`, which `opnet.h` now has and
`sim/tools/opnet/census/constants_vs_kernel.py` checks against the kernel's header). Measured on
the merge with the token-ring devices, by `netlab_device_coverage_tests` under GCC 15 Debug:
registry 102 -> 103, **D1 65 -> 77, D2 61 -> 73**, one short 76 -> 65 (the twelve leave and
`fddi_station_adv` joins, now lacking only `fddi_mac_interface`), one-short D2 60 -> 49,
partial 254 -> 242, uncovered 82 unchanged, and **the control 36 -> 36**. Per device, the twelve
are `fddi2_bridge_adv`, `fddi4_bridge_adv`, `fddi8_bridge_adv`, `fddi16_bridge_adv`,
`fddi16_switch_adv`, `fddi64_switch_adv`, `fddi16_layer4_switch_adv`,
`fddi64_layer4_switch_adv` and the four `eth*_fddi*_tr*_switch_adv`; each lacked this model
alone. It brought one support file with it, `fddi_addr_resolve_sup_v4`.

- **What D3 means for the twelve.** Each is instantiated and run through the kernel with its
  transceiver statistics asked of the running modules (`ran` 53 -> 65, 1552 -> 1848 point
  transmitters and receivers), and each is joined to its twin by a link on its first FDDI port,
  where the linked MAC of both settles in `SWITCHED` and becomes its bridge's one port. **Eight
  complete a spanning tree** with their twin (root, root port, cost 19, both ports forwarding,
  three BPDUs each way in the first second) since 2026-12-23: until then the bridge's first BPDU
  ended the run in the MAC's own words ("Unable to set field in new MAC frame.") because our
  packet layer refused the bridge identifier in a 16-bit address field, which the reference
  stores whole (finding K81, closed, measured by one VM probe). The four
  `fddi*_switch_adv`/`fddi*_layer4_switch_adv` complete the same tree since 2026-12-23. They
  stopped first, in our bridge, with both bridges at -3: their node models put the bridge module
  before the MACs, and under the kernel's old order of one instant the bridge read its ports
  before any MAC had registered an address (finding K72, closed).
- **The FDDI hubs are now evidence about FDDI.** `refport/tests/test_fddi_ring.cpp` puts
  stations running the reference's MAC on the reference's hub, one duplex link per port: every
  MAC sees no `MAC Parameters` at the far end, turns itself Shared as the source says a MAC
  facing a hub does, the hub's port order numbers the ring, one station spawns the token and the
  addressed station receives each frame. The same file runs rings without a hub (shared and
  switched, a mode disagreement resolved, two rings, an unconnected MAC, a token blocked and
  re-injected three times), across thread and partition counts with the ring in one partition,
  and pins the refusal of two rings in two partitions (the model keeps network-wide state at
  file scope, finding K80). Times there are regression pins of this build, not reference figures,
  except the switched-mode delivery, which is the source's arithmetic.

**Four moves on 2026-12-23, all models generated by `op_mko`, and the control moves for the
first time.** Measured one at a time on the merge of `sim/fddi-stp` with `origin/main` of that
day, by `netlab_device_coverage_tests` under GCC 15 Debug:

- **`fddi_mac_interface`**, the layer between `fddi_station_adv`'s source and its MAC and the one
  model that device lacked (`refport/ref/src/fddi_mac_interface.pr.c`, the same FSM as
  `tr_mac_interface`): registry 103 -> 104, **D1 77 -> 78, D2 73 -> 74**, one short 65 -> 64,
  one-short D2 49 -> 48, partial 242 -> 241, uncovered 82, the control 36 -> 36. D3: the device
  runs through the kernel with its transceivers (`ran` 65 -> 66, 1848 -> 1849 point
  transmitters and receivers), and two of them on a 100 Mbit/s link deliver to each other: 150
  packets each in 0.5-2.0 s, every one after 14.9 us, which is (1000 + 160 bits) / 1e8 plus the
  3.3 us the switched MAC adds (`fddi_mac_v4.pr.c`). Unlike its token-ring twin it picks the other
  station as the destination -- the line that leaves `tr_mac_interface` at -4 (finding K76) seeds
  its variable first here (`fddi_mac_interface.pr.c:409-413`). No reference run of two FDDI
  stations exists; the delay is the source's arithmetic.
- **`Plane`**, the one process of the HLA tutorial's `Plane` node (`refport/ref/src/Plane.pr.c`):
  registry -> 105, **D1 -> 79, D2 -> 75**, one short -> 63, one-short D2 -> 47, partial 241,
  uncovered 82 -> 81, and **the control 36 -> 35**: `Plane` has no transceiver, so it was one of
  the 36 transceiver-free one-short devices, and completing it is that set's only change. D3 is
  what the model does before its first regular interrupt: `init` keeps the node's object id and
  the process waits. Its `.pr.m` asks for a regular interrupt every 1.0 s, whose one action is
  `op_ima_obj_pos_get` (`Plane.pr.c:153`). Refused by name until 2026-12-23; now answered as the
  reference answers it, measured on the reference by one probe (latitude, longitude, altitude and
  the geocentric point on a sphere of 6378137 m; a module refused with a recoverable error), from
  the node's `x position`, `y position`, `altitude` and `trajectory`, which the registry copies
  from the network document (finding K84 is where our metre grid has to be placed).
  `refport/tests/test_plane.cpp` runs it past four regular interrupts and asserts the six figures
  of a probe node.
- **`ip_traf_gen`**, the raw-IP source and sink above `ip_encap_v4` (`refport/ref/src/ip_traf_gen.pr.c`):
  registry -> 106, **D1 -> 81, D2 -> 77** -- `ethernet_ip_station_adv` and `ppp_ip_station_adv`,
  which lacked only it -- one short -> 61, one-short D2 -> 45, partial -> 239, uncovered 81, the
  control 35 (both have transceivers; `ran` -> 68, 1851 point transmitters and receivers). D3:
  each device runs with the model in its `wait` state after registering, and
  `refport/tests/test_ip_traf_gen.cpp` asserts what it does with what IP hands up (one delay
  sample per packet, creation to arrival; the size, then 0). Its default is no flows. **A flow
  runs since 2026-12-23**: reading one loads two distributions through `oms_dist_load`, whose first
  call asks the kernel for the installation's PDF file names, `prg_tfile_name_list_get`
  (`refport/ref/src/oms_dist_support.ex.c:525`). Answered on two branches independently and the
  same way (finding K85, closed): the VM image holds the 22 `.pd.s` files (twice, none in our
  extraction), and the kernel answered a probe with those 22 names in that order, which is what
  the C shim returns. `refport/tests/test_ip_traf_gen.cpp` runs two flows and asserts each
  packet's time, size, destination and ToS, and a `constant (0.5)` flow's send times (`:222`,
  `:270-282`). A file type other than the simulation PDFs is still refused by name.
- **`ip_vpn_config`**, the VPN configuration object (`refport/ref/src/ip_vpn_config.pr.c`, with the
  reference's `ip_vpn_support.ex.c` and `ip_vpn_conf_log_support.ex.c` taken verbatim): registry
  -> 107, **D1 -> 83, D2 -> 79** -- the utility nodes `ip_vpn_config` and `IP VPN Config`, one
  module each, so uncovered 81 -> 79 -- one short -> 59, one-short D2 -> 43, partial 239, and
  **the control 35 -> 33** (no transceivers). D3: each runs to `parse` after five self
  interrupts at t = 0, and `refport/tests/test_ip_vpn_config.cpp` asserts the maximum number of
  tunnels it publishes (32, or the simulation attribute) and the empty tunnel list. A tunnel is
  not exercised: its notification goes to the IP modules of the two end nodes, which is
  `ip_rte_v4`'s VPN child and not in this product.
- **The Raw Packet Generator**, five models generated by op_mko (`refport/ref/src/rpg_dispatcher.pr.c`,
  `rpg_mgr`, `rpg_flow`, `rpg_source`, `rpg_onoff_source`, with `rpg.h` taken verbatim): registry
  107 -> 112, **D1 83 -> 86, D2 79 -> 81** -- the three devices that name `rpg_dispatcher`, which
  lacked only it; `ethernet_rpg_station_adv` is D1 and refused by the mapping for its four-channel
  transceivers, as `ethernet_station_adv` is -- one short 59 -> 56, one-short D2 43 -> 41, partial
  239 -> 236, uncovered 79, the control 33 (all three have transceivers; `ran` -> 70, 1853 point
  transmitters and receivers). D3: each workstation runs the dispatcher to `sink` over its one
  `ip_encap_v4` in four invocations at t = 0 (`model/tests/test_device_coverage.cpp`). The
  Ethernet one's run then ends at t = 0, by our own ARP, which does not know the module data
  record our `ip_dispatch` publishes (finding I23; `spec-ethernet-arp.md` item 26) -- ours, not the
  reference's. `refport/tests/test_rpg.cpp` runs a Sup-FRP arrival process: rpg_mgr spawns its M
  sources (M from the reference's formula), the packets go to IP from the start time with the
  configured size, destination and ToS, and what comes back is sunk with its delay.
  `wlan_dispatch` was not reached: its two children, the reference's `wlan_mac` and
  `wlan_mac_hcf`, need `op_prg_mt_mutex_create` (`wlan_mac.pr.c:1622`, `wlan_mac_hcf.pr.c:1834`)
  and `op_pk_fd_set_ptr` (`:3074`, `:2934`; K6), both refused.

The control's first moves, 36 -> 35 -> 33, are the three transceiver-free devices among these
five models' (`Plane`, `ip_vpn_config`, `IP VPN Config`); it moved because those devices were
completed, not because the transceiver mapping changed.

**The last move, 2026-12-22, is one model and one device.** `tr_mac_interface`, the layer above
the MAC in `tr_station_adv` and the only model that device lacked, is ported (how is in "The
token-ring devices on a link" below). D1 50 -> 51, D2 46 -> 47, D3 46 -> 47, partially covered
255 -> 254, one short 91 -> 90, registry 98 -> 99. **The control held: transceiver-free one-short
devices, 36 before and 36 after** -- `tr_station_adv` has a transmitter and a receiver, and no
other device names the model.

The registry, assembled from **every** registration entry point in the tree, held **97** process
models when the resource tier landed (98 with `tr_llc_interface_v2`, 99 now); the 401 devices name **165** distinct ones between them. It was 91 until 2026-12-21, when
`of_datapath_v13` landed with the OpenFlow module. That one is **not** a reference node model, so it
makes no device model-complete and D1 and D2 do not move with it - which is why only the registry
count changed in `test_device_coverage.cpp` and the other five figures there did not. It was 92
until 2026-12-22, when five of the reference's own models landed together.

**The 2026-12-22 move is the resource tier**: `oms_resource_manager`, the `oms_simple_cpu` it
spawns, and the three placeholder models `ip_system_management`, `legacy_protocols` and
`router_security`, all five the reference's own generated C compiled into `refport`. Both columns
above were measured in one worktree, the right-hand one before the first file was added.

- **D1 47 -> 50.** `ethernet_lan_probe_adv`, `ethernet_pkt_analyzer_adv` and `tr_pkt_analyzer_adv`
  each lacked `oms_resource_manager` and nothing else. The three placeholders complete no device on
  their own, as the ranking below said they would not.
- **D2 44 -> 46, not 47.** `ethernet_pkt_analyzer_adv` has the station's four-channel transceivers
  and is refused by name with it; the refusal case in the test now lists four devices.
- **D3 44 -> 46.** Both new buildable devices are run, and a case of their own looks inside: the
  manager's process is blocked in `Wait` after one invocation, and one process is registered on
  the node under protocol `resource`, type `CPU`, with its resource handle. The device document
  gives the `cpu` module no attributes; what it runs with is the `.pr.m`'s own defaults, built at
  the start of the run by the model's attribute declarer (`process.md` section 8.3a).
- **One short 87 -> 91** is a net figure: three devices left the list by becoming complete and
  seven joined it, devices that were two short and named one of the five. `igrp` is on it for the
  first time (one device), and it is the first entry there that ships as `.pr.c`.
- **The control did not move.** The 36 transceiver-free one-short devices name none of the five
  models, so that figure had no reason to change, and it is 36 before and after. A change of this
  kind that moved it would have been counting something else.

What the CPU is worth beyond the census is in `sim/modules/refport/tests/test_oms_resource.cpp`:
a job handed to `Oms_Resource_Job_Insert` comes back at the time the reference's processor-sharing
arithmetic gives, under contention, a speed multiplier, a multi-tasking table, a terminated job and
a background load. It is NOT yet worth anything to a device, because no client of it is ported:
`server_mgr`, `gna_*` and `ip_dispatch`'s own CPU path are what submit jobs in the reference.

**The second 2026-12-22 move is the support tier, and it moves no figure in the table above** --
which is what it should do, and the reason the table is repeated here rather than left to be
assumed: D1 **50**, D2 **46**, D3 **46**, one short **91**, transceiver-free one short **36**,
registry **97**, before and after, from `netlab_device_coverage_tests` and
`sim/tools/opnet/port_rank.py` on the same tree. The census counts process models, and the twelve
files of this tier are the reference's support code, not models: `ip_higher_layer_proto_reg_sup`,
`ip_mcast_support`, `ip_rte_slot`, `ip_sim_attr_cache`, `umts_gtp_support`, `oms_buffer`,
`oms_dim_stat_support`, `oms_dl`, `oms_log_support`, `oms_path_support`, `oms_ptree` and `oms_rr`,
each compiled verbatim into `refport` and each run by a test (`netlab_refport_tests [tier4]` and
`[ptree]`). What they change is the DISTANCE to the next model, measured by the same tool:

| model | completes | brings to one short | files its closure still needs | unresolved symbols |
|---|---:|---:|---:|---:|
| `igrp` | 1 | 10 | 43 -> **33** | 8 |
| `dhcp_mgr` | 0 | 35 | 41 -> **33** | 8 |

The left-hand figures are the first tier's, from the tool as it was; the right-hand ones are from
the tool as it is, which now also follows models created by name (`op_pro_create` with a string
literal), and `igrp`'s 33 include two such children the old count could not see (`mipv6_mgr`,
created in `mobile_ip/mipv6_sup.ex.c`, and the `mipv6_mn` it creates in turn). 43 - 12 + 2 = 33.
**`igrp` is not within reach**: what is left is the IP support layer itself (`ip_cmn_rte_table`,
`ip_rte_support`, `ip_support`, `ip_qos_support`, `ip_acl_support`, sixteen files of it), four
`mpls` and five `mobile_ip` files, `oms_qm`, `oms_devices`, `oms_micro_sim`, `oms_buffer_pk`,
`oms_routing_convergence`, its own three `igrp_*` files, and the same eight `Oma_Ot_*` procedures
nothing defines. Nineteen support files link against the product as it stands with nothing
added; the tool lists them.

**Six of those 33 landed on 2026-12-22 (third round)**: `oms_qm`, `oms_buffer_pk`,
`oms_micro_sim`, `oms_routing_convergence`, `igrp_notif_log_support` and
`mpls_notif_log_support` -- the ones the tool said link as the product stands -- so `igrp`'s
closure is **27 files and 7 unresolved `Oma_Ot_*`** by the same tool (GCC 15, Debug, this branch).
The 27 were then measured rather than estimated, outside the tree and not committed: all 27
compile against this product's headers with warnings off, and linked against the archive they
leave exactly those seven `Oma_Ot_Reader_*` / `Oma_Ot_Table_*` names undefined and **nine
duplicate definitions** -- `ip_dgram_create`, `ip_dgram_fdstruct_create`, `ip_dgram_fields_set`,
`ip_dgram_option_name_find`, `ip_rte_ind_ici_fdstruct_create`, `ip_rte_ind_ici_fdstruct_destroy`,
`ipnl_protwarn_mcast_no_major_port_specified`, `inet_support_node_id_from_ip_address_get` and
`inet_address_to_nodename`, each a stand-in of ours in `sim/modules/refport/src/ref_ip_support.cpp`
for a procedure the reference's own file now brings. They are mutually dependent, so they land
together or not at all, and what that costs is known: 338 file-scope objects to read and
classify (98 of them in `ip_notif_log_support`), nine stand-ins to retire with the tests that
were written against them, seven more refusals by name, and a test that runs each file.

#### The moves as `test_device_coverage.cpp` recorded them (until 2026-12-23)

Until the figures were generated, the test kept the history of each pinned figure in comments
beside it. Moved here word for word, so that a merge no longer conflicts in them.

The registry census (`have.size()`, D1, D2, the three "one short" figures):

```text
PINNED, and deliberately brittle. These three are exactly the figures
sim/docs/node-models.md section 2a publishes, so a change that moves one has to move that
section in the same commit. That is the whole point of this test: the figure drifting
quietly, with no statement of what it was counted against, is what cost this project the
most, twice. If you are reading this because the check failed, the fix is to update 2a's
census table and these three numbers together - not to loosen the check.
Moved 2026-12-21 by tr_mac_op_v2 landing, which is the move section 2a predicted to the
device: D1 33 -> 47 and D2 30 -> 44, fourteen Token Ring devices, measured here rather than
taken from that prediction. one_short fell 95 -> 87 and one_short_d2 80 -> 72 because those
fourteen are no longer one model short of anything; one_short_txfree is unchanged at 36,
since none of them was transceiver-free.
Moved 2026-12-21 a second time by `of_datapath_v13` landing with the OpenFlow module:
91 -> 92. It is the only one of the six that moves, because that model is not a reference
node model and so makes no device model-complete - D1, D2 and the three "one short" figures
are properties of the 404 reference models and this is not one of them.
Moved 2026-12-22 by the resource tier: `oms_resource_manager` and the `oms_simple_cpu` it
spawns, with the three placeholder models `ip_system_management`, `legacy_protocols` and
`router_security`. Registry 92 -> 97. D1 47 -> 50: `ethernet_lan_probe_adv`,
`ethernet_pkt_analyzer_adv` and `tr_pkt_analyzer_adv`, each of which lacked only the manager.
D2 44 -> 46, not 47: `ethernet_pkt_analyzer_adv` has four-channel transceivers and is
refused with the station (the refusal case below names it). one_short 87 -> 91 is the net of
three devices leaving the list and seven joining it -- devices that were two short and
named one of the five. one_short_d2 72 -> 75.
one_short_txfree DID NOT MOVE and is the control: not one of the 36 transceiver-free
one-short devices names any of the five models, so a change here that moved it would be
counting something else.
Moved 2026-12-22 once more by `tr_llc_interface_v2`, the token-ring MAC's child: 97 -> 98, and
nothing else, because no device names it -- the MAC creates it by name at run time.
Moved 2026-12-22 by `tr_mac_interface`, the layer above the MAC in `tr_station_adv` and the
only model that device lacked: registry 98 -> 99, D1 50 -> 51, D2 46 -> 47, and the device
leaves the three lists it was on -- one_short 91 -> 90, one_short_d2 75 -> 74, partial
255 -> 254. No other device names the model. one_short_txfree is the control again and did
not move: tr_station_adv has a transmitter and a receiver.
Moved 2026-12-22 by `tr_hub_proc`, the first model ported from C the reference's own op_mko
generated out of a .pr.m the library ships without a .pr.c: registry 98 -> 99, D1 50 -> 54
and D2 46 -> 50, the four `tr*_hub_adv` devices, whose only process it is. one_short
91 -> 87 and one_short_d2 75 -> 71: the same four leave both lists and nothing joins, since
no other device names the model. one_short_txfree DID NOT MOVE, 36, and is the control again:
every hub has transceivers. Uncovered 96 -> 92 and partial unchanged at 255, because a hub
has one process model and so went from none of its models to all of them.
Moved 2026-12-22 again by `fddi_hub_proc` and `telecom_switch`, generated the same way:
registry 99 -> 101, D1 54 -> 64 and D2 50 -> 60 -- the four `fddi*_hub_adv` and the six
`telecom_*` devices, each of which has that one process and point-to-point transceivers of
one channel. one_short 87 -> 77 and one_short_d2 71 -> 61, the same ten leaving and nothing
joining; uncovered 92 -> 82. one_short_txfree DID NOT MOVE, 36: the control a third time.
THE TWO PARAGRAPHS ABOVE WERE MEASURED ON TWO BRANCHES, each from 98 / 50 / 46 / 91 / 75,
and the figures below are neither's: they were measured on the merge of the two, not added.
tr_mac_interface's one device and the hub and telecom models' fourteen share no device, so
the merge is the sum of the moves -- registry 102, D1 65, D2 61, one short 76, one-short D2
60, partial 254, uncovered 82 -- and that it IS the sum was found by running it.
Moved 2026-12-22 by `fddi_mac_v4`, the FDDI MAC, generated by op_mko like the hubs: registry
102 -> 103, D1 65 -> 77 and D2 61 -> 73 -- the eight fddi*_bridge/switch/layer4 devices and
the four eth*_fddi*_tr*_switch_adv, each of which had every other model already. one_short
76 -> 65: those twelve leave and one joins, fddi_station_adv, which was two short and now
lacks only fddi_mac_interface.
one_short_d2 60 -> 49, partial 254 -> 242, uncovered 82 unchanged: every device that moved
had some model before. one_short_txfree DID NOT MOVE, 36: the control again, every one of
the twelve has transceivers.
Moved 2026-12-22 by the tail (refport/src/refport_tail_models.cpp): eight generated models,
each the only model one device lacked -- test_flow_parameters, no_attributes (lightweight_node),
at_attribute_definer (Reachability_Info_Config), dist_source (Dist Outcome Visualizer),
jam_pulse_proc (jam_pulsed_adv), simple_jammer_source (jam_sb_adv), oms_packet_discarder
(Packet Discarder) and pnni_overload_proc (PNNI Overload). Registry 102 -> 110, D1 65 -> 73,
D2 61 -> 67 (the jammers have radio transmitters and are refused by name below), one short
76 -> 68 and one_short_d2 60 -> 54, the same devices leaving and none joining, uncovered
82 -> 74. one_short_txfree 36 -> 31 IS THE CONTROL MOVING, AND BY EXACTLY ITS OWN MEMBERS:
five of the eight devices are transceiver-free configuration objects that were on that list,
and they left it by becoming complete; no device joined it. 36 - 5 = 31.
Moved 2026-12-23 by the tail's second round: five more generated models, each the only model
one device lacked -- oms_bgutil_attr_definer (oms_bgutil_attrib_definer_adv),
oms_buffer_pool_demo (oms_buffer_pool_demo, whose three simple_source modules were already
here), starburst_end_sim_info (its own device), smart_mac_config (smac_config) and
docsis_attribute_definer (DOCSIS_Attribute_Config). Registry 110 -> 115, D1 73 -> 78, D2
67 -> 72, one short 68 -> 63, one_short_d2 54 -> 49, partial 254 -> 253 (the buffer-pool
demo, which had its sources), uncovered 74 -> 70. one_short_txfree 31 -> 26: THE CONTROL
MOVES AGAIN BY EXACTLY ITS OWN MEMBERS -- all five devices are transceiver-free and were on
that list, and none joined it.
MERGED 2026-12-23 (sim/tail-models with main after #301-#303), MEASURED on the merged tree:
the FDDI MAC's twelve devices and the tail's thirteen share no device, and no device lacked
both, so the merge is the sum of the two moves -- registry 116, D1 90, D2 84, one short 52,
one_short_d2 38, partial 241, uncovered 70, one_short_txfree 26 -- and that it is the sum
was found by running this case, not assumed.
Moved 2026-12-23 by two models, both generated by op_mko. `fddi_mac_interface`: registry
103 -> 104, D1 77 -> 78 and D2 73 -> 74 -- fddi_station_adv, the one device that names it,
which lacked nothing else; one_short 65 -> 64, one_short_d2 49 -> 48, partial 242 -> 241.
`Plane`: registry -> 105, D1 -> 79 and D2 -> 75 -- the tutorial's `Plane` node, whose one
module is that process and which had no model at all, so uncovered 82 -> 81; one_short
-> 63, one_short_d2 -> 47. AND THE CONTROL MOVES, 36 -> 35, for the first time: `Plane` has
no transceiver, so it was one of the 36 transceiver-free one-short devices, and completing
it is the only change to that set (measured: each model on its own moved the census by the
figures above, on the merge of this branch with origin/main of 2026-12-23).
Then `ip_traf_gen`, the raw-IP source and sink: registry -> 106, D1 -> 81, D2 -> 77 --
ethernet_ip_station_adv and ppp_ip_station_adv, which lacked only it; one_short -> 61,
one_short_d2 -> 45, partial -> 239, uncovered 81, the control 35 (both have transceivers).
Then `ip_vpn_config`, the VPN configuration object: registry -> 107, D1 -> 83, D2 -> 79 --
`ip_vpn_config` and `IP VPN Config`, one module each, so they had no model at all:
uncovered 81 -> 79, partial 239 unchanged, one_short -> 59, one_short_d2 -> 43, and the
control 35 -> 33 (neither has a transceiver).
Moved 2026-12-22 by `eth_mac_v2`, the coax MAC generated from the reference's .pr.m by its
op_mko (branch sim/bus-objects): registry 102 -> 103, D1 65 -> 70 -- `ethcoax_station_adv`
and the four `ethcoax<N>_bridge_adv`, whose last missing model it was -- and D2 unchanged
at 61, because every one of the five carries bus transceivers and a bus device cannot be
instantiated on its own (src/coverage.cpp, transceiver_model, the Medium::Bus case). That is
the 0/5 the "by model" line printed for it. one_short 76 -> 71 and partial 254 -> 249, the
same five leaving; one_short_d2 unchanged at 60 for the same reason as D2. one_short_txfree
DID NOT MOVE, 36: the control, every one of the five having transceivers.
THE TWO PARAGRAPHS ABOVE WERE MEASURED ON TWO BRANCHES, each from 103 / 77 / 73 / 65 (the
eth_mac_v2 one from 102 / 65 / 61 / 76 and the merge of that with fddi_mac_v4), and the
figures below were measured on the merge with origin/main 0a688ca3 (2026-12-23), not added:
the four models above and eth_mac_v2 share no device.
Then, on branch sim/bus-devices, measured from 103 / 70 / 61 / 71 before that merge, it
moved 2026-12-23 by the bus transceiver mapping (src/coverage.cpp, the Medium::Bus case:
one channel carrying `ethernet` maps to eth_bus_tx / eth_bus_rx, and the medium comes from a
network document, src/device_instance.cpp instantiate_network): D2 61 -> 66, exactly the five
coax devices, and nothing else -- the other 26 devices with bus transceivers are not D1 (19
of them now short of models only, the 7 DOCSIS ones refused for their channels and formats).
D1, one_short, one_short_d2, partial and uncovered unchanged: no model landed.
one_short_txfree DID NOT MOVE, 36: the control.
ON THE MERGE OF sim/bus-devices WITH sim/bus-objects (itself merged with origin/main
0a688ca3), measured, not added: D2 79 -> 84, the five coax devices on top of the merged
tree's figures, and nothing else moving.
MERGED AGAIN 2026-12-23 (sim/tail-models with main at 0a688ca3, after #304-#306), MEASURED
on the merged tree: main's four models (fddi_mac_interface, Plane, ip_traf_gen,
ip_vpn_config; six devices) and the tail's thirteen share no device, and no device lacked a
model of each, so the merge is the sum of the two moves from 116 / 90 / 84 -- registry 120,
D1 96, D2 90, one short 46, one_short_d2 32, partial 238, uncovered 67, one_short_txfree 23
(26 less main's three: Plane and the two VPN configuration objects) -- and that it is the sum
was found by running this case, not assumed.
MERGED A THIRD TIME 2026-12-23 (sim/tail-models with main at 33f1a1ae, after #307), MEASURED
on the merged tree: eth_mac_v2's five coax devices are not among the tail's, so from the
figures just above registry 120 -> 121, D1 96 -> 101, one short 46 -> 41, partial 238 -> 233,
and D2, one_short_d2, one_short_txfree and uncovered unchanged (bus transceivers).
ON THE MERGE OF sim/bus-devices WITH main at 1fb33b5d (#308, the tail), measured, not added:
the tail's figures just above with D2 90 -> 95 -- the five coax devices, whose bus
transceivers sim/bus-devices maps -- and nothing else moving; the control 23.
    CHECK(have.size() == 121);          // process models in the assembled registry
    CHECK(c.model_complete == 101);     // D1
    CHECK(c.buildable == 95);           // D2
    CHECK(one_short == 41);             // devices exactly one process model short
    CHECK(one_short_txfree == 23);      // ...of which transceiver-free (the pre-mapping D2 route)
    CHECK(one_short_d2 == 32);          // ...of which D2 the moment that model lands, under the mapping
```

How many model-complete devices are refused by name:

```text
Four since 2026-12-22: `ethernet_pkt_analyzer_adv` became model-complete with
`oms_resource_manager` and has the station's four-channel transceivers. Nine since
`eth_mac_v2` landed the same day (branch sim/bus-objects): the five coax devices it
completed, every one refused for its bus transceivers.
Eleven on the merge of the tail with that: the two jammers below, whose transmitters are radios.
Six on the merge with sim/bus-devices (2026-12-23), where a bus transceiver maps
(src/coverage.cpp, the Medium::Bus case): the five coax devices are D2, and
tests/test_coax_devices.cpp runs each on a bus.
    REQUIRE(refused.size() == 6);
```

How many devices with transceivers the D3 case runs:

```text
The 36 the mapping unlocked: 44 buildable less the 8 that have no transceivers. It was 22
against a D2 of 30 until 2026-12-21; the fourteen tr_mac_op_v2 added all have transceivers,
so every one of them is instantiated and RUN here -- the reference's own token-ring MAC
through this kernel in fourteen devices of the library, for a simulated second each, with the
live point-to-point transmitter and receiver statistics asked of the running modules.
38 since 2026-12-22: `ethernet_lan_probe_adv` and `tr_pkt_analyzer_adv`, whose CPU the case
after this one looks inside. 39 with `tr_station_adv`, which runs alone here on its
unconnected branch and joined to another in the [tr][links] cases at the end of this file.
42 since `tr_hub_proc`: the four token-ring hubs, 4 + 8 + 16 + 32 = 60 ports between them,
which is the 1266 -> 1326 below. What a hub does with a frame is the case at the end of
this file; here it only starts, finds no link behind any port and waits.
52 since `fddi_hub_proc` and `telecom_switch`: four FDDI hubs with 60 ports and six telecom
devices with 165, which is the 1326 -> 1551. 53 and 1552 on the merge of the two branches.
54 since the tail: `Packet Discarder`, two point-to-point transmitters and two receivers,
which is the 1552 -> 1554.
65 and 1848 since `fddi_mac_v4`: the twelve FDDI bridges and switches. Here each runs its
unconnected branch on every port; joined to its twin, the case at the end of this file.
66 and 1850 on the merge of the two, 2026-12-23: the sum, measured.
66 and 1849 since `fddi_mac_interface`: fddi_station_adv, one point transmitter and receiver.
`Plane` has no transceiver and is exercised by the case after the next. 68 and 1851 since
`ip_traf_gen`: ethernet_ip_station_adv and ppp_ip_station_adv, one of each apiece.
69 and 1853 on the merge with main at 0a688ca3: the sum, measured.
74 on the merge with sim/bus-devices (2026-12-23): the five coax devices, once a bus
transceiver maps (src/coverage.cpp); under the default order of one instant those five are
counted for the refusal asserted above.
    CHECK(ran == 74);
```

The point-to-point transmitter and receiver objects they hold (`kPtTxObjects`, `kPtRxObjects`,
1853 each when the constants were removed):

```text
Measured by the D3 case below and pinned here so that a device gaining or losing a transceiver
object is a change somebody has to make on purpose.
1264 -> 1266 on 2026-12-22: ethernet_lan_probe_adv and tr_pkt_analyzer_adv, one of each apiece.
1267 -> 1552 on the merge of the same day: the four token-ring hubs (60 of each), the four
FDDI hubs (60) and the six telecom devices (165).
1552 -> 1848 by `fddi_mac_v4`: the twelve FDDI bridges and switches, 296 of each between them.
1552 -> 1554 with the tail: `Packet Discarder`'s two of each.
Both on the merge of 2026-12-23, measured on the merged tree: 1848 + 2 = 1850.
1848 -> 1849 by `fddi_mac_interface`: fddi_station_adv, one of each.
1849 -> 1851 by `ip_traf_gen`: ethernet_ip_station_adv and ppp_ip_station_adv, one of each apiece.
Merged 2026-12-23 with main at 0a688ca3, measured on the merged tree: 1851 + 2 = 1853.
constexpr std::size_t kPtTxObjects = 1853;
constexpr std::size_t kPtRxObjects = 1853;
```

On `sim/tail-models-2` the test recorded three more moves beside the same pins before it took
the generated file (the merge with #319, 2026-12-23), kept as written:

```text
Moved 2026-12-23 by the tail's third round, `serial_hub` (refport/src/refport_tail_models.cpp),
the only process of serial_switch, serial16_switch, serial32_switch and serial64_switch:
registry 121 -> 122, D1 101 -> 105, D2 90 -> 94, one short 41 -> 37 and one_short_d2 32 -> 28,
the same four leaving and none joining, uncovered 67 -> 63 (each had no model before),
partial 233 unchanged. one_short_txfree DID NOT MOVE, 23: the control, every one of the four
has point-to-point transceivers. (Measured on this branch before each merge too: 116 -> 117
and D1 90 -> 94 on its own tree, 120 -> 121 and D1 96 -> 100 on the merge with 0a688ca3.)
Then `oms_failrec`, the same round, once the animation KPs answered as the reference's
no-animation kernel does: the `Failure Recovery` utility node, one module, so it had no
model at all -- registry 122 -> 123, D1 105 -> 106, D2 94 -> 95, one short 37 -> 36,
one_short_d2 28 -> 27, uncovered 63 -> 62, partial 233 unchanged, and THE CONTROL MOVES BY
ITS OWN MEMBER, 23 -> 22: the node has no transceiver.
ON THE MERGE WITH main at eb39edd2 (#312, sim/bus-devices): the five coax devices become D2
once their bus transceivers map, so D2 95 -> 100 and nothing else moves; the control 22.
```

```text
73 and 1981 since `serial_hub`: the four serial switches, run alone here (no link, so
serial_hub.pr.c:203-204 skips every port), and joined to three routers in their own case.
78 on the merge with sim/bus-devices (2026-12-23): its five coax devices, once a bus
transceiver maps (src/coverage.cpp); under the default order of one instant those five are
counted for the refusal asserted above.
```

```text
1853 -> 1981 by `serial_hub`: the four serial switches, 16 + 16 + 32 + 64 of each.
```

### The tail (2026-12-22)

About forty-five models are each the only model one device lacks. This branch took the ones no
other branch had (`ip_traf_gen`, `Plane`, `ip_vpn_config`, `rpg_dispatcher`, `wlan_dispatch`,
`fddi_mac_v4` are `sim/k58-and-igrp`'s; `eth_mac_v2`, the ATM `ams_*`/`atm_*` models and token ring
are other branches'). **Eight are ported**, each generated by the reference's `op_mko`, compiled
verbatim into `refport` (`src/refport_tail_models.cpp`) and run by `netlab_refport_tests [tail]`;
each completes exactly one device:

| model | device | D | what the device does here, asserted |
|---|---|---|---|
| `test_flow_parameters` | `test_flow_parameters` | D3 | nothing: one state, no transition, `begsim intrpt` off, never entered |
| `no_attributes` | `lightweight_node` | D3 | ends the run at time zero with the reference's message |
| `at_attribute_definer` | `Reachability_Info_Config` | D3 | publishes `RA Export Status` in the process registry; one state |
| `dist_source` | `Dist Outcome Visualizer` | D3 | writes 10000 outcomes of each configured distribution to a statistic; one state |
| `pnni_overload_proc` | `PNNI Overload` | D3 | schedules each node's overload start and stop at its PNNI module; a configuration object |
| `oms_packet_discarder` | `Packet Discarder` | D3 | crosses packets between its two streams and destroys the ones a window says to (finding K86) |
| `jam_pulse_proc` | `jam_pulsed_adv` | D1 | one flagged packet per pulse; the device's transmitter is a radio, refused by name |
| `simple_jammer_source` | `jam_sb_adv` | D1 | flagged packets at its interarrival from its start time; radio transmitter, refused |

Four of the six D3 devices are configuration objects with one state, and are counted D3 the way
`telecom_switch`'s are: a case of `netlab_device_coverage_tests` ("the library devices the tail
models completed") instantiates each library device, runs it alone, and asserts what its model
does -- and none of them passes traffic. What a model does with traffic, where it has any, is in
`netlab_refport_tests [tail]`, on a node the test builds.

**The census move**, measured by `netlab_device_coverage_tests` (GCC 15.2.0, Debug, ASan and UBSan,
this branch): registry 102 -> 110, D1 65 -> 73, D2 61 -> 67, D3 61 -> 67, one short 76 -> 68,
one short and D2 at once 60 -> 54, uncovered 82 -> 74, partial 254 unchanged; the transceiver-run
case 53 -> 54 devices and 1552 -> 1554 point-to-point transmitters and receivers (the Packet
Discarder's two of each). **The control moved, and by exactly its own members:** transceiver-free
one-short devices 36 -> 31. Five of the eight devices (`test_flow_parameters`, `lightweight_node`,
`Reachability_Info_Config`, `Dist Outcome Visualizer`, `PNNI Overload`) were on that list and left
it by becoming complete, and no device joined it. Every earlier move completed only devices with
transceivers, which is why the control held then; here it is the thing that moved.

**What was ranked and not ported.** `sim/tools/opnet/port_rank.py --generated
~/netlab-oracles/opnet/generated-pr`, against this branch's registry of 110 and its GCC 15 Debug
archives: every remaining model that completes exactly one device and is not another branch's.
`compiles` is against this product's headers; `+files` the reference sources its link closure
still needs; `unres` symbols nothing defines; children are `op_pro_create` with a literal name.
Blockers in the last column were measured by compiling the generated file (`gcc -std=gnu11
-fsyntax-only`, the tool's include path) and reading its first errors.

| model | source | compiles | +files | unres | children by name | what it lacks |
|---|---|---|---:|---:|---|---|
| `comm_station` | gen | no | - | - | none  the animation KPs `op_anim_mgp_*`, `op_anim_mme_nobj_pos` and `OPC_ANIM_VERTEX_ICON_CTR` (all in the kernel's `op_kp_cover.h` / `p_an_const.h`, none in ours) |
| `docsis_attribute_definer` | gen | yes | 1 | 0 | none  **ported in the second round** (below), with `docsis_log_support.ex.c` |
| `haipe_multicast_config` | gen | yes | 0 | 2 | none  `haipe_support_global_multicast_mapping_table_register`, `..._attribute_read`: their file does not compile here |
| `haipe_transform_config` | gen | yes | 0 | 2 | none  `haipe_support_global_transform_config_register`, `..._attribute_read`: the same file |
| `ip_attribute_definer` | gen | yes | 26 | 7 | none  the IP support layer, as `igrp` (`sim/k58-and-igrp`) |
| `jam_sweep_proc` | gen | no | - | - | none  `OPC_OBJTYPE_RA_TX_CH`, one constant (kernel `p_objtype_const.h`); its device has a radio transmitter, so D1 at most |
| `mframe_definition` | gen | no | - | - | none  `libxml/tree.h` (from `mframe_supp_xml.h:28`): a third-party library, not the reference |
| `oms_atm_spvx_conf` | gen | yes | 36 | 7 | `atm_spvx_conf`  the IP support layer and a child `atm_spvx_conf`; ATM family |
| `oms_bgutil_attr_definer` | gen | yes | 0 | 0 | none  **ported in the second round** (below) |
| `oms_buffer_pool_demo` | gen | yes | 0 | 0 | none  **ported in the second round** (below) |
| `oms_failrec` | gen | yes | 1 | 0 | none  **refused in the second round** (below): animation on every run |
| `oms_fr_pvc_conf` | gen | yes | 33 | 8 | `fr_pvc_conf`  the IP support layer and a child `fr_pvc_conf` |
| `oms_memory_usage_print` | gen | no | - | - | none  `prg_mem_stats_print`, `PRGC_MEMSTATS_*` (kernel `prg_mem_funcs.h`, `prg.h`): the kernel's own memory statistics, which this product does not keep |
| `oms_sim_stat_collect` | gen | no | - | - | none  **refused in the second round** (below): it reads the wall clock itself, with libc `time` |
| `ovis_anim_comm_graph` | gen | no | - | - | none  `ovis.h` (kernel include: the 3D visualiser's API) |
| `ovis_anim_comm_lines` | gen | no | - | - | none  `ovis_transmission_anim.h` (kernel include) |
| `ovis_anim_dump` | gen | no | - | - | none  `ovis_transmission_anim.h` (kernel include) |
| `ovis_anim_ospfv3_manet` | gen | no | - | - | none  `ovis.h` (kernel include) |
| `ovis_anim_pkstat` | gen | no | - | - | none  `ovis_transmission_anim.h` (kernel include) |
| `ovis_anim_radio_signal` | gen | no | - | - | none  `ovis_transmission_anim.h` (kernel include) |
| `ovis_anim_rxgroup` | gen | no | - | - | none  `ovis_transmission_anim.h` (kernel include) |
| `ovis_anim_sim_time_display` | gen | no | - | - | none  `ovis_transmission_anim.h` (kernel include) |
| `qos_attribute_definer` | gen | yes | 25 | 7 | none  the IP support layer, as `igrp` |
| `random_mobility_mgr` | gen | yes | 1 | 1 | `random_waypoint`  `mobility_support.ex.c` and the child `random_waypoint`, which ships as `.pr.m` only |
| `receiver_group_config` | gen | no | - | - | none  `TmmT_Propagation_Model` (kernel `tmm.h`), `op_radio_txch_rxch_add`, `op_radio_txch_rxgroup_compute`: the radio pipeline's receiver groups |
| `server_definer` | gen | yes | 2 | 3 | none  `server_log_support.ex.c`, `server_support.ex.c`, and three procedures of a file that does not compile here |
| `smart_mac_config` | gen | yes | 1 | 0 | none  **ported in the second round** (below), with `smart_mac_support.ex.c` |
| `starburst_end_sim_info` | gen | yes | 0 | 0 | none  **ported in the second round** (below): elapsed time is a fixed 0, the real clock refused |
| `tcp_traffic_analyzer` | gen | yes | 0 | 0 | none  **deferred in the second round** (below): its work is on TCP segments inside IP datagrams |
| `tdma_config` | gen | no | - | - | `tdma_vnc_child`  `PRGC_VECTOR_INSERT_POS_HEAD` (kernel `prg_vector.h`), and a child `tdma_vnc_child` |
| `umts_repeater` | gen | yes | 3 | 0 | none  three UMTS support files; its device has transceivers on the UMTS medium |
| `wimax_attribute_definer` | gen | yes | 8 | 0 | none  eight WiMAX support files |
| `x25_rte` | gen | no | - | - | none  `Route`, `op_rte_pk_*`: the kernel's routing package |
| `Starburst_hub` | pr.m | - | - | - | -  nothing generated: `.pr.m` only and not among the 181 |

Four link with nothing added (`oms_bgutil_attr_definer`, `oms_buffer_pool_demo`,
`tcp_traffic_analyzer`, and `pnni_overload_proc`, which is ported) and three more need one support
file each; what stops them is the work of a test and of decoding nested `.pr.m` defaults, not
the link. Six need only kernel constants or KPs (`jam_sweep_proc`, `tdma_config`,
`oms_sim_stat_collect`, `oms_memory_usage_print`, `comm_station`, `receiver_group_config`), each
named in the kernel's own headers under `~/opnet_std/kernel_include`, from which
`sim/tools/opnet/census/constants_vs_kernel.py` takes a constant's value.

### The tail, second round (2026-12-23)

**Five more are ported** (`src/refport_tail_models.cpp`, the reference's generated C verbatim, run
by `netlab_refport_tests [tail]`), each the only model of one device, and each device is
transceiver-free:

| model | device | D | what it does here, asserted |
|---|---|---|---|
| `oms_bgutil_attr_definer` | `oms_bgutil_attrib_definer_adv` | D3 | parses the four nested background-traffic tables into the `oms_data_def` entry the bgutil package reads; one state |
| `oms_buffer_pool_demo` | `oms_buffer_pool_demo` | D3 | one oms buffer per input stream, served at its byte rate; each stream's queuing delay recorded; refuses a packet over its size limit (finding K93) |
| `starburst_end_sim_info` | `starburst_end_sim_info` | D3 | at the end of the run prints `BENCHMARK <title> <elapsed> <events> <rate>`; elapsed is the fixed 0 (below) |
| `smart_mac_config` | `smac_config` | D3 | builds the SMART MAC contention domain from the registered MACs, each set sorted by MAC address; alone, ends the run with the reference's message |
| `docsis_attribute_definer` | `DOCSIS_Attribute_Config` | D3 | parses six DOCSIS profile tables into `oms_data_def`, a modulation profile pointing at the overhead profiles it names (finding K92) |

Two support files came with them, verbatim: `wireless/smac/smart_mac_support.ex.c` and
`docsis/docsis_log_support.ex.c`, with `smart_mac_support.h` and the five DOCSIS headers of the
definer's closure. Their file-scope objects are classified in `ref_state_kinds.tsv`.

**The defaults are generated, not typed.** `sim/tools/opnet/prm_attrs.py` reads a `.pr.m`'s
attribute records -- model attributes, simulation attributes and the interrupt settings,
nested compounds and their rows, symbol maps, a compound default given by a symbol -- and
writes `refport/src/ref_prm_defaults.inc`, from which each tail model's table takes `begsim` and
`endsim` and its declarer creates the declared default rows (`ref_prm_defaults.hpp`). It decodes
332 of the library's 353 process models and holds 21 known answers, among them leaves five
levels down `ams_atm_layer_v3`'s `ATM Parameters` tree; `ctest -R prm_defaults_current` fails
when the generated file is stale, and `netlab_refport_tests [prm]` declares that tree and
`oms_bgutil_attr_definer`'s on a module and reads them back. A model attribute recorded as
`group\x07name` (42 files; `ATM\x07ATM Parameters`) is declared under the name its C asks for.
The decoder is also its own commit, `7bde4ddf`, on this branch's base, for the ATM branch to
merge alone; this branch merges it. The eight first-round tables were moved onto it. What it does NOT settle: a compound's symbol value may omit a row field, and the
decoder gives an omitted field its definition's default. In `docsis_attribute_definer.pr.m` the
symbol "Suppress IP" omits `Internet Protocol Header`, so "Suppress IP Only" reads as no
suppression; whether the reference's editor reads it that way was not measured (no VM this round),
and no test pins it.

**Elapsed time.** `kp::op_sim_info_get_dbl` answers `OPC_SIM_INFO_ELAPSED_TIME` with a fixed 0.0
and `OPC_SIM_INFO_EXECUTED_EVENTS` with the kernel's count, the executing event included. The
real clock behind a flag is **refused**: `sim/CONTRACT.md` ("Engineering rules", determinism) says
"No wall-clock ... in anything that affects results", and its one carve-out is for measuring
programs that read the clock themselves. A value handed to a model is in something that affects
results -- `oms_sim_stat_collect` writes it to a file, any model may branch on it -- so no flag
can keep it out. With more than one partition the event count read mid-run depends on the
threads; it is refused by name (`ctest -R refuses_starburst_two_partitions`), as the reference's
own parallel kernel does not support its event counts.

**The census move**, measured by `netlab_device_coverage_tests` (GCC 15.2.0, Debug, ASan and
UBSan, this branch): registry 110 -> 115, D1 73 -> 78, D2 67 -> 72, D3 67 -> 72, one short
68 -> 63, one short and D2 at once 54 -> 49, partial 254 -> 253 (the buffer-pool demo already had
its three `simple_source` modules), uncovered 74 -> 70. **The control moved again by exactly its
own members:** transceiver-free one-short devices 31 -> 26; the five devices were on that list
and left it by becoming complete, and none joined it.

**Refused, by name.** Each was read before it was recorded.

| model | why | where |
|---|---|---|
| `jam_sweep_proc` | sweeps a radio transmitter's channel: `op_topo_child (tx, OPC_OBJTYPE_RA_TX_CH, 0)` and its `min frequency` / `bandwidth`; this product has no radio module kind (`ModuleKind` is processor, queue and point-to-point transceivers) | `generated-pr/jammers/jam_sweep_proc.pr.c:183` |
| `receiver_group_config` | the radio pipeline's receiver groups: `TmmT_Propagation_Model`, `op_radio_txch_rxch_add`, `op_radio_txch_rxgroup_compute` | `generated-pr/wireless/receiver_group_config.pr.c:521`, `:528` |
| `comm_station` | `op_anim_mgp_*`, `op_anim_mme_nobj_pos`: animation, which is unimplemented by policy (`process-kp-coverage.md`, the `anim` rows) | `generated-pr/jammers/comm_station.pr.c:586-588` |
| `oms_failrec` | (lifted in the third round, below) `oms_failrec_support.ex.c:90` and `:163` call `op_anim_lprobe_anvid` on the first record of every run, the same animation policy; and failing a node or link here is writing its `condition` attribute, which nothing in this product's links acts on | `~/opnet_std/std/utilities/oms/oms_failrec_support.ex.c:90`, `:163`, `:545` |
| `oms_memory_usage_print` | `prg_mem_stats_print` prints the memory manager's per-category table; this product keeps no categories, and a figure read mid-run would depend on the other partitions | `generated-pr/utilities/oms/oms_memory_usage_print.pr.c:144`, `:186`; kernel `prg_mem_funcs.h:77` |
| `oms_sim_stat_collect` | calls libc `time (NULL)` and `asctime` itself, and writes the elapsed time and memory use to a file: a wall-clock read the KP layer cannot intercept (`sim/CONTRACT.md`, determinism) | `generated-pr/utilities/oms/oms_sim_stat_collect.pr.c:134-135` |
| `tdma_config` | not a constant: it creates the child `tdma_vnc_child` (1977 lines, `tdma_support.h`, the slot allocation for `tdma_mac` nodes); a TDMA-family port, measured and not taken | `generated-pr/tdma/tdma_config.pr.c:1052` |

**Deferred:** `tcp_traffic_analyzer` links as it stands, but what it does -- drop, mark and
reorder TCP segments -- is done to `ip_dgram_v4` datagrams carrying `tcp_seg_v2`, a format that
exists in the native `tcp` module and not in `refport`, and it reads a node attribute (`Segment
Processing Delay`) that the library's device records do not carry. A test on non-IP packets would
exercise only its forwarding, so it was not ported.

### The tail, third round (2026-12-23): `serial_hub`

**`serial_hub` runs**, the reference's IP-aware serial switch, generated by `op_mko` from
`ip/serial_hub.pr.m` and carried verbatim (`refport/ref/src/serial_hub.pr.c`; its table in
`src/refport_tail_models.cpp`, its defaults from `prm_attrs.py`). It is the only process of four
devices, `serial_switch`, `serial16_switch`, `serial32_switch` and `serial64_switch`, and all four
are D3: each is joined by duplex links to three routers of this product's IP on its first, second
and last port, and a test follows a datagram each way and a subnet broadcast through it.

**Its closure, measured rather than taken from the ranking.** `port_rank.py` gave it 30 files and
7 unresolved symbols. `census/port_needs.py` on the generated file itself found 67 undefined
symbols, of which four are missing from this product's archives: `ip_support_module_data_get`,
`ip_rte_intf_tbl_access`, `ip_rte_phys_intf_index_from_link_id_obtain_core` and
`rsvp_hop_in_record_route_set` (no header outside `refport`'s own, no name this product refuses).
The 30 files come in only because `ip_support_module_data_get` lives in `ip/ip_support.ex.c`, whose
closure is the 24-file IP support layer, and the seven unresolved names (`Oma_Ot_Reader_*`,
`Oma_Ot_Table_*`, `Oma_Ot_Template_*`) are reached only through `ip/ip_ot_support.ex.c`, which
nothing the switch calls reaches. Each was checked: this product's archive defines fourteen
`Oma_Ot_*` writers and none of those readers, and the switch needs none.

**What it reads of a router is our IP's interface table, in the reference's layout.**
`ip_support_module_data_get` (`src/ref_ip_support.cpp`) finds the node's `ip` process through the
process registry, takes `netlab::ip::ModuleData` from its module memory, and builds an
`IpT_Rte_Module_Data` (`src/ref_ip_rte_view.c`, ours) with one physical interface per row of our
table: its address range, its output and input stream, the link behind it, its bandwidth and its
status. The three procedures the switch then calls on it are the reference's, copied verbatim
from `ip/ip_rte_support.ex.c:3671-3696`, `:3725-3750` and `:3946-4010`. The view is built on the
first request and kept for the run, which is what the switch needs: it reads every table once, at
`ip_hub_initialize` (`serial_hub.pr.c:146-234`). Refused by name, each with its message:

| case | answer | where |
|---|---|---|
| two switches in two partitions | refused by `RefProcess` in the model's name: `node_name` (`serial_hub.pr.c:673`) is network-wide state (`ref_state_kinds.tsv`) | `src/refport_fsm.cpp` |
| a router in another partition | `ip_support_module_data_get (node of another partition)`; `ctest -R refuses_serial_hub_cross_partition` | `src/ref_ip_support.cpp` |
| an unnumbered interface | `ip_support_module_data_get (an unnumbered interface)` | the same |
| an interface whose IP stream reaches anything but a point-to-point transmitter | refused: the link is found only through that transmitter | the same |
| an RSVP datagram through the switch | aborts at `op_pk_nfd_access (struct form, no materialiser for this field)` on our RSVP packet, `serial_hub.pr.c:683`; `rsvp_hop_in_record_route_set` is refused too | `src/ref_ip_rte_view.c` |
| a node with no IP process | `OPC_NIL`, which the switch skips (`serial_hub.pr.c:221-226`), as the reference's does | -- |
| an IP whose interface table is still empty | `OPC_NIL`, not kept; a switch created before its routers met this under the kernel's old order of one instant and no longer does (finding K72, closed; below) | -- |

**What the tests assert.** `netlab_refport_tests [serial_hub]`, a four-port switch between three
routers: a datagram goes only to the router whose interface address is its next hop; a subnet
broadcast reaches every linked router but the sender; a next hop nobody owns destroys the datagram
with the reference's log entry; the run is the same on 1, 2 and 4 threads with a second partition
declared; and the switch's module created BEFORE its routers' delivers as one created after them.
(Until finding K72 closed, 2026-12-23, that last case pinned a known wrong: under the kernel's
old order of one instant such a switch learned no address and destroyed everything.)
`netlab_device_coverage_tests [serial_hub]` runs the library's four switches, each created after
its routers and again before them, with the same result: each hop is the 8160-bit datagram at the link's 1 Mbit/s and its 1 ms, 18.32 ms for two,
on the library's own transceivers, and the 16-port switch is the same on 1, 2 and 4 threads.
Shown red once each, by a temporary commit that put every address in the view one above its
value. The flow gate finds no site in the generated file, or in the three reference procedures
of the view checked by hand with its flags. Findings: **K97** (the switch's static `node_name`,
which every switch after the first records into RSVP under the first one's name; the stream
tables a duplicate address replaces and an unaddressed interface leaves behind; the
`Lookup Table Size` attribute nothing reads), and K72's fifth observable.

**The census move**, measured by `netlab_device_coverage_tests` (GCC 15.2.0, Debug, ASan and UBSan,
this branch): registry 116 -> 117, D1 90 -> 94, D2 84 -> 88, D3 84 -> 88, one short 52 -> 48,
one short and D2 at once 38 -> 34, uncovered 70 -> 66 (none of the four had a model), partial 241
unchanged; the transceiver-run case 66 -> 70 devices and 1850 -> 1978 point-to-point transmitters
and receivers of each. **The control did not move**: 26 transceiver-free one-short devices before
and after, since all four switches have transceivers. **On the merge with `sim/tail-models` after
main's `0a688ca3`**, measured again and not added: registry 120 -> 121, D1 96 -> 100, D2 90 -> 94,
D3 90 -> 94, one short 46 -> 42, one short and D2 32 -> 28, uncovered 67 -> 63, partial 238, the
control 23 -> 23; the transceiver-run case 69 -> 73 devices and 1853 -> 1981 of each. **And after
main's `33f1a1ae`** (`eth_mac_v2`): registry 121 -> 122, D1 101 -> 105, D2 90 -> 94, one short
41 -> 37, one short and D2 32 -> 28, uncovered 67 -> 63, partial 233, the control 23; the
transceiver-run case unchanged from the line before (the coax devices are not D2).

**The ranking after it** (measured before that merge; `ip_traf_gen`, `ip_vpn_config`, `Plane` and
`fddi_mac_interface` have since landed on main), `port_rank.py --generated ~/netlab-oracles/opnet/generated-pr` on this
branch's GCC 15 Debug archives and its registry of 117 (D1 94, one short 48, 113 missing): every
missing model that completes a device, by devices completed, less what other branches hold
(`eth_mac_v2` 5, `rpg_dispatcher` 3, `wlan_dispatch` 2, `ip_traf_gen` 2, `ip_vpn_config` 2,
`Plane` 1, `fddi_mac_interface` 1, and the ATM and token-ring families).

| model | completes | compiles | +files | unres | what stops it, measured |
|---|---:|---|---:|---:|---|
| `tdma_mac` | 2 (`tdma2_switch_adv`, `tdma_eth_switch_adv`) | no | - | - | the address of a typed pointer passed as `op_pk_nfd_get_ptr`'s `void**` at `generated-pr/tdma/tdma_mac.pr.c:765`, `:2065` -- ours is the kernel's prototype (`pk_prim_prototypes.h:256`), and GCC 15 makes the conversion an error by default, which a per-file relaxation like `refport/CMakeLists.txt`'s would answer -- and `prg_vector_find_and_remove` at `:2594`, absent from our `prg` layer; 3121 lines; each device has two transmitters and two receivers, whose medium (and so whether it can be D2) was not read this round. **The next to take** |
| `igrp` | 1 | yes | 27 | 7 | the 24-file IP support layer (as every IP-closure model below) |
| `x25_rte` | 1 | no | - | - | `Route`, `op_rte_pk_*`: the kernel's routing package |
| `Starburst_hub` | 1 | - | - | - | `.pr.m` only and not among the generated |
| `comm_station` | 1 | no | - | - | animation (below) and `op_pk_bcast_unique`, which takes two arguments in the kernel (`op_kp_cover.h:1054`) and one in ours, and has no analogue |
| `haipe_multicast_config`, `haipe_transform_config` | 1 each | yes | 0 | 2 each | **refused by name, a correction:** the second round's table said their file "does not compile here". It does not exist. `haipe_support_*_register` and `haipe_support_*_attribute_read` are declared in `~/opnet_std/std/include/haipe_support.h:677-686` and defined nowhere in the studied installation (no `haipe_support.ex.c`; `haipe/` ships three other support files); called at `generated-pr/haipe/haipe_multicast_config.pr.c:171`, `:174` and `haipe_transform_config.pr.c:171`, `:174` |
| `ip_attribute_definer`, `qos_attribute_definer`, `oms_atm_spvx_conf`, `oms_fr_pvc_conf` | 1 each | yes | 25-36 | 7-8 | the IP support layer; the last two also a child each (`atm_spvx_conf`, `fr_pvc_conf`) |
| `oms_failrec` | 1 | yes | 1 | 0 | animation only (below) -- since ported, the same round |
| `ovis_anim_*` (eight) | 1 each | no | - | - | the 3D visualiser's API (below) |
| `random_mobility_mgr` | 1 | yes | 1 | 1 | the child `random_waypoint`, which ships as `.pr.m` only: generating it needs `op_mko`, the VM |
| `server_definer` | 1 | yes | 2 | 3 | three procedures of `servers/server_import.ex.c`, which does not compile here |
| `tcp_traffic_analyzer` | 1 | yes | 0 | 0 | deferred in the second round (above): TCP segments inside IP datagrams |
| `umts_repeater` | 1 | yes | 3 | 0 | `umts_support.ex.c` (5417 lines), `umts_pathloss_file_support.ex.c`, `oms_wireless_support.ex.c`; its device's transceivers are UMTS radio, so D1 at most |
| `wimax_attribute_definer` | 1 (`wimax_attr_definer_adv`, transceiver-free) | yes | 8 | 0 | eight WiMAX and HARQ support files, 20588 lines between them, for one configuration object |
| `jam_sweep_proc`, `mframe_definition`, `oms_memory_usage_print`, `oms_sim_stat_collect`, `receiver_group_config`, `tdma_config` | 1 each | no | - | - | refused in the second round (above) |

**Animation, counted** (the third request of this round; the proposal as it was made -- approved and built the same day, the next paragraphs but one). 15 of the
905 reference sources the ranking reads call an `op_anim_*` KP -- 11 of the 730 that ship and 4
of the 175 generated (`comm_station`, `frms_bar_graph`, `lms_lane_if_v3`, `lms_les_v3`) -- 20 distinct names between them, most often
`op_anim_lprobe_anvid` (12 sources) and `op_anim_ime_nobj_update` (11): `bridges/`
`bridge_mac_relay_entity_v2.pr.c`, `bridge_protocol_entity.pr.c`, `bridge_support.ex.c`,
`mst_bpe.pr.c`, `pvst_bpe.pr.c`; `jammers/comm_station.pr.c`; `frelay/frms_bar_graph.pr.c`,
`frms_frad_conn_v2.pr.c`; `lane/lms_lane_if_v3.pr.c`, `lms_les_v3.pr.c`; `manet/manet_imep.pr.c`,
`manet_tora.pr.c`, `manet_tora_imep.ex.c`; `mobile_ip/mobile_ip_support.ex.c`;
`utilities/oms/oms_failrec_support.ex.c`. Here `op_sim_anim` answers `OPC_FALSE` and each
`op_anim_*` links and aborts by name (`refport/src/opnet_c_shim.cpp`, `NETLAB_NO_ANALOGUE`); a few
names are not declared at all, which is why `comm_station` does not compile.

**What animation alone blocks is one device.** Going through every device's missing models
(`library/devices/index.tsv` against the registry of 117) and each model's closure:
`Failure Recovery` (`oms_failrec`, whose one support file calls `op_anim_lprobe_anvid` on every
run, `oms_failrec_support.ex.c:90`, `:163`, before any test of `op_sim_anim`). A second,
`comm_station_adv`, needs animation and `op_pk_bcast_unique`. No other device is decided by it:
the bridges' calls are not reached because `bridge_dispatch_v2` and its children are this product's
C++; `lms_*` sit behind the ATM closure, eight to eleven missing models per device;
`mobile_ip_support.ex.c` is one file of the 24-file IP closure, where it is one problem of many;
the MANET and frame-relay callers are children behind the same closure; `frms_bar_graph` is named
by no device. The OVIS family is separate and larger: **eight devices**, each with one model,
`ovis_anim_*`, calling 39 distinct `Ovis_*` procedures of the 3D network visualiser
(`~/opnet_std/kernel_include/ovis*.h`, 1775 lines) and failing to compile here on those headers
(`ets_pstate.h`, `prg_color_from_hls`, and a `PrgT_Profile_Data_Entry` that clashes with ours).
Five of the eight do nothing unless `Ovis_Network_Visualization_Is_Enabled` says so;
`ovis_anim_dump`, `ovis_anim_pkstat` and `ovis_anim_sim_time_display` do not ask.

**The cheapest faithful answer is the reference's own build without animation.** With
`OPD_SUPPORT_ANIMATION` undefined, the kernel's `op_kp_cover.h:172-226` makes every `op_anim_*` a
no-op: the viewer, macro and drawing calls that return an id return `OPC_ANIM_ANVID_NONE` or
`OPC_ANIM_ID_NIL`, the rest expand to nothing, and `op_sim_anim` is `OPC_FALSE` (`:1808-1812`),
which ours already is. A run of this product is that build: nothing displays it. Replacing the
aborts with those values -- about twenty one-line bodies, the missing declarations taken from the
kernel's prototypes -- changes no result anywhere and completes `Failure Recovery` (pending a test
of its failures, which act on a link's `condition` that nothing here obeys yet, the second
round's other reason). Recording the calls into a run artefact the interface could replay is a
superset that can come later on the same bodies; it must still return the NIL values and keep
`op_sim_anim` false, or the models would take their animation branches and the run would differ
from the reference's batch run. OVIS is the same choice at a larger price: answering
`Ovis_Network_Visualization_Is_Enabled` with false makes five of the eight inert, the other three
need all 39 procedures to answer something, and all eight need the kernel's headers reconciled with
ours first. For one device by `op_anim_*` and eight by OVIS, the recommendation is the no-op
bodies now, the OVIS headers when the 3D visualiser is wanted, and the recording when the
interface has somewhere to play it.

**Animation, built (2026-12-23): the reference's no-animation kernel, and `Failure Recovery` runs.**
The proposal was approved as made. The fifteen `op_anim_*` C entry points `opnet.h` declares
(`refport/src/opnet_c_shim.cpp`) and the KP layer's `op_anim_macro_create` / `op_anim_macro_close`
answer what `op_kp_cover.h:172-226` makes them without `SUPPORT_ANIMATION`: a probe or viewer
`OPC_ANIM_ANVID_NONE`, a macro or drawing `OPC_ANIM_ID_NIL`, every other call nothing (so
`op_anim_ime_gen_pos` leaves its two outputs unwritten). One value is not in the headers:
`op_anim_igp_macro_draw` is the kernel's `prim_anim_dummy_vararg_proc_andid`, given
`OPC_ANIM_ID_NIL` like the rest of that arm; its one caller only hands it back to the no-op redraw.
The KP table moves two rows from unimplemented to adapted (22 unimplemented now). No recording.
`comm_station` still does not compile: it needs `op_anim_mgp_*` and `op_anim_mme_nobj_pos`
names `opnet.h` does not declare, and `op_pk_bcast_unique` with two arguments.

**`oms_failrec` runs**, generated by `op_mko` from `utilities/oms/oms_failrec.pr.m`
(`refport/ref/src/oms_failrec.pr.c`), with the reference's `oms_failrec_support.ex.c` and its header
verbatim: the only process of `Failure Recovery`. Census, measured on the merge with `33f1a1ae`
(on the merge with `eb39edd2`, D2 and D3 are 100 with the five coax devices): registry
122 -> 123, D1 105 -> 106, D2 94 -> 95, D3 94 -> 95, one short 37 -> 36, one short and D2 28 ->
27, uncovered 63 -> 62, partial 233, and **the control moves by its own member, 23 -> 22**: the
node has no transceiver. What it does by default is read two empty schedules and wait in `init`.
A row naming a node or link schedules a call at its time, and the call writes that object's
`condition` (`oms_failrec_support.ex.c:549-591`, `:656-695`) -- the reference's way to fail it.
Until 2026-12-25 this product's nodes and links did not act on `condition`, so that write was
**refused by name** in the C shim. Since then the node's two schedules and its `Node Failure Mode`
are read before the run into `process::Network::fail` / `recover` (`refport/src/refport_failrec.cpp`,
`sim/docs/process.md` 8.1c, finding K151), so the write agrees with the timeline and is accepted;
one that does not agree is still refused by name (`ctest -R refuses_failrec`).
Porting it found a gap of ours: `op_id_from_name` compared the object type exactly, so the
metatype lookups of `oms_failrec_support.ex.c:238`, `:1026` and `oms_tan.ex.c:493` all answered
not found, and a row was silently skipped; it now takes a metatype, as `op_topo_child` does.
The support file's information record leaves two fields unset, finding K130; here both read
zero, which is harmless.
**Both compounds always exist (2026-12-28).** `oms_failrec.pr.c:148-152` reads the two
configuration compounds into temporaries it never initialises (`:114-115`); the reference always
resolves a compound attribute to an object, so there that is safe. Here a compound the network did
not give stayed absent, the get failed, and the stack's contents went to
`oms_failrec_info_record_init`: in one address layout in about ten, the stale value was the
module's own objid, its `Node Failure/Recovery Configuration` compound was read as a link row with
no `Name`, and `oms_tan.ex.c:413-421` returned that empty decomposition without freeing it, which
is how LeakSanitizer found it (`netlab_device_coverage_tests "[failrec]"`, Debug ASan, GCC 15.2.0,
on the K152 branch). The run itself depended on the stack. oms_failrec now has a compound
declarer like the other tail models (`refport_tail_models.cpp`, `kDeclarers`), so both exist,
empty, before the first begin-simulation interrupt; test `oms_failrec's two compounds exist`.
Tests: `netlab_refport_tests "[oms_failrec],[anim]"` (each no-animation answer; the defaults; a
row ignored with modeling disabled, a row naming nothing skipped, a row acting only at its time)
and `netlab_device_coverage_tests` (the library's `Failure Recovery`, D3), each shown red once;
`netlab_refport_tests "[failrec_tables]"` and `netlab_device_coverage_tests "[failrec]"` for the
schedules read into the failure timeline (2026-12-25).

### The models that ship without C (2026-12-22)

Of the library's 353 `.pr.m` files 181 ship with no `.pr.c`, and until now a model in that set
could be read and not ported. The reference's own `op_mko -type pr -m <model>` turns a `.pr.m`
into the C form (found by the token-ring work; its notes are with the probe drivers). All 181
were put through it in the reference VM:

- **175 of 181 generated.** The six that did not are refused by the tool itself with "No states
  are defined in the process model": `bursty_multi_source`, `bursty_multi_source_child`,
  `srp_mac_interface_v2`, `srp_mac_v2`, `zigbee_application`, `zigbee_network`.
- **The control: eight models that DO ship a `.pr.c`** (`tr_llc_interface_v2`, `ip_encap_v4`,
  `sink`, `igrp`, `oms_simple_cpu`, `tr_mac_op_v2`, `ethernet_mac_v2`, `tcp_manager_v3`) were
  regenerated the same way, and each differs from the shipped file in exactly one line, line 7,
  the stamp that carries the time and the machine. So the generated C is the C the reference
  would have shipped.
- The tool was run with `-mod_dirs` on a copy of each `.pr.m` in a directory of its own, so that
  it writes beside the copy and not into the installation. **Two hand runs before the driver
  existed did not** (2026-12-22 19:29 and 19:30 VM time, `op_mko -type pr -m tr_sink` and
  `-m tr_hub_proc`, kept in the VM poller's `done/` directory): without `-mod_dirs` the tool wrote
  `tr_sink.pr.c`, `tr_sink.dev32.i0.pr.obj`, `tr_hub_proc.pr.c` and `tr_hub_proc.dev32.i0.pr.obj`
  into the installation's `models\std\tr`. They were ADDITIONS, not overwrites: the backup image
  of 2026-12-21 (`/home/user/hdd/backup/opnet-vm/2026-12-21-stopped/data.img`, read with
  the read-only MFT reader written for issue #265, commit 3394c865, which is not on this branch) holds the four models' `.pr.m` and no
  other file of any of them anywhere on the volume. A delete of exactly those four files was sent
  to the VM at 21:47; its answer was not kept, so that the installation is clean again is NOT
  verified. The driver now rejects a staging directory under the installation, and lists every
  `<model>.*` file of the installation before and after each `op_mko`, failing the batch if the
  two lists differ -- a check that also covers the controls, whose shipped `.pr.c` the earlier
  `.pr.c`-only check skipped. That guard has not yet run against the VM.
- **Where it is.** Outside this repository, pending the owner's decision on the probe sources:
  `~/netlab-oracles/opnet/generated-pr/`, laid out like the reference tree, with a
  `manifest.tsv` of one row per model (the `.pr.m` and its sha256, the generator command, the
  output and its sha256), the tool's log per model, and the eight controls. The driver is
  `~/netlab-oracles/opnet/ema/src/nlgenpr_generate.py`; its `--check` re-verifies every checksum.
  A generated file ported into `refport/ref/src` names its manifest row in its header.

`sim/tools/opnet/port_rank.py --generated <dir>` reads them, and the ranking changes shape: **125
of the 132 missing models now have C to port**, where it was the handful that ship a `.pr.c`.
Measured against the GCC 15 Debug archives of this branch at `d0f2a247` (registry 99, D1 50
before `tr_hub_proc` was added); 136 of the 175 generated files compile against this product's
headers as they stand. The top fifteen by devices completed:

| model | devices naming it | completes | brings to one short | source | compiles | files its closure needs | unresolved | children by name |
|---|---:|---:|---:|---|---|---:|---:|---:|
| `fddi_mac_v4` | 46 | 12 | 1 | generated | no | - | - | - |
| `telecom_switch` | 6 | 6 | 0 | generated | yes | 0 | 0 | 0 |
| `eth_mac_v2` | 24 | 5 | 0 | generated | yes | 0 | 0 | 0 |
| `fddi_hub_proc` | 4 | 4 | 0 | generated | yes | 2 | 0 | 0 |
| `serial_hub` | 4 | 4 | 0 | generated | yes | 30 | 7 | 2 |
| `tr_hub_proc` | 4 | 4 | 0 | generated | yes | 0 | 0 | 0 |
| `rpg_dispatcher` | 3 | 3 | 0 | generated | yes | 4 | 0 | 4 |
| `tdma_mac` | 8 | 2 | 1 | generated | no | - | - | - |
| `wlan_dispatch` | 17 | 2 | 0 | generated | yes | 0 | 1 | 0 |
| `ip_traf_gen` | 2 | 2 | 0 | generated | yes | 0 | 0 | 0 |
| `ip_vpn_config` | 2 | 2 | 0 | generated | yes | 2 | 0 | 0 |
| `igrp` | 148 | 1 | 10 | shipped | yes | 27 | 7 | 2 |
| `x25_rte` | 2 | 1 | 0 | generated | no | - | - | - |
| `Plane` | 1 | 1 | 0 | generated | yes | 0 | 0 | 0 |
| `Starburst_hub` | 1 | 1 | 0 | none (`.pr.m` only, not in the 181's output) | - | - | - | - |

`fddi_mac_v4` did not compile for ONE reason, and it was ours: `OPC_TIME_INVALID` was not in our
`opnet.h`. It has to come from the constants tool and not from a typed number (finding K57); it
did, and the model has landed (the fifth 2026-12-22 move above).
`tdma_mac` wants pointer types `op_pk_nfd_get_ptr` does not take here and an undeclared
`prg_vector_find_and_remove`; `x25_rte` an unknown type `Route`. "Compiles and links with nothing
added" is where a port STARTS: `tr_hub_proc` was that row, and landing it still took reading its
`.pr.m` for the begin-simulation interrupt, a leak suppression for a table the model never
frees, and a refusal across partitions. Five rows of this table have landed:
`tr_hub_proc`, `fddi_hub_proc`, `telecom_switch`, `fddi_mac_v4` and `eth_mac_v2` (5, all of them
on a bus, so D1 and not D2; it needed the bus objects of finding K88 and the two statistic-wire
readings of K89, `ethernet.md` section 9). By devices completed the next are `serial_hub` (4,
behind the same IP support layer as `igrp`), `rpg_dispatcher` (3,
four children created by name) and `ip_traf_gen` (2).

**What these figures measure, stated plainly (2026-12-21).** They are counted against that
92-name `netlab::process::ProcessModelRegistry`, which **no product code reaches**: every call of
`register_ref_models` and all 7 calls of `instantiate_device` are in tests, and `netlab info`
lists the three `netmodel::ProcessRegistry` factories instead, none of the 92 among them. So D1,
D2 and D3 state **what a test can instantiate, not what `netlab run` can run**. They are measured
and they are correct; they are narrower than they read. The two-registry split is described under
"The two registries" below and is being closed separately - when it is, these figures should be
re-measured rather than carried over.

**The 2026-12-21 move is `tr_mac_op_v2`**, and it is the one this section predicted to the device:
D1 33 -> 47 and D2 30 -> 44, the fourteen Token Ring bridges, switches and layer-4 switches, every
one of them `ptp` with one channel. All fourteen are D3 as well, not merely D2:
`netlab_device_coverage_tests` instantiates each and runs it through the kernel for a simulated
second, asking the running modules for their point-to-point transmitter and receiver statistics, and
`ran` went 22 -> 36 there. What the model does inside those devices is its unconnected branch and
only that. On 2026-12-21 the reason was that nothing in this product created a link object
(finding K43); since 2026-12-22 one can be created and the reason is that a device on its own has
none - see "Links exist" below. Either way the figure is honest about reach: the devices build and
run, and the ring does not form.

**The 77 that are model-complete** are the 33 named here, the fourteen Token Ring devices
`tr_mac_op_v2` completed on 2026-12-21, the three `oms_resource_manager` completed on
2026-12-22, and from generated C the same day the four Token Ring hubs (`tr_hub_proc`), the
four FDDI hubs (`fddi_hub_proc`), the six telecom devices (`telecom_switch`),
`tr_station_adv` (`tr_mac_interface`) and the twelve FDDI bridges and switches (`fddi_mac_v4`). The 33 are the 4 module-less nodes, 4 single-processor configuration
nodes (`gna_attrib_definer_adv`, `gna_custom_task_config_adv`, `gna_profile_config_adv`,
`mpls_config`), 24 ethernet hubs, switches, bridges, layer-4 switches and the switched packet
analyser, and `ethernet_station_adv`. The last one is the first *host* in the library to be
model-complete; it needs `bursty_source`, `ethernet_mac_interface`, `ethernet_mac_v2` and `sink`,
and what the figure 28 was missing was `bursty_source`, which the `apps` module registers. That is
the whole character of the correction: 28 was not measured, it was a list, and the list was short.

**The 46 that are buildable** are the 4 module-less nodes, the 4 configuration nodes, 22 of the 25
ethernet devices that have transceivers - hubs, switches, bridges and layer-4 switches - the
fourteen Token Ring devices `tr_mac_op_v2` added on 2026-12-21, and `ethernet_lan_probe_adv` and
`tr_pkt_analyzer_adv` from 2026-12-22. Earlier the same day the figure was
30, and before the transceiver mapping it was 8 with all 25 ethernet devices refused; the next
subsection is what changed and why.

### Links exist; the census does not move, and why (2026-12-22)

`process::Network` creates point transmitters, point receivers, their channels and simplex and
duplex point-to-point links (finding K43, `sim/docs/process.md` 8.1), and `instantiate_device`
creates a library device's `ptp` transceivers as those objects. Measured by
`netlab_device_coverage_tests`, GCC 15.2.0, the development build, tree at the tip of
`sim/k43-link-objects`:

| | before | after |
|---|---|---|
| **D1** model-complete | 47 | **47** |
| **D2** buildable | 44 | **44** |
| **D3** devices with transceivers that run | 36 | **36** |
| devices one model short | 87 | **87** |
| registry | 92 | **92** |
| point transmitter / receiver objects in those 36 devices | 0 / 0 | **1264 / 1264** |

**Nothing moved, and that is the right answer rather than a disappointing one.** D1 counts process
models and none was added. D2 and D3 are properties of one device on its own, and a link is not
part of a device - it joins two. The five figures above the last row are the control: they were
expected not to move and did not. The last row is what did: every one of the 2528 transceivers in
the 36 devices was a processor the day before and is the reference's own object type now, each
with one channel under a `channel` compound, which the D3 case asserts for all of them.

**What a link buys, and what it does not yet.** Two `tr2_switch_adv` devices joined by a duplex
link on port 0 are built by the `[links]` case: port 0's MAC reaches its transmitter, the link, the
far receiver and the far MAC by the reference's own walk, and port 1 of each is still the
unconnected port. The case **does not run them**, and says so. It is no longer a model that
stands in the way. With a link attached, `tr_mac_op_v2`'s `init` takes its connected branch; on
2026-12-22 that stopped first at the process registry's pointer attribute (finding K49), then at
`op_pro_create ("tr_llc_interface_v2", ...)` (`tr/tr_mac_op_v2.pr.c:423`), and both are answered:
the LLC interface is ported (`tr/tr_llc_interface_v2.pr.c`, 1021 lines, five states, with
`utilities/oms/oms_vlan_support.ex.c`, 135 lines, verbatim under
`sim/modules/refport/ref/src` with their provenance marked).

**How far a ring gets now**, on hand-built stations (`sim/modules/refport/tests/test_tr_ring.cpp`;
GCC 15.2.0, Debug with ASan and UBSan, 2026-12-22):

* A quiet shared ring of two or three stations registers, resolves its ring id and addresses,
  creates an LLC child per station and comes to rest in `repeat` after five invocations a
  station: one station spawns the token and the reference parks it, because nobody has a frame
  (`Tk_Block_Base_Station`, `tr/tr_mac_op_v2.pr.c:678-683`). A switched pair rests in `switched`
  after three. Nothing ends the run.
* With a layer above each MAC, registered the way the MAC looks for one, a 1000-bit packet handed
  to station 0 at 0.1 s is encapsulated by the LLC child in a `tr_mac_fr`, the parked token is
  released, station 0 transmits on receiving it, and station 1's MAC hands the packet up with
  station 0's address in the `tr_mac_ind` indication. A third station repeats the frame and
  hands nothing up. The same at 1 and 2 declared partitions and 1, 2, 4 and 8 threads.
* **Compared with the reference, 2026-12-22** (`~/netlab-oracles/opnet/ema/src/NLTRmk.em.c` modes
  1 to 3: `tr_station_adv` with the process above its MAC replaced by one that sends the same
  packet at the same time and prints the arrival; `netlab_refport_tests "[k69]"` here, GCC 15.2.0,
  Debug):

  | ring | reference | here | |
  |---|---|---|---|
  | switched, two stations | 0.100073000 s | 0.100073000 s | **equal** |
  | shared, two stations | 0.100017899375 s | 0.100021799 s | 3.9 us late |
  | shared, three stations | 0.100016099375 s | 0.100025099 s | 9.0 us late |

  The switched figure was 0.100078 here until the same day: the frame weighed 248 bits instead of
  168 because an unset field was charged (finding K73). The two shared figures were wrong until
  2026-12-23 for a reason that is not in the MAC at all: the ring's round-trip time is summed one
  zero-delay step after every station has stored its hop delay, the reference's kernel runs the
  events of one instant in the order they were scheduled, and this kernel ran them module by
  module, so the sum was taken before the other stations had stored anything (finding K72, which
  works the reference's two figures out from the model's own arithmetic). The kernel's order is
  the reference's now and both figures are the reference's to the nanosecond.

Two defects of ours were found by getting this far, both in how the kernel shim's untyped packet
accessors chose between four bytes and eight (finding K69), and two shim procedures the model
needs are there: `op_intrpt_port_register`, one of the 33 finding K52 wired, and
`op_pk_format_print_proc_set`, which K52 left refused and of which only the registration is kept
here - the procedure is recorded and never called, because nothing prints a structure field.

The placement rule stands: every token-ring MAC of a network in one partition, and one network
that runs reference models alive at a time (K50; `process.md` section 8.3). The three formats the
MAC and its child create are declared by the product (`sim/modules/refport/src/tr_formats.cpp`).

### The token-ring devices on a link (2026-12-22)

Token ring is the first medium whose library devices went from "build, and run alone on the
unconnected branch" to exchanging frames with each other. Measured by
`netlab_device_coverage_tests "[tr][links]"`, GCC 15.2.0, Debug with ASan and UBSan, tree at
`14d76db8`. Every device comes from its own document; the link is 16 Mbit/s and 1 us; nothing
is configured except what is named.

**What each device has above its MAC, and whether this tree has it.** Read from the library
documents with `sim/tools/opnet/port_rank.py`'s registry list:

| devices | above the MAC | here |
|---|---|---|
| the fourteen bridges and switches: `tr{2,4,8,16}_bridge_adv`, `tr{2,4,8,16,64}_switch_adv`, `tr{4,8,16,64}_layer4_switch_adv`, `tr8_switched_pkt_analyzer_adv` | `bridge_dispatch_v2` and the spanning-tree entity it creates | **ours**, the Ethernet module's bridge, not the reference's C; it had to learn that a `tr_mac_op_v2` is a port |
| `tr_station_adv` | `tr_mac_interface`, a source (`bursty_gen`) and a `sink` | **ported this round**; the other two were there |
| `tr_pkt_analyzer_adv` | `oms_resource_manager`, an analyzer | model-complete; its node model spells its MAC's `Default (Switch)` row out field by field, which the preset script refused by name; since the values are applied (section 2b, branch `sim/device-attrs-apply-mac`) the MAC gets the row, promiscuous |
| `tr{4,8,16,32}_hub_adv` | `tr_hub_proc` | **missing.** One model short. Its C can be generated (below) and was not ported |
| `tr_wkstn_adv`, `tr_server_adv`, `tr_printer_adv` | `arp`, the IP stack, and `dhcp_mgr`, `server_mgr` | two models short, neither a token-ring model |
| the gateways, routers and firewalls | the same and `igrp`, `rrp_mgr`, and for some the FDDI, ATM, Frame Relay and LANE models | not token ring's to supply |
| `eth*_fddi*_tr*_switch_adv` | `fddi_mac_v4` | one model short |

**What runs.**

* **Each of the fourteen bridges and switches, joined to its twin by one link.** The linked
  port's MAC registers, resolves ring and address and rests in `switched` with its LLC child;
  every other MAC of both devices is the unconnected port. The bridge finds the MAC as its one
  connected port, takes the port's address from the MAC's registry record and the path cost
  from the link's rate -- 62 at 16 Mbit/s and 250 at 4. Three BPDUs go each way in the first
  second, each framed by the LLC child from a `mac_request` and handed up at the far end with
  `tr_mac_ind`; the device created first is the root, the other reaches it through its port at
  cost 62, and both ports are forwarding. All three of the second bridge's BPDUs are counted at
  the root and two of the root's three at the second bridge -- which one is not, and why, was
  not looked into. **Not compared with the reference**: no reference run of two token-ring
  switches exists.
* **Two `tr_station_adv` on one link, and this one IS compared.** In the reference
  (`NLTRmk.em.c` mode 4: the installation's own `tr_mac_interface` and MAC, the source and sink
  replaced by a process that sends and prints) both stations send and **nothing arrives** at the
  model's default destination range, and with "Highest Destination Address" set to 1 a packet
  sent at 0.1 s arrives at 0.100073 s and one sent back at 0.2 s at 0.200073 s. Here: nothing at
  the default, and with `high dest address` 1 every one of 150 packets each way arrives 73 us
  after it was sent. The default's silence is the reference model's own defect, reproduced and
  not repaired (finding K76).
* The same results with a second partition declared and at 1, 2, 4 and 8 threads.

**What does not run, and why.**

* **More than one ring with a bridge or a switch among them runs since 2026-12-23** (finding K72,
  closed): a station, two switches and a station in a row, and two switches joined twice, each
  run a second with every MAC in `switched`, one root bridge and the other reaching it at cost
  62, where each was a segmentation fault inside the reference's address package and then a
  refusal by name under the kernel's old order of one instant
  (`netlab_device_coverage_tests "[k72]"`, GCC 15.2.0 Debug ASan/UBSan). A station on a switch
  port stays up through the switch's BPDUs; under the old order one ended the run at the first.
  **A frame has still not crossed a token-ring switch from one station to another here**: those
  runs carry no station traffic, and none has been tried.
* **A station left on no link ends the run** from its `tr_mac_interface`, at t = 0, with "Either
  zero or several Token Ring MAC processes found in the interface": its MAC is in
  `mac_not_used`. Recorded as measured and pinned by a test; whether the reference ends a run
  for an unconnected token-ring station was not measured.
* The four hubs, the three IP end stations and everything with a router in it: missing models,
  as the table says.

**Three things had to be true that were not, all ours.** A link's rate did not reach a
transceiver that states none, and 9735 of the library's 9987 transceiver modules state none, so
a 16 Mbit/s port cost 19, the cost of the transceiver model's own 100 Mbit/s default
(`Network::add_link`; that an unstated channel follows its link is measured). The device
library carries structure and no attribute values, so every MAC was a host's; which of its two
presets each of the 304 token-ring MACs in 53 node models is given is now read from the `.nd.m`
files by `nd_mac_parameter_presets.py` (in `sim/tools/opnet/census/`) and committed as
`module_attr_presets.tsv` in the device library (46 host, 258 switch, one refused; a ctest
checked it). The script, the table and its check were removed on 2026-12-31 when the documents'
own values replaced them (section 2b, "The values are applied"). It reads `fddi_mac_v4`'s as well since
2026-12-22 (597 MACs in 84 node models, 117 host, 480 switch, two refused) and the coax MAC
`eth_mac_v2`'s since 2026-12-23: 652 MACs in 97 node models, 142 host and 510 switch, the two
refusals (`fddi_cache_server_adv`, `tr_pkt_analyzer_adv`, whose parameters are assigned no symbol
the script recognises) unchanged. Since 2026-12-25 (branch `sim/eth-mac-presets`, finding K117) it
reads this product's point-to-point and hub Ethernet MAC `ethernet_mac_v2` too: 1742 MACs in 196
node models, 513 host and 1229 switch, the same two refused. That adds 1088 rows in 116 node
models, 717 switch (every port of the `eth*`/`ethernet*` switches and bridges) and 371 host, and
moves no existing row. Two `ethernet_mac_v2` node models, `ethernet_pkt_analyzer_adv` and
`ethernet_cache_server_adv`, assign no symbol: they spell the row out field by field, "count, list,
TAB, Promiscuous Mode, Enabled", which are exactly the tokens with which
`ethernet/ethernet_mac_v2.pr.m` defines "Default (Switch)". For that model the script records a
spelled-out value equal to one symbol's definition as that symbol (`SPELLED_OUT`, reading the
definition from the `.pr.m`); `tr_pkt_analyzer_adv` spells `tr_mac_op_v2`'s out the same way and
is left refused. Our `ethernet_mac_v2` keeps `MAC Parameters` as flat scalars, so
`model::instantiate_device` expands its preset into `MAC Parameters.Promiscuous Mode` when it
builds the module, and a value written afterwards still wins. Without that, a library switch or
bridge built from its document dropped unicast for every station behind another port (K117,
measured 50 frames in, 0 out; now 50 of 50). The expansion went with the table on 2026-12-31: the
document's carried `Default (Switch)` row is written into the same flat attributes (section 2b). And an installed ICI carried what it held when
it was installed (finding K75).

**`.pr.m` is not the end of the road: the reference's own `op_mko` turns one into C.** This
document and `port_rank.py` treat a model that ships only as `.pr.m` as "binary only: nothing to
port". `tr_mac_interface` shipped that way. In the reference installation,
`op_mko -type pr -m <model>` writes the `.pr.c` the product itself compiles from it; the control
was to regenerate `tr_llc_interface_v2`, whose `.pr.c` does ship, and compare: one line differs,
the generation stamp. Of the 353 `.pr.m` files under `~/opnet_std/std`, 181 have no `.pr.c`
beside them (2026-12-22: `find . -name "*.pr.m"`, and for each whether the same path ending
`.pr.c` exists). The generated files for `tr_mac_interface`,
`tr_hub_proc`, `tr_ring_out_proc` and `tr_sink` are kept outside the repository under
`~/netlab-oracles/opnet/generated-pr-c/tr/`; only the first is in the tree, with its provenance
in its header. Nothing was added to `~/opnet_std/std`, which other censuses read.

**What that does to the ranking.** `port_rank.py` on this tree (2026-12-22, `14d76db8`, GCC
15.2.0 Debug archives; the command is in the script's header, with `--top 12` and the registry
line of `netlab_device_coverage_tests "the census against the product's own registry"`):
registry 99, missing 131, D1 51, one short 90 of which 36 transceiver-free. Its first eleven
rows are **all `.pr.m`**, the column the script reads as "nothing to port":

| model | devices it completes alone | brings to one short |
|---|---|---|
| `fddi_mac_v4` | 12 | 1 |
| `telecom_switch` | 6 | 0 |
| `eth_mac_v2` | 5 | 0 |
| `fddi_hub_proc`, `serial_hub`, `tr_hub_proc` | 4 each | 0 |
| `rpg_dispatcher` | 3 | 0 |
| `tdma_mac`, `wlan_dispatch`, `ip_traf_gen`, `ip_vpn_config` | 2 each | 1, 0, 0, 0 |

The first model that ships as C is `igrp`: one device, 33 further files, 8 unresolved symbols.
So the cheap half of the census is behind `op_mko`, not behind the `.pr.c` list, and the script
cannot cost any of it -- it has no generated file to compile. **Not done here:** generating the
181 and teaching `port_rank.py` to read them; the figures above are the script's as it stands.
`tr_hub_proc` is the token-ring one (four hubs, each one model short) and is the next port on
this medium.

### The transceiver mapping, and a correction this section had to make

**The correction first, because it is the point.** This section used to say that which process
model a library transmitter becomes "is a per-medium decision the library does not record". **That
was false, and it was false for want of looking at the document.** Every one of the library's
**9987** transmitter and receiver modules carries a `transceiver` attribute, and its value is
`ptp`, `bus` or `radio` - the reference's own object kind, `OBJ_ND_PT_TX` / `OBJ_ND_BU_TX` /
`OBJ_ND_RA_TX`. Not one module is missing it: 9674 `ptp`, 134 `bus`, 179 `radio`, 0 unrecorded, and
`netlab_device_coverage_tests` asserts all five of those numbers so the claim cannot go stale the
way its predecessor did.

**The pipeline stages settle it from the other side, in the reference's own words.** Of the 105
`.ps.c` files in `~/opnet_std/pipeline_stages/`, three families are the media and their own first
comment line says which:

| file | the reference's own description |
|---|---|
| `dpt_txdel.ps.c` | "Default transmission delay model for **pt-to-pt link** Transceiver Pipeline" |
| `dbu_txdel.ps.c` | "Default transmission delay model for **bus link** Transceiver Pipeline" |
| `dra_txdel.ps.c` | "Default transmission delay model for **radio link** Transceiver Pipeline" |

`dpt_*` has 10 stages, `dbu_*` 6 and `dra_*` 20; every other prefix is a *variant* of one of the
three, not a fourth medium (`umts_dra_*`, `wlan_*` and `tdma_*` are radio, `docsis_*` is a bus,
`eth_hub_txdel_bgutil` and `fc_txdel_bgutil` are point-to-point). There are three media in the
reference and three values of the attribute, and they are the same three. "Transceiver Pipeline" is
also the reference's own name for what a transceiver *does*, which is the point: a transceiver is
its pipeline.

**And the correspondence is line-for-line, not thematic.** `dpt_txdel` is five statements long: it
takes the transmitter channel's objid from the packet, reads **that channel's `data rate`
attribute**, divides the packet's total size by it, and stores the result as the transmission
delay - ending the simulation by name if the attribute is missing. `PtpTransmitter::start_next`
does the same arithmetic on the same attribute, and `eth_pt_rx` carries `dpt_error`'s bit-error
draw and `dpt_ecc`'s threshold comparison. Our point-to-point transceiver models **are** the `dpt_*`
pipeline under another name; that is why naming them from the medium is a reading of the document
and not a guess, and why the `eth_` prefix on them is an accident of which module needed them first
rather than a statement about Ethernet.

So a `ptp` transceiver on an ATM device wants the same pipeline as one on an Ethernet hub: it is
the *link* that differs between them, and a link is not part of a device. The mapping:

| `transceiver` | channels | becomes | why |
|---|---|---|---|
| `ptp` | 1 | `eth_pt_tx` / `eth_pt_rx` | the point-to-point pipeline, which is what the attribute names |
| `ptp` | > 1 | `eth_pt_tx` / `eth_pt_rx` with that many channels (since 2026-12-24, branch `sim/ptp-multichannel`; refused before) | channel i is the transmitter's input stream i and the receiver's output stream i, and a link joins channel i to channel i; what the reference does with channels 1 to 3 of the four devices that declare four is §3 |
| `bus` | any | **refused** | a bus transceiver is a tap, and both the carrier sense and the collision state live on `eth_bus_medium`, a network object the device document cannot carry - the reference holds it on the bus *link*. Its statistic wires name statistics the medium registers and the receiver does not. |
| `radio` | 1, its stream peer running `wlan_dispatch` or `wlan_mac` | `wlan_radio_tx` / `wlan_radio_rx`, created as the reference's RATX / RARX objects (2026-12-24) | the wireless module's pipeline is the WLAN one, which is what the reference gives the radios of those two MACs (every node model that names `wlan_txdel` runs one of them); the medium is outside the device, as a bus is, and `wireless::attach_to_radio_medium` (`sim/modules/wireless/include/netlab/wireless/device_radio.hpp`) puts a device's radios on it |
| `radio` | otherwise | **refused** | a radio served by any other process (the jammers', TDMA's, WiMAX's) has stages of its own (`dra_*`, `tdma_*`, `wimax_*`), which this product does not carry; refused by the serving model's name |
| not recorded | - | **refused** | no module in the library is this today, and the refusal exists so that one arriving is reported rather than assumed |

**Statistic wires, where a silent no-op was waiting.** The library spells a transceiver-sourced
wire's source as `[0].point-to-point receiver.busy`. The bracketed number is the *channel*, and
every one of the 2929 transceiver-sourced wires in the library names channel 0, so the prefix is
stripped and the remainder has to be a statistic the model registers. It has to be checked, not
assumed: `ProcessorModule::add_out_statwire` **accepts a source statistic that matches nothing** and
the wire then carries no value - and `ethernet_hub_v2` reads exactly these wires to learn that a
port is receiving, so a dead one is a device that instantiates and does not work. Both the coverage
predicate and `instantiate_device` refuse a wire that does not resolve, and the D3 test asks the
*running* modules (`Network::local_stat`) whether the statistic exists under the name the wire uses,
for every transceiver of every newly buildable device. That is the check that the mapping produced
live wiring rather than a device that merely constructs.

**What is still refused, by name.** Three of the 33 model-complete devices remain unbuildable, each
for a stated capability gap rather than an avoided guess:

| device | why |
|---|---|
| `ethernet_station_adv` | its transmitter and receiver each declare **4 channels** (§3; built since 2026-12-24) |
| `ethernet8_switched_pkt_analyzer_adv` | the same, 4 channels on three receivers (built since 2026-12-24) |
| `ethernet2_bridge_adv` | its wires want `point-to-point transmitter.queue size (packets)`, which our transceiver models do not register |

**What exercising one device can and cannot show.** All 22 newly buildable devices are instantiated
into a real `process::Network`, run through the kernel, and checked for their transceivers'
statistics - D3, not D2. One of them, `ethernet4_hub_adv`, is driven: a source plays the far end of
port 0's link, the receiver times the frame, the statistic wire's rising edge reaches the hub and
the hub counts the frame. What a single device **cannot** be made to do is repeat it:
`ethernet_hub_v2` repeats to the clients it discovers behind its ports at initialisation, and a
device instantiated on its own has none, so `clients_` is empty and `pk_send_enter` sends no copies.
Showing a frame crossing a hub needs a *network* of devices joined by links, which is the next piece
of work on this seam and not this one.

### Two rankings, and they are not the same list

`ranked_missing` answers *what blocks the most devices*. Against the empty registry - the figure
that describes the library rather than the product, and the one the test pins because it cannot
drift at all - it is:

| process model | devices naming it |
|---|---|
| `tpal_v3` | 214 |
| `ip_dispatch` | 213 |
| `ip_encap_v4` | 213 |
| `rip_udp_v3` | 206 |
| `tcp_manager_v3` | 203 |
| `dhcp_mgr` | 187 |
| `rsvp` | 180 |
| `ip_arp_v4` | 173 |
| `rip_v3` | 171 |
| `oms_resource_manager` | 158 |

All ten but `dhcp_mgr` and `oms_resource_manager` are **already registered**; against the product's
actual registry the head of the list is `dhcp_mgr` (187), `oms_resource_manager` (158), `igrp`
(148), `ip_system_management` (145), `legacy_protocols` (134), `rrp_mgr` (105), then the six
`ams_atm_*` models at 70 each and `server_mgr` at 69.

The other ranking answers *what would become model-complete if this one model landed and nothing
else did* - the devices that are **exactly one model short**:

| process model | devices one short | of those, transceiver-free | of those, D2 at once *under the mapping* |
|---|---|---|---|
| `tr_mac_op_v2` | 14 | 0 | **14** |
| `fddi_mac_v4` | 8 | 0 | **8** |
| `telecom_switch` | 6 | 0 | **6** |
| `eth_mac_v2` | 5 | 0 | 0 |
| `fddi_hub_proc` | 4 | 0 | **4** |
| `serial_hub` | 4 | 0 | **4** |
| `tr_hub_proc` | 4 | 0 | **4** |
| `ip_vpn_config` | 2 | 2 | 2 |
| `oms_resource_manager` | 2 | 0 | 1 |
| `wlan_dispatch` | 2 | 0 | 0 |
| 44 further models | 1 each | 34 of the 44 | 37 of the 44 |

**That table is the list as it stood before `tr_mac_op_v2` landed, and it is kept as the record of
what was predicted.** Re-measured on 2026-12-22 at `3e82bf15`, after both that model and the
resource tier, `netlab_device_coverage_tests` prints: `fddi_mac_v4` 12 (12 of them D2 at once),
`telecom_switch` 6 (6), `eth_mac_v2` 5 (0), `fddi_hub_proc` 4 (4), `serial_hub` 4 (4),
`tr_hub_proc` 4 (4), `rpg_dispatcher` 3 (2), `ip_traf_gen` 2 (2), `ip_vpn_config` 2 (2),
`tdma_mac` 2 (0), `wlan_dispatch` 2 (0), and 47 further models at one device each: **91 devices,
36 of them transceiver-free, 75 D2 at once.** `fddi_mac_v4` reads 12 here against 8 above because
four FDDI devices that also wanted `tr_mac_op_v2`'s neighbours came onto the list when it landed.
Every model on the re-measured list but `igrp` is `.pr.m`-only.

**87 of the 401 devices are exactly one model short** (95 before `tr_mac_op_v2` landed and took
fourteen of them off the list). Before the transceiver mapping only **36** of them had no
transceivers and so could reach D2 the moment their model landed; **under the mapping that is 72 of
the 87**, because a device whose only transceivers are single-channel `ptp` no longer counts against
it. The 36 is unchanged by `tr_mac_op_v2`, since none of the fourteen was transceiver-free, which is
why that one number did not move with the other two. That is the clearest single measure of what the
mapping bought: it did not only move D2 from 8 to 30, it moved what the *next* model is worth, and
`tr_mac_op_v2` is the model that collected on it.
(The per-model column is `n/m`: 14/14 for `tr_mac_op_v2`, 8/8 `fddi_mac_v4`, 6/6 `telecom_switch`,
4/4 for each of the three hub models, 2/2 `ip_vpn_config`, 1/2 `oms_resource_manager`, and **0/5
`eth_mac_v2`, 0/2 `wlan_dispatch`** - those last two are the devices whose transceivers the mapping
still refuses, so their model landing would move D1 and not D2. The test prints this breakdown and
pins the three totals. The five `eth_mac_v2` devices are D2 since branch `sim/bus-devices` mapped
a bus transceiver, above; the ranking is that of the day it was taken.)
The 36 transceiver-free ones are still the cheapest - single-processor configuration,
attribute-definer and visualisation nodes (`ip_attribute_definer`, `qos_attribute_definer`,
`oms_failrec`, the eight `ovis_anim_*`) with one small model each and no media at all. Note what the two
rankings do to each other: the seven models at the top of the one-short list unblock 45 devices
between them and appear nowhere near the top of the blocking list, while `dhcp_mgr` blocks 187
devices and completes **none** of them. Choosing by the blocking list alone is how a port gets
picked that moves no figure at all.

### What porting the next model would actually buy (2026-12-21)

The one-short ranking above says the 36 transceiver-free devices that are exactly one model short
are the cheapest work on this seam. **Measured against the reference, they are not work at all,
because there is nothing to port.** Of the 165 models the library names, only **38 ship as `.pr.c`
source**; 125 ship only as a `.pr.m` binary model and 2 as neither. Of the **137** models the
library needs and this product lacks, **19** have a `.pr.c` and **18 of those 19 compile clean**
under our reconstructed `<opnet.h>`. Measured on this machine at `99b87c4d` with
`port_gap.py --mode syntax --cflags=-DOPD_PARALLEL`, which is the define the build has carried
since #215: **469 of 555** sources clear, `.ex.c` 311 of 383 and **`.pr.c` 158 of 172**. (The
`.pr.c` figure is the one this section rests on and it is the one that matters; a run quoted
elsewhere the same day gave 473 of 555 with the same 158 of 172, so the two agree exactly on the
process models and differ only in support files, which this ranking does not use.) And **not one of
the 36** one-short devices' models is among the 19 - every one of
`ip_vpn_config`, `ip_attribute_definer`, `qos_attribute_definer`, `oms_failrec`, the eight
`ovis_anim_*` and the rest is `.pr.m`-only. They are cheap to *write* from the node structure and
impossible to *port*, which are different pieces of work and should not be budgeted as one.

So the reachable set is those 18, and what each buys on its own is startling:

| reachable model (`.pr.c`, compiles) | devices it blocks | devices it COMPLETES on its own |
|---|---|---|
| `tr_mac_op_v2` | 54 | **14**, and all 14 become buildable |
| `oms_resource_manager` | 158 | **2**, of which 1 becomes buildable |
| `dhcp_mgr` | 187 | **0** |
| `igrp` | 148 | 0 |
| `ip_system_management` | 145 | 0 |
| `legacy_protocols` | 134 | 0 |
| `rrp_mgr` | 105 | 0 |
| the six `ams_atm_*` | 70 each | 0 |
| `server_mgr` | 69 | 0 |
| `ams_ipif_v4` | 41 | 0 |
| `frms_frad_mgr_v2` | 35 | 0 |
| `frms_fr_ipif_v3` | 29 | 0 |
| `router_security` | 18 | 0 |

**`dhcp_mgr` tops the blocking ranking and completes nothing**, and sixteen of the eighteen are the
same. That contrast is the whole reason the two rankings are kept apart in this section: a model
chosen by how many devices it blocks is a model that, on its own, moves no figure at all, because
the devices it blocks are blocked by a dozen others as well.

**What landed on 2026-12-22, against that table.** `oms_resource_manager` completed **3** devices
and made 2 buildable, not 2 and 1: `tr_pkt_analyzer_adv` had become one short of it when
`tr_mac_op_v2` landed, after the table was written. `ip_system_management`, `legacy_protocols` and
`router_security` completed none, as predicted, and brought seven devices to one short. And the
table's premise about `oms_resource_manager` was wrong in a way worth keeping: `sim/AGENTS.md` and
`refport`'s build file refused it because "`oms_simple_cpu` does not compile". It compiles under
both compilers with no diagnostic. What it lacked was a link closure of five files, and that is
what `sim/tools/opnet/port_rank.py` now measures instead of anyone reading it (finding K52).

**The recommendation, now history.** `tr_mac_op_v2` was the one model that was reachable *and*
completing, and it landed on 2026-12-21: it took D1 from 33 to 47 and **D2 from 30 to 44**, the
fourteen Token Ring bridges, switches and layer-4 switches, every one of them `ptp` with one
channel, so every one buildable and exercised. The prediction and the measurement agree exactly.
Nothing else available came close; `oms_resource_manager` was next and is the paragraph above.

**And what the whole reachable set buys.** If the remaining 17 land, D1 goes 47 -> **125** and 122 of those
125 are buildable under the mapping above. That is the prize, and it is a *set* rather than a
sequence: the sixteen that individually complete nothing are exactly what makes the other
ninety-odd devices complete. Porting them one at a time and judging each by the census it moves
would stop after the first.

### What the bridge does, and what it refuses

`netlab::model::instantiate_device` (`netlab/model/device_instance.hpp`, target `netlab_devices` -
the only target in the tree that links the model format and `netlab_process` together) turns one
library device into one node of a `process::Network`: every processor and queue with its process
model, every transmitter and receiver with the pipeline model its recorded medium names, every
packet stream with its source and destination indices, and every statistic wire with its source
statistic resolved to a statistic that actually exists. It reports **every** module whose model the
registry does not hold and **every** transceiver it cannot realise, by device, by module and by
name, **before it creates anything**, and it creates nothing at all when any is missing. There is no partially built node, no inert stand-in and no silent zero - `AGENTS.md` §7
applied to this layer.

`netmodel::instantiate`, the other instantiation path, was already failing by name but reported
**one** module per attempt, so a fifty-module reference device told you about its gap fifty runs at
a time. It now collects every missing model for a node and fails once with all of them, before the
node is created. Its `allow_missing_processes` option still substitutes an inert behaviour, which
is the right thing for a model that must load without running - but every substitution is now
recorded in `Instance::inert` with the node, the module and the registry key, so a caller cannot
report that a model ran when half of it was inert.

### The two registries, which is the finding underneath all of this

There are **two** process-model mechanisms in this tree and they are not connected:

* `netlab::process::ProcessModelRegistry` - an `FsmDef` driven by `FsmEngine` through the `op_*` KP
  layer, living in a `process::Network`. This is where all 90 models are, ours and the ported
  reference ones alike, and it is what the census above is counted against.
* `netmodel::ProcessRegistry` - a `netmodel::ProcessBehaviour` factory, used by
  `netmodel::instantiate`, which is what `netlab run` drives a `.nlm` scenario through. The CLI's
  global registry publishes **three** factories in the whole product (`builtin.source`,
  `builtin.forwarder`, `builtin.sink`, in `cli/src/builtins.cpp` - the only three `.factory =`
  assignments in the tree), and the validation runner builds a private one with three more
  (`src_proc`, `sink_proc`, `fwd_proc`, `validate/src/runner.cpp`). **Not one** of those six is a
  reference process-model name, so the number of the library's 165 that `netmodel::instantiate` can
  supply is **zero**.

A `process::FsmDef` is not a `ProcessBehaviour`, and the adapter between them does not exist:
`sim/docs/cli.md` section "Where an FSM process model plugs in" names the seam
(`ProcessModelInfo::factory`) and `sim/modules/framerelay/src/registration.cpp` says the same at the
top of the file. So "the product's registry answers 5" and "the product's registry answers 91" are
both true, of different registries, and that is the deeper version of the same drift this section
exists to stop. `instantiate_device` deliberately goes to `process::Network` rather than through
netmodel, because that is the registry the models are actually in.

### A clash this measurement found

`refport::register_ref_models` reports the first refusal and stops, and
`ethernet::register_models` calls `register_std_models`, which publishes `sink` - so with refport
registered after ethernet, the ported `ip_encap_v4` **is never reached and never registered**, and
every one of the 213 devices that name it stays blocked while the registry looks like it has it.
The census test caught that on its first run and now registers refport first and asserts
`ip_encap_v4` is present. Separately, `apps` and `udp` both publish a `tpal_v3`: `udp::register_udp`
reports the clash and stops, `apps::register_models` discards its own addition quietly, so udp must
go first or `tpal_intf_udp_v3` is lost. Both are ordering hazards of a registry that refuses
duplicates rather than replacing them, and both are invisible without a test that asserts a name is
there.

## 2b. The values a node model sets on its modules (2026-12-28, branch `sim/device-module-attrs`)

A node model does not only wire modules: it sets their attributes. `eth_shared_lan_adv` makes its
`llm_mac` a shared LAN, every switch port's MAC is given "Default (Switch)", a router's `ip` gets
its interface table. Until this branch the library carried none of it -- a processor module held
its name and process model and nothing else -- and the one choice anything needed, `MAC
Parameters` of the four MAC models, was read separately out of the `.nd.m` strings into
`module_attr_presets.tsv` (finding K117).

**Where a value is set.** In one of two places, and the extractor (`ndstruct.py`, outside the
repository, section 1) reads both:

- the node's interface: an assignment (`OBJ_ND_ATTR_ASSGN`) to one of the node's promoted
  attributes, which the promotion's `merged names` map to `<module>.<attribute>`;
- the module object itself: an attribute whose promotion the node model disables, given a value.

A value is a symbol of the attribute's map, a plain value, or for a compound a count of rows,
each row setting some of its row attributes. `sim/tools/opnet/nodelib_attrs.py` types each one
against the declaration in the module's process model (`.pr.m`, read by `prm_attrs.py`), or in a
child process model's for `<child>.<attribute>` (carried under the qualified name; finding K116 is
that our kernel has no lookup for it). A compound becomes a list of compound rows, every row filled
out with its row attributes' defaults as the reference fills them; each field is in declaration
order.

**Restatements are left out, and only when proven.** A value whose effective value -- rows filled
out -- equals the attribute's effective default is recorded as `restates` and not written. That is
proof (i) of the approved plan. Proof (ii), instantiating every device with and without them and
comparing the attribute stores, belongs to the branch that applies the values (C), since nothing
reads them before then.

**Nothing reads them yet.** `instantiate_device` reads a transceiver's `data rate`, names ending
in ` preset`, and the `ethernet_mac_v2` preset expansion; none of the new values is any of those.
So this branch moves no run. Measured on `1078f261` (this branch merged with main `b508a437`), GCC
15.2.0 Debug ASan/UBSan, same tree, against `b508a437`: **0 of 141 statistics moved**;
eth-coax-collisions' report 0 of 856 leaves differ; atm-uni-svc-call's, which builds library
devices, 0 of 820. `netlab_device_coverage_tests` passes with no pin moved, and `netlab_census
--write` leaves the census as it was. (The documents carried no different value after `1078f261`:
the re-import that followed moved 204 restatements back from refused, which changes
module_attrs.tsv and index.tsv only.)

**What the registry does not move.** These counts come from the documents and the reference's
`.pr.m` files alone, so a model joining the registry moves none of them: the bulk import (#370) took
D2 from 219 to 234 and left every one as it was. What it changes is how many of the values sit in a
device that runs. Of the bulk's 15 newly model-complete devices, 13 carry 71 values between them
(`wlan2_router_adv` 10, `eth4_slip4_discovery_server_adv` 9, the four `mipv6_*` and `wlan_server_adv`
and `wlan_wkstn_adv` 6 each, ...), with 870 restatements, 126 refused and 218 out of scope;
`sna_mainframe` and `wimax_attr_definer_adv` carry none.

**What became of every assignment** is `sim/modules/model/library/devices/module_attrs.tsv`, one
row per assignment (device, module, attribute, source, symbol, status, reason), and four columns of
`index.tsv` count them per device. Over the 401 imported node models:

| status | count | meaning |
|---|---:|---|
| carried | 3,183 | in the documents: 3,144 from the interface, 39 from module objects; 69 under a `<child>.<attribute>` name |
| restates | 15,879 | equal to the declared default, proven against the `.pr.m`; not written |
| refused | 4,071 | not typed; the reason is in the file |
| out of scope | 5,230 | not a process module's attribute, or no value |

(Counts of the re-import of 2026-12-30, branch `sim/device-stale-fields`, below. The import of
2026-12-28 had 2,479 carried, 15,786 restates and 4,868 refused; the 797 values it refused for a
row field the row does not declare are now 704 carried and 93 restates.)

Refused, by reason:

| reason | count |
|---|---:|
| the module's process model does not decode: `ip_system_management` 1,698, `mpls_mgr` 358, `umts_gmm` 17, `umts_rach` 3 (prm_attrs.py's four) | 2,076 |
| of a public type defined outside the `.pr.m`: `packet_analyzer` 1,452 (`pkt_capture_mode`), `3DNV_Transparency` 11, two `survan_cfg_*` | 1,465 |
| a compound given `EMAC_NULL_OBJ_ID`: zero rows or the default, not settled | 135 |
| the process model declares no such attribute: all 125 are `fc_attr_index` | 125 |
| a symbol the attribute's map does not hold (`TEMP` in `RIPng Parameters`, a CPU name in `Advanced Server Configuration`) | 117 |
| a row field of a public type, whose default is not in the `.pr.m` | 26 |
| a row field the `.pr.m` declares with no default, which the format cannot carry: all 126 are `Export Policies` of `mpls_ldp_mgr`'s `LDP Parameters` | 126 |
| the process model has no `.pr.m` (`Starburst_edge`) | 1 |

Out of scope, by reason:

| reason | count |
|---|---:|
| the promotion maps to no module attribute: the node's own (`altitude`, `user id`, `TIM source`...) | 4,182 |
| the node model states no value | 842 |
| a radio receiver's or transmitter's attribute | 134 |
| names no module of the node: the node's own | 32 |
| stored on a module for an attribute it promotes, and the interface assigns it nothing: the scenario's | 29 |
| a field of one row of a transceiver's compound (`tx.channel [0].min frequency`) | 11 |

**A row field the row no longer declares is dropped, not the value (2026-12-30, branch
`sim/device-stale-fields`).** 797 values in 173 node models set, in some row, a field the `.pr.m`'s
row does not declare: the node model was saved under an older layout of the row. Until this branch
each was refused whole, and with it everything else it set -- `atm4_crossconn_adv`'s `ATM
Parameters`, with the four `Per-Port Configuration` rows of finding K125, for one
`Background Traffic Characteristics`; the GGSNs' `ip router parameters`, with their loopback, for
`Multicast Mode`. Now `nodelib_attrs.py` leaves the field out, types the rest, and
`module_attrs.tsv` names every field it left out in the value's detail, as `dropped <attribute>/
[row]/.../<field>: the row declares no such attribute`. The 797 became 704 carried and 93 restates.

Why leaving it out is what the reference does, by reading and not by a run: a model asks for an
attribute by a name its `.pr.m` declares (`op_ima_obj_attr_get`), and no `.pr.m` declares these,
so no model can read one. What the reference's loader does with the value -- warns, or not -- was
not measured. The value is lost there as here; it matters only if the field moved, and the record
says so. 5,279 fields were dropped:

| what the row declares now | fields |
|---|---:|
| no field of that name anywhere in the row (`EIGRP Parameters` interface rows' `hello period` 1,230 and `hold time` 1,224, `ip router parameters` interface rows' `QoS Information` 1,024, `RSVP Protocol Parameters`' `Maximum Bandwidth Per LSP` 294, `ip slot information`'s `Buffer Capacity` 221, ...) | 4,300 |
| a field of that name nested deeper, whose default the value equals (`RIP Parameters`' `Timers` 105, which `rip_v3.pr.m` now nests under `Process Parameters`; IGRP's `Timers` and `Metric Computation Coefficients`, OSPF's `Virtual Links`, `Area Summarization` and `Redistribution`, ...) | 694 |
| a field of that name nested deeper, where the value does not type: `Redistribution` "Off", which the new field's map does not hold (RIP 96, EIGRP 96, IS-IS 90, IGRP 3) | 285 |
| a field of that name nested deeper, whose default the value differs from | 0 |

So no dropped value is known to differ from what the field that replaced it holds: where the
field moved, the value is that field's default (694), or the old symbol "Off" (285), which the new
field's map no longer names -- whether the reference reads "Off" as its default there is not
settled, and those 285 are named in the file: each record says `where this value does not type
(attribute 'Redistribution' names symbol 'Off', ...)`, and they are counted on their own, for the
branch that applies the routing families (C3). `test_device_library.cpp` pins 5,279 dropped, 0
differing, 694 equal, and 285 not typing, all of them `Redistribution` "Off". The documents of the affected devices grow with the carried values, filled out
per row: the library is 49.4 MB, against 32.7 MB, and gzip-compressed 1.90 MB against 1.30 MB;
`inet.json` alone is 16.2 MB, against 8.0 MB.

It moves no run, since nothing applies the values yet (C does). Measured on `422f1b92`, GCC 15.2.0
Debug ASan/UBSan, same tree, against main `ad814948`: **0 of 141 statistics moved**;
eth-coax-collisions' report 0 of 856 leaves differ, atm-uni-svc-call's 0 of 820 and
atm-cbr-ubr-priority's 0 of 1,120 -- the two cases that build `atm4_crossconn_adv`, whose document
now carries its `ATM Parameters` with the node model's four port rows. `netlab_device_coverage_tests`
passes with no pin moved, and `netlab_census --write` leaves the census as it was. (wlan-pcf-vs-dcf,
the third case that builds a library device, was not rerun: its `wlan_station_adv` document is the
same before and after, and no code changed.)

**The preset cross-check, and the 1,229 against 1,230** (before the table was removed, 2026-12-31). `module_attr_presets.tsv` had 1,742
rows: 513 "Default (Host)" and 1,229 "Default (Switch)". The documents reproduce every one of
them: each Host row is a `restates` (it is the model's own default), each Switch row is
`carried`, and every carried value of one MAC model is the same value
(`test_device_library.cpp`, "the documents' typed MAC Parameters reproduce
module_attr_presets.tsv", which became "every carried MAC Parameters of the four MAC models is that
model's Default (Switch) row" when the table went). The documents carry 1,230 for those four models, and the one more is
the 1,230 the classifier counted (ethernet_mac_v2 719, tr_mac_op_v2 259, fddi_mac_v4 222,
eth_mac_v2 30): the token-ring MAC of `tr_pkt_analyzer_adv`, whose node model spells "Default
(Switch)" out field by field. `nd_mac_parameter_presets.py` reads spelled-out values for
ethernet_mac_v2 only and refuses it, so the table says tr_mac_op_v2 258. The typed path does not
need the symbol's name: it compares the rows. Its fourth refusal, `fddi_cache_server_adv`'s FDDI
MAC, spells out the default and is a `restates` here. The other two the script refuses are the two
ethernet_mac_v2 values it already maps.

So when C applies the values, `tr_pkt_analyzer_adv`'s MAC becomes promiscuous, which the preset
table never made it: a run change C has to show. It does, and it is the one value that changes
("The values are applied", below).

**The values are applied, model family by model family (2026-12-31, branch `sim/device-attrs-apply-mac`).**
`model::instantiate_device` now writes what the document carries for a processor or queue module,
after the model's declared defaults (`Network::add_module`) and the transceiver's data rate, and
before anything its caller sets, which still wins, as a scenario's value does over its node
model's. A plain value is written when its kind agrees with the model's declaration
(`model::kinds_agree`); a compound becomes the compound object the model reads
(`model::write_compound`, moved from the network instantiator into
`sim/modules/model/include/netlab/model/attr_write.hpp` so the two share it), which the model's
attribute declarer then leaves alone at the start of the run; a model of ours that keeps the
compound's one row as flat `<name>.<field>` attributes -- `ethernet_mac_v2`'s `MAC
Parameters.Promiscuous Mode` -- gets the row that way, every field declared and of its kind, or
none. Each value is reported on the `DeviceInstance` (`attrs`): applied, adapted, or not applied
with the reason. No device is refused for a value it cannot take, so the census does not move.

This first step applies the four MAC models' values (`eth_mac_v2`, `ethernet_mac_v2`,
`fddi_mac_v4`, `tr_mac_op_v2`), 1,230 of them, and with them the preset table of finding K117 goes:
`module_attr_presets.tsv`, `apply_module_attr_presets`, `nd_mac_parameter_presets.py` and its
ctest, the `ethernet_mac_v2` expansion and refport's three `MAC Parameters preset` reads. Every
other model's values are reported as not applied yet and the module keeps its defaults, as before;
the reference's models come next and ours after their defaults are aligned (the scan above).

What it moves, measured on `cb39e254` (this branch merged with main `f4d49fa9`) against
`9c743063` (main `f4d49fa9` with the store tool alone), GCC 15.2 Release, both sides built in one
tree. `netlab_device_store` (`sim/modules/model/tests/device_store_tool.cpp`) builds every library
device -- 242 built, 159 refused, on both sides -- calls the declarers as a run does, and writes
every attribute in the store by path from the node: 239,996 lines before, 238,541 after. With the
child indices taken out of the paths, 1,456 lines differ and only two things: the 1,455 `MAC
Parameters preset` strings are gone, and `tr_pkt_analyzer_adv`'s token-ring MAC has `Promiscuous
Mode` 1 where it had 0 -- the one value the table never gave it (above). The indices move because
the `MAC Parameters` compound is now created when the device is built, before the declarer creates
the module's other compounds (`pkt_capture_mode`), where it used to be created after them; the
models look their compounds up by name. Every `ethernet16_switch_adv` port MAC has `Promiscuous
Mode` 1 before and after, so a switch built from its document still forwards unicast. The
validation runs: **0 of 141 statistics moved**; every leaf equal in eth-coax-collisions (856),
atm-uni-svc-call (820) and atm-cbr-ubr-priority (1,120).

**The extractor was wrong once on the way.** Its older field reader stopped a quoted value at the
first comma, so a promotion named "Delay, Jitter and Loss" had no name: 136 promotions across the
402 models, each read as no promotion, and their assignments as the node's own. Fixed 2026-12-28 by
reading every field with the entry pattern the assignments already used. The same reader had
dropped every transceiver channel's `packet formats` that names more than one format (it is one
comma-separated string): 12,836 channels in 208 models -- the UMTS and WiMAX radios, the token-ring,
FDDI and frame-relay point-to-point transceivers, the DOCSIS bus -- read as stating none. The
documents now carry them. What reads `packet formats` of a library device is
`model::transceiver_model`, which asks a bus whether it carries `ethernet`; none of the 12,836 names
it (the DOCSIS bus carries seven `docsis_*` formats), so no device's coverage moves.

**Size.** The documents write a process module's attribute value on one line; indented, the
nested rows made the library 80 MB, on one line it is about 30 MB, against 12.8 MB before (49.4 MB
since the stale row fields are dropped rather than the values, above). Most of
it is routing parameters filled out per interface (in `inet.json`, `RSVP Protocol Parameters`,
`ip router parameters` and `IS-IS Parameters` hold 4.1 of its 5.9 MB of values). Each row is
written filled out so that applying a value needs no declaration; writing only the fields a row
sets would shrink it much further and is a choice for C.

**Our own models' defaults against the `.pr.m`s (2026-12-30, branch `sim/native-defaults-scan`).**
A value is not carried when it equals the `.pr.m`'s default, so a library device runs on our
model's own default wherever its node model states nothing: our default has to be the
reference's. `netlab_native_defaults` (`sim/modules/registry/tests/native_defaults_tool.cpp`)
prints every attribute default of each model the full registry holds that the reference's port
alone does not register, 548 attributes of 42 models, and
`sim/tools/opnet/census/native_defaults.py` compares each with the `.pr.m` of the model's name,
where it mirrors one: the same name; `<compound>.<field>`, a field of the first row, at any depth;
or, marked "by field name", the name of exactly one field of the `.pr.m`'s compounds. The table it
writes, `sim/tools/opnet/census/native_defaults/table.tsv`, is generated, and
`netlab_native_defaults_current` fails when it is stale. Measured on `0eea435b`:

| verdict | attributes |
|---|---:|
| agrees (the same value, the same distribution spelled otherwise, or the name of the symbol whose value it is) | 107; 108 since K220 closed, 109 since K221 closed |
| DIFFERS or KIND (ours a string and the `.pr.m`'s a number, or the reverse) | 33; 32 since K220 closed, 31 since K221 closed |
| not mirrored: no `.pr.m` of that name (our `atm_uni`, `fr_switch`, `of_datapath_v13`, the `ns3_*` and transceiver models), one that does not decode (`mpls_mgr`), or no attribute this rule matches | 408 |

Of the 33, seven are fields of a row template, a compound whose default has no rows, which a node
that leaves the compound alone never reads (IS-IS's `Administrative Weight (Prefix)` and
`Address Summarization`, OSPF's `External Route Information` and `Virtual Links`). The other 26
are filed by model: `ip_dispatch`'s `gateway` (K220, verified by running a library router; closed 2026-12-30,
branch `sim/ip-gateway-default`, which declares the `.pr.m`'s 1),
`wlan_mac_interface` (K221, closed 2027-01-02, branch `sim/wlan-random-dest`, which declares
the `.pr.m`'s -2, "Random"), `mpls_config` (K222), `mpls_ldp_mgr` (K223), `ospf_v2` (K224), `bgp`
(K225, sixteen rows, none read by either side) and `isis` with `eigrp` (K226). Each is aligned in
a PR of its own, measured; `ip_dispatch` first.

## 3. What the ethernet devices confirmed, rather than revealed

The ethernet family's node structure was already studied by hand and written into
`spec-ethernet-arp.md`. The extraction is first of all a check on that document, and it holds on
every point but one:

| recorded in the spec (section 2) | what the extraction found |
|---|---|
| the hub: receiver `n` channel 0 into hub stream `n`, hub stream `n` out to transmitter `n` | exactly that, for all four ports of `ethernet4_hub_adv`, plus the receiver's `busy` into instat `n` |
| the switch: MAC source stream 1 to dispatch destination stream `n`, dispatch source stream `n` back to MAC destination stream 1 | exactly that, for all four ports of `ethernet4_switch_adv` and `ethernet4_bridge_adv` |
| the switch, same line: "stream 0 of each MAC is towards its transceivers" | **WRONG** -- it is stream 2, and this change fixes both the line and the builder (below) |
| the workstation's `hub_rx_0_0` / `hub_tx_0_0` port naming | exactly those names in `ethernet_wkstn_adv` and `ethernet_server_adv` |
| the coax MAC: stream 0 the bus transceivers, stream 1 the higher layer (section 16) | exactly that in `ethcoax_station_adv`, with its three instat indices too |

`EthBuilder::add_hub` matched `ethernet4_hub_adv` in every stream index and statistic wire
already, and so did the statistic wires of `add_station` and `add_switch`: the transmitter's
`busy` into the MAC's instat 0 and the receiver's into instat 1, which is what
`kTransmittingInstat` and `kReceivingInstat` have always been.

### The one thing the spec had wrong, and this change fixes

The spec's stream convention for the switch (section 2) said "stream 0 of each MAC is towards its
transceivers", marked `[nd:switch]`, and the builder followed it. The model says otherwise. Its
four receiver-to-MAC streams each carry source index 0 and destination index **2**, and its four
MAC-to-transmitter streams carry source index **2** and destination index 0:

| stream | source index | destination index |
|---|---|---|
| receiver channel 0 into MAC `n` | 0 | **2** |
| MAC `n` out to transmitter channel 0 | **2** | 0 |
| MAC `n` to the dispatch | 1 | `n` |
| dispatch to MAC `n` | `n` | 1 |

So the transceivers are on MAC stream **2**; stream 1 is the dispatch, and on a station stream 0
is the higher layer. `ethernet4_bridge_adv` is wired identically. `add_station` and `add_switch` now
use `kMacHigherLayerStream = 0` and `kMacTransceiverStream = 2`, and the spec line is corrected.

Nothing behavioural rested on it, which is why the error outlived every suite: both the MAC and
the bridge find a transceiver stream by asking whether the module at its far end is one
(`out_stream_to_transceiver` in `topology.cpp`), never by index. The coax MAC (`eth_mac_v2`) is
the exception -- its streams are fixed at 0 for the bus and 1 for the higher layer and ARE read by
number -- so `add_coax_station` keeps its own numbering, and a test case pins that it does.

### The coax station confirms the spec, and our own constants

`ethcoax_station_adv` agrees with `spec-ethernet-arp.md` section 16 in every respect that can be
compared. Its MAC leaves stream **0** for the bus transmitter and stream **1** for
`eth_mac_intf`, and the bus receiver arrives on stream 0 -- the opposite of the point-to-point
station, and the reason `add_coax_station` must not be renumbered with it. Its three input
statistic wires arrive on instat **0** (the deference variable), **1** (the receiver's collision
status) and **2** (the transmitter's `busy`), which is exactly what `kBusDeferenceInstat`,
`kBusCollisionInstat` and `kBusTransmittingInstat` have always been.

One structural difference is a recorded design choice rather than a finding. In the reference the
carrier and collision state comes from the station's own bus receiver, driven by the link's
pipeline stages; we compute it in one medium process per segment (`ethernet.md` section 3), so two
of a coax station's input wires leave a module of the medium's node. A per-node comparison cannot
see them, and the test says so rather than quietly leaving them out.

### Settled: the four-channel devices' channels 1 to 3 are wired and never fed (2026-12-24)

*Was an open question.* `ethernet_station_adv`'s single transmitter and receiver each declare
**four channels**, and so do the transceivers of three more devices of the library
(`ethernet_rpg_station_adv`, `ethernet_pkt_analyzer_adv`, and the sixteen of
`ethernet8_switched_pkt_analyzer_adv`); every other point-to-point transceiver of the library
declares one. What feeds channels 1 to 3, read off the device documents (the streams' indices at
the transceiver are the channel) and the reference's MAC:

| device | into tx channels 1-3 | out of rx channels 1-3 |
|---|---|---|
| `ethernet_station_adv` | `mac` streams 3, 4, 5 | `mac` streams 3, 4, 5 |
| `ethernet_pkt_analyzer_adv` | `mac` streams 2, 3, 4 | `mac` streams 2, 3, 4 |
| `ethernet8_switched_pkt_analyzer_adv` | `mac_<p>` streams 3, 4, 5, on each of the eight ports | `mac_<p>` streams 3, 4, 5 |
| `ethernet_rpg_station_adv` | nothing: only channel 0 has a stream (`mac` stream 2) | nothing |

Every one of those streams is the MAC's, and every one of those MACs is `ethernet_mac_v2`. The
reference's `ethernet_mac_v2` takes as its lower-layer output the stream whose index at the far
end is 0 -- "the stream index that maps to channel 0 ... a channel the receiver is capable of
listening on" -- and as its lower-layer input the stream from channel 0
(`ethernet/ethernet_mac_v2.pr.c:824-834` and `:849-858`), and it sends frames on that stream and no
other (`:1669`, `:2494`, `:2499`). So **nothing ever feeds a transmitter's channels 1 to 3**, and a
receiver's channels 1 to 3 receive only what a far transmitter's channels 1 to 3 send, which is
nothing either: every point-to-point transceiver that can be at the other end is one of these four
devices' (fed on channel 0 only) or declares one channel. The extra channels are wiring the node
models carry, not a path a frame takes. (An arrival on one of them would be handled as a frame from
the physical layer: the MAC treats every stream that is not its higher layer's that way, `:1698-1710`.)

What this product does, since branch `sim/ptp-multichannel`: our point-to-point transceivers carry
the channels a document declares (`sim/modules/ethernet/src/transceiver.cpp`), a link joins channel
i to channel i for the channels both ends have (`process::Network::add_link`), and our
`ethernet_mac_v2` picks its lower-layer streams by the same channel-0 rule
(`sim/modules/ethernet/src/topology.cpp`, `*_channel0`). `sim/modules/model/tests/test_ptp_multichannel_devices.cpp`
runs all four devices linked to stations and asserts what the reading above says: every frame on
channel 0, and channels 1 to 3 of every transceiver registered and never busy.

### Transceiver naming is not consistent in the reference

`ethernet4_hub_adv` and `ethernet_station_adv` name their ports `hub_tx0` / `hub_rx0`;
`ethernet4_switch_adv` names them `hub_tx_0` / `hub_rx_0`; `ethernet_wkstn_adv` and
`ethernet_server_adv` name them `hub_tx_0_0` / `hub_rx_0_0`; `ethernet4_switch_with_layer3_adv`
names them `eth_tx_0` / `eth_rx_0`. Our builder's single `{prefix}_{tx|rx}_{index}` form matches
the switch's. No behaviour depends on the name -- the MAC finds its neighbours at run time, by
stream index, not by name (`spec-ethernet-arp.md` section 5.4) -- so this is noted, not fixed.

## 4. The process models these devices need, and the twenty-five we do not have

**Scope, and which figures here are superseded.** This section is the reading of the **thirty-one
devices of the first extraction batch**, not of the 401, and its "we have 19 of them" is a count
from before section 2a measured the registry by building it (the registry holds 91 names, not 19).
The per-model "how many devices need each" column below is a count over those thirty-one devices
only. For the whole library use section 2a: it has the measured census, both rankings and a test
behind every figure. What is still worth reading here is the *reading* - what each missing model is,
as far as the node structure shows - which section 2a does not duplicate.

The thirty-one devices name **44** process models between them. We have 19 of them. The
twenty-five we lack, with how many of them need each:

| process model | devices | what it is, as far as the node structure shows |
|---|---|---|
| `dhcp_mgr` | 11 | the DHCP module, present in every host and both gateways |
| `oms_resource_manager` | 6 | the resource manager on the gateways and the LAN probe |
| `server_mgr` | 6 | the `CPU` module of every host (`ethernet_wkstn_adv` and the three servers) |
| `igrp` | 5 | IGRP, alongside `rip` and `eigrp` on the gateways |
| `ip_system_management` | 5 | the `sysmgt` module of the gateways and layer-3 switches |
| `legacy_protocols` | 4 | the `legacy` module of the same devices |
| `rrp_mgr` | 3 | the `rrp` module of the same devices |
| `ams_atm_layer_v3`, `ams_atm_sw_v3`, `ams_atm_trans_v3`, `ams_aal_disp_v3`, `ams_atm_call_control`, `ams_atm_signaling` | 3 each | the ATM stack of the gateway, the cross-connect and the ATM cloud; the first three have been registered since 2026-12-23 (section 2a) |
| `ams_atm_rte` | 2 | ATM routing, on the cross-connect and the cloud |
| `ams_ipif_v4` | 1 | the ATM gateway's IP interface |
| `frms_frad_mgr_v2`, `frms_traf_gen` | 1 each | the Frame Relay station's FRAD and generator |
| `frms_cloud_switch`, `frms_trans_v2`, `frms_mgmt_v2` | 1 each | the Frame Relay cloud |
| `fddi_mac_v4` | 1 | the FDDI switch's per-port MAC |
| `tr_mac_op_v2` | 1 | the Token Ring switch's per-port MAC |
| `fddi_hub_proc` | 1 | the FDDI hub |
| `tr_hub_proc` | 1 | the Token Ring hub |
| `ip_vpn_config` | 1 | the VPN configuration node |

The `ams_*` and `frms_*` entries are not gaps in the same sense. The reference's ATM directory
holds twenty `ams_*` process models and its Frame Relay directory five `frms_*`, and we implement
both layers under our own names: `atm_switch` and `atm_uni`, `fr_access` and `fr_switch`. For ATM
that is recorded -- `atm.md` section 15a states that our two models are this port's own split of
the reference's ATM layer, with no `.pr.m` counterpart by name. For Frame Relay it is NOT
recorded, and section 4a below is what the reading found there.

Thirteen are genuine absences: the eight manager and routing models at the top of the table, plus
the four media models (`fddi_mac_v4`, `tr_mac_op_v2`, `fddi_hub_proc`, `tr_hub_proc`) and
`ip_vpn_config`. `dhcp_mgr` and `server_mgr` block the most devices.

## 4a. A second disagreement, found and FIXED on 2026-12-20: the FRAD's stream layout

**Fixed, and not the way this section proposed.** `access.cpp` used to read `op_intrpt_strm()` and
treat 0 as the higher layer and `strm - 1` as the port index, which is what `framerelay.md`
recorded. The reference does neither: it reads the index only to fetch the packet and then
dispatches on `op_pk_format`, and where it needs an index it discovers one from the stream object's
own attributes. That is finding F1 in `reference-findings.md`, and the fix is the reference's
behaviour -- dispatch on format, discover the port from the topology -- not the renumbering this
section proposed, which would have moved the breakage to the devices our own builder wires. The
rest of this section records what the reading found and is left as it was written.

`fr4_station_adv` is wired the other way round. Its FRAD module reaches port *p* on stream *p*
(0 to 3) and its application on stream **4**, the port count:

| stream of the FRAD | goes to |
|---|---|
| 0 .. N-1 | port transmitter *p* channel 0 |
| N | the application module |

and inbound, port receiver *p* channel 0 arrives on FRAD stream *p*.

This was worse than the ethernet case rather than better. There the index was decorative, because
the MAC discovers its transceiver stream by what is at the far end; `fr_access` read the number, so
the numbering was load-bearing. It is not load-bearing any more: `fr_access` discovers what is at
the far end of each of its streams in the same way, so both wirings work and neither the builder
nor this device's numbering had to change. `framerelay.md` section 2 now records that.

Note also that `framerelay.md` does not record what `atm.md` section 15a does for ATM: our
`fr_access` and `fr_switch` are not the reference's models by name either -- it has
`frms_frad_mgr_v2`, `frms_cloud_switch`, `frms_traf_gen`, `frms_trans_v2` and `frms_mgmt_v2`.

## 5. What this does not yet do

- 401 of 404 node models are in the library and three are not: `pstn_switch_adv` and
  `pstn_traffic_region`, which crash `Ema_Model_Code_Gen` and are therefore out of this method's
  reach, and `fddi2_gtwy_adv`, which `skipped.tsv` names.
- 368 of the 401 are not model-complete: at least one process model their modules name is not in
  this product. Of the 33 that are, **30 instantiate and run** and 3 are refused by name - two for
  four-channel transceivers and one for a transmitter statistic our models do not register. Section
  2a has the definitions, the measured census, the transceiver mapping and what porting the next
  model would actually buy; every figure in it is asserted by `netlab_device_coverage_tests`.
- A bus or radio device cannot be instantiated at all, whatever is registered, because its medium
  object is a *network* object: the reference holds the `dbu_*` stages on the bus link and the
  `dra_*` stages on the radio channel, and a device document carries neither. 317 of the 401 name
  only `ptp` transceivers (the 4 module-less nodes included); the other 84 touch a bus or a radio.
- Only the four ethernet devices our builder makes are checked against the reference's wiring
  module for module. The `[node]` cases of `netlab_ethernet_tests`
  (`tests/test_node_agreement.cpp`) pin `ethernet4_hub_adv`, `ethernet4_switch_adv` and
  `ethernet_station_adv` exactly in both directions, and a fourth case holds
  `ethcoax_station_adv`'s fixed numbering. What `netlab_model_tests`'s `[devices]` cases check of
  the other 397 is that each document loads, validates, round-trips through the binary format and
  satisfies the structural rules -- not that it agrees with a builder of ours, because there is no
  builder for them. `netlab_device_coverage_tests` adds to that: every device the census calls
  buildable is instantiated into a real `process::Network`, and one of them
  (`gna_profile_config_adv`) is run through the kernel.
- The promoted attributes, which are a device's whole configuration surface (84 on the ethernet
  gateway, 87 on the layer-3 switch), are counted but not extracted field by field, so no device
  in the library carries an attribute a scenario can set.
