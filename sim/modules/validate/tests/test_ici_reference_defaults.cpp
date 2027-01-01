// Every ICI format this tree declares under a reference file's name declares that file's defaults.
//
// Why this test exists. An ICI attribute nobody has written reads as the default its format
// declares. A format of ours that declares none where the reference's file declares -1 hands a
// reader 0 -- or, while an undeclared attribute still fails the get (finding K2), whatever fallback
// the reader happened to write, which is a second, private copy of the default that the next reader
// does not have. Finding K1 was that defect in the encap ICIs: a TTL of zero on every TCP segment.
//
// Until 2026-12-25 the check was sim/tools/opnet/ici_default_check.py reading our C++ with regular
// expressions. It saw the formats written as `FormatDef <name>()` and no others -- 9 of the
// 47 reference formats this tree declares -- and it was not a ctest, because it needed the
// installation. This reads the REGISTERED formats, all of them, against
// sim/tools/opnet/ici_reference_defaults.tsv, which that tool now only generates.
//
// The rule, per attribute of the reference's file:
//   * declared default  -> ours declares the same value. A `structure` attribute's declared nil
//     (`OPC_NIL`, or `0`) is the nil of whatever carries it here: 0, 0.0 or "".
//   * EMPTY default     -> ours declares none, or the zero of the kind (0, 0.0, ""). The two read
//     the same: the reference's kernel answers an attribute nobody set with 0 or nil and SUCCESS
//     whether its file declares a default or not (finding K2, measured 2026-12-24), and so does
//     ours. Until 2026-12-25 ours failed that get, and this line demanded that none be declared.
// Three lists pin what is deliberately otherwise, each entry by name and with its reason, and each
// list is exact in both directions: an entry the declarations no longer need fails the test.
#include <cstdint>
#include <fstream>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <variant>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "format_census.hpp"

using namespace netlab;

namespace {

struct RefAttr {
    std::string name, kind, dflt;
};

// format name (the file's basename) -> its attributes in file order.
std::map<std::string, std::vector<RefAttr>> load_reference() {
    std::map<std::string, std::vector<RefAttr>> out;
    std::ifstream in(NETLAB_ICI_REFERENCE_DEFAULTS);
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> col;
        std::size_t at = 0;
        for (;;) {
            const auto tab = line.find('\t', at);
            col.push_back(line.substr(at, tab == std::string::npos ? tab : tab - at));
            if (tab == std::string::npos) break;
            at = tab + 1;
        }
        if (col.size() != 4) continue;
        const auto slash = col[0].rfind('/');
        out[col[0].substr(slash == std::string::npos ? 0 : slash + 1)].push_back({col[1], col[2], col[3]});
    }
    return out;
}

// The kernel's value of a default the file spells as a name (sim/modules/refport/include/opnet.h,
// finding K57). Whether the reference's ICI reader resolves the name is not measured; no model
// here reads one of these attributes unwritten.
std::optional<long double> symbol(const std::string& s) {
    if (s == "OPC_INT_UNDEF") return 2147483646.0L;
    if (s == "OPC_INT_INVALID") return -2147483645.0L;
    if (s == "OPC_NIL" || s == "0PC_NIL") return 0.0L;  // the second is the reference's own typo
    return std::nullopt;
}

std::optional<long double> number(const std::string& s) {
    if (auto v = symbol(s)) return v;
    try {
        std::size_t used = 0;
        const long double v = std::stold(s, &used);
        if (used == s.size()) return v;
    } catch (...) {
    }
    return std::nullopt;
}

std::string shown(const packet::FieldDef& fd) {
    if (!fd.initial) return "no default";
    return "default " + std::visit(
                            []<class T>(const T& v) -> std::string {
                                if constexpr (std::is_same_v<T, std::string>) return '"' + v + '"';
                                else return std::to_string(v);
                            },
                            *fd.initial);
}

// What is wrong with `fd` as a declaration of `a`, or nothing.
std::optional<std::string> disagreement(const RefAttr& a, const packet::FieldDef& fd) {
    using packet::FieldKind;
    const bool carries_no_default =
        fd.kind == FieldKind::Packet || fd.kind == FieldKind::Bytes || fd.kind == FieldKind::Struct;
    if (a.dflt.empty()) {
        if (!fd.initial) return std::nullopt;
        const bool zero = std::visit(
            []<class T>(const T& v) -> bool {
                if constexpr (std::is_same_v<T, std::string>) return v.empty();
                else return v == T{};
            },
            *fd.initial);
        if (!zero) return "the reference declares no default, which reads as 0 or nil; ours has " + shown(fd);
        return std::nullopt;
    }
    if (carries_no_default) {
        // A nested packet, byte string or structure field starts empty and has no other state;
        // that IS its nil, and only a declared nil can be asked of it.
        if (a.kind == "structure" && symbol(a.dflt) == 0.0L) return std::nullopt;
        if (a.kind == "structure" && a.dflt == "0") return std::nullopt;
        return "the reference declares " + a.dflt + ", which this field kind cannot carry";
    }
    if (!fd.initial) return "the reference declares " + a.dflt + ", ours has no default";
    if (const auto* s = std::get_if<std::string>(&*fd.initial)) {
        // A string carries a structure (an address as text); its nil is "".
        if (a.kind == "structure" && number(a.dflt) == 0.0L && s->empty()) return std::nullopt;
        return "the reference declares " + a.dflt + ", ours has " + shown(fd);
    }
    const auto want = number(a.dflt);
    if (!want) return "the reference declares " + a.dflt + ", which this test cannot read";
    const long double have = std::visit(
        []<class T>(const T& v) -> long double {
            if constexpr (std::is_same_v<T, std::string>) return 0.0L;
            else return static_cast<long double>(v);
        },
        *fd.initial);
    if (have != *want) return "the reference declares " + a.dflt + ", ours has " + shown(fd);
    return std::nullopt;
}

using Pins = std::map<std::string, std::string>;  // "format/attribute" -> why

// A reference attribute this tree does not declare under its own name.
const Pins& carried_otherwise() {
    static const Pins p = {
        {"bridge_indication/serviced_pkt_info",
         "the file's one structure, the dispatch's serviced-packet record: its members travel as attributes of their own names"},
        {"ip_qos_info/rte_map_set_info",
         "a route map's set clauses for the output interface; not carried, nothing here writes or reads it"},
        {"ip_rte_ind_v4/rte_map_set_info",
         "as ip_qos_info's: not carried, nothing here writes or reads it"},
        {"mac_request/hsrp_info",
         "not carried on this ICI; ip_mac_req, the ICI arp sends the MAC, carries it"},
    };
    return p;
}

// An attribute declared under the reference's name whose default is deliberately not the file's.
const Pins& default_is_ours() {
    static const Pins p = {
        {"tpal_ind/interface received",
         "the invalid IPv4 address, so an indication for a session that has not received a datagram yet reads as no interface and not as 0.0.0.0"},
    };
    return p;
}

// An attribute of ours in a format that carries a reference file's name, which that file lacks.
const Pins& attribute_is_ours() {
    static const Pins p = {
        {"bridge_indication/dest_addr",
         "a member of the file's one structure, serviced_pkt_info"},
        {"bridge_indication/from_rsm",
         "a member of the file's one structure, serviced_pkt_info"},
        {"bridge_indication/in_strm",
         "a member of the file's one structure, serviced_pkt_info"},
        {"bridge_indication/port_no",
         "a member of the file's one structure, serviced_pkt_info"},
        {"bridge_indication/protocol_type",
         "a member of the file's one structure, serviced_pkt_info"},
        {"bridge_indication/pvid",
         "a member of the file's one structure, serviced_pkt_info"},
        {"bridge_indication/src_addr",
         "a member of the file's one structure, serviced_pkt_info"},
        {"bridge_indication/time_stamp",
         "a member of the file's one structure, serviced_pkt_info"},
        {"bridge_indication/user_priority",
         "a member of the file's one structure, serviced_pkt_info"},
        {"ip_arp_req_v4/next_addr family",
         "the file's one structure, next_addr, travels by value in three attributes; this is its address family"},
        {"ip_arp_req_v4/next_addr v6",
         "the IPv6 half of next_addr"},
        {"ip_encap_req_v4/DF",
         "spec 20.29: no standard transport can ask for do-not-fragment; this makes the flag reachable"},
        {"mac_request/vlan_id",
         "the VLAN a frame is sent on, which the reference carries inside the vlan_tag structure"},
        {"mac_request/vlan_tag_pri",
         "the priority of vlan_tag, which is an integer here and a structure in the file"},
        {"mac_request/vlan_tag_set",
         "whether vlan_tag holds a tag"},
        {"tpal_req/Want Indication",
         "the reference passes this as a C argument of its open function; udp's addition (validation.md section 26)"},
    };
    return p;
}

}  // namespace

TEST_CASE("an ICI format that carries a reference file's name declares that file's defaults", "[formats][ici]") {
    const auto reference = load_reference();
    REQUIRE(reference.size() == 138);  // the installation's `.ic.m` files; the table's own count

    std::set<std::string> matched;                 // reference formats some module declares
    std::map<std::string, std::set<std::string>> problems;  // "format/attribute: what" -> declarers
    std::set<std::string> used_carried, used_default, used_ours;

    const auto look = [&](const char* who, const packet::Format& f) {
        const auto it = reference.find(f.name());
        if (it == reference.end()) return;
        matched.insert(f.name());
        std::set<std::string> ref_names;
        for (const RefAttr& a : it->second) {
            ref_names.insert(a.name);
            const std::string key = f.name() + "/" + a.name;
            const packet::FieldDef* fd = nullptr;
            for (const auto& d : f.fields())
                if (d.name == a.name) fd = &d;
            if (fd == nullptr) {
                if (carried_otherwise().contains(key)) used_carried.insert(key);
                else problems[key + ": not declared (the reference: " + a.kind + ", default '" + a.dflt + "')"].insert(who);
                continue;
            }
            const auto wrong = disagreement(a, *fd);
            if (default_is_ours().contains(key)) {
                if (wrong) used_default.insert(key);
                continue;
            }
            if (wrong) problems[key + ": " + *wrong].insert(who);
        }
        for (const auto& d : f.fields()) {
            if (ref_names.contains(d.name)) continue;
            const std::string key = f.name() + "/" + d.name;
            if (attribute_is_ours().contains(key)) used_ours.insert(key);
            else problems[key + ": not an attribute of the reference's file (" + shown(d) + ")"].insert(who);
        }
    };
    format_census::for_each_module_format(look);
    format_census::for_each_ported_format(look);

    for (const auto& [what, who] : problems) {
        std::string by;
        for (const auto& w : who) by += (by.empty() ? "" : ", ") + w;
        INFO(what << "  [" << by << "]");
        FAIL_CHECK("an ICI declaration differs from the reference's format file");
    }
    // The other direction: a pin nothing needs any more must go, or the lists stop describing the
    // declarations.
    for (const auto& [key, why] : carried_otherwise()) {
        INFO(key << " is pinned as carried otherwise, but it is declared (or its format is gone)");
        CHECK(used_carried.contains(key));
    }
    for (const auto& [key, why] : default_is_ours()) {
        INFO(key << " is pinned as a default of ours, but it now agrees with the reference's file");
        CHECK(used_default.contains(key));
    }
    for (const auto& [key, why] : attribute_is_ours()) {
        INFO(key << " is pinned as an attribute of ours, but no format declares it");
        CHECK(used_ours.contains(key));
    }

    // How many of the reference's 138 ICI files a module here declares. Pinned so that a format
    // losing its registration -- and with it this test's view of it -- is a failure, not a silence.
    INFO("matched " << matched.size());
    CHECK(matched.size() == 47);
}

namespace {

// What is wrong with `fd`'s KIND as a declaration of `a`, or nothing. Added 2026-12-31 with finding
// K241: since then a reference model gets the reference's own declaration of every format no module
// declares, and a module's declaration wins wherever it has one, so a kind that differs from the
// file is a format a reference model reads differently from the reference. The file's `integer`
// carries no width, so any integer width agrees; a `structure` is a pointer, which an integer of 32
// bits or fewer cannot hold, and which this product also carries as text (finding K144), as a
// materialised structure, as a nested packet (ip_rte_slot) or as bytes.
std::optional<std::string> kind_disagreement(const RefAttr& a, const packet::FieldDef& fd) {
    using packet::FieldKind;
    const bool integer = fd.kind == FieldKind::Int || fd.kind == FieldKind::UInt;
    const auto ours = [&fd]() -> std::string {
        switch (fd.kind) {
            case FieldKind::UInt: return "an unsigned integer of " + std::to_string(fd.bits) + " bits";
            case FieldKind::Int: return "a signed integer of " + std::to_string(fd.bits) + " bits";
            case FieldKind::Double: return "a double";
            case FieldKind::String: return "a string";
            case FieldKind::Bytes: return "bytes";
            case FieldKind::Packet: return "a packet";
            case FieldKind::Struct: return "a structure";
        }
        return "?";
    };
    if (a.kind == "integer") {
        if (integer) return std::nullopt;
        return "the reference declares an integer, ours is " + ours();
    }
    if (a.kind == "double") {
        if (fd.kind == FieldKind::Double) return std::nullopt;
        return "the reference declares a double, ours is " + ours();
    }
    if (a.kind == "structure") {
        if (integer && fd.bits > 0 && fd.bits <= 32 && !fd.int64_type)
            return "the reference declares a structure (a pointer), ours is " + ours() + ", too narrow to hold one";
        if (fd.kind == FieldKind::Double) return "the reference declares a structure (a pointer), ours is a double";
        return std::nullopt;
    }
    return "the reference declares kind '" + a.kind + "', which this test does not know";
}

// A reference attribute declared under its own name whose kind deliberately differs from the file.
// Each is finding K245: the reference passes a pointer to a struct, this product the value, because
// a pointer value must not reach a result (sim/CONTRACT.md). The hazard, and which ported reference
// models could receive each ICI from one of our modules today (none), are in the finding.
const Pins& kind_is_ours() {
    static const Pins p = {
        {"ip_arp_req_v4/next_addr",
         "K245: the next hop travels by value in `next_addr family`, `next_addr` and `next_addr v6` "
         "(sim/modules/ip/include/netlab/ip/formats.hpp, sim/docs/spec-ethernet-arp.md section 13.8)"},
        {"mac_request/vlan_tag",
         "K245: the VLAN travels by value in `vlan_id`, `vlan_tag_set` and `vlan_tag_pri`; the integer "
         "`vlan_tag` is ours (sim/modules/ethernet/src/formats.cpp)"},
        {"tcp_command_v3/local_addr", "K245: an IPv4 address held by value (sim/modules/tcp/src/formats.cpp)"},
        {"tcp_command_v3/rem_addr", "K245: an IPv4 address held by value (sim/modules/tcp/src/formats.cpp)"},
        {"tcp_open_ind_inet/rem addr", "K245: an IPv4 address held by value (sim/modules/tcp/src/formats.cpp)"},
    };
    return p;
}

// A kind that differs from the file and is NOT deliberate: an open finding, pinned by its id so the
// gate stays green while it is open and fails the day it is fixed without the pin being removed.
const Pins& kind_is_an_open_finding() {
    static const Pins p = {
        {"gna_http_sess_info/pkt_id",
         "K244: the reference declares a double (the cache packet id, gna_http_cli.pr.c:867); ours a "
         "32-bit integer (sim/modules/apps/src/common.cpp)"},
    };
    return p;
}

}  // namespace

TEST_CASE("an ICI format that carries a reference file's name declares each attribute's kind as that file does",
          "[formats][ici][k241]") {
    const auto reference = load_reference();
    REQUIRE(reference.size() == 138);
    std::map<std::string, std::set<std::string>> problems;
    std::set<std::string> used;
    const auto look = [&](const char* who, const packet::Format& f) {
        const auto it = reference.find(f.name());
        if (it == reference.end()) return;
        for (const RefAttr& a : it->second) {
            for (const auto& d : f.fields()) {
                if (d.name != a.name) continue;
                const auto wrong = kind_disagreement(a, d);
                const std::string key = f.name() + "/" + a.name;
                if (kind_is_ours().contains(key) || kind_is_an_open_finding().contains(key)) {
                    if (wrong) used.insert(key);
                } else if (wrong) {
                    problems[key + ": " + *wrong].insert(who);
                }
            }
        }
    };
    format_census::for_each_module_format(look);
    format_census::for_each_ported_format(look);
    for (const auto& [what, who] : problems) {
        std::string by;
        for (const auto& w : who) by += (by.empty() ? "" : ", ") + w;
        INFO(what << "  [" << by << "]");
        FAIL_CHECK("an ICI declaration's kind differs from the reference's format file");
    }
    for (const auto& [key, why] : kind_is_ours()) {
        INFO(key << " is pinned as a kind of ours, but it now agrees with the reference's file");
        CHECK(used.contains(key));
    }
    for (const auto& [key, why] : kind_is_an_open_finding()) {
        INFO(key << " is pinned as an open finding (" << why << "), but it now agrees with the reference's "
                    "file: close the finding and remove the pin");
        CHECK(used.contains(key));
    }
}
