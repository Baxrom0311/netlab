#pragma once
// 802.11 frame error models in the `ber` stage: the seam. Our own code; the model arithmetic is
// ns-3's (ns3_error_rate.hpp, with its provenance). sim/docs/wireless.md section 13.
//
// THE SEAM. The reference computes a bit error ratio per segment in `ber` (`wlan_ber.ps.c`: a
// modulation curve at the SNR plus a processing gain), `error` draws a binomial number of bit
// errors over the segment, and `ecc` accepts the frame when errors / size is within the
// receiver's threshold -- 0 for every WLAN station built here. ns-3's error rate models answer a
// different question: the probability S that a chunk of nbits at a given SINR decodes, and the
// frame is received with probability the product of its chunks' S. Choosing a model here
// replaces `ber` only: it writes the per-bit ratio whose all-correct probability over the
// segment is exactly S,
//     ber = 1 - S^(1/n) = -expm1(log(S) / n),   n = the segment's bits,
// so that `error` draws zero errors with probability (1 - ber)^n = S and, at an ecc threshold of
// 0, the frame is accepted with probability prod S -- ns-3's. `error` and `ecc` are untouched.
// With a threshold above 0 a frame survives some errors and acceptance exceeds ns-3's; that is
// the threshold's own meaning and is left to it.
//
// The mode is the TRANSMITTER channel's data rate, as `wlan_ber.ps.c:56` takes it (the
// reference's OPC_TDA_RA_TX_DRATE): 1, 2, 5.5 and 11 Mbit/s are 802.11b DSSS/HR-DSSS, 6 to 54
// Mbit/s are 802.11a/g OFDM at a 20 MHz channel width. A segment at any other rate is given the
// reference's ber instead.
//
// THE DEFAULT is Model::Reference, and the standard pipeline then installs netmodel's
// radio_ber() itself: a pipeline that sets nothing is the one it always was.
#include <cstdint>
#include <expected>
#include <optional>
#include <string>

#include "netlab/netmodel/pipeline.hpp"
#include "netlab/wireless/ns3_error_rate.hpp"

namespace netlab::wireless::error_rate {

enum class Model : std::uint8_t {
    Reference,   // the reference's ber stage: the default
    Yans,        // ns3::YansErrorRateModel
    Nist,        // ns3::NistErrorRateModel
    TableBased,  // ns3::TableBasedErrorRateModel, with its default YANS fallback
};

struct Config {
    Model model = Model::Reference;
    // DSSS 5.5 and 11 Mbit/s: ns-3 with GSL (the integral; ns-3.46 as packaged here) or without
    // (the Matlab fit).
    ns3::CckMethod cck = ns3::CckMethod::Integral;
    double ofdm_channel_width_mhz = 20.0;           // YANS's signal spread for OFDM
    std::uint64_t table_size_threshold_bytes = 400;  // TableBased "SizeThreshold"
};

std::expected<void, std::string> validate(const Config& c);

// ns-3's chunk success rate for `nbits` at linear SINR `sinr` sent at `data_rate_bps`; nullopt for
// Model::Reference and for a rate with no ns-3 mode. Always in [0, 1].
std::optional<double> chunk_success_rate(const Config& c, double data_rate_bps, double sinr, std::uint64_t nbits);

// The per-bit ratio whose all-correct probability over `nbits` is `success` (0 bits: 0).
double equivalent_ber(double success, std::uint64_t nbits);

// The `ber` stage for `c`: netmodel::stages::radio_ber() itself for Model::Reference.
netmodel::Stage ber_stage(const Config& c);

}  // namespace netlab::wireless::error_rate
