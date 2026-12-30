// The unset-attribute probe (sim/tools/opnet/probes/unset-attrs/) run against OUR kernel and laid
// beside what the reference printed for the same text on 2026-12-28 (run.txt in that directory).
//
// PROVENANCE: ours. kOurs is what our kernel prints; the reference's lines are read from its
// run.txt. They agree on all 40 lines (37 until 2026-12-30, when findings K146 and K145 were
// closed). The test fails if a line comes to differ without being named in kDiffers below with
// the finding it belongs to.

#include <catch2/catch_test_macros.hpp>

#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "netlab/apps/common.hpp"
#include "netlab/ethernet/formats.hpp"
#include "netlab/tcp/formats.hpp"
#include "netlab/udp/formats.hpp"
#include "nlua_probe.h"
#include "script_process.hpp"

namespace {

using netlab::refport::testing::run_script;
using netlab::refport::testing::Script;

std::vector<std::string> run_probe(char which, std::vector<std::string>& errors) {
    std::string buf(4096, '\0');
    Script script;
    script.setup = [which](netlab::process::Network& net, netlab::process::ObjId, netlab::process::ObjId) {
        netlab::tcp::register_tcp_formats(net);
        netlab::ethernet::register_formats(net.formats());
        netlab::apps::register_formats(net.formats());
        // The second visit's formats. udp_dgram_v2 is udp's own declaration; h225_ras_pkt is declared
        // by no module of ours, so the one field the probe reads is declared here as the
        // reference's file has it (h323/h225_ras_pkt.pk.m: `Call Source', object id, 32 bits,
        // unset; sim/tools/opnet/pk_reference_fields.tsv).
        (void)netlab::udp::formats::register_all(net.formats());
        (void)net.formats().add(
            netlab::packet::FormatDef{"h225_ras_pkt", {netlab::packet::FieldDef::int_("Call Source", 32)}});
        // The 'b' run's command line: -NLUA_given 7.
        if (which == 'b') net.set_sim_attr("NLUA_given", netlab::process::AttrValue{std::int64_t{7}});
    };
    script.begin = [&buf, which] { nlua_probe(which, buf.data(), static_cast<int>(buf.size())); };
    const auto run = run_script(script);
    errors = run.errors;
    std::vector<std::string> out;
    std::istringstream in(buf.c_str());
    for (std::string line; std::getline(in, line);)
        if (line.rfind("NLUA ", 0) == 0) out.push_back(line);
    return out;
}

// What OUR kernel prints, mode by mode (GCC Debug and Clang Debug, 2026-12-28).
const std::map<char, std::vector<std::string>> kOurs = {
    {'o',
     {
         "NLUA START which=o success=-1 failure=0",
         "NLUA O1: object attribute priority exists=1",
         "NLUA O2: object attribute that the object does not have exists=0",
         "NLUA O3: object attribute nobody assigned, priority: rc=-1 untouched=0 value=0",
         "NLUA DONE",
     }},
    {'n',
     {
         "NLUA START which=n success=-1 failure=0",
         "NLUA N1: get of an object attribute that the object does not have: rc=0 untouched=1 value=-7",
         "NLUA DONE",
     }},
    {'a',
     {
         "NLUA START which=a success=-1 failure=0",
         "NLUA A1: simulation attribute nobody gave exists=0",
         "NLUA A2: get of a simulation attribute nobody gave: rc=0 untouched=1 value=-7",
         "NLUA DONE",
     }},
    {'b',
     {
         "NLUA START which=b success=-1 failure=0",
         "NLUA B1: simulation attribute given on the command line, declared by no model, exists=1",
         "NLUA B2: get of it: rc=-1 untouched=0 value=7",
         "NLUA DONE",
     }},
    {'p',
     {
         "NLUA START which=p success=-1 failure=0",
         "NLUA P0: pk_create_fmt tcp_seg_v2 nil=0",
         "NLUA P1: unset integer field MSS Option is_set=0",
         "NLUA P2: integer field set then got: rc_set=-1 rc_get=-1 value=3",
         "NLUA P3: is_set after the set and the get=1",
         "NLUA P4: get of the unset integer field: rc=0 untouched=1 value=-7",
         "NLUA P5: is_set after that get=0",
         "NLUA P6: get of a field the format does not have: rc=0 untouched=1 value=-7",
         "NLUA DONE",
     }},
    {'q',
     {
         "NLUA START which=q success=-1 failure=0",
         "NLUA Q0: pk_create_fmt gna nil=0",
         "NLUA Q1: integer field the format sets at creation, command, is_set=1",
         "NLUA Q2: get of it: rc=-1 untouched=0 value=0",
         "NLUA Q3: pk_create_fmt bpdu_format nil=0",
         "NLUA Q4: unset floating point field root_path_cost is_set=0",
         "NLUA Q5: get of the unset floating point field: rc=0 untouched=1 value=-7.5",
         "NLUA Q6: is_set after that get=0",
         "NLUA DONE",
     }},
    {'r',
     {
         "NLUA START which=r success=-1 failure=0",
         "NLUA R0: pk_create_fmt tcp_seg_v2 nil=0",
         "NLUA R1: unset structure field fields is_set=0",
         "NLUA R2: get of the unset structure field: rc=0 untouched=1 nil=0",
         "NLUA R3: is_set after that get=0",
         "NLUA DONE",
     }},
};

// Ours -> the reference's, for the lines that differ. None does since 2026-12-30:
//   * P4 and Q5 differed until then (finding K145): the reference FAILS the get of an integer
//     or floating point field nobody set, silently, and leaves the destination as it was; ours
//     succeeded with 0.
//   * Q1 differed until then (finding K146): gna's `command` is set at creation in the
//     reference's format file, and our declaration of the format did not say so.
const std::map<std::string, std::string> kDiffers = {};

// The NLUA lines the reference printed in the run of mode `which` (run.txt holds the seven runs
// of the first visit, run2.txt the twelve of the second, each opening with its START line).
std::vector<std::string> reference_lines(char which, const char* capture = NETLAB_NLUA_CAPTURE) {
    std::vector<std::string> out;
    std::ifstream in(capture);
    bool on = false;
    for (std::string line; std::getline(in, line);) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (line.rfind("NLUA START which=", 0) == 0) on = line[17] == which;
        if (on && line.rfind("NLUA ", 0) == 0) out.push_back(line);
    }
    return out;
}

}  // namespace

// The second visit (2026-12-30, finding K149): twelve more modes, the reference's lines in
// run2.txt. Ours is compared with the reference's own lines, with no copy of them kept here; a
// line of ours that differs has to be named in kDiffers2, as what ours prints and what the
// reference printed, with the finding it belongs to.
//   * K2 (finding K210, open): the get of an INFORMATION field the format sets at creation
//     (ethernet_v2 `preamble') succeeds on the reference's kernel and writes nothing. Our formats
//     have no information kind: `preamble' is an unsigned integer here, and its get writes 0.
// Until the fix of 2026-12-30 three more differed, C3, D3 and E2 (finding K149): by index, ours
// answered 0 with SUCCESS for a field nobody set.
const std::map<std::string, std::string> kDiffers2 = {
    {"NLUA K2: get of the set information field, into 8 bytes: rc=-1 untouched=0 value=0",
     "NLUA K2: get of the set information field, into 8 bytes: rc=-1 untouched=1 value=-7"},
};

TEST_CASE("the unset-attribute probe, second visit: ours agrees with the reference on every line but one",
          "[refport][nlua][nlua2][k149]") {
    std::size_t differing = 0;
    std::size_t lines = 0;
    for (const char which : std::string("cdefghijklms")) {
        std::vector<std::string> errors;
        const auto ours = run_probe(which, errors);
        INFO("mode " << which);
        if (const char* dump = std::getenv("NETLAB_NLUA_DUMP")) {
            std::ofstream f(dump, std::ios::app);
            for (const auto& l : ours) f << l << '\n';
        }
        REQUIRE(ours.size() >= 3);
        CHECK(ours.front() == std::string("NLUA START which=") + which + " success=-1 failure=0");
        CHECK(ours.back() == "NLUA DONE");
        CHECK(errors.empty());
        const auto theirs = reference_lines(which, NETLAB_NLUA_CAPTURE2);
        REQUIRE(theirs.size() == ours.size());
        for (std::size_t i = 0; i < ours.size(); ++i) {
            ++lines;
            const auto known = kDiffers2.find(ours[i]);
            if (known != kDiffers2.end()) {
                CHECK(theirs[i] == known->second);
                ++differing;
            } else {
                CHECK(theirs[i] == ours[i]);
            }
        }
    }
    CHECK(lines == 71);
    CHECK(differing == kDiffers2.size());
}

TEST_CASE("the unset-attribute probe: ours runs to its end and agrees with the reference on every line", "[refport][nlua][probe]") {
    std::size_t differing = 0;
    for (const char which : std::string("onabpqr")) {
        std::vector<std::string> errors;
        const auto ours = run_probe(which, errors);
        INFO("mode " << which);
        // NETLAB_NLUA_DUMP=<file> appends what ours printed, whole lines, for laying beside the
        // reference's run.txt (the reporter wraps a long line).
        if (const char* dump = std::getenv("NETLAB_NLUA_DUMP")) {
            std::ofstream f(dump, std::ios::app);
            for (const auto& l : ours) f << l << '\n';
        }
        // Rule 10: every mode starts, answers and returns to the kernel.
        REQUIRE(ours.size() >= 3);
        CHECK(ours.front() == std::string("NLUA START which=") + which + " success=-1 failure=0");
        CHECK(ours.back() == "NLUA DONE");
        CHECK(errors.empty());
        CHECK(ours == kOurs.at(which));
        // Against the reference's own lines for this mode.
        const auto theirs = reference_lines(which);
        REQUIRE(theirs.size() == ours.size());
        for (std::size_t i = 0; i < ours.size(); ++i) {
            const auto known = kDiffers.find(ours[i]);
            if (known != kDiffers.end()) {
                CHECK(theirs[i] == known->second);
                ++differing;
            } else {
                CHECK(theirs[i] == ours[i]);
            }
        }
    }
    CHECK(differing == kDiffers.size());
}
