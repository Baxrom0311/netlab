#include "netlab/wireless/mac.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace netlab::wireless {

using namespace process::kp;
using process::IntrptType;
using process::StatScope;

namespace {

constexpr std::string_view kModel = "wlan_mac";

// The reference guards every interframe-space comparison with a small tolerance so that a
// boundary that should be met exactly is not missed by a floating-point epsilon. Our time is
// integral picoseconds, so no tolerance is needed and this is zero; it is named because the
// comparisons below are the reference's and the reader should see where its epsilon sat.
constexpr SimTime kPrecisionRecovery = SimTime::from_ps(0);

double attr_dbl(ObjId obj, std::string_view name, double fallback) {
    if (auto r = op_ima_obj_attr_get_dbl(obj, name)) return *r;
    return fallback;
}
std::int64_t attr_int(ObjId obj, std::string_view name, std::int64_t fallback) {
    std::int64_t v = fallback;
    if (auto r = op_ima_obj_attr_get(obj, name, v); !r) return fallback;
    return v;
}
std::string attr_str(ObjId obj, std::string_view name, std::string fallback) {
    if (auto r = op_ima_obj_attr_get_str(obj, name)) return *r;
    return fallback;
}

// MEASURED (finding W6): the duration field carries a RAW TIME, not a quantised one. The
// reference declares it `double duration;` in both header structures
// (`include/wlan_support.h:344`, `:365`) and never rounds it to whole microseconds and never
// clamps it at 65535. Its packet format declares the whole header structure as one field, so
// nothing in it constrains the value to the standard's 16-bit wire width -- which is why a
// reservation longer than 65535 us is carried there without complaint.
//
// So the field carries seconds, and `frames.cpp` declares it a Double of 16 declared bits: the
// width stays the standard's, the value is a raw time. SimTime::from_seconds rounds to the
// nearest picosecond and a double holds 1 ps exactly at these magnitudes, so the round trip
// through the field is lossless. Ours used to round up to whole microseconds and clamp at 65535.
double duration_field(SimTime t) { return t.ps() <= 0 ? 0.0 : t.seconds(); }
SimTime duration_from_field(double seconds) {
    return seconds <= 0.0 ? SimTime{} : SimTime::from_seconds(seconds);
}

[[maybe_unused]] std::uint64_t bytes_of(std::uint64_t bits) { return (bits + 7) / 8; }

}  // namespace

// ---- the FSM table ---------------------------------------------------------------------------

const FsmDef& WlanMac::table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = std::string(kModel);
        d.doc = "IEEE 802.11 DCF. State names and the structure of the deference, backoff and "
                "frame-end decisions follow the reference's own MAC process model; the code is "
                "ours. DCF only: no PCF, no 802.11e, no 802.11n.";
        d.initial = "INIT";
        d.states = {
            {"INIT", true, "init_enter", "", "Reads the Wireless LAN Parameters and registers the statistics."},
            {"BSS_INIT", true, "bss_init_enter", "",
             "Joins the BSS: an access point starts beaconing, a station waits for a beacon."},
            {"IDLE", false, "", "idle_exit",
             "Waits for data from the higher layer or a frame from the PHY."},
            {"DEFER", false, "defer_enter", "defer_exit",
             "Defers until the medium has been free for an interframe space (SIFS for a response, "
             "otherwise DIFS, or EIFS after an erroneous frame) and the NAV has expired."},
            {"BKOFF_NEEDED", true, "bkoff_needed_enter", "",
             "Decides whether this frame needs a backoff before it may be sent."},
            {"BACKOFF", false, "backoff_enter", "backoff_exit",
             "Counts down the backoff, freezing while the medium is busy."},
            {"TRANSMIT", false, "transmit_enter", "transmit_exit",
             "Hands the frame to the transmitter and waits for the busy statistic to fall."},
            {"FRM_END", true, "frm_end_enter", "",
             "Decides the next unforced state after a transmission."},
            {"WAIT_FOR_RESPONSE", false, "", "wait_response_exit",
             "Waits for the CTS or ACK the frame just sent requires."},
        };
        d.transitions = {
            {"INIT", "BSS_INIT", "", "", "tr_init"},
            {"BSS_INIT", "IDLE", "", "", "tr_bss_init"},
            {"IDLE", "TRANSMIT", "c_frame_and_idle", "", "tr_idle_tx"},
            // `c_idle_defer`, not `c_frame_to_transmit`: the reference's two arcs out of IDLE are
            //   tr_295  READY_TO_TRANSMIT && wlan_flags->immediate_xmt    -> transmit
            //   tr_233  READY_TO_TRANSMIT && !wlan_flags->immediate_xmt   -> defer
            // (`wireless_lan/wlan_mac.pr.m`), exclusive on that one flag, which its IDLE enter
            // executive sets from `if (MEDIUM_IS_IDLE)`. Ours computes the same thing on the spot
            // instead of carrying a flag, so the pair reads `&& c_medium_is_idle()` and
            // `&& !c_medium_is_idle()`. Finding K11.
            {"IDLE", "DEFER", "c_idle_defer", "", "tr_idle_defer"},
            {"IDLE", "IDLE", "default", "", "tr_idle_idle"},
            {"DEFER", "BKOFF_NEEDED", "c_deference_off", "", "tr_defer_bkoff"},
            {"DEFER", "DEFER", "default", "", "tr_defer_defer"},
            {"BKOFF_NEEDED", "BACKOFF", "c_perform_backoff", "", "tr_bkoff_backoff"},
            {"BKOFF_NEEDED", "TRANSMIT", "default", "", "tr_bkoff_tx"},
            {"BACKOFF", "TRANSMIT", "c_backoff_completed", "", "tr_backoff_tx"},
            // Finding W40, the reference's BACK_TO_IDLE (`wlan_mac.pr.c:288`, tr_297): the
            // contention window after a successful frame ran out with nothing to send.
            {"BACKOFF", "IDLE", "c_cw_completed_idle", "tr_cw_completed_idle", "tr_backoff_idle"},
            {"BACKOFF", "DEFER", "c_backoff_frozen", "", "tr_backoff_defer"},
            {"BACKOFF", "BACKOFF", "default", "", "tr_backoff_backoff"},
            {"TRANSMIT", "FRM_END", "c_transmission_complete", "", "tr_tx_frm_end"},
            {"TRANSMIT", "TRANSMIT", "default", "", "tr_tx_tx"},
            {"FRM_END", "WAIT_FOR_RESPONSE", "c_wait_for_frame", "", "tr_frm_end_wait"},
            // `c_frm_end_defer`, not `c_frame_to_transmit`: the reference's own FRM_END_TO_DEFER
            // carries `expected_frame_type == WlanC_None`, which is the negation of its
            // WAIT_FOR_FRAME, so its four conditions out of this state are mutually exclusive by
            // construction. Finding K11, and `wireless_lan/wlan_mac.pr.m` is the authority:
            //   WAIT_FOR_FRAME    (expected_frame_type != WlanC_None)
            //   FRM_END_TO_SCAN   (expected_frame_type == WlanC_None && AP_DISCONNECTED)
            //   FRM_END_TO_IDLE   (!FRAME_TO_TRANSMIT && expected_frame_type == WlanC_None
            //                      && !IN_CFP && AP_CONNECTED)
            //   FRM_END_TO_DEFER  (expected_frame_type == WlanC_None
            //                      && (FRAME_TO_TRANSMIT || IN_CFP) && AP_CONNECTED)
            // This model has no SCAN state and no contention-free period, so the two the
            // reference's set reduces to here are WAIT_FOR_FRAME and FRM_END_TO_DEFER; IDLE stays
            // the default, and a default never clashes. Its FRAME_TO_TRANSMIT includes
            // `cw_required` (`wlan_mac.pr.c:229-231`, finding W40), so a station that has just
            // finished a frame defers into its contention window with nothing queued.
            {"FRM_END", "DEFER", "c_frm_end_defer", "", "tr_frm_end_defer"},
            {"FRM_END", "IDLE", "default", "", "tr_frm_end_idle"},
            {"WAIT_FOR_RESPONSE", "FRM_END", "c_response_done", "", "tr_wait_frm_end"},
            {"WAIT_FOR_RESPONSE", "WAIT_FOR_RESPONSE", "default", "", "tr_wait_wait"},
        };
        d.attributes = {
            {std::string(attr::kAddress), std::int64_t{kUnsetAddr}, "", "MAC address; -2 = auto", {}},
            {std::string(attr::kBssIdentifier), std::int64_t{kBssidNotUsed}, "", "BSS identifier; -1 = not used", {}},
            {std::string(attr::kAccessPointFunctionality), std::int64_t{0}, "", "1 = this station is the AP", {}},
            {std::string(attr::kPhysicalCharacteristics), std::string("Direct Sequence"), "", "PHY technology", {}},
            {std::string(attr::kDataRate), 1'000'000.0, "bps", "data-frame rate", {}},
            {std::string(attr::kRtsThreshold), kDefaultRtsThresholdOctets, "octets",
             "MSDUs whose size plus the MPDU header exceeds this use RTS/CTS; -1 = None", {}},
            {std::string(attr::kFragThreshold), kDefaultFragThresholdOctets, "octets",
             "MSDUs above this are fragmented; -1 = None", {}},
            {std::string(attr::kShortRetryLimit), std::int64_t{kDefaultShortRetryLimit}, "", "", {}},
            {std::string(attr::kLongRetryLimit), std::int64_t{kDefaultLongRetryLimit}, "", "", {}},
            {std::string(attr::kRxPowerThreshold), kDefaultRxPowerThresholdDbm, "dBm",
             "a reception below this is not decoded and does not signal carrier", {}},
            {std::string(attr::kBufferSize), std::int64_t{0}, "bits", "higher-layer queue limit; 0 = unlimited", {}},
            {std::string(attr::kApBeaconInterval), kDefaultBeaconInterval.seconds(), "s", "", {}},
            {std::string(attr::kMaxReceiveLifetime), kDefaultMaxReceiveLifetime.seconds(), "s", "", {}},
        };
        d.intrpts.begsim = true;
        return d;
    }();
    return def;
}

void WlanMac::bind(Binder& b) {
    b.exec("init_enter", &WlanMac::init_enter);
    b.exec("bss_init_enter", &WlanMac::bss_init_enter);
    b.exec("idle_exit", &WlanMac::idle_exit);
    b.exec("defer_enter", &WlanMac::defer_enter);
    b.exec("defer_exit", &WlanMac::defer_exit);
    b.exec("bkoff_needed_enter", &WlanMac::bkoff_needed_enter);
    b.exec("backoff_enter", &WlanMac::backoff_enter);
    b.exec("backoff_exit", &WlanMac::backoff_exit);
    b.exec("transmit_enter", &WlanMac::transmit_enter);
    b.exec("transmit_exit", &WlanMac::transmit_exit);
    b.exec("frm_end_enter", &WlanMac::frm_end_enter);
    b.exec("wait_response_exit", &WlanMac::wait_response_exit);

    b.cond("c_frame_to_transmit", &WlanMac::c_frame_to_transmit);
    b.cond("c_frame_and_idle", std::function<bool()>([this] { return c_frame_to_transmit() && c_medium_is_idle(); }));
    b.cond("c_deference_off", &WlanMac::c_deference_off);
    b.cond("c_perform_backoff", &WlanMac::c_perform_backoff);
    b.cond("c_backoff_completed", &WlanMac::c_backoff_completed);
    b.cond("c_cw_completed_idle", &WlanMac::c_cw_completed_idle);
    b.exec("tr_cw_completed_idle", &WlanMac::tr_cw_completed_idle);
    b.cond("c_backoff_frozen", std::function<bool()>([this] { return backoff_frozen_; }));
    b.cond("c_transmission_complete", &WlanMac::c_transmission_complete);
    b.cond("c_wait_for_frame", &WlanMac::c_wait_for_frame);
    b.cond("c_frm_end_defer", &WlanMac::c_frm_end_defer);
    b.cond("c_idle_defer", std::function<bool()>([this] { return c_frame_to_transmit() && !c_medium_is_idle(); }));
    b.cond("c_response_done", &WlanMac::c_response_done);
}

// ---- INIT / BSS_INIT -------------------------------------------------------------------------

void WlanMac::init_enter() {
    self_ = op_id_self().value_or(process::kInvalidObjId);
    node_ = module().node();
    read_attributes();
    if (!register_and_check_address()) return;
    register_statistics();
    reset_cw();
    // The reference starts this clock two DIFS in the PAST rather than at the current time
    // (`wlan_mac.pr.m`, init block, extracted line 1342 of `strings -n 1`). Finding W14 recorded
    // that as a defect on our side; it is a real difference in the written value and NO difference
    // in behaviour, because the same init sets the NAV to zero (line 1338) and the deference
    // condition requires the medium to have been idle for a DIFS by BOTH clocks (the two terms of
    // its MEDIUM_IS_IDLE macro, lines 691-692). Zero is the later of the two, so the NAV term is
    // strictly the tighter one and the receiver-idle clock's initial value cannot bind before the
    // first reception - after which both models set it to the current time anyway. Starting it at
    // `now` is therefore exactly equivalent, and it is left here so that the clock never holds a
    // time this run has not reached.
    rcv_idle_time_ = module().now();
}

bool WlanMac::register_and_check_address() {
    // wlan_mac.pr.c:7316 and :7366-7380 (the station's record; an access point's at :7347-7361
    // carries the same three): "protocol" "mac" and "address", and the module, by which the
    // reference's interface finds its MAC (wlan_mac_interface.pr.c:407-431). Only these three:
    // the reference's "mac_type" "wireless_lan" would make the reference's WLAN models
    // (wlan_mac.pr.c:8429-8437) count this MAC as one of theirs.
    (void)op_pro_registry_register("mac");
    (void)op_pro_registry_attr_set(self(), "protocol", process::AttrValue{std::string("mac")});
    (void)op_pro_registry_attr_set(self(), "module objid", process::AttrValue{std::int64_t{self_}});
    (void)op_pro_registry_attr_set(self(), "address", process::AttrValue{my_address_});

    // The address the network initialisation entered for this MAC (register_wlan_mac_addresses,
    // builder.cpp). Another MAC's entry at this address is the package's "Multiply assigned
    // explicit MAC address" (utilities/oms/oms_auto_addr_support.ex.c:326-335, ADAPTED FROM THE
    // REFERENCE, the message verbatim with the node's name filled in); no entry is a MAC whose
    // INIT runs after the table was frozen, a node disabled from the start and enabled during the
    // run (finding K154), which the package refuses as asked for after resolution (:139-146, as
    // ethernet/src/mac.cpp does).
    auto table = process::oms::oms_aa_mac_address_table();
    if (!table || !(*table)->frozen()) return true;
    const auto entry = (*table)->find(my_address_);
    if (entry && entry->module == self_) return true;
    if (entry) {
        std::string other = "unknown";
        if (auto node = op_topo_parent(entry->module))
            if (auto name = op_ima_obj_attr_get_str(*node, "name")) other = *name;
        (void)op_sim_end("Error: Multiply assigned explicit MAC address :", " " + std::to_string(my_address_) + "\n",
                         "Previously assigned for a MAC in the node: " + other + ".", "");
        return false;
    }
    (void)op_sim_end("Error reported by the OMS Auto-Addressing Support (oms_aa) package: Incorrect function call sequence",
                     "for the address category \"MAC Addresses\". Calling oms_aa_address_handle_get() is not allowed",
                     "when oms_aa_address_resolve() was already called at least once for the same address category.",
                     "See the comments in the external source model oms_auto_addr_support for usage details of the package.");
    return false;
}

void WlanMac::read_attributes() {
    my_address_ = attr_int(self_, attr::kAddress, kUnsetAddr);
    if (my_address_ == kUnsetAddr) my_address_ = static_cast<std::int64_t>(self_);
    bss_id_ = attr_int(self_, attr::kBssIdentifier, kBssidNotUsed);
    const bool ap = attr_int(self_, attr::kAccessPointFunctionality, 0) != 0;
    role_ = ap ? BssRole::AccessPoint : (bss_id_ == kBssidNotUsed ? BssRole::AdHoc : BssRole::Station);
    data_rate_ = attr_dbl(self_, attr::kDataRate, 1'000'000.0);
    phy_ = phy_params(phy_from_string(attr_str(self_, attr::kPhysicalCharacteristics, "Direct Sequence")),
                      data_rate_);
    // ADAPTED FROM THE REFERENCE (finding W17), the 11g block at the end of `wlan_mac.pr.m`'s
    // init, `strings -n 1` lines 7809-7817:
    //
    //      if (phy_type == WlanC_11g_PHY)
    //          {
    //          /* If we are operating in an ad-hoc WLAN or in a BSS with non-ERP STAs
    //             then increase our slot time to 20 usec and recompute the frame
    //             spacing parameters, which depend on slot time and SIFS. */
    //          if (bss_flag == OPC_FALSE || wlan_flags->non_erp_present == OPC_TRUE)
    //              {
    //              wlan_slot_time_set (20E-06);
    //              }
    //
    // `wlan_slot_time_set` (lines 3994-4009) assigns the slot time and then recomputes DIFS,
    // PIFS and EIFS from it; here all three are derived from `slot_time` on demand, so assigning
    // it is the whole of that function.
    //
    // The two disjuncts are independent, and only the FIRST is driven by something this module
    // knows. `bss_flag` is false exactly when no BSS identifier was assigned - an independent
    // (ad-hoc) BSS - and the reference's own comment where the short slot is set (line 1106)
    // gives both cases: "We will increase it to 20 usec (long) if we detect that we operate in
    // an IBSS or in a BSS that also has non-ERP STAs associated". So an all-ERP ad-hoc 11g
    // network uses the LONG slot with no non-ERP station anywhere in it, because an IBSS has no
    // access point to advertise ERP protection. The `non_erp_present` disjunct, and the CWmin,
    // control-rate and operational-speed responses that go with it, still need a non-ERP
    // presence input this module does not have; finding W17 records what that would take.
    //
    // 9 us stays in `phy_params`: that is the reference's own initial value (line 1109), set
    // before the network is known, and this is the reference's own second step.
    if (phy_.phy == PhyType::ErpOfdm11g && bss_id_ == kBssidNotUsed)
        phy_.slot_time = kErpLongSlotTime;
    // MEASURED (finding W13): the control-frame rate is the HIGHEST mandatory rate at or below
    // the configured data rate on 11a and 11g, and the lowest only on 11b and the two legacy
    // PHYs (`wlan_mac.pr.m` extracted lines 1141-1181). `min_mandatory_rate_bps` stays what it
    // is: the reference derives the EIFS from `WLANC_11a/11b_MIN_MANDATORY_DRATE` outright
    // (lines 1241-1244) and NOT from `control_data_rate`, so the EIFS does not move with this.
    control_rate_ = control_frame_rate(phy_.phy, data_rate_);
    // The channel rate the medium charges against. The transmitter channel is configured with
    // the data rate, so that is the denominator of every charged size.
    channel_rate_ = data_rate_;
    // MEASURED: the RTS threshold is read in octets and multiplied by 8 exactly as the
    // fragmentation threshold is, with the same -1 ("None") sentinel.
    rts_threshold_octets_ = attr_int(self_, attr::kRtsThreshold, kDefaultRtsThresholdOctets);
    frag_threshold_octets_ = attr_int(self_, attr::kFragThreshold, kDefaultFragThresholdOctets);
    // -1 is the only non-positive value either threshold may take. A zero or negative threshold
    // is not "never" - it would make every MSDU exceed it, and for the fragmentation threshold
    // the fragment count is `size / threshold`, so zero is a division by zero. The reference's
    // attribute range does not admit it; here it is refused loudly instead of crashing.
    auto sane_threshold = [this](std::int64_t v, std::string_view name) {
        if (v == kThresholdNone || v > 0) return v;
        module().network().report({process::RunError::Kind::Kp, self_,
                                   std::string(name) + " must be positive or -1 (None), not " +
                                       std::to_string(v) + "; treating it as None",
                                   module().now()});
        return static_cast<std::int64_t>(kThresholdNone);
    };
    rts_threshold_octets_ = sane_threshold(rts_threshold_octets_, attr::kRtsThreshold);
    frag_threshold_octets_ = sane_threshold(frag_threshold_octets_, attr::kFragThreshold);
    short_retry_limit_ = static_cast<int>(attr_int(self_, attr::kShortRetryLimit, kDefaultShortRetryLimit));
    long_retry_limit_ = static_cast<int>(attr_int(self_, attr::kLongRetryLimit, kDefaultLongRetryLimit));
    // MEASURED (fact 7): the threshold is an attribute in dBm and the model converts it with
    // 10^(dBm/10)/1000 before comparing it with the received-power statistic in W.
    const double dbm = attr_dbl(self_, attr::kRxPowerThreshold, kDefaultRxPowerThresholdDbm);
    rx_power_threshold_w_ = std::pow(10.0, dbm / 10.0) / 1000.0;
    buffer_bits_ = static_cast<std::uint64_t>(std::max<std::int64_t>(0, attr_int(self_, attr::kBufferSize, 0)));
    // MEASURED (finding W11): this attribute was declared and read by nothing. It is what decides
    // whether an MSDU over the 2304-octet maximum is carried or refused.
    large_packet_processing_ = attr_int(self_, attr::kLargePacketProcessing, 0) != 0;
    const double bi = attr_dbl(self_, attr::kApBeaconInterval, kDefaultBeaconInterval.seconds());
    beacon_interval_ = SimTime::from_seconds(bi);
    max_receive_lifetime_ =
        SimTime::from_seconds(attr_dbl(self_, attr::kMaxReceiveLifetime, kDefaultMaxReceiveLifetime.seconds()));
}

void WlanMac::register_statistics() {
    auto local = [](std::string_view n) { return op_stat_reg(n, process::kStatIndexNone, StatScope::Local); };
    auto global = [](std::string_view n) { return op_stat_reg(n, process::kStatIndexNone, StatScope::Global); };
    if (auto h = local(stat::kLoadBits)) load_bits_ = *h;
    if (auto h = local(stat::kLoadPackets)) load_pk_ = *h;
    if (auto h = local(stat::kThroughput)) throughput_ = *h;
    if (auto h = local(stat::kDelay)) delay_ = *h;
    if (auto h = local(stat::kMediaAccessDelay)) mac_delay_ = *h;
    if (auto h = local(stat::kRetransmissionAttempts)) retrans_ = *h;
    if (auto h = local(stat::kBackoffSlots)) backoff_stat_ = *h;
    if (auto h = local(stat::kQueueSize)) queue_size_ = *h;
    if (auto h = local(stat::kDataTrafficSentBits)) data_sent_bits_ = *h;
    if (auto h = local(stat::kDataTrafficSentPackets)) data_sent_pk_ = *h;
    if (auto h = local(stat::kDataTrafficRcvdBits)) data_rcvd_bits_ = *h;
    if (auto h = local(stat::kDataTrafficRcvdPackets)) data_rcvd_pk_ = *h;
    if (auto h = local(stat::kControlTrafficSentBits)) ctrl_sent_bits_ = *h;
    if (auto h = local(stat::kControlTrafficSentPackets)) ctrl_sent_pk_ = *h;
    if (auto h = local(stat::kControlTrafficRcvdBits)) ctrl_rcvd_bits_ = *h;
    if (auto h = local(stat::kControlTrafficRcvdPackets)) ctrl_rcvd_pk_ = *h;
    // Finding W46: "Register management traffic sent statistics only for APs" (`wlan_mac.pr.c:
    // 1388-1392`, inside `if (ap_flag == OPC_BOOLINT_ENABLED)`); the two Rcvd ones are registered
    // on every station (`:1376-1377`). A station's association request still counts nowhere, as
    // in the reference.
    if (role_ == BssRole::AccessPoint) {
        if (auto h = local(stat::kMgmtTrafficSentBits)) mgmt_sent_bits_ = *h;
        if (auto h = local(stat::kMgmtTrafficSentPackets)) mgmt_sent_pk_ = *h;
    }
    if (auto h = local(stat::kMgmtTrafficRcvdBits)) mgmt_rcvd_bits_ = *h;
    if (auto h = local(stat::kMgmtTrafficRcvdPackets)) mgmt_rcvd_pk_ = *h;
    if (auto h = local(stat::kDroppedRetryBits)) drop_retry_bits_ = *h;
    if (auto h = local(stat::kDroppedRetryPackets)) drop_retry_pk_ = *h;
    if (auto h = local(stat::kDroppedOverflowBits)) drop_of_bits_ = *h;
    if (auto h = local(stat::kDroppedOverflowPackets)) drop_of_pk_ = *h;
    if (auto h = local(stat::kApConnectivity)) ap_conn_ = *h;
    if (auto h = global(stat::kGlobalThroughput)) g_throughput_ = *h;
    if (auto h = global(stat::kGlobalDelay)) g_delay_ = *h;
    if (auto h = global(stat::kGlobalLoad)) g_load_ = *h;
    if (auto h = global(stat::kGlobalMediaAccessDelay)) g_mac_delay_ = *h;
    if (auto h = global(stat::kGlobalRetransmissionAttempts)) g_retrans_ = *h;
    if (auto h = global(stat::kGlobalDroppedRetryBits)) g_drop_retry_ = *h;
    if (auto h = global(stat::kGlobalDroppedOverflowBits)) g_drop_of_ = *h;
    // MEASURED (finding W12): the eighth global is DIMENSIONED on the BSS id, so two BSSs produce
    // two series under one name rather than one merged series. The reference keys the dimension
    // with the BSS id printed into the dimension name; our kernel's dimension key is an int, so
    // the BSS id is the index. An ad-hoc station's -1 is `kStatIndexNone`'s value, which costs
    // nothing here because this name is never registered WITHOUT a dimension, so the two meanings
    // can never collide on it.
    if (auto h = op_stat_reg(stat::kGlobalNetworkLoad, static_cast<int>(bss_id_), StatScope::Global))
        g_network_load_ = *h;
    if (queue_size_.valid()) op_stat_write(queue_size_, 0.0);
    // Finding W43: the BSS identifier for a member of an infrastructure BSS, access point
    // included, and WLANC_AP_UNCONNECTED (-1, `include/wlan_support.h:143`) for an independent one
    // (`wlan_mac.pr.c:8576-8598`). It was 1 for an access point and 0 otherwise.
    if (ap_conn_.valid())
        op_stat_write(ap_conn_, role_ == BssRole::AdHoc ? -1.0 : static_cast<double>(bss_id_));
}

void WlanMac::bss_init_enter() {
    if (role_ == BssRole::AccessPoint && beacon_interval_.ps() > 0) {
        // The first beacon goes out one interval into the run, as a target beacon transmit time.
        if (auto h = op_intrpt_schedule_self(module().now() + beacon_interval_, kBeaconTime)) beacon_ev_ = *h;
    }
}

// ---- medium state ----------------------------------------------------------------------------

void WlanMac::note_medium_state() {
    // MEASURED (fact 7): physical carrier sense is "the received-power statistic exceeds the
    // reception power threshold". The statistic is written by the receiver at the PROPAGATED
    // time, so a nearer station senses the carrier strictly earlier than a further one.
    const auto v = op_stat_local_read(kInstatRxPower);
    if (!v) return;
    const bool busy = *v > rx_power_threshold_w_;
    if (busy == receiver_busy_) return;
    receiver_busy_ = busy;
    if (!busy) rcv_idle_time_ = module().now();
}

bool WlanMac::medium_idle_now() const {
    const SimTime now = module().now();
    // A response (an ACK or a CTS) and the frame that follows a CTS go out a SIFS after the
    // frame that caused them, whatever the medium is doing: that is the whole point of the short
    // interframe space, and MEASURED - the reference's deference condition exempts an ACK from
    // the receiver-busy test.
    if (response_to_send_ != FrameType::None || cts_received_)
        return now + kPrecisionRecovery >= response_due_;
    if (receiver_busy_) return false;
    const SimTime space = wait_eifs_ ? eifs(phy_) : phy_.difs();
    if (now + kPrecisionRecovery < rcv_idle_time_ + space) return false;
    // The NAV is an absolute time and the station must also wait an interframe space after it.
    if (now + kPrecisionRecovery < nav_ + phy_.difs()) return false;
    return true;
}

SimTime WlanMac::deference_target() const {
    const SimTime now = module().now();
    if (response_to_send_ != FrameType::None || cts_received_)
        return response_due_ < now ? now : response_due_;
    const SimTime space = wait_eifs_ ? eifs(phy_) : phy_.difs();
    SimTime t = rcv_idle_time_ + space;
    const SimTime nav_target = nav_ + phy_.difs();
    if (nav_target > t) t = nav_target;
    return t < now ? now : t;
}

void WlanMac::schedule_deference() {
    cancel_deference();
    // Nothing to wait for yet: the deference clock restarts when the medium goes idle. The test
    // is c_deference_off's own, negated: a deference that c_deference_off would refuse must not
    // be scheduled. Finding W30: this read `response_to_send_ == None && !cts_received_`, so a
    // station holding a CTS whose receiver was busy again at the SIFS point scheduled the
    // deference at once, had it refused, re-entered DEFER, and scheduled it again - at the same
    // picosecond, forever. The reference's DEFER waits for RECEIVER_BUSY_LOW instead
    // (`wlan_mac.pr.c:235-237`, DEFERENCE_OFF).
    if (receiver_busy_ && response_to_send_ != FrameType::Ack && response_to_send_ != FrameType::Cts) return;
    const SimTime t = deference_target();
    // MEASURED (fact 32): the EIFS flag is consumed here, and the station needs a backoff after
    // an EIFS. Consuming it is safe because `note_bad_frame` also pushed the NAV out to
    // `rcv_idle + EIFS - DIFS`, so the `nav + DIFS` term of the deference target keeps the same
    // absolute answer on every later recomputation - which is exactly the device the reference
    // uses for it.
    if (wait_eifs_) {
        wait_eifs_ = false;
        need_backoff_ = true;
    }
    if (auto h = op_intrpt_schedule_self(t, kDeferenceOff)) defer_ev_ = *h;
}

void WlanMac::cancel_deference() {
    if (op_ev_valid(defer_ev_)) (void)op_ev_cancel(defer_ev_);
    defer_ev_ = Evhandle{};
}

// ---- common interrupt handling ---------------------------------------------------------------

void WlanMac::handle_common_interrupt() {
    const auto type = op_intrpt_type();
    if (!type) return;
    switch (*type) {
        case IntrptType::Stat: {
            const int index = op_intrpt_stat().value_or(-1);
            if (index == kInstatRxPower) {
                const bool was = receiver_busy_;
                note_medium_state();
                if (!was && receiver_busy_) {
                    // Finding W18, `wlan_mac.pr.m:7247`: a receiver channel's power rising above
                    // the threshold while this station is transmitting marks the reception bad.
                    // The guard arms once per transmission, so at most one reception is marked.
                    if (tx_busy_ && self_overlap_armable_) {
                        self_overlap_ = true;
                        self_overlap_armable_ = false;
                    }
                    // The medium just went busy: a running backoff freezes.
                    if (backoff_pending_) freeze_backoff();
                } else if (was && !receiver_busy_) {
                    schedule_deference();
                }
            } else if (index == kInstatTxBusy) {
                const double v = op_stat_local_read(kInstatTxBusy).value_or(0.0);
                const bool busy = v > 0.5;
                if (tx_busy_ && !busy) {
                    tx_complete_seen_ = true;
                    // Finding W18, part three. The station no longer hears its own transmission,
                    // so the receiver's power no longer falls at the end of it and
                    // `note_medium_state` no longer refreshes the idle time here. The reference
                    // does not need the receiver for this either: the instant our last bit leaves
                    // is the instant from which our own interframe space runs. Without this the
                    // station would measure its DIFS from whenever the medium last went quiet,
                    // which may be long before, and could contend again immediately.
                    rcv_idle_time_ = module().now();
                    // And the flag is bounded here. The reference consumes it at the next frame
                    // handed up, which is safe there because its PHY hands up every reception it
                    // began, erroneous ones included. Ours destroys a `MatchStatus::Noise`
                    // reception without handing it up, so a Noise reception that raised the power
                    // during our transmission would otherwise leave the flag set to spoil some
                    // later, innocent frame. If our transmitter has fallen silent and nothing is
                    // on the air at our receiver, there is no overlapped reception left to arrive
                    // and the flag cannot have a legitimate consumer.
                    if (!receiver_busy_) self_overlap_ = false;
                }
                tx_busy_ = busy;
            }
            break;
        }
        case IntrptType::Stream: {
            const int strm = op_intrpt_strm().value_or(-1);
            if (strm == kStrmFromHigher)
                accept_from_higher();
            else if (strm == kStrmFromPhy)
                accept_from_phy();
            break;
        }
        case IntrptType::Self: {
            switch (op_intrpt_code().value_or(-1)) {
                case kBeaconTime:
                    sending_beacon_ = true;
                    if (role_ == BssRole::AccessPoint && beacon_interval_.ps() > 0)
                        if (auto h = op_intrpt_schedule_self(module().now() + beacon_interval_, kBeaconTime))
                            beacon_ev_ = *h;
                    break;
                case kNavReset:
                    nav_ = module().now();
                    break;
                default:
                    break;
            }
            break;
        }
        default:
            break;
    }
}

// ---- the higher layer ------------------------------------------------------------------------

void WlanMac::accept_from_higher() {
    auto got = op_pk_get(kStrmFromHigher);
    if (!got) return;
    packet::Packet body = std::move(*got);
    const std::uint64_t bits = body.size_bits();

    // MEASURED (fact 12): Load is written when the frame arrives from the higher layer, as the
    // value followed immediately by 0.0, so a time-average reduction sees an impulse and not a
    // level that is held for ever.
    write_load(bits);

    std::int64_t dest = kBroadcastAddr;
    int protocol = -1;
    if (const auto& in = intrpt(); in.ici) {
        if (auto v = op_ici_attr_get_int64(*in.ici, "dest_addr")) dest = *v;
        if (auto v = op_ici_attr_get_int64(*in.ici, "protocol_type")) protocol = static_cast<int>(*v);
    }

    // MEASURED (finding W11): the reference applies FOUR admission tests to an MSDU arriving from
    // the higher layer, not one, and all four are counted as Data Dropped (Buffer Overflow)
    // (`wlan_mac.pr.m`, the single compound condition in the higher-layer arrival handler,
    // extracted lines 1713-1731 of `strings -n 1`, and the drop function it calls):
    //   - the MSDU is over the 2304-octet maximum and `Large Packet Processing` is disabled;
    //   - the size of the FRAGMENT this MSDU would be cut into is over that maximum, whatever
    //     `Large Packet Processing` says - so a fragmentation threshold above the maximum cannot
    //     be used to smuggle an oversized fragment onto the air;
    //   - the MSDU is zero bits long;
    //   - the higher-layer queue would exceed `Buffer Size`.
    // Ours applied only the last, so an oversized MSDU was carried and a zero-length one queued.
    // The fragment size is the threshold when the MSDU is above it and the MSDU's own size
    // otherwise, exactly as the reference computes it one line before the test.
    const std::uint64_t frag_size =
        (frag_threshold_octets_ > 0 &&
         bits > static_cast<std::uint64_t>(frag_threshold_octets_) * 8)
            ? static_cast<std::uint64_t>(frag_threshold_octets_) * 8
            : bits;
    bool refuse = (bits > kMaxMsduBits && !large_packet_processing_) || frag_size > kMaxMsduBits ||
                  bits == 0;
    if (!refuse && buffer_bits_ != 0) refuse = queued_bits() + bits > buffer_bits_;
    if (refuse) {
        drop_from_higher(body, bits);
        return;
    }

    Msdu m;
    // MEASURED (fact 13): the end-to-end Delay statistic is `now - the packet's stamp time`, so
    // the clock starts when the MAC takes the MSDU in.
    (void)op_pk_stamp(body);
    m.body = std::move(body);
    m.dest = dest;
    m.arrival = module().now();
    m.bits = bits;
    m.id = ++msdu_counter_;
    m.protocol = static_cast<std::int32_t>(protocol);
    m.origin = my_address_;
    hld_.push_back(std::move(m));
    write_queue_size();
    write_network_load(bits);
}

// MEASURED (finding W8): the reference's queue counter is the number of MSDUs that have ARRIVED
// and not yet COMPLETED, so the one in service is still counted, and it writes the statistic again
// when an MSDU completes (`wlan_mac.pr.m`: incremented on arrival and written after the insert,
// extracted lines 1750 and 1870 of `strings -n 1`; decremented and written again at each of the
// completion sites, 2928, 4757, 4782, 5265, 5285, 6113 and 6194). Ours wrote the queue's own
// length after popping the MSDU into service, which is exactly one lower for the whole service
// time, and wrote nothing at all when the MSDU finished.
// Finding W32: the bits the `Buffer Size` test counts. The reference's is `total_hlpk_size`
// (`wlan_mac.pr.c:1850`), raised on arrival (`:1876`) and lowered only when the MSDU completes
// (`:3115`, `:5092`), so the MSDU in service is still in it - the same counting as the queue
// statistic below (finding W8). Ours summed the waiting queue alone and admitted one MSDU more.
std::uint64_t WlanMac::queued_bits() const {
    std::uint64_t queued = current_ ? current_->bits : 0;
    for (const Msdu& m : hld_) queued += m.bits;
    return queued;
}

void WlanMac::write_queue_size() {
    if (!queue_size_.valid()) return;
    op_stat_write(queue_size_, static_cast<double>(hld_.size() + (current_ ? 1u : 0u)));
}

// An MSDU refused at the higher-layer boundary. MEASURED (finding W11): the reference counts
// every one of its four refusal reasons under Data Dropped (Buffer Overflow), including the two
// size refusals, which is why an oversized MSDU shows up there and not under a size statistic of
// its own.
void WlanMac::drop_from_higher(packet::Packet& body, std::uint64_t bits) {
    ++dropped_overflow_;
    if (drop_of_bits_.valid()) {
        op_stat_write(drop_of_bits_, static_cast<double>(bits));
        op_stat_write(drop_of_bits_, 0.0);
    }
    if (drop_of_pk_.valid()) {
        op_stat_write(drop_of_pk_, 1.0);
        op_stat_write(drop_of_pk_, 0.0);
    }
    if (g_drop_of_.valid()) {
        op_stat_write(g_drop_of_, static_cast<double>(bits));
        op_stat_write(g_drop_of_, 0.0);
    }
    op_pk_destroy(body);
}

// MEASURED (finding W12): the per-BSS offered load, written as the MSDU size followed by zero -
// the same impulse shape the seven undimensioned globals use.
void WlanMac::write_network_load(std::uint64_t bits) {
    if (!g_network_load_.valid()) return;
    op_stat_write(g_network_load_, static_cast<double>(bits));
    op_stat_write(g_network_load_, 0.0);
}

void WlanMac::write_load(std::uint64_t bits) {
    if (load_pk_.valid()) {
        op_stat_write(load_pk_, 1.0);
        op_stat_write(load_pk_, 0.0);
    }
    if (load_bits_.valid()) {
        op_stat_write(load_bits_, static_cast<double>(bits));
        op_stat_write(load_bits_, 0.0);
    }
    if (g_load_.valid()) {
        op_stat_write(g_load_, static_cast<double>(bits));
        op_stat_write(g_load_, 0.0);
    }
}

// ---- reception -------------------------------------------------------------------------------

void WlanMac::note_bad_frame(bool arm_eifs, SimTime extension_not_on_air) {
    // MEASURED (fact 32): a reception the ecc stage could not accept makes the station defer for
    // an EIFS rather than a DIFS (802.11 9.2.3.4: the EIFS protects the ACK that may follow a
    // frame this station could not decode). The reference sets a flag AND pushes the NAV to
    // `rcv_idle_time + EIFS - DIFS`, so the EIFS survives the flag being consumed; it then needs
    // a backoff before transmitting again.
    ++bad_frames_;
    need_backoff_ = true;
    // Finding W18: line 4360 arms the EIFS when `accept == OPC_FALSE` unconditionally, but for a
    // reception spoiled only by `rcvd_bad_packet` it also requires `expected_frame_type ==
    // WlanC_None` and the transmitter to be idle -- a station awaiting an ACK or a CTS does NOT
    // arm an EIFS for a reception its own transmission spoiled, because its response timeout is
    // already going to handle the failure. `arm_eifs` carries that test in from the caller.
    // The frame is handed up at the instant its last bit arrived, which is the instant the
    // receiver's power falls, so `now` is the receiver's idle time -- EXCEPT for an 11g frame
    // whose signal extension was never on the air, where the reference rolls the idle time back
    // to `current_time - WLANC_11g_SIGNAL_EXTENSION`. Its rollback is a floor, not an assignment:
    // `else if (rcv_idle_time < current_time - EXT) rcv_idle_time = current_time - EXT;` only
    // moves the stamp FORWARD to that instant, never past it and never backwards from a later
    // value, so the max below is the same expression.
    const SimTime idle = module().now() - extension_not_on_air;
    if (extension_not_on_air.ps() != 0) {
        if (idle > rcv_idle_time_) rcv_idle_time_ = idle;
        ++sigext_rollbacks_;
    }
    if (!arm_eifs) return;
    wait_eifs_ = true;
    ++eifs_arms_;
    const SimTime target = idle + eifs(phy_) - phy_.difs();
    if (target > nav_) nav_ = target;
}

void WlanMac::accept_from_phy() {
    auto got = op_pk_get(kStrmFromPhy);
    if (!got) return;
    packet::Packet pk = std::move(*got);
    const std::string fmt_of_pk = pk.format() ? pk.format()->name() : std::string{};
    // MEASURED (fact 32): the receiver hands up an erroneous frame too, with the ecc stage's
    // `Accept` field cleared, and the MAC discards it without processing - but not before
    // arming the EIFS. A station that never learns a reception failed waits only a DIFS after a
    // collision, which is both wrong and cheaper than the standard.
    const std::string_view accept_field =
        fmt_of_pk == fmt_name::kWlanControl ? cfd::kAccept : fd::kAccept;
    // Finding W18, `wlan_mac.pr.m:4360`: the reference's test is
    // `rcvd_bad_packet == OPC_TRUE || accept == OPC_FALSE`, one disjunction over the flag and the
    // ecc stage's verdict, both ending in the same discard and the same EIFS. `self_overlap_` is
    // also set when a frame is handed up while the transmitter is still on the air, which is the
    // reference's second site (`:7291`, a stream interrupt in the TRANSMIT exit executive).
    if (tx_busy_) self_overlap_ = true;
    const bool overlapped = self_overlap_;
    self_overlap_ = false;
    const bool rejected_by_ecc = pk.get_int(accept_field).value_or(1) == 0;
    if (overlapped || rejected_by_ecc) {
        if (overlapped) ++self_overlap_discards_;
        // Finding W18's 11g half, `wlan_mac.pr.m:4285-4313`. The reference's guard is
        // `if (accept && phy_type == WlanC_11g_PHY)`, then the frame's own `PHY Info` being
        // `WlanC_ERP_OFDM_11g`, and then `rcvd_bad_packet == OPC_TRUE` -- so the rollback is for a
        // frame the ecc stage ACCEPTED and only the overlap flag spoiled, which is why it belongs
        // to W18 and not to the ecc path. "The packet could not be decoded, which disables the
        // signal extension": the last 6 us of the reception were never on the air, so the receiver
        // went idle 6 us before the frame was handed up.
        const bool roll_back = overlapped && !rejected_by_ecc && phy_.signal_extension.ps() != 0 &&
                               pk.get_uint(fmt_of_pk == fmt_name::kWlanControl ? cfd::kSignalExtension
                                                                              : fd::kSignalExtension)
                                       .value_or(0) != 0;
        note_bad_frame(rejected_by_ecc || (expected_ == FrameType::None && !tx_busy_),
                       roll_back ? phy_.signal_extension : SimTime{});
        op_pk_destroy(pk);
        return;
    }
    // An error-free frame ends an EIFS that is still running (802.11 9.2.3.4).
    if (wait_eifs_) {
        wait_eifs_ = false;
        nav_ = module().now();
    }
    ++frames_received_;
    const std::string& name = fmt_of_pk;
    const bool control = name == fmt_name::kWlanControl;
    const auto type_v = control ? pk.get_uint(cfd::kType) : pk.get_uint(fd::kType);
    const auto type = static_cast<FrameType>(type_v.value_or(static_cast<std::uint64_t>(FrameType::None)));
    // Finding W2: the span of the receive-side rectangle is the frame's air time, which the
    // frame carries - the reference's `Tx Data Rate` field serves the same purpose (line 4522).
    const SimTime rcvd_air =
        SimTime::from_ps(static_cast<std::int64_t>(pk.get_uint(control ? cfd::kAirPs : fd::kAirPs).value_or(0)));
    note_rcvd(type, pk.size_bits(), rcvd_air);
    if (control)
        process_control_frame(pk, type);
    else
        process_data_frame(pk, type);
}

void WlanMac::process_control_frame(packet::Packet& pk, FrameType type) {
    const std::int64_t rx_addr = pk.get_int(cfd::kRxAddr).value_or(kUnsetAddr);
    const std::int64_t tx_addr = pk.get_int(cfd::kTxAddr).value_or(kUnsetAddr);
    const SimTime dur = duration_from_field(pk.get_double(cfd::kDuration).value_or(0.0));
    const SimTime now = module().now();

    if (rx_addr != my_address_) {
        // Virtual carrier sense: a frame for somebody else still reserves the medium.
        const SimTime until = now + dur;
        if (until > nav_) { nav_ = until; ++nav_updates_; }
        if (type == FrameType::Rts) {
            // 802.11 9.2.5.4: a NAV set from an RTS is released if no frame follows, so that a
            // station that could not hear the CTS does not stay silent for the whole reservation.
            if (op_ev_valid(nav_ev_)) (void)op_ev_cancel(nav_ev_);
            const SimTime reset = now + phy_.sifs + SimTime::from_ps(phy_.slot_time.ps() * 2) +
                                  air_time(phy_, kCtsBits, control_rate_, true);
            if (auto h = op_intrpt_schedule_self(reset, kNavReset)) nav_ev_ = *h;
        }
        op_pk_destroy(pk);
        return;
    }

    switch (type) {
        case FrameType::Rts:
            // Answer with a CTS after SIFS, reserving the rest of the exchange.
            response_to_send_ = FrameType::Cts;
            response_to_ = tx_addr;
            response_rate_ = control_rate_;
            response_due_ = now + phy_.sifs;
            // The CTS carries the RTS's reservation less the SIFS and the CTS itself.
            {
                const SimTime rest = dur - phy_.sifs - air_time(phy_, kCtsBits, control_rate_, true);
                cts_duration_ = rest.ps() > 0 ? rest : SimTime{};
            }
            break;
        case FrameType::Cts:
            if (rts_in_flight_ && expected_ == FrameType::Cts) {
                expected_ = FrameType::None;
                rts_in_flight_ = false;
                if (op_ev_valid(timeout_ev_)) (void)op_ev_cancel(timeout_ev_);
                timeout_ev_ = Evhandle{};
                // The data frame follows the CTS after a SIFS and without a new backoff.
                cts_received_ = true;
                response_due_ = now + phy_.sifs;
            }
            break;
        case FrameType::Ack:
            if (expected_ == FrameType::Ack) {
                expected_ = FrameType::None;
                if (op_ev_valid(timeout_ev_)) (void)op_ev_cancel(timeout_ev_);
                timeout_ev_ = Evhandle{};
                ack_received_ = true;
            }
            break;
        default:
            break;
    }
    op_pk_destroy(pk);
}

void WlanMac::process_data_frame(packet::Packet& pk, FrameType type) {
    const std::int64_t a1 = pk.get_int(fd::kAddress1).value_or(kUnsetAddr);
    const std::int64_t a2 = pk.get_int(fd::kAddress2).value_or(kUnsetAddr);
    const std::int64_t a3 = pk.get_int(fd::kAddress3).value_or(kUnsetAddr);
    const SimTime now = module().now();

    if (type == FrameType::Beacon) {
        const std::int64_t bss = a3;
        if (role_ == BssRole::Station && bss == bss_id_ && ap_address_ != a2) {
            // Finding W43: the reference writes the statistic at initialisation and again only on
            // finding a NEW access point while roaming (`wlan_mac.pr.c:8979`, the new BSS id), not
            // on the first beacon; a station here that moves to another access point of its BSS
            // writes the identifier again, as that line does.
            if (ap_address_ != kApUnconnected && ap_conn_.valid())
                op_stat_write(ap_conn_, static_cast<double>(bss_id_));
            ap_address_ = a2;
            sending_association_ = true;
        }
        op_pk_destroy(pk);
        return;
    }

    if (type == FrameType::Action) {
        // The association minimum: an access point records the station.
        if (role_ == BssRole::AccessPoint && a1 == my_address_) associated_stations_[a2] = true;
        op_pk_destroy(pk);
        return;
    }

    const bool for_us = a1 == my_address_;
    const bool broadcast = a1 == kBroadcastAddr;
    // MEASURED (finding W5): the reference advances its NAV from a data frame's duration field
    // whatever the frame's destination, this station included, and only then builds the ACK
    // (`wlan_mac.pr.m`, the NAV update in the data-frame receive path, extracted lines 4852-4863
    // of `strings -n 1`). It is that NAV the ACK's own duration is derived from, so a receiver
    // that never set it could only ever send a zero. The `else if` keeps the NAV from naming a
    // time already past, which is what makes the subtraction below safe. The value itself is
    // read to the picosecond (finding W6): the reference declares `double duration;` in both
    // header structs (`include/wlan_support.h:344`, `:365`) and carries the whole header as one
    // packet field, so there is no 16-bit microsecond quantisation to reproduce here.
    {
        const SimTime until = now + duration_from_field(pk.get_double(fd::kDuration).value_or(0.0));
        if (until > nav_) {
            nav_ = until;
            if (!for_us && !broadcast) ++nav_updates_;
        } else if (nav_ < now) {
            nav_ = now;
        }
    }
    if (!for_us && !broadcast) {
        op_pk_destroy(pk);
        return;
    }

    // An addressed (not broadcast) data frame is acknowledged after SIFS.
    if (for_us) {
        response_to_send_ = FrameType::Ack;
        response_to_ = a2;
        response_rate_ = control_rate_;
        response_due_ = now + phy_.sifs;
    }

    const std::uint32_t seq = static_cast<std::uint32_t>(pk.get_uint(fd::kSequenceControl).value_or(0));
    const auto prev = last_seq_.find(a2);
    const bool duplicate = prev != last_seq_.end() && prev->second == seq;
    last_seq_[a2] = seq;
    if (duplicate) {
        op_pk_destroy(pk);
        return;
    }

    const bool more_frag = pk.get_uint(fd::kMoreFrag).value_or(0) != 0;
    auto body = pk.get_packet(fd::kFrameBody);
    const SimTime arrival = SimTime::from_seconds(pk.get_double(fd::kArrivalTime).value_or(0.0));
    const std::uint64_t msdu_bits = pk.get_uint(fd::kMsduBits).value_or(0);
    const std::uint64_t msdu_id = pk.get_uint(fd::kMsduId).value_or(0);
    const std::int32_t protocol = static_cast<std::int32_t>(pk.get_int(fd::kProtocolType).value_or(-1));
    // Who sent the MSDU, as against who transmitted this frame: on the second hop of a relay
    // address_2 is the access point and the origin field is the station.
    const std::int64_t origin = pk.get_int(fd::kOriginAddr).value_or(a2);
    // The sequence-control field holds the sequence number above the 4-bit fragment number.
    const std::uint32_t frag_num = seq & kFragNumMask;
    const std::uint32_t seq_num = seq >> kFragNumBits;

    // An access point whose BSS holds the final destination relays the MSDU instead of handing
    // it up: in an infrastructure BSS every frame between two members crosses the air twice.
    // The relayed MSDU goes on the AP's own transmit queue and contends like any other.
    const bool relay = role_ == BssRole::AccessPoint && for_us && a3 != my_address_ &&
                       a3 != kUnsetAddr && a3 != kBroadcastAddr;

    if (body) {
        // A partial reassembly is only usable for the MSDU it was started for. Anything else -
        // a fragment number 0 (a new MSDU began, so the held fragments can never be completed),
        // a different sequence number, a gap in the fragment numbers, or a buffer older than
        // `Max Receive Lifetime` (fact 34) - makes it rubbish, and keeping it would deliver the
        // WRONG packet to the higher layer the next time an unfragmented frame arrived from this
        // source: the first held fragment would be handed up as if it were the whole MSDU.
        auto it = reassembly_.find(a2);
        if (it != reassembly_.end()) {
            Reassembly& r = it->second;
            // MEASURED (finding W10): the reference's expiry test is `now - time_rcvd >=
            // lifetime` where `time_rcvd` is rewritten on EVERY fragment it inserts
            // (`wlan_mac.pr.m`, the defragmentation-list walk and the insert that follows it,
            // extracted lines 5601 and 5671 of `strings -n 1`). So the attribute bounds the gap
            // between consecutive fragments, not the length of the whole burst, and the
            // comparison includes the boundary. Measuring from the FIRST fragment, as this did,
            // threw away a long burst that the reference completes.
            const bool expired =
                max_receive_lifetime_.ps() > 0 && now - r.last_frag >= max_receive_lifetime_;
            if (r.frags.empty() || frag_num == 0 || r.seq != seq_num || frag_num != r.next_frag ||
                expired) {
                for (packet::Packet& f : r.frags) op_pk_destroy(f);
                if (!r.frags.empty()) ++reassembly_discards_;
                reassembly_.erase(it);
                it = reassembly_.end();
            }
        }
        const bool continuing = it != reassembly_.end();
        // MEASURED (finding W10): with no buffer for this source, a fragment that is NOT
        // fragment 0 cannot begin one - the reference destroys it and acknowledges it as the
        // protocol requires (`wlan_mac.pr.m`, extracted lines 5636-5640). Starting a fresh buffer
        // from a mid-burst fragment, as this did, eventually handed the higher layer a packet
        // built from the wrong fragment with the MSDU's declared size stamped on it, and the
        // discard counter never saw the loss.
        if (!continuing && frag_num > 0) {
            ++reassembly_discards_;
            op_pk_destroy(*body);
        } else if (more_frag || continuing) {
            Reassembly& r = reassembly_[a2];
            if (r.frags.empty()) r.seq = seq_num;
            r.last_frag = now;
            r.next_frag = frag_num + 1;
            r.frags.push_back(std::move(*body));
            if (!more_frag) {
                // The whole MSDU has arrived; the first fragment carries the original packet.
                packet::Packet whole = std::move(r.frags.front());
                for (std::size_t i = 1; i < r.frags.size(); ++i) op_pk_destroy(r.frags[i]);
                reassembly_.erase(a2);
                // Fragment 0 carries the real MSDU with its abstract size cut down to the
                // fragment's share, so reassembly has to put the MSDU's size back. Clearing the
                // override is not enough: an MSDU from a traffic source is a FORMAT-LESS
                // abstract packet, whose record size is 0, so clearing it handed the higher
                // layer a packet of ZERO bits - invisible in `Delay` and `Throughput`, which are
                // written from the frame's own `msdu_bits`, and fatal to any higher layer that
                // reads the size it was given.
                whole.set_abstract_size(std::nullopt);
                if (msdu_bits != 0 && whole.size_bits() != msdu_bits)
                    whole.set_abstract_size(msdu_bits);
                if (relay)
                    enqueue_relay(std::move(whole), a3, arrival, msdu_bits, origin, protocol);
                else
                    deliver_to_higher(std::move(whole), arrival, msdu_bits, origin, protocol);
            }
        } else if (relay) {
            enqueue_relay(std::move(*body), a3, arrival, msdu_bits, origin, protocol);
        } else {
            deliver_to_higher(std::move(*body), arrival, msdu_bits, origin, protocol);
        }
    }
    (void)msdu_id;
    op_pk_destroy(pk);
}

void WlanMac::enqueue_relay(packet::Packet body, std::int64_t final_dest, SimTime arrival,
                            std::uint64_t bits, std::int64_t origin, std::int32_t protocol) {
    const std::uint64_t n = bits != 0 ? bits : body.size_bits();
    // The relayed MSDU keeps the ORIGINAL sender's stamp, so the Delay statistic the receiving
    // station writes measures the whole path - station to AP to station - and not just the
    // second hop. That is what an end-to-end delay has to mean in an infrastructure BSS.
    if (buffer_bits_ != 0 && queued_bits() + n > buffer_bits_) {
        drop_from_higher(body, n);
        return;
    }
    Msdu q;
    q.body = std::move(body);
    q.dest = final_dest;
    q.arrival = arrival;
    q.bits = n;
    q.id = ++msdu_counter_;
    q.relayed = true;
    // The relay keeps the ORIGINAL sender's address and protocol number, so the station that
    // finally receives the MSDU is told who sent it and what it is - the reference's relay path
    // passes the originating station's address through its queue entry the same way.
    q.origin = origin;
    q.protocol = protocol;
    hld_.push_back(std::move(q));
    ++relayed_;
    write_queue_size();
    // MEASURED (finding W12): the relay path reaches the reference's enqueue function through the
    // same call as a higher-layer arrival does, so the relayed MSDU is recorded under Network Load
    // too - an AP's BSS is charged twice for a frame it relays, once for each air hop's enqueue.
    write_network_load(n);
}

void WlanMac::deliver_to_higher(packet::Packet body, SimTime arrival, std::uint64_t bits,
                                std::int64_t src, std::int32_t protocol) {
    const SimTime now = module().now();
    const std::uint64_t n = bits != 0 ? bits : body.size_bits();
    ++msdus_delivered_;
    bits_delivered_ += n;
    body_bits_delivered_ += body.size_bits();
    // MEASURED (fact 12/13): Throughput is the bits handed to the higher layer, written as the
    // value then 0.0; Delay is now - the stamp the sending MAC put on the packet.
    if (throughput_.valid()) {
        op_stat_write(throughput_, static_cast<double>(n));
        op_stat_write(throughput_, 0.0);
    }
    if (g_throughput_.valid()) {
        op_stat_write(g_throughput_, static_cast<double>(n));
        op_stat_write(g_throughput_, 0.0);
    }
    SimTime stamped = arrival;
    if (auto st = op_pk_stamp_time_get(body)) stamped = *st;
    const double d = (now - stamped).seconds();
    if (delay_.valid()) op_stat_write(delay_, d);
    if (g_delay_.valid()) op_stat_write(g_delay_, d);

    // MEASURED (fact 33): the indication carries dest_addr, the ORIGINATING station's address
    // and the higher layer's protocol number. `arp` demultiplexes on protocol_type and learns
    // the neighbour's hardware address from src_addr, so neither may be a placeholder: before
    // this they were -1 and 0, which is why the IP-over-WLAN claim in section 7 could not have
    // held.
    last_indication_ = Indication{my_address_, src, protocol};
    if (auto ici = op_ici_create(ici_name::kEthMacInd)) {
        (void)op_ici_attr_set_int64(*ici, "dest_addr", my_address_);
        (void)op_ici_attr_set_int64(*ici, "src_addr", src);
        (void)op_ici_attr_set_int32(*ici, "protocol_type", protocol);
        (void)op_ici_install(std::move(*ici));
    }
    (void)op_pk_send(std::move(body), kStrmToHigher);
    (void)op_ici_install(std::nullopt);
}

// MEASURED (finding W2): a traffic-volume sample pair is a RECTANGLE over the frame's air time,
// not an impulse. ADAPTED FROM THE REFERENCE (`wlan_mac.pr.m`, extracted `strings -n 1` lines
// 2950-2957 and the eight transmit sites that repeat it at 3138, 3221, 3324, 3408, 3503, 3729,
// 3874 and 3966):
//
//      op_stat_write   (data_traffic_sent_handle_inbits, total_pk_size);
//      op_stat_write   (data_traffic_sent_handle, 1.0);
//      tx_end_time = current_time + total_pk_size / operational_speed;
//      op_stat_write_t (data_traffic_sent_handle_inbits, 0.0, tx_end_time);
//      op_stat_write_t (data_traffic_sent_handle, 0.0, tx_end_time);
//
// On transmit the value is written NOW and the zero at the end of the transmission; on receive
// (line 4523 and the seven sites at 4537, 4872, 5009, 5112, 5213, 5374 and 5381) it is the other
// way round - the value is dated `current_time - rcvd_pk_size / rcvd_frame_drate`, i.e. the
// instant the frame's first bit arrived, and the zero is written now. Writing both at the same
// instant, as this did, leaves every one of the twelve statistics a zero-width impulse, so a
// time-average over them integrates nothing.
//
// The value is the frame's charged size, PLCP overhead included (finding W41): `total_pk_size =
// op_pk_total_size_get (...)`, and the packet carries its preamble and header as bits at its own
// rate (`wlan_mac.pr.c:3084-3086`, `:3383-3384`) - 3336 for a 1000-bit MSDU at 11 Mbit/s, 304
// for an ACK at 1 Mbit/s. The span, `total_pk_size / rate`, is therefore the whole air time on
// both sides. (Correction, 2026-12-24: this comment said, from finding W2's fix, that the
// reference's span excludes the preamble because its packet carries only the 57-bit
// `WLANC_DEFAULT_PLCP_OVERHEAD`. The capture showed otherwise: 303.273 us and 304 us rectangles.
// The 57 bits are what `bulk_size` is reduced by, not what the packet carries.)
void WlanMac::note_sent(FrameType t, std::uint64_t bits, SimTime air) {
    const SimTime end = module().now() + air;
    auto pair = [bits, end](Stathandle& b, Stathandle& p) {
        if (b.valid()) {
            op_stat_write(b, static_cast<double>(bits));
            op_stat_write_t(b, 0.0, end);
        }
        if (p.valid()) {
            op_stat_write(p, 1.0);
            op_stat_write_t(p, 0.0, end);
        }
    };
    if (is_control(t))
        pair(ctrl_sent_bits_, ctrl_sent_pk_);
    else if (is_management(t))
        pair(mgmt_sent_bits_, mgmt_sent_pk_);
    else
        pair(data_sent_bits_, data_sent_pk_);
}

void WlanMac::note_rcvd(FrameType t, std::uint64_t bits, SimTime air) {
    const SimTime now = module().now();
    const SimTime start = air > now ? SimTime{} : now - air;
    auto pair = [bits, start](Stathandle& b, Stathandle& p) {
        if (b.valid()) {
            op_stat_write_t(b, static_cast<double>(bits), start);
            op_stat_write(b, 0.0);
        }
        if (p.valid()) {
            op_stat_write_t(p, 1.0, start);
            op_stat_write(p, 0.0);
        }
    };
    if (is_control(t))
        pair(ctrl_rcvd_bits_, ctrl_rcvd_pk_);
    else if (is_management(t))
        pair(mgmt_rcvd_bits_, mgmt_rcvd_pk_);
    else
        pair(data_rcvd_bits_, data_rcvd_pk_);
}

// ---- states ----------------------------------------------------------------------------------

void WlanMac::idle_exit() { handle_common_interrupt(); }

void WlanMac::defer_enter() { schedule_deference(); }

void WlanMac::defer_exit() { handle_common_interrupt(); }

void WlanMac::bkoff_needed_enter() {
    // The reference's DCF deference (`wlan_mac.pr.c:6418-6498`) decides the backoff flag in one
    // chain, and this follows it. A response (ACK or CTS) never backs off (`:6418-6427`), nor does
    // the data frame that follows a CTS or the next fragment of a burst, which both ride on
    // `cts_received_` here (`:6418-6439`). A frame that found the medium idle for a DIFS never
    // gets here: IDLE sends it at once (`tr_idle_tx`, the reference's immediate_xmt).
    if (response_to_send_ != FrameType::None) {
        need_backoff_ = false;
        return;
    }
    if (cts_received_) {
        need_backoff_ = false;
        return;
    }
    // Finding W31: every other deference ends in a backoff. After an EIFS the flag was set where
    // the EIFS was consumed (`schedule_deference`, `:6444-6462`); in a contention window the
    // window itself is the backoff (`c_perform_backoff`, `:6467-6475`); and otherwise the
    // reference's last branch sets it - "If the station needs to transmit or retransmit frame,
    // it will defer for NAV duration plus DIFS duration and then backoff" (`:6490-6498`). Ours
    // kept whatever the flag last was, so the data frame of a station that had just answered a
    // frame (the response branch cleared the flag), or the first frame of a run that met a busy
    // medium (the flag starts false), went a DIFS after the medium went idle with no backoff.
    if (!cw_required_) need_backoff_ = true;
}

void WlanMac::backoff_enter() {
    // Same guard: re-entering must not re-arm the timer, which would stretch the backoff by the
    // remaining slots every time an interrupt arrived.
    if (backoff_pending_) return;
    // The backoff counter only runs while the medium is idle: arming it during a busy period
    // would undo the freeze that put us here, and the timer would then expire in the middle of
    // somebody else's frame. When that happens the station has to go back through DEFER, wait
    // its interframe space, and resume from there.
    if (!medium_idle_now()) {
        backoff_frozen_ = true;
        return;
    }
    start_backoff(backoff_slots_ == kBackoffSlotsUnset);
}

void WlanMac::backoff_exit() { handle_common_interrupt(); }

void WlanMac::start_backoff(bool fresh) {
    const SimTime now = module().now();
    if (fresh) {
        // MEASURED (fact 14): the slot count is floor(uniform(cw + 1)), i.e. a uniform integer in
        // [0, cw], drawn from the process's own stream; the drawn value is what the
        // `Backoff Slots (slots)` statistic records.
        const double limit = static_cast<double>(cw_) + 1.0;
        const double u = op_dist_uniform(limit).value_or(0.0);
        backoff_slots_ = std::floor(u);
        if (backoff_slots_ < 0.0) backoff_slots_ = 0.0;
        drawn_backoffs_.push_back(backoff_slots_);
    }
    // MEASURED (fact 14, corrected): the statistic write sits OUTSIDE the "draw a fresh value"
    // branch in the reference, next to the timer, so it records the slot count of EVERY arming -
    // a resumed backoff reports the slots that are left. Writing only the fresh draws makes this
    // statistic a sample of the uniform distribution, which it is not; `drawn_backoffs()` is
    // what a test wanting the draws should read.
    if (backoff_stat_.valid()) op_stat_write(backoff_stat_, backoff_slots_);
    backoff_target_ = now + SimTime::from_ps(static_cast<std::int64_t>(backoff_slots_) * phy_.slot_time.ps());
    backoff_pending_ = true;
    backoff_frozen_ = false;
    ++backoff_arms_;
    if (auto h = op_intrpt_schedule_self(backoff_target_, kBackoffElapsed)) backoff_ev_ = *h;
}

void WlanMac::freeze_backoff() {
    if (!backoff_pending_) return;
    ++backoff_freezes_;
    const SimTime now = module().now();
    if (op_ev_valid(backoff_ev_)) (void)op_ev_cancel(backoff_ev_);
    backoff_ev_ = Evhandle{};
    backoff_pending_ = false;
    // MEASURED (fact 14): the slots that remain are ceil((target - now) / slot_time): a partly
    // elapsed slot is kept whole, so the station never gains time from a freeze.
    const std::int64_t rem_ps = backoff_target_.ps() - now.ps();
    if (rem_ps <= 0) {
        backoff_slots_ = 0.0;
        return;
    }
    backoff_slots_ = std::ceil(static_cast<double>(rem_ps) / static_cast<double>(phy_.slot_time.ps()));
}

void WlanMac::reset_cw() { cw_ = phy_.cw_min; }

void WlanMac::grow_cw() {
    const int next = cw_ * 2 + 1;
    cw_ = next > phy_.cw_max ? phy_.cw_max : next;
}

void WlanMac::transmit_enter() {
    // Guard against the self-loop re-entering: TRANSMIT stays the current state until the
    // transmitter's busy statistic falls, and every interrupt that arrives meanwhile runs this
    // enter executive again.
    if (transmitting_) return;
    transmitting_ = true;
    const SimTime now = module().now();
    cancel_deference();
    backoff_pending_ = false;
    backoff_frozen_ = false;

    // A pending response has absolute priority: it is why we deferred only a SIFS.
    //
    // Finding W33: sending it leaves a frozen backoff where it is. The reference unsets its
    // `backoff_slots` only when a backoff or a contention window completes (`wlan_mac.pr.c:8041-8052`),
    // when IDLE sends a frame at once (`:7547`) and at initialisation - never for a response - so
    // the slots a station had left when the frame it answers began are the slots it resumes with at
    // its next deference (`:7740`). Ours unset them here for every transmission, so a station that
    // answered a frame in the middle of its backoff or its contention window drew a fresh one.
    if (response_to_send_ != FrameType::None) {
        const FrameType t = response_to_send_;
        response_to_send_ = FrameType::None;
        SimTime dur{};
        if (t == FrameType::Cts) {
            dur = cts_duration_;
            ++cts_sent_;
        } else {
            // MEASURED (finding W5): the ACK's duration is what is LEFT of this station's NAV once
            // the ACK itself has been sent - `nav - (now + T_ACK)` (`wlan_mac.pr.m`, the ACK
            // build, extracted line 3186 of `strings -n 1`). For an unfragmented frame that is
            // exactly zero, which is what this always sent; during a fragment burst it is
            // `2*SIFS + T_ACK + T_next_fragment`, and a station that hears the ACK but not the
            // data sender gets its NAV from it. Ours sent zero there too, so such a station was
            // free to transmit into the rest of the burst.
            //
            // The ACK answering a burst's LAST fragment carries exactly zero, because that frame
            // reserved only a SIFS and an ACK and this ACK consumes all of it. That is true only
            // since finding W6 closed: while the duration field was whole microseconds rounded
            // UP, each earlier fragment's reservation carried slack, the NAV kept whichever
            // horizon was later, and the slack survived to the end of the burst - 148 462 ps of
            // it, measured, at a 256-octet threshold. Removing the rounding removed it.
            const SimTime after_ack = now + air_time(phy_, kAckBits, control_rate_, true);
            dur = nav_ > after_ack ? nav_ - after_ack : SimTime{};
            ack_duration_ = dur;
            if (dur > max_ack_duration_) max_ack_duration_ = dur;
            ack_durations_seen_.insert(dur.ps());
            ++acks_sent_;
        }
        packet::Packet pk = build_control_frame(t, response_to_, dur);
        const std::uint64_t bits = t == FrameType::Cts ? kCtsBits : kAckBits;
        sending_response_ = true;
        const std::uint64_t total = send_frame(std::move(pk), true, bits, control_rate_);
        note_sent(t, total, air_time(phy_, bits, control_rate_, true));
        return;
    }

    // Every other frame is sent at once from IDLE, after a completed backoff or contention window,
    // or straight after a CTS or a fragment's ACK - each a point where the reference's slots are
    // unset or already were (W33, above).
    backoff_slots_ = kBackoffSlotsUnset;

    // Finding W40: whatever is sent now ends the contention window it waited out
    // (SEND_NEW_FRAME_AFTER_CW, `wlan_mac.pr.c:290`, clears it at the window's end).
    cw_required_ = false;

    if (sending_beacon_) {
        sending_beacon_ = false;
        packet::Packet pk = build_beacon();
        ++beacons_sent_;
        const std::uint64_t bits = kDataHeaderBits + kBeaconDsParamSetBits + kBeaconSupportedRatesBits;
        const std::uint64_t total = send_frame(std::move(pk), false, bits, control_rate_);
        note_sent(FrameType::Beacon, total, air_time(phy_, bits, control_rate_, false));
        return;
    }

    if (sending_association_) {
        sending_association_ = false;
        packet::Packet pk = build_association();
        const std::uint64_t bits = kDataHeaderBits + 8;
        const std::uint64_t total = send_frame(std::move(pk), false, bits, control_rate_);
        note_sent(FrameType::Action, total, air_time(phy_, bits, control_rate_, false));
        return;
    }

    if (!current_) prepare_next_frame();
    if (!current_ || fragments_.empty()) return;

    const std::uint64_t body_bits = frag_bits_[frag_index_];
    const std::uint64_t mac_bits = kDataHeaderBits + body_bits;
    const bool more_frag = frag_index_ + 1 < fragments_.size();
    const std::uint64_t next_bits =
        more_frag ? kDataHeaderBits + frag_bits_[frag_index_ + 1] : 0;

    // RTS/CTS. MEASURED (fact 30): the comparison is
    // (MSDU size + MPDU header) > threshold, in bits, with the threshold in octets times 8 and
    // -1 meaning never; it uses the WHOLE MSDU's size and not the fragment's, and a broadcast
    // MSDU is never protected because there is nobody to send the CTS.
    const bool want_rts = rts_required_ && !cts_received_;
    if (want_rts && !rts_in_flight_) {
        const SimTime dur = rts_duration(mac_bits);
        rts_duration_ = dur;
        packet::Packet pk = build_control_frame(FrameType::Rts, current_->dest, dur);
        rts_in_flight_ = true;
        expected_ = FrameType::Cts;
        ++rts_sent_;
        const std::uint64_t total = send_frame(std::move(pk), true, kRtsBits, control_rate_);
        note_sent(FrameType::Rts, total, air_time(phy_, kRtsBits, control_rate_, true));
        return;
    }

    cts_received_ = false;
    response_due_ = SimTime{};
    const std::int64_t immediate = (role_ == BssRole::Station && ap_address_ != kApUnconnected &&
                                    current_->dest != kBroadcastAddr)
                                       ? ap_address_
                                       : current_->dest;
    const SimTime dur = current_->dest == kBroadcastAddr ? SimTime{} : data_duration(more_frag, next_bits);
    packet::Packet pk = build_data_frame(fragments_[frag_index_], immediate, current_->dest, more_frag,
                                         static_cast<int>(frag_index_), short_retry_count_ + long_retry_count_ > 0,
                                         dur);

    // MEASURED (fact 15): the media access delay is recorded when the FIRST fragment starts its
    // FIRST transmission, i.e. the time from the MSDU being handed to the DCF to the moment it
    // reaches the air. It is written once per MSDU, not once per attempt.
    if (frag_index_ == 0 && !media_access_measured_) {
        media_access_measured_ = true;
        const double md = (now - current_->arrival).seconds();
        if (mac_delay_.valid()) op_stat_write(mac_delay_, md);
        if (g_mac_delay_.valid()) op_stat_write(g_mac_delay_, md);
    }

    expected_ = current_->dest == kBroadcastAddr ? FrameType::None : FrameType::Ack;
    ++fragments_sent_;
    const std::uint64_t total = send_frame(std::move(pk), false, mac_bits, data_rate_);
    note_sent(FrameType::Data, total, air_time(phy_, mac_bits, data_rate_, false));
}

void WlanMac::transmit_exit() { handle_common_interrupt(); }

std::uint64_t WlanMac::send_frame(packet::Packet pk, bool control, std::uint64_t mac_bits, double rate) {
    const std::uint64_t charged = charge_air_time(pk, phy_, mac_bits, rate, control);
    tx_busy_ = true;
    tx_complete_seen_ = false;
    // Finding W18: one reception may be marked bad per transmission, as the reference's own guard
    // allows (`wlan_frame_transmit`, 1902-1906).
    self_overlap_armable_ = true;
    ++frames_sent_;
    (void)op_pk_send(std::move(pk), kStrmToPhy);
    return charged;
}

void WlanMac::prepare_next_frame() {
    if (hld_.empty()) return;
    current_ = std::move(hld_.front());
    hld_.pop_front();
    // MEASURED (finding W8): taking an MSDU into service does not change the reference's count -
    // it still holds the MSDU - so there is nothing to write here. The write happens when the
    // MSDU COMPLETES, in on_success() and drop_current().
    current_seq_ = seq_counter_;
    seq_counter_ = (seq_counter_ + 1) % kSeqNumWrap;
    short_retry_count_ = 0;
    long_retry_count_ = 0;
    frag_index_ = 0;
    media_access_measured_ = false;
    reset_cw();
    fragment_current();
}

void WlanMac::fragment_current() {
    fragments_.clear();
    frag_bits_.clear();
    rts_required_ = false;
    if (!current_) return;
    const std::uint64_t total = current_->bits;
    // MEASURED (facts 29 and 30, corrected): the reference applies both thresholds when the
    // MSDU's destination is unicast OR the station is a non-AP member of an infrastructure BSS,
    // because such a station sends even a broadcast MSDU to its access point - a unicast MAC
    // destination that acknowledges it. This module sends a broadcast MSDU straight onto the air
    // in every role, so it exempts it in every role; the two agree for an ad-hoc station and an
    // access point and differ for a BSS member's broadcast. Open item 14.
    const bool unicast_on_air = current_->dest >= 0;
    rts_required_ = rts_threshold_octets_ > 0 && unicast_on_air &&
                    total + kDataHeaderBits > static_cast<std::uint64_t>(rts_threshold_octets_) * 8;
    // MEASURED (fact 29): the threshold is an attribute in OCTETS which the model
    // multiplies by 8 to get bits, -1 means "None", the comparison is against the MSDU's own size
    // and NOT against the MAC frame's, and each fragment but the last carries exactly the
    // threshold in bits. `read_attributes` has already refused a non-positive threshold that is
    // not the sentinel, so `limit` below cannot be zero.
    const bool fragmenting = frag_threshold_octets_ > 0 && unicast_on_air &&
                             total > static_cast<std::uint64_t>(frag_threshold_octets_) * 8;
    if (!fragmenting) {
        fragments_.push_back(current_->body);
        frag_bits_.push_back(total);
        return;
    }
    const std::uint64_t limit = static_cast<std::uint64_t>(frag_threshold_octets_) * 8;
    // MEASURED: num_fragments = total / limit, remainder = total - num * limit; a non-zero
    // remainder adds one more fragment, and a zero remainder makes the last fragment a full one.
    std::uint64_t num = total / limit;
    std::uint64_t remainder = total - num * limit;
    if (remainder != 0)
        ++num;
    else
        remainder = limit;
    // MEASURED: more than 16 fragments per MSDU is an error in the reference, which prints a
    // diagnostic naming "Large Packet Processing". Here it drops the MSDU and says so.
    if (num > kMaxFragmentsPerMsdu) {
        report_fragment_overflow(num);
        fragments_.push_back(current_->body);
        frag_bits_.push_back(total);
        return;
    }
    // The first fragment carries the real packet, so the receiver can reassemble by keeping it;
    // the rest are clones of the right abstract size, which is what the air time is charged on.
    for (std::uint64_t i = 0; i < num; ++i) {
        const std::uint64_t take = (i + 1 == num) ? remainder : limit;
        packet::Packet frag = (i == 0)
                                  ? current_->body
                                  : current_->body.clone(
                                        module().network().packet_ids(module().partition()));
        frag.set_abstract_size(take);
        fragments_.push_back(std::move(frag));
        frag_bits_.push_back(take);
    }
}

void WlanMac::report_fragment_overflow(std::uint64_t wanted) {
    module().network().report({process::RunError::Kind::Kp, self_,
            "an MSDU needs " + std::to_string(wanted) + " fragments and at most " +
                std::to_string(kMaxFragmentsPerMsdu) +
                " are allowed; raise the fragmentation threshold or lower the packet size",
            module().now()});
}

packet::Packet WlanMac::build_data_frame(const packet::Packet& body, std::int64_t dest,
                                         std::int64_t final_dest, bool more_frag, int frag_number,
                                         bool retry, SimTime duration) {
    auto fmt = module().network().formats().find(fmt_name::kWlanMac);
    packet::Packet pk = packet::Packet::create(module().network().packet_ids(module().partition()),
                                               module().now(), fmt);
    (void)pk.set_uint(fd::kPlcp, kPlcpOverheadBits);
    (void)pk.set_uint(fd::kType, static_cast<std::uint64_t>(FrameType::Data));
    (void)pk.set_uint(fd::kToDs, role_ == BssRole::Station ? 1u : 0u);
    (void)pk.set_uint(fd::kFromDs, role_ == BssRole::AccessPoint ? 1u : 0u);
    (void)pk.set_uint(fd::kMoreFrag, more_frag ? 1u : 0u);
    (void)pk.set_uint(fd::kRetry, retry ? 1u : 0u);
    (void)pk.set_double(fd::kDuration, duration_field(duration));
    (void)pk.set_int(fd::kAddress1, dest);
    (void)pk.set_int(fd::kAddress2, my_address_);
    (void)pk.set_int(fd::kAddress3, final_dest);
    (void)pk.set_uint(fd::kSequenceControl,
                      (static_cast<std::uint64_t>(current_seq_) << kFragNumBits) |
                          (static_cast<std::uint64_t>(frag_number) & kFragNumMask));
    (void)pk.set_uint(fd::kMsduId, current_ ? current_->id : 0);
    (void)pk.set_uint(fd::kMsduBits, current_ ? current_->bits : 0);
    (void)pk.set_double(fd::kArrivalTime, current_ ? current_->arrival.seconds() : 0.0);
    (void)pk.set_int(fd::kProtocolType, current_ ? current_->protocol : -1);
    (void)pk.set_int(fd::kOriginAddr,
                     (current_ && current_->origin != kUnsetAddr) ? current_->origin : my_address_);
    // Every frame leaves with Accept set: it is the receiver's ecc stage that clears it.
    (void)pk.set_int(fd::kAccept, 1);
    (void)pk.set_packet(fd::kFrameBody, body);
    return pk;
}

packet::Packet WlanMac::build_control_frame(FrameType type, std::int64_t rx_addr, SimTime duration) {
    auto fmt = module().network().formats().find(fmt_name::kWlanControl);
    packet::Packet pk = packet::Packet::create(module().network().packet_ids(module().partition()),
                                               module().now(), fmt);
    (void)pk.set_uint(cfd::kPlcp, kPlcpOverheadBits);
    (void)pk.set_uint(cfd::kType, static_cast<std::uint64_t>(type));
    (void)pk.set_double(cfd::kDuration, duration_field(duration));
    (void)pk.set_int(cfd::kRxAddr, rx_addr);
    (void)pk.set_int(cfd::kTxAddr, my_address_);
    (void)pk.set_int(cfd::kAccept, 1);
    return pk;
}

packet::Packet WlanMac::build_beacon() {
    auto fmt = module().network().formats().find(fmt_name::kWlanMac);
    packet::Packet pk = packet::Packet::create(module().network().packet_ids(module().partition()),
                                               module().now(), fmt);
    (void)pk.set_uint(fd::kPlcp, kPlcpOverheadBits);
    (void)pk.set_uint(fd::kType, static_cast<std::uint64_t>(FrameType::Beacon));
    (void)pk.set_int(fd::kAddress1, kBroadcastAddr);
    (void)pk.set_int(fd::kAddress2, my_address_);
    (void)pk.set_int(fd::kAddress3, bss_id_);
    (void)pk.set_double(fd::kBeaconTimestamp, module().now().seconds());
    (void)pk.set_double(fd::kBeaconInterval, beacon_interval_.seconds());
    (void)pk.set_int(fd::kAccept, 1);
    return pk;
}

packet::Packet WlanMac::build_association() {
    auto fmt = module().network().formats().find(fmt_name::kWlanMac);
    packet::Packet pk = packet::Packet::create(module().network().packet_ids(module().partition()),
                                               module().now(), fmt);
    (void)pk.set_uint(fd::kPlcp, kPlcpOverheadBits);
    (void)pk.set_uint(fd::kType, static_cast<std::uint64_t>(FrameType::Action));
    // The association bit goes in its own field: `Accept` belongs to the ecc stage (fact 32).
    (void)pk.set_uint(fd::kAssociation, static_cast<std::uint64_t>(kAssociationBit));
    (void)pk.set_int(fd::kAccept, 1);
    (void)pk.set_int(fd::kAddress1, ap_address_);
    (void)pk.set_int(fd::kAddress2, my_address_);
    (void)pk.set_int(fd::kAddress3, bss_id_);
    return pk;
}

// ---- frame end and responses -----------------------------------------------------------------

void WlanMac::frm_end_enter() {
    // FRM_END is the one place that consumes the outcome of a transmission or of a wait for a
    // response. The exit executive of WAIT_FOR_RESPONSE must NOT consume it, because the
    // transition condition is evaluated after that executive has run.
    tx_complete_seen_ = false;
    transmitting_ = false;
    const SimTime now = module().now();

    if (sending_response_) {
        // An ACK or a CTS has left; nothing follows it.
        sending_response_ = false;
        return;
    }
    if (response_timeout_) {
        response_timeout_ = false;
        const bool was_rts = rts_in_flight_;
        rts_in_flight_ = false;
        expected_ = FrameType::None;
        // MEASURED (fact 31): a failed RTS, or a failed data frame that did not require RTS,
        // counts against the SHORT retry limit; only an RTS-protected data frame counts long.
        on_failure(was_rts || !rts_required_);
        return;
    }
    if (ack_received_) {
        ack_received_ = false;
        if (frag_index_ + 1 < fragments_.size()) {
            // The next fragment follows the ACK after a SIFS and without a new backoff
            // (802.11 9.2.5.5): the station keeps the medium for the whole MSDU.
            ++frag_index_;
            // MEASURED (finding W3): the reference writes Retransmission Attempts on EVERY data
            // frame's ACK, not once per MSDU, and resets BOTH retry counters there -- the
            // statistic and the two resets sit together in the ACK branch, ahead of the
            // fragment-count decrement. Ours wrote nothing here and reset only the short
            // counter, so a four-fragment MSDU produced one sample instead of four and a long
            // count survived across fragments to trip the long limit on a fragment that had
            // never failed.
            write_retransmission_attempts(short_retry_count_ + long_retry_count_);
            short_retry_count_ = 0;
            long_retry_count_ = 0;
            need_backoff_ = false;
            cts_received_ = true;  // reuses the "continue after SIFS" path
            response_due_ = now + phy_.sifs;
        } else {
            on_success();
        }
        return;
    }
    if (cts_received_) {
        // The CTS arrived; the data frame is next, and transmit_enter will send it.
        expected_ = FrameType::None;
        return;
    }
    if (expected_ != FrameType::None) {
        const SimTime t = now + (expected_ == FrameType::Cts ? cts_timeout() : ack_timeout());
        if (auto h = op_intrpt_schedule_self(t, kFrameTimeout)) timeout_ev_ = *h;
        return;
    }
    // A broadcast frame is never acknowledged: it is done the moment it has left.
    if (current_ && current_->dest == kBroadcastAddr) {
        if (frag_index_ + 1 < fragments_.size())
            ++frag_index_;
        else
            on_success();
    }
}

void WlanMac::wait_response_exit() {
    if (op_intrpt_type().value_or(IntrptType::Invalid) == IntrptType::Self &&
        op_intrpt_code().value_or(-1) == kFrameTimeout) {
        timeout_ev_ = Evhandle{};
        response_timeout_ = true;
        // MEASURED (finding W1): the reference's WAIT_FOR_RESPONSE exit executive does two more
        // things on this interrupt, and ours did neither. It sets `wait_eifs_dur` -- a response
        // that never came means a collision at the receiver, which this station could not hear,
        // and the EIFS is what protects the ACK that may yet follow it -- and in the DCF
        // (non-PCF) branch it resets `nav_duration = current_time` with the comment "so that the
        // retransmission is not unnecessarily delayed". Both are at the interrupt itself, not at
        // the discard.
        ++response_timeouts_;
        wait_eifs_ = true;
        ++eifs_arms_;
        need_backoff_ = true;
        nav_ = module().now();
        return;
    }
    const bool was_busy = receiver_busy_;
    handle_common_interrupt();
    // MEASURED (finding W1, and the half the register's entry does not mention): the reference
    // CANCELS the frame-timeout interrupt the moment its receiver goes busy, or a frame is
    // received -- its own comment is "Clear the frame timeout interrupt once the receiver is
    // busy or the frame is received". That is what makes `EIFS - DIFS` a workable timer at all.
    // SIFS + T(ACK) is exactly the round trip with ZERO propagation, so a timer of that length
    // expires before any ACK that has crossed real distance: at the 400 m of the hidden-terminal
    // scenario the ACK is 2.67 us late and every single exchange fails. The reference never
    // reaches that, because the ACK's reception BEGINS about 12.7 us after the data frame ends
    // and kills the timer there; the timer only ever fires when nothing arrived at all.
    //
    // When the medium falls idle again with the response still outstanding the reference re-arms
    // the timer -- its frame-transmit routine re-schedules it on every invocation that still has
    // an expected frame type -- so a frame addressed to somebody else restarts the wait rather
    // than ending it.
    if (!was_busy && receiver_busy_) {
        if (op_ev_valid(timeout_ev_)) (void)op_ev_cancel(timeout_ev_);
        timeout_ev_ = Evhandle{};
    } else if (was_busy && !receiver_busy_ && expected_ != FrameType::None && !ack_received_ &&
               !cts_received_ && !op_ev_valid(timeout_ev_)) {
        if (auto h = op_intrpt_schedule_self(module().now() + response_timeout_duration(), kFrameTimeout))
            timeout_ev_ = *h;
    }
}

void WlanMac::write_retransmission_attempts(int attempts) {
    const double v = static_cast<double>(attempts);
    if (retrans_.valid()) op_stat_write(retrans_, v);
    if (g_retrans_.valid()) op_stat_write(g_retrans_, v);
}

void WlanMac::on_success() {
    // MEASURED (fact 16, and finding W3): Retransmission Attempts is written as the number of
    // retries the frame needed (short + long), so 0 for a frame that got through first time.
    // This is the LAST fragment's ACK; each earlier fragment wrote its own sample where the
    // burst continued.
    write_retransmission_attempts(short_retry_count_ + long_retry_count_);
    if (current_) {
        for (std::size_t i = 1; i < fragments_.size(); ++i) op_pk_destroy(fragments_[i]);
    }
    fragments_.clear();
    frag_bits_.clear();
    frag_index_ = 0;
    current_.reset();
    write_queue_size();
    short_retry_count_ = 0;
    long_retry_count_ = 0;
    expected_ = FrameType::None;
    cts_received_ = false;
    ack_received_ = false;
    response_timeout_ = false;
    response_due_ = SimTime{};
    reset_cw();
    // The post-transmission contention window: the next frame contends again, and (finding W40,
    // `wlan_mac.pr.c:5647-5648` for an acknowledged frame, `:3106` for a broadcast one) the window
    // is owed whether or not a next frame is waiting.
    need_backoff_ = true;
    cw_required_ = true;
}

void WlanMac::on_failure(bool short_frame) {
    ++retry_events_;
    if (short_frame)
        ++short_retry_count_;
    else
        ++long_retry_count_;
    cts_received_ = false;
    // MEASURED (fact 17): the frame is discarded when either counter reaches its limit.
    if (short_retry_count_ >= short_retry_limit_ || long_retry_count_ >= long_retry_limit_) {
        drop_current(true);
        return;
    }
    grow_cw();
    need_backoff_ = true;
    backoff_slots_ = kBackoffSlotsUnset;
}

void WlanMac::drop_current(bool retry_limit) {
    const std::uint64_t bits = current_ ? current_->bits : 0;
    if (retry_limit) {
        // MEASURED (finding W3): the reference writes Retransmission Attempts on this path too,
        // as `short + long - 1`, with its own reason: "Subtract one from the total of the retry
        // counts since the last retransmission actually didn't happen as a result of reaching
        // the limit". Ours wrote nothing at all, so the statistic was a mean over successes
        // only. The write is ahead of the drop statistics and of the counter resets, as it is
        // there.
        write_retransmission_attempts(short_retry_count_ + long_retry_count_ - 1);
        ++dropped_retry_;
        if (drop_retry_bits_.valid()) {
            op_stat_write(drop_retry_bits_, static_cast<double>(bits));
            op_stat_write(drop_retry_bits_, 0.0);
        }
        if (drop_retry_pk_.valid()) {
            op_stat_write(drop_retry_pk_, 1.0);
            op_stat_write(drop_retry_pk_, 0.0);
        }
        if (g_drop_retry_.valid()) {
            op_stat_write(g_drop_retry_, static_cast<double>(bits));
            op_stat_write(g_drop_retry_, 0.0);
        }
    }
    for (packet::Packet& f : fragments_) op_pk_destroy(f);
    fragments_.clear();
    frag_bits_.clear();
    frag_index_ = 0;
    current_.reset();
    write_queue_size();
    short_retry_count_ = 0;
    long_retry_count_ = 0;
    expected_ = FrameType::None;
    cts_received_ = false;
    ack_received_ = false;
    response_timeout_ = false;
    response_due_ = SimTime{};
    reset_cw();
    need_backoff_ = true;
    // Finding W40: `wlan_mac.pr.c:6590`, a dropped frame owes the window too ("prevents us going
    // to IDLE state ... and then may attempt to transmit a packet without waiting for a full
    // backoff period").
    cw_required_ = true;
}

// ---- timing ----------------------------------------------------------------------------------

// MEASURED (finding W1): the reference's wait-for-response timer is `eifs_time - difs_time` and
// nothing else, with its own comment saying so: "the timer duration is equal to EIFS - DIFS,
// which is SIFS + ACK transmission time with PLCP header". That quantity is built on the PHY's
// LOWEST mandatory rate, not on this station's control rate, because the EIFS is defined on it;
// and it is the same timer for a CTS as for an ACK, because the reference computes it once,
// without consulting `expected_frame_type`.
//
// Ours was `SIFS + slot_time + T(ACK at the control rate)`, the standard's ACKTimeout rather
// than the model's: on 11b 334 us against the reference's 314 us.
SimTime WlanMac::response_timeout_duration() const { return eifs(phy_) - phy_.difs(); }

SimTime WlanMac::ack_timeout() const { return response_timeout_duration(); }

SimTime WlanMac::cts_timeout() const { return response_timeout_duration(); }

SimTime WlanMac::data_duration(bool more_frag, std::uint64_t next_frag_mac_bits) const {
    SimTime d = phy_.sifs + air_time(phy_, kAckBits, control_rate_, true);
    if (more_frag)
        d = d + phy_.sifs + air_time(phy_, next_frag_mac_bits, data_rate_, false) + phy_.sifs +
            air_time(phy_, kAckBits, control_rate_, true);
    return d;
}

// MEASURED (finding W4): the reference reserves exactly one data frame and its answer, whatever
// the fragment count - CTS + ACK + this fragment + three SIFS, and nothing for the fragment after
// it (`wlan_mac.pr.m`, the two lines that build the RTS duration, extracted 3285-3286 of
// `strings -n 1`). The next fragment is covered by the DATA frame's own duration field and by the
// ACK's, not by the RTS's. Ours called `data_duration(more_frag, ...)`, which added a further
// SIFS, the next fragment's air time, another SIFS and another ACK, so every station hearing the
// RTS of a fragmented MSDU stayed silent about a millisecond too long.
SimTime WlanMac::rts_duration(std::uint64_t data_mac_bits) const {
    return phy_.sifs + air_time(phy_, kCtsBits, control_rate_, true) + phy_.sifs +
           air_time(phy_, data_mac_bits, data_rate_, false) + phy_.sifs +
           air_time(phy_, kAckBits, control_rate_, true);
}

// ---- conditions ------------------------------------------------------------------------------

bool WlanMac::c_frame_to_transmit() const {
    return response_to_send_ != FrameType::None || sending_beacon_ || sending_association_ ||
           current_.has_value() || !hld_.empty();
}

bool WlanMac::c_medium_is_idle() const { return medium_idle_now(); }

bool WlanMac::c_deference_off() const {
    const auto type = op_intrpt_type();
    if (!type || *type != IntrptType::Self) return false;
    const int code = op_intrpt_code().value_or(-1);
    if (code != kDeferenceOff && code != kNavReset) return false;
    // MEASURED: an ACK goes out even if the receiver is busy again; anything else waits.
    return !receiver_busy_ || response_to_send_ == FrameType::Ack ||
           response_to_send_ == FrameType::Cts;
}

bool WlanMac::c_perform_backoff() const {
    // PERFORM_BACKOFF is `backoff_flag || perform_cw` (`wlan_mac.pr.c:245`), and the deference
    // sets perform_cw whenever cw_required is (`:6456-6457`, `:6467-6470`) unless the station is
    // about to answer a frame or follow its CTS (`:6418-6427`). Finding W40: without the second
    // half, a station that answered a frame inside its contention window would go on to TRANSMIT
    // with nothing to send.
    if (response_to_send_ != FrameType::None) return false;
    return need_backoff_ || (cw_required_ && !cts_received_);
}

bool WlanMac::c_backoff_completed() const {
    const auto type = op_intrpt_type();
    if (!type || *type != IntrptType::Self) return false;
    if (op_intrpt_code().value_or(-1) != kBackoffElapsed) return false;
    ++const_cast<WlanMac*>(this)->backoff_completions_;
    if (!medium_idle_now()) {
        // The medium went busy between the arming and the expiry without the station noticing -
        // it should not be able to, but if it ever does the station defers rather than talks
        // over the top of somebody.
        const_cast<WlanMac*>(this)->backoff_frozen_ = true;
        return false;
    }
    // Finding W40: an expiry with nothing to send is the end of a contention window, and goes to
    // IDLE (c_cw_completed_idle) rather than to TRANSMIT.
    return c_frame_to_transmit();
}

bool WlanMac::c_cw_completed_idle() const {
    // CW_COMPLETED && !data_frame_to_send (`wlan_mac.pr.c:254-255`, `:288`). The same expiry as
    // c_backoff_completed, which this excludes by the frame test; no side effect, because
    // c_backoff_completed keeps the count and the freeze.
    const auto type = op_intrpt_type();
    if (!type || *type != IntrptType::Self) return false;
    if (op_intrpt_code().value_or(-1) != kBackoffElapsed) return false;
    return medium_idle_now() && !c_frame_to_transmit();
}

void WlanMac::tr_cw_completed_idle() {
    // BACKOFF's exit for CW_COMPLETED (`wlan_mac.pr.c:8045-8052`): the slots are unset and both
    // contention-window flags cleared, so the station is free to go IDLE.
    backoff_pending_ = false;
    backoff_frozen_ = false;
    backoff_ev_ = Evhandle{};
    backoff_slots_ = kBackoffSlotsUnset;
    cw_required_ = false;
}

bool WlanMac::c_transmission_complete() const { return tx_complete_seen_; }

bool WlanMac::c_wait_for_frame() const { return expected_ != FrameType::None; }

bool WlanMac::c_frm_end_defer() const {
    return expected_ == FrameType::None && (c_frame_to_transmit() || cw_required_);
}

bool WlanMac::c_response_done() const { return ack_received_ || cts_received_ || response_timeout_; }

void WlanMac::log(std::string line) const {
    module().network().log_at(module(), std::string(kModel) + ": " + std::move(line));
}

void register_mac_model(process::ProcessModelRegistry& reg) { (void)reg.add<WlanMac>(std::string(kModel)); }

}  // namespace netlab::wireless
