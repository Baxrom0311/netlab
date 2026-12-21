#include "netlab/wireless/constants.hpp"

#include <cmath>

#include "netlab/netmodel/pipeline.hpp"

namespace netlab::wireless {

std::string_view to_string(PhyType p) {
    switch (p) {
        case PhyType::Fhss: return "fhss";
        case PhyType::DsssLong: return "dsss-long";
        case PhyType::DsssShort: return "dsss-short";
        case PhyType::InfraRed: return "infra-red";
        case PhyType::Ofdm11a: return "ofdm-11a";
        case PhyType::ErpOfdm11g: return "erp-ofdm-11g";
    }
    return "unknown";
}

// Every spelling this accepts must include the one `to_string(PhyType)` produces: `WlanBuilder`
// writes the attribute with `to_string(opt.phy)` (`builder.cpp:125`) and this reads it back, so a
// name that is not listed here silently becomes 802.11b. Three were not listed - `ofdm-11a`,
// `erp-ofdm-11g` and `dsss-long` - which made every 802.11a and 802.11g station this builder has
// ever produced an 802.11b station, with 11b's slot time, SIFS, CWmin and PLCP preamble. Found
// while measuring finding W17, whose observable is an 11g slot time; the round trip is pinned by
// a test in `test_phy.cpp` so the next name added cannot drop out of it.
PhyType phy_from_string(std::string_view s) {
    if (s == "Frequency Hopping" || s == "fhss") return PhyType::Fhss;
    if (s == "Direct Sequence" || s == "dsss" || s == "dsss-long" || s == "11b")
        return PhyType::DsssLong;
    if (s == "Direct Sequence Short" || s == "dsss-short") return PhyType::DsssShort;
    if (s == "Infrared" || s == "infra-red") return PhyType::InfraRed;
    if (s == "OFDM (802.11a)" || s == "ofdm-11a" || s == "11a") return PhyType::Ofdm11a;
    if (s == "Extended Rate PHY (802.11g)" || s == "erp-ofdm-11g" || s == "11g" || s == "erp-ofdm")
        return PhyType::ErpOfdm11g;
    return PhyType::DsssLong;
}

PhyParams phy_params(PhyType p, double data_rate_bps) {
    PhyParams q;
    q.phy = p;
    switch (p) {
        case PhyType::Fhss:
            q.slot_time = SimTime::from_us(50);
            q.sifs = SimTime::from_us(28);
            q.cw_min = 15;
            q.cw_max = 1023;
            q.plcp_control = kPlcpFhss;
            q.plcp_data = kPlcpFhss;
            break;
        case PhyType::DsssLong:
            q.slot_time = SimTime::from_us(20);
            q.sifs = SimTime::from_us(10);
            q.cw_min = 31;
            q.cw_max = 1023;
            q.plcp_control = kPlcpDsssLong;
            q.plcp_data = kPlcpDsssLong;
            break;
        case PhyType::DsssShort:
            q.slot_time = SimTime::from_us(20);
            q.sifs = SimTime::from_us(10);
            q.cw_min = 31;
            q.cw_max = 1023;
            // A short-preamble station still sends its control frames with the long preamble a
            // long-preamble peer can decode; only the data preamble is short.
            q.plcp_control = kPlcpDsssLong;
            q.plcp_data = kPlcpDsssShort;
            break;
        case PhyType::InfraRed:
            q.slot_time = SimTime::from_us(8);
            q.sifs = SimTime::from_us(10);
            q.cw_min = 63;
            q.cw_max = 1023;
            q.plcp_control = kPlcpIr1Mbps;
            q.plcp_data = (data_rate_bps == 1'000'000.0) ? kPlcpIr1Mbps : kPlcpIr2Mbps;
            break;
        case PhyType::Ofdm11a:
            q.slot_time = SimTime::from_us(9);
            q.sifs = SimTime::from_us(16);
            q.cw_min = 15;
            q.cw_max = 1023;
            q.plcp_control = kPlcpOfdm;
            q.plcp_data = kPlcpOfdm;
            q.min_mandatory_rate_bps = kOfdmMinMandatoryRate;
            q.channel_bandwidth_hz = kOfdmChannelBandwidthHz;
            q.channel_spacing_hz = kOfdmChannelSpacingHz;
            q.first_channel_min_freq_hz = kOfdmFirstChannelMinFreqHz;
            q.channel_count = kOfdmChannelCount;
            break;
        case PhyType::ErpOfdm11g:
            q.slot_time = SimTime::from_us(9);
            q.sifs = SimTime::from_us(10);
            q.cw_min = 15;
            q.cw_max = 1023;
            // MEASURED (finding W13): the reference's init sets BOTH to the OFDM preamble for
            // 802.11g (extracted lines 1117-1118, "Assume ERP-OFDM preamble. We will adjust the
            // overhead amount if regular long or short DSSS preambles are used") and
            // `plcp_overhead` does the adjusting per frame. `kPlcpDsssLong` stood here because
            // the control rate was always 1 Mbit/s, which is the one rate for which the per-frame
            // function answers the long preamble.
            q.plcp_control = kPlcpOfdm;
            q.plcp_data = kPlcpOfdm;
            q.signal_extension = kSignalExtension11g;
            break;
    }
    return q;
}

SimTime eifs(const PhyParams& p) {
    return p.difs() + p.sifs + frame_tx_time(p, kAckBits, p.min_mandatory_rate_bps, true);
}

double control_frame_rate(PhyType p, double data_rate_bps) {
    // Descending, see the derivation above the declaration in constants.hpp.
    static constexpr double k11a[3] = {24'000'000.0, 12'000'000.0, 6'000'000.0};
    static constexpr double k11g[7] = {24'000'000.0, 12'000'000.0, 11'000'000.0, 6'000'000.0,
                                       5'500'000.0,  2'000'000.0,  1'000'000.0};
    if (p == PhyType::Ofdm11a) {
        for (const double r : k11a)
            if (data_rate_bps >= r) return r;
        return k11a[2];
    }
    if (p == PhyType::ErpOfdm11g) {
        for (const double r : k11g)
            if (data_rate_bps >= r) return r;
        return k11g[6];
    }
    return kDsssMinMandatoryRate;
}

// ADAPTED FROM THE REFERENCE (finding W13), `wlan_non_11b_plcp_overhead_compute` and
// `wlan_plcp_overhead_ofdm_compute`, extracted `strings -n 1` lines 2556-2618:
//
//      if (data_rate > 5500000.0 && data_rate != 11000000.0)
//          FRET (wlan_plcp_overhead_ofdm_compute (mpdu_length, data_rate));
//      else if (data_rate != 1000000.0 && wlan_flags->non_erp_present == OPC_FALSE)
//          FRET (WLANC_PLCP_OVERHEAD_DSSS_SHORT);
//      else FRET (WLANC_PLCP_OVERHEAD_DSSS_LONG);
//
//      N_dbps    = (int) (data_rate * 4.0 / 1.0E06);
//      data_size = N_dbps * (int) ceil ((double)(mpdu_length + WLANC_SERVICE_AND_TAIL_SIZE) / N_dbps);
//      padding   = data_size - ((int) mpdu_length + WLANC_SERVICE_AND_TAIL_SIZE);
//      FRET (plcp_overhead_<control|data> + (WLANC_SERVICE_AND_TAIL_SIZE + padding) / data_rate);
//
// `non_erp_present` is always FALSE here, because this module has no non-ERP detection at all -
// that is finding W17, deliberately open.
SimTime plcp_overhead(const PhyParams& p, std::uint64_t mpdu_bits, double rate_bps, bool control) {
    const SimTime base = control ? p.plcp_control : p.plcp_data;
    if (p.phy != PhyType::Ofdm11a && p.phy != PhyType::ErpOfdm11g) return base;
    if (rate_bps > 5'500'000.0 && rate_bps != 11'000'000.0) {
        const std::int64_t n_dbps = static_cast<std::int64_t>(rate_bps * 4.0 / 1.0e6);
        if (n_dbps <= 0) return base;
        // The reference's `ceil` is over doubles; integer ceiling division is the same answer for
        // positive operands and cannot lose a bit to the mantissa.
        const std::int64_t total = static_cast<std::int64_t>(mpdu_bits) +
                                   static_cast<std::int64_t>(kServiceAndTailBits);
        const std::int64_t data_size = n_dbps * ((total + n_dbps - 1) / n_dbps);
        const std::int64_t padding = data_size - total;
        return base + SimTime::from_seconds(
                          static_cast<double>(static_cast<std::int64_t>(kServiceAndTailBits) + padding) /
                          rate_bps);
    }
    // A DSSS rate on an OFDM PHY: the short preamble unless the rate is 1 Mbit/s.
    return rate_bps != 1'000'000.0 ? kPlcpDsssShort : kPlcpDsssLong;
}

SimTime frame_tx_time(const PhyParams& p, std::uint64_t bits, double rate_bps, bool control) {
    if (!(rate_bps > 0.0)) return SimTime{};
    SimTime t = netmodel::stages::transmission_delay(bits, rate_bps);
    t = t + plcp_overhead(p, bits, rate_bps, control);
    if (carries_signal_extension(p, rate_bps)) t = t + p.signal_extension;
    return t;
}

bool carries_signal_extension(const PhyParams& p, double rate_bps) {
    // MEASURED: the 802.11g signal extension applies above 5.5 Mbit/s but not at 11 Mbit/s,
    // because 11 Mbit/s is a DSSS rate the ERP station keeps.
    return p.signal_extension.ps() != 0 && rate_bps > 5'500'000.0 && rate_bps != 11'000'000.0;
}

double dsss_channel_min_freq_hz(int channel) {
    if (channel < 1 || channel > kDsssChannelCount) return 0.0;
    return kDsssFirstChannelMinFreqHz + static_cast<double>(channel - 1) * kDsssChannelSpacingHz;
}

int channels_for_no_overlap(const PhyParams& p) {
    if (!(p.channel_spacing_hz > 0.0)) return 1;
    return static_cast<int>(std::ceil(p.channel_bandwidth_hz / p.channel_spacing_hz));
}

}  // namespace netlab::wireless
