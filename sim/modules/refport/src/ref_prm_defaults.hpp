// The attribute defaults the reference's process models declare in their .pr.m files, as
// sim/tools/opnet/prm_attrs.py reads them (ref_prm_defaults.inc, generated; do not edit it), and
// the two things the product does with them: a model's scalar attributes as the AttrDef list its
// FsmDef carries, and its compound attributes created on a module that does not carry them.
//
// PROVENANCE: ours. The values in the .inc are the reference's; this header and its .cpp are not.
#pragma once

#include <cmath>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include <optional>

#include "netlab/process/fsm.hpp"
#include "netlab/process/module.hpp"

namespace netlab::refport::prm {

enum class Op : std::uint8_t { Model, Int, Dbl, Str, Symbol, Compound, Row };

// One step of a model's defaults. Model: `i` is begsim | endsim << 1. Int / Dbl / Str: an
// attribute (depth 0) or a row's field, its value in `i`, `d` or `str` (nullptr: a string with no
// default, read as ""), and at depth 0 its units. Symbol: the display string and number of the
// attribute before it. Compound: `i` rows follow, each a Row op whose fields are one level deeper.
struct PrmOp {
    Op op;
    int depth;
    const char* name;
    const char* str;
    std::int64_t i;
    double d;
    const char* units;
};

inline constexpr PrmOp kPrmOps[] = {
#define NETLAB_PRM_MODEL(name, begsim, endsim, ...) \
    {Op::Model, 0, name, nullptr, ((begsim) ? 1 : 0) | ((endsim) ? 2 : 0), 0.0, nullptr}, __VA_ARGS__
#include "ref_prm_defaults.inc"
#undef NETLAB_PRM_MODEL
};

// The index of `model`'s Model op; a model the .inc does not hold does not compile.
consteval std::size_t index_of(std::string_view model) {
    for (std::size_t k = 0; k < std::size(kPrmOps); ++k)
        if (kPrmOps[k].op == Op::Model && model == kPrmOps[k].name) return k;
    throw "this model is not in ref_prm_defaults.inc: add it to GENERATED in prm_attrs.py and --write";
}

// The model's ops after its Model op, up to the next model.
std::span<const PrmOp> ops_at(std::size_t model_index);

inline bool begsim_at(std::size_t k) { return (kPrmOps[k].i & 1) != 0; }
inline bool endsim_at(std::size_t k) { return (kPrmOps[k].i & 2) != 0; }

// The depth-0 scalars, with their units and symbols, in file order.
std::vector<process::AttrDef> attr_defs_at(std::size_t model_index);

// Every depth-0 compound the module does not already carry, with its default rows.
process::KpStatus declare_compounds_at(process::Network& net, process::ObjId module, std::size_t model_index);

// The Model op of `model`, at run time (index_of is the compile-time form).
std::optional<std::size_t> find_model(std::string_view model);

// One more row on `compound` (an existing compound object), filled as the FIRST default row the
// model's .pr.m declares for the compound named `compound_name`, nested compounds included, exactly
// as declare_compounds_at fills it. NotFound when the model declares no such compound or no row.
process::KpResult<process::ObjId> add_default_row(process::Network& net, process::ObjId compound,
                                                  std::size_t model_index, std::string_view compound_name);

}  // namespace netlab::refport::prm
