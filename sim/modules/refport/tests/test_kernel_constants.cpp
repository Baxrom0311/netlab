// Every constant this module's C headers define that the reference's kernel headers also
// define, pinned to the kernel's value at compile time (finding K57).
//
// PROVENANCE: ours. kernel_constants.inc is GENERATED from the reference's kernel_include by
// sim/tools/opnet/census/constants_vs_kernel.py --emit-asserts and holds numbers only.
//
// Why it is a block of static assertions and not a test that runs: until 2026-12-22 157 of these
// 338 names carried a number of this product's own, because the headers were written from how the
// reference's models USE the names. A constant that compiles and means something else fails
// nothing. This file fails to compile instead, on a machine that has no reference installed.
#include <catch2/catch_test_macros.hpp>

#include <type_traits>
#include <utility>

extern "C" {
#include "opnet.h"
#include "prg.h"
#include "prg_date.h"
#include "prg_djk.h"
#include "prg_file_funcs.h"
#include "prg_geo.h"
#include "prg_graph.h"
#include "prg_ip_address.h"
#include "prg_log.h"
#include "prg_profile.h"
#include "prg_string_funcs.h"
#include "prg_types.h"
}

namespace {
// Compared by VALUE: an enumerator through its underlying type, two integers as 64-bit signed
// numbers (which is how the generating tool printed the kernel's, so the one 64-bit unsigned
// constant, all ones, is -1 on both sides), and anything against a floating literal as doubles.
template <class T>
constexpr auto plain(T v) {
    if constexpr (std::is_enum_v<T>) return std::to_underlying(v);
    else return v;
}
template <class A, class B>
constexpr bool same_value(A ours, B kernel) {
    const auto a = plain(ours);
    const auto b = plain(kernel);
    if constexpr (std::is_integral_v<decltype(a)> && std::is_integral_v<decltype(b)>)
        return static_cast<long long>(a) == static_cast<long long>(b);
    else return static_cast<double>(a) == static_cast<double>(b);
}
}  // namespace

#define KERNEL_CONSTANT(name, value) static_assert(same_value((name), (value)), #name " is not the kernel's value");
#include "kernel_constants.inc"
#undef KERNEL_CONSTANT

TEST_CASE("the kernel's sentinels are distinct values, as the kernel has them", "[refport][constants]") {
    // The three that were one number (-1e100) and the two that were one number (INT_MIN): a model
    // that tests for one of them could not tell it from the others (finding K57, way (c)).
    CHECK(OPC_DBL_INVALID != OPC_DBL_UNDEF);
    CHECK(OPC_DBL_INVALID != OPC_DBL_NEG_INFINITY);
    CHECK(OPC_DBL_UNDEF != OPC_DBL_NEG_INFINITY);
    CHECK(OPC_DBL_INVALID > OPC_DBL_INFINITY);  // 3 * 1e100, vos.h:264
    CHECK(OPC_INT_INVALID != OPC_INT_UNDEF);
    CHECK(OPC_INT_UNDEF == OPC_INT_INFINITY - 1);  // vos.h:258
    // Head and tail were exchanged in all three spellings.
    CHECK(OPC_LISTPOS_TAIL == -1);
    CHECK(PRGC_LISTPOS_TAIL == -1);
    CHECK(OPC_QPOS_TAIL == -1);
}
