# openflow module (netlab::openflow)

OpenFlow 1.3 (wire protocol 0x04) message decoding and the flow table. Library
`netlab_openflow`, tests `netlab_openflow_tests`. Depends on nothing but the standard library
and `netlab_warnings`.

## 0. Provenance, stated first

This codec is **our own**, written from the OpenFlow Switch Specification version 1.3.0
(ONF TS-006, 25 June 2012) and **measured against** two Apache-2.0 reference implementations
whose vectors are checked in as data:

| source | what is used | what is *not* used |
|---|---|---|
| Open vSwitch 3.7.1, commit `7921d9c6924b8934ea1de9481891ac1172649280` | 260 vectors extracted from `tests/ofp-print.at`, with their expected renderings | no code |
| Ryu 4.34, commit `d6cda4f427ff8de82b94c58aa826824a106014c2` | 105 `.packet` binaries and the 104 field trees Ryu's own parser produced | no code |

The vectors, their digests and the extractor live in `sim/tools/openflow/vectors/`; the
extraction round is written up in `sim/tools/openflow/README.md`.

**Why not port Open vSwitch's `lib/ofp-*.c`.** It is a byte-exact OpenFlow 1.0-1.5 codec,
32,254 lines of `.c` and 5,985 of headers, and the licence change of 2026-12-21 permits taking
it. It was measured and routed away from anyway: each of its three central translation units
pulls **143 of the 204 `lib` objects** into its link closure - conntrack, dpif-netdev,
netdev-linux, vlog, poll-loop - and severing `ofp-print.o` only drops that to 134. It also needs
a Python generator for 162 KB of generated bodies. Importing it would have meant adopting a
second architecture, not adding a module. That is an engineering finding, not a licence one.

**`sim/third_party/` does not exist, and this module does not create it.** Nothing third-party is
compiled, linked or vendored here, so the question of how a third-party subtree is isolated in
CMake is still open and this module sets no precedent for it. Said explicitly because "we wrote
our own" and "the isolation question does not arise" are two different claims and only the second
one follows from the first by accident.

## 1. What is implemented

### 1.1 Framing (`decode_header`, `frame`, `wire.hpp`)

Order matters and is fixed: **frame, then version, then type, then body**. A buffer that does not
hold the message its own header claims has no readable body, whatever its version byte says.

| input | answer |
|---|---|
| empty | `OFPBRC_BAD_LEN`, `where` = "OpenFlow message is empty" |
| fewer than 8 bytes | `OFPBRC_BAD_LEN`; the version byte is *not* read, because a version in an unframed buffer is not evidence |
| `header.length < 8` | `OFPBRC_BAD_LEN` |
| `header.length > bytes.size()` | `OFPBRC_BAD_LEN`, naming both numbers |
| `header.length < bytes.size()` | **accepted**; `Framing::trailing` says how many bytes follow. A message is self-delimiting, so the rest of the buffer is the next message |
| `version != 4` | `OFPBRC_BAD_VERSION`; the header is still returned by `decode_header`, so a switch can answer on the right xid |
| type > 29 | `OFPBRC_BAD_TYPE` |
| body shorter than `header.length` allows | `OFPBRC_BAD_LEN`, naming how many bytes were left undecoded |

That last row is the one worth dwelling on. A body that decodes and then leaves bytes over inside
the message's own length means the sender and this decoder disagree about the layout, and
accepting it is how a codec passes a corpus while being wrong.

### 1.2 Messages

All 30 OpenFlow 1.3 types decode. Bodies are structures (`messages.hpp`) except for two kept as
bytes on purpose, which is recorded here rather than left to be discovered:

* **`OFPT_HELLO`** - its version-bitmap elements are framed but not taken apart.
* **`OFPT_QUEUE_GET_CONFIG_REPLY`** - its queue property list likewise.
* **`OFPT_MULTIPART_REQUEST`/`_REPLY`** - the 12-byte header (type, flags) decodes; the body is
  kept raw, because its shape depends on `mp_type` and there are 14 of them.

A caller needing those lists has to decode them itself for now.

### 1.3 OXM match (`oxm.cpp`)

All 40 basic fields, `OXM_OF_IN_PORT` (0) through `OXM_OF_IPV6_EXTHDR` (39), with the
specification's fixed widths. The width is **checked, not trusted**: a crafted `oxm_length` is
precisely how a decoder is walked out of a match and into the instructions behind it.

| refusal | when |
|---|---|
| `OFPBMC_BAD_FIELD` | a field number the specification does not define, in the basic class |
| `OFPBMC_BAD_LEN` | `oxm_length` disagrees with the field's fixed width (doubled when masked), or `ofp_match.length < 4` |
| `OFPBMC_BAD_MASK` | the has-mask bit on a field the specification does not make maskable |
| `OFPBMC_BAD_TYPE` | `ofp_match.type` is neither `OFPMT_OXM` nor `OFPMT_STANDARD` |
| `OFPBMC_DUP_FIELD` | the same field twice. Keeping the last would make two different messages decode alike |

A non-basic class (`0x0000`, `0x0001` Nicira, `0xffff` experimenter) is framed, kept as bytes and
**not named**. Ryu names 31 of them across the corpus - `reg5`, `pkt_mark`, `tun_ipv4_src` - and
this decoder does not, because a field whose semantics are not the specification's is not one it
can claim to understand. That is a deviation, and it is deliberate.

Fields are held in a `std::map` keyed on `(class << 16) | (field << 1) | has_mask` with the wire
order recorded alongside in `Match::wire_order`, so a round-trip can preserve order while two
matches that differ only in TLV order compare equal.

### 1.4 Actions and instructions

All 17 action types and all 7 instruction types. Lengths are checked against the structure: an
action or instruction shorter than its own header, or not a multiple of 8, is refused
(`OFPBAC_BAD_LEN` / `OFPBIC_BAD_LEN`). Two semantic refusals beyond the lengths:

* `OFPAT_SET_FIELD` carrying a **mask** - `OFPBAC_BAD_SET_TYPE`. Setting part of a field is what
  the push/pop actions are for.
* `OFPIT_CLEAR_ACTIONS` carrying an **action list** - `OFPBIC_BAD_LEN`. It carries none.

## 2. The flow table (`flow_table.hpp/.cpp`)

### 2.1 It is a priority-ordered set, not a trie

This follows a finding, not a preference. OpenFlow 1.3.0 §5.3: *"only the highest priority flow
entry that matches the packet must be selected... If there are multiple matching flow entries
with the same highest priority, the selected flow entry is explicitly undefined."* §4: *"Flow
entries match packets in priority order."* Masks exist and express a prefix - *"these masks can
more precisely specify matches"* - but **nothing ties mask length to precedence**, and the words
**"longest" and "prefix" appear zero times each** across the whole specification.

So longest-prefix match is not a flow-table rule. It belongs to a *controller*, as its choice of
priority: Ryu's own `rest_router.py` writes `priority = STATIC_ROUTING + netmask`. The first test
case in `test_flow_table.cpp` asserts the consequence directly - a `/32` host entry at priority 1
**loses** to a fully wildcarded entry at priority 2. If that ever reverses, the table has quietly
become a routing cache.

### 2.2 The undefined tie is reported, not resolved

`Lookup::ambiguous` is set when a second entry matched at the same highest priority. The
specification says the choice is undefined; a table that silently picks is a table whose
behaviour cannot be tested, so this one says it could not tell. `OFPFF_CHECK_OVERLAP` (`1 << 1`)
is the other end of the same fact: it is the flag by which a controller asks the switch to refuse
an overlapping add up front, and `add()` returns `ModResult::Overlap`. An overlap is only checked
**at the same priority**, because a difference in priority already decides which entry wins.

### 2.3 Determinism

Ordered containers only. The module contains **no `unordered_map` and no `std::hash`**. Entries
live in a `std::map` keyed on `(priority descending, arrival sequence ascending)`. The sequence
number breaks ties by arrival so that iteration is reproducible; it is **not** a precedence rule -
`Lookup::ambiguous` is how a same-priority tie is reported. A flow table keyed on match fields is
exactly where a hash map gets reached for, and bucket order would leak into results.

### 2.4 Ageing is lazy

Following `ethernet`'s `FilteringDatabase::aged(e, now, aging, forward_delay)`: an entry's age is
evaluated at lookup against the time passed in, and `sweep(now)` collects what has expired.
Nothing is scheduled. A table nobody looks at costs nothing, and there is no per-entry event whose
ordering would have to be made deterministic. An expired entry stays physically present until a
sweep but does not match. `hard` beats `idle` when both have fired, because a flow that outlived
its hard timeout did so regardless of use.

## 3. Known deviations from the reference implementations

| # | deviation | why |
|---|---|---|
| D1 | Non-basic OXM classes are framed but unnamed (31 fields across the corpus that Ryu names) | their semantics are not the specification's |
| D2 | `OFPT_HELLO` elements, `OFPT_QUEUE_GET_CONFIG_REPLY` queue properties and every multipart body are kept raw | not needed this round; framed and length-checked, so adding them is additive |
| D3 | `ovs-0002` (version 0, type 187): Open vSwitch answers `OFPBRC_BAD_TYPE`, this decoder answers `OFPBRC_BAD_VERSION` | Open vSwitch decodes six wire versions and knows no version in which 187 is a type; this decoder is 1.3-only and refuses the version first. Both refuse; which code is right depends on what the decoder claims to support |
| D4 | Meter flags naming **neither** `OFPMF_KBPS` nor `OFPMF_PKTPS` are accepted | measured: `ovs-0145` carries flags `0x0000` and Open vSwitch reads past them to the band. Both set together is still refused (`ovs-0147`). A meter with no rate unit is a question for the switch's meter table, not for the wire format |
| D5 | No encoder | decode first, because that is where the corpus is strongest; the encoder is the next round |

## 4. Measured, and from which build

Development build: Debug, unoptimised, ASan + UBSan, GCC 15.2.0, on this machine, 2026-12-21.

| figure | value |
|---|---|
| `netlab_openflow_tests` | **112,558 assertions over 28 cases, all passed**, one run |
| Open vSwitch corpus, OpenFlow 1.3 vectors | 42, of which 3 negative; **all 39 well-formed decode**, all 3 refused |
| Open vSwitch corpus, other wire versions | refused as `OFPBRC_BAD_VERSION` (or earlier, for the truncated ones) |
| Ryu corpus | 105 vectors; **104 decode**, 1 (deliberately truncated) refused |
| Ryu field-tree agreement | **485 scalars, 142 basic OXM fields, 54 actions** compared and equal; 31 non-basic OXM fields compared by position and mask only |
| negative vectors driven | **17** (the corpus README said 15 before this round; see §5) |
| `clang++ 21.1.8 -fsyntax-only` at the full warning bar, all 7 files | 0 diagnostics |

The four Ryu agreement figures are **pinned in the test**, so a change that stops comparing
something fails rather than passing quietly.

## 5. Four figures and rules this round corrected

Recorded because each was wrong in a way that a green suite would not have caught.

1. **"15 negative vectors" was 17.** The earlier scan looked for `***decode error` and
   `truncated to` only; `ovs-0000` reports "OpenFlow message is empty" and `ovs-0004` "only uses
   9 bytes out of 10". Corrected in the vectors README with the reason, and the test now
   rediscovers the set from the corpus on every run and fails if its own table disagrees.
2. **`ovs-0004` is version 1, not a 1.3 `HELLO`.** It frames successfully, leaves one trailing
   byte, and is refused for its *version*. The framing is now asserted separately so that
   "refused" cannot be read as "could not frame".
3. **`ovs-0026` is refused for its length, not its version.** It is the one of the three cut-off
   `FEATURES_REPLY` vectors whose `header.length` (160) exceeds its buffer (144), and framing
   comes first. `ovs-0022` and `ovs-0024` are complete frames and so reach the version check.
4. **The meter-flags rule was too strict** - see D4.

And one test-harness defect worth naming, because it produced two *false* failures that looked
like decoder bugs: the corpus test's JSON reader parsed numbers as `double`, and the corpus
carries 64-bit cookies. `0x123456789abcdef0` came back as `0x123456789abcdf00` and
`0xffffffffffffffff` as 0. Integer tokens are now parsed exactly.

## 6. Not in this round

No encoder, no controller, no datapath FSM, and no device in the node library. Those are named
here so the absence is a decision on the record rather than a gap.

One thing that is **not** an openflow problem and must not be read as one: an OpenFlow datapath
registered as an `FsmDef` in `netlab::process::ProcessModelRegistry` would land listed but not
`runnable`, exactly where all 88 other models land. That is the product-wide position settled in
PR #231, not something this module introduces.
