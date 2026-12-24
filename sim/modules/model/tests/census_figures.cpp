// The device census as one generated record. census_figures.hpp says what reads and writes it.
#include "census_figures.hpp"

#include <algorithm>
#include <fstream>
#include <memory>
#include <sstream>
#include <stdexcept>

#include "json_codec.hpp"
#include "netlab/apps/config.hpp"
#include "netlab/process/process.hpp"
#include "netlab/refport/bulk_models.hpp"
#include "netlab/registry/all_models.hpp"

namespace fs = std::filesystem;

namespace netlab::census {

std::size_t Figures::count(std::string_view key) const {
    for (const auto& [k, v] : counts)
        if (k == key) return v;
    throw std::logic_error("census: no figure named " + std::string(key));
}

std::vector<model::Model> load_library(const fs::path& dir) {
    std::vector<fs::path> files;
    for (const auto& e : fs::directory_iterator(dir))
        if (e.is_regular_file() && e.path().extension() == ".json") files.push_back(e.path());
    std::sort(files.begin(), files.end());
    if (files.empty()) throw std::runtime_error("census: no device documents under " + dir.string());
    std::vector<model::Model> out;
    for (const auto& f : files) {
        std::ifstream in(f, std::ios::binary);
        std::ostringstream ss;
        ss << in.rdbuf();
        auto m = model::json::from_json(ss.str());
        if (!m) throw std::runtime_error("census: " + f.filename().string() + " does not load");
        out.push_back(std::move(*m));
    }
    return out;
}

model::AvailableModels product_models() {
    process::Network net(process::NetworkConfig{});
    const auto r = registry::register_all_process_models(net, std::make_shared<apps::AppsEnv>());
    if (!r.refusals.empty()) {
        std::string s = "census: assembling the registry refused";
        for (const std::string& x : r.refusals) s += "\n  " + x;
        throw std::runtime_error(s);
    }
    model::AvailableModels out;
    for (std::string& n : net.models().names()) out.insert(std::move(n));
    return out;
}

Figures measure(const std::vector<model::Model>& library, const model::AvailableModels& have) {
    std::vector<const model::NodeModel*> devices;
    for (const auto& m : library)
        for (const auto& nm : m.node_models) devices.push_back(&nm);
    const auto c = model::census(devices, have);

    Figures f;
    std::size_t one_short = 0, one_short_txfree = 0, one_short_d2 = 0;
    std::map<std::string, std::pair<std::size_t, std::size_t>, std::less<>> by_model;
    // The devices the D3 case of netlab_device_coverage_tests runs through the kernel ("every
    // device the transceiver mapping unlocked runs through the kernel"): D2 with transceivers. What
    // they hold is read off the document here and off the running modules there.
    std::size_t run = 0, pttx = 0, ptrx = 0, butx = 0, burx = 0, ratx = 0, rarx = 0;
    // The buildable devices that name a model the bulk import landed (refport/bulk_models.hpp):
    // what "every device a bulk-imported model completed runs" runs, and what is smoke-tested only.
    const auto& bulk = refport::bulk_model_names();
    std::size_t bulk_in_registry = 0, bulk_devices = 0;
    for (const std::string& b : bulk)
        if (have.find(b) != have.end()) ++bulk_in_registry;
    for (std::size_t i = 0; i < c.per_device.size(); ++i) {
        const auto& d = c.per_device[i];
        if (d.buildable() && std::any_of(d.required.begin(), d.required.end(), [&bulk](const std::string& r) {
                return std::find(bulk.begin(), bulk.end(), r) != bulk.end();
            }))
            ++bulk_devices;
        if (d.missing.size() == 1) {
            ++one_short;
            if (d.shape.transceivers == 0) ++one_short_txfree;
            auto& [n, at_once] = by_model[d.missing.front()];
            ++n;
            if (d.unbuildable.empty()) { ++one_short_d2; ++at_once; }
        }
        if (d.model_complete()) f.model_complete.emplace_back(d.name, d.buildable());
        if (d.model_complete() && !d.buildable()) {
            std::string why = d.unbuildable.empty() ? std::string() : d.unbuildable.front();
            std::replace(why.begin(), why.end(), '\n', ' ');
            f.refused.emplace_back(d.name, why);
        }
        if (!d.buildable() || d.shape.transceivers == 0) continue;
        ++run;
        for (const auto& m : devices[i]->modules) {
            const auto med = model::medium_of(m);
            if (med == model::Medium::None) continue;
            const bool tx = m.kind == model::ModuleKind::Transmitter;
            if (med == model::Medium::Bus) ++(tx ? butx : burx);
            else if (med == model::Medium::Radio) ++(tx ? ratx : rarx);
            else ++(tx ? pttx : ptrx);
        }
    }
    std::sort(f.model_complete.begin(), f.model_complete.end());
    std::sort(f.refused.begin(), f.refused.end());
    f.registry.assign(have.begin(), have.end());
    for (const auto& [name, v] : by_model) f.one_short_by_model.emplace_back(name, v.first, v.second);
    std::stable_sort(f.one_short_by_model.begin(), f.one_short_by_model.end(),
                     [](const auto& a, const auto& b) { return std::get<1>(a) > std::get<1>(b); });

    f.counts = {
        {"registry", have.size()},
        {"devices", c.devices},
        {"library_models", c.required_all.size()},
        {"d0", c.module_less},
        {"d1", c.model_complete},
        {"d2", c.buildable},
        {"partial", c.partial},
        {"uncovered", c.uncovered},
        {"one_short", one_short},
        {"one_short_d2", one_short_d2},
        {"one_short_txfree", one_short_txfree},
        {"refused", f.refused.size()},
        {"run_with_transceivers", run},
        {"pt_tx", pttx},
        {"pt_rx", ptrx},
        {"bus_tx", butx},
        {"bus_rx", burx},
        {"radio_tx", ratx},
        {"radio_rx", rarx},
        {"bulk_models", bulk_in_registry},
        {"bulk_devices_run", bulk_devices},
    };
    return f;
}

std::string render_expected(const Figures& f) {
    std::ostringstream o;
    o << "# The device census of this tree, generated by `netlab_census --write`\n"
         "# (sim/modules/model/tests/census_tool.cpp). DO NOT EDIT: run the tool, review the diff, commit.\n"
         "# netlab_device_coverage_tests compares what it measures with every count here, exactly, and\n"
         "# ctest netlab_census_current fails when this file or the block in sim/docs/node-models.md is stale.\n"
         "# A merge conflict in this file: take either side, run `netlab_census --write`, review, commit.\n";
    for (const auto& [k, v] : f.counts) {
        // read_expected tells a count from a list line by its first word, so the two must not meet.
        if (k == "model" || k == "device" || k == "refusal" || k == "short")
            throw std::logic_error("census: a count may not be named like a list line: " + k);
        o << k << ' ' << v << '\n';
    }
    o << "# the registry, by name\n";
    for (const auto& n : f.registry) o << "model " << n << '\n';
    o << "# model-complete (D1) devices, by name; D2 = also buildable\n";
    for (const auto& [n, b] : f.model_complete) o << "device " << n << (b ? " D2" : " D1") << '\n';
    o << "# model-complete and refused by name: the first reason\n";
    for (const auto& [n, why] : f.refused) o << "refusal " << n << " -- " << why << '\n';
    o << "# exactly one model short, by the model: devices, of which D2 the moment it lands\n";
    for (const auto& [n, k, d2] : f.one_short_by_model) o << "short " << n << ' ' << k << ' ' << d2 << '\n';
    return o.str();
}

namespace {

// Prose wrapped at 100 columns, as the documents are written.
std::string wrap(const std::string& s) {
    std::string out, line;
    std::istringstream words(s);
    for (std::string w; words >> w;) {
        if (!line.empty() && line.size() + 1 + w.size() > 100) {
            out += line + '\n';
            line.clear();
        }
        line += (line.empty() ? "" : " ") + w;
    }
    return out + line + '\n';
}

}  // namespace

std::string render_doc_block(const Figures& f) {
    std::ostringstream o;
    o << kDocBegin << "\n\n"
      << "| | devices, this tree |\n|---|---|\n"
      << "| process models in the registry | **" << f.count("registry") << "** |\n"
      << "| in the library | **" << f.count("devices") << "**, naming " << f.count("library_models")
      << " process models |\n"
      << "| **D0** module-less | **" << f.count("d0") << "** |\n"
      << "| **D1** model-complete | **" << f.count("d1") << "** |\n"
      << "| **D2** buildable today | **" << f.count("d2") << "** |\n"
      << "| ...of which with transceivers, each run through the kernel by the D3 case | "
      << f.count("run_with_transceivers") << ", holding " << f.count("pt_tx") << " / " << f.count("pt_rx")
      << " point-to-point, " << f.count("bus_tx") << " / " << f.count("bus_rx") << " bus and "
      << f.count("radio_tx") << " / " << f.count("radio_rx") << " radio transmitters / receivers |\n"
      << "| ...of which naming a bulk-imported model, smoke-tested only (sim/docs/bulk-import.md) | "
      << f.count("bulk_devices_run") << ", through " << f.count("bulk_models") << " models |\n"
      << "| model-complete and refused by name | " << f.count("refused") << " |\n"
      << "| partially covered | " << f.count("partial") << " |\n"
      << "| no model at all | " << f.count("uncovered") << " |\n"
      << "| exactly one model short | " << f.count("one_short") << " |\n"
      << "| ...of which D2 the moment that model lands | " << f.count("one_short_d2") << " |\n"
      << "| ...of which transceiver-free | **" << f.count("one_short_txfree") << "** |\n\n";
    std::string prose = "Refused by name although model-complete:";
    for (std::size_t i = 0; i < f.refused.size(); ++i)
        prose += std::string(i == 0 ? " " : ", ") + '`' + f.refused[i].first + '`';
    prose += ". One model short, by the model, where it would complete more than one device "
             "(devices/of which D2 at once):";
    bool first = true;
    for (const auto& [n, k, d2] : f.one_short_by_model) {
        if (k < 2) continue;
        prose += std::string(first ? " " : ", ") + '`' + n + "` " + std::to_string(k) + "/" + std::to_string(d2);
        first = false;
    }
    prose += ". The registry's names, every D1 device and each refusal's reason are in "
             "`sim/modules/model/tests/census.expected`.";
    o << wrap(prose) << '\n' << kDocEnd;
    return o.str();
}

std::map<std::string, std::size_t, std::less<>> read_expected(const fs::path& file) {
    std::ifstream in(file);
    if (!in) throw std::runtime_error("census: cannot read " + file.string());
    std::map<std::string, std::size_t, std::less<>> out;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        const auto sp = line.find(' ');
        const std::string key = line.substr(0, sp);
        if (key == "model" || key == "device" || key == "refusal" || key == "short") continue;
        const std::string val = sp == std::string::npos ? std::string() : line.substr(sp + 1);
        if (val.empty() || val.find_first_not_of("0123456789") != std::string::npos)
            throw std::runtime_error("census: malformed line in " + file.string() + ": " + line);
        out[key] = std::stoull(val);
    }
    return out;
}

}  // namespace netlab::census
