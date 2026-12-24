// The ATM family's second tier: the five files atm_closure.py lands together and
// ams_atm_address_support, each driven through its own interface from a process.
//
//   atm/ams_atm_global_support.ex.c  [atmglobal]   atm/ams_atm_api.ex.c          [atmapi]
//   atm/ams_atm_address_support.ex.c [atmaddr]     atm/ams_atm_support_v3.ex.c   [atmsup] [atmgcra]
//   atm/ams_tm_support.ex.c          [atmtm]       atm/ams_atm_notif_log_support_v2.ex.c [atmtm]
//
// PROVENANCE: ours. The calls and the lines they cite are in tests/atm_tier2_c_probe.c; each
// expected value is what the cited lines say, worked out by hand.

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <string>
#include <vector>

#include "netlab/atm/gcra.hpp"
#include "netlab/core/time.hpp"
#include "script_process.hpp"

extern "C" {
#include "atm_tier2_c_probe.h"
}

using netlab::refport::testing::run_script;
using netlab::refport::testing::Script;
using netlab::refport::testing::ScriptRun;
namespace process = netlab::process;

namespace {

std::string joined(const std::vector<std::string>& lines) {
    std::string out;
    for (const std::string& l : lines) out += "[" + l + "] ";
    return out;
}
std::size_t count_containing(const std::vector<std::string>& lines, const std::string& what) {
    std::size_t n = 0;
    for (const std::string& l : lines) n += l.find(what) != std::string::npos ? 1U : 0U;
    return n;
}

}  // namespace

TEST_CASE("ams_atm_global_support: the network's call counters and flags, put back for the next network",
          "[refport][ex][atm][atmglobal][k50]") {
    for (int network = 0; network < 2; ++network) {
        INFO("network " << network);
        A2GlobalSeen s{};
        Script script;
        script.begin = [&s] { a2_global_probe(&s); };
        const ScriptRun run = run_script(script);
        INFO("run errors: " << joined(run.errors));
        CHECK(run.errors.empty());
        // The second network starts from the initialisers too (the reset of finding K50).
        CHECK(s.attempted_before == 0);
        CHECK(s.attempted_after == 2);
        CHECK(s.rejected_after == 1);
        CHECK(s.vc_export_before == 0);
        CHECK(s.vc_export_after == 1);
        CHECK(s.record_routes_before == 1);  // :45, initialised OPC_TRUE
        CHECK(s.record_routes_after == 0);
        CHECK(s.setup_mode_after == 3);
        CHECK(s.demands_before == 0);
        CHECK(s.demands_after == 1);
    }
}

TEST_CASE("ams_atm_address_support: a node id as text, and when two are equal",
          "[refport][ex][atm][atmaddr]") {
    A2AddrSeen s{};
    Script script;
    script.begin = [&s] { a2_addr_probe(&s); };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    CHECK(std::string(s.text) == "72.96.3.4.17");
    CHECK(std::string(s.nil_text) == "Unknown");
    CHECK(s.equal_self == 1);
    CHECK(s.equal_copy == 1);
    CHECK(s.differ_group == 0);
    CHECK(s.differ_address == 0);
    CHECK(s.nil_nil == 1);
    CHECK(s.nil_one == 0);
}

TEST_CASE("ams_tm_support: a traffic contract from the port's parameters, and admission against them",
          "[refport][ex][atm][atmtm]") {
    A2TmSeen s{};
    Script script;
    script.begin = [&s] { a2_tm_probe(&s); };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    INFO("log: " << joined(run.logs));
    CHECK(run.errors.empty());
    CHECK(s.calling_pcr == 10000.0);
    CHECK(s.called_pcr == 2000.0);
    CHECK(s.calling_scr == 300.0);
    CHECK(s.called_mbs == 32.0);
    CHECK(s.calling_cdvt == 0.25);
    CHECK(s.called_cdvt == 0.25);
    CHECK(s.pvc_not_set == 1);
    CHECK(s.names_nil == 1);
    CHECK(s.copy_distinct == 1);
    CHECK(s.copy_equal == 1);
    CHECK(s.fits_forward == 1);
    CHECK(s.fits_reverse == 1);
    CHECK(s.exceeds_forward == 0);
    // Only the failure is logged, once; the rates are cells per second times 424 bits.
    CHECK(count_containing(run.logs, "A traffic parameter comparison has failed") == 1);
    CHECK(count_containing(run.logs, " Requested pcr (Mbps): 4.240000\n") == 1);
    CHECK(count_containing(run.logs, " Supported pcr (Mbps): 2.120000\n") == 1);
    CHECK(count_containing(run.logs, "for connection (Unspecified).") == 1);
}

TEST_CASE("ams_atm_api: a connection handle made outside call control, and destroyed",
          "[refport][ex][atm][atmapi]") {
    A2ApiSeen s{};
    Script script;
    script.begin = [&s] { a2_api_probe(&s); };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    CHECK(s.apl_invalid == 1);
    CHECK(s.cc_invalid == 1);
    CHECK(s.vci_unset == 1);
    CHECK(s.vpi == 0);
    CHECK(s.in_strm_unset == 1);
    CHECK(s.out_strm_unset == 1);
    CHECK(s.reg_status == 0);
    CHECK(s.ingress_vpi == -1);
    CHECK(s.egress_vci == -1);
    CHECK(std::string(s.ingress) == "Unassigned");
    CHECK(std::string(s.egress) == "Unassigned");
}

TEST_CASE("ams_atm_state_info_get finds the ATM layer of the asking module's node through the registry",
          "[refport][ex][atm][atmsup][k49]") {
    A2StateSeen s{};
    process::ObjId lone = process::kInvalidObjId;
    Script script;
    script.setup = [&lone](process::Network& net, process::ObjId node, process::ObjId) {
        process::ModuleAttrs attrs;
        attrs.process_model = "sink";
        auto r = net.add_module(node, "lone", process::ModuleKind::Processor, attrs);
        lone = r ? *r : process::kInvalidObjId;
    };
    script.begin = [&s, &lone] { a2_state_probe(&s, static_cast<int>(lone)); };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    CHECK(s.invalid_nil == 1);
    CHECK(s.none_nil == 1);
    // Asked about another module of the node, it answers the pointer the script's record holds:
    // a pointer read across modules, in one partition (finding K49).
    CHECK(s.one_found == 1);
}

TEST_CASE("ams_atm_release_cause_to_string", "[refport][ex][atm][atmsup]") {
    A2CauseSeen s{};
    Script script;
    script.begin = [&s] { a2_cause_probe(&s); };
    const ScriptRun run = run_script(script);
    CHECK(run.errors.empty());
    CHECK(std::string(s.none) == "None");
    CHECK(std::string(s.no_route) == "No route to destination");
    CHECK(std::string(s.unknown) == "Unknown value (-5)");
}

// The one comparison of this tier with sim/modules/atm on the same input: a cell sequence through
// the reference's GCRA and through netlab::atm::LeakyBucket. I = 0.25 s, L = 0.125 s; every time is
// a multiple of 1/16 s, so every X_1 is exact and three of them land exactly on L.
TEST_CASE("the reference's GCRA and sim/modules/atm's agree cell for cell, the knife edge included",
          "[refport][ex][atm][atmgcra]") {
    static const double kTimes[] = {0.0, 0.125, 0.25, 0.375, 1.0, 1.0625, 1.125, 1.25, 1.5};
    constexpr int kCells = static_cast<int>(sizeof kTimes / sizeof kTimes[0]);
    std::vector<double> at;
    std::vector<int> ref;
    Script script;
    script.seconds = 2.0;
    script.begin = [] {
        a2_gcra_reset(0.25, 0.125);
        a2_schedule(kTimes, kCells);
    };
    script.intrpt = [&at, &ref] {
        double t = 0;
        const int c = a2_gcra_on_intrpt(&t);
        if (c < 0) return;
        at.push_back(t);
        ref.push_back(c);
    };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    REQUIRE(ref.size() == static_cast<std::size_t>(kCells));

    // By hand from ams_atm_support_v3.ex.c:6416-6478: X_1 = 0, .125, 0, .125, -.5, .1875, .125, 0, 0.
    const std::vector<int> want{1, 0, 1, 0, 1, 0, 0, 1, 1};
    CHECK(ref == want);

    using netlab::SimTime;
    netlab::atm::LeakyBucket ours(0.25, 0.125, SimTime::from_seconds(0.0));
    netlab::atm::LeakyBucket standard(0.25, 0.125, SimTime::from_seconds(0.0), true);
    std::vector<int> mine, std_form;
    for (const double t : at) {
        mine.push_back(ours.conforming(SimTime::from_seconds(t)) ? 1 : 0);
        std_form.push_back(standard.conforming(SimTime::from_seconds(t)) ? 1 : 0);
    }
    CHECK(mine == ref);
    // The standard's `X_1 > L` form accepts the cells that land on the limit, and then
    // diverges: X_1 = 0, .125, .25, .125, -.125, .1875, .125, .25, 0.
    CHECK(std_form == std::vector<int>{1, 1, 0, 1, 1, 0, 1, 0, 1});
}
