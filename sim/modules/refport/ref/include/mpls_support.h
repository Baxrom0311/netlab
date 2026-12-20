/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/mpls_support.h (25071 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/****************************************/
/*      Copyright (c) 1987-2008       */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes.   */
#ifndef _MPLS_SUPPORT_H_INCLUDED_
#define _MPLS_SUPPORT_H_INCLUDED_

#include <opnet.h>
#include <prg_vector.h>
#include <oms_dist_support.h>
#include <oms_pr.h>
#include <oms_dt.h>	
#include <oms_qm.h>
#include <ip_addr_v4.h>
#include <mpls_igp_interface_defs.h>

#if defined (__cplusplus)
extern "C" {
#endif

#define MPLS_EXPORT     DLLEXPORT

#define	   MplsC_Uninitialized_FEC  OPC_NIL
#define	   MplsC_New_NHLFE			-1
#define	   MplsC_Label_Not_Used		-1

/* Binding types */
#define		Bind_NHLFE_To_FEC		0
#define		Bind_NHLFE_To_Label		1

/* Specifies the direction of the link */
#define One_Directional 0
#define Dual			1

/* FEC Special Values */
#define				 Unspecified_Int 		-1
#define				 Unspecified_Address	 0
#define				 No_Match_Int			-2	

/* LSP Weight Definitions */
#define Backup_LSP_Weight	-1
#define Failed_LSP_Weight	-2

/* MPLS Layer-2 support.	*/
/* LSP signaling protocols.	*/
#define MPLSC_LSP_SIGNALING_PROTOCOL_CR_LDP 	0
#define MPLSC_LSP_SIGNALING_PROTOCOL_RSVP		1

/* Failure/Recovery */
#define MPLSC_LSP_FAILURE   0
#define MPLSC_LSP_RECOVERY  1

/* Interrupt code from mpls_mgr for Dynamic LSP Signaling protocol */
#define MplsC_Ingress_Ler_Intrpt		100
#define MplsC_Rsvp_TE_Intrpt			101
#define MplsC_LDP_Invoke_Intrpt			102

/* Labels 0 to 15 are reserved as per RFC 3032						*/
#define MPLSC_MAX_RESERVED_LABEL		15
#define MPLSC_NULL_LABEL   				3
#define MPLSC_FRR_DUMMY_LABEL		 	3
#define MPLSC_IPV6_LABEL				2	

#define	MPLSC_VPN_LABEL_SPACE_INDEX			0
	
#define VPNs_LSP              				-100
#define MplsC_Shim_Header_Size			32

#define MplsC_Default_Tos				-1
#define MplsC_Default_Protocol			-1
#define MplsC_Default_Src_Port			-1
#define MplsC_Default_Dest_Port			-1
#define MplsC_Default_Traffic_Class		184		/* EF Class DSCP	*/			
#define MplsC_Default_MBR				32000	/* Max Bit Rate		*/
#define MplsC_Default_ABR				32000	/* Ave Bit Rate		*/
#define MplsC_Default_MBS				32000	/* Max Busrt Size	*/
#define MplsC_Default_Remark_Value		-1

/* Enum for MPLS Invocation tytpes			*/
typedef enum
	{
	MplsC_Invoke_Invalid			= 0,
	MplsC_Invoke_Packet_Arrival		= 1,
	MplsC_Invoke_Fail_Rec			= 2
	} MplsT_Invoke_Type;

/* Enum to differentiate MPLS node types	 */
typedef enum
	{
	MplsC_Node_Type_Ingress,
	MplsC_Node_Type_Egress,
	MplsC_Node_Type_Transit
	} MplsT_Node_Type;

/* Using lowest order byte to indicate a static LSP and */
/* next higher order byte to indicate a dynamic LSP.	*/
typedef enum
	{
	MplsC_Lsp_Type_Unspec,
	MplsC_Lsp_Type_Elsp     = 0x0001,
	MplsC_Lsp_Type_Llsp     = 0x0002,
    MplsC_Lsp_Type_Static   = 0x0003,
	MplsC_Lsp_Type_Dyn_Elsp = 0x0010,
	MplsC_Lsp_Type_Dyn_Llsp = 0x0020,
    MplsC_Lsp_Type_Dynamic  = 0x0030
	} MplsT_Lsp_Type;

#define MPLS_IS_STATIC_LSP(lsp_type)  (lsp_type & 0x000F)
#define MPLS_IS_DYNAMIC_LSP(lsp_type) (lsp_type & 0x00F0)

typedef enum
    {
    MplsC_TC_Action_Discard,
    MplsC_TC_Action_Shape,
    MplsC_TC_Action_Transmit,
    MplsC_TC_Action_Transmit_Remarked
    } MplsT_TC_Action;

typedef enum
	{
	 MplsC_Lsp_Tunnel = 0,
     MplsC_Bypass_Tunnel,
     MplsC_VPN_Tunnel
     } MplsT_Tunnel_Type;

/* Bypass Tunnel Info					*/
typedef struct
	{
	char*		tunnel_name;			/* Name of the Tunnel			*/
	int			protected_iface;		/* Interface protected 			*/
										/* by this Bypass Tunnel		*/
	} MplsT_Bypass_Info;

/* Traffic profile                       */
typedef struct
    {
    double      max_bit_rate;       /* bits per second */
    double      avg_bit_rate;       /* bits per second */
    double      max_burst_size; 	/* Bits	           */
	double 		peak_burst_size;	/* bits			   */		
    } MplsT_Traffic_Profile;

/* : out of profile action     */
typedef struct
    {
    MplsT_TC_Action          action;
    int                     remark_precedence;
    } MplsT_Outofprofile_Treatment;

/* : out of profile action     */
typedef struct
    {
    MplsT_TC_Action          action;
    int                     remark_value;
    } MplsT_Policy_Action;

/* Traffic profile                       */
typedef struct
    {
    char*     				trunk_name;     		/* Name of the traffic trunk 	*/
	int						traffic_class;
    MplsT_Traffic_Profile*  traffic_profile_ptr;	/* Traffic Profile Info			*/
    MplsT_Policy_Action*    policy_action_ptr; 		/*  Policy Action information 	*/
    } MplsT_Traffic_Trunk;

typedef struct
	{
	MplsT_Traffic_Trunk*	traffic_trunk_ptr;
	double					last_packet_time;		/* Time when the last packet was 	*/
													/* successfully sent			 	*/
	double					last_update_time;		/* Time when the bucket size was 	*/
													/* updated previously. This need 	*/
													/* not be the same as the last	 	*/
													/* packet send time				 	*/
	double					bucket_size;			/* Size of the token bucket		 	*/	
	double					peak_bucket_size;		/* Size of the second (peak) bucket.*/
	int						pkt_traffic_class;		/* the traffic class of the 		*/
													/* current packet. This will 		*/
													/* change based on the traffic		*/
													/* conformance and the out-of	 	*/
													/* profile action on the trunk	 	*/	
	} MplsT_TT_Instance;

typedef enum
	{
	MplsC_Mem_Category_Traffic_Trunk,
	MplsC_Mem_Category_Traffic_Profile,
	MplsC_Mem_Category_Policy_Action
	} MplsT_Mem_Category;


/* Types for MPLS objects */
typedef enum
	{
	MplsC_FEC = 0,
	MplsC_Trunk,	
	MplsC_LSP
	} MplsT_Object_Type;


/* Label Operations */
typedef enum
	{
	Label_Operation_Push = 0,
	Label_Operation_Pop,
	Label_Operation_Swap
    } MplsT_Label_Operation;


typedef enum
	{
	MplsC_Not_Nhop_Nnhop = 0, 
	MplsC_Not_Nnhop	= 1, 
	MplsC_Not_Enough_BW = 2, 
	MplsC_Egress_Not_GLA = 3,
	MplsC_Bypass_Does_Not_Exist
	} MplsT_Bypass_Tunnel_Err_Code;


/* LIB related structures */

typedef struct MplsT_NHLFE
	{
	/* ILM attributes */
	IpT_Address					next_hop_address;
	int							outgoing_label;
	int							outgoing_interface;
	MplsT_Label_Operation		label_operation;

	/* Information on the incoming FEC's that will getted mapped 	*/
	/* on to this NHLFE						*/
	List*							fec_lptr;

	/* EXP to PHB mapping for this hop of the LSP */
	int*						 exp_to_phb_ptr;
	
	/* Index of this NHLFE in NHLF table */
	int							nhlfe_table_index;
		
	
	/* Stat index for flow and lsp stats on an outgoing link */
	int							link_flow_stat_index;
	
	/* Objid of the LSP object */	
	Objid						lsp_objid;
	
	/* LSP name */
	char						lsp_name [256];

	/* Address of Egress Node of this LSP                   */
    /* This will be used while using BGP/MPLS VPNs, to get  */
    /* LSP labels while creating VRF Tables                 */
    IpT_Address                 lsp_dest_address;
		
	/* Information related to the LSP 	*/
	/* identified by this label			*/
	MplsT_Lsp_Type 				lsp_type;

	/* LSP specific statistics. */	
	OmsT_Bgutil_Routed_State* 	bgutil_routed_state_ptr;

	Stathandle					lsp_traf_in_bits_stathandle;
	Stathandle					lsp_traf_in_pkts_stathandle;
	Stathandle					lsp_traf_out_bits_stathandle;
	Stathandle					lsp_traf_out_pkts_stathandle;
	Stathandle					lsp_pkt_delay_stathandle;
	Stathandle					lsp_utilization_stathandle;

	double						last_in_stat_update_time;
	double						last_out_stat_update_time;

	/* Bandwidth allocated */
	double						bw;


	/* Hash table to store pointers to alll flow stat handles 	*/
	PrgT_String_Hash_Table*   	nhlfe_in_flows_hash_table_ptr; 
	PrgT_String_Hash_Table*   	nhlfe_out_flows_hash_table_ptr; 
	int							in_flow_stat_index;
	int							out_flow_stat_index;
	int							ref_count;

	/* Flag to indicate if this LSP is active after this hop.	*/
	/* The flag will be set to Inactive after failure & will	*/
	/* be used by the PLR to switch traffic to Bypass tunnel	*/ 	
	Boolean						lsp_status;	

	/* Name of the Bypass Tunnel to be used for this NHLFE if	*/
	/* there is a failure in the network and the LSP can be 	*/
	/* protected by a Bypass LSP								*/
	char*						bypass_tunnel_name;
	struct MplsT_NHLFE*			bypass_nhlfe_ptr;

	/* A mapping table to swap incoming bgutil flow-id with	*/
	/* a newly created outgoing flow-id. This is done only  */
	/* for load-balancing situations.						*/
	List*						flow_id_map_list_ptr;

	} MplsT_NHLFE;

typedef struct
	{
	Stathandle					flow_traf_in_bits_stathandle;
	Stathandle					flow_traf_in_pkts_stathandle;
	Stathandle					flow_traf_out_bits_stathandle;
	Stathandle					flow_traf_out_pkts_stathandle;
	Stathandle					flow_delay_stathandle;
	Stathandle					flow_util_stathandle;
	
	OmsT_Bgutil_Routed_State* 	flow_bgutil_routed_state_ptr;
	
	double						last_in_stat_update_time;
	double						last_out_stat_update_time;
	} MplsT_Flow_State;

typedef struct
	{
	int		phb;
	int		exp;
	} MplsT_Phb_To_Exp_Info;

typedef struct
	{
	int		nhlfe_index;
	double	weight;
   	double	original_weight;
	Objid	lsp_objid;
	char	lsp_name [256];
	} MplsT_NHLFE_Info;

typedef	int						MplsT_Label;
typedef char*					MplsT_FEC;
typedef List					MplsT_Label_Stack;

typedef struct
	{
	MplsT_Label		label;
	int				exp;
	int				selector;
	int				ttl;
	} MplsT_Label_Stack_Entry;

typedef List MplsT_Shim_Header;

typedef struct
	{
	MplsT_Label				label;
	MplsT_FEC				fec;
	MplsT_TT_Instance*		traffic_trunk_instance_ptr;
	List*					nhlfe_lptr;
	} MplsT_Label_Info;

typedef struct
	{	
	PrgT_String_Hash_Table*   	flm_table_ptr; 
	/* 							A hash table of MplsT_Label_Info* hashed	*/
	/* 							on FEC names. Used at ingress to find		*/
	/* 							NHLFEs for a FEC							*/

	PrgT_Vector*				ilm_table_ptr;
	/* 							A vector table of MplsT_Label_Info* indexed	*/
	/* 							on incoming label values. Used at			*/
	/* 							intermediate nodes to find NHLFEs for 		*/
	/* 							an incoming label							*/

	PrgT_Vector*				nhlfe_table_ptr; 
	/*							A vector table of MplsT_NHLFE* indexed		*/
	/*							on (MplsT_Label_Info*)->nhlfe_lptr->(list elem)*/
	/*							(MplsT_NHLFE_Info*)->nhlfe_index values.	*/
	/*							Used at	MPLS nodes to find NHLFEs			*/
	/* 							(MplsT_NHLFE*) for an incoming label/FEC	*/

	List*						freed_labels_lptr;
	/* 							List of available MplsT_Label*				*/

	MplsT_Label					next_available_max_label;
	/* 							Next Available Label						*/

	PrgT_String_Hash_Table*   	bypass_tunnels_hash_table_ptr;
	/*							A hash table of MplsT_NHLFE* hashed on		*/
	/*							LSP name for which this NHLFE 				*/
	/*							refers to a Bypass Tunnel					*/
	} MplsT_Label_Space;


typedef struct
	{
	Packet*				pkt_ptr;
	int					iface_index;
	int					instrm;
	List*				mpls_fecs_lptr;
	MplsT_FEC		    fec;
	} MplsT_Ip_To_Mgr_Info;
	

typedef struct
	{
	int					tos;
	int 				protocol;
	IpT_Address_Range* 	src_addr_range_ptr;
	IpT_Address_Range* 	dest_addr_range_ptr;
	int					src_port;
	int					dest_port;
	int					in_iface;
	char*				fec_name;
	} MplsT_Fec_Info;


/* Explicit Route TLV */
typedef struct
	{
	int			priority;
	List*		routes_lptr;
	} MplsT_LDP_TLV_ER;


/* Information that fully qualifies the */
/* outgoing label.						*/
typedef struct
	{
	Objid					lsp_objid;
	List*					lsp_bindings_lptr;
	List*					lsp_weights_lptr;		/* Hold the ptr to weight being		*/
													/* assigned to the LSP coresponding */
												   	/* to a particular TE Binding 		*/
													/* Index of the weight in this 		*/
													/* list will be same as index of	*/
												  	/* corresponding TE Binding	for LSP	*/
	Boolean					proc_started; 			/* Indicates whether process model 	*/
													/* was already started for this lsp	*/
	List*					tput_stats_lptr;
	MplsT_LDP_TLV_ER*		er_tlv_ptr;
	int						retry_count;
	double					retry_timer;
	int						flow_stat_index;
	int						current_stat_index;
	List*					traversed_nodes_lptr;
	List*					traversed_links_lptr;
	List*					times_lptr;
	
	List*					route_data_info_lptr;	/* MPLS Layer-2 support.	*/			
													/* New list of lists for	*/	
													/* path visualization.		*/

	List*					cur_route_data_lptr;	/* Latest route information	*/
													/* being built for the LSP.	*/
	
	List*					er_tlv_list_ptr;		/* List of ER TLV info for	*/
													/* all explicit routes.		*/
	} MplsT_Lsp_State_Info;

/* Specifies TE binding between fec, trunk and lsps					*/
typedef struct
	{
	List*						binded_ifaces_lptr;
	List*						binded_fecs_lptr;
	char						binded_trunk_name [256];		
	} MplsT_TE_Binding;


/* For all Dynamic LSPs mpls_mgr will make a list of this 			*/
/* MplsT_LSP_Detail and pass that list to the Signaling Protocol	*/
typedef struct
	{
	char						lsp_name [256];
	double						weight;					/* Indicates if an LSP is primary or backup	*/
	} MplsT_LSP_Detail;

/* this structures holds the info about directly connected next hop	*/
/* node and link and all the LSPs that are traversing through that	*/
/* hop. This structure is used to find which LSPs to reroute if 	*/
/* there is any change in downstream objects.						*/
typedef struct
	{
	List*						lsp_names_lptr;
	Objid						next_hop_node_id;
	Objid						next_hop_link_id;
	} MplsT_LSPs_Downstream_Hop_Info;

/* Structure to hold VPN Statistics info.                             */
typedef struct
    {
    char*                                   vpn_name;
    OmsT_Dim_Stat_Handle                    vpn_delay_stat_handle;
    OmsT_Dim_Stat_Handle                    vpn_bps_throughput_stat_handle;
    OmsT_Dim_Stat_Handle                    vpn_pps_throughput_stat_handle;
    OmsT_Dim_Stat_Handle                    vpn_bps_load_stat_handle;
    OmsT_Dim_Stat_Handle                    vpn_pps_load_stat_handle;
    OmsT_Bgutil_Routed_State*               bgutil_routed_state_ptr;
    double                                  last_load_update_time;
    double                                  last_throughput_update_time;
    } MplsT_Vpn_Stat_Info;

typedef struct MplsT_Invoke_Info
	{
	MplsT_Invoke_Type		invoke_type;
	void*					invocation_arg_ptr;
	} MplsT_Invoke_Info;
	
typedef struct MplsT_Port_Output_Info
	{
	MplsT_NHLFE*	top_nhlfe_ptr;
	MplsT_Label		bottom_label;
	OpT_uInt8		ref_count;
	} MplsT_Port_Output_Info;
	
typedef MplsT_Label_Space*		MplsT_Label_Space_Handle;

/* Function Prototypes */
MPLS_EXPORT double
mpls_support_discovery_start_time_get (void);

MPLS_EXPORT double
mpls_support_discovery_end_time_get (void);

MPLS_EXPORT double
mpls_support_lsp_start_time_get (void);

MPLS_EXPORT double
mpls_support_lsp_retry_timer_value_get (void);

MPLS_EXPORT MplsT_Shim_Header*
mpls_support_shim_header_create (void);

MPLS_EXPORT void
mpls_support_shim_header_free (MplsT_Shim_Header* shim_hdr_ptr);

MPLS_EXPORT void
mpls_support_label_stack_free (MplsT_Label_Stack* label_stack_ptr);

MPLS_EXPORT void
mpls_support_shim_header_copy (MplsT_Shim_Header* dest_hdr_ptr, MplsT_Shim_Header* src_hdr_ptr);

MPLS_EXPORT MplsT_Shim_Header*
mpls_support_shim_header_copy_create (MplsT_Shim_Header* orig_shim_hdr_ptr, int PRG_ARG_UNUSED (size));

MPLS_EXPORT MplsT_Label_Stack*
mpls_support_label_stack_create (void);

MPLS_EXPORT MplsT_Label_Space_Handle		
mpls_label_space_create (void);

MPLS_EXPORT MplsT_Label						
mpls_new_label_allocate (MplsT_Label_Space_Handle label_space_handle);

MPLS_EXPORT void							
mpls_label_to_fec_bind				 (MplsT_Label_Space_Handle label_space_handle,
									  MplsT_Label label, MplsT_FEC fec);

MPLS_EXPORT int
mpls_nhlfe_bind						 (MplsT_Label_Space_Handle label_space_handle,
										 int binding_type, MplsT_Label label, MplsT_FEC fec,
									 	 int nhlfe_index, double weight);

MPLS_EXPORT MplsT_NHLFE*
mpls_nhlfe_from_intf_fec_find 		(MplsT_Label_Space_Handle label_space_handle, 
										int iface_index, MplsT_FEC fec);

MPLS_EXPORT MplsT_NHLFE*
mpls_nhlfe_from_fec_find			 (MplsT_Label_Space_Handle label_space_handle,	MplsT_FEC fec,
										MplsT_TT_Instance** tt_instance_pptr);
	
MPLS_EXPORT MplsT_NHLFE*
mpls_nhlfe_from_label_find 			 (MplsT_Label_Space_Handle label_space_handle, MplsT_Label label);

MPLS_EXPORT void
mpls_label_free 					 (MplsT_Label_Space_Handle label_space_handle, MplsT_Label label_to_be_freed);

MPLS_EXPORT void
mpls_new_label_allocate_static 		 (MplsT_Label_Space_Handle label_space_handle, MplsT_Label static_label);

MPLS_EXPORT void
mpls_new_fec_allocate 				(MplsT_Label_Space_Handle label_space_handle, MplsT_FEC fec);

MPLS_EXPORT MplsT_Label_Info*
mpls_fec_binding_from_flm_remove (MplsT_Label_Space_Handle label_space_handle, MplsT_FEC fec);

MPLS_EXPORT MplsT_NHLFE*
mpls_nhlfe_get_position_n 			(MplsT_Label_Space_Handle label_space_handle, int nhlfe_index);

MPLS_EXPORT Boolean
mpls_fec_exists						(MplsT_Label_Space_Handle label_space_handle, MplsT_FEC fec);

MPLS_EXPORT int					  	 
simple_selection_function (List* nhlfe_list);

MPLS_EXPORT int					  	 
weighted_selection_function (List* nhlfe_list);

MPLS_EXPORT MplsT_Label_Info* 		
mpls_binding_from_fec_find (MplsT_Label_Space_Handle label_space_handle,
	MplsT_FEC fec);

MPLS_EXPORT MplsT_Label_Info*
mpls_binding_from_label_find (MplsT_Label_Space_Handle label_space_handle, 
	MplsT_Label label); 

MPLS_EXPORT MplsT_TT_Instance*
mpls_support_traffic_trunk_activate (MplsT_Traffic_Trunk* tt_characteristics);

MPLS_EXPORT MplsT_TC_Action
mpls_support_traffic_conformance_check (Packet* pkptr, MplsT_TT_Instance* tt_instance_ptr);

MPLS_EXPORT int
mpls_support_std_phb_from_exp_table_get (int exp_field);

MPLS_EXPORT int
mpls_support_std_drop_class_from_exp_table_get (int exp_field);

MPLS_EXPORT int
mpls_support_phb_from_psc_and_drop_class_create (int psc, int drop_class);

MPLS_EXPORT int
mpls_support_std_exp_from_phb_get (int phb);

MPLS_EXPORT int
mpls_support_exp_from_phb_get (int* exp_to_phb_mapping_ptr, int phb);

MPLS_EXPORT int
mpls_support_phb_from_exp_table_get (int* exp_to_phb_mapping_ptr, int phb);

MPLS_EXPORT int
mpls_support_phb_to_psc_convert (int phb);

MPLS_EXPORT int
mpls_support_phb_to_drop_precedence_convert (int phb);

MPLS_EXPORT OmsT_Qm_Pkt_Info 
mpls_support_phb_classifier (Packet* pkptr, OmsT_Qm_Queue_Pool** qpool_pptr, int* enq_id);

/** Notification Messages **/
MPLS_EXPORT void
mpls_notification_log_init (void);

MPLS_EXPORT void
mpls_invalid_binding_object_log_write (char* object_name, MplsT_Object_Type object_type);

MPLS_EXPORT void
mpls_no_route_found (char* node_name, char* dest_name, char* lsp_name);

MPLS_EXPORT void
mpls_lsp_setup_failed (char* node_name, char* lsp_name, double next_attempt_t, int num_attempts_left);

MPLS_EXPORT void
mpls_discovery_not_configured (void);

/* LSP registration /deregistration */
MPLS_EXPORT void
mpls_support_registered_lsp_destroy (const char* lsp_name);

MPLS_EXPORT void
mpls_support_registered_lsp_create (const char* lsp_name, MplsT_TE_Binding* te_binding_ptr);

typedef struct IpT_Rte_Module_Data	IpT_Rte_Module_Data_Temp;
MPLS_EXPORT void
mpls_support_lsp_mappings_reset (MplsT_Label_Space_Handle* interface_lib_table_ptr, 
	const char* lsp_name, int lsp_status, IpT_Rte_Module_Data_Temp* iprmd_ptr);

MPLS_EXPORT int
mpls_support_lsp_signaling_protocol_get (void);

MPLS_EXPORT int
mpls_support_lsp_signaling_start_time_get (void);

MPLS_EXPORT int 
mpls_nhlfe_into_label_space_insert 		(MplsT_Label_Space_Handle label_space_handle, MplsT_NHLFE* nhlfe_ptr);

MPLS_EXPORT int
mpls_nhlfe_to_fec_bind				 	(MplsT_Label_Space_Handle label_space_handle,
									 				MplsT_FEC fec, int nhlfe_index, double weight);

MPLS_EXPORT void
mpls_fec_to_traffic_trunk_bind 			(MplsT_Label_Space_Handle label_space_handle,
					   								MplsT_FEC fec, MplsT_TT_Instance* traffic_trunk_inst_ptr);

MPLS_EXPORT int
mpls_nhlfe_to_label_bind  		     	(MplsT_Label_Space_Handle label_space_handle,
								     				MplsT_Label label, int nhlfe_index);


/* Called by Ingress Router to build its Forwarding table. 			*/
MPLS_EXPORT void 
mpls_support_ftn_build	(MplsT_Label_Space_Handle* label_space_table_ptr,int in_iface, 
													MplsT_TE_Binding* te_binding,
													MplsT_NHLFE* nhlfe_ptr, 
													List* ip_fecs_lptr, 
													double lsp_weight, int num_interfaces, Boolean global_label_space);



MPLS_EXPORT void 
mpls_support_new_ftn_add (struct IpT_Rte_Module_Data* iprmd_ptr, int out_iface, MplsT_NHLFE* nhlfe_ptr,
			  char* fec_name, List* ip_fecs_lptr, double lsp_weight);


MPLS_EXPORT Boolean
mpls_support_lsp_traffic_exists (Objid lsp_objid);



/* Checks if a node is ingress point for any of the LSPs or not 	*/
MPLS_EXPORT Boolean
mpls_support_ingress_ler_check (Objid my_node_objid);


MPLS_EXPORT Objid
mpls_support_process_module_id_get (Objid node_id, const char* process_name);

MPLS_EXPORT MplsT_NHLFE*
mpls_support_nhlfe_already_exists (MplsT_Label_Space_Handle* label_spaces_table_ptr, MplsT_NHLFE* passed_nhlfe_ptr,
													int num_interfaces, Boolean Global_label_space);

MPLS_EXPORT void
mpls_primary_nhlfe_list_from_fec_find (MplsT_Label_Space_Handle label_space_handle, MplsT_FEC fec,
							 MplsT_TT_Instance** tt_instance_pptr, List* mpls_nhlfe_info_lptr);		

MPLS_EXPORT void
mpls_lib_support_end_lsp (MplsT_Label_Space_Handle* label_spaces_table_ptr, char* lsp_name, int num_interfaces);
				
MPLS_EXPORT Compcode
mpls_lib_support_nhlfe_free (MplsT_NHLFE* nhlfe_ptr);

MPLS_EXPORT void
mpls_remote_next_hop_not_supported_log_write (IpT_Address remote_next_hop_addr);

MPLS_EXPORT void
mpls_per_iface_label_space_not_supported_log_write (); 

MPLS_EXPORT void
mpls_invalid_label_space_log_write ();

MPLS_EXPORT void
mpls_lib_support_lsp_routes_export ();

MPLS_EXPORT void
mpls_bypass_tunnel_not_eligible (char* tunnel_name, char* lsp_name, MplsT_Bypass_Tunnel_Err_Code code);

MPLS_EXPORT void
mpls_bypass_tunnel_bw_not_sufficient (char* tunnel_name, char* lsp_name);

MPLS_EXPORT void
mpls_bypass_tunnel_hop_not_eligible (char* tunnel_name, char* lsp_name, MplsT_Bypass_Tunnel_Err_Code code);

MPLS_EXPORT void
mpls_bypass_tunnel_does_not_exist (char* tunnel_name, char* node_name);

MPLS_EXPORT void
mpls_bypass_tunnel_egress_does_not_use_gla (char* tunnel_name, char* lsp_name);

MPLS_EXPORT void
mpls_support_notify_if_fast_reroute_with_ldp (Objid node_objid);

MPLS_EXPORT void
mpls_notify_fast_reroute_with_ldp ();

MPLS_EXPORT void
mpls_lib_support_ftn_reinit (MplsT_Label_Space_Handle label_space_handle, MplsT_NHLFE* nhlfe_ptr, int vec_index);

MPLS_EXPORT Boolean
mpls_lib_support_nhlfe_equal (MplsT_NHLFE* first_nhlfe_ptr, MplsT_NHLFE* second_nhlfe_ptr);

MPLS_EXPORT MplsT_FEC
mpls_lib_support_fec_copy_create (MplsT_FEC fec);

MPLS_EXPORT void
mpls_lib_support_fec_free (MplsT_FEC fec);

MPLS_EXPORT Boolean
mpls_support_check_if_dynamic_lsp (Objid lsp_objid);

MPLS_EXPORT char*
mpls_support_egress_node_name_get (char* lsp_name);

MPLS_EXPORT struct IpT_Mpls_Info*
mpls_support_mpls_info_create ();

MPLS_EXPORT void
mpls_support_dummy_proc ();

MPLS_EXPORT void
mpls_notify_lsp_path_configured_not_found (char* lsp_name);

MPLS_EXPORT int
mpls_support_lsp_routing_mode_get (void);

MPLS_EXPORT int
mpls_support_rc_bit_num_get (Objid ingress_node_id, char* rc_string);

MPLS_EXPORT int
mpls_support_resource_class_bit_string_get (char* rc_string, Objid node_id);

MPLS_EXPORT void
mpls_support_route_data_init (MplsT_Lsp_State_Info* state_ptr, const char* init_string);

MPLS_EXPORT void
mpls_support_route_data_commit (MplsT_Lsp_State_Info* state_ptr);

MPLS_EXPORT void
mpls_support_route_data_add_for_ldp (Packet* pkptr, const char *rr_str, void* PRG_ARG_UNUSED (state));

MPLS_EXPORT Boolean
mpls_nhlfe_for_fec_exist (MplsT_Label_Space_Handle label_space_handle, MplsT_FEC fec);

MPLS_EXPORT void
mpls_lib_support_label_info_free (MplsT_Label_Info* label_info_ptr);


MPLS_EXPORT void
mpls_lib_support_all_fecs_print (MplsT_Label_Space_Handle label_space_hndl);

MPLS_EXPORT void
mpls_lib_support_nhlfes_print (MplsT_Label_Space_Handle label_space_hndl);

MPLS_EXPORT void
mpls_lib_support_ilm_print (MplsT_Label_Space_Handle label_space_handle);
	
MPLS_EXPORT MplsT_FEC
mpls_fec_compute (int tos, int protocol, IpT_Address_Range* src_addr_range_ptr, 
					IpT_Address_Range* dest_addr_range_ptr, int src_port, int dest_port, 
					int in_iface);

MPLS_EXPORT MplsT_NHLFE* 
mpls_support_nhlfe_create (MplsT_Lsp_Type type, MplsT_Label out_label, int out_iface,
	MplsT_Label_Operation operation, double bw, Objid lsp_objid, const char* lsp_name);

MPLS_EXPORT 
MplsT_NHLFE* mpls_support_nhlfe_alloc (void);

MPLS_EXPORT
void mpls_single_hop_lsp_interference_log_write (const char* single_hop_lsp_name);

MPLS_EXPORT MplsT_Fec_Info*
mpls_support_fec_info_create (int tos, int protocol, char* src_str_addr_range, 
								char* dest_str_addr_range, int src_port, int dest_port);

MPLS_EXPORT MplsT_Traffic_Trunk*
mpls_support_traffic_trunk_info_create (char* trunk_name, int traffic_class, double mbr, 
											double abr, double mbs, MplsT_TC_Action action, int remark_value);
#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif
