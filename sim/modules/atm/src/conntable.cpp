#include "netlab/atm/conntable.hpp"

namespace netlab::atm {

bool ConnTable::add(ConnEntry e, bool allow_reserved_vci) {
    if (e.in_port < 0) return false;
    if (e.in_vpi > kMaxVpi) return false;
    if (!e.terminates() && e.out_vpi > kMaxVpi) return false;
    if (!e.vp_switched) {
        if (e.in_vci > kMaxVci) return false;
        if (!allow_reserved_vci && e.in_vci < kFirstUserVci) return false;
        // The egress key only has to make sense when the entry forwards: a terminating entry's
        // out_vpi / out_vci are never used.
        if (!e.terminates()) {
            if (e.out_vci > kMaxVci) return false;
            if (!allow_reserved_vci && e.out_vci < kFirstUserVci) return false;
        }
        if (vc_.contains(VcKey{e.in_port, e.in_vpi, e.in_vci})) return false;
    } else {
        if (vp_.contains(VpKey{e.in_port, e.in_vpi})) return false;
    }
    const std::size_t idx = entries_.size();
    if (e.vp_switched) {
        vp_.emplace(VpKey{e.in_port, e.in_vpi}, idx);
    } else {
        vc_.emplace(VcKey{e.in_port, e.in_vpi, e.in_vci}, idx);
    }
    entries_.push_back(std::move(e));
    return true;
}

// A5: the reference reaches the VP descriptor first and forwards on it before it ever looks at
// the VC's own forwarding flag -- `ams_atm_trans_cell_forward`
// (`ams_atm_trans_v3.pr.c:393-500`) tests `vp_ptr->vp_switched` at `:431` and only reaches the
// VC arm at `:463` when that is false. The reserved-VCI case our VC-first rule was written for is
// handled there by a hard-coded test instead: `AMSC_CONTROL_CHANNEL_DATA`
// (`include/ams_atm_interfaces_v3.h:71-73`) is VPI 0 with VCI 5 or 6, and the FSM diverts such a
// cell to its control-cell state before the VP and VC descriptors are read at all.
const ConnEntry* ConnTable::find(PortId port, std::uint32_t vpi, std::uint32_t vci) const {
    const bool control_channel =
        vpi == kVpiSignalling && (vci == kVciSignalling || vci == kVciRouting);
    if (!control_channel) {
        if (auto it = vp_.find(VpKey{port, vpi}); it != vp_.end()) return &entries_[it->second];
    }
    if (auto it = vc_.find(VcKey{port, vpi, vci}); it != vc_.end()) return &entries_[it->second];
    // A control cell with no VC entry of its own still belongs to whatever covers its path; the
    // reference's control state falls back to the same descriptors.
    if (control_channel) {
        if (auto it = vp_.find(VpKey{port, vpi}); it != vp_.end()) return &entries_[it->second];
    }
    return nullptr;
}

ConnEntry* ConnTable::find_mut(PortId port, std::uint32_t vpi, std::uint32_t vci) {
    return const_cast<ConnEntry*>(find(port, vpi, vci));
}

std::expected<const ConnEntry*, LookupError> ConnTable::resolve(PortId port, std::uint32_t vpi,
                                                                std::uint32_t vci) const {
    const ConnEntry* e = find(port, vpi, vci);
    if (e == nullptr) return std::unexpected(LookupError::NoConnection);
    if (e->status != ConnStatus::InUse) return std::unexpected(LookupError::Released);
    return e;
}

bool ConnTable::translate(const ConnEntry& e, CellHeader& h) {
    // Record where the cell came from before the header is overwritten: once VPI/VCI are
    // rewritten there is no other way back to the ingress key.
    h.input_port = e.in_port;
    h.input_vpi = static_cast<std::int32_t>(h.vpi);
    h.input_vci = static_cast<std::int32_t>(h.vci);
    if (e.terminates()) return false;
    h.vpi = e.out_vpi;
    if (!e.vp_switched) h.vci = e.out_vci;
    h.port = e.out_port;
    return true;
}

void ConnTable::set_status(std::int32_t conn_ref, ConnStatus s) {
    for (ConnEntry& e : entries_) {
        if (e.conn_ref == conn_ref) e.status = s;
    }
}

}  // namespace netlab::atm
