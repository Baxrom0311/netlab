#!/usr/bin/env python3
"""How much of the reference's model source compiles against our kernel header, and why not.

The reference installation ships its model sources and all of its model headers but none of its
kernel include tree, so every .ex.c and .pr.c in it opens with `#include <opnet.h>` against a file
that is not there. `sim/modules/refport/include/opnet.h` is our reconstruction of that file. This
tool measures what the reconstruction reaches.

Four passes, each answering a different question:

  closure  Which headers does each source need, and which of those does the installation have?
           No compiler runs. This is how the next file to port gets chosen: a source whose whole
           include closure resolves is a candidate, one that needs six absent headers is not.
  cpp      Does the preprocessor finish? Answers "does the include closure resolve", nothing more.
  syntax   Does `gcc -fsyntax-only` finish? Answers "are the names and types declared".
  warn     The same, under the project's own warning bar with -Werror. Answers "would this file be
           allowed into the build", which is a strictly higher bar than syntax and the one
           sim/modules/refport/CMakeLists.txt holds ref/src/ to.
  arity    For named op_* procedures, how many arguments does the reference actually pass, with
           sample call sites. This is how a declaration's shape gets settled rather than guessed.

PASSING A PASS IS NOT THE NEXT THING UP.
  * Clearing `cpp` means the preprocessor found every header. It says nothing about whether a
    single name is declared.
  * Clearing `syntax` means every name and type is declared and every call type-checks. It says
    nothing about whether the code links, runs, or computes what the reference computes. The shim
    in sim/modules/refport defines procedures with no analogue in this product as aborts that name
    themselves, precisely so that a file which clears `syntax` and then calls one stops loudly
    instead of returning a plausible zero.
  * Clearing `warn` means it would survive the build's own flags. It still says nothing about
    behaviour.
  * A file is PORTED when it is compiled into the product and a test exercises it. This tool
    cannot measure that at all: read sim/modules/refport/CMakeLists.txt for the list. A count from
    this tool is an upper bound on the work already done, never a claim about it.

Usage:
    python3 sim/tools/opnet/port_gap.py ~/opnet_std/std \\
        --include sim/modules/refport/include
    python3 sim/tools/opnet/port_gap.py ~/opnet_std/std \\
        --include sim/modules/refport/include --mode closure --top 20
    python3 sim/tools/opnet/port_gap.py ~/opnet_std/std --mode arity \\
        --names op_pk_nfd_set,op_sim_end,op_prg_odb_print_major

--include takes one or more directories, colon-separated or repeated; they go on the compiler's
include path ahead of the installation's own include/ directory, so a reconstructed header wins
over a same-named one that happens to ship. The source file's own directory goes last, which is
what makes a `#include "local.h"` next to it resolve.
"""

import argparse
import collections
import concurrent.futures
import os
import re
import subprocess
import sys

SOURCE_SUFFIXES = ('.ex.c', '.pr.c')
# Headers it is correct not to find in the installation: the C library's own.
LIBC_HEADERS = {
    'assert.h', 'ctype.h', 'errno.h', 'float.h', 'limits.h', 'locale.h', 'math.h', 'memory.h',
    'setjmp.h', 'signal.h', 'stdarg.h', 'stddef.h', 'stdint.h', 'stdio.h', 'stdlib.h', 'string.h',
    'time.h', 'unistd.h', 'wchar.h', 'wctype.h',
}

INCLUDE_RE = re.compile(rb'^[ \t]*#[ \t]*include[ \t]*[<"]([^">]+)[">]', re.M)

# gcc quotes identifiers with U+2018/U+2019 under most locales and with ASCII under LC_ALL=C. The
# tool forces LC_ALL=C, and still accepts both, because a diagnostic format is not a contract.
_Q = "['\u2018\u2019]"
MISSING_HEADER_RE = re.compile(r"fatal error: ([^:]+): No such file")
DIAG_RES = (
    ('unknown type', re.compile(r"error: unknown type name %s([A-Za-z_][A-Za-z0-9_]*)%s" % (_Q, _Q))),
    ('undeclared identifier', re.compile(r"error: %s([A-Za-z_][A-Za-z0-9_]*)%s undeclared" % (_Q, _Q))),
    ('implicit function', re.compile(
        r"error: implicit declaration of function %s([A-Za-z_][A-Za-z0-9_]*)%s" % (_Q, _Q))),
)
ERROR_LINE_RE = re.compile(r" error: (.*)")


# ---------------------------------------------------------------------------------------------
# Scanning reference C.
#
# The scanner below skips string literals, character literals and comments. That is not a detail:
# a first version of this logic split arguments on every comma at depth one and reported
# op_sim_end as taking 3 to 6 arguments, because the reference's message strings are full of
# commas ("Hello, world" became two arguments). With literals skipped it takes exactly 4, at all
# 741 call sites. Any counting over this corpus that does not skip literals is wrong in the same
# direction: it inflates the arity of every procedure that takes prose.
# ---------------------------------------------------------------------------------------------

def _skip_literal(text, i):
    """i points at a quote; return the index just past the closing quote."""
    quote = text[i]
    i += 1
    while i < len(text):
        if text[i] == '\\':
            i += 2
            continue
        if text[i] == quote:
            return i + 1
        i += 1
    return i


def _skip_comment(text, i):
    """i points at '/' of a comment opener; return the index just past the comment, or None."""
    if text.startswith('/*', i):
        end = text.find('*/', i + 2)
        return len(text) if end < 0 else end + 2
    if text.startswith('//', i):
        end = text.find('\n', i)
        return len(text) if end < 0 else end
    return None


def split_call_arguments(text, open_paren):
    """Arguments of the call whose '(' is at open_paren, or None if it is unbalanced.

    Literals and comments are skipped, so a comma inside a message string is not a separator.
    """
    depth = 1
    i = open_paren + 1
    start = i
    args = []
    while i < len(text):
        c = text[i]
        if c in '"\'':
            i = _skip_literal(text, i)
            continue
        if c == '/':
            nxt = _skip_comment(text, i)
            if nxt is not None:
                i = nxt
                continue
        if c == '(':
            depth += 1
        elif c == ')':
            depth -= 1
            if depth == 0:
                args.append(text[start:i])
                return [a.strip() for a in args]
        elif c == ',' and depth == 1:
            args.append(text[start:i])
            start = i + 1
        i += 1
    return None


# ---------------------------------------------------------------------------------------------

def find_sources(root):
    include_dir = os.path.join(root, 'include')
    out = []
    for dirpath, _dirnames, filenames in os.walk(root):
        if dirpath == include_dir or dirpath.startswith(include_dir + os.sep):
            continue
        for name in filenames:
            if name.endswith(SOURCE_SUFFIXES):
                out.append(os.path.join(dirpath, name))
    out.sort()
    return out


def read_includes(path, cache):
    if path in cache:
        return cache[path]
    try:
        with open(path, 'rb') as handle:
            data = handle.read()
    except OSError:
        cache[path] = []
        return []
    names = [os.path.basename(m.group(1).decode('latin1')) for m in INCLUDE_RE.finditer(data)]
    cache[path] = names
    return names


def include_closure(path, search_dirs, cache):
    """(resolved, unresolved) header basenames reachable from `path`.

    Textual, not a preprocessor run: #if/#ifdef are ignored, so this over-approximates. It is for
    ranking candidates, not for deciding whether something compiles -- that is what `cpp` is for.
    """
    resolved, unresolved = set(), set()
    stack = [path]
    while stack:
        current = stack.pop()
        for header in read_includes(current, cache):
            if header in resolved or header in unresolved:
                continue
            found = None
            for directory in search_dirs:
                candidate = os.path.join(directory, header)
                if os.path.isfile(candidate):
                    found = candidate
                    break
            if found:
                resolved.add(header)
                stack.append(found)
            else:
                unresolved.add(header)
    return resolved, unresolved


# The project's warning bar, from sim/CMakeLists.txt's netlab_warnings target. The `warn` pass
# applies it; every other pass suppresses warnings entirely.
WARNING_BAR = ('-Wall', '-Wextra', '-Wpedantic', '-Wshadow', '-Wconversion', '-Werror')

# Mirrors target_compile_definitions in sim/modules/refport/CMakeLists.txt. include/opnet.h now
# includes the reference's own vos.h, and vos.h:31 is an #error without a host macro, so every
# source needs this: without it the cpp pass reports 1 of 555 rather than 484. It is a default and
# not a --cflags argument on purpose, so that this tool and the build cannot disagree about it.
# OPD_PARALLEL joined it on 2026-12-21, which is a FIX and not a new choice: the refport target has
# set it since #215 and this harness did not, so for six days every figure it reported described a
# configuration nobody builds. That is the defect the sentence above was written to prevent -- the
# defines are defaults here, and not --cflags arguments, precisely so that the tool and the build
# cannot disagree -- and the invariant held only as long as someone remembered to change both. The
# figures that moved: `syntax` 421 -> 424 and `warn` 130 -> 132 over the whole corpus, and the
# CEILING, the count with every header gap closed, 476 -> 473.
# OPD_PARALLEL is the second entry for the same reason as the host macro. It mirrors
# CMakeLists.txt, which has set it since #215, and it is the configuration this simulator IS -- a
# partitioned parallel DES -- which the reference's headers branch on. Both live in ONE tuple
# rather than in two constants appended separately, because #216 and this branch each found the
# same gap independently and each added it its own way; the merge of the two kept this branch's
# rename and the other's two appends, leaving HOST_DEFINE undefined. One tuple cannot split again.
# OPD_DES joined it on 2026-12-31 (sim/shim-ovis-ets, finding K240), in the same commit as the
# target's: the macro op_mko sets for every simulation compile, which the kernel's opnet.h, p_ets.h,
# ets_api.h and ovis*.h branch on, and ip_addr_v4.ex.c's two error procedures with them.
# VOSD_NO_FIN= joined it on 2026-12-31 (finding K243): opnet.h had always set it, but only for a file
# that reached opnet.h before vos.h; the target now sets it for every file, and so does this.
HOST_DEFINES = ('-DHOST_PC_INTEL_LINUX', '-DOPD_PARALLEL', '-DOPD_DES', '-DVOSD_NO_FIN=')


def compiler_command(mode, path, include_dirs, reference_include, compiler, extra):
    cmd = [compiler]
    cmd += ['-E', '-o', os.devnull] if mode == 'cpp' else ['-fsyntax-only']
    # -std=gnu11: the reference's C is pre-C99 in places and relies on GNU extensions. -w: this
    # tool counts errors, and the warning noise of 2008 C would bury them.
    #
    # -w cannot be undone by a later -Wall, so passing the warning bar through --cflags measures
    # nothing: gcc reports 0 errors on a file that raises 17 without -w. That is why `warn` is a
    # mode here rather than a flag combination -- the figure was unmeasurable with this tool until
    # 2026-12-20, and sim/modules/refport/CMakeLists.txt's per-file counts came from gcc by hand.
    cmd += ['-std=gnu11']
    cmd += list(WARNING_BAR) if mode == 'warn' else ['-w']
    for directory in include_dirs:
        cmd += ['-I', directory]
    cmd += ['-I', reference_include, '-I', os.path.dirname(path)]
    cmd += list(HOST_DEFINES)
    cmd += list(extra)
    cmd.append(path)
    return cmd


def run_one(args):
    mode, path, include_dirs, reference_include, compiler, extra, timeout = args
    cmd = compiler_command(mode, path, include_dirs, reference_include, compiler, extra)
    env = dict(os.environ, LC_ALL='C')
    try:
        proc = subprocess.run(cmd, capture_output=True, text=True, timeout=timeout, env=env)
    except subprocess.TimeoutExpired:
        return path, 124, 'port_gap: timed out after %ds\n' % timeout
    return path, proc.returncode, proc.stderr


def classify(stderr):
    """(bucket, identifier or None) for the first error in `stderr`."""
    missing = MISSING_HEADER_RE.search(stderr)
    if missing:
        return 'missing header: ' + missing.group(1), None
    for line in stderr.splitlines():
        for bucket, pattern in DIAG_RES:
            match = pattern.search(line)
            if match:
                return bucket, match.group(1)
        error = ERROR_LINE_RE.search(line)
        if error:
            # Collapse quoted spellings so that one message shape is one bucket.
            return re.sub(r'%s[^%s]*%s' % (_Q, _Q, _Q), 'X', error.group(1))[:70], None
    return 'failed with no error line', None


def compile_pass(mode, sources, include_dirs, reference_include, compiler, extra, jobs, timeout):
    passed, failed = [], {}
    work = [(mode, p, include_dirs, reference_include, compiler, extra, timeout) for p in sources]
    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as pool:
        for path, code, stderr in pool.map(run_one, work):
            if code == 0:
                passed.append(path)
            else:
                failed[path] = stderr
    return passed, failed


def report_compile_pass(name, question, root, sources, passed, failed, top, list_passed):
    print('== pass %s -- %s' % (name, question))
    print('   sources %d   clear %d   fail %d' % (len(sources), len(passed), len(failed)))
    by_kind = collections.Counter(f.endswith('.pr.c') for f in sources)
    clear_kind = collections.Counter(f.endswith('.pr.c') for f in passed)
    print('   .ex.c %d of %d   .pr.c %d of %d'
          % (clear_kind[False], by_kind[False], clear_kind[True], by_kind[True]))
    if list_passed:
        for path in passed:
            print('   clear: ' + os.path.relpath(path, root))
    buckets = collections.Counter()
    identifiers = collections.Counter()
    for stderr in failed.values():
        bucket, identifier = classify(stderr)
        buckets[bucket] += 1
        if identifier:
            identifiers[identifier] += 1
    if buckets:
        print('   -- why the rest fail (first error per file) --')
        for bucket, count in buckets.most_common(top):
            print('   %6d  %s' % (count, bucket))
    if identifiers:
        print('   -- the name in that first error --')
        for identifier, count in identifiers.most_common(top):
            print('   %6d  %s' % (count, identifier))
    print()


def closure_pass(root, sources, include_dirs, top, list_all):
    reference_include = os.path.join(root, 'include')
    search_dirs = list(include_dirs) + [reference_include]
    cache = {}
    rows = []
    for path in sources:
        resolved, unresolved = include_closure(path, search_dirs, cache)
        blocking = sorted(h for h in unresolved if h not in LIBC_HEADERS)
        rows.append((len(blocking), len(resolved), os.path.getsize(path),
                     os.path.relpath(path, root), blocking))
    rows.sort()
    clear = [r for r in rows if r[0] == 0]
    print('== pass closure -- which headers does each source need, and are they there?')
    print('   sources %d   whole closure resolves %d' % (len(rows), len(clear)))
    print('   (textual: #if and #ifdef are ignored, so this over-approximates what is needed)')
    blockers = collections.Counter()
    for row in rows:
        for header in row[4]:
            blockers[header] += 1
    print('   -- absent headers, by how many sources reach them --')
    for header, count in blockers.most_common(top):
        print('   %6d  %s' % (count, header))
    print('   -- candidates to port next: closure resolves, smallest first --')
    for row in (rows if list_all else clear[:top]):
        print('   %4d absent  %3d headers  %8d bytes  %s%s'
              % (row[0], row[1], row[2], row[3], ('  needs: ' + ' '.join(row[4])) if row[4] else ''))
    print()


def arity_pass(root, names, top):
    wanted = set(names)
    call_re = re.compile(r'\b(op_[a-z0-9_]+)\s*\(')
    counts = collections.defaultdict(collections.Counter)
    samples = collections.defaultdict(list)
    for dirpath, _dirnames, filenames in os.walk(root):
        for name in filenames:
            if not (name.endswith('.c') or name.endswith('.h')):
                continue
            path = os.path.join(dirpath, name)
            try:
                with open(path, encoding='latin1') as handle:
                    text = handle.read()
            except OSError:
                continue
            for match in call_re.finditer(text):
                procedure = match.group(1)
                if wanted and procedure not in wanted:
                    continue
                args = split_call_arguments(text, match.end() - 1)
                if args is None:
                    continue
                if len(args) == 1 and args[0] == '':
                    args = []
                counts[procedure][len(args)] += 1
                if len(samples[procedure]) < 3:
                    samples[procedure].append(
                        '%s:%d  %s (%s)'
                        % (os.path.relpath(path, root), text.count('\n', 0, match.start()) + 1,
                           procedure, ', '.join(a.replace('\n', ' ')[:40] for a in args)))
    print('== pass arity -- how many arguments the reference really passes')
    print('   (string literals, character literals and comments are skipped; counting without')
    print('    that inflates every procedure that takes prose -- see the note in this file)')
    for procedure in sorted(counts):
        print('   %s  %s' % (procedure, dict(sorted(counts[procedure].items()))))
        for sample in samples[procedure][:top]:
            print('       ' + sample)
    print()


def main(argv=None):
    parser = argparse.ArgumentParser(
        description='Measure how much reference model source clears our reconstructed opnet.h.')
    parser.add_argument('reference', help='the reference installation root, e.g. ~/opnet_std/std')
    parser.add_argument('--include', action='append', default=[], metavar='DIR[:DIR...]',
                        help='include directories to put ahead of the installation (repeatable)')
    parser.add_argument('--mode', default='all',
                        choices=('all', 'closure', 'cpp', 'syntax', 'warn', 'arity'))
    parser.add_argument('--names', default='',
                        help='comma-separated op_* names for --mode arity (default: every one)')
    parser.add_argument('--jobs', type=int, default=8, help='parallel compiler invocations')
    parser.add_argument('--timeout', type=int, default=300, help='seconds per compiler invocation')
    parser.add_argument('--compiler', default=os.environ.get('CC', 'gcc'))
    parser.add_argument('--top', type=int, default=25, help='how many rows per table')
    parser.add_argument('--list', action='store_true',
                        help='list every file, not just the summary tables')
    parser.add_argument('--cflags', default='', help='extra flags, space separated')
    args = parser.parse_args(argv)

    root = os.path.abspath(os.path.expanduser(args.reference))
    if not os.path.isdir(root):
        parser.error('no such directory: %s' % root)
    reference_include = os.path.join(root, 'include')

    include_dirs = []
    for entry in args.include:
        for part in entry.split(':'):
            if part:
                include_dirs.append(os.path.abspath(os.path.expanduser(part)))
    extra = args.cflags.split()

    sources = find_sources(root)
    print('reference root: %s' % root)
    print('include path:   %s' % (' '.join(include_dirs) or '(none but the installation)'))
    print('compiler:       %s' % args.compiler)
    print('sources:        %d  (%d .ex.c, %d .pr.c)'
          % (len(sources),
             sum(1 for s in sources if s.endswith('.ex.c')),
             sum(1 for s in sources if s.endswith('.pr.c'))))
    print()

    if args.mode == 'arity':
        arity_pass(root, [n for n in args.names.split(',') if n], args.top)
        return 0

    if args.mode in ('all', 'closure'):
        closure_pass(root, sources, include_dirs, args.top, args.list)
    if args.mode in ('all', 'cpp'):
        passed, failed = compile_pass('cpp', sources, include_dirs, reference_include,
                                      args.compiler, extra, args.jobs, args.timeout)
        report_compile_pass('cpp', 'does the preprocessor finish? (include closure only)',
                            root, sources, passed, failed, args.top, args.list)
    if args.mode in ('all', 'syntax'):
        passed, failed = compile_pass('syntax', sources, include_dirs, reference_include,
                                      args.compiler, extra, args.jobs, args.timeout)
        report_compile_pass('syntax', 'does it compile? (every name and type declared)',
                            root, sources, passed, failed, args.top, args.list)
    if args.mode in ('all', 'warn'):
        passed, failed = compile_pass('warn', sources, include_dirs, reference_include,
                                      args.compiler, extra, args.jobs, args.timeout)
        report_compile_pass('warn', 'does it clear the project warning bar? (%s)'
                            % ' '.join(WARNING_BAR),
                            root, sources, passed, failed, args.top, args.list)
    return 0


if __name__ == '__main__':
    sys.exit(main())
