// SPDX-License-Identifier: GPL-2.0-only
//
// PROVENANCE. Delivery-rate sampling (draft-cheng-iccrg-delivery-rate-estimation), ported from
// the Linux kernel, stable tag v6.12 (commit adc218676eef25575469234709c2d87185ca223a), fetched
// on 2026-12-23 from git.kernel.org into ~/.cache/import-survey/linux-cc/v6.12/:
//   net/ipv4/tcp_rate.c     git blob a8f6d9d06f2eb1893c65dec678edb92211fee52f  (all of it)
//   lib/win_minmax.c        git blob ec10506834b6291ad189381c7cbf544ebe5fc4ec  (all of it)
//   include/linux/win_minmax.h  git blob 6a5bb052fcc27f3820ddfc095f89100f8f5f12cb
//   net/ipv4/tcp_input.c    git blob 2d844e1f867f0a67187fcd7f5eed2e30156f2bd7  (the parts that
//       feed the sampler: tcp_sacktag_one, tcp_clean_rtx_queue, tcp_add_reno_sack,
//       tcp_remove_reno_sacks, tcp_limit_reno_sacked, tcp_mark_skb_lost, tcp_timeout_mark_lost,
//       tcp_ack_update_rtt, tcp_update_rtt_min, tcp_rtt_estimator's srtt half, tcp_ack's order)
//   net/ipv4/tcp.c          git blob 4f77bd862e957f865eb919a30475c929da369792  (where
//       tcp_rate_check_app_limited is called: tcp_sendmsg_locked)
// Licence GPL-2.0-only (tcp_rate.c's and win_minmax.c's SPDX lines; tcp_input.c and tcp.c carry
// GPL-2.0-or-later). Authors per tcp_rate.c: Van Jacobson, Neal Cardwell, Yuchung Cheng, Soheil
// Hassas Yeganeh; win_minmax.c: Kathleen Nichols' algorithm, Van Jacobson's code. Cross-read
// with ns-3's src/internet/model/tcp-rate-ops.cc (ns-3.46, fetched the same day from
// gitlab.com/nsnam/ns-3-dev tag ns-3.46 into ~/.cache/import-survey/ns-3.46/, identical to
// ns-3-dev 8e24dcab), whose tests are our known answers; where ns-3 differs from Linux this
// follows Linux, and sim/docs/tcp.md names each difference.
//
// What was changed, and nothing else:
//  - Linux keeps the transmission record in the skb; the reference model has no skbs, so a
//    vector of per-segment records stands in for the retransmission queue, with Linux's
//    `sacked` bits (SACKED_ACKED, LOST, SACKED_RETRANS, EVER_RETRANS) and `tx` fields.
//  - packets are segments as transmitted (no TSO: `tcp_skb_pcount` is 1); every packet count has
//    a byte twin, which is what ns-3 counts.
//  - the clock is simulation time in whole microseconds, truncated from picoseconds; jiffies are
//    whole milliseconds (HZ = 1000).
//  - loss marking: Linux marks losses with RACK-TLP (tcp_recovery.c), which the reference does
//    not have. This marks a packet lost when the connection retransmits it (which is when
//    Linux's New Reno path marks the head lost, tcp_newreno_mark_lost), by RFC 6675 IsLost when
//    SACK is on (ns-3's rule), and everything outstanding on a timeout, as tcp_timeout_mark_lost.
//  - "already counted" and "no timing information" are flags, where Linux uses a zero timestamp:
//    simulation time 0 is a real time.
//  - TCPCB_DELIVERED_CE, the D-SACK and reneging paths, TLP and the `pr_debug` are dropped.
#include "netlab/tcp/cc_rate.hpp"

#include <algorithm>

namespace netlab::tcp::cc {

namespace {
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using s64 = std::int64_t;

// Linux `tcp_stamp_us_delta`: max(t1 - t0, 0).
s64 us_delta(u64 t1, u64 t0) { return t1 > t0 ? static_cast<s64>(t1 - t0) : 0; }
// Linux `tcp_skb_sent_after`.
bool sent_after(u64 t1, u64 t2, Seq seq1, Seq seq2) { return t1 > t2 || (t1 == t2 && seq_gt(seq1, seq2)); }
// Linux `after()` on 32-bit counters.
bool after32(u32 a, u32 b) { return static_cast<std::int32_t>(b - a) < 0; }
}  // namespace

// ---- lib/win_minmax.c ---------------------------------------------------------------------------

std::uint32_t Minmax::reset(std::uint32_t t, std::uint32_t meas) {
    s[2] = s[1] = s[0] = Sample{t, meas};
    return s[0].v;
}

namespace {
u32 subwin_update(Minmax& m, u32 win, const Minmax::Sample& val) {
    const u32 dt = val.t - m.s[0].t;
    if (dt > win) {
        // Passed entire window without a new val so make 2nd choice the new val & 3rd choice
        // the new 2nd choice. We may have to iterate this since our 2nd choice may also be
        // outside the window (we checked on entry that the third choice was in the window).
        m.s[0] = m.s[1];
        m.s[1] = m.s[2];
        m.s[2] = val;
        if (val.t - m.s[0].t > win) {
            m.s[0] = m.s[1];
            m.s[1] = m.s[2];
            m.s[2] = val;
        }
    } else if (m.s[1].t == m.s[0].t && dt > win / 4) {
        // We've passed a quarter of the window without a new val so take a 2nd choice from the
        // 2nd quarter of the window.
        m.s[2] = m.s[1] = val;
    } else if (m.s[2].t == m.s[1].t && dt > win / 2) {
        // We've passed half the window without finding a new val so take a 3rd choice from the
        // last half of the window.
        m.s[2] = val;
    }
    return m.s[0].v;
}
}  // namespace

std::uint32_t Minmax::running_max(std::uint32_t win, std::uint32_t t, std::uint32_t meas) {
    const Sample val{t, meas};
    if (val.v >= s[0].v || val.t - s[2].t > win) return reset(t, meas);  // new max, or window empty
    if (val.v >= s[1].v)
        s[2] = s[1] = val;
    else if (val.v >= s[2].v)
        s[2] = val;
    return subwin_update(*this, win, val);
}

std::uint32_t Minmax::running_min(std::uint32_t win, std::uint32_t t, std::uint32_t meas) {
    const Sample val{t, meas};
    if (val.v <= s[0].v || val.t - s[2].t > win) return reset(t, meas);  // new min, or window empty
    if (val.v <= s[1].v)
        s[2] = s[1] = val;
    else if (val.v <= s[2].v)
        s[2] = val;
    return subwin_update(*this, win, val);
}

// ---- the sampler ---------------------------------------------------------------------------------

void RateSampler::reset() {
    const bool sack = sack_;
    *this = RateSampler{};
    sack_ = sack;
}

std::uint32_t RateSampler::packets_in_flight() const {
    const u32 out = packets_out();
    const u32 left = sacked_out_ + lost_out_;
    return (left > out ? 0u : out - left) + retrans_out_;
}

// tcp_rate.c `tcp_rate_skb_sent`. For new data `recs_` does not hold the packet yet, so an empty
// queue is Linux's `!tp->packets_out` (packets_out is raised after the transmission).
void RateSampler::skb_sent(Rec& r, std::uint64_t now_us) {
    r.tstamp_us = now_us;
    r.first_tx_mstamp = first_tx_mstamp_;
    r.delivered_mstamp = delivered_mstamp_;
    r.delivered = delivered_;
    r.delivered_bytes = delivered_bytes_;
    r.app_limited = app_limited_ != 0;
    r.counted = false;
}

void RateSampler::split_at(Seq s) {
    for (std::size_t i = 0; i < recs_.size(); ++i) {
        Rec& r = recs_[i];
        if (seq_lt(r.start, s) && seq_lt(s, r.end)) {
            Rec tail = r;  // tcp_fragment copies the tx fields and the sacked bits
            tail.start = s;
            r.end = s;
            if (r.lost) ++lost_out_;
            if (r.retrans) ++retrans_out_;
            if (r.sacked) ++sacked_out_;
            recs_.insert(recs_.begin() + static_cast<std::ptrdiff_t>(i) + 1, tail);
            return;
        }
    }
}

void RateSampler::on_send(Seq start, Seq end, std::uint64_t now_us, bool retransmission) {
    if (!seq_lt(start, end)) return;
    if (!retransmission) {
        if (!recs_.empty() && seq_lt(start, recs_.back().end)) return;  // not new after all
        if (recs_.empty()) {
            // "If there are no packets in flight yet, then we know that any ACKs after now
            // indicate that the network was able to deliver those packets completely in the
            // sampling interval between now and the next ACK."
            first_tx_mstamp_ = now_us;
            delivered_mstamp_ = now_us;
        }
        Rec r;
        r.start = start;
        r.end = end;
        skb_sent(r, now_us);
        recs_.push_back(r);
        return;
    }
    split_at(start);
    split_at(end);
    for (Rec& r : recs_) {
        if (!(seq_leq(start, r.start) && seq_leq(r.end, end)) || r.sacked) continue;
        mark_lost(r, true);
        skb_sent(r, now_us);
        r.ever_retrans = true;
        if (!r.retrans) {
            r.retrans = true;
            ++retrans_out_;
        }
    }
}

// tcp_input.c `tcp_mark_skb_lost` (with `tcp_notify_skb_loss_event`, which counts tp->lost).
void RateSampler::mark_lost(Rec& r, bool) {
    if (r.sacked) return;
    if (r.lost) {
        if (r.retrans) {
            // Account for retransmits that are lost again.
            r.retrans = false;
            --retrans_out_;
            ++lost_;
        }
        return;
    }
    r.lost = true;
    ++lost_out_;
    ++lost_;
}

void RateSampler::mark_all_lost() {
    // tcp_timeout_mark_lost; tcp_enter_loss also forgets the New Reno "SACKs" (tcp_reset_reno_sack).
    if (!sack_) sacked_out_ = 0;
    for (Rec& r : recs_) mark_lost(r, false);
}

void RateSampler::count_delivered(std::uint32_t n, std::uint64_t bytes) {
    delivered_ += n;
    delivered_bytes_ += bytes;
}

// tcp_rate.c `tcp_rate_skb_delivered`.
void RateSampler::skb_delivered(Rec& r) {
    if (r.counted) return;
    const u64 tx_tstamp = r.tstamp_us;
    if (!rs_.prior_delivered || sent_after(tx_tstamp, first_tx_mstamp_, r.end, rs_.last_end_seq)) {
        rs_.prior_delivered = r.delivered;
        rs_.prior_delivered_bytes = r.delivered_bytes;
        rs_.prior_mstamp = r.delivered_mstamp;
        rs_.prior_valid = true;
        rs_.is_app_limited = r.app_limited;
        rs_.is_retrans = r.ever_retrans;
        rs_.last_end_seq = r.end;
        // Find the duration of the "send phase" of this window.
        first_tx_mstamp_ = tx_tstamp;
        rs_.interval_us = us_delta(first_tx_mstamp_, r.first_tx_mstamp);
    }
    // Mark off the skb delivered once it's sacked to avoid being used again when it's
    // cumulatively acked. For acked packets we don't need to reset since it'll be freed soon.
    if (r.sacked) r.counted = true;
}

void RateSampler::ack_begin(std::uint64_t now_us, std::uint32_t mss) {
    rs_ = RateSample{};
    rs_.prior_in_flight = packets_in_flight();
    now_us_ = now_us;
    mss_ = mss;
    ack_delivered_start_ = delivered_;
    ack_lost_start_ = lost_;
    prior_sacked_ = sacked_out_;
    first_ackt_ = last_ackt_ = first_sackt_ = last_sackt_ = 0;
    retrans_data_acked_ = false;
    fully_acked_one_ = false;
    pkts_acked_ = 0;
    prior_una_ = ack_ = 0;
}

// tcp_input.c `tcp_sacktag_one` for every packet wholly inside the block, then
// `tcp_rate_skb_delivered` as `tcp_sacktag_walk` calls it.
void RateSampler::on_sack_block(Seq left, Seq right) {
    if (!sack_) return;
    for (Rec& r : recs_) {
        if (!(seq_leq(left, r.start) && seq_leq(r.end, right))) continue;
        if (!r.sacked) {
            if (r.retrans) {
                if (r.lost) {
                    r.lost = false;
                    r.retrans = false;
                    --lost_out_;
                    --retrans_out_;
                }
            } else {
                if (!r.ever_retrans) {
                    if (first_sackt_ == 0) first_sackt_ = r.tstamp_us;
                    last_sackt_ = r.tstamp_us;
                }
                if (r.lost) {
                    r.lost = false;
                    --lost_out_;
                }
            }
            r.sacked = true;
            ++sacked_out_;
            count_delivered(1, seq_len(r.end, r.start));
        }
        skb_delivered(r);
    }
}

// tcp_input.c `tcp_clean_rtx_queue`, the packets the cumulative ACK covers.
void RateSampler::on_cum_ack(Seq prior_una, Seq ack) {
    prior_una_ = prior_una;
    ack_ = ack;
    std::size_t n = 0;
    for (; n < recs_.size(); ++n) {
        Rec& r = recs_[n];
        if (seq_gt(r.end, ack)) break;  // a partly acknowledged packet is not delivered (pcount 1)
        if (r.ever_retrans) {
            if (r.retrans) --retrans_out_;
            retrans_data_acked_ = true;
        } else if (!r.sacked) {
            last_ackt_ = r.tstamp_us;
            if (!first_ackt_) first_ackt_ = last_ackt_;
        }
        if (r.sacked)
            --sacked_out_;
        else if (sack_)
            count_delivered(1, seq_len(r.end, r.start));
        else
            delivered_bytes_ += seq_len(r.end, r.start);  // ns-3 counts the bytes here
        if (r.lost) --lost_out_;
        ++pkts_acked_;
        skb_delivered(r);
    }
    fully_acked_one_ = true;
    recs_.erase(recs_.begin(), recs_.begin() + static_cast<std::ptrdiff_t>(n));
    if (!sack_ && pkts_acked_ > 0) {
        // tcp_remove_reno_sacks.
        const u32 acked = pkts_acked_;
        delivered_ += std::max<u32>(acked > sacked_out_ ? acked - sacked_out_ : 0u, 1u);
        if (acked - 1 >= sacked_out_)
            sacked_out_ = 0;
        else
            sacked_out_ -= acked - 1;
    }
}

// tcp_input.c `tcp_add_reno_sack` with `tcp_limit_reno_sacked`: without SACK a duplicate ACK
// stands for one packet that left the network.
void RateSampler::on_dupack_nosack() {
    if (sack_) return;
    const u32 prior = sacked_out_;
    ++sacked_out_;
    u32 holes = std::max<u32>(lost_out_, 1u);
    holes = std::min(holes, packets_out());
    if (sacked_out_ + holes > packets_out()) sacked_out_ = packets_out() - holes;
    if (sacked_out_ > prior) delivered_ += sacked_out_ - prior;
}

// RFC 6675 section 4 IsLost(): DupThresh discontiguous SACKed sequences above, or more than
// (DupThresh - 1) * SMSS bytes SACKed above.
void RateSampler::mark_lost_rfc6675(std::uint32_t mss, std::uint32_t dupthresh) {
    if (!sack_ || sacked_out_ == 0) return;
    u64 sacked_above = 0;
    u32 runs_above = 0;
    bool in_run = false;
    for (auto it = recs_.rbegin(); it != recs_.rend(); ++it) {
        Rec& r = *it;
        if (r.sacked) {
            sacked_above += seq_len(r.end, r.start);
            if (!in_run) ++runs_above;
            in_run = true;
            continue;
        }
        in_run = false;
        if (r.lost) continue;
        if (runs_above >= dupthresh || sacked_above > static_cast<u64>(dupthresh - 1) * mss) mark_lost(r, true);
    }
}

void RateSampler::syn_rtt(std::int64_t rtt_us, std::uint32_t jiffies) {
    if (rtt_us < 0) return;
    rtt_min_.running_min(kMinRttWlen, jiffies, rtt_us ? static_cast<u32>(rtt_us) : 1000u);
    srtt_us_ = std::max<u32>(1u, static_cast<u32>(rtt_us) << 3);
}

const RateSample& RateSampler::gen(bool is_sack_reneg) {
    // tcp_clean_rtx_queue's RTT, then tcp_ack_update_rtt (which runs before tcp_rate_gen, so the
    // min_rtt the interval test below reads already holds this ACK's sample).
    s64 seq_rtt_us = -1, sack_rtt_us = -1, ca_rtt_us = -1;
    bool ack_delayed = false;
    if (first_ackt_ && !retrans_data_acked_) {
        seq_rtt_us = us_delta(now_us_, first_ackt_);
        ca_rtt_us = us_delta(now_us_, last_ackt_);
        if (pkts_acked_ == 1 && fully_acked_one_ && !prior_sacked_ && seq_len(ack_, prior_una_) < mss_ &&
            rs_.prior_delivered + 1 == delivered_ && first_sackt_ == 0)
            ack_delayed = true;  // conservatively a delayed ACK: a lone runt packet
    }
    if (first_sackt_) {
        sack_rtt_us = us_delta(now_us_, first_sackt_);
        ca_rtt_us = us_delta(now_us_, last_sackt_);
    }
    if (seq_rtt_us < 0) seq_rtt_us = sack_rtt_us;
    rs_.rtt_us = ca_rtt_us;
    rs_.seq_rtt_us = seq_rtt_us;
    rs_.is_ack_delayed = ack_delayed;
    if (seq_rtt_us >= 0) {
        // tcp_update_rtt_min (tcp_min_rtt_wlen = 300 s), then tcp_rtt_estimator's SRTT.
        const u32 jiffies = static_cast<u32>(now_us_ / 1000);
        const u32 ca = static_cast<u32>(ca_rtt_us);
        if (!(ack_delayed && ca > rtt_min_.get())) rtt_min_.running_min(kMinRttWlen, jiffies, ca ? ca : 1000u);
        s64 m = seq_rtt_us;
        s64 srtt = srtt_us_;
        if (srtt != 0) {
            m -= srtt >> 3;  // m is now error in rtt est
            srtt += m;       // rtt = 7/8 rtt + 1/8 new
        } else {
            srtt = m << 3;  // take the measured time to be rtt
        }
        srtt_us_ = static_cast<u32>(std::max<s64>(1, srtt));
    }

    const u32 delivered = delivered_ - ack_delivered_start_;
    const u32 lost = lost_ - ack_lost_start_;
    // tcp_rate.c `tcp_rate_gen`. Clear app limited if bubble is acked and gone.
    if (app_limited_ && after32(delivered_, app_limited_)) app_limited_ = 0;
    if (delivered) delivered_mstamp_ = now_us_;
    rs_.acked_sacked = delivered;  // freshly ACKed or SACKed
    rs_.losses = static_cast<std::int32_t>(lost);  // freshly marked lost
    // Return an invalid sample if no timing information is available or in recovery from loss
    // with SACK reneging.
    if (!rs_.prior_valid || is_sack_reneg) {
        rs_.delivered = -1;
        rs_.interval_us = -1;
        return rs_;
    }
    rs_.delivered = static_cast<std::int32_t>(delivered_ - rs_.prior_delivered);
    rs_.delivered_bytes = static_cast<s64>(delivered_bytes_ - rs_.prior_delivered_bytes);
    // Model sending data and receiving ACKs as separate pipeline phases for a window. Usually
    // the ACK phase is longer, but with ACK compression the send phase can be longer. To be safe
    // we use the longer phase.
    const s64 snd_us = rs_.interval_us;                    // send phase
    const s64 ack_us = us_delta(now_us_, rs_.prior_mstamp);  // ack phase
    rs_.interval_us = std::max(snd_us, ack_us);
    rs_.snd_interval_us = static_cast<u32>(snd_us);
    rs_.rcv_interval_us = static_cast<u32>(ack_us);
    // Normally we expect interval_us >= min-rtt.
    if (rs_.interval_us < static_cast<s64>(rtt_min_.get())) {
        rs_.interval_us = -1;
        return rs_;
    }
    // Record the last non-app-limited or the highest app-limited bw.
    if (!rs_.is_app_limited || static_cast<u64>(rs_.delivered) * static_cast<u64>(rate_interval_us_) >=
                                   static_cast<u64>(rate_delivered_) * static_cast<u64>(rs_.interval_us)) {
        rate_delivered_ = static_cast<u32>(rs_.delivered);
        rate_interval_us_ = rs_.interval_us;
        rate_app_limited_ = rs_.is_app_limited;
    }
    return rs_;
}

void RateSampler::check_app_limited(std::uint32_t unsent, std::uint32_t mss, std::uint32_t cwnd_pkts) {
    if (unsent < mss &&                         // We have less than one packet to send.
        packets_in_flight() < cwnd_pkts &&      // We are not limited by CWND.
        lost_out_ <= retrans_out_) {            // All lost packets have been retransmitted.
        const u32 v = delivered_ + packets_in_flight();
        app_limited_ = v ? v : 1u;
    }
}

}  // namespace netlab::tcp::cc
