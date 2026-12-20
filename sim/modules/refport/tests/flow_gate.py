#!/usr/bin/env python3
"""Clang's flow analysis over the ported reference C, as a gate.

WHY THIS EXISTS, and what it does and does not cover -- read this before trusting it.

Finding K14 is that eleven procedures of ip/ip_addr_v4.ex.c return a variable the switch default
never assigned.  The thing that made it a finding about US rather than about the reference is that
**neither sanitizer this tree runs can see that class**: the variable is a live automatic object,
so reading it is not a memory error (ASan) and not a form of undefined behaviour that
-fsanitize=undefined instruments.  MemorySanitizer is the sanitizer that does see it, and it cannot
be combined with AddressSanitizer, so a green ASan+UBSan run over ported reference C was never
evidence about uninitialised reads.  A separate MSan build was measured and is not available on this
machine (see tests/flow_gate_baseline.txt for that measurement).  Clang's flow analysis is what
found all eleven, so this makes it a check that runs instead of a note in a document.

COVERS: every .c under ref/src/ -- the reference C compiled into this product -- for
  -Wuninitialized              a read the compiler proves is uninitialised
  -Wsometimes-uninitialized    a read uninitialised on at least one path the compiler can see
  -Wconditional-uninitialized  a read uninitialised on a path the compiler cannot rule out;
                               NOT in -Wall or -Wextra, so the project's own warning bar has never
                               run it, and it finds four sites in this tree that nothing else did
  -Wreturn-type                a non-void path with no return

DOES NOT COVER:
  * our own C++.  GCC's -Wmaybe-uninitialized is in -Wextra and therefore already in the project's
    -Werror bar, which is the equivalent check for those files; Clang's -Wconditional-uninitialized
    over the module's C++ is measured clean and is not gated here, because it is not part of either
    compiler's default bar and a gate nobody can reproduce from the build is worse than none.
  * a read the compiler cannot see at all -- through a pointer, across a translation unit, or out of
    a union.  Flow analysis is intraprocedural.  Only MSan closes that, and MSan is unavailable.
  * anything about whether the reference's answer is RIGHT.  This is about reading a variable that
    was never written, nothing else.

It is a RATCHET, not a zero: the counts below are the reference's own defects and this product does
not patch them (AGENTS.md section 7).  The gate fails when a count RISES, when a file in ref/src/ is
not listed, or when a listed file is gone -- so porting a new reference file with an uninitialised
read of its own cannot pass quietly, and neither can relaxing a warning away.
"""
import os
import re
import subprocess
import sys

CLASSES = ('uninitialized', 'sometimes-uninitialized', 'conditional-uninitialized', 'return-type')
FLAGS = ['-Wno-everything'] + ['-W' + c for c in CLASSES]


def counts_for(clang, path, include_dirs, defines, quiet=False):
    cmd = [clang, '-fsyntax-only', '-std=gnu11'] + FLAGS
    for d in include_dirs:
        cmd += ['-I', d]
    cmd += ['-I', os.path.dirname(path)]
    cmd += ['-D' + d for d in defines]
    cmd.append(path)
    proc = subprocess.run(cmd, capture_output=True, text=True,
                          env=dict(os.environ, LC_ALL='C'))
    found = {}
    for tag in re.findall(r'\[-W([a-z-]+)\]', proc.stderr):
        if tag in CLASSES:
            found[tag] = found.get(tag, 0) + 1
    # A hard error means the gate measured nothing, which must not read as clean.
    if 'error:' in proc.stderr:
        if quiet:   # the self-test breaks a compile ON PURPOSE; its noise is not a diagnostic.
            return None, proc.stderr
        print('flow_gate: %s did not compile:' % os.path.basename(path), file=sys.stderr)
        print('\n'.join(l for l in proc.stderr.splitlines() if 'error:' in l)[:2000], file=sys.stderr)
        return None, proc.stderr
    return found, proc.stderr


def parse_baseline(path):
    expected = {}
    with open(path, encoding='utf-8') as fh:
        for line in fh:
            line = line.split('#', 1)[0].strip()
            if not line:
                continue
            parts = line.split()
            name = parts[0]
            expected[name] = {}
            for item in parts[1:]:
                tag, _, n = item.rpartition('=')
                expected[name][tag] = int(n)
    return expected


def compare(measured, expected, present):
    """The whole verdict, as a list of complaints. Pure, so the self-test can drive it."""
    failures = []
    for name in present:
        got = measured.get(name)
        if got is None:
            failures.append('%s: did not compile, so nothing was measured' % name)
            continue
        if name not in expected:
            failures.append('%s: ported but not listed in the baseline -- add it with its '
                            'measured counts' % name)
            continue
        want = expected[name]
        for tag in CLASSES:
            g, w = got.get(tag, 0), want.get(tag, 0)
            if g > w:
                failures.append('%s: -W%s rose from %d to %d' % (name, tag, w, g))
            elif g < w:
                failures.append('%s: -W%s FELL from %d to %d -- the reference was patched, or the '
                                'gate stopped seeing it; update the baseline and say which'
                                % (name, tag, w, g))
    for name in expected:
        if name not in present:
            failures.append('%s: listed in the baseline but no longer in ref/src/' % name)
    return failures


def self_test(measured, expected, present, clang, src_dir):
    """Can this gate go RED?

    A check that cannot fail is not a check -- the same defect class as the ASan+UBSan blindness
    this gate exists to cover, and as a `ninja | grep | head` pipeline that exits 0 because `head`
    closed the pipe. So the gate proves on EVERY run that each of its four verdicts still fires,
    rather than resting on someone having tried it by hand once. Returns the verdicts that did NOT
    fire; an empty list is the pass.
    """
    import copy
    broken = []
    # 1. a count that rose -- the case a newly ported defect takes.
    for name, want in expected.items():
        for tag in CLASSES:
            if want.get(tag, 0) > 0:
                lowered = copy.deepcopy(expected)
                lowered[name][tag] -= 1
                if not compare(measured, lowered, present):
                    broken.append('a risen count was not reported (%s -W%s)' % (name, tag))
                break
        else:
            continue
        break
    else:
        broken.append('no baseline entry has a nonzero count, so the risen-count verdict is untested')
    # 2. a ported file nobody listed.
    if present:
        dropped = {k: v for k, v in expected.items() if k != present[0]}
        if not compare(measured, dropped, present):
            broken.append('an unlisted ported file was not reported')
    # 3. a baseline entry whose file is gone.
    ghost = dict(expected)
    ghost['no_such_file.ex.c'] = {}
    if not compare(measured, ghost, present):
        broken.append('a baseline entry with no file was not reported')
    # 4. a file that did not compile must read as FAILED, never as clean. Measured for real, on one
    #    file with the include path removed, because this is the verdict a silent pass would hide.
    if present:
        got, _ = counts_for(clang, os.path.join(src_dir, present[0]), [], [], quiet=True)
        if got is not None:
            broken.append('a file that cannot compile was measured as if it had')
        elif not compare({present[0]: None}, expected, [present[0]]):
            broken.append('a file that did not compile was not reported')
    return broken


def main():
    clang, src_dir, baseline, includes, defines = (
        sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4].split(';'), sys.argv[5].split(';'))
    if not clang or subprocess.run([clang, '--version'], capture_output=True).returncode != 0:
        print('flow_gate: no clang, skipping')
        return 77  # ctest SKIP_RETURN_CODE
    include_dirs = [d for d in includes if d]
    defines = [d for d in defines if d]
    expected = parse_baseline(baseline)
    present = sorted(f for f in os.listdir(src_dir) if f.endswith('.c'))
    measured = {}
    detail = {}
    for name in present:
        got, err = counts_for(clang, os.path.join(src_dir, name), include_dirs, defines)
        measured[name] = got
        detail[name] = err
    failures = compare(measured, expected, present)
    if failures:
        for name in present:
            for line in detail.get(name, '').splitlines():
                if 'warning:' in line:
                    failures.append('    ' + line.strip())
        print('flow_gate: FAILED\n  ' + '\n  '.join(failures))
        return 1
    broken = self_test(measured, expected, present, clang, src_dir)
    if broken:
        print('flow_gate: the gate itself cannot fail, which makes its pass meaningless:\n  '
              + '\n  '.join(broken))
        return 1
    total = sum(sum(v.values()) for v in expected.values())
    print('flow_gate: %d files, %d known sites, none new; all four verdicts still fire'
          % (len(present), total))
    return 0


if __name__ == '__main__':
    sys.exit(main())
