#include "netlab/tcp/conn.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

#include "netlab/process/kp.hpp"
#include "netlab/tcp/api.hpp"
#include "statw.hpp"

namespace netlab::tcp {

using namespace netlab::process;
using namespace netlab::process::kp;
using detail::stat_write;
using detail::stat_write_rate;

namespace {

std::int64_t ceil_div(std::int64_t a, std::int64_t b) {
    if (b <= 0) return a;
    return a >= 0 ? (a + b - 1) / b : -((-a) / b);
}
std::int64_t floor_div(std::int64_t a, std::int64_t b) {
    if (b <= 0) return a;
    return a >= 0 ? a / b : -(((-a) + b - 1) / b);
}

}  // namespace

// ---- FSM table ---------------------------------------------------------------------------------

const FsmDef& TcpConn::table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "tcp_conn_v3";
        d.initial = "init";
        d.states = {
            {"init", true, "conn_init", "", "parent memory, variables, buffers, ISS"},
            {"LISTEN", false, "listen_enter", "state_exit", ""},
            {"SYN_RCVD", false, "syn_rcvd_enter", "state_exit", ""},
            {"SYN_SENT", false, "syn_sent_enter", "state_exit", ""},
            {"ESTAB", false, "estab_enter", "state_exit", ""},
            {"FINWAIT1", false, "finwait1_enter", "state_exit", ""},
            {"FINWAIT2", false, "finwait2_enter", "state_exit", ""},
            {"TIME_WAIT", false, "time_wait_enter", "state_exit", ""},
            {"CLOSING", false, "closing_enter", "state_exit", ""},
            {"CLOSE_WAIT", false, "close_wait_enter", "state_exit", ""},
            {"LAST_ACK", false, "last_ack_enter", "state_exit", ""},
            {"CLOSED", false, "closed_enter", "state_exit", ""},
        };
        // Declaration order is evaluation order; the default arc is always consulted last.
        d.transitions = {
            {"init", "LISTEN", "OPEN_PASSIVE", "", "tr_0"},
            {"init", "SYN_SENT", "OPEN_ACTIVE", "SEND_SYN", "tr_1"},
            {"LISTEN", "SYN_RCVD", "RCV_SYN", "SEND_SYN_ACK", "tr_2"},
            {"LISTEN", "SYN_SENT", "SEND", "SEND_SYN", "tr_3"},
            {"LISTEN", "CLOSED", "CLOSE", "", "tr_4"},
            {"LISTEN", "SYN_SENT", "OPEN_ACTIVE", "SEND_SYN", "tr_5"},
            {"LISTEN", "LISTEN", "default", "", "tr_6"},
            {"SYN_RCVD", "ESTAB", "RCV_ACK_OF_SYN", "SEND_ACK", "tr_7"},
            {"SYN_RCVD", "FINWAIT1", "CLOSE", "RSND_SYN_FIN", "tr_8"},
            {"SYN_RCVD", "LISTEN", "PASSIVE_RESET", "", "tr_9"},
            {"SYN_RCVD", "CLOSE_WAIT", "RCV_FIN", "RSND_SYN_ACK", "tr_10"},
            {"SYN_RCVD", "CLOSE_WAIT", "RCV_FIN_ACK_OF_SYN", "SEND_ACK", "tr_11"},
            {"SYN_RCVD", "SYN_RCVD", "default", "", "tr_12"},
            {"SYN_SENT", "SYN_RCVD", "RCV_SYN", "RSND_SYN_ACK", "tr_13"},
            {"SYN_SENT", "ESTAB", "RCV_SYN_ACK", "SEND_ACK", "tr_14"},
            {"SYN_SENT", "CLOSED", "CLOSE", "", "tr_15"},
            {"SYN_SENT", "CLOSE_WAIT", "RCV_FIN_ACK_OF_SYN", "SEND_ACK", "tr_16"},
            {"SYN_SENT", "SYN_SENT", "default", "", "tr_17"},
            {"ESTAB", "FINWAIT1", "CLOSE", "SEND_FIN", "tr_18"},
            {"ESTAB", "CLOSE_WAIT", "RCV_FIN", "SEND_ACK", "tr_19"},
            {"ESTAB", "ESTAB", "default", "", "tr_20"},
            {"FINWAIT1", "CLOSING", "RCV_FIN", "SEND_ACK", "tr_21"},
            {"FINWAIT1", "FINWAIT2", "RCV_ACK_OF_FIN", "", "tr_22"},
            {"FINWAIT1", "TIME_WAIT", "RCV_FIN_ACK_OF_FIN", "SEND_ACK", "tr_23"},
            {"FINWAIT1", "FINWAIT1", "default", "", "tr_24"},
            {"FINWAIT2", "TIME_WAIT", "RCV_FIN", "SEND_ACK", "tr_25"},
            {"FINWAIT2", "FINWAIT2", "default", "", "tr_26"},
            {"TIME_WAIT", "CLOSED", "TIMEOUT", "", "tr_27"},
            {"TIME_WAIT", "TIME_WAIT", "default", "", "tr_28"},
            {"CLOSING", "TIME_WAIT", "RCV_ACK_OF_FIN", "", "tr_29"},
            {"CLOSING", "CLOSING", "default", "", "tr_30"},
            {"CLOSE_WAIT", "LAST_ACK", "CLOSE", "SEND_FIN", "tr_31"},
            {"CLOSE_WAIT", "CLOSE_WAIT", "default", "", "tr_32"},
            {"LAST_ACK", "CLOSED", "RCV_ACK_OF_FIN", "", "tr_33"},
            {"LAST_ACK", "LAST_ACK", "default", "", "tr_34"},
            // `CLOSED` is terminal: its enter executive destroys the process, so it declares no
            // outgoing arc (the reference model marks the transition as missing there). The table
            // therefore holds exactly the reference's 35 arcs.
        };
        d.doc = "OPNET-style TCP connection: RFC 793 state machine plus the data-transfer logic";
        return d;
    }();
    return def;
}

void TcpConn::bind(Binder& b) {
    b.exec("conn_init", &TcpConn::init_enter);
    b.exec("listen_enter", &TcpConn::listen_enter);
    b.exec("syn_rcvd_enter", &TcpConn::syn_rcvd_enter);
    b.exec("syn_sent_enter", &TcpConn::syn_sent_enter);
    b.exec("estab_enter", &TcpConn::estab_enter);
    b.exec("finwait1_enter", &TcpConn::finwait1_enter);
    b.exec("finwait2_enter", &TcpConn::finwait2_enter);
    b.exec("time_wait_enter", &TcpConn::time_wait_enter);
    b.exec("closing_enter", &TcpConn::closing_enter);
    b.exec("close_wait_enter", &TcpConn::close_wait_enter);
    b.exec("last_ack_enter", &TcpConn::last_ack_enter);
    b.exec("closed_enter", &TcpConn::closed_enter);
    b.exec("state_exit", &TcpConn::state_exit);
    b.exec("SEND_SYN", &TcpConn::arc_send_syn);
    b.exec("SEND_SYN_ACK", &TcpConn::arc_send_syn_ack);
    b.exec("RSND_SYN_ACK", &TcpConn::arc_rsnd_syn_ack);
    b.exec("SEND_ACK", &TcpConn::arc_send_ack);
    b.exec("SEND_FIN", &TcpConn::arc_send_fin);
    b.exec("RSND_SYN_FIN", &TcpConn::arc_rsnd_syn_fin);
    b.cond("OPEN_ACTIVE", &TcpConn::c_open_active);
    b.cond("OPEN_PASSIVE", &TcpConn::c_open_passive);
    b.cond("SEND", &TcpConn::c_send);
    b.cond("CLOSE", &TcpConn::c_close);
    b.cond("RCV_SYN", &TcpConn::c_rcv_syn);
    b.cond("RCV_SYN_ACK", &TcpConn::c_rcv_syn_ack);
    b.cond("RCV_ACK_OF_SYN", &TcpConn::c_rcv_ack_of_syn);
    b.cond("RCV_FIN", &TcpConn::c_rcv_fin);
    b.cond("RCV_ACK_OF_FIN", &TcpConn::c_rcv_ack_of_fin);
    b.cond("RCV_FIN_ACK_OF_FIN", &TcpConn::c_rcv_fin_ack_of_fin);
    b.cond("RCV_FIN_ACK_OF_SYN", &TcpConn::c_rcv_fin_ack_of_syn);
    b.cond("PASSIVE_RESET", &TcpConn::c_passive_reset);
    b.cond("TIMEOUT", &TcpConn::c_timeout);
}

TcpConn::~TcpConn() {
    gate_->self = nullptr;
    if (attached() && module().executing()) cancel_timers();
}

// ---- small helpers -----------------------------------------------------------------------------

SimTime TcpConn::now() const { return attached() ? module().now() : SimTime{}; }

void TcpConn::log(const std::string& text) const {
    if (!attached()) return;
    ProcessorModule& m = module();
    m.network().log_at(m, std::format("tcp_conn_v3 conn {}: {}", tcb_ ? tcb_->conn_id : -1, text));
}

void TcpConn::record_state(const char* name) {
    if (tcb_) tcb_->state_name = name;
}

std::uint32_t TcpConn::unsent_bytes() const { return seq_len(snd_end_, snd_max_); }
std::uint32_t TcpConn::unack_bytes() const { return seq_len(snd_max_, snd_una_); }
std::uint32_t TcpConn::reassembly_bytes() const { return seq_len(rcv_nxt_, rcv_buf_seq_); }

void TcpConn::drop_acknowledged() {
    while (!snd_msgs_.empty() && seq_leq(snd_msgs_.front().start + snd_msgs_.front().len, snd_una_))
        snd_msgs_.pop_front();
}

void TcpConn::write_flight() {
    const double flight = static_cast<double>(unack_bytes());
    if (cs()) stat_write(cs()->flight, flight);
}
// Finding T17. `tcp_conn_retrans_stat_write` (tcp_conn_v3.pr.c:8414-8431) writes all three
// handles, and the reference calls it from inside `tcp_una_buf_process`'s resend loop (`:4737`),
// so every segment that loop sends is counted whoever called it -- including go-back-N, which
// reaches it from `tcp_snd_data_process:4390-4404`.
void TcpConn::retrans_stat_write() {
    if (shared_) {
        stat_write(shared_->stats.retrans, 1);
        stat_write(shared_->stats.g_retrans, 1);
    }
    if (cs()) stat_write(cs()->retrans, 1);
}

void TcpConn::write_cwnd() {
    if (!cs()) return;
    stat_write(cs()->cwnd, static_cast<double>(sk_.cwnd));
    if (cs()->ssthresh.valid()) stat_write(cs()->ssthresh, static_cast<double>(sk_.ssthresh));
}

// ---- init --------------------------------------------------------------------------------------

// The initial sequence number: either the attribute or the model's 250 kHz clock.
Seq TcpConn::choose_iss() const {
    if (p_.initial_seq_num != TCPC_ISS_AUTO_COMPUTE)
        return static_cast<Seq>(static_cast<std::uint32_t>(p_.initial_seq_num));
    return static_cast<Seq>(static_cast<std::uint64_t>(std::fmod(now().seconds() * 250000.0, 4294967296.0)));
}

// Every variable that lives in the send sequence space is rebased on the ISS. They must not be
// left at 0: all of them are compared with modulo-2^32 sequence tests, so a 0 that is not a real
// sequence number reads as "about 2^31 bytes behind" for any ISS above 2^31 and makes urgent
// data, Karn's algorithm and SACK recovery fire on a connection that has sent nothing.
void TcpConn::reset_snd_seq_state(Seq iss) {
    snd_seq_valid_ = true;
    iss_ = iss;
    snd_una_ = iss;
    snd_nxt_ = snd_max_ = snd_end_ = iss + 1;
    snd_recover_ = iss;
    snd_up_ = iss;
    snd_wl2_ = iss;
    // `max_retrans_seq_` = ISS, so `rtt_seq <= max_retrans_seq` (Karn's "the timed segment was
    // retransmitted") is false for every byte of the connection until something is resent.
    max_retrans_seq_ = iss;
    recovery_end_ = iss;
    last_retran_end_ = iss;
    rtt_seq_ = iss;
    cc_high_seq_ = iss;
    sk_.cwnd_usage_seq = iss;
    sk_.max_in_flight = 0;
    sk_.is_cwnd_limited = false;
}

// The same for the receive sequence space, rebased on the IRS.
void TcpConn::reset_rcv_seq_state(Seq irs) {
    irs_ = irs;
    rcv_nxt_ = rcv_buf_seq_ = last_ack_sent_ = irs + 1;
    rcv_up_ = irs + 1;
}

void TcpConn::init_enter() {
    auto* mem = static_cast<TcpChildMem*>(parmem());
    if (!mem || !mem->tcb || !mem->shared) {
        log("missing parent memory");
        return;
    }
    tcb_ = mem->tcb;
    shared_ = mem->shared;
    p_ = shared_->params;
    gate_->self = this;
    conn_start_ = now();

    // Event of the first invocation (the manager passes it as argument memory).
    if (auto* e = static_cast<TcpEvent*>(argmem())) {
        ev_.event = e->event;
        ev_.num_pks = e->num_pks;
        ev_.flags = e->flags;
        ev_.congestion_experienced = e->congestion_experienced;
        ev_.pk = std::move(e->pk);
        e->pk.reset();
    }

    snd_mss_ = p_.mss == TCPC_MSS_AUTO_ASSIGNED ? kDefaultMss : static_cast<std::uint32_t>(p_.mss);
    max_ack_delay_ = SimTime::from_seconds(p_.max_ack_delay);
    srtt_ = p_.initial_rto / 2.0;
    rttvar_ = 0.0;
    current_rto_ = p_.initial_rto;
    recompute_buffers();
    sk_.cwnd = initial_window_;
    sk_.ssthresh = kMaxWindowUnscaled;
    flavour_ = p_.flavour(false);
    cc_ = cc::wrap_for_test(cc::make_congestion_ops(p_.cc_algorithm, p_.cc_options));
    rate_setup();
    use_data_limits_ = false;

    if (ev_.event == ev::OPEN_ACTIVE) {
        if (p_.mss == TCPC_MSS_AUTO_ASSIGNED) mss_auto_assign();
        reset_snd_seq_state(choose_iss());
        rcv_wnd_ = rcv_buff_;
    }
}

void TcpConn::recompute_buffers() {
    if (p_.recv_buffer == -1)
        rcv_buff_ = std::min<std::uint32_t>(4u * snd_mss_, kMaxWindowUnscaled);
    else
        rcv_buff_ = static_cast<std::uint32_t>(p_.recv_buffer);
    if (p_.slow_start_initial_count == -1)
        initial_window_ = std::min<std::uint32_t>(4u * snd_mss_, std::max<std::uint32_t>(2u * snd_mss_, 4380u));
    else
        initial_window_ = static_cast<std::uint32_t>(p_.slow_start_initial_count) * snd_mss_;
}

void TcpConn::mss_auto_assign() {
    // MTU of the node's first IP interface minus the IPv4 and TCP header; 1460 without one.
    std::uint32_t mtu = 1500;
    if (attached()) {
        ProcessorModule& m = module();
        if (auto v = op_ima_obj_attr_get_int32(m.node(), "first interface mtu")) mtu = static_cast<std::uint32_t>(*v);
    }
    snd_mss_ = mtu > 40 ? mtu - 40 : kDefaultMss;
    recompute_buffers();
    sk_.cwnd = initial_window_;
}

// ---- state enter executives ---------------------------------------------------------------------

void TcpConn::listen_enter() {
    record_state("LISTEN");
    passive_ = true;
    syn_rcvd_flag_ = false;
    backoff_ = 1;
    current_rto_ = p_.initial_rto;
    use_data_limits_ = false;
    if (tcb_) tcb_->ecn_status = 0;
    if (tcb_ && tcb_->local_port == TCPC_PORT_UNSPEC) {
        log("passive open without a local port");
        conn_abort(false);
        return;
    }
    if (ev_.event == ev::ABORT || ev_.event == ev::ABORT_NO_RST) {
        conn_abort(false);
        return;
    }
    if (ev_.event == ev::PASSIVE_RESET) app_notify(TCPC_IND_ABORTED);
}

void TcpConn::syn_rcvd_enter() {
    record_state("SYN_RCVD");
    if (ev_.event == ev::ABORT) {
        send_rst(snd_nxt_);
        conn_abort(false);
        return;
    }
    if (ev_.event == ev::ABORT_NO_RST) {
        conn_abort(false);
        return;
    }
}

void TcpConn::syn_sent_enter() {
    record_state("SYN_SENT");
    passive_ = false;
    if (!tcb_) return;
    if (tcb_->local_port == TCPC_PORT_UNSPEC || tcb_->rem_port == TCPC_PORT_UNSPEC || tcb_->rem_addr.is_unspecified()) {
        log("active open without a full address pair");
        conn_abort(false);
        return;
    }
    if (ev_.event == ev::ABORT || ev_.event == ev::ABORT_NO_RST) conn_abort(false);
}

void TcpConn::estab_enter() {
    record_state("ESTAB");
    cc_start();
    if (!estab_notified_) {
        app_notify(TCPC_IND_ESTAB);
        estab_notified_ = true;
    }
    conn_estab_ = true;
    if (ev_.event == ev::ABORT) {
        send_rst(snd_nxt_);
        conn_abort(false);
        return;
    }
    if (ev_.event == ev::ABORT_NO_RST) {
        conn_abort(false);
        return;
    }
    passive_ = false;
    use_data_limits_ = true;
    deliver_received_data();
    process_send_buffers();
}

void TcpConn::finwait1_enter() {
    record_state("FINWAIT1");
    cc_start();  // SYN_RCVD -> FINWAIT1 (tr_8) never passes through ESTAB
    if (!estab_notified_) {
        app_notify(TCPC_IND_ESTAB);
        estab_notified_ = true;
    }
    if (ev_.event == ev::ABORT) {
        send_rst(snd_nxt_);
        conn_abort(false);
        return;
    }
    if (ev_.event == ev::ABORT_NO_RST) {
        conn_abort(false);
        return;
    }
    deliver_received_data();
    process_send_buffers();
}

void TcpConn::finwait2_enter() {
    record_state("FINWAIT2");
    if (!estab_notified_) {
        app_notify(TCPC_IND_ESTAB);
        estab_notified_ = true;
    }
    cancel_retrans_timer();
    if (ev_.event == ev::ABORT) {
        send_rst(snd_nxt_);
        conn_abort(false);
        return;
    }
    if (ev_.event == ev::ABORT_NO_RST) {
        conn_abort(false);
        return;
    }
    deliver_received_data();
}

void TcpConn::time_wait_enter() {
    record_state("TIME_WAIT");
    cancel_retrans_timer();
    const bool aborting = ev_.event == ev::ABORT || ev_.event == ev::ABORT_NO_RST;
    if (!app_closed_notified_) {
        app_notify(aborting ? TCPC_IND_ABORTED : TCPC_IND_CLOSED);
        app_closed_notified_ = true;
    }
    if (aborting) {
        conn_abort(false);
        return;
    }
    cancel_retrans_timer();
    // The exit executive cancelled any pending TIME_WAIT timer, so every event restarts the wait.
    if (auto h = op_intrpt_schedule_self(now() + kTimeWait, ev::TIMEOUT_TIME_WAIT)) time_wait_evh_ = *h;
}

void TcpConn::closing_enter() {
    record_state("CLOSING");
    if (ev_.event == ev::ABORT || ev_.event == ev::ABORT_NO_RST) {
        conn_abort(false);
        return;
    }
    deliver_received_data();
    process_send_buffers();
}

void TcpConn::close_wait_enter() {
    record_state("CLOSE_WAIT");
    cc_start();  // SYN_SENT -> CLOSE_WAIT (tr_16) and SYN_RCVD -> CLOSE_WAIT (tr_10, tr_11) skip ESTAB
    if (ev_.event == ev::ABORT) {
        send_rst(snd_nxt_);
        conn_abort(false);
        return;
    }
    if (ev_.event == ev::ABORT_NO_RST) {
        conn_abort(false);
        return;
    }
    deliver_received_data();
    process_send_buffers();
    bool complete_left = false;
    for (const RcvMsg& m : rcv_msgs_)
        if (seq_leq(m.end_seq, rcv_nxt_)) complete_left = true;
    if (!complete_left && !fin_received_notified_) {
        app_notify(TCPC_IND_FIN_RECEIVED);
        fin_received_notified_ = true;
    }
}

void TcpConn::last_ack_enter() {
    record_state("LAST_ACK");
    if (ev_.event == ev::ABORT || ev_.event == ev::ABORT_NO_RST) {
        conn_abort(false);
        return;
    }
    process_send_buffers();
}

void TcpConn::closed_enter() {
    record_state("CLOSED");
    conn_terminate(TCPC_IND_CLOSED);
}

// ---- arc executives -----------------------------------------------------------------------------

void TcpConn::arc_send_syn() { send_syn(false); }
void TcpConn::arc_send_syn_ack() { send_syn(true); }

void TcpConn::arc_rsnd_syn_ack() {
    // A SYN resend that does not count as a retransmission attempt and does not back the RTO off.
    // RFC 6582 section 3.2 step 4 records `recover` after a timeout; the reference does not
    // under New Reno (finding T15). An algorithm behind the hook takes the RFC's rule.
    if (flavour_ != Flavour::new_reno || cc_->id() != cc::Algorithm::reference) snd_recover_ = snd_max_;
    // The reference recomputes the threshold on every timeout. Linux's `tcp_enter_loss` does it
    // only when the connection was not already reducing (state <= Disorder), so a second
    // timeout does not compute it from the one-segment window the first one left.
    // An algorithm behind the hook is not asked before it is initialised: a handshake timeout
    // leaves nothing behind, `cc_start` resets the window (Linux has no such call on the
    // passive side, whose handshake lives in a request socket).
    if (cc_->id() == cc::Algorithm::reference ||
        (cc_inited_ && (sk_.ca_state == cc::CaState::open || sk_.ca_state == cc::CaState::disorder))) {
        sk_.ssthresh = cc_->ssthresh(sync_sk(), unack_bytes());
        cc_->cwnd_event(sk_, cc::CaEvent::loss);
    }
    sk_.cwnd = snd_mss_;
    set_ca_state(cc::CaState::loss);
    write_cwnd();
    // A measurement covering the resent range is abandoned (always, with Karn's algorithm).
    if ((rtt_active_ && seq_geq(rtt_seq_, snd_una_)) || p_.karn) rtt_active_ = false;
    retrans_stat_write();
    send_syn(syn_rcvd_flag_);
    send_delay_stat_record();  // T18
    max_retrans_seq_ = snd_nxt_ - 1;
}

// The arc action only *schedules* an acknowledgement; `ack_needed` is set by the segment
// processing (data, FIN, an unacceptable segment), so a pure ACK of a SYN never comes from here.
void TcpConn::arc_send_ack() { ack_schedule(); }

void TcpConn::arc_send_fin() {
    snd_fin_valid_ = true;
    snd_fin_seq_ = snd_end_;
    max_ack_delay_ = SimTime{};  // immediate ACKs for the rest of the connection
    if (unsent_bytes() == 0 && unack_bytes() == 0) {
        (void)op_ev_cancel_if_pending(ack_evh_);
        send_fin_segment();
    }
}

void TcpConn::arc_rsnd_syn_fin() {
    arc_send_fin();
    arc_rsnd_syn_ack();
}

// ---- event analysis and per-state processing ----------------------------------------------------

void TcpConn::state_exit() {
    // Event analysis: the manager invokes us directly with an event record; our own timers and
    // the TIME_WAIT timer arrive as interrupts.
    if (invoke_mode() == InvokeMode::Direct) {
        if (auto* e = static_cast<TcpEvent*>(argmem())) {
            ev_.event = e->event;
            ev_.num_pks = e->num_pks;
            ev_.flags = e->flags;
            ev_.congestion_experienced = e->congestion_experienced;
            ev_.pk = std::move(e->pk);
            e->pk.reset();
        }
    } else {
        ev_ = TcpEvent{};
        ev_.event = intrpt().code;
    }
    fast_retrans_this_event_ = false;
    unsent_shrank_ = false;
    seq_pk_ = nullptr;
    if (!tcb_ || !shared_) return;
    // A DCTCP receiver echoes CE segment by segment instead (segment_receive).
    if (ev_.congestion_experienced && (tcb_->ecn_status & ecn::supported) && !cc_->needs_ecn())
        tcb_->ecn_status |= ecn::send_ece;

    const std::string state = tcb_->state_name;
    if (state == "TIME_WAIT" && ev_.event != ev::TIMEOUT_TIME_WAIT) (void)op_ev_cancel_if_pending(time_wait_evh_);

    // Both arcs that leave LISTEN for SYN_SENT (a SEND or an active OPEN on a listening
    // connection id) send a SYN, which needs a remote address and port. The arc action runs
    // before the destination state's enter executive, so the check cannot live in
    // `syn_sent_enter`: turn the event into ABORT_NO_RST here, so the LISTEN self loop aborts
    // the connection and nothing leaves the node.
    if (state == "LISTEN" && (ev_.event == ev::SEND || ev_.event == ev::OPEN_ACTIVE) &&
        (tcb_->rem_port == TCPC_PORT_UNSPEC || tcb_->rem_addr.is_unspecified())) {
        log("send or active open on a listening connection without a full address pair");
        if (ev_.pk) {
            (void)op_pk_destroy(*ev_.pk);
            ev_.pk.reset();
        }
        ev_.event = ev::ABORT_NO_RST;
        return;
    }
    // The address pair is there, so the connection is about to become an active one: seed the
    // send sequence space before the SEND below appends to it, so the queued bytes land above
    // the ISS and not at sequence number 0.
    if (state == "LISTEN" && (ev_.event == ev::SEND || ev_.event == ev::OPEN_ACTIVE) && !snd_seq_valid_) {
        if (p_.mss == TCPC_MSS_AUTO_ASSIGNED) mss_auto_assign();
        reset_snd_seq_state(choose_iss());
    }

    switch (ev_.event) {
        case ev::RECEIVE:
            num_pks_req_ += ev_.num_pks;
            if (state == "CLOSE_WAIT") deliver_received_data();
            return;
        case ev::SEND: {
            if (!ev_.pk) return;
            packet::Packet pk = std::move(*ev_.pk);
            ev_.pk.reset();
            std::uint64_t bits = pk.size_bits();
            if (bits == 0) {
                log("zero-size application packet");
                (void)op_pk_destroy(pk);
                return;
            }
            const std::uint32_t bytes = static_cast<std::uint32_t>((bits + 7) / 8);
            if (state == "LISTEN" || state == "SYN_SENT") {
                if ((ev_.flags & TCPC_OPT_FIN) != 0) {
                    (void)op_pk_destroy(pk);
                    ev_.event = ev::CLOSE;
                    return;
                }
            }
            (void)op_pk_stamp(pk);
            // Linux `tcp_sendmsg_locked` asks `tcp_rate_check_app_limited` before queueing.
            if (rate_on_ && snd_mss_ > 0) rate_.check_app_limited(unsent_bytes(), snd_mss_, sk_.cwnd / snd_mss_);
            SndMsg msg;
            msg.start = snd_end_;
            msg.len = bytes;
            msg.pk = std::move(pk);
            snd_end_ = snd_end_ + bytes;
            if ((ev_.flags & TCPC_OPT_URG) != 0) snd_up_ = snd_end_;
            snd_msgs_.push_back(std::move(msg));
            if ((ev_.flags & TCPC_OPT_FIN) != 0) {
                ev_.event = ev::CLOSE;  // SEND with FIN behaves like SEND followed by CLOSE
                return;
            }
            ev_.event = ev::SEND;
            return;
        }
        case ev::SEG_ARRIVAL: break;
        default: return;
    }

    // ---- SEG_ARRIVAL
    if (!ev_.pk) return;
    packet::Packet pk = std::move(*ev_.pk);
    ev_.pk.reset();
    SegFields f = read_segment(pk);
    ack_needed_ = false;
    seq_pk_ = &pk;

    // The segment delay is written for a SYN and for every segment that passes the sequence test
    // (the latter inside seq_check).
    if (shared_ && (state == "LISTEN" || state == "SYN_SENT")) write_segment_delay(pk);

    if (state == "LISTEN") {
        if (f.has(flag::rst)) {
            (void)op_pk_destroy(pk);
            ev_.event = ev::NONE;
            return;
        }
        if (!f.has(flag::syn)) {
            (void)op_pk_destroy(pk);
            ev_.event = ev::NONE;
            return;
        }
        reset_snd_seq_state(choose_iss());
        if (p_.mss == TCPC_MSS_AUTO_ASSIGNED) mss_auto_assign();
        syn_options_process(f, true);
        if (ev_.event == ev::NONE) {  // the application rejected the connection
            (void)op_pk_destroy(pk);
            return;
        }
        {
            SegFields data_fields = f;
            data_fields.flags &= ~flag::syn;
            if (data_fields.data_len > 0) {
                data_fields.seq = f.seq + 1;
                --data_fields.data_len;
            }
            segment_receive(data_fields, pk);
        }
        (void)op_pk_destroy(pk);
        if (rcv_fin_valid_ && rcv_fin_seq_ == rcv_nxt_) {
            rcv_nxt_ = rcv_nxt_ + 1;
            rcv_fin_valid_ = false;
            ack_needed_ = true;
            ev_.event = ev::RCV_FIN;
        } else {
            ev_.event = ev::RCV_SYN;
        }
        return;
    }

    if (state == "SYN_SENT") {
        if (f.has(flag::ack)) {
            const bool covers = seq_lt(iss_, f.ack) && seq_leq(f.ack, snd_nxt_);
            if (!covers) {
                if (!f.has(flag::rst)) send_rst(f.ack);
                (void)op_pk_destroy(pk);
                ev_.event = ev::NONE;
                return;
            }
            if (f.has(flag::rst)) {
                (void)op_pk_destroy(pk);
                ev_.event = ev::ABORT;
                if (shared_) stat_write(shared_->stats.aborts_rst_rcvd, 1);
                return;
            }
        } else if (f.has(flag::rst)) {
            (void)op_pk_destroy(pk);
            ev_.event = ev::NONE;
            return;
        }
        if (!f.has(flag::syn)) {
            (void)op_pk_destroy(pk);
            ev_.event = ev::NONE;
            return;
        }
        syn_options_process(f, false);
        // The ACK of the received SYN goes through the delayed-ACK timer at the current time, so
        // it is a separate event that can still be piggybacked on data (section 5.1).
        {
            auto g = gate_;
            auto h = op_intrpt_schedule_call(now(), kTimerAck,
                                             [g](void*) {
                                                 if (g->self) g->self->on_ack_timeout();
                                             },
                                             nullptr);
            if (h) ack_evh_ = *h;
        }
        if (f.has(flag::ack)) {
            (void)ack_check(f);
            SegFields data_fields = f;
            data_fields.flags &= ~flag::syn;
            if (data_fields.data_len > 0) {
                data_fields.seq = f.seq + 1;
                --data_fields.data_len;
            }
            segment_receive(data_fields, pk);
            (void)op_pk_destroy(pk);
            if (rcv_fin_valid_ && rcv_fin_seq_ == rcv_nxt_) {
                rcv_nxt_ = rcv_nxt_ + 1;
                rcv_fin_valid_ = false;
                ack_needed_ = true;
                ev_.event = ev::RCV_FIN_ACK_OF_SYN;
            } else {
                ev_.event = ev::RCV_SYN_ACK;
            }
            return;
        }
        (void)op_pk_destroy(pk);  // simultaneous open: the SYN carries no acknowledgement
        ev_.event = ev::RCV_SYN;
        return;
    }

    if (state == "SYN_RCVD") {
        // SYN_RCVD has its own segment handling: it completes the option negotiation, cancels the
        // SYN-ACK retransmission timer and advances SND.UNA itself instead of running the
        // generic ACK test.
        if (!seq_check(f)) {
            (void)op_pk_destroy(pk);
            ev_.event = ev::NONE;
            return;
        }
        if (f.has(flag::rst)) {
            if (shared_) stat_write(shared_->stats.aborts_rst_rcvd, 1);
            if (passive_) {
                passive_reset();
                ev_.event = ev::PASSIVE_RESET;
            } else {
                ev_.event = ev::ABORT;
            }
            (void)op_pk_destroy(pk);
            return;
        }
        if (!syn_check(f)) {
            (void)op_pk_destroy(pk);
            return;
        }
        ts_process(f);
        // The acknowledgement of our SYN starts an algorithm behind the hook before the data it
        // carries is received (Linux `tcp_rcv_state_process`, TCP_SYN_RECV: `tcp_init_transfer`,
        // then the data), so DCTCP's receiver sees that data's CE mark after its `init`.
        if (f.has(flag::ack) && seq_leq(snd_una_, f.ack) && seq_leq(f.ack, snd_nxt_) &&
            cc_->id() != cc::Algorithm::reference)
            cc_start();
        if (f.data_len > 0) segment_receive(f, pk);
        if (f.has(flag::ack)) {
            snd_wnd_ = f.rcv_win << snd_scale_;
            snd_wl1_ = f.seq;
            snd_wl2_ = f.ack;
            if (cs()) stat_write(cs()->rem_win, static_cast<double>(snd_wnd_));
            if (seq_leq(snd_una_, f.ack) && seq_leq(f.ack, snd_nxt_)) {
                (void)op_ev_cancel_if_pending(retrans_evh_);
                (void)op_ev_cancel_if_pending(max_retrans_evh_);
                snd_una_ = f.ack;
                syn_acked_ = true;
                if (rate_on_ && syn_tx_count_ == 1)
                    rate_.syn_rtt((now() - syn_tx_time_).ps() / 1'000'000, static_cast<std::uint32_t>(now_us() / 1000));
                ev_.event = ev::RCV_ACK_OF_SYN;
                if (!estab_notified_) {
                    app_notify(TCPC_IND_ESTAB);
                    estab_notified_ = true;
                }
                conn_estab_ = true;
            } else {
                send_rst(f.ack);  // unacceptable acknowledgement
            }
        }
        bool fin_here = false;
        if (rcv_fin_valid_ && rcv_fin_seq_ == rcv_nxt_) {
            rcv_nxt_ = rcv_nxt_ + 1;
            rcv_fin_valid_ = false;
            ack_needed_ = true;
            fin_here = true;
            ev_.event = ev_.event == ev::RCV_ACK_OF_SYN ? ev::RCV_FIN_ACK_OF_SYN : ev::RCV_FIN;
        }
        if (!fin_here && ack_needed_) ack_schedule();
        if (ev_.event == ev::SEG_ARRIVAL) ev_.event = ev::NONE;
        (void)op_pk_destroy(pk);
        return;
    }

    // Synchronised states.
    bool probe = false;
    if (!seq_check(f)) {
        probe = rcv_wnd_ == 0 && f.seq == rcv_nxt_;
        if (!probe) {
            (void)op_pk_destroy(pk);
            ev_.event = ev::NONE;
            return;
        }
    }
    if (!rst_check(f)) {
        (void)op_pk_destroy(pk);
        return;  // rst_check set the event (ABORT_NO_RST or PASSIVE_RESET)
    }
    if (!syn_check(f)) {
        (void)op_pk_destroy(pk);
        return;
    }
    if (!ack_check(f)) {
        (void)op_pk_destroy(pk);
        if (ev_.event == ev::SEG_ARRIVAL) ev_.event = ev::NONE;
        return;
    }
    if (probe) {
        (void)op_pk_destroy(pk);
        if (ev_.event == ev::SEG_ARRIVAL) ev_.event = ev::NONE;
        return;
    }
    ts_process(f);
    const bool payload_state = state == "ESTAB" || state == "FINWAIT1" || state == "FINWAIT2";
    if (payload_state) segment_receive(f, pk);
    // An acceptable segment in TIME_WAIT is a retransmission of the peer's FIN: acknowledge it
    // (the enter executive of the self loop then restarts the 2MSL wait).
    if (state == "TIME_WAIT") ack_needed_ = true;
    (void)op_pk_destroy(pk);

    // FIN processing: everything before the FIN has been received.
    bool fin_event = false;
    if (rcv_fin_valid_ && rcv_fin_seq_ == rcv_nxt_ && payload_state) {
        rcv_nxt_ = rcv_nxt_ + 1;
        ack_needed_ = true;
        rcv_fin_valid_ = false;
        fin_event = true;
        if (ev_.event == ev::RCV_ACK_OF_FIN)
            ev_.event = ev::RCV_FIN_ACK_OF_FIN;
        else if (ev_.event == ev::RCV_ACK_OF_SYN)
            ev_.event = ev::RCV_FIN_ACK_OF_SYN;
        else
            ev_.event = ev::RCV_FIN;
    }
    // The FIN transitions acknowledge through their arc action, so do not schedule one here.
    if (!fin_event && ack_needed_) ack_schedule();
    if (ev_.event == ev::SEG_ARRIVAL) ev_.event = ev::NONE;
}

// ---- segment classification --------------------------------------------------------------------

void TcpConn::write_segment_delay(const packet::Packet& pk) {
    if (!shared_) return;
    const double delay = (now() - pk.attrs().stamp_time).seconds();
    stat_write(shared_->stats.seg_delay, delay);
    stat_write(shared_->stats.g_seg_delay, delay);
    if (cs()) stat_write(cs()->seg_delay, delay);
}

bool TcpConn::seq_check(SegFields& f) {
    Seq seq = f.seq;
    std::uint32_t len = f.data_len;
    if (f.has(flag::syn)) {
        ++seq;
        if (len > 0) --len;
    }
    const bool in_window = seq_geq(seq, rcv_nxt_) && seq_lt(seq, rcv_nxt_ + rcv_wnd_);
    const bool zero_window_probe = len == 0 && rcv_wnd_ == 0 && seq == rcv_nxt_;
    const bool tail_in_window = len > 0 && seq_geq(seq + len - 1, rcv_nxt_) && seq_lt(seq + len - 1, rcv_nxt_ + rcv_wnd_);
    const bool one_byte_probe = len == 1 && seq == rcv_nxt_;
    const bool fin_pending_a = snd_fin_valid_ && rcv_nxt_ == seq + len;
    const bool fin_pending_b = snd_fin_valid_ && rcv_nxt_ == seq + 1;
    if (in_window || zero_window_probe || tail_in_window || one_byte_probe || fin_pending_a || fin_pending_b) {
        if (cs()) stat_write(cs()->rcv_seq, static_cast<double>(seq));
        if (seq_pk_) write_segment_delay(*seq_pk_);
        return true;
    }
    ack_needed_ = true;
    ack_schedule();
    return false;
}

bool TcpConn::rst_check(const SegFields& f) {
    if (!f.has(flag::rst)) return true;
    if (shared_) stat_write(shared_->stats.aborts_rst_rcvd, 1);
    if (passive_ && tcb_ && tcb_->state_name == "SYN_RCVD") {
        // A RST on a passive connection does not destroy the process: it returns to LISTEN.
        passive_reset();
        ev_.event = ev::PASSIVE_RESET;
        return false;
    }
    ev_.event = ev::ABORT_NO_RST;
    return false;
}

bool TcpConn::syn_check(SegFields& f) {
    if (!f.has(flag::syn)) return true;
    if (f.seq != irs_) {
        ev_.event = ev::ABORT_NO_RST;  // in-window SYN aborts without a RST
        return false;
    }
    ++f.seq;
    if (f.data_len > 0) --f.data_len;
    f.flags &= ~flag::syn;
    return true;
}

bool TcpConn::ack_check(SegFields& f) {
    if (!f.has(flag::ack)) return false;
    if (cs()) stat_write(cs()->rcv_ack, static_cast<double>(f.ack));
    const Seq old_una = snd_una_;
    const std::uint32_t snd_wnd_new = f.rcv_win << snd_scale_;
    sk_.prior_in_flight = unack_bytes();
    const std::uint32_t sacked_before = sacked_bytes();
    rate_ack_begin(f);

    // ACK of our SYN (SYN_RCVD).
    if (snd_una_ == iss_ && seq_lt(iss_, f.ack) && seq_leq(f.ack, snd_nxt_)) {
        snd_una_ = iss_ + 1;
        syn_acked_ = true;
        if (rate_on_ && syn_tx_count_ == 1)
            rate_.syn_rtt((now() - syn_tx_time_).ps() / 1'000'000, static_cast<std::uint32_t>(now_us() / 1000));
        if (ev_.event == ev::SEG_ARRIVAL) ev_.event = ev::RCV_ACK_OF_SYN;
        // An algorithm behind the hook starts here, before this acknowledgement's ECN and window
        // processing, as Linux's `tcp_init_transfer` runs before the established connection sees
        // anything. The reference's `init` is empty; it keeps the enter executives' timing.
        if (cc_->id() != cc::Algorithm::reference) cc_start();
    }
    // Finding T1: the reference calls `tcp_ack_of_syn_check` (`tcp_conn_v3.pr.c:1224`), which
    // advances SND.UNA to `iss+1`, BEFORE `tcp_ecn_processing` (:1240). With `snd_recover`
    // seeded to `iss` (:962), the once-per-window test `snd_una > snd_recover` (:1830) is
    // therefore true on the very first segment of the connection, so the ECE bit that RFC 3168
    // puts on a SYN-ACK purely as a negotiation marker is treated as a congestion indication.
    ecn_ack_process(f);

    // `data_len` is the sequence-space length (payload plus the FIN; the SYN has already been
    // stripped), so a FIN-only segment counts as carrying something.
    if (seq_lt(f.ack, snd_una_)) {
        if (dup_ack_cnt_ < static_cast<std::uint32_t>(p_.dup_ack_threshold)) dup_ack_cnt_ = 0;
        return f.data_len > 0;
    }
    if (f.ack == snd_una_) {
        const bool window_changed = snd_wnd_new != snd_wnd_;
        if (f.data_len > 0 || window_changed) {
            sack_option_process(f, 0, old_una);
            if (dup_ack_cnt_ < static_cast<std::uint32_t>(p_.dup_ack_threshold)) dup_ack_cnt_ = 0;
        } else if (seq_gt(snd_max_, snd_una_)) {
            ++dup_ack_cnt_;
            sack_option_process(f, 0, old_una);
            ack_delivered_ = sacked_bytes() > sacked_before ? sacked_bytes() - sacked_before : 0;
            const bool prr_was_active = prr_active_;
            // Everything from here to the `write_cwnd()` below is the reference's
            // `tcp_frfr_processing` (`tcp_conn_v3.pr.c:1891-1993`), called only for a pure
            // duplicate ACK with outstanding data (:1330).
            if (dup_ack_cnt_ == static_cast<std::uint32_t>(p_.dup_ack_threshold) && flavour_ != Flavour::basic) {
                if (sack_active_) {
                    if (seq_leq(recovery_end_, f.ack)) {
                        recovery_end_ = fin_sent_ ? snd_max_ - 1 : snd_max_;
                        last_retran_end_ = snd_una_;
                        fast_retransmit();
                    }
                } else {
                    // MEASURED (finding T4): the reference sets its
                    // `fast_retransmit_occurring` flag at the TOP of the non-SACK branch
                    // (`tcp_conn_v3.pr.c:1952`), BEFORE the "New Reno is already in recovery"
                    // test that follows at `:1954-1960` and only inflates the window. So an
                    // event that merely inflates still sends nothing more: `tcp_snd_data_process`
                    // returns at `:4367-4368` on the flag. Leaving the flag false there, as this
                    // did, let the whole send loop run on the strength of the inflation.
                    fast_retrans_this_event_ = true;
                    if (flavour_ == Flavour::new_reno && seq_lt(f.ack, snd_recover_)) {
                        if (newreno_arith() && !cc_->has_cong_control()) sk_.cwnd += snd_mss_;
                    } else {
                        fast_retransmit();
                    }
                }
            } else if (dup_ack_cnt_ > static_cast<std::uint32_t>(p_.dup_ack_threshold) &&
                       (flavour_ == Flavour::reno || flavour_ == Flavour::new_reno) && !in_sack_recovery() &&
                       !cc_->has_cong_control()) {
                sk_.cwnd += snd_mss_;
            }
            if (prr_was_active && prr_active_) prr_ack(ack_delivered_, true, false);
            // Finding T11: `tcp_cwnd_stat_update()` sits AFTER that if/else-if (:1989), so every
            // pure duplicate ACK publishes the window - the ones below the threshold that change
            // nothing included, and on Tahoe every duplicate past the threshold too. The
            // branches above therefore do not write for themselves; `fast_retransmit` does,
            // because `tcp_fast_retrans` has its own write (:2968) before returning here.
            write_cwnd();
        } else {
            return false;
        }
    } else if (seq_gt(f.ack, seq_max(snd_nxt_, snd_max_))) {
        ack_needed_ = true;
        ack_schedule();
        log("ACK of unsent data");
        return false;
    } else {
        // New data acknowledged.
        const std::uint32_t acked = seq_len(f.ack, snd_una_);
        if (fin_sent_ && seq_gt(f.ack, snd_fin_seq_)) {
            fin_acked_ = true;
            if (ev_.event == ev::SEG_ARRIVAL) ev_.event = ev::RCV_ACK_OF_FIN;
        }
        snd_una_ = f.ack;
        drop_acknowledged();
        if (seq_lt(snd_nxt_, snd_una_)) snd_nxt_ = snd_una_;
        if (snd_una_ == snd_max_) snd_nxt_ = snd_max_;
        if (seq_geq(snd_una_, snd_up_)) snd_up_ = snd_una_;
        write_flight();
        // MEASURED (finding T3): the reference's order on an ACK that advances SND.UNA is
        // `tcp_acked_bytes_processing` (`tcp_conn_v3.pr.c:1372-1373`), THEN
        // `tcp_new_reno_retransmit` (`:1375-1381`), THEN `tcp_rtt_measurements_update`
        // (`:1385-1390`), then the SACK processing, then `tcp_cwnd_update` (`:1418`). The
        // retransmit kills `rtt_active` (`:7939`) and arms a new measurement on the byte past the
        // segment it resends, so the RTT update that follows finds `rtt_seq` at or beyond
        // `seg_ack` and does nothing: `if (rtt_active && tcp_seq_lt (rtt_seq, seg_ack))`
        // (`:1476`). Measuring FIRST, as this did, took one extra sample per lost segment of a
        // New Reno window and let SRTT and RTO move through a recovery the reference freezes.
        if (flavour_ == Flavour::new_reno && seq_lt(snd_una_, snd_recover_) && newreno_arith()) newreno_partial_ack();
        rtt_update(f);
        cc_->pkts_acked(sync_sk(), cc::AckSample{acked, cc_rtt_sample(f.ack)});
        sack_option_process(f, acked, old_una);
        sack_cumulative_ack(f.ack, acked, old_una);
        if (prr_active_ && in_sack_recovery()) {
            // RFC 6937 DeliveredData = the change in SND.UNA plus the (signed) change in SACKed
            // bytes; PRR sets the window in place of the update below.
            const std::int64_t dd = static_cast<std::int64_t>(acked) + static_cast<std::int64_t>(sacked_bytes()) -
                                    static_cast<std::int64_t>(sacked_before);
            prr_ack(static_cast<std::uint32_t>(std::max<std::int64_t>(dd, 0)), false, acked > 0);
        } else {
            if (prr_active_) {
                // The recovery is over: cwnd = ssthresh (RFC 6937 section 3, ns-3's
                // TcpSocketBase, Linux's tcp_end_cwnd_reduction), then the ordinary update.
                prr_active_ = false;
                sk_.cwnd = sk_.ssthresh;
            }
            cwnd_update(acked, f.has(flag::ece), f.ack);
        }
        sk_.delivered += acked;
        if (f.has(flag::ece)) sk_.delivered_ce += acked;
        cc_->in_ack_event(sync_sk(), f.has(flag::ece));
        if (sk_.ca_state != cc::CaState::open && seq_geq(snd_una_, cc_high_seq_)) {
            if (sk_.ca_state == cc::CaState::cwr) cc_->cwnd_event(sync_sk(), cc::CaEvent::complete_cwr);
            set_ca_state(cc::CaState::open);
        }
        dup_ack_cnt_ = 0;
        reset_retrans_on_ack();
    }

    // Linux `tcp_ack`: the rate sample, then `tcp_cong_control`, after the state transitions above
    // and before anything else is sent.
    rate_ack_end();

    // Window update.
    // RFC 793's rule for ignoring an old window advertisement; a zero window is re-opened by
    // the next in-order segment, which the persist probe elicits.
    if (seq_lt(snd_wl1_, f.seq) || (snd_wl1_ == f.seq && seq_leq(snd_wl2_, f.ack))) {
        snd_wnd_ = snd_wnd_new;
        snd_wl1_ = f.seq;
        snd_wl2_ = f.ack;
        if (cs()) stat_write(cs()->rem_win, static_cast<double>(snd_wnd_));
        // Finding T14: the reference cancels a pending persistence timer here without looking at
        // the new window (`tcp_conn_v3.pr.c:1439-1442`, inside this same accepted-window-update
        // branch, comment "this may be set again below"), and the block that follows
        // (:1444-1453) re-arms it from NOW when the window is still zero with nothing
        // outstanding. An ACK that re-advertises a zero window therefore pushes the next probe
        // out by a whole persistence timeout.
        (void)op_ev_cancel_if_pending(persist_evh_);
    }
    if (snd_una_ == snd_max_ && snd_wnd_ == 0 && !op_ev_pending(persist_evh_).value_or(false)) start_persist_timer();
    return true;
}

void TcpConn::syn_options_process(const SegFields& f, bool listener) {
    reset_rcv_seq_state(f.seq);
    syn_rcvd_flag_ = true;

    // ECN negotiation.
    if (listener) {
        if ((p_.ecn == OptStatus::enabled || p_.ecn == OptStatus::passive || cc_->needs_ecn()) && f.has(flag::ece) &&
            f.has(flag::cwr))
            tcb_->ecn_status |= ecn::supported;
    } else if ((tcb_->ecn_status & ecn::supported) != 0 && !f.has(flag::ece)) {
        tcb_->ecn_status = 0;
    }

    if (listener) {
        // Connection indication to the application; it may reject the connection.
        auto ind = op_ici_create(tcb_->inet_support ? kOpenIndInetIci : kOpenIndIci);
        if (ind) {
            (void)ind->set_int("conn id", tcb_->conn_id);
            (void)ind->set_uint("rem addr", tcb_->rem_addr.value());
            (void)ind->set_int("local port", tcb_->local_port);
            (void)ind->set_int("accept status", TCPC_IND_CONNXN_ACCEPT);
            (void)ind->set_int("rem port", tcb_->rem_port);
            (void)ind->set_int("ICI type", 1);
            (void)op_ici_install(*ind);
            (void)op_intrpt_force_remote(TCPC_IND_CONNECT_REQUEST, tcb_->app_objid);
            (void)op_ici_install(std::nullopt);
            const int accept = static_cast<int>(ind->get_int("accept status").value_or(TCPC_IND_CONNXN_ACCEPT));
            (void)op_ici_destroy(*ind);
            if (accept == TCPC_IND_CONNXN_REJECT) {
                send_rst(snd_nxt_);
                ev_.event = ev::NONE;
                return;
            }
        }
    }

    // Window scaling.
    const bool want_scale = p_.window_scaling == OptStatus::enabled ||
                            (p_.window_scaling == OptStatus::passive && listener);
    scale_rcvd_ = f.option(opt::window_scale);
    if (want_scale && scale_rcvd_) {
        snd_scale_ = std::min<std::uint32_t>(f.window_scale, kMaxWindowScale);
        scale_active_ = true;
    } else {
        snd_scale_ = 0;
        rcv_scale_ = 0;
        scale_active_ = false;
    }
    if (!scale_active_ && rcv_buff_ > kMaxWindowUnscaled) {
        log("receive buffer truncated to 65535 (no window scaling)");
        rcv_buff_ = kMaxWindowUnscaled;
    } else if (scale_active_ && rcv_buff_ > kMaxWindowScaled) {
        rcv_buff_ = kMaxWindowScaled;
    }
    if (scale_active_) {
        // The shift we advertised, not a fresh computation: `rcv_buff_` may still be adjusted
        // below (Windows/Solaris rounding), and the peer decodes our window with the shift it
        // was told.
        if (!scale_sent_) {
            std::uint32_t s = 0;
            while (s < kMaxWindowScale && (static_cast<std::uint64_t>(kMaxWindowUnscaled) << s) < rcv_buff_) ++s;
            requested_rcv_scale_ = s;
        }
        rcv_scale_ = requested_rcv_scale_;
    }
    sk_.ssthresh = scale_active_ ? kMaxWindowScaled : kMaxWindowUnscaled;

    // MSS option.
    if (f.option(opt::mss) && f.mss > 0) snd_mss_ = std::min<std::uint32_t>(snd_mss_, f.mss);
    if (p_.recv_buffer != -1) {
        snd_mss_ = std::min<std::uint32_t>(snd_mss_, rcv_buff_);
        if (p_.recv_buffer_adjust == BufferAdjust::windows_based) {
            const std::uint32_t mult = (rcv_buff_ + snd_mss_ - 1) / snd_mss_;
            rcv_buff_ = snd_mss_ * (mult % 2 == 0 ? mult : mult + 1);
        } else if (p_.recv_buffer_adjust == BufferAdjust::solaris_based) {
            rcv_buff_ = snd_mss_ * ((rcv_buff_ + snd_mss_ - 1) / snd_mss_);
        }
    } else {
        rcv_buff_ = std::min<std::uint32_t>(4u * snd_mss_, kMaxWindowUnscaled);
    }
    if (p_.slow_start_initial_count == -1)
        initial_window_ = std::min<std::uint32_t>(4u * snd_mss_, std::max<std::uint32_t>(2u * snd_mss_, 4380u));
    else
        initial_window_ = static_cast<std::uint32_t>(p_.slow_start_initial_count) * snd_mss_;
    sk_.cwnd = initial_window_;
    rcv_wnd_ = rcv_buff_;

    // Timestamps and SACK.
    ts_rcvd_ = f.option(opt::timestamps);
    const bool want_ts = p_.timestamp == OptStatus::enabled || (p_.timestamp == OptStatus::passive && listener);
    ts_active_ = want_ts && ts_rcvd_;
    if (ts_active_) {
        // Both sides use timestamps: remember the peer's clock, and time every round trip from
        // the echoed value from here on.
        ts_recent_ = f.ts_value;
        last_ack_sent_ = rcv_nxt_;
        rtt_active_ = true;
        rtt_seq_ = iss_;
        rtt_base_ = now();
    }
    sack_permit_rcvd_ = f.option(opt::sack_permitted);
    const bool want_sack = p_.sack == OptStatus::enabled || (p_.sack == OptStatus::passive && listener);
    sack_active_ = want_sack && sack_permit_rcvd_;
    if (sack_active_) {
        sack_permit_sent_ = true;
        flavour_ = p_.flavour(true);
    }

    snd_wnd_ = f.rcv_win;
    snd_wl1_ = f.seq;
    snd_wl2_ = f.ack;
    if (cs()) stat_write(cs()->rem_win, static_cast<double>(snd_wnd_));
    ts_process(f);
    if (snd_wnd_ < 2 * snd_mss_ && max_ack_delay_ > SimTime{} && tcb_->local_port != kBgpPort && shared_)
        shared_->notifications.push_back(
            std::format("conn {}: remote receive window {} below 2 MSS", tcb_->conn_id, snd_wnd_));
    write_cwnd();
}

// ---- receive path -------------------------------------------------------------------------------

// Appends the application packets a segment carries to the reassembly buffer, dropping every
// packet whose last byte is at or below `covered`: that packet was complete before this segment
// arrived, so it is already queued here or already with the application. This is the clipping of
// the already-received prefix that section 5.4 requires of an overlapping retransmission.
void TcpConn::reassembly_append(std::vector<DataPiece>& pieces, Seq covered) {
    const std::size_t first = rcv_msgs_.size();
    for (DataPiece& d : pieces) {
        if (!d.pk.valid()) continue;
        if (seq_leq(d.end_seq, covered)) {
            (void)op_pk_destroy(d.pk);
            continue;
        }
        RcvMsg m;
        m.end_seq = d.end_seq;
        m.len = static_cast<std::uint32_t>((d.pk.size_bits() + 7) / 8);
        m.pk = std::move(d.pk);
        rcv_msgs_.push_back(std::move(m));
    }
    // The appended packets are in increasing `end_seq` order and start above everything already
    // in the buffer, so the buffer stays sorted; merge only if that ever stops holding.
    if (first == 0 || first == rcv_msgs_.size()) return;
    bool ordered = true;
    for (std::size_t i = first; i < rcv_msgs_.size(); ++i)
        if (seq_lt(rcv_msgs_[i].end_seq, rcv_msgs_[i - 1].end_seq)) ordered = false;
    if (!ordered)
        std::inplace_merge(rcv_msgs_.begin(), rcv_msgs_.begin() + static_cast<std::ptrdiff_t>(first),
                           rcv_msgs_.end(),
                           [](const RcvMsg& a, const RcvMsg& b) { return seq_lt(a.end_seq, b.end_seq); });
}

// Stores an out-of-order segment in the sorted list. A record already covering the whole range is
// kept and the new one dropped; otherwise the application packets the stored records already hold
// are dropped from the new one, so no packet can be reassembled twice.
void TcpConn::ooo_insert(Seq seq, std::uint32_t len, std::vector<DataPiece> pieces) {
    const Seq end = seq + len;
    auto pos = std::lower_bound(ooo_.begin(), ooo_.end(), seq,
                                [una = rcv_nxt_](const OooRec& r, Seq v) {
                                    return seq_len(r.seq, una) < seq_len(v, una);
                                });
    // Fully covered by the record at or before the insertion point?
    for (auto it = ooo_.begin(); it != ooo_.end(); ++it) {
        if (seq_leq(it->seq, seq) && seq_geq(it->seq + it->len, end)) {
            for (DataPiece& d : pieces)
                if (d.pk.valid()) (void)op_pk_destroy(d.pk);
            return;
        }
    }
    // Drop the packets an overlapping record already holds.
    for (DataPiece& d : pieces) {
        if (!d.pk.valid()) continue;
        bool known = seq_leq(d.end_seq, rcv_nxt_);
        for (const OooRec& r : ooo_) {
            if (known) break;
            for (const DataPiece& have : r.data)
                if (have.end_seq == d.end_seq) {
                    known = true;
                    break;
                }
        }
        if (known) (void)op_pk_destroy(d.pk);
    }
    std::erase_if(pieces, [](const DataPiece& d) { return !d.pk.valid(); });
    OooRec rec;
    rec.seq = seq;
    rec.len = len;
    rec.data = std::move(pieces);
    ooo_.insert(pos, std::move(rec));
    if (sack_active_) sack_list_add(seq, end);
}

void TcpConn::segment_receive(SegFields& f, packet::Packet& pk) {
    if (f.has(flag::urg)) {
        // Finding T13: `seg_up = pk_fd_ptr->urgent_pointer` is taken as a sequence number and
        // compared with `tcp_seq_gt (seg_up, rcv_up)` (`tcp_conn_v3.pr.c:3827-3831`); it is not
        // added to SEG.SEQ. Our `rcv_up_` is the reference's `rcv_up` plus one, like `snd_up_`.
        const Seq up = f.urgent_pointer + 1;
        if (seq_gt(up, rcv_up_)) rcv_up_ = up;
    }
    std::uint32_t len = f.data_len;
    if (f.has(flag::fin)) {
        if (len > 0) --len;
        rcv_fin_valid_ = true;
        rcv_fin_seq_ = f.seq + len;
    }
    if (len == 0) return;
    if (cc_->needs_ecn() && (tcb_->ecn_status & ecn::supported) != 0) dctcp_receive_ce();
    std::vector<DataPiece> pieces = take_segment_data(pk);
    const Seq seq = f.seq;
    if (seq_leq(seq, rcv_nxt_)) {
        const Seq old_nxt = rcv_nxt_;
        if (seq_geq(seq + len, rcv_nxt_)) {
            rcv_nxt_ = seq + len;
        } else {
            for (DataPiece& d : pieces)
                if (d.pk.valid()) (void)op_pk_destroy(d.pk);
            send_pure_ack();  // fully redundant data
            return;
        }
        // Everything up to `old_nxt` was received before, so only the packets ending above it are
        // new (`seq < old_nxt` is an overlapping retransmission).
        reassembly_append(pieces, old_nxt);
        // Drain the out-of-order list.
        bool filled = false;
        bool progress = true;
        while (progress) {
            progress = false;
            for (auto it = ooo_.begin(); it != ooo_.end();) {
                if (seq_leq(it->seq + it->len, rcv_nxt_)) {
                    for (DataPiece& d : it->data)
                        if (d.pk.valid()) (void)op_pk_destroy(d.pk);
                    it = ooo_.erase(it);
                    continue;
                }
                if (seq_leq(it->seq, rcv_nxt_)) {
                    const Seq covered = rcv_nxt_;
                    rcv_nxt_ = seq_max(rcv_nxt_, it->seq + it->len);
                    reassembly_append(it->data, covered);
                    it = ooo_.erase(it);
                    filled = true;
                    progress = true;
                    continue;
                }
                ++it;
            }
        }
        if (sack_active_) sack_list_trim();
        if (filled && seq_gt(rcv_nxt_, old_nxt + len)) {
            ack_needed_ = true;
            send_pure_ack();
        }
    } else {
        ooo_insert(seq, len, std::move(pieces));
        ack_needed_ = true;
        send_pure_ack();
        return;
    }
    window_update_after_data();
    if (seq_geq(rcv_nxt_, rcv_buf_seq_)) ack_needed_ = true;
    if (dctcp_ack_now_) {
        // RFC 8257 section 3.2: a change of CE state is acknowledged at once.
        dctcp_ack_now_ = false;
        (void)op_ev_cancel_if_pending(ack_evh_);
        segs_since_ack_ = 0;
        ack_needed_ = true;
        send_pure_ack();
    }
}

// DCTCP's receiver (cc_dctcp.cpp, ns-3's CeState0to1/1to0), before the segment moves RCV.NXT:
// an acknowledgement that was being delayed goes out first with the previous CE state, so it
// acknowledges exactly the segments that state covered.
void TcpConn::dctcp_receive_ce() {
    sk_.ack_pending = op_ev_pending(ack_evh_).value_or(false);
    const bool before = sk_.ece_echo;
    cc_->cwnd_event(sync_sk(), ev_.congestion_experienced ? cc::CaEvent::ecn_is_ce : cc::CaEvent::ecn_no_ce);
    if (sk_.ack_prior_now) {
        if (before)
            tcb_->ecn_status |= ecn::send_ece;
        else
            tcb_->ecn_status &= ~ecn::send_ece;
        (void)op_ev_cancel_if_pending(ack_evh_);
        segs_since_ack_ = 0;
        ack_needed_ = true;
        send_pure_ack();
    }
    if (sk_.ece_echo)
        tcb_->ecn_status |= ecn::send_ece;
    else
        tcb_->ecn_status &= ~ecn::send_ece;
    dctcp_ack_now_ = sk_.ack_now;
}

void TcpConn::window_update_after_data() {
    const double t = p_.recv_buffer_threshold;
    if (t == 0.0) {
        rcv_wnd_ = rcv_buff_;
        return;
    }
    if (t < 0) {
        const std::uint32_t used = reassembly_bytes();
        rcv_wnd_ = used >= rcv_buff_ ? 0 : rcv_buff_ - used;
        return;
    }
    const std::uint32_t used = reassembly_bytes();
    const std::uint32_t limit = static_cast<std::uint32_t>(static_cast<double>(rcv_buff_) * t);
    if (rcv_buff_ > used && limit > 0) {
        const std::uint32_t free_bytes = rcv_buff_ - (used % limit);
        const std::uint32_t floor_win = std::min<std::uint32_t>(rcv_buff_ / 2, snd_mss_);
        rcv_wnd_ = free_bytes >= floor_win ? free_bytes : 0;
    } else {
        bool complete = false;
        for (const RcvMsg& m : rcv_msgs_)
            if (seq_leq(m.end_seq, rcv_nxt_)) complete = true;
        rcv_wnd_ = complete ? 0 : snd_mss_;
    }
}

void TcpConn::deliver_received_data() {
    if (!tcb_) return;
    std::vector<packet::Packet> batch;
    bool urgent = false;
    while (!rcv_msgs_.empty() && seq_leq(rcv_msgs_.front().end_seq, rcv_nxt_)) {
        const bool urgent_pending = seq_geq(rcv_up_, rcv_buf_seq_) && rcv_up_ != rcv_buf_seq_;
        if (num_pks_req_ <= 0 && !urgent_pending) break;
        RcvMsg m = std::move(rcv_msgs_.front());
        rcv_msgs_.pop_front();
        const double delay = (now() - m.pk.attrs().stamp_time).seconds();
        if (shared_) {
            stat_write(shared_->stats.delay, delay);
            stat_write(shared_->stats.g_delay, delay);
            stat_write(shared_->stats.traffic_bytes, static_cast<double>(m.len));
            stat_write(shared_->stats.traffic_pkts, 1);
            stat_write_rate(shared_->stats.traffic_bytes_sec, static_cast<double>(m.len));
            stat_write_rate(shared_->stats.traffic_pkts_sec, 1);
        }
        if (cs()) {
            stat_write(cs()->delay, delay);
            stat_write(cs()->traffic_bytes, static_cast<double>(m.len));
            stat_write(cs()->traffic_pkts, 1);
            stat_write_rate(cs()->traffic_bytes_sec, static_cast<double>(m.len));
            stat_write_rate(cs()->traffic_pkts_sec, 1);
        }
        if (urgent_pending) urgent = true;
        rcv_buf_seq_ = rcv_buf_seq_ + m.len;
        --num_pks_req_;
        batch.push_back(std::move(m.pk));
    }
    if (batch.empty()) return;
    auto status = op_ici_create(kStatusIci);
    for (std::size_t i = 0; i < batch.size(); ++i) {
        const bool last = i + 1 == batch.size();
        if (last && status) {
            (void)status->set_int("conn_id", tcb_->conn_id);
            (void)status->set_int("status", TCPC_IND_SEG_FWD);
            (void)status->set_int("urgent", urgent ? 1 : 0);
            (void)status->set_int("ICI type", 2);
            (void)status->set_int("packet count", static_cast<std::int64_t>(batch.size()));
            (void)op_ici_install(*status);
            (void)op_pk_send(std::move(batch[i]), tcb_->strm_index);
            (void)op_ici_install(std::nullopt);
        } else {
            (void)op_pk_send_quiet(std::move(batch[i]), tcb_->strm_index);
        }
    }
    if (status) (void)op_ici_destroy(*status);
    // Invariant: the application has been handed exactly the bytes below RCV.NXT, so the
    // reassembly occupancy `seq_len(rcv_nxt_, rcv_buf_seq_)` is a real byte count and not an
    // unsigned wrap-around.
    if (seq_gt(rcv_buf_seq_, rcv_nxt_)) log("internal: delivered data passed RCV.NXT");
    // With the frozen-right-edge threshold (-1) the delivered bytes re-open the window, which is
    // what recomputing it from the reassembly occupancy does.
    window_update_after_data();
}

// ---- send path ----------------------------------------------------------------------------------

std::uint32_t TcpConn::option_bytes_data() const {
    std::uint32_t bytes = 0;
    if (ts_active_) bytes += kTimestampOptionBytes;
    if (sack_active_ && !sack_list_.empty()) {
        const std::uint32_t max_blocks = ts_active_ ? kSackMaxBlocks - 1 : kSackMaxBlocks;
        const std::uint32_t blocks = std::min<std::uint32_t>(max_blocks, static_cast<std::uint32_t>(sack_list_.size()));
        bytes += kKindLengthBytes + kSackBlockBytes * blocks;
    }
    return bytes;
}

std::uint32_t TcpConn::next_seg_size() {
    const std::uint32_t buf = unsent_bytes();
    std::uint32_t size = 0;
    const std::uint32_t win = std::min<std::uint32_t>(snd_wnd_, sk_.cwnd);
    const Seq limit = snd_una_ + win;
    std::uint32_t avail = seq_gt(limit, snd_nxt_) ? seq_len(limit, snd_nxt_) : 0u;
    // An algorithm that owns the window (BBR) is gated the way Linux gates it, in packets
    // against tcp_packets_in_flight (tcp_cwnd_test, tcp_output.c), with the receive window
    // tested on its own (tcp_snd_wnd_test). The reference's flight is SND.NXT - SND.UNA, which
    // without SACK counts the segments duplicate ACKs reported as delivered; the reference
    // inflates its window for them, which BBR does not, so without this the sender stalls for
    // the whole of a New Reno recovery and BBR's bandwidth filter expires on its silence.
    // With SACK the reference's own accounting stays: its SACK recovery gates retransmissions
    // and new data alike by the RFC 6675 pipe, which is Linux's in-flight count there, and
    // outside a recovery SACKed data exists only for the ACKs below the duplicate threshold.
    // (Gating those by Linux's count too was measured: on the BBR dumbbell it turned the run's
    // first recovery into a timeout - see tcp.md, "BBR: oracle comparison", BBR-5.)
    const bool linux_gate = rate_on_ && cc_ && cc_->has_cong_control() && !sack_active_;
    if (linux_gate && buf > 0) {
        const std::uint32_t cwnd_pkts = std::max<std::uint32_t>(sk_.cwnd / std::max<std::uint32_t>(snd_mss_, 1), 1);
        const std::uint32_t in_flight = rate_.packets_in_flight();
        const Seq wlimit = snd_una_ + snd_wnd_;
        const std::uint32_t by_wnd = seq_gt(wlimit, snd_nxt_) ? seq_len(wlimit, snd_nxt_) : 0u;
        const std::uint32_t by_cwnd = in_flight < cwnd_pkts ? (cwnd_pkts - in_flight) * snd_mss_ : 0u;
        avail = std::min(by_wnd, by_cwnd);
    }
    if (!linux_gate && sack_active_ && in_sack_recovery() && buf > 0) {
        if (sk_.cwnd <= static_cast<std::uint32_t>(std::max<std::int64_t>(pipe_, 0)) || snd_wnd_ <= unack_bytes())
            return 0;
        const std::uint32_t by_cwnd = sk_.cwnd - static_cast<std::uint32_t>(std::max<std::int64_t>(pipe_, 0));
        const std::uint32_t by_wnd = snd_wnd_ - unack_bytes();
        std::uint32_t allowed = std::min(by_cwnd, by_wnd);
        if (allowed >= snd_mss_)
            size = snd_mss_;
        else if (buf > allowed)
            return 0;
        else
            size = allowed;
    } else {
        if (buf == 0) return 0;
        if (avail < snd_mss_ && buf > avail) return 0;  // sender silly-window avoidance
        if (avail >= snd_mss_ && buf >= snd_mss_) {
            size = snd_mss_;
        } else {
            // MEASURED (finding T7, Nagle half): the reference's Nagle stopwatch lives HERE, in
            // `tcp_snd_data_size` (`tcp_conn_v3.pr.c:5290-5316`), and not in the delay-statistics
            // block. It is started when this branch -- the sub-MSS case, the only one Nagle can
            // block, because `avail_wnd >= snd_mss && snd_buf_size >= snd_mss` was handled above
            // at `:5271-5274` and silly-window avoidance already returned zero at `:5249-5256` --
            // blocks the segment (`:5299-5300`, and only if the clock is not already running),
            // and it is WRITTEN on the branch that releases a sub-MSS segment (`:5310-5316`).
            // Ours armed on a different condition in `send_delay_stats` and wrote at the next
            // event during which the send buffer shrank for any reason, which is the window
            // half's trigger and not this one's. The `op_stat_valid` guard at `:5312` is not a
            // validity test: every handle in `tcp_connection_statistics_register` is registered
            // inside `if (conn_id < <stat>_dim_size)`, this one at `:7746-7749`.
            if (p_.nagle != NagleMode::disabled) {
                const bool nagle_block = (p_.nagle == NagleMode::enabled_rfc && seq_gt(snd_nxt_, snd_una_)) ||
                                         (p_.nagle == NagleMode::per_send && unacked_before_send_);
                if (nagle_block) {
                    if (nagle_watch_ == SimTime::max()) nagle_watch_ = now();
                    return 0;
                }
                if (nagle_watch_ != SimTime::max()) {
                    if (ConnStats* s = cs()) stat_write(s->delay_nagle, (now() - nagle_watch_).seconds());
                    nagle_watch_ = SimTime::max();
                }
            }
            size = std::min(avail, buf);
        }
    }
    const std::uint32_t ov = option_bytes_data();
    if (size + ov > snd_mss_) size = ov >= snd_mss_ ? 0 : snd_mss_ - ov;
    return size;
}

// The send store is append-ordered, i.e. sorted by sequence number relative to SND.UNA, so the
// packets a segment carries are a contiguous run: find its first element instead of rescanning
// the whole store for every segment (which made the send path quadratic in the queue depth).
void TcpConn::collect_data(Seq start, std::uint32_t len, std::vector<DataPiece>& out) const {
    if (snd_msgs_.empty()) return;
    const Seq end = start + len;
    // Offsets are taken from the oldest queued packet, which is at or below every sequence
    // number the store covers, so they increase monotonically along the store.
    const Seq base = snd_msgs_.front().start;
    const std::uint32_t start_off = seq_lt(start, base) ? 0u : seq_len(start, base);
    auto it = std::lower_bound(snd_msgs_.begin(), snd_msgs_.end(), start_off,
                               [base](const SndMsg& m, std::uint32_t off) {
                                   return seq_len(m.start + m.len, base) <= off;
                               });
    for (; it != snd_msgs_.end(); ++it) {
        const Seq msg_end = it->start + it->len;
        if (!seq_leq(msg_end, end)) break;
        out.push_back(DataPiece{msg_end, it->pk});
    }
}

void TcpConn::send_segment(SegFields& f, std::vector<DataPiece> data, bool is_retransmission) {
    if (!tcb_) return;
    if (cc_->wants_rtt_samples() && f.data_bytes() > 0) cc_tx_record(f.seq, f.data_bytes(), is_retransmission);
    // Linux `__tcp_transmit_skb`: the departure time is at least now, the rate sampler stamps
    // the packet, and `tcp_update_skb_after_send` moves the departure time of the next one.
    std::uint64_t prior_wstamp = 0;
    if (rate_on_ && f.data_bytes() > 0) {
        prior_wstamp = sk_.wstamp_ns;
        sk_.wstamp_ns = std::max(sk_.wstamp_ns, now_ns());
        if (is_retransmission) {
            const std::uint32_t before = rate_.retrans_out();
            rate_.on_send(f.seq, f.seq + f.data_bytes(), now_us(), true);
            if (rate_.retrans_out() > before) rate_ack_rtx_ += rate_.retrans_out() - before;
        } else {
            rate_.on_send(f.seq, f.seq + f.data_bytes(), now_us(), false);
        }
        ++data_segs_out_;
        pacing_after_send(f.data_bytes(), prior_wstamp);
    }
    if (prr_active_) prr_.bytes_sent(f.data_bytes());
    f.src_port = tcb_->local_port;
    f.dest_port = tcb_->rem_port;
    f.local_key = tcb_->local_key;
    f.remote_key = tcb_->remote_key;
    if ((f.flags & flag::ack) != 0) {
        f.ack = syn_rcvd_flag_ ? rcv_nxt_ : irs_ + 1;
        last_ack_sent_ = f.ack;
    }
    f.rcv_win = std::min<std::uint32_t>(rcv_wnd_ >> rcv_scale_, kMaxWindowUnscaled);
    if (ts_active_) {
        f.set_option(opt::timestamps);
        const double tick = p_.timestamp_clock_tick_ms / 1000.0;
        f.ts_value = static_cast<std::uint32_t>((now() - conn_start_).seconds() / (tick > 0 ? tick : 1.0));
        f.ts_echo = ts_recent_;
    }
    if (sack_active_ && !sack_list_.empty() && (f.flags & flag::syn) == 0) {
        const std::uint32_t max_blocks = ts_active_ ? kSackMaxBlocks - 1 : kSackMaxBlocks;
        f.set_option(opt::sack);
        for (std::size_t i = 0; i < sack_list_.size() && i < max_blocks; ++i) f.sack.push_back(sack_list_[i]);
    }
    // The FIN rule of the reference's single segment-output procedure, which this function is:
    // a ZERO-LENGTH segment offered one past an unacknowledged FIN of ours - a pure
    // acknowledgement built after our own FIN went out and before the peer acknowledged it - is
    // turned back into a RETRANSMISSION of that FIN. The FIN flag goes on, the sequence number
    // goes back to SND.FIN_SEQ and the segment occupies one sequence number again, so the two
    // models put the same sequence number on the wire for the last segment of a close that
    // crosses. SND.NXT is deliberately NOT touched: it already counts the FIN's byte (see
    // `send_fin_segment`), and the reference's own call sites pass `&snd_nxt` and get
    // `seq + seg_len` = the same value back.
    //
    // The other half of the rule - a segment that REACHES the FIN's sequence number carries the
    // FIN with it - lives in the callers (`send_data` with `with_fin`, `send_fin_segment`),
    // because they also own the send sequence variables the piggyback moves.
    //
    // This is a deviation from the RFCs and we take it on purpose, because parity with the
    // reference model is this project's goal: RFC 793 section 3.9 and RFC 9293 section 3.10.7.4
    // prescribe `<SEQ=SND.NXT><ACK=RCV.NXT><CTL=ACK>` here, i.e. a pure ACK one past the FIN.
    // Both segments are legal on the wire and both acknowledge the same RCV.NXT, but they carry
    // different sequence numbers, which `TCP Connection.Sent Segment Sequence Number` shows.
    // sim/docs/tcp.md issue 16 and sim/docs/spec-tcp.md section 13 item 22 state both behaviours.
    if ((f.flags & flag::rst) == 0 && snd_fin_valid_ && !fin_acked_ && f.data_len == 0 &&
        f.seq == snd_fin_seq_ + 1) {
        f.flags |= flag::fin;
        f.seq = snd_fin_seq_;
        f.data_len = 1;
        fin_sent_ = true;
    }
    if ((tcb_->ecn_status & ecn::send_ece) != 0) f.flags |= flag::ece;
    if ((tcb_->ecn_status & ecn::send_cwr) != 0 && f.data_bytes() > 0) {
        f.flags |= flag::cwr;
        tcb_->ecn_status &= ~ecn::send_cwr;
        tcb_->ecn_status |= ecn::cwr_sent;
    }
    auto seg = create_segment(f, std::move(data));
    if (!seg) return;
    (void)op_pk_stamp(*seg);
    auto req = op_ici_create(kEncapReqIci);
    if (!req) {
        (void)op_pk_destroy(*seg);
        return;
    }
    const bool ecn_capable = (tcb_->ecn_status & ecn::supported) != 0;
    (void)req->set_string("dest_addr", tcb_->rem_addr.to_string());
    (void)req->set_string("src_addr", tcb_->local_addr.to_string());
    (void)req->set_int("Type of Service", tcb_->type_of_service < 0 ? 0 : tcb_->type_of_service);
    (void)req->set_int("vrf_index", tcb_->routing_instance);
    (void)req->set_int("ECN", ecn_capable && f.data_bytes() > 0 && !is_retransmission ? 1 : 0);
    (void)op_ici_install(*req);
    (void)op_pk_send_forced(std::move(*seg), TCPC_OUTSTRM_NETWORK);
    (void)op_ici_install(std::nullopt);
    (void)op_ici_destroy(*req);
    if (cs()) {
        stat_write(cs()->snd_seq, static_cast<double>(f.seq));
        stat_write(cs()->snd_ack, static_cast<double>(f.ack));
    }
    // MEASURED (finding T8): `tcp_seg_send_ext` splits on `if (data_pk_ptr == OPC_NIL)`
    // (`tcp_conn_v3.pr.c:3369`). The ACK branch above it cancels a pending delayed-ACK timer for
    // ANY segment carrying the ACK flag (`:3327`, `:3336-3339`), but the counter of segments
    // received without sending an acknowledgement is reset only in the DATA branch
    // (`:3378-3393`, the reset at `:3386`, with its own timer cancel at `:3389-3392`). A pure ACK
    // built by any other path -- the immediate duplicate ACK for an out-of-order segment
    // (`:4242`), the one for completely overlapping data (`:3935`) -- therefore leaves the
    // counter standing, and so does a dataless SYN or FIN. Ours reset it for every ACK-bearing
    // segment, which restarted the segment count of the `Segment/Clock Based` scheme on each of
    // those. The counter's only other reset sites are `tcp_timeout_delay_ack` (`:3005-3008`,
    // guarded on the scheme) and `tcp_seg_and_timer_based_ack_schedule` itself when it sends the
    // dataless ACK (`:5653-5659`).
    if ((f.flags & flag::ack) != 0) (void)op_ev_cancel_if_pending(ack_evh_);
    if (f.data_bytes() > 0) {
        (void)op_ev_cancel_if_pending(ack_evh_);
        segs_since_ack_ = 0;
    }
}

std::uint32_t TcpConn::send_data(Seq start, std::uint32_t len, SendKind kind, bool with_fin) {
    const bool new_data = kind == SendKind::new_data;
    SegFields f;
    f.seq = start;
    f.flags = flag::ack;
    f.data_len = len;
    if (new_data && unsent_bytes() == len) f.flags |= flag::psh;
    if (with_fin) {
        // `Send FIN with Data`: the FIN rides on the last data segment instead of going out
        // separately.
        f.flags |= flag::fin;
        ++f.data_len;
        fin_sent_ = true;
    }
    if (seq_gt(snd_up_, start)) {
        f.flags |= flag::urg;
        // MEASURED (finding T13): the reference writes the raw state variable --
        // `tcp_seg_fd_ptr->urgent_pointer = snd_up` (`tcp_conn_v3.pr.c:3409`) -- so the field is
        // an absolute sequence number, not an offset from SEG.SEQ, and it is not clipped to the
        // segment. `snd_up` is "the sequence number of the last byte of urgent data" (`:483`,
        // assigned `snd_nxt + unsent - 1` at `:3179`); our `snd_up_` is that plus one, so the
        // value the reference puts on the wire is `snd_up_ - 1`. The receiver reads it back as a
        // sequence number (`:3827-3831`).
        f.urgent_pointer = snd_up_ - 1;
    }
    std::vector<DataPiece> data;
    collect_data(start, len, data);
    // MEASURED (finding T2): the two send paths arm the RTT measurement on DIFFERENT bytes,
    // because the arm sits on a different side of the send in each. `tcp_snd_buf_process` arms it
    // at `:4890-4894`, ABOVE its `tcp_seg_send_ext (data_pkt_ptr, snd_nxt, flags, &snd_nxt)` at
    // `:4909`, so new data is timed on the segment's FIRST byte. `tcp_una_buf_process` arms it at
    // `:4774-4779`, BELOW its send at `:4734`, and `tcp_seg_send_ext` writes
    // `*next_seq = seq + seg_len`, so a retransmission out of the unacknowledged buffer is timed
    // on the byte PAST it. This module armed both on the first byte, which makes a resent
    // segment's own acknowledgement complete the measurement - one ACK early, and a sample
    // shorter than the reference's by a whole segment's worth of the path.
    if (new_data) rtt_start_if_idle(start);
    if (new_data) {
        if (snd_max_ == snd_una_) cc_->cwnd_event(sync_sk(), cc::CaEvent::tx_start);
        // Idle restart (RFC 2581 section 4.1).
        // Linux's `tcp_slow_start_after_idle_check` skips an algorithm with `cong_control`.
        if (snd_nxt_ == snd_una_ && last_snd_time_.ps() != 0 && !cc_->has_cong_control() &&
            (now() - last_snd_time_).seconds() > current_rto_) {
            cc_->cwnd_event(sync_sk(), cc::CaEvent::cwnd_restart);
            sk_.ssthresh = std::max(sk_.cwnd, sk_.ssthresh);
            sk_.cwnd = initial_window_;
            write_cwnd();
        }
        const std::uint32_t consumed = len + (with_fin ? 1u : 0u);
        snd_max_ = seq_max(snd_max_, start + consumed);
        snd_nxt_ = start + consumed;
        // Linux `tcp_cwnd_validate`, for `cc::is_cwnd_limited`.
        const std::uint32_t flight = unack_bytes();
        const bool limited = static_cast<std::uint64_t>(flight) + snd_mss_ > sk_.cwnd;
        if (!seq_lt(snd_una_, sk_.cwnd_usage_seq) || limited || (!sk_.is_cwnd_limited && flight > sk_.max_in_flight)) {
            sk_.is_cwnd_limited = limited;
            sk_.max_in_flight = flight;
            sk_.cwnd_usage_seq = snd_nxt_;
        }
        if (sack_active_ && in_sack_recovery()) pipe_ += len;
    } else {
        snd_nxt_ = seq_max(snd_nxt_, start + len);
        // Finding T2: the reference's `rtt_seq = snd_nxt` is the byte past the resent segment,
        // because its own send has just written `snd_nxt = seq + seg_len`; ours keeps the larger
        // of the two, so the byte is named directly.
        rtt_start_if_idle(start + len);
    }
    last_snd_time_ = now();
    send_segment(f, std::move(data), !new_data);
    write_flight();
    return len;
}

void TcpConn::send_fin_segment() {
    SegFields f;
    f.seq = snd_fin_seq_;
    f.flags = flag::ack | flag::fin;
    f.data_len = 1;
    fin_sent_ = true;
    snd_max_ = seq_max(snd_max_, snd_fin_seq_ + 1);
    snd_nxt_ = seq_max(snd_nxt_, snd_fin_seq_ + 1);
    last_snd_time_ = now();
    rtt_start_if_idle(f.seq);
    send_segment(f, {}, false);
    // MEASURED (finding T16): every site at which the reference arms a retransmission timer for a
    // FIN refuses to touch one that is already pending. `tcp_fin_send` arms only inside
    // `if ((op_ev_valid (retrans_evh) == OPC_FALSE) || (op_ev_pending (retrans_evh) == OPC_FALSE))`
    // (`tcp_conn_v3.pr.c:5866-5873`); the FIN that `tcp_una_buf_process` sends goes through
    // `tcp_retrans_timeout_check_and_schedule` (`:4810`), whose whole body is inside the same test
    // on BOTH timers (`:7826-7827`); and the separate FIN in `tcp_snd_buf_process` (`:4945-4962`)
    // arms nothing at all, because it leaves `seg_sent_flag` false (`:4913`) and so skips `:4967`.
    // Ours cancelled a pending RTO and re-armed it from the FIN's send time, pushing the
    // retransmission of unacknowledged data out by up to one timer period. The other arming sites
    // are faithful: `tcp_syn_send` (`:5942-5947`), `tcp_retrans_timer_reset` (`:2057-2087`) and
    // `tcp_conn_retrans_timeout_schedule` (`:2723-2727`) do clear and re-arm, and
    // `tcp_timeout_persist` (`:3100`) arms with none pending.
    if (!op_ev_pending(retrans_evh_).value_or(false)) arm_retrans_timer();
}

void TcpConn::send_pure_ack() {
    SegFields f;
    f.seq = snd_nxt_;
    f.flags = flag::ack;
    f.data_len = 0;
    if (snd_una_ == iss_ && !syn_acked_) {
        // The SYN is still unacknowledged: resend it with the ACK.
        send_syn(true);
        return;
    }
    ack_needed_ = false;
    send_segment(f, {}, true);
}

void TcpConn::send_syn(bool with_ack) {
    if (!tcb_) return;
    if (p_.mss == TCPC_MSS_AUTO_ASSIGNED && snd_mss_ == 0) mss_auto_assign();
    // A connection opened passively has no send sequence space yet: `init_enter` only chooses an
    // ISS for an active open. The arcs LISTEN -> SYN_SENT (SEND / OPEN_ACTIVE) get here first,
    // so choose it now instead of sending a SYN at sequence number 0.
    if (!with_ack && !snd_seq_valid_) {
        if (p_.mss == TCPC_MSS_AUTO_ASSIGNED) mss_auto_assign();
        reset_snd_seq_state(choose_iss());
    }
    SegFields f;
    f.seq = iss_;
    f.flags = flag::syn | (with_ack ? flag::ack : 0u);
    f.data_len = 1;
    f.set_option(opt::mss);
    f.mss = snd_mss_;
    const bool first_syn_of_active = !with_ack && !passive_;
    // Finding T9: an option goes on a SYN-ACK only if the SYN it answers carried it. The
    // reference has two independent guards for that. The option test itself is
    // `attribute == ENABLED && (!(flags & ACK) || <option>_rcvd)` (`tcp_conn_v3.pr.c:3435`
    // for the window scale, :3467 for SACK-permitted), so a SYN-ACK additionally needs the
    // receive flag; and the per-connection attribute has by then been rewritten while the
    // incoming SYN was processed - to ENABLED if the peer offered the option, to DISABLED if it
    // did not (:9712 / :9731 for timestamps, :9757 / :9792 for SACK), which is what makes the
    // timestamp test at :3486-3500 (`conn_supports_ts == ENABLED`) a peer-offered test too.
    const bool answering_offer = !with_ack;
    const bool scale_offer = (p_.window_scaling == OptStatus::enabled ||
                              (p_.window_scaling == OptStatus::passive && !first_syn_of_active)) &&
                             (answering_offer || scale_rcvd_);
    if (scale_offer) {
        std::uint32_t s = 0;
        while (s < kMaxWindowScale && (static_cast<std::uint64_t>(kMaxWindowUnscaled) << s) < rcv_buff_) ++s;
        requested_rcv_scale_ = s;
        f.set_option(opt::window_scale);
        f.window_scale = s;
        scale_sent_ = true;
        if (!with_ack) rcv_scale_ = 0;  // becomes effective once the peer's option is seen
    }
    const bool sack_offer =
        (p_.sack == OptStatus::enabled || (p_.sack == OptStatus::passive && !first_syn_of_active)) &&
        (answering_offer || sack_permit_rcvd_);
    if (sack_offer) {
        f.set_option(opt::sack_permitted);
        sack_permit_sent_ = true;
    }
    const bool ts_offer = (p_.timestamp == OptStatus::enabled ||
                           (p_.timestamp == OptStatus::passive && !first_syn_of_active)) &&
                          (answering_offer || ts_rcvd_);
    if (ts_offer) {
        f.set_option(opt::timestamps);
        f.ts_value = static_cast<std::uint32_t>(conn_start_.seconds());
        f.ts_echo = ts_active_ ? ts_recent_ : 0;
        ts_sent_ = true;
    }
    if ((p_.ecn == OptStatus::enabled || cc_->needs_ecn()) && !with_ack) {
        f.flags |= flag::ece | flag::cwr;
        tcb_->ecn_status |= ecn::supported;
    } else if (with_ack && (tcb_->ecn_status & ecn::supported) != 0) {
        f.flags |= flag::ece;
    }
    if (rcv_wnd_ == 0) rcv_wnd_ = rcv_buff_;
    // The SYN's window field is never scaled.
    const std::uint32_t saved_scale = rcv_scale_;
    rcv_scale_ = 0;
    // A SYN is not timed for the round-trip estimate (only data segments are). The rate sampler
    // takes Linux's handshake RTT from the first transmission only (Karn).
    last_snd_time_ = now();
    ++handshake_tx_;
    if (rate_on_) {
        ++syn_tx_count_;
        syn_tx_time_ = now();
    }
    send_segment(f, {}, false);
    rcv_scale_ = saved_scale;
    arm_retrans_timer();
}

void TcpConn::send_rst(Seq seq) {
    SegFields f;
    f.seq = seq;
    f.flags = flag::rst;
    f.data_len = 0;
    send_segment(f, {}, true);
}

void TcpConn::ack_schedule() {
    if (!ack_needed_) return;
    ack_needed_ = false;
    if (p_.delayed_ack == DelayedAckMode::segment_and_clock) {
        ++segs_since_ack_;
        if (segs_since_ack_ >= static_cast<int>(p_.max_ack_segments)) {
            segs_since_ack_ = 0;
            (void)op_ev_cancel_if_pending(ack_evh_);
            ack_needed_ = true;
            send_pure_ack();
            return;
        }
    }
    if (op_ev_pending(ack_evh_).value_or(false)) return;
    if (max_ack_delay_ == SimTime{}) {
        ack_needed_ = true;
        send_pure_ack();
        return;
    }
    auto g = gate_;
    auto h = op_intrpt_schedule_call(fast_fire(max_ack_delay_), kTimerAck,
                                    [g](void*) {
                                        if (g->self) g->self->on_ack_timeout();
                                    },
                                    nullptr);
    if (h) ack_evh_ = *h;
}

void TcpConn::process_send_buffers() {
    if (!tcb_) return;
    if (fast_retrans_this_event_) {
        send_delay_stats(unsent_bytes() > 0);
        return;
    }
    // Finding T5: the reference takes this once per event, in `tcp_snd_data_process`
    // (`tcp_conn_v3.pr.c:4370`) after the same fast-retransmit early return, and hands it down
    // to the send loop as `unacked_data_exist`. The `Per-Send` Nagle mode tests that snapshot
    // (:5287-5294) while `Enabled_RFC` tests the live `snd_nxt > snd_una`.
    unacked_before_send_ = seq_lt(snd_una_, snd_nxt_);
    const std::uint32_t before = unsent_bytes();
    bool sent = false;
    if (sack_active_ && in_sack_recovery()) {
        sack_retransmit_loop();
        sent = true;
    } else if (seq_lt(snd_nxt_, snd_max_)) {
        // Go-back-N after a timeout: retransmit from the already-sent data.
        while (seq_lt(snd_nxt_, snd_max_)) {
            if (pacing_blocked()) break;
            const std::uint32_t win = std::min<std::uint32_t>(snd_wnd_, sk_.cwnd);
            const Seq limit = snd_una_ + win;
            if (!seq_gt(limit, snd_nxt_)) break;
            std::uint32_t len = std::min<std::uint32_t>(seq_len(limit, snd_nxt_), snd_mss_);
            len = std::min<std::uint32_t>(len, seq_len(snd_max_, snd_nxt_));
            if (len == 0) break;
            send_data(snd_nxt_, len, SendKind::resend);
            retrans_stat_write();  // T17: the reference counts inside the resend loop
            sent = true;
        }
    }
    if (!fin_sent_ && seq_geq(snd_nxt_, snd_max_)) {
        std::uint32_t size = 0;
        // Linux `tcp_write_xmit` tests the pacing release time first, whenever there is data to
        // send, before the window test.
        while (!(unsent_bytes() > 0 && pacing_blocked()) && (size = next_seg_size()) > 0) {
            const bool piggyback_fin = p_.send_fin_with_data && snd_fin_valid_ && !fin_sent_ &&
                                       snd_max_ + size == snd_fin_seq_;
            send_data(snd_max_, size, SendKind::new_data, piggyback_fin);
            sent = true;
            if (piggyback_fin) break;
        }
        if (snd_fin_valid_ && !fin_sent_ && snd_nxt_ == snd_fin_seq_ && unsent_bytes() == 0) {
            send_fin_segment();
            sent = true;
        }
    }
    if (sent && !op_ev_pending(retrans_evh_).value_or(false) &&
        !op_ev_pending(max_retrans_evh_).value_or(false) && seq_lt(snd_una_, snd_max_)) {
        // Finding T10: the reference's `tcp_retrans_timeout_check_and_schedule`
        // (`tcp_conn_v3.pr.c:7814-7852`) publishes the RTO in use every time it arms the timer
        // after a segment went out, whatever the value is. Its other arming paths
        // (`tcp_retrans_timer_reset` :2042, `tcp_conn_retrans_timeout_schedule` :2715) do not,
        // so this is the only arming site that writes.
        if (cs()) stat_write(cs()->rto, current_rto_);
        arm_retrans_timer();
    }
    unsent_shrank_ = unsent_bytes() < before;
    send_delay_stats(unsent_bytes() > 0);
}

// Finding T18. The reference has TWO publishers. `tcp_seg_send_delay_stat_record`
// (tcp_conn_v3.pr.c:7774-7810) is the retransmission paths' (`:2708` timeout, `:2978` fast,
// `:6147` SYN resend, `:7974` New Reno): flight size, then each of the three stopwatches written
// and reset if it is running, with no test on whether the send buffer shrank and no arming.
void TcpConn::send_delay_stat_record() {
    ConnStats* s = cs();
    if (!s) return;
    stat_write(s->flight, static_cast<double>(unack_bytes()));
    const SimTime t = now();
    if (nagle_watch_ != SimTime::max()) {
        stat_write(s->delay_nagle, (t - nagle_watch_).seconds());
        nagle_watch_ = SimTime::max();
    }
    if (rcvwnd_watch_ != SimTime::max()) {
        stat_write(s->delay_rcvwnd, (t - rcvwnd_watch_).seconds());
        rcvwnd_watch_ = SimTime::max();
    }
    if (cwnd_watch_ != SimTime::max()) {
        stat_write(s->delay_cwnd, (t - cwnd_watch_).seconds());
        cwnd_watch_ = SimTime::max();
    }
}

void TcpConn::send_delay_stats(bool data_left) {
    ConnStats* s = cs();
    if (!s) return;
    const SimTime t = now();
    if (unsent_shrank_) {
        if (cwnd_watch_ != SimTime::max()) {
            stat_write(s->delay_cwnd, (t - cwnd_watch_).seconds());
            cwnd_watch_ = SimTime::max();
        }
        if (rcvwnd_watch_ != SimTime::max()) {
            stat_write(s->delay_rcvwnd, (t - rcvwnd_watch_).seconds());
            rcvwnd_watch_ = SimTime::max();
        }
    }
    if (!data_left) return;
    // Finding T7, window half: the two window stopwatches are armed only on an event during which
    // the send buffer actually SHRANK. In the reference the whole arming block sits inside
    // `if (new_buffer_size < old_snd_buf_size)` (`tcp_conn_v3.pr.c:4426-4482`), so an event that
    // sent nothing -- a pure ACK that did not open the window, a timer that found the window
    // still shut -- starts no clock, and the delay is measured from the last productive event
    // rather than from the first blocked one. The `new_buffer_size > 0.0` test inside it is the
    // `data_left` argument above.
    //
    // The Nagle stopwatch is not written here at all: the reference arms and writes it inside the
    // segment-size decision (`:5290-5316`), which is where `next_seg_size` now does it. This block
    // has no Nagle test of any kind -- the "do not arm the window clocks while Nagle is the
    // reason" early return that used to stand above is not in `:4426-4482` and is gone with it.
    if (!unsent_shrank_) return;
    if (sk_.cwnd < snd_wnd_) {
        if (cwnd_watch_ == SimTime::max()) cwnd_watch_ = t;
    } else if (sk_.cwnd > snd_wnd_) {
        if (rcvwnd_watch_ == SimTime::max()) rcvwnd_watch_ = t;
    } else {
        if (cwnd_watch_ == SimTime::max()) cwnd_watch_ = t;
        if (rcvwnd_watch_ == SimTime::max()) rcvwnd_watch_ = t;
    }
}

// ---- timers --------------------------------------------------------------------------------------

SimTime TcpConn::slow_fire(SimTime timeout) const {
    const SimTime g = p_.granularity();
    const SimTime t = now();
    if (g == SimTime{}) return t + timeout;
    const std::int64_t gp = g.ps();
    const std::int64_t tick_start = ceil_div(t.ps(), gp) * gp;
    const std::int64_t expiry = tick_start + timeout.ps();
    return SimTime::from_ps(ceil_div(expiry, gp) * gp);
}

SimTime TcpConn::fast_fire(SimTime period) const {
    const SimTime t = now();
    if (period == SimTime{}) return t;
    const std::int64_t d = period.ps();
    std::int64_t next = ceil_div(t.ps(), d) * d;
    if (next - t.ps() < 1'000'000'000) next = t.ps() + d;  // within 1 ms of now
    return SimTime::from_ps(next);
}

int TcpConn::slow_ticks(SimTime base, SimTime t) const {
    const SimTime g = p_.granularity();
    if (g == SimTime{}) return -1;
    const std::int64_t gp = g.ps();
    const std::int64_t next_after_base = ceil_div(base.ps(), gp);
    const std::int64_t prev_before_now = floor_div(t.ps(), gp);
    if (next_after_base - prev_before_now > 0) return 0;
    if (prev_before_now == next_after_base) return 1;
    return static_cast<int>(prev_before_now - next_after_base) + 1;
}

void TcpConn::arm_retrans_timer() {
    if (op_ev_pending(max_retrans_evh_).value_or(false)) return;
    (void)op_ev_cancel_if_pending(retrans_evh_);
    const SimTime fire = slow_fire(SimTime::from_seconds(current_rto_));
    const std::int64_t max_attempts = use_data_limits_ ? p_.retrans.data_attempts : p_.retrans.connect_attempts;
    const double max_interval = use_data_limits_ ? p_.retrans.data_interval : p_.retrans.connect_interval;
    auto g = gate_;
    const bool limit_by_attempts = p_.retrans.mode == RetransLimitMode::attempts_based && max_attempts >= 0 &&
                                   attempts_ + 1 > max_attempts;
    bool limit_by_interval = false;
    SimTime interval_fire = fire;
    if (p_.retrans.mode == RetransLimitMode::time_based && max_interval >= 0 && trans_start_ != SimTime::max()) {
        interval_fire = trans_start_ + SimTime::from_seconds(max_interval);
        limit_by_interval = fire > interval_fire;
    }
    if (limit_by_attempts || limit_by_interval) {
        const SimTime at = limit_by_interval ? interval_fire : fire;
        auto h = op_intrpt_schedule_call(at, kTimerMaxRetrans,
                                         [g](void*) {
                                             if (g->self) g->self->on_max_retrans_timeout();
                                         },
                                         nullptr);
        if (h) max_retrans_evh_ = *h;
        return;
    }
    auto h = op_intrpt_schedule_call(fire, kTimerRetrans,
                                     [g](void*) {
                                         if (g->self) g->self->on_retrans_timeout();
                                     },
                                     nullptr);
    if (h) retrans_evh_ = *h;
}

void TcpConn::cancel_retrans_timer() { (void)op_ev_cancel_if_pending(retrans_evh_); }

void TcpConn::reset_retrans_on_ack() {
    const bool had = op_ev_pending(retrans_evh_).value_or(false) || op_ev_pending(max_retrans_evh_).value_or(false);
    if (had) {
        backoff_ = 1;
        attempts_ = 0;
        trans_start_ = SimTime::max();
        (void)op_ev_cancel_if_pending(retrans_evh_);
        (void)op_ev_cancel_if_pending(max_retrans_evh_);
    }
    if (seq_lt(snd_una_, snd_max_) && !op_ev_pending(retrans_evh_).value_or(false) &&
        !op_ev_pending(max_retrans_evh_).value_or(false))
        arm_retrans_timer();
}

void TcpConn::start_persist_timer() {
    auto g = gate_;
    auto h = op_intrpt_schedule_call(slow_fire(SimTime::from_seconds(p_.persistence_timeout)), kTimerPersist,
                                     [g](void*) {
                                         if (g->self) g->self->on_persist_timeout();
                                     },
                                     nullptr);
    if (h) persist_evh_ = *h;
}

void TcpConn::cancel_timers() {
    (void)op_ev_cancel_if_pending(retrans_evh_);
    (void)op_ev_cancel_if_pending(max_retrans_evh_);
    (void)op_ev_cancel_if_pending(ack_evh_);
    (void)op_ev_cancel_if_pending(persist_evh_);
    (void)op_ev_cancel_if_pending(time_wait_evh_);
    (void)op_ev_cancel_if_pending(pace_evh_);
}

void TcpConn::on_ack_timeout() {
    if (shared_ && shared_->node_failed) return;
    segs_since_ack_ = 0;
    ack_needed_ = true;
    send_pure_ack();
}

void TcpConn::on_persist_timeout() {
    if (shared_ && shared_->node_failed) return;
    if (unsent_bytes() > 0) {
        send_data(snd_max_, 1, SendKind::new_data);
        arm_retrans_timer();
    } else if (!fin_sent_ && snd_wnd_ == 0) {
        start_persist_timer();
    }
}

void TcpConn::on_max_retrans_timeout() {
    if (shared_ && shared_->node_failed) return;
    log("maximum retransmission limit reached: aborting");
    if (shared_) stat_write(shared_->stats.aborts_rst_sent, 1);
    send_rst(snd_max_);
    conn_abort(false);
}

void TcpConn::on_retrans_timeout() {
    if (shared_ && shared_->node_failed) return;
    if (rate_on_) rate_.mark_all_lost();  // Linux tcp_enter_loss -> tcp_timeout_mark_lost
    last_snd_time_ = now();
    dup_ack_cnt_ = 0;
    prr_active_ = false;
    if (sack_active_) {
        scoreboard_clear(false);
        pipe_ = 0;
    }
    // Finding T12: the reference's `op_stat_write (sacked_data, 0.0)` sits OUTSIDE the
    // `if (SACK_PERMITTED)` that clears the scoreboard - `tcp_timeout_retrans`
    // (`tcp_conn_v3.pr.c:2527-2538`) and the SYN-ACK resend (:5995-6007) both write it on every
    // timeout, SACK or not. `tcp_scoreboard_clear` (:6430-6470) writes nothing itself, so this
    // is the single sample either way. The handle is registered for every connection
    // (:7740-7744, gated only on `conn_id < sacked_data_stat_dim_size`), so a Reno or Tahoe
    // connection carries the series too; because the series reduces to a max-value square wave,
    // its mere presence is the difference.
    if (cs()) stat_write(cs()->sacked, 0.0);
    retrans_stat_write();
    ++attempts_;
    if (attempts_ == 1) trans_start_ = now() - SimTime::from_seconds(current_rto_);
    // RFC 6582 section 3.2 step 4 records `recover` after a timeout; the reference does not
    // under New Reno (finding T15). An algorithm behind the hook takes the RFC's rule.
    if (flavour_ != Flavour::new_reno || cc_->id() != cc::Algorithm::reference) snd_recover_ = snd_max_;
    // The reference recomputes the threshold on every timeout. Linux's `tcp_enter_loss` does it
    // only when the connection was not already reducing (state <= Disorder), so a second
    // timeout does not compute it from the one-segment window the first one left.
    // An algorithm behind the hook is not asked before it is initialised: a handshake timeout
    // leaves nothing behind, `cc_start` resets the window (Linux has no such call on the
    // passive side, whose handshake lives in a request socket).
    if (cc_->id() == cc::Algorithm::reference ||
        (cc_inited_ && (sk_.ca_state == cc::CaState::open || sk_.ca_state == cc::CaState::disorder))) {
        sk_.ssthresh = cc_->ssthresh(sync_sk(), unack_bytes());
        cc_->cwnd_event(sk_, cc::CaEvent::loss);
    }
    sk_.cwnd = snd_mss_;
    set_ca_state(cc::CaState::loss);
    write_cwnd();

    // One segment from the head of the unacknowledged data; a SYN or FIN if there is none.
    const std::uint32_t pending = unack_bytes();
    std::uint32_t len = 0;
    bool syn = false, fin = false;
    if (!syn_acked_ && snd_una_ == iss_) {
        syn = true;
    } else if (pending > 0) {
        const std::uint32_t data_pending = fin_sent_ ? seq_len(snd_fin_seq_, snd_una_) : pending;
        len = std::min<std::uint32_t>(data_pending, snd_mss_);
        if (len == 0 && fin_sent_) fin = true;
    }
    if (syn) {
        backoff_ *= 2;
        current_rto_ = std::min(2 * current_rto_, p_.rto_max);
        if (cs()) stat_write(cs()->rto, current_rto_);
        send_syn(syn_rcvd_flag_ && passive_);
        return;
    }
    // Stop timing a segment inside the resent range; with Karn's algorithm stop timing always.
    if ((rtt_active_ && seq_geq(rtt_seq_, snd_una_)) || p_.karn) rtt_active_ = false;
    SegFields f;
    f.seq = snd_una_;
    f.flags = flag::ack;
    if (fin) {
        f.flags |= flag::fin;
        f.data_len = 1;
        fin_sent_ = true;
    } else {
        f.data_len = len;
        // Finding T6: the reference's timeout path (`tcp_conn_v3.pr.c:2628-2645`) pushes a
        // short segment, and an MSS-sized one only when the retransmission buffer holds
        // exactly one MSS (`una_buf_size == snd_mss*8`) AND the unsent buffer is empty
        // (`op_sar_buf_size (snd_buf) == 0.0`). In a bulk transfer whose send buffer has
        // drained that is the LAST retransmission only, not all of them.
        const std::uint32_t una_data = fin_sent_ ? seq_len(snd_fin_seq_, snd_una_) : unack_bytes();
        if (len < snd_mss_ || (len == snd_mss_ && una_data == snd_mss_ && unsent_bytes() == 0))
            f.flags |= flag::psh;
        if (seq_gt(snd_up_, snd_una_)) {
            f.flags |= flag::urg;
            f.urgent_pointer = snd_up_ - 1;  // finding T13: absolute, as at `tcp_conn_v3.pr.c:3409`
        }
    }
    std::vector<DataPiece> data;
    if (!fin) collect_data(snd_una_, len, data);
    snd_nxt_ = snd_una_ + (fin ? 1u : len);
    max_retrans_seq_ = snd_nxt_ - 1;
    send_segment(f, std::move(data), true);
    backoff_ *= 2;
    current_rto_ = std::min(2 * current_rto_, p_.rto_max);
    if (cs()) stat_write(cs()->rto, current_rto_);
    arm_retrans_timer();
    send_delay_stat_record();  // T18; it writes the flight size itself
}

// ---- RTT and congestion control -------------------------------------------------------------------

void TcpConn::rtt_start_if_idle(Seq seq) {
    if (rtt_active_) return;
    rtt_active_ = true;
    rtt_seq_ = seq;
    rtt_base_ = now();
}

// A timestamp of an acceptable segment becomes the value we echo (RFC 1323 with the Stevens
// vol. 2 fix: it must not be older than the one we hold and must not be ahead of what we have
// already acknowledged).
void TcpConn::ts_process(const SegFields& f) {
    if (!ts_active_ || !f.option(opt::timestamps)) return;
    if (seq_geq(f.ts_value, ts_recent_) && seq_leq(f.seq, last_ack_sent_)) ts_recent_ = f.ts_value;
}

void TcpConn::rtt_update(const SegFields& f) {
    if (!rtt_active_ || !seq_lt(rtt_seq_, f.ack)) return;
    const bool timestamped = ts_active_ && f.option(opt::timestamps);
    // Both measurement sources differ only in *when* the measurement started: the time the
    // segment was sent, or the clock value the peer echoed back. The elapsed time itself is
    // always taken with the slow-timer granularity, so a timestamped sample is a multiple of the
    // granularity too.
    SimTime start = rtt_base_;
    if (timestamped) {
        // Timestamps: every acknowledgement of new data is measured (the measurement is never
        // switched off) and Karn does not apply.
        const double tick = p_.timestamp_clock_tick_ms / 1000.0;
        const double start_s = static_cast<double>(f.ts_echo) * tick + conn_start_.seconds();
        start = SimTime::from_seconds(start_s);
    }
    const int ticks = slow_ticks(start, now());
    double rtt = ticks < 0 ? (now() - start).seconds() : static_cast<double>(ticks) * p_.timer_granularity;
    if (rtt < 0) rtt = 0;
    if (!timestamped) rtt_active_ = false;
    const double err = rtt - srtt_;
    srtt_ += p_.rtt_gain * err;
    rttvar_ += p_.deviation_gain * (std::abs(err) - rttvar_);
    double rto = srtt_ + p_.deviation_coefficient * rttvar_;
    rto = std::clamp(rto, p_.rto_min, p_.rto_max);
    const bool karn_skip = p_.karn && !ts_active_ && seq_leq(rtt_seq_, max_retrans_seq_);
    // Finding T10: once Karn's gate lets the measurement through, the reference assigns the new
    // RTO and publishes it on every measurement (`tcp_rtt_measurements_update`,
    // `tcp_conn_v3.pr.c:1531-1547`) - there is no "only when it changed" test there. At an
    // operating point whose computed RTO is clamped to `rto_min` on every sample, that is one
    // sample per measurement against one in total.
    if (!karn_skip) {
        current_rto_ = rto;
        if (cs()) stat_write(cs()->rto, current_rto_);
    }
    if (cs()) {
        stat_write(cs()->srtt, srtt_);
        stat_write(cs()->rttdev, rttvar_);
    }
}

// New Reno's partial-ACK arithmetic (inflation, deflation, partial-ACK resend, exit clamp).
// The reference applies it whenever SND.UNA is below `snd_recover`: after a timeout (finding
// T15, where it wraps the window) and in a SACK recovery too, where a cumulative ACK that fills
// several holes acknowledges more than the window and wraps it the same way. Behind the hook it
// applies in a non-SACK Recovery only: a timeout puts the connection in Loss, as in Linux, where
// none of it exists, and a SACK recovery is governed by the pipe (RFC 6675) with the window at
// ssthresh, which is what the SACK branch of the fast retransmit already sets.
bool TcpConn::newreno_arith() const {
    if (prr_active_) return false;
    return cc_->id() == cc::Algorithm::reference || (sk_.ca_state == cc::CaState::recovery && !sack_active_);
}

// One acknowledgement of a PRR recovery after the one that entered it.
void TcpConn::prr_ack(std::uint32_t delivered, bool dupack, bool safe) {
    cc::RecoveryState st{sk_.cwnd, sk_.ssthresh, snd_mss_, static_cast<std::uint32_t>(std::max<std::int64_t>(pipe_, 0)),
                         true, safe};
    prr_.on_ack(st, delivered, dupack);
    sk_.cwnd = st.cwnd;
    write_cwnd();
}

cc::Sock& TcpConn::sync_sk() {
    sk_.mss = snd_mss_;
    sk_.snd_una = snd_una_;
    sk_.snd_nxt = snd_nxt_;
    sk_.snd_max = snd_max_;
    sk_.now = now();
    sk_.last_send = last_snd_time_;
    if (rate_on_) rate_sync_sk();
    return sk_;
}

void TcpConn::set_ca_state(cc::CaState s) {
    if (cc_inited_ || cc_->id() == cc::Algorithm::reference) cc_->set_state(sync_sk(), s);
    sk_.ca_state = s;
    if (cs() && cs()->cc_state.valid()) stat_write(cs()->cc_state, static_cast<double>(s));
    if (s != cc::CaState::open) cc_high_seq_ = snd_max_;
}

// The algorithm's life starts here, once, whichever state the handshake leaves for (ESTAB,
// FINWAIT1, CLOSE_WAIT): Linux `tcp_init_transfer`. For an algorithm behind the hook nothing the
// handshake did to the window carries over: the state is Open, ssthresh its initial value, and
// the window the initial window - one segment only after more than one SYN or SYN-ACK
// retransmission (`tp->total_retrans > 1`, Linux's reading of RFC 5681 section 3.1 given RFC
// 6298's 1 s initial RTO). The reference keeps what its handshake left (its `init` is empty).
void TcpConn::cc_start() {
    if (cc_inited_ || !tcb_) return;
    if (cc_->id() != cc::Algorithm::reference) {
        const std::uint32_t cwnd = handshake_tx_ > 2 ? snd_mss_ : initial_window_;
        sk_.ca_state = cc::CaState::open;
        sk_.ssthresh = scale_active_ ? kMaxWindowScaled : kMaxWindowUnscaled;
        if (sk_.cwnd != cwnd) {
            sk_.cwnd = cwnd;
            write_cwnd();
        }
    }
    sk_.ecn_ok = (tcb_->ecn_status & ecn::supported) != 0;
    rate_.set_sack(sack_active_);
    cc_->init(sync_sk());
    if (rate_on_) rate_.set_app_limited(sk_.app_limited);
    if (pacing_on_ && !cc_->has_cong_control()) update_pacing_rate();
    cc_inited_ = true;
}

// ---- delivery-rate sampling and pacing (issue #298) ----------------------------------------------
//
// PROVENANCE. The functions from here to `write_rate_stats` are ported from the Linux kernel,
// stable tag v6.12 (commit adc218676eef25575469234709c2d87185ca223a, fetched 2026-12-23 from
// git.kernel.org into ~/.cache/import-survey/linux-cc/v6.12/), GPL-2.0-or-later:
//   net/ipv4/tcp_output.c  git blob 68804fd01dafc48101ca8c3f15991dbe02a0dd6f
//       (`tcp_pacing_check`, `tcp_update_skb_after_send`, the EDT stamp of
//       `__tcp_transmit_skb`, `tcp_pace_kick`, `tcp_cwnd_test` in `next_seg_size`)
//   net/ipv4/tcp_input.c   git blob 2d844e1f867f0a67187fcd7f5eed2e30156f2bd7
//       (`tcp_update_pacing_rate`, `tcp_ack`'s order around `tcp_rate_gen` and
//       `tcp_cong_control`)
// Changed: Linux paces in the qdisc-less "internal pacing" mode (an hrtimer per socket), which is
// the mode modelled; the hrtimer is the self-interrupt kTimerPacing; nanoseconds are truncated
// from picoseconds; `sysctl_tcp_pacing_ss_ratio` / `_ca_ratio` are their defaults, 200 and 120;
// the SO_MAX_PACING_RATE limit, TSQ, TSO autosizing and `tcp_chrono` are not modelled.
// Retransmissions the reference's flavour forces (fast retransmit, a partial ACK, a timeout) are
// sent at once and only move the release time on; the loops that choose what to send next (new
// data, go-back-N, SACK hole filling) wait for it, as `tcp_write_xmit` and
// `tcp_xmit_retransmit_queue` do.

std::uint64_t TcpConn::now_us() const { return static_cast<std::uint64_t>(now().ps() / 1'000'000); }
std::uint64_t TcpConn::now_ns() const { return static_cast<std::uint64_t>(now().ps() / 1'000); }

void TcpConn::rate_setup() {
    rate_on_ = cc_->has_cong_control() || cc_->needs_pacing() || p_.pacing;
    pacing_on_ = cc_->needs_pacing() || p_.pacing;
    rate_.reset();
    rate_in_ack_ = false;
    rate_prior_packets_ = rate_ack_rtx_ = data_segs_out_ = 0;
    syn_tx_count_ = 0;
    syn_tx_time_ = SimTime{};
    cc_inited_ = false;
    handshake_tx_ = 0;
    stat_pacing_ = ~std::uint64_t{0};
    stat_bbr_.reset();
    (void)op_ev_cancel_if_pending(pace_evh_);
    // Linux `sock_init_data`: no pacing rate yet (~0), no limit.
    sk_.wstamp_ns = 0;
    sk_.pacing_rate = ~std::uint64_t{0};
    sk_.max_pacing_rate = ~std::uint64_t{0};
    sk_.app_limited = 0;
    sk_.rng = &rng();
}

void TcpConn::rate_sync_sk() {
    sk_.delivered_pkts = rate_.delivered();
    sk_.delivered_mstamp = rate_.delivered_mstamp();
    sk_.mstamp_us = now_us();
    sk_.clock_ns = now_ns();
    sk_.app_limited = rate_.app_limited();
    sk_.lost_pkts = rate_.lost();
    sk_.packets_out = rate_.packets_out();
    sk_.packets_in_flight = rate_.packets_in_flight();
    sk_.srtt_us = rate_.srtt_us();
    sk_.min_rtt_us = rate_.min_rtt_us();
}

// The first half of Linux `tcp_ack` as far as the sampler sees it: the SACK blocks
// (`tcp_sacktag_write_queue`), the cumulative ACK (`tcp_clean_rtx_queue`), the duplicate ACK
// without SACK (`tcp_add_reno_sack`) and the loss marking. Old ACKs and ACKs of unsent data take
// no part, as in Linux.
void TcpConn::rate_ack_begin(const SegFields& f) {
    rate_in_ack_ = false;
    if (!rate_on_ || !tcb_) return;
    if (seq_lt(f.ack, snd_una_) || seq_gt(f.ack, seq_max(snd_nxt_, snd_max_))) return;
    rate_.set_sack(sack_active_);
    rate_prior_packets_ = rate_.packets_out();
    rate_ack_rtx_ = 0;
    rate_.ack_begin(now_us(), snd_mss_);
    rate_in_ack_ = true;
    if (sack_active_)
        for (const SackBlock& b : f.sack) rate_.on_sack_block(b.left, b.right);
    if (seq_gt(f.ack, snd_una_)) {
        rate_.on_cum_ack(snd_una_, f.ack);
    } else if (!sack_active_ && f.data_len == 0 && (f.rcv_win << snd_scale_) == snd_wnd_ && seq_gt(snd_max_, snd_una_)) {
        rate_.on_dupack_nosack();
    }
    if (sack_active_) rate_.mark_lost_rfc6675(snd_mss_, static_cast<std::uint32_t>(std::max<std::int64_t>(p_.dup_ack_threshold, 1)));
}

// The second half: `tcp_rate_gen`, then `tcp_cong_control` (or `tcp_update_pacing_rate` for an
// algorithm without `cong_control`), on every ACK that found data outstanding.
void TcpConn::rate_ack_end() {
    if (!rate_in_ack_) return;
    rate_in_ack_ = false;
    if (rate_prior_packets_ == 0) return;  // Linux `no_queue`
    const cc::RateSample& rs = rate_.gen();
    sync_sk();
    if (cc_->has_cong_control()) {
        // Linux retransmits after `tcp_cong_control` (`tcp_xmit_recovery`); this model has
        // already sent what the flavour forces on this ACK, so leave it out of the count.
        sk_.packets_in_flight -= std::min(rate_ack_rtx_, sk_.packets_in_flight);
        cc_->cong_control(sk_, rs);
        rate_.set_app_limited(sk_.app_limited);
        write_cwnd();
    } else if (pacing_on_) {
        update_pacing_rate();
    }
    write_rate_stats();
}

// Linux `tcp_update_pacing_rate` (tcp_input.c), with the default ratios 200 % and 120 %.
void TcpConn::update_pacing_rate() {
    if (snd_mss_ == 0) return;
    const std::uint64_t cwnd = sk_.cwnd / snd_mss_, ssthresh = sk_.ssthresh / snd_mss_;
    std::uint64_t rate = static_cast<std::uint64_t>(snd_mss_) * ((1'000'000 / 100) << 3);
    rate *= cwnd < ssthresh / 2 ? 200u : 120u;
    rate *= std::max<std::uint64_t>(cwnd, rate_.packets_out());
    if (rate_.srtt_us()) rate /= rate_.srtt_us();
    sk_.pacing_rate = std::min(rate, sk_.max_pacing_rate);
}

// Linux `tcp_pacing_check` (tcp_output.c): hold the transmission while the release time is in the
// future, with the pacing timer armed for it.
bool TcpConn::pacing_blocked() {
    if (!pacing_on_) return false;
    if (sk_.wstamp_ns <= now_ns()) return false;
    if (!op_ev_pending(pace_evh_).value_or(false)) {
        auto g = gate_;
        auto h = op_intrpt_schedule_call(SimTime::from_ps(static_cast<std::int64_t>(sk_.wstamp_ns) * 1000), kTimerPacing,
                                         [g](void*) {
                                             if (g->self) g->self->on_pacing_timer();
                                         },
                                         nullptr);
        if (h) pace_evh_ = *h;
    }
    return true;
}

// Linux `tcp_update_skb_after_send`: the next release time, `len / rate` after this one, less up
// to half of it as credit for time the sender was idle; the first nine data segments are not
// paced ("Original sch_fq does not pace first 10 MSS").
void TcpConn::pacing_after_send(std::uint32_t len, std::uint64_t prior_wstamp) {
    if (!pacing_on_) return;
    const std::uint64_t rate = sk_.pacing_rate;
    if (rate != ~std::uint64_t{0} && rate != 0 && data_segs_out_ >= 10) {
        std::uint64_t len_ns = static_cast<std::uint64_t>(len) * 1'000'000'000ull / rate;
        const std::uint64_t credit = sk_.wstamp_ns - prior_wstamp;
        // take into account OS jitter
        len_ns -= std::min(len_ns / 2, credit);
        sk_.wstamp_ns += len_ns;
    }
}

// Linux `tcp_pace_kick` -> `tcp_tsq_handler` -> `tcp_write_xmit`.
void TcpConn::on_pacing_timer() {
    if (shared_ && shared_->node_failed) return;
    if (!tcb_) return;
    const std::string& st = tcb_->state_name;
    if (st != "ESTAB" && st != "CLOSE_WAIT" && st != "FINWAIT1") return;
    fast_retrans_this_event_ = false;
    process_send_buffers();
}

void TcpConn::write_rate_stats() {
    ConnStats* s = cs();
    if (!s) return;
    // The step series are written when they change; the samples on every valid sample.
    if (s->pacing_rate.valid() && sk_.pacing_rate != ~std::uint64_t{0} && sk_.pacing_rate != stat_pacing_) {
        stat_pacing_ = sk_.pacing_rate;
        stat_write(s->pacing_rate, static_cast<double>(sk_.pacing_rate) * 8.0);
    }
    const cc::RateSample& rs = rate_.sample();
    if (s->delivery_rate.valid() && rs.delivered > 0 && rs.interval_us > 0)
        stat_write(s->delivery_rate, static_cast<double>(rs.delivered_bytes) * 8e6 / static_cast<double>(rs.interval_us));
    if (s->rtt_sample.valid() && rs.seq_rtt_us >= 0)
        stat_write(s->rtt_sample, static_cast<double>(rs.seq_rtt_us) / 1e6);
    if (s->bbr_mode.valid()) {
        if (auto b = cc::bbr_probe_for_test(*cc_)) {
            if (!stat_bbr_ || b->mode != stat_bbr_->mode) stat_write(s->bbr_mode, static_cast<double>(b->mode));
            if (!stat_bbr_ || b->pacing_gain != stat_bbr_->pacing_gain)
                stat_write(s->bbr_pacing_gain, static_cast<double>(b->pacing_gain) / 256.0);
            if (!stat_bbr_ || b->bw != stat_bbr_->bw)
                stat_write(s->bbr_bw, static_cast<double>(b->bw) * static_cast<double>(snd_mss_) * 8e6 / 16777216.0);
            if (b->min_rtt_us != ~0u && (!stat_bbr_ || b->min_rtt_us != stat_bbr_->min_rtt_us))
                stat_write(s->bbr_min_rtt, static_cast<double>(b->min_rtt_us) / 1e6);
            stat_bbr_ = b;
        }
    }
}

// Linux `tcp_clean_rtx_queue`'s `ca_rtt_us`: the time since the most recently sent of the
// segments this ACK covers, or none when any of them was retransmitted (Karn).
void TcpConn::cc_tx_record(Seq start, std::uint32_t len, bool retransmission) {
    const Seq end = start + len;
    if (retransmission) {
        for (TxStamp& t : cc_tx_)
            if (seq_lt(t.start, end) && seq_lt(start, t.end)) t.retransmitted = true;
        return;
    }
    if (!cc_tx_.empty() && seq_lt(start, cc_tx_.back().end)) return;
    cc_tx_.push_back(TxStamp{start, end, now(), false});
}

std::optional<SimTime> TcpConn::cc_rtt_sample(Seq ack) {
    std::optional<SimTime> sent;
    bool retrans = false;
    while (!cc_tx_.empty() && seq_leq(cc_tx_.front().end, ack)) {
        sent = cc_tx_.front().sent;
        retrans = retrans || cc_tx_.front().retransmitted;
        cc_tx_.pop_front();
    }
    if (!sent || retrans) return std::nullopt;
    return now() - *sent;
}

void TcpConn::cwnd_update(std::uint32_t acked, bool ece, Seq ack) {
    // An algorithm with `cong_control` sets the window itself, in `rate_ack_end`.
    if (cc_->has_cong_control()) return;
    // Only the New Reno partial-window deflation ends the update; every other adjustment below
    // falls through to the slow-start / congestion-avoidance increment of this same ACK.
    if (flavour_ == Flavour::new_reno && seq_lt(snd_una_, snd_recover_) && newreno_arith()) {
        // MEASURED (finding T15): `cwnd = cwnd - acked_bytes + snd_mss` (`tcp_conn_v3.pr.c:1710`)
        // on types that are all `TcpT_Size`, i.e. `unsigned int` (`cwnd` at `:500`, `acked_bytes`
        // at `:1692`, `include/tcp_v3.h:174`; the trace prints it with `%u` at `:2103`). It is not
        // guarded, and the subtraction is reachable: `tcp_timeout_retrans` sets `cwnd = snd_mss`
        // (`:2577`) and leaves `snd_recover` STANDING under New Reno -- `snd_recover = snd_max` is
        // inside `if (tcp_flavor != TcpC_Flavor_New_Reno)` at `:2564-2567` -- so a timeout inside
        // a New Reno recovery wipes the window down to one segment while the recovery epoch's
        // right edge stays where the fast retransmit put it (`:2823`). The next cumulative ACK is
        // then still a partial ACK and can acknowledge far more than one segment. The window
        // wraps to just under 2^32 and the rest of the epoch is governed by the receiver's
        // advertised window instead, because every send path takes MIN (snd_wnd, cwnd).
        sk_.cwnd = sk_.cwnd - acked + snd_mss_;
        write_cwnd();
        return;
    }
    // Leaving New Reno recovery: the ACK that crossed `snd_recover` (and only that one).
    if (flavour_ == Flavour::new_reno && newreno_arith() && seq_geq(snd_una_, snd_recover_) &&
        seq_lt(snd_una_ - acked, snd_recover_))
        sk_.cwnd = std::min(sk_.ssthresh, unack_bytes() + snd_mss_);
    // Reno: the first new ACK after a fast retransmit ends fast recovery.
    if (flavour_ == Flavour::reno && dup_ack_cnt_ >= static_cast<std::uint32_t>(p_.dup_ack_threshold))
        sk_.cwnd = sk_.ssthresh;
    // The reference grows on no acknowledgement that carries ECE. An algorithm behind the hook
    // grows as Linux's `tcp_cong_control` lets it: not while the window is being reduced (CWR,
    // Recovery), whatever the ECE bit says.
    const bool may_raise = cc_->id() == cc::Algorithm::reference
                               ? !ece
                               : sk_.ca_state != cc::CaState::cwr && sk_.ca_state != cc::CaState::recovery;
    if (may_raise) {
        sync_sk().in_recovery = sack_active_ && seq_gt(recovery_end_, ack);
        cc_->cong_avoid(sk_, acked);
    }
    write_cwnd();
}

void TcpConn::ecn_ack_process(const SegFields& f) {
    if (!tcb_) return;
    // Finding T1: `tcp_ecn_processing` (`tcp_conn_v3.pr.c:1805-1888`) has no is-ECN-negotiated
    // guard of any kind - it reacts to the flags of whatever arrives. We returned early unless
    // the connection had negotiated ECN.
    // RFC 3168 section 6.1.1: the ECE of a SYN-ACK is the ECN-setup marker, not a congestion
    // indication; Linux ignores ECE on any SYN (`tcp_ecn_rcv_ecn_echo`). The reference reacts
    // to it (finding T1), and so does the reference algorithm here; one behind the hook does not.
    const bool setup_ece = f.has(flag::syn) && cc_->id() != cc::Algorithm::reference;
    if (f.has(flag::ece) && !setup_ece) {
        tcb_->ecn_status |= ecn::ece_rcvd;
        if (seq_gt(snd_una_, snd_recover_)) {
            snd_recover_ = snd_max_;
            const std::uint32_t ssthresh = cc_->ssthresh(sync_sk(), unack_bytes());
            sk_.cwnd = cc_->cwnd_on_ece(sk_, ssthresh);
            sk_.ssthresh = ssthresh;
            if (sk_.ca_state == cc::CaState::open || sk_.ca_state == cc::CaState::disorder)
                set_ca_state(cc::CaState::cwr);
            tcb_->ecn_status |= ecn::send_cwr;
            write_cwnd();
        }
    }
    // The reference model *toggles* Send_ECE here rather than clearing it, so a CWR that arrives
    // while the flag is already clear turns ECE back on. Kept verbatim (spec section 5.9).
    if (f.has(flag::cwr) && !cc_->needs_ecn()) tcb_->ecn_status ^= ecn::send_ece;
}

void TcpConn::fast_retransmit() {
    fast_retrans_this_event_ = true;
    if (flavour_ == Flavour::new_reno) snd_recover_ = snd_max_;
    retrans_stat_write();
    // Finding T2: `tcp_fast_retrans` stops the measurement UNCONDITIONALLY (`:2837`,
    // "If RTT measurements are currently being taken, reset the timer") and the
    // `tcp_una_buf_process` it then calls arms a fresh one on the retransmission. The guarded
    // form that stood here is the TIMEOUT path's (`:2617`), and it let a measurement on an
    // earlier segment survive, so no fresh one was ever armed in recovery.
    rtt_active_ = false;
    std::uint32_t ssthresh = cc_->ssthresh(sync_sk(), unack_bytes());
    if (p_.segment_send_threshold == SendThreshold::mss_boundary && snd_mss_ > 0)
        ssthresh = std::max<std::uint32_t>((ssthresh / snd_mss_) * snd_mss_, 2 * snd_mss_);
    sk_.ssthresh = ssthresh;
    set_ca_state(cc::CaState::recovery);
    if (sack_active_ && in_sack_recovery()) {
        const std::int64_t flight = static_cast<std::int64_t>(seq_len(snd_nxt_, snd_una_));
        std::int64_t pipe = 0;
        if (p_.segment_send_threshold == SendThreshold::mss_boundary) {
            // With `MSS Boundary` the duplicate ACKs themselves count the segments that left the
            // pipe, one MSS each, plus the segment presumed lost.
            pipe = flight - static_cast<std::int64_t>(snd_mss_) * static_cast<std::int64_t>(dup_ack_cnt_) -
                   static_cast<std::int64_t>(snd_mss_);
        } else {
            // With `Byte Boundary` the SACKed bytes count them, and the presumed-lost segment is
            // one MSS, or the gap in front of the first SACK block when that is smaller.
            std::int64_t lost = snd_mss_;
            if (!board_.empty()) {
                const std::uint32_t gap = seq_len(board_.front().start, snd_una_);
                if (gap < snd_mss_) lost = gap;
            }
            pipe = flight - static_cast<std::int64_t>(sacked_bytes()) - lost;
        }
        pipe_ = std::max<std::int64_t>(pipe, 0);
    }
    // PRR enters here, before the retransmission it forces is counted in prr_out.
    prr_active_ = false;
    cc::RecoveryState prr_st;
    if (p_.prr && sack_active_ && in_sack_recovery() && !cc_->has_cong_control()) {
        prr_st = {sk_.cwnd, sk_.ssthresh, snd_mss_, static_cast<std::uint32_t>(pipe_), true, false};
        prr_.enter(prr_st, seq_len(snd_nxt_, snd_una_), ack_delivered_, sacked_bytes());
        prr_active_ = true;
    }
    const Seq saved_nxt = snd_nxt_;
    const std::uint32_t saved_cwnd = sk_.cwnd;
    snd_nxt_ = snd_una_;
    sk_.cwnd = snd_mss_;
    // The sequence number of the last byte sent so far, cached for the ECN reaction's
    // once-per-window rule; every flavour needs it, New Reno has already set it above.
    snd_recover_ = snd_max_;
    const std::uint32_t pending = fin_sent_ ? seq_len(snd_fin_seq_, snd_una_) : unack_bytes();
    const std::uint32_t len = std::min<std::uint32_t>(pending, snd_mss_);
    if (len > 0) {
        SegFields f;
        f.seq = snd_una_;
        f.flags = flag::ack;
        f.data_len = len;
        // Finding T6: a fast retransmission comes out of the reference's retransmission-buffer
        // procedure `tcp_una_buf_process` (:4715-4718), whose PSH rule is only
        // `segment_size < snd_mss` - it has no MSS-sized clause at all, not even the timeout
        // path's. `tcp_fast_retrans` (:2797-2982) and `tcp_new_reno_retransmit` (:7917) both
        // send through it.
        if (len < snd_mss_) f.flags |= flag::psh;
        std::vector<DataPiece> data;
        collect_data(snd_una_, len, data);
        snd_nxt_ = snd_una_ + len;
        max_retrans_seq_ = snd_nxt_ - 1;
        send_segment(f, std::move(data), true);
        // Finding T2: `tcp_una_buf_process` updates the last-send time and arms the measurement
        // at `rtt_seq = snd_nxt` after every resend (`:4767`, `:4774-4779`). Karn's algorithm
        // does not suppress the sample that follows, because `ignore_rto_update` is
        // `tcp_seq_le (rtt_seq, max_retrans_seq)` (`:1496`) and this `rtt_seq` is exactly
        // `max_retrans_seq + 1`. So SRTT and RTO move during recovery; here they did not.
        last_snd_time_ = now();
        rtt_start_if_idle(snd_nxt_);
        if (sack_active_ && in_sack_recovery()) {
            pipe_ += len;
            last_retran_end_ = snd_una_ + len;
            sack_mark_retransmitted(snd_una_, len);
        }
    }
    if (cc_->has_cong_control()) {
        // Linux: entering Recovery leaves the window to `cong_control` (BBR's packet
        // conservation); only the flavour's resend happens here.
        if (flavour_ != Flavour::tahoe) snd_nxt_ = seq_max(snd_nxt_, saved_nxt);
        sk_.cwnd = saved_cwnd;
    } else if (flavour_ == Flavour::tahoe) {
        sk_.cwnd = snd_mss_;
    } else {
        snd_nxt_ = seq_max(snd_nxt_, saved_nxt);
        sk_.cwnd = prr_active_ ? prr_st.cwnd : sk_.ssthresh;
        if (!(sack_active_ && in_sack_recovery())) sk_.cwnd += dup_ack_cnt_ * snd_mss_;
    }
    write_cwnd();
    (void)op_ev_cancel_if_pending(retrans_evh_);
    arm_retrans_timer();
    send_delay_stat_record();  // T18; it writes the flight size itself
}

void TcpConn::newreno_partial_ack() {
    // Finding T2: `tcp_new_reno_retransmit` kills the measurement FIRST (`:7939`), before the
    // resend, so that the `tcp_una_buf_process` it calls arms a new one. Killing it afterwards,
    // as this did, left the connection with no measurement at all for the rest of recovery.
    rtt_active_ = false;
    const std::uint32_t pending = fin_sent_ ? seq_len(snd_fin_seq_, snd_una_) : unack_bytes();
    const std::uint32_t len = std::min<std::uint32_t>(pending, snd_mss_);
    if (len == 0) return;
    const Seq saved_nxt = snd_nxt_;
    const std::uint32_t saved_cwnd = sk_.cwnd;
    snd_nxt_ = snd_una_;
    sk_.cwnd = snd_mss_;
    SegFields f;
    f.seq = snd_una_;
    f.flags = flag::ack;
    f.data_len = len;
    std::vector<DataPiece> data;
    collect_data(snd_una_, len, data);
    send_segment(f, std::move(data), true);
    retrans_stat_write();
    // Finding T2: the resend goes through `tcp_una_buf_process`, which sets the last-send time
    // and arms a fresh measurement on the byte past the resent segment (`:4767`, `:4774-4779`).
    last_snd_time_ = now();
    rtt_start_if_idle(snd_una_ + len);
    max_retrans_seq_ = snd_una_ + len - 1;
    snd_nxt_ = seq_max(saved_nxt, snd_una_ + len);
    sk_.cwnd = saved_cwnd;
    dup_ack_cnt_ = 0;
    send_delay_stat_record();  // T18
    // Finding T4, the mirror image: `tcp_new_reno_retransmit` (`:7916-7979`) never touches
    // `fast_retransmit_occurring`, and the flag was cleared for this segment at `:1003`, so the
    // partial ACK's event goes on to send whatever the deflated window now allows. Setting it
    // here stopped the event dead after the single resend.
}

// ---- SACK ----------------------------------------------------------------------------------------

bool TcpConn::in_sack_recovery() const { return sack_active_ && seq_lt(snd_una_, recovery_end_); }

std::uint32_t TcpConn::sacked_bytes() const {
    std::uint32_t n = 0;
    for (const ScoreEntry& e : board_) n += seq_len(e.end, e.start);
    return n;
}

void TcpConn::write_sacked_stat() {
    if (cs()) stat_write(cs()->sacked, static_cast<double>(sacked_bytes()));
}

// Everything the scoreboard holds, plus the two recovery marks, goes back to SND.UNA.
void TcpConn::scoreboard_clear(bool write_stat) {
    board_.clear();
    recovery_end_ = snd_una_;
    last_retran_end_ = snd_una_;
    more_retran_ = false;
    if (write_stat) write_sacked_stat();
}

void TcpConn::sack_option_process(const SegFields& f, std::uint32_t acked, Seq old_una) {
    (void)acked;
    (void)old_una;
    if (!sack_active_) return;
    // Keep `recovery_end_` from falling arbitrarily far behind SND.UNA while no recovery is in
    // progress: after the sequence space wraps, `snd_una < recovery_end` would otherwise read as
    // true and start SACK recovery with an empty scoreboard. This runs whether or not the
    // segment carries a SACK option.
    if (seq_lt(recovery_end_, f.ack)) recovery_end_ = f.ack;
    if (!f.option(opt::sack)) return;
    for (const SackBlock& b : f.sack) {
        if (!seq_lt(b.left, b.right)) continue;
        if (seq_leq(b.right, snd_una_)) continue;
        Seq start = seq_lt(b.left, snd_una_) ? snd_una_ : b.left;
        Seq end = b.right;
        std::uint32_t fresh = seq_len(end, start);
        // `retran_end` is how far the hole *before* this block has been retransmitted; a new
        // entry starts at the current left edge of the send window.
        Seq retran_end = snd_una_;
        // Merge with the existing entries, counting only the newly SACKed bytes.
        for (auto it = board_.begin(); it != board_.end();) {
            if (seq_lt(it->end, start) || seq_lt(end, it->start)) {
                ++it;
                continue;
            }
            const Seq merged_start = seq_min(it->start, start);
            const Seq merged_end = seq_max(it->end, end);
            const std::uint32_t old_len = seq_len(it->end, it->start);
            if (seq_gt(it->retran_end, retran_end)) retran_end = it->retran_end;
            start = merged_start;
            end = merged_end;
            fresh = seq_len(end, start) > old_len ? seq_len(end, start) - old_len : 0;
            it = board_.erase(it);
        }
        ScoreEntry e;
        e.start = start;
        e.end = end;
        e.retran_end = seq_lt(retran_end, start) ? retran_end : start;
        board_.push_back(e);
        std::stable_sort(board_.begin(), board_.end(),
                         [](const ScoreEntry& a, const ScoreEntry& b2) { return seq_lt(a.start, b2.start); });
        if (in_sack_recovery()) pipe_ -= fresh;
        more_retran_ = true;
    }
    if (pipe_ < 0) pipe_ = 0;
    write_sacked_stat();
}

void TcpConn::sack_cumulative_ack(Seq ack, std::uint32_t acked, Seq old_una) {
    if (!sack_active_) return;
    // Everything outstanding when the retransmission happened is acknowledged: recovery is over.
    if (dup_ack_cnt_ > static_cast<std::uint32_t>(p_.dup_ack_threshold) && seq_geq(ack, recovery_end_)) {
        scoreboard_clear();
        pipe_ = 0;
        return;
    }
    // A partial ACK. The pipe loses the acknowledged bytes, and a second time the bytes that
    // were retransmitted as well (both copies left the network - Fall & Floyd). The SACKed bytes
    // inside the acknowledged range were already taken out of the pipe when they were SACKed, so
    // they are credited back below when their scoreboard entry is removed; without that credit
    // the pipe estimate sinks below the real flight size and the sender over-injects.
    if (seq_leq(ack, last_retran_end_))
        pipe_ -= 2 * static_cast<std::int64_t>(acked);
    else
        pipe_ -= static_cast<std::int64_t>(acked) +
                 static_cast<std::int64_t>(seq_lt(old_una, last_retran_end_) ? seq_len(last_retran_end_, old_una)
                                                                            : 0);
    bool removed_to_retran_end = false;
    for (auto it = board_.begin(); it != board_.end();) {
        if (!seq_geq(ack, it->start)) {
            // The first block the ACK does not reach: it tells us how much of the hole in front
            // of it has been delivered after all.
            if (seq_gt(ack, it->retran_end)) it->retran_end = ack;
            break;
        }
        if (seq_lt(ack, it->end)) {
            // The receiver reneged on a block it had reported.
            scoreboard_clear();
            pipe_ = std::max<std::int64_t>(pipe_, 0);
            return;
        }
        const std::int64_t size = static_cast<std::int64_t>(seq_len(it->end, it->start));
        pipe_ += size;                                            // it was taken out when SACKed
        if (seq_geq(last_retran_end_, it->end)) pipe_ += size;     // and once more if resent
        if (seq_geq(ack, last_retran_end_)) {
            last_retran_end_ = ack;
            removed_to_retran_end = true;
        }
        it = board_.erase(it);
    }
    if (!board_.empty() && removed_to_retran_end) more_retran_ = true;
    if (pipe_ < 0) pipe_ = 0;
    write_sacked_stat();
}

void TcpConn::sack_retransmit_loop() {
    if (!sack_active_) return;
    int guard = 64;
    while (more_retran_ && guard-- > 0) {
        if (pacing_blocked()) return;  // Linux `tcp_xmit_retransmit_queue` paces too
        // The first hole below recovery_end_ that has not been retransmitted yet.
        Seq hole_start = snd_una_;
        bool found = false;
        for (ScoreEntry& e : board_) {
            if (seq_lt(hole_start, e.start)) {
                const Seq from = seq_lt(e.retran_end, e.start) ? seq_max(hole_start, e.retran_end) : e.start;
                if (seq_lt(from, e.start)) {
                    const std::uint32_t len = std::min<std::uint32_t>(seq_len(e.start, from), snd_mss_);
                    if (sk_.cwnd <= static_cast<std::uint32_t>(std::max<std::int64_t>(pipe_, 0))) return;
                    SegFields f;
                    f.seq = from;
                    f.flags = flag::ack;
                    f.data_len = len;
                    std::vector<DataPiece> data;
                    collect_data(from, len, data);
                    send_segment(f, std::move(data), true);
                    // Finding T2: a SACK hole is resent through `tcp_una_buf_process` too
                    // (`:4387`, with `start_of_block = resend_block_ptr->start` at `:4708`), so
                    // it updates the last-send time and arms the measurement on the byte past
                    // the hole segment - which is what the reference's `snd_nxt` holds there,
                    // its own send having just written `start_of_block + seg_len` into it.
                    last_snd_time_ = now();
                    rtt_start_if_idle(from + len);
                    retrans_stat_write();
                    e.retran_end = from + len;
                    last_retran_end_ = from + len;
                    pipe_ += len;
                    found = true;
                    break;
                }
            }
            hole_start = seq_max(hole_start, e.end);
        }
        if (!found) {
            more_retran_ = false;
            return;
        }
    }
}

// Records that [from, from+len) of a hole has been retransmitted, so the scoreboard does not
// offer it again.
void TcpConn::sack_mark_retransmitted(Seq from, std::uint32_t len) {
    Seq hole_start = snd_una_;
    for (ScoreEntry& e : board_) {
        if (seq_lt(hole_start, e.start) && seq_geq(from, hole_start) && seq_lt(from, e.start)) {
            const Seq reached = seq_min(from + len, e.start);
            if (seq_gt(reached, e.retran_end)) e.retran_end = reached;
            return;
        }
        hole_start = seq_max(hole_start, e.end);
    }
}

void TcpConn::sack_list_add(Seq start, Seq end) {
    std::vector<SackBlock> merged;
    Seq s = start, e = end;
    for (const SackBlock& b : sack_list_) {
        if (seq_leq(b.left, e) && seq_leq(s, b.right)) {
            s = seq_min(s, b.left);
            e = seq_max(e, b.right);
        } else {
            merged.push_back(b);
        }
    }
    sack_list_.clear();
    sack_list_.push_back(SackBlock{s, e});
    for (const SackBlock& b : merged) sack_list_.push_back(b);
}

void TcpConn::sack_list_trim() {
    std::erase_if(sack_list_, [this](const SackBlock& b) { return seq_leq(b.left, rcv_nxt_); });
}

// ---- notifications and teardown --------------------------------------------------------------------

// Status indications are *scheduled* remote interrupts at the current time (not forced): the
// application and the manager see them as their own events, which is what the model does.
void TcpConn::app_notify(int status) {
    if (!tcb_ || tcb_->app_objid == kInvalidObjId) return;
    auto ici = op_ici_create(kStatusIci);
    if (!ici) return;
    (void)ici->set_int("conn_id", tcb_->conn_id);
    (void)ici->set_int("status", status);
    (void)ici->set_int("urgent", 0);
    (void)ici->set_int("ICI type", 2);
    (void)ici->set_int("packet count", 0);
    (void)op_ici_install(*ici);
    (void)op_intrpt_schedule_remote(now(), 0, tcb_->app_objid);
    (void)op_ici_install(std::nullopt);
    (void)op_ici_destroy(*ici);
}

void TcpConn::mgr_notify(int status) {
    if (!tcb_ || !shared_ || shared_->manager == kInvalidObjId) return;
    auto ici = op_ici_create(kStatusIci);
    if (!ici) return;
    (void)ici->set_int("conn_id", tcb_->conn_id);
    (void)ici->set_int("status", status);
    (void)ici->set_int("ICI type", 2);
    (void)op_ici_install(*ici);
    (void)op_intrpt_schedule_remote(now(), TCPC_COMMAND_STATUS_IND, shared_->manager);
    (void)op_ici_install(std::nullopt);
    (void)op_ici_destroy(*ici);
}

void TcpConn::conn_abort(bool with_rst) {
    if (with_rst) send_rst(snd_nxt_);
    conn_terminate(TCPC_IND_ABORTED);
}

void TcpConn::conn_terminate(int app_status) {
    cancel_timers();
    if (!app_closed_notified_) {
        app_notify(app_status);
        app_closed_notified_ = true;
    }
    mgr_notify(app_status);
    record_state("CLOSED");
    (void)op_pro_destroy(self());
}

void TcpConn::passive_reset() {
    if (!tcb_ || !shared_) return;
    if (tcb_->counted) {
        stat_write(shared_->stats.active_conns, -1);
        tcb_->counted = false;
    }
    tcb_->rem_addr = tcb_->spec_rem_addr;
    tcb_->rem_port = tcb_->spec_rem_port;
    tcb_->strm_index = -1;
    tcb_->ecn_status = 0;
    snd_msgs_.clear();
    rcv_msgs_.clear();
    ooo_.clear();
    board_.clear();
    sack_list_.clear();
    cancel_timers();
    // The whole sequence space goes back to its uninitialised value; the next SYN re-seeds it
    // through reset_snd_seq_state / reset_rcv_seq_state, so nothing from the previous
    // incarnation (a stale recovery epoch, a retransmitted range, an urgent pointer) survives.
    reset_snd_seq_state(0);
    snd_seq_valid_ = false;  // the next SYN chooses a fresh ISS
    reset_rcv_seq_state(static_cast<Seq>(0xFFFFFFFFu));
    snd_wl1_ = 0;
    snd_fin_seq_ = rcv_fin_seq_ = 0;
    pipe_ = 0;
    prr_active_ = false;
    more_retran_ = false;
    rtt_active_ = false;
    segs_since_ack_ = 0;
    ts_recent_ = 0;
    fast_retrans_this_event_ = false;
    syn_rcvd_flag_ = false;
    ack_needed_ = false;
    last_snd_time_ = SimTime{};
    nagle_watch_ = cwnd_watch_ = rcvwnd_watch_ = SimTime::max();
    scale_sent_ = scale_rcvd_ = false;
    sack_permit_sent_ = sack_permit_rcvd_ = false;
    ts_sent_ = ts_rcvd_ = false;
    requested_rcv_scale_ = 0;
    fin_sent_ = fin_acked_ = snd_fin_valid_ = rcv_fin_valid_ = false;
    estab_notified_ = app_closed_notified_ = fin_received_notified_ = false;
    conn_estab_ = false;
    syn_acked_ = false;
    num_pks_req_ = 0;
    dup_ack_cnt_ = 0;
    snd_mss_ = p_.mss == TCPC_MSS_AUTO_ASSIGNED ? kDefaultMss : static_cast<std::uint32_t>(p_.mss);
    recompute_buffers();
    sk_.cwnd = initial_window_;
    sk_.ssthresh = kMaxWindowUnscaled;
    srtt_ = p_.initial_rto / 2.0;
    rttvar_ = 0;
    current_rto_ = p_.initial_rto;
    backoff_ = 1;
    attempts_ = 0;
    trans_start_ = SimTime::max();
    flavour_ = p_.flavour(false);
    cc_ = cc::wrap_for_test(cc::make_congestion_ops(p_.cc_algorithm, p_.cc_options));
    rate_setup();
    sk_.ca_state = cc::CaState::open;
    sk_.delivered = sk_.delivered_ce = 0;
    sk_.ece_echo = sk_.ack_now = sk_.ack_prior_now = false;
    cc_tx_.clear();
    sack_active_ = ts_active_ = scale_active_ = false;
    snd_scale_ = rcv_scale_ = 0;
    rcv_wnd_ = rcv_buff_;
}

}  // namespace netlab::tcp
