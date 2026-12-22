#pragma once
// Scenario helpers shared by test_propagation_network.cpp and test_propagation_defaults.cpp. They
// use no API of the propagation change, so test_propagation_defaults.cpp builds against the tree
// before that change too, which is what its byte-identity comparison needs.
#include <cmath>
#include <cstdint>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "test_helpers.hpp"

namespace netlab::wireless::test::prop_scenarios {

inline void append_bits(std::ostringstream& out, double v) {
    std::uint64_t b = 0;
    std::memcpy(&b, &v, sizeof b);
    out << b;
}

// Everything the radio decides: every sample of the receiver's power and SNR statistics with its
// picosecond, the MAC's counters and drawn backoffs, the receiver's accept/reject split, the
// sinks, the globals and the medium's counters.
// `with_medium` adds the medium's network-wide counters, which count every receiver's receptions
// and so are left out when comparing runs that differ by a listener.
inline std::string fingerprint(Scenario& s, const std::vector<StationNode>& nodes, bool with_medium = true) {
    std::ostringstream out;
    auto dump = [&](ObjId module, const std::string& tag, std::string_view name) {
        const auto* samples = s.n().local_stat(module, name);
        out << tag << '|' << name << '|' << (samples == nullptr ? 0 : samples->size()) << '\n';
        if (samples == nullptr) return;
        for (const auto& sm : *samples) {
            out << ' ' << sm.time.ps() << ':';
            append_bits(out, sm.value);
        }
        out << '\n';
    };
    int index = 0;
    for (const StationNode& node : nodes) {
        const std::string tag = "n" + std::to_string(index++);
        for (const std::string_view name : {stat::kRadioRxPower, stat::kRadioRxSnr}) dump(node.rx, tag + ".rx", name);
        for (const std::string_view name : {stat::kThroughput, stat::kDelay, stat::kRetransmissionAttempts})
            dump(node.mac, tag + ".mac", name);
        if (const WlanMac* mac = s.mac_of(node)) {
            out << tag << " mac " << mac->frames_sent() << ' ' << mac->frames_received() << ' ' << mac->retries()
                << ' ' << mac->dropped_retry() << ' ' << mac->msdus_delivered() << ' ' << mac->bits_delivered()
                << " backoffs";
            for (const double d : mac->drawn_backoffs()) {
                out << ' ';
                append_bits(out, d);
            }
            out << '\n';
        }
        if (const RadioReceiver* rx = s.rx_of(node)) out << tag << " rx " << rx->accepted() << ' ' << rx->rejected() << '\n';
        out << tag << " sink " << s.sink_received(node) << '\n';
    }
    for (const std::string_view name :
         {stat::kGlobalThroughput, stat::kGlobalDelay, std::string_view{"Traffic Sink.Traffic Received (bits)"}}) {
        out << "global|" << name;
        for (const double v : s.global_values(name)) {
            out << ' ';
            append_bits(out, v);
        }
        out << '\n';
    }
    if (with_medium) out << "medium " << s.s().transmissions() << ' ' << s.s().receptions_begun() << ' '
        << s.s().receptions_accepted() << ' ' << s.s().receptions_rejected() << '\n';
    out << "errors " << s.n().errors().size() << '\n';
    return out.str();
}

// Source/sink pairs split over two nodes each, so that every partition count above one has real
// cross-partition links (the pattern of test_determinism_review.cpp).
constexpr SimTime kFillerDelay = SimTime::from_ps(1'000'000'000);  // 1 ms
inline void add_cross_partition_load(Scenario& s, std::uint32_t partitions) {
    for (std::uint32_t i = 0; i < 3; ++i) {
        const auto src_pid = static_cast<kernel::PartitionId>((2 * i) % partitions);
        const auto snk_pid = static_cast<kernel::PartitionId>((2 * i + 1) % partitions);
        auto src_node = s.n().add_node("fsrc" + std::to_string(i), src_pid);
        auto snk_node = s.n().add_node("fsnk" + std::to_string(i), snk_pid);
        REQUIRE(src_node);
        REQUIRE(snk_node);
        process::ModuleAttrs src;
        src.process_model = "simple_source";
        auto source = s.n().add_module(*src_node, "src", process::ModuleKind::Processor, src);
        process::ModuleAttrs snk;
        snk.process_model = "sink";
        auto sink = s.n().add_module(*snk_node, "snk", process::ModuleKind::Processor, snk);
        REQUIRE(source);
        REQUIRE(sink);
        s.n().set_attr(*source, "Packet Interarrival Time",
                       process::AttrValue{"exponential (" + std::to_string(0.0007 * static_cast<double>(i + 1)) + ")"});
        s.n().set_attr(*source, "Packet Size", process::AttrValue{std::string("constant (512)")});
        s.n().set_attr(*source, "Start Time", process::AttrValue{0.1});
        REQUIRE(s.n().add_stream(*source, *sink,
                                 process::StreamAttrs{0, 0, kFillerDelay, process::IntrptMethod::Scheduled}));
    }
}

// Six moving stations around a 10 m-high node, each sending to the next; `extra` adds a silent
// listener inside every receiver group.
inline std::vector<StationNode> build(Scenario& s, bool extra) {
    std::vector<StationNode> nodes;
    const int n = 6;
    for (int i = 0; i < n; ++i) {
        StationOptions o;
        o.address = i + 1;
        const double angle = 6.283185307179586 * static_cast<double>(i) / n;
        o.position = Position{25.0 * std::cos(angle), 25.0 * std::sin(angle), i == 0 ? 10.0 : 1.5};
        o.data_rate_bps = 11'000'000.0;
        o.transmit_power_w = 0.1;
        o.traffic_destination = (i + 1) % n + 1;
        o.packet_size = "exponential (4000.0)";
        o.interarrival = "exponential (0.004)";
        o.start_time = 0.05;
        if (i > 0)
            o.trajectory = straight_line(Position{o.position.x + 40.0 * std::cos(angle * 2.0),
                                                  o.position.y + 40.0 * std::sin(angle * 3.0), 1.5},
                                         SimTime::from_seconds(0.6));
        nodes.push_back(s.b().add_station("st" + std::to_string(i), o));
    }
    if (extra) {
        StationOptions c;
        c.address = 50;
        c.position = Position{5, 5, 1.5};  // inside every group, decoding: it draws on every frame
        c.data_rate_bps = 11'000'000.0;
        c.with_traffic_stack = false;
        (void)s.b().add_station("listener", c);
    }
    return nodes;
}

}  // namespace netlab::wireless::test::prop_scenarios
