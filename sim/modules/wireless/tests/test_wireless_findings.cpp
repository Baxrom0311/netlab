// The disagreements with the reference recorded in sim/docs/reference-findings.md as findings
// W1 to W17, each closed here by a test that fails on the behaviour the finding describes.
//
// Every expected number in this file is derived from the measured 802.11b constants
// (SIFS 10 us, slot 20 us, DIFS 50 us, long PLCP preamble 192 us, ACK and CTS 112 bits, RTS
// 160 bits, MPDU header 224 bits, control frames at the 1 Mbit/s minimum mandatory rate) and is
// written out in the test that uses it, so a reader can check the arithmetic rather than trust it.
#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "test_helpers.hpp"

using Catch::Approx;
using namespace netlab;
using namespace netlab::wireless;
using namespace netlab::wireless::test;

namespace {

StationOptions station(double x, std::int64_t address, std::int64_t dest, double rate = 11'000'000.0) {
    StationOptions o;
    o.address = address;
    o.bss_id = kBssidNotUsed;
    o.position = Position{x, 0, 0};
    o.data_rate_bps = rate;
    o.transmit_power_w = 0.005;
    o.rx_power_threshold_dbm = -95.0;
    o.traffic_destination = dest;
    o.packet_size = "constant (8184)";  // 1023 octets
    o.interarrival = "constant (0.0005)";
    o.start_time = 0.1;
    o.buffer_bits = 10'000'000;
    return o;
}

StationOptions silent(double x, std::int64_t address, std::int64_t dest) {
    StationOptions o = station(x, address, dest);
    o.start_time = -1.0;
    o.interarrival = "constant (1000.0)";
    return o;
}

}  // namespace

namespace {

// The rising and falling edges of a transmitter's `busy` statistic, i.e. every frame it put on
// the air, as (first bit, last bit).
std::vector<std::pair<SimTime, SimTime>> air_of(Scenario& s, ObjId tx) {
    std::vector<std::pair<SimTime, SimTime>> out;
    const auto* sm = s.n().local_stat(tx, stat::kRadioTxBusy);
    if (sm == nullptr) return out;
    SimTime up{};
    bool on = false;
    for (const auto& x : *sm) {
        if (x.value > 0.0 && !on) {
            up = x.time;
            on = true;
        } else if (x.value == 0.0 && on) {
            out.emplace_back(up, x.time);
            on = false;
        }
    }
    return out;
}

}  // namespace

// ---- W14: the receiver-idle clock's initial value (REFUTED) -----------------------------------

TEST_CASE("W14 refuted: the first frame of a run waits a DIFS on the NAV, not on the idle clock",
          "[wireless][findings][W14]") {
    // Finding W14 recorded that the reference starts its receiver-idle clock two DIFS before time
    // zero while ours starts it at the current time, and claimed the observable was that "an MSDU
    // offered in the first DIFS of a run goes straight out there and waits here".
    //
    // The observable is false, and this test is what shows it. The reference's deference condition
    // has TWO idle terms - the medium must have been idle for a DIFS measured from the
    // receiver-idle clock AND from the NAV - and the same init block that puts the idle clock two
    // DIFS in the past puts the NAV at zero. Zero is the later of the two, so the NAV term is
    // strictly the tighter one and the idle clock's initial value cannot decide anything before
    // the first reception; after a reception both models set the idle clock to the current time.
    // Starting it two DIFS early was tried here and moved nothing at all.
    //
    // So the behaviour to pin is the one both models have: an MSDU offered at t = 0 is held by the
    // NAV term, and its deference ends one DIFS after zero.
    //
    // REWRITTEN 2026-12-25 for finding W31. This test used to pin the first bit at exactly one
    // DIFS, "no backoff is drawn for a first attempt whose deference completed", and that half was
    // a reading, never a measurement - and wrong. A station that does not find the medium idle in
    // IDLE defers (`wlan_mac.pr.c:7554`), and the deference's last branch asks for a backoff before
    // any data frame (`:6490-6498`); the medium at t = 0 is not idle, by the NAV term above. Grid
    // row 0 (`sim/modules/validate/tests/test_wlan_refmac_grid.cpp`) measures it against the
    // reference's own MAC: one draw before the first frame on five seeds out of five, and a media
    // access delay of one DIFS plus the slots drawn. So the first bit is at one DIFS plus the
    // backoff, and the DIFS is what is left when the drawn slots are taken off.
    Scenario s;
    StationOptions o = station(0.0, 1, 2);
    o.start_time = 0.0;                   // the first MSDU is offered at t = 0 exactly
    o.interarrival = "constant (0.01)";
    auto a = s.b().add_station("a", o);
    (void)s.b().add_station("b", silent(5.0, 2, 1));
    REQUIRE(s.n().run_until(SimTime::from_seconds(0.05)).has_value());

    const auto air = air_of(s, a.tx);
    REQUIRE(!air.empty());
    // One backoff before the first frame, and the frame at one DIFS = SIFS + 2 * slot = 10 + 40
    // = 50 us plus its slots, and not a picosecond more.
    const auto& draws = s.mac_of(a)->drawn_backoffs();
    REQUIRE(!draws.empty());
    CHECK(air.front().first.ps() == 50'000'000 + static_cast<std::int64_t>(draws.front()) * 20'000'000);
}

// ---- W8: what Queue Size counts ---------------------------------------------------------------

TEST_CASE("W8: Queue Size counts the MSDU in service and is written again when it completes",
          "[wireless][findings][W8]") {
    // The reference's queue counter is the number of MSDUs that have ARRIVED and not yet
    // COMPLETED: the one being transmitted is still counted, and the statistic is written again
    // when it finishes (wlan_mac.pr.m: incremented on arrival and written after the insert,
    // decremented and written again at each completion site). Ours wrote the QUEUE's own length
    // after popping the MSDU into service - exactly one lower for the whole service time - and
    // wrote nothing at all when the MSDU finished.
    //
    // One MSDU, offered once, makes the difference plain: the value falls to zero when the MSDU
    // COMPLETES, not when it enters service, and those two instants are a whole service time apart.
    Scenario s;
    StationOptions o = station(0.0, 1, 2);
    o.interarrival = "constant (1000.0)";   // exactly one MSDU in the run
    o.start_time = 0.1;
    auto a = s.b().add_station("a", o);
    (void)s.b().add_station("b", silent(5.0, 2, 1));
    REQUIRE(s.n().run_until(SimTime::from_seconds(0.2)).has_value());

    WlanMac* ma = s.mac_of(a);
    REQUIRE(ma != nullptr);
    REQUIRE(ma->msdus_delivered() == 0);    // a sends; b is the one that delivers
    REQUIRE(ma->fragments_sent() == 1);

    const auto* series = s.n().local_stat(a.mac, stat::kQueueSize);
    REQUIRE(series != nullptr);
    std::vector<std::pair<std::int64_t, double>> samples;
    for (const auto& sm : *series) samples.emplace_back(sm.time.ps(), sm.value);
    REQUIRE(samples.size() == 3);

    // Registration writes a zero; the MSDU arrives at 0.1 s and the count goes to one.
    CHECK(samples[0].first == 0);
    CHECK(samples[0].second == 0.0);
    CHECK(samples[1].first == 100'000'000'000);
    CHECK(samples[1].second == 1.0);

    // The count returns to zero when the MSDU COMPLETES - when its ACK arrives - and not when it
    // enters service. The medium has been idle since the run began and the NAV is long expired by
    // 0.1 s, so the frame goes out at the instant the MSDU arrives: 8408 bits at 11 Mbit/s behind
    // a 192 us preamble is 956.3636 us on the air, b is 5 m away so each crossing takes 16 667 ps
    // (finding W21, 2026-12-21: 5 m / 3.0e8, the reference's PROP_VELOCITY; it was 16 678 ps at
    // the physical constant), and the 304 us ACK follows a SIFS after the last bit reaches b.
    //   0.1 s + 956 363 636 + 16 667 + 10 000 000 + 304 000 000 + 16 667 ps
    CHECK(samples[2].second == 0.0);
    CHECK(samples[2].first == 101'270'396'970);  // W21: was 101 270 396 992
    // The old code wrote that zero at the instant the MSDU went INTO service, which here is the
    // instant it arrived - so the statistic read zero for the whole 1 270 396 970 ps the station
    // was busy with an MSDU it still held.
    CHECK(samples[2].first - samples[1].first == 1'270'396'970);  // W21: was 1 270 396 992
}

// ---- W5: what an ACK reserves -----------------------------------------------------------------

TEST_CASE("W5: an ACK carries the remainder of the NAV, not always zero",
          "[wireless][findings][W5]") {
    // The reference derives an ACK's duration from the NAV it has just set from the data frame's
    // own duration field: what is left of the reservation once the ACK itself has been sent
    // (wlan_mac.pr.m, the ACK build). For an unfragmented frame that comes out at exactly zero,
    // which is what ours always sent. During a fragment burst it is two SIFS, an ACK and the next
    // fragment - the part of the burst still to come - and a station that hears the ACK but not
    // the data sender takes its NAV from it.
    //
    // Closing this needed the other half of the same mechanism: the reference advances its NAV
    // from a data frame addressed to ITSELF as well, and ours only did so for frames addressed to
    // somebody else, so there was no NAV for an ACK's duration to be the remainder of.

    SECTION("an unfragmented frame is answered with a zero, as the reference computes") {
        Scenario s;
        StationOptions o = station(0.0, 1, 2);
        o.interarrival = "constant (0.02)";
        (void)s.b().add_station("a", o);
        auto b = s.b().add_station("b", silent(5.0, 2, 1));
        REQUIRE(s.n().run_until(SimTime::from_seconds(0.5)).has_value());
        WlanMac* mb = s.mac_of(b);
        REQUIRE(mb != nullptr);
        REQUIRE(mb->acks_sent() > 10);
        // The data frame reserved a SIFS and the ACK; once the ACK is sent nothing is left.
        CHECK(mb->max_ack_duration().ps() == 0);
        CHECK(mb->last_ack_duration().ps() == 0);
    }

    SECTION("a fragment burst is answered with the rest of the burst") {
        // 1023 octets at a 256-octet threshold: four fragments of 2048, 2048, 2048 and 2040 bits.
        // The data frame carrying a fragment that is not the last reserves three SIFS, two ACKs
        // and the next fragment; the ACK answering it carries that less a SIFS and an ACK, which
        // is two SIFS (20 us), one ACK (304 us) and the next fragment.
        //
        // UPDATED 2026-12-20: finding W6 has closed, so the arithmetic is now done on EXACT
        // times. The duration field carries a raw time rather than whole microseconds rounded
        // up, and this section's own comment predicted what that would do - "with exact
        // durations that leftover would be zero" - so these three values are the prediction
        // being collected, not a fit to whatever the run prints.
        //
        // Control frames go at 1 Mbit/s, data at 11 Mbit/s, DSSS long preamble (192 us PLCP):
        //   T(ACK)  = 192 + 112 / 1e6              = 304 000 000 ps
        //   a fragment of 2048 bits -> frame 2272 bits:
        //     T = 192 000 000 + 2272e12 / 11e6     = 192 000 000 + 206 545 455 = 398 545 455 ps
        //   the last fragment, 2040 bits -> frame 2264 bits:
        //     T = 192 000 000 + 2264e12 / 11e6     = 192 000 000 + 205 818 182 = 397 818 182 ps
        // An ACK answering a fragment that has a successor carries 2*SIFS + T(ACK) + T(next):
        //   successor is a full 2048-bit fragment (fragments 0 and 1):
        //     20 000 000 + 304 000 000 + 398 545 455 = 722 545 455 ps
        //   successor is the short last fragment (fragment 2):
        //     20 000 000 + 304 000 000 + 397 818 182 = 721 818 182 ps
        // and the ACK answering the LAST fragment carries exactly 0: that frame reserved only a
        // SIFS and an ACK, 314 us, and the ACK consumes all of it. Under the old rounding it
        // carried 148 462 ps instead, because each earlier fragment's reservation was rounded UP
        // and the NAV keeps whichever horizon is later, so the slack survived to the end of the
        // burst. Removing the rounding removes the slack, and the residue is now zero.
        //
        // For comparison, the three values this section asserted before W6 closed, and the
        // rounding that produced them:
        //   ceil(1 036 545 455 ps) = 1037 us reserved -> 1037 - 314 = 723 us
        //   ceil(1 035 818 182 ps) = 1036 us reserved -> 1036 - 314 = 722 us
        const std::int64_t t_next_full = 192'000'000 + 206'545'455;
        const std::int64_t t_next_last = 192'000'000 + 205'818'182;
        CHECK(20'000'000 + 304'000'000 + t_next_full == 722'545'455);
        CHECK(20'000'000 + 304'000'000 + t_next_last == 721'818'182);

        Scenario s;
        StationOptions o = station(0.0, 1, 2);
        o.frag_threshold_octets = 256;
        o.interarrival = "constant (0.02)";
        auto a = s.b().add_station("a", o);
        auto b = s.b().add_station("b", silent(5.0, 2, 1));
        REQUIRE(s.n().run_until(SimTime::from_seconds(0.5)).has_value());

        WlanMac* ma = s.mac_of(a);
        WlanMac* mb = s.mac_of(b);
        REQUIRE(mb != nullptr);
        REQUIRE(mb->acks_sent() > 40);
        CHECK(ma->fragments_sent() >= mb->msdus_delivered() * 4);

        // Before W5's fix every ACK of the run carried zero and this set held one value.
        const std::set<std::int64_t> expected{0, 721'818'182, 722'545'455};
        CHECK(mb->ack_durations_seen() == expected);
        CHECK(mb->max_ack_duration().ps() == 722'545'455);
        // Not a whole number of microseconds, which is the W6 half of this: under the old
        // rounding every one of these was.
        CHECK(mb->max_ack_duration().ps() % 1'000'000 != 0);
    }
}

// ---- W4: what an RTS reserves -----------------------------------------------------------------

TEST_CASE("W4: an RTS reserves one fragment and its answer, never the fragment after it",
          "[wireless][findings][W4]") {
    // The reference builds the RTS duration from exactly four terms - a CTS, an ACK, the data
    // frame about to be sent, and three SIFS - whatever the fragment count (wlan_mac.pr.m, the two
    // lines that build the RTS duration). The fragment AFTER this one is covered by the data
    // frame's own duration field and by the ACK's, not by the RTS's. Ours reached for
    // `data_duration(more_frag, ...)`, which added a further SIFS, the next fragment's air time,
    // another SIFS and another ACK.
    //
    // A 1023-octet MSDU with a 256-octet fragmentation threshold is four fragments of 2048, 2048,
    // 2048 and 2040 bits. The first fragment's MAC frame is 224 + 2048 = 2272 bits, 206.545 us at
    // 11 Mbit/s behind a 192 us preamble. A CTS and an ACK are both 112 bits at the 1 Mbit/s
    // minimum mandatory rate behind the same preamble: 304 us each. Three SIFS are 30 us.
    // 2272 / 11e6 s is 206.545454... us, which the transmission-delay helper rounds to the
    // nearest picosecond: 206 545 455 ps.
    const std::int64_t t_first_fragment = 192'000'000 + 206'545'455;
    const std::int64_t t_control = 192'000'000 + 112'000'000;
    CHECK(t_first_fragment == 398'545'455);
    CHECK(t_control == 304'000'000);
    const std::int64_t expected = 30'000'000 + t_control + t_control + t_first_fragment;
    CHECK(expected == 1'036'545'455);

    Scenario s;
    StationOptions o = station(0.0, 1, 2);
    o.frag_threshold_octets = 256;        // four fragments
    o.rts_threshold_octets = 100;         // every MSDU is RTS-protected
    o.interarrival = "constant (0.02)";
    auto a = s.b().add_station("a", o);
    (void)s.b().add_station("b", silent(5.0, 2, 1));
    // A third station in earshot of both, sending nothing: all it does is hear the RTS and set
    // its NAV from it, which is the behaviour the reservation length actually governs.
    auto c = s.b().add_station("c", silent(10.0, 3, 1));
    REQUIRE(s.n().run_until(SimTime::from_seconds(0.5)).has_value());

    WlanMac* ma = s.mac_of(a);
    WlanMac* mc = s.mac_of(c);
    REQUIRE(ma != nullptr);
    REQUIRE(mc != nullptr);
    REQUIRE(ma->rts_sent() > 10);

    // The reservation itself, to the picosecond. Before the fix this read 1 759 090 910 ps: a
    // further SIFS (10 us), the next fragment (398.545 us), another SIFS and another ACK
    // (304 us) - 722.545 us too much, so every station in earshot stayed silent that much longer
    // after every RTS of a fragmented MSDU.
    CHECK(ma->last_rts_duration().ps() == expected);
    CHECK(ma->last_rts_duration().ps() != 1'759'090'910);

    // And the third station really is being silenced by it: it hears the RTS, which is addressed
    // to somebody else, and advances its NAV on every one.
    CHECK(mc->nav_updates_from_others() > 10);
    CHECK(mc->frames_sent() == 0);
}

// ---- W11: what the higher layer may offer -----------------------------------------------------

TEST_CASE("W11: an oversized or zero-length MSDU is refused and counted as a buffer overflow",
          "[wireless][findings][W11]") {
    // The reference applies four admission tests to an MSDU arriving from the higher layer, in one
    // compound condition, and counts all four under Data Dropped (Buffer Overflow)
    // (wlan_mac.pr.m, the higher-layer arrival handler and the drop function it calls). Ours
    // applied only the buffer test, so `kMaxMsduBits` and `Large Packet Processing` were declared
    // and read by nothing.
    //
    // The maximum MSDU is 2304 octets = 18432 bits.
    CHECK(kMaxMsduBits == 18432);

    SECTION("over the maximum, with Large Packet Processing disabled: refused") {
        Scenario s;
        StationOptions o = station(0.0, 1, 2);
        o.packet_size = "constant (24000)";   // 3000 octets, well over the 2304-octet maximum
        o.interarrival = "constant (0.01)";
        o.large_packet_processing = false;
        auto a = s.b().add_station("a", o);
        auto b = s.b().add_station("b", silent(5.0, 2, 1));
        REQUIRE(s.n().run_until(SimTime::from_seconds(0.5)).has_value());

        WlanMac* ma = s.mac_of(a);
        WlanMac* mb = s.mac_of(b);
        REQUIRE(ma != nullptr);
        // Every MSDU offered is refused, nothing reaches the air, and nothing is delivered.
        // 40 MSDUs: one every 10 ms from 0.1 s, and the one due at 0.5 s, exactly the duration,
        // is never generated -- the reference never executes an event there (finding K60).
        // Until 2026-12-22 the three sections of this case counted it: 41, and 82 samples.
        CHECK(ma->dropped_overflow() == 40);
        CHECK(ma->fragments_sent() == 0);
        CHECK(mb->msdus_delivered() == 0);
        // And each refusal is a 24000-bit sample under the buffer-overflow statistic, which is
        // where the reference puts a size refusal - not under a statistic of its own.
        const auto drops = s.stat_values(a.mac, stat::kDroppedOverflowBits);
        REQUIRE(drops.size() == 80);          // one value and one zero per refusal
        double sum = 0.0;
        for (const double v : drops) sum += v;
        CHECK(sum == 40.0 * 24000.0);
    }

    SECTION("over the maximum, with Large Packet Processing enabled and a legal fragment: carried") {
        // Large Packet Processing alone is NOT enough, and that is the reference's arithmetic
        // rather than an accident: with no fragmentation threshold the fragment size IS the MSDU
        // size, so the second test still refuses a 24000-bit MSDU. A 1024-octet threshold makes
        // the fragment 8192 bits, under the maximum, and then the MSDU is carried.
        Scenario s;
        StationOptions o = station(0.0, 1, 2);
        o.packet_size = "constant (24000)";
        o.frag_threshold_octets = 1024;
        o.interarrival = "constant (0.01)";
        o.large_packet_processing = true;
        auto a = s.b().add_station("a", o);
        auto b = s.b().add_station("b", silent(5.0, 2, 1));
        REQUIRE(s.n().run_until(SimTime::from_seconds(0.5)).has_value());

        WlanMac* ma = s.mac_of(a);
        WlanMac* mb = s.mac_of(b);
        CHECK(ma->dropped_overflow() == 0);
        CHECK(ma->fragments_sent() > 10);
        CHECK(mb->msdus_delivered() > 10);
    }

    SECTION("a zero-length MSDU is always refused") {
        Scenario s;
        StationOptions o = station(0.0, 1, 2);
        o.packet_size = "constant (0)";
        o.interarrival = "constant (0.01)";
        o.large_packet_processing = true;     // makes no difference: zero is refused regardless
        auto a = s.b().add_station("a", o);
        auto b = s.b().add_station("b", silent(5.0, 2, 1));
        REQUIRE(s.n().run_until(SimTime::from_seconds(0.5)).has_value());

        WlanMac* ma = s.mac_of(a);
        WlanMac* mb = s.mac_of(b);
        CHECK(ma->dropped_overflow() == 40);  // 41 until K60; see the first section
        CHECK(ma->fragments_sent() == 0);
        CHECK(mb->msdus_delivered() == 0);
    }

    SECTION("a fragment over the maximum is refused whatever Large Packet Processing says") {
        // Large Packet Processing lets the MSDU in, but a 3000-octet fragmentation threshold would
        // then put a 24000-bit fragment on the air. The reference refuses that on the second of
        // its four tests, which Large Packet Processing does not gate.
        Scenario s;
        StationOptions o = station(0.0, 1, 2);
        o.packet_size = "constant (48000)";   // 6000 octets
        o.frag_threshold_octets = 3000;       // over the 2304-octet maximum
        o.interarrival = "constant (0.01)";
        o.large_packet_processing = true;
        auto a = s.b().add_station("a", o);
        auto b = s.b().add_station("b", silent(5.0, 2, 1));
        REQUIRE(s.n().run_until(SimTime::from_seconds(0.5)).has_value());

        WlanMac* ma = s.mac_of(a);
        WlanMac* mb = s.mac_of(b);
        CHECK(ma->dropped_overflow() == 40);  // 41 until K60; see the first section
        CHECK(ma->fragments_sent() == 0);
        CHECK(mb->msdus_delivered() == 0);
    }
}

// ---- W10: reassembly --------------------------------------------------------------------------

TEST_CASE("W10: Max Receive Lifetime bounds the gap between fragments, not the whole burst",
          "[wireless][findings][W10]") {
    // The reference stamps its defragmentation buffer with the arrival time of the LAST fragment
    // inserted and expires it when that stamp is a whole Max Receive Lifetime old
    // (wlan_mac.pr.m: the expiry test in the defragmentation-list walk, and the stamp rewritten
    // just before every insert). The attribute therefore bounds the GAP between consecutive
    // fragments. Ours measured from the FIRST fragment, so a burst longer than the lifetime was
    // thrown away however promptly its fragments arrived.
    //
    // A 1023-octet MSDU with a 64-octet fragmentation threshold is 16 fragments: 8184 / 512 = 15
    // full fragments and a 504-bit remainder. Each fragment is 224 + 512 = 736 bits at 11 Mbit/s
    // behind a 192 us preamble (258.9 us), then SIFS + a 304 us ACK + SIFS, so they arrive about
    // 0.58 ms apart and the burst runs about 9.3 ms. A 2 ms lifetime sits between the two.
    CHECK(8184 / 512 == 15);
    CHECK(8184 - 15 * 512 == 504);

    Scenario s;
    StationOptions o = station(0.0, 1, 2);
    o.frag_threshold_octets = 64;
    o.interarrival = "constant (0.05)";
    auto a = s.b().add_station("a", o);
    StationOptions b_opt = silent(5.0, 2, 1);
    b_opt.max_receive_lifetime = SimTime::from_us(2000);
    auto b = s.b().add_station("b", b_opt);
    REQUIRE(s.n().run_until(SimTime::from_seconds(1.0)).has_value());

    WlanMac* ma = s.mac_of(a);
    WlanMac* mb = s.mac_of(b);
    REQUIRE(ma != nullptr);
    REQUIRE(mb != nullptr);

    // Every MSDU the sender finished is delivered whole, and nothing was ever discarded: the gaps
    // are all well under the 2 ms lifetime. Before the fix the buffer expired about four
    // fragments into each burst and not one MSDU of the run arrived.
    CHECK(ma->fragments_sent() >= mb->msdus_delivered() * 16);
    CHECK(mb->msdus_delivered() >= 17);
    CHECK(mb->reassembly_discards() == 0);
    // Reassembly is exact: the bits handed up are the bits the sender declared.
    CHECK(mb->bits_delivered() == mb->msdus_delivered() * 8184);
    CHECK(mb->body_bits_delivered() == mb->bits_delivered());
}

TEST_CASE("W10: a fragment that is not fragment 0 cannot start a reassembly",
          "[wireless][findings][W10]") {
    // With no buffer for this source, the reference destroys a fragment whose number is not zero
    // instead of starting a buffer from it (wlan_mac.pr.m, the branch taken when the source has no
    // defragmentation entry). Ours started a fresh buffer from whatever arrived, and when the
    // burst's LAST fragment arrived with no buffer at all it went straight up to the higher layer
    // as a whole MSDU - a packet built from the wrong fragment, stamped with the MSDU's declared
    // size so that nothing downstream could tell.
    //
    // A lifetime SHORTER than the gap between fragments makes that happen on every burst: each
    // fragment finds the previous buffer expired, so fragment 0 opens a buffer that fragment 1
    // expires, and so on to the last fragment, which arrives orphaned.
    Scenario s;
    StationOptions o = station(0.0, 1, 2);
    o.frag_threshold_octets = 64;          // 16 fragments, about 0.58 ms apart
    o.interarrival = "constant (0.05)";
    auto a = s.b().add_station("a", o);
    StationOptions b_opt = silent(5.0, 2, 1);
    b_opt.max_receive_lifetime = SimTime::from_us(100);   // shorter than the inter-fragment gap
    auto b = s.b().add_station("b", b_opt);
    REQUIRE(s.n().run_until(SimTime::from_seconds(1.0)).has_value());

    WlanMac* ma = s.mac_of(a);
    WlanMac* mb = s.mac_of(b);
    REQUIRE(ma != nullptr);
    REQUIRE(mb != nullptr);
    CHECK(ma->fragments_sent() > 100);     // the sender is working normally

    // Nothing is delivered, because no MSDU can be reassembled - and nothing CORRUPT is delivered,
    // which is the point. Before the fix every burst's last fragment was handed up as a whole
    // MSDU: msdus_delivered() counted them and bits_delivered() believed their declared size.
    CHECK(mb->msdus_delivered() == 0);
    CHECK(mb->bits_delivered() == 0);
    CHECK(mb->body_bits_delivered() == 0);
    // And the loss is counted rather than silent.
    CHECK(mb->reassembly_discards() > 100);
}

// ---- W12: the eighth global statistic ---------------------------------------------------------

TEST_CASE("W12: Wireless LAN.Network Load is registered per BSS and written on every enqueue",
          "[wireless][findings][W12]") {
    // The reference registers EIGHT global statistics, not the seven this module declared. The
    // eighth, "Wireless LAN.Network Load (bits/sec)", is dimensioned on the BSS id, and it is
    // written with the MSDU's size and then zero inside the function that puts an MSDU on the
    // higher-layer queue - so one sample pair per accepted MSDU, per BSS.
    // (wireless_lan/wlan_mac.pr.m, the Oms_Dim_Stat_Reg call among the statistic registrations
    // and the pair of Oms_Dim_Stat_Write calls at the end of the enqueue function.)
    Scenario s;
    StationOptions a_opt = station(0.0, 1, 2);
    a_opt.bss_id = 7;
    a_opt.interarrival = "constant (0.01)";
    StationOptions b_opt = silent(5.0, 2, 1);
    b_opt.bss_id = 7;
    auto a = s.b().add_station("a", a_opt);
    (void)s.b().add_station("b", b_opt);
    REQUIRE(s.n().run_until(SimTime::from_seconds(1.0)).has_value());

    WlanMac* ma = s.mac_of(a);
    REQUIRE(ma != nullptr);

    // The series exists at all, under the BSS id as its dimension key.
    const auto per_bss = s.n().global_stat(stat::kGlobalNetworkLoad, 7);
    REQUIRE(!per_bss.empty());
    // One value/zero pair per MSDU the station accepted, and every non-zero sample is an MSDU
    // size. The undimensioned Load statistic is written for the SAME MSDUs, so the two agree.
    const auto load = s.n().global_stat(stat::kGlobalLoad);
    REQUIRE(!load.empty());
    CHECK(per_bss.size() == load.size());
    double net_sum = 0.0;
    std::size_t nonzero = 0;
    for (const auto& sm : per_bss) {
        if (sm.value == 0.0) continue;
        ++nonzero;
        CHECK(sm.value == 8184.0);
        net_sum += sm.value;
    }
    CHECK(nonzero == per_bss.size() / 2);
    double load_sum = 0.0;
    for (const auto& sm : load) load_sum += sm.value;
    CHECK(net_sum == load_sum);

    // And it really is keyed on the BSS: nothing was written under another BSS's key.
    CHECK(s.n().global_stat(stat::kGlobalNetworkLoad, 9).empty());
    // The run is deterministic, so the counts are exact: 90 MSDUs offered in the 0.9 s the
    // source is running, 180 samples, 90 * 8184 = 736 560 bits. Before the fix the series did
    // not exist at all and every one of these read zero. (91, 182 and 744 744 until
    // 2026-12-22: the 91st was the MSDU due at exactly the duration, which the reference never
    // generates -- finding K60.)
    CHECK(nonzero == 90);
    CHECK(per_bss.size() == 180);
    CHECK(net_sum == 736'560.0);
}

// ---- W2: the twelve traffic-volume statistics are rectangles, not impulses --------------------

TEST_CASE("W2: a traffic-volume sample pair spans the frame's air time",
          "[wireless][findings][W2]") {
    // The reference writes each traffic-volume statistic TWICE per frame, and the two samples are
    // a whole air time apart: on transmit the value now and the zero at
    // `current_time + total_pk_size / rate` (wlan_mac.pr.m, extracted lines 2950-2957 and eight
    // more transmit sites), on receive the value at
    // `current_time - rcvd_pk_size / rcvd_frame_drate` and the zero now (line 4523 and seven
    // receive sites). Ours wrote both at the same instant, which makes every one of the twelve a
    // zero-width impulse: a time-average integrates nothing at all.
    //
    // One MSDU and its ACK pin all four shapes. The expected timestamps are not constants here -
    // they are the transmitter's own `busy` edges, which is what "the frame's air time" means in
    // this module, so the test states the RELATION the reference states and not a number fitted
    // to it.
    Scenario s;
    StationOptions o = station(0.0, 1, 2);
    o.interarrival = "constant (1000.0)";   // exactly one MSDU in the run
    o.start_time = 0.1;
    auto a = s.b().add_station("a", o);
    auto b = s.b().add_station("b", silent(5.0, 2, 1));
    REQUIRE(s.n().run_until(SimTime::from_seconds(0.2)).has_value());

    const auto air_a = air_of(s, a.tx);   // the data frame
    const auto air_b = air_of(s, b.tx);   // the ACK
    REQUIRE(air_a.size() == 1);
    REQUIRE(air_b.size() == 1);
    // 8408 bits at 11 Mbit/s behind a 192 us long preamble.
    CHECK(air_a[0].second.ps() - air_a[0].first.ps() == 956'363'636);
    // 112 bits at the 1 Mbit/s minimum mandatory rate behind the same preamble.
    CHECK(air_b[0].second.ps() - air_b[0].first.ps() == 304'000'000);

    // b is 5 m away, so every bit crosses in 16 667 ps.
    const std::int64_t prop = 16'667;  // W21: 5 m / 3.0e8; was 16 678 at the physical constant

    auto pair_of = [&s](ObjId mod, std::string_view name) {
        const auto* series = s.n().local_stat(mod, name);
        REQUIRE(series != nullptr);
        REQUIRE(series->size() == 2);
        return std::pair<process::Sample, process::Sample>{(*series)[0], (*series)[1]};
    };

    // Transmit: the value NOW, the zero at the end of the transmission. The value is the frame's
    // charged total, PLCP overhead included: 8408 + 192e-6 x 11e6 = 10 520 for the data frame and
    // 112 + 192 = 304 for the ACK. REWRITTEN 2026-12-24 for finding W41, which corrected what W2's
    // fix had said about the reference: these were 8408 and 112, the MAC frame alone.
    {
        const auto [first, second] = pair_of(a.mac, stat::kDataTrafficSentBits);
        CHECK(first.value == 10'520.0);
        CHECK(first.time == air_a[0].first);
        CHECK(second.value == 0.0);
        CHECK(second.time == air_a[0].second);
    }
    {
        const auto [first, second] = pair_of(a.mac, stat::kDataTrafficSentPackets);
        CHECK(first.value == 1.0);
        CHECK(first.time == air_a[0].first);
        CHECK(second.value == 0.0);
        CHECK(second.time == air_a[0].second);
    }
    {
        const auto [first, second] = pair_of(b.mac, stat::kControlTrafficSentBits);
        CHECK(first.value == 304.0);
        CHECK(first.time == air_b[0].first);
        CHECK(second.value == 0.0);
        CHECK(second.time == air_b[0].second);
    }

    // Receive: the value in the PAST, at the instant the frame's first bit arrived, and the zero
    // now. The written value is the frame's charged size, the same total the sender wrote.
    {
        const auto [first, second] = pair_of(b.mac, stat::kDataTrafficRcvdBits);
        CHECK(first.value == 10'520.0);     // charged bits include the preamble
        CHECK(first.time.ps() == air_a[0].first.ps() + prop);
        CHECK(second.value == 0.0);
        CHECK(second.time.ps() == air_a[0].second.ps() + prop);
    }
    {
        const auto [first, second] = pair_of(b.mac, stat::kDataTrafficRcvdPackets);
        CHECK(first.value == 1.0);
        CHECK(first.time.ps() == air_a[0].first.ps() + prop);
        CHECK(second.value == 0.0);
        CHECK(second.time.ps() == air_a[0].second.ps() + prop);
    }
    {
        const auto [first, second] = pair_of(a.mac, stat::kControlTrafficRcvdBits);
        CHECK(first.value == 304.0);        // finding W42: at the ACK's 1 Mbit/s, not 3344
        CHECK(first.time.ps() == air_b[0].first.ps() + prop);
        CHECK(second.value == 0.0);
        CHECK(second.time.ps() == air_b[0].second.ps() + prop);
    }
}

// ---- W7: the backoff that expires into a reception (VERIFIED, nothing shipped) ---------------

TEST_CASE("W7: a backoff expiring in the same picosecond as a reception transmits, and never has "
          "less than one slot left when it freezes",
          "[wireless][findings][W7]") {
    // Finding W7 records that the reference cancels a running backoff on a busy receiver only
    // `if (op_ev_valid (backoff_elapsed_evh) == OPC_TRUE && (backoff_slots > 0.0 ||
    // !RECEIVER_BUSY_HIGH))` (`wlan_mac.pr.m`, extracted `strings -n 1` line 7361), and that on a
    // zero remainder it sets `wlan_flags->forced_bk_end` (line 7383), which makes
    // BACKOFF_COMPLETED true despite the busy receiver (lines 715-716) and, when the resulting
    // transmission consumes it, also sets `rcvd_bad_packet` so the reception that began at that
    // instant is destroyed (lines 7204-7215). All of that is confirmed; this module has no such
    // flag and cancels unconditionally.
    //
    // The DIFFERENCE HAS NO OBSERVABLE HERE, and this test is the measurement. The reference's
    // own comment says what the flag is for - "these two events are happening at the exact same
    // time and their execution order should not change the overall behavior of the MAC" - and
    // this kernel's event order already resolves that tie the same way: a backoff-elapsed self
    // interrupt scheduled for T is always delivered before a receiver-busy statistic written at
    // T, so the station transmits and `freeze_backoff` is never reached with no slots left.
    //
    // RE-DERIVED 2026-12-23, when the kernel's order of one instant became the reference's
    // (finding K72). The argument used to rest on this kernel's own key. It now rests on the
    // reference's rule, the order of scheduling: the self interrupt for T was scheduled when the
    // backoff was armed, and the statistic is written AT T by the other station's transmission -
    // itself the work of that station's backoff interrupt for T. Whenever both backoffs were
    // armed before T, both interrupts are in the queue before either statistic exists, both run
    // first, and both stations transmit; a backoff armed AT T for T (no slots drawn) is the one
    // shape the argument does not cover, and the count below is what was measured, not a proof
    // that it cannot defer. The three counts below moved
    // with the order (35, 702 and 661 before): the order of one instant elsewhere in the run is
    // different and the run takes another path. They are this module's own measurements of a
    // scenario the reference cannot be given - it replaces the propagation stage - so there is
    // no reference figure they moved toward or away from; what the case establishes is that
    // every coincidence still has both stations transmitting.
    //
    // Two saturated stations with the propagation delay stage replaced by a zero-delay one, so
    // that every station sees a medium change in the very picosecond it happens and the
    // coincidence is reachable at all. At 5 m it is not: a crossing takes 16 667 ps and a slot is
    // 20 000 000 ps, so no whole number of slots can ever equal it. (Finding W21, 2026-12-21: the
    // crossing was 16 678 ps under the physical constant. Note that the UNROUNDED figure at the
    // reference velocity, 5 / 3.0e8 = 16 666.67 ps, divides 20 us exactly 1200 times, where
    // 16 678.2 does not divide it at all -- picosecond rounding is the only thing standing
    // between this scenario and commensurability.)
    Scenario s;
    const Stage base = stages::propdel();
    REQUIRE(s.s()
                .pipeline()
                .replace(StageId::PropDel,
                         [base](TransmissionData& td, const StageContext& c) {
                             base(td, c);
                             td.prop_delay = SimTime{};
                             td.end_prop_delay = SimTime{};
                         })
                .has_value());
    auto a = s.b().add_station("a", station(0.0, 1, 2));
    auto b = s.b().add_station("b", station(5.0, 2, 1));
    REQUIRE(s.n().run_until(SimTime::from_seconds(2.0)).has_value());

    const auto air_a = air_of(s, a.tx);
    const auto air_b = air_of(s, b.tx);
    REQUIRE(air_a.size() > 100);
    REQUIRE(air_b.size() > 100);
    std::set<std::int64_t> starts_a, starts_b;
    for (const auto& x : air_a) starts_a.insert(x.first.ps());
    for (const auto& x : air_b) starts_b.insert(x.first.ps());
    int simultaneous = 0;
    for (std::int64_t t : starts_a)
        if (starts_b.count(t) != 0) ++simultaneous;
    // Both stations draw from [0, 31] on a shared contention round, so they land on the same slot
    // about one round in thirty-two; measured, 27 times. In every one of them BOTH stations
    // transmitted - neither deferred to the other's reception, which is exactly what
    // `forced_bk_end` buys the reference.
    //
    // REWRITTEN 2026-12-24 for finding W40: these three counts were 36, 711 and 652 (35, 702 and
    // 661 before the lineage event order became the default, #326). A station
    // that acknowledged the other's frame inside its own contention window used to go on to
    // transmit without finishing that window, because answering clears `need_backoff_`; the
    // reference's deference sets `perform_cw` again while `cw_required` stands
    // (`wlan_mac.pr.c:6467-6470`), and so does ours now. With that one condition taken back out
    // of `c_perform_backoff` the counts return to 36, 711 and 652 (measured on the merge of the
    // case branch's 23328e8b, 2026-12-24, Debug ASan/UBSan GCC 15.2.0).
    //
    // REWRITTEN 2026-12-25 for findings W31 and W33: the counts were 27, 573 and 637. Every
    // deference that is not a response's now ends in a backoff, as the reference's does
    // (`wlan_mac.pr.c:6490-6498`), and a frozen backoff now survives the ACK this station sends
    // in the middle of it (`:7740`, never unset for a response). The run takes another path; b's
    // count happens to land where it was. With mac.cpp's two changes taken back out the counts
    // return to 27, 573 and 637 (sim/wlan-refmac-grid, 2026-12-25, Debug ASan/UBSan GCC 15.2.0).
    //
    // RE-PINNED 2026-12-31, a re-draw and not a change of behaviour: the counts were 35, 604 and
    // 637 while a process's random stream was keyed by its object id, and are 37, 616 and 623 now
    // that it is keyed by its name (sim/docs/rng.md, "A stream is keyed by a name"). Under 20
    // re-draws of the streams (GCC 15.2 Release at 962e0e2b) the first is 30 to 52 and the other
    // two 581 to 649; what the case is for -- both stations transmit in every shared slot, and
    // no freeze sees less than a slot -- does not depend on which.
    CHECK(simultaneous == 37);

    // And the freeze itself never sees a remainder below one whole slot, which is the structural
    // reason the flag cannot matter here: a backoff with nothing left has already fired.
    CHECK(s.mac_of(a)->backoff_freezes() == 616);
    CHECK(s.mac_of(b)->backoff_freezes() == 623);
}

// ---- W13: the control-frame rate and the OFDM PLCP --------------------------------------------

TEST_CASE("W13: the control rate is the highest mandatory rate at or below the data rate, and the "
          "OFDM PLCP carries SERVICE, Tail and Pad",
          "[wireless][findings][W13]") {
    // `wlan_mac.pr.m`, extracted `strings -n 1` lines 1146-1147 (11a) and 1173-1174 (11g):
    //
    //      for (i = 0; data_tx_rate < WLANC_11<n>_MANDATORY_DRATE_ARRAY [i]; i++);
    //      control_data_rate = WLANC_11<n>_MANDATORY_DRATE_ARRAY [i];
    //
    // "Pick the highest mandatory data rate that is equal to or lower than the data rate specified
    // for data transmissions". Line 1180 takes `WLANC_11b_MIN_MANDATORY_DRATE` for everything
    // else, so "lowest" is right for 802.11b and the two legacy PHYs ONLY.
    CHECK(control_frame_rate(PhyType::Ofdm11a, 54'000'000.0) == 24'000'000.0);
    CHECK(control_frame_rate(PhyType::Ofdm11a, 24'000'000.0) == 24'000'000.0);
    CHECK(control_frame_rate(PhyType::Ofdm11a, 18'000'000.0) == 12'000'000.0);
    CHECK(control_frame_rate(PhyType::Ofdm11a, 6'000'000.0) == 6'000'000.0);
    CHECK(control_frame_rate(PhyType::ErpOfdm11g, 54'000'000.0) == 24'000'000.0);
    CHECK(control_frame_rate(PhyType::ErpOfdm11g, 11'000'000.0) == 11'000'000.0);
    CHECK(control_frame_rate(PhyType::ErpOfdm11g, 5'500'000.0) == 5'500'000.0);
    CHECK(control_frame_rate(PhyType::ErpOfdm11g, 1'000'000.0) == 1'000'000.0);
    CHECK(control_frame_rate(PhyType::DsssLong, 11'000'000.0) == 1'000'000.0);
    CHECK(control_frame_rate(PhyType::DsssShort, 11'000'000.0) == 1'000'000.0);
    CHECK(control_frame_rate(PhyType::Fhss, 2'000'000.0) == 1'000'000.0);
    CHECK(control_frame_rate(PhyType::InfraRed, 2'000'000.0) == 1'000'000.0);

    // The OFDM PLCP, lines 2586-2618: N_dbps = rate * 4 / 1e6, the MPDU plus 22 SERVICE and Tail
    // bits rounded up to a whole number of symbols, and the overhead is the 20 us preamble plus
    // (22 + padding) at the frame's own rate.
    const PhyParams a = phy_params(PhyType::Ofdm11a, 54'000'000.0);
    // An ACK is 112 bits. At 24 Mbit/s: N_dbps = 96, 112 + 22 = 134, two symbols = 192, so the
    // padding is 58 bits and the overhead is 20 us + 80/24 Mbit/s = 23.333333 us.
    CHECK(plcp_overhead(a, kAckBits, 24'000'000.0, true).ps() == 20'000'000 + 3'333'333);
    // The whole ACK, preamble included: 20 us + (22 + 58 + 112)/24 Mbit/s = 20 + 8 = 28 us. Ours
    // sent it at 6 Mbit/s behind a flat 20 us preamble - 38.666667 us.
    CHECK(air_time(a, kAckBits, control_frame_rate(PhyType::Ofdm11a, 54'000'000.0), true).ps() ==
          28'000'000);
    // And an 802.11a station's lowest mandatory rate, which is what its EIFS is derived from and
    // what this finding does NOT move: 6 Mbit/s, N_dbps = 24, 134 rounded up to 144, padding 10,
    // so the ACK takes 20 us + (22 + 10 + 112)/6 Mbit/s = 20 + 24 = 44 us.
    CHECK(a.min_mandatory_rate_bps == 6'000'000.0);
    CHECK(air_time(a, kAckBits, a.min_mandatory_rate_bps, true).ps() == 44'000'000);
    CHECK(eifs(a).ps() == a.difs().ps() + a.sifs.ps() + 44'000'000);
}


// ---- W16: the receiver group is pruned by frequency overlap -----------------------------------

TEST_CASE("W16: a transmitter's receiver group holds only the receivers whose band overlaps its own",
          "[wireless][findings][W16]") {
    // `wlan_rxgroup_reduce` (`wireless_lan/wlan_support.ex.c:634-805`) runs after the channel
    // assignments are final and drops every receiver whose band does not overlap the
    // transmitter's, "which we can neither interfere nor communicate with, for simulation
    // efficiency purposes". The test is at `:728`:
    //
    //      if (tx_min_freq + tx_bandwidth > rx_min_freq && rx_min_freq + rx_bandwidth > tx_min_freq)
    //
    // Two BSSs, one on 802.11b channel 1 (2401-2423 MHz) and one on channel 11
    // (2451-2473 MHz): 2401 + 22 = 2423 is not > 2451, so the bands do not overlap and neither
    // BSS belongs in the other's group.
    Scenario s;
    StationOptions o1 = station(0.0, 1, 2);
    StationOptions o2 = silent(5.0, 2, 1);
    StationOptions o3 = station(1000.0, 3, 4);
    StationOptions o4 = silent(1005.0, 4, 3);
    o3.channel = 11;
    o4.channel = 11;
    auto a = s.b().add_station("a", o1);
    auto b = s.b().add_station("b", o2);
    auto c = s.b().add_station("c", o3);
    auto d = s.b().add_station("d", o4);
    REQUIRE(s.n().run_until(SimTime::from_seconds(0.5)).has_value());

    // Four receiver channels exist. Finding W18, 2026-12-21: `include_same_node` is OFF by
    // default now, as `wlan_rxgroup.ps.c:116-120` has it, so a transmitter's own node's receiver
    // is NOT a member. a's group is therefore b's receiver alone -- one of four, where this case
    // used to expect two. The parenthetical that stood here, "its own node's receiver is a member
    // either way", was the claim W18 corrected when the stage source was recovered; the figure W16
    // measured, four candidates before the frequency pruning and two after, becomes three and one.
    REQUIRE(s.s().all_receivers().size() == 4);
    const auto tx_a = s.s().find_radio(a.tx);
    const auto tx_c = s.s().find_radio(c.tx);
    REQUIRE(tx_a.has_value());
    REQUIRE(tx_c.has_value());
    const auto& group_a = s.s().receiver_group(*tx_a, SimTime{});
    const auto& group_c = s.s().receiver_group(*tx_c, SimTime{});
    CHECK(group_a.size() == 1);
    CHECK(group_c.size() == 1);
    const auto rx_a = s.s().find_radio(a.rx);
    const auto rx_b = s.s().find_radio(b.rx);
    const auto rx_c = s.s().find_radio(c.rx);
    const auto rx_d = s.s().find_radio(d.rx);
    REQUIRE(rx_a.has_value());
    REQUIRE(rx_b.has_value());
    REQUIRE(rx_c.has_value());
    REQUIRE(rx_d.has_value());
    auto holds = [](const std::vector<ChannelRef>& g, const ChannelRef& r) {
        return std::find(g.begin(), g.end(), r) != g.end();
    };
    CHECK_FALSE(holds(group_a, s.s().ref_of(*rx_a)));  // W18: its own receiver is excluded
    CHECK(holds(group_a, s.s().ref_of(*rx_b)));
    CHECK_FALSE(holds(group_a, s.s().ref_of(*rx_c)));
    CHECK_FALSE(holds(group_a, s.s().ref_of(*rx_d)));
    CHECK_FALSE(holds(group_c, s.s().ref_of(*rx_c)));  // W18: likewise
    CHECK(holds(group_c, s.s().ref_of(*rx_d)));
    CHECK_FALSE(holds(group_c, s.s().ref_of(*rx_a)));

    // And the frames still get through: pruning a receiver this transmitter could never reach
    // changes no reception, only how many candidates the medium evaluates per transmission.
    CHECK(s.sink_received(b) > 0);
    CHECK(s.sink_received(d) > 0);
}

// ---- W17: 802.11g's slot time outside an infrastructure BSS -----------------------------------

TEST_CASE("W17: an 802.11g MAC outside an infrastructure BSS uses the 20 us slot",
          "[wireless][findings][W17]") {
    // The reference's 11g init sets the SHORT slot (9 us) and CWmin 15 unconditionally
    // (`wlan_mac.pr.m`, `strings -n 1` lines 1105-1125), and then, once the network is known,
    // runs a second block that raises the slot time (lines 7809-7817):
    //
    //      if (bss_flag == OPC_FALSE || wlan_flags->non_erp_present == OPC_TRUE)
    //          wlan_slot_time_set (20E-06);
    //
    // The two disjuncts are independent. `bss_flag` is false exactly when no BSS identifier was
    // assigned, i.e. an independent (ad-hoc) BSS, so an ALL-ERP ad-hoc 11g network uses the long
    // slot with no non-ERP station anywhere in it - the reference's own comment at line 1106
    // names both cases, "an IBSS or ... a BSS that also has non-ERP STAs associated". This
    // module fixed the slot at 9 us for every 11g MAC.
    //
    // The observable is the deference a first frame waits, which is one DIFS (see the W14 test
    // above): DIFS = SIFS + 2 slots, and 11g's SIFS is 10 us, so an ad-hoc 11g station's deference
    // ends at 10 + 2 * 20 = 50 us and a BSS member's at 10 + 2 * 9 = 28 us. Since finding W31
    // (2026-12-25) the first frame also backs off, as the reference's does, and that backoff is
    // counted in the same slot: the first bit is at DIFS + slots * slot, which pins the slot twice.
    auto first_bit = [](std::int64_t bss, std::int64_t slot_ps) {
        Scenario s;
        StationOptions o = station(0.0, 1, 2, 54'000'000.0);
        o.phy = PhyType::ErpOfdm11g;
        o.bss_id = bss;
        o.start_time = 0.0;
        o.interarrival = "constant (0.01)";
        auto a = s.b().add_station("a", o);
        StationOptions p = silent(5.0, 2, 1);
        p.phy = PhyType::ErpOfdm11g;
        p.data_rate_bps = 54'000'000.0;
        p.bss_id = bss;
        (void)s.b().add_station("b", p);
        REQUIRE(s.n().run_until(SimTime::from_seconds(0.05)).has_value());
        const auto air = air_of(s, a.tx);
        REQUIRE(!air.empty());
        const auto& draws = s.mac_of(a)->drawn_backoffs();
        REQUIRE(!draws.empty());
        // What is left of the first bit's time once the backoff's slots are taken off.
        return air.front().first.ps() - static_cast<std::int64_t>(draws.front()) * slot_ps;
    };

    // Ad-hoc: no BSS identifier, so the long slot and a 50 us DIFS.
    CHECK(first_bit(kBssidNotUsed, 20'000'000) == 50'000'000);
    // An infrastructure BSS of ERP stations keeps the short slot and its 28 us DIFS, so the fix
    // moves nothing for an all-ERP BSS.
    CHECK(first_bit(7, 9'000'000) == 28'000'000);

    // `phy_params` itself still answers 9 us: that is the reference's INITIAL value, set before
    // the network is known, and the raise is the reference's own second step.
    CHECK(phy_params(PhyType::ErpOfdm11g, 54'000'000.0).slot_time.ps() == 9'000'000);
}

// ---- K11: FRM_END's and IDLE's transition conditions are mutually exclusive --------------------

TEST_CASE("K11: wlan_mac never has two true transition conditions at once",
          "[wireless][findings][K11]") {
    // The reference halts a simulation whose state has more than one true transition condition
    // ("Program Abort: multiple true transitions from state (<name>)"); our engine takes the first
    // in declaration order and counts the clash in `ambiguous_transitions`. Finding K11 measured
    // 353 373 clashes across ten shipped models, and `wlan_mac` was the worst of them: 143 048 in
    // FRM_END and 7 102 in IDLE. Both came from a condition that the reference's own condition set
    // excludes and ours did not:
    //
    //   FRM_END  the reference's FRM_END_TO_DEFER carries `expected_frame_type == WlanC_None`,
    //            the negation of its WAIT_FOR_FRAME, so a station that has just sent an RTS or a
    //            data frame AND has more queued takes the wait arc and only the wait arc. Ours
    //            tested `c_frame_to_transmit` alone, which is true at the same time.
    //   IDLE     the reference's two arcs are `READY_TO_TRANSMIT && immediate_xmt` (tr_295) and
    //            `READY_TO_TRANSMIT && !immediate_xmt` (tr_233). Ours tested
    //            `c_frame_to_transmit && c_medium_is_idle` and then `c_frame_to_transmit`.
    //
    // Neither fix changes which transition is taken -- in both states the narrower condition is
    // declared first and already won -- so this case asserts the clash count AND the traffic that
    // produced it, so that a later change cannot reach zero by never entering the states.
    Scenario s;
    StationOptions o = station(0.0, 1, 2);
    o.rts_threshold_octets = 100;  // every MSDU is RTS-protected, so FRM_END is reached expecting
    o.interarrival = "constant (0.002)";  // a CTS with the next MSDU already queued
    auto a = s.b().add_station("a", o);
    StationOptions back = station(5.0, 2, 1);
    back.interarrival = "constant (0.002)";
    back.rts_threshold_octets = 100;
    auto b = s.b().add_station("b", back);
    REQUIRE(s.n().run_until(SimTime::from_seconds(1.0)).has_value());

    WlanMac* ma = s.mac_of(a);
    WlanMac* mb = s.mac_of(b);
    REQUIRE(ma != nullptr);
    REQUIRE(mb != nullptr);
    // The states really are entered, and entered with the clashing input: an RTS-protected frame
    // leaves FRM_END expecting a CTS while the next MSDU is already in the buffer.
    CHECK(ma->rts_sent() > 10);
    CHECK(mb->rts_sent() > 10);
    CHECK(ma->frames_sent() > 10);

    CHECK(ma->engine().ambiguous_transitions() == 0);
    CHECK(mb->engine().ambiguous_transitions() == 0);
}

TEST_CASE("W20: a WLAN channel match ignores the data rate, as the reference's stage does",
          "[findings][w20]") {
    // `wlan_chanmatch.ps.c:29-57` reads the two frequencies and the two bandwidths and nothing
    // else. `dra_chanmatch.ps.c:55` -- the kernel default this module used to wrap -- also
    // compares the data rate, the spreading code and the modulation, and the WLAN model overrides
    // the stage precisely to drop those three. With the inherited test in place, two stations
    // configured at different data rates on the same channel marked every reception between them
    // `MatchStatus::Noise` and could not exchange one frame.
    Scenario s;
    StationOptions fast = station(0.0, 1, 2, 11'000'000.0);
    fast.interarrival = "constant (0.05)";
    StationOptions slow = station(5.0, 2, 1, 1'000'000.0);
    slow.interarrival = "constant (0.05)";
    auto a = s.b().add_station("a", fast);
    auto b = s.b().add_station("b", slow);
    REQUIRE(s.n().run_until(SimTime::from_seconds(1.0)).has_value());

    WlanMac* ma = s.mac_of(a);
    WlanMac* mb = s.mac_of(b);
    REQUIRE(ma != nullptr);
    REQUIRE(mb != nullptr);
    // Both directions carry traffic. With the data-rate comparison restored both counts are 0.
    CHECK(mb->msdus_delivered() >= 1);
    CHECK(ma->msdus_delivered() >= 1);
}

TEST_CASE("W18: a reception overlapping our own transmission is spoiled at the MAC, not at the PHY",
          "[findings][w18]") {
    // The reference never lets a station hear itself -- `wlan_rxgroup.ps.c:116-120`, "Station
    // should not hear its own transmission" -- so a reception that overlaps the station's own
    // transmission keeps its SNR, `wlan_ecc` leaves `Accept` set, and the only thing that discards
    // it is the MAC's own `rcvd_bad_packet` flag (`wlan_mac.pr.m:7247` and `:7291`, consumed at
    // `:4360`). Ours used to reach the same discard the opposite way: the self-transmission was
    // kept as a Noise reception whose power swamped the concurrent one, so the ecc stage cleared
    // `Accept` and the PHY handed up an erroneous frame.
    //
    // Two saturated stations in range of each other. Carrier sense keeps them apart most of the
    // time, but when both draw the same backoff slot they transmit together -- and then each one
    // is on the air when the other's frame arrives at it, which is exactly the overlap the flag
    // exists for and the only way a correct DCF station collides.
    Scenario s;
    StationOptions left = station(0.0, 1, 2);
    StationOptions right = station(5.0, 2, 1);
    left.interarrival = "constant (0.001)";
    right.interarrival = "constant (0.001)";
    auto a = s.b().add_station("a", left);
    auto b = s.b().add_station("b", right);
    REQUIRE(s.n().run_until(SimTime::from_seconds(1.0)).has_value());
    CHECK(s.n().errors().empty());

    WlanMac* ma = s.mac_of(a);
    WlanMac* mb = s.mac_of(b);
    REQUIRE(ma != nullptr);
    REQUIRE(mb != nullptr);

    // Neither station ever hears itself: no reception of its own transmission is begun, so the
    // self-receptions that used to be counted as rejected are gone entirely.
    CHECK(ma->frames_sent() > 10);
    CHECK(mb->frames_sent() > 10);

    // And the discard still happens, now through the flag: each station marks at most one
    // reception per transmission, which is the reference's own guard, so the count is bounded by
    // the frames it sent.
    CHECK(ma->self_overlap_discards() + mb->self_overlap_discards() > 0);
    CHECK(ma->self_overlap_discards() <= ma->frames_sent());
    CHECK(mb->self_overlap_discards() <= mb->frames_sent());
    // A spoiled reception still arms the EIFS, which is what the discard is for.
    CHECK(ma->eifs_arms() + mb->eifs_arms() > 0);
}

TEST_CASE("W18: a station still waits a DIFS after its OWN transmission, with nothing to hear",
          "[findings][w18]") {
    // The third part of W18, and the one with teeth. Carrier sense used to learn "we have stopped
    // transmitting" from the station's own transmission leaving its own receiver: the power fell,
    // `note_medium_state` saw the medium go idle and stamped `rcv_idle_time_`, and the DIFS before
    // the next contention ran from there. Excluding the self-transmission at rxgroup takes that
    // away, and for a UNICAST sender nothing shows, because the ACK that follows is itself a
    // reception whose end restamps the idle time (which is why the DCF curve does not move).
    //
    // A saturated BROADCAST sender is the case that exposes it: no ACK follows, no response
    // timeout fires, so without an explicit stamp at the end of our own transmission the station
    // measures its DIFS from whenever the medium last went quiet -- long ago -- and contends
    // again instantly. MEASURED, this build: with the stamp, 623 frames in 0.5 s and a minimum
    // inter-frame gap of exactly one DIFS, 50 000 000 ps, which is what `origin/main` at 99b87c4d
    // measured before any of W18; with the stamp alone reverted, 679 frames and a minimum gap of
    // ZERO -- back-to-back frames with no interframe space at all.
    Scenario s;
    StationOptions o = station(0.0, 1, kBroadcastAddr);
    o.interarrival = "constant (0.0002)";
    o.packet_size = "constant (800)";
    auto a = s.b().add_station("a", o);
    REQUIRE(s.n().run_until(SimTime::from_seconds(0.5)).has_value());
    const auto* sm = s.n().local_stat(a.tx, stat::kRadioTxBusy);
    REQUIRE(sm != nullptr);
    std::vector<std::pair<SimTime, SimTime>> air;
    SimTime up{};
    bool on = false;
    for (const auto& x : *sm) {
        if (x.value > 0.0 && !on) { up = x.time; on = true; }
        else if (x.value == 0.0 && on) { air.emplace_back(up, x.time); on = false; }
    }
    REQUIRE(air.size() > 20);
    std::int64_t min_gap = INT64_MAX;
    for (std::size_t i = 1; i < air.size(); ++i) {
        const std::int64_t gap = air[i].first.ps() - air[i - 1].second.ps();
        if (gap < min_gap) min_gap = gap;
    }
    INFO("frames " << air.size() << "  min inter-frame gap ps = " << min_gap);
    CHECK(min_gap >= 50'000'000);  // 802.11b DIFS = SIFS + 2 * slot = 10 + 40 us
}

TEST_CASE("W18 (11g): a spoiled ERP-OFDM reception rolls the idle time back by the signal extension",
          "[findings][w18][w18g]") {
    // `wlan_mac.pr.m:4285-4313`. An 11g frame above 5.5 Mbit/s and not at 11 Mbit/s carries a 6 us
    // signal extension at the end of its air time. If the receiving station could not decode the
    // frame -- and specifically if the ecc stage ACCEPTED it and only `rcvd_bad_packet` spoiled it,
    // which is the reference's own guard -- then that extension was never on the air, so the
    // receiver went idle 6 us before the frame reached the MAC. The reference stamps
    // `rcv_idle_time = current_time - WLANC_11g_SIGNAL_EXTENSION` instead of `current_time`.
    //
    // Two saturated 11g stations in range of each other at 54 Mbit/s: when both draw the same
    // backoff slot each is transmitting when the other's frame arrives, which sets the overlap
    // flag without the ecc stage rejecting anything -- exactly the case the rollback is for.
    Scenario s;
    StationOptions left = station(0.0, 1, 2, 54'000'000.0);
    StationOptions right = station(5.0, 2, 1, 54'000'000.0);
    left.phy = PhyType::ErpOfdm11g;
    right.phy = PhyType::ErpOfdm11g;
    left.interarrival = "constant (0.0005)";
    right.interarrival = "constant (0.0005)";
    auto a = s.b().add_station("a", left);
    auto b = s.b().add_station("b", right);
    REQUIRE(s.n().run_until(SimTime::from_seconds(1.0)).has_value());
    CHECK(s.n().errors().empty());

    WlanMac* ma = s.mac_of(a);
    WlanMac* mb = s.mac_of(b);
    REQUIRE(ma != nullptr);
    REQUIRE(mb != nullptr);
    // The overlap happens, as it must for this case to be testing anything.
    REQUIRE(ma->self_overlap_discards() + mb->self_overlap_discards() > 0);
    // And every one of those that the ecc stage had accepted rolled the idle time back. The
    // rollback count cannot exceed the overlap count, because the rollback is a strict subset:
    // it also requires the frame to have carried the extension and the ecc stage to have accepted.
    CHECK(ma->sigext_rollbacks() + mb->sigext_rollbacks() > 0);
    CHECK(ma->sigext_rollbacks() <= ma->self_overlap_discards());
    CHECK(mb->sigext_rollbacks() <= mb->self_overlap_discards());
}

TEST_CASE("W18 (11g): the rollback is confined to 11g, and to rates that carry the extension",
          "[findings][w18][w18g]") {
    // The same two stations on 802.11b DSSS cannot roll anything back: `signal_extension` is zero
    // for that PHY, so `carries_signal_extension` is false at every rate and the frame says so.
    Scenario s;
    StationOptions left = station(0.0, 1, 2);
    StationOptions right = station(5.0, 2, 1);
    left.interarrival = "constant (0.001)";
    right.interarrival = "constant (0.001)";
    auto a = s.b().add_station("a", left);
    auto b = s.b().add_station("b", right);
    REQUIRE(s.n().run_until(SimTime::from_seconds(1.0)).has_value());
    WlanMac* ma = s.mac_of(a);
    WlanMac* mb = s.mac_of(b);
    REQUIRE(ma != nullptr);
    REQUIRE(mb != nullptr);
    REQUIRE(ma->self_overlap_discards() + mb->self_overlap_discards() > 0);
    CHECK(ma->sigext_rollbacks() == 0);
    CHECK(mb->sigext_rollbacks() == 0);

    // And 11g at 11 Mbit/s is a DSSS rate the ERP station keeps, so it carries no extension
    // either -- the predicate, directly.
    const PhyParams g = phy_params(PhyType::ErpOfdm11g, 54'000'000.0);
    CHECK(carries_signal_extension(g, 54'000'000.0));
    CHECK(carries_signal_extension(g, 6'000'000.0));
    CHECK_FALSE(carries_signal_extension(g, 11'000'000.0));
    CHECK_FALSE(carries_signal_extension(g, 5'500'000.0));
    CHECK_FALSE(carries_signal_extension(phy_params(PhyType::DsssLong, 11'000'000.0), 11'000'000.0));
}
