// Findings K121 and K2: what op_ici_attr_get answers for an attribute nothing set, a structure and
// an integer, each with an empty default in its format -- the probe the reference has not run yet.
//
// PROVENANCE: ours. sim/tools/opnet/probes/k121-ici-struct/ holds the probe (NLAKmk.em.c) and the
// driver that will run it in the VM; tests/k121_ici_probe.c is the same process code compiled
// against our kernel, the dry run rule 10 of the EMA method asks for before any process of ours
// goes to the VM. Until the reference's run.txt exists this test pins what OUR kernel prints, and
// says beside each line what the reference is expected to print and why. When run.txt lands, the
// expected lines become the reference's and this test compares with them, as K6's does.

#include <catch2/catch_test_macros.hpp>

#include <sstream>
#include <string>
#include <vector>

#include "k121_ici_probe.h"
#include "netlab/refport/ref_process.hpp"
#include "script_process.hpp"

namespace {

using netlab::refport::testing::run_script;
using netlab::refport::testing::Script;

std::vector<std::string> probe_lines(const std::string& text) {
    std::vector<std::string> out;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);)
        if (line.rfind("NLAK ", 0) == 0) out.push_back(line);
    return out;
}

std::vector<std::string> run_probe(char which, std::vector<std::string>& errors) {
    std::string buf(4096, '\0');
    Script script;
    std::string format_error;
    script.setup = [&format_error](netlab::process::Network& net, netlab::process::ObjId, netlab::process::ObjId) {
        if (auto st = netlab::refport::register_atm_formats(net.formats()); !st) format_error = st.error().message;
    };
    script.begin = [&buf, which] { k121_ici_probe(which, buf.data(), static_cast<int>(buf.size())); };
    const auto run = run_script(script);
    errors = run.errors;
    if (!format_error.empty()) errors.push_back("register_atm_formats: " + format_error);
    return probe_lines(buf.c_str());
}

}  // namespace

TEST_CASE("K121 an ICI's unset structure attribute reads as nil here; the probe asks the reference",
          "[refport][k121][ici]") {
    std::vector<std::string> errors;
    const auto ours = run_probe('s', errors);
    CHECK(errors.empty());
    // OPC_COMPCODE_SUCCESS is -1 and FAILURE 0, in the reference's kernel as in ours (the K6
    // probe's START line, k6-struct-fields/run.txt).
    CHECK(ours == std::vector<std::string>{
                      "NLAK START which=s success=-1 failure=0",
                      "NLAK S0: ici_create ams_aal_handle nil=0",
                      // K121: nil. What ams_aal_disp_v3.pr.c:919-924 (our copy) needs: the get
                      // must succeed on a data VC's never-written `sscop prohandle`.
                      "NLAK S1: unset structure, empty default: rc=-1 untouched=0 nil=1",
                      "NLAK S2: structure set then got: rc_set=-1 rc_get=-1 same=1",
                      "NLAK S3: unset integer, default 0: rc=-1 value=0",
                      "NLAK DONE",
                  });
}

TEST_CASE("K2 an ICI's unset integer attribute with an empty default fails here; the probe asks the reference",
          "[refport][k2][ici]") {
    std::vector<std::string> errors;
    const auto ours = run_probe('i', errors);
    CHECK(errors.empty());
    CHECK(ours == std::vector<std::string>{
                      "NLAK START which=i success=-1 failure=0",
                      "NLAK I0: ici_create atm_conn_ici nil=0",
                      "NLAK I1: unset integer, default -1: rc=-1 value=-1",
                      // K2: the get fails and leaves the caller's value alone. A reading of the
                      // .ic.m files and the call sites, never measured: I2 is the measurement.
                      "NLAK I2: unset integer, empty default: rc=0 untouched=1 value=-7",
                      "NLAK DONE",
                  });
}
