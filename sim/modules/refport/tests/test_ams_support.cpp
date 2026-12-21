// atm/ams_support_v2.ex.c -- the reference's ATM module-support package, component 8 of the
// 56-source closure in sim/tools/opnet/README.md.
//
// PROVENANCE: ours. Nothing here is copied from the reference. Every expected value was read off
// the reference's own control flow in ref/src/ams_support_v2.ex.c and is cited by line.
//
// What is NOT driven, and why. Twenty of its thirty entry points are the dynamic neighbour
// notification protocol: they walk a process's own `vdesc` list, send ICIs between modules and
// call op_sim_error to terminate the run when a topology is wrong. Those need a network with ATM
// modules wired to each other, which is a wave of its own. What IS driven here is every procedure
// that answers from its arguments alone -- the five converters and the three memory helpers --
// plus the one defect in that set, which is in a converter and would be invisible to a caller
// that did not look.

#include <catch2/catch_test_macros.hpp>

#include <cstring>
#include <string>

extern "C" {
#include "opnet.h"

// ams_interfaces_v2.h:440 wraps a declarator in parentheses, which GCC refuses as -Wparentheses
// from C++ and which sim/AGENTS.md section 7 forbids editing out of a reference header. The
// suppression is around the include, in OUR file, so nothing of theirs changes.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wparentheses"
#include "ams_interfaces_v2.h"
#pragma GCC diagnostic pop
}

extern "C" {
void  ams_objid_convert(Objid objid, char* string);
void  ams_amstype_convert(int mtype, char* string);
void  ams_objtype_convert(int mtype, char* string);
void  ams_qos_class_index_to_string_convert(int class_index, char* class_string);
void  ams_qos_class_char_to_index_convert(char* class_char, int* class_index_ptr);
void* ams_mem_alloc(int size);
void  ams_mem_free(void* mem_ptr);
void* ams_support_null_copy_proc(void* data_ptr);
void  ams_support_null_dealloc_proc(void* data_ptr);
void* ams_array_elements_add(void* array, int count, int add_count, int elem_size);
}

namespace {

// Every converter writes through a caller's buffer and says nothing about how much it needs. The
// longest string any of them writes is "ATM VPI[/VCI] translation", 25 bytes; 64 is what the
// reference's own callers give them.
struct Buf {
    char text[64] = {};
    const char* get() const { return text; }
};

}  // namespace

TEST_CASE("ams_amstype_convert names every module type it knows and refuses the rest",
          "[refport][ex][ams]") {
    Buf b;
    ams_amstype_convert(AMSC_MTYPE_UNKNOWN, b.text);
    CHECK(std::string(b.get()) == "unknown");
    ams_amstype_convert(AMSC_MTYPE_CALL_CONTROL, b.text);
    CHECK(std::string(b.get()) == "ATM Call Control");
    ams_amstype_convert(AMSC_MTYPE_ATM_SIG, b.text);
    CHECK(std::string(b.get()) == "ATM Signaling");
    ams_amstype_convert(AMSC_MTYPE_ATM_SWITCH, b.text);
    CHECK(std::string(b.get()) == "ATM switch");
    ams_amstype_convert(AMSC_MTYPE_ATM_LAYER, b.text);
    CHECK(std::string(b.get()) == "ATM layer interface");
    ams_amstype_convert(AMSC_MTYPE_ATM_XLATE, b.text);
    CHECK(std::string(b.get()) == "ATM VPI[/VCI] translation");
    ams_amstype_convert(AMSC_MTYPE_ATM_CLIENT, b.text);
    CHECK(std::string(b.get()) == "ATM client");
    ams_amstype_convert(AMSC_MTYPE_AAL, b.text);
    CHECK(std::string(b.get()) == "AAL");
    ams_amstype_convert(AMSC_MTYPE_XMIT, b.text);
    CHECK(std::string(b.get()) == "transmitter");
    ams_amstype_convert(AMSC_MTYPE_RECV, b.text);
    CHECK(std::string(b.get()) == "receiver");
    ams_amstype_convert(AMSC_MTYPE_QPS_UNKNOWN, b.text);
    CHECK(std::string(b.get()) == "unidentified queue or processor");

    // AMSC_MTYPE_ATM_RTE is 5 (ams_interfaces_v2.h:131) and the switch has no case for it, so the
    // one module type the header names and the converter does not know reads as an error -- which
    // is the right answer and is pinned here because it is the only one a reader would doubt.
    ams_amstype_convert(AMSC_MTYPE_ATM_RTE, b.text);
    CHECK(std::string(b.get()) == "error: unrecognized value");
    ams_amstype_convert(9999, b.text);
    CHECK(std::string(b.get()) == "error: unrecognized value");
}

TEST_CASE("ams_objtype_convert names the module object types", "[refport][ex][ams]") {
    Buf b;
    ams_objtype_convert(OPC_OBJTYPE_PROC, b.text);
    CHECK(std::string(b.get()) == "processor");
    ams_objtype_convert(OPC_OBJTYPE_QUEUE, b.text);
    CHECK(std::string(b.get()) == "queue");
    ams_objtype_convert(OPC_OBJTYPE_PTTX, b.text);
    CHECK(std::string(b.get()) == "point-to-point transmitter");
    ams_objtype_convert(OPC_OBJTYPE_PTRX, b.text);
    CHECK(std::string(b.get()) == "point-to-point receiver");
    ams_objtype_convert(OPC_OBJTYPE_ANT, b.text);
    CHECK(std::string(b.get()) == "antenna");
    // The comment at the top of the procedure says "Only module types are handled", and two
    // non-module types confirm it rather than it being an accident of the table.
    ams_objtype_convert(OPC_OBJTYPE_NODE_FIX, b.text);
    CHECK(std::string(b.get()) == "error: unrecognized value");
    ams_objtype_convert(OPC_OBJTYPE_STRM, b.text);
    CHECK(std::string(b.get()) == "error: unrecognized value");
}

TEST_CASE("ams_objid_convert prints the id and calls both invalid values 'none'",
          "[refport][ex][ams]") {
    Buf b;
    ams_objid_convert(OPC_OBJID_NULL, b.text);
    CHECK(std::string(b.get()) == "none");
    ams_objid_convert(OPC_OBJID_INVALID, b.text);
    CHECK(std::string(b.get()) == "none");
    ams_objid_convert(17, b.text);
    CHECK(std::string(b.get()) == "17");
}

TEST_CASE("ams_qos_class_index_to_string_convert answers for every class and formats the rest",
          "[refport][ex][ams]") {
    Buf b;
    ams_qos_class_index_to_string_convert(AMSC_QOS_CLASS_UNDEF, b.text);
    CHECK(std::string(b.get()) == "AMSC_QOS_CLASS_UNDEF");
    ams_qos_class_index_to_string_convert(AMSC_QOS_CLASS_CBR, b.text);
    CHECK(std::string(b.get()) == "AMSC_QOS_CLASS_CBR");
    ams_qos_class_index_to_string_convert(AMSC_QOS_CLASS_RT_VBR, b.text);
    CHECK(std::string(b.get()) == "AMSC_QOS_CLASS_RT_VBR");
    ams_qos_class_index_to_string_convert(AMSC_QOS_CLASS_NRT_VBR, b.text);
    CHECK(std::string(b.get()) == "AMSC_QOS_CLASS_NRT_VBR");
    ams_qos_class_index_to_string_convert(AMSC_QOS_CLASS_ABR, b.text);
    CHECK(std::string(b.get()) == "AMSC_QOS_CLASS_ABR");
    ams_qos_class_index_to_string_convert(AMSC_QOS_CLASS_UBR, b.text);
    CHECK(std::string(b.get()) == "AMSC_QOS_CLASS_UBR");
    // AMSC_QOS_CLASS_COUNT is 5 and is not a class, which is what the default branch is for.
    ams_qos_class_index_to_string_convert(AMSC_QOS_CLASS_COUNT, b.text);
    CHECK(std::string(b.get()) == "Invalid value (5)");
}

TEST_CASE("K32: ams_qos_class_char_to_index_convert leaves an unmatched name UNWRITTEN",
          "[refport][ex][ams]") {
    // The procedure's own comment promises "If there is no match, then the value
    // AMSC_QOS_CLASS_UNDEF is set in the class index". The chain of strcmp has no final `else`,
    // so only the literal "None" writes UNDEF and anything else writes nothing at all. The
    // sentinel below is a value no class uses, and it survives the call.
    char cbr[] = "CBR";
    char rtv[] = "RT_VBR";
    char nrt[] = "NRT_VBR";
    char abr[] = "ABR";
    char ubr[] = "UBR";
    char none[] = "None";
    char junk[] = "not a class";
    char lower[] = "cbr";

    int idx = -424242;
    ams_qos_class_char_to_index_convert(cbr, &idx);
    CHECK(idx == AMSC_QOS_CLASS_CBR);
    ams_qos_class_char_to_index_convert(rtv, &idx);
    CHECK(idx == AMSC_QOS_CLASS_RT_VBR);
    ams_qos_class_char_to_index_convert(nrt, &idx);
    CHECK(idx == AMSC_QOS_CLASS_NRT_VBR);
    ams_qos_class_char_to_index_convert(abr, &idx);
    CHECK(idx == AMSC_QOS_CLASS_ABR);
    ams_qos_class_char_to_index_convert(ubr, &idx);
    CHECK(idx == AMSC_QOS_CLASS_UBR);
    ams_qos_class_char_to_index_convert(none, &idx);
    CHECK(idx == AMSC_QOS_CLASS_UNDEF);

    // The finding. A caller that declared its index uninitialised -- which the comment invites --
    // reads an indeterminate value and then indexes an array of AMSC_QOS_CLASS_COUNT with it.
    idx = -424242;
    ams_qos_class_char_to_index_convert(junk, &idx);
    CHECK(idx == -424242);
    idx = -424242;
    ams_qos_class_char_to_index_convert(lower, &idx);  // the comparison is case sensitive
    CHECK(idx == -424242);
}

TEST_CASE("ams_mem_alloc, ams_mem_free and ams_array_elements_add move the elements across",
          "[refport][ex][ams]") {
    int* small = static_cast<int*>(ams_mem_alloc(3 * static_cast<int>(sizeof(int))));
    REQUIRE(small != nullptr);
    small[0] = 11;
    small[1] = 22;
    small[2] = 33;

    // Grows 3 to 5 and frees the old array itself, so `small` must not be touched after this.
    int* grown = static_cast<int*>(
        ams_array_elements_add(small, 3, 2, static_cast<int>(sizeof(int))));
    REQUIRE(grown != nullptr);
    CHECK(grown[0] == 11);
    CHECK(grown[1] == 22);
    CHECK(grown[2] == 33);

    // count == 0 is the first-allocation case: nothing is copied and nothing is freed, so passing
    // a null array is defined rather than a crash.
    int* fresh = static_cast<int*>(
        ams_array_elements_add(nullptr, 0, 4, static_cast<int>(sizeof(int))));
    REQUIRE(fresh != nullptr);

    ams_mem_free(grown);
    ams_mem_free(fresh);
}

TEST_CASE("the null structure procedures are identity and no-op", "[refport][ex][ams]") {
    int value = 5;
    CHECK(ams_support_null_copy_proc(&value) == &value);
    ams_support_null_dealloc_proc(&value);  // must not free it
    CHECK(value == 5);
}
