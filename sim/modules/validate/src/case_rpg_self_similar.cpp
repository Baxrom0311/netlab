// PROVENANCE: ours. The seven nodes are the device library's documents
// (sim/modules/model/library/devices/traf_gen.json and ethernet.json, imported from the
// reference's node models). The two self-similar stations run the reference's own Raw Packet
// Generator (rpg_dispatcher, rpg_mgr, rpg_onoff_source: sim/modules/refport, compiled verbatim)
// above this product's Ethernet MAC; everything else is this product's models.
#include "case_rpg_self_similar.hpp"

#include <array>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "json_codec.hpp"
#include "netlab/apps/register.hpp"
#include "netlab/ethernet/builder.hpp"
#include "netlab/ethernet/shared.hpp"
#include "netlab/model/device_instance.hpp"
#include "netlab/model/model.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"

namespace netlab::validate {
namespace {

Result<model::Model> load_family(const char* file) {
    namespace fs = std::filesystem;
    const fs::path p = fs::path(NETLAB_VALIDATE_DEVICE_LIB_DIR) / file;
    std::ifstream in(p, std::ios::binary);
    if (!in.good()) return fail(Errc::Io, "cannot read the device documents " + p.string());
    std::ostringstream ss;
    ss << in.rdbuf();
    auto m = model::json::from_json(ss.str());
    if (!m) return fail(Errc::Parse, "the device documents do not parse: " + p.string());
    return std::move(*m);
}

// The case's two device documents, with the library's module values on them.
//
// THE ONE PLACE this file meets `model::apply_module_attr_presets`. No shared loader exists today:
// every other caller is a test's own (model/tests/test_device_coverage.cpp and five more), each
// reading every document of the library and the whole table. The radio agent's C1 branch (wt-c1,
// not landed on 2026-12-31) removes the function and the table and has each device document carry
// its modules' values itself; when it lands, this function becomes the two `load_family` calls
// and nothing else in the builder changes.
//
// What the table gives the case's four node models, eighteen rows: `MAC Parameters`
// "Default (Switch)" on the switch's sixteen port MACs - which is what makes them promiscuous
// (finding K117) - and "Default (Host)" on the two station models'. Without them the switch's
// MACs refused every unicast frame (measured 2026-12-31, seed 1415, GCC 15.2 Debug: the busy
// series of the switch's four connected receivers held 71 102, 75 140, 58 828 and 75 558 rows and
// `Bridge.Traffic Received` not one sample).
Result<std::vector<model::Model>> case_device_documents() {
    namespace fs = std::filesystem;
    auto eth_doc = load_family("ethernet.json");
    if (!eth_doc) return std::unexpected(eth_doc.error());
    auto gen_doc = load_family("traf_gen.json");
    if (!gen_doc) return std::unexpected(gen_doc.error());
    std::vector<model::Model> lib;
    lib.push_back(std::move(*eth_doc));
    lib.push_back(std::move(*gen_doc));
    const fs::path p = fs::path(NETLAB_VALIDATE_DEVICE_LIB_DIR) / "module_attr_presets.tsv";
    std::ifstream in(p, std::ios::binary);
    if (!in.good()) return fail(Errc::Io, "cannot read the attribute presets " + p.string());
    std::string mine, line;
    while (std::getline(in, line)) {
        const std::string dev = line.substr(0, line.find('\t'));
        if (dev == "ethernet_rpg_station_adv" || dev == "ethernet_station_adv" || dev == "ethernet16_switch_adv" ||
            dev == "ethernet16_hub_adv")
            mine += line + "\n";
    }
    auto applied = model::apply_module_attr_presets(lib, mine);
    if (!applied) return fail(Errc::Parse, "the attribute presets do not apply: " + applied.error());
    if (*applied != 18)
        return fail(Errc::Parse, "the attribute presets name " + std::to_string(*applied) +
                                     " modules of the case's four node models, not the 18 it was written for");
    return lib;
}

const model::NodeModel* device(const model::Model& fam, const char* name) {
    for (const auto& nm : fam.node_models)
        if (nm.name == name) return &nm;
    return nullptr;
}

StatTarget stat(std::string owner, std::string name, Reduction red, std::string title, std::string unit,
                EquivalenceBand band, std::string opnet_pattern, std::string comment) {
    StatTarget t;
    t.key = StatKey{std::move(owner), std::move(name), red};
    t.title = std::move(title);
    t.unit = std::move(unit);
    t.band = band;
    t.opnet_pattern = std::move(opnet_pattern);
    t.comment = std::move(comment);
    return t;
}

// One row of the dispatcher's `Traffic Generation Parameters`, as the network model sets it on
// both self-similar stations (the attribute dump of 2026-12-24; section 1 of the case notes).
// `N/A` is the .pr.m's symbol for a parameter the arrival process does not use; rpg_mgr reads all
// of them as numbers whatever the process (rpg_mgr.pr.c, init exit), so the unused ones are 0.
void rpg_row(process::Network& net, process::ObjId rpg, std::int64_t dest_mac) {
    using process::AttrValue;
    const process::ObjId row = *net.add_row(*net.add_compound(rpg, "Traffic Generation Parameters"));
    net.set_attr(row, "Start Time", AttrValue{0.0});
    net.set_attr(row, "Packet Size", AttrValue{std::string("constant (8192)")});
    net.set_attr(row, "Type of Service", AttrValue{std::int64_t{0}});
    const process::ObjId a = *net.add_row(*net.add_compound(row, "Arrival Process"));
    net.set_attr(a, "Name", AttrValue{std::string("PowON-PowOFF")});
    net.set_attr(a, "Average Arrival Rate", AttrValue{375.0});
    net.set_attr(a, "Hurst Parameter", AttrValue{0.8});
    net.set_attr(a, "Fractal Onset Time Scale", AttrValue{0.001});
    net.set_attr(a, "Source Activity Ratio", AttrValue{75.0});
    net.set_attr(a, "Peak-to-Mean Ratio", AttrValue{0.0});
    net.set_attr(a, "Average Flow Duration", AttrValue{0.0});
    net.set_attr(a, "Filter Window Height", AttrValue{std::string("N/A")});
    const process::ObjId d = *net.add_row(*net.add_compound(row, "Destination Information"));
    net.set_attr(d, "% Traffic", AttrValue{100.0});
    const process::ObjId n = *net.add_row(*net.add_compound(d, "Destination Name"));
    net.set_attr(n, "Node Name", AttrValue{std::string("Not Used")});
    net.set_attr(n, "IP Address", AttrValue{std::string("Not Used")});
    net.set_attr(n, "MAC Address", AttrValue{dest_mac});
}

}  // namespace

// ---- the builder -----------------------------------------------------------------------------
Result<RunOutcome> run_rpg_self_similar(const RunRequest& rq) {
    using process::AttrValue;
    const ValidationCase& c = *rq.kase;
    const double link_delay = param_or(c.model.params, "link_delay_s", 1e-7);
    if (!(link_delay >= 0)) return fail(Errc::InvalidArgument, "link_delay_s must not be negative");
    if ((rq.partitions == 0 ? 1u : rq.partitions) != 1u)
        return fail(Errc::InvalidArgument,
                    "the network runs in one partition: the reference's Raw Packet Generator keeps network-wide "
                    "state and is refused in a second one, and each hub shares one with everything attached");

    auto docs = case_device_documents();
    if (!docs) return std::unexpected(docs.error());
    const std::vector<model::Model>& lib = *docs;
    const model::Model* eth = &lib[0];
    const model::Model* gen = &lib[1];
    const model::NodeModel* rpg_nm = device(*gen, "ethernet_rpg_station_adv");
    const model::NodeModel* st_nm = device(*eth, "ethernet_station_adv");
    const model::NodeModel* sw_nm = device(*eth, "ethernet16_switch_adv");
    const model::NodeModel* hub_nm = device(*eth, "ethernet16_hub_adv");
    if (!rpg_nm || !st_nm || !sw_nm || !hub_nm)
        return fail(Errc::NotFound, "the device library lacks one of the four node models of the case");

    process::Network net({.seed = rq.seed, .partitions = 1, .threads = rq.threads});
    // The registration order of registry::register_all_process_models, for the three modules the
    // case uses: a name two of them register is the first one's.
    if (auto r = refport::register_ref_models(net.models()); !r)
        return fail(Errc::Run, "registering the reference's process models failed");
    apps::register_models(net, std::make_shared<apps::AppsEnv>());
    ethernet::register_models(net);
    ethernet::EthShared shared;
    ethernet::EthShared::install(net, shared);
    // The scenario's simulation attributes that a model here reads. `RPG Start Time` 0.0 is the
    // dispatcher's (rpg_dispatcher.pr.c:382); `RPG Flow Info File` "Not Used" is the model's
    // default and nothing here reads it.
    net.set_sim_attr("Eth Hub Optimization", AttrValue{std::string("Enabled")});
    net.set_sim_attr("Switch Sim Efficiency", AttrValue{std::string("Enabled")});
    net.set_sim_attr("RPG Start Time", AttrValue{0.0});

    // Nodes in the order of the network model's dump.
    auto ss1 = model::instantiate_device(net, *rpg_nm, "self_similar_1");
    auto hub1 = model::instantiate_device(net, *hub_nm, "hub1");
    auto ss2 = model::instantiate_device(net, *rpg_nm, "self_similar_2");
    auto reg3 = model::instantiate_device(net, *st_nm, "regular_3");
    auto sw = model::instantiate_device(net, *sw_nm, "central_switch");
    auto hub2 = model::instantiate_device(net, *hub_nm, "hub2");
    auto reg4 = model::instantiate_device(net, *st_nm, "regular_4");
    if (!ss1 || !hub1 || !ss2 || !reg3 || !sw || !hub2 || !reg4)
        return fail(Errc::Run, "instantiating the seven devices failed");

    // Six 10BaseT links, in the dump's order. Which port of the switch and of a hub each uses is
    // OURS: the dump names the link's two nodes and not their ports.
    process::LinkAttrs la;
    la.data_rate = 1e7;
    la.delay = SimTime::from_seconds(link_delay);
    struct End {
        const model::DeviceInstance* dev;
        std::string tx, rx;
    };
    const auto station = [](const model::DeviceInstance& d) { return End{&d, "hub_tx0", "hub_rx0"}; };
    const auto hub_port = [](const model::DeviceInstance& d, int i) {
        return End{&d, "hub_tx" + std::to_string(i), "hub_rx" + std::to_string(i)};
    };
    const auto sw_port = [](const model::DeviceInstance& d, int i) {
        return End{&d, "hub_tx_" + std::to_string(i), "hub_rx_" + std::to_string(i)};
    };
    const std::array<std::tuple<const char*, End, End>, 6> links = {{
        {"self_similar_1 <-> hub1", station(*ss1), hub_port(*hub1, 0)},
        {"hub1 <-> central_switch", hub_port(*hub1, 1), sw_port(*sw, 0)},
        {"central_switch <-> hub2", sw_port(*sw, 1), hub_port(*hub2, 0)},
        {"hub2 <-> regular_3", hub_port(*hub2, 1), station(*reg3)},
        {"central_switch <-> self_similar_2", sw_port(*sw, 2), station(*ss2)},
        {"regular_4 <-> central_switch", station(*reg4), sw_port(*sw, 3)},
    }};
    for (const auto& [name, a, b] : links) {
        const process::LinkEnds ends{a.dev->module(a.tx), a.dev->module(a.rx), b.dev->module(b.tx), b.dev->module(b.rx)};
        if (ends.tx_a == process::kInvalidObjId || ends.rx_a == process::kInvalidObjId ||
            ends.tx_b == process::kInvalidObjId || ends.rx_b == process::kInvalidObjId)
            return fail(Errc::Run, std::string("a port of link '") + name + "' is not in its device document");
        if (!net.add_link(name, ends, la)) return fail(Errc::Run, std::string("making link '") + name + "' failed");
    }

    // `Ethernet Parameters`: addresses 1 to 4; the self-similar stations full duplex and the
    // regular ones half duplex.
    const auto mac = [&](const model::DeviceInstance& d, std::int64_t address, bool full_duplex) {
        net.set_attr(d.module("mac"), "MAC Parameters.Address", AttrValue{address});
        net.set_attr(d.module("mac"), "MAC Parameters.Operational Mode", AttrValue{std::int64_t{full_duplex ? 1 : 0}});
    };
    mac(*ss1, 1, true);
    mac(*ss2, 2, true);
    mac(*reg3, 3, false);
    mac(*reg4, 4, false);
    rpg_row(net, ss1->module("rpg"), 2);
    rpg_row(net, ss2->module("rpg"), 1);
    const auto regular = [&](const model::DeviceInstance& d, std::int64_t dest) {
        net.set_attr(d.module("eth_mac_intf"), "low dest address", AttrValue{dest});
        net.set_attr(d.module("eth_mac_intf"), "high dest address", AttrValue{dest});
        const process::ObjId g = d.module("bursty_gen");
        net.set_attr(g, "Start Time", AttrValue{std::string("constant (0.0)")});
        net.set_attr(g, "ON State Time", AttrValue{std::string("constant (100.0)")});
        net.set_attr(g, "OFF State Time", AttrValue{std::string("constant (0.0)")});
        net.set_attr(g, "Interarrival Time", AttrValue{std::string("exponential (0.00264)")});
        net.set_attr(g, "Packet Size", AttrValue{std::string("constant (1024)")});
    };
    regular(*reg3, 4);
    regular(*reg4, 3);

    if (auto r = net.run_until(SimTime::from_seconds(c.duration_s)); !r)
        return fail(Errc::Run, "the self-similar run was refused by the engine");
    const auto errors = net.errors();
    if (!errors.empty()) return fail(Errc::Run, "the self-similar run reported an error: " + errors.front().message);
    if (net.sim_ended() && net.end_time() < SimTime::from_seconds(c.duration_s))
        return fail(Errc::Run, "a process model ended the self-similar run at " +
                                   std::to_string(net.end_time().seconds()) + " s: " + net.end_message());

    auto w = make_run_writer(rq);
    if (!w) return std::unexpected(w.error());
    if (auto r = net.write_results(*w); !r) return fail(Errc::Io, "writing results failed: " + r.error().message);
    if (auto r = w->close(); !r) return fail(Errc::Io, "closing the run directory failed: " + r.error().message);
    RunOutcome out;
    out.seed = rq.seed;
    out.dir = rq.out_dir;
    out.events = net.sim().events_executed();
    out.partitions = 1;
    out.threads = rq.threads == 0 ? 1u : rq.threads;
    return out;
}

// ---- the case --------------------------------------------------------------------------------
ValidationCase rpg_self_similar_vs_exponential() {
    ValidationCase c;
    c.id = "rpg-self-similar-vs-exponential";
    c.title = "A self-similar and an exponential source of one mean rate across one switch";
    c.description =
        "The reference's example network RPG_Traf_Gen/self_similar_vs_exponential on the device library's "
        "documents: two ethernet_rpg_station_adv running the reference's own Raw Packet Generator (PowON-PowOFF, "
        "375 packets a second, Hurst 0.8) and two ethernet_station_adv with an exponential source of 1/0.00264 "
        "packets a second, on an ethernet16_switch_adv through two ethernet16_hub_adv. "
        "See sim/validation/cases/rpg-self-similar-vs-exponential.md.";
    c.model.kind = ModelKind::Builtin;
    c.model.builder = "rpg-self-similar";
    // link_delay_s  every link's propagation delay. The links say "Distance Based" and the nodes'
    //               positions are not established; 0.1 us is thirty metres at c.
    c.model.params = {{"link_delay_s", 1e-7}};
    c.seeds = {1415, 9265, 3589, 7932, 3846, 2643, 3832, 7950, 2884, 1971,
               6939, 9375, 1058, 2097, 4944, 5923, 781,  6406, 2862, 899};
    c.duration_s = 100.0;
    c.warmup_s = 10.0;
    c.partitions = 1;
    c.threads = 1;

    // Bands: the rule declared before the capture (case notes, section 2) - four times the
    // standard error of the difference of the two twenty-run means, relative to the reference's
    // mean, rounded UP to one significant figure. Each number below is that rule applied to both
    // sides' measured spread (case notes, section 7, which prints the unrounded value beside it);
    // none was chosen. The self-similar pair's bands are wide because its runs differ that much.
    const std::string net = "Office Network.";
    const auto add = [&](const char* node, const char* module, const char* name, Reduction red, const char* unit,
                         double relative_band, const std::string& pattern) {
        const EquivalenceBand band{0.0, relative_band};
        StatTarget t = stat(std::string(node) + "." + module, name, red, std::string(node) + ": " + name, unit, band,
                            net + pattern,
                            "no closed form: a queue fed by a self-similar source, or by an exponential one through "
                            "a CSMA/CD hub, is compared with the reference's own run");
        t.no_closed_form = true;
        c.stats.push_back(std::move(t));
    };
    add("self_similar_1", "rpg", "RPG.Traffic Sent (packets/sec)", Reduction::SumPerTime, "packets/sec", 0.3,
        "self_similar_1.RPG.Traffic Sent (packets/sec)");
    add("self_similar_1", "rpg", "RPG.Traffic Received (packets/sec)", Reduction::SumPerTime, "packets/sec", 0.2,
        "self_similar_1.RPG.Traffic Received (packets/sec)");
    add("self_similar_1", "rpg", "RPG.Delay (secs)", Reduction::Mean, "sec", 1.0, "self_similar_1.RPG.Delay (secs)");
    add("self_similar_1", "mac", "Ethernet.Transmission Attempts", Reduction::Mean, "attempts", 0.06,
        "self_similar_1.Ethernet.Transmission Attempts");
    add("self_similar_1", "mac", "queue.queue size (packets)", Reduction::TimeAverage, "packets", 2.0,
        "self_similar_1.mac.queue.queue size (packets)");
    add("self_similar_1", "mac", "queue.queuing delay (sec)", Reduction::Mean, "sec", 1.0,
        "self_similar_1.mac.queue.queuing delay (sec)");
    add("self_similar_2", "rpg", "RPG.Traffic Sent (packets/sec)", Reduction::SumPerTime, "packets/sec", 0.2,
        "self_similar_2.RPG.Traffic Sent (packets/sec)");
    add("self_similar_2", "rpg", "RPG.Traffic Received (packets/sec)", Reduction::SumPerTime, "packets/sec", 0.3,
        "self_similar_2.RPG.Traffic Received (packets/sec)");
    add("self_similar_2", "rpg", "RPG.Delay (secs)", Reduction::Mean, "sec", 0.9, "self_similar_2.RPG.Delay (secs)");
    add("regular_3", "mac", "Ethernet.Load (packets/sec)", Reduction::SumPerTime, "packets/sec", 0.008,
        "regular_3.mac.Ethernet.Load (packets/sec)");
    add("regular_3", "mac", "Ethernet.Traffic Received (packets/sec)", Reduction::SumPerTime, "packets/sec", 0.006,
        "regular_3.mac.Ethernet.Traffic Received (packets/sec)");
    add("regular_3", "mac", "Ethernet.Delay (sec)", Reduction::Mean, "sec", 0.04, "regular_3.mac.Ethernet.Delay (sec)");
    add("regular_3", "mac", "Ethernet.Transmission Attempts", Reduction::Mean, "attempts", 0.006,
        "regular_3.mac.Ethernet.Transmission Attempts");
    add("regular_3", "mac", "queue.queue size (packets)", Reduction::TimeAverage, "packets", 0.1,
        "regular_3.mac.queue.queue size (packets)");
    add("regular_3", "mac", "queue.queuing delay (sec)", Reduction::Mean, "sec", 0.1,
        "regular_3.mac.queue.queuing delay (sec)");
    add("regular_4", "mac", "Ethernet.Load (packets/sec)", Reduction::SumPerTime, "packets/sec", 0.006,
        "regular_4.Ethernet.Load (packets/sec)");
    add("regular_4", "mac", "Ethernet.Traffic Received (packets/sec)", Reduction::SumPerTime, "packets/sec", 0.008,
        "regular_4.Ethernet.Traffic Received (packets/sec)");

    c.opnet_scenario = "NLVC2";
    c.opnet_probe = "NLVC2";
    c.opnet_record_gstats = false;
    c.opnet_sim_attrs = {{"Eth Hub Optimization", "Enabled"},
                         {"RPG Flow Info File", "Not Used"},
                         {"RPG Start Time", "0.0"},
                         {"Switch Sim Efficiency", "Enabled"}};
    c.opnet_note = "The reference scenario is the installed `RPG_Traf_Gen/self_similar_vs_exponential`, run as "
                   "the private copy `NLVC2`; captured 2026-12-25, twenty runs, one per seed.";
    return c;
}

}  // namespace netlab::validate
