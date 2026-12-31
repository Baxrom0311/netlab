// The reference's own ICI formats, for op_ici_create to fall back to (finding K241).
//
// PROVENANCE: ours. The rows are the reference's, through ref_ici_formats.inc.
//
// Why. This product knows an ICI format only when a module declares it by hand, and the reference's
// kernel knows every `.ic.m` of the installation. A reference model that creates an ICI no module
// here declares got nil from op_ici_create where the reference gives it the ICI: tdma/tdma_mac.pr.c
// creates `tdma_mac_ind` at :427 and ends the simulation at :430 when it is nil, which is what
// stopped it, and the seven TDMA devices that name it, in the bulk census.
//
// What wins. A format the network holds -- one a module declared by hand -- is found first and this
// table is never consulted for it (opnet_c_shim.cpp, op_ici_create). Those declarations differ from
// the files in pinned, named ways (netlab_format_agreement_tests, test_ici_reference_defaults.cpp),
// and each module that declares one is the owner of that difference.
//
// How a file's attribute becomes a field. These are READINGS, of the kernel's declared types and of
// how this product's C shim already reads them (opnet_c_shim.cpp, op_ici_attr_set):
//   * integer   -> a signed integer of no declared width. The reference's varargs op_ici_attr_set
//                  reads the argument by the declared type, and an `integer` is a C int; the typed
//                  op_ici_attr_set_int64 still stores all 64 bits.
//   * double    -> a double.
//   * structure -> a 64-bit unsigned integer that holds the pointer, as `oms_job_data` does
//                  (refport_models.cpp, register_ref_formats) and as the shim's pointer KPs move it.
// A declared default becomes the field's initial value; an EMPTY one becomes none, which reads 0 or
// nil and SUCCESS, as the reference's kernel answers it (finding K2, measured).

#include "netlab/refport/ref_ici_formats.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "netlab/refport/unimplemented.hpp"
#include "opnet.h"

namespace netlab::refport {

namespace {

struct Row {
    const char* format;
    const char* file;
    const char* attr;
    char kind;
    bool has_default;
    long long int_default;
    double dbl_default;
    const char* unresolved;  // the default's text, when it is a name defined nowhere
};

constexpr Row kRows[] = {
#include "ref_ici_formats.inc"
};

struct Table {
    std::map<std::string, std::shared_ptr<const packet::Format>, std::less<>> built;
    std::map<std::string, std::string, std::less<>> refused;  // format -> the refusal's name
};

packet::FieldDef field_of(const Row& r) {
    using packet::FieldDef;
    switch (r.kind) {
        case 'd':
            return FieldDef::real(r.attr, r.has_default ? std::optional<double>(r.dbl_default) : std::nullopt);
        case 's':
            return FieldDef::uint_(r.attr, 64, r.has_default ? std::optional<std::uint64_t>(0) : std::nullopt);
        default:
            return FieldDef::int_(r.attr, 0,
                                  r.has_default ? std::optional<std::int64_t>(r.int_default) : std::nullopt);
    }
}

Table build() {
    Table t;
    std::map<std::string, std::pair<std::string, packet::FormatDef>, std::less<>> defs;
    std::vector<std::string> order;
    for (const Row& r : kRows) {
        auto [it, fresh] = defs.try_emplace(r.format, r.file, packet::FormatDef{});
        if (fresh) {
            it->second.second.name = r.format;
            order.push_back(r.format);
        }
        if (r.unresolved != nullptr && !t.refused.contains(r.format)) {
            t.refused.emplace(r.format, std::string("op_ici_create (") + r.file + ".ic.m declares the default of `" +
                                            r.attr + "` as " + r.unresolved +
                                            ", a name defined nowhere in the installation, so what the "
                                            "reference's kernel reads for it is not known; finding K241)");
        }
        it->second.second.fields.push_back(field_of(r));
    }
    for (const auto& name : order) {
        if (t.refused.contains(name)) continue;
        auto& [file, def] = defs.at(name);
        auto made = packet::Format::make(std::move(def));
        if (!made) {
            // The table is the reference's and every row of it is one of three kinds, so a format
            // that does not build is this file's defect: refuse it by name rather than skip it.
            t.refused.emplace(name, "op_ici_create (" + file + ".ic.m does not build as a format here; finding K241)");
            continue;
        }
        t.built.emplace(name, std::move(*made));
    }
    return t;
}

// A function-local static: built on first use, once, however many partitions ask at the same
// moment -- the language makes the initialisation thread-safe and the others wait for it -- and
// immutable after. ctest netlab_refport_ici_table_first_use asks from eight threads in a fresh process.
const Table& table() {
    static const Table t = build();
    return t;
}

}  // namespace

std::shared_ptr<const packet::Format> reference_ici_format(std::string_view name) {
    const Table& t = table();
    if (auto it = t.built.find(name); it != t.built.end()) return it->second;
    if (auto it = t.refused.find(name); it != t.refused.end()) unimplemented(it->second.c_str());
    return nullptr;
}

ReferenceIciCount reference_ici_format_count() {
    const Table& t = table();
    return {static_cast<int>(t.built.size()), static_cast<int>(t.refused.size())};
}

}  // namespace netlab::refport
