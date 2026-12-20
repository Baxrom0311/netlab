/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ospf_lsa.h (17939 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* ospf_lsa.h: Data type defintions and constants for OSPF */
/* Link State Advertisement package.                       */


/****************************************/
/*      Copyright (c) 1986-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Prevent multiple includes */
#ifndef			HEADER_FILE_ospf_lsa_h
#define			HEADER_FILE_ospf_lsa_h

#include <opnet.h>
#include <opnet_types.h>
#include <ip_addr_v4.h>
#include <ospf_defs.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* Constants used to manipulate router_options (defined	*/
/* as a field in a Router Links LSA).					*/
#define OSPFC_LSA_ROUTER_VIRTUAL_ENDPOINT		(1<<2)
#define OSPFC_LSA_ROUTER_ASBR					(1<<1)
#define OSPFC_LSA_ROUTER_ABR					(1<<0)


/* OspfT_Lsa_Type: OSPF Link State Advertisement Type. */
typedef enum OspfT_Lsa_Type
	{
	OspfC_Lsa_Router_Links = 1,
	OspfC_Lsa_Network_Links,
	OspfC_Lsa_Network_Summary_Links,
	OspfC_Lsa_ASBR_Summary_Links,
	OspfC_Lsa_AS_External_Links,
	OspfC_Lsa_Inter_Area_Prefix_Links,
	OspfC_Lsa_Inter_Area_Router,
	OspfC_Lsa_Intra_Area_Prefix_Links,
	OspfC_Lsa_Link_Links,
	OspfC_Lsa_AS_External_V3
	} OspfT_Lsa_Type;

/* OspfT_Lsa_Header: OSPF Link State Advertisement Header. */
typedef struct OspfT_Lsa_Header
	{
	int							age;			/* Time in seconds since the LSA was originated.*/
	OspfT_Lsa_Type				type;			/* Type of LSA. 								*/
	IpT_Address					link_state_id;	/* Identifies network environment being described by LSA. */
	OspfT_Router_Id				router_id;		/* Router that originated the LSA. 				*/
	int							sequence_num;	/* Sequence number; used for identfying duplicate LSAs. */
	int							num_retrans;	/* Number of times LSA has been retransmitted.	*/
	unsigned short int			checksum;		/* A valid checksum needs to be returned in LSA */
												/* header stored in ls ack msg in response to   */
												/* a received ls update. Therefore this field   */
												/* used to store the checksum value from a ls   */
												/* update and copied to a corresponding ls ack. */
	} OspfT_Lsa_Header;

/* OspfT_Lsa_Router_Link_Type: Type of router link being described. */
typedef enum OspfT_Lsa_Router_Link_Type
	{
	OspfC_Lsa_Router_Link_Point_To_Point = 1,
	OspfC_Lsa_Router_Link_Transit_Net,
	OspfC_Lsa_Router_Link_Stub_Net,
	OspfC_Lsa_Router_Link_Virtual_Link
	} OspfT_Lsa_Router_Link_Type;

/* OspfT_Lsa_Mpls_Info: MPLS specific information for this router.	*/
typedef struct OspfT_Lsa_Mpls_Info
	{
	double						link_bandwidth;	/* Available Bandwidth on that link				*/
	double						link_delay; 	/* Average delay on that link					*/
	char*						link_name;      /* Used to store LSP name only.     			*/    
	int							supported_resource_class;
 												/* Resource Classes supported by this interface	*/
 												/* These RCs will be used while calculating		*/
    											/* CSPF rtes for MPLS LSPs.						*/
	int 						iface_mpls_status;
												/* Int to hold the MPLS status on this iface	*/
	} OspfT_Lsa_Mpls_Info;


/* OspfT_Lsa_Router_Links_Info: Specific info about links in a router links advertisement. 		*/
typedef struct OspfT_Lsa_Router_Links_Info
	{	
	IpT_Address					link_id;		/* Identifies object router link connects to. 	*/
	IpT_Address					link_data;		/* More info identifying obj rtr link connects  */
	OspfT_Lsa_Router_Link_Type	link_type;		/* Type of router link. 						*/
	int							link_cost;		/* Cost of using this outbound link. 			*/
	OspfT_Lsa_Mpls_Info*		mpls_info;		/* MPLS info, used only if CSPF is being used	*/
												/* for MPLS Traffic Engineering.				*/
	} OspfT_Lsa_Router_Links_Info;

/* OspfT_Lsa_Router_Links: Data specific to router links advertisements. */
typedef struct OspfT_Lsa_Router_Links
	{
	int				router_options;	/* Bit-flags to indicate whether i) the router is the	*/
									/* endpoint for a virtual link, ii) is an AS Boundary	*/
									/* Router (ASBR), iii) is an Area Border Router (ABR).	*/
	List *			link_list_ptr;  /* List of (OspfT_Lsa_Router_Links_Info *) about attached links. */
	} OspfT_Lsa_Router_Links;

/* OspfT_Lsa_Network_Links: Data specific to network links advertisements. */
typedef struct OspfT_Lsa_Network_Links
	{
	IpT_Address		network_mask;		/* IP address mask for this network. */
	List *			router_list_ptr; 	/* List of attached routers (type int); identfied by router ID. */
	} OspfT_Lsa_Network_Links;

/* OspfT_Lsa_Network_Summary_Links: Data specific to summary links advertisements (type 3). */
/* OspfT_Lsa_ASBR_Summary_Links: Data specific to ASBR summary links (type 4).				*/
typedef struct OspfT_Lsa_Network_Summary_Links
	{
	IpT_Address					network_mask;		/* IP address mask for this network. */
	int							network_cost;		/* Cost to get to network from advertising router. */
	} OspfT_Lsa_Network_Summary_Links, OspfT_Lsa_ASBR_Summary_Links;

/* OspfT_Lsa_AS_External_Link_Type: Types of AS External links.	*/
typedef enum OspfT_Lsa_AS_External_Link_Type
	{
	OspfT_Lsa_AS_External_Link_Type_1 = 1,
	OspfT_Lsa_AS_External_Link_Type_2
	} OspfT_Lsa_AS_External_Link_Type;

typedef enum OspfT_Lsa_AS_External_V3_Flags
	{
	OspfC_Lsa_AS_External_V3_Flag_E = 0,
	OspfC_Lsa_AS_External_V3_Flag_F,
	OspfC_Lsa_AS_External_V3_Flag_T
	} OspfT_Lsa_AS_External_V3_Flags;

/* OspfT_Lsa_AS_External_Links: Data specific to AS External link state advertisements.	*/
/* Since AS External LSAs are stored in a router-wide list, the area in which they		*/
/* were installed or received needs to be recorded. This is done by using the area_id	*/
/* member below - which does not contribute to the size of the LS Update packet.		*/
typedef struct OspfT_Lsa_AS_External_Links
	{
	IpT_Address							network_mask;
	int									network_cost;
	OspfT_Lsa_AS_External_Link_Type		type;
	InetT_Address						forwarding_address;
	OspfT_Area_Id 						area_id;
	} OspfT_Lsa_AS_External_Links;

typedef struct OspfT_Lsa_V3_AS_External_Info
	{
	OpT_uInt8							flags;				/* EFT bits.								*/
	int									metric;
	InetT_Address_Range					dest_prefix;		/* size in packet depends on prefix length.	*/
	InetT_Address						forwarding_address;	/* optional field.							*/
	OspfT_Area_Id						area_id;			/* OPNET-specific field.					*/
	} OspfT_Lsa_V3_AS_External_Info;

/* ospf_v3 specific LSAs. */
typedef struct OspfT_Lsa_Link_Links
	{
	InetT_Address				link_local_intf_addr;
	List*						address_prefix_lptr;
	} OspfT_Lsa_Link_Links;

typedef struct OspfT_Address_Prefix
	{
	InetT_Address_Range		address_prefix;
	int						prefix_cost;
	int						intf_index; /* This field is for simulation purpose only */
	} OspfT_Address_Prefix;

typedef struct OspfT_Lsa_Intra_Area_Prefix_Links
	{
	OspfT_Lsa_Type				referenced_ls_type;
	int							referenced_link_state_id;
	OspfT_Router_Id				referenced_adv_rtr_id;
	List*						addr_prefix_lptr;
	} OspfT_Lsa_Intra_Area_Prefix_Links;

/* OspfT_Lsa_Inter_Area_Prefix_Links */
typedef struct OspfT_Lsa_Inter_Area_Prefix_Links
	{
	int							network_cost;		/* Cost to get to network from advertising router. */
	InetT_Address_Range*		address_prefix_ptr; /* Address range prefix */
	} OspfT_Lsa_Inter_Area_Prefix_Links;

/* OspfT_Lsa_Inter_Area_Router_Links */
typedef struct OspfT_Lsa_Inter_Area_Router_Info
	{
	int							network_cost;		/* Cost to get to network from advertising router. */
	OspfT_Router_Id				dest_rtr_id; 		/* Destination Router ID */
	} OspfT_Lsa_Inter_Area_Router_Info;


/* OspfT_Lsa: OSPF Link State Advertisement. */
typedef struct OspfT_Lsa
	{
	double				timestamp;					/* Time LSA was created. */
	OspfT_Lsa_Header *	lsa_header_ptr;				/* LSA header. */
	Boolean				replace;					/* Indicates whether LSA is slated for replacement. */
	int					rxmt_count;					/* Number of times this LSA appears on a retransmission list. */
	union											/* Type-specific information for LSA. */
		{	
		OspfT_Lsa_Router_Links *			lsa_router_links_ptr;
		OspfT_Lsa_Network_Links *			lsa_network_links_ptr;
		OspfT_Lsa_Network_Summary_Links *	lsa_summary_links_ptr;
		OspfT_Lsa_ASBR_Summary_Links *		lsa_asbr_summary_links_ptr;
		OspfT_Lsa_AS_External_Links *		lsa_as_external_links_ptr;
		OspfT_Lsa_Link_Links *				lsa_link_links_ptr;
		OspfT_Lsa_Intra_Area_Prefix_Links *	lsa_intra_area_prefix_links_ptr;
		OspfT_Lsa_Inter_Area_Prefix_Links * lsa_inter_area_prefix_links_ptr;
		OspfT_Lsa_Inter_Area_Router_Info * 	inter_area_router_info_ptr;
		OspfT_Lsa_V3_AS_External_Info*		v3_as_external_info_ptr;
		}				lsa_data;
	} OspfT_Lsa;

/***** Macro Definitions	*****/
/* The following macros indicate whether a Router LSA has the B, E, or V bit set.	*/
#define ospf_lsa_router_abr(lsa_ptr)	((lsa_ptr->lsa_header_ptr->type == OspfC_Lsa_Router_Links) ? \
		(lsa_ptr->lsa_data.lsa_router_links_ptr->router_options & OSPFC_LSA_ROUTER_ABR) : 0)

#define ospf_lsa_router_asbr(lsa_ptr)	((lsa_ptr->lsa_header_ptr->type == OspfC_Lsa_Router_Links) ? \
		(lsa_ptr->lsa_data.lsa_router_links_ptr->router_options & OSPFC_LSA_ROUTER_ASBR) : 0)

#define ospf_lsa_router_virtual_endpoint(lsa_ptr)	((lsa_ptr->lsa_header_ptr->type == OspfC_Lsa_Router_Links) ? \
		(lsa_ptr->lsa_data.lsa_router_links_ptr->router_options & OSPFC_LSA_ROUTER_VIRTUAL_ENDPOINT) : 0)


/***** Procedure Declarations *****/
void							ospf_lsa_pkg_init (void);
OspfT_Lsa *						ospf_lsa_create (OspfT_Lsa_Header *lsa_header_ptr);
OspfT_Lsa_Header *				ospf_lsa_header_create (OspfT_Lsa_Type lsa_type, \
									IpT_Address orig_router_id, IpT_Address link_state_id);
OspfT_Lsa_Router_Links *		ospf_lsa_router_links_create (void);
OspfT_Lsa_Router_Links_Info *	ospf_lsa_router_links_info_create (void);
OspfT_Lsa_Mpls_Info *			ospf_lsa_mpls_info_create (void);
OspfT_Lsa_Network_Links *		ospf_lsa_network_links_create (void);
OspfT_Lsa_Network_Summary_Links*ospf_lsa_summary_links_create (void);
OspfT_Lsa_ASBR_Summary_Links*	ospf_lsa_asbr_summary_links_create (void);
OspfT_Lsa_AS_External_Links*	ospf_lsa_as_external_links_create (void);
void							ospf_lsa_header_destroy (OspfT_Lsa_Header *lsa_header_ptr);
void							ospf_lsa_destroy (OspfT_Lsa *lsa_ptr, OspfT_Version ospf_version);
void							ospf_lsa_router_links_destroy (OspfT_Lsa_Router_Links *router_links_ptr);
void							ospf_lsa_router_links_info_destroy (OspfT_Lsa_Router_Links_Info *router_links_info_ptr);
void							ospf_lsa_mpls_info_destroy (OspfT_Lsa_Mpls_Info *mpls_info_ptr);
void							ospf_lsa_network_links_destroy (OspfT_Lsa_Network_Links *network_links_ptr);
void							ospf_lsa_summary_links_destroy (OspfT_Lsa_Network_Summary_Links *summary_links_ptr);
void							ospf_lsa_asbr_summary_links_destroy (OspfT_Lsa_ASBR_Summary_Links* asbr_summary_links_ptr);
void							ospf_lsa_as_external_links_destroy (OspfT_Lsa_AS_External_Links* as_ext_links_ptr);
OspfT_Lsa_Type					ospf_lsa_type_get (OspfT_Lsa *lsa_ptr);
OspfT_Lsa *						ospf_lsa_area_lookup (OspfT_Area *area_ptr, OspfT_Interface *intf_ptr, IpT_Address link_state_id, \
									IpT_Address adv_router_id, OspfT_Lsa_Type lsa_type);
OspfT_Lsa *						ospf_lsa_lookup (List *lsa_list_ptr, IpT_Address link_state_id, \
									IpT_Address adv_router_id, OspfT_Lsa_Type lsa_type, Boolean remove_lsa);
OspfT_Lsa_Header *				ospf_lsa_header_lookup (List *lsa_header_list_ptr, IpT_Address link_state_id, \
									IpT_Address adv_router_id, OspfT_Lsa_Type lsa_type);
void							ospf_lsa_remove (List *lsa_list_ptr, OspfT_Lsa *lsa_ptr);
void							ospf_lsa_header_remove (List *lsa_header_list_ptr, OspfT_Lsa_Header *lsa_header_ptr);
void							ospf_lsa_dbase_remove (OspfT_Router *router_ptr, OspfT_Interface *intf_ptr, OspfT_Lsa *lsa_ptr);
void							ospf_lsa_list_clear (List *lsa_list_ptr, OspfT_Version ospf_version);
int								ospf_lsa_compare (OspfT_Lsa_Header *lsa1_header_ptr, OspfT_Lsa_Header *lsa2_header_ptr);
void							ospf_lsa_list_purge (List *lsa_list_ptr, OspfT_Lsa *lsa_ptr);
void							ospf_lsa_neighbor_rxmt_list_purge (OspfT_Area *area_ptr, OspfT_Lsa *dbase_lsa_ptr);
void							ospf_lsa_header_list_purge (List *lsa_header_list_ptr, OspfT_Lsa_Header *lsa_header_ptr);
void							ospf_lsa_max_age_purge (OspfT_Router *router_ptr);
void							ospf_lsa_flush (OspfT_Lsa *lsa_ptr, OspfT_Area *area_ptr);
void							ospf_lsa_list_process (List *lsa_list_ptr, OspfT_Area *area_ptr, OspfT_Neighbor *rcvd_nbr_ptr, PrgT_Boolean is_dest_multicast);
void							ospf_lsa_ack_immediate_send_MANET (OspfT_Lsa *lsa_ptr, OspfT_Neighbor *nbr_ptr);
void							ospf_lsa_self_orig_rcvd (OspfT_Lsa *lsa_ptr, OspfT_Interface *interface_ptr);
void							ospf_lsa_ack_direct_send (OspfT_Lsa *lsa_ptr, OspfT_Neighbor *nbr_ptr);
void							ospf_lsa_ack_delayed_send (OspfT_Lsa *lsa_ptr, OspfT_Neighbor *nbr_ptr);
void							ospf_lsa_ack_delay_timer_handler (void *nbr_ptr, int intrpt_code);
void							ospf_lsa_list_print (List *lsa_list_ptr, char *lsdb_buffer, OspfT_Version);
void							ospf_lsa_print (OspfT_Lsa *lsa_ptr, char *lsdb_buffer, OspfT_Version);
void							ospf_lsa_header_print (OspfT_Lsa_Header *lsa_header_ptr, char *lsdb_buffer);
void							ospf_lsa_summary_links_print (OspfT_Lsa_Network_Summary_Links *summary_links_ptr, char *lsdb_buffer);
void							ospf_lsa_network_links_print (OspfT_Lsa_Network_Links *network_links_ptr, char *lsdb_buffer);
void							ospf_lsa_router_links_print (OspfT_Lsa_Router_Links *router_links_ptr, char *lsdb_buffer);
void							ospf_lsa_asbr_summary_links_print ( \
									OspfT_Lsa_ASBR_Summary_Links* asbr_summary_links_ptr, char *lsdb_buffer);
void							ospf_lsa_as_external_links_print ( \
									OspfT_Lsa_AS_External_Links* as_external_links_ptr, char *lsdb_buffer);
void							ospf_lsdb_ltrace_print (List *lsa_list_ptr);
void							ospf_lsdb_export_print (List *lsa_list_ptr);
void							ospf_lsa_spf_calc_schedule (OspfT_Router *router_ptr);

OspfT_Lsa *						ospf_lsa_copy (OspfT_Lsa *lsa_ptr);
OspfT_Lsa_Header *				ospf_lsa_header_copy (OspfT_Lsa_Header *lsa_header_ptr);
OspfT_Lsa_Router_Links *		ospf_lsa_router_links_copy (OspfT_Lsa_Router_Links *router_links_ptr);
OspfT_Lsa_Router_Links_Info *	ospf_lsa_router_links_info_copy (OspfT_Lsa_Router_Links_Info *info_ptr);
OspfT_Lsa_Mpls_Info *			ospf_lsa_mpls_info_copy (OspfT_Lsa_Mpls_Info *mpls_info_ptr);
OspfT_Lsa_Network_Links *		ospf_lsa_network_links_copy (OspfT_Lsa_Network_Links *network_links_ptr);
OspfT_Lsa_Network_Summary_Links *		ospf_lsa_summary_links_copy (OspfT_Lsa_Network_Summary_Links *summary_links_ptr);
OspfT_Lsa_ASBR_Summary_Links*	ospf_lsa_asbr_summary_links_copy ( \
									OspfT_Lsa_ASBR_Summary_Links* asbr_summary_links_ptr);
OspfT_Lsa_AS_External_Links*	ospf_lsa_as_external_links_copy ( \
									OspfT_Lsa_AS_External_Links* as_external_links_ptr);
void 							ospf_lsa_lazy_generate(void* v_state_ptr, int code);

int		ospf_v3_inter_area_link_state_id_get (InetT_Address addr);

/* Creat/Copy/destroy/print procs for new packet fields	(LSA_list and LSA_header_list)		*/

List* 								ospf_lsa_header_list_pkt_create(int);
List* 								ospf_lsa_list_pkt_create(int, OspfT_Version);

List* 								ospf_lsa_header_list_pkt_copy(List*);
List* 								ospf_lsa_list_pkt_copy(List*);

void 								ospf_lsa_header_list_pkt_destroy(List*);
void 								ospf_lsa_list_pkt_destroy(List*);

void 								ospf_lsa_header_list_pkt_print(void*, PrgT_List*);
void 								ospf_lsa_list_pkt_print(void*, PrgT_List*);


#define ospf_lsa_v3_as_external_fwd_address_is_set(as_external_info_ptr)	\
		(((as_external_info_ptr)->flags & (0x01<<OspfC_Lsa_AS_External_V3_Flag_F)) != 0)

/* If E bit is set, it is type 2, else it is type 1.	*/			
#define ospf_lsa_v3_as_external_metric_type_get(as_external_info_ptr)	\
		((((as_external_info_ptr)->flags & (0x01<<OspfC_Lsa_AS_External_V3_Flag_E)) == 0) ? OspfT_Lsa_AS_External_Link_Type_1 : OspfT_Lsa_AS_External_Link_Type_2)			

void	ospf_lsa_v3_as_external_metric_type_set (OspfT_Lsa_V3_AS_External_Info* as_external_info_ptr, OspfT_Lsa_AS_External_Link_Type metric_type);				

/** API to set and get AS external fields, will work on both v2 and v3 versions.	**/		
void 							ospf_lsa_as_external_metric_set (OspfT_Lsa* lsa_ptr, int metric);
int								ospf_lsa_as_external_metric_get (OspfT_Lsa* lsa_ptr);
void							ospf_lsa_as_external_metric_type_set (OspfT_Lsa* lsa_ptr, OspfT_Lsa_AS_External_Link_Type type);
OspfT_Lsa_AS_External_Link_Type ospf_lsa_as_external_metric_type_get (OspfT_Lsa* lsa_ptr);
void 							ospf_lsa_as_external_area_id_set (OspfT_Lsa* lsa_ptr, OspfT_Area_Id area_id);
OspfT_Area_Id 					ospf_lsa_as_external_area_id_get (OspfT_Lsa* lsa_ptr);
InetT_Address_Range 			ospf_lsa_as_external_dest_prefix_get_fast (OspfT_Lsa* lsa_ptr);
InetT_Address					ospf_lsa_as_external_dest_network_get_fast (OspfT_Lsa* lsa_ptr);
void							ospf_lsa_as_external_dest_prefix_set (OspfT_Lsa* lsa_ptr, InetT_Address dest_addr, InetT_Subnet_Mask mask);
InetT_Subnet_Mask				ospf_lsa_as_external_smask_get (OspfT_Lsa* lsa_ptr);
void							ospf_lsa_as_external_fwd_addr_set (OspfT_Lsa* lsa_ptr, InetT_Address fwd_addr);	
InetT_Address					ospf_lsa_as_external_fwd_addr_get_fast (OspfT_Lsa* lsa_ptr);
OspfT_Lsa*						ospf_lsa_as_external_create (InetT_Address dest_addr, InetT_Subnet_Mask mask, InetT_Address fwd_addr, int metric, 
									OspfT_Lsa_AS_External_Link_Type metric_type, OspfT_Version ver, OspfT_Router_Id router_id);
OspfT_Lsa*						ospf_lsa_v3_as_external_lookup (List* as_external_lsa_lptr, InetT_Address_Range* dest_prefix, OspfT_Router_Id originating_router_id, Boolean remove_lsa);

OspfT_Lsa_Inter_Area_Router_Info* ospf_v3_lsa_inter_area_router_info_copy (OspfT_Lsa_Inter_Area_Router_Info*);
void							ospf_v3_lsa_inter_area_router_info_destroy (OspfT_Lsa_Inter_Area_Router_Info*);	
void							ospf_v3_lsa_inter_area_router_info_print (OspfT_Lsa_Inter_Area_Router_Info*, char* buffer);		


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif
