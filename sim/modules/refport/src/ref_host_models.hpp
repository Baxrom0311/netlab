#pragma once
// The host-side reference process models, dhcp_mgr and server_mgr: registration.
//
// PROVENANCE: ours. Internal to the module; refport_models.cpp calls it from register_ref_models.
#include "netlab/process/process.hpp"
#include "netlab/process/types.hpp"

namespace netlab::refport {

// Adds every model of src/refport_host_models.cpp and its attribute declarer. Every model is
// attempted; the first refusal is what is returned.
process::KpStatus register_host_models(process::ProcessModelRegistry& reg);

}  // namespace netlab::refport
