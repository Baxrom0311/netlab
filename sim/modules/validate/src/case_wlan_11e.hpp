#pragma once
// The reference's example network `WLAN-11e_study`, built on its own 802.11e MAC: the builder only,
// for a first run and a determinism test (tests/test_wlan_11e.cpp). No validation case yet: no run of
// the reference has been captured for it.
//
// PROVENANCE: ours. Every value is the reference scenario's, decoded from its network model file
// (example_networks/WLAN-11e_study.nt.m of the installation, 2026-12-24 copy) and its simulation
// sequence (WLAN-11e_study.seq), with the symbols of `HCF Parameters` expanded from the reference's
// wlan_dispatch.pr.m. The decoder was checked against the reference's own attribute dump of
// WLAN/PCF_vs_DCF: every one of the 154 values it decodes from WLAN-PCF_vs_DCF.nt.m that the dump
// holds is the dump's. The eleven nodes are the device library's `wlan_station_adv`, whose MAC is the
// reference's own wlan_dispatch, wlan_mac_hcf and wlan_mac_interface compiled in sim/modules/refport.
#include <string>
#include <vector>

#include "netlab/model/device_instance.hpp"
#include "netlab/process/module.hpp"
#include "netlab/validate/case.hpp"
#include "netlab/wireless/medium.hpp"

namespace netlab::validate {

// One node of the scenario as it was built.
struct Wlan11eNode {
    std::string name;            // the reference's node name, "nQAP", "Voice-1", ...
    model::DeviceInstance dev;   // its modules: "source", "wlan_mac_intf", "wireless_lan_mac", ...
};

// Builds the scenario into `net`, which must be fresh, over `shared`'s medium: registers the models
// and formats it needs, installs the reference's WLAN stages in `shared`'s pipeline, sets the
// scenario's simulation attributes, and adds the eleven nodes in the file's order, the eight
// stations on the scenario's trajectory.
Result<std::vector<Wlan11eNode>> build_wlan_11e_study(process::Network& net, wireless::WirelessShared& shared);

}  // namespace netlab::validate
