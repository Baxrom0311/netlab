// The External System Interface is refused by name (issue #249), and this runs the refusal.
// PROVENANCE: ours. The seven names and signatures are the reference's; see ../include/opnet.h.
//
// A refusal nothing ever runs is a claim. Each of the seven procedures is called in a child
// process of its own -- an abort ends the process, so seven aborts need seven processes -- and the
// parent requires three things of each: it printed the standard refusal carrying ITS OWN name, it
// did not exit normally, and it never returned to the line after the call.
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdlib>
#include <cstring>
#include <string>

#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

extern "C" {
#include "opnet.h"
}

namespace {

constexpr std::array<const char*, 7> kNames{
    "op_esys_interface_value_get",  "op_esys_interface_value_set",  "op_esys_interface_array_get",
    "op_esys_interface_array_set",  "op_esys_interface_vector_get", "op_esys_interface_vector_set",
    "op_intrpt_esys_interface",
};
constexpr const char* kWhich = "NETLAB_ESYS_REFUSAL";
constexpr const char* kReturned = "NETLAB-ESYS-CALL-RETURNED";

void call(const std::string& name) {
    double value = 0.0;
    double array[2] = {0.0, 0.0};
    ::SimT_Vvec_Vector vec{nullptr, 0};
    const ::Esys_Interface iface = 0;
    if (name == "op_esys_interface_value_get") (void)::op_esys_interface_value_get(iface, &value, 0);
    if (name == "op_esys_interface_value_set") (void)::op_esys_interface_value_set(iface, OPC_ESYS_NOTIFY_IMMEDIATELY, 1.0);
    if (name == "op_esys_interface_array_get") (void)::op_esys_interface_array_get(iface, array, 0);
    if (name == "op_esys_interface_array_set") (void)::op_esys_interface_array_set(iface, OPC_ESYS_NOTIFY_NEVER, array, 0);
    if (name == "op_esys_interface_vector_get") (void)::op_esys_interface_vector_get(iface, vec, 0);
    if (name == "op_esys_interface_vector_set") (void)::op_esys_interface_vector_set(iface, 0.0, vec, 0);
    if (name == "op_intrpt_esys_interface") (void)::op_intrpt_esys_interface();
}

struct Child {
    std::string err;
    int status = 0;
};

Child run_child(const char* name) {
    int fd[2];
    REQUIRE(::pipe(fd) == 0);
    const ::pid_t pid = ::fork();
    REQUIRE(pid >= 0);
    if (pid == 0) {
        ::close(fd[0]);
        ::dup2(fd[1], STDERR_FILENO);
        ::dup2(fd[1], STDOUT_FILENO);
        ::close(fd[1]);
        ::setenv(kWhich, name, 1);
        char self[] = "/proc/self/exe";
        char tag[] = "[.esys_abort]";
        char* const argv[] = {self, tag, nullptr};
        ::execv(self, argv);
        ::_exit(5);
    }
    ::close(fd[1]);
    Child c;
    char buf[4096];
    for (;;) {
        const ::ssize_t n = ::read(fd[0], buf, sizeof buf);
        if (n <= 0) break;
        c.err.append(buf, static_cast<std::size_t>(n));
    }
    ::close(fd[0]);
    REQUIRE(::waitpid(pid, &c.status, 0) == pid);
    return c;
}

}  // namespace

// The child: calls the one procedure the environment names. Hidden, and never run on its own by
// the suite -- with the variable unset it fails rather than passing on nothing.
TEST_CASE("the child of the External System Interface refusal", "[.esys_abort]") {
    const char* which = std::getenv(kWhich);
    REQUIRE(which != nullptr);
    call(which);
    std::fputs(kReturned, stderr);
    FAIL("the call returned");
}

TEST_CASE("each of the seven External System Interface procedures aborts in its own name",
          "[refport][esys]") {
    for (const char* name : kNames) {
        const Child c = run_child(name);
        INFO(name << ": status " << c.status << "\n" << c.err);
        const std::string want =
            std::string("reference code called ") + name + ", which this product has no analogue for";
        CHECK(c.err.find(want) != std::string::npos);
        CHECK(c.err.find(kReturned) == std::string::npos);
        CHECK_FALSE((WIFEXITED(c.status) && WEXITSTATUS(c.status) == 0));
        // No other of the seven is named: the abort is the callee's own, not a neighbour's.
        for (const char* other : kNames) {
            if (std::strcmp(other, name) == 0) continue;
            CHECK(c.err.find(std::string("reference code called ") + other + ",") == std::string::npos);
        }
    }
}

// What the header promises a reference file that mentions the family: the reference's own values
// (p_esys_type.h:28-39, p_esys_const.h:24-32, opnet_constants.h:208-226), and the three interrupt
// types, which op_intrpt_type() never returns.
TEST_CASE("the External System Interface names compile with the reference's values", "[refport][esys]") {
    static_assert(OPC_ESYS_SUCCESS == 0);
    static_assert(OPC_ESYS_BAD_SCHEDULE_TIME == 8);
    static_assert(OPC_ESYS_NAME_GLOBAL == 1 && OPC_ESYS_NAME_LOCAL == 2);
    static_assert(OPC_ESYS_INTERFACE_DIMENSION_INVALID == -1);
    static_assert(OPC_ESYS_TYPE_INTEGER == 0 && OPC_ESYS_TYPE_UNDEFINED == 8);
    static_assert(OPC_ESYS_DIR_IN == 0 && OPC_ESYS_DIR_NC == 3);
    static_assert(OPC_ESYS_SIDE_TOP == 1 && OPC_ESYS_SIDE_RIGHT == 4);
    static_assert(sizeof(::Esys_Interface) == sizeof(::Objid));
    CHECK(OPC_ESYS_NOTIFY_IMMEDIATELY == -3.0);
    CHECK(OPC_ESYS_NOTIFY_NEVER == -4.0);
    // The three interrupt types carry the kernel's own numbers (p_irpt_const.h:34,38,39), which
    // finding K57 gave the whole list on main the same day; this branch had numbered them 14..16
    // after our old order and the merge took main's.
    static_assert(OPC_INTRPT_ESYS_DIRECT == 10);
    static_assert(OPC_INTRPT_ESYS_INTERFACE == 14);
    static_assert(OPC_INTRPT_ESYS_INTERFACE_EXT == 15);
}
