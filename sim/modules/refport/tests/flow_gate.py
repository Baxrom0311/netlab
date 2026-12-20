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


def counts_for(clang, path, include_dirs, defines):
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
    failures = []
    for name in present:
        got, err = counts_for(clang, os.path.join(src_dir, name), include_dirs, defines)
        if got is None:
            failures.append('%s: did not compile, so nothing was measured' % name)
            continue
        if name not in expected:
            failures.append('%s: ported but not listed in %s -- add it with its measured counts'
                            % (name, os.path.basename(baseline)))
            continue
        want = expected[name]
        for tag in CLASSES:
            g, w = got.get(tag, 0), want.get(tag, 0)
            if g > w:
                failures.append('%s: -W%s rose from %d to %d' % (name, tag, w, g))
                for line in err.splitlines():
                    if '[-W%s]' % tag in line:
                        failures.append('    ' + line.strip())
            elif g < w:
                failures.append('%s: -W%s FELL from %d to %d -- the reference was patched, or the '
                                'gate stopped seeing it; update the baseline and say which'
                                % (name, tag, w, g))
    for name in expected:
        if name not in present:
            failures.append('%s: listed in the baseline but no longer in ref/src/' % name)
    if failures:
        print('flow_gate: FAILED\n  ' + '\n  '.join(failures))
        return 1
    total = sum(sum(v.values()) for v in expected.values())
    print('flow_gate: %d files, %d known sites, none new' % (len(present), total))
    return 0


if __name__ == '__main__':
    sys.exit(main())
