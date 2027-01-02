#!/usr/bin/env python3
"""The census models whose stack buffers finding K166 zero-initialises, run alone at several thread
counts: their digests must be identical.

PROVENANCE: ours. Nothing here is taken from the reference. It drives sim/tools/opnet/bulk_import.py
(measure --only, --keep-harness) over a build tree and the reference installation, then runs each
model's harness (sim/tools/opnet/bulk/harness_main.cpp):

  det        the census's own stage: two instances, 1 thread then 2, in one process
  det-at N   two instances at N threads, one process per N, for every N of --threads

each --repeat times, and requires ONE digest across all of them: every run, every thread count,
both modes (they run the same network). A model whose harness did not link, or whose run did not
finish, is a failure, with its census row's cause.

Finding K166: atm_spvx_conf, tcp_traffic_analyzer and rip_ng (K164) read a string attribute into a
char array on the stack and use it without testing the read; alone in the harness the read fails,
and the string is what the stack held: it changes with whatever ran on that stack before, so between
the two runs of `det` in one process and from one process to the next. The census compiles the three with -ftrivial-auto-var-init=zero (bulk_import.py, ZERO_INIT).
--no-zero-init measures them without it; with --expect-split the script passes only if some digest
DIFFERS, which is how the check is shown able to fail.

    det_sweep.py --build BUILD --scratch DIR [--models a,b] [--threads 1,2,4] [--repeat 3]
                 [--no-zero-init [--expect-split]] [--keep]

Exit 0 when every model has one digest (with --expect-split: when some model has two or more; a
run that did not finish is reported and does not count as a difference), 1 otherwise, and 77
-- ctest's skip -- when the reference installation or the generated sources are not on this machine.
"""
import argparse
import os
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
    p.add_argument('--repeat', type=int, default=3, help='runs of det and of each det-at (default 3)')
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
    # A ZERO_INIT model that refport has since compiled by hand is not a census candidate: measure
    # builds no harness for it, so there is nothing of the census's to sweep. atm_spvx_conf became
    # one when sim/atm-spvc landed (main 7d797a42) and the test failed with "no harness". Named here,
    # not dropped silently; the product's own compile of it is refport's, not this census's.
    in_refport = b.refport_models()
    for m in models:
        if m in in_refport:
            print('det_sweep: not swept: %s is compiled by refport by hand (modules/refport/CMakeLists.txt), '
                  'so the census builds no harness for it' % m)
    models = [m for m in models if m not in in_refport]
    if not models:
        print('det_sweep: FAIL: no model left to sweep (--models %s): every one is compiled by refport' % args.models)
        return 1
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
    failures, crashes, splits = [], [], []
    for m in models:
        mdir = os.path.join(scratch, 'h', m)
        exe = os.path.join(mdir, 'harness')
        row = rows.get(m, {})
        print('%s: census stage %s; %s' % (m, row.get('stage', '?'),
                                           '; '.join(c for c, _d in row.get('causes', [])) or 'no cause'))
        if not os.path.exists(exe):
            for _c, detail in row.get('causes', []):
                for line in (detail or '').strip().splitlines()[-12:]:
                    print('    | ' + line[:300])
            failures.append('%s: no harness (stage %s)' % (m, row.get('stage', '?')))
            continue
        # Every digest of the model, labelled: they must all be one value.
        digests, texts = [], {}
        try:
            for rep in range(1, args.repeat + 1):
                rc, out, err = run(exe, ['det'], mdir, 2 * b.RUN_TIMEOUT)
                d1, d2 = bulk_lines(out, 'det-digest-1'), bulk_lines(out, 'det-digest-2')
                if not d1 or not d2:
                    tail = (err.strip().splitlines() or ['no output'])[-1]
                    print('  run %d, det: did not finish (rc %d): %s' % (rep, rc, tail[:200]))
                    crashes.append('%s: run %d, det did not finish (rc %d)' % (m, rep, rc))
                else:
                    print('  run %d, det (1 then 2 threads, one process): %s / %s' % (rep, d1[0], d2[0]))
                    digests += [('run %d det 1 thread' % rep, d1[0]), ('run %d det 2 threads' % rep, d2[0])]
                    if d1 != d2:
                        diffs = bulk_lines(out, 'det-first-diff-1'), bulk_lines(out, 'det-first-diff-2')
                        if diffs[0] and diffs[1]:
                            print('    first difference: %r / %r' % (diffs[0][0][:160], diffs[1][0][:160]))
                for n in threads:
                    rc, out, err = run(exe, ['det-at', str(n)], mdir, 2 * b.RUN_TIMEOUT)
                    h = bulk_lines(out, 'det-at-%d' % n)
                    if not h or bulk_lines(out, 'done') != ['1']:
                        tail = (err.strip().splitlines() or ['no output'])[-1]
                        print('  run %d, det-at %d: did not finish (rc %d): %s' % (rep, n, rc, tail[:200]))
                        crashes.append('%s: run %d, det-at %d did not finish (rc %d)' % (m, rep, n, rc))
                        continue
                    print('  run %d, det-at %d: %s' % (rep, n, h[0]))
                    label = 'run %d det-at %d' % (rep, n)
                    digests.append((label, h[0]))
                    texts[label] = bulk_lines(out, 'digest-line')
        finally:
            if not args.keep and os.path.exists(exe):
                os.remove(exe)
        values = sorted(set(v for _l, v in digests))
        if len(values) > 1:
            print('  %d different digests in %d: %s' % (len(values), len(digests), '; '.join(
                '%s = %s' % (lab, v) for lab, v in digests)))
            full = [lab for lab, _v in digests if lab in texts]
            for lab in full[1:]:
                if texts[lab] != texts[full[0]]:
                    print('    %s differs from %s at %s' % (lab, full[0], first_diff(texts[full[0]], texts[lab])))
                    break
            splits.append('%s: %d different digests in %d' % (m, len(values), len(digests)))
        elif values:
            print('  one digest in %d: %s' % (len(digests), values[0]))
    print('det_sweep: %s, %s at threads %s, %d run%s each' % (side, ', '.join(models), args.threads, args.repeat,
                                                             '' if args.repeat == 1 else 's'))
    for f in failures:
        print('FAIL: ' + f)
    if failures:
        return 1
    if args.expect_split:
        for c in crashes:
            print('crashed (not counted as a split): ' + c)
        if splits:
            print('det_sweep: digests differ, as expected without ZERO_INIT: ' + '; '.join(splits))
            return 0
        print('FAIL: no digest differed without ZERO_INIT: the check was not shown able to fail here')
        return 1
    for s_ in crashes + splits:
        print('FAIL: ' + s_)
    if crashes or splits:
        return 1
    print('det_sweep: every digest identical')
    return 0


if __name__ == '__main__':
    sys.exit(main())
