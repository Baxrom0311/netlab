/* See tier4_c_probe.h for why this is C. PROVENANCE: ours; nothing here is copied from the
 * reference. Line numbers cite ref/src/ip_mcast_support.ex.c and ref/src/umts_gtp_support.ex.c
 * (a few lines ahead of the reference's own, for the provenance header). */
#include <opnet.h>
#include <ip_addr_v4.h>
#include <ip_rte_support.h>
#include <ip_mcast_support.h>
#include <oms_pr.h>
#include <umts_gtp_support.h>
#include <string.h>

#include "tier4_c_probe.h"

/* umts_gtp_support.ex.c:29 defines it and no header declares it; the reference's own users
 * reach it with an extern of their own, as here. */
extern PrgT_String_Hash_Table* hlr_dbase_hash_table;

void t4_mcast_probe(T4McastSeen* s)
    {
    IpT_Rte_Module_Data md;
    InetT_Address g1, g2, host;

    memset(&md, 0, sizeof md);
    md.mcast_addr_list_ptr = op_prg_list_create();
    g1 = inet_address_create("224.1.2.3", InetC_Addr_Family_v4);
    g2 = inet_address_create("239.0.0.9", InetC_Addr_Family_v4);
    host = inet_address_create("10.0.0.1", InetC_Addr_Family_v4);

    s->before = inet_address_multicast_accept(&md, g1, 2, 5000) == OPC_TRUE;
    Inet_Address_Multicast_Register(g1, 2, 5000, &md);
    Inet_Address_Multicast_Register(g2, IP_MCAST_ALL_INTFS, 6000, &md);
    s->size_after_two = op_prg_list_size(md.mcast_addr_list_ptr);
    /* :50-53 registering what is already there adds nothing. */
    Inet_Address_Multicast_Register(g1, 2, 5000, &md);
    s->size_after_duplicate = op_prg_list_size(md.mcast_addr_list_ptr);
    /* :38-47 a unicast address is refused. */
    Inet_Address_Multicast_Register(host, 2, 5000, &md);
    s->size_after_unicast = op_prg_list_size(md.mcast_addr_list_ptr);
    s->unicast = inet_address_multicast_accept(&md, host, 2, 5000) == OPC_TRUE;
    /* :88-93 the three-way match: the port matches or the QUESTION has no port; the interface
     * matches or the ENTRY is for all interfaces; the group matches. */
    s->exact = inet_address_multicast_accept(&md, g1, 2, 5000) == OPC_TRUE;
    s->other_port = inet_address_multicast_accept(&md, g1, 2, 5001) == OPC_TRUE;
    s->any_port = inet_mcast_dest_addr_is_local(md.mcast_addr_list_ptr, g1, 2) == OPC_TRUE;
    s->other_intf = inet_address_multicast_accept(&md, g1, 3, 5000) == OPC_TRUE;
    s->all_intfs_entry = inet_address_multicast_accept(&md, g2, 7, 6000) == OPC_TRUE;
    /* :160-181 deleting needs the interface to match exactly: (g2, 7) is not the entry that was
     * registered for all interfaces, so nothing goes. */
    Inet_Address_Multicast_Deregister(g2, 7, 6000, &md);
    s->wrong_delete_kept = inet_address_multicast_accept(&md, g2, 7, 6000) == OPC_TRUE;
    Inet_Address_Multicast_Deregister(g1, 2, 5000, &md);
    s->after_delete = inet_address_multicast_accept(&md, g1, 2, 5000) == OPC_TRUE;
    Inet_Address_Multicast_Deregister(g2, IP_MCAST_ALL_INTFS, 6000, &md);
    s->size_end = op_prg_list_size(md.mcast_addr_list_ptr);
    op_prg_mem_free(md.mcast_addr_list_ptr);
    }

void t4_gtp_probe(T4GtpSeen* s)
    {
    static int record = 1;
    IpT_Rte_Module_Data md;
    Objid self, node;
    OmsT_Pr_Handle h;
    UmtsT_Gtp_Iface_Info* info;
    void* old = OPC_NIL;

    memset(&md, 0, sizeof md);
    self = op_id_self();
    node = op_topo_parent(self);
    s->self = (int)self;
    s->invalid_objid = (int)OPC_OBJID_INVALID;
    s->strm_constant = UMTSC_GTP_FROM_IP_STRM;
    md.node_id = node;
    /* :56-76 no process on the node has registered umts_protocol "gtp" as a GGSN. */
    s->before = (int)umts_gtp_support_ggsn_discover(node);
    umts_gtp_support_ggsn_init(&md);
    s->info_nil_before = md.gtp_info_ptr == OPC_NIL;
    /* Register one with the attribute :72 reads back, "module id". */
    h = oms_pr_process_register(node, self, op_pro_self(), "t4_gtp");
    oms_pr_attr_set(h, "umts_protocol", OMSC_PR_STRING, "gtp", "gtp_node_type", OMSC_PR_NUMBER,
        (double)UmtsC_Gtp_Ggsn, "module id", OMSC_PR_OBJID, self, OPC_NIL);
    s->after = (int)umts_gtp_support_ggsn_discover(node);
    umts_gtp_support_ggsn_init(&md);
    s->info_set_after = md.gtp_info_ptr != OPC_NIL;
    s->info_objid = -1;
    if (md.gtp_info_ptr != OPC_NIL)
        {
        s->info_objid = (int)md.gtp_info_ptr->gtp_objid;
        op_prg_mem_free(md.gtp_info_ptr);
        }
    /* :203-216 the information field of the interface ICI is a plain record of its arguments. */
    info = umts_gtp_support_iface_ici_infromation_field_create(11, 22, 3, 4);
    s->rem = (int)info->rem_addr;
    s->dest = (int)info->dest_addr;
    s->tos = info->tos_type;
    s->msg = info->msg;
    op_prg_mem_free(info);
    /* :259-275 the HLR is a string hash keyed by the address printed as an unsigned decimal. */
    if (hlr_dbase_hash_table == OPC_NIL)
        hlr_dbase_hash_table = prg_string_hash_table_create(16, 16);
    prg_string_hash_table_item_insert(hlr_dbase_hash_table, "167772161", &record, &old);
    s->hlr_known = umts_gtp_support_hlr_entry_find((IpT_Address)0x0A000001u) == OPC_TRUE;
    s->hlr_unknown = umts_gtp_support_hlr_entry_find((IpT_Address)0x0A000002u) == OPC_TRUE;
    /* :278-285 a PDU goes to the GTP module on stream UMTSC_GTP_FROM_IP_STRM (10). */
    umts_gtp_support_gtp_pdu_send(op_pk_create_fmt("t4_gtp_pdu"), self);
    }
