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

#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"
#include "ref_prm_defaults.hpp"
#include "ref_tail_models.hpp"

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
// The entry points ref/src/oms_failrec.pr.c defines.
void oms_failrec(void);
::VosT_Poolmem_Class_Desc* _op_oms_failrec_init(int* init_block_ptr);
void* _op_oms_failrec_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_oms_failrec_terminate(void);
void _op_oms_failrec_diag(void);
void _op_oms_failrec_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/dhcp_mgr.pr.c defines.
void dhcp_mgr(void);
::VosT_Poolmem_Class_Desc* _op_dhcp_mgr_init(int* init_block_ptr);
void* _op_dhcp_mgr_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_dhcp_mgr_terminate(void);
void _op_dhcp_mgr_diag(void);
void _op_dhcp_mgr_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/server_mgr.pr.c defines.
void server_mgr(void);
::VosT_Poolmem_Class_Desc* _op_server_mgr_init(int* init_block_ptr);
void* _op_server_mgr_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_server_mgr_terminate(void);
void _op_server_mgr_diag(void);
void _op_server_mgr_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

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
// scheduled; a row that names an object is refused by name at its time (src/opnet_c_shim.cpp,
// refuse_condition_write). The animation probe it asks for is the no-animation kernel's
// OPC_ANIM_ANVID_NONE, so the custom-animation branch (oms_failrec_support.ex.c:504-508) is
// never taken.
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

// dhcp/dhcp_mgr: the `dhcp` module of 187 devices, SHIPPED as a .pr.c (copied verbatim, not
// generated). Two states. The forced `Init` (entered at begsim) reads the `Status` of the first row
// of `DHCPv6 Client Parameters` and of `DHCPv6 Server Parameters` (ref/src/dhcp_mgr.pr.c:177-186)
// and decides to spawn a child only if exactly one is enabled (:188-204); the transition to `Idle`
// runs Spawn() (:80-109, :213), which creates `dhcp_client` or `dhcp_server`, registers it for stream and
// remote interrupts and invokes it. Neither child is ported, so that creation is refused by name
// (src/opnet_c_shim.cpp, op_pro_create). With both disabled -- the declared default -- nothing is
// spawned, and `Idle` absorbs every interrupt (its one transition is to itself, :230).
const FsmDef& dhcp_mgr_table() {
    static const FsmDef def = [] {
        // Read from ref/src/dhcp_mgr.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "dhcp_mgr";
        d.initial = "Init";
        d.states = {
            {"Init", true, "e0", "", "read the DHCPv6 client and server Status; decide whether to spawn"},
            {"Idle", false, "e1", "x1", "absorb every interrupt"},
        };
        d.transitions = {
            {"Init", "Idle", "default", "Spawn()", "tr_0"},
            {"Idle", "Idle", "default", "", "tr_1"},
        };
        d.state_vars = {"Objid module_objid", "Objid node_objid", "int cli_status", "int srv_status",
                        "Prohandle proc", "Log_Handle log_handle", "int spawn_child"};
        d.temp_vars = {"int ret_code", "Objid srv_params_objid", "Objid srv_status_objid",
                       "Objid cli_params_objid", "Objid cli_status_objid"};
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("dhcp_mgr"));
        d.doc = "The reference's own dhcp_mgr (dhcp/dhcp_mgr.pr.c, shipped): spawns the DHCPv6 client or "
                "server child when exactly one is enabled, and otherwise idles.";
        return d;
    }();
    return def;
}

// servers/server_mgr: the `CPU` module of 69 devices, SHIPPED as a .pr.c (copied verbatim). Two
// unforced states, and the initial one is the SECOND (`*init_block_ptr = 2`). `server_config`,
// entered at begsim, initialises the server and logging packages, creates and invokes an
// `oms_simple_cpu` child -- "this module acts as the simple cpu (always)" -- and schedules itself
// a self interrupt at the same time (ref/src/server_mgr.pr.c:2809-2842). On that interrupt
// (REGISTERED, :38) it goes to `register`, which registers the process in the process registry
// under its own model name, parses its attributes, publishes "server process function" =
// "manager" and spawns the mode's children (:2762-2790, server_mgr_sv_init :309-338,
// server_mgr_register :281-304, server_mgr_process_spawn :342-441). `register` has no
// transition out (FSM_TRANSIT_MISSING, :2803). In the default mode, `Compatibility Mode` = Simple CPU,
// nothing more is parsed and nothing more is spawned; the Detailed Server and Mainframe modes'
// children are refused by name (src/opnet_c_shim.cpp, op_pro_create).
const FsmDef& server_mgr_table() {
    static const FsmDef def = [] {
        // Read from ref/src/server_mgr.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "server_mgr";
        d.initial = "server_config";
        d.states = {
            {"register", false, "e0", "x0", "register, parse, publish, spawn; NO outgoing transition"},
            {"server_config", false, "e1", "x1", "initialise; create and invoke oms_simple_cpu; wait one self interrupt"},
        };
        d.transitions = {
            {"server_config", "register", "REGISTERED", "", "tr_76"},
        };
        d.state_vars = {"Objid my_mod_id", "Objid my_node_id", "Prohandle my_prohandle", "int my_pro_id",
                        "char* my_proc_model_name", "OmsT_Pr_Handle my_proc_reg_handle",
                        "Prohandle simple_cpu_pro_handle", "ServerT_Mode compatibility_mode",
                        "int intrpt_type", "int intrpt_code", "int trace_job_manager", "double sim_time"};
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("server_mgr"));
        d.doc = "The reference's own server_mgr (servers/server_mgr.pr.c, shipped): the node's CPU, an "
                "oms_simple_cpu child, and in the Detailed Server mode the server's job model.";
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
NETLAB_REF_MODEL(kDhcpMgr, dhcp_mgr);
NETLAB_REF_MODEL(kServerMgr, server_mgr);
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
    process::KpStatus first_failure{};
    for (const RefModel* m : {&kTestFlowParameters, &kNoAttributes, &kAtAttributeDefiner, &kDistSource,
                              &kJamPulseProc, &kSimpleJammerSource, &kOmsPacketDiscarder, &kPnniOverloadProc,
                              &kOmsBgutilAttrDefiner, &kOmsBufferPoolDemo, &kStarburstEndSimInfo,
                              &kSmartMacConfig, &kDocsisAttributeDefiner, &kSerialHub, &kOmsFailrec,
                              &kDhcpMgr, &kServerMgr}) {
        auto r = reg.add(m->name, [m] { return std::unique_ptr<process::Process>(std::make_unique<RefProcess>(*m)); });
        if (!r && first_failure) first_failure = r;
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
        {"dhcp_mgr", &declare_from_prm<prm::index_of("dhcp_mgr")>},
        {"server_mgr", &declare_from_prm<prm::index_of("server_mgr")>},
    };
    for (const Declarer& dc : kDeclarers)
        if (auto r = reg.add_declarer(dc.model, dc.fn); !r && first_failure) first_failure = r;
    return first_failure;
}

}  // namespace netlab::refport
