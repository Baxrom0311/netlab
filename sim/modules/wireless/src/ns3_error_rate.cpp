// PROVENANCE: see ns3_error_rate.hpp. Imported from ns-3-dev commit
// 8e24dcabcfe202dd00184eb362b56cfc3064fcd9, GPL-2.0-only; each function cites its ns-3 lines.
// Two changes are marked CHANGED where they are made: the CCK integral's quadrature (GSL is not a
// dependency here) and a domain guard on DQPSK.
#include "netlab/wireless/ns3_error_rate.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace netlab::wireless::ns3 {

namespace {
constexpr double kSqrt2 = std::numbers::sqrt2;  // M_SQRT2
constexpr double kPi = std::numbers::pi;        // M_PI
}  // namespace

// ---- modes --------------------------------------------------------------------------------------

std::uint64_t Mode::phy_rate_bps() const {
    // WifiPhy::CalculatePhyRate: dataRate / codeRatio, as an integer number of bit/s.
    switch (code_rate) {
    case CodeRate::R1_2: return data_rate_bps * 2;
    case CodeRate::R2_3: return data_rate_bps * 3 / 2;
    case CodeRate::R3_4: return data_rate_bps * 4 / 3;
    case CodeRate::R5_6: return data_rate_bps * 6 / 5;
    case CodeRate::None: return data_rate_bps;
    }
    return data_rate_bps;
}

std::optional<Mode> mode_for_rate(double r, bool erp) {
    // dsss-phy.cc (DsssRate1Mbps, DsssRate2Mbps; HR-DSSS DsssRate5_5Mbps, DsssRate11Mbps) and
    // ofdm-phy.cc / erp-ofdm-phy.cc (the eight 20 MHz rates).
    const ModulationClass ofdm = erp ? ModulationClass::ErpOfdm : ModulationClass::Ofdm;
    struct Row {
        double rate;
        ModulationClass c;
        std::uint16_t constellation;
        CodeRate code;
    };
    const std::array<Row, 12> rows = {{
        {1e6, ModulationClass::Dsss, 2, CodeRate::None},
        {2e6, ModulationClass::Dsss, 4, CodeRate::None},
        {5.5e6, ModulationClass::HrDsss, 16, CodeRate::None},
        {11e6, ModulationClass::HrDsss, 256, CodeRate::None},
        {6e6, ofdm, 2, CodeRate::R1_2},
        {9e6, ofdm, 2, CodeRate::R3_4},
        {12e6, ofdm, 4, CodeRate::R1_2},
        {18e6, ofdm, 4, CodeRate::R3_4},
        {24e6, ofdm, 16, CodeRate::R1_2},
        {36e6, ofdm, 16, CodeRate::R3_4},
        {48e6, ofdm, 64, CodeRate::R2_3},
        {54e6, ofdm, 64, CodeRate::R3_4},
    }};
    for (const Row& row : rows)
        if (row.rate == r) return Mode{row.c, row.constellation, row.code, static_cast<std::uint64_t>(row.rate)};
    return std::nullopt;
}

// ---- DSSS / HR-DSSS ---------------------------------------------------------------------------

double dqpsk_function(double x) {  // dsss-error-rate-model.cc:35-40
    return ((kSqrt2 + 1.0) / std::sqrt(8.0 * kPi * kSqrt2)) * (1.0 / std::sqrt(x)) * std::exp(-(2.0 - kSqrt2) * x);
}

double dsss_dbpsk_success_rate(double sinr, std::uint64_t nbits) {  // :43-49
    double EbN0 = sinr * 22000000.0 / 1000000.0;  // 1 bit per symbol with 1 MSPS
    double ber = 0.5 * std::exp(-EbN0);
    return std::pow((1.0 - ber), static_cast<double>(nbits));
}

double dsss_dqpsk_success_rate(double sinr, std::uint64_t nbits) {  // :52-58
    double EbN0 = sinr * 22000000.0 / 1000000.0 / 2.0;  // 2 bits per symbol, 1 MSPS
    double ber = dqpsk_function(EbN0);
    // CHANGED: below an SINR of about -18.7 dB the approximation exceeds 1, and ns-3 then raises
    // the negative 1 - ber to the power nbits -- a success rate above 1 for an even frame
    // length, or anywhere in (0, 1) when 1 < ber < 2. A bit error probability of 1 or more
    // decodes nothing.
    if (!(ber < 1.0)) return 0.0;
    return std::pow((1.0 - ber), static_cast<double>(nbits));
}

namespace {

// Gauss-Legendre nodes and weights on [-1, 1], by Newton's iteration on the Legendre polynomial
// (computed once; a fixed sequence of operations, so the same on every run).
template <std::size_t N>
struct GaussLegendre {
    std::array<double, N> x{}, w{};
    GaussLegendre() {
        for (std::size_t i = 0; i < N; ++i) {
            double z = std::cos(kPi * (static_cast<double>(i) + 0.75) / (static_cast<double>(N) + 0.5));
            double dp = 0.0;
            for (int it = 0; it < 100; ++it) {
                double p0 = 1.0, p1 = 0.0;
                for (std::size_t j = 1; j <= N; ++j) {
                    const double p2 = p1;
                    p1 = p0;
                    const double jj = static_cast<double>(j);
                    p0 = ((2.0 * jj - 1.0) * z * p1 - (jj - 1.0) * p2) / jj;
                }
                dp = static_cast<double>(N) * (z * p0 - p1) / (z * z - 1.0);
                const double dz = p0 / dp;
                z -= dz;
                if (std::abs(dz) < 1e-16) break;
            }
            x[i] = z;
            w[i] = 2.0 / ((1.0 - z * z) * dp * dp);
        }
    }
};

const GaussLegendre<16>& gl16() {
    static const GaussLegendre<16> g;
    return g;
}

}  // namespace

double symbol_error_prob_16_cck(double e2) {  // :144-167, the integrand :134-141
    // ns-3: sep = 1 - integral_{-beta}^{inf} (2 Phi(x + beta) - 1)^(n-1) exp(-x^2/2)/sqrt(2 pi) dx,
    // beta = sqrt(2 e2), n = 8, by gsl_integration_qagiu (epsabs 0, epsrel 1e-7), and sep = 0
    // when GSL reports an error estimate of exactly 0.
    //
    // CHANGED: the same quantity, evaluated without GSL and without the cancellation in 1 - (a
    // number close to 1). With y = x + beta, 2 Phi(y) - 1 = erf(y / sqrt 2), and since the
    // Gaussian integrates to 1 - Phi(-beta) over [-beta, inf),
    //   sep = Phi(-beta) + integral_0^inf (1 - erf(y/sqrt 2)^7) phi(y - beta) dy.
    // 1 - erf^7 <= 7 erfc(y/sqrt 2) <= 7 exp(-y^2/2), so the integrand is at most
    // 7 phi(0) exp(-beta^2/4) exp(-(y - beta/2)^2): outside beta/2 +- 7 it is below e^-49 of its
    // largest possible value, and the integral is taken over [max(0, beta/2 - 7), beta/2 + 7] by
    // 16-point Gauss-Legendre on panels of 0.5. 1 - erf^7 is computed as -expm1(7 log1p(-erfc)).
    if (!(e2 > 0.0)) e2 = 0.0;
    if (std::isinf(e2)) return 0.0;
    const double beta = std::sqrt(2.0 * e2);
    const double n = 8.0;
    const double inv_sqrt_2pi = 1.0 / std::sqrt(2.0 * kPi);
    auto f = [&](double y) {
        const double c = std::erfc(y / kSqrt2);
        const double one_minus_erf_pow = -std::expm1((n - 1.0) * std::log1p(-c));
        const double d = y - beta;
        return one_minus_erf_pow * std::exp(-d * d / 2.0) * inv_sqrt_2pi;
    };
    double sep = 0.5 * std::erfc(beta / kSqrt2);  // Phi(-beta)
    const double lo = std::max(0.0, beta / 2.0 - 7.0);
    const double hi = beta / 2.0 + 7.0;
    const double width = 0.5;
    const auto panels = static_cast<std::size_t>(std::ceil((hi - lo) / width));
    const auto& g = gl16();
    double integral = 0.0;
    for (std::size_t k = 0; k < panels; ++k) {
        const double a = lo + width * static_cast<double>(k);
        const double b = std::min(hi, a + width);
        const double mid = (a + b) / 2.0, half = (b - a) / 2.0;
        double s = 0.0;
        for (std::size_t i = 0; i < g.x.size(); ++i) s += g.w[i] * f(mid + half * g.x[i]);
        integral += s * half;
    }
    sep += integral;
    return std::min(1.0, sep);
}

double symbol_error_prob_256_cck(double e1) {  // :170-173
    return 1.0 - std::pow(1.0 - symbol_error_prob_16_cck(e1 / 2.0), 2.0);
}

namespace {
// The non-GSL branch of :61-130: the Matlab berfit curves, perfect above an SIR of 10 and
// impossible below 0.1 (:28-32).
constexpr double kWlanSirPerfect = 10.0;
constexpr double kWlanSirImpossible = 0.1;
}  // namespace

double dsss_dqpsk_cck5_5_success_rate(double sinr, std::uint64_t nbits, CckMethod m) {  // :61-92
    if (m == CckMethod::Integral) {
        double EbN0 = sinr * 22000000.0 / 1375000.0 / 4.0;
        double sep = symbol_error_prob_16_cck(4.0 * EbN0 / 2.0);
        return std::min(1.0, std::pow(1.0 - sep, static_cast<double>(nbits) / 4.0));
    }
    double ber;
    if (sinr > kWlanSirPerfect) {
        ber = 0.0;
    } else if (sinr < kWlanSirImpossible) {
        ber = 0.5;
    } else {
        double a1 = 5.3681634344056195e-001;
        double a2 = 3.3092430025608586e-003;
        double a3 = 4.1654372361004000e-001;
        double a4 = 1.0288981434358866e+000;
        ber = a1 * std::exp(-std::pow((sinr - a2) / a3, a4));
    }
    return std::min(1.0, std::pow((1.0 - ber), static_cast<double>(nbits)));
}

double dsss_dqpsk_cck11_success_rate(double sinr, std::uint64_t nbits, CckMethod m) {  // :95-130
    if (m == CckMethod::Integral) {
        double EbN0 = sinr * 22000000.0 / 1375000.0 / 8.0;
        double sep = symbol_error_prob_256_cck(8.0 * EbN0 / 2.0);
        return std::min(1.0, std::pow(1.0 - sep, static_cast<double>(nbits) / 8.0));
    }
    double ber;
    if (sinr > kWlanSirPerfect) {
        ber = 0.0;
    } else if (sinr < kWlanSirImpossible) {
        ber = 0.5;
    } else {
        double a1 = 7.9056742265333456e-003;
        double a2 = -1.8397449399176360e-001;
        double a3 = 1.0740689468707241e+000;
        double a4 = 1.0523316904502553e+000;
        double a5 = 3.0552298746496687e-001;
        double a6 = 2.2032715128698435e+000;
        ber = (a1 * sinr * sinr + a2 * sinr + a3) / (sinr * sinr * sinr + a4 * sinr * sinr + a5 * sinr + a6);
    }
    return std::min(1.0, std::pow((1.0 - ber), static_cast<double>(nbits)));
}

double dsss_chunk_success_rate(const Mode& mode, double sinr, std::uint64_t nbits, CckMethod m) {
    // error-rate-model.cc:53-82: every model sends DSSS and HR-DSSS here, by data rate.
    switch (mode.data_rate_bps) {
    case 1000000: return dsss_dbpsk_success_rate(sinr, nbits);
    case 2000000: return dsss_dqpsk_success_rate(sinr, nbits);
    case 5500000: return dsss_dqpsk_cck5_5_success_rate(sinr, nbits, m);
    case 11000000: return dsss_dqpsk_cck11_success_rate(sinr, nbits, m);
    default: return 0.0;  // ns-3: NS_ASSERT("undefined DSSS/HR-DSSS datarate"), then 0
    }
}

namespace {
bool is_dsss(const Mode& m) { return m.mod_class == ModulationClass::Dsss || m.mod_class == ModulationClass::HrDsss; }
}  // namespace

// ---- NIST -----------------------------------------------------------------------------------

double nist_bpsk_ber(double snr) {  // nist-error-rate-model.cc:41-48
    double z = std::sqrt(snr);
    double ber = 0.5 * std::erfc(z);
    return ber;
}

double nist_qpsk_ber(double snr) {  // :51-58
    double z = std::sqrt(snr / 2.0);
    double ber = 0.5 * std::erfc(z);
    return ber;
}

double nist_qam_ber(std::uint16_t constellationSize, double snr) {  // :61-71
    // The integer arithmetic is ns-3's: (2 * (M - 1)) / 3 in int, and bitsPerSymbol a uint8_t.
    double z = std::sqrt(snr / ((2 * (constellationSize - 1)) / 3));
    auto bitsPerSymbol = static_cast<std::uint8_t>(std::sqrt(static_cast<double>(constellationSize)));
    double ber = ((bitsPerSymbol - 1) / (bitsPerSymbol * std::log2(static_cast<double>(bitsPerSymbol)))) * std::erfc(z);
    return ber;
}

double nist_calculate_pe(double p, std::uint8_t bValue) {  // :104-152
    double D = std::sqrt(4.0 * p * (1.0 - p));
    double pe = 1.0;
    if (bValue == 1) {
        // code rate 1/2, use table 3.1.1
        pe = 0.5 * (36.0 * std::pow(D, 10) + 211.0 * std::pow(D, 12) + 1404.0 * std::pow(D, 14) +
                    11633.0 * std::pow(D, 16) + 77433.0 * std::pow(D, 18) + 502690.0 * std::pow(D, 20) +
                    3322763.0 * std::pow(D, 22) + 21292910.0 * std::pow(D, 24) + 134365911.0 * std::pow(D, 26));
    } else if (bValue == 2) {
        // code rate 2/3, use table 3.1.2
        pe = 1.0 / (2.0 * bValue) *
             (3.0 * std::pow(D, 6) + 70.0 * std::pow(D, 7) + 285.0 * std::pow(D, 8) + 1276.0 * std::pow(D, 9) +
              6160.0 * std::pow(D, 10) + 27128.0 * std::pow(D, 11) + 117019.0 * std::pow(D, 12) +
              498860.0 * std::pow(D, 13) + 2103891.0 * std::pow(D, 14) + 8784123.0 * std::pow(D, 15));
    } else if (bValue == 3) {
        // code rate 3/4, use table 3.1.2
        pe = 1.0 / (2.0 * bValue) *
             (42.0 * std::pow(D, 5) + 201.0 * std::pow(D, 6) + 1492.0 * std::pow(D, 7) + 10469.0 * std::pow(D, 8) +
              62935.0 * std::pow(D, 9) + 379644.0 * std::pow(D, 10) + 2253373.0 * std::pow(D, 11) +
              13073811.0 * std::pow(D, 12) + 75152755.0 * std::pow(D, 13) + 428005675.0 * std::pow(D, 14));
    } else if (bValue == 5) {
        // code rate 5/6, use table V from D. Haccoun and G. Begin, "High-Rate Punctured
        // Convolutional Codes for Viterbi Sequential Decoding", IEEE Transactions on
        // Communications, Vol. 32, Issue 3, pp.315-319.
        pe = 1.0 / (2.0 * bValue) *
             (92.0 * std::pow(D, 4.0) + 528.0 * std::pow(D, 5.0) + 8694.0 * std::pow(D, 6.0) +
              79453.0 * std::pow(D, 7.0) + 792114.0 * std::pow(D, 8.0) + 7375573.0 * std::pow(D, 9.0) +
              67884974.0 * std::pow(D, 10.0) + 610875423.0 * std::pow(D, 11.0) + 5427275376.0 * std::pow(D, 12.0) +
              47664215639.0 * std::pow(D, 13.0));
    }
    return pe;  // ns-3: NS_ASSERT(false) for any other bValue
}

std::uint8_t nist_b_value(CodeRate r) {  // :173-191
    switch (r) {
    case CodeRate::R3_4: return 3;
    case CodeRate::R2_3: return 2;
    case CodeRate::R1_2: return 1;
    case CodeRate::R5_6: return 5;
    case CodeRate::None: break;
    }
    return 0;  // ns-3: NS_FATAL_ERROR("Unknown code rate")
}

namespace {
// GetFecBpskBer, GetFecQpskBer, GetFecQamBer (:74-101, :155-170): the same tail on a different ber.
double nist_fec(double ber, std::uint64_t nbits, std::uint8_t bValue) {
    if (ber == 0.0) return 1.0;
    double pe = nist_calculate_pe(ber, bValue);
    pe = std::min(pe, 1.0);
    double pms = std::pow(1 - pe, static_cast<double>(nbits));
    return pms;
}
}  // namespace

double nist_chunk_success_rate(const Mode& mode, double snr, std::uint64_t nbits) {  // :194-222
    if (is_dsss(mode)) return dsss_chunk_success_rate(mode, snr, nbits);
    const std::uint8_t b = nist_b_value(mode.code_rate);
    if (mode.constellation == 2) return nist_fec(nist_bpsk_ber(snr), nbits, b);
    if (mode.constellation == 4) return nist_fec(nist_qpsk_ber(snr), nbits, b);
    return nist_fec(nist_qam_ber(mode.constellation, snr), nbits, b);
}

// ---- YANS -----------------------------------------------------------------------------------

double yans_bpsk_ber(double snr, double signalSpread, std::uint64_t phyRate) {  // :41-49
    double EbNo = snr * signalSpread * 1e6 / static_cast<double>(phyRate);
    double z = std::sqrt(EbNo);
    double ber = 0.5 * std::erfc(z);
    return ber;
}

double yans_qam_ber(double snr, unsigned int m, double signalSpread, std::uint64_t phyRate) {  // :52-65
    double EbNo = snr * signalSpread * 1e6 / static_cast<double>(phyRate);
    double z = std::sqrt((1.5 * std::log2(static_cast<double>(m)) * EbNo) / (m - 1.0));
    double z1 = ((1.0 - 1.0 / std::sqrt(static_cast<double>(m))) * std::erfc(z));
    double z2 = 1 - std::pow((1 - z1), 2);
    double ber = z2 / std::log2(static_cast<double>(m));
    return ber;
}

std::uint32_t yans_factorial(std::uint32_t k) {  // :68-77 (a uint32_t, as in ns-3)
    std::uint32_t fact = 1;
    while (k > 0) {
        fact *= k;
        k--;
    }
    return fact;
}

double yans_binomial(std::uint32_t k, double p, std::uint32_t n) {  // :80-86
    // The coefficient is an integer division of uint32_t values, as in ns-3 (exact for the
    // distances used here, n <= 11).
    double retval = yans_factorial(n) / (yans_factorial(k) * yans_factorial(n - k)) * std::pow(p, static_cast<double>(k)) *
                    std::pow(1 - p, static_cast<double>(n - k));
    return retval;
}

double yans_calculate_pd(double ber, unsigned int d) {  // :89-134
    double pd = 0;
    if ((d % 2) == 0) {  // CalculatePdEven
        unsigned int dstart = d / 2 + 1;
        unsigned int dend = d;
        for (unsigned int i = dstart; i < dend; i++) pd += yans_binomial(i, ber, d);
        pd += 0.5 * yans_binomial(d / 2, ber, d);
    } else {  // CalculatePdOdd
        unsigned int dstart = (d + 1) / 2;
        unsigned int dend = d;
        for (unsigned int i = dstart; i < dend; i++) pd += yans_binomial(i, ber, d);
    }
    return pd;
}

namespace {
double yans_fec_bpsk(double snr, std::uint64_t nbits, double signalSpread, std::uint64_t phyRate, std::uint32_t dFree,
                     std::uint32_t adFree) {  // :137-155
    double ber = yans_bpsk_ber(snr, signalSpread, phyRate);
    if (ber == 0.0) return 1.0;
    double pd = yans_calculate_pd(ber, dFree);
    double pmu = adFree * pd;
    pmu = std::min(pmu, 1.0);
    double pms = std::pow(1 - pmu, static_cast<double>(nbits));
    return pms;
}
double yans_fec_qam(double snr, std::uint64_t nbits, double signalSpread, std::uint64_t phyRate, std::uint32_t m,
                    std::uint32_t dFree, std::uint32_t adFree, std::uint32_t adFreePlusOne) {  // :158-183
    double ber = yans_qam_ber(snr, m, signalSpread, phyRate);
    if (ber == 0.0) return 1.0;
    /* first term */
    double pd = yans_calculate_pd(ber, dFree);
    double pmu = adFree * pd;
    /* second term */
    pd = yans_calculate_pd(ber, dFree + 1);
    pmu += adFreePlusOne * pd;
    pmu = std::min(pmu, 1.0);
    double pms = std::pow(1 - pmu, static_cast<double>(nbits));
    return pms;
}
}  // namespace

double yans_chunk_success_rate(const Mode& mode, double snr, std::uint64_t nbits, double w) {  // :186-399
    if (is_dsss(mode)) return dsss_chunk_success_rate(mode, snr, nbits);
    const std::uint64_t phyRate = mode.phy_rate_bps();
    const bool half = mode.code_rate == CodeRate::R1_2;
    switch (mode.constellation) {
    case 2: return half ? yans_fec_bpsk(snr, nbits, w, phyRate, 10, 11) : yans_fec_bpsk(snr, nbits, w, phyRate, 5, 8);
    case 4:
        return half ? yans_fec_qam(snr, nbits, w, phyRate, 4, 10, 11, 0) : yans_fec_qam(snr, nbits, w, phyRate, 4, 5, 8, 31);
    case 16:
        return half ? yans_fec_qam(snr, nbits, w, phyRate, 16, 10, 11, 0)
                    : yans_fec_qam(snr, nbits, w, phyRate, 16, 5, 8, 31);
    case 64:
        if (mode.code_rate == CodeRate::R2_3) return yans_fec_qam(snr, nbits, w, phyRate, 64, 6, 1, 16);
        if (mode.code_rate == CodeRate::R5_6) return yans_fec_qam(snr, nbits, w, phyRate, 64, 4, 14, 69);
        return yans_fec_qam(snr, nbits, w, phyRate, 64, 5, 8, 31);
    default: return 0;  // 256-, 1024- and 4096-QAM are HT/VHT/HE modes, not imported
    }
}

// ---- table-based ----------------------------------------------------------------------------

double table_round_snr(double snr, double precision) {  // :69-74
    const auto multiplier = std::round(std::pow(10.0, precision));
    return std::floor(snr * multiplier + 0.5) / multiplier;
}

std::optional<std::uint8_t> table_mcs_for_mode(const Mode& mode) {  // :77-136, the non-HT part
    std::optional<std::uint8_t> mcs;
    if (mode.mod_class != ModulationClass::Ofdm && mode.mod_class != ModulationClass::ErpOfdm) return mcs;
    const CodeRate codeRate = mode.code_rate;
    if (mode.constellation == 2) {
        if (codeRate == CodeRate::R1_2) mcs = 0;
        // No MCS uses BPSK and a Coding Rate of 3/4
    } else if (mode.constellation == 4) {
        if (codeRate == CodeRate::R1_2) mcs = 1;
        else if (codeRate == CodeRate::R3_4) mcs = 2;
    } else if (mode.constellation == 16) {
        if (codeRate == CodeRate::R1_2) mcs = 3;
        else if (codeRate == CodeRate::R3_4) mcs = 4;
    } else if (mode.constellation == 64) {
        if (codeRate == CodeRate::R2_3) mcs = 5;
        else if (codeRate == CodeRate::R3_4) mcs = 6;
    }
    return mcs;
}

std::optional<double> table_bcc_per(std::uint8_t mcs, double snr, std::uint64_t nbits, std::uint64_t m_threshold) {
    // :139-241 for a BCC-coded MCS, from the point the MCS is known.
    const auto size = std::max<std::uint64_t>(1, (nbits / 8));  // in bytes
    const auto roundedSnr = table_round_snr(10.0 * std::log10(snr), 2);  // RatioToDb
    if (mcs >= kErrorTableBccMaxNumMcs) return std::nullopt;
    const SnrPerTable* errorTable = (size < m_threshold ? kAwgnErrorTableBcc32 : kAwgnErrorTableBcc1458);
    const auto& itVector = errorTable[mcs];
    auto itTable = std::find_if(itVector.cbegin(), itVector.cend(),
                                [&roundedSnr](const auto& element) { return element.first == roundedSnr; });
    const auto minSnr = itVector.cbegin()->first;
    const auto maxSnr = (--itVector.cend())->first;
    double per;
    if (itTable == itVector.cend()) {
        if (roundedSnr < minSnr) {
            per = 1.0;
        } else if (roundedSnr > maxSnr) {
            per = 0.0;
        } else {
            double a = 0.0;
            double b = 0.0;
            double previousSnr = 0.0;
            double nextSnr = 0.0;
            for (auto i = itVector.cbegin(); i != itVector.cend(); ++i) {
                if (i->first < roundedSnr) {
                    previousSnr = i->first;
                    a = i->second;
                } else {
                    nextSnr = i->first;
                    b = i->second;
                    break;
                }
            }
            per = a + (roundedSnr - previousSnr) * (b - a) / (nextSnr - previousSnr);
        }
    } else {
        per = itTable->second;
    }
    std::uint16_t tableSize = (size < m_threshold ? kErrorTableBccSmallFrameSize : kErrorTableBccLargeFrameSize);
    if (size != tableSize) {
        // From IEEE document 11-14/0803r1 (Packet Length for Box 0 Calibration)
        per = (1.0 - std::pow((1 - per), (static_cast<double>(size) / tableSize)));
    }
    if (per < 1e-5) per = 0.0;  // TABLE_BASED_ERROR_MODEL_PRECISION
    return per;
}

double table_based_chunk_success_rate(const Mode& mode, double snr, std::uint64_t nbits, std::uint64_t threshold, double w,
                                      CckMethod cck) {
    // :139-241. A mode with no MCS (DSSS, or BPSK 3/4) goes to the fallback model, YANS, through
    // ErrorRateModel::GetChunkSuccessRate -- which sends DSSS to the DSSS functions.
    const auto mcs = table_mcs_for_mode(mode);
    if (!mcs) return is_dsss(mode) ? dsss_chunk_success_rate(mode, snr, nbits, cck) : yans_chunk_success_rate(mode, snr, nbits, w);
    const auto per = table_bcc_per(*mcs, snr, nbits, threshold);
    if (!per) return yans_chunk_success_rate(mode, snr, nbits, w);
    return 1.0 - *per;
}

}  // namespace netlab::wireless::ns3
