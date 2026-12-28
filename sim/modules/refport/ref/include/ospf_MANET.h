/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ospf_MANET.h (3592 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/*File containing both constants and definitions for OSPF MANET interface*/

/****************************************/
/*      Copyright (c) 2006-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#ifndef HDR_OSPF_MANET_H
#define HDR_OSPF_MANET_H

# include <ip_addr_v4.h>

EXTERN_C_BEGIN

/* Message options fields constants						*/
#define OSPFC_MSG_LLS_SET                  (1<<9)
#define OSPFC_MSG_DIFF_SET                 (1<<10)

/* Range of hello sequence numbers (16 bits)			*/
#define HSN_MAX                            65536 

/* Maximum bumber of hops in a BFS/DFS tree 			*/
#define HOP_MAX                            10000

/* Define the OspfT_Router_Id type here					*/
typedef IpT_Address OspfT_Router_Id;

/* TLV type definitions									*/
#define	OSPFC_LOST_ROUTER_TLV_TYPE			13
#define	OSPFC_HEARD_ROUTER_TLV_TYPE			11
#define	OSPFC_REPORTED_ROUTER_TLV_TYPE		12
#define OSPFC_DEPENDENT_ROUTER_TLV_TYPE		16
#define OSPFC_MDR_ROUTER_TLV_TYPE			15

/* Support for new packet types for LLS data			*/

/* TLV for Hello										*/
typedef struct 
	{
	OpT_uInt16         hello_sequence_num;
	OpT_uInt16         reserved;
	OpT_uInt16         type; 
	OpT_uInt16         length;
	} OspfT_HSN_TLV; 

/* TLV for Routers										*/
typedef struct 
	{
	OspfT_Router_Id*   router_id_array; 
	OpT_uInt16         type; 
	OpT_uInt16         length;
	} OspfT_Router_TLV;

/* LLS Data block containing all TLV					*/
typedef struct 
	{
	OpT_uInt16         	checksum;
	OpT_uInt16         	length;
	List*              	tlv_lptr;
	int					reference_count;	//Is used for efficient copy/destroy procs (a destroy proc will remove memory
											//associated with this variable when reference count is 0, 
											//copy proc simply increments it)	
	} OspfT_LLS_Data;

/* Additional interface state for OSPF MANET interface type 	*/
typedef struct 
	{
	/* Dynamic values									*/
	OpT_uInt8          MDR_status; //MDR = 2, BMDR = 1, MDR other = 0.
	OpT_uInt16         HSN; //last sent hello sequence num.
	OpT_uInt8          hello_cnt; //If hello_cnt == 2HopRefresh, full hello.
	OpT_uInt8          schedule_MDRNeighborChange; //Bit to indicate if MDR calc is to be performed.

	/* New configurable parameters						*/
	OpT_uInt8       TwoHopRefresh;
	OpT_uInt8       HelloRepeatCount;
	OpT_uInt8       AdjConnectivity;
	OpT_uInt8       MDRConstraint;
	} OspfT_MANET_Interface;


/* Additional dynamic neighbor state					*/
typedef struct 
	{
	OpT_uInt16         NHSN; //neighbor hello sequence number.
	OspfT_Router_Id*   RNL;  //Reported neighbor list.
	OpT_uInt8          RNL_length;
	OpT_uInt8          ReporttwoHop; //1 if up to date information, else 0.
	OpT_uInt8          partial_hello_cnt; //if less than HRC, include neighbor in partial hello.
	OpT_uInt8          MDR_status; //MDR status of the neighbor.
	List*              ack_list; //Most recent acknowledgements from the neighbor.
	
	//New neighbor: the first HSN that is received, important for neighbor acceptance condition.
	OpT_uInt16         initial_received_HSN; 
	
	//New neighbor: Number of consecutive hellos received. HelloReceived executed when this reaches 3.
	OpT_uInt8          initial_hello_count; 

	OpT_uInt8          is_dependent;
	OpT_uInt8          is_dependent_selector;
	OpT_uInt8          is_child;	

	double				neighbor_lifetime;

	} OspfT_MANET_Neighbor;

EXTERN_C_END

#endif

