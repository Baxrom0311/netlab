#include "netlab/model/device_instance.hpp"

#include "netlab/model/coverage.hpp"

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
    // Every module's process model, the transceivers' included. A library transceiver carries no
    // `process_model` field - in the reference it is a distinct object kind and runs no process at
    // all - so its model comes from `transceiver_model`, which reads the medium the document
    // records. See netlab/model/coverage.hpp for why that is a reading and not a guess.
    std::vector<std::string> other_kinds;
    std::vector<std::string> tx_refusals;
    std::vector<MissingModel> missing;
    std::map<std::string, std::string, std::less<>> model_of;  // module name -> process model
    for (const Module& m : nm.modules) {
        std::string model;
        switch (m.kind) {
            case ModuleKind::Transmitter:
            case ModuleKind::Receiver: {
                auto t = transceiver_model(m);
                if (t.process_model.empty()) {
                    // Collected, not returned: a device can be short of process models AND carry a
                    // transceiver we cannot realise, and the models are the primary report. Every
                    // refusal is kept so a bus device with eight taps says so eight times rather
                    // than one tap at a time.
                    tx_refusals.push_back(std::move(t.refusal));
                    continue;
                }
                model = std::move(t.process_model);
                break;
            }
            case ModuleKind::Processor:
            case ModuleKind::Queue: model = m.process_model; break;
            default: other_kinds.push_back(m.name); continue;
        }
        model_of.emplace(m.name, model);
        if (model.empty()) continue;  // a Queue may legitimately carry none
        if (net.models().find(model) == nullptr) missing.push_back(MissingModel{m.name, model});
    }
    if (!missing.empty()) {
        DeviceError e{DeviceErrc::MissingProcessModels, nm.name, {}, std::move(missing)};
        e.message = "device '" + nm.name + "': " + std::to_string(e.missing.size()) +
                    " of its modules name a process model this registry does not hold: " + join(e.missing);
        return std::unexpected<DeviceError>(std::move(e));
    }
    if (!tx_refusals.empty()) {
        std::string msg = "device '" + nm.name + "': " + std::to_string(tx_refusals.size()) +
                          " of its transceivers cannot be realised: ";
        for (std::size_t i = 0; i < tx_refusals.size(); ++i) msg += (i ? "; " : "") + tx_refusals[i];
        return fail(DeviceErrc::MissingTransceiverSupport, nm.name, std::move(msg));
    }
    if (!other_kinds.empty())
        return fail(DeviceErrc::UnsupportedModuleKind, nm.name,
                    "device '" + nm.name + "': module '" + other_kinds.front() +
                        "' is of a kind process::Network cannot host (Generator/Sink/Other)");
    // And every transceiver-sourced statistic wire, before anything is created. A source statistic
    // that matches nothing is accepted by `add_out_statwire` and the wire then carries no value -
    // the hub's own `ethernet_hub_v2` reads exactly these wires to learn a port is receiving, so a
    // dead one is a device that instantiates and does not work.
    for (const Connection& c : nm.connections) {
        if (c.kind != ConnKind::StatWire) continue;
        const Module* src = nullptr;
        for (const Module& m : nm.modules)
            if (m.name == c.src_module) src = &m;
        if (src == nullptr) continue;  // reported as Structure below
        if (auto r = transceiver_statwire_source(*src, c.src_stat); r.stat.empty() && !r.refusal.empty())
            return fail(DeviceErrc::MissingTransceiverSupport, nm.name, "device '" + nm.name + "': " + r.refusal);
    }

    // --- build ---------------------------------------------------------------------------------
    auto node = net.add_node(node_name);
    if (!node) return fail(DeviceErrc::Network, nm.name, "device '" + nm.name + "': add_node refused");

    std::vector<process::SelfdescCharacteristic> sd;
    for (const auto& c : nm.selfdesc) sd.push_back({c.name, static_cast<int>(c.comparator), c.value});
    if (!net.set_selfdesc(*node, std::move(sd)))
        return fail(DeviceErrc::Network, nm.name, "device '" + nm.name + "': set_selfdesc refused");

    DeviceInstance inst;
    inst.node = *node;
    std::map<std::string, process::ObjId, std::less<>> by_name;
    for (const Module& m : nm.modules) {
        process::ModuleAttrs a;
        a.process_model = model_of[m.name];
        // A transmitter or receiver that got this far is point-to-point with one channel
        // (transceiver_model refuses the rest above), and is created as the reference's own object
        // type so that a model walking from a MAC to its transmitter to its link finds one.
        auto kind = process::ModuleKind::Processor;
        if (m.kind == ModuleKind::Queue) kind = process::ModuleKind::Queue;
        if (m.kind == ModuleKind::Transmitter) kind = process::ModuleKind::PtTx;
        if (m.kind == ModuleKind::Receiver) kind = process::ModuleKind::PtRx;
        auto id = net.add_module(*node, m.name, kind, a);
        if (!id)
            return fail(DeviceErrc::Network, nm.name,
                        "device '" + nm.name + "': add_module refused module '" + m.name + "'");
        by_name.emplace(m.name, *id);
        // The one transceiver attribute the document carries a value for. 252 of the library's
        // 9987 transceiver modules declare a `data rate`; the rest leave the channel's rate to the
        // link, which a standalone device has none of, so the model's own default stands. `delay`,
        // `ber` and `ecc threshold` are link properties in the reference too and are left alone.
        if (m.kind == ModuleKind::Transmitter || m.kind == ModuleKind::Receiver)
            for (const NamedValue& nv : m.attrs)
                if (nv.name == "data rate" && nv.value.kind == ValueKind::Double)
                    net.set_attr(*id, "data rate", process::AttrValue{nv.value.d});
        // A preset named by library/devices/module_attr_presets.tsv (apply_module_attr_presets).
        for (const NamedValue& nv : m.attrs)
            if (nv.value.kind == ValueKind::String && nv.name.ends_with(" preset"))
                net.set_attr(*id, nv.name, process::AttrValue{nv.value.s});
    }
    const auto src_mod = [&nm](std::string_view name) -> const Module* {
        for (const Module& m : nm.modules)
            if (m.name == name) return &m;
        return nullptr;
    };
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
            // `[0].point-to-point receiver.busy` -> `point-to-point receiver.busy`: the bracketed
            // number is the channel and a one-channel transceiver has only channel 0. Checked
            // above, so this cannot be empty here.
            wa.src_stat = transceiver_statwire_source(*src_mod(c.src_module), c.src_stat).stat;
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


std::expected<std::size_t, std::string> apply_module_attr_presets(std::vector<Model>& library,
                                                                  std::string_view tsv_text) {
    std::size_t applied = 0;
    while (!tsv_text.empty()) {
        const std::size_t nl = tsv_text.find('\n');
        std::string_view line = tsv_text.substr(0, nl);
        tsv_text = nl == std::string_view::npos ? std::string_view{} : tsv_text.substr(nl + 1);
        if (line.empty() || line.front() == '#') continue;
        std::string_view f[4];
        for (int i = 0; i < 4; ++i) {
            const std::size_t tab = line.find('\t');
            if ((tab == std::string_view::npos) != (i == 3)) return std::unexpected("malformed row: " + std::string(line));
            f[i] = line.substr(0, tab);
            if (i < 3) line = line.substr(tab + 1);
        }
        Module* found = nullptr;
        for (Model& doc : library)
            for (NodeModel& nm : doc.node_models)
                if (nm.name == f[0])
                    for (Module& m : nm.modules)
                        if (m.name == f[1]) found = &m;
        if (found == nullptr)
            return std::unexpected("no module '" + std::string(f[1]) + "' in device '" + std::string(f[0]) + "'");
        const std::string name = std::string(f[2]) + " preset";
        std::erase_if(found->attrs, [&name](const NamedValue& nv) { return nv.name == name; });
        found->attrs.push_back(NamedValue{name, Value::string(std::string(f[3]))});
        ++applied;
    }
    return applied;
}

}  // namespace netlab::model
