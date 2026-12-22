# openflow module (netlab::openflow)

OpenFlow 1.3 (wire protocol 0x04) message decoding, encoding and the flow table. Library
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
| D5 | Non-zero reserved padding is re-emitted as zero, so such a message does not round-trip | see §7 |
| D6 | No controller, no datapath FSM, no OpenFlow device in the node library | §6 |

## 4. Measured, and from which build

Development build: Debug, unoptimised, ASan + UBSan, GCC 15.2.0, on this machine, 2026-12-21.

| figure | value |
|---|---|
| `netlab_openflow_tests`, GCC 15.2.0 | **114,064 assertions over 100 cases, all passed** (Count recorded 2026-12-21 in `59f95ea1`.) |
| `netlab_openflow_tests`, Clang 21.1.8 | **114,064 assertions over 100 cases, all passed** - the same count, built and run, not just syntax-checked (Count recorded 2026-12-21 in `59f95ea1`.) |
| `ctest -E "collisions\|validate_suite"`, GCC 15.2.0 | **41 of 41 passed, 0 failed.** On the tree with the datapath registered: one whole run, 1519.82 s. On the final tree, in two parts after the shell running it was killed mid-suite - 35 of 41, then the remaining 6 (586.75 s) - with no failure in either |
| the determinism cases under Clang 21.1.8 as well as GCC | the same 12 configurations, both |
| round trip | **143 of 143** byte-exact, across all **30** message types |
| round-trip sensitivity | 31,690 single-byte mutations, all caught |
| Open vSwitch corpus, OpenFlow 1.3 vectors | 42, of which 3 negative; **all 39 well-formed decode**, all 3 refused |
| Open vSwitch corpus, other wire versions | refused as `OFPBRC_BAD_VERSION` (or earlier, for the truncated ones) |
| Ryu corpus | 105 vectors; **104 decode**, 1 (deliberately truncated) refused |
| Ryu field-tree agreement | **485 scalars, 142 basic OXM fields, 54 actions** compared and equal; 31 non-basic OXM fields compared by position and mask only |
| negative vectors driven | **17** (the corpus README said 15 before this round; see §5) |
| `clang++ 21.1.8 -fsyntax-only` at the full warning bar, all 13 files | 0 diagnostics, after one real fix (below) |
| corpus regeneration | both halves re-extracted from upstream and `diff`-identical |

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

5. **A Clang-only defect GCC accepted.** `t.field << 1` promotes `uint8_t` to `int`, and ORing an
   unsigned literal into it changes signedness; `-Wsign-conversion` catches it and GCC does not.
   The expression is a bit pattern, so it is now unsigned throughout. This is why the Clang build
   is run and not merely assumed.

And one test-harness defect worth naming, because it produced two *false* failures that looked
like decoder bugs: the corpus test's JSON reader parsed numbers as `double`, and the corpus
carries 64-bit cookies. `0x123456789abcdef0` came back as `0x123456789abcdf00` and
`0xffffffffffffffff` as 0. Integer tokens are now parsed exactly.

## 6. The encoder, and the round trip (#239)

`encode(const Message&, OxmOrder) -> std::vector<std::byte>`. Two rules decide what it emits, and
both are the specification's rather than the convenient ones.

**Padding is emitted as zero.** The specification requires exactly that of the two padded regions
it describes in prose - `ofp_match` is *"Exactly ((length + 7)/8\*8 - length) (between 0 and 7)
bytes of all-zero bytes"* (A.2.3.1) and `ofp_action_set_field` the same (A.2.5). For every plain
`uint8_t pad[N]` member it says only that *"All structures are packed with padding and 8-byte
aligned"* (A.1) and comments each one `/* Align to 64 bits. */`, placing **no requirement on the
value at all**. There is no clause anywhere telling a receiver to ignore padding, so a receiver
that cares is not forbidden - which is why re-emitting zero over a non-zero pad byte is reported
as a divergence and not hidden.

**Length fields are recomputed, never copied.** A length is derived data. An input whose length
field disagrees with its own content therefore does not round-trip, and that is the encoder being
right rather than a defect.

### 6.1 What the specification says about order

Not "our ordering is free", which was the easy and wrong answer.

| structure | clause | consequence |
|---|---|---|
| OXM TLVs in a match | A.2.3.6: *"An OXM TLV that has prerequisite restrictions must appear after the OXM TLVs for its prerequisites. Ordering of OXM TLVs within an OpenFlow match is not otherwise constrained."* | **Partially constrained.** "Not otherwise" concedes the prerequisite rule. An encoder that reordered freely could emit `ipv4_src` before the `eth_type` that licenses it |
| actions, Apply-Actions | A.2.4: *"For the Apply-Actions instruction, the actions field is treated as a list and the actions are applied to the packet in-order."* | **Constrained.** Order is load-bearing |
| actions, Write-Actions | A.2.4: *"For the Write-Actions instruction, the actions field is treated as a set"*; 5.10: applied *"in the order specified below, regardless of the order that they were added"* | Semantically free, still preserved |
| instructions | 5.9: *"The instruction set ... contains a maximum of one instruction of each type. The instructions of the set execute in the order specified by this above list."* | Execution order follows the type, not the wire. Semantically free, still preserved |

`OxmOrder::AsDecoded` replays `Match::wire_order`, which is what makes the round trip exact.
`OxmOrder::Canonical` emits ascending `(class, field, has_mask)` for a match built by hand - and
`canonical_order_is_safe()` gates it, because of §7.1.

### 6.2 The gate

`encode(decode(bytes)) == bytes`, byte for byte, over **143 of the 146** OpenFlow 1.3 vectors (39
well-formed Open vSwitch + 104 intact Ryu; the 3 negative OF1.3 vectors and the deliberately
truncated Ryu file are refused at decode and so have nothing to re-encode). **All 143 are exact,
across all 30 OpenFlow 1.3 message types** - every type is represented, and the per-type counts are
asserted individually so that "143 of 143" cannot be carried by a few crowded types:

`FLOW_MOD` 32, `MULTIPART_REQUEST` 25, `MULTIPART_REPLY` 25, `EXPERIMENTER` 7, `PACKET_IN` 5,
`FEATURES_REPLY` 4, `ERROR`/`FLOW_REMOVED`/`METER_MOD`/`PORT_MOD`/`TABLE_MOD` 3 each,
`BARRIER_REQUEST`/`BARRIER_REPLY`/`ECHO_REQUEST`/`ECHO_REPLY`/`GET_CONFIG_REPLY`/`HELLO`/
`PACKET_OUT`/`PORT_STATUS`/`QUEUE_GET_CONFIG_REPLY`/`SET_ASYNC`/`SET_CONFIG` 2 each, and
`FEATURES_REQUEST`/`GET_ASYNC_REQUEST`/`GET_ASYNC_REPLY`/`GET_CONFIG_REQUEST`/`GROUP_MOD`/
`QUEUE_GET_CONFIG_REQUEST`/`ROLE_REQUEST`/`ROLE_REPLY` 1 each.

Because a green test that cannot go red is not evidence, the gate is shown to be sensitive three
ways:

* **31,690 single-byte mutations** of encoder output, one per byte of every vector, plus a
  truncation and an extension of each. Every one is detected: `caught == mutated` is asserted.
* **Four deliberate encoder defects**, each of which turns the gate red. The blast radius is the
  measurement that makes each divergence class concrete:

  | injected defect | vectors still exact |
  |---|---|
  | none (baseline) | 143 of 143 |
  | padding emitted as `0xff` | 33 of 143 |
  | `ofp_match` padded to 4 instead of 8 | 125 of 143 |
  | OXM emitted in canonical rather than wire order | 127 of 143 |
  | nested `len` copied from the input instead of recomputed | **143 of 143** |

  That last row is itself the answer to one of the four divergence classes: no vector in this
  corpus carries a nested length field that differs from the canonical one, so recomputing changes
  nothing here. It is kept because an input that *did* disagree must not be laundered.
* **A weaker property asserted separately**: decode, encode, decode again agree. A divergence that
  survives that is real information loss and not a formatting choice.
* **The branches the corpus does not reach.** 143 of 143 is only as good as the paths those 143
  happen to take, so the decode/encode pairs most able to disagree unnoticed are constructed by
  hand: `OFPET_EXPERIMENTER`'s conditional extra `u32`, `set_field` padding at all three widths
  (16-byte payload needing none, 6-byte needing two, 4-byte needing four), an experimenter OXM
  whose `oxm_length` counts the embedded identifier, all three meter band types, the three raw-kept
  bodies, and the deprecated `OFPMT_STANDARD` match type being preserved rather than rewritten to
  OXM. All round-trip.

A fifth attempted mutation is worth recording because it produced a *false* measurement before it
produced a true one. Replacing the order test with `if (false)` makes the `order` parameter unused,
`-Werror=unused-parameter` fails the build, and a `ninja >/dev/null` swallowed it - so the stale
binary from the previous mutant was measured and reported the previous mutant's number. Both
mutants "agreed" at 33 of 143, which is what gave it away. Build failure is now fatal in that
harness.

## 7. What cannot round-trip, and why

The table the round trip exists to produce. A type that cannot round-trip is not a failure of this
round; a type that cannot and was not noticed would be.

| class | affected | status | why |
|---|---|---|---|
| **Non-zero reserved padding** | any message with a `pad[N]`, an `ofp_match` or an `ofp_action_set_field` - 110 of 143 contain padding at all | **legitimate divergence, reported** | The encoder emits zero. The specification demands zero for `ofp_match` and `set_field` padding and says nothing about the value of a `pad[N]` member; no clause tells a receiver to ignore padding. **Zero vectors in the corpus do this** - an independent scan of all 146 found no non-zero reserved pad field - so the three cases in `test_encode.cpp` are constructed, and each is shown to lose padding only: re-decoding the re-encoded bytes gives the same message |
| **A length field disagreeing with its content** | **zero in this corpus** | n/a here, handled anyway | Recomputing is "us right, input wrong". The 88-byte `NXT_CT_FLUSH` message whose length field said 24 was an *extractor* artefact fixed before the corpus was committed - see §7.2; it is not a vector, and scanning all 146 finds no `header.length != byte count` |
| **Order** | 16 of 143 carry OXM TLVs not in ascending `(class, field, has_mask)` | **no divergence** - wire order is replayed | 12 are a Nicira class-`0x0001` field after the basic fields; 4 are `eth_type` before `eth_dst`/`eth_src`. Both legal: see §6.1 and §7.1 |
| **Lossy decode** | 4 nested structures | **was a real defect, now refused** | §7.1 |

### 7.1 The two things the round trip found

**A real decoder defect: an over-long nested `len` silently discarded trailing bytes.** The decoder
bounded each nested structure by its declared length and then never checked the bound was reached,
so an `OFPAT_OUTPUT` declaring `len` 24 had 8 bytes dropped and **two different wire messages
decoded to the same `Message`**. The specification fixes each of these sizes with its own
`OFP_ASSERT` - `ofp_action_output` 16, `ofp_instruction_goto_table` 8,
`ofp_instruction_write_metadata` 24, `ofp_meter_band_drop` 16 - so an over-long length is
malformed. Four sites now refuse it: actions (`OFPBAC_BAD_LEN`), instructions
(`OFPBIC_BAD_LEN`), meter bands (`OFPMMFC_BAD_BAND`) and, already, group buckets and
`PACKET_OUT`'s `actions_len` by action-list exhaustion. `OFPAT_EXPERIMENTER` and
`OFPIT_EXPERIMENTER` are exempt by construction - *"Length is a multiple of 8"* and *"the rest of
the body is experimenter-defined"* (A.2.5) - so their trailing bytes are content and are kept.

This is the error class already refused at the top level ("body left N bytes undecoded") and for
duplicate OXM fields. It was missing inside nested TLVs until `encode(decode(x)) == x` asked for
it, which is the whole argument for the round trip.

The first attempt at the fix **broke every legitimate `OFPAT_SET_FIELD`**: requiring the nested
reader to be exhausted refused them all, because `set_field`'s padding had never been consumed
explicitly - the decoder read the OXM TLV and left the pad bytes sitting in the sub-reader. The
padding is now consumed by the specification's own formula.

**A design defect in `OxmOrder::Canonical`.** The canonical key is
`(class << 16) | (field << 1) | has_mask`, so Nicira class `0x0001` sorts **before** basic class
`0x8000`: canonical order would hoist an extension field above the basic fields it may depend on.
A.2.3.6: *"New match fields defined by members (in member classes or as experimenter fields) may
provide alternate prerequisites to already specified match fields."* A member sets its own
prerequisites and this encoder cannot know them, so `canonical_order_is_safe()` now returns false
for any match containing a non-basic field and `Canonical` falls back to the decoded order. The 12
corpus vectors of exactly that shape - `ryu-0068, 0070, 0072, 0077, 0082, 0085, 0086, 0087, 0092,
0095, 0103, 0104` - are why this was found rather than reasoned about.

For the basic class the claim is proved, not assumed: `test_encode.cpp` carries the specification's
prerequisite relation as 29 edges and asserts every edge points from a lower `oxm_field` number to
a higher one, so ascending field number really is a topological order of it.

### 7.2 A figure corrected

The `NXT_CT_FLUSH` message "whose length field said 24 while the message was 88 bytes" is cited in
this project's notes as an example of an input disagreeing with its own length. It is not one. It
was produced by the *extractor* when bracket-depth counting ran away and swallowed four later
vectors into one - a decode dump's ASCII column reproduces the packet's own bytes, so `0x5b`/`0x5d`
print as bare brackets - and it was fixed before the corpus was committed. **No vector in the
corpus has `header.length != byte count`**, measured over all 146. Divergence class 2 therefore has
zero members here, and the encoder's recomputation is insurance rather than a fix.

## 8. The datapath and the controller channel (#240)

`of_datapath_v13` is an OpenFlow 1.3 switch as a process model of this product, registered through
`openflow::register_models` in `registry/src/all_models.cpp` like the other entry points. The
registry went from 91 names to 92; `sim/docs/node-models.md` section 2a carries that, and D1/D2 did
not move because this is not a reference node model.

### 8.1 The pieces, and why the channel is a class rather than a second model

| file | what it is | needs the kernel |
|---|---|---|
| `pipeline.{hpp,cpp}` | ingress -> lookup -> instructions -> action set -> output | no |
| `channel.{hpp,cpp}` | `StreamFramer`, the 6.3.1 handshake, the 6.3.5 echo and its timeout | no |
| `switch.{hpp,cpp}` | `OfSwitch`: the tables, the ports, what a controller message does | no |
| `datapath.{hpp,cpp}` | `of_datapath_v13` and `OfShared`, over `tcp::TcpApi` | yes |

Only the last needs a kernel, which is why the first three are tested without one. The channel is a
class and not a second process model because an OpenFlow channel has no schedule of its own but the
echo timer: a second module would exist only to be messaged by the first. A second model becomes
necessary when 6.3.4's multiple controllers or 6.3.6's auxiliary connections land, because then
there are several channels per datapath. Neither is in this round.

### 8.2 Four rules the specification fixes that an implementation is likely to get wrong

**Table miss is a DROP, not a packet-in.** 5.4: the table-miss flow entry "does not exist by default
in a flow table", and "If the table-miss flow entry does not exist, by default packets unmatched by
flow entries are dropped (discarded). A switch configuration ... may override this default and
specify another behaviour." OpenFlow 1.0 had a per-table miss configuration whose usual value sent
the packet to the controller, so a 1.0-shaped implementation sends a packet-in where a 1.3 one
drops. `MissBehaviour` is therefore an attribute whose default is `Drop`. A packet-in on a miss
happens because the controller installed a priority-0 match-all entry outputting to
OFPP_CONTROLLER - and then the reason must be OFPR_NO_MATCH and not OFPR_ACTION, which 5.4's last
paragraph and A.4.1 require and which `test_pipeline.cpp` pins in both directions.

**Instruction order is the specification's, not the wire's.** 5.9: "The instructions of the set
execute in the order specified by this above list" - Meter, Apply-Actions, Clear-Actions,
Write-Actions, Write-Metadata, Goto-Table - and "a maximum of one instruction of each type". So the
pipeline sorts by type and never trusts the decoded order, which is the exact opposite of the
encoder's rule in section 6, where replaying the wire order is what makes the round trip byte-exact.
Both are right: the encoder reproduces a message, the pipeline executes a set.

**OFPP_FLOOD and OFPP_ALL differ by exactly one thing.** 4.5: FLOOD is "All physical ports in VLAN,
except input port **and those blocked or link down**"; ALL is "All physical ports except input
port". The blocked/link-down exclusion is the whole difference, so collapsing them loses it.

**A table miss discards the action set; an entry with no goto executes it.** 5.1 draws the
distinction in two adjacent paragraphs, and they are easy to read as one rule:

> "If the matching flow entry does not direct packets to another flow table, pipeline processing
> stops at this table. When pipeline processing stops, the packet is processed with its associated
> action set and usually forwarded (see 5.10)."

> "If a packet does not match a flow entry in a flow table, this is a table miss." ... "If the
> table-miss flow entry does not exist, by default packets unmatched by flow entries are dropped
> (discarded)." (5.4)

So the action set executes when an **entry** stopped the pipeline, not when a **miss** did. It
matters because an entry in table 0 may have written an output into the set before its goto, and
executing that set after a miss in table 1 forwards a packet the specification says to discard.
This pipeline did exactly that until it was read back against 5.1; see section 9.

### 8.3 What is refused by name rather than approximated

A refusal names itself and the packet is not forwarded. The principle is that forwarding a packet
whose headers were supposed to change and did not is worse than not forwarding it, because nothing
downstream can tell.

| refused | why, in the specification's terms |
|---|---|
| `OFPAT_GROUP` | 5.6's group table is not implemented, and 5.10 makes a group action **override** an output action - so ignoring it would forward the packet exactly where the controller said not to |
| `OFPIT_METER` | 5.7's meter table is not implemented, and "the packet may be dropped" as a result of metering, so ignoring it would forward a packet the controller metered away |
| push/pop VLAN, MPLS, PBB | this simulator's packets carry no tag stack to push onto or pop from |
| the four TTL actions | there is no MPLS shim on these packets, and the IPv4 TTL is not an OXM field in 1.3, so the pipeline cannot reach it |
| `OFPAT_OUTPUT` to OFPP_TABLE | 4.5: "can only be used in packet-out messages" - and it **is** implemented there |
| `OFPAT_OUTPUT` to OFPP_NORMAL | 5.1: this is an OpenFlow-only switch, not a hybrid one, so it has no normal L2/L3 pipeline to hand the packet to |
| `OFPFC_MODIFY` | A.3.4.1 preserves a modified entry's counters and duration; delete-then-add would reset them, so it is refused rather than approximated |
| multipart (statistics) | an empty flow-stats reply is indistinguishable from a switch with no flows and would make a controller believe a lie |
| a buffer id | `n_buffers` is 0 and every packet-in says OFP_NO_BUFFER; a switch that reports zero buffers and then accepts a buffer id is lying to its controller |
| groups, meters, roles, auxiliary connections | not implemented; named here rather than silently absent |

Two more that are properties of this product's packet model rather than choices:

* **A packet-in's `data` is not the frame's bytes.** `packet::Packet::to_bytes` "fails with
  not_serializable for ... nested-packet fields", and an `ethernet_v2` frame carrying a datagram is
  exactly that, so a faithful byte image does not exist for most simulated frames. `total_len` is
  the true length and `data` carries the 14-byte ethernet header. In this product the controller is
  inside the simulation, so the simulated packet itself is the accurate path and a byte copy is the
  lossy one.
* **Which OXM fields a packet can be matched on is a property of the simulator, not the
  specification.** `extract_fields` reads in_port, in_phy_port, eth_dst, eth_src, eth_type,
  vlan_vid, vlan_pcp and - from an encapsulated `ip_dgram_v4` - ipv4_src, ipv4_dst, ip_proto,
  ip_dscp and ip_ecn. A flow matching tcp_src or icmpv4_type never matches, because those bytes do
  not exist on a simulated packet; `FlowTable::matches` already refuses a match naming a field the
  packet lacks, so such an entry fails to match rather than matching wrongly.

### 8.4 The logs, through this product's own facility

The four events are traced by name, with no second logging system: the gate is
`op_prg_odb_ltrace_active`, the sink is `op_prg_odb_print_minor`, and the lines come back from
`Network::logs()` tagged with the module and the simulation time, which is what every scenario and
every test in this repository already reads.

| tag | when |
|---|---|
| `of_packet_in:` | every packet-in, with the ingress port, the reason and the table |
| `of_flow_mod:` | every flow-mod: added, deleted with a count, or refused with the reason |
| `of_flow_expired:` | every entry the sweep removes, whether or not the controller is told |
| `of_packet_out:` | every packet-out, including one refused and why |
| `of_pipeline:` | a packet the pipeline refused, naming the action or instruction |
| `of_channel:` | the hello and its negotiated version, each echo, and the loss of contact |
| `of_datapath:` | the configuration at startup, the connection and each reconnection attempt |

These are **counted** in `test_datapath.cpp`, not merely looked for: the end-to-end scenario asserts
exactly 8 `of_packet_in:` lines (four per switch), 2 `of_flow_mod:` and 2 connections. "There is a
packet-in line" and "there is a packet-in line per packet-in" are different claims and only the
second is worth making.

One qualification, and it belongs to the product rather than to this module: the label gate
`op_prg_odb_ltrace_active` returned an unconditional `false` when this was written, so a scenario
could not turn a label on. **Closed by #256** -- it now answers from `Network`'s label registry
behind a debug-mode flag. This model gates on its own `OpenFlow Parameters.Trace` attribute **as
well as** the label, which is why its tracing kept working throughout; both routes are live and the
pair is kept. See section 9.

### 8.5 Determinism, and the two races that writing this found

Two switches reaching one controller in the same simulated picosecond resolve identically whatever
the partitioning. What makes that true:

1. **Every container is ordered.** `std::map` throughout; zero `unordered_map` and zero `std::hash`
   in the module. The action set is keyed by (5.10 rank, action type, set-field field key), so a
   duplicate collides exactly as the specification says and iteration is in the specification's
   order regardless of arrival.
2. **Xids come from a per-switch counter.** An address-derived or globally-counted xid would make
   the controller's view of which switch spoke first depend on the partitioning.
3. **No clock but the simulation's.** Every function in `channel.hpp` and `pipeline.hpp` takes
   `now` from its caller, so the channel cannot observe anything the simulation did not give it.

`test_datapath.cpp` runs the two-switch scenario at 1, 2 and 3 partitions by 1, 2, 4 and 8 threads -
twelve configurations - and compares the bytes the controller received from each switch in order,
every frame that left a port with its time, and all thirty counters. Writing that test found two
real races, both fixed:

* **`OfShared::switch_for` mutated a shared `std::map` from two partitions.** Each datapath creates
  its own switch in its own initialisation, and two partitions run those on two threads. Now guarded
  by a mutex. Determinism was never at risk - the map is keyed by node id and ordered, so the
  insertion order is not observable - but a race is a race whether or not it is observable today.
* **The test's own egress log was one vector appended from two partitions.** That is both a data
  race and a recorded order that depends on the interleaving, and it is what made the first run fail
  at three partitions with the right eight frames in the wrong order. The interleaving of two
  independent modules across partitions is not something the simulation defines; each switch's own
  sequence and times are. Each endpoint now records its own and the outcome concatenates in switch
  order, which is the shape `arp/tests/test_determinism.cpp` already used.

## 9. What writing #240 found, inside this module and out

Five things, all measured here on 2026-12-21. Three belong to the product rather than to OpenFlow,
and the first two of those are reported rather than fixed, because `sim/modules/process/` and
`sim/modules/tcp/` are not this round's to change. The last two are defects of our own, and both
were found by reading rather than by a test going red - which is the honest way to say that the
tests we had could not have caught them.

**1. `op_prg_odb_ltrace_active` was `return false`, unconditionally. FIXED by #256 (issue #256).**
`process/src/kp.cpp:1457`, with `op_prg_odb_trace_active()` beside it the same. The product's trace
*sink* worked - `op_prg_odb_print_minor` tags the line with (module, time) and puts it in
`Network::logs()` - but the *gate* could not be opened, so a model that gated tracing on a label
emitted nothing and there was no way to turn one on. This model gates on its own
`OpenFlow Parameters.Trace` attribute as well and keeps the label check beside it, so no second
logging system was built and its tracing never went quiet.

Two corrections to this entry, both measured when #256 counted the blast radius before fixing it.
The list "arp, rip, eigrp, mpls and isis among them" had **the wrong two entries**: ISIS makes no
call to the gate at all - its `Trace` enum only names labels (`isis/src/id.cpp:225-230`) - and OSPF
carries its own tag set (`ospf/log.hpp`), so neither was ever affected, while **multicast** was and
is not named. The measured radius was **33 emission sites across five modules** (eigrp 17, rip 6,
mpls 6, arp 3, multicast 1). And there was a **second gate behind this one**: `op_sim_debug()` was
also an unconditional `return false` (`kp.cpp:1273`), which is what `eigrp/src/processes.cpp:241`
assigns to `mm.debug_mode`, so 12 of eigrp's 17 sites would have stayed dark even with the label
gate fixed. #256 wired both.

**2. `tcp_manager_v3` allows one listener per port, so a single-port multi-client server is not
expressible.** `advance_next_port` sets `next_port = local_port + 1` for any port at or above the
ephemeral base, so opening a listener on 6653 moves `next_port` to 6654; the next open of 6653 then
satisfies `local_port > kEphemeralPortBase && local_port < next_port` and is refused with "local
port 6653 is held by another connection" (`manager.cpp:479-482`). A real OpenFlow controller listens
once on 6653 and accepts every switch there. The test fixture gives each switch its own port
instead, which changes nothing about what is measured - two switches still reach one controller
process at the same instant.

**3. A command issued in a module's begsim invocation is swallowed.** `tcp_manager_v3` leaves its
`init` state on the first interrupt it receives after begsim, and that transition **consumes** the
interrupt - so an OPEN issued at the first instant of the run is answered with conn_id 0. Which
module is created first then decides whether a connection ever happens. `OfDatapath::try_connect`
answers this by retrying on a configured interval, which is also what a real switch does and what
6.3.2 assumes when it says "Upon connecting to a controller again, the existing flow entries
remain". Relatedly, `TcpApi::attach()` must be retried for the same reason: it discovers the node's
TCP module through the process registry, and TCP registers itself in its own begsim.

**4. A defect of our own, found by naming the error codes.** `err_symbol` had no name table for
`OFPET_FLOW_MOD_FAILED`, so it printed `OFPET_FLOW_MOD_FAILED/1` and a test asserted that string.
Adding the table showed the 1 was wrong: the decoder refused an unknown flow-mod command with code
1, `OFPFMFC_TABLE_FULL`, under a comment calling 1 `OFPFMFC_UNKNOWN` - which is 0. Three different
things in one line, and none of them visible while the code was printed as a number. It is now
`OFPFMFC_BAD_COMMAND` (6), whose own comment in A.4.4 is "Unsupported or unknown command".

**5. A second defect of our own, found by reading the code back against 5.1.** The pipeline executed
the accumulated action set after a table miss, so a packet whose table-0 entry had written
`output:2` into the set and then gone to table 1 was forwarded out port 2 when table 1 matched
nothing - a packet 5.4 says to discard. Nothing in the corpus or the single-table tests could see
it, because it needs two tables and a write-actions before the goto. `test_pipeline.cpp` now pins
both halves of the distinction, so a pipeline that simply never executes an inherited set fails too.

## 10. Not in this round

No controller logic - no learning switch and no routing; the owner may want Ryu's own code imported
for it. No group table, no meter table, no multipart statistics, no auxiliary connections, no role
other than OFPCR_ROLE_EQUAL, and no device in the node library. Those are named here so the absence
is a decision on the record rather than a gap.

One thing that is **not** an openflow problem and must not be read as one: `of_datapath_v13` is
registered in `netlab::process::ProcessModelRegistry` and lands listed but not `runnable`, exactly
where all 88 other models land. That is the product-wide position settled in PR #231, not something
this module introduces.
