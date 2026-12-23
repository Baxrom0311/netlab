/* PROVENANCE: ours. What ams_atm_layer_v3, ams_atm_trans_v3 and ams_atm_sw_v3 do to a cell's
 * header, driven from a process. Line numbers are of the copies under ref/src. */
#include <opnet.h>
#include <ams_pk_support.h>
#include <ams_atm_interfaces_v3.h>
#include <ams_atm_api.h>
#include <oms_pr.h>

#include "atm_models_c_probe.h"

void am_cell_probe(AmCellSeen* s)
{
    Packet* cell;
    Packet* copy;
    AtmT_Cell_Header_Fields* fd;
    AtmT_Cell_Header_Fields* again;
    AtmT_Cell_Header_Fields* cfd;
    AtmT_Cell_Header_Fields* got = OPC_NIL;

    /* ams_atm_layer_v3.pr.c:1412: a fresh cell, its header not set yet. */
    cell = op_pk_create_fmt (AMSC_ATM_PKF_CELL);
    s->created = (cell != OPC_NIL);
    if (cell == OPC_NIL)
        return;
    s->fresh_bits = (int) op_pk_total_size_get (cell);

    /* :1424-1431: the header filled in, then handed to the packet in the struct form. */
    fd = ams_atm_cell_fdstruct_create ();
    fd->VPI = 5;
    fd->VCI = 33;
    fd->port = 2;
    fd->PT = 0;
    fd->call_ref = 17;
    s->set_rc = (op_pk_nfd_set (cell, "header fields", fd, ams_atm_cell_fdstruct_copy,
                                ams_atm_cell_fdstruct_destroy, sizeof (AtmT_Cell_Header_Fields))
                 == OPC_COMPCODE_SUCCESS);
    s->set_bits = (int) op_pk_total_size_get (cell);

    /* ams_atm_trans_v3.pr.c:906 and :454-455: read the header and translate it in place. */
    s->access_rc = (op_pk_nfd_access (cell, "header fields", &again) == OPC_COMPCODE_SUCCESS);
    s->access_same = (again == fd);
    again->VPI = 7;
    s->after_write_vpi = fd->VPI;

    /* A copy made now carries the translated VPI; a write to the original after it does not
     * reach the copy. */
    copy = op_pk_copy (cell);
    again->VCI = 44;
    op_pk_nfd_access (copy, "header fields", &cfd);
    s->copy_vpi = cfd->VPI;
    s->copy_vci = cfd->VCI;
    s->copy_call_ref = cfd->call_ref;

    /* The get form hands back a copy the caller owns and takes the field out of the packet. */
    s->get_rc = (op_pk_nfd_get (cell, "header fields", &got) == OPC_COMPCODE_SUCCESS);
    if (got != OPC_NIL)
        {
        s->get_vpi = got->VPI;
        s->orig_vpi = got->VPI;
        s->orig_vci = got->VCI;
        s->orig_port = got->port;
        ams_atm_cell_fdstruct_destroy (got);
        }
    s->bits_after_get = (int) op_pk_total_size_get (cell);
    s->access_after_get_rc = (op_pk_nfd_access (cell, "header fields", &again) == OPC_COMPCODE_SUCCESS);

    op_pk_destroy (copy);
    op_pk_destroy (cell);
}

static int ok (Compcode rc)
{
    return rc == OPC_COMPCODE_SUCCESS ? 1 : (rc == OPC_COMPCODE_FAILURE ? 0 : -1);
}

void am_selfdesc_probe(AmSelfdescSeen* s)
{
    Objid node = op_topo_parent (op_id_self ());
    OpT_Sim_Selfdesc_Characteristic_Type type;
    char keep[8] = "keep";

    /* ams_atm_layer_v3.pr.c:254-255. */
    type = -1;
    s->vendor_rc = ok (op_ima_obj_selfdesc_characteristic_get (node, "Vendor", sizeof (s->vendor), s->vendor, &type));
    s->vendor_type = type;
    /* ospf/ospf_lsa_v3.ex.c:294 asks in lower case. */
    type = -1;
    s->lower_rc = ok (op_ima_obj_selfdesc_characteristic_get (node, "vendor", 20, s->lower, &type));
    s->lower_type = type;
    /* ip/ip_dispatch.pr.c:915. */
    type = -1;
    s->mtype_rc = ok (op_ima_obj_selfdesc_characteristic_get (node, "machine type", 64, s->mtype, &type));
    s->mtype_type = type;
    /* ip/ip_dispatch.pr.c:912: no node model in the library carries it. */
    type = -7;
    s->missing_rc = ok (op_ima_obj_selfdesc_characteristic_get (node, "System Object ID", sizeof (keep), keep, &type));
    s->missing_type = type;
    s->missing_buffer_kept = (strcmp (keep, "keep") == 0);
}

/* The stand-in for call control's PVC cross-connect. Reference line numbers are of
 * atm/ams_atm_call_control.pr.c, which is not ported; what it does that this does not is listed at
 * the end. The hard-PVX loop (:2930-3200) is reduced to the one transit case it runs here, and the
 * incoming half is ams_atm_call_control_spvc_port_conf (:1187-1364), transliterated. */
static AtmT_Connection_Handle am_pvc_out_half(AtmT_ATM_State* atm_state_ptr, int in_port, int in_vpi, int in_vci,
    int out_port, int out_vci, AmsT_Traf_Contract* traf_cont_ptr, AmsT_QoS_Parms* qos_parms_ptr, AmPvcSeen* s)
{
    const int outg_vpi = AMSC_ATM_DEFAULT_VPI;
    AtmT_VC_Desc* vc_desc_ptr = OPC_NIL;
    AtmT_Call_Desc* call_desc_ptr;
    AtmT_Connection_Handle atm_connection_handle;
    Boolean vp_supported;

    /* :2938-2957: a hop creates the outgoing VC, rev_dir_flag FALSE, the VP checked first because
     * outg_vpi is the default VP. */
    vp_supported = ams_atm_vp_supports_traffic (atm_state_ptr, out_port, outg_vpi, traf_cont_ptr, qos_parms_ptr,
        AMSC_QOS_CLASS_UBR, OPC_FALSE);
    if (vp_supported)
        vc_desc_ptr = ams_atm_vp_vc_alloc (atm_state_ptr, out_port, outg_vpi, out_vci, AMSC_QOS_CLASS_UBR,
            traf_cont_ptr, qos_parms_ptr, OPC_FALSE);
    s->port_count = atm_state_ptr->port_data.port_count;
    s->out_vp_count = (out_port < s->port_count) ? atm_state_ptr->port_data.port_array [out_port].vp_data.vp_count : -1;
    s->out_vp_supported = (vp_supported != OPC_FALSE);
    s->out_vc_allocated = (vc_desc_ptr != OPC_NIL);
    if (vc_desc_ptr == OPC_NIL)
        return OPC_NIL;
    /* :2971 */
    ams_atm_port_call_count_increment (atm_state_ptr, out_port);
    /* :3025-3028 */
    atm_connection_handle = ams_atm_conn_handle_create (OPC_NIL);
    call_desc_ptr = ams_atm_call_add (atm_state_ptr->call_mapping, AMSC_ATM_CALL_REF_NONE);
    /* :3030-3041 */
    call_desc_ptr->status = AMSC_ATM_CALL_STATUS_ACTIVE;
    call_desc_ptr->qos_parms_ptr = qos_parms_ptr;
    call_desc_ptr->traf_contract_ptr = traf_cont_ptr;
    call_desc_ptr->to_dest_port = out_port;
    call_desc_ptr->to_dest_vpi = outg_vpi;
    call_desc_ptr->to_dest_vci = out_vci;
    call_desc_ptr->to_src_port = in_port;
    call_desc_ptr->to_src_vpi = in_vpi;
    call_desc_ptr->to_src_vci = in_vci;
    call_desc_ptr->qos_desc.the_class = AMSC_QOS_CLASS_UBR;
    /* :3043-3047, pvx_type 0 */
    call_desc_ptr->conn_type = AtmC_Conn_Type_PVC;
    atm_connection_handle->conn_type = AtmC_Conn_Type_PVC;
    /* :3054-3057 */
    atm_connection_handle->aal_type = 0;
    atm_connection_handle->qos_params_ptr = qos_parms_ptr;
    atm_connection_handle->traffic_contract_ptr = traf_cont_ptr;
    atm_connection_handle->conn_stat_handles_ptr = OPC_NIL;
    /* :3069-3073, and :3081-3086 for a node that is not the destination */
    atm_connection_handle->port_value = out_port;
    atm_connection_handle->vpi_value = outg_vpi;
    atm_connection_handle->vci_value = out_vci;
    atm_connection_handle->qos_class = AMSC_QOS_CLASS_UBR;
    atm_connection_handle->conn_status = AtmC_Conn_Status_Established;
    /* :3177-3183, a transit node */
    vc_desc_ptr->forward_flag = OPC_TRUE;
    vc_desc_ptr->next_output_port = in_port;
    vc_desc_ptr->next_output_vpi = in_vpi;
    vc_desc_ptr->next_output_vci = in_vci;
    /* :3186-3198 */
    call_desc_ptr->vc_handle_ptr = op_ici_create ("ams_atm_handle");
    if (call_desc_ptr->vc_handle_ptr == OPC_NIL ||
        op_ici_attr_set (call_desc_ptr->vc_handle_ptr, "call desc pointer", call_desc_ptr) == OPC_COMPCODE_FAILURE)
        op_sim_end ("Unable to create or initialize AAL handle ICI.", "", "", "");
    ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_VC_HANDLE_ICIPTR, call_desc_ptr->vc_handle_ptr);
    vc_desc_ptr->connection_handle = atm_connection_handle;
    vc_desc_ptr->call_desc_ptr = call_desc_ptr;
    return atm_connection_handle;
}

static void am_pvc_in_half(AtmT_ATM_State* atm_state_ptr, AtmT_Connection_Handle atm_conn_hndl, char* port_name,
    int vpi_value, int vci_value, Boolean rev_dir_flag, AmPvcSeen* s)
{
    AtmT_Connection_Handle atm_connection_handle;
    AtmT_Call_Desc* call_desc_ptr;
    AtmT_VC_Desc* vc_desc_ptr = OPC_NIL;
    int port_num, other_call_ref;
    Boolean vp_supported = OPC_FALSE;

    /* :1209-1220 */
    port_num = ams_atm_obtain_int_port_from_port_name (atm_state_ptr, port_name);
    if ((port_num > atm_state_ptr->in_stream_map.stream_count) || (port_num < 0))
        return;
    if (port_num == atm_conn_hndl->port_value)
        return;
    /* :1227-1231 */
    s->in_vp_was_free = (ams_atm_vp_is_free (atm_state_ptr, port_num, vpi_value) == OPC_TRUE);
    if (s->in_vp_was_free)
        {
        (void) ams_atm_vp_alloc (atm_state_ptr, port_num, vpi_value, atm_conn_hndl->qos_class,
            atm_conn_hndl->traffic_contract_ptr, atm_conn_hndl->qos_params_ptr, rev_dir_flag);
        s->in_vp_allocated = (ams_atm_vp_is_free (atm_state_ptr, port_num, vpi_value) == OPC_FALSE);
        }
    /* :1234-1246 */
    s->in_vc_was_free = (ams_atm_vp_vc_is_free (atm_state_ptr, port_num, vpi_value, vci_value, &other_call_ref) == OPC_TRUE);
    if (s->in_vc_was_free)
        {
        vp_supported = ams_atm_vp_supports_traffic (atm_state_ptr, port_num, vpi_value, atm_conn_hndl->traffic_contract_ptr,
            atm_conn_hndl->qos_params_ptr, atm_conn_hndl->qos_class, rev_dir_flag);
        s->in_vp_supported = (vp_supported == OPC_TRUE);
        if (vp_supported)
            vc_desc_ptr = ams_atm_vp_vc_alloc (atm_state_ptr, port_num, vpi_value, vci_value, atm_conn_hndl->qos_class,
                atm_conn_hndl->traffic_contract_ptr, atm_conn_hndl->qos_params_ptr, rev_dir_flag);
        }
    /* :1251-1260 */
    if (vc_desc_ptr == OPC_NIL)
        {
        ams_atm_duplicate_vc_log_write (vpi_value, vci_value, ams_atm_obtain_port_name_from_int_port (atm_state_ptr, port_num),
            atm_conn_hndl->traffic_contract_ptr->connection_name, atm_conn_hndl->conn_type, atm_conn_hndl->qos_class);
        return;
        }
    s->in_vc_allocated = 1;
    /* :1263 */
    ams_atm_port_call_count_increment (atm_state_ptr, port_num);
    /* :1266, our process is not call control and has no neighbour data */
    atm_connection_handle = ams_atm_conn_handle_create (OPC_NIL);
    /* :1269-1274 */
    call_desc_ptr = ams_atm_call_add (atm_state_ptr->call_mapping, AMSC_ATM_CALL_REF_NONE);
    call_desc_ptr->status = AMSC_ATM_CALL_STATUS_ACTIVE;
    call_desc_ptr->qos_parms_ptr = atm_conn_hndl->qos_params_ptr;
    call_desc_ptr->traf_contract_ptr = atm_conn_hndl->traffic_contract_ptr;
    call_desc_ptr->qos_desc.the_class = atm_conn_hndl->qos_class;
    if (rev_dir_flag == AMSC_DIR_FORWARD)
        {
        /* :1279-1291 */
        call_desc_ptr->to_dest_port = atm_conn_hndl->port_value;
        call_desc_ptr->to_dest_vpi = atm_conn_hndl->vpi_value;
        call_desc_ptr->to_dest_vci = atm_conn_hndl->vci_value;
        call_desc_ptr->to_src_port = port_num;
        call_desc_ptr->to_src_vpi = vpi_value;
        call_desc_ptr->to_src_vci = vci_value;
        vc_desc_ptr->next_output_port = atm_conn_hndl->port_value;
        vc_desc_ptr->next_output_vpi = atm_conn_hndl->vpi_value;
        vc_desc_ptr->next_output_vci = atm_conn_hndl->vci_value;
        vc_desc_ptr->forward_flag = OPC_TRUE;
        atm_connection_handle->port_value = port_num;
        atm_connection_handle->vpi_value = vpi_value;
        atm_connection_handle->vci_value = vci_value;
        }
    else
        {
        /* :1296-1308 */
        call_desc_ptr->to_dest_port = port_num;
        call_desc_ptr->to_dest_vpi = vpi_value;
        call_desc_ptr->to_dest_vci = vci_value;
        call_desc_ptr->to_src_port = atm_conn_hndl->port_value;
        call_desc_ptr->to_src_vpi = atm_conn_hndl->vpi_value;
        call_desc_ptr->to_src_vci = atm_conn_hndl->vci_value;
        vc_desc_ptr->next_output_port = port_num;
        vc_desc_ptr->next_output_vpi = vpi_value;
        vc_desc_ptr->next_output_vci = vci_value;
        vc_desc_ptr->forward_flag = OPC_TRUE;
        atm_connection_handle->port_value = atm_conn_hndl->port_value;
        atm_connection_handle->vpi_value = atm_conn_hndl->vpi_value;
        atm_connection_handle->vci_value = atm_conn_hndl->vci_value;
        }
    /* :1321-1325, a hard PVC */
    call_desc_ptr->conn_type = AtmC_Conn_Type_PVC;
    atm_connection_handle->conn_type = AtmC_Conn_Type_PVC;
    /* :1326-1334 */
    atm_connection_handle->aal_type = atm_conn_hndl->aal_type;
    atm_connection_handle->qos_params_ptr = atm_conn_hndl->qos_params_ptr;
    atm_connection_handle->traffic_contract_ptr = atm_conn_hndl->traffic_contract_ptr;
    atm_connection_handle->conn_stat_handles_ptr = OPC_NIL;
    atm_connection_handle->qos_class = atm_conn_hndl->qos_class;
    atm_connection_handle->conn_status = AtmC_Conn_Status_Established;
    /* :1347-1359 */
    call_desc_ptr->vc_handle_ptr = op_ici_create ("ams_atm_handle");
    if (call_desc_ptr->vc_handle_ptr == OPC_NIL ||
        op_ici_attr_set (call_desc_ptr->vc_handle_ptr, "call desc pointer", call_desc_ptr) == OPC_COMPCODE_FAILURE)
        op_sim_end ("Unable to create or initialize AAL handle ICI.", "", "", "");
    ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_VC_HANDLE_ICIPTR, call_desc_ptr->vc_handle_ptr);
    vc_desc_ptr->connection_handle = atm_connection_handle;
    vc_desc_ptr->call_desc_ptr = call_desc_ptr;
}

void am_pvc_crossconnect(const char* in_port_name_cfg, int in_vpi, int in_vci, const char* out_port_name_cfg, int out_vci, double pcr, AmPvcSeen* s)
{
    int in_port, out_port;
    AtmT_ATM_State* atm_state_ptr;
    AmsT_Traf_Contract* traf_cont_ptr;
    AmsT_QoS_Parms* qos_parms_ptr;
    AtmT_Connection_Handle out_hndl;
    AtmT_Port_Desc* pdesc;
    AtmT_VC_Desc* vc;
    char* in_port_name;

    atm_state_ptr = ams_atm_state_info_get (op_id_self ());
    s->state_found = (atm_state_ptr != OPC_NIL);
    if (atm_state_ptr == OPC_NIL)
        return;
    /* :2755-2756: the hard-PVX row names its ports; the VC tables are indexed by the switch's own
     * port numbering, which is not the port name's. */
    out_port = ams_atm_obtain_int_port_from_port_name (atm_state_ptr, (char*) out_port_name_cfg);
    in_port = ams_atm_obtain_int_port_from_port_name (atm_state_ptr, (char*) in_port_name_cfg);
    s->in_port = in_port;
    s->out_port = out_port;
    /* :2759-2770 log and skip a row whose port is not found; this refuses it instead. */
    if (in_port < 0 || out_port < 0)
        return;
    /* The contract and QoS parameters the hard-PVX table would give (:2800-2830 read them from the
     * ATM PVC configuration); here one UBR contract, the same in both directions. */
    traf_cont_ptr = (AmsT_Traf_Contract*) op_prg_mem_alloc (sizeof (AmsT_Traf_Contract));
    memset (traf_cont_ptr, 0, sizeof (AmsT_Traf_Contract));
    traf_cont_ptr->calling_ctd.src_traf_desc.pcr = pcr;
    traf_cont_ptr->called_ctd.src_traf_desc.pcr = pcr;
    traf_cont_ptr->pvc_connection = AmsC_Conn_PVC_Not_Set;
    traf_cont_ptr->connection_name = (char*) "pvc";
    traf_cont_ptr->vc_objid = OPC_OBJID_INVALID;
    qos_parms_ptr = (AmsT_QoS_Parms*) op_prg_mem_alloc (sizeof (AmsT_QoS_Parms));
    /* A PVC row whose QoS fields say "default" (atm_spvx_conf.pr.c:1163-1228), for UBR
     * (oms_atm_pvx_conf_obtain_default_ppCDV/_maxCTD/_CLR, :1708-1840). */
    qos_parms_ptr->in_ppCDV = qos_parms_ptr->out_ppCDV = 1000.0;
    qos_parms_ptr->in_maxCTD = qos_parms_ptr->out_maxCTD = 5000.0;
    qos_parms_ptr->in_CLR = qos_parms_ptr->out_CLR = 1.0E-05;

    out_hndl = am_pvc_out_half (atm_state_ptr, in_port, in_vpi, in_vci, out_port, out_vci, traf_cont_ptr, qos_parms_ptr, s);
    if (out_hndl == OPC_NIL)
        return;
    /* :3206-3209: the incoming port, named as the hard-PVX table names it. */
    in_port_name = ams_atm_obtain_port_name_from_int_port (atm_state_ptr, in_port);
    am_pvc_in_half (atm_state_ptr, out_hndl, in_port_name, in_vpi, in_vci, AMSC_DIR_FORWARD, s);

    pdesc = &atm_state_ptr->port_data.port_array [in_port];
    vc = pdesc->vp_data.vp_array [in_vpi].vc_array [in_vci];
    if (vc != OPC_NIL)
        {
        s->in_next_port = vc->next_output_port;
        s->in_next_vpi = vc->next_output_vpi;
        s->in_next_vci = vc->next_output_vci;
        s->in_forward = vc->forward_flag;
        s->in_conn_type = vc->call_desc_ptr ? (int) vc->call_desc_ptr->conn_type : -1;
        s->in_call_status = vc->call_desc_ptr ? vc->call_desc_ptr->status : -1;
        }
    pdesc = &atm_state_ptr->port_data.port_array [out_port];
    vc = pdesc->vp_data.vp_array [AMSC_ATM_DEFAULT_VPI].vc_array [out_vci];
    if (vc != OPC_NIL)
        {
        s->out_next_port = vc->next_output_port;
        s->out_next_vpi = vc->next_output_vpi;
        s->out_next_vci = vc->next_output_vci;
        s->out_forward = vc->forward_flag;
        s->out_conn_type = vc->call_desc_ptr ? (int) vc->call_desc_ptr->conn_type : -1;
        }
    s->in_port_calls = atm_state_ptr->port_data.port_array [in_port].current_call_count;
    s->out_port_calls = atm_state_ptr->port_data.port_array [out_port].current_call_count;
}

void am_end_register(int atm_address)
{
    AtmT_ATM_State* st = (AtmT_ATM_State*) op_prg_mem_alloc (sizeof (AtmT_ATM_State));
    OmsT_Pr_Handle h;

    memset (st, 0, sizeof (AtmT_ATM_State));
    st->atm_address = atm_address;
    /* As the layer registers itself, ams_atm_layer_v3.pr.c:867-878. */
    h = oms_pr_process_register (op_topo_parent (op_id_self ()), op_id_self (), op_pro_self (), "test_atm_end");
    oms_pr_attr_set (h, "protocol", OMSC_PR_STRING, AMSC_MOD_PROTO_ATM_LAYER, "atm_state", OMSC_PR_POINTER, st, OPC_NIL);
}

void am_end_send_cell(int vpi, int vci)
{
    Packet* cell = op_pk_create_fmt (AMSC_ATM_PKF_CELL);
    AtmT_Cell_Header_Fields* fd = ams_atm_cell_fdstruct_create ();

    fd->VPI = vpi;
    fd->VCI = vci;
    fd->PT = 0;
    fd->CLP = 0;
    fd->port = 0;
    op_pk_nfd_set (cell, "header fields", fd, ams_atm_cell_fdstruct_copy, ams_atm_cell_fdstruct_destroy,
                   sizeof (AtmT_Cell_Header_Fields));
    op_pk_send (cell, 0);
}

int am_end_take(int strm, int* vpi, int* vci)
{
    Packet* cell = op_pk_get (strm);
    AtmT_Cell_Header_Fields* fd = OPC_NIL;

    if (cell == OPC_NIL)
        return 0;
    if (op_pk_nfd_access (cell, "header fields", &fd) != OPC_COMPCODE_SUCCESS || fd == OPC_NIL)
        {
        op_pk_destroy (cell);
        return -1;
        }
    *vpi = fd->VPI;
    *vci = fd->VCI;
    op_pk_destroy (cell);
    return 1;
}
