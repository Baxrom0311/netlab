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
#include "netlab/refport/ref_process.hpp"
#include "netlab/wireless/pipeline.hpp"

namespace netlab::refport {
namespace {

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

}  // namespace netlab::refport
