# OpenFlow known-answer vectors

Wire bytes paired with the exact decode two independent implementations produce
for them. They exist so that an OpenFlow codec in this product is **measured
rather than asserted**, and they are deliberately checked in before the thing
they judge.

Regenerate with `sim/tools/openflow/extract_vectors.py`; `provenance.json`
records the upstream commit and the digest of the file each corpus came from.
The files are JSON Lines - one record per line, so a change to one vector is
one line of diff - carrying the `.ndjson` extension because the repository's
`.gitignore` excludes `*.jsonl` as a run artefact.
Nothing here needs a built Open vSwitch, a running switch, or root.

## `ovs-ofp-print.ndjson` - 260 vectors

From Open vSwitch's own regression corpus, `tests/ofp-print.at` at commit
`7921d9c6924b8934ea1de9481891ac1172649280` (tag `v3.7.1`, 2026-03-31),
Apache-2.0, sha256 `eb92c779...d86984`. Each record is one `AT_CHECK`: the hex
message, any `ovs-ofctl` flags, the trailing VERBOSITY argument where the file
passes one, the expected exit status, and the expected stdout and stderr.

234 `AT_SETUP` cases hold 270 `ofp-print` checks, of which 260 are distinct by
`(hex, verbosity, stdout)`. By wire version: OF1.0 96, OF1.3 42, OF1.4 40,
OF1.2 38, OF1.1 19, OF1.5 18, 6 with an unassigned version byte, 1 empty.
**17 are negative vectors** - truncated messages, bad enum values, decode
errors - which are worth more than the well-formed ones. (This figure said 15
until 2026-12-21. The 15 came from scanning the expected output for
`***decode error` and `truncated to` only; `ovs-0000` is reported as "OpenFlow
message is empty" and `ovs-0004` as "only uses 9 bytes out of 10", so both were
missed. The scan is now five markers wide, and
`sim/modules/openflow/tests/test_corpus.cpp` rediscovers the set from the
corpus on every run and fails if its own table and the corpus disagree, so the
figure cannot drift again without a test failing.)

Of the 17, only three are OpenFlow 1.3 bodies - `ovs-0145`, `ovs-0146` and
`ovs-0147`, all `OFPT_METER_MOD`. Five are version-independent framing, and the
remaining nine are OF1.0, 1.1, 1.2, 1.4 and 1.5, which a 1.3-only decoder
refuses on the version byte without reading a body. What each one must do is
stated vector by vector in `test_corpus.cpp`'s `kNegatives` table.

**All 260 replay byte-identically** through the installed `ovs-ofctl` 3.7.1 on
this machine. That is a check on the extractor, not on Open vSwitch: a
mis-parsed vector shows up as a mismatch, and four classes of m4 markup were
found exactly that way (see the extractor's docstring). The figure is pinned
in `provenance.json` as `verified_against_installed_ofctl`.

The other direction works too and needs no vectors: `ovs-ofctl -O OpenFlow13
-mmmmm parse-flow "<flow>"` encodes a human-readable flow to wire bytes and
prints the hex, with `xid` pinned to 1 so successive runs are byte-identical.
`parse-flow` is in an undocumented block of `utilities/ovs-ofctl.c` headed
`/* Undocumented commands for testing. */`, and is compiled into the stock
Ubuntu binary.

## `ryu-of13.ndjson` - 105 vectors

From Ryu at commit `d6cda4f427ff8de82b94c58aa826824a106014c2` (version 4.34),
Apache-2.0: `ryu/tests/packet_data/of13/*` paired with the field trees in
`ryu/tests/unit/ofproto/json/of13/*.packet.json`. 31 distinct OpenFlow message
types; 104 of the 105 carry a field tree. The one without is
`libofproto-OFP13-flow_mod.truncated64`, a message cut to 64 bytes, kept
because a truncated input is a better decoder test than a well-formed one.

This is a second, independent oracle: Ryu expresses the wire format as
hand-written `struct` format strings asserted against hand-written sizes
(`OFP_FLOW_MOD_PACK_STR` and `assert calcsize(...) == OFP_FLOW_MOD_SIZE`), so
it agrees with Open vSwitch only where both are right. Note the asymmetry Ryu
documents in its own `test_parser.py`: it implements a parser for
switch-to-controller messages and a serializer for controller-to-switch ones,
not both for both.

## Where this should live

Staged under `sim/tools/` because no OpenFlow module exists yet. When one does,
the data belongs beside it as `sim/modules/<name>/tests/data/`, reached through
a CMake define, the way `sim/modules/model/library/devices/` is reached through
`NLM_DEVICE_LIB_DIR`. The extractor stays in `sim/tools/`.

## Provenance

Both corpora are third-party, Apache-2.0, and unmodified in content: the
extractor only undoes m4 quoting and records what the files already say. The
licences were read from `LICENSE` and `NOTICE` in the source trees at the
commits named above, not from a web page.
