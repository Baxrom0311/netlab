#pragma once
// A trace both builds of an ns-3 scenario write identically: the native ns-3.46 build (the
// oracle, ~/netlab-oracles/ns3/host-*/) and netlab's hosted build (sim/modules/ns3host). It
// uses nothing but the C++ standard library, so the same file compiles on both sides.
//
// Every record is one text line; the recorder keeps the FNV-1a 64 digest of all lines (each
// terminated by '\n'), their count, and optionally the lines themselves for a diff.
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace ns3host_scenario {

class TraceRecorder {
public:
    explicit TraceRecorder(bool keep_lines = false) : keep_(keep_lines) {}

    void line(const std::string& s) {
        for (char ch : s) mix(static_cast<unsigned char>(ch));
        mix('\n');
        ++count_;
        if (keep_) lines_.push_back(s);
    }
    template <class... A>
    void linef(const char* fmt, A... a) {
        char buf[256];
        std::snprintf(buf, sizeof buf, fmt, a...);
        line(buf);
    }

    std::uint64_t digest() const { return h_; }
    std::uint64_t count() const { return count_; }
    const std::vector<std::string>& lines() const { return lines_; }

private:
    void mix(unsigned char c) {
        h_ ^= c;
        h_ *= 0x100000001b3ull;
    }
    std::uint64_t h_ = 0xcbf29ce484222325ull;
    std::uint64_t count_ = 0;
    bool keep_;
    std::vector<std::string> lines_;
};

}  // namespace ns3host_scenario
