// SPDX-License-Identifier: GPL-2.0 OR BSD-3-Clause
//
// PROVENANCE. BBR congestion control, version 1, ported from the Linux kernel, stable tag v6.12
// (commit adc218676eef25575469234709c2d87185ca223a), fetched on 2026-12-23 from git.kernel.org
// into ~/.cache/import-survey/linux-cc/v6.12/:
//   net/ipv4/tcp_bbr.c   git blob 760941e55153e6614e1043f674a720ad46fa9169  (all of it)
// Licence: GPL-2.0 OR BSD-3-Clause (the SPDX line of torvalds/linux master's copy of the same
// file; v6.12's copy has no SPDX line and the module says MODULE_LICENSE("Dual BSD/GPL")).
// Authors per the file: Neal Cardwell, Yuchung Cheng, Soheil Hassas Yeganeh, Van Jacobson.
// Cross-read with ns-3's src/internet/model/tcp-bbr.cc (ns-3.46 = ns-3-dev 8e24dcab), which is
// NOT what this follows: ns-3 implements draft-cardwell-iccrg-bbr-congestion-control in floating
// point and without Linux's long-term ("policer") bandwidth sampling; sim/docs/tcp.md lists the
// differences that the oracle comparison shows.
//
// What was changed, and nothing else:
//  - the window is in bytes on our side; BBR runs in packets exactly as Linux does, on
//    cwnd / MSS, and writes back packets * MSS. ssthresh likewise (capped at 2^31 - 1 bytes).
//  - the `tcp_sock` fields BBR reads are the `cc::Sock` fields of the same names, maintained by
//    the connection's RateSampler (src/cc_rate.cpp); `tcp_jiffies32` is whole milliseconds of
//    simulation time (HZ = 1000), the microsecond and nanosecond clocks are truncated from
//    integer picoseconds. No floating point anywhere.
//  - `get_random_u32_below(bbr_cycle_rand)` draws from the connection's own random stream, so the
//    ProbeBW phase is reproducible from the simulation seed.
//  - no TSO: `bbr_tso_segs_goal` keeps Linux's arithmetic (it decides the quantization budget)
//    with GSO_LEGACY_MAX_SIZE = 65536 and MAX_TCP_HEADER = 320, x86-64's value.
//  - `.min_tso_segs`, `.sndbuf_expand`, `.get_info`, `.undo_cwnd` (the model never undoes a
//    window reduction) and the BTF/kfunc registration are dropped.
#include <algorithm>
#include <cstdint>
#include <memory>

#include "netlab/rng/generator.hpp"
#include "netlab/tcp/cc.hpp"

namespace netlab::tcp::cc {

std::unique_ptr<CongestionOps> make_bbr(const Options& o);

namespace {

using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s32 = std::int32_t;
using u64 = std::uint64_t;
using s64 = std::int64_t;

// Scale factor for rate in pkt/uSec unit to avoid truncation in bandwidth estimation. The rate
// unit ~= (1500 bytes / 1 usec / 2^24) ~= 715 bps.
constexpr int BW_SCALE = 24;
constexpr u64 BW_UNIT = u64{1} << BW_SCALE;
constexpr int BBR_SCALE = 8;  // scaling factor for fractions in BBR (e.g. gains)
constexpr u32 BBR_UNIT = 1u << BBR_SCALE;

constexpr u32 TCP_INIT_CWND = 10;
constexpr u32 TCP_INFINITE_SSTHRESH = 0x7fffffff;
constexpr u32 HZ = 1000;
constexpr u64 USEC_PER_SEC = 1'000'000;
constexpr u64 USEC_PER_MSEC = 1000;
constexpr u64 NSEC_PER_USEC = 1000;
constexpr u32 GSO_LEGACY_MAX_SIZE = 65536;
constexpr u32 MAX_TCP_HEADER = 320;

constexpr u32 CYCLE_LEN = 8;  // number of phases in a pacing gain cycle
// Window length of bw filter (in rounds):
constexpr u32 bbr_bw_rtts = CYCLE_LEN + 2;
// Window length of min_rtt filter (in sec):
constexpr u32 bbr_min_rtt_win_sec = 10;
// Minimum time (in ms) spent at bbr_cwnd_min_target in BBR_PROBE_RTT mode:
constexpr u32 bbr_probe_rtt_mode_ms = 200;
// Skip TSO below the following bandwidth (bits/sec):
constexpr u64 bbr_min_tso_rate = 1200000;
// Pace at ~1% below estimated bw, on average, to reduce queue at bottleneck.
constexpr u64 bbr_pacing_margin_percent = 1;
// We use a high_gain value of 2/ln(2) because it's the smallest pacing gain that will allow a
// smoothly increasing pacing rate that will double each RTT and send the same number of packets
// per RTT that an un-paced, slow-starting Reno or CUBIC flow would:
constexpr u32 bbr_high_gain = BBR_UNIT * 2885 / 1000 + 1;
// The pacing gain of 1/high_gain in BBR_DRAIN is calculated to typically drain the queue
// created in BBR_STARTUP in a single round:
constexpr u32 bbr_drain_gain = BBR_UNIT * 1000 / 2885;
// The gain for deriving steady-state cwnd tolerates delayed/stretched ACKs:
constexpr u32 bbr_cwnd_gain = BBR_UNIT * 2;
// The pacing_gain values for the PROBE_BW gain cycle, to discover/share bw:
constexpr u32 bbr_pacing_gain[CYCLE_LEN] = {
    BBR_UNIT * 5 / 4,                            // probe for more available bw
    BBR_UNIT * 3 / 4,                            // drain queue and/or yield bw to other flows
    BBR_UNIT, BBR_UNIT, BBR_UNIT,                // cruise at 1.0*bw to utilize pipe,
    BBR_UNIT, BBR_UNIT, BBR_UNIT};               // without creating excess queue...
// Randomize the starting gain cycling phase over N phases:
constexpr u32 bbr_cycle_rand = 7;
// Try to keep at least this many packets in flight, if things go smoothly. For smooth
// functioning, a sliding window protocol ACKing every other packet needs at least 4 packets in
// flight:
constexpr u32 bbr_cwnd_min_target = 4;
// To estimate if BBR_STARTUP mode (i.e. high_gain) has filled pipe...
// If bw has increased significantly (1.25x), there may be more bw available:
constexpr u32 bbr_full_bw_thresh = BBR_UNIT * 5 / 4;
// But after 3 rounds w/o significant bw growth, estimate pipe is full:
constexpr u32 bbr_full_bw_cnt = 3;
// "long-term" ("LT") bandwidth estimator parameters...
// The minimum number of rounds in an LT bw sampling interval:
constexpr u32 bbr_lt_intvl_min_rtts = 4;
// If lost/delivered ratio > 20%, interval is "lossy" and we may be policed:
constexpr u32 bbr_lt_loss_thresh = 50;
// If 2 intervals have a bw ratio <= 1/8, their bw is "consistent":
constexpr u32 bbr_lt_bw_ratio = BBR_UNIT / 8;
// If 2 intervals have a bw diff <= 4 Kbit/sec their bw is "consistent":
constexpr u32 bbr_lt_bw_diff = 4000 / 8;
// If we estimate we're policed, use lt_bw for this many round trips:
constexpr u32 bbr_lt_bw_max_rtts = 48;
// Gain factor for adding extra_acked to target cwnd:
constexpr u32 bbr_extra_acked_gain = BBR_UNIT;
// Window length of extra_acked window.
constexpr u32 bbr_extra_acked_win_rtts = 5;
// Max allowed val for ack_epoch_acked, after which sampling epoch is reset
constexpr u32 bbr_ack_epoch_acked_reset_thresh = 1U << 20;
// Time period for clamping cwnd increment due to ack aggregation
constexpr u32 bbr_extra_acked_max_us = 100 * 1000;

constexpr u32 TCP_CA_Open = 0, TCP_CA_Recovery = 3, TCP_CA_Loss = 4;

// Linux `after()` on 32-bit values.
bool after32(u32 a, u32 b) { return static_cast<s32>(b - a) < 0; }
bool before32(u32 a, u32 b) { return after32(b, a); }
s64 us_delta(u64 t1, u64 t0) { return t1 > t0 ? static_cast<s64>(t1 - t0) : 0; }
constexpr u32 msecs_to_jiffies(u32 ms) { return ms; }  // HZ = 1000

class Bbr final : public CongestionOps {
public:
    Algorithm id() const override { return Algorithm::bbr; }
    std::string_view name() const override { return "BBR"; }
    bool has_cong_control() const override { return true; }
    bool needs_pacing() const override { return true; }
    bool wants_rtt_samples() const override { return false; }

    // ---- the socket, in Linux's units ----
    struct Tp {
        Sock* sk;
        u32 cwnd;      // packets
        u32 ssthresh;  // packets
    };

    void init(Sock& sk) override {
        Tp tp = load(sk);
        prior_cwnd_ = 0;
        tp.ssthresh = TCP_INFINITE_SSTHRESH;
        rtt_cnt_ = 0;
        next_rtt_delivered_ = sk.delivered_pkts;
        prev_ca_state_ = TCP_CA_Open;
        packet_conservation_ = false;
        probe_rtt_done_stamp_ = 0;
        probe_rtt_round_done_ = false;
        min_rtt_us_ = sk.min_rtt_us;
        min_rtt_stamp_ = jiffies(sk);
        bw_.reset(rtt_cnt_, 0);  // init max bw to 0
        has_seen_rtt_ = false;
        init_pacing_rate_from_rtt(tp);
        round_start_ = false;
        idle_restart_ = false;
        full_bw_reached_ = false;
        full_bw_ = 0;
        full_bw_cnt_ = 0;
        cycle_mstamp_ = 0;
        cycle_idx_ = 0;
        reset_lt_bw_sampling(tp);
        reset_startup_mode();
        ack_epoch_mstamp_ = sk.mstamp_us;
        ack_epoch_acked_ = 0;
        extra_acked_win_rtts_ = 0;
        extra_acked_win_idx_ = 0;
        extra_acked_[0] = 0;
        extra_acked_[1] = 0;
        store(tp);
    }

    // `bbr_ssthresh`: entering Recovery or Loss, or an ECN reduction. Only saves the window.
    std::uint32_t ssthresh(Sock& sk, std::uint32_t) override {
        Tp tp = load(sk);
        save_cwnd(tp);
        return sk.ssthresh;
    }
    // BBR has no `.cong_avoid`; the connection does not call it when `has_cong_control()`.
    void cong_avoid(Sock&, std::uint32_t) override {}
    std::uint32_t cwnd_on_ece(const Sock& sk, std::uint32_t) const override { return sk.cwnd; }

    void cwnd_event(Sock& sk, CaEvent event) override {
        if (event == CaEvent::tx_start && sk.app_limited) {
            Tp tp = load(sk);
            idle_restart_ = true;
            ack_epoch_mstamp_ = sk.mstamp_us;
            ack_epoch_acked_ = 0;
            // Avoid pointless buffer overflows: pace at est. bw if we don't need more speed
            // (we're restarting from idle and app-limited).
            if (mode_ == BbrMode::probe_bw)
                set_pacing_rate(tp, bw(), BBR_UNIT);
            else if (mode_ == BbrMode::probe_rtt)
                check_probe_rtt_done(tp);
            store(tp);
        }
    }

    void set_state(Sock& sk, CaState new_state) override {
        if (static_cast<u32>(new_state) == TCP_CA_Loss) {
            Tp tp = load(sk);
            RateSample rs{};
            rs.losses = 1;
            prev_ca_state_ = TCP_CA_Loss;
            full_bw_ = 0;
            round_start_ = true;  // treat RTO like end of a round
            lt_bw_sampling(tp, rs);
            store(tp);
        }
    }

    // `bbr_main`.
    void cong_control(Sock& sk, const RateSample& rs) override {
        Tp tp = load(sk);
        update_model(tp, rs);
        const u32 b = bw();
        set_pacing_rate(tp, b, pacing_gain_);
        set_cwnd(tp, rs, rs.acked_sacked, b, cwnd_gain_);
        store(tp);
    }

    BbrProbe probe() const {
        BbrProbe p;
        p.mode = mode_;
        p.pacing_gain = pacing_gain_;
        p.cwnd_gain = cwnd_gain_;
        p.cycle_idx = cycle_idx_;
        p.full_bw_reached = full_bw_reached_;
        p.full_bw_cnt = full_bw_cnt_;
        p.max_bw = max_bw();
        p.bw = bw();
        p.min_rtt_us = min_rtt_us_;
        p.rtt_cnt = rtt_cnt_;
        p.lt_use_bw = lt_use_bw_;
        p.prior_cwnd = prior_cwnd_;
        p.packet_conservation = packet_conservation_;
        return p;
    }

    void enter_for_test(Sock& sk, BbrMode m) {
        Tp tp = load(sk);
        switch (m) {
            case BbrMode::startup: reset_startup_mode(); break;
            case BbrMode::drain:
                mode_ = BbrMode::drain;
                tp.ssthresh = inflight(tp, max_bw(), BBR_UNIT);
                break;
            case BbrMode::probe_bw: reset_probe_bw_mode(tp); break;
            case BbrMode::probe_rtt:
                mode_ = BbrMode::probe_rtt;
                save_cwnd(tp);
                probe_rtt_done_stamp_ = 0;
                break;
        }
        update_gains();
        store(tp);
    }

private:
    static Tp load(Sock& sk) {
        const u32 mss = sk.mss ? sk.mss : 1;
        const u64 ss = sk.ssthresh / mss;
        return Tp{&sk, std::max<u32>(sk.cwnd / mss, 1u), static_cast<u32>(std::min<u64>(ss, TCP_INFINITE_SSTHRESH))};
    }
    static void store(const Tp& tp) {
        Sock& sk = *tp.sk;
        const u64 mss = sk.mss ? sk.mss : 1;
        sk.cwnd = static_cast<u32>(std::min<u64>(u64{tp.cwnd} * mss, 0x7fffffffu));
        sk.ssthresh = static_cast<u32>(std::min<u64>(u64{tp.ssthresh} * mss, 0x7fffffffu));
    }
    static u32 jiffies(const Sock& sk) { return static_cast<u32>(static_cast<u64>(sk.now.ps() / 1'000'000'000)); }

    // Do we estimate that STARTUP filled the pipe?
    bool full_bw_reached() const { return full_bw_reached_; }
    // Return the windowed max recent bandwidth sample, in pkts/uS << BW_SCALE.
    u32 max_bw() const { return bw_.get(); }
    // Return the estimated bandwidth of the path, in pkts/uS << BW_SCALE.
    u32 bw() const { return lt_use_bw_ ? lt_bw_ : max_bw(); }
    // Return maximum extra acked in past k-2k round trips, where k = bbr_extra_acked_win_rtts.
    u16 extra_acked() const { return std::max(extra_acked_[0], extra_acked_[1]); }

    // Return rate in bytes per second, optionally with a gain. The order here is chosen
    // carefully to avoid overflow of u64. This should work for input rates of up to 2.9Tbit/sec
    // and gain of 2.89x.
    static u64 rate_bytes_per_sec(const Tp& tp, u64 rate, u32 gain) {
        const unsigned int mss = tp.sk->mss;
        rate *= mss;
        rate *= gain;
        rate >>= BBR_SCALE;
        rate *= USEC_PER_SEC / 100 * (100 - bbr_pacing_margin_percent);
        return rate >> BW_SCALE;
    }
    // Convert a BBR bw and gain factor to a pacing rate in bytes per second.
    static u64 bw_to_pacing_rate(const Tp& tp, u32 bw, u32 gain) {
        u64 rate = bw;
        rate = rate_bytes_per_sec(tp, rate, gain);
        rate = std::min<u64>(rate, tp.sk->max_pacing_rate);
        return rate;
    }
    // Initialize pacing rate to: high_gain * init_cwnd / RTT.
    void init_pacing_rate_from_rtt(Tp& tp) {
        u64 bw;
        u32 rtt_us;
        if (tp.sk->srtt_us) {  // any RTT sample yet?
            rtt_us = std::max<u32>(tp.sk->srtt_us >> 3, 1U);
            has_seen_rtt_ = true;
        } else {  // no RTT sample yet
            rtt_us = USEC_PER_MSEC;  // use nominal default RTT
        }
        bw = u64{tp.cwnd} * BW_UNIT;
        bw /= rtt_us;
        tp.sk->pacing_rate = bw_to_pacing_rate(tp, static_cast<u32>(bw), bbr_high_gain);
    }
    // Pace using current bw estimate and a gain factor.
    void set_pacing_rate(Tp& tp, u32 bw, u32 gain) {
        const u64 rate = bw_to_pacing_rate(tp, bw, gain);
        if (!has_seen_rtt_ && tp.sk->srtt_us) init_pacing_rate_from_rtt(tp);
        if (full_bw_reached() || rate > tp.sk->pacing_rate) tp.sk->pacing_rate = rate;
    }
    // override sysctl_tcp_min_tso_segs
    static u32 min_tso_segs(const Tp& tp) { return tp.sk->pacing_rate < (bbr_min_tso_rate >> 3) ? 1 : 2; }
    // Return the number of segments BBR would like in a TSO/GSO skb, given a particular max gso
    // size as a constraint.
    static u32 tso_segs_goal(const Tp& tp) {
        // Sort of tcp_tso_autosize() but ignoring driver provided sk_gso_max_size.
        const u64 bytes = std::min<u64>(tp.sk->pacing_rate >> tp.sk->pacing_shift,
                                        GSO_LEGACY_MAX_SIZE - 1 - MAX_TCP_HEADER);
        const u32 segs = std::max<u32>(static_cast<u32>(bytes / tp.sk->mss), min_tso_segs(tp));
        return std::min<u32>(segs, 0x7FU);
    }
    // Save "last known good" cwnd so we can restore it after losses or PROBE_RTT
    void save_cwnd(const Tp& tp) {
        if (prev_ca_state_ < TCP_CA_Recovery && mode_ != BbrMode::probe_rtt)
            prior_cwnd_ = tp.cwnd;  // this cwnd is good enough
        else  // loss recovery or BBR_PROBE_RTT have temporarily cut cwnd
            prior_cwnd_ = std::max(prior_cwnd_, tp.cwnd);
    }
    // Calculate bdp based on min RTT and the estimated bottleneck bandwidth: bdp = ceil(bw *
    // min_rtt * gain). The key factor, gain, controls the amount of queue.
    u32 bdp(u32 bw, u32 gain) const {
        // If we've never had a valid RTT sample, cap cwnd at the initial default.
        if (min_rtt_us_ == ~0U) return TCP_INIT_CWND;  // be safe: cap at default initial cwnd
        const u64 w = u64{bw} * min_rtt_us_;
        // Apply a gain to the given value, remove the BW_SCALE shift, and round the value up to
        // avoid a negative feedback loop.
        return static_cast<u32>((((w * gain) >> BBR_SCALE) + BW_UNIT - 1) / BW_UNIT);
    }
    // To achieve full performance in high-speed paths, we budget enough cwnd to fit full-sized
    // skbs in-flight on both end hosts to fully utilize the path.
    u32 quantization_budget(const Tp& tp, u32 cwnd) const {
        // Allow enough full-sized skbs in flight to utilize end systems.
        cwnd += 3 * tso_segs_goal(tp);
        // Reduce delayed ACKs by rounding up cwnd to the next even number.
        cwnd = (cwnd + 1) & ~1U;
        // Ensure gain cycling gets inflight above BDP even for small BDPs.
        if (mode_ == BbrMode::probe_bw && cycle_idx_ == 0) cwnd += 2;
        return cwnd;
    }
    // Find inflight based on min RTT and the estimated bottleneck bandwidth.
    u32 inflight(const Tp& tp, u32 bw, u32 gain) const { return quantization_budget(tp, bdp(bw, gain)); }
    // With pacing at lower layers, there's often less data "in the network" than "in flight".
    // With TSQ and departure time pacing at lower layers (e.g. fq), we often have several skbs
    // queued in the pacing layer with a pre-scheduled earliest departure time (EDT). BBR adapts
    // its pacing rate based on the inflight level that it estimates has already been
    // "baked in" by previous departure time decisions.
    u32 packets_in_net_at_edt(const Tp& tp, u32 inflight_now) const {
        const u64 now_ns = tp.sk->clock_ns;
        const u64 edt_ns = std::max(tp.sk->wstamp_ns, now_ns);
        const u64 interval_us = (edt_ns - now_ns) / NSEC_PER_USEC;
        const u32 interval_delivered = static_cast<u32>((u64{bw()} * interval_us) >> BW_SCALE);
        u32 inflight_at_edt = inflight_now;
        if (pacing_gain_ > BBR_UNIT)                    // increasing inflight
            inflight_at_edt += tso_segs_goal(tp);       // include EDT skb
        if (interval_delivered >= inflight_at_edt) return 0;
        return inflight_at_edt - interval_delivered;
    }
    // Find the cwnd increment based on estimate of ack aggregation
    u32 ack_aggregation_cwnd() const {
        u32 max_aggr_cwnd, aggr_cwnd = 0;
        if (bbr_extra_acked_gain && full_bw_reached()) {
            max_aggr_cwnd = static_cast<u32>((u64{bw()} * bbr_extra_acked_max_us) / BW_UNIT);
            aggr_cwnd = (bbr_extra_acked_gain * extra_acked()) >> BBR_SCALE;
            aggr_cwnd = std::min(aggr_cwnd, max_aggr_cwnd);
        }
        return aggr_cwnd;
    }
    // An optimization in BBR to reduce losses: On the first round of recovery, we follow the
    // packet conservation principle: send P packets per P packets acked. After that, we
    // slow-start and send at most 2*P packets per P packets acked. After recovery finishes, or
    // upon undo, we restore the cwnd we had when recovery started (capped by the target cwnd
    // based on estimated BDP).
    bool set_cwnd_to_recover_or_restore(Tp& tp, const RateSample& rs, u32 acked, u32* new_cwnd) {
        const u32 prev_state = prev_ca_state_, state = static_cast<u32>(tp.sk->ca_state);
        u32 cwnd = tp.cwnd;
        // An ACK for P pkts should release at most 2*P packets. We do this in two steps. First,
        // here we deduct the number of lost packets. Then, in bbr_set_cwnd() we slow start up
        // toward the target cwnd.
        if (rs.losses > 0) cwnd = static_cast<u32>(std::max<s32>(static_cast<s32>(cwnd) - rs.losses, 1));
        if (state == TCP_CA_Recovery && prev_state != TCP_CA_Recovery) {
            // Starting 1st round of Recovery, so do packet conservation.
            packet_conservation_ = true;
            next_rtt_delivered_ = tp.sk->delivered_pkts;  // start round now
            // Cut unused cwnd from app behavior, TSQ, or TSO deferral:
            cwnd = tp.sk->packets_in_flight + acked;
        } else if (prev_state >= TCP_CA_Recovery && state < TCP_CA_Recovery) {
            // Exiting loss recovery; restore cwnd saved before recovery.
            cwnd = std::max(cwnd, prior_cwnd_);
            packet_conservation_ = false;
        }
        prev_ca_state_ = state;
        if (packet_conservation_) {
            *new_cwnd = std::max(cwnd, tp.sk->packets_in_flight + acked);
            return true;  // yes, using packet conservation
        }
        *new_cwnd = cwnd;
        return false;
    }
    // Slow-start up toward target cwnd (if bw estimate is growing, or packet loss has drawn us
    // down below target), or snap down to target if we're above it.
    void set_cwnd(Tp& tp, const RateSample& rs, u32 acked, u32 bw, u32 gain) {
        u32 cwnd = tp.cwnd, target_cwnd = 0;
        if (!acked) goto done;  // no packet fully ACKed; just apply caps
        if (set_cwnd_to_recover_or_restore(tp, rs, acked, &cwnd)) goto done;
        target_cwnd = bdp(bw, gain);
        // Increment the cwnd to account for excess ACKed data that seems due to aggregation (of
        // data and/or ACKs) visible in the ACK stream.
        target_cwnd += ack_aggregation_cwnd();
        target_cwnd = quantization_budget(tp, target_cwnd);
        // If we're below target cwnd, slow start cwnd toward target cwnd.
        if (full_bw_reached())  // only cut cwnd if we filled the pipe
            cwnd = std::min(cwnd + acked, target_cwnd);
        else if (cwnd < target_cwnd || tp.sk->delivered_pkts < TCP_INIT_CWND)
            cwnd = cwnd + acked;
        cwnd = std::max(cwnd, bbr_cwnd_min_target);
    done:
        tp.cwnd = std::min(cwnd, tp.sk->cwnd_clamp_pkts);  // apply global cap
        if (mode_ == BbrMode::probe_rtt)  // drain queue, refresh min_rtt
            tp.cwnd = std::min(tp.cwnd, bbr_cwnd_min_target);
    }
    // End cycle phase if it's time and/or we hit the phase's in-flight target.
    bool is_next_cycle_phase(const Tp& tp, const RateSample& rs) const {
        const bool is_full_length = us_delta(tp.sk->delivered_mstamp, cycle_mstamp_) > static_cast<s64>(min_rtt_us_);
        // The pacing_gain of 1.0 paces at the estimated bw to try to fully use the pipe without
        // increasing the queue.
        if (pacing_gain_ == BBR_UNIT) return is_full_length;  // just use wall clock time
        const u32 infl = packets_in_net_at_edt(tp, rs.prior_in_flight);
        const u32 b = max_bw();
        // A pacing_gain > 1.0 probes for bw by trying to raise inflight to at least
        // pacing_gain*BDP; this may take more than min_rtt if min_rtt is small (e.g. on a LAN).
        // We do not persist if packets are lost, since a path with small buffers may not hold
        // that much.
        if (pacing_gain_ > BBR_UNIT)
            return is_full_length && (rs.losses ||  // perhaps pacing_gain*BDP won't fit
                                      infl >= inflight(tp, b, pacing_gain_));
        // A pacing_gain < 1.0 tries to drain extra queue we added if bw probing didn't find more
        // bw. If inflight falls to match BDP then we estimate queue is drained; persisting would
        // underutilize the pipe.
        return is_full_length || infl <= inflight(tp, b, BBR_UNIT);
    }
    void advance_cycle_phase(const Tp& tp) {
        cycle_idx_ = (cycle_idx_ + 1) & (CYCLE_LEN - 1);
        cycle_mstamp_ = tp.sk->delivered_mstamp;
    }
    // Gain cycling: cycle pacing gain to converge to fair share of available bw.
    void update_cycle_phase(const Tp& tp, const RateSample& rs) {
        if (mode_ == BbrMode::probe_bw && is_next_cycle_phase(tp, rs)) advance_cycle_phase(tp);
    }
    void reset_startup_mode() { mode_ = BbrMode::startup; }
    void reset_probe_bw_mode(const Tp& tp) {
        mode_ = BbrMode::probe_bw;
        const u32 r = tp.sk->rng ? static_cast<u32>(tp.sk->rng->below(bbr_cycle_rand)) : 0u;
        cycle_idx_ = CYCLE_LEN - 1 - r;
        advance_cycle_phase(tp);  // flip to next phase of gain cycle
    }
    void reset_mode(const Tp& tp) {
        if (!full_bw_reached())
            reset_startup_mode();
        else
            reset_probe_bw_mode(tp);
    }
    // Start a new long-term sampling interval.
    void reset_lt_bw_sampling_interval(const Tp& tp) {
        lt_last_stamp_ = static_cast<u32>(tp.sk->delivered_mstamp / USEC_PER_MSEC);
        lt_last_delivered_ = tp.sk->delivered_pkts;
        lt_last_lost_ = tp.sk->lost_pkts;
        lt_rtt_cnt_ = 0;
    }
    // Completely reset long-term bandwidth sampling.
    void reset_lt_bw_sampling(const Tp& tp) {
        lt_bw_ = 0;
        lt_use_bw_ = false;
        lt_is_sampling_ = false;
        reset_lt_bw_sampling_interval(tp);
    }
    // Long-term bw sampling interval is done. Estimate whether we're policed.
    void lt_bw_interval_done(const Tp& tp, u32 bw) {
        u32 diff;
        if (lt_bw_) {  // do we have bw from a previous interval?
            // Is new bw close to the lt_bw from the previous interval?
            diff = bw > lt_bw_ ? bw - lt_bw_ : lt_bw_ - bw;  // abs(bw - lt_bw) on u32
            if ((diff * BBR_UNIT <= bbr_lt_bw_ratio * lt_bw_) ||
                (rate_bytes_per_sec(tp, diff, BBR_UNIT) <= bbr_lt_bw_diff)) {
                // All criteria are met; estimate we're policed.
                lt_bw_ = (bw + lt_bw_) >> 1;  // avg 2 intvls
                lt_use_bw_ = true;
                pacing_gain_ = BBR_UNIT;  // try to avoid drops
                lt_rtt_cnt_ = 0;
                return;
            }
        }
        lt_bw_ = bw;
        reset_lt_bw_sampling_interval(tp);
    }
    // Token-bucket traffic policers are common (see "An Internet-Wide Analysis of Traffic
    // Policing", SIGCOMM 2016). BBR detects token-bucket policers and explicitly models their
    // policed rate, to reduce unnecessary losses.
    void lt_bw_sampling(const Tp& tp, const RateSample& rs) {
        u32 lost, delivered;
        u64 b;
        u32 t;
        if (lt_use_bw_) {  // already using long-term rate, lt_bw?
            if (mode_ == BbrMode::probe_bw && round_start_ && (lt_rtt_cnt_ = (lt_rtt_cnt_ + 1) & 0x7F) >= bbr_lt_bw_max_rtts) {
                reset_lt_bw_sampling(tp);  // stop using lt_bw
                reset_probe_bw_mode(tp);   // restart gain cycling
            }
            return;
        }
        // Wait for the first loss before sampling, to let the policer exhaust its tokens and
        // estimate the steady-state rate allowed by the policer.
        if (!lt_is_sampling_) {
            if (!rs.losses) return;
            reset_lt_bw_sampling_interval(tp);
            lt_is_sampling_ = true;
        }
        // To avoid underestimates, reset sampling if we run out of data.
        if (rs.is_app_limited) {
            reset_lt_bw_sampling(tp);
            return;
        }
        if (round_start_) lt_rtt_cnt_ = (lt_rtt_cnt_ + 1) & 0x7F;  // count round trips in this interval (lt_rtt_cnt:7)
        if (lt_rtt_cnt_ < bbr_lt_intvl_min_rtts) return;  // sampling interval needs to be longer
        if (lt_rtt_cnt_ > 4 * bbr_lt_intvl_min_rtts) {
            reset_lt_bw_sampling(tp);  // interval is too long
            return;
        }
        // End sampling interval when a packet is lost, so we estimate the policer tokens were
        // exhausted.
        if (!rs.losses) return;
        // Calculate packets lost and delivered in sampling interval.
        lost = tp.sk->lost_pkts - lt_last_lost_;
        delivered = tp.sk->delivered_pkts - lt_last_delivered_;
        // Is loss rate (lost/delivered) >= lt_loss_thresh? If not, wait.
        if (!delivered || (lost << BBR_SCALE) < bbr_lt_loss_thresh * delivered) return;
        // Find average delivery rate in this sampling interval.
        t = static_cast<u32>(tp.sk->delivered_mstamp / USEC_PER_MSEC) - lt_last_stamp_;
        if (static_cast<s32>(t) < 1) return;  // interval is less than one ms, so wait
        // Check if can multiply without overflow
        if (t >= ~0U / USEC_PER_MSEC) {
            reset_lt_bw_sampling(tp);  // interval too long; reset
            return;
        }
        t *= USEC_PER_MSEC;
        b = u64{delivered} * BW_UNIT;
        b /= t;
        lt_bw_interval_done(tp, static_cast<u32>(b));
    }
    // Estimate the bandwidth based on how fast packets are delivered
    void update_bw(const Tp& tp, const RateSample& rs) {
        u64 b;
        round_start_ = false;
        if (rs.delivered < 0 || rs.interval_us <= 0) return;  // Not a valid observation
        // See if we've reached the next RTT
        if (!before32(rs.prior_delivered, next_rtt_delivered_)) {
            next_rtt_delivered_ = tp.sk->delivered_pkts;
            rtt_cnt_++;
            round_start_ = true;
            packet_conservation_ = false;
        }
        lt_bw_sampling(tp, rs);
        // Divide delivered by the interval to find a (lower bound) bottleneck bandwidth sample.
        // Delivered is in packets and interval_us in uS and ratio will be <<1 for most
        // connections. So delivered is first scaled.
        b = (static_cast<u64>(rs.delivered) * BW_UNIT) / static_cast<u64>(rs.interval_us);
        // If this sample is application-limited, it is likely to have a very low delivered
        // count that represents application behavior rather than the available network rate.
        // Such a sample could drag down estimated bw, causing needless slow-down. Thus, to
        // continue to send at the last measured network rate, we filter out app-limited samples
        // unless they describe the path bw at least as well as our bw model.
        if (!rs.is_app_limited || b >= max_bw()) {
            // Incorporate new sample into our max bw filter.
            bw_.running_max(bbr_bw_rtts, rtt_cnt_, static_cast<u32>(b));
        }
    }
    // Estimates the windowed max degree of ack aggregation. This is used to provision extra
    // in-flight data to keep sending during inter-ACK silences.
    void update_ack_aggregation(const Tp& tp, const RateSample& rs) {
        u32 epoch_us, expected_acked, extra;
        if (!bbr_extra_acked_gain || rs.acked_sacked <= 0 || rs.delivered < 0 || rs.interval_us <= 0) return;
        if (round_start_) {
            extra_acked_win_rtts_ = std::min<u32>(0x1F, extra_acked_win_rtts_ + 1);
            if (extra_acked_win_rtts_ >= bbr_extra_acked_win_rtts) {
                extra_acked_win_rtts_ = 0;
                extra_acked_win_idx_ = extra_acked_win_idx_ ? 0 : 1;
                extra_acked_[extra_acked_win_idx_] = 0;
            }
        }
        // Compute how many packets we expected to be delivered over epoch.
        epoch_us = static_cast<u32>(us_delta(tp.sk->delivered_mstamp, ack_epoch_mstamp_));
        expected_acked = static_cast<u32>((u64{bw()} * epoch_us) / BW_UNIT);
        // Reset the aggregation epoch if ACK rate is below expected rate or significantly large
        // no. of ack received since epoch (potentially quite old epoch).
        if (ack_epoch_acked_ <= expected_acked ||
            (ack_epoch_acked_ + rs.acked_sacked >= bbr_ack_epoch_acked_reset_thresh)) {
            ack_epoch_acked_ = 0;
            ack_epoch_mstamp_ = tp.sk->delivered_mstamp;
            expected_acked = 0;
        }
        // Compute excess data delivered, beyond what was expected.
        ack_epoch_acked_ = std::min<u32>(0xFFFFF, ack_epoch_acked_ + rs.acked_sacked);
        extra = ack_epoch_acked_ - expected_acked;
        extra = std::min(extra, tp.cwnd);
        if (extra > extra_acked_[extra_acked_win_idx_]) extra_acked_[extra_acked_win_idx_] = static_cast<u16>(extra);
    }
    // Estimate when the pipe is full, using the change in delivery rate: BBR estimates that
    // STARTUP filled the pipe if the estimated bw hasn't changed by at least bbr_full_bw_thresh
    // (25%) after bbr_full_bw_cnt (3) non-app-limited rounds.
    void check_full_bw_reached(const RateSample& rs) {
        if (full_bw_reached() || !round_start_ || rs.is_app_limited) return;
        const u32 bw_thresh = static_cast<u32>((u64{full_bw_} * bbr_full_bw_thresh) >> BBR_SCALE);
        if (max_bw() >= bw_thresh) {
            full_bw_ = max_bw();
            full_bw_cnt_ = 0;
            return;
        }
        full_bw_cnt_ = (full_bw_cnt_ + 1) & 3;  // full_bw_cnt:2
        full_bw_reached_ = full_bw_cnt_ >= bbr_full_bw_cnt;
    }
    // If pipe is probably full, drain the queue and then enter steady-state.
    void check_drain(Tp& tp) {
        if (mode_ == BbrMode::startup && full_bw_reached()) {
            mode_ = BbrMode::drain;  // drain queue we created
            tp.ssthresh = inflight(tp, max_bw(), BBR_UNIT);
        }  // fall through to check if in-flight is already small:
        if (mode_ == BbrMode::drain &&
            packets_in_net_at_edt(tp, tp.sk->packets_in_flight) <= inflight(tp, max_bw(), BBR_UNIT))
            reset_probe_bw_mode(tp);  // we estimate queue is drained
    }
    void check_probe_rtt_done(Tp& tp) {
        if (!(probe_rtt_done_stamp_ && after32(jiffies(*tp.sk), probe_rtt_done_stamp_))) return;
        min_rtt_stamp_ = jiffies(*tp.sk);  // wait a while until PROBE_RTT
        tp.cwnd = std::max(tp.cwnd, prior_cwnd_);
        reset_mode(tp);
    }
    // The goal of PROBE_RTT mode is to have BBR flows cooperatively and periodically drain the
    // bottleneck queue, to converge to measure the true min_rtt (unloaded propagation delay).
    void update_min_rtt(Tp& tp, const RateSample& rs) {
        Sock& sk = *tp.sk;
        // Track min RTT seen in the min_rtt_win_sec filter window:
        const bool filter_expired = after32(jiffies(sk), min_rtt_stamp_ + bbr_min_rtt_win_sec * HZ);
        if (rs.rtt_us >= 0 && (rs.rtt_us < static_cast<s64>(min_rtt_us_) || (filter_expired && !rs.is_ack_delayed))) {
            min_rtt_us_ = static_cast<u32>(rs.rtt_us);
            min_rtt_stamp_ = jiffies(sk);
        }
        if (bbr_probe_rtt_mode_ms > 0 && filter_expired && !idle_restart_ && mode_ != BbrMode::probe_rtt) {
            mode_ = BbrMode::probe_rtt;  // dip, drain queue
            save_cwnd(tp);               // note cwnd so we can restore it
            probe_rtt_done_stamp_ = 0;
        }
        if (mode_ == BbrMode::probe_rtt) {
            // Ignore low rate samples during this mode.
            const u32 v = sk.delivered_pkts + sk.packets_in_flight;
            sk.app_limited = v ? v : 1;
            // Maintain min packets in flight for max(200 ms, 1 round).
            if (!probe_rtt_done_stamp_ && sk.packets_in_flight <= bbr_cwnd_min_target) {
                probe_rtt_done_stamp_ = jiffies(sk) + msecs_to_jiffies(bbr_probe_rtt_mode_ms);
                probe_rtt_round_done_ = false;
                next_rtt_delivered_ = sk.delivered_pkts;
            } else if (probe_rtt_done_stamp_) {
                if (round_start_) probe_rtt_round_done_ = true;
                if (probe_rtt_round_done_) check_probe_rtt_done(tp);
            }
        }
        // Restart after idle ends only once we process a new S/ACK for data
        if (rs.delivered > 0) idle_restart_ = false;
    }
    void update_gains() {
        switch (mode_) {
            case BbrMode::startup:
                pacing_gain_ = bbr_high_gain;
                cwnd_gain_ = bbr_high_gain;
                break;
            case BbrMode::drain:
                pacing_gain_ = bbr_drain_gain;  // slow, to drain
                cwnd_gain_ = bbr_high_gain;     // keep cwnd
                break;
            case BbrMode::probe_bw:
                pacing_gain_ = lt_use_bw_ ? BBR_UNIT : bbr_pacing_gain[cycle_idx_];
                cwnd_gain_ = bbr_cwnd_gain;
                break;
            case BbrMode::probe_rtt:
                pacing_gain_ = BBR_UNIT;
                cwnd_gain_ = BBR_UNIT;
                break;
        }
    }
    void update_model(Tp& tp, const RateSample& rs) {
        update_bw(tp, rs);
        update_ack_aggregation(tp, rs);
        update_cycle_phase(tp, rs);
        check_full_bw_reached(rs);
        check_drain(tp);
        update_min_rtt(tp, rs);
        update_gains();
    }

    u32 min_rtt_us_ = 0;           // min RTT in min_rtt_win_sec window
    u32 min_rtt_stamp_ = 0;        // timestamp of min_rtt_us
    u32 probe_rtt_done_stamp_ = 0; // end time for BBR_PROBE_RTT mode
    Minmax bw_{};                  // Max recent delivery rate in pkts/uS << 24
    u32 rtt_cnt_ = 0;              // count of packet-timed rounds elapsed
    u32 next_rtt_delivered_ = 0;   // scb->tx.delivered at end of round
    u64 cycle_mstamp_ = 0;         // time of this cycle phase start
    BbrMode mode_ = BbrMode::startup;
    u32 prev_ca_state_ = 0;        // CA state on previous ACK
    bool packet_conservation_ = false;
    bool round_start_ = false;     // start of packet-timed tx->ack round?
    bool idle_restart_ = false;    // restarting after idle?
    bool probe_rtt_round_done_ = false;
    bool lt_is_sampling_ = false;  // taking long-term ("LT") samples now?
    u32 lt_rtt_cnt_ = 0;           // round trips in long-term interval
    bool lt_use_bw_ = false;       // use lt_bw as our bw estimate?
    u32 lt_bw_ = 0;                // LT est delivery rate in pkts/uS << 24
    u32 lt_last_delivered_ = 0;    // LT intvl start: tp->delivered
    u32 lt_last_stamp_ = 0;        // LT intvl start: tp->delivered_mstamp
    u32 lt_last_lost_ = 0;         // LT intvl start: tp->lost
    u32 pacing_gain_ = 0;          // current gain for setting pacing rate
    u32 cwnd_gain_ = 0;            // current gain for setting cwnd
    bool full_bw_reached_ = false; // reached full bw in Startup?
    u32 full_bw_cnt_ = 0;          // number of rounds without large bw gains
    u32 cycle_idx_ = 0;            // current index in pacing_gain cycle array
    bool has_seen_rtt_ = false;    // have we seen an RTT sample yet?
    u32 prior_cwnd_ = 0;           // prior cwnd upon entering loss recovery
    u32 full_bw_ = 0;              // recent bw, to estimate if pipe is full
    // For tracking ACK aggregation:
    u64 ack_epoch_mstamp_ = 0;     // start of ACK sampling epoch
    u16 extra_acked_[2] = {0, 0};  // max excess data ACKed in epoch
    u32 ack_epoch_acked_ = 0;      // packets (S)ACKed in sampling epoch
    u32 extra_acked_win_rtts_ = 0; // age of extra_acked, in round trips
    u32 extra_acked_win_idx_ = 0;  // current index in extra_acked array
};

}  // namespace

std::unique_ptr<CongestionOps> make_bbr(const Options&) { return std::make_unique<Bbr>(); }

std::optional<BbrProbe> bbr_probe_for_test(const CongestionOps& ops) {
    if (const auto* b = dynamic_cast<const Bbr*>(&ops)) return b->probe();
    return std::nullopt;
}

void bbr_enter_mode_for_test(CongestionOps& ops, Sock& sk, BbrMode m) {
    if (auto* b = dynamic_cast<Bbr*>(&ops)) b->enter_for_test(sk, m);
}

}  // namespace netlab::tcp::cc
