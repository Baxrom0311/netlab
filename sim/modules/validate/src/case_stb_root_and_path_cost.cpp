#include "case_stb_root_and_path_cost.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <format>
#include <map>
#include <string>
#include <vector>

#include "netlab/apps/traf_gen.hpp"
#include "netlab/ethernet/builder.hpp"
#include "netlab/ethernet/constants.hpp"
#include "netlab/ethernet/shared.hpp"
#include "netlab/process/module.hpp"

namespace netlab::validate {
namespace {

// ---- what the three scenarios are --------------------------------------------------------------
//
// Everything in this block is READ from the reference's three network models (the attribute dumps
// of 2026-12-24, sim/validation/cases/stb-root-and-path-cost.md section 1) and nothing is chosen
// here: the names, which port of which switch each link is on, the link rates, the stations'
// addresses and the node positions the distance-based link delays come from.

enum Scenario : int { kInitial = 0, kNewRoot = 1, kNewPortPathCost = 2 };

// The four switch positions of the ring. `initial` calls them SWITCH A, SWITCH B, SWITCH C and
// ROOT; the other two scenarios rename the third ROOT and the fourth SWITCH D.
enum Pos : std::size_t { kA = 0, kB = 1, kC = 2, kD = 3 };

std::array<std::string, 4> switch_names(int scenario) {
    if (scenario == kInitial) return {"SWITCH A", "SWITCH B", "SWITCH C", "ROOT"};
    return {"SWITCH A", "SWITCH B", "ROOT", "SWITCH D"};
}

struct Xy {
    double x, y;
};
constexpr std::array<Xy, 4> kSwitchAt{{{26.8, 23.6}, {55.3, 14.3}, {56.0, 31.5}, {83.9, 21.1}}};
constexpr Xy kHub4At{70.0, 17.5};
constexpr Xy kHub5At{70.2, 28.0};

struct StationSpec {
    const char* name;
    std::int64_t address;  // `Ethernet Parameters.Address`, explicit on every station
    Pos on;                // the switch it hangs off
    int port;              // that switch's port index (hub_tx_<port>)
    Xy at;
};
constexpr std::array<StationSpec, 10> kStations{{
    {"node_14", 0, kA, 13, {26.8, 6.79}},
    {"node_15", 9, kA, 14, {16.9, 10.0}},
    {"node_16", 8, kA, 15, {10.9, 18.4}},
    {"node_17", 7, kA, 2, {10.9, 28.8}},
    {"node_20", 15, kD, 0, {83.9, 37.9}},
    {"node_21", 14, kD, 1, {93.6, 34.7}},
    {"node_22", 13, kD, 10, {99.7, 26.3}},
    {"node_23", 12, kD, 11, {99.7, 16.1}},
    {"node_24", 11, kD, 12, {93.6, 7.54}},
    {"node_25", 10, kD, 13, {83.9, 4.32}},
}};

// The ring's switch ports. A <-> B on A's port 10 and B's port 0; A <-> C on A's port 1 and C's
// port 10; B <-> node_4 on B's port 10; node_4 <-> D on D's port 14; C <-> node_5 on C's port 0;
// node_5 <-> D on D's port 2 - the port `new_port_path_cost` gives the cost 50.
constexpr int kPortA_toB = 10, kPortB_toA = 0, kPortA_toC = 1, kPortC_toA = 10;
constexpr int kPortB_toHub4 = 10, kPortD_toHub4 = 14, kPortC_toHub5 = 0, kPortD_toHub5 = 2;
constexpr int kSwitchPorts = 16;  // `ethernet16_switch`
constexpr int kHubPorts = 16;  // `ethernet16_hub`; each hub of the ring uses two of them
// The hubs' own port indices: node_4 has `SWITCH B` on port 10 and the fourth switch on port 1,
// node_5 the third switch on port 0 and the fourth on port 1. (A hub with unused ports on
// 10 Mbit/s links is what finding W48 was found on.)
constexpr int kHub4_toB = 10, kHub4_toD = 1, kHub5_toC = 0, kHub5_toD = 1;

// A link's `delay` is the symbol "Distance Based" on all sixteen: the reference's link_delay.ex.c
// divides the distance between the two nodes by the link's `Propagation Speed`. The positions
// above are taken as metres and the speed as c; neither is established (the case notes say so),
// and at these distances the whole term is under a quarter of a microsecond a link.
SimTime distance_delay(Xy a, Xy b) {
    return SimTime::from_seconds(std::hypot(a.x - b.x, a.y - b.y) / 299792458.0);
}

// ---- the case ----------------------------------------------------------------------------------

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

// The bands, one per number, in the order the statistics are declared. They are the RULE of the
// declaration applied to the two sides' measured spreads - see the generated table and the note
// above it.
#include "case_stb_root_and_path_cost_bands.inc"

// The statistics that read the blocked side of the ring, by the index they are declared at: the
// switch on that side (received 2k, forwarded 2k + 1 of switch k) and its hub (8 `node_4`, 9
// `node_5`). `initial` and `new_root` block the side through the third switch and `node_5`;
// `new_port_path_cost` blocks the side through the second and `node_4`.
bool stb_blocked_side(int scenario, std::size_t index) {
    if (scenario == 2) return index == 2 || index == 3 || index == 8;
    return index == 4 || index == 5 || index == 9;
}

ValidationCase stb_case(int scenario) {
    static constexpr std::array<const char*, 3> kIds{"stb-initial", "stb-new-root", "stb-new-port-path-cost"};
    static constexpr std::array<const char*, 3> kRef{"initial", "new_root", "new_port_path_cost"};
    static constexpr std::array<const char*, 3> kNet{"NLVC4a", "NLVC4b", "NLVC4c"};
    static constexpr std::array<const char*, 3> kWhat{
        "every switch at bridge priority 32768 and every port cost link-speed based",
        "the third switch of the ring at bridge priority 30000",
        "the third switch at bridge priority 30000 and port P2 of the fourth switch, the one on the 10 Mbit/s "
        "link to node_5, at cost 50"};
    const auto s = static_cast<std::size_t>(scenario);
    const auto names = switch_names(scenario);

    ValidationCase c;
    c.id = kIds[s];
    c.title = std::string("Spanning tree in a ring of four switches, scenario `") + kRef[s] +
              "`: which side of the ring carries the traffic";
    c.description =
        std::string("The reference's own example scenario `STB/") + kRef[s] +
        "`, one of the three of sim/validation/cases/stb-root-and-path-cost.md: four `ethernet16_switch` "
        "switches running RSTP in a ring closed through two hubs, `SWITCH A` - `SWITCH B` - `node_4` - the "
        "fourth switch - `node_5` - the third switch - `SWITCH A`, the two links through `node_5` at "
        "10 Mbit/s and every other link at 100 Mbit/s, with four stations on `SWITCH A` and six on the "
        "fourth switch. This scenario has " +
        kWhat[s] +
        ". Each station is an ON/OFF source that is ON from 10 s to the end of the run, sends a frame "
        "after exponential(0.5 s) with a payload of uniform(46, 1500) bytes, to a destination drawn from "
        "all ten stations. The reference publishes no port role, so the tree is read where the "
        "scenario's own probes read it: in what each switch receives and forwards, in what each hub "
        "receives - a hub sits on each of the two ways round the ring - in what each station receives, "
        "and in the frame delay, which is longer through the 10 Mbit/s side. The window starts at 40 s, "
        "after the tree has formed and every address has been learned. Built on our side by EthBuilder "
        "from the ethernet module's own switch, hub and station MAC processes and the apps module's "
        "`bursty_source`, with the names, ports, rates and addresses of the reference's network model.";
    c.model.kind = ModelKind::Builtin;
    c.model.builder = "stb-ring";
    // scenario: 0 `initial`, 1 `new_root`, 2 `new_port_path_cost`. The three differ in two
    // attributes and two names, so they share one builder and this parameter selects.
    c.model.params = {{"scenario", static_cast<double>(scenario)}};
    // The declared list: the first twenty four-digit blocks of the decimals of pi (0781 and 0899
    // are the seeds 781 and 899). The same twenty on the reference side.
    c.seeds = {1415, 9265, 3589, 7932, 3846, 2643, 3832, 7950, 2884, 1971,
               6939, 9375, 1058, 2097, 4944, 5923, 781,  6406, 2862, 899};
    c.duration_s = 120.0;
    c.warmup_s = 40.0;
    // One partition: the two hubs are shared media, and a hub and everything attached to it has to
    // sit in one partition, which here is the whole ring.
    c.partitions = 1;
    c.threads = 1;

    const std::string net = "...subnet_0.";
    std::size_t i = 0;
    const auto band = [&] { return stb_band(scenario, i++); };
    for (std::size_t p = 0; p < 4; ++p) {
        const std::string owner = names[p] + ".eth_switch";
        c.stats.push_back(stat(owner, "Bridge.Traffic Received (packets/sec)", Reduction::SumPerTime,
                               names[p] + ": frames received", "packets/sec", band(),
                               net + names[p] + ".Switch.Traffic Received (packets/sec)",
                               "frames the switch took in on all its ports, per second of the window. The reference "
                               "promotes the statistic to the node under the group `Switch`; ours is the same "
                               "statistic of the switch's dispatch process, group `Bridge`."));
        c.stats.push_back(stat(owner, "Bridge.Traffic Forwarded (packets/sec)", Reduction::SumPerTime,
                               names[p] + ": frames forwarded", "packets/sec", band(),
                               net + names[p] + ".Switch.Traffic Forwarded (packets/sec)",
                               "copies the switch's relay sent on, per second of the window: equal to the received "
                               "rate when every destination is learned, larger when frames are flooded."));
    }
    for (const char* hub : {"node_4", "node_5"})
        c.stats.push_back(stat(std::string(hub) + ".hub", "Ethernet.Traffic Received (bits/sec)", Reduction::SumPerTime,
                               std::string(hub) + ": bits received", "bits/sec", band(),
                               net + hub + ".Ethernet.Traffic Received (bits/sec)",
                               std::string("what the hub repeats. `") + hub +
                                   "` sits on one of the two ways round the ring, so this is zero when the tree "
                                   "blocks that way and the stations' traffic when it does not."));
    for (const StationSpec& st : kStations)
        c.stats.push_back(stat(std::string(st.name) + ".mac", "Ethernet.Traffic Received (bits/sec)",
                               Reduction::SumPerTime, std::string(st.name) + ": bits received", "bits/sec", band(),
                               net + st.name + ".Ethernet.Traffic Received (bits/sec)",
                               "payload bits the station's MAC handed up, per second of the window: a tenth of what "
                               "the ten sources offer, whichever way round the ring it came."));
    c.stats.push_back(stat("(global)", "Ethernet.Delay (sec)", Reduction::Mean, "frame delay, all stations", "sec",
                           band(), "Ethernet.Delay (sec)",
                           "mean over every frame delivered in the window, from the sending MAC's encapsulation to "
                           "the receiving MAC's decapsulation. Two transmissions for a frame between two stations of "
                           "one switch and four for one that crosses the ring, and the two through `node_5` are ten "
                           "times as long - which is how the path shows in this number."));

    // Which of the 21 are a closed form: the three that read the side of the ring the tree blocks,
    // which are zero - no frame of a station crosses a blocked port once the tree stands. The other
    // eighteen are one run's draw of a Poisson source's count and sizes; their expectation has a
    // closed form and a run's value has none.
    for (std::size_t k = 0; k < c.stats.size(); ++k) c.stats[k].no_closed_form = !stb_blocked_side(scenario, k);

    c.opnet_scenario = kNet[s];
    c.opnet_probe = kNet[s];
    c.opnet_record_gstats = false;
    // The sixteen simulation attributes of the scenario's own sequence file, the same in all three.
    c.opnet_sim_attrs = {{"Eth Hub Optimization", "disabled"},
                         {"Switch Sim Efficiency", "Enabled"},
                         {"LSP Signaling Protocol", "CR-LDP"},
                         {"Tracer Packet Redundancy", "Enabled"},
                         {"RSVP Sim Efficiency", "Enabled"},
                         {"IGMP Sim Efficiency", "Enabled"},
                         {"RIP Stop Time", "65"},
                         {"RIP Sim Efficiency", "Enabled"},
                         {"Tracer Packets Per Interval", "2"},
                         {"Background Traffic Start Delay", "30"},
                         {"IP Routing Table Export/Import", "Not Used"},
                         {"IP Dynamic Routing Protocol", "Default"},
                         {"IP Interface Addressing Mode", "Auto Addressed"},
                         {"Traffic Scaling Factor", "1.0"},
                         {"Traffic Scaling Mode", "Background Traffic"},
                         {"ARP Sim Efficiency", "Enabled"}};
    c.opnet_note =
        std::string("The reference scenario is the installed `STB/") + kRef[s] + "`, run as the private copy `" +
        kNet[s] +
        "`. How the copy differs from the installed scenario is section 4 of "
        "sim/validation/cases/stb-stp-vs-rstp-failover.md, which this case shares: the hub's process and node "
        "models and the stations' sink are private copies, the probe list is the scenario's own with every probe "
        "in capture mode `normal`, and the sixteen simulation attributes go on the command line and are checked "
        "against each run's own record. Captured 2026-12-25, twenty runs, one per seed; the capture and what each "
        "run was checked for are section 5 of sim/validation/cases/stb-root-and-path-cost.md. The reference file "
        "was written by `parse-export` from one staging file per seed that holds the 21 exported series of that "
        "run, carriage returns removed and nothing else changed.";
    return c;
}

}  // namespace

ValidationCase stb_initial() { return stb_case(kInitial); }
ValidationCase stb_new_root() { return stb_case(kNewRoot); }
ValidationCase stb_new_port_path_cost() { return stb_case(kNewPortPathCost); }

// ---- the builder -------------------------------------------------------------------------------

Result<RunOutcome> run_stb_ring(const RunRequest& rq) {
    const ValidationCase& c = *rq.kase;
    const double scenario_d = param_or(c.model.params, "scenario", 0);
    if (scenario_d != 0 && scenario_d != 1 && scenario_d != 2)
        return fail(Errc::InvalidArgument, "parameter 'scenario' must be 0 (initial), 1 (new_root) or 2 "
                                           "(new_port_path_cost)");
    const int scenario = static_cast<int>(scenario_d);
    if ((rq.partitions == 0 ? 1u : rq.partitions) != 1u)
        return fail(Errc::InvalidArgument,
                    "the ring runs in one partition: a hub and everything attached to it share one, and the two "
                    "hubs join all four switches");
    const auto names = switch_names(scenario);

    process::Network net({.seed = rq.seed, .partitions = 1, .threads = rq.threads});
    observe_network(net);
    ethernet::EthShared shared;
    ethernet::EthBuilder b(net, shared);
    // The stations' generator is the apps module's ON/OFF source, the model the reference's
    // `ethernet_station_adv` runs; only that one model is taken from the apps module.
    (void)net.models().add<apps::BurstySource>("bursty_source");

    // The fourth switch first, the one `initial` names ROOT. With every priority at 32768 the root
    // is the bridge with the lowest address; the addresses are the scenarios' configured ones
    // (W70, below), so the order the switches are made in no longer decides it. It still decides
    // the automatic addresses of the other ports.
    std::array<ethernet::SwitchNode, 4> sw;
    for (const Pos p : {kD, kC, kB, kA}) sw[p] = b.add_switch(names[p], kSwitchPorts, 0);
    const ethernet::HubNode hub4 = b.add_hub("node_4", kHubPorts, 0);
    const ethernet::HubNode hub5 = b.add_hub("node_5", kHubPorts, 0);

    const auto port = [](const ethernet::SwitchNode& s, int i) { return s.ports[static_cast<std::size_t>(i)]; };
    const auto hport = [](const ethernet::HubNode& h, int i) { return h.ports[static_cast<std::size_t>(i)]; };
    const double fast = ethernet::kRate100M, slow = ethernet::kRate10M;
    b.connect(port(sw[kA], kPortA_toB), port(sw[kB], kPortB_toA),
              {.rate = fast, .delay = distance_delay(kSwitchAt[kA], kSwitchAt[kB])});
    b.connect(port(sw[kA], kPortA_toC), port(sw[kC], kPortC_toA),
              {.rate = fast, .delay = distance_delay(kSwitchAt[kA], kSwitchAt[kC])});
    b.connect(port(sw[kB], kPortB_toHub4), hport(hub4, kHub4_toB),
              {.rate = fast, .delay = distance_delay(kSwitchAt[kB], kHub4At)});
    b.connect(hport(hub4, kHub4_toD), port(sw[kD], kPortD_toHub4),
              {.rate = fast, .delay = distance_delay(kHub4At, kSwitchAt[kD])});
    b.connect(port(sw[kC], kPortC_toHub5), hport(hub5, kHub5_toC),
              {.rate = slow, .delay = distance_delay(kSwitchAt[kC], kHub5At)});
    b.connect(hport(hub5, kHub5_toD), port(sw[kD], kPortD_toHub5),
              {.rate = slow, .delay = distance_delay(kHub5At, kSwitchAt[kD])});

    for (const StationSpec& spec : kStations) {
        ethernet::StationOptions opt;
        opt.full_duplex = true;
        opt.address = spec.address;
        opt.with_traffic_stack = false;  // built below, around the ON/OFF source
        ethernet::StationNode st = b.add_station(spec.name, opt, 0);
        process::ModuleAttrs if_attrs;
        if_attrs.process_model = "ethernet_mac_interface";
        const process::ObjId mac_if = *net.add_module(st.node, "mac_if", process::ModuleKind::Processor, if_attrs);
        process::ModuleAttrs src_attrs;
        src_attrs.process_model = "bursty_source";
        const process::ObjId src = *net.add_module(st.node, "bursty_gen", process::ModuleKind::Processor, src_attrs);
        net.set_attr(src, "Start Time", process::AttrValue{std::string("constant (10.0)")});
        net.set_attr(src, "ON State Time", process::AttrValue{std::string("constant (119.9)")});
        net.set_attr(src, "OFF State Time", process::AttrValue{std::string("constant (0.1)")});
        net.set_attr(src, "Interarrival Time", process::AttrValue{std::string("exponential (0.5)")});
        net.set_attr(src, "Packet Size", process::AttrValue{std::string("uniform (46, 1500)")});
        process::ModuleAttrs sink_attrs;
        sink_attrs.process_model = "eth_sink_v2";
        const process::ObjId sink = *net.add_module(st.node, "sink", process::ModuleKind::Processor, sink_attrs);
        // The wiring EthBuilder gives its own traffic stack, which is `ethernet_station_adv`'s.
        const auto wire = [&](process::ObjId from, process::ObjId to, int out, int in) {
            (void)net.add_stream(from, to, process::StreamAttrs{out, in, SimTime{}, process::IntrptMethod::Scheduled});
        };
        wire(src, mac_if, 0, 0);
        wire(mac_if, sink, 0, 0);
        wire(mac_if, st.mac, 1, ethernet::kMacHigherLayerStream);
        wire(st.mac, mac_if, ethernet::kMacHigherLayerStream, 1);
        // `Lowest/Highest Destination Address` = Minimum/Maximum Dest Address: the interface's
        // own defaults, set so that the scenario's values are in the model and not implied.
        net.set_attr(mac_if, "low dest address", process::AttrValue{std::int64_t{-2}});
        net.set_attr(mac_if, "high dest address", process::AttrValue{std::int64_t{-2}});
        b.connect(st.port, port(sw[spec.on], spec.port),
                  {.rate = fast, .delay = distance_delay(spec.at, kSwitchAt[spec.on])});
    }

    // Finding W70: the port MAC address each scenario configures, in every scenario, in the row of
    // port P0 of each switch (`Switch Port Configuration` row 0 `MAC Address`: 0000.0000.0000,
    // 0.0.2, 0.0.a and 0.0.29, hexadecimal). A configured address is the bridge address, so the
    // bridge identifiers order D < C < A < B, as the reference's do; SWITCH A's P0 has nothing on
    // it, and its address counts all the same. Until W70 none was configured and the automatic
    // pool gave D < C < B < A.
    for (const auto& [p, addr] : {std::pair{kD, std::int64_t{0x0}}, std::pair{kC, std::int64_t{0x2}},
                                  std::pair{kA, std::int64_t{0xa}}, std::pair{kB, std::int64_t{0x29}}})
        net.set_attr(sw[p].dispatch, "Port Configuration.0.MAC Address", process::AttrValue{addr});

    // What the scenarios set. `Bridge Parameters.Priority` of the third switch, and the cost of
    // the fourth switch's port P2.
    if (scenario != kInitial)
        net.set_attr(sw[kC].dispatch, "Bridge Configuration.Priority", process::AttrValue{std::int64_t{30000}});
    if (scenario == kNewPortPathCost)
        net.set_attr(sw[kD].dispatch, std::format("Port Configuration.{}.Cost", kPortD_toHub5),
                     process::AttrValue{std::int64_t{50}});
    // `Switch Sim Efficiency` Enabled and `Eth Hub Optimization` disabled are what the scenarios'
    // sequence files set, and they are this module's defaults for both; neither is set here.

    if (auto r = net.run_until(SimTime::from_seconds(c.duration_s)); !r)
        return fail(Errc::Run, "the spanning-tree ring run was refused by the engine");
    const auto errors = net.errors();
    if (!errors.empty())
        return fail(Errc::Run, "the spanning-tree ring run reported an error: " + errors.front().message);
    // A process model that ends the simulation leaves a run that looks complete and holds zeros.
    if (net.sim_ended())
        return fail(Errc::Run, "a process model ended the spanning-tree ring run at " +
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

}  // namespace netlab::validate
