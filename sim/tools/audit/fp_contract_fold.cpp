// Finding T23 (sim/docs/kernel.md, "Determinism guarantees / caveats"): the five lines that show a
// compiler folding a contracted `a * b + c` fused at compile time, so that the same expression
// gives one last bit where it is folded and another where it is computed at run time. The
// expression is refport/tests/test_oms_stat_support.cpp's population variance, over its samples.
//
//   for o in "-O0" "-O3" "-O3 -ffp-contract=off"; do
//     clang++-21 -std=c++23 $o sim/tools/audit/fp_contract_fold.cpp -o fpf && ./fpf; done
//   g++ -std=c++23 -O3 sim/tools/audit/fp_contract_fold.cpp -o fpf && ./fpf
//
// Prints the folded value, the run-time value, and whether they agree. Clang 21.1.8 and GCC 15.2,
// x86-64, 2026-12-24: only clang++ -O3 without -ffp-contract=off prints DIFFER
// (0x1.528f5c28f5c27p+0 folded, 0x1.528f5c28f5c28p+0 at run time). sim/CMakeLists.txt therefore
// builds every target with -ffp-contract=off.
#include <cstdint>
#include <cstdio>
#include <cstring>

const double kSamples[] = {1.5, 2.25, 0.75, 4.0, 3.125};  // the test's samples

__attribute__((noinline)) double at_run_time(double sq, double n, double sum) {
    const double avg = sum / n;
    return (sq / n) - (avg * avg);
}

int main() {
    double sum = 0, sq = 0, n = 0;
    for (const double x : kSamples) { sum += x; sq += x * x; n += 1.0; }
    const double avg = sum / n, folded = (sq / n) - (avg * avg);
    volatile double vsq = sq, vn = n, vsum = sum;  // nothing the compiler can see through
    const double run = at_run_time(vsq, vn, vsum);
    std::uint64_t a = 0, b = 0;
    std::memcpy(&a, &folded, 8);
    std::memcpy(&b, &run, 8);
    std::printf("%a %a %s\n", folded, run, a == b ? "same" : "DIFFER");
    return a == b ? 0 : 1;
}
