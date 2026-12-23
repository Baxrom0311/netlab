#include "netlab/quic/quic.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <limits>
#include <utility>

#include "endpoint.hpp"
#include "netlab/netaddr/ipv4.hpp"
#include "netlab/udp/constants.hpp"
#include "netlab/udp/formats.hpp"
#include "netlab/udp/udp.hpp"

namespace netlab::quic {

using namespace process::kp;
using process::AttrDef;
using process::AttrValue;
using process::IntrptType;

namespace {

constexpr int kCodeSetup = 1;
constexpr int kCodeWake = 2;
constexpr int kSetupTries = 8;
// picoquic's "never": anything past this is no wake-up at all.
constexpr std::uint64_t kNoWakeUs = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max() / 1'000'000);

packet::FieldDef num(std::string n, std::int64_t init) { return packet::FieldDef::int_(std::move(n), 0, init); }
packet::FieldDef str(std::string n) { return packet::FieldDef::string(std::move(n), 0, std::string{}); }

std::int64_t ici_int(const packet::Ici& i, std::string_view f, std::int64_t def) {
    if (auto v = op_ici_attr_get_int64(i, f)) return *v;
    return def;
}
std::string ici_str(const packet::Ici& i, std::string_view f) {
    if (auto v = op_ici_attr_get_str(i, f)) return *v;
    return {};
}
std::string ip_text(std::uint32_t ip) { return netaddr::Ipv4Address{ip}.to_string(); }
std::uint32_t ip_parse(const std::string& s) {
    if (auto a = netaddr::Ipv4Address::parse(s)) return a->value();
    return 0;
}

void put_u64(std::uint8_t* p, std::uint64_t v) {
    for (int i = 0; i < 8; ++i) p[i] = static_cast<std::uint8_t>(v >> (8 * i));
}
std::uint64_t get_u64(const std::uint8_t* p) {
    std::uint64_t v = 0;
    for (int i = 0; i < 8; ++i) v |= static_cast<std::uint64_t>(p[i]) << (8 * i);
    return v;
}

void fnv(std::uint64_t& h, const void* data, std::size_t n) {
    const auto* p = static_cast<const std::uint8_t*>(data);
    for (std::size_t i = 0; i < n; ++i) {
        h ^= p[i];
        h *= 1099511628211ull;
    }
}

struct BoardTable {
    std::mutex mu;
    std::map<process::Network*, std::unique_ptr<MessageBoard>> boards;
};
BoardTable& board_table() {
    static BoardTable t;
    return t;
}

}  // namespace

// ---- the message board -------------------------------------------------------------------------

void MessageBoard::put(std::uint64_t key, Entry e) {
    std::lock_guard lk(mu_);
    m_[key] = std::move(e);
}

std::optional<MessageBoard::Entry> MessageBoard::take(std::uint64_t key) {
    std::lock_guard lk(mu_);
    auto it = m_.find(key);
    if (it == m_.end()) return std::nullopt;
    Entry e = std::move(it->second);
    m_.erase(it);
    return e;
}

std::size_t MessageBoard::size() const {
    std::lock_guard lk(mu_);
    return m_.size();
}

void MessageBoard::clear() {
    std::lock_guard lk(mu_);
    m_.clear();
}

MessageBoard& message_board(process::Network& net) {
    BoardTable& t = board_table();
    std::lock_guard lk(t.mu);
    auto& slot = t.boards[&net];
    if (!slot) slot = std::make_unique<MessageBoard>();
    return *slot;
}

// ---- formats -----------------------------------------------------------------------------------

std::vector<packet::FormatDef> all_formats() {
    return {
        // The UDP payload: the datagram's bytes, charged what they hold.
        {std::string(kDgramFormat), {packet::FieldDef::bytes("bytes")}},
        {std::string(kCommandIci),
         {num("conn_id", 0), str("rem_addr"), num("rem_port", -1), num("status", 0), str("error"),
          num("app src port", -1), num("app dest port", -1), num("zero_rtt", 0), num("migration", 0),
          num("multipath", 0), num("datagrams", 0), num("indications", 1)}},
        {std::string(kIndIci),
         {num("conn_id", 0), str("rem_addr"), num("rem_port", -1), num("local_port", -1), num("app src port", -1),
          num("app dest port", -1), num("error", 0)}},
    };
}

packet::Status register_quic(process::Network& net) {
    // The module runs over udp: the UDP process and its formats come with it - and only those.
    // udp::register_udp would also register that module's own `tpal_v3`, the name the apps
    // module's TPAL holds, and QUIC is meant to run under the apps module's TPAL too
    // (tpal_quic.hpp); the validation harness's UDP case registers the same two things for the
    // same reason (sim/modules/validate/src/case_udp_app_throughput.cpp).
    if (auto r = udp::formats::register_all(net.formats()); !r) return r;
    if (net.models().find(udp::kUdpModel) == nullptr &&
        !net.models().add<udp::UdpProcess>(std::string(udp::kUdpModel)))
        return packet::fail(packet::Errc::duplicate_format, "unable to register the udp process model");
    for (auto& d : all_formats())
        if (auto r = net.formats().add_shared(std::move(d)); !r) return std::unexpected(r.error());
    message_board(net).clear();
    if (net.models().find(kQuicModel) == nullptr && !net.models().add<QuicProcess>(std::string(kQuicModel)))
        return packet::fail(packet::Errc::duplicate_format, "unable to register the process model 'quic'");
    return {};
}

// ---- the picoquic event adaptor ----------------------------------------------------------------

namespace detail {
class Events final : public EndpointEvents {
public:
    explicit Events(QuicProcess& p) : p_(p) {}
    void on_new_connection(ConnId c) override { p_.ev_new_connection(c); }
    void on_ready(ConnId c) override { p_.ev_ready(c); }
    void on_stream_data(ConnId c, std::uint64_t s, const std::uint8_t* b, std::size_t n, bool fin) override {
        p_.ev_stream_data(c, s, b, n, fin);
    }
    void on_closed(ConnId c, std::uint64_t e) override { p_.ev_closed(c, e); }
    std::size_t send_available(ConnId c, std::uint64_t s, std::size_t max, bool& more) override {
        return p_.ev_send_available(c, s, max, more);
    }
    void send_fill(ConnId c, std::uint64_t s, std::uint8_t* buf, std::size_t n) override {
        p_.ev_send_fill(c, s, buf, n);
    }

private:
    QuicProcess& p_;
};
}  // namespace detail

// ---- one connection ----------------------------------------------------------------------------

struct QuicProcess::Conn {
    std::int32_t id = 0;
    bool client = false;
    bool ready = false;
    bool closed = false;
    std::uint64_t close_error = 0;
    ObjId app = process::kInvalidObjId;
    bool indications = true;  // ESTABLISHED / OPEN / CLOSED as remote interrupts to `app`
    std::uint32_t peer_ip = 0;
    std::uint16_t peer_port = 0;
    std::uint64_t send_stream = 0;
    // Messages waiting to be handed to picoquic, oldest first.
    struct OutMsg {
        std::uint64_t len = 0;  // bytes on the wire, header included
        std::uint64_t key = 0;
        std::uint64_t done = 0;
    };
    std::deque<OutMsg> sendq;
    std::uint64_t queued = 0;  // bytes in sendq not yet handed over
    // Receive side: the header being read, and what is left of the current message.
    std::array<std::uint8_t, kMessageHeaderBytes> hdr{};
    std::size_t hdr_have = 0;
    std::uint64_t remaining = 0;
    std::uint64_t key = 0;
    std::uint64_t bytes_sent = 0, bytes_received = 0, messages_delivered = 0;
};

// ---- the process model -------------------------------------------------------------------------

QuicProcess::QuicProcess() : events_(std::make_unique<detail::Events>(*this)) {}
QuicProcess::~QuicProcess() {
    // picoquic_free reports every connection still open as closed: nothing of ours may be
    // touched by then, and no kernel call is valid outside an invocation.
    dying_ = true;
    ep_.reset();
}

const FsmDef& QuicProcess::table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = kQuicModel;
        d.initial = "init";
        d.states = {{"init", true, "q_init", "", "bind the UDP port's attributes, register, schedule setup"},
                    {"wait", false, "", "q_event", "datagrams, commands, application data and wake-ups"}};
        d.transitions = {{"init", "wait", "default", "", "tr_0"}, {"wait", "wait", "", "", "tr_1"}};
        d.intrpts.begsim = true;
        d.attributes = {
            AttrDef{std::string(kAttrCc), AttrValue{std::string("newreno")}, "", "picoquic congestion algorithm id", {}},
            AttrDef{std::string(kAttrPort), AttrValue{kDefaultPort}, "", "UDP port of this endpoint", {}},
            AttrDef{std::string(kAttrAlpn), AttrValue{std::string("netlab")}, "", "ALPN both ends must name", {}},
            AttrDef{std::string(kAttrRandomSeed), AttrValue{std::int64_t{-1}}, "",
                    "seed of the endpoint's random stream; -1: from the module's random stream", {}},
            AttrDef{std::string(kAttr0Rtt), AttrValue{std::string("Disabled")}, "", "refused when Enabled", {}},
            AttrDef{std::string(kAttrMigration), AttrValue{std::string("Disabled")}, "", "refused when Enabled", {}},
            AttrDef{std::string(kAttrMultipath), AttrValue{std::string("Disabled")}, "", "refused when Enabled", {}},
            AttrDef{std::string(kAttrDatagrams), AttrValue{std::string("Disabled")}, "", "refused when Enabled", {}},
        };
        return d;
    }();
    return def;
}

void QuicProcess::bind(Binder& b) {
    b.exec("q_init", &QuicProcess::init_enter);
    b.exec("q_event", &QuicProcess::event_exit);
}

std::uint64_t QuicProcess::now_us() const {
    return static_cast<std::uint64_t>(op_sim_time().value_or(SimTime{}).ps() / 1'000'000);
}

bool QuicProcess::refuse(std::string_view what) {
    ++refused_;
    (void)op_sim_error(process::SimErrorKind::Recover, "quic: not supported by this embedding (refused)",
                       std::string(what));
    return false;
}

void QuicProcess::init_enter() {
    own_mod_ = op_id_self().value_or(process::kInvalidObjId);
    own_node_ = op_topo_parent(own_mod_).value_or(process::kInvalidObjId);
    cc_ = op_ima_obj_attr_get_str(own_mod_, kAttrCc).value_or(cc_);
    port_ = op_ima_obj_attr_get_int32(own_mod_, kAttrPort).value_or(static_cast<std::int32_t>(kDefaultPort));
    alpn_ = op_ima_obj_attr_get_str(own_mod_, kAttrAlpn).value_or(alpn_);
    if (!op_ima_obj_attr_get(own_mod_, kAttrRandomSeed, random_seed_)) random_seed_ = -1;
    const std::pair<std::string_view, std::string_view> refusals[] = {{kAttr0Rtt, kRefuse0Rtt},
                                                                      {kAttrMigration, kRefuseMigration},
                                                                      {kAttrMultipath, kRefuseMultipath},
                                                                      {kAttrDatagrams, kRefuseDatagrams}};
    for (const auto& [attr, what] : refusals)
        if (op_ima_obj_attr_get_str(own_mod_, attr).value_or("Disabled") == "Enabled") {
            if (!refuse_all_) refuse_what_ = std::string(what);
            refuse_all_ = true;
            (void)refuse(what);
        }
    if (auto a = op_ima_obj_attr_get_str(own_node_, "Primary IP Address")) own_ip_ = ip_parse(*a);

    (void)op_pro_registry_register(kQuicModel);
    if (auto self = op_pro_self()) {
        (void)op_pro_registry_attr_set(*self, "protocol", AttrValue{std::string(kProtocolQuic)});
        (void)op_pro_registry_attr_set(*self, "node objid", AttrValue{static_cast<std::int64_t>(own_node_)});
        (void)op_pro_registry_attr_set(*self, "module objid", AttrValue{static_cast<std::int64_t>(own_mod_)});
    }
    rx_bytes_ = op_stat_reg(kStatRxBytes, OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL).value_or(Stathandle{});
    tx_bytes_ = op_stat_reg(kStatTxBytes, OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL).value_or(Stathandle{});
    cwnd_ = op_stat_reg(kStatCwnd, OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL).value_or(Stathandle{});
    rtt_ = op_stat_reg(kStatRtt, OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL).value_or(Stathandle{});
    // A wake-up runs after every other event of its instant: a datagram arriving at the same
    // microsecond is handed to picoquic first, as the native oracle orders them ("arrivals
    // before wake-ups", ~/netlab-oracles/picoquic/quic_dumbbell.c) and as a socket loop would -
    // picoquic then decides what to send knowing it. Without it the order would be the kernel's
    // tie-break by source, which puts this module's wake-up before the router's delivery.
    (void)op_intrpt_priority_set(IntrptType::Self, kCodeWake, -1);
    // udp registers in its own begsim interrupt; it is looked up once both have run.
    (void)op_intrpt_schedule_self(op_sim_time().value_or(SimTime{}), kCodeSetup);
}

int QuicProcess::out_stream_to(ObjId module) const {
    if (auto* m = op_kp_module()) {
        const auto& outs = m->out_streams();
        for (std::size_t i = 0; i < outs.size(); ++i)
            if (outs[i].dest_module == module) return static_cast<int>(i);
    }
    return -1;
}

bool QuicProcess::setup() {
    if (ep_) return true;
    auto found = process::oms::oms_pr_process_discover(own_node_, "",
                                                       {{"protocol", AttrValue{std::string(udp::kProtocolUdp)}}});
    if (!found || found->empty()) return false;
    auto entry = op_kp_network()->registry().entry(found->front());
    if (!entry) return false;
    udp_ = entry->module;
    udp_out_ = out_stream_to(udp_);
    if (udp_out_ < 0) {
        (void)op_sim_error(process::SimErrorKind::Recover, "quic: no stream to the node's udp module", "");
        return false;
    }
    // Bind the port, as every UDP application does: CREATE_PORT, answered in the installed ICI.
    auto ici = udp::formats::create_ici(udp::formats::udp_command_inet_name);
    if (!ici) return false;
    (void)op_ici_attr_set_int64(*ici, "local_port", port_);
    (void)op_ici_attr_set_int64(*ici, "inet_support", 1);
    (void)op_ici_attr_set_int64(*ici, "strm_index", udp::UDPC_STRM_INDEX_UNSPEC);
    (void)op_ici_attr_set_int64(*ici, "status", udp::UDPC_IND_NONE);
    (void)op_ici_install(*ici);
    const auto forced = op_intrpt_force_remote(udp::UDPC_COMMAND_CREATE_PORT, udp_);
    std::int64_t status = udp::UDPC_IND_NONE;
    if (auto* m = op_kp_module(); m != nullptr && m->installed_ici())
        status = ici_int(*m->installed_ici(), "status", udp::UDPC_IND_NONE);
    (void)op_ici_install(std::nullopt);
    if (!forced || status != udp::UDPC_IND_SUCCESS) {
        (void)op_sim_error(process::SimErrorKind::Recover, "quic: CREATE_PORT refused for port", std::to_string(port_));
        return false;
    }
    // The endpoint's crypto stream: one draw from this process's own stream, which the kernel
    // derives from (seed, node, module, process) and nothing else.
    const std::uint64_t seed = random_seed_ >= 0 ? static_cast<std::uint64_t>(random_seed_) : rng().next_u64();
    ep_ = std::make_unique<detail::Endpoint>(*events_, seed, cc_, alpn_, now_us());
    if (!ep_->valid()) {
        ep_.reset();
        (void)op_sim_error(process::SimErrorKind::Recover, "quic: picoquic refused the endpoint (congestion control?)",
                           cc_);
        return false;
    }
    return true;
}

void QuicProcess::event_exit() {
    const IntrptType type = op_intrpt_type().value_or(IntrptType::Invalid);
    if (type == IntrptType::Self) {
        const int code = op_intrpt_code().value_or(0);
        if (code == kCodeSetup) {
            if (!setup() && ++setup_tries_ < kSetupTries)
                (void)op_intrpt_schedule_self(op_sim_time().value_or(SimTime{}), kCodeSetup);
            return;
        }
        if (code == kCodeWake) {
            wake_ = {};
            wake_at_ = SimTime::max();
            drain();
        }
        return;
    }
    if (type == IntrptType::Remote) {
        on_command(op_intrpt_code().value_or(0));
        return;
    }
    if (type == IntrptType::Stream) {
        const int strm = op_intrpt_strm().value_or(-1);
        const auto& ins = op_kp_module()->in_streams();
        if (strm >= 0 && static_cast<std::size_t>(strm) < ins.size() && ins[static_cast<std::size_t>(strm)].src_module == udp_ &&
            udp_ != process::kInvalidObjId)
            on_datagram(strm);
        else
            on_app_data(strm);
    }
}

QuicProcess::Conn* QuicProcess::conn(std::int32_t id) {
    if (id <= 0 || static_cast<std::size_t>(id) > conns_.size()) return nullptr;
    return conns_[static_cast<std::size_t>(id - 1)].get();
}

void QuicProcess::on_command(int code) {
    auto ici = op_intrpt_ici_mut();
    packet::Ici* in = ici ? *ici : nullptr;
    const ObjId app = op_intrpt_source().value_or(process::kInvalidObjId);
    const auto reply = [&](std::int64_t status, std::int32_t id, std::string err) {
        if (in == nullptr) return;
        (void)op_ici_attr_set_int64(*in, "status", status);
        (void)op_ici_attr_set_int64(*in, "conn_id", id);
        if (!err.empty()) (void)op_ici_attr_set_str(*in, "error", std::move(err));
    };
    if (!ep_ && !setup()) {
        reply(QUICC_STATUS_REFUSED, 0, "quic endpoint not set up (no udp module, or the port is taken)");
        return;
    }
    switch (code) {
    case QUICC_CMD_OPEN: {
        // Refused by name: what this embedding does not support (sim/docs/quic.md).
        const std::pair<std::string_view, std::string_view> asks[] = {{"zero_rtt", kRefuse0Rtt},
                                                                      {"migration", kRefuseMigration},
                                                                      {"multipath", kRefuseMultipath},
                                                                      {"datagrams", kRefuseDatagrams}};
        for (const auto& [field, what] : asks)
            if (in != nullptr && ici_int(*in, field, 0) != 0) {
                (void)refuse(what);
                reply(QUICC_STATUS_REFUSED, 0, std::string("refused: ") + std::string(what));
                return;
            }
        if (refuse_all_) {
            (void)refuse(refuse_what_);
            reply(QUICC_STATUS_REFUSED, 0, "refused: the module's attributes ask for " + refuse_what_);
            return;
        }
        const std::uint32_t ip = in != nullptr ? ip_parse(ici_str(*in, "rem_addr")) : 0;
        const auto port = static_cast<std::uint16_t>(in != nullptr ? ici_int(*in, "rem_port", 0) : 0);
        const std::int32_t id = ip != 0 && port != 0 ? ep_->connect(ip, port, now_us()) : detail::kNoConn;
        if (id == detail::kNoConn) {
            reply(QUICC_STATUS_REFUSED, 0, "picoquic refused the connection");
            return;
        }
        auto c = std::make_unique<Conn>();
        c->id = id;
        c->client = true;
        c->app = app;
        c->indications = in == nullptr || ici_int(*in, "indications", 1) != 0;
        c->peer_ip = ip;
        c->peer_port = port;
        c->send_stream = 0;  // the client's first bidirectional stream
        if (conns_.size() < static_cast<std::size_t>(id)) conns_.resize(static_cast<std::size_t>(id));
        conns_[static_cast<std::size_t>(id - 1)] = std::move(c);
        reply(QUICC_STATUS_OK, id, "");
        arm_now();  // the Initial goes out now
        return;
    }
    case QUICC_CMD_LISTEN:
        listener_ = app;
        listener_indications_ = in == nullptr || ici_int(*in, "indications", 1) != 0;
        reply(QUICC_STATUS_OK, 0, "");
        return;
    case QUICC_CMD_CLOSE:
    case QUICC_CMD_ABORT: {
        const auto id = static_cast<std::int32_t>(in != nullptr ? ici_int(*in, "conn_id", 0) : 0);
        Conn* c = conn(id);
        if (c == nullptr || c->closed) {
            reply(QUICC_STATUS_REFUSED, id, "no such open connection");
            return;
        }
        ep_->close(id, code == QUICC_CMD_ABORT ? 1 : 0, now_us());
        reply(QUICC_STATUS_OK, id, "");
        arm_now();
        return;
    }
    default:
        reply(QUICC_STATUS_REFUSED, 0, "unknown quic command");
        return;
    }
}

void QuicProcess::on_app_data(int strm) {
    auto pk = op_pk_get(strm);
    if (!pk) return;
    const packet::Ici* in = op_intrpt_ici().value_or(nullptr);
    const auto id = static_cast<std::int32_t>(in != nullptr ? ici_int(*in, "conn_id", 0) : 0);
    Conn* c = conn(id);
    if (c == nullptr || c->closed || !ep_) {
        (void)op_pk_destroy(*pk);
        return;
    }
    const std::uint64_t bytes = std::max<std::uint64_t>((pk->size_bits() + 7) / 8, kMessageHeaderBytes);
    const std::uint64_t key = (static_cast<std::uint64_t>(own_mod_) << 32) | (++msg_counter_ & 0xffffffffu);
    MessageBoard::Entry e;
    e.pk = std::move(*pk);
    if (in != nullptr) {
        e.src_port = static_cast<std::int32_t>(ici_int(*in, "app src port", -1));
        e.dest_port = static_cast<std::int32_t>(ici_int(*in, "app dest port", -1));
    }
    message_board(*op_kp_network()).put(key, std::move(e));
    c->sendq.push_back({bytes, key, 0});
    c->queued += bytes;
    ep_->mark_active(id, c->send_stream, now_us());
    arm_now();
}

void QuicProcess::on_datagram(int strm) {
    auto pk = op_pk_get(strm);
    if (!pk) return;
    const packet::Ici* in = op_intrpt_ici().value_or(nullptr);
    std::uint32_t from_ip = 0;
    std::uint16_t from_port = 0;
    if (in != nullptr) {
        from_ip = ip_parse(ici_str(*in, "rem_addr"));
        from_port = static_cast<std::uint16_t>(ici_int(*in, "rem_port", 0));
    }
    auto v = op_pk_nfd_get(*pk, "bytes");
    (void)op_pk_destroy(*pk);
    if (!v || !ep_) return;
    const auto* b = std::get_if<packet::Bytes>(&*v);
    if (b == nullptr || b->empty()) return;
    ++dgrams_received_;
    ep_->incoming(reinterpret_cast<const std::uint8_t*>(b->data()), b->size(), from_ip, from_port, own_ip_,
                  static_cast<std::uint16_t>(port_), now_us());
    drain();
}

void QuicProcess::drain() {
    if (!ep_) return;
    const std::uint64_t t = now_us();
    bool sent = false;
    detail::OutDatagram d;
    while (ep_->prepare(t, d)) {
        auto pk = op_pk_create_fmt(kDgramFormat);
        if (!pk) break;
        packet::Bytes bytes(d.bytes.size());
        std::memcpy(bytes.data(), d.bytes.data(), d.bytes.size());
        (void)op_pk_nfd_set(*pk, "bytes", packet::Value{std::move(bytes)});
        fnv(wire_digest_, &t, sizeof(t));
        const std::uint64_t n = d.bytes.size();
        fnv(wire_digest_, &n, sizeof(n));
        fnv(wire_digest_, d.bytes.data(), d.bytes.size());
        if (!udp_ici_) {
            auto created = udp::formats::create_ici(udp::formats::udp_command_inet_name);
            if (!created) break;
            udp_ici_ = std::move(*created);
            (void)op_ici_attr_set_int64(*udp_ici_, "inet_support", 1);
        }
        (void)op_ici_attr_set_str(*udp_ici_, "rem_addr", ip_text(d.peer_ip));
        (void)op_ici_attr_set_str(*udp_ici_, "src_addr", own_ip_ != 0 ? ip_text(own_ip_) : std::string{});
        (void)op_ici_attr_set_int64(*udp_ici_, "rem_port", d.peer_port);
        (void)op_ici_attr_set_int64(*udp_ici_, "local_port", port_);
        (void)op_ici_install(*udp_ici_);
        (void)op_pk_send(std::move(*pk), udp_out_);
        (void)op_ici_install(std::nullopt);
        ++dgrams_sent_;
        sent = true;
    }
    // The congestion window and RTT of the first client connection, written when they change.
    for (const auto& c : conns_)
        if (c && c->client && !c->closed) {
            const detail::PathStats ps = ep_->stats(c->id);
            if (ps.cwin != last_cwnd_) {
                last_cwnd_ = ps.cwin;
                (void)op_stat_write(cwnd_, static_cast<double>(ps.cwin));
                (void)op_stat_write(rtt_, static_cast<double>(ps.smoothed_rtt_us) / 1e6);
            }
            break;
        }
    arm(sent);
}

void QuicProcess::arm_now() {
    const SimTime now = op_sim_time().value_or(SimTime{});
    if (wake_at_ == now) return;
    (void)op_ev_cancel_if_pending(wake_);
    wake_ = {};
    wake_at_ = SimTime::max();
    if (auto h = op_intrpt_schedule_self(now, kCodeWake)) {
        wake_ = *h;
        wake_at_ = now;
    }
}

void QuicProcess::arm(bool sent_any) {
    if (!ep_) return;
    const SimTime now = op_sim_time().value_or(SimTime{});
    const std::uint64_t t = now_us();
    std::uint64_t w = ep_->next_wake(t);
    // After a drain that sent nothing, a wake-up "now" would spin: the next microsecond
    // (the same rule as the oracle, ~/netlab-oracles/picoquic/quic_dumbbell.c).
    if (w <= t && !sent_any) w = t + 1;
    SimTime at = SimTime::max();
    if (w < kNoWakeUs) at = std::max(now, SimTime::from_us(static_cast<std::int64_t>(w)));
    if (at == wake_at_) return;
    (void)op_ev_cancel_if_pending(wake_);
    wake_ = {};
    wake_at_ = SimTime::max();
    if (at != SimTime::max())
        if (auto h = op_intrpt_schedule_self(at, kCodeWake)) {
            wake_ = *h;
            wake_at_ = at;
        }
}

void QuicProcess::indicate(const Conn& c, int code, std::uint64_t error) {
    if (c.app == process::kInvalidObjId || !c.indications) return;
    auto ind = op_ici_create(kIndIci);
    if (!ind) return;
    (void)op_ici_attr_set_int64(*ind, "conn_id", c.id);
    (void)op_ici_attr_set_str(*ind, "rem_addr", ip_text(c.peer_ip));
    (void)op_ici_attr_set_int64(*ind, "rem_port", c.peer_port);
    (void)op_ici_attr_set_int64(*ind, "local_port", port_);
    (void)op_ici_attr_set_int64(*ind, "error", static_cast<std::int64_t>(error));
    (void)op_ici_install(*ind);
    (void)op_intrpt_schedule_remote(op_sim_time().value_or(SimTime{}), code, c.app);
    (void)op_ici_install(std::nullopt);
}

// ---- picoquic's events -------------------------------------------------------------------------

void QuicProcess::ev_new_connection(std::int32_t id) {
    if (dying_) return;
    auto c = std::make_unique<Conn>();
    c->id = id;
    c->client = false;
    c->app = listener_;
    c->indications = listener_indications_;
    c->send_stream = 1;  // the server's first bidirectional stream
    (void)ep_->peer(id, c->peer_ip, c->peer_port);
    if (conns_.size() < static_cast<std::size_t>(id)) conns_.resize(static_cast<std::size_t>(id));
    conns_[static_cast<std::size_t>(id - 1)] = std::move(c);
}

void QuicProcess::ev_ready(std::int32_t id) {
    if (dying_) return;
    Conn* c = conn(id);
    if (c == nullptr) return;
    c->ready = true;
    if (c->peer_ip == 0) (void)ep_->peer(id, c->peer_ip, c->peer_port);
    indicate(*c, c->client ? QUICC_IND_ESTABLISHED : QUICC_IND_OPEN, 0);
}

void QuicProcess::ev_stream_data(std::int32_t id, std::uint64_t, const std::uint8_t* bytes, std::size_t len, bool) {
    if (dying_) return;
    Conn* c = conn(id);
    if (c == nullptr || len == 0) return;
    c->bytes_received += len;
    (void)op_stat_write(rx_bytes_, static_cast<double>(len));
    std::size_t i = 0;
    while (i < len) {
        if (c->hdr_have < kMessageHeaderBytes) {
            const std::size_t n = std::min(kMessageHeaderBytes - c->hdr_have, len - i);
            std::memcpy(c->hdr.data() + c->hdr_have, bytes + i, n);
            c->hdr_have += n;
            i += n;
            if (c->hdr_have < kMessageHeaderBytes) break;
            const std::uint64_t total = get_u64(c->hdr.data());
            c->key = get_u64(c->hdr.data() + 8);
            c->remaining = total > kMessageHeaderBytes ? total - kMessageHeaderBytes : 0;
        }
        const std::uint64_t n = std::min<std::uint64_t>(c->remaining, len - i);
        c->remaining -= n;
        i += static_cast<std::size_t>(n);
        if (c->remaining == 0) {
            c->hdr_have = 0;
            auto e = message_board(*op_kp_network()).take(c->key);
            const int strm = out_stream_to(c->app);
            if (!e || strm < 0) continue;
            auto ind = op_ici_create(kIndIci);
            if (!ind) continue;
            (void)op_ici_attr_set_int64(*ind, "conn_id", c->id);
            (void)op_ici_attr_set_str(*ind, "rem_addr", ip_text(c->peer_ip));
            (void)op_ici_attr_set_int64(*ind, "rem_port", c->peer_port);
            (void)op_ici_attr_set_int64(*ind, "local_port", port_);
            (void)op_ici_attr_set_int64(*ind, "app src port", e->src_port);
            (void)op_ici_attr_set_int64(*ind, "app dest port", e->dest_port);
            (void)op_ici_install(*ind);
            (void)op_pk_send(std::move(e->pk), strm);
            (void)op_ici_install(std::nullopt);
            ++c->messages_delivered;
        }
    }
}

void QuicProcess::ev_closed(std::int32_t id, std::uint64_t error) {
    if (dying_) return;
    Conn* c = conn(id);
    if (c == nullptr || c->closed) return;
    c->closed = true;
    c->close_error = error;
    indicate(*c, QUICC_IND_CLOSED, error);
}

std::size_t QuicProcess::ev_send_available(std::int32_t id, std::uint64_t, std::size_t max, bool& more) {
    Conn* c = dying_ ? nullptr : conn(id);
    if (c == nullptr) {
        more = false;
        return 0;
    }
    const std::uint64_t n = std::min<std::uint64_t>(max, c->queued);
    more = c->queued > n;
    return static_cast<std::size_t>(n);
}

void QuicProcess::ev_send_fill(std::int32_t id, std::uint64_t, std::uint8_t* buf, std::size_t n) {
    Conn* c = dying_ ? nullptr : conn(id);
    if (c == nullptr) {
        std::memset(buf, 0, n);
        return;
    }
    std::memset(buf, 0, n);
    std::size_t off = 0;
    while (off < n && !c->sendq.empty()) {
        Conn::OutMsg& m = c->sendq.front();
        if (m.done < kMessageHeaderBytes) {
            std::array<std::uint8_t, kMessageHeaderBytes> h{};
            put_u64(h.data(), m.len);
            put_u64(h.data() + 8, m.key);
            const std::size_t k = std::min<std::size_t>(kMessageHeaderBytes - m.done, n - off);
            std::memcpy(buf + off, h.data() + m.done, k);
            m.done += k;
            off += k;
            continue;
        }
        const std::uint64_t k = std::min<std::uint64_t>(m.len - m.done, n - off);
        m.done += k;
        off += static_cast<std::size_t>(k);
        if (m.done == m.len) c->sendq.pop_front();
    }
    c->queued -= n;
    c->bytes_sent += n;
    (void)op_stat_write(tx_bytes_, static_cast<double>(n));
}

std::vector<ConnInfo> QuicProcess::connections() const {
    std::vector<ConnInfo> out;
    for (const auto& c : conns_) {
        if (!c) continue;
        ConnInfo i;
        i.id = c->id;
        i.client = c->client;
        i.ready = c->ready;
        i.closed = c->closed;
        i.close_error = c->close_error;
        i.peer_ip = c->peer_ip;
        i.peer_port = c->peer_port;
        i.bytes_sent = c->bytes_sent;
        i.bytes_received = c->bytes_received;
        i.messages_delivered = c->messages_delivered;
        if (ep_) {
            const detail::PathStats ps = ep_->stats(c->id);
            i.cwin = ps.cwin;
            i.smoothed_rtt_us = ps.smoothed_rtt_us;
            i.rtt_min_us = ps.rtt_min_us;
            i.packets_sent = ps.packets_sent;
            i.packets_received = ps.packets_received;
            i.retransmissions = ps.retransmissions;
            i.spurious = ps.spurious;
            i.losses_found = ps.losses_found;
            i.bytes_lost = ps.bytes_lost;
        }
        out.push_back(i);
    }
    return out;
}

}  // namespace netlab::quic
