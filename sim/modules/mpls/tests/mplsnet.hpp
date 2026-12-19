#pragma once
// A small scenario builder for the eight process models: one node carries an `mpls` module, an
// `ldp` module and an `rsvp` module, and a link connects two nodes' matching modules so that an
// LDP or RSVP send on the interface's stream reaches the peer's module.
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "netlab/ip/formats.hpp"
#include "netlab/mpls/processes.hpp"
#include "netlab/process/module.hpp"

namespace netlab::mpls::testing {

inline SimTime sec(double s) { return SimTime::from_seconds(s); }

// Stands in for `ip_dispatch` where a test needs a packet to reach a node's REAL `mpls_mgr`
// inside a process event, which is the only way a statistic write can happen: `op_stat_write`
// needs a current process. At its scheduled time it builds a datagram of the configured size,
// classifies it into the configured FEC name and invokes the manager synchronously, exactly as
// IP's forwarding path does. One instance per router that asks for one.
class MplsIpDriver final : public process::Process {
public:
    struct Config {
        process::ObjId mpls_module = process::kInvalidObjId;
        std::string fec_name;
        std::uint64_t bits = 1000;
        std::int32_t ttl = 64;
        std::vector<SimTime> at;  // when to inject, in order
        // Filled by the driver.
        std::vector<Outcome> outcomes;
    };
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
    }
    void wait_exit() {
        Config* c = cfg();
        const process::Interrupt& in = intrpt();
        if (in.type == process::IntrptType::Stream) {
            auto pk = process::kp::op_pk_get(in.strm);
            if (pk) (void)process::kp::op_pk_destroy(*pk);
            return;
        }
        if (in.type != process::IntrptType::Self || c == nullptr || fmt_ == nullptr) return;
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
        (void)net_.models().add<MplsIpDriver>("mpls_ip_driver");
    }
    ~Scenario() {
        clear_mpls_setups();
        MplsIpDriver::configs().clear();
    }

    process::Network& net() { return net_; }
    PathList& paths() { return paths_; }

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

    // Gives `name` an IP stand-in that injects one datagram per entry of `at` into the node's own
    // `mpls_mgr`. Returns the driver module's objid; its `Config` is where the outcomes land.
    process::ObjId add_ip_driver(const std::string& name, std::string fec_name, std::vector<SimTime> at,
                                 std::uint64_t bits = 1000, std::int32_t ttl = 64) {
        Router& r = router(name);
        process::ModuleAttrs a;
        a.process_model = "mpls_ip_driver";
        const process::ObjId drv = *net_.add_module(r.node, "ip", process::ModuleKind::Processor, a);
        process::StreamAttrs back;  // MPLS hands a packet back to IP on a stream
        back.src_index = 0;
        back.dest_index = 0;
        (void)net_.add_stream(r.mpls, drv, back);
        MplsIpDriver::Config c;
        c.mpls_module = r.mpls;
        c.fec_name = std::move(fec_name);
        c.bits = bits;
        c.ttl = ttl;
        c.at = std::move(at);
        MplsIpDriver::configs()[drv] = std::move(c);
        return drv;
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
        }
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

private:
    process::Network net_;
    PathList paths_;
    std::vector<std::unique_ptr<Router>> routers_;
};

}  // namespace netlab::mpls::testing
