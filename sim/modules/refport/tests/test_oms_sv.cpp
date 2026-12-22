// utilities/oms/oms_sv.ex.c -- the reference's symbol-to-value package, component 5 of the
// 56-source closure in sim/tools/opnet/README.md. Like component 1 it depends on nothing else in
// that closure.
//
// PROVENANCE: ours. Nothing here is copied from the reference. Every expected value was read off
// the reference's own control flow in ref/src/oms_sv.ex.c and is cited by line.
//
// What is NOT driven here: the Port and Protocol packages, whose symbol tables come from a .gdf
// file the installation looks up through prg_tfile_path_get (:990 and oms_sv_package_init_proc's
// switch), and oms_sv_app_symbol_for_port_get, which reads the same file. Those need a model
// directory this product does not have; named rather than silently skipped. The Dscp, Tos,
// Precedence and Number packages answer from the file's own static tables and are driven in full.

#include <catch2/catch_test_macros.hpp>

#include <cstring>
#include <string>

extern "C" {
#include "opnet.h"
#include "oms_sv.h"
}

TEST_CASE("oms_sv_range_parse reads a number, a hyphen range, and surrounding space",
          "[refport][ex][sv]") {
    // Dscp's bounds are 0..0xff (:150-151), so these are all in range.
    const OmsT_Sv_Range one = oms_sv_range_parse("46", OmsC_Sv_Package_Type_Dscp);
    CHECK(one.start_value == 46);
    CHECK(one.end_value == 46);          // a single number sets both ends (:...range_str_copy)

    const OmsT_Sv_Range span = oms_sv_range_parse("10-22", OmsC_Sv_Package_Type_Dscp);
    CHECK(span.start_value == 10);
    CHECK(span.end_value == 22);

    // Leading and trailing space is stripped before anything is decided.
    const OmsT_Sv_Range padded = oms_sv_range_parse("   46   ", OmsC_Sv_Package_Type_Dscp);
    CHECK(padded.start_value == 46);
    CHECK(padded.end_value == 46);

    const OmsT_Sv_Range padded_span = oms_sv_range_parse("  10-22  ", OmsC_Sv_Package_Type_Dscp);
    CHECK(padded_span.start_value == 10);
    CHECK(padded_span.end_value == 22);
}

TEST_CASE("oms_sv_range_parse reports out-of-range and unparseable input as invalid",
          "[refport][ex][sv]") {
    // Above Dscp's max of 0xff.
    const OmsT_Sv_Range high = oms_sv_range_parse("256", OmsC_Sv_Package_Type_Dscp);
    CHECK(high.start_value == OMSC_SV_NUMBER_INVALID);
    CHECK(high.end_value == OMSC_SV_NUMBER_INVALID);

    // A range whose first half is out of bounds: the second is not even looked at (`if (!error)`).
    const OmsT_Sv_Range bad_span = oms_sv_range_parse("999-1000", OmsC_Sv_Package_Type_Dscp);
    CHECK(bad_span.start_value == OMSC_SV_NUMBER_INVALID);

    // A symbol that is in no table.
    const OmsT_Sv_Range unknown = oms_sv_range_parse("no_such_symbol", OmsC_Sv_Package_Type_Dscp);
    CHECK(unknown.start_value == OMSC_SV_NUMBER_INVALID);

    // The published invalid range agrees with what a failed parse returns.
    CHECK(oms_sv_range_invalid.start_value == OMSC_SV_NUMBER_INVALID);
    CHECK(oms_sv_range_invalid.end_value == OMSC_SV_NUMBER_INVALID);
}

TEST_CASE("the Dscp package resolves its own hard-coded symbols, both ways", "[refport][ex][sv]") {
    // dscp_symbol_mapping_table, the one package whose symbols are compiled in rather than read
    // from a .gdf file.
    struct { const char* symbol; int number; } cases[] = {
        {"Best Effort", 0}, {"Background", 8}, {"AF11", 10}, {"Standard", 16},
        {"AF23", 22}, {"Excellent", 24}, {"AF33", 30}, {"AF41", 34}, {"EF", 46},
    };
    for (const auto& c : cases) {
        const OmsT_Sv_Range r = oms_sv_range_parse(c.symbol, OmsC_Sv_Package_Type_Dscp);
        INFO("symbol " << c.symbol);
        CHECK(r.start_value == c.number);
        CHECK(r.end_value == c.number);

        // The two directions are in DIFFERENT UNITS, and the reference says so at the site: the
        // table holds the six-bit DSCP, oms_sv_range_parse answers in those units, and
        // oms_sv_dscp_symbol_for_number_get takes "the entire TOS byte" and shifts it right by two
        // before comparing. So the value the parse returns has to be shifted back LEFT by two to
        // be handed to the reverse lookup. A caller that round-trips without shifting gets
        // "Unknown", or another symbol entirely -- 34 comes back "Background", which is 8.
        char back[128] = {0};
        oms_sv_dscp_symbol_for_number_get(c.number << 2, back);
        CHECK(std::string(back) == c.symbol);
    }

    // Case matters -- the header says so in as many words, and the table is keyed on a string hash.
    CHECK(oms_sv_range_parse("ef", OmsC_Sv_Package_Type_Dscp).start_value == OMSC_SV_NUMBER_INVALID);

    // The round trip without the shift, pinned so the asymmetry above is not read as a typo.
    char unshifted[128] = {0};
    oms_sv_dscp_symbol_for_number_get(46, unshifted);
    CHECK(std::string(unshifted) == "Unknown");
    oms_sv_dscp_symbol_for_number_get(34, unshifted);
    CHECK(std::string(unshifted) == "Background");

    // A ToS byte whose top six bits are in no table entry.
    char unnamed[128] = {0};
    oms_sv_dscp_symbol_for_number_get(44 << 2, unnamed);
    CHECK(std::string(unnamed) == "Unknown");
}

TEST_CASE("FINDING K27: the Number package can parse nothing but zero",
          "[refport][ex][sv][finding]") {
    // ref/src/oms_sv.ex.c:150-151 give FIVE initialisers each to arrays of
    // OmsC_Sv_Package_Num_Types, which is SIX -- Port, Protocol, Dscp, Tos, Precedence, Number. So
    // both bounds for the Number package are the zero the missing initialiser leaves behind, and
    // oms_string_to_int rejects everything outside 0..0, whatever the caller asked for. The
    // reference's own oms_sv_number_range_parse macro (oms_sv.h:119) therefore answers INVALID for
    // every input but "0". Not patched here (sim/AGENTS.md section 7); finding K27.
    CHECK(oms_sv_range_parse("0", OmsC_Sv_Package_Type_Number).start_value == 0);
    CHECK(oms_sv_range_parse("1", OmsC_Sv_Package_Type_Number).start_value == OMSC_SV_NUMBER_INVALID);
    CHECK(oms_sv_range_parse("80", OmsC_Sv_Package_Type_Number).start_value == OMSC_SV_NUMBER_INVALID);
    CHECK(oms_sv_range_parse("1-10", OmsC_Sv_Package_Type_Number).start_value == OMSC_SV_NUMBER_INVALID);

    // The control: Tos is the package one index BEFORE Number, so it got the last initialiser that
    // was written and its bounds are the intended 0..0xff. Same input, different answer.
    CHECK(oms_sv_range_parse("80", OmsC_Sv_Package_Type_Tos).start_value == 80);
    CHECK(oms_sv_range_parse("255", OmsC_Sv_Package_Type_Precedence).start_value == 255);
}

TEST_CASE("oms_sv_range_list_parse splits on space and keeps an entry for an invalid range",
          "[refport][ex][sv]") {
    // The header's documented contract: one vector entry per range, the entry still present when
    // the range itself is invalid, and PRGC_NIL for a string with nothing in it.
    char list[] = "10 20-22 EF";
    PrgT_Vector* v = oms_sv_range_list_parse(list, OmsC_Sv_Package_Type_Dscp);
    REQUIRE(v != nullptr);
    REQUIRE(prg_vector_size(v) == 3);

    const auto* first = static_cast<const OmsT_Sv_Range_Spec*>(prg_vector_access(v, 0));
    const auto* second = static_cast<const OmsT_Sv_Range_Spec*>(prg_vector_access(v, 1));
    const auto* third = static_cast<const OmsT_Sv_Range_Spec*>(prg_vector_access(v, 2));
    REQUIRE(first != nullptr);
    REQUIRE(second != nullptr);
    REQUIRE(third != nullptr);
    CHECK(first->number_range.start_value == 10);
    CHECK(first->number_range.end_value == 10);
    CHECK(second->number_range.start_value == 20);
    CHECK(second->number_range.end_value == 22);
    CHECK(third->number_range.start_value == 46);

    // A copy is a deep copy of the range, and freeing one does not disturb the other.
    auto* copy = static_cast<OmsT_Sv_Range_Spec*>(oms_sv_range_spec_copy(const_cast<OmsT_Sv_Range_Spec*>(third)));
    REQUIRE(copy != nullptr);
    CHECK(copy->number_range.start_value == 46);
    // oms_sv.ex.c:380 returns PrgC_Compcode_Success, which is not OPC_COMPCODE_SUCCESS (K55).
    CHECK(oms_sv_range_spec_free(copy) == PrgC_Compcode_Success);
    CHECK(third->number_range.start_value == 46);

    for (int i = 0; i < prg_vector_size(v); ++i)
        (void) oms_sv_range_spec_free(prg_vector_access(v, i));
    prg_vector_destroy(v, PRGC_FALSE);

    char blank[] = "    ";
    CHECK(oms_sv_range_list_parse(blank, OmsC_Sv_Package_Type_Dscp) == nullptr);
}
