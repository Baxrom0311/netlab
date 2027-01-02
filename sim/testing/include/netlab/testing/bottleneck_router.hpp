#pragma once
// The bottleneck router of the transport dumbbells (TCP, issue #294; QUIC, issue #298), shared
// by sim/modules/tcp/tests/dumbbell.cpp and sim/modules/quic/tests/harness.cpp so that a TCP
// flow and a QUIC flow are measured on the same link code, not on two copies of it. Test-only:
// a router that forwards by the `dest_addr` of the ICI installed with each packet, one output
// stream per destination, and one FIFO port per group of streams with a rate and a limit.
//
//   frames mode (default): a frame is the packet plus 20 bytes of IPv4 header and 2 of PPP, as
//     ns-3's point-to-point device; the port serialises at `rate_bps` and holds at most `limit`
//     frames waiting behind the one on the wire (ns-3's DropTailQueue on the device), with
//     optional DCTCP step marking at `ecn_k`. Moved here unchanged from tcp/tests/dumbbell.cpp.
//   simlink mode: picoquic's own simulated link, see Port::simlink.
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "netlab/process/kp.hpp"
#include "netlab/process/process.hpp"

namespace netlab::testing::bottleneck {

using namespace netlab::process;
using namespace netlab::process::kp;

inline constexpr std::uint64_t kFrameOverhead = 20 + 2;  // IPv4 header + PPP, as ns-3's point-to-point
inline constexpr int kEct0 = 2;                          // the ECN field of the ToS byte: ECT(0)
inline constexpr int kCe = 3;

struct RouterCounters {
    std::atomic<std::uint64_t> drops{0};
    std::atomic<std::uint64_t> marks{0};
    // Every frame a frames-mode port accepted, when `record_frames` is set before the run: when it
    // arrived, when its transmission starts and whether it was marked CE. Written by the router's
    // own partition only and read after the run (the DCTCP oracle comparison,
    // tcp/tests/test_dctcp_oracle.cpp, measures the queue with it as its ns-3 twin does).
    struct Frame {
        SimTime arrival, start;
        bool marked = false;
    };
    bool record_frames = false;
    std::vector<Frame> frames;
};

struct Port {
    std::int64_t rate_bps = 0;  // 0: no serialisation
    int limit = -1;             // frames waiting behind the one on the wire; -1 unlimited
    int ecn_k = 0;
    SimTime busy_until{};
    std::deque<SimTime> starts;  // start of transmission of every frame not yet on the wire
    // picoquic's simulated link instead (picoquic/sim_link.c, picoquic commit 55c35533, which the
    // QUIC oracle runs on): the rate counts only the UDP payload, in sim_link's own integer
    // arithmetic (picosec_per_byte = 8000 / Gbit/s * 1.024^2, truncated; a packet takes
    // picosec_per_byte * length >> 20 us, at least 1 us), and a packet is dropped on arrival
    // when the queue delay it would see is already `queue_delay_max_us` or more (0: never).
    // Everything in whole microseconds, as there.
    bool simlink = false;
    std::uint64_t picosec_per_byte = 0;
    std::uint64_t queue_delay_max_us = 0;
    std::uint64_t not_payload_bytes = 0;  // of the arriving packet: its UDP header
    std::uint64_t queue_time_us = 0;
};

// sim_link's picosec_per_byte for a rate in bit/s (sim_link.c, picoquictest_sim_link_create).
inline std::uint64_t simlink_picosec_per_byte(double rate_bps) {
    if (rate_bps <= 0) return 0;
    double pico_d = 8000.0 / (rate_bps / 1e9);
    pico_d *= (1.024 * 1.024);
    return static_cast<std::uint64_t>(pico_d);
}

struct RouterConfig {
    std::map<std::string, int> port_of;  // destination address -> output stream
    std::map<int, int> group_of;  // output stream -> FIFO it is transmitted through
    std::map<int, Port> groups;
    std::shared_ptr<RouterCounters> counters;
};

class Router final : public Process {
public:
    explicit Router(std::shared_ptr<RouterConfig> c) : cfg_(std::move(c)) {}
    static const FsmDef& table() {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "tcp_test_router";
            d.initial = "init";
            d.states = {{"init", true, "", "", ""}, {"wait", false, "", "rt_event", ""}};
            d.transitions = {{"init", "wait", "default", "", "tr_0"}, {"wait", "wait", "", "", "tr_1"}};
            d.intrpts.begsim = true;  // or the first packet's interrupt is spent leaving `init`
            return d;
        }();
        return def;
    }
    const FsmDef& fsm() const override { return table(); }
    void bind(Binder& b) override { b.exec("rt_event", &Router::event_exit); }

private:
    void event_exit() {
        const Interrupt& in = intrpt();
        if (in.type != IntrptType::Stream) return;
        auto pk = op_pk_get(in.strm);
        if (!pk || !in.ici) return;
        const auto it = cfg_->port_of.find(in.ici->get_string("dest_addr").value_or(""));
        if (it == cfg_->port_of.end()) {
            (void)op_pk_destroy(*pk);
            return;
        }
        Port& port = cfg_->groups[cfg_->group_of[it->second]];
        const SimTime now = module().now();
        if (port.simlink) {
            simlink_forward(port, std::move(*pk), *in.ici, it->second, now);
            return;
        }
        while (!port.starts.empty() && port.starts.front() <= now) port.starts.pop_front();
        const auto waiting = static_cast<int>(port.starts.size());
        packet::Ici ici = *in.ici;  // copy-on-write: the sender's ICI is not touched
        const bool ect = ici.get_int("Type of Service").value_or(0) == kEct0;
        const bool mark = port.ecn_k > 0 && ect && waiting >= port.ecn_k;
        if (mark) {
            (void)ici.set_int("congestion_experienced", 1);
            (void)ici.set_int("Type of Service", kCe);
            cfg_->counters->marks.fetch_add(1, std::memory_order_relaxed);
        }
        if (port.limit >= 0 && waiting >= port.limit) {
            cfg_->counters->drops.fetch_add(1, std::memory_order_relaxed);
            (void)op_pk_destroy(*pk);
            return;
        }
        SimTime extra{};
        if (port.rate_bps > 0) {
            const auto bits = static_cast<std::int64_t>(((pk->size_bits() + 7) / 8 + kFrameOverhead) * 8);
            const SimTime start = std::max(now, port.busy_until);
            port.busy_until = start + SimTime::from_ps(bits * 1'000'000'000'000 / port.rate_bps);
            if (start > now) port.starts.push_back(start);
            extra = port.busy_until - now;
            if (cfg_->counters->record_frames) cfg_->counters->frames.push_back({now, start, mark});
        }
        (void)op_ici_install(ici);
        if (extra > SimTime{})
            (void)op_pk_send_delayed(std::move(*pk), it->second, extra);
        else
            (void)op_pk_send(std::move(*pk), it->second);
        (void)op_ici_install(std::nullopt);
    }

    void simlink_forward(Port& port, packet::Packet pk, const packet::Ici& ici, int out, SimTime now) {
        const auto now_us = static_cast<std::uint64_t>(now.ps() / 1'000'000);
        const std::uint64_t queue_delay = port.queue_time_us > now_us ? port.queue_time_us - now_us : 0;
        if (port.queue_delay_max_us > 0 && queue_delay >= port.queue_delay_max_us) {
            cfg_->counters->drops.fetch_add(1, std::memory_order_relaxed);
            (void)op_pk_destroy(pk);
            return;
        }
        const std::uint64_t bytes = (pk.size_bits() + 7) / 8;
        const std::uint64_t length = bytes > port.not_payload_bytes ? bytes - port.not_payload_bytes : 0;
        std::uint64_t transmit = (port.picosec_per_byte * length) >> 20;
        if (transmit == 0) transmit = 1;
        port.queue_time_us = now_us + queue_delay + transmit;
        const SimTime extra = SimTime::from_us(static_cast<std::int64_t>(port.queue_time_us)) - now;
        (void)op_ici_install(ici);
        (void)op_pk_send_delayed(std::move(pk), out, extra);
        (void)op_ici_install(std::nullopt);
    }

    std::shared_ptr<RouterConfig> cfg_;
};


}  // namespace netlab::testing::bottleneck
