#include "netlab/framerelay/access.hpp"

#include <algorithm>
#include <map>
#include <string>
#include <utility>

namespace netlab::framerelay {

using namespace netlab::process;
using namespace netlab::process::kp;

namespace {

// `kCodeMeasurementInterval + pvc` must not run into `kCodeServiceComplete + port`.
constexpr int kIntervalCodeBase = kCodeMeasurementInterval;
constexpr int kMaxIntervalCodes = kMaxPvcsPerModule;
static_assert(kCodeMeasurementInterval + kMaxPvcsPerModule <= kCodeServiceComplete);

// Welford, so a long run does not lose the variance to cancellation.
void accumulate(std::uint64_t& n, double& mean, double& m2, double x) {
    n += 1;
    const double d = x - mean;
    mean += d / static_cast<double>(n);
    m2 += d * (x - mean);
}
// Divided by n, not by n-1: `oms_stat_variance_obtain` (utilities/oms/oms_stat_support.ex.c:140-176)
// is what the reference's FRAD writes into this series (frms_frad_conn_v2.pr.c:2371-2373, :2381-2383)
// and it divides by `sample_count` on both terms. Measured, not read: fed 1..6 inside a reference
// run it returns 0, 0.25, 0.66666666666666696, 1.25, 2, 2.9166666666666661 - the population
// variance - where the unbiased form would give 0.5, 1, 1.667, 2.5, 3.5. See reference-findings
// U3; the probe is NLRNGmk.em.c mode 5. The summation stays Welford's rather than the reference's
// `sample_sq_sum/n - average*average`, which is the one place we do not copy it: fed
// 1000.0 + 1e-6*i for i = 0..3 the reference returns -1.1641532182693481e-10, a NEGATIVE variance
// two orders of magnitude outside the `(variance > -1E-12)` window its own comment says is there
// to catch exactly that. We match its value and not its round-off.
double variance_of(std::uint64_t n, double m2) { return n >= 1 ? m2 / static_cast<double>(n) : 0.0; }

const AccessPvcCounters kNoCounters{};
const PolicerCounters kNoPolicerCounters{};

}  // namespace

const FsmDef& FrAccess::table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = std::string(kModelAccess);
        d.initial = "init";
        // The reference's access device is a manager process with one child per PVC, whose FSM
        // is init -> idle with one forced state per event kind (to_network, to_appl, enqueue,
        // timer_reset). We keep one process with the same event kinds, because a child process
        // per PVC would buy nothing here and cost an invocation per frame.
        d.states = {
            {"init", true, "init_enter", "", "reads the PVC table, starts the Tc timers, registers statistics"},
            {"idle", false, "", "idle_exit", "the operational state"},
        };
        d.transitions = {
            {"init", "idle", "default", "", "tr_0"},
            {"idle", "idle", "FROM_APPL", "", "tr_1"},
            {"idle", "idle", "FROM_NETWORK", "", "tr_2"},
            {"idle", "idle", "TIMER_RESET", "", "tr_3"},
            {"idle", "idle", "SVC_COMPLETION", "", "tr_4"},
            {"idle", "idle", "default", "", "tr_5"},
        };
        d.attributes = {
            {"default data rate", AttrValue{kRateT1}, "bits/sec", "line rate of a port without its own row", {}},
            {"Maximum Frame Size",
             AttrValue{static_cast<std::int64_t>(kDefaultMaxFrameOctets)},
             "bytes",
             "largest frame the network carries, the frame's own overhead included",
             {}},
            {"SNAP Encapsulation",
             AttrValue{static_cast<std::int64_t>(0)},
             "",
             "carry IP over SNAP (NLPID 0x80 + OUI + PID) instead of NLPID 0xCC",
             {{"disabled", 0}, {"enabled", 1}}},
            {"PVC Statistic Limit",
             AttrValue{static_cast<std::int64_t>(kDefaultPvcStatisticLimit)},
             "",
             "per-PVC statistics are registered for PVC indices below this",
             {}},
        };
        // Our own state, in our own names and types -- the convention is in
        // sim/docs/model-authoring.md: this field describes what the class actually holds,
        // never a transliteration of the reference's declarations.
        d.state_vars = {"AccessConfig cfg_",
                        "std::vector<PvcState> pvcs_",
                        "std::vector<bool> serving_",
                        "std::uint64_t no_pvc_, rer_sent_, global_delay_n_",
                        "double global_delay_mean_",
                        "process::Stathandle g_delay_, g_load_bits_, g_tput_bits_, g_rer_"};
        // The model must be invoked once before any frame arrives, or the FSM would spend the
        // first stream interrupt entering its initial state and the frame that caused it would
        // never be read out of the stream.
        d.intrpts.begsim = true;
        d.subqueue_count = 0;  // the module's own `subqueues` attribute decides; one per port
        d.doc =
            "Encapsulates higher-layer packets into frame-relay frames on a PVC, enforces CIR/Bc/Be either by "
            "policing (DE inside Be, discard beyond Bc + Be) or by shaping, and strips arriving frames.";
        return d;
    }();
    return def;
}

void FrAccess::bind(Binder& b) {
    b.exec("init_enter", &FrAccess::init_enter);
    b.exec("idle_exit", &FrAccess::idle_exit);
    b.cond("FROM_APPL", &FrAccess::is_higher_layer_arrival);
    b.cond("FROM_NETWORK", &FrAccess::is_network_arrival);
    b.cond("TIMER_RESET", &FrAccess::is_interval_timer);
    b.cond("SVC_COMPLETION", &FrAccess::is_service_complete);
}

const AccessPvcCounters& FrAccess::counters(std::size_t pvc) const {
    return pvc < pvcs_.size() ? pvcs_[pvc].c : kNoCounters;
}
const PolicerCounters& FrAccess::policer_counters(std::size_t pvc) const {
    return pvc < pvcs_.size() ? pvcs_[pvc].policer.counters() : kNoPolicerCounters;
}
const Policer* FrAccess::policer(std::size_t pvc) const {
    return pvc < pvcs_.size() ? &pvcs_[pvc].policer : nullptr;
}

void FrAccess::init_enter() {
    const ObjId self = op_id_self().value_or(kInvalidObjId);
    cfg_ = read_access_config(self);
    // `fr_sim_eff_mode = frad_ptc_mem_ptr1->sim_eff_status` (frms_frad_conn_v2.pr.c:1981), which
    // the manager filled from `frms_sim_eff_mode_determine`. Finding F13.
    sim_eff_ = sim_efficiency_determine();
    stream_ports_init();
    const SimTime now = op_sim_time().value_or(SimTime{});

    if (cfg_.pvcs.size() > static_cast<std::size_t>(kMaxIntervalCodes)) {
        // One self-interrupt code per PVC's Tc timer, and the code space between the interval
        // base and the service-completion base is what bounds it. Say so rather than silently
        // mixing two PVCs' timers.
        op_sim_error(OPC_SIM_ERROR_ABORT, "fr_access: too many PVCs on one access module",
                     "at most " + std::to_string(kMaxIntervalCodes) + " are supported");
        return;
    }

    if (static_cast<std::int64_t>(cfg_.max_frame_octets) < kMinMaxFrameOctets) {
        // The reference ends the simulation here: a Frame Relay network has to be able to carry
        // at least a 262-octet frame. We warn and carry on with the configured value rather
        // than aborting a run, but the model must not look as if it accepted it silently.
        op_sim_error(OPC_SIM_ERROR_WARNING, "fr_access: Maximum Frame Size is below the required minimum",
                     std::to_string(cfg_.max_frame_octets) + " octets configured, " +
                         std::to_string(kMinMaxFrameOctets) + " is the smallest a network must carry");
    }

    pvcs_.resize(cfg_.pvcs.size());
    for (std::size_t k = 0; k < cfg_.pvcs.size(); ++k) {
        PvcState& p = pvcs_[k];
        p.cfg = cfg_.pvcs[k];
        if (!dlci_is_user(p.cfg.dlci)) {
            // The reference logs a misconfigured DLCI and then assigns one over its signalling.
            // There is no signalling here to assign with, so the PVC is kept exactly as
            // configured and only the warning is raised: a reserved DLCI is a configuration
            // mistake the modeller has to fix, and swallowing the PVC would hide it behind a
            // changed PVC count. What follows from keeping it is that no switch table can hold
            // the DLCI - `SwitchTable::add` refuses anything outside 16..1007 - so the frames
            // are counted as sent here and dropped with no PVC at the first switch.
            op_sim_error(OPC_SIM_ERROR_WARNING, "fr_access: PVC has no usable DLCI",
                         "PVC " + std::to_string(k) + " DLCI " + std::to_string(p.cfg.dlci) +
                             " is outside 16..1007");
        }
        p.policer = Policer(p.cfg.rate, now);
        p.drate_for_util = p.policer.mode() == RateMode::Policed ? p.cfg.rate.cir_bps : rate_of(p.cfg.port);
        p.byte_increment =
            p.cfg.byte_increment < 0 ? auto_byte_increment(p.cfg.rate) : p.cfg.byte_increment;
        p.traffic_limit =
            p.cfg.traffic_limit < 0 ? auto_traffic_limit(p.cfg.rate, p.byte_increment) : p.cfg.traffic_limit;
        // The reference starts the shaping credit at zero: a shaping PVC can send nothing until
        // the first measurement interval has gone by (fact F3).
        p.credit_bytes = 0;
        register_pvc_stats(p, k);
        // The first Tc interrupt is one interval after the process starts, which anchors the
        // interval lattice at the start of the run rather than at the first frame (fact F3). With
        // timer management efficiency on there is none: the reference records the boundary and
        // the start time and schedules nothing (frms_frad_conn_v2.pr.c:1990-2002), and the
        // lattice is anchored by `Policer`'s own start time just the same. Finding F13.
        const SimTime tc = p.policer.interval();
        if (runs_interval_timer(p)) schedule_interval(k, now + tc);
    }

    std::int32_t ports = 1;
    for (const PvcState& p : pvcs_) ports = std::max(ports, p.cfg.port + 1);
    serving_.assign(static_cast<std::size_t>(ports), false);
    in_flight_.assign(static_cast<std::size_t>(ports), std::nullopt);
    in_flight_pvc_.assign(static_cast<std::size_t>(ports), 0);
    waiting_.assign(static_cast<std::size_t>(ports), {});

    if (auto h = op_stat_reg(stat_name::kDelay, OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL)) g_delay_ = *h;
    if (auto h = op_stat_reg(stat_name::kDelayVariance, OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL)) g_delay_var_ = *h;
    if (auto h = op_stat_reg(stat_name::kLoadBits, OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL)) g_load_bits_ = *h;
    if (auto h = op_stat_reg(stat_name::kLoadBitsSec, OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL)) g_load_bits_sec_ = *h;
    if (auto h = op_stat_reg(stat_name::kLoadPackets, OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL)) g_load_pkts_ = *h;
    if (auto h = op_stat_reg(stat_name::kLoadPacketsSec, OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL)) g_load_pkts_sec_ = *h;
    if (auto h = op_stat_reg(stat_name::kThroughputBits, OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL)) g_tput_bits_ = *h;
    if (auto h = op_stat_reg(stat_name::kThroughputBitsSec, OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL))
        g_tput_bits_sec_ = *h;
    if (auto h = op_stat_reg(stat_name::kThroughputPackets, OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL)) g_tput_pkts_ = *h;
    if (auto h = op_stat_reg(stat_name::kThroughputPacketsSec, OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL))
        g_tput_pkts_sec_ = *h;
    if (auto h = op_stat_reg(stat_name::kResidualErrorRate, OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL)) g_rer_ = *h;
}

bool FrAccess::runs_interval_timer(const PvcState& p) const {
    const SimTime tc = p.policer.interval();
    if (tc == SimTime::max() || tc.ps() <= 0) return false;
    // A zero-CIR connection has no timer in ANY mode: the reference schedules the first one
    // inside `if (zero_cir_approach_used != OPC_TRUE)` (frms_frad_conn_v2.pr.c:1988), and that
    // flag is set for CIR == 0 with a burst configured (`:776-787`) exactly as it is for the
    // all-zero case, although the former is given a 1 s interval. We ran a timer on it, which
    // wrote a zero to `Bit Usage Counter` every second on a PVC that counts nothing. Finding F14.
    if (p.policer.mode() != RateMode::Policed) return false;
    if (!timer_efficiency(sim_eff_)) return true;
    // Timer management efficiency. A policing PVC has no timer: `Policer::offer_lazy` closes its
    // intervals when a frame is tested. A shaping PVC with a real CIR keeps its timer HERE, and
    // that is ours, not the reference's: there the credit is brought up to date lazily
    // (`frms_frad_conn_credit_info_update`, `:1004-1057`) and the timer is scheduled only while a
    // frame is waiting for credit (`:936-942`). Finding F15 says what that leaves different.
    return p.cfg.traffic_shaping && p.policer.mode() == RateMode::Policed;
}

void FrAccess::schedule_interval(std::size_t pvc, SimTime at) {
    tc_scheduled_ += 1;
    (void)op_intrpt_schedule_self(at, kIntervalCodeBase + static_cast<int>(pvc));
}

void FrAccess::register_pvc_stats(PvcState& p, std::size_t index) {
    if (static_cast<std::int32_t>(index) >= cfg_.pvc_statistic_limit) return;
    const int i = static_cast<int>(index);
    auto reg = [i](std::string_view name) {
        return op_stat_reg(name, i, OPC_STAT_LOCAL).value_or(Stathandle{});
    };
    p.delay = reg(stat_name::kPvcDelay);
    p.delay_var = reg(stat_name::kPvcDelayVariance);
    p.load_bits_h = reg(stat_name::kPvcLoadBits);
    p.load_bits_sec = reg(stat_name::kPvcLoadBitsSec);
    p.load_pkts = reg(stat_name::kPvcLoadPackets);
    p.load_pkts_sec = reg(stat_name::kPvcLoadPacketsSec);
    p.tput_bits_h = reg(stat_name::kPvcThroughputBits);
    p.tput_bits_sec = reg(stat_name::kPvcThroughputBitsSec);
    p.tput_pkts = reg(stat_name::kPvcThroughputPackets);
    p.tput_pkts_sec = reg(stat_name::kPvcThroughputPacketsSec);
    p.out_util = reg(stat_name::kPvcOutboundUtilization);
    p.in_util = reg(stat_name::kPvcInboundUtilization);
    p.becn = reg(stat_name::kPvcBecnStatus);
    p.fecn = reg(stat_name::kPvcFecnStatus);
    p.de = reg(stat_name::kPvcDeStatus);
    p.rer = reg(stat_name::kPvcResidualErrorRate);
    p.buc = reg(stat_name::kPvcBitUsageCounter);
    p.stats_registered = true;
    // The reference annotates every per-PVC statistic with the PVC's name, which is what makes
    // a dimensioned series readable in a result file.
    if (!p.cfg.name.empty()) {
        for (const Stathandle* h : {&p.delay, &p.delay_var, &p.load_bits_h, &p.load_bits_sec, &p.load_pkts,
                                    &p.load_pkts_sec, &p.tput_bits_h, &p.tput_bits_sec, &p.tput_pkts,
                                    &p.tput_pkts_sec, &p.out_util, &p.in_util, &p.becn, &p.fecn, &p.de, &p.rer,
                                    &p.buc}) {
            if (op_stat_valid(*h)) (void)op_stat_annotate(*h, p.cfg.name);
        }
    }
}

void FrAccess::stream_ports_init() {
    // Where the reference needs a stream index it discovers one rather than assuming it:
    // `frms_frad_net_strm_info` walks the link to its transceiver to the stream object and reads
    // that object's own `src stream` / `dest stream` attributes
    // (frms_frad_mgr_v2.pr.c:405-513, and `:570-603` for the single-attribute pair). Finding F1.
    // This is that discovery in this kernel's terms: every stream arriving at this module is
    // taken from the topology, its `dest stream` attribute gives the local index it delivers on,
    // and the far end's node says what is at the other end -- a module in another node is a
    // network port, one in this node is the layer above. Ports are numbered by the ascending
    // order of the stream indices that reach them, so a FRAD whose ports sit on streams 0..3 with
    // its application on 4 works exactly as well as one wired the other way round.
    strm_port_.clear();
    port_out_strm_.clear();
    appl_out_strm_ = 0;
    const ObjId self = op_id_self().value_or(kInvalidObjId);
    const ObjId my_node = op_topo_parent(self).value_or(kInvalidObjId);
    // The far-end module is what pairs an input stream with an output stream, exactly as one
    // link object gives the reference both `strm_in` and `strm_out`: the two streams that reach
    // the same module on the other side are the two halves of one port.
    std::map<ObjId, std::pair<std::int32_t, std::int32_t>> by_far;  // far module -> (in, out)
    const int n_in = op_topo_assoc_count(self, TopoAssoc::In, ObjType::Stream).value_or(0);
    for (int i = 0; i < n_in; ++i) {
        const ObjId s = op_topo_assoc(self, TopoAssoc::In, ObjType::Stream, i).value_or(kInvalidObjId);
        if (s == kInvalidObjId) continue;
        const auto index = op_ima_obj_attr_get_int32(s, "dest stream");
        if (!index || *index < 0) continue;
        const ObjId far = op_topo_connect(s, self).value_or(kInvalidObjId);
        if (far == kInvalidObjId) continue;
        if (op_topo_parent(far).value_or(kInvalidObjId) == my_node) continue;  // the layer above
        by_far[far].first = *index;
        by_far[far].second = -1;
    }
    const int n_out = op_topo_assoc_count(self, TopoAssoc::Out, ObjType::Stream).value_or(0);
    for (int i = 0; i < n_out; ++i) {
        const ObjId s = op_topo_assoc(self, TopoAssoc::Out, ObjType::Stream, i).value_or(kInvalidObjId);
        if (s == kInvalidObjId) continue;
        const auto index = op_ima_obj_attr_get_int32(s, "src stream");
        if (!index || *index < 0) continue;
        const ObjId far = op_topo_connect(s, self).value_or(kInvalidObjId);
        if (far == kInvalidObjId) continue;
        if (op_topo_parent(far).value_or(kInvalidObjId) == my_node) {
            appl_out_strm_ = *index;  // the stream back up to the layer above
            continue;
        }
        const auto it = by_far.find(far);
        if (it != by_far.end()) it->second.second = *index;
    }
    // Ports are numbered by the ascending order of the input stream indices that reach them, so
    // the port a frame arrives on is the port its PVC row describes however the node is wired.
    std::vector<std::pair<std::int32_t, std::int32_t>> ports;  // (in, out)
    for (const auto& [far, pair] : by_far) ports.push_back(pair);
    std::sort(ports.begin(), ports.end());
    if (ports.empty()) return;
    strm_port_.assign(static_cast<std::size_t>(ports.back().first) + 1, -1);
    port_out_strm_.assign(ports.size(), -1);
    for (std::size_t k = 0; k < ports.size(); ++k) {
        strm_port_[static_cast<std::size_t>(ports[k].first)] = static_cast<std::int32_t>(k);
        port_out_strm_[k] = ports[k].second;
    }
}

int FrAccess::port_of_stream(int strm) const {
    if (strm < 0 || static_cast<std::size_t>(strm) >= strm_port_.size()) return -1;
    return strm_port_[static_cast<std::size_t>(strm)];
}

int FrAccess::out_stream_of_port(int port) const {
    if (port < 0 || static_cast<std::size_t>(port) >= port_out_strm_.size()) return -1;
    return port_out_strm_[static_cast<std::size_t>(port)];
}

double FrAccess::rate_of(std::int32_t port) const {
    const auto k = static_cast<std::size_t>(port);
    if (port >= 0 && k < cfg_.port_rate_bps.size() && cfg_.port_rate_bps[k] > 0) return cfg_.port_rate_bps[k];
    return cfg_.default_rate_bps > 0 ? cfg_.default_rate_bps : kRateT1;
}

// ---- event dispatch ----------------------------------------------------------------------------

bool FrAccess::is_higher_layer_arrival() { return arrived_ == Arrived::ApplData; }
bool FrAccess::is_network_arrival() { return arrived_ == Arrived::DataFrame; }
bool FrAccess::is_interval_timer() {
    if (op_intrpt_type().value_or(IntrptType::Invalid) != IntrptType::Self) return false;
    const int code = op_intrpt_code().value_or(0);
    return code >= kIntervalCodeBase && code < kIntervalCodeBase + static_cast<int>(pvcs_.size());
}
bool FrAccess::is_service_complete() {
    if (op_intrpt_type().value_or(IntrptType::Invalid) != IntrptType::Self) return false;
    const int code = op_intrpt_code().value_or(0);
    return code >= kCodeServiceComplete && code < kCodeServiceComplete + static_cast<int>(serving_.size());
}

void FrAccess::idle_exit() {
    const IntrptType t = op_intrpt_type().value_or(IntrptType::Invalid);
    if (t == IntrptType::Stream) {
        // The reference reads the interrupt's stream index for one purpose only -- to fetch the
        // packet with it -- and then decides what arrived from the packet's own format:
        // `FRMSC_FR_FRAME_PKFMT` is a frame from the network, `FRMSC_FR_ADMIN_PKFMT` an
        // administrative frame, and anything else is data from the layer above
        // (frms_frad_mgr_v2.pr.c:2031-2091). The index is never compared to a constant. We did
        // compare it to 0, which decided for every FRAD what is true only of a FRAD wired the way
        // this module's own builder wires one. Finding F1. There is no administrative frame in
        // this model, so the middle branch cannot be taken and is not written.
        arrived_ = Arrived::None;
        const int strm = op_intrpt_strm().value_or(-1);
        if (strm < 0) return;
        auto got = op_pk_get(strm);
        if (!got) return;
        packet::Packet pk = std::move(*got);
        const bool is_frame = op_pk_format(pk).value_or(std::string{}) == fmt_name::kFrFrame;
        if (!is_frame) {
            arrived_ = Arrived::ApplData;
            handle_higher_layer(std::move(pk));
            return;
        }
        const int port = port_of_stream(strm);
        if (port < 0) {
            // A frame on a stream this module has no port for. Nothing can be done with it: the
            // PVC lookup is by (port, DLCI), and there is no port.
            no_pvc_ += 1;
            op_sim_error(OPC_SIM_ERROR_DIAGNOSTIC, "fr_access: frame on a stream with no port",
                         "stream " + std::to_string(strm));
            (void)op_pk_destroy(pk);
            return;
        }
        arrived_ = Arrived::DataFrame;
        handle_network(port, std::move(pk));
        return;
    }
    arrived_ = Arrived::None;
    if (t != IntrptType::Self) return;
    const int code = op_intrpt_code().value_or(0);
    if (code >= kIntervalCodeBase && code < kIntervalCodeBase + static_cast<int>(pvcs_.size())) {
        handle_interval(static_cast<std::size_t>(code - kIntervalCodeBase));
    } else if (code >= kCodeServiceComplete && code < kCodeServiceComplete + static_cast<int>(serving_.size())) {
        handle_service_complete(code - kCodeServiceComplete);
    }
}

// ---- PVC lookup --------------------------------------------------------------------------------

std::optional<std::size_t> FrAccess::pvc_by_index_or_dlci(const packet::Ici* req) const {
    if (pvcs_.empty()) return std::nullopt;
    if (req != nullptr) {
        const std::int64_t idx = req->get_int("pvc index").value_or(-1);
        if (idx >= 0) {
            // A PVC index this module does not have is a configuration error, and silently
            // using PVC 0 instead would put the traffic on another PVC's DLCI with another
            // PVC's CIR. Answer the same way the DLCI form below does: there is no such PVC.
            if (static_cast<std::size_t>(idx) >= pvcs_.size()) return std::nullopt;
            return static_cast<std::size_t>(idx);
        }
        const std::int64_t dlci = req->get_int("dlci").value_or(kDlciAutoAssign);
        if (dlci != kDlciAutoAssign) {
            for (std::size_t k = 0; k < pvcs_.size(); ++k) {
                if (pvcs_[k].cfg.dlci == static_cast<std::int32_t>(dlci)) return k;
            }
            return std::nullopt;  // a named PVC that does not exist is not silently PVC 0
        }
    }
    return std::size_t{0};
}

std::optional<std::size_t> FrAccess::pvc_by_port_dlci(std::int32_t port, std::int32_t dlci) const {
    for (std::size_t k = 0; k < pvcs_.size(); ++k) {
        if (pvcs_[k].cfg.port == port && pvcs_[k].cfg.dlci == dlci) return k;
    }
    return std::nullopt;
}

// ---- outbound ----------------------------------------------------------------------------------

void FrAccess::handle_higher_layer(packet::Packet payload) {
    const packet::Ici* req = op_intrpt_ici().value_or(nullptr);
    const auto which = pvc_by_index_or_dlci(req);
    if (!which) {
        no_pvc_ += 1;
        (void)op_pk_destroy(payload);
        return;
    }
    PvcState& p = pvcs_[*which];
    p.c.frames_offered += 1;

    Encapsulation enc = cfg_.snap_encapsulation ? Encapsulation::Snap : Encapsulation::Nlpid;
    std::uint8_t nlpid = kNlpidIpv4;
    std::uint16_t pid = kSnapPidIpv4;
    if (req != nullptr) {
        if (req->get_uint("snap").value_or(0) != 0) enc = Encapsulation::Snap;
        const std::int64_t n = req->get_int("nlpid").value_or(-1);
        if (n >= 0 && n <= 0xFF) nlpid = static_cast<std::uint8_t>(n);
    }

    auto frame = op_pk_create_fmt(fmt_name::kFrFrame);
    if (!frame) {
        (void)op_pk_destroy(payload);
        return;
    }
    const std::uint64_t payload_bits = payload.size_bits();
    if (!init_frame(*frame, p.cfg.dlci, std::move(payload), enc, nlpid, pid)) {
        // The only way this fails is a DLCI that does not fit the field - which includes the
        // auto-assign value of -1 that a PVC row with no `DLC Identifier` carries. `init_enter`
        // has already warned about it once; count every frame it costs rather than losing them
        // where no counter and no statistic can see them.
        p.c.frames_bad_dlci += 1;
        rer_destroyed_ += 1;
        op_sim_error(OPC_SIM_ERROR_DIAGNOSTIC, "fr_access: PVC has no encodable DLCI, frame dropped",
                     "PVC " + std::to_string(*which) + " DLCI " + std::to_string(p.cfg.dlci));
        (void)op_pk_destroy(*frame);
        return;
    }
    const std::uint64_t bits = frame->size_bits();
    if (bits > static_cast<std::uint64_t>(cfg_.max_frame_octets) * 8) {
        // No segmentation (deviation FR-D4): a payload that does not fit is dropped and said to
        // be dropped, rather than silently truncated.
        p.c.frames_oversize += 1;
        op_sim_error(OPC_SIM_ERROR_DIAGNOSTIC, "fr_access: payload does not fit the maximum frame size",
                     std::to_string(payload_bits) + " payload bits on PVC " + std::to_string(*which));
        (void)op_pk_destroy(*frame);
        return;
    }

    if (p.cfg.traffic_shaping) {
        if (p.cfg.shaping_queue_frames > 0 && p.shaping_queue.size() >= p.cfg.shaping_queue_frames) {
            p.c.frames_queue_full += 1;
            rer_destroyed_ += 1;
            write_global_rer();
            (void)op_pk_destroy(*frame);
            return;
        }
        p.shaping_queue.push_back(std::move(*frame));
        shape(p, *which);
        return;
    }
    offer_to_network(p, *which, std::move(*frame));
}

void FrAccess::write_pvc_rer(PvcState& p) {
    if (!op_stat_valid(p.rer)) return;
    if (p.policer.mode() != RateMode::Policed) return;
    const PolicerCounters& pc = p.policer.counters();
    if (pc.frames_offered == 0) return;
    (void)op_stat_write(p.rer, static_cast<double>(pc.frames_discarded) / static_cast<double>(pc.frames_offered));
}

void FrAccess::write_global_rer() {
    if (!op_stat_valid(g_rer_) || rer_sent_ == 0) return;
    // `frms_stat_rer_value_obtain` (frms_support_v2.ex.c:189) is
    // `1 - ((frames_sent - frames_destroyed) / frames_sent)`: destroyed over SENT, with a
    // destroyed frame in the numerator and not in the denominator. `num_frames_destroyed` is
    // bumped in the discard path (frms_frad_conn_v2.pr.c:1070, right after `op_pk_destroy`) and
    // `num_frames_sent` only after the `op_pk_send` at the end of `frms_send_frame_to_network`
    // (:1466), which a discarded frame never reaches. The series is therefore deliberately
    // unbounded above 1, and the reference's own comment at :180-188 says why: it is a LOWER
    // bound on loss -- "assuming that all the frames that are not yet delivered will not be
    // destroyed" -- not a fraction of the offered traffic.
    //
    // Dividing by `sent + destroyed` made this a fraction of what was offered, which is a
    // different quantity and never exceeds 1. `FrSwitch::write_rer` already used the reference's
    // form, so until this was fixed the two halves of this module disagreed with each other while
    // writing to the same global statistic. Finding F3.
    const double sent = static_cast<double>(rer_sent_);
    const double destroyed = static_cast<double>(rer_destroyed_);
    (void)op_stat_write(g_rer_, 1.0 - ((sent - destroyed) / sent));
}

void FrAccess::offer_to_network(PvcState& p, std::size_t index, packet::Packet frame) {
    // `frms_higher_layer_frame_enqueue` (frms_frad_conn_v2.pr.c:819-849) does exactly one thing
    // with a frame from the layer above: it puts it on the PVC's transmit list. Nothing is
    // charged to the policer here. The conformance test runs in `frms_frame_transmit_handler`
    // (`:881`, `:959`) and only once the port is free, so a frame that arrives while the port is
    // busy waits uncharged and is tested against the measurement interval that is current when
    // the line is actually given to it. Finding F4; `transmit_attempt` is that test.
    // The queue is the PVC's own, not the port's: each reference connection process owns a
    // `frames_to_be_transmitted_lptr` and the port carries only `currently_transmitting` and the
    // list of processes waiting for it (F8). The reference calls the transmit handler immediately
    // after every enqueue (`:2492`, `:2542`), which is what gives an idle port its first frame.
    p.tx_queue.push_back(std::move(frame));
    transmit_handler(index);
}

void FrAccess::transmit_handler(std::size_t index) {
    if (transmit_attempt(index) != TxResult::Empty) return;
    // "There is nothing in the queue. Allow other processes waiting for the port resources to
    // transmit" (frms_frad_conn_v2.pr.c:866-871).
    if (index < pvcs_.size()) free_port_notify(pvcs_[index].cfg.port, index);
}

void FrAccess::free_port_notify(std::int32_t port, std::size_t me) {
    // `frms_frad_conn_free_port_notify` (`:1076-1115`): process handles are taken off the head of
    // the port's list until one that is not this process is found, and that one is sent a process
    // interrupt at the current time to start transmitting. We call its handler instead of
    // scheduling an interrupt -- the same instant, one event fewer -- and the chain a granted PVC
    // with nothing to send would continue by notifying on in turn is written as this loop, so a
    // long waiting list cannot deepen the stack.
    const auto k = static_cast<std::size_t>(port);
    if (port < 0 || k >= waiting_.size()) return;
    std::size_t current = me;
    while (!waiting_[k].empty()) {
        const std::size_t next = waiting_[k].front();
        waiting_[k].pop_front();
        if (next == current) continue;
        if (transmit_attempt(next) != TxResult::Empty) return;
        current = next;
    }
}

void FrAccess::shape(PvcState& p, std::size_t index) {
    // Shaping sends whatever the credit covers, in order, and leaves the rest queued. The
    // credit is in bytes and the comparison is on whole bytes, as the reference's is.
    //
    // A zero-CIR PVC is never credit-gated, whether traffic shaping is configured on it or not:
    // the reference's transmit handler tests for the zero-CIR case *before* it looks at the
    // credit, and sends the frame straight out with DE set. It has to, because a zero-CIR PVC
    // has no measurement interval to grow credit over - a credit-gated zero-CIR PVC would never
    // send anything at all. `offer_to_network` is that path: the policer answers `Excess` for
    // every frame of a zero-CIR PVC, which sets DE and forwards.
    const bool credit_gated = p.policer.mode() == RateMode::Policed;
    while (!p.shaping_queue.empty()) {
        if (!credit_gated) {
            packet::Packet frame = std::move(p.shaping_queue.front());
            p.shaping_queue.pop_front();
            offer_to_network(p, index, std::move(frame));
            continue;
        }
        const std::int64_t need = static_cast<std::int64_t>(p.shaping_queue.front().size_bits() / 8);
        if (need > p.credit_bytes) return;
        packet::Packet frame = std::move(p.shaping_queue.front());
        p.shaping_queue.pop_front();
        p.credit_bytes -= need;
        offer_to_network(p, index, std::move(frame));
    }
}

void FrAccess::send_to_network(PvcState& p, std::size_t index, std::uint64_t bits) {
    (void)index;
    const SimTime now = op_sim_time().value_or(SimTime{});
    p.c.frames_sent += 1;
    p.c.bits_sent += bits;
    rer_sent_ += 1;

    // Load is written when the frame is handed to the network, which is what the reference's
    // load statistic measures: traffic offered on this PVC, not traffic that got through.
    // The local rate forms are a square wave over the frame's own transmission time: the value
    // when the frame is handed to the line and zero when it finishes, because the "/sec" form is
    // derived by integrating that wave over the collection bucket. A zero-width spike would
    // integrate to nothing. `Outbound Utilization` is the same wave carrying a **percentage** of
    // the rate the PVC is measured against - its CIR, or the line rate for a zero-CIR PVC.
    // (The global series are instantaneous spikes instead, which is also what the reference
    // does with them; see `write_global_load`.)
    const SimTime tx_end = now + SimTime::from_seconds(static_cast<double>(bits) / rate_of(p.cfg.port));
    if (op_stat_valid(p.load_bits_h)) (void)op_stat_write(p.load_bits_h, static_cast<double>(bits));
    if (op_stat_valid(p.load_pkts)) (void)op_stat_write(p.load_pkts, 1.0);
    if (op_stat_valid(p.load_bits_sec)) {
        (void)op_stat_write(p.load_bits_sec, static_cast<double>(bits));
        (void)op_stat_write_t(p.load_bits_sec, 0.0, tx_end);
    }
    if (op_stat_valid(p.load_pkts_sec)) {
        (void)op_stat_write(p.load_pkts_sec, 1.0);
        (void)op_stat_write_t(p.load_pkts_sec, 0.0, tx_end);
    }
    if (op_stat_valid(p.out_util) && p.drate_for_util > 0) {
        (void)op_stat_write(p.out_util, 100.0 * static_cast<double>(bits) / p.drate_for_util);
        (void)op_stat_write_t(p.out_util, 0.0, tx_end);
    }
    write_global_load(bits);
}

void FrAccess::write_global_load(std::uint64_t bits) {
    if (op_stat_valid(g_load_bits_)) (void)op_stat_write(g_load_bits_, static_cast<double>(bits));
    if (op_stat_valid(g_load_pkts_)) (void)op_stat_write(g_load_pkts_, 1.0);
    if (op_stat_valid(g_load_bits_sec_)) {
        (void)op_stat_write(g_load_bits_sec_, static_cast<double>(bits));
        (void)op_stat_write(g_load_bits_sec_, 0.0);
    }
    if (op_stat_valid(g_load_pkts_sec_)) {
        (void)op_stat_write(g_load_pkts_sec_, 1.0);
        (void)op_stat_write(g_load_pkts_sec_, 0.0);
    }
}

FrAccess::TxResult FrAccess::transmit_attempt(std::size_t index) {
    // `frms_frame_transmit_handler` (frms_frad_conn_v2.pr.c:854-997) for one PVC. The frame at the
    // head of THIS PVC's list leaves it, and only now is it tested. The reference's branch order
    // is kept - a zero-CIR PVC is handled before anything looks at credit or conformance
    // (`:884-897`), a shaping PVC is governed by its credit and is not conformance-tested
    // (`:901-950`), and everything else goes through `frms_frad_conn_traf_conf_test` and is either
    // sent or destroyed (`:952-985`). A frame discarded here has occupied queue space and delayed
    // the frames behind it, which is the whole point of testing it at this moment rather than on
    // arrival (F4).
    if (index >= pvcs_.size()) return TxResult::Empty;
    PvcState& p = pvcs_[index];
    const std::int32_t port = p.cfg.port;
    const auto k = static_cast<std::size_t>(port);
    if (port < 0 || k >= serving_.size()) return TxResult::Empty;
    if (p.tx_queue.empty()) return TxResult::Empty;
    if (in_flight_[k].has_value()) {
        // The port is busy, so this PVC records its intent to use it by putting itself on the
        // tail of the port's list (`:987-996`). The reference does that with no test for being
        // on the list already, so a PVC that is handed two frames while the port is busy is on it
        // twice; a grant to a PVC with nothing to send simply passes the port on.
        waiting_[k].push_back(index);
        return TxResult::Busy;
    }
    const SimTime now = op_sim_time().value_or(SimTime{});
    packet::Packet frame = std::move(p.tx_queue.front());
    p.tx_queue.pop_front();
    const std::uint64_t bits = frame.size_bits();
    // A shaping PVC with a real CIR was governed by its credit in `shape`, which is the
    // reference's shaping branch; it is not conformance-tested as well.
    const bool credit_governed = p.cfg.traffic_shaping && p.policer.mode() == RateMode::Policed;
    if (!credit_governed) {
        // With no Tc timer the conformance test closes the interval itself, and what it closed is
        // written where the reference writes it: `op_stat_write_t (frms_buc_lhandle, (double)
        // bit_usage_counter, next_meas_intvl_start_time)` (frms_frad_conn_v2.pr.c:1184-1188) --
        // one sample, dated at the boundary that went by and not at the present. Finding F13.
        std::optional<ClosedInterval> closed;
        const PolicerVerdict v =
            timer_efficiency(sim_eff_) ? p.policer.offer_lazy(now, bits, closed) : p.policer.offer(now, bits);
        if (closed && op_stat_valid(p.buc)) {
            (void)op_stat_write_t(p.buc, static_cast<double>(closed->reached), closed->at);
        }
        // The reference writes the per-PVC residual error rate once for every frame that went
        // through the conformance test - not only for the ones it dropped - and the ratio is
        // over the frames that were tested, so a frame refused earlier (an oversize payload)
        // is in neither the numerator nor the denominator. A zero-CIR PVC is never tested at
        // all and its series stays empty.
        write_pvc_rer(p);
        if (v == PolicerVerdict::Discard) {
            p.c.frames_discarded += 1;
            rer_destroyed_ += 1;
            write_global_rer();
            (void)op_pk_destroy(frame);
            // The reference's handler ends here: the frame is destroyed, the port is left free,
            // and nothing retries - not even this PVC's own next frame. Whatever is still queued
            // waits for the next thing that calls the handler: another frame from the layer
            // above or a transmission completing (`:2492`, `:2542`, `:2666-2687`) -- and, for a
            // SHAPING connection only, the measurement interval's timer (`:2612`). Finding F14.
            serving_[k] = false;
            return TxResult::Discarded;
        }
        if (v == PolicerVerdict::Excess) {
            set_de(frame, true);
            p.c.frames_tagged += 1;
        }
    }
    send_to_network(p, index, bits);
    serving_[k] = true;
    in_flight_[k] = std::move(frame);
    in_flight_pvc_[k] = index;
    const SimTime tx = SimTime::from_seconds(static_cast<double>(bits) / rate_of(port));
    (void)op_intrpt_schedule_self(now + tx, kCodeServiceComplete + port);
    return TxResult::Sent;
}

void FrAccess::handle_service_complete(std::int32_t port) {
    const auto k = static_cast<std::size_t>(port);
    if (port < 0 || k >= serving_.size()) return;
    std::optional<packet::Packet> out = std::nullopt;
    if (k < in_flight_.size()) out = std::exchange(in_flight_[k], std::nullopt);
    const std::size_t mine = k < in_flight_pvc_.size() ? in_flight_pvc_[k] : 0;
    serving_[k] = false;
    const int out_strm = out_stream_of_port(port);
    if (out && out_strm >= 0) {
        (void)op_pk_send(std::move(*out), out_strm);
    } else if (out) {
        // No output stream was discovered for this port: there is nothing wired to send on.
        (void)op_pk_destroy(*out);
    }
    // The `to_network` state's enter executive (`:2644-2690`): the port is free again, and if any
    // PVC registered for it the head of that list is granted one frame - unless the head is the
    // PVC that just finished, which runs its own handler rather than being sent an interrupt. With
    // nobody registered, the PVC that just finished tries its own next frame.
    if (k < waiting_.size() && !waiting_[k].empty()) {
        const std::size_t next = waiting_[k].front();
        waiting_[k].pop_front();
        transmit_handler(next);
        return;
    }
    transmit_handler(mine);
}

void FrAccess::handle_interval(std::size_t which) {
    if (which >= pvcs_.size()) return;
    PvcState& p = pvcs_[which];
    const SimTime now = op_sim_time().value_or(SimTime{});
    const std::uint64_t reached = p.policer.close_interval(now);
    // The sample the reference writes at the end of every interval: the value the counter
    // reached, not the value it was reset to.
    if (op_stat_valid(p.buc)) (void)op_stat_write(p.buc, static_cast<double>(reached));

    if (p.cfg.traffic_shaping) {
        p.credit_bytes += p.byte_increment;
        if (p.credit_bytes > p.traffic_limit) p.credit_bytes = p.traffic_limit;
        shape(p, which);
    }
    // The reference calls the transmit handler from its `timer_reset` state for a SHAPING
    // connection only: `frms_frame_transmit_handler ()` at frms_frad_conn_v2.pr.c:2612 is inside
    // `if (fr_traffic_shaping == OPC_BOOLINT_ENABLED)` (`:2584-2613`), and the `else` branch
    // (`:2614-2629`) resets the counter, schedules the next timer and does nothing else. So a
    // policing PVC whose queue stalled on a non-conforming frame is NOT moved by the interval
    // rolling over; it waits for the next frame from above or the next grant of the port. This
    // called the handler for every PVC until 2026-12-22, on a misreading of `:2612` that F4's
    // repair carried in. Finding F14.
    if (p.cfg.traffic_shaping) transmit_handler(which);
    if (runs_interval_timer(p)) schedule_interval(which, now + p.policer.interval());
}

// ---- inbound -----------------------------------------------------------------------------------

void FrAccess::handle_network(int port, packet::Packet frame) {
    const std::int32_t dlci = dlci_of(frame);
    const std::uint64_t bits = frame.size_bits();
    const SimTime now = op_sim_time().value_or(SimTime{});
    // `Frame Relay PVC.Delay (sec)` and `Frame Relay.Delay (sec)` are the *application*
    // packet's end-to-end delay: the reference measures from the creation time of the payload
    // it is about to hand up, not of the frame that carried it. The two differ by however long
    // the packet spent above the sending FRAD before it was encapsulated, which for anything
    // with a stack above it is not zero.
    const packet::Packet* inner = frame.payload();
    const SimTime created =
        (inner != nullptr ? op_pk_creation_time_get(*inner) : op_pk_creation_time_get(frame)).value_or(now);
    const double delay = (now - created).seconds();
    const bool fecn = fecn_of(frame);
    const bool becn = becn_of(frame);
    const bool de = de_of(frame);

    const auto which = pvc_by_port_dlci(port, dlci);
    if (!which) {
        // An arriving DLCI this FRAD has no PVC for: the same answer the switch gives - destroy
        // it, count it, say so once.
        no_pvc_ += 1;
        rer_destroyed_ += 1;
        write_global_rer();
        op_sim_error(OPC_SIM_ERROR_DIAGNOSTIC, "fr_access: frame on an unknown DLCI",
                     "port " + std::to_string(port) + ", DLCI " + std::to_string(dlci));
        (void)op_pk_destroy(frame);
        return;
    }
    PvcState& p = pvcs_[*which];
    p.c.frames_received += 1;
    p.c.bits_received += bits;
    p.c.received_with_fecn += fecn ? 1 : 0;
    p.c.received_with_becn += becn ? 1 : 0;
    p.c.received_with_de += de ? 1 : 0;

    // Every receive-side BIT statistic is the size of the packet taken out of the `information`
    // field, not of the frame that carried it (finding F5). `frms_frad_conn_thruput_stat_update`
    // is called with `appl_pkptr` on the normal receive path (`frms_frad_conn_v2.pr.c:2376`) and
    // takes its `pk_size` from that (`:1588`), while the send side is called with the frame
    // (`:1390`, `:1545`) -- so Load and `Outbound Utilization` DO include the 72-bit frame
    // overhead and Throughput and `Inbound Utilization` do not. The only receive-side call that
    // passes the frame is the background-utilization tracer at `:2259`, which has re-set the
    // `information` field first.
    //
    // The wave width follows the same quantity: the reference starts it at
    // `curr_time - pk_size/next_link_data_rate` (`:1692`), so it is the payload's serialisation
    // time, not the frame's.
    const std::uint64_t tput_bits = inner != nullptr ? inner->size_bits() : bits;
    // The receive side is the same square wave, placed where the frame actually was on the
    // line: it starts when the first bit arrived and ends now, when the last one did.
    const SimTime rx_span = SimTime::from_seconds(static_cast<double>(tput_bits) / rate_of(port));
    const SimTime rx_start = now > rx_span ? now - rx_span : SimTime{};
    if (op_stat_valid(p.tput_bits_h)) (void)op_stat_write(p.tput_bits_h, static_cast<double>(tput_bits));
    if (op_stat_valid(p.tput_pkts)) (void)op_stat_write(p.tput_pkts, 1.0);
    if (op_stat_valid(p.tput_bits_sec)) {
        (void)op_stat_write_t(p.tput_bits_sec, static_cast<double>(tput_bits), rx_start);
        (void)op_stat_write(p.tput_bits_sec, 0.0);
    }
    if (op_stat_valid(p.tput_pkts_sec)) {
        (void)op_stat_write_t(p.tput_pkts_sec, 1.0, rx_start);
        (void)op_stat_write(p.tput_pkts_sec, 0.0);
    }
    if (op_stat_valid(p.in_util) && p.drate_for_util > 0) {
        (void)op_stat_write_t(p.in_util, 100.0 * static_cast<double>(tput_bits) / p.drate_for_util, rx_start);
        (void)op_stat_write(p.in_util, 0.0);
    }
    if (op_stat_valid(p.delay)) (void)op_stat_write(p.delay, delay);
    accumulate(p.delay_n, p.delay_mean, p.delay_m2, delay);
    if (op_stat_valid(p.delay_var)) (void)op_stat_write(p.delay_var, variance_of(p.delay_n, p.delay_m2));
    // Status series, one sample per arriving frame, each 0 or 1 - not a count.
    if (op_stat_valid(p.fecn)) (void)op_stat_write(p.fecn, fecn ? 1.0 : 0.0);
    if (op_stat_valid(p.becn)) (void)op_stat_write(p.becn, becn ? 1.0 : 0.0);
    if (op_stat_valid(p.de)) (void)op_stat_write(p.de, de ? 1.0 : 0.0);
    // The global series are written from the same `pk_size` inside
    // `frms_frad_conn_pk_stats_update` (`:1569-1574` for load, the throughput branch at
    // `:1700-1706`), so the receive-side global Throughput is the payload's size too.
    write_global_throughput(tput_bits, delay);

    auto payload = frame.decapsulate();
    const std::int64_t nlpid = static_cast<std::int64_t>(frame.get_uint(fr_fd::kNlpid).value_or(kNlpidIpv4));
    (void)op_pk_destroy(frame);
    if (!payload) return;

    if (auto ind = op_ici_create(fmt_name::kFrInd)) {
        (void)op_ici_attr_set_int32(*ind, "dlci", dlci);
        (void)op_ici_attr_set_int32(*ind, "pvc index", static_cast<std::int32_t>(*which));
        (void)op_ici_attr_set_int32(*ind, "stream index in", port);
        (void)ind->set_uint("fecn", fecn ? 1u : 0u);
        (void)ind->set_uint("becn", becn ? 1u : 0u);
        (void)ind->set_uint("de", de ? 1u : 0u);
        (void)op_ici_attr_set_int32(*ind, "nlpid", static_cast<std::int32_t>(nlpid));
        (void)op_ici_install(std::move(*ind));
    }
    (void)op_pk_send(std::move(*payload), appl_out_strm_);
    (void)op_ici_install(std::nullopt);
}

void FrAccess::write_global_throughput(std::uint64_t bits, double delay_sec) {
    if (op_stat_valid(g_tput_bits_)) (void)op_stat_write(g_tput_bits_, static_cast<double>(bits));
    if (op_stat_valid(g_tput_pkts_)) (void)op_stat_write(g_tput_pkts_, 1.0);
    if (op_stat_valid(g_tput_bits_sec_)) {
        (void)op_stat_write(g_tput_bits_sec_, static_cast<double>(bits));
        (void)op_stat_write(g_tput_bits_sec_, 0.0);
    }
    if (op_stat_valid(g_tput_pkts_sec_)) {
        (void)op_stat_write(g_tput_pkts_sec_, 1.0);
        (void)op_stat_write(g_tput_pkts_sec_, 0.0);
    }
    if (op_stat_valid(g_delay_)) (void)op_stat_write(g_delay_, delay_sec);
    accumulate(global_delay_n_, global_delay_mean_, global_delay_m2_, delay_sec);
    if (op_stat_valid(g_delay_var_))
        (void)op_stat_write(g_delay_var_, variance_of(global_delay_n_, global_delay_m2_));
}

}  // namespace netlab::framerelay
