#pragma once
// A dumbbell for the congestion-control tests (issue #294), built to match
// ~/netlab-oracles/ns3/tcp-cubic-dumbbell/cubic_dumbbell.cc:
//
//   sender_i --(access_delay)-- router --(btl_rate, btl_delay, FIFO of btl_queue)-- receiver_i
//
// Every frame is the TCP segment plus 20 bytes of IP header and 2 of PPP, as in ns-3's
// point-to-point device. The router's port towards the receivers serialises at `btl_rate` and
// holds at most `btl_queue` frames waiting behind the one on the wire (ns-3's DropTailQueue on
// the device, no queue disc); every other hop has no serialisation, which the oracle matches by
// running those links at 10 Gbit/s. With `ecn_k > 0` an ECT frame that finds `ecn_k` or more
// frames waiting is marked CE instead of being judged by the limit alone (DCTCP's step marking).
// The test harness is the bottleneck here, not the `ip` module's queue.
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "netlab/testing/bottleneck_router.hpp"
#include "test_helpers.hpp"

namespace netlab::tcp::testing {

struct DumbbellOpts {
    int flows = 1;
    std::vector<SimTime> starts{SimTime::from_seconds(1.0)};
    SimTime stop = SimTime::from_seconds(60.0);
    std::int64_t btl_rate_bps = 10'000'000;
    SimTime btl_delay = SimTime::from_ms(20);
    SimTime access_delay = SimTime::from_ms(1);
    int btl_queue = 50;
    int ecn_k = 0;
    std::int64_t mss = 1460;
    std::vector<std::pair<std::string, process::AttrValue>> sender_attrs;    // added to the common set
    std::vector<std::pair<std::string, process::AttrValue>> receiver_attrs;  // added to the common set
    process::NetworkConfig config{.seed = 1};
    // Partition of sender i, receiver i and the router (for the determinism test).
    std::function<kernel::PartitionId(int node)> partition;
};

using RouterCounters = netlab::testing::bottleneck::RouterCounters;

struct Dumbbell {
    std::unique_ptr<NetBuilder> b;
    std::vector<int> senders, receivers;
    std::vector<AppEvent> log;
    std::shared_ptr<RouterCounters> counters = std::make_shared<RouterCounters>();
};

std::unique_ptr<Dumbbell> make_dumbbell(const DumbbellOpts& o);

// Whole segments of the sender's congestion window, as a step function of time.
struct CwndPoint {
    double t = 0;
    double segs = 0;
};
std::vector<CwndPoint> cwnd_series(const Dumbbell& d, int flow, std::int64_t mss);

// The quantities ~/netlab-oracles/ns3/tcp-cubic-dumbbell/cubic_dumbbell.cc prints, measured
// the same way over [t0, t1).
struct FlowSummary {
    double goodput_bps = 0;
    double mean_cwnd = 0;  // time-weighted, bytes
    double max_cwnd = 0;   // bytes
    int recoveries = 0;    // fast retransmits
    int rtos = 0;
    int retrans = 0;
    double mean_loss_period = 0;
    double mean_cwnd_at_loss = 0;
    double first_recovery = -1;
};
FlowSummary summarise(const Dumbbell& d, int flow, double t0, double t1);

// The BBR quantities ~/netlab-oracles/ns3/tcp-bbr-dumbbell/bbr_dumbbell.cc prints (issue #298):
// mode transition times and counts over the whole run, the rest over [t0, t1).
struct BbrSummary {
    double t_drain = -1, t_probe_bw = -1;
    int probe_rtts = 0;
    double cycle_mean = 0;  // between successive starts of the 1.25 phase
    int cycles = 0;         // 1.25 phase starts
    double mean_rtt = 0, min_rtt = 0, max_rtt = 0;
    int rtt_samples = 0;
    double mean_pacing = 0;          // bit/s, time-weighted
    double cruise_pacing = 0;        // bit/s, time-weighted while PROBE_BW is at gain 1
    double mean_pacing_startup = 0;  // over [start, start + 1)
    double mean_pacing_2_5 = 0;      // over [start + 1, start + 4)
};
BbrSummary bbr_summarise(const Dumbbell& d, int flow, double start, double t0, double t1);
// Time-weighted mean of a step series over [t0, t1).
double step_mean(const std::vector<std::pair<double, double>>& v, double t0, double t1);
std::vector<std::pair<double, double>> sender_series(const Dumbbell& d, int flow, const std::string& name);

}  // namespace netlab::tcp::testing
