#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <ctime>
#include <iostream>

#include "test_helpers.hpp"

using namespace netlab::model;

namespace {
// Processor time this thread has been given, in milliseconds. Both bounds below are on this and not
// on the wall clock: `load` is single-threaded and does no I/O, so its cost IS its processor time,
// and a wall-clock reading adds to that every moment the thread sat runnable behind something else.
// Under ctest on a busy machine that addition is most of the reading -- the 300 ms wall-clock bound
// that stood here failed at 349 ms and 537 ms on three branches in one day with nothing in `load`
// changed, and at load 90-100 the best of seven wall readings ran from 298 ms to 985 ms.
double thread_cpu_ms() {
    timespec ts{};
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
    return static_cast<double>(ts.tv_sec) * 1e3 + static_cast<double>(ts.tv_nsec) / 1e6;
}

// The most reading a model back may cost, as a multiple of writing it out in the same run.
constexpr double kLoadOverWriteLimit = 2.5;
}  // namespace

TEST_CASE("5000-node generated topology loads in well under 100 ms", "[model][scale]") {
    const Model m = nlmtest::make_big_model(5000, 50);
    REQUIRE(m.nodes.size() == 5000);
    REQUIRE(m.links.size() == 10000);

    auto t0 = std::chrono::steady_clock::now();
    auto bytes = write(m);
    const double write_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    REQUIRE(bytes.has_value());

    double best = 1e9, worst = 0;          // wall clock: printed, never asserted on
    double cpu_best = 1e9, cpu_worst = 0;  // this thread's processor time in `load`
    double write_cpu_best = 1e9;           // and in `write` of the same model, the yardstick below
    for (int i = 0; i < 7; ++i) {
        const double w0 = thread_cpu_ms();
        auto again = write(m);
        write_cpu_best = std::min(write_cpu_best, thread_cpu_ms() - w0);
        REQUIRE(again.has_value());

        auto s = std::chrono::steady_clock::now();
        const double c0 = thread_cpu_ms();
        auto r = load(*bytes);
        const double cpu = thread_cpu_ms() - c0;
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - s).count();
        REQUIRE(r.has_value());
        REQUIRE(r->nodes.size() == 5000);
        best = std::min(best, ms);
        worst = std::max(worst, ms);
        cpu_best = std::min(cpu_best, cpu);
        cpu_worst = std::max(cpu_worst, cpu);
    }
    const double ratio = cpu_best / write_cpu_best;
    std::cerr << "[model.scale] 5000 nodes / 10000 links: file " << bytes->size() << " bytes, write " << write_ms
              << " ms, load best " << best << " ms worst " << worst << " ms wall, best " << cpu_best << " ms worst "
              << cpu_worst << " ms processor time; write best " << write_cpu_best
              << " ms processor time, load/write " << ratio << "\n";

    // 1. The requirement: well under 100 ms. It is a statement about the shipped build, so it is
    //    checked against that directly in a plain or optimised build (3.8 ms there). A sanitizer
    //    instruments every allocation and memory access -- the same load is 141 ms under
    //    AddressSanitizer, 37 times as much -- so there the absolute figure is only a guard against
    //    a hang, and one loose bound serves every sanitizer. It used to be 300 ms under
    //    AddressSanitizer, 2.1 times the quiet figure, and processor time does not rescue a margin
    //    that thin: with every core shared (load 89 to 100) the same load was given 262 to 304 ms
    //    of processor time, twice its quiet figure, and 4 runs in 20 were over 300.
    //    (ThreadSanitizer defines neither __SANITIZE_ADDRESS__ nor, on GCC, __has_feature, which is
    //    why it is spelled out.)
#if defined(__SANITIZE_THREAD__) || defined(__SANITIZE_ADDRESS__) || \
    (defined(__has_feature) && (__has_feature(thread_sanitizer) || __has_feature(address_sanitizer)))
    constexpr double kLimitMs = 1500.0;
#else
    constexpr double kLimitMs = 100.0;
#endif
    CHECK(cpu_best < kLimitMs);

    // 2. The regression bound, which needs no quiet machine and no per-build figure: reading the
    //    model back must not cost more than 2.5 times what writing it out cost in this same run.
    //    Both are one pass over the same 5000 nodes and 10000 links on the same thread in the same
    //    second, so whatever the machine is doing slows them together. Measured: 0.95 to 0.97 under
    //    AddressSanitizer on a quiet machine and 0.85 to 0.96 at load 94 to 99, where the best wall
    //    reading ran from 287 ms to 875 ms; 0.60 to 0.65 optimised. A `load` made five times slower
    //    reads 4.7 to 5.0 (3.2 optimised) and fails, loaded or not. So, be warned, does a `write`
    //    made three times FASTER -- that is a reason to re-measure this figure, not a defect.
    CHECK(ratio < kLoadOverWriteLimit);
}

TEST_CASE("the load/write bound still bites: a load five times slower is over it", "[model][scale]") {
    // A bound is worth what it would catch. This is the planted regression kept as a case: the
    // "load" timed here is five loads, and it has to be OVER the limit the case above holds one
    // load under. Measured 4.8 to 5.4 under AddressSanitizer (GCC and Clang) and 3.8 to 4.7 optimised.
    // If `write` ever becomes so much slower that a fivefold `load` hides under it, this fails and
    // says the yardstick has gone soft, which the case above cannot notice.
    const Model m = nlmtest::make_big_model(5000, 50);
    auto bytes = write(m);
    REQUIRE(bytes.has_value());
    double load5_best = 1e9, write_best = 1e9;
    for (int i = 0; i < 3; ++i) {
        const double w0 = thread_cpu_ms();
        auto again = write(m);
        write_best = std::min(write_best, thread_cpu_ms() - w0);
        REQUIRE(again.has_value());
        const double c0 = thread_cpu_ms();
        for (int k = 0; k < 5; ++k) {
            auto r = load(*bytes);
            REQUIRE(r.has_value());
        }
        load5_best = std::min(load5_best, thread_cpu_ms() - c0);
    }
    const double ratio = load5_best / write_best;
    std::cerr << "[model.scale] five loads " << load5_best << " ms, write " << write_best
              << " ms processor time, ratio " << ratio << "\n";
    CHECK(ratio > kLoadOverWriteLimit);
}
