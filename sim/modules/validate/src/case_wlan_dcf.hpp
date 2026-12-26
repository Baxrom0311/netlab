#pragma once
// Validation case `wlan-dcf-two-station` and its model builder, in one translation unit like the
// other built-in cases: src/cases.cpp and src/runner.cpp each gain exactly one line for it.
//
// See sim/validation/cases/wlan-dcf-two-station.md for the specification this was written from
// and for what the first capture (2026-12-23) changed in it.
#include <cstdint>
#include <string>
#include <vector>

#include "netlab/process/module.hpp"
#include "netlab/validate/case.hpp"
#include "netlab/validate/runner.hpp"
#include "netlab/wireless/builder.hpp"
#include "netlab/wireless/medium.hpp"

namespace netlab::validate {

// Two WLAN stations ten metres apart, no access point: one sends a constant stream to the other
// over the distributed coordination function on a clean channel.
ValidationCase wlan_dcf_two_station();

// Builder registered as "wlan-dcf-two-station" in builtin_runners().
Result<RunOutcome> run_wlan_dcf_two_station(const RunRequest& rq);

// The same scenario with the reference's OWN MAC in this kernel: wlan_dispatch, wlan_mac and
// wlan_mac_interface of sim/modules/refport, in the reference's wlan_station_adv node layout, over
// this product's radio medium. Compared against `wlan-dcf-two-station`'s capture, so the three
// columns -- the reference in its simulator, the reference's code here, our model here -- read
// against one file, and a difference that is in both of ours and not in the capture is the
// kernel's or the pipeline's, and one that is only in our model's is its MAC's.
ValidationCase wlan_dcf_two_station_refmac();

// Builder registered as "wlan-dcf-two-station-refmac".
Result<RunOutcome> run_wlan_dcf_two_station_refmac(const RunRequest& rq);

// ---- the side-by-side grid (sim/modules/validate/tests/test_wlan_refmac_grid.cpp) -------------
// Any number of ad-hoc 802.11b stations on one channel, each with its own source, built twice:
// once out of the wireless module's MAC and once out of the reference's (the two case builders
// above, generalised; they are left as they are so the case's lines cannot move). The grid runs
// both on the same seeds and compares what the reference's MAC does here with what ours does, in
// scenarios the one capture never reaches.
struct WlanGridStation {
    std::string name;
    std::int64_t address = 0;
    std::int64_t destination = 0;
    double x_m = 0.0;
    std::string interarrival = "constant (0.01)";
    double start_s = 0.1;  // a start past the run's end leaves the station silent
};

struct WlanGridScenario {
    std::vector<WlanGridStation> stations;
    std::string packet_size = "constant (1000)";
    std::uint64_t buffer_bits = 256000;  // the reference dispatcher's declared default
};

// The wireless module's MAC, as run_wlan_dcf_two_station builds it.
Result<std::vector<wireless::StationNode>> build_wlan_grid_native(process::Network& net,
                                                                  wireless::WirelessShared& shared,
                                                                  const WlanGridScenario& s);
// The reference's MAC, as run_wlan_dcf_two_station_refmac builds it.
Result<std::vector<wireless::StationNode>> build_wlan_grid_refmac(process::Network& net,
                                                                  wireless::WirelessShared& shared,
                                                                  const WlanGridScenario& s);

}  // namespace netlab::validate
