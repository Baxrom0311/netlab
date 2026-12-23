#include "netlab/wireless/pipeline.hpp"
#include "netlab/wireless/frames.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace netlab::wireless {
namespace {

struct NameRow {
    StageId id;
    std::string_view name;
    bool tx_side;
};

// The reference's own stage-model attribute names, in its own order (MEASURED, fact 1/fact 2).
constexpr NameRow kNames[kStageCount] = {
    {StageId::RxGroup, "rxgroup", true},   {StageId::TxDel, "txdel", true},
    {StageId::Closure, "closure", true},   {StageId::ChanMatch, "chanmatch", true},
    {StageId::TaGain, "tagain", true},     {StageId::PropDel, "propdel", true},
    {StageId::RaGain, "ragain", false},    {StageId::Power, "power", false},
    {StageId::BkgNoise, "bkgnoise", false},{StageId::INoise, "inoise", false},
    {StageId::Snr, "snr", false},          {StageId::Ber, "ber", false},
    {StageId::Error, "error", false},      {StageId::Ecc, "ecc", false},
};

const Stage& empty_stage() {
    static const Stage s{};
    return s;
}

}  // namespace

std::string_view stage_name(StageId s) { return kNames[static_cast<std::size_t>(s)].name; }

std::optional<StageId> stage_from_name(std::string_view name) {
    for (const auto& r : kNames)
        if (r.name == name) return r.id;
    return std::nullopt;
}

bool stage_is_transmitter_side(StageId s) { return kNames[static_cast<std::size_t>(s)].tx_side; }

const AntennaMount* AntennaRegistry::find(ModuleRef m) const {
    const auto it = mounts_.find(m);
    return it == mounts_.end() ? nullptr : &it->second;
}

// ---- RadioPipeline ---------------------------------------------------------------------------

RadioPipeline RadioPipeline::standard(const PipelineDefaults& d) {
    RadioPipeline p;
    p.rxgroup_ = stages::rxgroup(d.group);
    // The stages whose behaviour netmodel already implements and tests are taken from there
    // rather than written a second time; the four this module changes or adds are its own.
    p.stages_[stage_order(StageId::TxDel)] = netmodel::stages::radio_txdel();
    p.stages_[stage_order(StageId::Closure)] = stages::closure(d.max_range_m, d.earth_line_of_sight);
    p.stages_[stage_order(StageId::ChanMatch)] = stages::chanmatch();
    p.stages_[stage_order(StageId::TaGain)] = stages::tagain(d.antennas);
    p.stages_[stage_order(StageId::PropDel)] = netmodel::stages::radio_propdel();
    p.stages_[stage_order(StageId::RaGain)] = stages::ragain(d.antennas);
    // propagation::power_stage returns netmodel::stages::radio_power() itself for the default
    // (reference) configuration, so a pipeline that sets nothing is the one it always was.
    p.stages_[stage_order(StageId::Power)] = propagation::power_stage(d.propagation, d.propagation_run);
    p.stages_[stage_order(StageId::BkgNoise)] = netmodel::stages::radio_bkgnoise();
    p.stages_[stage_order(StageId::INoise)] = stages::inoise();
    p.stages_[stage_order(StageId::Snr)] = netmodel::stages::radio_snr();
    // error_rate::ber_stage returns stages::wlan_ber() - the reference's wlan_ber.ps.c, ported -
    // for the default (reference) configuration, as power_stage does for the power stage.
    p.stages_[stage_order(StageId::Ber)] = error_rate::ber_stage(d.error_rate);
    p.stages_[stage_order(StageId::Error)] = netmodel::stages::radio_error();
    p.stages_[stage_order(StageId::Ecc)] = stages::ecc(d.rx_power_threshold_w, d.rx_power_threshold_of);
    return p;
}

std::expected<void, std::string> RadioPipeline::replace(StageId s, Stage fn) {
    if (s == StageId::RxGroup)
        return std::unexpected("the rxgroup stage has its own signature: use set_rxgroup");
    if (!fn) return std::unexpected(std::string("stage ") + std::string(stage_name(s)) + " must not be empty");
    stages_[stage_order(s)] = std::move(fn);
    return {};
}

std::expected<void, std::string> RadioPipeline::replace(std::string_view name, Stage fn) {
    const auto id = stage_from_name(name);
    if (!id) return std::unexpected("unknown radio pipeline stage '" + std::string(name) + "'");
    return replace(*id, std::move(fn));
}

const Stage& RadioPipeline::stage(StageId s) const {
    if (s == StageId::RxGroup) return empty_stage();
    return stages_[stage_order(s)];
}

bool RadioPipeline::complete() const {
    if (!rxgroup_) return false;
    for (std::size_t i = 1; i < kStageCount; ++i)
        if (!stages_[i]) return false;
    return true;
}

void RadioPipeline::run_txdel(TransmissionData& td, const StageContext& c) const {
    if (const auto& s = stage(StageId::TxDel)) s(td, c);
}

void RadioPipeline::run_tx_side(TransmissionData& td, const StageContext& c) const {
    if (const auto& s = stage(StageId::Closure)) s(td, c);
    if (!td.closure) return;
    if (const auto& s = stage(StageId::ChanMatch)) s(td, c);
    if (td.match == MatchStatus::Ignore) return;
    if (const auto& s = stage(StageId::TaGain)) s(td, c);
    if (const auto& s = stage(StageId::PropDel)) s(td, c);
}

void RadioPipeline::run_rx_prologue(TransmissionData& td, const StageContext& c) const {
    if (const auto& s = stage(StageId::RaGain)) s(td, c);
    if (const auto& s = stage(StageId::Power)) s(td, c);
    if (const auto& s = stage(StageId::BkgNoise)) s(td, c);
}

void RadioPipeline::run_segment(TransmissionData& td, const StageContext& c) const {
    if (const auto& s = stage(StageId::INoise)) s(td, c);
    if (const auto& s = stage(StageId::Snr)) s(td, c);
    if (const auto& s = stage(StageId::Ber)) s(td, c);
    if (const auto& s = stage(StageId::Error)) s(td, c);
}

void RadioPipeline::run_ecc(TransmissionData& td, const StageContext& c) const {
    if (const auto& s = stage(StageId::Ecc)) s(td, c);
}

// ---- the default stages ----------------------------------------------------------------------

namespace stages {

double band_centre_hz(double min_frequency_hz, double bandwidth_hz) {
    return min_frequency_hz + bandwidth_hz / 2.0;
}

double free_space_pathloss_db(double distance_m, double frequency_hz) {
    if (!(distance_m > 0.0) || !(frequency_hz > 0.0)) return 0.0;
    // Finding W21: the reference's radio stages use 3.0E+08, not the physical constant.
    const double lambda = netmodel::kReferencePropagationVelocity / frequency_hz;
    return 20.0 * std::log10(4.0 * std::numbers::pi * distance_m / lambda);
}

ModulationTable standard_modulations() {
    // The reference's own shipped curves, plus any name of netmodel's textbook set the reference
    // does not ship (only `fsk`), so that a scenario naming one still attaches.
    ModulationTable t = ModulationTable::reference();
    for (const char* n : {"bpsk", "qpsk", "msk", "dpsk", "fsk", "qam16", "qam64"})
        if (!t.find(n))
            if (auto c = netmodel::ModulationCurve::theoretical(n)) t.add(n, std::move(*c));
    return t;
}

// ---- wlan_ber ----------------------------------------------------------------------------------
//
// PROVENANCE. Ported from the reference's `wlan_ber.ps.c` (OPNET Modeler 14.5.A,
// models/std/wireless_lan, copied to ~/opnet_std/pipeline_stages/; Copyright 1993-2008 OPNET
// Technologies, Inc.; used under the permission recorded in sim/CONTRACT.md). Line numbers below
// are that file's. Changed: the reference's lazily built, mutex-guarded static array of
// Modulation_Handle (`:93-140`) is a constexpr table of names looked up in the scenario's
// ModulationTable, whose standard content is the reference's own curves; the kernel's
// op_tbl_mod_ber is ModulationCurve::ber on a sampled curve, whose lookup rule was MEASURED; a
// curve name the table does not hold gives ber 0 where the reference would dereference a null
// handle; a NaN or negative rate reads the dpsk slot where the reference's (int) cast is undefined.

std::string_view wlan_modulation_name(double data_rate_bps) {
    // `:31` WLANC_HIGHEST_DRATE_IN_MBPS 54; `:116-117` every slot dpsk; `:122-133` the others.
    constexpr int kHighest = 54;
    static constexpr auto kSlots = [] {
        std::array<std::string_view, kHighest + 1> a{};
        a.fill("dpsk");
        a[5] = "cck_55";
        a[11] = "cck_11";
        a[6] = "bpsk";   // 802.11a rates, `:125-133`
        a[9] = "bpsk";
        a[12] = "qpsk";
        a[18] = "qpsk";
        a[24] = "qam16";
        a[36] = "qam16";
        a[48] = "qam64";
        a[54] = "qam64";
        return a;
    }();
    // `:145`: (int) (data_rate / 1000000.0) % (WLANC_HIGHEST_DRATE_IN_MBPS + 1).
    const double mbps = data_rate_bps / 1000000.0;
    if (!(mbps >= 0.0) || mbps >= 2147483648.0) return kSlots[0];  // the (int) cast would be undefined
    return kSlots[static_cast<std::size_t>(static_cast<int>(mbps) % (kHighest + 1))];
}

double wlan_processing_gain_db(double data_rate_bps) {
    // `:61-73`: 802.11/11b rates gain 10 log10 (chip rate / rate), the chip rate being
    // WLANC_11b_CHIP_RATE 11000000.0 (std/include/wlan_support.h:96); OFDM rates gain 0.
    constexpr double kChipRate = 11000000.0;
    if (data_rate_bps < 6000000.0 || data_rate_bps == 11000000.0) return 10 * std::log10(kChipRate / data_rate_bps);
    return 0.0;
}

double frame_rate_bps(const TransmissionData& td, const StageContext& c) {
    if (c.packet != nullptr && c.packet->valid()) {
        const bool control = c.packet->format() && c.packet->format()->name() == fmt_name::kWlanControl;
        const auto r = c.packet->get_uint(control ? cfd::kTxDataRate : fd::kTxDataRate);
        if (r && *r > 0) return static_cast<double>(*r);
    }
    return td.tx_attrs ? td.tx_attrs->data_rate_bps : 0.0;
}

Stage wlan_ber() {
    return [](TransmissionData& td, const StageContext& c) {
        // `:52` the SNR; `:56` OPC_TDA_RA_TX_DRATE, the rate the packet was SENT at, which
        // `wlan_txdel.ps.c:50-66` copies from the frame's `Tx Data Rate` field (finding W47): a
        // control frame of an 11 Mbit/s station is judged at its 1 Mbit/s control rate.
        const double data_rate = frame_rate_bps(td, c);
        const ModulationCurve* curve = c.modulations ? c.modulations->find(wlan_modulation_name(data_rate)) : nullptr;
        if (!curve) {
            td.ber = 0.0;
            return;
        }
        // `:76` eff_snr = snr + proc_gain; `:79` op_tbl_mod_ber; `:82` OPC_TDA_RA_BER.
        td.ber = curve->ber(td.snr_db + wlan_processing_gain_db(data_rate));
    };
}

RxGroupStage rxgroup(RxGroupCriteria crit) {
    return [crit](const RxGroupQuery& q) {
        std::vector<ChannelRef> out;
        const bool test_distance = std::isfinite(crit.max_distance_m);
        const bool test_pathloss = std::isfinite(crit.max_pathloss_db);
        double freq = crit.pathloss_frequency_hz;
        if (!(freq > 0.0) && q.tx_attrs)
            freq = band_centre_hz(q.tx_attrs->min_frequency_hz, q.tx_attrs->bandwidth_hz);
        for (const ChannelRef& rx : q.all_rx) {
            if (!crit.include_same_node && rx.node == q.tx.node) continue;
            if (rx.node == q.tx.node && rx.module == q.tx.module && rx.channel == q.tx.channel) continue;
            // ADAPTED FROM THE REFERENCE (finding W16), `wlan_rxgroup_reduce`
            // (`wireless_lan/wlan_support.ex.c:634-805`): a receiver whose band does not overlap
            // the transmitter's is dropped from the group, unless a dynamic receiver-group
            // configuration object exists or roaming could move either node's channel.
            if (crit.prune_non_overlapping && !crit.rx_group_config_present && q.tx_attrs != nullptr) {
                const RxChannelAttrs* ra = q.attrs_of ? q.attrs_of(rx) : nullptr;
                if (ra != nullptr && q.tx_attrs->bandwidth_hz > 0.0 && ra->bandwidth_hz > 0.0) {
                    const double tx_min = q.tx_attrs->min_frequency_hz;
                    const double tx_bw = q.tx_attrs->bandwidth_hz;
                    const double rx_min = ra->min_frequency_hz;
                    const double rx_bw = ra->bandwidth_hz;
                    const bool overlap = tx_min + tx_bw > rx_min && rx_min + rx_bw > tx_min;
                    const bool roams = crit.roaming_tx || (crit.roaming_rx && crit.roaming_rx(rx));
                    if (!overlap && !roams) continue;
                }
            }
            if (test_distance || test_pathloss) {
                const Position rp = q.position_of ? q.position_of(rx) : Position{};
                const double d = netmodel::distance(q.tx_pos, rp);
                const bool d_ok = !test_distance || d <= crit.max_distance_m;
                const bool l_ok = !test_pathloss || free_space_pathloss_db(d, freq) <= crit.max_pathloss_db;
                const bool ok = (crit.match == GroupMatch::DistanceAndPathloss) ? (d_ok && l_ok) : (d_ok || l_ok);
                if (!ok) continue;
            }
            out.push_back(rx);
        }
        // `all_rx` is already sorted by ChannelRef and the filter preserves order, but the
        // determinism contract is stated here rather than assumed.
        std::sort(out.begin(), out.end());
        return out;
    };
}

Stage txdel() { return netmodel::stages::radio_txdel(); }

Stage closure(double max_range_m, bool earth_line_of_sight) {
    return netmodel::stages::radio_closure(max_range_m, earth_line_of_sight);
}

Stage chanmatch() {
    return [](TransmissionData& td, const StageContext&) {
        // ADAPTED FROM THE REFERENCE (finding W20), `wlan_chanmatch.ps.c:29-57`: the WLAN model
        // overrides the stage to read FOUR attributes and no others -- the two frequencies and the
        // two bandwidths. Non-overlapping bands are ignored, unequal frequency or bandwidth is
        // noise, anything else is valid. It is NOT `dra_chanmatch`, whose noise test also compares
        // the data rate, the spreading code and the modulation (`dra_chanmatch.ps.c:55`), and that
        // is deliberate: 802.11 sends control frames at a basic rate while the station's data rate
        // is higher, so a rate test would make every such frame noise.
        const auto* tx = td.tx_attrs;
        const auto* rx = td.rx_attrs;
        if (!tx || !rx) {
            td.match = MatchStatus::Ignore;
            return;
        }
        if (netmodel::stages::band_overlap(tx->min_frequency_hz, tx->bandwidth_hz, rx->min_frequency_hz,
                                           rx->bandwidth_hz) <= 0.0) {
            td.match = MatchStatus::Ignore;
            return;
        }
        const bool same_band = tx->min_frequency_hz == rx->min_frequency_hz && tx->bandwidth_hz == rx->bandwidth_hz;
        td.match = same_band ? MatchStatus::Valid : MatchStatus::Noise;
        // Finding W18: the same-node demotion that used to sit here is gone. `wlan_chanmatch` has
        // no same-node test of any kind, because `wlan_rxgroup` has already excluded the station's
        // own transmission from its own receiver group; demoting it to Noise here put its power
        // into the receiver's accumulation, where the reference has none of it. The MAC learns
        // that it was transmitting from its own transmitter-busy statistic, not from hearing
        // itself (`WlanMac::self_overlap_`).
    };
}

Stage tagain(const AntennaRegistry* antennas) {
    return [antennas](TransmissionData& td, const StageContext&) {
        td.tx_gain_db = 0.0;
        if (!antennas) return;
        if (const AntennaMount* m = antennas->find(ModuleRef{td.tx.node, td.tx.module}))
            td.tx_gain_db = antenna_gain_db(m->pattern, m->orientation, td.tx_pos, td.rx_pos);
    };
}

Stage propdel() { return netmodel::stages::radio_propdel(); }

Stage ragain(const AntennaRegistry* antennas) {
    return [antennas](TransmissionData& td, const StageContext&) {
        td.rx_gain_db = 0.0;
        if (!antennas) return;
        if (const AntennaMount* m = antennas->find(ModuleRef{td.rx.node, td.rx.module}))
            td.rx_gain_db = antenna_gain_db(m->pattern, m->orientation, td.rx_pos, td.tx_pos);
    };
}

Stage power() { return netmodel::stages::radio_power(); }
Stage bkgnoise() { return netmodel::stages::radio_bkgnoise(); }
Stage inoise() { return netmodel::stages::radio_inoise(); }
Stage snr() { return netmodel::stages::radio_snr(); }
Stage ber() { return wlan_ber(); }
Stage error() { return netmodel::stages::radio_error(); }

Stage ecc(double rx_power_threshold_w, std::function<double(const ChannelRef&)> threshold_of) {
    return [rx_power_threshold_w, threshold_of = std::move(threshold_of)](
               TransmissionData& td, const StageContext&) {
        td.actual_ber = td.size_bits ? static_cast<double>(td.num_errors) / static_cast<double>(td.size_bits) : 0.0;
        const double thresh = td.rx_attrs ? td.rx_attrs->ecc_threshold : 0.0;
        const bool errors_ok = td.size_bits == 0 || td.actual_ber <= thresh;
        const double power_thresh = threshold_of ? threshold_of(td.rx) : rx_power_threshold_w;
        const bool power_ok = td.rcvd_power_w >= power_thresh;
        td.accept = td.match == MatchStatus::Valid && !td.node_failed && power_ok && errors_ok;
    };
}

}  // namespace stages
}  // namespace netlab::wireless
