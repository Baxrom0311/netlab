#!/usr/bin/env python3
"""bulk_import.py land records a flow-gate baseline line for every landed file that lacks one,
including a file already in ref/src.

PROVENANCE: ours. The bulk import's second landing (#399) reached main with three reference files
in ref/src and no line for any of them in sim/modules/refport/tests/flow_gate_baseline.txt, and
netlab_refport_flow_gate failed on main until #401 added them. land measured the flow gate only
over the files that run had copied. On that branch land was re-run after a merge that took main's
side of the generated files, baseline included; the three files were already in ref/src, so that
run copied nothing and wrote no line. land now passes every landed .c file, and record_flow_sites
skips the ones the baseline already lists.

Three checks, none needing a build or the reference library:
  1. land, with every step that compiles or writes the product's files stubbed out, hands
     record_flow_sites each landed .c file that is already in ref/src.
  2. record_flow_sites, run for real with the gate's own measurement (clang), adds a line for
     an unlisted file and none for a listed one. It is skipped, and says so, if there is no clang.
  3. land refuses a model whose source ZERO_INIT lists (finding K166): the census compiles it with
     -ftrivial-auto-var-init=zero and the landing would not, so it would land a different file.

    python3 -I sim/tools/opnet/test_bulk_import_land.py
"""
import argparse
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import bulk_import as b  # noqa: E402

FAILURES = []


def check(cond, what):
    if not cond:
        FAILURES.append(what)
        print('FAIL: ' + what)


def land_passes_present_files(tmp):
    ref_src, ref_inc = os.path.join(tmp, 'src'), os.path.join(tmp, 'include')
    os.makedirs(ref_src)
    os.makedirs(ref_inc)
    # Both files of the model's closure are already in ref/src, as after a re-land.
    for f in ('m1.pr.c', 'm1_support.ex.c'):
        open(os.path.join(ref_src, f), 'w').write('/* present */\n')
    rows = {'m1': {'stage': 'pass', 'native': False, 'children': [], 'facts': {},
                   'source': 'fam/m1.pr.c', 'support': ['fam/m1_support.ex.c'], 'headers': []}}
    seen = {}
    saved = {k: getattr(b, k) for k in ('read_data', 'landed_models', 'universe', 'exclusion', 'REF_SRC',
                                         'REF_INCLUDE', 'record_flow_sites', 'write_landed_cpp', 'write_cmake',
                                         'write_smoke', 'clang_classes', 'gcc_release_classes', 'copy_in')}
    try:
        b.read_data = lambda path=None: ({}, rows)
        b.landed_models = lambda meta, r: {'m1'}
        b.universe = lambda: {'m1': {'src': os.path.join(b.STD, 'fam', 'm1.pr.c')}}
        b.exclusion = lambda m: None
        b.REF_SRC, b.REF_INCLUDE = ref_src, ref_inc
        b.record_flow_sites = lambda files, models: seen.update(files=list(files), models=list(models))
        b.write_landed_cpp = lambda *a, **k: None
        b.write_cmake = lambda *a, **k: None
        b.write_smoke = lambda *a, **k: None
        b.clang_classes = lambda *a, **k: {}
        b.gcc_release_classes = lambda *a, **k: {}

        def no_copy(*a, **k):
            raise AssertionError('land copied a file that is already in ref/src')
        b.copy_in = no_copy
        rc = b.land(argparse.Namespace(exclude='', allow_drop=False, build=tmp))
    finally:
        for k, v in saved.items():
            setattr(b, k, v)
    check(rc == 0, 'land returned %r' % (rc,))
    check(sorted(seen.get('files', [])) == ['m1.pr.c', 'm1_support.ex.c'],
          'land handed record_flow_sites %r, not both files already in ref/src' % (seen.get('files'),))
    check(seen.get('models') == ['m1'], 'land handed record_flow_sites the models %r' % (seen.get('models'),))


def land_refuses_zero_init(tmp):
    rows = {'m3': {'stage': 'pass', 'native': False, 'children': [], 'facts': {},
                   'source': 'fam/m3.pr.c', 'support': [], 'headers': []}}
    saved = {k: getattr(b, k) for k in ('read_data', 'landed_models', 'universe', 'exclusion', 'ZERO_INIT', 'copy_in')}
    msg = ''
    try:
        b.read_data = lambda path=None: ({}, rows)
        b.landed_models = lambda meta, r: set()
        b.universe = lambda: {'m3': {'src': os.path.join(b.STD, 'fam', 'm3.pr.c')}}
        b.exclusion = lambda m: None
        b.ZERO_INIT = {'fam/m3.pr.c': ':1 a buffer no attribute writes'}

        def no_copy(*a, **k):
            raise AssertionError('land copied a file before refusing')
        b.copy_in = no_copy
        try:
            b.land(argparse.Namespace(exclude='', allow_drop=False, build=tmp))
        except SystemExit as e:
            msg = str(e)
    finally:
        for k, v in saved.items():
            setattr(b, k, v)
    check('fam/m3.pr.c' in msg and 'K166' in msg and 'a buffer no attribute writes' in msg,
          'land did not refuse a ZERO_INIT model, naming the entry and K166: %r' % msg)


def record_skips_listed(tmp):
    if not (shutil.which('clang') or shutil.which('clang-21')):
        print('SKIP: record_flow_sites for real: no clang on PATH')
        return
    ref_src = os.path.join(tmp, 'src2')
    os.makedirs(ref_src)
    open(os.path.join(ref_src, 'listed.ex.c'), 'w').write('int listed (void) { return 0; }\n')
    # One -Wsometimes-uninitialized site, which the gate counts.
    open(os.path.join(ref_src, 'unlisted.ex.c'), 'w').write(
        'int unlisted (int c) {\n  int v;\n  if (c)\n    v = 1;\n  return v;\n}\n')
    baseline = os.path.join(tmp, 'flow_gate_baseline.txt')
    open(baseline, 'w').write('# a baseline\nlisted.ex.c\n')
    saved = (b.REF_SRC, b.FLOW_BASELINE)
    try:
        b.REF_SRC, b.FLOW_BASELINE = ref_src, baseline
        b.record_flow_sites(['listed.ex.c', 'unlisted.ex.c'], ['m2'])
        b.record_flow_sites(['listed.ex.c', 'unlisted.ex.c'], ['m2'])   # a re-run adds nothing
    finally:
        b.REF_SRC, b.FLOW_BASELINE = saved
    text = open(baseline).read()
    entries = [l.split()[0] for l in text.splitlines() if l.strip() and not l.lstrip().startswith('#')]
    check(entries == ['listed.ex.c', 'unlisted.ex.c'], 'baseline entries after two runs: %r' % entries)
    line = [l for l in text.splitlines() if l.startswith('unlisted.ex.c')]
    check(line and 'sometimes-uninitialized=1' in line[0], 'the unlisted file\'s line: %r' % line)
    check('unlisted.ex.c:5 -Wsometimes-uninitialized' in text or 'unlisted.ex.c:3 -Wsometimes-uninitialized' in text,
          'the site is not named in the block')


def main():
    tmp = tempfile.mkdtemp(prefix='bulk_land_test_')
    try:
        land_passes_present_files(tmp)
        land_refuses_zero_init(tmp)
        record_skips_listed(tmp)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    if FAILURES:
        print('%d check(s) failed' % len(FAILURES))
        return 1
    print('test_bulk_import_land: all checks passed')
    return 0


if __name__ == '__main__':
    sys.exit(main())
