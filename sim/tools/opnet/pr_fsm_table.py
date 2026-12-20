#!/usr/bin/env python3
"""Read the FSM state table out of a generated .pr.c and print it as a netlab FsmDef.

A .pr.c is generated from a .pr.m, and its control flow IS the state machine: the 22 FSM_*
macros encode the table. This tool reads the table back out of them, which is what makes porting
one of the 172 files a mechanical step rather than a transcription:

  FSM_STATE_ENTER_{FORCED,UNFORCED}[_NOLABEL] (i, "NAME", [label,] "trace")
        state i, its name, and whether it is forced
  FSM_STATE_EXIT_{FORCED,UNFORCED} (i, "NAME", "trace")
        opens state i's exit block -- the resume point of an unforced state
  FSM_INIT_COND (expr) / FSM_TEST_COND (expr) / FSM_DFLT_COND
        the outgoing conditions of the state whose exit block we are in, in EVALUATION order
  FSM_TRANSIT_SWITCH { FSM_CASE_TRANSIT (k, to, label, exec, "cond", ...) ... }
        case k of that chain goes to state `to`; k indexes the chain above
  FSM_TRANSIT_FORCE (to, label, exec, "cond", ...)     the state's single transition
  FSM_TRANSIT_ONLY  (expr, to, label, exec, from, ...) its single CONDITIONAL transition
  FSM_TRANSIT_MISSING ("NAME")                         the state has none

and `*init_block_ptr = N;` in _op_<model>_init names the initial block. Blocks are numbered
2*i for a state's enter executives and 2*i+1 for its exit executives; every one of the 172
files sets an EVEN init block, which is what pins that numbering.

Usage:
    python3 sim/tools/opnet/pr_fsm_table.py ~/opnet_std/std/base/sink.pr.c
    python3 sim/tools/opnet/pr_fsm_table.py ~/opnet_std/std --survey
"""

import argparse
import collections
import os
import re
import sys

ENTER_RE = re.compile(
    r'FSM_STATE_ENTER_(FORCED|UNFORCED)(_NOLABEL)?\s*\(\s*(\d+)\s*,\s*"([^"]*)"')
EXIT_RE = re.compile(r'FSM_STATE_EXIT_(FORCED|UNFORCED)\s*\(\s*(\d+)\s*,\s*"([^"]*)"')
INIT_BLOCK_RE = re.compile(r'\*init_block_ptr\s*=\s*(\d+)\s*;')
MODEL_RE = re.compile(r'FSM_(?:ENTER|ENTER_NO_VARS)\s*\(\s*"([^"]*)"')
TOKEN_RE = re.compile(
    r'FSM_(STATE_ENTER_FORCED_NOLABEL|STATE_ENTER_UNFORCED_NOLABEL|STATE_ENTER_FORCED'
    r'|STATE_ENTER_UNFORCED|STATE_EXIT_FORCED|STATE_EXIT_UNFORCED|INIT_COND|TEST_COND'
    r'|DFLT_COND|TEST_LOGIC|TRANSIT_SWITCH|CASE_TRANSIT|TRANSIT_FORCE|TRANSIT_ONLY'
    r'|TRANSIT_MISSING)\b')

# Argument splitting has to skip string literals: a trace string such as
# "sink [DISCARD -> DISCARD :  / ]" contains no comma, but a condition string like
# "FRAME_ARRIVAL && !QUEUE_EMPTY" can, and a transition executive is arbitrary C.


def split_args(text, open_paren):
    depth, i, start, args = 1, open_paren + 1, open_paren + 1, []
    while i < len(text):
        c = text[i]
        if c in '"\'':
            quote, i = c, i + 1
            while i < len(text) and text[i] != quote:
                i += 2 if text[i] == '\\' else 1
            i += 1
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


class Unreadable(Exception):
    pass


class State:
    def __init__(self, index, name, forced):
        self.index = index
        self.name = name
        self.forced = forced
        self.conds = []        # condition expressions, in evaluation order; None = the default
        self.transitions = []  # (case_index or None, target state index, condition expression)
        self.missing = False


def read_table(path):
    """(model, states, initial_index) read off one .pr.c, or raise Unreadable."""
    with open(path, encoding='latin1') as handle:
        text = handle.read()

    model = MODEL_RE.search(text)
    if not model:
        raise Unreadable('no FSM_ENTER')
    model = model.group(1)

    states = {}
    for m in ENTER_RE.finditer(text):
        index = int(m.group(3))
        if index in states:
            raise Unreadable('state %d declared twice' % index)
        states[index] = State(index, m.group(4), m.group(1) == 'FORCED')
    if not states:
        raise Unreadable('no states')

    init = INIT_BLOCK_RE.search(text)
    if not init:
        raise Unreadable('no init block')
    init_block = int(init.group(1))
    if init_block % 2:
        raise Unreadable('odd init block %d' % init_block)
    if init_block // 2 not in states:
        raise Unreadable('init block %d names no state' % init_block)

    # One pass over the macro tokens in source order. `current` is the state whose EXIT block we
    # are inside, which is the only state a condition or a transition can belong to.
    current = None
    for tok in TOKEN_RE.finditer(text):
        kind = tok.group(1)
        after = text[tok.end():]
        paren = tok.end() + after.index('(') if '(' in after[:40] else None
        args = split_args(text, paren) if paren is not None else []

        if kind.startswith('STATE_ENTER'):
            current = None
        elif kind.startswith('STATE_EXIT'):
            current = states[int(args[0])]
        elif kind == 'INIT_COND':
            if current is None:
                raise Unreadable('INIT_COND outside an exit block')
            current.conds = [args[0]]
        elif kind == 'TEST_COND':
            current.conds.append(args[0])
        elif kind == 'DFLT_COND':
            current.conds.append(None)
        elif kind == 'CASE_TRANSIT':
            case, target = int(args[0]), int(args[1])
            if target not in states:
                raise Unreadable('transition to unknown state %d' % target)
            if case >= len(current.conds):
                raise Unreadable('case %d past the %d conditions of %s'
                                 % (case, len(current.conds), current.name))
            current.transitions.append((case, target, current.conds[case]))
        elif kind == 'TRANSIT_FORCE':
            target = int(args[0])
            if target not in states:
                raise Unreadable('forced transition to unknown state %d' % target)
            current.transitions.append((None, target, None))
        elif kind == 'TRANSIT_ONLY':
            target = int(args[1])
            if target not in states:
                raise Unreadable('only-transition to unknown state %d' % target)
            current.transitions.append((0, target, args[0]))
        elif kind == 'TRANSIT_MISSING':
            current.missing = True

    for state in states.values():
        # The generated code emits the cases of one chain in evaluation order; the engine needs
        # them in that order too, so a file that emits them out of order is not readable here.
        cases = [c for c, _t, _e in state.transitions if c is not None]
        if cases != sorted(cases):
            raise Unreadable('%s emits its cases out of order' % state.name)
        if not state.transitions and not state.missing:
            raise Unreadable('%s has neither a transition nor TRANSIT_MISSING' % state.name)

    return model, [states[i] for i in sorted(states)], init_block // 2


def emit_cpp(model, states, initial, path):
    """The FsmDef for this model, as C++ to paste into a module."""
    out = []
    out.append('// Table read from %s by sim/tools/opnet/pr_fsm_table.py.' % os.path.basename(path))
    out.append('FsmDef d;')
    out.append('d.model = "%s";' % model)
    out.append('d.initial = "%s";' % states[initial].name)
    out.append('d.states = {')
    for s in states:
        enter = 'e%d' % s.index
        leave = '' if s.forced else 'x%d' % s.index
        out.append('    {"%s", %s, "%s", "%s", ""},' % (s.name, 'true' if s.forced else 'false', enter, leave))
    out.append('};')
    out.append('d.transitions = {')
    for s in states:
        for case, target, expr in s.transitions:
            if expr is None:
                cond = 'default'
            else:
                cond = 'c%d_%d' % (s.index, case)
            out.append('    {"%s", "%s", "%s", "", ""},  // %s'
                       % (s.name, states[target].name, cond, (expr or 'default').replace('\n', ' ')))
    out.append('};')
    return '\n'.join(out)


def describe(model, states, initial, path):
    lines = ['model %s   states %d   initial %s   (%s)'
             % (model, len(states), states[initial].name, os.path.basename(path))]
    for s in states:
        lines.append('  [%d] %-28s %-8s enter block %d  exit block %d'
                     % (s.index, s.name, 'forced' if s.forced else 'unforced',
                        2 * s.index, 2 * s.index + 1))
        if s.missing:
            lines.append('        (no outgoing transitions)')
        for case, target, expr in s.transitions:
            lines.append('        %-6s -> %-24s %s'
                         % ('case %d' % case if case is not None else 'forced',
                            states[target].name, (expr or 'default').replace('\n', ' ')[:60]))
    return '\n'.join(lines)


def survey(root):
    ok, bad = [], collections.Counter()
    details = {}
    for dirpath, _dirs, files in os.walk(root):
        for name in sorted(files):
            if not name.endswith('.pr.c'):
                continue
            path = os.path.join(dirpath, name)
            try:
                model, states, initial = read_table(path)
            except Unreadable as exc:
                bad[str(exc)] += 1
                details[path] = str(exc)
                continue
            ok.append((model, len(states), sum(len(s.transitions) for s in states), initial))
    print('== pass fsm-table -- can the state table be read back out of the generated macros?')
    print('   .pr.c %d   table read %d   unreadable %d' % (len(ok) + sum(bad.values()), len(ok), sum(bad.values())))
    print('   states  %d   transitions %d' % (sum(s for _m, s, _t, _i in ok), sum(t for _m, _s, t, _i in ok)))
    for reason, count in bad.most_common(20):
        print('   %6d  %s' % (count, reason))
    return 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('path', help='a .pr.c, or a directory tree with --survey')
    parser.add_argument('--survey', action='store_true', help='read every .pr.c under `path`')
    parser.add_argument('--cpp', action='store_true', help='print the FsmDef as C++')
    args = parser.parse_args(argv)
    path = os.path.abspath(os.path.expanduser(args.path))

    if args.survey:
        return survey(path)
    try:
        model, states, initial = read_table(path)
    except Unreadable as exc:
        print('unreadable: %s' % exc, file=sys.stderr)
        return 1
    print(emit_cpp(model, states, initial, path) if args.cpp else describe(model, states, initial, path))
    return 0


if __name__ == '__main__':
    sys.exit(main())
