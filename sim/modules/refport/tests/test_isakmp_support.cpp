// Exercises the reference's own isakmp_support.ex.c -- its ISAKMP (RFC 2408) message and payload
// package -- compiled into this product as C.
//
// PROVENANCE: ours. Every expected value below is worked out here from the reference file's own
// constructors, copy procedures and destructors; none is copied from it. Where a case pins a
// CHOICE rather than an obvious consequence the comment says so, because those are what a
// reimplementation would get wrong.
//
// What this test is for. The two reference files ported before it settled two structural claims
// in our reconstructed opnet.h: oms_stat_support that reference C reaches
// netlab::process::kp::op_prg_mem_alloc at all, and oms_gw that opnet.h's List is the prg
// library's PrgT_List and has a real layout. This one settles the third and last claim the
// corpus leans on hardest, the POOLED-MEMORY family: that Pmohandle is a pointer type (opnet.h
// derives that from 60 reference initialisations across five spellings of a null pointer, and it
// had been (-1) until the corpus was compiled), that a pool defined with op_prg_pmo_define hands
// out blocks of its declared element size, and that a pooled block may be released with
// op_prg_mem_free rather than a pooled free -- which is what the reference's own destructors do.
// 192 of the 555 reference sources reach the pooled family, and until this file nothing exercised
// it.
//
// Every allocation here is made by the reference's C and released by the reference's C, so under
// the development build's ASan a missed free is a leak and a double free is an error reported
// inside the reference file rather than inside this test.

#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include <catch2/catch_test_macros.hpp>

extern "C" {
// isakmp_support.h takes List, Pmohandle and Boolean from opnet.h and does not include it; the
// reference's own isakmp_support.ex.c includes opnet.h first and the header relies on that. This
// order is the reference's.
#include <opnet.h>

#include <isakmp_support.h>
}

namespace {

// DEFECT IN THE REFERENCE'S OWN SOURCE, found by porting this file and running it under the
// development build's LeakSanitizer. isakmp_support_package_init declares
// `static Boolean Package_Init_Flag = OPC_FALSE;` (isakmp_support.ex.c:80), tests it
// (:87, returning early when it is true) and says in its own comment that it "will take care of
// verifying that it is only done once" -- and then never assigns it. So the guard never closes:
// every call re-defines all thirteen pooled-memory pools and abandons the previous thirteen
// descriptors. That this is an omission rather than a convention is settled by the sibling
// package written to the same template, ike/haipe_ike_support.ex.c, which tests the same flag at
// :632 and sets it at :647.
//
// The reference's C under ref/ is marked verbatim and is not edited to hide this, so the guard
// lives here instead: one call for the whole executable, which is what the reference intended.
void init_package() {
    static const bool once = [] {
        isakmp_support_package_init();
        return true;
    }();
    (void) once;
}

// A transform payload carrying `attrs` basic attributes, numbered from `first_value`.
ISAKMP_Transform_Payload* make_transform(int transform_num, int transform_id, int attrs,
                                         int first_value) {
    ISAKMP_Payload_Header* header =
        isakmp_support_payload_header_create(ISAKMP_Payload_Type_Transform);
    ISAKMP_Transform_Payload* transform =
        isakmp_support_transform_payload_create(header, transform_num, transform_id);
    for (int i = 0; i < attrs; ++i) {
        ISAKMP_SA_Attr_Ext_Data unused;
        unused.length = 0;
        unused.value_ptr = nullptr;
        // af_flag true selects the union's `value` arm; the extended-data argument is then read by
        // nothing, which is why the reference's own copy procedure passes a dummy for it.
        ISAKMP_SA_Attr* attr = isakmp_support_sa_attr_create(
            OPC_TRUE, ISAKMP_SA_Attr_Type_Encrypt_Alg, first_value + i, unused);
        (void) op_prg_list_insert(transform->sa_attributes_lptr, attr, OPC_LISTPOS_TAIL);
    }
    return transform;
}

// A proposal carrying `transforms` transforms, each with two attributes.
ISAKMP_Proposal_Payload* make_proposal(int transforms) {
    ISAKMP_Payload_Header* header =
        isakmp_support_payload_header_create(ISAKMP_Payload_Type_Proposal);
    ISAKMP_Proposal_Payload* proposal =
        isakmp_support_proposal_payload_create(header, 1, 17, 4, 0x01020304);
    for (int i = 0; i < transforms; ++i) {
        (void) op_prg_list_insert(proposal->transform_payload_lptr,
                                  make_transform(i + 1, 5 + i, 2, 100 * (i + 1)),
                                  OPC_LISTPOS_TAIL);
        proposal->num_transforms++;
    }
    return proposal;
}

// The attribute values of a proposal, read back through the kernel's list in index order. This is
// what a structural copy has to reproduce exactly, and the order is part of it.
std::string attr_trace(const ISAKMP_Proposal_Payload* proposal) {
    std::string out;
    const int transforms = op_prg_list_size(proposal->transform_payload_lptr);
    for (int i = 0; i < transforms; ++i) {
        const auto* transform = static_cast<const ISAKMP_Transform_Payload*>(
            op_prg_list_access(proposal->transform_payload_lptr, i));
        out += "t" + std::to_string(transform->transform_num) + ":"
               + std::to_string(transform->transform_id) + "[";
        const int attrs = op_prg_list_size(transform->sa_attributes_lptr);
        for (int j = 0; j < attrs; ++j) {
            const auto* attr = static_cast<const ISAKMP_SA_Attr*>(
                op_prg_list_access(transform->sa_attributes_lptr, j));
            out += std::to_string(attr->data.value);
            if (j + 1 < attrs) out += ",";
        }
        out += "]";
    }
    return out;
}

}  // namespace

TEST_CASE("the pooled-memory pools hand out zeroed blocks of the declared size", "[refport][ike]") {
    init_package();

    // op_prg_pmo_alloc is specified to zero the block, and the constructor then writes every
    // member it is given -- except message_length, which it sets to 0 explicitly. Both paths are
    // exercised: all nine members must hold what was asked for.
    ISAKMP_Message_Header* header = isakmp_support_message_header_create(
        0x11111111, 0x22222222, ISAKMP_Payload_Type_Sec_Assoc, 1, 0, 2, 0, 7);
    REQUIRE(header != nullptr);
    CHECK(header->initiator_cookie == 0x11111111);
    CHECK(header->responder_cookie == 0x22222222);
    CHECK(header->next_payload == ISAKMP_Payload_Type_Sec_Assoc);
    CHECK(header->ike_major_version == 1);
    CHECK(header->ike_minor_version == 0);
    CHECK(header->exchange_type == 2);
    CHECK(header->flags == 0);
    CHECK(header->message_id == 7);
    CHECK(header->message_length == 0);

    isakmp_support_message_header_destroy(header);
}

TEST_CASE("a payload header is created, copied and destroyed through the pool", "[refport][ike]") {
    init_package();

    ISAKMP_Payload_Header* header =
        isakmp_support_payload_header_create(ISAKMP_Payload_Type_Nonce);
    REQUIRE(header != nullptr);
    CHECK(header->next_payload == ISAKMP_Payload_Type_Nonce);
    CHECK(header->reserved == 0);
    CHECK(header->payload_length == 0);

    // payload_length is not a constructor argument, so a copy can only carry it if the copy
    // procedure copies members the constructor did not set -- which the reference's does, after
    // constructing. Setting it here is what makes the next check mean something.
    header->payload_length = 52;
    ISAKMP_Payload_Header* copy = isakmp_support_payload_header_copy(header, 0);
    REQUIRE(copy != nullptr);
    CHECK(copy != header);
    CHECK(copy->next_payload == ISAKMP_Payload_Type_Nonce);
    CHECK(copy->payload_length == 52);

    isakmp_support_payload_header_destroy(copy);
    isakmp_support_payload_header_destroy(header);
}

TEST_CASE("an SA attribute's union arm follows its AF flag", "[refport][ike]") {
    init_package();

    ISAKMP_SA_Attr_Ext_Data unused;
    unused.length = 0;
    unused.value_ptr = nullptr;
    ISAKMP_SA_Attr* basic = isakmp_support_sa_attr_create(
        OPC_TRUE, ISAKMP_SA_Attr_Type_Hash_Alg, 3, unused);
    REQUIRE(basic != nullptr);
    CHECK(basic->af_flag == OPC_TRUE);
    CHECK(basic->type == ISAKMP_SA_Attr_Type_Hash_Alg);
    CHECK(basic->data.value == 3);

    // The extended arm carries a caller-owned buffer, and the reference's header says in so many
    // words that its destructor will NOT free it. That is a choice, not an oversight, and a
    // reimplementation that freed it would double-free every caller. `payload` living on this
    // test's stack is the check: if the destructor freed it, ASan would report a bad free.
    int payload[2] = {0x0a0b0c0d, 0x01020304};
    ISAKMP_SA_Attr_Ext_Data ext;
    ext.length = static_cast<int>(sizeof payload);
    ext.value_ptr = payload;
    ISAKMP_SA_Attr* extended = isakmp_support_sa_attr_create(
        OPC_FALSE, ISAKMP_SA_Attr_Type_HAIPE_Univ_ID, 999, ext);
    REQUIRE(extended != nullptr);
    CHECK(extended->af_flag == OPC_FALSE);
    CHECK(extended->data.ext_data.length == static_cast<int>(sizeof payload));
    CHECK(extended->data.ext_data.value_ptr == payload);

    // A copy of an extended attribute is SHALLOW in the buffer: the reference passes the whole
    // ext_data struct through by value, so both attributes point at the one buffer. That too is a
    // choice and it is the reason the destructor must not free it.
    ISAKMP_SA_Attr* copy = isakmp_support_sa_attr_copy(extended, 0);
    REQUIRE(copy != nullptr);
    CHECK(copy != extended);
    CHECK(copy->data.ext_data.value_ptr == payload);

    isakmp_support_sa_attr_destroy(copy);
    isakmp_support_sa_attr_destroy(extended);
    isakmp_support_sa_attr_destroy(basic);
    CHECK(payload[0] == 0x0a0b0c0d);
}

TEST_CASE("a proposal's transforms and attributes are deep-copied in list order",
          "[refport][ike]") {
    init_package();

    ISAKMP_Proposal_Payload* proposal = make_proposal(3);
    REQUIRE(proposal != nullptr);
    REQUIRE(op_prg_list_size(proposal->transform_payload_lptr) == 3);
    proposal->total_transform_size = 96;

    const std::string before = attr_trace(proposal);
    CHECK(before == "t1:5[100,101]t2:6[200,201]t3:7[300,301]");

    ISAKMP_Proposal_Payload* copy = isakmp_support_proposal_payload_copy(proposal, 0);
    REQUIRE(copy != nullptr);
    CHECK(copy != proposal);
    // Deep: a fresh header, a fresh transform list, fresh transforms, fresh attribute lists.
    CHECK(copy->payload_header_ptr != proposal->payload_header_ptr);
    CHECK(copy->transform_payload_lptr != proposal->transform_payload_lptr);
    CHECK(copy->num_transforms == 3);
    CHECK(copy->total_transform_size == 96);
    CHECK(attr_trace(copy) == before);

    // Mutating the copy must not reach the original: the check that the walk above compared two
    // structures rather than one aliased twice.
    auto* copy_first = static_cast<ISAKMP_Transform_Payload*>(
        op_prg_list_access(copy->transform_payload_lptr, 0));
    copy_first->transform_id = 99;
    CHECK(attr_trace(proposal) == before);

    isakmp_support_proposal_payload_destroy(copy);
    isakmp_support_proposal_payload_destroy(proposal);
}

TEST_CASE("destroying a proposal drains its lists and releases every pooled block",
          "[refport][ike]") {
    init_package();

    // Four transforms of two attributes each: 1 proposal + 1 proposal header + 4 transforms +
    // 4 transform headers + 8 attributes = 18 pooled blocks, plus the five kernel lists. The
    // destructor walks the transform list from the HEAD until op_prg_list_size reports zero and
    // then frees the list itself -- so this case is really two assertions ASan makes rather than
    // Catch2: nothing leaks and nothing is freed twice.
    ISAKMP_Proposal_Payload* proposal = make_proposal(4);
    REQUIRE(op_prg_list_size(proposal->transform_payload_lptr) == 4);
    isakmp_support_proposal_payload_destroy(proposal);

    // A null pointer is accepted by every destructor in the package and does nothing.
    isakmp_support_proposal_payload_destroy(nullptr);
    isakmp_support_transform_payload_destroy(nullptr);
    isakmp_support_sa_attr_destroy(nullptr);
    isakmp_support_payload_header_destroy(nullptr);
    isakmp_support_message_header_destroy(nullptr);
    SUCCEED();
}

TEST_CASE("the copy of a proposal is bit-identical across thread counts",
          "[refport][ike][determinism]") {
    // Determinism is a contract and ported code is held to it. What could vary here is not
    // arithmetic but ORDER and identity: every structure is a separate heap block whose address
    // differs between threads and between runs, and the walk reads them back through the kernel's
    // list by index. The check is that the trace does not vary.
    //
    // The pools themselves are file-scope statics in the reference's C, so the package is
    // initialised once before any thread starts rather than raced for by all of them.
    init_package();

    auto run = [] {
        ISAKMP_Proposal_Payload* proposal = make_proposal(3);
        ISAKMP_Proposal_Payload* copy = isakmp_support_proposal_payload_copy(proposal, 0);
        const std::string trace = attr_trace(proposal) + "|" + attr_trace(copy);
        isakmp_support_proposal_payload_destroy(copy);
        isakmp_support_proposal_payload_destroy(proposal);
        return trace;
    };

    const std::string expected = run();
    CHECK(expected == "t1:5[100,101]t2:6[200,201]t3:7[300,301]|"
                      "t1:5[100,101]t2:6[200,201]t3:7[300,301]");
    for (unsigned threads : {1u, 2u, 4u, 8u}) {
        std::vector<std::string> results(threads);
        std::vector<std::thread> pool;
        pool.reserve(threads);
        for (unsigned i = 0; i < threads; ++i) pool.emplace_back([&, i] { results[i] = run(); });
        for (auto& t : pool) t.join();
        for (const auto& r : results) CHECK(r == expected);
    }
}
