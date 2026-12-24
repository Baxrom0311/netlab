#pragma once
// The reference's ATM device process models beyond the translator, the switch and the layer:
// registration.
//
// PROVENANCE: ours. Internal to the module; refport_models.cpp calls it from register_ref_models.
#include "netlab/process/process.hpp"
#include "netlab/process/types.hpp"

namespace netlab::refport {

// Adds every model of src/refport_atm_devices.cpp. Every model is attempted; the first refusal is
// what is returned.
process::KpStatus register_atm_device_models(process::ProcessModelRegistry& reg);

}  // namespace netlab::refport
