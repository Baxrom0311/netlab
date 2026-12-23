#include "netlab/tcp/cc.hpp"

#include <algorithm>

namespace netlab::tcp::cc {

std::uint32_t CongestionOps::cwnd_on_ece(const Sock& sk, std::uint32_t new_ssthresh) const {
    return std::max(new_ssthresh, sk.mss);
}

std::unique_ptr<CongestionOps> make_cubic(const Options& o);
std::unique_ptr<CongestionOps> make_dctcp(const Options& o);
std::unique_ptr<CongestionOps> make_bbr(const Options& o);

bool is_cwnd_limited(const Sock& sk) {
    if (sk.is_cwnd_limited) return true;
    if (sk.cwnd < sk.ssthresh) return sk.cwnd < 2 * static_cast<std::uint64_t>(sk.max_in_flight);
    return false;
}

namespace {

// The reference's own congestion control, `tcp_conn_v3` (OPNET Modeler 14.5,
// `~/opnet_std/std/tcp/tcp_conn_v3.pr.c`): the arithmetic that stood inline in conn.cpp until
// the hook existed, moved here unchanged. The flavour-specific recovery arithmetic (Reno's
// inflation and deflation, New Reno's partial-ACK deflation, the SACK pipe) is not an algorithm
// of this interface and stays in the connection, as it does in Linux and ns-3.
class Reference final : public CongestionOps {
public:
    Algorithm id() const override { return Algorithm::reference; }
    std::string_view name() const override { return "Reference"; }

    // `ssthresh = (snd_max - snd_una) / 2`, at least `2 * snd_mss`: the timeout (:2573-2576),
    // the fast retransmit (:2841-2846), the ECN reaction (:1856-1859), the SYN-ACK resend
    // (:6032-6035). The fast retransmit's MSS-boundary rounding (:2856) is the caller's.
    std::uint32_t ssthresh(Sock& sk, std::uint32_t bytes_in_flight) override {
        return std::max<std::uint32_t>(bytes_in_flight / 2, 2 * sk.mss);
    }

    // `tcp_cwnd_update` (:1749-1795): one MSS per ACK in slow start, clamped to ssthresh;
    // MSS*MSS/cwnd (at least 1 byte) per ACK in congestion avoidance, none during a SACK
    // recovery epoch. Per ACK, not per acknowledged segment: `acked_bytes` is not read.
    void cong_avoid(Sock& sk, std::uint32_t /*acked_bytes*/) override {
        if (sk.cwnd < sk.ssthresh) {
            sk.cwnd = std::min(sk.cwnd + sk.mss, sk.ssthresh);
        } else if (!sk.in_recovery) {
            const std::uint32_t inc = (sk.mss * sk.mss) / (sk.cwnd > 0 ? sk.cwnd : 1);
            sk.cwnd += inc > 0 ? inc : 1;
        }
    }

    // `cwnd = cwnd / 2`, at least `snd_mss` (:1849-1852), independent of the new ssthresh.
    std::uint32_t cwnd_on_ece(const Sock& sk, std::uint32_t /*new_ssthresh*/) const override {
        return std::max<std::uint32_t>(sk.cwnd / 2, sk.mss);
    }
};

}  // namespace

std::unique_ptr<CongestionOps> make_congestion_ops(Algorithm a, const Options& o) {
    switch (a) {
        case Algorithm::reference: break;
        case Algorithm::cubic: return make_cubic(o);
        case Algorithm::dctcp: return make_dctcp(o);
        case Algorithm::bbr: return make_bbr(o);
    }
    return std::make_unique<Reference>();
}

namespace {
OpsWrapperForTest& ops_wrapper() {
    static OpsWrapperForTest w;
    return w;
}
}  // namespace

void set_ops_wrapper_for_test(OpsWrapperForTest w) { ops_wrapper() = std::move(w); }

std::unique_ptr<CongestionOps> wrap_for_test(std::unique_ptr<CongestionOps> ops) {
    const OpsWrapperForTest& w = ops_wrapper();
    return w ? w(std::move(ops)) : std::move(ops);
}

}  // namespace netlab::tcp::cc
