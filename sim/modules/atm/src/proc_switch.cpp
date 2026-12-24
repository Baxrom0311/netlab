// `atm_switch`: the switch's forwarding plane as a process model (sim/docs/atm.md section 8.1).
//
// `init` reads the setup and registers the statistics, `idle` is the absorbing state every
// invocation lands in, and the forced states do the work: `arrival` for a cell off a port,
// `lookup` for a cell whose lookup delay has run out, `dequeue` for a port's queue processor
// taking its next cell, and `transmit` for a port's transmitter finishing one.
//
// A port is the reference's queue processor in front of a transmitter. The processor sends on
// the port's cell-slot grid: a cell that finds it idle is taken at once and handed over at the
// next slot boundary, and while it is busy the next cell is taken one cell time after the last
// (ams_atm_sw_v3.pr.c:5990-6006, :5002-5050, :5054-5112 and :3176-3236;
// ams_qm_support.ex.c:594-651; oms_qm.ex.c:3437-3459; finding K94). The transmitter clocks a cell
// out in one cell time.
#include <cmath>
#include <format>

#include "netlab/atm/attributes.hpp"
#include "netlab/atm/processes.hpp"

namespace netlab::atm {

using namespace netlab::process::kp;
using process::IntrptType;
using process::Stathandle;

namespace {
// ams_qm_dequeue_time_get and ams_qm_delta_slots_get (atm/ams_qm_support.ex.c:594-651), for a
// port whose cell time is `cell_time`: the slot after the one `curr` falls in, counting whole cell
// times from `prev`.
double dequeue_time_get(double cell_time, double curr, double prev) {
    constexpr int kMaxInt = 2147483647;  // ATMC_MAX_INT_VALUE, ams_qm_support.ex.c:34
    const auto delta_slots = [cell_time](double c, double p) {
        const double d = (c - p) / cell_time;
        return d > static_cast<double>(kMaxInt) ? kMaxInt : static_cast<int>(d);
    };
    int delta = delta_slots(curr, prev);
    while (delta == kMaxInt) {
        prev = (kMaxInt * cell_time) + prev;
        delta = delta_slots(curr, prev);
    }
    return (delta + 1) * cell_time + prev;
}

// The reference's own name for a port's queuing scheme (oms_qm_queuing_scheme_name_get,
// utilities/oms/oms_qm.ex.c:3023-3040), which its renamed queue statistics begin with.
std::string_view scheme_name(ServiceScheme s) {
    switch (s) {
        case ServiceScheme::RoundRobin: return "RR";
        case ServiceScheme::WeightedRoundRobin: return "WRR";
        case ServiceScheme::PriorityQueuing: return "PQ";
    }
    return "RR";
}
}  // namespace

const process::FsmDef& AtmSwitchProcess::fsm() const {
    static const process::FsmDef def = [] {
        process::FsmDef d;
        d.model = std::string(model::atm_switch);
        // atm.md section 15: the two lookup delays and the port queue block.
        d.attributes = attr::switch_attribute_defs();
        d.initial = "init";
        d.states = {
            {"init", true, "init", "", "ports, connection table, policers and statistics"},
            {"idle", false, "", "idle_exit", "the absorbing state: every invocation lands here"},
            {"arrival", true, "arrival", "", "one cell off a port: start its lookup"},
            {"lookup", true, "lookup_done", "", "the lookup finished: police, translate, queue"},
            {"dequeue", true, "dequeue", "", "a port's processor takes its next cell"},
            {"transmit", true, "transmit", "", "a port's transmitter finished a cell: send it on"},
        };
        d.transitions = {
            {"init", "idle", "default", "", "tr_0"},
            // Evaluated in this order: a transmit-done self interrupt first, then a dequeue,
            // then a finished lookup, then a cell off a port.
            {"idle", "transmit", "TX_DONE", "", "tr_1"},
            {"idle", "dequeue", "DEQUEUE", "", "tr_8"},
            {"idle", "lookup", "LOOKUP_DONE", "", "tr_2"},
            {"idle", "arrival", "CELL_ARRVL", "", "tr_3"},
            {"idle", "idle", "default", "", "tr_4"},
            {"arrival", "idle", "default", "", "tr_5"},
            {"lookup", "idle", "default", "", "tr_6"},
            {"transmit", "idle", "default", "", "tr_7"},
            {"dequeue", "idle", "default", "", "tr_9"},
        };
        d.intrpts.begsim = true;
        // Our own state, in our own names and types -- the convention is in
        // sim/docs/model-authoring.md: this field describes what the class actually holds,
        // never a transliteration of the reference's declarations.
        d.state_vars = {"std::shared_ptr<const SwitchSetup> setup_",
                        "AtmSwitch sw_",
                        "std::vector<PortServer> port_",
                        "std::map<std::pair<PortId, ServiceCategory>, QueueStats> queue_stats_",
                        "int next_queue_dim_",
                        "process::Stathandle st_latency_",
                        "std::array<process::Stathandle, kServiceCategoryCount> st_clr_",
                        "PortId transmit_port_",
                        "std::map<packet::PacketId, SimTime> arrival_time_",
                        "std::vector<PendingLookup> pending_"};
        d.temp_vars = {"int intrpt_strm_, intrpt_code_",
                       "bool is_transmit_, is_dequeue_, is_lookup_"};
        d.doc = "ATM switch: VPI/VCI translation, usage parameter control and per-VC queueing.";
        return d;
    }();
    return def;
}

void AtmSwitchProcess::bind(process::Binder& b) {
    b.exec("init", &AtmSwitchProcess::init_enter);
    b.exec("idle_exit", &AtmSwitchProcess::idle_exit);
    b.exec("arrival", &AtmSwitchProcess::arrival_enter);
    b.exec("lookup_done", &AtmSwitchProcess::lookup_done_enter);
    b.exec("dequeue", &AtmSwitchProcess::dequeue_enter);
    b.exec("transmit", &AtmSwitchProcess::transmit_enter);
    b.cond("TX_DONE", &AtmSwitchProcess::cond_transmit);
    b.cond("DEQUEUE", &AtmSwitchProcess::cond_dequeue);
    b.cond("LOOKUP_DONE", &AtmSwitchProcess::cond_lookup_done);
    b.cond("CELL_ARRVL", &AtmSwitchProcess::cond_arrival);
}

bool AtmSwitchProcess::cond_transmit() { return is_transmit_; }
bool AtmSwitchProcess::cond_dequeue() { return is_dequeue_; }
bool AtmSwitchProcess::cond_lookup_done() {
    return intrpt().type == IntrptType::Self && intrpt_code_ == intrpt_code::kLookupDone;
}
bool AtmSwitchProcess::cond_arrival() { return intrpt().type == IntrptType::Stream; }

void AtmSwitchProcess::register_statistics() {
    auto reg = [](std::string_view name, int index, process::StatScope scope) {
        auto h = op_stat_reg(name, index, scope);
        return h ? *h : Stathandle{};
    };
    // Cell latency is one undimensioned statistic per switch, the way the reference registers it.
    st_latency_ = reg(stat::sw_cell_latency, OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
    for (std::size_t c = 0; c < kServiceCategoryCount; ++c) {
        st_clr_[c] = reg(stat::class_cell_loss_ratio[c], OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
    }
}

// ams_atm_sw_queue_stats_register (atm/ams_atm_sw_v3.pr.c:4599-4718), called from the enqueue
// test the first time a cell is offered to a queue (:4139): the ten statistics of one queue, the
// next dimension of each, annotated with the port and the queue and renamed with the scheme.
AtmSwitchProcess::QueueStats& AtmSwitchProcess::queue_stats(PortId p, ServiceCategory c) {
    const auto key = std::pair{p, c};
    if (auto it = queue_stats_.find(key); it != queue_stats_.end()) return it->second;
    QueueStats& qs = queue_stats_[key];
    const int dim = next_queue_dim_++;
    const SwitchPortConfig& pc = sw_.port_config(p);
    const std::string port_name = pc.name.empty() ? std::to_string(p) : pc.name;
    // ams_atm_sw_get_stat_annotation_string (:4499-4596), for a per-class buffer.
    const std::string ann = std::format("Port [{}] : Per Class Buffer : {} Queue", port_name, stat_tag(c));
    const std::string_view scheme = scheme_name(pc.queues.scheme);
    const auto reg = [&](std::string_view name) {
        auto h = op_stat_reg(name, dim, OPC_STAT_LOCAL);
        if (!h) return Stathandle{};
        (void)op_stat_annotate(*h, ann);
        // The display name is the statistic's own name after its group, between the scheme
        // and the annotation.
        const std::string_view leaf = name.substr(name.find('.') + 1);
        (void)op_stat_rename(*h, std::format("{} {} {}", scheme, leaf, ann));
        return *h;
    };
    qs.buf_pkts = reg(stat::sw_buffer_usage_pkts);
    qs.buf_bytes = reg(stat::sw_buffer_usage_bytes);
    qs.qdelay = reg(stat::sw_queuing_delay);
    qs.qdev = reg(stat::sw_queue_delay_deviation);
    qs.drop_pkts = reg(stat::sw_traffic_dropped_pkts);
    qs.drop_bits = reg(stat::sw_traffic_dropped_bits);
    qs.sent_pkts = reg(stat::sw_traffic_sent_pkts);
    qs.sent_bits = reg(stat::sw_traffic_sent_bits);
    qs.rcvd_pkts = reg(stat::sw_traffic_rcvd_pkts);
    qs.rcvd_bits = reg(stat::sw_traffic_rcvd_bits);
    return qs;
}

void AtmSwitchProcess::init_enter() {
    setup_ = switch_setup_of(module().network(), module().objid());
    if (setup_ == nullptr) return;
    // The published attribute interface is read over the setup here, before anything in it has
    // been used. An attribute still at its declared default changes nothing, so a scenario
    // configured in C++ behaves exactly as it did before the interface existed.
    if (SwitchSetup adjusted = *setup_; true) {
        attr::apply_switch_overrides(module().objid(), adjusted);
        setup_ = std::make_shared<const SwitchSetup>(std::move(adjusted));
    }
    const SimTime now = op_sim_time().value_or(SimTime{});
    for (const SwitchPortConfig& c : setup_->ports) (void)sw_.add_port(c);
    sw_.set_delays(setup_->delays);
    for (const ConnEntry& e : setup_->connections) {
        std::uint32_t w = 1;
        if (auto it = setup_->weights.find(e.conn_ref); it != setup_->weights.end()) w = it->second;
        // Reserved VCIs are allowed here: a scenario may cross-connect VCI 5 deliberately.
        if (!sw_.add_connection(e, now, w, true)) {
            module().network().log_at(module(),
                                     std::format("ATM: connection {} refused (port {} VPI {} VCI {})", e.conn_ref,
                                                 e.in_port, e.in_vpi, e.in_vci));
        }
    }
    if (sw_.port_count() > intrpt_code::kMaxSwitchPorts) {
        // Beyond this a port's transmit-done interrupt code would reach into the lookup-done
        // code and the switch would mistake one for the other. Say so rather than misbehave.
        module().network().log_at(module(),
                                 std::format("ATM: {} ports is more than the {} this switch's "
                                             "interrupt codes can distinguish",
                                             sw_.port_count(), intrpt_code::kMaxSwitchPorts));
    }
    port_.assign(sw_.port_count(), PortServer{});
    for (std::size_t p = 0; p < sw_.port_count(); ++p) {
        // ams_qm_dequeue_time_get's cell time (ams_qm_support.ex.c:600-608): 424 bits over the
        // service rate, or its own 2.7e-8 s when the rate is not positive.
        const double rate = sw_.port_config(static_cast<PortId>(p)).rate_bps;
        port_[p].cell_time = rate > 0 ? static_cast<double>(kCellBits) / rate : 2.7e-8;
    }
    register_statistics();
}

void AtmSwitchProcess::idle_exit() {
    const process::Interrupt& in = intrpt();
    intrpt_strm_ = in.strm;
    intrpt_code_ = in.code;
    const int ports = static_cast<int>(sw_.port_count());
    is_transmit_ = in.type == IntrptType::Self && in.code >= intrpt_code::kPortTransmitDone &&
                   in.code < intrpt_code::kPortTransmitDone + ports;
    is_dequeue_ = in.type == IntrptType::Self && in.code >= intrpt_code::kPortDequeue &&
                  in.code < intrpt_code::kPortDequeue + ports;
    transmit_port_ = is_transmit_   ? static_cast<PortId>(in.code - intrpt_code::kPortTransmitDone)
                     : is_dequeue_ ? static_cast<PortId>(in.code - intrpt_code::kPortDequeue)
                                   : kNoPort;
    is_lookup_ = in.type == IntrptType::Self && in.code == intrpt_code::kLookupDone;
}

// oms_qm_statistics_update's queue-size pair (utilities/oms/oms_qm.ex.c:3722-3737), bytes first.
void AtmSwitchProcess::write_buffer_usage(QueueStats& qs, PortId p, ServiceCategory c) {
    const double cells = static_cast<double>(sw_.queues(p).used_cells(c));
    if (op_stat_valid(qs.buf_bytes)) (void)op_stat_write(qs.buf_bytes, cells * kCellOctets);
    if (op_stat_valid(qs.buf_pkts)) (void)op_stat_write(qs.buf_pkts, cells);
}

void AtmSwitchProcess::extract_and_send(PortId p, SimTime now, bool immediate) {
    PortServer& ps = port_[static_cast<std::size_t>(p)];
    auto d = sw_.dequeue_departure(p, now);
    if (!d) {
        // Oms_Qm_Packet_Dequeue with every queue empty (oms_qm.ex.c:1209-1216): the processor
        // goes idle, and the next cell to arrive is taken at once.
        ps.busy = false;
        return;
    }
    // oms_qm_packet_extract_handler (oms_qm.ex.c:3437-3459): a cell queued before the previous
    // departure leaves at it; one queued at or after it leaves at the next slot boundary.
    const double queued = d->enqueued.seconds();
    const double deq = ps.prev_departure <= queued ? dequeue_time_get(ps.cell_time, queued, ps.prev_departure)
                                                   : ps.prev_departure;
    const double svc_compl = deq + ps.cell_time;
    const double q_delay = deq - queued;

    // oms_qm_statistics_update for a sent cell (oms_qm.ex.c:3680-3737): the cell's own wait, its
    // distance from the mean of the waits before it (oms_stat_point_deviance_obtain,
    // oms_stat_support.ex.c:216-241, OPC_DBL_INVALID when there is none), sent, and the queue.
    QueueStats& qs = queue_stats(p, d->category);
    if (op_stat_valid(qs.qdelay)) (void)op_stat_write(qs.qdelay, q_delay);
    if (op_stat_valid(qs.qdev)) {
        double dev = OPC_DBL_INVALID;
        if (qs.delay_count != 0) {
            const double avg = qs.delay_sum / static_cast<double>(qs.delay_count);
            dev = std::sqrt((q_delay - avg) * (q_delay - avg));
        }
        (void)op_stat_write(qs.qdev, dev);
        qs.delay_sum += q_delay;
        ++qs.delay_count;
    }
    if (op_stat_valid(qs.sent_pkts)) {
        (void)op_stat_write(qs.sent_pkts, 1.0);
        (void)op_stat_write(qs.sent_pkts, 0.0);
    }
    if (op_stat_valid(qs.sent_bits)) {
        (void)op_stat_write(qs.sent_bits, static_cast<double>(kCellBits));
        (void)op_stat_write(qs.sent_bits, 0.0);
    }
    write_buffer_usage(qs, p, d->category);

    // ams_atm_sw_cell_dequeue_schedule (ams_atm_sw_v3.pr.c:3176-3236): no dequeue is pending
    // when either caller runs, so the next is scheduled for this cell's service completion, which
    // becomes the previous departure.
    ps.busy = true;
    (void)op_intrpt_schedule_self(svc_compl, intrpt_code::kPortDequeue + static_cast<int>(p));
    ps.prev_departure = svc_compl;

    // A cell taken at once is sent with the wait to its slot as the send delay
    // (ams_atm_sw_extract_and_send_immediate, :5040-5047); one taken by a dequeue is sent now
    // (ams_atm_sw_extract_and_send, :5087-5089).
    const SimTime at = immediate ? now + SimTime::from_seconds(deq - now.seconds()) : now;
    hand_to_transmitter(p, std::move(d->cell), at);
}

// The port's transmitter, the point-to-point transmitter the reference's switch sends to: it
// clocks out one cell at a time, each in one cell time, first come first served.
void AtmSwitchProcess::hand_to_transmitter(PortId p, packet::Packet cell, SimTime at) {
    PortServer& ps = port_[static_cast<std::size_t>(p)];
    const SimTime start = at > ps.tx_free ? at : ps.tx_free;
    ps.tx_free = start + sw_.cell_transmit_time(p);
    ps.on_wire.push_back(std::move(cell));
    (void)op_intrpt_schedule_self(ps.tx_free, intrpt_code::kPortTransmitDone + static_cast<int>(p));
}

void AtmSwitchProcess::dequeue_enter() {
    if (transmit_port_ == kNoPort) return;
    extract_and_send(transmit_port_, op_sim_time().value_or(SimTime{}), false);
}

void AtmSwitchProcess::transmit_enter() {
    if (transmit_port_ == kNoPort) return;
    PortServer& ps = port_[static_cast<std::size_t>(transmit_port_)];
    if (ps.on_wire.empty()) return;
    const SimTime now = op_sim_time().value_or(SimTime{});
    packet::Packet pk = std::move(ps.on_wire.front());
    ps.on_wire.pop_front();

    // Latency inside the switch: arrival on an input port to the last bit leaving an output port.
    if (auto it = arrival_time_.find(pk.id()); it != arrival_time_.end()) {
        if (op_stat_valid(st_latency_)) (void)op_stat_write(st_latency_, (now - it->second).seconds());
        arrival_time_.erase(it);
    }
    const std::size_t i = static_cast<std::size_t>(transmit_port_);
    const int out = (setup_ != nullptr && i < setup_->out_strm.size()) ? setup_->out_strm[i] : static_cast<int>(i);
    (void)op_pk_send(std::move(pk), out);
}

std::uint32_t AtmSwitchProcess::cells_in_flight() const {
    std::uint32_t n = 0;
    for (const PortServer& ps : port_) n += static_cast<std::uint32_t>(ps.on_wire.size());
    return n;
}

void AtmSwitchProcess::arrival_enter() {
    const int strm = intrpt_strm_;
    auto got = op_pk_get(strm);
    if (!got) return;
    packet::Packet pk = std::move(*got);
    const SimTime now = op_sim_time().value_or(SimTime{});

    // The input port is the port whose input stream this is.
    PortId in_port = kNoPort;
    if (setup_ != nullptr) {
        for (std::size_t p = 0; p < setup_->in_strm.size(); ++p) {
            if (setup_->in_strm[p] == strm) {
                in_port = static_cast<PortId>(p);
                break;
            }
        }
    }
    if (in_port == kNoPort) in_port = static_cast<PortId>(strm);

    // Looking the connection up costs the switch's configured lookup time, and a VP lookup is
    // cheaper than a VC lookup. Until that time has passed the cell cannot be on an output queue,
    // so it waits here. `lookup_delay` existed and was tested as a getter, but nothing ever
    // charged it to a cell: a switch configured with `vc_lookup=6us` behaved exactly like one
    // configured with zero. With both delays zero the cell is processed at this instant.
    SimTime wait{};
    // Only ask when a lookup can cost something. Working out WHICH delay applies means reading
    // the cell header and finding the connection, and `arrive` is about to do both: with neither
    // delay set that work would be pure overhead on every cell.
    //
    // A7: the fabric delay is charged on top of whichever lookup delay applies, to every cell,
    // which is what `ams_atm_sw_v3.pr.c:5877-5886` does with its own END_FABRIC_DELAY interrupt
    // after the lookup state has already run. It needs no header read of its own, so a switch
    // with a fabric delay and no lookup delay still pays nothing for finding the connection
    // twice.
    const SwitchDelays& ld = sw_.delays();
    if (ld.vc_lookup > SimTime{} || ld.vp_lookup > SimTime{}) {
        if (auto h = read_cell(pk)) wait = sw_.lookup_delay(in_port, h->vpi, h->vci);
    }
    wait = wait + ld.fabric;
    if (wait <= SimTime{}) {
        process_cell(std::move(pk), in_port, now, now);
        return;
    }
    pending_.push_back(PendingLookup{std::move(pk), in_port, now, now + wait});
    (void)op_intrpt_schedule_self(now + wait, intrpt_code::kLookupDone);
}

void AtmSwitchProcess::lookup_done_enter() {
    if (pending_.empty()) return;
    const SimTime now = op_sim_time().value_or(SimTime{});
    // Every cell whose lookup has finished, in arrival order. One interrupt is scheduled per
    // cell, but a cheap VP lookup started later can finish before an expensive VC lookup started
    // earlier, so the n-th interrupt need not belong to the n-th cell: take whatever is due.
    // Arrival order is a fixed order, so this is the same sequence for any partitioning.
    std::vector<PendingLookup> due, keep;
    for (PendingLookup& p : pending_) {
        if (p.due <= now) {
            due.push_back(std::move(p));
        } else {
            keep.push_back(std::move(p));
        }
    }
    pending_ = std::move(keep);
    for (PendingLookup& p : due) process_cell(std::move(p.cell), p.in_port, p.arrived, now);
}

void AtmSwitchProcess::process_cell(packet::Packet cell, PortId in_port, SimTime arrived, SimTime now) {
    const packet::PacketId pkid = cell.id();
    ArrivalResult r = sw_.arrive(in_port, std::move(cell), now);
    // A cell offered to an output queue is counted there, on the queue it joins or is dropped
    // from: oms_qm_statistics_update (utilities/oms/oms_qm.ex.c:3636-3673) writes Traffic Dropped
    // and then, falling through, Traffic Received; the queue's size only for a cell it queued
    // (:3719). A cell lost before any
    // queue -- unknown or released VC, the policer, a port the switch lacks -- is counted by no
    // queue statistic, only by its class's cell loss ratio below.
    const auto offered = [&](bool dropped) {
        QueueStats& qs = queue_stats(r.out_port, r.category);
        const auto pair = [](const Stathandle& h, double v) {
            if (!op_stat_valid(h)) return;
            (void)op_stat_write(h, v);
            (void)op_stat_write(h, 0.0);
        };
        if (dropped) {
            pair(qs.drop_pkts, 1.0);
            pair(qs.drop_bits, static_cast<double>(kCellBits));
        }
        pair(qs.rcvd_pkts, 1.0);
        pair(qs.rcvd_bits, static_cast<double>(kCellBits));
        if (!dropped) write_buffer_usage(qs, r.out_port, r.category);
    };
    switch (r.action) {
        case CellAction::Queued:
            // The cell latency is measured from the moment the cell arrived on the input port,
            // the lookup included, not from the moment it reached a queue.
            arrival_time_.insert_or_assign(pkid, arrived);
            offered(false);
            // A cell that finds the port's processor idle is taken at once
            // (ams_atm_sw_v3.pr.c:5990-6006).
            if (!port_[static_cast<std::size_t>(r.out_port)].busy) extract_and_send(r.out_port, now, true);
            break;
        case CellAction::DeliveredUp:
            // No AAL above a bare switch in this module: a terminating connection on a switch
            // means "hand it to the local control plane", which does not exist here, so the cell
            // is destroyed and the fact is logged once per connection by the drop counters.
            if (r.cell) (void)op_pk_destroy(*r.cell);
            break;
        case CellAction::DroppedBuffer:
        case CellAction::DroppedEpd:
        case CellAction::DroppedPpd:
            offered(true);
            break;
        default: break;
    }
    for (std::size_t c = 0; c < kServiceCategoryCount; ++c) {
        if (op_stat_valid(st_clr_[c])) {
            (void)op_stat_write(st_clr_[c], sw_.clr().ratio(static_cast<ServiceCategory>(c)));
        }
    }
}

}  // namespace netlab::atm
