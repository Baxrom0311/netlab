// ref_ip_support.cpp -- the model-support procedures ref/src/ip_encap_v4.pr.c calls, over this
// product's own layers.
//
// PROVENANCE: ours. Nothing here is copied from the reference. The names, signatures and types
// come from the reference's own headers in ../ref/include (ip_addr_v4.h, ip_dgram_sup.h,
// oms_pr.h, oms_tan.h, ip_higher_layer_proto_reg_sup.h, ip_notif_log_support.h), which ARE the
// reference's, verbatim. The reference's own implementations of these procedures live in
// ip/ip_addr_v4.ex.c, ip/ip_dgram_sup.ex.c, ip/ip_higher_layer_proto_reg_sup.ex.c,
// ip/ip_notif_log_support.ex.c, utilities/oms/oms_pr.ex.c and utilities/oms/oms_tan.ex.c --
// 15 708 lines whose own port is a separate decision (ip_addr_v4.ex.c alone raises 17 diagnostics
// under this project's warning set; see ../CMakeLists.txt).
//
// Same three rules as opnet_c_shim.cpp: translate what this product has, abort by name on what it
// has not, introduce no ordering or rng draw of its own.

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include "netlab/ip/encap_support.hpp"
#include "netlab/ip/formats.hpp"
#include "netlab/ip/module_data.hpp"
#include "netlab/process/kp.hpp"
#include "netlab/udp/formats.hpp"
#include "netlab/refport/ip_bridge.hpp"
#include "netlab/refport/ref_state.hpp"
#include "netlab/refport/unimplemented.hpp"
#include "ip_rte_bridge.h"
#include "struct_fields.hpp"

extern "C" {
#include "opnet.h"
#include "prg.h"
#include "ip_addr_v4.h"
#include "ip_dgram_sup.h"
#include "ip_higher_layer_proto_reg_sup.h"
#include "ip_notif_log_support.h"
#include "ip_rte_v4.h"
#include "oms_pr.h"
#include "oms_auto_addr_support.h"
#include "oms_tan.h"
#include "nato.h"
#include "ip_support.h"
#include "ref_ip_rte_view.h"
}

namespace kp = netlab::process::kp;
namespace np = netlab::process;

// PR #207 made ::Objid signed, which is what p_objid_type.h:30-31 says it is. Every crossing of the
// C/C++ seam is therefore a signedness change, and GCC's -Wsign-conversion does not flag an
// implicit one here while Clang's does -- #207 found 54 such sites in opnet_c_shim.cpp that GCC
// reported as zero. This file arrived after that sweep, so its seven were missed and Clang on main
// went red again. Same remedy as #207: say the conversion, so both compilers and a reader see it.
constexpr np::ObjId oid(::Objid v) noexcept { return static_cast<np::ObjId>(v); }
constexpr ::Objid cid(np::ObjId v) noexcept { return static_cast<::Objid>(v); }
namespace npk = netlab::packet;
namespace oms = netlab::process::oms;

namespace {
// ---- ip_addr_v4.h -------------------------------------------------------------------------
// Nothing here. The whole of this header's implementation is the reference's own
// ref/src/ip_addr_v4.ex.c: 115 procedures and the globals InetI_Invalid_Addr,
// InetI_Broadcast_v4_Addr, InetI_Default_v4_Addr, InetI_Invalid_v4_Addr, InetI_Addr_Range_Invalid
// and the five standard IPv6 multicast addresses. The six procedures this file used to write for
// itself -- inet_address_from_ipv4_address_create, inet_address_mem_alloc,
// inet_address_ptr_is_multicast, inet_address_ptr_print, inet_ipv6_address_ptr_copy and
// inet_address_ici_field_print, two of them `unimplemented` aborts -- are the reference's now.
//
// The package has an initialiser, ip_address_pkg_init, which fills those globals and defines the
// four pool-memory handles and the one categorised handle it allocates from. The reference calls
// it from ip_dispatch.pr.c, which this product does not port, so it is called here on first use of
// anything in this file that reads one of those globals. Once per process is what the reference
// gets too: the handles and the globals are file-scope in ip_addr_v4.ex.c.
// Once per IMAGE of the reference's statics, not once per process (finding K50): when a Network
// begins on a fresh image the handles and the globals are nil again, and a flag of ours that still
// said "done" left ip_encap_v4 allocating from OPC_PMO_INVALID -- measured, it was the first thing
// the reset broke.
void ip_addr_pkg_ready() {
    static std::mutex mu;
    static std::uint64_t done_for = 0;  // epochs start at 1
    std::lock_guard lk(mu);
    const std::uint64_t now = netlab::refport::reference_state_epoch();
    if (done_for == now) return;
    ::ip_address_pkg_init();
    done_for = now;
}

using netlab::refport::unimplemented;

npk::Packet* pk(::Packet* p) { return reinterpret_cast<npk::Packet*>(p); }
::Packet* cpk(npk::Packet* p) { return reinterpret_cast<::Packet*>(p); }

// A registry handle as the reference holds it: an opaque pointer. OmsT_Pr_Handle is
// `OmsT_Pr_Process_Record*` and the reference never looks inside it, so the record carries ours.
// One box per distinct ProHandle, interned and owned here, because oms_pr_process_discover hands
// a handle out on every call and the reference's models never give one back -- a box per call
// would grow without bound in a long run. The table is keyed by the handle and read only for
// identity, so it reaches no ordering and no result.
struct HandleBox {
    np::ProHandle h;
};
std::map<np::ProHandle, std::unique_ptr<HandleBox>>& handle_boxes() {
    static std::map<np::ProHandle, std::unique_ptr<HandleBox>> t;
    return t;
}
std::mutex& handle_boxes_mutex() {
    static std::mutex m;
    return m;
}
::OmsT_Pr_Handle box(np::ProHandle h) {
    std::lock_guard lk(handle_boxes_mutex());
    auto& slot = handle_boxes()[h];
    if (!slot) slot = std::make_unique<HandleBox>(HandleBox{h});
    return reinterpret_cast<::OmsT_Pr_Handle>(slot.get());
}
np::ProHandle unbox(::OmsT_Pr_Handle p) {
    return p == nullptr ? np::ProHandle{} : reinterpret_cast<const HandleBox*>(p)->h;
}

std::string_view sv(const char* s) { return s == nullptr ? std::string_view{} : std::string_view{s}; }
// The inverse of ip_dgram_fields_set, for the reference's `access` form. DECAP
// (ip_encap_v4.pr.c:726-800) dereferences the pointer sixteen times and every one is a READ, so
// the struct can be built on access out of the packet's own named fields; nothing opaque is
// stored. The buffer is this materialiser's, as the reference's `access` contract says (the field
// stays in the packet and the model must not free it), and it stays valid until the next access of
// the same field on the same thread.
void* ip_dgram_fields_materialise(const npk::Packet& p, std::string_view) {
    static thread_local ::IpT_Dgram_Fields held;
    auto d = netlab::ip::dgram_get(p);
    if (!d) return nullptr;
    ip_addr_pkg_ready();
    const auto inet = [](netlab::netaddr::Ipv4Address a) {
        return ::inet_address_from_ipv4_address_create(a.value());
    };
    std::memset(&held, 0, sizeof(held));
    held.orig_len = static_cast<int>(d->orig_len);
    held.frag_len = static_cast<int>(d->frag_len);
    held.ident = static_cast<int>(d->ident);
    held.ttl = d->ttl;
    held.src_addr = inet(d->src);
    held.dest_addr = inet(d->dest);
    held.next_addr = inet(d->next_addr);
    held.tunnel_end_addr = InetI_Invalid_Addr;
    held.net_addr_tunneled = InetI_Invalid_Addr;
    held.protocol = d->protocol;
    held.tos = static_cast<int>(d->tos);
    held.offset = static_cast<int>(d->offset);
    held.CE = d->ce ? 1 : 0;
    held.ECT = d->ect ? 1 : 0;
    held.DF = d->df ? 1 : 0;
    held.frag = d->frag ? 1 : 0;
    held.connection_class = static_cast<int>(d->connection_class);
    held.original_size = static_cast<::OpT_Packet_Size>(d->original_size);
    held.options_field_set = d->options_set ? 1 : 0;
    held.icmp_type = d->icmp_type;
    held.encap_count = static_cast<int>(d->encap_count);
    return &held;
}

// ip_rte_ind_v4 declares ONE attribute, `rte_info_fields`, and this product declares it as a
// 64-bit handle rather than a pointer (ip/formats.cpp, spec 20.24). The reference sets the
// attribute from a struct it allocated and DECAP reads it back and destroys it, so the seam keeps
// the struct beside the ICI under the handle it mints and hands DECAP a fresh copy to destroy.
// Only the eight members DECAP reads are carried; a member no model has asked for yet keeps the
// create procedure's value, so that nothing invents a plausible zero for it.
struct RteIndFields {
    ::InetT_Address interface_received{};
    int major_port_received = -1;
    int minor_port_received = 0;
    int intf_recvd_index = 0;
    int mtu = 0;
    double iface_load = 0;
    double iface_speed = 0;
    double iface_reliability = 1.0;
};

std::mutex& rte_ind_mutex() {
    static std::mutex m;
    return m;
}
std::map<std::int64_t, RteIndFields>& rte_ind_table() {
    static std::map<std::int64_t, RteIndFields> t;
    return t;
}

bool rte_ind_store(npk::Ici& ic, std::string_view attr, const void* fdstruct) {
    const auto* src = static_cast<const ::IpT_Rte_Ind_Ici_Fields*>(fdstruct);
    if (src == nullptr) return false;
    RteIndFields held;
    held.interface_received = src->interface_received;
    held.major_port_received = src->major_port_received;
    held.minor_port_received = src->minor_port_received;
    held.intf_recvd_index = src->intf_recvd_index;
    held.mtu = src->mtu;
    held.iface_load = src->iface_load;
    held.iface_speed = src->iface_speed;
    held.iface_reliability = src->iface_reliability;
    const std::int64_t handle = netlab::refport::next_struct_handle();
    {
        const std::lock_guard lk(rte_ind_mutex());
        auto& table = rte_ind_table();
        table[handle] = held;
        // Bounded. The reference frees the struct when the ICI holding it is destroyed, and this
        // seam cannot see that moment: a packet owns its ICI by value here and destroys it with
        // itself. So the oldest entries of the SAME module are dropped once it has more than this
        // many live, which is deterministic because the handles of one module are monotonic in its
        // own event order. 256 is far more than any read pattern the reference supports -- DECAP
        // reads the struct once, within the delivery that carried it (ip_encap_v4.pr.c:755-781).
        constexpr std::size_t kPerModule = 256;
        const std::int64_t module_hi = handle & ~std::int64_t{0xFFFFFFFF};
        auto first = table.lower_bound(module_hi);
        const auto last = table.lower_bound(module_hi + (std::int64_t{1} << 32));
        auto live = static_cast<std::size_t>(std::distance(first, last));
        while (live > kPerModule) {
            first = table.erase(first);
            --live;
        }
    }
    return kp::op_ici_attr_set_int64(ic, attr, handle).has_value();
}

void* rte_ind_materialise(const npk::Ici& ic, std::string_view attr) {
    auto v = kp::op_ici_attr_get(ic, attr);
    if (!v) return netlab::refport::ici_struct_unbuildable();
    const auto* h = std::get_if<std::int64_t>(&*v);
    if (h == nullptr) return netlab::refport::ici_struct_unbuildable();
    // Handle 0 is what the attribute holds until rte_ind_store writes one: nil, which is what
    // the reference reads from `rte_info_fields@structure@@` unwritten (finding K2).
    if (*h == 0) return nullptr;
    RteIndFields held;
    {
        const std::lock_guard lk(rte_ind_mutex());
        const auto it = rte_ind_table().find(*h);
        // A handle whose record has been dropped is not nil: the get fails, as it always has.
        if (it == rte_ind_table().end()) return netlab::refport::ici_struct_unbuildable();
        held = it->second;
    }
    auto* out = ip_rte_ind_ici_fdstruct_create();
    if (out == OPC_NIL) return netlab::refport::ici_struct_unbuildable();
    out->interface_received = held.interface_received;
    out->major_port_received = held.major_port_received;
    out->minor_port_received = held.minor_port_received;
    out->intf_recvd_index = held.intf_recvd_index;
    out->mtu = held.mtu;
    out->iface_load = held.iface_load;
    out->iface_speed = held.iface_speed;
    out->iface_reliability = held.iface_reliability;
    return out;
}

// The indication OUR IP hands up (ip/src/forwarding.cpp, deliver_to_higher_layer) is not the
// reference's. The reference's ip_dispatch leaves `ip_rte_ind_v4` on the datagram, whose
// `rte_info_fields` points at its routing record; ours copies the values a higher layer reads into
// an `ip_encap_ind_v4` ICI instead, because a module may not follow a pointer into another's
// memory in a partitioned run (deviation 20.27 of sim/docs/spec-ip-icmp.md). The reference's
// ip_encap_v4 DECAP asks that ICI for `rte_info_fields` (ip_encap_v4.pr.c:754-755) and reads eight
// members through what it gets (:758-778). Unregistered, the get failed, the pointer stayed null and
// DECAP dereferenced it: every datagram our IP delivered to the reference's encap crashed the run
// (finding T21, found 2026-12-23 by the first document whose IP host RECEIVES - sim/docs/ns3dev.md).
// So the struct is materialised from the ICI's own fields, exactly the eight DECAP reads; nothing
// ever sets `rte_info_fields` on this format, and a set is refused.
bool encap_ind_rte_store(npk::Ici&, std::string_view, const void*) {
    unimplemented("op_ici_attr_set (rte_info_fields on ip_encap_ind_v4: our IP's indication carries values)");
}

void* encap_ind_rte_materialise(const npk::Ici& ic, std::string_view) {
    // Never nil: this indication carries the eight values themselves, so there is always a struct.
    auto* out = ip_rte_ind_ici_fdstruct_create();
    if (out == OPC_NIL) return netlab::refport::ici_struct_unbuildable();
    ip_addr_pkg_ready();
    // An attribute nobody wrote keeps what ip_rte_ind_ici_fdstruct_create put in the struct, as it
    // did while the get of one failed. The get now answers 0 for it (finding K2), and a 0 nobody
    // meant is not the creator's value, so this seam asks the ICI whether the attribute was
    // written (packet::Ici::attr_is_written, a question of ours).
    const auto i64 = [&](std::string_view a, std::int64_t dflt) {
        return ic.attr_is_written(a) ? kp::op_ici_attr_get_int64(ic, a).value_or(dflt) : dflt;
    };
    const auto i32 = [&](std::string_view a, int dflt) { return static_cast<int>(i64(a, dflt)); };
    const auto dbl = [&](std::string_view a, double dflt) {
        return ic.attr_is_written(a) ? kp::op_ici_attr_get_dbl(ic, a).value_or(dflt) : dflt;
    };
    if (kp::op_ici_attr_exists(ic, "interface_received").value_or(false))
        out->interface_received =
            ::inet_address_from_ipv4_address_create(static_cast<::IpT_Address>(i64("interface_received", 0)));
    out->major_port_received = i32("major_port_received", out->major_port_received);
    out->minor_port_received = i32("minor_port_received", out->minor_port_received);
    out->intf_recvd_index = i32("incoming_intf_index", out->intf_recvd_index);
    out->mtu = i32("iface_mtu", out->mtu);
    out->iface_load = dbl("iface_load", out->iface_load);
    out->iface_speed = dbl("iface_speed", out->iface_speed);
    out->iface_reliability = dbl("iface_reliability", out->iface_reliability);
    return out;
}

// inet_encap_ind's three structure attributes. The format is NOT this module's: `udp` owns it
// (udp/src/formats.cpp) and `tcp` adopted that declaration on 2026-12-17, and it declares each of
// the three as ONE STRING attribute carrying the address as canonical text -- deliberately, because
// an ICI must carry no pointer and the transport interface's own address type is a value
// (udp/include/netlab/udp/inet_address.hpp). Declaring a second, different inet_encap_ind in `ip`
// was tried first and netlab_format_agreement_tests refused it, correctly.
//
// So the crossing here is text: the reference's own inet_address_print on the way in and its own
// inet_address_create on the way out, which is exactly what the reference would have written if it
// had printed the address itself. "" is invalid, which is `udp`'s convention for the same field.
// What comes back from a get is this materialiser's buffer, valid until the next get of the same
// attribute on the same thread -- the reference's own consumers read *addr_ptr by value at once
// (ip_encap_v4.pr.c:806, :820, :831 write it the same way).
// The canonical text of `*a`: the reference's own print for IPv4, "" for an invalid address.
std::string inet_addr_text(const ::InetT_Address* a, const char* who_v6) {
    ip_addr_pkg_ready();
    if (a->addr_family == InetC_Addr_Family_v6) {
        // The v6 half of the union is a POINTER to an Ipv6T_Address, which ip_addr_v4.h:123 leaves
        // incomplete -- only mipv6_signaling_sup.h defines it -- so inet_address_ptr_print would
        // dereference what this translation unit cannot see. Aborting by name beats printing a
        // plausible address (AGENTS.md section 7).
        unimplemented(who_v6);
    }
    std::string text;
    if (a->addr_family == InetC_Addr_Family_v4) {
        char buf[INETC_ADDR_STR_LEN] = {0};
        ::inet_address_ptr_print(buf, a);
        text.assign(buf);
    }
    return text;
}

bool inet_addr_attr_store(npk::Ici& ic, std::string_view attr, const void* fdstruct) {
    const auto* a = static_cast<const ::InetT_Address*>(fdstruct);
    // A nil structure is the empty text, the same nil the format declares (finding K144).
    if (a == nullptr) return kp::op_ici_attr_set_str(ic, attr, std::string{}).has_value();
    return kp::op_ici_attr_set_str(ic, attr, inet_addr_text(a, "op_ici_attr_set (InetT_Address attribute, IPv6 family)"))
        .has_value();
}

void* inet_addr_attr_materialise(const npk::Ici& ic, std::string_view attr) {
    static thread_local std::map<std::string, ::InetT_Address> held;
    auto text = kp::op_ici_attr_get_str(ic, attr);
    if (!text) return netlab::refport::ici_struct_unbuildable();
    // "" is nil, and nil is what crosses: a null pointer, which is what the reference reads from
    // an address nobody set and what its own code tests for (ip_encap_v4.pr.c:357,
    // `OPC_NIL == addr_ptr`). Until 2026-12-25 this answered a pointer to an invalid address, so
    // that test could never be true here (finding K144).
    if (text->empty()) return nullptr;
    ip_addr_pkg_ready();
    ::InetT_Address& out = held[std::string(attr)];
    out = ::inet_address_create(text->c_str(), InetC_Addr_Family_v4);
    return &out;
}

// inet_encap_req's two addresses, which the reference's TCP sets BY POINTER and once.
// tcp/tcp_manager_v3.pr.c:240-243 and tcp/tcp_conn_v3.pr.c:9179-9180 (installed line numbers) hand
// op_ici_attr_set the addresses of two InetT_Address structs of the model's own; from then on a
// send only ASSIGNS the structs, installs the ICI, sends forced and uninstalls
// (tcp_manager_v3.pr.c:707-727, "No need to call op_ici_attr_set"; tcp_conn_v3.pr.c:3695-3710).
// So what a reader gets must be what the struct holds at the send. A store that printed the
// address when the pointer was set would answer every later send with the first address.
//
// The pointer is kept HERE, beside the ICI and keyed by the block reference C holds, and never
// in it: the ICI's attribute stays the text `udp` declares, so no pointer reaches a record, an
// event, a packet or another partition (sim/CONTRACT.md).
//  * A get by reference C on that block answers the model's own pointer, so `*addr_ptr` is the
//    struct as it stands (ip_encap_v4.pr.c:339-347 of our copy reads it so).
//  * A reader of the TEXT -- this product's IP, and any copy of the ICI that left the block
//    behind, a severed one included -- reads what the struct held when the ICI was last
//    installed: encap_req_on_install prints each bound struct into its attribute then. Both of
//    the reference's sends are forced (tcp_manager_v3.pr.c:724, with the reason in its own
//    comment at :720-723, and tcp_conn_v3.pr.c:3707), so the receiver runs inside the sender's
//    event and "at install" is "at the read". For a send that is NOT forced the reference's
//    receiver would read the struct at delivery; that is finding K147, and nothing does it.
// A binding ends when the pointer is set to nil or the ICI is destroyed.
struct EncapReqBindings {
    const ::InetT_Address* dest = nullptr;
    const ::InetT_Address* src = nullptr;
};
std::mutex& encap_req_mutex() {
    static std::mutex m;
    return m;
}
// Membership and lookup by the block's address only: nothing iterates it, and no result depends
// on a pointer's value. One lock, because blocks are made and destroyed on every partition's
// thread; a block is only found from the partition that made it (opnet_c_shim.cpp, c_block_of).
std::map<const npk::Ici*, EncapReqBindings>& encap_req_table() {
    static std::map<const npk::Ici*, EncapReqBindings> t;
    return t;
}
const ::InetT_Address* EncapReqBindings::* encap_req_member(std::string_view attr) {
    return attr == "dest_addr" ? &EncapReqBindings::dest : &EncapReqBindings::src;
}
EncapReqBindings encap_req_bound(const npk::Ici& ic) {
    const std::lock_guard lk(encap_req_mutex());
    const auto it = encap_req_table().find(&ic);
    return it == encap_req_table().end() ? EncapReqBindings{} : it->second;
}

bool encap_req_addr_store(npk::Ici& ic, std::string_view attr, const void* fdstruct) {
    const auto* a = static_cast<const ::InetT_Address*>(fdstruct);
    {
        const std::lock_guard lk(encap_req_mutex());
        if (a == nullptr) {
            const auto it = encap_req_table().find(&ic);
            if (it != encap_req_table().end()) {
                it->second.*encap_req_member(attr) = nullptr;
                if (it->second.dest == nullptr && it->second.src == nullptr) encap_req_table().erase(it);
            }
        } else {
            encap_req_table()[&ic].*encap_req_member(attr) = a;
        }
    }
    // The text as of now, which a reader that does not wait for an install sees.
    return inet_addr_attr_store(ic, attr, fdstruct);
}

void* encap_req_addr_materialise(const npk::Ici& ic, std::string_view attr) {
    if (const auto* bound = encap_req_bound(ic).*encap_req_member(attr); bound != nullptr)
        return const_cast<::InetT_Address*>(bound);
    return inet_addr_attr_materialise(ic, attr);
}

void encap_req_on_install(npk::Ici& ic) {
    const EncapReqBindings b = encap_req_bound(ic);
    const char* who = "op_ici_install (inet_encap_req with an IPv6 address set by pointer)";
    if (b.dest != nullptr) (void)kp::op_ici_attr_set_str(ic, "dest_addr", inet_addr_text(b.dest, who));
    if (b.src != nullptr) (void)kp::op_ici_attr_set_str(ic, "src_addr", inet_addr_text(b.src, who));
}

void encap_req_on_destroy(npk::Ici& ic) {
    const std::lock_guard lk(encap_req_mutex());
    encap_req_table().erase(&ic);
}

// Registered once, at load: the structure crossings the ported models need. The registry itself
// (src/struct_fields.hpp) knows no protocol, and these are the only entries in it.
const bool rte_structs_registered = [] {
    netlab::refport::register_pk_struct(std::string(netlab::ip::encap_support::kDgramFormat), "fields",
                                       &ip_dgram_fields_materialise);
    netlab::refport::register_ici_struct(std::string(netlab::ip::fmt_name::rte_ind_v4),
                                         "rte_info_fields", &rte_ind_materialise, &rte_ind_store);
    netlab::refport::register_ici_struct(std::string(netlab::ip::fmt_name::encap_ind_v4),
                                         "rte_info_fields", &encap_ind_rte_materialise, &encap_ind_rte_store);
    for (const char* attr : {"src_addr", "dest_addr"}) {
        netlab::refport::register_ici_struct(std::string(netlab::udp::formats::inet_encap_req_name),
                                             attr, &encap_req_addr_materialise, &encap_req_addr_store);
    }
    netlab::refport::register_ici_life_hooks(std::string(netlab::udp::formats::inet_encap_req_name),
                                             &encap_req_on_install, &encap_req_on_destroy);
    for (const char* attr : {"src_addr", "interface_received", "dest_addr"}) {
        netlab::refport::register_ici_struct(std::string(netlab::udp::formats::inet_encap_ind_name),
                                             attr, &inet_addr_attr_materialise, &inet_addr_attr_store);
    }
    return true;
}();

}  // namespace

// How many ICIs have an address bound by pointer and are not destroyed. For tests: a binding
// that outlived its ICI would answer a later ICI at the same address with a stale pointer, and
// an allocator that keeps freed blocks apart (ASan's) never shows that by itself.
extern "C" std::size_t netlab_refport_encap_req_bindings(void) {
    const std::lock_guard lk(encap_req_mutex());
    return encap_req_table().size();
}

// The address package's initialiser, for src/ip_rte_bridge.c: the module data it builds and the
// route-table calls it makes read ip_mask_lengths and the address globals, which are zero until
// ip_address_pkg_init has run on the current image (measured: every prefix's mask length read 0,
// so every route the mirror was given went to its default-route list).
extern "C" void netlab_ipb_addr_pkg_ready(void) { ip_addr_pkg_ready(); }

extern "C" {


// ---- ip_dgram_sup.h -----------------------------------------------------------------------
// The reference's ip_dgram_v4 charges its `fields` structure 160 bits; ours expands that
// structure into named fields of the format, which sum to 429 (deviation 20.23), and declares
// `MPLS Info` as a 64-bit integer where the reference declares a zero-sized structure. So a
// freshly created datagram would be charged 493 bits here against the reference's 160. This is
// where that is absorbed, exactly as netlab::ip::IpEncap absorbs it with the same call: the
// datagram's own size is set to the header's 160 bits, and `op_pk_bulk_size_set` then adds the
// payload's size to it, which is what the reference's own ENCAP arithmetic means.
::Packet* ip_dgram_create(void) {
    auto r = kp::op_pk_create_fmt(netlab::ip::encap_support::kDgramFormat);
    if (!r) return OPC_NIL;
    r->set_abstract_size(netlab::ip::kIpv4HeaderBits);
    return cpk(new npk::Packet(std::move(*r)));
}

::IpT_Dgram_Fields* ip_dgram_fdstruct_create() {
    ip_addr_pkg_ready();
    auto* f = static_cast<::IpT_Dgram_Fields*>(kp::op_prg_mem_alloc(sizeof(::IpT_Dgram_Fields)));
    if (f == nullptr) return OPC_NIL;
    std::memset(f, 0, sizeof(*f));
    f->src_addr = InetI_Invalid_Addr;
    f->dest_addr = InetI_Invalid_Addr;
    f->next_addr = InetI_Invalid_Addr;
    f->tunnel_end_addr = InetI_Invalid_Addr;
    f->net_addr_tunneled = InetI_Invalid_Addr;
    f->ttl = netlab::ip::kTtlUnset;
    f->protocol = IpC_Protocol_Unspec;
    return f;
}

// The reference stores the whole header in ONE structure field carrying this pointer; ours has no
// structure fields and declares the members as named fields of ip_dgram_v4
// (sim/docs/spec-ip-icmp.md 20.23). The translation is here, and it is where the two meet: the
// struct is unpacked into the packet's own fields and freed, so nothing downstream holds a
// pointer and nothing in a result depends on one.
void ip_dgram_fields_set(::Packet* ip_dgram_ptr, ::IpT_Dgram_Fields* pk_fd_ptr) {
    if (ip_dgram_ptr == nullptr || pk_fd_ptr == nullptr) return;
    const auto v4 = [](const ::InetT_Address& a) {
        return netlab::netaddr::Ipv4Address{a.addr_family == InetC_Addr_Family_v4 ? a.address.ipv4_addr
                                                                                 : IPC_ADDR_INVALID};
    };
    netlab::ip::Dgram d;
    d.orig_len = static_cast<std::uint32_t>(pk_fd_ptr->orig_len);
    d.frag_len = static_cast<std::uint32_t>(pk_fd_ptr->frag_len);
    d.ident = static_cast<std::uint32_t>(pk_fd_ptr->ident);
    d.ttl = pk_fd_ptr->ttl;
    d.src = v4(pk_fd_ptr->src_addr);
    d.dest = v4(pk_fd_ptr->dest_addr);
    d.next_addr = v4(pk_fd_ptr->next_addr);
    d.protocol = pk_fd_ptr->protocol;
    d.tos = static_cast<std::uint32_t>(pk_fd_ptr->tos);
    d.offset = static_cast<std::uint32_t>(pk_fd_ptr->offset);
    d.ce = pk_fd_ptr->CE != 0;
    d.ect = pk_fd_ptr->ECT != 0;
    d.df = pk_fd_ptr->DF != 0;
    d.frag = pk_fd_ptr->frag != 0;
    d.connection_class = static_cast<std::uint32_t>(pk_fd_ptr->connection_class);
    d.original_size = static_cast<std::uint64_t>(pk_fd_ptr->original_size);
    d.options_set = pk_fd_ptr->options_field_set != 0;
    d.icmp_type = pk_fd_ptr->icmp_type;
    d.encap_count = static_cast<std::uint32_t>(pk_fd_ptr->encap_count);
    (void)netlab::ip::dgram_set(*pk(ip_dgram_ptr), d);
    prg_mem_free(pk_fd_ptr);
}

char* ip_dgram_option_name_find(::IpT_Option_Type option_type) {
    return const_cast<char*>(netlab::ip::encap_support::protocol_name(static_cast<std::int32_t>(option_type)));
}

// ---- ip_rte_v4.h --------------------------------------------------------------------------
::IpT_Rte_Ind_Ici_Fields* ip_rte_ind_ici_fdstruct_create() {
    ip_addr_pkg_ready();
    auto* f = static_cast<::IpT_Rte_Ind_Ici_Fields*>(
        kp::op_prg_mem_alloc(sizeof(::IpT_Rte_Ind_Ici_Fields)));
    if (f == nullptr) return OPC_NIL;
    std::memset(f, 0, sizeof(*f));
    f->interface_received = InetI_Invalid_Addr;
    f->major_port_received = -1;
    f->minor_port_received = netlab::ip::kMinorPortPhysical;
    f->intf_recvd_index = netlab::ip::kIfaceInvalid;
    f->iface_reliability = 1.0;
    return f;
}

void ip_rte_ind_ici_fdstruct_destroy(::IpT_Rte_Ind_Ici_Fields* fd_ptr) {
    if (fd_ptr != nullptr) prg_mem_free(fd_ptr);
}

// ---- ip_higher_layer_proto_reg_sup.h --------------------------------------------------------
// The reference builds this table at run time: every higher-layer process registers its own label
// through Ip_/Inet_Higher_Layer_Protocol_Register in its init state, and ip_encap_v4 reads it
// back by label (ip_encap_v4.pr.c:1043). Since 2026-12-22 the reference's own table is in the
// build (ref/src/ip_higher_layer_proto_reg_sup.ex.c) and it is asked FIRST: a label some process
// registered answers with what that process registered.
//
// What stays ours is the answer for a label NOBODY registered. This product's own udp, tcp, ospf
// and the rest are C++ processes that never call the registration macro, so with the reference's
// table alone a ported ip_encap_v4 above a native transport would read IpC_Protocol_Unspec for
// every neighbour. For those the number comes, as before, from this product's spec-7.1 table
// (netlab::ip::IpEncap::protocol_number), whose values agree with IpT_Protocol_Type name for
// name, and `inet_addr_supported` from which registration macro the reference's own models use:
// the Inet_ form at rip/rip_udp_v3.pr.c:376 ("udp"), tcp/tcp_manager_v3.pr.c:2421 ("tcp"),
// ospf/ospf_v2.pr.c:2774 ("ospf") and isis/isis.pr.c:3278 ("isis"), the Ip_ form everywhere else
// (14 call sites). Finding K63: the fallback is a deviation -- in the reference an unregistered
// label IS unspecified -- and it goes when the last native higher layer registers itself.
//
// The reference file is compiled with its one definition of this name renamed (CMakeLists.txt,
// COMPILE_DEFINITIONS on that file alone; the file itself is byte for byte the reference's), so
// that every reference caller reaches the function below.
//
// THE TABLE IS A C STATIC, and with the reference's file in the build every partition's thread
// reaches the same one (finding K50; the audit names `ip_higher_layer_protocol_id_table` and the
// counter `Higher_Layer_Cust_Proto_Id`, which hands out custom numbers in the order protocols
// register). A table nobody registers in is empty for the whole run and any partition may ask it.
// Once a process has registered, a lookup from another partition would see the entry or not
// according to which thread ran first, and a custom number would depend on it too. So the three
// procedures are ours on the outside (the reference's are renamed, as above) and the table is
// refused, by name, as soon as it has been written during the run and used from two partitions --
// whichever happened first, so that the refusal itself does not depend on the order.
extern "C" int netlab_ref_ip_higher_layer_proto_id_find(const char* protocol_label_ptr,
                                                        ::Boolean* inet_addr_supported_ptr);
extern "C" void netlab_ref_ip_higher_layer_proto_tbl_entry_add(const char* label, int* id_ptr,
                                                               ::Boolean inet_address_supported);
extern "C" const char* netlab_ref_ip_higher_layer_proto_name_find(int protocol_id);
namespace {
void proto_table_use(bool write, const char* who) {
    // Outside an invocation there is no partition to speak of and one thread; nothing to refuse.
    auto ok = kp::shared_state_use_allowed("ip_higher_layer_protocol_id_table", write);
    if (ok && !*ok)
        netlab::refport::unimplemented(
            (std::string(who) + " (the protocol table, registered in during this run and used from two partitions)")
                .c_str());
}
}  // namespace
void ip_higher_layer_proto_tbl_entry_add(const char* label, int* id_ptr, ::Boolean inet_address_supported) {
    proto_table_use(true, "ip_higher_layer_proto_tbl_entry_add");
    netlab_ref_ip_higher_layer_proto_tbl_entry_add(label, id_ptr, inet_address_supported);
}
const char* ip_higher_layer_proto_name_find(int protocol_id) {
    proto_table_use(false, "ip_higher_layer_proto_name_find");
    return netlab_ref_ip_higher_layer_proto_name_find(protocol_id);
}
int ip_higher_layer_proto_id_find(const char* protocol_label_ptr, ::Boolean* inet_addr_supported_ptr) {
    proto_table_use(false, "ip_higher_layer_proto_id_find");
    ::Boolean registered_inet = OPC_FALSE;
    const int registered = netlab_ref_ip_higher_layer_proto_id_find(protocol_label_ptr, &registered_inet);
    if (registered != IpC_Protocol_Unspec) {
        if (inet_addr_supported_ptr != nullptr) *inet_addr_supported_ptr = registered_inet;
        return registered;
    }
    const std::string_view label = sv(protocol_label_ptr);
    if (inet_addr_supported_ptr != nullptr)
        *inet_addr_supported_ptr = netlab::ip::encap_support::inet_address_supported(label) ? OPC_TRUE : OPC_FALSE;
    return netlab::ip::encap_support::protocol_number(label);
}

// ---- ip_notif_log_support.h -----------------------------------------------------------------
// ipnl_protwarn_mcast_no_major_port_specified was OURS until 2026-12-23 (an op_sim_message
// naming the address). ref/src/ip_notif_log_support.ex.c now defines it: the reference's warning,
// written to its own IP protocol-warning log.

// ---- oms_pr.h -------------------------------------------------------------------------------
// THESE FIVE STAY OURS, and the reference's own ref/src/oms_pr.ex.c is out of the build because of
// a measurement, not a preference. Swapping to it was tried on 2026-12-21 -- a real implementation
// beats a reconstruction (sim/AGENTS.md section 7), which is the call the oms_tan.h note below
// records -- and it HANGS. Measured under gdb: ip_encap_v4's INIT state calls oms_pr_attr_set
// (ip_encap_v4.pr.c:604), which spins forever in prg_mt_spinlock_acquire at oms_pr.ex.c:578
// because the record's spinlock is already held. It is held because oms_pr_attr_get acquires it at
// :735 and, when a caller asks for an attribute whose stored type differs, calls oms_pr_error at
// :765 -- which goes to op_sim_end -- with NO RELEASE on that path, because the reference's
// op_sim_end does not return. Ours does (finding K42), so the lock is never given back. That is the
// same finding the token-ring subtree found at tr_mac_op_v2.pr.c:1646 and :2550, in a second
// reference file and with a worse consequence: there it loops, here it deadlocks a procedure
// ip_encap_v4 uses on every run. The swap is blocked on K42 and not on anything in this file.
//
// utilities/oms/oms_pr.ex.c sets four attributes on every record it creates -- "node objid",
// "module objid", "process handle" and "process name" -- and its own models read them back
// (ip_encap_v4's STRM_DEMUX asks for "module objid", and discovers by "node objid"). This
// product's registry keeps node, module and name as members of the record rather than as
// attributes, so the four are set here as well, which is what makes a reference model's reads
// answer.
::OmsT_Pr_Handle oms_pr_process_register(::Objid node_objid, ::Objid module_objid,
                                         ::Prohandle op_pro_handle, const char* process_name) {
    const np::ProHandle self{op_pro_handle.module, op_pro_handle.slot, op_pro_handle.gen};
    auto r = oms::oms_pr_process_register(oid(node_objid), oid(module_objid), self, sv(process_name));
    if (!r) return OPC_NIL;
    (void)oms::oms_pr_attr_set(*r, "node objid", np::AttrValue{static_cast<np::ObjId>(node_objid)});
    (void)oms::oms_pr_attr_set(*r, "module objid", np::AttrValue{static_cast<np::ObjId>(module_objid)});
    (void)oms::oms_pr_attr_set(*r, "process name", np::AttrValue{std::string(sv(process_name))});
    return box(*r);
}

// Variadic in the reference: (handle, name, type, value [, name, type, value]...) ending in a NIL
// name. ip_encap_v4 passes one triple and a terminating OPC_NIL.
::Compcode oms_pr_attr_set(::OmsT_Pr_Handle pr_handle, ...) {
    const np::ProHandle h = unbox(pr_handle);
    if (!h.valid()) return OPC_COMPCODE_FAILURE;
    va_list ap;
    va_start(ap, pr_handle);
    ::Compcode rc = OPC_COMPCODE_SUCCESS;
    for (;;) {
        const char* name = va_arg(ap, const char*);
        if (name == nullptr) break;
        const int type = va_arg(ap, int);
        np::AttrValue v;
        switch (type) {
            case OMSC_PR_STRING: v = np::AttrValue{std::string(sv(va_arg(ap, const char*)))}; break;
            case OMSC_PR_OBJID: v = np::AttrValue{static_cast<np::ObjId>(va_arg(ap, ::Objid))}; break;
            case OMSC_PR_NUMBER: v = np::AttrValue{va_arg(ap, double)}; break;
            case OMSC_PR_INT32: v = np::AttrValue{static_cast<std::int64_t>(va_arg(ap, int))}; break;
            case OMSC_PR_INT64: v = np::AttrValue{static_cast<std::int64_t>(va_arg(ap, long long))}; break;
            // Finding K49. The reference stores the address and nothing else (oms_pr.ex.c keeps
            // a void* per attribute); so do we, under the partition rule in kp.hpp. A set from
            // another partition has no deterministic meaning and is refused by name.
            case OMSC_PR_POINTER: {
                void* p = va_arg(ap, void*);
                auto s = oms::oms_pr_pointer_set(h, sv(name), p);
                if (!s && s.error() == np::KpError::CrossPartition) {
                    va_end(ap);
                    unimplemented("oms_pr_attr_set (OMSC_PR_POINTER on a record of another partition)");
                }
                if (!s) rc = OPC_COMPCODE_FAILURE;
                continue;
            }
            // "process handle", the one OMSC_PR_PROHANDLE attribute the reference's models use:
            // oms_pr_process_register sets it to the registering process (utilities/oms/
            // oms_pr.ex.c:132), and umts_gtp.pr.c:674 sets it again to the same value. This
            // registry's record IS that process -- the handle is its key -- so the value is
            // already held and nothing is stored. Any other name, or another process's handle,
            // would be a record pointing at a process it is not, which nothing here carries:
            // refused by name.
            case OMSC_PR_PROHANDLE: {
                const ::Prohandle ph = va_arg(ap, ::Prohandle);
                if (sv(name) != "process handle" || np::ProHandle{ph.module, ph.slot, ph.gen} != h) {
                    va_end(ap);
                    unimplemented("oms_pr_attr_set (OMSC_PR_PROHANDLE other than the record's own \"process handle\")");
                }
                continue;
            }
            default:
                va_end(ap);
                unimplemented("oms_pr_attr_set (attribute type with no analogue)");
        }
        if (!oms::oms_pr_attr_set(h, sv(name), std::move(v))) rc = OPC_COMPCODE_FAILURE;
    }
    va_end(ap);
    return rc;
}

// (handle, name, type, out_ptr [, OPC_NIL]). The reference's own callers pass the out-pointer and
// sometimes a terminating OPC_NIL, which is read and discarded.
// The reference's oms_pr.h fixes this parameter list, and its own oms_pr.ex.c does the same
// `va_start (alist, attr_type)` on the same enum. An unscoped C enum undergoes default argument
// promotion, which makes it a formally invalid va_start anchor; Clang says so (-Wvarargs) and GCC
// does not. There is no later named parameter to anchor on without changing a signature the
// reference's header declares, so the one diagnostic is turned off at the one site rather than
// for the file. The guard is because GCC does not know the name.
// ---- the address pool of this product's own Ethernet MACs (finding W53) ------------------------
// PROVENANCE: ours.
//
// The reference's MAC publishes, in its process record, the handle of the pool every MAC of the
// network resolves its address in (`"auto address handle"`, OMSC_PR_POINTER; ethernet_mac_v2's
// INIT enter executives, and eth_mac_v2.pr.c:686 the same for the coax MAC), and a reference model
// above a MAC reads it to ask whether an address is a station's: rpg_dispatcher.pr.c:593 takes
// it, rpg_mgr.pr.c:877 gives it to oms_aa_dest_addr_check. This product's MAC
// (ethernet/src/mac.cpp) resolves its address in a table of its own and publishes the result as
// `"address"`, so the record has no such pointer and the reader was left with whatever its
// variable held.
//
// Built here, on request, from what the registry holds: one OmsT_Aa_Address_Info per record that
// registered the protocol "mac" and has published an "address", in address order, which is the
// order oms_aa_address_find's binary search needs (oms_auto_addr_support.ex.c:839-920). A MAC in a
// node that also runs a "bridge" is an invalid destination, as the reference's MAC marks a switch
// port's (`oms_aa_dest_status_set (..., OmsC_Aa_Invalid_Destination)` in its START exit) and as
// ours does in its own table (mac.cpp, `bridge_port_`). A MAC with no link publishes no address
// and is not in the pool.
//
// WHEN it is asked matters and is the reader's business, as it is in the reference: a MAC here
// publishes "address" in the second zero-delay wave after begsim (mac.cpp, start_exit), which is
// where the reference's does, and rpg_dispatcher asks in its third (rpg_dispatcher.pr.c:621-640,
// "to guarantee that lower layers will have finalized their address resolution"). A reader that
// asked earlier would get a pool without the late MACs, and the pool is not refreshed afterwards:
// the reader holds the address of an array.
//
// One pool per distinct content, kept for the life of the process: a second request in the same
// network gets the same handle, as every MAC of the reference's network publishes one handle; a
// later network with other addresses gets its own, and a handle a finished network still holds
// stays valid.
namespace {
struct NativeMacPool {
    std::vector<std::pair<int, bool>> content;  // (address, valid destination), by address
    std::vector<::OmsT_Aa_Address_Info> infos;
    std::vector<::OmsT_Aa_Address_Info*> ptrs;
    ::OmsT_Aa_Address_Desc desc{};
};

void* native_mac_address_pool(np::ProHandle asked) {
    // Only for a record of a native MAC: anything else keeps the answer it had.
    auto proto = oms::oms_pr_attr_get(asked, "protocol", np::PrAttrType::String);
    const std::string* pname = proto ? std::get_if<std::string>(&*proto) : nullptr;
    if (pname == nullptr || *pname != "mac") return nullptr;

    auto macs = oms::oms_pr_process_discover(np::kInvalidObjId, "", {{"protocol", np::AttrValue{std::string("mac")}}});
    if (!macs) return nullptr;
    std::map<int, bool> by_address;
    for (const np::ProHandle& h : *macs) {
        auto a = oms::oms_pr_attr_get(h, "address");
        const std::int64_t* addr = a ? std::get_if<std::int64_t>(&*a) : nullptr;
        if (addr == nullptr || *addr < 0) continue;  // no address published (yet)
        // The record's node: a native record keeps its module as an integer (mac.cpp, "module
        // objid") and may have no "node objid" attribute at all.
        np::ObjId node = np::kInvalidObjId;
        if (auto m = oms::oms_pr_attr_get(h, "module objid")) {
            if (const auto* i = std::get_if<std::int64_t>(&*m); i != nullptr && *i >= 0)
                node = kp::op_topo_parent(static_cast<np::ObjId>(*i)).value_or(np::kInvalidObjId);
            else if (const auto* o = std::get_if<np::ObjId>(&*m))
                node = kp::op_topo_parent(*o).value_or(np::kInvalidObjId);
        }
        bool valid = true;
        if (node != np::kInvalidObjId) {
            auto bridges = oms::oms_pr_process_discover(node, "", {{"protocol", np::AttrValue{std::string("bridge")}}});
            valid = !(bridges && !bridges->empty());
        }
        by_address[static_cast<int>(*addr)] = valid;
    }
    if (by_address.empty()) return nullptr;

    static std::mutex mu;
    static std::vector<std::unique_ptr<NativeMacPool>> pools;
    std::lock_guard lk(mu);
    std::vector<std::pair<int, bool>> content(by_address.begin(), by_address.end());
    for (const auto& p : pools)
        if (p->content == content) return &p->desc;
    auto pool = std::make_unique<NativeMacPool>();
    pool->content = std::move(content);
    pool->infos.resize(pool->content.size());
    pool->ptrs.resize(pool->content.size());
    for (std::size_t i = 0; i < pool->content.size(); ++i) {
        ::OmsT_Aa_Address_Info& info = pool->infos[i];
        info.address = pool->content[i].first;
        info.type = OmsC_Aa_Static_Assignment;
        info.module_objid = OPC_OBJID_INVALID;
        info.dest_status = pool->content[i].second ? OmsC_Aa_Valid_Destination : OmsC_Aa_Invalid_Destination;
        pool->ptrs[i] = &info;
    }
    std::snprintf(pool->desc.attribute_name, sizeof pool->desc.attribute_name, "%s", "Address");
    pool->desc.elem_count = static_cast<int>(pool->ptrs.size());
    pool->desc.addr_ptr_array = pool->ptrs.data();
    pool->desc.temp_addr_lptr = OPC_NIL;
    pool->desc.assign_count = static_cast<int>(pool->ptrs.size());
    pool->desc.next_dyn_addr = 0;
    pool->desc.temp_ring_list_lptr = OPC_NIL;
    pool->desc.dyn_ring_mac_count = 0;
    pool->desc.unconnected_count = 0;
    pools.push_back(std::move(pool));
    return &pools.back()->desc;
}
}  // namespace

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wvarargs"
#endif
::Compcode oms_pr_attr_get(::OmsT_Pr_Handle pr_handle, const char* attr_name, ::OmsC_Attr_Type attr_type, ...) {
    // Finding K179. The reference takes the handle as the process record's address and locks the
    // record's spinlock through it before anything else (utilities/oms/oms_pr.ex.c:728-731), so a
    // nil handle faults there; the "attribute does not exist" failure comes only after (:737-743).
    // Until 2026-12-30 ours returned that failure for a nil handle, and a caller that tests for it
    // went on where the reference's would have stopped. Ended by name, by the rule of K143.
    if (pr_handle == nullptr) {
        unimplemented("oms_pr_attr_get (a nil process handle, which the reference dereferences at "
                      "utilities/oms/oms_pr.ex.c:731, finding K179)");
    }
    const np::ProHandle h = unbox(pr_handle);
    if (!h.valid()) return OPC_COMPCODE_FAILURE;
    auto r = oms::oms_pr_attr_get(h, sv(attr_name), static_cast<np::PrAttrType>(attr_type));
    va_list ap;
    va_start(ap, attr_type);
    ::Compcode rc = OPC_COMPCODE_FAILURE;
    switch (attr_type) {
        case OMSC_PR_STRING: {
            char* out = va_arg(ap, char*);
            if (r && out != nullptr) {
                if (const auto* s = std::get_if<std::string>(&*r)) {
                    std::strcpy(out, s->c_str());
                    rc = OPC_COMPCODE_SUCCESS;
                }
            }
            break;
        }
        case OMSC_PR_OBJID: {
            auto* out = va_arg(ap, ::Objid*);
            if (r && out != nullptr) {
                if (const auto* o = std::get_if<np::ObjId>(&*r)) { *out = cid(*o); rc = OPC_COMPCODE_SUCCESS; }
                // A native record keeps its object ids as integers; see oms_pr_process_discover.
                else if (const auto* i = std::get_if<std::int64_t>(&*r); i != nullptr && *i >= 0) {
                    *out = cid(static_cast<np::ObjId>(*i));
                    rc = OPC_COMPCODE_SUCCESS;
                }
            }
            break;
        }
        case OMSC_PR_NUMBER: {
            auto* out = va_arg(ap, double*);
            if (r && out != nullptr) {
                if (const auto* d = std::get_if<double>(&*r)) { *out = *d; rc = OPC_COMPCODE_SUCCESS; }
            }
            break;
        }
        // The two integer widths differ in the out-pointer the caller passes, exactly as
        // op_ici_attr_get_int32 and _int64 do: an OMSC_PR_INT32 read writes four bytes.
        case OMSC_PR_INT32: {
            auto* out = va_arg(ap, OpT_Int32*);
            if (r && out != nullptr) {
                if (const auto* i = std::get_if<std::int64_t>(&*r)) {
                    *out = static_cast<OpT_Int32>(*i);
                    rc = OPC_COMPCODE_SUCCESS;
                }
            }
            break;
        }
        case OMSC_PR_INT64: {
            auto* out = va_arg(ap, OpT_Int64*);
            if (r && out != nullptr) {
                if (const auto* i = std::get_if<std::int64_t>(&*r)) { *out = *i; rc = OPC_COMPCODE_SUCCESS; }
            }
            break;
        }
        // Finding K49: the address the owner published, for the caller to dereference. Refused
        // by name when the owner is in another partition -- see the rule in kp.hpp.
        case OMSC_PR_POINTER: {
            auto** out = va_arg(ap, void**);
            auto p = oms::oms_pr_pointer_get(h, sv(attr_name));
            if (!p && p.error() == np::KpError::CrossPartition) {
                va_end(ap);
                unimplemented("oms_pr_attr_get (OMSC_PR_POINTER on a record of another partition)");
            }
            if (p && out != nullptr) { *out = *p; rc = OPC_COMPCODE_SUCCESS; }
            // A record of THIS product's publishes these two as integers, or not at all (a native
            // routing process has no "routing information"), and a reference reader asks for the
            // pointer (src/ip_rte_bridge.cpp). On a node the bridge
            // built module data for, the answer is the reference's: IP's "module data" is that
            // module data (ip_dispatch.pr.c publishes the address of its own), its "ip route
            // table" is the mirror of the route table in it (igrp.pr.c:4073 reads it), and a routing
            // process's "routing information" is the install record the mirror's backup promotion
            // calls (src/ip_rte_bridge.c, netlab_ipb_native_rte_info). Anywhere else the answer
            // stays what it was: no pointer.
            if (!p && (p.error() == np::KpError::TypeMismatch || p.error() == np::KpError::NotFound) && out != nullptr) {
                const std::string_view name = sv(attr_name);
                // Finding W53: the pool a native Ethernet MAC's addresses are in.
                if (name == "auto address handle") {
                    if (void* pool = native_mac_address_pool(h)) {
                        *out = pool;
                        rc = OPC_COMPCODE_SUCCESS;
                    }
                }
                auto node = oms::oms_pr_attr_get(h, "node objid", np::PrAttrType::Objid);
                const np::ObjId* n = node ? std::get_if<np::ObjId>(&*node) : nullptr;
                if (n != nullptr && netlab::refport::ip_bridge_module_data_early(static_cast<long long>(cid(*n))) != nullptr) {
                    if (name == "module data") {
                        *out = netlab::refport::ip_bridge_module_data_early(static_cast<long long>(cid(*n)));
                        rc = OPC_COMPCODE_SUCCESS;
                    } else if (name == "ip route table") {
                        // The mirror of the node's route table, as ip_dispatch publishes the
                        // address of its own; igrp.pr.c:4073 reads it.
                        *out = netlab_ipb_route_table(
                            netlab::refport::ip_bridge_module_data_early(static_cast<long long>(cid(*n))));
                        rc = *out != nullptr ? OPC_COMPCODE_SUCCESS : OPC_COMPCODE_FAILURE;
                    } else if (name == "routing information" || name.starts_with("\"routing information ")) {
                        *out = netlab_ipb_native_rte_info();
                        rc = OPC_COMPCODE_SUCCESS;
                    }
                }
            }
            break;
        }
        // "process handle": the record's own process, which oms_pr_process_register sets on every
        // record (utilities/oms/oms_pr.ex.c:132) and this registry keys the record by. No other
        // OMSC_PR_PROHANDLE attribute can be set here (oms_pr_attr_set above), so for any other
        // name the attribute does not exist: failure, as the reference answers (:737-743).
        // umts_sgsn.pr.c:1318, mobile_ip_reg_mgr.pr.c:414, wimax_support.ex.c:123 and
        // server_support.ex.c:153-163 read it. Until 2026-12-30 the type was refused by name and
        // those callers ended the run there (found by tests/test_mobile_ip_reg.cpp, finding K162;
        // the same case was added on two branches the same day and is kept once).
        case OMSC_PR_PROHANDLE: {
            auto* out = va_arg(ap, ::Prohandle*);
            if (sv(attr_name) == "process handle" && out != nullptr) {
                *out = ::Prohandle{h.module, h.slot, h.gen};
                rc = OPC_COMPCODE_SUCCESS;
            }
            break;
        }
        default:
            va_end(ap);
            unimplemented("oms_pr_attr_get (attribute type with no analogue)");
    }
    va_end(ap);
    return rc;
}
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// (neighbour objid, list, name, type, value ... , OPC_NIL). utilities/oms/oms_pr.ex.c uses
// `neighbor_objid` for two things. It scopes the search to that MODULE's node
// (`node_objid = op_topo_parent (neighbor_objid)`, :184-186); when it is OPC_OBJID_INVALID the
// scope comes instead from a "node objid" match attribute, or from the parent of a "module objid"
// one. And oms_pr_rec_verify keeps a record only if its module is connected to that module, by a
// connection of any kind in either direction (:473-497, `op_topo_connect_count` both ways,
// "PLP 5738"), after every attribute has matched. Until 2026-12-26 this function did the first and
// not the second, so a search the reference answers with the one neighbour found every match in
// the node (finding K173). The attribute stays in the comparison list either way. Every discovered handle is appended to the caller's
// list in the order oms_pr_process_discover returns them, which is by handle and so is
// partition-independent.
::Compcode oms_pr_process_discover(::Objid neighbor_objid, ::List* pr_handle_list_ptr,
                                   const char* attr0_name, ...) {
    if (pr_handle_list_ptr == nullptr) return OPC_COMPCODE_FAILURE;
    prg_list_init(pr_handle_list_ptr);
    np::ObjId node = np::kInvalidObjId;
    if (neighbor_objid != OPC_OBJID_INVALID)
        node = kp::op_topo_parent(oid(neighbor_objid)).value_or(np::kInvalidObjId);
    std::vector<std::pair<std::string, np::AttrValue>> match;
    std::vector<std::pair<std::string, np::ObjId>> objids;
    va_list ap;
    va_start(ap, attr0_name);
    for (const char* name = attr0_name; name != nullptr; name = va_arg(ap, const char*)) {
        const int type = va_arg(ap, int);
        switch (type) {
            case OMSC_PR_STRING:
                match.emplace_back(name, np::AttrValue{std::string(sv(va_arg(ap, const char*)))});
                break;
            case OMSC_PR_OBJID: {
                const auto id = static_cast<np::ObjId>(va_arg(ap, ::Objid));
                // Matched below, not by the registry: a record a NATIVE process of this product
                // made holds its object ids as integers ("module objid" in ethernet/src/bridge.cpp,
                // mac.cpp, hub.cpp; udp, rip, ip the same) and often has no "node objid"
                // attribute at all -- the registry keeps the node beside the attributes. A
                // reference model discovering "node objid" = its node, "protocol" = "bridge"
                // (tr/tr_mac_op_v2.pr.c:2622-2625) must find our bridge, so an object id matches
                // an attribute of either type, and "node objid" matches the record's node.
                objids.emplace_back(name, id);
                if (node == np::kInvalidObjId) {
                    if (std::strcmp(name, "node objid") == 0)
                        node = id;
                    else if (std::strcmp(name, "module objid") == 0)
                        node = kp::op_topo_parent(id).value_or(np::kInvalidObjId);
                }
                break;
            }
            case OMSC_PR_NUMBER: match.emplace_back(name, np::AttrValue{va_arg(ap, double)}); break;
            case OMSC_PR_INT32:
                match.emplace_back(name, np::AttrValue{static_cast<std::int64_t>(va_arg(ap, int))});
                break;
            case OMSC_PR_INT64:
                match.emplace_back(name, np::AttrValue{static_cast<std::int64_t>(va_arg(ap, long long))});
                break;
            default:
                va_end(ap);
                unimplemented("oms_pr_process_discover (attribute type with no analogue)");
        }
    }
    va_end(ap);
    auto r = oms::oms_pr_process_discover(node, std::string_view{}, match);
    if (!r) return OPC_COMPCODE_FAILURE;
    std::erase_if(*r, [&objids](const np::ProHandle& h) {
        for (const auto& [name, id] : objids) {
            const auto v = oms::oms_pr_attr_get(h, name);
            if (!v) {
                // No such attribute: only "node objid" may be absent, and then the record's node
                // decides -- which the `node` filter above has already applied when it was set
                // from this very attribute.
                if (name == "node objid" && kp::op_topo_parent(h.module).value_or(np::kInvalidObjId) == id)
                    continue;
                return true;
            }
            if (std::holds_alternative<np::ObjId>(*v) && std::get<np::ObjId>(*v) == id) continue;
            if (std::holds_alternative<std::int64_t>(*v) && std::get<std::int64_t>(*v) == static_cast<std::int64_t>(id))
                continue;
            return true;
        }
        return false;
    });
    // The reference's neighbour test (oms_pr.ex.c:473-497): the record's "module objid" and the
    // searching module joined by a stream or a statistic wire, either way. The attribute is read as
    // the reference reads it, object id or integer, and where it exists it decides, even when it
    // names a module other than the registering one ([K173] test, the proxy peer). In the
    // reference's own models the two agree: every registration names its own module, and the
    // "module objid" values naming another are search keys (ams_atm_signaling.pr.c:1471,
    // ams_atm_sw_v3.pr.c:4044, fddi_mac_v4.pr.c:3840). ADAPTATION: a record with no "module objid"
    // attribute -- a native process of this product need not publish one, because the registry
    // keeps the module beside the attributes -- is tested by that module ([K173], the bare peer).
    // The reference has no such record: oms_pr_rec_verify would read an attribute that is not there.
    if (neighbor_objid != OPC_OBJID_INVALID) {
        const np::ObjId nb = oid(neighbor_objid);
        std::erase_if(*r, [nb](const np::ProHandle& h) {
            np::ObjId mod = h.module;
            if (const auto v = oms::oms_pr_attr_get(h, "module objid", np::PrAttrType::Objid)) {
                if (const auto* o = std::get_if<np::ObjId>(&*v)) mod = *o;
                else if (const auto* i = std::get_if<std::int64_t>(&*v); i != nullptr && *i >= 0)
                    mod = static_cast<np::ObjId>(*i);
            }
            const auto there = kp::topo_connecting(nb, mod, np::ObjType::MetaConn);
            if (there && !there->empty()) return false;
            const auto back = kp::topo_connecting(mod, nb, np::ObjType::MetaConn);
            return !(back && !back->empty());
        });
    }
    for (const np::ProHandle& h : *r) {
        ::OmsT_Pr_Handle b = box(h);
        if (b == nullptr) return OPC_COMPCODE_FAILURE;
        (void)prg_list_insert(pr_handle_list_ptr, b, PRGC_LISTPOS_TAIL);
    }
    return r->empty() ? OPC_COMPCODE_FAILURE : OPC_COMPCODE_SUCCESS;
}

void oms_pr_print_registry(::Objid node_id) { (void)oms::oms_pr_print_registry(oid(node_id)); }

// ---- oms_tan.h ------------------------------------------------------------------------------
// oms_tan_neighbor_streams_find was OURS here until 2026-12-21, written for ip_encap_v4 over
// netlab::ip::encap_support::neighbour_streams. ref/src/oms_tan.ex.c is now the reference's own and
// defines it, so this analogue is gone: a real implementation beats a reconstruction, the same way
// a real header does (sim/AGENTS.md section 7). The two are not identical -- the reference writes
// OMSC_TAN_STRM_INVALID into the direction that has no stream and still returns SUCCESS when the
// other direction has one, where ours reported a pair -- and making the reference's work is what
// exposed finding K26 in src/opnet_c_shim.cpp's op_topo_connect pair.

// ---- ip_support.h ---------------------------------------------------------------------------
// inet_support_node_id_from_ip_address_get and inet_address_to_nodename were OURS here until
// 2026-12-23, written over the reference's node address table in the same three steps
// ip_support.ex.c takes, because ip_support.ex.c sat in the 23-file cycle of
// sim/tools/opnet/README.md component 26 and could not be ported alone. The cycle is now in the
// build whole, so the reference's own ref/src/ip_support.ex.c defines both and these are gone.

// The eleven procedures of the IP group the ATM models call (ref/src/ams_atm_api.ex.c:231, :234;
// ref/src/ams_atm_call_control.pr.c:908, :925, :3117, :3134; ref/src/ams_ipif_v4.pr.c) were refused
// by name here on main's sim/atm-devices, because the files that define them were not ported. They
// are now: ip_support_traf_characteristic_destroy and _copy and the four ip_characteristic_match*
// are ref/src/ip_support.ex.c's, inet_rtab_unique_addr_convert and
// ip_rtab_intf_lower_layer_address_register ref/src/ip_rtab_sup_v4.ex.c's, and
// ip_rte_arp_req_ici_destroy and ip_rte_next_hop_address_is_broadcast_for_interface
// ref/src/ip_rte_support.ex.c's, all of one cycle (sim/tools/opnet/README.md component 26). Where
// they read the IP module data of a node the bridge to that layer built none for, they read the
// view src/ref_ip_rte_view.c builds (finding K102).

}  // extern "C"

// ---- netlab_ref_ip_rte_view_get: ip_support_module_data_get for a node the bridge did not build --
// What ip_support_module_data_get (src/ip_rte_bridge.c) answers for an IP node the bridge to the IP
// support layer built no module data for (finding K102). The reference answers from a table every ip_dispatch fills with its OWN module memory at its
// first invocation (ip/ip_support.ex.c:838-858, called at ip/ip_dispatch.pr.c:954) and returns
// OPC_NIL for a node with no IP (:880-890). This product's IP is its own, so the answer here is a
// VIEW of the node's IP module data in the reference's layout, built by src/ref_ip_rte_view.c from
// our interface table (sim/modules/ip, ModuleData::ifaces) the first time the node is asked about
// in a run, and kept for the run. What the view fills, and what it leaves zero, is listed there.
//
// Where it differs, by construction:
//  - It is a SNAPSHOT. The reference's pointer is the live module data; a caller that read it
//    again after an interface changed would see the change there and not here. The one caller,
//    serial_hub, reads it once, at its initialisation, after waiting four zero-time interrupts
//    for IP to finish its own (ref/src/serial_hub.pr.c:37-47, :796-830).
//  - A node whose IP has no interface table yet answers OPC_NIL and is not cached, so that a
//    caller arriving too early gets the reference's "not an IP node" rather than an empty table
//    kept for the run.
//  - An interface's connected link is found by following IP's output stream to the interface:
//    when it reaches a point-to-point transmitter directly, the transmitter's link; otherwise
//    none (OPC_OBJID_INVALID). The reference records the link its auto-addressing table names
//    (ip/ip_dispatch.pr.c:1728, :2220). A row that reaches some other module first -- a MAC, ARP
//    -- is refused by name below rather than answered with no link, because then a caller would
//    silently not find the interface.
//  - An unnumbered interface is refused by name: the reference gives it a 0.0.X.0 address of its
//    own construction (ip_rte_support.h, ip_rte_intf_addr_is_unnumbered) that ours does not keep.
//  - The node must be in the caller's partition: the view reads another node's module memory,
//    which a second partition writes concurrently (CONTRACT.md, determinism). Refused by name.
namespace {
struct IpRteViews {
    std::mutex m;
    std::uint64_t epoch = 0;
    std::map<::Objid, ::IpT_Rte_Module_Data*> by_node;
    // The last run's views are released with the cache at exit, not left to the sanitiser.
    ~IpRteViews() {
        for (auto& [node, view] : by_node) netlab_ref_ip_rte_view_destroy(view);
    }
};
IpRteViews& ip_rte_views() {
    static IpRteViews v;
    return v;
}

::Objid connected_link_of(np::ObjId ip_module, std::int32_t out_strm, bool& reached_other) {
    reached_other = false;
    if (out_strm < 0) return OPC_OBJID_INVALID;
    const int n = kp::op_topo_assoc_count(ip_module, np::TopoAssoc::Out, np::ObjType::Stream).value_or(0);
    for (int k = 0; k < n; ++k) {
        auto strm = kp::op_topo_assoc(ip_module, np::TopoAssoc::Out, np::ObjType::Stream, k);
        if (!strm) continue;
        if (kp::op_ima_obj_attr_get_int32(*strm, "src stream").value_or(-1) != out_strm) continue;
        auto to = kp::op_topo_assoc(*strm, np::TopoAssoc::Out, np::ObjType::MetaModule, 0);
        if (!to) return OPC_OBJID_INVALID;
        if (kp::op_id_to_type(*to).value_or(np::ObjType::Invalid) != np::ObjType::PtTx) {
            reached_other = true;
            return OPC_OBJID_INVALID;
        }
        auto link = kp::op_topo_assoc(*to, np::TopoAssoc::Out, np::ObjType::MetaLink, 0);
        return link ? cid(*link) : OPC_OBJID_INVALID;
    }
    return OPC_OBJID_INVALID;
}
}  // namespace

extern "C" ::IpT_Rte_Module_Data* netlab_ref_ip_rte_view_get(::Objid node_objid) {
    // Finding K172: the partition and whether the node holds an IP module are both decided from
    // what is fixed before the run, and the refusal comes before any registry lookup. A node of
    // another partition registers its IP at its own begsim in its own thread, so a refusal that
    // waited for the registration was taken or not by the race between the two threads.
    if (netlab::refport::node_holds_ip(oid(node_objid))) {
        auto mine = kp::object_in_callers_partition(oid(node_objid));
        if (mine && !*mine) unimplemented("ip_support_module_data_get (node of another partition)");
    }
    auto handles = oms::oms_pr_process_discover(oid(node_objid), "ip",
                                                {{"protocol", np::AttrValue{std::string("ip")}}});
    if (!handles || handles->empty()) return nullptr;
    const np::ObjId module = handles->front().module;
    auto mod = kp::op_kp_module_of(module);
    if (!mod || *mod == nullptr) return nullptr;
    const auto* md = static_cast<const netlab::ip::ModuleData*>((*mod)->modmem());
    if (md == nullptr || md->ifaces.empty()) return nullptr;

    IpRteViews& v = ip_rte_views();
    std::lock_guard lock(v.m);
    const std::uint64_t now = netlab::refport::reference_state_epoch();
    if (v.epoch != now) {
        // The previous run's views: its caller's tables are gone with its statics.
        for (auto& [node, view] : v.by_node) netlab_ref_ip_rte_view_destroy(view);
        v.by_node.clear();
        v.epoch = now;
    }
    if (auto it = v.by_node.find(node_objid); it != v.by_node.end()) return it->second;

    ip_addr_pkg_ready();
    std::vector<::NetlabRefIpRteRow> rows;
    rows.reserve(md->ifaces.size());
    for (const netlab::ip::Iface& f : md->ifaces.all()) {
        if (f.unnumbered) unimplemented("ip_support_module_data_get (an unnumbered interface)");
        ::NetlabRefIpRteRow r{};
        r.address = f.primary.addr.value();
        r.prefix_length = static_cast<int>(f.primary.prefix.length());
        r.has_address = f.has_address ? 1 : 0;
        r.addr_index = f.addr_index;
        r.out_strm = f.out_strm;
        r.in_strm = f.in_strm;
        bool reached_other = false;
        r.link_objid = f.is_logical() ? OPC_OBJID_INVALID : connected_link_of(module, f.out_strm, reached_other);
        if (reached_other) {
            unimplemented("ip_support_module_data_get (an interface whose stream reaches a module that is not "
                          "a point-to-point transmitter)");
        }
        r.link_bandwidth = f.link_bandwidth;
        r.status = static_cast<int>(f.status);
        r.link_up = f.link_up ? 1 : 0;
        rows.push_back(r);
    }
    ::IpT_Rte_Module_Data* view =
        netlab_ref_ip_rte_view_create(node_objid, cid(module), static_cast<int>(rows.size()), rows.data());
    v.by_node.emplace(node_objid, view);
    return view;
}
