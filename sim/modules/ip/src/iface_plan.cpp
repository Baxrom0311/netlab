// PROVENANCE: ours. Factored out of ip_dispatch's phase 2 (src/dispatch.cpp) on 2026-12-24, so that
// the bridge's build of the reference's IP networks table before the run and phase 2 itself
// decide a module's interfaces by one procedure (include/netlab/ip/iface_plan.hpp).
#include "netlab/ip/iface_plan.hpp"

#include "netlab/process/module.hpp"

#include "netlab/process/kp.hpp"

namespace netlab::ip {

using namespace netlab::process;
using namespace netlab::process::kp;

namespace {

netaddr::Ipv4Prefix config_prefix_impl(std::string_view address, std::string_view mask) {
    auto a = netaddr::Ipv4Address::parse(address);
    if (!a) return netaddr::Ipv4Prefix{};
    if (mask == "Class Based" || mask.empty()) {
        return netaddr::Ipv4Prefix{*a, a->classful_prefix_length()};
    }
    if (auto m = netaddr::Ipv4Address::parse(mask)) {
        if (auto p = netaddr::Ipv4Prefix::from_mask(*a, *m)) return *p;
    }
    // "/len" form.
    if (mask.starts_with("/")) {
        const auto len = mask.substr(1);
        unsigned v = 0;
        for (char c : len) {
            if (c < '0' || c > '9') return netaddr::Ipv4Prefix{};
            v = v * 10 + static_cast<unsigned>(c - '0');
        }
        return netaddr::Ipv4Prefix{*a, v};
    }
    return netaddr::Ipv4Prefix{*a, a->classful_prefix_length()};
}

IfaceStatus status_from(std::string_view s) {
    if (s == "Shutdown") return IfaceStatus::Shutdown;
    if (s == "Loopback") return IfaceStatus::Loopback;
    if (s == "Tunnel") return IfaceStatus::Tunnel;
    if (s == "Unconnected") return IfaceStatus::Unconnected;
    if (s == "Group") return IfaceStatus::Group;
    return IfaceStatus::Active;
}

}  // namespace

netaddr::Ipv4Prefix config_prefix(std::string_view address, std::string_view mask) {
    return config_prefix_impl(address, mask);
}

IfaceStreams discover_iface_streams(ObjId ip_module) {
    IfaceStreams out;
    auto& by_index = out.by_addr_index;
    // The stream that reaches an interface carries the `ip addr index` extended attribute, which
    // names the `Interface Information` row it serves (spec 3.1); everything else that is not an
    // interface stream is the single `ip_encap` neighbour (spec 2).
    const int in_count = op_topo_assoc_count(ip_module, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_STRM).value_or(0);
    for (int k = 0; k < in_count; ++k) {
        auto strm = op_topo_assoc(ip_module, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_STRM, k);
        if (!strm) continue;
        auto index = op_ima_obj_attr_get_int32(*strm, "dest stream");
        if (!index) continue;
        // The receiving end of a stream names its row in `ip addr index dest` when the two ends
        // belong to different interface tables (a stream between two IP modules); inside one
        // node the single `ip addr index` attribute serves both ends.
        const bool tagged = op_ima_obj_attr_exists(*strm, "ip addr index dest").value_or(false) ||
                            op_ima_obj_attr_exists(*strm, "ip addr index").value_or(false);
        if (tagged) {
            const auto row = op_ima_obj_attr_get_int32(*strm, "ip addr index dest")
                                 .value_or(op_ima_obj_attr_get_int32(*strm, "ip addr index").value_or(-1));
            if (row >= 0) {
                if (static_cast<std::size_t>(row) >= by_index.size()) {
                    by_index.resize(static_cast<std::size_t>(row) + 1,
                                          {kPortNumInvalid, kPortNumInvalid});
                }
                by_index[static_cast<std::size_t>(row)].first = *index;
            }
            continue;
        }
        if (out.from_ip_encap == kPortNumInvalid) out.from_ip_encap = *index;
    }
    const int out_count = op_topo_assoc_count(ip_module, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM).value_or(0);
    for (int k = 0; k < out_count; ++k) {
        auto strm = op_topo_assoc(ip_module, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM, k);
        if (!strm) continue;
        auto index = op_ima_obj_attr_get_int32(*strm, "src stream");
        if (!index) continue;
        if (op_ima_obj_attr_exists(*strm, "ip addr index").value_or(false)) {
            const auto row = op_ima_obj_attr_get_int32(*strm, "ip addr index").value_or(-1);
            if (row >= 0) {
                if (static_cast<std::size_t>(row) >= by_index.size()) {
                    by_index.resize(static_cast<std::size_t>(row) + 1,
                                          {kPortNumInvalid, kPortNumInvalid});
                }
                by_index[static_cast<std::size_t>(row)].second = *index;
                // The reference asks what is on the other side of the stream: a transmitter is
                // "regarded as dumb", any other module is "assumed to be smart enough" to take the
                // ICI (ip/ip_dispatch.pr.c:5176-5191). Our row's `interface type` is no reference
                // attribute. Here the stream decides when it reaches ARP, which makes the
                // interface Smart; anywhere else the row's type stands, because this product wires
                // IP to stand-ins the reference has no form of -- another node's IP in every
                // validation case, a test's wire tap -- and the whole rule made those Smart and
                // moved them (finding K175).
                auto& types = out.type_by_addr_index;
                if (static_cast<std::size_t>(row) >= types.size())
                    types.resize(static_cast<std::size_t>(row) + 1, IfaceType::Unspecified);
                bool to_arp = false;
                if (auto dst = op_topo_assoc(*strm, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_MODULE, 0))
                    if (auto mod = op_kp_module_of(*dst); mod && *mod != nullptr)
                        to_arp = (*mod)->attrs().process_model == "ip_arp_v4";
                types[static_cast<std::size_t>(row)] =
                    to_arp ? IfaceType::Smart : IfaceType::Unspecified;
            }
            continue;
        }
        if (out.to_ip_encap == kPortNumInvalid) out.to_ip_encap = *index;
    }
    return out;
}

std::vector<PlannedIface> plan_interfaces(const NodeIpConfig& cfg, std::span<const IfaceStreamPair> streams) {
    std::vector<PlannedIface> out;
    out.reserve(cfg.interfaces.size() + cfg.loopbacks.size());
    std::int32_t addr_index = 0;
    auto add_rows = [&](const std::vector<IfaceConfig>& rows, bool logical) {
        std::int32_t row_index = -1;
        for (const IfaceConfig& c : rows) {
            ++row_index;
            PlannedIface p;
            p.row = &c;
            p.logical = logical;
            p.config_row = logical ? -1 : row_index;
            p.status = logical ? IfaceStatus::Loopback : status_from(c.status);
            p.addr_index = addr_index++;
            p.in_strm = c.in_stream;
            p.out_strm = c.out_stream;
            if (static_cast<std::size_t>(p.addr_index) < streams.size()) {
                const auto& [in_strm, out_strm] = streams[static_cast<std::size_t>(p.addr_index)];
                if (p.in_strm == kPortNumInvalid) p.in_strm = in_strm;
                if (p.out_strm == kPortNumInvalid) p.out_strm = out_strm;
            }
            if (c.address == "No IP Address" || c.address == "Auto Assigned" || c.address.empty()) {
                p.has_address = false;
                // "No IP Address" becomes 0.0.0.0/255.255.255.255 (spec 6.3).
                p.primary = AddressRange{netaddr::Ipv4Address::unspecified(),
                                         netaddr::Ipv4Prefix::host(netaddr::Ipv4Address::unspecified())};
            } else if (auto a = netaddr::Ipv4Address::parse(c.address)) {
                p.has_address = true;
                p.primary = AddressRange{*a, config_prefix_impl(c.address, c.subnet_mask)};
            } else {
                p.invalid_address = true;
                out.push_back(p);
                continue;
            }
            // An Active physical interface with no usable stream is Unconnected (spec 6.3).
            if (!logical && p.status == IfaceStatus::Active && p.out_strm == kPortNumInvalid) {
                p.status = IfaceStatus::Unconnected;
            }
            out.push_back(p);
        }
    };
    add_rows(cfg.interfaces, false);
    add_rows(cfg.loopbacks, true);
    return out;
}

}  // namespace netlab::ip
