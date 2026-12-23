#pragma once
// Delivery-rate sampling (issue #298): Linux's `net/ipv4/tcp_rate.c`, the algorithm of
// draft-cheng-iccrg-delivery-rate-estimation, with the parts of Linux's ACK path that feed it
// (`tcp_sacktag_one`, `tcp_clean_rtx_queue`, `tcp_add_reno_sack`/`tcp_remove_reno_sacks`, the
// RTT bookkeeping of `tcp_ack_update_rtt`). src/cc_rate.cpp carries the provenance and says
// what was changed. The reference model keeps no per-segment transmission record, so this keeps
// its own beside the reference's SACK scoreboard and never feeds anything back into it: the
// reference's send and recovery machinery is untouched, and the sampler only observes it.
//
// Units are Linux's: packets (one transmitted segment is one packet, as Linux without TSO) and
// microseconds. Every packet count also has a byte twin, which is what ns-3's TcpRateLinux
// counts, so ns-3's known answers (src/internet/test/tcp-rate-ops-test.cc) can be checked.
#include <array>
#include <cstdint>
#include <vector>

#include "netlab/tcp/seq.hpp"

namespace netlab::tcp::cc {

// Linux `struct minmax` (include/linux/win_minmax.h, lib/win_minmax.c): Kathleen Nichols'
// windowed min/max tracker, three samples, 32-bit time and value.
struct Minmax {
    struct Sample {
        std::uint32_t t = 0, v = 0;
    };
    std::array<Sample, 3> s{};
    std::uint32_t get() const { return s[0].v; }
    std::uint32_t reset(std::uint32_t t, std::uint32_t meas);
    std::uint32_t running_max(std::uint32_t win, std::uint32_t t, std::uint32_t meas);
    std::uint32_t running_min(std::uint32_t win, std::uint32_t t, std::uint32_t meas);
};

// Linux `struct rate_sample` (include/net/tcp.h), plus ns-3's byte-valued twins.
struct RateSample {
    std::uint64_t prior_mstamp = 0;     // starting timestamp for interval (us)
    bool prior_valid = false;           // Linux tests `prior_mstamp != 0`; time 0 is a real time here
    std::uint32_t prior_delivered = 0;  // delivered at prior_mstamp
    std::int32_t delivered = 0;         // packets delivered over interval; -1 = invalid
    std::int64_t interval_us = 0;       // -1 = invalid
    std::uint32_t snd_interval_us = 0, rcv_interval_us = 0;
    std::int64_t rtt_us = -1;            // RTT of last (S)ACKed packet, or -1
    std::int64_t seq_rtt_us = -1;        // ours: Linux's seq_rtt_us (the first (S)ACKed packet), what SRTT takes
    std::int32_t losses = 0;             // packets marked lost upon this ACK
    std::uint32_t acked_sacked = 0;      // packets newly (S)ACKed upon this ACK
    std::uint32_t prior_in_flight = 0;   // packets in flight before this ACK
    Seq last_end_seq = 0;                // end_seq of most recently ACKed packet
    bool is_app_limited = false;
    bool is_retrans = false;
    bool is_ack_delayed = false;
    // ns-3 TcpRateSample: m_delivered, m_ackedSacked, m_priorDelivered, in bytes.
    std::int64_t delivered_bytes = 0;
    std::uint32_t acked_sacked_bytes = 0;
    std::uint64_t prior_delivered_bytes = 0;
};

class RateSampler {
public:
    // Linux's `tcp_min_rtt_wlen` default, 300 s, in jiffies (HZ = 1000).
    static constexpr std::uint32_t kMinRttWlen = 300 * 1000;

    void reset();
    void set_sack(bool on) { sack_ = on; }

    // Every transmission of data, new or resent, with the clock in microseconds (Linux
    // `tcp_rate_skb_sent`, called from `__tcp_transmit_skb`). A retransmission is marked lost
    // first if it was not already (see sim/docs/tcp.md: our loss marking).
    void on_send(Seq start, Seq end, std::uint64_t now_us, bool retransmission);

    // One acknowledgement, in Linux `tcp_ack`'s order: `ack_begin`, then the SACK blocks, the
    // cumulative ACK, the duplicate-ACK count without SACK, the loss marking, then `gen`.
    void ack_begin(std::uint64_t now_us, std::uint32_t mss);
    void on_sack_block(Seq left, Seq right);
    void on_cum_ack(Seq prior_una, Seq ack);
    void on_dupack_nosack();       // `tcp_add_reno_sack(sk, 1, ...)`
    void mark_lost_rfc6675(std::uint32_t mss, std::uint32_t dupthresh);
    // `tcp_rate_gen` plus the RTT update of `tcp_ack_update_rtt`; `min_rtt_us` is Linux's
    // `tcp_min_rtt` before this ACK's sample.
    const RateSample& gen(bool is_sack_reneg = false);
    const RateSample& sample() const { return rs_; }

    // A retransmission timeout: everything outstanding and not SACKed is lost
    // (`tcp_timeout_mark_lost`), which counts in `lost()` but not in a sample's `losses`.
    void mark_all_lost();
    // The handshake's round trip (Linux takes it from the SYN or SYN-ACK).
    void syn_rtt(std::int64_t rtt_us, std::uint32_t jiffies);

    // Linux `tcp_rate_check_app_limited`: `unsent` bytes not yet sent, `cwnd_pkts` the window.
    void check_app_limited(std::uint32_t unsent, std::uint32_t mss, std::uint32_t cwnd_pkts);
    // ns-3's `CalculateAppLimited` takes the in-flight value from its caller; the test uses it.
    void set_app_limited(std::uint32_t v) { app_limited_ = v; }

    std::uint32_t delivered() const { return delivered_; }
    std::uint64_t delivered_bytes() const { return delivered_bytes_; }
    std::uint64_t delivered_mstamp() const { return delivered_mstamp_; }
    std::uint64_t first_tx_mstamp() const { return first_tx_mstamp_; }
    std::uint32_t app_limited() const { return app_limited_; }
    std::uint32_t lost() const { return lost_; }
    std::uint32_t packets_out() const { return static_cast<std::uint32_t>(recs_.size()); }
    std::uint32_t sacked_out() const { return sacked_out_; }
    std::uint32_t lost_out() const { return lost_out_; }
    std::uint32_t retrans_out() const { return retrans_out_; }
    // Linux `tcp_packets_in_flight`: packets_out - (sacked_out + lost_out) + retrans_out.
    std::uint32_t packets_in_flight() const;
    std::uint32_t srtt_us() const { return srtt_us_; }  // <<3, as Linux's tp->srtt_us
    std::uint32_t min_rtt_us() const { return rtt_min_.get(); }
    // Linux tp->rate_delivered / rate_interval_us / rate_app_limited.
    std::uint32_t rate_delivered() const { return rate_delivered_; }
    std::int64_t rate_interval_us() const { return rate_interval_us_; }
    bool rate_app_limited() const { return rate_app_limited_; }

    // Per-packet transmission record (Linux's skb control block `tx` fields and `sacked` bits).
    struct Rec {
        Seq start = 0, end = 0;
        std::uint64_t tstamp_us = 0;         // last transmission
        std::uint64_t first_tx_mstamp = 0;   // tx.first_tx_mstamp
        std::uint64_t delivered_mstamp = 0;  // tx.delivered_mstamp
        bool counted = false;                // Linux zeroes tx.delivered_mstamp instead
        std::uint32_t delivered = 0;         // tx.delivered
        std::uint64_t delivered_bytes = 0;
        bool app_limited = false;
        bool sacked = false, lost = false, retrans = false /*SACKED_RETRANS*/, ever_retrans = false;
    };
    const std::vector<Rec>& records() const { return recs_; }

private:
    void skb_sent(Rec& r, std::uint64_t now_us);
    void skb_delivered(Rec& r);
    void mark_lost(Rec& r, bool count_in_sample);
    void split_at(Seq s);
    void count_delivered(std::uint32_t n, std::uint64_t bytes);

    std::vector<Rec> recs_;  // ascending sequence, the unacknowledged ones
    bool sack_ = true;
    std::uint32_t delivered_ = 0;
    std::uint64_t delivered_bytes_ = 0;
    std::uint64_t delivered_mstamp_ = 0, first_tx_mstamp_ = 0;
    std::uint32_t app_limited_ = 0;
    std::uint32_t lost_ = 0;
    std::uint32_t sacked_out_ = 0, lost_out_ = 0, retrans_out_ = 0;
    std::uint32_t rate_delivered_ = 0;
    std::int64_t rate_interval_us_ = 0;
    bool rate_app_limited_ = false;
    std::uint32_t srtt_us_ = 0;
    Minmax rtt_min_{{Minmax::Sample{0, ~0u}, Minmax::Sample{0, ~0u}, Minmax::Sample{0, ~0u}}};
    // Per ACK.
    RateSample rs_{};
    std::uint64_t now_us_ = 0;
    std::uint32_t mss_ = 0;
    std::uint32_t ack_delivered_start_ = 0, ack_lost_start_ = 0;
    std::uint32_t prior_sacked_ = 0;
    std::uint64_t first_ackt_ = 0, last_ackt_ = 0, first_sackt_ = 0, last_sackt_ = 0;
    bool retrans_data_acked_ = false, fully_acked_one_ = false;
    std::uint32_t pkts_acked_ = 0;
    Seq prior_una_ = 0, ack_ = 0;
};

}  // namespace netlab::tcp::cc
