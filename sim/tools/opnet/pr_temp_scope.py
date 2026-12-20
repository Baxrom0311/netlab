#!/usr/bin/env python3
"""Which generated .pr.c models would notice that our engine runs one STEP of the machine per call.

sim/modules/refport/include/opnet_fsm.h cuts a generated process model into blocks so that
netlab::process::FsmEngine, and not the generated code's own `goto`s, decides where the machine
goes. One thing that costs: a .pr.c declares its TEMPORARY VARIABLES as C locals of the one
function, so in the reference they live for a whole invocation and a forced chain crossing
several states shares them. With one call per step they do not.

The seam is placed so that this is as small as it can be. A FORCED state's enter executives, exit
executives, condition chain and transition executive all run in ONE call -- the engine asks for
its enter and exit executives back to back with nothing in between -- so a temporary written
while entering a forced state and read while leaving it survives. An UNFORCED state's enter
executives and its exit executives are in different INVOCATIONS in the reference too, so losing
temporaries between them is the reference's own behaviour. What is left is exactly: a temporary
written in one state's step and read in another state's step of the same invocation.

This tool reports an upper bound on that: for every step of every model, a temporary whose FIRST
mention in the step is a read rather than a write.

LIMITS OF THE METHOD, because they run in both directions.
  * It over-reports. A read may be dead, guarded by a test that is false whenever the write did
    not happen, or a re-read of a value the model deliberately does not reset.
  * It under-reports. A condition or an executive may reach a temporary through one of the
    model's own header-block macros, which this does not expand.
A name on this list is therefore a model to READ, not a model that is broken.

Usage:
    python3 sim/tools/opnet/pr_temp_scope.py ~/opnet_std/std
    python3 sim/tools/opnet/pr_temp_scope.py ~/opnet_std/std/tpal/tpal_v3.pr.c --detail
"""

import argparse
import collections
import os
import re
import sys

TEMP_BLOCK_RE = re.compile(
    r'/\*\s*Temporary Variables\s*\*/(.*?)/\*\s*End of Temporary Variables\s*\*/', re.S)
IDENT_RE = re.compile(r'[A-Za-z_][A-Za-z0-9_]*')
INITIALISER_RE = re.compile(r'=\s*[^,;]*')
ENTER_RE = re.compile(
    r'FSM_STATE_ENTER_(FORCED|UNFORCED)(?:_NOLABEL)?\s*\(\s*(\d+)\s*,\s*"([^"]*)"')
EXIT_CALL_RE = re.compile(r'FSM_EXIT\s*\(')


def temp_names(text):
    """The temporary variables a generated .pr.c declares, by name.

    One declaration per line, possibly several declarators: `Packet* pkptr;`, `double pk_size;`,
    `int a, b;`. The LAST identifier of each comma-separated declarator is its name -- what comes
    before the first one is the type. Initialisers are cut first, or `Boolean found = OPC_FALSE;`
    would make OPC_FALSE a temporary and every later mention of it a read before a write.
    """
    block = TEMP_BLOCK_RE.search(text)
    if not block:
        return []
    names = []
    for line in block.group(1).splitlines():
        line = line.split('/*')[0].split('//')[0].strip()
        if not line or line.startswith('#'):
            continue
        line = INITIALISER_RE.sub('', line).rstrip(';').strip()
        if not line:
            continue
        for part in line.split(','):
            idents = IDENT_RE.findall(part)
            if not idents or idents[-1] in names:
                continue
            # An ARRAY temporary is left out. It is passed to a procedure by its bare name, and
            # at that call site C cannot tell a read from a write: `sprintf (msg0, ...)` fills it
            # and `op_prg_log_entry_write (h, msg0)` reads it, and both spell it the same way.
            # The generated models are full of `char msg0 [256]` scratch buffers filled by
            # sprintf, and counting those as reads buried the real findings.
            if '[' in part:
                continue
            names.append(idents[-1])
    return names


def steps(text):
    """[(state name, forced, 'enter'|'exit', source text)] -- one entry per engine step."""
    enters = list(ENTER_RE.finditer(text))
    out = []
    for i, m in enumerate(enters):
        start = m.end()
        end = enters[i + 1].start() if i + 1 < len(enters) else len(text)
        chunk = strip_comments_and_strings(text[start:end])
        forced = m.group(1) == 'FORCED'
        name = m.group(3)
        if forced:
            # enter execs, exit execs, conditions and the transition executive: one call.
            out.append((name, True, 'enter', chunk))
            continue
        # An unforced state blocks at its FSM_EXIT; everything after it is the next invocation.
        cut = EXIT_CALL_RE.search(chunk)
        if cut:
            out.append((name, False, 'enter', chunk[:cut.start()]))
            out.append((name, False, 'exit', chunk[cut.end():]))
        else:
            out.append((name, False, 'enter', chunk))
    return out


def strip_comments_and_strings(text):
    """`text` with comments and literals blanked out, lengths kept.

    Without this the measurement is nonsense: the generated code comments every executive block,
    and the comments name the variables the block is about, so a temporary's "first mention" in a
    state is almost always in prose. The trace strings have the same effect -- every one of them
    carries the state's name and often a condition expression.
    """
    out = list(text)
    i, n = 0, len(text)
    while i < n:
        c = text[i]
        if c == '/' and i + 1 < n and text[i + 1] in '/*':
            end = text.find('\n', i) if text[i + 1] == '/' else text.find('*/', i + 2)
            end = n if end < 0 else (end + 2 if text[i + 1] == '*' else end)
            for j in range(i, end):
                if out[j] != '\n':
                    out[j] = ' '
            i = end
            continue
        if c in '"\'':
            quote, j = c, i + 1
            while j < n and text[j] != quote:
                j += 2 if text[j] == '\\' else 1
            for k in range(i, min(j + 1, n)):
                if out[k] != '\n':
                    out[k] = ' '
            i = j + 1
            continue
        i += 1
    return ''.join(out)


def first_use_is_read(name, chunk):
    """True if `name`'s first mention in `chunk` reads it rather than writing it."""
    for m in re.finditer(r'(?<![A-Za-z0-9_])%s(?![A-Za-z0-9_])' % re.escape(name), chunk):
        after = chunk[m.end():m.end() + 4].lstrip()
        before = chunk[max(0, m.start() - 2):m.start()].rstrip()
        # An assignment, a compound assignment that is really a read-modify-write (counted as a
        # read), ++/--, or taking the address (an out-parameter, counted as a write).
        if after.startswith('=') and not after.startswith('=='):
            return False
        if before.endswith('&') and not before.endswith('&&'):
            return False
        return True
    return False


def analyse(path):
    with open(path, encoding='latin1') as handle:
        text = handle.read()
    names = temp_names(text)
    text = text
    if not names:
        return [], 0
    findings = []
    for state, forced, phase, chunk in steps(text):
        for name in names:
            if first_use_is_read(name, chunk):
                findings.append((state, 'forced' if forced else 'unforced', phase, name))
    return findings, len(names)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('path', help='a .pr.c or a directory tree')
    parser.add_argument('--detail', action='store_true', help='list every finding, not the summary')
    args = parser.parse_args(argv)
    root = os.path.abspath(os.path.expanduser(args.path))

    paths = [root] if root.endswith('.pr.c') else sorted(
        os.path.join(d, f) for d, _s, fs in os.walk(root) for f in fs if f.endswith('.pr.c'))
    if not paths:
        print('no .pr.c under %s' % root, file=sys.stderr)
        return 1

    clean, affected, no_temps = 0, [], 0
    by_name = collections.Counter()
    for path in paths:
        findings, count = analyse(path)
        if count == 0:
            no_temps += 1
            continue
        if findings:
            # Distinct names, not findings: one temporary read in three states is one temporary
            # with a problem, and counting the states made this column read higher than `count`.
            affected.append((os.path.basename(path)[:-5],
                             len({f[3] for f in findings}), len(findings), count))
            for state, kind, phase, name in findings:
                by_name[name] += 1
                if args.detail:
                    print('%-28s %-24s %-8s %-6s %s'
                          % (os.path.basename(path)[:-5], state, kind, phase, name))
        else:
            clean += 1

    print('== pass temp-scope -- temporaries read in a step that does not write them first')
    print('   .pr.c %d   no temporaries %d   every temporary written before read %d   to read %d'
          % (len(paths), no_temps, clean, len(affected)))
    if affected:
        print('   -- most mentions first --')
        for model, names, hits, count in sorted(affected, key=lambda r: -r[1])[:25]:
            print('   %3d of %2d temporaries, %4d reads  %s' % (names, count, hits, model))
    return 0


if __name__ == '__main__':
    sys.exit(main())
