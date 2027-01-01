// op_ici_create falls back to the reference's own declaration of a format no module of this product
// declares, and a format a module declares by hand still wins (finding K241).
//
// RED on main b22e78b5: op_ici_create ("tdma_mac_ind") was nil, which is what ended tdma_mac.pr.c
// at :430 in the bulk census.
//
// PROVENANCE: ours.

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "netlab/ethernet/formats.hpp"
#include "netlab/refport/ref_ici_formats.hpp"
#include "ref_ici_probe.h"
#include "script_process.hpp"

namespace {

using netlab::refport::testing::run_script;
using netlab::refport::testing::Script;

std::string joined(const std::vector<std::string>& v) {
    std::string s;
    for (const auto& x : v) s += "\n  " + x;
    return s;
}

NlriT_Result probe(bool declare_ethernet) {
    NlriT_Result res{-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
    Script script;
    script.begin = [&res] { nlri_ref_ici_probe(&res); };
    if (declare_ethernet) {
        script.setup = [](netlab::process::Network& net, netlab::process::ObjId, netlab::process::ObjId) {
            netlab::ethernet::register_formats(net.formats());
        };
    }
    const auto run = run_script(script);
    INFO("run errors:" << joined(run.errors));
    CHECK(run.errors.empty());
    return res;
}

}  // namespace

TEST_CASE("op_ici_create gives a reference model the ICI its .ic.m declares when no module declares it",
          "[refport][ici][k241]") {
    const NlriT_Result res = probe(false);
    // tdma/tdma_mac_ind.ic.m: dest_addr and src_addr -1, protocol_type 0.
    CHECK(res.tdma_created == 1);
    CHECK(res.tdma_dest_default == 1);
    CHECK(res.tdma_dest_varargs == 1);
    CHECK(res.tdma_protocol_default == 1);
    CHECK(res.tdma_set_get == 1);
    // umts/umts_control_pkt_ici.ic.m: a double declared -1.0 and an integer declared -2.
    CHECK(res.umts_double_default == 1);
    CHECK(res.umts_dest_imsi == 1);
    // applications/app_demand_self.ic.m: a structure declared OPC_NIL holds a pointer.
    CHECK(res.struct_nil == 1);
    CHECK(res.struct_set_get == 1);
    CHECK(res.unknown_is_nil == 1);
    // No module declares mac_request in this network, so it is base/mac_request.ic.m's: hsrp_info,
    // and not vlan_id, which only ethernet's own declaration carries.
    CHECK(res.mac_request_hsrp_info == 1);
    CHECK(res.mac_request_vlan_id == 0);
}

TEST_CASE("a format a module of this product declares by hand wins over the reference's file",
          "[refport][ici][k241]") {
    // ethernet::register_formats declares mac_request with vlan_id, which base/mac_request.ic.m
    // lacks, and without hsrp_info, which it has (netlab_format_agreement_tests pins both).
    const NlriT_Result res = probe(true);
    CHECK(res.mac_request_vlan_id == 1);
    CHECK(res.mac_request_hsrp_info == 0);
    // The fallback still answers for the formats ethernet does not declare.
    CHECK(res.tdma_created == 1);
    CHECK(res.tdma_dest_default == 1);
}

TEST_CASE("every reference ICI format builds, but one, which is refused by name", "[refport][ici][k241]") {
    const auto n = netlab::refport::reference_ici_format_count();
    CHECK(n.built == 137);
    CHECK(n.refused == 1);  // ip/vpn_init_req.ic.m
}

// Inside a process: outside one op_ici_create fails on the missing context before any format is
// looked for.
// The table is a function-local static (ref_ici_formats.cpp, table()), so the first call builds it
// once however many partitions ask at once: the language guarantees one initialisation, and the
// others wait for it. Asked here from eight threads together, each for every format; ASan and TSan
// see the build race if there were one, and every thread must get the same immutable objects.
TEST_CASE("the reference ICI table is built once by whichever thread asks first", "[refport][ici][k241]") {
    constexpr std::size_t kThreads = 8;
    std::vector<std::shared_ptr<const netlab::packet::Format>> got(kThreads);
    std::vector<int> counted(kThreads, 0);
    {
        std::vector<std::jthread> pool;
        for (std::size_t i = 0; i < kThreads; ++i) {
            pool.emplace_back([i, &got, &counted] {
                got[i] = netlab::refport::reference_ici_format("tdma_mac_ind");
                counted[i] = netlab::refport::reference_ici_format_count().built;
            });
        }
    }
    for (std::size_t i = 0; i < kThreads; ++i) {
        REQUIRE(got[i] != nullptr);
        CHECK(got[i] == got[0]);
        CHECK(counted[i] == 137);
    }
}

TEST_CASE("vpn_init_req is refused by name", "[.ici_vpn_init_req_abort]") {
    Script script;
    script.begin = [] { nlri_vpn_init_req(); };
    (void)run_script(script);
}
