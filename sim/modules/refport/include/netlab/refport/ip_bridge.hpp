// The bridge between this product's IP and the reference's IP support layer: src/ip_rte_bridge.cpp
// and src/ip_rte_bridge.c, sim/docs/node-models.md "The IP support layer". PROVENANCE: ours.
#pragma once
#include <string_view>

namespace netlab::refport {

// Installs the bridge as IP's module-data hook (netlab::ip::set_module_data_ready_hook). Called by
// register_ref_models; idempotent.
void ip_bridge_install();

// Names a process model that needs the reference's IpT_Rte_Module_Data: a node that holds a module
// of one gets module data and a mirror route table when its IP builds its interface table, and no
// other node does. The ported routing models of the layer name themselves; a test may name a
// driver of its own. Idempotent.
void ip_bridge_client(std::string_view process_model);

// The reference module data the bridge built for `node` in the current Network, or nullptr.
void* ip_bridge_module_data(long long node);

// The same, or for a node that holds a client model and whose IP has not built its interface table
// yet, the shell its module data will be built in (src/ip_rte_bridge.cpp says why).
void* ip_bridge_module_data_early(long long node);

}  // namespace netlab::refport
