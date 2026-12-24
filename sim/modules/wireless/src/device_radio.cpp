// PROVENANCE: ours. A device document's radios on the radio medium (device_radio.hpp).
#include "netlab/wireless/device_radio.hpp"

#include <utility>

#include "netlab/model/coverage.hpp"

namespace netlab::wireless {

using process::ObjId;

std::expected<RadioMediumNode, std::string> add_radio_medium(process::Network& net, WirelessShared& shared,
                                                         std::string name, kernel::PartitionId partition) {
    if (net.models().find("wlan_radio_medium") == nullptr)
        return std::unexpected<std::string>("add_radio_medium: the registry holds no wlan_radio_medium "
                                            "(wireless::register_models has not run)");
    if (auto r = WirelessShared::try_install(net, shared); !r)
        return std::unexpected<std::string>("add_radio_medium: " + r.error());
    auto node = net.add_node(std::move(name), partition);
    if (!node) return std::unexpected<std::string>("add_radio_medium: add_node refused");
    process::ModuleAttrs attrs;
    attrs.process_model = "wlan_radio_medium";
    auto medium = net.add_module(*node, "medium", process::ModuleKind::Processor, attrs);
    if (!medium) return std::unexpected<std::string>("add_radio_medium: add_module refused the medium");
    shared.set_medium(*medium);
    return RadioMediumNode{*node, *medium, partition};
}

namespace {
const model::Module* module_of(const model::NodeModel& nm, std::string_view name) {
    for (const model::Module& m : nm.modules)
        if (m.name == name) return &m;
    return nullptr;
}
}  // namespace

std::expected<RadioPort, std::string> attach_to_radio_medium(process::Network& net, WirelessShared& shared,
                                                             const RadioMediumNode& medium, const model::NodeModel& nm,
                                                             const model::DeviceInstance& dev,
                                                             std::string_view tx_module, std::string_view rx_module,
                                                             const StationOptions& opt) {
    const auto fail = [&nm](std::string why) {
        return std::unexpected<std::string>("attach_to_radio_medium: device '" + nm.name + "': " + std::move(why));
    };
    // Both modules are the device's radios, and the mapping made them wlan_radio_tx / _rx.
    const auto check = [&](std::string_view name, model::ModuleKind kind, const char* model) -> std::string {
        const model::Module* m = module_of(nm, name);
        if (m == nullptr || m->kind != kind || model::medium_of(*m) != model::Medium::Radio)
            return "'" + std::string(name) + "' is not a radio " +
                   (kind == model::ModuleKind::Transmitter ? "transmitter" : "receiver") + " of the device";
        if (model::transceiver_model(nm, *m).process_model != model)
            return "'" + std::string(name) + "' is not mapped to " + model;
        if (dev.module(name) == process::kInvalidObjId) return "'" + std::string(name) + "' was not built";
        if (shared.find_radio(dev.module(name)).has_value()) return "'" + std::string(name) + "' is already attached";
        return {};
    };
    if (std::string why = check(tx_module, model::ModuleKind::Transmitter, "wlan_radio_tx"); !why.empty())
        return fail(std::move(why));
    if (std::string why = check(rx_module, model::ModuleKind::Receiver, "wlan_radio_rx"); !why.empty())
        return fail(std::move(why));
    if (net.partition_of_node(dev.node) != medium.partition)
        return fail("its node is in partition " + std::to_string(net.partition_of_node(dev.node)) +
                    " and the radio medium in " + std::to_string(medium.partition) +
                    "; every radio shares the medium's partition");
    // The MAC: the module whose stream feeds the transmitter.
    ObjId mac = process::kInvalidObjId;
    for (const model::Connection& c : nm.connections)
        if (c.kind == model::ConnKind::Stream && c.dst_module == tx_module) mac = dev.module(c.src_module);
    RadioPort p;
    p.tx = dev.module(tx_module);
    p.rx = dev.module(rx_module);
    p.mac = mac;
    const auto [txi, rxi] = register_station_radios(shared, dev.node, p.tx, p.rx, mac, opt);
    p.tx_radio = txi;
    p.rx_radio = rxi;
    return p;
}

}  // namespace netlab::wireless
