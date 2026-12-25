/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/rip_ng.h (4136 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of utilities/oms/oms_devices.ex.c.
 */
/* ip_with_ripng_v4.h */
/* Definitions for the interface between rip and ip. */


/****************************************/
/*      Copyright (c) 1986-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#include <opnet.h>
#include <ip_addr_v4.h>
#include <ip_cmn_rte_table.h>

/* Protect against multiple includes. 	*/
#ifndef	_RIP_NG_H_INCLUDED_
#define _RIP_NG_H_INCLUDED_

#if defined (__cplusplus)
extern "C" {
#endif

/* Global Definitions. */
#define		IP_NEXT_ADDR_UNDEFINED		-1
#define		IP_BROADCAST_NODE_ADDR		-1
#define		IP_BROADCAST_NET_ADDR		-1

#define		RIPNGC_COMMAND_REQUEST		1
#define		RIPNGC_COMMAND_RESPONSE		2
#define		RIPNGC_METRIC_INFINITY		16
#define		RIPNGC_PORT_NUMBER			521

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
	IpT_Dest_Prefix	dest_prefix;				/* Destination's network address and subnet	*/
												/* mask.									*/

	InetT_Address	next_addr;					/* The IP address of the next hop to be		*/
												/* used to get to the desination.			*/

	int				intf_index;					/* Interface used to reach the next hop.	*/

    int				metric;						/* The number of hops it takes to reach the	*/
												/* destination. A metric of 16 indicates	*/
							   			   		/* no route.				      			*/

    Boolean			route_change_flag;			/* Flag to indicate if the route has changed.	*/

    Boolean			garbage_collection_started;	/* Indicates whether a given route has	*/
												/* not been updated for more than 180s.	*/

    Evhandle		timer;						/* Handle to indicate the event at which 	*/
												/* the garbage collection timer expires.	*/
   	int           	route_tag;        			/* Route tag defined in RFC to be redistributed with route  */

   	Boolean       	permanent;        			/* Flag to indicate whether a route was added by an	*/ 
												/*interface configured to  Triggered Ext mode     	*/ 

    } RipngT_Rte_Entry;


/* Data structure to contain information about each	*/
/* routing update.									*/
typedef struct
    {
	IpT_Dest_Prefix	dest_prefix;	/* Destination network's IP address.		*/

    int				metric;			/* Cost to reach the destination network.	*/
									/* This is a direct representation of the	*/
									/* number of IP hops.						*/
    int             route_tag;		/* Route tag to be redistributed with update*/
    } RipngT_Rte_Update;

/* Define convenient way of accessing the route update information. */
typedef		RipngT_Rte_Update*	RipngT_Rte_Update_Ptr;
typedef struct
	{
	int						num_updates;
	RipngT_Rte_Update_Ptr	update_array;
	} RipngT_Rte_Update_Set;

/* Routing table data structure.	*/
typedef struct
	{
	int						admin;
	IpT_Rte_Proc_Id			routeproc_id;
	List*					entry_lptr;			/* List of destinations. Elements of the*/
												/* array will be of type RipngT_Rte_Entry	*/
	} RipngT_Rte_Table;

/* Define a convenient way of accessing the routing table information.  */
typedef	RipngT_Rte_Table *		RipngT_Rte_Table_Ptr;

/* Function pointer to be used by IP to perform next hop lookup based   */
/* on the dynamic protocol used by the surrounding node.                */
typedef Compcode (* RipngT_Rte_Select_Func_Ptr) (int, RipngT_Rte_Table_Ptr, int *, int *, int, int);
typedef struct
    {
    RipngT_Rte_Table_Ptr			ripng_rte_table_ptr;
    RipngT_Rte_Select_Func_Ptr	ripng_rte_select_func_ptr;
    } RipngT_Info;


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _RIP_NG_H_INCLUDED_ */

