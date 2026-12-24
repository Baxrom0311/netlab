#include "netlab/atm/attributes.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <utility>

#include "netlab/atm/processes.hpp"
#include "netlab/process/kp.hpp"

namespace netlab::atm::attr {
namespace {

using process::AttrDef;
using process::AttrValue;
using Symbols = std::vector<std::pair<std::string, double>>;

AttrDef a_int(std::string_view name, std::int64_t v, std::string_view units, std::string_view doc,
              Symbols syms = {}) {
    return AttrDef{std::string(name), AttrValue{v}, std::string(units), std::string(doc), std::move(syms)};
}
AttrDef a_dbl(std::string_view name, double v, std::string_view units, std::string_view doc,
              Symbols syms = {}) {
    return AttrDef{std::string(name), AttrValue{v}, std::string(units), std::string(doc), std::move(syms)};
}
Symbols toggle_symbols() { return {{"Disabled", 0.0}, {"Enabled", 1.0}}; }
Symbols scheme_symbols() {
    return {{std::string(scheme_round_robin), 0.0},
            {std::string(scheme_weighted_round_robin), 1.0},
            {std::string(scheme_priority_queuing), 2.0}};
}
// The declared value of `Queuing Scheme`, which is the enumerator's own position.
std::int32_t scheme_code(ServiceScheme s) { return static_cast<std::int32_t>(s); }

std::optional<double> changed_dbl(process::ObjId obj, std::string_view name, double decl) {
    auto v = process::kp::op_ima_obj_attr_get_dbl(obj, name);
    if (!v || *v == decl) return std::nullopt;
    return *v;
}
std::optional<std::int32_t> changed_int(process::ObjId obj, std::string_view name, std::int32_t decl) {
    auto v = process::kp::op_ima_obj_attr_get_int32(obj, name);
    if (!v || *v == decl) return std::nullopt;
    return *v;
}
std::optional<bool> changed_toggle(process::ObjId obj, std::string_view name, bool decl) {
    auto v = process::kp::op_ima_obj_attr_get_toggle(obj, name);
    if (!v || *v == decl) return std::nullopt;
    return *v;
}

// The port queue block, which both models publish because both own a `PortQueueConfig`. The
// thresholds are declared as percentages, which is how the reference states them; the struct
// holds the composed fractions. EFCI and CLP0PPD are plain percentages of the queue size, so for
// those two the declared default is still the shipped fraction times a hundred; the other three
// are the nested percentages of `DiscardPercentages`, which `compose_discard_thresholds` turns
// into the shipped fractions (finding A2, `ams_tm_support.ex.c:1095-1098`). The header's
// static_asserts keep the two statements of the default in step.
void push_queue_block(std::vector<AttrDef>& d, const PortQueueConfig& q) {
    const DiscardPercentages pct{};
    d.push_back(a_int(queue_size, q.capacity_cells, "cells",
                      "the port buffer, in cells, shared by every queue on the port. The "
                      "reference's own default is 10000 cells; this port has always used 1000."));
    d.push_back(a_int(queuing_scheme, scheme_code(q.scheme), "",
                      "how this port's queues are served. Round Robin, the reference's own "
                      "default, and Weighted Round Robin rotate across the service categories and "
                      "differ only in how the VCs inside one category take turns. Priority "
                      "Queuing serves the categories strictly, highest class weight first "
                      "(finding A1).",
                      scheme_symbols()));
    d.push_back(a_dbl(efci_threshold, q.thresholds.efci * 100.0, "%Q Size",
                      "occupancy above which a user cell leaving this port has its EFCI bit set; "
                      "100 disables marking. The reference's own default is 50%.",
                      {{"Disabled", 100.0}}));
    d.push_back(a_dbl(clp0_epd_threshold, pct.clp0_epd, "%(CLP0PPD-CLP1EPD)",
                      "the point at which a whole CLP=0 AAL5 PDU is given up from its first cell, "
                      "as a percentage of the band between CLP1EPD and CLP0PPD and measured up "
                      "from CLP1EPD, which is how the reference nests it. The shipped 90% of the "
                      "band between 80% and 100% is 98% of the buffer."));
    d.push_back(a_dbl(clp1_epd_threshold, pct.clp1_epd, "%CLP0PPD",
                      "the same for a CLP=1 PDU, which is given up earlier. A percentage of "
                      "CLP0PPD, not of the buffer: the shipped 80% of a CLP0PPD of 100% is 80% of "
                      "the buffer."));
    d.push_back(a_dbl(clp0_ppd_threshold, pct.clp0_ppd, "%Q Size",
                      "occupancy at which the rest of a CLP=0 PDU that has already lost a cell is "
                      "dropped, keeping the cell that carries the AUU bit. The shipped 100 means "
                      "only a genuinely full buffer starts partial packet discard; the reference's "
                      "own default is 87.5%."));
    d.push_back(a_dbl(clp1_ppd_threshold, pct.clp1_ppd, "%(CLP0EPD-CLP1EPD)",
                      "the same for a CLP=1 PDU, as a percentage of the band between CLP1EPD and "
                      "CLP0EPD and measured up from CLP1EPD. The nesting is what keeps it below "
                      "CLP0EPD, so a damaged CLP=1 PDU's tail always goes before a fresh CLP=0 PDU "
                      "is given up. The reference's own default is 50%."));
}

void apply_queue_block(process::ObjId module, PortQueueConfig& q, const PortQueueConfig& decl) {
    if (auto v = changed_int(module, queue_size, static_cast<std::int32_t>(decl.capacity_cells))) {
        if (*v > 0) q.capacity_cells = static_cast<std::uint32_t>(*v);
    }
    if (auto v = changed_int(module, queuing_scheme, scheme_code(decl.scheme))) {
        switch (*v) {
            case 1: q.scheme = ServiceScheme::WeightedRoundRobin; break;
            case 2: q.scheme = ServiceScheme::PriorityQueuing; break;
            default: q.scheme = ServiceScheme::RoundRobin; break;
        }
    }
    // EFCI is a plain percentage of the queue size and keeps its own line.
    if (auto v = changed_dbl(module, efci_threshold, decl.thresholds.efci * 100.0)) {
        q.thresholds.efci = *v / 100.0;
    }

    // The four CLP thresholds are one nested set, not four independent numbers: moving any one of
    // them moves every threshold below it. So they are read together, against the percentages the
    // model declared, and composed in a single step -- and only when at least one has actually
    // been changed, so that the override rule still leaves a programmatically built
    // `DiscardThresholds` alone. Finding A2, `ams_tm_support.ex.c:1095-1098`.
    DiscardPercentages p;
    bool moved = false;
    const auto leaf = [&](std::string_view name, double& out) {
        if (auto v = changed_dbl(module, name, out)) {
            out = *v;
            moved = true;
        }
    };
    leaf(clp0_ppd_threshold, p.clp0_ppd);
    leaf(clp1_epd_threshold, p.clp1_epd);
    leaf(clp0_epd_threshold, p.clp0_epd);
    leaf(clp1_ppd_threshold, p.clp1_ppd);
    if (moved) {
        const DiscardThresholds t = compose_discard_thresholds(p);
        q.thresholds.clp0_ppd = t.clp0_ppd;
        q.thresholds.clp1_epd = t.clp1_epd;
        q.thresholds.clp0_epd = t.clp0_epd;
        q.thresholds.clp1_ppd = t.clp1_ppd;
    }
}

}  // namespace

const std::vector<AttrDef>& switch_attribute_defs() {
    static const std::vector<AttrDef> defs = [] {
        const SwitchSetup s{};
        std::vector<AttrDef> d;
        d.push_back(a_dbl(vp_lookup_delay, s.delays.vp_lookup.seconds(), "sec",
                          "the delay a cell switched on its virtual path alone is held for before "
                          "it reaches an output queue. The default is the reference's declared "
                          "1e-11 s; at zero no extra event is created and the cell is handled on "
                          "arrival."));
        d.push_back(a_dbl(vc_lookup_delay, s.delays.vc_lookup.seconds(), "sec",
                          "the same for a cell switched on its virtual channel, which the "
                          "reference charges separately because it is the costlier lookup; the "
                          "default is the reference's declared 1e-10 s"));
        d.push_back(a_dbl(switching_speed, kSwitchingSpeedUnspecified, "cells/sec",
                          "how many cells the fabric can move per second. Every cell is held for "
                          "the reciprocal of this, on top of its lookup delay. The declared "
                          "default is -1, the reference's \"unspecified\", which means no fabric "
                          "delay at all."));
        // The port block is the default for every port of this switch; a scenario that wants one
        // port configured differently from the rest still has to say so through `SwitchSetup`.
        push_queue_block(d, PortQueueConfig{});
        return d;
    }();
    return defs;
}

const std::vector<AttrDef>& uni_attribute_defs() {
    static const std::vector<AttrDef> defs = [] {
        const HostSetup s{};
        std::vector<AttrDef> d;
        push_queue_block(d, s.port.queues);
        d.push_back(a_int(strict_vc_mapping, s.strict_mapping ? 1 : 0, "",
                          "with a strict mapping an SDU whose next hop is in neither the static "
                          "table nor a default connection is dropped; without it the first "
                          "connection is used, which is what a point-to-point PVC wants",
                          toggle_symbols()));
        d.push_back(a_dbl(reassembly_timeout, s.reassembly_timeout.seconds(), "sec",
                          "how long an incomplete AAL5 reassembly context is kept before its "
                          "cells are given up"));
        d.push_back(a_int(aal5_cpcs_uu, s.aal5.cpcs_uu, "",
                          "the CPCS user-to-user octet this host puts in the AAL5 trailer"));
        d.push_back(a_int(aal5_cpi, s.aal5.cpi, "", "the common part indicator octet of the trailer"));
        d.push_back(a_dbl(segmentation_rate, s.segmentation_rate, "segments/sec",
                          "how fast the SAR releases cells to the port. At or below zero each "
                          "connection is paced by its own PCR instead, which is what the "
                          "reference does (finding A6); a connection that declares no PCR either "
                          "is not paced at all.",
                          {{"Use PCR", 0.0}}));
        return d;
    }();
    return defs;
}

void apply_switch_overrides(process::ObjId module, SwitchSetup& setup) {
    const SwitchSetup decl{};
    if (auto v = changed_dbl(module, vp_lookup_delay, decl.delays.vp_lookup.seconds())) {
        setup.delays.vp_lookup = SimTime::from_seconds(*v);
    }
    if (auto v = changed_dbl(module, vc_lookup_delay, decl.delays.vc_lookup.seconds())) {
        setup.delays.vc_lookup = SimTime::from_seconds(*v);
    }
    // A7: the attribute is a rate and the state variable is a delay, so the conversion happens
    // here, exactly where `ams_atm_sw_configure` does it. A speed at or below zero is the
    // reference's unspecified and leaves the delay at zero rather than dividing by it.
    if (auto v = changed_dbl(module, switching_speed, kSwitchingSpeedUnspecified)) {
        setup.delays.fabric = *v > 0.0 ? SimTime::from_seconds(1.0 / *v) : SimTime{};
    }
    // The declared port block is the default for every port, so an attribute moved off its
    // default is applied to each of them; one left alone leaves every port's own setting intact.
    for (SwitchPortConfig& p : setup.ports) apply_queue_block(module, p.queues, PortQueueConfig{});
}

void apply_uni_overrides(process::ObjId module, HostSetup& setup) {
    const HostSetup decl{};
    apply_queue_block(module, setup.port.queues, decl.port.queues);
    if (auto v = changed_toggle(module, strict_vc_mapping, decl.strict_mapping)) {
        setup.strict_mapping = *v;
    }
    if (auto v = changed_dbl(module, reassembly_timeout, decl.reassembly_timeout.seconds())) {
        setup.reassembly_timeout = SimTime::from_seconds(*v);
    }
    if (auto v = changed_int(module, aal5_cpcs_uu, static_cast<std::int32_t>(decl.aal5.cpcs_uu))) {
        setup.aal5.cpcs_uu = static_cast<std::uint32_t>(*v);
    }
    if (auto v = changed_int(module, aal5_cpi, static_cast<std::int32_t>(decl.aal5.cpi))) {
        setup.aal5.cpi = static_cast<std::uint32_t>(*v);
    }
    if (auto v = changed_dbl(module, segmentation_rate, decl.segmentation_rate)) {
        setup.segmentation_rate = *v;
    }
}

}  // namespace netlab::atm::attr
