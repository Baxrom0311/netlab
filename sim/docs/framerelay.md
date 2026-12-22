# Module `framerelay` — Frame Relay as process models

Library `netlab_framerelay`, namespace `netlab::framerelay`. Everything here is a process model on
`netlab::process`: a static FSM table, executives bound by name, and the kernel reached only
through the `op_*` KP layer.

> **The reference's source was read against this module on 2026-12-18** and produced ten
> recorded disagreements, F1-F10 in [`reference-findings.md`](reference-findings.md). Two are
> verified by hand; F1 (the FRAD reads its stream number where the reference dispatches on the
> packet's format) supersedes the lead in `node-models.md` section 4a. That register is
> machine-checked and can only shrink.

This module was written against the behaviour of the reference simulator's Frame Relay model suite,
studied read-only on the server and on the Windows VM. No reference code, text, model file, header
or API symbol is reproduced anywhere in this repository; what is recorded below is behaviour,
structure, attribute names, statistic names, formulas and numbers.

> **The rule this paragraph was written under no longer exists** (noted 2026-12-22, #246). The
> clean-room boundary was withdrawn on 2026-12-18 and restated on 2026-12-20: `sim/CONTRACT.md`
> now permits the reference's source to be read, copied verbatim and adapted, with provenance
> marked. So the sentence above is a true statement about how this module *was* built, and no
> longer a rule it is obeying -- nothing here has to be re-expressed before it may be used, and a
> future change to this module is not bound by it. The one thing `CONTRACT.md` does carry forward
> is the `FsmDef::state_vars` decision, which is why the four 8-grams discussed in section 7 stay
> removed; the justification given there ("the facts that may be taken from the installation are
> enumerated there") points at an enumeration that was withdrawn with the rule.

Sections 1–4 are what the code does. Section 5 is the reference behaviour each decision rests on,
with how it was established. Section 6 is the statistic table. Section 7 is the measured numbers.
Sections 8–10 are what is **not** implemented, ending with a numbered list of open items.

---

## 1. Processes

| Model name | Class | Role |
|---|---|---|
| `fr_access` | `FrAccess` | the access device (FRAD): encapsulation, per-PVC rate enforcement, traffic shaping, per-port serialisation, delivery up |
| `fr_switch` | `FrSwitch` | the switch: per-hop DLCI translation, FECN/BECN marking, the congestion discard ladder, per-port serialisation |

`register_models(Network&)` registers both plus the three formats. Both FSMs are
`init` (forced) → `idle` (unforced), and both take a `begsim` interrupt: without it the FSM would
spend its first stream interrupt entering its initial state and the frame that caused that
interrupt would never be read out of the stream.

`fr_access` stream layout: **discovered, not assumed** (finding F1, fixed 2026-12-20). What arrived
is decided by the packet's format -- an `fr_frame` came from the network, anything else came from
the layer above -- which is what the reference decides it by, and the port an arriving frame
belongs to is read from the topology at initialisation: every stream reaching the module is paired
with the stream leaving it towards the same far-end module, a far end in another node is a network
port and one in this node is the layer above, and ports are numbered by the ascending order of the
input stream indices that reach them. The builder still wires stream 0 to the higher layer and port
*p* to stream *p* + 1; a FRAD wired the way `fr4_station_adv` is wired, ports on 0..N-1 and the
application on N, now works as well.
`fr_switch` stream layout: port *p* is stream *p*.

## 2. The frame

`fmt_name::kFrFrame` (`"fr_frame"`), declared in `formats.hpp`:

| Field | Bits | Note |
|---|---|---|
| `begin_flag` | 8 | charged |
| `DLCI` | 10 | `uint_`, 0–1023 — see deviation FR-D1 |
| `C/R` | 1 | |
| `EA` | 2 | both address-extension bits as one field, as the reference declares them |
| `FECN` | 1 | |
| `BECN` | 1 | |
| `DE` | 1 | |
| `control` | 8 | UI, `0x03` |
| `PAD` | 8 | always charged, value `0x00` |
| `NLPID` | 8 | `0xCC` for IPv4, `0x80` for SNAP |
| `snap_oui` | 24 | present only in SNAP encapsulation — ours, see FR-D2 |
| `snap_pid` | 16 | as above |
| `information` | packet | declarative; the payload travels through `encapsulate()` |
| `FCS` | 16 | |
| `end_flag` | 8 | charged |

The charged overhead is therefore **72 bits (9 octets)** for NLPID encapsulation and 112 bits for
SNAP, both `static_assert`ed in `constants.hpp` against the sum of the field widths. A frame is
built with `make_frame()` or `init_frame()` and its charged size fixed with
`set_abstract_size(fr_header_bits(enc))`, which is the house pattern (`ethernet`'s
`refresh_frame_size`) and keeps the payload from being counted twice.

The Q.922 Annex A two-octet address field is encoded and decoded by `encode_address` /
`decode_address`:

```
octet 0:  DLCI[9:4] (6 bits) | C/R | EA=0
octet 1:  DLCI[3:0] (4 bits) | FECN | BECN | DE | EA=1
```

`encode_address_checked` and the `decode_address` overloads report `AddressErrc::DlciTooWide`,
`Truncated`, `FirstEaSet` and `SecondEaClear`. `tests/test_address.cpp` compares the encoder with a
by-hand layout for **all 1024 DLCI values × 16 combinations of C/R, FECN, BECN and DE**.

## 3. PVCs and switching

DLCI is link-local. `SwitchTable` maps `(incoming port, incoming DLCI) → (outgoing port, outgoing
DLCI)` over an ordered `std::map`, so iteration order never depends on hashing or on pointers.
`add_bidirectional` rolls back a half-built pair rather than leaving one direction installed.

PVCs are static, built from the model. There is no signalling of any kind — see fact F9 and open
item 1.

An **unknown DLCI** is destroyed: the switch writes a log line, counts the frame in
`dropped_no_pvc`, writes the residual-error-rate statistic and destroys the frame. Nothing is
flooded, nothing is answered to the sender and no mapping is learned. The receiving FRAD does the
same with a DLCI that matches none of its PVCs.

## 4. Rate enforcement

`policer.hpp` / `policer.cpp`. For a PVC with CIR, Bc and Be the measurement interval is

```
T = Bc / CIR
```

and the mechanism is a **bit usage counter**, not a token bucket:

1. the frame's whole charged size is added to the counter **first**;
2. if the counter is now **strictly greater than** Bc + Be, the frame is discarded;
3. otherwise, if it is **strictly greater than** Bc, DE is set and the frame is forwarded;
4. otherwise the frame is forwarded unchanged.

The counter is reset to zero at each interval boundary and a discarded frame's bits are **never
refunded**, so once an interval has passed Bc + Be every later frame in that interval is discarded
whatever its size. The interval lattice is anchored at the process's start time, not at the first
frame, and is advanced by integer picosecond division
(`k = (now - interval_start) / interval`), so it cannot drift with the partition or thread count.

**Which of two things drives the lattice is the run's `FR Sim Efficiency Mode`** (finding F13,
2026-12-22), a simulation attribute with the reference's four values and the reference's default:

| value | a policing PVC | a shaping PVC | a zero-CIR PVC |
|---|---|---|---|
| "Timer Management Efficiency" (the default, also when the attribute is absent) and "All Sim Efficiencies" | no Tc timer. `Policer::offer_lazy` closes the interval when the next frame is tested | a Tc timer (ours: F15) | no timer |
| "No Sim Efficiency", "Transmission Efficiency", and **any other string** | a Tc timer every interval; `Policer::offer` and `close_interval` | a Tc timer | no timer (F14) |

Without a timer the conformance test of a frame that finds a boundary behind it writes the
`Bit Usage Counter` the interval reached, **dated at that boundary** and not at the present,
recomputes the lattice from the start time and resets the counter; this is the reference's
`frms_frad_conn_v2.pr.c:1181-1197` and `:1318-1363`, ported, with the lattice in whole picoseconds
where the reference divides doubles. Three consequences, all the reference's and all asserted in
`tests/test_sim_efficiency.cpp`: an idle PVC executes nothing; an interval is reported only if a
later frame is tested, so a run of empty intervals writes no zeros and the last active interval
of a run is never written; and the boundary test is strict, so a frame at exactly `start + k*T` is
the last frame of the interval ending there. What the two modes do **not** differ in, when no frame
is tested exactly on a boundary, is anything else: the two-mode case compares every series of
every module and finds only the policing PVCs' `Bit Usage Counter` different. The reference's
"Transmission Efficiency" - delivering frames without the links - has no counterpart here; the two
values that name it select only what they say about the timer.

With a timer, two things drive the lattice: the per-PVC Tc self-interrupt, and `offer()` itself,
which closes any interval the timer has not got to. Both can land on
the same picosecond, because a frame can be offered at exactly a boundary, and which of the two
interrupts the kernel delivers first depends on the module's object id. `close_interval` therefore
has to recognise an interval `offer()` has already closed: it reports what that interval reached,
leaves the boundary frame's bits in the interval they belong to and does not move the anchor a
second time. Getting that wrong put the interval in progress one T in the *future* for the rest of
the run; see deviation FR-D7 for the one place where the two paths still disagree with the
reference, and `tests/test_review_fidelity.cpp` for the cases that pin it.

**Where the frames wait** (finding F8, fixed 2026-12-20): in a queue per **PVC**, not per port.
Each reference connection process owns its own `frames_to_be_transmitted_lptr`; the port carries
only "am I transmitting" and the list of connections that found it busy, and a completion grants
the port to the head of that list, one frame per grant. A PVC registers once per frame it could not
send, so for ordinary traffic that produces the same order a single port queue would -- the two
part company where the port stalls, because the thing that restarts it is a frame from above, which
belongs to one PVC and sends that PVC's own head, not the port's oldest frame. `tests/test_policing.cpp`
measures a case where the orders differ.

**When the test runs** (finding F4, fixed 2026-12-20): at **transmission start**, not when the
higher layer hands the packet down. A frame from above is only enqueued for its port; the
conformance test is run on the frame at the head when the line is free, which is where the
reference runs it (`frms_frame_transmit_handler`, after `frms_higher_layer_frame_enqueue` has done
nothing but enqueue). Three things follow, and all three are asserted in
`tests/test_policing.cpp`. A frame that arrives while the port is busy is charged to whichever
interval is current when the line is given to it, which for a burst on a slow line is a later one
than it arrived in. A frame that is going to be discarded still occupies queue space and still
delays the frames behind it. And the discard itself ends the reference's handler, leaving the port
free and the queue stalled, so a backlog moves again only on the next thing that calls the handler:
another frame from above or a transmission completing. **Not the measurement interval's timer**
(finding F14, corrected 2026-12-22; this paragraph and the code said otherwise): in the reference
that timer calls the handler for a shaping connection only, and a policing PVC's backlog - with
every PVC registered behind it for the port - waits for the next frame from above, for ever if
none comes. The frame on the line is held in `in_flight_`, out of every queue, in the same way the
switch holds its own.

Parameter classification (`classify()`), matching fact F4:

| Parameters | Mode | T |
|---|---|---|
| CIR > 0, Bc > 0, Be ≥ 0 | `Policed` | Bc / CIR |
| CIR = Bc = Be = 0 | `ZeroCir` | effectively never (`SimTime::max()`) |
| CIR = 0 with a non-zero burst | `ZeroCir` | 1.0 s |
| anything else | `Invalid`, logged, coerced to `ZeroCir` | — |

In `ZeroCir` **every frame is tagged DE and none is discarded**, and no Tc timer is scheduled at
all, because there is no interval to measure over.

**Traffic shaping** is the other mode, and its credit behaves the opposite way round: it starts at
**zero**, is topped up by `Byte Increment` each interval, is capped at `Limit`, and frames **wait**
in a bounded queue instead of being dropped. The automatic values are
`byte_increment = max(Bc/8, 125)` and `traffic_limit = byte_increment + Be/8`. A frame needs
`size / 8` **whole bytes** of credit, truncated, and is released when the credit is greater than
or equal to that, which is what the reference compares.

A shaping PVC is only credit-gated while it is `Policed`. A **zero-CIR** PVC is not, whether
shaping is configured on it or not: it has no measurement interval, so no credit would ever
accrue and the PVC would swallow every frame of the run. The reference's transmit handler tests
for the zero-CIR case *before* it looks at the credit and sends the frame straight out with DE
set, and so does this module. The per-PVC queue bound (`VC Queue Size`) still applies; here 0
means unbounded, which is this module's convention and not the reference's.

Congestion marking at the switch, in the order the reference applies it per arrival: translate the
DLCI → set FECN/BECN → test the discard ladder → enqueue.

* **FECN** is set when the **outgoing** port is congested — the frame is travelling *into* the
  congestion.
* **BECN** is set when the **incoming** port is congested — the frame is travelling *away from*
  it, which is how the notification reaches the sender that is causing the trouble.
* No notification frame is ever generated. Every FECN and BECN rides on a frame that was already
  travelling, which `tests/test_congestion.cpp` asserts by checking that the switch's frames in
  equals frames out plus drops.

The discard ladder uses the reference's six fractions of the per-subqueue buffer capacity:
congested at 0.7, discard DE at 0.8, discard everything at 0.9; and on the way down, stop
discarding everything at 0.7, stop discarding DE at 0.6, uncongested at 0.5.

**There is no hysteresis on discarding**, and an earlier version of this document was wrong to say
there was. Which of the three bands a frame falls in is decided from the buffer's occupancy at the
instant it arrives and from nothing else: a buffer that has been over 0.9 and falls back to 0.85
accepts an unmarked frame again immediately, rather than staying in the discard-everything state
until it drops below `Stop discarding all frames`. That is what the reference does too - its own
`discard_DE_status` and `discard_all_status` flags are written on every decision and read only to
decide whether anything changed, never to decide whether to discard, whatever its attribute
descriptions promise (fact F6). The one pair of thresholds with memory is the congested /
uncongested pair: a port is congested from `Enable congestion status` until it falls below
`Disable congestion status`, and that is the flag that drives FECN and BECN.
`tests/test_review_fidelity.cpp` pins the behaviour from a hand-computed buffer trace, so that
nobody turns it into a hysteresis ladder and quietly stops matching the reference.

---

## 5. Reference behaviour this rests on

Each of these was established read-only: the model sources and attribute records on the server
under `~/opnet_std/std/frelay/` (39 files), and the Windows installation through `~/bin/winrun`.
Nothing from either is reproduced here.

**F1 — the frame format.** The fields are, in declaration order: begin flag (8), DLCI (10, signed,
default −1), command/response (1), extended address (2 — **both** EA bits as one field), FECN (1),
BECN (1), DE (1), control (8), PAD (8, unset), NLPID (8), information (packet, inherited), FCS
(16), end flag (8). The sum is **72 bits**. **Re-verified field by field 2026-12-22 (#246)**
against `frms_frame_fmt.pk.m`: exactly these twelve fields, in this order, with these widths,
summing to 72; `Extended Address` really is one 2-bit field rather than two 1-bit ones, `DLCI`
really is declared signed with default −1, and there really is no SNAP field anywhere in the
format -- which is what makes FR-D2 ours and FR-D1's "signed, default −1" the reference's. Flags **are** charged and the FCS is 16 bits — the
question the task flagged as likely to bite, answered. Only the **two-octet** address form exists:
there is no 3- or 4-octet form anywhere in the suite, so the DLCI is always 10 bits. There are no
SNAP fields at all.

**F2 — policing is per-PVC, and it is a bit usage counter.** It is held per connection, not per
port. The counter is incremented by the frame's total size *before* the comparisons, both
comparisons are strict, and a discarded frame's bits stay in the counter. This is the single most
load-bearing fact in the module and it inverts the usual intuition: see F3.

**F3 — T = Bc/CIR, and the buckets start full.** The interval is Bc/CIR (the source cites
ANSI T1.606a-1992). The counter starts at 0 and is reset to 0 each interval, which means the full
Bc + Be allowance is available in the **first** interval — the task's "do the buckets start full or
empty?" has opposite answers for the two mechanisms: the policing counter behaves as a full bucket,
and the **shaping** credit genuinely starts empty. The first interval timer is scheduled at
`start + T` with the process's start time recorded, so the lattice is anchored at process start.

**F4 — parameter classification.** As tabulated in section 4. In the zero-CIR path the code sets
DE on every frame and never discards. A comment in the reference source claims the opposite ("none
marked DE"); its own code contradicts it, and the code is what runs, so the code is what this
module reproduces.

**F5 — an unknown DLCI is destroyed.** The switch looks up (incoming stream, incoming DLCI); on a
miss it logs, increments a destroyed-frame count, writes the residual-error-rate statistic and
destroys the frame. No flooding, no reply, no learning.

**F6 — the switch's congestion machinery.** Per-subqueue buffer. Read from the raw attribute
records: buffer capacity per subqueue **1,024,000 bits**; enable congestion status **0.7**; start
discarding DE frames **0.8**; start discarding all frames **0.9**; stop discarding all frames
**0.7**; stop discarding DE frames **0.6**; disable congestion status **0.5**; network action on
the DE bit enabled by default. FECN is driven by the outgoing port's status and BECN by the
incoming port's. The discard decision itself reads only the current occupancy: the three status
flags the reference keeps per subqueue are written but never consulted in it, so the `Stop ...`
thresholds change nothing except when those flags are cleared. Only the congested flag is read -
by the FECN/BECN code.

**F7 — the statistic names.** Taken from the registration call sites and macros; the full list is
section 6. The important negative result: there is **no** per-PVC drop count, **no** DE-tagged
count, **no** FECN/BECN count and **no** queue-size statistic. BECN, FECN and DE are 0/1 *status*
series written once per arriving frame, and loss appears only as a residual error rate. The task's
assumed list of statistics is not the reference's list; section 6 says what was done about that.

**F8 — the link types. Half of it is now confirmed, half is still unchecked (2026-12-22, #246).**
The claim is that the reference ships six Frame Relay point-to-point link models (DS0, DS1, E1, E3,
T1, T3) plus an advanced one, with a `DLC Identifier` link attribute defaulting to −1. **The
`DLC Identifier` link attribute is real**: `frms_frad_mgr_v2.pr.c:427` reads it with
`op_ima_obj_attr_get (link_objid, "DLC Identifier", ...)` and `:442` and `:459` write it back, the
FRADs on both sides of a link using it to keep DLCIs locally unique -- so it is an attribute of the
LINK, exactly as claimed. The **six rate variants** are what a review pass could not reproduce. The
local read-only extract contains no link model at all (39 files, none `.lk.m`), and a directory
listing on the VM found exactly **one** `.lk.m` anywhere under the model tree whose path mentions
Frame Relay — the advanced one. The follow-up that would have read that file's attributes came
back with output belonging to another job, so nothing was learnt from it either. Either the six
rate variants live somewhere these two searches did not reach, or they do not exist; until someone
settles it, nothing in this module should rest on F8. Nothing currently does: link data rates here
come from the module's own `port rate` attribute (section 9, open item 13), not from a link model.

UNREPRODUCIBLE (2026-12-10, `926e326f`): an interactive directory listing in the reference VM; the
command was not recorded.

**F9 — there is no LMI.** A search across every file of the suite for LMI, Q.933 and Annex D found
nothing. PVC setup is done with proprietary in-band administrative frames that build the switching
tables at run time. Static PVCs from the model are therefore the faithful design, not a shortcut —
but this module does not implement the administrative-frame mechanism either (open item 1).

**F10 — the DLCI range. The 4096 half is withdrawn (2026-12-22, #246).** Confirmed by reading:
`fr_pvc_conf.pr.c:47` defines `FRC_DLCI_MIN 16` and `:48` `FRC_DLCI_AUTO_ASSIGN -1`, so auto-assign
is −1 and auto-assignment starts at 16. **The "user maximum is 4096" is not substantiated.** There
is no `FRC_DLCI_MAX`, no DLCI maximum in any attribute record, and the only 4096 anywhere in the
suite is `frms_frad_conn_v2.pr.c:504`, the FCS-robustness warning on `Maximum Frame Size` **in
bytes** -- a different attribute measuring a different thing. What the reference actually does is
weaker and stranger than a bound: `frms_frad_mgr_v2.pr.c:431` assigns
`max_dlci_value_in_use + 1` with **no upper limit at all**, so a long enough chain of
auto-assignments walks past 1023 and off the 10-bit field. The deviation FR-D1 rests on this fact
and is restated there.

**F11 — the FSM shapes.** The access model is init → idle with idle looping back through
to-application, enqueue, timer-reset and to-network branches; the switch model is init → idle with
translation, marking and discarding in the arrival branch. The access model only *records*
BECN/FECN/DE; it never throttles on a received BECN. This module does the same, which is why
`tests/test_congestion.cpp` asserts the receiving FRAD offers exactly as many frames after
receiving BECN as its script asked for.

**F12 — padding.** The reference computes a padding byte count for 2-octet alignment but the PAD
field is unconditionally 8 bits of the charged size, so the overhead is a constant 72 bits whatever
the alignment calculation says.

**F13 — the maximum payload** is the maximum frame size in bits minus the empty frame's size, and
that empty-frame size is measured at run time rather than written down — it is 72.

**F14 — the reference segments, and this module does not.** `Maximum Frame Size` is an attribute
of the access device in octets; its **default is 4032**, a value below **262** ends the simulation
(a Frame Relay network has to carry at least a 262-octet frame) and a value above 4096 only warns
that a 16-bit FCS is weak there. A higher-layer packet larger than the maximum payload is **not**
refused: the FRAD puts it in a segmentation buffer, cuts it into maximum-payload pieces, sends
each in its own frame, and the receiving FRAD reassembles them out of a reassembly buffer before
handing the packet up. An earlier version of this document asserted the opposite; deviation FR-D4
says what this module does instead and what it costs.

**F15 — the per-PVC residual error rate is written on every policed frame.** The reference's
conformance test calls one statistics update per frame it tested, which increments a total and (on
a failure) a dropped count and writes `dropped / total` every time. So the series has one sample
per *tested* frame, not one per drop, and a frame refused before the test — an oversize payload —
is in neither the numerator nor the denominator. The zero-CIR path does not call it at all, so a
zero-CIR PVC's series stays empty.

**F16 — the network-wide residual error rate is `1 - (sent - destroyed) / sent`** over one
accumulator shared by every FRAD and every switch, and it is written **when a FRAD receives a
frame**, not when anything is dropped. This module's formula is the same; its accumulator is
per module (FR-D3) and its write points are the drops (FR-D8).

**F17 — the per-connection statistic limit is 1024.** Per-PVC statistics are registered and
written only for connection indices below that.

---

## 6. Statistics

The names and semantics are the reference's, because the validation harness compares them. They
are listed in `stat_name` in `stats.hpp` and `tests/test_registration.cpp` checks that the registry
publishes exactly these 35 and nothing invented.

Per-PVC, local, dimensioned by PVC index (17):

| Name | Written |
|---|---|
| `Frame Relay PVC.Delay (sec)` | per received frame |
| `Frame Relay PVC.Delay Variance` | per received frame; **population variance, divided by n** (Welford summation, reference divisor -- see below) |
| `Frame Relay PVC.Load (bits)`, `.Load (bits/sec)`, `.Load (packets)`, `.Load (packets/sec)` | on handing a frame **to** the network |
| `Frame Relay PVC.Throughput (bits)`, `.Throughput (bits/sec)`, `.Throughput (packets)`, `.Throughput (packets/sec)` | on receiving a frame **from** the network; the bit forms carry the **decapsulated packet**, not the frame (F5) |
| `Frame Relay PVC.Outbound Utilization` | paired with Load; `100 * bits / CIR` (line rate if zero-CIR) |
| `Frame Relay PVC.Inbound Utilization` | paired with Throughput; same formula, over the decapsulated packet's bits (F5) |
| `Frame Relay PVC.BECN Status`, `.FECN Status`, `.DE Status` | 0/1 per received frame |
| `Frame Relay PVC.Residual Error Rate` | this PVC's dropped/tested, once per frame the policer tested (fact F15); empty for a zero-CIR PVC |
| `Frame Relay PVC.Bit Usage Counter` | the value the closing interval reached |

Global (12): `Frame Relay.Delay (sec)`, `.Delay Variance`, `.Load (bits|bits/sec|packets|
packets/sec)`, `.Throughput (bits|bits/sec|packets|packets/sec)`, `.Network Congestion Status`,
`.Residual Error Rate`.

**The delay variance divides by n (changed 2026-12-20, measured).** Both `Delay Variance` series
are what the reference's FRAD writes from `oms_stat_variance_obtain`
(`frms_frad_conn_v2.pr.c:2371-2373`, `:2381-2383`), and that function divides by `sample_count` on
both terms. This was measured rather than read: the function was called inside a running reference
simulation with a hand-fed sample (probe `NLRNGmk.em.c` mode 5, 2026-12-20), and 1..6 gave 0,
0.25, 0.66666666666666696, 1.25, 2, 2.9166666666666661 -- the population variance, where the
unbiased form gives 0.5, 1, 1.667, 2.5, 3.5. Ours used to divide by n-1, so it was a factor
n/(n-1) too large: **2x at the second frame, 1.5x at the third, 10 % at the tenth, under 1 % past
the hundredth**.

UNREPRODUCIBLE (2026-12-20, `8c000a45`): printed by a probe program run in the reference VM
(`NLRNGmk.em.c`) that is not in the tree.

One thing is deliberately **not** copied: the reference's summation,
`sample_sq_sum/n - average*average`. The same probe fed it `1000.0 + 1e-6*i` for i = 0..3 and got
**-1.1641532182693481e-10** -- a negative variance, two orders of magnitude outside the
`(variance > -1E-12)` clamp its own comment says is there to catch exactly that, against a true
variance of 1.25e-12. We keep Welford's summation, so we match its value and not its round-off.
`sim/modules/atm/src/stats.cpp:32-39` already divided by n and clamped; framerelay was the odd one
out. See `reference-findings.md` U3.

UNREPRODUCIBLE (2026-12-20, `8c000a45`): printed by the same probe program (`NLRNGmk.em.c`), which
is not in the tree.

Cloud, local (6): `Frame Relay Cloud.Packet Latency (sec)`, `.Traffic Dropped (packets/sec)`,
`.Traffic Received (bits/sec)`, `.Traffic Forwarded (bits/sec)`,
`.Traffic Received (packets/sec)`, `.Traffic Forwarded (packets/sec)`.

The **local** rate forms (`... (bits/sec)`, `... (packets/sec)`) and the two utilizations are
**square waves as wide as the frame's own transmission time**, which is what the reference writes
and what a "/sec" capture integrates correctly: on the send side the value at the instant the
frame is handed to the line and a zero when its last bit leaves; on the receive side the value at
the instant its first bit arrived and a zero now. The **global** rate forms are instantaneous
spikes instead — a value and a zero at the same instant — which is also what the reference does
with them, deliberately, so that a sample never lands in a closed collection bucket.

`Outbound Utilization` and `Inbound Utilization` carry `100 * bits / drate`, a **percentage**,
where `drate` is the PVC's CIR when it is policed and the port's line rate when it is zero-CIR.
`tests/test_policing.cpp` and `tests/test_review_fidelity.cpp` assert both shapes and the
percentage directly.

**The two directions do not measure the same bits** (finding F5, fixed 2026-12-20). Outbound - Load
and `Outbound Utilization` - is the FRAME: `frms_send_frame_to_network` calls
`frms_frad_conn_load_stat_update` with it (`frms_frad_conn_v2.pr.c:1390`, size taken at `:1545`).
Inbound - Throughput and `Inbound Utilization` - is the PACKET taken out of the `information`
field: the receive path calls `frms_frad_conn_thruput_stat_update` with `appl_pkptr` (`:2376`,
size at `:1588`). The 72 bits of frame overhead are therefore in one direction and not the other,
in the global `Frame Relay.Throughput` series as well as the per-PVC one, and the receive-side
square wave is the payload's serialisation time rather than the frame's (`:1694`, `tx_start_time = curr_time - pk_size/next_link_data_rate`; this document cited `:1692`, a blank line, until 2026-12-22). The only
receive-side call that passes the frame is the background-utilization tracer at `:2259`, which
has put the tracer back into the `information` field first.

**Because the reference has no drop, tag or notification counts, the counts the tests assert are
module counters, not statistics**: `PolicerCounters`, `AccessPvcCounters` and `SwitchCounters`,
reachable from `FrAccess::counters`, `FrAccess::policer_counters` and `FrSwitch::counters`. They
exist for the tests and for debugging. Adding them as statistics would have put names into the
output that the reference does not have, which would break the comparison the names exist for.

---

## 7. Measured numbers

Every figure here came out of a run of this branch's tests; nothing is estimated.

**Audited 2026-12-22 (#246), on `d9358e54`, GCC 15.2.0 and Clang 21.1.8, Debug + ASan/UBSan.**
`netlab_framerelay_tests`: **118 151 assertions in 102 cases**, identical under both compilers and
across three `--order rand` seeds. `ctest -E "collisions|validate_suite"` on the audited tree:
**41 of 41, 0 failed, 1409.54 s**, one run, with no build running into that directory while it read
it.
**Eighty-four** figures and claims in this document were checked against a run on this machine or
against the reference's own source: 24 source citations by line or byte offset, 14 reference
attribute readings, 12 packet-format field widths, 11 compile-time or code constants, 9
pinned test figures, 10 pieces of internal arithmetic, and 4 counts re-run here. **Fourteen were
wrong**, in fifteen places (one wrong fact is stated twice), and are corrected in place, each dated
and each saying what it said before. Seventy were right, including all twelve of the reference
frame's field widths and their declaration order, every one of the six congestion thresholds, the
buffer capacity, `Maximum Frame Size`'s default and both of its bounds, all three `static_assert`ed
frame sizes, the 17/12/6/35 statistic counts, `FRC_DLCI_MIN`, `FRC_DLCI_AUTO_ASSIGN`, and 23 of the
24 reference citations -- including all four byte offsets into `frms_switch_v2.pr.m`, which FR-D10
rests on and which are exact.

UNREPRODUCIBLE (2026-12-22, `053a319f`): the tally of this audit was kept by hand; the list of the
84 items is not in the tree.

One of the fourteen is the kind this audit existed to find. The discard-ladder row said "3 refused
at 9000 bits, 10 queued" where the test asserts `dropped_total() == 2` and `frames_out == 11`.
**Both terms were wrong and their sum was right** -- 3 + 10 and 2 + 11 are both the 13 frames
offered -- so the row's own arithmetic checked out while neither number did. A reader verifying the
row by adding it up would have confirmed it. That is precisely how a document's internal arithmetic
rots silently: the relationship survives a correction that the operands did not.

Two of the fourteen are facts about the reference rather than figures about us, and they are the
ones worth reading: **F10's "user maximum is 4096" does not exist** -- the reference bounds the DLCI
nowhere, and 4096 belongs to `Maximum Frame Size` in bytes -- and **FR-D1 repeats it**. One is a
module divergence and is in the register as **F11**. The other eleven are ours: stale counts, a units
error, a false relationship, two wrong pointers and two superseded policy framings.

Three classes could *not* be re-measured, and are left standing rather than deleted, because
deleting a measured figure loses more than a dated one does:

* **Section 7.1's cost tables** (events, peak `VmHWM`, sample counts, µs-per-frame) came from a
  release build driven by a 180-line measuring program that **is not in this repository**. Nothing
  here can reproduce them, so their arithmetic was checked instead and is sound: 45 B/sample,
  ≈ 49 samples/frame, ≈ 2.2 kB/frame, 9.1 and 3.9 kB/PVC and 1.6 ns/PVC all follow from the
  tabulated numbers. Section 7.1 should be re-taken, or its program committed, before anyone
  depends on the absolute values. **Done 2026-12-22 (#267): the program is committed as hidden
  cases of this module's suite and section 7.1 is re-taken from it; the old tables are kept there,
  labelled.**
* **The 36-run and 9-run digest MD5s** (`ec170f…`, `069052…`) and the digest's shape (22 modules,
  272 series, 11 640 samples, 299 678 bytes, 12 324 lines) came from the same standalone program.
  A published hash whose producer is not in the tree cannot be checked by anyone, which is the
  weakest provenance in this document. **Done 2026-12-22 (#267, finding F12 closed): the digest is
  written by a hidden case of this module's suite, both hashes are re-taken in section 11, and the
  two old values stand there labelled as superseded.**
* **Attribute-record readings taken through the VM** are reproducible and were re-taken where they
  are numeric; see the F6 and F14 notes in section 5.

Figures that ARE pinned by an assertion in this module's suite are verified by the 102-case run
recorded below, because that run passed: the 30/15/55 policing split, the 45 000/55 000 bit totals,
the 9 000-bit interval, 32 184 payload bits, the 4 232-bit IP-over-FR frame and the three-hop
translation all appear as literals in `tests/`. Figures that are narrative rather than asserted are
now dated where they have drifted.

| Figure | Value | Measured by |
|---|---|---|
| Frame overhead, NLPID | 72 bits | `static_assert` in `constants.hpp`; `tests/test_encap.cpp` |
| Frame overhead, SNAP | 112 bits | as above |
| Address codec agreement | 1024 DLCIs × 16 bit combinations | `tests/test_address.cpp` |
| Policing split, 200 kbit/s into CIR 64 kbit/s, Bc 6400, Be 3200, 100 frames of 1000 bits over five intervals | 30 conforming, 15 tagged, 55 discarded; 45 000 bits forwarded, 55 000 discarded | `tests/test_policing.cpp` |
| Forwarded bits per interval under the above | 9000 = Bc + Be − 600 | as above |
| First-interval allowance | 6 conforming, 3 tagged, 3 discarded from a 12-frame burst at t = 0 | as above |
| Hard interval boundary | 7 frames at 0.099 s and 7 at 0.101 s with Bc 6400, Be 0 → **13 conforming, 1 discarded** (this row read "12 through, 2 dropped" until 2026-12-22: the test was rewritten for finding F4 on 2026-12-20, when frames began to be charged as the line takes them, and the row was not) | as above |
| No refund of discarded bits | a 72-bit frame is still discarded after the counter reaches 3200 against Bc 2000 | as above |
| Shaping drain, 30 frames of 125 bytes, auto increment 800 bytes/interval | last frame delivered between 0.4 s and 0.7 s against a burst that ended at 0.145 s | as above |
| Bounded shaping queue of 4 against a 20-frame burst | 4 sent, 16 refused, 0 policed | as above |
| Three-hop PVC with per-hop translation 16 → 100 → 777 | arrives as 777; delay = three 8072-bit T1 serialisations + 1 + 2 + 3 ms, exact to the picosecond | `tests/test_switching.cpp` |
| IP over FR frame size | 4000 payload + 160 IP + 72 FR = 4232 bits | `tests/test_ip_over_fr.cpp` |
| Largest payload at the default `Maximum Frame Size` of 4032 octets | 32 184 bits; one bit more is refused and counted | `tests/test_review_fidelity.cpp` |
| Per-PVC `Residual Error Rate`, 20 frames offered into Bc 6400 / Be 3200 | 20 samples, rising from 0 to 11/20; an oversize payload is in neither term | `tests/test_policing.cpp`, `tests/test_review_fidelity.cpp` |
| Discard ladder, buffer 10 000 bits, 1000-bit frames, 13 offered | **2 refused** at 9000 bits, **11 queued**, 3 marked DE by the network; the 13th is accepted at 8000 bits, which hysteresis would have refused | `tests/test_review_fidelity.cpp` |
| Zero-CIR PVC with traffic shaping configured | 20 offered, 20 sent, all DE, none queued for ever | `tests/test_review_fidelity.cpp` |
| PVC delay with the source 4 ms above its FRAD | 4 ms + two 1000-bit T1 serialisations, exact to the picosecond | `tests/test_review_fidelity.cpp` |
| `Outbound Utilization` of a 1000-bit frame on a 64 kbit/s CIR | 1.5625 %, as a wave 647 668 **ns** wide | `tests/test_policing.cpp` |
| `Inbound Utilization` of a 928-bit packet in a 1000-bit frame arriving on a T1 | 100 * 928 / 1 544 000 % = 0.060104 %, on the span the payload occupied; the same frame's `Outbound Utilization` at its sender is 100 * 1000 / 1 544 000 % = 0.064767 % (F5) | `tests/test_review_fidelity.cpp` |
| IP over FR delay | two T1 serialisations of 4232 bits + two 1 ms propagations, exact to the picosecond | as above |
| Policing of IP traffic, CIR 64 kbit/s, Bc 8464, Be 0, six 4232-bit datagrams 1 ms apart | **4 conforming, 2 discarded; 4 delivered to the far IP layer** (this row read "2 conforming, 4 discarded; 2 delivered" until 2026-12-22; same F4 rewrite of 2026-12-20, same omission) | as above |
| Determinism | bit-identical digest of every statistic sample, scalar, global series and log line for (partitions, threads) ∈ {1,2,4} × {1,4}, on a 4-FRAD / 3-switch network with a DS0 bottleneck, a policed PVC above CIR, a zero-CIR PVC and a shaped PVC | `tests/test_determinism.cpp` |
| Determinism with the kernel's run-ahead open | the same, over (partitions, threads) ∈ {1,2,4,8} × {1,2,4,8} and `max_run_ahead` ∈ {0, one link delay, unbounded}, on a 14-node / 8-PVC / two-bottleneck network, with the build order of the two halves reversed and with each half run alone; 1091 windows pinned vs 441 with the cap lifted (measured 2026-12-22; 1040 and 418 when the review took them), so the regimes really differ | `tests/test_review_determinism.cpp` |
| Module test suite | **102 cases, 118 151 assertions**, all passing; GCC 15.2.0, Debug + ASan/UBSan, measured 2026-12-22 on `d9358e54` | `netlab_framerelay_tests` |

### 7.1 Cost

**Where every figure here comes from (re-taken 2026-12-22, issue #267).** The measuring program is
five hidden cases at the end of `sim/modules/framerelay/tests/test_review_determinism.cpp`, beside
the scenario they measure:

    netlab_framerelay_tests "[measure][cost]"

built with `-DCMAKE_BUILD_TYPE=Release -DNETLAB_SANITIZE=OFF`, GCC 15.2.0, on `1a0b67d8` plus that
file. It replaces a 180-line standalone program that was never committed; what that program
printed is kept at the end of this section, labelled. The scenario is the determinism test's cell
(4 FRADs, 3 switches, 4 PVCs, a DS0 bottleneck), replicated `cells` times, over 2 s of simulated
time, in one partition unless a row says otherwise.

**What to trust.** Events and statistic samples are exact: each scenario is run five times and
required to give the same counts, and three invocations agreed. Resident growth is
`/proc/self/statm` across one run after `malloc_trim(0)`, so it is what that run touched and not a
process peak; it repeated **to the kibibyte** across the three invocations in every row but the
1-cell one (1 640, 1 700 and 1 704 kB). **The rates are not
trustworthy to better than a factor of two, and the partitioned ones not at all**: every rate is
min / median / max of five runs inside one invocation, and the figures below are from the third
invocation (load average 26 to 30), but the second, taken while two builds of mine were starting,
read the 16-cell serial rate at half and the partitioned rates at a sixteenth of what is printed
here. The runs are also short - 1.4 ms to 90 ms - which no timer on a shared machine resolves
well.

| cells | nodes | events | statistic samples | wall ms, min / median / max | events/s, median | resident growth |
|---|---|---|---|---|---|---|
| 1 | 7 | 1 811 | 8 749 | 1.4 / 1.4 / 1.5 | 1.29 M | 1 704 kB |
| 2 | 14 | 3 622 | 17 498 | 2.9 / 2.9 / 3.0 | 1.25 M | 676 kB |
| 4 | 28 | 7 244 | 34 996 | 6.3 / 6.3 / 6.4 | 1.15 M | 1 480 kB |
| 8 | 56 | 14 488 | 69 992 | 14.6 / 14.9 / 15.1 | 0.98 M | 3 196 kB |
| 16 | 112 | 28 976 | 139 984 | 34.9 / 37.0 / 37.7 | 0.78 M | 6 908 kB |
| 32 | 224 | 57 952 | 279 968 | 86.7 / 89.8 / 92.5 | 0.64 M | 14 700 kB |

Events and samples are exactly linear in the node count: every doubling of `cells` doubles both,
exactly. Memory is linear in its *marginal* cost from two cells up - **467 kB per cell, 67 kB per
node** at this frame count, the slope between the 2-cell and 32-cell rows - and the 1-cell row
sits above that line because it is the first network the process builds (5 548 kB is resident
before any network is). The rate falls by half from 1 cell to 32 in this invocation; in the first
it fell to 0.94 M at 16 cells and then read 1.25 M at 32, so **no trend in the rate column is
claimed**. There is no super-linear
sweep in the event count anywhere: no per-packet pass over receivers, no per-packet pass over
connections at the switch (its table is an ordered `std::map`).

Memory per *connection*, with the node count held fixed, is the other half of the picture and the
half that dominates a realistic cloud. Two FRADs facing one switch, N PVCs configured on each
side, no traffic, so this is what *configuring* a PVC costs before it carries anything (resident
growth, median of five; the minimum and maximum are within 1.3 % of it at 256 and 992 PVCs, and
the medians were the same in all three invocations):

| PVCs per FRAD | growth kB, per-PVC statistics on (limit 1024) | growth kB, off (limit 0) |
|---|---|---|
| 1 | 8 | 4 |
| 8 | 92 | 8 |
| 64 | 1 064 | 248 |
| 256 | 5 224 | 1 812 |
| 992 | 21 380 | 8 156 |

Linear in both modes. Each PVC is configured on both FRADs, so the marginal cost is
**≈ 10.8 kB per configured PVC with its own statistic set and ≈ 4.1 kB without** - the per-PVC
statistic limit is worth about 6.7 kB per PVC, and it is the one cost knob a model builder has
here. Note the scale against the node figure above: a FRAD pair at the module's 1024-PVC ceiling
costs as much memory as three hundred nodes of the cell above, so PVC count, not node count, is what sizes a
Frame Relay run.

Both columns are measured deliberately, not as defaults: `AccessConfig::pvc_statistic_limit`
**defaults to 1024** (`config.hpp:84`, `constants.hpp:80`), matching the reference's own
per-connection statistic limit of 1024 (`frms_frad_conn_v2.pr.c:43`, verified line-exact, and fact
F17 in this document), so an unmodified 1000-PVC FRAD has **every one of its 1000 PVCs individually
instrumented and sits in the EXPENSIVE column**. The cheaper column is what a model builder gets by
*lowering* that limit, and the table says what the default costs. Until 2026-12-22 this sentence
said the opposite -- "sits near the cheaper column with only its first 64 PVCs individually
instrumented" -- which was true of a 64 default this module has not had since the limit was raised
to match the reference's; the figure beside it was corrected and the sentence that depended on it
was not. It inverted the conclusion of the table it was explaining. This is the one place in the module where the statistic volume is already
bounded by default; open item 11 is about everywhere else.

Offered load, at 8 cells (56 nodes), every source's frame count multiplied by 1 to 16 (the column
is the busiest source's; a cell offers 300 frames at the first row):

| frames/source | events | statistic samples | resident growth | events/s, min / median / max |
|---|---|---|---|---|
| 120 | 14 488 | 69 992 | 3 408 kB | 1.81 / 1.83 / 1.85 M |
| 240 | 24 912 | 117 152 | 5 168 kB | 1.73 / 1.75 / 1.75 M |
| 480 | 42 544 | 189 904 | 7 880 kB | 1.63 / 1.64 / 1.65 M |
| 960 | 77 792 | 335 776 | 14 244 kB | 1.53 / 1.54 / 1.55 M |
| 1920 | 147 368 | 621 808 | 26 664 kB | 1.40 / 1.45 / 1.46 M |

Sixteen times the offered frames gives 10.2 times the events, because the policers and the DS0
drop the excess - that is the model working, not a saving. Memory follows the **sample count**, at
43 bytes per stored sample between the first row and the last (a `Sample` is 16 bytes; the rest is
vector growth and the per-record name and index). (The first row is the 8-cell row of the table
above run again later in the same process, and its rate reads 1.83 M here against 0.98 M there:
that is the factor of two the rates are not good to.)

The number that governs the memory of a long run is therefore the sample rate, and it is high:
**29 statistic samples per frame offered** (69 992 samples for the 2 400 frames eight cells offer),
retained for the whole run. Much of that is structural rather than chosen: the reference publishes
both the absolute and the per-second form of every load and throughput statistic, and the
per-second form is written as a value followed by a zero at the same instant. Nothing is
downsampled or bucketed, and nothing is written out and freed during a run. Open item 11.

Parallel execution does not pay at this scale, and on a contended machine it costs. 16 cells,
run-ahead unbounded, events/s min / median / max of five:

| partitions, threads | windows | this invocation (load 27.5) | first invocation (load 23.9) | second, during two builds (load 21.2) |
|---|---|---|---|---|
| 1, 1 | 1 | 1.61 / 1.63 / 1.64 M | 1.62 / 1.63 / 1.64 M | 0.78 / 0.80 / 0.81 M |
| 4, 4 | 451 | 1.51 / 1.56 / 1.91 M | 1.41 / 1.61 / 1.71 M | 0.08 / 0.10 / 0.16 M |
| 8, 8 | 405 | 1.65 / 1.69 / 1.81 M | 1.44 / 1.59 / 1.75 M | 0.08 / 0.11 / 0.21 M |

28 976 events spread over 112 nodes and 2 simulated seconds is too little work per YAWNS window
for the barrier to amortise, and when the threads have to wait for a core the barrier is all there
is. This is a property of the scenario size, not of the module; the point of the partitioned runs
here is determinism, and that they deliver.

The one linear per-packet sweep the module has is the inbound PVC lookup: `fr_access` resolves an
arriving frame's `(port, DLCI)` by scanning its PVC list, where the switch would use an ordered
map. Measured with the traffic deliberately on the LAST configured PVC, 20 000 frames, µs per
frame as min / median / max of five - twice, because the first form of this measurement turned out
to be measuring something else:

| PVCs on the FRAD | zero-CIR PVCs: events | µs per frame | policed PVCs: events | µs per frame |
|---|---|---|---|---|
| 1 | 140 005 | 3.37 / 3.38 / 3.41 | 140 815 | 6.05 / 6.17 / 6.24 |
| 8 | 140 005 | 3.36 / 3.37 / 3.39 | 146 485 | 6.35 / 6.43 / 6.44 |
| 64 | 140 005 | 3.47 / 3.47 / 3.48 | 191 845 | 7.48 / 7.52 / 7.77 |
| 256 | 140 005 | 4.27 / 4.30 / 5.08 | 347 365 | 12.5 / 13.5 / 15.8 |
| 992 | 140 005 | 35.6 / 36.0 / 37.2 | 943 525 | 60.5 / 61.6 / 64.1 |

Three things, none of which the section said before:

* **An idle policed PVC is not free.** A PVC with a CIR runs its interval timer whether or not it
  carries a frame: the event count grows by exactly 20 per PVC per simulated second (two FRADs, ten
  100 ms intervals each; `(943 525 - 140 815) / (991 x 40.5 s)`), so at 992 PVCs 85 % of the events
  of this run are timers of PVCs that carried nothing. With zero-CIR PVCs, which have no interval,
  the event count is the same at every size and what is left is the lookup.
  **This is ours and not the reference's default** (read 2026-12-22, finding F13): the reference
  runs a Tc timer on every PVC only under `FR Sim Efficiency Mode` = "No Sim Efficiency". Its
  default is "Timer Management Efficiency", under which a policing PVC schedules no timer at all
  and closes its interval lazily when the next frame arrives, so an idle PVC there costs nothing.
  **Fixed 2026-12-22**: that mode is implemented and is the default; see the end of this section.
* **The lookup is not what grows, and the table above does not measure it** (settled 2026-12-22;
  what stood here said the lookup cost 43 ns per PVC above 256 PVCs, "a cache effect is the obvious
  candidate; that was not investigated"). `netlab_framerelay_tests "[measure][lookup]"` runs the
  same network three more ways: with the traffic on the FIRST PVC, which the scan finds at once;
  with per-PVC statistics off (`pvc_statistic_limit` 0); and with no traffic at all. Release build
  without sanitizers, GCC 15.2.0, on `a333df24` plus that case, median of five runs each, load
  average 7.8 to 8.6 on 32 cores, the second of two invocations (the first, at load 11 to 13, read
  the same to 3 %):

  | PVCs | no traffic, statistics on: wall ms min / median / max | no traffic, statistics off: ms | µs per frame, traffic on first PVC | on last PVC | on last PVC less the no-traffic run | statistics off: first | last |
  |---|---|---|---|---|---|---|---|
  | 256 | 13.092 / 13.154 / 14.246 | 0.860 | 3.781 | 3.944 | 3.29 | 2.967 | 3.159 |
  | 384 | 27.921 / 28.230 / 28.540 | 1.424 | 4.515 | 4.790 | 3.38 | 3.000 | 3.235 |
  | 512 | 49.532 / 50.630 / 52.772 | 2.025 | 5.596 | 5.916 | 3.38 | 3.029 | 3.322 |
  | 640 | 88.611 / 91.097 / 92.269 | 2.768 | 7.935 | 8.227 | 3.67 | 3.079 | 3.442 |
  | 768 | 173.674 / 175.327 / 183.304 | 3.615 | 11.969 | 12.292 | 3.53 | 3.075 | 3.487 |
  | 896 | 303.120 / 307.481 / 315.193 | 4.532 | 19.001 | 19.362 | 3.99 | 3.200 | 3.607 |
  | 992 | 448.844 / 460.181 / 463.836 | 5.410 | 25.994 | 26.776 | 3.77 | 3.208 | 3.704 |

  Three readings. **The scan costs about 0.5 µs a frame at 992 PVCs** - the difference between the
  traffic being on the last PVC and on the first, 0.78 µs with statistics on and 0.50 with them off
  - which is 0.5 to 0.8 ns per PVC and linear. **What grows is paid once, before the first frame:**
  the same network with no traffic takes 460 ms at 992 PVCs, which over 20 000 frames is 23.0 of
  the 26.8 "µs per frame", and taking it off leaves 3.3 to 4.0 µs at every size. **And that one-off
  cost is registering the statistics**: with them off it is 5.4 ms. It is worse than quadratic in
  the statistic count - 3.9 times the PVCs cost 35 times as long - and the cause is in the kernel
  layer, not here: `ProcessorModule::stat_reg` (`sim/modules/process/src/module.cpp`) looks for an
  existing registration by walking every statistic the module already has and comparing owner,
  name, index and scope, so registering n statistics makes n^2 / 2 string comparisons, and a FRAD
  with 992 PVCs registers 16 864. Any module that registers statistics per connection pays this;
  it is 13 ms at 256 PVCs and nobody would have seen it below that. **It is not fixed here** - an
  index in `stat_reg` is a change to every model's start-up and belongs in its own pull request.
  Open item 12 is corrected to match.
  **Fixed 2026-12-22** in that pull request; the figures after it are at the end of this section.
* **The policed column's first row is 6.2 µs where the zero-CIR column's is 3.4 µs for the same
  work** (140 815 events against 140 005). The same policed row read 3.4 µs in the first
  invocation, when it ran before the 992-PVC scenarios instead of after them. So the absolute level
  of this table moves by a factor of two with what the process did earlier, and only the shape
  within a column is offered as a result.

**Both of those were fixed on 2026-12-22, and this is the same measurement after.** The tables and
the three readings above are kept as the record of what was found; they describe `afcd41ae`.

*The statistic registration is indexed.* `ProcessorModule::stat_reg`, `stat_obj_reg`, `find_stat`
and `find_obj_stat` look the (owner, name, index, scope) tuple up in an `unordered_map` beside the
vector instead of walking the vector; the vector is still the only order there is, so handles,
the results file and every digest are what they were (byte-identical before and after: this
module's two-cell digest, `netlab-validate`'s JSON and CI reports for the ten suite cases, and
`run-stats` for all eleven cases). `netlab_framerelay_tests "[measure][lookup]"`, Release build
without sanitizers, GCC 15.2.0, five runs each, one invocation each; "before" is `afcd41ae` at load
average 35.3 to 45.3 and "after" is `b87c9b6c` at 23.3 to 24.8, both on 32 cores with
other agents' work running, so the "before" column is not the quiet-machine table above re-read
but the same case re-run on the day:

| PVCs | per-PVC statistics registered on each FRAD | no traffic, before: wall ms min / median / max | after | µs per frame, traffic on last PVC, before | after | on first PVC, before | after |
|---|---|---|---|---|---|---|---|
| 256 | 4 352 | 15.024 / 15.108 / 18.183 | 3.280 / 3.384 / 3.693 | 4.081 | 3.483 | 3.907 | 3.293 |
| 384 | 6 528 | 32.312 / 32.453 / 32.543 | 4.923 / 4.935 / 5.034 | 5.003 | 3.642 | 4.767 | 3.413 |
| 512 | 8 704 | 56.124 / 57.125 / 57.527 | 7.231 / 7.335 / 7.383 | 6.280 | 3.807 | 5.964 | 3.482 |
| 640 | 10 880 | 96.793 / 101.076 / 105.739 | 9.530 / 9.546 / 9.551 | 8.660 | 3.959 | 8.206 | 3.596 |
| 768 | 13 056 | 185.320 / 196.129 / 199.828 | 11.223 / 11.258 / 11.395 | 12.775 | 4.109 | 12.354 | 3.688 |
| 896 | 15 232 | 317.494 / 321.982 / 327.330 | 13.122 / 13.217 / 13.642 | 19.482 | 4.257 | 19.410 | 3.774 |
| 992 | 16 864 | 453.465 / 454.126 / 463.224 | 15.904 / 15.998 / 16.094 | 26.638 | 4.403 | 26.101 | 3.892 |

Start-up at 992 PVCs went from 454 ms to 16.0 ms, and it is now linear in the statistic count as
far as this measures (3.9 times the PVCs cost 4.7 times as long; with statistics off it is 5.6 ms,
unchanged). The per-frame figure, which was that start-up divided by 20 000 frames, is 3.9 to
4.4 µs at 992 PVCs where it read 26 - and the 0.5 µs between the first PVC and the last, the scan
itself, is what it was.

*An idle policed PVC is free.* The default is now the reference's "Timer Management Efficiency"
(finding F13, section 4), in which a policing PVC has no Tc timer. `"[measure][cost]"`, same
build, on `89d72806`:

| PVCs on the FRAD | zero-CIR PVCs: events | policed PVCs: events, before | after |
|---|---|---|---|
| 1 | 140 005 | 140 815 | 140 005 |
| 8 | 140 005 | 146 485 | 140 005 |
| 64 | 140 005 | 191 845 | 140 005 |
| 256 | 140 005 | 347 365 | 140 005 |
| 992 | 140 005 | 943 525 | 140 005 |

The event counts are exact and do not depend on the machine. The µs-per-frame figures of that
invocation are not published: it ran at load average 70 beside two of this branch's own builds,
and read 8 to 14 µs where a quiet machine reads 3.4.

UNREPRODUCIBLE (2026-12-10, `9dc2ba13`): everything quoted below is this section as it stood
before, from a 180-line measuring program that was not committed (`VmHWM` peaks, one scenario per
process). Its event and sample counts per cell are half again as large as the committed harness
measures on the current code (2 725 and 12 257 against 1 811 and 8 749), so its scenario or the
module differs; the derived figures in it (591 kB per cell, 85 kB per node, 9.1 and 3.9 kB per PVC,
45 bytes per sample, 49 samples per delivered frame, 2.2 kB per frame, 715 000 / 838 000 / 559 000
events/s, 1.6 ns per PVC scanned) follow from its own tables and from nothing that can be run.
Kept because it was published; nothing above rests on it.

> Measured on the project server (32 shared cores, load average 49–54 during these runs, so the
> absolute rates are a floor and not a best case), with a release build and **no** sanitizers —
> `-DNETLAB_SANITIZE=OFF -DCMAKE_BUILD_TYPE=Release`, one scenario per process, `VmHWM` for the
> peak. The scenario is the same cell as the determinism test (4 FRADs, 3 switches, 4 PVCs, a DS0
> bottleneck), replicated `cells` times, over 2 s of simulated time. The measuring program is not
> in the repository; it is 180 lines against the module's own test harness.
>
> | cells | nodes | events | wall s | ev/s | peak kB | statistic samples |
> |---|---|---|---|---|---|---|
> | 0 (no network) | 0 | 0 | — | — | 4 736 | 0 |
> | 1 | 7 | 2 725 | 0.003 | — | 5 816 | 12 257 |
> | 2 | 14 | 5 450 | 0.008 | — | 6 272 | 24 514 |
> | 4 | 28 | 10 900 | 0.037 | — | 7 120 | 49 028 |
> | 8 | 56 | 21 800 | 0.066 | — | 9 620 | 98 056 |
> | 16 | 112 | 43 600 | 0.061 | 715 000 | 14 492 | 196 112 |
> | 32 | 224 | 87 200 | 0.299 | — | 24 156 | 392 224 |
>
> Events and samples are exactly linear in the node count: every doubling of `cells` doubles both,
> exactly. **Memory is affine, not proportional** -- the table's own 0-cell row is a 4 736 kB
> baseline, so peak memory does not double when `cells` does (1 -> 2 cells moves it by 456 kB, not by
> 5 816). What is linear is the *marginal* cost, **591 kB per cell / 7 nodes ≈ 85 kB per node** at
> this frame count, taken as the slope between the 1-cell and 32-cell rows. Until 2026-12-22 this
> sentence said "every doubling of `cells` doubles all three", which the table it introduces
> contradicts. There is no super-linear sweep anywhere: no per-packet pass over receivers, no
> per-packet pass over connections at the switch (its table is an ordered `std::map`).
>
> `ev/s` is given only for the 16-cell row: below that the run is too short (3–66 ms) to time
> against this machine's noise.
>
> Memory per *connection*, with the node count held fixed, is the other half of the picture and the
> half that dominates a realistic cloud. Two FRADs facing one switch, N PVCs configured on each
> side, no traffic, so this is what *configuring* a PVC costs before it carries anything (one
> process per row, `VmHWM`, baseline 4096 kB with no network built):
>
> | PVCs per FRAD | peak kB, per-PVC statistics on | peak kB, off |
> |---|---|---|
> | 1 | 4 880 | 4 860 |
> | 8 | 4 932 | 4 992 |
> | 64 | 5 900 | 5 372 |
> | 256 | 9 456 | 6 940 |
> | 992 | 22 856 | 12 584 |
>
> Linear in both modes. Each PVC is configured on both FRADs, so the marginal cost is
> **≈ 9.1 kB per configured PVC with its own statistic set and ≈ 3.9 kB without** — the per-PVC
> statistic limit is worth about 5 kB per PVC, and it is the one cost knob a model builder has here.
> Note the scale against the node figure above: a FRAD pair at the module's 1024-PVC ceiling costs
> more memory than a hundred idle nodes, so PVC count, not node count, is what sizes a Frame Relay
> run.
>
> Both columns are measured deliberately, not as defaults: `AccessConfig::pvc_statistic_limit`
> **defaults to 1024** (`config.hpp:84`, `constants.hpp:80`), matching the reference's own
> per-connection statistic limit of 1024 (`frms_frad_conn_v2.pr.c:43`, verified line-exact, and fact
> F17 in this document), so an unmodified 1000-PVC FRAD has **every one of its 1000 PVCs individually
> instrumented and sits in the EXPENSIVE column**. The cheaper column is what a model builder gets by
> *lowering* that limit, and the table says what the default costs. Until 2026-12-22 this sentence
> said the opposite -- "sits near the cheaper column with only its first 64 PVCs individually
> instrumented" -- which was true of a 64 default this module has not had since the limit was raised
> to match the reference's; the figure beside it was corrected and the sentence that depended on it
> was not. It inverted the conclusion of the table it was explaining. This is the one place in the module where the statistic volume is already
> bounded by default; open item 11 is about everywhere else.
>
> Offered load, at 8 cells (56 nodes), frames per source from 120 to 1920:
>
> | frames/source | events | peak kB | statistic samples |
> |---|---|---|---|
> | 120 | 21 800 | 9 592 | 98 056 |
> | 240 | 37 480 | 11 768 | 161 600 |
> | 480 | 67 824 | 16 328 | 281 784 |
> | 960 | 125 032 | 26 096 | 503 328 |
> | 1920 | 206 320 | 42 836 | 853 304 |
>
> Sixteen times the offered frames gives 9.5 times the events, because the policers and the DS0
> drop the excess — that is the model working, not a saving. Memory follows the **sample count**, at
> 45 bytes per stored sample (a `Sample` is 16 bytes; the rest is vector growth and the per-record
> name and index).
>
> The number that governs the memory of a long run is therefore the sample rate, and it is high:
> **≈ 49 statistic samples per frame delivered end to end** (98 056 samples for 2 008 frames through
> the first switch), i.e. about **2.2 kB of statistic storage per frame, retained for the whole
> run**. Two thirds of that is structural rather than chosen: the reference publishes both the
> absolute and the per-second form of every load and throughput statistic, and the per-second form
> is written as a value followed by a zero at the same instant, so one frame on one PVC writes six
> local samples on the way out and six more globally, and the same again on the way in, plus the
> switch's six cloud samples per hop. Nothing is downsampled or bucketed, and nothing is written out
> and freed during a run. A run thirty times as long as this one with traffic throughout would hold
> on the order of a gigabyte of samples. Open item 11.
>
> Parallel execution does not pay at this scale: 16 cells give 715 000 ev/s at one partition,
> 838 000 at (4 partitions, 4 threads) and 559 000 at (8, 8) — best of three each, on a loaded
> machine. 43 600 events spread over 112 nodes and 2 simulated seconds is too little work per YAWNS
> window for the barrier to amortise. This is a property of the scenario size, not of the module;
> the point of the partitioned runs here is determinism, and that they deliver.
>
> The one linear per-packet sweep the module does have is the inbound PVC lookup: `fr_access`
> resolves an arriving frame's `(port, DLCI)` by scanning its PVC list, where the switch would use
> an ordered map. Measured with the traffic deliberately on the LAST configured PVC, 20 000 frames,
> best of three:
>
> | PVCs on the FRAD | µs per frame |
> |---|---|
> | 1 | 5.35 |
> | 8 | 5.36 |
> | 64 | 5.50 |
> | 256 | 5.82 |
> | 992 | 6.99 |
>
> That is **1.6 ns per PVC scanned**, so at the module's own ceiling of 1024 PVCs the scan is about
> a quarter of the per-frame cost and below a hundred PVCs it is not measurable. Open item 12.

The whole repository's test suite, from this branch, with ASan and UBSan on (the default):

```
GCC    100% tests passed, 0 tests failed out of 30   Total Test time (real) = 2393.71 sec
Clang  100% tests passed, 0 tests failed out of 30   Total Test time (real) = 1697.52 sec
```

**Those two lines are of their date and are no longer the suite.** `ctest -N` reports **43 tests**
on `c33069f9` (2026-12-22), so "out of 30" describes a repository that has since grown by thirteen
targets; the same applies to every "of 30" in section 11. They are kept as the reading they were,
not restated as current.

**And this is a defect by construction, not an oversight** (generalised 2026-12-22, #244). A
repository-wide suite size inside a per-module document goes stale whenever *any other* module adds
a test -- an event this document cannot observe and no assertion can catch, because no assertion
reads prose. Three documents carried one: `atm.md` (30, three times), this one (30) and
`ui-canvas.md` (35). All three now say so beside the number. The durable fix is not to re-measure
them but to stop quoting a tree-wide count in a module document at all: what belongs here is this
module's own suite, which an assertion *can* pin, plus a pointer to run `ctest -N`.

Both from build directories configured and built from scratch on this branch. The wall times are
not comparable with anything: this machine runs several builds at once and its load average was
between 13 and 64 while these ran. One earlier GCC run of the same 30 tests reported
`netlab_validate_case_eth_coax_collisions` as a **timeout at 2400.27 s** against that test's
2400 s ctest limit, and the run recorded above passed the same test at 2393.69 s. Nothing in this
module touches `sim/modules/validate`, and the Clang runs passed it at 1697 s and 2327 s — but
that case is within a second of its limit under load, which is worth someone's attention and is
not this module's to fix.

The module's own suite was also run with Catch2's `--order rand` under three different seeds
(1, 2, 3): the same **102 cases and 118 151 assertions** pass every time, so no case depends on
another's state or on a seed. Until 2026-12-22 this paragraph said 80 cases and 115 899 assertions
while the table above it said 97 and 118 053 -- two figures for the same measurement, in the same
section, neither of them current. Both are now the measured number, and both say which build it
came from.


Both builds are warning-free under `-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror`.

A thread-sanitizer build has since been run as part of the determinism review (see section 11);
the figures for all three configurations are recorded there.

A clean-room self-check compared every file of the module and this document against every file of
the reference's Frame Relay directory and its `frms_*` headers, as n-grams of alphanumeric tokens
with comments and string literals included (44 266 tokens here against 135 476 distinct reference
8-grams). **Five** 8-grams are shared, **two** 10-grams, and **no** 12-gram:

* `stop discarding all frames stop discarding de frames` — two consecutive attribute names in a
  list. Attribute names are facts and are meant to match.
* four overlapping 8-grams inside `fr_switch`'s `state_vars` list, which named the reference's
  three per-subqueue status flags with their C declarations. **ANSWERED 2026-12-17: it does not
  stay.** The convention was house-wide — `ip`, `ospf`, `bgp`, `eigrp`, `rip`, `ethernet`, `isis`,
  `mpls`, `atm`, `udp` and `arp` all did the same, twenty-one lists in ten modules — and
  `sim/CONTRACT.md`'s clean-room rule settles it: the facts that may be taken from the
  installation are enumerated there and a *declaration* is not one of them. Every list now names
  what our own class holds, in our names and types; this module's three flags are
  `std::vector<bool> congestion_`, `discard_de_` and `discard_all_`, which is what the code has
  always called them. The four 8-grams are gone with them. See sim/docs/model-authoring.md.

The module adds no `op_*` or `OPC_*` name of its own: every one it uses is already defined by
`netlab::process`'s KP compatibility layer.

---

## 8. Deviations from the reference

* **FR-D1 — the DLCI is an unsigned 10-bit field, range 16..1007 for user PVCs.** The reference
  declares it signed with a default of −1 and **bounds it nowhere at all** -- not at 4096, which is
  what this bullet said until 2026-12-22 and which belongs to a different attribute entirely (fact
  F10): its field widths charge size without bounding values, and its auto-assignment simply takes
  `max_dlci_value_in_use + 1` without a ceiling. This repository's `packet::Record` enforces a
  declared width, so a DLCI outside 0..1023 is refused at the point of setting rather than
  silently truncated. `kDlciAutoAssign = -1` still exists as a configuration value; it never
  reaches a frame.
* **FR-D2 — SNAP encapsulation (RFC 2427 §7) is ours.** The reference has no SNAP fields at all.
  `Encapsulation::Snap` adds 24 bits of OUI and 16 of PID, giving 112 bits of overhead, and is off
  by default so that a model configured like the reference's behaves like the reference's.
* **FR-D3 — the residual error rate is per module, not network-wide.** The reference keeps one
  global sent/destroyed pair for the whole network. A counter shared across partitions would make
  sample values depend on the interleaving, which `sim/CONTRACT.md` forbids, so each module writes
  its own running ratio. Per-PVC rates are identical to the reference's; the global series differs
  whenever more than one module drops frames. **The formula itself is the reference's**, in both
  writers: `1 - ((sent - destroyed) / sent)`, destroyed over SENT, with a destroyed frame in the
  numerator and not in the denominator (`frms_support_v2.ex.c:189`). That makes the series
  deliberately unbounded above 1, which the reference's own comment at `:180-188` explains -- it is
  a lower bound on loss, "assuming that all the frames that are not yet delivered will not be
  destroyed", and not a fraction of the offered traffic. Until finding F3 was closed on 2026-12-19
  only `FrSwitch::write_rer` used that form; `FrAccess::write_global_rer` divided by
  `sent + destroyed`, so the two writers of this one statistic disagreed with each other and this
  paragraph was true of one of them.
  **The switch's own `rer_sent_` is not an extra count on top of this** (finding F9, rejected
  2026-12-20). The reference's switch increments only `num_frames_destroyed` and relies on the
  FRAD to fill in the shared `num_frames_sent`; ours has no shared pair, so each switch counts
  its own arrivals and divides by them. Measured: on a two-switch chain where only the first
  discards, the value written is destroyed over the frames the FRAD sent -- the reference's own
  number -- and on a lossless chain neither side writes a sample at all. Taking the increment
  away would silence the switch's series, because `write_rer` returns on a zero denominator.
* **FR-D4 — no segmentation.** A payload that will not fit in `Maximum Frame Size` is refused and
  counted (`frames_oversize`), not fragmented. **The reference does fragment** — it holds a
  segmentation buffer per connection, cuts an oversize packet into maximum-payload pieces and
  reassembles them at the far end (fact F14) — so this is a real behavioural gap, not a
  configuration the reference also refuses. An earlier version of this document claimed the
  reference does not fragment; that was wrong. What it costs: a model whose higher layer offers
  packets larger than `8 * Maximum Frame Size - 72` bits loses them here and would see them
  delivered, in several frames and with a larger total charged size and a later delivery time,
  there. `Maximum Frame Size` now defaults to the reference's own 4032 octets, so the limit is
  32 184 payload bits before anything is refused. Open item 11.
* **FR-D5 — `Frame Relay.Network Congestion Status` is written only on change.** The reference
  writes it on every evaluation — per arriving frame in `frms_switch_subq_insert_status`, again in
  `frms_switch_subq_congestion_param_update`, and again when an ECN bit is set. Writing it on
  change keeps the series meaningful at high load and is what `tests/test_congestion.cpp` asserts;
  a validation comparison against the reference's sample stream for this one statistic differs in
  sample count, not in value. **The "not in value" half was false until 2026-12-20** (finding F7):
  the value written was the OR of this switch's latched per-port flags, where every one of the
  reference's twelve write sites passes the occupancy band of the ONE buffer just evaluated — and
  the site under `Enable congestion status` passes FALSE while the flag that drives FECN and BECN
  stays TRUE, so the statistic and the flag disagree there on purpose. The value is now that band.
* **FR-D6 — there is no destination-to-DLCI resolution.** See open item 2.
* **FR-D7 — with a Tc timer, a frame offered at exactly a Tc boundary can land in the interval
  that is opening.** *Narrowed 2026-12-22 (finding F13).* The reference runs either a Tc timer
  *or* the lazy timer-efficiency path, never both, and the lazy path tests `now > boundary`
  strictly. This module now does the same: in the default mode there is no timer and
  `Policer::offer_lazy` tests strictly, so the deviation is gone there. What is left is "No Sim
  Efficiency", where the timer runs and `offer()` is kept as a backstop testing `now >= boundary`:
  when the frame's interrupt is delivered before the timer's at the same picosecond, this module
  puts the frame in the new interval, which is also where the timer-first order puts it. Whether
  the reference's kernel can deliver the frame first there, and so count it in the old interval,
  has not been measured. One frame per boundary, and only for a frame that falls on one exactly.
* **FR-D8 — `Frame Relay.Residual Error Rate` is written on a drop, not on a reception.** The
  reference writes the network-wide series when a FRAD receives a frame (fact F16), so its sample
  times are receptions and its last sample is the final ratio. This module writes a sample
  whenever its own destroyed count changes. The formula and the counters are the same; the sample
  stream is not. Open item 4 covers the other half of this (the accumulator being per module).
* **FR-D10 — the falling-edge congestion update runs on every transmission completion, not only
  when another frame is waiting.** `frms_switch_subq_congestion_param_update` has exactly **one**
  call site in `frms_switch_v2.pr.m` -- the name occurs four times and the other three are the
  forward declaration at byte offset 12610, the definition at 35982 and its own `FIN` macro at
  36197 -- and that call, at offset 62799, sits inside the completion branch that found another
  frame waiting. The branch where the subqueue came up empty just sets the port FREE (offset
  64994) and never re-evaluates the ladder, so **the reference leaves a fully drained port marked
  congested**: the frames after a burst get FECN and BECN with an empty buffer behind them, until
  some later burst happens to leave a successor and reaches the call again. We call it on both
  branches. The reason is not taste: `congestion_param_update` is the only thing in this module
  that clears `congestion_`, `discard_de_` and `discard_all_`, so reproducing that branch would
  latch all three until the next multi-frame burst. The *ordering* half of the same finding (F6)
  is reproduced exactly -- the update reads the buffer with the next frame already removed, which
  `tests/test_review_fidelity.cpp` pins at the fifth completion of a ten-frame burst, where
  reading before the removal would see 5000 bits and keep the flag one frame too long.
* **FR-D9 — `VC Queue Size` 0 means unbounded here.** ~~The reference applies the configured bound
  unconditionally, so a size of 0 there refuses every frame.~~ **Half of this was wrong, corrected
  2026-12-18 (finding F10).** The reference does *not* apply the bound unconditionally:
  `frms_higher_layer_frame_enqueue` tests `fr_traffic_shaping == OPC_BOOLINT_ENABLED`
  (`frms_frad_conn_v2.pr.c:830`) and only then compares against the queue size; the else branch at
  `:846` inserts without any bound, so a non-shaping PVC's transmit list is unbounded there too.
  Our gating on `p.cfg.traffic_shaping` (`access.cpp:358-365`) therefore **matches**. What remains
  true is the rest: ours treats 0 as "no bound", which is what the builder's defaults produce, where
  the reference's `0 < 0` refuses every frame — so a *shaping* PVC configured with queue size 0 is
  the only case that still differs. This also settles the open half of open item 14 in our favour:
  the reference has no FRAD-side transmit buffer bound, so our unbounded transmit queue is
  faithful. (Since finding F8 that queue is per PVC and is a plain deque, not a port subqueue --
  which is what the reference's `frames_to_be_transmitted_lptr` is as well.)

## 9. What is not implemented

Plainly, so that nobody has to discover it from a failing run:

* **No signalling of any kind.** No LMI (the reference has none either — F9), and also none of the
  reference's own in-band administrative-frame mechanism that builds switching tables at run time.
  Every PVC and every switching-table row comes from the model.
* **No destination-to-DLCI resolution.** No Inverse ARP, no next-hop map. A frame's PVC comes from
  the `fr_req` ICI (`pvc index`, or `dlci`) if the higher layer installs one, and otherwise from
  PVC 0; an index or a DLCI the module does not have is destroyed and counted in
  `frames_without_pvc` rather than falling back to PVC 0. IP does not install such an ICI, so
  **IP over Frame Relay works with one PVC per access module** — which is what
  `tests/test_ip_over_fr.cpp` builds. A hub-and-spoke FR cloud with several PVCs on one router
  port needs a mapping this module does not have.
* **No CLI run factory.** Both process models are registered with their attribute interfaces,
  statistics and FSM JSON, so `netlab info` lists them and a model file can name them, but neither
  carries a `netmodel::ProcessFactory`. `netlab verify` reports this and `netlab run` refuses to
  run them -- **true as of `d9358e54`, and about to stop being true**: issue #241 added a
  process-graph run path to `netlab run`, and its finding was that the
  `netmodel::ProcessBehaviour` adapter named here was never the obstacle. `process::Network`
  resolves a model through the `ProcessModelRegistry` itself, so no `netmodel::ProcessFactory` is
  involved on that graph at all; what blocked it was that the model file format could not express
  an inter-node stream. Re-read `sim/docs/cli.md` rather than this paragraph once #241 lands.
  `tests/test_registration.cpp` asserts the absence, so that nobody has to wonder whether it is a
  bug.
* **No cloud node model.** The cloud statistics exist and are written by `fr_switch`, but there is
  no single-node "FR cloud" abstraction that hides a mesh of switches behind one object.
* **No SVCs.** PVCs only.
* **No ATM interworking** (FRF.5/FRF.8), no FRF.12 fragmentation, no FRF.3 multiprotocol beyond
  the NLPID/SNAP choice above.
* **No background utilization** on the links, so a PVC's reported utilization is only this
  simulation's own traffic.
* **No error insertion.** The FCS field is charged but never computed or checked; nothing corrupts
  a frame, so the residual error rate only ever reflects deliberate discards.
* **The port's line rate is an attribute of the module, not a property of the attached link.**
  `fr_access` and `fr_switch` serialise out of a port at `Port Configuration`'s `data rate` for
  that port, falling back to `default data rate` (T1). The reference reads the rate off the
  transmitter channel of the link that is actually attached. So a model that links two nodes with
  an `FR_DS0` link and leaves the module attributes alone still serialises at 1.544 Mbit/s —
  silently, with no warning. `Builder::link` does not set the rate either. Every test in this
  module that cares sets the rate by hand. Open item 13.
* **The `udp` module is not in the IP-over-FR path.** `tests/test_ip_over_fr.cpp` uses the `ip`
  module's own transport stub above `ip_encap`, which exercises the whole IP layer but not UDP's
  header or port machinery.

## 10. Open items

1. **The administrative-frame PVC setup.** The reference builds its switching tables at run time
   from in-band frames carrying FRAD names, stream identifiers and application names. This module
   takes the tables from the model instead. Implementing the run-time mechanism would change what a
   model file has to say, so it is a design decision, not a gap to fill quietly.
2. **Destination-to-DLCI resolution**, so that IP over Frame Relay works with more than one PVC per
   access module. The honest options are a configured next-hop-to-PVC table on the access module
   (which needs the next hop in an ICI that `ip` does not currently install for a Frame Relay
   interface), or a small FR interface process between `ip` and `fr_access`.
3. **The CLI run factory** — shared with every other protocol module on this branch. Recorded here
   as "blocked on the process-to-netmodel adapter"; #241 found that diagnosis wrong (see section 9),
   so what this item actually needs is for the model file to name `fr_access` and `fr_switch` as an
   inter-node stream graph, which the format can express as of format minor 2.
4. **`Frame Relay.Residual Error Rate` as a network-wide series** (FR-D3), if the validation
   harness turns out to compare it. It needs a deterministic cross-partition accumulator in the
   kernel, which does not exist.
5. **A cloud node model**, with the cloud statistics attached to it rather than to each switch.
6. **Background utilization** on FR links, which the reference supports and which changes reported
   utilization and delay.
7. **Confirming the switch's service discipline against the reference** when several subqueues are
   ready at the same instant. This module serves each port independently at the port rate; the
   reference's ordering across simultaneous ports was not established, and no test here can tell
   the difference because no test offers two ports' frames at exactly the same picosecond.
8. **SVCs, ATM interworking and FRF.12**, none of which this module models at all.
9. ~~**A thread-sanitizer run.**~~ Done in the determinism review; see section 11.
10. **`sim/HANDOFF.md` has not been updated** with this module. It is a shared file and other
    branches were being written at the same time; whoever integrates this branch should add the
    line rather than resolve a conflict over it.
11. **Statistic samples are never downsampled, bucketed or flushed.** Section 7.1 measures
    ≈ 49 samples and ≈ 2.2 kB of retained statistic storage per frame delivered end to end, which
    makes memory the binding constraint on run length long before CPU time is. Most of the volume
    is structural (the reference publishes both the absolute and the per-second form of every load
    and throughput statistic, and the per-second form costs two samples), so the fix belongs in
    `netlab::results` / `netlab::process` as a windowed or write-through sample store, not here.
    Nothing in this module should start dropping samples on its own.
12. **The inbound PVC lookup is a linear scan.** `fr_access::pvc_by_port_dlci` walks the PVC list
    for every arriving frame, where the switch resolves `(port, DLCI)` through an ordered
    `std::map`. Measured on 2026-12-22 at 0.5 to 0.8 ns per PVC scanned (section 7.1,
    `"[measure][lookup]"`): 0.5 to 0.8 µs of a 3.7 µs frame at 992 PVCs, and not measurable below
    a few hundred. So it is recorded rather than fixed. The figures that stood here - "1.6 ns per
    PVC" from the uncommitted program, and section 7.1's later "43 ns per PVC above 256" - were
    respectively unreproducible and wrong: the second was the one-off cost of registering 16 864
    statistics, divided by the number of frames. **That** cost is the thing an `fr_access` with
    hundreds of PVCs meets first, and it is `ProcessorModule::stat_reg`'s, not this module's.
    (Indexed on 2026-12-22: 454 ms became 16 ms at 992 PVCs; section 7.1.)
13. **`Frame Relay.Network Congestion Status` is per switch, not per network** — and, since
    finding F7 was fixed on 2026-12-20, per evaluated buffer within a switch, which is what the
    reference writes. Each `fr_switch` writes into the shared global statistic the band of the one
    output buffer it has just looked at, so the merged series interleaves the bands of every
    buffer of every switch and a reader cannot tell "some buffer is congested" from "this buffer
    is congested". That is the reference's own series and not a gap; what remains a gap is that no
    reader can recover the per-switch or network-wide answer from it. Doing that needs the same
    deterministic cross-partition accumulator as open item 4.
14. **The FRAD's transmit queues are unbounded, and so is its shaping queue by default.**
    `Builder::attach_access` sets no `bit_capacity` on an `fr_access` module, and since finding F8
    the frames waiting for a port sit in a per-PVC deque rather than a subqueue at all, so a FRAD
    whose higher layer offers more than the port rate grows that queue without bound and reports no
    overflow. The reference is the same in this respect (FR-D9), so what is open here is the
    reporting, not the bound. Separately,
    `VC Queue Size` 0 is read as "no limit" (`handle_higher_layer` only enforces the bound when it
    is `> 0`), which is this module's reading of the value and not a fact taken from the reference.
    The reference's own buffer-capacity and discard-threshold attributes are on the SWITCH side
    (section 5, fact F6); a read-only search of the Frame Relay models for a FRAD-side transmit
    buffer size found none, so the unbounded transmit queue may well be faithful — but "0 means
    unbounded" for `VC Queue Size` has not been confirmed against the reference, and the memory of
    a long run depends on it. No bound was invented in the meantime.

---

## 11. The determinism, concurrency and cost review

An independent review of this branch (branch `sim/framerelay-review-determinism`) rebuilt it from
scratch in three configurations and attacked the determinism claim. What it found and changed:

**Builds and suites.** Three clean build directories, `-j4`, on a machine carrying a load average
of 48–62 from other work, so every time below is an upper bound and every rate a floor. The branch
as submitted:

| configuration | repository suite | time | ThreadSanitizer |
|---|---|---|---|
| Clang 21.1.8 + ASan/UBSan | 30 of 30 passed | 1 813 s | — |
| GCC 15.2.0 + ASan/UBSan | 29 of 30 passed, 1 failed | 2 563 s | — |
| GCC 15.2.0 + TSAN (`-DNETLAB_SANITIZE=OFF -DNETLAB_TSAN=ON`) | 29 of 30 passed, 1 failed | 2 581 s | **no warning of any kind** |

The one failure in each is the same test and is not this module's:
`netlab_validate_case_eth_coax_collisions` hit its own `TIMEOUT 2400` (the test contains no Frame
Relay code; Clang completed it in 1 690 s on the same tree, so it is this machine's load, not a
regression). That answers open item 9 in the affirmative for Frame Relay: `netlab_framerelay_tests`
passes under TSAN — 7.8 s before this review's additions, 75.0 s after — with zero
`WARNING: ThreadSanitizer` across the whole repository run.

The repository suite was then run again on the branch *with* the review's changes, from the same
clean build directories rebuilt from scratch:

| configuration | repository suite | notes |
|---|---|---|
| Clang + ASan/UBSan | **30 of 30 passed, 0 failed**, 2 331 s | fully green |
| GCC + TSAN | 28 of 30 passed, 2 timed out | **zero ThreadSanitizer warnings** |

Both TSAN timeouts are the two validation tests, both at exactly `TIMEOUT 2400`, and the second of
them is the proof that these are the machine and not the branch: `netlab_validate_suite` passed in
**2 363 s** in the TSAN *baseline* and timed out at 2 400 s in the rerun — a 37-second margin, on a
test that holds no Frame Relay code, while the load average moved from 48 to 62. Nothing outside
`modules/framerelay/` names the Frame Relay library (checked), so no other target can be affected
by these changes in any case, and `netlab_framerelay_tests` passed in both runs.

Worth flagging to whoever integrates this, because it is not a Frame Relay problem and will not
show up in this module's own testing: **under TSAN, `netlab_validate_suite` and
`netlab_validate_case_eth_coax_collisions` sit within about 2% of their 2 400 s ctest timeout on
this machine**, so the TSAN configuration is not reliably runnable here while other work is on the
box. Either the timeout wants raising for the TSAN preset or those two cases want a smaller
workload under it.

This module's own suite, with the review's changes, in four configurations:

| build | result |
|---|---|
| GCC + ASan/UBSan | 73 cases, 117 179 assertions, all passed (Count recorded 2026-12-10 in `8a72df76`.) |
| Clang + ASan/UBSan | passed (57 s in the repository run) |
| GCC + TSAN | 73 cases, 117 179 assertions, all passed, no race reported (Count recorded 2026-12-10 in `8a72df76`.) |
| GCC `-O2 -DNDEBUG`, no sanitizers | 73 cases, 117 179 assertions, all passed (Count recorded 2026-12-10 in `8a72df76`.) |

The builder's figure was 61 cases / 115 674 assertions. Nothing was removed, weakened or
re-banded; the twelve extra cases are additions. All three sanitizer builds compile the module
with zero warnings under `-Werror -Wconversion`. Six consecutive runs of the module suite in
randomised case order (`--order rand`, seeds 1–6) gave the same 117 179 assertions each time, so
none of the new cases depends on another having run first. (Count recorded 2026-12-10 in `8e086c72`.)

**The determinism evidence was taken in the easiest mode.** `tests/test_determinism.cpp` builds
its network with `NetworkConfig::end_lookahead` left at zero, which sets the kernel's
`Config::max_run_ahead` to zero too. In that mode partitions of a parallel run only ever execute
*simultaneous* events together, so a parallel run walks the same global time line as a serial one
and a genuine run-ahead bug cannot show. `tests/test_review_determinism.cpp` re-runs a two-cell
(14-node, 8-PVC, two-bottleneck) version of the same scenario over partitions and threads in
{1,2,4,8} × {1,2,4,8} and `max_run_ahead` ∈ {0, one link delay, unbounded}, comparing a digest
keyed by module *name* rather than registration order. **All of them agree**, with
`late_cancels() == 0` on every run, and the two halves of the network are bit-identical whether
the other half is present or not. A separate case on the IP-over-FR cloud agrees across 1 to 4
partitions and 1 to 4 threads, including both applications' receive logs. The module's
partition-invariance is real, not an artefact of the conservative window.

**The determinism claim was then taken as far as this machine can take it.** The same two-cell
scenario was compiled into a standalone program that prints every statistic sample of every module
at 17 significant digits — 22 modules, 272 series, 11 640 samples, 299 678 bytes — plus the log
and error lists, keyed by module name. That program was built four ways and run nine ways each:

* optimisation `-O0`, `-O2`, `-O3`, and `-O2 -ffp-contract=fast -funsafe-math-optimizations`;
* (partitions, threads) of (1,1), (2,2), (4,4), (8,8), (4,1) and (1,8), at unbounded run-ahead,
  plus (8,8) and (2,4) at each of `max_run_ahead` 0, 1 ms and unbounded.

UNREPRODUCIBLE (2026-12-10, `63d99926`): the standalone program of the paragraph above was never committed, so
its 11 640 samples and 299 678 bytes cannot be re-taken; the list of builds and configurations is
kept because the re-take below runs the same list. **"Nine ways" does not match that list, which
names eleven distinct configurations** (six pairs at unbounded run-ahead, plus (8,8) and (2,4) at
each of three run-aheads, one of which is already among the six); the 36 digests published below
are four builds times nine, so two of the eleven were not run, and which two was not recorded.

**Re-taken 2026-12-22 from a committed program (issue #267; finding F12, now closed).** The digest
is written by a hidden case at the end of `sim/modules/framerelay/tests/test_review_determinism.cpp`,
which runs the suite's own two-cell scenario over the list above, requires every configuration to
give the same bytes, and writes them out:

    NETLAB_MEASURE_DIR=<dir> netlab_framerelay_tests "[measure][digest]"
    md5sum <dir>/framerelay-two-cell-digest.txt

The case runs all **eleven** configurations of the list above (six pairs at unbounded run-ahead,
and (8,8) and (2,4) at each of three run-aheads, which share one entry with the six).
Built five ways with GCC 15.2.0 on `1a0b67d8` plus that case, one run each:

| build | `policer.cpp` compiled with | runs | bytes | MD5 | status |
|---|---|---|---|---|---|
| Debug, ASan + UBSan (the development build) | `-g` (no `-O`) and the sanitizers | 11 | 485 885 | `f14a8cf8e82bd72e62c047f85cf4de8d` | superseded 2026-12-22 |
| no sanitizers | `-O0` | 11 | 485 885 | `f14a8cf8e82bd72e62c047f85cf4de8d` | superseded 2026-12-22 |
| no sanitizers | `-O2 -DNDEBUG` | 11 | 485 885 | `f14a8cf8e82bd72e62c047f85cf4de8d` | superseded 2026-12-22 |
| no sanitizers | `-O3 -DNDEBUG` | 11 | 485 885 | `f14a8cf8e82bd72e62c047f85cf4de8d` | superseded 2026-12-22 |
| no sanitizers, the whole dependency chain | `-O2 -DNDEBUG -ffp-contract=fast -funsafe-math-optimizations -fexcess-precision=fast` | 11 | 485 891 | `fb6cb81fce9efd0188d2a9db1aef77e0` | superseded 2026-12-22 |

So **44 digests in four ordinary builds are byte-identical**, and the eleven of the fast-math build
are byte-identical to each other. The digest is 22 modules, 272 statistic series, 17 438 sample
lines, 22 222 lines. This digest prints a double in its shortest round-trip form (the suite's own
`digest()`), where the standalone program printed 17 significant digits, so even on unchanged
sources the bytes would not be the old ones; the sample count is not the old one either (17 438
against 11 640), so the sources are not unchanged.

The fast-math build differs from the ordinary one in **132 of the 22 222 lines, all of them in
`Delay Variance`** - the per-PVC, the per-FRAD and the global series, 44 lines each - by at most
2.9e-16 relative (`4.641015625e-05` against `4.641015625000001e-05`). **`Outbound Utilization`,
which the paragraphs below are about, no longer differs at all.** Why it no longer does was not
investigated - finding F11, which is about that very expression, is still open - so the paragraphs
below are kept as the reading they were and are not a description of the current build.

**Re-taken again on 2026-12-22, after findings F13 and F14 changed what the module does** - the
table above is the module as it was on `1a0b67d8`, and every value in it is superseded. The case
now runs the eleven configurations in **both** timer modes and writes a file for each:
`framerelay-two-cell-digest.txt` in the default ("Timer Management Efficiency") and
`framerelay-two-cell-digest-no-sim-efficiency.txt`. Same command. GCC 15.2.0 on `89d72806`, one
run per build, load average 65 to 75 (digests do not depend on it):

| build | compiled with | runs | default mode: bytes | MD5 | "No Sim Efficiency": bytes | MD5 | status |
|---|---|---|---|---|---|---|---|
| Debug, ASan + UBSan (the development build) | `-g` (no `-O`) and the sanitizers | 22 | 476 971 | `5c5fcc3bde51356f36a5ac9f963da976` | 481 447 | `3983ceed118680793e9330e571a3898d` | superseded 2026-12-22 by K60 |
| no sanitizers | `-O0` | 22 | 476 971 | `5c5fcc3bde51356f36a5ac9f963da976` | 481 447 | `3983ceed118680793e9330e571a3898d` | superseded 2026-12-22 by K60 |
| no sanitizers | `-O2 -DNDEBUG` | 22 | 476 971 | `5c5fcc3bde51356f36a5ac9f963da976` | 481 447 | `3983ceed118680793e9330e571a3898d` | superseded 2026-12-22 by K60 |
| no sanitizers | `-O3 -DNDEBUG` | 22 | 476 971 | `5c5fcc3bde51356f36a5ac9f963da976` | 481 447 | `3983ceed118680793e9330e571a3898d` | superseded 2026-12-22 by K60 |
| no sanitizers, the whole dependency chain | `-O2 -DNDEBUG -ffp-contract=fast -funsafe-math-optimizations -fexcess-precision=fast` | 22 | 476 959 | `1f68cf58eb72dad1b9ea770a3ce4086b` | 481 429 | `4bd8c415b0da54be06f190cdd96ef004` | superseded 2026-12-22 by K60 |

So **88 digests in four ordinary builds are byte-identical within each mode**, and the fast-math
build's 22 are byte-identical within each mode too. The default mode's digest is 22 modules, 272
statistic series, 17 278 sample lines, 22 036 lines; "No Sim Efficiency" is 17 268 sample lines
and 22 010 lines. The fast-math build differs from the ordinary one in 126 lines of the default
mode's file and 132 of the other's, every one of them in a `Delay Variance` series.

What moved the "No Sim Efficiency" value from the table above, since it is the same mode: F14
only. F14 stopped the timer restarting a stalled policing queue, and the scenario has one.

**Re-taken a third time on 2026-12-22, after main's finding K60 was merged into this work** - every
value in the table above is superseded by the one below. K60 is a kernel rule, not a change to this
module: an event scheduled for exactly the run's duration is not executed, because the reference
does not execute one. The digest scenario runs for exactly 1.0 s and Tc is 0.1 s, so the last
Tc timer of every PVC that has one fell on the duration. Same case, same command. GCC 15.2.0 on
`87c0d960`, one run per build, load average 14 to 28 (digests do not depend on it):

| build | compiled with | runs | default mode: bytes | MD5 | "No Sim Efficiency": bytes | MD5 |
|---|---|---|---|---|---|---|
| Debug, ASan + UBSan (the development build) | `-g` (no `-O`) and the sanitizers | 22 | 476 931 | `87c6c64e263c5986b89f4af5d477c329` | 481 327 | `c3418a66332cdd464575b9bff120f20b` |
| no sanitizers | `-O0` | 22 | 476 931 | `87c6c64e263c5986b89f4af5d477c329` | 481 327 | `c3418a66332cdd464575b9bff120f20b` |
| no sanitizers | `-O2 -DNDEBUG` | 22 | 476 931 | `87c6c64e263c5986b89f4af5d477c329` | 481 327 | `c3418a66332cdd464575b9bff120f20b` |
| no sanitizers | `-O3 -DNDEBUG` | 22 | 476 931 | `87c6c64e263c5986b89f4af5d477c329` | 481 327 | `c3418a66332cdd464575b9bff120f20b` |
| no sanitizers, the whole dependency chain | `-O2 -DNDEBUG -ffp-contract=fast -funsafe-math-optimizations -fexcess-precision=fast` | 22 | 476 919 | `688a3be1ecd1fdfe10944215bdecfec9` | 481 309 | `c34d7ad9b0446bd05b15422dc0784541` |

Still 88 digests byte-identical within each mode in the four ordinary builds, and the fast-math
build's 22 within each mode. The default mode's digest is now 17 276 sample lines and 22 034
lines; "No Sim Efficiency" is 17 262 and 22 004. The fast-math build still differs from the
ordinary one in 126 lines of the default mode's file and 132 of the other's.

**K60 explains the whole of the move, line for line.** `diff` of each old file against its new one
shows lines removed and none added or changed, and every removed line is the same one: a Bit
Usage Counter sample of zero dated `1000000000000` ps, the duration. The default mode's file loses
2 (40 bytes: FRADs `x0c` and `x1c`, the two with a shaping PVC, which is the only kind that keeps
a timer in that mode) and "No Sim Efficiency" loses 6 (120 bytes: `x0a`, `x0c`, `x1a`, `x1c`,
`x0d`, `x1d`); the two fast-math files lose the same 2 and 6. The old files held 2 and 6 samples
dated at the duration and the new ones hold none, so nothing dated there survived and nothing
dated anywhere else moved.

UNREPRODUCIBLE (2026-12-22, `53f7046e`): that F13 alone left this mode's file byte-identical to the
old one (485 885 bytes, Release build) was checked with a one-line edit forcing the default to "No
Sim Efficiency", which was reverted and never committed; on that commit the digest case could not
select the mode, and on any later one F14 is in.

SUPERSEDED (published 2026-12-10 in `63d99926`, from a standalone program that was never
committed; the text from here to the end of the fast-math discussion is that reading):
**All 36 digests are byte-identical**, MD5 `ec170fcbc0ec0a12234ec8e0893074b2` — re-taken on the
final sources after the last policer change, since a change to what an interval reports could have
moved it and a published hash is worth nothing if it is not the one the code produces. The digest
contains non-integer values (queueing delays, utilisations) printed to full precision, so the
floating-point path is genuinely exercised. Partition count, thread count, run-ahead policy and
compiler optimisation level all move the execution, and none of them moves a number.

**One correction to the above, found by checking it properly.** In those 36 runs the floating-point
flags reached only the harness: the libraries came from an ordinary `-O2` Release build, so
`policer.cpp` and the statistic accumulators were *not* compiled with relaxed arithmetic, and
"it survives `-funsafe-math-optimizations`" — which an earlier draft of this section claimed — was
not a statement the experiment supported. Rebuilding the whole dependency chain with
`-ffp-contract=fast -funsafe-math-optimizations -fexcess-precision=fast` (verified present on
`policer.cpp`'s own command line) and re-running all nine configurations gives:

* the nine fast-math runs are **byte-identical to each other** (MD5, superseded as above,
  `0690526e26c876d8f69a981df742c95d`), so partition- and thread-invariance holds just as completely
  in that build — which is what `sim/CONTRACT.md` actually requires ("no floating-point-order
  dependence across threads");
* they differ from the ordinary build in **18 of 12 324 digest lines, all of them in one
  statistic**: `Frame Relay PVC.Outbound Utilization`, by one or two units in the last place
  (`0.99375000000000013` against `0.99375000000000002`).

The cause is the one floating-point expression on the statistic path:
`100.0 * bits / drate_for_util`, in `fr_access::send_to_network` (`access.cpp:601`) outbound and
`fr_access::handle_network` (`access.cpp:803`) inbound -- which relaxed arithmetic is free to
reassociate. Until 2026-12-22 this named `fr_access::handle_higher_layer` and `access.cpp:468`,
which is the shaping-queue-full branch and holds no arithmetic at all: the one expression this
section tells a future reader to pin down was the one thing it pointed away from.

**It is not quite the reference's expression, and that matters at exactly this precision.** Ours is
`(100.0 * bits) / drate`; the reference's `frms_frad_conn_v2.pr.c:1681` is
`100.0 * (pk_size / drate_for_util_calc)` -- multiply-then-divide against divide-then-multiply. For
this document's own headline case, a 1000-bit frame on a T1, the two associations differ by one
ulp: ours gives `0.06476683937823834` and the reference's `0.06476683937823835`. At the six
significant figures section 7 publishes (0.064767 %) they agree, so no figure here is wrong, but
this paragraph claimed they were "the same expression" while discussing one- and two-ulp
differences at 17 digits. Recorded rather than changed: matching the reference's association would
be a one-token edit, and whether to make it is a fidelity decision for whoever owns the comparison,
not a documentation fix. **Not a defect** — no compiler is required to preserve bit
patterns under flags whose documented purpose is to change them — but it is the honest boundary of
the reproducibility claim, and it is worth knowing that it is *only* that boundary: not one counter,
policer verdict, discard, congestion sample, delay or throughput value moved, so no discrete
decision the model makes is sensitive to floating-point evaluation order at all. If bit-identical
results across compilers and platforms ever become a requirement, that single expression is the
one thing to pin down.

That the window policy genuinely differed is itself measured, because otherwise the claim would be
empty: at 4 partitions this scenario runs in **1091 windows with `max_run_ahead` at 0 and 441 with
the cap lifted** (re-measured 2026-12-22 on `d9358e54`, GCC 15.2.0, Debug + ASan/UBSan; the review
recorded 1040 and 418, so both counts have moved with the kernel while the relationship between them
has not). The test asserts the *relationship* -- `one_hop * 2 < pinned` and `open <= one_hop` -- and not
these two integers, which is why it stayed green while they drifted; the integers are narrative and
are now dated. At 8 partitions with the cap lifted
`observed_run_ahead()` reaches 1 ms — a partition demonstrably executed an event later than the
earliest event still unexecuted anywhere, which the zero cap forbids. Note for anyone reusing this
pattern: `observed_run_ahead()` alone is *not* a usable witness at 1, 2 or 4 partitions here. It
reads 0 ps whatever the cap says, because every serialisation in this network (0.65–2 ms) is the
same order as every link delay (1–2 ms), so the partitions mostly stay inside one instant even
when they are free to diverge. Treating that 0 as proof of lockstep would be wrong.

**Three defects were found and fixed.**

1. `Policer::close_interval` advanced the interval lattice unconditionally. When a frame and the
   PVC's Tc self interrupt fall on the same picosecond and the FSM sees the frame first,
   `offer()` has already carried the lattice across that boundary, and the timer then advanced it
   a second time — leaving `interval_start_` a whole interval *past* the simulation clock, after
   which `now` never reaches `next_interval_start()` again. Which of the two the FSM sees first is
   decided by the event key's `source_id`, i.e. by whether a model builder created the FRAD module
   before or after the module above it. Measured on one FRAD at CIR 64 kbit/s, Bc 6400, Be 3200,
   1000-bit frames every 5 ms (four of which land on a Tc boundary): FRAD first gave 30 conforming
   / 15 tagged / 55 discarded and a Bit Usage Counter of 20 000 five times; the module above first
   gave 31 / 15 / 54 and 1000, 20 000, 20 000, 20 000, 19 000. The first row is section 7's
   published figure, so the published figure was the lucky order. `advance_to` now records the
   boundary it crossed and the total the interval ending there reached, and `close_interval`
   reports that instead of advancing again. Both orders now agree and both give 20 000.
   UNREPRODUCIBLE (2026-12-10, `9dc2ba13`): the behaviour of the code before the fix, which no
   commit id identifies; the suite asserts the fixed behaviour.
2. `fr_switch::write_congestion` wrote the verdict for whichever output port the frame in hand was
   bound for, not the switch's state, so a frame bound for a quiet port cleared
   `Frame Relay.Network Congestion Status` while another port was still over its threshold.
   Measured on a three-port switch with a DS0 being swamped and a T1 idling and traffic on both:
   293 samples, alternating per frame, where a step function has at most four. It now writes the
   OR over the switch's own ports, and the arrival path's "below Enable congestion status" branch
   no longer implies an exit from the congested state — the ladder's exit is `Disable congestion
   status`, which only the falling edge tests.
   UNREPRODUCIBLE (2026-12-10, `9dc2ba13`): a measurement of the code before the fix, which no
   commit id identifies; the suite asserts the fixed shape.
3. A frame offered to a PVC whose DLCI does not fit the 10-bit field was destroyed without
   touching any counter and without a log line, while `frames_offered` had already been
   incremented — so the module's own accounting did not add up and the loss was invisible. The
   path is the default one: `DLC Identifier` defaults to the reference's auto-assign value of -1
   and this module has no signalling to assign with (open item 1), so a PVC row that names no
   DLCI swallows every frame offered to it after a single warning at `init`. Now counted in
   `AccessPvcCounters::frames_bad_dlci` with a per-frame diagnostic, so
   `frames_sent + frames_discarded + frames_oversize + frames_queue_full + frames_bad_dlci ==
   frames_offered` holds.

**Two smaller things recorded, one of them since overtaken.** `fr_switch::write_rer` computes
`1 - ((sent - destroyed) / sent)` where `destroyed / sent` is the same quantity with less
rounding. The second was that `fr_access::send_to_network` incremented `frames_sent` before the
subqueue insert, so a refused insert would count a frame that never left; finding F4's fix
separated the two, and the insert now happens in `offer_to_network` before anything is counted,
with a refusal counted only as destroyed.

**Two reference facts checked read-only, for the review's own lens.** First, **no Frame Relay
process model in the reference sets an interrupt priority** (a search of its Frame Relay models
for any priority-setting call found none). So the relative order of a PVC's Tc timer and a frame
arriving at the same instant is left to its kernel's own tie-breaking, which no model can control
and no model author can rely on — which makes "both orders must produce the same measurement" the
right shape for the fix above rather than an arbitrary choice between two defensible answers.
Second, fact **F9 holds for Frame Relay but is overstated as written**: there is no LMI, Q.933 or
Annex D anywhere in the reference's Frame Relay models, but a search across the *whole* suite does
return three unrelated hits: an ATM routing model's own unrelated use of the same three letters,
an IEEE "Annex D" citation in a bridging model, and one case-folding coincidence. The substantive
claim — no LMI in Frame Relay, so static
PVCs are faithful — stands. No other fact in section 5 was re-verified: this review's lens was
determinism, concurrency and cost, and the branch's fidelity is another reviewer's subject.

**Where the review found nothing.** No global or shared random generator (the module draws no
random numbers at all), no `unordered_map` or `unordered_set` anywhere in the module, no sort by
pointer or address, no `std::hash`-dependent ordering, nothing reading a wall clock, no value
cached across runs, and no floating-point accumulation whose order changes with the partitioning
(the per-PVC and per-module Welford accumulators are private to one module, which is one
partition, by construction — that is what deviation FR-D3 buys). The module cancels no event, so
`late_cancels()` is structurally zero.

**It cannot create an event earlier than the lookahead it declared**, and this one is structural
rather than empirical. The module's entire repertoire for reaching another module is the plain
`op_pk_send`, three calls of it in the whole module; its only other scheduling call is
`op_intrpt_schedule_self`, which by construction stays inside the module and so inside the
partition. A plain `op_pk_send` arrives at `now + the stream's own delay` exactly
(`ProcessorModule::pk_send` adds only a non-negative extra delay, and the module always passes
zero), and that same delay is what `Network::connect_kernel` hands the kernel as the lookahead —
reduced to the minimum if a module pair has two streams of different delays. So the declared
lookahead is exactly tight, never optimistic. The module uses none of the four calls that could
get round it: no `op_pk_send_forced`, no `op_pk_send_quiet`, no `op_pk_deliver*`, no remote
interrupt scheduling. For completeness the kernel's own doors are shut too:
`Network::add_stream` refuses a zero-delay or forced cross-partition stream outright
(`KpError::CrossPartition`), before `Builder::link`'s own check gets there, and `pk_send`'s
zero-delay fast path is guarded by `dest->part_ == part_`.

Nothing crosses a partition boundary outside the kernel's channels: the only shared mutable state
the module touches is the `Network`'s log and error vectors, which are mutex-protected and
canonically sorted by `(time, module, sequence)` on readout.

Two more that were worth checking because they are easy to get wrong here. The policer's `double`
arithmetic is not an accumulation: `Bc` and `Be` are doubles because the reference's attributes
are (section 4), but the bit usage counter itself is a `std::uint64_t`, and every use is a single
exact-integer-to-double conversion followed by one comparison, so there is nothing for an
evaluation order to drift. And the module never writes a packet id into a statistic, a log line or
a decision — `PacketIdGenerator` reaches only `formats::make_frame`, which stamps a new frame and
returns it. That matters more than it looks: the kernel gives each partition its own generator
seeded from the partition number, so packet ids *are* partition-dependent by design, and a digest
or a verdict that touched one would fail across partitionings for a reason that is not a bug.
`tests/test_review_determinism.cpp` deliberately leaves the receive log's `id` field out of its
IP-over-FR digest for the same reason.
