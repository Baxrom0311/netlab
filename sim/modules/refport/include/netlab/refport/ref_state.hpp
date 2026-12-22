// The reference library's static state and which Network it belongs to (finding K50); see
// src/ref_state.cpp. PROVENANCE: ours.
#pragma once

#include <cstddef>
#include <cstdint>

namespace netlab::process {
class Network;
}

namespace netlab::refport {

// True for the one Network the reference files' statics currently belong to: the first to begin
// while no other Network was alive in the process. They were put back to their load-time image
// when it began.
bool owns_reference_state(const process::Network& net);

struct RefStateInfo {
    std::size_t data_bytes = 0;  // initialised statics saved at load
    std::size_t bss_bytes = 0;   // zero-initialised statics saved at load
    std::uint64_t resets = 0;    // how many Networks have begun on a fresh image
    std::size_t live = 0;        // Networks alive now
    std::size_t kept_bytes = 0;  // copies of the statics finished networks left, never freed
};
RefStateInfo reference_state_info();

// Counts the images: it changes exactly when the statics are put back. Anything of OURS that
// remembers having initialised a reference package remembers it for one epoch.
std::uint64_t reference_state_epoch();

}  // namespace netlab::refport
