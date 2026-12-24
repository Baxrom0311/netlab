#include "netlab/atm/queueing.hpp"

#include <array>

#include <cmath>

#include "netlab/atm/formats.hpp"

namespace netlab::atm {

std::size_t PortQueues::add_vc(std::int32_t conn_ref, ServiceCategory cat, std::uint32_t weight) {
    if (auto it = by_ref_.find(conn_ref); it != by_ref_.end()) return it->second;
    const std::size_t idx = q_.size();
    Vc v;
    v.category = cat;
    v.weight = weight == 0 ? 1 : weight;
    v.credit = v.weight;
    q_.push_back(std::move(v));
    VcCounters c;
    c.conn_ref = conn_ref;
    c.category = cat;
    vcs_.push_back(c);
    by_ref_.emplace(conn_ref, idx);
    cat_[static_cast<std::size_t>(cat)].push_back(idx);
    return idx;
}

std::optional<std::size_t> PortQueues::vc_index(std::int32_t conn_ref) const {
    if (auto it = by_ref_.find(conn_ref); it != by_ref_.end()) return it->second;
    return std::nullopt;
}

double PortQueues::delay_deviation() const {
    if (dn_ < 2) return 0.0;
    const double n = static_cast<double>(dn_);
    const double mean = dsum_ / n;
    const double var = dsq_ / n - mean * mean;
    return var > 0.0 ? std::sqrt(var) : 0.0;
}

EnqueueResult PortQueues::enqueue(std::int32_t conn_ref, packet::Packet cell, SimTime now) {
    EnqueueResult r;
    auto idx = vc_index(conn_ref);
    if (!idx) {
        r.outcome = EnqueueOutcome::NoSuchVc;
        return r;
    }
    Vc& v = q_[*idx];
    VcCounters& c = vcs_[*idx];

    auto h = read_cell(cell);
    const bool user = h && pt_is_user(h->pt);
    const bool last = h && pt_is_last(h->pt);
    const bool clp0 = !h || h->clp == Clp::High;

    // The AUU cell ends the PDU, whatever happened to the rest of it: both discard states and
    // the "a PDU is in progress" flag clear together. Forgetting one of them is how a single
    // congested instant turns into an endlessly broken VC.
    auto end_of_pdu = [&] {
        v.epd_active = false;
        v.ppd_active = false;
        v.mid_pdu = false;
    };
    auto drop = [&](EnqueueOutcome o, std::uint64_t& counter) {
        ++counter;
        ++c.dropped;
        r.outcome = o;
        return r;
    };

    // A management cell (OAM, RM) is not part of any PDU: it is never marked, never subject to
    // the discard thresholds, and never touches the PDU state. Only a full buffer stops it.
    if (!user) {
        if (used_ >= cfg_.capacity_cells) return drop(EnqueueOutcome::DroppedFull, drop_full_);
        v.cells.emplace_back(std::move(cell), now);
        ++used_;
        ++used_cat_[static_cast<std::size_t>(v.category)];
        if (used_ > peak_) peak_ = used_;
        ++in_;
        ++c.cells_in;
        r.outcome = EnqueueOutcome::Queued;
        return r;
    }

    const double occ = occupancy();
    const double epd_t = clp0 ? cfg_.thresholds.clp0_epd : cfg_.thresholds.clp1_epd;
    const double ppd_t = clp0 ? cfg_.thresholds.clp0_ppd : cfg_.thresholds.clp1_ppd;

    // 1. A PDU already given up on by early discard: every cell goes, the AUU cell included.
    if (v.epd_active) {
        if (last) {
            end_of_pdu();
        } else {
            v.mid_pdu = true;
        }
        return drop(EnqueueOutcome::DroppedEpd, drop_epd_);
    }
    // 2. A PDU already damaged: drop the rest of it but keep the AUU cell, so the receiver still
    //    sees where the PDU ended instead of merging it with the next one.
    if (v.ppd_active && !last) {
        v.mid_pdu = true;
        return drop(EnqueueOutcome::DroppedPpd, drop_ppd_);
    }
    // 3. Early discard starts only at the first cell of a MULTI-cell PDU. Two facts make the
    //    `!last` term necessary. The reference gates its whole EPD test on `if (FIRST_CELL)`
    //    (ams_atm_sw_v3.pr.c:2382), and a cell that is both the start and the end of a packet is
    //    marked EOP and not SOP -- the SOP arm is an `else if (first_cell_flag)`
    //    (ams_aal5_conn_v3.pr.c:272-277, whose comment says exactly that). So a single-cell PDU
    //    reaches the `else if (LAST_CELL)` arm at :2425 instead, which clears the partial-discard
    //    flag and returns enqueue unconditionally, "to avoid confusion at the receiver".
    //
    //    Without `!last` every single-cell PDU above the threshold was discarded here: every bare
    //    TCP acknowledgement over IP-over-ATM, every short UDP datagram, every 40-byte segment.
    //    Dropping pure ACKs collapses a sender's window in a way the reference never produces.
    //    Giving up in the MIDDLE is partial discard, which is the next test. Finding A4.
    //
    //    Deliberately out of scope: step 5, the genuinely full buffer. The reference's LAST_CELL
    //    arm does return enqueue from this function, but the port capacity limit it then meets
    //    lives in `oms_qm`, which this reading did not cover.
    if (!v.mid_pdu && !last && occ >= epd_t) {
        v.epd_active = true;
        v.mid_pdu = true;
        return drop(EnqueueOutcome::DroppedEpd, drop_epd_);
    }
    // 4. Partial discard threshold, mid-PDU and never on the AUU cell.
    if (!last && occ >= ppd_t) {
        v.ppd_active = true;
        v.mid_pdu = true;
        return drop(EnqueueOutcome::DroppedPpd, drop_ppd_);
    }
    // 5. A genuinely full buffer. The rest of this PDU is useless, so it goes too.
    if (used_ >= cfg_.capacity_cells) {
        if (last) {
            end_of_pdu();
        } else {
            v.ppd_active = true;
            v.mid_pdu = true;
        }
        return drop(EnqueueOutcome::DroppedFull, drop_full_);
    }

    // No EFCI marking here: it happens on departure, in `dequeue` (finding A3).
    if (last) {
        end_of_pdu();
    } else {
        v.mid_pdu = true;
    }

    v.cells.emplace_back(std::move(cell), now);
    ++used_;
    ++used_cat_[static_cast<std::size_t>(v.category)];
    if (used_ > peak_) peak_ = used_;
    const std::uint32_t vq = static_cast<std::uint32_t>(v.cells.size());
    if (vq > c.peak_cells) c.peak_cells = vq;
    ++in_;
    ++c.cells_in;
    r.outcome = EnqueueOutcome::Queued;
    return r;
}

// EFCI is marked on DEPARTURE, against the number of cells left behind in THIS VC's queue, with a
// strict `>`. Finding A3; this port marked on arrival, against the whole port's occupancy
// fraction, with `>=`.
//
// Provenance (sim/CONTRACT.md) -- all three come from the reference, which was read for this:
//   * the only two callers of its marking routine are inside the switch's transmit path,
//     `ams_atm_sw_v3.pr.c:2527` and `:3087`, reached from `:5046` and `:5087` -- there is no
//     marking on the enqueue path at all;
//   * by the time `:2527` runs the cell is already out of the buffer (`:5013` extracts it, and
//     the extract handler's own statistic adds one back at `oms_qm.ex.c:3489` precisely because
//     the count no longer includes it), so the quantity is the cells still waiting behind it;
//   * the quantity is that queue's absolute cell count, `ams_qm_get_cur_bufsize`
//     (`ams_qm_support.ex.c:421-432`, "Returns the number of packets in this buffer"), and the
//     comparison is strictly greater-than (`ams_tm_support.ex.c:1845`).
//
// The threshold is still derived from the PORT's cell capacity rather than from a per-queue size,
// which is the unit half of open item 22 and is deliberately left to it.
void PortQueues::mark_efci_on_departure(packet::Packet& cell, const Vc& v) {
    if (cfg_.thresholds.efci >= 1.0) return;  // marking disabled
    auto h = read_cell(cell);
    // A management cell (OAM, RM) is never marked: the reference skips signalling cells and
    // handles RM cells on a separate arm of the same branch.
    if (!h || !pt_is_user(h->pt) || pt_is_congested(h->pt)) return;
    const double threshold_cells = cfg_.thresholds.efci * static_cast<double>(cfg_.capacity_cells);
    if (static_cast<double>(v.cells.size()) > threshold_cells) {
        CellHeader marked = *h;
        marked.pt = pt_set_efci(marked.pt);
        (void)write_cell(cell, marked);
        ++efci_;
    }
}

// Finding A1. Provenance (sim/CONTRACT.md): the order comes from the reference's own two
// routines. Under Priority Queuing `ams_qm_prio_array_create` reads each queue's `Weight` into a
// priority label (`ams_qm_support.ex.c:212-218`, "Queue with the highest weight will have the
// highest priority") and `ams_qm_pq_priority_mapping_obtain` inverts the labels into a service
// order, picking the maximum with `>=` while scanning upward (`:262-268`) -- so among equal
// weights the LAST queue wins, which here is the highest `ServiceCategory`. Under either
// round-robin scheme no priority array is built at all and the pool's queues take turns.
std::array<std::size_t, kServiceCategoryCount> PortQueues::category_order() const {
    std::array<std::size_t, kServiceCategoryCount> order{};
    if (cfg_.scheme != ServiceScheme::PriorityQueuing) {
        for (std::size_t k = 0; k < kServiceCategoryCount; ++k) {
            order[k] = (cat_cursor_ + k) % kServiceCategoryCount;
        }
        return order;
    }
    std::array<std::int32_t, kServiceCategoryCount> label = cfg_.class_weights;
    for (std::size_t k = 0; k < kServiceCategoryCount; ++k) {
        std::int32_t max = -1;
        std::size_t pick = 0;
        for (std::size_t j = 0; j < kServiceCategoryCount; ++j) {
            if (label[j] >= max) {
                max = label[j];
                pick = j;
            }
        }
        order[k] = pick;
        label[pick] = -1;  // the reference's own way of taking a queue out of the running
    }
    return order;
}

std::optional<packet::Packet> PortQueues::dequeue(SimTime now) {
    auto d = dequeue_departure(now);
    if (!d) return std::nullopt;
    return std::move(d->cell);
}

std::optional<PortQueues::Departure> PortQueues::dequeue_departure(SimTime now) {
    if (used_ == 0) return std::nullopt;
    const std::array<std::size_t, kServiceCategoryCount> order = category_order();
    for (std::size_t k = 0; k < kServiceCategoryCount; ++k) {
        const std::size_t ci = order[k];
        const std::vector<std::size_t>& ring = cat_[ci];
        if (ring.empty()) continue;
        const std::size_t n = ring.size();
        std::size_t start = cursor_[ci] % n;
        for (std::size_t step = 0; step < n; ++step) {
            const std::size_t slot = (start + step) % n;
            const std::size_t vi = ring[slot];
            Vc& v = q_[vi];
            if (v.cells.empty()) {
                v.credit = v.weight;  // an empty VC forfeits nothing and starts fresh
                continue;
            }
            auto [pk, queued] = std::move(v.cells.front());
            v.cells.pop_front();
            --used_;
            --used_cat_[ci];
            ++out_;
            mark_efci_on_departure(pk, v);
            VcCounters& c = vcs_[vi];
            ++c.cells_out;
            const double wait = (now - queued).seconds();
            c.delay_sum += wait;
            ++c.delay_samples;
            dsum_ += wait;
            dsq_ += wait * wait;
            ++dn_;
            // Round-robin advances every cell; weighted round-robin keeps serving the same VC
            // until its credit runs out.
            if (cfg_.scheme == ServiceScheme::WeightedRoundRobin && v.credit > 1) {
                --v.credit;
                cursor_[ci] = slot;
            } else {
                v.credit = v.weight;
                cursor_[ci] = (slot + 1) % n;
            }
            // The category that was just served goes to the back of the queue, so the next
            // dequeue starts at the one after it. Priority Queuing has no turn to pass on.
            if (cfg_.scheme != ServiceScheme::PriorityQueuing) {
                cat_cursor_ = (ci + 1) % kServiceCategoryCount;
            }
            return Departure{std::move(pk), queued, static_cast<ServiceCategory>(ci)};
        }
    }
    return std::nullopt;
}

}  // namespace netlab::atm
