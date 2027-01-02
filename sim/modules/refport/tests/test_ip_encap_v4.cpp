// The reference's own generated process model ip/ip_encap_v4.pr.c, compiled into this product,
// registered under its own name and driven by netlab::process::FsmEngine.
//
// PROVENANCE: ours. Nothing here is copied from the reference. What the cases assert is what the
// reference's file DOES -- which stream it demultiplexes a PDU from, which attributes of the
// request ICI it reads, what it writes into the datagram it builds and what it charges for it --
// and the expected numbers are computed here, not read out of a reference run.
//
// sink.pr.c (PR #200, #204) showed the engine can drive generated C. This is the harder claim:
// a reference PROTOCOL model, with state variables it fills by discovering its own neighbours,
// support procedures from six of the reference's own libraries, and a packet it builds from an
// ICI -- running in the product and producing the same datagram as our own IpEncap.
//
// DECAP runs too, as of 2026-12-20. It had been refused: its first two statements are
//     op_pk_nfd_access (ip_pkptr, "fields", &ip_dgram_fd_ptr)
//     op_ici_attr_get (ll_iciptr, "rte_info_fields", &intf_ici_fdstruct_ptr)
// and both name a STRUCTURE field -- the reference carries a pointer to a heap IpT_Dgram_Fields
// and a heap IpT_Rte_Ind_Ici_Fields in them. This product still has no pointer-valued packet field
// or ICI attribute and still refuses one, because sim/CONTRACT.md forbids a result that depends on
// a pointer value. What changed is the answer to a question that had not been asked: every one of
// DECAP's sixteen dereferences through those two pointers is a READ, so the struct does not have
// to be STORED -- it is MATERIALISED on access from the named fields this product does carry
// (src/struct_fields.hpp), which is the inverse of the ip_dgram_fields_set that was already there.
// The last two cases drive a datagram through it.

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "netlab/ip/formats.hpp"
#include "netlab/ip/processes.hpp"
#include "netlab/process/models.hpp"
#include "netlab/process/module.hpp"
#include "netlab/ip/encap_support.hpp"
#include "netlab/ip/types.hpp"
#include "netlab/refport/ref_process.hpp"
#include "netlab/udp/formats.hpp"
#include "../src/struct_fields.hpp"

extern "C" {
#include "ip_addr_v4.h"
#include "ip_dgram_sup.h"
}

using namespace netlab;
using namespace netlab::process;

// A DEFECT IN THE REFERENCE'S OWN SOURCE, reported and not worked around. ip_encap_v4's
// STRM_DEMUX state allocates `interface_table` and one IpT_Encap_Interface per neighbour with
// `op_prg_mem_alloc` (ip/ip_encap_v4.pr.c:985 and :1040) and nothing ever frees them: the only
// deallocation in the whole 1224-line file is `Vos_Poolmem_Dealloc (op_sv_ptr)` in its
// termination block (:1133), which releases the state block and not what the state block points
// at. In a reference run the process lives for the whole simulation and it never shows; here
// every Network teardown leaves it behind, 24 bytes a process.
//
// Fixing it would mean editing code that ref/ marks as verbatim, so it is not fixed. The
// suppression names the reference procedure and nothing else, so our own allocations in the same
// binary are still checked; the alternative -- a kernel-side pool that frees at teardown -- is a
// change to netlab::process::kp::op_prg_mem_alloc and a decision for the owner.
//
// The second template is ip_address_pkg_init, and it is a different kind of leak: the package's
// initialiser allocates the standard IPv6 multicast addresses one prg_mem_alloc at a time
// (ip_addr_v4.ex.c:300-301 and the fifteen like it) and stores each in a file-scope InetT_Address,
// for the life of the process. 272 bytes in 17 allocations, once, measured on this machine
// 2026-12-20. The reference never frees them either, and there is nothing to free them from:
// ip_addr_v4.ex.c has no teardown procedure at all.
//
// The third template is tr_mac_op_v2 and it is a THIRD kind, created by the op_sim_end fix of
// 2026-12-21 rather than found by it. `ring_reg`'s enter block creates two lists and a record with
// op_prg_list_create at tr_mac_op_v2.pr.c:2466 and then reaches tr_mac_error at :2550, which no
// longer returns, so the unwind abandons them: 88 bytes in 3 allocations, measured on this machine
// by tests/test_tr_mac_op_v2.cpp's ring_reg case. The reference abandons exactly the same three --
// its error path allocates them and then ends the process -- so this is its own leak made visible
// and not a new one, and the proof is that the reference has no free for them anywhere: the only
// deallocation in the 3719-line file is Vos_Poolmem_Dealloc (op_sv_ptr) in its termination block.
// What would actually fix it is the same kernel-side pool freed at teardown that the first
// template asks for, and that is still the owner's decision rather than this module's.
//
// The fourth and fifth are the CPU resource (2026-12-22) and they are the FIRST kind again, larger.
// oms_resource_manager's Spawn state allocates its parsed attributes (oms_resource_manager.pr.c:91)
// and oms_simple_cpu's Init allocates everything a CPU is -- the resource and its elements
// (oms_resource_support.ex.c:60, :66, :76, :86), the background-utilisation state and array
// (oms_bgutil.ex.c:8127, :4308), the multi-tasking table (oms_simple_cpu.pr.c:214, :220) and its
// own parsed attributes (:129) -- for the life of the simulation. Neither file frees any of it:
// oms_simple_cpu.pr.c's only deallocations are the call record at :426 and Vos_Poolmem_Dealloc of
// the state block, and oms_resource_support.ex.c has no procedure that destroys a resource at
// all. Measured by tests/test_oms_resource.cpp on this machine: 12404 bytes in 274 allocations
// over the 36 CPUs its cases build, every one under one of the two names below. As with the
// first template, the suppression names the reference's procedures and nothing of ours.
extern "C" const char* __lsan_default_suppressions();
extern "C" const char* __lsan_default_suppressions() {
    return "leak:ip_encap_v4\n"
           // mobile_ip_reg_mgr (tests/test_mobile_ip_reg.cpp), three of the reference's own: the UDP
           // command ICI it creates at ref/src/mobile_ip_reg_mgr.pr.c:444 is a state variable kept for
           // the process's life (no termination block); and its second discovery at :419 into the
           // list of its first at :407 drops the first's result cell, since oms_pr_process_discover
           // re-initialises the list it is given (utilities/oms/oms_pr.ex.c:184), as ours does
           "leak:mobile_ip_reg_mgr.pr.c\n"
           // ams_atm_gw.ex.c:296 frees each visited record, and :301 -> :699 then frees the LIST with
           // op_prg_mem_free, which leaves its cells: 24 bytes per module walked, per call. The
           // reference's own defect (finding K90 (e)).
           "leak:ams_atm_gw_neighbor_query\n"
           "leak:ip_address_pkg_init\n"
           "leak:tr_mac_op_v2\n"
           // the hub's port table, allocated once at ref/src/tr_hub_proc.pr.c:418 and kept for the
           // run: the model has no termination block and frees nothing but its discovery lists
           "leak:tr_hub_proc\n"
           // the same table in the FDDI hub, ref/src/fddi_hub_proc.pr.c:411
           "leak:fddi_hub_proc\n"
           // dist_source's table of distributions, allocated once at ref/src/dist_source.pr.c:137; the
           // model has no termination block
           "leak:dist_source_sv_init\n"
           // oms_packet_discarder's list of discard windows (ref/src/oms_packet_discarder.pr.c:126) and
           // each window's record (:191): no termination block, and a record taken off the list at
           // :300 is not freed either
           "leak:oms_pkt_discard_sv_init\n"
           "leak:oms_pkt_discard_record_init\n"
           // pnni_overload_proc frees the list of discovered processes with op_prg_mem_free, which
           // leaves its cells (ref/src/pnni_overload_proc.pr.c:341-347), and its overload list with
           // op_prg_list_free, which leaves the list itself (:115, :155): finding K87 (c)
           "leak:pnni_overload_obtain_pnni_pr_handle\n"
           "leak:pnni_overload_comp_attr_obtain\n"
           // The FDDI MAC frees nothing it allocates for the life of the run. Measured by
           // tests/test_fddi_ring.cpp with this line removed (GCC 15 Debug, 2026-12-22): 36572 bytes
           // in 490 allocations over its seven cases, every direct one under fddi_mac_v4 -- its
           // `fddi_mac_ind` ICI, one per connected MAC (ref/src/fddi_mac_v4.pr.c:4127), and with
           // it the ICI's attributes; the THT timer of each shared MAC (:571); the switched
           // MAC's frame list (:3971); and the cell of a one-element list that
           // fddi_ring_register_status_get releases with op_prg_mem_free instead of emptying it
           // first (ref/src/fddi_addr_resolve_sup_v4.ex.c:159-162), once per call.
           "leak:fddi_mac_v4\n"
           "leak:oms_simple_cpu\n"
           "leak:oms_resource_manager\n"
           // server_mgr copies its process model's name into categorized memory
           // (ref/src/server_mgr.pr.c:326-328) and frees nothing: its termination block deallocates
           // only the state. Measured by tests/test_host_models.cpp: 11 bytes per server_mgr.
           "leak:server_mgr_sv_init\n"
           // hsrp and hsrp_group keep what they allocate for a configured group for the life of the
           // run -- the group record and its strings (ref/src/hsrp.pr.c:509-710), the virtual-address
           // array (:817, :821), the statistic handles (:1181, :1272), the UDP command ICI
           // (ref/src/hsrp_group.pr.c:495) and the multicast registration -- and hsrp's four frees
           // and hsrp_group's one are of other things. Measured by tests/test_rrp_models.cpp: 4218
           // bytes in 47 allocations, every one under a procedure whose name begins hsrp.
           "leak:hsrp\n"
           // a file distribution is kept for the run and never released: oms_dist_support.ex.c:441, :465
           "leak:oms_dist_load_from_file\n"
           // oms_buffer.ex.c:2015, :2028 and :2112 empty the three lists of a pool or a buffer with
           // prg_list_free, which "empt[ies] the list, without deallocating the list itself"
           // (kernel prg_list_funcs.h:31), and nothing frees the three headers afterwards: 40 bytes
           // each, per pool and per buffer destroyed. The reference's own defect (finding K67).
           "leak:oms_buffer_pool_create_storage\n"
           "leak:oms_buffer_create_storage\n"
           // The ATM switch node of test_atm_models.cpp (2026-12-23), the first kind again: the
           // three models allocate the node's ATM state, neighbour data, switch and port maps and
           // the attributes they parse for the life of the run, and free none of it. Their only
           // termination code frees the state block (ams_atm_layer_v3.pr.c:1610,
           // ams_atm_sw_v3.pr.c:6411, ams_atm_trans_v3.pr.c:1386). Measured by the first full
           // GCC suite that ran those cases, which failed on this and nothing else: 3808 bytes in
           // 105 allocations directly, each under one of the three, and 224524 bytes in 2782
           // reachable only from them. The VC tables, call descriptors and cells they hold are
           // the reference's support procedures' allocations, called from the test's
           // call-control stand-in.
           "leak:ams_atm_layer_v3\n"
           "leak:ams_atm_sw_v3\n"
           "leak:ams_atm_trans_v3\n"
           // The SPVC network of tests/test_atm_spvc.cpp (2027-01-02), the first run of the ATM
           // switch's device models in this binary. Each line names ONE reference C function, exactly
           // (anchored), the innermost reference frame of the stacks it covers (ams_mem_alloc, the
           // reference's allocator wrapper, is skipped: the line names its caller). Measured
           // 2027-01-02, GCC 15.2 Debug ASan, `netlab_refport_tests "[spvc]"` at 54322ba5. With
           // none of these lines: 108099 bytes in 2094 allocations, 38404 in 745 direct and 69695
           // in 1349 indirect, every stack with a reference frame and none of ours alone. Per
           // line, LeakSanitizer's own "Suppressions used" with them in, over the seven [spvc] cases
           // (nine networks): bytes in allocations, direct and indirect together. It counts a stack
           // under the innermost frame any template matches, so a stack that runs through an ATM
           // switch model counts here when one of these functions is deeper. That is why the 19
           // lines hold 261027 bytes in 3886: ams_atm_sw_v3, ams_atm_layer_v3 and ams_atm_trans_v3 above
           // fell from 279480 bytes in 3984 to 252600 in 3120 in the same run. The sites each line
           // names are the ones its stacks reached first with the lines off.
           // Finding K50 (b): what a finished network's reference code allocated and did not free
           // is never given back. For the sixteen lines below, the model keeps it for the run
           // and no termination block frees it.
           "leak:^ams_aal5_conn_v3$\n"                // 32576 bytes in 384: ams_aal5_conn_v3.pr.c:660 ICI, :747 PDU list
           "leak:^ams_neighbor_data_build$\n"         // 33792 bytes in 864: ams_support_v2.ex.c:71, :170, :224
           "leak:^ams_aal_disp_v3$\n"                 // 40896 bytes in 536: ams_aal_disp_v3.pr.c:714, :810-811, :1077-1078
           "leak:^ams_atm_dr_route_inc$\n"            // 12480 bytes in 192: ams_atm_dr_v3.pr.c:850-863
           "leak:^ams_sscop_sv_init$\n"               // 6400 bytes in 160: ams_aal_sscop.pr.c:314, :338-341
           "leak:^ams_aal_sscop$\n"                   // 5120 bytes in 128: ams_aal_sscop.pr.c:2287-2290, its four queues
           "leak:^ams_neighbor_desc_add$\n"           // 12672 bytes in 528: ams_support_v2.ex.c:299
           "leak:^ams_atm_dr_class_cost_update$\n"    // 2304 bytes in 96: ams_atm_dr_v3.pr.c:582, :620
           "leak:^ams_atm_dr_v3$\n"                   // 59264 bytes in 456: ams_atm_dr_v3.pr.c:1897, :1901, :2100
           "leak:^ams_atm_call_control_sv_init$\n"    // 1920 bytes in 48: ams_atm_call_control.pr.c:256, :259
           "leak:^ams_atm_rte_mod_sv_init$\n"         // 1920 bytes in 48: ams_atm_dr_v3.pr.c:223, :226
           "leak:^ams_atm_mgmt_mod_sv_init$\n"        // 1728 bytes in 24: ams_atm_signaling.pr.c:227
           "leak:^ams_atm_call_control$\n"            // 960 bytes in 24: ams_atm_call_control.pr.c:2270
           "leak:^ams_atm_signaling$\n"               // 42336 bytes in 248: ams_atm_signaling.pr.c:1420
           "leak:^ams_cc_basetraf_spawn$\n"           // 512 bytes in 16: ams_atm_call_control.pr.c:400, ams_basetraf's argument memory
           "leak:^ams_basetraf$\n"                    // 384 bytes in 16: ams_basetraf.pr.c:672, oms_basetraf_src's argument memory
           // K50 (b) too, but the reference would have freed these later in the run. The tests stop
           // at 0.5 s. The wake-up ICI of each SPVC is pending then, and the call control that
           // receives it at 1.0 s destroys it (ams_atm_call_control.pr.c:2698).
           "leak:^oms_atm_pvx_conf_wakeup_source_modules$\n"  // 4735 bytes in 85: atm_spvx_conf.pr.c:2858
           // Finding K127, the reference's own leaks, whatever the run's length: (a) the discovery
           // list returned without being freed on the one-call-control path; (b) the dummy argument
           // memory for the parser call control creates, whose one pointer is a local.
           "leak:^oms_atm_pvx_conf_obtain_source_module$\n"  // 1024 bytes in 32: atm_spvx_conf.pr.c:2944, :2950
           "leak:^ams_cc_spvx_conf_spawn$\n"          // 4 bytes in 1: ams_atm_call_control.pr.c:1453
           // oms_bgutil_attr_definer decomposes the packet-size string (ref/src/
           // oms_bgutil_attr_definer.pr.c:176) and never frees the list
           "leak:attr_def_bgutil_traf_config_parse\n"
           // oms_buffer_pool_demo: a packet the insertion criterion refuses is neither queued nor
           // destroyed (ref/src/oms_buffer_pool_demo.pr.c:326-333), and the end state destroys
           // buffers while the pool holds packets, not buffers (:462-467), so each buffer's
           // processing flag (:232) outlives it: finding K93
           "leak:oms_buffer_pool_demo.pr.c\n"
           // smart_mac_config's contention table and sets (ref/src/smart_mac_config.pr.c:133-136,
           // :426-434): the model has no termination block
           "leak:smart_mac_config.pr.c\n"
           // docsis_attribute_definer's profile names: each table's default entry allocates one
           // and, for PHS, overwrites it with a literal at once (ref/src/
           // docsis_attribute_definer.pr.c:254-255); a modulation row's overhead names (:1031)
           // are looked up and dropped. No termination block frees the rest.
           "leak:docsis_attribute_definer.pr.c\n"
           // serial_hub's forwarding table, its stream tables (ref/src/serial_hub.pr.c:192, :592)
           // and every one a duplicate address replaces (:405-424): the model has no termination
           // block and nothing removes an entry
           "leak:serial_hub.pr.c\n"
           // llm_support.ex.c's LAN performance tables (tests/test_llm_support.cpp, 2026-12-25).
           // The database is kept for the run in a function static (:394-450), and each LAN keeps
           // its table and adjustment table in its state. But the parser also never frees the
           // lists op_prg_str_decomp returns, one per line read (:531, :560, :581, :995, :1002,
           // :1016): that is the reference's own leak. Measured with these two lines off, GCC 15
           // Debug: 53616 bytes in 2140 allocations, every direct one under one of the two.
           "leak:llm_lan_performance_table_build\n"
           "leak:llm_lan_performance_adjustment_table_build\n"
           // llm_mac itself (tests/test_llm_mac.cpp, 2026-12-25): its state-variable initialiser,
           // its two waits and its per-member set-up allocate the LAN's queues, lists, tables, ICI
           // and background state for the life of the run, and the model has no termination
           // block (ref/src/llm_mac.pr.c:5554), so its terminate frees the state block only.
           // Measured with this line off, GCC 15 Debug, the five [llm] cases: 13896 bytes in 218
           // allocations, every direct one with a frame in llm_mac.pr.c.
           "leak:llm_mac.pr.c\n"
           // ip_traf_gen creates its ip_encap_req_v4 ICI once, in its state-variable initialiser
           // (ref/src/ip_traf_gen.pr.c:139), reuses it for every packet and never destroys it;
           // the model has no termination block. Measured 2026-12-23 with this line off: 160 bytes
           // in 4 direct allocations under this line, 14216 bytes in all beneath them.
           "leak:ip_traf_gen_dispatcher_sv_init\n"
           // A configured ip_traf_gen flow's table, allocated when the flows are read
           // (ref/src/ip_traf_gen.pr.c:203-226) and kept for the run. The Raw Packet Generator frees
           // nothing it allocates for the life of the run either: the dispatch record
           // (rpg_dispatcher.pr.c:165), the discovery lists (:536, :491 of rpg_mgr's, never freed),
           // rpg_mgr's destination table and shared child record (rpg_mgr.pr.c:771-790, :1338),
           // and each rpg_source's request ICI and statistic block (rpg_source.pr.c:166-176); none
           // of the five has a termination block that frees them. Measured 2026-12-23 with these
           // lines off, tests/test_rpg.cpp and the ip_traf_gen cases: 2384 bytes in 42 direct
           // allocations (22528 in 207 with what they hold), every one under one of these names.
           "leak:ip_traf_gen_packet_flow_info_read\n"
           // igrp keeps everything it allocates for the life of the run and its termination block
           // frees only its state (ref/src/igrp.pr.c:6125-6133): its distribution, request ICI and
           // event list (igrp_sv_init, :570, :593, :631), the delay table (:671-687), the route
           // table (:1010), its interface table (:4836) and route-table record (:4915), and the
           // timer ICIs still pending when the run ends (:2108, :2126; an expired or cancelled one
           // is destroyed, :850). Measured by tests/test_igrp_model.cpp's first case with this line
           // off (GCC 15.2 Debug, 2026-12-24): 3360 bytes in 75 direct allocations and 16889 in 259
           // beneath them, every direct one under igrp.pr.c. The pattern names the file because
           // part of it is allocated in the process function itself, whose frame every igrp
           // allocation has; this product's half of igrp's packets is checked on its own, outside
           // igrp, by the "routing information is a structure field" case.
           "leak:igrp.pr.c\n"
           // The common route table's own two, finding K109: a promoted backup entry taken off the
           // backup list and never freed (ref/src/ip_cmn_rte_table.ex.c:3318, allocated at :5703),
           // and the combined redistribution list emptied with prg_list_free and not released
           // (:6833, :6591). Measured by tests/test_rrp_models.cpp's RIP-backup case: 128 bytes in 4
           // allocations, two of each.
           "leak:ip_cmn_rte_enter_backup\n"
           "leak:ip_cmn_rte_table_redist_matrix_entries_combine\n"
           "leak:rpg_dispatcher\n"
           "leak:rpg_mgr\n"
           "leak:rpg_source\n"
           "leak:rpg_onoff_source\n"
           "leak:rpg_flow\n"
           // The WLAN MAC's flags, receiver-channel state, queues and indication ICI
           // (wlan_mac.pr.c:1269, :1345, :1355, :1576, :1617), its table of peers (:8469, :8552,
           // :8562), and the interface's request ICI (wlan_mac_interface.pr.c:138), allocated
           // once for the run; both termination blocks are empty (wlan_mac.pr.c:9159-9166).
           // Measured 2026-12-23 with these lines off, tests/test_wlan_mac.cpp under
           // the reference's order of one instant: 16660 bytes in 220 allocations, every direct one under
           // the first two names and the peer table's under the MAC's FSM (the file name, since
           // the FSM function's name is a prefix of every procedure of the file).
           "leak:wlan_mac_sv_init\n"
           "leak:wlan_mac_higher_layer_intf_sv_init\n"
           "leak:ref/src/wlan_mac.pr.c\n"
           // The HCF MAC's state the same way: its flags, receiver-channel state, per-category
           // queues and indication ICI (wlan_mac_hcf.pr.c:1540, :1568, :1610, :1792, :1833, :1899),
           // allocated once in wlan_hcf_sv_init for the run; "No Termination Block" (:13721).
           // Measured 2026-12-24 with these two lines off, the HCF case of tests/test_wlan_mac.cpp
           // under the reference's order of one instant: 3242 bytes in 54 allocations, 20 of the 21 reports
           // with a frame in wlan_mac_hcf.pr.c and the 21st indirect.
           "leak:wlan_hcf_sv_init\n"
           "leak:ref/src/wlan_mac_hcf.pr.c\n"
           ;
}

namespace {

// The PDU the transport hands down, and the request it installs with it. Every value is one the
// reference's ENCAP state reads by name out of `ip_encap_req_v4`.
constexpr std::uint64_t kPduBits = 800;  // 100 bytes
constexpr std::int32_t kTtl = 51;
constexpr std::int32_t kTos = 0xB8;
constexpr std::int32_t kConnClass = 3;
constexpr std::int32_t kOutIntf = 2;
constexpr std::uint32_t kSrc = 0x0A000001u;  // 10.0.0.1
constexpr std::uint32_t kDest = 0x0A000002u;  // 10.0.0.2
const SimTime kSendAt = SimTime::from_ms(100);
// A second PDU, because one is not enough to reach finding K11's clash: WAIT's conditions are only
// evaluated when WAIT is LEFT, so a run with a single packet enters WAIT and stops there.
const SimTime kSendAt2 = SimTime::from_ms(200);

// A transport stand-in: registers as "udp" and sends two PDUs with an ip_encap_req_v4 ICI each.
class Transport final : public Process {
public:
    static const FsmDef& table() {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_transport";
            d.initial = "init";
            d.states = {{"init", true, "init", "", ""}, {"run", false, "", "run", ""}};
            d.transitions = {{"init", "run", "default", "", "tr_0"}, {"run", "run", "", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    const FsmDef& fsm() const override { return table(); }
    void bind(Binder& b) override {
        b.exec("init", &Transport::init_enter);
        b.exec("run", &Transport::run_exit);
    }

private:
    void init_enter() {
        const ObjId module = kp::op_id_self().value_or(kInvalidObjId);
        const ObjId node = kp::op_id_parent(module).value_or(kInvalidObjId);
        auto h = oms::oms_pr_process_register(node, module, self(), "udp");
        if (h) {
            (void)oms::oms_pr_attr_set(*h, "protocol", AttrValue{std::string("udp")});
            (void)oms::oms_pr_attr_set(*h, "node objid", AttrValue{node});
            (void)oms::oms_pr_attr_set(*h, "module objid", AttrValue{module});
        }
        (void)kp::op_intrpt_schedule_self(kSendAt, 0);
    }
    void run_exit() {
        auto pk = kp::op_pk_create(kPduBits);
        if (!pk) return;
        auto req = kp::op_ici_create(ip::fmt_name::encap_req_v4);
        if (!req) return;
        (void)kp::op_ici_attr_set_int32(*req, "dest_addr", static_cast<std::int32_t>(kDest));
        (void)kp::op_ici_attr_set_int32(*req, "src_addr", static_cast<std::int32_t>(kSrc));
        (void)kp::op_ici_attr_set_int32(*req, "TTL", kTtl);
        (void)kp::op_ici_attr_set_int32(*req, "Type of Service", kTos);
        (void)kp::op_ici_attr_set_int32(*req, "connection_class", kConnClass);
        (void)kp::op_ici_attr_set_int32(*req, "ECN", 1);
        (void)kp::op_ici_attr_set_int32(*req, "out_intf_index", kOutIntf);
        (void)kp::op_ici_install(std::move(*req));
        (void)kp::op_pk_send(std::move(*pk), 0);
        (void)kp::op_ici_install(std::nullopt);
        if (++sent_ == 1) (void)kp::op_intrpt_schedule_self(kSendAt2, 0);
    }

    int sent_ = 0;
};

// What the network layer below IP sees. Registers as "ip" -- which is how ip_encap_v4's
// STRM_DEMUX learns its instrm_from_network and outstrm_to_network -- and keeps every datagram
// that reaches it, plus the ip_rte_req_v4 ICI installed with it.
struct Caught {
    bool arrived = false;
    unsigned count = 0;          // how many datagrams reached the network layer
    std::uint64_t clashes = 0;   // the encap engine's ambiguous_transitions at the end of the run
    std::uint64_t total_bits = 0;
    std::uint64_t own_bits = 0;
    std::uint64_t payload_bits = 0;
    ip::Dgram d{};
    bool has_rte_req = false;
    std::int32_t rte_out_intf = 0;
};
Caught g_caught;

class NetworkLayer final : public Process {
public:
    static const FsmDef& table() {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_netlayer";
            d.initial = "init";
            d.states = {{"init", true, "init", "", ""}, {"run", false, "", "run", ""}};
            d.transitions = {{"init", "run", "default", "", "tr_0"}, {"run", "run", "", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    const FsmDef& fsm() const override { return table(); }
    void bind(Binder& b) override {
        b.exec("init", &NetworkLayer::init_enter);
        b.exec("run", &NetworkLayer::run_exit);
    }

private:
    void init_enter() {
        const ObjId module = kp::op_id_self().value_or(kInvalidObjId);
        const ObjId node = kp::op_id_parent(module).value_or(kInvalidObjId);
        auto h = oms::oms_pr_process_register(node, module, self(), "ip");
        if (h) {
            (void)oms::oms_pr_attr_set(*h, "protocol", AttrValue{std::string("ip")});
            (void)oms::oms_pr_attr_set(*h, "node objid", AttrValue{node});
            (void)oms::oms_pr_attr_set(*h, "module objid", AttrValue{module});
        }
    }
    void run_exit() {
        const int strm = kp::op_intrpt_strm().value_or(-1);
        if (strm < 0) return;
        auto got = kp::op_pk_get(strm);
        if (!got) return;
        packet::Packet& pk = *got;
        g_caught.arrived = true;
        ++g_caught.count;
        g_caught.total_bits = pk.size_bits();
        g_caught.own_bits = pk.own_size_bits();
        if (auto d = ip::dgram_get(pk)) g_caught.d = *d;
        // The payload the reference put in the datagram's `data` field, not in the payload slot:
        // `op_pk_nfd_set (ip_pkptr, "data", pkptr)` is what ENCAP does, and ip/ip_dgram_v4.pk.m
        // declares `data` as `packet, 0`.
        if (auto inner = kp::op_pk_nfd_access_pkt(pk, "data")) g_caught.payload_bits = inner->size_bits();
        if (const packet::Ici* ici = kp::op_intrpt_ici().value_or(nullptr)) {
            g_caught.has_rte_req = true;
            if (auto v = ici->get_int("out_intf_index"))
                g_caught.rte_out_intf = static_cast<std::int32_t>(*v);
        }
        (void)kp::op_pk_destroy(pk);
    }
};

// transport -> encap -> network layer, with streams both ways, as a reference node model wires
// them. `encap_model` names the process model the middle module runs, so the same network can be
// built over the ported model and over our own.
struct Built {
    ObjId transport = kInvalidObjId, encap = kInvalidObjId, net_layer = kInvalidObjId;
};
Built build(Network& net, const std::string& encap_model) {
    const ObjId node = *net.add_node("n");
    ModuleAttrs a;
    a.process_model = "test_transport";
    const ObjId tr = *net.add_module(node, "transport", ModuleKind::Processor, a);
    a.process_model = encap_model;
    const ObjId en = *net.add_module(node, "encap", ModuleKind::Processor, a);
    a.process_model = "test_netlayer";
    const ObjId nl = *net.add_module(node, "netlayer", ModuleKind::Processor, a);
    // encap's input stream 0 is from the transport and input stream 1 is from the network layer;
    // its output stream 0 goes up and output stream 1 goes down.
    (void)net.add_stream(tr, en, StreamAttrs{.src_index = 0, .dest_index = 0});
    (void)net.add_stream(en, tr, StreamAttrs{.src_index = 0, .dest_index = 0});
    (void)net.add_stream(nl, en, StreamAttrs{.src_index = 0, .dest_index = 1});
    (void)net.add_stream(en, nl, StreamAttrs{.src_index = 1, .dest_index = 0});
    return {tr, en, nl};
}

void register_common(Network& net) {
    ip::register_formats(net.formats());
    (void)net.models().add("test_transport", [] { return std::unique_ptr<Process>(std::make_unique<Transport>()); });
    (void)net.models().add("test_netlayer", [] { return std::unique_ptr<Process>(std::make_unique<NetworkLayer>()); });
}

// The ported model and ours answer to the SAME model name -- netlab::ip::kModelEncap is
// "ip_encap_v4", because that is what the reference's node models ask for -- so which one runs is
// decided by which is registered, never by the name. ProcessModelRegistry::add refuses a
// duplicate, so a network must register one or the other.
Caught run(bool use_ref, unsigned threads = 1, std::size_t partitions = 1) {
    g_caught = Caught{};
    Network net({.seed = 1,
                 .partitions = static_cast<std::uint32_t>(partitions),
                 .threads = threads});
    register_common(net);
    if (use_ref) {
        REQUIRE(refport::register_ref_models(net.models()).has_value());
    } else {
        REQUIRE(net.models().add<ip::IpEncap>(std::string(ip::kModelEncap)).has_value());
    }
    const Built b = build(net, std::string(ip::kModelEncap));
    (void)net.run_until(SimTime::from_seconds(1.0));
    // Finding K11: the engine counts a state whose conditions were true together, where the
    // reference halts. ip_encap_v4's WAIT and STRM_DEMUX each emit two conditions that are exact
    // complements, so the reference's own machine never clashes -- and ours, which left the second
    // of each pair empty (a TESTED always-true condition), clashed 51 404 + 714 times in K11's
    // measurement. Asserted for BOTH, because the ported model is the authority for the fix ours
    // just took.
    if (ProcessorModule* m = net.module(b.encap); m != nullptr) {
        if (const Process* p = m->process(m->root()); p != nullptr)
            g_caught.clashes = p->engine().ambiguous_transitions();
    }
    return g_caught;
}

}  // namespace

TEST_CASE("the table read out of ip_encap_v4.pr.c is the reference's own machine", "[refport][pr][ip]") {
    const FsmDef& d = *refport::ip_encap_v4_model().def;
    REQUIRE(d.model == "ip_encap_v4");
    REQUIRE(d.states.size() == 5);
    CHECK(d.states[0].name == "ENCAP");
    CHECK(d.states[1].name == "INIT");
    CHECK(d.states[2].name == "DECAP");
    CHECK(d.states[3].name == "WAIT");
    CHECK(d.states[4].name == "STRM_DEMUX");
    // ENCAP, DECAP and STRM_DEMUX are forced; INIT and WAIT block. _op_ip_encap_v4_init's
    // `*init_block_ptr` is state 1's enter block, and RefProcess checks that at construction.
    CHECK(d.initial == "INIT");
    CHECK(d.states[0].forced);
    CHECK_FALSE(d.states[1].forced);
    CHECK(d.states[2].forced);
    CHECK_FALSE(d.states[3].forced);
    CHECK(d.states[4].forced);
    // Seven transitions. WAIT and STRM_DEMUX each test FROM_TRANSPORT and FROM_NETWORK, in the
    // opposite order from each other -- which is in the file and is why the order matters here.
    REQUIRE(d.transitions.size() == 7);
    CHECK(d.transitions[3].from == "WAIT");
    CHECK(d.transitions[3].condition == "FROM_TRANSPORT");
    CHECK(d.transitions[4].condition == "FROM_NETWORK");
    CHECK(d.transitions[5].from == "STRM_DEMUX");
    CHECK(d.transitions[5].condition == "FROM_NETWORK");
    CHECK(d.transitions[6].condition == "FROM_TRANSPORT");
    // ip/ip_encap_v4.pr.m declares no statistics and five state variables.
    CHECK(d.statistics.empty());
    CHECK(d.state_vars.size() == 5);
    CHECK(d.intrpts.begsim);

    refport::RefProcess p{refport::ip_encap_v4_model()};
    REQUIRE(p.driver_errors().empty());
    REQUIRE(p.state_block() != nullptr);
    Binder b{&p};
    p.bind(b);
    auto engine = FsmEngine::compile(d, b);
    REQUIRE(engine.has_value());
}

TEST_CASE("_op_ip_encap_v4_svar hands out the state variables the generated file declares",
          "[refport][pr][ip]") {
    refport::RefProcess p{refport::ip_encap_v4_model()};
    REQUIRE(p.state_block() != nullptr);
    const char* const names[] = {"interface_table", "interface_table_size", "instrm_from_network",
                                 "outstrm_to_network", "gateway"};
    std::vector<void*> seen;
    for (const char* n : names) {
        void* v = p.svar(n);
        INFO(n);
        REQUIRE(v != nullptr);
        CHECK(v >= p.state_block());
        for (void* other : seen) CHECK(other != v);
        seen.push_back(v);
    }
    CHECK(p.svar("no_such_variable") == nullptr);
    CHECK(p.driver_errors().empty());
}

TEST_CASE("ip_encap_v4 is registered under the reference's own model name", "[refport][pr][ip]") {
    Network net({.seed = 1});
    REQUIRE(refport::register_ref_models(net.models()).has_value());
    // The reference's own name, which is also the name this product's hand-written IpEncap
    // answers to: a network gets one of the two, never both.
    CHECK(ip::kModelEncap == "ip_encap_v4");
    // The registry REFUSES a duplicate rather than replacing it, so a second call must fail --
    // which is also what says the first one published both models rather than discarding a status.
    CHECK_FALSE(refport::register_ref_models(net.models()).has_value());
    CHECK(net.models().find("ip_encap_v4") != nullptr);
    CHECK(net.models().find("sink") != nullptr);
}

TEST_CASE("the reference's ip_encap_v4 encapsulates a transport PDU", "[refport][pr][ip]") {
    const Caught c = run(true);
    REQUIRE(c.arrived);
    // Every field below is one ENCAP writes into the IpT_Dgram_Fields structure it creates, read
    // back out of the datagram the ported model sent.
    CHECK(c.d.protocol == ip::proto::udp);
    CHECK(c.d.src.value() == kSrc);
    CHECK(c.d.dest.value() == kDest);
    CHECK(c.d.ttl == kTtl);
    CHECK(c.d.tos == static_cast<std::uint32_t>(kTos));
    CHECK(c.d.connection_class == static_cast<std::uint32_t>(kConnClass));
    CHECK(c.d.ect);
    CHECK_FALSE(c.d.ce);
    CHECK_FALSE(c.d.frag);
    // `data_len = op_pk_total_size_get (pkptr) / 8`, in BYTES, and orig_len and frag_len are both
    // set from it. 800 bits of PDU is 100 bytes.
    CHECK(c.d.orig_len == kPduBits / 8);
    CHECK(c.d.frag_len == kPduBits / 8);
    // `original_size = IPC_DGRAM_HEADER_LEN_BITS + op_pk_total_size_get (ip_pkptr)`, read BEFORE
    // `op_pk_bulk_size_set` runs: at that moment the datagram is its 160-bit header and nothing
    // else, because `data` is declared `packet, 0` and is charged nothing. So 320, and the
    // payload is deliberately not in it -- the reference records the header twice over rather
    // than the datagram's eventual size. Ours records 160 + the payload (finding I10); the next
    // case pins the disagreement.
    CHECK(c.d.original_size == 2 * 160);
    // `op_pk_bulk_size_set (ip_pkptr, data_len * 8)` puts the payload's size on the datagram's
    // own size, on top of the 160-bit header: 960 bits on the wire for 100 bytes of PDU.
    CHECK(c.own_bits == 160 + kPduBits);
    CHECK(c.total_bits == 160 + kPduBits);
    CHECK(c.payload_bits == kPduBits);
    // out_intf_index was set and is not IPC_INTF_INDEX_INVALID, so ENCAP installs an
    // ip_rte_req_v4 ICI naming it rather than de-installing.
    CHECK(c.has_rte_req);
    CHECK(c.rte_out_intf == kOutIntf);
    CHECK(c.clashes == 0);
    // BOTH PDUs, and the second is the one the assertions above read. It matters that there are
    // two: a condition is bound to the driver by name, and ip_encap_v4 tests FROM_TRANSPORT then
    // FROM_NETWORK out of WAIT (:923-924) but FROM_NETWORK then FROM_TRANSPORT out of STRM_DEMUX
    // (:1058-1059), so a driver that fixes one ordinal per NAME has to be wrong in one of the two
    // states. It was: the first PDU goes through STRM_DEMUX and was right, the second leaves WAIT
    // with the ordinals swapped, took DECAP, and died in the reference's own
    // `op_pk_nfd_access (ip_pkptr, "fields", ...)`. One packet never leaves WAIT and never sees it.
    CHECK(c.count == 2);
}

TEST_CASE("the reference's ip_encap_v4 and ours build the same datagram", "[refport][pr][ip]") {
    const Caught ref = run(true);
    const Caught ours = run(false);
    REQUIRE(ref.arrived);
    REQUIRE(ours.arrived);
    // The header fields the two agree on, field for field.
    CHECK(ref.d.protocol == ours.d.protocol);
    CHECK(ref.d.src.value() == ours.d.src.value());
    CHECK(ref.d.dest.value() == ours.d.dest.value());
    CHECK(ref.d.ttl == ours.d.ttl);
    CHECK(ref.d.tos == ours.d.tos);
    CHECK(ref.d.connection_class == ours.d.connection_class);
    CHECK(ref.d.ect == ours.d.ect);
    CHECK(ref.d.ce == ours.d.ce);
    CHECK(ref.d.frag == ours.d.frag);
    CHECK(ref.d.orig_len == ours.d.orig_len);
    CHECK(ref.d.frag_len == ours.d.frag_len);
    CHECK(ref.rte_out_intf == ours.rte_out_intf);
    CHECK(ref.has_rte_req == ours.has_rte_req);
    // The whole datagram is the same size on the wire, which is the figure a link and every
    // statistic downstream of it sees.
    CHECK(ref.total_bits == ours.total_bits);
    // Two places they do NOT agree, both known and both OURS, not the reference's:
    //  * `original_size`. Ours adds the payload (sim/modules/ip/src/encap.cpp sets it from
    //    `own_bits + pdu->size_bits()`, finding I10); the reference reads the datagram's size
    //    BEFORE the bulk size is set, so it records the 160-bit header twice over and no payload.
    //  * where the payload lives. The reference sets the `data` field; ours encapsulates. Both
    //    are charged nothing and the datagram's total is the same either way.
    CHECK(ref.d.original_size == 2 * 160);
    CHECK(ours.d.original_size == 160 + kPduBits);
    CHECK(ref.payload_bits == kPduBits);
    CHECK(ours.payload_bits == 0);
    // Neither machine has a state whose transition conditions can be true together (finding K11).
    CHECK(ref.clashes == 0);
    CHECK(ours.clashes == 0);
}

TEST_CASE("the reference's ip_encap_v4 gives the same answer on every partitioning",
          "[refport][pr][ip][determinism]") {
    const Caught base = run(true);
    REQUIRE(base.arrived);
    for (std::size_t parts : {std::size_t{1}, std::size_t{2}}) {
        for (unsigned threads : {1u, 2u, 4u, 8u}) {
            INFO("partitions " << parts << " threads " << threads);
            const Caught c = run(true, threads, parts);
            REQUIRE(c.arrived);
            CHECK(c.total_bits == base.total_bits);
            CHECK(c.own_bits == base.own_bits);
            CHECK(c.payload_bits == base.payload_bits);
            CHECK(c.d.src.value() == base.d.src.value());
            CHECK(c.d.dest.value() == base.d.dest.value());
            CHECK(c.d.ttl == base.d.ttl);
            CHECK(c.d.protocol == base.d.protocol);
            CHECK(c.d.original_size == base.d.original_size);
            CHECK(c.rte_out_intf == base.rte_out_intf);
        }
    }
}

// ---- DECAP ----------------------------------------------------------------------------------
// The state the header above said could not run. It runs now: both of its structure crossings are
// materialised rather than stored (sim/modules/refport/src/struct_fields.hpp), so DECAP's own C
// reads the reference's IpT_Dgram_Fields and IpT_Rte_Ind_Ici_Fields through the shim and this
// product keeps carrying named fields and a 64-bit handle underneath.
//
// Both of DECAP's ICI branches are covered: the fixture's transport stand-in registers as "icmp"
// for the ip_encap_ind_v4 branch and as "udp" for inet_encap_ind, which udp's module declares.
namespace {

constexpr std::uint32_t kDecapPdu = 2048;
constexpr std::uint32_t kDecapSrc = 0x0A000005u;
constexpr std::uint32_t kDecapDst = 0x0A00000Au;
constexpr std::uint32_t kDecapIntf = 0x0A0000FEu;
constexpr int kDecapMajorPort = 3;
constexpr int kDecapMinorPort = 7;
constexpr int kDecapTos = 5;
constexpr int kDecapTtl = 22;
constexpr int kDecapMtu = 1472;

// Which higher-layer protocol the transport stand-in registers as, and therefore which of DECAP's
// two ICI branches runs: a label ip_higher_layer_proto_id_find reports inet_address_supported FALSE
// for takes the ip_encap_ind_v4 branch (:834), one it reports TRUE for takes inet_encap_ind (:792).
struct DecapProto {
    const char* label;
    std::int32_t number;
    bool inet;
};
constexpr DecapProto kDecapV4{"icmp", ip::proto::icmp, false};
constexpr DecapProto kDecapInet{"udp", ip::proto::udp, true};
DecapProto g_decap_proto = kDecapV4;
// true: the datagram carries the indication OUR IP hands up (ip/src/forwarding.cpp,
// deliver_to_higher_layer), an ip_encap_ind_v4 ICI with the values in it, not the reference's
// ip_rte_ind_v4 with a structure attribute. Finding T21.
bool g_decap_ours = false;

struct Delivered {
    bool arrived = false;
    unsigned count = 0;
    std::uint64_t bits = 0;
    bool has_ici = false;
    std::int64_t src_addr = -1, dest_addr = -1, intf_recvd = -1;
    std::int64_t major_port = -1, minor_port = -1, tos = -1;
    std::string src_text, dest_text, intf_text;
    std::string fmt;
    std::uint64_t clashes = 0;
};
Delivered g_delivered;

// Registers as "icmp" so that DECAP's interface-table lookup finds an output stream for the
// datagram's protocol number, and catches what comes up.
class DecapTransport final : public Process {
public:
    static const FsmDef& table() {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "decap_transport";
            d.initial = "init";
            d.states = {{"init", true, "init", "", ""}, {"run", false, "", "run", ""}};
            d.transitions = {{"init", "run", "default", "", "tr_0"}, {"run", "run", "", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    const FsmDef& fsm() const override { return table(); }
    void bind(Binder& b) override {
        b.exec("init", &DecapTransport::init_enter);
        b.exec("run", &DecapTransport::run_exit);
    }

private:
    void init_enter() {
        const ObjId module = kp::op_id_self().value_or(kInvalidObjId);
        const ObjId node = kp::op_id_parent(module).value_or(kInvalidObjId);
        auto h = oms::oms_pr_process_register(node, module, self(), g_decap_proto.label);
        if (h) {
            (void)oms::oms_pr_attr_set(*h, "protocol", AttrValue{std::string(g_decap_proto.label)});
            (void)oms::oms_pr_attr_set(*h, "node objid", AttrValue{node});
            (void)oms::oms_pr_attr_set(*h, "module objid", AttrValue{module});
        }
    }
    void run_exit() {
        const int strm = kp::op_intrpt_strm().value_or(-1);
        if (strm < 0) return;
        auto got = kp::op_pk_get(strm);
        if (!got) return;
        g_delivered.arrived = true;
        ++g_delivered.count;
        g_delivered.bits = got->size_bits();
        if (const packet::Ici* ici = kp::op_intrpt_ici().value_or(nullptr)) {
            g_delivered.has_ici = true;
            const auto rd = [ici](const char* a) { return ici->get_int(a).value_or(-1); };
            // The two ICIs name the three addresses alike but declare them differently:
            // ip_encap_ind_v4 as integers and inet_encap_ind as canonical TEXT, which is `udp`'s
            // declaration and the one that owns the name. So both are read, and whichever the
            // branch wrote is the one that is set.
            g_delivered.src_addr = rd("src_addr");
            g_delivered.dest_addr = rd("dest_addr");
            g_delivered.intf_recvd = rd("interface_received");
            const auto rs = [ici](const char* a) { return ici->get_string(a).value_or(std::string{}); };
            g_delivered.src_text = rs("src_addr");
            g_delivered.dest_text = rs("dest_addr");
            g_delivered.intf_text = rs("interface_received");
            g_delivered.fmt = kp::op_ici_format(*ici).value_or("");
            g_delivered.major_port = rd("major_port_received");
            g_delivered.minor_port = rd("minor_port_received");
            g_delivered.tos = rd("Type of Service");
        }
        (void)kp::op_pk_destroy(*got);
    }
};

// Builds one IPv4 datagram with the reference's own structure and sends it UP into encap, with the
// ip_rte_ind_v4 ICI the reference's IP layer attaches to a received datagram.
class DecapNetworkLayer final : public Process {
public:
    static const FsmDef& table() {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "decap_netlayer";
            d.initial = "init";
            d.states = {{"init", true, "init", "", ""}, {"run", false, "", "run", ""}};
            d.transitions = {{"init", "run", "default", "", "tr_0"}, {"run", "run", "", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    const FsmDef& fsm() const override { return table(); }
    void bind(Binder& b) override {
        b.exec("init", &DecapNetworkLayer::init_enter);
        b.exec("run", &DecapNetworkLayer::run_exit);
    }

private:
    void init_enter() {
        const ObjId module = kp::op_id_self().value_or(kInvalidObjId);
        const ObjId node = kp::op_id_parent(module).value_or(kInvalidObjId);
        auto h = oms::oms_pr_process_register(node, module, self(), "ip");
        if (h) {
            (void)oms::oms_pr_attr_set(*h, "protocol", AttrValue{std::string("ip")});
            (void)oms::oms_pr_attr_set(*h, "node objid", AttrValue{node});
            (void)oms::oms_pr_attr_set(*h, "module objid", AttrValue{module});
        }
        // After STRM_DEMUX has run, so that encap's interface table knows "icmp".
        (void)kp::op_intrpt_schedule_self(SimTime::from_seconds(0.1), 0);
    }
    void run_exit() {
        if (kp::op_intrpt_type().value_or(IntrptType::Self) != IntrptType::Self) return;
        if (sent_) return;
        sent_ = true;
        auto pk = kp::op_pk_create_fmt(ip::encap_support::kDgramFormat);
        if (!pk) return;
        auto payload = kp::op_pk_create(kDecapPdu);
        if (!payload) return;
        ip::Dgram d;
        d.orig_len = kDecapPdu / 8;
        d.frag_len = kDecapPdu / 8;
        d.ident = 11;
        d.ttl = kDecapTtl;
        d.src = netaddr::Ipv4Address{kDecapSrc};
        d.dest = netaddr::Ipv4Address{kDecapDst};
        d.protocol = g_decap_proto.number;
        d.tos = kDecapTos;
        d.original_size = kDecapPdu;
        REQUIRE(ip::dgram_set(*pk, d));
        REQUIRE(kp::op_pk_nfd_set_pkt(*pk, "data", std::move(*payload)).has_value());

        if (g_decap_ours) {
            auto ours = kp::op_ici_create(ip::fmt_name::encap_ind_v4);
            REQUIRE(ours.has_value());
            REQUIRE(kp::op_ici_attr_set_int64(*ours, "src_addr", static_cast<std::int64_t>(kDecapSrc)).has_value());
            REQUIRE(kp::op_ici_attr_set_int64(*ours, "dest_addr", static_cast<std::int64_t>(kDecapDst)).has_value());
            REQUIRE(kp::op_ici_attr_set_int32(*ours, "Type of Service", static_cast<std::int32_t>(kDecapTos)).has_value());
            REQUIRE(kp::op_ici_attr_set_int64(*ours, "interface_received", static_cast<std::int64_t>(kDecapIntf)).has_value());
            REQUIRE(kp::op_ici_attr_set_int32(*ours, "major_port_received", kDecapMajorPort).has_value());
            REQUIRE(kp::op_ici_attr_set_int32(*ours, "minor_port_received", kDecapMinorPort).has_value());
            REQUIRE(kp::op_ici_attr_set_int32(*ours, "incoming_intf_index", 0).has_value());
            REQUIRE(kp::op_ici_attr_set_int32(*ours, "iface_mtu", kDecapMtu).has_value());
            REQUIRE(kp::op_ici_attr_set_dbl(*ours, "iface_load", 0.25).has_value());
            REQUIRE(kp::op_ici_attr_set_dbl(*ours, "iface_speed", 1e7).has_value());
            REQUIRE(kp::op_ici_attr_set_dbl(*ours, "iface_reliability", 0.99).has_value());
            REQUIRE(kp::op_pk_ici_set(*pk, std::move(*ours)).has_value());
            (void)kp::op_pk_send(std::move(*pk), 0);
            return;
        }
        auto ind = kp::op_ici_create(ip::fmt_name::rte_ind_v4);
        REQUIRE(ind.has_value());
        ::IpT_Rte_Ind_Ici_Fields* f = ::ip_rte_ind_ici_fdstruct_create();
        REQUIRE(f != nullptr);
        f->interface_received = ::inet_address_from_ipv4_address_create(kDecapIntf);
        f->major_port_received = kDecapMajorPort;
        f->minor_port_received = kDecapMinorPort;
        f->intf_recvd_index = 0;
        f->mtu = kDecapMtu;
        f->iface_load = 0.25;
        f->iface_speed = 1e7;
        f->iface_reliability = 0.99;
        // What the shim's op_ici_attr_set does for a structure attribute; the test cannot reach the
        // shim's ::Ici* handle, so it calls the same entry point the shim calls.
        REQUIRE(refport::store_ici_struct(*ind, "rte_info_fields", f));
        ::ip_rte_ind_ici_fdstruct_destroy(f);
        // DECAP reads it with op_pk_ici_get (ip_encap_v4.pr.c:755), so it travels WITH the
        // datagram, not as the stream interrupt's ICI.
        REQUIRE(kp::op_pk_ici_set(*pk, std::move(*ind)).has_value());
        (void)kp::op_pk_send(std::move(*pk), 0);
    }

    bool sent_ = false;
};

Delivered run_decap(unsigned threads = 1, std::size_t partitions = 1,
                    DecapProto proto = kDecapV4, bool ours = false) {
    g_delivered = Delivered{};
    g_decap_proto = proto;
    g_decap_ours = ours;
    Network net({.seed = 1,
                 .partitions = static_cast<std::uint32_t>(partitions),
                 .threads = threads});
    ip::register_formats(net.formats());
    // inet_encap_ind is udp's format, not ip's (ref_ip_support.cpp says why), so DECAP's other
    // branch cannot create its ICI unless the module that owns it has registered it.
    REQUIRE(udp::formats::register_all(net.formats()).has_value());
    (void)net.models().add("decap_transport",
                           [] { return std::unique_ptr<Process>(std::make_unique<DecapTransport>()); });
    (void)net.models().add("decap_netlayer",
                           [] { return std::unique_ptr<Process>(std::make_unique<DecapNetworkLayer>()); });
    REQUIRE(refport::register_ref_models(net.models()).has_value());
    const ObjId node = *net.add_node("n");
    ModuleAttrs a;
    a.process_model = "decap_transport";
    const ObjId tr = *net.add_module(node, "transport", ModuleKind::Processor, a);
    a.process_model = std::string(ip::kModelEncap);
    const ObjId en = *net.add_module(node, "encap", ModuleKind::Processor, a);
    a.process_model = "decap_netlayer";
    const ObjId nl = *net.add_module(node, "netlayer", ModuleKind::Processor, a);
    (void)net.add_stream(tr, en, StreamAttrs{.src_index = 0, .dest_index = 0});
    (void)net.add_stream(en, tr, StreamAttrs{.src_index = 0, .dest_index = 0});
    (void)net.add_stream(nl, en, StreamAttrs{.src_index = 0, .dest_index = 1});
    (void)net.add_stream(en, nl, StreamAttrs{.src_index = 1, .dest_index = 0});
    (void)net.run_until(SimTime::from_seconds(1.0));
    if (ProcessorModule* m = net.module(en); m != nullptr) {
        if (const Process* p = m->process(m->root()); p != nullptr)
            g_delivered.clashes = p->engine().ambiguous_transitions();
    }
    return g_delivered;
}

}  // namespace

TEST_CASE("the reference's ip_encap_v4 decapsulates a datagram from the network layer",
          "[refport][pr][ip]") {
    const Delivered got = run_decap();
    REQUIRE(got.arrived);
    CHECK(got.count == 1);
    // DECAP forwards the `data` field -- the transport PDU -- and nothing of the IP header.
    CHECK(got.bits == kDecapPdu);
    // ip_encap_ind_v4, filled from the datagram's own fields and from the ip_rte_ind_v4 ICI's
    // structure attribute. src_addr and dest_addr come from the materialised IpT_Dgram_Fields,
    // interface_received and the two ports from the materialised IpT_Rte_Ind_Ici_Fields.
    REQUIRE(got.has_ici);
    CHECK(got.src_addr == static_cast<std::int64_t>(kDecapSrc));
    CHECK(got.dest_addr == static_cast<std::int64_t>(kDecapDst));
    CHECK(got.intf_recvd == static_cast<std::int64_t>(kDecapIntf));
    CHECK(got.major_port == kDecapMajorPort);
    CHECK(got.minor_port == kDecapMinorPort);
    CHECK(got.tos == kDecapTos);
    CHECK(got.clashes == 0);
}

TEST_CASE("the reference's ip_encap_v4 decapsulates a datagram our IP hands up (finding T21)",
          "[refport][pr][ip]") {
    // Our IP delivers with an ip_encap_ind_v4 ICI carrying the values (deviation 20.27), and the
    // reference's DECAP asks it for `rte_info_fields`: until the seam materialised the struct from
    // those values, the get failed and DECAP dereferenced a null pointer.
    const Delivered ref = run_decap();
    const Delivered got = run_decap(1, 1, kDecapV4, true);
    REQUIRE(got.arrived);
    CHECK(got.count == 1);
    CHECK(got.bits == kDecapPdu);
    REQUIRE(got.has_ici);
    CHECK(got.src_addr == ref.src_addr);
    CHECK(got.dest_addr == ref.dest_addr);
    CHECK(got.intf_recvd == static_cast<std::int64_t>(kDecapIntf));
    CHECK(got.major_port == kDecapMajorPort);
    CHECK(got.minor_port == kDecapMinorPort);
    CHECK(got.tos == ref.tos);
}

TEST_CASE("ip_encap_v4's DECAP gives the same answer on every partitioning",
          "[refport][pr][ip][determinism]") {
    const Delivered base = run_decap();
    REQUIRE(base.arrived);
    for (std::size_t parts : {std::size_t{1}, std::size_t{2}}) {
        for (unsigned threads : {1u, 2u, 4u, 8u}) {
            INFO("partitions " << parts << " threads " << threads);
            const Delivered c = run_decap(threads, parts);
            REQUIRE(c.arrived);
            CHECK(c.count == base.count);
            CHECK(c.bits == base.bits);
            CHECK(c.src_addr == base.src_addr);
            CHECK(c.dest_addr == base.dest_addr);
            CHECK(c.intf_recvd == base.intf_recvd);
            CHECK(c.major_port == base.major_port);
            CHECK(c.minor_port == base.minor_port);
            CHECK(c.tos == base.tos);
        }
    }
}

TEST_CASE("the reference's ip_encap_v4 hands an inet_encap_ind ICI to a protocol that supports it",
          "[refport][pr][ip]") {
    // DECAP's other branch, :792-830, and the last uncovered path in this model. It runs only for a
    // protocol registered through the Inet_ form of the reference's own registration macro, which
    // for the reference's own models is "tcp", "udp", "ospf" and "isis" and nothing else; this
    // product declares the format it needs as of 2026-12-21 (ip/formats.cpp).
    const Delivered got = run_decap(1, 1, kDecapInet);
    REQUIRE(got.arrived);
    CHECK(got.count == 1);
    CHECK(got.bits == kDecapPdu);
    REQUIRE(got.has_ici);
    CHECK(got.fmt == "inet_encap_ind");
    // Written through op_ici_attr_set with an InetT_Address*, which reaches the seam's
    // materialiser, which prints it with the reference's OWN inet_address_ptr_print. The text is
    // the assertion: it is what the reference would have written had it printed the address
    // itself, and it is not what the v4 branch would have put there.
    CHECK(got.src_text == "10.0.0.5");
    CHECK(got.dest_text == "10.0.0.10");
    CHECK(got.intf_text == "10.0.0.254");
    CHECK(got.src_addr == -1);  // the integer attribute of the OTHER ICI is not declared here
    CHECK(got.major_port == kDecapMajorPort);
    CHECK(got.minor_port == kDecapMinorPort);
    CHECK(got.tos == kDecapTos);
    CHECK(got.clashes == 0);
}

TEST_CASE("ip_encap_v4's inet_encap_ind branch gives the same answer on every partitioning",
          "[refport][pr][ip][determinism]") {
    const Delivered base = run_decap(1, 1, kDecapInet);
    REQUIRE(base.arrived);
    for (std::size_t parts : {std::size_t{1}, std::size_t{2}}) {
        for (unsigned threads : {1u, 2u, 4u, 8u}) {
            INFO("partitions " << parts << " threads " << threads);
            const Delivered c = run_decap(threads, parts, kDecapInet);
            REQUIRE(c.arrived);
            CHECK(c.fmt == base.fmt);
            CHECK(c.src_text == base.src_text);
            CHECK(c.dest_text == base.dest_text);
            CHECK(c.intf_text == base.intf_text);
            CHECK(c.major_port == base.major_port);
            CHECK(c.minor_port == base.minor_port);
            CHECK(c.tos == base.tos);
        }
    }
}
