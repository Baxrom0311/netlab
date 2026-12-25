#include "netlab/model/coverage.hpp"

#include <algorithm>
#include <map>

namespace netlab::model {

std::vector<std::string> required_process_models(const NodeModel& nm) {
    AvailableModels s;
    for (const Module& m : nm.modules)
        if (!m.process_model.empty()) s.insert(m.process_model);
    return {s.begin(), s.end()};
}

std::vector<std::string> missing_process_models(const NodeModel& nm, const AvailableModels& have) {
    std::vector<std::string> out;
    for (std::string& n : required_process_models(nm))
        if (have.find(n) == have.end()) out.push_back(std::move(n));
    return out;
}

namespace {

const Value* attr_of(const Module& m, std::string_view name) {
    for (const NamedValue& nv : m.attrs)
        if (nv.name == name) return &nv.value;
    return nullptr;
}

// Whether the module's `packet formats` list names `format`.
bool carries_format(const Module& m, std::string_view format) {
    const Value* v = attr_of(m, "packet formats");
    if (v == nullptr || v->kind != ValueKind::List) return false;
    return std::any_of(v->items.begin(), v->items.end(), [format](const Value& x) {
        return (x.kind == ValueKind::String || x.kind == ValueKind::Enum) && x.s == format;
    });
}

}  // namespace

Medium medium_of(const Module& m) {
    if (m.kind != ModuleKind::Transmitter && m.kind != ModuleKind::Receiver) return Medium::None;
    const Value* v = attr_of(m, "transceiver");
    if (v == nullptr || (v->kind != ValueKind::String && v->kind != ValueKind::Enum)) return Medium::Unrecorded;
    const std::string& s = v->s;
    if (s == "ptp") return Medium::Ptp;
    if (s == "bus") return Medium::Bus;
    if (s == "radio") return Medium::Radio;
    return Medium::Unrecorded;
}

std::int64_t channel_count(const Module& m) {
    const Value* v = attr_of(m, "channel count");
    return v != nullptr && v->kind == ValueKind::Int ? v->i : 0;
}

TransceiverModel transceiver_model(const Module& m) {
    const Medium med = medium_of(m);
    if (med == Medium::None) return {{}, "module '" + m.name + "' is not a transceiver"};
    const bool tx = m.kind == ModuleKind::Transmitter;
    const std::int64_t ch = channel_count(m);
    switch (med) {
        case Medium::Ptp:
            // Our point-to-point transceiver models carry as many channels as the module declares
            // (ethernet/src/transceiver.cpp): channel i is input stream i of the transmitter and
            // output stream i of the receiver, and a link joins channel i to channel i. Four
            // devices of the library declare four (`ethernet_station_adv` and the three like it);
            // what the reference does with channels 1 to 3 is sim/docs/node-models.md section 3.
            // A transceiver that records no channel count is refused: its channels are unknown.
            if (ch < 1)
                return {{}, "transceiver '" + m.name + "' declares " + std::to_string(ch) +
                                " channels, and a point-to-point transceiver needs at least one"};
            return {tx ? "eth_pt_tx" : "eth_pt_rx", {}};
        case Medium::Bus: {
            // A bus transceiver is a TAP on a shared medium, and both the carrier sense and the
            // collision state live on the segment's `eth_bus_medium`, a module of the bus LINK's
            // own node: the reference holds them on the link too (its dbu_* pipeline stages). So a
            // bus transceiver maps to `eth_bus_tx` / `eth_bus_rx` and is useless until it is
            // tapped onto a bus (`attach_to_bus`, device_instance.hpp); the two receiver
            // statistics its document wires are made from the medium when it is.
            //
            // REFUSED BY NAME: anything but one channel of Ethernet. Our medium is the coax
            // Ethernet pipeline -- 10 Mbit/s CSMA/CD carrier and collision state -- and the 24 bus
            // transceivers of the library that declare no packet format are the DOCSIS cable
            // modems' and head ends', 8 and 2 channels each, whose links run another pipeline.
            // Mapping those onto ours would be a guess.
            if (ch != 1)
                return {{}, "transceiver '" + m.name + "' declares " + std::to_string(ch) +
                                " channels and our bus transceiver models carry one"};
            if (!carries_format(m, "ethernet"))
                return {{}, "transceiver '" + m.name +
                                "' is on a bus that carries no `ethernet` packet format, and our bus medium "
                                "is the coax Ethernet pipeline"};
            return {tx ? "eth_bus_tx" : "eth_bus_rx", {}};
        }
        case Medium::Radio:
            // A radio's pipeline is chosen per transceiver in the node model, and the document
            // does not carry it: only the device does, through the MAC the radio serves.
            // transceiver_model(nm, m) below reads that; asked of the module alone, it refuses.
            return {{}, "transceiver '" + m.name +
                            "' is a radio, whose pipeline is named by the MAC of its device and not by "
                            "the module (ask transceiver_model with the device)"};
        case Medium::Unrecorded:
            return {{}, "transceiver '" + m.name + "' does not record its medium"};
        case Medium::None: break;
    }
    return {{}, "transceiver '" + m.name + "': unreachable"};
}

namespace {
// The process models of the module(s) a radio transceiver exchanges packets with: the one feeding
// a transmitter, or the ones a receiver feeds.
std::vector<std::string> radio_peers(const NodeModel& nm, const Module& m) {
    std::vector<std::string> out;
    const bool tx = m.kind == ModuleKind::Transmitter;
    for (const Connection& c : nm.connections) {
        if (c.kind != ConnKind::Stream) continue;
        const std::string& peer = tx ? (c.dst_module == m.name ? c.src_module : std::string{})
                                     : (c.src_module == m.name ? c.dst_module : std::string{});
        if (peer.empty()) continue;
        for (const Module& p : nm.modules)
            if (p.name == peer) out.push_back(p.process_model);
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}
}  // namespace

std::vector<std::string> wlan_radio_macs() { return {"wlan_dispatch", "wlan_mac"}; }

TransceiverModel transceiver_model(const NodeModel& nm, const Module& m) {
    if (medium_of(m) != Medium::Radio) return transceiver_model(m);
    // The one radio pipeline this product has is the WLAN one (wireless::WirelessShared: the
    // reference's wlan_* stages over dra_closure, dra_bkgnoise and dra_snr). In the reference it is
    // what the radios of a WLAN MAC carry: of the 405 node models in ~/opnet_std, the 18 that name
    // `wlan_txdel` are exactly those with a module running wlan_dispatch (17) or wlan_mac (1, the
    // discovery server), and the radios of tdma_mac and wimax_mac in the five that carry both take
    // their own (`tdma_txdel`, `wimax_*`). A jammer's are the generic dra_* stages
    // (jam_pulsed_adv.nd.m). So a radio is mapped when a WLAN MAC is what it serves, and refused by
    // the MAC's name otherwise: mapping a jammer onto the WLAN pipeline would be a guess.
    if (const std::int64_t ch = channel_count(m); ch != 1)
        return {{}, "transceiver '" + m.name + "' declares " + std::to_string(ch) +
                        " channels and our radio transceiver models carry one"};
    const auto peers = radio_peers(nm, m);
    const auto macs = wlan_radio_macs();
    for (const std::string& p : peers)
        if (std::find(macs.begin(), macs.end(), p) != macs.end())
            return {m.kind == ModuleKind::Transmitter ? "wlan_radio_tx" : "wlan_radio_rx", {}};
    std::string names;
    for (const std::string& p : peers) names += (names.empty() ? "'" : ", '") + (p.empty() ? "(none)" : p) + "'";
    return {{}, "transceiver '" + m.name + "' is a radio served by " + (names.empty() ? "no module" : names) +
                    ", and our radio medium is the WLAN pipeline, which the reference gives only to the "
                    "radios of wlan_dispatch and wlan_mac"};
}

std::vector<std::string> radio_transmitter_statistics() { return {"radio transmitter.busy"}; }
std::vector<std::string> radio_receiver_statistics() {
    return {"radio receiver.busy", "radio receiver.received power (W)", "radio receiver.signal/noise ratio (dB)"};
}

std::vector<std::string> ptp_transceiver_statistics() {
    return {"point-to-point receiver.busy", "point-to-point transmitter.busy"};
}

std::vector<std::string> bus_transmitter_statistics() { return {"bus transmitter.busy"}; }
std::vector<std::string> bus_receiver_statistics() {
    return {"bus receiver.busy", "bus receiver.collision status"};
}

StatwireSource transceiver_statwire_source(const Module& src, std::string_view src_stat) {
    const Medium med = medium_of(src);
    if (med == Medium::None)
        return {std::string(src_stat), {}};  // not a transceiver: the name passes through
    const std::string wire(src_stat);
    if (wire.size() < 4 || wire[0] != '[')
        return {{}, "statistic wire from '" + src.name + "' names '" + wire +
                        "', which carries no channel prefix"};
    const std::size_t close = wire.find("].");
    if (close == std::string::npos)
        return {{}, "statistic wire from '" + src.name + "' names '" + wire +
                        "', whose channel prefix is malformed"};
    const std::string channel = wire.substr(1, close - 1);
    // `[k].`: channel k. A point-to-point transceiver has as many as it declares, and channel k's
    // statistics are registered under the index k (channel 0's under none, as they always were);
    // a bus or radio transceiver here has the one channel the mapping accepts.
    int index = -1;
    {
        const bool digits = !channel.empty() && channel.size() <= 4 &&
                            std::all_of(channel.begin(), channel.end(), [](char c) { return c >= '0' && c <= '9'; });
        const std::int64_t k = digits ? std::stoll(channel) : -1;
        const std::int64_t have = med == Medium::Ptp ? channel_count(src) : 1;
        if (k < 0 || k >= have)
            return {{}, "statistic wire from '" + src.name + "' names channel " + channel +
                            (have == 1 ? std::string(", and a one-channel transceiver has only channel 0")
                                       : ", and the transceiver declares " + std::to_string(have) + " channels")};
        if (k > 0) index = static_cast<int>(k);
    }
    std::string stat = wire.substr(close + 2);
    if (med == Medium::Bus) {
        // `[0].bus transmitter.busy` is the transmitter's own (eth_bus_tx registers it);
        // `[0].bus receiver.busy` and `[0].bus receiver.collision status` are the tap's carrier
        // and collision state, which the medium computes for every tap.
        const bool tx = src.kind == ModuleKind::Transmitter;
        const auto known = tx ? bus_transmitter_statistics() : bus_receiver_statistics();
        if (std::find(known.begin(), known.end(), stat) == known.end())
            return {{}, "statistic wire from '" + src.name + "' names '" + stat +
                            "', which our bus transceiver models do not carry"};
        return {std::move(stat), {}, !tx};
    }
    if (med == Medium::Radio) {
        // What wlan_radio_tx and wlan_radio_rx register (wireless/src/medium.cpp, op_stat_reg of
        // stat::kRadioTxBusy, kRadioRxPower, kRadioRxBusy and kRadioRxSnr): the library's radio
        // wires name the first three, 24, 23 and 1 times.
        const bool tx = src.kind == ModuleKind::Transmitter;
        const auto known = tx ? radio_transmitter_statistics() : radio_receiver_statistics();
        if (std::find(known.begin(), known.end(), stat) == known.end())
            return {{}, "statistic wire from '" + src.name + "' names '" + stat +
                            "', which our radio transceiver models do not register"};
        return {std::move(stat), {}};
    }
    const auto known = ptp_transceiver_statistics();
    if (std::find(known.begin(), known.end(), stat) == known.end())
        return {{}, "statistic wire from '" + src.name + "' names '" + stat +
                        "', which our transceiver models do not register"};
    return {std::move(stat), {}, false, index};
}

std::vector<std::string> unbuildable_reasons(const NodeModel& nm) {
    std::vector<std::string> out;
    std::map<std::string, const Module*, std::less<>> by_name;
    for (const Module& m : nm.modules) by_name.emplace(m.name, &m);
    for (const Module& m : nm.modules) {
        switch (m.kind) {
            case ModuleKind::Processor:
            case ModuleKind::Queue: continue;
            case ModuleKind::Transmitter:
            case ModuleKind::Receiver: {
                if (auto t = transceiver_model(nm, m); t.process_model.empty()) out.push_back(t.refusal);
                continue;
            }
            default:
                out.push_back("module '" + m.name + "' is of a kind process::Network cannot host");
                continue;
        }
    }
    for (const Connection& c : nm.connections) {
        if (c.kind != ConnKind::StatWire) continue;
        const auto it = by_name.find(c.src_module);
        if (it == by_name.end()) continue;  // device_instance reports the dangling reference
        if (auto r = transceiver_statwire_source(*it->second, c.src_stat); r.stat.empty() && !r.refusal.empty())
            out.push_back(r.refusal);
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

DeviceShape device_shape(const NodeModel& nm) {
    DeviceShape s;
    for (const Module& m : nm.modules) {
        switch (m.kind) {
            case ModuleKind::Processor:
            case ModuleKind::Queue: ++s.processors; break;
            case ModuleKind::Transmitter:
            case ModuleKind::Receiver: ++s.transceivers; break;
            default: ++s.others; break;
        }
    }
    for (const Connection& c : nm.connections) (c.kind == ConnKind::Stream ? s.streams : s.statwires)++;
    return s;
}

DeviceCoverage device_coverage(const NodeModel& nm, const AvailableModels& have) {
    DeviceCoverage d;
    d.name = nm.name;
    d.required = required_process_models(nm);
    for (const std::string& n : d.required)
        if (have.find(n) == have.end()) d.missing.push_back(n);
    d.shape = device_shape(nm);
    d.unbuildable = unbuildable_reasons(nm);
    if (d.unbuildable.empty() && d.shape.transceivers != 0) {
        // The models the mapping adds. They have to be registered too, or the device is no more
        // buildable than one whose own modules name something absent - so a missing transceiver
        // model is reported here, by name, rather than discovered at instantiation.
        AvailableModels want;
        for (const Module& m : nm.modules)
            if (auto t = transceiver_model(nm, m); !t.process_model.empty()) want.insert(t.process_model);
        for (const std::string& n : want) {
            d.transceiver_models.push_back(n);
            if (have.find(n) == have.end())
                d.unbuildable.push_back("the transceiver model '" + n + "' is not registered");
        }
    }
    return d;
}

Census census(const std::vector<const NodeModel*>& devices, const AvailableModels& have) {
    Census c;
    for (const NodeModel* nm : devices) {
        if (nm == nullptr) continue;
        DeviceCoverage d = device_coverage(*nm, have);
        ++c.devices;
        c.required_all.insert(d.required.begin(), d.required.end());
        if (d.module_less()) ++c.module_less;
        if (d.model_complete()) ++c.model_complete;
        if (d.buildable()) ++c.buildable;
        if (!d.required.empty() && !d.missing.empty()) {
            // Some of its models are available iff the missing set is a proper subset.
            if (d.missing.size() == d.required.size())
                ++c.uncovered;
            else
                ++c.partial;
        }
        for (const std::string& m : d.missing) ++c.missing_by_devices[m];
        c.per_device.push_back(std::move(d));
    }
    return c;
}

std::vector<std::pair<std::string, std::size_t>> Census::ranked_missing() const {
    std::vector<std::pair<std::string, std::size_t>> v(missing_by_devices.begin(), missing_by_devices.end());
    // Stable on a container already in name order, so ties stay alphabetical.
    std::stable_sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    return v;
}

}  // namespace netlab::model
