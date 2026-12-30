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
#include <tuple>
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

std::vector<std::vector<std::string>> tsv_rows(const fs::path& p);

// The rows of a tab-separated library file, its '#' header line left out.
std::vector<std::vector<std::string>> tsv_rows(const fs::path& p) {
    std::vector<std::vector<std::string>> out;
    std::istringstream in(read_file(p));
    for (std::string line; std::getline(in, line);) {
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> col;
        for (std::size_t b = 0;;) {
            const auto t = line.find('\t', b);
            col.push_back(line.substr(b, t == std::string::npos ? std::string::npos : t - b));
            if (t == std::string::npos) break;
            b = t + 1;
        }
        out.push_back(std::move(col));
    }
    return out;
}

std::vector<Loaded> parse_library() {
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

// Parsed once per test binary: the documents carry the node models' attribute values from
// 2026-12-28 (32 MB), and parsing them in every test case made this binary ten times slower.
const std::vector<Loaded>& load_library() {
    static const std::vector<Loaded> lib = parse_library();
    return lib;
}

}  // namespace

TEST_CASE("every device library document loads and round-trips through the binary format", "[model][devices]") {
    const auto& lib = load_library();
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
    const auto& lib = load_library();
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
    const auto& lib = load_library();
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
        // The module attribute values the device carries: a process module had none before them.
        std::int64_t carried = 0;
        for (const auto& m : nm.modules)
            if (m.kind == ModuleKind::Processor || m.kind == ModuleKind::Queue)
                carried += static_cast<std::int64_t>(m.attrs.size());
        CHECK(column("attrs_carried") == carried);
        column("attrs_restated");
        column("attrs_refused");
        column("attrs_out_of_scope");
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

// Finding K115: every statistic wire carries the triggers its .nd.m stores, decoded from the
// reference's OPC_TRIG_* bit set by sim/tools/opnet/nodelib_import.py. Counted from the documents
// on 2026-12-24 and asserted, so a re-import that loses or reshapes them is red here: of the 3039
// wires, 1652 fire on both edges (bit set 0x3), 1285 have the rising edge disabled and the falling
// edge enabled (0x2; 1092 of them `point-to-point transmitter.busy`), and 102 fire on neither edge
// -- 25 with no trigger at all (0x0), 55 bus receivers' collision status on a high threshold of 1
// (0x10), 22 radio receivers' received power on a low and a high threshold (0x30).
TEST_CASE("every library statistic wire carries the reference's triggers", "[model][devices][k115]") {
    std::size_t wires = 0, both = 0, falling_only = 0, neither = 0, ptp_busy_falling = 0, none = 0, high_only = 0,
                low_high = 0, other = 0;
    std::optional<Connection> probe_wire, wlan_tx, wlan_rx;
    for (const auto& l : load_library()) {
        CHECK(l.model.format_minor == kStatwireTriggerMinor);
        for (const auto& nm : l.model.node_models)
            for (const auto& c : nm.connections) {
                if (c.kind != ConnKind::StatWire) {
                    CHECK(c.triggers.is_default());
                    continue;
                }
                ++wires;
                const WireTriggers& t = c.triggers;
                CHECK_FALSE(t.repeated);       // no shipped wire sets OPC_TRIG_REPEAT
                CHECK_FALSE(t.zero_crossing);  // nor OPC_TRIG_ZERO_CROSSING
                if (t.rising && t.falling && !t.low && !t.high) ++both;
                else if (!t.rising && t.falling && !t.low && !t.high) {
                    ++falling_only;
                    if (c.src_stat == "[0].point-to-point transmitter.busy") ++ptp_busy_falling;
                } else if (!t.rising && !t.falling) {
                    ++neither;
                    if (!t.low && !t.high) ++none;
                    else if (!t.low && t.high) ++high_only;
                    else if (t.low && t.high) ++low_high;
                    else ++other;
                } else {
                    ++other;
                }
                if (nm.name == "ethcoax_station_adv" && c.name == "stat_0") probe_wire = c;
                if (nm.name == "wlan_station_adv" && c.name == "txstat") wlan_tx = c;
                if (nm.name == "wlan_station_adv" && c.name == "rxstat") wlan_rx = c;
            }
    }
    CHECK(wires == 3039);
    CHECK(both == 1652);
    CHECK(falling_only == 1285);
    CHECK(ptp_busy_falling == 1092);
    CHECK(neither == 102);
    CHECK(none == 25);
    CHECK(high_only == 55);
    CHECK(low_high == 22);
    CHECK(other == 0);
    // The one wire a reference run printed: ethcoax_station_adv's stat_0 (`Frame Waiting`),
    // "rising=0 falling=1" on all three nodes of sim/tools/opnet/probes/k88-k89-bus/run.txt.
    REQUIRE(probe_wire.has_value());
    CHECK(probe_wire->src_stat == "Ethcoax.Frame Waiting");
    CHECK_FALSE(probe_wire->triggers.rising);
    CHECK(probe_wire->triggers.falling);
    // The two wires a second reference run printed at begsim, every trigger attribute of each
    // (wlan_station_adv, node a; sim/tools/opnet/probes/statwire-triggers-wlan/begsim-node-a.txt):
    // txstat rising 0, falling 1, both thresholds OPC_BOOLDBL_DISABLED; rxstat rising 0, falling
    // 0, a LIVE low threshold at 0.0, and a high one at the MAC's reception threshold (the node
    // model stores 3.16e-13, and wlan_mac.pr.c:1608-1613 has already written 3.1622776601683797e-13
    // over it by begsim). A threshold of 0.0 is a trigger at zero, not one that is off.
    REQUIRE(wlan_tx.has_value());
    CHECK(wlan_tx->triggers == WireTriggers{.rising = false, .falling = true});
    REQUIRE(wlan_rx.has_value());
    CHECK(wlan_rx->triggers == WireTriggers{.rising = false, .falling = false, .low = 0.0, .high = 3.16e-13});
    CHECK(wlan_rx->triggers.low.has_value());
}

// The values a node model sets on its process modules (sim/tools/opnet/nodelib_attrs.py,
// sim/docs/node-models.md section 2b). module_attrs.tsv records every assignment of every imported
// node model and what became of it; a `carried` one is in the documents and nothing else is, so
// the file and the documents cannot drift apart. The counts are asserted, so a re-import that
// types more or fewer is red here and has to say why: the import of 2026-12-28, and since
// 2026-12-30 (branch sim/device-stale-fields) a row field the .pr.m's row no longer declares is
// dropped and named in the record's detail, `dropped <path>: <reason>`, instead of refusing the
// whole value. kFieldsDropped counts those fields, and the rest split them by what the row now
// declares under that name deeper down (nodelib_attrs.moved): kFieldsDroppedLost, a field whose
// default the value differs from; kFieldsDroppedEqual, one whose default it equals;
// kFieldsDroppedUntyped, one where it does not type -- all 285 are `Redistribution` "Off", a symbol
// the moved field's map no longer holds, left for the branch that applies the routing families (C3).
namespace {
constexpr std::size_t kAttrsCarried = 3183, kAttrsRestated = 15879, kAttrsRefused = 4071, kAttrsOutOfScope = 5230;
constexpr std::size_t kFieldsDropped = 5279, kFieldsDroppedLost = 0, kFieldsDroppedEqual = 694,
                      kFieldsDroppedUntyped = 285, kFieldsDroppedRedistributionOff = 285;
}  // namespace

TEST_CASE("module_attrs.tsv accounts for every module attribute value the documents carry",
          "[model][devices][module-attrs]") {
    std::set<std::tuple<std::string, std::string, std::string>> in_docs;
    for (const auto& l : load_library())
        for (const auto& nm : l.model.node_models)
            for (const auto& m : nm.modules)
                if (m.kind == ModuleKind::Processor || m.kind == ModuleKind::Queue)
                    for (const auto& a : m.attrs) {
                        INFO(nm.name << " " << m.name << " " << a.name);
                        CHECK_FALSE(a.name.ends_with(" preset"));  // the preset table's spelling
                        in_docs.emplace(nm.name, m.name, a.name);
                    }
    std::set<std::tuple<std::string, std::string, std::string>> carried;
    std::map<std::string, std::size_t> status;
    std::size_t dropped = 0, lost = 0, equal = 0, untyped = 0, redistribution_off = 0;
    // The detail of a carried or restated value: its restatement, then each field dropped, as
    // `dropped <attribute>/[row]/.../<field>: the row declares no such attribute[; ...]`.
    const auto drops = [&](std::string_view detail, const std::string& attr) {
        static constexpr std::string_view kSep = "; dropped ";
        if (detail.empty()) return true;
        if (detail.starts_with("dropped ")) detail.remove_prefix(8);
        else if (detail.starts_with(kSep)) detail.remove_prefix(kSep.size());
        else return false;
        for (;;) {
            const auto next = detail.find(kSep);
            const std::string_view one = detail.substr(0, next);
            if (!one.starts_with(attr + "/[") || one.find(": the row declares no such attribute") == std::string_view::npos)
                return false;
            ++dropped;
            if (one.ends_with("and this value differs from its default there")) ++lost;
            if (one.ends_with("whose default this value equals")) ++equal;
            if (one.find(", where this value does not type (") != std::string_view::npos) {
                ++untyped;
                if (one.ends_with("/Redistribution, where this value does not type (attribute 'Redistribution' names "
                                  "symbol 'Off', which its map does not hold)"))
                    ++redistribution_off;
            }
            if (next == std::string_view::npos) return true;
            detail.remove_prefix(next + kSep.size());
        }
    };
    for (const auto& r : tsv_rows(library_dir() / "module_attrs.tsv")) {
        REQUIRE(r.size() == 7);
        INFO("module_attrs.tsv: " << r[0] << " " << r[1] << " " << r[2] << " " << r[5] << " " << r[6]);
        ++status[r[5]];
        if (r[5] == "carried") {
            CHECK(carried.emplace(r[0], r[1], r[2]).second);
            CHECK(drops(r[6], r[2]));
        } else if (r[5] == "refused" || r[5] == "out of scope") {
            CHECK_FALSE(r[6].empty());
            CHECK(r[6].find("dropped ") == std::string::npos);
        } else {
            CHECK(r[5] == "restates");
            CHECK(r[6].starts_with("equal to the declared default"));
            CHECK(drops(r[6].substr(std::string_view("equal to the declared default").size()), r[2]));
        }
    }
    CHECK(dropped == kFieldsDropped);
    CHECK(lost == kFieldsDroppedLost);
    CHECK(equal == kFieldsDroppedEqual);
    CHECK(untyped == kFieldsDroppedUntyped);
    CHECK(redistribution_off == kFieldsDroppedRedistributionOff);
    CHECK(carried == in_docs);
    CHECK(status.size() == 4);
    CHECK(status["carried"] == kAttrsCarried);
    CHECK(status["restates"] == kAttrsRestated);
    CHECK(status["refused"] == kAttrsRefused);
    CHECK(status["out of scope"] == kAttrsOutOfScope);
}

// Finding K117's preset table, module_attr_presets.tsv, read `MAC Parameters` of the four MAC
// models out of the .nd.m strings; the documents now carry the same choice as a typed value. Every
// row of the table is reproduced: "Default (Host)" is the model's own default and restates it,
// "Default (Switch)" is carried. The documents carry one more than the table's 1229: the token-ring
// MAC of tr_pkt_analyzer_adv, whose node model spells "Default (Switch)" out field by field and
// which the table's script refuses (it reads spelled-out values for ethernet_mac_v2 only). That is
// the 1,230 the classifier counted. Every carried value of one MAC model is the same value.
TEST_CASE("the documents' typed MAC Parameters reproduce module_attr_presets.tsv",
          "[model][devices][module-attrs][k117]") {
    const std::set<std::string> macs{"eth_mac_v2", "ethernet_mac_v2", "fddi_mac_v4", "tr_mac_op_v2"};
    std::map<std::pair<std::string, std::string>, const Module*> mods;
    const auto& lib = load_library();
    for (const auto& l : lib)
        for (const auto& nm : l.model.node_models)
            for (const auto& m : nm.modules) mods.emplace(std::pair{nm.name, m.name}, &m);
    std::map<std::pair<std::string, std::string>, std::string> st;
    for (const auto& r : tsv_rows(library_dir() / "module_attrs.tsv"))
        if (r[2] == "MAC Parameters") st.emplace(std::pair{r[0], r[1]}, r[5]);
    const auto mac_params = [](const Module& m) -> const Value* {
        for (const auto& a : m.attrs)
            if (a.name == "MAC Parameters") return &a.value;
        return nullptr;
    };

    std::size_t host = 0, sw = 0;
    std::set<std::pair<std::string, std::string>> table;
    for (const auto& r : tsv_rows(library_dir() / "module_attr_presets.tsv")) {
        REQUIRE(r.size() == 4);
        const std::pair key{r[0], r[1]};
        INFO("preset " << r[0] << " " << r[1] << " " << r[3]);
        table.insert(key);
        REQUIRE(mods.contains(key));
        REQUIRE(st.contains(key));
        if (r[3] == "Default (Switch)") {
            ++sw;
            CHECK(st[key] == "carried");
            CHECK(mac_params(*mods[key]) != nullptr);
        } else {
            REQUIRE(r[3] == "Default (Host)");
            ++host;
            CHECK(st[key] == "restates");
            CHECK(mac_params(*mods[key]) == nullptr);
        }
    }
    CHECK(sw == 1229);
    CHECK(host == 513);

    std::map<std::string, const Value*> first;
    std::size_t carried = 0;
    std::vector<std::pair<std::string, std::string>> beyond;
    for (const auto& [key, m] : mods) {
        if (!macs.contains(m->process_model)) continue;
        const Value* v = mac_params(*m);
        if (v == nullptr) continue;
        ++carried;
        INFO(key.first << " " << key.second << " " << m->process_model);
        if (!table.contains(key)) beyond.push_back(key);
        auto [it, fresh] = first.emplace(m->process_model, v);
        if (!fresh) CHECK(*it->second == *v);
    }
    CHECK(carried == 1230);
    CHECK(beyond == std::vector<std::pair<std::string, std::string>>{{"tr_pkt_analyzer_adv", "mac"}});
}
