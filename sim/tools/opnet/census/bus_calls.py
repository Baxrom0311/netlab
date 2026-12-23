#!/usr/bin/env python3
"""Call sites that name a bus transmitter, bus receiver, bus link or tap.

Reads the reference installation's 555 model sources (383 .ex.c, 172 .pr.c) under
~/opnet_std/std (override with NETLAB_OPNET_STD), and with --generated DIR also the process
models the reference's own op_mko generated from .pr.m (manifest.tsv in DIR), counted apart.
Comments are stripped keeping line numbers; a call's argument list is taken by balanced
parentheses, so a call split over lines counts once. A type passed through a VARIABLE is not
seen, so every count is a lower bound. The attribute table lists op_ima_obj_attr_* and
op_ima_obj_command calls in the same file on a variable that an op_topo_* call naming a bus type
was assigned to, or on a `channel` compound or channel reached from one: the variable may hold
another object elsewhere in the file, so that table is a reading and not a census.
Run:  python3 sim/tools/opnet/census/bus_calls.py [--generated ~/netlab-oracles/opnet/generated-pr] [--sites]
"""
import collections, csv, os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _sources import ROOT, sources, INDEX

BUS = re.compile(r'\bOPC_OBJTYPE_(BUTX|BURX|BUTXCH|BURXCH|LKBUS|LKTAP)\b')
TOPO = ('op_topo_assoc', 'op_topo_assoc_count', 'op_topo_connect', 'op_topo_connect_count',
        'op_topo_child', 'op_topo_child_count', 'op_topo_object', 'op_topo_object_count')
CALL = re.compile(r'\b(' + '|'.join(sorted(TOPO, key=len, reverse=True)) + r')\s*\(')
ATTR = re.compile(r'\b(op_ima_obj_attr_(?:get|get_\w+|set|set_\w+|exists)|op_ima_obj_command)\s*\(\s*([^,]+?)\s*,\s*("(?:[^"\\]|\\.)*")')
ASSIGN = re.compile(r'([A-Za-z_]\w*)\s*=\s*$')


def strip(t):
    keep = lambda m: re.sub(r'[^\n]', ' ', m.group(0))
    t = re.sub(r'/\*.*?\*/', keep, t, flags=re.S)
    return re.sub(r'//[^\n]*', keep, t)


def args_at(t, i):
    d = 1
    j = i
    while d and j < len(t):
        d += (t[j] == '(') - (t[j] == ')')
        j += 1
    return t[i:j - 1], j


def scan(files, root):
    sites, uses, attrs = [], [], []
    for s in files:
        t = strip(open(os.path.join(root, s), errors='replace').read())
        line = lambda pos: t.count('\n', 0, pos) + 1
        in_call = set()
        for m in CALL.finditer(t):
            a, end = args_at(t, m.end())
            if not BUS.search(a):
                continue
            a1 = ' '.join(a.split())
            parts = [p.strip() for p in a1.split(',')]
            sites.append((s, line(m.start()), m.group(1), parts))
            for b in BUS.finditer(t, m.end(), end):
                in_call.add(b.start())
        for b in BUS.finditer(t):
            if b.start() not in in_call:
                ln = line(b.start())
                uses.append((s, ln, b.group(1), ' '.join(t.split('\n')[ln - 1].split())))
        # variables a bus-typed topo call was assigned to, then what `channel` read off one of
        # them was stored in, then what an op_topo_child of that was assigned to
        held = set()
        for m in CALL.finditer(t):
            a, _ = args_at(t, m.end())
            v = ASSIGN.search(t[max(0, m.start() - 80):m.start()])
            if v and BUS.search(a):
                held.add(v.group(1))
        for _ in range(2):
            for m in ATTR.finditer(t):
                if m.group(2) in held and m.group(3) == '"channel"':
                    a, _ = args_at(t, m.end() - len(m.group(0)) + m.group(0).index('(') + 1)
                    last = a.split(',')[-1].strip().lstrip('&')
                    if re.fullmatch(r'[A-Za-z_]\w*', last):
                        held.add(last)
        for m in ATTR.finditer(t):
            if m.group(2) in held:
                attrs.append((s, line(m.start()), m.group(1), m.group(2), m.group(3)))
    return sites, uses, attrs


def report(title, files, root, show):
    sites, uses, attrs = scan(files, root)
    fs = sorted({s for s, *_ in sites} | {s for s, *_ in uses})
    print('== %s: %d files scanned' % (title, len(files)))
    print('op_topo_* calls naming a bus type: %d in %d files; other uses (comparisons, case labels): %d in %d files; files with either: %d'
          % (len(sites), len({s for s, *_ in sites}), len(uses), len({s for s, *_ in uses}), len(fs)))
    shape = collections.Counter()
    where = collections.defaultdict(list)
    for s, ln, fn, parts in sites:
        ty = [BUS.search(p).group(1) for p in parts if BUS.search(p)][0]
        direction = next((p.replace('OPC_TOPO_ASSOC_', '') for p in parts if p.startswith('OPC_TOPO_ASSOC_')), '-')
        k = (fn, direction, ty)
        shape[k] += 1
        where[k].append('%s:%d' % (s[2:], ln))
    print('%-24s %-4s %-7s %5s  sites' % ('function', 'dir', 'type', 'calls'))
    for k, v in sorted(shape.items(), key=lambda kv: (-kv[1], kv[0])):
        print('%-24s %-4s %-7s %5d  %s' % (k[0], k[1], k[2], v, ', '.join(where[k])))
    ucount = collections.Counter(u[2] for u in uses)
    print('other uses by type:', ', '.join('%s %d' % kv for kv in sorted(ucount.items())))
    per = collections.Counter()
    for s, *_ in sites:
        per[s] += 1
    for s, *_ in uses:
        per[s] += 1
    print('per file:', ', '.join('%s %d' % (s[2:], n) for s, n in sorted(per.items(), key=lambda kv: (-kv[1], kv[0]))))
    ac = collections.Counter()
    aw = collections.defaultdict(list)
    for s, ln, fn, obj, attr in attrs:
        k = (attr, 'command' if fn.endswith('command') else 'set' if '_set' in fn else 'get', obj)
        ac[k] += 1
        aw[k].append('%s:%d' % (s[2:], ln))
    print('attributes and commands on a variable holding a bus-typed object: %d' % len(attrs))
    for k, v in sorted(ac.items(), key=lambda kv: (-kv[1], kv[0])):
        print('  %2d %-7s %-28s %-22s %s' % (v, k[1], k[0], k[2], ', '.join(aw[k])))
    if show:
        for s, ln, fn, parts in sites:
            print('  site %s:%d %s (%s)' % (s[2:], ln, fn, ', '.join(parts)))
        for s, ln, ty, text in uses:
            print('  use  %s:%d %s' % (s[2:], ln, text))
    return fs


def devices(models):
    rows = list(csv.reader(open(INDEX), delimiter='\t'))[1:]
    n = collections.Counter()
    any_ = 0
    for r in rows:
        pms = {p for p in r[13].split(',') if p} if len(r) > 13 else set()
        hit = pms & models
        any_ += bool(hit)
        for p in hit:
            n[p] += 1
    print('library devices: %d; naming a process model whose own .pr.c names a bus type: %d' % (len(rows), any_))
    print('  ' + ', '.join('%s %d' % kv for kv in sorted(n.items(), key=lambda kv: (-kv[1], kv[0]))))


def main():
    show = '--sites' in sys.argv
    fs = report('the 555 sources', sources(), ROOT, show)
    models = {os.path.basename(s)[:-5] for s in fs if s.endswith('.pr.c')}
    if '--generated' in sys.argv:
        g = os.path.expanduser(sys.argv[sys.argv.index('--generated') + 1])
        gen = []
        for row in csv.reader(open(os.path.join(g, 'manifest.tsv')), delimiter='\t'):
            if len(row) > 5 and row[0] == 'generated' and row[5].endswith('.pr.c'):
                gen.append('./' + row[5])
        gf = report('generated by op_mko from .pr.m (manifest.tsv)', sorted(gen), g, show)
        models |= {os.path.basename(s)[:-5] for s in gf}
    devices(models)


if __name__ == '__main__':
    main()
