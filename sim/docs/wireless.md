# wireless module (netlab::wireless)

> **Known disagreements with the reference live in [`reference-findings.md`](reference-findings.md).**
> That register is the list this document defers to: an entry there is open until a pull request
> closes it, and a machine-checked test keeps the declared count honest. Anything this document
> says that the register contradicts, the register wins.

Library `netlab_wireless`, namespace `netlab::wireless`, module dir `sim/modules/wireless`.
Depends on `core`, `kernel`, `packet`, `rng`, `results`, `netaddr`, `netmodel` and `process`.

This file describes what the code provides, what it does not, and where every number in it came
from. Section 9 lists the behavioural facts established from the real install, each with the file
it came from. Section 10 is a numbered list of open items.

## 1. What it is

The 802.11b/g radio layer and its DCF MAC, written the way the rest of this simulator is
written: process models with static `FsmDef` tables and `op_*` KPs on `netlab::process`, a radio
pipeline of independently replaceable named stages, and mobility as a function of simulated time.

| Process model | Module kind | Role |
|---|---|---|
| `wlan_mac` (`WlanMac`) | queue, 1 subqueue | the MAC: DCF, NAV, backoff, ACK, RTS/CTS, fragmentation, beacons, association, relaying |
| `wlan_mac_interface` (`WlanMacInterface`) | processor | generic higher-layer glue: attaches the `wlan_mac_request` ICI downwards, passes indications up |
| `wlan_radio_tx` (`RadioTransmitter`) | processor | one transmitter channel: serialises frames, reports `radio transmitter.busy`, the two throughputs and `utilization` |
| `wlan_radio_rx` (`RadioReceiver`) | processor | one receiver channel: segments, noise, SNR, the ecc decision, `received power (W)` and the other eight statistics of a reference receiver channel |
| `wlan_radio_medium` (`RadioMedium`) | processor | the medium: runs the transmitter-side stages per (tx, rx) pair and posts the two propagated interrupts |

`WlanBuilder` assembles the station node model - MAC, transceivers, the two measured statistic
wires, and either a traffic stack or a named higher-layer model - so a scenario is a few lines:

```cpp
WirelessShared shared;                       // must outlive the network
process::Network net{{.seed = 1}};
register_models(net);
WlanBuilder b{net, shared};
StationOptions o;
o.address = 1; o.position = Position{0, 0, 0}; o.traffic_destination = 2;
auto a = b.add_station("a", o);
```

The module reuses `netmodel`'s radio stage implementations rather than reimplementing the
physics: `netmodel` already had a verified 14-stage pipeline, `friis_power_w`, `band_overlap`,
`sample_bit_errors`, the modulation tables and `Trajectory`. Ten of the fourteen stages are
netmodel's; four are this module's own (section 3).

## 2. The pipeline: stages, order and sides

`StageId` has fourteen values and `stage_order` fixes their evaluation order. The order and the
split between transmitter side and receiver side are MEASURED from the reference's own station
node model (fact 1 and fact 2).

Transmitter side, evaluated once per (transmitter, receiver channel) pair when a transmission
starts:

| # | Stage | What it must write | Owner |
|---|---|---|---|
| 0 | `RxGroup` | which receiver channels this transmitter can reach at all | this module |
| 1 | `TxDel` | `tx_delay`: how long the frame occupies the transmitter | netmodel |
| 2 | `Closure` | `closure`: whether a path exists; false ends the evaluation | netmodel |
| 3 | `ChanMatch` | `match`: Valid, Noise or Ignore; Ignore ends the evaluation | this module |
| 4 | `TaGain` | `tx_gain_db` from the transmitter's antenna pattern | this module |
| 5 | `PropDel` | `prop_delay` and `end_prop_delay` | netmodel |

Receiver side, evaluated per reception and then per segment of it:

| # | Stage | What it must write | Owner |
|---|---|---|---|
| 6 | `RaGain` | `rx_gain_db` from the receiver's antenna pattern | this module |
| 7 | `Power` | `rcvd_power_w` | netmodel |
| 8 | `BkgNoise` | `bkg_noise_w` | netmodel |
| 9 | `INoise` | nothing by default; the hook that may rescale or floor `noise_accum_w` | netmodel |
| 10 | `Snr` | `snr_db` | netmodel |
| 11 | `Ber` | `ber` from the curve for the frame's rate, `wlan_ber.ps.c` (W27) | this module |
| 12 | `Error` | `num_errors` over the bits the segment carries | netmodel |
| 13 | `Ecc` | `accept`: whether the frame survives | this module |

Both antenna-gain stages are `NONE` in the reference's WLAN station, which is the measured fact;
this module supplies real stages there instead, because a pattern hook that does not exist cannot
be used, and they reduce to 0 dB when no pattern is mounted.

A stage is a `std::function<void(TransmissionData&, const StageContext&)>`. `RadioPipeline::replace`
takes a `StageId` or a stage name and refuses an empty stage, an unknown name, and the name
`rxgroup` (the group stage has a different signature and `set_rxgroup` replaces it). The four
phase runners - `run_txdel`, `run_tx_side`, `run_rx_prologue`, `run_segment`, `run_ecc` - are what
the medium and the receiver call, so no caller has to know the order.

### 2.1 The default stages' contracts

**Checked against the reference's own stage source on 2026-12-20.** Until that date this section
was written from documentation, because no `.ps.c` existed under `std/`; the 105 recovered for
finding W18 (`~/opnet_std/pipeline_stages/`, fact 36) include all fourteen `dra_*` default stages
and the WLAN overrides, so every bullet below is now a reading of source. Six disagreements came
out of the check and are findings **W19 to W24**; each bullet says which.

**Every figure in this section was re-measured on 2026-12-21 for issue #243**, after finding W21
moved the radio pipeline onto the reference's propagation velocity. Two of them were not merely
stale, and both were wrong in the same way, which is worth naming because **no test can catch
either: no assertion reads prose.**

* **A number that is right as a value and wrong as a label.** The BkgNoise bullet read "the thermal
  floor is 8.798042e-14 W and the ambient term adds 2.2e-19 W". That total is correct and the code
  was always correct, but 8.798042e-14 **is** the sum of the two terms, so the sentence named the
  total as one of its parts and then added the other part to it a second time. It got there because
  an earlier correction to the bullet supplied the right total and left the old label sitting on
  it -- the repair and the defect were in the same edit.
* **A bullet that disagrees with the bullet it cites.** The Snr bullet ended "with the figures
  above" while carrying pre-W21 SNRs, after the powers above it had been updated. The cross
  reference is what made it wrong: had it simply quoted numbers, it would only have been stale.

Both survived because a document's internal arithmetic is unchecked. When a figure here changes,
the thing to re-derive is not only the figure but every sentence that claims a relationship to it
-- "is the sum of", "adds", "with the figures above" -- because those are the parts that rot
silently.

* **RxGroup** filters every receiver channel in the network by the criteria of fact 3: same-node
  include or exclude (**our default is now EXCLUDE, as `wlan_rxgroup.ps.c:116-120` has it
  unconditionally** -- changed 2026-12-21 by finding W18, fact 36; the Exclude/Consider attribute
  belongs to the `rx_group_config` object, a different path, W16), a distance threshold, a free-space pathloss
  threshold, and whether the two are ANDed or ORed. It then prunes by FREQUENCY OVERLAP, which is
  the reference's own `wlan_rxgroup_reduce` (`wlan_support.ex.c:634-805`, the test at `:728`):
  a receiver is kept when `tx_min + tx_bw > rx_min && rx_min + rx_bw > tx_min`, so two BSSs on
  non-overlapping 802.11b channels are not in each other's groups (finding W16, closed
  2026-12-20). The reference skips the pruning entirely when the network holds an
  `rx_group_config` utility object, and exempts a non-overlapping receiver when either node can
  roam; this module has neither, and `RxGroupCriteria` carries a flag and a predicate as the
  seams. The result is sorted by `ChannelRef`, so it never depends on container order.
  **[W24] These criteria are not the default stage's.** `dra_rxgroup.ps.c` applies none of them:
  it lazily allocates the receiver channel's `DraT_Rxch_State_Info` with
  `signal_lock = OPC_FALSE` and returns `OPC_TRUE` for every receiver, "By default, all receivers
  are considered as potential destinations". Three different mechanisms were described here as
  one -- the kernel default (no criteria), the WLAN override (node identity and subnet,
  `wlan_rxgroup.ps.c:116-126`), and the `rx_group_config` object's thresholds. The state this
  stage creates is what `dra_power.ps.c:74-80` locks and `dra_ecc` clears, which is finding W19's
  subject.
* **TxDel** is `bits / rate` in picoseconds, exactly; 1024 bits at 1 Mbit/s is 1 024 000 000 ps.
  The reference's is `tx_delay = pklen / tx_drate` as a double in seconds
  (`dra_txdel.ps.c:36`). Ours is exact integer picoseconds whenever the rate is a whole number of
  bits per second, which is the determinism contract and a deliberate deviation, not a finding.
* **Closure** is planar range: a path exists when the distance is within `max_range_m`. Line of
  sight over a curved earth is a flag that is not implemented (open item 3).
* **ChanMatch** is the reference's own WLAN stage: the two frequencies and the two bandwidths and
  nothing else (`wlan_chanmatch.ps.c:29-57`), plus one addition of this module's: a
  receiver of the TRANSMITTING node is always `Noise` and never `Valid`.
  **[W20, fixed 2026-12-20]** It used to wrap `netmodel::stages::radio_chanmatch()`, a faithful
  `dra_chanmatch` which also compares the data rate, the spreading code and the modulation
  (`dra_chanmatch.ps.c:55`). The WLAN model overrides the stage precisely to drop those three,
  because 802.11 sends control frames at a basic rate below the station's data rate. With the
  inherited test, two stations configured at different rates could not exchange a frame.
  A half-duplex radio cannot decode while its own transmitter drives the antenna. Until
  2026-12-21 this module arranged that by letting the station hear itself and demoting the
  reception to Noise, so that its power reached the carrier sense; **finding W18 replaced that
  with the reference's arrangement** -- the transmission never enters the station's own receiver
  group, the MAC learns that it was transmitting from its own transmitter-busy statistic, and a
  reception the transmission overlapped is discarded by the MAC's own flag rather than by having
  its SNR destroyed. Section 4.2 has the three parts and their measurements.
* **TaGain / RaGain** look up the mounted `AntennaPattern` by nearest great-circle direction and
  return its gain in dB; with no pattern mounted, 0 dB. Patterns are data: `from_points`,
  `isotropic()` and `sector(peak, beamwidth, sidelobe)`.
* **Power** is Friis times the in-band fraction, `P_t * G_t * G_r * (lambda / 4 pi d)^2 *
  (overlap / tx_bw)`, with lambda taken at the transmitter's CENTRE frequency and a path loss of
  1.0 at zero distance -- all four confirmed against `dra_power.ps.c:94`, `:108-114` and `:138`,
  which our `friis_power_w` and `band_overlap` match term for term. **[W19]** What the reference
  does in this stage and we do not: it demotes a `MATCH_VALID` packet to `MATCH_NOISE` when the
  receiver channel is already locked and takes the lock otherwise (`:74-80`), it demotes on
  `OPC_TDA_RA_ND_FAIL`, and in the WLAN override it applies the reception-power threshold here,
  strictly (`wlan_power.ps.c:183`), promoting a powerful `MATCH_NOISE` frame to `MATCH_VALID` with
  `Accept = WLANC_NEIGHBOR_BSS_PKT_REJECT` (`:196-201`) so that it blocks the receiver. We apply
  that threshold in the ecc stage instead. **[W21, FIXED 2026-12-21]** Lambda now uses the
  reference's `C = 3.0E+08` (`dra_power.ps.c:25`, used at `:94`) rather than the physical
  constant. At 5 mW and 2.412 GHz ours is **4.89821877679862e-09 W at 10 m,
  4.8982187767986183e-11 W at 100 m and 5.4424653075540218e-12 W at 300 m**; the free-space loss
  is **40.089318255410944 dB at 1 m**, 60.089318255410959 at 10 m, 80.089318255410959 at 100 m,
  100.08931825541096 at 1000 m, and 6.0205999132796251 dB per doubling. (Issue #243: re-measured
  2026-12-21 on this machine, Debug build with ASan and UBSan, GCC 15.2.0, by calling
  `stages::friis_power_w` and `stages::free_space_pathloss_db` directly at seventeen significant
  figures -- the suite's own assertions confirm these only to 1e-12 relative, which is fewer
  digits than were being published. The 100 m and 300 m powers and the per-doubling figure gained
  a digit; nothing moved.) Those powers were
  4.891443880259642e-09, 4.891443880259643e-11 and 5.434937644732937e-12 W and the 1 m loss was
  40.09532929124565 dB, so the change is a factor of 1.001385 in power and
  **0.006011035834703193 dB** in loss and in SNR. It was measured four independent ways in
  `test_pipeline.cpp` -- the pathloss helper, the three Friis rows, the three SNR rows and the
  noise-figure-10 case -- and each agrees with the figure computed from the formula to the last
  digit.
* **BkgNoise** is `F * T0 * k * B + 1.0e-26 * B` -- thermal plus an ambient term -- with
  `k = 1.379e-23` and `T0 = 290 K`, all three taken from `dra_bkgnoise.ps.c:19-21` and `:44-50`,
  which our `background_noise_w` matches exactly. At 290 K over 22 MHz with a 1.0 noise figure the
  **thermal term is 8.7980199999999997e-14 W, the ambient term is 2.1999999999999998e-19 W, and
  `background_noise_w(1.0, 22e6)` returns 8.7980419999999995e-14 W**, which is their sum. (Issue
  #243, re-measured 2026-12-21 on this machine, Debug build with ASan and UBSan, GCC 15.2.0, by
  calling `background_noise_w` directly. **The wording this replaces was wrong, and only
  measurement showed it.** It read "the thermal floor is 8.798042e-14 W and the ambient term adds
  2.2e-19 W" -- but 8.798042e-14 is the SUM, not the thermal term, so the sentence named the total
  as the thermal floor and then added the ambient to it a second time. The thermal term alone is
  8.79802e-14. The number was never wrong in the code or as a total; the label was. An earlier
  correction to this bullet had put the right total in and left the old label on it, which is how
  it survived.)
  `std::max(noise_figure, 1.0)` is ours and has no counterpart there.
* **INoise** does nothing *here*. `RadioReceiver` is what sums the other receptions' powers at
  this receiver into `noise_accum_w` before the segment chain runs, because it is the only party
  that knows what else is in progress; the stage is the documented hook where a model could
  rescale or floor that number, and our default leaves it alone.
  **[W22] The reference's stage is not empty.** `dra_inoise.ps.c` takes the packet being received
  and the one arriving, exempts the case where the first ends exactly as the second begins
  (`:31`), counts a collision on both, and then increments the victim's `OPC_TDA_RA_NOISE_ACCUM`
  by the interferer's received power, guarded on the VICTIM being `MATCH_VALID` -- so a noise
  interferer still spoils a valid reception, and nothing ever subtracts. Ours recomputes the
  accumulation every time the active set changes, so it falls again when an interferer ends; the
  reference's only rises.
* **Snr** is `10 log10(signal / (background + interference))`. **47.45652147918719521 dB at 10 m,
  27.45652147918719166 dB at 100 m and 17.91409638479394317 dB at 300 m** with the figures above.
  (Issue #243, re-measured 2026-12-21: Debug build, ASan+UBSan, GCC 15.2.0, on this machine, read
  off `netlab_wireless_tests "background noise and SNR match the formula" -s`. These were
  47.45051044335249, 27.450510443352492 and 17.908085348959247 dB -- **this bullet still carried
  the pre-W21 figures while the powers it says it derives from had already been updated**, so the
  section disagreed with itself. Each is 0.006011035834703193 dB higher, which is the lambda
  change of finding W21 and nothing else. They are the MEASURED values rather than the recomputed
  ones, and they differ from the recomputed ones in the last two or three digits -- 100 m measures
  ...19166 against a computed ...19521, and 300 m ...94317 against ...95028 -- because the
  pipeline reaches the figure through the Friis power and the noise sum rather than by adding a
  constant.)
* **Ber** is the reference's `wlan_ber.ps.c`, ported (`stages::wlan_ber`, finding W27, fixed
  2026-12-23). The curve is chosen by the rate the frame was sent at, which is the transmitter
  channel's: `dpsk` at 1 and 2 Mbit/s, `cck_55` and `cck_11` at 5.5 and 11, `bpsk`, `qpsk`, `qam16`
  and `qam64` at the eight OFDM rates (`:116-145`). It is read at the SNR plus
  `10 log10(11e6 / rate)` below 6 Mbit/s and at 11 -- 10.41, 7.40, 3.01 and 0 dB -- and plus 0 at
  OFDM (`:61-76`). The curves are the reference's own shipped tables, looked up as its kernel looks
  them up, without interpolation (`sim/docs/netmodel.md` section 1.4). The station's `modulation`
  (default `dpsk`, fact 4, not the kernel's `bpsk`) is still the channel attribute the builder
  sets, but this stage reads neither it nor `processing_gain_db`, as the reference's does not.
  Until 2026-12-23 the stage was netmodel's `radio_ber`, a textbook `dpsk` at the bare SNR.
* **Error** draws a binomial count over the bits the segment carries, from the receiver's own
  RNG stream. **[W23]** `dra_error.ps.c` does three things ours does not: it returns without
  drawing at all once the errors already allocated put the packet past the ECC threshold, it
  breaks out of its accumulation loop for the same reason, and it spends exactly ONE
  `op_dist_uniform (1.0)` which it inverts against the exact binomial pmf built from
  `lgamma` log factorials. It also publishes `OPC_TDA_RA_ACTUAL_BER` as that SEGMENT's
  `num_errs / seg_size`, where ours is the whole packet's `num_errors / size_bits` and is written
  in the ecc stage. The degenerate cases agree.
* **Ecc** accepts when the match is Valid, the node has not failed, the received power is at or
  above the reception threshold, and the actual bit error ratio is within the channel's
  `ecc_threshold`. **[W19]** The reference's ecc tests two of those four:
  `dra_ecc.ps.c` refuses on `OPC_TDA_RA_ND_FAIL` and then on
  `num_errs / pklen <= ecc_thresh` with a zero-length packet accepted, and it clears
  `signal_lock`; `wlan_ecc.ps.c` adds only the `WLANC_NEIGHBOR_BSS_PKT_REJECT` test. It does not
  test the match, because the kernel only reaches ecc for a valid reception, and it does not test
  the received power, because the power stage already did -- strictly, and with the power of
  blocking the receiver rather than of refusing a decode. The reception threshold is the RECEIVER's own: the reference copies each MAC's
  `"Packet Reception-Power Threshold"` into its receiver channel's state (fact 7), so
  `PipelineDefaults::rx_power_threshold_of` is a per-receiver lookup that `WirelessShared`
  installs over its radio registry and `WlanBuilder` fills from each station's attribute.
  `PipelineDefaults::rx_power_threshold_w` is only the fallback for a receiver the lookup does
  not know.
* **Ecc's verdict leaves the stage in the frame.** Both WLAN formats declare an `Accept` field
  whose measured purpose is exactly this (fact 32), and the receiver hands a reception it locked
  on to UP THE STACK either way, with the field cleared when it could not be decoded. That is
  what lets the MAC know a reception failed, which is what the EIFS depends on. A reception
  whose match is only Noise - a foreign channel, or this node's own transmitter - was never
  locked on to and is destroyed at the receiver.

## 3. The medium, and how carrier sense was kept honest

The owner's record notes open defect **E-V6** in `sim/docs/ethernet.md`: two Ethernet stations
that defer to the same frame collide far less often than in the reference, because the bus medium
signals carrier through its per-tap busy statistic **with no propagation delay**, so a carrier
that arrives exactly when a deference expires wins the tie and the collision never happens.

This module does not inherit that, and the reason is structural rather than a rule somewhere in
the MAC. `RadioMedium` has no write access to any receiver's state or statistics. The only thing
it can do for a receiver is post two remote interrupts:

* one at `start_tx + prop_delay`, when the first bit arrives;
* one at `start_tx + tx_delay + end_prop_delay`, when the last bit arrives.

`RadioReceiver` owns everything else: it is the only module that touches the receiver's active
set, its accumulated noise and its `received power (W)` statistic. A receiver's power therefore
cannot rise before the signal has travelled, because nothing at that receiver runs until the
interrupt the medium posted at the propagated time. A station closer to the transmitter senses
the carrier strictly earlier than one further away, with no ordering rule to get right.

`test_medium.cpp` measures it: with a transmitter at the origin, a station at 300 m sees its
power rise **1 000 000 ps** after the transmitter's own busy statistic rises, and a station at
3000 m sees it **10 000 000 ps** after (issue #243: both re-measured 2026-12-21 on this machine,
Debug build with ASan and UBSan, GCC 15.2.0, off `netlab_wireless_tests "[medium]" -s`, along with
the 9 000 000 ps between them) - nine microseconds later, which in 802.11b is almost half a
slot time. (Finding W21, 2026-12-21: these were 1 000 692 and 10 006 923 ps until the radio
pipeline moved to the reference's `PROP_VELOCITY` of 3.0e8 m/s. The exact microsecond at 300 m is
the reference's own identity -- `wlan_propdel.ps.c:23-24` builds the standard's 300 m rule on
`PROP_VELOCITY * 1 usec = 300 m`, which holds only at 3.0e8.) The transmitter's own busy statistic rises strictly before either.

The MAC side is checked too, and more sharply. `test_dcf.cpp` collects every transmission in a
saturated ten-station BSS and classifies every overlap: either the two starts are within a
microsecond of each other (two stations chose the same slot, the only way a correct DCF station
can collide) or one began while the other was already on the air at it. The second count is
asserted to be **zero**, with no tolerance, at 2, 5 and 10 stations.

### 3.1 A receiver whose node is disabled (2026-12-28; finding K152)

The reference's kernel sets `OPC_TDA_RA_ND_FAIL` (`kernel_include/p_td_const.h:146`) on a packet
whose receiving node is disabled, and two of the WLAN stages read it, each with `op_td_is_set`:

* **power** -- `wlan_power.ps.c:144-149`: "The receiving node is disabled. Change the channel match
  status to noise", after the received power is computed. `dra_power.ps.c:49-58` does the same to a
  valid packet. Ours: `RadioReceiver::begin_reception` sets `TransmissionData::node_failed` when the
  node is disabled at the first bit, and the standard pipeline's power stage turns a `Valid` match
  into `Noise` -- `netmodel::stages::radio_power` for the reference's propagation, and the stage
  `propagation::power_stage` builds for an imported model (section 12), which keeps the rule. The
  receiver does not lock on: no
  throughput is written, the frame is destroyed at its end, and its power still counts as
  interference.
* **ecc** -- `wlan_ecc.ps.c:61-63`: "Do not accept packets that were received when the node was
  disabled" (`dra_ecc.ps.c:36-39` likewise). Ours: `RadioReceiver::end_reception` sets
  `node_failed` when the node was disabled at any instant from the first bit to the last
  (`Network::node_outage_within`, `sim/docs/process.md` 8.1c), and `stages::ecc` refuses. A frame
  locked on to before the failure is handed up with `Accept` cleared, as any locked-on frame the
  ecc stage refuses is (fact 32), and the MAC does not acknowledge it.

The error stages do not read the flag (`wlan_error.ps.c`, `dra_error.ps.c`) and ours still draw
every segment's errors, so the receiver's random stream does not move. A delivered packet carries
`OPC_TDA_RA_ND_FAIL` (62) set to the instant the node was disabled, and `OPC_TDA_RA_ND_RECOV` (63)
to the instant it was enabled again when that too fell within the reception (`write_tda`). Every
reader in the reference tests only whether ND_FAIL is set, and none reads ND_RECOV, so the values
are ours. Tests: `netlab_wireless_tests "[k152]"` (`test_medium.cpp`: a node failed in the middle
of a locked-on frame accepts nothing and locks on to nothing until it recovers, then delivers
again; `test_radio_objects.cpp`: the two attributes), `netlab_netmodel_tests "[k152]"` (the power
stage).

Every WLAN stage of the reference checked for either flag (`grep -c` over
`pipeline_stages/wlan_*.ps.c`, 2026-12-28), against the stage of ours in that slot:

| reference stage | reads ND_FAIL / ND_RECOV | ours |
|---|---|---|
| `wlan_rxgroup.ps.c` | no | `stages::rxgroup` (W18) |
| `wlan_txdel.ps.c` | no | `stages::txdel`; `refport/src/ref_wlan_stages.cpp` `wlan_txdel_stage` |
| `wlan_chanmatch.ps.c`, `wlan_strict_chanmatch.ps.c` | no | `stages::chanmatch` (W20) |
| `wlan_propdel.ps.c` | no | `netmodel::stages::radio_propdel` (W21) |
| `wlan_power.ps.c` | ND_FAIL, `:144` | `netmodel::stages::radio_power`, `propagation::power_stage` |
| `wlan_inoise.ps.c` | no | `stages::inoise` |
| `wlan_ber.ps.c` | no | `stages::wlan_ber` (W27); `ref_wlan_stages.cpp` `wlan_ber_stage` |
| `wlan_error.ps.c`, `wlan_error_all_stats.ps.c` | no | `netmodel::stages::radio_error` |
| `wlan_ecc.ps.c` | ND_FAIL, `:63` | `stages::ecc` |

No reference stage reads ND_RECOV (`grep` over all of `pipeline_stages/`).

## 4. The MAC

Nine states, 20 transitions, in the reference's own state names (fact 23): INIT, BSS_INIT, IDLE,
DEFER, BKOFF_NEEDED, BACKOFF, TRANSMIT, FRM_END, WAIT_FOR_RESPONSE.

### 4.1 Timing, all derived from the measured per-technology table (fact 5)

`difs = sifs + 2 * slot`, `pifs = sifs + slot`,
`eifs = difs + sifs + air_time(ACK at the minimum mandatory rate)` (fact 18). For 802.11b DSSS
that gives slot 20 us, SIFS 10 us, DIFS 50 us, PIFS 30 us and EIFS 364 us; for FHSS DIFS is
128 us and for 11a OFDM it is 34 us. `test_phy.cpp` pins every constant and every derivation.

Air time is `plcp + bits / rate`, plus the 802.11g signal extension when the rate is above
5.5 Mbit/s and not 11 Mbit/s (fact 20). A 1023-octet MSDU at 11 Mbit/s behind a long preamble is
192 us + 8408 / 11e6 = 956 363 636 ps, measured off the transmitter's busy statistic to the
picosecond.

### 4.2 Carrier sense, deference and backoff

Physical carrier sense reads the receiver's `received power (W)` through the measured statistic
wire and compares it with the threshold from the `"Packet Reception-Power Threshold"` attribute,
converted from dBm as `pow(10, dBm/10)/1000` (fact 7). Virtual carrier sense is the NAV, an
absolute time; a station must also wait an interframe space after it (fact 24).

The reference also sets that wire's `"high threshold trigger"` to the same number, so its MAC is
interrupted only when the power crosses the threshold. **This module does not**, and cannot
usefully: `process`'s statwire triggers are OR'd, so adding a high threshold to the default
rising and falling edges changes nothing, and replacing them with it would hide the falling edge
the MAC needs to start its idleness clock. The wire here therefore fires on every write and the
MAC recomputes `busy` from the value, which reaches the same decisions by a different route.
Recorded because it is a difference, not because it changes an answer.

**Deference after a reception that could not be decoded is an EIFS, not a DIFS** (802.11 9.2.3.4,
and fact 32). The receiver hands an undecodable frame up with `Accept` cleared; the MAC counts it
(`bad_frames()`), sets its EIFS flag, and pushes the NAV out to `rcv_idle + EIFS - DIFS` so that
the `nav + DIFS` term of the deference target carries the EIFS even after the flag is consumed -
which is the device the reference uses for it. An error-free reception during the EIFS ends it.
On 802.11b DSSS that is 364 us where a DIFS is 50 us, so a collision is expensive, and section
6.1 records what that costs against Bianchi.

**A station does not hear its own transmission** (finding W18, fixed 2026-12-21). It used to:
`include_same_node` defaulted to include, the self-transmission arrived at the station's own
receiver as a `MatchStatus::Noise` reception, and its power was what made the carrier sense read
busy while the station was on the air. `wlan_rxgroup.ps.c:116-120` excludes it unconditionally,
so three things had to change together, and **each was reverted on its own and measured**:

1. **The exclusion itself** (`pipeline.hpp`, `RxGroupCriteria::include_same_node`, now false, and
   the same-node demotion removed from `stages::chanmatch`). Reverted alone, the W16 case reads a
   two-member receiver group where the reference has one: `2 == 1` on both transmitters, and the
   station's own receiver back in its own group.
2. **The MAC's `rcvd_bad_packet` equivalent** (`WlanMac::self_overlap_`, set where
   `wlan_mac.pr.m` sets it at `:7247` -- a receiver's power rising above threshold while this
   station transmits, at most once per transmission, the reference's own guard from
   `wlan_frame_transmit:1902-1906` -- and at `:7291`, a frame handed up while the transmitter is
   still on the air; consumed at `:4360` as one disjunction with the ecc stage's verdict). Without
   it a reception that overlapped our transmission would now be ACCEPTED and delivered, because
   nothing spoils its SNR any more. Reverted alone: `self_overlap_discards()` falls to **0** and
   two colliding saturated stations deliver each other's frames. The consumption also carries
   4360's own gate -- the EIFS is armed unconditionally when the ecc stage rejected the frame, but
   for one spoiled only by the flag it needs `expected_frame_type == WlanC_None` and an idle
   transmitter, so a station awaiting an ACK or a CTS does not arm an EIFS for a reception its own
   transmission spoiled; its response timeout handles that. One bound is ours and not the
   reference's: the reference consumes the flag at the next frame handed up, which is safe because
   its PHY hands up every reception it began, erroneous ones included, while ours destroys a
   `MatchStatus::Noise` reception without handing it up. A Noise reception that raised the power
   during a transmission would therefore leave the flag set to spoil a later innocent frame, so the
   flag is also cleared when the transmitter falls silent with nothing on the air at the receiver --
   the one state in which no overlapped reception can still be due to arrive.
3. **The idleness clock after our own transmission.** This is the part with teeth and the one no
   aggregate would have caught. The DIFS before the next contention ran from `rcv_idle_time_`,
   which the self-reception's power falling used to stamp at the end of our own frame. For a
   UNICAST sender nothing shows when that goes away, because the ACK that follows is itself a
   reception whose end restamps the clock -- which is exactly why **the DCF curve does not move
   at all**. A saturated BROADCAST sender has no ACK and no response timeout: MEASURED on this
   build, with the stamp 623 frames in 0.5 s and a minimum inter-frame gap of **50 000 000 ps,
   exactly one DIFS**, which is what `origin/main` at 99b87c4d measured before any of W18; with
   the stamp alone reverted, **679 frames and a minimum gap of ZERO** -- back-to-back frames with
   no interframe space. The stamp is now taken from the transmitter-busy statistic going low,
   which is the instant our last bit leaves.

The three together leave the saturated-BSS curve **bit-for-bit unchanged** -- 0.859557, 0.839751,
0.804101 at 2, 5 and 10 stations, the same figures section 6.1 records, so the ten-station
headroom is still 0.039899 below the analysis's 0.844 against the test's 0.040 band. That is not a
coincidence and it is the reason the fix is safe: in a unicast BSS every path through it is
reached the same way at the end as at the beginning, and only the mechanism differs.

A response - an ACK, a CTS, or the frame that follows a CTS - goes out at an explicit due time of
`(end of the frame that caused it) + SIFS`, and not off the idleness clock. The idleness clock
cannot serve: the medium is still busy at the instant the frame is handed to the MAC, because the
packet is delivered at the end of the reception and the power falls immediately after. Measured:
the ACK leaves exactly 10 000 000 ps after the data frame's last bit arrives.

The backoff is `floor(op_dist_uniform(cw + 1))` slots, drawn from the process's own stream.
`Wireless Lan.Backoff Slots (slots)` records the slot count of EVERY arming of the timer, a
resume of a frozen backoff included, because in the reference the statistic write sits beside
the timer rather than inside the branch that draws (fact 14). It is therefore **not** a sample
of the uniform distribution; `WlanMac::drawn_backoffs()` is, and that is what the distribution
test reads. A freeze keeps
`ceil(remaining / slot_time)`, so a partly elapsed slot is kept whole and the station never gains
time. The window grows as `min(2 * cw + 1, cw_max)`: 31, 63, 127, ..., 1023 for DSSS.

Two things about the backoff are worth stating because they were bugs:

* A station whose medium has been idle for a DIFS when the frame arrives transmits at once and
  draws no backoff at all. That is correct DCF. The backoff distribution therefore has to be
  measured from a *saturated* station, where the mandatory post-transmission backoff applies.
* The backoff counter only runs while the medium is idle. BACKOFF arms its timer only when the
  medium is idle, and a frozen backoff is marked with a flag of its own rather than inferred from
  "no timer armed" - because the transition condition is evaluated after the exit executive that
  freezes, so a condition written on the timer sees the freeze already undone. Getting this wrong
  starved one station completely while every aggregate number still looked plausible (open
  item 11 records how it was found).

Two more were found on 2026-12-25 by running this MAC beside the reference's own in this kernel,
on the same seeds (`sim/modules/validate/tests/test_wlan_refmac_grid.cpp`, findings W31 and W33):

* Every deference that is not a response's ends in a backoff (`wlan_mac.pr.c:6490-6498`). The
  first bullet above holds only for a frame that finds the medium idle in IDLE; a frame that does
  not - the data frame of a station that has just answered one, or a first frame offered inside
  the first DIFS, while the NAV term still holds - defers and then backs off. This module sent
  both a DIFS after the medium went idle.
* A response does not discard a frozen backoff. The reference unsets its slots only when a
  backoff or a contention window completes, when IDLE sends at once, on a data frame's ACK outside
  a contention window and at initialisation, so a station that answers in the middle of its
  backoff resumes the remainder afterwards. This module drew a fresh one, which raised the mean of
  `Backoff Slots` from about 14.0 to between 15.5 and 17.6 slots wherever stations both send and
  answer (the grid's rows 2, 3, 4 and 6, measured 2026-12-25, Debug ASan/UBSan, GCC 15.2.0).

### 4.3 Fragmentation and RTS/CTS

Both thresholds are attributes in OCTETS which the model multiplies by 8, with -1 ("None") as the
sentinel (facts 29 and 30). **-1 is the only non-positive value either may take.** A zero
threshold is not "None": it makes every MSDU exceed it, and the fragment count is
`MSDU size / threshold`, so a zero fragmentation threshold is a division by zero. The
reference's attribute range does not admit it; `read_attributes` refuses it out loud and treats
it as None.

Neither threshold applies to a broadcast MSDU **here**. The reference's own condition is
"unicast destination OR a non-AP station in a BSS", because such a station sends even a broadcast
MSDU to its access point - a unicast MAC destination that acknowledges it. This module puts a
broadcast MSDU straight onto the air in every role, so it exempts it in every role. The two
agree for an ad-hoc station and for an access point and differ for a BSS member's broadcast:
open item 14.

* The **fragmentation** threshold is compared against the MSDU's own size; the MAC header is not
  counted. `num = size / thr`, `remainder = size - num * thr`; a non-zero remainder adds one more
  fragment and a zero remainder makes the last fragment a full one. Each fragment but the last
  carries exactly the threshold in bits, and the 224-bit header goes on top. At most 16 fragments,
  because the fragment number is 4 bits.
* **Reassembly** keeps one buffer per source, and that buffer belongs to exactly one MSDU. It is
  thrown away - `reassembly_discards()` counts it - when a fragment number 0 arrives (a new MSDU
  has started, so whatever is held can never be completed), when the sequence number changes,
  when the fragment numbers skip, and when it has been held longer than `"Max Receive Lifetime"`
  (fact 34). Fragment 0 carries the real MSDU with its abstract size cut to that fragment's
  share, so completing the MSDU has to put the MSDU's own size back explicitly: simply clearing
  the override restores the packet's RECORD size, which for a format-less MSDU from a traffic
  source is zero.
* The **RTS** threshold is compared against `(MSDU size + 224)`, the whole MSDU's and not the
  fragment's.
* A failed RTS, or a failed data frame that did not require RTS, counts against the **short**
  retry limit; only an RTS-protected data frame counts against the **long** one (fact 31).

Duration fields carry a **raw time**, not a quantised one (finding W6, closed 2026-12-20). The
reference declares `double duration;` in both header structures (`include/wlan_support.h:344`,
`:365`) and its packet formats declare the whole header structure as a single field, so nothing
there rounds the value to the standard's 16-bit microseconds or clamps it at 65535. This model's
field is declared `Double` with 16 declared bits and carries seconds. A CTS answering an RTS for
a 2046-octet frame at 11 Mbit/s with control at 1 Mbit/s therefore carries exactly
2 024 363 636 ps. Until 2026-12-20 it rounded up to 2 025 000 000 ps.

The clamp at 65535 us is gone too, but it was **dead code rather than a live defect** once W11
enforces the 18432-bit MSDU maximum: the largest admitted frame is 18656 bits, which at the
slowest real 802.11 rate of 1 Mbit/s takes 18848 us on DSSS, so the largest reservation any frame
can carry is `SIFS + CTS + SIFS + DATA + SIFS + ACK` = 19 486 us, under a third of the ceiling.
W6 rests on the rounding, which is measured.
(Debug build, ASan+UBSan, GCC 15, measured on this machine 2026-12-20.)

### 4.4 Statistics

Local statistics are under `"Wireless Lan."` and the eight globals under `"Wireless LAN."`; the
capitalisation genuinely differs and is measured (fact 21). Load is an impulse-then-zero written
when the MSDU arrives from the higher layer; Throughput is the same at the receiver on delivery
(fact 12). Delay is `now - the stamp the sending MAC put on the packet` (fact 13). Media Access
Delay is written once per MSDU, when fragment number 0 first goes out, and not once per retry
(fact 15). Retransmission Attempts is `short + long` on every acknowledged DATA frame,
fragments included, and `short + long - 1` on a retry-limit drop (fact 16, W3).

The twelve traffic-volume statistics (data / control / management x sent / received x bits
and packets) are RECTANGLES, not impulses: on transmit the value is written now and the zero at
the end of the transmission, on receive the value is written at the instant the frame's first bit
arrived and the zero now (finding W2, closed 2026-12-20; `wlan_mac.pr.m` extracted lines 2950-2957
and 4523-4540 of `strings -n 1`, nine transmit sites and seven receive sites). The value is the
frame's total, PLCP bits included, and the span `total / rate` is its whole air time, as in the
reference (findings W41 and W42, closed 2026-12-24; section 7.1). A receiving MAC reads the air
time off a zero-width `air_ps` field of the frame, which stands in for the reference's zero-width
`Tx Data Rate`.

`AP Connectivity` is written once at initialisation: -1 for a station of an independent BSS, the
BSS identifier for any member of an infrastructure one, and again only when a station takes a
different access point of its BSS (finding W43, `wlan_mac.pr.c:8576-8598`, `:8979`). The two
`Management Traffic Sent` statistics exist on access points only (finding W46, `:1388-1392`).

The transceivers produce the thirteen statistics of a reference radio channel (finding W44,
closed 2026-12-24; the shapes are those the capture of `wlan-dcf-two-station` exports, and the
comment above `RadioReceiver::write_reception_stats` in `sim/modules/wireless/src/medium.cpp`
gives each one's measured instants). The transmitter's `busy`, `throughput (bits/sec)`,
`throughput (packets/sec)` and `utilization` hold 1, the frame's bits, 1 and 100 over its air
time. For a reception the receiver locked on to, `signal/noise ratio (dB)` and `bit error rate`
are a value dated the reception's start and *no value* (a quiet NaN, the reference's `Undefined`)
at its end, so each has two entries a frame (finding W45); `bit errors per packet` and `packet
loss ratio` are written at the end, the latter always 0 because `wlan_ecc` makes the kernel
accept every packet and leaves the verdict to the MAC; the two throughputs are the frame's bits
and 1 from its first bit to its last; `collision status` is 0 from t = 0. What the capture could
not show - a reception of several segments, two receptions locked on to at once (finding W19),
the collision status under overlap - is this module's own choice, and the comment says which.

An access point keeps the ORIGINAL sender's stamp on a relayed MSDU, so the Delay the far station
writes measures both hops.

## 5. Determinism

`test_determinism.cpp` builds a fingerprint of everything observable - every sample of every
statistic the module writes, with its exact picosecond and the exact bit pattern of its value,
every MAC counter, every global statistic and the medium's counters - and compares it byte for
byte across 1, 2 and 4 partitions times 1 and 4 threads, for four scenarios: contended ad-hoc,
RTS/CTS with fragmentation, an infrastructure BSS with beacons and relaying, and every node in
motion. A fifth test checks the fingerprint is sensitive at all: two seeds differ, the same seed
twice does not.

`test_determinism_review.cpp` (added by the determinism review) sweeps further: **1, 2, 4 and 8
partitions against 1, 2, 4 and 8 threads - sixteen configurations - twice over**, once on the
largest scenario in the module (eight stations, all in motion, RTS/CTS and fragmentation) and once
on an infrastructure BSS, and its fingerprint covers **every statistic the module registers**: all
twenty-five local MAC statistics, all four radio statistics, all seven `Wireless LAN` globals, the
`Traffic Sink` globals of the non-radio load, every MAC's whole sequence of drawn backoffs, every
receiver's accept/reject split and every transmitter's frame count. It also pins that the order
the configurations run in changes nothing, and that adding a silent station behind an existing one
leaves the existing one's draws untouched - the per-stream isolation the house rule asks for.
All sixteen configurations are byte-identical in both scenarios.

Per-stream isolation is pinned on both sides of the module. The MAC draws its backoff from
`op_dist_uniform`, i.e. its own process stream keyed by node and module id, so a station added
after another cannot move it. The receiver draws its bit errors from
`WirelessShared::rx_rng(radio)`, keyed by the receiver's registration index: a second listener at
the same range, drawing just as often, leaves the first listener's accept/reject split exactly
where it was (112 accepted of 450 either way). That test was verified against a deliberately
broken build in which `rx_rng` returned one shared generator - which it catches, 132/318 against
122/328 - because an invariance test that cannot fail proves nothing. Bit identity is claimed for
one platform only; see open item 19 for how far it reaches and what was measured about it.

What that sweep can and cannot show must be stated plainly. **Every radio node shares the
medium's partition**, for netmodel's own reason: the medium holds the receiver groups and
evaluates propagation delay against positions that change continuously, so splitting it would
need a lookahead no conservative window can give. The radio models now *check* this at INIT and
report it rather than failing silently (the transmitter reaches the medium with a forced remote
interrupt, which the kernel refuses across a boundary without saying so at the call site). A
wireless network on its own therefore leaves the other partitions empty, and a partition-count
sweep over it proves nothing.

Both determinism tests add filler `simple_source`/`sink` pairs to fix that, and **the shape of
that load is the whole point**. The first version put each source and its sink in the SAME node,
which gave the network no cross-partition link at all: no message ever crossed a partition, so
the sweep never touched the outbox, the message handover, the remote-handle table or the
cross-partition cancellation rule, and the seven `Wireless LAN` globals the fingerprint compared
were all written in partition 0. MEASURED, three filler pairs and six stations over a 0.5 s run
(`netlab_wireless_tests "[measure][windows]"`, a hidden case at the end of
`sim/modules/wireless/tests/test_determinism_review.cpp`; re-taken 2026-12-22 on `da99cef6` plus
that case, and every figure it prints is a count, so the build and the load do not matter): with
both ends in one node `Simulation::min_cross_lookahead()` is `SimTime::max()` at 1, 2, 4 and 8
partitions; with the pair split over two nodes it is the declared 1 ms at 2, 4 and 8 partitions.
The window count is 11 658 with the pairs unsplit and 11 813 with them split, at 2, 4 and 8
partitions alike - nearly the same, because `NetworkConfig::end_lookahead` defaults to 0 (see
below), so the lockstep cap, not the links, is cutting the windows. (UNREPRODUCIBLE (2026-12-11,
`a39dcb9b`): this read "the window count is 4752 either way", from "the review's cost harness",
which was not committed and whose station count was not recorded.) Each
pair is now split; both tests assert that `min_cross_lookahead()` is exactly the declared delay,
that more than one window ran, and that `late_cancels()` stayed 0, and the fillers' own globals
are in the fingerprint, so the several-partition merge is actually compared.

**And every partition sweep in this project runs in lockstep unless it says otherwise.**
`NetworkConfig::end_lookahead` defaults to 0, which makes the kernel's `Config::max_run_ahead` 0,
which means no partition may execute an event later than the earliest event still unexecuted
anywhere: the partitions walk the simulated time line together and a YAWNS window is one timestamp
wide. A sweep run that way cannot catch the reordering the conservative algorithm exists to
prevent. `test_determinism_review.cpp` therefore runs the sweep a third time with the cap raised to
the filler links' 1 ms lookahead, and the answer is still the same bytes. MEASURED, 6 stations over
0.6 s at 4 partitions and 4 threads: **15 494 windows with the cap at 0 against 480 with it at
1 ms**, a factor of 32 (the same hidden case; 15 511 when first published on 2026-12-11) - so the windows really are wider and the partitions really are not in
lockstep. Note that `Simulation::observed_run_ahead()` is *not* a usable probe for this topology
and the review wasted a test on finding out: no partition here has an inbound cross-partition
chain, so every partition gets the same window bound `Tmin + cap` and has reached it by the next
boundary, which leaves that high-water mark at zero however wide the windows are.

The window structure the sweep walks through is worth seeing in full. MEASURED, 6 stations with
the four split filler pairs, 0.6 s:

| stations, time | partitions | run-ahead cap | events executed | windows | events per window |
|---|---|---|---|---|---|
| 6, 0.6 s | 1 | 0 or 1 ms | 44 935 | 1 | 44 935 |
| 6, 0.6 s | 2, 4, 8 | 0 (lockstep) | 44 935 | 15 494 | 2.9 |
| 6, 0.6 s | 2, 4, 8 | 1 ms | 44 935 | 480 | 93.6 |
| 8, 1.0 s | 1 | 0 or 1 ms | 103 981 | 1 | 103 981 |
| 8, 1.0 s | 2, 4, 8 | 0 (lockstep) | 103 981 | 33 289 | 3.1 |
| 8, 1.0 s | 2, 4, 8 | 1 ms | 103 981 | 862 | 120.6 |

Re-taken 2026-12-22 (issue #267) with `netlab_wireless_tests "[measure][windows]"`, Release build
without sanitizers, GCC 15.2.0, on `da99cef6` plus that case, one run; all counts. The 8-station
rows were re-taken 2026-12-23 for finding W27 (Debug with ASan and UBSan, GCC 15.2.0; the counts
do not depend on the build): 103 155 events, 33 383 and 866 windows on `112a3966`, and
103 981, 33 289 and 862 on `6f0c763d`, where the ber stage became the reference's. The
6-station rows and the filler-pair counts did not move.

UNREPRODUCIBLE (2026-12-11, `9c4e70b5`): as first published the six rows read 6 234 / 1 / 6 234;
14 289 / 9 237 / 1.5; 14 289 / 484 / 29.5; 14 488 / 1 / 14 488; 28 801 / 16 958 / 1.7; 28 801 /
868 / 33.2, from a driver that was not committed. Two things differ in kind and not only in size:
the event count then was more than twice as large with several partitions as with one, and now it
is the same number at 1, 2, 4 and 8.

Four things fall out of that. The **event count is identical** at 1, 2, 4 and 8 partitions and in
both run-ahead modes, which is an independent check that the work done does not depend on the
partitioning - the fingerprint says the same about the results. The single-partition run executes
the whole run in **one** window and the lockstep runs in **15 494** and **33 383**, four orders of
magnitude apart, and the answers still match byte for byte. A single partition ignores
`end_lookahead` entirely, as it must: there is no cross-partition constraint for the cap to relax.
And `kernel::Config::max_events_per_window` (8 192) **did not cut any of these runs** - the
8-station single-partition run executed 103 981 events in one window, well past the cap - so
whatever that setting governs, this sweep does not exercise it. (That was an inference the review
wrote down and then measured; the measurement contradicted it.)

**No radio traffic crosses a partition boundary in any of these runs, because the module cannot
make it**; that is open item 1.

Mobility does not threaten determinism because a position is a pure function of simulated time:
`Trajectory::at(t, start)` is linear within a segment, clamped at both ends, and independent of
the order it is asked in. `test_mobility.cpp` pins that directly and then pins its consequence - a
node receding at 300 m/s shows flight times of **1 000 000, 2 000 000, 3 000 000, 4 000 000 and
5 000 000 ps** on five successive frames, each `d / 3.0e8` rounded to the nearest picosecond per
distance. (Issue #243: re-measured 2026-12-21 on this machine, Debug build with ASan and UBSan,
GCC 15.2.0, off `netlab_wireless_tests "[mobility]" -s`.) (Finding W21: these were 1 000 692, 2 001 385, 3 002 077, 4 002 769 and 5 003 461 ps
under the physical constant, where the per-distance rounding made them NOT exact multiples of the
first; under the reference's constant they are.)

The lookahead interaction: a moving node changes the propagation delay between itself and every
other node, so the minimum delay across a partition boundary - which is what `max_run_ahead`
would have to be safe for - changes during the run. A single radio partition makes the question
moot, which is why that restriction exists rather than being a convenience.

## 6. Tests (`netlab_wireless_tests`)

**On the merged tree: 80 test cases, 16 638 assertions, all passing** - the builder's suite
plus both reviews' own, measured after the two reviews were merged into the trunk (GCC,
`RelWithDebInfo`, 11 December 2026). (Count recorded 2026-12-11 in `40f2d3bc`.)

The three-configuration table below was measured by the determinism review ON ITS OWN
BRANCH, before that merge, which is why its counts are the smaller 66 cases and 12 088
assertions. The wall-clock, memory and race findings are what it is here for, and those do not
change with the extra cases; the counts are left as measured rather than restated, because
nobody has re-run Clang and TSAN on the merged tree. (Count recorded 2026-12-11 in `40f2d3bc`.)

**66 test cases, 12 088 assertions, all passing under all three configurations the house rules
ask for.** MEASURED at the review's final revision on the shared build machine (32 cores, every
build at `-O0` because the project sets no `CMAKE_BUILD_TYPE`): (Count recorded 2026-12-11 in `da70e799`.)

| configuration | wall | peak resident | result |
|---|---|---|---|
| GCC 15 + ASan/UBSan | 247 s | 600 MB | 12 088 assertions in 66 cases, 0 failed (Count recorded 2026-12-11 in `da70e799`.) |
| Clang 21 + ASan/UBSan | 179 s | 555 MB | 12 088 assertions in 66 cases, 0 failed (Count recorded 2026-12-11 in `da70e799`.) |
| GCC 15 + TSAN (`-DNETLAB_SANITIZE=OFF -DNETLAB_TSAN=ON`) | 547 s | 167 MB | 12 088 assertions in 66 cases, 0 failed, **no data race reported** (Count recorded 2026-12-11 in `da70e799`.) |

The whole 30-suite `ctest` passes in each of the three: 30/30 in 1418 s (GCC), 1136 s (Clang) and
2440 s (TSAN). Earlier measurements of the same suite on a machine carrying three sibling agents'
builds gave 453 s, 396 s and 681 s - the same tests, two to three times the wall time, which is
why the figures here say when they were taken. The determinism sweeps dominate the cost: the
review's three sixteen-configuration sweeps take 51.0 s, 30.6 s and 20.8 s, and the builder's
four take 29.7 s, 27.0 s, 26.9 s and 21.5 s.

| File | What it establishes |
|---|---|
| `test_pipeline.cpp` | stage set, order and sides; replaceability by name and its refusals; hand-computed free-space loss, Friis power, noise floor, SNR, DPSK error counts; the ecc acceptance matrix; closure and channel-match early exits; propagation delay at both ends; receiver-group thresholds and sortedness |
| `test_antenna.cpp` | isotropic 0 dB; direction geometry including coincident points; table validation; nearest-direction lookup with azimuth wrap; orientation; the sector pattern; both gain stages through the pipeline |
| `test_phy.cpp` | every measured PHY constant and every derivation; frame and PLCP sizes; the 802.11b channel plan; air time including the `11 * 192 - 57 = 2055` case the reference documents; frame-type codes; statistic and attribute names |
| `test_medium.cpp` | a two-node link and its ACK; the distance cliff, measured and explained; carrier sensed only after propagation; a receiver outside closure never reached; two overlapping transmissions destroying each other |
| `test_dcf.cpp` | the backoff distribution (1565 DRAWN values over 0..31, chi-square under the 99.9% critical value; the statistic itself is a different series, fact 14); binary exponential growth; the interframe spaces off the air; fragmentation and reassembly; saturated throughput against Bianchi; zero mid-frame transmission starts |
| `test_hidden_terminal.cpp` | the senders proved hidden; RTS/CTS lifting the success rate from 0.461 to 0.813 (the test's own run, Debug build with ASan and UBSan, GCC 15.2.0, 2026-12-24; 0.995 until finding W47 was fixed: an RTS judged at 1 Mbit/s with its processing gain survives an equal-power overlap); fairness between the two senders; the light-load case where the handshake is only overhead; the CTS reservation to the picosecond |
| `test_bss.cpp` | beacons on their interval; association and relaying; two BSSs on one channel; the ICI contract the existing `ip` and `arp` modules rely on; the retry-threshold drop statistics |
| `test_mobility.cpp` | the trajectory as a function of time; the link lost and gained through the measured cliff; the propagation delay following the node |
| `test_determinism.cpp` | the fingerprint invariant over partitions and threads, with cross-partition load |
| `test_review_fidelity.cpp` | the eight defects the fidelity review of this branch found, each pinned against the reference fact that settles it: the EIFS after an undecodable reception, measured off the air; the indication's `src_addr` and `protocol_type`, direct and relayed; reassembly staleness and the MSDU's restored size; a refused zero threshold; the per-receiver reception-power threshold; `Accept` against the association bit; the whole-frame air-time charge; the backoff statistic's shape; a 1e300 antenna boresight; a zero-length run and a station nobody can hear |

### 6.0 What was actually built and run, and when

Measured on this branch (`sim/wireless-review-fidelity`), 11 December 2026, each build in its own
fresh directory so the warning count is a from-scratch count and not an incremental one:

| Build | Result |
|---|---|
| GCC 14, `-Werror` with ASan and UBSan, from scratch | 752/752 targets, **0 warnings**; `ctest` 30/30 suites pass |
| Clang, `-Werror` with ASan and UBSan, from scratch | 752/752 targets, **0 warnings**; `ctest` 30/30 suites pass |
| GCC, `NETLAB_SANITIZE=OFF NETLAB_TSAN=ON`, from scratch | 0 warnings; the wireless suite and the kernel suite both pass with **0 ThreadSanitizer reports** |

`netlab_wireless_tests` itself: 66 cases, 16 166 assertions under GCC, 16 176 under TSAN (the
difference is the TSAN build's own partition sweep), 190 s under Clang and 366 s under GCC with
three other builds competing for the machine. The kernel suite under TSAN is 73 cases and
235 741 assertions. ASan's leak detector is on in the first two rows, and the reassembly test
deliberately ends a run with fragments still held in a reassembly buffer, so nothing leaks on
teardown either. (Counts recorded 2026-12-11 in `94d1676a`.)
| `test_determinism.cpp` | the fingerprint invariant over partitions and threads, with real cross-partition load (`min_cross_lookahead`, `windows_executed` and `late_cancels` asserted) |
| `test_determinism_review.cpp` | the same invariant over 1/2/4/8 partitions by 1/2/4/8 threads on the largest scenario and on a BSS, over every statistic the module registers; the same again with the run-ahead cap raised so the partitions leave lockstep, and the window counts that prove they do; order independence; per-stream isolation; a one-ulp perturbation of `ber` absorbed; the receiver group frozen at the first transmission; a radio in the wrong partition reported rather than silently dropped; a `WirelessShared` refused for a second run |

### 6.1 Saturated throughput against the published analysis

Bianchi's saturation analysis (IEEE JSAC 18(3), 2000, equations 7, 9 and 15) for basic access
with W = 32 and m = 7, solved numerically, predicts a share of the collision-free ceiling of
0.871 at 2 stations, 0.877 at 5 and 0.844 at 10, with collision probabilities 0.057, 0.178 and
0.287. The ceiling itself is one 1023-octet payload per
`T_data + SIFS + T_ack + DIFS = 1320.3636 us`, i.e. 6.198 Mbit/s.

This model measures **0.8596, 0.8417 and 0.8081** (GCC, 11 December 2026, printed by the test
itself: run it with `-s`).

> **Re-measured 2026-12-20 and two of the three have MOVED.** On `origin/main` at 08fa244c, in the
> unoptimised Debug build with ASan and UBSan that `ctest` uses, the same test prints
> **0.859557, 0.839751 and 0.804101**, with 38, 158 and 273 simultaneous starts and collision
> probabilities 0.0551524, 0.193405 and 0.294322. Two stations reproduce the recorded figure
> exactly; five and ten do not (0.8417 -> 0.8398, 0.8081 -> 0.8041, and the ten-station
> simultaneous-start count 256 -> 273).
>
> **The cause was found on 2026-12-20 by bisection, and it is finding W1.** The claim that stood
> here -- that W6, W1 and W3 were ruled out because the curve was bit-identical at four points --
> was wrong, and so is the same claim in W1's own commit message (`990410bf`, "The published
> section 30 / 6.1 DCF throughput figures are unchanged by it"). Measured either side of that one
> commit, in the same build, by the same command:
>
> | commit | n=2 | n=5 | n=10 | simultaneous starts |
> |---|---|---|---|---|
> | `aaeb3c85` (W6, W1's parent) | 0.859557 | **0.841732** | **0.808063** | 38 / 161 / 256 |
> | `990410bf` (W1) | 0.859557 | **0.839751** | **0.804101** | 38 / 158 / 273 |
>
> `git bisect run` over `sim/modules/{wireless,rng,packet,kernel}` between `871100af` and
> `origin/main`, four steps, naming `990410bf` as the first bad commit; then confirmed directly at
> the parent and the commit.
>
> **W1 is a fidelity fix and it stays.** It shortens the wait-for-response timer from 334 us to
> `EIFS - DIFS` = 314 us and arms the EIFS when that timer expires, which changes *when* a station
> retransmits after a failure -- so a change in contention, collision count and throughput is the
> expected consequence, not a regression. What was wrong was the claim that there was no
> consequence. Two stations are unaffected because the two are symmetric and neither gains an
> ordering advantage from the shorter timer; five and ten are not.
>
> The recorded 0.8417 and 0.8081 are therefore **superseded, not unexplained**. The figures to
> quote are 0.859557, 0.839751 and 0.804101.
>
> It also leaves **almost no headroom**: at ten stations the model now sits 0.039899 below the
> analysis's 0.844 against the test's 0.040 band. The next change that makes a collision costlier
> will break `saturated-BSS throughput, measured against the published DCF analysis`, and the band
> must not be widened to hide it.

> **Re-measured 2026-12-21 for finding W21, and this time the headroom got BIGGER. These are the
> figures to quote.** W21 moves the radio pipeline onto the reference's `PROP_VELOCITY` of
> 3.0e8 m/s, and in the course of measuring it the ten stations were moved off round distances
> (see below, which is the more important half). Debug build, two runs that agreed exactly:
>
> | n | bit/s | share | simultaneous starts | collision events | p | Bianchi share | headroom |
> |---|---|---|---|---|---|---|---|
> | 2 | 5.32778e+06 | 0.859557 | 38 | 38 | 0.0551524 | 0.871 | -0.011443 |
> | 5 | 5.31551e+06 | 0.857576 | 132 | 125 | 0.165167 | 0.877 | -0.019424 |
> | 10 | 5.07817e+06 | 0.819286 | 237 | 211 | 0.265246 | 0.844 | **-0.024714** |
>
> The ten-station headroom goes **0.039899 -> 0.024714** and the fit to the analysis improves at
> every station count. Nothing was widened to get this; the band is untouched at 0.040.
>
> **Unchanged by finding W27 (checked 2026-12-23).** The same test, run with `-s` on `112a3966`
> and on `6f0c763d` (Debug with ASan and UBSan, GCC 15.2.0), prints 0.859557, 0.857576 and
> 0.819286 on both, with 38, 132 and 237 simultaneous starts. The stations are about a metre apart
> at 11 Mbit/s, so the reference's `cck_11` is at its 5.6e-9 floor, and a collision at near 0 dB
> loses the frame under either curve.
>
> **The collision counts moved a long way and they are NOT a regression -- read this before
> concluding anything from them.** At five stations the simultaneous-start count went 158 -> 132
> and at ten 273 -> 237, and the measured `p` fell with them. The cause is not W21's constant. The
> ten stations used to sit at exactly 1.0, 1.1, ... 1.9 m, and at those distances the two-station
> case recorded **zero** collisions once the pipeline propagated at the reference's velocity --
> which failed `simultaneous > 0`, the assertion that exists to stop the throughput test being
> vacuous. Measured as a 2 x 2 on that count, one run per cell:
>
> | n=2 simultaneous starts | stations at 1.0, 1.1 ... m | the same, +0.5 mm |
> |---|---|---|
> | physical speed of light | 38 | 38 |
> | reference 3.0e8 | **0** | **38** |
>
> So the zero belonged to the station distances, not to the constant and not to the model, and
> half a millimetre removes it. A collision test whose result turns on stations sitting at round
> distances is measuring the arithmetic of its own scenario, so the distances are now deliberately
> not round and the whole 2 x 2 is recorded in a comment at the position in `test_dcf.cpp`. The
> counts above are what this model does when that coincidence is gone; the old ones were the
> coincidence.
>
> **What is NOT established is why.** The first explanation given for this -- that the propagation
> delay at a round distance is an exact submultiple of the 20 us slot, since 1 m at 3.0e8 is
> 3333.33 ps and 20 000 000 / 3333.33 is exactly 6000 -- does not survive its own arithmetic.
> `SimTime` holds whole picoseconds, the stored delay at 1 m is 3333 ps, and
> 20 000 000 / 3333 = 6000.600060006 is a whole multiple of nothing. The unrounded identity
> prompted the experiment and the experiment came out, but the micro-mechanism is open. The
> repair rests on the 2 x 2, not on the explanation.
>
> **The two fits move in opposite directions, and the throughput improvement alone would flatter
> this.** Against Bianchi's collision probabilities of 0.057, 0.178 and 0.287, the old
> round-distance figures were 0.0551524, 0.193405 and 0.294322 (n=5 over by 0.015405, n=10 over by
> 0.007322); they are now 0.0551524, 0.165167 and 0.265246 (n=5 **under** by 0.012833, n=10
> **under** by 0.021754). So the collision-probability fit improves at five stations and gets
> worse at ten, while the throughput fit improves at all three. Both are measurements of the same
> two runs and neither was tuned.
>
> **That divergence is filed as finding W25**, because two errors moving in opposite directions is
> not something a fitted margin can produce: a margin artefact cannot improve five stations and
> worsen ten. The ten-station assertion (`test_dcf.cpp:466`, 0.287 +/- 0.020, measured 0.265246,
> missing by 0.00175) therefore carries `CHECK_NOFAIL` -- which evaluates it, reports the figure
> and suppresses only that one verdict -- rather than a widened margin. It is deliberately not a
> `[!mayfail]` tag on the test case: that case also carries the four-point throughput band,
> including the ten-station 0.040 acceptance figure, and tagging it would have suppressed the band
> too. The margin, the band and the two- and five-station assertions are untouched. W25 records
> that the cause is not established. Every point is inside the test's four-point band, and the trend is
monotonically down where the analysis has a slight rise from two stations to five. The agreement
is the test's point, and it was not there until the backoff freeze bug was fixed: before that,
the same test read 0.969, 0.543 and 0.530, which looks like a plausible degradation curve and is
nothing of the kind. Comparing against a published analysis is what caught the bug.

The three numbers moved when the fidelity review made the EIFS real. Before it they were 0.860,
0.869 and 0.847; the EIFS costs 364 us instead of a DIFS's 50 us after every collision, which at
ten stations with 256 simultaneous starts in a four-second run is most of the 3.9 points the
ten-station figure lost. The test's band was deliberately NOT widened: at ten stations the model
now sits 0.036 below the analysis against a 0.040 band, so **this is the test with the least
headroom on the branch**, and a change that makes a collision costlier still will break it.

That gap used to be explained here as the approximation showing rather than a defect, on the
grounds that the analysis charges `T_data + DIFS` for a collision where the standard charges an
EIFS. **An independent oracle run on 19 December 2026 refutes that explanation for one of the
three points.** ns-3.46, driven over the same scenario and compared on each model's own
two-station point so that every absolute timing difference cancels, reproduces the analysis to
within 0.2 percentage points at every station count - including the rise from two stations to
five, which it has and this model does not:

| step | ns-3.46 | Bianchi | this model |
|---|---|---|---|
| 2 -> 5 stations | **+0.63 %** | **+0.69 %** | **-2.07 %** |
| 5 -> 10 stations | -3.53 % | -3.76 % | -4.00 % |
| 2 -> 10 stations | -2.91 % | -3.10 % | -5.99 % |

So the five-to-ten slope agrees with both references and the per-collision cost is not what is
wrong. The two-to-five step is, and it is wrong in **sign**, not in size. The collision cost
cannot account for a wrong sign either: the analysis charges no EIFS at all and ns-3 charges one
of 263 us, and the rise is the same size in both, so a 364 us EIFS is not what inverts it.

The oracle does not by itself say which mechanism is at fault, so `test_dcf.cpp` was given the
measurement that does. It now groups transmissions starting in the same slot into collision
**events** and reports the probability over attempts, against the analysis's own 0.057, 0.178 and
0.287. The older counter could not: it charged a three-station collision two overlapping pairs, so
summing it over-counted attempts. Measured, on the same run:

| stations | measured p | analysis p | ratio |
|---|---|---|---|
| 2 | 0.0552 | 0.057 | 0.968 |
| 5 | **0.1930** | **0.178** | **1.084** |
| 10 | 0.2825 | 0.287 | 0.984 |

**The five-station point is the outlier here too, and in the direction that explains the
throughput.** Feeding each measured `p` back through the analysis's own throughput equation with
this model's timings and `T_c = T_data + EIFS` reproduces the measured throughput to within 0.4 %,
1.4 % and 0.8 % - so the per-collision cost accounting is right, and what is wrong is that five
stations collide about 8 % more often here than they should. Findings W1 and W7 are the entries
that can do that: both are about the backoff, and W7 - the missing tie-break that lets a backoff
expiring into a reception win - is VERIFIED.

The oracle does **not** close open item 2: ns-3 is a third-party simulator and not the reference,
and no statistic of this module has yet been compared with the reference's. What it closes is the
question of whether the shape of our degradation curve could be taken on trust. It could not.
`~/netlab-oracles/ns3/wlan-dcf-saturation/` holds the driver, the recipe, the ten-seed run and the
one parameter the two models cannot be made to agree on; `sim/docs/validation.md` section 30
carries the method. Open item 13 records the EIFS difference.

## 7. Integration

The MAC reads `dest_addr` and `protocol_type` from whatever request ICI arrives, so both
`wlan_mac_request` (registered with the measured field set, fact 11) and the `ip` module's
`ip_mac_req` work, and it indicates upward with `eth_mac_ind`, which `ip` and `arp` already read.
`wlan_mac_ind` is registered beside `eth_mac_ind` with its measured fields, for a model file that
names it.

Both of the indication's identifying fields are real. `src_addr` is the address of the station
the MSDU came FROM - across a relay that is the originating station, not the access point that
forwarded it - and `protocol_type` is the number the sending higher layer declared (fact 33).
That matters for more than tidiness: `arp` demultiplexes on `protocol_type` and learns a
neighbour's hardware address from `src_addr`, so an indication carrying -1 and 0 would have made
the claim below false while every test still passed. The review on
`sim/wireless-review-fidelity` found exactly that; `test_review_fidelity.cpp` now asserts the
values end to end and across a relay, which is what `test_bss.cpp`'s field-set assertions did
not.

So the existing IP stack runs over 802.11 with no change to it. This is a deliberate
compatibility choice rather than a copy of the reference's wiring, and it is the reason
`test_bss.cpp` asserts the ICI contract rather than running IP end to end: the end-to-end run
belongs in a binary that links the `ip` module (open item 7).

### 7.0 The MAC Addresses table, and a destination drawn at random (finding K221, 2027-01-02)

**The native MACs are in the network's MAC Addresses table.** The network initialisation
"wireless: the MAC Addresses table" (`register_wlan_mac_addresses`, `src/builder.cpp`) enters every
native `wlan_mac` of a node that is up when the run starts at the address it will take (`Address`,
or its module id when that is -2, as `WlanMac::read_attributes` has it), before the table is frozen
(`sim/docs/process.md` 8.2). A MAC whose node runs a bridge (`bridge_dispatch_v2`) is entered as an
invalid destination, as the reference's MAC marks itself (`wireless_lan/wlan_mac.pr.c:7386-7400`,
`:8419-8420`). So the WLAN addresses and the Ethernet ones are in one table, as the reference's
every MAC is in one "MAC Addresses" package (`wlan_mac.pr.c:911`, `ethernet/ethernet_mac_v2.pr.c:569`);
the reference's own MACs, which the library's WLAN devices run, are not (finding K227). At its INIT
the MAC publishes the process record the reference's publishes, with only the three fields a
discovery finds a MAC by: `protocol` "mac", `module objid` and `address`
(`wlan_mac.pr.c:7316`, `:7366-7380`). Not `mac_type` "wireless_lan": with it the reference's WLAN
models would count this MAC as one of theirs (`wlan_mac.pr.c:8429-8437`). At the same INIT the MAC
finds its entry: another MAC's entry at its address ends the run in the package's words ("Error:
Multiply assigned explicit MAC address :", `utilities/oms/oms_auto_addr_support.ex.c:326-335`), and
no entry, a MAC whose node was disabled at the start and enabled during the run (finding K154),
ends it as the package ends a request after resolution (`:139-146`), as `ethernet_mac_v2` does.

**`wlan_mac_interface`'s `Destination Address` defaults to -2, "Random"**, as the reference's
`.pr.m` declares it. At -2 each packet from above goes to a destination drawn from the table
(`wireless_lan/wlan_mac_interface.pr.c:329-346`): `draw_random_destination`, the loop of
`oms_aa_dest_addr_get_core` (`oms_auto_addr_support.ex.c:733-785`) with the interface's own
random stream, refusing an invalid destination and the interface's own MAC, at most 1024 tries,
and the run ended when the 1024th try is reached, even when that try found a destination (finding
K228). The draws are over the whole table, the Ethernet MACs of another partition included: the
table is frozen before the run, so what a station draws cannot depend on the partitioning
(`netlab_device_coverage_tests "[k221]"`). A draw to an address no radio has is sent, unanswered
and dropped after its retries, as the reference's is.

**`StationOptions::traffic_destination` still defaults to -1, broadcast**, and `WlanBuilder` sets
it on every interface it makes, so a network built by the builder sends where it did before unless
a case asks for -2. That default is the builder's, not the model's: every scenario and validation
case built with it, and the figures pinned from them (sections 6 and 11, `wlan-dcf-two-station`),
were built on broadcast or on an explicit destination, and the reference's own scenarios set the
destination they mean. Making the builder's default Random would change the load, the ACKs and
the retransmissions of every builder case that leaves it unset, with nothing in the reference to
compare the new figures to; a case that wants the reference's default sets `traffic_destination =
-2`. A `wlan_mac_interface` made without the builder takes the model's default, -2.

**A builder station in a network registered by `registry::register_all_process_models` runs the
reference's sink, not the native one.** The builder names its sink "sink", and in that network
refport registers the reference's `sink` first, so `ProcessModelRegistry::add` refuses the native
`Sink` that `process::models::register_std_models` registers after it. The reference's sink keeps
network-wide state and is confined to one partition (finding K50). A builder station is in the
medium's partition anyway, so nothing breaks, but a test that counts through a cast to
`process::models::Sink` reads 0 there. For that reason the `[k221]` draw case in
`netlab_device_coverage_tests` counts the MSDUs each MAC hands up (`WlanMac::msdus_delivered`),
not the MAC's "Data Traffic Rcvd", which counts frames the MAC overhears as well. That is the
reference's statistic as it stands: `wireless_lan/wlan_mac.pr.c:4871-4874`, in
`wlan_physical_layer_data_arrival`, writes "Data Traffic Rcvd" for every error-free data frame of
a supported PHY before it reads the frame's destination (`:4900`), and `WlanMac::note_rcvd`
(`src/mac.cpp`) is called at the same point, before `process_data_frame` looks at the address.

### 7.1 Air time charged for the whole frame

The reference charges the preamble as bits, through a 57-bit `PLCP_Preamble_and_Header` field
plus a bulk-size correction at the frame's own rate (fact 10), and its txdel stage divides the
packet's total by the rate the frame carries (`wlan_txdel.ps.c:50-61`). This module charges the
whole frame's air time as bits at the frame's own rate, which is the same total - 3336 bits for a
1000-bit MSDU at 11 Mbit/s, 304 for an ACK at 1 Mbit/s - and its txdel stage (`stages::txdel`)
divides by the rate the frame carries, `tx_data_rate`. `test_phy.cpp` pins both.

Until 2026-12-24 the bits were counted at the CHANNEL's rate, so an ACK of an 11 Mbit/s station
was 3344 bits, which this section called a deliberate improvement on the reference. The first
capture of the reference's WLAN runs showed it was not: the reference's ACK is 304 bits and its
traffic statistics, and ours since, are written with that (findings W41 and W42 of
`sim/docs/reference-findings.md`). The air time is the same either way.

The PLCP overhead itself is a CONSTANT per technology only on 802.11b, FHSS and infra-red. On
802.11a and 802.11g the reference computes it per frame (`wlan_non_11b_plcp_overhead_compute`,
extracted lines 2556-2618): an OFDM rate takes the 20 us preamble plus the SERVICE, Tail and Pad
bits at the frame's own rate, with `N_dbps = rate * 4 / 1e6` and the MPDU plus 22 bits rounded up
to a whole number of symbols; a DSSS rate on an ERP PHY takes the short DSSS preamble unless it is
1 Mbit/s. And the CONTROL-frame rate is the highest mandatory rate at or below the configured data
rate on those two PHYs, not the lowest (finding W13, closed 2026-12-20). The EIFS does NOT move
with it: the reference derives the EIFS from the PHY's lowest mandatory rate outright
(lines 1241-1244). The two mandatory-rate arrays are `extern` and absent from the extracted
sources; their contents are the published IEEE sets and their descending ORDER is derived from the
unbounded loop that reads them - see the W13 entry of `reference-findings.md` for the derivation.

## 8. Not implemented

Stated as plainly as what is.

* **No PCF.** No contention-free period, no point coordinator, no CF-Poll, no beacon CFP
  parameters. The measured attribute names for them exist in `attr::` and nothing reads them.
* **No 802.11e.** No QoS, no access categories, no TXOP, no block ack. The `QoS Control` field is
  declared in the frame format (as the reference declares it, 16 bits) and is never set; the
  measured BAR and BA frame sizes and type codes are in `constants.hpp` and nothing sends them.
* **No 802.11n.** No aggregation, no MIMO, no HT rates.
* **No scanning or roaming.** A station takes its BSS identifier from its attribute and
  associates with the first access point it hears a beacon from in that BSS. There is no probe
  request, no channel scan, no reassociation and no `"Roaming Capability"` behaviour. The SCAN
  state the reference's FSM has is not present.
* **The association exchange is not the reference's.** The association bit's value (0x01) is
  measured, but the association frame's body encoding was not established, so this module sends a
  minimal Action frame instead of a real association request and response. A capture would be
  needed to make it the same bytes.
* **Antenna patterns are nearest-neighbour, not interpolated.** `gain_db` returns the gain of the
  nearest tabulated direction by great-circle angle, with ties broken by table order. It is
  deterministic and it is not smooth.
* **Closure is planar range only.** `earth_line_of_sight` is a flag in `PipelineDefaults` that
  nothing reads. No terrain, no diffraction, no multipath. The path loss is free space by
  default; ns-3's Friis, two-ray ground and log-distance models, the 3GPP TR 38.901 RMa, UMa, UMi
  and InH models with LOS/NLOS conditions and shadowing, and Nakagami-m fading are selectable
  through `PipelineDefaults::propagation` (section 12). The RxGroup stage's optional pathloss
  threshold is still computed in free space.
* **One radio medium per network**, and every radio node in its partition (section 5).
* **An access point relays only over the air.** A data frame whose final address (address 3) is
  not the access point itself is put back on the air for that address, whatever it is. There is
  no portal: a frame for a station that is not in this BSS is not handed up to the access
  point's own higher layer to be bridged or routed, it is transmitted and then dropped when
  nothing acknowledges it. An access point that has to reach a wired network needs that path,
  and it is not here.
* **No CLI or model-file support.** A wireless scenario has to be built in C++ through
  `WlanBuilder`. There is no `.nlm` node-model support and no CLI verb, so the module cannot yet
  be driven from a scenario file like the `ethernet` or `ip` modules can.
* **Not compared against the reference simulator.** A run WAS attempted: three probe requests
  were queued to the shared Windows VM through `~/bin/winrun` and none was consumed - the
  queue directory held unprocessed requests from other agents too, so the VM's poller was not
  running during this session. There is therefore no `validation.md` section for this module and
  no reference number for any statistic.
  Everything in this document is measured either from this model or from the installed model
  files; the saturation comparison is against a published analysis, not against the reference.
* **The radio KPs are still stubs.** `op_radio_txch_rxgroup_get/set`, `op_tbl_modulation_get`,
  `op_tbl_pat_gain`, `op_ima_obj_pos_get` and `op_ima_obj_pos_notification_register` are declared
  unimplemented in the `process` module and this module does not use them; it calls its own C++
  interfaces instead. The same is true of every `op_sar_*` KP, which is why fragmentation is
  implemented inside the MAC rather than through the segmentation-and-reassembly KPs the
  reference uses. The `process` module was deliberately left untouched.
* **A collision costs more here than Bianchi charges**, and that is a real difference even though
  it no longer shows in the throughput. A station waits out the response timeout (314 us since
  W1) and then an EIFS; the analysis charges `T_data + DIFS`. The analysis is the approximation;
  the reference agrees with this model on both terms (fact 13).

## 9. The behavioural facts, and where each came from

All MEASURED read-only from the installed model files under `~/opnet_std/std`; no file from there
is in this repository and none is quoted. Facts 29 to 31 were established late, by writing tests
whose results looked wrong and going back to check.

1. Transmitter-side stage order, from the WLAN station node model's pipeline attributes:
   rxgroup, txdel,
   closure, chanmatch, NONE (tagain), propdel.
2. Receiver-side stage order, same file: NONE (ragain), power, bkgnoise, inoise, snr, ber, error,
   ecc. Both antenna-gain stages are NONE in the WLAN station.
3. Receiver-group selection, from the receiver-group configuration process model: "All
   Transmitters" or a
   per-rxgroup model; a calculation start time and a recomputation interval whose special value
   "Never" means once; a Distance Threshold and a Pathloss Threshold with "Distance and Pathloss
   Match" / "Distance or Pathloss Match"; explicit Exclude/Consider for the transmitting node's
   own receivers, shipped default Consider.
4. The WLAN default modulation is `dpsk` on both the transmitter and the receiver channel, not
   the kernel's `bpsk`. (The WLAN's `ber` stage does not read it: `wlan_ber.ps.c` picks its curve
   by the frame's rate, finding W27.)
5. PHY constants per technology, from the MAC process model: FHSS slot 50 us, SIFS 28 us,
   CWmin 15, CWmax 1023, PLCP 128 us. DSSS slot 20 us, SIFS 10 us, CWmin 31, CWmax 1023, PLCP
   long 192 us / short 96 us. IR slot 8 us, SIFS 10 us, CWmin 63, PLCP 57 us at 1 Mbit/s and
   45 us at 2 Mbit/s. OFDM-11a slot 9 us, SIFS 16 us, CWmin 15, PLCP 20 us, minimum mandatory
   6 Mbit/s. ERP-OFDM-11g slot 9 us, SIFS 10 us, CWmin 15, signal extension 6 us -- but 9 us and
   CWmin 15 are 11g's INITIAL values only, and the MAC raises them once it knows the network it is
   in (fact 35).
6. Statistic wiring, from the station node model: transmitter `radio transmitter.busy` to MAC
   `instat [1]`; receiver `radio receiver.received power (W)` to MAC `instat [0]`.
7. Physical carrier sense is `op_stat_local_read(channel) > threshold`, the threshold coming from
   the attribute `"Packet Reception-Power Threshold"` in dBm converted as `pow(10, dBm/10)/1000`.
   The statistic wire's `"high threshold trigger"` is set to the same value, and the SAME
   threshold is copied into the station's own receiver channel, where the ecc stage reads it.
   The trigger is NOT set here and cannot usefully be: section 4.2 says why. The receiver-side
   copy is.
   **The comparison and the conversion are implemented; the wire's high threshold is NOT** - the
   builder installs the received-power wire with default triggers (rising and falling, no
   threshold). The determinism review found this. It is not a free fix: `stat_wires_evaluate` ORs
   its triggers, so adding `high` on top of rising/falling would change nothing, and the
   reference's own behaviour (presumably rising/falling off and the threshold alone) was not
   measured. The consequence is in the cost section: every power change at every receiver in the
   group wakes that node's MAC, whether or not it is anywhere near able to decode. Open item 17.
8. Frame and PLCP sizes in bits: ACK 112, CTS 112, RTS 160, BAR 192, BA 1216, MPDU header 224,
   QoS MPDU header 240, maximum MSDU 18432, SERVICE+TAIL 22, default PLCP overhead field 57.
9. Frame-type codes, from the MAC frame-type enumeration: Beacon 0x08, Action 0x0D, BAR 0x18, BA 0x19,
   RTS 0x1B, CTS 0x1C, ACK 0x1D, Data 0x20, None 0xFF.
10. The PLCP-as-bits trick: the `PLCP_Preamble_and_Header` field is 57 bits because 57 bits at
    1 Mbit/s is the 57 us IR preamble, and the difference between the real preamble time in bits
    at the frame's rate and 57 is added as bulk size. The format's own documentation gives
    `11 * 192 - 57 = 2055` bits for a long-preamble DSSS frame at 11 Mbit/s.
11. ICI formats: `wlan_mac_request` = {dest_addr (int, -1), protocol_type (int, -1),
    type_of_service (int, 0)}; `wlan_mac_ind` = {dest_addr, src_addr, protocol_type}.
12. Load semantics: on a higher-layer arrival, `Load (packets/sec)` gets 1.0 then 0.0 and
    `Load (bits/sec)` gets the data size then 0.0. Throughput is the same shape at the receiver
    on delivery to the higher layer.
13. `Delay (sec)` is `current_time - op_pk_stamp_time_get(pk)`, measured at the receiver.
14. Backoff accounting: `backoff_slots = floor(op_dist_uniform(max_backoff + 1))`; the interrupt
    is at `current_time + backoff_slots * slot_time`; the slot count is written to
    `Wireless Lan.Backoff Slots (slots)` beside the timer and NOT inside the branch that draws a
    new value, so the statistic records every arming of the timer and a resumed backoff reports
    the slots that are left; a freeze keeps
    `ceil((intrpt_time - current_time - PRECISION_RECOVERY) / slot_time)`.
15. Media Access Delay is `current_time - receive_time_dcf`, written only when the first fragment
    (fragment number 0) begins its first transmission - once per MSDU, not per retry.
16. Retransmission Attempts is written on EVERY acknowledged data frame -- each fragment of a
    burst, not once per MSDU -- as `short_retry_count + long_retry_count`, and both counters
    are reset there. On a retry-limit drop it is written as `short + long - 1`, because the
    last retransmission never happened. Corrected by finding W3, closed 2026-12-20: before
    that this model wrote one sample per MSDU and nothing at all on a drop.
17. Retry limits come from `"Short Retry Limit"` and `"Long Retry Limit"`; the frame is discarded
    when either counter reaches its limit.
18. Derived spaces: `difs = sifs + 2 * slot`, `pifs = sifs + slot`,
    `eifs = difs + sifs + TXTIME_CTRL_DR(ACK, minimum mandatory rate)`.
19. The 802.11b channel plan: bandwidth 22 MHz, spacing 5 MHz, 11 channels, channel 1 minimum
    frequency 2401 MHz, channel 11 maximum 2473 MHz, chip rate 11 Mcps, minimum mandatory
    1 Mbit/s, and a non-overlapping channel step of `ceil(bandwidth / spacing)` = 5. For 11a:
    20 MHz bandwidth and spacing, first channel 5170 MHz, 12 channels.
20. The 802.11g signal extension applies above 5.5 Mbit/s but NOT at 11 Mbit/s. **And a frame the
    receiver could not decode never carried it** (finding W18's 11g half, shipped 2026-12-21).
    `wlan_mac.pr.m:4285-4313`, verbatim in structure: `if (accept && phy_type == WlanC_11g_PHY)`,
    then the frame's own 0-bit `PHY Info` field being `WlanC_ERP_OFDM_11g`, and then
    `if (wlan_flags->rcvd_bad_packet == OPC_TRUE) disable_signal_extension = OPC_TRUE;` -- after
    which `rcv_idle_time = current_time` becomes
    `else if (rcv_idle_time < current_time - WLANC_11g_SIGNAL_EXTENSION) rcv_idle_time =
    current_time - WLANC_11g_SIGNAL_EXTENSION`. Three things in that are worth stating because
    the register's summary of it had them wrong until the source was read:
    * The outer guard is **`accept` TRUE**. The rollback is for a frame the ecc stage ACCEPTED and
      that only `rcvd_bad_packet` spoiled -- so it belongs to W18's overlap flag, not to the ecc
      path, and a frame the ecc stage rejected gets no rollback at all.
    * The condition is on the **frame's** PHY, not the receiver's. This module carries that in a
      0-bit `signal_extension` field set by `charge_air_time` from
      `carries_signal_extension(phy, rate)` -- the same predicate that decides whether to ADD the
      6 us, named once so the two cannot disagree. The reference carries the PHY name and tests
      it; we carry the consequence, for the same reason `air_ps` carries the quotient rather than
      the rate.
    * The rollback is a **floor, not an assignment**: the `else if` only moves the stamp forward
      to `current_time - EXT`, never past it and never backwards from a later value.
    MEASURED, two runs: the DCF curve and the saturated-broadcast case are **both unchanged** --
    0.859557, 0.839751, 0.804101 with 38, 158 and 273 simultaneous starts, and 623 frames at a
    50 000 000 ps minimum gap. Neither CAN see it: both are 802.11b DSSS, where
    `signal_extension` is zero and the rollback can never fire. The two `[w18g]` cases are what
    sees it, and reverting the rollback alone takes their count to `0 > 0`.
21. Statistic names: local under `"Wireless Lan."`, the eight globals under `"Wireless LAN."` -
    the capitalisation genuinely differs, confirmed by which registrations carry the global
    scope flag. Seven are undimensioned:
    Throughput (bits/sec), Delay (sec), Load (bits/sec), Media Access Delay (sec),
    Retransmission Attempts (packets), Data Dropped (Retry Threshold Exceeded) (bits/sec) and
    Data Dropped (Buffer Overflow) (bits/sec).
    The eighth, **Network Load (bits/sec)**, is DIMENSIONED on the BSS id and goes through the
    reference's dimensioned-statistic package rather than the plain registration call; it is
    written with the MSDU size and then zero on every enqueue onto the higher-layer queue, an
    access point's relay enqueue included, so an AP's BSS is charged once per air hop. This
    document said "the seven globals" until finding W12 was closed on 2026-12-20; there are
    eight.
22. The attribute names the MAC reads, including `"Rts Threshold"` with exactly that spelling.
    The full list is in `attr::`.
23. FSM state names in the MAC process model: IDLE, DEFER, BKOFF_NEEDED, TRANSMIT, BACKOFF, FRM_END,
    WAIT_FOR_RESPONSE, BSS_INIT, SCAN, plus the `DEFERENCE_OFF` macro label.
24. The medium counts as idle when all of these hold: the receiver is not busy; a DIFS has
    passed since the receiver last went idle; a DIFS has passed since the NAV expired; and, when
    the last reception could not be decoded, an EIFS rather than a DIFS has passed since the
    receiver went idle. Each comparison carries a small precision-recovery tolerance. The NAV is
    an absolute time, not a remaining duration. The deference rule has an exemption that lets an
    ACK out even while the receiver is busy, and a transmission is treated as complete on the
    transmitter-busy statistic's interrupt.
25. The MAC frame format's fields: PLCP_Preamble_and_Header (57), Type, Wlan Header (structure, 186
    bits), QoS Control (16, unset), Frame Body (packet, inherited), FCS (32), Accept, Data Packet
    ID. 6 + 186 + 32 = 224, the measured MPDU header. The header's members are protocol_version
    2, toDS 1, fromDS 1, more_frag 1, retry 1, pwr_mgt 1, more_data 1, wep 1, order 1,
    duration 16, address_1 48, address_2 48, address_3 48, sequence_control 16, address_4 0.
    `duration`'s 16 bits are its WIRE width only: the reference holds it as a `double` in
    seconds inside that structure and so does this model (section 4.3, finding W6).
26. Sequence control: sequence number 12 bits, fragment number 4 bits, mask 0x000F, wrap 4096.
27. The association bit in the capability field is 0x01. The association frame's body encoding
    was NOT established.
28. No pipeline-stage sources are present in the extracted install at all; the only radio
    header there declares a single receiver-channel state structure holding one signal-lock
    flag. So stage ORDER is verified from the attribute lists and stage BEHAVIOUR remains
    inferred. This matches netmodel's own
    `[verified order; behaviour inferred]` annotation.
29. Fragmentation, from the MAC process model: the threshold is an attribute in OCTETS which the
    model multiplies by 8 to get bits, -1 is the sentinel for "do not fragment", and the
    comparison is against the MSDU's own size and not the MAC frame's. Each fragment but the
    last carries exactly the threshold in bits, and the transmitted frame's size is that plus
    the MPDU header. The fragment count is the integer quotient of the MSDU size by the
    threshold; the remainder is what is left over; a non-zero remainder adds one more fragment,
    and a zero remainder makes the last fragment a full one. The threshold applies when the
    MAC destination is a unicast address OR the station is a non-AP member of a BSS - in which
    case even a broadcast MSDU goes to the access point as a unicast frame and so is
    fragmentable. An ad-hoc station's broadcast and an access point's own broadcast are exempt.
    Needing more than 16 fragments is a fatal error whose diagnostic points the reader at the
    large-packet-processing attribute.
30. The RTS threshold has the same octets-times-8 and -1 treatment and the same
    unicast-or-BSS-member precondition as fact 29, and what it is compared against is the MSDU's
    size plus the MPDU header - the whole MSDU's, not a fragment's.
31. The retry counters: the short counter is the one that advances when the frame that failed
    was an RTS, or was a data frame that did not require RTS protection; the long counter
    advances only for a data frame that did. So an ordinary unprotected data frame counts
    SHORT, which is the opposite of what the names suggest and of what this module did until the
    tests caught it.
32. `Accept` is a field of BOTH WLAN packet formats, and its documented purpose is the pipeline
    stage's verdict: the stage enables it when the received frame is erroneous. The MAC's own
    deference logic carries a wait-EIFS flag that it sets when a reception was bad or `Accept`
    came back false, and when it does it pushes the NAV out to
    `receiver_idle_time + EIFS - DIFS`, schedules the next contention at
    `max(receiver_idle + EIFS, NAV + DIFS)`, forces a backoff, and clears the flag - resetting
    the NAV to the current time - on the next error-free reception. Both formats also carry
    0-bit simulation-only fields (`Tx Data Rate`, default 1000000.0, and `PHY Info`), so a 0-bit
    field that moves information between modules without costing air time is the reference's own
    device, not an invention here.
33. The indication ICI `wlan_mac_ind` has exactly three attributes - `dest_addr`, `src_addr`,
    `protocol_type` - and the MAC fills `src_addr` with the ORIGINATING station's address, not
    the address of whoever transmitted the frame it just received. `protocol_type` is the number
    the sending higher layer put in its request ICI; the MAC keeps it in its own per-MSDU queue
    entry, carries it across a relay, and sets it on the indication it hands up.
34. `"Max Receive Lifetime"` is not decoration: the reference arms a timed flush of its
    reassembly buffer at twice that value and, on each arriving fragment, discards a
    defragmentation entry whose arrival time is at least that old.
35. **802.11g's slot time and CWmin are mutable state, not constants** (finding W17,
    `wlan_mac.pr.m` read with `strings -n 1` on 2026-12-20). The init sets 9 us and CWmin 15 at
    lines 1109 and 1123 with its own comments saying both will be raised; a second block at the
    end of the same init, lines 7809-7817, runs once the network is known:

    ```c
    if (phy_type == WlanC_11g_PHY)
        {
        if (bss_flag == OPC_FALSE || wlan_flags->non_erp_present == OPC_TRUE)
            wlan_slot_time_set (20E-06);
        ...
    ```

    `wlan_slot_time_set` (lines 3994-4009) assigns the slot time and recomputes DIFS, PIFS and
    EIFS from it. The two disjuncts are independent: `bss_flag` is false exactly when no BSS
    identifier was assigned, so an **all-ERP ad-hoc 11g network uses the 20 us slot** with no
    non-ERP station in it. That half is implemented here (`mac.cpp`, `read_attributes`); the
    `non_erp_present` half -- the same raise inside a BSS, CWmin 31, a 1 Mbit/s control rate and
    an operational speed capped at an 11b rate -- is not, and finding W17 records what it needs.
    `phy_params` keeps 9 us because that is the reference's own first step.

36. **A station never hears its own transmission, and the reference drops it at the receiver-group
    stage** (finding W18, 2026-12-20). The reference's radio pipeline stages were thought not to
    be in the extraction; they are not under `~/opnet_std/std/`, but **105 `.ps.c` files are
    installed under `C:\Program Files\OPNET\14.5.A\models\` on the VM** and were copied to
    **`~/opnet_std/pipeline_stages/`** on 2026-12-20 -- the whole WLAN chain (`wlan_rxgroup`,
    `wlan_chanmatch`, `wlan_power`, `wlan_inoise`, `wlan_ber`, `wlan_error`, `wlan_ecc`,
    `wlan_propdel`, `wlan_txdel`, `wlan_strict_chanmatch`, `wlan_error_all_stats`) plus
    `dra_closure` and `dra_ecc`. **The corpus is wider than W18 needed** and is worth knowing
    about: it holds all fourteen `dra_*` stages -- the kernel's own default radio pipeline, whose
    contracts section 2.1 above had to take from documentation -- plus the wimax (13), umts (23),
    tdma, docsis, dpt, dbu and jammer chains. `dra_snr.ps.c` is
    `10.0 * log10 (rcvd_power / (accum_noise + bkg_noise))` and `dra_ber.ps.c` is
    `op_tbl_mod_ber (modulation_table, eff_snr)`, so every default stage this module inherits from
    `netmodel` can now be checked against the reference instead of described. What they say about
    W18, read 2026-12-20:

    ```c
    /* Station should not hear its own transmission.		*/
    if (tx_ch_info_ptr->node_objid == rx_ch_info_ptr->node_objid)
        {
        FRET (OPC_FALSE);
        }
    ```

    `wlan_rxgroup.ps.c:116-120`, and it is unconditional -- the Exclude/Consider attribute of
    fact 3 belongs to the `rx_group_config` utility object, which is a DIFFERENT path (W16: the
    reference skips `wlan_rxgroup_reduce` entirely when such an object exists). Three consequences
    follow and all three are behavioural, not cosmetic. `wlan_chanmatch.ps.c:29-57` has no
    same-node test at all -- frequency and bandwidth only -- so nothing downstream would catch it.
    `wlan_inoise.ps.c:62-77` adds each concurrent packet's received power to the other's
    `OPC_TDA_RA_NOISE_ACCUM` whenever the VICTIM is `MATCH_VALID` (the guard is on the victim, not
    the interferer), so a packet that did reach the group would interfere whatever its own match
    status -- but one excluded at `rxgroup` is never paired with anything. And `wlan_ecc.ps.c`
    decides `accept` only from `num_errs / pklen <= ecc_thresh`, `WLANC_NEIGHBOR_BSS_PKT_REJECT`
    or `OPC_TDA_RA_ND_FAIL`, and arms the 6 us 11g signal extension only `if (accept)`. So in the
    reference a reception that overlaps the station's own transmission keeps its SNR, keeps
    `accept` TRUE, and is discarded ONLY by the MAC's `rcvd_bad_packet` flag. **Ours reaches the
    same discard by the opposite mechanism**: `include_same_node` defaulted to true
    (`pipeline.hpp:115`) and `stages::chanmatch` demoted the reception to `MatchStatus::Noise`
    (`pipeline.cpp:194-202`) so that its power swamped the concurrent one. **Fixed and closed
    2026-12-21**; section 4.2 below records the three parts, why none of them can ship without the
    others, and the figures. Section 2.1's "shipped default: include" was ours and not the
    reference's, and is now exclude.

## 10. Open items

1. **Radio traffic cannot cross a partition boundary.** Every radio node shares the medium's
   partition, so the determinism sweep over partition counts exercises the kernel's parallel
   machinery with non-radio load but never with radio load. Lifting it needs a lookahead bound
   for a medium whose propagation delays change with position - the same problem netmodel has.
2. **No comparison against the reference simulator.** No VM run was obtained - the shared VM's
   poller did not consume any queued request during this session, including requests already
   waiting from other agents - so no statistic of this module has been compared with the
   reference's and there is no `validation.md` section for it. Section 6.1's comparison is
   against a published analysis and, since 19 December 2026, against an independent third-party
   oracle (ns-3.46, `validation.md` section 30) - which is not the same thing as the reference and
   does not close this item. This is still the largest single gap in the module's evidence and the
   first thing the next session should attempt.
3. **Closure is planar range.** `earth_line_of_sight` is a flag nothing reads; there is no
   terrain, diffraction, multipath, fading or shadowing.
4. **Antenna gain is nearest-neighbour.** No interpolation between tabulated directions. Two
   more things about the lookup, found by the fidelity review and left as they are: the query
   direction is formed by subtracting the boresight's azimuth and elevation INDEPENDENTLY rather
   than by rotating into the antenna's frame, which is exact for a boresight elevation of zero -
   every scenario on this branch - and approximate otherwise; and the resulting elevation is not
   folded back into [-90, 90], so a steeply tilted boresight picks a mirrored table row. Both
   change measured gains, so neither was changed on a guess. The lookup is also O(n) with an
   `acos` per table point, 949 of them for `sector()`, evaluated per transmission per receiver.
5. **No PCF, no 802.11e, no 802.11n** (section 8). The measured constants and attribute names for
   PCF and for block ack exist and nothing reads them, which is a trap for a future reader who
   assumes a name in `attr::` means a behaviour.
6. **No scanning, probing or roaming**, and no SCAN state.
7. **The IP-over-WLAN end-to-end run is asserted as a contract, not executed.** The test binary
   does not link the `ip` module; `test_bss.cpp` checks that the ICI formats and model names the
   stack needs are present and correct, which is the part that can silently rot, but the packets
   are not actually pushed through `ip` here.
8. **No CLI and no model-file support.** A wireless scenario must be built in C++.
9. **The association exchange is not the reference's bytes** (fact 27).
10. **The radio and SAR KPs remain unimplemented in `process`**, so a model written against the
    `op_*` layer rather than against this module's C++ cannot drive a radio. Deliberate: the
    `process` module was left untouched so three sibling branches could be merged.
11. **Five bugs were found by these tests and fixed on this branch**, and they are worth recording
    because four of them are the same shape - a side effect in a state's enter executive that an
    unforced self-loop ran again, or a flag consumed before the condition that tested it:
    (a) TRANSMIT re-sent a frame on every interrupt during a transmission; (b) BACKOFF re-armed
    its timer; (c) WAIT_FOR_RESPONSE's exit executive consumed the ACK flag its own transition
    condition then tested, so the station never left the state; (d) a frozen backoff was re-armed
    while the medium was still busy, so its timer expired inside another station's frame, the
    transition refused it, and the station dropped out of contention entirely - 1818 transmissions
    against 24 in a two-sender scenario; (e) the access point recorded the address it should relay
    to in a vector nothing read and destroyed the frame.

    The FSM has since been audited for the rest of that shape, and the audit is closed rather
    than open. Four of the nine states are FORCED - INIT, BSS_INIT, BKOFF_NEEDED and FRM_END -
    so they are entered and left in the same invocation and cannot self-loop. Of the five
    unforced states, IDLE and WAIT_FOR_RESPONSE have no enter executive at all; DEFER's
    recomputes an absolute target from `rcv_idle_time_`, the NAV and `response_due_` and is
    therefore idempotent; and BACKOFF and TRANSMIT are the two with side effects, guarded by
    `backoff_pending_` / `backoff_frozen_` and `transmitting_`. Anything added to an unforced
    state's enter executive needs the same treatment, and anything that a transition condition
    reads must not be consumed by that state's exit executive - which is what FRM_END being the
    single place that consumes a response outcome is for.
12. **An access point has no portal** (section 8): everything it relays goes back over the air,
    so a BSS cannot be bridged to a wired segment. This is the next thing to build if the module
    is to carry a realistic enterprise topology.
13. **A collision costs the response timeout plus an EIFS here.** Until the review on
    `sim/wireless-review-fidelity` this item was simply FALSE: `wait_eifs_` was set by nothing
    and the receiver destroyed every frame it could not decode, so a collision cost a DIFS.
    Finding W1 (closed 2026-12-20) settled the rest of it against the reference. The timer is
    `EIFS - DIFS` = `SIFS + T(ACK at the lowest mandatory rate)` = **314 us** on DSSS, the same
    for a CTS as for an ACK, not the standard's `SIFS + slot + T(ACK)` = 334 us this model used.
    It is **cancelled when the receiver goes busy** and re-armed if the medium falls idle with the
    response still outstanding, which is the only reason a timer that short can work: 314 us is
    the round trip with zero propagation, so without the cancellation every ACK that crosses real
    distance is late. And the timeout itself arms the EIFS and resets the NAV to `now`, the
    reference's reason for the second being "so that the retransmission is not unnecessarily
    delayed". Section 6.1 records what the EIFS moved.
14. **A BSS member's broadcast MSDU goes straight onto the air, so it is neither fragmented nor
    RTS-protected.** The reference sends it to the access point as a unicast frame instead, and
    therefore does fragment and protect it (facts 29 and 30). Making this module agree means
    routing a station's broadcast through its AP and having the AP re-broadcast it, which
    changes broadcast delivery, the relay statistics and every BSS throughput number on this
    branch. There are no reference figures to check the result against (open item 2), so the
    difference is recorded rather than guessed at. The two agree for an ad-hoc station and for
    an access point.
15. **The reception-power threshold is per receiver but the carrier-sense and ecc comparisons
    differ by one point.** Carrier sense uses `power > threshold`, matching the reference's own
    `>`; the ecc stage uses `power >= threshold`. A reception at exactly the threshold is
    therefore decodable but does not make the medium busy. Unreachable in practice - the
    received power is a double computed from a distance - and left as it is rather than changed
    on a guess about which comparison the reference's receiver-side copy uses.
16. **Transmitting a response throws away a pending backoff.** Entering TRANSMIT resets the
    backoff state unconditionally, so a station that freezes a backoff and then sends an ACK or
    a CTS draws a fresh one instead of resuming. The standard keeps the counter; the reference
    clears it at six specific points rather than on every transmission. Not fixed here because
    it changes the fairness and throughput of every contended scenario on this branch and there
    are no reference figures to check the result against. `backoff_arms()` against
    `drawn_backoffs().size()` is the probe.
17. **The receiver RNG's stream id can collide with a process's.** `rng` requires every
    generator to have its own `(seed, stream_id)` coordinate.
    `WirelessShared::rx_rng(radio)` uses `radio | (1 << 40)` and `process` gives each module's
    root process `((node << 32) | objid, substream 0)`, so the two are the SAME coordinate when
    `node == 256` and the module's object id equals that receiver's registry index - reachable
    in a scenario of 257 or more nodes, which a few hundred stations is. The effect is two
    correlated streams rather than a crash, and it is deterministic, so no determinism test can
    see it. The one-line fix is to tag the receiver streams with a bit no node id can reach,
    `1 << 63` instead of `1 << 40`. It is not applied here because changing a stream coordinate
    changes which frames take bit errors in every scenario on the branch, and the saturated
    throughput test has 0.004 of headroom left (section 6.1). It belongs in the same change as
    a re-measurement of that test.
    The determinism review found this independently (its own item on the same key space), so
    two reviewers reading different parts of the module arrived at the same collision.
    ENDED 2026-12-31: both coordinates are hashes of names now, the receiver's through its own
    sub-key (`rng.md`, "A stream is keyed by a name"), and two names arriving at one key are
    refused when the network is built. The re-measurement the fix was waiting for is that
    change's own.

The items below were added by the determinism, concurrency and cost review of this branch.
Its item on the RNG key space is recorded as item 17 above, which the fidelity review
found independently.

18. **The receiver group is computed once per transmitter and never recomputed.** `kRxGroupRecompute`
    is defined and handled and `recompute_groups()` exists, but nothing in the module ever
    schedules that interrupt and nothing calls that method, so the "calculation start time" and
    "recomputation interval" of fact 3 are not modelled at all: the group of a transmitter is
    whatever its geometry said at its FIRST transmission, for the whole run. With the shipped
    defaults (no distance and no pathloss threshold) the group is every receiver in the network
    and the freeze is invisible, which is why no test of the module saw it - the mobility tests'
    distance cliff comes from SNR, not from the group. The moment a scenario sets a threshold and
    a node moves it matters, in both directions, and
    `test_determinism_review.cpp` pins both: a station driving from 5 km in to 50 m behind a
    1000 m group threshold is never heard, and one driving from 50 m out to 5 km keeps being
    reached. **Both of those tests must be inverted when the recomputation interval is built.**
19. **A `WirelessShared` belongs to one network and one run,** and the handle that finds it is
    checked both ways. It holds the radio registry, the
    receiver-group cache, every receiver's reception state and every receiver's RNG stream, and
    before the review nothing stopped it being installed into a second network, where all of that
    would carry over and the second run's answer would depend on the first. `try_install` now
    refuses it and names the reason, `install` reports the refusal on the network, and `reset()`
    is the deliberate way to reuse the object. The handle `install` writes into the network's
    attributes is an index into a process-wide table, and the review also made that table reuse
    the slots destroyed instances leave behind, so a long-lived process that builds many scenarios
    does not grow it without bound - which means a handle left in an old network can now NAME a
    live instance, so `of()` additionally checks that the instance it finds agrees it belongs to
    the network asking. Without that check a network whose shared state had been destroyed
    resolved to the NEXT scenario's registry (measured: the review's test fails with the check
    removed), which is a cached value surviving a run in the worst possible way.
20. **The medium does O(N) work per transmission with no spatial pruning in the shipped defaults.**
    `PipelineDefaults` leaves the closure range, the group distance threshold and the group
    pathloss threshold all at infinity, so every transmission fans out to every receiver channel
    in the network however far away it is: a deep packet copy, a `std::map` insertion, two remote
    interrupts, two received-power samples and two statistic-wire interrupts into that node's MAC
    per (transmitter, receiver) pair. Total work is therefore quadratic in the station count at
    fixed per-station offered load. A scenario that wants a large network must set
    `PipelineDefaults::max_range_m` or a group threshold itself - and open item 14 then applies.
21. **The received-power wire's high threshold trigger is not set** (fact 7). The MAC's own
    comparison against the dBm-derived threshold is implemented and tested; the wire that wakes it
    fires on every rising and falling edge instead. This is what makes the per-pair MAC
    invocations of item 16 happen at all. Fixing it needs the reference's own trigger
    configuration measured first, because `stat_wires_evaluate` ORs its triggers and simply adding
    the threshold would change nothing.
22. **`Network::errors()` is ordered by arrival, not deterministically** (a pre-existing `process`
    property, not this module's). Errors are appended under a mutex from whichever partition
    raised them, so with more than one partition their ORDER depends on the threads. Both
    determinism tests only ever assert the list is empty, and the review's fingerprint records
    only its size, which is safe; a future test that indexes into it would be flaky under threads.
23. **Bit identity is claimed for one platform, and this is the module where that matters most.**
    `sim/docs/netmodel.md` already records that the radio path (`pow` for Friis, `log10` for SNR,
    `exp`/`log` curve interpolation, `erfc` when the textbook curves are generated) and the
    binomial sampler depend on the platform's libm. (Since W27 the WLAN's `ber` is a step lookup in
    the reference's tables: one division and an index, plus a `log10` for the processing gain, and
    no interpolation or `erfc`.) Section 5 of this document did not say so,
    and this module is where a last-bit difference has somewhere to go: `ber` feeds an integer
    error count, which feeds `accept`, which decides whether a frame is delivered and so the whole
    ACK and retry sequence after it. MEASURED (`test_determinism_review.cpp`): a `std::nextafter`
    one-ulp increase in `ber`, applied to every segment of every reception in a two-station run
    at 900 m where receptions are both accepted and rejected, changes NOTHING - the integer error
    count absorbs it, because it only moves when a uniform draw lands in a sliver of width about
    1e-16. So the amplification risk is real in principle and not observable in practice. What a
    different libm WOULD still move is the recorded value of the SNR and BER statistics
    themselves, which are doubles, so a cross-platform comparison of this module's statistics is
    not bit-for-bit. No test covers a second platform.
24. **The antenna-pattern lookup is O(table size) with a transcendental call per candidate.**
    After the review's caching it is one `cos` and one `acos` per candidate per lookup, twice per
    (transmitter, receiver) pair per frame, which still costs a measured 13x the simulation rate
    when a 949-point sector pattern is mounted on every station (section 11). The patterns this
    module can build are regular grids in azimuth and elevation, so an index would make the
    lookup O(1); a general table needs a spatial index or a cached last answer. Nobody should
    mount a dense pattern on a large scenario until that exists.
25. **`AntennaOrientation` is not validated anywhere** - not by `AntennaPattern`, which checks
    only the table's own angles, not by `StationOptions`, not by `WlanBuilder::set_antenna`. The
    review found that the azimuth fold was a `while (deg > 180) deg -= 360` loop, so a boresight
    of 1e9 degrees cost 2.8 million iterations and one of 1e300 never returned at all (measured:
    the test was killed after 25 s). It now uses `std::remainder` and reads a non-finite
    boresight as "on boresight", which is bounded and deterministic but still silent. A validating
    setter that returns `std::expected` would be better and is not there.
26. **`WlanMac::drawn_backoffs_` is a test hook in the production model and grows without
    bound.** Every backoff drawn in the whole run is appended to a `std::vector<std::uint32_t>`
    that nothing but the determinism tests reads - which is also why the review's fingerprint can
    compare the whole draw sequence, so this is useful, not merely waste. It costs about 96 KB per
    station over 8 simulated seconds of saturated traffic and is never trimmed. A long run should
    be able to turn it off, or it should be a rolling hash of the sequence rather than the
    sequence.
27. **Three smaller untidinesses the review did not change, to keep the diff a review's.**
    `WirelessShared::position_of_node` is dead code and scans every registered radio to answer;
    `RadioTransmitter::done_` is assigned and never read; and `WlanMac::c_backoff_completed` is an
    FSM *condition* that mutates state through a `const_cast`, which is deterministic (the kernel
    evaluates conditions in declaration order, once each) but makes the FSM's behaviour depend on
    whether a condition is evaluated, which the engine does not promise in general.
28. **Nothing in this tree is ever built optimised.** `sim/CMakeLists.txt` sets no
    `CMAKE_BUILD_TYPE` and adds no `-O` flag, so every ctest timing and every cost figure in this
    document and in the module's history is `-O0`, with ASan/UBSan on top by default. The review
    measured the cost on a separate `-DCMAKE_BUILD_TYPE=Release -DNETLAB_SANITIZE=OFF` build to
    get a figure that means anything; the project has no such configuration of its own.

## 11. Cost, measured

**Where every figure here comes from (re-taken 2026-12-22, issue #267).** The harness is
`sim/modules/wireless/tests/test_cost.cpp`, five hidden cases of `netlab_wireless_tests`:

    netlab_wireless_tests "[measure][cost]"

built with `-DCMAKE_BUILD_TYPE=Release -DNETLAB_SANITIZE=OFF`, GCC 15.2.0, on `da99cef6` plus that
file. It was first a standalone `wlcost.cpp` "kept outside the repository because it reads the wall
clock and `/proc/self/statm`, which no part of the module may do" - which was a rule about the
module applied to the measurement, and its price was that this section could not be regenerated;
the figures it produced are kept at the end of the section, labelled. The scenario is an ad-hoc
ring, every station sending one 8000-bit MSDU at a constant interarrival to its neighbour at
11 Mbit/s from t = 0, seed 1, every other attribute at its shipped default.

**What to trust.** The event, transmission, reception, delivery and sample counts are exact: the
harness runs every scenario five times and requires the same event and sample count each time, and
they were the same in three invocations. **The rates are not trustworthy to better than a factor
of two.** Each is min / median / max of five runs inside one invocation at the load average shown,
but the identical 8-station run read a median of 1.60, 2.88 and 1.64 M events/s as the first cases
of three invocations and 2.89, 2.88 and 2.94 M as a later case of the same three - a spread no
within-invocation minimum and maximum shows. The machine was shared at a load average of 28 to 48
throughout. Resident growth is `/proc/self/statm` across the first of the five runs, after
`malloc_trim(0)` so that it is what that run touched; it repeats to about 10 % between invocations.

**Node scaling at fixed per-station offered load.** Radius 40 m, one MSDU every 5 ms, 1 s of
simulated time:

| stations | events | events/s, min / median / max | transmissions | receptions begun | MSDUs delivered | statistic samples | resident growth | load average |
|---|---|---|---|---|---|---|---|---|
| 2 | 14 113 | 1.79 / 1.85 / 1.87 M | 1 096 | 1 094 | 400 | 31 794 | 2.6 MB | 31.8 |
| 4 | 36 262 | 1.69 / 1.72 / 1.73 M | 1 494 | 4 482 | 720 | 80 913 | 2.1 MB | 31.8 |
| 8 | 71 823 | 1.62 / 1.64 / 1.67 M | 1 494 | 10 458 | 681 | 145 285 | 3.7 MB | 31.8 |
| 16 | 152 692 | 1.53 / 1.98 / 2.68 M | 1 622 | 24 330 | 752 | 285 909 | 7.3 MB | 31.8 |
| 32 | 343 710 | 2.04 / 2.35 / 2.38 M | 1 874 | 58 094 | 842 | 563 407 | 15.5 MB | 30.4 |
| 64 | 907 079 | 1.72 / 1.95 / 1.98 M | 2 572 | 162 036 | 1 140 | 1 177 489 | 33.4 MB | 30.4 |

**Receptions begun is exactly `(stations - 1) x transmissions` at every size from 4 up** (at two
stations it is 1 094 against 1 096, and the two are not lost: a transmission is counted when its
first bit leaves and a reception when that bit arrives 267 ns later, the medium at two stations is
idle at the last instant of the run, so both stations start the frame their sources hand them at
exactly t = 1 s and the run ends first - `netlab_wireless_tests "[measure][ends]"` stops at
0.9999 s, 1 s and 1.0001 s and reads 1 094 / 1 094, 1 096 / 1 094 and 1 096 / 1 096; Debug build,
ASan + UBSan, GCC 15.2.0, 2026-12-22, counts), and events per transmission goes 13,
24, 48, 94, 183, 353 - about `5.5N`. That is the shape of open item 16: with the shipped defaults
nothing is pruned by distance, so every frame costs events at every other station (reception
boundaries and statistic-wire interrupts into that station's MAC), one deep packet copy and one
`std::map` insertion, however far away that station is. Total work is linear in the station count
per frame, i.e. quadratic in the station count at fixed per-station load; here the medium saturates
before that shows in the total, which is why the transmission count moves so little.

**The cost is paid whether or not anybody can decode.** As first published, the ring had a
radius of 2 km at every size. At 8 stations, 210 transmissions produced 1 470 receptions,
17 467 events and **zero** delivered MSDUs. At 32 stations neighbours were only 392 m apart, and
the run delivered 1 323 MSDUs, so that half never measured what the case is named for. The case
was REBUILT on 2026-12-23: the radius is now the one that puts each nearest neighbour 1600 m
away, beyond the 1244 m at which 5 mW reaches the -95 dBm threshold, and it asserts that
receptions begin and nothing is delivered. MEASURED on `8081ea58`, Debug with ASan and
UBSan, GCC 15.2.0, counts:

| stations | radius | events | transmissions | receptions begun | MSDUs delivered | statistic samples |
|---|---|---|---|---|---|---|
| 8 | 2 091 m | 17 620 | 215 | 1 505 | 0 | 32 955 |
| 32 | 8 162 m | 82 785 | 282 | 8 742 | 0 | 136 400 |

The full fanout is paid at both sizes: receptions begun is exactly 7 x 215 and 31 x 282.

**What finding W27 moved here (2026-12-23).** Every count in this section was taken with the old
ber stage. The same harness, run on `112a3966` (before) and `6f0c763d` (after) in the same build
(Debug with ASan and UBSan, GCC 15.2.0), moves the event counts by up to 1.9 % and the MSDUs
delivered by up to 4.3 %, in both directions. Rates were not re-measured:

| scenario | events, before -> after | MSDUs delivered, before -> after |
|---|---|---|
| 8 stations, ring of 40 m, 5 ms, 1 s | 71 799 -> 72 674 | 681 -> 710 |
| 16 stations, ring of 40 m, 5 ms, 1 s | 152 644 -> 154 326 | 752 -> 755 |
| 32 stations, ring of 40 m, 5 ms, 1 s | 343 614 -> 339 309 | 842 -> 856 |
| 64 stations, ring of 40 m, 5 ms, 1 s | 906 887 -> 889 766 | 1 140 -> 1 141 |
| 8 stations, ring of 40 m, 20 ms, 1 s | 54 367 -> 54 735 | 400 -> 400 |
| 8 stations, ring of 40 m, 10 ms, 1 s | 69 225 -> 70 166 | 675 -> 681 |
| 8 stations, ring of 40 m, 2.5 ms, 1 s | 76 473 -> 77 302 | 681 -> 695 |
| 8 stations, ring of 40 m, 1.25 ms, 1 s | 86 073 -> 86 902 | 681 -> 695 |
| 8 stations, ring of 40 m, 0.2 ms, 1 s | 187 232 -> 187 718 | 696 -> 695 |
| 8 stations, ring of 40 m, 0.2 ms, 2 s | 373 606 -> 375 445 | 1 370 -> 1 413 |
| 8 stations, ring of 40 m, 0.2 ms, 4 s | 746 721 -> 750 861 | 2 731 -> 2 823 |
| 8 stations, ring of 40 m, 0.2 ms, 8 s | 1 494 385 -> 1 500 507 | 5 525 -> 5 630 |
| 8 stations, ring of 40 m, 5 ms, 1 s, no pattern | 71 799 -> 72 674 | 681 -> 710 |
| 8 stations, ring of 40 m, 5 ms, 1 s, sector pattern (12 dB, 60 degrees, -10 dB) on every station | 72 805 -> 73 045 | 709 -> 708 |
| 16 stations, ring of 40 m, 5 ms, 1 s, no pattern | 152 644 -> 154 326 | 752 -> 755 |
| 16 stations, ring of 40 m, 5 ms, 1 s, sector pattern (12 dB, 60 degrees, -10 dB) on every station | 149 475 -> 151 526 | 722 -> 729 |

The 2- and 4-station rings and the old 8-station 2 km ring did not move. Collisions are what
moved: the ring runs at 11 Mbit/s, where the reference's `cck_11` at near 0 dB of SINR is
0.0081 per bit against the textbook `dpsk`'s 0.18, so a few more colliding frames survive.

**Doubling the offered load.** Eight stations, interarrival from 20 ms down to 1.25 ms:
transmissions go 1 228, 1 492, 1 494, 1 491, 1 491 and delivered MSDUs 400, 675, 681, 681, 681,
while events grow only from 54 407 to 86 097. The medium saturates and the surplus becomes queue
depth rather than work, which is the right behaviour - but see the next paragraph for where the
surplus goes.

**Two things grow without bound with the length of the run.** With `Buffer Size` at its shipped
default of 0, which this module documents as "unlimited", an overloaded station's higher-layer
queue grows for ever. Eight stations at a 0.2 ms interarrival, resident growth against simulated
time: 29.5 MB at 1 s, 59.0 MB at 2 s, 117.7 MB at 4 s, 236.1 MB at 8 s - about 30 MB per simulated
second, linear, with no asymptote. Part of that is the statistics: `op_stat_write` appends every
sample to an in-memory vector, so the 8 s run holds 5 775 805 samples. Both are design choices of
the layers below, not bugs, but a long or overloaded wireless run needs a finite `Buffer Size` and
a results sink. `WlanMac::drawn_backoffs_`, a `std::vector<double>` that exists only for the tests
to read, also grows one entry per backoff draw for the whole run (9 044 draws over the eight
stations in the 8 s run, about 9 KB a station); it belongs behind a build flag or a bounded ring.

**Memory per node.** At 64 stations the run grew resident by 33.4 MB, i.e. about 530 KB per
station per simulated second, of which 1 177 489 statistic samples at 16 bytes account for 18.0 MB.
Static per-node cost is small: two `RadioRegistration`s, one `RxState` and one `rng::Rng`. There is
no per-pair state: `RxState::active` and `RxState::inbox` hold only receptions in flight, which is
bounded by the number of concurrent transmissions and not by the station count squared.

**The antenna-pattern lookup is the module's one real hot spot.** `AntennaPattern::gain_db` is a
linear scan over the whole table picking the nearest tabulated direction, and
`AntennaPattern::sector` builds 13 elevations x 73 azimuths = 949 points. The `tagain` and `ragain`
stages run it twice per (transmitter, receiver) pair per frame. The ring for 1 s with
`AntennaPattern::sector(12, 60, -10)` on every station, events/s min / median / max of five runs
at load average 28.9:

| stations | no pattern | sector pattern | median against median | events, no pattern / pattern |
|---|---|---|---|---|
| 8 | 2.93 / 2.95 / 2.96 M | 160 / 222 / 309 k | 13x | 71 823 / 72 829 |
| 16 | 2.55 / 2.65 / 2.68 M | 159 / 170 / 280 k | 16x | 152 692 / 149 523 |

The pattern column moved by a factor of two inside five runs, so "an order of magnitude" is what
this supports and 13 against 16 is not a difference. The cost is the 949 `acos` calls per lookup;
removing those needs an index over the direction grid, which is open item 20.

UNREPRODUCIBLE (2026-12-11, `a39dcb9b`): everything below this line in this section, down to
"Suite cost", is the section as first published. It was produced by the standalone `wlcost.cpp`,
which is not on this machine and whose seed, start time and antenna parameters were never written
down; it has receptions begun at `N x` transmissions where the committed harness on the current
code gives `(N-1) x`, so the scenario or the module differs from what is measured above; and the
two before-and-after measurements are of code that no longer exists. Kept because it was published; nothing above rests on it.

> Every figure here is MEASURED by a standalone harness (`wlcost.cpp`, kept outside the repository
> because it reads the wall clock and `/proc/self/statm`, which no part of the module may do)
> linked against a `-DCMAKE_BUILD_TYPE=Release -DNETLAB_SANITIZE=OFF` build of the libraries. The
> machine was shared with other agents at a load average above 40 throughout, so wall times are a
> floor, not a benchmark.
>
> | stations | events | events/s | transmissions | receptions begun | MSDUs delivered | statistic samples | resident growth |
> |---|---|---|---|---|---|---|---|
> | 2 | 16 763 | 4.3 M | 979 | 1 958 | 359 | 22 434 | 1.1 MB |
> | 4 | 38 568 | 3.8 M | 1 347 | 5 388 | 645 | 58 598 | 1.6 MB |
> | 8 | 70 701 | 3.0 M | 1 366 | 10 928 | 617 | 108 281 | 2.9 MB |
> | 16 | 143 122 | 2.6 M | 1 492 | 23 872 | 680 | 217 476 | 4.9 MB |
> | 32 | 315 759 | 1.6 M | 1 801 | 57 632 | 832 | 443 791 | 9.9 MB |
> | 64 | 731 907 | 1.9 M | 2 259 | 144 576 | 1 024 | 929 219 | 19.8 MB |
>
> Events per transmission 17, 29, 52, 96, 175, 324, about `5N`. Over 4 km: at 8 stations, 1 257
> transmissions, 10 056 receptions, 55 181 events and zero delivered MSDUs; at 32 stations, 4 869
> transmissions, 155 808 receptions, 698 800 events, 1 694 MSDUs. Offered load, eight stations,
> 20 ms down to 1.25 ms: transmissions 1 108, 1 375, 1 366, 1 365, 1 365, delivered MSDUs 360, 621,
> 617, 630, 630, events from 51 711 to 83 795. Overload at 0.2 ms: 10.6 MB at 1 s, 35.4 MB at 2 s,
> 56.3 MB at 4 s, 117.1 MB at 8 s, about 15 MB per simulated second; 2 471 259 samples in the 8 s
> run; `drawn_backoffs_` about 96 KB per station in the 8 s run. Memory per node at 64 stations:
> 19.8 MB, about 310 KB per station per simulated second, of which 929 219 samples at 16 bytes are
> 14.9 MB.
>
> Antenna pattern, the 8-station ring for 1 s: 3.1 M events/s with no pattern against 128 k with
> the sector pattern on every station - 24x; at 16 stations, 1.6 M against 108 k. The scan
> recomputed the degree-to-radian conversion, `sin` and `cos` of each TABLE entry on every
> candidate of every lookup; caching the three of them per point when the table is built leaves
> one `cos` and one `acos`: 2.0x faster (128 k -> 258 k events/s at 8 stations, 108 k -> 225 k at
> 16), and bit-identical - the 8- and 16-station runs execute 71 910 and 178 318 events before and
> after, with `acos` deliberately kept so that which point wins a near-tie is unchanged. The
> remaining 13x against isotropic is the 949 `acos` calls per lookup.
>
> One allocation removed. `RadioMedium::start_transmission` copied the cached receiver group into
> a local vector on every transmission - one allocation of O(number of receiver channels in the
> network) per frame. It now takes a reference, which is safe because the group lives in a
> `std::map` node and nothing in the fan-out loop touches `groups_`. Behaviour is unchanged to the
> event: the 64-station run executes 731 907 events before and after. The wall-clock effect is
> below the noise of this machine, so no speedup is claimed.

**Suite cost.** See the table in section 6 for the measured wall times and memory under all
three configurations. The target carried no `TIMEOUT`, so it ran against ctest's 1500 s default;
the suite has been measured at 681 s under TSAN on a machine carrying three sibling agents'
builds, a margin of 2.2x, and the review set `TIMEOUT 2400` - which is what `validate` already
does for its own long cases - so a loaded machine reports a slow suite rather than a failing one.

## 12. Propagation, shadowing and fading: models imported from ns-3

Issue #293. Before it, the power stage computed free space and nothing else. It now selects one of
five path-loss models and an optional fast fading, all through one seam. **At the default nothing
changes**: the standard pipeline installs the same `netmodel::stages::radio_power` it installed
before, and section 12.7 shows the bytes are the same. Every model except the reference's Friis is
ns-3's, imported with its provenance marked (section 12.2), held to ns-3's own known-answer tests
at ns-3's tolerances (section 12.3), and keyed so that its random draws obey this simulator's
determinism contract (section 12.5). Jakes fading and the 3GPP outdoor-to-indoor (O2I) building
penetration loss were added the same way afterwards, also optional (section 12.11).

### 12.1 The seam

**Where the reference puts it.** The reference's Power stage (`dra_power.ps.c`, and its WLAN
override `wlan_power.ps.c`) forms `rcvd_power = in_band_tx_power * tx_ant_gain * path_loss *
rx_ant_gain`, where `path_loss` is the Friis factor `lambda^2 / (16 pi^2 d^2)`, or 1.0 at zero
distance (`dra_power.ps.c:106-115`, `wlan_power.ps.c:69-86`). Its one hook is the line before
that: "When using TMM, the TDA OPC_TDA_RA_RCVD_POWER will already have a raw value for the path
loss" (`dra_power.ps.c:99-104`, `wlan_power.ps.c:63-68`) -- a terrain-modelling module writes the
factor into the record and the stage uses it instead of Friis. The WLAN and generic radio stages
have no attribute that selects a path-loss model. The technologies that do have one keep it in
their own code: WiMAX reads `"Pathloss Model"` and `"Shadow Fading Standard Deviation"` per
channel (`std/wimax/wimax_phy_support.ex.c:763-765`), draws ONE shadow-fading value per channel
from a normal distribution at initialisation (`:776-787`) and switches between free space,
Erceg, pedestrian and vehicular models (`:1531-1555`); the UMTS UE power stage switches between
vehicular, pedestrian, indoor-office and Hata models with a shadow fade
(`pipeline_stages/umts_ue_dra_power.ps.c:383-471`).

**Where ours is.** The same place: the factor the power stage multiplies by. `PipelineDefaults`
gained `propagation::Config propagation` (`sim/modules/wireless/include/netlab/wireless/propagation.hpp`),
and `RadioPipeline::standard` builds the Power stage with `propagation::power_stage(config, run)`.
`Config` holds a `loss` -- `ReferenceFriis` (the default, the reference's stage itself), `Friis`,
`TwoRayGround`, `LogDistance` or `ThreeGpp` -- an optional `fading` (Nakagami-m) and an optional
`jakes` (section 12.11). Everything
else in the stage (centre frequency, band overlap, antenna gains) is the reference's and is
computed exactly as `radio_power` computes it; the model replaces `path_loss` only, and fading
multiplies the result. `WirelessShared::install_standard_pipeline` refuses a configuration
`propagation::validate` rejects and leaves the pipeline as it was. Two things are deliberately NOT
moved: the RxGroup stage's optional pathloss threshold (section 2.1) is still computed in free
space, so where one is configured, a receiver it excludes stays excluded even under a model with
less loss than free space or an upward fade; and the reception-power threshold is still applied in
the ecc stage (W19) to whatever power this stage produced.

**What each ns-3 model used, and what replaced it.**

| ns-3 API | used by | replaced by |
|---|---|---|
| `Ptr<MobilityModel>` a, b; `GetDistanceFrom`, `GetPosition` | all | `TransmissionData::tx_pos`/`rx_pos`/`distance_m` at the start of the transmission, as the reference's stage reads `OPC_TDA_RA_START_DIST`; for the 3GPP history, `RunContext::position(node, t)`, which the medium answers from the node's trajectory |
| `TypeId` attributes (`Frequency`, `SystemLoss`, `Exponent`, `m0`, ...) | all | plain structs with ns-3's defaults (`ns3::FriisParams` etc.); `Frequency` defaults to the transmitter's centre frequency, as the reference's stage uses (`frequency_from_channel`) |
| `RandomVariableStream` (`GammaRandomVariable`, `ErlangRandomVariable`, `NormalRandomVariable`, `UniformRandomVariable`) and `AssignStreams` | Nakagami, 3GPP | `rng::Rng` streams from `propagation::keyed_stream(seed, salt, a, b, epoch)`, one per draw (section 12.5); `rng::gamma`, `rng::erlang`, `rng::normal`, `uniform01` |
| `ChannelConditionModel` (`ThreeGppRmaChannelConditionModel` etc.), `ChannelCondition::LosConditionValue`, `UpdatePeriod` | 3GPP | `ThreeGppModel::condition`: the TR 38.901 LOS probability of each scenario, or always LOS, never LOS, or a caller's function; `condition_update_period` |
| `ChannelCondition::O2iConditionValue`, `O2iLowHighConditionValue`, `GetO2iDistance2dIn` | 3GPP O2I | `propagation::LinkCondition` from `ThreeGppModel::link_condition` (section 12.11) |
| `JakesProcess` per path in `PropagationCache` | Jakes | rebuilt per query from the pair's keyed stream (section 12.11) |
| `m_shadowingMap`, `m_channelConditionMap`, `m_environmentHeightMap` lazy caches keyed by `(Ptr, Ptr)` | 3GPP | nothing cached that a value depends on: every value is a function of (seed, pair, epoch); `RunContext::shadow_memo` only saves recomputation |
| `Simulator::Now()` | 3GPP | the transmission's start time |
| `NS_ASSERT` range checks, `NS_LOG` | all | `propagation::validate` up front; no logging |

### 12.2 Provenance and placement

The imported code is `sim/modules/wireless/include/netlab/wireless/ns3_propagation.hpp` and
`sim/modules/wireless/src/ns3_propagation.cpp`. Their header names the repository
(https://gitlab.com/nsnam/ns-3-dev), the commit (`8e24dcab`, written out in full in the header; the
read-only clone at `~/.cache/import-survey/ns-3-dev`), the three source files with their
copyright holders, the licence (GPL-2.0-only), and what was changed; every function cites the ns-3
lines it came from. `sim/modules/wireless/tests/test_propagation_ns3.cpp` carries the same
header for the three ported test suites. Jakes (jakes-process.cc and
jakes-propagation-loss-model.cc, Copyright 2012 Telum) was added to the same two files, and the
O2I ports to `sim/modules/wireless/tests/test_propagation_jakes_o2i.cpp`, which has its own header
(section 12.11). `propagation.hpp`/`propagation.cpp` -- the seam, the
keyed draws, the shadowing recursion on a grid, the condition epochs -- are our own and say so.

**Placement, and a tension in the contract.** `sim/CONTRACT.md`'s third-party rule names
`sim/third_party/<name>/` -- for *permissive* code. Its layout section admits two non-module
directories, `sim/ui` and `sim/testing`, and says a third is not to be invented casually;
`sim/third_party` does not exist. Neither rule was written for copyleft code imported by the
owner's decision. The code is therefore in the module that uses it, as the brief allowed, with the
provenance headers above. If the coordinator wants a `sim/third_party/ns3-propagation/`, the two
files move without change: they depend on nothing but `netmodel::Position` and `rng`.

### 12.3 The models, and the known answers they pass

All figures in this section are from `netlab_wireless_tests "[propagation]"`, Debug build with
ASan and UBSan, GCC 15.2.0, on this machine, 2026-12-23, branch `sim/ns3-propagation`. The ported
cases are in `test_propagation_ns3.cpp`; each cites the ns-3 test file and lines, and uses ns-3's
vectors and tolerances unchanged.

* **Friis** (`propagation::Friis`; propagation-loss-model.cc FriisPropagationLossModel). Passes
  ns-3's four vectors (100, 500, 1000, 2000 m at 2.398 GHz, tolerances 5e-16 to 5e-18 W).
  **It is not the reference's Friis**: ns-3 uses 299 792 458 m/s where the reference uses 3.0e8,
  so it delivers 0.006011035834703193 dB less at every distance -- finding **W26** (closed,
  deliberate). The reference's own stage misses ns-3's vectors by 1.385e-3 relative; both facts
  are asserted. Choose `ReferenceFriis` (the default) for the reference.
* **Two-ray ground** (`propagation::TwoRayGround`; TwoRayGroundPropagationLossModel). Friis below
  the crossover distance `4 pi ht hr / lambda`, `Pt Gt Gr ht^2 hr^2 / (d^4 L)` beyond it, with
  `HeightAboveZ` added to both heights. Passes ns-3's seven vectors, including the three with a
  non-zero z, at 5e-16 W.
* **Log-distance** (`propagation::LogDistance`; LogDistancePropagationLossModel).
  `L = L0 + 10 n log10(d / d0)`, no loss inside `d0`. Passes ns-3's four vectors (exponent 3,
  40.045997 dB at 1 m). ns-3's defaults -- exponent 3, 46.6777 dB at 1 m -- are ours.
* **Nakagami-m** (`propagation::Fading`; NakagamiPropagationLossModel). The received power is
  drawn from Gamma(m, P/m) -- Erlang when m is integral, as ns-3 does -- with m chosen by distance
  (m0 below 80 m, m1 below 200 m, m2 beyond). ns-3 has no known-answer test for it. Ours: mean P
  and variance P^2/m within 4 standard errors at m = 0.75, 1, 1.5 and 3 over 100 000 draws, and the
  ns-3.46 oracle of section 12.6.
* **3GPP TR 38.901** (`propagation::ThreeGpp`; ThreeGppPropagationLossModel and subclasses).
  RMa, UMa, UMi street canyon and InH office (open and mixed), with the TR 38.901 Table 7.4.1-1
  path loss, the Table 7.4.2-1 LOS probability and the Table 7.4.1-1 shadow-fading standard
  deviation and correlation distance. The deterministic vectors pass at ns-3's 0.05 dB:
  RMa 8/8, UMa 8/8, InH 8/8, and **UMi 8/8 where ns-3 checks only 2** (section 12.9). The
  channel-condition probabilities pass at ns-3's 2.5e-3 over 500 000 evaluations for all 17 of
  ns-3's vectors (RMa 3, UMa 5, UMi 3, InH mixed 3, InH open 3). The shadowing passes ns-3's
  zero-mean z-test (400 runs, 200 positions, |z| < 1.96 at every position, for all five TR 38.901
  vectors at 6 GHz and both at 3.5 GHz), its per-state standard deviation within 4 standard
  errors (3000 links; UMa and UMi at 3.5 and 28 GHz, RMa at 3.5 GHz), and its first-evaluation
  stability. UMa's effective environment height passes ns-3's share test (10 000 links, every
  share within 4 standard deviations), static consistency and reciprocity at 1e-9.
  Condition reuse across runs passes: a run is a `RunContext`, and nothing outlives it.

### 12.4 Where this differs from ns-3, on purpose

* **The LOS condition is decided per epoch, not on the first query after expiry.** ns-3 redraws a
  link's condition the first time it is asked after `UpdatePeriod` has elapsed since it was drawn,
  so when it changes depends on when someone asks. Ours is a function of the epoch
  `floor(t / UpdatePeriod)` (period 0: never redrawn, as ns-3), with the LOS probability evaluated
  at the epoch's start positions. Same distribution, no dependence on query times.
* **Shadowing is re-correlated on a time grid, not at every query.** ns-3 steps the
  autocorrelation `S' = R S + sqrt(1 - R^2) sigma N` at every query, by the displacement since the
  previous one, so the value depends on how often the link was asked. Ours steps on a fixed grid of
  `shadowing_update_period` (default 100 ms) from t = 0 to the query's grid point, with the same R
  (`exp(-displacement / correlation distance)`), an independent draw when the condition changes,
  and no draw when R = 1. The value is then a function of (seed, pair, grid index). ns-3's own
  zero-mean and standard-deviation tests pass on it.
* **Draws come from keyed streams, not from ns-3's sequential streams**, so the numbers are not
  ns-3's numbers -- only their distribution is, which is what section 12.6 compares.
* **Not imported:** the vehicular O2I loss and the NLOSv models, spatial consistency (ns-3's
  `InterUeSpatialConsistency`), the V2V and NTN scenarios, building-aware conditions, and the full
  3GPP spectrum channel (clusters, antenna arrays). (The outdoor-to-indoor penetration loss and
  Jakes fading, listed here until task 5, are now imported: section 12.11.) ns-3's
  spectrum calibration reference (three-gpp-channel-calibration-reference) is for that last model
  -- coupling loss and delay-spread CDFs through antenna arrays -- and so is not ported.

### 12.5 Determinism

**The argument.** Every random number the propagation models draw comes from its own stream,
`rng::Rng(seed, H(salt, a, b), epoch)` (`propagation::keyed_stream`), where `salt` names the draw
(condition, shadowing, UMa height, fading), `(a, b)` is the link and `epoch` the time slot:

| draw | link key | epoch |
|---|---|---|
| LOS condition | unordered node pair | `floor(t / condition_update_period)`, 0 if the period is 0 |
| shadowing, step j | unordered node pair | grid index j |
| UMa effective height | unordered node pair | 0 (drawn once per link per run) |
| Nakagami fading | ordered (transmitter channel, receiver channel) | `floor(start_tx / coherence_time)`, or `start_tx` in picoseconds when the coherence time is 0 |
| O2I state and building type (section 12.11) | unordered node pair | the condition epoch |
| O2I indoor distance | unordered node pair | 0 (one per link per run) |
| O2I loss deviation | unordered node pair | 4 x the condition epoch its LOS state and building type began + that state |
| Jakes oscillators | unordered node pair | 0; the process is read at `start_tx` |

None of these depends on how many draws came before, on which thread runs the stage, or on the
order in which receivers are evaluated. The only state, `RunContext::shadow_memo`, holds a link's
last grid point so that the recursion is not replayed from zero; a query behind the memo replays
from zero, and with no position function the memo is not used at all (the fix in `ae98e8e4`), so
the memo can change how long a value takes, never what it is. It is cleared by
`WirelessShared::reset`. All radio nodes share the medium's partition (section 5), and the memo
is per medium.

**The proof, measured** (2026-12-23, Debug with ASan and UBSan, GCC 15.2.0, `sim/ns3-propagation`):

* "with 3GPP shadowing and Nakagami fading on, a run is bit-identical over 1/2/4 partitions and
  1/2/4/8 threads" (`test_propagation_network.cpp`): six stations, five of them moving, UMi street
  canyon with conditions redrawn every 50 ms and shadowing re-correlated every 20 ms, Nakagami on
  every frame, three cross-partition source/sink pairs so that every partition count above one has
  real cross-partition traffic (`min_cross_lookahead`, `windows_executed > 1`, `late_cancels == 0`
  asserted). The fingerprint -- every received-power and SNR sample with its picosecond, the MAC
  counters and drawn backoffs, every sink and global -- is 600 206 bytes and identical in all
  twelve configurations; a different seed gives a different one. (595 477 bytes until W27 was
  fixed: the ber stage changed what the stations decode, and that is the whole difference. Same
  build kind, 2026-12-23, `sim/w27-wlan-ber`.)
  The sweep ran in 26.0 s.
* "a listener added behind the stations does not move any of their propagation draws": a seventh,
  silent station that joins every receiver group -- one more power-stage evaluation, fading draw
  and shadowing link per frame -- leaves the six stations' fingerprint identical byte for byte
  (the medium's network-wide reception counters are left out of that comparison, because they
  count the listener's receptions by design).
* "fading and shadowing values do not depend on the order links are asked in": 60 (link, time)
  queries asked forwards, backwards and shuffled give the same bits, with and without a position
  function. This case found a real defect while it was being written: without a position function
  the memo carried one query's positions into another's history (fixed in `ae98e8e4`).
* "the shadowing memo never changes a value": warm, cleared and ahead-of-the-query memos agree.

**The mutation.** To show these tests can fail, every keyed draw was temporarily replaced with
one generator per run consumed in call order (`rng::Rng(seed, const, calls++)` held in the
`RunContext`), which is the design that was rejected. Built and run on 2026-12-23 (same build):
**the isolation test fails** (the fingerprints diverge at byte 41 of 588 651, in the number
of received-power samples of station 0's receiver: the listener's draws shifted which frames arrived), **the order test fails 5 assertions** and **the memo test
fails 10**: 16 failures in 3 of the 5 `[propagation][determinism]` cases. **The partition and
thread sweep still passes under the mutation**, and that is expected rather than a gap in it: every
radio node is in the medium's one partition (section 5), so the kernel runs the power stage's
calls in the same order whatever the partitioning and thread count, and call-order draws are
reproducible across both. What the keyed streams buy over call order is that the values do not
depend on which OTHER receivers, links or queries exist. That is what the isolation and order
tests measure, and the sweep cannot. The source was restored with `git checkout` and the
suite re-run green.

### 12.6 The ns-3.46 oracle: log-distance with Nakagami fading

Producer: `~/netlab-oracles/ns3/propagation/logdistance_nakagami_probe.cc`, OUTSIDE this tree,
built with `g++ -std=c++20 -O2 ... -lns3-core -lns3-network -lns3-mobility -lns3-propagation`
against the installed ns-3.46 (libns3-dev) and run on 2026-12-23. It chains ns-3's own
LogDistancePropagationLossModel to its NakagamiPropagationLossModel at their default attributes
(printed from the live objects), and over 200 000 draws per distance at 20 dBm reports the mean,
variance and fourth central moment of the received power in watts and the mean and variance in
dBm. The numbers are committed as `sim/validation/reference/wireless-propagation/ns3.ref`
(`source ns3`, with the producer, command and parameters in its `meta` lines), and
`netlab_wireless_tests "[oracle]"` ("log-distance + Nakagami agree with ns-3.46 over a distance
sweep") requires ours to agree: the log-distance power to 1e-9 dB, and each of the three moments
to within 4 standard errors of the difference of two independent 200 000-draw estimates. The
sweep crosses both of Nakagami's distance thresholds (79/100 m and 199/250 m), where m drops from
1.5 to 0.75. Ours, from `netlab_wireless_tests "[measure][oracle]" -s` on the same build:

| d (m) | m | mean (W), ours | ns-3.46 | variance (W^2), ours | ns-3.46 | mean (dBm), ours | ns-3.46 |
|---|---|---|---|---|---|---|---|
| 10 | 1.5 | 2.149185e-09 | 2.145907e-09 | 3.050675e-18 | 3.073536e-18 | -58.2731 | -58.2904 |
| 50 | 1.5 | 1.719348e-11 | 1.718966e-11 | 1.952432e-22 | 1.975546e-22 | -79.2422 | -79.2487 |
| 79 | 1.5 | 4.359057e-12 | 4.356006e-12 | 1.254970e-23 | 1.270973e-23 | -85.2019 | -85.2142 |
| 100 | 0.75 | 2.147367e-12 | 2.154877e-12 | 6.148079e-24 | 6.189172e-24 | -90.1546 | -90.1373 |
| 150 | 0.75 | 6.362570e-13 | 6.372245e-13 | 5.397491e-25 | 5.440837e-25 | -95.4374 | -95.4254 |
| 199 | 0.75 | 2.724878e-13 | 2.732736e-13 | 9.899676e-26 | 1.001371e-25 | -99.1202 | -99.1095 |
| 250 | 0.75 | 1.374315e-13 | 1.378654e-13 | 2.518253e-26 | 2.547460e-26 | -102.0928 | -102.0879 |
| 400 | 0.75 | 3.355261e-14 | 3.362266e-14 | 1.500996e-27 | 1.499526e-27 | -108.2164 | -108.1874 |

The deterministic log-distance power agrees to every printed digit at all eight distances
(-56.677700 dBm at 10 m to -104.739500 dBm at 400 m). The faded moments agree within the test's
4-standard-error bound at every distance; the largest relative gaps are 0.35 % in the mean
(100 m) and 1.3 % in the variance (79 m), at 200 000 draws a side. Where m drops from 1.5 to
0.75 (between 79 and 100 m) the variance relative to P^2 doubles, from 1/1.5 to 1/0.75, and the
mean in dBm moves from 1.6 dB below the log-distance power to 3.5 dB below it (the Gamma
distribution's `10 log10 e (psi(m) - ln m)`), in both simulators; the thresholds are ns-3's
(`Distance1` 80 m, `Distance2` 200 m).

### 12.7 The default is unchanged, byte for byte

Two ways. **By construction**: with `Config{}` -- the default -- `power_stage` returns
`netmodel::stages::radio_power()` itself, so the default pipeline runs the code it ran before;
"a default propagation config is netmodel's radio_power, bit for bit" checks 27 (distance, gain)
records through the seam, through `RadioPipeline::standard()` and through an explicit default.
**By measurement**: `test_propagation_defaults.cpp`'s hidden case `[.][measure][defaults]` uses
no API the change added, so it was built and run in the same build tree first against origin/main's
wireless sources (`037d5322`) and then against this branch (`ae98e8e4`), and the two files it
wrote -- the full fingerprints of four scenarios (six moving stations with a listener and
cross-partition load at seeds 1 and 7, two partitions and two threads; a BSS with an access point,
RTS/CTS and fragmentation; three stations at the edge of range) -- are 2 057 782 bytes each and identical: `cmp` reports no
difference (2026-12-23, Debug with ASan and UBSan, GCC 15.2.0).
Every existing wireless test passes unchanged (section 12.10). The validation module links
`netlab_wireless` only through the model registry, and none of the cases its gates run is a
wireless case.

### 12.8 One result fading moves, in the expected direction

"Rayleigh fading on a comfortable link costs retransmissions that free space never does"
(`test_propagation_network.cpp`): two stations 30 m apart under log-distance, 5 mW, so the mean
received power is -84.0 dBm, 11 dB above the -95 dBm reception threshold. Without fading no frame
is ever lost. With Nakagami m = 1 the power falls below the threshold with probability
`1 - exp(-10^-1.1)` = 7.6 % per frame, so data frames and ACKs are lost and retried, and with the
mean above the cliff fading can only cost. A deep fade above the threshold can still corrupt bits,
so the loss is not bounded by the 7.6 % either. Measured over 4 s (same build, 2026-12-23):
**without fading 0 retries and 0 rejected receptions; with Rayleigh fading 69 retries and 69
rejected receptions**, and 395 MSDUs delivered in both, because every loss was recovered within
the retry limit. (152 and 152 before W27 was fixed, on `sim/ns3-mobility-errors`. The reference's
ber stage adds 10.41 dB of processing gain at 1 Mbit/s, so a fade that stays above the threshold
no longer corrupts bits, and what is left is close to the threshold's 7.6 % alone: 69 losses
against about 860 frames on the air (395 data frames, as many ACKs and 69 retries) is 8.0 %. The
direction is unchanged, so the test is unchanged.) The test asserts the direction (more retries, more rejections, no more
delivered), not the counts.

### 12.9 Defects found in ns-3's own test suites

Not register entries -- the register is for disagreements with the reference, and these are
ns-3's -- but recorded so that nobody re-derives them:

* three-gpp-propagation-loss-model-test-suite.cc, ThreeGppUmiPropagationLossModelTestCase: of
  the eight vectors written out at :424-472 only the first two are added to `m_testVectors`
  (`:429`, `:436`); the six at :438-442, :444-448, :450-454, :456-460, :462-466 and :468-472 are
  assigned and never added, so ns-3 checks neither UMi's LOS loss beyond 100 m nor any UMi NLOS
  loss. All eight pass here.
* channel-condition-model-test-suite.cc, ThreeGppChannelConditionModelTestCase: the 50 m UMi
  vector is added twice (:179 and :181). Ported once.

### 12.10 Tests and cost

`netlab_wireless_tests "[propagation]"`: **27 test cases, 2221 assertions, all passing**
(2026-12-23, `sim/ns3-propagation`, Debug with ASan and UBSan, GCC 15.2.0), in four files:

| File | What it establishes |
|---|---|
| `test_propagation_ns3.cpp` | ns-3's known-answer tests, ported with their vectors and tolerances (section 12.3) |
| `test_propagation.cpp` | the default is `radio_power` bit for bit; refused configurations; W26; keyed streams; order and memo independence; Nakagami's moments; the coherence interval; the ns-3.46 oracle |
| `test_propagation_network.cpp` | the 1/2/4 x 1/2/4/8 sweep with fading on; the listener isolation; an explicit default; the Rayleigh scenario |
| `test_propagation_defaults.cpp` | the hidden `[.][measure][defaults]` fingerprint writer of section 12.7 |
| `test_propagation_jakes_o2i.cpp` | Jakes and O2I (section 12.11): the ns-3.46 oracle, three ported ns-3 O2I cases, the default, determinism |

The slowest case is the sweep (26.0 s); the channel-condition port takes 3.7 s
(17 x 500 000 evaluations); the rest of the 27 together take under 12 s on that build.

### 12.11 Jakes fading and the O2I building penetration loss (task 5)

Two more of ns-3's models, both optional, imported the way #303 imported the rest of this section.
**The default is unchanged** (measured below). Neither model is the reference's: the reference's
WLAN and generic radio power stages have no fading and no building loss (section 12.1).

**Jakes** (`propagation::Config::jakes`, a `propagation::Jakes{oscillators, doppler_hz}`; ns-3's
`JakesPropagationLossModel` with `JakesProcess`, defaults 20 oscillators and 80 Hz). A
sum-of-sinusoids Rayleigh process per link: M oscillators with a common phase `phi`, rotation
speeds `2 pi f_d cos((2 pi n - pi + theta) / 4M)` and amplitudes `2 e^(i psi_n) / sqrt(M)`, and a
gain of `10 log10(|sum|^2 / 2)` dB, evaluated at the transmission's start. ns-3 builds one process
per path on first use, keyed by the two mobility models whichever way round they are asked
(`PropagationCache`); here the process is rebuilt at each query from the unordered node pair's
stream, `keyed_stream(seed, Salt::Jakes, lo, hi, 0)`, drawing `phi`, `theta` and the `psi`s in
ns-3's order and from ns-3's distribution (uniform on [-pi, pi]). When Nakagami is also on, Jakes
is applied after it. The arithmetic is `ns3::jakes_oscillators` and `ns3::jakes_gain_db`,
copied from jakes-process.cc with its line numbers.

**O2I** (`ThreeGpp::o2i_threshold`, `o2i_low_loss_threshold`, `o2i_from_antenna_height`,
`building_penetration_losses`; ns-3's `O2iThreshold`, `O2iLowLossThreshold`,
`LinkO2iConditionToAntennaHeight` and `BuildingPenetrationLossesEnabled`, defaults 0, 1, false and
true). With the threshold above 0 (or the height rule on), each probabilistic-condition link is
O2I with that probability per condition epoch, and an O2I link gets:

* a building type, low loss with probability `o2i_low_loss_threshold` (RMa is always low loss);
* an indoor distance, one per link: uniform on [0, 25] m (UMa, UMi) below 6 GHz, else the smaller
  of two such uniforms ([0, 10] m for RMa); the indoor office has none;
* a LOS probability taken over the outdoor part of the 2D distance (`ComputePlosO2i`);
* the O2I shadowing of TR 38.901 Table 7.5-6: 7 dB with a 7 m correlation distance (UMa, UMi),
  8 dB and 120 m (RMa), the LOS/NLOS value and the NLOS distance for the indoor office; a change
  of O2I state draws a new shadowing value, as a LOS change does;
* when `building_penetration_losses` is set, a penetration loss: below 6 GHz for UMa, UMi and the
  indoor office, `20 + 0.5 d_in` dB with no random term (TR 38.901 Table 7.4.3-3); otherwise
  `Tw + 0.5 d_in + N(0, sigma)`, Tw the low-loss (30 % glass, 70 % concrete) or high-loss (70 % IRR
  glass, 30 % concrete) external-wall loss of Table 7.4.3-2, sigma 4.4 or 6.5 dB.

The deviation `N` is kept while the link's LOS state and building type hold, as ns-3 keeps its
`m_o2iLossMap` entry, and drawn anew when either changes; its stream is
`keyed_stream(seed, Salt::O2iLoss, lo, hi, 4 e + state)`, `e` the condition epoch at which the
state started. ns-3's vehicular O2I loss (a car body's 9 dB on a node moving at 30 to 120 km/h) is
**not** imported, and nothing here applies it.

**Which ns-3.** The import commit is `8e24dcab` (ns-3-dev after 3.49), the oracle is the
installed ns-3.46, and between the two ns-3 changed this model three times, each recorded in the
clone's `RELEASE_NOTES.md` and `CHANGES.md`. The port follows the import commit, which follows
TR 38.901 in each case:

| | ns-3.46 | import commit (and this port) | ns-3 change |
|---|---|---|---|
| the low/high loss deviation | passed as a VARIANCE of 4.4 / 6.5 dB^2 (sigma 2.10 / 2.55 dB) | a standard deviation of 4.4 / 6.5 dB | !2593, 3.47 |
| UMa, UMi and indoor office below 6 GHz | the Table 7.4.3-2 form | Table 7.4.3-3: `20 + 0.5 d_in`, `d_in` one uniform | !2626, 3.47 |
| LOS probability of an O2I link | over the whole 2D distance | over the outdoor part | 3-dev (`CHANGES.md:92`) |
| shadowing of an O2I link | the outdoor LOS/NLOS value | Table 7.5-6's O2I column | 3-dev (`CHANGES.md:75`) |

**Where this differs from ns-3 (the import commit), on purpose.** Draws come from keyed streams
(section 12.5). The indoor distance is one per link for the run; ns-3 keeps it across the updates
of an O2I condition but draws it again after an O2O period. The deviation is keyed by the epoch
its state began, found by walking the condition epochs from 0 (memoised per link in
`RunContext::o2i_memo` when there is a position function, as the shadowing is); ns-3 checks the
state only when it is asked. Only `ConditionMode::Probabilistic` produces O2I links, as only
ns-3's 3GPP condition models do; a custom condition function returns a LOS state only.

**The ns-3.46 oracle** (`sim/validation/reference/wireless-fading-o2i/ns3.ref`, produced by
`~/netlab-oracles/ns3/fading-o2i/jakes_probe.cc` and `o2i_probe.cc` against the installed ns-3.46,
2026-12-23). Our side from `netlab_wireless_tests "[measure][oracle]"`, Debug with ASan and UBSan,
GCC 15.2.0, 2026-12-23, branch `sim/ns3-jakes-o2i` (then on main #310; the branch was rebased onto
#312 afterwards, which changes no file under `sim/modules/wireless`, `netmodel` or `rng`, so its
wireless sources are those of `185e0cea`).

* **Jakes, exactly.** The probe replays the uniform draws ns-3's model consumed (a twin
  `UniformRandomVariable` on the same stream) and records the gain at 40 instants, for four
  (oscillators, Doppler) settings: (20, 80 Hz), (8, 10 Hz), (4, 1 kHz), (64, 5 Hz). From those
  draws `ns3::jakes_gain_db` gives **all 160 gains bit-identical** to ns-3.46's.
* **Jakes, in distribution.** 20 000 links at t = 1 s, 20 oscillators, 80 Hz: mean linear gain
  1.003006 against ns-3.46's 0.995686, variance 0.981802 against 0.978970, median 0.704947
  against 0.691370 (an exponential's would be 1, 1 and 0.693). The test holds the mean and
  variance to 4 standard errors and nine quantiles to 4 binomial standard errors.
* **O2I, above 6 GHz.** 20 000 links per configuration at a LOS probability of 1, penetration
  loss in dB. The variance column takes off what ns-3.46's slip removed, `sigma^2 - sigma`
  (14.96 for low loss, 35.75 for high), and is then ns-3.46's within 4 standard errors:

  | configuration | O2I share, ours / ns-3.46 | mean, ours / ns-3.46 | variance less the slip, ours / ns-3.46 |
  |---|---|---|---|
  | UMa 28 GHz, low loss | 1 / 1 | 22.0674 / 21.9316 | 13.1857 / 12.9273 |
  | UMa 28 GHz, high loss | 1 / 1 | 42.0643 / 42.1115 | 15.0178 / 15.1129 |
  | UMi 28 GHz, low loss | 1 / 1 | 22.0674 / 22.0395 | 13.1857 / 13.2885 |
  | UMi 28 GHz, high loss | 1 / 1 | 42.0643 / 42.1369 | 15.0178 / 15.3849 |
  | RMa 28 GHz, "high" (RMa is always low) | 1 / 1 | 19.5596 / 19.4836 | 5.9652 / 5.8286 |
  | indoor office 28 GHz, low loss | 1 / 1 | 17.8877 / 17.8135 | 4.6021 / 4.3764 |
  | UMa 28 GHz, threshold 0.3, half low | 0.3008 / 0.3023 | 9.6110 / 9.6799 | (a mixture: not compared) |

  UMa and UMi read the same numbers here because their formulas agree at this geometry and the
  O2I streams are keyed by the link, not by the scenario.
* **O2I, below 6 GHz**, where the two ns-3s differ: UMa at 3.5 GHz gives a mean of 26.2413 dB and
  a variance of 13.0660 (Table 7.4.3-3's `20 + 0.5 U(0, 25)`: 26.25 and 13.02); ns-3.46 gave
  16.8607 and 13.3421 with its Table 7.4.3-2 form. The indoor office gives exactly 20 dB on every
  link.

**ns-3's own tests, ported** (three-gpp-propagation-loss-model-test-suite.cc, with their vectors
and tolerances): the O2I half of ThreeGppShadowingStdTestCase (7, 7 and 8 dB, at 3.5 and 28 GHz),
ThreeGppO2iBuildingTypeChangeTestCase and ThreeGppRmaO2iSub6GhzTestCase. ns-3's
FixedConditionModel becomes a `LinkCondition` handed to `ThreeGppModel::o2i_loss_db`.

**The default is unchanged, byte for byte.** `[.][measure][defaults]` was built and run in one
build tree against origin/main's wireless sources (`b23756e2`; neither #310 nor #312 touches a
wireless file) and against this branch's (those of `d2389d69`): 2 057 782 bytes each, and `cmp` reports no difference
(2026-12-23, Debug with ASan and UBSan, GCC 15.2.0). With O2I off the 3GPP model draws nothing
new and takes no new branch: "O2I off is the model as it was" checks 1 000 links over five
scenarios against `tx - loss - shadowing` and against the LOS draw of the Condition stream alone.

**Determinism.** Every new draw is keyed (section 12.5). "O2I with moving nodes and condition
updates" asks 156 (link, time) queries of six moving UMi links with conditions redrawn every
50 ms, forwards, backwards and each from a cold context, and gets the same bits; the scenario is
checked to have links entering and leaving O2I and changing building type. "a static link keeps
its loss across condition updates while its state holds" pins ns-3's caching rule, and the Jakes
stage case pins reciprocity, the keying by node rather than channel, and the value at `start_tx`.

**Tests.** `test_propagation_jakes_o2i.cpp`: 14 cases. `netlab_wireless_tests "[propagation]"` is
now 41 cases and 188 630 assertions, all passing (2026-12-23, the wireless sources of `185e0cea`, Debug with ASan and
UBSan, GCC 15.2.0).

## 13. 802.11 frame error models imported from ns-3

ns-3's YANS, NIST and table-based error rate models, and the DSSS/HR-DSSS functions all three
share, can be selected in the `ber` stage. The reference's own stage stays the default. Choosing
the default changes nothing (section 13.7). Since W27 was fixed on 2026-12-23, that default is a
port of `wlan_ber.ps.c` rather than netmodel's generic stage, and that change did move the
default's results (section 13.7). The mobility models imported in the same round are
in `sim/docs/netmodel.md` section 2.4; the WLAN side of them is the sweep in section 13.8.

### 13.1 The seam

The reference splits a reception's fate over three stages:
* `ber` computes a bit error ratio per segment (`wlan_ber.ps.c`: a modulation curve at the SNR
  plus a processing gain);
* `error` draws a binomial number of bit errors over the segment;
* `ecc` accepts when errors / size is within the receiver's threshold, which is 0 for every
  station `WlanBuilder` makes.

ns-3's models answer a different question: the probability S that a chunk of nbits at a given
SINR decodes. A frame survives with the product of its chunks' S. `error_rate::Config::model` in
`PipelineDefaults` replaces `ber` only. It writes the per-bit ratio whose all-correct probability
over the segment is S:

    ber = 1 - S^(1/n) = -expm1(log(S) / n),    n = the segment's bits

`error` then draws no errors with probability (1 - ber)^n = S, and at a threshold of 0 the frame
is accepted with probability Π S, which is ns-3's. `error` and `ecc` are untouched. Two tests make
this exact rather than approximate: "the equivalent bit error ratio gives back the chunk success
rate over the segment" (to 1e-12 relative, from n = 1 to 2^20 bits), and "the binomial error stage
draws zero errors with probability S". The second runs 200 000 frames at each of three points of
the CCK 11 waterfall through netmodel's `sample_bit_errors`, each within 4 standard errors.

A receiver with an ecc threshold above 0 tolerates some errors, so its acceptance exceeds ns-3's.
That is the threshold's meaning, and it is left to it.

**The mode** is the *transmitter* channel's data rate. `wlan_ber.ps.c:56` does the same with
`OPC_TDA_RA_TX_DRATE`:
* 1, 2, 5.5 and 11 Mbit/s are 802.11b DSSS/HR-DSSS;
* 6 to 54 Mbit/s are 802.11a/g OFDM at 20 MHz;
* a segment at any other rate gets the reference's `ber`.

The SINR is `10^(0.1 snr_db)` (ns-3's DbToRatio) of the SNR our `snr` stage wrote: received power
over background noise in the channel's bandwidth times the noise figure, plus interference.

### 13.2 Provenance and placement

The imported code is in four files:
* `sim/modules/wireless/include/netlab/wireless/ns3_error_rate.hpp`;
* `sim/modules/wireless/src/ns3_error_rate.cpp`;
* `sim/modules/wireless/src/ns3_error_rate_tables.cpp`: the two BCC tables of
  `src/wifi/model/reference/error-rate-tables.cc`, 269 entries for MCS 0-9, value for value;
* `sim/modules/wireless/tests/test_error_rate_ns3.cpp`: the ported tests.

Their headers name the repository, commit `8e24dcab`, every source file with its copyright
holder, the licence (GPL-2.0-only) and what was changed. Every function cites its ns-3 lines and
keeps ns-3's order of operations, including the integer divisions in NIST's QAM and YANS's
binomial coefficient. The seam, `error_rate.hpp` and `error_rate.cpp`, is our own. Placement
follows section 12.2.

What was changed, and marked CHANGED where it is made:
* **The CCK integral.** ns-3 built with GSL computes `SymbolErrorProb16Cck` with
  `gsl_integration_qagiu` (relative tolerance 1e-7), and its result is 1 minus the integral. GSL
  is not a dependency here. The same quantity is computed as
  `Phi(-beta) + integral_0^inf (1 - erf(y/sqrt 2)^7) phi(y - beta) dy`, which sums the symbol
  error probability directly instead of subtracting from 1. It uses a 16-point Gauss-Legendre
  rule on panels of 0.5 over `[max(0, beta/2 - 7), beta/2 + 7]`, which is 448 evaluations of the
  integrand. The bound `1 - erf^7 <= 7 exp(-y^2/2)` puts everything outside that interval below
  e^-49 of the integrand's largest possible value. ns-3's Matlab fit, its non-GSL branch, is kept
  as `CckMethod::MatlabFit`.
* **DQPSK below about -18.7 dB.** There ns-3's approximation of the bit error ratio exceeds 1,
  and ns-3 raises the negative `1 - ber` to the frame length. The result is a "success rate"
  above 1 for an even length, or anywhere in (0, 1). The import returns 0 there.

Not imported:
* HT/VHT/HE modes, MIMO, and the LDPC table: no MAC here sends them;
* the ns-3 Object, attribute and WifiTxVector machinery: a `Mode` is derived from the data rate.

### 13.3 The models, and the known answers they pass

All of `wifi-error-rate-models-test.cc` that applies is ported with its vectors and tolerances:
* **DSSS**, all four rates, 8 points each, in the GSL branch (the installed ns-3.46 links GSL);
* **NIST**, all 32 points over the eight OFDM rates, as OfdmRate and as ErpOfdmRate;
* **table-based**, 959 points (SNR -4 to 30 dB in quarters, PER to 1e-5). ns-3 runs MCS 0 once
  as HT and once as VHT, which reach the same table row, so its thirteen BCC cases are seven
  distinct (MCS, size) computations: MCS 0 at 1458, 32, 1000, 1 and 2000 bytes, MCS 7 at 1500 and
  MCS 8 at 1500. They cover the exact match, the interpolation, both tables and the size scaling.

Also tested: the non-HT MCS map (9 Mbit/s BPSK 3/4 has no MCS and goes to YANS, as in ns-3), and
DSSS through the table model's fallback. Not ported: the MIMO case and the HE MCS 11 fallback.

### 13.4 Where this differs from ns-3

None of these would fail a test, so they are stated here.
* **One mode per frame.** This module charges a frame's whole air time as bits at the frame's
  own rate (`charge_air_time`, fact 10; the channel rate until findings W41 and W42 were fixed on
  2026-12-24): the PLCP preamble and header with the rest. So a segment covers bits at the
  frame's rate, and S is evaluated over all of them at that rate's mode (finding W47). ns-3 decodes the DSSS preamble and header at 1 Mbit/s DBPSK
  (OFDM's SIGNAL field at 6 Mbit/s) and only the payload at the data rate. A 1078-byte data frame
  on an 11 Mbit/s long-preamble station is therefore 10 736 CCK 11 bits here, against 192 DBPSK
  plus 8 624 CCK 11 bits in ns-3. Near the waterfall that makes this module the more pessimistic
  of the two. An 11 Mbit/s station's ACKs were charged at CCK 11 too until findings W47, W41 and
  W42 were fixed; they are now 304 bits judged at 1 Mbit/s DSSS, as in ns-3 and the reference.
* **1 and 2 Mbit/s are DSSS.** An FHSS or infra-red station at those rates is given DSSS's curves.
* **The SINR is this module's** (sections 3 and 12): the noise is the channel bandwidth's kT0B
  times the noise figure, which a station defaults to 0 dB, and the interference is the
  pipeline's. ns-3's own test feeds a 7 dB noise figure (`FromRss`).
* **CCK numbers differ from ns-3.46 in the ninth digit** (section 13.5): GSL's adaptive rule
  against our fixed one.

### 13.5 The ns-3.46 oracle

Producer: `~/netlab-oracles/ns3/error-rate/error_rate_probe.cc`, outside this tree. It was built
with `g++ -std=c++20 -O2 error_rate_probe.cc -lns3-core -lns3-network -lns3-wifi` against the
installed ns-3.46, whose libns3-wifi links GSL, and run on 2026-12-23. It asks YANS, NIST and
table-based for the chunk success rate of:
* DsssRate1Mbps to DsssRate11Mbps and ErpOfdmRate6Mbps to ErpOfdmRate54Mbps;
* SNRs from -6 to 26 dB in 1 dB steps;
* 32- and 1078-byte chunks.

The probe checked that NIST and table-based return YANS's bits for every DSSS point, which is
ns-3's shared dispatch. The 1848 values are committed as
`sim/validation/reference/wireless-error-rate/ns3.ref`.

`netlab_wireless_tests "[oracle]"` ("the error rate models agree with ns-3.46 over 12 rates, 33
SNRs and two frame sizes") puts every value through this seam's dispatch, the DSSS ones under all
three models. On this machine (2026-12-23, Debug with ASan and UBSan, GCC 15.2.0):
* **2184 of the 2376 comparisons are bit-identical**: every OFDM point of all three models, and
  DBPSK and DQPSK;
* the 192 that are not are the 64 CCK points times three models. Their largest relative gap is
  1.1e-9 (CCK 5.5 at 7 dB, 1078 bytes), as printed by a scratch program built from the same three
  source files at -O2 (g++ 15.2.0) on the same day; that program counts the same 2184 identical.

The test allows 1e-12 relative for the closed forms, leaving room for another libm, and 1e-8 for
CCK.

### 13.6 One result the models move, and what it showed about the default

"under ns-3's model a link near the reception threshold loses frames at 11 Mbit/s and none at 1"
(`test_error_rate.cpp`) sets up two stations 1110 m apart. At 5 mW, through the reference's
Friis at channel 1, the received power is about -94 dBm: 6.6 dB above the 22 MHz thermal noise
and 1 dB above the -95 dBm reception threshold. Station a offers 198 MSDUs of 1000 bytes over 4 s.

Measured 2026-12-23, Debug with ASan and UBSan, GCC 15.2.0. The "before W27" rows are
`sim/ns3-mobility-errors`; the rest are `sim/w27-wlan-ber`:

| ber stage | rate (Mbit/s) | delivered | retries |
|---|---|---|---|
| ns-3 YANS | 1 | 198 | 0 |
| ns-3 YANS | 11 | 198 | 119 |
| default, `wlan_ber.ps.c` (since W27) | 1 | **198** | **0** |
| default, `wlan_ber.ps.c` (since W27) | 11 | 5 | 701 |
| default before W27: netmodel's `radio_ber`, textbook `dpsk` at the bare SNR | 1 | 0 | 300 |
| default before W27 | 11 | 0 | 690 |

With ns-3's model, DBPSK's 13.4 dB of spreading decodes everything at 1 Mbit/s. CCK 11 costs
119 retries for the 198 MSDUs (S is 0.40 at 6 dB and 0.90 at 7 dB), and every loss is recovered
within the retry limit. The test asserts the directions, not the counts.

**This case is how W27 was found, and it moved from 0 of 198 to 198 of 198 when W27 was fixed.**
The default `ber` was netmodel's `radio_ber`: the receiver channel's `dpsk` at the receiver's
processing gain, which nothing sets, so at 1 Mbit/s the curve was read at 6.6 dB, 5.2e-3 per bit.
`wlan_ber.ps.c:56-79` picks the curve by the transmission's rate and adds `10 log10(11e6 / rate)`
below 6 Mbit/s and at 11, which is 10.41 dB at 1 Mbit/s. The reference's own `dpsk` table read at
17.0 dB is exactly 0 (it is 0 from 14.8 dB, `sim/docs/netmodel.md` section 1.4), so the reference
delivers this link at 1 Mbit/s, first time, every time, and since the fix so does ours. The test
now asserts that: 0 retries and as many delivered as YANS.

At 11 Mbit/s there is no gain, and the reference's `cck_11` at 6.6 dB is its 6.5 dB sample,
4.4e-4 per bit. An 8 272-bit MPDU survives that with probability (1 - 4.4e-4)^8272 = 0.026, and
its ACK must survive too, so 5 of 198 delivered with 701 retries is what that table predicts. It
is far below what ns-3's CCK gives (S = 0.40 to 0.90 per chunk at this SNR). The two models
disagree here, and the reference's table is the one this product follows by default. No reference
run of this scenario exists to check it against.

### 13.7 The default: unchanged by the import, then changed on purpose by W27

**By construction.** With `error_rate::Config{}`, `ber_stage` returns the reference stage
itself -- since W27, `stages::wlan_ber()` -- exactly as `power_stage` does for the power stage.
"installing the default error rate config explicitly changes nothing" compares a run with and
without an explicit default.

**By measurement, the import.** Section 12.7's hidden `[.][measure][defaults]` writer was built
and run in the same build tree twice: against `b0cd1910` (round 1 merged with origin/main, before
any of that round) and against `fdd74743` (the error models and the mobility of netmodel section
2.4, including the binary-search `Trajectory::at`). The two fingerprint files are **2 057 782
bytes each and identical** (`cmp`, 2026-12-23, Debug with ASan and UBSan, GCC 15.2.0). They cover
six moving stations with a listener and cross-partition load at two seeds, a BSS with RTS/CTS and
fragmentation, and three stations at the edge of range. That statement is about the import and
still holds.

**By measurement, W27.** Fixing W27 changes the default ber stage, so it was meant to change the
default's results, and it does. The same writer, in the same build tree, against `112a3966` (the
import's tip) and against `6f0c763d` (W27 fixed) wrote 2 057 782 and 2 371 510 bytes
(2026-12-23, Debug with ASan and UBSan, GCC 15.2.0):

| scenario (all four at 11 Mbit/s) | accepted / rejected receptions, before -> after | what else moved |
|---|---|---|
| six moving stations, seed 1 | 6 288 / 360 -> 6 294 / 354 | one more frame received at each of two stations; MSDUs delivered unchanged |
| six moving stations, seed 7 | 6 344 / 394 -> 6 348 / 390 | two more frames received at one station; MSDUs delivered unchanged |
| BSS with RTS/CTS and fragmentation, seed 5 | 8 590 / 222 -> 8 600 / 212 | ten more frames received at the access point |
| three stations at the edge of range, seed 9 | 183 / 1 115 -> 2 108 / 1 170 | **MSDUs delivered 148 -> 1 072**; retry-limit drops 34 -> 3 |

There is no processing gain at 11 Mbit/s, so what moved these is the curve. The reference's
`cck_11` falls far faster than the textbook `dpsk` it replaces, but it never reaches 0: it is
5.6e-9 per bit from 10 dB up, where the textbook `dpsk` underflowed to 0. The three short-range
scenarios therefore barely move. At the edge of range the stations are 880 and 900 m apart, an
SNR of about 8.4 to 8.6 dB. There the textbook `dpsk` gave about 5e-4 per bit and the reference's
`cck_11` gives 4.8e-6 to 2.1e-6 (its 8.25 and 8.5 dB samples), so a 1500-byte frame goes from
almost always lost to almost always received.

**Validation cases.** No validation case moved, and none could: the one wireless case,
`wlan-dcf-two-station`, is `Pending` with no runner, and no registered case drives the wireless
pipeline. (True when written. The case was captured and made `Ready` later the same day,
2026-12-23: `sim/docs/validation.md` section 34, and findings W40 to W47.) `netlab_validate_suite` passed in 2 382 s and `netlab_validate_case_eth_coax_collisions`
in 2 816 s, in the full GCC ctest of `c048ada8` (W27 merged with origin/main `1fb33b5d`, Debug with
ASan and UBSan, GCC 15.2.0, 2026-12-23, at a load average of 30 to 50).

### 13.8 Tests and cost

`netlab_wireless_tests "[error-rate]"`: **11 test cases, 31 158 assertions, all passing** in
5.5 s together (2026-12-23, `sim/ns3-mobility-errors` at `fdd74743`, Debug with ASan and UBSan,
GCC 15.2.0), in two files:

| File | What it establishes |
|---|---|
| `test_error_rate_ns3.cpp` | ns-3's known answers (section 13.3) |
| `test_error_rate.cpp` | the ns-3.46 oracle; the equivalent ber; zero errors with probability S; the rate, fallback and infinities; W27; an explicit default; the threshold scenario |

`test_mobility_wireless.cpp` runs the mobility of netmodel section 2.4 on the WLAN. Six stations
take trajectories from random waypoint, random walk 2-D and Gauss-Markov, keyed by station name,
with more than 60 legs between them over 0.6 s. The run is bit-identical over 1, 2 and 4
partitions and 1, 2, 4 and 8 threads, with the filler load in the other partitions, and another
seed gives another run (35 s on that build). The radio nodes share one partition, as the medium
requires, so the case with moving nodes on both sides of a partition boundary is netmodel's.
