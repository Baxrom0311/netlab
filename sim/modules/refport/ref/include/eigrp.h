/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/eigrp.h (25973 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_cmn_rte_table.ex.c.
 */
/* eigrp.h								*/
/* Definitions for EIGRP protocol model.*/

/****************************************/
/*      Copyright (c) 1987-2008       */
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/
/* Protect against multiple includes. 	*/
#ifndef	_EIGRP_H_INCLUDED_
#define _EIGRP_H_INCLUDED_

#if defined (__cplusplus)
extern "C" {
#endif

#include "ip_acl_support.h"
#include "ip_cmn_rte_table.h"
#include <ip_rte_map_support.h>
#include 	<ip_rte_support.h>

/* The following connection types specify the type  */
/* of connection to be set up for EIGRP and other   */
/* application data e.g. in an ATM network. For     */
/* EIGRP messages, connection type 1 is set up      */
/* (less connection bandwidth), whereas for other   */
/* data, connection type 0 is used.                 */
#define     CONNECTION_CLASS_0          0
#define     CONNECTION_CLASS_1          1

/* Start time jitter in seconds.				*/
#define	EIGRPC_START_TIME_JITTER	0.00001

/* A constant that signifies that EIGRP process is run in a passive mode.	*/
#define	EIGRP_PASSIVE_IFACE 			-1

/* Constants that are used for interrupt codes.	*/
#define EIGRPC_START				  		-98
#define EIGRPC_SHUTDOWN				  		-99

/* Macro Definitions. */
#define		MIN(x,y)				((x)<(y)?(x):(y))
#define		MAX(x,y)				((x)>(y)?(x):(y))

/* Variable to hold the multicast address for all EIGRP routers.	*/
extern IpT_Address					EigrpI_Mcast_Address;

/* Enumerated constants to indicate simulation		*/
/* efficiency mode.									*/
typedef enum
	{
	EigrpC_Sim_Eff_Disabled,
	EigrpC_Sim_Eff_Enabled
	} EigrpT_Sim_Eff_Mode;

/* Enumerated constants to indicate traffic sharing mode.*/
typedef enum
    {
	EigrpC_Traffic_Share_Minimum,
    EigrpC_Traffic_Share_Balanced
	} EigrpT_Traffic_Share;

/* Enumerated constants specifiying the metric offset direction.*/
typedef enum
    {
	EigrpC_Metric_Offset_In = 0,
	EigrpC_Metric_Offset_Out
	} EigrpT_Metric_Offset_Dir;

/* External protocol ID.                            */
typedef enum
    {
	EigrpC_Ext_Protocol_UNDEF = OPC_INT_UNDEF,
    EigrpC_Ext_Protocol_IGRP = 1,
    EigrpC_Ext_Protocol_EIGRP,
    EigrpC_Ext_Protocol_Static_Route,
    EigrpC_Ext_Protocol_RIP,
    EigrpC_Ext_Protocol_Hello,
    EigrpC_Ext_Protocol_Ospf,
    EigrpC_Ext_Protocol_IS_IS,
    EigrpC_Ext_Protocol_EGP,
    EigrpC_Ext_Protocol_BGP,
    EigrpC_Ext_Protocol_Conn_Link = 11
    } EigrpT_Ext_Protocol_ID;

/* Access List Data Structure.   */
typedef struct
	{
	IpT_Address       address; 
	IpT_Address       wild_card;
	} EigrpT_Access_Element;

/* Offset data structure.    */
typedef struct
	{
	IpT_Acl_List*                  access_list_ptr;
	EigrpT_Metric_Offset_Dir       direction;
    int                            offset;
	} EigrpT_Offset;

/* Offset Table.            */
typedef struct
	{
	int                            num_offsets;
	EigrpT_Offset**                offset_array;
	} EigrpT_Offset_Table;

/* Summary status.                                  */
typedef enum
    {
	EigrpC_Summary_None,
	EigrpC_Summary_Manual_Addr,
	EigrpC_Summary_Auto_Addr,
	EigrpC_Summarized_Addr
	} EigrpT_Summary;


/* Macros to get summary status of destination in a topology table or route in a routing table.	*/
#define eigrp_dest_is_explicit(_rte_ptr)  ((Boolean) ((EigrpC_Summary_None == _rte_ptr->summary_status) || (EigrpC_Summarized_Addr == _rte_ptr->summary_status)))
#define eigrp_dest_is_manual_summary(_rte_ptr)  ((Boolean) (EigrpC_Summary_Manual_Addr == _rte_ptr->summary_status))
#define eigrp_dest_is_auto_summary(_rte_ptr)  ((Boolean) (EigrpC_Summary_Auto_Addr == _rte_ptr->summary_status))


/* Destination type.  */
typedef enum
    {
	EigrpC_Dest_Type_Explicit,
	EigrpC_Dest_Type_Summary,
	EigrpC_Dest_Type_Any
	} EigrpT_Dest_Type;

/* Constants used during route table import.		*/
#define EIGRPC_ROUTE_TABLE_HEADER_ROW			3

#define EIGRPC_ROUTE_TABLE_HNAME_LIST_CLMN	    	0	
#define EIGRPC_ROUTE_TABLE_HNAME_LIST_ROW		2	

#define EIGRPC_ROUTE_TABLE_DEST_NTWRK_CLMN		0	
#define EIGRPC_ROUTE_TABLE_NETMASK_CLMN			1	
#define EIGRPC_ROUTE_TABLE_ROUTE_COUNT_CLMN		2	

#define EIGRPC_ROUTE_RECORD_SUCCESSOR_CLMN		0	
#define EIGRPC_ROUTE_RECORD_INTF_INDEX_CLMN		1	
#define EIGRPC_ROUTE_RECORD_COST_CLMN			2
#define EIGRPC_ROUTE_RECORD_ADV_COST_CLMN		3	
#define EIGRPC_ROUTE_RECORD_TYPE_CLMN			4
#define EIGRPC_ROUTE_RECORD_PROC_ID_CLMN		5
#define EIGRPC_ROUTE_RECORD_DELAY_CLMN			6	
#define EIGRPC_ROUTE_RECORD_BANDWIDTH_CLMN		7	
#define EIGRPC_ROUTE_RECORD_RELIABILITY_CLMN	8	
#define EIGRPC_ROUTE_RECORD_LOAD_CLMN			9	
#define EIGRPC_ROUTE_RECORD_MTU_CLMN			10	
#define EIGRPC_ROUTE_RECORD_HOPCOUNT_CLMN		11	
#define EIGRPC_ROUTE_RECORD_EXT_ORIG_RTR_CLMN	12
#define EIGRPC_ROUTE_RECORD_EXT_METRIC_CLMN		13
#define EIGRPC_ROUTE_RECORD_EXT_PROT_CLMN		14

#define EIGRPC_ROUTE_TABLE_DEST_CLMN_COUNT		3	
#define EIGRPC_ROUTE_TABLE_ROUTE_CLMN_COUNT		12	
#define EIGRPC_ROUTE_TABLE_ROUTE_EXT_DATA_CLMN_COUNT	3

#define EIGRPC_IMPORT_INVLD_CLMN_NUM    		-1

#define EIGRPC_ROUTE_TABLE_HNAME_LIST_CLMN_ERR		98	
#define EIGRPC_ROUTE_TABLE_DEST_NTWRK_CLMN_ERR		99	

/* Invalid index.*/
#define EIGRPC_INDEX_INVALID                    -2

/* Maximum values for the metrics					*/

/* Max delay is 167 seconds or 167 * 1000000 micro secs	*/
/* And we specify the delay in 10 * u.seconds in model	*/
#define EIGRPC_MAX_DELAY                    	((167 * 1000000) / 10)
#define EIGRPC_MAX_LOAD                    		255
#define EIGRPC_MAX_RELIABILITY             		255
#define EIGRPC_MAX_MTU             				8192


/** Data Structures	**/

/* Data structure to contain the information		*/
/* maintained for each destination network in the	*/
/* EIGRP topology table.							*/
typedef struct
	{
	int				dest_net_mask;		/* IP subnet mask of the destination			*/
									    /* represented with the number of 1's in the 	*/
										/* mask.										*/	
	
	int				successor_count;	/* Number of successors. 						*/

	int				route_count;		/* Number of known routes to the destination. 	*/	

	int				query_count;		/* Used when the destination is in active		*/
										/* state. Contains the number of the queries	*/
										/* that are not replied yet.					*/
	
	EigrpT_Summary  summary_status;		/* The following fields are used for simulation */
										/* efficiency when Address Summary is used.		*/
										/* Specifies whether this is a summary,         */
                                        /* summarized or other destination.             */

	char			status;				/* (P)assive or (A)ctive. 						*/
	
	double			fd;					/* Feasible distance to the destination.		*/
	
	double			best_cost;			/* The least cost to the destination (i.e. the	*/
										/* cost of the best route), which can be		*/
										/* different from the feasible distance.		*/
	
	IpT_Address		dest_net_addr;		/* IP address of the destination. 				*/
	
	IpT_Address		query_neighbor;		/* Also used when the status is active.			*/
										/* Contains the IP address of the neighbor		*/
										/* whose query made the destination active.		*/
										/* Hence a reply will be sent to this neighbor	*/
										/* when the destination becomes passive again.	*/

	List*  			route_lptr;			/* List of routes to the destination.	 		*/
	} EigrpT_Destination;


/* EIGRP topology table data structure.	*/
typedef struct
    {
    int						num_destinations;	/* Total number of entries.				*/

	List*                   dest_lptr;          /* List  of destinations that can be	*/
												/* reached using this table.		    */

    } EigrpT_Topology_Table;


/* Define a convenient way of accessing the topology table information.	*/
typedef	EigrpT_Topology_Table *	EigrpT_Topology_Table_Ptr;


/* Data structure to contain the information		*/
/* maintained for each destination network in the	*/
/* EIGRP route table.								*/
typedef struct
	{
	int             dest_net_mask;  /* IP subnet mask of the destination            */ 
									/* represented with the number of 1's in the    */ 
									/* mask.                                        */

	int				route_count;	/* Count of the routes to the destination.		*/
	
	EigrpT_Summary  summary_status;     /* The following fields are used for simulation */
										/* efficiency when Address Summary is used.		*/
										/* Specifies whether this is a summary,         */
                                        /* summarized or other destination.             */


	IpT_Address		dest_net_addr;	/* Destination network's IP address.			*/


	List*			route_lptr;		/* List of EigrpT_Routes to the destination.	*/ 
									/* Note that EIGRP maintains multiple routes to	*/
									/* any given destination network, if available.	*/

 
	List*           out_ifaces_lptr;    /* List of interfaces on which the routes for   */
                                        /* this destination should be advertized. Each  */
	                                    /* interface is identified by its index.        */
	                                    /* Applicable only if this is summary or        */
	                                    /* summarized address. Otherwise set to OPC_NIL.*/

	} EigrpT_Route_Table_Destination;


/* EIGRP route table data structure.				*/
typedef struct
    {
	int							admin;	         	/* User configured weight given to eigrp 			*/
	
	int							ext_admin;			/* User configured weight for external eigrp routes	*/	
	
	int							num_destinations;	/* Total number of entries.			  				*/

	EigrpT_Traffic_Share        traffic_share;   	/* Specifies the traffic share mode.     			*/ 
	
	IpT_Rte_Proc_Id				routeproc_id;	 	/* This routing process's ID						*/
	
	IpT_Rte_Proc_Id				ext_routeproc_id;	/* The corresponding external routing process ID	*/ 

	List*                       dest_lptr;       	/* List of destinations that can be	  				*/
													/* reached using this table.		      			*/
	
	OmsT_Convergence_Handle		convergence_handle;	/* Used to trigger routing convergence statistics   */
													/* for EIGRP. Only changes to the route table are   */
													/* taken into account for convergence.				*/

	IpT_Cmn_Rte_Table*			ip_rte_table_ptr; 	/* Pointer to IP (common or VRF) route table.		*/

	InetT_Prefix_Distance**		eigrp_per_prefix_distance_array_pptr;
	
	int							eigrp_per_prefix_distance_array_size;
    } EigrpT_Route_Table;


/* Define a convenient way of accessing the route table information.	*/
typedef	EigrpT_Route_Table *	EigrpT_Route_Table_Ptr;

/* Data structure carrying information about external protocol and the metric from  */
/* which we redistributed into EIGRP.                                               */
typedef struct
    {
    IpT_Address	   			orig_router;          	/* Originating router.                     */
    double         			ext_prot_metric;      	/* External protocol metric. Used only for */
													/* redistribution from IGRP.               */
    EigrpT_Ext_Protocol_ID  ext_prot_id; 			/* External protocol ID.                   */
	} EigrpT_External_Data;


/* Data structure to contain information about each */
/* route to a given destination network.            */
typedef struct
	{
	int				intf_index;		/* Index in IP interface information			*/
									/* specification (i_th row in the compound		*/
								 	/* attribute specification).					*/

	int				hopcount;		/* Count of the hops over the entire road.		*/

	Boolean			connected;		/* Flag that indicates whether we are directly	*/
									/* connected to the destination network.		*/

	double			cost;			/* Cost to the destination from current node	*/
									/* using this route.							*/

	double			advertised_cost;/* Lowest cost to the destination from			*/
									/* successor (next hop).						*/

	double			delay;			/* Total link delays over the entire route.		*/

	double			bandwidth;		/* Minimum link bandwidth over the entire route.*/

	double			reliability;	/* Minimum reliability over the entire route.	*/

	double			load;			/* Maximum load over the entire route.			*/

	double			mtu;			/* Minimum mtu over the entire route.			*/

	IpT_Address     successor_addr;	/* The IP address of the successor (next hop)	*/
									/* to be used to get to the destination.		*/
	
	EigrpT_External_Data* ext_data_ptr;	/* Specifies the external data for the 		*/
	                                /* Used only for an external routes.		    */ 
	} EigrpT_Route;


/* Data structure that contains route and destination address and is used for       */
/* summarized routes.                                                               */
typedef struct
	{
	EigrpT_Route*  route_ptr;
	int             dest_net_mask;  /* IP subnet mask of the destination            */ 
									/* represented with the number of 1's in the    */ 
									/* mask.                                        */

	IpT_Address		dest_net_addr;	/* Destination network's IP address.			*/
	} EigrpT_Summary_Route;


/* Data structure that is used to store information	*/
/* about the neighbor routers. This data is kept	*/
/* under the node's interface table.				*/
typedef struct
	{
	IpT_Address		address;		/* IP address of the neighbor.					*/

	double			hold_time;		/* The maximum time allowed between two			*/
									/* consecutive hello packets from the neighbor. */
									/* If no hello is heard from the neighbor		*/
									/* within this duration then it is considered	*/
									/* as down. Hold time is usually three times of	*/
									/* the hello interval. 							*/

	Evhandle		hold_timer;		/* Handle to the self interrupt that will 		*/
									/* indicate the expiration of the hold timer	*/
									/* for this neighbor. When a hello is received	*/
									/* this event should be cancelled and a new one	*/
									/* should be scheduled.							*/

	List*			queue_plptr;	/* Count of the packets in the packet queue. 	*/
									/* Implemented as the packet queue. 			*/
	} EigrpT_Neighbor;


/* Data structure that contains EIGRP related data	*/
/* for an IP interface that is used on this node.	*/
typedef struct
	{
	Boolean				eigrp_used;		/* Flag that is set to OPC_TRUE if the routing	*/
										/* protocol deployed on this interface is EIGRP.*/

	Boolean         	split_hor_flag; /* Specifies whether this interface enables     */
                                    	/* split horizon.                               */ 

	int					mtu;			/* The MTU size of the interface.				*/

	Objid           	conn_link_objid;/* Object identifier of the link connected to 	*/
										/* this interface.     							*/

	double				hello_period;	/* Period of hello messages that are sent thru	*/
										/* this interface.								*/
	                                	/* It is set to EIGRP_PASSIVE_IFACE if the      */
	                                	/* interface is passive.                        */

	double				hold_time;		/* Duration how long the neighbors reached via	*/
										/* this interface should wait for a hello from  */
										/* this node before considering it as down. 	*/
										/* This value is usually three times of hello	*/
										/* period.										*/

	double				delay;			/* Interface delay.								*/



	IpT_Address			intf_addr;		/* IP address of the interface.					*/

	IpT_Address			intf_mask;		/* IP subnet mask of the interface.				*/

	IpT_Address			dest_net_addr;	/* IP address of the destination network        */
	                                    /* reached  through this interface.				*/

	IpT_Acl_Filter_Info*	filter_ptr; /* Holds route filter information. 				*/

	List*				neighbors_lptr;	/* List of neighbors (EigrpT_Neighbor's) that	*/
										/* are learned through this interface.			*/

	EigrpT_Offset_Table*  offset_table;  /* Table of offsets configured for the intf.    */

	} EigrpT_Interface_Info;


/* EIGRP interface information table data structure.    */
typedef struct
	{
	int                        num_interfaces;		/* Total number of entries.		*/

	EigrpT_Interface_Info**    intf_info_ptr_array; /* Dynamic array that composes  */
													/* the interface info table.	*/
	} EigrpT_Interface_Info_Table;

/* Define a convenient way of accessing the interface table information.    */
typedef EigrpT_Interface_Info_Table *    EigrpT_Interface_Info_Table_Ptr;


/* Data structure for TLVs of type EIGRP parameters used in hello packets.	*/
typedef struct
	{
	int				type;		/* Set to 0x0001 to indicate it is a parameters TLV.*/

	int				length;		/* Size of TLV in bits (set to 96 bits).			*/

	double			value;		/* The only parameter passed in this TLV is the 	*/
								/* hold time value for that interface. Metric		*/
								/* computation coefficients are not sent since		*/
								/* they are modeled globally.						*/
	} EigrpT_Parameters_Tlv;

/* Data structure for TLVs of type EIGRP IP Routes.									*/
typedef struct
	{
	int				type;		/* Set to 0x0102 to indicate it is an IP Internal	*/
								/* Route.											*/
	int				length;		/* Size of TLV in bits (set to 224 bits).			*/

	/* Each of the following field represents the field of an EIGRP IP		*/
	/* Internal Route TLV with the same name.								*/
	int				hopcount;
	int				prefix_length;
	double			delay;
	double			bandwidth;
	double			mtu;
	double			reliability;
	double			load;
	IpT_Address	    next_hop;
	IpT_Address 	destination;

	/* The following field does not exist in standard EIGRP IP Internal		*/
	/* Route TLV, but it has been added to the data structure for			*/
	/* efficiency purposes. This field does not affect the size of the TLV.	*/
	double			cost;

	/* The following field is used if the route was source by another		*/
	/* protocol. It carries the metric, protocol ID and IP address of the	*/
	/* sourcing router.	This field is set to NIL for internal routes.		*/
	EigrpT_External_Data*	ext_data_ptr;

	} EigrpT_Route_Tlv;


typedef enum
    {
	EigrpC_Event_Msg_Rcvd,
	EigrpC_Event_Node_Fail,
    EigrpC_Event_Node_Rec,
	EigrpC_Event_Link_Fail,
    EigrpC_Event_Link_Rec,
    EigrpC_Event_Redistr
	} EigrpT_Event_Type;

typedef struct
	{
	Packet*                pkt_ptr;
	Ici*                   ici_ptr;
    EigrpT_Event_Type      ev_type;
	int					   intf_index;		/* Used as the index of failed link, soa s child process does nto need to find it again.	*/
	} EigrpT_Event;


typedef struct
	{
    /* Stored if simulation tracing and debugging is enabled. */
	Boolean	                        debug_mode;
	
	/* Specifies whether auto-summarization is enabled for this node. */
	Boolean	                        auto_summary_status;
	
	/* Indicates the EIGRP simulation efficiency mode. When	enabled	 */
    /* no EIGRP activities take place after the global "Eigrp Stop	 */
    /* Time" specification.											 */
	EigrpT_Sim_Eff_Mode	            sim_eff_mode;
	
	Objid							module_objid;

	IpT_Rte_Module_Data*	        ip_module_data_ptr;
	
	List*							import_rte_table;

	/* Time at which EIGRP process stops if the EIGRP     */
    /* sim. efficiency is enabled.                        */
	double                          stop_time;

    /* Statistic handle used for recording local statistics */
    /* on routing update traffic sent in bits/sec.          */
    Stathandle	                    module_bits_sent_hndl;

    /* Statistic handle used for recording local statistics */
    /* on routing update traffic sent in packets/sec.       */
    Stathandle	                    module_packets_sent_hndl;

    /* Statistic handle used for recording global statistics */
    /* on routing update traffic sent in bits/sec.           */
    Stathandle	                    global_bits_sent_hndl;

	} EigrpT_Module_Sv;


/* Structure that will hold the redistribution parameters for various protocols */
typedef struct
	{
	double		load;
	double		reliability;
	double		mtu;
	double		bandwidth;
	double		delay;
	} EigrpT_Redist_Set;

typedef struct
	{
	/* Specifies whether manual summary is supported on at least	 */
    /* one interface in the network. This variable is used to 		  */
    /* optimize processing in a case summarization is not used.		 */
	Boolean	                        manual_summary_status;
		
	/* AS/process number.                                 */
    int                   			as_id;
	
	/* Index of this AS. Thsi is the index of the array 	*/
	/* of all ASs supported on the node.					*/
	int								as_index;

	/* This Process EIGRP Router ID							*/
	IpT_Router_Id                   router_id;
	
    /* Specifies the variance allowed on the metrics of    */
    /* the routes kept in the routing table. If a metric   */
    /* for a route is calculated to be greater than the    */
    /* variance times the best metric in the routing table */
    /* for the route's destination, then it will not be    */
    /* stored in the routing table.                        */
    /*                                                     */
    /* NOTE that with Cisco's release 8.2, the variance    */
    /* feature was not implemented (i.e., set to 1.0).     */
    /* Changing it to a higher value may result in         */
    /* routing loops.                                      */
    int	                  			variance;

    /* Relative weight given to a routing protocol */
	int	                  			admin_distance;

    /* Relative weight given to a route redistributed into EIGRP.	 */
	int	                  			ext_admin_distance;

    /* Metric computation coefficient K1. */
	int	                  			K1;

    /* Metric computation coefficient K2. */
	int	                  			K2;

    /* Metric computation coefficient K3. */
	int	                 			K3;

    /* Metric computation coefficient K4. */
	int	                  			K4;

    /* Metric computation coefficient K5. */
	int	                  			K5;
	
	/* Time at which EIGRP routing process starts after   */
    /* getting configuration complete indication from IP. */
	double	              			start_time;
	
	IpT_Rte_Proc_Id					eigrp_unique_proc_id;

	IpT_Rte_Proc_Id					ext_eigrp_unique_proc_id;

	/* Process handle of the routing process.             */
	Prohandle             			process_handle;

    /* Table of metric offsets configured on this node.	 */
	EigrpT_Offset_Table*  			offset_tbl_ptr;

    /* The EIGRP topology table maintained by the surrounding node. */
	EigrpT_Topology_Table_Ptr		topology_table;

    /* The EIGRP route table maintained by the surrounding node. */
	EigrpT_Route_Table_Ptr			route_table;

    /* The EIGRP IP interface info table maintained by the 	  */
    /* surrounding node.                                      */
	EigrpT_Interface_Info_Table_Ptr	eigrp_interface_table;

	IpT_Acl_Filter_Info*	        main_filter_info_ptr;

	/* Redistribution route filters for each protocol.		*/
	IpT_Acl_List**					redist_filter_array;

	EigrpT_Redist_Set				default_metric;	
	
	/* Statistic handle used for recording local statistics */
    /* on routing update traffic sent in bits/sec.          */
	Stathandle	local_bits_sent_hndl;

    /* Statistic handle used for recording local statistics */
    /* on routing update traffic received in bits/sec.      */
	Stathandle	local_bits_received_hndl;

    /* Statistic handle used for recording local statistics */
    /* on routing update traffic sent in packets/sec.       */
	Stathandle	local_packets_sent_hndl;

    /* Statistic handle used for recording local statistics */
    /* on routing update traffic sent in packets/sec.       */
	Stathandle	local_route_table_size_hndl;

    /* Statistic handle used for recording local statistics */
    /* on the size of routing table.   						               */
	Stathandle	local_packets_received_hndl;

	char*		vrf_name;
	} EigrpT_AS_Params;


/* The metric computation assumes a fixed topological	*/
/* delay based on the underlying media type.  A list	*/
/* containing elements of the following datatype is		*/
/* used to store this information.						*/
typedef struct
	{
	double		media_speed;	/* Data rate at which the media operates.	*/
								/* This is different than the bandwidth		*/
								/* component use in metric computation.		*/

	double		delay;			/* Topological delay for each network. This	*/
								/* value is derived from the file specified	*/
								/* for the simulation attribute: EIGRP		*/
								/* Metric Component Specification File	*/

	double		bandwidth;		/* Indicates inverse bandwidth in bits/sec	*/
								/* scaled by a factor of 1E+10 (e.g., if	*/
								/* the specified network data rate is		*/
								/* "N" Kbps, it is "10000000 / N".)			*/
	} EigrpT_Fixed_Metric_Components;



typedef struct
	{
	double					hello;
	double					hold;
	double					delay;
	Boolean					split_horizon_flag;
	IpT_Acl_Filter_Info*	filter_info_ptr;
	} EigrpT_Intf_Attr;


typedef struct
	{
    /* Topological delay for the interface on which a current    */
    /* packet has been received. Computed from the global table  */
    /* of values provided in "eigrp_metric_compute_support.gdf". */
	double	interface_delay;
	
	/* Bandwidth of the interface on which a current packet   */
    /* has been received. Computed from the global table of   */
    /* values provided in "eigrp_metric_compute_support.gdf". */
	double	interface_bandwidth;

    /* Current load (measure of channel occupancy) on the    */
    /* interface over which the existing packet is received. */
	int	    interface_load;

    /* Current reliability of the interface over which the */
    /* existing packet has been received.                  */
	int	    interface_reliability;

    /* Maximum transfer unit of the interface on which the */
    /* current packet is received.         		   		         */
	int	    interface_mtu;
	} Eigrp_Metric_Elements;


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _EIGRP_H_INCLUDED_ */
