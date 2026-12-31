// The kernel's OVIS (3D network visualization) and ETS headers, copied verbatim into ref/include on
// 2026-12-31, and the compile-time switch they are written for, OPD_DES. tests/ovis_ets_probe.c
// compiling at all is the first half; this half asserts what this product answers.
//
// PROVENANCE: ours.

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "ovis_ets_probe.h"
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

TEST_CASE("there is no 3D visualization and no OVIS entity, and the kernel's ETS macros are its KPs",
          "[refport][ovis][ets]") {
    NlovT_Result res{-1, -1, -1, -1, -1, -1, -1, -1, -1};
    Script script;
    script.begin = [&res] { nlov_ovis_ets_probe(&res); };
    const auto run = run_script(script);
    INFO("run errors:" << joined(run.errors));
    CHECK(run.errors.empty());

    // What the 3dnv examples and ospf_v2 ask before drawing; each draws nothing on these answers.
    CHECK(res.visualization_disabled == 1);
    CHECK(res.no_entity_site_only == 1);
    CHECK(res.no_entity_site_or_parents == 1);
    // p_ets.h, the ETS the simulation kernel implements: macros over KPs this product has.
    CHECK(res.ets_handle_is_objid == 1);
    CHECK(res.ets_type_get == 1);
    CHECK(res.ets_parent_get == 1);
    CHECK(res.ets_invalid == 1);
    CHECK(res.ets_attr_exists == 1);
    CHECK(res.ets_model_current == 1);
}

TEST_CASE("Ovis_Root_Layer_Get is refused by name", "[.ovis_root_layer_get_abort]") {
    nlov_root_layer_get();
}

TEST_CASE("Ovis_Wireless_Transmitter_Animation_Enable is refused by name", "[.ovis_animation_enable_abort]") {
    nlov_wireless_animation_enable();
}
