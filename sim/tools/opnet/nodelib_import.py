#!/usr/bin/env python3
"""Build the device library under sim/modules/model/library/devices/ from extracted node models.

Input: the staging directory written by ~/netlab-oracles/opnet/ema/tools/nd-json.py, one JSON
file per reference node model holding the structural facts `ndstruct.py` prints -- the module
list, the process model each module runs, the stream wiring with its source and destination
indices and each stream's extended attributes (IP's `ip addr index`), the statistic wires with
their source statistic, destination instat index and triggers (format minor 5), the transceiver
channel counts, the promoted attributes, and the node's self description (its characteristics,
comparators and values, format minor 3).  The extractor and the
generated EMA sources it reads stay outside this repository (sim/docs/node-models.md section 1).

Output: one .nlm JSON document per reference model family, plus index.json, the census the
library's test checks the documents against.

    python3 sim/tools/opnet/nodelib_import.py --in ~/netlab-oracles/opnet/ema/nd-json \
        --out sim/modules/model/library/devices
"""
import argparse, glob, json, os, sys
from collections import Counter

# Our ModuleKind for each object kind the extractor reports.
MODULE_KIND = {
    'processor': 'processor',
    'queue': 'queue',
    'pt transmitter': 'transmitter', 'bus transmitter': 'transmitter',
    'radio transmitter': 'transmitter',
    'pt receiver': 'receiver', 'bus receiver': 'receiver', 'radio receiver': 'receiver',
    'antenna': 'other',
}
# Object kinds this product refuses, each with the reason it gives. An External System module
# (OBJ_ND_ESYS, which the extractor reports as 'esys') is one: issue #249 settled that the External
# System Interface is refused by name, and a module with nothing behind it must not arrive in the
# library looking like one of ours. 0 of the 402 extracted node models hold one (2026-12-22).
REFUSED_KIND = {
    'esys': 'an External System (esys) module needs the External System Interface, which this '
            'product refuses by name (sim/docs/process.md section 13.1)',
}
# A statistic wire's triggers. The reference stores them as one bit set, the node model's `trigger`,
# with the two thresholds beside it; the bits are its own OPC_TRIG_* constants
# (opnet_constants.h:141-147, PROVENANCE: the reference's values, copied). A threshold is stated
# only when its bit is set: the value beside a clear bit is what the editor left there, not a
# trigger (finding K115).
OPC_TRIG_RISING_EDGE = 0x1
OPC_TRIG_FALLING_EDGE = 0x2
OPC_TRIG_REPEAT = 0x4
OPC_TRIG_ZERO_CROSSING = 0x8
OPC_TRIG_HIGH_THRESH = 0x10
OPC_TRIG_LOW_THRESH = 0x20
OPC_TRIG_ALL = 0x3F


def wire_triggers(w):
    """The `triggers` object of a statistic wire, or a string saying why it cannot be read."""
    bits = w.get('trigger')
    if not isinstance(bits, int) or isinstance(bits, bool):
        return f'its trigger bit set is {bits!r}, not an integer'
    if bits & ~OPC_TRIG_ALL:
        return f'its trigger bit set {bits:#x} holds a bit no OPC_TRIG_* constant names'

    def thresh(bit, key):
        if not bits & bit:
            return None
        v = w.get(key)
        return float(v) if isinstance(v, (int, float)) and not isinstance(v, bool) else key
    low, high = thresh(OPC_TRIG_LOW_THRESH, 'low thresh'), thresh(OPC_TRIG_HIGH_THRESH, 'high thresh')
    for v in (low, high):
        if isinstance(v, str):
            return f'its {v} is enabled and carries no number'
    return {'rising': bool(bits & OPC_TRIG_RISING_EDGE), 'falling': bool(bits & OPC_TRIG_FALLING_EDGE),
            'repeated': bool(bits & OPC_TRIG_REPEAT), 'zero_crossing': bool(bits & OPC_TRIG_ZERO_CROSSING),
            'low': low, 'high': high}


TRANSCEIVER = ('transmitter', 'receiver')
STREAM_SOURCE = ('receiver', 'processor', 'queue', 'generator')
STREAM_SINK = ('transmitter', 'processor', 'queue', 'sink')

# A processor or queue whose node model does not set `process model` runs the reference's own
# default for the object, which is `sink` -- the reason ~/netlab-oracles/opnet/ema/src/nlfix.em.c
# has to repoint the station's `sink` module at a repaired copy before a run.
DEFAULT_PROCESS_MODEL = 'sink'

# A self-description characteristic's comparator code, ema.h EmaC_Selfdesc_Comparator_*.
COMPARATOR = ['equals', 'oneof', 'range', 'contains', 'is']


def value(kind, v):
    return {'t': kind, 'v': v}


# A stream's extended attribute (finding K174): the node model adds it to the stream object with
# its own properties -- the reference's data-type code and a default -- and sets its value there.
# The codes are the ones prm_attrs.py decodes in a .pr.m's attribute records (0 integer, 1 double,
# 2 toggle, 4 string); the corpus holds one such attribute, IP's `ip addr index` (integer, 4026
# streams in 215 node models, measured 2026-12-26). It is carried with the value the node model
# sets: the attribute does not exist on a stream without it, so there is no default to restate.
STREAM_ATTR_TYPES = {0: 'int', 1: 'double', 2: 'bool', 4: 'string'}


def stream_attr(a):
    """The typed `value` of a stream's extended attribute, or a string saying why it is refused."""
    kind = STREAM_ATTR_TYPES.get(a.get('data type'))
    if kind is None:
        return f'has the data-type code {a.get("data type")!r}, which no type here reads'
    if a.get('promoted') is not False:
        return 'is promoted (or its promotion is not stated): its value is set outside the node model'
    raw = a.get('value')
    if raw is None:
        return 'is added and given no value'
    try:
        if kind == 'int':
            return value('int', int(raw))
        if kind == 'double':
            return value('double', float(raw))
        if kind == 'bool':
            return value('bool', int(raw) != 0)
    except ValueError:
        return f'has the value {raw!r}, which is not a {kind}'
    return value('string', raw)


def module_json(m):
    kind = MODULE_KIND[m['kind']]
    o = {'name': m['name'], 'kind': kind}
    if kind in ('processor', 'queue'):
        o['process_model'] = m['process model'] or DEFAULT_PROCESS_MODEL
    attrs = []
    if kind in TRANSCEIVER:
        chans = m.get('channels') or []
        attrs.append({'name': 'transceiver', 'value': value('string', m['medium'])})
        attrs.append({'name': 'channel count', 'value': value('int', max(1, len(chans)))})
        # `data rate` is omitted where the node model leaves it to the link it is attached to,
        # which is what the reference's "unset" sentinel means.
        rates = [c['data rate'] for c in chans]
        if chans and all(r is not None for r in rates):
            attrs.append({'name': 'data rate',
                          'value': value('list', [value('double', float(r)) for r in rates])})
        # `packet formats` is one list for the whole module: the reference's channels of one
        # transceiver agree, and the importer refuses the model if they ever do not.
        fmts = [tuple(c['packet formats']) for c in chans]
        if fmts and len(set(fmts)) == 1 and fmts[0]:
            attrs.append({'name': 'packet formats',
                          'value': value('list', [value('string', f) for f in fmts[0]])})
    if attrs:
        # The canonical writer sorts an attribute assignment list by name; emitting it sorted is
        # what makes the document a fixed point of write-then-load.
        o['attrs'] = sorted(attrs, key=lambda x: x['name'])
    if m.get('position'):
        o['x'], o['y'] = float(m['position'][0]), float(m['position'][1])
        o['has_position'] = True
    return o


def connections_json(r, problems, name, omitted):
    out = []
    kind = {m['name']: MODULE_KIND[m['kind']] for m in r['modules']}
    for i, s in enumerate(r['streams']):
        if s['src'] not in kind or s['dst'] not in kind:
            problems.append(f'{name}: stream {i} has an endpoint that is not a module')
            continue
        # A radio transmitter reaches its antenna through a stream, and an antenna reaches the
        # receiver the same way. Our ModuleKind has no kind that is both a stream source and a
        # stream destination, so an antenna is `other` and the two streams that touch it are
        # counted here instead of written (sim/docs/node-models.md section 2).
        if kind[s['src']] not in STREAM_SOURCE or kind[s['dst']] not in STREAM_SINK:
            omitted.append((s['src'], s['dst']))
            continue
        c = {'name': s['name'] or f'strm_{i}', 'kind': 'stream',
             'src_module': s['src'], 'src_index': int(s['src stream'] or 0),
             'dst_module': s['dst'], 'dst_index': int(s['dest stream'] or 0)}
        attrs = []
        for a in s.get('attrs', []):
            v = stream_attr(a)
            if isinstance(v, str):
                problems.append(f'{name}: stream {c["name"]}: extended attribute {a.get("name")!r} {v}')
                continue
            attrs.append({'name': a['name'], 'value': v})
        if attrs:
            c['attrs'] = sorted(attrs, key=lambda x: x['name'])
        out.append(c)
    # Statistic wires carry their destination instat index in the reference and no index at all
    # in ours: netmodel numbers them per destination in node-model order (`kAutoWireIndex`).  So
    # they are emitted in that order, and `dst_stat` records the index they must come out as.
    wires = []
    for i, w in enumerate(r['stat_wires']):
        if w['src'] not in kind or w['dst'] not in kind:
            problems.append(f'{name}: statistic wire {i} has an endpoint that is not a module')
            continue
        if not w['stat']:
            problems.append(f'{name}: statistic wire {i} names no source statistic')
            continue
        trig = wire_triggers(w)
        if isinstance(trig, str):
            problems.append(f'{name}: statistic wire {i}: {trig}')
            continue
        w = dict(w, triggers=trig)
        wires.append((w['dst'], int(w['dest stat'] or 0), i, w))
    for dst, idxs in sorted(group(wires).items()):
        if sorted(i for i, _, _ in idxs) != list(range(len(idxs))):
            problems.append(f'{name}: instat indices into {dst} are not 0..n-1: '
                            f'{sorted(i for i, _, _ in idxs)}')
    for dst, index, i, w in sorted(wires, key=lambda t: (t[0], t[1], t[2])):
        out.append({'name': w['name'] or f'stat_{i}', 'kind': 'statwire',
                    'src_module': w['src'], 'dst_module': dst,
                    'src_stat': w['stat'], 'dst_stat': str(index), 'triggers': w['triggers']})
    return out


def group(wires):
    g = {}
    for dst, index, i, w in wires:
        g.setdefault(dst, []).append((index, i, w))
    return g


def node_model_json(r, problems, omitted):
    name = r['name']
    nm = {'name': name, 'modules': [module_json(m) for m in r['modules']],
          'connections': connections_json(r, problems, name, omitted)}
    if r.get('tooltip'):
        nm['description'] = r['tooltip']
    if r.get('selfdesc'):
        nm['selfdesc'] = [{'name': c['characteristic'], 'comparator': COMPARATOR[c['comparator']],
                           'value': c['value']} for c in r['selfdesc']]
    return nm


def census(r, nm, omitted):
    mods = [m for m in r['modules'] if m['kind'] in ('processor', 'queue')]
    tx = [m for m in r['modules'] if 'transmitter' in m['kind']]
    rx = [m for m in r['modules'] if 'receiver' in m['kind']]
    other = [m for m in r['modules'] if MODULE_KIND[m['kind']] == 'other']
    return {
        'name': r['name'], 'family': r['family'],
        'modules': len(mods), 'other_modules': len(other),
        'omitted_streams': len(omitted),
        'transmitters': len(tx), 'receivers': len(rx),
        'tx_channels': sum(len(m.get('channels') or []) for m in tx),
        'rx_channels': sum(len(m.get('channels') or []) for m in rx),
        'streams': sum(1 for c in nm['connections'] if c['kind'] == 'stream'),
        'stat_wires': sum(1 for c in nm['connections'] if c['kind'] == 'statwire'),
        'promoted_attrs': r['extra']['promoted attrs'],
        'promoted_stats': r['extra']['stat interfaces'],
        'process_models': sorted({m['process_model'] for m in nm['modules']
                                  if m.get('process_model')}),
    }


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--in', dest='src', required=True)
    ap.add_argument('--out', dest='dst', required=True)
    ap.add_argument('--only', default=None, help='comma-separated families')
    a = ap.parse_args()
    only = set(a.only.split(',')) if a.only else None

    problems, by_family, index, skipped = [], {}, [], []
    for f in sorted(glob.glob(os.path.join(os.path.expanduser(a.src), '*.json'))):
        with open(f) as fh:
            r = json.load(fh)
        if only and r['family'] not in only:
            continue
        # A node model whose own structure our schema refuses is left out rather than repaired:
        # `fddi2_gtwy_adv` ships two processors named `rsvp`, and a module name is a key here.
        dup = sorted({m['name'] for m in r['modules']
                      if sum(1 for x in r['modules'] if x['name'] == m['name']) > 1})
        if dup:
            skipped.append((r['name'], r['family'], 'duplicate module name ' + ','.join(dup)))
            continue
        # A node model that holds a module of a kind this product refuses is left out too, and
        # the reason names the kind. It is checked before MODULE_KIND is consulted, so the
        # refusal is this sentence and not a KeyError.
        refused = sorted({m['kind'] for m in r['modules'] if m['kind'] in REFUSED_KIND})
        if refused:
            skipped.append((r['name'], r['family'],
                            '; '.join(REFUSED_KIND[k] for k in refused)))
            continue
        omitted = []
        nm = node_model_json(r, problems, omitted)
        by_family.setdefault(r['family'], []).append(nm)
        index.append(census(r, nm, omitted))

    os.makedirs(a.dst, exist_ok=True)
    for family, nms in sorted(by_family.items()):
        nms.sort(key=lambda x: x['name'])
        procs = sorted({m['process_model'] for nm in nms for m in nm['modules']
                        if m.get('process_model')})
        doc = {
            # Minor 5: the first that carries a statistic wire's triggers; 3 is the self
            # description and 4 the streams' attributes (model.hpp), which a device's own streams
            # carry from 2026-12-26 (finding K174).
            'format_major': 1, 'format_minor': 5,
            'name': f'opnet_{family}_devices',
            'description': f'Device structures of the OPNET Modeler 14.5 {family} node models, '
                           f'extracted with Ema_Model_Code_Gen (sim/docs/node-models.md 1).',
            'node_models': nms,
            'process_models': [{'name': p} for p in procs],
        }
        with open(os.path.join(a.dst, family + '.json'), 'w') as o:
            json.dump(doc, o, indent=1)
            o.write('\n')

    index.sort(key=lambda x: (x['family'], x['name']))
    cols = ['name', 'family', 'modules', 'other_modules', 'omitted_streams',
            'transmitters', 'receivers',
            'tx_channels', 'rx_channels', 'streams', 'stat_wires', 'promoted_attrs',
            'promoted_stats', 'process_models']
    with open(os.path.join(a.dst, 'index.tsv'), 'w') as o:
        o.write('#' + '\t'.join(cols) + '\n')
        for d in index:
            d = dict(d, process_models=','.join(d['process_models']))
            o.write('\t'.join(str(d[c]) for c in cols) + '\n')

    with open(os.path.join(a.dst, 'skipped.tsv'), 'w') as o:
        o.write('#name\tfamily\treason\n')
        for row in sorted(skipped):
            o.write('\t'.join(row) + '\n')

    fams = Counter(d['family'] for d in index)
    print(f'{len(index)} devices in {len(by_family)} families -> {a.dst}'
          f'  ({len(skipped)} skipped)')
    for fam, n in sorted(fams.items()):
        print(f'  {fam:20s} {n}')
    for p in problems:
        print('PROBLEM ' + p, file=sys.stderr)
    return 1 if problems else 0


if __name__ == '__main__':
    sys.exit(main())
