// Finding K240: ip/ip_addr_v4.ex.c reports its fatal errors through op_sim_error only when OPD_DES
// is set, and OPD_DES was not set here until 2026-12-31, so an abort the reference raises was a
// message on stderr and a run that carried on.
//
// PROVENANCE: ours.

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "k240_ip_addr_abort_probe.h"
#include "script_process.hpp"

namespace {

using netlab::refport::testing::run_script;
using netlab::refport::testing::Script;

std::string joined(const std::vector<std::string>& v) {
    std::string s;
    for (const auto& x : v) s += "\n  " + x;
    return s;
}

}  // namespace

TEST_CASE("ip_addr_v4's abort path ends the simulation with the reference's message (finding K240)",
          "[refport][ip][k240]") {
    // ip/ip_addr_v4.ex.c:4777-4793: under OPD_DES ip_addr_error_abort is op_sim_error
    // (OPC_SIM_ERROR_ABORT, ...); without it the two lines go to stderr, prg_mem_alloc (0) is called
    // "to create a recoverable error", and the run carries on.
    Script script;
    script.begin = [] { nlk240_inet_address_create_bad_family(); };
    const auto run = run_script(script);
    INFO("run errors:" << joined(run.errors));
    REQUIRE(run.errors.size() == 1);
    CHECK(run.errors[0].find("Error in ip_addr_v4 (inet_address_create):") != std::string::npos);
    CHECK(run.errors[0].find("The value specified for addr_family is invalid.") != std::string::npos);
}
