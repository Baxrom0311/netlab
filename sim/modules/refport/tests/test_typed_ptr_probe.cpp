// Typed pointers and typed procedures handed to the kernel's untyped parameters, written as the
// reference writes them -- gdc/gdc_server.pr.c:641, docsis/docsis_cm.pr.c:413-414,
// h323/h323_mgr.pr.c:1045 and their kind. GCC 14 and later refused every such call until opnet.h,
// prg_bin_hash.h and prg_string_hash_funcs.h covered the procedures in C (opnet.h, "Typed pointers
// handed to the kernel's untyped out-parameters"); tests/typed_ptr_probe.c compiling at all is the
// first half of this test. This half asserts that each covered call does what the untyped one does.
//
// PROVENANCE: ours.

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "netlab/refport/ref_process.hpp"
#include "netlab/udp/formats.hpp"
#include "script_process.hpp"
#include "typed_ptr_probe.h"

namespace {

using netlab::refport::testing::run_script;
using netlab::refport::testing::Script;

std::string joined(const std::vector<std::string>& v) {
    std::string s;
    for (const auto& x : v) s += "\n  " + x;
    return s;
}

}  // namespace

TEST_CASE("a typed pointer or a typed procedure handed to an untyped kernel parameter reaches the same procedure",
          "[refport][packet][ici][prg][typed_ptr]") {
    NltpT_Result res{};
    Script script;
    std::string format_error;
    script.setup = [&format_error](netlab::process::Network& net, netlab::process::ObjId, netlab::process::ObjId) {
        if (auto st = netlab::refport::register_wlan_formats(net.formats()); !st) format_error = st.error().message;
        if (auto st = net.formats().add(netlab::udp::formats::inet_encap_req()); !st) format_error += " inet_encap_req";
    };
    script.begin = [&res] { nltp_typed_ptr_probe(&res); };
    const auto run = run_script(script);
    INFO("formats: " << format_error);
    INFO("run errors:" << joined(run.errors));
    REQUIRE(format_error.empty());
    CHECK(run.errors.empty());

    CHECK(res.nfd_set_typed_procs == 1);
    CHECK(res.nfd_read_only_typed == 1);
    CHECK(res.nfd_get_typed == 1);
    CHECK(res.fd_set_typed_procs == 1);
    CHECK(res.fd_access_typed == 1);
    CHECK(res.fd_read_only_typed == 1);
    // The kernel calls the model's own copy and destroy procedures through its procedure types.
    CHECK(res.copy_called_typed == 1);
    CHECK(res.fd_get_typed == 1);
    CHECK(res.destroy_called_typed == 1);
    CHECK(res.ici_get_typed == 1);
    CHECK(res.bin_insert_typed_old == 1);
    CHECK(res.bin_insert_nil_old == 1);
    CHECK(res.str_insert_typed_old == 1);
}
