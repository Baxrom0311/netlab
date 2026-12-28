// Findings K2, K143 and K144 at the C boundary: what a port of reference C gets from an ICI
// attribute nobody wrote, and from one this product carries as text.
//
// PROVENANCE: ours.
//
// The reference's ICI files declare three kinds of attribute -- integer, double, structure -- and
// no string (sim/tools/opnet/ici_reference_defaults.tsv: 610 attributes of 138 files). A string
// attribute of ours under a reference name is therefore a STRUCTURE to the reference C that reads
// it: an address this product holds as text where the reference holds an InetT_Address*. So the
// untyped op_ici_attr_get/op_ici_attr_set must move a whole pointer for one, never the text's
// bytes. Until 2026-12-25 the get copied the text over the caller's pointer -- one NUL byte of
// it for the empty string, which is how udp declares a nil -- and the set read the caller's
// structure as a C string.
#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "netlab/ip/formats.hpp"
#include "netlab/packet/format.hpp"
#include "netlab/process/kp.hpp"
#include "netlab/refport/ref_process.hpp"
#include "netlab/udp/formats.hpp"
#include "opnet.h"
#include "script_process.hpp"

namespace {

using netlab::packet::FieldDef;
using netlab::refport::testing::run_script;
using netlab::refport::testing::Script;

// A pointer value no get may leave behind, and whose low byte is not 0x00: a get that wrote only
// one NUL over it leaves 0x5a5a5a5a5a5a5a00, which is neither this nor nil.
void* sentinel() { return reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x5a5a5a5a5a5a5aa5ull)); }

void declare(netlab::process::Network& net) {
    // `text_nil` is how udp declares `src_addr@structure@OPC_NIL@`; `text` how it declares
    // `rem_addr@structure@@`; `count`, `ratio`, `handle` and `held` are the other kinds with no
    // declared default.
    (void)net.formats().add({"test_unset_ici",
                             {FieldDef::string("text_nil", 0, std::string{}), FieldDef::string("text"),
                              FieldDef::int_("count", 0), FieldDef::real("ratio"), FieldDef::uint_("handle", 64),
                              FieldDef::packet("held")}});
    (void)net.formats().add(netlab::udp::formats::inet_encap_req());
    netlab::ip::register_formats(net.formats());
}

struct Seen {
    int rc_text_nil = 0, rc_text = 0, rc_count = 0, rc_ratio = 0, rc_handle = 0, rc_held = 0;
    void* text_nil = nullptr;
    void* text = nullptr;
    int count = -7;
    double ratio = -7.5;
    void* handle = nullptr;
    Packet* held = nullptr;
    int rc_i32 = 0, rc_i64 = 0, rc_dbl = 0, rc_ptr = 0;
    OpT_Int32 i32 = -7;
    OpT_Int64 i64 = -7;
    double dbl = -7.5;
    void* ptr = nullptr;
    int rc_set_nil = 0, rc_after_set = 0;
    void* after_set = nullptr;
    std::string stored_after_set = "?";
};

}  // namespace

TEST_CASE("K2 an unset ICI attribute reads SUCCESS with the kind's zero through every getter", "[refport][k2][ici]") {
    Seen s;
    Script script;
    script.setup = [](netlab::process::Network& net, netlab::process::ObjId, netlab::process::ObjId) { declare(net); };
    script.begin = [&s] {
        Ici* ici = op_ici_create("test_unset_ici");
        s.count = -7;
        s.rc_count = op_ici_attr_get(ici, "count", &s.count);
        s.rc_ratio = op_ici_attr_get(ici, "ratio", &s.ratio);
        s.handle = sentinel();
        s.rc_handle = op_ici_attr_get(ici, "handle", &s.handle);
        s.held = static_cast<Packet*>(sentinel());
        s.rc_held = op_ici_attr_get(ici, "held", &s.held);
        s.rc_i32 = op_ici_attr_get_int32(ici, "count", &s.i32);
        s.rc_i64 = op_ici_attr_get_int64(ici, "count", &s.i64);
        s.rc_dbl = op_ici_attr_get_dbl(ici, "ratio", &s.dbl);
        s.ptr = sentinel();
        s.rc_ptr = op_ici_attr_get_ptr(ici, "handle", &s.ptr);
        op_ici_destroy(ici);
    };
    const auto run = run_script(script);
    CHECK(run.errors.empty());
    CHECK(s.rc_count == OPC_COMPCODE_SUCCESS);
    CHECK(s.count == 0);
    CHECK(s.rc_ratio == OPC_COMPCODE_SUCCESS);
    CHECK(s.ratio == 0.0);
    CHECK(s.rc_handle == OPC_COMPCODE_SUCCESS);
    CHECK(s.handle == nullptr);
    CHECK(s.rc_held == OPC_COMPCODE_SUCCESS);
    CHECK(s.held == nullptr);
    CHECK(s.rc_i32 == OPC_COMPCODE_SUCCESS);
    CHECK(s.i32 == 0);
    CHECK(s.rc_i64 == OPC_COMPCODE_SUCCESS);
    CHECK(s.i64 == 0);
    CHECK(s.rc_dbl == OPC_COMPCODE_SUCCESS);
    CHECK(s.dbl == 0.0);
    CHECK(s.rc_ptr == OPC_COMPCODE_SUCCESS);
    CHECK(s.ptr == nullptr);
}

TEST_CASE("K144 the untyped get of a structure carried as text writes a whole nil pointer", "[refport][k144][ici]") {
    Seen s;
    Script script;
    script.setup = [](netlab::process::Network& net, netlab::process::ObjId, netlab::process::ObjId) { declare(net); };
    script.begin = [&s] {
        Ici* ici = op_ici_create("test_unset_ici");
        s.text_nil = sentinel();
        s.rc_text_nil = op_ici_attr_get(ici, "text_nil", &s.text_nil);
        s.text = sentinel();
        s.rc_text = op_ici_attr_get(ici, "text", &s.text);
        op_ici_destroy(ici);
    };
    const auto run = run_script(script);
    CHECK(run.errors.empty());
    // All eight bytes: 0x5a5a5a5a5a5a5a00 is what one NUL written over the sentinel leaves.
    CHECK(s.rc_text_nil == OPC_COMPCODE_SUCCESS);
    CHECK(s.text_nil == nullptr);
    CHECK(s.rc_text == OPC_COMPCODE_SUCCESS);
    CHECK(s.text == nullptr);
}

TEST_CASE("K144 the untyped set of a nil structure pointer stores the nil of the text that carries it",
          "[refport][k144][ici]") {
    Seen s;
    Script script;
    script.setup = [](netlab::process::Network& net, netlab::process::ObjId, netlab::process::ObjId) { declare(net); };
    script.begin = [&s] {
        Ici* ici = op_ici_create("test_unset_ici");
        (void)op_ici_attr_set_str(ici, "text", "10.0.0.1");  // a typed write of the text itself
        s.rc_set_nil = op_ici_attr_set(ici, "text", OPC_NIL);
        char buf[64] = "?";
        (void)op_ici_attr_get_str(ici, "text", buf);
        s.stored_after_set = buf;
        s.after_set = sentinel();
        s.rc_after_set = op_ici_attr_get(ici, "text", &s.after_set);
        op_ici_destroy(ici);
    };
    const auto run = run_script(script);
    CHECK(run.errors.empty());
    CHECK(s.rc_set_nil == OPC_COMPCODE_SUCCESS);
    CHECK(s.stored_after_set.empty());
    CHECK(s.rc_after_set == OPC_COMPCODE_SUCCESS);
    CHECK(s.after_set == nullptr);
}

// The four refusals. Each is run by a ctest of its own (CMakeLists.txt, expect_abort.cmake),
// which holds the process to ending by name; the FAIL is what a returning call reaches.
namespace {
void run_begin(void (*body)()) {
    Script script;
    script.setup = [](netlab::process::Network& net, netlab::process::ObjId, netlab::process::ObjId) { declare(net); };
    script.begin = body;
    (void)run_script(script);
}
}  // namespace

TEST_CASE("K144 the untyped get of text that names a structure nobody can build is refused by name",
          "[.k144_get_abort]") {
    run_begin([] {
        Ici* ici = op_ici_create("test_unset_ici");
        (void)op_ici_attr_set_str(ici, "text", "10.0.0.1");
        // Room for what the old get wrote: the text and its NUL, nine bytes over an eight-byte pointer.
        union {
            void* p;
            char room[64];
        } dest{};
        (void)op_ici_attr_get(ici, "text", &dest.p);
    });
    FAIL("the untyped get of a text-carried structure with no materialiser returned");
}

TEST_CASE("K144 the untyped set of a structure into text nobody can print is refused by name", "[.k144_set_abort]") {
    run_begin([] {
        Ici* ici = op_ici_create("test_unset_ici");
        // A structure, as reference C hands one over; NUL-terminated so that the old set, which
        // read it as a C string, stopped inside it.
        static char block[16] = "\x01\x02\x03";
        (void)op_ici_attr_set(ici, "text", static_cast<void*>(block));
    });
    FAIL("the untyped set of a structure into a text attribute with no store returned");
}

TEST_CASE("K143 an inet_encap_req whose dest_addr nobody set is refused where the reference would fault",
          "[.k143_encap_abort]") {
    run_begin([] {
        Ici* ici = op_ici_create("inet_encap_req");
        void* addr = nullptr;
        (void)op_ici_attr_get(ici, "dest_addr", &addr);  // ref/src/ip_encap_v4.pr.c:339, then :347 reads *addr
    });
    FAIL("the get of an unset inet_encap_req dest_addr returned");
}

TEST_CASE("K143 an ip_arp_req_v4 whose next_addr nobody set is refused where the reference would fault",
          "[.k143_ipif_abort]") {
    run_begin([] {
        Ici* ici = op_ici_create("ip_arp_req_v4");
        void* addr = nullptr;
        (void)op_ici_attr_get_ptr(ici, "next_addr", &addr);  // ref/src/ams_ipif_v4.pr.c:1082, then :1088 reads *addr
    });
    FAIL("the get of an unset ip_arp_req_v4 next_addr returned");
}
