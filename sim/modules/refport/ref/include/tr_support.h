/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/tr_support.h (2533 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of tr/tr_mac_op_v2.pr.c.
 */
/**	tr_support.h 										**/
/**	File that defines data structures and constants 	**/
/**	used in the token ring modeling suite examples.		**/


/****************************************/
/*      Copyright (c) 1986-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_TR_SUPPORT_H_INCLUDED_
#define _TR_SUPPORT_H_INCLUDED_

/*	Include header file to use math library functions	*/
/*	used in the model.									*/
#include    <math.h>
#include	"tr_addr_resolve_sup.h"
#include 	<hsrp.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* Define the codes related to MAC's operational mode and hub	*/
/* connectivity.												*/
typedef enum TrT_Mac_Oper_Mode
	{
	TrC_Mac_Shared = 0,
	TrC_Mac_Switched,
	TrC_Mac_Connected_To_Hub,
	TrC_Mac_Not_Connected
	} TrT_Mac_Oper_Mode;

/*	Define simulation efficiency modes in which the Frame	*/
/*	Relay models may operate.								*/
typedef enum TrT_Sim_Eff_Mode
	{
	TrC_Token_Acceleration,
	TrC_Trans_Efficiency,
	TrC_All_Sim_Efficiencies,
	TrC_No_Sim_Efficiency
	} TrT_Sim_Eff_Mode;

/*	Data structure to hold information necessary for	*/
/*	passing information from TR root to child process.	*/
typedef struct
	{
	TrT_Ring_Attrs*		Ring;
	OpT_Int64			My_Address;
	int*				Pm_Ptr;
	double*				PDU_Xmt_Time_Ptr;
	int					Encap_Decap_Mode;
	int					promisc;
	Objid				mac_objid;
	TrT_Mac_Oper_Mode	mac_op_mode;
	double				bit_txn_time;
	double				prop_delay;
	Boolean				bridge_port;
	int					higher_layer_strm;
	HsrpT_Info**		hsrp_info_ptr_ptr;
	} TrT_Share;

/* Procedure declarations.								*/
TrT_Sim_Eff_Mode	tr_sim_eff_mode_determine ();
Boolean				tr_is_port_connected (Objid xmtr_objid);
double      		tr_stop_measuring_mac_delay ();
void       			tr_start_measuring_mac_delay ();

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* Global variable to ensure that the transmission 		*/
/* efficiency simulation attribute is accessed just once*/
extern int 			Tr_Tx_Accelerate;
extern Boolean 		Tx_efficiency_read;

/* Variables to help measure global media access delay.	*/
extern Boolean		tr_mac_delay_measurement;
extern double		tr_token_wait_start_time;
extern double		tr_total_packets_in_system;

/* End if for protection against multiple includes. */
#endif /* _TR_SUPPORT_H_INCLUDED_ */
