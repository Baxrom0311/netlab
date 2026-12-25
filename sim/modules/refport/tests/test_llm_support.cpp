// llm_mac's support, before llm_mac itself can link (it needs ip/ip_support.ex.c): the ethernet_v2
// `fields` structure crossing (src/ref_ethernet_support.cpp) and the generic data file lookup that
// finds the reference's LAN performance tables (ref/data, op_prg_gdf_read).
//
// PROVENANCE: ours. The procedures called are the reference's own, compiled from
// ref/src/ethernet_support.ex.c, and the tables read are the reference's (ref/data/PROVENANCE.tsv).

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <string>
#include <vector>

#include "netlab/ethernet/formats.hpp"
#include "script_process.hpp"

extern "C" {
#include "opnet.h"
#include "ethernet_support.h"
#include "llm_support.h"
}

namespace {

using netlab::refport::testing::run_script;
using netlab::refport::testing::Script;

struct Crossing {
    bool created = false;
    Compcode set_rc = OPC_COMPCODE_FAILURE;
    // our own named fields after the reference's set
    OpT_Int64 dst = 0, src = 0, last_sent = 0, fields_set = 0;
    int type = 0;
    double submit = 0;
    OpT_Packet_Size size = 0;
    // the reference's access form
    Compcode access_rc = OPC_COMPCODE_FAILURE;
    OpT_Int64 access_src = 0;
    double access_submit = 0;
    // the reference's get form, then a second get and access once it has been taken
    Compcode get_rc = OPC_COMPCODE_FAILURE;
    OpT_Int64 got_dst = 0;
    int got_type = 0, got_last_sent = 0;
    Compcode get_again_rc = OPC_COMPCODE_SUCCESS;
    Compcode access_after_rc = OPC_COMPCODE_SUCCESS;
    // the other direction: a frame whose header our MAC wrote, read as the structure
    Compcode ours_access_rc = OPC_COMPCODE_FAILURE;
    OpT_Int64 ours_dst = 0;
    int ours_last_sent = 0;
    Compcode unset_access_rc = OPC_COMPCODE_SUCCESS;
};

void cross(Crossing& c) {
    Packet* pk = op_pk_create_fmt("ethernet_v2");
    c.created = pk != OPC_NIL;
    if (!c.created) return;
    // As llm_mac.pr.c:3812-3827 builds it.
    EthT_Frame_Fields* f = ethernet_mac_pk_fdstruct_create();
    f->dst_addr = 0x0A0B0C0D0ELL;
    f->src_addr = 7;
    f->type = 0x800;
    f->last_sent_mac_id = 42;
    f->submit_time = 1.5;
    c.set_rc = op_pk_nfd_set(pk, "fields", f, ethernet_mac_pk_fdstruct_copy, ethernet_mac_pk_fdstruct_destroy,
                             static_cast<int>(sizeof(EthT_Frame_Fields)));
    (void)op_pk_nfd_get_int64(pk, "dst_addr", &c.dst);
    (void)op_pk_nfd_get_int64(pk, "src_addr", &c.src);
    (void)op_pk_nfd_get_int64(pk, "last_sent_mac_id", &c.last_sent);
    (void)op_pk_nfd_get_int64(pk, "fields_set", &c.fields_set);
    (void)op_pk_nfd_get(pk, "type", &c.type);
    (void)op_pk_nfd_get_dbl(pk, "submit_time", &c.submit);
    c.size = op_pk_total_size_get(pk);

    EthT_Frame_Fields* acc = OPC_NIL;
    c.access_rc = op_pk_nfd_access(pk, "fields", &acc);
    if (acc != OPC_NIL) {
        c.access_src = acc->src_addr;
        c.access_submit = acc->submit_time;
    }
    // As llm_mac.pr.c:4588-4606 takes it and frees it.
    EthT_Frame_Fields* got = OPC_NIL;
    c.get_rc = op_pk_nfd_get(pk, "fields", &got);
    if (got != OPC_NIL) {
        c.got_dst = got->dst_addr;
        c.got_type = got->type;
        c.got_last_sent = got->last_sent_mac_id;
        ethernet_mac_pk_fdstruct_destroy(got);
    }
    EthT_Frame_Fields* again = OPC_NIL;
    c.get_again_rc = op_pk_nfd_get(pk, "fields", &again);
    c.access_after_rc = op_pk_nfd_access(pk, "fields", &again);
    op_pk_destroy(pk);

    // A header written as our MAC writes it (ethernet/src/mac.cpp): named fields and the flag.
    Packet* ours = op_pk_create_fmt("ethernet_v2");
    EthT_Frame_Fields* unset = OPC_NIL;
    c.unset_access_rc = op_pk_nfd_access(ours, "fields", &unset);
    (void)op_pk_nfd_set_int64(ours, "dst_addr", 99);
    (void)op_pk_nfd_set_int64(ours, "last_sent_mac_id", 5);
    (void)op_pk_nfd_set_int64(ours, "fields_set", 1);
    EthT_Frame_Fields* read = OPC_NIL;
    c.ours_access_rc = op_pk_nfd_access(ours, "fields", &read);
    if (read != OPC_NIL) {
        c.ours_dst = read->dst_addr;
        c.ours_last_sent = read->last_sent_mac_id;
    }
    op_pk_destroy(ours);
}

}  // namespace

TEST_CASE("llm_mac's ethernet_v2 fields structure crosses into our named fields and back",
          "[refport][llm][packet]") {
    Crossing c;
    Script script;
    script.setup = [](netlab::process::Network& net, netlab::process::ObjId, netlab::process::ObjId) {
        netlab::ethernet::register_formats(net.formats());
    };
    script.begin = [&c] { cross(c); };
    const auto run = run_script(script);
    for (const auto& e : run.errors) INFO(e);
    CHECK(run.errors.empty());
    REQUIRE(c.created);

    // set: taken apart into our fields, and the frame given our MAC's header size
    CHECK(c.set_rc == OPC_COMPCODE_SUCCESS);
    CHECK(c.dst == 0x0A0B0C0D0ELL);
    CHECK(c.src == 7);
    CHECK(c.type == 0x800);
    CHECK(c.last_sent == 42);
    CHECK(c.submit == 1.5);
    CHECK(c.fields_set == 1);
    CHECK(c.size == 208);   // preamble 64 + fields 144 (ethernet/include/netlab/ethernet/constants.hpp)

    // access: read in place
    CHECK(c.access_rc == OPC_COMPCODE_SUCCESS);
    CHECK(c.access_src == 7);
    CHECK(c.access_submit == 1.5);

    // get: the caller's own block, and the field is then out of the packet
    CHECK(c.get_rc == OPC_COMPCODE_SUCCESS);
    CHECK(c.got_dst == 0x0A0B0C0D0ELL);
    CHECK(c.got_type == 0x800);
    CHECK(c.got_last_sent == 42);
    CHECK(c.get_again_rc == OPC_COMPCODE_FAILURE);
    CHECK(c.access_after_rc == OPC_COMPCODE_FAILURE);

    // a frame our MAC would build reads as the structure; one with no header does not
    CHECK(c.unset_access_rc == OPC_COMPCODE_FAILURE);
    CHECK(c.ours_access_rc == OPC_COMPCODE_SUCCESS);
    CHECK(c.ours_dst == 99);
    CHECK(c.ours_last_sent == 5);
}

namespace {

struct Tables {
    // the read itself, by the bare name the reference passes (llm_support.ex.c:484)
    bool read = false;
    int lines = 0;
    std::string first, second;
    // the reference's own parser over the reference's own table
    double gran = 0;
    int max_index = -1;
    double service_time_1 = -1, variance_1 = -1, service_time_10 = -1;
    // and its adjustment table (llm_support.ex.c:960-972)
    int adj_size_0 = -1;
    double adj_delay_0 = -1, adj_loss_0 = -1;
    bool missing_is_nil = false;
};

void tables(Tables& t) {
    if (List* l = op_prg_gdf_read("eth10T_perf_params")) {
        t.read = true;
        t.lines = op_prg_list_size(l);
        t.first = static_cast<const char*>(op_prg_list_access(l, 0));
        t.second = static_cast<const char*>(op_prg_list_access(l, 1));
        op_prg_list_free(l);
        op_prg_mem_free(l);
    }
    // The bare name of a table the installation does not ship (llm_support.ex.c:488).
    t.missing_is_nil = op_prg_gdf_read("fddi_perf_params") == OPC_NIL;
    if (!t.read) return;   // the reference's parser would end the run (llm_error) without the file

    LlmT_Lan_Perf_Data_Record* table = OPC_NIL;
    llm_lan_performance_table_build(LlmC_10BaseT, 2, &t.gran, &t.max_index, &table);
    if (table != OPC_NIL) {
        t.service_time_1 = table[1].service_time;
        t.variance_1 = table[1].service_time_variance;
        t.service_time_10 = table[10].service_time;
    }
    if (LlmT_Lan_Perf_Adj_Table* adj = llm_lan_performance_adjustment_table_build(LlmC_10BaseT)) {
        t.adj_size_0 = adj[0].packet_size;
        t.adj_delay_0 = adj[0].cont_delay_adj;
        t.adj_loss_0 = adj[0].packet_loss_adj;
    }
}

}  // namespace

TEST_CASE("op_prg_gdf_read finds the reference's LAN tables by bare name, and its own parser reads them",
          "[refport][llm][gdf]") {
    Tables t;
    Script script;
    script.begin = [&t] { tables(t); };
    const auto run = run_script(script);
    for (const auto& e : run.errors) INFO(e);
    CHECK(run.errors.empty());

    // ref/data/eth10T_perf_params.csv: "STATION COUNT", "2", then "#Load Granularity" (dropped)
    REQUIRE(t.read);
    CHECK(t.first == "STATION COUNT");
    CHECK(t.second == "2");
    CHECK(t.lines > 2);
    CHECK(t.missing_is_nil);

    // The block for two stations, as llm_support.ex.c:513-590 and :700-760 build it: load
    // granularity 1000000 over a 10 Mbit/s LAN is ten records, and entry j of the station table is
    // the file's record j-1 ("1,1.2354E-06,7.57484E-11,0" ... "10,...").
    CHECK(t.gran == 1000000.0);
    CHECK(t.service_time_1 == 1.2354E-06);
    CHECK(t.variance_1 == 7.57484E-11);
    CHECK(t.service_time_10 > t.service_time_1);
    // ref/data/eth10T_perf_adj_params.csv, first record "1000,0.139448235,51.52943679"
    CHECK(t.adj_size_0 == 1000);
    CHECK(t.adj_delay_0 == 0.139448235);
    CHECK(t.adj_loss_0 == 51.52943679);
}
