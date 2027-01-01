# `atm` — ATM: cells, AAL5, switching, traffic management

Library `netlab_atm`, namespace `netlab::atm`, module `sim/modules/atm`.

> **The reference's source was read against this module on 2026-12-18**, the day the
> clean-room rule was lifted, and it produced eleven recorded disagreements: A1-A11 and V3 in
> [`reference-findings.md`](reference-findings.md). That register is machine-checked and can
> only shrink. Anything there not marked VERIFIED is one reading's claim -- read both cited
> sides before acting on it.

The ATM layer and the pieces around it: the 53-octet cell, AAL5 segmentation and reassembly,
VPI/VCI translation through a switch fabric, per-VC queueing with the five service categories,
GCRA policing against a traffic contract, the two process models that make all of it run on
`netlab::process`, a node builder, IP over ATM, and a text scenario format.

Nothing here is copied from OPNET sources, headers, model files or documentation. What is
reproduced deliberately is the vocabulary — statistic names, attribute names, constants and the
shape of the arithmetic — because a results comparison against the reference is meaningless
without it.

**Clean-room check run on this module.** Every string literal of twenty characters or more in
`src/`, `include/`, `tests/` and this document was searched for verbatim in the reference
install's `atm/`, `lane/`, `pnni/` and `include/` trees (11,199,230 bytes scanned), and an
8-gram comparison was run over all of the module's code, comments and this document against the
same trees. Of 271 long literals, 27 occur in the reference: 25 are statistic names, one is
the substring `Cell Delay Variation` of those names, and one is the `Packet Interarrival Time`
attribute of the `process` module's textbook source. All 54 8-gram hits are runs of words inside
the per-class statistic-name tables. There is no prose, code or comment overlap, and no OPNET
text, code or file is in the repository. The check was run from a scratch script, not committed;
the paragraph above is enough to reproduce it.

UNREPRODUCIBLE (2026-12-10, `02c56b2c`): the check ran from a scratch script that was not committed;
`sim/tools/opnet/cleanroom_scan.py` is the committed scanner and is not what produced these counts.

A review re-ran the same check independently, over the same four trees, before it changed
anything: it counted the long literals slightly differently (334 against 271, a different
threshold for what counts as one string) and reached the same conclusion — every hit is a
statistic name or the `Packet Interarrival Time` attribute, and nothing else overlaps. It then
re-checked its own additions: the literals, identifiers and comments this review added appear
nowhere in the install. The counts above are the builder's and were not re-measured after those
additions, so read them as the shape of the result rather than as a current census.

UNREPRODUCIBLE (2026-12-11, `8876226c`): the same uncommitted scratch check, at a different
threshold.

## 1. What is here, and what runs

| Piece | Header | What it is |
|---|---|---|
| cell and PDU formats | `formats.hpp` | `atm_cell`, `atm_aal5_cpcs_pdu`, `atm_rm_cell` as `netlab::packet` formats |
| constants and enums | `types.hpp` | cell geometry, PT encoding, service categories, traffic descriptor |
| CRC-32 | `crc32.hpp` | the reflected 0xEDB88320 CRC used by the AAL5 trailer |
| AAL5 | `aal5.hpp` | padding arithmetic, PDU build, segmentation, reassembly |
| policing | `gcra.hpp` | the leaky bucket, the UPC schemes, `Policer` |
| connection table | `conntable.hpp` | VP and VC cross-connects, lookup, translation |
| queueing | `queueing.hpp` | per-VC queues, category scheduling, EPD/PPD, EFCI |
| statistics | `stats.hpp` | the reference's statistic names, CLR counters, delay accumulators |
| switch fabric | `switch.hpp` | `AtmSwitch`: lookup, policing, translation, queueing in one testable class |
| process models | `processes.hpp` | `atm_switch` and `atm_uni` as FSM process models |
| builder | `builder.hpp` | `AtmBuilder`: switches, hosts, links, cross-connects, whole PVCs |
| scenario file | `scenario.hpp` | the text format of section 12 |

Two of them are process models and run on `netlab::process` as FSM data tables whose executives
and conditions are bound by name:

| Process model | Role |
|---|---|
| `atm_switch` (`AtmSwitchProcess`) | the switch: one `AtmSwitch` fabric, one queue processor and transmitter per port, on the reference's cell-slot grid |
| `atm_uni` (`AtmUniProcess`) | the ATM-attached host's AAL5 entity and line port |

Everything else is a plain class, callable and testable without a simulation. That split is
deliberate: the cell arithmetic, the padding, the GCRA knife edge and the scheduler are all
pinned by unit tests that need no event loop, and the two process models contain only the wiring.

## 2. The cell

`atm_cell` declares the real header fields, summing to the 40 bits of the five-octet header:

| Field | Bits |
|---|---|
| `gfc` | 4 |
| `vpi` | 8 |
| `vci` | 16 |
| `pt` | 3 |
| `clp` | 1 |
| `hec` | 8 |

and then four modelling fields `port`, `input_vpi`, `input_vci`, `input_port`, declared with
zero bits so they carry a value and add nothing to the size, and a `payload` field of kind
`packet` holding the CPCS-PDU the cell is a piece of.

A cell is always exactly **424 bits**. `make_cell` calls `set_abstract_size(kCellBits)`, so the
figure does not change when the payload field is set. The five-octet header **is** counted in
link load: a port that sends one cell writes 424 bits, not 384. (Fact F1: the reference writes
424.0 to its cloud bits-received and bits-forwarded statistics per cell, and defines its cell
size as 53\*8 and its cell data size as 48\*8.)

The reference carries its header as one 40-bit structure field, with the HEC modelled as an
information element, and carries the same four non-standard modelling members (F2). We declare
the fields separately because this packet module has no structure field, and the sum is the same.

Carrying the whole CPCS-PDU handle in every cell is free: `netlab::packet::Packet` is
copy-on-write, so the twenty-two cells of a 1020-octet datagram share one PDU body.

## 3. Types and constants

`types.hpp` holds the geometry (`kCellBits = 424`, `kCellPayloadBits = 384`, `kCellOctets = 53`,
`kAal5TrailerOctets = 8`, `kAal5MaxSduOctets = 65535`), the VPI/VCI widths and the reserved VCIs
(0 unassigned, 1 meta-signalling, 5 signalling, 16 ILMI, 32 the first user VCI), `Clp`
(`High = 0`, `Low = 1`), the standard three-bit payload-type encoding with the predicates
`pt_is_user`, `pt_is_last`, `pt_is_congested` and `pt_set_efci`, the five service categories in
the reference's order (CBR, rt-VBR, nrt-VBR, ABR, UBR) and `TrafficDescriptor`.

**A deliberate difference.** The reference's payload-type values exceed the declared three-bit
field: it uses 9, 17 and 33 for the start, continuation and end of a packet and masks them with
`& 1` and `& 57` (F6). We use the standard three-bit encoding instead, where the AUU bit is bit
0 and EFCI is bit 1, because the field is three bits wide and a value of 33 does not fit in it.
Everything observable is the same: the last cell of a PDU is the one with the AUU bit set.

## 4. AAL5

### 4.1 The padding arithmetic

```
pdu_data_octets = sdu_octets + 8
pdu_octets      = pdu_data_octets % 48 == 0 ? pdu_data_octets
                                            : (pdu_data_octets / 48 + 1) * 48
cells           = pdu_octets / 48
```

This is the reference's arithmetic exactly (F5), and it is the one piece of the module most
worth getting right, so it is tested against a hand-computed table:

| SDU octets | PDU octets | Pad octets | Cells |
|---|---|---|---|
| 0 | 48 | 40 | 1 |
| 1 | 48 | 39 | 1 |
| 39 | 48 | 1 | 1 |
| 40 | 48 | 0 | 1 |
| 41 | 96 | 47 | 2 |
| 47 | 96 | 41 | 2 |
| 48 | 96 | 40 | 2 |
| 49 | 96 | 39 | 2 |
| 88 | 96 | 0 | 2 |
| 89 | 144 | 47 | 3 |
| 96 | 144 | 40 | 3 |
| 136 | 144 | 0 | 3 |
| 1020 | 1056 | 28 | 22 |
| 1500 | 1536 | 28 | 32 |

and the invariants are then checked for every length from 0 to 200. An SDU of 65536 octets or
more is refused.

Note the shape of it: forty octets of SDU still cost one cell, and forty-one cost two, because
the eight-octet trailer has to go somewhere.

### 4.2 Trailer, segmentation and reassembly

`atm_aal5_cpcs_pdu` has `payload` (packet), `UU` (8), `CPI` (8), `Length` (16) and `CRC` (32) —
the same five fields the reference's format has (F7).

**The reference's AAL5 writes only `payload`, `UU` and the total size.** `CPI`, `Length` and
`CRC` are never written and never checked; its AAL3/4 does set CPI and Length. So the reference's
AAL5 performs no length check and no CRC check. We write all five and check the length, because
without a length check there is no way to notice a lost cell at all, and noticing lost cells is
the whole reason to simulate a congested ATM cloud. This is a deliberate improvement on the
reference, and it is listed as such in the open items.

Loss detection uses the genuine AAL5 length check and nothing else — no hidden sequence number,
no cell counter:

```
8 + length <= 48 * cells_received < 8 + length + 48
```

Losing any number of cells shifts the run out of that 48-octet window. The consequence is the
real one: losing the AUU cell of a PDU destroys the following PDU as well, because the two runs
merge. A test asserts exactly that, including the five-cell merged run it produces. Losing the
only cell of a one-cell PDU costs nothing else.

An SDU over `kAal5MaxSduOctets` = 65535 octets cannot be carried at all, the Length field being
16 bits wide, so the AAL drops it. It is **counted** - `sdus_oversized()` - because the first
version of this module returned without counting anything, and a jumbo datagram that disappears
with no counter is how a scenario comes to show throughput that quietly went missing. A test
pins the ceiling from both sides: 65536 octets is dropped and counted three times over, 65535 is
carried in 1366 cells.

### 4.3 The CRC

`crc32.hpp` is the reflected table CRC-32 with polynomial 0xEDB88320, table built at compile
time, checked against the published value 0xCBF43926 for the nine ASCII characters `123456789`.

The CRC is computed over `sdu_bytes || zeros(pad) || UU || CPI || length_hi || length_lo`, and
only when the SDU actually serialises — that is, when `Packet::to_bytes()` succeeds. A packet
whose size is abstract has no bytes to sum, so the field stays zero and `aal5_crc_ok` returns
`nullopt` rather than a false verdict. Both cases are tested: a real-octet SDU whose payload is
corrupted comes back `CrcError`, and an abstract SDU carries no CRC and no claim about one.

### 4.4 The reassembly timer

There **is** a reassembly timer, and it is **600 seconds** (F8): the reference creates its
reassembly buffer with a timed flush and auto-flush at 600.0. That is three orders of magnitude
longer than any sensible cell transfer delay, so in practice it never fires in a shipped
scenario; it is a last-resort garbage collector, not a protocol timer. We reproduce the value as
the default and make it configurable. The partial run is discarded *before* the new cell joins
it, so a cell arriving after a long idle period starts a fresh PDU rather than being absorbed
into a stale one.

It is an **idle check, not a scheduled timer**, and the difference is worth stating: the
reference arms a real timer and the buffer is emptied 600 seconds after its last activity whether
or not another cell ever arrives, while here the stale run is noticed by the next cell on that
connection. A connection that goes silent with a partial PDU therefore keeps those cells to the
end of the run and never increments `timeouts()`, and one whose next cell comes at T+900 records
the timeout at T+900 rather than at T+600. Nothing delivered or dropped changes - a partial run
is discarded either way and its cells were never going anywhere - but the timeout counter
under-reports, and so does any reading of how much the reassembler is holding. Arming a real
self-interrupt per connection would fix it and was left out of this branch. Open item 26.

## 5. Switching

`ConnTable` holds VP and VC cross-connects in two maps over an insertion-ordered vector, so
iteration is deterministic. **A VP entry wins over a VC entry on the same port and VPI**, which is
the order the reference forwards in: `ams_atm_trans_cell_forward` tests the VP descriptor's
`vp_switched` flag at `ams_atm_trans_v3.pr.c:431` and reaches the VC arm at `:463` only when that
is false. The one exception is the control channel, VPI 0 with VCI 5 or 6, where a VC entry wins,
because the reference recognises exactly those two by hand (`include/ams_atm_interfaces_v3.h:71-73`)
and diverts the cell to its control-cell state before either descriptor is read. This document
recorded the opposite rule, VC over VP, as deliberate until 2026-12-20; the reason it gave was not
the reference's and the rule was finding A5.

Translation (F11):

* **VC switching** rewrites both VPI and VCI.
* **VP switching** rewrites only the VPI and passes every VCI inside the path untouched.

In both cases `input_port`, `input_vpi` and `input_vci` are recorded before the overwrite.

**A cell on a VC the switch does not know is destroyed, and the loss is charged to no service
class** (F3). This is the fact most worth stating plainly, because it looks like a bug: the
reference deliberately does not update any cell-loss-ratio statistic for such a cell, on the
grounds that it cannot know which class the cell would have belonged to. A cell on a connection
that has been released is dropped by a separate path with a separate counter. Both are tested,
including the assertion that every class's offered and discarded counts stay at zero.

Lookup delay is configurable per switch as `vc_lookup` and `vp_lookup`, the VP lookup being the
cheaper of the two (F16). A lookup that fails is charged the VC lookup, because that is the
lookup that was performed. **Both default to the reference's declared defaults, 1e-10 s for a VC
and 1e-11 s for a VP** (`atm/ams_atm_layer_v3.pr.m`, decoded into
`refport/src/ref_prm_defaults.inc`). Until 2026-12-23 both defaulted to zero, which put every cell
on its output queue 100 ps before the reference's (finding K94 (c), closed).

**And it is charged as a delay, not only reported.** The reference hands a looked-up cell on to
its switching module with exactly that delay, so `atm_switch` holds the cell for it before it can
reach an output queue: a new forced state `lookup`, one self interrupt per cell, drained
first-in-first-out, and the held time is part of the latency the switch reports for that cell.
With both delays set to zero no extra event is created and the cell is handled on arrival. A review of the first version of this module found the two attributes parsed, stored and
reported by `lookup_delay()` but never charged to anything, so a switch configured with a 6 µs VC
lookup added exactly nothing to the cell transfer delay; the end-to-end test now measures the
difference between two runs of the same scenario and requires it to be the delay, once per hop.

## 6. Policing

### 6.1 The buckets

GCRA as the reference computes it (F9):

* PCR bucket: increment `T = 1/PCR`, limit `CDVT`.
* SCR bucket: increment `1/SCR`, limit `BT = (MBS - 1) * (1/SCR - 1/PCR)`.

Note the second one: the reference's SCR limit is **BT alone**, where ATM Forum TM 4.0 writes
`BT + CDVT`. We reproduce the reference's form and make the other available, because the
difference is a real one — at MBS 5 and PCR 1000 the reference's limit is 0.081 s and TM 4.0's
is 0.082 s, and a source sitting exactly on the edge is treated differently by the two. `BT` is
clamped at zero so that an SCR above the PCR cannot produce a negative limit.

A CLP=0 cell advances both the CLP=0 bucket and the aggregate bucket; a CLP=1 cell advances only
the aggregate.

**How it advances both is the part that is easy to get wrong.** The conformance decision for a
CLP=0 cell is taken against the CLP=0 bucket *alone*, and then both buckets are set to
`max(X_1, 0) + their own increment` with `LCT = t`, using that one `X_1`. The aggregate bucket is
not tested and does not derive an `X_1` of its own, so an aggregate bucket that would itself have
called the cell non-conforming is still advanced and its last-conformance time still moves. The
first version of this module tested and committed each bucket separately, which is the same thing
only while PCR0 equals PCR; a review found it, and a CBR0 trace with PCR0 ten times the PCR now
pins the difference (the cell the reference discards was being accepted).

### 6.2 The schemes

Nine UPC schemes (F10), with four parameter sets — rt-VBR and nrt-VBR share one — and three
actions per bucket (`None`, `Tag`, `Discard`). Tagging sets CLP to 1 and forwards the cell; it
is not loss, and a test asserts that the class's cell loss ratio stays at zero while six of ten
cells are tagged. The configuration switch has the reference's five values, where `Default`
means on at a UNI and off for a PVC.

### 6.3 The strict comparison, measured

The reference's conformance test is

```
X_1 = X - (t - LCT)
if      (X_1 < 0.0)    conforming, X = Increment,       LCT = t
else if (X_1 < Limit)  conforming, X = X_1 + Increment, LCT = t
else                   non-conforming, state unchanged
```

The second comparison is **strict**. The standard's test is `non-conforming iff X_1 > L`, which
accepts the boundary. The difference is not academic, and these numbers were produced by
computing the traces rather than predicting them:

* A source paced at **exactly** the PCR with CDVT = 0 has `X_1 == 0` at every cell, so the
  reference rejects **every second cell**: the trace is `ADADADAD` where the standard's test
  gives `AAAAAAAA`.
* A cell arriving at the very instant the bucket was armed, with CDVT = 0, is rejected.
* At twice the contract rate with CDVT = 0 the pattern is period-3 — accept, reject, reject —
  so the policer passes about two thirds of the PCR, not the PCR.
* With MBS = 5 and arrivals paced at exactly the PCR, `X_1` lands exactly on the SCR limit at
  cell MBS-1, so the reference admits one conforming cell fewer than TM 4.0's MBS.

`LeakyBucket` and `Policer` therefore take an `inclusive_limit` flag, defaulting to `false`
(the reference's behaviour). One test section pins the difference deliberately; every other
policing test keeps a margin well clear of the limit, because a test that sits on a knife edge
measures the knife, not the model.

This also explains why the knife edge never bites in a shipped scenario: the reference's IP
interface defaults its CDV tolerance to **1.0 second** (F18), which is enormous compared with
any cell time.

## 7. Queueing

One queue per VC on each port. The VCs inside one service category are served round robin, or
weighted round robin when the port is configured for it, and the five categories themselves are
served by the port's `Queuing Scheme` — **finding A1, closed 2026-12-20**:

* `Round Robin`, the declared default, and `Weighted Round Robin` **rotate** across the
  categories, so a backlogged category does not starve the ones below it;
* `Priority Queuing` serves them strictly, ordered by configured class weight, highest first.

This is the reference's own arrangement and its own default: it builds one queue per class under
the port's mother pool and sets `processing_scheme = OmsC_Qm_RR_Queuing` when the port has no
configuration entry (`ams_tm_support.ex.c:449`), overridden by the port's `Queuing Scheme`
attribute (`:496`); a priority array is built only under `OmsC_Qm_Priority_Queuing` (`:720-728`)
and is ordered by the queue's configured `Weight` (`ams_qm_support.ex.c:212-218`), not by service
category. **F12 is wrong — corrected 2026-12-18**: the fatal-error function
`ams_atm_sw_port_buffer_priority_error` is inside `#if 0 ... #endif` in
`ams_atm_sw_v3.pr.c:958-976`, its prototype is commented out at line 192 and it has no live
caller, so Priority Queuing is a supported scheme. Until A1 closed, this port applied strict
priority by service category *unconditionally*, which is neither the reference's default nor its
PQ; open item 31's premise rested on F12 and fell with it.

The shipped class weights are all equal, because the reference's own are in a binary `.nd.m` this
project has not decoded. Equal weights land on the reference's own tie-break — `>=` scanning
upward, so the **last** queue holding the maximum wins (`ams_qm_support.ex.c:262-268`) — which
here is UBR. A port that selects Priority Queuing and wants an order therefore has to say what it
is.

What the default costs a CBR VC, measured in the end-to-end test: with a 4 Mbit/s egress port
(9434 cells/s), a 1000 cell/s CBR flow and a 16000 cell/s UBR flow sharing it for one second,

* the CBR class still loses **nothing** — cell loss ratio exactly 0 — while the UBR class loses
  more than 30% of its cells. A CBR flow offering far less than its share of a turn gets a turn
  whenever it has a cell;
* the worst CBR cell delay is **626.7 µs**, against a floor of 308.7 µs: three slow slots over the
  floor, which are the cell already in the server, the UBR cell that takes the turn between the
  PDU's two cells, and the PDU's own first cell. Under Priority Queuing with CBR given the top
  class weight, the same scenario gives **520.7 µs** — two slow slots, the bound this port used to
  have unconditionally;
* the worst UBR cell delay is **237.6 ms**, more than 100 times the CBR worst case — about what a
  2000-cell buffer draining at 106 µs a cell should cost, 212 ms, plus the wait on the host's own
  line;
* the CBR delay deviation is under two cell times; the UBR deviation is more than fifty times
  larger.

Three unit tests make the ordering claim without a simulation: with two backlogged categories the
default alternates exactly (five of each in the first ten cells, not ten of one), Priority Queuing
drains the top-weighted category first and reverses when the weights reverse, and equal weights
land on the reference's tie-break.

All figures: Debug build, ASan+UBSan, GCC 15, `netlab_atm_tests` at c8e67d0a plus this change.

Discard: four thresholds (CLP0/CLP1 × EPD/PPD) as the reference has them (F13). They are
**nested**, which is how the reference declares them and, since finding A2 was closed, how this
port composes them: only CLP0PPD is a percentage of the queue size, CLP1EPD is a percentage of
CLP0PPD, and CLP0EPD and CLP1PPD are percentages of the bands between them measured up from
CLP1EPD (`ams_tm_support.ex.c:1095-1098`, stored at `:1216-1219`). The nesting is not a unit
curiosity: for *any* four percentages in [0, 100] it guarantees

    CLP1EPD <= CLP1PPD <= CLP0EPD <= CLP0PPD

so a CLP=1 PDU is given up before a CLP=0 one and, inside each CLP, the whole-PDU discard starts
before the mid-PDU one. Read instead as four independent fractions of the buffer, which is what
this port did until A2 closed, the shipped numbers invert the middle pair — a fresh CLP=0 PDU was
given up at 90 % while a damaged CLP=1 PDU's tail was still accepted until 95 %. The declared
percentages are unchanged (100 / 80 / 90 / 95); composed, they are 1.000, 0.800, 0.980 and 0.971
of the buffer.

What is still **not** the same as the reference is the quantity the composed thresholds are
compared against: ours are fractions of the port's whole cell capacity and a cell is discarded
when the occupancy is at or above the threshold; the reference's are absolute cell counts compared
*strictly greater than* against the occupancy of **that VC's own queue**. On a port carrying one
VC the two differ only on the knife edge; on a port carrying ten, the reference lets each VC fill
its own queue to the threshold while ours gives up as soon as the port as a whole is that full.
See open item 22, which is now that half alone. Early packet
discard activates only at the first cell of a PDU and then discards every cell of it including
the AUU cell; partial packet discard keeps the AUU cell so the receiver still sees where the PDU
ended. Both states, and the "a PDU is in progress" flag, clear together on the AUU cell —
getting that wrong turns one congested instant into a permanently broken VC, which is exactly
the bug the tests caught. A management cell (OAM, RM) is never marked, never subject to a
threshold and never touches the PDU state; only a full buffer stops it.

EFCI is set on **departure**, not on arrival (finding A3, closed). When a cell is taken off its
VC's queue for transmission, the number of cells still waiting behind it on that same VC is
compared with the EFCI threshold in cells, *strictly greater than*; if it is over, the departing
cell's EFCI bit is set. A management cell is skipped. That is the reference's arrangement on all
three counts: its only two marking call sites are inside the switch's transmit path
(`ams_atm_sw_v3.pr.c:2527` and `:3087`, reached from `:5046` and `:5087`), the cell has already
been taken out of the buffer by then, and the quantity is that queue's absolute cell count
(`ams_qm_support.ex.c:421-432`) compared with `>` (`ams_tm_support.ex.c:1845`). This port used to
mark on arrival, against the whole port's occupancy fraction, with `>=`; on a port carrying
several VCs that marked cells of a VC that was not itself backed up at all. The threshold is
still derived from the port's cell capacity rather than from a per-queue size, which is the unit
half of open item 22.

## 8. The process models

### 8.1 `atm_switch`

States `init` (forced), `idle`, `arrival` (forced), `lookup` (forced), `dequeue` (forced),
`transmit` (forced). `init` reads the `SwitchSetup` installed for this module, adds the ports and
cross-connects, and registers the cell latency and the per-class cell loss ratios; the ten queue
statistics are registered later, one queue at a time (section 9.3). `lookup` is where a cell waits
out its VP/VC lookup delay, by default the reference's 1e-10 s for a VC-switched cell and 1e-11 s
for a VP-switched one.

**Each port sends on the reference's cell-slot grid (finding K94, closed 2026-12-23).** A port is
the reference's queue processor in front of a point-to-point transmitter. A cell that joins the
queue of an idle processor is taken at once, and handed to the transmitter at the next whole cell
time counted from the previous departure (`ams_qm_dequeue_time_get`,
`atm/ams_qm_support.ex.c:594-651`; `ams_atm_sw_extract_and_send_immediate`,
`atm/ams_atm_sw_v3.pr.c:5002-5050`). Each dequeue schedules the next at its own service
completion, one cell time later, which becomes the previous departure
(`ams_atm_sw_cell_dequeue_schedule`, `:3176-3236`); a cell queued before it leaves at it, and an
empty queue makes the processor idle (`utilities/oms/oms_qm.ex.c:3437-3459`, `:1211-1216`). The
slot arithmetic is the reference's, in double seconds counted from t = 0, so a port's departures
fall on whole multiples of its cell time and do not accumulate the kernel's picosecond rounding of
2726337 ps a cell; the transmitter then clocks the cell out in that rounded cell time, as it does
for the reference's own switch run through this kernel. Until 2026-12-23 a port took a cell the
moment it was free and the cell left one rounded cell time later.

So a hop costs the lookup, the wait for the next slot, one cell serialisation and the link's
propagation delay. Measured over a three-switch PVC at OC-3 with 100 µs links and the default
lookup: the smallest cell delay is 412.706 µs and the largest 418.107 µs, where the bare
journey, 4 × 100 µs + 4 × 2.726 µs, is 410.905 µs, and every cell's delay is the one the slot grid
predicts for it to 5 ns. With `vc_lookup` at 6 µs the smallest rises by 16.770 µs and not by
3 × 6 µs, because the slot wait each cell then has is different (both were 410.905 µs and exactly
18 µs more before the grid, with no lookup by default).

**The fabric delay (A7).** On top of whichever lookup delay applies, the reference charges every
cell `1 / Switching Speed` seconds, the switching speed being an attribute in cells per second
whose shipped value is the reference's `AMSC_UNSPECIFIED` (-1), which it turns into a delay of
zero (`ams_atm_sw_configure`, `ams_atm_sw_v3.pr.c:1286-1310`; charged per cell at `:5877-5886`,
where a zero fabric delay skips the extra event entirely). So a default switch charges nothing
and agreed with ours before the attribute existed; a configured one did not. `SwitchDelays` now
carries it and `switch_delay()` is the whole time a cell is held. Measured on the same
three-switch scenario the lookup-delay figures above come from, with `Switching Speed` at
250 000 cells/s and no lookup delay at all: the floor rises by exactly 12 µs, which is 3 × 4 µs,
the delay once per switch and nothing else (Debug build, ASan+UBSan, GCC 15, 2026-12-20). On the
slot grid and over the default lookup it rises by 14.712 µs, each cell's delay again the one the
grid predicts (Debug build, ASan+UBSan, GCC 15.2, 2026-12-23, branch `sim/atm-k94-k95`).

`arrive` does, in order: bounds and format check; count received, 424 bits; resolve the
connection (unknown or released → drop, no CLR change); count the cell as offered to its class;
police it if it is a user cell **and the connection forwards**; translate; and then either hand
it up, if the connection terminates here, or enqueue it on the output port.

**Policing is on the forwarding path only (finding A8, closed 2026-12-19).** The reference's
transport process guards its whole UPC block — EPD/PPD discard, the choice of policer by service
category, and its single call to the conformance function — behind one condition requiring the
VP to be VP-switched or the VC's forward flag to be set, *and* the payload type to be data
(`ams_atm_trans_v3.pr.c:1087-1089`, the call at `:1144`). A cell whose connection ends at this
node takes the other branch of the forwarding helper (`:516-529`) and is handed to the ATM Layer
module with no conformance test at all; the conformance function has exactly one caller, so
there is nowhere else it could be policed from. Until this was fixed, the sentence above read
"police it if it is a user cell" without qualification, and it was accurate: we assessed a
terminating connection's cells against its contract and discarded or tagged them. The payload
half of the reference's guard was already in place as `pt_is_user`; the forwarding half was not.

### 8.2 `atm_uni`

States `init`, `idle`, `segment`, `reassemble`, `transmit`, `send_segment`. Downwards it builds
the CPCS-PDU and segments it; upwards it measures the cell transfer delay from the cell's creation
time, finds the reassembly context for the VC, and on delivery measures the AAL5 delay from the
SDU's creation time and sends the SDU up.

**The SAR paces the cells — finding A6, closed 2026-12-20.** The segments of a PDU do not reach
the port together. One is released every `seg_delay` seconds, and the clock they are released
against is carried across PDU boundaries and clamped up to the current time on every touch, so a
source offering faster than the contract rate queues up inside the AAL instead of bursting at line
rate. `seg_delay` is `1 / Segmentation Rate` when that attribute is positive and `1 / PCR`
otherwise, which is `ams_aal5_conn_v3.pr.c:687-718`; the release itself is
`ams_aal5_conn_cpcs_pdu_send` (`:234-237`, `:295`, `:307`, `:311`) and
`ams_aal5_conn_send_atm_payload` (`:401-433`), which hands over exactly **one** segment per
interrupt and re-arms while its list is not empty. The timer is per connection -- the reference has
one AAL connection process per VC, each with its own `segmentation_time`, and we have one module
per host, so the connection index rides in the interrupt code (`kSegmentReady + index`, at most
256 connections on one host).

*One deviation, deliberate.* The reference floors a non-positive PCR at `AMSC_AAL5_PCR_MINIMUM`,
100 segments per second (`:40`, `:709-710`). It can only reach that floor with a traffic contract
whose PCR is unset, because a *missing* contract is a fatal error there (`:675-679`) — so the
floor is a guard on a declared rate, not a default for an undeclared one. This module has no
signalling and a connection may legitimately carry `TrafficDescriptor{}`, which is the state the
reference cannot represent; such a connection is **not paced at all** rather than throttled to 100
cells/s. Any connection that declares a PCR is paced by it.

*And one inconsistency in the reference, resolved towards its arithmetic.* Its comment at
`:685-686` says the PCR is in bits/s and the SAR rate in segments per second. `1 / pcr` is a time
per segment only if `pcr` is in segments per second, and a floor of 100 is far too small for a bit
rate. The arithmetic is what is reproduced.

*What this costs a scenario that wants to exercise UPC:* with the SAR paced by the connection's own
PCR, a source cannot violate its own traffic contract, so the network-side policer never fires.
`Segmentation Rate` is the reference's own knob for taking the rate limit off, and a scenario
driving a policing violation sets it. The module's determinism case does exactly that, and says so.

Measured: a CBR flow offering 2000 cells/s for one second on a connection declaring a PCR of 500
puts **500** cells on the line instead of 2000, and with `Segmentation Rate` at 1000 it puts 1000.
Debug build, ASan+UBSan, GCC 15.

**The host does not police its own output.** UPC belongs to the network side of the UNI. A host
that policed itself would make a non-conforming source impossible to simulate.

### 8.3 Setup installation

Both models read a setup structure installed before the run and read-only during it, kept in a
registry keyed by `(network, module)` so two networks in one process cannot collide.
`clear_atm_setups()` empties it. This is the same house pattern the `mpls` module uses.

## 9. Statistics

Every name below was read off the reference install. They are reproduced exactly, because a
results comparison against the reference is impossible otherwise.

### 9.1 Per cell, at the AAL (F4, F15)

`ATM.Cell Delay (sec)`, `ATM.Cell Delay Variation`, `ATM.AAL5 Delay (sec)`,
`ATM.AAL5 Delay Variation`.

**A delay-variation series is the VARIANCE of the delay samples so far, in seconds squared — not
their standard deviation.** The reference's own helper computes `sum(x^2)/n - mean^2`, clamps a
rounding-negative result to zero and writes exactly that; nothing takes a square root of it. The
names corroborate it: every delay name ends in `(sec)` and no variation name carries a unit at
all. The first version of this module took the square root, which made every `… Delay Variation`
series wrong by orders of magnitude — at a 2.2 µs spread, 2.2e-6 instead of 4.9e-12. A test now
recomputes the variance from the samples and separately requires the written value *not* to be
the deviation.

Each of these four names is registered **twice**, once local and once global, and both handles
get the same sample on every cell, because that is what the reference does
(`ete_delay_global_shandle` and `ete_delay_local_shandle` are both written, and so are the
per-class pair). The first version registered only the local ones, so the global series did not
exist at all.

Two accumulation differences remain and are not fixed here: the reference accumulates its delay
samples **per call** — the variance a cell's sample carries is the variance of its own
connection's delays — while ours accumulates per terminating host (and per class for the
per-class names); and its global counters are process-wide rather than per node. Open item 20.

### 9.2 Per service class (F4)

Indexed in the order CBR, RT_VBR, NRT_VBR, ABR, UBR: `ATM.<TAG> Cell Delay (sec)`,
`ATM.<TAG> Cell Delay Variation`, `ATM.<TAG> Cell Loss Ratio`.

### 9.3 Per switch queue (F14)

`ATM Switch.Cell Latency (secs)` — note "secs", not "sec" —
`ATM Switch.Traffic Sent (packets/sec)`, `... Sent (bits/sec)`, `... Received (packets/sec)`,
`... Received (bits/sec)`, `... Dropped (packets/sec)`, `... Dropped (bits/sec)`,
`ATM Switch.Buffer Usage (packets)`, `... (bytes)`, `ATM Switch.Queuing Delay (sec)`,
`ATM Switch.Queue Delay Deviation (sec)`.

The names are the reference's, letter for letter, and since 2026-12-23 so are the meanings and
the dimension of the ten other than `Cell Latency` (findings K94 and K95, closed):

* They are registered per **queue**, a port's queue of one service category -- the reference's
  per-class buffer -- when a cell is first offered to it (`ams_atm_sw_v3.pr.c:4139`, `:4599-4718`),
  so the dimensions are numbered in the order the queues were first used. Each is annotated
  `Port [<port>] : Per Class Buffer : <CLASS> Queue` and renamed `<scheme> <name> <annotation>`, as
  the reference does. A queue nothing has reached writes nothing; until 2026-12-23 they were per
  port, and every port's buffer statistics wrote 0 at t = 0.
* `Queuing Delay` is each cell's own wait, from joining the queue to its dequeue slot, and `Queue
  Delay Deviation` is that wait's distance from the mean of the waits before it, with
  `OPC_DBL_INVALID` as the first sample (`oms_stat_point_deviance_obtain`). Both are written at the
  dequeue, beside `Traffic Sent`; `Traffic Received` and `Buffer Usage` are written as a cell joins
  the queue. A cell the queue drops is counted as dropped and as received there; one lost before
  any queue (unknown or released VC, the policer, a port the switch lacks) is in no queue
  statistic, only in its class's cell loss ratio, as in the reference, whose policer is in its
  translator.
* `[atmcompare]` in `sim/modules/refport/tests/test_atm_models.cpp` runs the reference's switch and
  this one on the same cells and asserts all ten series of both queues identical, sample for
  sample.
* `Traffic Sent`, `Traffic Received`, `Traffic Dropped` and `Cell Latency` also exist in the
  reference as *undimensioned* whole-device statistics of its ATM **cloud** node (registered at
  index 0), which is a different device from a switch with ports. Ours at index 0 is port 0 only.
* `Cell Latency (secs)` is not even the same quantity: in the reference it is a latency *drawn
  from a configured distribution* and then stretched to keep the port FIFO — an input. Ours is a
  measurement, from the cell's arrival on an input port to its last bit leaving an output port.
  A comparison of the two series is meaningless whatever the name says.

Open item 21, narrowed to `Cell Latency`. `Queue Delay Deviation (sec)` was a running standard
deviation here until 2026-12-23, chosen from the name. The reference's "queuing delay jitter" was
read and run that day: the point deviance above, not a standard deviation (finding K95 (b)). The
AAL's `Delay Variation` names, which carry no unit, are the variance - see 9.1.

### 9.4 Per VC

Group `ATM VC`: `Load (bits)`, `Load (bits/sec)`, `Load (cells)`, `Load (cells/sec)`,
`Throughput (bits)`, `Throughput (bits/sec)`, `Throughput (cells)`, `Throughput (cells/sec)`,
`Utilization`, each dimensioned per VC and annotated.

The annotation **text** is ours. The reference builds its annotation from a format string naming
the connection, its VPI, its VCI and its call number; we use the same four facts with our own
punctuation, because a format string is expression rather than fact. A scenario that matches
annotations verbatim against the reference will not match.

### 9.5 Cell loss ratio (F17)

```
CLR = cells discarded / cells offered
```

Discarded over **offered**, not over offered plus delivered. That shape is the reference's and a
cell on an unknown VC is counted in neither term (F3, F17).

**The denominator is not the reference's, and the earlier claim here that it was is withdrawn.**
The reference increments its "cells sent" counter **once per cell**, in the ATM layer of the node
that *injects* the cell into the network, into counters that are global to the whole simulation;
every switch then divides its own discard count by that network-wide total. Ours calls `offered()`
in each switch the cell crosses, into counters that belong to that switch. Consequences:

* over an N-switch path our denominator is N times the reference's, so our ratio is about N times
  smaller for the same losses. The three-switch end-to-end scenario is exactly that case.
* signalling and control-channel cells are excluded from both of the reference's counters and
  from neither of ours.

Reproducing it needs a counter shared by every node in the network and mutated during the run,
which this tree forbids: a shared mutable accumulator would make the written series depend on the
order in which partitions reach it, and the determinism rule is not negotiable for a statistic.
What is written here is therefore a **per-switch** cell loss ratio under the reference's name.
Open item 19.

## 10. The builder

`AtmBuilder` builds switches, hosts, links, cross-connects, host connections, terminations and
whole PVCs on a `process::Network`. `attach_host` puts an AAL5 entity on a node that already
exists, which is how an IP stack ends up over ATM.

`add_pvc` builds one direction only, and says so in its own comment. A bidirectional PVC built
behind the caller's back is exactly the kind of thing that makes a loss figure wrong, so a
scenario that wants two-way traffic calls it twice.

## 11. IP over ATM

**Which flavour the reference uses, since the task asked.** It is neither pure RFC 2225/1577
classical IP with ATMARP nor only LANE. The reference's IP interface adapts straight onto AAL5
and resolves the next hop to a configured PVC, SVC or PVX with a per-connection traffic
contract; there is no ATMARP packet format anywhere in it, and its ATM address resolution is an
*example* model reading a static text table of (network number, node number) → physical address.
LANE exists as a separate suite, and the reference's IP interface source does include the LANE
header (F18).

So that is what this module does: `atm_uni` reads the next hop IP has already written into the
datagram and maps it to a VC through a static table. With a strict mapping an SDU whose next hop
no VC serves is dropped and counted; without one, the single PVC of a point-to-point link is
used, because on such a link there is nothing to resolve. A silent send on the wrong VC is never
an option.

The test for this uses the `ip` module and its own test harness unchanged. Measured: a
1000-octet payload becomes a 1020-octet datagram, 22 cells, and arrives whole after
23 × 2.726 µs + 2 × 50 µs. At an MTU of 576 the same payload is fragmented by IP into datagrams
of 572 and 468 octets, which cost 13 and 10 cells — **23 cells rather than 22**, because each
fragment is its own CPCS-PDU. Charging the unfragmented figure is an easy way to under-count the
load on an ATM link.

A second test puts the real `udp` module on top of the real `ip` module, so the whole stack
runs with nothing stubbed between the application and the cells:

```
application -> tpal -> udp -> ip_encap -> ip -> aal5 -> switch -> aal5 -> ip -> ... -> application
```

Both modules are used exactly as their own modules ship them — the UDP module's own application
stub, its `tpal_v3`, the IP module's `ip_encap_v4` and `ip_dispatch` — and ATM appears to IP as
an interface whose lower layer is ATM. Measured: 1000 octets of application data plus the
8-octet UDP header and the 20-octet IP header is a 1028-octet datagram, which with the 8-octet
CPCS-PDU trailer is 1036 octets, padded to 1056 — **22 cells**, and the AAL agrees with the hand
computation. The application packet arrives whole; the switch translated 1/100 to 2/200 and
charged 424 bits a cell on both sides; and `UDP.Session Delay (sec)`, which UDP measures TPAL to
TPAL without knowing ATM exists, is 23 × 2.726 µs + 2 × 50 µs to within 5 ns — the ATM path and
nothing else, because UDP, TPAL and IP all use forced, zero-time sends here.

The one piece of scaffolding that is not shipped by another module is the node model: the
creation order of the modules inside a host is part of it, and it is not the order of the layers
(`udp` has to exist before `ip_encap` and before the application, for the reasons the UDP
module's own validation case records).

The reference's IP interface defaults, for the record: PCR 1000000/384, CDVT 1.0 s, SCR
0.5×1000000/384, MBS 10, MCR 0, CDV 10, CTD 200, CLR 3e-07.

## 12. The scenario file

One directive a line; `#` to end of line is a comment; a line ending in `\` continues.

```
seed N | partitions N | threads N | duration SECONDS
switch NAME ports=N [rate=] [buffer=] [scheme=rr|wrr]
                    [epd0=] [epd1=] [ppd0=] [ppd1=] [efci=] [vc_lookup=] [vp_lookup=]
host NAME [rate=] [buffer=] [reassembly_timeout=] [strict_mapping=yes|no]
link A:PORT B:PORT [delay=]
vc NAME host=NAME vpi=V vci=V [category=] [pcr= pcr0= scr= scr0= mcr= mbs= mbs0= cdvt=]
                   [weight=] [next_hop=A.B.C.D] [default=yes|no]
xc SWITCH in=PORT/VPI/VCI out=PORT/VPI/VCI [category=] [contract] [weight=] [vp=yes|no]
term HOST vpi=V vci=V [category=]
source HOST vc=NAME interarrival=T size=BITS [start=] [stop=]
sink HOST
```

A category is `cbr`, `rtvbr`, `nrtvbr`, `abr` or `ubr`. A time is a bare number of seconds or
one with the suffix `s`, `ms`, `us`, `ns` or `ps`; a rate may be written `155.52e6` or
`155.52M`. Every directive maps onto exactly one builder call: there is no routing, no path
finding and no implied reverse direction.

Nothing is guessed. An unknown directive, an unknown key, a key given twice, an unknown name, a
port out of range, a duplicate VPI/VCI, a bad value or a missing required key is an error naming
the line it is on. Fifty-five of those messages are pinned by a test together with the line
number they report, and a fifty-sixth in the continuation test, which checks that a continued
directive reports the line it began on rather than the line it ended on. A negative value, an
infinity and a NaN are refused everywhere a number is read, because each of them would reach a
narrowing cast or `SimTime::from_seconds` as undefined behaviour rather than as a wrong answer;
only a source's `stop` may be negative, where -1 is the source model's "Infinity".

**And so is a finite value too large for where it is going**, which the first version of the
parser was not: a finite double narrowed to an out-of-range integer is exactly the same undefined
behaviour. `switch a ports=1e20` parsed, was cast, and then sent the switch off to build whatever
number fell out of that cast — measured at 21 TB of address space and 11 GB resident before the
test binary was killed. Every key with an integer destination is now range-checked against that
destination's width before the cast; a time is bounded at **86400 seconds** of simulated time
(`SimTime` itself runs out near 106 days, so this leaves room to spare); a switch is bounded at
**1024 ports**, far more than the largest ATM device in the reference's library has; and
`partitions` and `threads` are bounded the same way. Twelve of those refusals are pinned with
their line numbers, together with a check that a day of simulated time and a 1024-port switch
still parse, so the bounds cannot quietly tighten.

UNREPRODUCIBLE (2026-12-11, `99adf700`): an observation of a killed run of the code before the fix;
the parser now refuses the value, so this tree cannot produce it.

A scenario in this form was checked against the equivalent C++: the same 503 PDUs, 1006 cells and
zero loss, and bit-identical results under one, two and four partitions crossed with one and four
threads. Nodes go round the partitions in declaration order, and the test checks that they really
did land in three different partitions rather than assuming it — so every link in a partitioned
scenario needs a positive delay, or the conservative kernel has no lookahead to work with.

## 13. Determinism

The ATM module makes **no random draws at all**. Two tests pin this:

* The three-flow, three-switch scenario — one CBR, one UBR and one nrt-VBR flow with a policed
  contract, a loaded 8 Mbit/s port, cells lost in switch queues, cells discarded and cells
  tagged by policers — produces a byte-identical signature under 1, 2 and 4 partitions crossed
  with 1 and 4 threads. The signature is not a set of totals: it is every statistic sample, with
  its time in picoseconds and its value in hexadecimal float, plus every per-port counter and
  every class's cell loss ratio, and it is over 100 kB long.
* The same scenario under two different seeds gives the same signature, which is what rules out
  a hidden source of randomness rather than merely a well-behaved one.

The partition assignment is a pure function of a node's place in the topology, so adding
partitions never changes which node is which.

### 13.1 What the determinism review added, and why the earlier evidence was weaker than it looked

Three things were wrong with the evidence above, and all three are fixed in
`tests/test_determinism.cpp`.

**The signature did not contain the switch statistics.** The eleven `ATM Switch.*` series were in
no comparison at all, and only the LAST switch's cell loss ratios survived (`r.clr[c]` was
assigned, not accumulated, inside the loop over switches), so a difference in any earlier switch
was invisible. `ScenarioResult::full_signature()` now carries every statistic series of every
switch and every host by name and dimension index, every global series, the per-VC counters of
every port, the per-switch ratios, and `events_executed` — which is a property of the model and
must not move with the partitioning.

**The threads were barely doing anything at the same time.** `process::NetworkConfig` leaves
`end_lookahead` at 0, which the process module hands the kernel as `max_run_ahead = 0`:
partitions then execute only *simultaneous* events concurrently. Measured on four switches and
four flows in a release build, a 1-second run is **one** window at one partition and **446 001**
windows at two or more — one barrier per distinct event time. A "bit-identical under 4 threads"
result obtained that way says much less than it sounds. The new test repeats the whole comparison
with a positive run-ahead of 1, 50 and 100 µs (the links are 100 µs, so this is still inside the
conservative bound) and asserts the windows really did widen; at 100 µs they fall from 446 001 to
8 001 and the peak outbox rises from 1 to 37, so the partitions really are overlapping.

**No configuration was ever run twice.** A cached value that survives a run, or a static registry
that is not fully reset, shows up only when one configuration is run again after others have been
run in between. It is now.

Measured results, all of them identical:

| Comparison | Combinations | Verdict |
|---|---|---|
| horizon 0.4 s, partitions 1/2/4/8 x threads 1/2/4/8 | 16 | every statistic identical |
| horizon 0.2 s, run-ahead 1/50/100 µs x partitions 2/4/8 x threads 1/4/8 | 27 | every statistic identical |
| horizon 0.2 s with a 5 µs VC and 2 µs VP lookup delay, partitions 2/4/8 x threads 1/4 | 6 | every statistic identical |
| 8 switches, run-ahead 100 µs, 5/2 µs lookups, partitions 1/2/4/8 at 8 threads | 4 | every statistic identical |
| the same configuration again after three others | 1 | identical |
| seeds 1 and 123 456 789 | 1 | identical (the module draws no random numbers) |
| `events_executed` across all of the above | — | 852 022 in every single run |

The two full sweeps (16 and 27 combinations) were run once during the review and are not what is
committed: they cost about five minutes under AddressSanitizer, which is too much for a gate that
runs on every build. The committed test walks the corners of each grid at a shorter horizon, and
the module's suite grows from 78 s to about 200 s under GCC with ASan and UBSan as a result. The
eight-switch sweep is committed but hidden behind the `[.wide]` tag, like the cost tests, so it
runs on request and not on every build: `netlab_atm_tests "[.wide]"`, 17 assertions, passing.

Five things were looked for specifically. Four were not found: an `unordered_map` or
`unordered_set` anywhere in the module (there is none; every associative container is `std::map`
and every one of them is used through `find`, never iterated into a decision); a random draw of
any kind (none, in any file of the module); a wall-clock read, a `getenv` or a `thread_local`
outside the hidden cost tests (none); and an event scheduled across a partition boundary with
less delay than the declared lookahead (every cross-module send goes through a stream whose delay
*is* the lookahead, and every self interrupt stays inside one module - including the new
lookup-done interrupt). There is also no floating-point sum that crosses a partition: the only
running totals in the module are a port's delay sum and sum of squares, which belong to one
module and therefore to one partition, and the per-class loss counters, which are integers
divided at the moment the statistic is written.

The fifth was found, and it turned out to be two defects in the same place: the process-global
setup registries.

*A recycled address.* The registries were keyed by `(const process::Network*, ObjId)`, and only
`Scenario`'s destructor clears them, so a network built with `AtmBuilder` and then destroyed left
its entries behind for whatever network was built at the same address next. The test that shows
it placement-news two networks into one buffer, so the address really is reused rather than
probably reused: with the old key the second network's switch came up holding the dead one's four
ports. The key is now an epoch stamped into the network's own simulation attributes, which dies
with the network, so there is no ordering by address left in the module at all.

*A freed configuration.* A process takes a view of its setup when it initialises and dereferences
it on every cell for the rest of the run, and the registry handed out a pointer into a map node.
`clear_atm_setups()` - which every test in this module calls before it builds - destroyed that
node under any network that was still running. The suite never tripped it only because
`run_scenario` builds and runs inside one function. With the old code the new test gets

```
ERROR: AddressSanitizer: heap-use-after-free
SUMMARY: ... src/proc_uni.cpp:161 in netlab::atm::AtmUniProcess::transmit_enter()
```

The registry now stores shared pointers and hands one out, so a running process owns its
configuration for as long as it needs it.

## 14. Measured numbers in this document, and what measured them

Every figure above came from a test in `sim/modules/atm/tests/`, built with GCC 15 and Clang at
`-O0` with ASan and UBSan on, and the whole module is 100 test cases and 3782 assertions -
the builder's, plus both reviews' own suites, measured on the merged tree: (Count recorded 2026-12-11 in `4e659332`.)

| Figure | Where |
|---|---|
| padding table, length-check invariants, loss scenarios | `test_aal5.cpp` |
| 0.081 vs 0.082 burst tolerance, `ADADADAD`, period-3 trace, MBS edge | `test_gcra.cpp` |
| 0 CBR waits over one slot in 300 slots | `test_queueing.cpp` |
| 412.706 µs smallest and 418.107 µs largest over three switches, + 16.770 µs with a 6 µs VC lookup (410.905 µs and + 18 µs before the slot grid, K94) | `test_endtoend.cpp` |
| the smallest and largest SDU, a zero-length run, a port with no rate, a switch with no ports, the parser's value bounds, a next hop on an ICI | `test_edges.cpp` |
| CBR worst 626.000 µs under RR and 520.000 µs under PQ (626.726 and 520.726 µs before the slot grid, K94), UBR worst 237 ms, CLR 0 vs > 0.3 | `test_endtoend.cpp` |
| 100 kB signature identical over 6 partition/thread combinations | `test_endtoend.cpp` |
| 22 cells for a 1020-octet datagram, 23 when fragmented | `test_ipoveratm.cpp` |
| 22 cells for a 1028-octet UDP/IP datagram, `UDP.Session Delay (sec)` to 5 ns | `test_udpoveratm.cpp` |
| 503 PDUs / 1006 cells from the text scenario | `test_scenario.cpp` |

The whole tree, not only this module, was built and run under both compilers at this commit.
GCC 15: `100% tests passed, 0 tests failed out of 30`, 1962.69 s. Clang 21.1.8:
`100% tests passed, 0 tests failed out of 30`, 1618.57 s. Re-measured on the review branch in two
fresh build trees of its own, after the fixes above: GCC 15
`100% tests passed, 0 tests failed out of 30`, 1981.71 s; Clang 21.1.8 the same verdict,
1569.61 s; and `netlab_atm_tests` alone, through ctest on the final code, 97.30 s.

> **A repository-wide suite size in a per-module document is stale by construction** (noted
> 2026-12-22, #244). The count above is of its date and is no longer current: `ctest -N` reports
> **43 tests** on `c33069f9`. Nothing in this module changed -- the figure moved because *some other
> module added a test*, which is a thing this document cannot see and no assertion can check,
> because no assertion reads prose. The reading is kept as the reading it was; it is not restated
> as current, and a later reader should run `ctest -N` rather than trust a number here. The same
> correction was applied to `framerelay.md` and `ui-canvas.md`, which carried 30 and 35.

Both builds are warning-free under
`-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror` with ASan and UBSan on. The per-test
wall-clock limit was raised from ctest's default 1500 s to 4000 s for those two runs, because
the machine was carrying a load average near 50 from other work; that limit is a stopwatch, not
an assertion, and nothing a test checks was changed.

**ThreadSanitizer: clean.** `netlab_atm_tests` was built in a separate tree with
`-DNETLAB_SANITIZE=OFF -DNETLAB_TSAN=ON` (ASan and TSAN cannot share a binary) and run whole:
`All tests passed (3643 assertions in 89 test cases)`, exit 0, and **zero** `WARNING:
ThreadSanitizer` lines in the output. That build was itself warning-free. The determinism tests
in the suite run the four-thread, four-partition path, so the race check has real threads to look
at and not only single-threaded code. This closes open item 18, which the first version of this
document left open. (Count recorded 2026-12-11 in `576e9068`.)

### 14.1 Cost, measured

Measured by `tests/test_cost.cpp`, which is hidden behind the `[.cost]` tag so that no gate ever
depends on a wall-clock reading. Run it with `netlab_atm_tests "[.cost]"`. The figures below come
from a build configured `-DNETLAB_SANITIZE=OFF -DCMAKE_BUILD_TYPE=Release`, because the default
build is `-O0` with ASan and UBSan and its timings say more about the sanitizer than about the
model. **The machine is shared and was carrying a load average between 12 and 17 while these were
taken**, so treat the absolute times as a floor and the ratios as the result. The whole set was
re-measured at the final review commit with the machine near a load average of 15: every event
count was identical to the digit (87 007, 129 008, 213 010, 381 014, 174 007, 348 002, 696 035,
and 852 022 for every partitioned run), every window count and peak outbox was identical, and
the rates came out between 1.34 and 1.71 million events a second — faster throughout, which
is what a quieter machine looks like and why the times below are a floor.

Throughput and how it scales. Each row is a 1-second run; the flow offers 1000 SDUs a second of
1000 octets, which is 22 cells each.

| Scenario | Events | Wall clock | Events/s | Retained RSS |
|---|---|---|---|---|
| 1 switch, 1 flow | 87 007 | 0.094 s | 926 000 | +17.3 MB |
| 2 switches, 1 flow | 129 008 | 0.142 s | 908 000 | +35.5 MB |
| 4 switches, 1 flow | 213 010 | 0.282 s | 755 000 | +63.7 MB |
| 8 switches, 1 flow | 381 014 | 0.493 s | 772 000 | +129.0 MB |
| 1 switch, 1 flow, 2x load | 174 007 | 0.112 s | 1 551 000 | +36.0 MB |
| 1 switch, 1 flow, 4x load | 348 002 | 0.230 s | 1 512 000 | +67.8 MB |
| 1 switch, 8 flows | 696 035 | 0.536 s | 1 298 000 | +150.3 MB |

Events grow linearly in cells and linearly in switches — about **two events per cell per hop** —
and nothing in the module is quadratic. The per-cell cost against the number of VCs sharing one
output port, at constant total offered load, is 1 047 000 events/s at 4 VCs and 630 000 at 128,
so the round-robin scan over a category's VCs costs **1.7x for 32x the VCs**, not 32x: it is
short-circuited by the port's own occupancy check.

Memory is the real limit, and it is the statistics. The module writes **24.4 statistic samples
per cell** — 513 004 samples for 21 000 cells and 2 051 979 for 84 000, the same ratio at both
sizes — and `op_stat_write` keeps every sample for the whole run, so **670 to 760 bytes a cell**
(13 676 KiB and 62 228 KiB of resident memory for those two runs) is retained and never released,
linear in cells x switches and in the length of the run. Open item 20 breaks the 24.4 down.

The topology itself costs too little to measure this way. Twenty networks of 2 switches, twenty
of 32, and twenty with 1 010 cross-connects each all moved resident memory by less than
`/proc/self/statm`'s page granularity, in the first measurement and again at the final commit. An
earlier run of the same test reported about 3.4 kB a switch module; that was allocator noise, and
the honest statement is that neither a switch module nor a cross-connect is measurable against
this method. A figure for either needs an allocator hook, not RSS.

Partitioning costs time rather than saving it, and open item 21 says why. Four switches, four
flows, 84 000 cells, same release build, `events_executed` identical at 852 022 in every row:

| Partitions | Threads | Run-ahead | Windows | Wall clock |
|---|---|---|---|---|
| 1 | 1 | — | 1 | **0.84 s** |
| 2 | 1 | 0 | 446 001 | 0.77 s |
| 2 | 4 | 0 | 446 001 | 2.10 s |
| 4 | 4 | 0 | 446 001 | 2.81 s |
| 8 | 1 | 0 | 446 001 | 1.60 s |
| 8 | 2 | 0 | 446 001 | 2.57 s |
| 8 | 4 | 0 | 446 001 | 3.32 s |
| 8 | 8 | 0 | 446 001 | **9.05 s** |
| 8 | 1 | 10 µs | 65 001 | 1.21 s |
| 8 | 8 | 10 µs | 65 001 | 2.00 s |
| 8 | 1 | 100 µs | 8 001 | 0.87 s |
| 8 | 8 | 100 µs | 8 001 | 1.41 s |

### 14.2 Sanitizers, at the review commit

The whole tree was rebuilt from scratch in three configurations, with `cmake` 4.2.3, `g++` 15.2.0
and `clang++` 21.1.8, and the full `ctest` suite was run in each. All three are clean under
`-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror`.

| Configuration | Result | `netlab_atm_tests` | Whole suite |
|---|---|---|---|
| GCC + ASan/UBSan | **30 of 30 passed, 0 failed** | 236 s | 1 575 s |
| Clang + ASan/UBSan | **30 of 30 passed, 0 failed** | 128 s | 1 343 s |
| GCC + ThreadSanitizer (`-DNETLAB_SANITIZE=OFF -DNETLAB_TSAN=ON`) | **29 of 29 passed, 0 failed, no data race reported anywhere** | 237 s | 1 755 s |

The ThreadSanitizer run excludes one test, `netlab_validate_case_eth_coax_collisions`, and the
reason is cost rather than a failure: that ethernet validation gate takes 768 s unsanitized and
1 575 s under ASan, and under ThreadSanitizer on a machine carrying a load average above 20 it
ran past the 9 000 s limit the first attempt allowed it. No ATM code is on its path. In every
other test, this module's included, ThreadSanitizer reported no race and no warning of any kind,
which is what closes open item 18.

`netlab_atm_tests` grew from 78 s to 236 s under GCC with ASan and UBSan, all of it the
determinism work in section 13.1. The module's suite is 85 test cases and 3 571 assertions; the
hidden `[.cost]` and `[.wide]` tests are additional and run on request. The module's own suite
was run again at the final commit of the review in all three configurations - 85 cases and 3 571
assertions passing under GCC with ASan and UBSan, under Clang with ASan and UBSan, and under
ThreadSanitizer with no race. (Counts recorded 2026-12-11 in `b647c24f`.)

## 15. Confirmed against the real install

Eighteen behavioural facts were read out of the reference install read-only, and the install was
confirmed to be the real one: the byte sizes of three of its compiled process models — the AAL5
connection model, the ATM layer model and the ATM switch model — listed through the simulator's
own Windows VM, match the extracted copies exactly, at 54,110, 145,354 and 241,418 bytes. (Their
file names are the reference library's own identifiers and are deliberately not written down
here; the sizes are the fact that establishes provenance.)

UNREPRODUCIBLE (2026-12-10, `02c56b2c`): a directory listing made by hand in the reference VM; no
command was recorded and the file names were deliberately not written down.

A later review re-read twelve of the eighteen against the install from scratch. Ten held exactly
as written, including the 424-bit cell and its value-then-zero impulse, the AAL5 padding
arithmetic, the 600-second reassembly flush, the strict `<` in the GCRA with its SCR limit of BT
alone, the bucket pairing of all nine UPC schemes, the fatal error on a buffer scheme that is not
round-robin, the payload-type constants 0/1/9/17/33 with their masks `&1` and `&57`, the AAL5
model writing only the UU field, the statistic names, and the lookup delay being a real delay.
Two did not hold and the rows below were rewritten: F15 (a delay-variation value is the variance,
and the names are registered local *and* global) and F17 (the cell-loss denominator is counted
once per cell by the injecting node, in counters global to the simulation). Three further facts
- the dimensioning of the switch statistics, the units of the EPD/PPD thresholds, and
`Cell Latency` being a drawn rather than a measured latency - turned out to differ from what this
module does and are now open items 21 and 22. Two more were recorded as impossible to settle from the
install "because the reference computes them inside a library that ships as a header and a binary:
the queue-delay jitter and the EFCI threshold". **That was wrong, and was corrected on
2026-12-18.** `~/opnet_std/std/utilities/oms/` holds 48 `.ex.c` files, 1.9 MB of source, including
`oms_qm.ex.c` at 185 KB with the round-robin queue-select dispatch table in it; and the EFCI
threshold is not in that library at all, but in `ams_tm_support.ex.c` around line 1845, where it
is computed as `efci_thres * q_size / 100` and compared with strict `>` against that queue's
absolute cell count. Both items are settleable from source and were opened as findings rather
than left as unknowns; the EFCI one is **finding A3, closed 2026-12-19** -- see section 7.

UNREPRODUCIBLE (2026-12-11, `85864801`): a hand tally of a manual re-read of the installation; no
checklist is in the tree.

| | Fact | What was found |
|---|---|---|
| F1 | cell geometry and link load | 424 bits a cell, 384 of payload; the five-octet header **is** counted in link load |
| F2 | modelling fields | the cell header carries four non-standard members and the HEC is an information element |
| F3 | a cell on an unknown VC | destroyed, status DISCARDED, and **no CLR statistic updated**, deliberately |
| F4 | statistic names | `ATM.Cell Delay (sec)`, `ATM.Cell Delay Variation`, and per-class tables in CBR, RT_VBR, NRT_VBR, ABR, UBR order |
| F5 | AAL5 padding | `(sdu+8)` rounded up to a multiple of 48, then set as the total size |
| F6 | payload type | values 9, 17, 33 masked with `&1` and `&57`; wider than the three-bit field |
| F7 | AAL5 trailer | the format has UU, CPI, Length, CRC, but AAL5 writes only UU — **no length or CRC check** |
| F8 | reassembly timer | yes: a **600-second** timed flush with auto-flush |
| F9 | GCRA | strict `<` against the limit; the SCR limit is **BT alone**, not BT + CDVT; and a conforming CLP=0 cell writes one `X_1` into both of its buckets |
| F10 | UPC | nine schemes, five configurations, three actions, four parameter sets; tagging sets CLP=1. **Re-read during review: the bucket pairing of all nine is as implemented** |
| F11 | translation | VP switching rewrites only the VPI; VC switching rewrites both |
| F12 | scheduling | ~~round robin and weighted round robin only; anything else is a fatal error~~ **WRONG, corrected 2026-12-18**: the fatal error is dead code (`#if 0`, no caller). Round robin is the *default* and rotates across the class queues; Priority Queuing is supported, and orders by Weight, not service category. Implemented as such since A1 closed, 2026-12-20 (§7) |
| F13 | discard | four thresholds, CLP0/CLP1 × EPD/PPD, declared as **nested** percentages and composed once at configuration time (`ams_tm_support.ex.c:1095-1098`), then held as absolute cell counts compared strictly greater-than against the **VC's own** queue occupancy; EPD takes the whole PDU, PPD keeps the AUU cell. The nesting is closed (A2); the quantity is open item 22 |
| F14 | switch statistics | eleven names, including `Cell Latency (secs)` with that spelling; ten of them dimensioned per **queue**, and `Cell Latency` is a drawn latency rather than a measured one |
| F15 | AAL5 statistics | `ATM.AAL5 Delay (sec)`, `ATM.AAL5 Delay Variation`; a "Delay Variation" value is the **variance**, and each name is registered both local and global |
| F16 | lookup delays | separate VC and VP lookup delays, the VP lookup cheaper, **charged as a real delay** on the way to the switching module, and on top of either a **fabric delay** of `1 / Switching Speed` charged to every cell, zero at the shipped "unspecified" (A7) |
| F17 | cell loss ratio | discarded over **offered**, where "offered" is counted once per cell by the node that injects it, in counters global to the whole simulation |
| F18 | IP over ATM | IP-interface-over-AAL5 with configured PVC/SVC/PVX; ATMARP is an example model with a static table; LANE is a separate suite; CDVT defaults to 1.0 s |

## 15a. The attribute interface

`FsmDef::attributes` is the list a model *declares*: the names, types, defaults, units, doc
strings and symbol maps that `process::Network` seeds onto a module at creation, that
`Network::attr_symbol` resolves display strings through, that the process editor encodes and
that the CLI lists. A model with an empty list cannot be configured from the CLI or the
interface at all.

An empty list is not automatically a gap. A reference `.pr.m` file's string table begins with
the model's *own* attributes and then the inherited module set (`begsim intrpt`, `doc file`,
`nd_module`, ... `super priority`); a model whose table starts straight at `begsim intrpt`
declares nothing of its own, and for that model an empty list here is the parity-correct answer.
Every model of this module was checked that way against the installed reference.

**The override rule.** This module already had its configuration as a C++ setup struct, and
existing scenarios and tests fill it programmatically. Declaring an attribute must not break
them, so the seam between the two obeys one rule: *an attribute whose current value differs from
the default its model declared wins over the setup struct; an attribute that is absent, or still
at its declared default, leaves the setup alone.* It is idempotent, it changes no run that does
not set an attribute, and a declared default is always the value **this port** falls back to --
never the reference's, where the two differ -- so a user who leaves a setting alone gets the
behaviour the module has always had. Where a reference default differs from the shipped one,
the attribute's own doc string says so.

`atm_switch` and `atm_uni` are this port's own split of the reference's ATM layer, so neither
has a `.pr.m` counterpart whose attribute list could be matched row for row -- which is why both
shipped with an empty list for so long. The individual leaves do exist, on the reference's ATM
layer model, and both models now publish the scalars of their setup struct:

* `atm_switch`: `VP Lookup Delay`, `VC Lookup Delay` and `Switching Speed` (§5 and §8.1), and
  the port queue block --
  `Size`, `Queuing Scheme`, `EFCI Threshold` and the four CLP discard thresholds (§7).
* `atm_uni`: the same port queue block, plus `Segmentation Rate` (§8.2), `strict vc mapping`,
  `reassembly timeout`, `aal5 cpcs uu` and `aal5 cpi`.

Every name the reference also uses is spelled exactly as the reference spells it; the four the
reference has no counterpart for are spelled in this port's own lower-case style, as `write isis
traffic stats` and `rsvp jitter` are elsewhere. `Queuing Scheme` now declares all three of the
reference's settings: `Round Robin` (0, the declared default), `Weighted Round Robin` (1) and
`Priority Queuing` (2), which finding A1 added.

What is **not** published: the tables -- ports, connections, terminations, per-connection
weights -- and the stream indices, which are module wiring rather than user configuration. A
scenario that wants one port of a switch configured differently from the rest still says so
through `SwitchSetup`; the declared port block is the default for every port, which is the
semantic the reference's own `Port Buffer Configuration` has.

Four of the shipped queue defaults differ from the reference's, and each attribute's doc string
names the reference's value: the buffer is 1000 cells rather than 10000, the EFCI threshold 80%
rather than 50%, CLP0PPD 100% rather than 87.5% and CLP1PPD 95% rather than 50%. The declared
default is the shipped one, so no existing run moves.

The three nested CLP leaves are declared in the reference's units, not as fractions of the
buffer, and their `units` strings say which band each is a percentage of (finding A2): CLP1EPD is
`%CLP0PPD`, CLP0EPD is `%(CLP0PPD-CLP1EPD)` and CLP1PPD is `%(CLP0EPD-CLP1EPD)`. Only `Size`,
`EFCI Threshold` and `CLP0PPD Threshold` are `%Q Size`. Because the four are one nested set, the
override rule applies to them *together*: if any one of the four has been moved off its declared
default, all four composed thresholds are recomputed from the declared percentages and written to
the port; if none has, the setup struct's own `DiscardThresholds` is left untouched.

## 16. What is **not** implemented

Said as plainly as what is.

1. **No signalling and no SVCs.** Connections are static PVCs installed before the run. There is
   no UNI signalling, no call setup, no call teardown and no call-number statistic dimension.
   `ConnStatus::Released` exists and is honoured, so a scenario can take a connection down, but
   nothing in the module ever sets it on its own.
2. **No PNNI.** The reference has a whole PNNI suite; none of it is here.
3. **No LANE.** No LAN emulation client, server, configuration server or broadcast-and-unknown
   server, and no Ethernet-over-ATM bridging.
4. **ABR is a service category, not a feedback loop.** Cells of an ABR VC are queued and
   scheduled, and EFCI marking works, but there is no RM-cell loop: no ERICA, no explicit-rate
   feedback, no Nrm/Trm/Mrm/ADTF/CDF/TBE/ICR, no ACR adaptation, no virtual source / virtual
   destination mode, and no allowed-cell-rate statistic. The `atm_rm_cell` format is declared and
   unused. An ABR VC therefore behaves like a UBR VC with a higher scheduling priority, which is
   **not** what the reference does, and a scenario that depends on rate feedback will give the
   wrong answer. The reference also treats EFCI and ERICA as the two settings of one switch
   attribute, so a switch configured for explicit-rate feedback marks no EFCI at all, and it
   skips signalling and RM cells when marking; here EFCI marking is unconditional for a data
   cell on an ABR VC, there being no feedback-scheme attribute to turn it off.
5. **Only AAL5.** No AAL1, no AAL2, no AAL3/4. AAL3/4 is the one the reference actually fills the
   CPI and Length fields for.
6. **No compound-cell mode.** The reference can represent a whole CPCS-PDU as one packet standing
   for `total_size / 424` cells, as a speed optimisation. We always segment. Results are the
   same; run time is not.
7. **`op_sar_*` is still unimplemented in the `process` module.** The 292-name KP compatibility
   layer declares the SAR buffer family and every one of them returns "unimplemented". This
   module implements its own segmentation and reassembly in `aal5.hpp` rather than filling in the
   shared layer, specifically to keep the shared-file edit count at zero while two other agents
   work on sibling modules. A model ported onto the KP layer that calls `op_sar_buf_create` will
   still fail.
8. **No `netlab` CLI integration.** The scenario format of section 12 is parsed and run by this
   module, so a scenario needs no C++ — but it is not reachable from the `netlab` executable. The
   CLI instantiates `netmodel::ProcessBehaviour` models, whereas every protocol module in this
   tree, ATM included, is built on the `process::Process` FSM runtime. No protocol module
   registers with the CLI today, and bridging the two runtimes is shared infrastructure rather
   than an ATM feature. `netlab info` therefore does not list an ATM node or link type.
9. **No `netmodel` node or link types.** For the same reason: an ATM switch and an ATM host are
   built by `AtmBuilder` or the scenario file on a `process::Network`, not placed in a
   `netmodel::Network`.
10. **The per-VC statistics are declared, not written.** Section 9.4's nine `ATM VC` names and the
    annotation helper exist and are tested as names; the switch and the host do not yet write
    per-VC load, throughput and utilisation samples. The per-port and per-class statistics are
    written.
11. **The per-VC annotation text differs from the reference's.** Deliberately, for clean-room
    reasons; see section 9.4. Automatic comparison of annotation strings will not match.
12. **No OAM processing.** OAM cells are carried, queued and never marked or discarded by a
    threshold, which is correct, but nothing generates them, terminates them or acts on them:
    no continuity check, no loopback, no alarm indication signal, no performance monitoring.
13. **The AAL5 length and CRC checks are an improvement on the reference, not a reproduction.**
    The reference checks neither. A scenario comparing AAL5 delivery counts against the
    reference under loss will differ, and ours will be the smaller number.
14. **A cell handed up by a bare `AtmSwitch` is the caller's.** `CellAction::DeliveredUp` returns
    the cell in the result; the `atm_switch` process model has no higher layer to give it to, so
    in a switch-only node such a cell is destroyed. A scenario that terminates a VC on a switch
    needs a host there.
15. **No cell-level link model.** A link is a stream pair with a propagation delay, and the
    sending port charges the serialisation. There is no physical-layer framing, no SONET/SDH
    overhead, no idle-cell insertion and no HEC calculation or correction — the HEC field exists
    and is never computed, as in the reference.
16. **Weighted round robin is per-cell, not per-bit.** A VC's weight counts cells, which for
    fixed-size cells is the same thing; there is no deficit accounting and no WFQ.
17. **Only two of the nine UPC schemes are exercised end to end.** The CBR scheme (one bucket,
    discard) and VBR1 (peak discards, sustained tags) are tested through a running switch; the
    other seven are exercised only by the unit tests of the buckets they are built from. The
    *pairing* is no longer in doubt - a review re-read the reference's scheme table and confirmed
    all nine, including which bucket is bucket 1, whether the CLP=0 bucket or the aggregate is
    consulted, and the order, and found the pairing as implemented - but running a scheme through
    a switch is still a different check from reading its table.
    The determinism review, reading the same table independently, agreed on the pairing and
    added the practical form of this item: if a scenario depends on CBR0, CBR0TAG, VBR2,
    VBR3, ABR or UBR1 specifically, check the pairing before trusting its numbers.
18. ~~**No ThreadSanitizer run.**~~ **Closed, by both reviews independently.** The suite
    was built in a separate tree with `-DNETLAB_SANITIZE=OFF -DNETLAB_TSAN=ON` (ASan and
    TSAN cannot share a binary) and run whole: all assertions pass, exit 0, and **zero**
    `WARNING: ThreadSanitizer` lines, in 79 s. The determinism tests in the suite run the
    four-thread, four-partition path, so the race check has real threads to look at and
    not only single-threaded code. The whole tree's TSAN suite reports no race either.
    The argument that had been offered in place of a measurement - that the module's
    mutable state is per module and the setup registries are read-only during a run -
    held. Section 14 has the numbers.
19. **The cell loss ratio's denominator is per switch, not per network.** The reference counts a
    cell as "sent" once, where it enters the network, into counters global to the whole
    simulation; we count it once per switch it crosses, into that switch's own counters. Over an
    N-switch path our denominator is about N times larger and our ratio correspondingly smaller,
    and the three-switch end-to-end scenario is exactly that case. The reference's own form needs
    a network-wide counter mutated during the run, which would make the written series depend on
    the order partitions reach it; that is not a trade this tree makes for a statistic. Also, the
    reference leaves signalling and control-channel cells out of both terms and we leave them out
    of neither. Section 9.5.
    **Found independently by both reviews**, which is the strongest evidence in this document
    that it is real. The determinism review traced where the reference increments each
    counter: the sent counter by the ATM layer at the SOURCE as a cell enters the network,
    the discarded counter by whichever switch or translation stage drops it.
20. **Delay samples are accumulated per host, not per call.** The reference keeps its delay sum
    and sum of squares on the call descriptor, so the variance a cell's `… Delay Variation`
    sample carries is the variance of *that connection's* delays; ours is the variance of every
    cell this host terminated (and, for the per-class names, of that class). With one connection
    per class the two agree; with several they do not. Its global counters are process-wide where
    ours are per node. Section 9.1.
21. **The per-switch statistics are dimensioned per port, not per queue.** The names are the
    reference's letter for letter, but ten of the eleven are registered per queue there, with a
    dimension string naming the port, the buffer pool and the queue index. `Cell Latency (secs)`
    is worse than a dimension mismatch: in the reference it is a latency drawn from a configured
    distribution, an input, and ours is a measurement. Section 9.3. **Narrowed 2026-12-23:** the
    ten are per queue now, with the reference's meanings, and agree with its switch sample for
    sample (findings K94 and K95, closed). `Cell Latency (secs)` is what remains: the reference
    registers it only on a cloud node (`ams_atm_sw_v3.pr.c:3910`), and ours writes it on every
    switch.
22. **The discard thresholds are fractions of the port, not cell counts on the queue.** The
    reference compares an absolute cell count, strictly greater-than, against the occupancy of
    the VC's own queue; we compare a fraction, at-or-above, against the whole port's occupancy.
    On a port with one VC the difference is a knife edge; on a port with ten it is a different
    discard policy. Section 7. **Narrowed 2026-12-19:** the other half of this item, the units in
    which the four thresholds are *declared*, is settled -- they are the reference's nested
    percentages (finding A2, closed). What remains is only the quantity compared and the
    strictness of the comparison, for the four CLP thresholds. EFCI no longer belongs to this item
    for the quantity either: finding A3 moved it to the VC's own cell count with a strict `>`, and
    all that is left there is that the threshold is scaled by the port's capacity rather than by a
    per-queue size.
23. **`Policer` fills an unset PCR0 or SCR0 from the aggregate rate; the reference does not.**
    With the CLP=0 rate left at zero the reference computes an increment of `1/0`, which makes
    every CLP=0 cell after the first non-conforming on that bucket. Treating the CLP=0 rate as
    equal to the aggregate one is a deliberate deviation and the better behaviour, but it is a
    deviation: a scenario that leaves `pcr0` unset under CBR0, CBR0TAG, VBR2 or VBR3 will not
    match.
24. **The ICI of the stream interrupt is not consulted for a next hop.** The AAL reads the next
    hop from a field of the SDU and from an ICI *attached to the SDU*; it does not look at the
    ICI the sending process installed, which is where an OPNET-style higher layer puts it and
    which arrives with the interrupt rather than with the packet. In this tree the ip module
    writes the field, so nothing is broken today, but a higher layer written to the reference's
    habit would be ignored.
25. **The 600-second reassembly flush is an idle check, not a timer.** A stale partial PDU is
    noticed by the next cell on its connection rather than by a scheduled event, so a connection
    that goes silent never records the timeout and the `timeouts()` counter under-reports.
    Section 4.4 has the detail.
    The determinism review found this one independently as well.
26. **`BT` is clamped at zero and the division guarded; the reference does neither.** A contract
    with SCR above PCR gives the reference a negative burst tolerance and a class that carried
    nothing gives it `0/0`. Both of ours are the safer answer and neither is the same answer.
27. **A packet that is not a cell breaks a port's counter identity.** `AtmSwitch::arrive`
    increments `cells_dropped` and charges 424 bits to `bits_dropped` without first counting the
    packet as received, so `cells_rcvd == cells_sent + cells_dropped` fails by one for each such
    packet, and the 424 bits are invented for something whose size was never read. It cannot
    happen in a scenario this module builds - a stream has to be wired by hand to produce it -
    and the reference has no answer for it, so it is pinned by a test and left alone rather than
    changed on a guess.
28. **`add_pvc` marks every source connection the host's default.** A host given two PVCs by
    `add_pvc` therefore has two "defaults", which contradicts the comment that says a host has at
    most one. `connection_for` returns the first match, so nothing observable changes today, and
    the scenario parser sets the default explicitly instead - but the invariant is not enforced.
    `AtmSwitch::add_connection` likewise does not check that a `conn_ref` is unique; duplicates
    would share one policer, one queue VC and one counter row. `AtmBuilder::next_ref()` is what
    keeps that from happening, not a check.
29. **`LeakyBucket` keeps its state in `double` seconds.** The kernel's time is integer
    picoseconds, but a bucket's `X` and `LCT` are doubles, so bucket arithmetic loses picosecond
    resolution in a run long enough for the exponent to matter. It is deterministic - the same
    inputs give the same answer on every partition and thread count, which the determinism tests
    check - but it is not the kernel's precision.

The items below were added by the determinism, concurrency and cost review of this branch.
None of them is a correctness defect: they are the cost of the module as measured, and the
places where a model builder's choice - how many statistics, how many partitions, how many
cells in flight - is what decides whether a run is affordable. Items 17, 18, 19 and 25 above
were found by both reviews and are recorded there once.

30. **Writing all five class cell-loss ratios on every cell arrival is the module's largest
    cost.** Measured (section 14.1): the module writes **24.4 statistic samples per cell** and
    retains **670 to 760 bytes per cell** for the whole run, because `op_stat_write` keeps every
    sample. Five of those 24.4 are the class CLRs, four of which cannot have changed; eight more
    are the `1.0` then `0.0` impulse pairs of the four traffic counters. The retention is linear
    in cells x switches and never released, so a long loaded run is memory-bound long before it
    is CPU-bound: 8 switches at 21 000 cells already costs 129 MB. Reducing it means changing
    which samples the statistics carry, which is a fidelity decision and is deliberately not
    taken by a determinism review.
31. **A partitioned ATM run is slower than a serial one, not faster.** Measured (section 14.1) on
    four switches and four flows in a release build: 1 partition / 1 thread is 0.84 s, and
    8 partitions / 8 threads is 9.05 s - 10.7x worse - because `process::NetworkConfig`
    leaves `end_lookahead` at 0, the kernel turns that into `max_run_ahead = 0`, and a 1 s run
    then takes 446 001 windows (one barrier per distinct event time) instead of one. Raising the
    run-ahead to the links' 100 us cuts that to 8 001 windows and the 8-thread time to 1.41 s,
    still 1.7x worse than serial: an ATM scenario of this shape is a narrow chain, about a
    hundred events per window spread over eight partitions, and there is not enough width for
    threads to pay for their barriers. Partitioning this module buys determinism coverage, not
    speed. A wide scenario - many independent host pairs - was not measured. The concrete thing
    to do about it: **this module never calls `op_sim_end`** (checked - there is no call anywhere
    in it, where the reference's switch does call it, for an invalid buffer priority scheme), so
    the run-ahead cap is paying for a guarantee the module does not use. A scenario builder may
    set `end_lookahead` to its smallest cross-partition stream delay and lose nothing; the
    determinism tests in section 13.1 do exactly that, at 1, 50 and 100 µs, and the answers do
    not move. Whether to make that the module's default is a decision for whoever owns
    `process::NetworkConfig`, not for this module's reviewer.
32. **`AtmSwitchProcess::arrival_time_` grows with the cells in the switch and is keyed by packet
    id.** The entry is erased when the cell's last bit leaves, so the map is bounded by the cells
    inside the switch - but a cell still queued when the run ends leaves its entry behind, and
    the per-cell `std::map` insert and erase is one allocation each on the hot path. A small
    ring indexed by a per-cell slot would cost nothing. Related: now that a configured lookup
    delay really is charged, a cell waiting for its lookup when the run ends is in neither a
    queue nor on a port's wire, so `AtmSwitchProcess::cells_in_flight()` does not see it and the
    per-port identity `cells_in == cells_sent + cells_dropped` can be short by the cells in
    lookup. The default lookup is the reference's 1e-10 s since 2026-12-23, so only a cell that
    arrived in the last 100 ps of the run can be missed; the end-to-end conservation tests still
    balance exactly.
33. **The input port of an arriving cell is found by a linear scan of the port table.**
    `arrival_enter` walks `setup_->in_strm` looking for the stream the interrupt came in on, so a
    32-port switch compares up to 32 entries per cell. Measured per-cell cost does not blow up
    (section 14.1 shows 4 to 128 VCs on one egress port costing 1.7x, not 32x, so nothing here is
    quadratic) but the scan is avoidable with a stream-to-port map built in `init`.
34. **`Aal5Reassembler::accept` copies the whole CPCS-PDU out of every cell of a run, where only
    the closing cell's copy is ever read.** `cell.get_packet(cell_fd::payload)` returns a
    `Packet` by value, so a 22-cell PDU costs 22 copies on the receive path instead of one. The
    one-line change — take the copy only when the AUU bit is set — was written, measured and
    **deliberately reverted**: the difference was 0.96 M against 0.93 M events/s and 17.08 against
    17.31 MB, both inside the noise of a shared machine at load average 15, and an unmeasurable
    micro-optimisation to another agent's hot path is not what a review should leave behind. It is
    recorded here so the next person can take it with a proper measurement.
    UNREPRODUCIBLE (2026-12-11, `f9235e29`): the measured variant was reverted and is not in the
    tree, so its side of the comparison cannot be produced.
35. ~~**Five of the eleven `ATM Switch.*` statistic names are ours, not the reference's.**~~
    **WITHDRAWN on 2026-12-17. The claim was wrong, and section 9.3 was right all along: all
    eleven names are the reference's, letter for letter.**

    The error was in the method, and it is worth recording because it is easy to repeat. The item
    was written from a grep of the extracted library for the literal string `ATM Switch.` — the
    group, a dot, the name — which found six. But the reference registers the other five through
    a **dimensioned** registration that takes the group name and the statistic name as **two
    separate arguments**, so the joined string never appears anywhere in the file and a grep for
    it cannot find them. Reading the registrations instead of grepping for the joined name shows
    all eleven: `Cell Latency (secs)`, the six `Traffic Sent`/`Received`/`Dropped` counters in
    their packets and bits forms, `Buffer Usage (packets)`, `Buffer Usage (bytes)`,
    `Queuing Delay (sec)` and `Queue Delay Deviation (sec)`.

    Two further things the withdrawn item got wrong. It said the four `Buffer Usage` / delay names
    exist only in the reference's **IP Interface** group — they exist in both, and the ATM switch
    registers its own. And it said the reference registers the traffic counters at dimension index
    0, one set for the whole switch, against our one set per port: both forms exist in the
    reference, the index-0 ones on its ATM **cloud** device and the dimensioned ones on a switch
    with ports, which is exactly what section 9.3 already says.

    **What survives, and it is the only part that was ever actionable:** the *dimension* still
    differs. The reference dimensions the ten statistics other than `Cell Latency` per **queue**;
    ours are per **port**. And `Cell Latency (secs)` is still a different quantity on each side —
    an input drawn from a distribution there, a measurement here. Section 9.3 states both, with
    the evidence, and is the entry to trust. **Narrowed 2026-12-23:** the dimension is per queue
    now (finding K95, closed), and only `Cell Latency` survives (item 21).

    The lesson for the next fidelity check: **a statistic name that is assembled from parts at
    registration cannot be found by searching for the assembled name.** Grepping the install for
    a joined string proves nothing when it comes back empty.

36. **The AAL5 CRC serialises the whole SDU twice per PDU, once on each side.** `crc_image`
    calls `Packet::to_bytes()`, which allocates and fills a byte vector of the SDU, and the pad
    octets are fed to `crc32_update` one byte at a time in up to 47 separate calls. It is O(SDU)
    per PDU in each direction rather than O(1), which for a 1500-octet SDU is 1500 bytes copied
    and CRC'd twice. This is a consequence of open item 13 (we check a CRC the reference does
    not) and would disappear with it.

### `state_vars` describes our own state (2026-12-17)

This module's `FsmDef::state_vars` (and `temp_vars`) list the members its own classes declare, in
our names and our C++ types — not the reference's state-variable block, which is C in the
reference's header types and identifiers. `sim/CONTRACT.md`'s clean-room rule enumerates what may
be taken from the installation and a declaration is not on that list. The convention is in
`sim/docs/model-authoring.md`; the change and what it was measured against are in
`sim/docs/validation.md` section 28.

## 17. The reference's own ATM models in `refport` (2026-12-22)

This module is written from the reference's behaviour. Separately, `sim/modules/refport` compiles
the reference's own ATM C into the product. This section says how far that has got, and where the
two meet. Line numbers are the reference's own (our copies' are four more).

**The cost, measured.** `sim/tools/opnet/census/atm_closure.py` costs the reference's ATM models
with `port_rank.py`'s closure rule; its outputs are committed beside it
(`census/atm_closure/as-it-stands.*`, and `with-ip-seam-supplied.*` for the what-if in which the
product supplies the 28 IP procedures the ATM files reach). The census puts six models
(`ams_atm_layer_v3`, `ams_atm_sw_v3`, `ams_atm_trans_v3`, `ams_aal_disp_v3`,
`ams_atm_call_control`, `ams_atm_signaling`) in front of the same 70 devices. Re-measured on this
branch after the two support tiers below landed (GCC 15.2 Debug archives, registry 102 names):

| root | files still needed | lines | unresolved | refused | with the IP seam supplied |
|---|---|---|---|---|---|
| `ams_atm_sw_v3` | 1 | 6841 | 0 | 0 | 1 file, 6841 lines |
| `ams_atm_trans_v3` | 1 | 1588 | 0 | 0 | 1 file, 1588 lines |
| `ams_atm_layer_v3` | 1 | 1866 | 0 | 1 | 1 file, 1866 lines |
| `ams_aal_disp_v3` | 6 | 12628 | 0 | 1 | the same |
| `ams_atm_call_control` | 29 | 88967 | 7 | 23 | 4 files, 14286 lines |
| `ams_atm_signaling` | 32 | 93648 | 7 | 25 | 7 files, 18967 lines |

The seven unresolved symbols are the `Oma_Ot_*` table reader the IP group calls; the 23-25 refused
procedures are animation, raw-pointer packet fields (finding K6) and dynamic loading, also all
reached through the IP group. No file of the closure names a bus or radio object type.

**What has landed**, verbatim with provenance under `sim/modules/refport/ref/src`: sixteen support
files, 20574 lines -- tier 1, ten files (`ams_atm_gw`, `ams_atm_sim_attr_cache`, `ams_pk_support`,
`ams_qm_support`, `ams_sscop_support`, `ams_atm_ima_support`, `ams_atm_rte_support`,
`oms_atm_pvc_notif_log_support`, `pnni_gbl_support`, `pnni_rte_notif_log_support`), and tier 2, six
(`ams_atm_api`, `ams_atm_global_support`, `ams_atm_notif_log_support_v2`, `ams_atm_support_v3`,
`ams_tm_support`, `ams_atm_address_support`). Each is driven from a process by
`tests/test_atm_tier1.cpp` and `tests/test_atm_tier2.cpp` (seventeen cases, 224 assertions). One
procedure was refused by name: `ip_support_traf_characteristic_destroy`
(`src/ref_ip_support.cpp`), reached from `ams_atm_api.ex.c:227` and `:230` only for a connection
carrying IP traffic characteristics; since the IP support layer landed (2026-12-24, branch
`sim/ip-support`), the reference's own `ip_support.ex.c` defines it, and the eight further
IP-over-ATM procedures `src/ref_ip_support.cpp` refused, from the same cycle. The reference's own defects found on the way are finding
K90. **No reference ATM process model runs yet**, so no device moves: each of the three cheapest
roots still needs its `FsmDef` table, its attributes (the switch's port and buffer configuration are
compound), the `ams_atm_cell` format -- which this module calls `atm_cell` -- and its ICIs.
`ams_atm_trans_v3.pr.c` compiles under both compilers with no diagnostic; `ams_atm_sw_v3.pr.c`
raises 18 `-Wformat-overflow` and one `-Wmisleading-indentation` under GCC and four
`-Wsometimes-uninitialized` under Clang, none of them read yet.

**Where the two can be run on the same input, they agree.** The reference's `ams_atm_vc_gcra`
(`ams_atm_support_v3.ex.c:6379`) and this module's `LeakyBucket` were run on one nine-cell
sequence with I = 0.25 s and L = 0.125 s, three cells landing exactly on the limit: the same
answer for every cell, `1 0 1 0 1 0 0 1 1`; the standard's inclusive form gives
`1 1 0 1 1 0 1 0 1` (`[atmgcra]`). That is fact F9 confirmed by running the reference's code
rather than by reading it. No disagreement with this module was found, so none is recorded.

**What a partitioned ATM network means for the reference's models (finding K49).** The process
registry answers a pointer attribute only when the caller and the record's node are in one
partition, and aborts by name otherwise. Three reads in the ATM closure take a pointer from a
record found by a discovery:

* `ams_atm_sw_v3.pr.c:4059`, in `ams_atm_sw_nbr_atm_address_find`, runs while the switch configures
  each port (`:1071`, `:1082`, `:1106`): it walks the port's link to the receiver in the
  NEIGHBOURING node, finds that node's `atm_layer` record and reads its `atm_state`. Every ATM
  switch does this for every link at configuration. And it keeps the answer: `:1242` stores
  `&nbr_atm_state_ptr->atm_address` in the port descriptor, and
  `ams_atm_support_v3.ex.c:4754` and `:4770` (`ams_atm_is_direct_neighbor`) dereference it during
  the run -- a read of another node's memory that no registry call mediates.
* `ams_atm_support_v3.ex.c:1361` and `:1390` (`ams_atm_state_info_get`) read the `atm_state` of the
  record found by a discovery filtered on the node of the module passed in. Every caller in the
  installation passes its own module (`ams_atm_call_control.pr.c:2626`, `ams_aal_disp_v3.pr.c:479`,
  `ams_atm_signaling.pr.c:1390`, `ams_ipif_v4.pr.c:5438`) or the connection's application module
  (`ams_atm_api.ex.c:338`), which is on the caller's node. So these two cross nodes only by what the
  procedure allows, not by what its callers do; `[k49]` runs it within one node.

So: with the reference's switch, **every pair of ATM nodes joined by a link must be in one
partition**. A placement that cuts an ATM link stops at t = 0 with
`oms_pr_attr_get (OMSC_PR_POINTER on a record of another partition)`. Lifting that refusal would not
be enough, because of the stored pointer above. And independently of the registry, the support
code keeps network state at file scope that every ATM node writes during the run -- the dynamic
address pool (`ams_atm_address_resolve`, `max_address`, `address_list`), the call-reference counter
`AmsI_Call_Count`, the network cell totals behind the cell loss ratio, the call counters
(`sim/tools/opnet/ref_state_kinds.tsv`, 14 objects of kind `network` in the second tier): finding
K50 marks a model that reaches them network-wide, and a network-wide model is refused in two
partitions. In practice a network built from the reference's ATM models runs in one partition, on
any number of threads; this module's own `atm_switch` and `atm_uni` carry no such restriction.

## 18. The translator, the switch and the layer in `refport` (2026-12-23)

`ams_atm_trans_v3`, `ams_atm_sw_v3` and `ams_atm_layer_v3` are compiled into the product verbatim
and registered (`sim/modules/refport/src/refport_models.cpp`). Their tables were read off the
generated macros by `sim/tools/opnet/pr_fsm_table.py`: 6, 10 and 9 states. `begsim intrpt` is on
for all three, and `endsim intrpt` only for the switch. Each of the 29 compiler diagnostics and 13
flow-gate sites was read. The CMake comment and `tests/flow_gate_baseline.txt` give each one;
three are reference defects, K90 (h)-(j). The state audit marks all three models network-wide:
each reaches the run-wide cell totals of `ams_atm_support_v3.ex.c` (`ams_atm_total_cells_sent`,
`_discarded`). The switch also reaches two SAR buffers that every switch shares
(`ams_atm_sw_v3.pr.c:2622-2623`). So none of the three runs in two partitions.

**The cell.** The reference's cell is `ams_atm_cell`, declared in
`sim/modules/refport/src/atm_formats.cpp` under its own name. Its layout is not our `atm_cell`'s:
the reference keeps the header as one structure field, and that struct also carries the output
port, the three input values and a call reference. The field is a structure field of finding K6
(`packet::FieldDef::structure`, `packet::StructRef`): the packet holds the model's block, copies
it through `ams_atm_cell_fdstruct_copy` on `op_pk_copy` and frees it through `op_prg_mem_free`, and
a model that writes through `op_pk_nfd_access`'s pointer writes the field. Until 2026-12-24 the
block was carried as its bytes, a mechanism of this branch's own beside StructRef; it is gone.
The translator translates VPI and VCI
exactly that way (`ams_atm_trans_v3.pr.c:454-486`, copy lines). `tests/test_atm_models.cpp
[atmcell]` checks the following:
- sizes: 384 bits fresh and 424 once the header is set;
- the struct form: the packet adopts the caller's struct;
- copies: a write lands in the field, and a copy taken before a later write does not see that write;
- the get form: it strips the field.

**What runs (2026-12-23, round 3).** One reference switch carries cells through our kernel. The
node is `atm4_crossconn_adv`'s: `ATM_switch`, `ATM_trans` and `ATM_layer`, four receivers and four
transmitters, and four `Per-Port Configuration` rows named P0-P3. Its far ends are four end
stations on 155.52 Mbit/s duplex links of 1 us. In `sim/modules/refport/tests/test_atm_models.cpp`:
- `[atmrun]`: the node configures.
- `[atmpvc]`: a test process standing in for call control fills the VC table. It is
  `am_pvc_crossconnect` in `tests/atm_models_c_probe.c`, following
  `ams_atm_call_control.pr.c:1225-1304` and the hard-PVX path line by line. Ten cells then cross,
  P0 2/33 to P2 0/44.
- `[atmcells]`: three PVCs, two sources and two sinks. The translation, the slot grid, the
  queueing, ten statistics and the reference's own statistic sentinel are asserted.
- `[atmcells][determinism]`: the same under 1, 2 and 4 threads. The models keep network-wide
  state, so they are refused across partitions.
- `[atmcompare]`: the same cells through this module. Every difference became K94 or K95, and
  since both were fixed here (2026-12-23) the case asserts agreement: every cell reaches its sink
  at the same picosecond on both sides, and all ten queue statistics of both queues are the same
  series, sample for sample in time and value, the reference's deviation sentinel first. Run
  against this module as it was before the fix, it fails 24 of its checks.
- `[atmcompare][determinism]`: our side of that comparison, across 1, 2 and 4 partitions at 1,
  2 and 4 threads, gives the serial run's arrivals and series.

What it took, each piece on our side:
1. `op_ima_obj_selfdesc_characteristic_get` is implemented, no longer refused. The node model's
   self description is carried through the model format at minor 3 (`sim/docs/node-models.md`
   1b), copied onto the node by `instantiate_device`, and answered by
   `kp::op_ima_obj_selfdesc_characteristic_get`. The layer's `Vendor` question (`:258`) gets
   FAILURE on a node with no such characteristic. That is what every caller is written for, and
   none reads the buffers after it.
2. `ATM Parameters` is declared by the general `.pr.m` defaults decoder
   (`src/ref_prm_defaults.{hpp,cpp,inc}`, from the tail-models branch, commit `7bde4ddf`). The test
   adds the node model's three further port rows from the same decoded ops.
3. The layer is created after the switch. It waits for the switch by rescheduling itself for the
   current instant (`ams_atm_layer_v3.pr.c:326-368`), and this kernel orders an instant by source
   module (K72), so a layer with the lower id never leaves t = 0. This is K72's fourth
   consequence.
4. The switch accepts a port only if the far receiver leads, one module on, to a module
   registered as `atm_layer` with an `atm_state` (`ams_atm_sw_nbr_atm_address_find`). Otherwise
   it skips the port without a word. The test's end stations register that way
   (`am_end_register`, as `ams_atm_layer_v3.pr.c:867-878` does).
5. With ports, the switch merges any whose `IMA Group Name` is assigned. A second IMA check is
   scheduled with `op_intrpt_schedule_call` and ends the simulation from inside the scheduled
   procedure, outside any process invocation. That `SimEnded` used to escape the kernel, so the
   shim now stops it there (`run_scheduled_call` in `src/opnet_c_shim.cpp`).
6. Its statistics exist only if declared. The ten per-queue statistics are dimension 1000 and
   `Cell Latency` is undimensioned, both read from `ams_atm_sw_v3.pr.m`'s declaration records. The
   test declares them, because no decoder of `.pr.m` statistic declarations exists yet.

What the stand-in does not reproduce, refused rather than imitated:
- It cross-connects one PVC, not a hard-PVX list.
- It takes the traffic contract as given, not built by `ams_tm_traffic_contract_create`.
- Its QoS is `atm_spvx_conf.pr.c`'s UBR "default" row (`:1163-1228`, `:1708-1840`).
- A port name that is not found is refused, where the reference logs it and skips the row
  (`ams_atm_call_control.pr.c:2759-2770`).
- The switch numbers its ports in reverse discovery order (`ams_atm_sw_v3.pr.c:1271`), so P0 is
  port 3 here. Whether the reference kernel's `op_topo_assoc` order matches ours is not measured.
  No result depends on it, because a PVC names its ports.

`ppCDV`'s units (millisec in the attribute, microsecs in its symbols, seconds in its values) do not
reach this run. The PVC's default request is 1000 and the switch's UBR level holds 0.02, so the
admission test `>=` passes whichever unit is meant. The units are not registered as a finding.

**What supplying the IP group would cost** (measured from `sim/tools/opnet/census/atm_closure/`):
- The two TSVs differ by 25 files and 74,681 lines: 16 in `ip/`, 5 in `mobile_ip/`, 3 in `mpls/`
  and one in `utilities/`. Porting them means taking on 22 more KPs that are refused today: the
  `op_anim_*` drawing, `op_pk_fd_*_ptr`, `op_sar_rsgbuf_seg_insert`, `prg_dl_*` and
  `prg_string_regexp_match`.
- Call control and signaling call none of the 28 symbols directly. Four files reach them:
  `ams_ipif_v4.pr.c` (8), `atm_spvx_conf.pr.c` (6), `oms_basetraf_src.pr.c` (11) and
  `oms_devices.ex.c` (2).
- They are defined in `ip_support.ex.c` (14), `ip_rte_support.ex.c` (8), `ip_rtab_sup_v4.ex.c` and
  `ip_dgram_sup.ex.c` (2 each), and `ip_vrf_table.ex.c` (1).
- A shim would be 28 procedures on our side. Several of them hand back the reference's IP module
  data (`ip_support_module_data_get`), so a shim means mapping onto `sim/modules/ip`'s own state,
  not just supplying stubs.
- With the symbols supplied, call control closes over 4 files (14,286 lines) and signaling over 7
  (18,967).

## 19. The ATM devices' own models in `refport` (2026-12-23)

`ams_aal_disp_v3`, `ams_atm_call_control`, `ams_atm_signaling` and `ams_atm_rte` are compiled into
the product verbatim and registered (`sim/modules/refport/src/refport_atm_devices.cpp`); the last
ships only as a `.pr.m` and is the reference's own `op_mko` output (manifest row `ams_atm_rte` in
`~/netlab-oracles/opnet/generated-pr/manifest.tsv`). Their tables were read off the generated
macros by `sim/tools/opnet/pr_fsm_table.py`: 7, 13, 12 and 4 states. All four have `begsim intrpt`
on and the router alone `endsim intrpt`, as `sim/tools/opnet/prm_attrs.py` reads the `.pr.m`s.
None of the first three declares a model attribute. The router's one, `ATM Routing Parameters`,
holds a field of the public type `atm_load_balancing_parameters`, whose default is not in the model
tree, so the decoder now leaves such a compound undeclared as it already left a public-typed
attribute; the router's own code reads no attribute.

The router's code needs six PNNI support files, compiled with it: `pnni_support`, `pnni_tdb_api`
and `pnni_tdb_translate` (for `pnni_mem_init` and `pnni_support_ptc_mem_create`), and
`pnni_rte_support`, `pnni_rte_djk` and `pnni_sig_support` (for `pnni_rte_routing_protocol_set`).
Call control needs one procedure of the IP group, `ip_support_traf_characteristic_copy`, reached
only for a PVX whose characteristic is named in a network-wide `Traffic Characteristics
Definition`; it was refused by name in `src/ref_ip_support.cpp` beside its `destroy` until the IP
support layer landed, whose `ip_support.ex.c` defines both.

Every compiler diagnostic and flow-gate site was read: the CMake comment and
`tests/flow_gate_baseline.txt` give each. Two are reference defects, finding K120. The state
audit marks the dispatcher (1 object), call control (9) and signalling (6) network-wide, and not
the router: what it reaches is the run's one routing protocol (`config`) and the PNNI pools
(`handle`). The children these models create by name -- the four AAL connection processes and
the SAAL, the three per-call signalling processes, the routing protocol process, `ams_basetraf`
and `atm_spvx_conf` -- are not registered by this step. Call control creates the last two only
when the network has demands (`ams_atm_call_control.pr.c:374-379`, `:1400-1435`).

**What it moves.** The six ATM switches and clouds are D1 and D2 (`sim/docs/node-models.md`,
"The census (2026-12-23)").

**Then IP over ATM and the traffic pair.** `ams_ipif_v4` (shipped) and `ams_traf_gen_v3` and
`ams_traf_sink_v3` (generated by `op_mko`, manifest rows of the same names) are compiled and
registered the same way: 14, 8 and 2 states. Each has `begsim intrpt` on. Their compound
attributes, `ATM IP Parameters` (`ams_ipif_v4.pr.c:573`) and `ATM Application Parameters`
(`ams_traf_gen_v3.pr.c:1783`), are declared at the start of a run with the `.pr.m`'s default rows
when the module does not carry them, and so is the layer's `ATM Parameters`. By default the
generator places an AAL5 UBR call at 250 s for 300 s. IP over ATM calls eight procedures of the
reference's IP routing and QoS support (`ip/ip_rtab_sup_v4.ex.c`, `ip/ip_rte_support.ex.c`,
`ip/ip_support.ex.c`), which read the reference's own IP module data. Until the IP support layer
landed (branch `sim/ip-support`, 2026-12-24) each was refused by name in `src/ref_ip_support.cpp`;
the layer's ported sources now define them. One more, `inet_rte_intf_tbl_access`
(`ams_ipif_v4.pr.c:4377`), was refused there too until the merge with main's `sim/tail-models-2`
(2026-12-24), which carries the reference's own body (`src/ref_ip_rte_view.c`). Two more
flow-gate sites are reference defects, K120 (c) and (d). The state audit marks IP over ATM (6 objects) and
the generator (2) network-wide. The move: `atm_uni_src_adv`, `atm_uni_dest_adv` and
`atm_station_adv` are D1 and D2. At that step IP over ATM completed none of the 41 devices that
name it; since the merge of `sim/ip-support` with main's ATM devices, 23 of them are
model-complete (`sim/docs/node-models.md`).

**Where IP over ATM finds IP's module data (2026-12-25).** In the reference, `ip_dispatch`
registers its process with `"module data", OMSC_PR_POINTER, &module_data` -- the node's one
`IpT_Rte_Module_Data` (`ip/ip_dispatch.pr.c:774`) -- and `ams_ipif_v4` discovers that record by
protocol `ip` and its node (`ams_ipif_v4.pr.c:4333-4334`), reads `module data` from it (:4349) and
dereferences it unchecked (:4370). This product takes the same path: the same discovery, the same
record and the same attribute. Our `ip_dispatch` publishes `module data` as an integer, and the
refport's `oms_pr_attr_get` answers a reference reader of it on a client node of the IP support
layer's bridge with the module data the bridge builds in the reference's layout
(`src/ref_ip_support.cpp`, the `OMSC_PR_POINTER` case; `src/ip_rte_bridge.cpp`). `ams_ipif_v4` is
now such a client (`src/refport_atm_devices.cpp`, as `igrp` and `rrp_mgr` are). Before that, a
node holding it had no bridged module data, the read found none, and the first ATM IP device run
faulted at :4370: the merge with main's ATM devices made `atm_wkstn_adv`, `atm_server_adv` and the
ATM gateways model-complete, and `netlab_device_coverage_tests` ran `ams_ipif_v4` for the first
time. On those devices it now runs past its ARP configuration. `DSLAM_atm8_ip8_adv` holds eight
ports, each with its own call control and IP over ATM, and each IP-over-ATM process looks for THE
call control it is attached to (:4201-4204) and ends the run on finding any number but one
(:4206-4207). This was recorded here until 2026-12-25 as the model's own check finding eight by
node and protocol alone. That reading was wrong: the search names the IP-over-ATM module itself,
and the reference then keeps only processes in modules connected to it
(`utilities/oms/oms_pr.ex.c:473-497`), which is one. Ours finds eight because the C shim drops
that test (finding K173, ours). The eighteen four-port ATM gateways end on the same search for
the same reason, now that our ARP no longer ends them first (finding I23, closed 2026-12-25).
Since K173 closed (2026-12-26) the shim applies that test, each IP-over-ATM process finds its one
call control, and the DSLAM and the eighteen gateways run.

**Reference ATM models whose memory is reclaimed only at process exit.** `ams_atm_layer_v3`,
`ams_atm_sw_v3`, `ams_atm_trans_v3`, `ams_aal_disp_v3`, `ams_atm_call_control`,
`ams_atm_signaling`, `ams_atm_rte`, `ams_atm_dr_v3`, `ams_traf_gen_v3`, `ams_traf_sink_v3` and
`ams_ipif_v4` keep what their initialisation allocates for the run, and none frees it: they have
no termination block, or an empty one (`ams_ipif_v4.pr.c:5867`). LeakSanitizer names all eleven in
`__lsan_default_suppressions` of `sim/modules/model/tests/test_device_coverage.cpp`, and the
layer, switch and translator in `sim/modules/refport/tests/test_ip_encap_v4.cpp`, each with what it
measured.

**The children a call needs.** The router's distance-vector protocol, `ams_atm_dr_v3` (generated,
manifest row of that name), and the five children a signalled call creates by name --
`ams_aal5_conn_v3` and `ams_aal_sscop` from the dispatcher, and `ams_atm_call_src_v3`,
`ams_atm_call_net_v3` and `ams_atm_call_dst_v3` from signalling -- are compiled and registered the
same way: 9, 11, 7, 12, 14 and 9 states. No device names them, so they do not move the census;
they are what a document-built ATM network runs. The router's `ATM Routing Parameters` is now
declared from the `.pr.m` without its five public-typed per-class load-balancing fields, which are
named in `ref_prm_defaults.inc`, and the distance-vector protocol reads its row of it
(`ams_atm_dr_v3.pr.c:1791-1838`).

Running them found two seams and fixed both on our side.
- Call control clears the scenario's `atm_vc_routes_dump` at INIT
  (`ams_atm_call_control.pr.c:2279`) through `prg_tfile_path_get`. That lookup is now answered
  "not found" for a GDF, because a run of this product has no model directories. Every other kind
  is still refused, and so is `oms_sv`'s one GDF, whose caller ignores the answer.
- The distance-vector protocol sets its own module's `failure intrpts` and `recovery intrpts` with
  integer symbols (`ams_atm_dr_v3.pr.c:1844-1856`). The shim read that integer as a string pointer
  and faulted. The write now sets the module's mode (`process::Network::set_fail_mode`). It is
  refused once a failure has been posted, since which modules hear a failure is decided then.

Four more flow-gate sites in these files are reference defects: K120 (e) and (f) in
`ams_atm_call_net_v3`, (g) a misleading indentation there, and none in the other four.

**A document-built ATM network, and how far it runs.** `sim/modules/model/tests/test_atm_devices.cpp`
builds `atm_uni_src_adv`, `atm4_crossconn_adv` and `atm_uni_dest_adv` with `instantiate_device`,
joins them by two 155.52 Mbit/s links, and runs them.
- Every ATM document lists its layer before its switch -- all 70 that hold a layer -- and the
  layer waits for the switch at t = 0 by rescheduling itself (`ams_atm_layer_v3.pr.c:330-372`).
  Under the kernel's old default order that wait never ended, and the branch refused the layer by
  name (`declare_atm_layer`, finding K72). K72 closed on main (#326): the reference's order of one
  instant is the default, and on this branch's merge with it the refusal is deleted.
- Under the reference's order the three leave t = 0 and configure. At 40 ms every module is in the state the case pins: the switch's router has its
  distance-vector child, and the generator and sink wait. It is the same at one, two and four
  threads. One partition only, since every one of these models keeps network-wide state.
- To get there, `sim/modules/refport/src/atm_formats.cpp` now declares the reference's twelve ATM
  ICIs and three of its packet formats (`ams_aal5_cpcs_pdu`, `ams_sscop_pdu`, `ams_atm_dr`). Our
  own connection ICI is renamed "netlab_atm_conn_ici", which closes K91.

**A call completes and its packets arrive (2026-12-24).** With the source's one application
starting its call at 100 ms instead of 250 s, the three now run to 300 ms and the call goes end to
end. At 50 ms the source's call control opens the signalling channel through SSCOP; at 100 ms it
signals SETUP through the switch, and the destination answers. Call control writes the call's
`ATM.Call Setup Time (sec)` at its CONNECT (`ams_atm_call_control.pr.c:2419`). The generator then
sends over the VC, and the destination's sink writes one `ATM.Throughput (pkts)` sample per AAL5
PDU its cells are reassembled into (`ams_traf_sink_v3.pr.c:252`). Measured under
`NETLAB_EVENT_ORDER=lineage`, which is the default order since main #326, GCC 15.2.0 Debug with
ASan and UBSan, on 2026-12-25 with finding K124 in: the call completes at 100.027605 ms,
27.605 us after it starts. The first packet, 727 bits, arrives at 164.944426 ms, and two more
arrive by 300 ms. The run is the same at one, two and four threads. Until K124 the two instants
were 100.043705 ms and 164.968706 ms, later by whole 424-bit slots (finding K124 derives both).
The validation case `atm-uni-svc-call` signals a call on the same three devices at the same
100 ms, with the same setup time on our side. Its capture gives 27.60465021 us on the
reference's kernel and ours 27.60465000 us (`sim/validation/reference/atm-uni-svc-call/opnet.ref`). This
test's packets are its own traffic, which no capture has run, so their instants are this
build's figures, pinned for regression. The case is `netlab_device_coverage_tests "[atm]"`,
"an ATM UNI source's call through the switch completes and its packets reach the destination".

What it took, in the order the run met it:
- **SSCOP's first BGN** sets `PDU Parameters` with `op_pk_fd_set`'s struct form
  (`ams_aal_sscop.pr.c:1383-1385`), which was refused by name. Getting past it needed three things
  this product did not have:
  - a structure field whose size is set per packet. The SSCOP parameters are 56 bits by default
    and sized per PDU type. `op_pk_fd_set`'s struct form now sets the field's size in the packet,
    and `op_pk_nfd_size_set` is implemented (`packet::Record::resize_at`; finding K6).
  - a struct held with its pointers. STAT and USTAT hold a list, which their own copy procedure
    deep-copies (`ams_sscop_sup_pdu_params_copy`). A structure field is the model's block, copied
    and freed through the model's procedures (K6), and `PDU Parameters` is declared as one.
  - the UNI signalling packet formats. `ams_atm_setup_v2`, `ams_atm_call_proceeding`,
    `ams_atm_connect_v2`, `ams_atm_connect_ack`, `ams_atm_release` and `ams_atm_release_complete`
    are declared in `sim/modules/refport/src/atm_formats.cpp` from their `.pk.m`. Their traffic
    contract, AAL and QoS parameters, DTL and node identifiers are structure fields. The other
    four names of `ams_atm_interfaces_v3.h:145-148` (status enquiry, status, restart and its
    acknowledgement) have no `.pk.m` in the installation's `atm` directory, and no source
    compiled here creates them.
- **The first attribute of six ATM ICIs was missing**, which was our mistake. `strings` prints an
  `.ic.m`'s first attribute on its header line, and the declarations were read from the lines
  after it. The six are `aal prohandle` of `ams_aal_handle`, `code` of `ams_aal_request`,
  `primitive` of `ams_if_ici_v2`, `saal prohandle` of `ams_saal_ici`, `dest_addr` of
  `ams_traf_src_handle` and `subtype` of `ams_aal1_parms`. SSCOP sent its first PDU through a
  nil AAL process handle (`ams_aal_sscop.pr.c:1634`).
- **The generator starts a call from a procedure interrupt** (`ams_traf_gen_v3.pr.c:617`), which
  reads its state through `op_sv_ptr`. A refport procedure interrupt ran with no current
  reference process, so `op_sv_ptr` was nil. It now runs as the scheduling process, as finding K8
  says the reference's does (`netlab::refport::run_as_current_process`).
- **`called party address` is a 40-bit plain `integer`** (`atm/ams_atm_setup_v2.pk.m`). The shim
  took 33 to 64 bits as the 64-bit type, which is finding K69's rule for a format that does not
  say, and wrote eight bytes into an `int`. ASan stopped it. The six signalling formats now say
  their integer types (`packet::FormatDef::integer_types_stated`), and the shim believes them.
- **`op_pk_fd_get` had the wrong signature in our shim.** The reference's is untyped, `(pkptr,
  fd_index, value_ptr)` (`op_kp_cover.h:1161-1163`). The field's own type says what `value_ptr`
  points to, as with `op_pk_nfd_get`. Ours read a field type first, which no reference source
  passes, and aborted on the sink's first get of the generator's structure fields
  (`ams_traf_sink_v3.pr.c:238-240`). It now takes the kind from the field.
- **A data VC's `sscop prohandle` is never written**, there being no SSCOP on it. The dispatcher
  ends the run if reading it fails (`ams_aal_disp_v3.pr.c:919-924`). A structure attribute of the
  ATM ICIs with an empty default now reads as nil rather than failing, which is finding K121.
- **The destination's call process records the call's route** for the reference's route display
  (`ams_atm_call_dst_v3.pr.c:959`). That is a GDF written into the network model's directory
  (`oms_ext_file_support.ex.c:140`). A run of this product has no such directory, and
  `prg_tfile_path_get` refuses that kind by name (`sim/modules/refport/src/prg_c_shim.cpp`). The
  reference turns recording off with `atm_spvx_conf`'s `ATM VC Record Routes`, a configuration
  node these three devices do not include. The case sets the same flag
  (`ams_atm_record_routes_set`, `ams_atm_global_support.ex.c:143`) and puts it back after.
- **The per-VC and switch-queue statistics were never written** (finding K122). The two
  descriptors declared no statistic, so each `Oms_Dim_Stat_Reg` met a dimension of 0 and returned
  the nil handle. `ams_atm_layer_v3` now declares the nine `ATM VC` statistics and `ams_atm_sw_v3`
  the eleven dimensioned `ATM Switch` ones, each with the reference's dimension of 1000
  (`sim/modules/refport/src/refport_models.cpp`).
- **A cell carrying a segment was 808 bits** (finding K124). Ours declared the cell's `payload`
  inherited. `atm/ams_atm_cell.pk.m` declares it a packet field of size 0, so the 384-bit segment
  the layer puts there charges nothing. The `[atmcell]` sizes above never set `payload`, so they
  did not show it. The queue manager counted each cell as two and served it for two 424-bit slots,
  and every time and delay of the three devices came out later by whole slots. The reference's
  capture measured 424, and the declaration is now `packet_sized("payload", 0)`.
  `netlab_refport_tests "[k124]"` pins 424 bits with the segment in.

The same three devices are the validation case `atm-uni-svc-call`, run for 10 s with sixteen
compared numbers. Its notes, and the reference capture against which all sixteen pass, are
`sim/validation/cases/atm-uni-svc-call.md`.

## 20. SPVCs: the configuration node and the background traffic in `refport` (2027-01-02)

`oms_atm_spvx_conf` (the `ATM_SPVx_Config` node's root, the reference's own `op_mko` output, manifest
row of the same name), `atm_spvx_conf` (its parser), and `ams_basetraf` and `oms_basetraf_src`
(the pair call control spawns in a node with a demand, `ams_atm_call_control.pr.c:2625-2646`) are
compiled verbatim and registered in `sim/modules/refport/src/refport_atm_devices.cpp`: 1, 10, 6
and 4 states. `sim/tools/opnet/prm_attrs.py` reads the four `.pr.m`s. The node's module declares
the compound attributes the parser reads (`SPVX Demand Sequencing`, `SPVX Start Time Jitter`,
`ATM VC Reports`, `Traffic Characteristics`, `Preferred DTL Configuration`) from the `.pr.m`'s
defaults at the start of a run when the module does not carry them. The other three declare none.

**Both configuration files read as `NOT_USED` (finding K166).** The parser reads `SPVX
Configuration File` and `PVX Configuration File` into 128-byte stack buffers
(`atm_spvx_conf.pr.c:944`, `:3250` in our copy) and compares each with `NOT_USED`. If the
attribute is absent, `op_ima_obj_attr_get` does not write the buffer and the comparison reads
whatever the stack held. `sim/tools/opnet/bulk_import.tsv` measured the parser run alone ending
on "Invalid SPVX configuration file". The node's `.pr.m` declares both files as `NOT_USED`, and
the declaration reaches every module running `oms_atm_spvx_conf`, so the read always writes the
buffer. The C is not changed. When call control creates the parser itself (below), it gives the
parser argument memory, and the parser then reads neither file. `netlab_refport_tests
"[K166]"` pins the declaration.

**Who reads the sequencing mode, and when.** `atm_spvx_conf`'s Init state runs at the node's
begsim, through `oms_atm_spvx_conf`'s invocation. With no argument memory, which is the node's
case, it reads `SPVX Demand Sequencing`'s `Mode` and stores it with
`ams_atm_spvx_setup_mode_set` (`atm_spvx_conf.pr.c:5913-5933`). Each switch's call control reads
it once, in `spawn_basetraf` (`ams_atm_call_control.pr.c:2645`). It reaches that state only after
neighbour notification, which its begsim starts and does not finish. So every begsim, the config
node's included, runs before any call control reads the mode, whatever the begsim order among
nodes (finding K72). With no `ATM_SPVx_Config` in the network, the first call control to reach
`spawn_basetraf` creates `atm_spvx_conf` itself, with argument memory
(`ams_cc_spvx_conf_spawn`, `:1413-1445`; it checks with `oms_pr_process_discover` that no
`oms_atm_spvx_conf` is registered). The parser then skips the mode, and every call control reads
the default 0 (`ams_atm_global_support.ex.c:44`). `netlab_refport_tests "[spvc_order]"` builds
three `atm4_crossconn_adv` in a line, with two SPVCs between the ends, and reads every call
control's `spvx_setup_mode` at 0.5 s in four variants: Mode 1 with the node created last (1),
Mode 1 with the node first (1), Mode 0 (0), and no node (0, with the parser in a call-control
module). Each variant checks that the network's PVX list holds the two SPVCs. The first variant
is repeated at 1, 2 and 4 threads and gives the same result at each. This is read order on our
kernel. The reference's sequential behaviour on the same network is the case
`atm-spvc-setup`, still to be captured.

**The demand's attributes.** The parser reads the demand's `name`, `Connection Description`,
`Source Node Configuration` and `Destination Node Configuration` (`Port`, `VPI`, `VCI`), `SPVX
Type`, `AAL Type`, `Start Time`, `Deletion Time`, `Connection Weight`, `Traffic Contract` and
`Preferred Routes` (`atm_spvx_conf.pr.c:4058-4260`). The `Traffic Contract` row is parsed by
`ams_tm_traffic_contract_parse`. With a configuration node, the parser also reads `Traffic
Characteristics` {`Incoming`, `Outgoing`} in that row. The demand model's own defaults
(`demands/atm_spvx.demand.m`) are not read by this product, so the tests set every one of these
attributes. Their `Traffic Contract` row is `ams_traf_gen_v3`'s default row.

**Diagnostics.** Every compiler diagnostic and flow-gate site of the four files was read, and the
CMake comment and `tests/flow_gate_baseline.txt` name each. None is a new reference defect. The
`-Wmaybe-uninitialized` sites of the optimised build are classified in `CMakeLists.txt` beside
the earlier files'. The state audit marks all four network-wide. The parser holds the network's
VC-end list and its configuration count, and the background source holds its sequence numbers.
Call control now reaches its children's statics, so the shared-object table grows from 63 to 83
objects and stays one group. LeakSanitizer found two leaks of the reference's own, both finding K127. The parser's source-module
lookup does not free its discovery list, and call control never frees the argument memory it gives
the parser it creates. The rest of what the SPVC network's models leave is suppressed in
`tests/test_ip_encap_v4.cpp`, one reference function per line with its measured bytes, citing
finding K50 (b). The parser's `oms_atm_spvx_config` ICI needs no declaration:
`op_ici_create` falls back to the reference's table for it (finding K241,
`src/ref_ici_formats.inc`).
