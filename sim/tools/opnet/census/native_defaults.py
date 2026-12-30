#!/usr/bin/env python3
"""Every attribute default this product's own process models declare, against the default the
reference's .pr.m of the same name declares for the attribute it mirrors.

PROVENANCE: ours. The defaults on our side are measured: `netlab_native_defaults`
(sim/modules/registry/tests/native_defaults_tool.cpp) builds the registry and prints each model's
FsmDef::attributes, the scalars Network::add_module writes on a module of it. The reference's are
read from its .pr.m files by prm_attrs.py, as the device library's importer reads them
(nodelib_attrs.py): a default naming a symbol is that symbol's value.

Why it exists: a node model that leaves an attribute at its .pr.m default states nothing, and the
device library drops a value that only restates the default (sim/docs/node-models.md 2b). Where
our model declares another default than the reference's .pr.m, a node or a scenario that relies
on the default gets different behaviour here -- `ip_dispatch`'s `gateway`, "Enabled" in the
.pr.m and 0 here, is the first one found (2026-12-30). Every mismatch this lists is filed in
sim/docs/reference-findings.md, by model.

What "mirrors" means, and nothing looser: our attribute has the .pr.m attribute's name; or is
`<compound>.<field>`, a field of the first row of a compound the .pr.m declares, at any depth (our
ethernet_mac_v2 keeps `MAC Parameters` flat that way); or, marked "(by field name)", has the
name of exactly one field, at any depth, of the first rows of the .pr.m's compounds (wlan_mac's
`Address`). Anything else is listed as not mirrored, with the reason, and compared with nothing.
A field under a compound whose default has no rows is marked "(row template)": its default is
what a row the user adds starts from, and no node or scenario that leaves the compound at its
default ever reads it.

Verdicts:
    agrees               the same value (numbers compared as numbers)
    agrees-spelling      the same distribution or number written differently ("exponential (10)"
                         against "exponential (10.0)")
    agrees-symbol        ours is the name of a symbol of the .pr.m attribute, and that symbol's
                         value is the .pr.m's default ("Auto Assigned" against -1)
    DIFFERS              another value
    KIND                 ours is a string and the .pr.m's a number, or the other way
    not mirrored: ...    no .pr.m of the model's name, one that does not decode, no attribute of
                         that name, a compound we keep as one plain value, a public type

Usage:
    python3 -I sim/tools/opnet/census/native_defaults.py --tool build/modules/registry/netlab_native_defaults
        [--std ~/opnet_std/std] [--write FILE | --check FILE]

Prints the summary; --write writes the table, --check exits 1 if FILE is not what this tree
measures. Exits 77 (ctest's skip) when the reference library is not on this machine.
"""
import argparse, collections, math, os, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import nodelib_attrs as NA  # noqa: E402
import prm_attrs as P  # noqa: E402

TABLE_DEFAULT = os.path.join(HERE, 'native_defaults', 'table.tsv')


def unescape(s):
    return re.sub(r'\\(.)', lambda m: {'t': '\t', 'n': '\n', '\\': '\\'}.get(m.group(1), m.group(1)), s)


def ours(tool):
    out = subprocess.run([tool], check=True, capture_output=True, text=True).stdout
    rows = []
    for line in out.splitlines():
        if not line or line.startswith('#'):
            continue
        model, attr, kind, default, syms = line.split('\t')
        rows.append((model, unescape(attr), kind, unescape(default), syms))
    return rows


NUM = re.compile(r'[-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?')


def spelling(s):
    """A string with every number in it written one way, and its spaces gone."""
    return NUM.sub(lambda m: repr(float(m.group(0))), re.sub(r'\s+', '', s))


def text(v):
    if isinstance(v, float):
        return repr(v)
    if isinstance(v, bool):
        return str(int(v))
    return str(v)


def compare(kind, ours_v, theirs, symbols=()):
    """The verdict for our default (its kind and text) against the .pr.m's effective default.
    `symbols` is the .pr.m attribute's symbol map, [name, value] pairs: a string of ours that names
    one of them is compared by that symbol's value."""
    if isinstance(theirs, str):
        if kind != 'string':
            return 'KIND'
        if ours_v == theirs:
            return 'agrees'
        return 'agrees-spelling' if spelling(ours_v) == spelling(theirs) else 'DIFFERS'
    if theirs is None:
        return 'not mirrored: the .pr.m declares no default'
    if kind == 'objid':
        return 'not mirrored: ours is an object'
    if kind == 'string':
        named = [v for n, v in symbols if n == ours_v]
        if not named:
            return 'KIND'
        a, b = named[0], theirs
        return 'agrees-symbol' if float(a) == float(b) else 'DIFFERS'
    try:
        a, b = float(ours_v), float(theirs)
    except (TypeError, ValueError):
        return 'KIND'
    if a == b or (math.isnan(a) and math.isnan(b)):
        return 'agrees'
    return 'DIFFERS'


def row_decls(c):
    return {x['name']: x for x in c['children'][1]['row']}


def is_table(c):
    return c.get('type') == 'compound' and 'children' in c


def nested(decl, name, rows, path, template=False):
    """`name` within the attributes `decl` (a name -> declaration map), where `rows` is the
    enclosing compound's first row as default_of gives it (None: no rows, or the top level). A name
    the map does not hold is tried as `<compound>.<rest>` at each dot, which is how our models
    spell a field of a compound's first row (ethernet_mac_v2's `MAC Parameters.Promiscuous Mode`,
    bridge_dispatch_v2's `Bridge Configuration.Timers.Maximum Age`). Answers (path, declaration,
    effective default) or a reason."""
    a = decl.get(name)
    if a is not None:
        if a.get('type') == 'compound':
            return 'a compound in the .pr.m, a plain value here'
        if rows is not None and name in rows:
            return path + (name,), a, rows[name], template
        try:
            return path + (name,), a, NA.default_of(a, path + (name,)), template
        except NA.Refused as e:
            return str(e)
    why = 'the .pr.m declares no such attribute' if not path else f'the .pr.m row of {"/".join(path)!r} declares no {name!r}'
    for i, ch in enumerate(name):
        if ch != '.':
            continue
        head, rest = name[:i], name[i + 1:]
        c = decl.get(head)
        if c is None or not is_table(c):
            continue
        try:
            r = NA.default_of(c, path + (head,))
        except NA.Refused as e:
            return str(e)
        first = r[0] if r else None
        return nested(row_decls(c), rest, first, path + (head, '[0]'), template or not r)
    return why


def by_field_name(decl, name):
    """Every field called `name` in the first row of a compound the .pr.m declares, at any depth:
    (path, declaration, effective default)."""
    found = []

    def walk(d, rows, path, template):
        for n, a in d.items():
            if path and n == name and a.get('type') != 'compound':
                v = rows[n] if rows is not None and n in rows else None
                if v is None:
                    try:
                        v = NA.default_of(a, path + (n,))
                    except NA.Refused:
                        continue
                found.append((path + (n,), a, v, template))
            if is_table(a):
                try:
                    r = NA.default_of(a, path + (n,))
                except NA.Refused:
                    continue
                walk(row_decls(a), r[0] if r else None, path + (n, '[0]'), template or not r)

    walk(decl, None, (), False)
    return found


def theirs_of(decls, model, attr):
    """(path in the .pr.m, its declaration, its effective default, how it was found) or a reason."""
    try:
        decl = decls.of(model)
    except NA.Refused as e:
        return f'not mirrored: {e}'
    t = nested(decl, attr, None, ())
    if not isinstance(t, str):
        return '/'.join(t[0]), t[1], t[2], ' (row template)' if t[3] else ''
    if t != 'the .pr.m declares no such attribute':
        return f'not mirrored: {t}'
    # Our models often declare a field of the .pr.m's compound by its bare name (wlan_mac's
    # `Address`, a field of `Wireless LAN Parameters`). Mirrored only when exactly one field of
    # the .pr.m has that name, and marked so.
    f = by_field_name(decl, attr)
    if len(f) == 1:
        path, a, v, template = f[0]
        return '/'.join(path), a, v, ' (by field name)' + (' (row template)' if template else '')
    if len(f) > 1:
        return f'not mirrored: {len(f)} fields of the .pr.m are called {attr!r}'
    return f'not mirrored: {t}'


def table(tool, std):
    decls = NA.Decls(std)
    out = []
    for model, attr, kind, default, _syms in ours(tool):
        t = theirs_of(decls, model, attr)
        if isinstance(t, str):
            out.append((model, attr, kind, default, '', '', '', '', t))
            continue
        path, a, pdef, how = t
        out.append((model, attr, kind, default, path, a['type'], '' if pdef is None else text(pdef),
                    a.get('default_symbol') or '', compare(kind, default, pdef, a.get('symbols', [])) + how))
    return out


def render(rows):
    def esc(s):
        return s.replace('\\', '\\\\').replace('\t', '\\t').replace('\n', '\\n')
    head = ('# GENERATED by sim/tools/opnet/census/native_defaults.py --write: do not edit; ctest\n'
            '# netlab_native_defaults_current fails when it is stale.\n'
            '#model\tattribute\tkind\tdefault\tpr.m path\tpr.m type\tpr.m default\tpr.m default symbol\tverdict\n')
    return head + ''.join('\t'.join(esc(c) for c in r) + '\n' for r in rows)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--tool', required=True)
    ap.add_argument('--std', default=NA.STD)
    g = ap.add_mutually_exclusive_group()
    g.add_argument('--write', nargs='?', const=TABLE_DEFAULT)
    g.add_argument('--check', nargs='?', const=TABLE_DEFAULT)
    a = ap.parse_args()
    if not os.path.isdir(os.path.expanduser(a.std)):
        print(f'native_defaults: no reference library at {a.std}', file=sys.stderr)
        return 77
    rows = table(a.tool, os.path.expanduser(a.std))
    verdicts = collections.Counter(r[8].split(' (')[0] if not r[8].startswith('not mirrored') else 'not mirrored'
                                   for r in rows)
    print(f'native_defaults: {len(rows)} attributes of {len({r[0] for r in rows})} models: ' +
          ', '.join(f'{k} {v}' for k, v in sorted(verdicts.items())))
    for r in rows:
        if r[8].split(' (')[0] in ('DIFFERS', 'KIND'):
            print(f'  {r[8]:8} {r[0]}: {r[1]} = {r[3]!r} here, {r[4]} = {r[6]!r}'
                  + (f' ({r[7]})' if r[7] else '') + ' in the .pr.m')
    text_ = render(rows)
    if a.write:
        os.makedirs(os.path.dirname(a.write), exist_ok=True)
        with open(a.write, 'w') as f:
            f.write(text_)
    if a.check:
        with open(a.check) as f:
            if f.read() != text_:
                print(f'native_defaults: {a.check} is stale; run with --write and review the diff', file=sys.stderr)
                return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
