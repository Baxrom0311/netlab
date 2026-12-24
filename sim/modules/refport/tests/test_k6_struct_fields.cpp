// Finding K6: structure fields, and the model mutex (finding K110's neighbour, the same probe).
//
// PROVENANCE: ours. The oracle is the reference itself: sim/tools/opnet/probes/k6-struct-fields/
// holds the probe (NLSXmk.em.c), the driver that ran it in the VM on 2026-12-23, and what the
// reference printed (run.txt). tests/k6_struct_probe.c is the same process code compiled against
// our kernel; this case runs it and compares every `NLSX ` line with the reference's.

#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "k6_struct_probe.h"
#include "netlab/refport/ref_process.hpp"
#include "script_process.hpp"

extern "C" {
#include "opnet.h"
}

namespace {

using netlab::refport::testing::run_script;
using netlab::refport::testing::Script;

std::vector<std::string> probe_lines(const std::string& text) {
    std::vector<std::string> out;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.rfind("NLSX ", 0) == 0) out.push_back(line);
    }
    return out;
}

std::string joined(const std::vector<std::string>& v) {
    std::string s;
    for (const auto& x : v) s += "\n  " + x;
    return s;
}

}  // namespace

TEST_CASE("K6 a structure field is copied, accessed, got and freed as the reference's kernel does",
          "[refport][k6][packet]") {
    std::ifstream f(NETLAB_K6_CAPTURE);
    REQUIRE(f.good());
    std::stringstream ss;
    ss << f.rdbuf();
    const std::vector<std::string> reference = probe_lines(ss.str());
    REQUIRE(reference.size() == 19);  // START, M x2, F, S1, A1, C1-C3, R1, G1, D1, N1, N2, P1, P2, O1, X1, DONE

    std::string buf(8192, '\0');
    Script script;
    std::string format_error;
    script.setup = [&format_error](netlab::process::Network& net, netlab::process::ObjId, netlab::process::ObjId) {
        if (auto st = netlab::refport::register_wlan_formats(net.formats()); !st) format_error = st.error().message;
    };
    script.begin = [&buf] { k6_struct_probe(buf.data(), static_cast<int>(buf.size())); };
    const auto run = run_script(script);
    INFO("register_wlan_formats: " << format_error);
    CHECK(format_error.empty());
    const std::vector<std::string> ours = probe_lines(buf.c_str());

    INFO("ours:" << joined(ours));
    INFO("run errors:" << joined(run.errors));
    REQUIRE(ours.size() == reference.size());
    for (std::size_t i = 0; i < ours.size(); ++i) {
        INFO("line " << i);
        CHECK(ours[i] == reference[i]);
    }
    CHECK(run.errors.empty());
}

namespace {
// SSCOP's STAT parameters as ref/include/ams_sscop_defs.h:224-236 shapes them: sequence numbers
// and a list of its own, copied and freed by procedures that copy and free the list.
struct StatLike {
    int n_r = 0;
    int n_mr = 0;
    int* list = nullptr;
    int count = 0;
};
int g_blocks = 0;
int g_lists = 0;
int g_block_frees = 0;
int g_list_frees = 0;
int g_copies = 0;
StatLike* stat_like(int count) {
    auto* s = static_cast<StatLike*>(op_prg_mem_alloc(sizeof(StatLike)));
    ++g_blocks;
    s->n_r = 3;
    s->n_mr = 9;
    s->count = count;
    s->list = static_cast<int*>(op_prg_mem_alloc(sizeof(int) * static_cast<unsigned>(count)));
    ++g_lists;
    for (int i = 0; i < count; ++i) s->list[i] = 40 + i;
    return s;
}
void* stat_copy(void* from, size_t) {
    ++g_copies;
    auto* f = static_cast<StatLike*>(from);
    StatLike* t = stat_like(f->count);
    t->n_r = f->n_r;
    t->n_mr = f->n_mr;
    for (int i = 0; i < f->count; ++i) t->list[i] = f->list[i];
    return t;
}
void stat_free(void* p) {
    auto* s = static_cast<StatLike*>(p);
    op_prg_mem_free(s->list);
    ++g_list_frees;
    op_prg_mem_free(s);
    ++g_block_frees;
}
struct SizeSeen {
    int fresh = -1, set_sized = -1, field_size = -1, copy_size = -1, copy_resized = -1, orig_after = -1;
    int unchanged = -1, got_rc = 0, after_get = -1, same_list_value = -1;
};
}  // namespace

// What ams_aal_sscop.pr.c does with `PDU Parameters` of ams_sscop_pdu (atm/ams_sscop_pdu.pk.m:
// `Information` packet unset, `PDU Parameters` structure 56 unset, `PDU Type` integer 8 set): it
// sets the field with op_pk_fd_set and the size of the PDU type it builds, "fd_set is used to set
// the correct size of the field" (ref/src/ams_aal_sscop.pr.c:1399-1400). The PDU is charged that
// size; op_pk_copy copies the block through the model's procedure, list and all; each block is
// freed once, by the model's procedure.
TEST_CASE("K6 the struct form of op_pk_fd_set sets the field's size in the packet, as SSCOP sets it",
          "[refport][k6][packet][size]") {
    g_blocks = g_lists = g_block_frees = g_list_frees = g_copies = 0;
    SizeSeen seen;
    Script script;
    std::string format_error;
    script.setup = [&format_error](netlab::process::Network& net, netlab::process::ObjId, netlab::process::ObjId) {
        if (auto st = netlab::refport::register_atm_formats(net.formats()); !st) format_error = st.error().message;
    };
    script.begin = [&seen] {
        Packet* pdu = op_pk_create_fmt("ams_sscop_pdu");
        const int idx = op_pk_nfd_name_to_index(pdu, "PDU Parameters");
        seen.fresh = static_cast<int>(op_pk_total_size_get(pdu));
        // STAT's size is the PDU's to say; 12 bytes here.
        op_pk_fd_set(pdu, idx, OPC_FIELD_TYPE_STRUCT, stat_like(2), 12 * 8, stat_copy, stat_free, sizeof(StatLike));
        seen.set_sized = static_cast<int>(op_pk_total_size_get(pdu));
        seen.field_size = static_cast<int>(op_pk_fd_size(pdu, idx));
        Packet* cp = op_pk_copy(pdu);
        seen.copy_size = static_cast<int>(op_pk_total_size_get(cp));
        op_pk_nfd_size_set(cp, "PDU Parameters", 20 * 8);
        seen.copy_resized = static_cast<int>(op_pk_total_size_get(cp));
        seen.orig_after = static_cast<int>(op_pk_total_size_get(pdu));
        // A set with OPC_FIELD_SIZE_UNCHANGED keeps the size the packet gave the field.
        op_pk_fd_set(cp, idx, OPC_FIELD_TYPE_STRUCT, stat_like(1), OPC_FIELD_SIZE_UNCHANGED, stat_copy, stat_free,
                     sizeof(StatLike));
        seen.unchanged = static_cast<int>(op_pk_total_size_get(cp));
        StatLike* got = nullptr;
        seen.got_rc = op_pk_nfd_get(pdu, "PDU Parameters", &got) == OPC_COMPCODE_SUCCESS ? 1 : 0;
        seen.after_get = static_cast<int>(op_pk_total_size_get(pdu));
        if (got != nullptr) {
            seen.same_list_value = got->list[1];
            stat_free(got);
        }
        op_pk_destroy(cp);
        op_pk_destroy(pdu);
    };
    const auto run = run_script(script);
    CHECK(format_error.empty());
    INFO("run errors:" << joined(run.errors));
    CHECK(run.errors.empty());
    CHECK(seen.fresh == 8);  // `PDU Type`, the one field set
    CHECK(seen.set_sized == 8 + 96);
    CHECK(seen.field_size == 96);
    CHECK(g_copies == 1);
    CHECK(seen.copy_size == 8 + 96);
    CHECK(seen.copy_resized == 8 + 160);
    CHECK(seen.orig_after == 8 + 96);
    CHECK(seen.unchanged == 8 + 160);
    CHECK(seen.got_rc == 1);
    CHECK(seen.after_get == 8);  // stripped, and an unset field of this format is charged nothing
    CHECK(seen.same_list_value == 41);
    // Three blocks made (the original, its copy, and the one set over the copy's), and each block
    // and each list freed exactly once: the one set over by the set, the one got by its caller, the
    // last by op_pk_destroy.
    CHECK(g_blocks == 3);
    CHECK(g_block_frees == 3);
    CHECK(g_list_frees == 3);
}

namespace {
int g_null_frees = 0;
void* null_copy(void* p, size_t) { return p; }
void null_free(void*) { ++g_null_frees; }
struct UntypedSeen {
    int struct_rc = 0, int_rc = 0, wide_rc = 0;
    void* got_ptr = nullptr;
    int port = -1;
    long long address = -1;
    int after_get_set = -1;
};
}  // namespace

// op_pk_fd_get is (pkptr, fd_index, value_ptr): the field's own type says what value_ptr holds
// (op_kp_cover.h:1161-1163). The two shapes the ATM devices use: the generator's numbered
// structure fields, read back by the sink (ref/src/ams_traf_gen_v3.pr.c:1175-1179,
// ams_traf_sink_v3.pr.c:238-240), and the port value signalling appends to a SETUP and the call
// process reads at the last index (ams_atm_signaling.pr.c:1071-1072, ams_atm_call_src_v3.pr.c:2817).
// A declared integer of 33 to 64 bits in a format whose integers are typed `integer` is an int.
TEST_CASE("op_pk_fd_get is the reference's untyped form, and the field says what the pointer holds",
          "[refport][k6][packet]") {
    g_null_frees = 0;
    UntypedSeen seen;
    int delay_handle = 7;
    Script script;
    std::string format_error;
    script.setup = [&format_error](netlab::process::Network& net, netlab::process::ObjId, netlab::process::ObjId) {
        if (auto st = netlab::refport::register_atm_formats(net.formats()); !st) format_error = st.error().message;
    };
    script.begin = [&seen, &delay_handle] {
        Packet* data = op_pk_create(0);
        op_pk_fd_set(data, 0, OPC_FIELD_TYPE_STRUCT, &delay_handle, 0, null_copy, null_free, 0);
        seen.struct_rc = op_pk_fd_get(data, 0, &seen.got_ptr) == OPC_COMPCODE_SUCCESS ? 1 : 0;
        seen.after_get_set = op_pk_fd_is_set(data, 0) ? 1 : 0;
        op_pk_destroy(data);

        Packet* setup = op_pk_create_fmt("ams_atm_setup_v2");
        op_pk_nfd_set(setup, "called party address", 5);
        const int last = op_pk_fd_max_index(setup) + 1;
        op_pk_fd_set(setup, last, OPC_FIELD_TYPE_INTEGER, 3, 0);
        seen.int_rc = op_pk_fd_get(setup, op_pk_fd_max_index(setup), &seen.port) == OPC_COMPCODE_SUCCESS ? 1 : 0;
        int address = -1;
        seen.wide_rc = op_pk_fd_get(setup, op_pk_nfd_name_to_index(setup, "called party address"), &address) ==
                               OPC_COMPCODE_SUCCESS
                           ? 1
                           : 0;
        seen.address = address;
        op_pk_destroy(setup);
    };
    const auto run = run_script(script);
    CHECK(format_error.empty());
    INFO("run errors:" << joined(run.errors));
    CHECK(run.errors.empty());
    CHECK(seen.struct_rc == 1);
    CHECK(seen.got_ptr == &delay_handle);
    CHECK(seen.after_get_set == 0);
    CHECK(g_null_frees == 0);  // a get hands the block over; nothing frees it
    CHECK(seen.int_rc == 1);
    CHECK(seen.port == 3);
    CHECK(seen.wide_rc == 1);
    CHECK(seen.address == 5);
}
