#pragma once
// PROVENANCE: imported from ns-3, https://gitlab.com/nsnam/ns-3-dev, commit
// 8e24dcabcfe202dd00184eb362b56cfc3064fcd9 (2026-12-22), licence GPL-2.0-only, used under the
// owner's third-party decision of 2026-12-21 (sim/docs/wireless.md section 12.2). Files:
//   src/wifi/model/non-ht/dsss-error-rate-model.cc        (c) 2010 The Boeing Company (Gary Pei)
//   src/wifi/model/nist-error-rate-model.cc               (c) 2010 The Boeing Company (Gary Pei)
//   src/wifi/model/yans-error-rate-model.cc               (c) 2005,2006 INRIA (Mathieu Lacage)
//   src/wifi/model/table-based-error-rate-model.cc        (c) 2020 University of Washington
//   src/wifi/model/error-rate-model.cc (GetChunkSuccessRate's DSSS dispatch) (c) 2005,2006 INRIA
//   src/wifi/model/reference/error-rate-tables.cc         (c) 2020 University of Washington
//                                                          (in ns3_error_rate_tables.cpp)
// Each function cites the ns-3 lines it came from; the arithmetic is ns-3's, operation for
// operation, so the results agree with ns-3.46 to the last digit where both use the same libm
// (sim/docs/wireless.md section 13.5).
//
// WHAT CHANGED. ns-3's models are Objects behind ErrorRateModel::GetChunkSuccessRate(WifiMode,
// WifiTxVector, snr, nbits, ...). Here they are free functions of a small `Mode` (modulation
// class, constellation size, code rate, data rate) that this file derives from the data rate
// alone, for the 802.11b DSSS/HR-DSSS rates and the 802.11a/g OFDM rates; HT/VHT/HE modes, MIMO
// and LDPC are not imported. One substantive change: ns-3 evaluates the CCK symbol error
// probability with GSL's adaptive quadrature (gsl_integration_qagiu, relative tolerance 1e-7)
// when built with GSL, and with a Matlab curve fit when not. GSL is not a dependency of this
// tree, so the integral is evaluated here by a fixed composite Gauss-Legendre rule over the
// interval where the integrand is not negligible, rearranged so that the symbol error
// probability is summed directly rather than obtained as 1 minus a number close to 1 (see
// symbol_error_prob_16_cck). The Matlab fit is kept as the other choice, as in ns-3.
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace netlab::wireless::ns3 {

// ---- the WifiMode subset this file needs ------------------------------------------------------

enum class ModulationClass : std::uint8_t { Dsss, HrDsss, ErpOfdm, Ofdm };
enum class CodeRate : std::uint8_t { None, R1_2, R2_3, R3_4, R5_6 };

struct Mode {
    ModulationClass mod_class = ModulationClass::Dsss;
    std::uint16_t constellation = 2;
    CodeRate code_rate = CodeRate::None;
    std::uint64_t data_rate_bps = 0;
    // WifiMode::GetPhyRate for a 20 MHz OFDM mode: the data rate divided by the code rate.
    std::uint64_t phy_rate_bps() const;
};

// The ns-3 mode of an 802.11b rate (1, 2, 5.5, 11 Mbit/s: DsssRate1Mbps .. DsssRate11Mbps) or an
// 802.11a/g rate (6 .. 54 Mbit/s: ErpOfdmRate6Mbps .. ErpOfdmRate54Mbps when `erp`, else
// OfdmRate6Mbps ..); nullopt for any other rate. ns-3's tables, wifi-phy-common and
// erp-ofdm-phy.cc / ofdm-phy.cc / dsss-phy.cc, give the constellation and code rate of each.
std::optional<Mode> mode_for_rate(double data_rate_bps, bool erp = true);

// ---- DSSS / HR-DSSS (dsss-error-rate-model.cc) -----------------------------------------------

enum class CckMethod : std::uint8_t {
    Integral,   // ns-3 with GSL: the symbol error probability integral (here by our quadrature)
    MatlabFit,  // ns-3 without GSL: the Matlab berfit curves
};

double dqpsk_function(double x);                                       // :35-40
double dsss_dbpsk_success_rate(double sinr, std::uint64_t nbits);      // :43-49
double dsss_dqpsk_success_rate(double sinr, std::uint64_t nbits);      // :52-58
double dsss_dqpsk_cck5_5_success_rate(double sinr, std::uint64_t nbits, CckMethod m = CckMethod::Integral);  // :61-92
double dsss_dqpsk_cck11_success_rate(double sinr, std::uint64_t nbits, CckMethod m = CckMethod::Integral);   // :95-130
// 1 - integral_{-beta}^{inf} (2 Phi(x + beta) - 1)^(n - 1) phi(x) dx with beta = sqrt(2 e2), n = 8
// (SymbolErrorProb16Cck :144-167, its integrand IntegralFunction :134-141).
double symbol_error_prob_16_cck(double e2);
double symbol_error_prob_256_cck(double e1);  // :170-173

// ErrorRateModel::GetChunkSuccessRate's dispatch of a DSSS/HR-DSSS mode (error-rate-model.cc:53-82),
// which every ns-3 error rate model shares.
double dsss_chunk_success_rate(const Mode& mode, double sinr, std::uint64_t nbits, CckMethod m = CckMethod::Integral);

// ---- NIST (nist-error-rate-model.cc) ---------------------------------------------------------

double nist_bpsk_ber(double snr);                                    // :41-48
double nist_qpsk_ber(double snr);                                    // :51-58
double nist_qam_ber(std::uint16_t constellation, double snr);        // :61-71
double nist_calculate_pe(double p, std::uint8_t b_value);            // :104-152
std::uint8_t nist_b_value(CodeRate r);                               // :173-191
double nist_chunk_success_rate(const Mode& mode, double snr, std::uint64_t nbits);  // :194-222, with GetFec*Ber :74-170

// ---- YANS (yans-error-rate-model.cc) ---------------------------------------------------------

double yans_bpsk_ber(double snr, double signal_spread_mhz, std::uint64_t phy_rate);                  // :41-49
double yans_qam_ber(double snr, unsigned m, double signal_spread_mhz, std::uint64_t phy_rate);       // :52-65
std::uint32_t yans_factorial(std::uint32_t k);                                                        // :68-77
double yans_binomial(std::uint32_t k, double p, std::uint32_t n);                                     // :80-86
double yans_calculate_pd(double ber, unsigned d);                                                     // :89-134
double yans_chunk_success_rate(const Mode& mode, double snr, std::uint64_t nbits, double channel_width_mhz = 20.0);  // :186-399, with GetFec*Ber :137-183

// ---- table-based (table-based-error-rate-model.cc and reference/error-rate-tables.cc) ---------

using SnrPerTable = std::vector<std::pair<double /* SNR, dB */, double /* PER */>>;
inline constexpr std::uint16_t kErrorTableBccSmallFrameSize = 32;    // bytes (error-rate-tables.h)
inline constexpr std::uint16_t kErrorTableBccLargeFrameSize = 1458;  // bytes
inline constexpr std::uint8_t kErrorTableBccMaxNumMcs = 10;
extern const SnrPerTable kAwgnErrorTableBcc32[kErrorTableBccMaxNumMcs];
extern const SnrPerTable kAwgnErrorTableBcc1458[kErrorTableBccMaxNumMcs];

double table_round_snr(double snr_db, double precision = 2);  // RoundSnr (:69-74)
std::optional<std::uint8_t> table_mcs_for_mode(const Mode& mode);  // GetMcsForMode (:77-136), non-HT part
// The PER of a BCC-coded MCS from the tables (:139-241 without the fallback): nullopt when the MCS
// has no table, which is when ns-3 calls its fallback model.
std::optional<double> table_bcc_per(std::uint8_t mcs, double snr, std::uint64_t nbits, std::uint64_t size_threshold_bytes = 400);
// TableBasedErrorRateModel::GetChunkSuccessRate with ns-3's default fallback, YANS (:139-241; the fallback attribute :41-45).
double table_based_chunk_success_rate(const Mode& mode, double snr, std::uint64_t nbits,
                                      std::uint64_t size_threshold_bytes = 400, double channel_width_mhz = 20.0,
                                      CckMethod cck = CckMethod::Integral);

}  // namespace netlab::wireless::ns3
