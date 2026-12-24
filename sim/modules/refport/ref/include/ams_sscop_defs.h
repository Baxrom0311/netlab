/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ams_sscop_defs.h (7794 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of the ATM family's support tier (sim/tools/opnet/census/atm_closure.py).
 */
/* ams_sscop_defs.h						*/
/* Definitions used in SSCOP Process	*/

/****************************************/
/*      Copyright (c) 2000-2008         */
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*          All Rights Reserved.        */
/****************************************/

/* Protect against multiple includes.   */
#ifndef _AMS_SSCOP_DEFS_H_INCLUDED_
#define _AMS_SSCOP_DEFS_H_INCLUDED_

#if defined (__cplusplus)
extern "C" {
#endif

/* Configurable SSCOP parameters */
#define SSCOP_CF_MR  30 /* buffer size */
#define SSCOP_CF_MaxCC   10 /* max timeouts */
#define SSCOP_CF_MaxPD  100 /* SD/POLL ratio */
#define SSCOP_CF_MaxSTAT 67 /* max elements in STAT PDU, 7.7 */

/* SSCOP Timer values		*/
#define TIMER_CC     2000000 /* 2 sec (== RTT+eps) */
#define TIMER_POLL   1000000 /* 1 sec (== RTT) */
#define TIMER_NORESP     7000000 /* 7 sec (keepalive+RTT+eps) */
#define TIMER_KEEPALIVE  5000000 /* 5 sec (> poll && > RTT) */
#define TIMER_IDLE  30000000 /* 30 sec (>> keepalive) */

/* Definitions for queue actions		*/
#define	AMSC_SSCOP_ACTION_LEAVE_IN_QUEUE	0
#define	AMSC_SSCOP_ACTION_REMOVE_FROM_QUEUE	1

/* Macros defining the PDU Parameter sizes	*/
#define	AMSC_SSCOP_PDU_PARAM_NSQ_SIZE		1
#define AMSC_SSCOP_PDU_PARAM_NMR_SIZE		3
#define	AMSC_SSCOP_PDU_PARAM_NS_SIZE		3
#define	AMSC_SSCOP_PDU_PARAM_NR_SIZE		3
#define	AMSC_SSCOP_PDU_PARAM_NPS_SIZE		3
#define AMSC_SSCOP_PDU_PARAM_LIST_ELEM_SIZE	4

#define AMSC_SSCOP_BGN_PDU_PARAMS_FD_SIZE	(AMSC_SSCOP_PDU_PARAM_NMR_SIZE + \
											 AMSC_SSCOP_PDU_PARAM_NSQ_SIZE + 3)

#define AMSC_SSCOP_BGAK_PDU_PARAMS_FD_SIZE	(AMSC_SSCOP_PDU_PARAM_NMR_SIZE + 4)

#define AMSC_SSCOP_USTAT_PDU_PARAMS_FD_SIZE (AMSC_SSCOP_PDU_PARAM_NMR_SIZE + \
											 2*AMSC_SSCOP_PDU_PARAM_LIST_ELEM_SIZE)

#define AMSC_SSCOP_POLL_PDU_PARAMS_FD_SIZE	(AMSC_SSCOP_PDU_PARAM_NS_SIZE  + \
											 AMSC_SSCOP_PDU_PARAM_NPS_SIZE + 1)

#define AMSC_SSCOP_ER_PDU_PARAMS_FD_SIZE	(AMSC_SSCOP_PDU_PARAM_NMR_SIZE + \
											 AMSC_SSCOP_PDU_PARAM_NSQ_SIZE + 3)

#define AMSC_SSCOP_ERAK_PDU_PARAMS_FD_SIZE	(AMSC_SSCOP_PDU_PARAM_NMR_SIZE + 4)
											 
typedef enum 
	{
	AmsC_SSCOP_State_Idle,
	AmsC_SSCOP_State_Outgoing_Conn_Pending,
	AmsC_SSCOP_State_Incoming_Conn_Pending,
	AmsC_SSCOP_State_Outgoing_Disconn_Pending,
	AmsC_SSCOP_State_Incoming_Disconn_Pending,
	AmsC_SSCOP_State_Data_Transfer_Ready
	} AmsT_SSCOP_State;

/* The values of these enums are assigned in this fashion	*/
/* as it makes it easier to correlate the primitive or the	*/
/* pdu type or the timer cde associated with the current	*/
/* event to the event type.									*/
/* All higher layer signals are mapped to the appropriate	*/
/* primitive values defined in "ams_interfaces.h"			*/
/* All PDU related events are given a event code equal to	*/
/* the received PDU type.									*/
/* All timer related events have an event code which is the	*/
/* same as the type of the timer that expired.				*/
typedef enum
	{
	AmsC_SSCOP_Event_None					= 0,
	AmsC_SSCOP_Event_BGN					= 1,
	AmsC_SSCOP_Event_BGAK					= 2,
	AmsC_SSCOP_Event_END					= 3,
	AmsC_SSCOP_Event_ENDAK					= 4,
	AmsC_SSCOP_Event_BGREJ					= 7,
	AmsC_SSCOP_Event_SD						= 8,
	AmsC_SSCOP_Event_ER						= 9,
	AmsC_SSCOP_Event_POLL					= 10,
	AmsC_SSCOP_Event_STAT					= 11,
	AmsC_SSCOP_Event_USTAT					= 12,
	AmsC_SSCOP_Event_ERAK					= 15,
	AmsC_SSCOP_Event_AA_Estab_Req			= 21,
	AmsC_SSCOP_Event_AA_Estab_Ind			= 22,
	AmsC_SSCOP_Event_AA_Estab_Res			= 23,
	AmsC_SSCOP_Event_AA_Estab_Con			= 24,
	AmsC_SSCOP_Event_AA_Release_Req			= 31,
	AmsC_SSCOP_Event_AA_Release_Ind			= 32,
	AmsC_SSCOP_Event_AA_Release_Con			= 34,
	AmsC_SSCOP_Event_AA_Data_Ind			= 41,
	AmsC_SSCOP_Event_AA_Data_Req			= 42,
	AmsC_SSCOP_Event_Timer_Poll_Expiry		= 101,
	AmsC_SSCOP_Event_Timer_NoResp_Expiry	= 102,
	AmsC_SSCOP_Event_Timer_KeepAlive_Expiry	= 103,
	AmsC_SSCOP_Event_Timer_Idle_Expiry		= 104,
	AmsC_SSCOP_Event_Timer_CC_Expiry		= 105,
	AmsC_SSCOP_Event_Error					= 201
	} AmsT_SSCOP_Event;

/* SSCOP PDU Types. Ref: Table 2, Section 7.1 of Q.2110 */
typedef enum
	{
	AmsC_SSCOP_Pdu_Type_None = 0,
	AmsC_SSCOP_Pdu_Type_BGN		= 1,
	AmsC_SSCOP_Pdu_Type_BGAK	= 2,
	AmsC_SSCOP_Pdu_Type_END		= 3,
	AmsC_SSCOP_Pdu_Type_ENDAK	= 4,
	AmsC_SSCOP_Pdu_Type_RS		= 5,
	AmsC_SSCOP_Pdu_Type_RSAK	= 6,
	AmsC_SSCOP_Pdu_Type_BGREJ	= 7,
	AmsC_SSCOP_Pdu_Type_SD		= 8,
	AmsC_SSCOP_Pdu_Type_ER		= 9,
	AmsC_SSCOP_Pdu_Type_POLL	= 10,
	AmsC_SSCOP_Pdu_Type_STAT	= 11,
	AmsC_SSCOP_Pdu_Type_USTAT	= 12,
	AmsC_SSCOP_Pdu_Type_UD		= 13,
	AmsC_SSCOP_Pdu_Type_MD		= 14,
	AmsC_SSCOP_Pdu_Type_ERAK	= 15
	} AmsT_SSCOP_Pdu_Type; 


typedef enum
	{
	AmsC_SSCOP_Timer_POLL			= 101,
	AmsC_SSCOP_Timer_NO_RESPONSE	= 102,
	AmsC_SSCOP_Timer_KEEP_ALIVE		= 103,
	AmsC_SSCOP_Timer_IDLE			= 104,
	AmsC_SSCOP_Timer_CC				= 105
	} AmsT_SSCOP_Timer;

typedef struct
	{
	int		list_size;
	int		current_elem;
	int*	list_elems_ptr;
	} AmsT_SSCOP_Status_Pdu_List;

/* The following data types have been defined for	*/
/* PDU parameters associated with the various PDU	*/
/* types. There is a single SSCOP PDU format whose	*/
/* PDU parameters are set based on the PDU type		*/
/* All the fields other than information elements,	*/
/* SSCOP-UU	and PDU Type have been grouped as PDU	*/
/* parameters BGREJ, END and ENDAK PDUs do not have */
/* any PDU parameters.								*/

/* Ref Figure 3 of Q.2110	*/
typedef struct
	{
	int pdu_type;
	} AmsT_SSCOP_Pdu_Params;

typedef struct 
	{
	int pdu_type;
	int	N_S;
	int N_PS; /* This field is not required as per	*/
			  /* figure 3. This field is required   */
			  /* while storing the SD PDU in trans	*/
			  /* buffer. (sheet 38 of figure 20)	*/
	} AmsT_SSCOP_SD_Pdu_Params;

/* Ref Figure 4 of Q.2110	*/
typedef struct
	{
	int	pdu_type;
	int	N_S;
	int N_PS;
	} AmsT_SSCOP_POLL_Pdu_Params;

/* Ref Figure 5 of Q.2110	*/
typedef struct
	{
	int	pdu_type;
	List* elem_list_ptr;
	int	N_PS;
	int N_MR;
	int	N_R;
	} AmsT_SSCOP_STAT_Pdu_Params;

/* Ref Figure 6 of Q.2110	*/
typedef struct
	{
	int	pdu_type;
	List* elem_list_ptr;
	int	N_MR;
	int N_R;
	} AmsT_SSCOP_USTAT_Pdu_Params;

/* Ref Figure 8 of Q.2110	*/
typedef struct 
	{
	int	pdu_type;
	int	N_MR;
	int	N_SQ;
	} AmsT_SSCOP_BGN_Pdu_Params;

/* Ref Figure 9 of Q.2110	*/
typedef struct
	{
	int	pdu_type;
	int	N_MR;
	} AmsT_SSCOP_BGAK_Pdu_Params;

/* Ref Figure 15 of Q.2110	*/
typedef struct
	{
	int	pdu_type;
	int	N_MR;
	int N_SQ;
	} AmsT_SSCOP_ER_Pdu_Params;

/* Ref Figure 16 of Q.2110	*/
typedef struct
	{
	int	pdu_type;
	int	N_MR;
	} AmsT_SSCOP_ERAK_Pdu_Params;

typedef List*	AmsT_SSCOP_Queue_Handle;

/* Procedure Declarations		*/

void		ams_sscop_sup_init (void);
void*		ams_sscop_sup_pdu_params_create (AmsT_SSCOP_Pdu_Type pdu_type);
void 		ams_sscop_sup_pdu_params_destroy (void* pdu_ptr);
void* 		ams_sscop_sup_pdu_params_copy (void* pdu_ptr, int size);
char*		ams_sscop_sup_pdu_type_to_name_convert (AmsT_SSCOP_Pdu_Type pdu_type);
void		ams_sscop_sup_pdu_type_from_params_ptr (AmsT_SSCOP_Pdu_Type* pdu_type_ptr, ...);
void		ams_sscop_sup_pdu_params_print_proc (void* pdu_params, List* out_tlist_ptr);
void		ams_sscop_support_ustat_pdu_params_print_proc (AmsT_SSCOP_USTAT_Pdu_Params*, 
														List* output_tlist_ptr);
void		ams_sscop_support_stat_pdu_params_print_proc (AmsT_SSCOP_STAT_Pdu_Params*, 
														List* output_tlist_ptr);
Compcode 	ams_sscop_queue_lookup (AmsT_SSCOP_Queue_Handle queue, int lookup_seq,
									Packet** result_pdu_pptr, int action);
void 		ams_sscop_queue_insert (AmsT_SSCOP_Queue_Handle queue, Packet* pdu_ptr);
void 		ams_sscop_queue_reset (AmsT_SSCOP_Queue_Handle queue);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif
