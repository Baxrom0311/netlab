#pragma once
// Dimensioned statistics: the registration layer a model uses when one statistic NAME carries many
// series, one per flow, per connection, per VLAN or per job, and the model does not know how many
// until the run is under way.
//
// PROVENANCE. This is a port of the reference's model-support sub-package
// `utilities/oms/oms_dim_stat_support.ex.c` and its header `include/oms_dim_stat_support.h`
// (OPNET Modeler 14.5 standard model library; the permission to use it and the obligation to mark
// it are in sim/CONTRACT.md). The data structure, the two-table split by scope, the key strings,
// the order of the ceiling test against the probe test, and the silent discard on a nil handle are
// all the reference's. What is OURS: the handle is a value rather than a `Stathandle*` into pool
// memory, the tables hang off the module rather than off two file-static hash tables, and the
// global arm is keyed per module -- each with its reason given below.
//
// The reference's names map as:
//
//   OmsT_Dim_Stat_Desc          DimStatDesc
//   OmsT_Dim_Stat_Handle        Stathandle (nil == not registered, which is what the reference's
//                               NIL pointer means)
//   Oms_Dim_Stat_Reg            DimStatTable::reg
//   Oms_Dim_Stat_Handle_Get     DimStatTable::handle_get (prototype only in the reference, see below)
//   Oms_Dim_Stat_Write          dim_stat_write
//   Oms_Dim_Stat_Write_T        dim_stat_write_t
//   Oms_Dim_Stat_Rename         dim_stat_rename
//   Oms_Dim_Stat_Annotate       dim_stat_annotate
//   Oms_Dim_Stat_Handle_Is_Valid dim_stat_handle_is_valid
//   Oms_Dim_Stat_Core_Stathandle_Get  dim_stat_core_stathandle_get
//
// `Oms_Dim_Stat_Core_Stathandle_Pointer_Get` has no counterpart: it hands out the pointer into pool
// memory, and the comment above it (`:298-304`) says the caller must have validated the handle
// first because dereferencing nil "WILL CAUSE A PROGRAM ABORT". Our handle is already the value,
// so there is nothing to hand out.
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "netlab/core/time.hpp"
#include "netlab/process/types.hpp"

namespace netlab::process {

class ProcessorModule;

namespace oms {

// `OmsT_Dim_Stat_Desc` (`include/oms_dim_stat_support.h:39-50`), one per (group, name) that a
// module registers into. `handles` is the reference's `stathandle_table_ptr`, keyed on the
// annotation string the caller supplies -- "it is required that you supply an unique statistic
// name for every statistic registration. This string will be used as a key-string to determine its
// stathandle and also avoid duplicate registrations" (`oms_dim_stat_support.ex.c:31-33`).
//
// Ordered rather than hashed, because the reference's `PrgT_String_Hash_Table` iteration order is
// never observed and ours would be: a std::map keeps `keys()` and therefore any test or dump of
// this table independent of the hash function.
struct DimStatDesc {
    int max_dim_size = 0;
    int next_dim_index = 0;
    std::map<std::string, Stathandle, std::less<>> handles;
};

// The reference keeps two file-static hash tables, indexed by `OPC_STAT_LOCAL` (0) and
// `OPC_STAT_GLOBAL` (1) (`oms_dim_stat_support.ex.c:71`). Ours hangs off the ProcessorModule, for
// two reasons: a file-static would be shared by every Network in a test binary and so would leak
// one run's registrations into the next, and -- the part that matters -- a table reachable from
// two partition threads at once is a data race whose index assignment would depend on which thread
// got there first, which CONTRACT.md's "bit-identical across thread counts and partitionings"
// forbids. See the GLOBAL note on `reg` for what that costs in fidelity.
class DimStatTable {
public:
    // `Oms_Dim_Stat_Reg` (`:86-186`). Registers, or returns the handle already registered for this
    // annotation key, and hands back the NIL handle when the statistic is past its declared
    // dimension or is not being collected this run.
    //
    // `module_id` is the object the LOCAL statistic belongs to, exactly as the reference's first
    // argument is: `:364` registers a local one with `op_stat_obj_reg (name, module_id, index)` and
    // only the global arm at `:366` uses the plain `op_stat_reg`. The reference's own comment
    // (`:356-362`) says the split is a workaround for `op_stat_obj_reg` not taking a scope, not a
    // statement about the index -- both arms pass the same `next_dim_index`, which is finding U4.
    Stathandle reg(ProcessorModule& m, ObjId module_id, std::string_view group, std::string_view stat,
                   std::string_view key, StatScope scope);

    // `Oms_Dim_Stat_Handle_Get` (`include/oms_dim_stat_support.h:64-68`). The handle this
    // (module, group, stat, key) already has, or the nil handle; registers nothing.
    // **Only the prototype ships.** A grep over the whole extraction finds the declaration and no
    // definition and no caller, so the body here is a reading of the name beside `Oms_Dim_Stat_Reg`
    // and not a port of anything; it is what a lookup-without-registering has to be.
    Stathandle handle_get(ObjId module_id, std::string_view group, std::string_view stat, std::string_view key,
                          StatScope scope) const;

    // The descriptor, for a model that wants to know how many indices are left, and for tests.
    const DimStatDesc* desc(ObjId module_id, std::string_view group, std::string_view stat, StatScope scope) const;

    // Every descriptor key in this table, sorted. For diagnostics; nothing in a run reads it.
    std::vector<std::string> desc_keys(StatScope scope) const;

private:
    // `:110-122`: a local descriptor is keyed on module id, group and name, a global one on group
    // and name alone, "as they have significance across all modules". Ours keeps the module id in
    // both, which is the one deliberate deviation in this file and is recorded in
    // sim/docs/reference-findings.md under U5: our `Stathandle` names the module that registered
    // it, so one handle cannot be shared by two modules the way the reference shares it, and the
    // index a second module's registration would get there depends on which module reached the
    // shared descriptor first -- an arrival order that is not stable across partitionings.
    static std::string desc_key(ObjId module_id, std::string_view group, std::string_view stat, StatScope scope);
    std::map<std::string, DimStatDesc, std::less<>> descs_[2];
};

// `Oms_Dim_Stat_Handle_Is_Valid` (`:251-262`): the reference tests its handle against NIL and
// nothing else, and says why at `:275-281` -- "there is no way to validate a Stathandle".
inline bool dim_stat_handle_is_valid(const Stathandle& h) { return h.valid(); }

// `Oms_Dim_Stat_Core_Stathandle_Get` (`:264-285`). An identity here, kept because the reference's
// clients call it and a port of one of those models should read the same.
inline Stathandle dim_stat_core_stathandle_get(const Stathandle& h) { return h; }

// `Oms_Dim_Stat_Write` (`:189-203`) and `Oms_Dim_Stat_Write_T` (`:206-220`). "Checks if the handle
// is valid; if yes, then writes the supplied value, otherwise, DOES NOTHING." A write through a
// handle that was refused for want of a dimension is therefore lost in silence, which is the half
// of finding U5 that costs a reader samples rather than an error.
void dim_stat_write(const Stathandle& h, double value);
void dim_stat_write_t(const Stathandle& h, double value, SimTime t);
// `Oms_Dim_Stat_Rename` (`:223-235`) and `Oms_Dim_Stat_Annotate` (`:237-249`): same nil test.
void dim_stat_rename(const Stathandle& h, std::string_view display_name);
void dim_stat_annotate(const Stathandle& h, std::string_view text);

}  // namespace oms
}  // namespace netlab::process
