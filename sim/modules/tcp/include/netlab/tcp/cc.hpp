#pragma once
// The congestion-control hook (issue #294): what `tcp_conn_v3` asks a congestion-control
// algorithm, and the state it lets one read and change. The shape is Linux's
// `struct tcp_congestion_ops` (include/net/tcp.h; net/ipv4/tcp_cong.c) and ns-3's
// `TcpCongestionOps` (src/internet/model/tcp-congestion-ops.h), in bytes as the model and ns-3
// keep the window, not in segments as Linux does. sim/docs/tcp.md, "Congestion-control hook",
// says where the connection calls each operation and why the reference flavours are unchanged.
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string_view>

#include "netlab/core/time.hpp"
#include "netlab/tcp/cc_rate.hpp"
#include "netlab/tcp/seq.hpp"

namespace netlab::rng {
class Rng;
}

namespace netlab::tcp::cc {

// Linux `enum tcp_ca_state` / ns-3 `TcpSocketState::TcpCongState_t`.
enum class CaState : std::uint8_t { open, disorder, cwr, recovery, loss };

// Linux `enum tcp_ca_event` / ns-3 `TcpSocketState::TcpCAEvent_t` (the ones a sender raises).
enum class CaEvent : std::uint8_t { tx_start, cwnd_restart, complete_cwr, loss, ecn_no_ce, ecn_is_ce };

enum class Algorithm : std::uint8_t { reference = 0, cubic = 1, dctcp = 2, bbr = 3 };

struct Options {
    bool hystart = true;  // CUBIC: Linux `hystart`
    std::uint32_t dctcp_alpha_on_init = 1024;  // DCTCP: Linux `dctcp_alpha_on_init`, in 1/1024
};

// What an algorithm sees of the connection, and the two variables it owns. A subset of Linux's
// `struct tcp_sock` plus the receiver-side requests DCTCP makes (`ece_echo`, `ack_now`,
// `ack_prior_now`), which Linux's DCTCP performs directly on the socket.
struct Sock {
    std::uint32_t cwnd = 0;      // bytes
    std::uint32_t ssthresh = 0;  // bytes
    std::uint32_t mss = 0;
    Seq snd_una = 0, snd_nxt = 0, snd_max = 0;
    SimTime now{};
    SimTime last_send{};                // Linux `lsndtime`: the last time new data was sent
    std::uint32_t prior_in_flight = 0;  // bytes outstanding when the ACK arrived
    // The reference's SACK recovery epoch (`scoreboard_ptr->recovery_end > seg_ack`), during
    // which it does slow start but no congestion avoidance.
    bool in_recovery = false;
    // Linux `is_cwnd_limited`, `max_packets_out` (in bytes) and `cwnd_usage_seq`, maintained by
    // the connection after every transmission of new data (`tcp_cwnd_validate`).
    bool is_cwnd_limited = false;
    std::uint32_t max_in_flight = 0;
    Seq cwnd_usage_seq = 0;
    CaState ca_state = CaState::open;
    // DCTCP's counters, in bytes: everything newly acknowledged, and the part of it that an
    // acknowledgement carrying ECE covered. Linux counts segments (`delivered`, `delivered_ce`).
    std::uint64_t delivered = 0, delivered_ce = 0;
    // Receiver side, written by `cwnd_event(ecn_is_ce / ecn_no_ce)`.
    bool ecn_ok = false;         // ECN was negotiated on this connection
    bool ack_pending = false;    // the receiver holds a delayed acknowledgement
    bool ece_echo = false;       // echo ECE on every acknowledgement from now on
    bool ack_now = false;        // acknowledge this segment at once
    bool ack_prior_now = false;  // first send the delayed acknowledgement with the previous ECE
    // Delivery-rate state and pacing (issue #298), Linux's `tcp_sock`/`sock` fields of the same
    // names, maintained by the connection's RateSampler. Valid only while the connection keeps
    // one: the algorithm has `has_cong_control()`, or pacing is on.
    std::uint32_t delivered_pkts = 0;     // tp->delivered (packets)
    std::uint64_t delivered_mstamp = 0;   // tp->delivered_mstamp (us)
    std::uint64_t mstamp_us = 0;          // tp->tcp_mstamp: the time of this event (us)
    std::uint64_t clock_ns = 0;           // tp->tcp_clock_cache (ns)
    std::uint64_t wstamp_ns = 0;          // tp->tcp_wstamp_ns: the pacing release time (ns)
    std::uint32_t app_limited = 0;        // tp->app_limited; an algorithm may write it
    std::uint32_t lost_pkts = 0;          // tp->lost
    std::uint32_t packets_out = 0;        // tp->packets_out
    std::uint32_t packets_in_flight = 0;  // tcp_packets_in_flight()
    std::uint32_t srtt_us = 0;            // tp->srtt_us, <<3 as Linux keeps it; 0 = no sample
    std::uint32_t min_rtt_us = ~0u;       // tcp_min_rtt()
    std::uint64_t pacing_rate = 0;        // sk->sk_pacing_rate, bytes per second; written by the algorithm
    std::uint64_t max_pacing_rate = ~std::uint64_t{0};  // sk->sk_max_pacing_rate
    std::uint32_t pacing_shift = 10;      // sk->sk_pacing_shift
    std::uint32_t cwnd_clamp_pkts = ~0u;  // tp->snd_cwnd_clamp
    rng::Rng* rng = nullptr;              // the connection's random stream (Linux get_random_u32)
};

// Linux `struct ack_sample`: one ACK that advanced SND.UNA.
struct AckSample {
    std::uint32_t acked = 0;                 // bytes newly acknowledged
    std::optional<SimTime> rtt;              // none when a retransmission was acknowledged (Karn)
};

class CongestionOps {
public:
    virtual ~CongestionOps() = default;
    virtual Algorithm id() const = 0;
    virtual std::string_view name() const = 0;
    // Linux `.init`: the connection is established and `cwnd`/`ssthresh` hold their initial values.
    virtual void init(Sock&) {}
    // Linux `.ssthresh` / ns-3 `GetSsThresh`: the slow-start threshold after a congestion signal
    // (fast retransmit, retransmission timeout, ECN-Echo), in bytes.
    virtual std::uint32_t ssthresh(Sock& sk, std::uint32_t bytes_in_flight) = 0;
    // Linux `.cong_avoid` / ns-3 `IncreaseWindow`: an acknowledgement of new data outside the
    // flavour's own recovery arithmetic, not carrying ECE.
    virtual void cong_avoid(Sock& sk, std::uint32_t acked_bytes) = 0;
    // The window an ECN-Echo reduction leaves, given the threshold `ssthresh()` just returned.
    // Linux reaches that threshold through PRR (`tcp_enter_cwr`); ns-3 sets it at once.
    virtual std::uint32_t cwnd_on_ece(const Sock& sk, std::uint32_t new_ssthresh) const;
    // Linux `.set_state` / ns-3 `CongestionStateSet`; `sk.ca_state` still holds the old state.
    virtual void set_state(Sock&, CaState) {}
    // Linux `.cwnd_event` (and `.cwnd_event_tx_start`) / ns-3 `CwndEvent`.
    virtual void cwnd_event(Sock&, CaEvent) {}
    // Linux `.in_ack_event`: every acceptable acknowledgement, after the counters moved.
    virtual void in_ack_event(Sock&, bool /*ece*/) {}
    // Linux `.pkts_acked` / ns-3 `PktsAcked`: every acknowledgement that advanced SND.UNA.
    virtual void pkts_acked(Sock&, const AckSample&) {}
    // Whether the connection must time segments for `AckSample::rtt`.
    virtual bool wants_rtt_samples() const { return false; }
    // Linux `TCP_CONG_NEEDS_ECN`.
    virtual bool needs_ecn() const { return false; }
    // Linux `.cong_control` / ns-3 `HasCongControl` + `CongControl` (issue #298): the algorithm
    // sets the window and the pacing rate itself on every acknowledgement, from the delivery-rate
    // sample, and the connection's own window arithmetic - slow start, the flavour's recovery
    // arithmetic, PRR, the ECN reduction - stands aside (sim/docs/tcp.md says where).
    virtual bool has_cong_control() const { return false; }
    virtual void cong_control(Sock&, const RateSample&) {}
    // Linux `SK_PACING_NEEDED`, which BBR's `init` sets: the connection paces its transmissions.
    virtual bool needs_pacing() const { return false; }
};

std::unique_ptr<CongestionOps> make_congestion_ops(Algorithm a, const Options& o = {});

// Test seam: when set, every connection hands the algorithm it creates through this function and
// uses what it returns (the lifecycle tests wrap it in a recorder that forwards every call).
// Set it before a simulation runs and clear it after; it is not synchronised.
using OpsWrapperForTest = std::function<std::unique_ptr<CongestionOps>(std::unique_ptr<CongestionOps>)>;
void set_ops_wrapper_for_test(OpsWrapperForTest w);
std::unique_ptr<CongestionOps> wrap_for_test(std::unique_ptr<CongestionOps> ops);

// Linux `tcp_is_cwnd_limited`, in bytes.
bool is_cwnd_limited(const Sock& sk);

// Proportional Rate Reduction (RFC 6937, revised as RFC 9937), ported from ns-3's
// TcpPrrRecovery (src/cc_prr.cpp carries the provenance). The connection calls `enter` on the
// fast retransmit, `on_ack` on every later acknowledgement of the recovery and `bytes_sent` for
// everything it transmits in it; each of the first two sets `st.cwnd` to `bytes_in_flight +
// sndcnt`, the window the send loop then fills.
struct RecoveryState {
    std::uint32_t cwnd = 0, ssthresh = 0, mss = 0;
    std::uint32_t bytes_in_flight = 0;  // the RFC 6675 pipe, after this ACK
    bool sack = true;
    bool safe_ack = false;  // RFC 9937 safeACK: this ACK advanced SND.UNA (see sim/docs/tcp.md)
};
class PrrRecovery {
public:
    // ns-3 EnterRecovery(tcb, dupAckCount, unAckDataCount, deliveredBytes, bytesSacked).
    void enter(RecoveryState& st, std::uint32_t unack, std::uint32_t delivered, std::uint32_t sacked);
    // ns-3 DoRecovery(tcb, deliveredBytes, isDupAck).
    void on_ack(RecoveryState& st, std::uint32_t delivered, bool is_dupack);
    // ns-3 UpdateBytesSent.
    void bytes_sent(std::uint32_t n) { prr_out_ += n; }
    std::uint32_t prr_delivered() const { return prr_delivered_; }
    std::uint32_t prr_out() const { return prr_out_; }
    std::uint32_t recover_fs() const { return recover_fs_; }

private:
    std::uint32_t prr_delivered_ = 0, prr_out_ = 0, recover_fs_ = 0;
};

// Linux's `cubic_root` (tcp_cubic.c), exposed for its known-answer test.
std::uint32_t cubic_root_for_test(std::uint64_t a);
// CUBIC's W_max and K (in 1/1024 s) and origin, for the tests; nullopt for another algorithm.
struct CubicProbe {
    std::uint32_t last_max_cwnd = 0, bic_K = 0, origin = 0, epoch_start = 0, tcp_cwnd = 0;
};
std::optional<CubicProbe> cubic_probe_for_test(const CongestionOps& ops);
// DCTCP's alpha (in 1/1024), loss_cwnd (segments) and receiver CE state, for the tests.
struct DctcpProbe {
    std::uint32_t alpha = 0, loss_cwnd = 0;
    bool ce_state = false;
};
std::optional<DctcpProbe> dctcp_probe_for_test(const CongestionOps& ops);

// BBRv1's state (Linux `struct bbr`), for the tests and the statistics.
enum class BbrMode : std::uint8_t { startup = 0, drain = 1, probe_bw = 2, probe_rtt = 3 };
struct BbrProbe {
    BbrMode mode = BbrMode::startup;
    std::uint32_t pacing_gain = 0, cwnd_gain = 0;  // in 1/256 (BBR_UNIT)
    std::uint32_t cycle_idx = 0;
    bool full_bw_reached = false;
    std::uint32_t full_bw_cnt = 0;
    std::uint32_t max_bw = 0;  // packets per us << 24 (BW_UNIT)
    std::uint32_t bw = 0;      // the one in use: lt_bw when lt_use_bw
    std::uint32_t min_rtt_us = 0;
    std::uint32_t rtt_cnt = 0;
    bool lt_use_bw = false;
    std::uint32_t prior_cwnd = 0;
    bool packet_conservation = false;
};
std::optional<BbrProbe> bbr_probe_for_test(const CongestionOps& ops);
// Linux `bbr_reset_startup_mode` / the DRAIN transition of `bbr_check_drain` /
// `bbr_reset_probe_bw_mode` / the PROBE_RTT transition of `bbr_update_min_rtt`, followed by
// `bbr_update_gains`: what ns-3's tcp-bbr-test.cc drives through EnterStartup, EnterDrain,
// EnterProbeBW and EnterProbeRTT.
void bbr_enter_mode_for_test(CongestionOps& ops, Sock& sk, BbrMode m);

}  // namespace netlab::tcp::cc
