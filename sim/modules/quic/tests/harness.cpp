#include "harness.hpp"

#include <cstdlib>
#include <sstream>
#include <utility>

#include "netlab/udp/constants.hpp"
#include "netlab/udp/formats.hpp"
#include "netlab/apps/register.hpp"

#define REQUIRE_BUILT(expr)        \
    do {                           \
        if (!(expr)) std::abort(); \
    } while (false)

namespace netlab::quic::testing {

using namespace process::kp;
using process::Binder;
using process::FsmDef;
using process::IntrptType;
using process::ModuleAttrs;
using process::ModuleKind;
using process::StreamAttrs;
namespace bn = ::netlab::testing::bottleneck;

std::mutex& log_mutex() {
    static std::mutex m;
    return m;
}

// ---- TestApp ------------------------------------------------------------------------------------

namespace {
constexpr int kActCode = 1000;  // self interrupt code base: kActCode + action index
}

const FsmDef& TestApp::table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "quic_test_app";
        d.initial = "init";
        d.states = {{"init", true, "a_init", "", ""}, {"wait", false, "", "a_wait", ""}};
        d.transitions = {{"init", "wait", "default", "", "tr_0"}, {"wait", "wait", "", "", "tr_1"}};
        d.intrpts.begsim = true;
        return d;
    }();
    return def;
}

void TestApp::bind(Binder& b) {
    b.exec("a_init", &TestApp::init_enter);
    b.exec("a_wait", &TestApp::wait_exit);
}

void TestApp::init_enter() {
    for (std::size_t i = 0; i < s_->actions.size(); ++i)
        (void)op_intrpt_schedule_self(s_->actions[i].at, kActCode + static_cast<int>(i));
}

void TestApp::record(AppEvent e) {
    if (s_->log == nullptr) return;
    e.module = module().hname();
    e.time = op_sim_time().value_or(SimTime{});
    std::lock_guard lk(log_mutex());
    s_->log->push_back(std::move(e));
}

void TestApp::act(const Action& a) {
    if (!api_.attached()) (void)api_.attach();
    switch (a.kind) {
    case Action::Kind::listen: (void)api_.listen(); break;
    case Action::Kind::open: {
        QuicApi::OpenOptions o;
        o.rem_addr = a.rem_addr;
        o.rem_port = a.rem_port;
        o.zero_rtt = a.zero_rtt;
        o.migration = a.migration;
        o.multipath = a.multipath;
        o.datagrams = a.datagrams;
        const QuicApi::Result r = api_.open(o);
        AppEvent e;
        e.kind = r.ok() ? AppEvent::Kind::opened : AppEvent::Kind::refused;
        e.conn = r.conn_id;
        e.text = r.error;
        record(std::move(e));
        if (r.ok()) conn_ = r.conn_id;
        break;
    }
    case Action::Kind::send:
        for (int i = 0; i < a.count; ++i) {
            auto pk = op_pk_create_fmt("quic_test_msg");
            if (!pk) break;
            (void)op_pk_nfd_set_int64(*pk, "command", next_cmd_++);
            (void)op_pk_total_size_set(*pk, a.bytes * 8);
            (void)api_.send(conn_, std::move(*pk));
        }
        break;
    case Action::Kind::close: (void)api_.close(conn_); break;
    case Action::Kind::abort: (void)api_.abort(conn_); break;
    }
}

void TestApp::wait_exit() {
    const process::Interrupt& in = intrpt();
    if (in.type == IntrptType::Self && in.code >= kActCode) {
        const auto i = static_cast<std::size_t>(in.code - kActCode);
        if (i < s_->actions.size()) act(s_->actions[i]);
        return;
    }
    const packet::Ici* ind = op_intrpt_ici().value_or(nullptr);
    const auto conn = static_cast<std::int32_t>(ind != nullptr ? op_ici_attr_get_int64(*ind, "conn_id").value_or(0) : 0);
    if (in.type == IntrptType::Remote) {
        AppEvent e;
        e.conn = conn;
        if (in.code == QUICC_IND_ESTABLISHED) e.kind = AppEvent::Kind::established;
        else if (in.code == QUICC_IND_OPEN) {
            e.kind = AppEvent::Kind::accepted;
            conn_ = conn;
        } else if (in.code == QUICC_IND_CLOSED) {
            e.kind = AppEvent::Kind::closed;
            e.error = ind != nullptr ? op_ici_attr_get_int64(*ind, "error").value_or(0) : 0;
        } else
            return;
        record(std::move(e));
        return;
    }
    if (in.type == IntrptType::Stream) {
        auto pk = op_pk_get(in.strm);
        if (!pk) return;
        AppEvent e;
        e.kind = AppEvent::Kind::message;
        e.conn = conn;
        e.bits = pk->size_bits();
        e.command = op_pk_nfd_get_int64(*pk, "command").value_or(-1);
        (void)op_pk_destroy(*pk);
        record(std::move(e));
    }
}

// ---- TestIp -------------------------------------------------------------------------------------

const FsmDef& TestIp::table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "quic_test_ip";
        d.initial = "init";
        d.states = {{"init", true, "i_init", "", ""}, {"wait", false, "", "i_wait", ""}};
        d.transitions = {{"init", "wait", "default", "", "tr_0"}, {"wait", "wait", "", "", "tr_1"}};
        d.intrpts.begsim = true;
        return d;
    }();
    return def;
}

void TestIp::bind(Binder& b) {
    b.exec("i_init", &TestIp::init_enter);
    b.exec("i_wait", &TestIp::wait_exit);
}

void TestIp::init_enter() {
    const ObjId self = op_id_self().value_or(process::kInvalidObjId);
    const ObjId node = op_topo_parent(self).value_or(process::kInvalidObjId);
    self_ = op_ima_obj_attr_get_str(node, "Primary IP Address").value_or("");
    (void)op_pro_registry_register("quic_test_ip");
    if (auto h = op_pro_self()) {
        (void)op_pro_registry_attr_set(*h, "protocol", AttrValue{std::string(udp::kProtocolIpEncap)});
        (void)op_pro_registry_attr_set(*h, "node objid", AttrValue{static_cast<std::int64_t>(node)});
        (void)op_pro_registry_attr_set(*h, "module objid", AttrValue{static_cast<std::int64_t>(self)});
        (void)op_pro_registry_attr_set(*h, "primary address", AttrValue{self_});
    }
}

void TestIp::wait_exit() {
    const process::Interrupt& in = intrpt();
    if (in.type != IntrptType::Stream) return;
    auto pk = op_pk_get(in.strm);
    if (!pk) return;
    if (in.strm != 0) {  // from the network: up to udp, the indication as it came
        if (in.ici) (void)op_ici_install(*in.ici);
        (void)op_pk_send(std::move(*pk), 0);
        (void)op_ici_install(std::nullopt);
        return;
    }
    std::string dest, src;
    std::int64_t tos = 0;
    if (in.ici) {
        dest = op_ici_attr_get_str(*in.ici, "dest_addr").value_or("");
        src = op_ici_attr_get_str(*in.ici, "src_addr").value_or("");
        tos = op_ici_attr_get_int64(*in.ici, "Type of Service").value_or(0);
    }
    if (src.empty() || src == "0.0.0.0") src = self_;
    auto ind = op_ici_create(udp::formats::inet_encap_ind_name);
    if (!ind) {
        (void)op_pk_destroy(*pk);
        return;
    }
    (void)op_ici_attr_set_str(*ind, "src_addr", src);
    (void)op_ici_attr_set_str(*ind, "dest_addr", dest);
    (void)op_ici_attr_set_int64(*ind, "Type of Service", tos);
    (void)op_ici_attr_set_int64(*ind, "incoming_intf_index", 0);
    (void)op_ici_install(*ind);
    (void)op_pk_send(std::move(*pk), 1);
    (void)op_ici_install(std::nullopt);
    (void)op_ici_destroy(*ind);
}

// ---- the network ------------------------------------------------------------------------------

namespace {
void join(Network& net, ObjId a, ObjId b, int a_out, int b_in, int b_out, int a_in, SimTime delay = {}) {
    REQUIRE_BUILT(net.add_stream(a, b, StreamAttrs{a_out, b_in, delay, process::IntrptMethod::Scheduled}));
    REQUIRE_BUILT(net.add_stream(b, a, StreamAttrs{b_out, a_in, delay, process::IntrptMethod::Scheduled}));
}
ObjId add_module(Network& net, ObjId node, const std::string& name, const std::string& model) {
    ModuleAttrs a;
    a.process_model = model;
    auto m = net.add_module(node, name, ModuleKind::Processor, a);
    REQUIRE_BUILT(m);
    return *m;
}
}  // namespace

QuicNet::QuicNet(process::NetworkConfig cfg, std::shared_ptr<apps::AppsEnv> apps_env)
    : net_(std::make_unique<Network>(cfg)) {
    if (apps_env) apps::register_models(*net_, std::move(apps_env));
    REQUIRE_BUILT(register_quic(*net_));
    REQUIRE_BUILT(net_->formats().add(packet::FormatDef{
        "quic_test_msg", {packet::FieldDef::int_("command", 0)}}));
    (void)net_->models().add<TestIp>("quic_test_ip");
}

Node& QuicNet::add_node(const std::string& name, const std::string& addr, std::vector<Action> actions,
                        const std::vector<std::pair<std::string, AttrValue>>& quic_attrs, kernel::PartitionId part) {
    auto n = std::make_unique<Node>();
    n->addr = addr;
    n->node = *net_->add_node(name, part);
    net_->set_attr(n->node, "Primary IP Address", AttrValue{addr});
    // udp first, so that its begsim runs before quic's setup at time 0.
    n->udp = add_module(*net_, n->node, "udp", udp::kUdpModel);
    n->ip = add_module(*net_, n->node, "ip", "quic_test_ip");
    n->quic = add_module(*net_, n->node, "quic", kQuicModel);
    for (const auto& [k, v] : quic_attrs) net_->set_attr(n->quic, k, v);
    auto script = std::make_shared<AppScript>();
    script->actions = std::move(actions);
    script->log = &log_;
    const std::string model = "quic_test_app_" + name;
    (void)net_->models().add(model, [script] { return std::unique_ptr<Process>(std::make_unique<TestApp>(script)); });
    n->app = add_module(*net_, n->node, "app", model);
    join(*net_, n->app, n->quic, 0, 0, 0, 0);  // app <-> quic on 0
    join(*net_, n->quic, n->udp, 1, 0, 0, 1);  // quic's 1 <-> udp's 0
    join(*net_, n->udp, n->ip, 1, 0, 0, 1);    // udp's 1 <-> ip's 0
    nodes_.push_back(std::move(n));
    return *nodes_.back();
}

Node& QuicNet::add_tpal_node(const std::string& name, const std::string& addr, const std::string& app_model,
                             const std::vector<std::pair<std::string, AttrValue>>& app_attrs,
                             const std::vector<std::pair<std::string, AttrValue>>& quic_attrs, kernel::PartitionId part) {
    auto n = std::make_unique<Node>();
    n->addr = addr;
    n->node = *net_->add_node(name, part);
    net_->set_attr(n->node, "Primary IP Address", AttrValue{addr});
    // udp first (its begsim registers it before quic's setup and TPAL's first open), the
    // application last; the layer order is in the streams.
    n->udp = add_module(*net_, n->node, "udp", udp::kUdpModel);
    n->ip = add_module(*net_, n->node, "ip", "quic_test_ip");
    n->quic = add_module(*net_, n->node, "quic", kQuicModel);
    for (const auto& [k, v] : quic_attrs) net_->set_attr(n->quic, k, v);
    n->tpal = add_module(*net_, n->node, "tpal", "tpal_v3");
    n->app = add_module(*net_, n->node, "application", app_model);
    for (const auto& [k, v] : app_attrs) net_->set_attr(n->app, k, v);
    join(*net_, n->app, n->tpal, 0, 0, 0, 0);   // TPAL's stream 0 is the application
    join(*net_, n->tpal, n->quic, 1, 0, 0, 1);  // tpal's 1 <-> quic's 0
    join(*net_, n->quic, n->udp, 1, 0, 0, 1);   // quic's 1 <-> udp's 0
    join(*net_, n->udp, n->ip, 1, 0, 0, 1);     // udp's 1 <-> ip's 0
    nodes_.push_back(std::move(n));
    return *nodes_.back();
}

void QuicNet::dumbbell(const Node& client, const Node& server, const LinkSpec& l, kernel::PartitionId part) {
    auto cfg = std::make_shared<bn::RouterConfig>();
    cfg->counters = counters_;
    const std::string model = "quic_test_router_" + std::to_string(routers_++);
    (void)net_->models().add(model, [cfg] { return std::unique_ptr<Process>(std::make_unique<bn::Router>(cfg)); });
    const ObjId rnode = *net_->add_node("router" + std::to_string(routers_), part);
    const ObjId router = add_module(*net_, rnode, "router", model);
    // client side: stream 0 both ways; server side: stream 1.
    REQUIRE_BUILT(net_->add_stream(client.ip, router, StreamAttrs{1, 0, l.access_delay, process::IntrptMethod::Scheduled}));
    REQUIRE_BUILT(net_->add_stream(router, client.ip, StreamAttrs{0, 1, l.access_delay, process::IntrptMethod::Scheduled}));
    REQUIRE_BUILT(net_->add_stream(server.ip, router, StreamAttrs{1, 1, l.btl_delay, process::IntrptMethod::Scheduled}));
    REQUIRE_BUILT(net_->add_stream(router, server.ip, StreamAttrs{1, 1, l.btl_delay, process::IntrptMethod::Scheduled}));
    cfg->port_of[client.addr] = 0;
    cfg->port_of[server.addr] = 1;
    cfg->group_of[0] = 0;
    cfg->group_of[1] = 1;
    bn::Port down;  // towards the server: the bottleneck
    bn::Port up;    // towards the client
    if (l.simlink) {
        down.simlink = up.simlink = true;
        down.picosec_per_byte = bn::simlink_picosec_per_byte(static_cast<double>(l.rate_bps));
        down.queue_delay_max_us = l.queue_delay_max_us;
        up.picosec_per_byte = bn::simlink_picosec_per_byte(l.simlink_up_rate_bps);
        down.not_payload_bytes = up.not_payload_bytes = udp::UDPC_DGRAM_HEADER_LEN_BYTES;
    } else {
        down.rate_bps = l.rate_bps;
        down.limit = l.limit;
    }
    cfg->groups[1] = down;
    cfg->groups[0] = up;
}

const QuicProcess* QuicNet::quic(const Node& n) const {
    const auto* m = net_->module(n.quic);
    if (m == nullptr) return nullptr;
    return dynamic_cast<const QuicProcess*>(m->process(m->root()));
}

std::string results_digest(const Network& net) {
    std::ostringstream out;
    for (const auto& m : net.modules()) {
        out << "module " << m->hname() << "\n";
        for (const auto& s : m->stats()) {
            out << "  " << s.name << " [" << s.dim_index << "] n=" << s.samples.size() << "\n";
            for (const auto& smp : s.samples) out << "    " << smp.time.ps() << " " << smp.value << "\n";
        }
    }
    for (const auto& sc : net.scalars()) out << "scalar " << sc.owner << " " << sc.name << " " << sc.value << "\n";
    return out.str();
}

double rx_bytes(const Network& net, const Node& n, double t0, double t1) {
    double b = 0;
    if (const auto* s = net.local_stat(n.quic, kStatRxBytes))
        for (const auto& smp : *s)
            if (smp.time.seconds() >= t0 && smp.time.seconds() < t1) b += smp.value;
    return b;
}

}  // namespace netlab::quic::testing
