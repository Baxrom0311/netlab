// A document may not cite a file or a target that is not in the tree, and may not publish a digest
// nobody can regenerate (sim/CONTRACT.md, "Figures in documents"; issue #267).
//
// What this does NOT do: it does not run any recorded command and does not check that a figure is
// right. It checks the two things that can be checked without a false alarm -- the thing named
// exists, and every digest-shaped value has a declared producer or a declared open finding.
// Its exceptions are declared by name below and must stay needed, so the list can only shrink.
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

namespace {
namespace fs = std::filesystem;

fs::path repo_root() {
    return fs::path(NETLAB_DOCS_DIR).lexically_normal().parent_path().parent_path();
}

bool ends_with(const std::string& s, const std::string& x) {
    return s.size() >= x.size() && s.compare(s.size() - x.size(), x.size(), x) == 0;
}

struct Tree {
    std::vector<std::string> files;  // repo-relative, generic
    std::vector<std::string> docs;
    std::string cmake;               // every CMakeLists.txt and .cmake, concatenated
};

const Tree& tree() {
    static const Tree t = [] {
        Tree out;
        const fs::path root = repo_root();
        for (auto it = fs::recursive_directory_iterator(root / "sim"); it != fs::recursive_directory_iterator(); ++it) {
            const std::string name = it->path().filename().string();
            if (it->is_directory()) {
                // Build trees and fetched dependencies are not the repository. `sim/third_party` is:
                // its files can be cited, and its PROVENANCE.md files are documents of ours.
                if (name.rfind("build", 0) == 0 || name == "_deps" || name[0] == '.')
                    it.disable_recursion_pending();
                continue;
            }
            const std::string rel = it->path().lexically_relative(root).generic_string();
            out.files.push_back(rel);
            if (ends_with(rel, ".md")) out.docs.push_back(rel);
            if (name == "CMakeLists.txt" || ends_with(name, ".cmake")) {
                std::ifstream in(it->path());
                std::stringstream ss;
                ss << in.rdbuf();
                out.cmake += ss.str() + "\n";
            }
        }
        std::sort(out.docs.begin(), out.docs.end());
        return out;
    }();
    return t;
}

struct Cite {
    std::string doc;
    int line;
    std::string token;
};

// A name cited on purpose although it is not in the tree. Each must still be needed: the day the
// file appears, or the document stops citing it, the entry fails until it is removed.
const std::map<std::string, std::string> kDeclaredMissing = {
    {"src/case_isis_convergence.cpp", "planned: the not-ready isis case names the file it will add"},
    {"netlab_mcast", "spec-ip-multicast 25.1 proposed the name; 29.5 records it became netlab_multicast"},
    {"src/nlipchain_capture.sh", "archived outside the tree at ~/netlab-oracles/opnet/ema/src/; #267"},
};

std::vector<std::string> backticked_tokens(const std::string& line) {
    std::vector<std::string> out;
    std::size_t i = 0;
    while ((i = line.find('`', i)) != std::string::npos) {
        const std::size_t end = line.find('`', i + 1);
        if (end == std::string::npos) break;
        std::string span = line.substr(i + 1, end - i - 1);
        i = end + 1;
        for (char& c : span)
            if (c == ',' || c == ';' || c == '(' || c == ')' || c == '"' || c == '\'') c = ' ';
        std::istringstream ss(span);
        for (std::string tok; ss >> tok;) out.push_back(tok);
    }
    return out;
}

bool has_source_ext(const std::string& p) {
    for (const char* ext : {".cpp", ".hpp", ".h", ".c", ".py", ".sh", ".md", ".txt", ".cmake", ".json", ".tsv"})
        if (ends_with(p, ext)) return true;
    return false;
}

// "path:123" and "path:12-34" cite a place in the file; the file is what must exist.
std::string strip_line_suffix(std::string p) {
    const std::size_t colon = p.find(':');
    if (colon != std::string::npos) p.erase(colon);
    while (!p.empty() && (p.back() == '.' || p.back() == '/')) p.pop_back();
    return p;
}

template <typename F>
void for_each_line(F&& f) {
    for (const std::string& doc : tree().docs) {
        std::ifstream in(repo_root() / doc);
        std::string line;
        for (int n = 1; std::getline(in, line); ++n) f(doc, n, line);
    }
}

}  // namespace

TEST_CASE("every file and target a document cites is in the tree", "[docs]") {
    const Tree& t = tree();
    const std::set<std::string> files(t.files.begin(), t.files.end());
    std::set<std::string> missing_seen;
    std::size_t checked = 0;

    for_each_line([&](const std::string& doc, int n, const std::string& line) {
        for (const std::string& raw : backticked_tokens(line)) {
            if (raw.find_first_of("<>*{}[]$") != std::string::npos || raw.find("...") != std::string::npos) continue;
            const std::string p = strip_line_suffix(raw);
            bool cited = false;
            bool found = false;
            if (p.rfind("sim/", 0) == 0 && p.rfind("sim/build", 0) != 0 && has_source_ext(p)) {
                cited = true;
                found = files.count(p) != 0;
            } else if ((p.rfind("tests/", 0) == 0 || p.rfind("src/", 0) == 0 || p.rfind("bench/", 0) == 0) &&
                       p.rfind("src/catch2/", 0) != 0 && has_source_ext(p) && !ends_with(p, ".md")) {
                // Module-relative. `include/` is left out on purpose: the reference's own headers are
                // cited as `include/<name>.h` and are not ours.
                cited = true;
                found = std::any_of(t.files.begin(), t.files.end(),
                                    [&](const std::string& f) { return ends_with(f, "/" + p); });
            } else if (raw.rfind("netlab_", 0) == 0 &&
                       std::all_of(raw.begin(), raw.end(), [](unsigned char c) {
                           return std::islower(c) != 0 || std::isdigit(c) != 0 || c == '_';
                       })) {
                // A prefix is accepted, because `ctest -R netlab_ui` is a pattern and not a name.
                cited = true;
                found = t.cmake.find(raw) != std::string::npos;
            }
            if (!cited) continue;
            ++checked;
            if (found) continue;
            INFO(doc << ":" << n << " cites `" << raw << "`, which is not in the tree");
            missing_seen.insert(p);
            CHECK(kDeclaredMissing.count(p) != 0);
        }
    });
    for (const auto& [name, why] : kDeclaredMissing) {
        INFO("declared missing but no longer cited-and-missing: " << name << " (" << why << ")");
        CHECK(missing_seen.count(name) != 0);
    }
    CHECK(checked > 2000);  // the parser has not silently stopped finding citations
}

namespace {

enum class Kind { Producer, OpenFinding, Superseded, NotADigest };
struct Digest {
    Kind kind;
    // Producer: a CMake target. OpenFinding: a register id. Superseded: what replaced it.
    // NotADigest: the reason.
    std::string what;
};

// A superseded value stays published - a figure is labelled, never deleted - but it may not be
// read as current: every place that prints it has to say so within this many lines above it, on
// its own line or on the next one.
constexpr std::size_t kLabelWindow = 4;
bool says_it_is_not_current(const std::string& text) {
    return text.find("superseded") != std::string::npos || text.find("SUPERSEDED") != std::string::npos ||
           text.find("UNREPRODUCIBLE") != std::string::npos;
}

// Every digest-shaped value published in a document. A new one fails until it is declared here with
// the committed program that prints it; one with no such program needs an OPEN finding saying so.
const std::map<std::string, Digest> kDigests = {
    {"b852c8364c769527", {Kind::Producer, "netlab_kernel_bench"}},  // kernel.md, `work`
    {"24225f5c72838f87", {Kind::Producer, "netlab_kernel_bench"}},  // kernel.md, `raw`
    // framerelay.md section 11: `md5sum` of the two files the hidden "[measure][digest]" case of
    // the module's suite writes -- the default timer mode and "No Sim Efficiency" (finding F13) --
    // in an ordinary build and in a whole-chain fast-math build. Re-taken after finding K60 (an
    // event at exactly the duration is not executed), which removed the samples dated 1.0 s.
    {"87c6c64e263c5986b89f4af5d477c329", {Kind::Producer, "netlab_framerelay_tests"}},
    {"c3418a66332cdd464575b9bff120f20b", {Kind::Producer, "netlab_framerelay_tests"}},
    {"688a3be1ecd1fdfe10944215bdecfec9", {Kind::Producer, "netlab_framerelay_tests"}},
    {"c34d7ad9b0446bd05b15422dc0784541", {Kind::Producer, "netlab_framerelay_tests"}},
    // The four the same case wrote between F13/F14 and K60, all on 2026-12-22.
    {"5c5fcc3bde51356f36a5ac9f963da976", {Kind::Superseded, "87c6c64e263c5986b89f4af5d477c329"}},
    {"3983ceed118680793e9330e571a3898d", {Kind::Superseded, "c3418a66332cdd464575b9bff120f20b"}},
    {"1f68cf58eb72dad1b9ea770a3ce4086b", {Kind::Superseded, "688a3be1ecd1fdfe10944215bdecfec9"}},
    {"4bd8c415b0da54be06f190cdd96ef004", {Kind::Superseded, "c34d7ad9b0446bd05b15422dc0784541"}},
    // What the same case wrote before findings F13 and F14 changed the module (2026-12-22): one
    // file, in what is now called "No Sim Efficiency", so that mode's values are what replaced them.
    {"f14a8cf8e82bd72e62c047f85cf4de8d", {Kind::Superseded, "c3418a66332cdd464575b9bff120f20b"}},
    {"fb6cb81fce9efd0188d2a9db1aef77e0", {Kind::Superseded, "c34d7ad9b0446bd05b15422dc0784541"}},
    // The two values THOSE replaced (finding F12, closed): from a program that was never committed.
    {"ec170fcbc0ec0a12234ec8e0893074b2", {Kind::Superseded, "c3418a66332cdd464575b9bff120f20b"}},
    {"0690526e26c876d8f69a981df742c95d", {Kind::Superseded, "c34d7ad9b0446bd05b15422dc0784541"}},
    {"7921d9c6924b8934ea1de9481891ac1172649280", {Kind::NotADigest, "Open vSwitch upstream commit id"}},
    {"d6cda4f427ff8de82b94c58aa826824a106014c2", {Kind::NotADigest, "Ryu upstream commit id"}},
    // Provenance of the congestion-control imports, sim/docs/tcp.md (issue #294).
    {"a88e4bf86150f06eb3c0d3da99761e5d45c8f6a3", {Kind::NotADigest, "Linux net/ipv4/tcp_cubic.c git blob id"}},
    {"526f6ef12a4b2bf3d22c8eae14f48eaef07215aa", {Kind::NotADigest, "Linux net/ipv4/tcp_cong.c git blob id"}},
    {"5b457f68a581ba9bfa2687a13fa6f1fd4a3f115b", {Kind::NotADigest, "Linux net/ipv4/tcp_dctcp.c git blob id"}},
    {"8e24dcabcfe202dd00184eb362b56cfc3064fcd9", {Kind::NotADigest, "ns-3-dev upstream commit id"}},
    {"adc218676eef25575469234709c2d87185ca223a", {Kind::NotADigest, "Linux stable tag v6.12 commit id"}},
    {"a8f6d9d06f2eb1893c65dec678edb92211fee52f", {Kind::NotADigest, "Linux v6.12 net/ipv4/tcp_rate.c git blob id"}},
    {"2d844e1f867f0a67187fcd7f5eed2e30156f2bd7", {Kind::NotADigest, "Linux v6.12 net/ipv4/tcp_input.c git blob id"}},
    {"ec10506834b6291ad189381c7cbf544ebe5fc4ec", {Kind::NotADigest, "Linux v6.12 lib/win_minmax.c git blob id"}},
    {"68804fd01dafc48101ca8c3f15991dbe02a0dd6f", {Kind::NotADigest, "Linux v6.12 net/ipv4/tcp_output.c git blob id"}},
    {"760941e55153e6614e1043f674a720ad46fa9169", {Kind::NotADigest, "Linux v6.12 net/ipv4/tcp_bbr.c git blob id"}},
    {"bff0000000000000", {Kind::NotADigest, "the bit pattern of the double -1.0"}},
    // sim/docs/ns3host.md and sim/third_party/ns3/PROVENANCE.md (issue #297): the event and model
    // digests of the gate scenarios, which the default cases of netlab_ns3host_tests assert (and
    // netlab_ns3host_bench prints) against native ns-3.46's.
    {"827dd3a073c49aac", {Kind::Producer, "netlab_ns3host_tests"}},  // p2p events, every seed
    {"1fbbbb9dc12abc90", {Kind::Producer, "netlab_ns3host_tests"}},  // p2p model, seed 1 run 1
    {"5b3323282eeb5087", {Kind::Producer, "netlab_ns3host_tests"}},  // wifi 5 m events
    {"c015a7e9cb6d1bc0", {Kind::Producer, "netlab_ns3host_tests"}},  // wifi 5 m model
    {"3db52bff7fdabadb", {Kind::Producer, "netlab_ns3host_tests"}},  // wifi 20 m events
    {"aa2ba0fe92684aea", {Kind::Producer, "netlab_ns3host_tests"}},  // wifi 20 m model
    {"aca84cf273944976", {Kind::Producer, "netlab_ns3host_tests"}},  // wifi 40 m events
    {"ffa3dc140e467d92", {Kind::Producer, "netlab_ns3host_tests"}},  // wifi 40 m model
    // ns3host.md, "5G NR" (issue #297 item 2): the minimal 5G-LENA scenario's digests, which
    // netlab_ns3host_tests "[nr]" asserts against native ns-3.46 + 5G-LENA v4.1.1's.
    {"fc43c695a9a5a283", {Kind::Producer, "netlab_ns3host_tests"}},  // nr 20 m events
    {"891ef234132c3ed7", {Kind::Producer, "netlab_ns3host_tests"}},  // nr 20 m model
    {"87afb3921d5f0c4a", {Kind::Producer, "netlab_ns3host_tests"}},  // nr 300 m events
    {"a9911eb639a0cfca", {Kind::Producer, "netlab_ns3host_tests"}},  // nr 300 m model
    {"00be5384b100a52b", {Kind::Producer, "netlab_ns3host_tests"}},  // nr 600 m events
    {"a2a72e4756af4f9f", {Kind::Producer, "netlab_ns3host_tests"}},  // nr 600 m model
    {"f29ebd33450c49af934ea5dde8606f855c22c2a6", {Kind::NotADigest, "5G-LENA v4.1.1 upstream commit id"}},
    {"ea50b72ab79b1ec5912c66d5b384effa829f18bc", {Kind::NotADigest, "ns-3.46 upstream commit id"}},
    {"284c77fda5f48b43808fa218eb9ecc4c303a3a77a7b5bf89e3de5d82cef880c8",
     {Kind::NotADigest, "sha256 of the ns-3.46 source archive"}},
    // sim/docs/quic.md and sim/third_party/*/PROVENANCE.md (issue #298).
    {"55c3553324cec2a93c5910957b9fd1bc03e49f60", {Kind::NotADigest, "picoquic upstream commit id"}},
    {"e446233b4100ebcdec60901c05bfb7f4cd369c5d", {Kind::NotADigest, "picotls upstream commit id"}},
    // quic.md, "Oracle: picoquic on its own link": the client wire digests the hidden "[oracle]"
    // cases print (and assert against sim/validation/reference/quic-dumbbell/picoquic.ref).
    {"74d81b42e6a124f2", {Kind::Producer, "netlab_quic_tests"}},
    {"ef75ccd23a4b04b0", {Kind::Producer, "netlab_quic_tests"}},
    {"4f1f139fbf74d823", {Kind::Producer, "netlab_quic_tests"}},
};

// Runs of 16 or more lowercase hex digits holding both a digit and a letter. The digits of a
// printed double followed by its exponent's `e` have that shape too and are not a digest.
std::vector<std::string> digest_shaped(const std::string& line) {
    std::vector<std::string> out;
    auto hex = [](unsigned char c) { return std::isdigit(c) != 0 || (c >= 'a' && c <= 'f'); };
    for (std::size_t i = 0; i < line.size();) {
        if (!hex(static_cast<unsigned char>(line[i])) ||
            (i > 0 && std::isalnum(static_cast<unsigned char>(line[i - 1])) != 0)) {
            ++i;
            continue;
        }
        std::size_t j = i;
        while (j < line.size() && hex(static_cast<unsigned char>(line[j]))) ++j;
        const std::string tok = line.substr(i, j - i);
        const bool word_end = j == line.size() || std::isalnum(static_cast<unsigned char>(line[j])) == 0;
        const auto letters = std::count_if(tok.begin(), tok.end(), [](unsigned char c) { return std::isalpha(c) != 0; });
        const bool float_tail = letters == 1 && tok.back() == 'e';
        if (word_end && tok.size() >= 16 && letters > 0 && letters < static_cast<long>(tok.size()) && !float_tail)
            out.push_back(tok);
        i = j;
    }
    return out;
}

// `add_executable(<name>` followed by white space: the sources may start on the same line or on
// the next, and a longer target name that merely starts with this one is a different target.
bool is_executable_target(const std::string& name) {
    const std::string& cmake = tree().cmake;
    const std::string head = "add_executable(" + name;
    for (std::size_t at = cmake.find(head); at != std::string::npos; at = cmake.find(head, at + 1)) {
        const std::size_t end = at + head.size();
        if (end < cmake.size() && std::isspace(static_cast<unsigned char>(cmake[end])) != 0) return true;
    }
    return false;
}

bool finding_is_open(const std::string& id) {
    std::ifstream in(std::string(NETLAB_DOCS_DIR) + "/reference-findings.md");
    std::string line;
    bool inside = false;
    while (std::getline(in, line)) {
        if (line.rfind("### ", 0) == 0) inside = line.rfind("### " + id + " ", 0) == 0;
        else if (inside && line.rfind("- **Status:** ", 0) == 0) return line.rfind("- **Status:** open", 0) == 0;
    }
    return false;
}

}  // namespace

TEST_CASE("every published digest has a committed producer or an open finding", "[docs]") {
    std::set<std::string> seen;
    // The lines just read, for the Superseded rule, and the superseded values still waiting for
    // the line AFTER the one that printed them.
    std::string current_doc;
    std::vector<std::string> recent;
    std::vector<std::pair<std::string, std::string>> awaiting;  // (where, value)
    for_each_line([&](const std::string& doc, int n, const std::string& line) {
        if (doc != current_doc) {
            for (const auto& [where, value] : awaiting) FAIL_CHECK(where << " prints " << value << " as if current");
            awaiting.clear();
            recent.clear();
            current_doc = doc;
        }
        if (says_it_is_not_current(line)) awaiting.clear();
        for (const auto& [where, value] : awaiting) FAIL_CHECK(where << " prints " << value << " as if current");
        awaiting.clear();
        recent.push_back(line);
        if (recent.size() > kLabelWindow) recent.erase(recent.begin());
        for (const std::string& d : digest_shaped(line)) {
            INFO(doc << ":" << n << " publishes " << d);
            seen.insert(d);
            const auto it = kDigests.find(d);
            REQUIRE(it != kDigests.end());
            if (it->second.kind == Kind::Producer) CHECK(is_executable_target(it->second.what));
            if (it->second.kind == Kind::OpenFinding) CHECK(finding_is_open(it->second.what));
            if (it->second.kind == Kind::Superseded) {
                // What replaced it has to be a declared value with a producer, or "superseded" is
                // a label with nothing behind it.
                const auto by = kDigests.find(it->second.what);
                REQUIRE(by != kDigests.end());
                CHECK(by->second.kind == Kind::Producer);
                const bool labelled = std::any_of(recent.begin(), recent.end(), says_it_is_not_current);
                if (!labelled) awaiting.emplace_back(doc + ":" + std::to_string(n), d);
            }
        }
    });
    for (const auto& [where, value] : awaiting) FAIL_CHECK(where << " prints " << value << " as if current");
    for (const auto& [value, d] : kDigests) {
        INFO("declared but no longer published: " << value);
        CHECK(seen.count(value) != 0);
    }
}

// ---- a suite's case and assertion count is a dated record --------------------------------------
//
// "netlab_tcp_tests, 76 cases" was true on the day it was written and read as a present-tense fact
// for as long as it stood: the #267 sweep found the tcp, multicast, apps and rtesupport documents
// all behind their own sources, and nothing could have noticed. The count a suite prints cannot be
// derived from the sources without running it - hidden cases, sections, templates and generators
// all move it, and the assertion count is a property of the run - so this gate does NOT check the
// value. (`grep -c TEST_CASE` over a module's tests is a SOURCE count, a different number, and a
// document that quotes one must call it that.) What it checks is exact and needs no run: every
// place a document states a suite total carries, in the same paragraph, bullet or table row, the
// date or the commit it was recorded on - or, in the findings register, sits in an entry that is
// dated. A dated count is evidence of what was seen then; the command for the current one is the
// suite itself.

namespace {

struct Unit {
    int first = 0;      // 1-based line of the unit's first line
    std::string text;   // its lines joined by single spaces
};

// A paragraph, a list item, or one table row. A table row is its own unit because a table of
// results has one measurement per row.
std::vector<Unit> units_of(const std::vector<std::string>& lines) {
    auto blank = [](const std::string& s) { return s.find_first_not_of(" \t\r") == std::string::npos; };
    auto ltrim = [](const std::string& s) {
        const auto p = s.find_first_not_of(" \t");
        return p == std::string::npos ? std::string() : s.substr(p);
    };
    auto is_row = [&](const std::string& s) { return ltrim(s).rfind("|", 0) == 0; };
    auto starts_item = [&](const std::string& s) {
        const std::string t = ltrim(s);
        if (t.rfind("- ", 0) == 0 || t.rfind("* ", 0) == 0) return true;
        std::size_t k = 0;
        while (k < t.size() && std::isdigit(static_cast<unsigned char>(t[k]))) ++k;
        return k > 0 && t.compare(k, 2, ". ") == 0;
    };
    std::vector<Unit> out;
    for (std::size_t i = 0; i < lines.size();) {
        if (blank(lines[i])) { ++i; continue; }
        Unit u{static_cast<int>(i) + 1, ltrim(lines[i])};
        std::size_t j = i;
        if (!is_row(lines[i]))
            while (j + 1 < lines.size() && !blank(lines[j + 1]) && !is_row(lines[j + 1]) && !starts_item(lines[j + 1]))
                u.text += " " + ltrim(lines[++j]);
        out.push_back(std::move(u));
        i = j + 1;
    }
    return out;
}

const std::regex& suite_total() {
    // "47 test cases, 1540 assertions", "97 cases / 4123 assertions", "4940 assertions in 115
    // cases", and a count hung on a suite's name: "`netlab_tcp_tests` (Catch2), 76 cases".
    static const std::regex re(
        R"((\*\*)?[0-9][0-9, ]*(\*\*)? (test )?cases?(\*\*)?( /|,| and|;| with)? (\*\*)?[0-9][0-9, ]* assertions)"
        R"(|[0-9][0-9, ]*(\*\*)? assertions?(\*\*)? (in|over|across) (\*\*)?[0-9][0-9, ]*(\*\*)? (test )?cases?)"
        R"(|`netlab_[a-z0-9_]+`( \([A-Za-z0-9 ]*\))?,? \(?[0-9]+ (test )?cases)");
    return re;
}

bool carries_a_date_or_commit(const std::string& text) {
    static const std::regex re(R"(20[0-9][0-9]-[0-9][0-9]-[0-9][0-9]|`[0-9a-f]{7,12}`)");
    return std::regex_search(text, re);
}

}  // namespace

TEST_CASE("a suite's case and assertion count is a dated record", "[docs]") {
    std::size_t totals = 0;
    std::vector<std::string> undated;
    for (const std::string& doc : tree().docs) {
        std::ifstream in(repo_root() / doc);
        std::vector<std::string> lines;
        for (std::string line; std::getline(in, line);) lines.push_back(line);
        const bool is_register = ends_with(doc, "docs/reference-findings.md");
        for (const Unit& u : units_of(lines)) {
            if (!std::regex_search(u.text, suite_total())) continue;
            ++totals;
            if (carries_a_date_or_commit(u.text)) continue;
            if (is_register) {
                // An entry of the register is dated as a whole, by its status line.
                std::size_t a = static_cast<std::size_t>(u.first) - 1, b = a;
                while (a > 0 && lines[a].rfind("### ", 0) != 0) --a;
                while (b + 1 < lines.size() && lines[b + 1].rfind("### ", 0) != 0) ++b;
                std::string entry;
                for (std::size_t k = a; k <= b; ++k) entry += lines[k] + " ";
                if (lines[a].rfind("### ", 0) == 0 && carries_a_date_or_commit(entry)) continue;
            }
            undated.push_back(doc + ":" + std::to_string(u.first));
        }
    }
    for (const std::string& where : undated)
        FAIL_CHECK(where << " states a suite total with no date and no commit beside it");
    // The pattern has to keep finding the totals that are there; 100 is well under the 140-odd
    // present on 2026-12-22 and far above what a broken pattern would return.
    CHECK(totals > 100);
}
