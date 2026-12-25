#include "netlab/registry/all_models.hpp"

#include <utility>

#include "netlab/apps/register.hpp"
#include "netlab/arp/models.hpp"
#include "netlab/atm/processes.hpp"
#include "netlab/bgp/processes.hpp"
#include "netlab/eigrp/processes.hpp"
#include "netlab/ethernet/builder.hpp"
#include "netlab/framerelay/models.hpp"
#include "netlab/ip/processes.hpp"
#include "netlab/isis/processes.hpp"
#include "netlab/mpls/processes.hpp"
#include "netlab/ns3dev/models.hpp"
#include "netlab/multicast/node.hpp"
#include "netlab/openflow/datapath.hpp"
#include "netlab/ospf/processes.hpp"
#include "netlab/process/models.hpp"
#include "netlab/refport/ref_process.hpp"
#include "netlab/rip/rip_v3.hpp"
#include "netlab/rtesupport/processes.hpp"
#include "netlab/tcp/tcp.hpp"
#include "netlab/udp/tpal.hpp"
#include "netlab/wireless/builder.hpp"

namespace netlab::registry {
namespace {

// `to_string` for the two different failure types the entry points report. Each entry point is
// named in the message, because a refusal says a model is MISSING and the next question is always
// which registration lost it.
void note(std::vector<std::string>& out, const char* entry, const process::KpStatus& s) {
    if (!s) out.emplace_back(std::string(entry) + ": " + std::string(process::to_string(s.error())));
}
void note(std::vector<std::string>& out, const char* entry, const packet::Status& s) {
    if (!s) out.emplace_back(std::string(entry) + ": " + s.error().message);
}

}  // namespace

RegisterResult register_all_process_models(process::Network& net, apps::EnvPtr env) {
    if (!env) env = std::make_shared<apps::AppsEnv>();
    RegisterResult r;
    // See the header for why refport is first and udp is before apps.
    note(r.refusals, "refport::register_ref_models", refport::register_ref_models(net.models()));
    note(r.refusals, "refport::register_tr_formats", refport::register_tr_formats(net.formats()));
    note(r.refusals, "refport::register_atm_formats", refport::register_atm_formats(net.formats()));
    note(r.refusals, "refport::register_fddi_formats", refport::register_fddi_formats(net.formats()));
    note(r.refusals, "refport::register_igrp_formats", refport::register_igrp_formats(net.formats()));
    note(r.refusals, "udp::register_udp", udp::register_udp(net));
    apps::register_models(net, env);
    arp::register_arp(net);
    atm::register_models(net);
    eigrp::register_models(net);
    ethernet::register_models(net);
    // After the Ethernet module, whose `eth_mac_ind` this leaves alone.
    note(r.refusals, "refport::register_ethcoax_formats", refport::register_ethcoax_formats(net.formats()));
    framerelay::register_models(net);
    ip::register_models(net);
    isis::register_models(net);
    multicast::register_models(net);
    openflow::register_models(net);
    rip::register_models(net);
    tcp::register_tcp(net);
    wireless::register_models(net);
    // ns-3.46's 802.11ax access point and station (sim/docs/ns3dev.md).
    ns3dev::register_models(net);
    bgp::register_models(net.models());
    mpls::register_models(net.models());
    ospf::register_models(net.models());
    rtesupport::register_models(net.models());
    process::models::register_std_models(net.models());
    r.registered = net.models().names().size();
    return r;
}

std::vector<std::string> process_model_names() {
    process::Network net(process::NetworkConfig{});
    (void)register_all_process_models(net, nullptr);
    return net.models().names();
}

}  // namespace netlab::registry
