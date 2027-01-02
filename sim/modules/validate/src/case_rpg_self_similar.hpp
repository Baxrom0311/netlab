// The reference's example network RPG_Traf_Gen/self_similar_vs_exponential, on the device
// library's own documents. See sim/validation/cases/rpg-self-similar-vs-exponential.md.
#pragma once
#include "netlab/validate/case.hpp"
#include "netlab/validate/runner.hpp"

namespace netlab::validate {

ValidationCase rpg_self_similar_vs_exponential();

Result<RunOutcome> run_rpg_self_similar(const RunRequest& rq);

}  // namespace netlab::validate
