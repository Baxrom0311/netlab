#include "netlab/wireless/medium.hpp"

#include <algorithm>
#include <cmath>
#include <mutex>
#include <utility>

#include "netlab/wireless/constants.hpp"
#include "netlab/wireless/frames.hpp"
#include "netlab/rng/name_key.hpp"

namespace netlab::wireless {

using namespace process::kp;
using process::IntrptType;
using process::StatScope;

namespace {


// Bits of a reception that have arrived by `now`: size * (now - start) / (end - start), in exact
// 128-bit integer arithmetic. The same formula netmodel uses, so a segment boundary falls on the
// same bit whichever medium drives the pipeline.
std::uint64_t bits_arrived(const TransmissionData& td, SimTime now) {
    const std::int64_t span = td.end_rx.ps() - td.start_rx.ps();
    if (span <= 0) return td.size_bits;
    std::int64_t elapsed = now.ps() - td.start_rx.ps();
    if (elapsed <= 0) return 0;
    if (elapsed >= span) return td.size_bits;
#if defined(__SIZEOF_INT128__)
    __extension__ using u128 = unsigned __int128;
    const auto n = static_cast<u128>(td.size_bits) * static_cast<u128>(elapsed);
    return static_cast<std::uint64_t>(n / static_cast<u128>(span));
#else
    return static_cast<std::uint64_t>(static_cast<long double>(td.size_bits) *
                                      static_cast<long double>(elapsed) / static_cast<long double>(span));
#endif
}

// Which format's `Accept` field a frame carries. Both WLAN formats declare one (fact 32).
std::string_view accept_field_of(const packet::Packet& pk) {
    const bool control = pk.format() && pk.format()->name() == fmt_name::kWlanControl;
    return control ? cfd::kAccept : fd::kAccept;
}

std::mutex g_instances_mu;
std::vector<WirelessShared*> g_instances;

// Every radio node must share the medium's partition. The transmitter reaches the medium with a
// FORCED remote interrupt and the medium reaches a receiver with a scheduled one whose delay is
// the propagation delay - a few nanoseconds, and a function of positions that move - so neither
// can be given a lookahead a conservative window could use. The kernel refuses both across a
// boundary, but it refuses them during the run: the forced one fails silently at the call site
// (its status is a KpStatus the caller has to look at), so a scenario built that way would
// otherwise produce a run with no radio traffic and no complaint. This checks it at INIT, before
// a single frame moves, and names the cause.
bool check_medium_partition(process::ProcessorModule& me, const WirelessShared& shared,
                            std::string_view model) {
    const process::ProcessorModule* medium = me.network().module(shared.medium());
    if (medium == nullptr || medium->partition() == me.partition()) return true;
    me.network().report({process::RunError::Kind::Kp, me.objid(),
                         std::string(model) +
                             ": this radio is in partition " + std::to_string(me.partition()) +
                             " but the radio medium is in partition " +
                             std::to_string(medium->partition()) +
                             "; every radio node must share the medium's partition (the "
                             "propagation delay gives a partition boundary no usable lookahead)",
                         me.now()});
    return false;
}

}  // namespace

// ---- WirelessShared --------------------------------------------------------------------------

std::optional<netmodel::EarthAnchor> earth_anchor_of(const process::Network& net) {
    constexpr process::ObjId kTop = 0;  // the top object, a fixed subnet (process/src/network.cpp)
    const auto number = [&](const char* name) -> std::optional<double> {
        const auto v = net.attr(kTop, name);
        if (!v) return std::nullopt;
        if (const auto* d = std::get_if<double>(&*v)) return *d;
        if (const auto* i = std::get_if<std::int64_t>(&*v)) return static_cast<double>(*i);
        return std::nullopt;
    };
    if (const auto g = net.attr(kTop, netmodel::kGridUnitAttr)) {
        const auto* s = std::get_if<std::string>(&*g);
        const auto* i = std::get_if<std::int64_t>(&*g);
        if ((s != nullptr && (*s == "degrees" || *s == "5")) || (i != nullptr && *i == 5))  // OPC_GRID_UNIT_DEG
            return netmodel::EarthAnchor{true, 0.0, 0.0};
    }
    const auto lat = number(netmodel::kCornerLatitudeAttr);
    const auto lon = number(netmodel::kCornerLongitudeAttr);
    if (!lat || !lon) return std::nullopt;
    return netmodel::EarthAnchor{false, *lat, *lon};
}

WirelessShared::WirelessShared() : modulations_(stages::standard_modulations()) {
    // The propagation model knows a node by its random stream key, the node's NAME's
    // (process::Network::stream_key), so that a link's shadowing and fading do not depend on the
    // order the nodes were created in (rng.md, "A stream is keyed by a name"). `node_key` hands
    // the key out and remembers whose it is; `position` is asked by that key. Before a network
    // is installed there is no name to ask for, and a node's object id stands for itself.
    prop_run_.node_key = [this](std::uint64_t node) {
        const std::uint64_t key = stream_key_of(static_cast<ObjId>(node));
        prop_node_of_key_[key] = static_cast<ObjId>(node);
        return key;
    };
    prop_run_.channel_key = [this](const ChannelRef& c) {
        return rng::sub_key(stream_key_of(static_cast<ObjId>(c.module)), 0x434841004E000000ULL + c.channel);
    };
    prop_run_.node_of_key = [this](std::uint64_t key) {
        const auto it = prop_node_of_key_.find(key);
        return it != prop_node_of_key_.end() ? static_cast<std::uint64_t>(it->second) : key;
    };
    prop_run_.position = [this](std::uint64_t key, SimTime t) {
        const auto it = prop_node_of_key_.find(key);
        return position_of_node(it != prop_node_of_key_.end() ? it->second : static_cast<ObjId>(key), t);
    };
    (void)install_standard_pipeline(PipelineDefaults{});
}

WirelessShared::~WirelessShared() {
    std::lock_guard lk(g_instances_mu);
    for (WirelessShared*& e : g_instances)
        if (e == this) e = nullptr;
}

std::expected<void, std::string> WirelessShared::install_standard_pipeline(PipelineDefaults d) {
    if (auto v = propagation::validate(d.propagation); !v) return v;
    if (auto v = error_rate::validate(d.error_rate); !v) return v;
    if (!d.propagation_run) d.propagation_run = [this] { return &prop_run_; };
    d.antennas = &antennas_;
    // The reception-power threshold is the RECEIVER's, not the network's (fact 7): the reference
    // copies each MAC's "Packet Reception-Power Threshold" into its own receiver channel's
    // state. Registering the lookup here is what makes a station built by WlanBuilder use its
    // own attribute instead of a single global number that nothing set.
    if (!d.rx_power_threshold_of) {
        const double fallback = d.rx_power_threshold_w;
        d.rx_power_threshold_of = [this, fallback](const ChannelRef& c) {
            const auto r = radio_of(c);
            if (!r) return fallback;
            const double t = radios_[*r].rx_power_threshold_w;
            return t > 0.0 ? t : fallback;
        };
    }
    pipeline_ = RadioPipeline::standard(d);
    return {};
}

void WirelessShared::reset() {
    radios_.clear();
    by_module_.clear();
    by_ref_.clear();
    all_rx_.clear();
    groups_.clear();
    by_channel_obj_.clear();
    rx_states_.clear();
    rx_rngs_.clear();
    prop_node_of_key_.clear();
    prop_run_.shadow_memo.clear();
    prop_run_.o2i_memo.clear();
    medium_ = process::kInvalidObjId;
    installed_in_ = nullptr;
    earth_.reset();
    reception_counter_ = 0;
    transmissions_ = receptions_begun_ = receptions_accepted_ = receptions_rejected_ = 0;
    pending_ = PendingTransmission{};
}

namespace {
// op_radio_txch_rxgroup_get / _set for the network this medium is installed in. Holds the
// network, not the medium: the medium is found through it at each call, so one destroyed or
// reset first is simply not found.
class MediumRadioService final : public process::RadioService {
public:
    explicit MediumRadioService(const process::Network& n) : net_(&n) {}
    process::KpResult<std::vector<ObjId>> rxgroup_get(ObjId txch, SimTime now) override {
        WirelessShared* w = WirelessShared::of(*net_);
        if (w == nullptr) return process::kp_fail(process::KpError::NotFound);
        return w->rxgroup_objects(txch, now);
    }
    process::KpStatus rxgroup_set(ObjId txch, const std::vector<ObjId>& rxchs) override {
        WirelessShared* w = WirelessShared::of(*net_);
        if (w == nullptr) return process::kp_fail(process::KpError::NotFound);
        return w->set_rxgroup_objects(txch, rxchs);
    }

private:
    const process::Network* net_;
};
}  // namespace

std::expected<void, std::string> WirelessShared::try_install(process::Network& net, WirelessShared& s) {
    if (s.installed_in_ != nullptr && s.installed_in_ != &net)
        return std::unexpected(
            "this WirelessShared is already installed in another network: its radio registry, "
            "receiver groups, reception state and per-receiver RNG streams would carry over into "
            "the new run. Use a fresh WirelessShared, or call reset() first.");
    std::int64_t handle = 0;
    {
        std::lock_guard lk(g_instances_mu);
        for (std::size_t i = 0; i < g_instances.size() && handle == 0; ++i)
            if (g_instances[i] == &s) handle = static_cast<std::int64_t>(i) + 1;
        // Reuse a slot a destroyed instance left behind, so the table cannot grow without bound
        // over a process that builds many scenarios in sequence.
        for (std::size_t i = 0; i < g_instances.size() && handle == 0; ++i)
            if (g_instances[i] == nullptr) {
                g_instances[i] = &s;
                handle = static_cast<std::int64_t>(i) + 1;
            }
        if (handle == 0) {
            g_instances.push_back(&s);
            handle = static_cast<std::int64_t>(g_instances.size());
        }
    }
    const bool first = s.installed_in_ == nullptr;
    s.installed_in_ = &net;
    s.set_seed(net.config().seed);
    net.set_sim_attr(kSimAttr, handle);
    if (first) {
        // Neither captures `s`: each finds the instance through the network, so a WirelessShared
        // destroyed or reset before the network is simply not found.
        net.before_start([](process::Network& n) -> process::KpStatus {
            WirelessShared* w = of(n);
            return w ? w->make_radio_objects(n) : process::KpStatus{};
        });
        process::Network* np = &net;
        net.set_radio_service(std::make_shared<MediumRadioService>(net));
        net.on_attr_set([np](ObjId obj, std::string_view name, const process::AttrValue& v) {
            const process::ObjType t = np->object(obj).type;
            if (t != process::ObjType::RaTxCh && t != process::ObjType::RaRxCh) return;
            WirelessShared* w = of(*np);
            if (w == nullptr) return;
            if (auto r = w->radio_of_channel_object(obj)) w->apply_channel_attr(*r, name, v);
        });
    }
    return {};
}

void WirelessShared::install(process::Network& net, WirelessShared& s) {
    if (auto r = try_install(net, s); !r)
        net.report({process::RunError::Kind::Kp, process::kInvalidObjId,
                    "WirelessShared::install: " + r.error(), SimTime{}});
}

WirelessShared* WirelessShared::of(const process::Network& net) {
    auto v = net.sim_attr(kSimAttr);
    if (!v) return nullptr;
    auto* i = std::get_if<std::int64_t>(&*v);
    if (i == nullptr || *i <= 0) return nullptr;
    const std::size_t index = static_cast<std::size_t>(*i - 1);
    std::lock_guard lk(g_instances_mu);
    if (index >= g_instances.size()) return nullptr;
    WirelessShared* found = g_instances[index];
    // The handle is an index into a process-wide table whose slots are REUSED once an instance is
    // destroyed, so a handle left in an old network's attributes can name a different, live
    // instance. Check that the instance agrees it belongs to this network: the alternative is a
    // run that silently drives somebody else's radio registry. `reset()` clears `installed_in_`,
    // so a reset instance fails this too, which is right - the old network's radios are gone.
    if (found != nullptr && found->installed_in_ != &net) return nullptr;
    return found;
}

std::size_t WirelessShared::add_radio(RadioRegistration r) {
    const std::size_t idx = radios_.size();
    radios_.push_back(std::move(r));
    const RadioRegistration& reg = radios_[idx];
    by_module_[{reg.module, reg.channel}] = idx;
    by_ref_[ChannelRef{reg.node, reg.module, reg.channel}] = idx;
    if (reg.rx) {
        all_rx_.push_back(ChannelRef{reg.node, reg.module, reg.channel});
        std::sort(all_rx_.begin(), all_rx_.end());
    }
    groups_.clear();
    return idx;
}

std::optional<std::size_t> WirelessShared::find_radio(ObjId m, std::uint32_t ch) const {
    const auto it = by_module_.find({m, ch});
    if (it == by_module_.end()) return std::nullopt;
    return it->second;
}

ChannelRef WirelessShared::ref_of(std::size_t radio) const {
    const RadioRegistration& r = radios_[radio];
    return ChannelRef{r.node, r.module, r.channel};
}

std::optional<std::size_t> WirelessShared::radio_of(const ChannelRef& c) const {
    const auto it = by_ref_.find(c);
    if (it == by_ref_.end()) return std::nullopt;
    return it->second;
}

Position WirelessShared::position_at(std::size_t radio, SimTime t) const {
    const RadioRegistration& r = radios_[radio];
    if (r.trajectory.empty()) return r.initial_position;
    return r.trajectory.at(t, r.initial_position);
}

Position WirelessShared::position_of_node(ObjId node, SimTime t) const {
    for (std::size_t i = 0; i < radios_.size(); ++i)
        if (radios_[i].node == node) return position_at(i, t);
    return Position{};
}

const std::vector<ChannelRef>& WirelessShared::receiver_group(std::size_t tx_radio, SimTime now) {
    const auto it = groups_.find(tx_radio);
    if (it != groups_.end()) return it->second;
    RxGroupQuery q;
    q.tx = ref_of(tx_radio);
    q.tx_attrs = radios_[tx_radio].tx ? &*radios_[tx_radio].tx : nullptr;
    q.tx_pos = position_at(tx_radio, now);
    q.earth = earth_anchor();
    q.now = now;
    q.all_rx = all_rx_;
    q.position_of = [this, now](const ChannelRef& c) {
        const auto r = radio_of(c);
        return r ? position_at(*r, now) : Position{};
    };
    q.attrs_of = [this](const ChannelRef& c) -> const RxChannelAttrs* {
        const auto r = radio_of(c);
        return (r && radios_[*r].rx) ? &*radios_[*r].rx : nullptr;
    };
    std::vector<ChannelRef> g;
    if (pipeline_.rxgroup()) g = pipeline_.rxgroup()(q);
    return groups_.emplace(tx_radio, std::move(g)).first->second;
}

void WirelessShared::set_receiver_group(std::size_t tx_radio, std::vector<ChannelRef> g) {
    std::sort(g.begin(), g.end());
    g.erase(std::unique(g.begin(), g.end()), g.end());
    groups_[tx_radio] = std::move(g);
}

process::KpResult<std::vector<ObjId>> WirelessShared::rxgroup_objects(ObjId txch, SimTime now) {
    const auto t = radio_of_channel_object(txch);
    if (!t || !radios_[*t].tx) return process::kp_fail(process::KpError::InvalidObject);
    std::vector<ObjId> out;
    for (const ChannelRef& c : receiver_group(*t, now))
        if (const auto r = radio_of(c); r && radios_[*r].channel_obj != process::kInvalidObjId)
            out.push_back(radios_[*r].channel_obj);
    return out;
}

process::KpStatus WirelessShared::set_rxgroup_objects(ObjId txch, const std::vector<ObjId>& rxchs) {
    const auto t = radio_of_channel_object(txch);
    if (!t || !radios_[*t].tx) return process::kp_fail(process::KpError::InvalidObject);
    std::vector<ChannelRef> g;
    g.reserve(rxchs.size());
    for (ObjId o : rxchs) {
        const auto r = radio_of_channel_object(o);
        if (!r || !radios_[*r].rx) return process::kp_fail(process::KpError::InvalidObject);
        g.push_back(ref_of(*r));
    }
    set_receiver_group(*t, std::move(g));
    return {};
}


std::optional<std::size_t> WirelessShared::radio_of_channel_object(ObjId ch) const {
    const auto it = by_channel_obj_.find(ch);
    if (it == by_channel_obj_.end()) return std::nullopt;
    return it->second;
}

namespace {
std::optional<double> as_double(const process::AttrValue& v) {
    if (const auto* d = std::get_if<double>(&v)) return *d;
    if (const auto* i = std::get_if<std::int64_t>(&v)) return static_cast<double>(*i);
    return std::nullopt;
}
}  // namespace

void WirelessShared::apply_channel_attr(std::size_t radio, std::string_view name, const process::AttrValue& v) {
    if (writing_channel_attrs_ || radio >= radios_.size()) return;
    const auto x = as_double(v);
    if (!x) return;
    RadioRegistration& r = radios_[radio];
    // The reference's units (wireless_lan/wlan_mac.pr.c:1760-1765 as op_mko generates it: the
    // MAC writes `bandwidth_mhz * 1000.0`, kHz, and the frequency in MHz); this medium's are Hz.
    if (r.tx) {
        if (name == "power") r.tx->power_w = *x;
        else if (name == "bandwidth") r.tx->bandwidth_hz = *x * 1e3;
        else if (name == "min frequency") r.tx->min_frequency_hz = *x * 1e6;
        else if (name == "data rate") r.tx->data_rate_bps = *x;
    } else if (r.rx) {
        if (name == "bandwidth") r.rx->bandwidth_hz = *x * 1e3;
        else if (name == "min frequency") r.rx->min_frequency_hz = *x * 1e6;
        else if (name == "data rate") r.rx->data_rate_bps = *x;
    }
}

void WirelessShared::write_tda(packet::Packet& pk, const TransmissionData& td, std::optional<SimTime> nd_fail,
                               std::optional<SimTime> nd_recov) const {
    // OPC_TDA_RA_* (kernel_include/p_td_const.h). Times are seconds, as op_td_get_dbl returns them.
    enum : int {
        kNumColls = 0, kTxDelay = 1, kClosure = 2, kStartPropdel = 3, kRcvdPower = 4, kRxAlt = 7,
        kRxRelX = 8, kRxRelY = 9, kNumErrors = 13, kPkAccept = 14, kMatchStatus = 15, kBkgnoise = 16,
        kNoiseAccum = 17, kSnr = 18, kSnrCalcTime = 19, kBer = 20, kActualBer = 21, kEndPropdel = 22,
        kTxGain = 23, kRxGain = 24, kStartDist = 29, kEndDist = 30, kRxFreq = 32, kRxBw = 33,
        kRxDrate = 34, kRxNoisefig = 37, kProcGain = 38, kEccThresh = 39, kTxAlt = 43, kTxRelX = 44,
        kTxRelY = 45, kTxFreq = 49, kTxBw = 50, kTxDrate = 51, kTxPower = 52, kEndTx = 59,
        kStartRx = 60, kEndRx = 61, kNdFail = 62, kNdRecov = 63, kRxObjid = 64, kRxChObjid = 65,
        kRxChIndex = 66, kTxObjid = 67, kTxChObjid = 68, kTxChIndex = 69, kStartTx = 70,
    };
    auto set = [&pk](int i, double v) { (void)process::kp::op_td_set_dbl(pk, i, v); };
    set(kNumColls, td.num_colls);
    set(kTxDelay, td.tx_delay.seconds());
    set(kClosure, td.closure ? 1.0 : 0.0);
    set(kStartPropdel, td.prop_delay.seconds());
    set(kRcvdPower, td.rcvd_power_w);
    set(kRxAlt, td.rx_pos.altitude);
    set(kRxRelX, td.rx_pos.x);
    set(kRxRelY, td.rx_pos.y);
    set(kNumErrors, static_cast<double>(td.num_errors));
    set(kPkAccept, td.accept ? 1.0 : 0.0);
    // OPC_TDA_RA_MATCH_VALID 0, _NOISE 1, _IGNORE 2 (p_td_const.h:158-160): MatchStatus's order.
    set(kMatchStatus, static_cast<double>(static_cast<int>(td.match)));
    set(kBkgnoise, td.bkg_noise_w);
    set(kNoiseAccum, td.noise_accum_w);
    set(kSnr, td.snr_db);
    set(kSnrCalcTime, td.end_rx.seconds());
    set(kBer, td.ber);
    set(kActualBer, td.actual_ber);
    set(kEndPropdel, td.end_prop_delay.seconds());
    set(kTxGain, td.tx_gain_db);
    set(kRxGain, td.rx_gain_db);
    set(kStartDist, td.distance_m);
    set(kEndDist, td.end_distance_m);
    const auto rxr = radio_of(td.rx);
    const auto txr = radio_of(td.tx);
    // From the registrations, not td's attribute views, which are valid during a stage call only.
    if (const RxChannelAttrs* rx = rxr && radios_[*rxr].rx ? &*radios_[*rxr].rx : nullptr) {
        // The reference's units: frequency MHz, bandwidth kHz (wlan_mac.pr.c:1760-1765 as op_mko
        // generates it), data rate bit/s.
        set(kRxFreq, rx->min_frequency_hz / 1e6);
        set(kRxBw, rx->bandwidth_hz / 1e3);
        set(kRxDrate, rx->data_rate_bps);
        set(kRxNoisefig, rx->noise_figure);
        // `processing gain` is a toggle-double (W29). Disabled, the reference's kernel puts the
        // quotient 10 log10 (bandwidth / data rate) in this slot: MEASURED, the W29 probe printed
        // OPC_TDA_RA_PROC_GAIN itself (sim/tools/opnet/probes/w29-proc-gain/), and
        // netmodel::stages::processing_gain_db is that measured rule.
        set(kProcGain, netmodel::stages::processing_gain_db(*rx));
        set(kEccThresh, rx->ecc_threshold);
    }
    set(kTxAlt, td.tx_pos.altitude);
    set(kTxRelX, td.tx_pos.x);
    set(kTxRelY, td.tx_pos.y);
    if (const TxChannelAttrs* tx = txr && radios_[*txr].tx ? &*radios_[*txr].tx : nullptr) {
        set(kTxFreq, tx->min_frequency_hz / 1e6);
        set(kTxBw, tx->bandwidth_hz / 1e3);
        set(kTxDrate, tx->data_rate_bps);
        set(kTxPower, tx->power_w);
    }
    set(kStartTx, td.start_tx.seconds());
    set(kEndTx, td.end_tx.seconds());
    set(kStartRx, td.start_rx.seconds());
    set(kEndRx, td.end_rx.seconds());
    if (nd_fail) set(kNdFail, nd_fail->seconds());
    if (nd_fail && nd_recov) set(kNdRecov, nd_recov->seconds());
    if (const auto r = rxr) {
        set(kRxObjid, static_cast<double>(td.rx.module));
        if (radios_[*r].channel_obj != process::kInvalidObjId) set(kRxChObjid, static_cast<double>(radios_[*r].channel_obj));
        set(kRxChIndex, static_cast<double>(td.rx.channel));
    }
    if (const auto t = txr) {
        set(kTxObjid, static_cast<double>(td.tx.module));
        if (radios_[*t].channel_obj != process::kInvalidObjId) set(kTxChObjid, static_cast<double>(radios_[*t].channel_obj));
        set(kTxChIndex, static_cast<double>(td.tx.channel));
    }
}

process::KpStatus WirelessShared::make_radio_objects(process::Network& net) {
    for (std::size_t i = 0; i < radios_.size(); ++i) {
        RadioRegistration& r = radios_[i];
        if (r.channel_obj != process::kInvalidObjId || !net.valid(r.module)) continue;
        const process::ObjType t = net.object(r.module).type;
        if (t == process::ObjType::Processor) {
            const auto kind = r.tx ? process::ModuleKind::RaTx : process::ModuleKind::RaRx;
            if (auto ok = net.make_radio_transceiver(r.module, kind, 1); !ok) return ok;
        } else if (t != process::ObjType::RaTx && t != process::ObjType::RaRx) {
            continue;  // not a module this medium can give radio objects to
        }
        const auto comp = net.attr(r.module, "channel");
        if (!comp || !std::holds_alternative<ObjId>(*comp)) continue;
        const auto& chans = net.object(std::get<ObjId>(*comp)).children;
        if (r.channel >= chans.size()) continue;
        r.channel_obj = chans[r.channel];
        by_channel_obj_[r.channel_obj] = i;
        writing_channel_attrs_ = true;
        if (r.tx) {
            net.set_attr(r.channel_obj, "power", process::AttrValue{r.tx->power_w});
            net.set_attr(r.channel_obj, "bandwidth", process::AttrValue{r.tx->bandwidth_hz / 1e3});
            net.set_attr(r.channel_obj, "min frequency", process::AttrValue{r.tx->min_frequency_hz / 1e6});
            net.set_attr(r.channel_obj, "data rate", process::AttrValue{r.tx->data_rate_bps});
        } else if (r.rx) {
            net.set_attr(r.channel_obj, "bandwidth", process::AttrValue{r.rx->bandwidth_hz / 1e3});
            net.set_attr(r.channel_obj, "min frequency", process::AttrValue{r.rx->min_frequency_hz / 1e6});
            net.set_attr(r.channel_obj, "data rate", process::AttrValue{r.rx->data_rate_bps});
        }
        writing_channel_attrs_ = false;
    }
    return {};
}

std::uint64_t WirelessShared::stream_key_of(ObjId object) const {
    if (installed_in_ != nullptr)
        if (const std::uint64_t key = installed_in_->stream_key(object); key != 0) return key;
    return static_cast<std::uint64_t>(object);
}

rng::Rng& WirelessShared::rx_rng(std::size_t radio) {
    auto it = rx_rngs_.find(radio);
    if (it == rx_rngs_.end()) {
        // Per receiver channel, derived from the run seed, the receiver module's NAME and the
        // channel's number: never a global generator, and independent of how the nodes are
        // partitioned and of the order the radios were registered in (rng.md, "A stream is keyed
        // by a name"). Until 2026-12-31 the receiver's dense index stood where the name's key does.
        const RadioRegistration& reg = radios_[radio];
        auto r = std::make_unique<rng::Rng>(seed_, rng::sub_key(stream_key_of(reg.module), 0x52585F4552525F5FULL /* "RX_ERR__" */),
                                            reg.channel);
        it = rx_rngs_.emplace(radio, std::move(r)).first;
    }
    return *it->second;
}

// ---- RadioTransmitter ------------------------------------------------------------------------

const FsmDef& RadioTransmitter::table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "wlan_radio_tx";
        d.doc = "One radio transmitter channel: serialises frames and reports transmitter.busy.";
        d.initial = "INIT";
        d.states = {
            {"INIT", true, "init_enter", "", "Finds its registration and registers the busy statistic."},
            {"IDLE", false, "", "idle_exit", "Waits for a frame from the MAC or for the end of a transmission."},
        };
        d.transitions = {
            {"INIT", "IDLE", "", "", "tr_init"},
            {"IDLE", "IDLE", "", "", "tr_idle"},
        };
        d.intrpts.begsim = true;
        return d;
    }();
    return def;
}

void RadioTransmitter::bind(Binder& b) {
    b.exec("init_enter", &RadioTransmitter::init_enter);
    b.exec("idle_exit", &RadioTransmitter::idle_exit);
}

void RadioTransmitter::init_enter() {
    shared_ = WirelessShared::of(module().network());
    self_ = op_id_self().value_or(process::kInvalidObjId);
    if (shared_ == nullptr) {
        module().network().report({process::RunError::Kind::Kp, self_,
                                   "wlan_radio_tx: no wireless shared state installed", module().now()});
        return;
    }
    const auto r = shared_->find_radio(self_);
    if (!r) {
        module().network().report({process::RunError::Kind::Kp, self_,
                                   "wlan_radio_tx: this module is not a registered radio", module().now()});
        return;
    }
    radio_ = *r;
    registered_ = true;
    (void)check_medium_partition(module(), *shared_, "wlan_radio_tx");
    if (auto h = op_stat_reg(stat::kRadioTxBusy, process::kStatIndexNone, StatScope::Local)) {
        busy_stat_ = *h;
        op_stat_write(busy_stat_, 0.0);
    }
    // Finding W44. MEASURED in the capture of `wlan-dcf-two-station` (staged export of seed 1415,
    // channel 0 of `lan.a.wlan_port_tx0`): each opens at 0 at t = 0, takes the frame's bits (3336),
    // 1 and 100 at the instant it starts and returns to 0 when its last bit has left
    // (0.1 s -> 0.10030327272727273 s, which is 3336 bits over 11 Mbit/s).
    for (auto [name, h] : {std::pair{stat::kRadioTxThroughputBits, &thr_bits_stat_},
                           std::pair{stat::kRadioTxThroughputPackets, &thr_pk_stat_},
                           std::pair{stat::kRadioTxUtilization, &util_stat_}}) {
        if (auto reg = op_stat_reg(name, process::kStatIndexNone, StatScope::Local)) {
            *h = *reg;
            op_stat_write(*h, 0.0);
        }
    }
}

void RadioTransmitter::idle_exit() {
    if (!registered_) return;
    const auto type = op_intrpt_type();
    if (!type) return;
    if (*type == IntrptType::Stream) {
        const int strm = op_intrpt_strm().value_or(0);
        if (auto pk = op_pk_get(strm)) queue_.push_back(std::move(*pk));
        if (!busy_) start_next();
        return;
    }
    if (*type == IntrptType::Self && op_intrpt_code().value_or(-1) == kTxEnd) {
        busy_ = false;
        op_stat_write(busy_stat_, 0.0);
        for (Stathandle* h : {&thr_bits_stat_, &thr_pk_stat_, &util_stat_})
            if (h->valid()) op_stat_write(*h, 0.0);
        if (!queue_.empty()) start_next();
    }
}

void RadioTransmitter::start_next() {
    if (queue_.empty()) return;
    packet::Packet pk = std::move(queue_.front());
    queue_.pop_front();
    const SimTime now = module().now();

    // The transmission delay is produced by the pipeline's `txdel` stage, not by a second copy
    // of the arithmetic here: the pipeline is the only owner of the formula.
    TransmissionData td;
    td.kind = netmodel::LinkKind::Radio;
    td.tx = shared_->ref_of(radio_);
    td.size_bits = pk.size_bits();
    td.tx_attrs = shared_->radio(radio_).tx ? &*shared_->radio(radio_).tx : nullptr;
    StageContext c;
    c.now = now;
    c.packet = &pk;
    c.modulations = &shared_->modulations();
    shared_->pipeline().run_txdel(td, c);

    auto& p = shared_->pending();
    p.tx_radio = radio_;
    p.pk = pk;
    p.size_bits = td.size_bits;
    p.start_tx = now;
    p.tx_delay = td.tx_delay;
    p.end_tx = now + td.tx_delay;
    p.valid = true;

    busy_ = true;
    op_stat_write(busy_stat_, 1.0);
    if (thr_bits_stat_.valid()) op_stat_write(thr_bits_stat_, static_cast<double>(td.size_bits));
    if (thr_pk_stat_.valid()) op_stat_write(thr_pk_stat_, 1.0);
    if (util_stat_.valid()) op_stat_write(util_stat_, 100.0);
    ++sent_;
    // Forced, so the medium fans the transmission out inside this same event: the receivers'
    // boundary interrupts are posted before anything else at this time can run.
    if (auto st = op_intrpt_force_remote(kTxStart, shared_->medium()); !st) {
        // The medium did not take it. Without this the frame would vanish without a word and
        // `pending()` would stay valid, so the NEXT transmitter to come along would fan out this
        // frame instead of its own.
        p.valid = false;
        module().network().report(
            {process::RunError::Kind::Kp, self_,
             "wlan_radio_tx: the radio medium refused the transmission (" +
                 std::string(process::to_string(st.error())) +
                 "); the medium must be reachable and in this node's partition",
             now});
    }
    if (auto h = op_intrpt_schedule_self(p.end_tx, kTxEnd)) done_ = *h;
}

// ---- RadioMedium -----------------------------------------------------------------------------

const FsmDef& RadioMedium::table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "wlan_radio_medium";
        d.doc = "The radio medium: runs the transmitter-side pipeline stages per (tx, rx, channel) "
                "triple of the receiver group and posts the two boundary interrupts at each "
                "receiver, at the propagated times.";
        d.initial = "INIT";
        d.states = {
            {"INIT", true, "init_enter", "", "Records itself as the medium."},
            {"IDLE", false, "", "idle_exit", "Waits for a transmission to fan out."},
        };
        d.transitions = {
            {"INIT", "IDLE", "", "", "tr_init"},
            {"IDLE", "IDLE", "", "", "tr_idle"},
        };
        d.intrpts.begsim = true;
        return d;
    }();
    return def;
}

void RadioMedium::bind(Binder& b) {
    b.exec("init_enter", &RadioMedium::init_enter);
    b.exec("idle_exit", &RadioMedium::idle_exit);
}

void RadioMedium::init_enter() {
    shared_ = WirelessShared::of(module().network());
    self_ = op_id_self().value_or(process::kInvalidObjId);
    if (shared_ != nullptr) {
        shared_->set_medium(self_);
        shared_->set_earth_anchor(earth_anchor_of(module().network()));
    }
}

void RadioMedium::idle_exit() {
    if (shared_ == nullptr) return;
    const auto type = op_intrpt_type();
    if (!type) return;
    const int code = op_intrpt_code().value_or(-1);
    if (*type == IntrptType::Remote && code == kTxStart) {
        start_transmission();
    } else if (*type == IntrptType::Self && code == kRxGroupRecompute) {
        shared_->recompute_groups();
    }
}

void RadioMedium::start_transmission() {
    auto& p = shared_->pending();
    if (!p.valid) return;
    p.valid = false;
    const std::size_t tx_radio = p.tx_radio;
    const RadioRegistration& txreg = shared_->radio(tx_radio);
    if (!txreg.tx) return;
    shared_->count_transmission();
    ++fanouts_;

    const Position tx_pos = shared_->position_at(tx_radio, p.start_tx);
    const Position tx_pos_end = shared_->position_at(tx_radio, p.end_tx);
    StageContext c;
    c.now = p.start_tx;
    c.packet = &p.pk;
    c.modulations = &shared_->modulations();

    // The receiver group is evaluated here, once, and the per-receiver loop walks it in
    // ChannelRef order, which fixes the order in which equal-time interrupts are posted.
    // A reference, not a copy: the group lives in a std::map node inside WirelessShared, nothing
    // in the loop below touches `groups_`, and a map node does not move. Copying it cost one
    // O(group size) allocation per transmission, which in a network with the shipped (infinite)
    // group thresholds means one per receiver channel in the whole network, per frame.
    const std::vector<ChannelRef>& group = shared_->receiver_group(tx_radio, p.start_tx);
    for (const ChannelRef& ref : group) {
        const auto rx_index = shared_->radio_of(ref);
        if (!rx_index) continue;
        const RadioRegistration& rxreg = shared_->radio(*rx_index);
        if (!rxreg.rx) continue;

        TransmissionData td;
        td.kind = netmodel::LinkKind::Radio;
        td.tx = shared_->ref_of(tx_radio);
        td.rx = ref;
        td.size_bits = p.size_bits;
        td.tx_attrs = &*txreg.tx;
        td.rx_attrs = &*rxreg.rx;
        td.start_tx = p.start_tx;
        td.end_tx = p.end_tx;
        td.tx_delay = p.tx_delay;
        td.tx_pos = tx_pos;
        td.tx_pos_end = tx_pos_end;
        td.rx_pos = shared_->position_at(*rx_index, p.start_tx);
        td.rx_pos_end = shared_->position_at(*rx_index, p.end_tx);
        td.earth = shared_->earth_anchor();

        shared_->pipeline().run_tx_side(td, c);
        // Closure failed, or the bands do not overlap at all: the two radios do not interact,
        // which is the whole point of having a closure stage. Nothing is posted.
        if (!td.closure || td.match == MatchStatus::Ignore) continue;

        td.start_rx = td.start_tx + td.prop_delay;
        td.end_rx = td.end_tx + td.end_prop_delay;
        if (td.end_rx < td.start_rx) td.end_rx = td.start_rx;

        Reception rec;
        rec.id = shared_->next_reception_id();
        rec.td = td;
        rec.channel_matched = td.match == MatchStatus::Valid;  // chanmatch is a transmitter-side stage
        rec.pk = p.pk;
        auto& st = shared_->rx_state(*rx_index);
        st.inbox.emplace(WirelessShared::RxKey{td.start_rx.ps(), rec.id}, std::move(rec));

        // The two boundary interrupts, at the PROPAGATED times. This is the only thing the
        // medium does to a receiver.
        (void)op_intrpt_schedule_remote(td.start_rx, kRxBegin, rxreg.module);
        (void)op_intrpt_schedule_remote(td.end_rx, kRxEnd, rxreg.module);
    }
}

// ---- RadioReceiver ---------------------------------------------------------------------------

const FsmDef& RadioReceiver::table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "wlan_radio_rx";
        d.doc = "One radio receiver channel: owns its receptions, runs the receiver-side pipeline "
                "stages per segment and publishes received power, busy and SNR.";
        d.initial = "INIT";
        d.states = {
            {"INIT", true, "init_enter", "", "Finds its registration and registers its statistics."},
            {"IDLE", false, "", "idle_exit", "Waits for a reception boundary."},
        };
        d.transitions = {
            {"INIT", "IDLE", "", "", "tr_init"},
            {"IDLE", "IDLE", "", "", "tr_idle"},
        };
        d.intrpts.begsim = true;
        return d;
    }();
    return def;
}

void RadioReceiver::bind(Binder& b) {
    b.exec("init_enter", &RadioReceiver::init_enter);
    b.exec("idle_exit", &RadioReceiver::idle_exit);
}

void RadioReceiver::init_enter() {
    shared_ = WirelessShared::of(module().network());
    self_ = op_id_self().value_or(process::kInvalidObjId);
    if (shared_ == nullptr) {
        module().network().report({process::RunError::Kind::Kp, self_,
                                   "wlan_radio_rx: no wireless shared state installed", module().now()});
        return;
    }
    const auto r = shared_->find_radio(self_);
    if (!r) {
        module().network().report({process::RunError::Kind::Kp, self_,
                                   "wlan_radio_rx: this module is not a registered radio", module().now()});
        return;
    }
    radio_ = *r;
    registered_ = true;
    (void)check_medium_partition(module(), *shared_, "wlan_radio_rx");
    if (auto h = op_stat_reg(stat::kRadioRxPower, process::kStatIndexNone, StatScope::Local)) {
        power_stat_ = *h;
        op_stat_write(power_stat_, 0.0);
    }
    if (auto h = op_stat_reg(stat::kRadioRxBusy, process::kStatIndexNone, StatScope::Local)) {
        busy_stat_ = *h;
        op_stat_write(busy_stat_, 0.0);
    }
    if (auto h = op_stat_reg(stat::kRadioRxSnr, process::kStatIndexNone, StatScope::Local))
        snr_stat_ = *h;
    // Finding W44: the other six of a reference receiver channel. The two throughputs and the
    // collision status open at 0 at t = 0, as the capture shows them; the three per-reception
    // values open with no value (`Undefined` in the capture), which is what a statistic nothing
    // has written is.
    for (auto [name, h] : {std::pair{stat::kRadioRxBer, &ber_stat_},
                           std::pair{stat::kRadioRxBitErrors, &bit_errors_stat_},
                           std::pair{stat::kRadioRxLoss, &loss_stat_},
                           std::pair{stat::kRadioRxCollision, &coll_stat_},
                           std::pair{stat::kRadioRxThroughputBits, &thr_bits_stat_},
                           std::pair{stat::kRadioRxThroughputPackets, &thr_pk_stat_}}) {
        if (auto reg = op_stat_reg(name, process::kStatIndexNone, StatScope::Local)) *h = *reg;
    }
    for (Stathandle* h : {&coll_stat_, &thr_bits_stat_, &thr_pk_stat_})
        if (h->valid()) op_stat_write(*h, 0.0);
}

std::size_t RadioReceiver::active_receptions() const {
    if (shared_ == nullptr || !registered_) return 0;
    return const_cast<WirelessShared*>(shared_)->rx_state(radio_).active.size();
}

void RadioReceiver::idle_exit() {
    if (!registered_) return;
    const auto type = op_intrpt_type();
    if (!type || *type != IntrptType::Remote) return;
    switch (op_intrpt_code().value_or(-1)) {
        case kRxBegin: begin_reception(); break;
        case kRxEnd: end_reception(); break;
        default: break;
    }
}

void RadioReceiver::close_segments(SimTime now) {
    auto& st = shared_->rx_state(radio_);
    StageContext c;
    c.now = now;
    c.modulations = &shared_->modulations();
    c.rng = &shared_->rx_rng(radio_);
    for (Reception& r : st.active) {
        const std::uint64_t upto = bits_arrived(r.td, now);
        const std::uint64_t already = bits_arrived(r.td, r.last_segment);
        if (upto > already) {
            r.td.segment_bits = upto - already;
            c.packet = &r.pk;
            shared_->pipeline().run_segment(r.td, c);
            if (std::isnan(r.first_snr_db)) r.first_snr_db = r.td.snr_db;
        }
        r.last_segment = now;
    }
}

void RadioReceiver::refresh_noise() {
    auto& st = shared_->rx_state(radio_);
    double total = 0.0;
    double matched = 0.0;
    for (const Reception& r : st.active) {
        total += r.td.rcvd_power_w;
        if (r.channel_matched) matched += r.td.rcvd_power_w;
    }
    st.total_power_w = total;
    st.matched_power_w = matched;
    for (Reception& r : st.active) {
        const double other = total - r.td.rcvd_power_w;
        r.td.noise_accum_w = other > 0.0 ? other : 0.0;
    }
}

void RadioReceiver::publish_power() {
    auto& st = shared_->rx_state(radio_);
    op_stat_write(power_stat_, shared_->rx_power_counts_channel_matched() ? st.matched_power_w : st.total_power_w);
    const bool busy = !st.active.empty();
    if (busy != busy_) {
        busy_ = busy;
        op_stat_write(busy_stat_, busy ? 1.0 : 0.0);
    }
}

void RadioReceiver::begin_reception() {
    const SimTime now = module().now();
    auto& st = shared_->rx_state(radio_);
    // The earliest pending reception whose first bit arrives now. The inbox key is
    // (start_rx, id), so this is the lowest id among those starting now: a total order.
    auto it = st.inbox.begin();
    if (it == st.inbox.end() || it->first.first != now.ps()) return;

    // Every reception already in progress ends a segment here, because the interference set is
    // about to change.
    close_segments(now);

    Reception rec = std::move(it->second);
    st.inbox.erase(it);
    rec.last_segment = now;

    StageContext c;
    c.now = now;
    c.packet = &rec.pk;
    c.modulations = &shared_->modulations();
    c.rng = &shared_->rx_rng(radio_);
    // The kernel's ND_FAIL as the power stage sees it, at the first bit (finding K152): a node
    // disabled now does not lock on to the frame -- `wlan_power.ps.c:144-149`, `dra_power.ps.c:55`
    // make it noise (netmodel::stages::radio_power).
    const ObjId node = shared_->radio(radio_).node;
    rec.td.node_failed = node != process::kInvalidObjId && !module().network().node_up_throughout(node, now, now);
    shared_->pipeline().run_rx_prologue(rec.td, c);
    rec.prologue_done = true;
    // Finding W44: the receiver's throughput is the frame's bits and 1 from its first bit to its
    // last, for a reception it locked on to (see `end_reception`).
    if (rec.td.match == MatchStatus::Valid) {
        if (thr_bits_stat_.valid()) op_stat_write(thr_bits_stat_, static_cast<double>(rec.td.size_bits));
        if (thr_pk_stat_.valid()) op_stat_write(thr_pk_stat_, 1.0);
    }
    st.active.push_back(std::move(rec));
    shared_->count_begin();

    refresh_noise();
    publish_power();
}

// Findings W44 and W45: the per-reception statistics of a receiver channel. MEASURED in the
// capture of `wlan-dcf-two-station` (staged exports, channel 0 of `lan.b.wlan_port_rx0`; the first
// frame of seed 1415 starts at 0.10000003333333334 s and ends at 0.10030330606060606 s), for a
// reception the receiver locked on to:
//
//   signal/noise ratio (dB)   47.4565 dated the START, `Undefined` at the end   (two entries)
//   bit error rate            errors / bits dated the start, `Undefined` at the end
//   bit errors per packet     errors, at the end
//   packet loss ratio         0, at the end
//   throughput (bits/sec)     3336 from the start, 0 at the end (and packets/sec 1, 0)
//   collision status          nothing: one 0 at t = 0 in all of 9992 receptions
//
// The bit error rate is the one the error stage drew, not the curve's: seed 3846's single errored
// frame reads 0.00029976019184652 = 1/3336 at its start, 93.170000033344095 s, and 1 bit error at
// its end. The packet loss ratio is 0 even for that frame, which the MAC discarded: `wlan_ecc`
// sets the kernel's `OPC_TDA_RA_PK_ACCEPT` to true for every packet but a jammer's
// (`wlan_ecc.ps.c`, "Force the simulation kernel to always accpet the packet"), and a ratio of
// that flag rather than of the `Accept` field the MAC reads is the reading the capture agrees
// with. A reception that is only noise writes none of these, which is netmodel's rule for its own
// radio receiver (`sim/docs/netmodel.md`, "noise receptions are not counted"); the SNR vector was
// written for noise receptions too until this change.
//
// NOT MEASURED, and therefore this module's own choices: a reception of several segments writes
// the first segment's SNR (the value the reference's vector holds from the start, by its date);
// two receptions locked on to at once - which the reference's receiver lock never allows (finding
// W19) and this one does - date the second one's values no earlier than the first one's end, to
// keep the vectors in time order; and `collision status` writes nothing after its opening 0,
// because the capture had no overlap and so says nothing about what it writes then.
void RadioReceiver::write_reception_stats(const Reception& rec, SimTime now) {
    constexpr double kUndefined = std::numeric_limits<double>::quiet_NaN();  // results::kNoValue
    const SimTime from = std::max(rec.td.start_rx, last_rx_write_);
    const double snr = std::isnan(rec.first_snr_db) ? rec.td.snr_db : rec.first_snr_db;
    const double errors = static_cast<double>(std::max<std::int64_t>(rec.td.num_errors, 0));
    if (snr_stat_.valid()) {
        op_stat_write_t(snr_stat_, snr, from);
        op_stat_write(snr_stat_, kUndefined);
    }
    if (ber_stat_.valid()) {
        op_stat_write_t(ber_stat_, rec.td.size_bits > 0 ? errors / static_cast<double>(rec.td.size_bits) : 0.0, from);
        op_stat_write(ber_stat_, kUndefined);
    }
    if (bit_errors_stat_.valid()) op_stat_write(bit_errors_stat_, errors);
    if (loss_stat_.valid()) op_stat_write(loss_stat_, 0.0);
    if (thr_bits_stat_.valid()) op_stat_write(thr_bits_stat_, 0.0);
    if (thr_pk_stat_.valid()) op_stat_write(thr_pk_stat_, 0.0);
    last_rx_write_ = now;
}

void RadioReceiver::end_reception() {
    const SimTime now = module().now();
    auto& st = shared_->rx_state(radio_);
    // Close every segment first, so the reception that is ending is charged for its last bits
    // under the interference that was present.
    close_segments(now);

    // The active reception that ends now, lowest (end_rx, id) first.
    std::size_t pick = st.active.size();
    WirelessShared::RxKey best{0, 0};
    for (std::size_t i = 0; i < st.active.size(); ++i) {
        if (st.active[i].td.end_rx != now) continue;
        const WirelessShared::RxKey k{st.active[i].td.end_rx.ps(), st.active[i].id};
        if (pick == st.active.size() || k < best) {
            pick = i;
            best = k;
        }
    }
    if (pick == st.active.size()) return;

    Reception rec = std::move(st.active[pick]);
    st.active.erase(st.active.begin() + static_cast<std::ptrdiff_t>(pick));

    StageContext c;
    c.now = now;
    c.packet = &rec.pk;
    c.modulations = &shared_->modulations();
    c.rng = &shared_->rx_rng(radio_);
    // ND_FAIL as the ecc stage sees it: the node disabled at any instant of the reception
    // (finding K152; `wlan_ecc.ps.c:61-63`, `dra_ecc.ps.c:36-39`). The error stages above ran
    // regardless, as `wlan_error` / `dra_error` do not read it, so the receiver's random stream
    // is the one a run without the failure draws.
    const ObjId node = shared_->radio(radio_).node;
    std::optional<process::Network::NodeOutage> outage;
    if (node != process::kInvalidObjId) outage = module().network().node_outage_within(node, rec.td.start_rx, now);
    rec.td.node_failed = outage.has_value();
    shared_->pipeline().run_ecc(rec.td, c);

    const bool locked_on = rec.td.match == MatchStatus::Valid;
    if (locked_on) write_reception_stats(rec, now);

    // The frame reaches the MAC BEFORE the falling edge of the received-power statistic, which
    // is the event order a MAC reading carrier sense off that statistic relies on (the same
    // order netmodel's own radio receiver produces).
    //
    // MEASURED (fact 32): the `Accept` field of both WLAN formats is the ecc stage's verdict -
    // the reference's own description of it is "enabled by the pipeline stage when the received
    // frame is an erroneous frame" - and a reception the receiver LOCKED ON TO (channel match
    // Valid) is handed up either way, with the field cleared when it could not be decoded. The
    // MAC needs that: 802.11 9.2.3.4 makes a station defer for an EIFS rather than a DIFS after
    // a reception it could not decode, and a receiver that quietly destroys the frame leaves the
    // MAC unable to know. A reception whose match is only Noise (a foreign channel, or this
    // node's own transmitter) was never locked on to and is still destroyed here.
    if (rec.td.accept || locked_on)
        shared_->write_tda(rec.pk, rec.td, outage ? std::optional<SimTime>(outage->down) : std::nullopt,
                           outage ? outage->up : std::nullopt);
    if (rec.td.accept) {
        ++accepted_;
        shared_->count_accept();
        (void)rec.pk.set_int(accept_field_of(rec.pk), 1);
        (void)op_pk_send(std::move(rec.pk), 0);
    } else if (locked_on) {
        ++rejected_;
        shared_->count_reject();
        (void)rec.pk.set_int(accept_field_of(rec.pk), 0);
        (void)op_pk_send(std::move(rec.pk), 0);
    } else {
        ++rejected_;
        shared_->count_reject();
        op_pk_destroy(rec.pk);
    }

    refresh_noise();
    publish_power();
}

// ---- registration ----------------------------------------------------------------------------

void register_radio_models(process::ProcessModelRegistry& reg) {
    (void)reg.add<RadioTransmitter>("wlan_radio_tx");
    (void)reg.add<RadioReceiver>("wlan_radio_rx");
    reg.mark_kernel_transceiver("wlan_radio_tx");  // finding K154: the reference's has no process
    reg.mark_kernel_transceiver("wlan_radio_rx");
    (void)reg.add<RadioMedium>("wlan_radio_medium");
}

}  // namespace netlab::wireless
