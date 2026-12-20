#include "netlab/model/coverage.hpp"

#include <algorithm>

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
