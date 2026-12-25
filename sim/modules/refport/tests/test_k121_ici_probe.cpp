// Findings K121, K2 and K144: what op_ici_attr_get answers for an attribute nothing set, of each
// kind the reference's ICI files declare, compared line for line with what the reference printed.
//
// PROVENANCE: ours. sim/tools/opnet/probes/k121-ici-struct/ holds the probe (NLAKmk.em.c) the
// reference ran on 2026-12-24 (networks NLAK0-NLAK2; its output is quoted in finding K2 of
// sim/docs/reference-findings.md); tests/k121_ici_probe.c is the same process code compiled
// against our kernel. The expected lines below ARE the reference's: an attribute nobody set reads
// SUCCESS with 0 for an integer or a double and nil for a structure, whether its format declares
// a default or not. Until 2026-12-25 ours failed the get for an empty default (finding K2 as it
// then stood) and wrote one byte of a pointer for a nil declared as an empty string (K144).

#include <catch2/catch_test_macros.hpp>

#include <sstream>
#include <string>
#include <vector>

#include "k121_ici_probe.h"
#include "netlab/refport/ref_process.hpp"
#include "netlab/udp/formats.hpp"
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
        // The 'k' run's three: udp owns them in this product (sim/modules/udp/src/formats.cpp).
        for (auto def : {netlab::udp::formats::ip_encap_req_v4(), netlab::udp::formats::ip_encap_ind_v4(), netlab::udp::formats::udp_command_inet()})
            if (auto st = net.formats().add(std::move(def)); !st) format_error = st.error().message;
    };
    script.begin = [&buf, which] { k121_ici_probe(which, buf.data(), static_cast<int>(buf.size())); };
    const auto run = run_script(script);
    errors = run.errors;
    if (!format_error.empty()) errors.push_back("register_atm_formats: " + format_error);
    return probe_lines(buf.c_str());
}

}  // namespace

TEST_CASE("K121 an ICI's unset structure attribute reads as nil, as the reference's does",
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

TEST_CASE("K2 an ICI's unset integer attribute with an empty default reads 0, as the reference's does",
          "[refport][k2][ici]") {
    std::vector<std::string> errors;
    const auto ours = run_probe('i', errors);
    CHECK(errors.empty());
    CHECK(ours == std::vector<std::string>{
                      "NLAK START which=i success=-1 failure=0",
                      "NLAK I0: ici_create atm_conn_ici nil=0",
                      "NLAK I1: unset integer, default -1: rc=-1 value=-1",
                      // K2, measured: the get succeeds and WRITES the destination.
                      "NLAK I2: unset integer, empty default: rc=-1 untouched=0 value=0",
                      "NLAK DONE",
                  });
}

TEST_CASE("K2 the other kinds of an unset attribute with an empty default, as the reference answers them",
          "[refport][k2][k144][ici]") {
    std::vector<std::string> errors;
    const auto ours = run_probe('k', errors);
    CHECK(errors.empty());
    CHECK(ours == std::vector<std::string>{
                      "NLAK START which=k success=-1 failure=0",
                      "NLAK K0: ici_create ip_encap_req_v4 nil=0",
                      "NLAK K1: unset integer, empty default, ip_encap_req_v4 dest_addr: rc=-1 untouched=0 value=0",
                      "NLAK K2: unset integer, empty default, ip_encap_req_v4 multicast_major_port: rc=-1 untouched=0 value=0",
                      "NLAK K3: unset integer, default 32: rc=-1 value=32",
                      "NLAK K4: ici_create ip_encap_ind_v4 nil=0",
                      "NLAK K5: unset double, empty default, ip_encap_ind_v4 iface_load: rc=-1 untouched=0 value=0",
                      "NLAK K6: double set then got: rc_set=-1 rc_get=-1 value=1500000",
                      "NLAK K7: unset integer, default 0: rc=-1 value=0",
                      "NLAK K8: ici_create udp_command_inet nil=0",
                      // udp carries both of these addresses as text (sim/modules/udp/src/formats.cpp).
                      // What crosses to reference C is a whole pointer, nil for "" (finding K144):
                      // the sentinel's address never ends in 0x00 (k121_ici_probe.c), so a get that
                      // cleared only the pointer's low byte -- what ours did -- reads nil=0 here.
                      "NLAK K9: unset structure, empty default, udp_command_inet rem_addr: rc=-1 untouched=0 nil=1",
                      "NLAK K10: unset structure, default OPC_NIL: rc=-1 untouched=0 nil=1",
                      "NLAK DONE",
                  });
}

// Not an ICI question: the probe node the ATM capture's network carries (NLAKmk `d`), so that the
// capture itself says which routing protocol the ATM models ran. Here, as in our case's run, the
// simulation attribute does not exist and the ATM models' cache answers its compiled-in fallback,
// distance vector (ref/src/ams_atm_sim_attr_cache.ex.c:26).
TEST_CASE("the ATM capture's routing-protocol probe, as ours answers it", "[refport][k121][atm]") {
    std::vector<std::string> errors;
    const auto ours = run_probe('d', errors);
    CHECK(errors.empty());
    CHECK(ours == std::vector<std::string>{
                      "NLAK START which=d success=-1 failure=0",
                      "NLAK D1: simulation attribute ATM Dynamic Routing Protocol exists=0",
                      "NLAK D2: ams_atm_DRP_sim_attr_get=0 (0 distance vector, 1 explicit PNNI, 2 fast-mode PNNI)",
                      "NLAK DONE",
                  });
}
