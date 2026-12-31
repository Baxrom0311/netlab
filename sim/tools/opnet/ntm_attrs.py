#!/usr/bin/env python3
"""Read the attribute values a reference network model (.nt.m) gives its objects, without the VM.

PROVENANCE: ours. The record layout below was read from the bytes of the installation's
example_networks/WLAN-PCF_vs_DCF.nt.m and checked against the reference's own attribute dump of
that network (`nlgen net`, 2026-12-24, NLVCd5.attrs.txt, kept outside this repository): every one of
the 154 values this reads that the dump holds is the dump's (2026-12-30). It copies no code.

Layout, as measured. After the header comes a name table: 4-byte big-endian lengths, each followed
by an attribute name, starting at "name"; an attribute path is a list of 1-based indices into it.
Each attribute record is

    <type u32> 7fffffff 00 <path length u8> <path indices, one byte each>
    <row count u16> <row index u16 per row> <marker u32> <value>

and the byte before <type> repeats the path's last index. <value> by type: 0, 2, 3, 13, 14 a signed
32-bit integer and a label; 1 a big-endian double and a label; 4 and others a string. A label or
string is a signed 32-bit length (-1 for none) and its bytes. Types 13 and 14 are compounds given a
symbol ("None", "Default (QAP)") instead of rows; the integer is the symbol's index.

Usage: ntm_attrs.py FILE.nt.m            print every object's attributes
       ntm_attrs.py FILE.nt.m DUMP.txt   compare with an `nlgen net` dump of the same network
"""
import re, struct, sys

BOOKKEEPING = {'doc file', 'icon name', 'Extended Attrs', 'tooltip', 'creation source', 'creation timestamp',
               'creation data', 'Model Details', 'Object Documentation', 'threshold', 'label color', 'color'}


def decode(b):
    """(names, records): the name table and every attribute record, in file order."""
    i = b.find(b'\x00\x00\x00\x04name')
    if i < 0:
        raise ValueError('no name table')
    names, p = [None], i
    while True:
        n = struct.unpack('>I', b[p:p + 4])[0]
        s = b[p + 4:p + 4 + n]
        if n == 0 or n > 80 or not all(32 <= c < 127 for c in s):
            break
        names.append(s.decode())
        p += 4 + n
    recs = []
    for m in re.finditer(rb'\x7f\xff\xff\xff\x00([\x01-\x08])', b):
        length, q = m.group(1)[0], m.end()
        path = list(b[q:q + length])
        if not all(0 < c < len(names) for c in path) or b[m.start() - 5] != path[-1]:
            continue
        typ = struct.unpack('>I', b[m.start() - 4:m.start()])[0]
        q += length
        nr = struct.unpack('>H', b[q:q + 2])[0]
        q += 2
        if nr > 8:
            continue
        rows = [struct.unpack('>H', b[q + 2 * k:q + 2 * k + 2])[0] for k in range(nr)]
        q += 2 * nr + 4  # the marker

        def label(q):
            n = struct.unpack('>i', b[q:q + 4])[0]
            return None if n < 0 else b[q + 4:q + 4 + n].decode('latin1')
        if typ in (0, 2, 3, 13, 14):
            v, lab = struct.unpack('>i', b[q:q + 4])[0], label(q + 4)
        elif typ == 1:
            v, lab = struct.unpack('>d', b[q:q + 8])[0], label(q + 8)
        else:
            v, lab = None, label(q)
        recs.append({'path': [names[c] for c in path], 'rows': rows, 'type': typ, 'value': v, 'label': lab})
    return names, recs


def objects(recs):
    """{object name: [(path with row indices, value, label)]}, bookkeeping left out."""
    out, cur = {}, None
    for r in recs:
        if r['path'] == ['name']:
            cur = out.setdefault(r['label'], [])
            continue
        if cur is None or r['path'][0] in BOOKKEEPING:
            continue
        # a count record has one row index fewer than its path is long
        key = tuple((n, r['rows'][k - 1] if 0 < k <= len(r['rows']) else 0) for k, n in enumerate(r['path']))
        cur.append((key, r['value'], r['label']))
    return out


def parse_dump(path):
    """{object: {path with row indices: value}} from an `nlgen net` dump. The dump cuts long lines;
    what precedes the cut is kept."""
    out, cur = {}, None

    class Cut(Exception):
        pass

    def scalar(s, i):
        if s[i] == '"':
            j = s.index('"', i + 1)
            return s[i + 1:j], j + 1
        m = re.match(r'(\(double\) )?[-+0-9.eE]+', s[i:])
        if not m:
            raise Cut
        t = m.group(0)
        return (float(t.split(') ')[-1]) if ('(double)' in t or '.' in t or 'e' in t) else int(t)), i + m.end()

    def value(s, i, key, acc):
        if i >= len(s) - 1:
            raise Cut
        if s[i] != '[':
            v, j = scalar(s, i)
            acc[key] = v
            return j
        i, r = i + 1, 0
        while s[i] != ']':
            i += 1
            while s[i] != '}':
                m = re.match(r'\s*([^=]+?)=', s[i:])
                if not m:
                    raise Cut
                i = value(s, i + m.end(), key + ((m.group(1), r),), acc)
                if s[i] == ',':
                    i += 1
            i, r = i + 1, r + 1
            if s[i] == ',':
                i += 1
            while s[i] == ' ':
                i += 1
        acc[key + ('count',)] = r
        return i + 1

    for line in open(path, encoding='latin1'):
        m = re.match(r'## \S+ "(.*?)"', line)
        if m:
            cur = out.setdefault(m.group(1), {})
            continue
        m = re.match(r'   (.+?) = (.*)$', line.rstrip('\n'))
        if m and cur is not None:
            acc = {}
            try:
                value(m.group(2) + ' ', 0, ((m.group(1), 0),), acc)
            except (Cut, IndexError, ValueError):
                pass
            cur.update(acc)
    return out


def compare(objs, dump):
    agree, differ, absent = 0, [], 0
    for name, attrs in objs.items():
        d = dump.get(name)
        if d is None:
            continue
        for key, v, lab in attrs:
            k = key[:-1] + ('count',) if key[-1][0] == 'count' else key
            if k not in d:
                absent += 1
                continue
            want = d[k]
            if isinstance(want, (int, float)) and lab is None and v is not None:
                ok = abs(float(want) - float(v)) < 1e-12
            else:
                ok = str(want) == str(lab if lab is not None else v) or (v is not None and str(want) == str(v))
            if ok:
                agree += 1
            else:
                differ.append((name, k, want, lab, v))
    return agree, differ, absent


def main(argv):
    names, recs = decode(open(argv[1], 'rb').read())
    objs = objects(recs)
    if len(argv) > 2:
        agree, differ, absent = compare(objs, parse_dump(argv[2]))
        for d in differ:
            print('DIFFERS', *d)
        print(f'{agree} agree, {len(differ)} differ, {absent} not in the dump')
        return 1 if differ else 0
    for name, attrs in objs.items():
        print(f'## {name}')
        for key, v, lab in attrs:
            path = '/'.join(n if i == 0 else f'{n}[{r}]' for i, (n, r) in enumerate(key))
            print(f'   {path} = {lab!r}' + (f' ({v})' if lab is not None and v is not None else '') if lab is not None
                  else f'   {path} = {v!r}')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
