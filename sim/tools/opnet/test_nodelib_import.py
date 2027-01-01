#!/usr/bin/env python3
"""nodelib_import.py refuses a node model that holds an External System module, by name; and it
decodes each statistic wire's trigger bit set the way the reference's run reads it (finding K115);
and it lists a node model's modules (K192) and streams (K191) in object order.

PROVENANCE: ours. Issue #249 settled that the External System Interface is refused. The importer
is the door by which a reference node model's structure enters this product's device library, so
it is one of the places the refusal has to stand: a model with an `esys` module is left out, and
skipped.tsv says why in words that name the kind. None of the 402 extracted reference node models
holds one, so nothing but this test reaches the branch.

The trigger half: the reference stores a wire's six triggers as one bit set (OPC_TRIG_*,
opnet_constants.h:141-147) with its two thresholds beside it. The one wire a reference run has
printed is ethcoax_station_adv's stat_0, `Frame Waiting`: its node model stores the bit set 2 and
both thresholds 0 (the extractor's view of ethcoax_station_adv.nd.m), and the K88 probe's run
printed "rising=0 falling=1" for it on all three nodes (sim/tools/opnet/probes/k88-k89-bus/
run.txt). The decoder has to agree with that run, with a second one that printed every trigger attribute of
wlan_station_adv's two wires (probes/statwire-triggers-wlan/begsim-node-a.txt: a low threshold of
0.0 is live), and with the bit values for the rest.

    python3 -I sim/tools/opnet/test_nodelib_import.py
"""
import json
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))


def nd(name, modules):
    return {'name': name, 'family': 'probe', 'modules': modules, 'streams': [], 'stat_wires': [],
            'promoted': [], 'stats': [], 'tooltip': '',
            'extra': {'promoted attrs': 0, 'stat interfaces': 0}}


def check_triggers():
    """The decoder, against the K88 probe's run and the reference's bit values; and end to end."""
    sys.path.insert(0, HERE)
    import nodelib_import as ni
    fail = []

    def want(w, **kw):
        base = {'rising': False, 'falling': False, 'repeated': False, 'zero_crossing': False,
                'low': None, 'high': None}
        base.update(kw)
        got = ni.wire_triggers(w)
        if got != base:
            fail.append(f'{w} decoded as {got}, wanted {base}')

    def refused(w, needle):
        got = ni.wire_triggers(w)
        if not isinstance(got, str) or needle not in got:
            fail.append(f'{w} gave {got!r}, wanted a refusal naming {needle!r}')

    # ethcoax_station_adv stat_0 as the extractor writes it; the probe printed rising=0 falling=1.
    want({'trigger': 2, 'low thresh': 0, 'high thresh': 0}, falling=True)
    want({'trigger': 3, 'low thresh': 0, 'high thresh': 0}, rising=True, falling=True)
    want({'trigger': 0, 'low thresh': 0, 'high thresh': 0})
    want({'trigger': 1, 'low thresh': 0, 'high thresh': 0}, rising=True)
    want({'trigger': 4, 'low thresh': 0, 'high thresh': 0}, repeated=True)
    want({'trigger': 8, 'low thresh': 0, 'high thresh': 0}, zero_crossing=True)
    # bus receiver collision status (55 wires): a high threshold of 1 and nothing else.
    want({'trigger': 16, 'low thresh': 0, 'high thresh': 1}, high=1.0)
    want({'trigger': 32, 'low thresh': 0.25, 'high thresh': 1}, low=0.25)
    # wlan_station_adv, as a second reference run printed both its wires at begsim
    # (probes/statwire-triggers-wlan/begsim-node-a.txt): txstat (bit set 2 in the node model)
    # rising 0, falling 1, both thresholds OPC_BOOLDBL_DISABLED; rxstat (bit set 48, both stored
    # thresholds beside it) rising 0, falling 0, a LIVE low threshold at 0.0 -- a trigger at zero,
    # not one that is off -- and a high one. The stored value beside a clear bit is not a threshold.
    want({'trigger': 2, 'low thresh': 0, 'high thresh': 0}, falling=True)
    want({'trigger': 48, 'low thresh': 0, 'high thresh': 3.16e-13}, low=0.0, high=3.16e-13)
    if ni.wire_triggers({'trigger': 48, 'low thresh': 0, 'high thresh': 3.16e-13})['low'] is None:
        fail.append('a low threshold of 0.0 with its bit set decoded as disabled')
    want({'trigger': 63, 'low thresh': -1, 'high thresh': 2}, rising=True, falling=True, repeated=True,
         zero_crossing=True, low=-1.0, high=2.0)
    refused({'trigger': 64, 'low thresh': 0, 'high thresh': 0}, 'no OPC_TRIG_* constant names')
    refused({'trigger': None, 'low thresh': 0, 'high thresh': 0}, 'not an integer')
    refused({'trigger': 16, 'low thresh': 0, 'high thresh': None}, 'high thresh is enabled')

    wire = {'name': 'stat_0', 'src': 'mac', 'dst': 'defer', 'stat': 'Ethcoax.Frame Waiting',
            'dest stat': '0', 'intrpt method': '1', 'trigger': 2, 'low thresh': 0, 'high thresh': 0}
    # The extract lists modules by name; the document lists them by object index (finding K192).
    mods = [{'name': 'defer', 'kind': 'processor', 'process model': 'sink', 'position': [2, 2], 'object': 5},
            {'name': 'mac', 'kind': 'processor', 'process model': 'sink', 'position': [1, 1], 'object': 3}]
    with tempfile.TemporaryDirectory() as d:
        src, dst = os.path.join(d, 'in'), os.path.join(d, 'out')
        os.mkdir(src)
        good = nd('probe_station', mods)
        good['stat_wires'] = [wire]
        # The extract lists streams by source; the document lists them by object index (finding
        # K191), as ethernet_station_adv's mac takes its input streams 3, 0, 2, 5, 4 in the reference.
        strm = lambda n, ss, ds, o: {'name': n, 'src': 'mac', 'dst': 'defer', 'src stream': ss,
                                     'dest stream': ds, 'intrpt method': '1', 'attrs': [], 'object': o}
        good['streams'] = [strm('strm_a', '0', '0', 9), strm('strm_b', '1', '3', 7), strm('strm_c', '2', '2', 8)]
        with open(os.path.join(src, 'probe_station.json'), 'w') as f:
            json.dump(good, f)
        r = subprocess.run([sys.executable, '-I', os.path.join(HERE, 'nodelib_import.py'),
                            '--in', src, '--out', dst, '--std', src], capture_output=True, text=True)
        if r.returncode != 0:
            fail.append(f'importer exited {r.returncode}: {r.stderr}')
        else:
            with open(os.path.join(dst, 'probe.json')) as f:
                doc = json.load(f)
            cons = doc['node_models'][0]['connections']
            sorder = [c['name'] for c in cons if c['kind'] == 'stream']
            if sorder != ['strm_b', 'strm_c', 'strm_a']:
                fail.append(f'the document lists its streams as {sorder}, not in object order [strm_b, strm_c, strm_a]')
            con = [c for c in cons if c['kind'] != 'stream'][0]
            if con.get('triggers') != {'rising': False, 'falling': True, 'repeated': False,
                                       'zero_crossing': False, 'low': None, 'high': None}:
                fail.append(f'the imported wire carries {con.get("triggers")}')
            order = [m['name'] for m in doc['node_models'][0]['modules']]
            if order != ['mac', 'defer']:
                fail.append(f'the document lists its modules as {order}, not in object order [mac, defer]')
            if doc['format_minor'] != 5:
                fail.append(f'the document declares minor {doc["format_minor"]}, not 5')
        bad = nd('probe_station', mods)
        bad['stat_wires'] = [dict(wire, trigger=0x41)]
        with open(os.path.join(src, 'probe_station.json'), 'w') as f:
            json.dump(bad, f)
        r = subprocess.run([sys.executable, '-I', os.path.join(HERE, 'nodelib_import.py'),
                            '--in', src, '--out', dst, '--std', src], capture_output=True, text=True)
        if r.returncode == 0 or 'no OPC_TRIG_* constant names' not in r.stderr:
            fail.append(f'a bit set with an unnamed bit was not refused: {r.returncode} {r.stderr!r}')
        stale = nd('probe_station', [{k: v for k, v in m.items() if k != 'object'} for m in mods])
        with open(os.path.join(src, 'probe_station.json'), 'w') as f:
            json.dump(stale, f)
        r = subprocess.run([sys.executable, '-I', os.path.join(HERE, 'nodelib_import.py'),
                            '--in', src, '--out', dst, '--std', src], capture_output=True, text=True)
        if r.returncode == 0 or 'carry no object index' not in r.stderr or 'KeyError' in r.stderr:
            fail.append(f'an extract with no object index was not refused by name: {r.returncode} {r.stderr!r}')
        stale = nd('probe_station', mods)
        stale['streams'] = [{k: v for k, v in x.items() if k != 'object'} for x in good['streams']]
        with open(os.path.join(src, 'probe_station.json'), 'w') as f:
            json.dump(stale, f)
        r = subprocess.run([sys.executable, '-I', os.path.join(HERE, 'nodelib_import.py'),
                            '--in', src, '--out', dst, '--std', src], capture_output=True, text=True)
        if r.returncode == 0 or 'stream(s) strm_a,strm_b,strm_c carry no object index' not in r.stderr \
                or 'KeyError' in r.stderr:
            fail.append(f'an extract whose streams carry no object index was not refused by name: {r.returncode} {r.stderr!r}')
    for f in fail:
        print('FAIL ' + f, file=sys.stderr)
    if not fail:
        print('nodelib_import: trigger bit sets decode as the K88 probe ran them, and an unnamed bit is refused; '
              'modules and streams are listed in object order, and an extract without it is refused')
    return 1 if fail else 0


def main():
    return check_esys() | check_triggers() | check_module_attrs()


def scalar(name, t, default, symbols=()):
    return {'name': name, 'type': t, 'default': default, 'default_symbol': None,
            'symbols': [list(x) for x in symbols]}


def rows_value(rows):
    """A compound value as prm_attrs decodes one: a count and a list of rows of entries."""
    return {'entries': [{'name': 'count', 'value': len(rows), 'symbol': None},
                        {'name': 'list', 'value': [[{'name': n, 'value': v, 'symbol': None}
                                                    for n, v in r] for r in rows]}]}


def check_module_attrs():
    """nodelib_attrs types a node model's module assignments against hand-written declarations in
    prm_attrs' form, and module_attrs() records what became of each: carried, restates, refused or
    out of scope. No reference file is read; each answer follows from the declarations here."""
    sys.path.insert(0, HERE)
    import nodelib_attrs as NA
    import nodelib_import as ni

    row = [scalar('Mode', 'integer', 0, [('Off', 0), ('On', 1)]), scalar('Size', 'double', 1.5)]
    params = {'name': 'Params', 'type': 'compound', 'default': {'symbol': 'Host'},
              'default_symbol': None,
              'symbols': [['Host', rows_value([[]])], ['Switch', rows_value([[('Mode', 1)]])]],
              'children': [scalar('count', 'integer', 1), {'name': 'list', 'type': 'list', 'row': row}]}
    mac = {a['name']: a for a in [
        scalar('Rate', 'double', 10.0, [('Fast', 100.0)]), scalar('Label', 'string', 'x'),
        scalar('On', 'toggle', 0), scalar('Count', 'integer', 3), params,
        {'name': 'Policies', 'type': 'compound', 'default': rows_value([]), 'default_symbol': None,
         'symbols': [], 'children': [scalar('count', 'integer', 0),
                                     {'name': 'list', 'type': 'list', 'row': [scalar('Export', 'string', None)]}]},
        {'name': 'Capture', 'type': 'compound', 'public': 'packet_analyzer'},
        # A row that nests `Hello` one compound down, where an older layout set it in the row itself.
        {'name': 'Nest', 'type': 'compound', 'default': rows_value([[]]), 'default_symbol': None, 'symbols': [],
         'children': [scalar('count', 'integer', 1), {'name': 'list', 'type': 'list', 'row': [
             {'name': 'Timers', 'type': 'compound', 'default': rows_value([[]]), 'default_symbol': None,
              'symbols': [], 'children': [scalar('count', 'integer', 1),
                                          {'name': 'list', 'type': 'list', 'row': [scalar('Hello', 'integer', 10)]}]}]}]}]}
    kid = {'Robustness': scalar('Robustness', 'integer', 2)}
    with tempfile.TemporaryDirectory() as d:
        decls = NA.Decls(d)
    decls.path = {'mac': '-', 'kid': '-'}
    decls.cache = {'mac': mac, 'kid': kid}

    def sym(v):
        return {'kind': 'symbol', 'value': v}

    def sca(v, quoted=False):
        return {'kind': 'scalar', 'value': v, 'quoted': quoted}

    def comp(rows, count=None):
        return {'kind': 'compound', 'count': len(rows) if count is None else count,
                'rows': [[dict(f, name=n) for n, f in r] for r in rows]}

    switch_row = {'t': 'list', 'v': [{'t': 'compound', 'v': [
        {'name': 'Mode', 'value': {'t': 'int', 'v': 1}}, {'name': 'Size', 'value': {'t': 'double', 'v': 1.5}}]}]}
    cases = [  # (attribute, value, wanted: (json, restates, child) or a fragment of the refusal)
        ('Rate', sym('Fast'), ({'t': 'double', 'v': 100.0}, False, None)),
        ('Rate', sca('(double) 10'), None),
        ('Label', sca('y', True), ({'t': 'string', 'v': 'y'}, False, None)),
        ('On', sca('1'), ({'t': 'bool', 'v': True}, False, None)),
        ('Params', sym('Switch'), (switch_row, False, None)),
        ('Params', sym('Host'), None),  # restates; its json is not looked at
        ('Params', comp([[('Size', sca('1.5'))]]), None),
        ('Params', comp([[('Mode', sym('On'))]]), (switch_row, False, None)),
        ('kid.Robustness', sca('3'), ({'t': 'int', 'v': 3}, False, 'kid')),
        ('Params', comp([[]], count=2), 'states 2 rows and lists 1'),
        ('Params', comp([[('Timers', comp([[]]))]]), 'Params/[0]/Timers: the row declares no such attribute'),
        ('Params', comp([[('Mode', dict(sca('1'), promoted=True))]]), 'promoted from inside a row'),
        ('Params', sca('EMAC_NULL_OBJ_ID'), 'given EMAC_NULL_OBJ_ID'),
        ('Rate', sym('Slow'), "names symbol 'Slow', which its map does not hold"),
        ('Label', sca('y'), "is a string and is given 'y'"),
        ('Count', sca('1.5'), "is an integer and is given '1.5'"),
        ('Capture', sym('Not Used'), "is of public type 'packet_analyzer'"),
        ('Missing', sca('1'), "mac.pr.m declares no attribute 'Missing'"),
        ('Policies', comp([[]]), 'Policies/[0]/Export has no value'),
        ('Policies', comp([]), None),  # zero rows: the default, though its row has a field with no value
        ('kid.Missing', sca('1'), "child process model kid declares no attribute 'Missing'"),
    ]
    fail = []
    for attr, val, want in cases:
        try:
            got = NA.type_assignment(decls, 'mac', attr, val)
        except NA.Refused as e:
            if not isinstance(want, str) or want not in str(e):
                fail.append(f'{attr} = {val}: refused ({e}), wanted {want!r}')
            continue
        if want is None:
            if not got[1]:
                fail.append(f'{attr} = {val}: {got}, wanted a restatement of the default')
        elif isinstance(want, str) or got != want:
            fail.append(f'{attr} = {val}: {got}, wanted {want!r}')

    # Given a list, a row field the row does not declare is dropped and named there, and the rest of
    # the row is typed: a stale field beside a real one, and a stale field alone (the default row).
    stale = [  # (value, wanted (json, restates, child) or None for a restatement, wanted dropped)
        (comp([[('Timers', comp([[]])), ('Mode', sym('On'))]]), (switch_row, False, None),
         ['Params/[0]/Timers: the row declares no such attribute']),
        (comp([[('Timers', sca('1'))]]), None, ['Params/[0]/Timers: the row declares no such attribute']),
        (comp([[('Mode', sym('On'))], [('Old', sca('2')), ('Gone', sca('3'))]]),
         ({'t': 'list', 'v': [switch_row['v'][0], {'t': 'compound', 'v': [
             {'name': 'Mode', 'value': {'t': 'int', 'v': 0}}, {'name': 'Size', 'value': {'t': 'double', 'v': 1.5}}]}]},
          False, None),
         ['Params/[1]/Old: the row declares no such attribute', 'Params/[1]/Gone: the row declares no such attribute']),
    ]
    nest = 'Nest/[0]/Hello: the row declares no such attribute; the row declares one at Timers/[0]/Hello'
    stale = [(('Params',) + x) for x in stale] + [
        ('Nest', comp([[('Hello', sca('10'))]]), None, [nest + ', whose default this value equals']),
        ('Nest', comp([[('Hello', sca('20'))]]), None, [nest + ', and this value differs from its default there']),
        ('Nest', comp([[('Hello', sca('x', True))]]), None,
         [nest + ", where this value does not type (value 'x' is not a number)"]),
    ]
    for attr, val, want, want_dropped in stale:
        dropped = []
        try:
            got = NA.type_assignment(decls, 'mac', attr, val, dropped)
        except NA.Refused as e:
            fail.append(f'{attr} = {val} with a dropped list: refused ({e})')
            continue
        if (got[1] if want is None else got == want) is not True or dropped != want_dropped:
            fail.append(f'{attr} = {val} with a dropped list: {got}, dropped {dropped}; wanted {want}, {want_dropped}')

    # module_attrs(): the interface's assignment reaches the module through the promotion's merged
    # name, a module object's own value is typed in place, and the rest is recorded as out of scope.
    r = {'name': 'probe_node',
         'modules': [{'name': 'm', 'kind': 'processor', 'process model': 'mac',
                      'assignments': [dict(sca('(double) 1e3'), name='Rate')],
                      'promoted values': [dict(sym('Fast'), name='Count')]},
                     {'name': 'n', 'kind': 'queue', 'process model': 'mac',
                      'assignments': [dict(comp([[('Timers', sca('1')), ('Mode', sym('On'))]]), name='Params')]},
                     {'name': 'tx', 'kind': 'pt transmitter', 'process model': None}],
         'promoted': [{'name': 'Port Params', 'merged names': ['m.Params']},
                      {'name': 'Again', 'merged names': ['m.Rate']},
                      {'name': 'Tx Rate', 'merged names': ['tx.data rate']}],
         'node assignments': [{'name': 'Port Params', 'value': sym('Switch')},
                              {'name': 'Again', 'value': sca('5')},
                              {'name': 'Tx Rate', 'value': sca('1e6')},
                              {'name': 'altitude', 'value': sca('0')},
                              {'name': 'Port Params2', 'value': None}]}
    records, problems = [], []
    out = ni.module_attrs(r, decls, records, problems)
    if out != {'m': [{'name': 'Rate', 'value': {'t': 'double', 'v': 1000.0}},
                     {'name': 'Params', 'value': switch_row}],
               'n': [{'name': 'Params', 'value': switch_row}]}:
        fail.append(f'module_attrs carried {out}')
    status = sorted((x[1], x[2], x[5]) for x in records)
    want = sorted([('m', 'Rate', 'carried'), ('m', 'Params', 'carried'), ('m', 'Rate', 'refused'),
                   ('n', 'Params', 'carried'),
                   ('tx', 'data rate', 'out of scope'), ('', 'altitude', 'out of scope'),
                   ('', 'Port Params2', 'out of scope'), ('m', 'Count', 'out of scope')])
    if status != want:
        fail.append(f'module_attrs recorded {status}, wanted {want}')
    detail = [x[6] for x in records if x[1] == 'n']
    if detail != ['dropped Params/[0]/Timers: the row declares no such attribute']:
        fail.append(f'module_attrs recorded the dropped field as {detail}')
    if len(problems) != 1 or 'm.Rate is set by both module and interface:Again' not in problems[0]:
        fail.append(f'a value set twice is not a problem by name: {problems}')
    for f in fail:
        print('FAIL ' + f, file=sys.stderr)
    if not fail:
        print(f'nodelib_attrs: {len(cases) + len(stale)} typed assignments and module_attrs\' records as declared')
    return 1 if fail else 0


def check_esys():
    plain = {'name': 'p', 'kind': 'processor', 'process model': 'sink', 'position': [1, 1], 'object': 1}
    esys = {'name': 'cosim', 'kind': 'esys', 'position': [2, 2], 'object': 2}
    with tempfile.TemporaryDirectory() as d:
        src, dst = os.path.join(d, 'in'), os.path.join(d, 'out')
        os.mkdir(src)
        for doc in (nd('plain_node', [plain]), nd('esys_node', [plain, esys])):
            with open(os.path.join(src, doc['name'] + '.json'), 'w') as f:
                json.dump(doc, f)
        r = subprocess.run([sys.executable, '-I', os.path.join(HERE, 'nodelib_import.py'),
                            '--in', src, '--out', dst, '--std', src], capture_output=True, text=True)
        fail = []
        if r.returncode != 0:
            fail.append(f'importer exited {r.returncode}: {r.stderr}')
        else:
            with open(os.path.join(dst, 'skipped.tsv')) as f:
                skipped = [l.rstrip('\n').split('\t') for l in f if not l.startswith('#')]
            with open(os.path.join(dst, 'probe.json')) as f:
                names = [n['name'] for n in json.load(f)['node_models']]
            if names != ['plain_node']:
                fail.append(f'imported {names}, wanted only plain_node')
            if [s[0] for s in skipped] != ['esys_node']:
                fail.append(f'skipped {skipped}, wanted only esys_node')
            elif 'External System (esys) module' not in skipped[0][2] \
                    or 'refuses by name' not in skipped[0][2]:
                fail.append(f'the reason does not name the refusal: {skipped[0][2]!r}')
            if 'KeyError' in r.stderr:
                fail.append('the importer refused with a KeyError, not in the kind\'s name')
        for f in fail:
            print('FAIL ' + f, file=sys.stderr)
        if not fail:
            print('nodelib_import: an esys node model is skipped, by name; its neighbour is imported')
        return 1 if fail else 0


if __name__ == '__main__':
    sys.exit(main())
