// PROVENANCE: ours. Moved from registry/src/instantiate.cpp on 2026-12-30, unchanged; the
// commentary is in netlab/model/attr_write.hpp.
#include "netlab/model/attr_write.hpp"

#include <algorithm>
#include <variant>

namespace netlab::model {

std::string_view kind_name(const process::AttrValue& v) {
    if (std::holds_alternative<std::int64_t>(v)) return "an integer";
    if (std::holds_alternative<double>(v)) return "a number";
    if (std::holds_alternative<std::string>(v)) return "a string";
    return "a compound";
}

bool kinds_agree(const process::AttrValue& declared, const process::AttrValue& given) {
    // A number for a number: int and double are interchangeable, which every attribute in this
    // product already relies on (`process::attr_as_double` reads either).
    const bool d_num = std::holds_alternative<std::int64_t>(declared) || std::holds_alternative<double>(declared);
    const bool g_num = std::holds_alternative<std::int64_t>(given) || std::holds_alternative<double>(given);
    if (d_num && g_num) return true;
    return declared.index() == given.index();
}

// A model::Value as the process layer's AttrValue. The process layer has four kinds -- int64,
// double, string and ObjId -- and a compound attribute is an object that exists only in a live
// network, so a Compound or List has no AttrValue: `write_compound` below makes the object.
std::optional<process::AttrValue> to_attr(const Value& v) {
    switch (v.kind) {
        case ValueKind::Int: return process::AttrValue{v.i};
        case ValueKind::Double: return process::AttrValue{v.d};
        case ValueKind::Bool: return process::AttrValue{static_cast<std::int64_t>(v.b ? 1 : 0)};
        case ValueKind::String: return process::AttrValue{v.s};
        default: return std::nullopt;
    }
}

// A Compound or List value, written as the objects the process layer keeps a compound attribute
// in -- the shape `ip::apply_config` and `op_ima_obj_attr_get` on a compound both use (spec 16 of
// sim/docs/spec-ip-icmp.md): a Compound is one compound object `name` under `owner` whose fields are
// its attributes; a List is one compound object `name` whose ROWS are its elements, each element a
// Compound whose fields are the row's attributes. Either may nest. A list of plain values (the
// device library's `ecc threshold`, a vector) has no such object and is skipped, as every
// Compound and List was until format minor 4 - and with them every configuration the IP layer
// reads. Anything deeper than the model format allows is refused.
bool rows_of_compounds(const Value& v) {
    return std::all_of(v.items.begin(), v.items.end(), [](const Value& e) { return e.kind == ValueKind::Compound; });
}

std::optional<std::string> write_compound(process::Network& net, process::ObjId owner, const std::string& name,
                                          const Value& v, const std::string& where, int depth) {
    if (depth > model::kMaxValueDepth) return where + ": attribute '" + name + "' nests too deeply";
    auto fields = [&](process::ObjId obj, const std::vector<model::NamedValue>& fs) -> std::optional<std::string> {
        for (const model::NamedValue& f : fs) {
            if (f.value.kind == ValueKind::List && !rows_of_compounds(f.value)) {
                continue;
            } else if (f.value.kind == ValueKind::Compound || f.value.kind == ValueKind::List) {
                if (auto why = write_compound(net, obj, f.name, f.value, where, depth + 1)) return why;
            } else if (auto a = to_attr(f.value)) {
                net.set_attr(obj, f.name, *a);
            } else {
                return where + ": attribute '" + name + "' field '" + f.name + "' has a kind the process layer has no value for";
            }
        }
        return std::nullopt;
    };
    auto comp = net.add_compound(owner, name);
    if (!comp) return where + ": the engine refused compound attribute '" + name + "'";
    if (v.kind == ValueKind::Compound) return fields(*comp, v.fields);
    for (std::size_t i = 0; i < v.items.size(); ++i) {
        const Value& e = v.items[i];
        auto row = net.add_row(*comp);
        if (!row) return where + ": the engine refused row " + std::to_string(i) + " of attribute '" + name + "'";
        if (auto why = fields(*row, e.fields)) return why;
    }
    return std::nullopt;
}

}  // namespace netlab::model
