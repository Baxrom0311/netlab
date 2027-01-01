#!/usr/bin/env python3
"""bulk_import.py's reading of the in-node stage: the device order it hands the harness, the
classification of the harness's `node` report, and the label "passes in its node only".

PROVENANCE: ours. The stage itself is C++ (sim/tools/opnet/bulk/harness_node.hpp) and its test is
sim/modules/model/tests/test_bulk_node_stage.cpp, which pins the report's lines; this pins what the
tool makes of those lines, with reports of the same shape. Needs no build.

    python3 -I sim/tools/opnet/test_bulk_import_node.py
"""
import json
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import bulk_import as b  # noqa: E402

FAILURES = []


def check(cond, what):
    if not cond:
        FAILURES.append(what)
        print('FAIL: ' + what)


def report(*lines):
    return '\n'.join('BULK ' + l for l in lines) + '\n'


PASS = report('model m', 'node-devices-offered 2', 'node-skipped d_radio: transceiver refused', 'node-device d_small 3',
              'node-standin mgr frad_mgr', 'product-models 188', 'node-modules 1', 'phase run', 'run-ok 1',
              'sim-ended 0', 'root-process 1', 'state wait', 'state-forced 0', 'invocations 2', 'logs 0', 'done 1')


def classification():
    f = b.classify_node(PASS, 0, False)
    check(f.get('node-stage') == 'pass', 'a clean report passes: %r' % dict(f))
    check(f.get('node-device') == 'd_small' and f.get('node-device-modules') == '3', 'the device: %r' % dict(f))
    check(f.get('node-standins') == 'frad_mgr', 'the stand-ins: %r' % f.get('node-standins'))
    check(f.get('node-skipped', '').startswith('1; first: d_radio'), 'the skipped: %r' % f.get('node-skipped'))

    own = PASS.replace('BULK sim-ended 0', 'BULK sim-ended 1\nBULK node-end 0 own proc m m: no IP module in my node')
    f = b.classify_node(own, 0, False)
    check(f.get('node-stage') == 'run' and f.get('node-by') == 'own proc (m)', 'an own end: %r' % dict(f))
    check(f.get('node-cause') == 'ended the simulation: m: no IP module in my node', 'its cause: %r' % f.get('node-cause'))

    # The earliest stop is the one charged, an error before an end at the same instant.
    two = PASS.replace('BULK run-ok 1', 'BULK run-ok 1\nBULK node-error 5000 neighbour-refusal mgr frad_mgr refused by '
                       'name: no model\nBULK node-error 9000 own proc m m late')
    two = two.replace('BULK sim-ended 0', 'BULK sim-ended 1\nBULK node-end 5000 neighbour ip ip_dispatch: gone')
    f = b.classify_node(two, 0, False)
    check(f.get('node-by') == 'neighbour-refusal mgr (frad_mgr)', 'the earliest stop, an error first: %r' % dict(f))

    forced = PASS.replace('BULK state-forced 0', 'BULK state-forced 1')
    check(b.classify_node(forced, 0, False).get('node-cause') == 'left in a forced state', 'a forced state fails')
    second = PASS.replace('BULK logs 0', 'BULK m1-root-process 1\nBULK m1-state init\nBULK m1-state-forced 0\n'
                          'BULK m1-invocations 0\nBULK logs 0')
    check(b.classify_node(second, 0, False).get('node-cause') == 'never invoked in 10 ms in its node',
          'every module of the model is asked, not only the first')

    nodev = report('model m', 'node-devices-offered 1', 'node-skipped d1: module x is of a kind',
                   'node-no-device every device that names it is refused', 'done 1')
    f = b.classify_node(nodev, 0, False)
    check(f.get('node-stage') == 'no-device' and 'first: d1' in f.get('node-cause', ''), 'no device: %r' % dict(f))

    crash = report('model m', 'node-device d 2', 'phase run') + 'ERROR: AddressSanitizer: heap-use-after-free\n'
    f = b.classify_node(crash, 1, False)
    check(f.get('node-stage') == 'run' and f.get('node-by') == 'unattributed' and
          f.get('node-cause', '').startswith('ASan heap-use-after-free'), 'a crash: %r' % dict(f))


def labels():
    r = {'stage': 'run', 'native': False, 'causes': [('the model ended the simulation: x', '')],
         'facts': {'node-stage': 'pass', 'node-device': 'd'}}
    check(b.node_passes_only(r), 'red alone and green in its node is "passes in its node only"')
    check('passes in its node only' in b.node_cell(r), 'the cell says so: %r' % b.node_cell(r))
    r2 = dict(r, stage='pass')
    check(not b.node_passes_only(r2), 'an alone pass is never labelled as an in-node one')
    r3 = dict(r, native=True)
    check(not b.node_passes_only(r3), 'a native name is never labelled')


def device_order(tmp):
    def nm(name, models):
        return {'name': name, 'modules': [{'name': 'm%d' % i, 'kind': 'processor', 'process_model': p}
                                          for i, p in enumerate(models)], 'connections': []}
    fam = {'format_major': 1, 'format_minor': 5, 'name': 'f', 'description': '',
           'node_models': [nm('zz_two', ['a', 'b']), nm('aa_three', ['a', 'b', 'c']), nm('bb_two', ['a', 'c'])]}
    json.dump(fam, open(os.path.join(tmp, 'f.json'), 'w'))
    by = b.node_devices(tmp)
    check([d['name'] for d in by['a']] == ['bb_two', 'zz_two', 'aa_three'],
          'fewest modules first, then name: %r' % [d['name'] for d in by['a']])
    path = os.path.join(tmp, 'doc.json')
    b.write_node_document(path, 'a', by['a'])
    doc = json.load(open(path))
    check([d['name'] for d in doc['node_models']] == ['bb_two', 'zz_two', 'aa_three'] and doc['format_minor'] == 5,
          'the document keeps the order and the format')


def main():
    tmp = tempfile.mkdtemp(prefix='bulk_node_test_')
    try:
        classification()
        labels()
        device_order(tmp)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    if FAILURES:
        print('%d check(s) failed' % len(FAILURES))
        return 1
    print('test_bulk_import_node: all checks passed')
    return 0


if __name__ == '__main__':
    sys.exit(main())
