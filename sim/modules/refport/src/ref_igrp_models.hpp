#pragma once
// The reference's igrp process model: registration.
//
// PROVENANCE: ours. Internal to the module; refport_models.cpp calls it from register_ref_models.
#include "netlab/process/process.hpp"
#include "netlab/process/types.hpp"

namespace netlab::refport {

// Adds igrp (src/refport_igrp_models.cpp) and its attribute declarer, and names it a client of
// the IP bridge. The first refusal is returned.
process::KpStatus register_igrp_models(process::ProcessModelRegistry& reg);

}  // namespace netlab::refport
