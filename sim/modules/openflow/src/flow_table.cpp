#include "netlab/openflow/flow_table.hpp"

#include <algorithm>
#include <utility>

namespace netlab::openflow {
namespace {

constexpr TimeNs kNsPerSec = 1000000000ULL;

// Byte-wise masked comparison. `mask` empty means an exact match on the whole value.
bool value_agrees(std::span<const std::byte> a, std::span<const std::byte> b,
                  std::span<const std::byte> mask) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        const std::byte m = mask.empty() ? std::byte{0xff} : mask[i];
        if ((a[i] & m) != (b[i] & m)) return false;
    }
    return true;
}

std::span<const std::byte> sp(const std::vector<std::byte>& v) { return {v.data(), v.size()}; }

// Two masked values can describe the same packet when they agree wherever both care.
bool masks_can_agree(const OxmTlv& a, const OxmTlv& b) {
    if (a.value.size() != b.value.size()) return false;
    for (std::size_t i = 0; i < a.value.size(); ++i) {
        const std::byte ma = a.mask.empty() ? std::byte{0xff} : a.mask[i];
        const std::byte mb = b.mask.empty() ? std::byte{0xff} : b.mask[i];
        const std::byte both = ma & mb;
        if ((a.value[i] & both) != (b.value[i] & both)) return false;
    }
    return true;
}

}  // namespace

bool FlowTable::matches(const Match& m, const PacketFields& fields) {
    for (const auto& [key, tlv] : m.fields) {
        // A field this product does not model cannot be claimed to match. Refusing is the honest
        // answer: a non-basic class is an experimenter field whose semantics are not ours.
        if (!tlv.basic()) return false;
        const auto f = static_cast<OxmField>(tlv.field);
        const auto it = fields.find(f);
        if (it == fields.end()) return false;  // the match requires a field the packet lacks
        if (!value_agrees(sp(it->second), sp(tlv.value), sp(tlv.mask))) return false;
    }
    return true;
}

bool FlowTable::covers(const Match& m, const Match& candidate) {
    for (const auto& [key, tlv] : m.fields) {
        if (!tlv.basic()) return false;
        const OxmTlv* other = nullptr;
        for (const auto& [k2, t2] : candidate.fields) {
            if (t2.basic() && t2.field == tlv.field) {
                other = &t2;
                break;
            }
        }
        if (other == nullptr) return false;
        if (!value_agrees(sp(other->value), sp(tlv.value), sp(tlv.mask))) return false;
    }
    return true;
}

bool FlowTable::overlaps(const Match& a, const Match& b) {
    // Two matches overlap when no field forces them apart. A field present in one and absent from
    // the other is a wildcard there, which cannot separate them.
    for (const auto& [ka, ta] : a.fields) {
        if (!ta.basic()) continue;
        for (const auto& [kb, tb] : b.fields) {
            if (!tb.basic() || tb.field != ta.field) continue;
            if (!masks_can_agree(ta, tb)) return false;
        }
    }
    return true;
}

bool FlowTable::expired(const FlowEntry& e, TimeNs now) const {
    if (e.hard_timeout != 0 && now >= e.installed + static_cast<TimeNs>(e.hard_timeout) * kNsPerSec) return true;
    if (e.idle_timeout != 0 && now >= e.last_used + static_cast<TimeNs>(e.idle_timeout) * kNsPerSec) return true;
    return false;
}

ModResult FlowTable::add(FlowEntry e, TimeNs now, std::vector<Removal>* removed) {
    if ((e.flags & kFlowModCheckOverlap) != 0) {
        // "the switch must first check for any overlapping flow entries" - and an overlap is only
        // possible at the SAME priority, because a difference in priority already decides which
        // entry wins and the specification's ambiguity is about equal priority.
        for (const auto& [k, other] : entries_) {
            if (k.priority != e.priority) continue;
            if (overlaps(e.match, other.match)) return ModResult::Overlap;
        }
    }
    // An add with the same match and priority replaces the entry (A.3.4.1), keeping neither two
    // copies nor the old counters unless OFPFF_RESET_COUNTS says otherwise.
    for (auto it = entries_.begin(); it != entries_.end(); ++it) {
        if (it->first.priority != e.priority) continue;
        if (it->second.match.fields != e.match.fields) continue;
        if ((e.flags & kFlowModResetCounts) == 0) {
            e.packet_count = it->second.packet_count;
            e.byte_count = it->second.byte_count;
        }
        if (removed != nullptr) removed->push_back(Removal{it->second, RemovedReason::Delete});
        entries_.erase(it);
        e.installed = now;
        e.last_used = now;
        entries_.emplace(Key{e.priority, next_seq_++}, std::move(e));
        return ModResult::Replaced;
    }
    e.installed = now;
    e.last_used = now;
    entries_.emplace(Key{e.priority, next_seq_++}, std::move(e));
    return ModResult::Added;
}

ModResult FlowTable::remove_strict(const Match& m, std::uint16_t priority, std::vector<Removal>* removed) {
    for (auto it = entries_.begin(); it != entries_.end(); ++it) {
        if (it->first.priority != priority) continue;
        if (it->second.match.fields != m.fields) continue;
        if (removed != nullptr) removed->push_back(Removal{it->second, RemovedReason::Delete});
        entries_.erase(it);
        return ModResult::Deleted;
    }
    return ModResult::NotFound;
}

std::size_t FlowTable::remove_loose(const Match& m, std::vector<Removal>* removed) {
    std::size_t n = 0;
    for (auto it = entries_.begin(); it != entries_.end();) {
        if (covers(m, it->second.match)) {
            if (removed != nullptr) removed->push_back(Removal{it->second, RemovedReason::Delete});
            it = entries_.erase(it);
            ++n;
        } else {
            ++it;
        }
    }
    return n;
}

Lookup FlowTable::lookup(const PacketFields& fields, TimeNs now) {
    Lookup out;
    for (const auto& [k, e] : entries_) {
        if (expired(e, now)) continue;  // lazy ageing: an expired entry does not match
        if (!matches(e.match, fields)) continue;
        if (out.entry == nullptr) {
            out.entry = &e;
            continue;
        }
        // Still at the same priority? Then the specification leaves the choice undefined and the
        // caller is told so. A lower priority cannot change the answer, so the scan stops.
        if (k.priority == out.entry->priority) out.ambiguous = true;
        break;
    }
    return out;
}

Lookup FlowTable::lookup_and_count(const PacketFields& fields, TimeNs now, std::uint64_t bytes) {
    const Lookup found = lookup(fields, now);
    if (found.entry == nullptr) return found;
    for (auto& [k, e] : entries_) {
        if (&e != found.entry) continue;
        if ((e.flags & kFlowModNoPktCounts) == 0) ++e.packet_count;
        if ((e.flags & kFlowModNoBytCounts) == 0) e.byte_count += bytes;
        e.last_used = now;
        break;
    }
    return found;
}

std::vector<Removal> FlowTable::sweep(TimeNs now) {
    std::vector<Removal> out;
    for (auto it = entries_.begin(); it != entries_.end();) {
        const FlowEntry& e = it->second;
        const bool hard = e.hard_timeout != 0 &&
                          now >= e.installed + static_cast<TimeNs>(e.hard_timeout) * kNsPerSec;
        const bool idle = e.idle_timeout != 0 &&
                          now >= e.last_used + static_cast<TimeNs>(e.idle_timeout) * kNsPerSec;
        if (hard || idle) {
            // Hard beats idle when both have expired: the specification's reason codes are
            // distinct and a flow that outlived its hard timeout did so regardless of use.
            out.push_back(Removal{e, hard ? RemovedReason::HardTimeout : RemovedReason::IdleTimeout});
            it = entries_.erase(it);
        } else {
            ++it;
        }
    }
    return out;
}

}  // namespace netlab::openflow
