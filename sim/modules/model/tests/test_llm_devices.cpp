// The library's nine LAN devices -- each one whole LAN as one node, its MAC the reference's llm_mac
// -- built from their device documents and run (D3).
//
// Until branch sim/llm-mac-register each was one model short, llm_mac (tests/census.expected,
// `short llm_mac 9 9`). What is asserted here is only what holds under the attribute defaults the
// model's .pr.m declares, because that is what every one of the nine runs with: the device library
// carries no attribute settings for the module, so the FDDI and token-ring devices and the shared
// ones run as a 10BaseT switched LAN of ten workstations like the rest (finding K133). What the
// model does on a shared LAN, and finding K131, are refport/tests/test_llm_mac.cpp.
//
// Each of the nine also holds this product's ip_dispatch and ip_arp_v4. Until finding I23 closed
// (main df06bc7d, #353) ARP ended every such run at t = 0 on IP's module data, and this file
// asserted that end; since then the nine run the whole 10 ms, idle as far as IP goes, and what each
// case asserts is what the MAC's own initialisation leaves (ref/src/llm_mac.pr.c:5324 and :5363, its
// two self interrupts at t = 0) and where IP and ARP stand. IP is idle because the node has no IP
// interface: the device library carries no `Interface Information` rows (a run that needs one
// writes it, as tests/test_ip_arp_devices.cpp does with ip::apply_config), so ip_dispatch goes to
// `inactive`, "the node has no active interface" (ip/src/dispatch.cpp:29, :96). Since main #361
// (finding K174 closed) the nine's streams carry `ip addr index`; that changed none of this,
// measured on the merge of 2d5b7cbd.
//
// Our own code; the model it asserts on is the reference's (refport/ref/src/llm_mac.pr.c).
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <variant>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "json_codec.hpp"
#include "netlab/apps/config.hpp"
#include "netlab/model/device_instance.hpp"
#include "netlab/model/model.hpp"
#include "netlab/process/module.hpp"
#include "netlab/registry/all_models.hpp"

namespace fs = std::filesystem;
using namespace netlab;
using model::NodeModel;
using process::AttrValue;
using process::ObjId;

namespace {

std::string slurp(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    REQUIRE(in.good());
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

const std::vector<model::Model>& library() {
    static const std::vector<model::Model> lib = [] {
        const fs::path dir(NLM_DEVICE_LIB_DIR);
        std::vector<fs::path> files;
        for (const auto& e : fs::directory_iterator(dir))
            if (e.is_regular_file() && e.path().extension() == ".json") files.push_back(e.path());
        std::sort(files.begin(), files.end());
        std::vector<model::Model> out;
        for (const auto& f : files) {
            auto m = model::json::from_json(slurp(f));
            REQUIRE(m.has_value());
            out.push_back(std::move(*m));
        }
        REQUIRE(model::apply_module_attr_presets(out, slurp(dir / "module_attr_presets.tsv")).has_value());
        return out;
    }();
    return lib;
}

const NodeModel& device(std::string_view name) {
    for (const auto& m : library())
        for (const auto& nm : m.node_models)
            if (nm.name == name) return nm;
    FAIL("no device " << name);
    throw;  // unreachable
}

constexpr const char* kLans[] = {"eth10T64_lan_adv",      "eth10T64_shared_lan_adv", "eth_shared_lan_adv",
                                 "eth_switched_lan_adv",  "fddi_shared_lan_adv",     "fddi_switched_lan_adv",
                                 "llm_lan_adv",           "tr_shared_lan_adv",       "tr_switched_lan_adv"};

std::optional<double> number(const std::optional<AttrValue>& v) {
    if (!v) return std::nullopt;
    if (const auto* d = std::get_if<double>(&*v)) return *d;
    if (const auto* i = std::get_if<std::int64_t>(&*v)) return static_cast<double>(*i);
    return std::nullopt;
}

// What one run of one device leaves, for the comparison across thread counts too.
struct LanRun {
    bool ran = false;
    bool ended = false;
    double end_time = -1;
    std::string end_message;
    std::string mac_state;
    std::size_t mac_records = 0;  // registry records of the node with protocol "mac"
    std::string node_type, sub_protocol;
    std::optional<double> wkstn_count, address;
    std::string ip_state, arp_state;
    bool operator==(const LanRun&) const = default;
};

LanRun run_lan(std::string_view name, std::uint32_t threads = 1) {
    process::Network net(process::NetworkConfig{.seed = 1, .threads = threads});
    auto env = std::make_shared<apps::AppsEnv>();
    const auto r = registry::register_all_process_models(net, env);
    REQUIRE(r.refusals.empty());
    REQUIRE(net.models().find("llm_mac") != nullptr);
    auto inst = model::instantiate_device(net, device(name), std::string(name));
    INFO((inst ? std::string() : inst.error().message));
    REQUIRE(inst.has_value());
    const ObjId mac = inst->module("llm_mac");
    REQUIRE(mac != process::kInvalidObjId);

    LanRun out;
    out.ran = static_cast<bool>(net.run_until(SimTime::from_ms(10)));
    out.ended = net.sim_ended();
    if (out.ended) {
        out.end_time = net.end_time().seconds();
        out.end_message = net.end_message();
    }
    if (process::ProcessorModule* m = net.module(mac))
        if (process::Process* p = m->process(m->root())) out.mac_state = std::string(p->engine().state_name());
    const ObjId node = net.object(mac).parent;
    for (const auto& e : net.registry().entries_of(node)) {
        if (e.module != mac) continue;
        const auto at = [&e](std::string_view k) -> std::optional<AttrValue> {
            if (auto it = e.attrs.find(k); it != e.attrs.end()) return it->second;
            return std::nullopt;
        };
        if (auto p = at("protocol"); !p || std::get_if<std::string>(&*p) == nullptr ||
                                       std::get<std::string>(*p) != "mac")
            continue;
        ++out.mac_records;
        if (auto v = at("node_type"); v && std::holds_alternative<std::string>(*v)) out.node_type = std::get<std::string>(*v);
        if (auto v = at("sub_protocol"); v && std::holds_alternative<std::string>(*v))
            out.sub_protocol = std::get<std::string>(*v);
        out.wkstn_count = number(at("wkstn count"));
        out.address = number(at("address"));
    }
    // IP's and ARP's root states. The ARP module is `arp` in seven of the nine and `ARP` in the two
    // eth10T64 devices.
    const auto root_state = [&](ObjId id) -> std::string {
        process::ProcessorModule* m = net.module(id);
        process::Process* p = m != nullptr ? m->process(m->root()) : nullptr;
        return p != nullptr ? std::string(p->engine().state_name()) : std::string();
    };
    out.ip_state = root_state(inst->module("ip"));
    ObjId arp = inst->module("arp");
    if (arp == process::kInvalidObjId) arp = inst->module("ARP");
    REQUIRE(arp != process::kInvalidObjId);
    out.arp_state = root_state(arp);
    return out;
}

}  // namespace

// Under the defaults every one of the nine is the same LAN: what the reference's source says its
// MAC has done by the end of t = 0, and still holds at 10 ms.
//  - It registered ONE process record under protocol "mac", node_type "lan_mac", with the
//    `number_of_workstations` default 10 as "wkstn count" (ref/src/llm_mac.pr.c:928-938), and no
//    "sub_protocol": that is written only for a shared LAN (:940-946), and the default
//    `LAN_technology` is "Switched" (src/ref_prm_defaults.inc; K133).
//  - After its second self interrupt it published the address the auto-assignment gave it
//    (:5384-5394, :954-960): `MAC Parameters.Address` defaults to "Auto Assigned" (-2) and the
//    resolved address is not negative.
//  - It is in `idle`, the state `reg` goes to (:5486).
//  - Nothing ends the run: it reaches the 10 ms (since #353; until then it ended at t = 0 on I23).
//  - IP is in `inactive` (no interface rows; see the head of this file) and ARP waits in `WAIT`.
TEST_CASE("each library LAN device runs its llm_mac through its initialisation under the defaults",
          "[devices][coverage][llm]") {
    for (const char* name : kLans) {
        INFO("device " << name);
        const LanRun r = run_lan(name);
        CHECK(r.ran);
        CHECK(r.mac_state == "idle");
        CHECK(r.mac_records == 1);
        CHECK(r.node_type == "lan_mac");
        CHECK(r.sub_protocol.empty());
        REQUIRE(r.wkstn_count.has_value());
        CHECK(*r.wkstn_count == 10.0);
        REQUIRE(r.address.has_value());
        CHECK(*r.address >= 0.0);
        INFO("end: " << r.end_message);
        CHECK_FALSE(r.ended);
        CHECK(r.ip_state == "inactive");
        CHECK(r.arp_state == "WAIT");
    }
}

// One partition, any thread count: the same. llm_mac is refused in more than one partition
// (refport/tests/test_llm_mac.cpp, ctest netlab_refport_refuses_llm_mac_two_partitions).
TEST_CASE("a library LAN device's run is the same at every thread count", "[devices][coverage][llm]") {
    for (const char* name : {"eth_shared_lan_adv", "eth10T64_lan_adv"}) {
        INFO("device " << name);
        const LanRun one = run_lan(name, 1);
        for (const std::uint32_t t : {2u, 4u}) {
            INFO("threads " << t);
            CHECK(run_lan(name, t) == one);
        }
    }
}
