// netlab_census: measures the device census of this tree and writes it, or checks what is written.
//
//   netlab_census            print tests/census.expected as it would be generated
//   netlab_census --write    write tests/census.expected and the census block of sim/docs/node-models.md
//   netlab_census --check    exit 1, saying which, if either is not what this tree measures
//                            (ctest netlab_census_current)
//
// The pattern of ref_state_audit.py --write/--check and of the generated KP table: the figures are
// written in one generated place, and the gate makes a stale one fail. A merge conflict in either
// file is resolved by taking either side, running --write, reviewing the diff and committing.
#include <cstdio>
#include <exception>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>

#include "census_figures.hpp"

namespace fs = std::filesystem;
using namespace netlab;

namespace {

std::string slurp(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    if (!in) throw std::runtime_error("netlab_census: cannot read " + p.string());
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

void spill(const fs::path& p, const std::string& s) {
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    out << s;
    if (!out) throw std::runtime_error("netlab_census: cannot write " + p.string());
}

// The document with its census block replaced; throws unless both markers are there, once each.
std::string with_block(const std::string& doc, const std::string& block, const fs::path& p) {
    const auto b = doc.find(census::kDocBegin);
    const auto e = doc.find(census::kDocEnd);
    if (b == std::string::npos || e == std::string::npos || e < b ||
        doc.find(census::kDocBegin, b + 1) != std::string::npos ||
        doc.find(census::kDocEnd, e + 1) != std::string::npos)
        throw std::runtime_error("netlab_census: " + p.string() + " must hold the census markers once each, in order");
    return doc.substr(0, b) + block + doc.substr(e + census::kDocEnd.size());
}

// The first line at which two texts differ, for a stale file's message.
std::string first_difference(const std::string& have, const std::string& want) {
    std::istringstream a(have), b(want);
    std::string x, y;
    for (int line = 1;; ++line) {
        const bool ga = static_cast<bool>(std::getline(a, x)), gb = static_cast<bool>(std::getline(b, y));
        if (!ga && !gb) return "(none)";
        if (!ga || !gb || x != y)
            return "line " + std::to_string(line) + ": committed `" + (ga ? x : "<end>") + "`, measured `" +
                   (gb ? y : "<end>") + "`";
    }
}

}  // namespace

int main(int argc, char** argv) {
    const std::string_view mode = argc > 1 ? argv[1] : "";
    if (argc > 2 || (!mode.empty() && mode != "--write" && mode != "--check")) {
        std::fputs("usage: netlab_census [--write | --check]\n", stderr);
        return 2;
    }
    try {
        const fs::path expected = NLM_CENSUS_EXPECTED, doc = NLM_NODE_MODELS_MD;
        const auto f = census::measure(census::load_library(NLM_DEVICE_LIB_DIR), census::product_models());
        const std::string file = census::render_expected(f);
        const std::string text = slurp(doc);
        const std::string want_doc = with_block(text, census::render_doc_block(f), doc);
        if (mode.empty()) {
            std::cout << file;
            return 0;
        }
        if (mode == "--write") {
            spill(expected, file);
            spill(doc, want_doc);
            std::cout << "netlab_census: wrote " << expected.string() << " and the census block of " << doc.string()
                      << "\n";
            return 0;
        }
        const std::string have_file = fs::exists(expected) ? slurp(expected) : std::string();
        bool ok = true;
        if (have_file != file) {
            std::cerr << "netlab_census: " << expected.string() << " is not what this tree measures; first difference "
                      << first_difference(have_file, file) << "\n";
            ok = false;
        }
        if (text != want_doc) {
            std::cerr << "netlab_census: the census block of " << doc.string()
                      << " is not what this tree measures; first difference " << first_difference(text, want_doc)
                      << "\n";
            ok = false;
        }
        if (!ok) {
            std::cerr << "netlab_census: run `netlab_census --write`, review the diff, and commit it\n";
            return 1;
        }
        std::cout << "netlab_census: census.expected and the node-models.md block are current (D1 " << f.count("d1")
                  << ", D2 " << f.count("d2") << ")\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\n";
        return 2;
    }
}
