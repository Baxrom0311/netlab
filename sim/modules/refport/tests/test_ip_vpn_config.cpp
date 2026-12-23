// The reference's own ip_vpn_config (ip/ip_vpn_config.pr.m, C form by op_mko), the process of the
// VPN configuration object.
//
// PROVENANCE: ours. What is asserted is what ref/src/ip_vpn_config.pr.c says:
//   - from Init0 the process waits for IP with four self interrupts at t = 0 and a fifth with
//     the start code, and leaves `init` for `parse` on that one (:902-956): six invocations in
//     all, begsim included, every one at t = 0, and it stays in `parse`, which has no transition;
//   - `parse` publishes the maximum number of tunnels a router supports in the data-definition
//     registry: the simulation attribute `VPN Maximum Supported Tunnels` if it exists, else 32
//     (:823-844);
//   - with the model's default of no tunnel, the network-wide tunnel list is created and stays
//     empty (:149-153, ref/src/ip_vpn_support.ex.c).

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <optional>
#include <string>

#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"

extern "C" {
#include "opnet.h"
#include "oms_data_def.h"
extern List* ip_vpn_list_ptr;
}

using namespace netlab;
using namespace netlab::process;

namespace {

struct VpnRun {
    bool ok = false;
    std::string state;
    std::uint64_t invocations = 0;
    int max_tunnels = -1;
    int tunnels = -1;
};

VpnRun run_vpn(std::optional<std::int64_t> max_attr) {
    VpnRun out;
    Network net({.seed = 1});
    REQUIRE(refport::register_ref_models(net.models()).has_value());
    if (max_attr) net.set_sim_attr("VPN Maximum Supported Tunnels", AttrValue{*max_attr});
    const ObjId node = *net.add_node("vpn_config", 0);
    ModuleAttrs a;
    a.process_model = "ip_vpn_config";
    const ObjId m = *net.add_module(node, "vpn_config", ModuleKind::Processor, a);
    out.ok = net.run_until(SimTime::from_seconds(1.0), false).has_value();
    ProcessorModule* mod = net.module(m);
    REQUIRE(mod != nullptr);
    Process* p = mod->process(mod->root());
    REQUIRE(p != nullptr);
    out.state = std::string(p->engine().state_name());
    out.invocations = p->engine().invocations();
    // Read while the network is the one that owns the reference's statics (finding K50).
    if (const auto* v = static_cast<const int*>(
            oms_data_def_entry_access("IP VPN Definition", "Maximum Number of Tunnel Support")))
        out.max_tunnels = *v;
    if (ip_vpn_list_ptr != nullptr) out.tunnels = op_prg_list_size(ip_vpn_list_ptr);
    return out;
}

}  // namespace

TEST_CASE("ip_vpn_config waits five times for IP and then publishes 32 tunnels a router", "[refport][pr][ip][vpn]") {
    const VpnRun r = run_vpn(std::nullopt);
    CHECK(r.ok);
    CHECK(r.state == "parse");
    CHECK(r.invocations == 6);
    CHECK(r.max_tunnels == 32);
    CHECK(r.tunnels == 0);
}

TEST_CASE("ip_vpn_config publishes the simulation attribute when there is one", "[refport][pr][ip][vpn]") {
    const VpnRun r = run_vpn(std::int64_t{7});
    CHECK(r.ok);
    CHECK(r.state == "parse");
    CHECK(r.max_tunnels == 7);
}
