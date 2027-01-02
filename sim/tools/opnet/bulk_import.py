#!/usr/bin/env python3
"""The bulk import census: every reference process model not yet in refport, tried as it stands.

PROVENANCE: ours. Nothing here is taken from the reference. It reads the reference installation's
sources (~/opnet_std/std), the .pr.c files the reference's own op_mko generated from .pr.m-only
models (~/netlab-oracles/opnet/generated-pr, with its manifest), a Debug build of this tree and the
device library's index, and it compiles, links and runs the reference's C; it copies nothing from
the reference into what it writes except the model names, the file names and the compiler's and the
model's own messages, which are data.

For every reference process model refport does not already compile in (the generated .pr.c is
preferred, the shipped .pr.c otherwise), and every .ex.c support file its link closure needs, it
tries, in order, and stops at the first stage that fails:

  source    is there C at all? (op_mko wrote nothing for six .pr.m)
  compile   the model's .pr.c, with the exact flags refport compiles ref/src/sink.pr.c with
            (the build's compile_commands.json): the warning bar, the verbatim-C relaxation,
            -Werror, ASan and UBSan, through refport's own state-section launcher; and for the
            files ZERO_INIT lists, -ftrivial-auto-var-init=zero beside them (finding K166). A file that only
            fails the bar is compiled again with -w; what the bar raised beyond the relaxation is
            recorded per class and does not block.
  link      the model, every reference source its link closure needs (resolved against the
            product's archives first, as sim/tools/opnet/port_rank.py does, and following models it
            creates by name with a literal), a generated registration file and the harness
            (sim/tools/opnet/bulk/harness_main.cpp), against the product's own link line.
  run       the harness: the model registered beside the whole product's registry, alone in one
            processor module with its .pr.m's declared attribute defaults and interrupt settings,
            run for 10 ms of simulated time under ASan and UBSan. It passes when the run returns,
            no error is reported, the simulation was not ended, the driver found nothing wrong,
            and the root process was invoked and is blocked in an unforced state -- its wait.
  det       the same model in two nodes on two partitions (one partition when its closure
            reaches a mutable static object) at 1 and at 2 threads: the two digests must be
            identical.

and beside them, for every model that linked and whose name the product does not already register:

  node      the model IN ITS NODE (sim/tools/opnet/bulk/harness_node.hpp): the devices of the
            library that name it, fewest modules first and then by name, and the first the device
            mapping can build; every other module runs the product's model, a landed one, or a
            stand-in refusing by name where nothing registers the name. It passes as `run` does,
            in that node, and then the device twice on two partitions (one where a model or a
            radio needs it) at 1 and 2 threads must give identical digests. A stop is charged to
            the module that raised it: own, neighbour, or neighbour-refusal (a stand-in). Its
            facts are the row's `node-*`; it does not change `stage`, and a model red alone and
            green here is labelled "passes in its node only", never an alone pass.

A model's FIRST BLOCKING CAUSE is the set of causes at the first stage it fails, each classified
(a missing support file, a symbol defined nowhere and the header that declares it, a KP the shim
lacks or refuses, a compile error, a runtime abort and its message, a nondeterministic digest).
A cause is data: nothing in the reference is edited to get past one.

    bulk_import.py measure --build BUILD --scratch DIR [--jobs N] [--only m1,m2]
                                         writes sim/tools/opnet/bulk_import.tsv
    bulk_import.py render                writes sim/docs/bulk-import.md from that file
    bulk_import.py --check               exit 1 unless the document is what `render` writes
                                         from the committed data and the device index
    bulk_import.py check-generated       exit 1 unless the files `land` generates are what it writes
                                         from the committed tables (77: the .cpp needs the reference)

The data file is the measurement; the document is a pure function of it and of
sim/modules/model/library/devices/index.tsv, which is why --check needs neither a build nor the
reference installation.

`land` measures twice more, on the files it takes in, and writes what it finds into
sim/modules/refport/cmake/bulk_models.cmake per file: Clang's classes (clang -fsyntax-only, the same
flags), and GCC's at the Release level (gcc -O3 -DNDEBUG, no sanitizer, to an object), because
`measure` compiles at -O0 and GCC raises -Wmaybe-uninitialized only from the flow analysis that
optimisation runs: thirteen landed files broke a Release -Werror tree that every Debug build had
passed (2026-12-30). A class only the Release pass raises is suppressed for GCC alone.
"""

import argparse
import collections
import concurrent.futures
import datetime
import hashlib
import json
import os
import re
import shlex
import shutil
import subprocess
import textwrap
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SIM = os.path.normpath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, HERE)
import port_gap  # noqa: E402
import pr_fsm_table  # noqa: E402
import prm_attrs  # noqa: E402

REFPORT = os.path.join(SIM, 'modules', 'refport')
REF_SRC = os.path.join(REFPORT, 'ref', 'src')
REF_INCLUDE = os.path.join(REFPORT, 'ref', 'include')
DATA = os.path.join(HERE, 'bulk_import.tsv')
# The same measurement against the full export of the reference's models/std (2026-12-24: the
# data files, every .m, and the .c the first export lacked), with measure --data and
# NETLAB_OPNET_STD pointing at it. render compares the two when it exists.
FULL_DATA = os.path.join(HERE, 'bulk_import_full_export.tsv')
DOC = os.path.join(SIM, 'docs', 'bulk-import.md')
INDEX = os.path.join(SIM, 'modules', 'model', 'library', 'devices', 'index.tsv')
DEVICE_DIR = os.path.dirname(INDEX)
HARNESS = os.path.join(HERE, 'bulk', 'harness_main.cpp')
LAUNCHER = os.path.join(REFPORT, 'cmake', 'cc_ref_state_sections.sh')
STD = os.path.expanduser(os.environ.get('NETLAB_OPNET_STD', '~/opnet_std/std'))
GEN = os.path.expanduser(os.environ.get('NETLAB_OPNET_GENERATED', '~/netlab-oracles/opnet/generated-pr'))

RUN_TIMEOUT = 300   # wall seconds for one harness run under ASan on a loaded machine
LINKER_SYMBOLS = frozenset(('_GLOBAL_OFFSET_TABLE_',))
# The sanitizer runtimes the build links (-fsanitize=address,undefined): nm on the archives does
# not see them, the link does.
RUNTIME_PREFIXES = ('__asan_', '__ubsan_', '__sanitizer_', '__lsan_', '__msan_', '__tsan_')
# Kernel procedures: a missing one is named alone, never grouped under the header declaring it.
KP_PREFIXES = ('op_', 'Vos_', 'prg_', 'prim_', 'Prg_', 'Oms_Kp', 'opnet_')

STAGES = ('source', 'compile', 'link', 'run', 'det', 'land', 'pass')

# The archives libnetlab_refport links (its CMakeLists.txt, target_link_libraries, and the list
# netlab_refport_whole_archive_link resolves the whole archive against). A model whose closure
# needs a symbol only another product module defines runs in the harness, which links the whole
# product, and still cannot land in refport without giving refport a new dependency: stage `land`.
REFPORT_LINKS = frozenset('libnetlab_%s.a' % n for n in
                          'refport process kernel packet core rng results ip netaddr udp'.split())


# ---------------------------------------------------------------------------------------------
# small helpers

def sh(cmd, timeout=None, env=None, cwd=None):
    proc = subprocess.run(cmd, capture_output=True, text=True, errors='replace', timeout=timeout,
                          env=dict(os.environ, LC_ALL='C', **(env or {})), cwd=cwd)
    return proc.returncode, proc.stdout, proc.stderr


def strip_comments(text):
    return re.sub(r'/\*.*?\*/', lambda m: re.sub(r'[^\n]', ' ', m.group(0)), text, flags=re.S)


def rel_std(path):
    if path.startswith(GEN + os.sep):
        return 'generated:' + os.path.relpath(path, GEN)
    if path.startswith(STD + os.sep):
        return os.path.relpath(path, STD)
    return path


def sha256(path):
    with open(path, 'rb') as fh:
        return hashlib.sha256(fh.read()).hexdigest()


# ---------------------------------------------------------------------------------------------
# the universe: every process model the reference installation has

def manifest_rows():
    rows = {}
    path = os.path.join(GEN, 'manifest.tsv')
    if not os.path.exists(path):
        return rows
    with open(path, encoding='utf-8') as fh:
        header = None
        for line in fh:
            if line.startswith('#'):
                continue
            cols = line.rstrip('\n').split('\t')
            if header is None:
                header = cols
                continue
            row = dict(zip(header, cols))
            if row.get('kind') == 'generated':
                rows[row['model']] = row
    return rows


def universe():
    """name -> {prm, src, kind, note}: every .pr.m, with the C it can be compiled from."""
    man = manifest_rows()
    out = {}
    for path in sorted(os.path.join(d, f) for d, _s, fs in os.walk(STD) for f in fs if f.endswith('.pr.m')):
        name = os.path.basename(path)[:-len('.pr.m')]
        reldir = os.path.dirname(os.path.relpath(path, STD))
        shipped = os.path.join(STD, reldir, name + '.pr.c')
        generated = os.path.join(GEN, reldir, name + '.pr.c')
        entry = {'prm': os.path.relpath(path, STD), 'note': ''}
        if os.path.exists(generated):
            entry.update(src=generated, kind='generated')
        elif os.path.exists(shipped):
            entry.update(src=shipped, kind='shipped')
        else:
            entry.update(src=None, kind='none')
            row = man.get(name)
            entry['note'] = row['note'] if row else 'no .pr.c shipped and none generated'
        if name in out:
            raise SystemExit('bulk_import: two .pr.m files are named %s' % name)
        out[name] = entry
    return out


def refport_models():
    """The process models refport compiles in by hand: every ref/src/*.pr.c in its CMakeLists.txt.
    What this tool landed (cmake/bulk_models.cmake) stays a candidate, so a re-measurement on a tree
    that carries the landing measures those models again rather than dropping their rows."""
    return set(re.findall(r'ref/src/(\S+)\.pr\.c', open(os.path.join(REFPORT, 'CMakeLists.txt')).read()))


def bulk_landed_files():
    """The ref/src files cmake/bulk_models.cmake compiles into refport: already in the product's
    archive, so a harness links the archive's copy and not a second one."""
    if not os.path.exists(BULK_CMAKE):
        return set()
    return set(re.findall(r'ref/src/(\S+\.c)', open(BULK_CMAKE).read()))


# Every compile runs here, so the relative paths ccache's base_dir writes into a depfile resolve.
COMPILE_CWD = os.path.dirname(SIM)
KERNEL_INCLUDE = os.path.join(os.path.dirname(STD), 'kernel_include')
BULK_CMAKE = os.path.join(REFPORT, 'cmake', 'bulk_models.cmake')

# Reference files that are in ref/src on purpose and NOT compiled in, with the reason the build
# gives. A closure that needs one is stopped by that reason, not by pulling the file in again.
REFUSED_FILES = {
    'oms_pr.ex.c': 'it deadlocks ip_encap_v4 through finding K42 (refport CMakeLists.txt); src/ref_ip_support.cpp '
                   'keeps five oms_pr_* analogues instead',
}
REFUSED_SUPPORT = {}  # symbol -> (file, reason), filled by measure()

STRACE = shutil.which('strace')
TRACE_LINE = re.compile(r'^\d+\s+\w+\((?:AT_FDCWD, )?"([^"]+)".*= -1 ENOENT')


DATA_EXT = r'(?:gdf|ets|ad\.m|tbl|xml|pathloss|csv|dat|txt|ef|ot)'
NAMED_DATA = (
    re.compile(r'"([A-Za-z0-9_.\-]+\.%s)"' % DATA_EXT),
    re.compile(r'\b\w*file\w*\s*(?:\[[^\]]*\])?\s*=\s*"([A-Za-z0-9_.\-]+)"', re.I),
    re.compile(r'\b(?:op_prg_gdf_read|prg_gdf_read|prg_tfile_path_get|op_prg_file_\w+)\s*\(\s*"([A-Za-z0-9_.\-]+)"'),
)
_EXPORTED = None


CODE_EXT = ('.c', '.h', '.cpp', '.m', '.o', '.obj', '.lib', '.dll', '.so', '.a')


def exported_names():
    """(code, data): every file name of the reference tree in use (NETLAB_OPNET_STD), with and
    without its extension, split into its code (.c/.h/.m) and its data files (everything else:
    .gdf, .ets, tables). The first export held code only; the full export of 2026-12-24 holds both."""
    global _EXPORTED
    if _EXPORTED is None:
        code, data = set(), {}
        for root, _d, fs in os.walk(STD):
            for f in fs:
                if f.lower().endswith(CODE_EXT):
                    code.add(f)
                    code.add(f.split('.', 1)[0])
                else:
                    rel = os.path.relpath(os.path.join(root, f), STD)
                    data.setdefault(f, rel)
                    data.setdefault(f.split('.', 1)[0], rel)
        _EXPORTED = (code, data)
    return _EXPORTED


def named_data_files(paths):
    """(missing, present): data-file names the sources spell out as literals -- a heuristic, read
    off the text: a literal with a data extension, a literal assigned to a `*file*` variable, or the
    first argument of a file-reading procedure -- split by whether the reference tree in use holds
    a data file of that name. A name that is a code file's is not a data file and is dropped."""
    code, data = exported_names()
    out, stems = [], set()
    for path in paths:
        text = open(path, encoding='latin-1').read()
        for pat in NAMED_DATA:
            for m in pat.finditer(text):
                n = m.group(1)
                stem = n.split('.', 1)[0]
                if len(n) < 4 or ((n in code or stem in code) and n not in data and stem not in data):
                    continue
                if stem in stems:
                    if '.' in n:  # the spelling with its extension is the more useful one
                        out = [n if x.split('.', 1)[0] == stem and '.' not in x else x for x in out]
                    continue
                stems.add(stem)
                out.append(n)
    present = sorted(n for n in out if n in data or n.split('.', 1)[0] in data)
    return sorted(n for n in out if n not in present), present


def data_file_present(name):
    _code, data = exported_names()
    return name in data or name.split('.', 1)[0] in data


def missing_data_files(trace):
    """The relative names a traced run tried to open and did not find: the harness runs in a
    directory of its own, so every relative open is the model's (or its support files')."""
    if not os.path.exists(trace):
        return []
    names = []
    for line in open(trace, errors='replace'):
        m = TRACE_LINE.match(line)
        if m and not m.group(1).startswith('/') and m.group(1) not in names and \
                not re.search(r'\.so(\.\d+)*$|^linux-', m.group(1)):  # the loader's, under the symbolizer
            names.append(m.group(1))
    return names

# The reference's IP support tier is one strongly connected component of 23 files (component 26 in
# sim/tools/opnet/README.md, measured there by nm) -- no file of it links without the other 22 --
# plus ip_observer.ex.c, which the coordinator of the wave that is importing the tier names with
# it. A model whose closure reaches any of them is stopped by ONE cause, "needs the IP support
# cycle", and the closure is not followed into it: what the cycle itself still needs (its Oma_Ot_*
# names, a bridge to this product's route table) is that wave's measurement, not this table's.
IP_SUPPORT_CYCLE = frozenset(f + '.ex.c' for f in '''
    ip_acl_support ip_cmn_rte_table ip_dgram_sup ip_firewall ip_notif_log_support ip_ot_support
    ip_qos_notif_log_support ip_qos_support ip_rtab_sup_v4 ip_rte_map_support ip_rte_support
    ip_rte_table_v4 ip_support ip_te_support ip_vrf_table ipv6_extension_headers_sup
    mipv6_signaling_sup mipv6_sup mobile_ip_support mpls_lib_support mpls_path_support mpls_support
    oms_devices ip_observer'''.split())
IP_CYCLE_CAUSE = 'needs the IP support cycle (component 26: ip_support, ip_rte_support, ip_cmn_rte_table and 21 more)'

# Models other agents are porting now (coordinator, 2026-12-23): measured and in the table, never
# landed by this tool.
PORTED_ELSEWHERE_PREFIXES = ('ams_',)
PORTED_ELSEWHERE = frozenset('igrp hsrp hsrp_group rrp_mgr frms_frad_mgr_v2 frms_fr_ipif_v3'.split())


# Models that pass on the tree measured but are left for a later landing, by name and why.
# docsis_standalone_cm and pnni_rte stood here from the merge with main #330 (the ATM models it
# brought completed their closures) "for the next landing"; the fourth landing (2027-01-02) takes
# them. pnni_rte is the child hand-ported ams_atm_rte creates by name in Fast-Mode PNNI
# (ref/src/ams_atm_rte.pr.c:304); until it landed that create aborted the run, and no case or
# test selects Fast-Mode PNNI (`ATM Dynamic Routing Protocol` 2) with an ATM switch in it.
DEFERRED = {
    # Passes alone only because the harness's one module has no transmitter (NO_TRANSMITTER_ALONE):
    # ovis_anim_dump.pr.c:301-323 registers its animation on every transmitter channel without asking
    # whether the visualization is on, and in a network with one it stops at the refused
    # Ovis_*_Transmitter_Animation_Enable. Landed, a scenario that merely contains the utility would
    # end there. Left out of the fourth landing (2027-01-02) for that reason.
    'ovis_anim_dump': 'passes alone only with no transmitter in the network (ovis_anim_dump.pr.c:301-323): in one with a '
                      'transmitter it stops at the refused Ovis_*_Transmitter_Animation_Enable, so landing it would stop '
                      'any scenario that contains the utility',
}
# Six first passed on the merge with #346 (sim/ip-support, whose IP support cycle was their only
# cause). The second landing (2026-12-30) takes ip_attribute_definer and qos_attribute_definer;
# of the other four, oms_basetraf_src and umts_sgsn are another branch's (below), app_demand waits
# for the one model that creates it, and tpal_aal5_if_v2 for the model whose .pr.c defines a
# symbol it needs (its first landing did not link).
DEFERRED['app_demand'] = ('its only creator, gna_clsvr_mgr, does not link (its child h323_mgr): it lands with '
                          'gna_clsvr_mgr, not as a model nothing creates')
DEFERRED['tpal_aal5_if_v2'] = ('its link takes tpal_intf_aal5_v2.pr.c in for one symbol, TpalC_Aal5_UL_Handle_Name '
                               '(defined at :42), and tpal_intf_aal5_v2 does not pass alone (never invoked in 10 ms): '
                               'it lands with that model')
# Passed until 59ef121e (sim/probe-node-fail-k150-k153-k154, 2026-12-30) made a node's `condition` read 1
# when it was given none, as the reference's does: frms_mgmt_v2.pr.c:473 reads it at init and, enabled,
# builds the network topology graph (frms_topo_network_topology_create), whose first call,
# prg_graph_state_handler_register, refport has no analogue for (src/prg_c_shim.cpp). It passed before only
# because the read failed and `condition` was never set. Dropped with --allow-drop; it returns when the
# prg_graph package is ported.
DEFERRED['frms_mgmt_v2'] = ('blocked by prg_graph_state_handler_register (no analogue): since 59ef121e its '
                            '`condition` reads 1, so frms_mgmt_v2.pr.c:473 takes its topology-graph path')


# Models another branch owns, with their integration and cases: measured here like every other,
# never landed, and the row says so (the TSV's `excluded` column).
OWNED_ELSEWHERE = {
    'atm_spvx_conf': 'sim/atm-spvc',
    'oms_atm_spvx_conf': 'sim/atm-spvc',
    'oms_basetraf_src': 'sim/atm-spvc',
    # The three SGSN gateways need umts_gtp as well, and the two share their support closure.
    'umts_sgsn': 'the llm agent, with umts_gtp',
}


# Reference files the census compiles with -ftrivial-auto-var-init=zero (finding K166; rip_ng's
# buffer is K164). Each reads a string attribute into a char array on its stack and uses it
# without testing the read. Alone in the harness the attribute does not exist, the read fails and
# writes nothing, and the string is whatever the stack held: an empty string while the stack
# happened to be zero there, a different one after an unrelated change to the link line (K164),
# or no terminator at all (under K165's `pattern` all three overran their arrays under ASan). A
# row, and a digest at 1 or 2 threads, that the stack decides is no measurement. `zero` makes
# the string "", the value the stack held when the first two rows were measured. The keys are
# rel_std paths; the value says where the read is. land refuses a file listed here: the flag
# would not travel with it into sim/modules/refport/cmake/bulk_models.cmake.
ZERO_INIT_FLAG = '-ftrivial-auto-var-init=zero'
ZERO_INIT = {
    # atm_spvx_conf is compiled by refport by hand since sim/atm-spvc (main 7d797a42), so the census no
    # longer builds it as a candidate and det_sweep.py names it and leaves it out; kept for a re-measure
    # of a tree without that port.
    'atm/atm_spvx_conf.pr.c':
        ':920 `char pvx_filename[128]`, written only by the read of "SPVX Configuration File" at :939, '
        'then strcmp (:942) and op_prg_gdf_read (:945)',
    'generated:tcp/tcp_traffic_analyzer.pr.c':
        ':175 `char pkt_proc_delay_dist_args[512]`, written only by the read of the node\'s "Segment Processing '
        'Delay" at :255, then strcmp (:258) and oms_dist_load_from_string (:264)',
    'rip/rip_ng.pr.c':
        ':464 `char ripng_start_time[80]`, written only by the read of "Start Time" in "RIPng Parameters" at '
        ':498, then oms_dist_load_from_string (:499); finding K164',
}


# The 3D network visualization (3DNV) examples whose whole behaviour sits under "is the
# visualization on?" (Ovis_Network_Visualization_Is_Enabled). This product has none and answers no
# (sim/modules/refport/src/ovis_shim.c), so each reaches its wait having done nothing -- as the
# reference does with the visualization off. They count as passing, and the census says why, so
# that nobody counts them as models doing work. The file and line is the question each asks.
VISUALIZATION_OFF = {
    'ovis_anim_comm_graph': '3dnv_examples/ovis_anim_comm_graph.pr.c:283',
    'ovis_anim_comm_lines': '3dnv_examples/ovis_anim_comm_lines.pr.c:387',
    'ovis_anim_ospfv3_manet': '3dnv_examples/ovis_anim_ospfv3_manet.pr.c:849',
    'ovis_anim_radio_signal': '3dnv_examples/ovis_anim_radio_signal.pr.c:359',
    'ovis_anim_rxgroup': '3dnv_examples/ovis_anim_rxgroup.pr.c:281',
}


# A 3DNV example that registers its transmission animation on every transmitter channel with no
# question first, and so passes alone only because the harness's one module has no transmitter: in
# a network with one it stops at Ovis_*_Transmitter_Animation_Enable, refused by name. The file and
# line is the loop.
NO_TRANSMITTER_ALONE = {
    'ovis_anim_dump': '3dnv_examples/ovis_anim_dump.pr.c:301-323',
}


def visualization_off(m, row):
    """True for a model that passes only because the 3D visualization is off (VISUALIZATION_OFF)."""
    return row.get('stage') == 'pass' and m in VISUALIZATION_OFF


def no_transmitter_alone(m, row):
    """True for a model that passes alone only because the harness has no transmitter."""
    return row.get('stage') == 'pass' and m in NO_TRANSMITTER_ALONE


def exclusion(m):
    """Why a model is not landed whatever it measures, or None."""
    if m in OWNED_ELSEWHERE:
        return 'excluded: owned by %s' % OWNED_ELSEWHERE[m]
    if m in DEFERRED:
        return 'deferred: %s' % DEFERRED[m]
    if ported_elsewhere(m):
        return 'excluded: another agent is porting it'
    return None


def ported_elsewhere(m):
    return m in PORTED_ELSEWHERE or m.startswith(PORTED_ELSEWHERE_PREFIXES)


# ---------------------------------------------------------------------------------------------
# the product, read off its build

class Product:
    def __init__(self, build):
        self.build = os.path.abspath(build)
        cc = json.load(open(os.path.join(self.build, 'compile_commands.json')))
        by_file = {os.path.normpath(e['file']): e for e in cc}
        c_entry = by_file.get(os.path.join(REF_SRC, 'sink.pr.c'))
        # The device census's own test: its include path reaches every module, refport's included,
        # and the device documents' reader and the device bridge, which the in-node stage needs
        # (sim/tools/opnet/bulk/harness_node.hpp). Until 2026-12-31 the registry's test, whose
        # link line holds neither.
        cxx_entry = by_file.get(os.path.join(SIM, 'modules', 'model', 'tests', 'test_device_coverage.cpp'))
        if not c_entry or not cxx_entry:
            raise SystemExit('bulk_import: %s has no compile command for ref/src/sink.pr.c or '
                             'model/tests/test_device_coverage.cpp' % self.build)
        self.c_cmd = self._flags(c_entry)
        self.cxx_cmd = self._flags(cxx_entry)
        self.link_cmd = self._link_line()
        self.archives = sorted(set(a for a in self.link_cmd if a.endswith('.a')))
        self.symbols = set()
        self.owner = {}
        for a in self.archives:
            d = nm_symbols(a)[0]
            self.symbols |= d
            for n in d:
                self.owner.setdefault(n, os.path.basename(a))
        self.host = host_symbols()
        self.compiler = self.c_cmd[0]

    def _flags(self, entry):
        args = shlex.split(entry['command']) if 'command' in entry else list(entry['arguments'])
        out, skip = [], False
        for i, a in enumerate(args):
            if skip:
                skip = False
                continue
            if a in ('-o', '-c', '-MF', '-MT', '-MQ'):
                skip = a != '-c'
                continue
            if a in ('-MD', '-MMD') or a == entry['file'] or os.path.normpath(
                    os.path.join(entry['directory'], a)) == os.path.normpath(entry['file']):
                continue
            out.append(a)
        # Relative include paths are relative to the entry's directory.
        fixed = []
        for i, a in enumerate(out):
            if a.startswith('-I') and len(a) > 2 and not os.path.isabs(a[2:]):
                a = '-I' + os.path.normpath(os.path.join(entry['directory'], a[2:]))
            fixed.append(a)
        return fixed

    def _link_line(self):
        """The link line ninja uses for netlab_device_coverage_tests, less its own objects and Catch2:
        every module the registry links, and netlab_devices, netlab_model_json and
        netlab_wireless_devices beside them, which the in-node stage builds a device with."""
        text = open(os.path.join(self.build, 'build.ninja')).read()
        m = re.search(r'\nbuild modules/model/netlab_device_coverage_tests: '
                      r'CXX_EXECUTABLE_LINKER__netlab_device_coverage_tests_\S*'
                      r'([^\n]*)\n((?:  [^\n]*\n)+)', text)
        if not m:
            raise SystemExit('bulk_import: no link rule for netlab_device_coverage_tests in build.ninja')
        body = m.group(2)
        flags = re.search(r'  FLAGS = ([^\n]*)', body)
        lflags = re.search(r'  LINK_FLAGS = ([^\n]*)', body)
        libs = re.search(r'  LINK_LIBRARIES = ([^\n]*)', body)
        out = shlex.split(flags.group(1)) if flags else []
        out += shlex.split(lflags.group(1)) if lflags else []
        out = drop_linker_depfile(out)
        libs = shlex.split(libs.group(1)) if libs else []
        keep = []
        for a in libs:
            if 'Catch2' in a or 'catch2' in a.lower():
                continue
            # A library ninja names relative to the build tree (static, or since the ns-3 import a
            # shared one, third_party/ns3/libnetlab_ns3.so): the harness links from its scratch dir.
            if not a.startswith('-') and re.search(r'\.(a|so(\.\d+)*)$', a) and not os.path.isabs(a):
                a = os.path.join(self.build, a)
            keep.append(a)
        return out + ['-Wl,--start-group'] + [a for a in keep if a.endswith('.a')] + ['-Wl,--end-group'] + \
            [a for a in keep if not a.endswith('.a')]


def drop_linker_depfile(args):
    """The link line less CMake's linker depfile option (LINKER:--dependency-file=<DEP_FILE>, a path
    relative to the build tree that the harness's link, run from its scratch dir, cannot write).
    GCC spells it `-Wl,--dependency-file=F`, Clang `-Xlinker --dependency-file=F`; until 2027-01-02
    only the first was dropped, and under Clang every harness link failed on it."""
    out = []
    for a in args:
        if a.startswith('-Wl,--dependency-file'):
            continue
        if a.startswith('--dependency-file') and out and out[-1] == '-Xlinker':
            out.pop()
            continue
        out.append(a)
    return out


def nm_symbols(path):
    rc, out, err = sh(['nm', '-g', path])
    if rc != 0:
        raise SystemExit('bulk_import: nm failed on %s: %s' % (path, err.strip()))
    defined, undefined = set(), set()
    for line in out.splitlines():
        parts = line.split()
        if len(parts) < 2:
            continue
        kind, name = parts[-2], parts[-1].split('@')[0]
        if kind == 'U':
            undefined.add(name)
        elif kind in 'TDBRCGSVWiu':
            defined.add(name)
    return defined, undefined


def host_symbols():
    names = set()
    for lib in ('libc.so.6', 'libm.so.6'):
        rc, out, _ = sh(['gcc', '-print-file-name=' + lib])
        path = os.path.realpath(out.strip())
        if os.path.isfile(path):
            rc, out, _ = sh(['nm', '-g', '-D', path])
            for line in out.splitlines():
                parts = line.split()
                if len(parts) >= 2 and parts[-2] != 'U':
                    names.add(parts[-1].split('@')[0])
    return names


# ---------------------------------------------------------------------------------------------
# compile

WARN_TAG = re.compile(r'\[-W(?:error=)?([A-Za-z0-9_=+-]+)\]')
DIAG = re.compile(r'^(?P<file>[^:\s][^:]*):(?P<line>\d+):(?:\d+:)? (?P<kind>error|warning|fatal error): (?P<msg>.*)$')


def classify_compile_error(msg):
    """A compile error's cause key: the class and the name it is about, with the rest of the text
    dropped so that one missing declaration in two files is one cause."""
    m = re.match(r"(.*?): No such file or directory", msg)
    if m:
        h = m.group(1).strip()
        if os.path.exists(os.path.join(KERNEL_INCLUDE, h)):
            # refport's include/ stands in for the kernel's headers; this one it does not.
            return 'kernel header the shim does not provide: %s' % h
        return 'missing header %s' % h
    for pat, label in (
            (r"unknown type name '([^']+)'", "unknown type name '%s'"),
            (r"'([^']+)' undeclared", "'%s' undeclared"),
            (r"implicit declaration of function '([^']+)'", "implicit declaration of '%s'"),
            (r"conflicting types for '([^']+)'", "conflicting types for '%s'"),
            (r"too (?:many|few) arguments to function '([^']+)'", "wrong argument count to '%s'"),
            (r"incompatible type for argument \d+ of '([^']+)'", "incompatible argument to '%s'"),
            (r"passing argument \d+ of '([^']+)' from incompatible pointer type", "incompatible pointer argument to '%s'"),
            (r"'([^']+)' has no member named '([^']+)'", None),
            (r"invalid use of undefined type '([^']+)'", "incomplete type '%s'"),
            (r"storage size of '([^']+)' isn't known", "incomplete type of '%s'"),
            (r"redefinition of '([^']+)'", "redefinition of '%s'"),
            (r"expected .*", None)):
        m = re.search(pat, msg)
        if m:
            if label is None and len(m.groups()) == 2:
                return "no member '%s' in '%s'" % (m.group(2), m.group(1))
            if label is None:
                return 'syntax: %s' % re.sub(r"'[^']*'", "'...'", msg)[:90]
            return label % m.group(1)
    return re.sub(r"\s+", ' ', msg)[:110]


def headers_of(path, dep):
    """Every reference header the compile took from outside ref/include -- std/include, the model's
    own directory, the generated tree -- by its path in the reference, read off the depfile."""
    if not os.path.exists(dep):
        return []
    deps = open(dep).read().replace('\\\n', ' ').split(':', 1)[-1].split()
    hs = set()
    for d in deps:
        d = os.path.normpath(os.path.join(COMPILE_CWD, d))  # ccache's base_dir makes them relative
        if d == os.path.normpath(path) or not d.endswith('.h'):
            continue
        if (d.startswith(STD + os.sep) or d.startswith(GEN + os.sep)) and \
                not os.path.exists(os.path.join(REF_INCLUDE, os.path.basename(d))) and \
                not os.path.exists(os.path.join(REFPORT, 'include', os.path.basename(d))):
            hs.add(rel_std(d))
    return sorted(hs)


def compile_one(args):
    """Compile one reference source to an object, strictly and then leniently.

    Returns a dict: ok, obj, error (first error, classified), error_text, warnings
    {class: [count, first site]}, headers (reference headers from outside ref/include)."""
    path, obj, base_cmd, extra_inc = args
    os.makedirs(os.path.dirname(obj), exist_ok=True)
    dep = obj + '.d'
    inc = []
    for d in extra_inc:
        inc += ['-I', d]
    env = {'NETLAB_OBJCOPY': 'objcopy', 'NETLAB_READELF': 'readelf', 'NETLAB_OBJDUMP': 'objdump'}
    cc = base_cmd[0]
    strict = ['sh', LAUNCHER, 'ccache', cc] + base_cmd[1:] + inc + ['-MD', '-MF', dep, '-c', path, '-o', obj]
    res = {'ok': False, 'obj': obj, 'error': '', 'error_text': '', 'warnings': {}, 'headers': [], 'strict': False}
    rc, out, err = sh(strict, timeout=900, env=env, cwd=COMPILE_CWD)
    text = out + err
    if rc == 0:
        res.update(ok=True, strict=True)
    else:
        # Which classes the bar raised: every [-Werror=x] tag on a diagnostic.
        for line in text.splitlines():
            m = DIAG.match(line)
            if not m or m.group('kind') != 'error':
                continue
            t = WARN_TAG.search(line)
            if t:
                cls = t.group(1).rstrip('=')
                site = '%s:%s' % (os.path.basename(m.group('file')), m.group('line'))
                slot = res['warnings'].setdefault(cls, [0, site])
                slot[0] += 1
        lenient = ['sh', LAUNCHER, 'ccache', cc] + [a for a in base_cmd[1:] if a != '-Werror'] + ['-w'] + inc + \
            ['-MD', '-MF', dep, '-c', path, '-o', obj]
        rc2, out2, err2 = sh(lenient, timeout=900, env=env, cwd=COMPILE_CWD)
        if rc2 == 0:
            res['ok'] = True
        else:
            for line in (out2 + err2).splitlines():
                m = DIAG.match(line)
                if m and m.group('kind') in ('error', 'fatal error'):
                    res['error'] = classify_compile_error(m.group('msg'))
                    res['error_text'] = '%s:%s: %s' % (os.path.basename(m.group('file')), m.group('line'),
                                                       m.group('msg'))
                    break
            else:
                tail = (out2 + err2).strip().splitlines()
                res['error'] = 'compiler failed: ' + (tail[-1][:100] if tail else 'no output')
                res['error_text'] = res['error']
            res['warnings'] = {}
    if res['ok']:
        res['headers'] = headers_of(path, dep)
    return path, res


# ---------------------------------------------------------------------------------------------
# what a failed source would have defined, read off its text, so a symbol only it defines is
# blamed on it ("support file does not compile") rather than reported as defined nowhere

DEF_LINE = re.compile(r'^([A-Za-z_]\w*)\s*\(')


def defined_by_text(path):
    text = strip_comments(open(path, encoding='latin-1').read())
    lines = text.split('\n')
    names = set()
    for i, line in enumerate(lines):
        m = DEF_LINE.match(line)
        if not m or line.rstrip().endswith(';'):
            continue
        # A definition: before the next ';' at depth 0 comes a '{'.
        rest = '\n'.join(lines[i:i + 40])
        depth, j = 0, 0
        for j, ch in enumerate(rest):
            if ch == '(':
                depth += 1
            elif ch == ')':
                depth -= 1
                if depth == 0:
                    break
        tail = rest[j + 1:].lstrip()
        if tail.startswith('{') or re.match(r'^[A-Za-z_][\w\s\*,\[\]]*;', tail):  # K&R-style too
            if tail.startswith('{'):
                names.add(m.group(1))
    return names


_PRO_CREATE = re.compile(r'\bop_pro_create\s*\(\s*("([A-Za-z0-9_]+)"|[^,)]*)')


def created_by_name(path):
    text = strip_comments(open(path, encoding='latin-1').read())
    lit, dyn = set(), 0
    for m in _PRO_CREATE.finditer(text):
        if m.group(2):
            lit.add(m.group(2))
        else:
            dyn += 1
    return lit, dyn


def declaring_header(sym, headers_text):
    """Which header declares `sym`: the first, in name order, with `sym (` outside a comment."""
    pat = re.compile(r'\b%s\s*\(' % re.escape(sym))
    for name in sorted(headers_text):
        if pat.search(headers_text[name]):
            return name
    return None


def read_headers():
    out = {}
    for d in (os.path.join(REFPORT, 'include'), REF_INCLUDE, os.path.join(STD, 'include')):
        if not os.path.isdir(d):
            continue
        for f in os.listdir(d):
            if f.endswith('.h') and f not in out:
                out[f] = strip_comments(open(os.path.join(d, f), encoding='latin-1').read())
    return out


# ---------------------------------------------------------------------------------------------
# the registration file the harness links with, generated per model

def fsm_table(path):
    """(model, states, initial, names) where names[(state index, k)] = (condition, label) for
    the k-th transition of that state, read from the generated macros."""
    model, states, initial = pr_fsm_table.read_table(path)
    text = open(path, encoding='latin-1').read()
    labels = {}
    current = None
    order = collections.defaultdict(int)
    for tok in pr_fsm_table.TOKEN_RE.finditer(text):
        kind = tok.group(1)
        after = text[tok.end():]
        paren = tok.end() + after.index('(') if '(' in after[:40] else None
        args = pr_fsm_table.split_args(text, paren) if paren is not None else []
        if kind.startswith('STATE_EXIT'):
            current = int(args[0])
        elif kind.startswith('STATE_ENTER'):
            current = None
        elif kind in ('CASE_TRANSIT', 'TRANSIT_FORCE', 'TRANSIT_ONLY') and current is not None:
            # CASE_TRANSIT (k, to, label, exec, "cond", "exec", from, to, "tr_N", trace)
            # TRANSIT_FORCE (to, label, exec, "cond", "exec", from, to, "tr_N", trace)
            strs = [a for a in args if a.startswith('"')]
            cond = strs[0].strip('"') if strs else ''
            label = strs[-2].strip('"') if len(strs) >= 2 else ''
            labels[(current, order[current])] = (cond, label)
            order[current] += 1
    return model, states, initial, labels


def c_string(s):
    return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'


def model_settings(prm_path):
    data = open(prm_path, 'rb').read()
    st = prm_attrs.settings(data)
    fail = {'disabled': 'Disabled', 'local only': 'LocalOnly', 'network wide': 'NetworkWide'}
    return {'begsim': bool(st.get('begsim intrpt')), 'endsim': bool(st.get('endsim intrpt')),
            'interval': float(st.get('intrpt interval', -1e100) or -1e100),
            'priority': int(st.get('priority', 0) or 0),
            'super': bool(st.get('super priority', 0)),
            'failure': fail.get(st.get('failure intrpts', 'disabled'), 'Disabled'),
            'recovery': fail.get(st.get('recovery intrpts', 'disabled'), 'Disabled')}


def settings_cpp(st, with_begsim=True):
    """The interrupt settings of a .pr.m as FsmDef assignments."""
    out = []
    if with_begsim:
        out.append('d.intrpts.begsim = %s;' % ('true' if st['begsim'] else 'false'))
        out.append('d.intrpts.endsim = %s;' % ('true' if st['endsim'] else 'false'))
    if st['interval'] > 0:
        out.append('d.intrpts.interval = netlab::SimTime::from_seconds(%r);' % st['interval'])
    if st['priority']:
        out.append('d.intrpts.priority = %d;' % st['priority'])
    if st['super']:
        out.append('d.intrpts.super_priority = true;')
    for k in ('failure', 'recovery'):
        if st[k] != 'Disabled':
            out.append('d.intrpts.%s = netlab::process::FailMode::%s;' % (k, st[k]))
    return out


def model_attrs(prm_path):
    """(scalar AttrDef initialisers as C++, compound-building statements as C++, note)."""
    data = open(prm_path, 'rb').read()
    try:
        attrs = prm_attrs.model_attributes(data)
    except Exception as exc:  # the decoder names what it cannot read
        return [], [], 'attributes not decoded: %s' % str(exc)[:80]
    scalars, compounds, notes = [], [], []
    for a in attrs:
        if 'public' in a:
            notes.append('%s is of public type %s, not declared' % (a['name'], a['public']))
            continue
        if a['type'] == 'compound':
            try:
                rows = prm_attrs.rows(a)
            except Exception as exc:
                notes.append('compound %s not decoded: %s' % (a['name'], str(exc)[:60]))
                continue
            compounds.append(emit_compound(a, rows))
            continue
        kind = prm_attrs.CPP_TYPES.get(a['type'])
        if kind is None:
            notes.append('%s has type %s, not declared' % (a['name'], a['type']))
            continue
        try:
            v = prm_attrs.resolve(a)
        except Exception as exc:
            notes.append('%s default not resolved: %s' % (a['name'], str(exc)[:60]))
            continue
        scalars.append(attr_def(a['name'], kind, v, a.get('units') or '', a.get('symbols') or []))
    return scalars, compounds, '; '.join(notes)


def cxx_value(kind, v):
    if kind == 'Str':
        return 'AttrValue{std::string(%s)}' % c_string('' if v is None else str(v))
    if kind == 'Dbl':
        return 'AttrValue{%s}' % prm_attrs.c_num('Dbl', v)
    return 'AttrValue{std::int64_t{%s}}' % prm_attrs.c_num('Int', v)


def attr_def(name, kind, v, units, symbols):
    syms = ', '.join('{%s, %s}' % (c_string(d), prm_attrs.c_num('Dbl', x)) for d, x in symbols) \
        if kind != 'Str' else ''
    return '{%s, %s, %s, "the .pr.m\'s declared default", {%s}}' % (c_string(name), cxx_value(kind, v),
                                                                   c_string(units), syms)


def emit_compound(a, rows, owner='module', depth=0):
    lines = []
    var = 'c%d' % depth
    if depth == 0:
        lines.append('if (!net.attr_exists(module, %s))' % c_string(a['name']))
    lines.append('{ auto %s = net.add_compound(%s, %s); if (%s) {' % (var, owner, c_string(a['name']), var))
    row_defs = {c['name']: c for c in a['children'][1]['row']}
    for row in rows:
        rv = 'r%d' % depth
        lines.append('  { auto %s = net.add_row(*%s); if (%s) {' % (rv, var, rv))
        for k, v in row.items():
            c = row_defs[k]
            if c['type'] == 'compound':
                lines.append('    ' + emit_compound(c, v, '*' + rv, depth + 1))
            else:
                kind = prm_attrs.CPP_TYPES.get(c['type'], 'Str')
                lines.append('    net.set_attr(*%s, %s, %s);' % (rv, c_string(k), cxx_value(kind, v)))
        lines.append('  } }')
    lines.append('} }')
    return '\n'.join(lines)


def ident(name):
    return re.sub(r'\W', '_', name)


def registration_tu(models, meta):
    """The C++ registration file for one harness: models[0] is the model under test."""
    out = ['// GENERATED by sim/tools/opnet/bulk_import.py for one harness link; not part of the product.',
           '// PROVENANCE: ours; the tables are read off the reference\'s generated files.',
           '#include <cstdint>', '#include <memory>', '#include <string>', '#include <vector>',
           '#include "netlab/process/module.hpp"', '#include "netlab/refport/ref_process.hpp"',
           'namespace netlab::bulk { struct Entry { const refport::RefModel* model; bool reaches_static_state;',
           '  process::KpStatus (*declare)(process::Network&, process::ObjId); };',
           '  const std::vector<Entry>& entries(); }', 'extern "C" {']
    for m in models:
        c = meta[m]['cname']
        out += ['void %s(void);' % c,
                '::VosT_Poolmem_Class_Desc* _op_%s_init(int* init_block_ptr);' % c,
                'void* _op_%s_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);' % c,
                'void _op_%s_terminate(void);' % c, 'void _op_%s_diag(void);' % c,
                'void _op_%s_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);' % c]
    out += ['}', 'namespace {', 'using netlab::process::AttrValue;', 'using netlab::process::FsmDef;']
    for m in models:
        info = meta[m]
        out.append('const FsmDef& table_%s() {' % ident(m))
        out.append('  static const FsmDef def = [] {')
        out.append('    FsmDef d;')
        out.extend('    ' + l for l in info['fsm_cpp'])
        out.extend('    ' + l for l in settings_cpp(info['settings']))
        if info['scalars']:
            out.append('    d.attributes = {')
            out.extend('      %s,' % s for s in info['scalars'])
            out.append('    };')
        out.append('    return d;')
        out.append('  }();')
        out.append('  return def;')
        out.append('}')
        out.append('const netlab::refport::RefModel model_%s{%s, &table_%s(), &%s, &_op_%s_init, &_op_%s_alloc,'
                   ' &_op_%s_terminate, &_op_%s_diag, &_op_%s_svar, %s};'
                   % (ident(m), c_string(m), ident(m), meta[m]['cname'], meta[m]['cname'], meta[m]['cname'],
                      meta[m]['cname'], meta[m]['cname'], meta[m]['cname'],
                      'true' if info['static_state'] else 'false'))
        out.append('netlab::process::KpStatus declare_%s(netlab::process::Network& net, netlab::process::ObjId module) {'
                   % ident(m))
        for c in info['compounds']:
            out.append('  ' + c.replace('\n', '\n  '))
        out.append('  (void)net; (void)module; return {};')
        out.append('}')
    out.append('}  // namespace')
    out.append('const std::vector<netlab::bulk::Entry>& netlab::bulk::entries() {')
    out.append('  static const std::vector<Entry> e{')
    for m in models:
        out.append('    {&model_%s, %s, &declare_%s},' % (ident(m), 'true' if meta[m]['static_state'] else 'false',
                                                     ident(m)))
    out.append('  };')
    out.append('  return e;')
    out.append('}')
    return '\n'.join(out) + '\n'


def fsm_cpp(path, name):
    """(the C identifier the generated file uses, the FsmDef body). The two differ when the
    model's name is not an identifier: 802_15_4_mac is `_02_15_4_mac` in its own C."""
    model, states, initial, labels = fsm_table(path)
    lines = ['d.model = %s;' % c_string(name), 'd.initial = %s;' % c_string(states[initial].name), 'd.states = {']
    for s in states:
        lines.append('  {%s, %s, "e%d", "%s", ""},' % (c_string(s.name), 'true' if s.forced else 'false', s.index,
                                                       '' if s.forced else 'x%d' % s.index))
    lines.append('};')
    lines.append('d.transitions = {')
    for s in states:
        for k, (case, target, expr) in enumerate(s.transitions):
            cond, label = labels.get((s.index, k), ('', ''))
            if expr is None:
                cond = 'default'
            elif not cond or cond == 'default':
                cond = 'c%d_%d' % (s.index, case or 0)
            lines.append('  {%s, %s, %s, "", %s},' % (c_string(s.name), c_string(states[target].name),
                                                    c_string(cond), c_string(label)))
    lines.append('};')
    return model, lines


# ---------------------------------------------------------------------------------------------
# static state, the way sim/tools/opnet/ref_state_audit.py reads it

def static_objects(obj):
    """Mutable objects with static storage in one object file: [(name, section)]."""
    rc, out, _ = sh(['objdump', '-t', obj])
    found = []
    for line in out.splitlines():
        m = re.match(r'^[0-9a-f]+ (.{7}) (\S+)\t([0-9a-f]+) (\S+)$', line)
        if not m:
            continue
        flags, sec, name = m.group(1), m.group(2), m.group(4)
        if 'O' not in flags:
            continue
        if not (sec.startswith('netlab_ref_data') or sec.startswith('netlab_ref_bss') or sec.startswith('.data')
                or sec.startswith('.bss')):
            continue
        if re.match(r'^(__odr_asan_gen_|__asan_|__ubsan_|__sancov_|\.L)', name):
            continue
        found.append((name, sec))
    return found


# ---------------------------------------------------------------------------------------------
# run output

def classify_run(text, rc, timed_out):
    """(passed, causes, facts) from one harness run's stdout+stderr."""
    facts = collections.OrderedDict()
    errors = []
    for line in text.splitlines():
        if line.startswith('BULK '):
            parts = line[5:].split(' ', 1)
            key, val = parts[0], parts[1] if len(parts) > 1 else ''
            if key in ('error', 'driver-error', 'register-refused', 'declarer-refused'):
                errors.append((key, val))
            else:
                facts[key] = val
    causes = []
    if timed_out:
        causes.append(('run', 'hang: no result within %d s of wall time' % RUN_TIMEOUT))
    m = re.search(r'netlab: reference code called (\S+), which this product has no analogue for', text)
    if m:
        causes.append(('run', 'KP refused at run time: %s' % m.group(1)))
    m = re.search(r'ERROR: AddressSanitizer: ([\w-]+)', text)
    if m and not causes:
        frame = ''
        for fm in re.finditer(r'#\d+ 0x[0-9a-f]+ in (\S+) (\S+)', text[m.start():]):
            if '/ref/src/' in fm.group(2) or '/generated-pr/' in fm.group(2) or '/opnet_std/' in fm.group(2) or \
                    'bulk-scratch' in fm.group(2):
                frame = ' in %s' % fm.group(1)
                break
        causes.append(('run', 'ASan %s%s' % (m.group(1), frame)))
    m = re.search(r'^(\S+?):(\d+):\d+: runtime error: (.*)$', text, re.M)
    if m and not causes:
        what = re.sub(r"[-0-9]+", 'N', m.group(3))
        what = re.sub(r"'[^']*'", "'...'", what)[:80]
        causes.append(('run', 'UBSan in %s: %s' % (os.path.basename(m.group(1)), what)))
    if not causes and 'done' not in facts:
        # An abort with a message of the product's own: the last netlab line, or a terminate.
        m = re.search(r"terminate called after throwing an instance of '([^']+)'(?:\s+what\(\):\s*(.*))?", text)
        if m:
            causes.append(('run', 'C++ exception %s: %s' % (m.group(1), (m.group(2) or '').strip()[:90])))
        else:
            lines = [l for l in text.splitlines() if l.startswith('netlab') or 'refused' in l or 'abort' in l.lower()]
            if lines:
                causes.append(('run', 'abort: %s' % normalise(lines[0])))
            else:
                tail = [l for l in text.splitlines() if l.strip() and not l.startswith('BULK ')]
                causes.append(('run', 'died (exit %d): %s' % (rc, normalise(tail[-1]) if tail else 'no output')))
    if not causes and facts.get('sim-ended') == '1':
        causes.append(('run', 'the model ended the simulation: %s'
                       % normalise(re.sub(r'^\d+ ', '', facts.get('end-message', '')))))
    # An end the model asked for is the cause; the driver's complaint that the invocation it ended
    # did not block is its consequence.
    if not causes:
        for key, val in errors:
            if key == 'register-refused':
                causes.append(('run', 'registry refused the name: %s' % normalise(val)))
            elif key == 'driver-error':
                causes.append(('run', 'FSM driver: %s' % normalise(val)))
            else:
                causes.append(('run', 'error reported: %s' % normalise(re.sub(r'^\d+ ', '', val))))
            break
    if not causes and facts.get('run-ok') == '0':
        causes.append(('run', 'run_until failed: %s' % normalise(facts.get('run-error', ''))))
    if not causes and facts.get('root-process') != '1':
        causes.append(('run', 'no root process was created'))
    if not causes and facts.get('invocations') == '0':
        causes.append(('run', 'never invoked in 10 ms alone (no begsim interrupt, nothing else interrupts it)'))
    if not causes and facts.get('state-forced') == '1':
        causes.append(('run', 'left in a forced state'))
    leaks = re.search(r'SUMMARY: AddressSanitizer: (\d+) byte\(s\) leaked in (\d+) allocation', text)
    if leaks:
        facts['leaks'] = '%s bytes in %s allocations' % (leaks.group(1), leaks.group(2))
    return (not causes), causes, facts


def normalise(s):
    s = re.sub(r'0x[0-9a-fA-F]+', '0x...', s)
    s = re.sub(r'\b\d{3,}\b', 'N', s)
    s = re.sub(r'\s+', ' ', s).strip()
    return s[:150]


# ---------------------------------------------------------------------------------------------
# the in-node stage

# What stops a model in its node, by whom (harness_node.hpp, charge()): its own module, a
# neighbour's model, or a stand-in for a model nothing registers, refusing by name.
NODE_BY = ('own', 'neighbour', 'neighbour-refusal')
CRASH_CAUSE = re.compile(r'^(hang|KP refused|ASan|UBSan|C\+\+ exception|abort|died)')


def node_devices(directory=DEVICE_DIR):
    """{model: [node model dict, ...]}: every device document of the library that names the model,
    fewest modules first, then by name -- the order the in-node stage tries them in."""
    by_model = collections.defaultdict(list)
    header = None
    for f in sorted(os.listdir(directory)):
        if not f.endswith('.json'):
            continue
        doc = json.load(open(os.path.join(directory, f), encoding='utf-8'))
        if header is None:
            header = {k: doc[k] for k in ('format_major', 'format_minor')}
        for nm in doc.get('node_models', []):
            for name in sorted(set(m.get('process_model', '') for m in nm.get('modules', []))):
                if name:
                    by_model[name].append(nm)
    for name in by_model:
        by_model[name].sort(key=lambda nm: (len(nm.get('modules', [])), nm['name']))
    node_devices.header = header or {'format_major': 1, 'format_minor': 5}
    return by_model


def write_node_document(path, model, devices):
    doc = dict(node_devices.header)
    doc.update({'name': 'bulk_node_%s' % model,
                'description': 'The devices of the library that name %s, fewest modules first '
                               '(written by sim/tools/opnet/bulk_import.py measure for its in-node stage).' % model,
                'node_models': devices})
    with open(path, 'w', encoding='utf-8') as fh:
        json.dump(doc, fh, sort_keys=True)


def classify_node(text, rc, timed_out):
    """The in-node run's facts, all under `node-`, from the harness's `node` report: the device,
    the stand-ins, and either a pass or the first stop with who it is charged to."""
    facts, errors, ends, standins, skipped = {}, [], [], [], []
    for line in text.splitlines():
        if not line.startswith('BULK '):
            continue
        key, _s, val = line[5:].partition(' ')
        lists = {'node-error': errors, 'node-end': ends, 'node-standin': standins, 'node-skipped': skipped}
        if key in lists:
            lists[key].append(val)
        else:
            facts[key] = val
    out = collections.OrderedDict()
    if 'node-device' in facts:
        name, _s, size = facts['node-device'].partition(' ')
        out['node-device'] = name
        out['node-device-modules'] = size
    if standins:
        out['node-standins'] = ' '.join(sorted(set(v.split(' ', 1)[1] for v in standins if ' ' in v)))
    if skipped:
        out['node-skipped'] = '%d; first: %s' % (len(skipped), normalise(skipped[0]))

    def stop(stage, cause, by='-'):
        out['node-stage'] = stage
        out['node-cause'] = cause
        out['node-by'] = by
        return out

    crash = [c for _s, c in classify_run(text, rc, timed_out)[1] if CRASH_CAUSE.match(c)]
    if crash:
        return stop('run', crash[0], 'unattributed')
    if 'node-document-refused' in facts:
        return stop('build', 'the device document was refused: %s' % normalise(facts['node-document-refused']))
    if 'node-no-device' in facts:
        why = facts['node-no-device'] + ('; first: %s' % normalise(skipped[0]) if skipped else '')
        return stop('no-device', why)
    if 'node-build-failed' in facts:
        return stop('build', normalise(facts['node-build-failed']))
    stops = []
    for kind, lines in (('error reported', errors), ('ended the simulation', ends)):
        for v in lines:
            parts = v.split(' ', 4)
            if len(parts) < 5:
                continue
            t, by, module, model, msg = parts
            stops.append((int(t) if t.isdigit() else 0, 0 if kind == 'error reported' else 1, by, module, model,
                          '%s: %s' % (kind, normalise(msg))))
    if stops:
        stops.sort()
        _t, _k, by, module, model, cause = stops[0]
        return stop('run', cause, '%s %s (%s)' % (by, module, model))
    if facts.get('run-ok') == '0':
        return stop('run', 'run_until failed: %s' % normalise(facts.get('run-error', '')), 'unattributed')
    prefixes = [''] + sorted(set(k.split('-', 1)[0] + '-' for k in facts if re.match(r'm\d+-', k)))
    for pre in prefixes:
        if facts.get(pre + 'root-process') != '1':
            return stop('run', 'no root process was created', 'own')
        if facts.get(pre + 'invocations') == '0':
            return stop('run', 'never invoked in 10 ms in its node', 'own')
        if facts.get(pre + 'state-forced') == '1':
            return stop('run', 'left in a forced state', 'own')
        for k, v in facts.items():
            if k == pre + 'driver-error':
                return stop('run', 'FSM driver: %s' % normalise(v), 'own')
    out['node-stage'] = 'pass'
    return out


# ---------------------------------------------------------------------------------------------
# measure

def measure(args):
    product = Product(args.build)
    scratch = os.path.abspath(args.scratch)
    os.makedirs(scratch, exist_ok=True)
    uni = universe()
    in_refport = refport_models()
    registry = read_registry(args.build)
    in_archive = bulk_landed_files()
    landed_before = set(bulk_names_in(LANDED_CPP))
    # A model this tool landed is in the registry because it landed; it is not native.
    registry_native = registry - landed_before
    only = set(w for w in (args.only or '').split(',') if w)

    candidates = sorted(m for m in uni if m not in in_refport and (not only or m in only))
    # The harness first: it is ours, and a fault in it must not cost the compile of 700 files.
    hobj = os.path.join(scratch, 'harness_main.o')
    rc, out, err = sh(['ccache'] + product.cxx_cmd + ['-c', HARNESS, '-o', hobj], timeout=900)
    if rc != 0:
        raise SystemExit('bulk_import: the harness does not compile:\n' + (out + err)[-4000:])
    print('bulk_import: %d process models, %d in refport, %d candidates' % (len(uni), len(in_refport),
                                                                          len(candidates)), flush=True)

    # Every reference source compiles once, as refport would compile it. The .ex.c are the
    # support files a closure may need; every candidate .pr.c is compiled as well, because a
    # model may need another model's function block or create it by name.
    sources = [p for p in port_gap.find_sources(STD) if p.endswith('.ex.c')]
    pr_sources = [uni[m]['src'] for m in sorted(uni) if uni[m]['src'] and m not in in_refport]
    work = []
    for p in sources + pr_sources:
        rel = rel_std(p).replace('generated:', '_generated/')
        beside = os.path.join(STD, os.path.dirname(rel_std(p).replace('generated:', '')))
        extra = [os.path.dirname(p), beside, os.path.join(STD, 'include')]
        cmd = product.c_cmd
        if rel_std(p) in ZERO_INIT and not args.no_zero_init:
            cmd = cmd + [ZERO_INIT_FLAG]
        work.append((p, os.path.join(scratch, 'obj', rel + '.o'), cmd, extra))
    compiled = {}
    # ccache does not keep a FAILED compile, and a strict failure is followed by a lenient one, so
    # a re-run would compile a third of the corpus again; the verdicts are kept here instead, keyed
    # by the source's bytes, the headers' state and the exact command.
    cache_path = os.path.join(scratch, 'compile-verdicts.json')
    cache = json.load(open(cache_path)) if os.path.exists(cache_path) else {}
    inc_stamp = hashlib.sha256(''.join(sorted(
        '%s %d' % (os.path.join(d, f), os.path.getmtime(os.path.join(d, f)))
        for d in (os.path.join(REFPORT, 'include'), REF_INCLUDE) for f in os.listdir(d))).encode()).hexdigest()

    def key_of(w):
        return hashlib.sha256((sha256(w[0]) + inc_stamp + json.dumps(w[2]) + json.dumps(w[3]) + w[1]).encode()).hexdigest()

    todo = []
    for w in work:
        hit = cache.get(key_of(w))
        if hit and (not hit['ok'] or os.path.exists(hit['obj'])):
            compiled[w[0]] = hit
        else:
            todo.append(w)
    print('  %d compile verdicts reused, %d to compile' % (len(compiled), len(todo)), flush=True)
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for n, (path, res) in enumerate(pool.map(compile_one, todo), 1):
            compiled[path] = res
            if n % 50 == 0:
                print('  compiled %d of %d' % (n, len(todo)), flush=True)
    for w in work:
        cache[key_of(w)] = compiled[w[0]]
    for path, res in compiled.items():  # not cached: the reading is the script's, not the compiler's
        if res['ok']:
            res['headers'] = headers_of(path, res['obj'] + '.d')
    with open(cache_path, 'w') as fh:
        json.dump(cache, fh)
    print('  %d of %d compile (%d of them only with -w)' % (
        sum(1 for r in compiled.values() if r['ok']), len(compiled),
        sum(1 for r in compiled.values() if r['ok'] and not r['strict'])), flush=True)

    defines, needs, definers = {}, {}, collections.defaultdict(list)
    for path in sorted(compiled):
        r = compiled[path]
        if not r['ok']:
            continue
        d, u = nm_symbols(r['obj'])
        defines[path], needs[path] = d, u
        for name in d:
            definers[name].append(path)
    for path in sorted(compiled):
        if os.path.basename(path) in REFUSED_FILES and compiled[path]['ok']:
            for name in defines.pop(path, ()):
                REFUSED_SUPPORT[name] = (os.path.basename(path), REFUSED_FILES[os.path.basename(path)])
                definers[name] = [p for p in definers[name] if p != path]
                if not definers[name]:
                    del definers[name]
    # What the archive carries only because this tool landed it is followed to its reference file
    # like any other definition, so a re-measurement on a tree with the landing records the same
    # closure; the harness then links the archive's copy, not the file (in_archive, below).
    landed_syms = set()
    for path, d in defines.items():
        if os.path.basename(path) in in_archive:
            landed_syms |= set(d)
    text_definers = collections.defaultdict(list)
    for path in sorted(compiled):
        if not compiled[path]['ok']:
            for name in defined_by_text(path):
                text_definers[name].append(path)
    headers_text = read_headers()
    children, dynamic = {}, {}
    for path in compiled:
        children[path], dynamic[path] = created_by_name(path)
    src_of = {m: uni[m]['src'] for m in uni if uni[m]['src']}
    model_of = {v: k for k, v in src_of.items()}
    parents = collections.defaultdict(set)  # model -> the models whose C creates it by name
    for path, names in children.items():
        if path in model_of:
            for n in names:
                parents[n].add(model_of[path])

    results = {}

    def closure(model):
        """(files, blockers, child models) for one model's link."""
        start = src_of[model]
        seen, files, blockers, kids = {start}, [], collections.OrderedDict(), [model]
        foreign = collections.OrderedDict()  # archive outside REFPORT_LINKS -> symbols
        stack = [start]
        while stack:
            cur = stack.pop()
            for child in sorted(children.get(cur, ())):
                if child in registry_native or child in in_refport:
                    continue
                cp = src_of.get(child)
                if cp is None:
                    blockers['child model has no C: %s' % child] = uni.get(child, {}).get('note', 'no such model')
                    continue
                if not compiled[cp]['ok']:
                    blockers['child model %s does not compile: %s' % (child, compiled[cp]['error'])] = \
                        compiled[cp]['error_text']
                    continue
                if child not in kids:
                    kids.append(child)
                if cp not in seen:
                    seen.add(cp)
                    files.append(cp)
                    stack.append(cp)
            for name in sorted(needs.get(cur, ())):
                if name in product.symbols and product.owner.get(name) not in REFPORT_LINKS:
                    foreign.setdefault(product.owner[name], []).append(name)
                if (name in product.symbols and name not in landed_syms) or name in product.host or \
                        name in defines.get(cur, ()) or \
                        name in LINKER_SYMBOLS or name.startswith(RUNTIME_PREFIXES):
                    continue
                where = definers.get(name)
                failed = text_definers.get(name)
                cyc = [f for f in (where or failed or []) if os.path.basename(f) in IP_SUPPORT_CYCLE]
                if cyc:
                    # One cause for the whole cycle, and it is not followed: what is behind it is
                    # the cycle's own blockers, not this model's (sim/tools/opnet/README.md).
                    prev = blockers.get(IP_CYCLE_CAUSE, '').split()
                    blockers[IP_CYCLE_CAUSE] = ' '.join(prev + [name] if name not in prev else prev)
                    continue
                if where:
                    target = where[0]
                    if target not in seen:
                        seen.add(target)
                        files.append(target)
                        stack.append(target)
                    continue
                refused = REFUSED_SUPPORT.get(name)
                if refused:
                    blockers['support file refport refuses: %s' % refused[0]] = '%s (needed for %s)' % (
                        refused[1], name)
                    continue
                if failed:
                    f = failed[0]
                    blockers['support file does not compile: %s' % rel_std(f)] = '%s (needed for %s)' % (
                        compiled[f]['error_text'], name)
                    continue
                if name.startswith(KP_PREFIXES):
                    blockers['KP missing from the shim: %s' % name] = 'declared in %s' % (
                        declaring_header(name, headers_text) or 'no header')
                    continue
                h = declaring_header(name, headers_text)
                key = ('defined nowhere, declared in %s' % h) if h else ('defined and declared nowhere: %s' % name)
                prev = blockers.get(key, '').split()
                blockers[key] = ' '.join(prev + [name] if name not in prev else prev)
        closure.foreign = foreign
        return files, blockers, kids

    # The audit's reading of which ref/src objects are network state, so a closure that reaches
    # one through refport is known to.
    for model in candidates:
        e = uni[model]
        row = {'model': model, 'prm': e['prm'], 'kind': e['kind'],
               'src': rel_std(e['src']) if e['src'] else '', 'stage': '', 'causes': [], 'facts': {},
               'warnings': {}, 'headers': [], 'support': [], 'children': [], 'native': model in registry_native,
               'dynamic': 0}
        results[model] = row
        if parents.get(model):
            row['facts']['created-by'] = ' '.join(sorted(parents[model]))
        if not e['src']:
            row['stage'] = 'source'
            row['causes'] = [('no C: %s' % first_clause(e['note']), e['note'])]
            continue
        c = compiled[e['src']]
        row['warnings'] = c['warnings']
        row['headers'] = c['headers']
        if not c['ok']:
            row['stage'] = 'compile'
            row['causes'] = [('compile: %s' % c['error'], c['error_text'])]
            named, present = named_data_files([e['src']])
            if named:
                row['facts']['data-files-named'] = ' '.join(named)
            if present:
                row['facts']['data-files-present'] = ' '.join(present)
            continue
        files, blockers, kids = closure(model)
        named, present = named_data_files([e['src']] + files)
        if named:
            row['facts']['data-files-named'] = ' '.join(named)
        if present:
            row['facts']['data-files-present'] = ' '.join(present)
        foreign = closure.foreign
        row['support'] = [rel_std(f) for f in files if not f.endswith('.pr.c')]
        row['children'] = kids[1:]
        # A process model's .pr.c the link took in for a symbol, not as a child the model creates:
        # tpal_aal5_if_v2 needs TpalC_Aal5_UL_Handle_Name, which only tpal_intf_aal5_v2.pr.c:42
        # defines. `support` leaves every .pr.c out, so `land` must know of these to refuse.
        kid_src = set(src_of[k] for k in kids)
        providers = sorted(rel_std(f) for f in files if f.endswith('.pr.c') and f not in kid_src)
        if providers:
            row['facts']['pr-providers'] = ' '.join(providers)
        row['dynamic'] = sum(dynamic.get(f, 0) for f in [e['src']] + files)
        for f in files:
            for cls, (n, site) in compiled[f]['warnings'].items():
                slot = row['warnings'].setdefault(cls, [0, site])
                slot[0] += n
            row['headers'] = sorted(set(row['headers']) | set(compiled[f]['headers']))
        try:
            fsm = {}
            for k in kids:
                fsm[k] = fsm_cpp(src_of[k], k)
        except pr_fsm_table.Unreadable as exc:
            row['stage'] = 'link'
            row['causes'] = [('state table unreadable: %s' % exc, rel_std(e['src']))]
            continue
        if blockers:
            row['stage'] = 'link'
            row['causes'] = list(blockers.items())
            continue
        # Link the harness.
        meta = {}
        statics = []
        for k in kids:
            prm = os.path.join(STD, uni[k]['prm'])
            scalars, compounds, note = model_attrs(prm)
            meta[k] = {'cname': fsm[k][0], 'fsm_cpp': fsm[k][1], 'settings': model_settings(prm), 'scalars': scalars,
                       'compounds': compounds, 'static_state': False}
            if note:
                row['facts']['attrs-%s' % k] = note
        for f in [e['src']] + files:
            for name, sec in static_objects(compiled[f]['obj']):
                statics.append('%s:%s' % (os.path.basename(f), name))
        row['facts']['statics'] = str(len(statics))
        if statics:
            row['facts']['static-objects'] = ' '.join(statics[:12]) + (' ...' if len(statics) > 12 else '')
        reaches = bool(statics)
        for k in kids:
            meta[k]['static_state'] = reaches
        mdir = os.path.join(scratch, 'h', model)
        os.makedirs(mdir, exist_ok=True)
        reg_cpp = os.path.join(mdir, 'reg.cpp')
        with open(reg_cpp, 'w') as fh:
            fh.write(registration_tu(kids, meta))
        results[model]['_link'] = (mdir, reg_cpp, [compiled[f]['obj'] for f in [e['src']] + files
                                                   if os.path.basename(f) not in in_archive])
        results[model]['_foreign'] = dict(foreign)


    def link_and_run(model):
        row = results[model]
        mdir, reg_cpp, objs = row.pop('_link')
        robj = os.path.join(mdir, 'reg.o')
        rc, out, err = sh(['ccache'] + product.cxx_cmd + ['-c', reg_cpp, '-o', robj], timeout=900)
        if rc != 0:
            first = next((l for l in (out + err).splitlines() if ': error: ' in l), (out + err)[-300:])
            row['stage'] = 'link'
            row['causes'] = [('registration file does not compile: %s' % normalise(first.split(': error: ')[-1]),
                              first)]
            return model
        exe = os.path.join(mdir, 'harness')
        # objects first, then the product's own link line (its flags and its archives)
        lc = [product.cxx_cmd[0], '-o', exe, '-Wl,--compress-debug-sections=zlib', hobj, robj] + objs + \
            product.link_cmd
        rc, out, err = sh(lc, timeout=900)
        if rc != 0:
            und = sorted(set(re.findall(r"undefined reference to `([^']+)'", out + err)))
            dup = sorted(set(re.findall(r"multiple definition of `([^']+)'", out + err)))
            causes = []
            for s in dup:
                causes.append(('duplicate definition: %s' % s, 'the product and the closure both define it'))
            for s in und:
                if s.startswith(KP_PREFIXES):
                    causes.append(('KP missing from the shim: %s' % s, 'found by the linker'))
                else:
                    causes.append(('undefined at link: %s' % s, 'found by the linker'))
            if not causes:
                tail = [l for l in (out + err).splitlines() if l.strip()]
                causes.append(('link failed: %s' % normalise(tail[-1] if tail else '?'), (out + err)[-500:]))
            row['stage'] = 'link'
            row['causes'] = causes
            return model
        try:
            run_harness(model, row, mdir, exe)
            return run_node(model, row, mdir, exe)
        finally:
            # 0.7 GB apiece with its debug information: 93 of them would fill the disk. --keep-harness
            # keeps it, for a run of a few models (sim/tools/opnet/bulk/det_sweep.py).
            if os.path.exists(exe) and not args.keep_harness:
                os.remove(exe)

    def run_harness(model, row, mdir, exe):
        env = {'ASAN_OPTIONS': 'detect_leaks=1:allocator_may_return_null=1',
               'UBSAN_OPTIONS': 'print_stacktrace=1'}
        # The run alone is traced for the files it tries to open: the reference library was
        # exported as .c/.m/.h only, so a data file it reads (.gdf through op_prg_gdf_read, .ets,
        # tables) is absent here, and the model takes its file-not-found path. strace and
        # LeakSanitizer both need ptrace, so the leak count is taken from the determinism run.
        trace = os.path.join(mdir, 'files.trace')
        cmd = [exe, 'run']
        if STRACE:
            cmd = [STRACE, '-f', '-qq', '-e', 'trace=open,openat,stat,newfstatat,access,faccessat,faccessat2',
                   '-o', trace] + cmd
        renv = dict(env, ASAN_OPTIONS='detect_leaks=0:allocator_may_return_null=1')
        try:
            rc, out, err = sh(cmd, timeout=RUN_TIMEOUT, env=renv, cwd=mdir)
            timed = False
        except subprocess.TimeoutExpired as exc:
            out, err, rc, timed = (exc.stdout or b'').decode('latin-1') if isinstance(exc.stdout, bytes) else (exc.stdout or ''), '', -1, True
        with open(os.path.join(mdir, 'run.log'), 'w') as fh:
            fh.write(out + '\n--- stderr ---\n' + err)
        ok, causes, facts = classify_run(out + '\n' + err, rc, timed)
        row['facts'].update(facts)
        missing = missing_data_files(trace)
        if missing:
            row['facts']['data-files-missing'] = ' '.join(missing)
            symptom = causes[0][1] if causes else 'with it missing, the model still reached its wait'
            row['stage'] = 'run'
            # In the tree in use or not: present, the product does not yet wire it (the KP opens
            # a name as given, where the reference searches its model directories).
            row['causes'] = [(('reference data file present, not yet wired: %s' if data_file_present(f)
                               else 'missing reference data file: %s') % f,
                              'opened from the run directory and not there; then: %s' % symptom)
                             for f in missing]
            return model
        if not ok:
            row['stage'] = 'run'
            row['causes'] = [(c, '') for _s, c in causes]
            return model
        try:
            rc, out, err = sh([exe, 'det'], timeout=2 * RUN_TIMEOUT, env=env, cwd=mdir)
            timed = False
        except subprocess.TimeoutExpired:
            out, err, rc, timed = '', '', -1, True
        with open(os.path.join(mdir, 'det.log'), 'w') as fh:
            fh.write(out + '\n--- stderr ---\n' + err)
        lk = re.search(r'SUMMARY: AddressSanitizer: (\d+) byte\(s\) leaked in (\d+) allocation', out + err)
        if lk:
            row['facts']['leaks'] = '%s bytes in %s allocations, two instances' % (lk.group(1), lk.group(2))
        dfacts = {}
        for line in out.splitlines():
            if line.startswith('BULK '):
                k, _s, v = line[5:].partition(' ')
                dfacts[k] = v
        if timed or dfacts.get('det-identical') != '1':
            okd, dcauses, _f = classify_run(out + '\n' + err, rc, timed)
            row['stage'] = 'det'
            if dfacts.get('det-identical') == '0':
                row['causes'] = [('digest differs between 1 and 2 threads', '%s / %s' % (
                    dfacts.get('det-first-diff-1', ''), dfacts.get('det-first-diff-2', '')))]
            else:
                row['causes'] = [('two-partition run: %s' % c, '') for _s, c in dcauses] or \
                    [('two-partition run did not finish', '')]
            return model
        row['facts']['det'] = '%s; %s' % (dfacts.get('det-partitions', ''), dfacts.get('det-digest-1', ''))
        foreign = row.pop('_foreign', {})
        if foreign:
            row['stage'] = 'land'
            row['causes'] = [('needs a product module refport does not link: %s' % a[:-2].replace('lib', '', 1),
                              ' '.join(sorted(set(v))[:8])) for a, v in sorted(foreign.items())]
            return model
        row['stage'] = 'pass'
        row['causes'] = []
        return model

    devices_of = node_devices()

    def run_node(model, row, mdir, exe):
        """The in-node stage (sim/tools/opnet/bulk/harness_node.hpp): the model in the smallest
        device of the library that names it and can be built, its facts under `node-`. Run for
        every model that linked, whatever the alone stages found; a model the product already
        registers under its name completes nothing and is not run."""
        if row['native']:
            return model
        devs = devices_of.get(model, [])
        if not devs:
            row['facts'].update({'node-stage': 'no-device', 'node-cause': 'no device names it', 'node-by': '-'})
            return model
        doc = os.path.join(mdir, 'node-devices.json')
        write_node_document(doc, model, devs)
        env = {'ASAN_OPTIONS': 'detect_leaks=0:allocator_may_return_null=1', 'UBSAN_OPTIONS': 'print_stacktrace=1'}
        try:
            rc, out, err = sh([exe, 'node', doc], timeout=RUN_TIMEOUT, env=env, cwd=mdir)
            timed = False
        except subprocess.TimeoutExpired as exc:
            out = (exc.stdout or b'').decode('latin-1') if isinstance(exc.stdout, bytes) else (exc.stdout or '')
            err, rc, timed = '', -1, True
        with open(os.path.join(mdir, 'node.log'), 'w') as fh:
            fh.write(out + '\n--- stderr ---\n' + err)
        facts = classify_node(out + '\n' + err, rc, timed)
        row['facts'].update(facts)
        if facts.get('node-stage') != 'pass':
            return model
        try:
            rc, out, err = sh([exe, 'node-det', doc], timeout=2 * RUN_TIMEOUT, env=env, cwd=mdir)
            timed = False
        except subprocess.TimeoutExpired:
            out, err, rc, timed = '', '', -1, True
        with open(os.path.join(mdir, 'node-det.log'), 'w') as fh:
            fh.write(out + '\n--- stderr ---\n' + err)
        dfacts = {}
        for line in out.splitlines():
            if line.startswith('BULK '):
                k, _s, v = line[5:].partition(' ')
                dfacts[k] = v
        if timed or dfacts.get('det-identical') != '1':
            row['facts'].update({'node-stage': 'det', 'node-by': '-', 'node-cause': (
                'digest differs between 1 and 2 threads: %s / %s' % (
                    normalise(dfacts.get('det-first-diff-1', '')), normalise(dfacts.get('det-first-diff-2', '')))
                if dfacts.get('det-identical') == '0' else 'the two-copy run did not finish')})
            return model
        row['facts']['node-det'] = '%s; %s' % (dfacts.get('det-partitions', ''), dfacts.get('det-digest-1', ''))
        return model

    pending = [m for m in candidates if '_link' in results[m]]
    print('  linking and running %d models' % len(pending), flush=True)
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.link_jobs or max(1, args.jobs // 2)) as pool:
        for n, _m in enumerate(pool.map(link_and_run, pending), 1):
            if n % 20 == 0:
                print('  ran %d of %d' % (n, len(pending)), flush=True)

    if only and os.path.exists(DATA):
        # A subset re-measured: every other row is kept as the last full measurement wrote it.
        _meta, old = read_data()
        for m, r in old.items():
            if m not in results:
                r['src'] = r.pop('source')
                results[m] = r
    # support files: per file, the strict-bar classes, so landing can name what each needs
    support_rows = {}
    for row in results.values():
        for f in row['support']:
            p = os.path.join(STD, f) if not f.startswith('generated:') else os.path.join(GEN, f[10:])
            support_rows[f] = compiled[p]['warnings']
    write_data(results, registry_native, in_refport, product, support_rows)
    return 0


def first_clause(note):
    m = re.search(r'op_mko says "([^";]*)', note)
    return 'op_mko wrote nothing (%s)' % m.group(1) if m else note[:80]


def read_registry(build):
    exe = os.path.join(os.path.abspath(build), 'modules', 'model', 'netlab_device_coverage_tests')
    rc, out, err = sh([exe, "the census against the product's own registry"], timeout=600)
    m = re.search(r'^\s*registry: (.*)$', out, re.M)
    if not m:
        raise SystemExit('bulk_import: %s printed no registry line' % exe)
    return set(m.group(1).split())


def tool_versions(product):
    rc, out, _ = sh([product.compiler, '--version'])
    return out.splitlines()[0] if out else product.compiler


def write_data(results, registry, in_refport, product, support_rows):
    rc, commit, _ = sh(['git', '-C', SIM, 'rev-parse', '--short=8', 'HEAD'])
    rc, dirty, _ = sh(['git', '-C', SIM, 'status', '--porcelain', '--untracked-files=no'])
    lines = ['# GENERATED by sim/tools/opnet/bulk_import.py measure: the bulk import census, one row per model.',
             '# PROVENANCE: ours. A measurement of the reference\'s C against this tree; see the script.',
             '# measured %s on %s%s, %s, build type Debug with ASan and UBSan'
             % (datetime.date.today().isoformat(), commit.strip(), ' (with uncommitted changes)' if dirty.strip() else '',
                tool_versions(product)),
             '# reference tree %s' % STD.replace(os.path.expanduser('~'), '~'),
             '# refport %s' % ' '.join(sorted(in_refport)),
             '# the registry it was measured against, less the models this tool had already landed:',
             '# registry %s' % ' '.join(sorted(registry))]
    for f in sorted(support_rows):
        if support_rows[f]:
            lines.append('# support %s\t%s' % (f, json.dumps(support_rows[f], sort_keys=True)))
    lines.append('\t'.join(('model', 'kind', 'source', 'prm', 'stage', 'native', 'causes', 'warnings', 'headers',
                            'support', 'children', 'facts', 'excluded')))
    for m in sorted(results):
        r = results[m]
        lines.append('\t'.join((
            m, r['kind'], r['src'], r['prm'], r['stage'], 'yes' if r['native'] else 'no',
            json.dumps([[k, v] for k, v in r['causes']]),
            json.dumps(r['warnings'], sort_keys=True), ' '.join(r['headers']) or '-',
            ' '.join(r['support']) or '-', ' '.join(r['children']) or '-',
            json.dumps(r['facts'], sort_keys=True), exclusion(m) or '-')))
    with open(DATA, 'w') as fh:
        fh.write('\n'.join(lines) + '\n')
    print('bulk_import: wrote %s' % os.path.relpath(DATA, SIM))


# ---------------------------------------------------------------------------------------------
# render

def read_data(path=None):
    path = path or DATA
    meta = {'support': {}}
    rows = {}
    header = None
    with open(path, encoding='utf-8') as fh:
        for line in fh:
            line = line.rstrip('\n')
            if line.startswith('# measured '):
                meta['measured'] = line[len('# measured '):]
            elif line.startswith('# reference tree '):
                meta['tree'] = line[len('# reference tree '):]
            elif line.startswith('# refport '):
                meta['refport'] = set(line[len('# refport '):].split())
            elif line.startswith('# registry '):
                meta['registry'] = set(line[len('# registry '):].split())
            elif line.startswith('# support '):
                f, _t, js = line[len('# support '):].partition('\t')
                meta['support'][f] = json.loads(js)
            elif line.startswith('#'):
                continue
            elif header is None:
                header = line.split('\t')
            else:
                r = dict(zip(header, line.split('\t')))
                r['causes'] = [tuple(c) for c in json.loads(r['causes'])]
                r['warnings'] = json.loads(r['warnings'])
                r['facts'] = json.loads(r['facts'])
                for k in ('headers', 'support', 'children'):
                    r[k] = [] if r[k] == '-' else r[k].split()
                r['native'] = r['native'] == 'yes'
                r['excluded'] = exclusion(r['model'])
                rows[r['model']] = r
    return meta, rows


def read_index(path=INDEX):
    devices = {}
    with open(path, encoding='utf-8') as fh:
        header = fh.readline().lstrip('#').rstrip('\n').split('\t')
        col = header.index('process_models')
        tx, rx = header.index('transmitters'), header.index('receivers')
        for line in fh:
            row = line.rstrip('\n').split('\t')
            row += [''] * (col + 1 - len(row))
            devices[row[0]] = (frozenset(m for m in row[col].replace(',', ' ').split() if m),
                               int(row[tx]) + int(row[rx]))
    return devices


def bulk_names_in(path):
    if not os.path.exists(path):
        return []
    return re.findall(r'^NETLAB_BULK_MODEL\(\w+, "([^"]+)", \w+\);', open(path).read(), re.M)


def landed_models(meta, rows):
    """What this branch lands: every model that passes and whose name the product does not
    already hold. Read from the generated registration file, so the document cannot claim a model
    landed that the product does not register."""
    path = os.path.join(REFPORT, 'src', 'refport_bulk_models.cpp')
    if not os.path.exists(path):
        return set()
    return set(re.findall(r'^NETLAB_BULK_MODEL\(\w+, "([^"]+)", \w+\);', open(path).read(), re.M))


def complete(devices, registry):
    return set(d for d, (ms, _t) in devices.items() if ms <= registry)


def rank_causes(rows, devices, after):
    """Per cause: the models whose first failing stage includes it, the ones it is the only cause
    of, and the devices those would complete on top of `after` (the registry with this landing)."""
    d1_after = complete(devices, after)
    by_cause = collections.defaultdict(list)
    for m, r in rows.items():
        for key, _detail in r['causes']:
            by_cause[key].append(m)
    cause_rows = []
    for key, models in by_cause.items():
        freed = sorted(m for m in models if len(rows[m]['causes']) == 1 and not rows[m]['native'])
        gained = complete(devices, after | set(freed)) - d1_after
        touched = set(d for d, (ms, _t) in devices.items() if ms & set(models))
        cause_rows.append((len(gained), len(freed), len(models), len(touched), key, sorted(models), sorted(gained)))
    cause_rows.sort(key=lambda r: (-r[0], -r[1], -r[2], -r[3], r[4]))
    return cause_rows


# A cause that names something the first export did not carry: what the full export can change.
ABSENT_CAUSE = re.compile(r'^(defined nowhere|defined and declared nowhere|child model has no C|no C|'
                          r'missing reference data file|compile: missing header)')


def render_full_export(meta, rows, fmeta, frows, devices, after):
    """The before/after view: the first export's measurement against the full export's."""
    out = []
    w = out.append
    w('## Against the full export of the reference tree')
    w('')
    w('The same measurement, made again with `NETLAB_OPNET_STD` at the full export of `models/std`')
    w('(`sim/tools/opnet/bulk_import_full_export.tsv`), which carries the reference\'s data files and the')
    w('`.c` the first export lacked. Above: %s, against `%s`. Here: %s, against `%s`.'
      % (meta.get('measured', '?'), meta.get('tree', '~/opnet_std/std'), fmeta.get('measured', '?'),
         fmeta.get('tree', '?')))
    w('')
    w('| first failing stage | first export | full export |')
    w('|---|---|---|')
    sb = collections.Counter(r['stage'] for r in rows.values())
    sa = collections.Counter(r['stage'] for m, r in frows.items())
    for st in STAGES:
        w('| %s | %d | %d |' % (st, sb.get(st, 0), sa.get(st, 0)))
    w('| candidates | %d | %d |' % (len(rows), len(frows)))
    w('')
    moved = collections.defaultdict(list)
    for m, r in sorted(rows.items()):
        hits = [k for k, _d in r['causes'] if ABSENT_CAUSE.match(k)]
        if not hits and r['stage'] != 'source':
            continue
        b = hits[0] if hits else (r['causes'][0][0] if r['causes'] else r['stage'])
        fr = frows.get(m)
        a = (fr['causes'][0][0] if fr['causes'] else 'passes') if fr else 'not a candidate'
        moved[b].append((m, a))
    w('Every model with a cause in the first export that names something it did not carry (no C, a')
    w('symbol defined nowhere, a missing data file), by the first such cause, and its first cause')
    w('against the full export:')
    w('')
    w('| first export | models | full export, by model |')
    w('|---|---|---|')
    for b in sorted(moved, key=lambda k: (-len(moved[k]), k)):
        w('| %s | %d | %s |' % (md(b), len(moved[b]), '; '.join('`%s`: %s' % (m, md(a)) for m, a in moved[b])))
    w('')
    present = collections.defaultdict(list)
    for m, r in sorted(frows.items()):
        for f in r['facts'].get('data-files-present', '').split():
            present[f].append(m)
    w('Data files the sources name and the full export holds -- present, not yet wired (the KP opens a')
    w('name as given; the reference searches its model directories) -- %d:' % len(present))
    w('')
    for f in sorted(present):
        w('- `%s` -- %s' % (f, ', '.join('`%s`' % m for m in present[f])))
    still = sorted(set(f for r in frows.values() for f in r['facts'].get('data-files-named', '').split()))
    w('')
    w('Named and absent from the full export too: %s.' % (', '.join('`%s`' % f for f in still) or 'none'))
    w('')
    w('The causes against the full export, ranked as above (top 15):')
    w('')
    w('| # | cause | devices unblocked | models it alone stops | models it stops |')
    w('|---|---|---|---|---|')
    for i, (g, fr, n, _t, key, _ms, _gd) in enumerate(rank_causes(frows, devices, after)[:15], 1):
        w('| %d | %s | %d | %d | %d |' % (i, md(key), g, fr, n))
    w('')
    return out


# A decision on a cause, rendered beside it: why it stays as it is. Keyed by the cause's text.
CAUSE_DECISIONS = {
    'defined nowhere, declared in haipe_support.h': (
        'Left refused (2026-12-31): `haipe/haipe_support.ex.c` is in neither export of the reference -- only '
        '`include/haipe_support.h` is -- so this is a missing reference source, not a shim gap, and writing '
        'the support file from its header and seven callers is not a shim\'s work.'),
}


def node_passes_only(r):
    """Passes in its node and not alone: a model this label is given is NOT an alone pass."""
    return r['stage'] != 'pass' and not r['native'] and r['facts'].get('node-stage') == 'pass'


def node_cell(r):
    f = r['facts']
    st = f.get('node-stage')
    if not st:
        return '-'
    if st == 'pass':
        return 'pass in `%s`' % f.get('node-device', '?') + (' (passes in its node only)' if node_passes_only(r) else '')
    if st == 'no-device':
        return 'no device: %s' % md(f.get('node-cause', ''))
    by = f.get('node-by', '-')
    return '%s in `%s`: %s%s' % (st, f.get('node-device', '?'), md(f.get('node-cause', '')),
                                ' [%s]' % md(by) if by not in ('-', '') else '')


def render_node(rows, devices, after, landed):
    """The in-node stage: what it found, the models that pass only there, and the devices they
    would complete."""
    out = []
    w = out.append
    tried = {m: r for m, r in rows.items() if r['facts'].get('node-stage')}
    w('## In its node')
    w('')
    w('Run alone, a model that looks for a neighbour in its node at begsim finds none and ends the')
    w('simulation, so "fails alone" can be a fact about the harness. The **in-node stage** runs every')
    w('model that linked (and that the product does not already register under its name) inside a node')
    w('built from a device document of the library that names it: the devices in order of fewest modules,')
    w('then name, and the first the device mapping can build. Every other module runs what the product')
    w('registers -- its own model or a landed one -- or, where nothing registers the name, a **stand-in**')
    w('that refuses by name: it stays blocked, and an interrupt reaching it is an error naming it. A stop is')
    w('charged to the module that raised it: **own** (a module running the model; its children run there),')
    w('**neighbour** (another module\'s model) or **neighbour-refusal** (a stand-in). A pass is the alone')
    w('stage\'s pass in that node -- no error, not ended, every module of the model invoked and in an')
    w('unforced state -- and the device twice, on two partitions where it may be, gives identical digests')
    w('at 1 and 2 threads. `sim/tools/opnet/bulk/harness_node.hpp` is the stage;')
    w('`sim/modules/model/tests/test_bulk_node_stage.cpp` its test.')
    w('')
    if not tried:
        w('No model has an in-node result in this measurement.')
        w('')
        return out
    w('| in its node | models |')
    w('|---|---|')
    oc = collections.Counter()
    for r in tried.values():
        st = r['facts']['node-stage']
        if st == 'run':
            by = r['facts'].get('node-by', '-').split(' ', 1)[0]
            oc['stopped, %s' % by] += 1
        else:
            oc[st] += 1
    for k in sorted(oc, key=lambda k: (k != 'pass', k)):
        w('| %s | %d |' % (k, oc[k]))
    w('| **tried** | **%d** |' % len(tried))
    w('')
    only = sorted(m for m, r in rows.items() if node_passes_only(r))
    w('**%d model%s pass%s in %s node only** -- label "passes in its node only", never counted as an alone'
      % (len(only), '' if len(only) == 1 else 's', 'es' if len(only) == 1 else '', 'its' if len(only) == 1 else 'their'))
    w('pass and never landed by this tool as it stands:')
    w('')
    if only:
        w('| model | alone | device | stand-ins | devices it completes next |')
        w('|---|---|---|---|---|')
        for m in only:
            r = rows[m]
            lack = [d for d, (ms, _t) in devices.items() if ms - after == {m}]
            w('| `%s` | %s: %s | `%s` (%s modules) | %s | %d |' % (
                m, r['stage'], md(r['causes'][0][0]) if r['causes'] else '-', r['facts'].get('node-device', '?'),
                r['facts'].get('node-device-modules', '?'),
                ', '.join('`%s`' % x for x in r['facts'].get('node-standins', '').split()) or 'none', len(lack)))
        w('')
    alone_pass = set(m for m, r in rows.items() if r['stage'] == 'pass' and not r['native'] and not r['excluded'])
    eligible = set(m for m in only if not rows[m]['excluded'])
    d1_after = complete(devices, after)
    d1_alone = complete(devices, after | alone_pass)
    d1_node = complete(devices, after | alone_pass | eligible)
    w('**Device D-levels use the in-node result where it is better.** A device is projected model-complete')
    w('(D1, `sim/docs/node-models.md` section 2a) when every model it names is registered, passes alone or')
    w('passes in its node. Against the registry after this landing: %d model-complete devices; with every'
      % len(d1_after))
    w('alone pass added, %d; with the in-node passes as well, **%d** (+%d over the alone passes).'
      % (len(d1_alone), len(d1_node), len(d1_node) - len(d1_alone)))
    gained = sorted(d1_node - d1_alone)
    if gained:
        w('The devices the in-node passes add: %s.' % ', '.join('`%s`' % d for d in gained))
    w('This is D1 only: whether such a device is D2 (buildable) is the census\'s to say once its models land')
    w('(`netlab_census`).')
    w('')
    refused = collections.defaultdict(list)
    for m, r in sorted(tried.items()):
        by = r['facts'].get('node-by', '')
        if r['facts'].get('node-stage') == 'run' and by.startswith('neighbour-refusal'):
            mm = re.search(r'\((\S+)\)$', by)
            refused[mm.group(1) if mm else '?'].append(m)
    if refused:
        w('Stopped by a stand-in\'s refusal, by the model nothing registers (each such model is one the')
        w('stopped ones need in their node, measured):')
        w('')
        w('| model stood in | models it stops |')
        w('|---|---|')
        for k in sorted(refused, key=lambda k: (-len(refused[k]), k)):
            w('| `%s` | %s |' % (k, ', '.join('`%s`' % m for m in refused[k])))
        w('')
    return out


def render(meta, rows, devices):
    registry = meta['registry']
    landed = landed_models(meta, rows)
    after = registry | landed
    d1_before = complete(devices, registry)
    d1_after = complete(devices, after)
    names = collections.Counter()
    alone = collections.Counter()
    for d, (ms, _t) in devices.items():
        for m in ms:
            names[m] += 1
        lack = ms - after
        if len(lack) == 1:
            alone[next(iter(lack))] += 1

    stage_count = collections.Counter(r['stage'] for r in rows.values())
    cause_rows = rank_causes(rows, devices, after)

    out = []
    w = out.append
    w('# The bulk import census')
    w('')
    w('<!-- GENERATED by sim/tools/opnet/bulk_import.py render from sim/tools/opnet/bulk_import.tsv and')
    w('     sim/modules/model/library/devices/index.tsv; do not edit. ctest netlab_bulk_import_doc_current')
    w('     fails when this file is not what the script writes. PROVENANCE: ours. -->')
    w('')
    w('Every reference process model that refport did not compile in was taken as it stands -- the C the')
    w('reference\'s own `op_mko` generated from its `.pr.m`, or the shipped `.pr.c` -- with every `.ex.c` its')
    w('link closure needs, and put through four stages, stopping at the first that fails: **compile** with')
    w('refport\'s own flags, **link** into a scratch archive with a harness against the product\'s link line,')
    w('**run** alone in one processor module for 10 ms of simulated time under ASan and UBSan until it blocks')
    w('in its wait, and **det**, two instances on two partitions at 1 and at 2 threads with identical')
    w('digests. What stopped a model is its **first blocking cause**, and a cause is data: no reference file')
    w('was edited to get past one. `sim/tools/opnet/bulk_import.py` says how each stage is measured.')
    w('%d file%s %s compiled with `%s` as well (`ZERO_INIT`, finding K166): %s. Each reads a string' % (
        len(ZERO_INIT), '' if len(ZERO_INIT) == 1 else 's', 'is' if len(ZERO_INIT) == 1 else 'are', ZERO_INIT_FLAG,
        ', '.join('`%s`' % k.replace('generated:', '') for k in sorted(ZERO_INIT))))
    w('attribute into a stack buffer without testing the read, the attribute does not exist alone, and the')
    w('row would otherwise be what the stack held.')
    w('')
    w('Measured %s.' % meta.get('measured', '?'))
    w('')
    w('**Read every ranking below as an upper bound.** A cause is the first thing that stopped a model, not')
    w('the only thing: a model freed of it is tried again only by the next measurement, and the next stage')
    w('may stop it. "Devices unblocked" counts devices that become model-complete (D1 of')
    w('`sim/docs/node-models.md` section 2a) when the models that cause alone stops are added to the registry')
    w('as it stands after this landing; it says nothing about D2 or D3.')
    w('')
    w('## Summary')
    w('')
    w('| stage the model stopped at | models |')
    w('|---|---|')
    for st in STAGES:
        label = {'source': 'source -- no C to compile', 'compile': 'compile', 'link': 'link',
                 'run': 'run alone for 10 ms', 'det': 'determinism at 1 and 2 threads',
                 'land': 'passes, but its closure needs a product module refport does not link',
                 'pass': '**passes all four**'}[st]
        w('| %s | %d |' % (label, stage_count.get(st, 0)))
    w('| **candidates** (not in refport) | **%d** |' % len(rows))
    w('')
    out.extend(render_node(rows, devices, after, landed))
    vis_off = sorted(m for m, r in rows.items() if visualization_off(m, r))
    if vis_off:
        w('**%d of the passes are "pass (visualization off)"**: %s. Each asks whether the 3D network'
          % (len(vis_off), ', '.join('`%s`' % m for m in vis_off)))
        w('visualization is on before doing anything (%s), this product has none and says no' % ', '.join(
            '`%s`' % VISUALIZATION_OFF[m] for m in vis_off))
        w('(`sim/modules/refport/src/ovis_shim.c`), and each reaches its wait having done nothing, as the')
        w('reference does with the visualization off. They pass; they are not models doing work.')
        w('')
    no_tx = sorted(m for m, r in rows.items() if no_transmitter_alone(m, r))
    if no_tx:
        one = len(no_tx) == 1
        w('**%d %s "pass (no transmitter alone)"**: %s. %s a 3D transmission animation on every'
          % (len(no_tx), 'is' if one else 'are', ', '.join('`%s`' % m for m in no_tx),
             'It registers' if one else 'Each registers'))
        w('transmitter channel without asking first (%s); run alone, in a module with no transmitter, %s'
          % (', '.join('`%s`' % NO_TRANSMITTER_ALONE[m] for m in no_tx), 'it' if one else 'each'))
        w('registers nothing, and in a network with one it stops at `Ovis_*_Transmitter_Animation_Enable`,')
        w('refused by name. %s the census; %s not a model doing work either.'
          % ('It passes' if one else 'They pass', 'it is' if one else 'they are'))
        w('')
    native_pass = sorted(m for m, r in rows.items() if r['stage'] == 'pass' and r['native'])
    passed_landed = sorted(m for m in landed if rows.get(m, {}).get('stage') == 'pass')
    kids_landed = sorted(m for m in landed if m not in passed_landed)
    w('Of the %d that pass, **%d are landed** by this change (`sim/modules/refport/src/refport_bulk_models.cpp`),'
      % (stage_count.get('pass', 0), len(passed_landed)))
    if kids_landed:
        w('with the %d child models they create, **%d models in all**: %s -- each landed for its parent, and'
          ' measured with it, not alone (its own row says what stops it alone)'
          % (len(kids_landed), len(landed), ', '.join('`%s` (created by `%s`)' % (
              k, ', '.join(sorted(m for m in passed_landed if k in rows[m]['children']))) for k in kids_landed)))
    other = sorted(m for m, r in rows.items() if r['stage'] == 'pass' and m not in landed)
    if other:
        w('and %d are not: %s.' % (len(other), ', '.join(
            '`%s` (%s)' % (m, 'the product already registers a model of that name' if rows[m]['native']
                           else exclusion(m) if exclusion(m)
                           else 'see its row') for m in other)))
    else:
        w('and none is left out.')
    w('**Every landed model has a smoke test only** (`sim/modules/refport/tests/test_bulk_smoke.cpp`): it')
    w('reaches its wait state with no error, and two instances give identical results at 1 and 2 threads.')
    w('Nothing asserts what any of them does; the deep tests are the next waves\' work.')
    w('')
    w('Against the registry as measured (%d names) the library has **%d** model-complete devices; with the'
      % (len(registry), len(d1_before)))
    w('landed models, **%d** (+%d).' % (len(d1_after), len(d1_after) - len(d1_before)))
    gained = sorted(d1_after - d1_before)
    if gained:
        w('The devices that become model-complete: %s.' % ', '.join('`%s`' % d for d in gained))
    w('')
    w('## Causes, ranked by devices unblocked')
    w('')
    w('| rank | cause | devices unblocked | models it alone stops | models it stops | devices naming those |')
    w('|---|---|---|---|---|---|')
    for i, (ng, nf, nm, nt, key, models, _g) in enumerate(cause_rows, 1):
        w('| %d | %s | %d | %d | %d | %d |' % (i, md(key), ng, nf, nm, nt))
    w('')
    w('### Each cause: the models it stops and the devices it would unblock')
    w('')
    for i, (ng, nf, nm, nt, key, models, gained) in enumerate(cause_rows, 1):
        w('%d. **%s** -- stops %s.%s%s' % (
            i, md(key), ', '.join('`%s`%s' % (m, '' if len(rows[m]['causes']) == 1 else '*') for m in models),
            (' Unblocks %s.' % ', '.join('`%s`' % d for d in gained)) if gained else '',
            (' ' + CAUSE_DECISIONS[key]) if key in CAUSE_DECISIONS else ''))
    w('')
    w('A `*` marks a model this cause does not stop alone: other causes at the same stage stop it too.')
    w('')
    w('## Reference data files the export does not hold')
    w('')
    w('`~/opnet_std` holds the reference library\'s `.c`, `.m` and `.h` files only; its data files --')
    w('`.gdf` read through `op_prg_gdf_read`, `.ets`, tables -- were not exported. The run alone is traced')
    w('(`strace`, the opens of relative names, which are the model\'s: the harness runs in a directory of')
    w('its own), and a model that tried to open a file that is not there has **"missing reference data')
    w('file"** as its first blocking cause, whether or not it then reached its wait: what it reached was')
    w('the reference\'s file-not-found path. The lists below are against that first export; the full export')
    w('of 2026-12-24, data files included, is compared in the next section.')
    w('')
    tried = collections.defaultdict(list)
    named = collections.defaultdict(list)
    for m, r in sorted(rows.items()):
        for f in r['facts'].get('data-files-missing', '').split():
            tried[f].append(m)
        for f in r['facts'].get('data-files-named', '').split():
            named[f].append(m)
    if tried:
        w('Tried by a run and missing (%d files):' % len(tried))
        w('')
        for f in sorted(tried):
            w('- `%s` -- %s' % (f, ', '.join('`%s`' % m for m in tried[f])))
    else:
        w('No run tried to open a file that is not there.')
    w('')
    rest = sorted(f for f in named if f not in tried and f.split('.', 1)[0] not in
                  set(t.split('.', 1)[0] for t in tried))
    w('Named as a literal in the source of a candidate\'s closure and in no exported file (%d; a reading'
      % len(rest))
    w('of the text, not a measurement: a literal with a data extension, one assigned to a `*file*`')
    w('variable, or the first argument of a file-reading procedure -- it can name a file the model never')
    w('reads, and misses every name built at run time):')
    w('')
    for f in rest:
        w('- `%s`%s -- %s' % (f, ' (the tail of a name built at run time, `<scenario>%s`: more likely a file the'
                                 ' model writes than one it reads)' % f if f.startswith('-') else '',
                              ', '.join('`%s`' % m for m in named[f])))
    w('')
    w('**All of them, one name per line, for one export** (the union of the two lists):')
    w('')
    w('```')
    for f in sorted(set(tried) | set(rest)):
        w(f)
    w('```')
    w('')
    if os.path.exists(FULL_DATA):
        fmeta, frows = read_data(FULL_DATA)
        out.extend(render_full_export(meta, rows, fmeta, frows, devices, after))
    w('## Each model')
    w('')
    w('`names`: devices whose node model names it. `alone`: devices it would make model-complete if it')
    w('were the next model to land, against the registry after this landing. `native`: the product')
    w('already registers a model of that name (its own C++), so the reference\'s cannot be registered')
    w('beside it and completes nothing.')
    w('')
    w('`in its node`: the in-node stage (section "In its node", above): `pass`, or where it stopped, and')
    w('who it is charged to.')
    w('')
    w('| model | C | stage | first blocking cause | in its node | names | alone | notes |')
    w('|---|---|---|---|---|---|---|---|')
    for m in sorted(rows, key=lambda x: (STAGES.index(rows[x]['stage']), -alone[x], -names[x], x)):
        r = rows[m]
        ks = [md(k) for k, _d in r['causes']]
        cause = '; '.join(ks[:3]) + (' (+%d more)' % (len(ks) - 3) if len(ks) > 3 else '') if ks else \
            ('landed' if m in landed else 'passes')
        notes = []
        if r['native']:
            notes.append('native')
        if exclusion(m):
            notes.append('%s: not landed here' % exclusion(m))
        if r['support']:
            new = [s for s in r['support']]
            notes.append('needs %d support file%s' % (len(new), '' if len(new) == 1 else 's'))
        if r['headers']:
            notes.append('needs %d header%s copied' % (len(r['headers']), '' if len(r['headers']) == 1 else 's'))
        if r['warnings']:
            notes.append('bar: ' + ' '.join('-W%s' % c for c in sorted(r['warnings'])))
        if r['children']:
            notes.append('creates ' + ' '.join('`%s`' % c for c in r['children']))
        if r['facts'].get('leaks'):
            notes.append('leaks at exit')
        if r['facts'].get('created-by'):
            notes.append('created by ' + ' '.join('`%s`' % c for c in r['facts']['created-by'].split()))
        stage = 'pass (visualization off)' if visualization_off(m, r) else \
            'pass (no transmitter alone)' if no_transmitter_alone(m, r) else r['stage']
        w('| `%s` | %s | %s | %s | %s | %d | %d | %s |' % (m, r['kind'], stage, cause, node_cell(r), names[m],
                                                         0 if r['native'] else alone[m], ', '.join(notes)))
    w('')
    return '\n'.join(out) + '\n'


def md(s):
    return s.replace('|', '\\|').replace('`', "'")


def cmd_render(args):
    meta, rows = read_data()
    text = render(meta, rows, read_index())
    if args.check:
        current = open(DOC).read() if os.path.exists(DOC) else ''
        if current != text:
            print('FAIL %s is not what bulk_import.py render writes from %s: run bulk_import.py render'
                  % (os.path.relpath(DOC, SIM), os.path.relpath(DATA, SIM)))
            return 1
        print('ok %s is current (%d models, %d landed)' % (os.path.relpath(DOC, SIM), len(rows),
                                                          len(landed_models(meta, rows))))
        return 0
    with open(DOC, 'w') as fh:
        fh.write(text)
    print('bulk_import: wrote %s' % os.path.relpath(DOC, SIM))
    return 0


# ---------------------------------------------------------------------------------------------
# land: what the product compiles in, generated from the measurement

LANDED_CPP = os.path.join(REFPORT, 'src', 'refport_bulk_models.cpp')
SMOKE = os.path.join(REFPORT, 'tests', 'test_bulk_smoke.cpp')
# GCC's spelling of a class Clang does not know: guarded, because under -Werror an unknown
# warning option is itself an error (finding K45).
GCC_ONLY = {'stringop-overread', 'stringop-overflow', 'format-overflow', 'format-truncation', 'pedantic',
            'maybe-uninitialized', 'pointer-to-int-cast', 'int-to-pointer-cast', 'restrict',
            'use-after-free', 'array-bounds', 'dangling-pointer', 'stringop-truncation'}


def declarations(block):
    """`type name` declarations out of a block of C, one per entry, comments and spacing removed."""
    block = re.sub(r'/\*.*?\*/', ' ', block, flags=re.S)
    out = []
    for d in block.split(';'):
        d = re.sub(r'\s+', ' ', d).strip()
        if d and not d.startswith('#') and d != 'FSM_SYS_STATE':
            d = d.replace('FSM_SYS_STATE ', '')
            out.append(d)
    return out


def sv_decls(path, cname):
    text = open(path, encoding='latin-1').read().replace('\r', '')
    m = re.search(r'/\* State Variables \*/(.*?)\}\s*%s_state\s*;' % re.escape(cname), text, re.S)
    sv = declarations(m.group(1)) if m else []
    m = re.search(r'/\* Temporary Variables \*/(.*?)/\* End of Temporary Variables \*/', text, re.S)
    tv = declarations(m.group(1)) if m else []
    return sv, tv


def generated_header(path, rel):
    man = manifest_rows()
    name = os.path.basename(path)[:-len('.pr.c')]
    row = man[name]
    data = open(path, 'rb').read()
    return ('/* PROVENANCE: the reference\'s own process model %s, OPNET Modeler 14.5 standard model\n'
            ' * library, turned into its C form by the reference\'s own tool in the reference VM:\n'
            ' *   %s\n'
            ' * (%d bytes, %d lines as generated; sha256 %s).\n'
            ' * The installation ships this model as a .pr.m only. Manifest row: model `%s` in\n'
            ' * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m\'s checksum.\n'
            ' * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk\n'
            ' * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR\n'
            ' * removed.\n'
            ' */\n' % (row['source'], row['generator'], len(data), data.count(b'\n'), row['output_sha256'], name))


def shipped_header(path, rel, why):
    data = open(path, 'rb').read()
    return ('/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard\n'
            ' * model library, ~/opnet_std/std/%s (%d bytes, %d lines). Not our work. Used under\n'
            ' * the permission recorded in sim/CONTRACT.md. The only change is this header.\n'
            ' * %s\n'
            ' */\n' % (rel, len(data), data.count(b'\n'), why))


def copy_in(src, dest, header, strip_cr):
    data = open(src, 'rb').read()
    if strip_cr:
        data = data.replace(b'\r', b'')
    with open(dest, 'wb') as fh:
        fh.write(header.encode() + data)


def landing_set(rows, exclude):
    pick = sorted(m for m, r in rows.items() if r['stage'] == 'pass' and not r['native'] and m not in exclude
                  and exclusion(m) is None)
    out = list(pick)
    for m in pick:
        for c in rows[m]['children']:
            if c not in out:
                out.append(c)
    return sorted(out)


def land(args):
    meta, rows = read_data()
    exclude = set(w for w in args.exclude.split(',') if w)
    models = landing_set(rows, exclude)
    # A landed model that no longer passes is a regression to look at, not a row to drop silently:
    # on 2026-12-25 a harness link error (a relative shared library) made every model fail at link
    # and the landing emptied itself. Dropping one takes --allow-drop.
    was = landed_models(meta, rows)
    dropped = sorted(was - set(models) - exclude)
    if dropped and not args.allow_drop:
        raise SystemExit('bulk_import: land would drop %d landed model%s that no longer pass%s: %s (see their '
                         'rows; --allow-drop to drop them)' % (len(dropped), '' if len(dropped) == 1 else 's',
                                                               'es' if len(dropped) == 1 else '', ', '.join(dropped)))
    uni = universe()
    have_src = set(os.listdir(REF_SRC))
    have_inc = set(os.listdir(REF_INCLUDE))
    # A model whose link took another process model's .pr.c in for a symbol does not link in the
    # product unless that file is already compiled there: land copies support files only, and
    # tpal_aal5_if_v2 so landed on 2026-12-30 and broke the build (TpalC_Aal5_UL_Handle_Name).
    landed_src = set(os.path.basename(uni[m]['src']) for m in models)
    short = {m: [p for p in rows[m]['facts'].get('pr-providers', '').split()
                 if os.path.basename(p) not in have_src and os.path.basename(p) not in landed_src] for m in models}
    short = {m: v for m, v in short.items() if v}
    if short:
        raise SystemExit('bulk_import: land would not link: %s (their link takes in another model\'s .pr.c for a '
                         'symbol; defer the model or land the provider first)' % '; '.join(
                             '%s needs %s' % (m, ', '.join(v)) for m, v in sorted(short.items())))
    files, headers = [], set()
    for m in models:
        files.append(uni[m]['src'])
        if rel_std(uni[m]['src']) in ZERO_INIT:
            raise SystemExit('bulk_import: land would take %s, which ZERO_INIT lists (finding K166: %s); the census '
                             'compiles it with %s and the landing would not, so give the file that flag in '
                             'sim/modules/refport/CMakeLists.txt first, or exclude %s' % (
                                 rel_std(uni[m]['src']), ZERO_INIT[rel_std(uni[m]['src'])], ZERO_INIT_FLAG, m))
        for f in rows[m]['support']:
            files.append(os.path.join(GEN, f[10:]) if f.startswith('generated:') else os.path.join(STD, f))
        headers |= set(rows[m]['headers'])
    seen, ordered = set(), []
    for f in files:
        if f not in seen:
            seen.add(f)
            ordered.append(f)
    copied = []
    for f in ordered:
        base = os.path.basename(f)
        if base in have_src:
            continue
        rel = rel_std(f)
        if rel.startswith('generated:'):
            hdr = generated_header(f, rel[10:])
            strip = True
        else:
            users = sorted(m for m in models if rel == rows[m]['source'] or rel in rows[m]['support'])
            hdr = shipped_header(f, rel, 'Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for %s.'
                                 % ', '.join(users))
            strip = False
        copy_in(f, os.path.join(REF_SRC, base), hdr, strip)
        copied.append(base)
    taken = {}
    for h in sorted(headers):
        base = os.path.basename(h)
        if base in have_inc:
            continue
        if base in taken and taken[base] != h:
            raise SystemExit('bulk_import: two headers named %s (%s, %s): ref/include holds one' % (base, taken[base], h))
        taken[base] = h
        src = os.path.join(GEN, h[10:]) if h.startswith('generated:') else os.path.join(STD, h)
        users = sorted(m for m in models if h in rows[m]['headers'])
        data = open(src, 'rb').read()
        hdr = ('/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard\n'
               ' * model library, ~/opnet_std/std/%s (%d bytes). Not our work. Used under the\n'
               ' * permission recorded in sim/CONTRACT.md. The only change is this header.\n'
               ' * In the include closure of %s, taken in by the bulk import (sim/tools/opnet/bulk_import.py).\n'
               ' */\n' % (h, len(data), ', '.join(users)))
        copy_in(src, os.path.join(REF_INCLUDE, base), hdr, False)
        copied.append(base)
    sources = sorted(set(os.path.basename(f) for f in ordered))
    assert sources == landed_sources(models, rows), 'check_generated derives the sources differently from land'
    # Every landed .c file the baseline lacks, not only the ones this run copied: a re-run of land
    # over files already in ref/src copies nothing, and the second landing (#399) so reached main
    # with its three files in ref/src and none in the baseline, which netlab_refport_flow_gate
    # fails on. record_flow_sites skips a file the baseline already lists.
    record_flow_sites([s for s in sources if s.endswith('.c')], models)
    write_landed_cpp(models, rows, uni)
    write_cmake(sources, rows, models, meta, clang_classes(args.build, sources), gcc_release_classes(args.build, sources))
    write_smoke(models, rows)
    print('bulk_import: landed %d models; copied %d files: %s' % (len(models), len(copied), ' '.join(copied)))
    # The fragment changed what refport compiles; the state audit reads that list, and the
    # registration file does not compile until the audit has a row for every landed model.
    print('bulk_import: next, ref_state_audit.py --propose (classify every new object in\n'
          '  ref_state_kinds.tsv) and --write; prm_attrs.py --write if a .pr.m joined GENERATED')
    return 0


FLOW_BASELINE = os.path.join(REFPORT, 'tests', 'flow_gate_baseline.txt')


def record_flow_sites(files, models):
    """Measure the flow gate's four classes over each landed ref/src file the baseline does not list
    yet, with the gate's own function and flags, and add one baseline line per file under a block
    that names every site, as the hand-landed entries do. A file the baseline lists is skipped, so
    land may pass every landed file. The sites are the reference's; nothing is patched."""
    if not files:
        return
    clang = shutil.which('clang') or shutil.which('clang-21')
    if not clang:
        raise SystemExit('bulk_import: land needs clang to record the flow gate baseline')
    sys.path.insert(0, os.path.join(REFPORT, 'tests'))
    import flow_gate
    rc, ver, _ = sh([clang, '--version'])
    expected = flow_gate.parse_baseline(FLOW_BASELINE)
    lines, sites = [], []
    for f in sorted(files):
        if f in expected:
            continue
        found, err = flow_gate.counts_for(clang, os.path.join(REF_SRC, f),
                                          [os.path.join(REFPORT, 'include'), REF_INCLUDE],
                                          ['HOST_PC_INTEL_LINUX', 'OPD_PARALLEL', 'OPD_DES', 'VOSD_NO_FIN='])
        if found is None:
            raise SystemExit('bulk_import: clang does not compile %s, so the flow gate measures nothing' % f)
        lines.append(('%-30s %s' % (f, ' '.join('%s=%d' % (k, found[k]) for k in flow_gate.CLASSES if k in found))).rstrip())
        for m in re.finditer(r'^(?:.*/)?([^/:]+):(\d+):\d+: warning: (.*) \[-W([a-z-]+)\]$', err, re.M):
            if m.group(4) in flow_gate.CLASSES:
                sites.append('#   %s:%s -W%s: %s' % (m.group(1), m.group(2), m.group(4), m.group(3)[:70]))
    if not lines:
        return
    block = ['',
             '# The bulk import (sim/tools/opnet/bulk_import.py land, %s, %s): the files it took in for'
             % (datetime.date.today().isoformat(), ver.splitlines()[0].strip()),
             ] + textwrap.wrap(', '.join(models) + '.', 98, initial_indent='# ', subsequent_indent='# ') + [
             '# Measured by flow_gate.counts_for itself. Every site below is the reference\'s own and is NOT',
             '# patched; each model behind them has a smoke test only (sim/docs/bulk-import.md), so none of',
             '# them is known to be reached by any test.' if sites else
             '# None of them has a site.']
    block += sites
    block += lines
    with open(FLOW_BASELINE, 'a') as fh:
        fh.write('\n'.join(block) + '\n')


def prm_generated():
    return set(os.path.basename(p)[:-len('.pr.m')] for p in prm_attrs.GENERATED)


def write_landed_cpp(models, rows, uni, write=True):
    gen = prm_generated()
    out = ['// GENERATED by sim/tools/opnet/bulk_import.py land; do not edit. The reference process models the',
           '// bulk import found to compile, link and run to their wait with nothing changed (sim/docs/bulk-import.md).',
           '//',
           '// PROVENANCE: ours, READ OFF the reference, as refport_tail_models.cpp is: every state, forced flag,',
           '// transition and condition is the generated file\'s own FSM_* macros (read by pr_fsm_table.py), every',
           '// state and temporary variable its own declarations, and every attribute default and interrupt setting',
           '// its .pr.m (ref_prm_defaults.inc, prm_attrs.py). Each model has a SMOKE TEST ONLY',
           '// (tests/test_bulk_smoke.cpp): nothing here or there asserts what it does.',
           '',
           '#include <array>', '#include <memory>', '#include <string>', '#include <string_view>', '#include <vector>', '',
           '#include "ref_shared_state.hpp"',
           '#include "netlab/process/module.hpp"', '#include "netlab/refport/bulk_models.hpp"',
           '#include "netlab/refport/ref_process.hpp"', '#include "ref_prm_defaults.hpp"', '', 'extern "C" {']
    meta = {}
    for m in models:
        cname, lines = fsm_cpp(uni[m]['src'], m)
        meta[m] = (cname, lines)
        out += ['// The entry points ref/src/%s.pr.c defines.' % m,
                'void %s(void);' % cname,
                '::VosT_Poolmem_Class_Desc* _op_%s_init(int* init_block_ptr);' % cname,
                'void* _op_%s_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);' % cname,
                'void _op_%s_terminate(void);' % cname, 'void _op_%s_diag(void);' % cname,
                'void _op_%s_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);' % cname]
    out += ['}  // extern "C"', '', 'namespace netlab::refport {', 'namespace {', '',
            'using process::FsmDef;', '',
            'consteval bool keeps_network_wide_state(std::string_view model) {',
            '#define NETLAB_REF_MODEL_STATE(name, objects) \\',
            '    if (model == name) return (objects) > 0;',
            '#include "ref_network_wide_models.inc"',
            '#undef NETLAB_REF_MODEL_STATE',
            '    throw "this model has no row in ref_network_wide_models.inc: run ref_state_audit.py --write";',
            '}', '']
    for m in models:
        cname, lines = meta[m]
        prm = os.path.join(STD, uni[m]['prm'])
        st = model_settings(prm)
        sv, tv = sv_decls(uni[m]['src'], cname)
        out.append('// %s: %s; %s.' % (uni[m]['prm'], 'generated by op_mko' if uni[m]['kind'] == 'generated'
                                      else 'shipped as .pr.c', rows[m]['facts'].get('state', '') and
                                      'alone, it waits in `%s` after %s invocation(s)' % (
                                          rows[m]['facts'].get('state'), rows[m]['facts'].get('invocations'))
                                      or 'created by its parent'))
        out.append('const FsmDef& k%s_table() {' % ident(m))
        out.append('    static const FsmDef def = [] {')
        out.append('        // Read from ref/src/%s.pr.c by sim/tools/opnet/bulk_import.py.' % m)
        out.append('        FsmDef d;')
        out.extend('        ' + l for l in lines)
        if sv:
            out.append('        d.state_vars = {%s};' % ', '.join(c_string(x) for x in sv))
        if tv:
            out.append('        d.temp_vars = {%s};' % ', '.join(c_string(x) for x in tv))
        if m in gen:
            out.append('        // The .pr.m\'s interrupt settings and declared defaults (ref_prm_defaults.inc).')
            out.append('        const std::size_t k = prm::index_of(%s);' % c_string(m))
            out.append('        d.intrpts.begsim = prm::begsim_at(k);')
            out.append('        d.intrpts.endsim = prm::endsim_at(k);')
            out.append('        d.attributes = prm::attr_defs_at(k);')
            out.extend('        ' + l for l in settings_cpp(st, with_begsim=False))
        else:
            out.append('        // The .pr.m\'s interrupt settings; prm_attrs.py does not decode its attributes, so none')
            out.append('        // is declared and a read of one gets the reference\'s failure path.')
            out.extend('        ' + l for l in settings_cpp(st))
        out.append('        d.doc = %s;' % c_string('The reference\'s own %s (%s), taken in by the bulk import; '
                                                   'smoke-tested only.' % (m, uni[m]['prm'])))
        out.append('        return d;')
        out.append('    }();')
        out.append('    return def;')
        out.append('}')
        out.append('')
    out.append('#define NETLAB_BULK_MODEL(ident, name, cname)                                                     \\')
    out.append('    const RefModel ident{name, &ident##_table(), &cname, &_op_##cname##_init, &_op_##cname##_alloc,      \\')
    out.append('                         &_op_##cname##_terminate, &_op_##cname##_diag, &_op_##cname##_svar,          \\')
    out.append('                         keeps_network_wide_state(name)}')
    for m in models:
        out.append('NETLAB_BULK_MODEL(k%s, "%s", %s);' % (ident(m), m, meta[m][0]))
    out.append('#undef NETLAB_BULK_MODEL')
    out.append('')
    decl = [m for m in models if m in gen and prm_has_compound(m, uni)]
    out.append('template <std::size_t K>')
    out.append('process::KpStatus declare_from_prm(process::Network& net, process::ObjId module) {')
    out.append('    return prm::declare_compounds_at(net, module, K);')
    out.append('}')
    out.append('')
    out.append('const std::array<const RefModel*, %d> kAll{%s};' % (len(models), ', '.join('&k%s' % ident(m) for m in models)))
    out.append('')
    out.append('}  // namespace')
    out.append('')
    out.append('const std::vector<std::string>& bulk_model_names() {')
    out.append('    static const std::vector<std::string> names{%s};' % ', '.join(c_string(m) for m in models))
    out.append('    return names;')
    out.append('}')
    out.append('')
    out.append('bool bulk_model_network_wide(std::string_view model) {')
    out.append('    for (const RefModel* m : kAll)')
    out.append('        if (model == m->name) return m->network_wide_state;')
    out.append('    return false;')
    out.append('}')
    out.append('')
    out.append('process::KpStatus register_bulk_models(process::ProcessModelRegistry& reg) {')
    # #423 (sim/refport-shared-static-groups) added these two lines to the generated file by hand;
    # the fourth landing's regeneration dropped them, so the writer carries them (2027-01-02).
    out.append('    // The cross-model half of finding K50 (src/ref_shared_state.cpp); idempotent.')
    out.append('    if (auto r = shared_state_register(reg); !r) return r;')
    out.append('    process::KpStatus first_failure{};')
    out.append('    for (const RefModel* m : kAll) {')
    out.append('        auto r = reg.add(m->name, [m] { return std::unique_ptr<process::Process>(std::make_unique<RefProcess>(*m)); });')
    out.append('        if (!r && first_failure) first_failure = r;')
    out.append('        if (m->network_wide_state) reg.confine_to_one_partition(m->name);  // finding K50')
    out.append('    }')
    if decl:
        out.append('    struct Declarer {')
        out.append('        const char* model;')
        out.append('        process::KpStatus (*fn)(process::Network&, process::ObjId);')
        out.append('    };')
        out.append('    static constexpr Declarer kDeclarers[] = {')
        for m in decl:
            out.append('        {"%s", &declare_from_prm<prm::index_of("%s")>},' % (m, m))
        out.append('    };')
        out.append('    for (const Declarer& dc : kDeclarers)')
        out.append('        if (auto r = reg.add_declarer(dc.model, dc.fn); !r && first_failure) first_failure = r;')
    out.append('    return first_failure;')
    out.append('}')
    out.append('')
    out.append('}  // namespace netlab::refport')
    text = '\n'.join(out) + '\n'
    if write:
        with open(LANDED_CPP, 'w') as fh:
            fh.write(text)
    return text


def prm_has_compound(m, uni):
    try:
        attrs = prm_attrs.model_attributes(open(os.path.join(STD, uni[m]['prm']), 'rb').read())
    except Exception:
        return False
    return any(a.get('type') == 'compound' and 'public' not in a for a in attrs)


def clang_classes(build, files):
    """{file: {class: [count, first site]}} -- what Clang's -Werror raises on each landed file under
    refport's own C flags and the relaxation, which GCC's measurement cannot see (finding K45's
    other half: the two compilers name different classes)."""
    clang = shutil.which('clang') or shutil.which('clang-21')
    if not clang:
        raise SystemExit('bulk_import: land needs clang to measure the Clang-only classes')
    cc = json.load(open(os.path.join(build, 'compile_commands.json')))
    entry = next(e for e in cc if os.path.normpath(e['file']) == os.path.join(REF_SRC, 'sink.pr.c'))
    flags = Product._flags(Product.__new__(Product), entry)[1:]
    flags = [f for f in flags if not f.startswith('-fsanitize')]
    out = {}
    for f in files:
        rc, o, e = sh([clang, '-fsyntax-only'] + flags + ['-I', REF_SRC, os.path.join(REF_SRC, f)])
        got = {}
        for line in (o + e).splitlines():
            m = DIAG.match(line)
            if not m or m.group('kind') != 'error':
                continue
            t = re.search(r'\[-Werror,-W([A-Za-z0-9_=+-]+)\]', line)
            if not t:
                raise SystemExit('bulk_import: clang does not compile %s: %s' % (f, line))
            site = '%s:%s' % (os.path.basename(m.group('file')), m.group('line'))
            slot = got.setdefault(t.group(1), [0, site])
            slot[0] += 1
        out[f] = got
    return out


def gcc_release_classes(build, files, jobs=4):
    """{file: {class: [count, first site]}} -- what GCC's -Werror raises on each landed file under
    refport's own C flags at the Release level, -O3 -DNDEBUG with no sanitizer, compiled to an
    object. `measure` builds in Debug (-O0), where GCC runs none of the flow analysis
    -Wmaybe-uninitialized rests on, so a Release tree raised it on 13 landed files that every
    Debug build had passed (2026-12-30). This pass is the Release half of the measurement."""
    gcc = shutil.which('gcc') or shutil.which('cc')
    if not gcc:
        raise SystemExit('bulk_import: land needs gcc to measure the Release classes')
    cc = json.load(open(os.path.join(build, 'compile_commands.json')))
    entry = next(e for e in cc if os.path.normpath(e['file']) == os.path.join(REF_SRC, 'sink.pr.c'))
    flags = Product._flags(Product.__new__(Product), entry)[1:]
    flags = [f for f in flags if not f.startswith('-fsanitize') and not re.fullmatch(r'-O[0-3sgz]?|-g\d?', f)]
    flags += ['-O3', '-DNDEBUG']

    def one(f):
        rc, o, e = sh([gcc, '-c', '-o', os.devnull] + flags + ['-I', REF_SRC, os.path.join(REF_SRC, f)])
        got = {}
        for line in (o + e).splitlines():
            m = DIAG.match(line)
            if not m or m.group('kind') != 'error':
                continue
            t = re.search(r'\[-Werror=([A-Za-z0-9_=+-]+)\]', line)
            if not t:
                raise SystemExit('bulk_import: gcc -O3 does not compile %s: %s' % (f, line))
            site = '%s:%s' % (os.path.basename(m.group('file')), m.group('line'))
            # GCC tags a class that takes a level with its '=' ([-Werror=format-overflow=]); the
            # class is the name, as `measure` records it.
            slot = got.setdefault(t.group(1).rstrip('='), [0, site])
            slot[0] += 1
        return f, got

    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as ex:
        return dict(ex.map(one, files))


def write_cmake(sources, rows, models, meta, clang_w=None, release_w=None, write=True):
    out = ['# GENERATED by sim/tools/opnet/bulk_import.py land; do not edit. The reference files the bulk import',
           '# takes in (sim/docs/bulk-import.md): each landed model\'s .pr.c and the support files its link',
           '# closure needs that refport did not already compile. Included by ../CMakeLists.txt after the',
           '# relaxation block, which every one of them takes, as every ref/src file does.',
           'target_sources(netlab_refport PRIVATE']
    out += ['  ref/src/%s' % s for s in sources]
    out.append(')')
    # Per file, the classes the bar raised beyond the relaxation, measured by `measure`.
    support = meta['support']
    plain = []
    for s in sources:
        w = {}
        for m in models:
            r = rows[m]
            if os.path.basename(r['source']) == s and r['source']:
                own = os.path.join(GEN, r['source'][10:]) if r['source'].startswith('generated:') else None
                w.update(model_own_warnings(r))
        for f, cls in support.items():
            if os.path.basename(f) == s:
                w.update(cls)
        clang_all = (clang_w or {}).get(s, {})
        cw = {k: v for k, v in clang_all.items() if k not in w}
        rw = {k: v for k, v in (release_w or {}).get(s, {}).items() if k not in w}
        # A class both Clang and GCC's Release level raise is spelled once, for both compilers.
        both_rel = {k for k in rw if k in cw}
        rw = {k: v for k, v in rw.items() if k not in both_rel}
        if not w and not cw and not rw:
            plain.append(s)
            continue
        flags = ['${NETLAB_REFPORT_VERBATIM_C_RELAXATION}']
        out.append('# ref/src/%s -- beyond the relaxation%s' % (s, ', GCC 15 (measured by bulk_import.py measure):' if w else ':'))
        for cls in sorted(w):
            n, site = w[cls]
            # A class named in GCC_ONLY is GCC's alone only when Clang did not raise it on this file
            # too: sna_support.ex.c's -Wpointer-to-int-cast is both compilers', and the GNU-only
            # spelling stopped the Clang build (2026-12-28).
            both = cls in clang_all
            out.append('#   -W%s, %d site%s, first at %s%s' % (cls, n, '' if n == 1 else 's', site,
                                                         ' (Clang raises it too)' if both and cls in GCC_ONLY else ''))
            flag = '-Wno-%s' % cls
            flags.append('$<$<C_COMPILER_ID:GNU>:%s>' % flag if cls in GCC_ONLY and not both else flag)
        if cw:
            out.append('#   and Clang alone (measured by bulk_import.py land, clang -fsyntax-only, same flags):')
        for cls in sorted(cw):
            n, site = cw[cls]
            out.append('#   -W%s, %d site%s, first at %s%s' % (cls, n, '' if n == 1 else 's', site,
                                                         ' (GCC raises it too at -O3)' if cls in both_rel else ''))
            flags.append('-Wno-%s' % cls if cls in both_rel else '$<$<C_COMPILER_ID:Clang>:-Wno-%s>' % cls)
        if rw:
            out.append('#   and GCC at the Release level alone (measured by bulk_import.py land, gcc -O3 -DNDEBUG, same flags):')
        for cls in sorted(rw):
            n, site = rw[cls]
            out.append('#   -W%s, %d site%s, first at %s' % (cls, n, '' if n == 1 else 's', site))
            flags.append('$<$<C_COMPILER_ID:GNU>:-Wno-%s>' % cls)
        out.append('set_source_files_properties(ref/src/%s' % s)
        out.append('  TARGET_DIRECTORY netlab_refport')
        out.append('  PROPERTIES COMPILE_OPTIONS "%s")' % ';'.join(flags))
    if plain:
        out.append('set_source_files_properties(')
        out += ['  ref/src/%s' % s for s in plain]
        out.append('  TARGET_DIRECTORY netlab_refport')
        out.append('  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")')
    text = '\n'.join(out) + '\n'
    if write:
        with open(BULK_CMAKE, 'w') as fh:
            fh.write(text)
    return text


def landed_sources(models, rows):
    """The ref/src basenames land compiles for `models`: each one's own file and its support files."""
    return sorted(set(os.path.basename(rows[m]['source']) for m in models) |
                  set(os.path.basename(f) for m in models for f in rows[m]['support']))


def measured_classes_in(path):
    """(clang_w, release_w) as the committed fragment records them: land measures those two from a
    build tree, so check_generated reads them back instead of measuring, and checks the rest."""
    clang_w, release_w = {}, {}
    cur, part = None, None
    for line in open(path).read().splitlines():
        m = re.match(r'^# ref/src/(\S+) -- beyond the relaxation', line)
        if m:
            cur, part = m.group(1), 'gcc'
            continue
        if line.startswith('#   and Clang alone'):
            part = 'clang'
            continue
        if line.startswith('#   and GCC at the Release level alone'):
            part = 'release'
            continue
        m = re.match(r'^#   -W(\S+), (\d+) sites?, first at (\S+)( \((?:Clang raises it too|GCC raises it too at -O3)\))?$', line)
        if not m or cur is None:
            continue
        cls, n, site, tail = m.group(1), int(m.group(2)), m.group(3), m.group(4) or ''
        if part == 'clang' or 'Clang raises' in tail:
            clang_w.setdefault(cur, {})[cls] = (n, site)
        if part == 'release' or 'GCC raises' in tail:
            release_w.setdefault(cur, {})[cls] = (n, site)
    return clang_w, release_w


def check_generated(args):
    """Each file land generates is what its writer emits from the committed tables, so a hand edit
    to one fails here instead of being undone silently by the next landing: #423 added K50\'s
    shared-state registration to refport_bulk_models.cpp by hand, and the fourth landing\'s
    regeneration (2027-01-02) dropped it. The cmake fragment\'s Clang and GCC-Release classes are
    measured from a build tree by land; they are read back from the fragment, and every other line
    of it is checked. refport_bulk_models.cpp needs the reference installation and the generated
    sources (it reads each .pr.m and .pr.c); without them it is not checked and the exit is 77."""
    meta, rows = read_data()
    fail = []
    names = bulk_names_in(LANDED_CPP)
    models = landing_set(rows, set())
    if names != models:
        fail.append('%s registers %s, and the census lands %s: run bulk_import.py land' % (
            os.path.relpath(LANDED_CPP, SIM), ' '.join(sorted(set(names) - set(models))) or 'nothing more',
            ' '.join(sorted(set(models) - set(names))) or 'nothing more'))
    clang_w, release_w = measured_classes_in(BULK_CMAKE)
    want = {SMOKE: write_smoke(models, rows, write=False),
            BULK_CMAKE: write_cmake(landed_sources(models, rows), rows, models, meta, clang_w, release_w, write=False)}
    have_ref = os.path.isdir(STD) and os.path.isdir(GEN)
    if have_ref:
        want[LANDED_CPP] = write_landed_cpp(models, rows, universe(), write=False)
    for path, text in sorted(want.items()):
        if open(path).read() != text:
            got = open(path).read().splitlines()
            first = next((i for i, (a, b) in enumerate(zip(got, text.splitlines())) if a != b),
                         min(len(got), len(text.splitlines())))
            fail.append('%s is not what bulk_import.py land writes from the committed tables (first difference '
                        'at line %d): a hand edit belongs in the writer' % (os.path.relpath(path, SIM), first + 1))
    for f in fail:
        print('FAIL ' + f)
    if fail:
        return 1
    print('ok %s current (%d models)' % (', '.join(os.path.relpath(p, SIM) for p in sorted(want)), len(models)))
    if not have_ref:
        print('skip %s: needs the reference installation (%s) and the generated sources (%s)' % (
            os.path.relpath(LANDED_CPP, SIM), STD, GEN))
        return 77
    return 0


def model_own_warnings(r):
    """The bar's classes on the model's own file: the row's warnings less its support files'."""
    return {k: v for k, v in r['warnings'].items() if v[1].split(':')[0] == os.path.basename(r['source'])}


def write_smoke(models, rows, write=True):
    out = ['// GENERATED by sim/tools/opnet/bulk_import.py land; do not edit. One smoke test per model the bulk',
           '// import landed (src/refport_bulk_models.cpp), and nothing deeper: each case asserts that the model,',
           '// registered by the product and alone in one processor module, reaches the wait state the bulk',
           '// import measured, after the invocations it measured, with no error, no driver complaint and no end',
           '// of simulation; and that two instances on two partitions give the same digest at 1 and 2 threads.',
           '// What a model DOES is asserted nowhere -- that is the next waves\' work (sim/docs/bulk-import.md).',
           '//',
           '// PROVENANCE: ours.',
           '#include <catch2/catch_test_macros.hpp>', '', '#include "bulk_smoke.hpp"', '',
           'using netlab::refport::bulk_smoke::digest;', 'using netlab::refport::bulk_smoke::run_alone;', '']
    out[out.index('#include "bulk_smoke.hpp"')] = '#include <string>\n#include <vector>\n\n#include "bulk_smoke.hpp"\n#include "netlab/refport/bulk_models.hpp"'
    out.append('// The product registers exactly the models these cases were generated for.')
    out.append('TEST_CASE("bulk smoke: the landed models are the ones measured", "[refport][bulk][smoke]") {')
    out.append('    const std::vector<std::string> expected{%s};' % ', '.join(c_string(m) for m in models))
    out.append('    CHECK(netlab::refport::bulk_model_names() == expected);')
    out.append('}')
    for m in models:
        f = rows[m]['facts']
        if rows[m]['stage'] != 'pass':
            continue  # a child landed with its parent: exercised through the parent's case
        out.append('TEST_CASE("bulk smoke: %s reaches its wait", "[refport][bulk][smoke]") {' % m)
        out.append('    const auto r = run_alone("%s");' % m)
        out.append('    CHECK(r.run_ok);')
        out.append('    CHECK(r.errors.empty());')
        out.append('    CHECK(r.driver_errors.empty());')
        out.append('    CHECK_FALSE(r.ended);')
        out.append('    CHECK(r.state == "%s");' % f['state'])
        out.append('    CHECK(r.invocations == %s);' % f['invocations'])
        out.append('}')
        out.append('TEST_CASE("bulk smoke: %s is the same at 1 and 2 threads", "[refport][bulk][smoke][determinism]") {' % m)
        out.append('    const std::string one = digest("%s", 1);' % m)
        out.append('    CHECK(one == digest("%s", 2));' % m)
        out.append('}')
    # What the reference allocates for the life of the run and never frees: the determinism stage
    # measured it per model (two instances, ASan's leak summary at exit), and the reference has no
    # free for it -- a run ends by ending the process. Suppressed by the model's own file, so a
    # leak of ours made outside a reference frame is still checked.
    leaky = [m for m in models if rows[m]['facts'].get('leaks')]
    out.append('')
    out.append('// Never freed by the reference, as bulk_import.py measure measured each (two instances, at exit):')
    for m in leaky:
        out.append('//   %s: %s' % (m, rows[m]['facts']['leaks']))
    out.append('extern "C" const char* __lsan_default_suppressions();')
    out.append('extern "C" const char* __lsan_default_suppressions() {')
    out.append('    return ""' if not leaky else '    return')
    for m in leaky:
        out.append('        "leak:%s\\n"' % os.path.basename(rows[m]['source']))
    out[-1] += ';'
    out.append('}')
    text = '\n'.join(out) + '\n'
    if write:
        with open(SMOKE, 'w') as fh:
            fh.write(text)
    return text


def main(argv=None):
    argv = list(sys.argv[1:] if argv is None else argv)
    if argv[:1] == ['--check']:
        argv = ['render', '--check'] + argv[1:]
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    sub = parser.add_subparsers(dest='cmd', required=True)
    p = sub.add_parser('measure')
    p.add_argument('--build', required=True)
    p.add_argument('--scratch', required=True)
    p.add_argument('--jobs', type=int, default=8)
    p.add_argument('--link-jobs', type=int, default=0, help='parallel harness links (default: half of --jobs)')
    p.add_argument('--only', default='')
    p.add_argument('--data', default='', help='write the measurement here, not bulk_import.tsv '
                   '(bulk_import_full_export.tsv for the full export)')
    p.add_argument('--keep-harness', action='store_true', help='keep each model\'s harness executable in '
                   'SCRATCH/h/MODEL (0.7 GB apiece: with --only)')
    p.add_argument('--no-zero-init', action='store_true', help='compile the ZERO_INIT files as the rest '
                   '(finding K166): the measurement of what that table changes, never the census')
    p = sub.add_parser('land')
    p.add_argument('--build', required=True, help='a configured build tree: its C flags, for the Clang pass')
    p.add_argument('--exclude', default='')
    p.add_argument('--allow-drop', action='store_true', help='let the landing lose a model that no longer passes')
    p = sub.add_parser('render')
    p.add_argument('--check', action='store_true')
    sub.add_parser('check-generated', help='exit 1 unless the files land generates are what it writes from the '
                   'committed tables (77 when the C++ file could not be checked: no reference installation)')
    args = parser.parse_args(argv)
    if args.cmd == 'measure':
        if args.no_zero_init and not args.data:
            parser.error('--no-zero-init measures something other than the census: give --data')
        if args.keep_harness and not args.only:
            parser.error('--keep-harness keeps 0.7 GB per model: give --only')
        if args.data:
            global DATA
            DATA = os.path.abspath(args.data)
        return measure(args)
    if args.cmd == 'land':
        return land(args)
    if args.cmd == 'check-generated':
        return check_generated(args)
    return cmd_render(args)


if __name__ == '__main__':
    sys.exit(main())
