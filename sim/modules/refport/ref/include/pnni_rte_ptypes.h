/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/pnni_rte_ptypes.h (8525 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of the ATM family's support tier (sim/tools/opnet/census/atm_closure.py).
 */
/****************************************/
/*      Copyright (c) 1987-2008       */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/


/* pnni_rte_ptypes.h */

#ifndef _PNNI_RTE_PTYPES_H
#define _PNNI_RTE_PTYPES_H


#ifndef PNNIC_EXPORT
#define PNNIC_EXPORT
#endif

#include <opnet.h>
#include <ams_interfaces_v2.h>
#include <ams_atm_interfaces_v3.h>
#include <oms_pr.h>

#include <pnni.h>
#include <pnni_nbr_fsm.h>
#include <pnni_rte_dtypes.h>
#include <pnni_rte_djk_dtypes.h>
#include <pnni_sig_support_dtypes.h>

#if defined (__cplusplus)
extern "C" {
#endif

                        /********* 	Procedure declarations 	**********/
						/**											**/
                        /** Includes declaration of functions   	**/
                        /** defined in the following external   	**/
                        /** files.                              	**/
                        /**     1. pnni_rte_support.ex.c        	**/
                        /**     2. pnni_rte_djk.ex.c 				**/
                        /**     3. pnni_sig_support.ex.c			**/
                        /**     3. pnni_rte_notif_log_support.ex.c	**/
						/**											**/
                        /*********************************************/

/* ---------------------------------------------------- */
/* Function prototypes for the pnni_rte_support.ex.c 	*/
/* file. Used to obtain reference to global variables.  */
/* ---------------------------------------------------- */
PNNIC_EXPORT Topology* 					pnni_rte_support_topology_map_get (void);
PNNIC_EXPORT List* 						pnni_rte_support_failed_links_list_get (void);
PNNIC_EXPORT PrgT_String_Hash_Table* 	pnni_rte_support_tdb_htable_get (void);
PNNIC_EXPORT PrgT_String_Hash_Table*	pnni_rte_support_pgl_prio_htable_get (void);
PNNIC_EXPORT void						pnni_rte_routing_protocol_set (AmsT_Rte_Protocol);
PNNIC_EXPORT AmsT_Rte_Protocol			pnni_rte_routing_protocol_get (void);
PNNIC_EXPORT List* 						pnni_rte_support_address_map_get (void);
PNNIC_EXPORT PrgT_String_Hash_Table*	pnni_rte_net_addr_hash_table_get (void);
PNNIC_EXPORT PnniT_RA_IG*				pnni_rte_qos_level_to_raig_convert (void*);
PNNIC_EXPORT PnniT_RA_IG*				pnni_rte_support_cmplx_node_parms_populate (Objid, int);
PNNIC_EXPORT void						pnni_rte_node_information_print (PnniT_Djk_TDB*, 
												Objid, PrgT_String_Hash_Table*);
PNNIC_EXPORT Compcode					pnni_rte_end_station_address_map_create (int, int, int,
												Objid, AtmT_QoS_Level**, Objid, PnniT_Rte_Type);
PNNIC_EXPORT PnniT_End_Stn_Info*		pnni_rte_end_station_address_map_find (int);
PNNIC_EXPORT PnniT_Link_Condition 		pnni_rte_link_status_find (Objid);
PNNIC_EXPORT void 						pnni_rte_destination_nni_node_info_set (int, int, Objid, 
												char*, char*, PnniT_DTL**);
PNNIC_EXPORT AtmT_ATM_State* 			pnni_rte_nbr_node_atm_state_discover (int, Objid);
PNNIC_EXPORT int 						pnni_rte_nbr_port_id_find (AtmT_ATM_State*, Objid, Objid);
PNNIC_EXPORT List*						pnni_rte_raig_set (AtmT_QoS_Level** qos_level_aptr);
PNNIC_EXPORT List*						pnni_rte_raig_alloc (AtmT_QoS_Level** qos_level_aptr);
PNNIC_EXPORT int						pnni_rte_load_bal_scheme_get (Objid pnni_params_objid, Boolean log_err);


/* ---------------------------------------------------- */
/* Function prototypes for the pnni_rte_djk.ex.c file	*/
/* Used to compute shortest path using DJK algorithm.	*/
/* ---------------------------------------------------- */
PNNIC_EXPORT void			pnni_rte_djk_shortest_paths_calc (PnniT_Djk_TDB_Record *, int, int, 
												  AmsT_Traf_Parms*, AmsT_QoS_Parms*);
PNNIC_EXPORT void			pnni_rte_djk_path_list_calc (List *, PnniT_Djk_TDB_Record*,
                                             PnniT_Djk_TDB_Record *, 
											 PnniT_Djk_Vertex*, int, int, char*, 
											 AmsT_Traf_Parms*, AmsT_QoS_Parms*);

PNNIC_EXPORT Compcode		pnni_rte_djk_ancestor_check (char*, char*, PnniT_Djk_TDB*);

PNNIC_EXPORT void 			pnni_rte_djk_edge_params_get (PnniT_Djk_Edge* edge_ptr, 
													  List* level_lptr, int column_index);
PNNIC_EXPORT Compcode 		pnni_rte_djk_supported_category_check (List* level_lptr, int qos_class);
PNNIC_EXPORT PnniT_Djk_Edge*	pnni_rte_edge_mem_alloc (void);
PNNIC_EXPORT void 			pnni_rte_djk_spt_destroy (PrgT_String_Hash_Table*);
PNNIC_EXPORT void			pnni_rte_djk_edge_mem_free (PnniT_Djk_Edge*);


/* --------------------------------------------------------	*/
/* Function prototypes for the pnni_sig_support.ex.c file.	*/
/* Used for DTL generation and processing.					*/
/* --------------------------------------------------------	*/
/* Functions used for DTL construction 	*/
PNNIC_EXPORT Compcode        pnni_sig_nni_to_nni_route_find (int, int, Objid, int, int,
									  AmsT_Traf_Parms*, AmsT_QoS_Parms*, PnniT_DTL**);

PNNIC_EXPORT Compcode        pnni_sig_nni_to_uni_route_find (int, int, Objid, int, int,
									  AmsT_Traf_Parms*, AmsT_QoS_Parms*, PnniT_DTL**);

PNNIC_EXPORT Compcode        pnni_sig_nni_route_find (int, int, Objid, int, int, AmsT_Traf_Parms*,
				  					AmsT_QoS_Parms*, PnniT_DTL**, int, int, PnniT_Crankback_IE*);

PNNIC_EXPORT Compcode		 pnni_sig_route_find (int, int, Objid, int, int, AmsT_Traf_Parms*, 
									AmsT_QoS_Parms*, PnniT_DTL**, int, int, PnniT_Crankback_IE*);

PNNIC_EXPORT Compcode        pnni_sig_svcc_route_find (int, int, Objid, int, int, AmsT_Traf_Parms*, 
									AmsT_QoS_Parms*, PnniT_DTL**, AtmT_Node_Id*, AtmT_Node_Id*);

PNNIC_EXPORT Objid			 pnni_sig_nni_node_objid_find (int);

PNNIC_EXPORT void			 pnni_sig_last_port_set (PnniT_DTL*, int);

PNNIC_EXPORT Compcode		 pnni_sig_interim_route_find (Objid, char*, char*, int, int,
                                    AmsT_Traf_Parms*, AmsT_QoS_Parms*, PnniT_DTL **, int, PnniT_Crankback_IE*);

PNNIC_EXPORT Compcode  		 pnni_sig_gcac_perform (int, int, AmsT_Traf_Parms*,Boolean, PnniT_Vertex_Data*,
									PnniT_Djk_Edge*, int);

PNNIC_EXPORT PnniT_DTL*       pnni_sig_dtl_mem_alloc (void);
PNNIC_EXPORT Compcode         pnni_sig_node_info_get (Objid, AtmT_Node_Id**, AtmT_Peer_Group_Id**);
PNNIC_EXPORT char*			pnni_sig_longest_prefix_match_dest_find (Objid, char*, Boolean, Boolean);

/* Function prototypes for DTL Processing */
PNNIC_EXPORT Compcode		 pnni_sig_process_dtl_list (Objid, PnniT_DTL*, int*, int, int, 
									AmsT_Traf_Parms*, AmsT_QoS_Parms*, PnniT_DTL_Info*, 
									PnniT_Crankback_IE*, Boolean*, Boolean);

PNNIC_EXPORT Compcode   		 pnni_sig_get_dest_phy_port (Objid node_id, int dest_flat_addr, 
											int *dest_port_ptr);

PNNIC_EXPORT void			pnni_sig_dtl_copy (PnniT_DTL** dtl_pptr, PnniT_DTL* orig_dtl_stack_ptr);
PNNIC_EXPORT void			pnni_rte_dtl_stack_destroy (PnniT_DTL* dtl_stack_to_destroy_ptr);

PNNIC_EXPORT PnniT_Link_IG*		pnni_sig_get_link_on_port (int, PnniT_Djk_TDB_Record*);

/* Function prototypes for PNNI crankback */
PNNIC_EXPORT PnniT_Crankback_IE*	pnni_sig_crankback_ie_init ();
PNNIC_EXPORT void			pnni_sig_crankback_ie_set (PnniT_Crankback_IE*, PnniC_Transit_Type, int,
								Objid, int);
PNNIC_EXPORT void			pnni_sig_obtain_link_ig_list (List*, PnniT_Djk_TDB*, PnniT_Link_Type);

PNNIC_EXPORT void	 		pnni_sig_crankback_ie_ltrace_print (PnniT_Crankback_IE*, char*);

/* --------------------------------------------------------	*/
/* Function prototypes for the pnni_rte_notif_log_support.	*/
/* external file. Used for writing notification logs.		*/
/* --------------------------------------------------------	*/
ATMC_EXPORT void        pnni_rte_notification_log_init (void);
ATMC_EXPORT void        pnni_rte_no_route_to_dest_log_write (const char * strInfo, int, AmsT_Traf_Parms*);
ATMC_EXPORT void		pnni_rte_no_optimized_route_to_dest_log_write (int, AmsT_QoS_Parms*, const char*,
																	   double, double);
ATMC_EXPORT void 		pnni_rte_gcac_failure_log_write (const char*, const char*);
ATMC_EXPORT void 		pnni_rte_dtl_build_failure_log_write (const char* msg);
PNNIC_EXPORT void 		pnni_rte_crankback_received_log_write (int, int);
PNNIC_EXPORT void		pnni_rte_crankback_log_write (const char*, int, AmsT_Traf_Parms*, int);
PNNIC_EXPORT void		pnni_rte_crankback_cause_to_string (int, char*);
PNNIC_EXPORT void		pnni_rte_hello_sim_eff_enabled_log_write (void);
PNNIC_EXPORT void		pnni_rte_load_bal_scheme_unsupported_log_write (void);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif

#endif	/* !defined _PNNI_RTE_PTYPES_H */
