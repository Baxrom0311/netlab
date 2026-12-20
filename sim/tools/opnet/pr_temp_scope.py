#!/usr/bin/env python3
"""Which generated .pr.c models would notice how wide a step our engine takes into them.

A .pr.c declares its TEMPORARY VARIABLES as C locals of its one function, so they live for
exactly as long as one call into that function. How much of the machine runs per call therefore
decides which of them survive, and this tool measures both of the seams this project has used.

  --seam chain   ONE CALL PER INVOCATION, which is what sim/modules/refport runs now and what the
                 reference's own kernel does. The generated `goto`s walk the forced chain inside
                 the call, so an invocation's whole text -- the unforced state's exit executives,
                 every forced state it falls through, and the enter executives of the unforced
                 state it ends in -- shares one frame. A temporary is lost only across
                 invocations, which is the reference's own behaviour.
  --seam step    ONE CALL PER BLOCK, the block dispatch PR #200 shipped and PR #201 replaced. Each
                 state's phase is its own frame, so a temporary written while leaving state A is
                 gone when state B is entered in the same invocation.

A finding is a temporary whose FIRST mention in a frame is a read rather than a write: under
`step` the frame is one phase of one state, under `chain` it is a whole invocation. Because a
`chain` frame is a `step` frame with everything the invocation ran before it prepended, every
`chain` finding is also a `step` finding, and the difference between the two counts is what
widening the step bought.

Enumerating invocations needs the state table, which sim/tools/opnet/pr_fsm_table.py reads back
out of the same macros; `chain` therefore reports a model whose table cannot be read rather than
guessing at it. Only SIMPLE paths are walked -- a forced state is not entered twice in one frame
-- which is the conservative direction: going round a loop again could only make a read look
safer than the first time round says it is.

LIMITS OF THE METHOD, because they run in both directions.
  * It over-reports. A read may be dead, guarded by a test that is false whenever the write did
    not happen, or a re-read of a value the model deliberately does not reset.
  * It under-reports. A condition or an executive may reach a temporary through one of the
    model's own header-block macros, which this does not expand.
  * Under `chain` a fragment that is the first mention in ONE of the frames that contain it is
    reported, even if another frame writes the temporary first. That is deliberate: a read is
    safe only if every invocation that reaches it has written it.
A name on this list is therefore a model to READ, not a model that is broken.

Usage:
    python3 sim/tools/opnet/pr_temp_scope.py ~/opnet_std/std
    python3 sim/tools/opnet/pr_temp_scope.py ~/opnet_std/std --seam step
    python3 sim/tools/opnet/pr_temp_scope.py ~/opnet_std/std/tpal/tpal_v3.pr.c --detail
"""

import argparse
import collections
import os
import re
import sys

# The state table comes from the tool next door. The path is added explicitly rather than relying
# on the script's own directory being on it, because `python3 -I` takes that directory off.
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pr_fsm_table  # noqa: E402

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


def fragments(text):
    """{(state index, 'enter'|'exit'): (state name, forced, source text)}.

    A FRAGMENT is the smallest piece of a model the engine can ask for: one block of the generated
    block switch. A forced state has one, because its enter executives, exit executives, condition
    chain and transition executive are reached by falling through from the first and are one
    block. An unforced state has two, split at the FSM_EXIT it blocks on.

    The key is the state INDEX from the macro rather than its name, so that it joins to the
    transitions pr_fsm_table reads out of the same file.
    """
    enters = list(ENTER_RE.finditer(text))
    out = {}
    for i, m in enumerate(enters):
        start = m.end()
        end = enters[i + 1].start() if i + 1 < len(enters) else len(text)
        chunk = strip_comments_and_strings(text[start:end])
        forced = m.group(1) == 'FORCED'
        index, name = int(m.group(2)), m.group(3)
        if forced:
            out[(index, 'enter')] = (name, True, chunk)
            continue
        cut = EXIT_CALL_RE.search(chunk)
        if cut:
            out[(index, 'enter')] = (name, False, chunk[:cut.start()])
            out[(index, 'exit')] = (name, False, chunk[cut.end():])
        else:
            out[(index, 'enter')] = (name, False, chunk)
    return out


def invocations(states, initial, frags, cap=20000):
    """[[fragment key, ...]] -- every invocation the machine admits, as a list of fragments.

    An invocation starts either at an unforced state's exit block (the resume point of a blocked
    machine) or, once, at the initial state's enter block, and runs until an unforced state is
    entered. Only simple paths are walked: a forced state already on the path ends it, because
    going round the loop again can only make a read look safer than the first time round does.
    """
    by_index = {s.index: s for s in states}
    out = []

    def walk(path, seen, target):
        if len(out) >= cap:
            return
        state = by_index[target]
        path = path + [(state.index, 'enter')]
        if not state.forced or state.index in seen or not state.transitions:
            out.append(path)  # an unforced state ends the invocation; so does a dead end or a loop
            return
        for _case, next_target, _expr in state.transitions:
            walk(path, seen | {state.index}, next_target)

    for state in states:
        if state.forced or (state.index, 'exit') not in frags:
            continue
        base = [(state.index, 'exit')]
        if not state.transitions:
            out.append(base)
            continue
        for _case, target, _expr in state.transitions:
            walk(base, {state.index}, target)
    if by_index[initial].forced:
        walk([], set(), initial)
    else:
        out.append([(initial, 'enter')])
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


_MENTION_CACHE = {}


def mention_re(name):
    """A cached word-boundary pattern for one identifier. Cached because `chain` searches every
    fragment of every frame for every temporary, and a 69-temporary model has a lot of both."""
    cached = _MENTION_CACHE.get(name)
    if cached is None:
        cached = re.compile(r'(?<![A-Za-z0-9_])%s(?![A-Za-z0-9_])' % re.escape(name))
        _MENTION_CACHE[name] = cached
    return cached


def first_use_is_read(name, chunk):
    """True if `name`'s first mention in `chunk` reads it rather than writing it."""
    for m in mention_re(name).finditer(chunk):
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


def analyse(path, seam):
    """(findings, temporary count) for one .pr.c, or ('unreadable', reason).

    A finding is (state name, 'forced'|'unforced', 'enter'|'exit', temporary name): the fragment
    whose first mention of that temporary, in some frame the seam admits, is a read.
    """
    with open(path, encoding='latin1') as handle:
        text = handle.read()
    names = temp_names(text)
    if not names:
        return [], 0
    frags = fragments(text)

    def describe(key):
        name, forced, _chunk = frags[key]
        return (name, 'forced' if forced else 'unforced', key[1])

    if seam == 'step':
        # One frame per fragment: the block dispatch.
        found = [describe(key) + (name,)
                 for key in sorted(frags)
                 for name in names
                 if first_use_is_read(name, frags[key][2])]
        return found, len(names)

    try:
        _model, states, initial = pr_fsm_table.read_table(path)
    except pr_fsm_table.Unreadable as exc:
        return 'unreadable', str(exc)
    found = set()
    for frame in invocations(states, initial, frags):
        texts = [frags[key][2] if key in frags else '' for key in frame]
        joined = '\n'.join(texts)
        for name in names:
            if not first_use_is_read(name, joined):
                continue
            # Which fragment of the frame holds that first mention. It is the one to read.
            for key, chunk in zip(frame, texts):
                if mention_re(name).search(chunk):
                    if key in frags:
                        found.add(describe(key) + (name,))
                    break
    return sorted(found), len(names)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('path', help='a .pr.c or a directory tree')
    parser.add_argument('--detail', action='store_true', help='list every finding, not the summary')
    parser.add_argument('--seam', choices=('chain', 'step'), default='chain',
                        help='chain: one call per invocation (what refport runs). '
                             'step: one call per block (PR #200). Default chain.')
    args = parser.parse_args(argv)
    root = os.path.abspath(os.path.expanduser(args.path))

    paths = [root] if root.endswith('.pr.c') else sorted(
        os.path.join(d, f) for d, _s, fs in os.walk(root) for f in fs if f.endswith('.pr.c'))
    if not paths:
        print('no .pr.c under %s' % root, file=sys.stderr)
        return 1

    clean, affected, no_temps, unreadable = 0, [], 0, collections.Counter()
    total_reads = 0
    for path in paths:
        findings, count = analyse(path, args.seam)
        if findings == 'unreadable':
            unreadable[count] += 1
            continue
        if count == 0:
            no_temps += 1
            continue
        if findings:
            # Distinct names, not findings: one temporary read in three states is one temporary
            # with a problem, and counting the states made this column read higher than `count`.
            affected.append((os.path.basename(path)[:-5],
                             len({f[3] for f in findings}), len(findings), count))
            total_reads += len(findings)
            if args.detail:
                for state, kind, phase, name in findings:
                    print('%-28s %-24s %-8s %-6s %s'
                          % (os.path.basename(path)[:-5], state, kind, phase, name))
        else:
            clean += 1

    frame = 'an invocation' if args.seam == 'chain' else 'a block'
    print('== pass temp-scope (seam %s) -- temporaries read in %s that does not write them first'
          % (args.seam, frame))
    print('   .pr.c %d   no temporaries %d   every temporary written before read %d   to read %d'
          % (len(paths), no_temps, clean, len(affected)))
    print('   reads %d' % total_reads)
    for reason, n in unreadable.most_common():
        print('   %6d  table unreadable: %s' % (n, reason))
    if affected:
        print('   -- most temporaries first --')
        for model, names, hits, count in sorted(affected, key=lambda r: -r[1])[:25]:
            print('   %3d of %2d temporaries, %4d reads  %s' % (names, count, hits, model))
    return 0


if __name__ == '__main__':
    sys.exit(main())
