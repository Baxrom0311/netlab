#!/usr/bin/env python3
r"""Extract OpenFlow known-answer vectors from the two oracles, as plain data.

Two corpora, two directions, neither needing a built Open vSwitch or a running
switch:

  ovs     Open vSwitch's own `tests/ofp-print.at`, an Autotest file pairing a
          hex-encoded OpenFlow message with the exact text `ovs-ofctl ofp-print`
          must produce for it.  The vectors are the project's own regression
          corpus, so they are as authoritative as the decoder itself.

  ryu     Ryu's `ryu/tests/packet_data/of13/*.packet`, raw wire bytes, one per
          OpenFlow 1.3 message type, each paired with the field tree in
          `ryu/tests/unit/ofproto/json/of13/*.json`.

Both are Apache-2.0.  Provenance (upstream commit, file digest) is written
beside the vectors and is the point of this script: a vector whose origin is
not recorded is not a known answer, it is a number someone typed.

THE M4 PARSE IS THE WHOLE DIFFICULTY, AND BRACKET COUNTING DOES NOT WORK.
`ofp-print.at` is m4, so an AT_CHECK argument is a `[...]` group rather than a
line, and a regex over lines picks up `dnl` (m4's discard-to-end-of-line, used
only to stop expected text beginning with a newline) and loses the
`\`-continued multi-line hex forms.  But counting bracket depth fails too, and
measurably so: the expected text of a decode contains hex dumps whose ASCII
column reproduces the packet's own bytes, so a packet carrying 0x5b or 0x5d
prints a bare `[` or `]` and unbalances the count.  Before this was handled,
`NXT_CT_FLUSH` ran away and swallowed four later vectors into one 88-byte
message whose length field said 24.
So the arguments are split on the file's layout instead, which is regular: the
command ends at the first `], [<digits>],`, and every following argument closes
with a `]` at the start of a line.  `dnl` is then stripped as the markup it is.
A trailing integer after the hex is `ovs-ofctl`'s VERBOSITY argument and
changes the output format; dropping it was the second extractor bug the
verification pass caught.

Run:  python3 -I extract_vectors.py --ovs-at <ofp-print.at> --ryu-root <ryu/>
                                    --out <dir> [--verify]

`--verify` replays every ovs vector through the installed `ovs-ofctl` and
requires the output to equal the recorded expectation.  That is a check on THIS
EXTRACTOR, not on Open vSwitch: a mis-parsed vector shows up as a mismatch.
"""

from __future__ import annotations

import argparse
import base64
import hashlib
import json
import os
import re
import subprocess
import sys

# ---------------------------------------------------------------- m4 parsing


def at_check_args(block: str, open_paren: int) -> list[str] | None:
    """The arguments of one AT_CHECK, split on the file's layout.

    Not on bracket depth: see the module docstring. `open_paren` indexes the
    '(' of the call. Returns [command, status, stdout, stderr...] or None when
    the call does not have the expected shape.
    """
    assert block[open_paren] == "("
    rest = block[open_paren + 1 :]
    if not rest.startswith("["):
        return None
    # The command argument ends at the first `], [<digits>],` - a command never
    # contains that, because it is a shell line and the status is always given.
    m = re.search(r"\]\s*,\s*\[(\d+)\]\s*,", rest)
    if m is None:
        return None
    args = [rest[1 : m.start()], m.group(1)]
    i = m.end()
    # Every remaining argument opens at the next `[` and closes with a `]` that
    # begins a line (or is the whole of what is left before the `)`).
    while True:
        j = rest.find("[", i)
        if j == -1:
            break
        # An argument whose own text contains brackets is written with a second
        # layer of quotes: `[[...\n]]`. Consume both, or the extracted text
        # keeps a leading `[` that ofp-print never printed.
        doubled = rest.startswith("[[", j)
        term = "\n]]" if doubled else "\n]"
        k = rest.find(term, j)
        if k == -1:
            break
        args.append(rest[j + (2 if doubled else 1) : k + 1])
        i = k + len(term)
        if i >= len(rest) or rest[i] not in ",":
            break
    return args


def strip_dnl(s: str) -> str:
    """Undo the m4/Autoconf quoting in an expected-output argument.

    Three kinds of markup, all of them found by the verification pass rather
    than guessed at, and all of them the artefacts a line-wise extractor would
    otherwise carry into the vectors:

      `dnl`     discard-to-end-of-line INCLUDING the newline. Used to stop the
                expected text beginning with a newline, and once as `dnl "` to
                balance a quote for an editor. So the whole rest of the line
                goes, not just a bare `dnl\n`.
      `[[`/`]]` m4 quoting for a literal bracket: `NXM_NX_REG0[[]]` is how the
                file writes `NXM_NX_REG0[]`.
      `@{:@`    Autoconf's digraphs for parentheses, `@:}@` for the closing
                one and `@&t@` for an empty expansion. A hex dump's ASCII
                column shows a packet's own 0x28 byte as `(`, which the file
                has to write this way.

    An argument is additionally wrapped in a second pair of quotes when its own
    text contains brackets, which is the fourth artefact and the last one the
    verification pass was still reporting.
    """
    s = re.sub(r"dnl[^\n]*\n", "", s)
    s = s.replace("@{:@", "(").replace("@:}@", ")").replace("@&t@", "")
    return s.replace("[[", "[").replace("]]", "]")


# The operand of `ofp-print`: a bare hex word, '' , or a "..." string that may
# use trailing backslashes to continue across lines.
# The operand of `ofp-print`: a bare hex word, '', or a "..." string that may
# use trailing backslashes to continue across lines; optionally followed by
# ovs-ofctl's integer VERBOSITY argument, which changes the output format.
_SHELL_WORD = re.compile(
    r"""ofp-print[ \t]+
        (?: "((?:[^"\\]|\\[\s\S])*)"   # group 1: double-quoted, \<nl> continues
          | '([^']*)'                  # group 2: single-quoted
          | ([0-9a-fA-F]+)             # group 3: bare hex word
        )
        (?:\s+(\d+))?                  # group 4: VERBOSITY
        \s*\Z""",
    re.VERBOSE,
)


def parse_command(cmd: str) -> tuple[str, list[str]] | None:
    """The hex payload and the ovs-ofctl flags of an AT_CHECK command.

    VERBOSITY is returned as a positional flag, because that is what it is: it
    is passed after the hex and selects how much ofp-print writes.
    """
    if "ofp-print" not in cmd:
        return None
    m = _SHELL_WORD.search(cmd.strip())
    if m is None:
        return None
    raw = m.group(1) if m.group(1) is not None else (m.group(2) if m.group(2) is not None else m.group(3))
    if raw is None:
        return None
    # Line continuations and layout whitespace are presentation, not data.
    hex_text = re.sub(r"\s+", "", raw.replace("\\\n", "").replace("\\", "")).lower()
    if hex_text and not re.fullmatch(r"[0-9a-f]*", hex_text):
        return None
    flags = re.findall(r"'(-v[^']*)'", cmd[: m.start()])
    verbosity = m.group(4)
    return hex_text, flags, verbosity


def extract_ovs(path: str) -> list[dict]:
    text = open(path, encoding="utf-8").read()
    out: list[dict] = []
    seen: set[tuple[str, str, str]] = set()
    setups = [(m.start(), m.group(1)) for m in re.finditer(r"AT_SETUP\(\[(.*?)\]\)", text)]
    for idx, (pos, title) in enumerate(setups):
        stop = setups[idx + 1][0] if idx + 1 < len(setups) else len(text)
        block = text[pos:stop]
        for cm in re.finditer(r"AT_CHECK\(", block):
            args = at_check_args(block, cm.end() - 1)
            if not args:
                continue
            parsed = parse_command(args[0])
            if parsed is None:
                continue
            hex_text, flags, verbosity = parsed
            stdout = strip_dnl(args[2]) if len(args) > 2 else ""
            stderr = strip_dnl(args[3]) if len(args) > 3 else ""
            key = (hex_text, verbosity or "", stdout)
            if key in seen:
                continue
            seen.add(key)
            out.append(
                {
                    "id": f"ovs-{len(out):04d}",
                    "title": title,
                    "flags": flags,
                    "verbosity": verbosity,
                    "hex": hex_text,
                    "exit": int(args[1]),
                    "expect_stdout": stdout,
                    "expect_stderr": stderr,
                }
            )
    return out


# ------------------------------------------------------------------ ryu side


def extract_ryu(root: str) -> list[dict]:
    pkt_dir = os.path.join(root, "ryu", "tests", "packet_data", "of13")
    json_dir = os.path.join(root, "ryu", "tests", "unit", "ofproto", "json", "of13")
    out: list[dict] = []
    for name in sorted(os.listdir(pkt_dir)):
        # Everything in the directory is a vector. One of them is not a
        # `.packet`: `libofproto-OFP13-flow_mod.truncated64` is a message cut
        # to 64 bytes, which is a decoder test worth more than a well-formed
        # one, so it is kept rather than filtered out.
        raw = open(os.path.join(pkt_dir, name), "rb").read()
        stem = name[: -len(".packet")] if name.endswith(".packet") else name
        jpath = os.path.join(json_dir, name + ".json")
        tree = None
        if os.path.exists(jpath):
            tree = json.load(open(jpath, encoding="utf-8"))
        out.append(
            {
                "id": f"ryu-{len(out):04d}",
                "name": stem,
                "truncated": not name.endswith(".packet"),
                "version": raw[0] if raw else None,
                "type": raw[1] if len(raw) > 1 else None,
                "length": int.from_bytes(raw[2:4], "big") if len(raw) >= 4 else None,
                "bytes_len": len(raw),
                "hex": raw.hex(),
                "json": tree,
            }
        )
    return out


# -------------------------------------------------------------------- verify


def verify_ovs(vectors: list[dict], ofctl: str) -> tuple[int, list[str]]:
    ok = 0
    bad: list[str] = []
    for v in vectors:
        cmd = [ofctl, *v["flags"], "ofp-print", v["hex"]]
        if v.get("verbosity"):
            cmd.append(v["verbosity"])
        try:
            r = subprocess.run(cmd, capture_output=True, text=True, timeout=30)
        except (OSError, subprocess.SubprocessError) as exc:
            bad.append(f"{v['id']} {v['title']}: could not run: {exc}")
            continue
        if r.stdout == v["expect_stdout"]:
            ok += 1
        else:
            bad.append(f"{v['id']} {v['title']}: stdout differs")
    return ok, bad


def digest(path: str) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 16), b""):
            h.update(chunk)
    return h.hexdigest()


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--ovs-at", help="path to Open vSwitch tests/ofp-print.at")
    ap.add_argument("--ryu-root", help="path to a Ryu source tree")
    ap.add_argument("--out", required=True)
    ap.add_argument("--ovs-commit", default="")
    ap.add_argument("--ryu-commit", default="")
    ap.add_argument("--ofctl", default="ovs-ofctl")
    ap.add_argument("--verify", action="store_true")
    a = ap.parse_args()

    os.makedirs(a.out, exist_ok=True)
    prov: dict = {"generator": "sim/tools/openflow/extract_vectors.py"}

    if a.ovs_at:
        vs = extract_ovs(a.ovs_at)
        with open(os.path.join(a.out, "ovs-ofp-print.ndjson"), "w", encoding="utf-8") as fh:
            for v in vs:
                fh.write(json.dumps(v, sort_keys=True) + "\n")
        prov["ovs"] = {
            "upstream": "https://github.com/openvswitch/ovs",
            "commit": a.ovs_commit,
            "file": "tests/ofp-print.at",
            "sha256": digest(a.ovs_at),
            "licence": "Apache-2.0",
            "vectors": len(vs),
        }
        print(f"ovs: {len(vs)} vectors")
        if a.verify:
            ok, bad = verify_ovs(vs, a.ofctl)
            print(f"ovs verify: {ok}/{len(vs)} replay byte-identical")
            for b in bad[:20]:
                print("  MISMATCH", b)
            prov["ovs"]["verified_against_installed_ofctl"] = f"{ok}/{len(vs)}"

    if a.ryu_root:
        vs = extract_ryu(a.ryu_root)
        with open(os.path.join(a.out, "ryu-of13.ndjson"), "w", encoding="utf-8") as fh:
            for v in vs:
                fh.write(json.dumps(v, sort_keys=True) + "\n")
        with_json = sum(1 for v in vs if v["json"] is not None)
        prov["ryu"] = {
            "upstream": "https://github.com/faucetsdn/ryu",
            "commit": a.ryu_commit,
            "files": [
                "ryu/tests/packet_data/of13/*.packet",
                "ryu/tests/unit/ofproto/json/of13/*.json",
            ],
            "licence": "Apache-2.0",
            "vectors": len(vs),
            "with_field_tree": with_json,
        }
        print(f"ryu: {len(vs)} vectors, {with_json} with a field tree")

    with open(os.path.join(a.out, "provenance.json"), "w", encoding="utf-8") as fh:
        json.dump(prov, fh, indent=2, sort_keys=True)
        fh.write("\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
