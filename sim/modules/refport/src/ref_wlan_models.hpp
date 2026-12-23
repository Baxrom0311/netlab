#pragma once
// The reference's wireless LAN MAC models: wlan_dispatch, wlan_mac (registered as `ref:wlan_mac`)
// wlan_mac_hcf, and wlan_mac_interface (registered as `ref:wlan_mac_interface`).
//
// PROVENANCE: ours. Internal to the module; refport_models.cpp calls it from register_ref_models.
#include "netlab/process/process.hpp"
#include "netlab/process/types.hpp"

namespace netlab::refport {

// Adds the four models and wlan_dispatch's attribute declarer. Every model is attempted; the
// first refusal is what is returned.
process::KpStatus register_wlan_models(process::ProcessModelRegistry& reg);

}  // namespace netlab::refport
