#pragma once
// The congestion-control hook (issue #294): what `tcp_conn_v3` asks a congestion-control
// algorithm, and the state it lets one read and change. The shape is Linux's
// `struct tcp_congestion_ops` (include/net/tcp.h; net/ipv4/tcp_cong.c) and ns-3's
// `TcpCongestionOps` (src/internet/model/tcp-congestion-ops.h), in bytes as the model and ns-3
// keep the window, not in segments as Linux does. sim/docs/tcp.md, "Congestion-control hook",
// says where the connection calls each operation and why the reference flavours are unchanged.
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>

#include "netlab/core/time.hpp"
#include "netlab/tcp/seq.hpp"

namespace netlab::tcp::cc {

// Linux `enum tcp_ca_state` / ns-3 `TcpSocketState::TcpCongState_t`.
enum class CaState : std::uint8_t { open, disorder, cwr, recovery, loss };

// Linux `enum tcp_ca_event` / ns-3 `TcpSocketState::TcpCAEvent_t` (the ones a sender raises).
enum class CaEvent : std::uint8_t { tx_start, cwnd_restart, complete_cwr, loss, ecn_no_ce, ecn_is_ce };

enum class Algorithm : std::uint8_t { reference };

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
    CaState ca_state = CaState::open;
    // DCTCP's counters, in bytes: everything newly acknowledged, and the part of it that an
    // acknowledgement carrying ECE covered. Linux counts segments (`delivered`, `delivered_ce`).
    std::uint64_t delivered = 0, delivered_ce = 0;
    // Receiver side, written by `cwnd_event(ecn_is_ce / ecn_no_ce)`.
    bool ece_echo = false;       // echo ECE on every acknowledgement from now on
    bool ack_now = false;        // acknowledge this segment at once
    bool ack_prior_now = false;  // first send the delayed acknowledgement with the previous ECE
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
};

std::unique_ptr<CongestionOps> make_congestion_ops(Algorithm a);

// Linux `tcp_is_cwnd_limited` in bytes: in slow start, cwnd below twice the flight; otherwise
// the flight filled the window to within one segment.
bool is_cwnd_limited(const Sock& sk);

}  // namespace netlab::tcp::cc
