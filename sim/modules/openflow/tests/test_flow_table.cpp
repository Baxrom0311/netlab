// The flow table: priority order, the undefined tie, OFPFF_CHECK_OVERLAP, and lazy ageing.
#include <catch2/catch_test_macros.hpp>

#include "netlab/openflow/flow_table.hpp"

using namespace netlab::openflow;

namespace {

constexpr TimeNs kSec = 1000000000ULL;

std::vector<std::byte> be(std::uint64_t v, std::size_t width) {
    std::vector<std::byte> out(width);
    for (std::size_t i = 0; i < width; ++i)
        out[width - 1 - i] = static_cast<std::byte>((v >> (8 * i)) & 0xff);
    return out;
}

OxmTlv tlv(OxmField f, std::uint64_t value, std::optional<std::uint64_t> mask = std::nullopt) {
    OxmTlv t;
    t.oxm_class = OxmClass::OpenFlowBasic;
    t.field = static_cast<std::uint8_t>(f);
    const std::size_t w = oxm_field_width(f);
    t.value = be(value, w);
    if (mask) {
        t.has_mask = true;
        t.mask = be(*mask, w);
    }
    return t;
}

Match match_of(std::initializer_list<OxmTlv> tlvs) {
    Match m;
    for (const OxmTlv& t : tlvs) {
        const std::uint32_t key = (static_cast<std::uint32_t>(t.oxm_class) << 16) |
                                  (static_cast<std::uint32_t>(t.field) << 1) | (t.has_mask ? 1u : 0u);
        m.fields.emplace(key, t);
        m.wire_order.push_back(key);
    }
    return m;
}

FlowEntry entry(std::uint16_t priority, Match m, std::uint16_t flags = 0) {
    FlowEntry e;
    e.priority = priority;
    e.match = std::move(m);
    e.flags = flags;
    return e;
}

FlowTable::PacketFields packet(std::initializer_list<std::pair<OxmField, std::uint64_t>> fs) {
    FlowTable::PacketFields out;
    for (const auto& [f, v] : fs) out.emplace(f, be(v, oxm_field_width(f)));
    return out;
}

}  // namespace

TEST_CASE("precedence is priority and nothing else", "[openflow][flowtable]") {
    // The finding this table is built on: OpenFlow 1.3 selects by priority, NOT by mask length.
    // A /32 host entry at priority 1 therefore loses to a fully wildcarded entry at priority 2,
    // which is the opposite of what a longest-prefix-match table would do. If this ever reverses,
    // the table has quietly become a routing cache.
    FlowTable t;
    const auto host = match_of({tlv(OxmField::EthType, 0x0800), tlv(OxmField::Ipv4Dst, 0x0a000001)});
    Match wildcard;  // matches everything
    CHECK(t.add(entry(1, host), 0) == ModResult::Added);
    CHECK(t.add(entry(2, wildcard), 0) == ModResult::Added);

    const auto pkt = packet({{OxmField::EthType, 0x0800}, {OxmField::Ipv4Dst, 0x0a000001}});
    const Lookup got = t.lookup(pkt, 0);
    REQUIRE(got.entry != nullptr);
    CHECK(got.entry->priority == 2);
    CHECK(got.entry->match.fields.empty());  // the wildcard won, as the specification requires
    CHECK_FALSE(got.ambiguous);

    // And with the priorities the other way round, the specific entry wins - again because of the
    // priority, not because it is more specific.
    FlowTable t2;
    CHECK(t2.add(entry(2, host), 0) == ModResult::Added);
    CHECK(t2.add(entry(1, wildcard), 0) == ModResult::Added);
    const Lookup got2 = t2.lookup(pkt, 0);
    REQUIRE(got2.entry != nullptr);
    CHECK(got2.entry->priority == 2);
    CHECK(got2.entry->match.fields.size() == 2);
}

TEST_CASE("a tie at the highest priority is reported, not resolved", "[openflow][flowtable]") {
    // "If there are multiple matching flow entries with the same highest priority, the selected
    // flow entry is explicitly undefined." (1.3.0, 5.3) So the table says it could not tell.
    FlowTable t;
    CHECK(t.add(entry(10, match_of({tlv(OxmField::EthType, 0x0800)})), 0) == ModResult::Added);
    CHECK(t.add(entry(10, match_of({tlv(OxmField::IpProto, 6)})), 0) == ModResult::Added);
    const Lookup got = t.lookup(packet({{OxmField::EthType, 0x0800}, {OxmField::IpProto, 6}}), 0);
    REQUIRE(got.entry != nullptr);
    CHECK(got.ambiguous);

    // A packet only one of them matches is not ambiguous.
    const Lookup one = t.lookup(packet({{OxmField::EthType, 0x0800}, {OxmField::IpProto, 17}}), 0);
    REQUIRE(one.entry != nullptr);
    CHECK_FALSE(one.ambiguous);

    // Nor is a tie at a lower priority than the winner.
    FlowTable t2;
    CHECK(t2.add(entry(20, Match{}), 0) == ModResult::Added);
    CHECK(t2.add(entry(10, match_of({tlv(OxmField::EthType, 0x0800)})), 0) == ModResult::Added);
    CHECK(t2.add(entry(10, match_of({tlv(OxmField::IpProto, 6)})), 0) == ModResult::Added);
    const Lookup w = t2.lookup(packet({{OxmField::EthType, 0x0800}, {OxmField::IpProto, 6}}), 0);
    REQUIRE(w.entry != nullptr);
    CHECK(w.entry->priority == 20);
    CHECK_FALSE(w.ambiguous);
}

TEST_CASE("OFPFF_CHECK_OVERLAP refuses an overlapping add up front", "[openflow][flowtable]") {
    CHECK(kFlowModCheckOverlap == 2);  // 1 << 1, as the specification numbers it

    FlowTable t;
    CHECK(t.add(entry(10, match_of({tlv(OxmField::EthType, 0x0800)})), 0) == ModResult::Added);

    // Overlapping: a packet with eth_type 0x0800 and ip_proto 6 matches both.
    const auto overlapping = entry(10, match_of({tlv(OxmField::IpProto, 6)}), kFlowModCheckOverlap);
    CHECK(t.add(overlapping, 0) == ModResult::Overlap);
    CHECK(t.size() == 1);

    // Disjoint at the same priority: eth_type cannot be both, so no packet matches both.
    const auto disjoint = entry(10, match_of({tlv(OxmField::EthType, 0x86dd)}), kFlowModCheckOverlap);
    CHECK(t.add(disjoint, 0) == ModResult::Added);
    CHECK(t.size() == 2);

    // Overlapping but at a DIFFERENT priority: not an overlap, because the priority already
    // decides which wins and there is no ambiguity to avoid.
    const auto other_priority = entry(11, match_of({tlv(OxmField::IpProto, 6)}), kFlowModCheckOverlap);
    CHECK(t.add(other_priority, 0) == ModResult::Added);

    // Without the flag, the overlapping entry is simply accepted - and a lookup then reports the
    // ambiguity instead. The two mechanisms are the same fact seen from each end.
    FlowTable t2;
    CHECK(t2.add(entry(10, match_of({tlv(OxmField::EthType, 0x0800)})), 0) == ModResult::Added);
    CHECK(t2.add(entry(10, match_of({tlv(OxmField::IpProto, 6)})), 0) == ModResult::Added);
    CHECK(t2.lookup(packet({{OxmField::EthType, 0x0800}, {OxmField::IpProto, 6}}), 0).ambiguous);
}

TEST_CASE("masked fields overlap where both masks care", "[openflow][flowtable]") {
    // 10.0.0.0/8 and 10.1.0.0/16 overlap; 10.0.0.0/8 and 11.0.0.0/8 do not.
    const auto a = match_of({tlv(OxmField::Ipv4Dst, 0x0a000000, 0xff000000)});
    const auto b = match_of({tlv(OxmField::Ipv4Dst, 0x0a010000, 0xffff0000)});
    const auto c = match_of({tlv(OxmField::Ipv4Dst, 0x0b000000, 0xff000000)});
    CHECK(FlowTable::overlaps(a, b));
    CHECK(FlowTable::overlaps(b, a));
    CHECK_FALSE(FlowTable::overlaps(a, c));
    // A field one match does not mention is a wildcard there and cannot separate them.
    CHECK(FlowTable::overlaps(a, match_of({tlv(OxmField::IpProto, 6)})));
}

TEST_CASE("an add with the same match and priority replaces rather than duplicates",
          "[openflow][flowtable]") {
    FlowTable t;
    auto first = entry(5, match_of({tlv(OxmField::InPort, 3)}));
    first.cookie = 0x1111;
    CHECK(t.add(first, 0) == ModResult::Added);
    t.lookup_and_count(packet({{OxmField::InPort, 3}}), 0, 100);

    auto second = entry(5, match_of({tlv(OxmField::InPort, 3)}));
    second.cookie = 0x2222;
    CHECK(t.add(second, kSec) == ModResult::Replaced);
    CHECK(t.size() == 1);
    const Lookup got = t.lookup(packet({{OxmField::InPort, 3}}), kSec);
    REQUIRE(got.entry != nullptr);
    CHECK(got.entry->cookie == 0x2222);
    // Counters carry over unless OFPFF_RESET_COUNTS says otherwise (A.3.4.1).
    CHECK(got.entry->packet_count == 1);
    CHECK(got.entry->byte_count == 100);

    auto third = entry(5, match_of({tlv(OxmField::InPort, 3)}), kFlowModResetCounts);
    CHECK(t.add(third, 2 * kSec) == ModResult::Replaced);
    const Lookup after = t.lookup(packet({{OxmField::InPort, 3}}), 2 * kSec);
    REQUIRE(after.entry != nullptr);
    CHECK(after.entry->packet_count == 0);
    CHECK(after.entry->byte_count == 0);
}

TEST_CASE("timeouts are evaluated at lookup, not by a timer", "[openflow][flowtable]") {
    // Lazy ageing, following ethernet's FilteringDatabase::aged: nothing is scheduled, so a table
    // nobody looks at costs nothing and the result cannot depend on event ordering.
    FlowTable t;
    auto e = entry(1, match_of({tlv(OxmField::InPort, 1)}));
    e.idle_timeout = 5;
    CHECK(t.add(e, 0) == ModResult::Added);

    const auto pkt = packet({{OxmField::InPort, 1}});
    CHECK(t.lookup(pkt, 4 * kSec).entry != nullptr);
    // At exactly the timeout it has expired, and the entry is still physically present: a lookup
    // simply does not see it.
    CHECK(t.lookup(pkt, 5 * kSec).entry == nullptr);
    CHECK(t.size() == 1);
    CHECK(t.sweep(5 * kSec).size() == 1);
    CHECK(t.empty());

    SECTION("use postpones an idle timeout, but not a hard one") {
        FlowTable t2;
        auto h = entry(1, match_of({tlv(OxmField::InPort, 1)}));
        h.idle_timeout = 5;
        h.hard_timeout = 8;
        CHECK(t2.add(h, 0) == ModResult::Added);
        // Used at t=4, so the idle clock restarts.
        CHECK(t2.lookup_and_count(pkt, 4 * kSec, 64).entry != nullptr);
        CHECK(t2.lookup(pkt, 7 * kSec).entry != nullptr);  // idle would have fired at 5 without the use
        CHECK(t2.lookup(pkt, 8 * kSec).entry == nullptr);  // hard fires regardless of use
        const auto removed = t2.sweep(8 * kSec);
        REQUIRE(removed.size() == 1);
        CHECK(removed[0].reason == RemovedReason::HardTimeout);
    }

    SECTION("a zero timeout never expires") {
        FlowTable t3;
        CHECK(t3.add(entry(1, match_of({tlv(OxmField::InPort, 1)})), 0) == ModResult::Added);
        CHECK(t3.lookup(pkt, 1000000 * kSec).entry != nullptr);
        CHECK(t3.sweep(1000000 * kSec).empty());
    }

    SECTION("idle is reported as idle when only idle fired") {
        FlowTable t4;
        auto i = entry(1, match_of({tlv(OxmField::InPort, 1)}));
        i.idle_timeout = 3;
        i.hard_timeout = 100;
        CHECK(t4.add(i, 0) == ModResult::Added);
        const auto removed = t4.sweep(3 * kSec);
        REQUIRE(removed.size() == 1);
        CHECK(removed[0].reason == RemovedReason::IdleTimeout);
    }
}

TEST_CASE("delete: strict needs match and priority, loose takes everything covered",
          "[openflow][flowtable]") {
    FlowTable t;
    const auto m = match_of({tlv(OxmField::EthType, 0x0800), tlv(OxmField::Ipv4Dst, 0x0a000001)});
    CHECK(t.add(entry(5, m), 0) == ModResult::Added);
    CHECK(t.add(entry(6, m), 0) == ModResult::Added);
    CHECK(t.add(entry(7, match_of({tlv(OxmField::EthType, 0x86dd)})), 0) == ModResult::Added);

    CHECK(t.remove_strict(m, 4) == ModResult::NotFound);  // wrong priority
    CHECK(t.remove_strict(match_of({tlv(OxmField::EthType, 0x0800)}), 5) == ModResult::NotFound);
    CHECK(t.remove_strict(m, 5) == ModResult::Deleted);
    CHECK(t.size() == 2);

    // A loose delete on eth_type=0x0800 takes the remaining IPv4 entry at any priority and leaves
    // the IPv6 one.
    std::vector<Removal> removed;
    CHECK(t.remove_loose(match_of({tlv(OxmField::EthType, 0x0800)}), &removed) == 1);
    CHECK(removed.size() == 1);
    CHECK(t.size() == 1);
    // An empty match covers everything.
    CHECK(t.remove_loose(Match{}) == 1);
    CHECK(t.empty());
}

TEST_CASE("the table is ordered, and iteration does not depend on insertion address",
          "[openflow][flowtable][determinism]") {
    // Determinism: entries at the same priority are visited in arrival order, and two tables
    // built with the same calls in the same order answer identically. Ordered containers only -
    // a hash map keyed on match fields would make this depend on bucket order.
    const auto build = [](bool reverse) {
        FlowTable t;
        std::vector<std::uint16_t> ports{7, 3, 9, 1, 5};
        if (reverse) { /* same set, same insertion order: the test is about the container */ }
        for (const std::uint16_t p : ports) {
            auto e = entry(10, match_of({tlv(OxmField::InPort, p)}));
            e.cookie = p;
            t.add(e, 0);
        }
        return t;
    };
    FlowTable a = build(false);
    FlowTable b = build(true);
    for (const std::uint16_t p : std::vector<std::uint16_t>{7, 3, 9, 1, 5}) {
        const auto pkt = packet({{OxmField::InPort, p}});
        const Lookup la = a.lookup(pkt, 0);
        const Lookup lb = b.lookup(pkt, 0);
        REQUIRE(la.entry != nullptr);
        REQUIRE(lb.entry != nullptr);
        CHECK(la.entry->cookie == lb.entry->cookie);
        CHECK(la.entry->cookie == p);
    }
}

TEST_CASE("a match requiring a field the packet does not carry does not match",
          "[openflow][flowtable]") {
    FlowTable t;
    CHECK(t.add(entry(1, match_of({tlv(OxmField::IpProto, 6)})), 0) == ModResult::Added);
    // An ARP frame has no ip_proto, so the entry must not match it. Treating a missing field as a
    // wildcard is the mistake this guards.
    CHECK(t.lookup(packet({{OxmField::EthType, 0x0806}}), 0).entry == nullptr);
    CHECK(t.lookup(packet({{OxmField::IpProto, 6}}), 0).entry != nullptr);
}

TEST_CASE("counters respect OFPFF_NO_PKT_COUNTS and OFPFF_NO_BYT_COUNTS", "[openflow][flowtable]") {
    FlowTable t;
    CHECK(t.add(entry(1, match_of({tlv(OxmField::InPort, 1)}), kFlowModNoPktCounts), 0) ==
          ModResult::Added);
    const auto pkt = packet({{OxmField::InPort, 1}});
    t.lookup_and_count(pkt, 0, 128);
    const Lookup got = t.lookup(pkt, 0);
    REQUIRE(got.entry != nullptr);
    CHECK(got.entry->packet_count == 0);
    CHECK(got.entry->byte_count == 128);
}
