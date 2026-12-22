// The ATM family's three process models, ams_atm_trans_v3, ams_atm_sw_v3 and ams_atm_layer_v3,
// and what the product needs to carry their cells.
//
// PROVENANCE: ours. The calls and the lines they cite are in tests/atm_models_c_probe.c.
#include <catch2/catch_test_macros.hpp>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include "json_codec.hpp"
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

// A library node model's self description, as instantiate_device gives it to the node.
std::vector<process::SelfdescCharacteristic> library_selfdesc(const char* family, const char* device) {
    std::ifstream f(std::string(NLM_DEVICE_LIB_DIR) + "/" + family + ".json", std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
    auto m = netlab::model::json::from_json(text);
    REQUIRE(m.has_value());
    for (const auto& nm : m->node_models)
        if (nm.name == device) {
            std::vector<process::SelfdescCharacteristic> out;
            for (const auto& c : nm.selfdesc) out.push_back({c.name, static_cast<int>(c.comparator), c.value});
            return out;
        }
    FAIL("no node model " << device << " in " << family << ".json");
    return {};
}

AmSelfdescSeen selfdesc_run(std::vector<process::SelfdescCharacteristic> sd) {
    AmSelfdescSeen s{};
    Script script;
    script.setup = [&sd](process::Network& net, process::ObjId node, process::ObjId) {
        REQUIRE(net.set_selfdesc(node, sd).has_value());
    };
    script.begin = [&s] { am_selfdesc_probe(&s); };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    return s;
}
}  // namespace

TEST_CASE("op_ima_obj_selfdesc_characteristic_get answers from the node model's self description",
          "[refport][atm][selfdesc]") {
    // srp/ethernet4_slip4_srp_router_adv.nd.m: Vendor = Cisco Systems, machine type = router, both
    // stored with the `equals` comparator, which is OPC_SELFDESC_CHARACTERISTIC_EQUAL (0).
    const AmSelfdescSeen cisco = selfdesc_run(library_selfdesc("srp", "ethernet4_slip4_srp_router_adv"));
    CHECK(cisco.vendor_rc == OPC_COMPCODE_SUCCESS);
    CHECK(std::strcmp(cisco.vendor, "Cisco Systems") == 0);
    CHECK(cisco.vendor_type == 0);
    CHECK(cisco.mtype_rc == OPC_COMPCODE_SUCCESS);
    CHECK(std::strcmp(cisco.mtype, "router") == 0);
    CHECK(cisco.mtype_type == 0);
    // The name is matched exactly: this model says `Vendor`, srp_station says `vendor`.
    CHECK(cisco.lower_rc == OPC_COMPCODE_FAILURE);
    CHECK(cisco.lower_type == -1);
    // A characteristic the node does not carry: FAILURE, and neither buffer is written.
    CHECK(cisco.missing_rc == OPC_COMPCODE_FAILURE);
    CHECK(cisco.missing_type == -7);
    CHECK(cisco.missing_buffer_kept == 1);

    const AmSelfdescSeen station = selfdesc_run(library_selfdesc("srp", "srp_station"));
    CHECK(station.vendor_rc == OPC_COMPCODE_FAILURE);
    CHECK(station.lower_rc == OPC_COMPCODE_SUCCESS);
    CHECK(std::strcmp(station.lower, "Cisco Systems") == 0);
    CHECK(std::strcmp(station.mtype, "station") == 0);

    // zigbee/zigbee_station_adv.nd.m has no self-description characteristic at all.
    REQUIRE(library_selfdesc("zigbee", "zigbee_station_adv").empty());
    const AmSelfdescSeen none = selfdesc_run(library_selfdesc("zigbee", "zigbee_station_adv"));
    CHECK(none.vendor_rc == OPC_COMPCODE_FAILURE);
    CHECK(none.lower_rc == OPC_COMPCODE_FAILURE);
    CHECK(none.mtype_rc == OPC_COMPCODE_FAILURE);
    CHECK(none.missing_rc == OPC_COMPCODE_FAILURE);
    CHECK(none.missing_buffer_kept == 1);
}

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
