#pragma once
// The two runs every bulk smoke test makes (tests/test_bulk_smoke.cpp, generated).
//
// PROVENANCE: ours. The same two runs sim/tools/opnet/bulk/harness_main.cpp makes, but over the
// PRODUCT's registration of the model (register_ref_models, through register_all_process_models)
// rather than the harness's own, so what was measured before landing is re-asserted after it.
#include <cstdint>
#include <string>
#include <vector>

namespace netlab::refport::bulk_smoke {

struct Alone {
    std::vector<std::string> errors;         // Network::errors(), message only
    std::vector<std::string> driver_errors;  // RefProcess::driver_errors()
    bool ended = false;                      // the simulation was ended (op_sim_end)
    bool run_ok = false;                     // run_until returned success
    std::string state;                       // the root process's state after the run
    std::uint64_t invocations = 0;
};

// The model alone in one processor module of one node, one partition, run for 10 ms.
Alone run_alone(const std::string& model);

// Two instances, on two partitions unless the model reaches network-wide state, run for 10 ms at
// `threads` threads: every module's state, statistics, scalars, the global statistics, the logs,
// the errors and the end, as text.
std::string digest(const std::string& model, std::uint32_t threads);

}  // namespace netlab::refport::bulk_smoke
