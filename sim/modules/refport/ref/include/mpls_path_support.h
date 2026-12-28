/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/mpls_path_support.h (6891 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* mpls_path_support.h: 		*/
/* MPLS Model Support package  	*/
/* Path Support sub-package. 	*/

/****************************************/
/*  	  Copyright (c)  2001-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	HDR_MPLS_PATH_SUPPORT_H
#define HDR_MPLS_PATH_SUPPORT_H

#define MPLSC_EXPORT 	DLLEXPORT

/* ---- (SECTION_INCLUDE) INCLUDE FILES ---- */
#include <opnet.h>
#include <oms_path_support.h>
#include <ip_rte_support.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* ---- (SECTION_SC) SYMBOLIC CONSTANTS ---- */

typedef enum 
	{
	MplsC_Route_Dynamic,
	MplsC_Route_Explicit
	} MplsT_Route_Type;

/* ---- (SECTION_DT) DATA TYPES ---- */
typedef struct
	{
	char*					node_name;
	char*					link_name;
	IpT_Address				hop_ip_address;
	int						intf_out;
	int						label_out;
	int						intf_in;
	int						label_in;
	MplsT_Label_Operation	label_op;
	int						hop_type;
	char 				    exp_to_phb [64];	
	} MplsT_Static_Hop_Info;

typedef struct
	{
	double		bandwidth;
	double 		delay;
	int			max_hop_count;
	int			include_rc_bit_stream;		/* 32 bit stream for Include resource classes of this LSP	*/
	int			exclude_rc_bit_stream;		/* 32 bit stream for Exclude resource classes of this LSP	*/
	Boolean		include_all;				
	} MplsT_Constraint_Info;

typedef struct
	{
	char*				lsp_name;			/* Name of the LSP											*/
	IpT_Address			source_address;		/* IP Address of the Ingress LER							*/
	IpT_Address			dest_address;		/* IP Address of the Egress LER								*/
	MplsT_Lsp_Type		lsp_type;			/* LSP type E-LSP or L-LSP ?. Dynamic or Static ? 			*/ 
	double 				start_time;			/* Time at which the LSP establishment will begin			*/
											/* Used only for dynamic LSPs that are established			*/
											/* by CR-LDP or RSVP										*/
	double 				estab_start_time;	/* Time at which the LSP will be rerouted if there			*/
											/* is any change in the network and the LSP can be			*/
											/* rerouted by CR-LDP or RSVP								*/
	double 				end_time;			/* Time when LSP Will be torn down (Dynamic only) 			*/ 
	MplsT_Constraint_Info*	constraint_info_ptr;	/* Constraint Information (Dynamic Only)			*/
	double				retry_timer;		/* To re-attempt LSP establishment if the initial			*/
											/* attempt fails (dynamic only)								*/	
	int					max_attempts; 		/* Max number of attempts to setup an LSP. LSP is 			*/
											/* marked failed if  not setup within this limit 			*/
	Boolean				lsp_active;			/* Indicates the status of the LSP if it is active or no	*/
	double				fail_time;			/* The exact Time at which this LSP fails. This time will	*/
											/* be used to decide how much time does it takes to inform	*/
											/* the Ingress LSR about the Failure and how much time does	*/
											/*  it takes to recover the LSP								*/
	MplsT_Tunnel_Type	tunnel_type;		/* Tunnel can be LSP Tunnel, Bypass Tunnel or VPN Tunnel	*/	
	int					lsp_metric_type;	/* Metric for the LSP can be relative or Absolute			*/
	int					lsp_metric_value;	/* Metric for the LSP, when using IFGP shortcuts			*/
	Boolean				igp_shortcuts;		/* Boolean to store if LSP has been announced as			*/
   											/* IGP Shortcuts or no.										*/

	int					next_attempt_rte;	/* Which of the configured routes is being attempted now?	*/		
	Evhandle			retry_evhandle;		/* Retry event scheduled when sending out a label request	*/
	} MplsT_Path_Attrs;

typedef struct
	{
	char*				route_name;			/* Name of the route										*/	
	MplsT_Route_Type	route_type;			/* Specifies if this route is explicit or dynamic			*/
	int					priority;			/* Specifies the priority of the route.						*/
	List*				path_details_lptr;	/* Holds the info about all the explicit hops of the Path	*/
	}MplsT_Route_Info;

typedef struct
	{
	char*				rc_name;
	int					rc_bit_num;
	} MplsT_Rc_Info;

typedef OmsT_Path_Info			MplsT_Path_Info;
typedef MplsT_Static_Hop_Info	MplsT_Hop_Info;

#define      MPLSC_LSP_DISABLED		0
#define      MPLSC_LSP_ENABLED		1

#define 	 MPLSC_METRIC_RELATIVE	0
#define 	 MPLSC_METRIC_ABSOLUTE	1

/* ---- (SECTION_FP) FUNCTION PROTOTYPES ---- */
MPLS_EXPORT MplsT_Path_Info* 	mpls_support_lsp_info_get_from_objid (Objid lsp_objid);
MPLS_EXPORT MplsT_Path_Info* 	mpls_support_lsp_info_get_from_name (char*	lsp_name_ptr);
MPLS_EXPORT MplsT_Path_Info*	mpls_support_lsp_info_get_from_tag (const char* lsp_tag, Objid lsp_objid);
MPLSC_EXPORT List*				Mpls_Path_Support_Path_List_Get (void);
MPLSC_EXPORT Boolean 			Mpls_Path_Support_Lsp_Type_Exists (MplsT_Lsp_Type);
MPLSC_EXPORT void				Mpls_Path_Support_Lsp_Table_Init (const char*);

MPLS_EXPORT MplsT_Label_Space_Handle
mpls_label_space_handle_get (IpT_Rte_Module_Data* ip_module_data_ptr, int in_iface);

MPLS_EXPORT void 
mpls_support_ilm_build_for_bypass_ingress (IpT_Rte_Module_Data* ip_module_data_ptr, MplsT_NHLFE* nhlfe_ptr);

/* Called by Intermediate and egress routers to build				*/
/* their Forwarding table. 											*/
MPLS_EXPORT void 
mpls_support_ilm_build 					(IpT_Rte_Module_Data* ip_module_data_ptr,int in_iface, 
													int incoming_label, 
													MplsT_NHLFE* nhlfe_ptr, 
													List* advertised_fecs_lptr);

MPLS_EXPORT void 
mpls_support_ilm_build_for_vpn_ingress (IpT_Rte_Module_Data* ip_module_data_ptr, MplsT_NHLFE* nhlfe_ptr);

MPLS_EXPORT void 
mpls_support_ilm_build_for_vpn_label (IpT_Rte_Module_Data* iprmd_ptr, MplsT_Label_Space_Handle label_space_handle, 	
	int incoming_label,  IpT_Address next_hop, int outgoing_intf);

MPLS_EXPORT MplsT_NHLFE*
mpls_lib_support_nhlfe_from_dest_get (IpT_Address dest_loopback_addr, IpT_Rte_Module_Data* ip_module_data_ptr, int iface);

MPLS_EXPORT void
mpls_path_support_inform_lsp_change_to_igp (MplsT_Path_Info * lsp_info_ptr, int lsp_status, 
													IpT_Rte_Module_Data* iprmd_ptr); 

MPLS_EXPORT void 
mpls_support_ftn_for_igp_shortcut_build (IpT_Rte_Module_Data* iprmd_ptr, int in_iface, 
								MplsT_NHLFE* nhlfe_ptr, char* traversing_lsp_name,
								List* ip_fecs_lptr,
								double lsp_weight);

MPLS_EXPORT void 
mpls_support_ftn_for_non_binding_lsp_build (MplsT_Label_Space_Handle* label_spaces_table_ptr, int in_iface, int out_iface,
								int outgoing_label,	MplsT_NHLFE* nhlfe_ptr, char* traversing_lsp_name,
								Objid traversing_lsp_objid, double bandwidth);

MPLS_EXPORT void
mpls_path_support_ip_address_for_hop_set (List* dynamic_lsps_lptr, Objid node_objid);

MPLS_EXPORT void
mpls_support_iface_mpls_info_set (Objid node_id, List* interface_table_lptr, 
											IpT_Rte_Module_Data* ip_module_data_ptr);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif
