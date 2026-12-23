// CUBIC (and CUBIC with PRR) on the dumbbell against ns-3.46's TcpCubic on the same dumbbell,
// and the determinism of a CUBIC run across partitions and threads. Issue #294.
//
// The ns-3 numbers are sim/validation/reference/tcp-cubic-dumbbell/ns3.ref, produced by
// ~/netlab-oracles/ns3/tcp-cubic-dumbbell/cubic_dumbbell.cc (an oracle kept outside the
// repository; its header names the build). Every tolerance below is a measured difference
// with room, and every difference that is not "the same within it" is a named finding in
// sim/docs/tcp.md, "Oracle comparison" - not tuned away.
//
// These cases are hidden from the default run (`[.oracle]`) and have their own ctest entry,
// netlab_tcp_cc_oracle, because each runs a minute of 10 Mbit/s traffic.
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

#include "dumbbell.hpp"

using namespace netlab;
using namespace netlab::tcp;
using namespace netlab::tcp::testing;
using namespace netlab::process;
using Catch::Approx;

namespace {

// `value "<key>" <number>` lines of a reference file (the format of
// sim/modules/validate/include/netlab/validate/reference.hpp; `source ns3`).
std::map<std::string, double> load_ns3_ref() {
    const std::string path = std::string(NETLAB_TCP_REFERENCE_DIR) + "/tcp-cubic-dumbbell/ns3.ref";
    std::ifstream in(path);
    REQUIRE(in.good());
    std::map<std::string, double> out;
    std::string line;
    bool source_ns3 = false;
    while (std::getline(in, line)) {
        if (line == "source ns3") source_ns3 = true;
        if (line.rfind("value \"", 0) != 0) continue;
        const auto q = line.find('"', 7);
        out[line.substr(7, q - 7)] = std::stod(line.substr(q + 1));
    }
    CHECK(source_ns3);
    return out;
}

std::vector<std::pair<std::string, AttrValue>> sender(bool prr) {
    return {{"TCP Parameters.Congestion Control Algorithm", AttrValue{std::string("CUBIC")}},
            {"TCP Parameters.CUBIC.HyStart", AttrValue{std::string("Enabled")}},
            {"TCP Parameters.Recovery Algorithm", AttrValue{std::string(prr ? "PRR" : "Reference")}},
            {"TCP Parameters.Fast Retransmit", AttrValue{std::string("Enabled")}},
            {"TCP Parameters.Fast Recovery", AttrValue{std::string("New Reno")}},
            {"TCP Parameters.Selective ACK (SACK)", AttrValue{std::string("Enabled")}},
            {"TCP Parameters.Slow-Start Initial Count", AttrValue{std::int64_t{10}}}};
}

DumbbellOpts opts(int flows, double start2, bool prr) {
    DumbbellOpts o;
    o.flows = flows;
    o.starts = {sec(1), SimTime::from_seconds(start2)};
    o.sender_attrs = sender(prr);
    o.receiver_attrs = {{"TCP Parameters.Selective ACK (SACK)", AttrValue{std::string("Enabled")}}};
    return o;
}

void report(const char* what, const FlowSummary& f) {
    std::printf("%s goodput_bps %.0f mean_cwnd %.1f max_cwnd %.0f recoveries %d rtos %d retrans %d "
                "mean_loss_period %.6f mean_cwnd_at_loss %.1f first_recovery %.6f\n",
                what, f.goodput_bps, f.mean_cwnd, f.max_cwnd, f.recoveries, f.rtos, f.retrans, f.mean_loss_period,
                f.mean_cwnd_at_loss, f.first_recovery);
}

double rel(double ours, double theirs) { return std::abs(ours / theirs - 1); }

}  // namespace

TEST_CASE("CUBIC against ns-3.46 TcpCubic: one flow, SACK, classic recovery", "[.oracle]") {
    const auto ref = load_ns3_ref();
    const std::string k = "1flow-sack-classic|flow 0|";
    auto d = make_dumbbell(opts(1, 10, false));
    REQUIRE(d->b->run(sec(60)));
    CHECK(d->b->net().errors().empty());
    const FlowSummary f = summarise(*d, 0, 20, 60);
    report("ours 1flow-sack-classic", f);
    // The link is full in both: the same goodput (measured: to the byte).
    CHECK(rel(f.goodput_bps, ref.at(k + "goodput_bps")) < 0.001);
    // The sawtooth: measured -0.74 % (mean cwnd), 0 (max, W_max at loss), +0.68 % (period).
    CHECK(rel(f.mean_cwnd, ref.at(k + "mean_cwnd")) < 0.02);
    CHECK(f.max_cwnd == ref.at(k + "max_cwnd"));
    CHECK(f.mean_cwnd_at_loss == ref.at(k + "mean_cwnd_at_loss"));
    CHECK(rel(f.mean_loss_period, ref.at(k + "mean_loss_period")) < 0.02);
    // The end of slow start: the first loss is the same burst, 33 us apart.
    CHECK(std::abs(f.first_recovery - ref.at(k + "first_recovery")) < 0.001);
    // Finding C2 (sim/docs/tcp.md, "Oracle comparison"): ns-3 times out once, in the recovery from the
    // slow-start overshoot (2.437 s); we do not, and take one fast recovery more (22 against 21).
    CHECK(ref.at(k + "rtos") == 1);
    CHECK(f.rtos == 0);
    std::vector<double> rec;
    for (const Sample& s : d->b->stat(d->senders[0], "TCP Connection.Congestion Control State", 1))
        if (s.value == static_cast<double>(cc::CaState::recovery)) rec.push_back(s.time.seconds());
    REQUIRE(rec.size() >= 3);
    CHECK(std::abs(rec[1] - 1.609) < 0.001);
    CHECK(std::abs(rec[2] - 1.978) < 0.001);
    CHECK(std::abs(f.recoveries - ref.at(k + "recoveries")) <= 2);
    CHECK(rel(f.retrans, ref.at(k + "retrans")) < 0.05);
}

TEST_CASE("CUBIC against ns-3.46 TcpCubic: one flow without SACK", "[.oracle]") {
    // Finding C4: ns-3.46 collapses here (4.71 Mbit/s, 560 fast recoveries, 9 timeouts); ours
    // fills the link. Not compared, recorded.
    const auto ref = load_ns3_ref();
    const std::string k = "1flow-nosack-classic|flow 0|";
    CHECK(ref.at(k + "goodput_bps") < 5e6);
    CHECK(ref.at(k + "rtos") == 9);
    DumbbellOpts o = opts(1, 10, false);
    o.sender_attrs.push_back({"TCP Parameters.Selective ACK (SACK)", AttrValue{std::string("Disabled")}});
    o.receiver_attrs = {{"TCP Parameters.Selective ACK (SACK)", AttrValue{std::string("Disabled")}}};
    auto d = make_dumbbell(o);
    REQUIRE(d->b->run(sec(60)));
    CHECK(d->b->net().errors().empty());
    const FlowSummary f = summarise(*d, 0, 20, 60);
    report("ours 1flow-nosack-classic", f);
    CHECK(f.goodput_bps >= 0.999 * ref.at("1flow-sack-classic|flow 0|goodput_bps"));
    CHECK(f.rtos == 0);
    CHECK(f.recoveries < 30);
}

TEST_CASE("CUBIC against ns-3.46 TcpCubic: two flows, the second started at six instants", "[.oracle]") {
    // The share between two CUBIC flows through a drop-tail queue depends on the phase of
    // their sawtooths, in ns-3 as here: ns-3's own Jain index runs from 0.924 to 0.993 over a
    // second flow started at 9.90 ... 10.20 s. What is compared is therefore the six-run
    // picture, not one run.
    const auto ref = load_ns3_ref();
    double jain_ours = 0, jain_ns3 = 0, period_ours = 0, period_ns3 = 0, at_loss_ours = 0, at_loss_ns3 = 0;
    int n = 0;
    for (const char* s2 : {"9.90", "9.95", "10.00", "10.05", "10.10", "10.20"}) {
        auto d = make_dumbbell(opts(2, std::stod(s2), false));
        REQUIRE(d->b->run(sec(60)));
        CHECK(d->b->net().errors().empty());
        const std::string k = std::string("2flow-sack-classic-s") + s2 + "|";
        const FlowSummary a = summarise(*d, 0, 20, 60), b = summarise(*d, 1, 20, 60);
        report((std::string("ours 2flow s2=") + s2 + " f0").c_str(), a);
        report((std::string("ours 2flow s2=") + s2 + " f1").c_str(), b);
        // Together the two fill the link, in both (measured: equal, or one segment apart at the
        // window's edges).
        CHECK(rel(a.goodput_bps + b.goodput_bps, ref.at(k + "flow 0|goodput_bps") + ref.at(k + "flow 1|goodput_bps")) <
              0.002);
        const double sum = a.goodput_bps + b.goodput_bps;
        jain_ours += sum * sum / (2 * (a.goodput_bps * a.goodput_bps + b.goodput_bps * b.goodput_bps));
        jain_ns3 += ref.at(k + "jain");
        for (const FlowSummary* f : {&a, &b}) {
            period_ours += f->mean_loss_period;
            at_loss_ours += f->mean_cwnd_at_loss;
        }
        for (const char* fl : {"flow 0|", "flow 1|"}) {
            period_ns3 += ref.at(k + fl + "mean_loss_period");
            at_loss_ns3 += ref.at(k + fl + "mean_cwnd_at_loss");
        }
        CHECK(a.rtos + b.rtos == 0);
        ++n;
    }
    jain_ours /= n;
    jain_ns3 /= n;
    std::printf("jain mean ours %.4f ns3 %.4f; loss period ours %.4f ns3 %.4f; cwnd at loss ours %.1f ns3 %.1f\n",
                jain_ours, jain_ns3, period_ours / (2 * n), period_ns3 / (2 * n), at_loss_ours / (2 * n),
                at_loss_ns3 / (2 * n));
    CHECK(std::abs(jain_ours - jain_ns3) < 0.03);
    CHECK(rel(period_ours, period_ns3) < 0.10);
    CHECK(rel(at_loss_ours, at_loss_ns3) < 0.10);
}

TEST_CASE("CUBIC with PRR against ns-3.46 TcpCubic with TcpPrrRecovery: one flow, SACK", "[.oracle]") {
    const auto ref = load_ns3_ref();
    const std::string k = "1flow-sack-prr|flow 0|";
    auto d = make_dumbbell(opts(1, 10, true));
    REQUIRE(d->b->run(sec(60)));
    CHECK(d->b->net().errors().empty());
    const FlowSummary f = summarise(*d, 0, 20, 60);
    report("ours 1flow-sack-prr", f);
    CHECK(rel(f.goodput_bps, ref.at(k + "goodput_bps")) < 0.001);
    CHECK(std::abs(f.first_recovery - ref.at(k + "first_recovery")) < 0.001);
    CHECK(rel(f.mean_loss_period, ref.at(k + "mean_loss_period")) < 0.05);  // measured -2.9 %
    // Finding C3 (sim/docs/tcp.md, "Oracle comparison"): ns-3.46's PRR takes RecoverFS from the pipe and
    // adds a segment per duplicate ACK under SACK too - the two defects ns-3-dev 8e24dcab fixed,
    // whose fixed form is what was ported - so it overshoots ssthresh at the end of a recovery
    // and the next loss comes at a lower window. Measured: mean cwnd +14.0 %, cwnd at loss
    // +16.2 % here against ns-3.46, while ours with and without PRR agree within 1 %.
    CHECK(rel(f.mean_cwnd, ref.at(k + "mean_cwnd")) < 0.20);
    CHECK(rel(f.mean_cwnd_at_loss, ref.at(k + "mean_cwnd_at_loss")) < 0.20);
    CHECK(rel(f.mean_cwnd, ref.at("1flow-sack-classic|flow 0|mean_cwnd")) < 0.02);
    // PRR is what governed the recoveries: the window moves on the ACKs inside a recovery,
    // where the reference's SACK recovery holds it at ssthresh.
    const auto cwnd = d->b->stat(d->senders[0], "TCP Connection.Congestion Window Size (bytes)", 1);
    const auto state = d->b->stat(d->senders[0], "TCP Connection.Congestion Control State", 1);
    std::size_t moves = 0;
    for (std::size_t i = 0; i + 1 < state.size(); ++i) {
        if (state[i].value != static_cast<double>(cc::CaState::recovery)) continue;
        std::set<double> seen;
        for (const Sample& c : cwnd)
            if (c.time > state[i].time && c.time < state[i + 1].time) seen.insert(c.value);
        moves += seen.size();
    }
    CHECK(moves > 100);
}

namespace {

// Everything a run produced, as text: every flow's cwnd and state series and summary.
std::string fingerprint(std::uint32_t partitions, std::uint32_t threads) {
    DumbbellOpts o = opts(2, 10, false);
    o.stop = sec(30);
    o.config = NetworkConfig{.seed = 3, .partitions = partitions, .threads = threads, .end_lookahead = {}};
    o.partition = [partitions](int node) {
        return static_cast<kernel::PartitionId>(static_cast<std::uint32_t>(node) % partitions);
    };
    auto d = make_dumbbell(o);
    REQUIRE(d->b->run(o.stop));
    REQUIRE(d->b->net().errors().empty());
    std::ostringstream os;
    os.precision(17);
    for (int i = 0; i < 2; ++i) {
        for (const char* stat : {"TCP Connection.Congestion Window Size (bytes)", "TCP Connection.Congestion Control State",
                                 "TCP Connection.Slow Start Threshold (bytes)"})
            for (const Sample& s : d->b->stat(d->senders[static_cast<std::size_t>(i)], stat, 1))
                os << i << ' ' << stat << ' ' << s.time.ps() << ' ' << s.value << '\n';
        for (const Sample& s : d->b->stat(d->receivers[static_cast<std::size_t>(i)], "TCP.Traffic Received (bytes)"))
            os << i << " rx " << s.time.ps() << ' ' << s.value << '\n';
    }
    os << "drops " << d->counters->drops.load() << '\n';
    return os.str();
}

}  // namespace

TEST_CASE("CUBIC: bit-identical at 1, 2 and 4 partitions and 1, 2, 4 and 8 threads", "[.oracle]") {
    const std::string base = fingerprint(1, 1);
    REQUIRE(base.size() > 100000);
    for (std::uint32_t p : {1U, 2U, 4U})
        for (std::uint32_t t : {1U, 2U, 4U, 8U}) {
            if (p == 1 && t == 1) continue;
            INFO("partitions " << p << " threads " << t);
            CHECK(fingerprint(p, t) == base);
        }
}
