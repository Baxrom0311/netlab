// DCTCP on the dumbbell against ns-3.46's TcpDctcp on the same dumbbell, with the same step
// marker, and the determinism of a DCTCP run across partitions and threads. Measured the way the
// CUBIC (test_cc_oracle.cpp) and BBR (test_bbr_oracle.cpp) comparisons are.
//
// PROVENANCE: ours. The ns-3 numbers are sim/validation/reference/tcp-dctcp-dumbbell/ns3.ref,
// produced by ~/netlab-oracles/ns3/tcp-dctcp-dumbbell/dctcp_dumbbell.cc (an oracle kept outside
// the repository; its header names the build). Every tolerance below is a measured difference
// with room, and every difference that is not "the same within it" is a named finding in
// sim/docs/tcp.md, "DCTCP: oracle comparison" - not tuned away.
//
// Hidden from the default run (`[.oracle]`): they run in the ctest entry netlab_tcp_cc_oracle.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "dumbbell.hpp"

using namespace netlab;
using namespace netlab::tcp;
using namespace netlab::tcp::testing;
using namespace netlab::process;

namespace {

std::map<std::string, double> load_ref() {
    const std::string path = std::string(NETLAB_TCP_REFERENCE_DIR) + "/tcp-dctcp-dumbbell/ns3.ref";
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

// ns-3's TcpDctcp with classic (RFC 6675) recovery and SACK, as the oracle runs it; ours with
// the reference's New Reno recovery under SACK, as the CUBIC comparison runs it.
DumbbellOpts opts(int flows, double start2, int k) {
    DumbbellOpts o;
    o.flows = flows;
    o.starts = {sec(1), SimTime::from_seconds(start2)};
    o.ecn_k = k;
    o.sender_attrs = {{"TCP Parameters.Congestion Control Algorithm", AttrValue{std::string("DCTCP")}},
                      {"TCP Parameters.Fast Retransmit", AttrValue{std::string("Enabled")}},
                      {"TCP Parameters.Fast Recovery", AttrValue{std::string("New Reno")}},
                      {"TCP Parameters.Selective ACK (SACK)", AttrValue{std::string("Enabled")}},
                      {"TCP Parameters.Slow-Start Initial Count", AttrValue{std::int64_t{10}}}};
    o.receiver_attrs = {{"TCP Parameters.Congestion Control Algorithm", AttrValue{std::string("DCTCP")}},
                        {"TCP Parameters.Selective ACK (SACK)", AttrValue{std::string("Enabled")}}};
    return o;
}

// The queue as the oracle measures it over [t0, t1): the frames that arrived and were accepted,
// how many of them were marked, and their mean wait from arrival to the start of transmission.
struct QueueSummary {
    double packets = 0, marks_window = 0, mean_wait = 0;
};
QueueSummary queue_summary(const Dumbbell& d, double t0, double t1) {
    QueueSummary q;
    double wait = 0;
    for (const auto& f : d.counters->frames) {
        const double a = f.arrival.seconds();
        if (a < t0 || a >= t1) continue;
        q.packets += 1;
        q.marks_window += f.marked ? 1 : 0;
        wait += (f.start - f.arrival).seconds();
    }
    q.mean_wait = q.packets > 0 ? wait / q.packets : 0;
    return q;
}

std::unique_ptr<Dumbbell> run(const DumbbellOpts& o) {
    auto d = make_dumbbell(o);
    d->counters->record_frames = true;
    REQUIRE(d->b->run(o.stop));
    CHECK(d->b->net().errors().empty());
    return d;
}

double rel(double ours, double ref) { return std::abs(ours - ref) / std::abs(ref); }

void report(const std::string& what, const FlowSummary& f) {
    std::printf("%s goodput_bps %.0f mean_cwnd %.1f max_cwnd %.0f recoveries %d rtos %d retrans %d\n", what.c_str(),
                f.goodput_bps, f.mean_cwnd, f.max_cwnd, f.recoveries, f.rtos, f.retrans);
}
void report_ref(const std::map<std::string, double>& ref, const std::string& k) {
    std::printf("ns3  %s goodput_bps %.0f mean_cwnd %.1f max_cwnd %.0f recoveries %.0f rtos %.0f retrans %.0f mean_alpha %.4f\n",
                k.c_str(), ref.at(k + "goodput_bps"), ref.at(k + "mean_cwnd"), ref.at(k + "max_cwnd"),
                ref.at(k + "recoveries"), ref.at(k + "rtos"), ref.at(k + "retrans"), ref.at(k + "mean_alpha"));
}
void report_queue(const std::string& what, const Dumbbell& d, const QueueSummary& q) {
    std::printf("%s queue marks %llu drops %llu packets %.0f marks_window %.0f mean_wait %.9f\n", what.c_str(),
                static_cast<unsigned long long>(d.counters->marks.load()),
                static_cast<unsigned long long>(d.counters->drops.load()), q.packets, q.marks_window, q.mean_wait);
}
void report_ref_queue(const std::map<std::string, double>& ref, const std::string& l) {
    std::printf("ns3  %s queue marks %.0f drops %.0f packets %.0f marks_window %.0f mean_wait %.9f\n", l.c_str(),
                ref.at(l + "|queue|marks"), ref.at(l + "|queue|drops"), ref.at(l + "|queue|packets"),
                ref.at(l + "|queue|marks_window"), ref.at(l + "|queue|mean_wait"));
}


}  // namespace

TEST_CASE("DCTCP against ns-3.46 TcpDctcp: one flow, K = 20 and K = 10", "[.oracle][dctcp-oracle]") {
    const auto ref = load_ref();
    for (const int k : {20, 10}) {
        const std::string l = "1flow-k" + std::to_string(k);
        INFO(l);
        auto d = run(opts(1, 10, k));
        const FlowSummary f = summarise(*d, 0, 20, 60);
        const QueueSummary q = queue_summary(*d, 20, 60);
        report("ours " + l, f);
        report_ref(ref, l + "|flow 0|");
        report_queue("ours " + l, *d, q);
        report_ref_queue(ref, l);
        const std::string fk = l + "|flow 0|", qk = l + "|queue|";
        // Measured 2027-01-02 (GCC 15.2 Release, sim/docs/tcp.md "DCTCP: oracle comparison", D1):
        // goodput equal; mean cwnd -0.90 % (K 20) and -0.70 % (K 10); max cwnd +0.02 % and +0.01 %.
        CHECK(rel(f.goodput_bps, ref.at(fk + "goodput_bps")) < 0.001);
        CHECK(rel(f.mean_cwnd, ref.at(fk + "mean_cwnd")) < 0.02);
        CHECK(rel(f.max_cwnd, ref.at(fk + "max_cwnd")) < 0.005);
        // Marks in the window -5.9 % (K 20) and -0.45 % (K 10); the wait +3.1 % and +9.1 %, about
        // 0.65 and 0.85 ms (D2).
        CHECK(rel(q.marks_window, ref.at(qk + "marks_window")) < (k == 20 ? 0.08 : 0.02));
        CHECK(rel(q.mean_wait, ref.at(qk + "mean_wait")) < (k == 20 ? 0.05 : 0.12));
        // Neither recovers nor times out. ns-3 loses 26 frames in slow start at K 20 and none at
        // K 10; ours loses none at either (D3: ns-3's receiver acknowledges the first data
        // segment at once, which leaves its slow start a segment a round behind ours).
        CHECK(f.recoveries == 0);
        CHECK(f.rtos == 0);
        CHECK(d->counters->drops.load() == 0);
        CHECK(ref.at(qk + "drops") == (k == 20 ? 26 : 0));
    }
}

TEST_CASE("DCTCP against ns-3.46 TcpDctcp: two flows, the second started at six instants", "[.oracle][dctcp-oracle]") {
    const auto ref = load_ref();
    double jain_ours = 0, jain_ns3 = 0, marks_ours = 0, marks_ns3 = 0, wait_ours = 0, wait_ns3 = 0;
    double cwnd_ours = 0, cwnd_ns3 = 0;
    const std::vector<const char*> starts{"9.90", "9.95", "10.00", "10.05", "10.10", "10.20"};
    for (const char* s2 : starts) {
        const std::string l = std::string("2flow-k20-s") + s2;
        INFO(l);
        auto d = run(opts(2, std::stod(s2), 20));
        const FlowSummary a = summarise(*d, 0, 20, 60), b = summarise(*d, 1, 20, 60);
        const QueueSummary q = queue_summary(*d, 20, 60);
        report("ours " + l + " f0", a);
        report("ours " + l + " f1", b);
        report_ref(ref, l + "|flow 0|");
        report_ref(ref, l + "|flow 1|");
        const double sum = a.goodput_bps + b.goodput_bps;
        const double jain = sum * sum / (2 * (a.goodput_bps * a.goodput_bps + b.goodput_bps * b.goodput_bps));
        std::printf("ours %s jain %.6f ns3 %.6f\n", l.c_str(), jain, ref.at(l + "|jain"));
        report_queue("ours " + l, *d, q);
        report_ref_queue(ref, l);
        // The link is full in both, with no loss and no recovery in ours.
        CHECK(rel(sum, ref.at(l + "|flow 0|goodput_bps") + ref.at(l + "|flow 1|goodput_bps")) < 0.001);
        CHECK(a.recoveries + b.recoveries + a.rtos + b.rtos == 0);
        CHECK(d->counters->drops.load() == 0);
        // One run's split is phase-sensitive in both (D4): ours 0.986 ... 1.000, ns-3 0.9987 ... 0.9999.
        CHECK(std::abs(jain - ref.at(l + "|jain")) < 0.03);
        jain_ours += jain;
        jain_ns3 += ref.at(l + "|jain");
        marks_ours += q.marks_window;
        marks_ns3 += ref.at(l + "|queue|marks_window");
        wait_ours += q.mean_wait;
        wait_ns3 += ref.at(l + "|queue|mean_wait");
        cwnd_ours += a.mean_cwnd + b.mean_cwnd;
        cwnd_ns3 += ref.at(l + "|flow 0|mean_cwnd") + ref.at(l + "|flow 1|mean_cwnd");
    }
    // Six-run means, measured 2027-01-02: Jain 0.9972 against 0.9994, marks in the window -8.1 %,
    // the wait +2.9 %, the two windows' sum -2.2 % (D2, D4).
    const double n = static_cast<double>(starts.size());
    std::printf("six-run means: jain ours %.6f ns3 %.6f, marks_window %.1f / %.1f, mean_wait %.9f / %.9f, cwnd sum %.1f / %.1f\n",
                jain_ours / n, jain_ns3 / n, marks_ours / n, marks_ns3 / n, wait_ours / n, wait_ns3 / n,
                cwnd_ours / n, cwnd_ns3 / n);
    CHECK(std::abs(jain_ours - jain_ns3) / n < 0.01);
    CHECK(rel(marks_ours, marks_ns3) < 0.12);
    CHECK(rel(wait_ours, wait_ns3) < 0.05);
    CHECK(rel(cwnd_ours, cwnd_ns3) < 0.06);
}

// One flow's slow start at K = 20, the run in which ns-3 loses 26 frames and ours none (D3). Ours
// is pinned here; ns-3's figures, from the oracle's `--trace` run of the same source
// (~/netlab-oracles/ns3/tcp-dctcp-dumbbell/, `--flows=1 --k=20 --stop=3 --trace=1`), are in the
// comments. Ours' first ACK acknowledges two segments; ns-3's acknowledges one, because its
// receiver answers the first data segment at once (ns-3.46 tcp-socket-base.cc, "Always respond to
// first data packet to speed up the connection", where the handshake completes), so each of its
// rounds acknowledges a segment fewer: its windows at the ends of the first three rounds are 10,
// 19 and 37 segments, ours 10, 20 and 40. The queue a slow-start round builds is about the round's
// increase, so ours first finds K = 20 waiting in the third round (1.1535 s) and ns-3 in the
// fourth (1.1943 s); a round later each reacts, ours at 79 segments, ns-3 at 111, past the 86 the
// path and the 50-frame queue hold.
TEST_CASE("DCTCP slow start at K = 20: the rounds, the first mark, no loss", "[.oracle][dctcp-oracle]") {
    DumbbellOpts o = opts(1, 10, 20);
    o.stop = sec(3);
    auto d = run(o);
    std::vector<CwndPoint> ss;
    for (const CwndPoint& p : cwnd_series(*d, 0, 1460))
        if (p.t >= 1.0 && p.t < 1.5) ss.push_back(p);
    REQUIRE(ss.size() > 3);
    // The window's first step: two segments acknowledged (ns-3: one, 14600 -> 16060 at 1.085275 s).
    CHECK(ss[0].segs == 10);
    CHECK(ss[1].segs == 12);
    // The window at the end of each round: the last step before a gap of more than 10 ms.
    std::vector<double> ends;
    for (std::size_t i = 1; i < ss.size(); ++i)
        if (ss[i].t - ss[i - 1].t > 0.010) ends.push_back(ss[i - 1].segs);
    REQUIRE(ends.size() >= 3);
    CHECK(ends[0] == 10);
    CHECK(ends[1] == 20);  // ns-3: 19
    CHECK(ends[2] == 40);  // ns-3: 37
    const auto& fr = d->counters->frames;
    double first_mark = -1;
    int most = 0;
    for (std::size_t i = 0; i < fr.size(); ++i) {
        if (first_mark < 0 && fr[i].marked) first_mark = fr[i].arrival.seconds();
        int waiting = 0;  // accepted frames before this one whose transmission had not started
        for (std::size_t j = i; j-- > 0 && fr[j].start > fr[i].arrival;) ++waiting;
        most = std::max(most, waiting);
    }
    std::printf("ours slow start: first_mark %.6f most_waiting %d drops %llu\n", first_mark, most,
                static_cast<unsigned long long>(d->counters->drops.load()));
    CHECK(first_mark > 1.15);  // measured 1.153478; ns-3 1.194314
    CHECK(first_mark < 1.16);
    CHECK(most < 50);          // measured 42: the queue never fills
    CHECK(d->counters->drops.load() == 0);  // ns-3: 26, from 1.230362 s to 1.259201 s
}

namespace {

// Everything a DCTCP run produced, as text: every flow's window, state and threshold series, what
// it received, and the router's marks, drops and frames.
std::string fingerprint(std::uint32_t partitions, std::uint32_t threads) {
    DumbbellOpts o = opts(2, 10, 20);
    o.stop = sec(20);
    o.config = NetworkConfig{.seed = 3, .partitions = partitions, .threads = threads, .end_lookahead = {}};
    o.partition = [partitions](int node) {
        return static_cast<kernel::PartitionId>(static_cast<std::uint32_t>(node) % partitions);
    };
    auto d = make_dumbbell(o);
    d->counters->record_frames = true;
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
    os << "drops " << d->counters->drops.load() << " marks " << d->counters->marks.load() << '\n';
    for (const auto& f : d->counters->frames) os << f.arrival.ps() << ' ' << f.start.ps() << ' ' << f.marked << '\n';
    return os.str();
}

}  // namespace

// The whole matrix, eleven runs against the one-partition one-thread run: ctest
// netlab_tcp_dctcp_determinism_extended, label `extended`, so it runs in the Release leg of the
// gates (sim/tools/dev/gates.sh), where it is cheap; under ASan it took 290 s of
// netlab_tcp_cc_oracle and the smoke case below, which keeps the partitioned path in that entry,
// takes 41 s (measured 2027-01-02, GCC 15.2 Debug; modules/tcp/CMakeLists.txt).
TEST_CASE("DCTCP: bit-identical at 1, 2 and 4 partitions and 1, 2, 4 and 8 threads", "[.dctcp-determinism-full]") {
    const std::string base = fingerprint(1, 1);
    REQUIRE(base.size() > 100000);
    for (std::uint32_t p : {1U, 2U, 4U})
        for (std::uint32_t t : {1U, 2U, 4U, 8U}) {
            if (p == 1 && t == 1) continue;
            INFO("partitions " << p << " threads " << t);
            CHECK(fingerprint(p, t) == base);
        }
}

// The smoke version of the matrix above, in netlab_tcp_cc_oracle, so the Debug ASan leg still runs
// a partitioned, multi-threaded DCTCP run: two partitions on four threads against one on one.
TEST_CASE("DCTCP: bit-identical at 2 partitions on 4 threads and 1 partition on 1 thread", "[.oracle][dctcp-oracle]") {
    const std::string base = fingerprint(1, 1);
    REQUIRE(base.size() > 100000);
    CHECK(fingerprint(2, 4) == base);
}
