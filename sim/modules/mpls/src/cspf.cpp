#include "netlab/mpls/cspf.hpp"

#include <algorithm>
#include <limits>

namespace netlab::mpls {

double te_link_cost(const TeLink& link) {
    if (link.te_link_cost.has_value()) return *link.te_link_cost;
    // Unspecified: use the normal IGP link cost, which OSPF derives from the link rate.
    if (link.bandwidth <= 0) return 1.0;
    const double cost = kTeCostReferenceBandwidth / link.bandwidth;
    return cost < 1.0 ? 1.0 : cost;
}

void CspfGraph::add_link(TeLink link) {
    if (link.reservable == 0 && link.bandwidth > 0) link.reservable = link.bandwidth;
    const std::size_t index = links_.size();
    out_[link.from_node].push_back(index);
    links_.push_back(std::move(link));
}

void CspfGraph::add_duplex(const TeLink& link) {
    add_link(link);
    TeLink back = link;
    std::swap(back.from_node, back.to_node);
    std::swap(back.from_addr, back.to_addr);
    add_link(back);
}

void CspfGraph::set_link_state(std::string_view from, std::string_view to, bool up) {
    for (TeLink& l : links_) {
        if ((l.from_node == from && l.to_node == to) || (l.from_node == to && l.to_node == from)) l.up = up;
    }
}

void CspfGraph::set_reservable(std::string_view from, std::string_view to, double reservable) {
    for (TeLink& l : links_) {
        if (l.from_node == from && l.to_node == to) l.reservable = reservable;
    }
}

// Adapted from the reference's per-edge admission test, `cspf_constraint_conformance_check`
// (ospf/cspf_support.ex.c:459-553), which is a switch over the constraint's resource TYPE.
bool CspfGraph::admits(const TeLink& l, const ConstraintInfo& c) const {
    if (!l.up) return false;
    // `case CspfC_Resource_Type_Bandwidth` (:460-467).
    if (c.bandwidth > 0 && l.reservable < c.bandwidth) return false;
    // `case CspfC_Resource_Type_RC_Exclude` (:512-530): any excluded class disqualifies the link.
    if ((l.resource_classes & c.exclude_rc_bit_stream) != 0) return false;
    // The reference has TWO include cases, and they are not the same test:
    // `RC_Include_All` (:469-487) requires `(supported & include) == include`, every bit of the
    // mask, and `RC_Include_Any` (:489-510) requires `(supported & include) != 0`, at least one.
    // `ConstraintInfo::include_all` selects between them. It was recorded as "read by nothing,
    // exactly as in the reference model" -- true of the exported MPLS predicate
    // `mpls_support_rc_constraint_conformance_check`, which only ever does Any, and false of this
    // edge check, which is where the constraint is actually applied (finding M25).
    if (c.include_rc_bit_stream != 0) {
        const std::uint32_t supported = l.resource_classes & c.include_rc_bit_stream;
        if (c.include_all ? supported != c.include_rc_bit_stream : supported == 0) return false;
    }
    // There is deliberately NO per-edge delay test: `case CspfC_Resource_Type_Delay` is an empty
    // `break` at :533-536. The delay bound is a whole-path filter, applied by
    // `cspf_delay_constraint_conformance_check` (:558-632) to a candidate path that already
    // exists, never a pruning rule inside the relaxation (finding M25).
    return true;
}

// `cspf_rte_compute` (ospf/cspf_support.ex.c:118-400) runs the relaxation twice. The first pass
// weights the graph by COST (:231), filters the shortest paths it found through the whole-path
// delay check, and -- when that leaves no candidate -- re-weights the SAME graph by DELAY (:281,
// :306) and filters again (:322-345). Only then does it give up. Reproducing the reference's
// random pick among surviving candidates is refused on determinism grounds and recorded as a
// permanent accepted deviation (finding M25, CONTRACT.md); the two passes are not, and this is
// where they were missing.
std::vector<std::string> CspfGraph::compute(std::string_view src, std::string_view dst, const ConstraintInfo& c,
                                            CspfMetric metric) const {
    constexpr double kInf = std::numeric_limits<double>::infinity();
    last_cost_ = kInf;
    if (links_.empty()) return {};

    double cost = kInf;
    double delay = 0;
    std::vector<std::string> path = relax(src, dst, c, metric, cost, delay);
    // The whole-path delay filter. `cspf_delay_constraint_conformance_check` walks the candidate
    // path's edges, accumulates `link_delay` and fails the path the moment the RUNNING TOTAL
    // passes the bound (:615-627), so the test is on the path's own sum.
    if (!path.empty() && (c.delay <= 0 || delay <= c.delay)) {
        last_cost_ = cost;
        return path;
    }
    // The second pass. A caller that already asked for the delay metric would repeat the first
    // pass exactly, so for that one there is nothing left to try.
    if (metric != CspfMetric::CspfC_Metric_Delay) {
        path = relax(src, dst, c, CspfMetric::CspfC_Metric_Delay, cost, delay);
        if (!path.empty() && (c.delay <= 0 || delay <= c.delay)) {
            last_cost_ = cost;
            return path;
        }
    }
    return {};
}

// One weighted relaxation. `cost_out` is the total of the chosen metric over the path and
// `delay_out` the total of the link delays, which is what the whole-path filter needs.
std::vector<std::string> CspfGraph::relax(std::string_view src, std::string_view dst, const ConstraintInfo& c,
                                          CspfMetric metric, double& cost_out, double& delay_out) const {
    constexpr double kInf = std::numeric_limits<double>::infinity();
    cost_out = kInf;
    delay_out = 0;

    // Ordered maps throughout: the relaxation order, and therefore the path chosen among equals,
    // is a pure function of the graph's contents.
    std::map<std::string, double, std::less<>> dist;
    std::map<std::string, double, std::less<>> delay_sum;
    std::map<std::string, std::string, std::less<>> prev;
    std::map<std::string, bool, std::less<>> done;
    for (const TeLink& l : links_) {
        dist.try_emplace(l.from_node, kInf);
        dist.try_emplace(l.to_node, kInf);
    }
    auto s = dist.find(src);
    if (s == dist.end() || dist.find(dst) == dist.end()) return {};
    s->second = 0;
    delay_sum[std::string(src)] = 0;

    while (true) {
        std::string best;
        double best_d = kInf;
        for (const auto& [node, d] : dist) {
            if (done[node] || d >= best_d) continue;
            best = node;
            best_d = d;
        }
        if (best.empty()) break;
        done[best] = true;
        if (best == dst) break;
        auto it = out_.find(best);
        if (it == out_.end()) continue;
        for (std::size_t index : it->second) {
            const TeLink& l = links_[index];
            if (!admits(l, c)) continue;
            const double next_delay = delay_sum[best] + l.delay;
            const double weight = metric == CspfMetric::CspfC_Metric_Delay ? l.delay : te_link_cost(l);
            const double cand = best_d + weight;
            double& target = dist[l.to_node];
            if (cand < target) {
                target = cand;
                prev[l.to_node] = best;
                delay_sum[l.to_node] = next_delay;
            }
        }
    }

    auto d = dist.find(dst);
    if (d == dist.end() || d->second == kInf) return {};
    cost_out = d->second;
    delay_out = delay_sum.count(std::string(dst)) != 0 ? delay_sum[std::string(dst)] : 0.0;
    std::vector<std::string> path;
    std::string node(dst);
    while (node != src) {
        path.push_back(node);
        auto p = prev.find(node);
        if (p == prev.end()) return {};
        node = p->second;
    }
    std::reverse(path.begin(), path.end());
    return path;
}



std::optional<netaddr::Ipv4Address> CspfGraph::address_of(std::string_view node) const {
    for (const TeLink& l : links_) {
        if (l.to_node == node) return l.to_addr;
    }
    for (const TeLink& l : links_) {
        if (l.from_node == node) return l.from_addr;
    }
    return std::nullopt;
}

}  // namespace netlab::mpls
