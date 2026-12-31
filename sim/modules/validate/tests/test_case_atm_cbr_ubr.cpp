// atm-cbr-ubr-priority: what this product's side of the case measures, and its determinism over
// threads.
//
// The case's two setup times and twelve delay figures have no closed form (src/case_atm_cbr_ubr.cpp);
// the reference simulator's capture of 2026-12-25 is their reference
// (sim/validation/cases/atm-cbr-ubr-priority.md, section 4). They were pinned here from our run
// before that capture, and are unchanged by it: a change to any of them is a change to what the
// capture is compared with, and has to be explained, not absorbed.
//
// This binary's LeakSanitizer suppressions for the ten ATM models are tests/test_case_atm_svc_call.cpp's.
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <unistd.h>

#include <filesystem>
#include <map>
#include <string>

#include "../src/case_atm_cbr_ubr.hpp"
#include "netlab/validate/runner.hpp"

using namespace netlab;
using namespace netlab::validate;
using Catch::Matchers::WithinRel;

namespace {

namespace fs = std::filesystem;

fs::path work_dir(const char* name) {
    const fs::path d = fs::temp_directory_path() / ("netlab-atm-cbr-tests-" + std::to_string(::getpid())) / name;
    std::error_code ec;
    fs::remove_all(d, ec);
    fs::create_directories(d, ec);
    return d;
}

}  // namespace

TEST_CASE("the ATM priority case measures the calls and the delays it did on 2026-12-25",
          "[validate][cases][atm]") {
    const ValidationCase c = atm_cbr_ubr_priority();
    const RunnerRegistry runners = builtin_runners();
    const CaseRunner* run = runners.find(c.model.builder);
    REQUIRE(run != nullptr);
    RunRequest rq;
    rq.kase = &c;
    rq.seed = c.seeds.front();
    rq.out_dir = work_dir("pin") / "seed";
    auto out = (*run)(rq);
    INFO((out.has_value() ? std::string() : out.error().message));
    REQUIRE(out.has_value());
    // 279 281 events in the 1.005 s run, every seed alike. 279 282 until finding K192 (2026-12-31):
    // under the node model's object order the switch's ATM_trans misses one invocation, because
    // atm4_crossconn_adv lists ATM_switch and ATM_trans first and the switch has set
    // `vp_state_configured` by the time the translator's neighbour notification would re-run it
    // (ams_atm_trans_v3.pr.c:1251-1259; test_atm_devices.cpp sees it at 40 ms, 3 invocations not 4).
    // MEASURED 2026-12-31, GCC 15.2 Debug, seed 1415, one build, the case's document in name order
    // and in object order: the switch's ATM_trans root is invoked 17 388 and 17 387 times, every
    // other module's as often in both, and every statistic run-stats prints is identical. Nothing in
    // the case draws a number that reaches a statistic: the move is the order's, not a stream's.
    CHECK(out->events == 279281u);
    auto m = measure_run(c, *out);
    REQUIRE(m.has_value());
    REQUIRE(m->size() == c.stats.size());
    const auto at = [&m](const char* key) {
        const auto it = m->find(key);
        REQUIRE(it != m->end());
        return it->second;
    };
    // MEASURED 2026-12-25, GCC 15.2.0 Debug ASan/UBSan, `netlab-validate run atm-cbr-ubr-priority
    // --json`, the switch with its four port rows (finding K125); all four seeds alike. Each is
    // within the case's 100 ps band of the capture (opnet.ref): the setup times within 0.45 ps,
    // the delays later by 9 to 21 ps, our picosecond grid's 0.103 ps on each 77.76 Mbit/s cell time
    // accumulating along the UBR train (the case document, section 4).
    // The calls: the UBR one takes atm-uni-svc-call's path through ports 0 and 1, 41.236337 us here
    // against 27.60465 us there, the trunk being 77.76 Mbit/s and not 155.52. The CBR call starts
    // 0.5 ms later through port 2.
    CHECK(at("ubr.ATM_call_control|ATM.Call Setup Time (sec)|mean") == 4.123633700001128e-05);
    CHECK(at("cbr.ATM_call_control|ATM.Call Setup Time (sec)|mean") == 3.7429753000001176e-05);
    // The packet delays. UBR: 192 cells, the last one behind the whole train at the trunk port.
    // CBR: one cell, half a millisecond into the train, and still 11.9 to 17.3 us -- it waits
    // for the cell in service and not for the UBR backlog. The UBR series is the CBR one plus
    // 1.046913591 ms, packet for packet.
    CHECK_THAT(at("ubr.traf_src|ATM.Delay (secs) -->|mean"), WithinRel(0.001061486174311111, 1e-13));
    CHECK(at("ubr.traf_src|ATM.Delay (secs) -->|min") == 0.0010588478570000004);
    CHECK(at("ubr.traf_src|ATM.Delay (secs) -->|max") == 0.001064197650999965);
    CHECK_THAT(at("cbr.traf_src|ATM.Delay (secs) -->|mean"), WithinRel(1.4572583311111954e-05, 1e-13));
    CHECK(at("cbr.traf_src|ATM.Delay (secs) -->|min") == 1.1934265999991034e-05);
    CHECK(at("cbr.traf_src|ATM.Delay (secs) -->|max") == 1.728406000001126e-05);
    // The cell delays at the destination's ATM layer.
    CHECK_THAT(at("dst.ATM_layer|ATM.CBR Cell Delay (sec)|mean"), WithinRel(1.4561583311108493e-05, 1e-13));
    CHECK(at("dst.ATM_layer|ATM.CBR Cell Delay (sec)|min") == 1.1923265999969068e-05);
    CHECK(at("dst.ATM_layer|ATM.CBR Cell Delay (sec)|max") == 1.7273059999989293e-05);
    CHECK_THAT(at("dst.ATM_layer|ATM.UBR Cell Delay (sec)|mean"), WithinRel(0.0005380648710558929, 1e-13));
    CHECK(at("dst.ATM_layer|ATM.UBR Cell Delay (sec)|min") == 1.192325700000163e-05);
    CHECK(at("dst.ATM_layer|ATM.UBR Cell Delay (sec)|max") == 0.001063995651000016);
    // And the eight the analytic file holds, as the run gives them.
    CHECK(at("ubr.ATM_call_control|ATM.Call Blocking Ratio (%)|mean") == 0.0);
    CHECK(at("cbr.ATM_call_control|ATM.Call Blocking Ratio (%)|mean") == 0.0);
    CHECK(at("ubr.traf_src|ATM.Load (bits)|sum-per-time") == 6609600.0);
    CHECK(at("cbr.traf_src|ATM.Load (bits)|sum-per-time") == 28800.0);
    CHECK(at("dst.traf_sink|ATM.Throughput (pkts)|count") == 180.0);
    CHECK(at("dst.traf_sink|ATM.Throughput (bits)|sum-per-time") == 6638400.0);
    CHECK(at("dst.ATM_layer|ATM.CBR Cell Delay (sec)|count") == 90.0);
    CHECK(at("dst.ATM_layer|ATM.UBR Cell Delay (sec)|count") == 17280.0);
}

TEST_CASE("the ATM priority case is the same at every thread count", "[validate][cases][atm][determinism]") {
    // A reduced variant, the first 0.3 s: both calls and 20 packets of each, the CBR ones inside
    // the UBR trains. The point is bit-identity. Every ATM model keeps network-wide state and runs
    // on one partition whatever is asked (finding K50), and the gate has to report that rather
    // than the partitions it was asked for.
    ValidationCase c = atm_cbr_ubr_priority();
    c.seeds = {1415, 9265, 3589};
    c.duration_s = 0.305;
    RunOptions opt;
    opt.work_dir = work_dir("det");
    const std::vector<DeterminismConfig> configs{{1, 1}, {1, 2}, {2, 4}, {4, 8}};
    auto r = check_determinism(c, builtin_runners(), opt, configs);
    INFO((r.has_value() ? r->summary() : r.error().message));
    REQUIRE(r.has_value());
    CHECK(r->max_partitions == 1);
    CHECK(r->max_threads == 8);
    CHECK(r->requested == configs.size());
}
