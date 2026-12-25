// The PHY constant table, the derived interframe spaces, the channel plan, and the air-time
// arithmetic that charges a frame.
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "netlab/netmodel/pipeline.hpp"
#include "netlab/wireless/frames.hpp"
#include "netlab/wireless/pipeline.hpp"

using Catch::Approx;
using namespace netlab;
using namespace netlab::wireless;

TEST_CASE("the measured PHY constants are what the table holds", "[wireless][phy]") {
    // MEASURED (fact 5), per technology, from the reference's MAC process model.
    const PhyParams fh = phy_params(PhyType::Fhss);
    CHECK(fh.slot_time.ps() == 50'000'000);
    CHECK(fh.sifs.ps() == 28'000'000);
    CHECK(fh.cw_min == 15);
    CHECK(fh.cw_max == 1023);
    CHECK(fh.plcp_data.ps() == 128'000'000);

    const PhyParams ds = phy_params(PhyType::DsssLong);
    CHECK(ds.slot_time.ps() == 20'000'000);
    CHECK(ds.sifs.ps() == 10'000'000);
    CHECK(ds.cw_min == 31);
    CHECK(ds.cw_max == 1023);
    CHECK(ds.plcp_data.ps() == 192'000'000);
    CHECK(ds.min_mandatory_rate_bps == 1'000'000.0);

    const PhyParams ir = phy_params(PhyType::InfraRed, 1'000'000.0);
    CHECK(ir.slot_time.ps() == 8'000'000);
    CHECK(ir.sifs.ps() == 10'000'000);
    CHECK(ir.cw_min == 63);
    CHECK(ir.plcp_data.ps() == 57'000'000);
    // The infra-red PLCP depends on the data rate: 57 us at 1 Mbit/s, 45 us at 2.
    CHECK(phy_params(PhyType::InfraRed, 2'000'000.0).plcp_data.ps() == 45'000'000);

    const PhyParams a = phy_params(PhyType::Ofdm11a);
    CHECK(a.slot_time.ps() == 9'000'000);
    CHECK(a.sifs.ps() == 16'000'000);
    CHECK(a.cw_min == 15);
    CHECK(a.plcp_data.ps() == 20'000'000);
    CHECK(a.min_mandatory_rate_bps == 6'000'000.0);

    const PhyParams g = phy_params(PhyType::ErpOfdm11g);
    CHECK(g.slot_time.ps() == 9'000'000);
    CHECK(g.sifs.ps() == 10'000'000);
    CHECK(g.cw_min == 15);
    CHECK(g.signal_extension.ps() == 6'000'000);

    CHECK(to_string(PhyType::DsssLong) == "dsss-long");
    CHECK(to_string(PhyType::ErpOfdm11g) == "erp-ofdm-11g");

    // `WlanBuilder` writes the PHY attribute with `to_string` and the MAC reads it back with
    // `phy_from_string`, whose unknown-name answer is 802.11b. Three of the six names did not
    // round-trip, so every 802.11a and 802.11g station the builder produced was an 802.11b
    // station; nothing noticed, because 11b is also the default. The round trip is the contract.
    for (const PhyType p : {PhyType::Fhss, PhyType::DsssLong, PhyType::DsssShort,
                            PhyType::InfraRed, PhyType::Ofdm11a, PhyType::ErpOfdm11g})
        CHECK(phy_from_string(to_string(p)) == p);
    // The reference's own attribute spellings still parse.
    CHECK(phy_from_string("Direct Sequence") == PhyType::DsssLong);
    CHECK(phy_from_string("Extended Rate PHY (802.11g)") == PhyType::ErpOfdm11g);
    CHECK(phy_from_string("OFDM (802.11a)") == PhyType::Ofdm11a);
}

TEST_CASE("DIFS, PIFS and EIFS are derived, not stored", "[wireless][phy]") {
    // MEASURED (fact 18): DIFS = SIFS + 2 slots, PIFS = SIFS + 1 slot,
    // EIFS = DIFS + SIFS + TXTIME(ACK at the lowest mandatory rate).
    const PhyParams ds = phy_params(PhyType::DsssLong);
    CHECK(ds.difs().ps() == 50'000'000);   // 10 + 2 * 20 = 50 us
    CHECK(ds.pifs().ps() == 30'000'000);   // 10 + 20 = 30 us
    // The ACK is 112 bits at 1 Mbit/s behind a 192 us preamble: 304 us. EIFS = 50 + 10 + 304.
    CHECK(eifs(ds).ps() == 364'000'000);

    const PhyParams fh = phy_params(PhyType::Fhss);
    CHECK(fh.difs().ps() == 128'000'000);  // 28 + 2 * 50 = 128 us
    const PhyParams a = phy_params(PhyType::Ofdm11a);
    CHECK(a.difs().ps() == 34'000'000);    // 16 + 2 * 9 = 34 us
}

TEST_CASE("the measured frame sizes and the 802.11b channel plan", "[wireless][phy]") {
    // MEASURED (fact 8).
    CHECK(kAckBits == 112);
    CHECK(kCtsBits == 112);
    CHECK(kRtsBits == 160);
    CHECK(kMpduHeaderBits == 224);
    CHECK(kMaxMsduBits == 18432);
    CHECK(kPlcpOverheadBits == 57);
    // The format's declared widths sum to the measured header size.
    CHECK(kDataHeaderBits == 224);

    // MEASURED (fact 19): 22 MHz wide, 5 MHz apart, channel 1 at 2401 MHz, 11 channels, and
    // channel 11 therefore ending at 2473 MHz.
    CHECK(dsss_channel_min_freq_hz(1) == 2'401'000'000.0);
    CHECK(dsss_channel_min_freq_hz(6) == 2'426'000'000.0);
    CHECK(dsss_channel_min_freq_hz(11) == 2'451'000'000.0);
    CHECK(dsss_channel_min_freq_hz(11) + kDsssChannelBandwidthHz == kDsssLastChannelMaxFreqHz);
    CHECK(dsss_channel_min_freq_hz(0) == 0.0);
    CHECK(dsss_channel_min_freq_hz(12) == 0.0);
    // MEASURED (fact 19): ceil(22 / 5) = 5, which is why 1, 6 and 11 are the non-overlapping set.
    CHECK(channels_for_no_overlap(phy_params(PhyType::DsssLong)) == 5);
    CHECK(channels_for_no_overlap(phy_params(PhyType::Ofdm11a)) == 1);
}

TEST_CASE("air time is the PLCP preamble plus the bits at the frame's own rate",
          "[wireless][phy]") {
    const PhyParams ds = phy_params(PhyType::DsssLong);
    // A 1024-bit payload in a 224-bit header at 1 Mbit/s behind a 192 us preamble:
    // 192 + 1248 = 1440 us.
    CHECK(air_time(ds, kDataHeaderBits + 1024, 1'000'000.0, false).ps() == 1'440'000'000);
    // The same frame at 11 Mbit/s: 192 + 1248/11 us = 305.454545... us.
    CHECK(air_time(ds, kDataHeaderBits + 1024, 11'000'000.0, false).ps() == 305'454'545);
    // An ACK at 1 Mbit/s: 192 + 112 = 304 us.
    CHECK(air_time(ds, kAckBits, 1'000'000.0, true).ps() == 304'000'000);
    // An RTS at 1 Mbit/s: 192 + 160 = 352 us.
    CHECK(air_time(ds, kRtsBits, 1'000'000.0, true).ps() == 352'000'000);

    // 802.11g adds its 6 us signal extension above 5.5 Mbit/s but NOT at 11 Mbit/s, which is a
    // DSSS rate an ERP station keeps. MEASURED (fact 20).
    //
    // REWRITTEN for finding W13: until that finding closed, these three assertions required a
    // FLAT 20 us OFDM preamble at every 802.11g rate, which is the defect the finding describes.
    // The reference computes the preamble per frame (`wlan_non_11b_plcp_overhead_compute`), so a
    // DSSS rate on an ERP PHY gets a DSSS preamble and an OFDM rate gets 20 us plus the SERVICE,
    // Tail and Pad bits at the frame's own rate.
    const PhyParams g = phy_params(PhyType::ErpOfdm11g);
    const SimTime at54 = air_time(g, 1000, 54'000'000.0, false);
    const SimTime at11 = air_time(g, 1000, 11'000'000.0, false);
    const SimTime at2 = air_time(g, 1000, 2'000'000.0, false);
    // 54 Mbit/s is an OFDM rate: N_dbps = 54 * 4 = 216, the 1000-bit frame plus 22 SERVICE and
    // Tail bits is 1022, rounded up to 5 symbols = 1080, so the padding is 58 bits. The preamble
    // is 20 us + (22 + 58)/54 Mbit/s and the frame itself 1000/54 Mbit/s, which together are
    // 1080/54 Mbit/s = exactly 20 us, plus the 6 us signal extension: 46 us on the nose.
    CHECK(at54.ps() == 46'000'000);
    // 11 and 2 Mbit/s are DSSS rates an ERP station keeps, so they take the SHORT DSSS preamble
    // (96 us - neither is 1 Mbit/s and `non_erp_present` is false) and no signal extension.
    CHECK(at11.ps() == 96'000'000 + 90'909'091);
    CHECK(at2.ps() == 96'000'000 + 500'000'000);

    // The short preamble halves the data preamble but keeps the long one for control frames, so
    // a long-preamble peer can still decode them.
    const PhyParams dss = phy_params(PhyType::DsssShort);
    CHECK(dss.plcp_data.ps() == 96'000'000);
    CHECK(dss.plcp_control.ps() == 192'000'000);
    CHECK(air_time(dss, kAckBits, 1'000'000.0, true).ps() == 304'000'000);
    CHECK(air_time(dss, 1024, 1'000'000.0, false).ps() == 96'000'000 + 1'024'000'000);

    CHECK(air_time(ds, 1000, 0.0, false).ps() == 0);
}

TEST_CASE("the charged size reproduces the reference's PLCP-as-bits trick", "[wireless][phy]") {
    // MEASURED (fact 10): the reference's data format documents a bulk size of
    // 11 * 192 - 57 = 2055 bits for a long-preamble DSSS frame at 11 Mbit/s, i.e. the preamble
    // charged as bits at the frame's rate. bits_for_air_time is the same arithmetic.
    CHECK(bits_for_air_time(SimTime::from_us(192), 11'000'000.0) == 2112);
    CHECK(2112 - static_cast<std::int64_t>(kPlcpOverheadBits) == 2055);
    // And at 1 Mbit/s, 57 bits is exactly the 57 us infra-red preamble.
    CHECK(bits_for_air_time(SimTime::from_us(57), 1'000'000.0) == 57);
    CHECK(bits_for_air_time(SimTime{}, 1'000'000.0) == 0);
    CHECK(bits_for_air_time(SimTime::from_us(100), 0.0) == 0);

    packet::FormatRegistry reg;
    register_formats(reg);
    REQUIRE(reg.find(fmt_name::kWlanMac) != nullptr);
    REQUIRE(reg.find(fmt_name::kWlanControl) != nullptr);
    REQUIRE(reg.find(ici_name::kWlanMacRequest) != nullptr);
    REQUIRE(reg.find(ici_name::kWlanMacInd) != nullptr);
    REQUIRE(reg.find(ici_name::kEthMacInd) != nullptr);
    // The wlan_mac header fields declare the measured 224 bits: 57 of PLCP on top.
    const auto fixed = reg.find(fmt_name::kWlanControl)->fixed_bits();
    REQUIRE(fixed.has_value());
    CHECK(*fixed == 57 + 6 + 1 + 16 + 48 + 48 + 32);

    const PhyParams ds = phy_params(PhyType::DsssLong);
    packet::PacketIdGenerator ids(1);

    // A data frame at 11 Mbit/s on an 11 Mbit/s channel: 2112 preamble-equivalent bits plus the
    // 224-bit header plus the 1024-bit body = 3360 bits, which at 11 Mbit/s is its air time.
    {
        packet::Packet body = packet::Packet::abstract(ids, SimTime{}, 1024);
        packet::Packet pk = packet::Packet::create(ids, SimTime{}, reg.find(fmt_name::kWlanMac));
        // The body travels in the `Frame Body` packet field, which the charged size replaces, so
        // the whole frame is charged at once and `payload_bits` is 0 (see wireless.md 5.3).
        (void)pk.set_packet(fd::kFrameBody, body);
        charge_air_time(pk, ds, kDataHeaderBits + 1024, 11'000'000.0, false);
        CHECK(pk.size_bits() == 3360);
        CHECK(pk.get_uint(fd::kAirBits).value() == 3360);
        CHECK(netmodel::stages::transmission_delay(pk.size_bits(), 11'000'000.0).ps() ==
              air_time(ds, kDataHeaderBits + 1024, 11'000'000.0, false).ps());
    }

    // An ACK goes out at the lowest mandatory rate (1 Mbit/s) on that same 11 Mbit/s channel. Its
    // air time is 304 us, and it is charged at ITS OWN rate: 112 + 192 = 304 bits, the reference's
    // total (`wlan_mac.pr.c:3383-3384`), which the txdel stage divides by the 1 Mbit/s the frame
    // carries. REWRITTEN 2026-12-24 for findings W41 and W42: this asserted 3344 bits, the air
    // time at the CHANNEL's rate, and called it a case the reference's trick did not cover. The
    // capture showed the reference's packet is 304 bits and its statistics say so.
    {
        packet::Packet ack = packet::Packet::create(ids, SimTime{}, reg.find(fmt_name::kWlanControl));
        CHECK(charge_air_time(ack, ds, kAckBits, 1'000'000.0, true) == 304);
        CHECK(ack.size_bits() == 304);
        CHECK(ack.get_uint(cfd::kAirBits).value() == 304);
        CHECK(ack.get_uint(cfd::kTxDataRate).value() == 1'000'000);
        CHECK(netmodel::stages::transmission_delay(304, 1'000'000.0).ps() == 304'000'000);
        // And the wireless txdel stage reads that rate off the frame, not the channel's.
        netmodel::TxChannelAttrs tx;
        tx.data_rate_bps = 11'000'000.0;
        netmodel::TransmissionData td;
        td.tx_attrs = &tx;
        td.size_bits = ack.size_bits();
        netmodel::StageContext c;
        c.packet = &ack;
        stages::txdel()(td, c);
        CHECK(td.tx_delay.ps() == 304'000'000);
    }

    // At 1 Mbit/s everything is 1 bit per microsecond, so the charged size is the air time in us.
    {
        packet::Packet pk = packet::Packet::create(ids, SimTime{}, reg.find(fmt_name::kWlanMac));
        charge_air_time(pk, ds, kDataHeaderBits + 1024, 1'000'000.0, false);
        CHECK(pk.size_bits() == 1440);
    }
}

TEST_CASE("frame types carry the measured codes", "[wireless][phy]") {
    // MEASURED (fact 9).
    CHECK(static_cast<int>(FrameType::Beacon) == 0x08);
    CHECK(static_cast<int>(FrameType::Action) == 0x0D);
    CHECK(static_cast<int>(FrameType::Rts) == 0x1B);
    CHECK(static_cast<int>(FrameType::Cts) == 0x1C);
    CHECK(static_cast<int>(FrameType::Ack) == 0x1D);
    CHECK(static_cast<int>(FrameType::Data) == 0x20);
    CHECK(static_cast<int>(FrameType::None) == 0xFF);
    CHECK(is_control(FrameType::Rts));
    CHECK(is_control(FrameType::Ack));
    CHECK_FALSE(is_control(FrameType::Data));
    CHECK(is_management(FrameType::Beacon));
    CHECK_FALSE(is_management(FrameType::Ack));
}

TEST_CASE("the statistic names are the reference's, capitalisation included", "[wireless][phy]") {
    // MEASURED (fact 21): the local statistics are registered under "Wireless Lan." and the
    // seven global ones under "Wireless LAN.". The difference is real and the validation
    // harness compares on the name, so it is pinned here.
    CHECK(stat::kThroughput == "Wireless Lan.Throughput (bits/sec)");
    CHECK(stat::kDelay == "Wireless Lan.Delay (sec)");
    CHECK(stat::kMediaAccessDelay == "Wireless Lan.Media Access Delay (sec)");
    CHECK(stat::kRetransmissionAttempts == "Wireless Lan.Retransmission Attempts (packets)");
    CHECK(stat::kBackoffSlots == "Wireless Lan.Backoff Slots (slots)");
    CHECK(stat::kLoadBits == "Wireless Lan.Load (bits/sec)");
    CHECK(stat::kDroppedRetryBits == "Wireless Lan.Data Dropped (Retry Threshold Exceeded) (bits/sec)");
    CHECK(stat::kDroppedOverflowBits == "Wireless Lan.Data Dropped (Buffer Overflow) (bits/sec)");
    CHECK(stat::kGlobalThroughput == "Wireless LAN.Throughput (bits/sec)");
    CHECK(stat::kGlobalDelay == "Wireless LAN.Delay (sec)");
    CHECK(stat::kGlobalLoad == "Wireless LAN.Load (bits/sec)");
    CHECK(stat::kGlobalMediaAccessDelay == "Wireless LAN.Media Access Delay (sec)");
    CHECK(stat::kGlobalRetransmissionAttempts == "Wireless LAN.Retransmission Attempts (packets)");
    // MEASURED (fact 22): the attribute spellings, "Rts Threshold" among them.
    CHECK(attr::kRtsThreshold == "Rts Threshold");
    CHECK(attr::kFragThreshold == "Fragmentation Threshold");
    CHECK(attr::kRxPowerThreshold == "Packet Reception-Power Threshold");
    CHECK(attr::kParameters == "Wireless LAN Parameters");
    CHECK(attr::kAccessPointFunctionality == "Access Point Functionality");
}
