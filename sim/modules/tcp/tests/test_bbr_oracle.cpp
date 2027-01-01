// BBRv1 on the dumbbell against ns-3.46's TcpBbr on the same dumbbell, and the determinism of a
// paced BBR run across partitions and threads. Issue #298.
//
// The ns-3 numbers are sim/validation/reference/tcp-bbr-dumbbell/ns3.ref, produced by
// ~/netlab-oracles/ns3/tcp-bbr-dumbbell/bbr_dumbbell.cc (an oracle kept outside the repository;
// its header names the build). Every tolerance below is a measured difference with room, and
// every difference that is not "the same within it" is a named finding in sim/docs/tcp.md,
// "BBR: oracle comparison" - not tuned away. Hidden from the default run (`[.oracle]`); the
// ctest entry netlab_tcp_cc_oracle runs them.
#include <catch2/catch_test_macros.hpp>
#include <algorithm>

#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>

#include "dumbbell.hpp"

using namespace netlab;
using namespace netlab::tcp;
using namespace netlab::tcp::testing;
using namespace netlab::process;

namespace {

std::map<std::string, double> load_bbr_ref() {
    const std::string path = std::string(NETLAB_TCP_REFERENCE_DIR) + "/tcp-bbr-dumbbell/ns3.ref";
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

DumbbellOpts bbr(int flows, bool sack) {
    DumbbellOpts o;
    o.flows = flows;
    o.starts = {sec(1), sec(10)};
    const std::string sk = sack ? "Enabled" : "Disabled";
    o.sender_attrs = {{"TCP Parameters.Congestion Control Algorithm", AttrValue{std::string("BBR")}},
                      {"TCP Parameters.Fast Retransmit", AttrValue{std::string("Enabled")}},
                      {"TCP Parameters.Fast Recovery", AttrValue{std::string("New Reno")}},
                      {"TCP Parameters.Selective ACK (SACK)", AttrValue{sk}},
                      {"TCP Parameters.Slow-Start Initial Count", AttrValue{std::int64_t{10}}}};
    o.receiver_attrs = {{"TCP Parameters.Selective ACK (SACK)", AttrValue{sk}}};
    return o;
}

double rel(double ours, double theirs) { return std::abs(ours / theirs - 1); }

struct Both {
    FlowSummary f;
    BbrSummary b;
};

Both report(const Dumbbell& d, const std::map<std::string, double>& ref, const std::string& label, int flow,
            double start) {
    Both r{summarise(d, flow, 20, 60), bbr_summarise(d, flow, start, 20, 60)};
    const auto k = [&](const char* q) {
        const auto it = ref.find(label + "|flow " + std::to_string(flow) + "|" + q);
        REQUIRE(it != ref.end());
        return it->second;
    };
    std::printf("%s flow %d goodput %.0f/%.0f mean_cwnd %.1f/%.1f max_cwnd %.0f/%.0f recoveries %d/%.0f rtos %d/%.0f "
                "retrans %d/%.0f\n",
                label.c_str(), flow, r.f.goodput_bps, k("goodput_bps"), r.f.mean_cwnd, k("mean_cwnd"), r.f.max_cwnd,
                k("max_cwnd"), r.f.recoveries, k("recoveries"), r.f.rtos, k("rtos"), r.f.retrans, k("retrans"));
    std::printf("%s flow %d t_drain %.6f/%.6f t_probe_bw %.6f/%.6f probe_rtts %d/%.0f cycle %.6f/%.6f cycles %d/%.0f "
                "mean_rtt %.6f/%.6f min_rtt %.6f/%.6f max_rtt %.6f/%.6f mean_pacing %.0f/%.0f cruise %.0f/%.0f "
                "pacing_startup %.0f/%.0f pacing_2_5 %.0f/%.0f\n",
                label.c_str(), flow, r.b.t_drain, k("t_drain"), r.b.t_probe_bw, k("t_probe_bw"), r.b.probe_rtts,
                k("probe_rtts"), r.b.cycle_mean, k("cycle_mean"), r.b.cycles, k("cycles"), r.b.mean_rtt, k("mean_rtt"),
                r.b.min_rtt, k("min_rtt"), r.b.max_rtt, k("max_rtt"), r.b.mean_pacing, k("mean_pacing"),
                r.b.cruise_pacing, k("cruise_pacing"), r.b.mean_pacing_startup, k("mean_pacing_startup"),
                r.b.mean_pacing_2_5, k("mean_pacing_2_5"));
    return r;
}

constexpr double kPayloadRate = 10e6 * 1460.0 / 1502.0;

}  // namespace

TEST_CASE("BBR against ns-3.46 TcpBbr: one flow, SACK", "[.oracle]") {
    const auto ref = load_bbr_ref();
    DumbbellOpts o = bbr(1, true);
    auto d = make_dumbbell(o);
    REQUIRE(d->b->run(o.stop));
    REQUIRE(d->b->net().errors().empty());
    const Both r = report(*d, ref, "1flow-sack", 0, 1);
    const auto k = [&](const char* q) { return ref.at(std::string("1flow-sack|flow 0|") + q); };
    // Goodput: the same within 0.1 %.
    CHECK(rel(r.f.goodput_bps, k("goodput_bps")) < 0.001);
    // STARTUP ends on the same round, DRAIN lasts as long.
    // Finding BBR-1: STARTUP ends in the same round trip, DRAIN lasts as long, the same
    // recoveries, no timeout in either, a PROBE_RTT every 10 s in both, the same gain cycle
    // within 5 %.
    CHECK(std::abs(r.b.t_drain - k("t_drain")) < 0.05);
    CHECK(std::abs(r.b.t_probe_bw - k("t_probe_bw")) < 0.05);
    CHECK(r.f.recoveries == static_cast<int>(k("recoveries")));
    CHECK(r.f.rtos == static_cast<int>(k("rtos")));
    CHECK(r.b.probe_rtts == static_cast<int>(k("probe_rtts")));
    CHECK(rel(r.b.cycle_mean, k("cycle_mean")) < 0.05);
    CHECK(rel(r.b.mean_pacing_startup, k("mean_pacing_startup")) < 0.1);
    CHECK(std::abs(r.b.min_rtt - k("min_rtt")) < 0.003);
    // Finding BBR-2: cruising, ours paces below the link's payload rate (99 % of its estimate)
    // and ns-3 above it, so ns-3 keeps a standing queue up to its 2 x BDP window and ours drains.
    CHECK(r.b.cruise_pacing < kPayloadRate);
    CHECK(r.b.cruise_pacing > 0.985 * kPayloadRate);
    CHECK(k("cruise_pacing") > kPayloadRate);
    CHECK(r.b.mean_rtt < k("mean_rtt"));
    CHECK(r.b.mean_rtt - r.b.min_rtt < 0.5 * (k("mean_rtt") - k("min_rtt")));
}

TEST_CASE("BBR against ns-3.46 TcpBbr: one flow without SACK", "[.oracle]") {
    const auto ref = load_bbr_ref();
    DumbbellOpts o = bbr(1, false);
    auto d = make_dumbbell(o);
    REQUIRE(d->b->run(o.stop));
    REQUIRE(d->b->net().errors().empty());
    const Both r = report(*d, ref, "1flow-nosack", 0, 1);
    const auto k = [&](const char* q) { return ref.at(std::string("1flow-nosack|flow 0|") + q); };
    CHECK(rel(r.f.goodput_bps, k("goodput_bps")) < 0.001);
    CHECK(std::abs(r.b.t_drain - k("t_drain")) < 0.05);
    CHECK(std::abs(r.b.t_probe_bw - k("t_probe_bw")) < 0.05);
    CHECK(r.b.probe_rtts == static_cast<int>(k("probe_rtts")));
    CHECK(r.b.cruise_pacing < kPayloadRate);
    // Finding BBR-3: ns-3 times out twice and retransmits 1786 segments; ours does not time
    // out. Ours is gated by Linux's in-flight count without SACK (tcp.md, "Pacing and the send
    // path").
    CHECK(r.f.rtos == 0);
    CHECK(k("rtos") >= 1);
}

TEST_CASE("BBR against ns-3.46 TcpBbr: two flows, the second from 10 s", "[.oracle]") {
    const auto ref = load_bbr_ref();
    DumbbellOpts o = bbr(2, true);
    auto d = make_dumbbell(o);
    REQUIRE(d->b->run(o.stop));
    REQUIRE(d->b->net().errors().empty());
    const Both a = report(*d, ref, "2flow-sack", 0, 1);
    const Both b = report(*d, ref, "2flow-sack", 1, 10);
    const double sum = a.f.goodput_bps + b.f.goodput_bps;
    const double jain = sum * sum / (2 * (a.f.goodput_bps * a.f.goodput_bps + b.f.goodput_bps * b.f.goodput_bps));
    std::printf("2flow-sack jain %.6f/%.6f sum %.0f/%.0f\n", jain, ref.at("2flow-sack|jain"), sum,
                ref.at("2flow-sack|flow 0|goodput_bps") + ref.at("2flow-sack|flow 1|goodput_bps"));
    // Finding BBR-4: two BBR flows over a 50-packet buffer lose far more here, time out two to
    // three times as often and fill 7 % less of the link than in ns-3. Pinned as measured, not
    // as agreement.
    const double ns3_sum = ref.at("2flow-sack|flow 0|goodput_bps") + ref.at("2flow-sack|flow 1|goodput_bps");
    // No bound on the fairness index of this ONE run: it is not a stable quantity (0.943 until
    // 2026-12-23, 0.798 since the kernel's order of one instant became the reference's, finding
    // K72, with TCP unchanged; ns-3: 0.998). It is bounded over six starts by the case at the end
    // of this file, and the disagreement with ns-3 is finding BBR-4, larger now than it was.
    CHECK(sum > 0.88 * ns3_sum);
    CHECK(sum < ns3_sum);
    CHECK(a.f.rtos + b.f.rtos > ref.at("2flow-sack|flow 0|rtos") + ref.at("2flow-sack|flow 1|rtos"));
}

namespace {

// Everything a paced run produced, as text.
std::string fingerprint(std::uint32_t partitions, std::uint32_t threads) {
    DumbbellOpts o = bbr(2, true);
    o.starts = {sec(1), sec(3)};
    o.stop = sec(15);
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
        for (const char* stat :
             {"TCP Connection.Congestion Window Size (bytes)", "TCP Connection.Congestion Control State",
              "TCP Connection.Pacing Rate (bits/sec)", "TCP Connection.BBR Mode", "TCP Connection.BBR Pacing Gain",
              "TCP Connection.RTT Sample (sec)", "TCP Connection.Sent Segment Sequence Number"})
            for (const Sample& s : d->b->stat(d->senders[static_cast<std::size_t>(i)], stat, 1))
                os << i << ' ' << stat << ' ' << s.time.ps() << ' ' << s.value << '\n';
        for (const Sample& s : d->b->stat(d->receivers[static_cast<std::size_t>(i)], "TCP.Traffic Received (bytes)"))
            os << i << " rx " << s.time.ps() << ' ' << s.value << '\n';
    }
    os << "drops " << d->counters->drops.load() << '\n';
    return os.str();
}

}  // namespace

TEST_CASE("BBR with pacing: bit-identical at 1, 2 and 4 partitions and 1, 2, 4 and 8 threads", "[.oracle]") {
    // The pacing release timer is a self-interrupt like the retransmission timer; it fires at
    // the same simulated picosecond as ACK arrivals, so this is the case that would show an
    // event order that depends on the partitioning.
    const std::string base = fingerprint(1, 1);
    REQUIRE(base.size() > 100000);
    for (std::uint32_t p : {1U, 2U, 4U})
        for (std::uint32_t t : {1U, 2U, 4U, 8U}) {
            if (p == 1 && t == 1) continue;
            INFO("partitions " << p << " threads " << t);
            CHECK(fingerprint(p, t) == base);
        }
}


// The fairness of two BBR flows, bounded over six starts of the second flow and eight seeds, 48
// runs, instead of at one. A single start was never the right test: the index is 0.92, 0.94,
// 0.80, 0.93, 0.99 and 0.86 at these six under one draw, and the old single bound of 0.9 at
// 10.00 s held only while that start gave 0.943, which it did under the kernel's old order of one
// instant and no longer does (finding K72; the other five starts give the same goodputs under both
// orders, measured with a switch that is not committed, and 10.20 s was under 0.9 under both).
//
// Nor was a single seed. The index is a random variable of the run beyond the start: BBR draws
// its PROBE_BW cycle phase (bbr_cycle_rand, as Linux does), from the connection's stream. MEASURED
// 2026-12-31, GCC 15.2 Release at 962e0e2b, the six starts under 20 re-draws of the random streams
// (sim/docs/rng.md): 120 indices, mean 0.938, sd 0.068, minimum 0.709; 4 of the 120 under 0.75,
// about 3.3 % of starts; the mean of six under 0.90 in 1 of the 20 (0.892). So "no start is under
// 0.75", which this case asserted of its one seed, was a statement about a tail and false about
// 3 % of the time per start: it held under main's draw and failed under the next (0.7468).
//
// The two thresholds are what they were, 0.90 and 0.75, and are not to be tuned; what changed is
// the quantifier. Over the 48 runs the MEAN is at least 0.90 (ns-3 at its one start, 10.00 s:
// 0.998), and FEWER THAN 10 % of the starts are under 0.75. Neither is agreement with ns-3 --
// that disagreement is finding BBR-4. If the mean falls under 0.90 the bound is not to be tuned:
// it is a finding.
//
// The 48 runs are one test of their own, `netlab_tcp_bbr_fairness_sweep`, labelled `long`, and not
// part of `netlab_tcp_cc_oracle`: they take 57 s optimised (measured 2026-12-31, GCC 15.2 Release)
// and would add most of half an hour to the oracle test under ASan. The long gates run from a
// Release tree (build the target `netlab-gates`, then `ctest -L "long|agreement"`). So that ASan
// and UBSan still see this path, the oracle test keeps ONE seed of it, six runs, and asserts of
// them only what one draw can carry: that both flows deliver.
namespace {
struct Sweep {
    double mean = 0;
    int runs = 0, under = 0;
    double least_goodput = 1e300;
};
Sweep fairness_sweep(std::uint64_t first_seed, std::uint64_t last_seed) {
    Sweep out;
    for (std::uint64_t seed = first_seed; seed <= last_seed; ++seed) {
        for (double s2 : {9.90, 9.95, 10.00, 10.05, 10.10, 10.20}) {
            DumbbellOpts o = bbr(2, true);
            o.config.seed = seed;
            o.starts = {sec(1), SimTime::from_seconds(s2)};
            auto d = make_dumbbell(o);
            REQUIRE(d->b->run(o.stop));
            REQUIRE(d->b->net().errors().empty());
            const auto a = summarise(*d, 0, 20, 60);
            const auto b = summarise(*d, 1, 20, 60);
            const double sum = a.goodput_bps + b.goodput_bps;
            const double jain = sum * sum / (2 * (a.goodput_bps * a.goodput_bps + b.goodput_bps * b.goodput_bps));
            std::printf("seed %llu, second flow from %.2f s: goodput %.0f and %.0f, jain %.4f, sum %.0f, rtos %d\n",
                        static_cast<unsigned long long>(seed), s2, a.goodput_bps, b.goodput_bps, jain, sum,
                        a.rtos + b.rtos);
            if (jain < 0.75) ++out.under;
            out.mean += jain;
            ++out.runs;
            out.least_goodput = std::min({out.least_goodput, a.goodput_bps, b.goodput_bps});
        }
    }
    out.mean /= out.runs;
    std::printf("two BBR flows, %d runs: mean jain %.4f, %d under 0.75\n", out.runs, out.mean, out.under);
    return out;
}
}  // namespace

TEST_CASE("two BBR flows: the fairness index over six starts of the second flow and eight seeds",
          "[.bbr-fairness-sweep]") {
    const Sweep s = fairness_sweep(1, 8);
    CHECK(s.runs == 48);
    CHECK(s.mean >= 0.90);
    CHECK(s.under * 10 < s.runs);  // fewer than 10 % of the starts
}

TEST_CASE("two BBR flows: six starts of the second flow at one seed, both flows deliver", "[.oracle][bbr-sweep]") {
    const Sweep s = fairness_sweep(1, 1);
    CHECK(s.runs == 6);
    CHECK(s.least_goodput > 0);
}
