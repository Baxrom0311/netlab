#include "netlab/model/device_instance.hpp"

#include <algorithm>
#include <charconv>
#include <map>

namespace netlab::model {
namespace {

std::unexpected<DeviceError> fail(DeviceErrc c, std::string device, std::string msg) {
    return std::unexpected<DeviceError>(DeviceError{c, std::move(device), std::move(msg), {}});
}

std::string join(const std::vector<MissingModel>& v) {
    // Every missing model, with the module that asks for it: the point of this call is that the
    // whole gap is reported once rather than one module per attempt.
    std::string s;
    for (const MissingModel& m : v) {
        if (!s.empty()) s += ", ";
        s += "module '" + m.module + "': no process factory for '" + m.process_model + "'";
    }
    return s;
}

}  // namespace

process::ObjId DeviceInstance::module(std::string_view name) const {
    for (const auto& [n, id] : modules)
        if (n == name) return id;
    return process::kInvalidObjId;
}

std::expected<DeviceInstance, DeviceError> instantiate_device(process::Network& net, const NodeModel& nm,
                                                              std::string node_name) {
    if (node_name.empty()) node_name = nm.name;

    // --- refuse before creating anything -------------------------------------------------------
    std::size_t transceivers = 0;
    std::vector<std::string> other_kinds;
    std::vector<MissingModel> missing;
    for (const Module& m : nm.modules) {
        switch (m.kind) {
            case ModuleKind::Transmitter:
            case ModuleKind::Receiver: ++transceivers; continue;
            case ModuleKind::Processor:
            case ModuleKind::Queue: break;
            default: other_kinds.push_back(m.name); continue;
        }
        if (m.process_model.empty()) continue;  // a Queue may legitimately carry none
        if (net.models().find(m.process_model) == nullptr) missing.push_back(MissingModel{m.name, m.process_model});
    }
    if (!missing.empty()) {
        DeviceError e{DeviceErrc::MissingProcessModels, nm.name, {}, std::move(missing)};
        e.message = "device '" + nm.name + "': " + std::to_string(e.missing.size()) +
                    " of its modules name a process model this registry does not hold: " + join(e.missing);
        return std::unexpected<DeviceError>(std::move(e));
    }
    if (transceivers != 0)
        return fail(DeviceErrc::MissingTransceiverSupport, nm.name,
                    "device '" + nm.name + "': " + std::to_string(transceivers) +
                        " transmitter/receiver modules, and process::Network has no transceiver object "
                        "(sim/docs/node-models.md 2a, definition D2)");
    if (!other_kinds.empty())
        return fail(DeviceErrc::UnsupportedModuleKind, nm.name,
                    "device '" + nm.name + "': module '" + other_kinds.front() +
                        "' is of a kind process::Network cannot host (Generator/Sink/Other)");

    // --- build ---------------------------------------------------------------------------------
    auto node = net.add_node(node_name);
    if (!node) return fail(DeviceErrc::Network, nm.name, "device '" + nm.name + "': add_node refused");

    DeviceInstance inst;
    inst.node = *node;
    std::map<std::string, process::ObjId, std::less<>> by_name;
    for (const Module& m : nm.modules) {
        process::ModuleAttrs a;
        a.process_model = m.process_model;
        const auto kind = m.kind == ModuleKind::Queue ? process::ModuleKind::Queue : process::ModuleKind::Processor;
        auto id = net.add_module(*node, m.name, kind, a);
        if (!id)
            return fail(DeviceErrc::Network, nm.name,
                        "device '" + nm.name + "': add_module refused module '" + m.name + "'");
        by_name.emplace(m.name, *id);
    }
    std::map<std::string, std::size_t, std::less<>> auto_instat;  // fallback numbering per destination
    for (const Connection& c : nm.connections) {
        const auto s = by_name.find(c.src_module);
        const auto d = by_name.find(c.dst_module);
        if (s == by_name.end() || d == by_name.end())
            return fail(DeviceErrc::Structure, nm.name,
                        "device '" + nm.name + "': connection '" + c.name + "' names a module that is not here");
        if (c.kind == ConnKind::Stream) {
            process::StreamAttrs sa;
            sa.src_index = static_cast<int>(c.src_index);
            sa.dest_index = static_cast<int>(c.dst_index);
            if (!net.add_stream(s->second, d->second, sa))
                return fail(DeviceErrc::Network, nm.name,
                            "device '" + nm.name + "': add_stream refused connection '" + c.name + "'");
        } else {
            process::StatwireAttrs wa;
            wa.src_stat = c.src_stat;
            // The library carries a statistic wire's instat index in `dst_stat`, as a decimal
            // string, and leaves `dst_index` at zero - see the `[devices]` case in
            // test_device_library.cpp, which asserts that the document's order IS the reference's
            // numbering. Taking the document's own number rather than counting arrivals means a
            // document whose order and numbering ever disagree is built the way it is written.
            int dest = static_cast<int>(auto_instat[c.dst_module]);
            if (int parsed = 0;
                std::from_chars(c.dst_stat.data(), c.dst_stat.data() + c.dst_stat.size(), parsed).ec == std::errc{})
                dest = parsed;
            ++auto_instat[c.dst_module];
            wa.dest_index = dest;
            if (!net.add_statwire(s->second, d->second, wa))
                return fail(DeviceErrc::Network, nm.name,
                            "device '" + nm.name + "': add_statwire refused connection '" + c.name + "'");
        }
    }
    inst.modules.assign(by_name.begin(), by_name.end());
    return inst;
}

}  // namespace netlab::model
