#!/usr/bin/env python3
"""Find files by path in the oracle VM's disk image, without mounting it and without writing.

PROVENANCE: ours. Written 2026-12-22 for issue #265, to answer where the OPNET installation's
licence material is and whether the VM's MAC address appears in it, from the backup images under
/home/user/hdd/backup/opnet-vm/ rather than from the running VM.

Why it exists: a loop mount needs root and this machine has no passwordless sudo, and asking the
running VM would have meant using it while another job was. The image is opened 'rb' and nothing
is ever written. It reads the NTFS volume at the partition the backup's RESTORE.md describes
(sector 206848), walks the $MFT through its own run list, applies the update-sequence fixups, and
reports every in-use record whose full path matches a regular expression.

    python3 -I sim/tools/opnet/vm_image_find.py IMAGE 'REGEX' [--contains TEXT[,TEXT...]]

Each hit prints: path, kind (DIR / resident N bytes / nonresident N bytes), and the $FILE_NAME
creation and modification times exactly as NTFS stores them (the guest's idea of UTC). The first
line is the count of records scanned and of failed fixups, which is the same check the backup's
RESTORE.md reports, so a run of this tool can be compared with that document.

--contains answers yes or no, per file, for each TEXT (matched without regard to case), and adds
the share of the file that is printable ASCII. It prints NO part of a file's contents: the
question it was written for is whether a host identifier occurs in a licence file, and the file
itself is nobody's business to copy into a log.

Limits, stated: one data stream per file (the unnamed one); attribute lists ($ATTRIBUTE_LIST,
records whose attributes spill into other records) are not followed, so a very fragmented file
can be reported with fewer bytes than it has -- the size printed is the attribute's own, and
--contains then reads only the runs in the base record; compressed and sparse runs are not
decoded. None of that applies to the files it was written to find.
"""
import argparse
import datetime
import re
import struct
import sys

PARTITION_START = 206848 * 512
RECORD = 1024


def fixup(rec):
    rec = bytearray(rec)
    if rec[:4] != b'FILE':
        return None
    off, count = struct.unpack_from('<HH', rec, 4)
    usn = rec[off:off + 2]
    for i in range(1, count):
        p = i * 512 - 2
        if rec[p:p + 2] != usn:
            return None
        rec[p:p + 2] = rec[off + 2 * i:off + 2 * i + 2]
    return rec


def attributes(rec):
    o = struct.unpack_from('<H', rec, 20)[0]
    while o + 8 <= len(rec):
        kind, length = struct.unpack_from('<II', rec, o)
        if kind == 0xFFFFFFFF or length == 0:
            break
        yield kind, rec[o:o + length]
        o += length


def run_list(attr):
    p = struct.unpack_from('<H', attr, 32)[0]
    lcn, out = 0, []
    while attr[p]:
        head = attr[p]
        nlen, olen = head & 15, head >> 4
        p += 1
        n = int.from_bytes(attr[p:p + nlen], 'little')
        p += nlen
        lcn += int.from_bytes(attr[p:p + olen], 'little', signed=True)
        p += olen
        out.append((lcn, n))
    return out


def filetime(v):
    t = datetime.datetime(1601, 1, 1) + datetime.timedelta(microseconds=v // 10)
    return t.strftime('%Y-%m-%d %H:%M:%S')


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('image')
    ap.add_argument('regex')
    ap.add_argument('--contains', default=None)
    a = ap.parse_args()
    pattern = re.compile(a.regex, re.I)
    needles = a.contains.split(',') if a.contains else []

    f = open(a.image, 'rb')
    f.seek(PARTITION_START)
    boot = f.read(512)
    if boot[3:7] != b'NTFS':
        print('no NTFS boot sector at sector 206848', file=sys.stderr)
        return 2
    cluster = struct.unpack_from('<H', boot, 11)[0] * boot[13]
    mft_lcn = struct.unpack_from('<Q', boot, 48)[0]

    def read_runs(runs, size=None):
        b = b''
        for lcn, n in runs:
            f.seek(PARTITION_START + lcn * cluster)
            b += f.read(n * cluster)
        return b if size is None else b[:size]

    f.seek(PARTITION_START + mft_lcn * cluster)
    first = fixup(f.read(RECORD))
    mft_runs = [run_list(x) for k, x in attributes(first) if k == 0x80 and x[8]][0]

    name, parent, meta = {}, {}, {}
    scanned = failed = 0
    for lcn, n in mft_runs:
        f.seek(PARTITION_START + lcn * cluster)
        blob = f.read(n * cluster)
        for i in range(0, len(blob), RECORD):
            index = scanned
            scanned += 1
            raw = blob[i:i + RECORD]
            if raw[:4] != b'FILE':
                continue
            rec = fixup(raw)
            if rec is None:
                failed += 1
                continue
            flags = struct.unpack_from('<H', rec, 22)[0]
            if not flags & 1:
                continue
            best = data = None
            for kind, x in attributes(rec):
                if kind == 0x30 and not x[8]:
                    c = x[struct.unpack_from('<H', x, 20)[0]:]
                    par = struct.unpack_from('<Q', c, 0)[0] & 0xFFFFFFFFFFFF
                    created, modified = struct.unpack_from('<QQ', c, 8)
                    text = c[66:66 + 2 * c[64]].decode('utf-16le', 'replace')
                    if best is None or c[65] != 2:      # prefer the long name to the 8.3 one
                        best = (text, par, created, modified)
                if kind == 0x80 and x[9] == 0:
                    data = x
            if best:
                name[index], parent[index] = best[0], best[1]
                meta[index] = (best[2], best[3], bool(flags & 2), data)

    def path(i):
        parts = []
        while i in name and i != 5 and len(parts) < 64:
            parts.append(name[i])
            i = parent[i]
        return '\\' + '\\'.join(reversed(parts))

    print(f'records scanned {scanned}, in use and named {len(name)}, failed fixups {failed}')
    hits = 0
    for i in sorted(name):
        p = path(i)
        if not pattern.search(p):
            continue
        hits += 1
        created, modified, is_dir, data = meta[i]
        if is_dir:
            what = 'DIR'
        elif data is None:
            what = 'no unnamed $DATA in the base record'
        elif data[8]:
            what = f'nonresident {struct.unpack_from("<Q", data, 48)[0]} bytes'
        else:
            what = f'resident {struct.unpack_from("<I", data, 16)[0]} bytes'
        print(f'{p}\t{what}\tcreated {filetime(created)}\tmodified {filetime(modified)}')
        if needles and data is not None and not is_dir:
            if data[8]:
                body = read_runs(run_list(data), struct.unpack_from('<Q', data, 48)[0])
            else:
                size, off = struct.unpack_from('<IH', data, 16)
                body = bytes(data[off:off + size])
            printable = sum(1 for b in body if 32 <= b < 127 or b in (9, 10, 13))
            print(f'    {100.0 * printable / max(1, len(body)):.1f}% printable ASCII')
            upper = body.upper()
            for n in needles:
                print(f'    contains {n!r}: {"yes" if n.upper().encode() in upper else "no"}')
    print(f'hits {hits}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
