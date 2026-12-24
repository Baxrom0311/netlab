#!/usr/bin/env python3
"""nodelib_import.py refuses a node model that holds an External System module, by name; and it
decodes each statistic wire's trigger bit set the way the reference's run reads it (finding K115).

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
    mods = [{'name': 'mac', 'kind': 'processor', 'process model': 'sink', 'position': [1, 1]},
            {'name': 'defer', 'kind': 'processor', 'process model': 'sink', 'position': [2, 2]}]
    with tempfile.TemporaryDirectory() as d:
        src, dst = os.path.join(d, 'in'), os.path.join(d, 'out')
        os.mkdir(src)
        good = nd('probe_station', mods)
        good['stat_wires'] = [wire]
        with open(os.path.join(src, 'probe_station.json'), 'w') as f:
            json.dump(good, f)
        r = subprocess.run([sys.executable, '-I', os.path.join(HERE, 'nodelib_import.py'),
                            '--in', src, '--out', dst], capture_output=True, text=True)
        if r.returncode != 0:
            fail.append(f'importer exited {r.returncode}: {r.stderr}')
        else:
            with open(os.path.join(dst, 'probe.json')) as f:
                doc = json.load(f)
            con = doc['node_models'][0]['connections'][0]
            if con.get('triggers') != {'rising': False, 'falling': True, 'repeated': False,
                                       'zero_crossing': False, 'low': None, 'high': None}:
                fail.append(f'the imported wire carries {con.get("triggers")}')
            if doc['format_minor'] != 4:
                fail.append(f'the document declares minor {doc["format_minor"]}, not 4')
        bad = nd('probe_station', mods)
        bad['stat_wires'] = [dict(wire, trigger=0x41)]
        with open(os.path.join(src, 'probe_station.json'), 'w') as f:
            json.dump(bad, f)
        r = subprocess.run([sys.executable, '-I', os.path.join(HERE, 'nodelib_import.py'),
                            '--in', src, '--out', dst], capture_output=True, text=True)
        if r.returncode == 0 or 'no OPC_TRIG_* constant names' not in r.stderr:
            fail.append(f'a bit set with an unnamed bit was not refused: {r.returncode} {r.stderr!r}')
    for f in fail:
        print('FAIL ' + f, file=sys.stderr)
    if not fail:
        print('nodelib_import: trigger bit sets decode as the K88 probe ran them, and an unnamed bit is refused')
    return 1 if fail else 0


def main():
    return check_esys() | check_triggers()


def check_esys():
    plain = {'name': 'p', 'kind': 'processor', 'process model': 'sink', 'position': [1, 1]}
    esys = {'name': 'cosim', 'kind': 'esys', 'position': [2, 2]}
    with tempfile.TemporaryDirectory() as d:
        src, dst = os.path.join(d, 'in'), os.path.join(d, 'out')
        os.mkdir(src)
        for doc in (nd('plain_node', [plain]), nd('esys_node', [plain, esys])):
            with open(os.path.join(src, doc['name'] + '.json'), 'w') as f:
                json.dump(doc, f)
        r = subprocess.run([sys.executable, '-I', os.path.join(HERE, 'nodelib_import.py'),
                            '--in', src, '--out', dst], capture_output=True, text=True)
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
