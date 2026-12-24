#!/usr/bin/env python3
"""What the ATM family costs: the measured closure of the reference's ATM process models.

PROVENANCE: ours. Reads the reference installation, the generated-model directory, this tree and
a build directory's archives; nothing is taken from the reference but names and counts.

The census says ams_atm_sw_v3, ams_atm_signaling and ams_atm_trans_v3 each stand between 70
library devices and model-completeness. This script costs them, with the same closure rule as
sim/tools/opnet/port_rank.py (it imports that script's compile, nm and created-by-name
functions, so the two cannot disagree): every source is compiled to an object against the headers
netlab_refport compiles reference code with, a symbol is resolved against the product's archives
first and then against the reference's objects, and a model created by name
(`op_pro_create ("x", ...)`) joins as its own file.

For every file of the closure it prints one row:
  lines       of the source
  carried     the product already defines every external the file defines
  compiles    against our headers, as it stands
  unres       symbols neither the product nor any compilable reference source defines
  refused     procedures it calls that the shim declares NETLAB_NO_ANALOGUE or NETLAB_REFUSED --
              they link and abort by name when reached
  topo ok/no  object types it names in an op_topo_* call or beside op_id_to_type, split into the
              ones process::Network creates (node, subnet, processor, queue, stream, statistic
              wire, point transceivers and channels, point-to-point links) and the ones it does
              not (bus, tap, radio, antenna and their channels)
  statics     mutable objects with static storage (nm: .data/.bss, file scope and function statics)
  formats     packet formats it creates by literal name, and how many of those no source of this
              product names; a name passed as a macro is resolved through the `#define NAME "..."`
              lines of the reference's headers, and a call whose name is neither is counted in the
              TSV's last column rather than dropped
  icis        the same for op_ici_create
  xnode-ptr   OMSC_PR_POINTER gets and sets (finding K49 answers them within one partition only)

and then, per root model, the closure's totals. "declared" for a format or an ICI means the quoted
name appears in a .cpp or .hpp under sim/modules outside refport/ref: a text test, so it can say
yes for a name that is only mentioned; it cannot say no for one that is declared.

Run:
  python3 -I sim/tools/opnet/census/atm_closure.py --build <build> --registry registry.txt \\
      --generated ~/netlab-oracles/opnet/generated-pr --objdir <scratch> [--tsv out.tsv] [ROOT ...]
"""
import argparse, collections, concurrent.futures, glob, os, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..'))
sys.path.insert(0, HERE)
import port_gap, port_rank, no_analogue_vs_kp  # noqa: E402

SIM = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
DEFAULT_ROOTS = ['ams_atm_sw_v3', 'ams_atm_signaling', 'ams_atm_trans_v3',
                 'ams_atm_layer_v3', 'ams_atm_call_control', 'ams_aal_disp_v3',
                 'ams_atm_rte', 'ams_traf_gen_v3', 'ams_traf_sink_v3', 'ams_atm_dr_v3', 'ams_ipif_v4']
TOPO_OK = set('NODE_FIX NODE_MOB NODE_SAT NDFIX NDMOB NDSAT SUBNET_FIX SUBNET_MOB SUBNET_SAT PROC QUEUE STRM '
              'STATWIRE PTTX PTRX PTTXCH PTRXCH LKSIMP LKDUP XMIT RECV LINK NODE MODULE SUBNET GENERIC '
              'SUBQ COMP'.split())
TOPO_NO = set('RATX RARX RATXCH RARXCH BUTX BURX BUTXCH BURXCH LKBUS LKTAP ANT'.split())
COMMENT = re.compile(r'/\*.*?\*/', re.S)


def text_of(path):
    with open(path, encoding='latin-1') as h:
        return COMMENT.sub(lambda m: re.sub(r'[^\n]', ' ', m.group(0)), h.read())


def calls(text, name):
    """Argument text of every call of `name`, by balanced parentheses."""
    for m in re.finditer(r'\b' + name + r'\s*\(', text):
        i, d = m.end(), 1
        while d and i < len(text):
            d += (text[i] == '(') - (text[i] == ')')
            i += 1
        yield text.count('\n', 0, m.start()) + 1, text[m.end():i - 1]


def statics(obj):
    out = subprocess.run(['nm', '-S', obj], capture_output=True, text=True, check=True).stdout
    return sum(1 for l in out.splitlines() if len(l.split()) == 4 and l.split()[2] in 'bBdD')


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('roots', nargs='*', default=DEFAULT_ROOTS)
    ap.add_argument('--reference', default='~/opnet_std/std')
    ap.add_argument('--generated', default='~/netlab-oracles/opnet/generated-pr')
    ap.add_argument('--build', required=True)
    ap.add_argument('--registry', required=True)
    ap.add_argument('--objdir', required=True)
    ap.add_argument('--tsv', default='')
    ap.add_argument('--cut', default='ip,mpls,mobile_ip',
                    help='comma-separated reference directories: list every symbol a closure file OUTSIDE '
                         'them needs of a file INSIDE them -- the seam a stand-in of ours would sit on')
    ap.add_argument('--assume', default='',
                    help='comma-separated symbols to treat as defined by the product (a what-if: the '
                         'closure if we supplied exactly these ourselves)')
    ap.add_argument('--jobs', type=int, default=8)
    ap.add_argument('--compiler', default=os.environ.get('CC', 'gcc'))
    args = ap.parse_args()

    root = os.path.abspath(os.path.expanduser(args.reference))
    gen_root = os.path.abspath(os.path.expanduser(args.generated))
    refport = os.path.join(SIM, 'modules', 'refport')
    include_dirs = [os.path.join(refport, 'include'), os.path.join(refport, 'ref', 'include')]
    have = set(open(args.registry).read().split())
    if not have:
        raise SystemExit('atm_closure: empty registry list')
    archives = sorted(glob.glob(os.path.join(args.build, '**', 'libnetlab_*.a'), recursive=True))
    if not archives:
        raise SystemExit('atm_closure: no libnetlab_*.a under %s' % args.build)
    product = set()
    for a in archives:
        product |= port_rank.nm_symbols(a)[0]
    host = port_rank.host_symbols()
    assumed = set(x for x in args.assume.split(',') if x)
    product |= assumed

    sources = port_gap.find_sources(root)
    work = [(p, os.path.join(args.objdir, os.path.relpath(p, root) + '.o'), include_dirs,
             os.path.join(root, 'include'), args.compiler) for p in sources]
    shipped = set(os.path.basename(p) for p in sources)
    generated = set()
    control = os.path.join(gen_root, '_control') + os.sep
    for p in port_gap.find_sources(gen_root):
        if p.startswith(control) or os.path.basename(p) in shipped:
            continue
        generated.add(p)
        beside = os.path.join(root, os.path.dirname(os.path.relpath(p, gen_root)))
        work.append((p, os.path.join(args.objdir, '_generated', os.path.relpath(p, gen_root) + '.o'),
                     include_dirs + [beside], os.path.join(root, 'include'), args.compiler))
    sources = sources + sorted(generated)
    objects, failed = {}, set()
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for path, obj, code in pool.map(port_rank.compile_object, work):
            if code == 0:
                objects[path] = obj
            else:
                failed.add(path)

    def shown(p):
        return 'generated:' + os.path.relpath(p, gen_root) if p in generated else os.path.relpath(p, root)

    defines, needs, definers = {}, {}, collections.defaultdict(list)
    for p in sorted(objects):
        defines[p], needs[p] = port_rank.nm_symbols(objects[p])
        for n in defines[p]:
            definers[n].append(p)
    by_base = {}
    for p in sources:
        by_base.setdefault(os.path.basename(p), p)
    children, dynamic = {}, {}
    for p in sources:
        children[p], dynamic[p] = port_rank.created_by_name(p)

    def carried(p):
        return bool(defines.get(p)) and defines[p] <= product

    def own_unresolved(p):
        return sorted(n for n in needs.get(p, ()) if n not in product and n not in host
                      and n not in defines[p] and n not in port_rank.LINKER_SYMBOLS and not definers.get(n))

    via, edges = {}, collections.defaultdict(set)

    def closure(start):
        seen, order, unres, missing_models, dyn = {start}, [start], set(), set(), []
        stack = [start]
        via.setdefault(start, ('root', ''))
        while stack:
            cur = stack.pop()
            dyn += [(cur, l, t) for l, t in dynamic.get(cur, ())]
            for child in sorted(children.get(cur, ())):
                if child in have:
                    continue
                t = by_base.get(child + '.pr.c')
                if t is None:
                    missing_models.add(child + ' (no C)')
                    continue
                if t not in seen:
                    seen.add(t); order.append(t); stack.append(t)
                    via.setdefault(t, (shown(cur), 'op_pro_create "%s"' % child))
            if cur not in objects:
                continue
            for n in sorted(needs[cur]):
                if n in product or n in host or n in defines[cur] or n in port_rank.LINKER_SYMBOLS:
                    continue
                w = definers.get(n)
                if not w:
                    unres.add(n)
                else:
                    edges[(cur, w[0])].add(n)
                    if w[0] not in seen:
                        seen.add(w[0]); order.append(w[0]); stack.append(w[0])
                        via.setdefault(w[0], (shown(cur), n))
        return order, unres, missing_models, dyn

    refused = set(no_analogue_vs_kp.refused()) | set(n for n, _ in no_analogue_vs_kp.refused_with_reason())
    ours = ''
    for pat in ('*.cpp', '*.hpp', '*.inc'):
        for f in glob.glob(os.path.join(SIM, 'modules', '**', pat), recursive=True):
            if os.sep + os.path.join('refport', 'ref') + os.sep in f:
                continue
            ours += open(f, errors='replace').read()
    declared = lambda name: ('"%s"' % name) in ours  # noqa: E731

    # Format and ICI names are mostly passed as macros (AMSC_ATM_PKF_CELL): every
    # `#define NAME "string"` of the reference's include directory, and of the file itself.
    strings = {}
    for h in sorted(glob.glob(os.path.join(root, 'include', '*.h'))):
        strings.update(re.findall(r'^[ \t]*#[ \t]*define[ \t]+(\w+)[ \t]+"([^"]*)"', text_of(h), re.M))
    info = {}

    def row(p):
        if p in info:
            return info[p]
        t = text_of(p)
        ok, no = set(), set()
        for fn in ('op_topo_assoc', 'op_topo_assoc_count', 'op_topo_connect', 'op_topo_connect_count',
                   'op_topo_child', 'op_topo_child_count', 'op_topo_object', 'op_topo_object_count'):
            for _l, a in calls(t, fn):
                for k in re.findall(r'OPC_OBJM?TYPE_([A-Z_]+)', a):
                    (no if k in TOPO_NO else ok).add(k)
        for k in re.findall(r'OPC_OBJM?TYPE_([A-Z_]+)', t):
            if k in TOPO_NO:
                no.add(k)
        local = dict(strings)
        local.update(re.findall(r'^[ \t]*#[ \t]*define[ \t]+(\w+)[ \t]+"([^"]*)"', t, re.M))

        def names(fn):
            out, opaque = set(), 0
            for _l, a in calls(t, fn):
                a = a.strip()
                m = re.match(r'"([^"]+)"$', a)
                if m:
                    out.add(m.group(1))
                elif a in local:
                    out.add(local[a])
                else:
                    opaque += 1
            return sorted(out), opaque
        fmts, fmt_opaque = names('op_pk_create_fmt')
        icis, ici_opaque = names('op_ici_create')
        ptr = [(l, fn) for fn in ('oms_pr_attr_get', 'oms_pr_attr_set') for l, a in calls(t, fn)
               if 'OMSC_PR_POINTER' in a]
        r = dict(path=shown(p), lines=t.count('\n') + 1, carried=carried(p), compiles=p in objects,
                 unres=own_unresolved(p) if p in objects else [],
                 refused=sorted(n for n in needs.get(p, ()) if n in refused),
                 topo_ok=sorted(ok), topo_no=sorted(no),
                 statics=statics(objects[p]) if p in objects else -1,
                 fmts=fmts, fmts_new=[f for f in fmts if not declared(f)],
                 icis=icis, icis_new=[f for f in icis if not declared(f)], ptr=ptr,
                 opaque=fmt_opaque + ici_opaque)
        info[p] = r
        return r

    union, per_root = [], []
    for name in args.roots:
        start = by_base.get(name + '.pr.c') or by_base.get(name + '.ex.c')
        if start is None:
            per_root.append((name, None))
            continue
        order, unres, missing_models, dyn = closure(start)
        rows = [row(p) for p in order]
        for p in order:
            if p not in union:
                union.append(p)
        per_root.append((name, dict(rows=rows, unres=unres, missing=missing_models, dyn=dyn, start=start)))

    def totals(rows, need_only=True):
        rs = [r for r in rows if not (need_only and r['carried'])]
        return (len(rs), sum(r['lines'] for r in rs), sum(1 for r in rs if not r['compiles']),
                sum(max(r['statics'], 0) for r in rs),
                sorted(set(x for r in rs for x in r['refused'])),
                sorted(set(x for r in rs for x in r['fmts_new'])),
                sorted(set(x for r in rs for x in r['icis_new'])),
                sorted(set(x for r in rs for x in r['topo_no'])),
                sum(len(r['ptr']) for r in rs))

    print('reference %s; generated %s; compiler %s' % (root, gen_root, args.compiler))
    print('sources %d, %d compile, %d do not; product archives %d (%d symbols); registry %d names'
          % (len(sources), len(objects), len(failed), len(archives), len(product), len(have)))
    print()
    print('== per root model: the closure it needs beyond what the product carries')
    print('%-22s %-5s %6s %7s %8s %6s %7s %8s %7s %5s %7s %6s' %
          ('root', 'src', 'files', 'lines', 'no-comp', 'unres', 'refused', 'statics', 'formats', 'icis', 'bus/ra', 'xptr'))
    for name, c in per_root:
        if c is None:
            print('%-22s no C: ships as .pr.m only and nothing was generated' % name)
            continue
        n, lines, nocomp, st, ref, fm, ic, tn, xp = totals(c['rows'])
        print('%-22s %-5s %6d %7d %8d %6d %7d %8d %7d %5d %7d %6d' %
              (name, 'gen' if c['start'] in generated else 'pr.c', n, lines, nocomp,
               len(c['unres']) + len(c['missing']), len(ref), st, len(fm), len(ic), len(tn), xp))
    rows = [row(p) for p in union]
    n, lines, nocomp, st, ref, fm, ic, tn, xp = totals(rows)
    print('%-22s %-5s %6d %7d %8d %6s %7d %8d %7d %5d %7d %6d' %
          ('UNION', '', n, lines, nocomp, '', len(ref), st, len(fm), len(ic), len(tn), xp))
    # The closure never contains a file the product carries: a symbol the product defines is
    # resolved there and pulls nothing in. What it leans on instead is counted here -- the
    # reference files, already compiled into the product, that define a symbol a closure file needs.
    leaned = set()
    for p in union:
        for nme in needs.get(p, ()):
            if nme in product:
                leaned.update(w for w in definers.get(nme, ()) if carried(w))
    print('(beyond these, the closure calls into %d reference files the product already carries, %d lines)'
          % (len(leaned), sum(text_of(w).count('\n') + 1 for w in leaned)))
    print()
    all_unres = sorted(set().union(*[c['unres'] for _n, c in per_root if c]))
    all_missing = sorted(set().union(*[c['missing'] for _n, c in per_root if c]))
    print('unresolved symbols (%d): %s' % (len(all_unres), ' '.join(all_unres) or '-'))
    print('children created by name with nothing to follow (%d): %s' % (len(all_missing), ' '.join(all_missing) or '-'))
    print('refused procedures called (%d): %s' % (len(ref), ' '.join(ref) or '-'))
    print('formats no source of ours names (%d): %s' % (len(fm), ' '.join(fm) or '-'))
    print('ICIs no source of ours names (%d): %s' % (len(ic), ' '.join(ic) or '-'))
    print('bus/radio object types named (%d): %s' % (len(tn), ' '.join(tn) or '-'))
    print()
    # Landing order: strongly connected components of "needs a symbol of" among the files still to
    # land, in dependency order. A component of more than one file lands together or not at all.
    need = [p for p in union if not carried(p)]
    deps = dict((p, set()) for p in need)
    for (a, b) in edges:
        if a in deps and b in deps and a != b:
            deps[a].add(b)
    index, low, onstack, stack2, comps, counter = {}, {}, set(), [], [], [0]

    def strong(v):
        work = [(v, iter(sorted(deps[v], key=shown)))]
        index[v] = low[v] = counter[0]; counter[0] += 1; stack2.append(v); onstack.add(v)
        while work:
            node, it = work[-1]
            for w in it:
                if w not in index:
                    index[w] = low[w] = counter[0]; counter[0] += 1; stack2.append(w); onstack.add(w)
                    work.append((w, iter(sorted(deps[w], key=shown))))
                    break
                if w in onstack:
                    low[node] = min(low[node], index[w])
            else:
                work.pop()
                if work:
                    low[work[-1][0]] = min(low[work[-1][0]], low[node])
                if low[node] == index[node]:
                    comp = []
                    while True:
                        w = stack2.pop(); onstack.discard(w); comp.append(w)
                        if w == node:
                            break
                    comps.append(comp)
    for p in sorted(need, key=shown):
        if p not in index:
            strong(p)
    comp_of = dict((p, i) for i, c in enumerate(comps) for p in c)
    level = {}
    for i, c in enumerate(comps):  # Tarjan emits a component after everything it depends on
        below = set(comp_of[d] for p in c for d in deps[p]) - {i}
        level[i] = 1 + max([level[b] for b in below] or [0])
    print('== landing order: tiers of files that need only the product and the tiers above them')
    print('   (models created by name are not edges here: a parent links without its child and stops when it creates it)')
    for lv in sorted(set(level.values())):
        for i, c in enumerate(comps):
            if level[i] != lv:
                continue
            c = sorted(c, key=shown)
            tag = 'together (%d files, %d lines)' % (len(c), sum(row(p)['lines'] for p in c)) if len(c) > 1 else ''
            unres_here = sorted(set(x for p in c for x in row(p)['unres']))
            print('   tier %d  %s  %s%s' % (lv, ' '.join('%s[%d]' % (shown(p), row(p)['lines']) for p in c), tag,
                                           ('  UNRESOLVED: ' + ' '.join(unres_here)) if unres_here else ''))
    print()
    cut = tuple(d.strip() + os.sep for d in args.cut.split(',') if d.strip())
    inside = lambda q: shown(q).startswith(cut)  # noqa: E731
    crossing = collections.defaultdict(set)
    for (a, b), names in edges.items():
        if a in union and b in union and not inside(a) and inside(b):
            for nme in names:
                crossing[(shown(b), nme)].add(shown(a))
    print('== the seam into %s: symbols a closure file outside needs of one inside (%d)'
          % (args.cut, len(crossing)))
    for (b, nme), users in sorted(crossing.items()):
        print('   %-46s %-28s <- %s' % (nme, b, ' '.join(sorted(users))))
    if assumed:
        print('   (this run ASSUMES the product supplies: %s)' % ' '.join(sorted(assumed)))
    print()
    print('== op_pro_create with a name that is not a literal (not followed)')
    seen = set()
    for _n, c in per_root:
        for p, l, t in (c['dyn'] if c else ()):
            if (p, l) not in seen:
                seen.add((p, l)); print('   %s:%d  %s' % (shown(p), l, t))
    print()
    print('== OMSC_PR_POINTER gets and sets')
    for r in rows:
        for l, fn in r['ptr']:
            print('   %s:%d  %s' % (r['path'], l, fn))
    print()
    print('== files that do not compile against our headers')
    for r in rows:
        if not r['compiles']:
            print('   %s' % r['path'])
    hdr = ['file', 'lines', 'carried', 'compiles', 'unresolved', 'refused', 'topo_ok', 'topo_bus_radio',
           'statics', 'formats', 'formats_undeclared', 'icis', 'icis_undeclared', 'pr_pointer_sites', 'roots',
           'first_pulled_by', 'via', 'needed_by_files', 'symbols_needed_of_it', 'format_or_ici_names_not_resolved']
    out = ['\t'.join(hdr)]
    for p in sorted(union, key=shown):
        r = row(p)
        roots = [nm for nm, c in per_root if c and r in c['rows']]
        j = lambda xs: ' '.join(xs) or '-'  # noqa: E731
        out.append('\t'.join(str(x) for x in (
            r['path'], r['lines'], 'yes' if r['carried'] else 'no', 'yes' if r['compiles'] else 'no',
            j(r['unres']), j(r['refused']), j(r['topo_ok']), j(r['topo_no']), r['statics'], j(r['fmts']),
            j(r['fmts_new']), j(r['icis']), j(r['icis_new']), len(r['ptr']), j(roots),
            via[p][0], via[p][1] or '-',
            len(set(a for (a, b) in edges if b == p)),
            len(set().union(*[v for (a, b), v in edges.items() if b == p] or [set()])), r['opaque'])))
    if args.tsv:
        with open(args.tsv, 'w') as h:
            h.write('\n'.join(out) + '\n')
    else:
        print()
        print('\n'.join(out))


if __name__ == '__main__':
    main()
