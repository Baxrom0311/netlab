// The built network against the reference's: attributes a case builder has to set the way the
// reference's network and node models do, each pinned by the finding that caught it wrong. The
// builder guard (sim/tools/opnet/probes/ntm_attr_check.py `sweep`) finds such values across every
// case; a finding's fix pins its own here, so it stays fixed without the oracle files.
// PROVENANCE: ours (2027-01-02).
#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "attr_record.hpp"
#include "netlab/validate/case.hpp"
#include "netlab/validate/runner.hpp"

using namespace netlab;
using validate::testing::AttrRecord;

namespace {

// What the case's builder sets before the run: the case run through its own runner for a
// millisecond past its warm-up, with every set_attr recorded.
std::vector<AttrRecord> built(const std::string& id) {
    const validate::CaseCatalogue cat = validate::builtin_cases();
    const validate::RunnerRegistry runners = validate::builtin_runners();
    const validate::ValidationCase* c = cat.find(id);
    REQUIRE(c != nullptr);
    const validate::CaseRunner* runner = runners.find(c->model.builder);
    REQUIRE(runner != nullptr);
    validate::testing::AttrRecorder rec;
    validate::set_network_observer([&rec](process::Network& net) { rec.attach(net); });
    validate::ValidationCase k = *c;
    k.duration_s = std::min(c->duration_s, c->warmup_s + 1e-3);
    const auto scratch = std::filesystem::temp_directory_path() / ("nl_fidelity_" + id);
    validate::RunRequest rq{.kase = &k, .seed = c->seeds.empty() ? 1 : c->seeds.front(), .partitions = 1,
                            .threads = 1, .out_dir = scratch};
    auto r = (*runner)(rq);
    if (!r && rec.records().empty()) {
        // A runner that refuses before it builds: ospf-convergence wants its link failure inside
        // the window. The failure is moved to the shortened window instead of running 240 s.
        k.warmup_s = 1e-3;
        k.duration_s = 3e-3;
        if (k.model.params.contains("fail_time_s") || id == "ospf-convergence") k.model.params["fail_time_s"] = 2e-3;
        r = (*runner)(rq);
    }
    validate::set_network_observer({});
    std::error_code ec;
    std::filesystem::remove_all(scratch, ec);
    INFO(id << ": " << (r ? std::string("ran") : r.error().to_string()));
    REQUIRE(!rec.records().empty());  // built; whether so short a run passes its own checks is not the point
    return rec.records();
}

// The value the builder last set on `node`'s attribute `attr` under a path ending in `tail`.
std::vector<std::string> values(const std::vector<AttrRecord>& rs, const std::string& node, const std::string& tail,
                                const std::string& attr) {
    std::vector<std::string> out;
    for (const AttrRecord& r : rs)
        if (r.node == node && r.attr == attr && r.path.ends_with(tail)) out.push_back(r.value);
    return out;
}

}  // namespace

// Finding W67. The reference's routers are `slip8_gtwy_adv` (rip-convergence) and
// `ethernet4_slip8_gtwy`, derived from `ethernet4_slip8_gtwy_adv` (ospf-convergence). Both node
// models promote `IP Processing Information` with `Processing Scheme` = Central Processing and
// `Datagram Forwarding Rate` = 50000 packets/s (the double 0x40e86a0000000000 after the
// attribute's name in both .nd.m; the .nd.d derivation does not override it). Neither scenario
// sets it, so each router serves every datagram in 20 us. The two builders set Efficiency Mode.
TEST_CASE("W67: the RIP and OSPF routers forward at their node model's 50000 packets/s", "[fidelity][w67]") {
    for (const auto& [id, routers] : {std::pair<std::string, std::vector<std::string>>{
                                          "rip-convergence", {"r0", "r1", "r2", "r3", "r4"}},
                                      {"ospf-convergence", {"r1", "r2", "r3", "r4"}}}) {
        const auto rs = built(id);
        for (const std::string& n : routers) {
            INFO(id << " " << n);
            const auto rate = values(rs, n, "ip processing information/row_0", "Datagram Forwarding Rate");
            REQUIRE(!rate.empty());
            CHECK(rate.back() == "50000");
            const auto scheme = values(rs, n, "ip processing information/row_0", "Processing Scheme");
            REQUIRE(!scheme.empty());
            CHECK(scheme.back() == "0");  // Central Processing
            const auto units = values(rs, n, "ip processing information/row_0", "Forwarding Rate Units");
            REQUIRE(!units.empty());
            CHECK(units.back() == "1");  // packets/second
        }
    }
}

// Finding W69. udp-app-throughput's profile: `Repeatability` {`Number of Repetitions`
// `constant (0)`, `Repetition Pattern` Serial, `Inter-repetition Time` `constant (0)`} on the
// profile and on its one application row, as NLUDP-vconf.nt.m holds both. The builder left the
// inter-repetition time at the row's default, `exponential (300)`, while the case notes said
// `constant (0)` on both sides.
TEST_CASE("W69: udp-app-throughput's inter-repetition times are the .nt.m's constant (0)", "[fidelity][w69]") {
    const auto rs = built("udp-app-throughput");
    const auto profile = values(rs, "Profile Config", "Profile Configuration/row_0", "Inter-repetition Time");
    const auto app = values(rs, "Profile Config", "Applications/row_0", "Inter-repetition Time");
    REQUIRE(!profile.empty());
    REQUIRE(!app.empty());
    CHECK(profile.back() == "constant (0)");
    CHECK(app.back() == "constant (0)");
    CHECK(values(rs, "Profile Config", "Profile Configuration/row_0", "Number of Repetitions").back() == "constant (0)");
}

// Finding W70. The STB scenarios configure one port MAC address on each switch, in the row of
// port P0: 0000.0000.0000 on the fourth switch (ROOT in `initial`, SWITCH D after), 0.0.2 on the
// third (SWITCH C, then ROOT), 0.0.a on SWITCH A and 0.0.29 on SWITCH B (`Switch Port
// Configuration` row 0 `MAC Address` in STB-initial.nt.m, STB-new_root.nt.m and
// STB-new_port_path_cost.nt.m). A configured address is the bridge's address, so these four fix
// the bridge identifiers' order: D < C < A < B. The builder configured none and took its
// automatic pool, in creation order D, C, B, A.
TEST_CASE("W70: each STB switch configures the reference's port P0 MAC address", "[fidelity][w70]") {
    struct Sw {
        const char* initial;
        const char* later;
        const char* address;
    };
    static constexpr Sw kSw[] = {{"ROOT", "SWITCH D", "0"}, {"SWITCH C", "ROOT", "2"}, {"SWITCH A", "SWITCH A", "10"},
                                 {"SWITCH B", "SWITCH B", "41"}};
    for (const char* id : {"stb-initial", "stb-new-root", "stb-new-port-path-cost"}) {
        const auto rs = built(id);
        for (const Sw& w : kSw) {
            const std::string node = std::string(id) == "stb-initial" ? w.initial : w.later;
            INFO(id << " " << node);
            const auto a = values(rs, node, "eth_switch", "Port Configuration.0.MAC Address");
            REQUIRE(!a.empty());
            CHECK(a.back() == w.address);
        }
    }
}
