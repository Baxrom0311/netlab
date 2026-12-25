/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/llm_mac.h (9691 bytes, 235 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of llm/llm_mac.pr.c.
 */
/** llm_mac.h                                       **/
/** File that defines data structures and constants **/
/** used in the ethernet lan model                  **/

/*****************************************************/
/*           Copyright (c) 1987-2008                 */  
/*			by OPNET Technologies, Inc.				 */
/*            (A Delaware Corporation)               */  
/*        7255 Woodmont Av., Suite 250              */  
/*     Bethesda, MD 20814, U.S.A.       */
/*              All Rights Reserved.                 */  
/*****************************************************/

/* Protect against multiple includes. 	*/
#ifndef	_LLM_MAC_H_INCLUDED_
#define _LLM_MAC_H_INCLUDED_

#include "oms_bgutil.h"
#include "oms_bkg_util.h"

#if defined (__cplusplus)
extern "C" {
#endif

/* ---- (SECTION_SC) SYMBOLIC CONSTANTS ----------- */

/*	Typedef to indicate queue identfiers.			*/
typedef	int							LlmT_Queue_Id;

/*	Constants used for controlling the frame size.	*/
#define ETH_MIN_DATA_SIZE			368
#define ETH_MAX_DATA_SIZE			12000
#define ETH_MIN_FRAME_SIZE			512
#define ETH_PREAMBLE_SIZE			64
#define	INVALID_QUEUE_INDEX			-1

/*	Wild-carding ethernet address which represents	*/
/*	any destination.								*/
#define ETH_MAC_BROADCAST_ADDR		-1
#define	BRIDGE_BROADCAST_ADDR		-2

/* 	Server status for servicing packets.			*/
typedef enum
	{
	EthC_Lan_Idle,
	EthC_Lan_Busy
	} EthT_Lan_Status;

/*	Data structure for each device associated with	*/
/*	the LAN node in the switched mode of operation.	*/
/*	The same ds is used for internal as well as		*/
/*	external members.								*/
typedef struct
	{
	int							q_size;
	List*						queue;
	OmsT_Bkg_Util_Queue_Info*	bkg_util_q_info_ptr;
	OmsT_Bgutil_Routed_State*	bgutil_routed_state_ptr;
	} EthT_Sw_Lan_Dev_Record;

/*	In the switched mode, there are three stages	*/
/*	through which packets go before completing		*/
/*	service. Define enumeration constants for		*/
/*	these.											*/
typedef enum
	{
	EthC_Sw_Lan_Q_Type_Unspec = -1,
	EthC_Sw_Lan_Input_Port_Q,
	EthC_Sw_Lan_Sw_Proc_Q,
	EthC_Sw_Lan_Output_Port_Q
	} EthT_Sw_Lan_Q_Type;

/*	When IP fragments packets, LLM needs to handle	*/
/*	them in a special manner as the IP fragments	*/
/*	do not contain any transport layer information	*/
/*	(like local port, remote port) which LLM needs	*/
/*	to associate the incoming packets to a wkstn	*/
/*	identifier.										*/
typedef struct
	{
	int			ip_frag_list_size;
	List*		ip_frag_lptr;
	} EthT_Ip_Frag_List;

/*	Enum for internal member identifier. When IP 	*/
/*	fragment arrives, it is inserted in the IP 		*/
/*	frag list and "Int_mem_Id_Ipfrag" is returned 	*/
/*	indicating that this is an IP frag.				*/
typedef enum
	{
	EthC_Int_Mem_Id_Unspec = -1,
	EthC_Int_Mem_Id_Ipfrag = -2
	} EthT_Int_Mem_Id;

/*	Enum for transport connection information 		*/
/*	like remote and local port.						*/
#define	EthC_Loc_Port_Unspec 	-10
#define EthC_Rem_Port_Unspec 	-9
typedef int		EthT_Port_Status;

/*	Enum for destination type.						*/
typedef enum
	{
	EthC_Addr_Unspec = -1,
	EthC_Internal_Member_Addr,
	EthC_External_Member_Addr,
	EthC_Broadcast_Addr
	} EthT_Dest_Type;

/*	Enum for external member type: LLM or hub 		*/
/*	or Bridge.										*/
typedef enum
	{
	LlmC_Ext_Mem_Unspec = -1,
	LlmC_Ext_Mem_Bridge,
	LlmC_Ext_Mem_Hub,
	LlmC_Ext_Mem_Llm
	} LlmT_Ext_Mem_Type;

/*	Data structure that contains information like	*/
/* 	instrm and outstrm for each broadcast capable 	*/
/*	external member (e.g., bridge, switch, LLM		*/
/*	node or a hub).									*/
typedef struct
	{
	LlmT_Ext_Mem_Type		ext_mem_type;
	int						ext_mem_instrm;
	int						ext_mem_outstrm;
	OpT_Int64				ext_mem_mac_addr;
	} LlmT_Bcast_Capable_Ext_Mem_Info;

/*	Data structure that contains information on 	*/
/*	remote devices connedted to the LAN node using	*/
/*	a intermediate device (e.g., bridge, another 	*/
/*	LLM node, etc.).								*/
typedef struct
	{
	OpT_Int64		remote_device_mac_addr;
	int				intermediate_device_instrm;
	int				intermediate_device_outstrm;
	} LlmT_Remote_Device_Info;

/*	Local Function Prototypes						*/
void 				llm_mac_sv_init ();
void				llm_llc_ici_create ();
void				llm_mac_layer_addressing_init ();
void				llm_mac_ip_frag_struct_create ();
void 				llm_mac_statistics_init ();
void				llm_mac_bkg_util_config_info_init ();
void				llm_mac_process_register();
void				llm_mac_prhandle_attr_set ();
void				llm_mac_external_member_update_in_lanhandle (int lan_link_count);
void				llm_mac_sw_specific_list_create ();
LlmT_Queue_Id		llm_mac_pkt_arrival_handle ();
LlmT_Queue_Id		llm_mac_int_mem_pkt_arrival_handle (Packet* llc_pkptr);
void 				llm_mac_frame_processing (Packet* llc_pkptr, LlmT_Queue_Id q_index, OpT_Int64 dest_addr, int protocol_type);
void				llm_mac_int_mem_id_find (Packet* llc_pkptr, EthT_Int_Mem_Id* int_mem_id_ptr);
EthT_Int_Mem_Id		llm_mac_internal_member_identifier_get (Packet* llc_pkptr);
Boolean				llm_mac_arrival_serviceable (LlmT_Queue_Id q_id);	
void 				llm_mac_higher_layer_pkt_send (Packet* lan_pkptr);
void				llm_mac_pkt_dest_type_find (Packet* lan_pkptr, EthT_Dest_Type* dest_type_ptr, OpT_Int64* dest_addr_ptr, int* mac_id_ptr);	
LlmT_Queue_Id		llm_mac_ext_mem_pkt_arrival_handle (Packet* lan_pkptr, int instrm_index);
Compcode			llm_mac_ext_mem_table_lookup (OpT_Int64 dest_addr, int* outstrm);
void				llm_mac_instrm_to_ext_mem_map ();
LlmT_Queue_Id		llm_mac_active_queue_find (LlmT_Queue_Id q_id);  
double 				llm_mac_pkt_svc_time_compute (LlmT_Queue_Id q_index);
double				llm_mac_switched_pkt_svc_time_compute (LlmT_Queue_Id q_index);
void 				llm_mac_server_status_table_create ();
void				eth_switched_lan_device_list_create ();
void 				llm_mac_svr_status_set (LlmT_Queue_Id q_index);
Boolean				llm_mac_svc_compl_handle (LlmT_Queue_Id queue_index_code);
Boolean				llm_mac_switched_svc_completion (LlmT_Queue_Id queue_index_code);
void 				llm_mac_switching_stage_processing (Packet* pkptr, LlmT_Queue_Id active_queue_id);
void				llm_mac_switching_stage_pkt_arrival_handle (Packet* pkptr, LlmT_Queue_Id queue_id);
void				llm_mac_output_stage_processing (Packet* pkptr, LlmT_Queue_Id queue_id);
void				llm_mac_queue_index_decode (int queue_index_code, EthT_Sw_Lan_Q_Type* queue_type_ptr, 
						int* active_queue_index_ptr);
int					llm_mac_queue_index_encode (EthT_Sw_Lan_Q_Type  queue_type, LlmT_Queue_Id active_queue_id);
void				llm_mac_outstrm_to_ext_mem_map ();
void				llm_mac_error (const char* msg0, const char* msg1, const char* msg2);
void				llm_mac_warn (const char* msg0, const char* msg1, const char* msg2);
void				llm_mac_q_print (int q_num);
void				llm_mac_switched_active_q_info_print (LlmT_Queue_Id queue_index_code);
void 				llm_mac_switched_input_port_list_print ();
void 				llm_mac_switched_sw_proc_list_print ();
void 				llm_mac_switched_output_port_list_print ();
void				llm_mac_ip_frag_struct_create ();
Boolean				llm_mac_remote_device_entry_exists (OpT_Int64 src_address);
void				llm_mac_remote_device_table_update (OpT_Int64 src_address, int in_strm);
void				llm_mac_remote_device_entry_create (OpT_Int64 rem_dev_mac_addr, int in_strm, int out_strm);
Compcode			llm_mac_remote_device_table_lookup (OpT_Int64 dest_addr, int* outstrm);
LlmT_Ext_Mem_Type	llm_mac_bcast_capable_ext_mem_table_update (Objid ext_mem_mac_id, int input_strm, 
						int output_strm, OpT_Int64 mac_address);
void 				llm_mac_remote_device_table_print ();
void 				llm_mac_bcast_capable_ext_mem_table_print ();
void				llm_mac_port_info_get (Packet* llc_pkptr, EthT_Port_Status* local_port_ptr, 
						EthT_Port_Status* remote_port_ptr, Boolean* frag);
EthT_Int_Mem_Id		llm_mac_internal_member_queue_id_get (Packet* lan_pkptr);
void				llm_mac_pkt_insertion_time_set (Packet* pkptr);
void				llm_mac_pkt_insertion_time_get (Packet* pkptr, double* pkt_insertion_time);
void				llm_mac_traffic_stat_update (OpT_Packet_Size pkt_size, OpT_Int64 pkt_src_addr, 
						Boolean pkt_is_outbound, Packet* pkptr);
OpT_Int64			llm_mac_pkt_src_addr_determine (Packet* pkptr);

/* Shared LAN related procedures. */
void				llm_mac_previous_bin_stats_get (double rcvd_pk_size, 
						double* last_bin_bps_load_ptr, double* last_bin_avg_pksize_ptr);
Packet*				llm_mac_higher_layer_pkt_encap (Packet* llc_pkptr, OpT_Int64 dest_addr, int protocol_type);
void				llm_mac_llc_pkt_info_obtain (Packet* llc_pkptr, OpT_Int64* dest_addr_ptr, int* protocol_type_ptr);
double				llm_mac_cont_delay_compute (double* cont_del_stddev_ptr);
void				llm_mac_shared_frame_processing ();
Packet*				llm_mac_higher_layer_pkt_decap (Packet* lan_pkptr, Boolean* data_found_ptr, double* creation_time_ptr);
double				llm_mac_shared_pkt_svc_time_compute ();
int					llm_mac_shared_svc_completion ();
double				llm_cont_delay_compute_using_table (double specified_load, double* cont_del_stddev_ptr);
double				llm_plr_compute_using_table (double specified_load);
void				llm_mac_cont_delay_args_decompose (char* pdf_args, double* pdf_arg0_ptr, double* pdf_arg1_ptr);
double				llm_mac_cont_delay_adjustment_factor_get (double input_pksize);
double				llm_mac_packet_loss_adjustment_factor_get (double input_pksize);

/* Notification Log related functions. 	*/
void				llm_notification_log_init ();
void				llm_mac_incorrect_link_datarate_log_write (double link_speed, double lan_speed);
void				llm_mac_incorrect_link_delay_log_write ();
void				llm_mac_incorrect_llc_pksize_log_write (OpT_Packet_Size pksize);
void				llm_mac_tring_shared_lan_perf_conf_log_write ();
void				llm_mac_fddi_shared_lan_perf_conf_log_write ();


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _LLM_MAC_H_INCLUDED_ */
