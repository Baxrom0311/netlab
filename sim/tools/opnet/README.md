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

## `port_gap.py` — how much reference model source compiles against our kernel header

The reference installation ships its model sources and all 485 model headers but **none of its
kernel include tree**, so each of the 555 model sources (383 `.ex.c`, 172 `.pr.c`) opens with
`#include <opnet.h>` against a file that is not there.
`sim/modules/refport/include/opnet.h` is our reconstruction of it. This tool measures what the
reconstruction reaches, so that the figure moves with the header instead of with a claim.

```sh
python3 sim/tools/opnet/port_gap.py ~/opnet_std/std --include sim/modules/refport/include
```

Four passes, each answering a different question, and they are not the same question:

| pass | question | what clearing it does NOT mean |
|---|---|---|
| `closure` | which headers does each source need, and does the installation have them? | nothing is compiled; `#if`/`#ifdef` are ignored, so the set is an over-approximation |
| `cpp` | does `gcc -E` finish? | only that every header was found. Not that one single name is declared |
| `syntax` | does `gcc -fsyntax-only` finish? | only that the names and types are declared and the calls type-check. Not that it links, runs, or computes what the reference computes |
| `arity` | how many arguments does the reference pass to a named `op_*`? | — |

**A file is ported when it is compiled into the product and a test exercises it**, not when it
clears a pass here. One file is (`sim/modules/refport/ref/src/oms_stat_support.ex.c`). The shim
defines every procedure with no analogue in this product as an abort that names itself, exactly so
that a file which clears `syntax` and then calls one stops loudly rather than returning a
plausible zero. A count from this tool is an upper bound on work done, never a claim about it.

### Baseline, measured 2026-12-20 on this machine

GCC 15.2.0, `-std=gnu11 -w`, against `sim/modules/refport/include/opnet.h` as committed on branch
`sim/opnet-h-compat`:

| pass | result |
|---|---|
| `closure` | 59 of 555 sources have a closure that fully resolves |
| `cpp` | **59** of 555 clear (54 `.ex.c`, 5 `.pr.c`); all 496 failures are an absent *header* |
| `syntax` | **25** of 555 clear — 25 of 383 `.ex.c`, **0 of 172 `.pr.c`** |

What blocks the rest, from the tool's own tables: `prg_ip_address.h` is reached by 354 sources
(through `ip_addr_v4.h`), `prg.h` by 33 more, and ten further `prg_*` headers by 46. Of the 59
that preprocess, the 34 that do not compile are blocked by the `prg` layer (18), by the `.pr.c`
FSM macro set (5) and by eleven one-off gaps. No `.pr.c` compiles: each needs `FSM_SYS_STATE`,
`FSM_ENTER` and the twenty other `FSM_*` macros, which encode the FSM table and have to be wired
to our FSM engine rather than declared.

Re-run it after a change to `opnet.h` or after the `prg` headers land; the two figures are
comparable only because both come from this script.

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

```sh
python3 sim/tools/opnet/port_gap.py ~/opnet_std/std --mode arity --names op_pk_nfd_set,op_sim_end
```
