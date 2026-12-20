/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ams_interfaces_v2.h (18763 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* ams_interfaces.h */
/* File that defines data structures and constants used	*/
/* for ATM Model Suite (AMS) interprocess communication	*/
/* conventions.											*/

/****************************************/
/*        Copyright (c) 1986-2008       */
/*       by OPNET Technologies, Inc.    */
/*        (A Delaware Corporation)      */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*         All Rights Reserved          */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_AMS_INTERFACES_V2_H_INCLUDED_
#define _AMS_INTERFACES_V2_H_INCLUDED_

/* Include header file used in the model. */
#include <ip_addr_v4.h>
#include <ip_support.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* Symbolic constant for export */
#ifndef ATMC_EXPORT
#define ATMC_EXPORT
#endif

/* Defines for cell and data size symbolic constants. */
#define AMSC_ATM_CELL_DATA_SIZE	384 	/* (48 * 8) */
#define AMSC_ATM_CELL_SIZE		424		/* (53 * 8) */


/* Defines for remote interrupt code symbolic constants. */
#define AMSC_INTERFACE_SIGNAL		10
#define AMSC_MGMT_ROUTE_UPDATE		20
#define	AMSC_ROUTE_COST_ARRAY_INDEX	0
#define AMSC_NEIGHBOR_NOTIFY		30
#define AMSC_SAAL_SIGNAL			40
#define AMSC_ATM_STORED_EVENT		50
#define AMSC_ATM_NOTIFY_CHECK		60
#define AMSC_ATM_FAILURE_EVENT		70
#define AMSC_ATM_FAIL_REC_EVENT		80

/* Status of SSCOP for any connection.				*/
#define AMSC_AAL_SSCOP_ENABLED		1
#define AMSC_AAL_SSCOP_DISABLED		0

/* Client <--> Call Control for ATM Connection Establishment	*/
#define AMSC_SETUP_Req			1
#define AMSC_SETUP_Ind			2
#define AMSC_SETUP_Res			3
#define AMSC_SETUP_Con			4
#define AMSC_RELEASE_Req		11
#define AMSC_RELEASE_Ind		12
#define AMSC_RELEASE_Res		13
#define AMSC_RELEASE_Con		14

/*  CC <--> AAL primitives. */
#define AMSC_AA_ESTAB_Req	 	21	
#define AMSC_AA_ESTAB_Ind		22
#define AMSC_AA_ESTAB_Res		23
#define AMSC_AA_ESTAB_Con		24
#define AMSC_AA_RELEASE_Req		31
#define AMSC_AA_RELEASE_Ind		32
#define AMSC_AA_RELEASE_Con		34
#define AMSC_AA_DATA_Ind		41
#define AMSC_AA_DATA_Req		42

/*  Client <--> Call Control for AAL establishements */
#define AMSC_AAL_ESTAB_Req	 	51	
#define AMSC_AAL_ESTAB_Ind		52
#define AMSC_AAL_ESTAB_Con		54

#define AMSC_AAL_RELEASE_Req	61
#define AMSC_AAL_RELEASE_Ind	62
#define AMSC_AAL_RELEASE_Con	64	
#define AMSC_AAL_DATA_Ind		71
#define AMSC_AAL_DATA_Req		72	
	
/* Not a standard primitive. Issued by call control	*/
/* to create a ams_aal_conn process that does the	*/
/* CPCS and SAR functions							*/
#define AMSC_AA_CPCS_CREATE_Req	 81	
#define AMSC_AA_CPCS_DESTROY_Req 82

/* Not a standard primitive.  Issued by ams_basetraf	*/
/* when it has a tracer packet to send.					*/
#define AMSC_BASETRAF_SEND		91

/* Defines for SAAL to SAAL signalling. */
#define AMSC_AAL_SIGNAL_BG		1
#define AMSC_AAL_SIGNAL_BGAK	2
#define AMSC_AAL_SIGNAL_END		3
#define AMSC_AAL_SIGNAL_ENDAK	4

/* Defines for Service Access Points (SAPs) above AAL. */
#define AMSC_AAL_SAP_ANY		-1

/* Defines for VP/VC status values. */
typedef enum AmsT_Vc_Status
{
	AMSC_VC_FREE			= 1,
	AMSC_VC_IN_USE			= 2,
	AMSC_VC_PENDING			= 3
	
} AmsT_Vc_Status;

typedef enum AmsT_Vp_Status
{
	AMSC_VP_FREE			= 1,
	AMSC_VP_IN_USE			= 2,
	AMSC_VP_PENDING			= 3
	
} AmsT_Vp_Status; 

/* Module type definitions. */
#define AMSC_MTYPE_UNKNOWN		-1
#define AMSC_MTYPE_ATM_SWITCH	1
#define AMSC_MTYPE_ATM_LAYER	2
#define AMSC_MTYPE_ATM_XLATE	3
#define AMSC_MTYPE_ATM_SIG		4
#define AMSC_MTYPE_ATM_RTE		5
#define AMSC_MTYPE_ATM_CLIENT	6
#define AMSC_MTYPE_AAL			20
#define AMSC_MTYPE_XMIT			30
#define AMSC_MTYPE_CALL_CONTROL	40
#define AMSC_MTYPE_RECV			31
#define AMSC_MTYPE_QPS_UNKNOWN	32

/* Module root process names	*/
#define AMSC_MOD_NAME_ATM_SWITCH	"ams_atm_sw_v3"
#define AMSC_MOD_NAME_ATM_LAYER		"ams_atm_layer_v3"
#define AMSC_MOD_NAME_ATM_XLATE		"ams_atm_trans_v3"
#define AMSC_MOD_NAME_ATM_SIG		"ams_atm_signaling"
#define AMSC_MOD_NAME_ATM_RTE		"ams_atm_dr_v3"
#define AMSC_MOD_NAME_AAL		"ams_aal_disp_v3"
#define AMSC_MOD_NAME_CALL_CONTROL	"ams_atm_call_control"

/* Module root process protocol names	*/
#define AMSC_MOD_PROTO_ATM_LAYER	"atm_layer"
#define AMSC_MOD_PROTO_ATM_SIG		"atm_sig"
#define AMSC_MOD_PROTO_CALL_CONTROL	"atm_call_control"


/* Defines for Quality of Service classes. */
#define AMSC_QOS_CLASS_UNDEF 		-1
#define AMSC_QOS_CLASS_CBR	 		 0
#define AMSC_QOS_CLASS_RT_VBR	 	 1
#define AMSC_QOS_CLASS_NRT_VBR	 	 2
#define AMSC_QOS_CLASS_ABR		 	 3
#define AMSC_QOS_CLASS_UBR		 	 4
#define AMSC_QOS_CLASS_COUNT		 5

/* Default traffic contract parameters	*/
#define	AMSC_SAME_AS_INCOMING		-2
#define AMSC_SAME_AS_INCOMING_CLP01	-2
#define AMSC_SAME_AS_OUTGOING_CLP01	-2

/* Unspecified value used for debugging */
#define	AMSC_UNSPECIFIED			-1

/* Output port buffer index				*/
#define	AMSC_QUEUE_UNDEF			-1

/* Defines for AAL types. */
#define AMSC_AAL_1				1
#define AMSC_AAL_2				2
#define AMSC_AAL_34				34
#define AMSC_AAL_5				5


/* Defines for Cell Delay Variation (CDV) Tolerances. */
#define AMSC_CDVT_QOS_DEFAULT 		-1.0

/* Symbolic constant for AMS interface ICI name. */
#define AMSC_INTERFACE_ICI	"ams_if_ici_v2"

/* Printing call and queue information			*/
#define	AMSC_CALL_INFO_PRINT		0
#define	AMSC_QUEUE_INFO_PRINT		1

/* Interrupt code and macro for the PVC configuration */
#define		PVC_CONFIG_INTRPT_CODE	1111
#define		PVC_CONFIG				((op_intrpt_type () == OPC_INTRPT_REMOTE) && (op_intrpt_code () == PVC_CONFIG_INTRPT_CODE))

/* Interrupt code and macro for PVP configuration */
#define		PVP_CONFIG_INTRPT_CODE  2222
#define		PVP_CONFIG				((op_intrpt_type () == OPC_INTRPT_REMOTE) && (op_intrpt_code () == PVP_CONFIG_INTRPT_CODE))

/* When not distinguishing between PVCs and PVPs	*/
#define		PVX_CONFIG				((PVC_CONFIG) || (PVP_CONFIG))

/* Interrupt code for Hard PVX configuration */
#define         HARDCODED_PVX_CONFIG_INTRPT_CODE		4444
#define         HARDCODED_PVX_CONFIG					((op_intrpt_type () == OPC_INTRPT_REMOTE) && (op_intrpt_code () == HARDCODED_PVX_CONFIG_INTRPT_CODE))
#define         AMSC_HARD_PVX_SOURCE					"Origin"
#define         AMSC_HARD_PVX_DESTINATION				"Termination"

#define         AMSC_SPVX_CONFIG_NOT_USED_STR			"Not Used"

/* Defines the types of ATM demands: VC or VP */
#define			PVC_CONNECTION			0
#define			PVP_CONNECTION			1

/* Structure to share ATM address information between management and IP interfaces */
/* processes.									   */
typedef struct
    {
    int			destination;
    }AtmT_Addr_Info;

/* Structures for neighbor descriptor list element. */
typedef struct
	{
	int		module_amstype;
	int		module_objtype;
	Objid	module_objid;
	void*	data_ptr;
	} AmsT_Neighbor_Desc;

typedef struct
	{
	AmsT_Neighbor_Desc*	in_ndesc_ptr;
	AmsT_Neighbor_Desc*	out_ndesc_ptr;
	} AmsT_Stream_Desc;

typedef struct
	{
	int					unknown_count;
	List				neighbor_list;
	int					stream_array_size;
	AmsT_Stream_Desc*	stream_array;
	Objid				local_objid;
	void*				temp_data_ptr;
	} AmsT_Neighbor_Data;


/* Event storage data structure. */
typedef struct
	{
    int			intrpt_type;
	Objid		intrpt_source;	
	int			intrpt_code;
	int			intrpt_strm;
	Ici*		intrpt_ici;
	} AmsT_Event_Info;


/* Neighbor verification data structure. */
typedef struct
	{
	Objid	mod_id;
	Objid	nbr_id;
	Objid*	nbr_id_ptr;
	const char*	mod_name;
	const char*	nbr_name;
	int		nbr_type;
	int		from_nbr_strm_cnt;
	int*	from_nbr_strm_index_ptr;
	int		to_nbr_strm_cnt;
	int*	to_nbr_strm_index_ptr;
	} AmsT_Neighbor_Verify_Desc;


/****** Traffic specification data structures. *****/

/* Traffic contract parameters.  Parameters 	*/
/* followed by "0" apply to CLP=0 (high 		*/
/* priority) cells. Other parameters by default	*/
/* refer to CLP=0+1 (aggregate) cells.			*/
typedef struct
	{
	double					pcr0;
	double					pcr;
	double					mcr;		   
	double					scr0;
	double					scr;
	double					mbs0;
	double					mbs;
	} AmsT_Src_Traf_Desc;

/* The conformance definition is not explicitly	*/
/* used in the standard model.  A GCRA-based	*/
/* conformance definition is built into the 	*/
/* model.  This data structure is included in	*/
/* this file to support future enhancements 	*/
/* that may include a conformance definition	*/
/* function per VCC or VPC as specified by the 	*/
/* calling user.								*/
typedef struct
	{
	int					null_field;
	} AmsT_Conform_Def;

typedef struct
	{
	AmsT_Src_Traf_Desc		src_traf_desc;
	double					cdv_tolerance;
	AmsT_Conform_Def		conform_def;		
	} AmsT_Conn_Traf_Desc;

/* This is currently only used by the ams_ipif process model. 	*/
/* Specifies if a connection is a PVC.  It is normal for		*/
/* traffic contracts outside the context of ams_ipif to have	*/
/* this field set to AmsC_Conn_PVC_Not_Set.						*/
typedef enum
	{
		AmsC_Conn_PVC_Not_Set = -1,
		AmsC_Conn_PVC_False = 0,
		AmsC_Conn_PVC_True = 1
	} AmsT_Conn_PVC;

/* Preferred Route	*/

typedef struct
	{
	/* Preferred node name and port.	*/
	char		pref_node_name [128];
	char		pref_port_name [128];
	} AmsT_Pref_Node;

typedef struct 
	{
	AmsT_Conn_Traf_Desc		calling_ctd;
	AmsT_Conn_Traf_Desc		called_ctd;

	/* This is only used by the ams_ipif process model. 		*/
	/* Used to pass whether or not a requested connection is	*/
	/* a PVC connection from ams_ipif module to its peer.		*/
	AmsT_Conn_PVC			pvc_connection;

	/* This is only used by the ams_ipif model. Used to 		*/
	/* whether a requested connection is a PVP or not from		*/
	/* ams_ipif module to its peer.								*/
	Boolean					pvp_connection;

	/* Connection Name - used as a connection identifier 		*/
	/* and to annotate the statistics							*/
	char*					connection_name;
	char*					connection_description;

	/* Characteristic Names - used to define incoming & 		*/
	/* outgoing traffic characteristics for a connection		*/
	char*					in_char_name;
	char*					out_char_name;

	/* This is for Preferred Routing. The following list is		*/
	/* a list of AmsT_Pref_Node (nodes will be ATM switches)	*/
	/* that	are part of the preferred route.					*/
	List*					pref_rte_list_ptr;
	
	/* Retain the object id of the VC demand, for the purpose */
	/* of mapping the traffic defined on the VC to the VC     */
	/* itself. 												  */
	Objid					vc_objid; 
	} AmsT_Traf_Contract;

/* Traffic contract parameters.  Parameters 	*/
/* followed by "0" apply to CLP=0 (high 		*/
/* priority) cells. Other parameters by default	*/
/* refer to CLP=0+1 (aggregate) cells.			*/


/* Structure to hold input traffic parameters.	*/
/* Parameters followed by "0" apply to CLP=0	*/
/* (high priority) cells.  Other paraments by 	*/
/* default refer to CLP=0+1 (aggregate) cells.	*/
/* These parameters are used later when			*/
/* building a traffic contract specification.	*/
typedef struct
	{
	double			in_pcr0;
	double			in_pcr;
	double			out_pcr0;
	double			out_pcr;
	double			cdvt;
	double			in_mcr;
	double			out_mcr;
	double			in_scr0;
	double			in_scr;
	double			out_scr0;
	double			out_scr;
	double			in_mbs0;
	double			in_mbs;
	double			out_mbs0;
	double			out_mbs;
	} AmsT_Traf_Parms;

/* Structure used to store QoS 			*/
/* parameters for a connection			*/
typedef struct
	{
	double			in_ppCDV;
	double			out_ppCDV;
	double			in_maxCTD;
	double			out_maxCTD;
	double			in_CLR;
	double			out_CLR;
	} AmsT_QoS_Parms;

/***** Statistics collection. *****/
typedef struct
	{
	double		sample_sum;
	double		sample_sq_sum;
	double		sample_count;
	} AmsT_Stat_Data;

/* Structure to store the source or destination atm			*/
/* address and minor port of a PVC/PVP						*/

typedef struct
	{
	int					atm_addr;
	int					minor_port;
	} AmsT_PVX_Endpoint_Info;

typedef struct
	{
	int 					num_endpoints;
	AmsT_PVX_Endpoint_Info* endpoint_ptr;
	} AmsT_Endpoint_Table;

/* -------------- ATM SPVX Characteristics ----------------	*/
/* Structure defining IP traffic characteristics for a PVX	*/
/* connection. IpT_Traf_Characteristic_Desc defined in 		*/
/* ip_support.h 											*/
typedef IpT_Traf_Characteristic_Desc AmsT_Traf_Characteristic_Desc;

#define ams_ip_characteristics_destroy(_char_ptr)	(ip_support_traf_characteristic_destroy (_char_ptr))
#define ams_traffic_characteristics_copy(_char_ptr)	(ip_support_traf_characteristic_copy (_char_ptr))

/***** PVX Configuration *****/
typedef struct
	{
	int						source_atm_address;
	int						dest_atm_address;
	char					spvx_name [256];
	char					spvx_desc [256];
	Objid					source_node_objid;
  	int						source_minor_port;
	char					source_port_name [128];
	int						source_vpi;
	int						source_vci;
	Objid					dest_node_objid;
	int						dest_minor_port;
	char					dest_port_name [128];
	int						dest_vpi;
	int						dest_vci;
	int						pvx_qos_class;
	int						pvx_aal_type;
	double					pvx_start_time;
	double					pvx_stop_time;
	Boolean					pvx_setup_requested;
	AmsT_QoS_Parms*			pvx_qos_parms_ptr;
	AmsT_Traf_Contract*		pvx_traffic_contract_ptr;
	int						pvx_connection_weight;
	int						spvx_type;
	Objid					vc_objid; 
	} AmsT_PVX_Desc;


/***** Hard PVX Configuration *****/
typedef struct
	{
	int						source_atm_address;
	int						dest_atm_address;
	char					ckt_name_str [256];
	char					ckt_desc_str [256];
	Boolean					source;
	Boolean					destination;	
	int						minor_port;
	char					incmg_port_name [128];
	int						incmg_vpi;
	int						incmg_vci;
	char					outg_port_name [128];
	int						outg_vpi;
	int						outg_vci;
	int						aal_type;
	int						pvx_type;
	AmsT_Traf_Parms*		traf_parms_ptr;
	AmsT_QoS_Parms*			qos_parms_ptr;
	int						qos_class;
	char					in_char_name [256];
	char					out_char_name [256];
	Objid					vc_objid; 
	} AmsT_Hard_PVX_Desc;

/* Structure used to manage the many entries for a given node in different Hard PVX circuits. */
typedef struct
	{
	int                     atm_address;
	Objid           call_cntrl_objid;
	List*           hard_pvx_lptr;
	} AmsT_Hard_PVX_Node_Desc;


/* callbacks types */
typedef void (*AmsT_Interrupt_Proc)(AmsT_Neighbor_Data * ndata_ptr,
	AmsT_Neighbor_Desc * ndesc_ptr, void * state_ptr);

typedef void (*AmsT_Desc_Print_Proc)(AmsT_Neighbor_Desc * ndesc_ptr);

/* Global list of PVX's */
extern List*            pvx_list_ptr;

/** Start of definitions related to joining of stitched VCs **/

/* Composite identification for a stitch */
typedef struct 
	{
	Objid 	node_objid; 
	char*   port_name; 	
	int		vpi; 
 	int		vci; 
	} AmsT_Stitch_Id; 

/* Struct to be associated with the each end of a  */
/* VC during parsing stage. There are two such     */
/* structs per VC (corresponding to the two ends)  */
typedef struct AmsT_VC_End_Tag
	{
	AmsT_Stitch_Id   stitch_id; /* Stitch composite id indicates   */
									   /* stitch that this VC end joins   */
	struct AmsT_VC_End_Tag  *other_end_ptr; /* Ptr to the other VC end    */
	void					*vc_ptr;    /*  Ptr to the parsed VC struct   */
	
	struct AmsT_VC_End_Tag  *prev_pos_ptr;  /* Ptr to previous list position */
	struct AmsT_VC_End_Tag  *next_pos_ptr; /* Ptr to next list position     */
	
	Boolean					already_visited; /* Flag to avoid unnecessary loop */
	
	Boolean					is_hard_vc;     /* indicates cast type for vc_ptr */
	} AmsT_VC_End; 

/** End of definitions related to joining of stitched VCs **/

			/*************Procedure declarations**************/
			/** Function declarations of global functions in**/
			/** external file(s):							**/
			/**		1. ams_support							**/
			/**												**/
			/*************************************************/


/*-------------------------------------------------*/
/* Declaration of functions defined in ams_support */
/*-------------------------------------------------*/
ATMC_EXPORT void*                   ams_support_null_copy_proc (void* struct_ptr);
ATMC_EXPORT void                    ams_support_null_dealloc_proc (void* struct_ptr);
ATMC_EXPORT AmsT_Neighbor_Data*		ams_neighbor_data_build ();
ATMC_EXPORT void					ams_neighbor_desc_add (AmsT_Neighbor_Data*, Objid, Objid);
ATMC_EXPORT AmsT_Neighbor_Desc*		ams_neighbor_desc_get (AmsT_Neighbor_Data*, Objid);
ATMC_EXPORT AmsT_Neighbor_Desc*		ams_neighbor_desc_get_from_mtype (AmsT_Neighbor_Data* nbr_data_ptr, int mtype);
ATMC_EXPORT int						ams_neighbor_list_order (const void* a_ndesc_ptr_1, const void* b_ndesc_ptr_1);
ATMC_EXPORT void					ams_neighbor_notify (AmsT_Neighbor_Data*, int);

ATMC_EXPORT void					ams_neighbor_notify_data (AmsT_Neighbor_Data*, int, void*);
ATMC_EXPORT void					ams_neighbor_notify_single (Objid, int);
ATMC_EXPORT void					ams_neighbor_notify_ici_clear (Ici*);
ATMC_EXPORT void 					ams_neighbor_interrupt_handle (AmsT_Neighbor_Data*, AmsT_Interrupt_Proc interrupt_proc, void*);
ATMC_EXPORT Boolean					ams_neighbor_notify_is_complete (AmsT_Neighbor_Data*);

ATMC_EXPORT void					ams_neighbor_desc_print (AmsT_Neighbor_Desc* ndesc_ptr, AmsT_Desc_Print_Proc);
ATMC_EXPORT void					ams_neighbor_data_print (AmsT_Neighbor_Data*, AmsT_Desc_Print_Proc);
ATMC_EXPORT void					ams_neighbor_desc_print_noop (AmsT_Neighbor_Desc*);
ATMC_EXPORT void					ams_neighbor_interrupt_noop (AmsT_Neighbor_Data*, 
											AmsT_Neighbor_Desc*, void*);
ATMC_EXPORT void					ams_neighbor_verify (AmsT_Neighbor_Verify_Desc*);

ATMC_EXPORT void					ams_objid_convert (Objid, char*);
ATMC_EXPORT void					ams_amstype_convert (int, char*);
ATMC_EXPORT void					ams_objtype_convert (int, char*);
ATMC_EXPORT void					ams_qos_class_char_to_index_convert (char*, int*);
ATMC_EXPORT void					ams_qos_class_index_to_string_convert (int, char*);

ATMC_EXPORT void					ams_event_store (List*);
ATMC_EXPORT AmsT_Event_Info*		ams_event_remove (List*);
ATMC_EXPORT void*					ams_mem_alloc (int);
ATMC_EXPORT void					ams_mem_free (void*);
ATMC_EXPORT void*					ams_array_elements_add (void*, int, int, int);

ATMC_EXPORT void					ams_traffic_contract_destroy (AmsT_Traf_Contract*);
ATMC_EXPORT AmsT_Traf_Contract*		ams_traffic_contract_copy (AmsT_Traf_Contract*);
ATMC_EXPORT void 					ams_traffic_contract_print (AmsT_Traf_Contract*);
ATMC_EXPORT void					ams_qos_parameters_print (AmsT_QoS_Parms* req_qos_params_ptr);
ATMC_EXPORT AmsT_Traf_Characteristic_Desc* 	ams_traffic_characteristics_copy (AmsT_Traf_Characteristic_Desc *);

ATMC_EXPORT void					ams_stat_data_init (AmsT_Stat_Data*);
ATMC_EXPORT void					ams_stat_sample_add (AmsT_Stat_Data*, double);
ATMC_EXPORT double					ams_stat_mean_obtain (AmsT_Stat_Data*);
ATMC_EXPORT double					ams_stat_variance_obtain (AmsT_Stat_Data*);
ATMC_EXPORT AmsT_QoS_Parms* 		ams_qos_parms_copy (AmsT_QoS_Parms* qos_params_ptr);
ATMC_EXPORT void 					ams_qos_parms_destroy (AmsT_QoS_Parms* qos_params_ptr);

ATMC_EXPORT void 					spvx_mode_print_list_set (void);
ATMC_EXPORT List* 					spvx_mode_print_list_get (void);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _AMS_INTERFACES_V2_H_INCLUDED_ */

