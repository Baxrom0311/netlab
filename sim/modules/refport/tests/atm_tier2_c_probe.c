/* See atm_tier2_c_probe.h. PROVENANCE: ours; nothing here is copied from the reference. Line
 * numbers cite the copies under ref/src (four ahead of the reference's own). */
#include <opnet.h>
#include <string.h>
#include <ams_interfaces_v2.h>
#include <ams_atm_interfaces_v3.h>
#include <ams_atm_api.h>
#include <ams_atm_address_support.h>
#include <oms_pr.h>

#include "atm_tier2_c_probe.h"

/* At most cap - 1 bytes of a NUL-terminated src, and a terminator. A strncpy of a 128-byte port
 * name into 32 bytes is what this did until 2026-12-24, and GCC 15 at -O3 calls that a possible
 * truncation (-Wstringop-truncation, from _FORTIFY_SOURCE); truncating is the intent, so say so. */
static void copy_truncated(char* dst, size_t cap, const char* src)
    {
    const size_t n = strnlen(src, cap - 1);
    memcpy(dst, src, n);
    dst[n] = '\0';
    }

void a2_global_probe(A2GlobalSeen* s)
    {
    /* ams_atm_global_support.ex.c:37-61, the initialisers; :167-336 the procedures */
    s->attempted_before = ams_atm_total_calls_attempted_get();
    ams_atm_total_calls_attempted_increment();
    ams_atm_total_calls_attempted_increment();
    ams_atm_total_calls_rejected_increment();
    s->attempted_after = ams_atm_total_calls_attempted_get();
    s->rejected_after = ams_atm_total_calls_rejected_get();
    s->vc_export_before = ams_atm_vc_routes_export_get();
    ams_atm_vc_routes_export_set(OPC_TRUE);
    s->vc_export_after = ams_atm_vc_routes_export_get();
    s->record_routes_before = ams_atm_record_routes_get();
    ams_atm_record_routes_set(OPC_FALSE);
    s->record_routes_after = ams_atm_record_routes_get();
    ams_atm_spvx_setup_mode_set(3);
    s->setup_mode_after = ams_atm_spvx_setup_mode_get();
    s->demands_before = ams_atm_demands_parsed_flag_get();
    ams_atm_demands_parsed_flag_set();
    s->demands_after = ams_atm_demands_parsed_flag_get();
    }

void a2_addr_probe(A2AddrSeen* s)
    {
    int levels[2] = {72, 96}, groups[2] = {3, 4};
    int levels2[2] = {72, 96}, groups2[2] = {3, 4}, groups3[2] = {3, 5};
    AtmT_Node_Id a, b, c, d;
    char* text;

    /* ams_atm_address_support.ex.c:482-537: levels 0..size, groups 0..size, then the address */
    a.current_level_id = 96;
    a.child_level_id = 160;
    a.level_hierarchy_info_ptr = levels;
    a.group_hierarchy_info_ptr = groups;
    a.hierarchy_info_size = 1;
    a.atm_address = 17;
    b = a;
    b.level_hierarchy_info_ptr = levels2;
    b.group_hierarchy_info_ptr = groups2;
    c = b;
    c.group_hierarchy_info_ptr = groups3;
    d = b;
    d.atm_address = 18;
    text = atm_node_id_string_get(&a);
    strncpy(s->text, text, sizeof s->text - 1);
    op_prg_mem_free(text);
    text = atm_node_id_string_get(OPC_NIL);
    strncpy(s->nil_text, text, sizeof s->nil_text - 1);
    op_prg_mem_free(text);
    /* :592-664 */
    s->equal_self = atm_node_id_equality_check(&a, &a);
    s->equal_copy = atm_node_id_equality_check(&a, &b);
    s->differ_group = atm_node_id_equality_check(&a, &c);
    s->differ_address = atm_node_id_equality_check(&a, &d);
    s->nil_nil = atm_node_id_equality_check(OPC_NIL, OPC_NIL);
    s->nil_one = atm_node_id_equality_check(OPC_NIL, &a);
    }

void a2_tm_probe(A2TmSeen* s)
    {
    AmsT_Traf_Parms want, port;
    AmsT_Traf_Contract* tc;
    AmsT_Traf_Contract* copy;

    memset(&want, 0, sizeof want);
    want.out_pcr = 10000.0; /* cells per second: 4.24 Mbit/s */
    want.in_pcr = 2000.0;
    want.out_scr = 300.0;
    want.in_mbs = 32.0;
    want.cdvt = 0.25;
    /* ams_tm_support.ex.c:351-394: "out" is the calling side's descriptor, "in" the called side's */
    tc = ams_tm_traffic_contract_create(&want);
    s->calling_pcr = tc->calling_ctd.src_traf_desc.pcr;
    s->called_pcr = tc->called_ctd.src_traf_desc.pcr;
    s->calling_scr = tc->calling_ctd.src_traf_desc.scr;
    s->called_mbs = tc->called_ctd.src_traf_desc.mbs;
    s->calling_cdvt = tc->calling_ctd.cdv_tolerance;
    s->called_cdvt = tc->called_ctd.cdv_tolerance;
    s->pvc_not_set = tc->pvc_connection == AmsC_Conn_PVC_Not_Set;
    s->names_nil = tc->connection_name == OPC_NIL && tc->connection_description == OPC_NIL;
    copy = ams_tm_traffic_contract_copy(tc);
    s->copy_distinct = copy != tc;
    s->copy_equal = memcmp(copy, tc, sizeof *tc) == 0;

    /* :1592-1627: each requested parameter at most the supported one, per direction; a
     * failure is logged by ams_atm_notif_log_support_v2.ex.c:597-690 */
    ams_atm_notification_log_init();
    memset(&port, 0, sizeof port);
    port.out_pcr = 10000.0;
    port.out_scr = 300.0;
    port.in_pcr = 2000.0;
    port.in_mbs = 32.0;
    s->fits_forward = ams_tm_compare_traf_parms(tc, &port, OPC_FALSE);
    s->fits_reverse = ams_tm_compare_traf_parms(tc, &port, OPC_TRUE);
    port.out_pcr = 5000.0;
    s->exceeds_forward = ams_tm_compare_traf_parms(tc, &port, OPC_FALSE);
    op_prg_mem_free(copy);
    op_prg_mem_free(tc);
    }

void a2_api_probe(A2ApiSeen* s)
    {
    /* ams_atm_api.ex.c:124-201, from a process that is not ams_atm_call_control and with no
     * neighbour data */
    AtmT_Connection_Handle h = ams_atm_conn_handle_create(OPC_NIL);

    s->apl_invalid = h->apl_mod_id == OPC_OBJID_INVALID;
    s->cc_invalid = h->call_control_mod_id == OPC_OBJID_INVALID;
    s->vci_unset = h->vci_value == AMSC_ATM_VCI_UNSET;
    s->vpi = h->vpi_value;
    s->in_strm_unset = h->from_cc_to_apl_stream_index == AMSC_ATM_STRM_UNSET;
    s->out_strm_unset = h->from_apl_to_cc_stream_index == AMSC_ATM_STRM_UNSET;
    s->reg_status = h->client_reg_status;
    s->ingress_vpi = h->ingress_vpi;
    s->egress_vci = h->egress_vci;
    copy_truncated(s->ingress, sizeof s->ingress, h->ingress_port_name);
    copy_truncated(s->egress, sizeof s->egress, h->egress_port_name);
    /* :205-245: nothing optional was set, so only the handle is freed */
    ams_atm_conn_handle_destroy(h);
    }

void a2_state_probe(A2StateSeen* s, int lone)
    {
    static AtmT_ATM_State state;
    Objid self = op_id_self();
    OmsT_Pr_Handle h;

    /* ams_atm_support_v3.ex.c:1311-1424: the record of the node's "atm_layer" process, found by
     * a discovery filtered on the node of the module asked about */
    s->invalid_nil = ams_atm_state_info_get(OPC_OBJID_INVALID) == OPC_NIL;
    s->none_nil = ams_atm_state_info_get((Objid)lone) == OPC_NIL;
    h = oms_pr_process_register(op_topo_parent(self), self, op_pro_self(), "a2_atm_layer");
    oms_pr_attr_set(h, "protocol", OMSC_PR_STRING, AMSC_MOD_PROTO_ATM_LAYER,
                    "atm_state", OMSC_PR_POINTER, &state, OPC_NIL);
    s->one_found = ams_atm_state_info_get((Objid)lone) == &state;
    }

void a2_cause_probe(A2CauseSeen* s)
    {
    /* ams_atm_support_v3.ex.c:4784-4879 */
    ams_atm_release_cause_to_string(AMSC_ATM_REL_CAUSE_NONE, s->none);
    ams_atm_release_cause_to_string(AMSC_ATM_REL_CAUSE_NO_ROUTE, s->no_route);
    ams_atm_release_cause_to_string(-5, s->unknown);
    }

static AtmT_Call_Desc a2_call;
static AtmT_VC_Desc a2_vc;

void a2_gcra_reset(double increment, double limit)
    {
    memset(&a2_call, 0, sizeof a2_call);
    memset(&a2_vc, 0, sizeof a2_vc);
    a2_vc.call_desc_ptr = &a2_call;
    a2_vc.to_dest_dir = OPC_TRUE;
    a2_call.to_dest_conf_data.Increment = increment;
    a2_call.to_dest_conf_data.Limit = limit;
    }

int a2_gcra_cell(void)
    {
    /* ams_atm_support_v3.ex.c:6383-6481, a CLP=1 cell: the aggregate bucket alone */
    return ams_atm_vc_gcra(&a2_vc, 0, 0, 0, OPC_FALSE);
    }

void a2_schedule(const double* times, int n)
    {
    int i;
    for (i = 0; i < n; i++) op_intrpt_schedule_self(times[i], i);
    }

int a2_gcra_on_intrpt(double* t)
    {
    if (op_intrpt_type() != OPC_INTRPT_SELF) return -1;
    *t = op_sim_time();
    return a2_gcra_cell();
    }
