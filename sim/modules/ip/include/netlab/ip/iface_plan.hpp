// The part of ip_dispatch's wake-up phase 2 that decides a module's interfaces, their addresses and
// their networks (spec 6.3), as one pure function of the module's configuration (read_config) and
// of its streams (discover_iface_streams). IpDispatch's phase 2 builds its interface table from
// it, and so does whoever needs to know a module's addresses before the run: refport's bridge
// builds the reference's network-wide IP networks table from it (sim/docs/node-models.md, "The IP
// networks table"). PROVENANCE: ours.
#pragma once
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "netlab/ip/config.hpp"
#include "netlab/ip/iface.hpp"
#include "netlab/process/types.hpp"

namespace netlab::ip {

// The (in, out) stream index serving each interface address index, and the one stream each way
// between IP and ip_encap.
using IfaceStreamPair = std::pair<std::int32_t, std::int32_t>;
struct IfaceStreams {
    std::vector<IfaceStreamPair> by_addr_index;
    // Per interface row, what the row's output stream reaches: Dumb when a transmitter, which can
    // do nothing with an ICI, Smart when a module (ARP, a MAC interface), which takes the next hop
    // in one; Unspecified when the row has no tagged output stream. ip/ip_dispatch.pr.c:5176-5191.
    std::vector<IfaceType> type_by_addr_index;
    std::int32_t from_ip_encap = kPortNumInvalid;
    std::int32_t to_ip_encap = kPortNumInvalid;
};
// Reads the IP module's streams the way phase 2 does: a stream carrying `ip addr index` (or `ip
// addr index dest` at the receiving end) serves that interface row, and the first stream each way
// without it is ip_encap's (spec 2, 3.1). KP reads: inside an invocation of a module of the
// network, or process::Network::read_as.
IfaceStreams discover_iface_streams(process::ObjId ip_module);

// One row of `Interface Information` or `Loopback Interfaces`, as phase 2 decides it.
struct PlannedIface {
    const IfaceConfig* row = nullptr;  // into the NodeIpConfig given
    bool logical = false;              // a loopback
    std::int32_t config_row = -1;      // the `Interface Information` row; -1 for a loopback
    std::int32_t addr_index = 0;       // physical rows first, then loopbacks, counting every row
    IfaceStatus status = IfaceStatus::Active;
    std::int32_t in_strm = kPortNumInvalid;
    std::int32_t out_strm = kPortNumInvalid;
    bool has_address = false;          // false for "No IP Address", "Auto Assigned" or empty
    AddressRange primary{};            // 0.0.0.0/32 when there is none
    bool invalid_address = false;      // an address that does not parse: phase 2 warns and drops it
};
// Every row in interface-table order: the `Interface Information` rows, then the loopbacks. A
// configured stream index wins over a discovered one; an Active physical row left with no output
// stream is Unconnected.
std::vector<PlannedIface> plan_interfaces(const NodeIpConfig& cfg, std::span<const IfaceStreamPair> streams);

// A configured address and mask as a prefix: "Class Based" or empty is the address's class, a
// dotted mask or "/len" what it says. The empty prefix when the address does not parse.
netaddr::Ipv4Prefix config_prefix(std::string_view address, std::string_view mask);

}  // namespace netlab::ip
