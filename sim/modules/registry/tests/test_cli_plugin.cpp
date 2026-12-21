// What `netlab info` is told, and what it is NOT told.
#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "netlab/registry/all_models.hpp"

using namespace netlab;

// framerelay's own plugin, which the real CLI calls BEFORE this module's because
// netlab_cli_finalize sorts the plugin list and "netlab_framerelay" < "netlab_registry". The
// generated registrations.cpp declares it exactly like this; there is no header for it.
void netlab_register_framerelay(netlab::cli::Registry& r);

TEST_CASE("every registered process model reaches netlab info", "[registry][cli]") {
    cli::Registry r;
    const auto pub = registry::publish_process_models(r);
    CHECK(r.problems().empty());
    CHECK(pub.published >= 90);
    CHECK(pub.skipped.empty());  // nothing else published into this registry first

    // The names are there, with the attribute interface and the statistics their FsmDef declares.
    const auto* enc = r.find_process_model("ip_encap_v4");
    REQUIRE(enc != nullptr);
    CHECK(enc->provider == "netlab_registry");
    const auto* tcpm = r.find_process_model("tcp_manager_v3");
    REQUIRE(tcpm != nullptr);
    CHECK_FALSE(tcpm->attributes.empty());
    // --fsm works: the table is captured by value, so it outlives the probe it was read from.
    REQUIRE(static_cast<bool>(enc->fsm_json));
    const std::string json = enc->fsm_json();
    CHECK(json.find("ip_encap_v4") != std::string::npos);

    // AND NOT RUNNABLE, which is the point of the measurement. `netlab info` prints this column
    // straight from `factory`, so a factory here would make the listing claim a capability the
    // product has not got.
    for (const auto* p : r.process_models())
        if (p->provider == "netlab_registry") {
            INFO(p->name);
            CHECK_FALSE(static_cast<bool>(p->factory));
        }
}

TEST_CASE("a name another plugin owns is left to it", "[registry][cli]") {
    // This is the ordering the CMakeLists depends on, asserted rather than assumed: framerelay
    // first, then this module, which skips what framerelay published. If the sort order ever
    // changes, `skipped` stops matching and this fails instead of cli::Registry quietly recording
    // two duplicate problems.
    cli::Registry r;
    ::netlab_register_framerelay(r);
    const auto pub = registry::publish_process_models(r);
    CHECK(r.problems().empty());
    CHECK(pub.skipped == std::vector<std::string>{"fr_access", "fr_switch"});
    // framerelay keeps its own reading of its models, which is richer than this module's.
    const auto* acc = r.find_process_model("fr_access");
    REQUIRE(acc != nullptr);
    CHECK(acc->provider == "netlab_framerelay");
}
