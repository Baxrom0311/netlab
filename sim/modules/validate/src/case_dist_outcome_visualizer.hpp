#pragma once
// Validation case `dist-outcome-visualizer` and its model builder, kept together in one
// translation unit, as src/case_aloha_bus_collisions.hpp does.
//
// See sim/validation/cases/dist-outcome-visualizer.md for the reference scenario, the seed list
// and how each band was sized - all of it written down before the reference numbers existed.
#include "netlab/validate/case.hpp"
#include "netlab/validate/runner.hpp"

namespace netlab::validate {

// The reference's own example scenario `Distributions/dist_outcome_visualizer`: two nodes of the
// `Dist Outcome Visualizer` node model, each running the reference's own `dist_source` process
// (compiled into this product by the refport module), which draws N outcomes of every configured
// distribution at time 0 and writes them to a statistic. What is compared is the random-variate
// layer itself: `op_dist_load` / `op_dist_outcome` under the reference's own caller.
ValidationCase dist_outcome_visualizer();

// Builder registered as "dist-outcome-visualizer" in builtin_runners().
Result<RunOutcome> run_dist_outcome_visualizer(const RunRequest& rq);

}  // namespace netlab::validate
