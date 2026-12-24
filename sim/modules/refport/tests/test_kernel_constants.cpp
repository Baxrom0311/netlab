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

// ---- the two things finding K57 turned from a silent answer into a refusal ---------------------
//
// Each is run in a child, because the refusal is an abort that names the procedure; what is
// tested is that the parent sees the name and no clean exit.

#include <sys/wait.h>
#include <unistd.h>

#include <string>

#include "netlab/packet/packet.hpp"

TEST_CASE("constants child: a queue statistic this product does not keep", "[.constants_child_qstat]") {
    // p_q_const.h:86,89. Until K57 the number 1 was OUR bit-size statistic, so a model asking the
    // kernel's "packets inserted" was answered with a size in bits.
    (void)op_q_stat(OPC_QSTAT_IN_PKSIZE);
    SUCCEED("returned");
}

// The variadic op_pk_fd_set still refuses OPC_FIELD_SIZE_UNCHANGED for a number; the six typed
// setters answer it (the case after run_child).
TEST_CASE("constants child: a field set with its size unchanged", "[.constants_child_unchanged]") {
    netlab::packet::PacketIdGenerator ids;
    auto raw = netlab::packet::Packet::abstract(ids, netlab::SimTime{}, 0);
    (void)op_pk_fd_set(reinterpret_cast<::Packet*>(&raw), 0, OPC_FIELD_TYPE_INTEGER, 7,
                       static_cast<int>(OPC_FIELD_SIZE_UNCHANGED));
    SUCCEED("returned");
}

namespace {
struct Child {
    int status = 0;
    std::string output;
};
Child run_child(const char* tag_text) {
    int fd[2];
    REQUIRE(::pipe(fd) == 0);
    const ::pid_t pid = ::fork();
    REQUIRE(pid >= 0);
    if (pid == 0) {
        ::close(fd[0]);
        ::dup2(fd[1], 1);
        ::dup2(fd[1], 2);
        char self[] = "/proc/self/exe";
        std::string tag(tag_text);
        char* const argv[] = {self, tag.data(), nullptr};
        ::execv(self, argv);
        ::_exit(5);
    }
    ::close(fd[1]);
    Child c;
    char buf[4096];
    for (;;) {
        const ::ssize_t n = ::read(fd[0], buf, sizeof buf);
        if (n <= 0) break;
        c.output.append(buf, static_cast<std::size_t>(n));
    }
    ::close(fd[0]);
    REQUIRE(::waitpid(pid, &c.status, 0) == pid);
    return c;
}
}  // namespace

TEST_CASE("the kernel's inserted-packets statistic is refused by name, not answered with another",
          "[refport][constants]") {
    const Child c = run_child("[.constants_child_qstat]");
    INFO("child status " << c.status << ", output: " << c.output);
    CHECK_FALSE((WIFEXITED(c.status) && WEXITSTATUS(c.status) == 0));
    CHECK(c.output.find("op_q_stat (OPC_QSTAT_IN_PKSIZE") != std::string::npos);
}

TEST_CASE("OPC_FIELD_SIZE_UNCHANGED is refused by name by op_pk_fd_set, not read as a size of nothing",
          "[refport][constants]") {
    const Child c = run_child("[.constants_child_unchanged]");
    INFO("child status " << c.status << ", output: " << c.output);
    CHECK_FALSE((WIFEXITED(c.status) && WEXITSTATUS(c.status) == 0));
    CHECK(c.output.find("op_pk_fd_set (OPC_FIELD_SIZE_UNCHANGED)") != std::string::npos);
}

// The typed setters keep the size the field has (opnet_c_shim.cpp, sized_bits): the reference's
// WLAN MAC passes OPC_FIELD_SIZE_UNCHANGED on 140 of its calls. A numbered field set with 16 bits
// stays 16; a new one comes up with 0; an empty handle fails rather than being read.
TEST_CASE("OPC_FIELD_SIZE_UNCHANGED keeps a field's size in the typed setters", "[refport][constants]") {
    netlab::packet::PacketIdGenerator ids;
    auto raw = netlab::packet::Packet::abstract(ids, netlab::SimTime{}, 0);
    auto* p = reinterpret_cast<::Packet*>(&raw);
    REQUIRE(op_pk_fd_set_int32(p, 0, 5, 16) == OPC_COMPCODE_SUCCESS);
    REQUIRE(op_pk_fd_size(p, 0) == 16);
    REQUIRE(op_pk_fd_set_int32(p, 0, 7, OPC_FIELD_SIZE_UNCHANGED) == OPC_COMPCODE_SUCCESS);
    CHECK(op_pk_fd_size(p, 0) == 16);
    OpT_Int32 v = 0;
    REQUIRE(op_pk_fd_get_int32(p, 0, &v) == OPC_COMPCODE_SUCCESS);
    CHECK(v == 7);
    REQUIRE(op_pk_fd_set_dbl(p, 1, 2.5, OPC_FIELD_SIZE_UNCHANGED) == OPC_COMPCODE_SUCCESS);
    CHECK(op_pk_fd_size(p, 1) == 0);
    netlab::packet::Packet empty;
    CHECK(op_pk_fd_set_int32(reinterpret_cast<::Packet*>(&empty), 0, 7, OPC_FIELD_SIZE_UNCHANGED) ==
          OPC_COMPCODE_FAILURE);
}
