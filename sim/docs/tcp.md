# tcp module (netlab::tcp) — implementation notes

> **Known disagreements with the reference live in [`reference-findings.md`](reference-findings.md).**
> That register is the list this document defers to: an entry there is open until a pull request
> closes it, and a machine-checked test keeps the declared count honest. Anything this document
> says that the register contradicts, the register wins.

Library `netlab_tcp`. Depends on `core`, `kernel`, `packet`, `netaddr`, `process`, `results`.
The behaviour this module implements is specified in `sim/docs/spec-tcp.md` (OPNET Modeler 14.5
`tcp_manager_v3` / `tcp_conn_v3`); that document is the contract and carries the corrections the
implementation found, marked `(port)`. This file records how the module is put together, what it
deliberately leaves out, and where it differs from the reference.

## Shape

Everything is a process model on `netlab::process`, driven by the `op_*` KP layer — no code path
talks to the kernel directly.

| file | contents |
|---|---|
| `include/netlab/tcp/constants.hpp` | the model's vocabulary: command codes, status indications, internal event codes, header flags, option/ECN bit masks, attribute enumerations, numeric constants |
| `params.hpp/.cpp` | the `TCP Parameters` compound: typed defaults, the per-row symbol maps, the 15 node presets with their override counts, the flavour derivation, `apply_tcp_attr` |
| `formats.hpp/.cpp` | packet format `tcp_seg_v2` and the ICI formats of §9; `SegFields` (the header as a value), the per-option size accounting, the application-packet chain, and the conversion to `netaddr::TcpHeader` for RFC wire encoding |
| `seq.hpp` | 32-bit sequence arithmetic (`a < b` iff `0 < b - a < 2^31`) |
| `tcb.hpp` | the TCB, the node-wide shared structure (parameters, node statistics, next port, node-failed flag), the event record and the child's parent memory |
| `api.hpp/.cpp` | `netlab::tcp::TcpApi`: the application side of §9.1 (forced command interrupts with the command ICI installed, forced packet send for SEND, ports from the manager's next-available-port) |
| `manager.hpp/.cpp` | `tcp_manager_v3`: 9 states, TCB list and dispatch table, connection ids, ephemeral ports, the four TCB lookups, command handling, segment demultiplexing, RSTs for unmatched segments, node and per-connection statistics |
| `conn.hpp/.cpp` | `tcp_conn_v3`: the 12-state RFC 793 machine with the model's state names and the reference's 35 arcs (`CLOSED` is terminal and declares none, as in the reference), plus the whole data path |
| `tcp.hpp/.cpp` | `register_tcp(Network&)`: formats plus both process models |

`register_tcp` shares two formats with the rest of the stack rather than owning them:
`inet_encap_req` and `inet_encap_ind`, the ICIs between a transport and `ip_encap`. The `udp`
module declares them too, because neither transport may depend on the other, and both declarations
are the reference's own field lists read off `ip/inet_encap_req.ic.m` and `ip/inet_encap_ind.ic.m`:
thirteen fields each, in the reference's order, with the two addresses and `interface_received`
carried as the canonical text of an address of either family (`structure`, `InetT_Address`, in the
reference) and `RSVP Packet Route Info` as an opaque handle. They are registered with
`FormatRegistry::add_shared`, which refuses a declaration that differs from one already registered;
`netlab_format_agreement_tests` holds every module's declarations to the same rule.

**Corrected on 2026-12-17.** Until then this module declared those two formats itself, with six
fields and 32-bit unsigned addresses, plus a `protocol` field the reference does not have and
nothing here ever wrote — and `register_tcp` yielded silently to whatever was registered first.
In a stack with both transports the loser of that race wrote addresses into fields the registered
format did not have; `set_*` returned an error that the call site discarded, and the reader then
read a field that had never been set. The destination address was lost in **both** registration
orders, which is why `sim/modules/bgp/tests/bgpnet.hpp` had to relay segments itself instead of
using the real `ip` module. Measured before and after: with the thirteen-field declaration an
address written here is read back by `ip_encap`'s own reader in either order.

## What is implemented

The send store (application packets with their sequence ranges), the reassembly buffer with the
out-of-order list, window management including scaling, Nagle (RFC and per-send), both
silly-window rules, the delayed-ACK grid and the segment/clock scheme, the Jacobson RTT estimator
with timer granularity, Karn and the timestamp (echo-based) variant, the retransmission timer with
attempt- and interval-based limits, the max-retransmission RST, Basic/Tahoe/Reno/New Reno
congestion control, the SACK scoreboard with hole retransmission and the Fall-Floyd pipe
accounting, ECN negotiation and reaction, the persist timer, MSS negotiation and auto-assignment,
PUSH/urgent, the close paths including TIME_WAIT with its restart, passive reset, and every
statistic of §10.1/§10.2. Beyond the reference, behind a congestion-control hook and off by default: CUBIC
with HyStart, DCTCP and PRR (issue #294), and delivery-rate sampling, pacing and BBRv1 (issue
#298) - see the sections of those names below.

## Deviations and gaps

Items 1-13 are also in spec-tcp.md §15 "Open points"; 14 and 15, the two differences the
`tcp-transfer` validation case left open, were added to that list on 2026-12-10 (they had been
written here only, although this heading claimed otherwise). Item 16 is not an open point - it is
fixed here and is a deviation of the *reference model* from the RFCs that we follow deliberately,
so it is in spec-tcp.md §13 "Known OPNET simplifications and deviations from the RFCs" instead.
Nothing below this heading is outside the list: a numbered item that ends up under a later
heading is an item a reader of the list never sees, which is how 15 went unnoticed in §15.

1. `tcp_conn_tao_v3` (T/TCP, §6) is not ported. `Acceleration.Accelerated Open = Enabled` logs a
   diagnostic and uses `tcp_conn_v3`.
2. TPAL and the UDP module (§12) belong to the `apps` / `udp` modules. This module exposes the
   TCP API of §9.1 (`TcpApi`), which is what a TPAL interface child would use; the test
   application in `tests/test_helpers.*` plays that role, together with a minimal IP relay that
   carries segments between nodes and can drop or CE-mark them on a script.
3. IPv4 only: `inet_support` and `routing instance` travel in the ICIs but IPv6 addresses and VRF
   lookups are not implemented.
4. MSS auto-assignment reads the node attribute `first interface mtu` (1500 if absent) instead of
   asking an IP module, which does not exist yet.
5. `Connection Information = Print` writes the connection table to the network log rather than to
   stdout, and the end-of-run "low receive window" diagnostics are logged the same way.
6. The per-connection statistic annotation names the peer by its dotted address; the reference
   resolves the address to a node name through its address map.
7. Our FSM engine refuses a re-entrant invocation. The model does not need one (status
   indications are scheduled, not forced), but an application must issue a follow-up command
   from its own event rather than from inside an indication.
8. `tcp_seg_v2` carries an extra `set_options` mask and the application packets travel in a
   `tcp_data_v1` chain; both are invisible on the wire (spec §8.1).
9. Reassembly and the send store work in whole application packets: a packet is attached to the
   segment that carries its **last** byte, so a retransmission is clipped at packet granularity
   (every packet ending at or below the old RCV.NXT is dropped). The reference clips at byte
   granularity through a scratch buffer; the delivered byte stream is the same.
10. `tcp_scoreboard_update_newack`'s `pipe -= acked + (last_retran_end - old SND.UNA)` branch is
   guarded here with `old SND.UNA < last_retran_end`, so a stale `last_retran_end` cannot subtract
   a wrapped sequence difference, and `pipe` is clamped at 0 after every update. The reference does
   neither and lets `pipe` go negative until the next recovery re-initialises it; all use sites
   treat a negative pipe as 0, so the two agree.
11. `backoff_` is kept because the reference keeps it, and like the reference never reads it: a
   backed-off `current_rto` stays in use until the next round-trip sample replaces it
   (RFC 6298 §5.7), which is also why `Karn's Algorithm` has no observable effect here - its
   RTO-skip branch is unreachable, since every retransmission path abandons the running
   measurement and the next one is timed from the first byte the retransmission did not cover
   (spec §5.5, test T-13). Since finding T2 closed (2026-12-20) that next measurement is armed by
   the retransmission ITSELF, immediately, rather than waiting for the next new-data send:
   `tcp_una_buf_process` (`tcp_conn_v3.pr.c:4767-4780`) arms it BELOW its send, so `rtt_seq` is the
   byte past the resent segment, where `tcp_snd_buf_process` arms ABOVE its send (`:4890-4894`
   against `:4909`) and so times new data on its FIRST byte. That asymmetry is the reference's and
   is now ours; it is also why Karn cannot suppress the sample, `ignore_rto_update` being
   `tcp_seq_le (rtt_seq, max_retrans_seq)` at `:1496`.
12. Receiving CWR toggles the "send ECE" bit, as the reference does, rather than clearing it. The
   two only differ for a CWR that arrives while the bit is already clear, which cannot happen:
   the ECN processing sits inside the ACK test, so a redundant CWR segment is rejected by the
   sequence test first. The test pins the observable half (the first CWR stops the ECE echo).
13. `OPEN_ACTIVE` on an existing connection id does not reach the arc LISTEN -> SYN_SENT: the
   manager creates a fresh connection process for it, exactly as the reference does, so of the two
   arcs that leave LISTEN for SYN_SENT only the `SEND` one is reachable. Both are nevertheless
   correct: the SYN is built from the configured ISS, and a missing remote address or port turns
   the event into ABORT_NO_RST before anything is sent.
14. **`TCP Connection.Congestion Window Size (bytes)` is written one extra time, at connection
   establishment.** Found by the `tcp-transfer` validation case on 2026-12-10. It was the first
   of the four differences that case has produced so far (the others are 15, 16 and the
   write-count table below), and the sentence that used to stand here - "it is the ONLY
   difference that case found in the whole TCP send path" - was false when it was written: the
   case compared the sequence-number series by `count` alone, and issue 16 was sitting inside
   that series unseen. Our model writes the statistic when the connection reaches ESTABLISHED,
   with the initial window (`2 * MSS` = 2920 bytes in that case); the reference writes it only
   when the window CHANGES, so its series starts at the first acknowledgement, with 4380. Over
   that case's run the series are otherwise identical - 208 samples on their side, the same 208
   values on ours preceded by one more - so:

   | reduction of the cwnd series | reference | ours | compared? |
   |---|---|---|---|
   | `max` | 70622 | 70622 | yes, passes exactly |
   | `count` | 208 | 209 | **no** - this difference, and nothing else |
   | `sum` | 12747471 | 12750391 (= theirs + 2920) | no |
   | `mean` | 61285.918269230766 (n = 208) | 61006.65550239234 (n = 209) | no |

   Quantified: a `count` of the series is high by exactly 1 and a `mean` is pulled towards the
   initial window by `(cwnd_0 - mean) / n` = `(2920 - 61285.918269230766) / 209` = **-279.26
   bytes, -0.456 %**. `max`, `min` and `last` are unaffected, which is why the case compares
   `max` and says so. (An earlier version of this table published the reference mean as
   `60702.242857142854`, which is the sum of the 208 samples divided by 210 - the sample count
   plus the converter's `0 Undefined` and `Vector end` rows. No reduction in this project
   produces that number: `reduce()` counts samples. The reference's own summary export says
   61285.918269230766, and so does our reduction of their staged series.) It is left
   unfixed on purpose: writing a statistic at a state transition is a defensible reading of the
   same model and the fix is one line, but it is a change to the `tcp` module's observable output
   and belongs with its own test rather than in a validation branch.

   **Correction, 2026-12-20 (finding T11).** "The reference writes it only when the window
   CHANGES" is too strong, and reading it as a general rule would be wrong. The reference has
   write points that fire whatever the value is: `tcp_cwnd_stat_update()` at the end of
   `tcp_frfr_processing` (`tcp_conn_v3.pr.c:1989`) runs on every pure duplicate ACK, including
   the ones below the fast-retransmit threshold, which change nothing. That does not change the
   figures in the table above - the `tcp-transfer` operating point produced no loss and so no
   duplicate ACK - but the claim holds only for this issue's own site, the ESTABLISHED
   transition, and not as a description of the reference's statistic. The smallest reproducing
   scenario is the case itself with `file_bytes` cut to one segment: open a connection, send
   1460 bytes, and count the samples of that statistic on the sender - 2 here, 1 there.

   **Two more statistics are written a different number of times, and they are NOT the same
   shape as this one.** This issue is +1 write on our side; these are hundreds of writes fewer,
   with the peak still exact. MEASURED on 2026-12-10 over **all ten seeds of both sides** (theirs
   from the per-seed `-vector_header` summaries, ours from the ten run directories; every seed
   gives the same numbers on both sides):

   | statistic | reference writes | our writes | difference | peak |
   |---|---|---|---|---|
   | `TCP Connection.Flight Size (bytes)`, server | 871 | 609 | **-262** | 64240 on both sides, exactly |
   | `TCP Connection.Flight Size (bytes)`, client | 482 | 3 | **-479** | 512 on both sides, exactly |
   | `TCP.Segment Delay (sec)`, global | 616 | 617 | **+1** | 0.505088 s on both sides (theirs prints 0.50508800000001219, their double clock) |

   So the peak amount of unacknowledged data - the quantity that says whether the send window
   behaves the same - agrees exactly on both connections, and only the write frequency differs.
   But -262 and -479 are not "one extra write at establishment", and the cause is in the write
   POINTS rather than in the quantity. Ours are four: an acknowledgement that advances SND.UNA, a
   segment with data going out, a retransmission, and a duplicate-acknowledgement event. The
   reference has those and two more - the end of each of its two send-buffer processing
   procedures, and its send-delay recording procedure - and those fire whether or not a segment
   was actually produced. That is why the gap is largest on the CLIENT: the client sends 212
   segments of which only one carries data, but it RECEIVES 401 data segments, and each reception
   takes it through send processing that writes the statistic on their side and nothing on ours.
   The value written is the same definition on both sides (SND.MAX - SND.UNA), which is why the
   peak agrees exactly. Our global `TCP.Segment Delay` count equals the 405 + 212 segments the
   two sides sent, so ours is the per-segment definition exactly; theirs is one fewer and which
   segment it drops is not known from a summary export. None of them is in the comparison: a captured reference entry needs a
   sample series and these three were only ever exported as summaries, which is one conversion
   per seed away and the cheapest addition the next capture of this case could make. Their
   write-count differences are then the finding, not a surprise.

   The lesson the coax case left behind applies again and is why all of this was found at all: a
   statistic's *shape* has to be compared on the series, not on a reduction. Issue 16 below is
   the same lesson paid for twice - the *shape* of the sequence-number series was compared by
   hand on two samples out of 405 and the series disagreed in the 405th.

15. **The client takes one more round-trip-time measurement than the reference does, on the
   acknowledgement of its own FIN, and that measurement is zero.** Found by the `tcp-transfer`
   case on 2026-12-10, in a statistic the case does not compare. Of the four differences that
   case has produced it is the one with the widest consequences outside it, because the RTO moves
   with it.

   Measured, and seed-independent on **all ten seeds of both sides** (theirs from the per-seed
   `-vector_header` summaries, ours from the ten run directories, where every one of the ten gives
   exactly `0.4375, 0.3828125`):

   | `TCP Connection.Segment Round Trip Time (sec)` | reference | ours |
   |---|---|---|
   | at the **server** (the bulk sender) | 16 samples, mean 0.32819923635911075 | 16 samples, mean 0.32819923635911075 |
   | at the **client** | **1** sample, 0.4375 | **2** samples, 0.4375 then 0.3828125 |

   The server's sixteen agree to all seventeen printed digits, so this is not a difference in the
   estimator, in its sampling policy for data segments, or in the slow-timer rounding. It is
   specific to the client, and the extra sample is written at t = 6.6807440 s - the instant the
   server acknowledges the client's FIN, which is the only segment the client sends after its
   512-byte request.

   Its value says what it is. `rtt_update` in `src/conn.cpp` takes the elapsed time with the slow
   timer's granularity (`Timer Granularity` 0.5 s here), so `ticks = 0` for a FIN acknowledged
   50.752 ms after it was sent, and the sample fed into the estimator is `0 * 0.5 = 0`. Then
   `srtt += rtt_gain * (0 - srtt)` is `0.4375 * (1 - 0.125) = 0.3828125` exactly, which is the
   number observed. So the smoothed estimate - and the RTO derived from it - is dragged down by
   the full estimator gain by a measurement of zero. The reference arms no measurement there.

   What it can and cannot cost. In this case: nothing compared. It happens on the client, after
   the client's last segment, on a connection that is closing; the eight compared numbers are all
   bytes, segments, sequence numbers, the congestion window and two times, and none of them is
   downstream of it.
   In general it is a defect worth fixing: any acknowledgement that arrives inside one timer tick
   of the segment it covers yields a zero sample, so a low-RTT connection would see its SRTT and
   RTO pulled towards zero rather than towards the true RTT - the floor at `Minimum RTO` is what
   stops that becoming a spurious retransmission here. Whether the reference clamps the sample to
   one tick instead of zero, or simply does not measure a FIN, cannot be told from the client's
   single sample, and that is the open question: it needs a scenario where a DATA segment is
   acknowledged inside one tick. This case cannot produce one, because its round trip is 50 ms
   against a 500 ms tick but every data segment of it is acknowledged a whole number of ticks
   later by the time the queue has built.

   Smallest reproducing scenario: the case with `file_bytes` cut to one segment. The client opens,
   sends the request, receives one segment and the marker, and closes - and the client's
   `Segment Round Trip Time` series has 2 samples, the second being 0.875 times the first.

   Left unfixed here for the same reason as issue 14: it is a change to the `tcp` module's own
   behaviour (not just its statistics - the RTO moves) and it belongs with its own test, in that
   module, rather than in a validation branch.

16. **A pure acknowledgement offered one past an unacknowledged FIN goes out as that FIN again,
   which is what the reference does and NOT what the RFCs prescribe.** Found by the independent
   review of the `tcp-transfer` case on 2026-12-10, inside a statistic the case already compared
   - which is why it is worth stating how it hid. **FIXED** in the `tcp` module (the behaviour is
   now the reference's); this entry records the deviation from the RFCs that the fix takes on, and
   it is a deviation we keep on purpose, because parity with the reference model is this project's
   goal. Both answers, stated separately, because they differ:

   * **What the reference model does.** Its sequence-space accounting is the RFC's: the FIN
     occupies one sequence number, and after sending it SND.NXT is the FIN's sequence number plus
     one (its segment-send procedure lengthens the segment by one for the FIN and hands
     `seq + seg_len` back to the caller as the new SND.NXT; the close path then sets SND.MAX to
     it). But that same procedure - the ONE place every segment leaves a connection through -
     carries a second rule: a segment of zero sequence length offered at SND.FIN_SEQ + 1, while
     the FIN is still unacknowledged, has the FIN flag put back on, its sequence number
     DECREMENTED to SND.FIN_SEQ and its length set to one. So the model never emits a bare
     acknowledgement one past its own unacknowledged FIN; it retransmits the FIN with the current
     acknowledgement number instead, and SND.NXT does not move (the rewritten segment hands back
     the same `seq + seg_len`).
   * **What the RFCs say.** RFC 793 section 3.3 and RFC 9293 section 3.4 agree that a FIN
     occupies one sequence number, so SND.NXT after it is SND.FIN_SEQ + 1 - no disagreement
     there. The difference is the segment: RFC 793 section 3.9 and RFC 9293 section 3.10.7.4
     prescribe `<SEQ=SND.NXT><ACK=RCV.NXT><CTL=ACK>` for the acknowledgement a connection sends
     on receiving a peer's FIN, i.e. a pure ACK at SND.FIN_SEQ + 1 with no FIN flag. Nothing in
     the RFCs forbids the reference's segment either - a retransmission of an unacknowledged FIN
     is always allowed, and both segments acknowledge the same RCV.NXT, so the close completes
     identically - but it is not the segment the event-processing rules name, and its sequence
     number is one lower.

   What it cost before it was fixed, measured on the `tcp-transfer` case over all ten seeds:
   our last segment's sequence number was one higher than the reference's on BOTH connections
   (server 840361 vs 840360, client 250514 vs 250513), and so was the sum of each series
   (222082575 -> 222082576; 53107219 -> 53107220). Nothing else moved: the segment counts (405
   and 212), every other sample of both series, the congestion window, the delays and the byte
   counts were already identical.

   **How it hid, which is the part worth keeping.** The case compared that series by `count`
   alone, and `count` is the one reduction of it that cannot see a sequence number at all;
   `max`, `sum` and `last` of the SAME samples all miss by one against the case's declared 0.5
   band and fail on every seed. The case's own notes then asserted the opposite twice - "the same
   405 segments with the same sequence numbers" and a spot check of "the first two data segments"
   out of 405. The case now compares `max` of that series as well, so this quantity cannot hide
   again, and the measured counterfactual is in the commit: with the fix reverted, the case
   reports 7 pass / 1 fail instead of 8 pass / 0 fail.

   Smallest reproducing scenario, and the module's own test for it: a **simultaneous close**.
   Both FINs cross on the wire, so each side acknowledges the peer's FIN while its own is still
   in flight, and the acknowledgement goes out as the FIN again at the FIN's own sequence number
   (`tests/test_handshake.cpp`). The `tcp-transfer` case reaches the same rule the slow way: the
   server's FIN is the last frame of a 4.8 s transmit queue, so the client's FIN arrives before
   the acknowledgement of the server's.

   **One companion rule, and an open reachability question.** The same procedure in the reference
   also puts the FIN on a segment that REACHES the FIN's sequence number - zero length offered at
   SND.FIN_SEQ exactly, or the last data segment when `Send FIN with Data` is enabled. On our
   side that half lives in the callers (`send_data` with `with_fin`, `send_fin_segment`), because
   they own the send sequence variables the piggyback moves, and the two agree for every path we
   can produce: when the close path is ready to send the FIN, it sends it, so no zero-length
   segment is ever offered at SND.FIN_SEQ in between. What is NOT settled is whether some path
   can offer one there - a pure acknowledgement emitted after the application's CLOSE but before
   the FIN leaves - in which case the reference would turn it into the FIN and we would not. It
   is unreachable in every scenario the module's tests and the validation case produce, and it is
   recorded here rather than guessed at: the honest next step is the lossy case, where the close
   overlaps retransmission.

17. **Three orderings inside the advancing-ACK path, settled by reading the reference on
   2026-12-20.** `tcp_new_reno_retransmit` runs BEFORE `tcp_rtt_measurements_update`
   (`tcp_conn_v3.pr.c:1381` against `:1390`) and clears `rtt_active` at `:7939`, so a New Reno
   partial ACK takes no round-trip sample of its own - the retransmission it sends arms the next
   one instead (finding T3). `tcp_cwnd_update` runs after both, at `:1418`. And
   `fast_retransmit_occurring`, set at `:1936` and `:1952` and read as an early return by
   `tcp_data_send` at `:4367`, is set on EVERY duplicate-acknowledgement event that reaches the
   non-SACK branch - including the New Reno in-recovery case at `:1954-1960`, which only inflates
   the window and sends nothing - and is NOT set by `tcp_new_reno_retransmit`, which sends a
   partial-ACK retransmission and then lets new data follow it (finding T4). Ours had both the
   other way round. The second half of T4 has no observable of its own and is parity only.

## Congestion-control hook (issue #294)

`include/netlab/tcp/cc.hpp`, `src/cc.cpp`. Everything that sets the slow-start threshold or grows
the window now asks a `cc::CongestionOps`, shaped after Linux's `struct tcp_congestion_ops`
(`include/net/tcp.h`, `net/ipv4/tcp_cong.c`) and ns-3's `TcpCongestionOps`
(ns-3's src/internet/model/tcp-congestion-ops.h), in bytes as the model keeps the window:

| operation | Linux / ns-3 | where `conn.cpp` calls it |
|---|---|---|
| `init` | `.init` / `Init` | `cc_start`, once, on every way out of the handshake ("Congestion-control lifecycle" below) |
| `ssthresh` | `.ssthresh` / `GetSsThresh` | fast retransmit, retransmission timeout, SYN-ACK resend, ECN-Echo |
| `cong_avoid` | `.cong_avoid` / `IncreaseWindow` | `cwnd_update`, the growth half (the flavour's recovery arithmetic stays the connection's) |
| `cwnd_on_ece` | (ns-3 `EnterCwr`) | ECN-Echo reduction |
| `set_state` | `.set_state` / `CongestionStateSet` | every change of `CaState` (Open, CWR, Recovery, Loss) |
| `cwnd_event` | `.cwnd_event` / `CwndEvent` | first send from idle (`tx_start`), idle restart, CWR complete, loss, and for DCTCP the receiver's CE / no-CE |
| `in_ack_event` | `.in_ack_event` | every ACK of new data, after the delivered counters moved |
| `pkts_acked` | `.pkts_acked` / `PktsAcked` | every ACK of new data, with a Karn-clean RTT sample when the algorithm asks for one |
| `has_cong_control`, `cong_control` | `.cong_control` / `CongControl` | issue #298: every ACK that found data outstanding, after the rate sample; the connection then leaves the window to the algorithm |
| `needs_pacing` | `SK_PACING_NEEDED` set in `.init` | issue #298: the connection paces whatever the `Pacing` row says |

Linux calls `.ssthresh` before `.set_state`; ns-3 the other way round. This follows Linux. The
connection keeps a Linux-style state (`CaState`, returning to Open when SND.UNA passes the
highest sequence sent at the last change) and `tcp_cwnd_validate`'s `is_cwnd_limited`.

**The reference's arithmetic is the default algorithm, unchanged.** `cc::Algorithm::reference` is
`tcp_conn_v3.pr.c`'s own `tcp_cwnd_update` (`:1749-1795` growth), `:2573-2577` / `:2841-2856`
(the threshold), `:1849-1859` (ECN), moved behind the interface with no change of arithmetic or
order. Proven before the hook was used for anything else: commit `677d1f69` added
`tests/test_cc_neutrality.cpp`, a hidden case that dumps the full trace of 86 transfers (Basic,
Tahoe, Reno, New Reno; SACK on and off; MSS and byte send thresholds; no loss, periodic, burst
and retransmission loss; ECN marking; an idle restart; window scaling; a non-default initial
window: every segment, statistic sample with 17 digits, application event and run error). Its
86 dumps from `677d1f69` and from the hook commit `32bdcf0e` are byte-identical (`diff -rq`), as
are the ten-seed raw vectors and the report of `netlab-validate run tcp-transfer`
(2026-12-22, GCC 15.2 Debug ASan/UBSan). The 86 dumps were taken again on 2026-12-23 from the
tree of the commit that adds CUBIC, PRR and DCTCP, and are identical again.
What a non-reference algorithm changes that the reference does not have is gated on
`cc_->id() != reference`, so the reference path cannot see it:

- a retransmission timeout inside a recovery recomputes the threshold and raises the loss event
  only from Open/Disorder (Linux `tcp_enter_loss` keeps the threshold of a recovery in progress);
- the window does not grow in CWR or Recovery (Linux `tcp_may_raise_cwnd`), whatever the ECE bit;
- New Reno's partial-ACK arithmetic applies in a non-SACK Recovery only: not after a timeout
  (the reference's finding T15) and not in a SACK recovery, where the reference deflates a window
  it never inflated (finding T20);
- a timeout records `snd_recover` under New Reno as RFC 6582 section 3.2 step 4 says (T15 again).

Two statistics exist only for a non-reference algorithm, so a reference connection publishes
exactly its set: `TCP Connection.Congestion Control State` (the `CaState` value) and
`TCP Connection.Slow Start Threshold (bytes)`.

## CUBIC, PRR and DCTCP (issue #294)

### Selection

Three rows of `TCP Parameters` that the reference does not have (`params.cpp`,
`tcp_extension_rows()`; the 38 reference rows are unchanged):

| row | values | default |
|---|---|---|
| `Congestion Control Algorithm` | `Reference`, `CUBIC`, `DCTCP`, `BBR` (issue #298, below) | `Reference` |
| `CUBIC.HyStart` | `Enabled`, `Disabled` | `Enabled` |
| `Recovery Algorithm` | `Reference`, `PRR` | `Reference` |

The flavour rows (`Fast Retransmit`, `Fast Recovery`, `Selective ACK (SACK)`) still choose the
recovery mechanics. The tests and the oracle run CUBIC with New Reno and SACK.

### CUBIC (RFC 9438) and HyStart

`src/cc_cubic.cpp`, ported from Linux `net/ipv4/tcp_cubic.c` (git blob
`a88e4bf86150f06eb3c0d3da99761e5d45c8f6a3`, GPL-2.0-only) and `tcp_slow_start` /
`tcp_cong_avoid_ai` from `net/ipv4/tcp_cong.c` (blob `526f6ef12a4b2bf3d22c8eae14f48eaef07215aa`),
copied on 2026-12-22 into `~/.cache/import-survey/linux-cc/`. The file's header lists every change.
**The cube root is Linux's `cubic_root`**: a 64-entry table for the leading bits and one
Newton-Raphson step, all integer. It was chosen over `std::cbrt` because the window has to be
the same bits on every platform and compiler, and over an exact integer root because it is what
Linux computes. Its error is at most one unit plus 0.2 % over CUBIC's domain (test). HZ is 1000:
`tcp_jiffies32` is simulation time in whole milliseconds and `bictcp_clock_us` in whole
microseconds, both truncated from integer picoseconds; nothing in the algorithm is a double.

Where ns-3's `TcpCubic` (cross-read, ns-3-dev `8e24dcab`) differs from Linux, and therefore from
this port: K and the target in `double` through `std::pow`; HyStart's ACK-train threshold
`delayMin` where Linux halves it without pacing; `HyStartDelayMax` 1000 ms (Linux 16 ms);
`CubicDelta` 10 ms where Linux ignores RTT samples for one second (`HZ`) after an epoch starts;
no clamp of slow start at ssthresh. Both use the same integer Reno-friendly factor
`beta_scale = 8 (1024 + 717) / 3 / (1024 - 717) = 15`, i.e. 8/15 = 0.533 segment a round trip
against RFC 9438's 3 (1 - beta) / (1 + beta) = 0.529.

### PRR (RFC 6937, RFC 9937)

`src/cc_prr.cpp`, ported from ns-3's src/internet/model/tcp-prr-recovery.cc at ns-3-dev
`8e24dcabcfe202dd00184eb362b56cfc3064fcd9` (GPL-2.0-only, Copyright (c) 2018 NITK Surathkal). That
commit is newer than the ns-3.46 release and carries the RFC 9937 corrections: RecoverFS from
SND.NXT - SND.UNA with the SACK refinement, the one-segment-per-duplicate-ACK estimate only
without SACK, and 64-bit products. `Recovery Algorithm = PRR` replaces the reference's SACK
recovery window (ssthresh for the whole recovery) with `pipe + sndcnt` on every ACK of the
recovery: DeliveredData is the change in SND.UNA plus the change in SACKed bytes, `prr_out` counts
every byte sent in the recovery, safeACK is "this ACK advanced SND.UNA", and the recovery ends with
cwnd = ssthresh (RFC 6937, Linux `tcp_end_cwnd_reduction`, ns-3's `TcpSocketBase`). It applies to
a SACK recovery only; without SACK the reference's recovery runs.

### DCTCP (RFC 8257)

`src/cc_dctcp.cpp`. The sender is Linux `net/ipv4/tcp_dctcp.c` (blob
`5b457f68a581ba9bfa2687a13fa6f1fd4a3f115b`, GPL-2.0-or-later) with `tcp_reno_cong_avoid`: alpha in
1/1024 with g = 1/16 updated once per window from the delivered and ECE-delivered bytes,
`ssthresh = cwnd - cwnd * alpha / 2048`, and the loss reaction `ssthresh = cwnd / 2` on entering
Recovery or on a timeout (RFC 8257 section 3.5). It falls back to Reno when ECN was not
negotiated, as Linux's `dctcp-reno` does. Selecting DCTCP negotiates ECN whatever `ECN
Capability` says (Linux `TCP_CONG_NEEDS_ECN`). The receiver half lives in Linux's `tcp_dctcp.h`,
which the copy above does not include, so it is ns-3's `TcpDctcp::CeState0to1/1to0`
(`tcp-dctcp.cc`, ns-3-dev `8e24dcab`, GPL-2.0-only): ECE on every ACK while the last segment was
CE, no latching until CWR, and on a change of CE state the delayed ACK goes out first with the
previous state and the segment is acknowledged at once (RFC 8257 section 3.2).

**ECN marking.** It exists and nothing in `ip` was changed for DCTCP. `ip`'s RED
(`sim/modules/ip/src/qos.cpp`) with `ce_marking` marks an ECT datagram CE instead of dropping it,
TCP asks for ECT through `inet_encap_req.ECN`, and the receiver reads
`inet_encap_ind.congestion_experienced`. DCTCP's step marker (mark when the instantaneous queue
is at least K) is RED with exponential weight 0 (the average is the queue length at arrival) and
minimum = maximum threshold = K. One caveat: RED's idle decay with zero elapsed slots keeps the
previous average for under a millisecond after the queue empties. The dumbbell test uses the
harness's own step marker (`tests/dumbbell.cpp`), not `ip`'s RED: the tests of this module do not
link `ip`.

### Refused, by name

- **ECT on retransmissions, SYN, SYN-ACK and pure ACKs** (ns-3 `tcp-dctcp-test` cases 1 and 2,
  RFC 8257's recommendation, Linux's ECN++): the model marks first transmissions of data only,
  as the reference does (`conn.cpp`, `inet_encap_req.ECN`).
- **DCTCP's PRR-paced CWR reduction** (Linux `tcp_cwnd_reduction`): the window is set to the new
  threshold at once, as ns-3 does.
- **PLB** (Protective Load Balancing, `tcp_plb_*`): there is no flow-label rehash to drive.
- **AccECN, L4S, ECT(1)**: not ported.
- **PRR without SACK**: the reference's recovery runs.
- **Linux `undo_cwnd`** (spurious-retransmission undo, for all three): there is no undo
  machinery (no timestamps-based or D-SACK detection of a spurious recovery).
- **HyStart++** (RFC 9406), and every other algorithm (BBR came with issue #298, below).

### Oracle comparison: ns-3.46 on the dumbbell

The oracle is `~/netlab-oracles/ns3/tcp-cubic-dumbbell/cubic_dumbbell.cc` (outside the
repository: it is an oracle, not an import), built with `g++ (Ubuntu 15.2.0-16ubuntu1) 15.2.0`,
`-std=c++20 -O2`, against the packaged `libns3-dev 3.46-2`; `make_ref.sh` beside it wrote
`sim/validation/reference/tcp-cubic-dumbbell/ns3.ref` on 2026-12-22 (UTC; its header records the
source's sha256). The same dumbbell here is `tests/dumbbell.cpp`: senders and receivers on
links without serialisation (10 Gbit/s in ns-3), one router port at 10 Mbit/s and 20 ms with a
50-packet drop-tail FIFO, frames of TCP segment + 20 + 2 bytes, MSS 1460, IW 10, delayed ACK 2
segments / 200 ms, no timestamps, window scaling, minimum RTO 1 s, HyStart on, SACK, bulk send
from 1 s to 60 s, measured over [20, 60) s. Ours: `netlab_tcp_cc_oracle`
(`tests/test_cc_oracle.cpp`), GCC 15.2 Debug ASan/UBSan, 2026-12-23, at `895079f3` -- the kernel's
order of one instant is the reference's from that commit (finding K72), and the two-flow table
moved with it; what it was before is given beside each figure.

| one flow, CUBIC, SACK, classic recovery | ns-3.46 | ours |
|---|---|---|
| goodput (bit/s) | 9 720 388 | 9 720 388 |
| mean cwnd (bytes) | 112 202.7 | 111 377.5 (-0.74 %) |
| max cwnd = cwnd at every loss (bytes) | 125 560 | 125 560 |
| mean time between fast recoveries (s) | 2.8202 | 2.8395 (+0.68 %) |
| first fast recovery (s) | 1.335099 | 1.335066 |
| fast recoveries / timeouts / retransmissions (whole run) | 21 / 1 / 142 | 22 / 0 / 141 |

| two flows, the second started at 9.90, 9.95, 10.00, 10.05, 10.10, 10.20 s (six-run means) | ns-3.46 | ours |
|---|---|---|
| Jain's index | 0.9778 (0.924 ... 0.993) | 0.9708 (0.897 ... 1.000); was 0.9845 (0.957 ... 1.000) |
| mean time between fast recoveries (s) | 2.146 | 2.213 (+3.1 %); was 2.233 (+4.0 %) |
| mean cwnd at a loss (bytes) | 63 279 | 64 747 (+2.3 %); was 64 257 (+1.5 %) |
| sum of goodputs | the link | the link, within 0.08 % |

| one flow, CUBIC with PRR, SACK | ns-3.46 `TcpPrrRecovery` | ours |
|---|---|---|
| goodput (bit/s) | 9 720 388 | 9 720 388 |
| mean cwnd (bytes) | 98 166.6 | 111 948.2 (+14.0 %) |
| mean cwnd at a loss (bytes) | 108 040 | 125 560 (+16.2 %) |
| mean time between fast recoveries (s) | 2.9274 | 2.8419 (-2.9 %) |

Findings, each with its evidence; none is tuned away.

- **C1. The single-flow sawtooth agrees.** The same loss instant at the end of slow start (33 us
  apart), the same W_max (86 segments, the BDP of 36 plus the 50-packet buffer), the same period
  within 0.7 % and the same mean window within 0.8 %. HyStart ends slow start in neither
  simulator: both windows reach 171 segments and lose about half of it at 1.335 s. Where the
  reasoning stops: why neither HyStart test fires was not traced; the delay test looks only at
  the first 8 RTT samples of each round, which is the likely reason.
- **C2. ns-3 times out in the recovery from that overshoot; we do not.** ns-3's window stays at
  119 segments from 1.335 s until a timeout at 2.437 s, 1.10 s later with a 1 s minimum RTO, which
  reads as a retransmission of that episode lost and not detected; ours leaves that recovery by
  1.588 s and takes two further fast recoveries at 1.609 s and 1.978 s (asserted), which is the 22
  against 21. Where the reasoning stops: the lost retransmission in ns-3 is inferred from the
  timing, not traced.
- **C3. ns-3.46's PRR is the pre-RFC 9937 one.** Its `tcp-prr-recovery.cc` at tag `ns-3.46`
  (fetched from gitlab.com/nsnam/ns-3-dev on 2026-12-23 into
  `~/.cache/import-survey/ns-3.46-prr/`) sets RecoverFS from the pipe (`:64`) and adds a segment per
  duplicate ACK with SACK on (`:74-76`), the two defects ns-3-dev `8e24dcab` fixed and whose fixed
  form is ported here; ns-3-dev's own comment says the first "makes PRR overshoot ssThresh at
  recovery exit". An overshoot leaves the queue fuller after each recovery, so the next loss comes
  at a smaller window: ns-3's cwnd at a loss is 74 segments with PRR against 86 without, ours is
  86 in both. **Demonstrated 2026-12-23 (issue #298):** our port with exactly those two lines put
  back as ns-3.46 has them (RecoverFS = the pipe at entry; one segment per duplicate ACK whatever
  SACK says), in a scratch build of `7550ad08` merged with main (GCC 15.2 Debug ASan/UBSan; the
  patch is kept as `~/netlab-oracles/ns3/tcp-cubic-dumbbell/c3-prr-ns346-defects.patch`, not in
  the tree), gives a mean cwnd of 97 449.2 bytes against ns-3.46's 98 166.6 (-0.73 %; the fixed
  port +14.0 %), a mean cwnd at a loss of 106 580 against 108 040 (-1.4 %; fixed +16.2 %) and a
  mean time between fast recoveries of 3.0287 s against 2.9274 s (+3.5 %; fixed -2.9 %), with the
  same goodput. The two defects explain the difference; which of the two carries how much was not
  separated.
- **C4. ns-3.46 without SACK collapses on this dumbbell; ours does not.** `1flow-nosack-classic`
  in `ns3.ref`: 4.71 Mbit/s, 560 fast recoveries and 9 timeouts; ns-3's window peaks at 172
  segments in the first second and then spends most of the run at 2 to 3 segments, entering a
  recovery about once a round trip (its cwnd trace from 20 s to 21.5 s). Ours with New Reno and
  no SACK fills the link with no timeout (asserted in `test_cc_oracle.cpp`). Not traced into ns-3;
  recorded, and not compared against.
- **C5. The two-flow share is phase-sensitive in both.** One run is not evidence either way: ns-3's
  own Jain index moves from 0.924 to 0.993 when the second flow starts 50 ms later, and ours from
  0.897 to 1.000. The six-run means agree within 0.007. The order of one instant is one more
  phase: changing it (finding K72, 2026-12-23) changed four of our six runs -- 9.90, 9.95, 10.00
  and 10.20 s, by up to 0.094 in the index -- and moved the mean from 0.007 above ns-3's to 0.007
  below it.

### DCTCP: oracle comparison, ns-3.46 `TcpDctcp` on the dumbbell

The oracle is `~/netlab-oracles/ns3/tcp-dctcp-dumbbell/dctcp_dumbbell.cc`, derived from the CUBIC
one above (outside the repository: an oracle, not an import), built the same way; `make_ref.sh`
beside it wrote `sim/validation/reference/tcp-dctcp-dumbbell/ns3.ref` on 2027-01-01 (UTC; its
header records the source's sha256, `822dce81...`). The dumbbell is the CUBIC one with DCTCP on
every node and the bottleneck marking: RFC 8257 section 3.1's step, CE on an ECT frame that finds
K or more frames waiting behind the one on the wire. In ns-3 that is a DropTail device queue of
one packet behind a `RedQueueDisc` with QW 1, MinTh = MaxTh = K - 1, **Gentle off**, ECN, no hard
drop and a limit of 49, so both sides drop a frame that finds 50 waiting. Ours: the harness's
marker (`sim/testing/include/netlab/testing/bottleneck_router.hpp`), `netlab_tcp_cc_oracle`
(`tests/test_dctcp_oracle.cpp`), measured 2027-01-02 in a GCC 15.2 Release build of
`sim/dctcp-oracle` (off main `898e4f97`).

**Gentle has to be off.** ns-3's `RedQueueDisc` defaults to Gentle on, and then MinTh = MaxTh is
not a step: from MaxTh to twice MaxTh it marks with a probability rising from MaxP to 1
(`red-queue-disc.cc`, `CalculatePNew`). The first oracle run (2027-01-01) had the default and
marked about half as often as the step does (K 20: 1 846 frames in [20, 60) s against 4 088),
with the queue 4 ms longer; against it ours read +108 % in marks. The numbers below are all with
Gentle off.

| one flow | K = 20, ns-3.46 | ours | K = 10, ns-3.46 | ours |
|---|---|---|---|---|
| goodput (bit/s) | 9 720 388 | 9 720 388 | 9 720 388 | 9 720 388 |
| mean cwnd (bytes) | 80 261.7 | 79 535.8 (-0.90 %) | 65 794.5 | 65 333.7 (-0.70 %) |
| max cwnd (bytes) | 83 203 | 83 220 (+0.02 %) | 68 612 | 68 620 (+0.01 %) |
| frames marked in [20, 60) s | 4 088 | 3 847 (-5.9 %) | 4 439 | 4 419 (-0.45 %) |
| mean wait, arrival to start of transmission (ms) | 21.155 | 21.805 (+3.1 %) | 9.289 | 10.135 (+9.1 %) |
| drops / fast recoveries / timeouts (whole run) | 26 / 0 / 0 | 0 / 0 / 0 | 0 / 0 / 0 | 0 / 0 / 0 |

| two flows, K = 20, the second started at 9.90 ... 10.20 s (six-run means) | ns-3.46 | ours |
|---|---|---|
| Jain's index | 0.9994 (0.9987 ... 0.9999) | 0.9973 (0.9861 ... 1.0000) |
| sum of goodputs | the link | the link, in every run |
| sum of the two mean windows (bytes) | 81 559 | 79 785 (-2.2 %) |
| frames marked in [20, 60) s | 6 870 | 6 311 (-8.1 %) |
| mean wait (ms) | 21.025 | 21.630 (+2.9 %) |
| drops (whole run) | 26, all in the first flow's slow start | 0 |

Findings, each with its evidence; none is tuned away.

- **D1. The single flow agrees.** The same goodput, the window within 1 % and its maximum within
  17 bytes, at both thresholds.
- **D2. Ours holds the queue a little longer and marks a little less.** The wait is longer by
  0.65 ms at K 20, 0.85 ms at K 10 and 0.6 ms in the two-flow runs (about half a frame time,
  1.2 ms), and the marks are fewer by 6 % at K 20, 0.45 % at K 10 and 8 % with two flows. Both
  sides mark on the same count, frames waiting at the arrival, so a longer queue with fewer marks
  is not explained by the rule. Where the reasoning stops: neither side's per-frame queue was
  traced against the other's. Recorded, not explained.
- **D3. ns-3 loses 26 frames in slow start at K 20; ours loses none. The cause is ns-3's
  receiver, not the queue and not the window.** Checked in the order the three could be:
  (1) **the queue's hard limit is the same:** ns-3's queue disc holds 49 and its device queue 1,
  so the 50th waiting frame is dropped, as ours drops a frame that finds 50 waiting
  (`bottleneck_router.hpp`, `port.limit`); (2) **ns-3 does drop on the limit with UseHardDrop
  false:** UseHardDrop governs only RED's own forced decision; the internal queue's limit drops
  whatever it says (`red-queue-disc.cc`, `DoEnqueue`); (3) **the initial window and threshold
  are the same:** IW 10 on both, ssthresh unbounded on both (ns-3 `InitialSlowStartThreshold`
  UINT32_MAX). What differs is the first ACK: ns-3's receiver acknowledges the first data segment
  at once ("Always respond to first data packet to speed up the connection",
  `tcp-socket-base.cc:2387` and `:2441`, where the handshake completes), so its first ACK covers one
  segment (14 600 -> 16 060 bytes at 1.085275 s) and every later ACK pairs segments a segment
  later; ours follows the reference, which counts segments from the first
  (`tcp/tcp_conn_v3.pr.c:5641-5659`, `tcp_seg_and_timer_based_ack_schedule`), so its first ACK
  covers two (14 600 -> 17 520 at 1.086446 s). Each ns-3 round therefore acknowledges a segment
  fewer: the windows at the ends of the first three rounds are 10, 19 and 37 segments in ns-3 and
  10, 20 and 40 in ours. A slow-start round builds a queue about as long as its increase, so ours
  first finds 20 waiting in the third round (first mark 1.153478 s) and ns-3 only in the fourth
  (1.194314 s). Each reacts about 67 ms after its first mark, ours at 79 segments and ns-3 at 111,
  and 111 is past the 86 that the path (36) and the queue (50) hold: ns-3 drops from 1.230362 to
  1.259201 s; ours' queue peaks at 42. The threshold shows it: in ns-3, K 17 puts the first marks
  in the third round and loses nothing; K 18 marks once there, at 1.148709 s, and still loses 23;
  K 19, 20 and 21 first mark in the fourth and lose 24, 26 and 28 (`--stop=3 --trace=1`, the same
  build). At K 10 both mark early enough and neither loses anything. Why ns-3 did not react to the
  single mark at K 18 was not traced. Not our defect, so no finding is filed and
  `test_dctcp.cpp`'s no-drop assertion stands; the slow start is pinned in
  `test_dctcp_oracle.cpp` with ns-3's figures beside ours.
- **D4. The two-flow share is phase-sensitive, as with CUBIC (C5).** Ours moves from 0.9861
  (second flow at 10.10 s) to 1.0000, ns-3 from 0.9987 to 0.9999; one run's split says little,
  and the six-run means are within 0.0021. DCTCP's share is much more even than CUBIC's in both.

### Tests

| file | what it pins |
|---|---|
| `test_cc_neutrality.cpp` | the hidden 86-transfer dump the hook was proven neutral with (`[.][neutrality]`, `NETLAB_TCP_DUMP_DIR`) |
| `test_cubic.cpp` | Linux's cube root against `std::cbrt` and K for W_max 100; the window after one loss inside W(t - RTT) .. W(t + RTT) of RFC 9438 eq. 1 for 12 s, and at W_max at t = K; the Reno-friendly region growing 8/15 segment a round trip; fast convergence (W_max = cwnd (1 + beta) / 2) and its plateau; a timeout resetting the epoch |
| `test_prr.cpp` | ns-3's `tcp-prr-recovery-test.cc`, all six rows, translated; RFC 6937's shape of a whole recovery (one segment sent for every two delivered, ending at ssthresh) |
| `test_dctcp.cpp` | ns-3's `tcp-dctcp-test.cc` "DCTCP falls to New Reno for slowstart" and case 3 (ECE only on the ACK of a CE segment, with the delayed ACK flushed first), `tcp-dctcp-loss-test-suite.cc` (a loss halves at alpha 0); alpha's EWMA step by step and at F = 1/2; the Reno fall-back; one DCTCP flow on a K = 20 step-marking dumbbell: no drop, no recovery, the link full, the window near BDP + K |
| `test_cc_oracle.cpp` | the three CUBIC tables above against `ns3.ref`, and a two-flow CUBIC run bit-identical at 1/2/4 partitions x 1/2/4/8 threads (`[.oracle]`, ctest `netlab_tcp_cc_oracle`) |
| `test_dctcp_oracle.cpp` | the two DCTCP tables above against `tcp-dctcp-dumbbell/ns3.ref`, with the tolerances measured there; one flow's slow start at K 20 (the window's rounds 10, 20 and 40 segments, the first mark in [1.15, 1.16) s, the queue under 50, no drop; D3); a two-flow DCTCP run, its marks and every frame's arrival and start, bit-identical at 2 partitions on 4 threads against 1 on 1 (`[.oracle]`, ctest `netlab_tcp_cc_oracle`), and at every one of 1/2/4 partitions x 1/2/4/8 threads (ctest `netlab_tcp_dctcp_determinism_extended`, label `extended`, the Release leg) |

The packetdrill scripts (issue #294's optional item) were not translated.

Counted 2026-12-23 on the commit that adds this section (`--list-tests`): `netlab_tcp_tests`
runs 112 cases by default; 5 more are `[.oracle]` (ctest `netlab_tcp_cc_oracle`) and 1 is
`[.][neutrality]`.

## Delivery-rate sampling, pacing and BBRv1 (issue #298)

### Selection

`Congestion Control Algorithm` gains `BBR` (value 3), and one more extension row:

| row | values | default |
|---|---|---|
| `Pacing` | `Disabled`, `Enabled` | `Disabled` |

BBR paces whatever `Pacing` says (Linux sets `sk_pacing_status = SK_PACING_NEEDED` in
`bbr_init`; `CongestionOps::needs_pacing()`). `Pacing = Enabled` with any other algorithm paces
at Linux's `tcp_update_pacing_rate`. The reference algorithm with `Pacing = Disabled` - the
default - runs none of this: `rate_on_` is false, the sampler is never fed, no pacing timer is
armed, and the statistics below are not registered.

| statistic (per connection) | registered for | written |
|---|---|---|
| `TCP Connection.Pacing Rate (bits/sec)` | BBR, or `Pacing = Enabled` | when it changes |
| `TCP Connection.Delivery Rate (bits/sec)` | the same | every valid rate sample |
| `TCP Connection.RTT Sample (sec)` | the same | every ACK with an RTT sample (Linux `seq_rtt_us`, the oldest segment it covers) |
| `TCP Connection.BBR Mode`, `... BBR Pacing Gain`, `... BBR Bottleneck Bandwidth (bits/sec)`, `... BBR Min RTT (sec)` | BBR | when they change |

### The delivery-rate sampler

Every Linux file of this section is from stable tag v6.12, commit
`adc218676eef25575469234709c2d87185ca223a`, fetched from git.kernel.org on 2026-12-23 into
`~/.cache/import-survey/linux-cc/v6.12/`.

`include/netlab/tcp/cc_rate.hpp`, `src/cc_rate.cpp`: Linux `net/ipv4/tcp_rate.c` (v6.12, git blob
`a8f6d9d06f2eb1893c65dec678edb92211fee52f`, GPL-2.0-only) and the parts of `tcp_input.c` (blob
`2d844e1f867f0a67187fcd7f5eed2e30156f2bd7`) that feed it, with `lib/win_minmax.c` (blob
`ec10506834b6291ad189381c7cbf544ebe5fc4ec`) - the draft-cheng-iccrg-delivery-rate-estimation
algorithm. The file header lists every change. The reference model has no skbs, so a
`RateSampler` keeps its own per-segment record beside the reference's SACK scoreboard, with
Linux's `sacked` bits and `tx` fields, and counts in packets as Linux does (every count has a
byte twin, which is what ns-3 counts). Old ACKs and ACKs of unsent data take no part; the
connection feeds it in Linux's order: the SACK blocks, the cumulative ACK, a duplicate ACK without
SACK (`tcp_add_reno_sack`), the loss marking, then `tcp_rate_gen` with the RTT update first, then
`cong_control`. `tcp_rate_check_app_limited` runs on every application SEND, before the data is
queued, as in `tcp_sendmsg_locked`.

Deviations, by name:

- **Loss marking.** Linux marks losses with RACK-TLP (`tcp_recovery.c`), which the reference does
  not have. The sampler marks a segment lost when the connection retransmits it, by RFC 6675
  IsLost with SACK on (ns-3's rule), and everything outstanding on a timeout
  (`tcp_timeout_mark_lost`). A lost retransmission is therefore found by the timeout only, as in
  the reference and in ns-3.
- **Zero timestamps.** "Already counted" and "no timing information" are flags; Linux uses a zero
  `delivered_mstamp`, and simulation time 0 is a real time here.
- D-SACK, reneging, `TCPCB_DELIVERED_CE` and TLP are not ported.

ns-3's `tcp-rate-ops-test.cc` (ns-3.46) is the known answer: `TcpRateLinuxBasicTest` (both
cases), `TcpRateLinuxWithBufferTest` (1000- and 500-byte segments) and the four
`TcpRateLinuxWithSocketsTest` cases are in `tests/test_rate.cpp`, the last scripted against the
sampler's API rather than run through a socket. Where ns-3's accounting differs from Linux, the
test asserts Linux: after a timeout without SACK, Linux marks all seven outstanding segments lost
(`lost_out` 7, `lost` 8), where ns-3 counts bytes on its own scoreboard. ns-3 also differs in
not refreshing `m_deliveryRate` for an app-limited sample that is not a new maximum (it keeps the
previous one); Linux, and this, compute every valid sample.

### Pacing and the send path

`src/conn.cpp`, block "delivery-rate sampling and pacing": Linux's internal pacing (the
qdisc-less mode, `tcp_output.c` blob `68804fd01dafc48101ca8c3f15991dbe02a0dd6f`). Every data
segment is stamped `max(wstamp, now)`; after it, `tcp_update_skb_after_send` moves the release
time on by `len * 10^9 / pacing_rate` ns, less up to half of that as credit for lateness, from the
tenth data segment on ("Original sch_fq does not pace first 10 MSS"). `tcp_pacing_check` holds a
transmission while the release time is in the future and arms the pacing timer for it
(`kTimerPacing`, a self-interrupt like the retransmission timer), whose expiry runs the send path
(`tcp_pace_kick`). The release time is tested first, before the window, as in `tcp_write_xmit`.
Integer nanoseconds truncated from picoseconds; the timer fires at the release time exactly.

What waits for the release time: the new-data loop, the go-back-N resend after a timeout, and the
SACK hole-filling loop (`tcp_xmit_retransmit_queue` checks it too). What does not: the
retransmissions the reference's flavour forces on an event - the fast retransmission, New Reno's
partial-ACK retransmission, the timeout's first segment - which go at once and move the release
time on. Linux would hold those for the release time as well; here they are part of the
reference's event handling (`tcp_fast_retrans`, `tcp_timeout_retrans`) and are left where it put
them. ns-3 differs from both: it paces only `SendPendingData`, arms a timer of `size / rate` after
every segment rather than a release time, paces the initial window unless `PaceInitialWindow`,
and gives no credit for lateness.

**The window test for an algorithm that owns the window.** Without SACK, the reference's flight
is SND.NXT - SND.UNA, which still counts the segments duplicate ACKs reported delivered; the
reference makes room for them by inflating the window, which BBR does not do (it sets the window
itself). Gated that way, a BBR sender without SACK sent nothing new for the whole of a New Reno
recovery (1.5 s on the dumbbell, one hole a round trip), and its bandwidth filter expired on the
silence: the estimate fell to 0.17 Mbit/s at 2.06 s. So BBR without SACK is gated as Linux
gates it, `tcp_packets_in_flight < cwnd` in packets (`tcp_cwnd_test`) with the receive window
tested on its own (`tcp_snd_wnd_test`), where the duplicate ACKs are fake-SACKed out of the
flight. With SACK, the reference's own accounting stays (finding BBR-5).

**Event order and determinism.** The pacing timer is one more self-interrupt of the connection's
process, scheduled at an integer picosecond time, and it can fire at the same instant as an ACK
arrival. Same-instant events are ordered by the kernel, by source module and then by schedule
order (finding K72), never by partition or thread, and BBR's one random draw (the ProbeBW phase
on entering it, `get_random_u32_below(8)`) comes from the connection process's own stream, keyed
by seed, node and module. The `[.oracle]` case "BBR with pacing: bit-identical at 1, 2 and 4
partitions and 1, 2, 4 and 8 threads" runs two paced BBR flows for 15 s and compares the window,
state, pacing-rate, mode, gain and RTT-sample series, every sent sequence number, the receivers'
byte counts and the drop count at every combination.

### BBRv1

`src/cc_bbr.cpp`: Linux `net/ipv4/tcp_bbr.c` (v6.12, git blob
`760941e55153e6614e1043f674a720ad46fa9169`, GPL-2.0 OR BSD-3-Clause), all of it, in its integer
arithmetic: `BW_SCALE` 24, `BBR_SCALE` 8, high gain 2885/1000 + 1 = 739/256, drain gain 88/256,
cwnd gain 2, the eight-phase ProbeBW cycle {5/4, 3/4, 1 x 6} entered at a random phase other than
the 3/4 one, the 10-round max filter and 10 s min-RTT filter, ProbeRTT for 200 ms at 4 packets,
STARTUP's exit on three rounds below 5/4 growth, the long-term ("policer") bandwidth sampler,
ACK-aggregation (`extra_acked`) and the TSO-based quantization budget. The file header lists every
change: the window is bytes on our side and BBR runs on `cwnd / MSS` as Linux runs on packets;
jiffies are milliseconds; there is no TSO, but `bbr_tso_segs_goal` keeps its arithmetic because it
sets the quantization budget (`3 * tso_segs_goal`; the goal is at least 2 segments, 1 below 1.2
Mbit/s of pacing);
`undo_cwnd`, `get_info`, `min_tso_segs` and `sndbuf_expand` are dropped.

The hook grows by three operations for it, Linux's `.cong_control` shape:
`has_cong_control()` (the connection then never calls `cong_avoid`, never inflates or deflates
the window for duplicate or partial ACKs, never applies PRR, never restarts from idle as Reno does
- Linux's `tcp_slow_start_after_idle_check` skips algorithms with `cong_control` - and restores
BBR's window after the flavour's fast-retransmission arithmetic), `cong_control(Sock&, const
RateSample&)` (`bbr_main`, called once per ACK after the rate sample) and `needs_pacing()`.
Retransmissions the flavour already sent on this ACK are taken out of the in-flight count BBR sees,
because Linux retransmits after `tcp_cong_control` (`tcp_xmit_recovery`).

ns-3's `tcp-bbr-test.cc` (ns-3.46) is in `tests/test_bbr.cpp` with Linux's constants: pacing on
from `init`; each mode's pacing and cwnd gains (STARTUP 739/739, DRAIN 88/739, PROBE_BW 256 or 320
or 192 with 512, PROBE_RTT 256/256); the ProbeBW phase over 400 draws is in {0, 2, ..., 7} and
never 1. ns-3's gain values are its floating-point 2.89 and its `HighGain` attribute; Linux's 739
is 2.88672. ns-3 also differs in having no long-term bandwidth sampler and in drawing the phase from its random
stream 4; its `m_pacingMargin` of 1 % is Linux's `bbr_pacing_margin_percent`.

### BBR: oracle comparison, ns-3.46 `TcpBbr` on the dumbbell

The oracle is `~/netlab-oracles/ns3/tcp-bbr-dumbbell/bbr_dumbbell.cc`, derived from the CUBIC one
(same topology and options) with BBR's traces added: `PacingRate`, `RTT`, and `TcpBbr`'s
`PacingGain` and `CwndGain` through `CongestionOps/$ns3::TcpBbr/`. Built with
`g++ (Ubuntu 15.2.0-16ubuntu1) 15.2.0`, `-std=c++20 -O2`, against the packaged `libns3-dev 3.46-2`;
`make_ref.sh` beside it wrote `sim/validation/reference/tcp-bbr-dumbbell/ns3.ref` on 2026-12-22
(UTC; 2026-12-23 local; its header records the source's sha256). Bulk send from 1 s (the second
flow from 10 s) to 60 s, measured over [20, 60) s; mode times and counts over the whole run. ns-3's
modes are read from its gains (DRAIN: pacing gain below 1/2; PROBE_BW: cwnd gain 2; PROBE_RTT:
cwnd gain 1). "Cruise" is the time-weighted pacing rate while PROBE_BW is at pacing gain 1.
Ours: `netlab_tcp_cc_oracle` (`tests/test_bbr_oracle.cpp`), GCC 15.2 Debug ASan/UBSan,
2026-12-23, the tree of `7550ad08`.

The bottleneck's payload rate is 10 Mbit/s x 1460 / 1502 = 9.7204 Mbit/s.

| one flow, SACK | ns-3.46 | ours |
|---|---|---|
| goodput (bit/s) | 9 489 708 | 9 489 708 |
| fast recoveries / timeouts / retransmissions | 2 / 0 / 54 | 2 / 0 / 44 |
| DRAIN entered (s) | 1.502052 | 1.521281 |
| PROBE_BW entered (s) | 1.586164 | 1.590974 |
| PROBE_RTT episodes | 5 | 5 |
| gain cycle, start of one 5/4 phase to the next (s) | 0.356539 | 0.368170 (+3.3 %) |
| pacing rate, first second (bit/s) | 14 777 798 | 13 959 817 (-5.5 %) |
| pacing rate cruising (bit/s) | 9 914 661 (102.0 % of the payload rate) | 9 637 815 (99.15 %) |
| mean / min / max RTT sample (ms) | 85.28 / 45.50 / 96.46 | 51.81 / 44.40 / 87.65 |
| mean cwnd (bytes) | 112 534 | 117 278 |

| one flow, no SACK | ns-3.46 | ours |
|---|---|---|
| goodput (bit/s) | 9 489 708 | 9 489 416 |
| fast recoveries / timeouts / retransmissions | 2 / 2 / 1786 | 2 / 0 / 25 |
| DRAIN / PROBE_BW entered (s) | 1.545306 / 1.682289 | 1.552519 / 1.666671 |
| PROBE_RTT episodes | 5 | 5 |
| mean RTT sample (ms) | 85.28 | 50.80 |

| two flows, SACK, the second from 10 s | ns-3.46 | ours |
|---|---|---|
| goodput, flow 0 / flow 1 (bit/s) | 4 994 368 / 4 564 544 | 6 573 504 / 2 174 816 |
| sum | 9 558 912 | 8 748 320 (-8.5 %) |
| Jain's index | 0.9980 | 0.7982 |
| timeouts, flow 0 / flow 1 | 6 / 6 | 11 / 19 |
| retransmissions, flow 0 / flow 1 | 338 / 486 | 1963 / 1122 |
| gain cycle, flow 0 / flow 1 (s) | 0.367 / 0.367 | 0.397 / 0.682 |

**This table moved AWAY from ns-3 on 2026-12-23 (`895079f3`, `netlab_tcp_cc_oracle`, GCC 15.2 Debug
ASan/UBSan), with no change to TCP.** Until then it read 5 522 304 / 3 348 364, sum 8 870 668
(-7.2 %), Jain 0.9433, timeouts 14 / 17, retransmissions 1612 / 1227, gain cycle 0.437 / 0.544.
What changed is the kernel's order of one instant (finding K72). The share between two BBR flows
here is not a stable quantity of the model -- with the second flow's start varied
(`netlab_tcp_tests "[bbr-sweep]"`, `tests/test_bbr_oracle.cpp`, a case `netlab_tcp_cc_oracle` runs;
GCC 15.2.0 Release, same commit):

| second flow from (s) | 9.90 | 9.95 | 10.00 | 10.05 | 10.10 | 10.20 |
|---|---|---|---|---|---|---|
| Jain's index, ours | 0.9245 | 0.9370 | 0.7982 | 0.9287 | 0.9935 | 0.8606 |
| sum (Mbit/s), ours | 9.209 | 9.144 | 8.748 | 9.315 | 9.364 | 9.161 |
| timeouts, both flows | 33 | 26 | 30 | 36 | 19 | 27 |

ns-3 was run at 10.00 s only, so there is one ns-3 figure and no ns-3 spread to set beside this.
UNREPRODUCIBLE (2026-12-23, `895079f3`): under the old order the row read the same at five of the
six starts and 0.9433 / 8.871 / 31 at 10.00 s -- measured with an environment switch for the order
that was added for the measurement and is not committed. So the old 0.943 was one draw from this
spread, and 10.20 s was already below the 0.9 the test then required. A bound at a single start
was never the right test, so there are two over the sweep: the **mean** of the six is at least
0.90 (0.907 measured, against ns-3's 0.998 at its one start) and no start is under 0.75. If the
mean falls under 0.90 the bound is not tuned; it is reported. Finding BBR-4 stands and is larger at 10.00 s than
it was; the trace below was taken under the old order and has not been repeated.

Findings, each with its evidence; none is tuned away.

- **BBR-1. One BBR flow agrees with ns-3.** The same goodput to the bit per second, the same two
  recoveries (both from STARTUP's overshoot) and no timeout, DRAIN within 19 ms and PROBE_BW
  within 5 ms, five PROBE_RTTs in both, the same gain cycle within 3.3 %. Asserted in
  `test_bbr_oracle.cpp`.
- **BBR-2. ns-3 paces above the bottleneck while cruising; ours paces below it.** Both pace at 99 %
  of their bandwidth estimate. ns-3's estimate, its cruising rate / 0.99, is 10.015 Mbit/s: 3.0 %
  above the most the link can deliver. Ours over the same window averages 9.735 Mbit/s (0.15 %
  above); its maximum filter is 1.9 % above at the end of the run (`test_bbr.cpp` prints it). A
  sender that paces above the link builds a queue until the window stops it, and BBR's window is
  2 x BDP: ns-3's mean RTT sample is 85 ms, 40 ms over the minimum, which is a BDP of standing
  queue; ours is 52 ms. Where the reasoning stops: why ns-3's samples exceed the link rate was not
  traced. Its `GenerateSample` takes the same max(send, ACK) interval as Linux; the candidates are
  in what feeds it (its pacing timer of size / rate after each segment, which sends the 5/4
  phase faster than the link from the first segment, and its delivered counts).
- **BBR-3. Without SACK, ns-3.46 times out and retransmits 1786 segments; ours does not.** The
  goodput is the same (ProbeRTT and STARTUP cost both the same), ns-3's loss episode at the end of
  STARTUP ends in two timeouts. Ours recovers that episode by New Reno in 1.2 s with no timeout,
  gated by Linux's in-flight count ("The window test", above). This is the same ns-3 weakness as
  finding C4 without the collapse - BBR does not halve - and is not compared further.
- **BBR-4. Two BBR flows over a 50-packet buffer lose far more here than in ns-3.** Each BBRv1
  flow keeps up to twice its own estimate of the BDP in flight, and the two estimates sum above the
  link in both simulators (their mean pacing rates add to 10.3 Mbit/s in ns-3 and 11.2 here,
  against 9.72), so both run with the 36 + 50 packets the path holds overflowing at every probe.
  Ours retransmits 3.4 times as many segments as ns-3, times out 2.6 times as often and delivers
  7.2 % less in sum, and its share is less even. Each of our timeouts falls 1 s (the minimum RTO)
  after the recovery it ends began, which is a lost retransmission found only by the timer - in
  both simulators, neither has RACK. Measured on this run from 10 s: 26 % (flow 0) and 30 %
  (flow 1) of our retransmissions fall in the 0.3 s after a timeout. That part has a named cause:
  after a timeout the reference forgets the SACK scoreboard (RFC 2018's SHOULD) and resends
  everything from SND.UNA by go-back-N, where ns-3 keeps it (`SetSentListLost(false)`, RFC 6675
  section 5.1's erratum 1610) and Linux keeps it unless the receiver reneged. The rest is more
  loss in fast recovery, from the higher sum of bandwidth estimates (6.8 + 4.4 Mbit/s of pacing)
  and longer gain cycles. Pinned as measured (sum within 12 % of ns-3's, Jain at least 0.90 as a mean over six starts and 0.75 at each, more
  timeouts than ns-3), not as agreement. The figures in this paragraph and in the trace below are
  from before 2026-12-23, when the kernel's order of one instant changed and this run with it (the
  table above has both).

  **Traced (2026-12-23, on `sim/quic` at `4d5d5200`, GCC 15.2 Debug ASan/UBSan, in scratch builds
  whose patch is kept outside the tree as
  `~/netlab-oracles/ns3/tcp-bbr-dumbbell/bbr4-scratch.patch`).** Every rate sample BBR consumed
  was dumped from both simulators: ours from `rate_ack_end`, ns-3's through the
  `TcpRateSampleUpdated` trace of `TcpSocketBase::m_rateOps` with `TcpBbr`'s filter and round count
  read beside it (`~/netlab-oracles/ns3/tcp-bbr-dumbbell/bbr_samples.cc`, which reaches the two
  private members by compiling ns-3's headers with `private` made public; the run reproduces
  `ns3.ref` exactly). Per flow and interval, mean bandwidth estimate in Mbit/s, ours / ns-3:

  | | 2 - 10 s | 10 - 11 s | 11 - 12 s | 12 - 15 s | 15 - 20 s | 20 - 40 s | 40 - 60 s |
  |---|---|---|---|---|---|---|---|
  | flow 0 | 9.75 / 10.01 | 9.72 / 9.98 | 9.71 / 9.72 | 8.46 / 8.20 | 7.19 / 6.80 | 8.17 / 5.62 | 6.12 / 5.30 |
  | flow 1 | - | 2.71 / 5.43 | (no sample) / 9.38 | 2.86 / 7.73 | 3.59 / 3.89 | 3.95 / 4.95 | 5.59 / 5.08 |

  The **first sample that differs in kind** is at the second flow's arrival. Before 10 s the one
  flow differs only by BBR-2 (ns-3's estimate 3 % above the link, hence its standing queue). The
  second flow therefore starts into a full buffer in ns-3 and a nearly empty one here, and the
  drops of 10.0 - 10.6 s fall differently: in ns-3 the incumbent loses 72 segments and the
  newcomer 23, here the incumbent 7 and the newcomer 18. The flow that takes the drops times out:
  in ns-3 the incumbent (32 samples, 1.8 Mbit/s in 11 - 12 s), here the newcomer, which has **no
  sample at all from 11 to 12 s** and an estimate of under 3 Mbit/s until 15 s, while the
  incumbent, alone on the link for that second, keeps 9.72 Mbit/s in its ten-round max filter.
  From there each of our flows' filter keeps catching the other's silences: ours reports samples
  at the full payload rate (9.721 Mbit/s) in 12 - 15 s and in 20 - 40 s, ns-3's never above 9.26
  after 12 s, and the estimates sum to 12.1 Mbit/s against ns-3's 10.6 over 20 - 40 s. It is a
  feedback loop - an over-estimate fills the buffer, the buffer loses retransmissions, a lost
  retransmission is a 1 s silence, a silence is an over-estimate - entered on the arrival.

  Two candidate causes were tested by switching them off in a scratch build, and neither is it:

  | two flows, SACK | sum (Mbit/s) | Jain | timeouts | retransmissions |
  |---|---|---|---|---|
  | ns-3.46 | 9.559 | 0.998 | 6 + 6 | 338 + 486 |
  | ours, as committed | 8.871 | 0.943 | 14 + 17 | 1612 + 1227 |
  | ours, SACK scoreboard kept across a timeout and skipped by go-back-N | 8.264 | 0.951 | 19 + 15 | 1120 + 1161 |
  | ours, Linux's long-term ("policer") bandwidth sampler off | 9.094 | 0.859 | 8 + 12 | 1608 + 1044 |

  - **The reference forgetting SACK after a timeout is not the cause.** Keeping the scoreboard
    and skipping what it covers cuts the retransmissions by a fifth and changes nothing else in
    the direction of ns-3: the sum is lower, the timeouts as many.
  - **Linux's long-term sampler is a part.** ns-3's `TcpBbr` has none. In this run it engages
    (`lt_use_bw`) after 20 s - 511 samples of the newcomer in 20 - 40 s, 576 and 647 of the two
    flows in 40 - 60 s - and while it is in use BBR paces at gain 1 with no 5/4 probe, which is
    our longer gain cycle (0.44 / 0.54 s against 0.38 / 0.47 s without it). Off, the sum moves to
    within 4.9 % of ns-3 and the timeouts from 31 to 20; the share gets less even, because the
    flow that lost the arrival keeps losing.
  - Where the reasoning stops: that our newcomer's 10.3 s recovery ends in a timeout because a
    retransmission was lost is inferred from the 1 s spacing (the minimum RTO), not traced
    segment by segment; and the arrival-into-an-empty-buffer account of who takes the drops is
    the measured loss split, not a counterfactual run. The reference's behaviour is unchanged.
- **BBR-5. With SACK, the window test stays the reference's.** Gating BBR with SACK by Linux's
  in-flight count as well (outside a SACK recovery, where the reference has no pipe) was measured
  on the one-flow run: the first recovery, at the end of STARTUP, ended in a timeout at 2.61 s,
  with 120 retransmissions against 44 and ns-3's 54. Gating the new data of a SACK recovery by it
  too let new data overtake the retransmissions the pipe still held back. Not traced further;
  the reference's RFC 6675 pipe, which is Linux's in-flight count inside a recovery, gates both.

### Two things found on the way

- **A passive-side sender's algorithm was never initialised** (issue #294's code). The passive
  side is told of the establishment in SYN_RCVD, so `estab_enter` skipped the branch that called
  `cc_->init`: a CUBIC sender that had accepted its connection ran without HyStart's round state,
  and a DCTCP one decided its ECN fall-back on a default. Fixed for every algorithm; the reference
  algorithm's `init` is empty, so the reference path is unchanged (the neutrality dumps, below).
- **The issue #294 dumbbell runs and the new ones share `tests/dumbbell.cpp`**, which gained
  `bbr_summarise`, `step_mean` and `sender_series`.

### Not done, by name

- **BBRv3** (google/bbr branch v3). Not started: BBRv1 did not land cleanly enough - finding BBR-4
  is open - to build v3 on it.
- **RACK-TLP.** Not ported; it is what Linux would use to find a lost retransmission before the
  timeout (BBR-4).
- **Pacing of the reference's forced retransmissions** (above).
- **ns-3's `tcp-bbr-test.cc` beyond its two unit tests**: it has no others.

### Tests

| file | what it pins |
|---|---|
| `test_rate.cpp` | ns-3's `tcp-rate-ops-test.cc`: `TcpRateLinuxBasicTest` (both cases), `TcpRateLinuxWithBufferTest` (1000- and 500-byte segments), the four `TcpRateLinuxWithSocketsTest` cases scripted against the sampler with Linux's accounting; a stream paced at one packet a millisecond measured at that rate with the right minimum and smoothed RTT; an app-limited bubble marked until it is delivered; Linux's windowed max filter |
| `test_bbr.cpp` | ns-3's `tcp-bbr-test.cc` with Linux's constants (pacing on; each mode's gains; the ProbeBW phase never 1); the initial pacing rate, 993 300 B/s for SRTT 42 ms and IW 10, in Linux's integer arithmetic; one flow on the dumbbell for 30 s: the link full, DRAIN between 1 and 2 s, PROBE_BW before 2.5 s, the minimum RTT, the estimate at the payload rate or up to 3 % above it, the gain cycle within 15 % of 8 min-RTTs, two PROBE_RTTs, cruising below the link; CUBIC with `Pacing = Enabled` on the dumbbell: no two new segments back to back and no gap under half of len / rate after the tenth, where unpaced CUBIC sends 2884 back-to-back pairs, the link full in both |
| `test_bbr_oracle.cpp` | the three tables above against `tcp-bbr-dumbbell/ns3.ref`, and two paced BBR flows bit-identical at 1/2/4 partitions x 1/2/4/8 threads (`[.oracle]`, ctest `netlab_tcp_cc_oracle`) |

Counted 2026-12-23 on the commit that adds this section (`--list-tests`): `netlab_tcp_tests`
runs 128 cases by default; 9 more are `[.oracle]` (ctest `netlab_tcp_cc_oracle`) and 1 is
`[.][neutrality]`.

## Congestion-control lifecycle (review of #304, 2026-12-23)

An independent review of `conn.cpp` at `19120d41` found, besides the passive-side defect above,
four ways an algorithm behind the hook ran before, or without, its `init`. Each was confirmed with
a test that fails on `origin/main` at `97278149` (with only the test seam added, below) and passes
here: `tests/test_cc_lifecycle.cpp`, five cases. The test seam is
`cc::set_ops_wrapper_for_test`: each connection hands the algorithm it creates through it, and the
tests wrap it in a recorder that forwards every call and logs which hook ran with which window.

| # | what the review said | on main | now |
|---|---|---|---|
| 1 | transitions that bypass ESTAB never `init`: SYN_RCVD -> FINWAIT1 (tr_8), SYN_RCVD -> CLOSE_WAIT (tr_10, tr_11), SYN_SENT -> CLOSE_WAIT (tr_16) | real for tr_8 and tr_11: the server's CUBIC or DCTCP sent 5000 bytes with no `init` at all (`ssthresh ev_loss set_state ev_tx_start pkts_acked cong_avoid ...`), and `ecn_ok` stayed false. tr_16 and tr_10 are not reachable from this TCP as the peer: it never puts a FIN on a SYN-ACK (`arc_rsnd_syn_fin` sends the FIN as its own segment behind the resent SYN-ACK) and never sends a FIN without ACK | `init` once, before any other hook, on tr_8 and tr_11; `close_wait_enter` and `finwait1_enter` start the algorithm for the unreachable two as well |
| 2 | the ECE of the SYN-ACK runs `ssthresh`, `cwnd_on_ece` and `set_state(cwr)` before `init` | real: an active CUBIC or DCTCP open against an ECN peer entered ESTAB with the window halved (1000 for 2000), state CWR, and CWR on its first data segment | RFC 3168 section 6.1.1 makes that ECE the ECN-setup marker, and Linux ignores ECE on any SYN (`tcp_ecn_rcv_ecn_echo`: `th->ece && !th->syn`); an algorithm behind the hook now does too. **The reference algorithm keeps reacting to it** - that is the reference's own behaviour, finding T1, and its test is unchanged |
| 3 | a SYN or SYN-ACK timeout, or the simultaneous-open SYN-ACK (tr_13), leaves `ca_state = loss` into ESTAB, so a later timeout skips the loss reaction; a simultaneous open enters with cwnd = 1 MSS | real: after a lost SYN (client) or SYN-ACK (server) the algorithm was initialised in Loss (and the server with cwnd = 1 MSS), and the first data timeout raised no `ssthresh` / `CA_EVENT_LOSS` | `cc_start` is Linux's `tcp_init_transfer`: state Open, ssthresh its initial value, the window the initial window - one segment only after more than one SYN or SYN-ACK retransmission (`tp->total_retrans > 1`). Before `init` the handshake's timeouts ask the algorithm nothing |
| 4 | `dctcp_receive_ce` on a data-carrying SYN/SYN-ACK before `init` | real, by another path: this TCP never sends data on a SYN or SYN-ACK, but it does on the ACK that completes the handshake when the application queued data before it, and that segment is received in SYN_RCVD. CE-marked, its mark was lost altogether: `init` reset DCTCP's CE state after it was recorded, and the ACK covering it went out delayed, two segments late and without ECE | the ACK of our SYN starts the algorithm before the data it carries is received (Linux `tcp_rcv_state_process`, TCP_SYN_RECV): the marked segment is acknowledged alone with ECE, the next at once without it (RFC 8257 section 3.2) |

Where the algorithm starts (`TcpConn::cc_start`, idempotent): for an algorithm behind the hook,
at the acknowledgement of our SYN - in `ack_check` before that acknowledgement's ECN and window
processing (active side and the synchronised states), and in SYN_RCVD before the data the segment
carries; for every algorithm, failing that, in `estab_enter`, `finwait1_enter` or
`close_wait_enter`. The reference algorithm's `init` is empty and it keeps the enter executives'
timing, so its path is unchanged: the 86 neutrality dumps (above) taken from the tree with only
the test seam and from the fixed tree are byte-identical (`diff -r`, 2026-12-23, GCC 15.2 Debug
ASan/UBSan). `netlab_tcp_tests` runs 133 cases by default on this commit.

## Determinism

`collect_data` finds the packets a segment carries by binary search over the append-ordered send
store, and the reassembly buffer is a deque that is appended to in order (it is merged, not
re-sorted, and only if an append ever breaks the order), so neither the send nor the receive path
is quadratic in the queue depth. Both were. Measured on a clean non-sanitised Release build,
identical delivered bytes in every row:

| scenario | before | after |
|---|---|---|
| 32000 x 1000-byte packets handed over in 1 batch | 599 ms | 214 ms |
| the same in 256 batches (shallow send store) | 441 ms | 220 ms |
| 16000 x 500-byte segments, receiver never drained | 1767 ms | 88 ms |
| the same with the receiver draining | 344 ms | 107 ms |

UNREPRODUCIBLE (2026-12-10, `a5bfba40`): no measuring program was committed, and the "before" code
is gone.

The module draws no random numbers but one: BBR's ProbeBW phase (issue #298), from the
connection process's own stream (`Process::rng()`, keyed by seed, node and module), so it does
not depend on the partitioning. All timers, the pacing timer included, are integer picosecond times: the slow-timer
quantisation and the delayed-ACK grid are computed with integer division on `SimTime`, never with
doubles, and the only doubles are the attribute values and the RTT estimator state (per
connection, so their evaluation order is fixed). Nothing iterates an unordered container, and no
decision depends on a pointer value, on wall-clock time or on the partitioning. `tests/
test_determinism.cpp` runs two connections over four nodes with a deterministic loss pattern for
1/2/4 partitions × 1/2/4/8 threads and compares every statistic sample, application event and
segment byte-for-byte.

## Validated against the reference simulator (2026-12-10)

`tcp-transfer` (`sim/validation/cases/tcp-transfer.md`) is the first comparison of this module
against real OPNET Modeler 14.5: one bulk transfer of 584008 bytes over a 1 Mbit/s serial link
with a 25 ms one-way propagation delay, lossless, ten paired seeds on each side. Eight statistics
are compared and all eight pass; six of them are **bit-identical**, and the two that are not
differ by amounts that are accounted for:

| statistic | reduction | reference | ours | band |
|---|---|---|---|---|
| `TCP.Traffic Received (bytes)` at the client | sum | 584008 | 584008 | 0.5 |
| `TCP.Traffic Received (bytes/sec)` at the client | sum/time | 40276.413793103449 | the same | 1e-6 |
| `TCP.Load (bytes)` at the server | sum | 584008 | 584008 | 0.5 |
| `TCP Connection.Sent Segment Sequence Number` at the server | count | 405 | 405 | 0.5 |*
| `TCP Connection.Sent Segment Sequence Number` at the server | max | 840360 | 840360 | 0.5 |
| `TCP Connection.Congestion Window Size (bytes)` at the server | max | 70622 | 70622 | 0.5 |
| `TCP.Delay (sec)` (global) | max | 4.9649520000000376 s | 4.9649520000000003 s | 1e-10 s |
| the transfer's response time | mean | 5.6807449998710746 s | 5.6807439999999998 s | 1e-5 s |

\* **405 is right, and the 407 was the export header. Settled 2026-12-22 (#244).** This footnote
said "the 405 does not reproduce" from 2026-12-21, because asking the VM directly returned **407**.
Both numbers are real and they count different things.

`op_cvov`'s `Number of values` header **is not the number of samples**. The exported vector for this
exact statistic and this exact connection -- `NLTCPRser-s1.4.txt`, pattern
`...server.TCP Connection.Sent Segment Sequence Number <Conn 1 [Ftp]: (Port 20) <-> Logical_Network_client (Port 1024)>`
-- declares `Number of values 407` in its header and then holds **405 numeric samples**, framed by a
leading `0 Undefined` placeholder and a trailing `15 Vector end` terminator. 405 + 1 + 1 = 407. The
rule is systematic across all seven series exported for this case: header = numeric samples + 1 for
the `Vector end` marker + 1 for the `Undefined` row where there is one. `NLTCPRser-s1.6.txt` is the
control that proves the decomposition -- it has **no** `Undefined` row and its header is numeric + 1,
not + 2.

**All four published quantities come from the 405 real samples, and all four were re-derived from
that file on this machine (2026-12-22):** count 405, `max` 840360, mean 548352.0370370371 -- which is
exactly 222082575/405, and no sum of 407 integers divided by 407 gives it -- and variance
29123470044.761536, which reproduces **bit-for-bit** as `sum_sq/n - mean*mean` over those 405, the
reference's own round-off-prone form. And `netlab-validate run tcp-transfer` on this machine gives
**405 on both sides on all ten seeds, sd = 0, verdict PASS** (GCC 15.2.0, Debug + ASan/UBSan).

So nothing diverged and nothing was corrected-on-one-side-only: the earlier reading was the header
field, and the quantity this table compares is the sample count. **The sentence that gave the game
away was "only the COUNT differs, by exactly two" while the mean stayed bit-identical** -- a 407-
sample series of integers cannot have a mean of 222082575/405, so the two figures could never have
come from the same set of values. `validation.md` section 31 is corrected to match.

**And this project had already diagnosed this exact artefact, in this same document, 230 lines
above.** Issue 14's parenthesis records that an earlier version of its own table published the
reference cwnd mean as `60702.242857142854`, and identifies it as "the sum of the 208 samples
divided by 210 -- the sample count plus the converter's `0 Undefined` and `Vector end` rows".
That is 12747471/210, exactly, against the correct 12747471/208 = 61285.918269230766. The cwnd
series was 208 samples read as 210; the sequence-number series was 405 samples read as 407. **Same
converter, same two framing rows, same +2** -- caught and written down for one statistic, and then
walked into again for another and filed as an unexplained discrepancy in two documents for a year.

**The harness already knew too, in code.** `sim/modules/validate/src/opnet_export.cpp:130-139`
carries a comment measured on 2026-12-10 that states the rule exactly -- both words "count towards
the declared `Number of values`" and "treating either word as a sample ... would corrupt every
reduction, so they are recognised by name" -- and `:524` *enforces* it: the parse fails unless the
declared count equals `samples + undefined buckets + terminator`, with a message that spells the
decomposition out. There is a test fixture for it, `tests/data/export_no_sample_header.txt`.

So the fix anyone would propose here is already built, and that is the finding. The knowledge
existed in three places -- the importer's code, the importer's comment, and issue 14's parenthesis
in this document -- and the 2026-12-21 reading reached none of them, **because it bypassed the
importer**: it was a figure read by eye off a converter's header on the VM rather than a figure
taken through the parser that already refuses exactly this confusion. Nothing was wrong with the
tooling. What was wrong is that a number obtained by hand was published beside numbers obtained by
machine, with no mark distinguishing them, and then treated as evidence against the machine's.

The rule this leaves behind is narrower and more useful than a new check: **a reference figure read
by hand is not comparable with one taken through `opnet_export`, and should not be tabled next to
one.** Run it through the parser, or label it as a header reading. `netlab-validate inspect-export`
exists for exactly this and would have printed the decomposition.

**Our own side has the same trap, and it is worth knowing before someone falls into it.**
`netlab-validate run-stats tcp-transfer --seed 1` reports this series as **406 rows**, not 405,
because `run-stats` prints raw recorded rows while `reduce()` skips the non-finite ones
(`modules/validate/src/reduction.cpp:64`). The proof that the extra row is framing and not data is
in the same output: `run-stats` prints the mean as 548352.03703703708, which is 222082575/**405**.
So the shapes match across the fence -- our recorded series is 1 placeholder + 405 samples, the
reference's export is 1 `Undefined` + 405 samples + 1 `Vector end`, and both reduce to 405. A
reader comparing `run-stats`' 406 against this table's 405 would reproduce the whole confusion on
our side of the comparison.

Measured at the same time, and it settles the other count in this section: the client's series is
213 rows, so 212 samples, and the global `TCP.Segment Delay (sec)` is **617 rows** starting at
t = 1.025408 s with no placeholder row at all -- which is 405 + 212 exactly, as claimed above.

Eight comparisons are not eight independent agreements, and the difference is worth stating
because the headline number is the one people quote. The client's `TCP.Traffic Received
(bytes/sec)` reduced as sum/time is the SAME sample set as its `(bytes)` sum divided by the
window length - both models write the byte count and then a 0.0 into the rate statistic - so it
cannot disagree unless the byte sum already does. Counted as quantities, the eight are six: the
584008-byte stream (at both ends), the 405-segment count, the highest sequence number of that
same series, the peak congestion window, the TCP-level duration and the response time. The row
for `max` of the sequence-number series exists because of issue 16: until 2026-12-10 the series
was compared by `count` alone and that row's quantity was wrong by one on every seed.

And one more agreement worth naming because it is not in the table: the sender's round-trip-time
estimator. `TCP Connection.Segment Round Trip Time (sec)` at the server is **16 samples with a
mean of 0.32819923635911075 s on both sides**, identical to all seventeen printed digits - so the
Jacobson estimator, its sampling policy for data segments and its slow-timer granularity
rounding all agree exactly. It is not a compared statistic only because the harness compares one
number per run and this is the second thing the series says; the first is issue 15 above.

What that pins, beyond the numbers: the server puts out 405 segments carrying the same 405
sequence numbers - which is a statement about the whole series and is true since issue 16 was
fixed, checked sample by sample on seed 1 and through the `count` and `max` reductions on all
ten. (It was NOT true when this section was first written, and it said so anyway: the 405th
sequence number differed by one. The claim was corrected on 2026-12-10, together with the
reduction that lets it be checked at all.) Beyond the series: the SYN-ACK leaves at 1.0254080 s
on both sides; the standalone acknowledgement of the request leaves at 1.2 s exactly on both
sides, on the absolute 200 ms delayed-ACK clock grid; the congestion window runs
2920/4380/5840/... in 1460-byte steps 24.112 ms apart through slow start, crosses
`ssthresh` = 65535 and ends at 70622 on both sides; and the TCP-level duration of the transfer
agrees to 3.7e-14 s, which is the floating-point noise of their double clock.

The residual 1.0e-6 s in the response time is **not** ours: their generic server spends
`1e-6 s per byte of the file` plus a small overhead drawn from their generator before it hands
the data to TCP - MEASURED over the ten runs as their response time minus ours, mean 1.000e-6 s,
range 8.94e-7 .. 1.17e-6 s, sd 8.31e-8 s - and our harness reproduces the 0.584 s but
deliberately not the draw. The TCP-level duration is free of it because that offset sits in both
ends of its subtraction.

What it does NOT exercise: anything a loss triggers. Fast retransmit, fast recovery, the RTO
timer, SACK and the whole duplicate-acknowledgement path are untouched at this operating point -
nothing is lost, so no duplicate acknowledgement is ever generated and neither side writes a
single `TCP.Retransmission Count` sample. A deterministic-loss case (their
`tcp_traffic_analyzer`, which drops by arrival sequence number, against our own drop hook) is the
obvious next one and needs no new tooling.

## Tests

`netlab_tcp_tests` (Catch2), 76 cases: (Count recorded 2026-12-10 in `a5bfba40`.)

| file | what it pins |
|---|---|
| `test_params.cpp` | attribute defaults, symbol maps, all presets and their override counts, the flavour derivation, raw values outside a symbol map, unknown symbols (T-32, T-40) |
| `test_segments.cpp` | on-wire sizes with and without options, the `netaddr` header round trip, the delayed-ACK grid, Nagle, both silly-window rules, window advertisement, window scaling, timestamps, MSS auto-assignment and buffer adjustment, PUSH/urgent, segmentation (T-01, T-04..T-08, T-18, T-19, T-31, T-32) |
| `test_handshake.cpp` | handshake and teardown timing in picoseconds, ISS, RST paths, TIME_WAIT restart, passive reset, connection threshold, port allocation, connect/data limits, FIN in SYN_RCVD, the simultaneous close and its FIN rewrite (issue 16) (T-02, T-03, T-22..T-28, T-34, T-39) |
| `test_rtt.cpp` | the estimator against hand-computed values, timer-granularity quantisation, Karn, the RTO back-off sequence (T-11, T-12, T-13) |
| `test_cc.cpp` | slow start, congestion avoidance, timeout recovery, Tahoe/Reno/New Reno trajectories, the idle restart, the persist probe, ECN (T-09, T-10, T-14..T-16, T-20, T-21, T-33) |
| `test_sack.cpp` | option negotiation, block lists, hole-only retransmission, scoreboard clearing (T-17) |
| `test_throughput.cpp` | the bandwidth-delay-product limit, the AIMD square-root law, SACK vs Reno ordering |
| `test_stats.cpp` | every write point of a ten-packet transfer, the per-connection dimension and annotation (T-29, T-30) |
| `test_determinism.cpp` | T-37, including a scenario in which both streams use the same initial sequence number, so the harness's drop filter cannot tell them apart by `(port, sequence)` alone |
| `test_regress.cpp` | the invariants the review pass found broken: a retransmission overlapping RCV.NXT is delivered once, the advertised window stays inside the receive buffer, an initial sequence number above 2^31 behaves like a low one (urgent data, Karn, SACK recovery), a SEND on a listening connection emits nothing, a re-bound listener's statistics use the new connection id, `Active Connection Count` never goes negative, no resend requests ECT, a reordered stale acknowledgement leaves the sender probing, a CWR stops the ECE echo, and SACK recovery retransmits one segment per hole |

Not covered here: T-35/T-36 (TPAL and UDP sessions — other modules) and T-38 (the multi-seed
comparison against a real OPNET run, which needs the validation harness).
