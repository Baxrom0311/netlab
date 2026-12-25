/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ethernet_support.h (2823 bytes, 69 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of llm/llm_mac.pr.c.
 */
/** ethernet_support.h				**/

/****************************************/
/*      Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_ETHERNET_SUPPORT_H_INCLUDED_
#define _ETHERNET_SUPPORT_H_INCLUDED_

/** Include directives.							**/
#include <opnet.h>

#if defined (__cplusplus)
extern "C" {
#endif

/*  Data structure for fields in the        */
/*  ethernet packet.                        */
typedef struct
    {
    OpT_Int64       dst_addr;
    OpT_Int64       src_addr;
    int         	type;
    int         	fcs;
    int         	last_sent_mac_id;
	double			submit_time;
	} EthT_Frame_Fields;

/*			Function Prototypes				*/
EthT_Frame_Fields*	ethernet_mac_pk_fdstruct_create (void);
EthT_Frame_Fields*	ethernet_mac_pk_fdstruct_copy (EthT_Frame_Fields* pk_fd_ptr);
void				ethernet_mac_pk_fdstruct_destroy (EthT_Frame_Fields* pk_fdstruct_ptr);
void				ethernet_mac_pk_fields_pkprint (void* structure_ptr, PrgT_List* output_list);
Boolean             ethernet_mac_hub_opt_sim_attr_get (Boolean trace_active);

/* Function Prototypes for notification logging	*/
void        ethernet_notification_log_init (void);
void		ethernet_invalid_link_rate_log_write (void);
void		ethernet_10Gbps_force_fdx_mode_log_write (void);
void		ethernet_10Gbps_hub_connectivity_log_write (void);
void        ethernet_hub_op_mode_mismatch_log_write (void);
void        ethernet_direct_op_mode_mismatch_log_write (void);
void        ethernet_attempt_limit_exceeded_log_write (SimT_Pk_Id pkt_id);
void        ethernet_pkt_insertion_fail_log_write (SimT_Pk_Id pkt_id);
void		ethernet_dropped_large_pkt_log_write (void);
void        ethernet_single_ethgen_node (Objid subnet_objid, Objid node_objid);
void		ethernet_hub_llm_log_write (Objid hub_objid, Objid llm_objid);
void		ethernet_hub_sitl_log_write (Objid hub_objid, Objid sitl_objid);
void		ethernet_mac_sitl_operational_change_log_write (Objid mac_objid, Objid sitl_objid);
void		ethernet_mac_invalid_neighbor_log_write (Objid mac_objid, Objid nbr_objid);
void		ethernet_mac_invalid_mac_log_write (Objid mac_objid, Objid nbr_objid);
void		ethernet_hub_concat_log_write (Objid hub_objid, Objid neighbor_hub_objid);
void		ethernet_propdel_warn_log_write (Objid hub_objid);
void		ethernet_nohub_propdel_warn_log_write (Objid link_objid);
void        ethernet_sim_terminate (void);
void		ethernet_dest_station_warn_log_write (Objid node_objid);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _ETHERNET_SUPPORT_H_INCLUDED_ */
