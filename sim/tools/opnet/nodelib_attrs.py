#!/usr/bin/env python3
"""Type the attribute values a reference node model sets on its modules, for the device library.

PROVENANCE: ours. It reads what ~/netlab-oracles/opnet/ema/tools/ndstruct.py extracts from a node
model's EMA dump and the reference's process models through prm_attrs.py; it copies no code.

A node model sets a module attribute in one of two places (measured 2026-12-26 over the 402
extracted models, sim/docs/node-models.md section 2b):

  - the node's interface: an attribute assignment (OBJ_ND_ATTR_ASSGN) names one of the node's
    promoted attributes, and the promotion's `merged names` say which `<module>.<attribute>` it
    stands for -- `LAN Type` is `llm_mac.LAN_type` in eth_shared_lan_adv;
  - the module object itself: an attribute whose promotion the node model disables, given a value
    there.

Either way the value is a symbol of the attribute's own map, a plain value, or for a compound
attribute a count of rows, each setting some of its row attributes. This module types each one
against the declaration in the module's process model (.pr.m), or in a child process model's for a
name `<child>.<attribute>` (finding K116), and decides whether it only restates the declared
default -- which it does when the effective value, every row filled out with its row attributes'
defaults as the reference fills them, equals the attribute's effective default.

A value it cannot type is refused by name, never guessed at; the reason is the sentence the
library's module_attrs.tsv records.
"""
import math, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import prm_attrs as P  # noqa: E402

STD = os.environ.get('NETLAB_OPNET_STD', os.path.expanduser('~/opnet_std/std'))


class Refused(Exception):
    """A value this module will not type; str() is the reason."""


class Decls:
    """The model attributes each reference process model declares, by name, read once."""

    def __init__(self, root=STD):
        self.path = {}
        for d, _, fs in os.walk(root):
            for f in fs:
                if f.endswith('.pr.m'):
                    self.path.setdefault(f[:-5], os.path.join(d, f))
        self.cache = {}

    def of(self, model):
        if model not in self.cache:
            p = self.path.get(model)
            if p is None:
                self.cache[model] = Refused(f'process model {model} has no .pr.m in the reference library')
            else:
                try:
                    self.cache[model] = {a['name']: a for a in P.model_attributes(open(p, 'rb').read())}
                except (P.Bad, ValueError, IndexError, KeyError) as e:
                    self.cache[model] = Refused(f'{model}.pr.m does not decode ({e.__class__.__name__})')
                except Exception as e:  # struct.error and the like: still a refusal, by name
                    self.cache[model] = Refused(f'{model}.pr.m does not decode ({e.__class__.__name__})')
        v = self.cache[model]
        if isinstance(v, Refused):
            raise v
        return v

    def declaration(self, model, name):
        """The declaration of attribute `name` of a module running `model`: the model's own, or for
        `<child>.<attribute>` the child model's `<attribute>` (finding K116)."""
        own = self.of(model)
        if name in own:
            return own[name], None
        child, dot, rest = name.partition('.')
        if dot and child in self.path:
            decl = self.of(child)
            if rest in decl:
                return decl[rest], child
            raise Refused(f'child process model {child} declares no attribute {rest!r}')
        raise Refused(f'{model}.pr.m declares no attribute {name!r}')


NUM = re.compile(r'^\(\s*(?:double|int|long)\s*\)\s*')


def number(tok):
    t = NUM.sub('', str(tok).strip())
    try:
        return int(t) if re.fullmatch(r'[-+]?\d+', t) else float(t)
    except ValueError:
        raise Refused(f'value {tok!r} is not a number')


def symbol_value(a, sym):
    for disp, sv in a.get('symbols', []):
        if disp == sym:
            return sv
    raise Refused(f'attribute {a["name"]!r} names symbol {sym!r}, which its map does not hold')


def public(a, path):
    if 'public' in a:
        raise Refused(f'{"/".join(path)} is of public type {a["public"]!r}, whose definition is not in the .pr.m')


def default_of(a, path=()):
    """The attribute's effective default: a plain value, or a compound's rows."""
    public(a, path or (a['name'],))
    try:
        if a['type'] == 'compound':
            omitted = []
            rows = P.rows(a, None, omitted, path or (a['name'],))
            if omitted:
                raise Refused(f'{"/".join(omitted[0])} is of a public type, whose default is not in the .pr.m')
            return rows
        return P.resolve(a)
    except P.Unresolved as e:
        raise Refused(str(e))
    except P.Bad as e:
        raise Refused(f'the declared default of {a["name"]!r} does not resolve: {e}')


def plain(a, raw, quoted):
    t = a['type']
    if t == 'compound':
        if raw == 'EMAC_NULL_OBJ_ID':
            # 161 node-interface assignments: no compound object at all. Whether the reference
            # reads that as zero rows or as the declared default is not settled here, so it is
            # not guessed at.
            raise Refused(f'attribute {a["name"]!r} is a compound given EMAC_NULL_OBJ_ID '
                          '(no rows, or the default: not settled)')
        raise Refused(f'attribute {a["name"]!r} is a compound and is given the plain value {raw!r}')
    if t in ('string', 'file'):
        if not quoted:
            raise Refused(f'attribute {a["name"]!r} is a string and is given {raw!r}')
        return raw
    v = number(raw)
    if t in ('integer', 'toggle', 'color'):
        if isinstance(v, float):
            if not v.is_integer():
                raise Refused(f'attribute {a["name"]!r} is an integer and is given {raw!r}')
            v = int(v)
        return v
    return float(v)


def effective(a, val, path, dropped=None):
    """The effective value of the extracted assignment `val` to attribute `a`. A row field the
    row no longer declares is left out and named in `dropped` (a list), with its reason."""
    public(a, path)
    k = val.get('kind')
    if k == 'symbol':
        sv = symbol_value(a, val['value'])
        if a['type'] == 'compound':
            try:
                omitted = []
                rows = P.rows(a, sv, omitted, path)
            except (P.Unresolved, P.Bad) as e:
                raise Refused(str(e))
            if omitted:
                raise Refused(f'{"/".join(omitted[0])} is of a public type, whose default is not in the .pr.m')
            return rows
        if a['type'] in ('string', 'file'):
            return sv
        return plain(a, sv, False) if not isinstance(sv, str) else plain(a, sv, True)
    if k == 'scalar':
        return plain(a, val['value'], val.get('quoted', False))
    if k == 'compound':
        if a['type'] != 'compound':
            raise Refused(f'attribute {a["name"]!r} is a {a["type"]} and is given rows')
        rows = val.get('rows', [])
        if val.get('count') is not None and val['count'] != len(rows):
            raise Refused(f'{"/".join(path)} states {val["count"]} rows and lists {len(rows)}')
        row_def = {c['name']: c for c in a['children'][1]['row']}
        out = []
        for i, row in enumerate(rows):
            eff = {}
            for c in a['children'][1]['row']:
                here = path + (f'[{i}]', c['name'])
                if 'public' in c:
                    continue  # left out of the row unless the row sets it, which is refused below
                eff[c['name']] = default_of(c, here)
            for f in row:
                c = row_def.get(f['name'])
                here = path + (f'[{i}]', f['name'])
                if c is None:
                    # A field the node model sets and the current .pr.m row does not declare: the
                    # node model was saved against an older row (797 values in 173 models,
                    # measured 2026-12-30 -- `Background Traffic Characteristics` in
                    # atm4_crossconn_adv's `ATM Parameters`, `Multicast Mode` in IP's `Interface
                    # Information`). No model can name it: op_ima_obj_attr_get asks for a
                    # declared attribute, and nothing declares this one. So it is left out and the
                    # rest of the row is typed; module_attrs.tsv names every field dropped.
                    if dropped is None:
                        raise Refused(f'{"/".join(here)}: the row declares no such attribute')
                    dropped.append(f'{"/".join(here)}: the row declares no such attribute' + moved(a, f, here))
                    continue
                if f.get('promoted'):
                    raise Refused(f'{"/".join(here)} is promoted from inside a row')
                eff[f['name']] = effective(c, f, here, dropped)
            out.append(eff)
        return out
    raise Refused(f'{"/".join(path)}: {val.get("why", "a value of kind " + repr(k))}')


def nested(a, name, at=()):
    """The first row attribute named `name` declared anywhere beneath compound `a`'s row, as (its
    path below the row, its declaration), or None."""
    for c in a['children'][1]['row']:
        if c['name'] == name:
            return at + (c['name'],), c
        if c.get('type') == 'compound' and 'children' in c:
            got = nested(c, name, at + (c['name'], '[0]'))
            if got:
                return got
    return None


def moved(a, f, here):
    """What a dropped field's value would have been where the row now declares a field of its name
    (`RIP Parameters` rows used to set `Timers` at the top level; rip_v3.pr.m nests it), as the tail
    of its record: the reference's loader does not move it there either, so the value is lost
    exactly when it differs from that field's default."""
    got = nested(a, f['name'])
    if got is None:
        return ''
    where, c = got
    at = '/'.join(where)
    try:
        if same(effective(c, f, here), default_of(c, here)):
            return f'; the row declares one at {at}, whose default this value equals'
        return f'; the row declares one at {at}, and this value differs from its default there'
    except Refused as e:
        return f'; the row declares one at {at}, where this value does not type ({e})'


def same(x, y):
    if isinstance(x, list) and isinstance(y, list):
        return len(x) == len(y) and all(same(a, b) for a, b in zip(x, y))
    if isinstance(x, dict) and isinstance(y, dict):
        return x.keys() == y.keys() and all(same(x[k], y[k]) for k in x)
    if isinstance(x, (int, float)) and isinstance(y, (int, float)) and not isinstance(x, bool):
        return float(x) == float(y)
    return x == y


def to_json(a, v, path):
    """The library's typed value ({'t', 'v'}) for effective value `v` of attribute `a`: a compound is
    a list of rows, each row a compound of its row attributes in declaration order."""
    t = a['type']
    if t != 'compound' and v is None:
        # A string the .pr.m declares with no default stores none (prm_attrs.value); 126 rows of
        # mpls_ldp_mgr's `LDP Parameters` fill `Export Policies` from one. What the reference
        # reads from it is not settled here, and the library format has no null.
        raise Refused(f'{"/".join(path)} has no value: the .pr.m declares no default for it')
    if t == 'compound':
        rows = []
        for i, r in enumerate(v):
            fields = []
            for c in a['children'][1]['row']:
                if c['name'] in r:
                    fields.append({'name': c['name'],
                                   'value': to_json(c, r[c['name']], path + (f'[{i}]', c['name']))})
            rows.append({'t': 'compound', 'v': fields})
        return {'t': 'list', 'v': rows}
    if t in ('string', 'file'):
        return {'t': 'string', 'v': v}
    if t == 'toggle':
        return {'t': 'bool', 'v': bool(v)}
    if t in ('integer', 'color'):
        return {'t': 'int', 'v': int(v)}
    if t == 'double':
        if not math.isfinite(float(v)):
            raise Refused(f'{"/".join(path)} is {v!r}, which the library format does not carry')
        return {'t': 'double', 'v': float(v)}
    raise Refused(f'{"/".join(path)} is of type {t!r}, which no value kind here carries')


def depth(v, d=0):
    if v['t'] in ('list', 'compound'):
        inner = v['v'] if v['t'] == 'list' else [f['value'] for f in v['v']]
        return max([depth(x, d + 1) for x in inner] or [d + 1])
    return d


def type_assignment(decls, model, name, val, dropped=None):
    """(json value, restates default, child model or None) for one assignment, or Refused. Given a
    list `dropped`, a row field the row does not declare is left out and named there; without
    one it is refused."""
    a, child = decls.declaration(model, name)
    path = (name,)
    eff = effective(a, val, path, dropped)
    if same(eff, default_of(a, path)):
        # Proven equal to the declared default, so not written: whether it could be is moot. (A
        # default holding a string with no value, 204 of them, is still a restatement.)
        return None, True, child
    j = to_json(a, eff, path)
    if depth(j) > 32:
        raise Refused(f'{name} nests deeper than the library format allows (32)')
    return j, False, child
