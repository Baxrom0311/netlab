/* PROVENANCE: ours. What ams_atm_layer_v3, ams_atm_trans_v3 and ams_atm_sw_v3 do to a cell's
 * header, driven from a process. Line numbers are of the copies under ref/src. */
#include <opnet.h>
#include <ams_pk_support.h>
#include <ams_atm_interfaces_v3.h>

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
