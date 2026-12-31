// Which nodes of a network must share one partition because of the confinement constraints a
// process model registry holds (ProcessModelRegistry::confine_together; sim/docs/process.md 8.3c).
// PROVENANCE: ours.
//
// A pure function of the network and the registry: the node order the caller gives and the
// registry's ordered set decide everything, nothing is hashed, and the answer does not depend on
// the order in which constraints were registered or nodes are joined. So a partitioner that
// honours it lays out a network the same way at every thread count and on every machine.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "netlab/process/process.hpp"

namespace netlab::process {

struct ConfinementJoin {
    const ProcessModelRegistry::Confinement* constraint = nullptr;  // into the registry's set
    std::vector<std::size_t> nodes;  // the nodes holding a model of it, ascending; two or more
};

struct ConfinementGroups {
    // Per node: the lowest index among the nodes it has to share a partition with (itself when
    // no constraint joins it to another).
    std::vector<std::size_t> group;
    // Every constraint that joins two or more nodes, in the registry's order.
    std::vector<ConfinementJoin> joins;
};

// `models_of_node[i]` is every root process model node i holds a module of (repeats and order do
// not matter). Joined PER CONSTRAINT: the nodes holding any model of one constraint, and nothing
// through a model no node holds - two models present that share an object only by way of an
// absent third are not joined, because they share nothing.
ConfinementGroups confinement_groups(const ProcessModelRegistry& reg,
                                     std::span<const std::vector<std::string>> models_of_node);

// The one line a run prints when confinement made fewer partitions than were asked for, or an
// empty string when it did not. `base_group[i]` is node i's group under every OTHER rule the
// partitioner applies (streams, bus segments); `used_without` and `used_with` are the partitions
// the layout used without and with confinement. Names each constraint that joined two of those
// groups, with up to four of its nodes.
std::string confinement_note(std::uint32_t requested, std::uint32_t used_without, std::uint32_t used_with,
                             const ConfinementGroups& groups, std::span<const std::size_t> base_group,
                             std::span<const std::string> node_names);

}  // namespace netlab::process
