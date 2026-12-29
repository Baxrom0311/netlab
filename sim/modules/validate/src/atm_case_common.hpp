#pragma once
// PROVENANCE: ours. What the two ATM validation cases (src/case_atm_svc_call.cpp,
// src/case_atm_cbr_ubr.cpp) share: the device library's ATM documents, a write to one leaf of a
// generator's compound attribute, and the reference's route recording turned off for a run.
// Moved here from src/case_atm_svc_call.cpp on 2026-12-25, unchanged, when the second case came.
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <variant>
#include <vector>

#include "json_codec.hpp"
#include "netlab/model/model.hpp"
#include "netlab/process/module.hpp"
#include "netlab/validate/case.hpp"

// ref/src/ams_atm_global_support.ex.c:143 (reference line 139): what atm_spvx_conf's "ATM VC Record
// Routes" attribute sets (atm/atm_spvx_conf.pr.c:782-788 of the installation).
extern "C" void ams_atm_record_routes_set(int export_flag);

namespace netlab::validate::atm_case {

inline StatTarget stat(std::string owner, std::string name, Reduction red, std::string title, std::string unit,
                       EquivalenceBand band, std::string opnet_pattern, std::string comment) {
    StatTarget t;
    t.key = StatKey{std::move(owner), std::move(name), red};
    t.title = std::move(title);
    t.unit = std::move(unit);
    t.band = band;
    t.opnet_pattern = std::move(opnet_pattern);
    t.comment = std::move(comment);
    return t;
}

inline Result<model::Model> load_atm_family() {
    namespace fs = std::filesystem;
    const fs::path p = fs::path(NETLAB_VALIDATE_DEVICE_LIB_DIR) / "atm.json";
    std::ifstream in(p, std::ios::binary);
    if (!in.good()) return fail(Errc::Io, "cannot read the ATM device documents " + p.string());
    std::ostringstream ss;
    ss << in.rdbuf();
    auto m = model::json::from_json(ss.str());
    if (!m) return fail(Errc::Parse, "the ATM device documents do not parse: " + p.string());
    return std::move(*m);
}

inline const model::NodeModel* device(const model::Model& fam, const char* name) {
    for (const auto& nm : fam.node_models)
        if (nm.name == name) return &nm;
    return nullptr;
}

// Writes `value` to `name` in the first row of every compound on the way down `path` from `obj`,
// the way a user edits one leaf of a compound attribute.
inline Result<void> set_compound_leaf(process::Network& net, process::ObjId obj, const std::vector<std::string>& path,
                                      const std::string& name, process::AttrValue value) {
    for (const auto& comp : path) {
        const auto c = net.attr(obj, comp);
        if (!c || !std::holds_alternative<process::ObjId>(*c))
            return fail(Errc::Run, "the generator has no compound '" + comp + "'");
        const auto& rows = net.object(std::get<process::ObjId>(*c)).children;
        if (rows.empty()) return fail(Errc::Run, "the generator's compound '" + comp + "' has no row");
        obj = rows.front();
    }
    if (!net.attr(obj, name)) return fail(Errc::Run, "the generator has no attribute '" + name + "'");
    net.set_attr(obj, name, std::move(value));
    return {};
}

// A completed call records its route for the reference's route display, a GDF the destination's
// call process writes into the network model's directory (ref/src/ams_atm_call_dst_v3.pr.c:959,
// oms_ext_file_support.ex.c:140); a run of this product has no such directory, and
// prg_tfile_path_get refuses that kind by name. Recording writes a file and moves nothing the case
// compares. The reference turns it off with atm_spvx_conf's "ATM VC Record Routes"; this is that
// setting, put back when the run is over.
struct RecordRoutesOff {
    RecordRoutesOff() { ams_atm_record_routes_set(0); }
    ~RecordRoutesOff() { ams_atm_record_routes_set(1); }
    RecordRoutesOff(const RecordRoutesOff&) = delete;
    RecordRoutesOff& operator=(const RecordRoutesOff&) = delete;
};

inline std::string constant(double v) {
    char b[64];
    std::snprintf(b, sizeof b, "constant (%.17g)", v);
    return b;
}

}  // namespace netlab::validate::atm_case
