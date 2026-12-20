/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ospf_defs.h (16663 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* ospf_defs.h: Data type definitions for OSPF process models. */


/****************************************/
/*      Copyright (c) 1986-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Prevent multiple includes. */
#ifndef		HEADER_FILE_ospf_defs_h
#define		HEADER_FILE_ospf_defs_h

#include <opnet.h>
#include <oms_pr.h>
#include <prg_graph.h>
#include <ip_cmn_rte_table.h>
#include <ip_addr_v4.h>
#include <ip_rte_v4.h>
#include <oms_routing_convergence.h>
#include <ip_rte_support.h>
#include <ospf_MANET.h>

/* MANET Extensions:include the MANET constants and definitions*/
#include <ospf_MANET.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* Visual C++ 6.0 does not have math constants	*/
#ifndef M_LN2
#define M_LN2		0.69314718055994530942
#endif

/* Code for functions doing LSA origination for context provision.			*/
/* LSA can either be originated from interface or neighbor state machine.	*/
#define OSPFC_INTF_LSA_ORIGINATE_CODE 1	
#define OSPFC_NBR_LSA_ORIGINATE_CODE 2

/* Pre-declare a struct for circular definition.	*/
struct OspfT_Virtual_Link_Info;
struct OspfT_Lsa_Header;
struct OspfT_Area;

/* OspfT_Area_Id: OSPF Area ID, implemented as IpT_Address. */
typedef IpT_Address		OspfT_Area_Id;

/* OspfT_Subnet_Mask: OSPF mask structure for address processed by OSPF. */
typedef InetT_Subnet_Mask	OspfT_Subnet_Mask;

/* OspfT_Rte_Table: OSPF Routing Table. */
typedef struct OspfT_Rte_Table
	{
	OmsT_Ptree**				ptree_ptr_array;		/* Routing table entries kept in a ptree */
	int							admin_intra_area;
	int							admin_inter_area;
	int							admin_external;
	IpT_Rte_Proc_Id				routeproc_id;			/* ID of this OSPF routing process.		*/
	Boolean						dirty_flag;				/* Flag indicating table needs to be recalculated. */
	double						last_calc_time;			/* Last time routing table was calculated. */
	double						next_sched_time;		/* Time for next scheduled SPF Calculation.	*/
	IpT_Cmn_Rte_Table*			ip_rte_table_ptr;		/* IP table (forwarding or VRF) associated with this OSPF table	*/
	InetT_Prefix_Distance**		ospf_per_prefix_distance_array_pptr;
	int							ospf_per_prefix_distance_array_size;
	} OspfT_Rte_Table;

typedef struct OspfT_Module_Data
	{
	Objid					my_objid;
	Objid					node_objid;
	IpT_Rte_Module_Data*	ip_module_data_ptr;
	Stathandle				bits_rcvd_stathandle;
	Stathandle				bits_sent_stathandle;			
	/* OSPFv3-MANET visualization: Is 3D animation enabled for this node?	*/
	/* This is set to true when node is mapped to an Ovis (3D) Entity. 		*/
	Boolean					ovis_anim_enabled;	
	} OspfT_Module_Data;


/* Support for OSPFv3 */
typedef enum OspfT_Version
	{
	OspfC_Version_2 = 2,
	OspfC_Version_3
	} OspfT_Version;

/* OspfT_Router: Representation of an OSPF router. */
typedef struct OspfT_Router
	{
	int					process_tag;			/* Process tag.	*/
	char				process_tag_str [128];	/* String representation of process tag.	*/
	int					instance_id;
	OspfT_Router_Id		router_id;				/* Unique ID for router. */
	Prohandle			proc_handle;			/* Process handle (used to invoke root process). */
	Boolean				ospf_active;			/* Flag to indicate whether or not OSPF is currently active */
	int					ip_outstrm;				/* Stream index to IP. */
	int					options;				/* Flag board indicating optional capabilities. */
	List*				as_external_lsa_list_ptr; /* List of AS External LSAs received by this router. */
	List*				static_as_external_lsa_list_ptr; /* List of Static AS External LSAs originated by this router. */
	OspfT_Rte_Table *	rte_table_ptr;			/* Pointer to OSPF routing table. */
	int					spf_calc_delay;			/* SPF Calc Delay (only for LSA Driven SPF Calc). */
	int					spf_hold_time;			/* SPF Hold time (only for LSA Driven SPF Calc). */
	
	/* Stathandle for different types of protocol bits sent and received*/
	Stathandle				load_stat;			/* Stat handle to load statistic. */
	Stathandle				pkt_stat;
	OmsT_Dim_Stat_Handle    hello_load_stat;
   	OmsT_Dim_Stat_Handle    hello_pkt_stat;
	OmsT_Dim_Stat_Handle    DD_load_stat;
	OmsT_Dim_Stat_Handle    DD_pkt_stat;
	OmsT_Dim_Stat_Handle    lsu_mcast_load_stat;
	OmsT_Dim_Stat_Handle    lsu_mcast_pkt_stat;
	OmsT_Dim_Stat_Handle    lsack_mcast_load_stat;
	OmsT_Dim_Stat_Handle    lsack_mcast_pkt_stat;
	OmsT_Dim_Stat_Handle    lsu_ucast_load_stat;
	OmsT_Dim_Stat_Handle    lsu_ucast_pkt_stat;
	OmsT_Dim_Stat_Handle    lsack_ucast_load_stat;
	OmsT_Dim_Stat_Handle    lsack_ucast_pkt_stat;
	OmsT_Dim_Stat_Handle    lsr_load_stat;
	OmsT_Dim_Stat_Handle    lsr_pkt_stat;

	double				bits_accum;				/* Total accumulated bits router has sent. */
	List *				remove_lsa_list_ptr;	/* Garbage collector for LSAs.	*/
	List*				area_list_ptr;
	struct OspfT_Area*	backbone_area_ptr;
	OspfT_Module_Data*	mod_data;				/* Pointer to module data.	*/

	} OspfT_Router;

/* OspfT_Area_Type: Type of area (Normal/Stub/Totally Stub/NSSA/NSSA Totally Stub)	*/
/* NOTE: Enum values for NSSA and NSSA Totally Stub are deliberately not being		*/
/* added since we do not support these area types yet. These type values will need	*/
/* to be added when support for these area types is addded.							*/
/* Also note, these type values match the values of the attribute in the model.		*/
typedef enum OspfT_Area_Type
	{
	OspfC_Area_Type_Normal,
	OspfC_Area_Type_Stub,
	OspfC_Area_Type_Totally_Stub,

	OspfC_Area_Types_Num	/* Must always be last.	*/
	} OspfT_Area_Type;

/* OspfT_Area: Representation of an OSPF Area. */
typedef struct OspfT_Area
	{
	OspfT_Area_Id	area_id;				/* Unique ID for area. */
	int				area_index;				/* Unique index to make sure all area indices are contiguous */	
	OspfT_Area_Type	area_type;				/* Type of area (Normal/Stub/Totally Stub)		*/
	int				default_cost;			/* Cost used when advertizing default route Summary LSAs.	*/
	List *			router_lsa_list_ptr;	/* List of Router Link State Advertisements.	*/
	List *			network_lsa_list_ptr;	/* List of Network Link State Advertisements.	*/
	List *			summary_lsa_list_ptr;	/* List of Summary Link State Advertisements.	*/
	List *			asbr_summary_lsa_list_ptr;
	List *			intra_area_prefix_lsa_list_ptr; /* List of Intra Area Prefix LSAs */
	List *			inter_area_prefix_lsa_list_ptr; /* List of Inter Area Prefix LSAs */
	List *			inter_area_router_lsa_list_ptr; /* List of Inter Area Router LSAs */
	List *			interface_list_ptr;		/* List of OSPF Interfaces connected to area.	*/
	List *			virtual_link_list_ptr;	/* List of Virtual Links configured through this area */
	List *			address_list_ptr;		/* List of address ranges belonging to the area. */
	List *			hidden_addr_list_ptr;	/* List of address ranges not to be advertised outside of area. */
	List *			loopback_intf_list_ptr;	/* List of Loopback addresses included in this area. */
	Boolean			transit_capability;		/* Area can carry transit traffic */
	OspfT_Router *	parent_router_ptr;		/* Pointer to parent router. */
	OmsT_Convergence_Handle convg_handle; 	/* Handle used for retrieving per router convergence stat handle */
	PrgT_Graph *	cost_graph_ptr;			/* Graph with cost as edge weights, used by	*/
											/* OSPF and CSPF.							*/		
	OspfT_Version	ospf_version;	
	
	/* Event handles for the router's outstanding LSA regeneration events corresponding to MinLSInterval */
	/* In the event of LSA getting replaced, outstanding timers must be cancelled							*/
	Evhandle		router_lsa_regeneration_evhandle;
	Evhandle		intra_area_prefix_lsa_regeneration_evhandle;
	} OspfT_Area;

/* OspfT_Area_Range: Representation of an OSPF area range. */
typedef struct OspfT_Area_Range
	{
	InetT_Address_Range*	addr_range_ptr;
	Boolean					active;
	} OspfT_Area_Range;

/* OspfT_Interface_Type: Type of network interface is connected to. */
/* MANET Extensions: Added a new interface type*/
typedef enum OspfT_Interface_Type
	{
	OspfC_Interface_Type_Pt_To_Pt,	
	OspfC_Interface_Type_Broadcast,
	OspfC_Interface_Type_Non_Broadcast,
	OspfC_Interface_Type_Pt_To_Multi_Pt,
	OspfC_Interface_Type_MANET,
	OspfC_Interface_Type_Virtual_Link
	} OspfT_Interface_Type;

/* OspfT_Interface_State: Operational states of OSPF interface process. */
/* Defined in section 9.1 of RFC 2328.                                  */
typedef enum OspfT_Interface_State
	{
	OspfC_Interface_State_Down,
	OspfC_Interface_State_Loopback,
	OspfC_Interface_State_Waiting,
	OspfC_Interface_State_Pt_To_Pt,
	OspfC_Interface_State_DR_Other,
	OspfC_Interface_State_Backup,
	OspfC_Interface_State_DR
	} OspfT_Interface_State;


/* OspfT_Interface: Representation of an OSPF interface.  State variables are */
/* accessed through the process registry; also includes associated process.   */
/* MANET Extensions: Added pointer to MANET interface state*/
typedef struct OspfT_Interface
	{
	Prohandle				proc_handle;		/* Process handle (used to invoke interface process). */
	OspfT_Area *			parent_area_ptr;	/* Pointer to area interface belongs to. */
	
	/*	The variables below represent dynamic state of the interface.		*/
	List*					neighbor_list_ptr;
	OspfT_Router_Id			dr_id;
	InetT_Address			dr_intf_addr;		
	OspfT_Router_Id			backup_dr_id;
	InetT_Address			backup_dr_intf_addr; 
	OspfT_Interface_State	oper_state;

	/* The variables below represent static state of the interface.  Dynamic */
	/* state should be accessed via the process registry, through the        */
	/* process registry handle provided above.                               */

	OspfT_Interface_Type	interface_type;
	InetT_Address			interface_address;
	OspfT_Subnet_Mask		interface_mask;
	int						interface_num;		/* The IP interface number	*/

	double*					avail_bw_ptr;
	double					delay;
	int						mtu;
	OspfT_Area_Id			area_id;
	double					hello_interval;
	double					router_dead_interval;
	double					transmit_delay;
	int						router_priority;
	int						cost;
	Boolean					passive_mode;	
	Objid					connected_link_objid;
	double					retransmit_interval;
	Evhandle				wait_timer_handle;
	List *					delayed_ack_list_ptr;
	Boolean					intf_unnumbered;
	InetT_Address			neighbor_interface_addr;	/* Neighbor router interface connected directly	*/
														/* to the this routers interface index.			*/
	struct 
	OspfT_Virtual_Link_Info *virtual_link_ptr;			/* If this interface corresponds to a virtual	*/
														/* interface, then this stores a pointer to the */
														/* virtual link info object.					*/

	int						supported_resource_class;	/* Resource Classes supported by this interface	*/
														/* These RCs will be used while calculating		*/
   														/* CSPF rtes for MPLS LSPs.						*/

	int 					iface_mpls_status;			/* Int to hold the MPLS status on this iface	*/
	
	IpT_Interface_Info*		ip_intf_info_ptr;			/* Pointer to the ip interface information		*/
														/* structure of the interface.					*/
	
	OspfT_Version			ospf_version;
	List*					link_lsa_list_ptr;    		/* link local scope link_lsa is stored. */
	int						dr_intf_id;					/* OSPFv3 uses interface ID */
	int						backup_dr_intf_id;				

	/* State to maintain MANET interface specific information */	
	OspfT_MANET_Interface*  MANET_state;    
	
	/* Event handles for the interface's outstanding LSA regeneration events corresponding to MinLSInterval */
	/* In the event of LSA getting replaced, outstanding timers must be cancelled							*/
	Evhandle				network_lsa_regeneration_evhandle;
	Evhandle				intra_area_prefix_dr_lsa_regeneration_evhandle;
	Evhandle				link_lsa_regeneration_evhandle;

	/* Track number of LSAs sent out through this interface	*/	
	/* The event handle LSA_generation_event stores a "delayed" LSA generation event 						*/
	/* Currently only point to point and MANET interface types use this.									*/
	Boolean					intra_area_prefix_lsa_originated;
	Boolean					link_lsa_originated;
	Evhandle				LSA_generation_event;
	} OspfT_Interface;


/* OspfT_Interface_Event: OSPF events that cause interface state changes. */
/* Defined in section 9.2 of RFC 2328.                                    */
typedef enum OspfT_Interface_Event
	{
	OspfC_Interface_Event_Intf_Up,
	OspfC_Interface_Event_Wait,
	OspfC_Interface_Event_Bkup_Seen,
	OspfC_Interface_Event_Nbr_Change,
	OspfC_Interface_Event_Loop_Ind,
	OspfC_Interface_Event_Unloop_Ind,
	OspfC_Interface_Event_Intf_Down
	} OspfT_Interface_Event;

/* OspfT_Interface_Invoke_Info: Information passed to interface process during invocation. */
typedef struct OspfT_Interface_Invoke_Info
	{
	Objid					interface_objid;
	OspfT_Interface *		interface_ptr;
	IpT_Interface_Info *	ip_interface_ptr;
	double					reference_bandwidth;
	OspfT_Interface_Event	interface_event;
	} OspfT_Interface_Invoke_Info;

/* OspfT_Interface_State_Event_Proc:  Function type used to handle state/event combinations. */
typedef void (* OspfT_Interface_State_Event_Proc) (OspfT_Interface *intf_ptr, OspfT_Interface_Event intf_event);

/* OspfT_Loopback_Interface: Representation of an OSPF loopback interface.	*/
typedef struct OspfT_Loopback_Interface
	{
	IpT_Interface_Info*		ip_intf_info_ptr;
	OspfT_Area *			area_ptr;
	} OspfT_Loopback_Interface;

/* OspfT_Virtual_Link_Info: Representation of a Virtual Link.	*/
typedef struct OspfT_Virtual_Link_Info
	{
	OspfT_Router_Id			neighbor_router_id;
	OspfT_Area *			transit_area_ptr;
	OspfT_Interface *		virtual_ospf_intf_ptr;
	Boolean					virtual_interface_up;	/* Flag to indicate that the Virtual Link is Operational */
	} OspfT_Virtual_Link_Info;

/* OspfT_Neighbor_State: Operational states of OSPF neighbor process. */
/* Defined in section 10.1 of RFC 2328.									*/
typedef enum OspfT_Neighbor_State
	{
	OspfC_Neighbor_State_Down,
	OspfC_Neighbor_State_Attempt,
	OspfC_Neighbor_State_Init,
	OspfC_Neighbor_State_Two_Way,
	OspfC_Neighbor_State_Ex_Start,
	OspfC_Neighbor_State_Exchange,
	OspfC_Neighbor_State_Loading,
	OspfC_Neighbor_State_Full
	} OspfT_Neighbor_State;
										
/* OspfT_Neighbor: Representation of an OSPF neighbor.  State variables are */
/* accessed through the process registry; also includes associated process. */
/* MANET Extensions: Additional neighbor state for MANET neighbor: pointer added*/
typedef struct OspfT_Neighbor
	{
	Prohandle					proc_handle;			/* Process handle (used to invoke neighbor process). */
	OspfT_Interface *			parent_interface_ptr;	/* Pointer to interface neighbor belongs to. */

	/*	The variables below represent dynamic state of the neighbor.		*/
	OspfT_Neighbor_State		nbr_state;
	Boolean						master_status;
	int							sequence_num;
	OspfT_Router_Id				dr_id;
	int							dr_intf_id;
	OspfT_Router_Id				backup_dr_id;
	int							backup_dr_intf_id;
	List*						ls_transmit_list_ptr;
	List*						dbase_sum_list_ptr;
	List*						ls_request_list_ptr;
	OspfT_Router_Id				nbr_id;
	int							priority;

	/* The variables below represent static state of the neighbor. */
	Evhandle					inactive_timer;
	int							options;
	InetT_Address				ip_address;
	Packet *					last_message_ptr;
	Evhandle					rxmt_timer;
	Evhandle					lsa_rxmt_timer;
	
	List*                       pending_req_ptr;
	int                         last_dd_lsa_header_index;
	int							intf_id;

	/* State information for a MANET neighbor*/
	OspfT_MANET_Neighbor*       MANET_state;
	} OspfT_Neighbor;


/* OspfT_Neighbor_Event: OSPF events that cause neighbor state changes. */
/* Defined in section 10.2 of RFC 2328.                                 */
typedef enum OspfT_Neighbor_Event
	{
	OspfC_Neighbor_Event_Hello_Rcvd,
	OspfC_Neighbor_Event_Start,
	OspfC_Neighbor_Event_Two_Way_Rcvd,
	OspfC_Neighbor_Event_Neg_Done,
	OspfC_Neighbor_Event_Exchg_Done,
	OspfC_Neighbor_Event_Bad_Ls_Req,
	OspfC_Neighbor_Event_Load_Done,
	OspfC_Neighbor_Event_Adj_OK,
	OspfC_Neighbor_Event_Seq_Num_Mismatch,
	OspfC_Neighbor_Event_One_Way_Rcvd,
	OspfC_Neighbor_Event_Kill_Nbr,
	OspfC_Neighbor_Event_Inactive_Timer,
	OspfC_Neighbor_Event_Ll_Down
	} OspfT_Neighbor_Event;

/* OspfT_Neighbor_Invoke_Info: Information passed to neighbor process during invocation. */
typedef struct OspfT_Neighbor_Invoke_Info
	{
	OspfT_Neighbor *		neighbor_ptr;
	OspfT_Neighbor_Event	neighbor_event;
	InetT_Address			neighbor_addr;
	int						neighbor_priority;
	} OspfT_Neighbor_Invoke_Info;

/*Structure for creating context for a delayed flood on MANET interface*/
typedef struct 
	{
	Packet*				pkptr;
	OspfT_Interface*	intf_ptr;
	} OspfT_MANET_Flood_State_Info;

/* OspfT_Neighbor_State_Event_Proc:  Function type used to handle state/event combinations. */
typedef void (* OspfT_Neighbor_State_Event_Proc) (OspfT_Neighbor *nbr_ptr, OspfT_Neighbor_Event nbr_event);


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif
