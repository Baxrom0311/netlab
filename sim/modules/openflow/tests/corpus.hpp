// Corpus loaders, shared by test_corpus.cpp and test_encode.cpp so there is one reader of
// sim/tools/openflow/vectors/ and one provenance check rather than two that can drift apart.
// Test support only.
#ifndef NETLAB_OPENFLOW_TESTS_CORPUS_HPP
#define NETLAB_OPENFLOW_TESTS_CORPUS_HPP

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "json_mini.hpp"

struct OvsVector {
    std::string id;
    std::string title;
    std::string hex;
    std::string expect_stdout;
    std::vector<std::byte> bytes;
};

struct RyuVector {
    std::string id;
    std::string name;
    std::uint8_t version = 0;
    std::uint8_t type = 0;
    std::uint16_t length = 0;
    bool truncated = false;
    std::vector<std::byte> bytes;
    jsonmini::Value tree;
};

inline std::vector<std::byte> unhex(const std::string& h) {
    std::vector<std::byte> out;
    out.reserve(h.size() / 2);
    const auto nib = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    for (std::size_t i = 0; i + 1 < h.size(); i += 2) {
        const int hi = nib(h[i]), lo = nib(h[i + 1]);
        REQUIRE(hi >= 0);
        REQUIRE(lo >= 0);
        out.push_back(static_cast<std::byte>((hi << 4) | lo));
    }
    return out;
}

inline std::vector<std::string> read_lines(const std::string& path) {
    std::ifstream in(path);
    INFO("corpus file: " << path);
    REQUIRE(in.good());
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(in, line))
        if (!line.empty()) lines.push_back(line);
    return lines;
}

inline const std::string kDir = NETLAB_OF_VECTOR_DIR;

inline const std::vector<OvsVector>& ovs_vectors() {
    static const std::vector<OvsVector> v = [] {
        std::vector<OvsVector> out;
        for (const std::string& line : read_lines(kDir + "/ovs-ofp-print.ndjson")) {
            const jsonmini::Value j = jsonmini::parse(line);
            OvsVector x;
            x.id = j.at("id")->s();
            x.title = j.at("title")->s();
            x.hex = j.at("hex")->s();
            x.expect_stdout = j.at("expect_stdout")->s();
            x.bytes = unhex(x.hex);
            out.push_back(std::move(x));
        }
        return out;
    }();
    return v;
}

inline const std::vector<RyuVector>& ryu_vectors() {
    static const std::vector<RyuVector> v = [] {
        std::vector<RyuVector> out;
        for (const std::string& line : read_lines(kDir + "/ryu-of13.ndjson")) {
            const jsonmini::Value j = jsonmini::parse(line);
            RyuVector x;
            x.id = j.at("id")->s();
            x.name = j.at("name")->s();
            x.version = static_cast<std::uint8_t>(j.at("version")->u());
            x.type = static_cast<std::uint8_t>(j.at("type")->u());
            x.length = static_cast<std::uint16_t>(j.at("length")->u());
            const jsonmini::Value* tr = j.at("truncated");
            x.truncated = tr != nullptr && tr->truthy();
            x.bytes = unhex(j.at("hex")->s());
            if (const jsonmini::Value* t = j.at("json"); t != nullptr && !t->is_null()) x.tree = *t;
            out.push_back(std::move(x));
        }
        return out;
    }();
    return v;
}


#endif
