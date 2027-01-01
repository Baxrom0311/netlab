// The reference's own ICI formats, for op_ici_create to fall back to (finding K241).
//
// PROVENANCE: ours. The table it reads, ref_ici_formats.inc, is the reference's (generated from
// sim/tools/opnet/ici_reference_defaults.tsv, which is read out of std/**/<format>.ic.m).
#pragma once

#include <memory>
#include <string_view>

#include "netlab/packet/format.hpp"

namespace netlab::refport {

// The format the installation's `<name>.ic.m` declares, built once from ref_ici_formats.inc, or
// nullptr when the installation has no ICI format file of that name. Immutable and shared: the
// network's own FormatRegistry is never written, so a run's partitions can ask concurrently and
// the registry's order never depends on which of them asked first.
//
// REFUSES BY NAME, rather than returning a format, for a file whose declared default this product
// cannot know: ip/vpn_init_req.ic.m declares `type`'s default as IpC_Rte_IcI_Vpn, a name defined
// nowhere in the installation.
std::shared_ptr<const packet::Format> reference_ici_format(std::string_view name);

// How many formats the table builds, and how many it refuses (for the test that each one builds).
struct ReferenceIciCount {
    int built = 0;
    int refused = 0;
};
ReferenceIciCount reference_ici_format_count();

}  // namespace netlab::refport
