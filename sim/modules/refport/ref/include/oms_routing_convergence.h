/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_routing_convergence.h (4225 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/* oms_routing_convergence.h: Definitions and declarations  */
/* for supporting the maintenance of routing convergence 	*/
/* statistics. */

/****************************************/
/*      Copyright (c) 1986-2008         */
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*  7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*         All Rights Reserved.         */
/****************************************/

/* Protect against multiple inclusion */
#ifndef _oms_routing_convergence_h_
#define _oms_routing_convergence_h_


#if defined (__cplusplus)
extern "C" {
#endif

#include <opnet.h>
#include <string.h>

/* A value defined to allow to send a trigger    */
/* without specifying a time for the convergence */
/* definition timer.  							 */
#define OmsC_Convergence_Undef_Time 	OPC_DBL_NEG_INFINITY

/* A generic convergence object will keep  */
/* an array of statistic handles. Define   */
/* the indices into this array by symbolic */
/* macros. */
typedef enum
	{
	OmsC_Convg_Time_Stat = 0, 
	OmsC_Convg_Activity_Stat, 
	OmsC_Max_Stat_Index    /* must remain last */
	} OmsT_Convergence_Stat_Index; 

/* Array type used to specify the names of the stats */
/* to be collected for each convergence object.      */
typedef const char* OmsT_Stat_Names_Set [OmsC_Max_Stat_Index];

/* Forward reference - actual definition below */
typedef struct OmsT_Generic_Convergence_Object OmsT_Generic_Convergence_Object; 

/* Define a handle to be returned to the client */
/* of the oms_routing_convergence package. This */
/* handle is to be used by the client to steer  */
/* subsequent convergence event to the right    */
/* convergence object. Note the client context  */
/* will not be aware of the convergence object  */
/* structure defined here - the handle hides it.*/
typedef OmsT_Generic_Convergence_Object* OmsT_Convergence_Handle;

/* Define the type of the convergence objects.   */
/* We will maintain a separate hash for each of  */
/* these types. Externally callable functions    */
/* will need to specify which convergence object */
/* type they refer to. 							 */
typedef enum
	{
	OmsC_IP_Forwarding_Table = 0, 
	OmsC_Protocol_OSPF,
	OmsC_Protocol_RIP, 
	OmsC_Protocol_BGP,
	OmsC_Protocol_ISIS, 
	OmsC_Protocol_IGRP, 
	OmsC_Protocol_EIGRP,
	OmsC_Protocol_PIMSM,
	OmsC_Protocol_IKE,
	OmsC_Protocol_GDC,
	OmsC_Protocol_HAIPE_LEPT,
	OmsC_Protocol_HAIPE_PEPT,
	OmsC_Protocol_Custom
	} OmsT_Convergence_Object_Type; 

/* Return types for oms_routing_convergence_status_check() */
typedef enum
	{
	OmsC_Convergence_In_Progress =0,
	OmsC_Convergence_Reached	
	} OmsT_Convergence_Status; 

/****** Externally callable procedures ******/

/* Function to signal a network event or a convergence definition timer's timeout */
/* for the appropriate convergence objects in the appropriate hash table. 		  */
DLLEXPORT void 
oms_routing_convergence_event_trigger (OmsT_Convergence_Object_Type convg_obj_type, 
	OmsT_Convergence_Handle handle, double time, void* reason_handle); 

/* Function to allocate a new convergence object, set it up in the hash,   */
/* as well as set up convergence objects for its hierarchically superior   */
/* statistics (if not already done). Returns a key to the client, enabling */
/* it to further signal network events for this convergence objects.       */
DLLEXPORT OmsT_Convergence_Handle 
oms_routing_convergence_register (OmsT_Convergence_Object_Type convg_obj_type, 
	Objid router_objid, void* description_handle, OmsT_Stat_Names_Set convg_stat_names, 
	OmsT_Stat_Names_Set parent_convg_stat_names, int dim_stat_index); 

/* Function to detect if the convergence object referred by the handle is   */
/* currently about to start a new convergence cycle. 					    */
/* This function serves as an ancillary to the event_trigger() function     */
/* in order to find out if a reason-of-convergence string needs to be built */
/* and fed into the event_trigger() function. 								*/
DLLEXPORT OmsT_Convergence_Status 
oms_routing_convergence_status_check (OmsT_Convergence_Handle handle); 

#if defined (__cplusplus)
} /* end of 'extern "C" {'*/
#endif

#endif /* For _oms_routing_convergence_h_	*/

