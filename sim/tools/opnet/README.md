# The reference simulator's side of the validation harness

Three files, driven by `netlab-validate` (`probe-vm`, `capture-reference`) and runnable by hand:

| file | what it does |
|---|---|
| `lib.sh` | shared helpers: where the VM helper and the shared folder are, how a batch command is sent, the provenance block of a staging file, and the pinned column-format strings |
| `probe_vm.sh [timeout_s]` | exit 0 if the VM answers and the simulator is installed, 3 otherwise with a reason |
| `fetch_reference.sh <net_name> <seed> <duration_s> <mode> <patterns> <out_file> [timeout_s]` | run one scenario for one seed, export the chosen statistics as text, write a staging file |

## How it works

The simulator runs inside a Windows VM. `winrun '<cmd.exe command>' [timeout]` drops a batch file
into a shared folder, a poller inside the VM runs it and the output comes back as a text file. So
every step here is a command string:

1. `cd <model dir> && op_runsim -net_name <project>-<scenario> -duration <d> -seed <s>
   -ov_file <name> -log_file <name> -record_gstats TRUE -noprompt` runs the scenario and writes
   its output-vector container. Three measured details, each of which cost a wasted run:
   `-ov_file` is a result-set **name** resolved against the model directory and not a path (given
   a path the run completes and writes nothing); `-record_gstats TRUE` is what makes it record
   anything at all, and it records **global statistics only**; `-probe` is a result-set **name**
   too (given a path the run reports a recoverable error, completes and records nothing), and it
   is the route that reaches the statistics a model registers locally.
2. `cd <model dir> && op_cvov -m <name> -vector_data -vector_data_format HOS#
   -vector_patterns "<statistic>" -output_file_path <path>` converts that container to
   tab-separated text. `-m` is a *base* name, also without a directory or extension. The pattern
   is mandatory: the converter aborts when asked for every vector. It also takes exactly **one**
   pattern per invocation (MEASURED 2026-12-10): a comma-separated value exports nothing at all
   and says nothing about it, a repeated `-vector_patterns` flag keeps only the last pattern, and
   a pattern with both a leading and a trailing `...` exports nothing either. So `fetch_reference.sh`
   runs one conversion per pattern of the same container and concatenates the bodies - a series
   export is one block per statistic, so that is byte for byte the layout of one multi-statistic
   export. (Or `-vector_header` with
   `-vector_header_format HOSF#tT-vsmM` for one summary row per statistic, which does work for all
   vectors at once; or `op_cvov -scalar` for the scalars, which live in the same container -
   `op_cvos` reads a separate `.os` file that a batch run never produces.)
3. `fetch_reference.sh` prepends our own provenance block and writes the result as a *staging
   file*, which `netlab-validate parse-export` turns into a reference file of numbers. It then
   deletes the run's container, log and tables from the model directory, because that is the only
   directory the simulator looks in and a seed list would fill it.

The column-format strings are pinned in `lib.sh` and recorded in the staging file's header, so the
parser never guesses a layout. `netlab-validate parse-export --case <id> --out <file> <staging
files...>` does the conversion offline, so a capture and its interpretation are separate steps and
a staging file can be re-parsed after a parser fix.

## Reproducing a capture by hand

```sh
export NETLAB_OPNET_TOOLS=$PWD/sim/tools/opnet
sim/tools/opnet/probe_vm.sh 20
for s in 1001 1002 1003; do
  sim/tools/opnet/fetch_reference.sh myproj-mm1 $s 2000 vector_data \
      '...sink.Traffic Sink.End-to-End Delay (seconds)' /tmp/stage/seed-$s.txt 1800 gstats
done
netlab-validate inspect-export /tmp/stage/seed-*.txt      # what did it actually record?
netlab-validate parse-export --case mm1-queue --out sim/validation/reference/mm1-queue/opnet.ref \
    /tmp/stage/seed-*.txt
```

Before a case exists for a scenario, a mapping can be given on the command line instead - which is
the order the work really happens in, since what the export holds decides what a case can compare:

```sh
netlab-validate parse-export --map 'Ethcoax.Delay (sec)=oracle|Ethcoax.Delay (sec)|mean' \
    --window 110:300 --out /tmp/oracle.ref /tmp/stage/seed-*.txt
```

`NETLAB_DRY_RUN=1` makes both scripts print the batch commands instead of running them, which is
how the command construction is tested without a VM
(`sim/modules/validate/tests/test_vm.cpp`).

## Status and caveats

* These scripts **have** been run against the real simulator (2026-12-09): ten seeds of one of its
  own scenarios were captured and parsed end to end. The text layouts the converters emit are now
  measured, not inferred, and are recorded in section 12 of `sim/docs/validation.md`; the parsers
  check the converter's own column labels against the declared format, so a layout that does not
  match is a parse error with a line number rather than numbers read out of the wrong column, and
  three of the fixtures are excerpts of real exports.
* Both hierarchical name shapes are measured: a **global** statistic is `<group>.<statistic>` with
  no node path (`-record_gstats TRUE`, 37 rows), and a **local** one is
  `<subnet>.<node>.<module>.<group>.<statistic>` with the annotation `<module> of <subnet>.<node>`
  (`-probe <name>`). The module is in the name when the probe names one; a probe file that names no
  module - the shipped ones do not - gives `<network>.<node>.<group>.<statistic>`, which is where
  the 2026-12-10 reading came from.
* A probe's **capture mode** decides the shape of the data, and `"normal"` records every sample.
  The bucket grid seen on 2026-12-10 (a value every 3 s, `Undefined` for an empty bucket, a
  `Vector end` terminator) was the shipped probe file's own `bucket/default total/time average`,
  not a property of the probe route. A probe list written with `capture mode "normal"` yields a
  raw series that reduces with exactly our own arithmetic.
* A scenario of ours has to exist in the reference simulator before a case can be captured - and
  it can be **written as a program** rather than clicked together: `op_mkema` compiles External
  Model Access programs, and `sim/docs/validation.md` section 13 is the recipe. The first case
  captured that way is `eth-coax-bus-csmacd`. The case definitions carry the description of their
  scenario in `opnet_note`.
* Nothing from the VM except numbers may enter this repository: no model, no project, no result
  container, no documentation text.

## `port_rank.py` — which model to port next, by what it does to the device census

`port_gap.py` below says how much of the reference compiles. It does not say what compiling a
given file is worth, and "blocks 187 devices" is not that either (`sim/docs/node-models.md`
section 2a). `port_rank.py` measures both halves:

```sh
python3 -I sim/tools/opnet/port_rank.py ~/opnet_std/std \
    --include sim/modules/refport/include:sim/modules/refport/ref/include \
    --index sim/modules/model/library/devices/index.tsv \
    --registry registry.txt --build build --objdir /some/scratch --top 15
```

`registry.txt` is the `registry:` line `netlab_device_coverage_tests` prints, so the ranking is
against the product's assembled registry and not against a list. `--build` names a build
directory whose `libnetlab_*.a` say what the product already defines. For every missing model it
prints how many devices name it, how many it would complete alone, how many it would bring to one
short, whether it ships as `.pr.c`, whether that compiles, and -- from `nm` over all 555 objects --
how many more reference files its link closure needs and how many symbols nothing defines. A
second table ranks unported support files the same way. `--land a,b` replays the census with
those models added; `--closure-of name` lists one model's closure.

**Models created by name are followed** (since 2026-12-22). A process that spawns a child calls
`op_pro_create ("name", ...)`, and the child is a file the linker never asks for, so until this
date a spawner read "+0 files" whatever its children needed. The tool now reads every source in a
closure, with comments stripped, for `op_pro_create` whose first argument is a string literal;
each such child that is not in the registry joins the closure with its own closure, and a child
with no compilable `.pr.c` counts as an unresolved `model:<name>`. The `by-name` column says how
many children a row pulled in. Measured over the 555 sources: 133 such calls, 124 distinct names.

Two limits remain. A call whose model name is NOT a literal -- five in the corpus, each a variable
read from an attribute -- cannot be followed; the row is flagged `dynamic` and `--closure-of`
prints each such call as `NOT FOLLOWED file:line`. And the tool resolves a symbol against the
product first, so a procedure this product supplies as an abort-by-name body counts as resolved:
a clean row means "links", never "runs".

## `bulk_import.py` — every remaining process model, tried as it stands

`port_rank.py` predicts what a model's link closure is. `bulk_import.py` builds it: for every
reference process model refport does not compile in (generated `.pr.c` preferred, shipped `.pr.c`
otherwise) it compiles the model and every `.ex.c` its closure needs with refport's own flags,
links a harness (`bulk/harness_main.cpp`, ours) against the product's own link line, runs the model
alone for 10 ms of simulated time under ASan and UBSan, and runs two instances at 1 and 2 threads.
The first stage that fails gives the model's **first blocking cause**, classified; nothing in the
reference is edited to get past one. The result is `bulk_import.tsv` (the measurement, with the
commit and the compiler it came from) and `sim/docs/bulk-import.md` (rendered from it and the
device index, with the causes ranked by the devices fixing each would unblock).

```sh
python3 -I sim/tools/opnet/bulk_import.py measure --build build --scratch ~/.cache/buildtmp/bulk-scratch --jobs 8
python3 -I sim/tools/opnet/bulk_import.py render       # sim/docs/bulk-import.md
python3 -I sim/tools/opnet/bulk_import.py land --build build
                                    # what passes: ref/src copies, the registration file, the CMake
                                    # fragment, the smoke tests, the flow-gate sites (Clang's -Werror
                                    # classes are measured with the build's compile commands)
python3 -I sim/tools/opnet/bulk_import.py --check      # ctest netlab_bulk_import_doc_current
python3 -I sim/tools/opnet/bulk_import.py check-generated  # ctest netlab_bulk_import_generated_current:
                                    # land's files are what it writes, so a hand edit fails
```

`measure` needs a Debug build of this tree (its `compile_commands.json`, its archives and
`netlab_device_coverage_tests`, which prints the registry it is measured against) and the
reference installation, and runs each model alone under `strace` to see the data files it opens
(the export holds no `.gdf`, `.ets` or tables, so a missing one is a cause of its own); `--check`
needs neither. `land` writes
`sim/modules/refport/src/refport_bulk_models.cpp`, `cmake/bulk_models.cmake` and
`tests/test_bulk_smoke.cpp`, and copies the files it needs into `ref/src` and `ref/include` with
their provenance headers; the models' `.pr.m` paths go into `prm_attrs.py`'s `GENERATED` list by
hand, and every new static object into `ref_state_kinds.tsv` with a kind someone has read.

## `port_gap.py` — how much reference model source compiles against our kernel header

The reference installation ships its model sources and all 485 model headers but **none of its
kernel include tree**, so each of the 555 model sources (383 `.ex.c`, 172 `.pr.c`) opens with
`#include <opnet.h>` against a file that is not there.
`sim/modules/refport/include/opnet.h` is our reconstruction of it. This tool measures what the
reconstruction reaches, so that the figure moves with the header instead of with a claim.

```sh
python3 -I sim/tools/opnet/port_gap.py ~/opnet_std/std \
    --include sim/modules/refport/include:sim/modules/refport/ref/include \
    --mode syntax --jobs 4
```

`--include` takes a colon-separated list and **both directories are needed**: `ref/include/` holds
the reference's own headers taken verbatim, and leaving it out measures a tree the build is not.
`--cflags` must be written joined, `--cflags=-DX`; the space form is rejected. The tool always adds
`-I <reference>/include` and `-I <the source's own directory>`, and the defines in `HOST_DEFINES`,
which is one tuple on purpose -- #215 and #216 each fixed the missing `-DOPD_PARALLEL` differently
and the merge kept both halves, leaving the name undefined and the harness unable to run at all.

Five passes, each answering a different question, and they are not the same question:

| pass | question | what clearing it does NOT mean |
|---|---|---|
| `closure` | which headers does each source need, and does the installation have them? | nothing is compiled; `#if`/`#ifdef` are ignored, so the set is an over-approximation |
| `cpp` | does `gcc -E` finish? | only that every header was found. Not that one single name is declared |
| `syntax` | does `gcc -fsyntax-only` finish? | only that the names and types are declared and the calls type-check. Not that it links, runs, or computes what the reference computes |
| `warn` | does it clear the project's own warning bar, not just the compiler's defaults? | a separate mode and not a flag: `-w` is a default in the other modes and gcc will not let a later `-Wall` undo it, so a bar passed through `--cflags` measures nothing |
| `arity` | how many arguments does the reference pass to a named `op_*`? | — |

**A file is ported when it is compiled into the product and a test exercises it**, not when it
clears a pass here. Twenty files are, all under `sim/modules/refport/ref/src/`:
`oms_stat_support.ex.c`, `oms_gw.ex.c`, `isakmp_support.ex.c`, `sink.pr.c`, `ip_addr_v4.ex.c`,
`ip_encap_v4.pr.c`, `oms_string_support.ex.c`, `oms_data_def.ex.c`, `nato.ex.c`, `oms_dt.ex.c`,
`tcp_support.ex.c`, `oms_tan.ex.c`, `oms_sv.ex.c`, `oms_ext_file_support.ex.c`,
`apptrack_support.ex.c`, `oms_sim_attr_cache.ex.c`, `oms_ot_support.ex.c`, `oms_dist_support.ex.c`,
`ams_support_v2.ex.c` -- components 1 through 8 of the closure below, less component 5's
companion, which has none -- and `tr_mac_op_v2.pr.c`.

**Five more are compiled in and are NOT counted**, because nothing exercises them:
`oms_auto_addr_support.ex.c`, `tr_addr_resolve_sup.ex.c`, `oms_pkt_analyzer.ex.c`,
`tr_notif_log_support.ex.c` and `tr_support.ex.c`. A sixth, `oms_pr.ex.c`, is in `ref/src/` and
**not compiled in at all**: it deadlocks `ip_encap_v4` through finding K42, measured, so this
product keeps its own five `oms_pr_*` analogues until that is resolved. They are the include closure `tr_mac_op_v2.pr.c`
needed to compile and link, and each one's procedures sit on the connected branch of that model --
which finding K43 makes unreachable in this product, because nothing creates a link object. Writing
a test that merely calls one of them would move this figure and tell a reader nothing, so the figure
stays at twenty and the six are named here instead. **An ordinary link is not evidence either**: a
static archive contributes an object only when a symbol in it is wanted, so one of these files sat
in the library with an undefined `inet_address_to_nodename` while every test binary linked and `nm`
found the symbol nowhere at all. `netlab_refport_whole_archive_link` is the ctest entry that
force-links every object and is the measurement that means something.

The shim
defines every procedure with no analogue in this product as an abort that names itself, exactly so
that a file which clears `syntax` and then calls one stops loudly rather than returning a
plausible zero. A count from this tool is an upper bound on work done, never a claim about it.

### Current figures, measured 2026-12-21 on `f02de6f6`

**These are the live numbers. Every table below this one is dated history and is kept only to show
where the figure came from -- do not quote one of them as current.** GCC 15.2.0, `-std=gnu11 -w`,
`--include sim/modules/refport/include:sim/modules/refport/ref/include`, `HOST_DEFINES` as above,
measured per file over all 555 sources, zero timeouts:

| pass | clear of 555 |
|---|---|
| `syntax` | **475** -- 316 of 383 `.ex.c`, 159 of 172 `.pr.c` |
| ported -- compiled in **and** exercised by a test | **27** (20 until 2026-12-22) |

**The seven added on 2026-12-22**, tree `3e82bf15`: the models `oms_resource_manager`,
`oms_simple_cpu`, `ip_system_management`, `legacy_protocols` and `router_security`, and the support
files `oms_resource_support.ex.c` and `oms_bgutil.ex.c`. `syntax` is unchanged at 475 / 316 / 159,
re-measured on that tree. **Read `oms_bgutil` as partly ported:** `tests/test_oms_resource.cpp`
runs the seven procedures on the CPU's static background-utilisation path, and the rest of its
12 000 lines -- links, tracer packets, the ATM and IP reports -- needs a link object and is unrun.
**Three more are compiled in for that closure and NOT counted**, for the reason the five below
are not: `oms_basetraf.ex.c`, `oms_pipeline.ex.c` and `ams_basetraf_supp.ex.c`.

The history of this figure, each step measured rather than inferred. It was 473 (315 `.ex.c`, 158
`.pr.c`) when this section was first written. **#224 took it to 474** by correcting
`op_apptrack_destroy`'s return type from `void` to `Compcode` in `include/opnet.h:1235` -- the one
error that kept `applications/apptrack_support.ex.c` from compiling, documented at the end of this
file. The `.pr.c` column then moved by one, to 159, somewhere between #224 and `f02de6f6`.

**It was not the seven headers this branch copied in, and it was not the four `prg_env` signature
corrections**: both were A/B measured here against the same corpus, each by rebuilding the include
set without them, and **each moved the figure by exactly zero** -- 475/316/159 either way. That is
the same answer #220's 71 headers gave, and it is worth stating twice: a header can be necessary to
compile a file into the product and still change nothing here, because this tool always adds
`-I <reference>/include` and so already had it.

Note that **`syntax` is now two ABOVE the 473 ceiling**, and no number here is wrong: the ceiling is
the count with the reference's OWN `sys/include`, and the two sets are not nested. Several sources
clear against our headers that the reference's own reject, and several of ours still fail that it
accepts. The ceiling was never a maximum.

Two figures disagreed with this one on 2026-12-21 and both are accounted for:

* **469** (311 `.ex.c`, 158 `.pr.c`) is this same corpus against the header set as it stood *before*
  #216. Reconstructed as an overlay and reproduced exactly, so the cause is named rather than
  guessed: `opnet.h` (`OpT_Packet_Size` was `double`, is `OpT_Int64` per `p_pk_base_type.h:32`)
  unblocks `umts/umts_rnc_support.ex.c`; `prg_profile.h` (`prg_profiles_merge_bt`'s signature)
  unblocks `utilities/oms/oms_basetraf.ex.c` and `utilities/oms/oms_bgutil.ex.c`;
  `prg_file_funcs.h` (`prg_tfile_name_list_get`'s return type) unblocks
  `utilities/oms/oms_dist_support.ex.c`. A figure from a tree that is not the tree under test,
  which is `sim/AGENTS.md` section 5's first bullet.
* **477** is this corpus with `-I/usr/include/libxml2` added -- re-measured on `f02de6f6`, and it
  was 475 against the 473 of the day #216 first reported it, so the gap has been two throughout.
  `mainframe/mframe_supp.ex.c` and `servers/server_import.ex.c` each go from 1 error to 0 and
  nothing else moves. libxml2 **ships inside the reference's own `kernel_include/libxml/` at 2.4.20
  and must not be copied under `ref/`**: it is Daniel Veillard's code, not Riverbed's, so
  `sim/CONTRACT.md`'s permission does not reach it. Depending on the system copy instead is an owner
  decision, not a port. Note that this bullet's number used to equal the live `syntax` figure by
  coincidence; it does not now, and it never meant the same thing.

Two things a `syntax` pass does not tell you, beyond the table above:

* **`-w` suppresses `-Wimplicit-function-declaration`**, which in GNU C11 is a warning and not an
  error. A source can therefore clear `syntax` while calling a procedure nothing has declared, and
  the call leaves a real undefined symbol behind for the linker. So a clear file can still carry a
  phantom dependency that only a link census finds; `syntax` is an upper bound on what links, not a
  prediction of it.
* The 71 headers #220 copied into `ref/include/` moved this figure by **zero** -- re-measured, 473
  before and after, nothing gained and nothing lost. The tool always passes
  `-I <reference>/include`, so a header it already finds there is not a gain here even when the
  **build**, which never sees that directory, cannot compile the file without it. The same applies
  to `ref/include/tcp_support.h`: it is required to build `tcp/tcp_support.ex.c` into the product
  and was wrongly credited with +2 on this table.

### What it would take to link `tpal/tpal_v3.pr.c`, measured 2026-12-21

`tpal_v3` is named by 214 of 401 devices, the highest in the library, so what it costs is worth
stating exactly. Every one of the 473 syntax-clear sources was compiled to an object and the link
closure taken from `nm`, then confirmed against `ld`'s own undefined list:

**56 reference sources, in 29 components that must go in dependency order.** 25 are single files;
four are cycles that have to go in as one unit each -- 4 files (`oms_basetraf`, `oms_bgutil`,
`oms_pipeline`, `ams_basetraf_supp`), 2 (`oms_micro_sim`, `oms_qm`), **23** (the whole IP support
tier, below), and 2 (`tpal_api`, `tpal_notif_log_support`). The order, dependencies first:

1. `oms_tan` · 2. `apptrack_support` · 3. `oms_sim_attr_cache` · 4. `oms_ot_support` · 5. `oms_sv` ·
6. `oms_dist_support` · 7. `oms_ext_file_support` · 8. `ams_support_v2` · **9. [cycle of 4]
`ams_basetraf_supp` `oms_basetraf` `oms_bgutil` `oms_pipeline`** · 10. `oms_log_support` ·
11. `oms_buffer` · 12. `oms_buffer_pk` · 13. `ip_higher_layer_proto_reg_sup` ·
14. `oms_path_support` · 15. `mpls_notif_log_support` · 16. `oms_rr` · 17. `oms_dim_stat_support` ·
**18. [cycle of 2] `oms_micro_sim` `oms_qm`** · 19. `oms_routing_convergence` · 20. `oms_ptree` ·
21. `ip_sim_attr_cache` · 22. `ip_mcast_support` · 23. `umts_gtp_support` · 24. `oms_dl` ·
25. `ip_rte_slot` ·
**26. [cycle of 23] `ip_acl_support` `ip_cmn_rte_table` `ip_dgram_sup` `ip_firewall`
`ip_notif_log_support` `ip_ot_support` `ip_qos_notif_log_support` `ip_qos_support` `ip_rtab_sup_v4`
`ip_rte_map_support` `ip_rte_support` `ip_rte_table_v4` `ip_support` `ip_te_support` `ip_vrf_table`
`ipv6_extension_headers_sup` `mipv6_signaling_sup` `mipv6_sup` `mobile_ip_support`
`mpls_lib_support` `mpls_path_support` `mpls_support` `oms_devices`** ·
**27. [cycle of 2] `tpal_api` `tpal_notif_log_support`** · 28. `tpal_ip_v3` · 29. `tpal_v3.pr.c`

Components 1 to 25 are incremental: each links against the product and the components before it,
and can be ported, exercised and merged on its own. **Component 26 cannot be split** -- `ip_support`
and `ip_rte_support` sit inside a 23-file strongly connected component, which is why porting either
one alone can never link, and why the two of them are a wave and not a task. Of the 23, ten are
outside `ip/` entirely: the MPLS, Mobile IPv6 and `oms_devices` support files are part of the same
cycle.

After all 56, exactly **21 symbols remain unresolved, all of them `Oma_Ot_*`**, used by four of the
56: `ip/ip_ot_support.ex.c` (all 21), `utilities/oms/oms_bgutil.ex.c` (8),
`utilities/oms/oms_ot_support.ex.c` (5) and `utilities/oms/oms_routing_convergence.ex.c` (4).
`sim/modules/refport/CMakeLists.txt` records what that family does and why implementing it is
refused. Nothing else is missing -- not one `op_*`, `prg_*`, `inet_*` or `nato_*`. The five that
`oms_ot_support.ex.c` reaches now have bodies, in `sim/modules/refport/src/oma_ot_shim.c`, each
aborting in its own name; `netlab_refport_oma_ot_refusal` is the ctest entry that runs one of them
on purpose and fails unless the abort names the procedure. The other sixteen stay undeclared, and
get bodies the day their first caller is ported.

**`Prohandle` is the second standing refusal, and it is the one that looks closeable.**
`kernel_include/p_pro_type.h:23-30` gives the reference's process handle two members,
`VosT_Address process_desc_ptr` and `int process_id`; ours is three identity words, `(module, slot,
gen)`. Exactly one source in all 555 names either field --
`ip/ip_rte_distrib_cpu.pr.c:432-433` -- and it only COMPARES them, so no pointer is ever
dereferenced and the two names could be aliased over our words with a union. That was probed on
2026-12-21: the union compiles and keeps `sizeof` 12 and `alignof` 4, so the layout
`static_assert` in `src/opnet_c_shim.cpp` still passes. It is refused anyway. The reference's test
reads two fields where ours has three, so two handles differing only in `gen` -- a restarted
process and the one it replaced -- compare EQUAL under the reference's test and unequal under ours,
and that file's whole job is deciding whether a packet came from its own parent process. The cost
of refusing is one `.pr.c`; the cost of accepting is a process-identity test that compiles, passes
and quietly answers wrongly. Closing it means giving `netlab::process::ProHandle` the reference's
own two members, not aliasing ours. The refusal is written out at
`sim/modules/refport/include/opnet.h:226-241`.

An earlier count of this closure said 25 symbols in two families. The other four were
`apptrack_init_core`, `apptrack_destroy`, `apptrack_pk_type_info_get` and `apptrack_type_name_get`,
and they are **not** kernel API: `applications/apptrack_support.ex.c` defines all four and fails to
compile on one error, `:252:24 invalid use of void expression`, because
`sim/modules/refport/include/opnet.h:1235` declares `op_apptrack_destroy` returning `void` while the
reference's own `kernel_include/apptrack_prim_prototypes.h:42` returns `Compcode` and
`kernel_include/op_kp_cover.h:269` gives the macro form the value `(OPC_COMPCODE_FAILURE)`. One word
in our reconstruction, measured: with `Compcode` the file goes to 0 errors, `syntax` becomes 474,
and the four symbols close. #224 made that change, and `applications/apptrack_support.ex.c` is now
ported -- compiled in and exercised -- so this paragraph is history rather than a gap.

### Baseline, measured 2026-12-20 on this machine

GCC 15.2.0, `-std=gnu11 -w`, against `sim/modules/refport/include/` as committed on branch
`sim/refport-warnings` (which is `opnet.h`, `opnet_fsm.h` and the `prg_*` headers together):

| pass | result | was, on `sim/opnet-h-compat` |
|---|---|---|
| `cpp` | **227** of 555 clear (166 `.ex.c`, 61 `.pr.c`) | 59 |
| `syntax` | **212** of 555 clear — 159 of 383 `.ex.c`, 53 of 172 `.pr.c` | 25, none of them `.pr.c` |
| clear the project's full warning set as well | **80** of those 212 (78 `.ex.c`, 2 `.pr.c`) | — |
| compiled into the product **and exercised by a test** | **4** | 1 |

All 328 `cpp` failures are an absent header from another part of the installation (`atc.h` 229,
`oma_ot.h` 48, `ets_api.h` 26, `m3_language.h` 19, five others).

Of the 15 sources that preprocess and do not compile, 8 are `.pr.c` and the other 7 are what is
left of the 13 one-off `.ex.c` failures. Those 13 were settled one at a time, and what they turned
out to be is the useful part:

* **6 were this module's own headers disagreeing with the reference's**, and are fixed:
  `OPC_NIL` (`gna_custom_attr_support`), `OPC_OBJID_NULL` (`ams_support_v2`),
  `SimT_Intrpt_Callback` (`oms_resource_support`), `op_pk_fd_access_read_only_ptr`'s `const void**`
  (`wlan_support`), the missing `op_anim_ime_nobj_update` (`oms_failrec_support`) and the whole
  qwait family (`oms_bkg_util`). Each cites the kernel header and line it was taken from.
* **4 are the `prg_*` headers disagreeing with the real ones**, recorded here rather than fixed
  because those headers belong to another branch. `prg_graph_edge_exists` returns
  `PrgT_Graph_Edge*`, not `PrgT_Boolean` (`prg_graph.h:108`); `prg_graph_state_handler_register`'s
  third and fourth parameters are `PrgT_Graph_Destroy_Proc` and `PrgT_Graph_Copy_Proc`, both of
  `(void*, PrgT_Graph_Element_Type)` (`:58-59, :202`); `PrgT_Djk_Consider_Proc` takes six arguments,
  not two (`prg_djk.h:87-89`); `prg_tfile_name_list_get` returns `PrgT_List*`, not `PrgT_Boolean`
  (`prg_file_funcs.h:35`). Those three fix `fc/fc_switch_supp.ex.c` and
  `utilities/oms/oms_dist_support.ex.c`. The fourth is `prg_mt.h:77-80`:
  `prg_mt_spinlock_acquire`/`_release` are **macros that expand to nothing** in a sequential build,
  not functions, which is the whole answer to `oms_topo_table_spinlock` and `tpal_info_hash_lock`
  being "declared nowhere" — they are declared under `#if defined (OPD_PARALLEL)`
  (`oms_topo_table.ex.c:37-40`, `tpal_api.ex.c:426-428`) and their unguarded *uses* are fine
  because the sequential macro never evaluates its argument. Our `prg.h:49-50` declares them as
  real functions instead, so the argument is evaluated and the global is undeclared.
* **2 are blocked only by `Objid`**, which is `unsigned int` here and `int` in the reference
  (`p_objid_type.h:30-31`). `pnni/pnni_rte_support.ex.c:395` and `pnni/pnni_sig_support.ex.c:3756`
  each define a procedure whose parameter list has `int` and `Objid` in a different order from the
  declaration in the installation's own `pnni_rte_ptypes.h`. With `Objid` as `int` the two spellings
  are the same type and the reference's compiler cannot see the inconsistency; with `Objid`
  unsigned they conflict. **Done**, with `kInvalidObjId`, on the #206 baseline: `syntax`
  419 → **421** (both pnni files, nothing lost), `warn` 122 → **130**. `OPC_OBJID_INVALID` stopped
  being `0xFFFFFFFF` at the same time and took the reference's own `-VOS_INT_INFINITY`
  (`p_objid_const.h:23`, `vos.h:265`) -- which it had to, because `0xFFFFFFFF` made it equal to
  `OPC_OBJID_UNIVERSAL (-1)`, so two of `p_objid_const.h`'s four distinct constants were one value
  in this tree. `OPC_OBJID_UNIVERSAL` has zero occurrences in all 555 sources, so the collision was
  latent. The shim now spells all 49 Objid crossings with a named `oid`/`cid` conversion: GCC's
  `-Wsign-conversion` does not flag an implicit crossing there and Clang's does, which is how they
  were found.
* **1 is the reference's own non-conforming C.** `docsis/docsis_msg_support.ex.c:771` passes a
  typed `T**` to `op_pk_fd_access_ptr`'s third parameter, which `pk_prim_prototypes.h:135` really
  does declare `void**`. The reference's own build warned about this; GCC 14 and later make it an
  error. #198 was right to leave the declaration alone.

### The reference's own kernel include tree is readable (found 2026-12-20)

This tool exists because the extraction at `~/opnet_std/std/` ships the model sources and the 485
model headers but no kernel include tree. **The installed product on the Windows VM does ship
it**, at `C:\Program Files\OPNET\14.5.A\sys\include` — 199 headers, 1.9 MB, including
`opnet.h`, `opnet_types.h`, `vos.h`, `p_objid_const.h`, `pk_prim_prototypes.h`, the whole
`*_prim_prototypes.h` set, `p_fsm_dec.h` and the real `prg_*`. A copy is at
`~/opnet_std/kernel_include/`; `~/bin/winrun 'xcopy /E /I /Y "C:\Program Files\OPNET\14.5.A\sys\include" "Z:\kernel_include"'`
is how it was taken, and CONTRACT.md's 2026-12-18 permission is what allows it.

That changes what this tool measures. Against the reference's own headers, with nothing but
`-DHOST_PC_INTEL_LINUX` (`vos.h:31` refuses to compile without a host macro, which is why nobody
had tried), **476 of 555 sources clear `-fsyntax-only`: 316 of 383 `.ex.c` and 160 of 172
`.pr.c`** — the FSM macro set included. The 79 failures are almost all one of five headers from
other installed directories (`ets_pstate.h` 45, `odan_te_designer.h` 19).

So the reconstruction in `sim/modules/refport/include/opnet.h` is no longer the only route, and
the figures above are best read as what it reaches *on its own*. The kernel headers are also the
way any further question about a declaration gets settled: ten of the thirteen one-off `syntax`
failures listed above were one of our headers disagreeing with a named line of them.

```sh
gcc -fsyntax-only -std=gnu11 -DHOST_PC_INTEL_LINUX -I ~/opnet_std/kernel_include \
    -I ~/opnet_std/std/include -I ~/opnet_std/std/ip ~/opnet_std/std/ip/ip_addr_v4.ex.c
```

Re-run `port_gap.py` after a change to `opnet.h` or to the `prg` headers; figures are comparable
only because they come from the same script.

### What the project's warning set actually rejects, and what relaxing it would buy

Re-measured 2026-12-20 on the tree that carries #206's `vos.h`, with `--mode warn` (before that
mode existed the figure was unmeasurable with this tool: `-w` is a default here and gcc will not
let a later `-Wall` undo it, so a warning bar passed through `--cflags` reported zero errors on a
file that raises seventeen).

| pass | clear of 555 |
|---|---|
| `cpp` | 484 |
| `syntax` | 421 (.ex.c 299, .pr.c 122) |
| `warn` | **130** (.ex.c 126, .pr.c 4) |
| ported -- compiled in AND exercised by a test | **4** |

The 425 that fail `warn` raise **3789 diagnostics in 33 categories**:

| category | diagnostics | files |
|---|---|---|
| `-Wsign-conversion` | 1107 | 159 |
| `-Wunused-but-set-variable` | 1105 | 200 |
| `-Wconversion` | 459 | 128 |
| `-Wfloat-conversion` | 208 | 83 |
| `-Wpedantic` | 196 | 52 |
| `-Wformat=` | 195 | 38 |
| `-Wunused-parameter` | 130 | 67 |
| `-Wswitch` | 109 | 21 |
| `-Wsign-compare` | 108 | 38 |
| `-Wpointer-to-int-cast` | 26 | 13 |
| twenty-three more | 146 | -- |

They are not concentrated in one idiom a header could fix: of the failing files, 110 raise one
category, 86 two, 73 three and 80 four or more. 99 of the 425 also carry a hard error, so they
fail `syntax` too and the bar is not what stops them; **326 fail on warnings alone.**

**What each relaxation would buy, if it were applied to `ref/src/*.c` only.** Counted by taking the
326 pure-warning failures and asking which would clear if a category set were dropped:

| relax | clears of 555 |
|---|---|
| nothing -- today | 130 |
| the conversion family (`conversion`, `sign-conversion`, `float-conversion`, `sign-compare`, `type-limits`) | 189 (+59) |
| that plus the unused family | 327 (+197) |
| that plus `-Wpedantic` | 356 (+226) |
| every category seen | 456 (+326) |

`ip/ip_addr_v4.ex.c` -- the natural next port, whose header puts `prg_ip_address.h` on 444 of the
555 sources' include paths -- raises exactly 17: 10 `-Wsign-conversion`, 5 `-Wconversion`, 1
`-Wtype-limits`, 1 `-Wsign-compare`. Nothing else. So the smallest relaxation that unlocks it is
the first row, and that row costs four of the bar's categories and buys 59 files.

**The control says the reconstruction is not what the bar is rejecting.** Compiled against the
reference's **own** kernel headers at `~/opnet_std/kernel_include/`, only **80 of the 476** sources
that build there clear the same bar -- 17 per cent, against 31 per cent here -- with the same
categories at the top. `ip_addr_v4.ex.c` raises **19** there against **17** here, every one inside
the installation's own `IP_ADDRESS_COMPONENT_GET`/`SET` macros, its own `IpT_Address` typedef, or
`size_t` from `strlen` and `memcpy`. There is no header change that removes that class, because the
headers the code was written against do not remove it either.

One category was ours and was fixed in #201: the 63 `-Wformat=` errors `OPC_INT64_FMT` used to
cause. What is left of `-Wformat=` is largely `OPC_PACKET_SIZE_FMT` `"%g"` against
`OpT_Packet_Size`, which the reference declares `OpT_Int64` (`p_pk_base_type.h:32`) and we declare
`double` -- a deviation, not a defect, but a measured one.

Re-run `port_gap.py` after a change to `opnet.h` or to the `prg` headers; figures are comparable
only because they come from the same script.

### The literal-skipping scanner, and why it is not a detail

`arity` reports, for a named procedure, how many arguments the reference really passes and from
where. It is how a declaration's shape gets settled instead of guessed — the first version of this
logic split call arguments on every comma at depth one and reported `op_sim_end` as taking 3 to 6
arguments, because the reference's message strings are full of commas and `"Hello, world"` counted
as two. With string literals, character literals and comments skipped it takes exactly **4**, at
all 741 call sites. Measured the same way: `op_prg_odb_print_major` really is variadic (1 to 8
arguments, and 2427 of its 2455 calls end in `OPC_NIL`, so it is a NIL-terminated list of lines),
while `op_prg_log_entry_write` is printf-style — one format string carrying `%s`, then its
arguments. Any count over this corpus that does not skip literals is wrong in one direction: it
inflates the arity of every procedure that takes prose.

UNREPRODUCIBLE (2026-12-20, `dc52064c`): a census taken by a method that has no tool in the tree;
finding K42 in `sim/docs/reference-findings.md` says so.

```sh
python3 sim/tools/opnet/port_gap.py ~/opnet_std/std --mode arity --names op_pk_nfd_set,op_sim_end
```

## `vm_image_find.py`: looking inside the VM's backup image without the VM

Added 2026-12-22 for #265. It answers "is this file in the oracle VM, and where" from a backup
image under `/home/user/hdd/backup/opnet-vm/`, read-only and without mounting anything: a loop
mount needs root, which this machine does not give, and the running VM is shared with whatever
else is measuring on it. It walks the image's NTFS `$MFT` directly and prints the paths that match
a regular expression, with sizes and timestamps; `--contains` answers yes or no for strings in a
matched file and never prints the file. Its first line is the record count and the count of failed
fixups, which are the figures the backup's own `RESTORE.md` reports, so each run checks itself
against that document.

```sh
python3 -I sim/tools/opnet/vm_image_find.py /home/user/hdd/backup/opnet-vm/data.img.running-copy \
  '^\\OPNET_license(\\|$)|\.lic$|\\sys\\license(\\|$)'
```

What it was written to settle is in `RESTORE.md` beside the image, section "The licence": where
the installation's licence material is, how it got there, and that whether it depends on the VM's
MAC address has never been tested. The limits of the reader are in the tool's own header.
