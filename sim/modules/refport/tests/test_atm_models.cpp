// The ATM family's three process models, ams_atm_trans_v3, ams_atm_sw_v3 and ams_atm_layer_v3,
// and what the product needs to carry their cells.
//
// PROVENANCE: ours. The calls and the lines they cite are in tests/atm_models_c_probe.c.
#include <catch2/catch_test_macros.hpp>
#include <string>
#include <vector>
#include "netlab/refport/ref_process.hpp"
#include "script_process.hpp"
extern "C" {
#include "atm_models_c_probe.h"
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
}  // namespace

TEST_CASE("ams_atm_cell: the header is carried, written through in place, and copied by value",
          "[refport][atm][atmcell]") {
    AmCellSeen s{};
    Script script;
    script.setup = [](process::Network& net, process::ObjId, process::ObjId) {
        REQUIRE(netlab::refport::register_atm_formats(net.formats()).has_value());
    };
    script.begin = [&s] { am_cell_probe(&s); };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    REQUIRE(s.created == 1);
    // atm/ams_atm_cell.pk.m: `header fields` 40 bits unset, `payload` unset, `payload_bits` 384 set.
    CHECK(s.fresh_bits == 384);
    CHECK(s.set_rc == 1);
    CHECK(s.set_bits == 424);
    // The packet took the struct the model handed it, so access returns that very pointer, and a
    // write through it is a write to the field.
    CHECK(s.access_rc == 1);
    CHECK(s.access_same == 1);
    CHECK(s.after_write_vpi == 7);
    CHECK(s.copy_vpi == 7);
    CHECK(s.copy_vci == 33);
    CHECK(s.copy_call_ref == 17);
    CHECK(s.get_rc == 1);
    CHECK(s.orig_vpi == 7);
    CHECK(s.orig_vci == 44);
    CHECK(s.orig_port == 2);
    // The get form strips the field: the cell weighs what a fresh one does, and there is nothing
    // left to access.
    CHECK(s.bits_after_get == 384);
    CHECK(s.access_after_get_rc == 0);
}
