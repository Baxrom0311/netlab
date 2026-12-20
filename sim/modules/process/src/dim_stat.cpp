// Dimensioned statistics. Ported from the reference's `utilities/oms/oms_dim_stat_support.ex.c`;
// the provenance note and the name mapping are in netlab/process/dim_stat.hpp, and the one
// deliberate deviation (the global arm's key) is recorded there and in sim/docs/reference-findings.md
// under finding U5.
#include "netlab/process/dim_stat.hpp"

#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"

namespace netlab::process::oms {

namespace {
// `:114` and `:121`, with the module id kept in both arms (dim_stat.hpp says why). `\x1f` rather
// than the reference's '.' between the parts, so that a group named "A" with a statistic "B.C"
// cannot key to the same descriptor as a group "A.B" with a statistic "C".
std::string join_key(std::string_view a, std::string_view b) {
    std::string s(a);
    s += '\x1f';
    s += b;
    return s;
}
}  // namespace

// The scope is unnamed on purpose: it selects which of the two tables the key is looked up in
// (`:71`, `dim_stat_desc_hash_table_ptr [stat_type]`) and is not part of the key itself, which is
// what keeps a local and a global statistic of the same name apart.
std::string DimStatTable::desc_key(ObjId module_id, std::string_view group, std::string_view stat, StatScope) {
    return join_key(join_key(std::to_string(module_id), group), stat);
}

const DimStatDesc* DimStatTable::desc(ObjId module_id, std::string_view group, std::string_view stat,
                                      StatScope scope) const {
    const auto& table = descs_[scope == StatScope::Global ? 1 : 0];
    auto it = table.find(desc_key(module_id, group, stat, scope));
    return it == table.end() ? nullptr : &it->second;
}

std::vector<std::string> DimStatTable::desc_keys(StatScope scope) const {
    std::vector<std::string> out;
    for (const auto& [k, d] : descs_[scope == StatScope::Global ? 1 : 0]) {
        (void)d;
        out.push_back(k);
    }
    return out;
}

Stathandle DimStatTable::handle_get(ObjId module_id, std::string_view group, std::string_view stat,
                                    std::string_view key, StatScope scope) const {
    const DimStatDesc* d = desc(module_id, group, stat, scope);
    if (d == nullptr) return Stathandle{};
    auto it = d->handles.find(key);
    return it == d->handles.end() ? Stathandle{} : it->second;
}

// `Oms_Dim_Stat_Reg` (`:86-186`) with `oms_dim_stat_register` (`:335-418`) folded in: the two are
// separate functions there only because the registration is reached from two places, and keeping
// them apart here would mean passing the descriptor out of the table and back.
Stathandle DimStatTable::reg(ProcessorModule& m, ObjId module_id, std::string_view group, std::string_view stat,
                             std::string_view key, StatScope scope) {
    auto& table = descs_[scope == StatScope::Global ? 1 : 0];
    const std::string dkey = desc_key(module_id, group, stat, scope);
    // `:135` and `:354` both build "<group>.<stat>" with sprintf: the first to read the declared
    // dimension, the second to register.
    const std::string full = group.empty() ? std::string(stat) : std::string(group) + "." + std::string(stat);

    bool fresh_desc = false;
    auto it = table.find(dkey);
    if (it == table.end()) {
        // `:125-150`: a descriptor this module has never registered into. Read the declared
        // ceiling ONCE, here, and start the index at zero.
        DimStatDesc fresh;
        const auto declared = m.network().declared_stat_dim(module_id, full, scope);
        fresh.max_dim_size = declared.value_or(0);
        fresh.next_dim_index = 0;
        it = table.emplace(dkey, std::move(fresh)).first;
        fresh_desc = true;
    } else {
        // `:171-182`: the descriptor exists, so this annotation key may already have a handle.
        auto h = it->second.handles.find(key);
        if (h != it->second.handles.end()) return h->second;
    }
    DimStatDesc& d = it->second;

    // `:350` -- the ceiling. `next_dim_index` counts registrations ATTEMPTED into this descriptor,
    // not series produced, which is the point of the increment's position below.
    if (d.next_dim_index >= d.max_dim_size) {
        // `:402-415`: "All the declared indices for this statistic have been used." The reference
        // prints a diagnostic under the `dim_stat_reg` ODB trace and returns an invalid handle. Ours
        // says the same thing through the network log unconditionally, because `op_sim_debug()` is
        // `false` in this tree (kp.cpp) and a trace nothing can switch on is not a diagnostic. A
        // refusal is rare by construction -- it needs a model to outgrow a ceiling its own model
        // declared -- so one line per refusal is not noise.
        const int declared = d.max_dim_size;
        if (fresh_desc) table.erase(it);
        m.network().log(std::string("dimensioned statistic refused, no index left: ") + full + " [" +
                            std::to_string(declared) + " declared]",
                        module_id);
        return Stathandle{};
    }

    // `:352-366`: allocate and register at the current index. LOCAL goes through the object
    // registration against `module_id`, GLOBAL through the plain one, and BOTH pass
    // `next_dim_index` (finding U4).
    const int index = d.next_dim_index;
    Stathandle sh{};
    if (scope == StatScope::Local) {
        sh = m.stat_obj_reg(module_id, full, index, StatScope::Local).value_or(Stathandle{});
    } else {
        sh = m.stat_reg(full, index, StatScope::Global).value_or(Stathandle{});
    }

    // `:377`, and it stands BEFORE the probe test at `:381`: an unprobed registration consumes a
    // slot. This is the second half of finding U5 and the order is the whole of it -- move this
    // line below the test and a run that collects nothing would hand out the same index for ever.
    ++d.next_dim_index;

    // `:381-400`. A handle the kernel refused because this statistic is not being collected is
    // freed and nulled there; ours is already the nil value `stat_reg` handed back, so the test is
    // the same test and the else arm has nothing to free.
    if (kp::op_stat_valid(sh)) {
        d.handles.emplace(std::string(key), sh);
        // `:159-160` inserts the descriptor into the outer table only now, on the branch where the
        // first registration into a brand-new descriptor produced a handle.
        // `:392-393` keys the handle table on the annotation string. The reference does not
        // annotate the statistic itself here -- every caller that wants the annotation visible in
        // the results calls `Oms_Dim_Stat_Annotate` or passes the same string to `op_stat_annotate`
        // itself -- so neither does this.
        return sh;
    }
    // `:162-165`: a brand-new descriptor whose FIRST registration found the statistic unprobed is
    // freed and never inserted, so the slot that `:377` just consumed is forgotten with it and the
    // next call starts again at index 0. A descriptor that is already in the table keeps the burnt
    // slot. That asymmetry is the reference's, not a simplification: the increment is inside
    // `oms_dim_stat_register` and the insert is outside it.
    if (fresh_desc) table.erase(it);
    return Stathandle{};
}

void dim_stat_write(const Stathandle& h, double value) {
    if (!dim_stat_handle_is_valid(h)) return;  // `:196-200`: otherwise, does nothing
    (void)kp::op_stat_write(h, value);
}

void dim_stat_write_t(const Stathandle& h, double value, SimTime t) {
    if (!dim_stat_handle_is_valid(h)) return;  // `:213-217`
    (void)kp::op_stat_write_t(h, value, t);
}

void dim_stat_rename(const Stathandle& h, std::string_view display_name) {
    if (!dim_stat_handle_is_valid(h)) return;  // `:229-232`
    (void)kp::op_stat_rename(h, display_name);
}

void dim_stat_annotate(const Stathandle& h, std::string_view text) {
    if (!dim_stat_handle_is_valid(h)) return;  // `:243-246`
    (void)kp::op_stat_annotate(h, text);
}

}  // namespace netlab::process::oms
