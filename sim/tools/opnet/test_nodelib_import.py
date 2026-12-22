#!/usr/bin/env python3
"""nodelib_import.py refuses a node model that holds an External System module, by name.

PROVENANCE: ours. Issue #249 settled that the External System Interface is refused. The importer
is the door by which a reference node model's structure enters this product's device library, so
it is one of the places the refusal has to stand: a model with an `esys` module is left out, and
skipped.tsv says why in words that name the kind. None of the 402 extracted reference node models
holds one, so nothing but this test reaches the branch.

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


def main():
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
