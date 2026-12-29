#include "netlab/arp/models.hpp"

#include "netlab/arp/interface.hpp"

namespace netlab::arp {

process::KpStatus register_arp_models(process::ProcessModelRegistry& reg) {
    if (reg.find(kModelName)) return {};
    if (auto r = reg.add<IpArpV4>(kModelName); !r) return r;
    return reg.add_network_init("arp: the address table of the efficiency mode", &bind_address_table_at_start);
}

void register_arp(process::Network& net) {
    register_arp_formats(net.formats());
    (void)register_arp_models(net.models());
}

}  // namespace netlab::arp
