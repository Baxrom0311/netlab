#!/usr/bin/env python3
"""Rank what to port next by what it does to the device census, and by what it costs.

PROVENANCE: ours. It reads the device library's index (sim/modules/model/library/devices/index.tsv),
a list of the process-model names the product's registry holds, the product's static archives and
the reference installation's sources; nothing here is taken from the reference.

Two rankings, kept apart on purpose (sim/docs/node-models.md section 2a says why):

  models      every process model the library names and the registry lacks, with
                names      devices that name it
                completes  devices it would make model-complete if it landed alone
                to-1       devices it would bring to exactly one model short if it landed alone
                source     pr.c (ships as generated C), gen (ships as .pr.m only, and --generated
                           holds the .pr.c the reference's own op_mko wrote from it) or pr.m
                           (ships as .pr.m only and nothing was generated: cannot be costed)
                compiles   whether that .pr.c compiles to an object against our headers
                +files     reference sources its LINK closure needs that the product does not
                           already carry (the model's own file not counted)
                unres      symbols in that closure that neither the product nor any compilable
                           reference source defines
  components  every reference source the product does not carry, by how many of the missing
              models' link closures contain it and how many devices those models are named by.

The link closure is measured, not read: every source is compiled to an object, `nm` gives what
each defines and needs, and a symbol is resolved against the PRODUCT first (so a procedure this
product already supplies does not drag in the reference's file for it), then against the
reference's objects. A symbol with two reference definers is resolved to the first in path order
and the model is flagged `ambiguous` so nobody plans around the figure without looking.

MODELS CREATED BY NAME are followed. `op_pro_create ("oms_simple_cpu", ...)` is a string, not a
symbol, so `nm` cannot see it: until 2026-12-22 oms_resource_manager's `+files` read 0 while the
model it spawns needed five files and eight Oma_Ot_* names of its own. Every source is now also
read (comments removed) for `op_pro_create` with a string literal, and a child the registry does
not hold joins the closure as its own .pr.c, with everything that needs; a child that ships only
as .pr.m, or whose .pr.c does not compile, is reported under `unres` as `model:<name>`. The
`by-name` column counts the children a closure pulled in this way. WHAT IS STILL NOT SEEN: a call
whose name is a variable (`op_pro_create (proc_model_name, ...)`); `--closure-of` lists each such
call by file and line so that it is read rather than assumed away, and the model table marks the
row `dynamic`.

GENERATED MODELS. 181 of the library's 353 process models ship as .pr.m with no .pr.c. Until
2026-12-22 this script printed `pr.m` for them and stopped, which put every one of the cheapest
census moves in the column it could not cost. `op_mko -type pr -m <model>` in the reference
installation writes the .pr.c the product itself compiles; `--generated DIR` names a directory of
such files (kept OUTSIDE the repository, with a manifest; ~/netlab-oracles/opnet/ema/src/
nlgenpr_generate.py produces both) and they join the sources like any other. A reference file of
the same name wins, and a `_control` subdirectory is never read. Paths of generated files print
as `generated:<path under DIR>`.

A source that does not compile contributes no object: a closure that needs a symbol only such a
file defines reports the symbol under `unres`, which is the honest answer -- it cannot link today.

Usage:
    python3 -I sim/tools/opnet/port_rank.py ~/opnet_std/std \\
        --include sim/modules/refport/include:sim/modules/refport/ref/include \\
        --index sim/modules/model/library/devices/index.tsv \\
        --registry registry.txt --build build --objdir /some/scratch --top 15 \\
        --generated ~/netlab-oracles/opnet/generated-pr

`--registry` is one model name per line or whitespace separated; the `registry:` line that
netlab_device_coverage_tests prints is exactly that list. `--build` is a build directory; every
`libnetlab_*.a` under it is read for the symbols the product defines.
"""

import argparse
import collections
import concurrent.futures
import glob
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import port_gap  # noqa: E402  (same directory; shares HOST_DEFINES so the two cannot disagree)


# Names the linker itself supplies; `nm` lists them as undefined in a position-independent object.
LINKER_SYMBOLS = frozenset(('_GLOBAL_OFFSET_TABLE_',))


def compile_object(args):
    path, obj, include_dirs, reference_include, compiler = args
    if os.path.exists(obj) and os.path.getmtime(obj) >= os.path.getmtime(path):
        return path, obj, 0
    os.makedirs(os.path.dirname(obj), exist_ok=True)
    cmd = [compiler, '-c', '-std=gnu11', '-w', '-o', obj]
    for directory in include_dirs:
        cmd += ['-I', directory]
    cmd += ['-I', reference_include, '-I', os.path.dirname(path)]
    cmd += list(port_gap.HOST_DEFINES)
    cmd.append(path)
    proc = subprocess.run(cmd, capture_output=True, text=True, env=dict(os.environ, LC_ALL='C'))
    if proc.returncode != 0 and os.path.exists(obj):
        os.remove(obj)
    return path, obj, proc.returncode


def nm_symbols(path, dynamic=False):
    """(defined, undefined) external symbols of an object, archive or shared library."""
    cmd = ['nm', '-g'] + (['-D'] if dynamic else []) + [path]
    proc = subprocess.run(cmd, capture_output=True, text=True, env=dict(os.environ, LC_ALL='C'))
    if proc.returncode != 0:
        raise SystemExit('port_rank: nm failed on %s: %s' % (path, proc.stderr.strip()))
    defined, undefined = set(), set()
    for line in proc.stdout.splitlines():
        parts = line.split()
        if len(parts) < 2:
            continue
        kind, name = parts[-2], parts[-1]
        name = name.split('@')[0]
        if kind == 'U':
            undefined.add(name)
        elif kind in 'TDBRCGSVW' or kind in 'iu':
            defined.add(name)
    return defined, undefined


_COMMENT = re.compile(r'/\*.*?\*/', re.S)
_PRO_CREATE = re.compile(r'\bop_pro_create\s*\(\s*("([A-Za-z0-9_]+)"|[^,)]*)')


def created_by_name(path):
    """(literal child names, [(line, text) of calls whose name is not a literal]) for one source.

    Comments are blanked first, keeping the line numbers, so a commented-out call is not a call."""
    with open(path, encoding='latin-1') as handle:
        text = handle.read()
    text = _COMMENT.sub(lambda m: re.sub(r'[^\n]', ' ', m.group(0)), text)
    literal, dynamic = set(), []
    for match in _PRO_CREATE.finditer(text):
        if match.group(2):
            literal.add(match.group(2))
        else:
            dynamic.append((text.count('\n', 0, match.start()) + 1, match.group(1).strip()))
    return literal, dynamic


def host_symbols():
    """What the C library and libm define, so their names are not reported as unresolved."""
    names = set()
    for lib in ('libc.so.6', 'libm.so.6'):
        proc = subprocess.run(['gcc', '-print-file-name=' + lib], capture_output=True, text=True)
        path = os.path.realpath(proc.stdout.strip())
        if os.path.isfile(path):
            names |= nm_symbols(path, dynamic=True)[0]
    return names


def read_index(path):
    devices = {}
    with open(path, encoding='utf-8') as handle:
        header = handle.readline().lstrip('#').rstrip('\n').split('\t')
        col = header.index('process_models')
        txcol, rxcol = header.index('transmitters'), header.index('receivers')
        for line in handle:
            row = line.rstrip('\n').split('\t')
            if len(row) <= col:
                row += [''] * (col + 1 - len(row))
            models = set(m for m in row[col].replace(',', ' ').split() if m)
            devices[row[0]] = (models, int(row[txcol]) + int(row[rxcol]))
    return devices


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('reference')
    parser.add_argument('--include', action='append', default=[], metavar='DIR[:DIR...]')
    parser.add_argument('--index', required=True)
    parser.add_argument('--registry', required=True)
    parser.add_argument('--build', required=True)
    parser.add_argument('--objdir', required=True)
    parser.add_argument('--jobs', type=int, default=8)
    parser.add_argument('--top', type=int, default=15)
    parser.add_argument('--compiler', default=os.environ.get('CC', 'gcc'))
    parser.add_argument('--land', action='append', default=[], metavar='MODEL[,MODEL...]',
                        help='what the census becomes if exactly these models are added to the '
                             'registry (repeatable: each use is its own what-if)')
    parser.add_argument('--generated', default='', metavar='DIR',
                        help='a directory of .pr.c files op_mko generated from .pr.m-only models, '
                             'laid out like the reference root')
    parser.add_argument('--closure-of', default='',
                        help='comma-separated model or file base names: print each link closure in full')
    args = parser.parse_args(argv)

    root = os.path.abspath(os.path.expanduser(args.reference))
    reference_include = os.path.join(root, 'include')
    include_dirs = [os.path.abspath(os.path.expanduser(p))
                    for entry in args.include for p in entry.split(':') if p]

    devices = read_index(args.index)
    with open(args.registry, encoding='utf-8') as handle:
        have = set(handle.read().split())
    if not have:
        raise SystemExit('port_rank: the registry list is empty, which would rank everything as missing')

    archives = sorted(glob.glob(os.path.join(args.build, '**', 'libnetlab_*.a'), recursive=True))
    if not archives:
        raise SystemExit('port_rank: no libnetlab_*.a under %s -- build it first' % args.build)
    product = set()
    for archive in archives:
        product |= nm_symbols(archive)[0]
    host = host_symbols()

    sources = port_gap.find_sources(root)
    work = [(p, os.path.join(args.objdir, os.path.relpath(p, root) + '.o'),
             include_dirs, reference_include, args.compiler) for p in sources]
    generated = set()
    gen_root = os.path.abspath(os.path.expanduser(args.generated)) if args.generated else ''
    if gen_root:
        shipped = set(os.path.basename(p) for p in sources)
        control = os.path.join(gen_root, '_control') + os.sep
        for p in port_gap.find_sources(gen_root):
            if p.startswith(control) or os.path.basename(p) in shipped:
                continue
            generated.add(p)
            # A generated file sits where its .pr.m sits in the reference, so a header beside the
            # .pr.m is found by adding that directory.
            beside = os.path.join(root, os.path.dirname(os.path.relpath(p, gen_root)))
            work.append((p, os.path.join(args.objdir, '_generated', os.path.relpath(p, gen_root) + '.o'),
                         include_dirs + [beside], reference_include, args.compiler))
        sources = sources + sorted(generated)

    def shown(path):
        if path in generated:
            return 'generated:' + os.path.relpath(path, gen_root)
        return os.path.relpath(path, root)
    objects, failed = {}, []
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for path, obj, code in pool.map(compile_object, work):
            if code == 0:
                objects[path] = obj
            else:
                failed.append(path)

    defines, needs = {}, {}
    definers = collections.defaultdict(list)
    for path in sorted(objects):
        d, u = nm_symbols(objects[path])
        defines[path], needs[path] = d, u
        for name in d:
            definers[name].append(path)

    by_base = {}
    for path in sources:
        by_base.setdefault(os.path.basename(path), path)

    children, dynamic_calls = {}, {}
    for path in sources:
        children[path], dynamic_calls[path] = created_by_name(path)

    def carried(path):
        # The product carries a reference file when every external it defines is in the product.
        d = defines.get(path)
        return bool(d) and d <= product

    by_name = {}  # start -> {child model: the file whose op_pro_create names it}

    def closure(start):
        """(files beyond `start`, unresolved symbols, ambiguous symbols) for one source.

        A child created by name that the registry lacks is followed as a file; `by_name[start]`
        records which were, and one with nothing to follow is unresolved as `model:<name>`."""
        seen, files, unresolved, ambiguous = {start}, [], set(), set()
        stack = [start]
        pulled = by_name.setdefault(start, {})
        while stack:
            cur = stack.pop()
            for child in sorted(children.get(cur, ())):
                if child in have:
                    continue
                target = by_base.get(child + '.pr.c')
                if target is None or target not in objects:
                    unresolved.add('model:' + child)
                    continue
                pulled.setdefault(child, cur)
                if target not in seen:
                    seen.add(target)
                    files.append(target)
                    stack.append(target)
            for name in sorted(needs.get(cur, ())):
                if name in product or name in host or name in defines.get(cur, ()) or name in LINKER_SYMBOLS:
                    continue
                where = definers.get(name)
                if not where:
                    unresolved.add(name)
                    continue
                if len(where) > 1:
                    ambiguous.add(name)
                target = where[0]
                if target not in seen:
                    seen.add(target)
                    files.append(target)
                    stack.append(target)
        return sorted(files), unresolved, ambiguous

    required = set().union(*(m for m, _ in devices.values()))
    missing = sorted(required - have)
    names = collections.Counter()
    completes = collections.Counter()
    to_one = collections.Counter()
    one_short = one_short_txfree = d1 = 0
    for dev, (models, transceivers) in devices.items():
        lack = models - have
        for m in lack:
            names[m] += 1
        if not lack:
            d1 += 1
        if len(lack) == 1:
            completes[next(iter(lack))] += 1
            one_short += 1
            one_short_txfree += transceivers == 0
        if len(lack) == 2:
            for m in lack:
                to_one[m] += 1

    print('reference root   %s' % root)
    print('sources          %d, %d compile to an object, %d do not' % (len(sources), len(objects), len(failed)))
    if gen_root:
        print('generated        %d read from %s, %d compile to an object'
              % (len(generated), gen_root, sum(1 for p in generated if p in objects)))
    print('product archives %d, defining %d external symbols' % (len(archives), len(product)))
    print('registry         %d names; library names %d across %d devices; missing %d'
          % (len(have), len(required), len(devices), len(missing)))
    print('census           D1 %d, one model short %d, of which transceiver-free %d'
          % (d1, one_short, one_short_txfree))
    print()

    rows, model_closure = [], {}
    for m in missing:
        path = by_base.get(m + '.pr.c')
        if path is None:
            rows.append((m, 'pr.m', '-', None, None, '', None))
            continue
        kind = 'gen' if path in generated else 'pr.c'
        if path not in objects:
            rows.append((m, kind, 'no', None, None, '', None))
            continue
        files, unresolved, ambiguous = closure(path)
        new = [f for f in files if not carried(f)]
        model_closure[m] = (path, new, unresolved)
        dynamic = any(dynamic_calls.get(f) for f in [path] + files)
        rows.append((m, kind, 'yes', len(new), len(unresolved),
                     ('  ambiguous' if ambiguous else '') + ('  dynamic' if dynamic else ''),
                     len(by_name[path])))
    rows.sort(key=lambda r: (-completes[r[0]], -to_one[r[0]], -names[r[0]], r[0]))

    def show(title, selected):
        print(title)
        print('   %-30s %5s %9s %5s %6s %8s %6s %5s %7s' %
              ('process model', 'names', 'completes', 'to-1', 'source', 'compiles', '+files', 'unres', 'by-name'))
        for m, src, comp, nfiles, nunres, flags, nchildren in selected:
            print('   %-30s %5d %9d %5d %6s %8s %6s %5s %7s%s' %
                  (m, names[m], completes[m], to_one[m], src, comp,
                   '-' if nfiles is None else nfiles, '-' if nunres is None else nunres,
                   '-' if nchildren is None else nchildren, flags))
        print()

    show('== missing models, by devices completed, then brought to one short, then named (top %d)' % args.top,
         rows[:args.top])
    portable = [r for r in rows if r[1] in ('pr.c', 'gen')]
    portable.sort(key=lambda r: (-completes[r[0]], -to_one[r[0]], -names[r[0]], r[0]))
    show('== of those, every one with C to port: shipped as .pr.c, or generated (%d)' % len(portable), portable)

    # Components: which unported reference file sits in the most missing models' closures.
    in_models = collections.defaultdict(set)
    for m, (path, new, _unres) in model_closure.items():
        for f in new:
            in_models[f].add(m)
    comp_rows = []
    for f, models in in_models.items():
        devs = set(d for d, (ms, _) in devices.items() if ms & models)
        _files, unresolved, _amb = closure(f)
        own_unres = sorted(n for n in needs[f]
                           if n not in product and n not in host and n not in LINKER_SYMBOLS and n not in defines[f]
                           and not definers.get(n))
        deps = [x for x in _files if not carried(x)]
        comp_rows.append((len(devs), len(models), shown(f), len(deps), own_unres))
    comp_rows.sort(key=lambda r: (-r[0], -r[1], r[3], r[2]))
    print('== unported support components, by devices behind the models that need them (top %d)' % args.top)
    print('   %7s %6s %6s  %-46s %s' % ('devices', 'models', '+deps', 'reference source', 'own unresolved symbols'))
    for devs, nmodels, rel, ndeps, own in comp_rows[:args.top]:
        print('   %7d %6d %6d  %-46s %s' % (devs, nmodels, ndeps, rel, ' '.join(own) or '-'))
    print()
    leaf = [r for r in comp_rows if r[3] == 0 and not r[4]]
    print('== of those, the ones that link against the product as it stands: +deps 0, nothing unresolved (%d)'
          % len(leaf))
    for devs, nmodels, rel, ndeps, own in leaf:
        print('   %7d %6d  %s' % (devs, nmodels, rel))
    print()

    def census_of(registry):
        complete = short = short_txfree = 0
        for _dev, (models, transceivers) in devices.items():
            lack = len(models - registry)
            complete += lack == 0
            short += lack == 1
            short_txfree += lack == 1 and transceivers == 0
        return complete, short, short_txfree

    for entry in args.land:
        extra = set(w for w in entry.split(',') if w)
        unknown = sorted(extra - required)
        before, after = census_of(have), census_of(have | extra)
        print('== what-if: land %s' % ' '.join(sorted(extra)))
        if unknown:
            print('   NOT NAMED BY ANY DEVICE (moves nothing): %s' % ' '.join(unknown))
        print('   D1 %d -> %d   one model short %d -> %d   of which transceiver-free %d -> %d'
              % (before[0], after[0], before[1], after[1], before[2], after[2]))
        gained = sorted(d for d, (ms, _) in devices.items() if (ms - have) and not (ms - have - extra))
        if gained:
            print('   newly model-complete: %s' % ' '.join(gained))
        print()

    for want in [w for w in args.closure_of.split(',') if w]:
        path = by_base.get(want + '.pr.c') or by_base.get(want + '.ex.c') or by_base.get(want)
        if path is None or path not in objects:
            print('== closure of %s: no compilable source of that name' % want)
            continue
        files, unresolved, ambiguous = closure(path)
        print('== closure of %s: %d files, %d not carried, %d unresolved'
              % (shown(path), len(files), sum(1 for f in files if not carried(f)), len(unresolved)))
        for f in files:
            print('   %s %s' % ('carried ' if carried(f) else 'NEEDED  ', shown(f)))
        for child, where in sorted(by_name[path].items()):
            print('   by name     %s, created in %s' % (child, shown(where)))
        for f in [path] + files:
            for line, text in dynamic_calls.get(f, ()):
                print('   NOT FOLLOWED %s:%d op_pro_create (%s, ...): the name is not a literal'
                      % (shown(f), line, text))
        for name in sorted(unresolved):
            print('   unresolved  %s' % name)
        for name in sorted(ambiguous):
            print('   ambiguous   %s: %s' % (name, ' '.join(shown(p) for p in definers[name])))
        print()
    return 0


if __name__ == '__main__':
    sys.exit(main())
