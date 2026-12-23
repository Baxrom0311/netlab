#include "dumbbell.hpp"

#include <algorithm>
#include <deque>
#include <map>

using namespace netlab::process;
using namespace netlab::process::kp;

namespace netlab::tcp::testing {
namespace {

constexpr std::uint64_t kFrameOverhead = 20 + 2;  // IPv4 header + PPP, as ns-3's point-to-point
constexpr int kEct0 = 2;                          // the ECN field of the ToS byte: ECT(0)
constexpr int kCe = 3;

// A host's IP layer: TCP <-> the router. It stamps the datagram ECT when TCP asks for it.
class HostIp final : public Process {
public:
    static const FsmDef& table() {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "tcp_test_host_ip";
            d.initial = "init";
            d.states = {{"init", true, "ip_init", "", ""}, {"wait", false, "", "ip_event", ""}};
            d.transitions = {{"init", "wait", "default", "", "tr_0"}, {"wait", "wait", "", "", "tr_1"}};
            d.intrpts.begsim = true;
            d.attributes = {AttrDef{"ip address", AttrValue{std::int64_t{0}}, "", "IPv4 address", {}}};
            return d;
        }();
        return def;
    }
    const FsmDef& fsm() const override { return table(); }
    void bind(Binder& b) override {
        b.exec("ip_init", &HostIp::init_enter);
        b.exec("ip_event", &HostIp::event_exit);
    }

private:
    void init_enter() {
        if (auto v = op_ima_obj_attr_get_int32(module().objid(), "ip address"))
            self_ = netaddr::Ipv4Address{static_cast<std::uint32_t>(*v)}.to_string();
    }
    void event_exit() {
        const Interrupt& in = intrpt();
        if (in.type != IntrptType::Stream) return;
        auto pk = op_pk_get(in.strm);
        if (!pk) return;
        if (in.strm != 0) {
            if (in.ici) (void)op_ici_install(*in.ici);
            (void)op_pk_send(std::move(*pk), 0);
            (void)op_ici_install(std::nullopt);
            return;
        }
        std::string src, dest;
        bool ect = false;
        if (in.ici) {
            src = in.ici->get_string("src_addr").value_or("");
            dest = in.ici->get_string("dest_addr").value_or("");
            ect = in.ici->get_int("ECN").value_or(0) != 0;
        }
        if (src.empty() || src == "0.0.0.0") src = self_;
        auto ind = op_ici_create(kEncapIndIci);
        if (!ind) {
            (void)op_pk_destroy(*pk);
            return;
        }
        (void)ind->set_string("src_addr", src);
        (void)ind->set_string("dest_addr", dest);
        (void)ind->set_string("interface_received", "");
        (void)ind->set_int("congestion_experienced", 0);
        (void)ind->set_int("Type of Service", ect ? kEct0 : 0);
        (void)ind->set_int("vrf_index", -1);
        (void)op_ici_install(*ind);
        (void)op_pk_send(std::move(*pk), 1);
        (void)op_ici_install(std::nullopt);
        (void)op_ici_destroy(*ind);
    }

    std::string self_;
};

struct Port {
    std::int64_t rate_bps = 0;  // 0: no serialisation
    int limit = -1;             // frames waiting behind the one on the wire; -1 unlimited
    int ecn_k = 0;
    SimTime busy_until{};
    std::deque<SimTime> starts;  // start of transmission of every frame not yet on the wire
};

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
        while (!port.starts.empty() && port.starts.front() <= now) port.starts.pop_front();
        const auto waiting = static_cast<int>(port.starts.size());
        packet::Ici ici = *in.ici;  // copy-on-write: the sender's ICI is not touched
        const bool ect = ici.get_int("Type of Service").value_or(0) == kEct0;
        if (port.ecn_k > 0 && ect && waiting >= port.ecn_k) {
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
        }
        (void)op_ici_install(ici);
        if (extra > SimTime{})
            (void)op_pk_send_delayed(std::move(*pk), it->second, extra);
        else
            (void)op_pk_send(std::move(*pk), it->second);
        (void)op_ici_install(std::nullopt);
    }

    std::shared_ptr<RouterConfig> cfg_;
};

}  // namespace

std::unique_ptr<Dumbbell> make_dumbbell(const DumbbellOpts& o) {
    auto d = std::make_unique<Dumbbell>();
    d->b = std::make_unique<NetBuilder>(o.config);
    NetBuilder& b = *d->b;
    const auto part = [&o](int node) { return o.partition ? o.partition(node) : kernel::PartitionId{0}; };
    const std::vector<std::pair<std::string, AttrValue>> common = {
        {"TCP Parameters.Maximum Segment Size", AttrValue{o.mss}},
        {"TCP Parameters.Receive Buffer", AttrValue{std::int64_t{1} << 22}},
        {"TCP Parameters.Window Scaling", AttrValue{std::string("Enabled")}},
        {"TCP Parameters.Initial RTO", AttrValue{1.0}},
        {"TCP Parameters.Minimum RTO", AttrValue{1.0}},
        {"TCP Parameters.Timer Granularity", AttrValue{std::string("Not Used")}},
        {"TCP Parameters.Maximum ACK Segments", AttrValue{std::int64_t{2}}},
        {"TCP Parameters.Maximum ACK Delay", AttrValue{0.2}},
    };
    auto cfg = std::make_shared<RouterConfig>();
    cfg->counters = d->counters;
    // More than the bottleneck can carry before `stop`.
    const auto packets = static_cast<int>(static_cast<double>(o.btl_rate_bps) * o.stop.seconds() / 8.0 /
                                              static_cast<double>(o.mss) * 1.05 + 100);
    for (int i = 0; i < o.flows; ++i) {
        const netaddr::Ipv4Address saddr{0x0A010001u + (static_cast<std::uint32_t>(i) << 8)};
        const netaddr::Ipv4Address raddr{0x0A020001u + static_cast<std::uint32_t>(i)};
        const int port = 5000 + i;
        const SimTime start = i < static_cast<int>(o.starts.size()) ? o.starts[static_cast<std::size_t>(i)]
                                                                    : o.starts.back();
        AppScript snd;
        snd.local_port = TCPC_PORT_UNSPEC;
        snd.rem_port = port;
        snd.rem_addr = raddr;
        snd.log = &d->log;
        // Bulk: far more than the run can carry, handed over at once (ns-3's BulkSend, MaxBytes 0).
        snd.actions = {{start, AppAction::Kind::open},
                       {start + SimTime::from_us(1), AppAction::Kind::send, static_cast<std::uint32_t>(o.mss), 0,
                        packets}};
        AppScript rcv;
        rcv.local_port = port;
        rcv.log = &d->log;
        rcv.actions = {{SimTime::from_ms(1), AppAction::Kind::listen}};
        auto sattrs = common;
        sattrs.insert(sattrs.end(), o.sender_attrs.begin(), o.sender_attrs.end());
        auto rattrs = common;
        rattrs.insert(rattrs.end(), o.receiver_attrs.begin(), o.receiver_attrs.end());
        const auto host = [] { return std::unique_ptr<Process>(std::make_unique<HostIp>()); };
        d->senders.push_back(b.add_node_with_ip("s" + std::to_string(i), saddr, std::move(snd), "Default", sattrs,
                                                part(2 * i), host));
        d->receivers.push_back(b.add_node_with_ip("r" + std::to_string(i), raddr, std::move(rcv), "Default", rattrs,
                                                  part(2 * i + 1), host));
    }
    const ObjId rnode = *b.net().add_node("router", part(2 * o.flows));
    (void)b.net().models().add("tcp_test_router", [cfg] { return std::unique_ptr<Process>(std::make_unique<Router>(cfg)); });
    ModuleAttrs ra;
    ra.process_model = "tcp_test_router";
    const ObjId router = *b.net().add_module(rnode, "router", ModuleKind::Processor, ra);
    int strm = 0;
    for (int i = 0; i < o.flows; ++i) {
        const Endpoint& s = b.at(d->senders[static_cast<std::size_t>(i)]);
        const Endpoint& r = b.at(d->receivers[static_cast<std::size_t>(i)]);
        // sender <-> router: access links, no serialisation.
        (void)b.net().add_stream(s.ip, router, StreamAttrs{1, strm, o.access_delay, IntrptMethod::Scheduled});
        (void)b.net().add_stream(router, s.ip, StreamAttrs{strm, 1, o.access_delay, IntrptMethod::Scheduled});
        cfg->port_of[s.addr.to_string()] = strm;
        cfg->group_of[strm] = strm;
        ++strm;
        // router <-> receiver: the bottleneck towards the receiver, none on the way back.
        (void)b.net().add_stream(r.ip, router, StreamAttrs{1, strm, o.btl_delay, IntrptMethod::Scheduled});
        (void)b.net().add_stream(router, r.ip, StreamAttrs{strm, 1, o.btl_delay, IntrptMethod::Scheduled});
        cfg->port_of[r.addr.to_string()] = strm;
        cfg->group_of[strm] = -1;  // every receiver sits behind the one bottleneck FIFO
        ++strm;
    }
    Port btl;
    btl.rate_bps = o.btl_rate_bps;
    btl.limit = o.btl_queue;
    btl.ecn_k = o.ecn_k;
    cfg->groups[-1] = btl;
    return d;
}

std::vector<CwndPoint> cwnd_series(const Dumbbell& d, int flow, std::int64_t mss) {
    std::vector<CwndPoint> out;
    for (const Sample& smp : d.b->stat(d.senders[static_cast<std::size_t>(flow)],
                                       "TCP Connection.Congestion Window Size (bytes)", 1))
        out.push_back({smp.time.seconds(), smp.value / static_cast<double>(mss)});
    return out;
}

FlowSummary summarise(const Dumbbell& d, int flow, double t0, double t1) {
    FlowSummary f;
    const int snd = d.senders[static_cast<std::size_t>(flow)];
    const int rcv = d.receivers[static_cast<std::size_t>(flow)];
    double rx = 0;
    for (const Sample& smp : d.b->stat(rcv, "TCP.Traffic Received (bytes)"))
        if (smp.time.seconds() >= t0 && smp.time.seconds() < t1) rx += smp.value;
    f.goodput_bps = rx * 8 / (t1 - t0);
    const auto cwnd = d.b->stat(snd, "TCP Connection.Congestion Window Size (bytes)", 1);
    double acc = 0, prev_t = t0, prev_v = 0;
    bool have = false;
    for (const Sample& smp : cwnd) {
        const double t = smp.time.seconds();
        if (t >= t0 && smp.value > f.max_cwnd) f.max_cwnd = smp.value;
        if (t <= t0) {
            prev_v = smp.value;
            have = true;
            continue;
        }
        if (t >= t1) break;
        if (have) acc += prev_v * (t - prev_t);
        prev_t = t;
        prev_v = smp.value;
        have = true;
    }
    if (have) acc += prev_v * (t1 - prev_t);
    f.mean_cwnd = acc / (t1 - t0);
    std::vector<double> rec_times, rec_cwnd;
    for (const Sample& smp : d.b->stat(snd, "TCP Connection.Congestion Control State", 1)) {
        if (smp.value == static_cast<double>(cc::CaState::loss)) ++f.rtos;
        if (smp.value != static_cast<double>(cc::CaState::recovery)) continue;
        ++f.recoveries;
        rec_times.push_back(smp.time.seconds());
        double before = 0;
        for (const Sample& c : cwnd) {
            if (c.time >= smp.time) break;
            before = c.value;
        }
        rec_cwnd.push_back(before);
    }
    f.retrans = static_cast<int>(d.b->stat(snd, "TCP Connection.Retransmission Count", 1).size());
    int np = 0, nw = 0;
    double period = 0, wmax = 0;
    for (std::size_t k = 1; k < rec_times.size(); ++k)
        if (rec_times[k - 1] >= t0) {
            period += rec_times[k] - rec_times[k - 1];
            ++np;
        }
    for (std::size_t k = 0; k < rec_times.size(); ++k)
        if (rec_times[k] >= t0) {
            wmax += rec_cwnd[k];
            ++nw;
        }
    f.mean_loss_period = np ? period / np : 0.0;
    f.mean_cwnd_at_loss = nw ? wmax / nw : 0.0;
    f.first_recovery = rec_times.empty() ? -1.0 : rec_times.front();
    return f;
}

std::vector<std::pair<double, double>> sender_series(const Dumbbell& d, int flow, const std::string& name) {
    std::vector<std::pair<double, double>> out;
    for (const Sample& s : d.b->stat(d.senders[static_cast<std::size_t>(flow)], name, 1))
        out.emplace_back(s.time.seconds(), s.value);
    return out;
}

double step_mean(const std::vector<std::pair<double, double>>& v, double t0, double t1) {
    double acc = 0, pt = t0, pv = 0;
    bool have = false;
    for (auto [t, x] : v) {
        if (t <= t0) {
            pv = x;
            have = true;
            continue;
        }
        if (t >= t1) break;
        if (have) acc += pv * (t - pt);
        pt = t;
        pv = x;
        have = true;
    }
    if (have) acc += pv * (t1 - pt);
    return acc / (t1 - t0);
}

BbrSummary bbr_summarise(const Dumbbell& d, int flow, double start, double t0, double t1) {
    BbrSummary b;
    const auto mode = sender_series(d, flow, "TCP Connection.BBR Mode");
    const auto gain = sender_series(d, flow, "TCP Connection.BBR Pacing Gain");
    const auto pace = sender_series(d, flow, "TCP Connection.Pacing Rate (bits/sec)");
    double prev = -1;
    for (auto [t, m] : mode) {
        if (m == 1 && b.t_drain < 0) b.t_drain = t;
        if (m == 2 && b.t_probe_bw < 0) b.t_probe_bw = t;
        if (m == 3 && prev != 3) ++b.probe_rtts;
        prev = m;
    }
    std::vector<double> up;
    double pg = 0;
    for (auto [t, g] : gain) {
        if (t >= t0 && g == 1.25 && pg != 1.25) up.push_back(t);
        pg = g;
    }
    for (std::size_t k = 1; k < up.size(); ++k) b.cycle_mean += up[k] - up[k - 1];
    b.cycle_mean = up.size() > 1 ? b.cycle_mean / static_cast<double>(up.size() - 1) : 0;
    b.cycles = static_cast<int>(up.size());
    double sum = 0;
    b.min_rtt = 1e9;
    for (auto [t, r] : sender_series(d, flow, "TCP Connection.RTT Sample (sec)")) {
        if (t < t0 || t >= t1 || r <= 0) continue;
        sum += r;
        ++b.rtt_samples;
        b.min_rtt = std::min(b.min_rtt, r);
        b.max_rtt = std::max(b.max_rtt, r);
    }
    b.mean_rtt = b.rtt_samples ? sum / b.rtt_samples : 0;
    if (!b.rtt_samples) b.min_rtt = 0;
    b.mean_pacing = step_mean(pace, t0, t1);
    b.mean_pacing_startup = step_mean(pace, start, start + 1);
    b.mean_pacing_2_5 = step_mean(pace, start + 1, start + 4);
    // Cruising: mode PROBE_BW and pacing gain 1.
    struct Ev {
        double t;
        int k;
        double v;
    };
    std::vector<Ev> ev;
    for (auto [t, v] : pace) ev.push_back({t, 0, v});
    for (auto [t, v] : gain) ev.push_back({t, 1, v});
    for (auto [t, v] : mode) ev.push_back({t, 2, v});
    std::stable_sort(ev.begin(), ev.end(), [](const Ev& a, const Ev& c) { return a.t < c.t; });
    double rate = 0, g = 0, m = -1, pt = t0, acc = 0, dur = 0;
    const auto take = [&](double until) {
        const double a = std::max(pt, t0), c = std::min(until, t1);
        if (c > a && g == 1.0 && m == 2) {
            acc += rate * (c - a);
            dur += c - a;
        }
    };
    for (const Ev& e : ev) {
        take(e.t);
        pt = e.t;
        (e.k == 0 ? rate : e.k == 1 ? g : m) = e.v;
    }
    take(t1);
    b.cruise_pacing = dur > 0 ? acc / dur : 0;
    return b;
}

}  // namespace netlab::tcp::testing
