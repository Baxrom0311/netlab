#include "netlab/kernel/scheduler.hpp"

#include <cstdio>
#include <cstdlib>
#include <string_view>

#include <algorithm>
#include <utility>

namespace netlab::kernel {

std::string_view to_string(Error e) {
    switch (e) {
        case Error::PastTime: return "event time is in the past";
        case Error::NegativeDelay: return "negative delay";
        case Error::InvalidModule: return "invalid module id";
        case Error::InvalidPartition: return "invalid partition id";
        case Error::NegativeLookahead: return "negative lookahead";
        case Error::ZeroLookahead: return "zero lookahead across partitions";
        case Error::NoLink: return "no link declared between partitions";
        case Error::LookaheadViolation: return "delay below link lookahead";
        case Error::Running: return "operation not allowed while running";
        case Error::TraceIo: return "event trace file i/o error";
        case Error::TraceFormat: return "event trace file is malformed";
    }
    return "unknown";
}

namespace {
constexpr SourceId kDenseLimit = 1u << 20;
}

std::uint64_t Scheduler::next_seq(SourceId src) {
    if (src >= kDenseLimit) return seq_sparse_[src]++;
    if (src >= seq_.size()) seq_.resize(static_cast<std::size_t>(src) + 1, 0);
    return seq_[src]++;
}

EventOrder default_event_order() {
    static const EventOrder order = [] {
        const char* v = std::getenv("NETLAB_EVENT_ORDER");
        if (v == nullptr || *v == '\0') return kDefaultEventOrder;
        const std::string_view s{v};
        if (s == "source") return EventOrder::Source;
        if (s == "bounded") return EventOrder::Bounded;
        if (s == "lineage") return EventOrder::Lineage;
        std::fprintf(stderr, "NETLAB_EVENT_ORDER=%s: expected source, bounded or lineage\n", v);
        std::abort();
    }();
    return order;
}

EventKey Scheduler::make_key(SimTime at, Priority prio, SourceId src) {
    return EventKey{at, prio, src, next_seq(src)};
}

// May rewrite either entry's reference to a record into that record's rank, once it has one:
// the same place in the order, written out, so that an entry is looked up through its record
// once and not at every comparison it takes part in. (That is why the heap below is ours and not
// std::push_heap, whose comparison may not modify what it compares.)
bool Scheduler::before(Entry& x, Entry& y) {
    if (x.key.time != y.key.time) return x.key.time < y.key.time;
    if (x.key.priority != y.key.priority) return x.key.priority < y.key.priority;
    switch (order_) {
        case EventOrder::Source: break;
        case EventOrder::Bounded:
            if (x.ord.a != y.ord.a) return x.ord.a < y.ord.a;
            if (x.ord.b != y.ord.b) return x.ord.b < y.ord.b;
            break;
        case EventOrder::Lineage:
            ++ties_;
            if (x.ord.a != y.ord.a) {
                if (((x.ord.a | y.ord.a) & kOrdRef) != 0) {
                    write_out(x.ord);
                    write_out(y.ord);
                    if (((x.ord.a | y.ord.a) & kOrdRef) != 0) ++tie_resolves_;
                }
                const auto rx = resolve(x.ord.a), ry = resolve(y.ord.a);
                if (rx != ry) return rx < ry;
            }
            if (x.ord.b != y.ord.b) return x.ord.b < y.ord.b;
            break;
    }
    if (x.key.source != y.key.source) return x.key.source < y.key.source;
    return x.key.seq < y.key.seq;
}

void Scheduler::write_out(EventOrd& ord) {
    if ((ord.a & kOrdRef) == 0) return;
    const auto s = static_cast<std::uint32_t>(ord.a & ~kOrdRef);
    Rec& r = recs_[s];
    if (!r.ranked) return;
    ord.a = r.rank;
    if (--r.refs == 0) rec_free_.push_back(s);
}

// Binary min-heap by before(). The entry on the move is held aside while the others shift.
void Scheduler::sift_up(std::size_t i) {
    Entry v = heap_[i];
    while (i > 0) {
        const std::size_t parent = (i - 1) / 2;
        if (!before(v, heap_[parent])) break;
        heap_[i] = heap_[parent];
        i = parent;
    }
    heap_[i] = v;
}

void Scheduler::sift_down(std::size_t i) {
    const std::size_t n = heap_.size();
    Entry v = heap_[i];
    for (;;) {
        std::size_t c = 2 * i + 1;
        if (c >= n) break;
        if (c + 1 < n && before(heap_[c + 1], heap_[c])) ++c;
        if (!before(heap_[c], v)) break;
        heap_[i] = heap_[c];
        i = c;
    }
    heap_[i] = v;
}

void Scheduler::push(const Entry& e) {
    heap_.push_back(e);
    sift_up(heap_.size() - 1);
}

Scheduler::Entry Scheduler::pop() {
    const Entry e = heap_.front();
    heap_.front() = heap_.back();
    heap_.pop_back();
    if (!heap_.empty()) sift_down(0);
    return e;
}

void Scheduler::unref(std::uint64_t a) {
    if ((a & kOrdRef) == 0) return;
    const auto s = static_cast<std::uint32_t>(a & ~kOrdRef);
    Rec& r = recs_[s];
    if (--r.refs == 0 && r.ranked) rec_free_.push_back(s);
}

EventOrd Scheduler::child_order(SimTime at) {
    switch (order_) {
        case EventOrder::Source: return {};
        case EventOrder::Bounded:
            // (the instant it is scheduled at, the round within that instant): an event scheduled
            // for the instant that is executing is one round behind the event that schedules it.
            return EventOrd{static_cast<std::uint64_t>(now_.ps()), (in_event_ && at == now_) ? cur_ord_.b + 1 : 0};
        case EventOrder::Lineage: break;
    }
    if (!in_event_) return EventOrd{++*grank_, 0};  // from outside: after everything that has run
    if (!records_) {
        if (cur_rank_ == 0) cur_rank_ = ++*grank_;
        return EventOrd{cur_rank_, cur_next_++};
    }
    if (cur_rec_ == kNoRec) {
        if (!rec_free_.empty()) {
            cur_rec_ = rec_free_.back();
            rec_free_.pop_back();
        } else {
            cur_rec_ = static_cast<std::uint32_t>(recs_.size());
            recs_.emplace_back();
        }
        recs_[cur_rec_] = Rec{0, ++lseq_, 0, 0, false};
        log_.push_back(Logged{now_, cur_.priority, cur_ord_, cur_rec_});
    }
    Rec& r = recs_[cur_rec_];
    ++r.refs;
    return EventOrd{kOrdRef | cur_rec_, r.next++};
}

void Scheduler::log_scan(std::int64_t limit_ps, std::vector<Segment>& out) {
    std::size_t instant_first = out.size();  // first segment of the instant being scanned
    bool instant_mono = true;
    const auto close_instant = [&] {
        for (std::size_t k = instant_first; k < out.size(); ++k) out[k].mono = instant_mono;
        instant_first = out.size();
        instant_mono = true;
    };
    for (std::size_t i = log_head_; i < log_.size(); ++i) {
        Logged& l = log_[i];
        const std::int64_t t = l.time.ps();
        if (t >= limit_ps) break;
        if (out.size() == instant_first || out.back().time != t) {
            close_instant();
            out.push_back(Segment{t, l.priority, i - log_head_, 0, true, true});
        } else if (out.back().priority != l.priority) {
            if (l.priority < out.back().priority) instant_mono = false;
            out.push_back(Segment{t, l.priority, i - log_head_, 0, true, true});
        }
        const auto r = resolve(l.ord.a);
        l.pfree = r.first != 1;
        l.prank = r.second;
        Segment& s = out.back();
        ++s.count;
        if (!l.pfree) s.free = false;
    }
    close_instant();
}

void Scheduler::log_trim() {
    // What was ranked in this pass: give back the reference each held on its own scheduling
    // event's record, and free the records nothing refers to any more. Only now, because a later
    // entry of the same pass may have been compared through an earlier one's record.
    // First the records nothing ever referred to; then the references, each of which frees its
    // record when it was the last (a record of this pass is ranked by now, so unref does it).
    for (std::size_t i = log_trim_from_; i < log_head_; ++i)
        if (recs_[log_[i].rec].refs == 0) rec_free_.push_back(log_[i].rec);
    for (std::size_t i = log_trim_from_; i < log_head_; ++i) unref(log_[i].ord.a);
    log_.erase(log_.begin(), log_.begin() + static_cast<std::ptrdiff_t>(log_head_));
    log_head_ = 0;
    log_trim_from_ = 0;
}

bool Scheduler::settle(EventOrd& ord) {
    if ((ord.a & kOrdRef) == 0) return true;
    const auto s = static_cast<std::uint32_t>(ord.a & ~kOrdRef);
    Rec& r = recs_[s];
    if (!r.ranked) return false;
    ord.a = r.rank;
    if (--r.refs == 0) rec_free_.push_back(s);
    return true;
}

std::expected<EventHandle, Error> Scheduler::schedule(SimTime at, Priority prio, SourceId src, Callable fn) {
    if (at < now_) return std::unexpected(Error::PastTime);
    const EventKey key = make_key(at, prio, src);
    return insert(key, child_order(at), std::move(fn));
}

std::expected<EventHandle, Error> Scheduler::insert(const EventKey& key, Callable fn) {
    if (key.time < now_) return std::unexpected(Error::PastTime);
    return insert(key, child_order(key.time), std::move(fn));
}

std::expected<EventHandle, Error> Scheduler::insert(const EventKey& key, EventOrd ord, Callable fn) {
    if (key.time < now_) {
        if (order_ == EventOrder::Lineage) unref(ord.a);
        return std::unexpected(Error::PastTime);
    }
    std::uint32_t s;
    if (!free_.empty()) {
        s = free_.back();
        free_.pop_back();
    } else {
        s = static_cast<std::uint32_t>(slots_.size());
        slots_.emplace_back();
    }
    Slot& sl = slots_[s];
    sl.fn = std::move(fn);
    sl.live = true;
    push(Entry{key, ord, s, sl.gen});
    ++live_;
    return EventHandle{s, sl.gen, owner_};
}

void Scheduler::release(std::uint32_t slot) {
    Slot& sl = slots_[slot];
    sl.fn = nullptr;
    sl.live = false;
    if (++sl.gen == 0) sl.gen = 1;  // 0 is reserved for "invalid"
    free_.push_back(slot);
}

bool Scheduler::pending(EventHandle h) const {
    return h.valid() && h.owner == owner_ && h.slot < slots_.size() && slots_[h.slot].gen == h.gen && slots_[h.slot].live;
}

bool Scheduler::cancel(EventHandle h) {
    if (!pending(h)) return false;
    // Lazy: drop the callable now (frees captured state), keep the heap entry until it surfaces.
    Slot& sl = slots_[h.slot];
    sl.fn = nullptr;
    sl.live = false;
    --live_;
    if (heap_.size() > 64 && heap_.size() > 2 * live_) compact();
    return true;
}

void Scheduler::compact() {
    // The order is total, so the rebuilt heap pops in exactly the same order.
    std::size_t w = 0;
    for (const Entry& e : heap_) {
        if (slots_[e.slot].gen == e.gen && slots_[e.slot].live) {
            heap_[w++] = e;
        } else {
            release(e.slot);
            if (order_ == EventOrder::Lineage) unref(e.ord.a);
        }
    }
    heap_.resize(w);
    for (std::size_t i = heap_.size() / 2; i-- > 0;) sift_down(i);
}

const Scheduler::Entry* Scheduler::top_live() {
    while (!heap_.empty()) {
        const Entry& top = heap_.front();
        if (slots_[top.slot].gen == top.gen && slots_[top.slot].live) return &top;
        const Entry dead = pop();
        release(dead.slot);  // cancelled entry: recycle the slot (bumps generation)
        if (order_ == EventOrder::Lineage) unref(dead.ord.a);
    }
    return nullptr;
}

std::optional<SimTime> Scheduler::next_time() {
    const Entry* e = top_live();
    if (!e) return std::nullopt;
    return e->key.time;
}

std::size_t Scheduler::run_before(SimTime limit, std::size_t max_events) {
    std::size_t n = 0;
    for (;;) {
        if (max_events != 0 && n == max_events) break;
        const Entry* top = top_live();
        if (!top || top->key.time >= limit) break;
        const Entry e = pop();
        now_ = e.key.time;
        cur_ = e.key;
        cur_ord_ = e.ord;
        // Lineage with records: the entry's reference on its scheduling event's record. If that
        // record has its rank the entry's place is written out and the reference given back; if
        // not, the reference is kept for as long as this event may have to be compared through it
        // -- until it is itself ranked, if it schedules anything, else until it has run.
        bool holds_ref = false;
        if (order_ == EventOrder::Lineage) {
            if ((e.ord.a & kOrdRef) != 0) {
                if (const auto r = resolve(e.ord.a); r.first == 0) {
                    cur_ord_.a = r.second;
                    unref(e.ord.a);
                } else {
                    holds_ref = true;
                }
            }
            cur_rank_ = 0;
            cur_next_ = 0;
            cur_rec_ = kNoRec;
        }
        Callable fn = std::move(slots_[e.slot].fn);
        --live_;
        release(e.slot);  // handle is stale while (and after) the event runs
        in_event_ = true;
        fn();
        in_event_ = false;
        if (holds_ref && cur_rec_ == kNoRec) unref(e.ord.a);  // else its log entry keeps it
        cur_rec_ = kNoRec;
        ++n;
        ++executed_;
    }
    return n;
}

std::size_t Scheduler::run_until(SimTime t) {
    // t == max() means "run everything strictly before max" (no representable exclusive bound).
    std::size_t n = run_before(t == SimTime::max() ? t : t + SimTime::from_ps(1));
    advance_to(t);
    return n;
}

void Scheduler::advance_to(SimTime t) {
    if (t > now_) now_ = t;
}

}  // namespace netlab::kernel
