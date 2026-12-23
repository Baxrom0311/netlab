// Finding K6: structure fields, and the model mutex (finding K110's neighbour, the same probe).
//
// PROVENANCE: ours. The oracle is the reference itself: sim/tools/opnet/probes/k6-struct-fields/
// holds the probe (NLSXmk.em.c), the driver that ran it in the VM on 2026-12-23, and what the
// reference printed (run.txt). tests/k6_struct_probe.c is the same process code compiled against
// our kernel; this case runs it and compares every `NLSX ` line with the reference's.

#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "k6_struct_probe.h"
#include "netlab/refport/ref_process.hpp"
#include "script_process.hpp"

namespace {

using netlab::refport::testing::run_script;
using netlab::refport::testing::Script;

std::vector<std::string> probe_lines(const std::string& text) {
    std::vector<std::string> out;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.rfind("NLSX ", 0) == 0) out.push_back(line);
    }
    return out;
}

std::string joined(const std::vector<std::string>& v) {
    std::string s;
    for (const auto& x : v) s += "\n  " + x;
    return s;
}

}  // namespace

TEST_CASE("K6 a structure field is copied, accessed, got and freed as the reference's kernel does",
          "[refport][k6][packet]") {
    std::ifstream f(NETLAB_K6_CAPTURE);
    REQUIRE(f.good());
    std::stringstream ss;
    ss << f.rdbuf();
    const std::vector<std::string> reference = probe_lines(ss.str());
    REQUIRE(reference.size() == 19);  // START, M x2, F, S1, A1, C1-C3, R1, G1, D1, N1, N2, P1, P2, O1, X1, DONE

    std::string buf(8192, '\0');
    Script script;
    std::string format_error;
    script.setup = [&format_error](netlab::process::Network& net, netlab::process::ObjId, netlab::process::ObjId) {
        if (auto st = netlab::refport::register_wlan_formats(net.formats()); !st) format_error = st.error().message;
    };
    script.begin = [&buf] { k6_struct_probe(buf.data(), static_cast<int>(buf.size())); };
    const auto run = run_script(script);
    INFO("register_wlan_formats: " << format_error);
    CHECK(format_error.empty());
    const std::vector<std::string> ours = probe_lines(buf.c_str());

    INFO("ours:" << joined(ours));
    INFO("run errors:" << joined(run.errors));
    REQUIRE(ours.size() == reference.size());
    for (std::size_t i = 0; i < ours.size(); ++i) {
        INFO("line " << i);
        CHECK(ours[i] == reference[i]);
    }
    CHECK(run.errors.empty());
}
