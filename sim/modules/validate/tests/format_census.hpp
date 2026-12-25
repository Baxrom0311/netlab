// Every format every module declares, one declarer at a time, each into a registry of its own.
//
// Shared by the two tests that look at the declarations rather than at a running network:
// test_format_agreement.cpp (two modules declaring one name must declare it the same way) and
// test_ici_reference_defaults.cpp (an ICI format carrying a reference file's name must declare
// that file's defaults). A module that gains a registration function is added HERE, once.
#pragma once

#include "netlab/apps/common.hpp"
#include "netlab/apps/tpal.hpp"
#include "netlab/arp/formats.hpp"
#include "netlab/atm/formats.hpp"
#include "netlab/bgp/formats.hpp"
#include "netlab/eigrp/message.hpp"
#include "netlab/ethernet/formats.hpp"
#include "netlab/framerelay/formats.hpp"
#include "netlab/ip/formats.hpp"
#include "netlab/ip/forwarding.hpp"
#include "netlab/isis/formats.hpp"
#include "netlab/mpls/ldp.hpp"
#include "netlab/mpls/processes.hpp"
#include "netlab/mpls/rsvp.hpp"
#include "netlab/multicast/formats.hpp"
#include "netlab/netaddr/formats.hpp"
#include "netlab/ospf/formats.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"
#include "netlab/rip/formats.hpp"
#include "netlab/rtesupport/registry.hpp"
#include "netlab/tcp/formats.hpp"
#include "netlab/udp/formats.hpp"
#include "netlab/wireless/frames.hpp"

namespace netlab::format_census {

// Calls `fn(who, format)` for every format of every hand-written module. This is the list
// test_format_agreement.cpp has always walked, in its order.
template <class Fn>
void for_each_module_format(Fn&& fn) {
    const auto take = [&fn](const char* who, auto&& reg_fn) {
        packet::FormatRegistry reg;
        reg_fn(reg);
        for (const auto& f : reg.all()) fn(who, *f);
    };
    take("apps", [](packet::FormatRegistry& r) { apps::register_formats(r); });
    take("apps::tpal", [](packet::FormatRegistry& r) { apps::tpal::register_formats(r); });
    take("arp", [](packet::FormatRegistry& r) { arp::register_arp_formats(r); });
    take("atm", [](packet::FormatRegistry& r) { atm::register_formats(r); });
    take("bgp", [](packet::FormatRegistry& r) { (void)bgp::register_formats(r); });
    take("eigrp", [](packet::FormatRegistry& r) { eigrp::register_formats(r); });
    take("ethernet", [](packet::FormatRegistry& r) { ethernet::register_formats(r); });
    take("framerelay", [](packet::FormatRegistry& r) { framerelay::register_formats(r); });
    take("ip", [](packet::FormatRegistry& r) { ip::register_formats(r); });
    take("ip(segment)", [](packet::FormatRegistry& r) { ip::fwd::register_segment_format(r); });
    take("isis", [](packet::FormatRegistry& r) { isis::register_formats(r); });
    take("mpls::ldp", [](packet::FormatRegistry& r) { mpls::register_formats(r); });
    take("mpls", [](packet::FormatRegistry& r) { mpls::register_all_formats(r); });
    take("mpls::rsvp", [](packet::FormatRegistry& r) { mpls::rsvp::register_formats(r); });
    take("multicast", [](packet::FormatRegistry& r) { multicast::register_formats(r); });
    take("netaddr", [](packet::FormatRegistry& r) { (void)netaddr::formats::register_all(r); });
    take("ospf", [](packet::FormatRegistry& r) { ospf::register_formats(r); });
    take("rtesupport", [](packet::FormatRegistry& r) { rtesupport::register_formats(r); });
    take("udp", [](packet::FormatRegistry& r) { (void)udp::formats::register_all(r); });
    take("wireless", [](packet::FormatRegistry& r) { wireless::register_formats(r); });
    {  // tcp registers through a Network rather than a bare registry.
        process::Network net({.seed = 1, .partitions = 1, .threads = 1});
        tcp::register_tcp_formats(net);
        for (const auto& f : net.formats().all()) fn("tcp", *f);
    }
}

// The declarers the agreement test does not walk: `rip`, and the formats the ported reference
// models register (sim/modules/refport). They are kept apart because the ported models declare
// several formats with the reference's own widths where a hand-written module chose its own, and
// that is a separate question from the one either test asks.
template <class Fn>
void for_each_ported_format(Fn&& fn) {
    const auto take = [&fn](const char* who, auto&& reg_fn) {
        packet::FormatRegistry reg;
        reg_fn(reg);
        for (const auto& f : reg.all()) fn(who, *f);
    };
    take("rip", [](packet::FormatRegistry& r) { (void)rip::register_formats(r); });
    take("refport(tr)", [](packet::FormatRegistry& r) { (void)refport::register_tr_formats(r); });
    take("refport(ethcoax)", [](packet::FormatRegistry& r) { (void)refport::register_ethcoax_formats(r); });
    take("refport(fddi)", [](packet::FormatRegistry& r) { (void)refport::register_fddi_formats(r); });
    take("refport(wlan)", [](packet::FormatRegistry& r) { (void)refport::register_wlan_formats(r); });
    take("refport(atm)", [](packet::FormatRegistry& r) { (void)refport::register_atm_formats(r); });
    take("refport(ref)", [](packet::FormatRegistry& r) { (void)refport::register_ref_formats(r); });
}

}  // namespace netlab::format_census
