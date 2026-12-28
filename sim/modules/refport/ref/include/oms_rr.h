/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_rr.h (8237 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* oms_rr.h	*/

/****************************************/
/*      Copyright (c) 1986-2008	   	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/** This package is used to manage the route-record functionality	**/
/** used by standard models. IP, Fibre Channel (FC) and MPLS model	**/
/** suites record the routes traversed by flows and LSPs.			**/
/**																	**/	
/** USERS MUST FOLLOW THESE STEPS IN ORDER TO RECORD ROUTES: 		**/
/** 1) Define the callback function that will record the route in	**/
/**    the correct data structure (details below)					**/
/** 2) Register the callback function that will record the routes	**/
/**    using the correct packet format (details below).				**/
/** 3) Set the flag OMSC_RR_ENCAP_FLAG_INDEX on the packet whose	**/
/**    route will be recorded.										**/
/** 4) Include oms_rr as an external file in the process model that	**/
/**    builds and sends out the packet on which the user wishes to	**/
/**    record the route.											**/		

/* Protect against multiple includes. 	*/
#ifndef	_OMS_RR_H_INCLUDED_
#define _OMS_RR_H_INCLUDED_

#ifndef		OMSC_EXPORT
#define		OMSC_EXPORT
#endif

#include <opnet.h>
#include <oms_ext_file_support.h>

/* ---- (SECTION_SC) SYMBOLIC CONSTANTS ---- */

/* Constant specifying a flag index for packets that 	*/
/* are interested in route record.						*/
/* ALL PACKETS INTERESTED IN RECORDING ROUTE MUST		*/
/* SET THIS FLAG USING THE KP op_pk_encap_flag_set ().	*/
#define OMSC_RR_ENCAP_FLAG_INDEX 25

/* This package provides default callbacks that can be	*/
/* used to record route information. The default call-	*/
/* backs use the numbered field 500 to record the route	*/
/* information. Care must be taken to ensure that this	*/
/* field is not overwritten with other information.		*/	
#define OMSC_RR_FD_INDEX		500	

EXTERN_C_BEGIN

/* ---- (SECTION -- FUNCTION POINTERS DEFINITION) ----- */

/* This is the prototype for the function that must be	*/
/* registered as a callback by processes that are 		*/
/* interested in recording routes. The function has the	*/
/* following input arguments.							*/
/* 1. The packet in which the route must be recorded.	*/
/*    The oms_rr package will get this packet out of 	*/
/*	  the link layer packet using op_pk_encap_pk_access.*/
/*    The format of the packet asking for RR must be	*/
/*    the same as the string used to register the call-	*/
/*    callback during initialization. This string is	*/
/*    used as the key to the hash table in which the	*/
/* 	  the function pointers are stored.					*/
/* 2. The character string that will be appended to the	*/
/*    the route information currently present. In the	*/
/*    pipeline stages, this corresponds to the string	*/
/*	  <node_name, link_name>. If the packet is dropped	*/
/* 	  in the pipeline stages, then this string is set	*/
/*    "Incomplete". Users can display their own strings	*/
/* 	  by calling oms_rr_info_update with their own		*/
/* 	  arguments. One such caller is ip_rte_dgram_discard*/	
/* 	  function in ip_rte_support.ex.c.					*/
/*3. The third argument is a state that can be 			*/
/*   associated with the registration and that will be	*/
/*   passed by oms_rr to the callback. This is not 		*/
/*   currently being used by existing clients of oms_rr	*/
/*														*/	
/* IT IS THE RESPONSIBILITY OF THE CALLBACK FUNCTION	*/
/* TO RECORD THE STRING IN THE CORRECT DATA STRUCTURE.	*/
typedef void (* OmsT_Rr_Callback_Func) (Packet*, const char*, void*);

/* ---- (SECTION_FP) FUNCTION PROTOTYPES ---- */

/* Users of oms_rr must register the function they want	*/
/* to use for recording the route. The purpose of this	*/
/* is to be able to record routes in any custom data	*/
/* structure in any packet format without making oms	*/
/* aware of all the details of these data structures.	*/
/*														*/		
/* The following inputs must be provided at the time of	*/
/* registration:										*/
/* 1. Key: This is a unique string that identifies the	*/
/*    recording function (callback) to use on a packet.	*/
/*    THIS KEY MUST CORRESPOND TO THE PACKET FORMAT OF	*/
/* 	  OF THE PACKET THAT IS RECORDING THE ROUTE.		*/
/* 2. Callback: Pointer to the function that will be	*/
/*    used for recording the route. The function is		*/
/*    described in detail above.						*/
/* 3. State: A user defined state that will be noted	*/
/*    by oms_rr and passed to the callback function 	*/
/*    during each invocation. This is not currently		*/
/*    being used by any client of oms_rr.				*/
/*														*/
/* IT IS THE RESPONSIBILITY OF THE CALLBACK FUNCTION	*/
/* TO RECORD THE STRING IN THE CORRECT DATA STRUCTURE	*/
/* AND FREE ALL MEMORY ASSOCIATED WITH THE PACKET, 		*/
/* SINCE OMS_RR PASSES A COPY OF THE ORIGINAL PACKET	*/
/* TO THE CALLBACK.										*/
OMSC_EXPORT void
oms_rr_callback_register (const char* pk_fmt, OmsT_Rr_Callback_Func func_ptr, void* state_ptr);

/* If the client is interested in using the default		*/
/* callbacks provided for route record functionality,	*/
/* then it can register the default callbacks using the	*/
/* following function. The default callback records 	*/
/* the route information is a special numbered field.	*/
/* It is the client's responsibility to ensure that 	*/
/* that field is not used by anyone else. 				*/
OMSC_EXPORT void
oms_rr_default_callback_register (const char* pk_fmt);

/* This function is used to update the route information	*/
/* in a packet. This is being called by the transmission	*/
/* delay and ecc pipeline stages and some other process		*/
/* models. 													*/
/* When this function is called, the oms_rr package first	*/
/* checks to see if this packet is requesting for a route	*/
/* update. Packets that have the OMSC_RR_ENCAP_FLAG_INDEX	*/
/* set on them (or packets that encapsulate such packets)	*/
/* qualify for a route update. In addition to this, all		*/
/* bgutil packets qualify for a route update.				*/
/* If a packet qualifies, then oms_rr attempts to get to 	*/
/* the encapsulated packet that is requesting for the route	*/
/* information. 											*/
/* If oms_rr does find an encapsulated packet of this 		*/
/* format, then it retrieves the callback function 			*/
/* registered for this packet format. As mentioned earlier,	*/
/* the string used to register a callback function MUST		*/
/* correspond to the packet format that will be carrying	*/
/* the route. 												*/
/* Once a callback function is found, oms_rr invokes the	*/
/* callback with the packet pointer, the update string,		*/
/* and the state that has been registered by the user.		*/
/* It is the responsibility of the callback function to 	*/
/* write the route in the appropriate data structure, and	*/
/* free the memory associated with the packet.				*/
OMSC_EXPORT void
oms_rr_info_update (Packet* pkptr, const char* line_str);

/* This function can be used to initialize the route		*/
/* record information in a packet, if the default callback	*/
/* and associated functions are being used for route record.*/
OMSC_EXPORT void
oms_rr_pkt_info_init (Packet* pkptr, const char* src_name, const char* dest_name, double time, int seq,
   const char* demand_name, OmsT_Ext_File_Handle rte_file_hndl);	

/* Function to call on packet to dump data into file. The	*/
/* second argument must be nil for unicast packets and must	*/
/* be the dest name for multicast traffic.					*/
OMSC_EXPORT void
oms_rr_info_record_in_file (Packet* pkptr, char* dest_name);

/* Function to write a single route into a specified file.	*/
OMSC_EXPORT void
oms_rr_info_record_in_file_core (OmsT_Ext_File_Handle ext_file_handle, List* rr_list_ptr, char* dest_string);

/* Function to get a handle to the route information. Used	*/
/* by multicast code to manipulate the destination name.	*/
/* This can be used by anybody who wants to examine the 	*/
/* route data.												*/
OMSC_EXPORT List*
oms_rr_pkt_rte_data_get (Packet* pkptr);	

EXTERN_C_END

/* End if for protection against multiple includes. */
#endif 
