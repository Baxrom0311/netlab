#!/usr/bin/env python3
"""Packet format fields the reference declares as an INTEGER wider than 64 bits (finding K51).

Reads every .pk.m under ~/opnet_std/std (override with NETLAB_OPNET_STD) the way
sim/docs/packet.md describes: `strings -n 1`, where a field is the run
name, [comment lines], type, encoding, size, [default], set-flag. A field is counted when its type
is `integer` or `integer (64 bit)` and the number after the encoding is above 64. The format files
are binary and this is a reading of their printable strings, not a parser of the format: a field
whose comment contains the word that names a type would be misread, so treat the list as
candidates to open, which is how the one in tr/tr_mac_fr.pk.m was found.
Run:  python3 sim/tools/opnet/census/pk_wide_integers.py
"""
import os, re, subprocess

root = os.path.expanduser(os.environ.get("NETLAB_OPNET_STD", "~/opnet_std/std"))
files, hits = 0, []
for d, _, fs in sorted(os.walk(root)):
    for f in sorted(fs):
        if not f.endswith(".pk.m"):
            continue
        files += 1
        toks = subprocess.check_output(["strings", "-n", "1", os.path.join(d, f)], text=True, errors="replace").split("\n")
        for i, t in enumerate(toks):
            if t in ("integer", "integer (64 bit)") and i + 2 < len(toks) and i > 0:
                j = i + 1
                while j < len(toks) and not toks[j].endswith("endian"):
                    j += 1
                    if j - i > 3:
                        break
                if j + 1 < len(toks) and toks[j].endswith("endian") and re.fullmatch(r"\d+", toks[j + 1]):
                    if int(toks[j + 1]) > 64:
                        name = next((toks[k] for k in range(i - 1, max(i - 40, -1), -1)
                                     if re.fullmatch(r"[A-Za-z_][A-Za-z0-9_ ]{0,40}", toks[k]) and len(toks[k]) > 2), "?")
                        hits.append((os.path.relpath(os.path.join(d, f), root), name, int(toks[j + 1])))
print(".pk.m files read:", files)
print("integer fields declared wider than 64 bits:", len(hits), "in", len({h[0] for h in hits}), "files")
for h in hits:
    print("  %-44s %-28s %d" % h)
