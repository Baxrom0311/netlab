// The product-wide assembly, measured by building it.
#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "netlab/registry/all_models.hpp"

using namespace netlab;

TEST_CASE("every entry point is called and nothing is refused", "[registry]") {
    process::Network net(process::NetworkConfig{});
    const auto r = registry::register_all_process_models(net);
    // A refusal means a model is MISSING, which is what #212 was: register_ref_models returned on
    // the first clash and `ip_encap_v4` went unregistered while the registry looked full. Every
    // refusal is reported, so this names the entry point rather than just failing.
    INFO([&r] {
        std::string s;
        for (const std::string& x : r.refusals) s += "\n  " + x;
        return s;
    }());
    CHECK(r.refusals.empty());
    CHECK(r.registered == net.models().names().size());
    // The figure model/tests/test_device_coverage.cpp publishes as "the registry holds N process
    // models". It moves when a model lands and is MEANT to; what must not move silently is that
    // the product and that test agree, which they now do by construction.
    CHECK(r.registered >= 90);
}

TEST_CASE("the two orderings that lose a model if they are wrong", "[registry]") {
    const std::vector<std::string> names = registry::process_model_names();
    const std::set<std::string> have(names.begin(), names.end());
    // refport before process::models::register_std_models: both publish `sink`, and with refport
    // second the ported ip_encap_v4 is the one that goes missing.
    CHECK(have.count("sink") == 1);
    CHECK(have.count("ip_encap_v4") == 1);
    // udp before apps: both publish `tpal_v3`, and with apps first udp's `tpal_intf_udp_v3` is the
    // one that goes missing.
    CHECK(have.count("tpal_v3") == 1);
    CHECK(have.count("tpal_intf_udp_v3") == 1);
    // Sorted and unique: ProcessModelRegistry is a std::map, so a census over this is a property
    // of the data and not of registration order (CONTRACT.md).
    CHECK(std::is_sorted(names.begin(), names.end()));
    CHECK(std::adjacent_find(names.begin(), names.end()) == names.end());
}

TEST_CASE("the assembly is callable twice on two networks", "[registry]") {
    // Two Networks in one process: several entry points keep module-static state (the shared
    // ethernet tables, the tpal globals), and a product that assembles the registry once per run
    // must not be the only thing that works.
    const std::size_t first = registry::process_model_names().size();
    const std::size_t second = registry::process_model_names().size();
    CHECK(first == second);
}
