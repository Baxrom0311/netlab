// netlab_native_defaults: the declared attribute defaults of every process model this product
// implements itself, as one tab-separated row per attribute, for sim/tools/opnet/census/
// native_defaults.py to compare with the reference's .pr.m defaults.
//
//   netlab_native_defaults            print the rows
//
// PROVENANCE: ours. "This product's own" is measured, not listed: every name the full registry
// holds (register_all_process_models) that the reference's port alone does not register
// (refport::register_ref_models), and that is not a `ref:` name. Each model is built once and its
// FsmDef::attributes read: the scalar defaults Network::add_module writes on a module of it.
//
// Columns: model, attribute, kind (int, double, string, objid), default, symbols (`name=value`,
// joined by `|`, in declaration order). A string default is written with tab, newline and
// backslash escaped as \t, \n and \\; a double in the shortest form that reads back exact.
#include <charconv>
#include <cstdio>
#include <iostream>
#include <memory>
#include <set>
#include <string>
#include <variant>

#include "netlab/apps/register.hpp"
#include "netlab/process/module.hpp"
#include "netlab/process/process.hpp"
#include "netlab/refport/ref_process.hpp"
#include "netlab/registry/all_models.hpp"

using namespace netlab;

namespace {

std::string escaped(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '\t') out += "\\t";
        else if (c == '\n') out += "\\n";
        else if (c == '\\') out += "\\\\";
        else out += c;
    }
    return out;
}

std::string number(double d) {
    char buf[64];
    const auto r = std::to_chars(buf, buf + sizeof buf, d);
    return std::string(buf, r.ptr);
}

}  // namespace

int main() {
    process::Network all(process::NetworkConfig{});
    const auto reg = registry::register_all_process_models(all, std::make_shared<apps::AppsEnv>());
    if (!reg.refusals.empty()) {
        for (const auto& r : reg.refusals) std::cerr << "netlab_native_defaults: refused: " << r << "\n";
        return 1;
    }
    process::Network ref_only(process::NetworkConfig{});
    if (!refport::register_ref_models(ref_only.models())) {
        std::cerr << "netlab_native_defaults: registering the reference's port alone failed\n";
        return 1;
    }
    const auto ref_names = ref_only.models().names();
    const std::set<std::string> ref(ref_names.begin(), ref_names.end());

    std::cout << "#model\tattribute\tkind\tdefault\tsymbols\n";
    for (const auto& name : all.models().names()) {
        if (ref.contains(name) || name.starts_with("ref:")) continue;
        const process::ProcessFactory* f = all.models().find(name);
        if (f == nullptr) continue;
        const std::unique_ptr<process::Process> p = (*f)();
        if (!p) {
            std::cerr << "netlab_native_defaults: model " << name << " built nothing\n";
            return 1;
        }
        for (const process::AttrDef& d : p->fsm().attributes) {
            std::string kind, value;
            if (const auto* i = std::get_if<std::int64_t>(&d.default_value)) kind = "int", value = std::to_string(*i);
            else if (const auto* x = std::get_if<double>(&d.default_value)) kind = "double", value = number(*x);
            else if (const auto* s = std::get_if<std::string>(&d.default_value)) kind = "string", value = escaped(*s);
            else kind = "objid", value = std::to_string(static_cast<unsigned long long>(std::get<process::ObjId>(d.default_value)));
            std::string syms;
            for (const auto& [sname, sval] : d.symbols) {
                if (!syms.empty()) syms += '|';
                syms += escaped(sname) + "=" + number(sval);
            }
            std::cout << name << '\t' << escaped(d.name) << '\t' << kind << '\t' << value << '\t' << syms << '\n';
        }
    }
    return 0;
}
