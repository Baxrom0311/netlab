#pragma once
// Single-queue deterministic scheduler (the building block of one partition).
//
// Queue: array-backed binary min-heap. Cancellation is lazy (O(1) mark, entry discarded when it
// surfaces) and handle-based via slot+generation. Binary heap chosen over a pairing heap:
// contiguous memory, no allocation per push, and since the order is total the pop order is fully
// determined by it, not by the heap shape.
//
// THE ORDER (finding K72, sim/docs/kernel.md "The reference's order of one instant, measured").
// Events are ordered by time, then priority, then by one of three rules (EventOrder):
//   Source   (source, seq): what this kernel did until 2026-12-22. Deterministic, and not the
//            reference's order.
//   Bounded  (time it was scheduled at, round within the instant, source, seq): a fixed-width
//            approximation. Gets events scheduled at different instants right, and the rounds of
//            one instant; orders one round by source where the reference orders it by insertion.
//   Lineage  the reference's order, insertion order: an event precedes another exactly when its
//            scheduling event ran first, or they share it and its call came first. The key is
//            (rank of the scheduling event, index of the call). With one queue the rank is a
//            counter. With several partitions (Simulation) a rank is not known until every
//            partition has passed the scheduling event's instant, so an entry refers to a RECORD
//            of its scheduling event, which holds a local sequence number until the barrier gives
//            it its global rank; simulation.cpp has the merge.
#include <cstddef>
#include <expected>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "netlab/kernel/event.hpp"

namespace netlab::kernel {

class Scheduler {
public:
    // Schedule with an auto-generated key (seq from the per-source counter).
    std::expected<EventHandle, Error> schedule(SimTime at, Priority prio, SourceId src, Callable fn);
    // Insert with a caller-built key (used to merge cross-partition / external events).
    // The caller guarantees key uniqueness. The two-argument form takes its place in the order
    // from the scheduler's own state, as an event scheduled now.
    std::expected<EventHandle, Error> insert(const EventKey& key, Callable fn);
    std::expected<EventHandle, Error> insert(const EventKey& key, EventOrd ord, Callable fn);
    // Draw the next key for `src` without scheduling (used for cross-partition outbox events).
    EventKey make_key(SimTime at, Priority prio, SourceId src);
    // The place in the order of an event scheduled NOW for time `at`: by the event currently
    // executing if there is one, else as an insertion from outside. In Lineage mode with records
    // this takes a reference on the current event's record, which the entry (or, for an event
    // handed to another partition, the barrier) gives back.
    EventOrd child_order(SimTime at);

    void set_owner(std::uint32_t o) { owner_ = o; }  // stamped into handles; cancel/pending ignore other owners
    void set_order(EventOrder o) { order_ = o; }
    EventOrder order() const { return order_; }
    // Lineage mode across partitions: ranks come from `counter`, shared by every partition and
    // only ever touched between windows; `records` makes entries refer to records (see above).
    void set_lineage(std::uint64_t* counter, bool records) {
        grank_ = counter ? counter : &own_grank_;
        records_ = records;
    }
    bool cancel(EventHandle h);  // true iff the event was pending
    bool pending(EventHandle h) const;

    SimTime now() const { return now_; }
    // Key of the event currently executing (valid inside a callable run by run_until/run_before).
    const EventKey& current_key() const { return cur_; }
    std::optional<SimTime> next_time();         // earliest live event (drops cancelled ones on top)
    std::size_t size() const { return live_; }  // live (non-cancelled) pending events
    std::size_t heap_entries() const { return heap_.size(); }  // live + not-yet-purged cancelled
    std::uint64_t executed() const { return executed_; }

    std::size_t run_until(SimTime t);       // runs events with time <= t, then now()==t
    // Runs events with time < limit; now() = last event time. `max_events` caps how many are run
    // in this call (0 = no cap); stopping early is always safe, the rest stays queued in key order.
    std::size_t run_before(SimTime limit, std::size_t max_events = 0);
    void advance_to(SimTime t);             // moves the clock forward (never backwards)

    // ---- Lineage with records: the barrier's side (caller thread, no window running) ----------
    // An executed event that scheduled something, waiting for its global rank, oldest first.
    struct Logged {
        SimTime time{};
        Priority priority = 0;
        EventOrd ord{};         // the event's OWN place: (its scheduling event, call index)
        std::uint32_t rec = 0;  // its record
        bool pfree = false;     // log_scan: its scheduling event had its rank before this pass
        std::uint64_t prank = 0;  // ... and this is it
    };
    // A run of the log with one (time, priority), as log_scan finds it.
    struct Segment {
        std::int64_t time = 0;
        Priority priority = 0;
        std::size_t begin = 0, count = 0;  // log_at() indices
        bool free = true;  // every event in it is pfree
        bool mono = true;  // within its instant this queue's priorities never went back down
    };
    // The barrier's ranking pass, in three steps (simulation.cpp, rank_before). log_scan may run
    // for every partition at once: it reads other partitions' records and writes none.
    void log_scan(std::int64_t limit_ps, std::vector<Segment>& out);
    const Logged& log_at(std::size_t i) const { return log_[log_head_ + i]; }
    // Gives entry i its rank. Distinct entries may be ranked from distinct threads.
    void log_rank_at(std::size_t i, std::uint64_t rank) {
        Rec& r = recs_[log_[log_head_ + i].rec];
        r.rank = rank;
        r.ranked = true;
    }
    void log_advance(std::size_t n) { log_head_ += n; }
    void log_trim();                          // after a ranking pass: frees what nothing refers to
    // (0, rank) once ranked, (1, local sequence) before, (2, number) for a post from outside:
    // comparable inside one partition always, across partitions unless both are (1, ...).
    std::pair<std::uint32_t, std::uint64_t> resolve(std::uint64_t a) const {
        // An event posted from outside comes after every scheduled one, ranked or not yet.
        if ((a & kOrdRef) == 0) return {a >= kOrdExternal ? 2u : 0u, a};
        const Rec& r = recs_[static_cast<std::size_t>(a & ~kOrdRef)];
        return r.ranked ? std::pair<std::uint32_t, std::uint64_t>{0u, r.rank}
                        : std::pair<std::uint32_t, std::uint64_t>{1u, r.lseq};
    }
    // For an event handed to another partition: if its scheduling event has its rank, writes the
    // rank into `ord`, gives the reference back and returns true.
    bool settle(EventOrd& ord);
    std::size_t records_live() const { return recs_.size() - rec_free_.size(); }
    std::size_t log_pending() const { return log_.size() - log_head_; }
    // Lineage: comparisons that tied on (time, priority), and those of them that had to look at
    // a record. Counted in the tie branch only.
    std::uint64_t tie_compares() const { return ties_; }
    std::uint64_t tie_resolves() const { return tie_resolves_; }

private:
    struct Slot {
        Callable fn;
        std::uint32_t gen = 1;
        bool live = false;
    };
    struct Entry {
        EventKey key;
        EventOrd ord;
        std::uint32_t slot;
        std::uint32_t gen;
    };
    struct Rec {
        std::uint64_t rank = 0;  // global, once ranked
        std::uint64_t lseq = 0;  // order of execution inside this queue
        std::uint32_t refs = 0;  // entries (and unsettled handed-over events) that refer to it
        std::uint32_t next = 0;  // next call index
        bool ranked = false;
    };
    static constexpr std::uint32_t kNoRec = 0xFFFFFFFFu;

    bool before(Entry& a, Entry& b);
    void write_out(EventOrd& ord);
    void sift_up(std::size_t i);
    void sift_down(std::size_t i);
    const Entry* top_live();  // live top entry, purging cancelled ones; nullptr if empty
    void release(std::uint32_t slot);
    void compact();  // drop cancelled entries when they dominate the heap
    std::uint64_t next_seq(SourceId src);
    void unref(std::uint64_t a);
    void push(const Entry& e);
    Entry pop();

    std::vector<Entry> heap_;
    std::vector<Slot> slots_;
    std::vector<std::uint32_t> free_;
    std::vector<std::uint64_t> seq_;                // dense sources
    std::map<SourceId, std::uint64_t> seq_sparse_;  // huge ids (e.g. kExternalSource)
    std::uint32_t owner_ = 0;
    EventOrder order_ = default_event_order();
    EventKey cur_{};
    EventOrd cur_ord_{};
    bool in_event_ = false;
    SimTime now_{};
    std::size_t live_ = 0;
    std::uint64_t executed_ = 0;
    // Lineage
    std::uint64_t own_grank_ = 0;
    std::uint64_t* grank_ = &own_grank_;
    bool records_ = false;
    std::uint64_t cur_rank_ = 0;       // one queue: the executing event's rank, 0 until it schedules
    std::uint32_t cur_next_ = 0;       // one queue: its next call index
    std::uint32_t cur_rec_ = kNoRec;   // records: the executing event's record
    std::uint64_t lseq_ = 0;
    std::vector<Rec> recs_;
    std::vector<std::uint32_t> rec_free_;
    std::vector<Logged> log_;
    std::size_t log_head_ = 0;
    std::size_t log_trim_from_ = 0;
    std::uint64_t ties_ = 0, tie_resolves_ = 0;
};

}  // namespace netlab::kernel
