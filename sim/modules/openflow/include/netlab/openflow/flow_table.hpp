// An OpenFlow 1.3 flow table.
//
// A PRIORITY-ORDERED SET, NOT A TRIE. That is a finding, not a preference: see
// sim/tools/openflow/README.md. The specification (1.3.0, ONF TS-006) says
//
//   "The packet is matched against the table and only the highest priority flow entry that
//    matches the packet must be selected. [...] If there are multiple matching flow entries with
//    the same highest priority, the selected flow entry is explicitly undefined." (5.3)
//
// and the words "longest" and "prefix" do not appear anywhere in it. So masks express a prefix
// but a longer mask does NOT win; precedence is priority and nothing else, and longest-prefix
// match belongs to a controller as its choice of priority. This table therefore:
//
//   * orders entries by (priority descending, then an insertion sequence number) and returns the
//     first match;
//   * reports when a lookup was ambiguous - two entries matched at the same highest priority -
//     rather than quietly resolving it, because the specification says the choice is undefined
//     and a table that silently picks is a table whose behaviour cannot be tested;
//   * implements OFPFF_CHECK_OVERLAP (1 << 1) as the flag by which a controller asks the switch
//     to refuse an overlapping add up front, which is how the specification expects the ambiguity
//     to be avoided in the first place.
//
// DETERMINISM. Ordered containers only, keyed on the entry's own fields - never std::hash, never
// std::unordered_map. A flow table keyed on match fields is exactly where a hash map is reached
// for, and that would make results depend on bucket order. sim/modules/ethernet/src/ holds zero
// of either for the same reason.
//
// TIMEOUTS ARE LAZY, NOT TIMERS, following ethernet's FilteringDatabase: an entry's age is
// evaluated at lookup against the time passed in, and `sweep` removes what has expired. One
// scheduled event per entry would be both more expensive and another thing to keep deterministic.
#ifndef NETLAB_OPENFLOW_FLOW_TABLE_HPP
#define NETLAB_OPENFLOW_FLOW_TABLE_HPP

#include <cstdint>
#include <map>
#include <optional>
#include <vector>

#include "netlab/openflow/messages.hpp"

namespace netlab::openflow {

// Simulation time in nanoseconds, so the table does not depend on the kernel's SimTime and can be
// tested on its own. The caller converts.
using TimeNs = std::uint64_t;

enum class RemovedReason : std::uint8_t {
    IdleTimeout = 0,
    HardTimeout = 1,
    Delete = 2,
    GroupDelete = 3,
};

struct FlowEntry {
    std::uint16_t priority = 0;
    Match match;
    std::vector<Instruction> instructions;
    std::uint64_t cookie = 0;
    std::uint16_t idle_timeout = 0;  // seconds, 0 = never
    std::uint16_t hard_timeout = 0;  // seconds, 0 = never
    std::uint16_t flags = 0;

    TimeNs installed = 0;
    TimeNs last_used = 0;
    std::uint64_t packet_count = 0;
    std::uint64_t byte_count = 0;

    bool send_flow_rem() const { return (flags & kFlowModSendFlowRem) != 0; }
};

// What a lookup found.
struct Lookup {
    const FlowEntry* entry = nullptr;
    // True when another entry matched at the same priority. The specification leaves the choice
    // undefined, so this says "the table could not tell you" rather than hiding it.
    bool ambiguous = false;
};

enum class ModResult : std::uint8_t {
    Added,
    Replaced,   // same match and priority: the specification replaces rather than duplicates
    Modified,
    Deleted,
    Overlap,    // refused: OFPFF_CHECK_OVERLAP was set and an overlapping entry exists
    NotFound,
};

struct Removal {
    FlowEntry entry;
    RemovedReason reason = RemovedReason::Delete;
};

class FlowTable {
  public:
    explicit FlowTable(std::uint8_t table_id = 0) : id_(table_id) {}

    std::uint8_t id() const { return id_; }
    std::size_t size() const { return entries_.size(); }
    bool empty() const { return entries_.empty(); }

    // OFPFC_ADD. Replaces an entry with the same match and priority (A.3.4.1); refuses when
    // OFPFF_CHECK_OVERLAP is set and any entry of the same priority overlaps.
    ModResult add(FlowEntry e, TimeNs now, std::vector<Removal>* removed = nullptr);
    // OFPFC_DELETE_STRICT: match and priority must be equal.
    ModResult remove_strict(const Match& m, std::uint16_t priority, std::vector<Removal>* removed = nullptr);
    // OFPFC_DELETE: every entry the given match covers, at any priority.
    std::size_t remove_loose(const Match& m, std::vector<Removal>* removed = nullptr);

    // The highest-priority entry whose match the packet's fields satisfy. `fields` is the
    // packet's parsed header as OXM values, keyed by field.
    using PacketFields = std::map<OxmField, std::vector<std::byte>>;
    Lookup lookup(const PacketFields& fields, TimeNs now);
    // As lookup, and credits the entry's counters and last-used time.
    Lookup lookup_and_count(const PacketFields& fields, TimeNs now, std::uint64_t bytes);

    // Remove what has aged out. Lazy by design: nothing is scheduled, and a table that is never
    // looked at never expires anything until it is swept.
    std::vector<Removal> sweep(TimeNs now);

    // Whether two entries can match the same packet. Used by OFPFF_CHECK_OVERLAP and by the
    // ambiguity report; exposed because it is worth testing on its own.
    static bool overlaps(const Match& a, const Match& b);
    // Whether `m`'s fields all appear in, and agree with, `candidate` - the "covers" relation a
    // loose delete uses.
    static bool covers(const Match& m, const Match& candidate);
    // Whether a packet's fields satisfy a match.
    static bool matches(const Match& m, const PacketFields& fields);

  private:
    // (priority descending, insertion order ascending). Ordered, never hashed: see the file
    // comment. The sequence number breaks ties by arrival so iteration is reproducible, and it is
    // NOT a precedence rule - `Lookup::ambiguous` is how a same-priority tie is reported.
    struct Key {
        std::uint16_t priority;
        std::uint64_t seq;
        bool operator<(const Key& o) const {
            if (priority != o.priority) return priority > o.priority;  // descending
            return seq < o.seq;
        }
    };

    bool expired(const FlowEntry& e, TimeNs now) const;

    std::uint8_t id_;
    std::uint64_t next_seq_ = 0;
    std::map<Key, FlowEntry> entries_;
};

}  // namespace netlab::openflow

#endif
