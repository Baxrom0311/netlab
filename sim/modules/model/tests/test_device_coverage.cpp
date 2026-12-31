// The device-library -> process-model-registry census, measured rather than remembered.
//
// WHY THIS TEST EXISTS. "N of the 401 reference devices have a process model for every module" has
// been published from this tree twice, as 28 and as 4, and the two could not be reconciled because
// neither statement said which registry it was counted against. Both were right:
//   * 4  is every device that names NO process model at all - the four configuration nodes. A
//        registry that supplies none of the 165 models the library names answers 4, and so does
//        `register_std_models` on its own, because not one of its four names appears in any device.
//   * 28 was the whole-product figure of its day, counted against a list of nine registered names
//        that was itself incomplete.
// The fix is not a better number, it is a definition with a test behind it. This file states the
// four definitions as predicates (netlab/model/coverage.hpp), measures the registry by building it
// rather than by listing it, and asserts each figure, so the next person to publish one has to
// move a test to move it.
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <variant>
#include <cstdio>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <fcntl.h>
#include <unistd.h>

#include "census_figures.hpp"
#include "json_codec.hpp"
#include "netlab/model/coverage.hpp"
#include "netlab/model/device_instance.hpp"
#include "netlab/model/model.hpp"

// The product's own assembly of every process model this build has. The per-module include list
// that used to stand here moved to modules/registry with the registration calls themselves: a
// module that publishes models is added THERE, and this test cannot under-report by forgetting
// one.
#include "netlab/apps/config.hpp"
#include "netlab/registry/all_models.hpp"
#include "netlab/refport/bulk_models.hpp"
// Four cases below build a DELIBERATELY PARTIAL registry -- `register_std_models` alone, `apps`
// alone, `ethernet` alone -- to show what a device census says against one, and two of them need
// EthShared installed because the hub and bridge models read it at init. Those are the only
// per-module includes left here, and each is used by a case that is making a point about that one
// module rather than about the assembly.
#include "netlab/apps/register.hpp"
#include "netlab/ethernet/bridge.hpp"
#include "netlab/ethernet/builder.hpp"
#include "netlab/ethernet/shared.hpp"
#include "netlab/ethernet/stp.hpp"
#include "netlab/kernel/event.hpp"
#include "netlab/process/models.hpp"
#include "netlab/refport/ref_process.hpp"
#include "netlab/wireless/device_radio.hpp"
#include "netlab/wireless/pipeline.hpp"

// The IP module's own test harness, for the routers the serial switches are joined to.
#include "../../ip/tests/ipnet.hpp"

namespace fs = std::filesystem;
using namespace netlab;
using netlab::model::AvailableModels;
using netlab::model::NodeModel;

namespace {

fs::path library_dir() { return fs::path(NLM_DEVICE_LIB_DIR); }

std::string read_file(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    REQUIRE(in.good());
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

// The reference's CPU never frees what a CPU is made of (finding K53 (f)): 610 bytes in 12
// allocations over the two devices below that carry one, measured in this binary on 2026-12-22.
// sim/modules/refport/tests/test_ip_encap_v4.cpp says why these are suppressed by the reference's
// own procedure names rather than fixed; the same two names, for the same reason.
//
// The token-ring devices on a link (2026-12-22) add the reference's other never-freed kind, the one
// test_ip_encap_v4.cpp calls its first template: what a model's initialisation allocates for the
// life of the run. Measured in this binary by the first full GCC suite after those cases were
// added, which failed on exactly this and nothing else (26216 assertions passed): 12712 bytes in
// 289 allocations directly, every one under tr_mac_op_v2 (its `tr_mac_ind` ICI at
// tr_mac_op_v2.pr.c:2706, the LLC child's argument block at :408 and :461, the ring record at
// tr_addr_resolve_sup.ex.c:65) or under tr_mac_interface (its `mac_request` ICI at
// tr_mac_interface.pr.c:271, its two distributions at :511 and :656), and 101273 bytes in 801
// reachable only from those -- the ICIs' formats and the packets the LLC child still held. Neither model
// has a free for any of it. The two names are the reference's procedures, so an allocation of
// ours made outside them is still checked.
extern "C" const char* __lsan_default_suppressions();
extern "C" const char* __lsan_default_suppressions() {
    return "leak:oms_simple_cpu\n"
           // the hub's port table, kept for the run (refport/ref/src/tr_hub_proc.pr.c:418)
           "leak:tr_hub_proc\n"
           "leak:fddi_hub_proc\n"  // the same table, fddi_hub_proc.pr.c:411
           "leak:oms_resource_manager\n"
           "leak:tr_mac_op_v2\n"
           "leak:tr_mac_interface\n"
           // The coax MAC's `eth_mac_ind` ICI, created once at ref/src/eth_mac_v2.pr.c:804 and kept
           // for the run; the model has no termination block (:1630-1641 frees the state block and
           // nothing else). Measured in this binary 2026-12-22 (tests/test_eth_coax_mac.cpp, the
           // late-collision case alone): 712 bytes in 10 blocks for its two MACs, 356 bytes in 5
           // blocks per MAC counting what each ICI holds.
           "leak:eth_mac_v2\n"
           // The FDDI MAC frees nothing it allocates for the life of the run (the reasons are at
           // the same line of refport/tests/test_ip_encap_v4.cpp).
           "leak:fddi_mac_v4\n"
           // the tail models' tables, kept for the run; the same names as
           // refport/tests/test_ip_encap_v4.cpp, which says where each is allocated
           "leak:dist_source_sv_init\n"
           "leak:oms_pkt_discard_sv_init\n"
           "leak:oms_pkt_discard_record_init\n"
           "leak:pnni_overload_obtain_pnni_pr_handle\n"
           "leak:pnni_overload_comp_attr_obtain\n"
           // the second round's, the same as refport/tests/test_ip_encap_v4.cpp, which says why
           // (finding K93 for the buffer-pool demo); the pool's own storage is kept for the run
           "leak:attr_def_bgutil_traf_config_parse\n"
           "leak:oms_buffer_pool_demo.pr.c\n"
           "leak:oms_buffer_pool_create_storage\n"
           "leak:oms_buffer_create_storage\n"
           "leak:smart_mac_config.pr.c\n"
           // server_mgr's copy of its process model's name, never freed (the reason is at the same
           // line of refport/tests/test_ip_encap_v4.cpp): 11 bytes per CPU module, 176 in the 16
           // devices of the [host] case, measured.
           "leak:server_mgr_sv_init\n"
           "leak:docsis_attribute_definer.pr.c\n"
           // fddi_mac_interface keeps its `mac_request` ICI installed for the whole run and never
           // destroys it (fddi_mac_interface.pr.c:280-283, as tr_mac_interface does), nor the
           // list its MAC discovery creates (:520). Measured in this binary on 2026-12-23 by the
           // FDDI station pair with the suppression off: 4062 bytes in 32 allocations, every one
           // under one of those two lines.
           "leak:fddi_mac_interface\n"
           // The bulk import's sna_mainframe (sim/docs/bulk-import.md): sna_host and sna_sess_cntl
           // allocate their state variables' lists and tables in their `sv_init` and on their first
           // invocation (sna_host.pr.c:256-285 and :1096, sna_sess_cntl.pr.c:179-186 and :1049,
           // oms_dt_table_create under them) and free none of it. Measured in this binary on
           // 2026-12-24 by "every device a bulk-imported model completed runs" with no suppression:
           // every leaked allocation had one of the two files on its stack. Both models are smoke-
           // tested only; the leak is the reference's and is not fixed.
           "leak:sna_host.pr.c\n"
           "leak:sna_sess_cntl.pr.c\n"
           // The bulk import's second landing: qos_attribute_definer ("QoS Attribute Config") parses
           // each queuing profile into a configuration it hands to the network-wide data base
           // (oms_data_def_entry_insert, ref/src/qos_attribute_definer.pr.c:436 and :905 among
           // others), allocated from a pool at ref/src/ip_qos_support.ex.c:1430, and frees none of it;
           // the model has no termination block. Measured in this binary on 2026-12-31 by the
           // bulk-completed devices case with no suppression: 4288 bytes in 67 allocations, every one
           // under attr_def_wfq_profiles_info_parse (:421) or attr_def_custom_queuing_profiles_info_parse
           // (:891). The leak is the reference's and is not fixed.
           "leak:qos_attribute_definer.pr.c\n"
           // The bulk import's third landing: random_mobility_mgr ("random_mobility_config") builds
           // its list of mobility profiles in its state-variable initialiser
           // (ref/src/random_mobility_mgr.pr.c:101), fills it as it parses each profile (:146 to
           // :336), and frees none of it; the model has no termination block. Measured in this binary
           // on 2026-12-31 by the bulk-completed devices case with no suppression: 619 bytes in 18
           // allocations, every one with this file on its stack. The leak is the reference's and is
           // not fixed.
           "leak:random_mobility_mgr.pr.c\n"
           // ip_traf_gen creates its ip_encap_req_v4 ICI once, in its state-variable initialiser
           // (ref/src/ip_traf_gen.pr.c:139), reuses it for every packet and never destroys it;
           // the model has no termination block. Measured 2026-12-23 with this line off: 160 bytes
           // in 4 direct allocations under this line, 14216 bytes in all beneath them.
           "leak:ip_traf_gen_dispatcher_sv_init\n"
           // ip_encap_v4's table of the modules above it: the array and one record per upper layer
           // (ref/src/ip_encap_v4.pr.c:985, :1038), kept for the run; the model has no termination
           // block, and refport/tests/test_ip_encap_v4.cpp suppresses the same name. Reached here
           // since our ARP serves our IP (finding I23) and ethernet_ip_station_adv sends: measured
           // 2026-12-25 by tests/test_ip_arp_devices.cpp with this line off, 128 bytes in 6
           // allocations per pair of stations, every stack under one of those two lines.
           "leak:ip_encap_v4\n"
           // The ATM devices (tests/test_atm_devices.cpp, and the census case below): what the
           // layer, switch and translator keep for the run, for the reasons at the same lines of
           // refport/tests/test_ip_encap_v4.cpp, and what the device models' initialisation
           // allocates -- state, neighbour data, port maps, parsed attributes -- which none of
           // them frees: five have no termination block (ref/src/ams_aal_disp_v3.pr.c:1237,
           // ams_atm_signaling.pr.c:1852, ams_atm_rte.pr.c:350, ams_traf_gen_v3.pr.c:2276,
           // ams_traf_sink_v3.pr.c:481) and call control's is empty (ams_atm_call_control.pr.c:3379-3385).
           // Measured in this binary 2026-12-23 with these lines off, by the UNI source, switch and
           // destination to 40 ms: 16562 bytes in 372 allocations, every stack under one of the nine.
           // The switch's distance-vector routing child, ams_atm_dr_v3, from its first update on:
           // its interface and connection tables (ams_atm_dr_v3.pr.c:1897, :1901), the list a UNI
           // neighbour's lookup returns without freeing (:342, :349-352), and the graph walk's
           // collection (ams_atm_gw.ex.c:377); it has no termination block (:2248). Measured
           // 2026-12-24 by the same three with a call at 100 ms, to 600 ms: 336 bytes in 10.
           "leak:ams_atm_layer_v3\n"
           "leak:ams_atm_sw_v3\n"
           "leak:ams_atm_trans_v3\n"
           "leak:ams_aal_disp_v3\n"
           "leak:ams_atm_call_control\n"
           "leak:ams_atm_signaling\n"
           "leak:ams_atm_rte\n"
           "leak:ams_atm_dr_v3\n"
           "leak:ams_traf_gen_v3\n"
           "leak:ams_traf_sink_v3\n"
           // IP over ATM, since its node is a client of the IP support layer's bridge and the
           // gateways run it past its ARP configuration: its connection tables and lists
           // (ref/src/ams_ipif_v4.pr.c:512-544), the parsed traffic contracts (:691-707) and the
           // neighbour data it queries, all for the run; it has no termination block (:5867).
           // Measured in this binary 2026-12-24 with this line off: 161276 bytes in 3604
           // allocations, every stack under ams_ipif_v4.
           "leak:ams_ipif_v4\n"
           // the third round's: serial_hub's forwarding and stream tables, kept for the run
           // (refport/ref/src/serial_hub.pr.c:192, :592; test_ip_encap_v4.cpp says more)
           "leak:serial_hub.pr.c\n"
           // llm_mac, the nine LAN devices' MAC: the LAN's queues, lists, tables, ICI and
           // background state are kept for the run and the model has no termination block
           // (refport/ref/src/llm_mac.pr.c:5554). Measured with this line off, GCC 15 Debug, the
           // two cases of tests/test_llm_devices.cpp: 114240 bytes in 1860 allocations, every
           // direct one with a frame in llm_mac.pr.c. On the merge with df06bc7d (#353), where the
           // nine run the 10 ms instead of ending at t = 0, LSan counts 101280 bytes in 1755
           // allocations under this line.
           "leak:llm_mac.pr.c\n"
           // umts_gtp and umts_sgsn, the UMTS core network's (tests/test_umts_devices.cpp): what
           // their begsim allocates for the run -- the state block's records and lists
           // (refport/ref/src/umts_gtp.pr.c:558, :604, and the IP discovery's list at :385), the
           // `udp_command_v3` ICI and the receive ports' records (:777-780, :805), and the SGSN's
           // discovery list (umts_sgsn.pr.c:2158). Neither has a
           // termination block (umts_gtp.pr.c:4279, umts_sgsn.pr.c:4723). Measured in this binary
           // 2026-12-30 (GCC 15 Debug, tip a4803112, the three [umts] cases, no suppression for
           // them): 2520 bytes in 52 direct allocations, every one with a frame in one of the two
           // files, and 54672 bytes in 426 reachable only from those.
           "leak:umts_gtp.pr.c\n"
           "leak:umts_sgsn.pr.c\n"
           // A configured ip_traf_gen flow's table, allocated when the flows are read
           // (ref/src/ip_traf_gen.pr.c:203-226) and kept for the run. The Raw Packet Generator frees
           // nothing it allocates for the life of the run either: the dispatch record
           // (rpg_dispatcher.pr.c:165), the discovery lists (:536, :491 of rpg_mgr's, never freed),
           // rpg_mgr's destination table and shared child record (rpg_mgr.pr.c:771-790, :1338),
           // and each rpg_source's request ICI and statistic block (rpg_source.pr.c:166-176); none
           // of the five has a termination block that frees them. Measured 2026-12-23 with these
           // lines off, tests/test_rpg.cpp and the ip_traf_gen cases: 2384 bytes in 42 direct
           // allocations (22528 in 207 with what they hold), every one under one of these names.
           "leak:ip_traf_gen_packet_flow_info_read\n"
           "leak:rpg_dispatcher\n"
           "leak:rpg_mgr\n"
           "leak:rpg_source\n"
           "leak:rpg_onoff_source\n"
           "leak:rpg_flow\n"
           // The reference's WLAN MAC and its interface keep their flags, receiver-channel state,
           // queues, peer table and ICIs for the run, with empty termination blocks
           // (ref/src/wlan_mac.pr.c:9159-9166); the same names as
           // refport/tests/test_ip_encap_v4.cpp, which has the lines and the measurement. Here for
           // tests/test_wlan_devices.cpp.
           "leak:wlan_mac_sv_init\n"
           "leak:wlan_mac_higher_layer_intf_sv_init\n"
           "leak:ref/src/wlan_mac.pr.c\n"
           // The interface holds the packet it took when oms_auto_addr_support ends the run with no
           // destination to choose (ref/src/wlan_mac_interface.pr.c:299, :329-333), which is what
           // test_wlan_devices.cpp's "no destination" case asserts; the reference frees it with the
           // simulation's memory.
           "leak:ref/src/wlan_mac_interface.pr.c\n";
}

std::vector<model::Model> parse_library() {
    std::vector<fs::path> files;
    for (const auto& e : fs::directory_iterator(library_dir()))
        if (e.is_regular_file() && e.path().extension() == ".json") files.push_back(e.path());
    std::sort(files.begin(), files.end());  // name order: the census must not depend on readdir
    REQUIRE_FALSE(files.empty());
    std::vector<model::Model> out;
    for (const auto& f : files) {
        INFO("family document " << f.filename().string());
        auto m = model::json::from_json(read_file(f));
        REQUIRE(m.has_value());
        out.push_back(std::move(*m));
    }
    return out;
}

// Parsed once per test binary: the documents carry the node models' attribute values from
// 2026-12-28 (32 MB), and parsing them in every test case made this binary ten times slower.
const std::vector<model::Model>& load_library() {
    static const std::vector<model::Model> lib = parse_library();
    return lib;
}

std::vector<const NodeModel*> devices_of(const std::vector<model::Model>& lib) {
    std::vector<const NodeModel*> v;
    for (const auto& m : lib)
        for (const auto& nm : m.node_models) v.push_back(&nm);
    return v;
}

// Build the product's process-model registry. The list of entry points USED TO LIVE HERE, and
// that was the finding that moved it: `register_all_process_models` is the product's own assembly
// (modules/registry), and this test now calls it instead of keeping a second copy. Before, the
// only place every entry point was called together was this file, so the figure below was a
// property of the test rather than of the product, and a module that started publishing models
// and was not added here made the census under-report -- which is the failure mode that produced
// "28". The two orderings that silently lose a model (refport before register_std_models, udp
// before apps) are documented and asserted in modules/registry, not here.
void register_everything(process::Network& net, const std::shared_ptr<apps::AppsEnv>& env) {
    const auto r = netlab::registry::register_all_process_models(net, env);
    INFO([&r] {
        std::string s;
        for (const std::string& x : r.refusals) s += "\n  " + x;
        return s;
    }());
    REQUIRE(r.refusals.empty());
}

AvailableModels product_models() {
    process::Network net(process::NetworkConfig{});
    auto env = std::make_shared<apps::AppsEnv>();
    register_everything(net, env);
    AvailableModels out;
    for (std::string& n : net.models().names()) out.insert(std::move(n));
    return out;
}

// A census figure as tests/census.expected records it: generated by `netlab_census --write`, held
// current by ctest netlab_census_current. Every pinned census figure in this file is one of these.
std::size_t expected(std::string_view key) {
    static const auto figures = census::read_expected(NLM_CENSUS_EXPECTED);
    const auto it = figures.find(key);
    INFO("tests/census.expected has no figure " << key);
    REQUIRE(it != figures.end());
    return it->second;
}

}  // namespace

TEST_CASE("the device library's own census is what the documents say", "[devices][coverage]") {
    const auto& lib = load_library();
    const auto devices = devices_of(lib);
    const auto c = model::census(devices, {});

    // These three are properties of the library alone and hold against any registry. They are the
    // figures sim/docs/node-models.md section 2 publishes.
    CHECK(c.devices == 401);
    CHECK(c.required_all.size() == 165);
    // D0: devices that name no process model at all. THIS is where the figure 4 comes from, and it
    // is why an empty registry and `register_std_models` give the same answer.
    CHECK(c.module_less == 4);
    CHECK(c.model_complete == 4);  // against the empty registry, D1 collapses onto D0
    CHECK(c.uncovered == 397);
    CHECK(c.partial == 0);

    std::vector<std::string> none;
    for (const auto& d : c.per_device)
        if (d.module_less()) none.push_back(d.name);
    std::sort(none.begin(), none.end());
    CHECK(none == std::vector<std::string>{"flan_config", "import_info", "pricing_preference", "pstn_flan_config"});

    // register_std_models on its own: four names, not one of which any device asks for, so it
    // raises D1 by nothing at all. Pinned because it is the other published figure's basis.
    const auto std_only = model::census(devices, AvailableModels{"acb_fifo", "pc_fifo", "simple_source", "sink"});
    CHECK(std_only.model_complete == 4);
    CHECK(std_only.module_less == 4);

    // And the identity at the other end: supply all 165 and every device is model-complete. This
    // is what makes `model_complete` a real predicate rather than a proxy for "has no modules".
    const auto all = model::census(devices, c.required_all);
    CHECK(all.model_complete == 401);
    CHECK(all.uncovered == 0);
    CHECK(all.partial == 0);

    // The partition is total, under every registry: model-complete, partially covered and
    // uncovered account for all 401 and never overlap.
    CHECK(c.model_complete + c.partial + c.uncovered == c.devices);
    CHECK(all.model_complete + all.partial + all.uncovered == all.devices);
    CHECK(std_only.model_complete + std_only.partial + std_only.uncovered == std_only.devices);
}

TEST_CASE("the ranking of missing process models by devices unblocked", "[devices][coverage]") {
    const auto& lib = load_library();
    const auto c = model::census(devices_of(lib), {});
    const auto ranked = c.ranked_missing();
    REQUIRE(ranked.size() == 165);
    // The top of the ranking against an empty registry: how many devices each model appears in.
    // Re-derived from the documents, and it is what sim/docs/node-models.md section 2a publishes.
    const std::vector<std::pair<std::string, std::size_t>> top{
        {"tpal_v3", 214},  {"ip_dispatch", 213},    {"ip_encap_v4", 213}, {"rip_udp_v3", 206},
        {"tcp_manager_v3", 203}, {"dhcp_mgr", 187}, {"rsvp", 180},        {"ip_arp_v4", 173},
        {"rip_v3", 171},   {"oms_resource_manager", 158}};
    for (std::size_t i = 0; i < top.size(); ++i) {
        INFO("rank " << i << ": " << ranked[i].first << " = " << ranked[i].second);
        CHECK(ranked[i] == top[i]);
    }
}

TEST_CASE("the census against the product's own registry", "[devices][coverage]") {
    const auto have = product_models();
    const auto& lib = load_library();
    const auto devices = devices_of(lib);
    const auto c = model::census(devices, have);

    // Measured, not listed. The figures below move when a model lands, and they are MEANT to: the
    // check that must not drift is the relationship between them, which the CHECKs after the
    // report assert. The report itself is how "how the number moves as each model lands" is read.
    std::cout << "device coverage against the product's registry\n"
              << "  registry holds           " << have.size() << " process models\n"
              << "  library names            " << c.required_all.size() << " across " << c.devices << " devices\n"
              << "  D0 module-less           " << c.module_less << '\n'
              << "  D1 model-complete        " << c.model_complete << '\n'
              << "  D2 buildable today       " << c.buildable << '\n'
              << "  partially covered        " << c.partial << '\n'
              << "  no model at all          " << c.uncovered << '\n';
    std::size_t shown = 0;
    for (const auto& [name, n] : c.ranked_missing()) {
        if (shown++ >= 20) break;
        std::cout << "  missing " << name << " blocks " << n << " devices\n";
    }
    // What each single model would buy if it landed next and nothing else did: the devices that
    // are exactly one model short. This is the ranking that answers "wire what can be wired",
    // where `ranked_missing` answers "what blocks the most devices" - they are different lists and
    // conflating them is how a port gets chosen that unblocks nothing.
    std::map<std::string, std::size_t, std::less<>> one_away;
    for (const auto& d : c.per_device)
        if (d.missing.size() == 1) ++one_away[d.missing.front()];
    std::vector<std::pair<std::string, std::size_t>> oa(one_away.begin(), one_away.end());
    std::stable_sort(oa.begin(), oa.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    std::cout << "  devices exactly one model short: ";
    for (const auto& [name, n] : oa) std::cout << name << '=' << n << ' ';

    // What the transceiver mapping did to that ranking, which is the clearest measure of what it
    // bought: before it, a one-short device reached D2 only if it had no transceivers at all.
    std::size_t one_short = 0, one_short_txfree = 0, one_short_d2 = 0;
    std::map<std::string, std::size_t, std::less<>> one_away_d2;
    for (const auto& d : c.per_device) {
        if (d.missing.size() != 1) continue;
        ++one_short;
        if (d.shape.transceivers == 0) ++one_short_txfree;
        // D2 the moment that one model lands: nothing else about the device is refused.
        if (d.unbuildable.empty()) { ++one_short_d2; ++one_away_d2[d.missing.front()]; }
    }
    std::cout << "\n  one model short: " << one_short << " devices, " << one_short_txfree
              << " transceiver-free, " << one_short_d2 << " would be D2 at once\n"
              << "  of those, by model: ";
    for (const auto& [name, n] : oa)
        if (n > 1) std::cout << name << '=' << one_away_d2[name] << '/' << n << ' ';
    std::cout << "\n  registry: ";
    for (const std::string& n : have) std::cout << n << ' ';
    std::cout << "\n  D1 model-complete devices: ";
    for (const auto& d : c.per_device)
        if (d.model_complete()) std::cout << d.name << (d.buildable() ? "* " : " ");
    std::cout << "\n  (* = also D2 buildable)\n";

    // PINNED, and deliberately brittle, but not typed here: each figure is compared with
    // tests/census.expected, which `netlab_census --write` generates, together with the census
    // block of sim/docs/node-models.md 2a (ctest netlab_census_current fails when either is
    // stale). A change that moves one has to regenerate both in the same commit and say in 2a, by
    // hand, what moved and why; that history used to live in this comment and is there now. If you
    // are reading this because the check failed, the fix is `netlab_census --write` and a reviewed
    // diff -- not loosening the check.
    CHECK(have.size() == expected("registry"));          // process models in the assembled registry
    CHECK(c.model_complete == expected("d1"));           // D1
    CHECK(c.buildable == expected("d2"));                // D2
    CHECK(one_short == expected("one_short"));           // devices exactly one process model short
    CHECK(one_short_txfree == expected("one_short_txfree"));  // ...of which transceiver-free
    CHECK(one_short_d2 == expected("one_short_d2"));     // ...of which D2 the moment that model lands
    CHECK(c.module_less == expected("d0"));
    CHECK(c.devices == expected("devices"));
    CHECK(c.required_all.size() == expected("library_models"));
    // The relationships, which must hold whatever those three become.
    CHECK(c.devices == 401);
    CHECK(c.module_less == 4);
    CHECK(c.model_complete >= c.module_less);   // D1 contains D0
    CHECK(c.buildable <= c.model_complete);     // D2 is a subset of D1
    CHECK(c.model_complete + c.partial + c.uncovered == c.devices);
    // The two remaining rows of the census table in node-models.md. The identity above fixes
    // their sum and not the split, so the table was published with two rows nothing asserted.
    CHECK(c.partial == expected("partial"));
    CHECK(c.uncovered == expected("uncovered"));
    // Every model-complete device has an empty missing list and every other device has a non-empty
    // one: the predicate and the list say the same thing.
    std::size_t complete = 0;
    for (const auto& d : c.per_device) {
        CHECK(d.model_complete() == d.missing.empty());
        if (d.model_complete()) ++complete;
        for (const std::string& m : d.missing) CHECK(have.find(m) == have.end());
        for (const std::string& r : d.required)
            if (std::find(d.missing.begin(), d.missing.end(), r) == d.missing.end())
                CHECK(have.find(r) != have.end());
    }
    CHECK(complete == c.model_complete);

    // tpal_v3 is registered by the apps module, so the model the most devices name is NOT missing.
    CHECK(have.count("tpal_v3") == 1);
    CHECK(c.missing_by_devices.find("tpal_v3") == c.missing_by_devices.end());
    // ip_encap_v4 is the ported reference model (PR #208) and must be in the registry.
    CHECK(have.count("ip_encap_v4") == 1);
}

TEST_CASE("a device whose modules name a model the registry lacks is refused by name", "[devices][coverage]") {
    const auto& lib = load_library();
    const auto devices = devices_of(lib);
    process::Network net(process::NetworkConfig{});
    process::models::register_std_models(net.models());  // deliberately almost empty

    // The first device that needs more than one model it cannot have: the refusal names every one
    // of them, not the first, and creates nothing.
    const NodeModel* victim = nullptr;
    for (const auto* nm : devices) {
        const auto d = model::device_coverage(*nm, AvailableModels{"acb_fifo", "pc_fifo", "simple_source", "sink"});
        if (d.missing.size() >= 3) { victim = nm; break; }
    }
    REQUIRE(victim != nullptr);

    auto r = model::instantiate_device(net, *victim);
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().code == model::DeviceErrc::MissingProcessModels);
    CHECK(r.error().device == victim->name);
    CHECK(r.error().missing.size() >= 3);
    INFO(r.error().message);
    CHECK(r.error().message.find(victim->name) != std::string::npos);
    for (const auto& m : r.error().missing) {
        CHECK(r.error().message.find(m.process_model) != std::string::npos);
        CHECK(r.error().message.find(m.module) != std::string::npos);
    }
    // Nothing was created: the node name is still free.
    auto n = net.add_node(victim->name);
    CHECK(n.has_value());
}

TEST_CASE("the transceiver mapping is read off the document", "[devices][coverage][transceiver]") {
    const auto& lib = load_library();
    const auto devices = devices_of(lib);

    // EVERY transceiver module in the library records its medium. This is the measurement the
    // mapping rests on, and the claim it replaces ("a mapping the library does not state") was
    // false for want of looking - so it is asserted, not assumed.
    std::size_t transceivers = 0, unrecorded = 0;
    std::map<std::string, std::size_t, std::less<>> by_medium;
    for (const auto* nm : devices)
        for (const auto& m : nm->modules) {
            const auto med = model::medium_of(m);
            if (med == model::Medium::None) continue;
            ++transceivers;
            switch (med) {
                case model::Medium::Ptp: ++by_medium["ptp"]; break;
                case model::Medium::Bus: ++by_medium["bus"]; break;
                case model::Medium::Radio: ++by_medium["radio"]; break;
                default: ++unrecorded; break;
            }
        }
    CHECK(transceivers == 9987);
    CHECK(unrecorded == 0);
    CHECK(by_medium["ptp"] == 9674);
    CHECK(by_medium["bus"] == 134);
    CHECK(by_medium["radio"] == 179);

    // Every transceiver-sourced statistic wire names channel 0, which is what makes stripping the
    // `[0].` prefix a reading of the document rather than a convenience.
    std::size_t wires = 0, channel_zero = 0;
    for (const auto* nm : devices) {
        std::set<std::string, std::less<>> tx;
        for (const auto& m : nm->modules)
            if (model::medium_of(m) != model::Medium::None) tx.insert(m.name);
        for (const auto& conn : nm->connections) {
            if (conn.kind != netlab::model::ConnKind::StatWire) continue;
            if (tx.find(conn.src_module) == tx.end()) continue;
            ++wires;
            if (conn.src_stat.starts_with("[0].")) ++channel_zero;
        }
    }
    CHECK(wires == 2929);
    CHECK(channel_zero == wires);

    const NodeModel* hub = nullptr;
    for (const auto* nm : devices)
        if (nm->name == "ethernet4_hub_adv") hub = nm;
    REQUIRE(hub != nullptr);
    // A one-channel point-to-point transmitter becomes the point-to-point transmit pipeline, and
    // the receiver the receive pipeline. Not because the device is in the ethernet family - the
    // `transceiver` attribute says `ptp` and the models are media pipelines, not protocols.
    for (const auto& m : hub->modules) {
        if (model::medium_of(m) == model::Medium::None) continue;
        CHECK(model::medium_of(m) == model::Medium::Ptp);
        CHECK(model::channel_count(m) == 1);
        const auto t = model::transceiver_model(m);
        CHECK(t.refusal.empty());
        CHECK(t.process_model == (m.kind == netlab::model::ModuleKind::Transmitter ? "eth_pt_tx" : "eth_pt_rx"));
    }
    // And its statistic wires resolve: `[0].` is the channel, and channel 0 is the one channel.
    for (const auto& c : hub->connections) {
        if (c.kind != netlab::model::ConnKind::StatWire) continue;
        const netlab::model::Module* src = nullptr;
        for (const auto& m : hub->modules)
            if (m.name == c.src_module) src = &m;
        REQUIRE(src != nullptr);
        const auto r = model::transceiver_statwire_source(*src, c.src_stat);
        INFO(c.src_stat << " -> " << r.stat << " (" << r.refusal << ')');
        CHECK(r.refusal.empty());
        CHECK(r.stat == "point-to-point receiver.busy");
    }
    CHECK(model::device_coverage(*hub, AvailableModels{"ethernet_hub_v2", "eth_pt_tx", "eth_pt_rx"}).buildable());
    // ... and not buildable when the mapped model is absent, reported by name rather than found
    // at instantiation.
    const auto without = model::device_coverage(*hub, AvailableModels{"ethernet_hub_v2"});
    CHECK(without.model_complete());
    CHECK_FALSE(without.buildable());
    REQUIRE(without.unbuildable.size() == 2);
    CHECK(without.unbuildable[0].find("eth_pt_rx") != std::string::npos);
    CHECK(without.unbuildable[1].find("eth_pt_tx") != std::string::npos);
}

TEST_CASE("what the mapping refuses, it refuses by name", "[devices][coverage][transceiver]") {
    const auto& lib = load_library();
    const auto devices = devices_of(lib);
    const auto have = product_models();
    const auto c = model::census(devices, have);

    // The three devices that are model-complete and still not buildable. Each is a named
    // capability gap, not a guess avoided - and each is in sim/docs/node-models.md 2a.
    std::map<std::string, std::vector<std::string>, std::less<>> refused;
    for (const auto& d : c.per_device)
        if (d.model_complete() && !d.buildable()) refused.emplace(d.name, d.unbuildable);
    // How many: tests/census.expected, generated (its history is in node-models.md 2a). Which, and
    // why, is asserted below by name.
    REQUIRE(refused.size() == expected("refused"));
    // The four devices whose point-to-point transceivers declare four channels were refused here
    // until branch sim/ptp-multichannel; our transceivers carry the channels they declare now,
    // and tests/test_ptp_multichannel_devices.cpp runs all four.
    for (const char* four : {"ethernet_station_adv", "ethernet_rpg_station_adv", "ethernet_pkt_analyzer_adv",
                             "ethernet8_switched_pkt_analyzer_adv"}) {
        INFO(four);
        CHECK(refused.count(four) == 0);
        const auto it = std::find_if(c.per_device.begin(), c.per_device.end(),
                                     [four](const auto& d) { return d.name == four; });
        REQUIRE(it != c.per_device.end());
        CHECK(it->buildable());
        CHECK(it->transceiver_models == std::vector<std::string>{"eth_pt_rx", "eth_pt_tx"});
    }
    for (const char* coax : {"ethcoax_station_adv", "ethcoax2_bridge_adv", "ethcoax4_bridge_adv",
                             "ethcoax8_bridge_adv", "ethcoax16_bridge_adv"}) {
        INFO(coax);
        CHECK(refused.count(coax) == 0);
        const auto it = std::find_if(c.per_device.begin(), c.per_device.end(),
                                     [coax](const auto& d) { return d.name == coax; });
        REQUIRE(it != c.per_device.end());
        CHECK(it->buildable());
        CHECK(it->transceiver_models == std::vector<std::string>{"eth_bus_rx", "eth_bus_tx"});
    }
    for (const char* jammer : {"jam_pulsed_adv", "jam_sb_adv"}) {
        REQUIRE(refused.count(jammer) == 1);
        // Each is refused for its radio, which serves a jammer process and not a WLAN MAC (the
        // reference gives it the generic dra_* pipeline). Its `radio transmitter.busy` wire, which
        // jam_pulse_proc waits for, names a statistic our radio models do register.
        bool radio = false;
        for (const auto& why : refused[jammer]) radio = radio || why.find("is a radio") != std::string::npos;
        CHECK(radio);
    }
    CHECK(refused.count("ethernet2_bridge_adv") == 1);
    // A transmitter statistic our models do not register, so the wire would be built dead.
    CHECK(refused["ethernet2_bridge_adv"].front().find("queue size (packets)") != std::string::npos);

    // And `instantiate_device` refuses them the same way, creating nothing.
    process::Network net(process::NetworkConfig{});
    auto env = std::make_shared<apps::AppsEnv>();
    register_everything(net, env);
    for (const auto& [name, why] : refused) {
        const NodeModel* nm = nullptr;
        for (const auto* x : devices)
            if (x->name == name) nm = x;
        REQUIRE(nm != nullptr);
        auto r = model::instantiate_device(net, *nm);
        INFO(name);
        REQUIRE_FALSE(r.has_value());
        CHECK(r.error().code == model::DeviceErrc::MissingTransceiverSupport);
        CHECK(r.error().message.find(name) != std::string::npos);
        CHECK(net.add_node(name).has_value());  // nothing was created
    }

    // The two WLAN devices build since 2026-12-24: a radio serving a WLAN MAC maps to the wireless
    // module's radios, and the medium they need is attached afterwards, as a bus is
    // (wireless::attach_to_radio_medium; tests/test_wlan_devices.cpp runs them).
    for (const char* name : {"wlan_station_adv", "wlan_eth_bridge_adv"}) {
        INFO(name);
        CHECK(refused.count(name) == 0);
        const auto it = std::find_if(c.per_device.begin(), c.per_device.end(),
                                     [name](const auto& d) { return d.name == name; });
        REQUIRE(it != c.per_device.end());
        CHECK(it->buildable());
        const std::vector<std::string> radios{"wlan_radio_rx", "wlan_radio_tx"};
        if (std::string(name) == "wlan_station_adv") CHECK(it->transceiver_models == radios);
        else CHECK(it->transceiver_models == std::vector<std::string>{"eth_pt_rx", "eth_pt_tx", "wlan_radio_rx",
                                                                     "wlan_radio_tx"});
    }
}

TEST_CASE("every buildable device instantiates", "[devices][coverage]") {
    const auto have = product_models();
    const auto& lib = load_library();
    const auto devices = devices_of(lib);
    const auto c = model::census(devices, have);

    std::vector<std::string> buildable;
    for (const auto& d : c.per_device)
        if (d.buildable()) buildable.push_back(d.name);
    std::sort(buildable.begin(), buildable.end());
    INFO("buildable: " << buildable.size());
    // Every one of them really does build, in one Network, which is the claim the census makes.
    {
        process::Network net(process::NetworkConfig{});
        auto env = std::make_shared<apps::AppsEnv>();
        register_everything(net, env);
        for (const auto& d : c.per_device) {
            if (!d.buildable()) continue;
            const NodeModel* nm = nullptr;
            for (const auto* x : devices)
                if (x->name == d.name) nm = x;
            REQUIRE(nm != nullptr);
            INFO("device " << d.name);
            auto r = model::instantiate_device(net, *nm);
            REQUIRE(r.has_value());
            // Transceivers are modules of the Network too now, each running the pipeline model
            // its recorded medium names, so the count is processors plus transceivers.
            CHECK(r->modules.size() == d.shape.processors + d.shape.transceivers);
        }
    }
    // The figure the document publishes for D2. It moves only when a transceiver mapping or a new
    // model lands, and when it moves this line is what makes somebody say so.
    CHECK(buildable.size() == c.buildable);
    CHECK(c.buildable == expected("d2"));  // the census above, and node-models.md 2a
}

TEST_CASE("a buildable device is exercised, not merely constructed", "[devices][coverage]") {
    const auto& lib = load_library();
    const NodeModel* dev = nullptr;
    for (const auto* nm : devices_of(lib))
        if (nm->name == "gna_profile_config_adv") dev = nm;
    REQUIRE(dev != nullptr);  // one processor, `profile_config`, no transceivers

    process::Network net(process::NetworkConfig{});
    auto env = std::make_shared<apps::AppsEnv>();
    apps::register_models(net, env);

    auto inst = model::instantiate_device(net, *dev);
    REQUIRE(inst.has_value());
    REQUIRE(inst->modules.size() == 1);
    CHECK(inst->modules[0].first == "profile config");
    CHECK(std::get<std::string>(*net.attr(inst->module("profile config"), "process model")) == "profile_config");
    // The node takes the document's self description, comparator code and all.
    CHECK(net.object(inst->node).selfdesc ==
          std::vector<process::SelfdescCharacteristic>{{"machine type", 0, "Utilities"},
                                                       {"Model Attributes", 4, "14.5.A-January18-2008"}});
    NodeModel bare = *dev;
    bare.selfdesc.clear();
    auto bare_inst = model::instantiate_device(net, bare, "bare");
    REQUIRE(bare_inst.has_value());
    CHECK(net.object(bare_inst->node).selfdesc.empty());

    // It runs: the begsim interrupt reaches the process and the run completes. The device carries
    // no promoted attributes yet (nothing is extracted field by field), so there is no profile for
    // it to publish - what is exercised is that a library device drives real model code through a
    // real kernel, which is the difference between definition D2 and a device that only loads.
    REQUIRE(net.run_until(SimTime::from_seconds(1)));
    CHECK(env->profile_names().empty());
}

// ---- D3: the newly buildable devices are exercised, not merely constructed -------------------

TEST_CASE("every device the transceiver mapping unlocked runs through the kernel",
          "[devices][coverage][transceiver]") {
    const auto& lib = load_library();
    const auto devices = devices_of(lib);
    const auto have = product_models();
    const auto c = model::census(devices, have);

    std::size_t ran = 0, pttx = 0, ptrx = 0, butx = 0, burx = 0, ratx = 0, rarx = 0;
    std::vector<std::pair<std::string, std::string>> ended;  // devices whose run a model ended
    std::vector<std::string> k173;  // devices whose node holds several matches of a neighbour-scoped search
    for (const auto& d : c.per_device) {
        if (!d.buildable() || d.shape.transceivers == 0) continue;  // the 8 already covered above
        const NodeModel* nm = nullptr;
        for (const auto* x : devices)
            if (x->name == d.name) nm = x;
        REQUIRE(nm != nullptr);
        INFO("device " << d.name);
        {
            // A discovery the reference scopes to its module's stream neighbours, and that ends the
            // run when it finds more than one. Until finding K173 closed (2026-12-26) ours scoped it
            // to the node only, and a device ended on it exactly when its node held more than one
            // module the search matches; those devices must now run. The three such searches the
            // library's devices reach, each with the models that register what it looks for.
            struct Search {
                std::string_view by;
                std::string_view finds;
            };
            static constexpr Search kSearches[] = {
                // "protocol" = "atm_call_control": ref/src/ams_ipif_v4.pr.c:4201-4207
                {"ams_ipif_v4", "ams_atm_call_control"},
                // "protocol" = "arp": ref/src/eth_mac_v2.pr.c:931-934, :977-982
                {"eth_mac_v2", "ip_arp_v4"},
                // "protocol" = "arp": ref/src/wlan_mac.pr.c:7416-7419, in the wlan_mac that the
                // document's wlan_dispatch creates (ref/src/wlan_dispatch.pr.c:165-166)
                {"wlan_dispatch", "ip_arp_v4"},
            };
            const auto count = [nm](std::string_view pm) {
                return std::count_if(nm->modules.begin(), nm->modules.end(),
                                     [pm](const auto& m) { return m.process_model == pm; });
            };
            if (std::any_of(std::begin(kSearches), std::end(kSearches),
                            [&](const Search& q) { return count(q.by) > 0 && count(q.finds) > 1; }))
                k173.push_back(d.name);
        }

        const bool radio = std::any_of(nm->modules.begin(), nm->modules.end(),
                                       [](const auto& m) { return model::medium_of(m) == model::Medium::Radio; });
        process::Network net(process::NetworkConfig{});
        auto env = std::make_shared<apps::AppsEnv>();
        // A WLAN device runs the reference's MAC, which writes the reference's packet formats:
        // those first, as tests/test_wlan_devices.cpp does (the wireless module registers its own
        // only when the name is free).
        if (radio) REQUIRE(refport::register_wlan_formats(net.formats()).has_value());
        register_everything(net, env);
        ethernet::EthShared shared;
        ethernet::EthShared::install(net, shared);  // the hub and bridge models read it at init
        wireless::WirelessShared air;

        auto inst = model::instantiate_device(net, *nm);
        REQUIRE(inst.has_value());
        REQUIRE(inst->modules.size() == d.shape.processors + d.shape.transceivers);
        // A GGSN's node type, which its document carries and the library does not apply yet
        // (finding K181). Without it the GTP runs as an SGSN, finds no SGSN process in its node and
        // reads a nil process handle (finding K179), which is refused by aborting
        // (tests/test_umts_devices.cpp). STANDS IN until the branch that applies the documents'
        // module values (C), as test_umts_devices.cpp's Helper does.
        if (d.name.rfind("umts_ggsn_", 0) == 0)
            net.set_attr(inst->module("gtp"), "UMTS node type", process::AttrValue{std::int64_t{1}});
        if (radio) {
            // Its radios on a medium of their own (wireless::attach_to_radio_medium), each
            // transmitter with the receiver that feeds the same MAC, so that they register the
            // statistics their wires name. What the device does with another one in range is
            // tests/test_wlan_devices.cpp.
            // The reference's wlan_txdel, wlan_ber and wlan_power (findings K113 and W35).
            REQUIRE(refport::install_wlan_stages(air).has_value());
            net.set_sim_attr("WLAN Beacon Transmission Count", process::AttrValue{std::int64_t{-1}});
            auto medium = wireless::add_radio_medium(net, air);
            REQUIRE(medium.has_value());
            for (const auto& tx : nm->modules) {
                if (model::medium_of(tx) != model::Medium::Radio || tx.kind != netlab::model::ModuleKind::Transmitter)
                    continue;
                std::string mac, rx;
                for (const auto& cn : nm->connections)
                    if (cn.kind == netlab::model::ConnKind::Stream && cn.dst_module == tx.name) mac = cn.src_module;
                for (const auto& cn : nm->connections)
                    for (const auto& m : nm->modules)
                        if (cn.kind == netlab::model::ConnKind::Stream && cn.dst_module == mac && cn.src_module == m.name &&
                            model::medium_of(m) == model::Medium::Radio)
                            rx = m.name;
                auto port = wireless::attach_to_radio_medium(net, air, *medium, *nm, *inst, tx.name, rx, {});
                INFO((port ? std::string() : port.error()));
                REQUIRE(port.has_value());
            }
        }
        // Each transceiver is the reference's own object type with its channels under a
        // `channel` compound (finding K43), and none is a processor any more.
        for (const auto& m : nm->modules) {
            if (model::medium_of(m) == model::Medium::None) continue;
            const process::ObjId id = inst->module(m.name);
            const bool is_tx = m.kind == netlab::model::ModuleKind::Transmitter;
            if (model::medium_of(m) == model::Medium::Bus) {
                // A coax device's (since 2026-12-23): the bus objects, on no bus. What they do on
                // one is tests/test_coax_devices.cpp.
                REQUIRE(net.object(id).type == (is_tx ? process::ObjType::BusTx : process::ObjType::BusRx));
                REQUIRE(net.tap_of(id) == std::nullopt);
                ++(is_tx ? butx : burx);
                continue;
            }
            if (model::medium_of(m) == model::Medium::Radio) {
                // A WLAN device's (since 2026-12-24): the radio objects, with one channel each.
                REQUIRE(net.object(id).type == (is_tx ? process::ObjType::RaTx : process::ObjType::RaRx));
                const auto rc = net.attr(id, "channel");
                REQUIRE(rc.has_value());
                const auto& rch = net.object(std::get<process::ObjId>(*rc)).children;
                REQUIRE(rch.size() == 1);
                REQUIRE(net.object(rch[0]).type == (is_tx ? process::ObjType::RaTxCh : process::ObjType::RaRxCh));
                ++(is_tx ? ratx : rarx);
                continue;
            }
            REQUIRE(net.object(id).type == (is_tx ? process::ObjType::PtTx : process::ObjType::PtRx));
            const auto comp = net.attr(id, "channel");
            REQUIRE(comp.has_value());
            const auto& chans = net.object(std::get<process::ObjId>(*comp)).children;
            // As many channels as the document declares: one, or four on the four devices
            // tests/test_ptp_multichannel_devices.cpp runs linked.
            REQUIRE(chans.size() == static_cast<std::size_t>(model::channel_count(m)));
            for (const process::ObjId ch : chans)
                REQUIRE(net.object(ch).type == (is_tx ? process::ObjType::PtTxCh : process::ObjType::PtRxCh));
            // A device on its own has no link, which is why its token-ring MACs stay unconnected.
            REQUIRE(net.link_of(id) == std::nullopt);
            ++(is_tx ? pttx : ptrx);
        }
        // Instantiating is not the claim. The claim is that the device's own models run: begsim
        // reaches every module, the transceivers register their statistics, the statistic wires
        // the document describes deliver, and the run completes without the FSM engine aborting.
        // (The five coax devices were refused by name here until finding K72 closed: the
        // reference's coax MAC initialises in zero-delay steps that need the reference's order of
        // one instant, which is the kernel's since 2026-12-23. tests/test_coax_devices.cpp runs
        // all five on buses. The nine ATM devices were refused the same way, their layer waiting
        // for their switch at t = 0; tests/test_atm_devices.cpp runs three of them linked.)
        REQUIRE(net.run_until(SimTime::from_ms(10)));
        if (net.sim_ended()) ended.emplace_back(d.name, net.end_message());
        // Every transceiver registered the statistic its document's wires name. `add_out_statwire`
        // accepts a source statistic that matches nothing and the wire then carries no value, so
        // this is the check that the mapping produced live wiring and not a device that merely
        // constructs. Asked of the running modules, not of a table.
        for (const auto& m : nm->modules) {
            const auto med = model::medium_of(m);
            if (med == model::Medium::None) continue;
            const bool is_tx = m.kind == netlab::model::ModuleKind::Transmitter;
            // A bus receiver registers nothing: its carrier and collision state are the medium's.
            if (med == model::Medium::Bus && !is_tx) continue;
            const char* stat = med == model::Medium::Bus     ? "bus transmitter.busy"
                               : med == model::Medium::Radio ? (is_tx ? "radio transmitter.busy"
                                                                      : "radio receiver.received power (W)")
                               : is_tx                       ? "point-to-point transmitter.busy"
                                                             : "point-to-point receiver.busy";
            INFO("  module " << m.name << " statistic " << stat);
            CHECK(net.local_stat(inst->module(m.name), stat) != nullptr);
        }
        ++ran;
    }
    // Every buildable device with transceivers ran: tests/census.expected counts them off the
    // documents (netlab_census), and this counts them off the running modules. The history of the
    // figure is in node-models.md 2a.
    CHECK(ran == expected("run_with_transceivers"));
    // Which of them a model ended inside the 10 ms, and why.
    //
    // No device ends on our ip_arp_v4 any more: it reads our ip_dispatch's module data since
    // finding I23 closed (2026-12-25; 76 of the 188 devices this loop runs ended at t = 0 on it
    // until then, every one holding both). tests/test_ip_arp_devices.cpp is the D3 for them.
    //
    // No device ends on a neighbour-scoped search any more. Until finding K173 closed (2026-12-26)
    // the C shim's oms_pr_process_discover scoped such a search to the node and dropped the
    // reference's test that the found process's module is connected to the searching one
    // (utilities/oms/oms_pr.ex.c:473-497), so a search that the reference answers with one
    // neighbour found every match in the node and ended the run. The rule above names the devices
    // that held several matches, 24 on df06bc7d: the 18 four-port ATM gateways, the eight-port
    // DSLAM, four coax gateways holding one eth_mac_v2 and two or more ARPs, and the MANET gateway.
    // All 24 ended at t = 0 then; all 24 run now. DSLAM_atm8_ip8_adv was listed here until
    // 2026-12-25 as ended "by the reference's own code"; that reading missed the neighbour test.
    //
    // By the reference's own code, two: the token-ring and FDDI interface layers standing alone,
    // their MAC discovery finding no MAC process: the MAC registers only when its transmitter has
    // a link (ref/src/fddi_mac_v4.pr.c:4447-4460, ref/src/tr_mac_op_v2.pr.c:3077-3088) and the
    // interface ends the run on finding none (fddi_mac_interface.pr.c:516-535,
    // tr_mac_interface.pr.c:501-525); reference-findings.md, "Settled by a reading".
    std::map<std::string, std::string, std::less<>> got_ended(ended.begin(), ended.end());
    for (const auto& [name, why] : got_ended) UNSCOPED_INFO("ended: " << name << ": " << why);
    constexpr std::string_view kK173[] = {
        "None or more than one call control module attached to IPAL",
        "Found more than one IP Addr. Res. Protocol process registered in OMS PR.",
        "Either zero or several WLAN MAC interface processes found in the node.",
    };
    const auto on_k173 = [&](const std::string& why) {
        return std::any_of(std::begin(kK173), std::end(kK173),
                           [&why](std::string_view m) { return why.find(m) != std::string::npos; });
    };
    // The UMTS core network's six (tests/test_umts_devices.cpp) end at t = 0 when their GTP reads
    // no loopback address, so the two of them whose node holds several matches are counted apart.
    const auto umts = [](const std::string& name) { return name.rfind("umts_", 0) == 0; };
    for (const auto& name : k173) {
        if (umts(name)) continue;
        INFO("its node holds several matches of a neighbour-scoped search: " << name);
        CHECK(got_ended.count(name) == 0);  // K173
    }
    for (const auto& [name, why] : got_ended) {
        INFO(name << ": " << why);
        CHECK(why.find("module data record this model does not know") == std::string::npos);  // I23
        CHECK_FALSE(on_k173(why));                                                            // K173
    }
    // 24 on main. The devices the bulk import completed (the case below) add five, each named here:
    // the WLAN routers and the Mobile IP WLAN host that mobile_ip_reg_mgr made model-complete, whose
    // wlan_dispatch-created wlan_mac searches a node holding two or more ARPs (the third search
    // above). On the merge with K173's close (86158b6b) they run like the 24, which the two loops
    // above check by name: none of the 29 ends, and nothing ends on a K173 message.
    const auto& bulk_models = netlab::refport::bulk_model_names();
    std::vector<std::string> k173_bulk;
    for (const auto& name : k173)
        for (const auto& d : c.per_device)
            if (d.name == name && std::any_of(d.required.begin(), d.required.end(), [&](const std::string& r) {
                    return std::find(bulk_models.begin(), bulk_models.end(), r) != bulk_models.end();
                }))
                k173_bulk.push_back(name);
    for (const auto& name : k173_bulk) std::cout << "several matches of a neighbour-scoped search, bulk-completed: " << name << '\n';
    const auto k173_umts = static_cast<std::size_t>(std::count_if(k173.begin(), k173.end(), umts));
    CHECK(k173_umts == 2);  // umts_ggsn_atm8_ethernet8_slip8_adv, umts_sgsn_ethernet_atm9_slip_adv
    CHECK(k173.size() - k173_bulk.size() - k173_umts == 24);
    CHECK(k173_bulk == std::vector<std::string>{"mip_wlan_ethernet_slip4_adv", "wlan2_router_adv",
                                                 "wlan_ethernet_router_adv", "wlan_ethernet_slip4_adv",
                                                 "wlan_fddi2_tr2_router_adv"});
    // And the six UMTS devices, at t = 0 when the GTP finds no loopback address
    // (ref/src/umts_gtp.pr.c:3421): the documents' loopback rows are carried and not applied
    // (finding K181). test_umts_devices.cpp is their D3. Until finding K192 closed they ended one
    // step earlier, on UDP's port, which the GTP asked for before UDP's begsim had run.
    constexpr std::string_view kLoopbackEnd = "The IP address of the loopback interface cannot be read";
    const std::map<std::string, std::string, std::less<>> want_ended{
        {"fddi_station_adv", "either zero or several FDDI MAC processes found in the interface"},
        {"tr_station_adv", "Either zero or several Token Ring MAC processes found in the interface"},
        {"umts_ggsn_atm8_ethernet8_slip8_adv", std::string(kLoopbackEnd)},
        {"umts_ggsn_ethernet2_slip8_adv", std::string(kLoopbackEnd)},
        {"umts_ggsn_slip8_adv", std::string(kLoopbackEnd)},
        {"umts_sgsn_ethernet9_atm_slip_adv", std::string(kLoopbackEnd)},
        {"umts_sgsn_ethernet_atm9_slip_adv", std::string(kLoopbackEnd)},
        {"umts_sgsn_ethernet_atm_slip9_adv", std::string(kLoopbackEnd)},
    };
    CHECK(got_ended.size() == want_ended.size());
    for (const auto& [name, why] : want_ended) {
        INFO(name);
        REQUIRE(got_ended.count(name) == 1);
        CHECK(got_ended[name].find(why) != std::string::npos);
    }
    // The point-to-point and bus transmitter and receiver objects those devices hold between them
    // (the bus ones: the coax station's one port and the bridges' 2 + 4 + 8 + 16).
    CHECK(pttx == expected("pt_tx"));
    CHECK(ptrx == expected("pt_rx"));
    CHECK(butx == expected("bus_tx"));
    CHECK(burx == expected("bus_rx"));
    CHECK(ratx == expected("radio_tx"));
    CHECK(rarx == expected("radio_rx"));
}

// D3 for the two devices the resource tier made buildable is not "the run returned". Each carries
// a `cpu` module running the reference's oms_resource_manager, and what the reference's source
// says must hold after begsim is asserted of the running device:
//   * the manager ran its forced `Spawn` state once and is blocked in `Wait`
//     (utilities/oms/oms_resource_manager.pr.c:146-182);
//   * the oms_simple_cpu child it created registered ONE process on the node under protocol
//     "resource", type "CPU" (utilities/oms/oms_simple_cpu.pr.c:346-355), which is what
//     Oms_Resource_Handle_Get looks for (utilities/oms/oms_resource_support.ex.c:213-217);
//   * with a `resource handle` pointer in it, i.e. Oms_Resource_Handle_Create returned -- which it
//     does only with the `Resource Parameters` the model's attribute declarer built, since the
//     device document gives the module no attributes.
// D3 for the tutorial's `Plane` node, which the reference's own Plane completed (2026-12-23). Its
// one module runs refport/ref/src/Plane.pr.c: the forced `init` keeps the node's object id, and
// the process blocks in `wait` (:121-139). The .pr.m also asks for a regular interrupt every
// second, whose one action is refused here by name (refport/tests/test_plane.cpp runs that); this
// runs the device to just before it.
TEST_CASE("the tutorial's Plane device keeps its node and waits", "[devices][coverage]") {
    const auto& lib = load_library();
    const NodeModel* nm = nullptr;
    for (const auto* x : devices_of(lib))
        if (x->name == "Plane") nm = x;
    REQUIRE(nm != nullptr);
    process::Network net(process::NetworkConfig{});
    auto env = std::make_shared<apps::AppsEnv>();
    register_everything(net, env);
    auto inst = model::instantiate_device(net, *nm);
    REQUIRE(inst.has_value());
    REQUIRE(inst->modules.size() == 1);
    const process::ObjId plane = inst->module("plane");
    // Not the final run_until: that one runs the termination block, which frees the state block.
    REQUIRE(net.run_until(SimTime::from_ms(999), false));
    process::ProcessorModule* m = net.module(plane);
    REQUIRE(m != nullptr);
    process::Process* root = m->process(m->root());
    REQUIRE(root != nullptr);
    CHECK(root->engine().state_name() == "wait");
    CHECK(root->engine().invocations() == 1);  // begsim; the first regular interrupt is due at 1 s
    void* parent = root->svar("parent_id");
    REQUIRE(parent != nullptr);
    CHECK(static_cast<process::ObjId>(*static_cast<const int*>(parent)) == net.object(plane).parent);
}

// D3 for the two devices the reference's own ip_traf_gen completed (2026-12-23). Standing alone,
// with the model's default of no flows, its `init` registers it with IP and the process registry
// and it blocks in `wait` (refport/ref/src/ip_traf_gen.pr.c:418-447); nothing is sent, so no
// statistic of it is written. Since 2026-12-23 a flow runs (refport/tests/test_ip_traf_gen.cpp).
TEST_CASE("the two IP stations ip_traf_gen completed run it to its wait state", "[devices][coverage]") {
    const auto& lib = load_library();
    for (const char* name : {"ethernet_ip_station_adv", "ppp_ip_station_adv"}) {
        INFO(name);
        const NodeModel* nm = nullptr;
        for (const auto* x : devices_of(lib))
            if (x->name == name) nm = x;
        REQUIRE(nm != nullptr);
        process::Network net(process::NetworkConfig{});
        auto env = std::make_shared<apps::AppsEnv>();
        register_everything(net, env);
        ethernet::EthShared shared;
        ethernet::EthShared::install(net, shared);
        auto inst = model::instantiate_device(net, *nm);
        REQUIRE(inst.has_value());
        const process::ObjId tg = inst->module("traf_gen");
        REQUIRE(net.run_until(SimTime::from_seconds(1), false));
        CHECK(net.errors().empty());
        process::ProcessorModule* m = net.module(tg);
        REQUIRE(m != nullptr);
        process::Process* root = m->process(m->root());
        REQUIRE(root != nullptr);
        CHECK(root->engine().state_name() == "wait");
        CHECK(root->engine().invocations() == 1);
        const auto* sent = net.local_stat(tg, "IP Traffic Generator.Traffic Sent (packets/sec)");
        CHECK((sent == nullptr || sent->empty()));
    }
}

// D3 for the two workstations the reference's own Raw Packet Generator completed (2026-12-23).
// Standing alone, with the model's default of no arrival process, rpg_dispatcher registers, waits
// for the others to register, finds the node's one ip_encap_v4 through the process registry -- so
// it runs over IP, `mode` RpgC_Over_IP (ref/include/rpg.h:64, set at
// refport/ref/src/rpg_dispatcher.pr.c:557) -- spawns no rpg_mgr and blocks in `sink`, all at t = 0
// in four invocations. Had it found no ip_encap_v4 and no MAC, or two, the run would have ended
// with the model's own error (:540, :578). refport/tests/test_rpg.cpp runs an arrival process.
//
// Until 2026-12-25 the Ethernet workstation's run ended at t = 0 on our ip_arp_v4, which did not
// know the "module data" record our ip_dispatch publishes (finding I23, closed); both run on now.
TEST_CASE("the two RPG workstations run rpg_dispatcher over IP to its sink state", "[devices][coverage]") {
    const auto& lib = load_library();
    for (const char* name : {"ethernet_rpg_wkstn_adv", "ppp_rpg_wkstn_adv"}) {
        INFO(name);
        const NodeModel* nm = nullptr;
        for (const auto* x : devices_of(lib))
            if (x->name == name) nm = x;
        REQUIRE(nm != nullptr);
        process::Network net(process::NetworkConfig{});
        auto env = std::make_shared<apps::AppsEnv>();
        register_everything(net, env);
        ethernet::EthShared shared;
        ethernet::EthShared::install(net, shared);
        auto inst = model::instantiate_device(net, *nm);
        REQUIRE(inst.has_value());
        const process::ObjId rpg = inst->module("rpg");
        REQUIRE(net.run_until(SimTime::from_ms(999), false));
        CHECK(net.errors().empty());
        CHECK_FALSE(net.sim_ended());
        process::ProcessorModule* m = net.module(rpg);
        REQUIRE(m != nullptr);
        CHECK(m->live_processes() == 1);  // no row, no rpg_mgr
        process::Process* root = m->process(m->root());
        REQUIRE(root != nullptr);
        CHECK(root->engine().state_name() == "sink");
        CHECK(root->engine().invocations() == 4);
        const void* mode = root->svar("mode");
        REQUIRE(mode != nullptr);
        CHECK(*static_cast<const int*>(mode) == 1);  // RpgC_Over_IP
    }
}

// D3 for the two VPN configuration objects the reference's own ip_vpn_config completed
// (2026-12-23), `ip_vpn_config` and `IP VPN Config`, one module each. With the model's default of
// no tunnel, the process waits five times for IP at t = 0 and settles in `parse`, which has no
// transition (refport/ref/src/ip_vpn_config.pr.c:902-992); refport/tests/test_ip_vpn_config.cpp
// asserts what it publishes there.
TEST_CASE("the two VPN configuration objects run to their parse state", "[devices][coverage]") {
    const auto& lib = load_library();
    for (const char* name : {"ip_vpn_config", "IP VPN Config"}) {
        INFO(name);
        const NodeModel* nm = nullptr;
        for (const auto* x : devices_of(lib))
            if (x->name == name) nm = x;
        REQUIRE(nm != nullptr);
        REQUIRE(nm->modules.size() == 1);
        process::Network net(process::NetworkConfig{});
        auto env = std::make_shared<apps::AppsEnv>();
        register_everything(net, env);
        auto inst = model::instantiate_device(net, *nm);
        REQUIRE(inst.has_value());
        REQUIRE(inst->modules.size() == 1);
        const process::ObjId id = inst->modules[0].second;
        REQUIRE(net.run_until(SimTime::from_seconds(1), false));
        CHECK(net.errors().empty());
        process::ProcessorModule* m = net.module(id);
        REQUIRE(m != nullptr);
        process::Process* root = m->process(m->root());
        REQUIRE(root != nullptr);
        CHECK(root->engine().state_name() == "parse");
        CHECK(root->engine().invocations() == 6);
    }
}

// D3 for every device a bulk-imported model completed (sim/docs/bulk-import.md). Those models are
// SMOKE-TESTED ONLY: refport/tests/test_bulk_smoke.cpp runs each alone to its wait, and this runs
// each buildable device that names one for 10 ms, in its own Network, and requires that the run
// completes with no error and that nothing ended the simulation. It is the device-level form of
// the same claim and asserts nothing about what any of those models does. The devices with
// transceivers among them are run a second time, with their transceivers asked, by the case above.
TEST_CASE("every device a bulk-imported model completed runs 10 ms with no error", "[devices][coverage][bulk]") {
    const auto lib = load_library();
    const auto devices = devices_of(lib);
    const auto c = model::census(devices, product_models());
    const auto& bulk = netlab::refport::bulk_model_names();
    std::size_t ran = 0, via_radio = 0;
    for (const auto& d : c.per_device) {
        if (!d.buildable()) continue;
        if (std::none_of(d.required.begin(), d.required.end(), [&bulk](const std::string& r) {
                return std::find(bulk.begin(), bulk.end(), r) != bulk.end();
            }))
            continue;
        const NodeModel* nm = nullptr;
        for (const auto* x : devices)
            if (x->name == d.name) nm = x;
        REQUIRE(nm != nullptr);
        INFO("device " << d.name);
        // A device with a radio needs its radios on a medium before it runs, and the case above
        // does exactly that for every buildable device with transceivers, and accounts for how
        // each one ends (K173 among them): it is run there, and counted here.
        if (std::any_of(nm->modules.begin(), nm->modules.end(),
                        [](const auto& m) { return model::medium_of(m) == model::Medium::Radio; })) {
            std::cout << "bulk-completed, run with its radios by the transceiver case: " << d.name << '\n';
            ++via_radio;
            continue;
        }
        process::Network net(process::NetworkConfig{});
        auto env = std::make_shared<apps::AppsEnv>();
        register_everything(net, env);
        ethernet::EthShared shared;
        ethernet::EthShared::install(net, shared);
        auto inst = model::instantiate_device(net, *nm);
        REQUIRE(inst.has_value());
        CHECK(net.run_until(SimTime::from_ms(10), false).has_value());
        for (const auto& e : net.errors()) {
            INFO("error: " << e.message);
            CHECK(false);
        }
        CHECK_FALSE(net.sim_ended());
        ++ran;
    }
    std::cout << "bulk-completed devices run: " << ran << " here, " << via_radio << " with their radios above\n";
    CHECK(ran + via_radio == expected("bulk_devices_run"));
}

TEST_CASE("the devices oms_resource_manager completed run the reference's CPU",
          "[devices][coverage][resource]") {
    const auto& lib = load_library();
    const auto devices = devices_of(lib);
    for (const char* name : {"ethernet_lan_probe_adv", "tr_pkt_analyzer_adv"}) {
        INFO("device " << name);
        const NodeModel* nm = nullptr;
        for (const auto* x : devices)
            if (x->name == name) nm = x;
        REQUIRE(nm != nullptr);
        process::Network net(process::NetworkConfig{});
        auto env = std::make_shared<apps::AppsEnv>();
        register_everything(net, env);
        ethernet::EthShared shared;
        ethernet::EthShared::install(net, shared);
        auto inst = model::instantiate_device(net, *nm);
        REQUIRE(inst.has_value());
        const process::ObjId cpu = inst->module("cpu");
        REQUIRE(net.attr(cpu, "process model") == process::AttrValue{std::string("oms_resource_manager")});
        CHECK_FALSE(net.attr_exists(cpu, "Resource Parameters"));  // the document gave it none
        REQUIRE(net.run_until(SimTime::from_ms(10)));
        CHECK(net.attr_exists(cpu, "Resource Parameters"));        // the declarer did

        process::ProcessorModule* m = net.module(cpu);
        REQUIRE(m != nullptr);
        process::Process* root = m->process(m->root());
        REQUIRE(root != nullptr);
        CHECK(root->engine().state_name() == "Wait");
        CHECK(root->engine().invocations() == 1);

        const process::ObjId node = net.object(cpu).parent;
        const auto found = net.registry().discover(
            node, "",
            {{"protocol", process::AttrValue{std::string("resource")}},
             {"resource type", process::AttrValue{std::string("CPU")}}});
        REQUIRE(found.size() == 1);
        const auto entry = net.registry().entry(found.front());
        REQUIRE(entry.has_value());
        CHECK(entry->module == cpu);
        const auto handle = entry->pointers.find("resource handle");
        REQUIRE(handle != entry->pointers.end());
        CHECK(handle->second != nullptr);
    }
}

// ---- D3 for the devices the tail models completed (2026-12-22) ---------------------------------
// Each is one process from refport/src/refport_tail_models.cpp, the reference's own generated C.
// What each case asserts is what that model's source says it does; four of the six are
// configuration objects with one state and no traffic, and the cases say so rather than claim
// an exchange. The two jammers (`jam_pulsed_adv`, `jam_sb_adv`) are D1 and not D2: their radio
// transmitters are radios, which the transceiver mapping refuses by name (the case above).

namespace {
struct TailRun {
    process::ObjId module = process::kInvalidObjId;
    std::string state;
    std::uint64_t invocations = 0;
    bool ended = false;
    std::string end_message;
    std::vector<std::string> errors;
};
TailRun run_tail_device(const char* device, const char* module_name, const char* model, double seconds,
                        const std::function<void(process::Network&, process::ObjId)>& before,
                        const std::function<void(process::Network&, const TailRun&)>& after,
                        bool final = false) {
    const auto& lib = load_library();
    const NodeModel* nm = nullptr;
    for (const auto* x : devices_of(lib))
        if (x->name == device) nm = x;
    REQUIRE(nm != nullptr);
    process::Network net(process::NetworkConfig{});
    auto env = std::make_shared<apps::AppsEnv>();
    register_everything(net, env);
    auto inst = model::instantiate_device(net, *nm);
    REQUIRE(inst.has_value());
    TailRun r;
    r.module = inst->module(module_name);
    REQUIRE(net.attr(r.module, "process model") == process::AttrValue{std::string(model)});
    if (before) before(net, r.module);
    (void)net.run_until(SimTime::from_seconds(seconds), final);
    r.ended = net.sim_ended();
    r.end_message = net.end_message();
    for (const auto& e : net.errors()) r.errors.push_back(e.message);
    process::ProcessorModule* m = net.module(r.module);
    REQUIRE(m != nullptr);
    process::Process* root = m->process(m->root());
    REQUIRE(root != nullptr);
    r.state = std::string(root->engine().state_name());
    r.invocations = root->engine().invocations();
    if (after) after(net, r);
    return r;
}
}  // namespace

// oms_data_def's lookup, from the reference's utilities/oms/oms_data_def.ex.c in refport. Declared
// here rather than included: the header reaches vos.h, which C++ cannot compile, and the entry is
// only compared with null.
extern "C" void* oms_data_def_entry_access(const char* category_name, const char* entry_name);

namespace {
// What `fn` writes to standard output (file descriptor 1): starburst_end_sim_info's printf.
std::string tail_stdout(const std::function<void()>& fn) {
    const auto path = std::filesystem::temp_directory_path() /
                      ("netlab_cov_stdout_" + std::to_string(::getpid()) + ".txt");
    std::fflush(stdout);
    const int saved = ::dup(1);
    const int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    REQUIRE(saved >= 0);
    REQUIRE(fd >= 0);
    ::dup2(fd, 1);
    ::close(fd);
    fn();
    std::fflush(stdout);
    ::dup2(saved, 1);
    ::close(saved);
    std::ifstream in(path);
    std::stringstream ss;
    ss << in.rdbuf();
    std::filesystem::remove(path);
    return ss.str();
}
}  // namespace

TEST_CASE("the library devices the tail models completed run, and do what their model says",
          "[devices][coverage][tail]") {
    SECTION("test_flow_parameters: one state, begsim off, nothing ever enters it") {
        const auto r = run_tail_device("test_flow_parameters", "p_0", "test_flow_parameters", 1.0, {}, {});
        CHECK(r.errors.empty());
        CHECK(r.invocations == 0);
    }
    SECTION("lightweight_node: no_attributes ends the run at time zero, in the reference's words") {
        const auto r = run_tail_device("lightweight_node", "no_attrs", "no_attributes", 1.0, {}, {});
        CHECK(r.ended);
        CHECK(r.invocations == 1);
        CHECK(r.end_message.find("This network contains special nodes that do not support discrete event simulations.") !=
              std::string::npos);
    }
    SECTION("Reachability_Info_Config: publishes `RA Export Status` 0, the .pr.m's default") {
        std::optional<process::AttrValue> status;
        const auto r = run_tail_device(
            "Reachability_Info_Config", "attribute_definer", "at_attribute_definer", 1.0, {},
            [&](process::Network& net, const TailRun& t) {
                for (const auto& e : net.registry().entries_of(net.object(t.module).parent))
                    if (e.name == "Reachability Analysis" && e.module == t.module)
                        if (auto it = e.attrs.find("RA Export Status"); it != e.attrs.end()) status = it->second;
            });
        CHECK(r.errors.empty());
        CHECK(r.state == "Init");
        REQUIRE(status.has_value());
        CHECK(*status == process::AttrValue{0.0});
    }
    SECTION("Dist Outcome Visualizer: ten thousand outcomes of uniform (10, 100), its declared default") {
        std::size_t n = 0;
        double lo = 1e9, hi = -1e9;
        const auto r = run_tail_device("Dist Outcome Visualizer", "dist_source", "dist_source", 1.0, {},
                                       [&](process::Network& net, const TailRun& t) {
                                           if (const auto* s = net.local_stat(t.module, "Distribution.Distribution Outcomes", 0)) {
                                               n = s->size();
                                               for (const auto& x : *s) {
                                                   lo = std::min(lo, x.value);
                                                   hi = std::max(hi, x.value);
                                               }
                                           }
                                       });
        CHECK(r.errors.empty());
        CHECK(n == 10000);
        CHECK(lo >= 10.0);
        CHECK(hi < 100.0);
    }
    SECTION("PNNI Overload: with PNNI routing and no rows it reaches `Init` and schedules nothing") {
        // The simulation attribute is set because the model reads it uninitialised when it is
        // absent (finding K87 (a)).
        const auto r = run_tail_device("PNNI Overload", "overload_config", "pnni_overload_proc", 1.0,
                                       [](process::Network& net, process::ObjId) {
                                           net.set_sim_attr("ATM Dynamic Routing Protocol", process::AttrValue{std::int64_t{1}});
                                       },
                                       {});
        CHECK(r.errors.empty());
        CHECK(r.state == "Init");
        CHECK(r.invocations == 2);  // begsim into `wait`, its own self interrupt into `Init`
    }
    SECTION("Packet Discarder: alone, it runs INIT and waits for a packet") {
        // INIT makes the channel of each of its transmitters that is attached to a link infinitely
        // fast (ref/src/oms_packet_discarder.pr.c:150-160, the test at :153). Alone the device's
        // two transmitters are attached to none, so nothing changes; what it does with packets is
        // netlab_refport_tests [oms_packet_discarder].
        const auto r = run_tail_device("Packet Discarder", "pkt_dropper", "oms_packet_discarder", 1.0, {}, {});
        CHECK(r.errors.empty());
        CHECK(r.state == "WAIT");
        CHECK(r.invocations == 1);
    }
    // Round 2 (2026-12-23): five more, each the only model its device lacked.
    SECTION("oms_bgutil_attrib_definer_adv: publishes its background-traffic configuration in oms_data_def") {
        void* entry = nullptr;
        const auto r = run_tail_device("oms_bgutil_attrib_definer_adv", "bgutil_attr_def", "oms_bgutil_attr_definer",
                                       1.0, {}, [&](process::Network&, const TailRun&) {
                                           entry = oms_data_def_entry_access("Bgutil Traffic Config",
                                                                             "Bgutil Traffic Config");
                                       });
        CHECK(r.errors.empty());
        CHECK(r.state == "parse");
        CHECK(entry != nullptr);
    }
    SECTION("DOCSIS_Attribute_Config: registers as the profile object and publishes the profile tables") {
        bool registered = false;
        void* fallback = nullptr;
        void* pmd = nullptr;
        const auto r = run_tail_device(
            "DOCSIS_Attribute_Config", "attribute_definer", "docsis_attribute_definer", 1.0, {},
            [&](process::Network& net, const TailRun& t) {
                for (const auto& e : net.registry().entries_of(net.object(t.module).parent))
                    if (e.module == t.module)
                        if (auto it = e.attrs.find("protocol"); it != e.attrs.end())
                            registered = it->second == process::AttrValue{std::string("docsis_profile_attribute_object")};
                fallback = oms_data_def_entry_access("PHS Profiles", "DefaultPHS#");
                pmd = oms_data_def_entry_access("Physical Media Overhead Profiles", "Long Data Frames Overhead");
            });
        CHECK(r.errors.empty());
        CHECK(r.end_message.empty());
        CHECK(r.state == "parse");
        CHECK(registered);
        CHECK(fallback != nullptr);  // the entry the definer adds for a name no row has
        CHECK(pmd != nullptr);       // a declared default row
    }
    SECTION("smac_config: alone, it finds no SMART MAC module and ends the run in the reference's words") {
        // The search is init's exit executive (ref/src/smart_mac_config.pr.c:548-549), so the run
        // ends while the process is leaving `init`, after its one self interrupt.
        const auto r = run_tail_device("smac_config", "smac_config", "smart_mac_config", 1.0, {}, {});
        CHECK(r.ended);
        CHECK(r.end_message.find("No Smart MAC modules/nodes located in the network.") != std::string::npos);
        CHECK(r.state == "init");
        CHECK(r.invocations == 2);
    }
    SECTION("starburst_end_sim_info: prints its benchmark line at the end of the run") {
        // Elapsed time 0 (a run reads no wall clock), one executed event -- the endsim interrupt
        // itself, which the reference's count includes -- and the model's own rate of 0 for an
        // elapsed time of 0. Neither `bench_title` nor `net_name` is set, so the title is empty.
        TailRun r;
        const std::string out = tail_stdout([&] {
            r = run_tail_device("starburst_end_sim_info", "proc", "starburst_end_sim_info", 1.0, {}, {}, true);
        });
        CHECK(r.errors.empty());
        CHECK(r.invocations == 1);
        CHECK(out == "BENCHMARK\t\t0\t1\t0\n");
    }
    SECTION("Failure Recovery: oms_failrec reads its two empty schedules and waits in init") {
        // Its defaults (refport/src/ref_prm_defaults.inc): modeling Enabled, no node row, no link
        // row, no file. The init hands both compounds to oms_failrec_info_record_init, which
        // creates the run's schedule and asks for the animation probe -- the no-animation
        // kernel's OPC_ANIM_ANVID_NONE -- and schedules nothing (oms_failrec.pr.c:109-167,
        // oms_failrec_support.ex.c:80-95, :363-447). A row is run in refport's test_oms_failrec.cpp.
        const auto r = run_tail_device("Failure Recovery", "failrec", "oms_failrec", 10.0, {}, {});
        CHECK(r.errors.empty());
        CHECK_FALSE(r.ended);
        CHECK(r.state == "init");
        CHECK(r.invocations == 1);
    }
    SECTION("oms_buffer_pool_demo: three simple sources into the pool, each stream's delay recorded") {
        // The sources' declared defaults: a 1024-bit packet a second from 10 s. Each stream has a
        // buffer of its own and is served at `Byte Processing Rate` (10000 bytes a second), 12.8
        // ms a packet, well inside a second: so every packet is served on arrival, delay 0, and
        // ten arrive on each stream between 10 s and 19.5 s.
        std::vector<std::size_t> samples;
        double worst = -1.0;
        const auto r = run_tail_device("oms_buffer_pool_demo", "buffer_pool_demo", "oms_buffer_pool_demo", 19.5, {},
                                       [&](process::Network& net, const TailRun& t) {
                                           for (int k = 0; k < 3; ++k) {
                                               const auto* st = net.local_stat(t.module, "Strm Queuing Delay", k);
                                               samples.push_back(st ? st->size() : 0);
                                               if (st)
                                                   for (const auto& x : *st) worst = std::max(worst, x.value);
                                           }
                                       });
        INFO("samples " << samples[0] << " " << samples[1] << " " << samples[2] << ", worst " << worst);
        CHECK(r.errors.empty());
        CHECK(r.state == "wait");
        CHECK(samples == std::vector<std::size_t>{10, 10, 10});
        CHECK(worst == 0.0);
    }
}

// ---- D3 for the devices dhcp_mgr and server_mgr completed (2026-12-23) -------------------------
// Each holds a `dhcp` module running the reference's dhcp_mgr and a `CPU` module running its
// server_mgr (refport/src/refport_host_models.cpp), at the .pr.m's defaults, which no library
// device overrides. What is asserted is what those two sources say they do with them: dhcp_mgr
// reads both statuses off, creates no child and idles (ref/src/dhcp_mgr.pr.c:201-205, :219);
// server_mgr creates its oms_simple_cpu (ref/src/server_mgr.pr.c:2837), yields once to its own
// self interrupt, and in `register` publishes itself with "server process function" = "manager"
// (:289-291), while the child publishes the CPU as protocol "resource". The rest of each device --
// IP, TCP, the applications -- runs too, and the run must finish without an error. The two coax
// hosts, which hold the reference's eth_mac_v2, are a case of their own: they were refused under
// the order of one instant by source module (finding K83) until finding K72 closed.
namespace {
const std::vector<std::string> kHostDevices = {
    "Host_adv",           "ethernet_ace_wkstn_adv", "ethernet_cache_server_adv", "ethernet_printer_adv",
    "ethernet_server_adv", "ethernet_wkstn_adv",    "fddi_cache_server_adv",     "fddi_server_adv",
    "fddi_wkstn_adv",     "ppp_ace_wkstn_adv",      "ppp_printer_adv",           "ppp_server_adv",
    "ppp_wkstn_adv",      "tr_printer_adv",         "tr_server_adv",             "tr_wkstn_adv"};
const std::vector<std::string> kCoaxHostDevices = {"ethcoax_server_adv", "ethcoax_wkstn_adv"};

void check_host_device(const std::string& device) {
    INFO("device " << device);
    const auto& lib = load_library();
    const NodeModel* nm = nullptr;
    for (const auto* x : devices_of(lib))
        if (x->name == device) nm = x;
    REQUIRE(nm != nullptr);
    process::Network net(process::NetworkConfig{});
    auto env = std::make_shared<apps::AppsEnv>();
    register_everything(net, env);
    ethernet::EthShared shared;
    ethernet::EthShared::install(net, shared);
    auto inst = model::instantiate_device(net, *nm);
    REQUIRE(inst.has_value());
    process::ObjId dhcp = process::kInvalidObjId, cpu = process::kInvalidObjId;
    for (const auto& [name, id] : inst->modules) {
        const auto pm = net.attr(id, "process model");
        if (pm == process::AttrValue{std::string("dhcp_mgr")}) dhcp = id;
        if (pm == process::AttrValue{std::string("server_mgr")}) cpu = id;
    }
    REQUIRE(dhcp != process::kInvalidObjId);
    REQUIRE(cpu != process::kInvalidObjId);
    const auto ran = net.run_until(SimTime::from_seconds(1));
    std::string errs;
    for (const auto& e : net.errors()) errs += e.message + " | ";
    INFO("errors: " << errs);
    REQUIRE(ran.has_value());
    CHECK(net.errors().empty());
    const auto state_of = [&](process::ObjId id) {
        process::ProcessorModule* m = net.module(id);
        REQUIRE(m != nullptr);
        return std::pair{std::string(m->process(m->root())->engine().state_name()), m->live_processes()};
    };
    CHECK(state_of(dhcp) == std::pair{std::string("Idle"), std::size_t{1}});
    CHECK(state_of(cpu) == std::pair{std::string("register"), std::size_t{2}});
    bool manager = false, resource = false;
    for (const auto& e : net.registry().entries_of(net.object(cpu).parent)) {
        if (e.module != cpu) continue;
        const auto f = e.attrs.find("server process function");
        if (f != e.attrs.end() && f->second == process::AttrValue{std::string("manager")}) manager = true;
        const auto p = e.attrs.find("protocol");
        if (p != e.attrs.end() && p->second == process::AttrValue{std::string("resource")}) resource = true;
    }
    CHECK(manager);
    CHECK(resource);
}
}  // namespace

TEST_CASE("the devices dhcp_mgr and server_mgr completed run them as their sources say",
          "[devices][coverage][host]") {
    for (const auto& d : kHostDevices) check_host_device(d);
}

TEST_CASE("the two coax hosts dhcp_mgr and server_mgr completed run them as their sources say",
          "[devices][coverage][host][coax]") {
    for (const auto& d : kCoaxHostDevices) check_host_device(d);
}

// ---- two library devices joined by a link (finding K43) ----------------------------------------

TEST_CASE("a link between two library devices is what each port's MAC finds", "[devices][coverage][transceiver][links]") {
    const auto& lib = load_library();
    const auto devices = devices_of(lib);
    const NodeModel* nm = nullptr;
    for (const auto* x : devices)
        if (x->name == "tr2_switch_adv") nm = x;
    REQUIRE(nm != nullptr);

    process::Network net(process::NetworkConfig{});
    auto env = std::make_shared<apps::AppsEnv>();
    register_everything(net, env);
    ethernet::EthShared shared;
    ethernet::EthShared::install(net, shared);
    auto a = model::instantiate_device(net, *nm, "sw_a");
    auto b = model::instantiate_device(net, *nm, "sw_b");
    REQUIRE(a.has_value());
    REQUIRE(b.has_value());
    process::LinkAttrs la;
    la.data_rate = 1.6e7;
    la.delay = SimTime::from_us(1);
    const auto lk = net.add_link("a0_b0", process::LinkEnds{a->module("phy_tx_0"), a->module("phy_rx_0"),
                                                             b->module("phy_tx_0"), b->module("phy_rx_0")}, la);
    REQUIRE(lk.has_value());

    using V = std::vector<process::ObjId>;
    const auto out = process::TopoAssoc::Out;
    // The reference's walk, tr/tr_mac_op_v2.pr.c:3074-3077 and :2534-2540, over the library's own
    // wiring: port 0's MAC reaches its transmitter, the link, the far receiver and the far MAC.
    CHECK(net.associations(a->module("mac_0"), out, process::ObjType::PtTx) == V{a->module("phy_tx_0")});
    CHECK(net.associations(a->module("phy_tx_0"), out, process::ObjType::MetaLink) == V{*lk});
    CHECK(net.associations(*lk, out, process::ObjType::PtRx) == V{a->module("phy_rx_0"), b->module("phy_rx_0")});
    CHECK(net.associations(b->module("phy_rx_0"), out, process::ObjType::MetaQps) == V{b->module("mac_0")});
    CHECK(net.connections(a->node, b->node, process::ObjType::MetaLink) == V{*lk});
    // Port 1 of each device has no link and is still the unconnected port.
    CHECK(net.associations(a->module("mac_1"), out, process::ObjType::PtTx) == V{a->module("phy_tx_1")});
    CHECK(net.associations(a->module("phy_tx_1"), out, process::ObjType::MetaLink).empty());
    // This case builds and asks; it does not run. The cases tagged [tr][links] at the end of this
    // file run these devices on this link.
}

TEST_CASE("a frame reaches a library hub through its own receiver", "[devices][coverage][transceiver]") {
    const auto& lib = load_library();
    const NodeModel* hub = nullptr;
    for (const auto* nm : devices_of(lib))
        if (nm->name == "ethernet4_hub_adv") hub = nm;
    REQUIRE(hub != nullptr);

    process::Network net(process::NetworkConfig{});
    ethernet::register_models(net);
    ethernet::EthShared shared;
    ethernet::EthShared::install(net, shared);
    auto inst = model::instantiate_device(net, *hub);
    REQUIRE(inst.has_value());

    // The device has no link, so the test plays the far end of port 0: a source feeding the
    // receiver, which is what a point-to-point transmitter at the other end of a link does.
    // Nothing of the device itself is changed or bypassed.
    const auto feeder = *net.add_node("feeder");
    process::ModuleAttrs src{};
    src.process_model = "simple_source";
    const auto source = *net.add_module(feeder, "source", process::ModuleKind::Processor, src);
    net.set_attr(source, "Start Time", process::AttrValue{0.001});
    net.set_attr(source, "Stop Time", process::AttrValue{0.0015});
    REQUIRE(net.add_stream(source, inst->module("hub_rx0"),
                           process::StreamAttrs{0, 0, SimTime{}, process::IntrptMethod::Scheduled}));
    REQUIRE(net.run_until(SimTime::from_ms(5)));

    // THE POINT OF THIS CASE. The document's statistic wire names
    // `[0].point-to-point receiver.busy`, and `add_out_statwire` accepts a source statistic that
    // matches nothing, building a wire that carries no value - the hub reads exactly this wire to
    // learn a port is receiving, so a dead one is a device that instantiates and does not work.
    // Asking the live module settles it: the statistic exists under the name the wire uses, so the
    // `[0].` channel prefix is stripped correctly and the wire is real.
    const auto* busy = net.local_stat(inst->module("hub_rx0"), "point-to-point receiver.busy");
    REQUIRE(busy != nullptr);
    CHECK_FALSE(busy->empty());  // it moved: the frame was received and timed
    CHECK(net.local_stat(inst->module("hub_tx0"), "point-to-point transmitter.busy") != nullptr);
    // The hub counted the frame, which means the wire's Stat interrupt reached it and it left
    // `wait`. What it does NOT do is repeat the frame: `ethernet_hub_v2` repeats to the clients it
    // discovers behind its ports at init, and a device instantiated on its own has none - see
    // sim/docs/node-models.md 2a, "what exercising one device can and cannot show".
    const auto* received = net.local_stat(inst->module("hub"), "Ethernet.Traffic Received (packets/sec)");
    REQUIRE(received != nullptr);
    CHECK_FALSE(received->empty());
}

// ---- D3 for the four token-ring hubs ------------------------------------------------------------
// A hub on its own shows nothing: it has no clients. So each library hub is given three, on its
// first, second and LAST port, by real duplex links to its own transceivers, and every port
// between stays unconnected. The stations are the test's; the hub, its wiring, its transceivers
// and its process model (the reference's tr_hub_proc, refport/ref/src/tr_hub_proc.pr.c) are the
// library's and nothing of them is changed or bypassed.

namespace {

struct HubArrival {
    int port = -1;
    std::int64_t at_ns = -1, src = -1, bits = -1;
    bool operator==(const HubArrival&) const = default;
};
std::ostream& operator<<(std::ostream& os, const HubArrival& a) {
    return os << "{port " << a.port << " at " << a.at_ns << " ns, src " << a.src << ", " << a.bits << " bits}";
}
std::map<process::ObjId, int> g_hub_port_of;
std::string g_hub_format;  // the frame a client sends; empty for an unformatted packet
std::vector<HubArrival> g_hub_arrivals;

// A station reduced to what the hub needs of one: it sends one frame carrying its own address at
// (port index + 1) ms, and records what it is handed.
class HubClient final : public process::Process {
public:
    const process::FsmDef& fsm() const override {
        static const process::FsmDef def = [] {
            process::FsmDef d;
            d.model = "test_tr_hub_client";
            d.initial = "init";
            d.states = {{"init", true, "init", "", "schedule the send"}, {"idle", false, "", "act", "send or record"}};
            d.transitions = {{"init", "idle", "default", "", "tr_0"}, {"idle", "idle", "default", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(process::Binder& b) override {
        b.exec("init", &HubClient::init);
        b.exec("act", &HubClient::act);
    }

private:
    void init() {
        const int port = g_hub_port_of.at(*process::kp::op_id_self());
        REQUIRE(process::kp::op_intrpt_schedule_self(1e-3 * (order(port) + 1), 0).has_value());
    }
    // 0, 1, 2 for the first, second and last port.
    static int order(int port) { return port < 2 ? port : 2; }
    void act() {
        const int port = g_hub_port_of.at(*process::kp::op_id_self());
        const process::Interrupt& in = intrpt();
        if (in.type == process::IntrptType::Self) {
            auto pk = g_hub_format.empty() ? process::kp::op_pk_create(0) : process::kp::op_pk_create_fmt(g_hub_format);
            REQUIRE(pk.has_value());
            if (!g_hub_format.empty())
                REQUIRE(process::kp::op_pk_nfd_set(*pk, "src_addr", packet::Value{std::int64_t{100 + port}}));
            REQUIRE(process::kp::op_pk_total_size_set(*pk, 16000));
            REQUIRE(process::kp::op_pk_send(std::move(*pk), 0));
        } else if (in.type == process::IntrptType::Stream) {
            auto pk = process::kp::op_pk_get(in.strm);
            REQUIRE(pk.has_value());
            g_hub_arrivals.push_back({port, (process::kp::op_sim_time()->ps() + 500) / 1000,
                                      g_hub_format.empty() ? -1 : *process::kp::op_pk_nfd_get_int64(*pk, "src_addr"),
                                      static_cast<std::int64_t>(*process::kp::op_pk_total_size_get(*pk))});
            (void)process::kp::op_pk_destroy(*pk);
        }
    }
};

}  // namespace

TEST_CASE("each library token-ring and FDDI hub passes a frame from one client to the next connected port",
          "[devices][coverage][transceiver][tr_hub][fddi_hub]") {
    const auto& lib = load_library();
    const auto devices = devices_of(lib);
    // The library's own names: the two smaller hubs call the process `tr_hub` and number their
    // ports with one digit, the two larger call it `hub` and use two.
    // The FDDI hubs are the same shape and are run the same way. FDDI has no frame format of the
    // product's yet, and the hub reads one field of a frame, `src_addr`
    // (fddi_hub_proc.pr.c:181), so its clients send a frame the test declares with that field.
    struct HubDevice {
        const char* name;
        int ports;
        const char* process;
        int digits;
        const char* model;
        const char* group;
        const char* format;
    };
    const HubDevice hubs[] = {{"tr4_hub_adv", 4, "tr_hub", 1, "tr_hub_proc", "Token Ring", "tr_mac_fr"},
                              {"tr8_hub_adv", 8, "tr_hub", 1, "tr_hub_proc", "Token Ring", "tr_mac_fr"},
                              {"tr16_hub_adv", 16, "hub", 2, "tr_hub_proc", "Token Ring", "tr_mac_fr"},
                              {"tr32_hub_adv", 32, "hub", 2, "tr_hub_proc", "Token Ring", "tr_mac_fr"},
                              {"fddi4_hub_adv", 4, "hub", 1, "fddi_hub_proc", "FDDI", "test_fddi_fr"},
                              {"fddi8_hub_adv", 8, "hub", 1, "fddi_hub_proc", "FDDI", "test_fddi_fr"},
                              {"fddi16_hub_adv", 16, "hub", 2, "fddi_hub_proc", "FDDI", "test_fddi_fr"},
                              {"fddi32_hub_adv", 32, "hub", 2, "fddi_hub_proc", "FDDI", "test_fddi_fr"}};
    for (const auto& [name, ports, process_name, digits, model_name, group, format] : hubs) {
        INFO("device " << name);
        const NodeModel* nm = nullptr;
        for (const auto* x : devices)
            if (x->name == name) nm = x;
        REQUIRE(nm != nullptr);
        g_hub_port_of.clear();
        g_hub_arrivals.clear();
        g_hub_format = format;

        process::Network net(process::NetworkConfig{});
        auto env = std::make_shared<apps::AppsEnv>();
        register_everything(net, env);
        REQUIRE(net.formats().add(packet::FormatDef{"test_fddi_fr", {packet::FieldDef::int64_("src_addr", 64)}}));
        REQUIRE(net.models().add("test_tr_hub_client",
                                 [] { return std::unique_ptr<process::Process>(std::make_unique<HubClient>()); }));
        auto inst = model::instantiate_device(net, *nm);
        REQUIRE(inst.has_value());
        const process::ObjId hub = inst->module(process_name);
        const auto port_name = [digits](const char* stem, int port) {
            std::string n = std::to_string(port);
            if (digits == 2 && n.size() == 1) n.insert(0, "0");
            return stem + n;
        };
        REQUIRE(net.attr(hub, "process model") == process::AttrValue{std::string(model_name)});

        process::LinkAttrs la;
        la.data_rate = 1.6e7;
        la.delay = SimTime::from_us(1);
        const int last = ports - 1;
        for (int port : {0, 1, last}) {
            const std::string n = std::to_string(port);
            const process::ObjId node = *net.add_node("client" + n);
            process::ModuleAttrs a{};
            a.process_model = "test_tr_hub_client";
            const process::ObjId mac = *net.add_module(node, "mac", process::ModuleKind::Processor, a);
            g_hub_port_of[mac] = port;
            // The hub reads each client's address from the first row of its "MAC Parameters"
            // (tr_hub_proc.pr.c:158-166).
            const process::ObjId row = *net.add_row(*net.add_compound(mac, "MAC Parameters"));
            net.set_attr(row, "Address", process::AttrValue{std::int64_t{100 + port}});
            // The client's transceivers run what the hub's own do: the model the mapping gave the
            // library's point-to-point transmitter and receiver.
            a.process_model = std::get<std::string>(*net.attr(inst->module(port_name("port_tx", 0)), "process model"));
            const auto tx_r = net.add_module(node, "pt_0", process::ModuleKind::PtTx, a);
            a.process_model = std::get<std::string>(*net.attr(inst->module(port_name("port_rx", 0)), "process model"));
            const auto rx_r = net.add_module(node, "pr_0", process::ModuleKind::PtRx, a);
            REQUIRE(tx_r.has_value());
            REQUIRE(rx_r.has_value());
            const process::ObjId tx = *tx_r, rx = *rx_r;
            net.set_attr(tx, "data rate", process::AttrValue{1.6e7});
            net.set_attr(rx, "data rate", process::AttrValue{1.6e7});
            REQUIRE(net.add_stream(mac, tx, process::StreamAttrs{.src_index = 0, .dest_index = 0}).has_value());
            REQUIRE(net.add_stream(rx, mac, process::StreamAttrs{.src_index = 0, .dest_index = 0}).has_value());
            REQUIRE(net.add_link("l" + n,
                                 process::LinkEnds{tx, rx, inst->module(port_name("port_tx", port)),
                                                   inst->module(port_name("port_rx", port))},
                                 la)
                        .has_value());
        }
        REQUIRE(net.run_until(SimTime::from_ms(20)));
        for (const auto& e : net.errors()) UNSCOPED_INFO("error: " << e.message);
        CHECK(net.errors().empty());

        // tr_hub_proc.pr.c:579-611: the port after the one a frame came in on, or the first after
        // it that has a link, wrapping at the last. Port 0's frame goes to port 1; port 1's passes
        // every unconnected port to the last one; the last port's wraps to port 0. The hub hands a
        // frame to the far module in the instant it has it (op_pk_deliver at :600, transmission
        // efficiency being the default of ref/src/tr_support.ex.c:36-84), so a hop is the 1 us of
        // the link and the time the hub's own receiver takes over the frame: 16000 bits at the
        // link's 16 Mbit/s, 1 ms. The library's hub transceivers state no rate of their own --
        // none of the 120 across the four token-ring devices does -- and take the link's
        // (Network::add_link). Before that reached this branch the same line pinned 160 us, the
        // receiver model's 100 Mbit/s default.
        const std::int64_t hop = 1'000'000 + 1'000;
        CHECK(g_hub_arrivals == std::vector<HubArrival>{{1, 1'000'000 + hop, 100, 16000},
                                                        {last, 2'000'000 + hop, 101, 16000},
                                                        {0, 3'000'000 + hop, 100 + last, 16000}});
        // :197-202 and :256-273: each frame entered the ring at this hub, so each is counted, and
        // the count returns to zero one frame time later.
        const auto* pps = net.local_stat(hub, std::string(group) + ".Traffic Forwarded (packets/sec)");
        REQUIRE(pps != nullptr);
        REQUIRE(pps->size() == 6);
        for (std::size_t i = 0; i < 6; ++i) CHECK((*pps)[i].value == (i % 2 == 0 ? 1.0 : 0.0));
    }
}

// ---- the six telecom devices --------------------------------------------------------------------
// Each is one process, `telecom_switch`, between point-to-point trunks, and that process is
// EMPTY in the reference: one state, no executives (refport/ref/src/telecom_switch.pr.c:109-128).
// The devices exist for the reference's pricing views. So there is no exchange to assert and
// this case does not pretend to one: what it shows is that a frame sent down a link into a
// library telecom device reaches the device's process through the device's own receiver and
// stream, and that the process, as in the reference, does nothing with it.

TEST_CASE("each library telecom device takes a frame in through its own receiver and does nothing with it",
          "[devices][coverage][transceiver][telecom_switch]") {
    const auto& lib = load_library();
    const auto devices = devices_of(lib);
    const std::pair<const char*, const char*> telecom[] = {
        {"telecom_cell_site", "trunk"}, {"telecom_mux", "trunk"}, {"telecom_optical_amp", "p"},
        {"telecom_pbx", "trunk"},       {"telecom_switch", "trunk"}, {"telecom_wireless_node", "trunk"}};
    for (const auto& [name, stem] : telecom) {
        INFO("device " << name);
        const NodeModel* nm = nullptr;
        for (const auto* x : devices)
            if (x->name == name) nm = x;
        REQUIRE(nm != nullptr);
        g_hub_port_of.clear();
        g_hub_arrivals.clear();
        g_hub_format.clear();

        process::Network net(process::NetworkConfig{});
        auto env = std::make_shared<apps::AppsEnv>();
        register_everything(net, env);
        REQUIRE(net.models().add("test_tr_hub_client",
                                 [] { return std::unique_ptr<process::Process>(std::make_unique<HubClient>()); }));
        auto inst = model::instantiate_device(net, *nm);
        REQUIRE(inst.has_value());
        const process::ObjId sw = inst->module("tcom_sw");
        REQUIRE(net.attr(sw, "process model") == process::AttrValue{std::string("telecom_switch")});
        const process::ObjId dev_tx = inst->module(std::string(stem) + "t_0");
        const process::ObjId dev_rx = inst->module(std::string(stem) + "r_0");

        const process::ObjId node = *net.add_node("client");
        process::ModuleAttrs a{};
        a.process_model = "test_tr_hub_client";
        const process::ObjId mac = *net.add_module(node, "mac", process::ModuleKind::Processor, a);
        g_hub_port_of[mac] = 0;
        a.process_model = std::get<std::string>(*net.attr(dev_tx, "process model"));
        const auto tx = net.add_module(node, "pt_0", process::ModuleKind::PtTx, a);
        a.process_model = std::get<std::string>(*net.attr(dev_rx, "process model"));
        const auto rx = net.add_module(node, "pr_0", process::ModuleKind::PtRx, a);
        REQUIRE(tx.has_value());
        REQUIRE(rx.has_value());
        REQUIRE(net.add_stream(mac, *tx, process::StreamAttrs{.src_index = 0, .dest_index = 0}).has_value());
        REQUIRE(net.add_stream(*rx, mac, process::StreamAttrs{.src_index = 0, .dest_index = 0}).has_value());
        process::LinkAttrs la;
        la.data_rate = 1.544e6;
        la.delay = SimTime::from_us(1);
        REQUIRE(net.add_link("l0", process::LinkEnds{*tx, *rx, dev_tx, dev_rx}, la).has_value());
        REQUIRE(net.run_until(SimTime::from_ms(20)));
        CHECK(net.errors().empty());

        // The device's own receiver took the frame in...
        const auto* busy = net.local_stat(dev_rx, "point-to-point receiver.busy");
        REQUIRE(busy != nullptr);
        CHECK(busy->size() == 3);  // 0 at the start, 1 while the frame arrives, 0 after
        // ...and handed it to the process: the start of the run and one stream interrupt, each
        // ending in `init`, which is all the model has.
        process::ProcessorModule* m = net.module(sw);
        REQUIRE(m != nullptr);
        process::Process* root = m->process(m->root());
        REQUIRE(root != nullptr);
        CHECK(root->engine().state_name() == "init");
        CHECK(root->engine().invocations() == 2);
        // Nothing comes back, and nothing left on the paired transmitter.
        CHECK(g_hub_arrivals.empty());
        const auto* sent = net.local_stat(dev_tx, "point-to-point transmitter.busy");
        REQUIRE(sent != nullptr);
        CHECK(sent->size() == 1);  // the 0 written at the start and nothing since
    }
}

// ---- token-ring library devices on links -------------------------------------------------------
namespace {

// What one run of a token-ring LAN of library devices left behind, in a form two runs can be
// compared by.
struct TrLanResult {
    bool ok = false, ended = false;
    std::string end_message;
    std::vector<std::string> errors;
    // per station, in station order: the sink's End-to-End Delay samples as (time ns, delay ns)
    std::vector<std::vector<std::pair<std::int64_t, std::int64_t>>> delivered;
    // per bridge, in bridge order
    struct Bridge {
        std::int64_t address = 0;
        bool root = false;
        int root_port = 0;
        double root_path_cost = 0;
        std::uint64_t bpdus_sent = 0, bpdus_received = 0;
        std::vector<int> port_cost, port_state;  // by port number
        std::vector<std::int64_t> port_address;
        bool operator==(const Bridge&) const = default;
    };
    std::vector<Bridge> bridges;
    std::vector<std::string> mac_states;  // every tr_mac_op_v2 of every device, in creation order
    bool operator==(const TrLanResult&) const = default;
};

struct TrLanCfg {
    std::string bridge = "tr2_switch_adv";
    bool bridges = true;   // false: the two stations are joined to each other by one link
    // with bridges and stations: 0 = st_a - sw_a - sw_b - st_b, 1 = st_a - sw_a - sw_b (st_b on no
    // link), 2 = st_a - sw_a alone (sw_b and st_b on no link)
    int shape = 0;
    bool two_links = false;  // without stations: both ports of each bridge joined to the other's
    std::size_t port = 1;    // which port of each bridge the bridge-to-bridge link joins, in document order
    bool stations = true;
    // true: each MAC carries the `MAC Parameters` row its node model gives it; false: the row is
    // taken out of the documents, and every MAC has its model's own default, a host's
    bool node_model_rows = true;
    // "high dest address" of each station's tr_mac_interface; -2 is the model's default, "Maximum
    // Dest Address"
    std::int64_t high_dest = -2;
    // the station device, and the name its document gives the module between source and MAC
    std::string station = "tr_station_adv";
    std::string station_intf = "tr_mac_interface";
    double rate = 1.6e7;
    double until = 2.0;
    std::uint32_t partitions = 1, threads = 1;
};

// st_a -- [port 0] sw_a [port 1] -- [port 1] sw_b [port 0] -- st_b, every node a library device
// instantiated from its own document, every link a 16 Mbit/s duplex link of 1 us. Each station's
// source is configured the way a user would: one 1000-bit packet every 10 ms from t = 0.5 s.
// Nothing else is set; in particular no address, ring, mode or bridge parameter.
TrLanResult run_tr_lan(const TrLanCfg& c) {
    TrLanResult out;
    auto lib = load_library();
    if (!c.node_model_rows)
        for (auto& doc : lib)
            for (auto& nm : doc.node_models)
                for (auto& m : nm.modules)
                    std::erase_if(m.attrs, [](const model::NamedValue& nv) { return nv.name == "MAC Parameters"; });
    const NodeModel* bridge = nullptr;
    const NodeModel* station = nullptr;
    for (const auto* x : devices_of(lib)) {
        if (x->name == c.bridge) bridge = x;
        if (x->name == c.station) station = x;
    }
    REQUIRE(bridge != nullptr);
    REQUIRE(station != nullptr);

    process::NetworkConfig nc{};
    nc.partitions = c.partitions;
    nc.threads = c.threads;
    process::Network net(nc);
    auto env = std::make_shared<apps::AppsEnv>();
    register_everything(net, env);
    ethernet::EthShared shared;
    ethernet::EthShared::install(net, shared);

    std::vector<model::DeviceInstance> sw, st;
    if (c.bridges)
        for (const char* n : {"sw_a", "sw_b"}) {
            auto d = model::instantiate_device(net, *bridge, n);
            REQUIRE(d.has_value());
            sw.push_back(*d);
        }
    if (c.stations)
        for (const char* n : {"st_a", "st_b"}) {
            auto d = model::instantiate_device(net, *station, n);
            REQUIRE(d.has_value());
            net.set_attr(d->module("bursty_gen"), "Start Time", process::AttrValue{std::string("constant (0.5)")});
            net.set_attr(d->module("bursty_gen"), "ON State Time", process::AttrValue{std::string("constant (1000)")});
            net.set_attr(d->module("bursty_gen"), "OFF State Time", process::AttrValue{std::string("constant (0)")});
            net.set_attr(d->module("bursty_gen"), "Interarrival Time", process::AttrValue{std::string("constant (0.01)")});
            net.set_attr(d->module("bursty_gen"), "Packet Size", process::AttrValue{std::string("constant (125)")});
            if (c.high_dest != -2)
                net.set_attr(d->module(c.station_intf), "high dest address", process::AttrValue{c.high_dest});
            st.push_back(*d);
        }
    // A device's ports, in the order its document lists its transmitters and receivers.
    const auto ports = [](const NodeModel& nm, const model::DeviceInstance& d) {
        std::vector<std::pair<process::ObjId, process::ObjId>> p;
        std::vector<process::ObjId> tx, rx;
        for (const auto& m : nm.modules) {
            if (m.kind == netlab::model::ModuleKind::Transmitter) tx.push_back(d.module(m.name));
            if (m.kind == netlab::model::ModuleKind::Receiver) rx.push_back(d.module(m.name));
        }
        REQUIRE(tx.size() == rx.size());
        for (std::size_t i = 0; i < tx.size(); ++i) p.emplace_back(tx[i], rx[i]);
        return p;
    };
    process::LinkAttrs la;
    la.data_rate = c.rate;
    la.delay = SimTime::from_us(1);
    if (c.bridges) {
        const auto pa = ports(*bridge, sw[0]);
        const auto pb = ports(*bridge, sw[1]);
        REQUIRE(pa.size() >= 2);
        REQUIRE(pa.size() > c.port);
        const std::size_t k = c.port;
        if (!(c.stations && c.shape == 2))
            REQUIRE(net.add_link("a_b", process::LinkEnds{pa[k].first, pa[k].second, pb[k].first, pb[k].second}, la).has_value());
        if (c.two_links)  // a second link between the same two bridges: two rings, and a loop
            REQUIRE(net.add_link("a_b2", process::LinkEnds{pa[0].first, pa[0].second, pb[0].first, pb[0].second}, la).has_value());
        if (c.stations) {
            const auto sa = ports(*station, st[0]);
            const auto sb = ports(*station, st[1]);
            REQUIRE(net.add_link("sta_a", process::LinkEnds{sa[0].first, sa[0].second, pa[0].first, pa[0].second}, la).has_value());
            if (c.shape == 0)
                REQUIRE(net.add_link("stb_b", process::LinkEnds{sb[0].first, sb[0].second, pb[0].first, pb[0].second}, la).has_value());
        }
    } else {
        const auto sa = ports(*station, st[0]);
        const auto sb = ports(*station, st[1]);
        REQUIRE(net.add_link("sta_stb", process::LinkEnds{sa[0].first, sa[0].second, sb[0].first, sb[0].second}, la).has_value());
    }

    out.ok = net.run_until(SimTime::from_seconds(c.until), false).has_value();
    out.ended = net.sim_ended();
    out.end_message = net.end_message();
    for (const auto& e : net.errors()) out.errors.push_back(e.message);
    if (!out.ok) return out;  // refused before anything ran: there is no process to look inside

    const auto ns = [](double s) { return static_cast<std::int64_t>(std::llround(s * 1e9)); };
    for (const auto& d : st) {
        std::vector<std::pair<std::int64_t, std::int64_t>> got;
        const auto* s = net.local_stat(d.module("sink"), "Traffic Sink.End-to-End Delay (seconds)");
        if (s == nullptr) s = net.local_stat(d.module("sink"), "End-to-End Delay (seconds)");
        if (s != nullptr)
            for (const auto& x : *s) got.emplace_back(ns(x.time.seconds()), ns(x.value));
        out.delivered.push_back(std::move(got));
    }
    for (const auto& d : sw) {
        TrLanResult::Bridge b;
        // The bridge is the module that runs bridge_dispatch_v2, whatever the device calls it
        // (`stb_bridge_functions`, `tr_switch`, `switch`).
        process::ObjId id = process::kInvalidObjId;
        for (const auto& [name, mid] : d.modules) {
            const auto model = net.attr(mid, "process model");
            if (model && std::holds_alternative<std::string>(*model) && std::get<std::string>(*model) == "bridge_dispatch_v2")
                id = mid;
        }
        auto* m = net.module(id);
        REQUIRE(m != nullptr);
        auto* disp = dynamic_cast<ethernet::BridgeDispatch*>(m->process(m->root()));
        REQUIRE(disp != nullptr);
        auto* bpe = dynamic_cast<ethernet::BridgeProtocolEntity*>(m->process(disp->bpe()));
        REQUIRE(bpe != nullptr);
        b.address = disp->shared().bridge_address;
        b.root = bpe->is_root();
        b.root_port = bpe->root_port();
        b.root_path_cost = bpe->root_path_cost();
        b.bpdus_sent = bpe->bpdus_sent();
        b.bpdus_received = bpe->bpdus_received();
        for (int no = 1; no <= disp->shared().num_ports; ++no) {
            const auto* pi = disp->shared().port_by_number(no);
            REQUIRE(pi != nullptr);
            b.port_cost.push_back(pi->cost);
            b.port_state.push_back(static_cast<int>(bpe->state_of(no)));
            b.port_address.push_back(pi->mac_address);
        }
        out.bridges.push_back(std::move(b));
    }
    for (const auto* group : {&sw, &st})
        for (const auto& d : *group)
            for (const auto& [name, id] : d.modules) {
                const auto model = net.attr(id, "process model");
                if (!model || !std::holds_alternative<std::string>(*model) ||
                    (std::get<std::string>(*model) != "tr_mac_op_v2" && std::get<std::string>(*model) != "fddi_mac_v4"))
                    continue;
                auto* m = net.module(id);
                auto* p = m != nullptr ? m->process(m->root()) : nullptr;
                out.mac_states.push_back(name + "=" + (p != nullptr ? std::string(p->engine().state_name()) : std::string("?")));
            }
    return out;
}

}  // namespace

// THE FOURTEEN TOKEN-RING BRIDGES AND SWITCHES OF THE LIBRARY, EACH JOINED TO ITS TWIN BY ONE
// LINK. Nothing is configured: both devices come from their documents, the link is 16 Mbit/s, and
// the only thing stated besides is the `MAC Parameters` row each MAC's node model gives it, which
// its document carries (sim/docs/node-models.md 2b). What has to work for the assertions below
// to hold: each linked port's tr_mac_op_v2 takes its connected branch, registers, resolves ring and
// address and settles in `switched` with its tr_llc_interface_v2 child; the bridge above it (OUR
// bridge_dispatch_v2 and spanning-tree entity, not the reference's) finds that MAC as a port,
// takes the port's address from the MAC's registry record and its path cost from the link's rate;
// a BPDU handed down with a `mac_request` ICI is framed by the LLC child and delivered to the far
// MAC, which hands it up with `tr_mac_ind`; and the spanning tree converges on it.
//
// Compared with the reference: NOT. No reference run of two token-ring switches exists; the
// reference figures this file can cite are the station pair's below. What is asserted here is
// that frames cross the link in both directions and are understood, device by device.
TEST_CASE("each of the fourteen token-ring bridges and switches exchanges BPDUs with its twin over a link",
          "[devices][coverage][tr][links]") {
    const char* const fourteen[] = {
        "tr2_bridge_adv",        "tr4_bridge_adv",        "tr8_bridge_adv",         "tr16_bridge_adv",
        "tr2_switch_adv",        "tr4_switch_adv",        "tr8_switch_adv",         "tr16_switch_adv",
        "tr64_switch_adv",       "tr4_layer4_switch_adv", "tr8_layer4_switch_adv",  "tr16_layer4_switch_adv",
        "tr64_layer4_switch_adv", "tr8_switched_pkt_analyzer_adv"};
    for (const char* name : fourteen) {
        INFO(name);
        TrLanCfg c;
        c.bridge = name;
        c.stations = false;
        c.until = 1.0;
        const TrLanResult r = run_tr_lan(c);
        CHECK(r.ok);
        CHECK_FALSE(r.ended);
        CHECK(r.errors.empty());
        REQUIRE(r.bridges.size() == 2);
        const auto& a = r.bridges[0];
        const auto& b = r.bridges[1];
        // The device created first has the lower address and is the root; the other reaches it
        // through its one connected port at the cost of a 16 Mbit/s link.
        CHECK(a.address < b.address);
        CHECK(a.root);
        CHECK_FALSE(b.root);
        CHECK(b.root_port == 1);
        CHECK(b.root_path_cost == 62.0);
        for (const auto* x : {&a, &b}) {
            REQUIRE(x->port_cost.size() == 1);  // a bridge's ports are its CONNECTED MACs
            CHECK(x->port_cost[0] == 62);
            CHECK(x->port_state[0] == static_cast<int>(ethernet::PortState::Forwarding));
        }
        CHECK(a.port_address[0] != b.port_address[0]);
        // Frames in both directions: the root's hellos reach the other, and the other's first
        // configuration BPDU (sent while it still believes itself root) reaches the root.
        // Three each way are sent in the first second, and every one is received. (Until
        // 2026-12-23 two of the root's three were counted at the second bridge, pinned "as
        // measured, not as right": it was the kernel's old order of one instant, finding K72.)
        CHECK(a.bpdus_sent == 3);
        CHECK(b.bpdus_sent == 3);
        CHECK(a.bpdus_received == 3);
        CHECK(b.bpdus_received == 3);
        // One MAC of each device is on the link, in `switched`; every other is the unconnected port.
        std::size_t switched = 0, unused = 0;
        for (const std::string& s : r.mac_states) {
            if (s.ends_with("=switched")) ++switched;
            if (s.ends_with("=mac_not_used")) ++unused;
        }
        CHECK(switched == 2);
        CHECK(switched + unused == r.mac_states.size());
        CHECK(r.mac_states.size() >= 4);
    }
}

// THE TWELVE DEVICES fddi_mac_v4 COMPLETED, EACH JOINED TO ITS TWIN BY ONE 100 Mbit/s LINK on its
// first FDDI port, as the token-ring fourteen are above. What holds, device by device: each
// linked port's fddi_mac_v4 takes its connected branch and, finding a MAC with `MAC Parameters`
// at the far end (ref/src/fddi_mac_v4.pr.c:3758-3790) and its own row saying "Switched" (the
// .pr.m default), settles in SWITCHED; every other FDDI port is UNCONN; our bridge finds the
// linked MAC as its one port at the cost of a 100 Mbit/s link (19).
//
// The eight bridges and mixed switches complete a spanning tree with their twin. Until finding
// K81 was closed they could not: the bridge hands down `src_addr` = its bridge identifier,
// priority in the top 16 bits (as the reference's does, bridges/bridge_protocol_entity.pr.c:1169),
// the MAC copies it into fddi_mac_fr's 16-bit `src_addr` (ref/src/fddi_mac_v4.pr.c:1451), and our
// packet layer refused the value, so the first BPDU ended the run with "Unable to set field in new
// MAC frame.". The reference stores it whole (measured, sim/tools/opnet/probes/k81-field-width/),
// and so does fddi_mac_fr here now. The root is the device created first: its port MAC is
// auto-addressed 0, the other's 1, and a bridge's address is its first port's plus the 16
// "unknown OUI" bits (ethernet/src/bridge.cpp, choose_bridge_address).
//
// The four fddi*_switch_adv and fddi*_layer4_switch_adv ended the run before any BPDU, in OUR
// bridge, "Bridge: duplicate bridge address", until finding K72 closed (2026-12-23): both bridges
// chose -3 (kUninitAddr) because neither had read a port address when it chose. In those four
// node models the bridge module comes BEFORE the MACs, and under the kernel's old order a module's
// chain of zero-delay self interrupts ran ahead of every higher-numbered module's, so the dispatch
// reached its `init` exit (its fourth invocation at t = 0, ethernet/src/bridge.cpp, as
// bridge_dispatch_v2.pr.c:1423-1507) before any MAC reached the REG exit that registers its
// "address" (its third, ref/src/fddi_mac_v4.pr.c:4436-4508 then :3708-3982, the record at :4050).
// The reference runs the rounds of one instant in turn, every MAC's third before the dispatch's
// fourth, and so does this kernel now: the four complete the same spanning tree as the eight.
TEST_CASE("each of the twelve FDDI bridges and switches brings up the MAC its twin is linked to",
          "[devices][coverage][fddi][links]") {
    struct Twin {
        const char* name;
        std::size_t port;  // the first FDDI port, in document order
        bool switch_dev;   // fddi*_switch_adv and fddi*_layer4_switch_adv
    };
    const Twin twelve[] = {
        {"fddi2_bridge_adv", 1, false},          {"fddi4_bridge_adv", 1, false},
        {"fddi8_bridge_adv", 1, false},          {"fddi16_bridge_adv", 1, false},
        {"fddi16_switch_adv", 1, true},          {"fddi64_switch_adv", 1, true},
        {"fddi16_layer4_switch_adv", 1, true},   {"fddi64_layer4_switch_adv", 1, true},
        {"eth2_fddi2_tr2_switch_adv", 2, false}, {"eth4_fddi4_tr4_switch_adv", 6, false},
        {"eth6_ethch6_fddi6_tr6_switch_adv", 12, false}, {"eth16_ethch16_fddi16_tr16_switch_adv", 32, false}};
    for (const Twin& t : twelve) {
        INFO(t.name);
        TrLanCfg c;
        c.bridge = t.name;
        c.port = t.port;
        c.stations = false;
        c.rate = 1e8;
        c.until = 1.0;
        const TrLanResult r = run_tr_lan(c);
        CHECK(r.ok);
        REQUIRE(r.bridges.size() == 2);
        for (const auto& b : r.bridges) {
            REQUIRE(b.port_cost.size() == 1);  // the one connected FDDI MAC is the bridge's one port
            CHECK(b.port_cost[0] == 19);
        }
        std::size_t switched = 0, unconn = 0, fddi = 0;
        for (const std::string& s : r.mac_states) {
            if (s.ends_with("=SWITCHED")) ++switched;
            if (s.ends_with("=UNCONN")) ++unconn;
            if (s.ends_with("=SWITCHED") || s.ends_with("=UNCONN")) ++fddi;
        }
        CHECK(switched == 2);
        CHECK(unconn == fddi - 2);
        CHECK(fddi >= 4);
        const auto& a = r.bridges[0];
        const auto& b = r.bridges[1];
        CHECK_FALSE(r.ended);
        CHECK(r.errors.empty());
        CHECK(a.address == 0x0000FFFF00000000LL);
        CHECK(b.address == 0x0000FFFF00000001LL);
        CHECK(a.port_address[0] == 0);
        CHECK(b.port_address[0] == 1);
        CHECK(a.root);
        CHECK_FALSE(b.root);
        CHECK(b.root_port == 1);
        CHECK(b.root_path_cost == 19.0);
        for (const auto* x : {&a, &b}) {
            CHECK(x->port_state[0] == static_cast<int>(ethernet::PortState::Forwarding));
            // Three hellos each way in the first second, every one received, as on the
            // token-ring twins above.
            CHECK(x->bpdus_sent == 3);
            CHECK(x->bpdus_received == 3);
        }
    }
}

// What the two things this branch changed for those devices are worth, each taken away.
TEST_CASE("a token-ring port's cost follows the link's rate and its mode follows the node model's row",
          "[devices][coverage][tr][links]") {
    TrLanCfg c;
    c.stations = false;
    c.until = 1.0;
    // The transceivers of a library device state no rate; the link does (Network::add_link). At
    // 4 Mbit/s the cost is the 4 Mbit/s cost, and it was 19 -- the cost of the transceiver model's
    // own 100 Mbit/s default -- whatever the link said, before the link's rate reached its ends.
    c.rate = 4.0e6;
    const TrLanResult slow = run_tr_lan(c);
    REQUIRE(slow.bridges.size() == 2);
    CHECK(slow.bridges[1].root_path_cost == 250.0);
    CHECK(slow.bridges[0].port_cost[0] == 250);
    c.rate = 1.6e7;
    const TrLanResult fast = run_tr_lan(c);
    REQUIRE(fast.bridges.size() == 2);
    CHECK(fast.bridges[1].root_path_cost == 62.0);
    // Without the node model's rows every MAC is a host's: not promiscuous. A BPDU is addressed to
    // the bridge group address, which no host MAC accepts, so none is received and both bridges stay root.
    c.node_model_rows = false;
    const TrLanResult hosts = run_tr_lan(c);
    REQUIRE(hosts.bridges.size() == 2);
    CHECK(hosts.ok);
    CHECK(hosts.bridges[0].bpdus_received == 0);
    CHECK(hosts.bridges[1].bpdus_received == 0);
    CHECK(hosts.bridges[0].root);
    CHECK(hosts.bridges[1].root);
}

// TWO tr_station_adv ON ONE LINK, AGAINST THE REFERENCE. The reference run is
// ~/netlab-oracles/opnet/ema/src/NLTRmk.em.c mode 4: two tr_station_adv with the installation's
// own tr_mac_interface and tr_mac, the source and the sink replaced by a process that sends
// 1000 bits (s0 at 0.1 s, s1 at 0.2 s) and prints what arrives; a 16 Mbit/s link; output in
// ~/netlab-oracles/opnet/ema/refroot/tr-k43-k72/tr-mode4-high*.txt. Measured 2026-12-22:
//
//   destination range left at the model's default        both send, NOTHING arrives
//   "Highest Destination Address" 1 on both stations     s1 receives at 0.100073 s, s0 at 0.200073 s
//
// The first line is the reference's own defect and is reproduced, not repaired (finding K76):
// tr_mac_interface.pr.c:409-411 assigns the chosen destination and then overwrites it with a
// variable initialised to OMSC_AA_NO_ATTR, -4, which no station's MAC accepts.
// The second is 73 us after the send: 1168 bits at 16 Mbit/s, which is what each sample of the
// sink's delay statistic is here.
TEST_CASE("two library token-ring stations on a link deliver what the reference's deliver", "[devices][coverage][tr][links]") {
    TrLanCfg c;
    c.bridges = false;
    c.until = 2.0;
    const TrLanResult dflt = run_tr_lan(c);
    CHECK(dflt.ok);
    CHECK_FALSE(dflt.ended);
    CHECK(dflt.errors.empty());
    REQUIRE(dflt.delivered.size() == 2);
    CHECK(dflt.delivered[0].empty());
    CHECK(dflt.delivered[1].empty());
    CHECK(dflt.mac_states == std::vector<std::string>{"tr_mac=switched", "tr_mac=switched"});

    c.high_dest = 1;
    const TrLanResult r = run_tr_lan(c);
    CHECK(r.ok);
    CHECK_FALSE(r.ended);
    CHECK(r.errors.empty());
    REQUIRE(r.delivered.size() == 2);
    for (const auto& got : r.delivered) {
        // One packet every 10 ms from 0.5 s; the one due at exactly 2.0 s is not run (finding K60).
        REQUIRE(got.size() == 150);
        CHECK(got.front().first == 500073000);
        CHECK(got.back().first == 1990073000);
        for (const auto& [at, delay] : got) CHECK(delay == 73000);
    }
}

// TWO fddi_station_adv ON ONE 100 Mbit/s LINK, the library's own station with the reference's own
// fddi_mac_interface (ported 2026-12-23) between its source and its fddi_mac_v4. Configured as the
// token-ring pair above: one 1000-bit packet every 10 ms from 0.5 s, nothing else; in particular
// the destination range stays at the model's default, -2..-2, "any end-station MAC".
//
// What the source says and this asserts: each interface discovers its node's one MAC and asks the
// address package for a destination per packet, again until it is not its own
// (ref/src/fddi_mac_interface.pr.c:396-418), which with two stations is the other one -- where
// the token-ring twin of this model overwrites the answer with -4 and delivers nothing (finding
// K76; here the variable is seeded with the destination before the call, :409-413). Both MACs see a MAC at the far
// end and settle in SWITCHED. A switched FDDI MAC delivers its frame after size / 1e8 plus the
// hop delay (ref/src/fddi_mac_v4.pr.c:1560-1590): 1000 bits + 160 of frame overhead at
// 100 Mbit/s is 11.6 us, plus 3.3 us, = 14.9 us, which is every sample of each sink's delay.
// Compared with the reference: NOT (no reference run of two FDDI stations exists).
TEST_CASE("two library FDDI stations on a link deliver to each other", "[devices][coverage][fddi][links]") {
    TrLanCfg c;
    c.bridges = false;
    c.station = "fddi_station_adv";
    c.station_intf = "fddi_mac_intf";
    c.rate = 1e8;
    c.until = 2.0;
    const TrLanResult r = run_tr_lan(c);
    CHECK(r.ok);
    CHECK_FALSE(r.ended);
    CHECK(r.errors.empty());
    CHECK(r.mac_states == std::vector<std::string>{"fddi_mac=SWITCHED", "fddi_mac=SWITCHED"});
    REQUIRE(r.delivered.size() == 2);
    for (const auto& got : r.delivered) {
        // One packet every 10 ms from 0.5 s; the one due at exactly 2.0 s is not run (finding K60).
        REQUIRE(got.size() == 150);
        CHECK(got.front().first == 500014900);
        CHECK(got.back().first == 1990014900);
        for (const auto& [at, delay] : got) CHECK(delay == std::llround((1160 / 1e8 + 3.3e-6) * 1e9));
    }
}

// More than one ring with a bridge or a switch among them. Each of these took a segmentation
// fault inside the reference's address package under the kernel's old order of one instant, and
// was then refused by name, until finding K72 closed (2026-12-23): the kernel runs one instant in
// the order the reference does, and the ring registration runs as written. What they do now is
// pinned as measured here; none of it has been run in the reference.
TEST_CASE("token-ring switches on more than one ring run and build one spanning tree", "[devices][coverage][tr][links][k72]") {
    TrLanCfg lan;  // st_a -- sw_a -- sw_b -- st_b: three links, three rings
    lan.until = 1.0;
    TrLanCfg loop;  // sw_a == sw_b: two links between two switches, no station
    loop.stations = false;
    loop.two_links = true;
    loop.until = 1.0;
    for (const TrLanCfg* c : {&lan, &loop}) {
        const TrLanResult r = run_tr_lan(*c);
        INFO((c == &lan ? "st - sw - sw - st" : "sw = sw"));
        CHECK(r.ok);
        CHECK_FALSE(r.ended);
        CHECK(r.errors.empty());
        REQUIRE(r.bridges.size() == 2);
        // One root, the device created first; the other reaches it at the cost of a 16 Mbit/s link.
        CHECK(r.bridges[0].root);
        CHECK_FALSE(r.bridges[1].root);
        CHECK(r.bridges[1].root_path_cost == 62.0);
        // Every MAC is on a link, and in `switched`.
        for (const std::string& s : r.mac_states) CHECK(s.ends_with("=switched"));
    }
    // A station on a switch port stays up through the switch's BPDUs for the whole second. (Under
    // the old order one station and one switch port, the third shape below, ended the run at the
    // first BPDU with "Unable to extract data from frame"; that defect was the order's.)
    const TrLanResult r = run_tr_lan(lan);
    CHECK(r.mac_states.size() == 6);
    CHECK(r.bridges[1].root_port == 2);
    CHECK(r.bridges[0].bpdus_sent == 4);
    CHECK(r.bridges[0].bpdus_received == 3);
    CHECK(r.bridges[1].bpdus_sent == 5);
    CHECK(r.bridges[1].bpdus_received == 3);
    const TrLanResult l = run_tr_lan(loop);
    CHECK(l.mac_states.size() == 4);
    CHECK(l.bridges[1].root_port == 1);
    CHECK(l.bridges[0].bpdus_sent == 6);
    CHECK(l.bridges[0].bpdus_received == 5);
    CHECK(l.bridges[1].bpdus_sent == 5);
    CHECK(l.bridges[1].bpdus_received == 6);
}

// RECORDED AS MEASURED, NOT AS RIGHT: a station left without a link ends the run. In the two
// shapes that leave st_b (and in the second, sw_b too) on no link, st_b's MAC goes to
// `mac_not_used`, and its tr_mac_interface then ends the run at t = 0: "Either zero or several
// Token Ring MAC processes found in the interface". Whether the reference ends a run for an
// unconnected token-ring station was not measured. Under the kernel's old order the first shape
// was refused before it ran and the second ran on to the first BPDU.
TEST_CASE("a token-ring station on no link ends the run from its interface", "[devices][coverage][tr][links]") {
    for (const int shape : {1, 2}) {  // st_a -- sw_a -- sw_b, and st_a -- sw_a alone
        TrLanCfg c;
        c.shape = shape;
        c.until = 1.0;
        const TrLanResult r = run_tr_lan(c);
        INFO("shape " << shape);
        CHECK(r.ok);
        CHECK(r.ended);
        CHECK(r.end_message.find("Either zero or several Token Ring MAC processes found") != std::string::npos);
        REQUIRE_FALSE(r.mac_states.empty());
        CHECK(r.mac_states.back() == "tr_mac=mac_not_used");  // st_b, created last
    }
}

// Every token-ring MAC keeps network-wide C state, so all of a network's are in one partition
// (finding K50); what is checked is that declaring a second partition and running on 1, 2, 4 and
// 8 threads changes nothing a test can see.
TEST_CASE("the token-ring device runs are the same at every thread count", "[devices][coverage][tr][links][determinism]") {
    TrLanCfg sw;
    sw.stations = false;
    sw.until = 1.0;
    TrLanCfg st;
    st.bridges = false;
    st.high_dest = 1;
    st.until = 1.0;
    const TrLanResult base_sw = run_tr_lan(sw);
    const TrLanResult base_st = run_tr_lan(st);
    REQUIRE(base_sw.bridges.size() == 2);
    REQUIRE(base_st.delivered.size() == 2);
    REQUIRE_FALSE(base_st.delivered[0].empty());
    for (unsigned threads : {1u, 2u, 4u, 8u}) {
        INFO("threads " << threads);
        sw.partitions = st.partitions = 2;
        sw.threads = st.threads = threads;
        CHECK(run_tr_lan(sw) == base_sw);
        CHECK(run_tr_lan(st) == base_st);
    }
}

// ---- D3 for the four serial switches -----------------------------------------------------------
// serial_switch, serial16_switch, serial32_switch and serial64_switch are one process, the
// reference's IP-aware `serial_hub` (refport/ref/src/serial_hub.pr.c), between a point-to-point
// receiver and transmitter per port. A switch on its own shows nothing, so each is given three
// routers of THIS product's IP (sim/modules/ip/tests/ipnet.hpp), on its first, second and last
// port, by duplex links to its own transceivers. The routers are the test's; the switch, its
// wiring, its transceivers and its process are the library's, unchanged.
//
// The switch is instantiated after the routers and, in a second run, before them, and does the
// same in both. Until finding K72 closed (2026-12-23) only the first was run: under the kernel's
// old order of one instant a switch created first ran all four of its zero-time waits before IP
// built a single interface table, and learned no address.

namespace {

struct SerialRun {
    bool ran = false;
    std::vector<std::string> errors;
    std::string hub_state;
    std::map<std::string, std::vector<ip::testing::Rx>> rx;
};

ip::testing::SendSpec serial_send(double at, std::string dest) {
    ip::testing::SendSpec s;
    s.at = at;
    s.dest = std::move(dest);
    s.payload_bits = 8000;
    return s;
}

SerialRun run_serial_switch(const NodeModel& nm, int ports, std::uint32_t partitions = 1, std::uint32_t threads = 1,
                            bool switch_first = false) {
    namespace it = ip::testing;
    it::Topology topo(process::NetworkConfig{.seed = 1, .partitions = partitions, .threads = threads});
    process::Network& net = topo.net();
    // The harness has registered this product's IP; the assembly's other models are added to it,
    // and the names the harness already holds (ip_encap_v4 above all) are the refusals it reports.
    (void)netlab::registry::register_all_process_models(net, std::make_shared<apps::AppsEnv>());
    REQUIRE(net.models().find("serial_hub") != nullptr);

    struct Router {
        std::string name, addr;
        int port;
    };
    const int last = ports - 1;
    const std::vector<Router> routers = {{"r0", "10.0.0.1", 0}, {"r1", "10.0.0.2", 1}, {"rl", "10.0.0.3", last}};
    // r0 to r1, the last port's router to r0, and a subnet broadcast from r1.
    std::map<std::string, std::vector<it::SendSpec>> sends = {
        {"r0", {serial_send(1.0, "10.0.0.2")}}, {"rl", {serial_send(2.0, "10.0.0.1")}}, {"r1", {serial_send(3.0, "10.0.0.255")}}};
    struct Ends {
        process::ObjId tx, rx;
        int port;
        std::string name;
    };
    std::vector<Ends> ends;
    // The router's transceivers run what the switch's own do: the models the mapping gives the
    // library's point-to-point transmitter and receiver. They are read off a throwaway copy of the
    // device, because the switch itself may come after the routers.
    std::string tx_model, rx_model;
    {
        process::Network probe(process::NetworkConfig{});
        register_everything(probe, std::make_shared<apps::AppsEnv>());
        auto pi = model::instantiate_device(probe, nm);
        REQUIRE(pi.has_value());
        tx_model = std::get<std::string>(*probe.attr(pi->module("pt_0"), "process model"));
        rx_model = std::get<std::string>(*probe.attr(pi->module("pr_0"), "process model"));
    }
    std::optional<model::DeviceInstance> first;
    if (switch_first) {
        auto made = model::instantiate_device(net, nm);
        REQUIRE(made.has_value());
        first = std::move(*made);
    }
    for (const Router& r : routers) {
        it::Node& n = topo.add(r.name, it::router({it::iface(r.addr, "255.255.255.0")}));
        n.hooks->sends = sends[r.name];
        process::ModuleAttrs a;
        a.process_model = tx_model;
        const process::ObjId tx = *net.add_module(n.node, "pt_0", process::ModuleKind::PtTx, a);
        a.process_model = rx_model;
        const process::ObjId rx = *net.add_module(n.node, "pr_0", process::ModuleKind::PtRx, a);
        // Interface 0 is IP's stream 1 each way, and both ends name the interface's row.
        auto out = net.add_stream(n.ip, tx, process::StreamAttrs{.src_index = 1, .dest_index = 0});
        auto in = net.add_stream(rx, n.ip, process::StreamAttrs{.src_index = 0, .dest_index = 1});
        REQUIRE(out.has_value());
        REQUIRE(in.has_value());
        net.set_attr(*out, "ip addr index", process::AttrValue{std::int64_t{0}});
        net.set_attr(*in, "ip addr index dest", process::AttrValue{std::int64_t{0}});
        ends.push_back({tx, rx, r.port, r.name});
    }
    if (!first) {
        auto made = model::instantiate_device(net, nm);
        REQUIRE(made.has_value());
        first = std::move(*made);
    }
    const model::DeviceInstance* inst = &*first;
    const process::ObjId hub = inst->module("ip_switch");
    REQUIRE(net.attr(hub, "process model") == process::AttrValue{std::string("serial_hub")});
    process::LinkAttrs la;
    la.data_rate = 1e6;
    la.delay = SimTime::from_ms(1);
    for (const Ends& e : ends) {
        const std::string p = std::to_string(e.port);
        REQUIRE(net.add_link("l_" + e.name,
                             process::LinkEnds{e.tx, e.rx, inst->module("pt_" + p), inst->module("pr_" + p)}, la)
                    .has_value());
    }
    SerialRun out;
    out.ran = static_cast<bool>(topo.run(SimTime::from_seconds(5.0)));
    for (const auto& e : net.errors()) out.errors.push_back(e.message);
    if (process::ProcessorModule* m = net.module(hub))
        if (process::Process* p = m->process(m->root())) out.hub_state = std::string(p->engine().state_name());
    for (const Router& r : routers) out.rx[r.name] = topo.node(r.name).hooks->rx;
    return out;
}

const NodeModel* serial_device(const std::vector<const NodeModel*>& devices, const char* name) {
    for (const auto* x : devices)
        if (x->name == name) return x;
    return nullptr;
}

constexpr std::pair<const char*, int> kSerialSwitches[] = {
    {"serial_switch", 16}, {"serial16_switch", 16}, {"serial32_switch", 32}, {"serial64_switch", 64}};

}  // namespace

TEST_CASE("each library serial switch forwards by next hop to the router that owns it, and copies a broadcast",
          "[devices][coverage][transceiver][serial_hub]") {
    const auto& lib = load_library();
    const auto devices = devices_of(lib);
    for (const auto& [name, ports] : kSerialSwitches) {
        INFO("device " << name);
        const NodeModel* nm = serial_device(devices, name);
        REQUIRE(nm != nullptr);
      for (const bool switch_first : {false, true}) {
        INFO("switch created " << (switch_first ? "before" : "after") << " its routers");
        const SerialRun r = run_serial_switch(*nm, ports, 1, 1, switch_first);
        for (const auto& e : r.errors) UNSCOPED_INFO("error: " << e);
        REQUIRE(r.ran);
        CHECK(r.errors.empty());
        CHECK(r.hub_state == "pkt_fwd");
        // Two hops, router to switch and switch to router, each the 8160-bit datagram (8000 bits
        // of payload and IP's 160) at the link's 1 Mbit/s and then its 1 ms: the library's
        // point-to-point transmitters take the time a packet takes to send, and serial_hub sends
        // the moment it has the packet (:305-326). 2 x (8.16 + 1) ms = 18.32 ms.
        const SimTime two_hops = SimTime::from_us(2 * (8160 + 1000));
        // serial_hub.pr.c:279-281 the next hop's table: the destination's own address, one port.
        REQUIRE(r.rx.at("r1").size() == 1);  // r0's datagram; its own broadcast does not come back
        CHECK(r.rx.at("r1")[0].src.to_string() == "10.0.0.1");
        CHECK(r.rx.at("r1")[0].time == SimTime::from_seconds(1.0) + two_hops);
        REQUIRE(r.rx.at("r0").size() == 2);
        CHECK(r.rx.at("r0")[0].src.to_string() == "10.0.0.3");
        CHECK(r.rx.at("r0")[0].time == SimTime::from_seconds(2.0) + two_hops);
        // :429-450 and :305-326: the subnet's broadcast entry holds every linked port; each
        // other than the input gets a copy.
        CHECK(r.rx.at("r0")[1].src.to_string() == "10.0.0.2");
        CHECK(r.rx.at("r0")[1].time == SimTime::from_seconds(3.0) + two_hops);
        REQUIRE(r.rx.at("rl").size() == 1);
        CHECK(r.rx.at("rl")[0].src.to_string() == "10.0.0.2");
        CHECK(r.rx.at("rl")[0].time == SimTime::from_seconds(3.0) + two_hops);
      }
    }
}

// The switch keeps network-wide C state (`node_name`, serial_hub.pr.c:673, finding K97), so a
// network's switches and the routers it reads are in one partition; what is checked is that
// declaring a second partition and running on 1, 2 and 4 threads changes nothing a test can see.
TEST_CASE("a library serial switch forwards the same at every thread count", "[devices][coverage][serial_hub][determinism]") {
    const auto& lib = load_library();
    const NodeModel* nm = serial_device(devices_of(lib), "serial_switch");
    REQUIRE(nm != nullptr);
    const auto key = [](const SerialRun& r) {
        std::vector<std::string> k;
        for (const auto& [rn, v] : r.rx)
            for (const auto& x : v)
                k.push_back(rn + " " + x.src.to_string() + " " + x.dest.to_string() + " " + std::to_string(x.time.ps()) +
                            " " + std::to_string(x.bits));
        k.push_back(r.hub_state);
        k.push_back(std::to_string(r.errors.size()));
        return k;
    };
    const auto base = key(run_serial_switch(*nm, 16));
    REQUIRE(base.size() == 4 + 2);
    for (unsigned threads : {1u, 2u, 4u}) {
        INFO("threads " << threads);
        CHECK(key(run_serial_switch(*nm, 16, 2, threads)) == base);
    }
}
