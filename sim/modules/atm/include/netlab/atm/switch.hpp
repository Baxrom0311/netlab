#pragma once
// The switching fabric of an ATM switch (sim/docs/atm.md section 5 and 7): one connection table,
// one policer per connection and one queue set per output port, with no kernel dependency so the
// whole decision path is unit-testable.
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "netlab/atm/conntable.hpp"
#include "netlab/atm/queueing.hpp"
#include "netlab/atm/stats.hpp"
#include "netlab/atm/types.hpp"
#include "netlab/core/time.hpp"
#include "netlab/packet/packet.hpp"

namespace netlab::atm {

enum class CellAction : std::uint8_t {
    Queued,              // translated and queued on the output port
    DeliveredUp,         // the connection terminates here: the cell goes to the AAL
    DroppedUnknownVc,    // no connection for (port, VPI, VCI)
    DroppedReleased,     // the connection exists but has been taken down
    DroppedUpc,          // the policer said discard
    DroppedBuffer,       // the output port's buffer is full
    DroppedEpd,          // early packet discard
    DroppedPpd,          // partial packet discard
    DroppedNoOutPort,    // the entry names a port the switch does not have
};

struct ArrivalResult {
    CellAction action = CellAction::Queued;
    PortId out_port = kNoPort;
    std::int32_t conn_ref = -1;
    ServiceCategory category = ServiceCategory::Ubr;  // the connection's, once it is known
    bool tagged = false;        // the policer demoted the cell to CLP=1
    std::optional<packet::Packet> cell;  // set for DeliveredUp
};

struct SwitchPortConfig {
    double rate_bps = 155.52e6;  // OC-3c, the rate an ATM port is written for by default
    PortQueueConfig queues{};
    std::string name;
};

// The delay a cell spends inside the switch before it reaches the output queue. The reference
// charges a separate lookup delay for VP and for VC switching, because a VP lookup is the
// cheaper of the two (atm.md fact F16), and on top of whichever applies it charges the fabric
// delay, which is the reciprocal of the switch's "Switching Speed" in cells per second
// (`ams_atm_sw_configure`, `ams_atm_sw_v3.pr.c:1286-1310`, charged per cell at `:5877-5886`).
// The reference's attribute default is AMSC_UNSPECIFIED, which that function turns into a delay
// of zero, so a default switch charges nothing and agrees with one that has no such attribute at
// all (A7).
//
// The two lookup delays default to the reference's declared defaults, 1e-10 s for a VC and 1e-11 s
// for a VP (atm/ams_atm_layer_v3.pr.m, decoded into refport/src/ref_prm_defaults.inc; read by the
// translator at ams_atm_trans_v3.pr.c:218-219, chosen for a VC at :492 and charged at :549).
// Finding K94 (c).
struct SwitchDelays {
    SimTime vc_lookup = SimTime::from_seconds(1e-10);  // "VC Lookup Delay"
    SimTime vp_lookup = SimTime::from_seconds(1e-11);  // "VP Lookup Delay"
    SimTime fabric{};     // 1 / "Switching Speed", zero when the speed is unspecified
};

class AtmSwitch {
public:
    AtmSwitch() = default;

    PortId add_port(SwitchPortConfig cfg);
    std::size_t port_count() const { return ports_.size(); }
    PortQueues& queues(PortId p) { return ports_[static_cast<std::size_t>(p)].q; }
    const PortQueues& queues(PortId p) const { return ports_[static_cast<std::size_t>(p)].q; }
    const SwitchPortConfig& port_config(PortId p) const { return ports_[static_cast<std::size_t>(p)].cfg; }

    ConnTable& connections() { return table_; }
    const ConnTable& connections() const { return table_; }
    // Adds a connection and arms its policer and its output queue. Returns false when the
    // connection table refuses the entry or it names a port that does not exist.
    bool add_connection(ConnEntry e, SimTime start, std::uint32_t weight = 1,
                        bool allow_reserved_vci = false);

    void set_delays(SwitchDelays d) { delays_ = d; }
    const SwitchDelays& delays() const { return delays_; }
    // The lookup delay this arrival costs, which depends on whether the entry is VP- or
    // VC-switched. An unknown VC costs the VC lookup delay, because that is the lookup that
    // failed.
    SimTime lookup_delay(PortId in_port, std::uint32_t vpi, std::uint32_t vci) const;
    // The whole time a cell is held inside the switch: its lookup delay plus the fabric delay,
    // which the reference charges to every cell whatever the lookup cost (A7).
    SimTime switch_delay(PortId in_port, std::uint32_t vpi, std::uint32_t vci) const;

    // Time to clock one cell out of `p`.
    SimTime cell_transmit_time(PortId p) const;

    // Handles one cell arriving on `in_port`. On success the cell has been translated and queued
    // (or handed back for the AAL); on any drop the cell is left alone for the caller to destroy.
    ArrivalResult arrive(PortId in_port, packet::Packet cell, SimTime now);

    // Next cell to transmit on `p`, with its payload type already reflecting any EFCI marking.
    std::optional<packet::Packet> dequeue(PortId p, SimTime now);
    // The same, with the instant the cell was queued and the category whose queue it left.
    std::optional<PortQueues::Departure> dequeue_departure(PortId p, SimTime now);

    // ---- counters the process model turns into statistics ------------------------------------
    struct PortCounters {
        std::uint64_t cells_rcvd = 0, bits_rcvd = 0;
        std::uint64_t cells_sent = 0, bits_sent = 0;
        std::uint64_t cells_dropped = 0, bits_dropped = 0;
        std::uint64_t unknown_vc = 0, released_vc = 0, upc_discards = 0, upc_tags = 0;
    };
    const PortCounters& counters(PortId p) const { return ports_[static_cast<std::size_t>(p)].c; }
    const ClrCounters& clr() const { return clr_; }

    // Per-connection view, in the connection table's order.
    struct ConnCounters {
        std::int32_t conn_ref = -1;
        std::uint64_t cells_in = 0, cells_out = 0, cells_dropped = 0, cells_tagged = 0;
    };
    const std::vector<ConnCounters>& conn_counters() const { return conns_; }

private:
    struct Port {
        SwitchPortConfig cfg;
        PortQueues q;
        PortCounters c;
    };
    ConnCounters* conn_counter(std::int32_t conn_ref);

    std::vector<Port> ports_;
    ConnTable table_;
    std::map<std::int32_t, Policer> policers_;
    std::vector<ConnCounters> conns_;
    std::map<std::int32_t, std::size_t> conn_index_;
    ClrCounters clr_;
    SwitchDelays delays_{};
};

}  // namespace netlab::atm
