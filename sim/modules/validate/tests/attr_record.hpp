// Every attribute a case builder sets, recorded as it is set, for the builder guard
// sim/tools/opnet/probes/ntm_attr_check.py (`sweep`). PROVENANCE: ours (2027-01-02).
//
// attach() hangs a listener on the network (Network::on_attr_set). It records each set_attr made
// before the run starts, which is exactly what the builder states; what the models write once the
// run has started, and what the kernel writes without set_attr (a link's rate on its transceivers,
// a process model's declared defaults), is not recorded. Each record names the node the object
// belongs to (its nearest Node ancestor; a link or other top-level object stands for itself) and
// the '/'-joined path of object names below it, and is printed as
//     SET <case> <node> <path> <attribute> <int|dbl|str|obj> <value>
// tab-separated, one a line.
#pragma once

#include <cstdio>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "netlab/process/module.hpp"

namespace netlab::validate::testing {

struct AttrRecord {
    std::string node, path, attr, kind, value;
};

inline bool is_node_type(process::ObjType t) {
    return t == process::ObjType::Node || t == process::ObjType::NodeMobile || t == process::ObjType::NodeSat;
}

inline AttrRecord make_attr_record(const process::Network& net, process::ObjId obj, std::string_view name,
                                   const process::AttrValue& v) {
    AttrRecord r;
    r.attr = std::string(name);
    std::vector<std::string> below;
    process::ObjId cur = obj;
    while (net.valid(cur)) {
        const process::Object& o = net.object(cur);
        if (is_node_type(o.type)) {
            r.node = o.name;
            break;
        }
        if (!net.valid(o.parent) || o.type == process::ObjType::SubnetFix) {
            r.node = "(" + o.name + ")";  // a link, a bus, a subnet: stands for itself
            break;
        }
        below.push_back(o.name);
        cur = o.parent;
    }
    for (auto it = below.rbegin(); it != below.rend(); ++it) r.path += (r.path.empty() ? "" : "/") + *it;
    if (const auto* i = std::get_if<std::int64_t>(&v)) r.kind = "int", r.value = std::to_string(*i);
    else if (const auto* d = std::get_if<double>(&v)) {
        char b[64];
        std::snprintf(b, sizeof b, "%.17g", *d);
        r.kind = "dbl", r.value = b;
    } else if (const auto* s = std::get_if<std::string>(&v)) r.kind = "str", r.value = *s;
    else r.kind = "obj";
    return r;
}

class AttrRecorder {
public:
    void attach(process::Network& net) {
        net.on_attr_set([this, &net](process::ObjId obj, std::string_view name, const process::AttrValue& v) {
            if (net.started()) return;
            records_.push_back(make_attr_record(net, obj, name, v));
        });
    }
    const std::vector<AttrRecord>& records() const { return records_; }
    void clear() { records_.clear(); }
    void print(const std::string& kase, std::FILE* f) const {
        for (const auto& r : records_)
            std::fprintf(f, "SET\t%s\t%s\t%s\t%s\t%s\t%s\n", kase.c_str(), r.node.c_str(), r.path.c_str(), r.attr.c_str(),
                         r.kind.c_str(), r.value.c_str());
    }

private:
    std::vector<AttrRecord> records_;
};

}  // namespace netlab::validate::testing
