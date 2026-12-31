// The two stages of the reference's WLAN pipeline that read what the reference's MAC writes into
// its frame, for a radio pipeline that carries the reference's own wlan_mac.
// PROVENANCE: ADAPTED FROM THE REFERENCE. wlan_txdel is pipeline_stages/wlan_txdel.ps.c:41-62 of
// OPNET Modeler 14.5 and wlan_ber is pipeline_stages/wlan_ber.ps.c:41-86, re-expressed over this
// product's TransmissionData; the curve choice and the processing gain are the wireless module's
// own port of the same file (wireless::stages::wlan_modulation_name, wlan_processing_gain_db).
// What is ours, stated: the reference keeps the rate in a transmission-data attribute
// (OPC_TDA_RA_TX_DRATE, written by wlan_txdel at :62 and read by wlan_ber at :56), which
// TransmissionData has no slot for, so wlan_ber reads it where wlan_txdel did -- from the
// frame. A frame without the field (no reference MAC sent it) falls back to the transmitter
// channel's rate, which is what the kernel's own dra_txdel and the wireless module's wlan_ber
// read; the reference's stage has no such case (op_pk_nfd_get_dbl fails and the rate is unset).
#include <cstdint>

#include "netlab/netmodel/pipeline.hpp"
#include "netlab/process/kp.hpp"
#include "netlab/refport/ref_process.hpp"
#include "netlab/refport/ref_wlan_power.h"
#include "netlab/refport/unimplemented.hpp"
#include "netlab/wireless/medium.hpp"
#include "netlab/wireless/pipeline.hpp"

namespace netlab::refport {
namespace {

// OMSC_JAMMER_ENCAP_FLAG_INDEX (ref/include/jammers.h:29), which wlan_power.ps.c:156 tests.
constexpr int kJammerEncapFlag = 24;
// OPC_TDA_RA_TX_CH_OBJID (kernel_include/p_td_const.h), as WirelessShared::write_tda numbers it.
constexpr int kTdaTxChObjid = 68;

// `op_pk_nfd_get_dbl (pkptr, "Tx Data Rate", &tx_drate)` (wlan_txdel.ps.c:44).
double frame_rate(const netmodel::TransmissionData& td, const netmodel::StageContext& c) {
    if (c.packet != nullptr)
        if (auto r = c.packet->get_double("Tx Data Rate"); r && *r > 0.0) return *r;
    return td.tx_attrs != nullptr ? td.tx_attrs->data_rate_bps : 0.0;
}

}  // namespace

netmodel::Stage wlan_txdel_stage() {
    return [](netmodel::TransmissionData& td, const netmodel::StageContext& c) {
        // :47 pklen = op_pk_total_size_get; :51 tx_delay = pklen / tx_drate; :55 OPC_TDA_RA_TX_DELAY.
        // The quotient in this kernel's exact picoseconds, as the kernel's own txdel takes it.
        td.tx_delay = netmodel::stages::transmission_delay(td.size_bits, frame_rate(td, c));
    };
}

netmodel::Stage wlan_ber_stage() {
    return [](netmodel::TransmissionData& td, const netmodel::StageContext& c) {
        // :56 the rate the frame was sent at; :57 wlan_modulation_get; :61-73 the processing gain;
        // :76 eff_snr = snr + proc_gain; :79 op_tbl_mod_ber; :82 OPC_TDA_RA_BER.
        const double rate = frame_rate(td, c);
        const netmodel::ModulationCurve* curve =
            c.modulations != nullptr ? c.modulations->find(wireless::stages::wlan_modulation_name(rate)) : nullptr;
        td.ber = curve != nullptr ? curve->ber(td.snr_db + wireless::stages::wlan_processing_gain_db(rate)) : 0.0;
    };
}

// The receiver lock of wlan_power.ps.c (src/ref_wlan_power.c), behind the wireless module's power
// computation. PROVENANCE: ADAPTED FROM THE REFERENCE, pipeline_stages/wlan_power.ps.c:140-306.
// What is ours, stated: the reference reads its receiver channel's object id out of the
// transmission data (OPC_TDA_RA_RX_CH_OBJID, :158); here it is the registration's channel object,
// which is the object the reference's MAC hangs its state on (wlan_mac.pr.c:1597). A receiver
// channel with no state hung on it -- no reference MAC behind it -- is left as the power stage left
// it; the reference's stage would dereference a nil pointer there.
netmodel::Stage wlan_power_stage(const wireless::WirelessShared& shared, netmodel::Stage power) {
    return [&shared, power = std::move(power)](netmodel::TransmissionData& td, const netmodel::StageContext& c) {
        if (power) power(td, c);  // :63-86, the received power
        if (td.node_failed) {     // :144-149
            td.match = netmodel::MatchStatus::Noise;
            return;
        }
        const auto radio = shared.radio_of(td.rx);
        if (!radio) return;
        const auto state = process::kp::op_ima_obj_state_get(shared.radio(*radio).channel_obj);
        if (!state || *state == nullptr) return;
        const bool jammer = c.packet != nullptr && c.packet->valid() &&
                            process::kp::op_pk_encap_flag_is_set(*c.packet, kJammerEncapFlag).value_or(false);
        int refused = 0;
        const int status = nl_wlan_power_rx_state(*state, c.now.seconds(), td.rcvd_power_w, td.end_rx.seconds(),
                                                  td.match == netmodel::MatchStatus::Noise ? 1 : 0, jammer ? 1 : 0,
                                                  &refused);
        if ((refused & NL_WLAN_POWER_REFUSED_ACCEPT_FIELD) != 0)
            unimplemented("wlan_power.ps.c:199-201 (a promoted neighbour-BSS frame's Accept field)");
        if ((refused & NL_WLAN_POWER_REFUSED_BEACON_EVAL) != 0 && c.packet != nullptr && c.packet->valid()) {
            // :246-260 and :272-285, the reference's own calls (src/ref_wlan_power.c). In scan mode
            // wlan_ap_reliability_eval reads OPC_TDA_RA_TX_CH_OBJID (wlan_support.ex.c:1157, :1165),
            // which the reference's kernel sets before any stage runs and this medium writes only
            // at delivery (WirelessShared::write_tda): it is set here, to the value write_tda gives
            // it. The packet is the receiver's own copy (RadioReceiver's Reception), not const
            // there, and a frame that reaches this branch is noise and is destroyed, not delivered.
            auto& pk = const_cast<packet::Packet&>(*c.packet);
            if (const auto t = shared.radio_of(td.tx); t && shared.radio(*t).channel_obj != process::kInvalidObjId)
                (void)process::kp::op_td_set_dbl(pk, kTdaTxChObjid, static_cast<double>(shared.radio(*t).channel_obj));
            (void)nl_wlan_power_beacon_eval(*state, &pk);
        }
        if (status == NL_WLAN_POWER_NOISE) td.match = netmodel::MatchStatus::Noise;
        if (status == NL_WLAN_POWER_VALID) td.match = netmodel::MatchStatus::Valid;
    };
}

std::expected<void, std::string> install_wlan_stages(wireless::WirelessShared& shared) {
    auto& p = shared.pipeline();
    if (auto r = p.replace(wireless::StageId::TxDel, wlan_txdel_stage()); !r)
        return std::unexpected("installing the reference's wlan_txdel failed: " + r.error());
    if (auto r = p.replace(wireless::StageId::Ber, wlan_ber_stage()); !r)
        return std::unexpected("installing the reference's wlan_ber failed: " + r.error());
    if (auto r = p.replace(wireless::StageId::Power, wlan_power_stage(shared, p.stage(wireless::StageId::Power))); !r)
        return std::unexpected("installing the reference's wlan_power failed: " + r.error());
    return {};
}

}  // namespace netlab::refport
