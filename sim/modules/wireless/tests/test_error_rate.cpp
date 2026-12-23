// The ber stage's seam for ns-3's error rate models (error_rate.hpp, sim/docs/wireless.md section
// 13): agreement with ns-3.46 itself, the equivalent bit error ratio, the dispatch and its
// fallback, the default unchanged, one result the models move the way the physics says, and the
// default stage's port of the reference's wlan_ber.ps.c (finding W27, closed 2026-12-23).
#include <cmath>
#include <cstdint>
#include <fstream>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "netlab/rng/generator.hpp"
#include "netlab/wireless/frames.hpp"
#include "netlab/wireless/error_rate.hpp"
#include "propagation_scenarios.hpp"

using namespace netlab;
using namespace netlab::wireless;
using namespace netlab::wireless::test;
using namespace netlab::wireless::test::prop_scenarios;
namespace er = netlab::wireless::error_rate;

namespace {

std::map<std::string, double> read_oracle() {
    std::map<std::string, double> out;
    std::ifstream in(NETLAB_WIRELESS_NS3_ERROR_RATE_ORACLE);
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("value \"", 0) != 0) continue;
        const auto q = line.find('"', 7);
        out[line.substr(7, q - 7)] = std::stod(line.substr(q + 1));
    }
    return out;
}

double db_to_ratio(double db) { return std::pow(10.0, 0.1 * db); }

er::Config with(er::Model m) {
    er::Config c;
    c.model = m;
    return c;
}

}  // namespace

TEST_CASE("the error rate models agree with ns-3.46 over 12 rates, 33 SNRs and two frame sizes",
          "[wireless][error-rate][oracle]") {
    // sim/validation/reference/wireless-error-rate/ns3.ref, produced by
    // ~/netlab-oracles/ns3/error-rate/error_rate_probe.cc against the installed ns-3.46. Every
    // value goes through this seam's dispatch (error_rate::chunk_success_rate), as the stage
    // does. The closed forms -- DBPSK, DQPSK, every OFDM rate of YANS, NIST and the table-based
    // model -- are held to 1e-12 relative (they came out bit-identical on this machine, section
    // 13.5; the margin is for another libm). CCK 5.5 and 11, whose integral ns-3 takes from GSL
    // and this tree from its own quadrature, to 1e-8 relative.
    const auto ref = read_oracle();
    REQUIRE(ref.size() == 1848);
    std::size_t compared = 0, identical = 0;
    for (const auto& [key, expected] : ref) {
        std::stringstream ks(key);
        std::string model, rate, bits, snr;
        std::getline(ks, model, '|');
        std::getline(ks, rate, '|');
        std::getline(ks, bits, '|');
        std::getline(ks, snr, '|');
        const double r = std::stod(rate) * 1e6;
        const double sinr = db_to_ratio(std::stod(snr));
        const std::uint64_t n = std::stoull(bits);
        std::vector<er::Model> models;
        if (model == "dsss") models = {er::Model::Yans, er::Model::Nist, er::Model::TableBased};
        else if (model == "yans") models = {er::Model::Yans};
        else if (model == "nist") models = {er::Model::Nist};
        else models = {er::Model::TableBased};
        const bool cck = model == "dsss" && (r == 5.5e6 || r == 11e6);
        const double tol = (cck ? 1e-8 : 1e-12) * std::abs(expected);
        for (const auto m : models) {
            const auto s = er::chunk_success_rate(with(m), r, sinr, n);
            REQUIRE(s.has_value());
            INFO(key << ": netlab " << *s << ", ns-3.46 " << expected);
            CHECK(std::abs(*s - expected) <= tol);
            identical += *s == expected;
            ++compared;
        }
    }
    CHECK(compared == 264 * 3 + 1584);
    WARN("error rate oracle: " << identical << " of " << compared << " bit-identical to ns-3.46");  // section 13.5
}

TEST_CASE("the equivalent bit error ratio gives back the chunk success rate over the segment",
          "[wireless][error-rate]") {
    for (const std::uint64_t n : {1ULL, 8ULL, 256ULL, 8624ULL, 12000ULL, 1ULL << 20}) {
        for (const double s : {1e-300, 1e-12, 1e-6, 0.01, 0.3, 0.5, 0.9, 0.999999, 1.0 - 1e-12}) {
            const double ber = er::equivalent_ber(s, n);
            REQUIRE(ber >= 0.0);
            REQUIRE(ber <= 1.0);
            const double back = std::exp(static_cast<double>(n) * std::log1p(-ber));
            INFO("n " << n << ", S " << s << ", ber " << ber << ", back " << back);
            // 1e-15 absolute: what a double resolves of 1 - ber when ber is near 1, in this check's
            // own log1p as much as anywhere.
            CHECK(std::abs(back - s) <= 1e-12 * s + 1e-15);
        }
    }
    CHECK(er::equivalent_ber(1.0, 100) == 0.0);
    CHECK(er::equivalent_ber(0.0, 100) == 1.0);
    CHECK(er::equivalent_ber(0.5, 0) == 0.0);
}

TEST_CASE("the binomial error stage draws zero errors with probability S", "[wireless][error-rate]") {
    // What makes the seam exact: netmodel's sample_bit_errors at ber = 1 - S^(1/n) returns 0 with
    // probability S. 200 000 frames at each of three points of the CCK 11 waterfall (1078 bytes),
    // within 4 standard errors.
    const std::uint64_t n = 8624;
    rng::Rng r(2026, 13);
    for (const double snr_db : {6.0, 7.0, 8.0}) {
        const double s = *er::chunk_success_rate(with(er::Model::Yans), 11e6, db_to_ratio(snr_db), n);
        const double ber = er::equivalent_ber(s, n);
        const int trials = 200000;
        int clean = 0;
        for (int i = 0; i < trials; ++i) clean += netmodel::stages::sample_bit_errors(r, n, ber) == 0;
        const double p = static_cast<double>(clean) / trials;
        const double se = std::sqrt(s * (1 - s) / trials);
        INFO(snr_db << " dB: S " << s << ", measured " << p << ", se " << se);
        CHECK(std::abs(p - s) <= 4 * se);
    }
}

TEST_CASE("the ber stage: ns-3's rate from the transmitter channel, the reference's for a rate ns-3 has no mode for",
          "[wireless][error-rate]") {
    const ModulationTable mods = stages::standard_modulations();
    netmodel::TxChannelAttrs tx;
    netmodel::RxChannelAttrs rx;
    rx.modulation = "dpsk";
    rx.data_rate_bps = 1e6;  // the stage takes the TRANSMITTER's rate, as wlan_ber.ps.c:56 does
    netmodel::StageContext ctx;
    ctx.modulations = &mods;
    auto run = [&](const netmodel::Stage& st, double rate, double snr_db, std::uint64_t bits) {
        netmodel::TransmissionData td;
        tx.data_rate_bps = rate;
        td.tx_attrs = &tx;
        td.rx_attrs = &rx;
        td.snr_db = snr_db;
        td.segment_bits = bits;
        st(td, ctx);
        return td.ber;
    };
    const auto yans = er::ber_stage(with(er::Model::Yans));
    const auto reference = stages::wlan_ber();
    for (const double rate : {1e6, 2e6, 5.5e6, 11e6, 6e6, 24e6, 54e6}) {
        const double expect = er::equivalent_ber(*er::chunk_success_rate(with(er::Model::Yans), rate, db_to_ratio(7.0), 4000), 4000);
        CHECK(run(yans, rate, 7.0, 4000) == expect);
    }
    // 3 Mbit/s is no 802.11 rate ns-3 knows: the reference's stage answers.
    CHECK(run(yans, 3e6, 7.0, 4000) == run(reference, 3e6, 7.0, 4000));
    // The two infinities.
    CHECK(run(yans, 11e6, std::numeric_limits<double>::infinity(), 4000) == 0.0);
    CHECK(run(yans, 11e6, -std::numeric_limits<double>::infinity(), 4000) == 1.0);
    CHECK(run(yans, 2e6, -std::numeric_limits<double>::infinity(), 4000) == 1.0);  // the DQPSK guard
    // A NaN-free answer at every SNR from -40 to 40 dB for every rate and model.
    for (const auto m : {er::Model::Yans, er::Model::Nist, er::Model::TableBased})
        for (const double rate : {1e6, 2e6, 5.5e6, 11e6, 6e6, 9e6, 12e6, 18e6, 24e6, 36e6, 48e6, 54e6})
            for (int q = -160; q <= 160; ++q) {
                const double b = run(er::ber_stage(with(m)), rate, q / 4.0, 2000);
                REQUIRE(b >= 0.0);
                REQUIRE(b <= 1.0);
            }
    er::Config bad;
    bad.ofdm_channel_width_mhz = 0.0;
    CHECK_FALSE(er::validate(bad).has_value());
    CHECK(er::validate(er::Config{}).has_value());
}

TEST_CASE("W27: the default ber stage is wlan_ber.ps.c - the curve by the transmission's rate, plus "
          "10 log10(11e6 / rate) below 6 Mbit/s and at 11",
          "[wireless][error-rate][W27]") {
    // wlan_ber.ps.c:56-79 and :116-145. The receiver's modulation and processing gain are set to
    // values that would change the answer if they were read; the reference's stage reads neither.
    const ModulationTable mods = stages::standard_modulations();
    netmodel::TxChannelAttrs tx;
    netmodel::RxChannelAttrs rx;
    rx.modulation = "bpsk";
    rx.processing_gain_db = 30.0;
    netmodel::StageContext ctx;
    ctx.modulations = &mods;
    const auto stage = er::ber_stage(er::Config{});
    auto ber_at = [&](double rate, double snr_db) {
        netmodel::TransmissionData td;
        tx.data_rate_bps = rate;
        td.tx_attrs = &tx;
        td.rx_attrs = &rx;
        td.snr_db = snr_db;
        td.segment_bits = 8000;
        stage(td, ctx);
        return td.ber;
    };
    struct Row {
        double rate;
        const char* curve;
        double gain_db;
    };
    const Row rows[] = {
        {1e6, "dpsk", 10 * std::log10(11.0)},        {2e6, "dpsk", 10 * std::log10(5.5)},
        {5.5e6, "cck_55", 10 * std::log10(2.0)},     {11e6, "cck_11", 0.0},
        {6e6, "bpsk", 0.0},   {9e6, "bpsk", 0.0},    {12e6, "qpsk", 0.0},  {18e6, "qpsk", 0.0},
        {24e6, "qam16", 0.0}, {36e6, "qam16", 0.0},  {48e6, "qam64", 0.0}, {54e6, "qam64", 0.0},
        // Rates no 802.11 PHY has, read the way the reference's arithmetic reads them: the slot is
        // (int) (rate / 1e6) % 55 and the gain test is rate < 6e6 || rate == 11e6.
        {3e6, "dpsk", 10 * std::log10(11.0 / 3.0)},  {5e6, "cck_55", 10 * std::log10(2.2)},
        {7.5e6, "dpsk", 0.0}, {11.5e6, "cck_11", 0.0}, {65e6, "dpsk", 0.0}, {110e6, "dpsk", 0.0},
    };
    for (const Row& r : rows) {
        INFO(r.rate << " bit/s");
        CHECK(stages::wlan_modulation_name(r.rate) == r.curve);
        // Within 1e-12 dB: a folded constant against a run-time log10 can differ by an ulp.
        CHECK(std::abs(stages::wlan_processing_gain_db(r.rate) - r.gain_db) < 1e-12);
        const ModulationCurve* c = mods.find(r.curve);
        REQUIRE(c != nullptr);
        REQUIRE(c->is_sampled());  // the reference's own table, not a textbook curve
        const double gain = stages::wlan_processing_gain_db(r.rate);
        for (int q = -40; q <= 120; ++q) CHECK(ber_at(r.rate, q / 4.0) == c->ber(q / 4.0 + gain));
    }
    // The case this finding was filed on: 1 Mbit/s at 6.6 dB. Before the fix our stage read dpsk
    // at 6.6 dB, 5.2e-3 per bit; the reference reads its dpsk table at 17.0 dB, which is 0 from
    // 14.8 dB up (dpsk.md.m sample 87).
    CHECK(ber_at(1e6, 6.6) == 0.0);
    CHECK(mods.find("dpsk")->ber(6.6) > 1e-3);
    // The degenerate rates: 0 is slot 0 (dpsk) at an infinite gain; NaN and a negative rate, where
    // the reference's (int) cast is undefined, read slot 0 as well.
    CHECK(stages::wlan_modulation_name(0.0) == "dpsk");
    CHECK(stages::wlan_modulation_name(std::nan("")) == "dpsk");
    CHECK(stages::wlan_modulation_name(-1e6) == "dpsk");
    CHECK(ber_at(0.0, -40.0) == mods.find("dpsk")->ber(std::numeric_limits<double>::infinity()));
}

TEST_CASE("installing the default error rate config explicitly changes nothing", "[wireless][error-rate][defaults]") {
    auto run = [](bool explicit_default) {
        Scenario s(3, 1, 1);
        if (explicit_default) {
            PipelineDefaults d;
            d.error_rate = er::Config{};
            REQUIRE(s.s().install_standard_pipeline(d).has_value());
        }
        const std::vector<StationNode> nodes = build(s, false);
        REQUIRE(s.n().run_until(SimTime::from_seconds(0.6)).has_value());
        return fingerprint(s, nodes);
    };
    const std::string a = run(false);
    REQUIRE(a.size() > 10'000);
    CHECK(run(true) == a);
}

namespace {

struct LinkResult {
    std::uint64_t delivered = 0, retries = 0, rejected = 0;
};

// Station a sends 1000-byte MSDUs every 20 ms for 4 s to station b, `distance_m` away, at `rate`.
LinkResult run_link(er::Model model, double rate, double distance_m) {
    Scenario s(17, 1, 1);
    PipelineDefaults d;
    d.error_rate.model = model;
    REQUIRE(s.s().install_standard_pipeline(d).has_value());
    StationOptions a;
    a.address = 1;
    a.position = Position{0, 0, 0};
    a.data_rate_bps = rate;
    a.traffic_destination = 2;
    a.packet_size = "constant (8000)";
    a.interarrival = "constant (0.02)";
    a.start_time = 0.05;
    const StationNode sa = s.b().add_station("a", a);
    StationOptions b = a;
    b.address = 2;
    b.position = Position{distance_m, 0, 0};
    b.with_traffic_stack = false;
    const StationNode sb = s.b().add_station("b", b);
    REQUIRE(s.n().run_until(SimTime::from_seconds(4.0)).has_value());
    CHECK(s.n().errors().empty());
    return LinkResult{s.mac_of(sb)->msdus_delivered(), s.mac_of(sa)->retries(),
                      s.rx_of(sb)->rejected() + s.rx_of(sa)->rejected()};
}

}  // namespace

TEST_CASE("under ns-3's model a link near the reception threshold loses frames at 11 Mbit/s and none at 1",
          "[wireless][error-rate]") {
    // 5 mW at 1110 m through the reference's Friis at channel 1 arrives at about -94 dBm, about
    // 6.6 dB above the 22 MHz thermal noise and 1 dB above the -95 dBm reception threshold. There
    // ns-3's CCK 11 decodes a 1078-byte frame with probability about 0.7 (ns3.ref: 0.40 at 6 dB,
    // 0.90 at 7 dB), and DBPSK at 1 Mbit/s -- with its 13.4 dB of spreading -- always. So at 11
    // Mbit/s data frames are lost and retried, and at 1 Mbit/s nothing is. The default stage is
    // run beside them for section 13.6 and finding W27: since the fix it charges 1 Mbit/s the
    // reference's dpsk at 6.6 + 10.41 dB, which is 0, and 11 Mbit/s the reference's cck_11 at 6.6.
    const double d = 1110.0;
    const LinkResult y1 = run_link(er::Model::Yans, 1e6, d);
    const LinkResult y11 = run_link(er::Model::Yans, 11e6, d);
    const LinkResult r1 = run_link(er::Model::Reference, 1e6, d);
    const LinkResult r11 = run_link(er::Model::Reference, 11e6, d);
    WARN("1110 m, 4 s, 198 MSDUs offered: ns-3 YANS 1 Mbit/s " << y1.delivered << " delivered, " << y1.retries
                                                               << " retries; 11 Mbit/s " << y11.delivered << ", "
                                                               << y11.retries << "; default (wlan_ber) 1 Mbit/s "
                                                               << r1.delivered << ", " << r1.retries << "; 11 Mbit/s "
                                                               << r11.delivered << ", " << r11.retries);
    REQUIRE(y1.delivered > 150);
    CHECK(y1.retries == 0);
    CHECK(y11.retries > 20);
    CHECK(y11.delivered <= y1.delivered);
    // W27, PIN MOVED 2026-12-23 towards the reference. Before the fix the default stage read dpsk
    // at the bare 6.6 dB and delivered 0 of 198 with 300 retries; it is now the reference's own
    // stage, which reads dpsk at 17.0 dB, a ber of exactly 0, so every MSDU is delivered first
    // time - what ns-3's YANS model does too.
    CHECK(r1.retries == 0);
    CHECK(r1.delivered == y1.delivered);
    CHECK(r1.rejected == 0);
}

TEST_CASE("W47: a frame is judged by the rate it was sent at, which the frame carries; an ACK of an "
          "11 Mbit/s station is read off dpsk at 1 Mbit/s",
          "[wireless][error-rate][w47]") {
    // wlan_txdel.ps.c:50 and :66 copy the frame's `Tx Data Rate` field to OPC_TDA_RA_TX_DRATE, and
    // wlan_ber.ps.c:56-57 and :63 pick the curve and the gain by it. charge_air_time writes the
    // field; frame_rate_bps reads it, and falls back to the channel's rate for a packet without it.
    packet::FormatRegistry reg;
    register_formats(reg);
    packet::PacketIdGenerator ids;
    const PhyParams phy = phy_params(PhyType::DsssLong, 11e6);
    packet::Packet ack = packet::Packet::create(ids, SimTime{}, reg.find(fmt_name::kWlanControl));
    charge_air_time(ack, phy, kAckBits, 1e6, 11e6, true);
    packet::Packet data = packet::Packet::create(ids, SimTime{}, reg.find(fmt_name::kWlanMac));
    charge_air_time(data, phy, 1224, 11e6, 11e6, false);
    const ModulationTable mods = stages::standard_modulations();
    netmodel::TxChannelAttrs tx;
    tx.data_rate_bps = 11e6;  // the CHANNEL's rate, which judged both before the fix
    netmodel::RxChannelAttrs rx;
    auto ber = [&](const packet::Packet* pk, double snr_db, const netmodel::Stage& st) {
        netmodel::TransmissionData td;
        td.tx_attrs = &tx;
        td.rx_attrs = &rx;
        td.snr_db = snr_db;
        td.segment_bits = 304;
        netmodel::StageContext ctx;
        ctx.modulations = &mods;
        ctx.packet = pk;
        st(td, ctx);
        return std::pair{td.ber, stages::frame_rate_bps(td, ctx)};
    };
    for (const auto& st : {stages::wlan_ber(), er::ber_stage(er::Config{})}) {
        // At the case's 47.46 dB: dpsk at 1 Mbit/s + 10.41 dB of gain is exactly 0; cck_11 holds its
        // last sample, 5.6e-9, which is what judged every ACK before.
        const auto [ack_ber, ack_rate] = ber(&ack, 47.4565, st);
        CHECK(ack_rate == 1e6);
        CHECK(ack_ber == 0.0);
        CHECK(ack_ber == mods.find("dpsk")->ber(47.4565 + 10 * std::log10(11.0)));
        const auto [data_ber, data_rate] = ber(&data, 47.4565, st);
        CHECK(data_rate == 11e6);
        CHECK(data_ber == mods.find("cck_11")->ber(47.4565));
        CHECK(data_ber > 0.0);
        // No packet, or a packet without the field: the channel's rate, as before.
        const auto [none_ber, none_rate] = ber(nullptr, 47.4565, st);
        CHECK(none_rate == 11e6);
        CHECK(none_ber == data_ber);
    }
    // The Yans model picks its mode by the same rate: DSSS 1 Mbit/s at 47 dB cannot fail.
    const auto yans = er::ber_stage([] {
        er::Config c;
        c.model = er::Model::Yans;
        return c;
    }());
    CHECK(ber(&ack, 47.4565, yans).second == 1e6);
}
