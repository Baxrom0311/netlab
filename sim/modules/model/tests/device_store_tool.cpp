// netlab_device_store: the attribute store of every library device as the run will read it, one
// line per attribute, for a before/after comparison of a change to how a device is built.
//
//   netlab_device_store [OUT]     write the dump to OUT (default: standard output)
//
// PROVENANCE: ours. Every node model of every document under library/devices is instantiated in a
// network of its own, with the registry this product assembles (register_all_process_models), the
// same way the device tests build one; a device instantiate_device refuses is listed as refused,
// with the reason, and dumped no further. Then each of its modules' compound attribute declarers is
// called, as Network::run_until calls them at the start of the run (process/src/network.cpp), so
// that what is dumped is what the models' first reads will find -- a compound the device gave the
// module, or the declarer's default. Nothing runs.
//
// The store is the network's own, replaced before anything is created by one that also remembers
// its keys (Network::use_attr_store). An object is written as its path from the node: module, then
// compound and row, a row by its index among its compound's children, so that two builds that
// create objects in another order still compare; an attribute whose value names an object of the
// node is written as that object's path. Lines are sorted.
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "json_codec.hpp"
#include "netlab/apps/register.hpp"
#include "netlab/model/device_instance.hpp"
#include "netlab/model/model.hpp"
#include "netlab/process/attributes.hpp"
#include "netlab/process/module.hpp"
#include "netlab/registry/all_models.hpp"

namespace fs = std::filesystem;
using namespace netlab;
using process::AttrValue;
using process::ObjId;

namespace {

class KeyedStore final : public process::AttrStore {
public:
    std::optional<AttrValue> get(ObjId obj, std::string_view name) const override {
        std::lock_guard g(mu_);
        auto it = m_.find(std::pair{obj, std::string(name)});
        if (it == m_.end()) return std::nullopt;
        return it->second;
    }
    bool exists(ObjId obj, std::string_view name) const override {
        std::lock_guard g(mu_);
        return m_.contains(std::pair{obj, std::string(name)});
    }
    void set(ObjId obj, std::string_view name, AttrValue v) override {
        std::lock_guard g(mu_);
        m_[std::pair{obj, std::string(name)}] = std::move(v);
    }
    std::map<std::pair<ObjId, std::string>, AttrValue> snapshot() const {
        std::lock_guard g(mu_);
        return m_;
    }

private:
    mutable std::mutex mu_;
    std::map<std::pair<ObjId, std::string>, AttrValue> m_;
};

std::string slurp(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

std::string number(double d) {
    std::ostringstream ss;
    ss.precision(17);
    ss << d;
    return ss.str();
}

}  // namespace

int main(int argc, char** argv) {
    const fs::path dir(NLM_DEVICE_LIB_DIR);
    std::vector<fs::path> files;
    for (const auto& e : fs::directory_iterator(dir))
        if (e.is_regular_file() && e.path().extension() == ".json") files.push_back(e.path());
    std::sort(files.begin(), files.end());
    std::vector<model::Model> lib;
    for (const auto& f : files) {
        auto m = model::json::from_json(slurp(f));
        if (!m) {
            std::cerr << "netlab_device_store: " << f << " does not load\n";
            return 1;
        }
        lib.push_back(std::move(*m));
    }
#ifdef NLM_DEVICE_STORE_PRESETS
    // The preset table, while it exists: the device tests apply it, so the comparison does too.
    if (auto r = model::apply_module_attr_presets(lib, slurp(dir / "module_attr_presets.tsv")); !r) {
        std::cerr << "netlab_device_store: " << r.error() << "\n";
        return 1;
    }
#endif

    std::vector<std::string> lines;
    std::size_t built = 0, refused = 0;
    for (const auto& m : lib)
        for (const auto& nm : m.node_models) {
            process::Network net(process::NetworkConfig{});
            auto store = std::make_shared<KeyedStore>();
            net.use_attr_store(store);
            if (!registry::register_all_process_models(net, std::make_shared<apps::AppsEnv>()).refusals.empty()) {
                std::cerr << "netlab_device_store: the registry refused a model\n";
                return 1;
            }
            auto inst = model::instantiate_device(net, nm);
            if (!inst) {
                lines.push_back(nm.name + "\t(refused)\t" + inst.error().message);
                ++refused;
                continue;
            }
            ++built;
            for (const auto& [name, id] : inst->modules) {
                const process::ProcessorModule* pm = net.module(id);
                if (pm == nullptr) continue;
                if (const auto* declare = net.models().declarer(pm->attrs().process_model))
                    if (auto r = (*declare)(net, id); !r)
                        lines.push_back(nm.name + "\t" + name + "\t(declarer failed)");
            }
            // Paths from the node.
            std::map<ObjId, std::string> path;
            std::vector<std::pair<ObjId, std::string>> todo;
            for (const auto& [name, id] : inst->modules) todo.emplace_back(id, name);
            while (!todo.empty()) {
                auto [id, p] = todo.back();
                todo.pop_back();
                path.emplace(id, p);
                const auto& kids = net.object(id).children;
                for (std::size_t i = 0; i < kids.size(); ++i) {
                    const auto& k = net.object(kids[i]);
                    todo.emplace_back(kids[i], p + "/" + (k.name.empty() ? "[" + std::to_string(i) + "]" : k.name + "[" + std::to_string(i) + "]"));
                }
            }
            for (const auto& [key, v] : store->snapshot()) {
                const auto at = path.find(key.first);
                if (at == path.end()) continue;  // the node itself, links, other nodes' objects
                std::string val;
                if (const auto* i = std::get_if<std::int64_t>(&v)) val = "int " + std::to_string(*i);
                else if (const auto* d = std::get_if<double>(&v)) val = "double " + number(*d);
                else if (const auto* s = std::get_if<std::string>(&v)) val = "string " + *s;
                else {
                    const auto o = path.find(std::get<ObjId>(v));
                    val = o == path.end() ? "objid (outside the node)" : "objid " + o->second;
                }
                lines.push_back(nm.name + "\t" + at->second + "\t" + key.second + "\t" + val);
            }
        }
    std::sort(lines.begin(), lines.end());
    std::ofstream file;
    if (argc > 1) file.open(argv[1], std::ios::binary | std::ios::trunc);
    std::ostream& out = argc > 1 ? static_cast<std::ostream&>(file) : std::cout;
    for (const auto& l : lines) out << l << '\n';
    std::cerr << "netlab_device_store: " << built << " devices built, " << refused << " refused, " << lines.size()
              << " lines\n";
    return 0;
}
