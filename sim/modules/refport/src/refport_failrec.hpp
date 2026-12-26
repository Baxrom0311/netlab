// refport_failrec.hpp -- the network initialisation that reads the reference's Failure Recovery
// schedules into process::Network::fail / recover before the run (src/refport_failrec.cpp).
//
// PROVENANCE: ours.

#ifndef NETLAB_REFPORT_REFPORT_FAILREC_HPP_
#define NETLAB_REFPORT_REFPORT_FAILREC_HPP_

#include "netlab/process/process.hpp"

namespace netlab::refport {

// Registered beside oms_failrec (src/refport_tail_models.cpp); a Duplicate is not an error.
process::KpStatus failrec_register(process::ProcessModelRegistry& reg);

}  // namespace netlab::refport

#endif  // NETLAB_REFPORT_REFPORT_FAILREC_HPP_
