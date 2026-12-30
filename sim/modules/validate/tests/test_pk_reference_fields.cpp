// Every packet format this tree declares under a reference file's name starts each field set or
// unset as that file says.
//
// Why this test exists. A packet format file of the reference marks every field `set` or `unset`
// at creation, independently of whether it declares a default (packet/format.hpp,
// FieldDef::initially_set; finding K3). What a fresh packet answers to op_pk_nfd_is_set follows
// from it, and so does what the packet weighs where only set fields are charged (finding K73).
// Until 2026-12-30 a format written by hand here carried the flag only where its field had been
// given a default, so `gna`'s `command`, which the reference's kernel answers as set on a fresh
// packet, read unset (finding K146, measured: sim/tools/opnet/probes/unset-attrs/run.txt, Q1).
// 77 fields of 23 declarations were wrong that way, all of them unset where the file says set.
//
// What is read: the REGISTERED formats, all of them, against
// sim/tools/opnet/pk_reference_fields.tsv, which sim/tools/opnet/pk_field_check.py generates from
// the installation and which needs no installation to be read here.
//
// The rule, per field of the reference's file that the format here declares under the same name:
// FieldDef::initially_set is the file's token. One list pins what is deliberately otherwise, each
// entry by name and with its reason, and it is exact in both directions.
//
// What this test does NOT ask, so that nobody reads it as asked: whether the format declares
// every field of the file, whether it declares fields the file lacks, and whether the declared
// type, size and default are the file's. The table carries all of those; the counts at the end of
// the case say how many fields each of the first two leaves uncompared.
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "format_census.hpp"

using namespace netlab;

namespace {

struct RefField {
    std::string name, type, size, token, has_default, dflt;
};

// format name (the file's basename) -> its fields in file order.
std::map<std::string, std::vector<RefField>> load_reference() {
    std::map<std::string, std::vector<RefField>> out;
    std::ifstream in(NETLAB_PK_REFERENCE_FIELDS);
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
        if (col.size() != 7) continue;
        const auto slash = col[0].rfind('/');
        out[col[0].substr(slash == std::string::npos ? 0 : slash + 1)].push_back(
            {col[1], col[2], col[3], col[4], col[5], col[6]});
    }
    return out;
}

using Pins = std::map<std::string, std::string>;  // "format/field" -> why

// A field declared under the reference's name whose flag is deliberately not the file's.
const Pins& flag_is_ours() {
    static const Pins p = {};
    return p;
}

}  // namespace

TEST_CASE("the table of the reference's packet fields is whole", "[formats][pk]") {
    const auto reference = load_reference();
    std::size_t fields = 0, set = 0, unset = 0;
    for (const auto& [name, list] : reference)
        for (const RefField& f : list) {
            ++fields;
            if (f.token == "set") ++set;
            if (f.token == "unset") ++unset;
        }
    // The installation's `.pk.m` files and their fields; pk_field_check.py prints the same two.
    CHECK(reference.size() == 205);
    CHECK(fields == 1255);
    CHECK(set == 779);
    CHECK(unset == 476);
    // The three lines measured on the reference's kernel (probe NLUA: Q1, P1, Q4).
    const auto token = [&](const std::string& fmt, const std::string& field) -> std::string {
        const auto it = reference.find(fmt);
        if (it == reference.end()) return "no such format";
        for (const RefField& f : it->second)
            if (f.name == field) return f.token;
        return "no such field";
    };
    CHECK(token("gna", "command") == "set");
    CHECK(token("tcp_seg_v2", "MSS Option") == "unset");
    CHECK(token("bpdu_format", "root_path_cost") == "unset");
}

TEST_CASE("a packet format that carries a reference file's name starts each field set as that file says",
          "[formats][pk]") {
    const auto reference = load_reference();

    std::set<std::string> matched;                           // reference formats some module declares
    std::map<std::string, std::set<std::string>> problems;  // "format/field: what" -> declarers
    std::set<std::string> used_pins;
    std::set<std::string> compared, not_declared, ours_only;  // "format/field", over all declarers

    const auto look = [&](const char* who, const packet::Format& f) {
        const auto it = reference.find(f.name());
        if (it == reference.end()) return;
        matched.insert(f.name());
        std::set<std::string> ref_names;
        for (const RefField& a : it->second) {
            ref_names.insert(a.name);
            const std::string key = f.name() + "/" + a.name;
            const packet::FieldDef* fd = nullptr;
            for (const auto& d : f.fields())
                if (d.name == a.name) fd = &d;
            if (fd == nullptr) {
                not_declared.insert(std::string(who) + ":" + key);
                continue;
            }
            compared.insert(std::string(who) + ":" + key);
            const bool want = a.token == "set";
            if (fd->initially_set == want) continue;
            if (flag_is_ours().contains(key)) {
                used_pins.insert(key);
                continue;
            }
            problems[key + ": the reference's file says " + a.token + ", ours starts " +
                     (fd->initially_set ? "set" : "unset")]
                .insert(who);
        }
        for (const auto& d : f.fields())
            if (!ref_names.contains(d.name)) ours_only.insert(std::string(who) + ":" + f.name() + "/" + d.name);
    };
    format_census::for_each_module_format(look);
    format_census::for_each_ported_format(look);

    for (const auto& [what, who] : problems) {
        std::string by;
        for (const auto& w : who) by += (by.empty() ? "" : ", ") + w;
        INFO(what << "  [" << by << "]");
        FAIL_CHECK("a packet field's set-at-creation flag differs from the reference's format file");
    }
    for (const auto& [key, why] : flag_is_ours()) {
        INFO(key << " is pinned as a flag of ours, but it now agrees with the reference's file");
        CHECK(used_pins.contains(key));
    }

    // Pinned so that a format losing its registration, or a field its reference name, is a
    // failure and not a silence: how many of the reference's 205 files a module here declares,
    // and how many of their fields this case compared. The last two are what it did not compare.
    // The three field counts are per declarer: `wlan_mac` and `wlan_control` are declared twice,
    // by `wireless` and by the ported WLAN models, and each declaration is held to the file.
    INFO("matched " << matched.size() << ", compared " << compared.size() << ", not declared "
                    << not_declared.size() << ", ours only " << ours_only.size());
    CHECK(matched.size() == 46);
    CHECK(compared.size() == 303);
    CHECK(not_declared.size() == 49);
    CHECK(ours_only.size() == 182);
}
