#pragma once
// Validation case `atm-cbr-ubr-priority` and its model builder, in one translation unit like the
// other built-in cases: src/cases.cpp and src/runner.cpp each gain exactly one line for it.
//
// See sim/validation/cases/atm-cbr-ubr-priority.md for what the case compares and why.
#include "netlab/validate/case.hpp"
#include "netlab/validate/runner.hpp"

namespace netlab::validate {

// Two ATM sources into one switch port: a CBR call and a UBR call from two atm_uni_src_adv, through
// atm4_crossconn_adv, to one atm_uni_dest_adv over a trunk slower than the access links, so that the
// switch's output queue holds UBR cells when CBR cells arrive. Every module runs the reference's own
// process model (sim/modules/refport). What it exercises is the queue manager's strict priority of
// the low-latency queue, which the default queue configuration makes the CBR queue.
ValidationCase atm_cbr_ubr_priority();

// Builder registered as "atm-cbr-ubr-priority" in builtin_runners().
Result<RunOutcome> run_atm_cbr_ubr_priority(const RunRequest& rq);

}  // namespace netlab::validate
