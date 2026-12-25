// The `ber` stage's seam for ns-3's 802.11 error rate models. See error_rate.hpp.
#include "netlab/wireless/error_rate.hpp"
#include "netlab/wireless/pipeline.hpp"

#include <cmath>

namespace netlab::wireless::error_rate {

std::expected<void, std::string> validate(const Config& c) {
    if (!(c.ofdm_channel_width_mhz > 0.0) || !std::isfinite(c.ofdm_channel_width_mhz))
        return std::unexpected("error rate: the OFDM channel width must be positive and finite");
    return {};
}

std::optional<double> chunk_success_rate(const Config& c, double data_rate_bps, double sinr, std::uint64_t nbits) {
    if (c.model == Model::Reference) return std::nullopt;
    const auto mode = ns3::mode_for_rate(data_rate_bps);
    if (!mode) return std::nullopt;
    double s = 0.0;
    if (mode->mod_class == ns3::ModulationClass::Dsss || mode->mod_class == ns3::ModulationClass::HrDsss) {
        // ErrorRateModel::GetChunkSuccessRate: the same DSSS functions whichever model is chosen.
        s = ns3::dsss_chunk_success_rate(*mode, sinr, nbits, c.cck);
    } else {
        switch (c.model) {
        case Model::Yans: s = ns3::yans_chunk_success_rate(*mode, sinr, nbits, c.ofdm_channel_width_mhz); break;
        case Model::Nist: s = ns3::nist_chunk_success_rate(*mode, sinr, nbits); break;
        case Model::TableBased:
            s = ns3::table_based_chunk_success_rate(*mode, sinr, nbits, c.table_size_threshold_bytes,
                                                    c.ofdm_channel_width_mhz, c.cck);
            break;
        case Model::Reference: return std::nullopt;
        }
    }
    if (!(s >= 0.0)) return 0.0;  // NaN included
    return s > 1.0 ? 1.0 : s;
}

double equivalent_ber(double success, std::uint64_t nbits) {
    if (nbits == 0 || success >= 1.0) return 0.0;
    if (!(success > 0.0)) return 1.0;
    return -std::expm1(std::log(success) / static_cast<double>(nbits));
}

netmodel::Stage ber_stage(const Config& c) {
    netmodel::Stage reference = stages::wlan_ber();
    if (c.model == Model::Reference) return reference;
    return [c, reference](netmodel::TransmissionData& td, const netmodel::StageContext& ctx) {
        // The rate the frame was sent at (finding W47), as the reference stage reads it.
        double rate = stages::frame_rate_bps(td, ctx);
        if (!(rate > 0.0) && td.rx_attrs) rate = td.rx_attrs->data_rate_bps;
        const double sinr = std::pow(10.0, 0.1 * td.snr_db);  // ns-3's DbToRatio; 0 at -inf, inf at +inf
        const auto s = chunk_success_rate(c, rate, sinr, td.segment_bits);
        if (!s) {
            reference(td, ctx);
            return;
        }
        td.ber = equivalent_ber(*s, td.segment_bits);
    };
}

}  // namespace netlab::wireless::error_rate
