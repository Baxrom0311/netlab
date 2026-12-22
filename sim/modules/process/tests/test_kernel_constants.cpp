// The KP layer's constants that carry a kernel name and travel as plain numbers, pinned to the
// kernel's value at compile time (finding K57).
//
// PROVENANCE: ours. kernel_constants_kp.inc is GENERATED from the reference's kernel_include by
// sim/tools/opnet/census/constants_vs_kernel.py --emit-kp-asserts and holds numbers only. The
// names that are enum classes here (object types, interrupt types, queue statistics, ...) are
// not in it: each is translated at the C boundary and the tool lists the reason for each.
#include <catch2/catch_test_macros.hpp>

#include <type_traits>
#include <utility>

#include "netlab/process/kp.hpp"
#include "netlab/process/sar.hpp"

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

namespace kernel_constants_check {
using namespace netlab::process;
using namespace netlab::process::kp;
#define KERNEL_KP_CONSTANT(name, value) static_assert(same_value(name, value), #name " is not the kernel's value");
#include "kernel_constants_kp.inc"
#undef KERNEL_KP_CONSTANT
}  // namespace kernel_constants_check

TEST_CASE("the KP layer's sentinels and positions are the kernel's") {
    using namespace netlab::process;
    using namespace netlab::process::kp;
    // Three sentinels that were one number, and none of them is the "disabled" attribute value.
    CHECK(OPC_DBL_INVALID != OPC_DBL_UNDEF);
    CHECK(OPC_DBL_UNDEF != OPC_DBL_NEG_INFINITY);
    CHECK(OPC_DBL_INVALID != kDisabledDouble);
    CHECK(OPC_DBL_NEG_INFINITY != kDisabledDouble);
    // Head and tail were exchanged.
    CHECK(OPC_QPOS_TAIL == -1);
    CHECK(OPC_QPOS_HEAD == -2);
    CHECK(OPC_LISTPOS_TAIL == -1);
    CHECK(OPC_LISTPOS_HEAD == -2);
}
