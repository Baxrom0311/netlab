#include "netlab/mpls/node.hpp"

#include <charconv>
#include <string>

namespace netlab::mpls {

void TeResources::configure(std::int32_t iface, TeIfaceInfo info) { ifaces_[iface] = info; }

TeIfaceInfo* TeResources::iface(std::int32_t index) {
    auto it = ifaces_.find(index);
    return it == ifaces_.end() ? nullptr : &it->second;
}

const TeIfaceInfo* TeResources::iface(std::int32_t index) const {
    auto it = ifaces_.find(index);
    return it == ifaces_.end() ? nullptr : &it->second;
}

bool TeResources::reserve(std::int32_t index, double bandwidth) {
    TeIfaceInfo* i = iface(index);
    if (i == nullptr) return false;
    if (bandwidth <= 0) return true;  // no reservation at all
    // There is NO per-flow gate on the traffic-engineering path. `ip_te_resource_avail_check`
    // (`ip/ip_te_support.ex.c:295-328`) switches on exactly two resource types, Bandwidth and
    // Delay, and answers `default: FRET (OPC_COMPCODE_FAILURE)` for anything else -- it compares
    // the request against `avail_bw` and nothing more.
    //
    // The reference's `Maximum Bandwidth Per Flow` is real, but it lives somewhere else and means
    // something else. It is read at exactly one site in the installation
    // (`rsvp/rsvp_support.ex.c:1241`), where the ABSOLUTE bit/s it resolves to is computed and then
    // thrown away -- only `max_reservable_bandwidth_per_flow_percent` is stored (`:1282`). That
    // percentage is consumed by classical-RSVP QUEUE admission in `ip/ip_output_iface.pr.c:1867`,
    // which compares a Tspec's bucket rate against a percentage of the PHYSICAL LINK rate and
    // answers `IP_IFACE_INSUFF_WEIGHT`. So the cap applies to an RSVP queue's weight on the output
    // interface, not to a TE reservation, and it is a fraction of the link rate rather than of the
    // reservable pool. We had put it in the TE reservation path, which is the wrong check in the
    // wrong module against the wrong base. Finding M22. When classical-RSVP queue admission is
    // modelled it belongs there, as a percentage.
    if (i->reserved + bandwidth > i->max_reservable) return false;
    i->reserved += bandwidth;
    return true;
}

void TeResources::free(std::int32_t index, double bandwidth) {
    TeIfaceInfo* i = iface(index);
    if (i == nullptr || bandwidth <= 0) return;
    i->reserved -= bandwidth;
    if (i->reserved < 0) i->reserved = 0;
}

double TeResources::available(std::int32_t index) const {
    const TeIfaceInfo* i = iface(index);
    if (i == nullptr) return 0;
    const double left = i->max_reservable - i->reserved;
    return left > 0 ? left : 0;
}

double rsvp_max_reservable_bw_get(std::string_view bw_str, double link_bw, double* bw_percent) {
    double number = 0;
    std::string_view digits = bw_str;
    const std::size_t pct = bw_str.find('%');
    const bool is_percent = pct != std::string_view::npos;
    if (is_percent) digits = bw_str.substr(0, pct);
    while (!digits.empty() && (digits.front() == ' ' || digits.front() == '\t')) digits.remove_prefix(1);
    while (!digits.empty() && (digits.back() == ' ' || digits.back() == '\t')) digits.remove_suffix(1);
    const std::string text(digits);
    const char* first = text.data();
    const char* last = text.data() + text.size();
    if (std::from_chars(first, last, number).ec != std::errc{}) number = 0;

    if (is_percent) {
        if (bw_percent != nullptr) *bw_percent = number;
        return number * link_bw / 100.0;
    }
    if (bw_percent != nullptr) *bw_percent = link_bw > 0 ? number / link_bw * 100.0 : 0;
    return number;
}

bool NodeData::mpls_enabled_on(std::int32_t iface) const {
    auto it = ifaces.find(iface);
    return it != ifaces.end() && it->second.status;
}

bool NodeData::ldp_enabled_on(std::int32_t iface) const {
    auto it = ifaces.find(iface);
    return it != ifaces.end() && it->second.ldp_status;
}

// See the declaration in node.hpp: adapted from `rsvp_mpls_get_valid_route_for_lsp`
// (rsvp/rsvp.pr.c:11578-11643) and `mpls_ldp_mgr_get_valid_route`
// (mpls/mpls_ldp_mgr.pr.c:3120-3188).
const RouteInfo* get_valid_route(const PathObject& lsp, LspRuntime& rt) {
    if (lsp.routes.empty()) return nullptr;
    // The retry walk is seeded here, at the first SELECTION, because that is where the index is
    // first read; both retry functions seed it again and find it already set.
    if (!rt.retry_state_set) {
        rt.next_attempt_rte = lsp.attrs.next_attempt_rte;
        rt.attempts_left = lsp.attrs.max_attempts;
        rt.retry_state_set = true;
    }
    const std::size_t size = lsp.routes.size();
    // `for (route_index = *next_attempt_rte_ptr; route_index < routes_list_size; route_index++)`:
    // the SCAN does not wrap -- only the stored index does -- so an index past the end returns
    // nil, which is the reference's "this LSP cannot be routed per configuration". Ours used to
    // clamp the index to the last route instead.
    for (std::size_t route_index = rt.next_attempt_rte; route_index < size; ++route_index) {
        // The hop-validity test goes here; see the declaration.
        rt.next_attempt_rte = route_index + 1 == size ? 0 : route_index + 1;
        return &lsp.routes[route_index];
    }
    return nullptr;
}

bool NodeData::any_ldp_iface() const {
    for (const auto& [index, info] : ifaces) {
        (void)index;
        if (info.ldp_status) return true;
    }
    return false;
}

}  // namespace netlab::mpls
