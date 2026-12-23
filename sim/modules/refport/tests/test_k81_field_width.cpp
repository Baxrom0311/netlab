// Finding K81: what the kernel does with an integer wider than its field's declared size.
//
// PROVENANCE: ours. The oracle is the reference itself: sim/tools/opnet/probes/k81-field-width/
// holds the probe (NLFDmk.em.c), the driver that ran it once in the VM on 2026-12-23, and what the
// reference printed (run.txt). tests/k81_field_width_probe.c is the same process code compiled
// against our kernel; this case runs it and compares every `NLFD ` line with the reference's.
//
// What the reference answered: every set of a value wider than the field succeeds and the value
// reads back whole (fddi_mac_fr's 16-bit int64 src_addr, its 8-bit integer fc, numbered fields
// of an unformatted packet given an explicit size); the packet is charged the declared size; a
// 32-bit read of an int64 field is refused with a recoverable error and leaves its target alone
// (ours refuses it without the error: finding K82).

#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "k81_field_width_probe.h"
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
        if (line.rfind("NLFD ", 0) == 0) out.push_back(line);
    }
    return out;
}

std::string joined(const std::vector<std::string>& v) {
    std::string s;
    for (const auto& x : v) s += "\n  " + x;
    return s;
}

}  // namespace

TEST_CASE("K81 an integer wider than its field is stored whole, as the reference's kernel stores it",
          "[refport][k81][packet]") {
    std::ifstream f(NETLAB_K81_CAPTURE);
    REQUIRE(f.good());
    std::stringstream ss;
    ss << f.rdbuf();
    const std::vector<std::string> reference = probe_lines(ss.str());
    REQUIRE(reference.size() == 18);  // START, made, A, B1-B7, C1-C4, D1, D2, E, DONE

    std::string buf(8192, '\0');
    Script script;
    script.setup = [](netlab::process::Network& net, netlab::process::ObjId, netlab::process::ObjId) {
        (void)netlab::refport::register_fddi_formats(net.formats());
    };
    script.begin = [&buf] { k81_field_width_probe(buf.data(), static_cast<int>(buf.size())); };
    const auto run = run_script(script);
    const std::vector<std::string> ours = probe_lines(buf.c_str());

    INFO("ours:" << joined(ours));
    INFO("run errors:" << joined(run.errors));
    REQUIRE(ours.size() == reference.size());
    for (std::size_t i = 0; i < ours.size(); ++i) {
        INFO("line " << i);
        CHECK(ours[i] == reference[i]);
    }
    // The reference raised one recoverable error, at E: "Field (src_addr) of packet (0) is of type
    // (OPC_FIELD_TYPE_INT64); can't get its value as int." (run.txt). Ours refuses the same read
    // (the E line above agrees) and raises none, and refuses it for the value, not for the type:
    // finding K82, pinned here as known different.
    CHECK(run.errors.empty());
}
