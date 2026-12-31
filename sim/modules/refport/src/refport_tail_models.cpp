// refport_tail_models.cpp -- the netlab table for each reference process model that is the only
// model one or two devices of the library name and lacked (sim/docs/node-models.md, "The tail").
//
// PROVENANCE: ours, but READ OFF the reference, exactly as refport_models.cpp is: every state,
// forced flag, transition and evaluation order was extracted from the generated file's FSM_*
// macros by sim/tools/opnet/pr_fsm_table.py, and every attribute default and interrupt setting
// from the matching .pr.m. Each ref/src file is what the reference's own op_mko wrote from a
// .pr.m the installation ships without a .pr.c; its header names the manifest row.
//
// They are in a file of their own, and not in refport_models.cpp, because several branches add
// models there at once and a second file does not collide with them.

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <variant>

#include "ref_shared_state.hpp"
#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"
#include "ref_prm_defaults.hpp"
#include "ref_tail_models.hpp"
#include "refport_failrec.hpp"

extern "C" {
// The entry points ref/src/test_flow_parameters.pr.c defines.
void test_flow_parameters(void);
::VosT_Poolmem_Class_Desc* _op_test_flow_parameters_init(int* init_block_ptr);
void* _op_test_flow_parameters_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_test_flow_parameters_terminate(void);
void _op_test_flow_parameters_diag(void);
void _op_test_flow_parameters_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/no_attributes.pr.c defines.
void no_attributes(void);
::VosT_Poolmem_Class_Desc* _op_no_attributes_init(int* init_block_ptr);
void* _op_no_attributes_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_no_attributes_terminate(void);
void _op_no_attributes_diag(void);
void _op_no_attributes_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/at_attribute_definer.pr.c defines.
void at_attribute_definer(void);
::VosT_Poolmem_Class_Desc* _op_at_attribute_definer_init(int* init_block_ptr);
void* _op_at_attribute_definer_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_at_attribute_definer_terminate(void);
void _op_at_attribute_definer_diag(void);
void _op_at_attribute_definer_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/dist_source.pr.c defines.
void dist_source(void);
::VosT_Poolmem_Class_Desc* _op_dist_source_init(int* init_block_ptr);
void* _op_dist_source_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_dist_source_terminate(void);
void _op_dist_source_diag(void);
void _op_dist_source_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/jam_pulse_proc.pr.c defines.
void jam_pulse_proc(void);
::VosT_Poolmem_Class_Desc* _op_jam_pulse_proc_init(int* init_block_ptr);
void* _op_jam_pulse_proc_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_jam_pulse_proc_terminate(void);
void _op_jam_pulse_proc_diag(void);
void _op_jam_pulse_proc_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/simple_jammer_source.pr.c defines.
void simple_jammer_source(void);
::VosT_Poolmem_Class_Desc* _op_simple_jammer_source_init(int* init_block_ptr);
void* _op_simple_jammer_source_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_simple_jammer_source_terminate(void);
void _op_simple_jammer_source_diag(void);
void _op_simple_jammer_source_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/oms_packet_discarder.pr.c defines.
void oms_packet_discarder(void);
::VosT_Poolmem_Class_Desc* _op_oms_packet_discarder_init(int* init_block_ptr);
void* _op_oms_packet_discarder_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_oms_packet_discarder_terminate(void);
void _op_oms_packet_discarder_diag(void);
void _op_oms_packet_discarder_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/pnni_overload_proc.pr.c defines.
void pnni_overload_proc(void);
::VosT_Poolmem_Class_Desc* _op_pnni_overload_proc_init(int* init_block_ptr);
void* _op_pnni_overload_proc_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_pnni_overload_proc_terminate(void);
void _op_pnni_overload_proc_diag(void);
void _op_pnni_overload_proc_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/oms_bgutil_attr_definer.pr.c defines.
void oms_bgutil_attr_definer(void);
::VosT_Poolmem_Class_Desc* _op_oms_bgutil_attr_definer_init(int* init_block_ptr);
void* _op_oms_bgutil_attr_definer_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_oms_bgutil_attr_definer_terminate(void);
void _op_oms_bgutil_attr_definer_diag(void);
void _op_oms_bgutil_attr_definer_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/oms_buffer_pool_demo.pr.c defines.
void oms_buffer_pool_demo(void);
::VosT_Poolmem_Class_Desc* _op_oms_buffer_pool_demo_init(int* init_block_ptr);
void* _op_oms_buffer_pool_demo_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_oms_buffer_pool_demo_terminate(void);
void _op_oms_buffer_pool_demo_diag(void);
void _op_oms_buffer_pool_demo_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/serial_hub.pr.c defines.
void serial_hub(void);
::VosT_Poolmem_Class_Desc* _op_serial_hub_init(int* init_block_ptr);
void* _op_serial_hub_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_serial_hub_terminate(void);
void _op_serial_hub_diag(void);
void _op_serial_hub_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/tcp_traffic_analyzer.pr.c defines.
void tcp_traffic_analyzer(void);
::VosT_Poolmem_Class_Desc* _op_tcp_traffic_analyzer_init(int* init_block_ptr);
void* _op_tcp_traffic_analyzer_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_tcp_traffic_analyzer_terminate(void);
void _op_tcp_traffic_analyzer_diag(void);
void _op_tcp_traffic_analyzer_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/manet_rte_mgr.pr.c defines.
void manet_rte_mgr(void);
::VosT_Poolmem_Class_Desc* _op_manet_rte_mgr_init(int* init_block_ptr);
void* _op_manet_rte_mgr_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_manet_rte_mgr_terminate(void);
void _op_manet_rte_mgr_diag(void);
void _op_manet_rte_mgr_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/llm_mac.pr.c defines.
void llm_mac(void);
::VosT_Poolmem_Class_Desc* _op_llm_mac_init(int* init_block_ptr);
void* _op_llm_mac_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_llm_mac_terminate(void);
void _op_llm_mac_diag(void);
void _op_llm_mac_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/umts_gtp.pr.c and ref/src/umts_sgsn.pr.c define.
void umts_gtp(void);
::VosT_Poolmem_Class_Desc* _op_umts_gtp_init(int* init_block_ptr);
void* _op_umts_gtp_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_umts_gtp_terminate(void);
void _op_umts_gtp_diag(void);
void _op_umts_gtp_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
void umts_sgsn(void);
::VosT_Poolmem_Class_Desc* _op_umts_sgsn_init(int* init_block_ptr);
void* _op_umts_sgsn_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_umts_sgsn_terminate(void);
void _op_umts_sgsn_diag(void);
void _op_umts_sgsn_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/oms_failrec.pr.c defines.
void oms_failrec(void);
::VosT_Poolmem_Class_Desc* _op_oms_failrec_init(int* init_block_ptr);
void* _op_oms_failrec_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_oms_failrec_terminate(void);
void _op_oms_failrec_diag(void);
void _op_oms_failrec_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/starburst_end_sim_info.pr.c defines.
void starburst_end_sim_info(void);
::VosT_Poolmem_Class_Desc* _op_starburst_end_sim_info_init(int* init_block_ptr);
void* _op_starburst_end_sim_info_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_starburst_end_sim_info_terminate(void);
void _op_starburst_end_sim_info_diag(void);
void _op_starburst_end_sim_info_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/smart_mac_config.pr.c defines.
void smart_mac_config(void);
::VosT_Poolmem_Class_Desc* _op_smart_mac_config_init(int* init_block_ptr);
void* _op_smart_mac_config_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_smart_mac_config_terminate(void);
void _op_smart_mac_config_diag(void);
void _op_smart_mac_config_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/docsis_attribute_definer.pr.c defines.
void docsis_attribute_definer(void);
::VosT_Poolmem_Class_Desc* _op_docsis_attribute_definer_init(int* init_block_ptr);
void* _op_docsis_attribute_definer_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_docsis_attribute_definer_terminate(void);
void _op_docsis_attribute_definer_diag(void);
void _op_docsis_attribute_definer_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
}  // extern "C"

namespace netlab::refport {
namespace {

using process::AttrValue;
using process::FsmDef;

// The audit's mark, as in refport_models.cpp: a model with no row in the generated list does not
// compile, so a model cannot be added here without ref_state_audit.py having seen it.
void from_prm(FsmDef& d, std::size_t k) {
    d.intrpts.begsim = prm::begsim_at(k);
    d.intrpts.endsim = prm::endsim_at(k);
    d.attributes = prm::attr_defs_at(k);
}

consteval bool keeps_network_wide_state(std::string_view model) {
#define NETLAB_REF_MODEL_STATE(name, objects) \
    if (model == name) return (objects) > 0;
#include "ref_network_wide_models.inc"
#undef NETLAB_REF_MODEL_STATE
    throw "this model has no row in ref_network_wide_models.inc: run ref_state_audit.py --write";
}

// utilities/oms/oms_bgutil_attr_definer: the one process of `oms_bgutil_attrib_definer_adv`, a
// configuration object. Its one state `parse`, unforced and with no transition
// (ref/src/oms_bgutil_attr_definer.pr.c:509-512, FSM_TRANSIT_MISSING), reads the background
// traffic configuration -- four compound attributes, two distribution strings and a toggle -- and
// leaves one OmsT_Bgutil_Traf_Config_Info in the network-wide attribute database under
// "Bgutil Traffic Config" (:280), for the background-utilization code of other models.
const FsmDef& oms_bgutil_attr_definer_table() {
    static const FsmDef def = [] {
        // Read from ref/src/oms_bgutil_attr_definer.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "oms_bgutil_attr_definer";
        d.initial = "parse";
        d.states = {
            {"parse", false, "e0", "x0", ""},
        };
        d.transitions = {
        };
        d.state_vars = {"Objid my_objid"};
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("oms_bgutil_attr_definer"));
        d.doc = "The reference's own oms_bgutil_attr_definer, generated from utilities/oms/oms_bgutil_attr_definer.pr.m "
                "by the reference's op_mko: publishes the background traffic configuration.";
        return d;
    }();
    return def;
}

// utilities/oms/oms_buffer_pool_demo: the one model of its own device `oms_buffer_pool_demo`,
// whose three simple_source modules feed it on streams 0-2. `init` (forced) reads the criteria
// and the processing rate and schedules its own destruction if `Destruction Time` is positive;
// on the way to `wait` it creates an oms buffer pool of `Buffer Size` and one buffer per input
// stream, each allowed half the pool (:122-235). In `wait` a packet is enqueued in its stream's
// buffer -- small ones (<= `Packet Priority Size`) ahead of big ones, over `Maximum Allowed Packet
// Size` refused (:243-283) -- and a buffer that is idle starts serving it at once: the head is
// dequeued and destroyed, and the buffer is busy for size / `Byte Processing Rate` (:337-361).
// TERMINATE takes it to `end`, which deletes the pool and loops on itself.
// `max_packet_size` is an OpT_Packet_Size (64 bits) filled by op_ima_obj_attr_get from an integer
// attribute, which writes 32: the upper half is what the state block held, zero here because
// Vos_Alloc_Object returns it zeroed (refport_fsm.cpp).
const FsmDef& oms_buffer_pool_demo_table() {
    static const FsmDef def = [] {
        // Read from ref/src/oms_buffer_pool_demo.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "oms_buffer_pool_demo";
        d.initial = "init";
        d.states = {
            {"init", true, "e0", "", ""},
            {"wait", false, "e1", "x1", ""},
            {"end", false, "e2", "x2", ""},
        };
        d.transitions = {
            {"init", "wait", "default", "", "tr_1"},
            {"wait", "wait", "INCOMING_PACKET", "", "tr_2"},
            {"wait", "wait", "TIMER_EXPIRED", "", "tr_4"},
            {"wait", "end", "TERMINATE", "", "tr_7"},
            {"end", "end", "default", "", "tr_11"},
        };
        d.state_vars = {"OmsT_Buffer_Pool_Handle buffer_pool", "ObdT_Criteria criteria_info", "int processing_rate",
                        "int intrpt_type", "Objid proc_id", "int intrpt_code"};
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("oms_buffer_pool_demo"));
        d.doc = "The reference's own oms_buffer_pool_demo, generated from utilities/oms/oms_buffer_pool_demo.pr.m "
                "by the reference's op_mko: a shared oms buffer pool serving one buffer per input stream.";
        return d;
    }();
    return def;
}

// docsis/docsis_attribute_definer: the one process of the DOCSIS_Attribute_Config device, an
// attribute definer. Its one state, `parse`, reads the six profile tables -- PHS, upstream
// physical, MAP, physical-media overhead, modulation and downstream channel -- and inserts each
// row, and a default entry per table, into the network-wide oms_data_def database for the DOCSIS
// stations to read (ref/src/docsis_attribute_definer.pr.c:1288-1338). A modulation profile holds
// pointers to the overhead profiles it names, looked up in that database, with
// "Default_PMD_Ohd" for a name it does not hold (:998-1062). The stations are not ported.
const FsmDef& docsis_attribute_definer_table() {
    static const FsmDef def = [] {
        // Read from ref/src/docsis_attribute_definer.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "docsis_attribute_definer";
        d.initial = "parse";
        d.states = {
            {"parse", false, "e0", "x0", ""},
        };
        d.transitions = {
        };
        d.state_vars = {"Objid my_objid"};
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("docsis_attribute_definer"));
        d.doc = "The reference's own docsis_attribute_definer, generated from docsis/docsis_attribute_definer.pr.m "
                "by the reference's op_mko: the DOCSIS profile tables, published in oms_data_def.";
        return d;
    }();
    return def;
}

// wireless/smac/smart_mac_config: the one process of the smac_config device, the network's
// SMART MAC contention domain. Its `init` reads the contention table and the hidden-node
// parameters, registers itself in the process registry with the address of its domain
// (ref/src/smart_mac_config.pr.c:195-206), and waits one self interrupt for the SMART MAC modules
// to register; leaving `init`, it discovers them, fixed and mobile, sorts each set by MAC address
// with smac_list_elem_add_comp (ref/src/smart_mac_support.ex.c) and numbers them, fixed first
// (:399-461), and ends the run if there are none (:378-379). `idle` does nothing. The smart_mac
// process that reads the domain is not ported.
const FsmDef& smart_mac_config_table() {
    static const FsmDef def = [] {
        // Read from ref/src/smart_mac_config.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "smart_mac_config";
        d.initial = "init";
        d.states = {
            {"init", false, "e0", "x0", ""},
            {"idle", false, "e1", "x1", ""},
        };
        d.transitions = {
            {"init", "idle", "default", "", "tr_6"},
            {"idle", "idle", "default", "", "tr_5"},
        };
        d.state_vars = {"SmacT_Contention_Domain_Info cont_domain"};
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("smart_mac_config"));
        d.doc = "The reference's own smart_mac_config, generated from wireless/smac/smart_mac_config.pr.m by the "
                "reference's op_mko: the SMART MAC contention domain of the network.";
        return d;
    }();
    return def;
}

// ip/serial_hub: the one process of the four serial switches (serial_switch, serial16_switch,
// serial32_switch, serial64_switch), an IP-aware hub. It waits four zero-time interrupts for the
// IP of every node linked to it to initialise (`init_wait`), then reads each linked router's
// interface addresses -- through ip_support_module_data_get, which here is a view of OUR IP's
// interface table (src/ref_ip_support.cpp says what it fills and where it differs) -- into a
// table from next-hop address to output streams, and in `pkt_fwd` sends each IP datagram to the
// stream(s) its next-hop address names, destroying it when none does
// (ref/src/serial_hub.pr.c:146-234, :236-334).
const FsmDef& serial_hub_table() {
    static const FsmDef def = [] {
        // Read from ref/src/serial_hub.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "serial_hub";
        d.initial = "init_wait";
        d.states = {
            {"init_start", false, "e0", "x0", ""},
            {"init_wait", false, "e1", "x1", ""},
            {"pkt_fwd", false, "e2", "x2", ""},
        };
        d.transitions = {
            {"init_start", "pkt_fwd", "default", "", "tr_28"},
            {"init_wait", "init_start", "c1_0", "", "tr_113"},  // IP_INIT_COMPLETE
            {"init_wait", "init_wait", "c1_1", "", "tr_115"},  // INIT_WAIT
            {"pkt_fwd", "pkt_fwd", "default", "", "tr_15"},
        };
        d.state_vars = {"int ip_init_intrpt_count", "PrgT_String_Hash_Table* local_htable_ptr"};
        d.temp_vars = {"Evhandle evh", "int intrpt_type", "int intrpt_code", "int intrpt_strm",
                       "Packet* pkt_ptr"};
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("serial_hub"));
        d.doc = "The reference's own serial_hub, generated from ip/serial_hub.pr.m by the reference's op_mko: "
                "forwards each IP datagram to the linked node whose interface address is its next hop.";
        return d;
    }();
    return def;
}

// utilities/oms/oms_failrec: the one process of the `Failure Recovery` utility node. One unforced
// state `init`, entered once at the start of the run (`begsim intrpt` on), with no transition
// out (FSM_TRANSIT_MISSING). If `Failure/Recovery Modeling` is enabled it hands both of its
// configuration compounds to the reference's own oms_failrec_info_record_init and, for a file
// name other than NOT_USED, the file to oms_failrec_info_record_init_from_file
// (ref/src/oms_failrec.pr.c:109-167), which schedule a call for each row's time and write the
// named node's or link's `condition` when it comes. With no rows, its default, nothing is
// scheduled. The same schedules are read before the run into the failure timeline
// (src/refport_failrec.cpp), so each write it makes agrees with the timeline and is accepted; any
// other is refused by name (src/opnet_c_shim.cpp, condition_write_agrees). The animation probe it
// asks for is the no-animation kernel's OPC_ANIM_ANVID_NONE, so the custom-animation branch
// (oms_failrec_support.ex.c:504-508) is never taken.
const FsmDef& oms_failrec_table() {
    static const FsmDef def = [] {
        // Read from ref/src/oms_failrec.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "oms_failrec";
        d.initial = "init";
        d.states = {
            {"init", false, "e0", "x0", ""},
        };
        d.transitions = {
        };
        d.temp_vars = {"Objid my_objid", "Boolean failrec_modeling", "Objid node_objid", "Objid subnet_objid",
                       "Objid node_failrec_comp_attr_objid", "Objid link_failrec_comp_attr_objid",
                       "char link_failrec_file_str[128]"};
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("oms_failrec"));
        d.doc = "The reference's own oms_failrec, generated from utilities/oms/oms_failrec.pr.m by the "
                "reference's op_mko: reads the node and link failure/recovery schedules and fails or "
                "recovers each named object at its time.";
        return d;
    }();
    return def;
}

// example_networks/parallel_simulations/starburst_end_sim_info: the one process of its own
// device, a measuring object. `endsim intrpt` is on and `begsim intrpt` off, so its one state
// `init` is first entered at the end of the run, where it reads the elapsed time and the executed
// events and prints `BENCHMARK <title> <elapsed> <events> <events per second>` to standard output
// (ref/src/starburst_end_sim_info.pr.c:104-121). Elapsed time is the fixed 0.0 here, which its
// own code guards ("unlikely but better safe": the rate is then 0); the executed events are the
// kernel's, and with more than one partition the read is refused by name
// (kp::op_sim_info_get_dbl says why).
const FsmDef& starburst_end_sim_info_table() {
    static const FsmDef def = [] {
        // Read from ref/src/starburst_end_sim_info.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "starburst_end_sim_info";
        d.initial = "init";
        d.states = {
            {"init", false, "e0", "x0", ""},
        };
        d.transitions = {
        };
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("starburst_end_sim_info"));
        d.doc = "The reference's own starburst_end_sim_info, generated from "
                "example_networks/parallel_simulations/starburst_end_sim_info.pr.m by the reference's op_mko: prints "
                "a benchmark line at the end of the run.";
        return d;
    }();
    return def;
}

// base/test_flow_parameters: the one process of the `test_flow_parameters` node, and a model with
// nothing in it -- one unforced state `st_1`, no executives, NO transition
// (ref/src/test_flow_parameters.pr.c:109-120, FSM_TRANSIT_MISSING), no state variables. Its
// `begsim intrpt` is off and the node has no stream, so in the device it is never entered.
const FsmDef& test_flow_parameters_table() {
    static const FsmDef def = [] {
        // Read from ref/src/test_flow_parameters.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "test_flow_parameters";
        d.initial = "st_1";
        d.states = {
            {"st_1", false, "e0", "x0", ""},
        };
        d.transitions = {
        };
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("test_flow_parameters"));
        d.doc = "The reference's own test_flow_parameters, generated from base/test_flow_parameters.pr.m by "
                "the reference's op_mko: one state with no way out, never entered.";
        return d;
    }();
    return def;
}

// utilities/import/vnes/no_attributes: the one process of `lightweight_node`. Its only state ENDS
// THE SIMULATION from its enter executives (ref/src/no_attributes.pr.c:112-114): "This network
// contains special nodes that do not support discrete event simulations." `begsim intrpt` is on,
// so a network holding one such node ends at time zero. That is what the model is for.
const FsmDef& no_attributes_table() {
    static const FsmDef def = [] {
        // Read from ref/src/no_attributes.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "no_attributes";
        d.initial = "start";
        d.states = {
            {"start", false, "e0", "x0", ""},
        };
        d.transitions = {
        };
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("no_attributes"));
        d.doc = "The reference's own no_attributes, generated from utilities/import/vnes/no_attributes.pr.m by "
                "the reference's op_mko: it ends the simulation at the start of the run.";
        return d;
    }();
    return def;
}

// atv/at_attribute_definer: the one process of `Reachability_Info_Config`. One state, entered
// once: it reads its own `Reachability Info Export` and, if the read succeeds, registers under
// the name "Reachability Analysis" and publishes the value as the number `RA Export Status`
// (ref/src/at_attribute_definer.pr.c:127-136). No transition; nothing else is read. The .pr.m
// declares fourteen more attributes for the reference's reachability-analysis views -- none is
// read by this model or, by `grep`, by any source of the library -- and they are not declared here.
const FsmDef& at_attribute_definer_table() {
    static const FsmDef def = [] {
        // Read from ref/src/at_attribute_definer.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "at_attribute_definer";
        d.initial = "Init";
        d.states = {
            {"Init", false, "e0", "x0", ""},
        };
        d.transitions = {
        };
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("at_attribute_definer"));
        d.doc = "The reference's own at_attribute_definer, generated from atv/at_attribute_definer.pr.m by the "
                "reference's op_mko: publishes `RA Export Status` in the process registry.";
        return d;
    }();
    return def;
}

// base/dist_source: the one process of the `Dist Outcome Visualizer` node. One state, entered
// once: for every row of `Distribution Specification` it loads the row's distribution, registers
// "Distribution.Distribution Outcomes" with the row's index, and writes `Number of
// Samples/Distribution` outcomes to it, all at the time of the begsim interrupt
// (ref/src/dist_source.pr.c:118-185 and :225-254). No transition.
const FsmDef& dist_source_table() {
    static const FsmDef def = [] {
        // Read from ref/src/dist_source.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "dist_source";
        d.initial = "init";
        d.states = {
            {"init", false, "e0", "x0", ""},
        };
        d.transitions = {
        };
        d.state_vars = {"char pid_string [64]", "Boolean debug_mode", "int sample_count", "int dist_count", "Dist_Source_Params* dist_source_params", "int dist_outcome_type"};
        d.temp_vars = {"int i_th_sample", "int i_th_dist", "double dist_outcome"};
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("dist_source"));
        // The .pr.m declares the statistic with a dimension of 100 (the int32 after its name).
        d.statistics = {{"Distribution", "Distribution Outcomes", process::StatScope::Local, 100, ""}};
        d.doc = "The reference's own dist_source, generated from base/dist_source.pr.m by the reference's "
                "op_mko: writes the outcomes of each configured distribution to a statistic.";
        return d;
    }();
    return def;
}

// jammers/jam_pulse_proc: the one process of `jam_pulsed_adv`. INIT (forced) reads `pulse on
// time` and `pulse off time`, schedules the end of the first silence and sizes a packet for a
// 1 Mbit/s channel (ref/src/jam_pulse_proc.pr.c:165-183); TX_ON sends one unformatted packet of
// that size, marked with the jammer encapsulation flag (:212-221), and waits for the
// transmitter's statistic interrupt; TX_OFF schedules the next pulse a silence later (:246).
// No state has a default: each waits for exactly one kind of interrupt (FSM_TRANSIT_ONLY at
// :199, :235, :260 and :287), and any other is the reference's "no true transition".
const FsmDef& jam_pulse_proc_table() {
    static const FsmDef def = [] {
        // Read from ref/src/jam_pulse_proc.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "jam_pulse_proc";
        d.initial = "INIT";
        d.states = {
            {"INIT", true, "e0", "", ""},
            {"TX_ON", false, "e1", "x1", ""},
            {"TX_OFF", false, "e2", "x2", ""},
            {"wait for first pulse", false, "e3", "x3", ""},
        };
        d.transitions = {
            {"INIT", "wait for first pulse", "BEGSIM", "", "tr_21"},
            {"TX_ON", "TX_OFF", "END_TX", "", " "},
            {"TX_OFF", "TX_ON", "START_TX", "", " "},
            {"wait for first pulse", "TX_ON", "START_TX", "", "tr_23"},
        };
        d.state_vars = {"double pulse_dur", "double silence_dur", "int pk_len"};
        d.temp_vars = {"Packet* pkptr", "Evhandle evh"};
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("jam_pulse_proc"));
        d.doc = "The reference's own jam_pulse_proc, generated from jammers/jam_pulse_proc.pr.m by the "
                "reference's op_mko: a pulsed jammer's packet source.";
        return d;
    }();
    return def;
}

// jammers/simple_jammer_source: the one process of `jam_sb_adv`, the single-band jammer. It is
// simple_source with the jammer flag: `init` reads four attributes, loads the two distributions
// and schedules a self interrupt at `Start Time` (SSC_START) and, unless `Stop Time` is the
// "Infinity" of -1.0, another at the stop (ref/src/simple_jammer_source.pr.c:227-268);
// `generate` draws the next interarrival and schedules it (:314-323); each START or
// PACKET_GENERATE transition runs ss_packet_generate (:121-156), which sends one unformatted
// packet of ceil(size outcome) bits on stream 0 with OMSC_JAMMER_ENCAP_FLAG_INDEX set and writes
// the four "Generator" statistics; `stop` cancels the pending packet and has no way out.
const FsmDef& simple_jammer_source_table() {
    static const FsmDef def = [] {
        // Read from ref/src/simple_jammer_source.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "simple_jammer_source";
        d.initial = "init";
        d.states = {
            {"init", false, "e0", "x0", ""},
            {"generate", false, "e1", "x1", ""},
            {"stop", false, "e2", "x2", ""},
        };
        d.transitions = {
            {"init", "generate", "START", "", "tr_0"},
            {"init", "stop", "DISABLED", "", "tr_1"},
            {"generate", "stop", "STOP", "", "tr_2"},
            {"generate", "generate", "PACKET_GENERATE", "", "tr_3"},
        };
        d.state_vars = {"Objid own_id", "double start_time", "double stop_time", "OmsT_Dist_Handle interarrival_dist_ptr", "OmsT_Dist_Handle pksize_dist_ptr", "Evhandle next_pk_evh", "double next_intarr_time", "Stathandle bits_sent_hndl", "Stathandle packets_sent_hndl", "Stathandle packet_size_hndl", "Stathandle interarrivals_hndl"};
        d.temp_vars = {"char interarrival_str [128]", "char size_str [128]", "int intrpt_code"};
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("simple_jammer_source"));
        d.doc = "The reference's own simple_jammer_source, generated from jammers/simple_jammer_source.pr.m by "
                "the reference's op_mko: a single-band jammer's packet source.";
        return d;
    }();
    return def;
}

// utilities/oms/oms_packet_discarder: the one process of the `Packet Discarder` node, which sits
// between two point-to-point links and passes every packet from one to the other -- stream 0 to
// stream 1 and stream 1 to stream 0 (ref/src/oms_packet_discarder.pr.c:488-496) -- except the
// ones a row of `Packet Discard Configuration` tells it to destroy (:522-535). INIT (forced)
// also sets the data rate of every connected transmitter channel to infinity (:139-150), so the
// node adds no transmission delay of its own. A window is one row: self interrupts at its two
// ends raise and lower the flag WAIT's two conditions read (:346-349, :449, :454), and the next
// row is scheduled only when a window closes (:457), which is why the rows are sorted first.
const FsmDef& oms_packet_discarder_table() {
    static const FsmDef def = [] {
        // Read from ref/src/oms_packet_discarder.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "oms_packet_discarder";
        d.initial = "INIT";
        d.states = {
            {"INIT", true, "e0", "", ""},
            {"WAIT", false, "e1", "x1", ""},
            {"IDLE", true, "e2", "", ""},
            {"DROP", true, "e3", "", ""},
        };
        d.transitions = {
            {"INIT", "WAIT", "default", "", "tr_0"},
            {"WAIT", "DROP", "PKT_DROP", "", "tr_2"},
            {"WAIT", "IDLE", "NO_PKT_DROP", "", "tr_4"},
            {"WAIT", "WAIT", "default", "", "tr_10"},
            {"IDLE", "WAIT", "default", "", "tr_5"},
            {"DROP", "WAIT", "default", "", "tr_3"},
        };
        d.state_vars = {"List* pkt_discard_list_ptr", "Boolean pkt_discard_modeling", "int num_pkts_to_discard"};
        d.temp_vars = {"Objid my_objid", "Objid packet_discard_comp_attr_objid", "Packet* pkptr", "int intrpt_type = OPC_INT_UNDEF", "int intrpt_strm = OPC_INT_UNDEF", "int intrpt_code = OPC_INT_UNDEF", "char debug_string [128]"};
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("oms_packet_discarder"));
        d.doc = "The reference's own oms_packet_discarder, generated from utilities/oms/oms_packet_discarder.pr.m "
                "by the reference's op_mko: forwards between two streams and destroys the packets it is told to.";
        return d;
    }();
    return def;
}

// pnni/pnni_overload_proc: the one process of `PNNI Overload`, a configuration object. Its initial
// state `wait` schedules a self interrupt at the current time and goes on it to `Init`
// (ref/src/pnni_overload_proc.pr.c:464-480), which reads the simulation attribute `ATM Dynamic
// Routing Protocol` and, only if that is PNNI, every row of `PNNI Overload Config`: for each row
// naming one node, with both times given and no overlap with an earlier row for that node, it
// finds the node's process registered under protocol "pnni" and schedules remote interrupts 20
// (start) and 21 (stop, unless "End of Simulation") at that process's module (:93-158, :161-200,
// :424-440).
// `Init` has no transition. Finding K87 is two uninitialised reads on its paths.
const FsmDef& pnni_overload_proc_table() {
    static const FsmDef def = [] {
        // Read from ref/src/pnni_overload_proc.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "pnni_overload_proc";
        d.initial = "wait";
        d.states = {
            {"Init", false, "e0", "x0", ""},
            {"wait", false, "e1", "x1", ""},
        };
        d.transitions = {
            {"wait", "Init", "default", "", "tr_0"},
        };
        d.temp_vars = {"int rte_protocol"};
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("pnni_overload_proc"));
        d.doc = "The reference's own pnni_overload_proc, generated from pnni/pnni_overload_proc.pr.m by the "
                "reference's op_mko: schedules each configured node's PNNI overload start and stop.";
        return d;
    }();
    return def;
}

// manet/manet_rte_mgr: the module above UDP in the fourteen library devices that can run a MANET
// routing protocol. `init` registers the process under protocol "manet_rte_mgr" with its module
// id (ref/src/manet_rte_mgr.pr.c:74-104) and goes to `wait_for_ip`, where it stays until IP sends
// it a remote interrupt of code 0. The reference's IP sends that only on a node with OLSR enabled
// on an interface and no routing-table import (ip/ip_dispatch.pr.c:4436-4446, :10569-10624); with
// the default `AD-HOC Routing Protocol` of None it never does, and the process does nothing more
// for the whole run. On the notification it reads the node's MANET protocol from IP's module data
// and creates, invokes and registers for failure and recovery the one child it knows, `olsr_rte`
// (:106-150); any other protocol ends the simulation ("Invalid MANET routing protocol specified").
// In `wait` it hands each packet from UDP to the child, destroys it when there is no child, and
// destroys the child on a process interrupt of code -10 (:152-185, :309-338).
//
// What this product does with it:
//  - `olsr_rte` is not ported. op_pro_create of it is refused by name by the process registry.
//  - OUR IP does not read `manet_mgr.AD-HOC Routing Protocol` and never sends the notification,
//    so the child is not reached from a device's configuration at all today, and the reference-
//    layout view of IP's module data (src/ref_ip_rte_view.c) leaves `manet_info_ptr` OPC_NIL:
//    a remote interrupt of code 0 sent by anything else dereferences it at :122, exactly as it
//    would in the reference on a node where IP has not enabled MANET.
//  - A stream interrupt in `wait_for_ip` matches neither condition and is the engine's
//    no-transition error, as it is the reference's (:369-372).
const FsmDef& manet_rte_mgr_table() {
    static const FsmDef def = [] {
        // Read from ref/src/manet_rte_mgr.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "manet_rte_mgr";
        d.initial = "init";
        d.states = {
            {"init", true, "e0", "", ""},
            {"wait", false, "e1", "x1", ""},
            {"wait_for_ip", false, "e2", "x2", ""},
        };
        d.transitions = {
            {"init", "wait_for_ip", "default", "", "tr_2"},
            {"wait", "wait", "default", "", "tr_12"},
            {"wait_for_ip", "wait", "c2_0", "", "tr_6"},  // IP_NOTIFICATION
            {"wait_for_ip", "wait_for_ip", "c2_1", "", "tr_3"},  // FAILURE_RECOVERY
        };
        d.state_vars = {"Prohandle child_prohandle", "int child_pro_id"};
        d.temp_vars = {"int intrpt_type = -99", "int intrpt_code = -99"};
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("manet_rte_mgr"));
        d.doc = "The reference's own manet_rte_mgr, generated from manet/manet_rte_mgr.pr.m by the "
                "reference's op_mko: waits for IP's notification that OLSR is enabled, then runs "
                "olsr_rte as its child and hands it every packet from UDP.";
        return d;
    }();
    return def;
}

// llm/llm_mac: the one MAC of the nine LAN devices of the library (eth10T64_lan_adv,
// eth10T64_shared_lan_adv, eth_shared_lan_adv, eth_switched_lan_adv, fddi_shared_lan_adv,
// fddi_switched_lan_adv, llm_lan_adv, tr_shared_lan_adv, tr_switched_lan_adv). A whole LAN is one
// node: `number_of_workstations` internal members behind the node's IP and ARP, and an external
// member at the far end of each linked port. `init` (begsim) reads the attributes, builds the LAN's
// state and registers the process under protocol "mac", node_type "lan_mac" (:915-947), and waits
// one zero-time self interrupt; its exit assigns the MAC address. `reg` waits one more, so that
// every address of the network is final, then publishes the address, finds the node's ARP and
// every linked member (:5373-5486). In `idle` a stream interrupt is a frame -- from ARP (an
// internal member) or from a port -- and a self interrupt the end of a service.
//
// What this product does with it:
//  - The shared LAN in "Load Based" mode (the default `eth_lan_performance`) keeps the previous
//    statistics bin in two FUNCTION statics shared by every LAN of the run; finding K131. The
//    audit therefore marks the model network-wide, and the FSM refuses it in more than one
//    partition (src/refport_fsm.cpp).
//  - The library's nine devices carry no attribute settings for the module, so every one of them
//    runs with the .pr.m's defaults below: 10BaseT, switched, ten workstations -- the FDDI and
//    token-ring devices included; finding K133.
//  - An `idle` interrupt that is neither a stream nor a self interrupt matches neither condition
//    and is the engine's no-transition error, as it is the reference's (:5175-5176).
const FsmDef& llm_mac_table() {
    static const FsmDef def = [] {
        // Read from ref/src/llm_mac.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "llm_mac";
        d.initial = "init";
        d.states = {
            {"pkt_arrival", true, "e0", "", ""},
            {"idle", false, "e1", "x1", ""},
            {"svc_start", true, "e2", "", ""},
            {"svc_compl", true, "e3", "", ""},
            {"init", false, "e4", "x4", ""},
            {"reg", false, "e5", "x5", ""},
        };
        d.transitions = {
            {"pkt_arrival", "svc_start", "c0_0", "", "tr_3"},  // SVC_START
            {"pkt_arrival", "idle", "default", "", "tr_61"},
            {"idle", "svc_compl", "c1_0", "", "tr_6"},  // SVC_COMPLETION
            {"idle", "pkt_arrival", "c1_1", "", "tr_59"},  // ARRIVAL
            {"svc_start", "idle", "default", "", "tr_7"},
            {"svc_compl", "svc_start", "c3_0", "", "tr_8"},  // !QUEUE_EMPTY
            {"svc_compl", "idle", "default", "", "tr_9"},
            {"init", "reg", "default", "", "tr_78"},
            {"reg", "idle", "default", "", "tr_79"},
        };
        // The model's 88 state variables are the struct at ref/src/llm_mac.pr.c:126-243 and are
        // not restated here.
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("llm_mac"));
        d.doc = "The reference's own llm_mac, generated from llm/llm_mac.pr.m by the reference's op_mko: "
                "a whole LAN as one node, its workstations behind the node's IP and its linked "
                "members on its ports, shared or switched.";
        return d;
    }();
    return def;
}

// umts/umts_gtp: the GTP tunnelling process of the UMTS core network -- the `gtp` module of the
// three library GGSNs (umts_ggsn_slip8_adv, umts_ggsn_ethernet2_slip8_adv,
// umts_ggsn_atm8_ethernet8_slip8_adv), of the three SGSN gateways beside umts_sgsn
// (umts_sgsn_ethernet9_atm_slip_adv, umts_sgsn_ethernet_atm9_slip_adv,
// umts_sgsn_ethernet_atm_slip9_adv) and of the two RNCs. `UMTS node type` (SGSN, GGSN, RNC) says
// which. `init1` (begsim) initialises its state and registers the process, then waits one
// zero-time self interrupt. `init_before_ip1` checks that exactly one UDP process is connected
// and asks it for a receive port (ref/src/umts_gtp.pr.c, umts_gtp_udp_initial_setup), and on
// leaving it an SGSN's or an RNC's GTP finds its node's higher layer
// (umts_gtp_higher_layer_info_get, :4160-4167); two more such states wait for IP. `init2` finds
// the higher layer again and reads the node's loopback address
// (ip_loopback_address_from_node_id), ending the run if it is invalid (:3392-3428); `init3`
// sets up the RNC-SGSN tunnels on an RNC or SGSN and the SGSN-GGSN tunnels on an SGSN or GGSN
// (:3473-3497). In `idle` a packet goes up, down or into a tunnel.
//
// What this product does with it:
//  - It reaches network-wide state (the HLR database, the UMTS UE tables, the logical channels;
//    src/ref_network_wide_models.inc): the FSM refuses it in more than one partition (finding K50).
//  - A nil process handle, where an SGSN or RNC finds no higher layer (:446-449), is refused by
//    name (finding K179).
const FsmDef& umts_gtp_table() {
    static const FsmDef def = [] {
        // Read from ref/src/umts_gtp.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "umts_gtp";
        d.initial = "init1";
        d.states = {
            {"idle", false, "e0", "x0", ""},
            {"init1", false, "e1", "x1", ""},
            {"init2", false, "e2", "x2", ""},
            {"init3", false, "e3", "x3", ""},
            {"tunnel search", true, "e4", "", ""},
            {"decap", true, "e5", "", ""},
            {"to high", true, "e6", "", ""},
            {"tunnel mgmt", true, "e7", "", ""},
            {"gtp encap", true, "e8", "", ""},
            {"to udp", true, "e9", "", ""},
            {"to ip", true, "e10", "", ""},
            {"init_before_ip1", false, "e11", "x11", ""},
            {"init_before_ip2", false, "e12", "x12", ""},
            {"init_before_ip3", false, "e13", "x13", ""},
        };
        d.transitions = {
            {"idle", "tunnel search", "c0_0", "", "tr_78"},  // FWD_PKT
            {"idle", "to udp", "c0_1", "", "tr_75"},  // SEND_TO_UDP
            {"idle", "tunnel mgmt", "c0_2", "", "tr_79"},  // TIMER_EXPIRED || REM_MSG
            {"idle", "decap", "c0_3", "", "tr_68"},  // PROCESS_PKT
            {"idle", "idle", "default", "", "tr_140"},
            {"init1", "init_before_ip1", "c1_0", "", "tr_21"},  // SELF_NOTIF
            {"init1", "init1", "default", "", "tr_26"},
            {"init2", "init3", "default", "", "tr_31"},
            {"init3", "idle", "default", "", "tr_32"},
            {"tunnel search", "gtp encap", "c4_0", "", "tr_74"},  // TUNNEL_FOUND
            {"tunnel search", "tunnel mgmt", "c4_1", "", "tr_118"},  // START_TUNNEL
            {"tunnel search", "idle", "c4_2", "", "tr_129"},  // TUNNEL_ERROR
            {"decap", "tunnel mgmt", "c5_0", "", "tr_73"},  // RCVD_GTP_MSG
            {"decap", "to high", "c5_1", "", "tr_71"},  // TO_HIGH_LAYER
            {"decap", "to ip", "c5_2", "", "tr_72"},  // TO_IP
            {"decap", "idle", "c5_3", "", "tr_141"},  // !TUNNEL_FOUND
            {"to high", "idle", "default", "", "tr_77"},
            {"tunnel mgmt", "gtp encap", "c7_0", "", "tr_76"},  // SEND_GTP_MSG
            {"tunnel mgmt", "idle", "default", "", "tr_80"},
            {"gtp encap", "to udp", "default", "", "tr_82"},
            {"to udp", "idle", "default", "", "tr_81"},
            {"to ip", "idle", "default", "", "tr_83"},
            {"init_before_ip1", "init_before_ip2", "c11_0", "", "tr_22"},  // SELF_NOTIF
            {"init_before_ip1", "init_before_ip1", "default", "", "tr_27"},
            {"init_before_ip2", "init_before_ip3", "c12_0", "", "tr_23"},  // SELF_NOTIF
            {"init_before_ip2", "init_before_ip2", "default", "", "tr_28"},
            {"init_before_ip3", "init2", "c13_0", "", "tr_24"},  // SELF_NOTIF
            {"init_before_ip3", "init_before_ip3", "default", "", "tr_29"},
        };
        // The model's state variables are the struct in ref/src/umts_gtp.pr.c and are not restated.
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("umts_gtp"));
        d.doc = "The reference's own umts_gtp, generated from umts/umts_gtp.pr.m by the reference's op_mko: "
                "GTP tunnelling between an SGSN, a GGSN and an RNC, over UDP.";
        return d;
    }();
    return def;
}

// umts/umts_sgsn: the SGSN's mobility and session management -- the `sgsn` module of the SGSN
// devices (umts_sgsn_adv and the three SGSN gateways), each of which also holds a umts_gtp.
// `INIT` (begsim) initialises and registers the process under umts_protocol "cn" and waits one
// zero-time self interrupt; on leaving it, the SGSN counts the network's UEs, checks once for the
// network that the CN IDs are unique, and finds its node's IP (ref/src/umts_sgsn.pr.c,
// :2099-2270). Three `init_before_ip` states wait for IP, and `INIT2` reads the node's loopback
// address, finds the node's one GTP and reads the GGSNs' ToS-to-QoS maps (:4575-4592). `WAIT`
// takes the UE's attach, PDP, RAB, service and detach messages and the timers.
//
// What this product does with it:
//  - It reaches network-wide state (src/ref_network_wide_models.inc): the FSM refuses it in more
//    than one partition (finding K50).
const FsmDef& umts_sgsn_table() {
    static const FsmDef def = [] {
        // Read from ref/src/umts_sgsn.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "umts_sgsn";
        d.initial = "INIT";
        d.states = {
            {"INIT", false, "e0", "x0", ""},
            {"WAIT", false, "e1", "x1", ""},
            {"ATTACH", true, "e2", "", ""},
            {"PDP ACTIVATE", true, "e3", "", ""},
            {"RAB SETUP", true, "e4", "", ""},
            {"SERVICE REQ", true, "e5", "", ""},
            {"PAGING", true, "e6", "", ""},
            {"PDP MODIFY", true, "e7", "", ""},
            {"DETACH", true, "e8", "", ""},
            {"INIT2", false, "e9", "x9", ""},
            {"init_before_ip1", false, "e10", "x10", ""},
            {"init_before_ip2", false, "e11", "x11", ""},
            {"init_before_ip3", false, "e12", "x12", ""},
        };
        d.transitions = {
            {"INIT", "init_before_ip1", "default", "", "tr_168"},
            {"WAIT", "ATTACH", "c1_0", "", "tr_97"},  // ATTACH
            {"WAIT", "PDP ACTIVATE", "c1_1", "", "tr_106"},  // PDP_REQ || T3385_EXP || GTP_RES
            {"WAIT", "DETACH", "c1_2", "", "tr_122"},  // DETACH
            {"WAIT", "RAB SETUP", "c1_3", "", "tr_132"},  // RAB_RESP || RAB_REL || TRAB_ASSGT_EXP
            {"WAIT", "PDP MODIFY", "c1_4", "", "tr_134"},  // RAB_MODIFY || PDP_MODIFY || T3386_EXP
            {"WAIT", "SERVICE REQ", "c1_5", "", "tr_138"},  // SERVICE
            {"WAIT", "PAGING", "c1_6", "", "tr_146"},  // PKT_ARVL
            {"WAIT", "WAIT", "default", "", "tr_148"},
            {"ATTACH", "WAIT", "default", "", "tr_98"},
            {"PDP ACTIVATE", "RAB SETUP", "c3_0", "", "tr_108"},  // (CONN_M && PDP_REQ) || (GTP_READY)
            {"PDP ACTIVATE", "WAIT", "default", "", "tr_107"},
            {"RAB SETUP", "PDP ACTIVATE", "c4_0", "", "tr_109"},  // !PDP_C && RAB_RESP
            {"RAB SETUP", "WAIT", "default", "", "tr_133"},
            {"SERVICE REQ", "WAIT", "c5_0", "", "tr_154"},  // RAB
            {"SERVICE REQ", "PDP ACTIVATE", "c5_1", "", "tr_156"},  // CONN_M && !PDP_C && !RAB
            {"SERVICE REQ", "RAB SETUP", "c5_2", "", "tr_158"},  // CONN_M && PDP_C && !RAB
            {"PAGING", "WAIT", "default", "", "tr_147"},
            {"PDP MODIFY", "RAB SETUP", "c7_0", "", "tr_165"},  // PDP_MODIFY
            {"PDP MODIFY", "WAIT", "default", "", "tr_116"},
            {"DETACH", "WAIT", "default", "", "tr_123"},
            {"INIT2", "WAIT", "default", "", "tr_96"},
            {"init_before_ip1", "init_before_ip2", "default", "", "tr_164"},
            {"init_before_ip2", "init_before_ip3", "default", "", "tr_166"},
            {"init_before_ip3", "INIT2", "default", "", "tr_167"},
        };
        // The model's state variables are the struct in ref/src/umts_sgsn.pr.c and are not restated.
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("umts_sgsn"));
        d.doc = "The reference's own umts_sgsn, generated from umts/umts_sgsn.pr.m by the reference's op_mko: "
                "the SGSN's attach, PDP context and RAB management for the UEs of its routing area.";
        return d;
    }();
    return def;
}

#define NETLAB_REF_MODEL(ident, name)                                                           \
    const RefModel ident{#name,           &name##_table(),        &name,            &_op_##name##_init, \
                         &_op_##name##_alloc, &_op_##name##_terminate, &_op_##name##_diag, &_op_##name##_svar, \
                         keeps_network_wide_state(#name)}
NETLAB_REF_MODEL(kTestFlowParameters, test_flow_parameters);
NETLAB_REF_MODEL(kNoAttributes, no_attributes);
NETLAB_REF_MODEL(kAtAttributeDefiner, at_attribute_definer);
NETLAB_REF_MODEL(kDistSource, dist_source);
NETLAB_REF_MODEL(kJamPulseProc, jam_pulse_proc);
NETLAB_REF_MODEL(kSimpleJammerSource, simple_jammer_source);
NETLAB_REF_MODEL(kOmsPacketDiscarder, oms_packet_discarder);
NETLAB_REF_MODEL(kPnniOverloadProc, pnni_overload_proc);
NETLAB_REF_MODEL(kOmsBgutilAttrDefiner, oms_bgutil_attr_definer);
NETLAB_REF_MODEL(kOmsBufferPoolDemo, oms_buffer_pool_demo);
NETLAB_REF_MODEL(kStarburstEndSimInfo, starburst_end_sim_info);
NETLAB_REF_MODEL(kSmartMacConfig, smart_mac_config);
NETLAB_REF_MODEL(kDocsisAttributeDefiner, docsis_attribute_definer);
NETLAB_REF_MODEL(kSerialHub, serial_hub);
NETLAB_REF_MODEL(kOmsFailrec, oms_failrec);
NETLAB_REF_MODEL(kManetRteMgr, manet_rte_mgr);
NETLAB_REF_MODEL(kLlmMac, llm_mac);
NETLAB_REF_MODEL(kUmtsGtp, umts_gtp);
NETLAB_REF_MODEL(kUmtsSgsn, umts_sgsn);
#undef NETLAB_REF_MODEL

// A model's compound attributes, with the default rows its .pr.m declares, on a module that does
// not already carry them (ref_prm_defaults.inc): dist_source's `Distribution Specification` is
// one row of the row's own defaults, `Distribution Parameters` "uniform (10, 100)" and
// `Restriction on Outcome Values` 0 ("Only Positive Outcomes"); oms_packet_discarder's and
// pnni_overload_proc's are the symbol "None", no rows.
template <std::size_t K>
process::KpStatus declare_from_prm(process::Network& net, process::ObjId module) {
    return prm::declare_compounds_at(net, module, K);
}

}  // namespace

process::KpStatus register_tail_models(process::ProcessModelRegistry& reg) {
    // The cross-model half of finding K50 (src/ref_shared_state.cpp); idempotent.
    if (auto r = shared_state_register(reg); !r) return r;
    process::KpStatus first_failure{};
    for (const RefModel* m : {&kTestFlowParameters, &kNoAttributes, &kAtAttributeDefiner, &kDistSource,
                              &kJamPulseProc, &kSimpleJammerSource, &kOmsPacketDiscarder, &kPnniOverloadProc,
                              &kOmsBgutilAttrDefiner, &kOmsBufferPoolDemo, &kStarburstEndSimInfo,
                              &kSmartMacConfig, &kDocsisAttributeDefiner, &kSerialHub, &kOmsFailrec,
                              &kManetRteMgr, &kLlmMac, &kUmtsGtp, &kUmtsSgsn}) {
        auto r = reg.add(m->name, [m] { return std::unique_ptr<process::Process>(std::make_unique<RefProcess>(*m)); });
        if (!r && first_failure) first_failure = r;
        if (m->network_wide_state) reg.confine_to_one_partition(m->name);  // finding K50
    }
    struct Declarer {
        const char* model;
        process::KpStatus (*fn)(process::Network&, process::ObjId);
    };
    static constexpr Declarer kDeclarers[] = {
        {"at_attribute_definer", &declare_from_prm<prm::index_of("at_attribute_definer")>},
        {"dist_source", &declare_from_prm<prm::index_of("dist_source")>},
        {"oms_packet_discarder", &declare_from_prm<prm::index_of("oms_packet_discarder")>},
        {"pnni_overload_proc", &declare_from_prm<prm::index_of("pnni_overload_proc")>},
        {"oms_bgutil_attr_definer", &declare_from_prm<prm::index_of("oms_bgutil_attr_definer")>},
        {"smart_mac_config", &declare_from_prm<prm::index_of("smart_mac_config")>},
        {"docsis_attribute_definer", &declare_from_prm<prm::index_of("docsis_attribute_definer")>},
        {"manet_rte_mgr", &declare_from_prm<prm::index_of("manet_rte_mgr")>},
        {"llm_mac", &declare_from_prm<prm::index_of("llm_mac")>},
        {"umts_gtp", &declare_from_prm<prm::index_of("umts_gtp")>},
        {"umts_sgsn", &declare_from_prm<prm::index_of("umts_sgsn")>},
        // Both of oms_failrec's configuration compounds, empty when not given. The reference always
        // resolves a compound attribute to an object, so oms_failrec.pr.c:148-152 read them into
        // temporaries it never initialises (:114-115); without the compound the get failed, the
        // uninitialised value went to oms_failrec_info_record_init, and if it happened to name a
        // live object (it named the module itself, objid 2, in one ASLR layout) that object's
        // children were read as rows: a row with no Name, an empty decomposition at
        // oms_tan.ex.c:413 that :417-421 return without freeing, and a run that depended on the
        // stack. Found as a LeakSanitizer report once in about ten runs, 2026-12-28.
        {"oms_failrec", &declare_from_prm<prm::index_of("oms_failrec")>},
    };
    for (const Declarer& dc : kDeclarers)
        if (auto r = reg.add_declarer(dc.model, dc.fn); !r && first_failure) first_failure = r;
    // oms_failrec's schedules, read before the run into the failure timeline (src/refport_failrec.cpp).
    if (auto r = failrec_register(reg); !r && first_failure) first_failure = r;
    return first_failure;
}

}  // namespace netlab::refport
