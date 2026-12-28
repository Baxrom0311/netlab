// The unset-attribute probe (sim/tools/opnet/probes/unset-attrs/) run against OUR kernel: the dry
// run a process of ours gets before it is submitted to the reference, and a record of what ours
// answers to each of its questions BEFORE the reference has been asked.
//
// PROVENANCE: ours. Every expected line below is OURS and says nothing about the reference. When
// the reference has run the probe, its run.txt goes beside NLUAmk.em.c and this test compares
// with it, line for line, as the K121 probe's does.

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

// What OUR kernel prints, mode by mode. Not the reference's answers: nobody has asked it yet.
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
         "NLUA P4: get of the unset integer field: rc=-1 untouched=0 value=0",
         "NLUA P5: is_set after that get=0",
         "NLUA P6: get of a field the format does not have: rc=0 untouched=1 value=-7",
         "NLUA DONE",
     }},
    {'q',
     {
         "NLUA START which=q success=-1 failure=0",
         "NLUA Q0: pk_create_fmt gna nil=0",
         "NLUA Q1: integer field the format sets at creation, command, is_set=0",
         "NLUA Q2: get of it: rc=-1 untouched=0 value=0",
         "NLUA Q3: pk_create_fmt bpdu_format nil=0",
         "NLUA Q4: unset floating point field root_path_cost is_set=0",
         "NLUA Q5: get of the unset floating point field: rc=-1 untouched=0 value=0",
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

}  // namespace

TEST_CASE("the unset-attribute probe runs to its end in our kernel, in every mode", "[refport][nlua][probe]") {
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
        // OURS, as measured on 2026-12-28 (GCC Debug), not the reference's.
        CHECK(ours == kOurs.at(which));
    }
}
