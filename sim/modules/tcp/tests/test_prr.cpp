// Proportional Rate Reduction (RFC 6937 / RFC 9937), ported from ns-3's TcpPrrRecovery
// (src/cc_prr.cpp carries the provenance). Issue #294.
//
// The first six cases are ns-3's own unit tests, translated: src/internet/test/
// tcp-prr-recovery-test.cc at ns-3-dev 8e24dcabcfe202dd00184eb362b56cfc3064fcd9 (GPL-2.0-only,
// Copyright (c) 2018 NITK Surathkal), PrrRecoveryTest and PrrRecoveryArithmeticTest with the
// suite's parameter rows. ns-3 runs its two SSRB/CRB pairs with identical parameters (the
// suite never switched the reduction bound it names); they are kept as four rows here so the
// citation matches row for row. The last cases are ours.
#include <catch2/catch_test_macros.hpp>

#include <string>

#include "netlab/tcp/cc.hpp"

using namespace netlab::tcp;

namespace {

// PrrRecoveryTest::DoRun.
void prr_recovery_test(std::uint32_t cwnd, std::uint32_t mss, std::uint32_t ssthresh, std::uint32_t unack,
                       std::uint32_t in_flight, std::uint32_t delivered, std::uint32_t sent) {
    cc::RecoveryState st;
    st.cwnd = cwnd;
    st.mss = mss;
    st.ssthresh = ssthresh;
    st.bytes_in_flight = in_flight;
    st.sack = false;  // the "+1 SMSS per duplicate ACK" estimate the test relies on
    cc::PrrRecovery r;
    r.enter(st, unack, 0, 0);
    // "There should be at least one transmission on entering recovery"
    CHECK(st.cwnd >= cwnd + mss);
    for (std::uint32_t i = 0; i < sent; i += mss) r.bytes_sent(mss);
    in_flight += st.cwnd - cwnd;
    st.bytes_in_flight = in_flight;
    cwnd = st.cwnd;
    r.on_ack(st, delivered, false);
    if (in_flight > st.ssthresh)
        CHECK(st.cwnd <= cwnd);  // "Updated cwnd should be less than or equal to the existing cwnd"
    else
        CHECK(st.cwnd >= cwnd);  // "Updated cwnd should be greater than or equal to the existing cwnd"
}

// PrrRecoveryArithmeticTest::DoRun.
void prr_arithmetic_test(std::uint32_t mss, std::uint32_t ssthresh, std::uint32_t in_flight,
                         std::uint32_t sent_in_recovery, std::uint32_t delivered, std::uint32_t expected) {
    cc::RecoveryState st;
    st.mss = mss;
    st.ssthresh = ssthresh;
    st.bytes_in_flight = in_flight;
    st.sack = false;
    cc::PrrRecovery r;
    r.enter(st, in_flight, 0, 0);
    for (std::uint32_t s = 0; s < sent_in_recovery; s += mss) r.bytes_sent(mss);
    r.on_ack(st, delivered, false);
    CHECK(st.cwnd == expected);  // "cwnd does not match value computed with correct arithmetic"
}

}  // namespace

TEST_CASE("PRR (ns-3 tcp-prr-recovery-test): bytesInFlight greater than ssThresh, SSRB row") {
    prr_recovery_test(3000, 500, 2500, 3000, 3000, 500, 1000);
}
TEST_CASE("PRR (ns-3 tcp-prr-recovery-test): bytesInFlight lower than ssThresh, SSRB row") {
    prr_recovery_test(1000, 500, 2500, 3000, 1000, 500, 1000);
}
TEST_CASE("PRR (ns-3 tcp-prr-recovery-test): bytesInFlight greater than ssThresh, CRB row") {
    prr_recovery_test(3000, 500, 2500, 3000, 3000, 500, 1000);
}
TEST_CASE("PRR (ns-3 tcp-prr-recovery-test): bytesInFlight lower than ssThresh, CRB row") {
    prr_recovery_test(1000, 500, 2500, 3000, 1000, 500, 1000);
}
TEST_CASE("PRR (ns-3 tcp-prr-recovery-test): the proportional branch must not overflow a 32-bit product") {
    prr_arithmetic_test(1000, 100000, 200000, 0, 50000, 225500);
}
TEST_CASE("PRR (ns-3 tcp-prr-recovery-test): the CRB branch must not wrap the unsigned subtraction") {
    prr_arithmetic_test(1000, 100000, 50000, 50000, 1000, 51000);
}

TEST_CASE("PRR: a whole recovery sends ssthresh over RecoverFS of what is delivered (RFC 6937 section 3)") {
    // RFC 6937's own example shape: 20 segments in flight, one lost, ssthresh 10 segments, a SACK
    // for every later segment. Over the recovery PRR sends CEIL(prr_delivered * ssthresh /
    // RecoverFS) in total: one segment for every two delivered, spread evenly, and the window
    // ends at ssthresh, where a classic recovery would send nothing for half a window and then
    // burst.
    const std::uint32_t mss = 1000;
    cc::RecoveryState st;
    st.mss = mss;
    st.ssthresh = 10 * mss;
    st.sack = true;
    cc::PrrRecovery r;
    // The third duplicate ACK enters: 20 segments outstanding, 3 SACKed so far, the last one
    // newly; the RFC 6675 pipe leaves out the SACKed three and the lost one.
    st.bytes_in_flight = 20 * mss - 3 * mss - mss;
    r.enter(st, 20 * mss, mss, 3 * mss);
    CHECK(r.recover_fs() == 18 * mss);
    std::uint32_t sent = st.cwnd > st.bytes_in_flight ? (st.cwnd - st.bytes_in_flight) / mss : 0;
    CHECK(sent == 1);  // the fast retransmission is forced
    r.bytes_sent(mss);
    std::uint32_t pipe = st.bytes_in_flight + mss;
    std::uint32_t total = 1;
    for (int k = 0; k < 16; ++k) {  // the 16 segments after the third duplicate are SACKed one by one
        pipe -= mss;
        st.bytes_in_flight = pipe;
        r.on_ack(st, mss, true);
        const std::uint32_t n = st.cwnd > pipe ? (st.cwnd - pipe) / mss : 0;
        for (std::uint32_t i = 0; i < n; ++i) r.bytes_sent(mss);
        pipe += n * mss;
        total += n;
    }
    // prr_delivered = 17 segments; CEIL(17 * 10 / 18) = 10 segments sent, one of them the
    // retransmission.
    CHECK(r.prr_delivered() == 17 * mss);
    CHECK(total == 10);
    CHECK(r.prr_out() == 10 * mss);
    CHECK(pipe <= st.ssthresh);
}
