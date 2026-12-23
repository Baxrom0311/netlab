// SPDX-License-Identifier: GPL-2.0-or-later
//
// PROVENANCE. DCTCP (RFC 8257), ported from two sources:
//  - sender: the Linux kernel's net/ipv4/tcp_dctcp.c, git blob
//    5b457f68a581ba9bfa2687a13fa6f1fd4a3f115b, copied on 2026-12-22 into
//    ~/.cache/import-survey/linux-cc/ from torvalds/linux (no commit recorded with the copy; the
//    blob id names the exact contents). Licence GPL-2.0-or-later (the file's SPDX line). Authors
//    per the file: Daniel Borkmann, Florian Westphal, Glenn Judd. Also Linux's
//    tcp_reno_cong_avoid (net/ipv4/tcp_cong.c, blob 526f6ef12a4b2bf3d22c8eae14f48eaef07215aa),
//    which DCTCP uses as its `.cong_avoid`.
//  - receiver: Linux keeps it in net/ipv4/tcp_dctcp.h, which the copy above does not include,
//    so the receiver's CE state machine is ns-3's TcpDctcp::CeState0to1 / CeState1to0
//    (src/internet/model/tcp-dctcp.cc, ns-3-dev 8e24dcabcfe202dd00184eb362b56cfc3064fcd9,
//    GPL-2.0-only, Copyright (c) 2017 NITK Surathkal), with RFC 8257 section 3.2's immediate
//    ACK on a change of CE state.
//
// What was changed, and nothing else:
//  - the window is in bytes on our side; the arithmetic runs in segments as Linux's does, on
//    cwnd / MSS. `delivered` and `delivered_ce` are bytes (Linux counts segments); alpha's
//    update divides one by the other, so the ratio is the same, and the shifted product is
//    taken in 64 bits.
//  - the module parameters are constants at their Linux defaults (g = 1/16), except
//    `dctcp_alpha_on_init`, which is an option for the tests.
//  - PLB (Protective Load Balancing: tcp_plb_*) is dropped - there is no flow-label rehash to
//    drive. `undo_cwnd`, `get_info` and BTF registration are dropped.
//  - the fall-back to "dctcp-reno" when ECN was not negotiated is a flag, not a second ops table.
//  - the receiver asks the connection for what ns-3 does through the socket (the earlier
//    delayed ACK with the previous ECE, an immediate ACK, ECE on every ACK); see cc.hpp `Sock`.
//  - the window reduction on ECE is the hook's: cwnd = ssthresh at once, as ns-3 does. Linux
//    paces it with PRR through CWR (tcp_cwnd_reduction); that is refused, sim/docs/tcp.md, "Refused, by name".
#include <algorithm>
#include <cstdint>
#include <memory>

#include "netlab/tcp/cc.hpp"

namespace netlab::tcp::cc {

std::unique_ptr<CongestionOps> make_dctcp(const Options& o);

namespace {

using u32 = std::uint32_t;
using u64 = std::uint64_t;

constexpr u32 DCTCP_MAX_ALPHA = 1024U;
constexpr u32 dctcp_shift_g = 4;  // g = 1/2^4

class Dctcp final : public CongestionOps {
public:
    explicit Dctcp(const Options& o) : alpha_on_init_(o.dctcp_alpha_on_init) {}
    Algorithm id() const override { return Algorithm::dctcp; }
    std::string_view name() const override { return "DCTCP"; }
    bool needs_ecn() const override { return true; }

    // dctcp_init.
    void init(Sock& sk) override {
        reno_ = !sk.ecn_ok;
        prior_rcv_nxt_valid_ = false;
        alpha_ = std::min(alpha_on_init_, DCTCP_MAX_ALPHA);
        loss_cwnd_ = 0;
        ce_state_ = false;
        reset(sk);
    }

    // dctcp_ssthresh (tcp_reno_ssthresh when falling back).
    std::uint32_t ssthresh(Sock& sk, std::uint32_t /*bytes_in_flight*/) override {
        const u32 cwnd = sk.mss ? sk.cwnd / sk.mss : 0;
        if (reno_) return std::max(cwnd >> 1U, 2U) * sk.mss;
        loss_cwnd_ = cwnd;
        return std::max(cwnd - ((cwnd * alpha_) >> 11U), 2U) * sk.mss;
    }

    // tcp_reno_cong_avoid: tcp_slow_start, then tcp_cong_avoid_ai(cwnd).
    void cong_avoid(Sock& sk, std::uint32_t acked_bytes) override {
        if (sk.mss == 0) return;
        acked_rem_ += acked_bytes;
        u32 acked = acked_rem_ / sk.mss;
        acked_rem_ %= sk.mss;
        if (!is_cwnd_limited(sk)) return;
        u32 cwnd = sk.cwnd / sk.mss;
        const u32 ssthresh = sk.ssthresh / sk.mss;
        if (cwnd < ssthresh) {
            const u32 c = std::min(cwnd + acked, ssthresh);
            acked -= c - cwnd;
            cwnd = c;
            if (acked == 0) {
                set_cwnd(sk, cwnd);
                return;
            }
        }
        const u32 w = cwnd;
        if (cwnd_cnt_ >= w) {
            cwnd_cnt_ = 0;
            ++cwnd;
        }
        cwnd_cnt_ += acked;
        if (cwnd_cnt_ >= w) {
            const u32 delta = cwnd_cnt_ / w;
            cwnd_cnt_ -= delta * w;
            cwnd += delta;
        }
        set_cwnd(sk, cwnd);
    }

    // dctcp_update_alpha.
    void in_ack_event(Sock& sk, bool /*ece*/) override {
        if (reno_) return;
        if (seq_lt(sk.snd_una, next_seq_)) return;
        const u64 delivered = sk.delivered - old_delivered_;
        u64 delivered_ce = sk.delivered_ce - old_delivered_ce_;
        u32 alpha = alpha_;
        // alpha = (1 - g) * alpha + g * F; min_not_zero(alpha, alpha >> g)
        const u32 dec = (alpha >> dctcp_shift_g) == 0 ? alpha : std::min(alpha, alpha >> dctcp_shift_g);
        alpha -= dec;
        if (delivered_ce != 0) {
            delivered_ce <<= (10 - dctcp_shift_g);
            delivered_ce /= std::max<u64>(1, delivered);
            alpha = static_cast<u32>(std::min<u64>(alpha + delivered_ce, DCTCP_MAX_ALPHA));
        }
        alpha_ = alpha;
        reset(sk);
    }

    // dctcp_state: a fast retransmission halves, whatever alpha says (RFC 8257 section 3.5).
    void set_state(Sock& sk, CaState s) override {
        if (s == CaState::cwr || s == CaState::recovery || s == CaState::loss) cwnd_cnt_ = 0;
        if (!reno_ && s == CaState::recovery && s != sk.ca_state) react_to_loss(sk);
    }

    // dctcp_cwnd_event.
    void cwnd_event(Sock& sk, CaEvent ev) override {
        switch (ev) {
            case CaEvent::ecn_is_ce:
            case CaEvent::ecn_no_ce: ece_ack_update(sk, ev == CaEvent::ecn_is_ce); break;
            case CaEvent::loss:
                if (!reno_) react_to_loss(sk);
                break;
            default: break;
        }
    }

    u32 alpha() const { return alpha_; }
    u32 loss_cwnd() const { return loss_cwnd_; }
    bool ce_state() const { return ce_state_; }

private:
    void set_cwnd(Sock& sk, u32 segs) const {
        const u64 bytes = static_cast<u64>(segs) * sk.mss;
        sk.cwnd = static_cast<u32>(std::min<u64>(bytes, 0xFFFF'FFFFULL - sk.mss));
    }
    // dctcp_reset.
    void reset(const Sock& sk) {
        next_seq_ = sk.snd_nxt;
        old_delivered_ = sk.delivered;
        old_delivered_ce_ = sk.delivered_ce;
    }
    // dctcp_react_to_loss.
    void react_to_loss(Sock& sk) {
        const u32 cwnd = sk.mss ? sk.cwnd / sk.mss : 0;
        loss_cwnd_ = cwnd;
        sk.ssthresh = std::max(cwnd >> 1U, 2U) * sk.mss;
    }
    // The receiver: ns-3 CeState0to1 / CeState1to0. On a change of CE state an ACK that was
    // being delayed goes out first, carrying the previous state, and this segment is
    // acknowledged at once; from then on every ACK carries the new state.
    void ece_ack_update(Sock& sk, bool ce) {
        sk.ack_prior_now = false;
        sk.ack_now = false;
        if (ce != ce_state_) {
            if (sk.ack_pending && prior_rcv_nxt_valid_) sk.ack_prior_now = true;
            sk.ack_now = true;
        }
        prior_rcv_nxt_valid_ = true;
        ce_state_ = ce;
        sk.ece_echo = ce;
    }

    u32 alpha_on_init_;
    bool reno_ = false;
    u32 alpha_ = DCTCP_MAX_ALPHA, loss_cwnd_ = 0;
    Seq next_seq_ = 0;
    std::uint64_t old_delivered_ = 0, old_delivered_ce_ = 0;
    bool ce_state_ = false, prior_rcv_nxt_valid_ = false;
    u32 cwnd_cnt_ = 0, acked_rem_ = 0;
};

}  // namespace

std::unique_ptr<CongestionOps> make_dctcp(const Options& o) { return std::make_unique<Dctcp>(o); }

std::optional<DctcpProbe> dctcp_probe_for_test(const CongestionOps& ops) {
    if (const auto* d = dynamic_cast<const Dctcp*>(&ops)) return DctcpProbe{d->alpha(), d->loss_cwnd(), d->ce_state()};
    return std::nullopt;
}

}  // namespace netlab::tcp::cc
