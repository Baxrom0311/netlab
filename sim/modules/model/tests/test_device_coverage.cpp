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
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <variant>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "json_codec.hpp"
#include "netlab/model/coverage.hpp"
#include "netlab/model/device_instance.hpp"
#include "netlab/model/model.hpp"

// Every module in this tree that publishes a process model under a name. This list IS the
// measurement: if a module registers models and is not here, the census under-reports, which is
// the failure mode that produced "28".
#include "netlab/apps/config.hpp"
#include "netlab/apps/register.hpp"
#include "netlab/arp/models.hpp"
#include "netlab/atm/processes.hpp"
#include "netlab/bgp/processes.hpp"
#include "netlab/eigrp/processes.hpp"
#include "netlab/ethernet/builder.hpp"
#include "netlab/framerelay/models.hpp"
#include "netlab/ip/processes.hpp"
#include "netlab/isis/processes.hpp"
#include "netlab/mpls/processes.hpp"
#include "netlab/multicast/node.hpp"
#include "netlab/ospf/processes.hpp"
#include "netlab/process/models.hpp"
#include "netlab/refport/ref_process.hpp"
#include "netlab/rip/rip_v3.hpp"
#include "netlab/rtesupport/processes.hpp"
#include "netlab/tcp/tcp.hpp"
#include "netlab/udp/tpal.hpp"
#include "netlab/wireless/builder.hpp"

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

std::vector<model::Model> load_library() {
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

std::vector<const NodeModel*> devices_of(const std::vector<model::Model>& lib) {
    std::vector<const NodeModel*> v;
    for (const auto& m : lib)
        for (const auto& nm : m.node_models) v.push_back(&nm);
    return v;
}

// Build the product's process-model registry by calling every registration entry point there is.
// Each module registers into a live Network because several of them register packet formats and
// shared state at the same time; only the model names are read back.
//
// ORDER MATTERS, and getting it wrong is how a model goes missing. ProcessModelRegistry::add
// REFUSES a duplicate rather than replacing it, and `register_ref_models` reports the first
// refusal and stops - so with refport anywhere after `ethernet::register_models` (which calls
// `register_std_models`, which publishes `sink`) the ported `ip_encap_v4` is never reached and
// never registered. That is not hypothetical: it is what this test caught on its first run.
// refport therefore goes first, and the case below asserts `ip_encap_v4` is present.
//
// `udp` goes before `apps` for the same reason: BOTH publish a `tpal_v3`, and `udp::register_udp`
// REPORTS the clash and stops, where `apps::register_models` discards its own addition quietly and
// carries on. udp first therefore costs nothing and apps first would cost udp's `tpal_intf_udp`.
// The two implementations of `tpal_v3` are a real reconciliation item (udp_app_bridge.hpp), not an
// artefact of this test: a scenario can register one of them, and this census counts the NAME as
// available because a device that asks for `tpal_v3` is answered either way.
void register_everything(process::Network& net, const std::shared_ptr<apps::AppsEnv>& env) {
    REQUIRE(refport::register_ref_models(net.models()).has_value());
    REQUIRE(udp::register_udp(net).has_value());
    apps::register_models(net, env);
    arp::register_arp(net);
    atm::register_models(net);
    eigrp::register_models(net);
    ethernet::register_models(net);
    framerelay::register_models(net);
    ip::register_models(net);
    isis::register_models(net);
    multicast::register_models(net);
    rip::register_models(net);
    tcp::register_tcp(net);
    wireless::register_models(net);
    bgp::register_models(net.models());
    mpls::register_models(net.models());
    ospf::register_models(net.models());
    rtesupport::register_models(net.models());
    process::models::register_std_models(net.models());
}

AvailableModels product_models() {
    process::Network net(process::NetworkConfig{});
    auto env = std::make_shared<apps::AppsEnv>();
    register_everything(net, env);
    AvailableModels out;
    for (std::string& n : net.models().names()) out.insert(std::move(n));
    return out;
}

}  // namespace

TEST_CASE("the device library's own census is what the documents say", "[devices][coverage]") {
    const auto lib = load_library();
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
    const auto lib = load_library();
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
    const auto lib = load_library();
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
    std::cout << "\n  registry: ";
    for (const std::string& n : have) std::cout << n << ' ';
    std::cout << "\n  D1 model-complete devices: ";
    for (const auto& d : c.per_device)
        if (d.model_complete()) std::cout << d.name << (d.buildable() ? "* " : " ");
    std::cout << "\n  (* = also D2 buildable)\n";

    // PINNED, and deliberately brittle. These three are exactly the figures
    // sim/docs/node-models.md section 2a publishes, so a change that moves one has to move that
    // section in the same commit. That is the whole point of this test: the figure drifting
    // quietly, with no statement of what it was counted against, is what cost this project the
    // most, twice. If you are reading this because the check failed, the fix is to update 2a's
    // census table and these three numbers together - not to loosen the check.
    CHECK(have.size() == 90);           // process models in the assembled registry
    CHECK(c.model_complete == 33);      // D1
    CHECK(c.buildable == 8);            // D2
    // The relationships, which must hold whatever those three become.
    CHECK(c.devices == 401);
    CHECK(c.module_less == 4);
    CHECK(c.model_complete >= c.module_less);   // D1 contains D0
    CHECK(c.buildable <= c.model_complete);     // D2 is a subset of D1
    CHECK(c.model_complete + c.partial + c.uncovered == c.devices);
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
    const auto lib = load_library();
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

TEST_CASE("a device with transceivers is refused by name rather than built without them", "[devices][coverage]") {
    const auto lib = load_library();
    process::Network net(process::NetworkConfig{});
    ethernet::register_models(net);
    const NodeModel* hub = nullptr;
    for (const auto* nm : devices_of(lib))
        if (nm->name == "ethernet4_hub_adv") hub = nm;
    REQUIRE(hub != nullptr);
    // Model-complete: every module's model is registered. Not buildable: it has 4 transmitters and
    // 4 receivers, and process::Network has no transceiver object.
    const auto d = model::device_coverage(*hub, AvailableModels{"ethernet_hub_v2"});
    CHECK(d.model_complete());
    CHECK_FALSE(d.buildable());
    CHECK(d.shape.transceivers == 8);

    auto r = model::instantiate_device(net, *hub);
    REQUIRE_FALSE(r.has_value());
    CHECK(r.error().code == model::DeviceErrc::MissingTransceiverSupport);
    CHECK(r.error().message.find("ethernet4_hub_adv") != std::string::npos);
}

TEST_CASE("every buildable device instantiates", "[devices][coverage]") {
    const auto have = product_models();
    const auto lib = load_library();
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
            CHECK(r->modules.size() == d.shape.processors);
        }
    }
    // The figure the document publishes for D2. It moves only when a transceiver mapping or a new
    // model lands, and when it moves this line is what makes somebody say so.
    CHECK(buildable.size() == c.buildable);
    CHECK(c.buildable == 8);  // pinned with the census above and with node-models.md 2a
}

TEST_CASE("a buildable device is exercised, not merely constructed", "[devices][coverage]") {
    const auto lib = load_library();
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

    // It runs: the begsim interrupt reaches the process and the run completes. The device carries
    // no promoted attributes yet (nothing is extracted field by field), so there is no profile for
    // it to publish - what is exercised is that a library device drives real model code through a
    // real kernel, which is the difference between definition D2 and a device that only loads.
    REQUIRE(net.run_until(SimTime::from_seconds(1)));
    CHECK(env->profile_names().empty());
}
