/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ip_with_rip_v3.h (5494 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* ip_with_rip_v4.h */
/* Definitions for the interface between rip and ip. */


/****************************************/
/*      Copyright (c) 1986-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_IP_WITH_RIP_V3_H_INCLUDED_
#define _IP_WITH_RIP_V3_H_INCLUDED_

#if defined (__cplusplus)
extern "C" {
#endif

#include	"ip_cmn_rte_table.h"
#include 	<oms_routing_convergence.h>

/* Global Definitions. */
#define		IP_NEXT_ADDR_UNDEFINED		-1
#define		IP_BROADCAST_NODE_ADDR		-1
#define		IP_BROADCAST_NET_ADDR		-1

#define		RIPC_COMMAND_REQUEST		1
#define		RIPC_COMMAND_RESPONSE		2
#define		RIPC_METRIC_INFINITY		16
#define		RIPC_PORT_NUMBER			520

/* The following connection types specify the type of connection to be set up	*/
/* for RIP and other application data e.g. in an ATM network. For RIP messages,	*/
/* connection type 1 is set up (less connection bandwidth), whereas for other	*/
/* data, connection type 0 is used.												*/
#define		CONNECTION_CLASS_0			0
#define		CONNECTION_CLASS_1			1

/* Data structure to contain the information        */
/* maintained for each destination network.         */
typedef struct
	{

	int				intf_rcvd;					/* Interface in the IP interface table		*/
												/* that the update was receive on 			*/

	char*			intf_name;					/* Interface name on which the update was   */
                                                /* received and will output intf for dest.  */

	IpT_Address		dest_net_addr;				/* Destination network's IP address.		*/

	IpT_Address		next_addr;					/* The IP address of the next hop to be		*/
												/* used to get to the desination.			*/

    int				metric;						/* The number of hops it takes to reach the	*/
												/* destination. A metric of 16 indicates	*/
							   			   		/* no route.				      			*/

    Boolean			route_change_flag;			/* Flag to indicate if the route has changed.	*/

    Boolean			garbage_collection_started;	/* Indicates whether a given route has	*/
												/* not been updated for more than 180s.	*/

    Evhandle		timer;						/* Handle to indicate the event at which 	*/
												/* the garbage collection timer expires.	*/

  	IpT_Address   	dest_net_smask; 		   	/* Destination network's subnet mask */

   	int           	route_tag;        			/* Route tag defined in RFC to be redistributed with route  */

   	Boolean       	permanent;        			/* Flag to indicate whether a route was added by an	*/ 
												/*interface configured to  Triggered Ext mode     	*/ 

    } RipT_Rte_Entry;


/* Data structure to contain information about each	*/
/* routing update.									*/
typedef struct
    {
	IpT_Address		dest_net_addr;	/* Destination network's IP address.		*/

    int				metric;			/* Cost to reach the destination network.	*/
							/* This is a direct representation of the	*/
						        /* number of IP hops.						*/

      int                       update_version;                   /* RIP version of the update                      */

      IpT_Address               dest_net_smask;        /* Destination network's subnet mask               */

      IpT_Address               next_hop;              /* Next hop for the route, will be set to          */
                                                       /* IPC_ADDR_INVALID if sender is next hop. (not used)*/

      int                       route_tag;             /* Route tag to be redistributed with update */
    } RipT_Rte_Update;

/* Define convenient way of accessing the route update information. */
typedef		RipT_Rte_Update*	RipT_Rte_Update_Ptr;
typedef struct
	{
	int						num_updates;
	RipT_Rte_Update_Ptr		update_array;
	} RipT_Rte_Update_Set;

/* Routing table data structure.	*/
typedef struct
	{
	int					admin;

	IpT_Rte_Proc_Id		routeproc_id;
		
	struct OmsT_Ptree*	ptree_ptr;	
	
	OmsT_Convergence_Handle convergence_handle; /* Handle for convergence stats     */

	IpT_Cmn_Rte_Table*	ip_rte_table_ptr;	/* IP rte table (common or VRF specific)*/	

	} RipT_Rte_Table;

/* Define a convenient way of accessing the routing table information.  */
typedef	RipT_Rte_Table *		RipT_Rte_Table_Ptr;

/* Function pointer to be used by IP to perform next hop lookup based   */
/* on the dynamic protocol used by the surrounding node.                */
typedef Compcode (* RipT_Rte_Select_Func_Ptr) (int, RipT_Rte_Table_Ptr, int *, int *, int, int);
typedef struct
    {
    RipT_Rte_Table_Ptr			rip_rte_table_ptr;
    RipT_Rte_Select_Func_Ptr	rip_rte_select_func_ptr;
    } RipT_Info;

typedef struct RipT_Process_Params
	{
	double					gar_coll_val;
	double					timeout_val;
	double					update_interval;
	IpT_Acl_Filter_Info*	acl_filter_ptr;	
	OpT_uInt8				clear_routes;
	OpT_uInt8				version;
	OpT_uInt8				auto_summary;
	OpT_uInt8				silent_process;
	OpT_uInt8				compatibility;
	OpT_uInt8				first_update;
	RipT_Rte_Table_Ptr		rip_rte_table;
	Evhandle				triggered_update_timer; 
	Evhandle				regular_update_timer;
	InetT_Prefix_Distance**	rip_per_prefix_distance_array_pptr;
	int						rip_per_prefix_distance_array_size;
	} RipT_Process_Params;

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _IP_WITH_RIP_V3_H_INCLUDED_ */

