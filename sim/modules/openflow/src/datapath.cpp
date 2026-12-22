#include "netlab/openflow/datapath.hpp"

#include <algorithm>
#include <mutex>
#include <utility>

#include "netlab/openflow/encode.hpp"
#include "netlab/process/kp.hpp"
#include "netlab/tcp/constants.hpp"

namespace netlab::openflow {

using namespace netlab::process;
using namespace netlab::process::kp;

namespace {

// The shared-state handle, as `EthShared` does it: a simulation attribute holding an index into a
// process-wide vector, so a model finds its network's state without a global and two networks in
// one process do not see each other's. Ordered by construction and never keyed on a pointer.
constexpr std::string_view kSimAttr = "openflow shared handle";
std::mutex g_instances_mu;
std::vector<OfShared*> g_instances;

// Self-interrupt codes.
enum : int { kConnect = 1, kIdle = 2, kEcho = 3, kSweep = 4 };

// The frame fields a packet-out's bytes are read into. Named rather than included: see
// pipeline.cpp for why this module does not link against netlab_ethernet.
constexpr std::string_view kEthFormat = "ethernet_v2";
constexpr std::string_view kEthDst = "dst_addr";
constexpr std::string_view kEthSrc = "src_addr";
constexpr std::string_view kEthType = "type";

constexpr std::uint64_t kNsPerSec = 1'000'000'000ULL;

std::uint64_t be_read(std::span<const std::byte> b, std::size_t off, std::size_t n) {
    std::uint64_t v = 0;
    for (std::size_t i = 0; i < n; ++i) v = (v << 8) | std::to_integer<std::uint8_t>(b[off + i]);
    return v;
}

// THE TRACE GATE. The gap this block named is CLOSED as of #256; the text is kept because the
// design decision it records is still the right one and the history is worth keeping.
//
// The product's own trace facility is `op_prg_odb_ltrace_active(label)` as the gate and
// `op_prg_odb_print_minor` as the sink, and that is what this model uses - nothing new is built
// here. The sink works: `op_prg_odb_print_minor` tags the line with (module, time) and puts it in
// `Network::logs()`, which is what every test and every scenario reads.
//
// The GATE did not. `sim/modules/process/src/kp.cpp:1457` was
//
//     bool op_prg_odb_ltrace_active(std::string_view) { return false; }
//
// an unconditional false, with `op_prg_odb_trace_active()` beside it the same, so no scenario could
// switch a label on. #256 wired both to `Network`'s label registry behind a debug-mode flag, which
// is the reference's own two-level structure (`op_kp_cover.h:1564-1565` against `:1546`).
// Measured there: 33 emission sites across five modules were inert, not the five named here --
// ISIS never consulted the gate at all and multicast did, so this list had the wrong two entries.
//
// What this model does is gate on its OWN attribute and keep the label check beside it, so the
// lines can be turned on by configuration AND by the label gate. That `trace_ ||` is why OpenFlow
// kept working while the other five went quiet, and it is why the pair is kept now rather than
// reduced to the label alone. The sink is still the product's.
constexpr std::string_view kTrace = "openflow";

}  // namespace

void register_formats(packet::FormatRegistry& reg) {
    using packet::FieldDef;
    packet::FormatDef d;
    d.name = std::string(kChannelFormat);
    // No declared width: the packet is charged exactly the bytes it carries, so TCP accounts for
    // the real length of the OpenFlow write rather than for a padded one.
    d.fields = {FieldDef::bytes(std::string(kChannelDataField))};
    // add_shared, not add: registering twice is normal (one call per network) and an identical
    // definition must be accepted rather than conflict.
    (void)reg.add_shared(std::move(d));
}

// ---- OfShared ---------------------------------------------------------------------------------

OfShared::~OfShared() {
    std::lock_guard lk(g_instances_mu);
    for (OfShared*& s : g_instances)
        if (s == this) s = nullptr;
}

void OfShared::install(process::Network& net, OfShared& s) {
    std::int64_t handle = 0;
    {
        std::lock_guard lk(g_instances_mu);
        for (std::size_t i = 0; i < g_instances.size() && handle == 0; ++i)
            if (g_instances[i] == &s) handle = static_cast<std::int64_t>(i) + 1;
        if (handle == 0) {
            g_instances.push_back(&s);
            handle = static_cast<std::int64_t>(g_instances.size());
        }
    }
    net.set_sim_attr(kSimAttr, handle);
}

OfShared* OfShared::of(process::Network& net) {
    auto v = net.sim_attr(kSimAttr);
    if (!v) return nullptr;
    auto* i = std::get_if<std::int64_t>(&*v);
    if (i == nullptr || *i <= 0) return nullptr;
    const auto index = static_cast<std::size_t>(*i - 1);
    std::lock_guard lk(g_instances_mu);
    if (index >= g_instances.size()) return nullptr;
    return g_instances[index];
}

OfSwitch& OfShared::switch_for(process::ObjId node, const SwitchConfigAttrs& cfg) {
    std::lock_guard lk(mu_);
    const auto it = switches_.find(node);
    if (it != switches_.end()) return *it->second;
    auto [pos, added] = switches_.emplace(node, std::make_unique<OfSwitch>(cfg));
    (void)added;
    // The `unique_ptr` is what makes handing out a reference safe: the OfSwitch does not move when
    // another node inserts, so a datapath may keep the pointer for the whole run.
    return *pos->second;
}

OfSwitch* OfShared::find(process::ObjId node) {
    std::lock_guard lk(mu_);
    const auto it = switches_.find(node);
    return it == switches_.end() ? nullptr : it->second.get();
}

std::vector<process::ObjId> OfShared::nodes() const {
    std::lock_guard lk(mu_);
    std::vector<process::ObjId> out;
    out.reserve(switches_.size());
    for (const auto& [node, sw] : switches_) {
        (void)sw;
        out.push_back(node);
    }
    return out;
}

// ---- the process model --------------------------------------------------------------------

const FsmDef& OfDatapath::table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "of_datapath_v13";
        d.initial = "init";
        d.states = {
            {"init", false, "init_enter", "", "read the attributes, find the ports, make the switch"},
            {"connect", false, "connect_enter", "", "open the TCP connection to the controller"},
            {"idle", false, "", "idle_exit", "frames from the ports, bytes from the controller"},
        };
        d.transitions = {
            {"init", "connect", "SELF", "", "tr_0"},
            {"init", "init", "default", "", "tr_i"},
            {"connect", "idle", "SELF", "", "tr_1"},
            {"connect", "connect", "default", "", "tr_c"},
            {"idle", "idle", "default", "", "tr_2"},
        };
        d.attributes = {
            {"OpenFlow Parameters.Datapath ID", AttrValue{std::int64_t{0}}, "",
             "the 64-bit datapath id this switch reports in its features reply (A.3.1)", {}},
            {"OpenFlow Parameters.Port Count", AttrValue{std::int64_t{0}}, "ports",
             "how many of this module's streams are OpenFlow ports; port numbers start at 1 (4.5)", {}},
            {"OpenFlow Parameters.Table Count", AttrValue{std::int64_t{1}}, "tables",
             "flow tables, numbered from 0; a goto-table outside the range is refused (5.1)", {}},
            // 5.4's last sentence: "A switch configuration [...] may override this default and
            // specify another behaviour." This attribute IS that configuration, and its default is
            // the specification's default, which is drop and not controller.
            {"OpenFlow Parameters.Table Miss Behaviour", AttrValue{std::int64_t{0}}, "",
             "0 = drop (the 1.3 default, 5.4), 1 = send to the controller (what 1.0 did)",
             {{"Drop", 0.0}, {"Send to Controller", 1.0}}},
            {"OpenFlow Parameters.Miss Send Length", AttrValue{std::int64_t{128}}, "bytes",
             "bytes of a missed packet sent to the controller; 65535 is OFPCML_NO_BUFFER", {}},
            {"OpenFlow Parameters.Controller Address", AttrValue{std::string{}}, "",
             "IPv4 address of the controller; empty means this switch never connects to one", {}},
            // 6.3.3 says 6633 and B.7.11 says it is only "recommended" pending an IANA
            // assignment; IANA later assigned 6653, which is what every deployment uses. See
            // channel.hpp section 4: both are named, the default is the one real life uses.
            {"OpenFlow Parameters.Controller Port", AttrValue{std::int64_t{kControllerPortIana}}, "",
             "TCP port of the controller; 6653 (IANA) by default, 6633 is what 1.3.0 6.3.3 says", {}},
            {"OpenFlow Parameters.Echo Interval", AttrValue{5.0}, "sec",
             "how often an echo request goes out; 0 disables echoes and so disables ever "
             "detecting a dead controller (6.3.5)", {}},
            {"OpenFlow Parameters.Echo Timeout", AttrValue{15.0}, "sec",
             "how long an unanswered echo may stand before contact is declared lost (6.3.2)", {}},
            {"OpenFlow Parameters.Failure Mode", AttrValue{std::int64_t{0}}, "",
             "0 = fail secure, 1 = fail standalone (6.3.2)",
             {{"Fail Secure", 0.0}, {"Fail Standalone", 1.0}}},
            // See the trace note at the top of this file: the product's label gate is an
            // unconditional false, so this attribute is what actually turns the lines on. Every
            // packet-in, flow-mod, packet-out and flow-table change is traced when it is set, which
            // is what the owner asked for by name.
            {"OpenFlow Parameters.Controller Reconnect Interval", AttrValue{1.0}, "sec",
             "how long after a refused or lost connection the switch tries the controller again; "
             "0 never retries, and then a switch that boots before its controller never connects", {}},
            {"OpenFlow Parameters.Trace", AttrValue{std::int64_t{0}}, "",
             "0 = off, 1 = trace every packet-in, flow-mod, packet-out and flow-table change",
             {{"Off", 0.0}, {"On", 1.0}}},
            {"OpenFlow Parameters.Flow Expiry Scan Interval", AttrValue{1.0}, "sec",
             "how often idle/hard timeouts are evaluated; the table is lazy, so this is one "
             "scheduled event per switch rather than one per entry", {}},
        };
        d.state_vars = {"OfShared* shared_",
                        "OfSwitch* sw_",
                        "ControllerChannel chan_",
                        "tcp::TcpApi tcp_; tcp::TcpApi::Connection conn_",
                        "std::vector<std::byte> txbuf_",
                        "std::uint32_t port_count_; int tcp_stream_"};
        d.intrpts.begsim = true;
        d.doc = "OpenFlow 1.3 switch datapath: the flow tables, the pipeline, and the controller "
                "channel over TCP.";
        return d;
    }();
    return def;
}

void OfDatapath::bind(Binder& b) {
    b.exec("init_enter", &OfDatapath::init_enter);
    b.exec("connect_enter", &OfDatapath::connect_enter);
    b.exec("idle_exit", &OfDatapath::idle_exit);
    b.cond("SELF", &OfDatapath::c_self);
}

bool OfDatapath::c_self() const { return intrpt().type == IntrptType::Self; }

TimeNs OfDatapath::now_ns() const {
    return static_cast<TimeNs>(module().now().ps() / 1000);
}

bool OfDatapath::tracing() const { return trace_ || op_prg_odb_ltrace_active(kTrace); }

void OfDatapath::log1(const std::string& line) const {
    if (!tracing()) return;
    (void)op_prg_odb_print_minor(line);
}

void OfDatapath::log(const std::vector<std::string>& lines) const {
    if (lines.empty() || !tracing()) return;
    for (const std::string& l : lines) (void)op_prg_odb_print_minor(l);
}

void OfDatapath::read_attributes() {
    const ObjId self = op_id_self().value_or(kInvalidObjId);
    auto i64 = [&](std::string_view name, std::int64_t dflt) {
        std::int64_t v = dflt;
        (void)op_ima_obj_attr_get(self, name, v);
        return v;
    };
    auto dbl = [&](std::string_view name, double dflt) {
        double v = dflt;
        (void)op_ima_obj_attr_get(self, name, v);
        return v;
    };
    auto str = [&](std::string_view name) {
        std::string v;
        (void)op_ima_obj_attr_get(self, name, v);
        return v;
    };

    cfg_.datapath_id = static_cast<std::uint64_t>(i64("OpenFlow Parameters.Datapath ID", 0));
    port_count_ = static_cast<std::uint32_t>(std::max<std::int64_t>(0, i64("OpenFlow Parameters.Port Count", 0)));
    cfg_.table_count = static_cast<std::uint8_t>(std::clamp<std::int64_t>(i64("OpenFlow Parameters.Table Count", 1), 1, 255));
    cfg_.miss = i64("OpenFlow Parameters.Table Miss Behaviour", 0) == 1 ? MissBehaviour::Controller
                                                                       : MissBehaviour::Drop;
    cfg_.miss_send_len = static_cast<std::uint16_t>(
        std::clamp<std::int64_t>(i64("OpenFlow Parameters.Miss Send Length", 128), 0, 0xffff));

    chan_cfg_.datapath_id = cfg_.datapath_id;
    chan_cfg_.n_tables = cfg_.table_count;
    chan_cfg_.n_buffers = 0;  // see switch.hpp: this switch buffers nothing and says so
    chan_cfg_.controller_port = static_cast<std::uint16_t>(
        std::clamp<std::int64_t>(i64("OpenFlow Parameters.Controller Port", kControllerPortIana), 1, 0xffff));
    const double ei = dbl("OpenFlow Parameters.Echo Interval", 5.0);
    const double et = dbl("OpenFlow Parameters.Echo Timeout", 15.0);
    chan_cfg_.echo_interval_ns = ei <= 0 ? 0 : static_cast<std::uint64_t>(ei * static_cast<double>(kNsPerSec));
    chan_cfg_.echo_timeout_ns = et <= 0 ? 0 : static_cast<std::uint64_t>(et * static_cast<double>(kNsPerSec));
    chan_cfg_.fail_mode = i64("OpenFlow Parameters.Failure Mode", 0) == 1 ? FailMode::Standalone
                                                                         : FailMode::Secure;
    trace_ = i64("OpenFlow Parameters.Trace", 0) != 0;
    const double rc = dbl("OpenFlow Parameters.Controller Reconnect Interval", 1.0);
    reconnect_ns_ = rc <= 0 ? 0 : static_cast<std::uint64_t>(rc * static_cast<double>(kNsPerSec));
    const double scan = dbl("OpenFlow Parameters.Flow Expiry Scan Interval", 1.0);
    sweep_interval_ns_ = scan <= 0 ? 0 : static_cast<std::uint64_t>(scan * static_cast<double>(kNsPerSec));

    if (const std::string a = str("OpenFlow Parameters.Controller Address"); !a.empty())
        if (auto parsed = netaddr::Ipv4Address::parse(a); parsed) controller_ = *parsed;
}

void OfDatapath::discover_ports() {
    // Streams 0 .. port_count_-1 are the OpenFlow ports; the next one is TCP. "Ports are numbered
    // starting from 1" (4.5), so stream i is port i + 1 and port p is stream p - 1.
    for (std::uint32_t i = 0; i < port_count_; ++i) sw_->add_port(i + 1, /*blocked=*/false);
    tcp_stream_ = static_cast<int>(port_count_);
}

void OfDatapath::init_enter() {
    read_attributes();
    shared_ = OfShared::of(module().network());
    if (shared_ == nullptr) {
        // Nothing installed the shared state: the switch cannot exist, and saying so is better
        // than a datapath with no tables that silently drops everything.
        log1("of_datapath: no OfShared installed on this network; the datapath is inert");
        return;
    }
    sw_ = &shared_->switch_for(module().node(), cfg_);
    sw_->set_frame_codec(this);
    sw_->set_fail_mode(chan_cfg_.fail_mode);
    discover_ports();
    chan_ = ControllerChannel(chan_cfg_);
    chan_.set_handler(sw_);
    log1("of_datapath: datapath 0x" + std::to_string(cfg_.datapath_id) + ", " +
         std::to_string(port_count_) + " port(s), " +
         std::to_string(static_cast<unsigned>(cfg_.table_count)) + " table(s), miss " +
         std::string(to_string(cfg_.miss)));
    arm_sweep();
    // Advance to `connect`. Every state of this machine does its work in its ENTER executive and
    // schedules the step to the next, which is the shape bridge_dispatch_v2 uses: an interrupt
    // that fires a transition is CONSUMED by it, so work put in a transition's executive instead
    // would be work the machine performs once and then cannot be given again.
    (void)op_intrpt_schedule_self(module().now(), kConnect);
}

void OfDatapath::connect_enter() {
    // The step to `idle`, scheduled FIRST: `idle` is the only state whose exit executive handles
    // stream interrupts, so a machine that stops in `connect` is a datapath that silently ignores
    // every frame on every port. That is exactly what the first draft of this model did.
    (void)op_intrpt_schedule_self(module().now(), kIdle);
    try_connect();
}

// A SWITCH THAT CANNOT REACH ITS CONTROLLER RETRIES, which 6.3.2 takes for granted when it says
// "Upon connecting to a controller again, the existing flow entries remain." It is also what makes
// this model independent of the order the node's modules happen to be created in: `tcp_manager_v3`
// leaves its `init` state on the first interrupt it receives AFTER begsim, and that transition
// CONSUMES the interrupt, so an open command issued at the first instant of the run is swallowed
// and answered with conn_id 0. Measured here on 2026-12-21: with the datapath module created
// before the TCP module, the very first open always lost. A model that depended on being created
// second would be a model that worked by accident.
void OfDatapath::try_connect() {
    if (sw_ == nullptr) return;
    if (controller_ == netaddr::Ipv4Address{}) {
        // A switch with no controller configured is a legitimate scenario, and 6.3.2's fail-secure
        // mode is exactly what it is in: the tables work, nothing goes to a controller.
        log1("of_datapath: no controller address configured, running " +
             std::string(to_string(chan_cfg_.fail_mode)) + " (6.3.2)");
        return;
    }
    if (conn_.valid() || connecting_) return;
    const auto retry = [this] {
        if (reconnect_ns_ == 0) return;
        (void)op_intrpt_schedule_self(
            module().now() + SimTime::from_ps(static_cast<std::int64_t>(reconnect_ns_ * 1000)),
            kConnect);
    };
    if (auto s = tcp_.attach(); !s) {
        log1("of_datapath: no TCP module in this node yet; retrying the controller connection");
        retry();
        return;
    }
    tcp::TcpApi::OpenOptions o;
    o.local_port = tcp::TCPC_PORT_UNSPEC;  // an ephemeral port: the switch calls out (6.3)
    o.rem_port = static_cast<int>(chan_cfg_.controller_port);
    o.rem_addr = controller_;
    const auto opened = tcp_.open(/*active=*/true, o);
    if (!opened || !opened->valid()) {
        log1("of_datapath: the controller connection was refused; retrying");
        retry();
        return;
    }
    conn_ = *opened;
    connecting_ = true;
    log1("of_datapath: opening a connection to the controller at " + controller_.to_string() + ":" +
         std::to_string(chan_cfg_.controller_port));
}

// ONE PENDING ECHO WAKE AT A TIME. `drive` is called for every message the controller sends, and
// an unconditional re-arm would schedule a new self interrupt on each one without cancelling the
// last - so the event queue would grow linearly with controller traffic for the whole run. Each
// extra wake is harmless on its own, because `ControllerChannel::tick` only acts when something is
// due, which is exactly why the growth would not have shown up as a wrong answer.
void OfDatapath::arm_echo() {
    const TimeNs now = now_ns();
    const TimeNs next = chan_.next_wake(now);
    if (next == 0) {
        echo_armed_ = 0;
        return;
    }
    if (echo_armed_ != 0 && echo_armed_ == next) return;  // already waiting for exactly this
    echo_armed_ = next;
    const SimTime at =
        module().now() + SimTime::from_ps(static_cast<std::int64_t>((next > now ? next - now : 0) * 1000));
    (void)op_intrpt_schedule_self(at, kEcho);
}

void OfDatapath::arm_sweep() {
    if (sweep_interval_ns_ == 0) return;
    (void)op_intrpt_schedule_self(
        module().now() + SimTime::from_ps(static_cast<std::int64_t>(sweep_interval_ns_ * 1000)),
        kSweep);
}

void OfDatapath::flush() {
    if (txbuf_.empty()) return;
    if (tcp_stream_ < 0 || !conn_.valid()) {
        // 6.3.2 fail-secure: "packets and messages destined to the controllers are dropped". The
        // buffer is DISCARDED and not held: a switch that queued every reply for a controller that
        // may never return would grow that queue for the whole run, and the replies would be
        // answers to requests the controller has long forgotten by the time it reconnected.
        log1("of_channel: " + std::to_string(txbuf_.size()) +
             " bytes for the controller dropped, no connection (" +
             std::string(to_string(chan_cfg_.fail_mode)) + ", 6.3.2)");
        txbuf_.clear();
        return;
    }
    // One application packet per flush, holding every byte queued since the last one - which is
    // what a socket write does, and why the receiver needs the framer: this packet may carry
    // several OpenFlow messages.
    auto pk = op_pk_create_fmt(kChannelFormat);
    if (!pk) return;
    (void)pk->set_bytes(kChannelDataField, packet::Bytes(txbuf_.begin(), txbuf_.end()));
    (void)tcp_.send(conn_, std::move(*pk), 0, 0);
    txbuf_.clear();
}

void OfDatapath::drive(ChannelActions acts) {
    log(acts.log);
    for (const Message& m : acts.send) {
        const std::vector<std::byte> bytes = encode(m);
        txbuf_.insert(txbuf_.end(), bytes.begin(), bytes.end());
    }
    flush();
    if (acts.lost && sw_ != nullptr) sw_->set_connected(false);
    if (acts.close && conn_.valid()) {
        (void)tcp_.close(conn_);
        conn_ = tcp::TcpApi::Connection{};
    }
    if (!acts.send.empty() || !acts.lost) arm_echo();
}

void OfDatapath::emit(SwitchActions acts) {
    log(acts.log);
    for (SwitchActions::Egress& e : acts.out) {
        // Port p is out-stream p - 1: see `discover_ports`.
        if (e.port == 0 || e.port > port_count_) continue;
        (void)op_pk_send(std::move(e.frame), static_cast<int>(e.port - 1));
    }
    if (!acts.to_controller.empty()) {
        for (const Message& m : acts.to_controller) {
            const std::vector<std::byte> bytes = encode(m);
            txbuf_.insert(txbuf_.end(), bytes.begin(), bytes.end());
        }
        flush();
    }
}

void OfDatapath::on_self(int code) {
    switch (code) {
        case kConnect:
            // The retry. The first kConnect is consumed by the init -> connect transition; this is
            // a later one, raised because an open was refused or the connection went away.
            try_connect();
            break;
        case kIdle:
            // Consumed by the connect -> idle transition before reaching here; listed so that an
            // unexpected one is not silently taken for an echo.
            break;
        case kEcho:
            echo_armed_ = 0;  // this wake has fired; the next one is armed by `drive`
            drive(chan_.tick(now_ns()));
            break;
        case kSweep:
            if (sw_ != nullptr) emit(sw_->sweep(now_ns()));
            arm_sweep();
            break;
        default: break;
    }
}

void OfDatapath::on_stream() {
    const Interrupt& in = intrpt();
    if (sw_ == nullptr) return;
    if (in.strm == tcp_stream_) {
        // Bytes from the controller. A TCP indication may carry several packets; the ICI says how
        // many, exactly as the reference's applications read it.
        int count = 1;
        if (in.ici) count = static_cast<int>(in.ici->get_int("packet count").value_or(1));
        for (int i = 0; i < count; ++i) {
            auto pk = op_pk_get(in.strm);
            if (!pk) break;
            const auto data = pk->get_bytes(kChannelDataField);
            if (data) {
                SwitchActions pending;
                sw_->set_pending(&pending);
                drive(chan_.received(std::span<const std::byte>(data->data(), data->size()), now_ns()));
                sw_->set_pending(nullptr);
                if (chan_.established()) sw_->set_connected(true);
                emit(std::move(pending));
            }
            (void)op_pk_destroy(*pk);
        }
        (void)tcp_.receive(conn_, 1);
        return;
    }
    // A frame on an OpenFlow port.
    auto pk = op_pk_get(in.strm);
    if (!pk) return;
    const auto port = static_cast<std::uint32_t>(in.strm) + 1;  // 4.5: ports start at 1
    emit(sw_->ingress(*pk, port, now_ns()));
    (void)op_pk_destroy(*pk);
}

void OfDatapath::idle_exit() {
    const Interrupt& in = intrpt();
    if (in.type == IntrptType::Self) {
        on_self(in.code);
        return;
    }
    if (in.type == IntrptType::Remote && in.ici) {
        const int status = static_cast<int>(in.ici->get_int("status").value_or(0));
        if (status == tcp::TCPC_IND_ESTAB) {
            connecting_ = false;
            log1("of_datapath: connected to the controller at " + controller_.to_string() + ":" +
                 std::to_string(chan_cfg_.controller_port));
            // 6.3.1: the hello goes out the moment the connection is up.
            drive(chan_.connected(now_ns()));
            (void)tcp_.receive(conn_, 1);
            return;
        }
        if (status == tcp::TCPC_IND_CLOSED || status == tcp::TCPC_IND_ABORTED) {
            drive(chan_.closed(now_ns()));
            if (sw_ != nullptr) sw_->set_connected(false);
            conn_ = tcp::TcpApi::Connection{};
            connecting_ = false;
            // 6.3.2: "Upon connecting to a controller again, the existing flow entries remain."
            // So a reconnection is expected of a switch, and the tables are deliberately not
            // cleared here - the controller may delete them if it wants to.
            if (reconnect_ns_ != 0)
                (void)op_intrpt_schedule_self(
                    module().now() + SimTime::from_ps(static_cast<std::int64_t>(reconnect_ns_ * 1000)),
                    kConnect);
            return;
        }
        return;
    }
    if (in.type == IntrptType::Stream) on_stream();
}

// ---- FrameCodec -------------------------------------------------------------------------------

std::optional<packet::Packet> OfDatapath::frame_from_bytes(std::span<const std::byte> data) {
    // A.4.2 calls the packet-out's data "the packet data". 14 bytes is the shortest thing that can
    // be an ethernet header, and without one there is nothing for the pipeline to match on.
    if (data.size() < 14) return std::nullopt;
    auto pk = op_pk_create_fmt(kEthFormat);
    if (!pk) return std::nullopt;
    (void)pk->set_int(kEthDst, static_cast<std::int64_t>(be_read(data, 0, 6)));
    (void)pk->set_int(kEthSrc, static_cast<std::int64_t>(be_read(data, 6, 6)));
    (void)pk->set_int(kEthType, static_cast<std::int64_t>(be_read(data, 12, 2)));
    // The payload is carried as a size and not as fields: the bytes after the header belong to
    // whatever protocol the ethertype names, and materialising that faithfully would mean a
    // decoder per protocol. The frame is therefore size-accurate and matchable on its ethernet
    // header, which is what a packet-out is for; a match on an inner field will not be satisfied
    // by it, and `FlowTable::matches` refuses rather than guesses.
    if (data.size() > 14) {
        if (auto inner = op_pk_create((data.size() - 14) * 8); inner)
            pk->encapsulate(std::move(*inner));
    }
    return std::optional<packet::Packet>(std::move(*pk));
}

std::vector<std::byte> OfDatapath::frame_to_bytes(const packet::Packet& frame) {
    // See switch.hpp: `to_bytes` "fails with not_serializable for [...] nested-packet fields", and
    // an ethernet_v2 frame carrying a datagram is exactly that. The header is written by hand so
    // that a controller at least receives the 14 bytes it needs to tell one frame from another.
    std::vector<std::byte> out;
    const auto dst = frame.get_int(kEthDst);
    const auto src = frame.get_int(kEthSrc);
    if (!dst || !src) return out;
    const auto type = frame.get_int(kEthType).value_or(0);
    auto push = [&out](std::uint64_t v, std::size_t n) {
        for (std::size_t i = 0; i < n; ++i)
            out.push_back(static_cast<std::byte>((v >> (8 * (n - 1 - i))) & 0xffU));
    };
    push(static_cast<std::uint64_t>(*dst), 6);
    push(static_cast<std::uint64_t>(*src), 6);
    push(static_cast<std::uint64_t>(type), 2);
    return out;
}

void register_models(process::Network& net) {
    register_formats(net.formats());
    (void)net.models().add<OfDatapath>("of_datapath_v13");
}

}  // namespace netlab::openflow
