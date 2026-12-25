// atm-uni-svc-call: what this product's side of the case measures, pinned while the reference's side
// does not exist yet, and its determinism over threads.
//
// The case's eight times and delays and its one size have no closed form (src/case_atm_svc_call.cpp) and are
// reported without a reference until the reference simulator's capture
// (sim/validation/cases/atm-uni-svc-call.md, section 4). Until then nothing would notice if one of
// them moved, so the values one seed gives are pinned here: a change to any of them is a change to
// what the capture will be compared with, and has to be explained, not absorbed.
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <unistd.h>

#include <filesystem>
#include <map>
#include <string>

#include "../src/case_atm_svc_call.hpp"
#include "netlab/validate/runner.hpp"

using namespace netlab;
using namespace netlab::validate;
using Catch::Matchers::WithinRel;

namespace {

namespace fs = std::filesystem;

fs::path work_dir(const char* name) {
    const fs::path d = fs::temp_directory_path() / ("netlab-atm-call-tests-" + std::to_string(::getpid())) / name;
    std::error_code ec;
    fs::remove_all(d, ec);
    fs::create_directories(d, ec);
    return d;
}

}  // namespace

// The only definition in this test binary. What the ten ATM models keep for the run and never free:
// the same ten names as src/main.cpp and model/tests/test_device_coverage.cpp, which say where each
// is allocated and why it is the reference's and not ours. Measured 2026-12-24 in this binary by
// the two cases below with these lines off: the run ends in LeakSanitizer's report, every stack
// under one of the ten.
extern "C" const char* __lsan_default_suppressions();
extern "C" const char* __lsan_default_suppressions() {
    return "leak:ams_atm_layer_v3\n"
           "leak:ams_atm_sw_v3\n"
           "leak:ams_atm_trans_v3\n"
           "leak:ams_aal_disp_v3\n"
           "leak:ams_atm_call_control\n"
           "leak:ams_atm_signaling\n"
           "leak:ams_atm_rte\n"
           "leak:ams_atm_dr_v3\n"
           "leak:ams_traf_gen_v3\n"
           "leak:ams_traf_sink_v3\n";
}

TEST_CASE("the ATM call case measures the call, the first packet and the delays it did on 2026-12-24",
          "[validate][cases][atm]") {
    const ValidationCase c = atm_uni_svc_call();
    const RunnerRegistry runners = builtin_runners();
    const CaseRunner* run = runners.find(c.model.builder);
    REQUIRE(run != nullptr);
    RunRequest rq;
    rq.kase = &c;
    rq.seed = c.seeds.front();
    rq.out_dir = work_dir("pin") / "seed";
    auto out = (*run)(rq);
    REQUIRE(out.has_value());
    auto m = measure_run(c, *out);
    REQUIRE(m.has_value());
    REQUIRE(m->size() == c.stats.size());
    const auto at = [&m](const char* key) {
        const auto it = m->find(key);
        REQUIRE(it != m->end());
        return it->second;
    };
    // MEASURED 2026-12-25, GCC 15.2.0 Debug ASan/UBSan, `netlab-validate run atm-uni-svc-call --json`,
    // after finding K124 made a cell 424 bits. Each equals the reference's capture within the
    // case's 100 ps band (opnet.ref; every sample of every series within 0.95 ps). Until K124 each
    // was later, by whole 424-bit slots C = 2.7263 us and e = 40 bits: setup 6C - e (SETUP's 2
    // cells and CONNECT's 1 over two hops each), the packet train the same, the cells (2 + k)C.
    // The call starts at 0.1 s and completes at 0.10002760465 s; the setup time is the
    // reference's own double subtraction of the two (ref/src/ams_atm_call_control.pr.c:2419).
    CHECK(at("src.ATM_call_control|ATM.Call Setup Time (sec)|mean") == 2.7604650000012665e-05);
    // The first packet leaves one interarrival after the completion, at 0.11002760465 s, and the
    // sink takes it 16.553886 us later: three cells and two crossings, and the AAL's 10 ns.
    CHECK(at("dst.traf_sink|ATM.Throughput (pkts)|first-time") == 0.11004416853599999);
    // The delays: a sawtooth, 0.206 us up a packet and a cell time down every 13 to 14 packets.
    CHECK_THAT(at("dst.AAL|ATM.AAL5 Delay (sec)|mean"), WithinRel(1.5988094049494412e-05, 1e-13));
    CHECK(at("dst.AAL|ATM.AAL5 Delay (sec)|min") == 1.4650592999210232e-05);
    CHECK(at("dst.AAL|ATM.AAL5 Delay (sec)|max") == 1.732549100097458e-05);
    CHECK_THAT(at("dst.ATM_layer|ATM.UBR Cell Delay (sec)|mean"), WithinRel(1.3259756603028714e-05, 1e-13));
    CHECK(at("dst.ATM_layer|ATM.UBR Cell Delay (sec)|min") == 9.196917998721688e-06);
    CHECK(at("dst.ATM_layer|ATM.UBR Cell Delay (sec)|max") == 1.732249100072636e-05);
    // And the eight the analytic file holds, as the run gives them.
    CHECK(at("dst.traf_sink|ATM.Throughput (pkts)|count") == 990.0);
    CHECK(at("dst.ATM_layer|ATM.UBR Cell Delay (sec)|count") == 2970.0);
    CHECK(at("src.traf_src|ATM.Load (bits)|sum-per-time") == 99000.0);
    CHECK(at("dst.traf_sink|ATM.Throughput (bits)|sum-per-time") == 99000.0);
    CHECK(at("src.ATM_call_control|ATM.Call Blocking Ratio (%)|mean") == 0.0);
    CHECK(at("src.ATM_layer|ATM VC.Load (cells) [0]|sum-per-time") == 297.0);
    CHECK(at("dst.ATM_layer|ATM VC.Throughput (cells) [0]|sum-per-time") == 297.0);
    // 424 bits a cell, 2970 cells over the 10 s window: 297 x 424 (finding K124; 808 before it).
    CHECK(at("dst.ATM_layer|ATM VC.Throughput (bits) [0]|sum-per-time") == 125928.0);
}

TEST_CASE("the ATM call case is the same at every thread count", "[validate][cases][atm][determinism]") {
    // A reduced variant, the first second of the call: the point is bit-identity. Every ATM model
    // keeps network-wide state and runs on one partition whatever is asked (finding K50), and the
    // gate has to report that rather than the partitions it was asked for.
    ValidationCase c = atm_uni_svc_call();
    c.seeds = {1415, 9265, 3589};
    c.duration_s = 1.005;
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
