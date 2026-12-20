// FEC names, traffic trunks and the EXP/PHB maps (spec-mpls.md sections 5 and 21.2).
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "netlab/mpls/exp_phb.hpp"
#include "netlab/mpls/fec.hpp"

using namespace netlab;
using namespace netlab::mpls;

namespace {
AddressRange range(std::uint8_t a, std::uint8_t b, std::uint8_t c, std::uint8_t d) {
    return AddressRange{netaddr::Ipv4Address{a, b, c, d}, 32};
}
}  // namespace

// Acceptance test 4.
TEST_CASE("acceptance 4: the FEC name is the seven-tuple with the addresses as unsigned decimals") {
    const std::string name = fec_compute(-1, 6, range(10, 0, 0, 1), range(10, 0, 1, 1), -1, 80, 2);
    CHECK(name == "-1#6#167772161#167772417#-1#80#2");
}

// Acceptance test 5.
TEST_CASE("acceptance 5: a null address range formats as the literal 0") {
    const std::string name = fec_compute(-1, 6, std::nullopt, std::nullopt, -1, 80, 2);
    CHECK(name == "-1#6#0#0#-1#80#2");
}

TEST_CASE("fec_info_create derives the name once and stores it as the key") {
    const FecInfo f = fec_info_create(0, 17, range(192, 168, 1, 1), range(192, 168, 2, 1), 1234, 53, 0);
    CHECK(f.fec_name == "0#17#3232235777#3232236033#1234#53#0");
    CHECK(fec_compute(f) == f.fec_name);
}

TEST_CASE("only the base address of a configured range reaches the name") {
    AddressRange wide{netaddr::Ipv4Address{10, 1, 0, 0}, 16};
    AddressRange exact{netaddr::Ipv4Address{10, 1, 0, 0}, 32};
    CHECK(fec_compute(-1, -1, wide, std::nullopt, -1, -1, -1) ==
          fec_compute(-1, -1, exact, std::nullopt, -1, -1, -1));
}

TEST_CASE("topology LDP names a FEC after the route destination") {
    CHECK(fec_from_ip_dest(netaddr::Ipv4Address{10, 0, 5, 0}) == "10.0.5.0");
    // The two producers live in one FTN, so their key spaces must not collide.
    CHECK(fec_from_ip_dest(netaddr::Ipv4Address{10, 0, 5, 0}) !=
          fec_compute(-1, -1, std::nullopt, std::nullopt, -1, -1, -1));
}

TEST_CASE("the traffic-trunk defaults are the model's") {
    CHECK(MplsC_Default_Traffic_Class == 184);
    CHECK(MplsC_Default_MBR == 32000.0);
    CHECK(MplsC_Default_ABR == 32000.0);
    CHECK(MplsC_Default_MBS == 32000.0);
    const TrafficTrunk t;
    CHECK(t.traffic_class == 184);
    CHECK(t.profile.avg_bit_rate == 32000.0);
    CHECK(t.policy.action == TcAction::MplsC_TC_Action_Transmit);
    CHECK(t.policy.remark_value == MplsC_Default_Remark_Value);
}

// Rewritten for finding M14(a). All three of the bucket tests below used to open by activating a
// trunk and asserting both buckets FULL, which is the defect: the reference's
// `mpls_support_traffic_trunk_activate` writes nothing but the trunk pointer, so the allocator's
// zeroes are what the instance starts with. They now assert the empty start and derive their
// conforming cases from the fill that an empty bucket needs.
TEST_CASE("an activated trunk starts with both buckets empty and no update time", "[fec][m14]") {
    TrafficTrunk t = traffic_trunk_info_create("t", 46, 10000.0, 1000.0, 2000.0,
                                               TcAction::MplsC_TC_Action_Discard);
    t.profile.peak_burst_size = 3000.0;
    // Activated at 5 s, which the reference does not record at all.
    TrunkInstance inst = traffic_trunk_activate(t, SimTime::from_seconds(5.0));
    CHECK(inst.bucket_size == 0.0);
    CHECK(inst.peak_bucket_size == 0.0);
    CHECK(inst.last_update_time == SimTime{});
    CHECK(inst.last_packet_time == SimTime{});

    // So the first packet's allowance is measured from the start of the run, not from the
    // activation instant: at 6 s the committed bucket holds min(1000 * 6, 2000) = 2000 bits and
    // not the one second's worth of 1000 that an activation-stamped instance would hold.
    REQUIRE(traffic_conformance_check(inst, 2000, SimTime::from_seconds(6.0)) ==
            TcAction::MplsC_TC_Action_Transmit);
    CHECK(inst.bucket_size == 0.0);
}

TEST_CASE("the dual token bucket needs room in both buckets") {
    // Committed 1000 bit/s with a 2000-bit burst, peak 10000 bit/s with a 3000-bit burst.
    TrafficTrunk t = traffic_trunk_info_create("t", 46, 10000.0, 1000.0, 2000.0,
                                               TcAction::MplsC_TC_Action_Discard);
    t.profile.peak_burst_size = 3000.0;
    TrunkInstance inst = traffic_trunk_activate(t, SimTime{});
    // Empty at activation, so a packet offered immediately is non-conforming and takes the
    // trunk's out-of-profile action (finding M14(a)).
    CHECK(inst.bucket_size == 0.0);
    CHECK(inst.peak_bucket_size == 0.0);
    CHECK(traffic_conformance_check(inst, 1500, SimTime{}) == TcAction::MplsC_TC_Action_Discard);

    // By 2 s the committed bucket is capped at its 2000-bit burst and the peak one at its 3000.
    // 1500 bits fit in both.
    CHECK(traffic_conformance_check(inst, 1500, SimTime::from_seconds(2.0)) ==
          TcAction::MplsC_TC_Action_Transmit);
    CHECK(inst.bucket_size == 500.0);
    CHECK(inst.peak_bucket_size == 1500.0);

    // The next 1500 bits at the same instant fit the peak bucket but not the committed one: the
    // verdict is the conjunction, so the packet is non-conforming and consumes nothing from either.
    CHECK(traffic_conformance_check(inst, 1500, SimTime::from_seconds(2.0)) ==
          TcAction::MplsC_TC_Action_Discard);
    CHECK(inst.bucket_size == 500.0);
    CHECK(inst.peak_bucket_size == 1500.0);
}

TEST_CASE("last_update_time advances on every packet, last_packet_time only on a conforming one") {
    TrafficTrunk t = traffic_trunk_info_create("t", 46, 10000.0, 1000.0, 2000.0,
                                               TcAction::MplsC_TC_Action_Discard);
    t.profile.peak_burst_size = 3000.0;
    TrunkInstance inst = traffic_trunk_activate(t, SimTime{});
    // 2 s of fill is 2000 committed (capped) and 3000 peak (capped), so exactly 2000 bits fit.
    REQUIRE(traffic_conformance_check(inst, 2000, SimTime::from_seconds(2.0)) ==
            TcAction::MplsC_TC_Action_Transmit);
    CHECK(inst.last_packet_time == SimTime::from_seconds(2.0));
    CHECK(inst.last_update_time == SimTime::from_seconds(2.0));
    // Half a second later the committed bucket holds 500 bits, so 2000 does not fit.
    REQUIRE(traffic_conformance_check(inst, 2000, SimTime::from_seconds(2.5)) ==
            TcAction::MplsC_TC_Action_Discard);
    CHECK(inst.last_update_time == SimTime::from_seconds(2.5));
    CHECK(inst.last_packet_time == SimTime::from_seconds(2.0));  // unchanged
}

TEST_CASE("the committed bucket fills at the average rate and is capped by the burst size") {
    TrafficTrunk t = traffic_trunk_info_create("t", 46, 10000.0, 1000.0, 2000.0,
                                               TcAction::MplsC_TC_Action_Transmit);
    t.profile.peak_burst_size = 100000.0;
    TrunkInstance inst = traffic_trunk_activate(t, SimTime{});
    // Two seconds of fill caps the committed bucket at its 2000-bit burst.
    REQUIRE(traffic_conformance_check(inst, 2000, SimTime::from_seconds(2.0)) ==
            TcAction::MplsC_TC_Action_Transmit);
    CHECK(inst.bucket_size == 0.0);
    // After one more second the committed bucket holds 1000 bits.
    REQUIRE(traffic_conformance_check(inst, 1000, SimTime::from_seconds(3.0)) ==
            TcAction::MplsC_TC_Action_Transmit);
    CHECK(inst.bucket_size == 0.0);
    // After ten more seconds it is capped at the burst size, not 10000 bits.
    REQUIRE(traffic_conformance_check(inst, 1, SimTime::from_seconds(13.0)) ==
            TcAction::MplsC_TC_Action_Transmit);
    CHECK(inst.bucket_size == 1999.0);
}

TEST_CASE("a remark only applies to Transmit_Remarked with a non-sentinel value") {
    TrafficTrunk t = traffic_trunk_info_create("t", 46, 10.0, 10.0, 10.0,
                                               TcAction::MplsC_TC_Action_Transmit_Remarked, 7);
    TrunkInstance inst = traffic_trunk_activate(t, SimTime{});
    CHECK(traffic_conformance_check(inst, 1000, SimTime{}) == TcAction::MplsC_TC_Action_Transmit_Remarked);
    CHECK(inst.pkt_traffic_class == 7);

    TrafficTrunk d = traffic_trunk_info_create("d", 46, 10.0, 10.0, 10.0,
                                               TcAction::MplsC_TC_Action_Transmit_Remarked,
                                               MplsC_Default_Remark_Value);
    TrunkInstance di = traffic_trunk_activate(d, SimTime{});
    CHECK(traffic_conformance_check(di, 1000, SimTime{}) == TcAction::MplsC_TC_Action_Transmit_Remarked);
    CHECK(di.pkt_traffic_class == 46);  // the trunk's own class, and the action is still returned

    TrafficTrunk s = traffic_trunk_info_create("s", 46, 10.0, 10.0, 10.0, TcAction::MplsC_TC_Action_Shape, 7);
    TrunkInstance si = traffic_trunk_activate(s, SimTime{});
    CHECK(traffic_conformance_check(si, 1000, SimTime{}) == TcAction::MplsC_TC_Action_Shape);
    CHECK(si.pkt_traffic_class == 46);  // the remark value is ignored for every other action
}

TEST_CASE("the standard EXP/PHB map is a scheduling class with drop precedence 0") {
    for (std::int32_t exp = 0; exp < 8; ++exp) {
        const std::int32_t phb = std_phb_from_exp_table_get(exp);
        CHECK(phb_to_psc_convert(phb) == exp);
        CHECK(phb_to_drop_precedence_convert(phb) == 0);
        CHECK(std_exp_from_phb_get(phb) == exp);
    }
}

TEST_CASE("an empty configured map falls back on the standard tables") {
    const ExpPhbMap m;
    CHECK(m.standard());
    CHECK(m.phb_from_exp(5) == std_phb_from_exp_table_get(5));
    CHECK(m.exp_from_phb(std_phb_from_exp_table_get(5)) == 5);
}

TEST_CASE("a configured map wins over the standard table for the rows it holds") {
    const ExpPhbMap m{{{phb_from_psc_and_drop_class(4, 1), 6}, {phb_from_psc_and_drop_class(2, 0), 1}}};
    CHECK_FALSE(m.standard());
    CHECK(m.exp_from_phb(phb_from_psc_and_drop_class(4, 1)) == 6);
    CHECK(m.phb_from_exp(6) == phb_from_psc_and_drop_class(4, 1));
    CHECK(m.exp_from_phb(phb_from_psc_and_drop_class(2, 0)) == 1);
    // A PHB a CONFIGURED map does not hold answers EXP 0: the map is the whole of the node's
    // promise, so no value is derived from the standard projection behind its back, or the next
    // hop would recover a class the map never promised (spec 21.2).
    CHECK(m.exp_from_phb(phb_from_psc_and_drop_class(7, 0)) == 0);
    // Likewise an EXP value the map does not hold.
    CHECK(m.phb_from_exp(3) == 0);
    // Anything outside the three-bit EXP range is AF11, decided before the map is consulted.
    CHECK(m.phb_from_exp(8) == kPhbAf11);
    CHECK(ExpPhbMap{}.phb_from_exp(8) == kPhbAf11);
    // An empty map IS "standard mappings", so it still answers from the standard tables.
    CHECK(ExpPhbMap{}.exp_from_phb(phb_from_psc_and_drop_class(7, 0)) == 7);
}

// Finding M31. The three PHB helpers are the reference's six-bit DSCP arithmetic, not our own
// byte packing, and `std_exp_from_phb_get` is a scan of the eight-slot standard table rather than
// a mask. Without the fix every number below reads the old packing: 32 reads 1, 48 reads 257, the
// two AF11 projections read 40 and 0, 64 reads 2 and the reverse lookup of 64 reads 0.
TEST_CASE("the PHB encoding is the reference's six-bit DSCP", "[phb][m31]") {
    // PSC in bits 5-7.
    CHECK(phb_from_psc_and_drop_class(1, 0) == 32);
    CHECK(phb_from_psc_and_drop_class(5, 0) == 160);
    // `create` shifts the drop class by four, which is the reference's own off-by-one against
    // its drop-precedence projection; the value is what we are faithful to, so 48, not 40.
    CHECK(phb_from_psc_and_drop_class(1, 1) == 48);
    CHECK(phb_to_drop_precedence_convert(phb_from_psc_and_drop_class(1, 1)) == 2);
    // AF11 = 40 is consistent with both projections and unreachable from `create`.
    CHECK(phb_to_psc_convert(kPhbAf11) == 1);
    CHECK(phb_to_drop_precedence_convert(kPhbAf11) == 1);
    // The standard table is the class selector, so the PHB of EXP 2 is 64 and nothing else maps
    // back to EXP 2.
    CHECK(std_phb_from_exp_table_get(2) == 64);
    CHECK(std_exp_from_phb_get(64) == 2);
    // Out of range is answered before the table is indexed at all.
    CHECK(std_phb_from_exp_table_get(8) == kPhbAf11);
    // A PHB no standard slot holds answers 0, including one with a drop precedence.
    CHECK(std_exp_from_phb_get(kPhbAf11) == 0);
    CHECK(std_exp_from_phb_get(65) == 0);
}
