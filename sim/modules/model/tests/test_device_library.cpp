// The reference device library under sim/modules/model/library/devices/: every document loads,
// validates, survives the binary round trip, and is structurally well formed -- every stream
// endpoint resolves to a module that may sit at that end and whose channel count admits the
// index, every statistic wire names a source statistic its source module can write, and the
// instat indices into one module are 0..n-1 in document order, which is the only order netmodel
// can reproduce (`kAutoWireIndex`). index.json is checked against the documents, so the census
// cannot drift away from the data it counts.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "json_codec.hpp"
#include "netlab/model/io.hpp"

using namespace netlab::model;
namespace fs = std::filesystem;

namespace {

std::string read_file(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

fs::path library_dir() { return fs::path(NLM_DEVICE_LIB_DIR); }

std::vector<fs::path> family_files() {
    std::vector<fs::path> out;
    for (const auto& e : fs::directory_iterator(library_dir())) {
        if (e.path().extension() != ".json") continue;
        if (e.path().filename() == "index.json") continue;
        out.push_back(e.path());
    }
    std::sort(out.begin(), out.end());
    return out;
}

const Module* find_module(const NodeModel& nm, const std::string& name) {
    for (const auto& m : nm.modules)
        if (m.name == name) return &m;
    return nullptr;
}

// A transceiver's `channel count` attribute; 0 for a module that is not a transceiver.
std::int64_t channel_count(const Module& m) {
    if (m.kind != ModuleKind::Transmitter && m.kind != ModuleKind::Receiver) return 0;
    for (const auto& a : m.attrs)
        if (a.name == "channel count" && a.value.kind == ValueKind::Int) return a.value.i;
    return 0;
}

std::optional<std::int64_t> as_index(const std::string& s) {
    std::int64_t v = 0;
    const auto* end = s.data() + s.size();
    auto [p, ec] = std::from_chars(s.data(), end, v);
    if (ec != std::errc{} || p != end) return std::nullopt;
    return v;
}

// The reference spells a transceiver's own statistics `[<channel>].<kind>.<name>`; everything
// else a module writes is a plain name. A statwire from a transceiver must therefore name a
// channel the module has, and a statwire from a process module must name something at all.
bool transceiver_stat_ok(const Module& src, const std::string& stat, std::string& why) {
    if (stat.empty() || stat.front() != '[') {
        why = "a transceiver statistic must be written '[<channel>].<kind>.<name>'";
        return false;
    }
    const auto close = stat.find(']');
    if (close == std::string::npos || close < 2) {
        why = "no channel index";
        return false;
    }
    auto ch = as_index(stat.substr(1, close - 1));
    if (!ch) {
        why = "channel index is not a number";
        return false;
    }
    if (*ch >= channel_count(src)) {
        why = "channel " + std::to_string(*ch) + " beyond the module's channel count";
        return false;
    }
    if (close + 2 >= stat.size() || stat[close + 1] != '.') {
        why = "no statistic name after the channel";
        return false;
    }
    return true;
}

// The three shipped models that wire a stream to channel 1 of a one-channel transceiver.
constexpr std::array<std::string_view, 3> kChannelIndexAnomalies{
    "atm4_ethcoax_tr_slip8_gtwy_adv", "atm_ethernet4_slip4_srp_router_adv", "ethernet_slip_firewall_adv"};

struct Loaded {
    std::string family;
    Model model;
};

std::vector<Loaded> load_library() {
    std::vector<Loaded> out;
    for (const auto& f : family_files()) {
        const auto text = read_file(f);
        INFO("family document " << f.filename().string());
        auto m = json::from_json(text);
        REQUIRE(m.has_value());
        REQUIRE(validate(*m).has_value());
        out.push_back(Loaded{f.stem().string(), std::move(*m)});
    }
    return out;
}

}  // namespace

TEST_CASE("every device library document loads and round-trips through the binary format", "[model][devices]") {
    const auto lib = load_library();
    REQUIRE_FALSE(lib.empty());
    std::size_t devices = 0;
    for (const auto& l : lib) {
        INFO("family " << l.family);
        CHECK_FALSE(l.model.node_models.empty());
        auto bytes = write(l.model);
        REQUIRE(bytes.has_value());
        auto back = load(*bytes);
        REQUIRE(back.has_value());
        // "Read the old, write the new": the writer always stamps the CURRENT format minor, which
        // test_roundtrip.cpp asserts directly. These documents declare the minor they were imported
        // at (3, the first with a self description), which a later minor will leave behind, so the
        // stamp is checked explicitly and then normalised, instead of being left to coincide.
        CHECK(back->format_minor == kFormatMinor);
        Model want = l.model;
        want.format_minor = kFormatMinor;
        CHECK(*back == want);
        devices += l.model.node_models.size();
    }
    // The library is the reference's device census, not a handful of samples.
    CHECK(devices >= 100);
}

// The self description is the node model's own, in its order and with its comparator: read from the
// EMA export of each .nd.m and checked against the .nd.m bytes for the 382 models both cover
// (sim/docs/node-models.md 1b). The four Cisco models are the ones whose characteristics a ported
// caller reads (ams_atm_layer_v3.pr.c:254, bridge_dispatch_v2.pr.c:1721, ospf_lsa_v3.ex.c:294).
TEST_CASE("the node models' self descriptions are carried as the reference stores them",
          "[model][devices][selfdesc]") {
    const auto lib = load_library();
    std::map<std::string, std::vector<SelfdescCharacteristic>> sd;
    std::size_t with = 0, without = 0;
    for (const auto& l : lib)
        for (const auto& nm : l.model.node_models) {
            sd[nm.name] = nm.selfdesc;
            (nm.selfdesc.empty() ? without : with) += 1;
        }
    using C = SelfdescComparator;
    CHECK(sd.at("ethernet4_slip4_srp_router_adv") ==
          std::vector<SelfdescCharacteristic>{{"Vendor", C::Equals, "Cisco Systems"}, {"machine type", C::Equals, "router"}});
    CHECK(sd.at("atm_ethernet4_slip4_srp_router_adv") == sd.at("ethernet4_slip4_srp_router_adv"));
    CHECK(sd.at("srp_station") ==
          std::vector<SelfdescCharacteristic>{{"machine type", C::Equals, "station"}, {"vendor", C::Equals, "Cisco Systems"}});
    CHECK(sd.at("srp_tos_station") == sd.at("srp_station"));
    CHECK(sd.at("atm4_crossconn_adv") ==
          std::vector<SelfdescCharacteristic>{{"machine type", C::Equals, "switch"}, {"Model Attributes", C::Is, "14.5.A-January18-2008"}});
    CHECK(sd.at("zigbee_station_adv").empty());
    CHECK(with == 390);
    CHECK(without == 11);
}

TEST_CASE("every device is structurally well formed", "[model][devices]") {
    for (const auto& l : load_library()) {
        for (const auto& nm : l.model.node_models) {
            INFO(l.family << '/' << nm.name);
            // A module-less node model is a real kind of device in the reference: a configuration
            // node, which carries attribute definitions and nothing else (`flan_config`,
            // `import_info`). It has no wiring either.
            if (nm.modules.empty()) {
                CHECK(nm.connections.empty());
                continue;
            }

            // Every processor and queue names a process model the document declares. `validate`
            // already refuses an unknown one; this pins that none of them is left blank.
            for (const auto& m : nm.modules) {
                INFO("module " << m.name);
                if (m.kind == ModuleKind::Processor || m.kind == ModuleKind::Queue)
                    CHECK_FALSE(m.process_model.empty());
                if (m.kind == ModuleKind::Transmitter || m.kind == ModuleKind::Receiver)
                    CHECK(channel_count(m) >= 1);
            }

            std::map<std::string, std::vector<std::int64_t>> instats;  // destination -> indices in order
            for (const auto& c : nm.connections) {
                INFO("connection " << c.name);
                const Module* src = find_module(nm, c.src_module);
                const Module* dst = find_module(nm, c.dst_module);
                REQUIRE(src != nullptr);
                REQUIRE(dst != nullptr);
                if (c.kind == ConnKind::Stream) {
                    // A stream that ends on a transceiver ends on one of its channels. Three
                    // shipped models break this and are extracted as they stand: a MAC reaches
                    // stream 1 of a transmitter and of a receiver that each declare one channel.
                    const bool known = std::find(kChannelIndexAnomalies.begin(), kChannelIndexAnomalies.end(),
                                                 nm.name) != kChannelIndexAnomalies.end();
                    if (const auto n = channel_count(*src); n > 0 && !known) CHECK(c.src_index < n);
                    if (const auto n = channel_count(*dst); n > 0 && !known) CHECK(c.dst_index < n);
                } else {
                    CHECK_FALSE(c.src_stat.empty());
                    if (channel_count(*src) > 0) {
                        std::string why;
                        INFO("source statistic '" << c.src_stat << "': " << why);
                        CHECK(transceiver_stat_ok(*src, c.src_stat, why));
                    }
                    auto idx = as_index(c.dst_stat);
                    REQUIRE(idx.has_value());
                    instats[c.dst_module].push_back(*idx);
                }
            }
            // netmodel numbers a statwire by how many already enter its destination, so the
            // document's order has to BE the reference's instat numbering.
            for (const auto& [dst, idxs] : instats) {
                INFO("instats into " << dst);
                for (std::size_t i = 0; i < idxs.size(); ++i) CHECK(idxs[i] == static_cast<std::int64_t>(i));
            }
        }
    }
}

TEST_CASE("index.tsv counts what the device documents hold", "[model][devices]") {
    const auto text = read_file(library_dir() / "index.tsv");
    REQUIRE_FALSE(text.empty());

    std::map<std::string, const NodeModel*> devices;
    std::map<std::string, std::string> family_of;
    const auto lib = load_library();
    for (const auto& l : lib)
        for (const auto& nm : l.model.node_models) {
            devices.emplace(nm.name, &nm);
            family_of.emplace(nm.name, l.family);
        }

    std::set<std::string> listed;
    std::vector<std::string> header;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        if (line.empty()) continue;
        std::vector<std::string> col;
        for (std::size_t b = 0;;) {
            const auto t = line.find('\t', b);
            col.push_back(line.substr(b, t == std::string::npos ? std::string::npos : t - b));
            if (t == std::string::npos) break;
            b = t + 1;
        }
        if (line[0] == '#') {
            col[0] = col[0].substr(1);
            header = col;
            continue;
        }
        REQUIRE_FALSE(header.empty());
        REQUIRE(col.size() == header.size());
        const std::string& name = col[0];
        INFO("index row " << name);
        auto it = devices.find(name);
        REQUIRE(it != devices.end());
        listed.insert(name);
        const NodeModel& nm = *it->second;
        auto column = [&](const char* key) -> std::int64_t {
            const auto f = std::find(header.begin(), header.end(), key);
            REQUIRE(f != header.end());
            auto v = as_index(col[static_cast<std::size_t>(f - header.begin())]);
            REQUIRE(v.has_value());
            return *v;
        };
        const auto count_kind = [&](ModuleKind k) {
            return static_cast<std::int64_t>(std::count_if(nm.modules.begin(), nm.modules.end(),
                                                           [&](const Module& m) { return m.kind == k; }));
        };
        const auto count_conn = [&](ConnKind k) {
            return static_cast<std::int64_t>(std::count_if(nm.connections.begin(), nm.connections.end(),
                                                           [&](const Connection& c) { return c.kind == k; }));
        };
        CHECK(col[1] == family_of[name]);
        CHECK(column("modules") == count_kind(ModuleKind::Processor) + count_kind(ModuleKind::Queue));
        CHECK(column("transmitters") == count_kind(ModuleKind::Transmitter));
        CHECK(column("receivers") == count_kind(ModuleKind::Receiver));
        CHECK(column("streams") == count_conn(ConnKind::Stream));
        CHECK(column("stat_wires") == count_conn(ConnKind::StatWire));
        std::int64_t tx_ch = 0, rx_ch = 0;
        for (const auto& m : nm.modules) {
            if (m.kind == ModuleKind::Transmitter) tx_ch += channel_count(m);
            if (m.kind == ModuleKind::Receiver) rx_ch += channel_count(m);
        }
        CHECK(column("tx_channels") == tx_ch);
        CHECK(column("rx_channels") == rx_ch);
        // The process models the device needs, exactly as its modules name them.
        std::set<std::string> needed;
        for (const auto& m : nm.modules)
            if (!m.process_model.empty()) needed.insert(m.process_model);
        const auto f = std::find(header.begin(), header.end(), "process_models");
        REQUIRE(f != header.end());
        const std::string& list = col[static_cast<std::size_t>(f - header.begin())];
        std::set<std::string> said;
        for (std::size_t b = 0; b < list.size();) {
            const auto c = list.find(',', b);
            said.insert(list.substr(b, c == std::string::npos ? std::string::npos : c - b));
            if (c == std::string::npos) break;
            b = c + 1;
        }
        CHECK(said == needed);
    }
    CHECK(listed.size() == devices.size());

    // A device the schema refuses is left out of the library and named in skipped.tsv, so the
    // two files together account for every node model the extractor read.
    const auto skipped = read_file(library_dir() / "skipped.tsv");
    std::istringstream sk(skipped);
    for (std::string line; std::getline(sk, line);) {
        if (line.empty() || line[0] == '#') continue;
        const auto t = line.find('\t');
        REQUIRE(t != std::string::npos);
        const std::string name = line.substr(0, t);
        INFO("skipped device " << name);
        CHECK(devices.find(name) == devices.end());
        CHECK(listed.find(name) == listed.end());
    }
}
