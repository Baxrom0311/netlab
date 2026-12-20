/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/umts_logical_ch_support.h (8763 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* Definitions for UMTS logical channel multiplexing. */

/****************************************/
/*      Copyright (c) 1987-2008       	*/
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes.	*/
#ifndef		_UMTS_LOGICAL_CH_SUPPORT_H_INCLUDED_
#define		_UMTS_LOGICAL_CH_SUPPORT_H_INCLUDED_

#include "umts_defs.h"
#include "oms_qm.h"
#include "gna_support.h"

#if defined (__cplusplus)
extern "C" {
#endif


/** Constants								**/
// see UMTSC_NUM_TOS_CLASSES in umts_defs.h
#define	UMTSC_NUM_DIFFSERV_CLASSES		64

#define	UMTS_DIFFSERV_COMPONENT(tos)	(tos>>2)

#define	UMTSc_LOG_SIG_QUEUE_UNDEFINED	-1

/** Enumerated Types						**/
typedef enum UmtsT_Tos_Type
	{
	UmtsC_Tos_Tos		= 0,
	UmtsC_Tos_Diffserv,
	UmtsC_Tos_Undefined
	} UmtsT_Tos_Type;

typedef enum UmtsT_MAC_Scheduling_Algorithm
	{
	UmtsC_MAC_Scheduling_Strict_Priority = 0,
	UmtsC_MAC_Scheduling_WRR,
	UmtsC_MAC_Scheduling_MWRR,
	UmtsC_MAC_Scheduling_Undefined
	} UmtsT_MAC_Scheduling_Algorithm;


/** Structures								**/
typedef struct UmtsT_Logical_Ch_Stats
	{
	Boolean		stathandles_are_registered;

	Stathandle	buffer_usage_bytes_stath;
	Stathandle	buffer_usage_pks_stath;
	Stathandle	q_delay_dev_stath;
	Stathandle	q_delay_stath;
	Stathandle	traff_dropped_bps_stath;
	Stathandle	traff_dropped_pps_stath;
	Stathandle	traff_rcvd_bps_stath;
	Stathandle	traff_rcvd_pps_stath;
	Stathandle	traff_sent_bps_stath;
	Stathandle	traff_sent_pps_stath;
	Stathandle	load_bps_stath;
	Stathandle	load_pps_stath;

	/* Used to calculate queue delay variation statistic.					*/
	GnaT_Stat_Data*	delay_stat_data_ptr;
	} UmtsT_Logical_Ch_Stats;

typedef struct UmtsT_Logical_Ch_Info
	{
	char	name [256];		       			/* Unique name for logical channel.				*/
	int		ue_index;		         		/* Index of UE this logical ch is defined on. 	*/
	char	ue_name [256];	     			/* Name of UE this logical ch is defined on.	*/
	int		index;			         		/* Globally unique index for logical ch.		*/
	int		qos;			           		/* Mapping to transport channel.				*/

	int		priority;		         		/* Used in MAC Scheduling algorithm	  			*/
	double	weight;            				/*  to multiplex logical to transport.			*/
	
	int		num_supported_tos_diffserv;
	int*	supported_tos_diffserv_array;
	
	int		num_supported_signal_procs;		/* Number of supported signlaing procedures. 	*/
	int *	supported_singal_proces_array;	/* Array of supported signaling procedures.	 	*/

	/* Store the queue scheme used by this logical channel's transport channel (so RNC can 	*/
	/* reference it).																		*/
	UmtsT_MAC_Scheduling_Algorithm	qscheme_for_transport_ch;
	
	/* Statistics (PER LOG CHNL) 															*/
	UmtsT_Logical_Ch_Stats	ue_stats;
	UmtsT_Logical_Ch_Stats	rnc_stats;
	
	/* Used to write configuration log messages.											*/
	Log_Handle	logical_ch_config_log_handle;
	
	} UmtsT_Logical_Ch_Info;

typedef struct UmtsT_Logical_Chs_on_UE
	{
	int						ue_index;

	int						num_logical_chs;
	UmtsT_Logical_Ch_Info**	logical_ch_info_array;	/* indexed by logical ch index	*/
	} UmtsT_Logical_Chs_on_UE;

typedef struct UmtsT_Logical_Ch_Tos_Mapping
	{
	int						ue_index;
	
	UmtsT_Tos_Type			tos_type;
	UmtsT_Logical_Ch_Info**	logical_ch_info_by_tos;	/* indexed by ToS/Diffserv 	*/
	} UmtsT_Logical_Ch_Tos_Mapping;

/* Entry of the mapping table from transport 		*/
/* to constituent logical channels.					*/
typedef struct UmtsT_Logical_Channel_Pool
	{
	int						ue_index;
	
	/* Each transport channel has unique QoS.		*/
	int						qos;

	/* List of logical channels associated with 	*/
	/* this transport channel.						*/
	int						num_logical_chs;
	UmtsT_Logical_Ch_Info**	logical_ch_array;

	/* Used to map logical channels to queue index	*/
	/* (using logical channel index).				*/
	int*					logical_ch_to_queue_index_array;

	/* Set of queues to multiplex logical channels	*/
	/* onto this struct's transport channel.		*/
	OmsT_Qm_Info*			transport_ch_qm_info_ptr;
	int						num_pks_enqueued;
	
	/* WAIT queue is first stop for packets intended*/
	/* for this OMS_QM.  Need to wait here until	*/
	/* end of processing time, then they are able	*/
	/* to be added to logical queues.				*/
	OmsT_Buffer_Handle		wait_buffer_hndl;
	} UmtsT_Logical_Channel_Pool;


/* Used to keep track of a single data point for a given logical channel.	*/
typedef struct UmtsT_Logical_Ch_Retx_Stat_Entry
	{
	UmtsT_Logical_Ch_Info*	logical_ch_info_ptr;
	double					data_point;
	} UmtsT_Logical_Ch_Retx_Stat_Entry;

/* Attached to packets sent to the retransmit queue, which may have 		*/
/* segments from multiple logical channels (if using concatenation).		*/
typedef struct UmtsT_Logical_Ch_Retx_Stats_Info
	{
	int									num_data_points;
	UmtsT_Logical_Ch_Retx_Stat_Entry	data_point_array [64];
	} UmtsT_Logical_Ch_Retx_Stats_Info;

/** Global Variables						**/
extern int								global_logical_ch_count;		/* used to get unique index	for logical data channels.		*/
extern int								global_logical_sig_ch_count;	/* used to get unique index for logical signaling channels. */
extern UmtsT_Logical_Chs_on_UE*			global_logical_chs_by_ue;	 	/* indexed by UE			*/	/* filled by GMM		*/
extern UmtsT_Logical_Ch_Tos_Mapping*	global_logical_ch_tos_by_ue; 	/* indexed by UE			*/	/* filled by GMM		*/
extern UmtsT_Logical_Chs_on_UE*			global_logical_sig_chs_by_ue;	/* indexed by UE			*/	/* filled by GMM		*/
extern PrgT_String_Hash_Table **		global_logical_sig_ch_mappings; /* indexed by UE			*/	/* fileed by GMM		*/

/** Function Declarations					**/
/** FUNCTIONS USED BY GMM					**/
void 	umts_logical_ch_info_init (int num_ues);
void 	umts_logical_sig_ch_info_init (int num_ues);
void 	umts_logical_ch_info_entry_init (int ue_index, UmtsT_Tos_Type tos_type, int num_logical_chs);
void	umts_logical_sig_ch_info_entry_init (int ue_index, int num_logical_chs);
int		umts_logical_ch_qos_get (int ue_index, int ip_tos, UmtsT_Logical_Ch_Info** logical_ch_info_ptr_ptr);

/** FUNCTIONS USED BY RLC/MAC				**/
OmsT_Qm_Info*		umts_logical_ch_qm_info_create (int qos, int num_queues, UmtsT_Logical_Ch_Info** queue_config_array, int queue_scheme, Log_Handle log_handle, Boolean write_log);
void				umts_logical_ch_qm_functions_register ();
OmsT_Qm_Info*		umts_logical_ch_qm_info_assign (int PRG_ARG_UNUSED (interface_row_index), double PRG_ARG_UNUSED (speed), 
						OmsT_Qm_Info * qm_info, OmsT_Buffer_Pool_Handle PRG_ARG_UNUSED (buffer_pool_handle));
OmsT_Qm_Queue_Pool*	umts_logical_ch_qm_queue_pool_create (OmsT_Qm_Info* qm_info_ptr);
OmsT_Qm_Attributes*	umts_logical_ch_pool_queues_create (int queue_or_pool_count, int buffer_size_pkts);
int*				umts_logical_ch_queues_priority_mapping_create (UmtsT_Logical_Ch_Info** queue_config_array, int num_queues, int queue_scheme, Log_Handle log_handle, Boolean write_log);
void				umts_logical_ch_equal_priority_queues_log_write (Log_Handle log_handle, char* max_prio_ch_name, char* other_ch_name, int priority);

Packet*				umts_logical_ch_pk_dequeue (UmtsT_Logical_Channel_Pool* logical_ch_pool_ptr);

void				umts_logical_ch_pool_flush (UmtsT_Logical_Channel_Pool* logical_ch_pool_ptr);
void				umts_logical_ch_pool_buffers_destroy (UmtsT_Logical_Channel_Pool* logical_ch_pool_ptr);

Boolean				umts_logical_ch_logical_queues_are_empty (UmtsT_Logical_Channel_Pool* logical_ch_pool_ptr);
Boolean				umts_logical_ch_wait_queue_is_empty (UmtsT_Logical_Channel_Pool* logical_ch_pool_ptr);
Boolean				umts_logical_ch_special_sig_proc_decide (int message_type);
int					umts_logical_sig_ch_mapping_check (PrgT_String_Hash_Table * mapping_htable_ptr, Packet * pkptr);
PrgT_String_Hash_Table * umts_logical_sig_ch_mapping_create (UmtsT_Logical_Channel_Pool * logical_sig_ch_pool_ptr, int num_logical_sig_chs_on_ue, int ue_index);

/**** OMS_QM CALLBACKS ****/
void				umts_logical_ch_qm_attr_get (OmsT_Qm_Queue_Pool *pool_ptr, int attr_type, int q_index, double *return_value_dbl);
OmsT_Buffer_Insert 	umts_logical_ch_qm_enqueue_test (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Info* q_info_ptr, Packet* pkptr, OmsT_Qm_Pkt_Info PRG_ARG_UNUSED (qm_pkt_info));
Boolean 			umts_logical_ch_qm_dequeue_test (OmsT_Qm_Queue_Info* q_info_ptr);
double				umts_logical_ch_qm_dequeue_time_get (OmsT_Qm_Info* PRG_ARG_UNUSED (qm_info), double curr_time, double PRG_ARG_UNUSED (prev_dep_time));
double				umts_logical_ch_qm_service_time_get (OmsT_Qm_Info* qm_info, Packet* pkptr);
Boolean				umts_logical_ch_qm_micro_sim_disable (OmsT_Qm_Queue_Info* PRG_ARG_UNUSED (qinfo_ptr));

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif		/* _UMTS_LOGICAL_CH_SUPPORT_H_INCLUDED_ */
