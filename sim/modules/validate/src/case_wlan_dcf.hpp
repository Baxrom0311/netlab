#pragma once
// Validation case `wlan-dcf-two-station` and its model builder, in one translation unit like the
// other built-in cases: src/cases.cpp and src/runner.cpp each gain exactly one line for it.
//
// See sim/validation/cases/wlan-dcf-two-station.md for the specification this was written from
// and for what the first capture (2026-12-23) changed in it.
#include "netlab/validate/case.hpp"
#include "netlab/validate/runner.hpp"

namespace netlab::validate {

// Two WLAN stations ten metres apart, no access point: one sends a constant stream to the other
// over the distributed coordination function on a clean channel.
ValidationCase wlan_dcf_two_station();

// Builder registered as "wlan-dcf-two-station" in builtin_runners().
Result<RunOutcome> run_wlan_dcf_two_station(const RunRequest& rq);

}  // namespace netlab::validate
