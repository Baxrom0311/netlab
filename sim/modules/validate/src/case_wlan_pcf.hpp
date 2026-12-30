#pragma once
// Validation case `wlan-pcf-vs-dcf`: the model builder (sim/validation/cases/wlan-pcf-vs-dcf.md).
//
// PROVENANCE: ours. The scenario is the reference's own example network `WLAN/PCF_vs_DCF`, read
// from its attribute dump (2026-12-24, `nlgen net`, kept outside this repository with the capture);
// the nine nodes are the device library's `wlan_station_adv`
// (sim/modules/model/library/devices/wireless_lan.json, imported from the reference's node model),
// whose MAC is the reference's own wlan_dispatch / wlan_mac / wlan_mac_interface compiled in
// sim/modules/refport. The source is this product's `bursty_source` (sim/modules/apps), since the
// reference's is not ported.
#include <string>
#include <vector>

#include "netlab/model/device_instance.hpp"
#include "netlab/process/module.hpp"
#include "netlab/validate/case.hpp"
#include "netlab/validate/runner.hpp"
#include "netlab/wireless/medium.hpp"

namespace netlab::validate {

// One node of the scenario as it was built.
struct WlanPcfNode {
    std::string name;            // the reference's node name, "AP", "PCF_wkstn 1", ...
    model::DeviceInstance dev;   // its modules: "source", "wlan_mac_intf", "wireless_lan_mac", ...
};

// Builds the scenario into `net`, which must be fresh, over `shared`'s medium: registers the models
// and formats it needs, installs the reference's WLAN txdel and ber stages in `shared`'s pipeline,
// sets the four simulation attributes of the capture, and adds the nine nodes in the dump's order.
Result<std::vector<WlanPcfNode>> build_wlan_pcf_vs_dcf(process::Network& net, wireless::WirelessShared& shared);

// The case's runner: the scenario above, one seed, run to the case's duration and written to the
// run directory.
Result<RunOutcome> run_wlan_pcf_vs_dcf(const RunRequest& rq);

// The case: 21 statistics of the reference's own capture (2026-12-24), twenty seeds, [10 s, 60 s).
ValidationCase wlan_pcf_vs_dcf();

}  // namespace netlab::validate
