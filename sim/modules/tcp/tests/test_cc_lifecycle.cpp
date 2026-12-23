// The congestion-control lifecycle of a connection: an algorithm behind the hook is initialised
// once, before any other hook runs, on every path out of the handshake - not only SYN_SENT ->
// ESTAB and SYN_RCVD -> ESTAB - and nothing the handshake did to the window survives into it.
// Four defects an independent review of conn.cpp found (sim/docs/tcp.md, "Congestion control
// lifecycle"); each case below failed before the fix.
#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <vector>

#include "netlab/tcp/cc.hpp"
#include "test_helpers.hpp"

using namespace netlab;
using namespace netlab::tcp;
using namespace netlab::tcp::testing;
using namespace netlab::process;

namespace {

struct Call {
    std::string what;
    SimTime now{};
    std::uint32_t cwnd = 0, ssthresh = 0;
    cc::CaState ca = cc::CaState::open;
    bool ecn_ok = false;
};

struct Log {
    std::vector<Call> calls;
    std::size_t count(const std::string& what) const {
        std::size_t n = 0;
        for (const Call& c : calls) n += c.what == what;
        return n;
    }
    // Every call before the first `init`, by name.
    std::vector<std::string> before_init() const {
        std::vector<std::string> out;
        for (const Call& c : calls) {
            if (c.what == "init") break;
            out.push_back(c.what);
        }
        return out;
    }
    const Call* first(const std::string& what) const {
        for (const Call& c : calls)
            if (c.what == what) return &c;
        return nullptr;
    }
};

// Forwards every call to the real algorithm and records which hook ran with which window.
class Recorder final : public cc::CongestionOps {
public:
    Recorder(std::unique_ptr<cc::CongestionOps> in, std::shared_ptr<Log> log) : in_(std::move(in)), log_(std::move(log)) {}
    cc::Algorithm id() const override { return in_->id(); }
    std::string_view name() const override { return in_->name(); }
    void init(cc::Sock& sk) override {
        note("init", sk);
        in_->init(sk);
    }
    std::uint32_t ssthresh(cc::Sock& sk, std::uint32_t f) override {
        note("ssthresh", sk);
        return in_->ssthresh(sk, f);
    }
    void cong_avoid(cc::Sock& sk, std::uint32_t a) override {
        note("cong_avoid", sk);
        in_->cong_avoid(sk, a);
    }
    std::uint32_t cwnd_on_ece(const cc::Sock& sk, std::uint32_t t) const override {
        note("cwnd_on_ece", sk);
        return in_->cwnd_on_ece(sk, t);
    }
    void set_state(cc::Sock& sk, cc::CaState s) override {
        note("set_state", sk);
        in_->set_state(sk, s);
    }
    void cwnd_event(cc::Sock& sk, cc::CaEvent e) override {
        static const char* names[] = {"ev_tx_start", "ev_cwnd_restart", "ev_complete_cwr",
                                      "ev_loss",     "ev_ecn_no_ce",    "ev_ecn_is_ce"};
        note(names[static_cast<int>(e)], sk);
        in_->cwnd_event(sk, e);
    }
    void in_ack_event(cc::Sock& sk, bool ece) override {
        note("in_ack_event", sk);
        in_->in_ack_event(sk, ece);
    }
    void pkts_acked(cc::Sock& sk, const cc::AckSample& a) override {
        note("pkts_acked", sk);
        in_->pkts_acked(sk, a);
    }
    bool wants_rtt_samples() const override { return in_->wants_rtt_samples(); }
    bool needs_ecn() const override { return in_->needs_ecn(); }
    bool has_cong_control() const override { return in_->has_cong_control(); }
    void cong_control(cc::Sock& sk, const cc::RateSample& rs) override {
        note("cong_control", sk);
        in_->cong_control(sk, rs);
    }
    bool needs_pacing() const override { return in_->needs_pacing(); }

private:
    void note(const char* what, const cc::Sock& sk) const {
        log_->calls.push_back(Call{what, sk.now, sk.cwnd, sk.ssthresh, sk.ca_state, sk.ecn_ok});
    }
    std::unique_ptr<cc::CongestionOps> in_;
    std::shared_ptr<Log> log_;
};

// Installs the recorder for the scenarios run while it lives. Connections are recorded in the
// order they create their algorithm: the server's listening connection (LISTEN at 1 ms) first,
// then the client's.
struct Recording {
    std::vector<std::shared_ptr<Log>> logs;
    Recording() {
        cc::set_ops_wrapper_for_test([this](std::unique_ptr<cc::CongestionOps> ops) -> std::unique_ptr<cc::CongestionOps> {
            logs.push_back(std::make_shared<Log>());
            return std::make_unique<Recorder>(std::move(ops), logs.back());
        });
    }
    ~Recording() { cc::set_ops_wrapper_for_test({}); }
    Recording(const Recording&) = delete;
    Recording& operator=(const Recording&) = delete;
    const Log& server() const { return *logs.at(0); }
    const Log& client() const { return *logs.at(1); }
};

ScenarioOpts base(const std::string& alg, bool ecn) {
    ScenarioOpts o;
    o.delay = ms(50);
    o.server_actions = {{ms(1), AppAction::Kind::listen}};
    for (auto* attrs : {&o.client_attrs, &o.server_attrs}) {
        attrs->push_back({"TCP Parameters.Maximum Segment Size", AttrValue{std::int64_t{1000}}});
        attrs->push_back({"TCP Parameters.Congestion Control Algorithm", AttrValue{alg}});
        attrs->push_back({"TCP Parameters.ECN Capability", AttrValue{std::string(ecn ? "Enabled" : "Disabled")}});
    }
    return o;
}

bool is_syn(const SegFields& f) { return (f.flags & flag::syn) != 0; }
bool is_syn_ack(const SegFields& f) { return (f.flags & (flag::syn | flag::ack)) == (flag::syn | flag::ack); }

// Bytes the named endpoint's application received ("client" or "server").
std::uint64_t rx_of(const Scenario& s, const std::string& who) {
    std::uint64_t n = 0;
    for (const AppEvent& e : events_of(s, "data"))
        if (e.module.find(who) != std::string::npos) n += e.bytes;
    return n;
}

std::string calls_text(const std::vector<std::string>& v) {
    std::string s;
    for (const std::string& c : v) s += c + " ";
    return s;
}

}  // namespace

TEST_CASE("CC lifecycle 1: SYN_RCVD -> FINWAIT1 (tr_8) initialises the algorithm") {
    // The server closes while in SYN_RCVD (tr_8, RSND_SYN_FIN) and its first SYN-ACK is lost,
    // so it never passes through ESTAB. With 5000 bytes queued before the close it sends them
    // from FINWAIT1; with nothing queued it only receives, and the client sends 5000 bytes from
    // CLOSE_WAIT.
    for (const bool server_sends : {true, false}) {
        for (const std::string alg : {"CUBIC", "DCTCP"}) {
            INFO(alg << (server_sends ? ", the server sends from FINWAIT1" : ", the client sends from CLOSE_WAIT"));
            Recording rec;
            ScenarioOpts o = base(alg, true);
            o.client_actions = {{ms(10), AppAction::Kind::open}};
            o.server_actions = {{ms(1), AppAction::Kind::listen}, {ms(100), AppAction::Kind::close}};
            if (server_sends)
                o.server_actions.insert(o.server_actions.begin() + 1, AppAction{ms(90), AppAction::Kind::send, 1000, 0, 5});
            else
                o.client_actions.push_back({ms(400), AppAction::Kind::send, 1000, 0, 5});
            auto s = make_scenario(o);
            auto dropped = std::make_shared<int>(0);
            const ObjId server_ip = s->server_ip;
            s->b->ip()->drop = [server_ip, dropped](ObjId from, const SegFields& f) {
                return from == server_ip && is_syn_ack(f) && (*dropped)++ == 0;
            };
            REQUIRE(s->b->run(sec(30)));
            CHECK(s->b->net().errors().empty());
            CHECK(rx_of(*s, server_sends ? "client" : "server") == 5000);
            // The path: this TCP never puts its FIN on a SYN-ACK - `arc_rsnd_syn_fin` sends it as
            // a segment of its own right behind the resent SYN-ACK - so the client goes through
            // ESTAB to CLOSE_WAIT (tr_19). SYN_SENT -> CLOSE_WAIT (tr_16, a SYN+ACK+FIN) needs a
            // peer that does; `close_wait_enter` starts the algorithm for it all the same.
            int syn_fin = 0;
            for (const SegRecord& r : segs_from(*s, false))
                if (!r.dropped && (r.flags & flag::syn) != 0) syn_fin += (r.flags & flag::fin) != 0;
            CHECK(syn_fin == 0);
            for (const Log* l : {&rec.server(), &rec.client()}) {
                INFO((l == &rec.server() ? "server" : "client") << ": before init: " << calls_text(l->before_init()));
                CHECK(l->count("init") == 1);
                CHECK(l->before_init().empty());
                REQUIRE(l->first("init"));
                CHECK(l->first("init")->ecn_ok);
            }
        }
    }
}

TEST_CASE("CC lifecycle 1: SYN_RCVD -> CLOSE_WAIT (tr_11) initialises the algorithm") {
    // The client's pure ACK of the SYN-ACK is lost and the client closes 10 ms after it is
    // established, so the next segment the server sees carries both the ACK of its SYN and the
    // client's FIN: the server leaves SYN_RCVD on RCV_FIN_ACK_OF_SYN straight for CLOSE_WAIT, and
    // sends 5000 bytes from there. (tr_10, a FIN without the ACK of the SYN, needs a peer that
    // sends a FIN without ACK, which this TCP never does; close_wait_enter initialises for it all
    // the same.)
    for (const std::string alg : {"CUBIC", "DCTCP"}) {
        INFO(alg);
        Recording rec;
        ScenarioOpts o = base(alg, true);
        o.client_actions = {{ms(10), AppAction::Kind::open}, {ms(120), AppAction::Kind::close}};
        o.server_actions = {{ms(1), AppAction::Kind::listen}, {ms(300), AppAction::Kind::send, 1000, 0, 5}};
        auto s = make_scenario(o);
        auto dropped = std::make_shared<int>(0);
        const ObjId client_ip = s->client_ip;
        s->b->ip()->drop = [client_ip, dropped](ObjId from, const SegFields& f) {
            const bool pure_ack = (f.flags & (flag::syn | flag::fin)) == 0 && f.data_len == 0;
            return from == client_ip && pure_ack && (*dropped)++ == 0;
        };
        REQUIRE(s->b->run(sec(30)));
        CHECK(s->b->net().errors().empty());
        CHECK(rx_of(*s, "client") == 5000);
        // The path: the first client segment after the SYN that reached the server carried the
        // ACK of its SYN and the FIN (tr_11).
        const std::vector<SegRecord> client_segs = segs_from(*s, true);
        const SegRecord* first = nullptr;
        for (const SegRecord& r : client_segs)
            if (!r.dropped && (r.flags & flag::syn) == 0) {
                first = &r;
                break;
            }
        REQUIRE(first);
        CHECK((first->flags & (flag::fin | flag::ack)) == (flag::fin | flag::ack));
        const Log& l = rec.server();
        INFO("server: before init: " << calls_text(l.before_init()));
        CHECK(l.count("init") == 1);
        CHECK(l.before_init().empty());
        REQUIRE(l.first("init"));
        CHECK(l.first("init")->ecn_ok);
    }
}

TEST_CASE("CC lifecycle 2: the ECE of an ECN-setup SYN-ACK is negotiation, not congestion, behind the hook") {
    // RFC 3168 section 6.1.1: a SYN-ACK with ECE set is an ECN-setup SYN-ACK. Linux ignores ECE
    // on any SYN (`tcp_ecn_rcv_ecn_echo`: `th->ece && !th->syn`). The reference reacts to it
    // (finding T1, kept for the reference algorithm by the T1 test in test_cc.cpp).
    for (const std::string alg : {"CUBIC", "DCTCP"}) {
        INFO(alg);
        Recording rec;
        ScenarioOpts o = base(alg, true);
        o.client_actions = {{ms(10), AppAction::Kind::open}, {ms(300), AppAction::Kind::send, 1000, 0, 20}};
        auto s = make_scenario(o);
        REQUIRE(s->b->run(sec(30)));
        CHECK(s->b->net().errors().empty());
        CHECK(s->rx_bytes.load() == 20000);
        const Log& l = rec.client();
        INFO("client: before init: " << calls_text(l.before_init()));
        CHECK(l.before_init().empty());
        REQUIRE(l.first("init"));
        CHECK(l.first("init")->ecn_ok);
        CHECK(l.first("init")->ca == cc::CaState::open);
        CHECK(l.first("init")->cwnd == 2000);  // Slow-Start Initial Count default: 2 MSS
        CHECK(l.count("cwnd_on_ece") == 0);
        CHECK(l.count("set_state") == 0);
        auto data = data_segs_from(*s, true);
        REQUIRE(!data.empty());
        CHECK((data[0].flags & flag::cwr) == 0);
    }
}

TEST_CASE("CC lifecycle 3: a lost SYN or SYN-ACK leaves no loss state in the established connection") {
    // Linux `tcp_init_transfer`: the window starts at the initial window (one segment only after
    // more than one handshake retransmission), the state is Open, and a later timeout runs the
    // algorithm's loss reaction. Client side: the first SYN is lost. Server side: the first
    // SYN-ACK is lost. Each side sends one segment, which is lost, so it times out.
    for (const bool server_side : {false, true}) {
        for (const std::string alg : {"CUBIC", "DCTCP"}) {
            INFO(alg << (server_side ? " server" : " client"));
            Recording rec;
            ScenarioOpts o = base(alg, false);
            o.client_actions = {{ms(10), AppAction::Kind::open}};
            if (server_side)
                o.server_actions.push_back({ms(5000), AppAction::Kind::send, 1000, 0, 1});
            else
                o.client_actions.push_back({ms(5000), AppAction::Kind::send, 1000, 0, 1});
            auto s = make_scenario(o);
            auto handshake = std::make_shared<int>(0);
            auto data = std::make_shared<int>(0);
            const ObjId ip = server_side ? s->server_ip : s->client_ip;
            s->b->ip()->drop = [ip, server_side, handshake, data](ObjId from, const SegFields& f) {
                if (from != ip) return false;
                if (server_side ? is_syn_ack(f) : (is_syn(f) && (f.flags & flag::ack) == 0))
                    return (*handshake)++ == 0;
                return !is_syn(f) && f.data_len > 0 && (*data)++ == 0;
            };
            REQUIRE(s->b->run(sec(60)));
            CHECK(s->b->net().errors().empty());
            CHECK(rx_of(*s, server_side ? "client" : "server") == 1000);
            const Log& l = server_side ? rec.server() : rec.client();
            const Call* init = l.first("init");
            REQUIRE(init);
            CHECK(init->ca == cc::CaState::open);
            CHECK(init->cwnd == 2000);
            // The data segment's timeout: Linux `tcp_enter_loss` asks for ssthresh and raises
            // CA_EVENT_LOSS, which it skips only when already in Loss.
            bool loss_after_init = false;
            bool seen_init = false;
            for (const Call& c : l.calls) {
                seen_init = seen_init || c.what == "init";
                if (seen_init && c.what == "ev_loss") loss_after_init = true;
            }
            CHECK(loss_after_init);
        }
    }
}

TEST_CASE("CC lifecycle 4: DCTCP's receiver keeps the CE state of data that arrives in SYN_RCVD") {
    // The client queues its data before the handshake completes, so the first data segment
    // carries the ACK of the SYN-ACK and reaches the server in SYN_RCVD; it is CE-marked, the
    // second is not. RFC 8257 section 3.2: the ACK of the marked segment carries ECE and the
    // 1 -> 0 transition on the second is acknowledged at once, without ECE.
    Recording rec;
    ScenarioOpts o = base("DCTCP", true);
    o.client_actions = {{ms(10), AppAction::Kind::open}, {ms(20), AppAction::Kind::send, 1000, 0, 4}};
    o.client_attrs.push_back({"TCP Parameters.Slow-Start Initial Count", AttrValue{std::int64_t{4}}});
    o.server_attrs.push_back({"TCP Parameters.Maximum ACK Segments", AttrValue{std::int64_t{2}}});
    o.server_attrs.push_back({"TCP Parameters.Maximum ACK Delay", AttrValue{0.2}});
    auto s = make_scenario(o);
    auto counter = std::make_shared<int>(0);
    const ObjId client_ip = s->client_ip;
    s->b->ip()->mark_ce = [client_ip, counter](ObjId from, const SegFields& f) {
        if (from != client_ip || f.data_len == 0 || is_syn(f)) return false;
        return (*counter)++ == 0;
    };
    REQUIRE(s->b->run(sec(30)));
    CHECK(s->b->net().errors().empty());
    CHECK(s->rx_bytes.load() == 4000);
    auto data = data_segs_from(*s, true);
    REQUIRE(data.size() >= 2);
    const Seq end1 = data[0].seq + data[0].data_len, end2 = data[1].seq + data[1].data_len;
    std::vector<SegRecord> acks;
    for (const SegRecord& r : pure_acks_from(*s, false))
        if ((r.flags & flag::syn) == 0) acks.push_back(r);
    REQUIRE(acks.size() >= 2);
    CHECK(acks[0].ack == end1);
    CHECK((acks[0].flags & flag::ece) != 0);
    CHECK(acks[1].ack == end2);
    CHECK((acks[1].flags & flag::ece) == 0);
    CHECK(acks[1].time == data[1].time + o.delay);  // at once, not after the 200 ms delay
    const Log& l = rec.server();
    INFO("server: before init: " << calls_text(l.before_init()));
    CHECK(l.before_init().empty());
}
