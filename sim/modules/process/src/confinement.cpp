// PROVENANCE: ours. See include/netlab/process/confinement.hpp and sim/docs/process.md 8.3c.
#include "netlab/process/confinement.hpp"

#include <algorithm>
#include <numeric>
#include <set>

namespace netlab::process {
namespace {

struct Roots {
    std::vector<std::size_t> up;
    explicit Roots(std::size_t n) : up(n) { std::iota(up.begin(), up.end(), std::size_t{0}); }
    std::size_t find(std::size_t a) {
        while (up[a] != a) a = up[a] = up[up[a]];
        return a;
    }
    // The lower index is the root, so the answer is the same whichever order joins arrive in.
    void join(std::size_t a, std::size_t b) {
        a = find(a);
        b = find(b);
        if (a == b) return;
        if (a < b) up[b] = a; else up[a] = b;
    }
};

}  // namespace

ConfinementGroups confinement_groups(const ProcessModelRegistry& reg,
                                     std::span<const std::vector<std::string>> models_of_node) {
    const std::size_t n = models_of_node.size();
    ConfinementGroups out;
    Roots roots(n);
    for (const ProcessModelRegistry::Confinement& c : reg.confinements()) {
        ConfinementJoin j;
        j.constraint = &c;
        for (std::size_t i = 0; i < n; ++i) {
            const auto& held = models_of_node[i];
            const bool holds = std::any_of(held.begin(), held.end(), [&c](const std::string& m) {
                return std::binary_search(c.models.begin(), c.models.end(), m);
            });
            if (holds) j.nodes.push_back(i);
        }
        if (j.nodes.size() < 2) continue;
        for (std::size_t k = 1; k < j.nodes.size(); ++k) roots.join(j.nodes.front(), j.nodes[k]);
        out.joins.push_back(std::move(j));
    }
    out.group.resize(n);
    for (std::size_t i = 0; i < n; ++i) out.group[i] = roots.find(i);
    return out;
}

std::string confinement_note(std::uint32_t requested, std::uint32_t used_without, std::uint32_t used_with,
                             const ConfinementGroups& groups, std::span<const std::size_t> base_group,
                             std::span<const std::string> node_names) {
    if (used_with >= used_without) return {};
    std::string out = "--partitions " + std::to_string(requested) + " gives " + std::to_string(used_with) +
                      (used_with == 1 ? " partition" : " partitions") + " (" + std::to_string(used_without) +
                      " without confinement): ";
    // A constraint is named when it joined groups that neither the other rules nor a constraint
    // named before it had joined. Constraints on one model are taken first, so that a node set one
    // model's constraint joins is named by that model, and a constraint on an object several
    // models share is named only where it joined two different ones (sim/docs/process.md 8.3b).
    Roots named(base_group.size());
    for (std::size_t i = 0; i < base_group.size(); ++i)
        if (base_group[i] < base_group.size()) named.join(i, base_group[i]);
    std::vector<const ConfinementJoin*> order;
    for (const ConfinementJoin& j : groups.joins)
        if (j.constraint->models.size() == 1) order.push_back(&j);
    for (const ConfinementJoin& j : groups.joins)
        if (j.constraint->models.size() != 1) order.push_back(&j);
    bool first = true;
    for (const ConfinementJoin* jp : order) {
        const ConfinementJoin& j = *jp;
        std::set<std::size_t> spans;
        for (const std::size_t i : j.nodes)
            if (i < base_group.size()) spans.insert(named.find(i));
        if (spans.size() < 2) continue;  // it joined nothing not joined already
        for (const std::size_t i : j.nodes)
            if (i < base_group.size()) named.join(*spans.begin(), i);
        if (!first) out += "; ";
        first = false;
        out += j.constraint->what + ", so ";
        const std::size_t shown = std::min<std::size_t>(j.nodes.size(), 4);
        for (std::size_t k = 0; k < shown; ++k) {
            if (k) out += (k + 1 == shown && shown == j.nodes.size()) ? " and " : ", ";
            const std::size_t i = j.nodes[k];
            out += i < node_names.size() ? node_names[i] : "node " + std::to_string(i);
        }
        if (j.nodes.size() > shown) out += " and " + std::to_string(j.nodes.size() - shown) + " more";
        out += " share one partition";
    }
    return out;
}

}  // namespace netlab::process
