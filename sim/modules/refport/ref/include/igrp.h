/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/igrp.h (8212 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of igrp/igrp_notif_log_support.ex.c.
 */
/* igrp.h								*/
/* Definitions for IGRP protocol model.	*/
/****************************************/
/*  	Copyright (c) 1987-2008       */
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_IGRP_H_INCLUDED_
#define _IGRP_H_INCLUDED_

#include <ip_acl_support.h>
#include <ip_rte_map_support.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* Global Definitions. */
#define		IP_NEXT_ADDR_UNDEFINED		-1
#define		IP_BROADCAST_NODE_ADDR		-1
#define		IP_BROADCAST_NET_ADDR		-1

#define		IGRPC_COMMAND_UPDATE		1
#define		IGRPC_COMMAND_REQUEST		2
#define		IGRPC_METRIC_INFINITY		0x7FFFFFFF

/* The following connection types specify the type	*/
/* of connection to be set up for IGRP and other	*/
/* application data e.g. in an ATM network. For		*/
/* IGRP messages, connection type 1 is set up (less	*/
/* connection bandwidth), whereas for other data,	*/
/* connection type 0 is used.						*/
#define		CONNECTION_CLASS_0			0
#define		CONNECTION_CLASS_1			1
	
/* Maximum values for the metrics					*/

/* Max delay is 167 seconds or 167 * 1000000 micro secs	*/
/* And we specify the delay in 10 * u.seconds in model	*/
#define IGRPC_MAX_DELAY                    	((167 * 1000000) / 10)
#define IGRPC_MAX_LOAD                    		255
#define IGRPC_MAX_RELIABILITY             		255
#define IGRPC_MAX_MTU             				8192

/* This constant is used to normalize the interface bandwidth.	*/
/* This value is divided by the interface bandwidth to yield 	*/
/* the normalized bandwidth, which is used in route metric		*/
/* computations. Care must be taken to convert the interface	*/
/* bandwidth into Kbps when using this factor.					*/
#define IGRPC_BW_NORMALIZATION_FACTOR_KBPS 10000000.0

/* Enumerated constant to indicate how the route	*/
/* to a given destination network was learnt.		*/
typedef enum 
	{
	IgrpC_Net_Unknown,
	IgrpC_Net_Directly_Connected,
	IgrpC_Net_Learned_From_Igrp,
	IgrpC_Net_Learned_External
	} IgrpT_Net_Type;

/* Enumerated constants to indicate simulation		*/
/* efficiency mode.									*/
typedef enum
	{
	IgrpC_Sim_Eff_Disabled,
	IgrpC_Sim_Eff_Enabled
	} IgrpT_Sim_Eff_Mode;

/* Data Structures */

/* Data structure to contain information about each	*/
/* route to a given destination network.			*/
typedef struct
	{
	IpT_Address		next_net_addr;	/* The IP address of the next hop to be used to	*/
									/* get to the desination (also called transit	*/
									/* network address to get to the destination.)	*/ 

	int				out_intf_index;	/* Indicates the local "interface to be used"	*/
									/* when sending a packet to the dest network.	*/

	double			metric;			/* The composite metric of this route (computed	*/
									/* based on the values of delay, mtu, etc.)		*/

	Evhandle		timeout_timer;	/* Timer to indciate when the route would time-	*/
									/* out -- restarted upon route update.			*/

	double			delay;			/* Delay to the destination network.			*/

	double			bandwidth;		/* Minimum bandwidth to the destination -- this	*/
									/* is the minimum across all intermediate hops.	*/

	double			mtu;			/* Minimum MTU to the destination network.		*/

	double	 		reliability;	/* Minimum reliability to the dest network.		*/

	double			load;			/* Maximum load to the destination network.		*/

	int				hopcount;		/* Number of hops to the destination network.	*/

	double			remote_metric;	/* Next hop's composite metric for the dest.	*/
	} IgrpT_Route; 

/* Data structure to contain the information		*/
/* maintained for each destination network.			*/
typedef struct
	{
	IpT_Address		dest_net_addr;	/* Destination network's IP address.			*/

	Boolean			valid;			/* Flag to indicate if there is a valid entry	*/
									/* for this destination network.				*/

	IgrpT_Net_Type	learnt_from;	/* Denotes how the route to this destination	*/
									/* was learnt (directly connected or thru IGRP)	*/

	double			best_metric;	/* Best metric from the list of routes to this	*/
									/* destination network.							*/

	Boolean			holddown;		/* Flag to indicate if the routing entry for 	*/
									/* this network is in holddown.					*/

	Evhandle		holddown_timer;	/* Handle to indicate holddown timer event.		*/
									/* Hold down causes a router to ignore routing	*/
									/* updates for a period of time after the route	*/
									/* has been declared unreachable.				*/

	Evhandle		flush_timer;	/* Restarted upon destination update. The flush	*/
									/* timer is maintained to indicate how much		*/
									/* time should pass before a route is flushed	*/
									/* from the routing table.						*/

	List*			route_lptr;		/* List of IgrpT_Routes to the destination.		*/ 
									/* Note that IGRP maintains multiple routes to	*/
									/* any given destination network, if available.	*/
	} IgrpT_Destination;

/* Data structure to contain information about each */
/* routing update.									*/
typedef struct
	{
	IpT_Address		dest_net_addr;	/* Destination network's IP address.            */
	double			delay;			/* Delay to the destination network.            */
	double			bandwidth;		/* Minimum bandwidth to the destination -- this */
									/* is the minimum across all intermediate hops. */
	double			mtu;			/* Minimum MTU to the destination network.      */
	double			reliability;	/* Minimum reliability to the dest network.     */
	double			load;			/* Maximum load to the destination network.     */
	int				hopcount;		/* Number of hops to the destination network.   */
	} IgrpT_Rte_Update;

/* Define convenient way of accessing the route update information.	*/
typedef IgrpT_Rte_Update*	IgrpT_Rte_Update_Ptr;
typedef struct
    {
    int						num_updates;
    IgrpT_Rte_Update_Ptr	update_array;
    } IgrpT_Rte_Update_Set;

/* Routing table data structure.	*/
typedef struct
    {
	int						admin;			/* IP Routing weight of this protocol */
	IpT_Rte_Proc_Id			routeproc_id;	/* ID of this IGRP routing process		*/
    int						num_entries;	/* Total number of entries.				*/
	List*					ip_intf_lptr;	/* Pointer to the list of interfaces	*/
											/* maintained by ip. This will be used	*/
											/* by the igrp_route_install process to	*/
											/* figure out the interface to be used	*/
											/* to reach the next hop of the route	*/
    IgrpT_Destination**		dest_ptr_array;	/* Dynamic array of destinations that	*/
											/* can be reached using this table.		*/
	
	InetT_Prefix_Distance**		igrp_per_prefix_distance_array_pptr;
	
	int							igrp_per_prefix_distance_array_size;
    } IgrpT_Rte_Table;

/* Define a convenient way of accessing the routing table information.	*/
typedef	IgrpT_Rte_Table *	IgrpT_Rte_Table_Ptr;

/* Function pointer to be used by IP to perform next hop lookup based	*/
/* on the dynamic protocol used by the surrounding node.				*/
typedef Compcode (* IgrpT_Rte_Select_Func_Ptr) (int, IgrpT_Rte_Table_Ptr, int *, int *, int, int);
typedef struct
    {
    IgrpT_Rte_Table_Ptr			igrp_rte_table_ptr;
    IgrpT_Rte_Select_Func_Ptr	igrp_rte_select_func_ptr;
    } IgrpT_Info;

/* Routing Policies related procedures											*/
Compcode					igrp_support_rte_entry_alter	(IgrpT_Route*, int, int, const void*);
Boolean						igrp_support_rte_entry_match (IgrpT_Destination* rte_entry_ptr, IpT_Rte_Map_Match_Info* match_info_ptr, 
								IpT_Acl_Table* as_path_table, IpT_Acl_Table* comm_table, 
								IpT_Acl_Table* acl_table, IpT_Acl_Table* prefix_table, IpT_Acl_Pre_Override* override);

Compcode					Igrp_Support_Cmn_Rte_Table_Entry_Add (IpT_Cmn_Rte_Table* route_table,	void* src_obj_ptr,
											IpT_Address dest_addr, IpT_Address subnet_mask, 
											IpT_Address next_hop_addr, IpT_Port_Info port_info, 
											int metric, IpT_Rte_Proc_Id proto, int admin_distance,
											InetT_Prefix_Distance**	per_prefix_dist_arr_pptr,
											int per_prefix_dist_array_size);
#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _IGRP_H_INCLUDED_ */
