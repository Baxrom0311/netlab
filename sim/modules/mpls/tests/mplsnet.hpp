#pragma once
// A small scenario builder for the eight process models: one node carries an `mpls` module, an
// `ldp` module and an `rsvp` module, and a link connects two nodes' matching modules so that an
// LDP or RSVP send on the interface's stream reaches the peer's module.
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "netlab/ip/config.hpp"
#include "netlab/ip/formats.hpp"
#include "netlab/ip/processes.hpp"
#include "netlab/ip/routing_api.hpp"
#include "netlab/mpls/processes.hpp"
#include "netlab/process/module.hpp"

namespace netlab::mpls::testing {

inline SimTime sec(double s) { return SimTime::from_seconds(s); }

// A driver process that sits beside the real `ip` module and does, from inside a process event,
// the two things a test cannot do from outside one.
//
//  1. It builds a datagram of the configured size, classifies it into the configured FEC name and
//     invokes the node's REAL `mpls_mgr` synchronously, exactly as IP's forwarding path does.
//     That is the only way a statistic write can happen, because `op_stat_write` needs a current
//     process.
//  2. It installs and withdraws routes in the node's FIB through `ip::RouteApi`, which is how a
//     redistribution reaches topology LDP's `act_label_refresh` at all: the FIB announces the
//     change to every registered routing process as a process interrupt with code -100
//     (`ip::kCodeRedistribute`), and `MplsLdpTopo::init_enter` is what registers for it. Route
//     jobs need `Scenario::enable_ip()`, because without a real `ip` module there is no FIB to
//     install into.
//
// One instance per router that asks for one.
class MplsIpDriver final : public process::Process {
public:
    // One equal-cost next hop of a route job.
    struct Hop {
        netaddr::Ipv4Address next_hop{};
        std::int32_t out_iface = ip::kIfaceInvalid;  // kIfaceInvalid = resolve from the next hop
    };
    // An install or a withdrawal, at a simulated time. `Add` and `Update` both install (the FIB
    // decides which of the two it announces); `Withdraw` takes the protocol's route away.
    struct RouteJob {
        SimTime at{};
        ip::RedistAction action = ip::RedistAction::Add;
        netaddr::Ipv4Prefix prefix{};
        std::vector<Hop> hops;
        double metric = 1.0;
        ip::RouteProto proto = ip::RouteProto::Ospf;
    };
    struct Config {
        process::ObjId mpls_module = process::kInvalidObjId;
        std::string fec_name;
        std::uint64_t bits = 1000;
        std::int32_t ttl = 64;
        std::vector<SimTime> at;  // when to inject, in order
        std::vector<RouteJob> routes;
        // Filled by the driver.
        std::vector<Outcome> outcomes;
    };
    // Self-interrupt codes above this one are route jobs; below it, packet injections.
    static constexpr int kRouteCodeBase = 1'000'000;
    static std::map<process::ObjId, Config>& configs() {
        static std::map<process::ObjId, Config> c;
        return c;
    }

    const process::FsmDef& fsm() const override {
        static const process::FsmDef def = [] {
            process::FsmDef d;
            d.model = "mpls_ip_driver";
            d.initial = "init";
            d.states = {{"init", true, "init", "", ""}, {"wait", false, "", "wait", ""}};
            d.transitions = {{"init", "wait", "default", "", "tr_0"}, {"wait", "wait", "", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(process::Binder& b) override {
        b.exec("init", &MplsIpDriver::init_enter);
        b.exec("wait", &MplsIpDriver::wait_exit);
    }

private:
    void init_enter() {
        fmt_ = module().network().formats().find(ip::fmt_name::dgram_v4);
        Config* c = cfg();
        if (c == nullptr) return;
        for (std::size_t i = 0; i < c->at.size(); ++i) {
            (void)process::kp::op_intrpt_schedule_self(c->at[i], static_cast<int>(i));
        }
        for (std::size_t i = 0; i < c->routes.size(); ++i) {
            (void)process::kp::op_intrpt_schedule_self(c->routes[i].at,
                                                       kRouteCodeBase + static_cast<int>(i));
        }
    }
    void wait_exit() {
        Config* c = cfg();
        const process::Interrupt& in = intrpt();
        if (in.type == process::IntrptType::Stream) {
            auto pk = process::kp::op_pk_get(in.strm);
            if (pk) (void)process::kp::op_pk_destroy(*pk);
            return;
        }
        if (in.type != process::IntrptType::Self || c == nullptr) return;
        if (in.code >= kRouteCodeBase) {
            route_job(*c, static_cast<std::size_t>(in.code - kRouteCodeBase));
            return;
        }
        if (fmt_ == nullptr) return;
        packet::Packet pk = packet::Packet::create(module().network().packet_ids(module().partition()),
                                                   module().now(), fmt_);
        pk.set_abstract_size(c->bits);
        PacketArrival arrival;
        arrival.pkt = &pk;
        arrival.inv.intf_recvd_index = 0;
        arrival.inv.instrm = 0;
        arrival.inv.mpls_fec_name = c->fec_name;
        arrival.dg.ttl = c->ttl;
        InvokeInfo info;
        info.type = InvokeType::MplsC_Invoke_Packet_Arrival;
        info.arrival = &arrival;
        process::ProcessorModule* m = module().network().module(c->mpls_module);
        if (m == nullptr) return;
        (void)process::kp::op_pro_invoke(m->root(), &info);
        c->outcomes.push_back(arrival.result.outcome);
        if (pk.valid()) (void)process::kp::op_pk_destroy(pk);
    }
    // The FIB change itself, through the same `RouteApi` a routing protocol uses. The install is
    // one call per equal-cost next hop, which is how a multi-hop entry is built: the first adds
    // the entry and the rest append hops to it.
    void route_job(const Config& c, std::size_t index) {
        if (index >= c.routes.size()) return;
        const RouteJob& j = c.routes[index];
        ip::RouteApi api = ip::RouteApi::attach(module().node());
        if (!api.attached()) return;
        if (j.action == ip::RedistAction::Withdraw) {
            (void)api.withdraw(j.prefix, j.proto);
            return;
        }
        for (const Hop& h : j.hops) {
            ip::RouteSpec spec;
            spec.prefix = j.prefix;
            spec.next_hop = h.next_hop;
            spec.out_iface = h.out_iface;
            spec.metric = j.metric;
            spec.proto = j.proto;
            (void)api.install(spec);
        }
    }
    Config* cfg() {
        auto& all = configs();
        auto it = all.find(module().objid());
        return it == all.end() ? nullptr : &it->second;
    }

    std::shared_ptr<const packet::Format> fmt_;
};

struct Router {
    std::string name;
    process::ObjId node = process::kInvalidObjId;
    process::ObjId mpls = process::kInvalidObjId;
    process::ObjId ldp = process::kInvalidObjId;
    process::ObjId rsvp = process::kInvalidObjId;
    process::ObjId ip = process::kInvalidObjId;       // the real `ip_dispatch`, if enabled
    process::ObjId driver = process::kInvalidObjId;   // the `MplsIpDriver` beside it, if asked for
    std::unique_ptr<NodeData> data;
    MplsSetup setup;
};

class Scenario {
public:
    explicit Scenario(process::NetworkConfig cfg = {}) : net_(cfg) {
        clear_mpls_setups();
        MplsIpDriver::configs().clear();
        register_models(net_.models());
        register_all_formats(net_.formats());
        ip::register_formats(net_.formats());
        // `ip_dispatch` and its children, so that `add_router` can give a node a real IP module.
        // Registering the models creates nothing; only `enable_ip()` does.
        ip::register_models(net_);
        (void)net_.models().add<MplsIpDriver>("mpls_ip_driver");
    }
    ~Scenario() {
        clear_mpls_setups();
        MplsIpDriver::configs().clear();
    }

    process::Network& net() { return net_; }
    PathList& paths() { return paths_; }

    // Every router added from here on carries a real `ip` module (`ip_dispatch`). That is what
    // gives an MPLS test node a FIB: `ip::RouteApi::attach` then attaches, the topology-LDP
    // child's `register_routing_process` actually registers, and a route installed through
    // `MplsIpDriver`'s route jobs reaches `act_label_refresh` as a real redistribution interrupt.
    //
    // It is off by default and not retrofitted onto every test, because an ATTACHED IP module
    // also changes what the other processes read: `MplsMgr::act_lsp_fail_rec` takes the failed
    // interface and the failure/recovery sense from `api.last_event()` instead of from the
    // interrupt (`src/proc_mpls_mgr.cpp:224-229`), and `Rsvp::act_lsp_fail_rec` takes the
    // interface the same way (`src/proc_rsvp.cpp:1475-1478`). The protection and RSVP suites
    // drive failures with no IP module present and assert on that path.
    void enable_ip() { use_ip_ = true; }

    Router& add_router(const std::string& name, kernel::PartitionId part = 0, bool with_rsvp = true) {
        auto r = std::make_unique<Router>();
        r->name = name;
        r->node = *net_.add_node(name, part);
        r->data = std::make_unique<NodeData>();
        r->data->node_name = name;
        // The node's own address, the reference's `my_ip_address`. Interface 0's address stands
        // in for the primary one, which is what the reference reads from the node object id.
        r->data->my_ip_address = addr_of(name, 0);
        r->data->gateway = true;
        r->data->paths = &paths_;
        r->data->spaces.set_global(true);
        (void)r->data->spaces.handle_get(0);

        process::ModuleAttrs a;
        // The IP module goes in FIRST, so that its own initialisation -- which is what publishes
        // it in the node's process registry and installs the FIB's redistribution delivery -- is
        // ahead of the MPLS manager's in the begin-simulation order.
        if (use_ip_) {
            a.process_model = std::string(ip::kModelDispatch);
            r->ip = *net_.add_module(r->node, "ip", process::ModuleKind::Processor, a);
        }
        a.process_model = std::string(model::mpls_mgr);
        r->mpls = *net_.add_module(r->node, "mpls", process::ModuleKind::Processor, a);
        a.process_model = std::string(model::mpls_ldp_mgr);
        r->ldp = *net_.add_module(r->node, "ldp", process::ModuleKind::Processor, a);
        if (with_rsvp) {
            a.process_model = std::string(model::rsvp);
            r->rsvp = *net_.add_module(r->node, "rsvp", process::ModuleKind::Processor, a);
        }
        routers_.push_back(std::move(r));
        return *routers_.back();
    }

    // Gives `name` the driver module, creating it on first call, and returns its objid. Its
    // `Config` -- `driver_config(objid)` -- is where a test adds packet injections or route jobs
    // and where the outcomes land.
    process::ObjId add_driver(const std::string& name) {
        Router& r = router(name);
        if (r.driver != process::kInvalidObjId) return r.driver;
        process::ModuleAttrs a;
        a.process_model = "mpls_ip_driver";
        // Not "ip": with `enable_ip()` that name belongs to the real `ip_dispatch` module, and a
        // node may not carry two modules of one name.
        r.driver = *net_.add_module(r.node, "ip_driver", process::ModuleKind::Processor, a);
        process::StreamAttrs back;  // MPLS hands a packet back to IP on a stream
        back.src_index = 0;
        back.dest_index = 0;
        (void)net_.add_stream(r.mpls, r.driver, back);
        MplsIpDriver::Config c;
        c.mpls_module = r.mpls;
        MplsIpDriver::configs()[r.driver] = std::move(c);
        return r.driver;
    }

    // Gives `name` an IP stand-in that injects one datagram per entry of `at` into the node's own
    // `mpls_mgr`. Returns the driver module's objid; its `Config` is where the outcomes land.
    process::ObjId add_ip_driver(const std::string& name, std::string fec_name, std::vector<SimTime> at,
                                 std::uint64_t bits = 1000, std::int32_t ttl = 64) {
        const process::ObjId drv = add_driver(name);
        MplsIpDriver::Config& c = MplsIpDriver::configs()[drv];
        c.fec_name = std::move(fec_name);
        c.bits = bits;
        c.ttl = ttl;
        c.at = std::move(at);
        return drv;
    }

    // Schedules one FIB change on `name`. Needs `enable_ip()`: the install goes through the real
    // table, which announces it to topology LDP as a redistribution interrupt.
    void add_route(const std::string& name, SimTime at, const std::string& prefix,
                   const std::vector<MplsIpDriver::Hop>& hops, double metric = 1.0,
                   ip::RedistAction action = ip::RedistAction::Add,
                   ip::RouteProto proto = ip::RouteProto::Ospf) {
        const process::ObjId drv = add_driver(name);
        MplsIpDriver::RouteJob j;
        j.at = at;
        j.action = action;
        j.prefix = netaddr::Ipv4Prefix::parse(prefix).value_or(netaddr::Ipv4Prefix{});
        j.hops = hops;
        j.metric = metric;
        j.proto = proto;
        MplsIpDriver::configs()[drv].routes.push_back(std::move(j));
    }
    static MplsIpDriver::Config& driver_config(process::ObjId drv) { return MplsIpDriver::configs()[drv]; }

    Router& router(const std::string& name) {
        for (auto& r : routers_) {
            if (r->name == name) return *r;
        }
        throw std::runtime_error("no such router");
    }

    // A duplex link: `a`'s interface `ia` faces `b`'s interface `ib`. The stream indices are the
    // interface indices on both sides, which is the module's wiring convention.
    void connect(const std::string& a, std::int32_t ia, const std::string& b, std::int32_t ib,
                 SimTime delay = SimTime::from_ms(1)) {
        Router& ra = router(a);
        Router& rb = router(b);
        const std::string link_name = a + "<->" + b;
        process::StreamAttrs sa;
        sa.delay = delay;
        sa.src_index = ia;
        sa.dest_index = ib;
        (void)net_.add_stream(ra.ldp, rb.ldp, sa);
        if (ra.rsvp != process::kInvalidObjId && rb.rsvp != process::kInvalidObjId) {
            (void)net_.add_stream(ra.rsvp, rb.rsvp, sa);
        }
        process::StreamAttrs sb;
        sb.delay = delay;
        sb.src_index = ib;
        sb.dest_index = ia;
        (void)net_.add_stream(rb.ldp, ra.ldp, sb);
        if (ra.rsvp != process::kInvalidObjId && rb.rsvp != process::kInvalidObjId) {
            (void)net_.add_stream(rb.rsvp, ra.rsvp, sb);
        }

        LdpLink la;
        la.iface = ia;
        la.out_strm = ia;
        la.in_strm = ia;
        la.link_name = link_name;
        la.peer_name = b;
        la.local_addr = addr_of(a, ia);
        la.peer_addr = addr_of(b, ib);
        ra.setup.ldp_links.push_back(la);
        ra.data->ifaces[ia].status = true;
        ra.data->ifaces[ia].ldp_status = true;

        LdpLink lb;
        lb.iface = ib;
        lb.out_strm = ib;
        lb.in_strm = ib;
        lb.link_name = link_name;
        lb.peer_name = a;
        lb.local_addr = addr_of(b, ib);
        lb.peer_addr = addr_of(a, ia);
        rb.setup.ldp_links.push_back(lb);
        rb.data->ifaces[ib].status = true;
        rb.data->ifaces[ib].ldp_status = true;
    }

    // An LSP path object with a real topology object id, so its statistics can be registered.
    process::ObjId add_lsp(PathObject p) {
        auto obj = net_.add_compound(routers_.front()->node, "LSP " + p.lsp_name);
        if (obj) p.objid = *obj;
        return paths_.add(std::move(p));
    }

    // Publishes every router's setup. Call after the last connect() and before the run.
    void publish() {
        for (auto& r : routers_) {
            r->setup.data = r->data.get();
            r->setup.mpls_module = r->mpls;
            r->setup.ldp_module = r->ldp;
            r->setup.rsvp_module = r->rsvp;
            r->setup.mpls_status = true;
            for (const LdpLink& l : r->setup.ldp_links) r->setup.iface_out_strm[l.iface] = l.out_strm;
            set_mpls_setup(r->mpls, r->setup);
            set_mpls_setup(r->ldp, r->setup);
            if (r->rsvp != process::kInvalidObjId) set_mpls_setup(r->rsvp, r->setup);
            if (r->ip != process::kInvalidObjId) apply_ip_config(*r);
        }
    }

    // The IP interface table of one router: one row per interface index up to the highest the
    // links gave it, each with `addr_of`'s address and a /24 mask. Two routers joined on the SAME
    // interface index therefore share a subnet, which is what makes each one's address a local
    // next hop on the other -- the condition the reference's
    // `mpls_ldp_one_nhlfe_per_next_hop_create` tests before it builds an NHLFE
    // (`mpls/mpls_ldp_topo.pr.c:269-288`). A test that wants IP-level adjacency connects matching
    // indices: connect("A", 1, "B", 1).
    void apply_ip_config(Router& r) {
        std::int32_t top = -1;
        for (const LdpLink& l : r.setup.ldp_links) top = std::max(top, l.iface);
        ip::NodeIpConfig cfg;
        cfg.gateway = true;
        // Every equal-cost next hop of an entry is usable, so an ECMP route really does carry
        // more than one hop (spec 13.1); the table is otherwise created with a threshold of 1.
        cfg.multipath_threshold = -1;
        cfg.processing.forwarding_rate = -1;
        for (std::int32_t k = 0; k <= top; ++k) {
            ip::IfaceConfig f;
            f.name = "IF" + std::to_string(k);
            f.address = addr_of(r.name, k).to_string();
            f.subnet_mask = "255.255.255.0";
            f.in_stream = k;
            f.out_stream = k;
            f.speed = 10'000'000.0;
            cfg.interfaces.push_back(f);
        }
        cfg.loopbacks.push_back(ip::default_loopback());
        ip::apply_config(net_, r.ip, cfg);
    }

    // Convenience: every router gets the same simulation attributes.
    template <class F>
    void configure(F&& f) {
        for (auto& r : routers_) f(*r);
    }

    static netaddr::Ipv4Address addr_of(const std::string& node, std::int32_t iface) {
        const auto last = static_cast<std::uint8_t>(node.empty() ? 1 : node.back());
        return netaddr::Ipv4Address{10, static_cast<std::uint8_t>(iface + 1), 0, last};
    }

    // The live root process of a module, so a test can read the state a process owns.
    template <class T>
    T* process_of(process::ObjId module) {
        process::ProcessorModule* m = net_.module(module);
        if (m == nullptr) return nullptr;
        return dynamic_cast<T*>(m->process(m->root()));
    }
    LdpShared* ldp_of(const std::string& name) {
        MplsLdpMgr* m = process_of<MplsLdpMgr>(router(name).ldp);
        return m == nullptr ? nullptr : &m->shared();
    }
    Rsvp* rsvp_of(const std::string& name) { return process_of<Rsvp>(router(name).rsvp); }
    MplsMgr* mgr_of(const std::string& name) { return process_of<MplsMgr>(router(name).mpls); }

    process::KpStatus run(SimTime end, bool final = true) { return net_.run_until(end, final); }

    // The node's FIB, for a test that wants to see what IP ended up with. Null without
    // `enable_ip()`.
    const ip::Fib* fib_of(const std::string& name) {
        Router& r = router(name);
        if (r.ip == process::kInvalidObjId) return nullptr;
        process::ProcessorModule* m = net_.module(r.ip);
        if (m == nullptr) return nullptr;
        const auto* md = static_cast<const ip::ModuleData*>(m->modmem());
        return md == nullptr ? nullptr : &md->fib;
    }

private:
    process::Network net_;
    PathList paths_;
    std::vector<std::unique_ptr<Router>> routers_;
    bool use_ip_ = false;
};

}  // namespace netlab::mpls::testing
