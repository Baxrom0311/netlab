// The bridge between this product's IP and the reference's IP support layer: src/ip_rte_bridge.cpp
// and src/ip_rte_bridge.c, sim/docs/node-models.md "The IP support layer". PROVENANCE: ours.
#pragma once
#include <string_view>
#include <vector>

#include "netlab/process/process.hpp"

namespace netlab::refport {

// Installs the bridge as IP's module-data hook (netlab::ip::set_module_data_ready_hook). Called by
// register_ref_models; idempotent.
void ip_bridge_install();
// ip_bridge_install, and the bridge's network-wide initialisation added to `reg`: the reference's
// IP networks table, built before the run for a network that holds a client model
// (src/ip_rte_bridge.cpp). Called by register_ref_models and register_rrp_models; idempotent.
process::KpStatus ip_bridge_register(process::ProcessModelRegistry& reg);

// Names a process model that needs the reference's IpT_Rte_Module_Data: a node that holds a module
// of one gets module data and a mirror route table when its IP builds its interface table, and no
// other node does. The ported routing models of the layer name themselves; a test may name a
// driver of its own. Idempotent.
void ip_bridge_client(std::string_view process_model);

// For tests: every IP module that has built its interface table in the current Network, in the
// order they did, with the networks of its interfaces that the reference's phase 2 registers in the
// IP networks table (ip/ip_dispatch.pr.c:2177-2184), in table order -- what the reference does,
// at the time it does it, against which the table the bridge built before the run is checked.
struct IpBridgeReady {
    long long node = 0;
    std::vector<unsigned int> networks;  // host order
};
std::vector<IpBridgeReady> ip_bridge_ready_log();
// The reference module data the bridge built for `node` in the current Network, or nullptr.
void* ip_bridge_module_data(long long node);

// The same, or for a node that holds a client model and whose IP has not built its interface table
// yet, the shell its module data will be built in (src/ip_rte_bridge.cpp says why).
void* ip_bridge_module_data_early(long long node);

// Whether `node` holds this product's IP: a module of the node whose process model is ip_dispatch,
// read from the network's modules, which are fixed before the run. Not the process registry, which
// the node's IP writes at its own begsim, in its own partition's thread (finding K172). Must run
// inside a process invocation; false outside one.
bool node_holds_ip(process::ObjId node);

}  // namespace netlab::refport
