// PROVENANCE: ours. See ref_prm_defaults.hpp.
#include "ref_prm_defaults.hpp"

#include <string>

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
        while (k < ops.size() && ops[k].depth == field_depth) {
            if (ops[k].op == Op::Compound) {
                k = build(net, row, ops, k, status);
            } else {
                if (comp) net.set_attr(row, ops[k].name, value_of(ops[k]));
                ++k;
            }
        }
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

}  // namespace netlab::refport::prm
