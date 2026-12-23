// SPDX-License-Identifier: GPL-2.0-only
//
// PROVENANCE. Proportional Rate Reduction (RFC 6937, RFC 9937), ported from ns-3:
//   src/internet/model/tcp-prr-recovery.cc, ns-3-dev commit 8e24dcabcfe202dd00184eb362b56cfc3064fcd9
//   (cloned 2026-12-22 into ~/.cache/import-survey/ns-3-dev/). Licence GPL-2.0-only (the file's
//   SPDX line). Copyright (c) 2018 NITK Surathkal; authors Viyom Mittal, Vivek Jain,
//   Mohit P. Tahiliani.
// That commit is newer than the ns-3.46 release the oracle runs (sim/docs/tcp.md, "Oracle comparison"): it
// carries the RFC 9937 corrections (RecoverFS from SND.NXT - SND.UNA with the SACK refinement,
// the "+1 SMSS per duplicate ACK" estimate only without SACK, 64-bit products).
//
// What was changed, and nothing else:
//  - TcpSocketState becomes the RecoveryState struct (cwnd, ssthresh, segment size, bytes in
//    flight, SACK enabled, "retransmitted data acked"); m_cWndInfl does not exist here.
//  - `tcb->m_isRetransDataAcked` (ns-3's approximation of safeACK) becomes `safe_ack`, which the
//    connection sets when the ACK advanced SND.UNA: in a SACK recovery the hole at SND.UNA is
//    the first thing retransmitted, so the two coincide; neither has RACK-TLP for the RFC's
//    "and no further loss" half.
//  - a negative send count larger than the bytes in flight leaves cwnd 0 instead of wrapping
//    the unsigned window as ns-3's `m_bytesInFlight + static_cast<uint32_t>(sendCount)` would.
//  - ExitRecovery is the connection's: cwnd = ssthresh, as ns-3's TcpSocketBase does before
//    calling it. Logging is dropped.
#include <algorithm>
#include <cstdint>

#include "netlab/tcp/cc.hpp"

namespace netlab::tcp::cc {

void PrrRecovery::enter(RecoveryState& st, std::uint32_t unack, std::uint32_t delivered, std::uint32_t sacked) {
    prr_out_ = 0;
    prr_delivered_ = 0;
    // RFC 9937 section 6.1: RecoverFS is SND.NXT - SND.UNA at the start of recovery ...
    recover_fs_ = unack;
    // ... less what was SACKed before this ACK (sacked is the post-ACK total, delivered the
    // newly SACKed plus newly acknowledged bytes of this ACK), at least one segment.
    if (st.sack) {
        const std::int64_t fs = static_cast<std::int64_t>(unack) - static_cast<std::int64_t>(sacked) +
                                static_cast<std::int64_t>(delivered);
        recover_fs_ = static_cast<std::uint32_t>(std::max<std::int64_t>(fs, st.mss));
    }
    on_ack(st, delivered, true);
}

void PrrRecovery::on_ack(RecoveryState& st, std::uint32_t delivered, bool is_dupack) {
    // RFC 9937 section 6.2: one segment per duplicate ACK stands in for DeliveredData only
    // without SACK, and not past RecoverFS.
    if (is_dupack && !st.sack && prr_delivered_ < recover_fs_) delivered += st.mss;
    if (delivered == 0) return;
    prr_delivered_ += delivered;
    std::int64_t sndcnt = 0;
    if (st.bytes_in_flight > st.ssthresh) {
        // Proportional part: sndcnt = CEIL(prr_delivered * ssthresh / RecoverFS) - prr_out.
        const std::uint64_t dividend = static_cast<std::uint64_t>(prr_delivered_) * st.ssthresh;
        const std::uint64_t q = dividend / recover_fs_ + (dividend % recover_fs_ != 0 ? 1 : 0);
        sndcnt = static_cast<std::int64_t>(q) - static_cast<std::int64_t>(prr_out_);
    } else {
        // PRR-CRB, or PRR-SSRB on a safe ACK.
        std::int64_t limit = std::max<std::int64_t>(static_cast<std::int64_t>(prr_delivered_) - prr_out_,
                                                    static_cast<std::int64_t>(delivered));
        if (st.safe_ack) limit += st.mss;
        sndcnt = std::min<std::int64_t>(limit, static_cast<std::int64_t>(st.ssthresh) -
                                                   static_cast<std::int64_t>(st.bytes_in_flight));
    }
    // Force the fast retransmission on entering recovery.
    sndcnt = std::max<std::int64_t>(sndcnt, prr_out_ > 0 ? 0 : st.mss);
    // ns-3 adds the (possibly negative) count to an unsigned window; it is kept from wrapping.
    st.cwnd = static_cast<std::uint32_t>(std::max<std::int64_t>(st.bytes_in_flight + sndcnt, 0));
}

}  // namespace netlab::tcp::cc
