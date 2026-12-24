/* See atm_tier1_c_probe.h for why this is C. PROVENANCE: ours; nothing here is copied from the
 * reference. Line numbers cite the copies under ref/src (four ahead of the reference's own, for
 * the provenance header). */
#include <opnet.h>
#include <string.h>
#include <ams_interfaces_v2.h>
#include <ams_atm_interfaces_v3.h>
#include <ams_atm_rte_support.h>
#include <ams_atm_sim_attr_cache.h>
#include <ams_atm_ima_support.h>
#include <ams_pk_support.h>
#include <ams_sscop_defs.h>
#include <oms_atm_pvc_notif_log_support.h>
#include <oms_basetraf_ext.h>
#include <oms_bgutil.h>
#include <oms_pr.h>
#include <oms_qm.h>
#include <pnni.h>
#include <pnni_nbr_fsm.h>
#include <pnni_rte_dtypes.h>
#include <pnni_rte_djk_dtypes.h>
#include <pnni_tdb_ptypes.h>
#include <pnni_rte_ptypes.h>

#include "atm_tier1_c_probe.h"

/* ams_atm_gw.ex.c and ams_qm_support.ex.c declare these in no header this file can name without
 * the rest of the ATM tree; the reference's own users reach them through ams_atm_interfaces_v3.h
 * where it has them, and these repeat that. */
Objid ams_atm_layer_find(Objid src_objid);
int* ams_qm_pq_priority_mapping_obtain(int* priority_label, int num_queues, Boolean llq_exists);
double ams_qm_dequeue_time_get(OmsT_Qm_Info* qm_info, double curr_time, double prev_dep_time);
int ams_qm_delta_slots_get(double tx_delay, double curr_time, double prev_dep_time);
void ams_qm_functions_register(void);
void ams_qm_attr_get(OmsT_Qm_Queue_Pool* pool_ptr, int attr_type, int q_index, double* return_value_dbl);
int ams_atm_ima_flow_map_compare(const void* f1_temp, const void* f2_temp);
/* ams_qm_support.ex.c:36, the file's own constant. */
#define A1_ATMC_MAX_INT_VALUE 2147483647

void a1_attr_probe(A1AttrSeen* s)
    {
    s->stop_first = ams_atm_rte_stop_time_sim_attr_get(OPC_FALSE);
    s->stop_second = ams_atm_rte_stop_time_sim_attr_get(OPC_FALSE);
    s->duration = ams_atm_sim_duration_sim_attr_get(OPC_FALSE);
    s->vc_rte_first = ams_atm_vc_rte_sim_attr_get(OPC_FALSE);
    s->vc_rte_second = ams_atm_vc_rte_sim_attr_get(OPC_FALSE);
    s->drp = (int)ams_atm_DRP_sim_attr_get(OPC_FALSE);
    s->sscop_eff = ams_atm_sscop_sim_eff_sim_attr_get(OPC_FALSE);
    s->sim_eff = ams_atm_sim_eff_sim_attr_get(OPC_FALSE);
    s->compound = ams_atm_compound_cell_sim_attr_get(OPC_FALSE);
    s->addr_info = ams_atm_addr_info_sim_attr_get(OPC_FALSE);
    s->drp_default = (int)AmsC_Rte_Protocol_DVDR;
    }

static AtmT_Dr_Cost_Desc* a1_cost(int port, double cost)
    {
    AtmT_Dr_Cost_Desc* d = (AtmT_Dr_Cost_Desc*)op_prg_mem_alloc(sizeof(AtmT_Dr_Cost_Desc));
    d->port = port;
    d->cost = cost;
    d->set_time = 0.0;
    return d;
    }

void a1_rte_probe(A1RteSeen* s)
    {
    List* table = op_prg_list_create();
    AtmT_Dr_Route* r = (AtmT_Dr_Route*)op_prg_mem_alloc(sizeof(AtmT_Dr_Route));
    int q, port;

    r->dest_node_addr = 7;
    for (q = 0; q < AMSC_QOS_CLASS_COUNT; q++) op_prg_list_init(&r->cost_list_array[q]);
    /* class 1 has two next hops in cost order, class 3 one, the others none */
    op_prg_list_insert(&r->cost_list_array[1], a1_cost(3, 1.0), OPC_LISTPOS_TAIL);
    op_prg_list_insert(&r->cost_list_array[1], a1_cost(5, 2.0), OPC_LISTPOS_TAIL);
    op_prg_list_insert(&r->cost_list_array[3], a1_cost(8, 1.0), OPC_LISTPOS_TAIL);
    op_prg_list_insert(table, r, OPC_LISTPOS_TAIL);
    s->port_unknown = AMSC_ATM_DR_PORT_UNKNOWN;
    s->index_unspec = AMSC_ATM_DR_RTE_INDEX_UNSPEC;

    /* :66-67 no route to the node */
    port = AMSC_ATM_DR_PORT_UNKNOWN;
    s->unknown_dest = ams_atm_route_lookup(table, 9, 1, 0, &port) == OPC_COMPCODE_SUCCESS;
    s->unknown_dest_port = port;
    /* :102-127 the n-th best for the class */
    port = AMSC_ATM_DR_PORT_UNKNOWN;
    s->best = ams_atm_route_lookup(table, 7, 1, 0, &port) == OPC_COMPCODE_SUCCESS;
    s->best_port = port;
    port = AMSC_ATM_DR_PORT_UNKNOWN;
    s->second = ams_atm_route_lookup(table, 7, 1, 1, &port) == OPC_COMPCODE_SUCCESS;
    s->second_port = port;
    port = AMSC_ATM_DR_PORT_UNKNOWN;
    s->third = ams_atm_route_lookup(table, 7, 1, 2, &port) == OPC_COMPCODE_SUCCESS;
    s->third_port = port;
    /* :108-109 a negative index is the best route; the port being unknown sends UNSPEC here too */
    port = AMSC_ATM_DR_PORT_UNKNOWN;
    (void)ams_atm_route_lookup(table, 7, 1, AMSC_ATM_DR_RTE_INDEX_UNSPEC, &port);
    s->negative_index_port = port;
    /* :73-100 a stated port with no stated index: the route must go through that port */
    port = 5;
    s->preferred = ams_atm_route_lookup(table, 7, 1, AMSC_ATM_DR_RTE_INDEX_UNSPEC, &port) == OPC_COMPCODE_SUCCESS;
    s->preferred_port = port;
    port = 4;
    s->preferred_absent = ams_atm_route_lookup(table, 7, 1, AMSC_ATM_DR_RTE_INDEX_UNSPEC, &port) == OPC_COMPCODE_SUCCESS;
    s->preferred_absent_port = port;
    port = AMSC_ATM_DR_PORT_UNKNOWN;
    s->other_class = ams_atm_route_lookup(table, 7, 3, 0, &port) == OPC_COMPCODE_SUCCESS;
    s->other_class_port = port;

    for (q = 0; q < AMSC_QOS_CLASS_COUNT; q++) op_prg_list_free(&r->cost_list_array[q]);
    op_prg_list_free(table);
    op_prg_mem_free(table);
    }

void a1_gbl_probe(A1GblSeen* s)
    {
    static char node_a[] = "a1-node-a", node_b[] = "a1-node-b";
    List* map = pnni_gbl_support_address_map_get();
    PnniT_Djk_TDB* tdb;

    s->map_same = map != OPC_NIL && map == pnni_gbl_support_address_map_get();
    s->map_size = op_prg_list_size(map);
    s->names_same = pnni_gbl_support_node_names_table_get() != OPC_NIL &&
                    pnni_gbl_support_node_names_table_get() == pnni_gbl_support_node_names_table_get();
    /* :109-112 no table yet: the answer is the constant, whatever the node */
    s->lb_max = PNNIC_LOAD_BAL_MAX;
    s->lb_before = pnni_gbl_support_load_balancing_scheme_get(node_a);
    pnni_gbl_support_load_balancing_scheme_set(node_a, 0);
    pnni_gbl_support_load_balancing_scheme_set(node_b, 3);
    s->lb_after_a = pnni_gbl_support_load_balancing_scheme_get(node_a);
    s->lb_after_b = pnni_gbl_support_load_balancing_scheme_get(node_b);
    /* A node's scheme is NOT set a second time here: :93-95 allocate a new int and hand the hash
     * package an `old_contents` nothing reads, so the replaced one is lost (finding K90 (c)). */
    /* :130-148 one database per NODE of the caller, created empty on first request */
    tdb = pnni_gbl_support_djk_tdb_get();
    s->tdb_same = tdb != OPC_NIL && tdb == pnni_gbl_support_djk_tdb_get();
    s->tdb_count = tdb->node_count;
    s->tdb_peer_nil = tdb->peer_group_id_ptr == OPC_NIL;
    s->tdb_table_set = tdb->nodal_info_htable_ptr != OPC_NIL;
    s->hello_before = pnni_rte_hello_sim_eff_log_get();
    pnni_rte_hello_sim_eff_log_set(OPC_TRUE);
    s->hello_after = pnni_rte_hello_sim_eff_log_get();
    }

static void a1_first_line(List* lines, int index, char* out)
    {
    const char* l = (const char*)op_prg_list_access(lines, index);
    strncpy(out, l ? l : "", 127);
    out[127] = '\0';
    }

void a1_pk_probe(A1PkSeen* s)
    {
    AtmT_Frame_Fields* f = atm_pk_fdstruct_create();
    AtmT_Frame_Fields* fc;
    AtmT_Cell_Header_Fields* c;
    AtmT_Cell_Header_Fields* cc;
    AtmT_Record_Route* r;
    AtmT_Record_Route* rc;
    List lines;
    static char hop_a[] = "switch_1", hop_b[] = "switch_2";

    /* atm_pk_fdstruct_create (:39): every field is -1 */
    s->frame_all_minus_one = f->ID == -1 && f->DIR == -1 && f->BN == -1 && f->CI == -1 && f->NI == -1 &&
                             f->RA == -1 && f->Reserved == -1 && f->ER == -1.0 && f->CCR == -1.0 &&
                             f->MCR == -1.0 && f->QL == -1 && f->SN == -1 && f->CRC == -1;
    f->ID = 41;
    f->ER = 2.5;
    fc = atm_pk_fdstruct_copy(f);
    s->frame_copy_equal = fc->ID == 41 && fc->ER == 2.5 && fc->SN == -1;
    s->frame_copy_distinct = fc != f;
    op_prg_list_init(&lines);
    atm_pk_fields_pkprint(f, &lines);
    s->frame_print_lines = op_prg_list_size(&lines);
    a1_first_line(&lines, 0, s->frame_first_line);
    op_prg_list_free(&lines);
    atm_pk_fdstruct_destroy(fc);
    atm_pk_fdstruct_destroy(f);

    /* ams_atm_cell_fdstruct_create (:182) */
    c = ams_atm_cell_fdstruct_create();
    s->cell_gfc = c->GFC;
    s->cell_vpi = c->VPI;
    s->cell_vci = c->VCI;
    s->cell_pt = c->PT;
    s->cell_clp = c->CLP;
    s->cell_port = c->port;
    s->cell_in_port = c->input_Port;
    s->cell_in_vpi = c->input_VPI;
    s->cell_in_vci = c->input_VCI;
    c->VPI = 3;
    c->VCI = 77;
    cc = ams_atm_cell_fdstruct_copy(c);
    s->cell_copy_vpi = cc->VPI * 1000 + cc->VCI;
    s->cell_copy_distinct = cc != c;
    op_prg_list_init(&lines);
    ams_atm_cell_fields_pkprint(c, &lines);
    s->cell_print_lines = op_prg_list_size(&lines);
    a1_first_line(&lines, 2, s->cell_third_line);
    op_prg_list_free(&lines);
    ams_atm_cell_fdstruct_destroy(cc);
    ams_atm_cell_fdstruct_destroy(c);

    /* :287-349 the record-route structure: both lists nil when made, copied string by string */
    r = ams_atm_route_info_fdstruct_create();
    s->route_lists_nil = r->text_route_list_ptr == OPC_NIL && r->record_route_list_ptr == OPC_NIL;
    s->route_nil_list_copy_nil = ams_atm_route_info_list_copy(OPC_NIL) == OPC_NIL;
    r->text_route_list_ptr = op_prg_list_create();
    op_prg_list_insert(r->text_route_list_ptr, op_prg_string_copy(hop_a), OPC_LISTPOS_TAIL);
    op_prg_list_insert(r->text_route_list_ptr, op_prg_string_copy(hop_b), OPC_LISTPOS_TAIL);
    rc = ams_atm_route_info_fdstruct_copy(r);
    s->route_copy_size = op_prg_list_size(rc->text_route_list_ptr) * 10 + (rc->record_route_list_ptr == OPC_NIL);
    s->route_copy_equal_text = strcmp((char*)op_prg_list_access(rc->text_route_list_ptr, 0), hop_a) == 0 &&
                               strcmp((char*)op_prg_list_access(rc->text_route_list_ptr, 1), hop_b) == 0;
    s->route_copy_distinct_strings =
        op_prg_list_access(rc->text_route_list_ptr, 0) != op_prg_list_access(r->text_route_list_ptr, 0);
    ams_atm_route_info_fdstruct_destroy(rc);
    ams_atm_route_info_fdstruct_destroy(r);
    }

void a1_qm_probe(A1QmSeen* s)
    {
    int labels[4] = {99, 5, 9, 7};
    int llq[4] = {99, -1, 9, 7};
    int* m;
    int i;
    OmsT_Qm_Info info;

    /* :247-281 the signalling queue last, then the queues from the largest label down */
    m = ams_qm_pq_priority_mapping_obtain(labels, 4, OPC_FALSE);
    for (i = 0; i < 4; i++)
        {
        s->map[i] = m[i];
        s->labels_after[i] = labels[i];
        }
    op_prg_mem_free(m);
    m = ams_qm_pq_priority_mapping_obtain(llq, 4, OPC_TRUE);
    for (i = 0; i < 4; i++) s->map_llq[i] = m[i];
    op_prg_mem_free(m);

    /* :611-629 one cell of 424 bits at 424 kbit/s is a millisecond; 6.5 slots since the last
     * departure are 6 whole ones, and the next departure is one slot after those. */
    memset(&info, 0, sizeof info);
    info.service_rate = 424000.0;
    s->dequeue = ams_qm_dequeue_time_get(&info, 0.0105, 0.004);
    /* :604 with no service rate the cell time is the literal 2.7e-8 */
    info.service_rate = 0.0;
    s->dequeue_default_rate = ams_qm_dequeue_time_get(&info, 2.7e-8 * 10.5, 0.0);
    s->delta = ams_qm_delta_slots_get(0.001, 0.0105, 0.004);
    s->delta_overflow = ams_qm_delta_slots_get(1e-12, 1.0e3, 0.0);
    s->max_int = A1_ATMC_MAX_INT_VALUE;

    s->row_set_before = OmsI_Arch_Specific_Func_Table[OmsC_Qm_ATM][OmsC_Qm_Attribute_Get_Func] != OPC_NIL;
    ams_qm_functions_register();
    s->row_set_after = OmsI_Arch_Specific_Func_Table[OmsC_Qm_ATM][OmsC_Qm_Attribute_Get_Func] != OPC_NIL;
    s->row_is_attr_get = OmsI_Arch_Specific_Func_Table[OmsC_Qm_ATM][OmsC_Qm_Attribute_Get_Func] ==
                         (OmsT_Qm_Arch_Void_Func)ams_qm_attr_get;
    }

void a1_sscop_probe(A1SscopSeen* s)
    {
    AmsT_SSCOP_SD_Pdu_Params* sd;
    AmsT_SSCOP_SD_Pdu_Params* sd_copy;
    AmsT_SSCOP_STAT_Pdu_Params* st;
    AmsT_SSCOP_STAT_Pdu_Params* st_copy;
    AmsT_SSCOP_BGN_Pdu_Params* bgn;
    List* q;
    int* elem;

    ams_sscop_sup_init();
    ams_sscop_sup_init();
    /* :158-195 the type is the index; anything outside 0..15 is "Invalid" */
    strcpy(s->name_sd, ams_sscop_sup_pdu_type_to_name_convert(AmsC_SSCOP_Pdu_Type_SD));
    strcpy(s->name_erak, ams_sscop_sup_pdu_type_to_name_convert(AmsC_SSCOP_Pdu_Type_ERAK));
    strcpy(s->name_high, ams_sscop_sup_pdu_type_to_name_convert((AmsT_SSCOP_Pdu_Type)16));
    strcpy(s->name_negative, ams_sscop_sup_pdu_type_to_name_convert((AmsT_SSCOP_Pdu_Type)-1));

    /* ams_sscop_sup_pdu_params_create (:75): whatever the kind, the first int of the block is
     * the type */
    sd = (AmsT_SSCOP_SD_Pdu_Params*)ams_sscop_sup_pdu_params_create(AmsC_SSCOP_Pdu_Type_SD);
    st = (AmsT_SSCOP_STAT_Pdu_Params*)ams_sscop_sup_pdu_params_create(AmsC_SSCOP_Pdu_Type_STAT);
    bgn = (AmsT_SSCOP_BGN_Pdu_Params*)ams_sscop_sup_pdu_params_create(AmsC_SSCOP_Pdu_Type_BGN);
    s->sd_type = sd->pdu_type;
    s->stat_type = st->pdu_type;
    s->bgn_type = *(int*)bgn;
    sd->N_S = 12;
    sd_copy = (AmsT_SSCOP_SD_Pdu_Params*)ams_sscop_sup_pdu_params_copy(sd, sizeof(AmsT_SSCOP_SD_Pdu_Params));
    s->copy_sd_ns = sd_copy->N_S;
    s->copy_sd_distinct = sd_copy != sd;
    /* :608 a STAT's element list is copied into a list of the copy's own */
    st->elem_list_ptr = op_prg_list_create();
    elem = (int*)op_prg_mem_alloc(sizeof(int));
    *elem = 31;
    op_prg_list_insert(st->elem_list_ptr, elem, OPC_LISTPOS_TAIL);
    st->N_PS = st->N_MR = st->N_R = 0;
    st_copy = (AmsT_SSCOP_STAT_Pdu_Params*)ams_sscop_sup_pdu_params_copy(st, sizeof(AmsT_SSCOP_STAT_Pdu_Params));
    s->stat_copy_list_distinct = st_copy->elem_list_ptr != st->elem_list_ptr;
    s->stat_copy_size = op_prg_list_size(st_copy->elem_list_ptr);
    s->stat_copy_first = s->stat_copy_size > 0 ? *(int*)op_prg_list_access(st_copy->elem_list_ptr, 0) : -1;
    /* :608 op_prg_list_elems_copy puts the SAME element pointers in the copy's list, and :541
     * frees a list's elements with it; so destroying a STAT and its copy through the file's own
     * procedure frees each element twice (finding K90 (d), run once: AddressSanitizer stops at
     * :541). The copy is emptied by hand here so that only the original frees them. */
    s->stat_copy_shares_elements = op_prg_list_access(st_copy->elem_list_ptr, 0) == (void*)elem;
    while (op_prg_list_size(st_copy->elem_list_ptr) > 0) op_prg_list_remove(st_copy->elem_list_ptr, OPC_LISTPOS_HEAD);
    ams_sscop_sup_pdu_params_destroy(st_copy);
    ams_sscop_sup_pdu_params_destroy(st);
    ams_sscop_sup_pdu_params_destroy(sd_copy);
    ams_sscop_sup_pdu_params_destroy(sd);
    ams_sscop_sup_pdu_params_destroy(bgn);

    /* :205 and :260 the retransmission queue is a list: insert at the tail, and reset destroys
     * every packet in it. ams_sscop_queue_lookup (:217) is NOT driven: it reads each
     * PDU's "PDU Parameters" through op_pk_nfd_access as a structure the packet owns, and this
     * product's packets hold no such field (finding K6). */
    q = op_prg_list_create();
    ams_sscop_queue_insert(q, op_pk_create_fmt("a1_sscop_pdu"));
    ams_sscop_queue_insert(q, op_pk_create_fmt("a1_sscop_pdu"));
    ams_sscop_queue_insert(q, op_pk_create_fmt("a1_sscop_pdu"));
    s->queue_after_insert = op_prg_list_size(q);
    ams_sscop_queue_reset(q);
    s->queue_after_reset = op_prg_list_size(q);
    op_prg_mem_free(q);
    }

void a1_ima_probe(A1ImaSeen* s)
    {
    AtmT_Port_Desc port;
    AtmT_Ima_Data ima;
    AtmT_Ima_Flow_Pair lo, hi;
    OmsT_Bgutil_Tracer_Packet_Info trc;
    int streams[3] = {20, 21, 22};
    int status[3] = {1, 0, 1}; /* the file's IMA_OPERATIONAL_PORT is 1 and IMA_FAILED_PORT 0 (:25-26) */
    int i, index;

    memset(&port, 0, sizeof port);
    memset(&ima, 0, sizeof ima);
    memset(&trc, 0, sizeof trc);
    port.ima_desc_ptr = &ima;
    port.sw_out_stream_index = streams;
    ima.physical_port_count = 3;
    ima.port_status_array = status;
    ima.member_port_bandwidth = 1.5e6;
    ima.current_total_bandwidth = 3.0e6;
    /* :565-581 round robin over the member ports, passing over the failed one */
    for (i = 0; i < 6; i++)
        {
        index = -1;
        s->rr[i] = ams_atm_ima_outstrm_get(&port, &index);
        s->rr_index[i] = index;
        }
    /* :804-818 */
    s->active_ports = ams_atm_ima_num_active_ports_get(&ima);
    /* :556-561 a wholly failed group answers its first member and does not advance */
    ima.current_total_bandwidth = 0.0;
    index = -1;
    s->failed_stream = ams_atm_ima_outstrm_get(&port, &index);
    s->failed_index = index;
    ima.current_total_bandwidth = 3.0e6;

    /* :821-843 the reference's own order: 1 when the FIRST is the smaller */
    lo.in_flow = 1.0;
    hi.in_flow = 2.0;
    lo.out_flow = hi.out_flow = 0.0;
    s->cmp_equal = ams_atm_ima_flow_map_compare(&lo, &lo);
    s->cmp_less = ams_atm_ima_flow_map_compare(&lo, &hi);
    s->cmp_greater = ams_atm_ima_flow_map_compare(&hi, &lo);

    /* :845-906 a flow keeps the outgoing id it was first given on a port, and gets another on
     * another port */
    trc.flow_id = 500.0;
    ams_atm_ima_flow_id_swap(&trc, &ima, 0);
    s->out_first = trc.flow_id;
    trc.flow_id = 500.0;
    ams_atm_ima_flow_id_swap(&trc, &ima, 0);
    s->out_again = trc.flow_id;
    trc.flow_id = 501.0;
    ams_atm_ima_flow_id_swap(&trc, &ima, 0);
    s->out_other_flow = trc.flow_id;
    trc.flow_id = 500.0;
    ams_atm_ima_flow_id_swap(&trc, &ima, 2);
    s->out_other_port = trc.flow_id;
    s->lists_allocated = ima.per_port_flow_id_lists != OPC_NIL;
    s->list0_size = op_prg_list_size(ima.per_port_flow_id_lists[0]);
    s->list1_size = ima.per_port_flow_id_lists[1] == OPC_NIL ? -1 : op_prg_list_size(ima.per_port_flow_id_lists[1]);
    for (i = 0; i < 3; i++)
        if (ima.per_port_flow_id_lists[i] != OPC_NIL)
            {
            op_prg_list_free(ima.per_port_flow_id_lists[i]);
            op_prg_mem_free(ima.per_port_flow_id_lists[i]);
            }
    op_prg_mem_free(ima.per_port_flow_id_lists);
    }

void a1_gw_probe(A1GwSeen* s, int a, int layer, int ip, int behind_ip, int lone)
    {
    Objid node = op_topo_parent(op_id_self());
    OmsT_Pr_Handle h;

    /* The walk asks the registry who is the ATM layer (:516-519) and who must not be walked
     * through (:627): one record says `layer` is "atm_layer", one says `ip` is "ip", and
     * one says `behind_ip` is an ATM layer too. */
    /* Each record is registered by a process of its own: this product's registry keeps one
     * record per process handle, where the reference's oms_pr_process_register makes a new
     * record on every call (oms_pr.ex.c:123-143). */
    h = oms_pr_process_register(node, (Objid)layer, op_pro_create("test_script_child", OPC_NIL), "a1_layer");
    oms_pr_attr_set(h, "protocol", OMSC_PR_STRING, "atm_layer", OPC_NIL);
    h = oms_pr_process_register(node, (Objid)ip, op_pro_create("test_script_child", OPC_NIL), "a1_ip");
    oms_pr_attr_set(h, "protocol", OMSC_PR_STRING, "ip", OPC_NIL);
    h = oms_pr_process_register(node, (Objid)behind_ip, op_pro_create("test_script_child", OPC_NIL), "a1_layer_behind_ip");
    oms_pr_attr_set(h, "protocol", OMSC_PR_STRING, "atm_layer", OPC_NIL);

    s->undef = OPC_INT_UNDEF;
    s->from_script = (int)ams_atm_layer_find(op_id_self());
    s->from_a = (int)ams_atm_layer_find((Objid)a);
    s->from_blocked = (int)ams_atm_layer_find((Objid)lone);
    s->from_layer_itself = (int)ams_atm_layer_find((Objid)layer);
    }

void a1_log_probe(A1LogSeen* s)
    {
    oms_atm_pvc_notif_log_init();
    oms_atm_pvc_notif_log_init();
    oms_atm_pvc_invalid_num_fields_log_write(3, 5, 17);
    oms_atm_pvc_number_of_vc_routed_log_write(10, 2);

    pnni_rte_notification_log_init();
    pnni_rte_crankback_cause_to_string(PNNIC_CRANKBACK_NO_ROUTE, s->cause_no_route);
    pnni_rte_crankback_cause_to_string(-77, s->cause_unknown);
    pnni_rte_crankback_received_log_write(41, PNNIC_CRANKBACK_DEST_UNREACHABLE);
    pnni_rte_load_bal_scheme_unsupported_log_write();
    pnni_rte_load_bal_scheme_unsupported_log_write();
    }
