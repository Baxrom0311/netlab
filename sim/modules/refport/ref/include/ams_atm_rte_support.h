/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ams_atm_rte_support.h (2525 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of atm/ams_support_v2.ex.c (component 8).
 */
/* ams_atm_rte_support.h: 				*/
/* Definitions and declarations used by	*/
/* ATM routing procedures.				*/

/****************************************/
/*      Copyright (c) 1986-2008         */
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*  7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*          All Rights Reserved.        */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_AMS_RTE_SUPPORT_H_INCLUDED_
#define _AMS_RTE_SUPPORT_H_INCLUDED_

#if defined (__cplusplus)
extern "C" {
#endif

/* AtmT_Dr_Node_Addr : format for node addresses */
typedef int		AtmT_Dr_Node_Addr;

/* Typedef ATM Route Table handles to Lists		*/
typedef List*	AtmT_Dr_Route_Table_Handle;

/* Declare the function pointer for the lookup	*/
/* procedure									*/
typedef Compcode (*AtmT_Dr_Route_Table_Lookup_Proc) (AtmT_Dr_Route_Table_Handle route_table_hndl, 
													AtmT_Dr_Node_Addr dest_node_addr, 
													int qos_class, int route_index, int* output_port_ptr);

/* Packet format codes */
#define AMSC_ATM_DR_PK_TYPE_UNKNOWN				0
#define AMSC_ATM_DR_PK_TYPE_ARP					1
#define AMSC_ATM_DR_PK_TYPE_RTE_AD				2
#define AMSC_ATM_DR_PK_TYPE_NONE				3

/* AtmT_Dr_Cost_Desc: Information about cost on an interface 	*/
/* for one particular class of service.							*/
typedef struct
	{
	int			port;
	double		cost;
	double		set_time;
	} AtmT_Dr_Cost_Desc;
	
/* AtmT_Dr_Interface : Information about a link interface */
typedef struct
	{
	int				port;
	double			cost_array [AMSC_QOS_CLASS_COUNT];
	} AtmT_Dr_Intf;

/* AtmT_Dr_Route : complete record of a route, including the destination node address,	*/
/* and the possible output interface ports and their associated costs, for each class	*/
/* of service.																			*/
typedef struct
	{
	AtmT_Dr_Node_Addr	dest_node_addr;
	List				cost_list_array [AMSC_QOS_CLASS_COUNT];
	} AtmT_Dr_Route;

typedef struct
	{
	AtmT_Dr_Route_Table_Handle			rte_table_handle;	/* Pass to routing table services.			*/
	AtmT_Dr_Route_Table_Lookup_Proc		rte_lookup_proc;	/* Lookup next hop given a destination.		*/ 
	} AtmT_Dr_Route_Info;

/*Procedure declarations							*/
Compcode		ams_atm_route_lookup	(AtmT_Dr_Route_Table_Handle route_table_hndl, 
										AtmT_Dr_Node_Addr dest_node_addr, int qos_class, 
										int route_index, int* output_port_ptr);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* Protect against multiple includes. 	*/
#endif
