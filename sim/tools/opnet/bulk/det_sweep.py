#!/usr/bin/env python3
"""The census models whose stack buffers finding K166 zero-initialises, run alone at several thread
counts: their digests must be identical.

PROVENANCE: ours. Nothing here is taken from the reference. It drives sim/tools/opnet/bulk_import.py
(measure --only, --keep-harness) over a build tree and the reference installation, then runs each
model's harness (sim/tools/opnet/bulk/harness_main.cpp):

  det        the census's own stage: two instances, 1 thread then 2, in one process
  det-at N   two instances at N threads, one process per N, for every N of --threads

and compares every digest with the first. A model whose harness did not link is a failure, with
its census row's cause.

Finding K166: atm_spvx_conf, tcp_traffic_analyzer and rip_ng (K164) read a string attribute into a
char array on the stack and use it without testing the read; alone in the harness the read fails,
and the string is what the stack held, which differs between the main thread and a worker. The
census compiles the three with -ftrivial-auto-var-init=zero (bulk_import.py, ZERO_INIT).
--no-zero-init measures them without it; with --expect-split the script passes only if some digest
DIFFERS, which is how the check is shown able to fail.

    det_sweep.py --build BUILD --scratch DIR [--models a,b] [--threads 1,2,4] [--no-zero-init
                 [--expect-split]] [--keep]

Exit 0 when the digests agree (with --expect-split: when at least one differs), 1 otherwise, and 77
-- ctest's skip -- when the reference installation or the generated sources are not on this machine.
"""
import argparse
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import bulk_import as b  # noqa: E402


def zero_init_models():
    return sorted(os.path.basename(k.split(':', 1)[-1])[:-len('.pr.c')] for k in b.ZERO_INIT)


def run(exe, mode, mdir, timeout):
    env = dict(os.environ, LC_ALL='C', ASAN_OPTIONS='detect_leaks=0:allocator_may_return_null=1',
               UBSAN_OPTIONS='print_stacktrace=1')
    try:
        p = subprocess.run([exe] + mode, capture_output=True, text=True, errors='replace', env=env, cwd=mdir,
                           timeout=timeout)
        return p.returncode, p.stdout, p.stderr
    except subprocess.TimeoutExpired:
        return -1, '', 'timed out after %d s' % timeout


def bulk_lines(out, key):
    return [line[len('BULK ') + len(key) + 1:] for line in out.splitlines() if line.startswith('BULK %s ' % key)]


def first_diff(a, b_):
    for i, (x, y) in enumerate(zip(a, b_)):
        if x != y:
            return 'line %d: %r / %r' % (i + 1, x[:160], y[:160])
    return 'lengths %d / %d lines' % (len(a), len(b_))


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    p.add_argument('--build', required=True)
    p.add_argument('--scratch', required=True)
    p.add_argument('--models', default=','.join(zero_init_models()))
    p.add_argument('--threads', default='1,2,4')
    p.add_argument('--no-zero-init', action='store_true')
    p.add_argument('--expect-split', action='store_true')
    p.add_argument('--keep', action='store_true', help='keep the harness executables (0.7 GB apiece)')
    p.add_argument('--jobs', type=int, default=4)
    args = p.parse_args(argv)
    if args.expect_split and not args.no_zero_init:
        p.error('--expect-split is the before side: give --no-zero-init')
    for d in (b.STD, b.GEN):
        if not os.path.isdir(d):
            print('det_sweep: SKIP: %s is not on this machine (NETLAB_OPNET_STD / NETLAB_OPNET_GENERATED)' % d)
            return 77
    models = [m for m in args.models.split(',') if m]
    threads = [int(t) for t in args.threads.split(',') if t]
    scratch = os.path.abspath(args.scratch)
    os.makedirs(scratch, exist_ok=True)
    data = os.path.join(scratch, 'census-%s.tsv' % ('no-zero-init' if args.no_zero_init else 'zero-init'))
    cmd = [sys.executable, '-I', os.path.join(os.path.dirname(HERE), 'bulk_import.py'), 'measure',
           '--build', args.build, '--scratch', scratch, '--jobs', str(args.jobs), '--only', ','.join(models),
           '--data', data, '--keep-harness'] + (['--no-zero-init'] if args.no_zero_init else [])
    print('det_sweep: %s' % ' '.join(cmd[2:]), flush=True)
    rc = subprocess.run(cmd).returncode
    if rc != 0:
        print('det_sweep: FAIL: bulk_import.py measure returned %d' % rc)
        return 1
    _meta, rows = b.read_data(data)
    side = 'without ZERO_INIT (--no-zero-init)' if args.no_zero_init else 'with ZERO_INIT'
    failures, splits = [], []
    for m in models:
        mdir = os.path.join(scratch, 'h', m)
        exe = os.path.join(mdir, 'harness')
        row = rows.get(m, {})
        print('%s: census stage %s; %s' % (m, row.get('stage', '?'),
                                           '; '.join(c for c, _d in row.get('causes', [])) or 'no cause'))
        if not os.path.exists(exe):
            failures.append('%s: no harness (stage %s)' % (m, row.get('stage', '?')))
            continue
        try:
            rc, out, err = run(exe, ['det'], mdir, 2 * b.RUN_TIMEOUT)
            ident = bulk_lines(out, 'det-identical')
            d1, d2 = bulk_lines(out, 'det-digest-1'), bulk_lines(out, 'det-digest-2')
            print('  det (1 then 2 threads, one process): %s / %s, identical %s' % (
                d1[0] if d1 else '-', d2[0] if d2 else '-', ident[0] if ident else '- (rc %d)' % rc))
            if ident != ['1']:
                splits.append('%s: det %s' % (m, ident[0] if ident else 'did not finish: rc %d' % rc))
                diffs = bulk_lines(out, 'det-first-diff-1'), bulk_lines(out, 'det-first-diff-2')
                if diffs[0]:
                    print('    first difference: %r / %r' % (diffs[0][0][:160], diffs[1][0][:160]))
            ref = None
            for n in threads:
                rc, out, err = run(exe, ['det-at', str(n)], mdir, 2 * b.RUN_TIMEOUT)
                h = bulk_lines(out, 'det-at-%d' % n)
                lines = bulk_lines(out, 'digest-line')
                if not h or bulk_lines(out, 'done') != ['1']:
                    tail = (err.strip().splitlines() or ['no output'])[-1]
                    print('  det-at %d: did not finish (rc %d): %s' % (n, rc, tail[:200]))
                    splits.append('%s: det-at %d did not finish (rc %d)' % (m, n, rc))
                    continue
                print('  det-at %d: %s' % (n, h[0]))
                if ref is None:
                    ref = (n, lines)
                elif lines != ref[1]:
                    print('    differs from %d threads at %s' % (ref[0], first_diff(ref[1], lines)))
                    splits.append('%s: %d threads differ from %d' % (m, n, ref[0]))
        finally:
            if not args.keep and os.path.exists(exe):
                os.remove(exe)
    print('det_sweep: %s, %s at threads %s' % (side, ', '.join(models), args.threads))
    for f in failures:
        print('FAIL: ' + f)
    if failures:
        return 1
    if args.expect_split:
        if splits:
            print('det_sweep: split, as expected without ZERO_INIT: ' + '; '.join(splits))
            return 0
        print('FAIL: no digest differed without ZERO_INIT: the check was not shown able to fail here')
        return 1
    if splits:
        for s in splits:
            print('FAIL: ' + s)
        return 1
    print('det_sweep: every digest identical')
    return 0


if __name__ == '__main__':
    sys.exit(main())
