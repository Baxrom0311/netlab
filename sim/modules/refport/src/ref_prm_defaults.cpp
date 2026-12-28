// PROVENANCE: ours. See ref_prm_defaults.hpp.
#include "ref_prm_defaults.hpp"

#include <optional>
#include <string>
#include <string_view>

namespace netlab::refport::prm {

using process::AttrValue;

std::span<const PrmOp> ops_at(std::size_t model_index) {
    std::size_t end = model_index + 1;
    while (end < std::size(kPrmOps) && kPrmOps[end].op != Op::Model) ++end;
    return {kPrmOps + model_index + 1, end - model_index - 1};
}

namespace {

AttrValue value_of(const PrmOp& o) {
    switch (o.op) {
    case Op::Int: return AttrValue{o.i};
    case Op::Dbl: return AttrValue{o.d};
    default: return AttrValue{std::string(o.str ? o.str : "")};
    }
}

bool is_scalar(Op op) { return op == Op::Int || op == Op::Dbl || op == Op::Str; }

std::size_t build(process::Network& net, process::ObjId owner, std::span<const PrmOp> ops, std::size_t k,
                  process::KpStatus& status);

// The fields of the Row at ops[k - 1] (k is the first field), onto `row` when `have_row`; returns the
// index past the row.
std::size_t fill_row(process::Network& net, process::ObjId row, bool have_row, std::span<const PrmOp> ops,
                     std::size_t k, int field_depth, process::KpStatus& status) {
    while (k < ops.size() && ops[k].depth == field_depth) {
        if (ops[k].op == Op::Compound) {
            k = build(net, row, ops, k, status);
        } else {
            if (have_row) net.set_attr(row, ops[k].name, value_of(ops[k]));
            ++k;
        }
    }
    return k;
}

// The compound at ops[k] onto `owner`, rows and nested compounds included; returns the index past it.
std::size_t build(process::Network& net, process::ObjId owner, std::span<const PrmOp> ops, std::size_t k,
                  process::KpStatus& status) {
    const PrmOp& c = ops[k++];
    auto comp = net.add_compound(owner, c.name);
    if (!comp && status) status = process::kp_fail(comp.error());
    for (std::int64_t r = 0; r < c.i; ++r) {
        // ops[k] is the Row; its fields follow at depth + 2.
        const int field_depth = ops[k++].depth + 1;
        process::ObjId row{};
        if (comp) {
            auto rr = net.add_row(*comp);
            if (rr) row = *rr;
            else if (status) status = process::kp_fail(rr.error());
        }
        k = fill_row(net, row, comp.has_value(), ops, k, field_depth, status);
    }
    return k;
}

}  // namespace

std::vector<process::AttrDef> attr_defs_at(std::size_t model_index) {
    std::vector<process::AttrDef> out;
    for (const PrmOp& o : ops_at(model_index)) {
        if (o.depth != 0) continue;
        if (is_scalar(o.op)) {
            out.push_back({o.name, value_of(o), o.units ? o.units : "", "the .pr.m's declared default", {}});
        } else if (o.op == Op::Symbol && !out.empty()) {
            out.back().symbols.emplace_back(o.name, o.d);
        }
    }
    return out;
}

process::KpStatus declare_compounds_at(process::Network& net, process::ObjId module, std::size_t model_index) {
    process::KpStatus status{};
    const std::span<const PrmOp> ops = ops_at(model_index);
    std::size_t k = 0;
    while (k < ops.size()) {
        if (ops[k].op == Op::Compound && ops[k].depth == 0) {
            if (net.attr_exists(module, ops[k].name)) {
                // Skip it and everything under it.
                ++k;
                while (k < ops.size() && ops[k].depth > 0) ++k;
            } else {
                k = build(net, module, ops, k, status);
            }
        } else {
            ++k;
        }
    }
    return status;
}

std::optional<std::size_t> find_model(std::string_view model) {
    for (std::size_t k = 0; k < std::size(kPrmOps); ++k)
        if (kPrmOps[k].op == Op::Model && model == kPrmOps[k].name) return k;
    return std::nullopt;
}

process::KpResult<process::ObjId> add_default_row(process::Network& net, process::ObjId compound,
                                                  std::size_t model_index, std::string_view compound_name) {
    const std::span<const PrmOp> ops = ops_at(model_index);
    std::size_t k = 0;
    while (k < ops.size() && !(ops[k].op == Op::Compound && compound_name == ops[k].name)) ++k;
    // The compound must exist and declare at least one default row: that row is what is added.
    if (k >= ops.size() || ops[k].i < 1 || k + 1 >= ops.size() || ops[k + 1].op != Op::Row)
        return process::kp_fail(process::KpError::NotFound);
    auto row = net.add_row(compound);
    if (!row) return process::kp_fail(row.error());
    process::KpStatus status{};
    (void)fill_row(net, *row, true, ops, k + 2, ops[k + 1].depth + 1, status);
    if (!status) return process::kp_fail(status.error());
    return *row;
}

}  // namespace netlab::refport::prm

namespace netlab::refport {

process::KpResult<process::ObjId> add_default_row(process::Network& net, process::ObjId compound,
                                                  std::string_view process_model, std::string_view compound_name) {
    const auto model = prm::find_model(process_model);
    if (!model) return process::kp_fail(process::KpError::NotFound);
    return prm::add_default_row(net, compound, *model, compound_name);
}

process::KpStatus add_atm_switch_port_rows(process::Network& net, process::ObjId atm_layer, int ports) {
    using process::AttrValue;
    constexpr auto model = prm::index_of("ams_atm_layer_v3");
    if (ports < 1) return process::kp_fail(process::KpError::InvalidArgument);
    // The layer's compounds are declared at the start of the run; declared here first, so that the
    // table exists to add to. What the module already carries is left alone.
    if (auto r = prm::declare_compounds_at(net, atm_layer, model); !r) return r;
    const auto params = net.find_child(atm_layer, process::ObjType::Generic, "ATM Parameters");
    if (!params || net.object(*params).children.empty()) return process::kp_fail(process::KpError::NotFound);
    const auto table =
        net.find_child(net.object(*params).children.front(), process::ObjType::Generic, "Per-Port Configuration");
    if (!table) return process::kp_fail(process::KpError::NotFound);
    // Exactly the .pr.m's one default row, or this was called twice or on a configured layer.
    if (net.object(*table).children.size() != 1) return process::kp_fail(process::KpError::Duplicate);
    // Row 0 keeps its Port Number at the default, -1 "Auto Assigned": the node model sets only
    // its name (atm4_crossconn_adv.em.c:2972-2976 of the EMA dump).
    net.set_attr(net.object(*table).children.front(), "Port Name", AttrValue{std::string("P0")});
    for (int p = 1; p < ports; ++p) {
        auto row = prm::add_default_row(net, *table, model, "Per-Port Configuration");
        if (!row) return process::kp_fail(row.error());
        net.set_attr(*row, "Port Number", AttrValue{std::int64_t{p}});
        net.set_attr(*row, "Port Name", AttrValue{"P" + std::to_string(p)});
    }
    return {};
}

}  // namespace netlab::refport
