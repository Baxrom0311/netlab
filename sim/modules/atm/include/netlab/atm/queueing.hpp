#pragma once
// Per-VC output queueing and the service scheme of an ATM switch port
// (sim/docs/atm.md section 7).
//
// Cells are queued per virtual channel. The VCs inside one service category are served
// round-robin or weighted round-robin, and the categories themselves are served by the port's
// `Queuing Scheme`:
//
//   * Round Robin (the default) and Weighted Round Robin rotate across the categories, so a
//     backlogged category does not starve the ones below it;
//   * Priority Queuing serves them strictly, ordered by configured class weight.
//
// This is the reference's own arrangement and its own default. Provenance (sim/CONTRACT.md): the
// reference builds one queue per class under a port's mother pool and sets
// `processing_scheme = OmsC_Qm_RR_Queuing` when the port has no configuration entry
// (`ams_tm_support.ex.c:449`), overridden by the port's `Queuing Scheme` attribute (`:496`); a
// priority ordering is built only under `OmsC_Qm_Priority_Queuing` (`:720-728`) and is by the
// queue's configured `Weight` (`ams_qm_support.ex.c:199-220`), not by service category. Finding
// A1; the fatal error that was once read as "round robin is the only scheme" is dead code (V3).
//
// Two pieces of the reference's arrangement have no counterpart here and are not written: its
// signalling queue, queue 0, always serviced and given the top priority under PQ
// (`ams_qm_support.ex.c:243`, `:496-504`) -- this module has no signalling at all; and its
// low-latency queue, which makes the pool hierarchical (`ams_tm_support.ex.c:698-760`).
#include <array>
#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <vector>

#include "netlab/atm/conntable.hpp"
#include "netlab/atm/types.hpp"
#include "netlab/core/time.hpp"
#include "netlab/packet/packet.hpp"

namespace netlab::atm {

// The reference's three `OmsT_Qm_Queuing_Scheme` settings that an ATM port can carry. The first
// two decide how the VCs inside a category are served AND rotate the categories; the third serves
// the categories strictly, by class weight.
enum class ServiceScheme : std::uint8_t { RoundRobin = 0, WeightedRoundRobin = 1, PriorityQueuing = 2 };

// The four CLP discard thresholds as the reference *declares* them: nested percentages, not four
// independent percentages of the buffer. Only CLP0PPD is a percentage of the queue size. CLP1EPD
// is a percentage of CLP0PPD; CLP0EPD is a percentage of the band between CLP1EPD and CLP0PPD,
// measured up from CLP1EPD; CLP1PPD is a percentage of the band between CLP1EPD and CLP0EPD,
// measured up from the same floor.
//
// Provenance (sim/CONTRACT.md): the arithmetic is the reference's own, from the attribute-reading
// function `ams_tm_queue_config_create` -- `ams_tm_support.ex.c:1095-1098`, stored into the queue
// configuration at `:1216-1219`. It is written here against our kernel, not copied.
//
// The nesting is not a unit curiosity. It is what *guarantees*, for any four percentages in
// [0, 100],
//
//     CLP1EPD <= CLP1PPD <= CLP0EPD <= CLP0PPD
//
// -- a CLP=1 PDU is given up before a CLP=0 one, and inside each CLP the whole-PDU discard starts
// before the mid-PDU one. Read instead as four independent fractions of the buffer, as this port
// read them until finding A2 was closed, the shipped numbers invert the middle pair: a new CLP=0
// PDU was given up at 90 % while a damaged CLP=1 PDU's tail was still accepted until 95 %.
struct DiscardPercentages {
    double clp0_ppd = 100.0;  // of the queue size; 100 = only a genuinely full buffer starts PPD
    double clp1_epd = 80.0;   // of CLP0PPD
    double clp0_epd = 90.0;   // of (CLP0PPD - CLP1EPD), up from CLP1EPD
    double clp1_ppd = 95.0;   // of (CLP0EPD - CLP1EPD), up from CLP1EPD
    double efci = 80.0;       // of the queue size; 100 disables marking
};

namespace detail {
// The composition of `DiscardPercentages{}`, so the shipped fractions are *derived* from the
// shipped percentages rather than written down beside them and left to drift.
inline constexpr DiscardPercentages kDeclaredPct{};
inline constexpr double kDefClp0Ppd = kDeclaredPct.clp0_ppd / 100.0;
inline constexpr double kDefClp1Epd = (kDeclaredPct.clp1_epd / 100.0) * kDefClp0Ppd;
inline constexpr double kDefClp0Epd =
    (kDeclaredPct.clp0_epd / 100.0) * (kDefClp0Ppd - kDefClp1Epd) + kDefClp1Epd;
inline constexpr double kDefClp1Ppd =
    (kDeclaredPct.clp1_ppd / 100.0) * (kDefClp0Epd - kDefClp1Epd) + kDefClp1Epd;
inline constexpr double kDefEfci = kDeclaredPct.efci / 100.0;
}  // namespace detail

// Buffer-management thresholds, as fractions of the port's cell capacity -- what the queue
// actually compares against. Early packet discard drops a whole AAL5 PDU from its first cell;
// partial packet discard drops the remainder of a PDU once one of its cells has already gone,
// keeping the cell that carries the AUU bit so the receiver still sees a frame boundary. The
// reference keeps one threshold per CLP for each of the two (atm.md fact F13).
//
// These are fractions of the WHOLE PORT and are compared at-or-above; the reference's are
// absolute cell counts on the VC's own queue, compared strictly greater-than. That half of the
// disagreement is open item 22 and is deliberately untouched here.
struct DiscardThresholds {
    double clp0_epd = detail::kDefClp0Epd;  // 0.98
    double clp1_epd = detail::kDefClp1Epd;  // 0.80
    double clp0_ppd = detail::kDefClp0Ppd;  // 1.00
    double clp1_ppd = detail::kDefClp1Ppd;  // 0.971
    // Occupancy above which a user cell leaving this port gets its EFCI bit set. 1.0 disables it.
    double efci = detail::kDefEfci;  // 0.80
};

// Composes four declared percentages into the fractions the queue compares against, by the
// reference's nesting. Finding A2.
constexpr DiscardThresholds compose_discard_thresholds(const DiscardPercentages& p) {
    DiscardThresholds t;
    t.clp0_ppd = p.clp0_ppd / 100.0;
    t.clp1_epd = (p.clp1_epd / 100.0) * t.clp0_ppd;
    t.clp0_epd = (p.clp0_epd / 100.0) * (t.clp0_ppd - t.clp1_epd) + t.clp1_epd;
    t.clp1_ppd = (p.clp1_ppd / 100.0) * (t.clp0_epd - t.clp1_epd) + t.clp1_epd;
    t.efci = p.efci / 100.0;
    return t;
}

// Two properties hold of what this port ships: `DiscardThresholds{}` is exactly
// `compose_discard_thresholds(DiscardPercentages{})`, and the four are ordered as above. Both are
// asserted in `test_queueing.cpp` rather than here, so that a regression in either shows up as a
// named failing assertion instead of a compile error with no number in it.

struct PortQueueConfig {
    std::uint32_t capacity_cells = 1000;
    ServiceScheme scheme = ServiceScheme::RoundRobin;
    DiscardThresholds thresholds{};
    // Read only under `PriorityQueuing`, where it is the reference's per-queue `Weight`: the
    // category with the highest weight is served first. The reference's shipped weights live in a
    // binary `.nd.m` this project has not decoded, so these default to equal -- and equal weights
    // land on the reference's own tie-break, `>=` scanning upward, which leaves the LAST category
    // holding the maximum (`ams_qm_support.ex.c:262-268`). A port that selects Priority Queuing
    // and wants an order therefore has to say what it is.
    std::array<std::int32_t, kServiceCategoryCount> class_weights{{1, 1, 1, 1, 1}};
};

enum class EnqueueOutcome : std::uint8_t {
    Queued,
    DroppedFull,  // the port buffer is full
    DroppedEpd,   // early packet discard: this PDU was given up at its first cell
    DroppedPpd,   // partial packet discard: the rest of a PDU whose first loss already happened
    NoSuchVc,
};

struct EnqueueResult {
    EnqueueOutcome outcome = EnqueueOutcome::Queued;
    // There is no `efci_marked` here: EFCI is marked on departure, not on arrival (finding A3).
    // `dequeue` returns the cell with its bit already set, and `efci_marks()` counts them.
};

// One output port's queue set.
class PortQueues {
public:
    PortQueues() = default;
    explicit PortQueues(PortQueueConfig cfg) : cfg_(cfg) {}

    // Registers a VC. `weight` is used only by the weighted scheme (0 is read as 1). The order
    // of these calls fixes the round-robin order for the whole run, which is why it is a vector
    // and not a map.
    std::size_t add_vc(std::int32_t conn_ref, ServiceCategory cat, std::uint32_t weight = 1);
    std::optional<std::size_t> vc_index(std::int32_t conn_ref) const;

    // Takes one cell for the VC `conn_ref`. The cell's EFCI bit may be set as a side effect.
    EnqueueResult enqueue(std::int32_t conn_ref, packet::Packet cell, SimTime now);

    // Removes the next cell to transmit, or nullopt when every queue is empty.
    std::optional<packet::Packet> dequeue(SimTime now);
    // The same, with the instant the cell joined its queue and the category whose queue it left.
    struct Departure {
        packet::Packet cell;
        SimTime enqueued{};
        ServiceCategory category = ServiceCategory::Ubr;
    };
    std::optional<Departure> dequeue_departure(SimTime now);

    bool empty() const { return used_ == 0; }
    std::uint32_t used_cells() const { return used_; }
    // The cells queued in one service category's VCs: the reference's per-class queue.
    std::uint32_t used_cells(ServiceCategory c) const { return used_cat_[static_cast<std::size_t>(c)]; }
    std::uint64_t used_bits() const { return std::uint64_t{used_} * kCellBits; }
    std::uint32_t capacity_cells() const { return cfg_.capacity_cells; }
    double occupancy() const {
        return cfg_.capacity_cells == 0 ? 1.0 : static_cast<double>(used_) / static_cast<double>(cfg_.capacity_cells);
    }
    std::uint32_t peak_cells() const { return peak_; }
    const PortQueueConfig& config() const { return cfg_; }

    // Per-port counters the statistics are written from.
    std::uint64_t cells_in() const { return in_; }
    std::uint64_t cells_out() const { return out_; }
    std::uint64_t dropped_full() const { return drop_full_; }
    std::uint64_t dropped_epd() const { return drop_epd_; }
    std::uint64_t dropped_ppd() const { return drop_ppd_; }
    std::uint64_t dropped() const { return drop_full_ + drop_epd_ + drop_ppd_; }
    std::uint64_t efci_marks() const { return efci_; }

    // Queueing-delay samples, accumulated so the process model can write mean and deviation
    // without keeping its own copy. Kahan-free plain sums: a port's cells are processed by one
    // partition in event order, so the sum is reproducible.
    std::uint64_t delay_samples() const { return dn_; }
    double delay_sum() const { return dsum_; }
    double delay_sq_sum() const { return dsq_; }
    double delay_mean() const { return dn_ == 0 ? 0.0 : dsum_ / static_cast<double>(dn_); }
    double delay_deviation() const;

    // Per-VC counters.
    struct VcCounters {
        std::int32_t conn_ref = -1;
        ServiceCategory category = ServiceCategory::Ubr;
        std::uint64_t cells_in = 0, cells_out = 0, dropped = 0;
        std::uint32_t peak_cells = 0;
        double delay_sum = 0;
        std::uint64_t delay_samples = 0;
    };
    const std::vector<VcCounters>& vc_counters() const { return vcs_; }
    std::size_t vc_queue_size(std::size_t idx) const { return q_[idx].cells.size(); }

private:
    struct Vc {
        std::deque<std::pair<packet::Packet, SimTime>> cells;
        std::uint32_t weight = 1;
        std::uint32_t credit = 0;
        ServiceCategory category = ServiceCategory::Ubr;
        bool epd_active = false;
        bool ppd_active = false;
        bool mid_pdu = false;  // a PDU has started and its AUU cell has not been seen yet
    };

    // Sets the EFCI bit of a cell that is on its way out, if the VC it came from is still backed
    // up behind it. Called once the cell has been taken off `v.cells`. Finding A3.
    void mark_efci_on_departure(packet::Packet& cell, const Vc& v);

    PortQueueConfig cfg_{};
    std::vector<Vc> q_;
    std::vector<VcCounters> vcs_;
    std::map<std::int32_t, std::size_t> by_ref_;
    // The VCs of each category, in registration order, and the round-robin cursor into that
    // list. Both are sized once, with explicit construction: a braced initialiser here would
    // build a two-element vector holding {5, 0} instead of five zeroes.
    std::vector<std::vector<std::size_t>> cat_ = std::vector<std::vector<std::size_t>>(kServiceCategoryCount);
    std::vector<std::size_t> cursor_ = std::vector<std::size_t>(kServiceCategoryCount, 0);
    // Which category the next round starts at, under the two round-robin schemes. It advances
    // only when a cell is actually taken, so an empty category costs no turn.
    std::size_t cat_cursor_ = 0;

    // The order the categories are visited in for one dequeue.
    std::array<std::size_t, kServiceCategoryCount> category_order() const;

    std::uint32_t used_ = 0, peak_ = 0;
    std::array<std::uint32_t, kServiceCategoryCount> used_cat_{};
    std::uint64_t in_ = 0, out_ = 0, drop_full_ = 0, drop_epd_ = 0, drop_ppd_ = 0, efci_ = 0;
    std::uint64_t dn_ = 0;
    double dsum_ = 0, dsq_ = 0;
};

}  // namespace netlab::atm
