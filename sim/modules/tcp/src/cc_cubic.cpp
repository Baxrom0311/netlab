// SPDX-License-Identifier: GPL-2.0-only
//
// PROVENANCE. CUBIC with HyStart (RFC 9438), ported from the Linux kernel:
//   net/ipv4/tcp_cubic.c  git blob a88e4bf86150f06eb3c0d3da99761e5d45c8f6a3
//   net/ipv4/tcp_cong.c   git blob 526f6ef12a4b2bf3d22c8eae14f48eaef07215aa
//                         (tcp_slow_start, tcp_cong_avoid_ai only)
// copied on 2026-12-22 into ~/.cache/import-survey/linux-cc/ from torvalds/linux; no commit was
// recorded with the copy, the blob ids name the exact file contents (`git log --find-object`).
// Licence GPL-2.0-only (the file's SPDX line). Authors per the file: Sangtae Ha, Stephen
// Hemminger. Cross-read with ns-3's src/internet/model/tcp-cubic.cc (ns-3-dev 8e24dcab), which
// is NOT what this follows: see sim/docs/tcp.md for where the two differ.
//
// What was changed, and nothing else:
//  - the window is in bytes on our side; the algorithm runs in segments exactly as Linux does,
//    on cwnd / MSS, and writes back segments * MSS. Acknowledged bytes become segments with the
//    remainder carried to the next ACK. `snd_cwnd_cnt` is kept here instead of in the socket and
//    cleared where Linux's core clears it (entering CWR, Recovery or Loss).
//  - HZ is 1000: `tcp_jiffies32` is simulation time in whole milliseconds and `bictcp_clock_us`
//    in whole microseconds, both truncated from integer picoseconds and wrapped to 32 bits as in
//    Linux. No floating point anywhere, so the window is bit-identical on every platform.
//  - no pacing: `hystart_ack_delay` returns 0 (`sk_pacing_rate` is 0) and the ACK-train
//    threshold is halved (`SK_PACING_NONE`).
//  - module parameters are constants at their Linux defaults; `hystart` is an attribute.
//  - BTF/kfunc registration, statistics counters and `pr_debug` are dropped.
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <memory>

#include "netlab/tcp/cc.hpp"

namespace netlab::tcp::cc {

std::unique_ptr<CongestionOps> make_cubic(const Options& o);

namespace {

using u8 = std::uint8_t;
using u32 = std::uint32_t;
using s32 = std::int32_t;
using u64 = std::uint64_t;

constexpr u32 BICTCP_BETA_SCALE = 1024;
constexpr u32 BICTCP_HZ = 10;
constexpr u32 HZ = 1000;
constexpr int HYSTART_ACK_TRAIN = 0x1;
constexpr int HYSTART_DELAY = 0x2;
constexpr u32 HYSTART_MIN_SAMPLES = 8;
constexpr u32 HYSTART_DELAY_MIN = 4000U;
constexpr u32 HYSTART_DELAY_MAX = 16000U;
constexpr u32 hystart_delay_thresh(u32 x) { return std::clamp(x, HYSTART_DELAY_MIN, HYSTART_DELAY_MAX); }

constexpr int fast_convergence = 1;
constexpr u32 beta = 717;
constexpr u32 bic_scale = 41;
constexpr int tcp_friendliness = 1;
constexpr int hystart_detect = HYSTART_ACK_TRAIN | HYSTART_DELAY;
constexpr u32 hystart_low_window = 16;
constexpr s32 hystart_ack_delta_us = 2000;

// cubictcp_register: the precomputed scale factors.
constexpr u32 beta_scale = std::max<u32>(8 * (BICTCP_BETA_SCALE + beta) / 3 / (BICTCP_BETA_SCALE - beta), 8U);
constexpr u32 cube_rtt_scale = bic_scale * 10;
constexpr u64 cube_factor = (1ULL << (10 + 3 * BICTCP_HZ)) / (bic_scale * 10);

constexpr bool after(u32 a, u32 b) { return static_cast<s32>(b - a) < 0; }
constexpr u32 fls64(u64 x) { return x == 0 ? 0 : 64U - static_cast<u32>(std::countl_zero(x)); }
// Linux usecs_to_jiffies for HZ = 1000: rounds up.
constexpr u32 usecs_to_jiffies(u32 us) { return static_cast<u32>((static_cast<u64>(us) + 999) / 1000); }

u32 jiffies32(const Sock& sk) { return static_cast<u32>(static_cast<u64>(sk.now.ps() / 1'000'000'000)); }
u32 clock_us(const Sock& sk) { return static_cast<u32>(static_cast<u64>(sk.now.ps() / 1'000'000)); }
u32 jiffies_of(SimTime t) { return static_cast<u32>(static_cast<u64>(t.ps() / 1'000'000'000)); }

// cubic_root: a table lookup followed by one Newton-Raphson iteration, verbatim.
u32 cubic_root(u64 a) {
    static constexpr std::array<u8, 64> v = {
        0,   54,  54,  54,  118, 118, 118, 118, 123, 129, 134, 138, 143, 147, 151, 156,
        157, 161, 164, 168, 170, 173, 176, 179, 181, 185, 187, 190, 192, 194, 197, 199,
        200, 202, 204, 206, 209, 211, 213, 215, 217, 219, 221, 222, 224, 225, 227, 229,
        231, 232, 234, 236, 237, 239, 240, 242, 244, 245, 246, 248, 250, 251, 252, 254,
    };
    u32 b = fls64(a);
    if (b < 7) return (static_cast<u32>(v[static_cast<u32>(a)]) + 35) >> 6;
    b = ((b * 84) >> 8) - 1;
    const auto shift = static_cast<u32>(a >> (b * 3));
    u32 x = (static_cast<u32>((static_cast<u32>(v[shift]) + 10) << b)) >> 6;
    x = 2 * x + static_cast<u32>(a / (static_cast<u64>(x) * static_cast<u64>(x - 1)));
    x = (x * 341) >> 10;
    return x;
}

class Cubic final : public CongestionOps {
public:
    explicit Cubic(const Options& o) : hystart_(o.hystart) {}
    Algorithm id() const override { return Algorithm::cubic; }
    std::string_view name() const override { return "CUBIC"; }
    bool wants_rtt_samples() const override { return true; }

    // cubictcp_init (initial_ssthresh is 0).
    void init(Sock& sk) override {
        bictcp_reset();
        if (hystart_) hystart_reset(sk);
    }

    // cubictcp_cwnd_event_tx_start.
    void cwnd_event(Sock& sk, CaEvent ev) override {
        if (ev != CaEvent::tx_start) return;
        const u32 now = jiffies32(sk);
        const auto delta = static_cast<s32>(now - jiffies_of(sk.last_send));
        if (epoch_start_ != 0 && delta > 0) {
            epoch_start_ += static_cast<u32>(delta);
            if (after(epoch_start_, now)) epoch_start_ = now;
        }
    }

    // cubictcp_cong_avoid, with tcp_slow_start and tcp_cong_avoid_ai inlined on segments.
    void cong_avoid(Sock& sk, std::uint32_t acked_bytes) override {
        if (sk.mss == 0) return;
        acked_rem_ += acked_bytes;
        u32 acked = acked_rem_ / sk.mss;
        acked_rem_ %= sk.mss;
        if (!is_cwnd_limited(sk)) return;
        u32 cwnd = sk.cwnd / sk.mss;
        const u32 ssthresh = sk.ssthresh / sk.mss;
        if (cwnd < ssthresh) {  // tcp_in_slow_start, tcp_slow_start
            const u32 c = std::min(cwnd + acked, ssthresh);
            acked -= c - cwnd;
            cwnd = c;
            if (acked == 0) {
                set_cwnd(sk, cwnd);
                return;
            }
        }
        bictcp_update(sk, cwnd, acked);
        // tcp_cong_avoid_ai (w = cnt_)
        if (cnt_ != 0) {
            if (cwnd_cnt_ >= cnt_) {
                cwnd_cnt_ = 0;
                ++cwnd;
            }
            cwnd_cnt_ += acked;
            if (cwnd_cnt_ >= cnt_) {
                const u32 delta = cwnd_cnt_ / cnt_;
                cwnd_cnt_ -= delta * cnt_;
                cwnd += delta;
            }
        }
        set_cwnd(sk, cwnd);
    }

    // cubictcp_recalc_ssthresh.
    std::uint32_t ssthresh(Sock& sk, std::uint32_t /*bytes_in_flight*/) override {
        const u32 cwnd = sk.mss ? sk.cwnd / sk.mss : 0;
        epoch_start_ = 0;
        if (cwnd < last_max_cwnd_ && fast_convergence)
            last_max_cwnd_ = (cwnd * (BICTCP_BETA_SCALE + beta)) / (2 * BICTCP_BETA_SCALE);
        else
            last_max_cwnd_ = cwnd;
        return std::max((cwnd * beta) / BICTCP_BETA_SCALE, 2U) * sk.mss;
    }

    // cubictcp_state, plus the core's `snd_cwnd_cnt = 0` on every window reduction.
    void set_state(Sock& sk, CaState s) override {
        if (s == CaState::cwr || s == CaState::recovery || s == CaState::loss) cwnd_cnt_ = 0;
        if (s == CaState::loss) {
            bictcp_reset();
            hystart_reset(sk);
        }
    }

    // cubictcp_acked.
    void pkts_acked(Sock& sk, const AckSample& a) override {
        if (!a.rtt) return;
        if (epoch_start_ != 0 && static_cast<s32>(jiffies32(sk) - epoch_start_) < static_cast<s32>(HZ)) return;
        u32 delay = static_cast<u32>(static_cast<u64>(a.rtt->ps() / 1'000'000));
        if (delay == 0) delay = 1;
        if (delay_min_ == 0 || delay_min_ > delay) delay_min_ = delay;
        if (!found_ && sk.cwnd < sk.ssthresh && hystart_) hystart_update(sk, delay);
    }

    // Read by the tests.
    CubicProbe probe() const { return {last_max_cwnd_, bic_K_, bic_origin_point_, epoch_start_, tcp_cwnd_}; }

private:
    void set_cwnd(Sock& sk, u32 segs) const {
        const u64 bytes = static_cast<u64>(segs) * sk.mss;
        sk.cwnd = static_cast<u32>(std::min<u64>(bytes, 0xFFFF'FFFFULL - sk.mss));
    }

    // bictcp_reset: memset up to `unused`, i.e. everything below except the HyStart round.
    void bictcp_reset() {
        cnt_ = last_max_cwnd_ = last_cwnd_ = last_time_ = bic_origin_point_ = bic_K_ = 0;
        delay_min_ = epoch_start_ = ack_cnt_ = tcp_cwnd_ = 0;
        found_ = false;
    }

    // bictcp_hystart_reset.
    void hystart_reset(const Sock& sk) {
        round_start_ = last_ack_ = clock_us(sk);
        end_seq_ = sk.snd_nxt;
        curr_rtt_ = ~0U;
        sample_cnt_ = 0;
    }

    // bictcp_update.
    void bictcp_update(const Sock& sk, u32 cwnd, u32 acked) {
        const u32 now = jiffies32(sk);
        ack_cnt_ += acked;
        if (last_cwnd_ == cwnd && static_cast<s32>(now - last_time_) <= static_cast<s32>(HZ / 32)) return;
        if (epoch_start_ == 0 || now != last_time_) {
            last_cwnd_ = cwnd;
            last_time_ = now;
            if (epoch_start_ == 0) {
                epoch_start_ = now;
                ack_cnt_ = acked;
                tcp_cwnd_ = cwnd;
                if (last_max_cwnd_ <= cwnd) {
                    bic_K_ = 0;
                    bic_origin_point_ = cwnd;
                } else {
                    bic_K_ = cubic_root(cube_factor * (last_max_cwnd_ - cwnd));
                    bic_origin_point_ = last_max_cwnd_;
                }
            }
            u64 t = static_cast<u64>(static_cast<std::int64_t>(static_cast<s32>(now - epoch_start_)));
            t += usecs_to_jiffies(delay_min_);
            t <<= BICTCP_HZ;
            t /= HZ;
            const u64 offs = t < bic_K_ ? bic_K_ - t : t - bic_K_;
            const auto delta = static_cast<u32>((cube_rtt_scale * offs * offs * offs) >> (10 + 3 * BICTCP_HZ));
            const u32 bic_target = t < bic_K_ ? bic_origin_point_ - delta : bic_origin_point_ + delta;
            if (bic_target > cwnd)
                cnt_ = cwnd / (bic_target - cwnd);
            else
                cnt_ = 100 * cwnd;
            if (last_max_cwnd_ == 0 && cnt_ > 20) cnt_ = 20;
        }
        // tcp_friendliness:
        if (tcp_friendliness) {
            const u32 delta = (cwnd * beta_scale) >> 3;
            while (ack_cnt_ > delta) {
                ack_cnt_ -= delta;
                ++tcp_cwnd_;
            }
            if (tcp_cwnd_ > cwnd) {
                const u32 max_cnt = cwnd / (tcp_cwnd_ - cwnd);
                if (cnt_ > max_cnt) cnt_ = max_cnt;
            }
        }
        cnt_ = std::max(cnt_, 2U);
    }

    // hystart_update.
    void hystart_update(Sock& sk, u32 delay) {
        if (after(sk.snd_una, end_seq_)) hystart_reset(sk);
        if (sk.mss == 0 || sk.cwnd / sk.mss < hystart_low_window) return;
        if (hystart_detect & HYSTART_ACK_TRAIN) {
            const u32 now = clock_us(sk);
            if (static_cast<s32>(now - last_ack_) <= hystart_ack_delta_us) {
                last_ack_ = now;
                u32 threshold = delay_min_;  // + hystart_ack_delay(sk), which is 0 without pacing
                threshold >>= 1;             // sk_pacing_status == SK_PACING_NONE
                // `(s32)(now - round_start) > threshold` with a u32 threshold: C compares unsigned.
                if (now - round_start_ > threshold) {
                    found_ = true;
                    sk.ssthresh = sk.cwnd;
                }
            }
        }
        if (hystart_detect & HYSTART_DELAY) {
            if (curr_rtt_ > delay) curr_rtt_ = delay;
            if (sample_cnt_ < HYSTART_MIN_SAMPLES) {
                ++sample_cnt_;
            } else if (curr_rtt_ > delay_min_ + hystart_delay_thresh(delay_min_ >> 3)) {
                found_ = true;
                sk.ssthresh = sk.cwnd;
            }
        }
    }

    bool hystart_;
    // struct bictcp
    u32 cnt_ = 0, last_max_cwnd_ = 0, last_cwnd_ = 0, last_time_ = 0, bic_origin_point_ = 0, bic_K_ = 0;
    u32 delay_min_ = 0, epoch_start_ = 0, ack_cnt_ = 0, tcp_cwnd_ = 0;
    u32 sample_cnt_ = 0;
    bool found_ = false;
    u32 round_start_ = 0, end_seq_ = 0, last_ack_ = 0, curr_rtt_ = 0;
    // tcp_sock state Linux keeps in the core.
    u32 cwnd_cnt_ = 0;
    u32 acked_rem_ = 0;
};

}  // namespace

std::unique_ptr<CongestionOps> make_cubic(const Options& o) { return std::make_unique<Cubic>(o); }

// Exposed for the known-answer test of the cube root.
std::uint32_t cubic_root_for_test(std::uint64_t a) { return cubic_root(a); }

std::optional<CubicProbe> cubic_probe_for_test(const CongestionOps& ops) {
    if (const auto* c = dynamic_cast<const Cubic*>(&ops)) return c->probe();
    return std::nullopt;
}

}  // namespace netlab::tcp::cc
