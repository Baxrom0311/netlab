// The attributes a case builder set on its nodes, printed for sim/tools/opnet/probes/ntm_attr_check.py
// to hold against the reference's .nt.m. PROVENANCE: ours (2027-01-01).
//
// The paths come from the file NL_ATTR_PATHS names, one `<module>\t<path>` a line, a path's steps
// joined by '/' through a compound's first row ("Wireless LAN Parameters/HCF Parameters/Status").
// Each value found is printed as `<node>\t<module>\t<path>\t<int|dbl|str>\t<value>`; a path the
// module does not have is printed with kind `absent`.
#pragma once

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "netlab/model/device_instance.hpp"
#include "netlab/process/module.hpp"

namespace netlab::validate::testing {

inline std::vector<std::pair<std::string, std::string>> attr_dump_paths() {
    std::vector<std::pair<std::string, std::string>> out;
    const char* f = std::getenv("NL_ATTR_PATHS");
    if (f == nullptr) return out;
    std::ifstream in(f);
    std::string line;
    while (std::getline(in, line)) {
        const auto tab = line.find('\t');
        if (tab != std::string::npos) out.emplace_back(line.substr(0, tab), line.substr(tab + 1));
    }
    return out;
}

inline std::optional<process::AttrValue> attr_at_path(const process::Network& net, process::ObjId obj, std::string path) {
    for (;;) {
        const auto slash = path.find('/');
        const auto v = net.attr(obj, path.substr(0, slash));
        if (!v || slash == std::string::npos) return v;
        if (!std::holds_alternative<process::ObjId>(*v)) return std::nullopt;
        const auto& rows = net.object(std::get<process::ObjId>(*v)).children;
        if (rows.empty()) return std::nullopt;
        obj = rows.front();
        path.erase(0, slash + 1);
    }
}

inline void dump_node_attrs(const process::Network& net, const std::string& node, const model::DeviceInstance& dev,
                            const std::vector<std::pair<std::string, std::string>>& paths) {
    for (const auto& [module, path] : paths) {
        const process::ObjId m = dev.module(module);
        const auto v = m == process::kInvalidObjId ? std::nullopt : attr_at_path(net, m, path);
        std::string kind = "absent", value;
        if (v) {
            if (const auto* i = std::get_if<std::int64_t>(&*v)) kind = "int", value = std::to_string(*i);
            else if (const auto* d = std::get_if<double>(&*v)) {
                char b[64];
                std::snprintf(b, sizeof b, "%.17g", *d);
                kind = "dbl", value = b;
            } else if (const auto* s = std::get_if<std::string>(&*v)) kind = "str", value = *s;
            else kind = "obj";
        }
        std::printf("ATTR\t%s\t%s\t%s\t%s\t%s\n", node.c_str(), module.c_str(), path.c_str(), kind.c_str(), value.c_str());
    }
}

}  // namespace netlab::validate::testing
