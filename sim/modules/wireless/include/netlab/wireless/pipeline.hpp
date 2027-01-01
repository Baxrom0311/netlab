#pragma once
// The radio transceiver pipeline as an ordered sequence of *named, independently replaceable*
// stages, evaluated per (transmitter, receiver, channel) triple.
//
// The stage set, its order and the division of labour between the stages are the reference
// simulator's (MEASURED: the transmitter module of its WLAN station node model carries its
// pipeline stage models in the attribute order rxgroup, txdel, closure, chanmatch, tagain,
// propdel, and the receiver module in the order ragain, power, bkgnoise, inoise, snr, ber,
// error, ecc; see sim/docs/wireless.md section 9, fact 1 and fact 2). The *behaviour* of each
// stage is this module's own, written from the physics and from IEEE 802.11, except `ber`, which
// is ported from the reference's wlan_ber.ps.c (finding W27; provenance in src/pipeline.cpp).
//
// The record passed between stages is netmodel::TransmissionData: netmodel owns the vocabulary
// of a radio transmission and its stage signature, this module owns the stage set the 802.11
// MAC runs on and the parts netmodel left open (antenna patterns, a receiver-group selection
// with distance and pathloss thresholds, a reception power threshold).
//
// Contracts of the individual stages are in sim/docs/wireless.md section 3. The invariant every
// stage must keep: a stage reads only the fields the stages before it wrote, writes only its
// own, and is a pure function of them plus the StageContext. No stage may read wall-clock time,
// iterate an unordered container, or hold state across transmissions.
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "netlab/core/time.hpp"
#include "netlab/netmodel/geometry.hpp"
#include "netlab/netmodel/pipeline.hpp"
#include "netlab/wireless/antenna.hpp"
#include "netlab/wireless/error_rate.hpp"
#include "netlab/wireless/propagation.hpp"

namespace netlab::wireless {

using netmodel::ChannelRef;
using netmodel::MatchStatus;
using netmodel::ModulationCurve;
using netmodel::ModulationTable;
using netmodel::RxChannelAttrs;
using netmodel::Stage;
using netmodel::StageContext;
using netmodel::TransmissionData;
using netmodel::TxChannelAttrs;

// ---- stage identity --------------------------------------------------------------------------

// The fourteen stages in evaluation order. `RxGroup` has a different signature from the other
// thirteen (it answers with a set of receivers rather than updating one record), which is why it
// is held separately in RadioPipeline.
enum class StageId : std::uint8_t {
    RxGroup = 0,
    TxDel,
    Closure,
    ChanMatch,
    TaGain,
    PropDel,
    RaGain,
    Power,
    BkgNoise,
    INoise,
    Snr,
    Ber,
    Error,
    Ecc,
};
inline constexpr std::size_t kStageCount = 14;

// The reference's own stage-model attribute names, which are also the names `replace` accepts.
std::string_view stage_name(StageId s);
std::optional<StageId> stage_from_name(std::string_view name);
// True for the six stages the reference configures on the transmitter module.
bool stage_is_transmitter_side(StageId s);
// Position in the evaluation order, 0..13.
constexpr std::size_t stage_order(StageId s) { return static_cast<std::size_t>(s); }

// ---- per-module antenna mounting -------------------------------------------------------------

struct ModuleRef {
    netmodel::NodeIndex node = netmodel::kNone;
    netmodel::ModuleIndex module = netmodel::kNone;
    constexpr auto operator<=>(const ModuleRef&) const = default;
};
inline ModuleRef module_of(const ChannelRef& c) { return ModuleRef{c.node, c.module}; }

struct AntennaMount {
    AntennaPattern pattern = AntennaPattern::isotropic();
    AntennaOrientation orientation{};
};

// Antennas by module. A module with no entry is isotropic at 0 dB, which is what every 802.11
// station in this module gets unless a scenario says otherwise. Ordered map: the gain stages
// must never depend on insertion or hash order.
class AntennaRegistry {
public:
    void set(ModuleRef m, AntennaMount a) { mounts_[m] = std::move(a); }
    const AntennaMount* find(ModuleRef m) const;
    std::size_t size() const { return mounts_.size(); }

private:
    std::map<ModuleRef, AntennaMount> mounts_;
};

// ---- receiver-group selection ----------------------------------------------------------------

// MEASURED (fact 3): the reference's receiver-group configuration offers a distance threshold, a
// pathloss threshold, a choice of requiring both or either, and an explicit include/exclude for
// the receivers of the transmitting node, whose shipped default is "Consider" (include).
enum class GroupMatch : std::uint8_t { DistanceAndPathloss = 0, DistanceOrPathloss };

struct RxGroupCriteria {
    // ADAPTED FROM THE REFERENCE (finding W18), `wlan_rxgroup.ps.c:116-120`: "Station should not
    // hear its own transmission." The WLAN model's receiver-group stage returns OPC_FALSE
    // unconditionally when the transmitter's and the receiver's nodes are the same, so a station's
    // own transmission never enters its own receiver group and never reaches its own receiver.
    // The shipped "Consider" default this used to carry belongs to the `rx_group_config` utility
    // object, which the reference consults INSTEAD of the stage (finding W24).
    bool include_same_node = false;
    // Infinity disables the distance test; the pathloss test is disabled by a non-finite value.
    double max_distance_m = std::numeric_limits<double>::infinity();
    double max_pathloss_db = std::numeric_limits<double>::infinity();
    GroupMatch match = GroupMatch::DistanceAndPathloss;
    // Frequency at which the pathloss threshold is evaluated, in Hz. 0 means "take it from the
    // transmitter channel's band centre".
    double pathloss_frequency_hz = 0.0;
    // MEASURED (finding W13 -- sorry, W16): after the channel assignments are final the reference
    // calls `wlan_rxgroup_reduce` (`wireless_lan/wlan_support.ex.c:634-805`) and drops from the
    // transmitter's receiver group every receiver whose frequency band does not overlap its own,
    // "which we can neither interfere nor communicate with, for simulation efficiency purposes".
    // The test is at `:728`:
    //
    //      if (tx_min_freq + tx_bandwidth > rx_min_freq && rx_min_freq + rx_bandwidth > tx_min_freq)
    //
    // with both bandwidths read in KHz and divided by 1000 so that they are in the min
    // frequency's units; this module keeps both in Hz, so the comparison is the same.
    bool prune_non_overlapping = true;
    // The reference skips the pruning entirely when the network contains an `rx_group_config`
    // utility object (`:671-693`, the count cached in a `static int` so the search happens once
    // per image), relying on the user's configuration instead. This module has no such object;
    // the flag is the seam, and `wireless.md` fact 3 records those criteria.
    bool rx_group_config_present = false;
    // A non-overlapping receiver is kept anyway when its node or ours has roaming enabled, since
    // either may change channel mid-run (`:736-781`). This module's own MAC implements no roaming,
    // so the predicates are empty and nothing is exempt; they are the seam for when it does. The
    // reference's MAC (refport) roams, and calls `wlan_rxgroup_reduce` itself with the exemptions
    // in place, so `refport::install_wlan_stages` turns this pruning off (finding W60).
    std::function<bool(const ChannelRef&)> roaming_rx;
    bool roaming_tx = false;
    bool operator==(const RxGroupCriteria&) const = delete;
};

// What a receiver-group stage is handed: the transmitter channel, its attributes, the positions
// of everything at the evaluation time, and every radio receiver channel of the network sorted
// by ChannelRef.
struct RxGroupQuery {
    ChannelRef tx;
    const TxChannelAttrs* tx_attrs = nullptr;
    Position tx_pos;
    SimTime now;
    std::span<const ChannelRef> all_rx;
    // The network's placement on the earth, or null (WirelessShared::earth_anchor, finding W63).
    const netmodel::EarthAnchor* earth = nullptr;
    // Position of a receiver channel's node at `now`.
    std::function<Position(const ChannelRef&)> position_of;
    // Attributes of a receiver channel.
    std::function<const RxChannelAttrs*(const ChannelRef&)> attrs_of;
};

// Answers with the candidate receiver channels, sorted by ChannelRef (the order the medium then
// evaluates them in, so it is part of the determinism contract).
using RxGroupStage = std::function<std::vector<ChannelRef>(const RxGroupQuery&)>;

// ---- the pipeline ----------------------------------------------------------------------------

struct PipelineDefaults {
    RxGroupCriteria group{};
    const AntennaRegistry* antennas = nullptr;
    // Receptions whose received power never reaches this are not accepted by `ecc`, whatever
    // their bit-error ratio. MEASURED (fact 7): the reference reads it from the MAC attribute
    // "Packet Reception-Power Threshold" in dBm, converts with 10^(dBm/10)/1000, and copies it
    // into the RECEIVER CHANNEL's own state, so it is per receiver rather than per network.
    // `rx_power_threshold_of` is that per-receiver lookup; this value is the fallback for a
    // receiver it does not know. WirelessShared installs a lookup over its radio registry, so a
    // station built by WlanBuilder gets the threshold of its own attribute.
    double rx_power_threshold_w = 0.0;
    std::function<double(const ChannelRef&)> rx_power_threshold_of;
    // Closure: a hard range beyond which two radios do not interact at all.
    double max_range_m = std::numeric_limits<double>::infinity();
    // Spherical-Earth horizon test when both altitudes are above 0.
    bool earth_line_of_sight = false;
    // Path loss, shadowing and fading in the `power` stage (propagation.hpp, wireless.md section
    // 12). The default is the reference's own stage, and then `power` is netmodel's radio_power.
    propagation::Config propagation{};
    // The run's seed, node positions and shadowing memo. WirelessShared::install_standard_pipeline
    // fills it; a pipeline built without it uses seed 1 and the TransmissionData positions.
    std::function<propagation::RunContext*()> propagation_run;
    // The frame error model in the `ber` stage (error_rate.hpp, wireless.md section 13). The
    // default is the reference's own stage, and then `ber` is stages::wlan_ber, the port of
    // wlan_ber.ps.c (finding W27).
    error_rate::Config error_rate{};
};

// Thirteen Stage slots plus the receiver-group stage. Copyable, so a scenario can take the
// standard pipeline and replace one stage.
class RadioPipeline {
public:
    // The default stage set of this module.
    static RadioPipeline standard(const PipelineDefaults& d = {});

    // Replace one stage. Refuses StageId::RxGroup (use set_rxgroup), an empty stage, and an
    // unknown name.
    std::expected<void, std::string> replace(StageId s, Stage fn);
    std::expected<void, std::string> replace(std::string_view name, Stage fn);
    void set_rxgroup(RxGroupStage fn) { rxgroup_ = std::move(fn); }

    // A stage is always present in a pipeline built by `standard`; a default-constructed
    // RadioPipeline has none and `complete()` is false.
    const Stage& stage(StageId s) const;
    const RxGroupStage& rxgroup() const { return rxgroup_; }
    // The criteria `standard` built the receiver-group stage from, so that a scenario can change
    // one of them and rebuild it (`set_rxgroup(stages::rxgroup(c))`). A pipeline whose stage was
    // set by `set_rxgroup` still answers with the criteria `standard` was given.
    const RxGroupCriteria& rxgroup_criteria() const { return group_; }
    bool complete() const;

    // ---- the phases the medium drives --------------------------------------------------------
    // Each phase runs its stages strictly in StageId order. They are separate calls because the
    // reference evaluates them at different *times*: the transmitter-side chain when the
    // transmission starts, the receiver prologue when the first bit arrives, the segment chain
    // every time the interference set at the receiver changes, and `ecc` when the last bit
    // arrives.

    // txdel. Writes tx_delay (and the caller derives end_tx).
    void run_txdel(TransmissionData& td, const StageContext& c) const;
    // closure, chanmatch, tagain, propdel. Stops early when closure fails or the channel match
    // is Ignore, exactly as the reference's per-stage statistics imply (fact 2): only the
    // channels that pass closure reach chanmatch.
    void run_tx_side(TransmissionData& td, const StageContext& c) const;
    // ragain, power, bkgnoise: once per reception, when its first bit arrives.
    void run_rx_prologue(TransmissionData& td, const StageContext& c) const;
    // inoise, snr, ber, error: once per segment. `segment_bits` must already hold the bits this
    // segment covers.
    void run_segment(TransmissionData& td, const StageContext& c) const;
    // ecc: once, when the last bit arrives.
    void run_ecc(TransmissionData& td, const StageContext& c) const;

private:
    std::vector<Stage> stages_{kStageCount};  // index 0 (RxGroup) unused
    RxGroupStage rxgroup_;
    RxGroupCriteria group_{};
};

// ---- the default stage implementations -------------------------------------------------------
// Each is public so a test can exercise one stage in isolation and a scenario can keep twelve
// stages and swap the thirteenth.
namespace stages {

// Every radio receiver channel of the network, filtered by `crit`: same-node exclusion, a
// distance threshold and a free-space pathloss threshold combined with AND or OR. Sorted by
// ChannelRef.
RxGroupStage rxgroup(RxGroupCriteria crit);

// size / the frame's own rate (`frame_rate_bps`: the rate the frame carries, else the transmitter
// channel's), in exact picoseconds (netmodel's 128-bit integer arithmetic for integral rates).
// Writes tx_delay. ADAPTED FROM THE REFERENCE, `pipeline_stages/wlan_txdel.ps.c:50-61`: `Tx Data
// Rate` from the packet, `op_pk_total_size_get`, `tx_delay = pklen / tx_drate`; its congestion
// area branch is not taken here. Findings W41 and W42: the charged size is at the frame's rate.
Stage txdel();

// closure == distance <= max_range, and when `earth_line_of_sight` and both altitudes are above
// zero, the spherical-Earth horizon test d <= sqrt(2 R h1) + sqrt(2 R h2).
Stage closure(double max_range_m, bool earth_line_of_sight);

// Ignore when the bands do not overlap at all; Valid when they overlap and the data rate,
// spreading code and modulation agree and the receiver accepts the packet's format; Noise when
// they overlap but something else does not match. Writes match.
//
// A receiver of the TRANSMITTING node is always Noise, never Valid: a half-duplex radio cannot
// decode while its own transmitter is driving the antenna. It still sees the power, which is
// what makes a station's own transmission show up in its carrier sense, and that is why the
// receiver group includes same-node receivers at all. [INFERRED, not measured: the reference's
// `wlan_chanmatch` is compiled into its kernel, so only the consequence could be observed -
// that its stations do not set their own NAV from their own frames. See wireless.md 8.]
Stage chanmatch();

// Gain of the transmitter's antenna towards the receiver's position at start_tx. 0 dB when the
// transmitter has no pattern or `antennas` is null. Writes tx_gain_db.
Stage tagain(const AntennaRegistry* antennas);

// distance / c at start_tx and at end_tx, so a moving pair gets both. Writes distance_m,
// end_distance_m, prop_delay, end_prop_delay.
Stage propdel();

// Gain of the receiver's antenna towards the transmitter's position at start_tx. Writes
// rx_gain_db.
Stage ragain(const AntennaRegistry* antennas);

// Friis free-space received power at the transmitter band's centre frequency, scaled by the
// fraction of the transmitter band that lies inside the receiver band. Writes rcvd_power_w.
Stage power();

// noise_figure * k_B * 290 K * B + 1e-26 W/Hz * B. Writes bkg_noise_w.
Stage bkgnoise();

// The medium fills noise_accum_w before calling the segment chain (it is the only party that
// knows the other receptions in progress); this stage is the documented hook that may rescale
// or floor it. The default leaves it untouched.
Stage inoise();

// 10 log10(rcvd_power / (bkg_noise + noise_accum)). Writes snr_db.
Stage snr();

// The reference's `wlan_ber.ps.c` (finding W27): the curve is chosen by the rate the frame was
// sent at - `frame_rate_bps` - and read at snr_db plus that rate's processing gain. The receiver's `modulation` and `processing_gain_db` are not read, as the reference's
// stage reads neither. Writes ber. ber() is the same stage.
Stage wlan_ber();
Stage ber();
// The curve wlan_ber reads at a rate: dpsk, except cck_55 at 5.x and cck_11 at 11.x Mbit/s,
// bpsk at 6 and 9, qpsk at 12 and 18, qam16 at 24 and 36, qam64 at 48 and 54; the slot is the
// whole number of Mbit/s modulo 55.
std::string_view wlan_modulation_name(double data_rate_bps);
// 10 log10(11e6 / rate) below 6 Mbit/s and at exactly 11 Mbit/s, 0 otherwise.
double wlan_processing_gain_db(double data_rate_bps);
// The rate a transmission was sent at (finding W47): the frame's `tx_data_rate` field, which the
// WLAN MAC sets on every frame - a control frame of an 11 Mbit/s station goes out at its control
// rate - and otherwise the transmitter channel's data rate, as the reference's txdel stage falls
// back to for a packet without the field. 0 when neither is known.
double frame_rate_bps(const TransmissionData& td, const StageContext& c);

// Binomial(segment_bits, ber) drawn from the receiver channel's own RNG stream, accumulated
// into num_errors; actual_ber is num_errors / size_bits.
Stage error();

// accept = match == Valid && !node_failed && received power >= the reception power threshold &&
// num_errors / size_bits <= the receiver's ecc threshold. The threshold is the receiver's own
// when `threshold_of` answers for it, and `rx_power_threshold_w` otherwise. `node_failed` is the
// kernel's OPC_TDA_RA_ND_FAIL, which `wlan_ecc.ps.c:61-63` reads ("Do not accept packets that were
// received when the node was disabled"); the radio receiver sets it when the node was disabled at
// any instant of the reception (finding K152), and the power stage has already made a frame
// noise whose first bit found the node disabled (`wlan_power.ps.c:144-149`).
Stage ecc(double rx_power_threshold_w,
          std::function<double(const ChannelRef&)> threshold_of = {});

// ---- helpers the stages and the tests share --------------------------------------------------

// Free-space pathloss in dB at `distance_m` and `frequency_hz`: 20 log10(4 pi d / lambda).
// 0 dB at distance 0 (the Friis formula has no near field).
double free_space_pathloss_db(double distance_m, double frequency_hz);
// Centre frequency of a band given as (min frequency, bandwidth), both in Hz.
double band_centre_hz(double min_frequency_hz, double bandwidth_hz);
// The modulation table every wireless scenario starts from: the reference's nineteen shipped
// curves (netmodel::ModulationTable::reference), plus netmodel's textbook `fsk`, the one name of
// its textbook set the reference does not ship.
// MEASURED (fact 4): the reference's WLAN station uses `dpsk` on both its transmitter and its
// receiver channel, not the kernel's `bpsk` default, so that is this module's default too.
inline constexpr std::string_view kDefaultModulation = "dpsk";
ModulationTable standard_modulations();

}  // namespace stages
}  // namespace netlab::wireless
