#pragma once
// Validation cases `stb-initial`, `stb-new-root` and `stb-new-port-path-cost` and their model
// builder: the three scenarios of the declaration sim/validation/cases/stb-root-and-path-cost.md,
// one ring of four RSTP switches and two hubs whose tree is moved by a bridge priority and then
// by a port cost. One translation unit, as for the other cases.
#include "netlab/validate/case.hpp"
#include "netlab/validate/runner.hpp"

namespace netlab::validate {

// The reference's `STB/initial`, `STB/new_root` and `STB/new_port_path_cost`, in that order.
ValidationCase stb_initial();
ValidationCase stb_new_root();
ValidationCase stb_new_port_path_cost();

// Builder registered as "stb-ring" in builtin_runners(); the scenario is the case's `scenario`
// parameter (0, 1, 2).
Result<RunOutcome> run_stb_ring(const RunRequest& rq);

}  // namespace netlab::validate
