#pragma once
// Validation case `atm-uni-svc-call` and its model builder, in one translation unit like the other
// built-in cases: src/cases.cpp and src/runner.cpp each gain exactly one line for it.
//
// See sim/validation/cases/atm-uni-svc-call.md for what the case compares and why, and for the
// reference scenario it waits for.
#include "netlab/validate/case.hpp"
#include "netlab/validate/runner.hpp"

namespace netlab::validate {

// One switched virtual circuit through one switch: the reference's atm_uni_src_adv, atm4_crossconn_adv
// and atm_uni_dest_adv, each instantiated from its document in the device library and each module
// running the reference's own process model (sim/modules/refport), on two 155.52 Mbit/s duplex links.
// The source's one application signals a UBR call at 100 ms and then sends a constant stream over it.
ValidationCase atm_uni_svc_call();

// Builder registered as "atm-uni-svc-call" in builtin_runners().
Result<RunOutcome> run_atm_uni_svc_call(const RunRequest& rq);

}  // namespace netlab::validate
