#pragma once
// The router redundancy reference process models, rrp_mgr, hsrp and hsrp_group: registration.
//
// PROVENANCE: ours. Internal to the module; refport_models.cpp calls it from register_ref_models.
#include "netlab/process/process.hpp"
#include "netlab/process/types.hpp"

namespace netlab::refport {

// Adds every model of src/refport_rrp_models.cpp and rrp_mgr's attribute declarer, and names the
// three as clients of the IP bridge. Every model is attempted; the first refusal is returned.
process::KpStatus register_rrp_models(process::ProcessModelRegistry& reg);

}  // namespace netlab::refport
