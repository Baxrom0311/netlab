/* PROVENANCE: the reference's own process model umts/umts_gtp.pr.m, OPNET Modeler 14.5 standard model library,
 * turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m umts_gtp -mod_dirs C:\Users\Docker\nlgen_pr
 * (191712 bytes, 4900 lines as generated; sha256 922cf0b58a64731c673bca7143e746f263c5f30b80d24970810eee464b7229ff).
 * The installation ships this model as a .pr.m only. Manifest row: model `umts_gtp` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: umts_gtp.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char umts_gtp_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA4E 6B2AFA4E 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <math.h>
#include <string.h>
#include <opnet.h>
#include <oms_dist_support.h>
#include <oms_data_def.h>
#include <oms_pr.h>
#include <oms_tan.h>
#include <ip_addr_v4.h>
#include <ip_rte_v4.h>
#include <ip_higher_layer_proto_reg_sup.h>
#include <ip_support.h>
#include <ip_frag_sup_v3.h>
#include <ip_dgram_sup.h>
#include <umts_support.h>
#include <udp_api.h>
#include <umts_gtp_support.h>

#include "umts_logical_ch_support.h"
#include "nato.h"
	
/* Macros used for transitions.						*/
#define FWD_PKT				(fwd_pkt_f 		== OPC_TRUE)
#define PROCESS_PKT			(process_pkt_f 	== OPC_TRUE)
#define SEND_TO_UDP			(send_to_udp_f 	== OPC_TRUE)
#define TIMER_EXPIRED		(timer_expired_f	== OPC_TRUE)
#define TUNNEL_FOUND		(tunnel_found_f 	== OPC_TRUE)
#define START_TUNNEL		(start_tunnel_f 	== OPC_TRUE)
#define RCVD_GTP_MSG		(rcvd_gtp_msg_f	== OPC_TRUE)
#define TO_HIGH_LAYER		(to_high_layer_f	== OPC_TRUE)
#define	TO_IP				(to_ip_f			== OPC_TRUE)
#define SEND_GTP_MSG		(send_gtp_msg_f	== OPC_TRUE)
#define TUNNEL_ERROR    	((!TUNNEL_FOUND) && (!START_TUNNEL))
#define REM_MSG				((intrpt_type == OPC_INTRPT_REMOTE) && (intrpt_code == UMTSC_GTP_HIGHER_LAYER_MSG))
#define SELF_NOTIF			(op_intrpt_type () == OPC_INTRPT_SELF)	

/* Maximum number of tunnel supported on the router */
#define GTP_MAX_NUM_TUNNEL			5000 
#define GTP_HEADER_STR_MAX			15
#define GTP_NO_DELAY				0.0
#define GTP_SIG_TOS_PREC			224

#define	GTP_U_UDP_LOCAL_PORT		2152
#define	GTP_C_UDP_LOCAL_PORT		2123

#define GTP_INVALID_CN_ID			-1

typedef struct
	{
	Packet *		pkptr;
	int				loc_port;
	int				rem_port;
	IpT_Address		src_addr;
	IpT_Address		rem_addr;
	int 			comm_dir;
	} UmtsT_Gtp_Udp_Send_Info;

/* Home Locator Register database					*/
extern PrgT_String_Hash_Table	*hlr_dbase_hash_table;

/* Function declaration.							*/
static void		umts_gtp_ip_module_discover (void);
static void 	umts_gtp_higher_layer_info_get (void);
static void		umts_gtp_init_sv (void);
static void 	umts_gtp_process_register (void);
static void		umts_gtp_udp_initial_setup (void);
static int		umts_gtp_create_udp_rcv_port (int port_num);
static int		umts_gtp_udp_pk_send (Packet *data_pkptr, int loc_port, int rem_port, IpT_Address src_addr, IpT_Address rem_addr, int comm_dir);
static void 	umts_gtp_gsn_to_gsn_tunnel_setup (void);
static void 	umts_gtp_gsn_to_rnc_tunnel_setup (void);
static void 	umts_gtp_params_discovery (void);
static void		umts_gtp_gsn_tunnel_create (IpT_Address dest_ip_addr, IpT_Address end_point_ip_addr, int qos_type, Packet* pkptr, Boolean status, int direction);
static void		umts_gtp_gsn_tunnel_remove (IpT_Address ue_addr, int ue_qos_type, int direction);
static void		umts_gtp_process_msg_from_hl (int msg, Ici* iciptr);
static void		umts_gtp_tunnel_key_get (IpT_Address ip_addr, int qos_type, int direction, char *key_str);
static void		umts_gtp_send_req (Packet* pkptr, IpT_Address ue_addr, int ue_qos_type, IpT_Address gsn_addr, UmtsT_Gtp_Msg_Type gtp_msg);
static void		umts_gtp_send_pdu_notification_res (IpT_Address dest_addr, int dest_qos_type, IpT_Address gsn_addr);
static void		umts_gtp_pdp_req_process (IpT_Address ue_addr, int ue_qos_type, IpT_Address gsn_addr);
static void		umts_gtp_send_del_pdp_res (IpT_Address ue_addr, int ue_qos_type, IpT_Address gsn_addr);
static void		umts_gtp_to_sgsn_msg_send (int gtp_msg, int cause, unsigned int ue_addr, int qos_type);
static void		umts_gtp_tx_buffer_create (OmsT_Buffer_Pool_Handle* tx_buffer_pool_hndl, OmsT_Buffer_Handle* buffer_handle);
static void		umts_gtp_rx_buffer_create (OmsT_Buffer_Pool_Handle* rx_buffer_pool_hndl, OmsT_Buffer_Handle* buffer_handle);
static void		umts_gtp_buffer_pool_create (UmtsT_Gtp_Params_Info* gtp_params_ptr, OmsT_Buffer_Pool_Handle* tx_buffer_pool_hndl, OmsT_Buffer_Pool_Handle* rx_buffer_pool_hndl);
/* static void 	umts_gtp_incomming_statistics_update (double gtp_tunnel_delay, OpT_Packet_Size pk_size);
static void 	umts_gtp_outgoing_statistics_update (OpT_Packet_Size pk_size);
static void		umts_gtp_gsn_tunnel_pk_tx_buffer_insert (UmtsT_Gtp_Tunnel_Record* tunnel_ptr, Packet* pkptr);
static void		umts_gtp_gsn_tunnel_pk_rx_buffer_insert (UmtsT_Gtp_Tunnel_Record* tunnel_ptr, Packet* pkptr);
static void		umts_gtp_invalid_pk_arrival_log_write (Log_Handle log_hdle);
static void		umts_gtp_invalid_atm_port_connection_log_write (Log_Handle log_hdle);
static void		umts_gtp_hlr_table_print (PrgT_String_Hash_Table	*hlr_hash_table);*/
static void		umts_gtp_invalid_ip_addr_loopback_iface_log_write (Log_Handle log_hdle);
static void		umts_gtp_sim_end (const char* msg1, const char* msg2, const char* msg3);
static Boolean		umts_gtp_tunnel_exists (char* teid_str);
static Packet*		umts_gtp_encapsulate (Packet* payload_pkptr, UmtsT_Gtp_Msg_Type msg_type, UmtsT_Gtp_Pk_Sig_Info* gtp_pk_sig_info_ptr, char* teid_strptr);
static IpT_Address	umts_gtp_virtual_template_ip_addr_get (void);
static IpT_Address	umts_gtp_hlr_entry_find (IpT_Address ip_address);
static OmsT_Buffer_Insert 		umts_gtp_fifo_insert (OmsT_Buffer_Handle PRG_ARG_UNUSED(buffer), void* insert_pkptr_v, void* existing_pkptr_v, double PRG_ARG_UNUSED(existing_time), void* PRG_ARG_UNUSED(insert_data_ptr));
static UmtsT_Gtp_Pk_Sig_Info* 	umts_gtp_sign_info_create_init (IpT_Address ue_addr, int ue_qos_type, UmtsT_Gtp_Cause cause);	
static UmtsT_Gtp_Tunnel_Record*	umts_gtp_tunnel_find (IpT_Address ip_addr, int qos_type, int direction);
static UmtsT_Gtp_Tunnel_Record*	umts_gtp_tunnel_find_from_teid (char *teid_str);

static void		umts_gtp_udp_pk_send_schedule (Packet *data_pkptr, int loc_port, int rem_port, IpT_Address src_addr, IpT_Address rem_addr, int comm_dir);
static int		umts_gtp_cn_index_from_ip_get (IpT_Address sgsn_ip_addr);
static void		umts_gtp_outgoing_uplink_stats_update (double pk_size, IpT_Address rem_addr);	
static void		umts_gtp_outgoing_downlink_stats_update (double pk_size);	
static void		umts_gtp_incomming_uplink_stats_update (double pk_size, double initial_time);	
static void		umts_gtp_incomming_downlink_stats_update (double pk_size, double initial_time, IpT_Address rem_addr);

static unsigned int	umts_gtp_ptmsi_from_ip_addr_obtain (unsigned int dest_addr);

/* Callback functions		*/
#if defined (__cplusplus)
extern "C" {
#endif

static void 	umts_gtp_send_delayed (void* , int );

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End of Header Block */

#if !defined (VOSD_NO_FIN)
#undef	BIN
#undef	BOUT
#define	BIN		FIN_LOCAL_FIELD(_op_last_line_passed) = __LINE__ - _op_block_origin;
#define	BOUT	BIN
#define	BINIT	FIN_LOCAL_FIELD(_op_last_line_passed) = 0; _op_block_origin = __LINE__;
#else
#define	BINIT
#endif /* #if !defined (VOSD_NO_FIN) */



/* State variable definitions */
typedef struct
	{
	/* Internal state tracking for FSM */
	FSM_SYS_STATE
	/* State Variables */
	Objid	                  		my_objid                                        ;	/* Objid for this module. */
	Prohandle	              		my_process_handle                               ;	/* Own process handle */
	PrgT_String_Hash_Table*			gtp_tunnel_hash_table                           ;	/* Hash table to store GTP tunnel information */
	char	                   		node_name [32]                                  ;	/* Node name */
	char	                   		proc_model_name [64]                            ;	/* Process name. */
	Objid	                  		node_objid                                      ;	/* Node objid containing this process. */
	Objid	                  		parent_objid                                    ;	/* Parent process objid. */
	OmsT_Pr_Handle	         		process_record_handle                           ;	/* Process handle for this process. */
	IpT_Address	            		ggsn_ip_addr                                    ;	/* The IP address of the GPRS virtual template. */
	Stathandle	             		gtp_traffic_sent_pks_stathdl                    ;	/*  */
	Stathandle	             		gtp_traffic_sent_bytes_stathdl                  ;	/*  */
	Stathandle	             		gtp_traffic_rcvd_bytes_stathdl                  ;	/*  */
	Stathandle	             		gtp_traffic_rcvd_pks_stathdl                    ;	/*  */
	Stathandle	             		gtp_tunnel_delay_stathdl                        ;
	Stathandle	             		local_uplink_bits_out_stathdl                   ;
	Stathandle	             		local_uplink_packets_out_stathdl                ;
	Stathandle	             		local_uplink_bits_in_stathdl                    ;
	Stathandle	             		local_uplink_packets_in_stathdl                 ;
	Stathandle	             		local_uplink_delay_stathdl                      ;
	Stathandle	             		local_downlink_bits_out_stathdl                 ;
	Stathandle	             		local_downlink_packets_out_stathdl              ;
	Stathandle	             		local_downlink_bits_in_stathdl                  ;
	Stathandle	             		local_downlink_packets_in_stathdl               ;
	Stathandle	             		local_downlink_delay_stathdl                    ;
	Stathandle	             		global_uplink_bits_out_stathdl                  ;
	Stathandle	             		global_uplink_packets_out_stathdl               ;
	Stathandle	             		global_uplink_bits_in_stathdl                   ;
	Stathandle	             		global_uplink_packets_in_stathdl                ;
	Stathandle	             		global_uplink_delay_stathdl                     ;
	Stathandle	             		global_downlink_bits_out_stathdl                ;
	Stathandle	             		global_downlink_packets_out_stathdl             ;
	Stathandle	             		global_downlink_bits_in_stathdl                 ;
	Stathandle	             		global_downlink_packets_in_stathdl              ;
	Stathandle	             		global_downlink_delay_stathdl                   ;
	Stathandle*	            		local_downlink_bits_in_per_sgsn_stathdl         ;
	Stathandle*	            		local_downlink_packets_in_per_sgsn_stathdl      ;
	Stathandle*	            		local_downlink_delay_per_sgsn_stathdl           ;
	Stathandle*	            		local_uplink_bits_out_per_sgsn_stathdl          ;
	Stathandle*	            		local_uplink_packets_out_per_sgsn_stathdl       ;
	int	                    		next_conn_id                                    ;	/* Next available tunnel connection id. */
	Boolean	                		hash_table_created                              ;	/* Indicator of hash table creation */
	Packet *	               		ip_pkptr                                        ;
	Boolean	                		debug_mode                                      ;
	char	                   		gtp_header_str [ GTP_HEADER_STR_MAX]            ;
	UmtsT_Gtp_Tunnel_Record*			tunnel_info_ptr                                 ;
	IpT_Address	            		gsn_node_addr                                   ;
	int	                    		my_process_id                                   ;
	UmtsT_Gtp_Gsn_Node_Type			gsn_node_type                                   ;
	Boolean	                		gtp_addr_match                                  ;
	int	                    		gsn_id                                          ;
	OmsT_Buffer_Pool_Handle			tx_buffer_pool                                  ;
	OmsT_Buffer_Pool_Handle			rx_buffer_pool                                  ;
	char	                   		gsn_node_type_str [10]                          ;
	char	                   		ip_addr_str [64]                                ;
	IpT_Address*	           		apn_ggsn_array                                  ;
	Boolean	                		pk_decapsulated                                 ;
	int	                    		gtp_counter_n3_max                              ;
	Objid	                  		sgsn_process_id                                 ;
	Stathandle	             		sgsn_delay_stathdl                              ;
	Stathandle	             		ggsn_delay_stathdl                              ;
	Stathandle	             		gtp_delay_stathdl                               ;
	Stathandle	             		gtp_throughput_bytes_stathdl                    ;
	Stathandle	             		gtp_throughput_pks_stathdl                      ;
	Stathandle	             		gtp_load_bytes_stathdl                          ;
	Stathandle	             		gtp_load_pks_stathdl                            ;
	Log_Handle	             		log_handle                                      ;
	int	                    		tos_to_qos_mapping_array [UMTSC_NUM_TOS_CLASSES];
	UmtsT_Gtp_Params_Info*	 		gtp_params                                      ;
	int	                    		pdp_context_active                              ;
	Stathandle	             		gtp_traffic_rcvd_bits_qos_stathdl               ;
	Boolean	                		ltrace_active                                   ;
	int	                    		udp_input_strm                                  ;	/* The index of the stream this module used to send packe to lower layer */
	int	                    		udp_output_strm                                 ;	/* The stream that this module used to receive packet form network */
	Objid	                  		udp_objid                                       ;	/* UDP module obj id. */
	int	                    		gtp_c_local_port                                ;	/* Represents the UDP local port used for GTP-C.	 */
	int	                    		gtp_u_local_port                                ;	/* Represents the UDP local port used for GTP-U.	 */
	Ici*	                   		command_ici_ptr                                 ;	/* Use as interface with UDP module.		 */
	int	                    		higher_layer_input_strm                         ;
	int	                    		higher_layer_output_strm                        ;
	Objid	                  		higher_layer_objid                              ;
	int	                    		iu_domain_id                                    ;
	int*	                   		served_rnc_list                                 ;
	char*	                  		serving_sgsn_teid_str                           ;
	IpT_Address	            		serving_sgsn_ip_addr                            ;
	Objid	                  		ip_module_objid                                 ;
	double	                 		gtp_proc_delay                                  ;
	List*	                  		rnc_iu_domain_id_list                           ;	/* List of all CN IDs supported by this RNC. */
	UmtsT_Gtp_Params_Info**			rnc_gtp_params                                  ;	/* 2D array of GTP Params for each supported CN. */
	OmsT_Buffer_Pool_Handle*			rnc_tx_buffer_pool                              ;	/* Tx buffer pool for each core network supported by this RNC. */
	OmsT_Buffer_Pool_Handle*			rnc_rx_buffer_pool                              ;	/* Rx buffer pool for each core network supported by this RNC. */
	int*	                   		rnc_cnid_index                                  ;	/* Stores CN ID indexes in order of rnc_iu_domain_id_list. */
	IpT_Address*	           		rnc_sgsn_ip_array                               ;	/* Array of SGSN IP addresses. */
	int	                    		rnc_num_supported_cns                           ;	/* Used by RNC as the number of core networks supported. */
	} umts_gtp_state;

#define my_objid                		op_sv_ptr->my_objid
#define my_process_handle       		op_sv_ptr->my_process_handle
#define gtp_tunnel_hash_table   		op_sv_ptr->gtp_tunnel_hash_table
#define node_name               		op_sv_ptr->node_name
#define proc_model_name         		op_sv_ptr->proc_model_name
#define node_objid              		op_sv_ptr->node_objid
#define parent_objid            		op_sv_ptr->parent_objid
#define process_record_handle   		op_sv_ptr->process_record_handle
#define ggsn_ip_addr            		op_sv_ptr->ggsn_ip_addr
#define gtp_traffic_sent_pks_stathdl		op_sv_ptr->gtp_traffic_sent_pks_stathdl
#define gtp_traffic_sent_bytes_stathdl		op_sv_ptr->gtp_traffic_sent_bytes_stathdl
#define gtp_traffic_rcvd_bytes_stathdl		op_sv_ptr->gtp_traffic_rcvd_bytes_stathdl
#define gtp_traffic_rcvd_pks_stathdl		op_sv_ptr->gtp_traffic_rcvd_pks_stathdl
#define gtp_tunnel_delay_stathdl		op_sv_ptr->gtp_tunnel_delay_stathdl
#define local_uplink_bits_out_stathdl		op_sv_ptr->local_uplink_bits_out_stathdl
#define local_uplink_packets_out_stathdl		op_sv_ptr->local_uplink_packets_out_stathdl
#define local_uplink_bits_in_stathdl		op_sv_ptr->local_uplink_bits_in_stathdl
#define local_uplink_packets_in_stathdl		op_sv_ptr->local_uplink_packets_in_stathdl
#define local_uplink_delay_stathdl		op_sv_ptr->local_uplink_delay_stathdl
#define local_downlink_bits_out_stathdl		op_sv_ptr->local_downlink_bits_out_stathdl
#define local_downlink_packets_out_stathdl		op_sv_ptr->local_downlink_packets_out_stathdl
#define local_downlink_bits_in_stathdl		op_sv_ptr->local_downlink_bits_in_stathdl
#define local_downlink_packets_in_stathdl		op_sv_ptr->local_downlink_packets_in_stathdl
#define local_downlink_delay_stathdl		op_sv_ptr->local_downlink_delay_stathdl
#define global_uplink_bits_out_stathdl		op_sv_ptr->global_uplink_bits_out_stathdl
#define global_uplink_packets_out_stathdl		op_sv_ptr->global_uplink_packets_out_stathdl
#define global_uplink_bits_in_stathdl		op_sv_ptr->global_uplink_bits_in_stathdl
#define global_uplink_packets_in_stathdl		op_sv_ptr->global_uplink_packets_in_stathdl
#define global_uplink_delay_stathdl		op_sv_ptr->global_uplink_delay_stathdl
#define global_downlink_bits_out_stathdl		op_sv_ptr->global_downlink_bits_out_stathdl
#define global_downlink_packets_out_stathdl		op_sv_ptr->global_downlink_packets_out_stathdl
#define global_downlink_bits_in_stathdl		op_sv_ptr->global_downlink_bits_in_stathdl
#define global_downlink_packets_in_stathdl		op_sv_ptr->global_downlink_packets_in_stathdl
#define global_downlink_delay_stathdl		op_sv_ptr->global_downlink_delay_stathdl
#define local_downlink_bits_in_per_sgsn_stathdl		op_sv_ptr->local_downlink_bits_in_per_sgsn_stathdl
#define local_downlink_packets_in_per_sgsn_stathdl		op_sv_ptr->local_downlink_packets_in_per_sgsn_stathdl
#define local_downlink_delay_per_sgsn_stathdl		op_sv_ptr->local_downlink_delay_per_sgsn_stathdl
#define local_uplink_bits_out_per_sgsn_stathdl		op_sv_ptr->local_uplink_bits_out_per_sgsn_stathdl
#define local_uplink_packets_out_per_sgsn_stathdl		op_sv_ptr->local_uplink_packets_out_per_sgsn_stathdl
#define next_conn_id            		op_sv_ptr->next_conn_id
#define hash_table_created      		op_sv_ptr->hash_table_created
#define ip_pkptr                		op_sv_ptr->ip_pkptr
#define debug_mode              		op_sv_ptr->debug_mode
#define gtp_header_str          		op_sv_ptr->gtp_header_str
#define tunnel_info_ptr         		op_sv_ptr->tunnel_info_ptr
#define gsn_node_addr           		op_sv_ptr->gsn_node_addr
#define my_process_id           		op_sv_ptr->my_process_id
#define gsn_node_type           		op_sv_ptr->gsn_node_type
#define gtp_addr_match          		op_sv_ptr->gtp_addr_match
#define gsn_id                  		op_sv_ptr->gsn_id
#define tx_buffer_pool          		op_sv_ptr->tx_buffer_pool
#define rx_buffer_pool          		op_sv_ptr->rx_buffer_pool
#define gsn_node_type_str       		op_sv_ptr->gsn_node_type_str
#define ip_addr_str             		op_sv_ptr->ip_addr_str
#define apn_ggsn_array          		op_sv_ptr->apn_ggsn_array
#define pk_decapsulated         		op_sv_ptr->pk_decapsulated
#define gtp_counter_n3_max      		op_sv_ptr->gtp_counter_n3_max
#define sgsn_process_id         		op_sv_ptr->sgsn_process_id
#define sgsn_delay_stathdl      		op_sv_ptr->sgsn_delay_stathdl
#define ggsn_delay_stathdl      		op_sv_ptr->ggsn_delay_stathdl
#define gtp_delay_stathdl       		op_sv_ptr->gtp_delay_stathdl
#define gtp_throughput_bytes_stathdl		op_sv_ptr->gtp_throughput_bytes_stathdl
#define gtp_throughput_pks_stathdl		op_sv_ptr->gtp_throughput_pks_stathdl
#define gtp_load_bytes_stathdl  		op_sv_ptr->gtp_load_bytes_stathdl
#define gtp_load_pks_stathdl    		op_sv_ptr->gtp_load_pks_stathdl
#define log_handle              		op_sv_ptr->log_handle
#define tos_to_qos_mapping_array		op_sv_ptr->tos_to_qos_mapping_array
#define gtp_params              		op_sv_ptr->gtp_params
#define pdp_context_active      		op_sv_ptr->pdp_context_active
#define gtp_traffic_rcvd_bits_qos_stathdl		op_sv_ptr->gtp_traffic_rcvd_bits_qos_stathdl
#define ltrace_active           		op_sv_ptr->ltrace_active
#define udp_input_strm          		op_sv_ptr->udp_input_strm
#define udp_output_strm         		op_sv_ptr->udp_output_strm
#define udp_objid               		op_sv_ptr->udp_objid
#define gtp_c_local_port        		op_sv_ptr->gtp_c_local_port
#define gtp_u_local_port        		op_sv_ptr->gtp_u_local_port
#define command_ici_ptr         		op_sv_ptr->command_ici_ptr
#define higher_layer_input_strm 		op_sv_ptr->higher_layer_input_strm
#define higher_layer_output_strm		op_sv_ptr->higher_layer_output_strm
#define higher_layer_objid      		op_sv_ptr->higher_layer_objid
#define iu_domain_id            		op_sv_ptr->iu_domain_id
#define served_rnc_list         		op_sv_ptr->served_rnc_list
#define serving_sgsn_teid_str   		op_sv_ptr->serving_sgsn_teid_str
#define serving_sgsn_ip_addr    		op_sv_ptr->serving_sgsn_ip_addr
#define ip_module_objid         		op_sv_ptr->ip_module_objid
#define gtp_proc_delay          		op_sv_ptr->gtp_proc_delay
#define rnc_iu_domain_id_list   		op_sv_ptr->rnc_iu_domain_id_list
#define rnc_gtp_params          		op_sv_ptr->rnc_gtp_params
#define rnc_tx_buffer_pool      		op_sv_ptr->rnc_tx_buffer_pool
#define rnc_rx_buffer_pool      		op_sv_ptr->rnc_rx_buffer_pool
#define rnc_cnid_index          		op_sv_ptr->rnc_cnid_index
#define rnc_sgsn_ip_array       		op_sv_ptr->rnc_sgsn_ip_array
#define rnc_num_supported_cns   		op_sv_ptr->rnc_num_supported_cns

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	umts_gtp_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((umts_gtp_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
umts_gtp_ip_module_discover (void)
	{
	List*			discovered_proc_records_lptr;
	OmsT_Pr_Handle	process_record_hdl;

	/** This function obtains the objid of the IP module that exists	**/
	/** in the current node. This is done by GTP only if this is a GGSN	**/
	/** node.															**/
	FIN (umts_gtp_ip_module_discover (void));

	/* Initialize the list.												*/
	discovered_proc_records_lptr = op_prg_list_create ();
	
	/*	Look for the IP module regitered in this node.					*/
	oms_pr_process_discover (OPC_OBJID_INVALID, discovered_proc_records_lptr,
	"node objid",	OMSC_PR_OBJID,		node_objid,
	"protocol",		OMSC_PR_STRING,		"ip",
	OPC_NIL);

	/* There must be either zero or one IP module in the node (if there	*/
	/* were multiple, then ip_encap would terminate the simulation).	*/
	if (op_prg_list_size (discovered_proc_records_lptr) == 1)
		{
		/* Access the process record of IP's parent process.			*/
		process_record_hdl = (OmsT_Pr_Handle) op_prg_list_access (discovered_proc_records_lptr, OPC_LISTPOS_HEAD);
	
		/* Obtain the IP module objid.									*/
		oms_pr_attr_get (process_record_hdl, "module objid", OMSC_PR_OBJID, &ip_module_objid);
		}
	else
		op_sim_end ("GGSN-GTP: Incorrect number of IP modules in this GGSN node.","Simulation will stop.", "Verify the architecture of this GGSN node.","");
	
	/* Free the list memory.											*/
	op_prg_mem_free (discovered_proc_records_lptr);
	
	FOUT;
	}

static void 
umts_gtp_higher_layer_info_get (void)
	{
	char 			umts_protocol_str [32];
	List			proc_record_handle_list;
	OmsT_Pr_Handle	process_record_hdle;
	double			iu_domain_id_dbl;
	double			rnc_id_dbl;

	/** This function obtain the following information that corresponds **/
	/** to the higher layer neighbor module:							**/
	/**  - module objid													**/
	/**  - input stream index											**/
	/**  - output stream index											**/
	/** The values are returned in the corresponding state variables.	**/
	FIN (umts_gtp_higher_layer_info_get (void));

	/* Copy the appropriate GSN type.									*/
	switch (gsn_node_type)
		{
		case UmtsC_Gtp_Sgsn:
			strcpy (umts_protocol_str, "cn");
			break;
		case UmtsC_Gtp_Rnc:
			strcpy (umts_protocol_str, "rnc");
			break;
		default:
			/* This is an unexpected case stiop the simulation.			*/
			op_sim_end ("Unexpected UMTS higher layer type.","Simulation will stop.", "GTP module expects to dicovery higher layer modules just", "inside RNC and SGSN node models.");
		}
	
	/* Find the stream index connect this module to higher layer module	*/
	/* which can be RNC or SGSN. Obtain the process registry for the 	*/
	/* higher layer module.												*/
	op_prg_list_init (&proc_record_handle_list);
	oms_pr_process_discover (OPC_OBJID_INVALID, &proc_record_handle_list,
		"node objid",		OMSC_PR_OBJID,		node_objid,
		"umts_protocol",	OMSC_PR_STRING,		umts_protocol_str,
			OPC_NIL);

	/* Assume there is only one higher layer module. Get the process 	*/
	/* record handle for the higher layer process model.				*/
	process_record_hdle = (OmsT_Pr_Handle) op_prg_list_access (&proc_record_handle_list, OPC_LISTPOS_HEAD);

	/* Obtain the module object id of the higher layer module.			*/
    oms_pr_attr_get (process_record_hdle, "module objid", OMSC_PR_OBJID, &higher_layer_objid);
	
	/* Get the Iu domain id.											*/
	if (gsn_node_type == UmtsC_Gtp_Sgsn)
		{
		/* If this is a SGSN node read the domain_id field.				*/	
		oms_pr_attr_get (process_record_hdle, "domain_id", 	OMSC_PR_NUMBER, &iu_domain_id_dbl);

		/* Convert from double to integer.								*/
		iu_domain_id = (int) iu_domain_id_dbl;

		/* Advertise the Iu domain id. This attribute is used to match	*/
		/* GTP tunnels along the Iu interface.							*/
		oms_pr_attr_set (process_record_handle,	"iu_domain_id",	
			OMSC_PR_NUMBER, (double)iu_domain_id, OPC_NIL);

		}
	else
		{
		/* For RNC nodes read the cn id field.							*/	
		oms_pr_attr_get (process_record_hdle, "cn id", 	OMSC_PR_POINTER, &rnc_iu_domain_id_list);

		/* Also get the rnc id advertised by the RNC module.			*/
		oms_pr_attr_get (process_record_hdle, "rnc_id", OMSC_PR_NUMBER, &rnc_id_dbl);
		
		/* Advertise the rnc id that corresponds to the current GTP 	*/
		/* module.														*/
		oms_pr_attr_set (process_record_handle,	"rnc_id", OMSC_PR_NUMBER, (double)rnc_id_dbl, OPC_NIL);

		/* Advertise the rnc id that corresponds to the current GTP 	*/
		/* module.														*/
		oms_pr_attr_set (process_record_handle,	"iu_domain_id", OMSC_PR_POINTER, rnc_iu_domain_id_list, OPC_NIL);
		
		/* Initialize RNC GTP Params array.								*/
		rnc_gtp_params = (UmtsT_Gtp_Params_Info**) op_prg_mem_alloc (sizeof (UmtsT_Gtp_Params_Info*)*op_prg_list_size (rnc_iu_domain_id_list));
		
		/* Obtain the total number of supported SGSN IDs.				*/
		rnc_num_supported_cns = op_prg_list_size (rnc_iu_domain_id_list);
		
		/* Initialize CN ID index to CN ID array.						*/
		rnc_cnid_index = (int*) op_prg_mem_alloc (sizeof (int)*rnc_num_supported_cns);
		
		/* Initialize array of SGSN IP addresses.						*/
		rnc_sgsn_ip_array = (IpT_Address*) op_prg_mem_alloc (sizeof (IpT_Address)*rnc_num_supported_cns);
		}
	
	/* Determine the input and output stream indexes that connect the	*/
	/* GTP module with the higher layer.								*/
	oms_tan_neighbor_streams_find (my_objid, higher_layer_objid, &higher_layer_input_strm, &higher_layer_output_strm);

	/* Empty the list contents.											*/
	while (op_prg_list_size (&proc_record_handle_list) > 0)
		op_prg_list_remove (&proc_record_handle_list, OPC_LISTPOS_HEAD);

	FOUT;
	}

static void
umts_gtp_init_sv (void)
	{
 	Objid 	comp_attr_id;
	Objid	comp_attr_child_id;
		
	/** This functions reads the process attributes values and			**/
	/** initializes the state variables to the appropriate values.		**/
	FIN (umts_gtp_init_sv (void));
	
	/* Set the flag that indicates whether the simulation is 			*/
	/* running in debug	mode.											*/
	debug_mode = op_sim_debug (); 
	
	/* Obtain the objid for this module (GTP).							*/
	my_objid = op_id_self ();

	/* Obtain the node id which this module belongs to.					*/
	node_objid = op_topo_parent (my_objid);
	
	/* Get the process handler.											*/
	my_process_handle = op_pro_self ();
	
	/* Get the process name.											*/
	op_ima_obj_attr_get (my_objid, "process model", proc_model_name);
	op_ima_obj_attr_get (my_objid, "UMTS node type",  &gsn_node_type);
	op_ima_obj_attr_get_str (my_objid, "name", 32, node_name);
	
	/* Get the GSN ID value.											*/
	op_ima_obj_attr_get (my_objid, "GGSN ID", &gsn_id);
	
	/* Get the ToS to QoS mapping if this is a GGSN node.				*/
	switch (gsn_node_type)
		{
		case UmtsC_Gtp_Ggsn:
			/* Read the GTP parameters mapping table that will be used 	*/
			/* to determine the UMTS QoS classes of higher layer packets*/
			/* based on	their assigned ToS classes.						*/
			op_ima_obj_attr_get (my_objid, "GTP Parameters", &comp_attr_id);
		
			/* The compound attribute has only a single row.			*/
			comp_attr_child_id = op_topo_child (comp_attr_id, OPC_OBJTYPE_GENERIC, 0);

			/* Allocate memory for the GTP parameters record.			*/	
			gtp_params = (UmtsT_Gtp_Params_Info *) op_prg_mem_alloc (sizeof (UmtsT_Gtp_Params_Info));
			
			/* Fill the mapping array.									*/
			op_ima_obj_attr_get (comp_attr_child_id, "T3 Response Wait Time",		&gtp_params->max_t3_response_delay);
			op_ima_obj_attr_get (comp_attr_child_id, "N3 Request Retry Limit",		&gtp_params->max_n3_counter_requests);
			op_ima_obj_attr_get (comp_attr_child_id, "Processing Delay",			&gtp_params->processing_delay);
			op_ima_obj_attr_get (comp_attr_child_id, "Maximum Active Tunnel Count",	&gtp_params->max_pdp_context);
			op_ima_obj_attr_get (comp_attr_child_id, "N3 Buffer Size",				&gtp_params->max_buffer_size);
			
			/* Create the GTP tunnels buffer pool.						*/
			umts_gtp_buffer_pool_create (gtp_params, &tx_buffer_pool, &rx_buffer_pool);

			/* Obtain the IP module objid.								*/
			umts_gtp_ip_module_discover ();		

			/* Storing the GSn node type in a string.					*/
			strcpy (gsn_node_type_str, "GGSN");
			break;
		case UmtsC_Gtp_Sgsn:
			/* Storing the GSn node type in a string.					*/		
			strcpy (gsn_node_type_str, "SGSN");
			break;
		case  UmtsC_Gtp_Rnc:
			/* For the RNC node the GSN ID is not used, make sure a 	*/
			/* negative value is assigned to it.						*/
			gsn_id = -1;
		
			/* Storing the GSn node type in a string.					*/		
			strcpy (gsn_node_type_str, "RNC");
		
		default:
			break;
		}

	/* Initialize the number of active tunnels to zero.					*/
	pdp_context_active	= 0;

	/* Get a log file handle.                             			    */
	log_handle = op_prg_log_handle_create (OpC_Log_Category_Configuration, "UMTS", "GTP", 15);
	
	/* Header used for trace information.								*/
	sprintf (gtp_header_str, "%s-GTP", gsn_node_type_str);
	
	/* Create the GTP tunnels hash table. It will be use by the core	*/
	/* network in order to map	every UE to its corrsponding GTP tunnel.*/
	if (gtp_tunnel_hash_table == OPC_NIL)
		gtp_tunnel_hash_table  = (PrgT_String_Hash_Table *) prg_string_hash_table_create (20, UMTSC_TEID_STR_SIZE);
	
	/* Register all other local statistics.								*/
	local_uplink_bits_out_stathdl 		= op_stat_reg ("UMTS GTP.Uplink Traffic Sent (bits/sec)", 			OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);	
	local_uplink_packets_out_stathdl 	= op_stat_reg ("UMTS GTP.Uplink Traffic Sent (packets/sec)", 		OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);	
	local_uplink_bits_in_stathdl 		= op_stat_reg ("UMTS GTP.Uplink Traffic Received (bits/sec)", 		OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	local_uplink_packets_in_stathdl 	= op_stat_reg ("UMTS GTP.Uplink Traffic Received (packets/sec)", 	OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	local_uplink_delay_stathdl 			= op_stat_reg ("UMTS GTP.Uplink Tunnel Delay (sec)",				OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);

	local_downlink_bits_out_stathdl 	= op_stat_reg ("UMTS GTP.Downlink Traffic Sent (bits/sec)", 		OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);	
	local_downlink_packets_out_stathdl	= op_stat_reg ("UMTS GTP.Downlink Traffic Sent (packets/sec)", 		OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);	
	local_downlink_bits_in_stathdl		= op_stat_reg ("UMTS GTP.Downlink Traffic Received (bits/sec)", 	OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	local_downlink_packets_in_stathdl	= op_stat_reg ("UMTS GTP.Downlink Traffic Received (packets/sec)", 	OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	local_downlink_delay_stathdl 		= op_stat_reg ("UMTS GTP.Downlink Tunnel Delay (sec)",				OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);

	
	/* Register global statistics.										*/
	global_uplink_bits_out_stathdl   	= op_stat_reg ("UMTS GTP.Uplink Traffic Sent (bits/sec)",			OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);	 
	global_uplink_packets_out_stathdl	= op_stat_reg ("UMTS GTP.Uplink Traffic Sent (packets/sec)", 		OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);

	global_downlink_bits_out_stathdl	= op_stat_reg ("UMTS GTP.Downlink Traffic Sent (bits/sec)", 		OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
	global_downlink_packets_out_stathdl = op_stat_reg ("UMTS GTP.Downlink Traffic Sent (packets/sec)", 		OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
	
	global_uplink_bits_in_stathdl		= op_stat_reg ("UMTS GTP.Uplink Traffic Received (bits/sec)", 		OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
	global_uplink_packets_in_stathdl	= op_stat_reg ("UMTS GTP.Uplink Traffic Received (packets/sec)", 	OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
	
	global_downlink_bits_in_stathdl		= op_stat_reg ("UMTS GTP.Downlink Traffic Received (bits/sec)", 	OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
	global_downlink_packets_in_stathdl	= op_stat_reg ("UMTS GTP.Downlink Traffic Received (packets/sec)", 	OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);

	global_downlink_delay_stathdl		= op_stat_reg ("UMTS GTP.Downlink Tunnel Delay (sec)",				OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
	global_uplink_delay_stathdl			= op_stat_reg ("UMTS GTP.Uplink Tunnel Delay (sec)",				OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
		
	/* Initialize the values of the different streams releated to this	*/
	/* module.															*/
	higher_layer_input_strm	= higher_layer_output_strm = -1;
	udp_input_strm = udp_output_strm = -1;
	
	FOUT;
	}

static void 
umts_gtp_process_register (void)
	{		
	/** Register information about this GTP process.		**/
	FIN (umts_gtp_process_register (void));
		
	/* Time to register this process in the model wide 		*/
	/* process registry.									*/
	process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register (node_objid, my_objid, my_process_handle, proc_model_name);
	
	/* Advertise the attributes in the process registery 	*/
	/* that will be queried by the neighbor modules.		*/
	oms_pr_attr_set (process_record_handle,
		"node objid",			OMSC_PR_OBJID,			node_objid,
		"protocol",				OMSC_PR_STRING,			"gtp",
		"umts_protocol",		OMSC_PR_STRING,			"gtp",
		"gtp_node_type",		OMSC_PR_NUMBER,			(double)gsn_node_type,
		"module id",   			OMSC_PR_OBJID,			my_objid,
		"gsn_id",				OMSC_PR_NUMBER,			(double) gsn_id,
		OPC_NIL);
	
	/* If this is a GGSN node, then register the ToS-QoS	*/
	/* map and GTP parameters.								*/
	if (gsn_node_type == UmtsC_Gtp_Ggsn)
		{
		/* Register the GGSN information.					*/
		oms_pr_attr_set (process_record_handle,
			"gtp_params",			OMSC_PR_POINTER,		gtp_params,
			"active_tunnels",		OMSC_PR_POINTER,		&pdp_context_active,
			"max_tunnels",			OMSC_PR_NUMBER,			(double) gtp_params->max_pdp_context,
			"process handle",   	OMSC_PR_PROHANDLE,		my_process_handle,			
			OPC_NIL);
		}

	FOUT;
	}

#if 0

void umts_gtp_incomming_statistics_update (double gtp_tunnel_delay, OpT_Packet_Size pk_size)
	{
	/** This function update the global and local 	**/
	/** statistics values.							**/
	FIN (umts_gtp_incomming_statistics_update (double gtp_tunnel_delay, OpT_Packet_Size pk_size));
	
	/* Write the global statistics.					*/
	op_stat_write (gtp_delay_stathdl, 				gtp_tunnel_delay);
	op_stat_write (gtp_throughput_bytes_stathdl, 	(double) pk_size);
	op_stat_write (gtp_throughput_bytes_stathdl, 	0);	
	op_stat_write (gtp_throughput_pks_stathdl, 		1);
	op_stat_write (gtp_throughput_pks_stathdl, 		0);
	
	/* Write the global statistics.					*/
	op_stat_write (gtp_tunnel_delay_stathdl, 		gtp_tunnel_delay);
	op_stat_write (gtp_traffic_rcvd_bytes_stathdl, 	(double) pk_size);
	op_stat_write (gtp_traffic_rcvd_bytes_stathdl, 	0);
	op_stat_write (gtp_traffic_rcvd_pks_stathdl, 	1);
	op_stat_write (gtp_traffic_rcvd_pks_stathdl, 	0);
	FOUT;
	}
	
void umts_gtp_outgoing_statistics_update (OpT_Packet_Size pk_size)
	{
	/** This function update the global and local 	*/
	/* statistics values.							*/
	FIN (umts_gtp_outgoing_statistics_update (OpT_Packet_Size pk_size));
	
	/* Write the global statistics.					*/
	op_stat_write (gtp_load_bytes_stathdl, 			(double) pk_size);
	op_stat_write (gtp_load_bytes_stathdl, 			0);	
	op_stat_write (gtp_load_pks_stathdl, 			1);
	op_stat_write (gtp_load_pks_stathdl, 			0);

	/* Write outgoing tunnel statistics.			*/
	op_stat_write (gtp_traffic_sent_bytes_stathdl, 	(double) pk_size);
	op_stat_write (gtp_traffic_sent_bytes_stathdl,	0);
	op_stat_write (gtp_traffic_sent_pks_stathdl, 	1);
	op_stat_write (gtp_traffic_sent_pks_stathdl, 	0);

	FOUT;
	}
#endif

static void
umts_gtp_udp_initial_setup (void)
	{
	List				proc_record_handle_list;
	OmsT_Pr_Handle		udp_proc_record_handle;
	int					record_handle_list_size;
	int					status_ind1, status_ind2;			
	char				error_string [128];
	
	/** This function discovers and store the input and output	**/
	/** stream indexes that connects the GTP module with the 	**/
	/** UDP  module. Used as part of the initialization process.**/
	FIN (umts_gtp_udp_initial_setup (void));
	
	/* Find the stream index connect this module to lower layer	*/
	/* module - which is udp. Obtain the process registry for  	*/
	/* the udp process model in this node						*/
	op_prg_list_init (&proc_record_handle_list);
	oms_pr_process_discover (OPC_OBJID_INVALID, &proc_record_handle_list,
		"node objid",	OMSC_PR_OBJID,		node_objid,
		"protocol",		OMSC_PR_STRING,		"udp",
		OPC_NIL);

	/* An error should be created if there are zero or more 	*/
	/* than	 one UDP process connected to the rip module.		*/
	record_handle_list_size = op_prg_list_size (&proc_record_handle_list);
	if (record_handle_list_size != 1)
		{
		/* Generate a simulation log message first and end 		*/
		/* simulation.											*/
		op_sim_end ("Error: either zero or several udp processes connected to GTP.", "Simulation will stop.", "", "");
		}
	else
		{
		/* Get the process record handle for the udp process	*/
		/* model.												*/
		udp_proc_record_handle = (OmsT_Pr_Handle) op_prg_list_access (&proc_record_handle_list, OPC_LISTPOS_HEAD);

		/* Obtain the object id of the udp module.				*/
		oms_pr_attr_get (udp_proc_record_handle, "module objid", OMSC_PR_OBJID, &udp_objid);
	
		/* Determine the input and output stream indexes.		*/
		oms_tan_neighbor_streams_find (my_objid, udp_objid, &udp_input_strm, &udp_output_strm);
		}

	/* Empty the list contents.									*/
	while (op_prg_list_size (&proc_record_handle_list) > 0)
		op_prg_list_remove (&proc_record_handle_list, OPC_LISTPOS_HEAD);

	/* Create a receive port for GTP-C.							*/ 
	status_ind1 = umts_gtp_create_udp_rcv_port (GTP_C_UDP_LOCAL_PORT);
	
	/* Create a receive port for GTP-U.							*/ 	
	status_ind2 = umts_gtp_create_udp_rcv_port (GTP_U_UDP_LOCAL_PORT);	
	
	/* Check if both ports were set up succesfully.				*/
	if (status_ind1 != UDPC_IND_SUCCESS || status_ind2 != UDPC_IND_SUCCESS)
		{
		sprintf (error_string, "%d in response to CREATE_PORT command.", (status_ind1 != UDPC_IND_SUCCESS) ? status_ind1 : status_ind2); 
		op_sim_end ("Error: process model umts_gtp received error while creating UDP ports.", error_string, "", "");		
		}	
	FOUT;
	}

static int
umts_gtp_create_udp_rcv_port (int port_num)
	{
	int			ind;

	/** Register GTP's receive port with the UDP process.		**/
	FIN (umts_gtp_create_udp_rcv_port (int port_num));

	/* Ltrace message for ODB.									*/
	if (ltrace_active)
		op_prg_odb_print_major ("Issuing CREATE_PORT command...", OPC_NIL);

	/* Issue the CREATE_PORT command. Create the corresponding 	*/
	/* ici.														*/
	command_ici_ptr = op_ici_create ("udp_command_v3");
	
	/* Set the ici fields.										*/
	op_ici_attr_set (command_ici_ptr, "local_port", port_num);
	
	/* Install the ici.											*/
	op_ici_install (command_ici_ptr);
	
	/* Send a remote interrupt to the udp module.				*/
	op_intrpt_force_remote (UDPC_COMMAND_CREATE_PORT, udp_objid);

	/* Get the status indication from the ici.					*/
	op_ici_attr_get (command_ici_ptr, "status", &ind); 
	
	/* Un-installing the ICI to avoid that it gets associated	*/
	/* with any other "unaware" interrupt.						*/ 
	op_ici_install (OPC_NIL);
	
	FRET (ind);
	}

static void
umts_gtp_outgoing_uplink_stats_update (double pk_size, IpT_Address rem_addr)	
	{
	int	cnid_index;
	
	/** This function writes the uplink outgoing traffic 		**/
	/** statistics for GTP module.								**/
	FIN (umts_gtp_outgoing_uplink_stats_update (Packet* pkptr));
	
	if (gsn_node_type == UmtsC_Gtp_Rnc)
		{

		/* Obtain the core network index. 						*/
		cnid_index = umts_gtp_cn_index_from_ip_get (rem_addr);
	
		/* Write out the statistics regarding the packet being	*/
		/* sent.												*/
		op_stat_write (local_uplink_bits_out_per_sgsn_stathdl [cnid_index],     pk_size);
		op_stat_write (local_uplink_packets_out_per_sgsn_stathdl [cnid_index],  1.0);

		/* Record extra data-points to enable proper			*/
		/* computation of the "sum/time" based stats.			*/
		op_stat_write (local_uplink_bits_out_per_sgsn_stathdl [cnid_index],     0.0);
		op_stat_write (local_uplink_packets_out_per_sgsn_stathdl [cnid_index],  0.0);
		}

	/* Write out the statistics regarding the packet being		*/
	/* sent.													*/
	op_stat_write (local_uplink_bits_out_stathdl,     pk_size);
	op_stat_write (local_uplink_packets_out_stathdl,  1.0);

	/* Record extra data-points to enable proper				*/
	/* computation of the "sum/time" based stats.				*/
	op_stat_write (local_uplink_bits_out_stathdl,     0.0);
	op_stat_write (local_uplink_packets_out_stathdl,  0.0);

	/* Write out the statistics regarding the packet being sent.*/
	op_stat_write (global_uplink_bits_out_stathdl,    pk_size);
	op_stat_write (global_uplink_packets_out_stathdl, 1.0);

	/* Record extra data-points to enable proper computation of	*/
	/* the "sum/time" based stats.								*/
	op_stat_write (global_uplink_bits_out_stathdl,    0.0);
	op_stat_write (global_uplink_packets_out_stathdl, 0.0);
	
	FOUT;
	}

static void
umts_gtp_outgoing_downlink_stats_update (double pk_size)	
	{

	/** This function writes the downlink outgoing traffic		**/
	/** statistics for GTP module.								**/
	FIN (umts_gtp_outgoing_downlink_stats_update (Packet* pkptr));

	/* Write out the statistics regarding the packet being		*/
	/* sent.													*/
	op_stat_write (local_downlink_bits_out_stathdl,     pk_size);
	op_stat_write (local_downlink_packets_out_stathdl,  1.0);
	
	/* Record extra data-points to enable proper				*/
	/* computation of the "sum/time" based stats.				*/
	op_stat_write (local_downlink_bits_out_stathdl,     0.0);
	op_stat_write (local_downlink_packets_out_stathdl,  0.0);

	/* Write out the statistics regarding the packet being sent.*/
	op_stat_write (global_downlink_bits_out_stathdl,    pk_size);
	op_stat_write (global_downlink_packets_out_stathdl, 1.0);

	/* Record extra data-points to enable proper computation of	*/
	/* the "sum/time" based stats.								*/
	op_stat_write (global_downlink_bits_out_stathdl,    0.0);
	op_stat_write (global_downlink_packets_out_stathdl, 0.0);
	
	FOUT;
	}

static void
umts_gtp_incomming_uplink_stats_update (double pk_size, double initial_time)	
	{
	double	tunnel_delay;
	
	/** This function writes the uplink incomming traffic 		**/
	/** statistics for	GTP module.								**/
	FIN (umts_gtp_incomming_uplink_stats_update (Packet* pkptr));

	/* LOCAL STATISTICS.										*/
	/* Write out the statistics regarding the packet being		*/
	/* received.												*/
	op_stat_write (local_uplink_bits_in_stathdl,     pk_size);
	op_stat_write (local_uplink_packets_in_stathdl,  1.0);

	if (initial_time >= 0)	
		{
		/* Compute the tunnel delay.							*/
		tunnel_delay = op_sim_time () - initial_time;

		/* Write the tunnel delay statistics.					*/
		op_stat_write (local_uplink_delay_stathdl,  tunnel_delay);
		op_stat_write (global_uplink_delay_stathdl, tunnel_delay);
		}
	
	/* Record extra data-points to enable proper				*/
	/* computation of the "sum/time" based stats.				*/
	op_stat_write (local_uplink_bits_in_stathdl,     0.0);
	op_stat_write (local_uplink_packets_in_stathdl,  0.0);

	/* Write out the statistics regarding the received packet.	*/
	op_stat_write (global_uplink_bits_in_stathdl,    pk_size);
	op_stat_write (global_uplink_packets_in_stathdl, 1.0);
	op_stat_write (global_uplink_packets_in_stathdl, 1.0);
	
	/* Record extra data-points to enable proper computation of	*/
	/* the "sum/time" based stats.								*/
	op_stat_write (global_uplink_bits_in_stathdl,    0.0);
	op_stat_write (global_uplink_packets_in_stathdl, 0.0);
	
	FOUT;
	}

static void
umts_gtp_incomming_downlink_stats_update (double pk_size, double initial_time, IpT_Address rem_addr)
	{
	double	tunnel_delay;
	int		cnid_index;

	/** This function writes the downlink incomming traffic		**/
	/** statistics for GTP module.								**/
	FIN (umts_gtp_incomming_downlink_stats_update (Packet* pkptr));
	
	/* LOCAL STATISTICS.										*/
	if (gsn_node_type == UmtsC_Gtp_Rnc)
		{
		/* Obtain the core network index. 						*/
		cnid_index = umts_gtp_cn_index_from_ip_get (rem_addr);
	
		/* Write out the statistics regarding the received		*/
		/* packet.												*/
		op_stat_write (local_downlink_bits_in_per_sgsn_stathdl [cnid_index],     pk_size);
		op_stat_write (local_downlink_packets_in_per_sgsn_stathdl [cnid_index],  1.0);

		if (initial_time >= 0)	
			{
			/* Compute the tunnel delay.						*/
			tunnel_delay = op_sim_time () - initial_time;

			/* Write the tunnel delay statistics.				*/
			op_stat_write (local_downlink_delay_per_sgsn_stathdl [cnid_index],  	tunnel_delay);
			}
	
		/* Record extra data-points to enable proper 			*/
		/* computation of the "sum/time" based stats.			*/
		op_stat_write (local_downlink_bits_in_per_sgsn_stathdl [cnid_index],     0.0);
		op_stat_write (local_downlink_packets_in_per_sgsn_stathdl [cnid_index],  0.0);
		op_stat_write (local_downlink_delay_per_sgsn_stathdl [cnid_index],  	   0.0);
		}
	
	/* Write out the statistics regarding the received			*/
	/* packet.													*/
	op_stat_write (local_downlink_bits_in_stathdl,     pk_size);
	op_stat_write (local_downlink_packets_in_stathdl,  1.0);

	if (initial_time >= 0)	
		{
		/* Compute the tunnel delay.							*/
		tunnel_delay = op_sim_time () - initial_time;

		/* Write the tunnel delay statistics.					*/
		op_stat_write (local_downlink_delay_stathdl,  	tunnel_delay);
		op_stat_write (global_downlink_delay_stathdl,   tunnel_delay);
		}
	
	/* Record extra data-points to enable proper 				*/
	/* computation of the "sum/time" based stats.				*/
	op_stat_write (local_downlink_bits_in_stathdl,     0.0);
	op_stat_write (local_downlink_packets_in_stathdl,  0.0);
	op_stat_write (local_downlink_delay_stathdl,  	   0.0);
	
	/* Write out the statistics regarding the packet being sent.*/
	op_stat_write (global_downlink_bits_in_stathdl,    pk_size);
	op_stat_write (global_downlink_packets_in_stathdl, 1.0);

	/* Record extra data-points to enable proper computation of	*/
	/* the "sum/time" based stats.								*/
	op_stat_write (global_downlink_bits_in_stathdl,    0.0);
	op_stat_write (global_downlink_packets_in_stathdl, 0.0);
	op_stat_write (global_downlink_delay_stathdl,      0.0);
	
	FOUT;
	}

static int
umts_gtp_udp_pk_send (Packet *data_pkptr, int loc_port, int rem_port, 
	IpT_Address src_addr, IpT_Address rem_addr, int comm_dir)
	{
	int			ind;
	double 		pk_size;

	/** Issue a SEND command to UDP layer. 							**/
	FIN (umts_gtp_udp_pk_send (Packet *data_pkptr, int loc_port, int rem_port, 
	IpT_Address src_addr, IpT_Address rem_addr));

	/* Get the packet size.											*/
	pk_size = (double) op_pk_total_size_get (data_pkptr);
	
	/* Write the traffic statistics based on the tunnel direction.	*/
	if (comm_dir == UmtsC_Uplink)
		{
		/* Update uplink traffic statistics.						*/
		umts_gtp_outgoing_uplink_stats_update (pk_size, rem_addr);			
		}
	else
		{
		/* Update downlink traffic statistics.						*/		
		umts_gtp_outgoing_downlink_stats_update (pk_size);	
		}
	
	/* Set the UDP command infomration into the ici.				*/
	op_ici_attr_set (command_ici_ptr, "local_port"	, loc_port);
	op_ici_attr_set (command_ici_ptr, "rem_port"	, rem_port);
	op_ici_attr_set (command_ici_ptr, "rem_addr"	, rem_addr);
	op_ici_attr_set (command_ici_ptr, "src_addr"	, src_addr);
	op_ici_attr_set (command_ici_ptr, "strm_index", UDPC_STRM_INDEX_UNSPEC);
	
	op_ici_install (command_ici_ptr);

	/* Send the packet to UDP.										*/	
	op_pk_send_forced (data_pkptr, udp_output_strm);

	/* Get the status indication from the ici.						*/
	op_ici_attr_get (command_ici_ptr, "status", &ind); 

	/* Un-installing the ICI to avoid that it gets associated	*/
	/* with any other "unaware" interrupt.						*/ 
	op_ici_install (OPC_NIL);
	
	FRET (ind);
	}

static void 
umts_gtp_gsn_to_gsn_tunnel_setup (void)
	{
	int							i;
	List*						discovered_proc_record_lptr = OPC_NIL;
	OmsT_Pr_Handle				process_record_hdl;
	double						gsn_address;
	int 						gsn_type;
	int 						list_size;
	int							comm_dir;
	char						msg1[128], msg2[128];

	/** This function discovers the correponding GSN complement		**/
	/** nodes to the current GSN node. For SGSN nodes it will 		**/
	/** discover the corresponding GGSNs and viceversa. Signaling 	**/
	/** GTP tunnels will be established between GGSN-SGSN pairs 	**/
	/** that belongs to the same core network. Also for SGSN nodes	**/
	/** a list of available GGSNs will be created.					**/
	FIN (umts_gtp_gsn_to_gsn_tunnel_setup (void));
	
	/* Copy the appropriate GSN type. Look for the complement GSN 	*/
	/* node.														*/
	if (gsn_node_type == UmtsC_Gtp_Sgsn)
		{
		/* This is a SGSN node, then need to discover the GGSN		*/
		/* node.													*/
		gsn_type = UmtsC_Gtp_Ggsn;
		comm_dir = UmtsC_Uplink;
		}
	else 
		{
		/* This is a GGSN node, then need to discover the SGSN		*/
		/* node.													*/
		gsn_type = UmtsC_Gtp_Sgsn;
		comm_dir = UmtsC_Downlink;
		}

	/* Debug infomrmation.											*/
	if (ltrace_active)
		{
		sprintf (msg1, "%s: Setting signaling tunnels with neighbor nodes (Gn Interface)." , gtp_header_str);
		op_prg_odb_print_major (msg1, OPC_NIL);
		}

	/* Discovered the process model who registered itself with 		*/
	/* "umts_protocol = gtp".										*/
	discovered_proc_record_lptr = op_prg_list_create ();
	oms_pr_process_discover (OPC_OBJID_INVALID, discovered_proc_record_lptr,
		"protocol",			OMSC_PR_STRING,		"gtp",
		"gtp_node_type",	OMSC_PR_NUMBER,		(double) gsn_type,
		"gsn_id",			OMSC_PR_NUMBER,		(double) gsn_id,		
		OPC_NIL);
	
	/* Get the number  of GSN nodes that belongs to the same core 	*/
	/* network. This list only contain the corresponding pair nodes	*/
	/* (i.e. if this a SGSN node then the list contains the 		*/
	/* available GGSNs, and viceversa).								*/
	list_size = op_prg_list_size (discovered_proc_record_lptr);

	if (list_size < 1)
		{
		/* No corresponding GTP modules has been found. There is a	*/
		/* wrong configuration on the UMTS core network. Either		*/			
		/* GSN IDs are not well configured or some GSN node is not	*/
		/* present in the network. Stop the simulation and create	*/
		/* a log message.											*/
		umts_support_gtp_wrong_core_config_log_write (log_handle, gsn_node_type, gsn_id);
		umts_gtp_sim_end ("Wrong Core Netwrok Configuration.", 
			"Simulation will stop, please see simulation log for details.", OPC_NIL);
		}

	if (gsn_node_type == UmtsC_Gtp_Sgsn && list_size > 1)
		{
		/* Two or more GGSN nodes connected to the same SGSN is not	*/
		/* currently supported. Write a log message and stop the 	*/
		/* simulation.												*/
		umts_support_gtp_sgsn_to_many_ggsn_nodes_log_write (log_handle);
		umts_gtp_sim_end ("Wrong Core Netwrok Configuration.", 
			"Simulation will stop, please see simulation log for details.", OPC_NIL);
		}
		
	/* If this is a SGSN node then allocate memory to store a list 	*/
	/* of available GGSN nodes.										*/
	if (gsn_node_type == UmtsC_Gtp_Sgsn)
		apn_ggsn_array = (IpT_Address *) op_prg_mem_alloc (list_size * sizeof (IpT_Address));

	for (i = 0; i < list_size; i++)
		{
		/* Retrieve the process record.								*/
		process_record_hdl = (OmsT_Pr_Handle) op_prg_list_access (discovered_proc_record_lptr, i);
		
		/* Establishing signaling tunnel. Obtain the advertised gsn	*/
		/* address.													*/
		oms_pr_attr_get (process_record_hdl, "gsn_address", OMSC_PR_NUMBER, &gsn_address);

		if (gsn_node_type == UmtsC_Gtp_Sgsn && i == 0)
			{
			/* Create the GTP tunnels buffer pool.					*/
			umts_gtp_buffer_pool_create (gtp_params, &tx_buffer_pool, &rx_buffer_pool);
			}

		if (ltrace_active)
			{
			ip_address_print (msg2, (IpT_Address) gsn_address);
			sprintf (msg1, "%d - Node(%s), IP Address(%s) Dir(%d)." , i, gsn_type == UmtsC_Gtp_Sgsn ? "SGSN" : "GGSN", msg2, comm_dir);
	
			op_prg_odb_print_minor (msg1, OPC_NIL);
			}
			
		/* Create a signaling tunnel in between these GSN nodes.	*/
		umts_gtp_gsn_tunnel_create ((IpT_Address) gsn_address, (IpT_Address) gsn_address, 0, OPC_NIL, OPC_TRUE, comm_dir);
		pdp_context_active--;
			
		/* If this is a SGSN node then a list of available GGSN 	*/
		/* nodes is needed.											*/
		if (gsn_node_type == UmtsC_Gtp_Sgsn)
			{
			/* Add an entry to the APN list.						*/
			apn_ggsn_array [i] = (IpT_Address) gsn_address;
			}
		}
	
	/* Deallocate no longer needed process registry information.	*/
	while (list_size > 0)
		{
		op_prg_list_remove (discovered_proc_record_lptr, OPC_LISTPOS_HEAD);
		--list_size;
		}
	/* Free the memory allocated by the temporary list.				*/
	op_prg_mem_free (discovered_proc_record_lptr);

	FOUT;
	}

static void 
umts_gtp_gsn_to_rnc_tunnel_setup (void)
	{
	int						i, j;
	List*					discovered_proc_record_lptr = OPC_NIL;
	List*					rnc_cn_list;
	List*					sgsn_sublist_lptr;
	OmsT_Pr_Handle			process_record_hdl;
	double					gsn_address;
	int 					gsn_type;
	int 					list_size;
	int						comm_dir;
	int*					rnc_cn_id;
	int*					sgsn_cn_id;
	Boolean					found_cn;
	double					rnc_id_dbl;
	char					msg1[128], msg2[128];

	/** This function discovers the correponding SGSN/RNC complement	**/
	/** nodes to the current RNC/SGSN node. For SGSN nodes it will 		**/
	/** discover the corresponding RNCs and viceversa. Signaling 		**/
	/** GTP tunnels will be established between SGSN-RNC pairs 			**/
	/** that belongs to the same Iu interface domain. Also for SGSN 	**/
	/** nodes a list of served RNCs will be created.					**/
	FIN (umts_gtp_gsn_to_rnc_tunnel_setup (void));
	
	/* Copy the appropriate node type. Look for the complement RNC/SGSN */
	/* node.															*/
	if (gsn_node_type == UmtsC_Gtp_Sgsn)
		{
		/* This is a SGSN node, then need to discover the RNC node.		*/

		gsn_type = UmtsC_Gtp_Rnc;
		comm_dir = UmtsC_Downlink;
		}
	else 
		{
		/* This is a RNC node, then need to discover the SGSN node.		*/
		gsn_type = UmtsC_Gtp_Sgsn;
		comm_dir = UmtsC_Uplink;
		}

	if (ltrace_active)
		{
		sprintf (msg1, "%s: Setting signaling tunnels with neighbor nodes (Iu Interface)." , gtp_header_str);
		op_prg_odb_print_major (msg1, OPC_NIL);
		}
	
	/* Discovered the process model who registered itself with 			*/
	/* "umts_protocol = gtp".											*/
	discovered_proc_record_lptr = op_prg_list_create ();
	if (gsn_node_type == UmtsC_Gtp_Sgsn)
		{
		/* The list of RNCs contains a list for its "iu_domain_id"		*/
		/* value.  Go through this list and keep only nodes with the	*/
		/* same core network.											*/
		oms_pr_process_discover (OPC_OBJID_INVALID, discovered_proc_record_lptr,
			"protocol",			OMSC_PR_STRING,		"gtp",
			"gtp_node_type",	OMSC_PR_NUMBER,		(double) gsn_type,
			OPC_NIL);
		
		/* This list will grow and shrink as records are removed.		*/
		i = op_prg_list_size (discovered_proc_record_lptr) - 1;
		while (i >= 0)
			{
			process_record_hdl = (OmsT_Pr_Handle) op_prg_list_access (discovered_proc_record_lptr, i);
			
			/* Reset CN indicator										*/
			found_cn = OPC_FALSE;
			
			/* Obtain RNC CN list.										*/
			oms_pr_attr_get (process_record_hdl, "iu_domain_id", OMSC_PR_POINTER, &rnc_cn_list, OPC_NIL);
			
			/* Loop through list of supported CNs on thsi RNC.			*/
			for (j = 0; j < op_prg_list_size (rnc_cn_list); j++)
				{
				/* Obtain iu_domain_id of the record.					*/
				rnc_cn_id = (int*) op_prg_list_access (rnc_cn_list, j);
				
				/* Compare CN ID.										*/
				if (*rnc_cn_id == iu_domain_id)
					{
					found_cn = OPC_TRUE;
					break;
					}
				}
			
			/* If the core network was not found, remove record.		*/
			if (found_cn == OPC_FALSE)
				{
				op_prg_list_remove (discovered_proc_record_lptr, i);
				}
			--i;
			}
		}
	else
		{
		/* Discover SGSN GTP process, where the iu_domain_id is still	*/
		/* a single value, not a list like in an RNC GTP.				*/
		for (i = 0; i < op_prg_list_size (rnc_iu_domain_id_list); i++)
			{
			/* Obtain a CN ID.											*/
			sgsn_cn_id = (int*) op_prg_list_access (rnc_iu_domain_id_list, i);
			
			/* Initialize new SGSN sublist.								*/
			sgsn_sublist_lptr = op_prg_list_create ();
			
			/* Find SGSN processes related to this CN (should be one).	*/
			oms_pr_process_discover (OPC_OBJID_INVALID, sgsn_sublist_lptr,
				"protocol",			OMSC_PR_STRING,		"gtp",
				"gtp_node_type",	OMSC_PR_NUMBER,		(double) gsn_type,
				"iu_domain_id",		OMSC_PR_NUMBER,		(double) *sgsn_cn_id,		
				OPC_NIL);
			
			/* Add to aggregate list of supported SGSNs.				*/
			for (j = op_prg_list_size (sgsn_sublist_lptr) - 1; j >= 0; j--)
				{
				/* Obtain the SGSN process record.						*/
				process_record_hdl = (OmsT_Pr_Handle) op_prg_list_remove (sgsn_sublist_lptr, j);
				
				/* Append record to the end of the list.				*/
				op_prg_list_insert (discovered_proc_record_lptr, process_record_hdl, OPC_LISTPOS_TAIL);
				}
			
			/* free memory of the SGSN sublist.							*/
			op_prg_mem_free (sgsn_sublist_lptr);
			}
		}
	
	/* Get the number  of RNC/SGSN nodes that belongs to the same Iu 	*/
	/* network. This list only contain the corresponding pair nodes		*/
	/* (i.e. if this a SGSN node then the list contains the available 	*/
	/* RNCs, and viceversa).											*/
	list_size = op_prg_list_size (discovered_proc_record_lptr);

	if (list_size < 1)
		{
		/* No corresponding GTP modules has been found. There is a 		*/
		/* wrong configuration on the UMTS core network. Either SGSN IDs*/
		/* are not well configured or a node is not	present in the 		*/
		/* network. Stop the simulation.								*/
		umts_gtp_sim_end ("Wrong Core Netwrok Configuration.", 
			"Simulation will stop.", "No corresponding GTP module was found in a RNC or SGSN nodes.");
		}

	/* If this is a SGSN node then allocate memory to store a list	 	*/
	/* of served RNC nodes.												*/
	if (gsn_node_type == UmtsC_Gtp_Sgsn)
		served_rnc_list = (int *) op_prg_mem_alloc (list_size * sizeof (int));
	else
		{
		/* Initialize the Tx/Rx buffer pools for RNC.					*/
		rnc_tx_buffer_pool = (OmsT_Buffer_Pool_Handle*) op_prg_mem_alloc (sizeof (OmsT_Buffer_Pool_Handle)*list_size);
		rnc_rx_buffer_pool = (OmsT_Buffer_Pool_Handle*) op_prg_mem_alloc (sizeof (OmsT_Buffer_Pool_Handle)*list_size);
		}

	for (i = 0; i < list_size; i++)
		{
		/* Retrieve the process record.									*/
		process_record_hdl = (OmsT_Pr_Handle) op_prg_list_access (discovered_proc_record_lptr, i);
		
		/* Establishing signaling tunnel. Obtain the advertised 		*/
		/* SGSN/RNC IP address.											*/
		oms_pr_attr_get (process_record_hdl, "gsn_address", OMSC_PR_NUMBER, &gsn_address);
		
		/* Check if this is a RNC node.									*/
		if (gsn_node_type == UmtsC_Gtp_Rnc)
			{
			/* Create the GTP tunnels buffer pool.						*/
			umts_gtp_buffer_pool_create (rnc_gtp_params [i], &(rnc_tx_buffer_pool [i]), &(rnc_rx_buffer_pool [i]));

			/* Build the hash key.										*/
			if (i == 0)
				{
				serving_sgsn_teid_str = (char *) op_prg_mem_alloc (UMTSC_TEID_STR_SIZE * sizeof (char));
				umts_gtp_tunnel_key_get ((IpT_Address) gsn_address, 0, comm_dir, serving_sgsn_teid_str);
				serving_sgsn_ip_addr = gsn_address;
				}
			}
			
		if (ltrace_active)
			{
			ip_address_print (msg2, (IpT_Address) gsn_address);
			sprintf (msg1, "%d - Node(%s), IP Address(%s) Dir(%d)." , i, gsn_type == UmtsC_Gtp_Sgsn ? "SGSN" : "RNC", msg2, comm_dir);	
			op_prg_odb_print_minor (msg1, OPC_NIL);
			}
		
		/* Create a signaling tunnel in between these nodes.			*/
		umts_gtp_gsn_tunnel_create ((IpT_Address) gsn_address, (IpT_Address) gsn_address, 0, OPC_NIL, OPC_TRUE, comm_dir);
			
		/* If this is a SGSN node then a list of available GGSN nodes 	*/
		/* is needed. 													*/
		if (gsn_node_type == UmtsC_Gtp_Sgsn)
			{
			/* Obtain the RNC id from the GTP pier at rnc. This will be	*/
			/* needed for future develpment of inter-RNC HO.			*/
			oms_pr_attr_get (process_record_hdl, "rnc_id", OMSC_PR_NUMBER, &rnc_id_dbl);					

			/* Add an entry to the APN list.							*/
			served_rnc_list [i] = (int) rnc_id_dbl;
			}
		}
	
	/* Deallocate no longer needed process registry information.		*/
	while (list_size > 0)
		{
		op_prg_list_remove (discovered_proc_record_lptr, OPC_LISTPOS_HEAD);
		--list_size;
		}
	/* Free the memory allocated by the temporary list.					*/
	op_prg_mem_free (discovered_proc_record_lptr);

	FOUT;
	}

static void 
umts_gtp_params_discovery (void)
	{
	List*						discovered_proc_record_lptr = OPC_NIL;
	OmsT_Pr_Handle				process_record_hdl;
	int 						list_size;
	int							i;
	int*						rnc_domain_id;
	double						dbl_sgsn_ip;
	Objid						sgsn_node_objid;
	char						msg1 [128];
	double						gsn_id_dbl;
	char						stat_annot_str [128];
	char						sgsn_name [64];
	char						debug_str [1024];
	char						sgsn_ip_addr_str [32];

	/** This function discovers the correponding GSN complement		**/
	/** nodes to the current GSN node. For SGSN nodes it will 		**/
	/** discover the corresponding GGSNs and viceversa. Signaling 	**/
	/** GTP tunnels will be established between GGSN-SGSN pairs 	**/
	/** that belongs to the same core network. Also for SGSN nodes	**/
	/** a list of available GGSNs will be created.					**/
	FIN (umts_gtp_params_discovery (void));
	
	/* Copy the appropriate GSN type. Look for the complement GSN 	*/
	/* node.														*/
	if (gsn_node_type == UmtsC_Gtp_Rnc)
		{
		/* Initialize the PER SGSN statistics for the RNC.			*/
		local_uplink_bits_out_per_sgsn_stathdl		= (Stathandle*) op_prg_mem_alloc (sizeof (Stathandle)*rnc_num_supported_cns);
		local_uplink_packets_out_per_sgsn_stathdl	= (Stathandle*) op_prg_mem_alloc (sizeof (Stathandle)*rnc_num_supported_cns);
		local_downlink_bits_in_per_sgsn_stathdl		= (Stathandle*) op_prg_mem_alloc (sizeof (Stathandle)*rnc_num_supported_cns);
		local_downlink_packets_in_per_sgsn_stathdl	= (Stathandle*) op_prg_mem_alloc (sizeof (Stathandle)*rnc_num_supported_cns);
		local_downlink_delay_per_sgsn_stathdl		= (Stathandle*) op_prg_mem_alloc (sizeof (Stathandle)*rnc_num_supported_cns);
		
		/* Print out debug information regarding the SGSNs.			*/
		if (ltrace_active)
			sprintf (debug_str, "\nRNC GTP supports the following SGSNs:\n");
		
		/* For RNC nodes first is needed to discover the serving 	*/
		/* SGSN and obtain from it the serving GGSN id. Discover	*/
		/* the process model who registered itself with				*/
		/* "umts_protocol = gtp".									*/
		for (i = 0; i < rnc_num_supported_cns; i++)
			{
			/* Obtain a CN ID of this RNC list.						*/
			rnc_domain_id = (int*) op_prg_list_access (rnc_iu_domain_id_list, i);
			
			discovered_proc_record_lptr = op_prg_list_create ();
			oms_pr_process_discover (OPC_OBJID_INVALID, discovered_proc_record_lptr,
				"protocol",			OMSC_PR_STRING,		"gtp",
				"gtp_node_type",	OMSC_PR_NUMBER,		(double) UmtsC_Gtp_Sgsn,
				"iu_domain_id",		OMSC_PR_NUMBER,		(double) *rnc_domain_id,		
				OPC_NIL);
		
			/* Get the number  of GSN nodes that belongs to the 	*/
			/* same core network. This list only contain the 		*/
			/* corresponding pair nodes (i.e. if this a SGSN node 	*/
			/* then the list contains the available GGSNs, and 		*/
			/* viceversa).											*/
			list_size = op_prg_list_size (discovered_proc_record_lptr);
		
			/* Retrieve the process record.							*/
			process_record_hdl = (OmsT_Pr_Handle) op_prg_list_access (discovered_proc_record_lptr, 0);

			/* Establishing signaling tunnel. Obtain the advertised	*/
			/* gsn address.											*/
			oms_pr_attr_get (process_record_hdl, "gsn_id", OMSC_PR_NUMBER, &gsn_id_dbl);
			
			/* Obtain the object ID of the SGSN.					*/
			oms_pr_attr_get (process_record_hdl, "node objid", OMSC_PR_OBJID, &sgsn_node_objid);
			
			/* Obtain the gsn address, the node IP address.			*/
			oms_pr_attr_get (process_record_hdl, "gsn_address", OMSC_PR_NUMBER, &dbl_sgsn_ip);
			rnc_sgsn_ip_array [i] = (IpT_Address) dbl_sgsn_ip;
				
			/* Obtain the name of the SGSN.							*/
			op_ima_obj_attr_get_str (sgsn_node_objid, "name", 64, sgsn_name);

			/* Deallocate no longer needed process registry 		*/
			/* information.											*/
			while (list_size > 0)
				{
				op_prg_list_remove (discovered_proc_record_lptr, OPC_LISTPOS_HEAD);
				--list_size;
				}
			/* Free the memory allocated by the temporary list.		*/
			op_prg_mem_free (discovered_proc_record_lptr);
			
			/* Debug trace message.									*/
			if (ltrace_active)
				{
				sprintf (msg1, "Discover GTP parameters from serving GGSN node (GGSN id = %d)." , (int) gsn_id_dbl);
				op_prg_odb_print_major (msg1, OPC_NIL);
				}

			/* Discovered the process model who registered itself	*/
			/* with "umts_protocol = gtp".							*/
			discovered_proc_record_lptr = op_prg_list_create ();
			oms_pr_process_discover (OPC_OBJID_INVALID, discovered_proc_record_lptr,
				"protocol",			OMSC_PR_STRING,		"gtp",
				"gtp_node_type",	OMSC_PR_NUMBER,		(double) UmtsC_Gtp_Ggsn,
				"gsn_id",			OMSC_PR_NUMBER,		(double) gsn_id_dbl,		
				OPC_NIL);
	
			/* Get the number  of GSN nodes that belongs to the		*/
			/* same core network. This list only contain the		*/
			/* corresponding pair nodes (i.e. if this a SGSN node	*/
			/* then the list contains the available GGSNs, and		*/
			/* viceversa).											*/
			list_size = op_prg_list_size (discovered_proc_record_lptr);

			if (list_size < 1)
				{
				/* No corresponding GTP modules has been found. 	*/
				/* There is a wrong configuration on the UMTS core	*/
				/* network. Either GSN IDs are not well configured	*/
				/* or some GSN node is not present in the network.	*/
				/* Stop the simulation and create a log message.	*/
				umts_support_gtp_wrong_core_config_log_write (log_handle, gsn_node_type, gsn_id);
				umts_gtp_sim_end ("Wrong Core Netwrok Configuration.", 
					"Simulation will stop, please see simulation log for details.", OPC_NIL);
				}

			if (list_size > 1)
				{
				/* Two or more GGSN nodes connected to the same SGSN is	*/
				/* not currently supported. Write a log message and	*/
				/* stop the simulation.								*/
				umts_gtp_sim_end ("Wrong Core Netwrok Configuration found while GTP parameters are being discovery.", 
					"Simulation will stop.", OPC_NIL);
				}
		
			/* Retrieve the process record.							*/
			process_record_hdl = (OmsT_Pr_Handle) op_prg_list_access (discovered_proc_record_lptr, 0);
			
			/* Get the GTP parameters from the associated GGSN.		*/
			oms_pr_attr_get (process_record_hdl, "gtp_params", OMSC_PR_POINTER, &(rnc_gtp_params [i]));
			
			/* Store the index of the CNID in the list to list.		*/
			rnc_cnid_index [i] = *rnc_domain_id;

			/* Register and annotate the PER SGSN statistics.		*/
			local_uplink_bits_out_per_sgsn_stathdl 		[i]	= op_stat_reg ("UMTS GTP (PER SGSN).Uplink Traffic Sent (bits/sec)", 			i, OPC_STAT_LOCAL);
			local_uplink_packets_out_per_sgsn_stathdl 	[i]	= op_stat_reg ("UMTS GTP (PER SGSN).Uplink Traffic Sent (packets/sec)", 		i, OPC_STAT_LOCAL);
			local_downlink_bits_in_per_sgsn_stathdl		[i]	= op_stat_reg ("UMTS GTP (PER SGSN).Downlink Traffic Received (bits/sec)", 		i, OPC_STAT_LOCAL);
			local_downlink_packets_in_per_sgsn_stathdl	[i]	= op_stat_reg ("UMTS GTP (PER SGSN).Downlink Traffic Received (packets/sec)", 	i, OPC_STAT_LOCAL);
			local_downlink_delay_per_sgsn_stathdl 		[i]	= op_stat_reg ("UMTS GTP (PER SGSN).Downlink Tunnel Delay (sec)",				i, OPC_STAT_LOCAL);
			sprintf (stat_annot_str, "%s, SGSN ID: %d", sgsn_name, *rnc_domain_id);
			op_stat_annotate (local_uplink_bits_out_per_sgsn_stathdl 		[i], stat_annot_str);
			op_stat_annotate (local_uplink_packets_out_per_sgsn_stathdl 	[i], stat_annot_str);
			op_stat_annotate (local_downlink_bits_in_per_sgsn_stathdl		[i], stat_annot_str);
			op_stat_annotate (local_downlink_packets_in_per_sgsn_stathdl	[i], stat_annot_str);
			op_stat_annotate (local_downlink_delay_per_sgsn_stathdl 		[i], stat_annot_str);

			/* Print out SGSN information if debugger active.		*/
			if (ltrace_active)
				{
				ip_address_print (sgsn_ip_addr_str, rnc_sgsn_ip_array [i]);
				sprintf (msg1, "   SGSN(%s), IP Addr(%s), CN ID(%i), CN ID Index(%i)\n", sgsn_name, sgsn_ip_addr_str, *rnc_domain_id, i);
				strcat (debug_str, msg1);
				}
			
			/* Deallocate no longer needed process registry 		*/
			/* information.											*/
			while (list_size > 0)
				{
				op_prg_list_remove (discovered_proc_record_lptr, OPC_LISTPOS_HEAD);
				--list_size;
				}
			/* Free the memory allocated by the temporary list.		*/
			op_prg_mem_free (discovered_proc_record_lptr);
			
			}
		
		/* Print out debug information regarding the SGSNs.			*/
		if (ltrace_active)
			op_prg_odb_print_major (debug_str, OPC_NIL);
		}
	/* For the SGSN, assign ToS/QoS values for CN.					*/
	else
		{
		/* Assign the gsn id value.									*/
		gsn_id_dbl = (double) gsn_id;
		
		/* Debug trace message.										*/
		if (ltrace_active)
			{
			sprintf (msg1, "Discover GTP parameters from serving GGSN node (GGSN id = %d)." , (int) gsn_id_dbl);
			op_prg_odb_print_major (msg1, OPC_NIL);
			}

		/* Discovered the process model who registered itself with 	*/
		/* "umts_protocol = gtp".									*/
		discovered_proc_record_lptr = op_prg_list_create ();
		oms_pr_process_discover (OPC_OBJID_INVALID, discovered_proc_record_lptr,
			"protocol",			OMSC_PR_STRING,		"gtp",
			"gtp_node_type",	OMSC_PR_NUMBER,		(double) UmtsC_Gtp_Ggsn,
			"gsn_id",			OMSC_PR_NUMBER,		(double) gsn_id_dbl,		
			OPC_NIL);
	
		/* Get the number  of GSN nodes that belongs to the same 	*/
		/* core network. This list only contain the corresponding	*/
		/* pair nodes (i.e. if this a SGSN node then the list 		*/
		/* contains the available GGSNs, and viceversa).			*/
		list_size = op_prg_list_size (discovered_proc_record_lptr);

		if (list_size < 1)
			{
			/* No corresponding GTP modules has been found. There	*/
			/* is a wrong configuration on the UMTS core network.	*/
			/* Either GSN IDs are not well configured or some GSN	*/
			/* node is not present in the network. Stop the 		*/
			/* simulation and create a log message.					*/
			umts_support_gtp_wrong_core_config_log_write (log_handle, gsn_node_type, gsn_id);
			umts_gtp_sim_end ("Wrong Core Netwrok Configuration.", 
				"Simulation will stop, please see simulation log for details.", OPC_NIL);
			}

		if (list_size > 1)
			{
			/* Two or more GGSN nodes connected to the same SGSN is	*/
			/* not currently supported. Write a log message and		*/
			/* stop the simulation.									*/
			umts_gtp_sim_end ("Wrong Core Netwrok Configuration found while GTP parameters are being discovery.", 
				"Simulation will stop.", OPC_NIL);
			}
		
		/* Retrieve the process record.								*/
		process_record_hdl = (OmsT_Pr_Handle) op_prg_list_access (discovered_proc_record_lptr, 0);
		
		/* Get the GTP parameters from the associated GGSN.			*/
		oms_pr_attr_get (process_record_hdl, "gtp_params", OMSC_PR_POINTER, &gtp_params);
		
		/* Deallocate no longer needed process registry 			*/
		/* information.												*/
		while (list_size > 0)
			{
			op_prg_list_remove (discovered_proc_record_lptr, OPC_LISTPOS_HEAD);
			--list_size;
			}
		/* Free the memory allocated by the temporary list.			*/
		op_prg_mem_free (discovered_proc_record_lptr);
		}

	FOUT;
	}

static int
umts_gtp_cn_index_from_ip_get (IpT_Address sgsn_ip_addr)
	{
	int		cnid_index = -1;
	int		i;
	
	/** Returns the CN ID Index from the IP of the SGSN.			**/
	FIN (umts_gtp_cn_index_from_ip_get (sgsn_ip_addr));
	
	for (i = 0; i < rnc_num_supported_cns; i++)
		{
		if (sgsn_ip_addr == rnc_sgsn_ip_array [i])
			{
			cnid_index = i;
			break;
			}
		}
	
	/* If returning a negative index, warn.							*/
	if (cnid_index == -1)
		op_sim_error (OPC_SIM_ERROR_RECOVER, "About to return a negative core network ID index from IP address.", "");
	
	FRET (cnid_index);
	}

static int
umts_gtp_cn_index_from_cnid_get (int cn_id)
	{
	int		cnid_index = -1;
	int		i;
	
	/** Returns the CN ID Index from the CN ID.						**/
	FIN (umts_gtp_cn_index_from_cnid_get (cn_id));
	
	for (i = 0; i < rnc_num_supported_cns; i++)
		{
		if (cn_id == rnc_cnid_index [i])
			{
			cnid_index = i;
			break;
			}
		}
	
	/* If returning a negative index, warn.							*/
	if (cnid_index == -1)
		op_sim_error (OPC_SIM_ERROR_RECOVER, "About to return a negative core network ID index from core network ID.", "");
	
	FRET (cnid_index);
	}

static void
umts_gtp_gsn_tunnel_create (IpT_Address dest_ip_addr, IpT_Address end_point_ip_addr, int qos_type, Packet* pkptr, Boolean status, int direction)
	{
	char 						key_str [UMTSC_TEID_STR_SIZE];
	UmtsT_Gtp_Tunnel_Record*	tunnel_ptr;
	int							cn_index;
	
	/** Create a GTP tunnel for the destination IP address. Store	**/
	/** the corresponding tunnel end point address and buffer 		**/
	/** informatoin.												**/
	FIN (umts_gtp_gsn_tunnel_create (IpT_Address dest_ip_addr, IpT_Address end_point_ip_addr, int qos_type, Packet* pkptr, Boolean status));
	
	/*Allocate memory to store the tunnel structure.				*/
	tunnel_ptr = (UmtsT_Gtp_Tunnel_Record *) op_prg_mem_alloc (sizeof (UmtsT_Gtp_Tunnel_Record));
	
	/* Store the tunnel information.								*/
	tunnel_ptr->dest_ip_address 		= (IpT_Address) dest_ip_addr;
	tunnel_ptr->end_point_ip_address 	= (IpT_Address) end_point_ip_addr;
	tunnel_ptr->active					= status;
	tunnel_ptr->tos						= qos_type;	
	tunnel_ptr->counter_n3				= 0;
	tunnel_ptr->standby					= OPC_FALSE;
	tunnel_ptr->comm_dir				= direction;
	
	if (status == OPC_FALSE)
		{
		/* Start the response timer(retx). Not implemented.			*/	
		}
	
	/* Create the tunnel buffers.									*/
	if (gsn_node_type == UmtsC_Gtp_Ggsn || gsn_node_type == UmtsC_Gtp_Sgsn)
		{
		umts_gtp_rx_buffer_create (&rx_buffer_pool, &(tunnel_ptr->rx_buffer));
		umts_gtp_tx_buffer_create (&tx_buffer_pool, &(tunnel_ptr->tx_buffer));
		}
	else
		{
		/* Obtain CN index of the CN corresponding to the dest IP.	*/
		cn_index = umts_gtp_cn_index_from_ip_get (end_point_ip_addr);
		
		/* Create tunnel buffers using characteristics of that core	*/
		/* network.													*/
		umts_gtp_rx_buffer_create (&(rnc_rx_buffer_pool [cn_index]), &(tunnel_ptr->rx_buffer));
		umts_gtp_tx_buffer_create (&(rnc_tx_buffer_pool [cn_index]), &(tunnel_ptr->tx_buffer));
		}

	/* If a packet triggered this tunnel creation, then enqueue it.	*/
	if (pkptr != OPC_NIL)
		oms_buffer_enqueue (tunnel_ptr->tx_buffer, pkptr, OPC_NIL, op_sim_time ());
	
	/* Build the hash key.											*/
	umts_gtp_tunnel_key_get (dest_ip_addr, qos_type, direction, key_str);

	/* Store the TEID for this tunnel.								*/
	strcpy (tunnel_ptr->teid, key_str);
		
	/* Insert the tunnel record.									*/
	prg_string_hash_table_item_insert (gtp_tunnel_hash_table, key_str, 
					(UmtsT_Gtp_Tunnel_Record *) tunnel_ptr, PRGC_NIL);
	
	/* If this is a GGSN node, increase the number of active PDP	*/
	/* contexts.													*/
	if (gsn_node_type == UmtsC_Gtp_Ggsn)
		{
		/*  Increase the number of active PDP contexts.				*/
		pdp_context_active++;
		}
	
	FOUT;
	}

static void
umts_gtp_gsn_tunnel_remove (IpT_Address ue_addr, int ue_qos_type, int direction)
	{
	char 						key_str [64];
	UmtsT_Gtp_Tunnel_Record*	tunnel_ptr;
	
	/** Delete the GTP tunnel that corresponds to the UE IP	**/
	/** address. Remove its information from the hash table **/
	/** flush all the buffers.								**/
	FIN (umts_gtp_gsn_tunnel_remove (IpT_Address ue_addr, int ue_qos_type));

	/* Build the hash key.									*/
	umts_gtp_tunnel_key_get (ue_addr, ue_qos_type, direction, key_str);
	
	/* Get the tunnel record.								*/
	tunnel_ptr = (UmtsT_Gtp_Tunnel_Record *) prg_string_hash_table_item_remove (gtp_tunnel_hash_table, key_str);

	/* If the tunnel is removed succesfully.				*/
	if (tunnel_ptr != PRGC_NIL)
		{
		/* Destroy the transmission buffer.					*/
		oms_buffer_destroy (tunnel_ptr->tx_buffer);

		/* Destroy the reception buffer.					*/
		oms_buffer_destroy (tunnel_ptr->rx_buffer);
		
		/* Deallocate memory used by the tunnel record.		*/
		/*Allocate memory to store the tunnel structure.	*/
		op_prg_mem_free (tunnel_ptr);

		/* If this is a GGSN node, decrease the number of 	*/
		/* active PDP contexts.								*/
		if (gsn_node_type == UmtsC_Gtp_Ggsn)
			{
			/* Decrease the number of active PDP contexts.	*/
			pdp_context_active--;
			}
		}
	FOUT;
	}

static void
umts_gtp_process_msg_from_hl (int msg, Ici* iciptr)
	{
	int							ue_addr_int;
	IpT_Address					ue_addr;
	int							rnc_addr_int;
	IpT_Address					rnc_addr;
	int							qos_type;
	UmtsT_Gtp_Tunnel_Record*	tunnel_ptr;
	Boolean						status;
	int							status_int;
	int							comm_dir;
	int							buffer_num_elem;
	Packet*						pkptr;
	int							idx;
	UmtsT_Gtp_Pk_Sig_Info* 		sign_info_ptr = OPC_NIL;

	/** Handles the interrupts received from Higher layers.	**/
	/** Higher layers sends commands to GTP in ordrer to 	**/
	/** perform tunnel's operations like:					**/
	/** tunnel creation, removal, activation, deactivation,	**/
	/** etc. This commands are sent via remote interrupt	**/
	/** and the parameters associated with the tunnel 		**/
	/** operation are contained in an ici that is passed 	**/
	/** as a parameter into the current function.			**/
	FIN(umts_gtp_process_msg_from_hl (Ici* iciptr));
	
	/* Get the parameters that are common to all tunnel 	*/
	/* operations.											*/
	op_ici_attr_get (iciptr, "qos_type", 	&qos_type);
	op_ici_attr_get (iciptr, "comm_dir", 	&comm_dir);	
	op_ici_attr_get (iciptr, "address", 	&ue_addr_int);
	ue_addr = (IpT_Address) ue_addr_int;

	/* Evaluate the operation indicated by higher layer.	*/
	switch (msg)
		{
		case UMTSC_GTP_CMD_TUNNEL_CREATE:
			/* Get the rest of the parameters needed for 	*/
			/* tunnel creation.							 	*/
			op_ici_attr_get (iciptr, "status", 				&status_int);	
			op_ici_attr_get (iciptr, "end_point_address", 	&rnc_addr_int);

			/* Convert the values to the appropriate type.	*/
			status = status_int == 0 ? OPC_FALSE : OPC_TRUE;
			rnc_addr = (IpT_Address) rnc_addr_int;	

			/* Create a tunnel with the parameters 			*/
			/* indicated in the higher layer message.		*/
			umts_gtp_gsn_tunnel_create (ue_addr, rnc_addr, qos_type, OPC_NIL, status, comm_dir);
		break;
		case UMTSC_GTP_CMD_TUNNEL_REMOVE:
		
			/* Remove the tunnel record.					*/
			umts_gtp_gsn_tunnel_remove (ue_addr, qos_type, comm_dir);
		break;
		case UMTSC_GTP_CMD_TUNNEL_ACTIVATE:
		 	/* Get the tunnel that is about to be activated.*/
			tunnel_ptr = (UmtsT_Gtp_Tunnel_Record *) umts_gtp_tunnel_find (ue_addr, qos_type, comm_dir);
		
			/* Activate the tunnel and send any packets		*/
			/* stored the buffer.							*/
			tunnel_ptr->active = OPC_TRUE;

			/* Check for packets waiting in the tunnel Tx	*/
			/* buffer.										*/
			if ((buffer_num_elem = oms_buffer_num_elements_get (tunnel_ptr->tx_buffer)) > 0)
				{
				/* Send the packets stored in this tunnel	*/
				/* Tx buffef.								*/
				for (idx = 0 ; idx < buffer_num_elem ; idx++)
					{
					/* Extract the packet from the buffer.	*/
					pkptr = (Packet *) oms_buffer_dequeue (tunnel_ptr->tx_buffer, 0, op_sim_time ());
				
					/* Prepare the signaling information 	*/
					/* that will be sent with the packet.	*/
					sign_info_ptr = (UmtsT_Gtp_Pk_Sig_Info *) umts_gtp_sign_info_create_init (tunnel_ptr->dest_ip_address, tunnel_ptr->tos, UmtsC_Gtp_Not_Used);	
					
					/* Encapsulate the data packet into	GTP	*/
					/* and IP packets.						*/			
					pkptr = (Packet *) umts_gtp_encapsulate (pkptr, UmtsC_Gtp_Data, sign_info_ptr, tunnel_ptr->teid);
						
					/* Forward packets to UDP layer.		*/
					umts_gtp_udp_pk_send_schedule (pkptr, GTP_U_UDP_LOCAL_PORT, GTP_U_UDP_LOCAL_PORT, gsn_node_addr, tunnel_ptr->end_point_ip_address,tunnel_ptr->comm_dir);
					}
				}
		break;
		case UMTSC_GTP_CMD_TUNNEL_STANDBY:
		case UMTSC_GTP_CMD_TUNNEL_NON_STANDBY:
			/* Search for the corresponding tunnels.		*/
			if ((tunnel_ptr = (UmtsT_Gtp_Tunnel_Record *) umts_gtp_tunnel_find (ue_addr, qos_type, comm_dir)) != OPC_NIL)
				{
				/* Set the status of the tunnel based on 	*/
				/* the message received.					*/
				if (msg == UMTSC_GTP_CMD_TUNNEL_STANDBY)
					{
					/* When tunnel is set to standby it 	*/
					/* also must be deactivated.			*/
					tunnel_ptr->standby 	= OPC_TRUE;
					tunnel_ptr->active 		= OPC_FALSE;
					
					/* Check for packets waiting in the 	*/
					/* tunnel Tx buffer.					*/
					if ((buffer_num_elem = oms_buffer_num_elements_get (tunnel_ptr->tx_buffer)) > 0)
						{
						/* Send the packets stored in this	*/
						/* tunnel Tx buffef.				*/
						for (idx = 0 ; idx < buffer_num_elem ; idx++)
							{
							/* Extract the packet from the	*/
							/* buffer.						*/
							pkptr = (Packet *) oms_buffer_dequeue (tunnel_ptr->tx_buffer, 0, op_sim_time ());
				
							op_pk_destroy (pkptr);
							}
						}
					}
				else
					{
					/* Set the tunnel in standby mode.		*/
					tunnel_ptr->standby 	= OPC_FALSE;				
					}
				}
			else
				{
				/* Error: Tunnels not found.				*/
				}
		break;
		default:	
			/* Error: Command not recognized.				*/		
		break;		
		}
	FOUT;
	}

#if 0

static void
umts_gtp_gsn_tunnel_pk_tx_buffer_insert (UmtsT_Gtp_Tunnel_Record* tunnel_ptr, Packet* pkptr)
	{
	
	/** Insert the incomming packet into the transmission buffer.	**/
	FIN (umts_gtp_gsn_tunnel_pk_tx_buffer_insert (UmtsT_Gtp_Tunnel_Record* tunnel_ptr, Packet* pkptr));

	/* Insert the incomming packet.									*/
	oms_buffer_enqueue (tunnel_ptr->tx_buffer, pkptr, OPC_NIL, op_sim_time ());
	
	FOUT;
	}

static void
umts_gtp_gsn_tunnel_pk_rx_buffer_insert (UmtsT_Gtp_Tunnel_Record* tunnel_ptr, Packet* pkptr)
	{
	
	/** Insert the incomming packet into the reception buffer.		**/
	FIN (umts_gtp_gsn_tunnel_pk_rx_buffer_insert (UmtsT_Gtp_Tunnel_Record* tunnel_ptr, Packet* pkptr));

	/* Insert the incomming packet.									*/
	oms_buffer_enqueue (tunnel_ptr->rx_buffer, pkptr, OPC_NIL, op_sim_time ());
	
	FOUT;
	}

#endif

static UmtsT_Gtp_Tunnel_Record*
umts_gtp_tunnel_find (IpT_Address ip_addr, int qos_type, int direction)
	{
	UmtsT_Gtp_Tunnel_Record*	tunnel_ptr;
	char 						key_str [UMTSC_TEID_STR_SIZE];
	
	/** This function search for a matching tunnel for the	**/
	/** given ip address and qos infomation. If available 	**/
	/** it will return a pointer to the tunnel record, if 	**/
	/** not it wil return OPC_NIL.							**/
	FIN (umts_gtp_tunnel_find (IpT_Address ip_addr, int qos_type));
	
	/* Build the hash key.									*/
	umts_gtp_tunnel_key_get (ip_addr, qos_type, direction, key_str);
	
	/* Get the tunnel record.								*/
	tunnel_ptr = (UmtsT_Gtp_Tunnel_Record *) prg_string_hash_table_item_get (gtp_tunnel_hash_table, key_str);
		 
	/* Return the value obtained.							*/	
	FRET (tunnel_ptr);
	}

static UmtsT_Gtp_Tunnel_Record*
umts_gtp_tunnel_find_from_teid (char *teid_str)
	{
	UmtsT_Gtp_Tunnel_Record*	tunnel_ptr;
	
	/** This function search for a matching tunnel for the	**/
	/** Tunnel End Point Identifier (TEID) provided. If 	**/
	/** available it will return a pointer to the tunnel 	**/
	/** record, if 	not it wil return OPC_NIL.				**/
	FIN (umts_gtp_tunnel_find_from_teid (char *teid_str));
	
	/* Get the tunnel record.								*/
	tunnel_ptr = (UmtsT_Gtp_Tunnel_Record *) prg_string_hash_table_item_get (gtp_tunnel_hash_table, teid_str);
		 
	/* Return the value obtained.							*/	
	FRET (tunnel_ptr);
	}

static void
umts_gtp_tunnel_key_get (IpT_Address ip_addr, int qos_type, int direction, char *key_str)
	{
	/** Converts the ip address and qos type into the 		**/
	/** tunnel hash table key.								**/
	FIN (umts_gtp_tunnel_key_get (IpT_Address ip_addr, int qos_type, int direction, char *key_str));
	
	/* Create the string that represents the hash key.		*/
	sprintf (key_str, "%u%1d%1d\n", ip_addr, qos_type, direction);
		
	FOUT;
	}

static void
umts_gtp_send_req (Packet* pkptr, IpT_Address ue_addr, int ue_qos_type, IpT_Address gsn_addr, UmtsT_Gtp_Msg_Type gtp_msg)
	{
	UmtsT_Gtp_Tunnel_Record* 	gsn_tunnel_ptr;
	UmtsT_Gtp_Tunnel_Record*	ue_tunnel_ptr;	
	Packet*						gtp_pkptr;
	UmtsT_Gtp_Pk_Sig_Info* 		sign_info_ptr;
		
	/** This function send a request to establish a PDP 	**/
	/** with the destination UE. The GTP tunnel (PDP 		**/
	/** context) will be placed on hold until the PDP accept**/
	/** message arrive.	The signaling messages are being 	**/
	/** sent through the corresponding GTP signaling tunnel.**/
	FIN (umts_gtp_send_req (Packet* pkptr, IpT_Address ue_addr, int ue_qos_type, IpT_Address gsn_addr, UmtsT_Gtp_Msg_Type gtp_msg));
	
	/* Search for the GTP signalling tunnel for that GSN.	*/
	/* All signaling tunnels use qos 0.						*/
	gsn_tunnel_ptr = (UmtsT_Gtp_Tunnel_Record *) umts_gtp_tunnel_find (gsn_addr, 0, UmtsC_Downlink);

	/* Check if the signaling buffer exists.				*/
	if (gsn_tunnel_ptr != OPC_NIL)
		{
		/* Allocate and fille the memory for the GTP 		*/
		/* signaling information. For simulation purposes 	*/
		/* only.											*/
		sign_info_ptr = (UmtsT_Gtp_Pk_Sig_Info *) umts_gtp_sign_info_create_init (ue_addr, ue_qos_type, UmtsC_Gtp_Not_Used);	
		
		/* Create the GTP packets that will be sent with 	*/
		/* message.											*/
		gtp_pkptr = umts_gtp_encapsulate (OPC_NIL, gtp_msg, sign_info_ptr, gsn_tunnel_ptr->teid);
		
		/* Create the GTP tunnel for the incomming packet 	*/
		/* and store this packet in the tx buffer. Tag the 	*/
		/* tunnel as "waiting", until the PDP context is 	*/
		/* complete.										*/
		if ((ue_tunnel_ptr = (UmtsT_Gtp_Tunnel_Record *) umts_gtp_tunnel_find (ue_addr, ue_qos_type, UmtsC_Downlink)) == OPC_NIL)
			umts_gtp_gsn_tunnel_create (ue_addr, gsn_addr, ue_qos_type, pkptr, OPC_FALSE, UmtsC_Downlink);
		else
			{
			/* If the tunnel already exists mean that the	*/
			/* signaling timer expired. Send the message 	*/
			/* again. 										*/
			if (ue_tunnel_ptr->counter_n3 < gtp_counter_n3_max)
				{
				/* Increase the attempts counter.			*/
				ue_tunnel_ptr->counter_n3++;
				
				/* Reset the signaling timer.				*/
				}
			else
				{
				/* Record log message.						*/				
				/* Flush the tunnel tx buffer.				*/
				/* Dequeue the inactive tunnel record.		*/
				/* Destroy the tunnel record.				*/
				}
			}
		
		/* Start signaling timer for this tunnel (retx).	*/

		/* Send the packet to UDP.							*/
		umts_gtp_udp_pk_send_schedule (gtp_pkptr, GTP_C_UDP_LOCAL_PORT, GTP_C_UDP_LOCAL_PORT, 
			gsn_node_addr, gsn_addr, gsn_tunnel_ptr->comm_dir);	
		}
	else
		{
		/* Error: no signaling tunnel has beein established */
		/* for this GSN. Simulation must stop.				*/ 
		}
	
	FOUT;
	}

static void
umts_gtp_send_pdu_notification_res (IpT_Address dest_addr, int dest_qos_type, IpT_Address gsn_addr)
	{
	UmtsT_Gtp_Tunnel_Record* 	gsn_tunnel_ptr;
	Packet*						pk_ptr;
	UmtsT_Gtp_Pk_Sig_Info* 		sign_info_ptr;
		
	/** This function send a request to establish a PDP 	**/
	/** with the destination UE. The GTP tunnel (PDP 		**/
	/** context) will be placed on hold until the PDP accept**/
	/** message arrive.	The signaling messages are being 	**/
	/** sent through the corresponding GTP signaling tunnel.**/
	FIN (umts_gtp_send_pdu_notification_res (IpT_Address dest_addr, int dest_qos_type, IpT_Address gsn_addr));
	
	/* Search for the GTP signalling tunnel for that GSN.	*/
	/* All signaling tunnels use qos 0.						*/
	gsn_tunnel_ptr = (UmtsT_Gtp_Tunnel_Record *) umts_gtp_tunnel_find (gsn_addr, UMTSC_QOS_0, UmtsC_Uplink);
	
	if (gsn_tunnel_ptr != OPC_NIL)
		{
		/* Prepare the signaling information that will be 	*/
		/* sent with the packet.							*/
		sign_info_ptr = (UmtsT_Gtp_Pk_Sig_Info *) umts_gtp_sign_info_create_init (dest_addr, dest_qos_type, UmtsC_Gtp_Not_Used);	
		
		/* Preapre the GTP packet.							*/
		pk_ptr = (Packet *) umts_gtp_encapsulate (OPC_NIL, UmtsC_Gtp_Pdu_Notification_Response, sign_info_ptr, gsn_tunnel_ptr->teid);
		
		/* Forward packets to UDP layer.					*/
		umts_gtp_udp_pk_send_schedule (pk_ptr, GTP_C_UDP_LOCAL_PORT, GTP_C_UDP_LOCAL_PORT, gsn_node_addr, gsn_addr, gsn_tunnel_ptr->comm_dir);
		}
	else
		{
		/* Error: no signaling tunnel has beein established */
		/* for this GSN. Simulation must stop.				*/ 
		}
	FOUT;
	}

static void
umts_gtp_pdp_req_process (IpT_Address ue_addr, int ue_qos_type, IpT_Address gsn_addr)
	{
	UmtsT_Gtp_Tunnel_Record*	gsn_tunnel_ptr;
	UmtsT_Gtp_Tunnel_Record* 	ue_tunnel_ptr;
	Packet*						pk_ptr;
	UmtsT_Gtp_Pk_Sig_Info* 		sign_info_ptr;
	int 						buffer_num_elem;
	int							idx;
	Boolean						pdp_accepted;
	UmtsT_Gtp_Cause				cause;
		
	/** This function sends a response to establish a PDP 	**/
	/** with the destination UE. The GTP tunnel (PDP 		**/
	/** context) will be placed on hold until the PDP accept**/
	/** message arrive.	The signaling messages are being 	**/
	/** sent through the corresponding GTP signaling tunnel.**/
	FIN (umts_gtp_pdp_req_process (IpT_Address ue_addr, int ue_qos_type, IpT_Address gsn_addr));
	
	/* Search for the GTP signalling tunnel for that GSN.	*/
	/* All signaling tunnels use qos 0.						*/
	gsn_tunnel_ptr = (UmtsT_Gtp_Tunnel_Record *) umts_gtp_tunnel_find (gsn_addr, UMTSC_QOS_0, UmtsC_Downlink);
	
	if (gsn_tunnel_ptr != OPC_NIL)
		{
		/* Check if the maximum number of PDP contexts 		*/
		/* supported has not been reached.					*/
		if (pdp_context_active < gtp_params->max_pdp_context)
			{
			/* Set the cause.								*/
			cause = UmtsC_Gtp_Request_Accepted;
			
			/* Mark this pdp as accepted.					*/
			pdp_accepted = OPC_TRUE;
			}
		else
			{
			/* This request must be rejected, specify the	*/
			/* cause of the rejection.						*/
			cause = UmtsC_Gtp_No_Resources_Available;
			
			/* PDP context is not accepted.					*/
			pdp_accepted = OPC_FALSE;

			/* Write a log message reporting that the GGSN	*/
			/* node is out of resources.					*/
			umts_support_gtp_no_resources_error_log_write (log_handle);
			}
		
		/* Allocate memory for the GTP signaling information. For sumulation purposes only.	*/
		sign_info_ptr = (UmtsT_Gtp_Pk_Sig_Info *) umts_gtp_sign_info_create_init (ue_addr, ue_qos_type, cause);
		
		/* Prepare the GTP message to be sent through the	*/
		/* GTP signaling tunnel.							*/
		pk_ptr = (Packet *) umts_gtp_encapsulate (OPC_NIL, UmtsC_Gtp_Create_Pdp_Context_Response, sign_info_ptr, gsn_tunnel_ptr->teid);
		
		/* Forward packets to UDP layer.	*/
		umts_gtp_udp_pk_send_schedule (pk_ptr, GTP_C_UDP_LOCAL_PORT, GTP_C_UDP_LOCAL_PORT, gsn_node_addr, gsn_addr, gsn_tunnel_ptr->comm_dir);
		
		/* Create the GTP tunnel for the incomming packet 	*/
		/* and store this packet in the tx buffer. Tag the 	*/
		/* tunnel as "waiting", until the PDP context is 	*/
		/* complete.										*/
		if ((ue_tunnel_ptr = (UmtsT_Gtp_Tunnel_Record *) umts_gtp_tunnel_find (ue_addr, ue_qos_type, UmtsC_Downlink)) == OPC_NIL)
			{
			/* Verify if the PDP context was accepted.		*/	
			if (pdp_accepted)
				{
				/* Create an active tunnel.					*/
				umts_gtp_gsn_tunnel_create (ue_addr, gsn_addr, ue_qos_type, OPC_NIL, OPC_TRUE, UmtsC_Downlink);
				}
			}
		else
			{
			/* If tunnel already exists means that the GGSN	*/
			/* started the PDP context (PDU notification 	*/
			/* request). First check if PDP creation was	*/
			/* accepted.									*/
			if (pdp_accepted)
				{
				/* Activate the tunnel and send any packets	*/
				/* stored the buffer.						*/
				ue_tunnel_ptr->active = OPC_TRUE;
	
				/* Check for packets waiting in the tunnel	*/
				/* Tx buffer.								*/
				if ((buffer_num_elem = oms_buffer_num_elements_get (ue_tunnel_ptr->tx_buffer)) > 0)
					{
					/* Send the packets stored in this 		*/
					/* tunnel Tx buffef.					*/
					for (idx = 0 ; idx < buffer_num_elem ; idx++)
						{
						/* Extract the packet from the 		*/
						/* buffer.							*/
						pk_ptr = (Packet *) oms_buffer_dequeue (ue_tunnel_ptr->tx_buffer, 0, op_sim_time ());
						
						/* Allocate memory for the GTP signaling information. For sumulation purposes only.	*/
						sign_info_ptr = (UmtsT_Gtp_Pk_Sig_Info *) umts_gtp_sign_info_create_init (ue_addr, ue_qos_type, cause);
						
						/* Encapsulate the data packet into	*/
						/* GTP and IP packets.				*/			
						pk_ptr = (Packet *) umts_gtp_encapsulate (pk_ptr, UmtsC_Gtp_Data, sign_info_ptr, ue_tunnel_ptr->teid);
					
						/* Forward packets to UDP layer.	*/
						umts_gtp_udp_pk_send_schedule (pk_ptr, GTP_U_UDP_LOCAL_PORT, GTP_U_UDP_LOCAL_PORT, gsn_node_addr, gsn_addr, ue_tunnel_ptr->comm_dir);
						}
					}
				}
			else
				{
				/* The PDP creation was rejected due that 	*/
				/* the maximum number of PDP context has	*/
				/* been reached. Close this tunnel.			*/ 
				umts_gtp_gsn_tunnel_remove (ue_addr, ue_qos_type, 0);
				}
			}
		}
	else
		{
		/* Error: no signaling tunnel has beein established */
		/* for this GSN. Simulation must stop.				*/ 
		}
	FOUT;
	}

static void
umts_gtp_send_del_pdp_res (IpT_Address ue_addr, int ue_qos_type, IpT_Address gsn_addr)
	{
	UmtsT_Gtp_Tunnel_Record*	gsn_tunnel_ptr;
	Packet*						pk_ptr;
	UmtsT_Gtp_Pk_Sig_Info* 		sign_info_ptr;
		
	/** This function sends a response to delete a PDP	 	**/
	/** with the destination UE. The GTP tunnel (PDP 		**/
	/** context) will be removed from this GSN node.		**/
	FIN (umts_gtp_send_del_pdp_res (IpT_Address ue_addr, int ue_qos_type, IpT_Address gsn_addr));
	
	/* Search for the GTP signalling tunnel for that GSN.	*/
	/* All signaling tunnels use qos 0.						*/
	gsn_tunnel_ptr = (UmtsT_Gtp_Tunnel_Record *) umts_gtp_tunnel_find (gsn_addr, UMTSC_QOS_0, UmtsC_Downlink);
	if (gsn_tunnel_ptr != OPC_NIL)
		{
		/* Allocate memory for the GTP signaling 			*/
		/* information. For sumulation purposes only.		*/
		sign_info_ptr = (UmtsT_Gtp_Pk_Sig_Info *) umts_gtp_sign_info_create_init (ue_addr, ue_qos_type, UmtsC_Gtp_Not_Used);
		
		/* Prepare the GTP message to be sent through the	*/
		/* GTP signaling tunnel.							*/
		pk_ptr = (Packet *) umts_gtp_encapsulate (OPC_NIL, UmtsC_Gtp_Delete_Pdp_Context_Response, sign_info_ptr, gsn_tunnel_ptr->teid);
		
		
		/* Delete the GTP tunnel indicated in the delete PDP*/
		/* request message and flush all packets in the 	*/
		/* buffers. 										*/
		umts_gtp_gsn_tunnel_remove (ue_addr, ue_qos_type, UmtsC_Downlink);
		
		umts_gtp_udp_pk_send_schedule (pk_ptr, GTP_U_UDP_LOCAL_PORT, GTP_U_UDP_LOCAL_PORT, gsn_node_addr, gsn_addr, gsn_tunnel_ptr->comm_dir);
		}
	else
		{
		/* Error: no signaling tunnel has being established */
		/* for this GSN. Simulation must stop.				*/ 
		}
	FOUT;
	}

static void
umts_gtp_to_sgsn_msg_send (int gtp_msg, int cause, unsigned int ue_addr, int qos_type)
	{
	/** This function allow the SGSN process to send	**/
	/** GTP signaling messages to the GTP process at 	**/
	/** IP module.										**/
	FIN(umts_sgsn_gtp_send (UmtsT_Gtp_Msg_Type gtp_msg, unsigned int ue_ptmsi, int qos_type));
	
	/* Send the command message to higher layers and 	*/
	/* provide the corresponding module id .			*/
	umts_gtp_support_command_send (gtp_msg, ue_addr, qos_type,  UMTSC_GTP_NOT_USED, UMTSC_GTP_NOT_USED, UmtsC_Uplink, cause, higher_layer_objid);

	FOUT;
	}

static IpT_Address
umts_gtp_hlr_entry_find (IpT_Address ip_address)
	{
	char ip_address_str [UMTSC_TEID_STR_SIZE];
	UmtsT_Hlr_Record*	hlr_record;
	
	/** This function search for an IP address match in the 	**/
	/** HLR.													**/
	FIN (umts_gtp_hlr_entry_find (IpT_Address ip_address));

	/* Use the destination address to create the hash key to 	*/
	/* look for this entry in the HLR.							*/
	sprintf (ip_address_str, "%u", ip_address);

	/* Access the element that corresponds to the hash key.		*/
	hlr_record = (UmtsT_Hlr_Record *) prg_string_hash_table_item_get (hlr_dbase_hash_table, ip_address_str);
	
	/* Return the appropriate value.							*/
	if (hlr_record != OPC_NIL)
		{
		FRET (hlr_record->sgsn_ip_address);
		}
	else
		{
		FRET (IPC_ADDR_INVALID);
		}
	}

static UmtsT_Gtp_Pk_Sig_Info* 
umts_gtp_sign_info_create_init (IpT_Address ue_addr, int ue_qos_type, UmtsT_Gtp_Cause cause)	
	{
	UmtsT_Gtp_Pk_Sig_Info* sign_info_ptr;
	
	/** This function allocates memory and fills the 	**/
	/** simulation information carried by GTP packets.	**/
	FIN (umts_gtp_sign_info_create_init (IpT_Address ue_addr, int ue_qos_type, UmtsT_Gtp_Cause cause));

	/* Allocate memory for the GTP signaling 			*/
	/* information. For simulation purposes only.		*/
	sign_info_ptr = (UmtsT_Gtp_Pk_Sig_Info *) op_prg_mem_alloc (sizeof (UmtsT_Gtp_Pk_Sig_Info));		
	
	/* Fill the GTP signaling information.				*/
	sign_info_ptr->ue_qos	 		= ue_qos_type;
	sign_info_ptr->ue_addr 			= ue_addr;
	sign_info_ptr->gsn_source_addr 	= gsn_node_addr;
	sign_info_ptr->cause 			= cause;
	
	FRET (sign_info_ptr);
	}

static Packet*
umts_gtp_encapsulate (Packet* payload_pkptr, UmtsT_Gtp_Msg_Type msg_type, UmtsT_Gtp_Pk_Sig_Info* gtp_pk_sig_info_ptr, char* teid_strptr)
	{
	Packet*				gtp_pkptr;
	UmtsT_Gtp_Pk_Fields*	gtp_pk_fd_ptr;
	int 				packet_size;
	
	/** This function creates a new GTP packet, tag it 	**/
	/** as signaling (GTP-C) or data (GTP-U), in this 	**/
	/** last case a data packet is encapsulated as GTP 	**/
	/** payload. The GTP packet is returned to the 		**/
	/** caller.											**/											
	FIN(umts_gtp_encapsulate (Packet* payload_pkptr, UmtsT_Gtp_Tunnel_Record* tunnel_ptr, UmtsT_Gtp_Msg_Type msg_type, UmtsT_Gtp_Pk_Sig_Info* gtp_pk_sig_info_ptr, int tos));
	
	/* Create a new GTP packet.							*/
	gtp_pkptr = op_pk_create_fmt ("umts_gtp");
	
	/* If the payload packet exists, encapsulate it.	*/
	if (payload_pkptr != OPC_NIL)
		{
		/* Get the original packet size.				*/
		packet_size = (int) op_pk_total_size_get (payload_pkptr);	
		
		/* Set the original ip packet in the data field	*/
		/* of the GTP packet.							*/
		op_pk_nfd_set (gtp_pkptr, "data", payload_pkptr);
		}

	/* Allocate memory for the GTP packet header.		*/
	gtp_pk_fd_ptr = (UmtsT_Gtp_Pk_Fields *) op_prg_mem_alloc (sizeof (UmtsT_Gtp_Pk_Fields));
	
	/* Fill the GTP header fields with the 				*/
	/* corresponding information.						*/
	gtp_pk_fd_ptr->version		 	= UMTSC_GTP_VERSION;
	gtp_pk_fd_ptr->snn				= UMTSC_GTP_SSN_FLAG;
	gtp_pk_fd_ptr->protocol_type	= UMTSC_GTP_GTP_PACKET;
	gtp_pk_fd_ptr->msg_type			= msg_type;
	gtp_pk_fd_ptr->length			= packet_size;
	gtp_pk_fd_ptr->sequence_num		= 0;
	strcpy (gtp_pk_fd_ptr->teid, teid_strptr);
	
	/* Set the header fields into the GTP packet.		*/
	op_pk_nfd_set (gtp_pkptr, "header", gtp_pk_fd_ptr, 
			op_prg_mem_copy_create, op_prg_mem_free, sizeof (UmtsT_Gtp_Pk_Fields));

	/* If this is a GTP signaling message, then send 	*/
	/* extra information. For simulation purposes only.	*/
	/* Set the header fields into the GTP packet.		*/
	if (gtp_pk_sig_info_ptr != OPC_NIL)
		op_pk_nfd_set (gtp_pkptr, "signaling_info", gtp_pk_sig_info_ptr, 
			op_prg_mem_copy_create, op_prg_mem_free, sizeof (UmtsT_Gtp_Pk_Sig_Info));

	/* Stamp the current time on the GTP packet for 	*/
	/* delay computations.								*/		
	op_pk_stamp (gtp_pkptr);
	
	/* Return the new IP ppacket.						*/
	FRET (gtp_pkptr);
	}

static OmsT_Buffer_Insert 
umts_gtp_fifo_insert (OmsT_Buffer_Handle PRG_ARG_UNUSED(buffer), void* insert_pkptr_v,
	void* existing_pkptr_v, double PRG_ARG_UNUSED(existing_time), void* PRG_ARG_UNUSED(insert_data_ptr))
	{
	Packet*	existing_pkptr = (Packet *) existing_pkptr_v;
	
	/** Define the insertion method for the tunnel buffers.		**/
	FIN (umts_gtp_fifo_insert (OmsT_Buffer_Handle buffer, void* insert_pkptr_v,
		void* existing_pkptr_v, double existing_time, void* insert_data_ptr));
	
	if (existing_pkptr == OPC_NIL)
		{
		/* The queue is empty. Place packet at head of queue.	*/
		FRET (OmsC_Buffer_Insert_Before);
		}
	else
		{
		/* Inser at the end of the queue.						*/
		FRET (OmsC_Buffer_Insert_After);
		}
	}

static void
umts_gtp_tx_buffer_create (OmsT_Buffer_Pool_Handle* tx_buffer_pool_hndl, OmsT_Buffer_Handle* buffer_handle)
	{
	OmsT_Buffer_Create	status;
	
	/** Function creating buffers in the specified pool of buffers.	**/
	FIN (umts_gtp_tx_buffer_create (tx_buffer_pool_hndl, buffer_handle));

	/* Create the buffer.											*/
	*buffer_handle = oms_buffer_pk_create (*tx_buffer_pool_hndl, OmsC_Buffer_Parent_Limit,
			OmsC_Buffer_Parent_Limit, OPC_NIL, OPC_NIL, "GTP Tunnel Transmission Buffer", OPC_NIL, &status, OPC_NIL);

	/* Check if the buffer was created succesfully.					*/
	if (buffer_handle == OPC_NIL)
			op_sim_end ("Unable to create GTP tunnel transmission memory buffer.", "", "", "");
	FOUT;
	}

static void
umts_gtp_rx_buffer_create (OmsT_Buffer_Pool_Handle* rx_buffer_pool_hndl, OmsT_Buffer_Handle* buffer_handle)
	{
	OmsT_Buffer_Create	status;
	
	/** Function creating buffers in the specified pool of buffers.	**/
	FIN (umts_gtp_rx_buffer_create (rx_buffer_pool_hndl, buffer_handle));
	
	/* Create the buffer.											*/
	*buffer_handle = oms_buffer_pk_create (*rx_buffer_pool_hndl, OmsC_Buffer_Parent_Limit,
			OmsC_Buffer_Parent_Limit, OPC_NIL, OPC_NIL, "GTP Tunnel Reception Buffer", OPC_NIL, &status, OPC_NIL);

	/* Check if the buffer was created succesfully.					*/
	if (buffer_handle == OPC_NIL)
			op_sim_end ("Unable to create GTP tunnel reception memory buffer.", "", "", "");
	FOUT;
	}

static void
umts_gtp_buffer_pool_create (UmtsT_Gtp_Params_Info* gtp_params_ptr, OmsT_Buffer_Pool_Handle* tx_buffer_pool_hndl, OmsT_Buffer_Pool_Handle* rx_buffer_pool_hndl)
	{
	OmsT_Buffer_Create	status;

	/** This function creates buffer pools for transmission, and	**/
	/** retransmission.												**/
	FIN (umts_gtp_buffer_pool_create (gtp_params_ptr, tx_buffer_pool_hndl, rx_buffer_pool_hndl));
	
	/* Create a pool for transmission buffers.						*/
	*tx_buffer_pool_hndl = oms_buffer_pk_pool_create (gtp_params_ptr->max_buffer_size, OmsC_Buffer_Infinite,
		(OmsT_Buffer_Insertion_Criteria_Proc) umts_gtp_fifo_insert,	OPC_NIL, 
		"Transmission Buffer Pool", OPC_NIL, &status);

	/* Check for errors on the creation of the buffer pool.			*/	
	if (*tx_buffer_pool_hndl == OPC_NIL)
		{
		switch (status)
			{
			case OmsC_Buffer_Create_Invalid_Byte_Size:
			op_sim_end (
				"Unable to create transmission buffer pool due to an invalid byte size", 
				"", "", "");
			break;
			case OmsC_Buffer_Create_Invalid_Packet_Size:
			op_sim_end (
				"Unable to create transmission buffer pool due to an invalid packet size", 
				"", "", "");
			break;
			case OmsC_Buffer_Create_Memory_Alloc_Failed:
			op_sim_end (
				"Unable to create transmission buffer pool due to an internal memory allocation failure", 
				"", "", "");
			break;
			
			default:
			break;
			}
		}

	/* Create a pool for retransmission buffers.					*/
	*rx_buffer_pool_hndl = oms_buffer_pk_pool_create (gtp_params_ptr->max_buffer_size, OmsC_Buffer_Infinite,
		OPC_NIL, OPC_NIL, "Reception Buffer Pool", OPC_NIL, &status);

	/* Check for errors on the creation of the buffer pool.			*/	
	if (*rx_buffer_pool_hndl == OPC_NIL)
		{
		switch (status)
			{
			case OmsC_Buffer_Create_Invalid_Byte_Size:
			op_sim_end (
				"Unable to create retransmission buffer pool due to an invalid byte size", 
				"", "", "");
			break;
			case OmsC_Buffer_Create_Invalid_Packet_Size:
			op_sim_end (
				"Unable to create retransmission buffer pool due to an invalid packet size", 
				"", "", "");
			break;
			case OmsC_Buffer_Create_Memory_Alloc_Failed:
			op_sim_end (
				"Unable to create retransmission buffer pool due to an internal memory allocation failure", 
				"", "", "");
			break;
			default:
			break;
			}
		}
	FOUT;
	}

IpT_Address
umts_gtp_virtual_template_ip_addr_get (void)
	{
	/** This function obtains the virtual template 	**/
	/** interface address that corresponds to the 	**/
	/**	GSN services. Loopback interface address is	**/
	/** used for this purpose.						**/
	FIN (ip_gtp_virtual_template_ip_addr_get (void));

	/* The IP loopback interface address will be 	*/
	/* used as the virtual template interface 		*/
	/* address.	Return the appropriate IP address.	*/
	FRET ((IpT_Address) ip_loopback_address_from_node_id (node_objid));
	}

static Boolean
umts_gtp_tunnel_exists (char* teid_str)
	{
	UmtsT_Gtp_Tunnel_Record*	tunnel_ptr;

	/** Given a TEID value this function returns OPC_TRUE if a	**/
	/** corresponding GTP tunnel exists. Otherwise returns 		**/
	/** OPC_FALSE.												**/
	FIN (umts_gtp_tunnel_exists (teid_str));

	if ((tunnel_ptr = ( UmtsT_Gtp_Tunnel_Record *) umts_gtp_tunnel_find_from_teid (teid_str)) != OPC_NIL)
		{
		FRET (OPC_TRUE);
		}
	else
		{
		FRET (OPC_FALSE);
		}
	}
	
static void
umts_gtp_udp_pk_send_schedule (Packet *data_pkptr, int loc_port, int rem_port, 
	IpT_Address src_addr, IpT_Address rem_addr, int comm_dir)
	{
	UmtsT_Gtp_Udp_Send_Info*	send_info_ptr;
	int							cnid_index;

	/** Issue a SEND command to UDP layer. 							**/
	FIN (umts_gtp_udp_pk_send_schedule (data_pkptr, loc_port, rem_port, src_addr, rem_addr, comm_dir));

	/* Allocate memory to pass the transmission information to the 	*/
	/* scheduled function. This memory must be destroyed inside the	*/
	/* scheduled procedure once is not needed anymore.				*/		
	send_info_ptr = (UmtsT_Gtp_Udp_Send_Info *) op_prg_mem_alloc (sizeof (UmtsT_Gtp_Udp_Send_Info));
	send_info_ptr->loc_port = loc_port;
	send_info_ptr->rem_port = rem_port;
	send_info_ptr->src_addr = ip_address_copy (src_addr);
	send_info_ptr->rem_addr = ip_address_copy (rem_addr);
	send_info_ptr->pkptr    = data_pkptr;
	send_info_ptr->comm_dir = comm_dir;
	
	if (gsn_node_type == UmtsC_Gtp_Rnc)
		{
		/* On an RNC, this will always be an uplink packet.			*/
		/* Determine which core network this will be delivered		*/
		/* using rem_addr (SGSN address).							*/
		cnid_index = umts_gtp_cn_index_from_ip_get (rem_addr);
		
		/* Determine which gtp_params to use based on core network.	*/
		gtp_params = rnc_gtp_params [cnid_index];
		}
	op_intrpt_schedule_call (op_sim_time () + gtp_params->processing_delay, 0, umts_gtp_send_delayed, send_info_ptr);

	FOUT;
	}

// Taken from SGSN...
static unsigned int
umts_gtp_ptmsi_from_ip_addr_obtain (unsigned int dest_addr)
	{
	unsigned int				ptmsi;
	int							fast_addr;
	
	static NatoT_Table_Handle	fast_ip_addr_table_hdl = OPC_NIL;

	/** This function returns the P-TMSI of UE whose IP (PDP) address is provided. It	**/
	/** searches the global fast IP address table where P-TMSI is also recorded as the	**/
	/** lower layer address.															**/
	FIN (umts_gtp_ptmsi_from_ip_addr_obtain (dest_addr));

	/* Get handle to global fast IP address table.										*/
	if (fast_ip_addr_table_hdl == OPC_NIL)
		fast_ip_addr_table_hdl = nato_table_handle_get ("ip_table");
	
	/* Obtain the fast address of UE's IP address.										*/
	fast_addr = nato_table_address_to_index (fast_ip_addr_table_hdl, dest_addr, 0);
	if (fast_addr == NATOC_INDEX_INVALID)
		op_sim_end ("Error: The provided PDP/IP address ", "", " is not found in the topology table.", "");
   
	/* Obtain the lower layer address under this fast address and return it.			*/
	ptmsi = (unsigned int) nato_table_lower_layer_address_lookup (fast_ip_addr_table_hdl, fast_addr, /*PTMSI_ADDR_TYPE*/NATOC_LOWER_LAYER_ADDR_TYPE_0);
   	FRET (ptmsi);
	}


/** Callback Functions.			**/	
static void 
umts_gtp_send_delayed (void* send_info_vptr, int PRG_ARG_UNUSED (code))
	{
	UmtsT_Gtp_Udp_Send_Info*	send_info_ptr = (UmtsT_Gtp_Udp_Send_Info*) send_info_vptr;

	/** This function is scheduled to be executed once the 			**/
	/** processing time of GTP packet has been completed. This 		**/
	/** is used to simulate the delay due to GTP layer processing,	**/
	/** so it can be sent to UDP on the appropriate time.		 	**/
	FIN (umts_gtp_send_delayed (void* send_info_vptr, int code));

	/* The processing time for this packet is complete send it to 	*/
	/* the UDP layer.												*/
	umts_gtp_udp_pk_send (send_info_ptr->pkptr, send_info_ptr->loc_port, send_info_ptr->rem_port, send_info_ptr->src_addr, send_info_ptr->rem_addr, send_info_ptr->comm_dir);
	
	/* Destroy the memory allocated to carry the transmission 		*/
	/* information.													*/
	op_prg_mem_free (send_info_ptr);
	
	FOUT;
	}

#if 0

static void
umts_gtp_invalid_pk_arrival_log_write (Log_Handle log_hdle)
	{
	/** This funciton will write a simulation log message that		**/
	/** informs the user of an invalid IP packet received.			**/
	FIN (umts_gtp_invalid_pk_arrival_log_write (Log_Handle log_hdle));

	/* Write the log entry.											*/
	op_prg_log_entry_write (log_hdle,
		"SYMPTOM(S):\n"
		"  A non-valid IP packet was received by the GTP        \n"
		"  module.                                          	\n"
		"                                                      	\n"
		"CAUSE(S):                                             	\n"
		"  1. A wrong node may be connected to this UMTS GSN 	\n"
		"  node delivering non-IP packets.						\n"
		"                                                      	\n"
		"SUGGESTION(S):                                        	\n"
		"  1. Check the sourronding nodes for non-UMTS or non-IP\n"
		"  nodes and configure the network appropriately.     	\n"
		"                                                      	\n"
		"EFFECT(S):                                            	\n"
		"  Simulation will stop.								\n");
	FOUT;
	}

static void
umts_gtp_invalid_atm_port_connection_log_write (Log_Handle log_hdle)
	{
	/** This funciton will write a simulation log message that		**/
	/** informs the user of a wrong core network configuration.		**/
	FIN (umts_gtp_invalid_atm_port_connection_log_write (Log_Handle log_hdle));

	op_prg_log_entry_write (log_hdle,
		"SYMPTOM(S):\n"
		"  An UMTS message packet comming from the RNC node has \n"
		"  been received at this SGSN on the incorrect ATM 		\n"
		"  interface. 							              	\n"
		"                                                      	\n"
		"CAUSE(S):                                             	\n"
		"  1. The link(s) comming from one or more of the RNC 	\n"
		"  nodes attached to this SGSN is(are) not connected to \n"
		"  the right ATM port in this SGSN node. RNC nodes must \n"
		"  be connected to the UMTS/ATM ports. 					\n"
		"  SGSN nodes may have two possible types of ATM 		\n"
		"  connections: UMTS/ATM ports (Iu UMTS interface)		\n"
		"  and IP/ATM interface (Gn UMTS interface) .			\n"
		"  The UMTS/ATM ports are used to connect the SGSN node \n"
		"  to RNC nodes and the IP/ATM interface is used to 	\n"
		"  connect the SGSN to a GGSN node or to ATM switches 	\n"
		"  that are part of the UMTS core network.				\n"
		"  In the SGSN node the UMTS/ATM ports are identified 	\n"
		"  as:													\n"
		"	\"rnc_atm_...\"  (Modeler users)					\n"
		"	\"RNC ATM (...\" (Service Provider an IT Guru users)\n"
		"                                                      	\n"			
		"  and the IP/ATM interfaces are identified as:			\n"
		"	\"atm_...\"      (Modeler users)					\n"
		"	\"ATM (...\"     (Service Provider an IT Guru users)\n"
		"                                                      	\n"
		"SUGGESTION(S):                                        	\n"
		"  1. Check the attributes of all the attached links 	\n"
		"  that connect this SGSN node with RNC nodes. Make sure\n"
		"  that the receiver and transmitter attributes of the 	\n"
		"  link that correspond to this SGSN node are set to one\n"
		"  of the UMTS/ATM ports available. 					\n"
		"                                                      	\n"
		"EFFECT(S):                                            	\n"
		"  Simulation will stop.								\n");
	FOUT;
	}

#endif

static void
umts_gtp_invalid_ip_addr_loopback_iface_log_write (Log_Handle log_hdle)
	{
	/** This funciton will write a simulation log message that		**/
	/** informs the user of an invalid IP address in the loopback	**/
	/** interface.													**/
	FIN (umts_gtp_invalid_ip_addr_loopback_iface_log_write (Log_Handle log_hdle));

	/* Write the log entry.											*/
	op_prg_log_entry_write (log_hdle,
		"SYMPTOM(S):\n"
		"  The IP address of the loopback interface cannot be   \n"
		"  read.                                            	\n"
		"                                                      	\n"
		"CAUSE(S):                                             	\n"
		"  1. This UMTS node does not have a loopback interface	\n"
		"  configured. By default, all UMTS core nodes (GGSN, 	\n"
		"  SGSN and RNC) have one loopback interface configured	\n"
		"  which is used by the model to identify and to 	 	\n"
		"  establish the GTP tunnels. 							\n"
		"                                                      	\n"
		"SUGGESTION(S):                                        	\n"
		"  1. Create one loopback interface at the current node.\n"
		"  This can be done at the attribute:					\n"
		"   \"IP-> IP Routing Parameters-> Loopback Interfaces\"\n"
		"                                                      	\n"
		"EFFECT(S):                                            	\n"
		"  Simulation will stop.								\n");
	FOUT;
	}

#if 0

static void
umts_gtp_hlr_table_print (PrgT_String_Hash_Table	*hlr_hash_table)
    {
    List*               keys_lptr;
	UmtsT_Hlr_Record*	hlr_record;
    int                 key_idx, total_keys;
    char*               key_str;
	char				ip_addr1[256], ip_addr2[256];

    FIN (Umts_Sgsn_Hlr_Table_Print (PrgT_String_Hash_Table	*hlr_hash_table));

	keys_lptr = op_prg_list_create ();
    keys_lptr = prg_string_hash_table_keys_get (hlr_hash_table);

    total_keys = op_prg_list_size (keys_lptr);

    if (total_keys == 0)
		{
		printf ("SGSN: <Home Locator Register is empty !>\n\n");
		}
	else
		{
		printf ("Home Locator Register table\n");
		printf ("___________________________________________\n");
		printf ("|     UE IP addr     |    SGSN IP addr    |\n"); 
		printf ("___________________________________________\n"); 
		for (key_idx = 0; key_idx < total_keys; key_idx++)
			{
			key_str = (char *) op_prg_list_access (keys_lptr, key_idx);
			
			hlr_record = (UmtsT_Hlr_Record *) prg_string_hash_table_item_get (hlr_hash_table, key_str);

			ip_address_print (ip_addr1, hlr_record->ue_ip_address);
			ip_address_print (ip_addr2, hlr_record->sgsn_ip_address);
			
			printf ("| %18s | %18s |\n", ip_addr1, ip_addr2);
			}
		printf ("___________________________________________\n"); 
		}

    FOUT;
    }
#endif

static void
umts_gtp_sim_end (const char* msg1, const char* msg2, const char* msg3)
	{
	
	/** Terminates the simulation with an error message.					**/
	FIN (umts_cn_sim_end (msg1, msg2, msg3));

	op_sim_end ("Error in GTP process model:", msg1, msg2, msg3);

	FOUT;
	}



/* End of Function Block */

/* Undefine optional tracing in FIN/FOUT/FRET */
/* The FSM has its own tracing code and the other */
/* functions should not have any tracing.		  */
#undef FIN_TRACING
#define FIN_TRACING

#undef FOUTRET_TRACING
#define FOUTRET_TRACING

#if defined (__cplusplus)
extern "C" {
#endif
	void umts_gtp (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_umts_gtp_init (int * init_block_ptr);
	void _op_umts_gtp_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_umts_gtp_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_umts_gtp_alloc (VosT_Obtype, int);
	void _op_umts_gtp_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
umts_gtp (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (umts_gtp ());

		{
		/* Temporary Variables */
		int     					intrpt_type;
		int							intrpt_code;
		double						gtp_start_time = 0.0;
		UmtsT_Gtp_Tunnel_Record*	gsn_tunnel_ptr;
		UmtsT_Gtp_Pk_Fields*		gtp_header_fields_ptr;
		IpT_Dgram_Fields*			ip_header_fields_ptr;
		char						str [128];
		char						str1 [128];
		
		/* Flags used for transitions.	*/
		Boolean 	fwd_pkt_f 		= OPC_FALSE;
		Boolean		tunnel_found_f 	= OPC_FALSE;
		Boolean		send_to_udp_f 	= OPC_FALSE;
		Boolean 	timer_expired_f = OPC_FALSE;
		Boolean		start_tunnel_f 	= OPC_FALSE;
		Boolean 	rcvd_gtp_msg_f 	= OPC_FALSE;
		Boolean		send_gtp_msg_f 	= OPC_FALSE;
		Boolean 	process_pkt_f 	= OPC_FALSE;
		Boolean		to_ip_f			= OPC_FALSE;
		Boolean		to_high_layer_f		= OPC_FALSE;
		
		Ici*						pkt_iciptr;
		Ici*						intrpt_iciptr = OPC_NIL;
		Packet*						pkptr = OPC_NIL;
		Packet* 					gtp_pkptr;
		Packet* 					payload_pkptr; 
		
		IpT_Address					ip_dest_addr;
		IpT_Address					ip_src_addr;
		IpT_Address 				ue_addr = IPC_ADDR_INVALID;
		IpT_Address					rem_addr;
		IpT_Address					sgsn_ip_addr;
		
		int 						umts_qos_type;
		
		char 						teid_str [UMTSC_TEID_STR_SIZE];
		
		/* Store the information field of the GTP interface ici.	*/
		UmtsT_Gtp_Iface_Info*		ici_info_field_ptr;
		UmtsT_Gtp_Tunnel_Record*	tunnel_ptr;
		
		UmtsT_Gtp_Msg_Type			msg;
		int							hl_msg;
		
		int							local_port;
		int							rem_port;
		int 						strm;
		
		int							comm_dir;
		UmtsT_Gtp_Pk_Sig_Info* 		sign_info_ptr = OPC_NIL;
		UmtsT_Gtp_Pk_Sig_Info*  	gtp_sig_fields_ptr;
		OpT_Packet_Size				gtp_pk_size;
		
		OpT_Packet_Size				ip_pk_size;
		
		unsigned int				ptmsi;
		int							ue_index;
		int							tmp_imsi;
		/* End of Temporary Variables */


		FSM_ENTER ("umts_gtp")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (idle) enter executives **/
			FSM_STATE_ENTER_UNFORCED (0, "idle", state0_enter_exec, "umts_gtp [idle enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"umts_gtp")


			/** state (idle) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "idle", "umts_gtp [idle exit execs]")
				FSM_PROFILE_SECTION_IN ("umts_gtp [idle exit execs]", state0_exit_exec)
				{
				/* See if ODB has set a label trace for this module.   	 	*/
				if ((debug_mode) && 
					(op_prg_odb_ltrace_active ("umts") || op_prg_odb_ltrace_active ("umts_gtp")))
					ltrace_active = OPC_TRUE;
				else
					ltrace_active = OPC_FALSE;
				
				/* Obtain interrupt parameters. 							*/
				intrpt_type 	= op_intrpt_type ();
				intrpt_code 	= op_intrpt_code ();
				intrpt_iciptr 	= op_intrpt_ici ();
				
				/* Check the interrupt type.								*/
				if (intrpt_type == OPC_INTRPT_STRM)
					{
					/* This is a stream interrupt, get the stream index and	*/
					/* the arriving packet.									*/	
				    strm = op_intrpt_strm ();
					pkptr = op_pk_get (strm);	
					
					/* Get the packet's ici.								*/
					pkt_iciptr = op_pk_ici_get (pkptr);
					
					/* A packets has been received. There are three 		*/
					/* posibible senders: - higher layer (RNC or SGSN)		*/
					/*                    - UDP  							*/
					/*                    - IP (just happens at GGSN node)	*/
					if (strm == higher_layer_input_strm)
						{
						/* This is a packet delivered by the higher layer.	*/
						/* Two actions may be taken:						*/
						/* a) Encapsulate and tunnel the packet.			*/
						/* b) Directly deliver the packet to UDP (Iur). This*/
						/*    last case will be used when Iur implementation*/
						/*    is ready.										*/	
				
						/* Get the TEID from the ici information.			*/
						op_ici_attr_get (intrpt_iciptr, "information", &ici_info_field_ptr);
				
						/* Initialize the GTP message type to higher layer	*/
						/* signaling message.								*/
						msg = UmtsC_Gtp_Hl_Sig;		
						
						/* Evaluate the GTP node type of the current node.	*/
						if (gsn_node_type == UmtsC_Gtp_Rnc)
							{
							/* This is a RNC node, the communication will be*/
							/* on the uplink.								*/
							comm_dir = UmtsC_Uplink;			
							
							/* Check the message type indicated by the 		*/
							/* higher layer.								*/	
							if ((ici_info_field_ptr->msg == DATA) || (ici_info_field_ptr->msg == VOICE_SETUP) || (ici_info_field_ptr->msg == VOICE_CONNECT))
								{
								msg = UmtsC_Gtp_Data;
								
								/* Prepare the simulation information that	*/
								/* the GTP will carry.						*/
								sign_info_ptr = (UmtsT_Gtp_Pk_Sig_Info *) umts_gtp_sign_info_create_init (ici_info_field_ptr->dest_addr, ici_info_field_ptr->tos_type, UmtsC_Gtp_Not_Used);	
								}
							}
						else
							{
							/* The communication will be on the downlink.	*/			
							comm_dir = UmtsC_Downlink;
							}
				
						/* Get the packet size.								*/
						gtp_pk_size = op_pk_total_size_get (pkptr);
						gtp_start_time = -1;
						
						/* Get the corresponding tunnel key based on the 	*/
						/* information received by the higher layer.		*/
						umts_gtp_tunnel_key_get (ici_info_field_ptr->dest_addr, ici_info_field_ptr->tos_type, comm_dir, teid_str);
						
						/* Free the memory used by the information field.	*/	
						op_prg_mem_free (ici_info_field_ptr);
						
						/* Destroy the ici.									*/
						op_ici_destroy (intrpt_iciptr);
						
						/* Move to "search tunnel" state.					*/
						fwd_pkt_f = OPC_TRUE;
						}
					else if (strm == udp_input_strm)
						{
						/* This a packet comming from the UDP layer. There	*/
						/* are four posible actions:						*/
						/* a) This is a RNC node=> decapsulate and forward	*/
						/*    the packet to higher layer.					*/
						/* b) This is a GGSN node=> decapsulate and deliver	*/
						/*    the packet to IP module.						*/
						/* c) This is a SGSN node => search for the GTP-U	*/
						/*    tunnel and forward the packet through it,		*/
						/*    or if this is a signaling packet deliver it 	*/
						/*    to the SGSN module.							*/
						/* d) This is a GTP signaling message process it 	*/
						/*    locally and act accordingly.					*/
				
						/* Verify that this is a GTP packet.				*/
						op_pk_format (pkptr, str);
						if (strcmp (str, "umts_gtp") != 0)
							{
							/* Unexpected packet format received from the 	*/
							/* GTP tunnel. Report the error and stop the 	*/
							/* simulation.									*/
							op_sim_end ("UMTS GTP: Unrecognized packet format received from a GTP tunnel.", 
								"Please contact model developer", "","");
							}
					
						/* Get the time when this packet was created.		*/
						gtp_start_time = op_pk_stamp_time_get (pkptr);
					
						/* Get the packet size.								*/
						gtp_pk_size = op_pk_total_size_get (pkptr);
				
						/* Obtain the GTP statistics from the GTP header.	*/
						/* Get the GTP header.								*/
						op_pk_nfd_get (pkptr, "header", &gtp_header_fields_ptr);
				
						/* Get the GTP message type from the packet header.	*/
						msg = (UmtsT_Gtp_Msg_Type) gtp_header_fields_ptr->msg_type;		
						
						/* Get the remote address from the ici information.	*/
						op_ici_attr_get (intrpt_iciptr, "rem_addr", &rem_addr);
						
						/* Check if this is a GTP signaling message.		*/
						if (msg != UmtsC_Gtp_Data && msg != UmtsC_Gtp_Ranap_Sig && msg != UmtsC_Gtp_Hl_Sig)
							{
							/* Get GTP signaling information.				*/
							op_pk_nfd_get (pkptr, "signaling_info", &gtp_sig_fields_ptr);
							
							/* Go to decap state to destroy GTP packet, 	*/
							/* then to tunnel_mgmt to process the message.	*/
							process_pkt_f 	= OPC_TRUE;
							rcvd_gtp_msg_f = OPC_TRUE;
							}
						else
							{
							/* This GTP packet carries a data payload or 	*/
							/* higher layer signaling traffic, process it 	*/
							/* accordingly the UMTS node type the current 	*/
							/* node is.										*/	
							switch (gsn_node_type)
								{
								case UmtsC_Gtp_Ggsn:				
								
									/* Get GTP signaling information.				*/
									op_pk_nfd_get (pkptr, "signaling_info", &gtp_sig_fields_ptr);
								
									ue_addr = ip_address_copy (gtp_sig_fields_ptr->ue_addr);
									umts_qos_type = gtp_sig_fields_ptr->ue_qos;
								
									umts_gtp_tunnel_key_get (ue_addr, umts_qos_type, UmtsC_Downlink, teid_str);
									
									/* Free the memory used by the signaling*/
									/* information.							*/
									op_prg_mem_free (gtp_sig_fields_ptr);
								
									/* Decapsulate and deliver the packet 	*/
									/* to IP module.						*/
									process_pkt_f	= OPC_TRUE;
									to_ip_f 		= OPC_TRUE;		
								break;
								case UmtsC_Gtp_Sgsn:
								
									/* This is a SGSN node: a) Fwd the 		*/
									/* higher layer signaling to the SGSN 	*/
									/* module or, b) forward the data 		*/
									/* packet through the corresponding 	*/
									/* tunnel towards the GGSN node.		*/
									if (msg == UmtsC_Gtp_Ranap_Sig || msg == UmtsC_Gtp_Hl_Sig)
										{
										/* Set an emty TEID value.			*/
										strcpy(teid_str, "\0");
															
										/* If this is a signaling packet 	*/
										/* deliver it to the SGSN module.	*/								
										process_pkt_f	= OPC_TRUE;
										to_high_layer_f = OPC_TRUE;		
										
										/* Initialize the current QoS value	*/
										/* to the special value that 		*/
										/* corresponds to signaling.		*/
										umts_qos_type	=  UMTSC_QOS_SIGNALING;
										}
									else
										{
										
										/* Verify that this is a valid 		*/
										/* packet.							*/
										if (pkptr != OPC_NIL)
											{
											/* Decapsulate the GTP payload.	*/
											op_pk_nfd_get (pkptr, "data", &payload_pkptr);
					
											/* Get GTP signaling information.				*/
											op_pk_nfd_get (pkptr, "signaling_info", &sign_info_ptr);
				
											/* Read the TEID value from the GTP	*/
											/* packet.							*/
											strcpy(teid_str, gtp_header_fields_ptr->teid);
											
											ue_addr 		= ip_address_copy (sign_info_ptr->ue_addr);
											umts_qos_type 	= sign_info_ptr->ue_qos;
											
											/* Destroy the original GTP 	*/
											/* packet.						*/
											op_pk_destroy (pkptr);
					
											/* Re-assign the payload to		*/
											/* pkptr packet pointer.		*/
											pkptr = payload_pkptr;
											}
										
										/* Search for the GTP-U	tunnel and 	*/
										/* forward the packet through it.	*/ 		
										fwd_pkt_f = OPC_TRUE;
										}
								break;
								case UmtsC_Gtp_Rnc:
									/* Decapsulate and forward the packet 	*/
									/* to higher layer.						*/
									process_pkt_f	= OPC_TRUE;
									to_high_layer_f = OPC_TRUE;		
				
									/* Get GTP signaling information.				*/
									op_pk_nfd_get (pkptr, "signaling_info", &gtp_sig_fields_ptr);
								
									ue_addr = ip_address_copy (gtp_sig_fields_ptr->ue_addr);
									umts_qos_type = gtp_sig_fields_ptr->ue_qos;
				
								
									umts_gtp_tunnel_key_get (ue_addr, umts_qos_type, UmtsC_Uplink, teid_str);
									
									op_prg_mem_free (gtp_sig_fields_ptr);
								break;
								
								default:
								break;
								}
							}
						
						/* Free the memory used by the GTP packet header 	*/
						/* structure.										*/
						op_prg_mem_free (gtp_header_fields_ptr);
						}
					else
						{
						/* Packet is comming directly from IP module. This 	*/
						/* case is only valid in a GGSN node in order to 	*/
						/* perform double IP encapsulation. When a packet	*/
						/* arrives to GGSN node comming from outside the 	*/
						/* UMTS network (e.g. Internet), if the IP module 	*/
						/* of GGSN detects that the destination address 	*/
						/* belongs to any UE served in the UMTS network, 	*/
						/* then the IP module directly delivers the IP 		*/
						/* packet to the GTP layer so it can be tunneled	*/
						/* appropriately:									*/
						/*													*/
						/*   ____________________________________________	*/
						/* 	| IP | UDP | GTP | IP | TCP or UDP | PAYLOAD | 	*/
						/*   --------------------------------------------	*/
						/*  | Added to cross |  Original IP packet       |	*/
						/*  | the UMTS core  | 							 |	*/
				
						/* Access to the IP packet fields.					*/
						op_pk_nfd_access (pkptr, "fields", &ip_header_fields_ptr);
					
						/* Get the ip destination and source address.		*/
						ip_dest_addr 		= inet_ipv4_address_get (ip_header_fields_ptr->dest_addr);
						ip_src_addr	 	= inet_ipv4_address_get (ip_header_fields_ptr->src_addr);	
				
						/* Get the UMTS qos type from the IP TOS information.	*/
						/* Use destination UE to determine which logical channel to use.*/
						ptmsi = umts_gtp_ptmsi_from_ip_addr_obtain (ip_dest_addr);
						for (ue_index = 0; ue_index < global_ue_count; ue_index++)
							{
							tmp_imsi = global_ue_imsi_array [ue_index];
							if (tmp_imsi == ((int)ptmsi))
								break;
							}
						if (ue_index >= global_ue_count)
							{
							/* This should not happen.						*/
							umts_qos_type = 0;
							}
						else
							{
							umts_qos_type = umts_logical_ch_qos_get (ue_index, ip_header_fields_ptr->tos, OPC_NIL);
							if (umts_qos_type == -2)
								{
								/* ToS does not map to any logical channel.  (Should not happen.) */
								umts_qos_type = 0;
								}
							}
						
						/* Build the TEID value from the UE's IP address 	*/
						/* (IP destination address) + QoS + Comm dir.		*/
						umts_gtp_tunnel_key_get (ip_dest_addr, umts_qos_type, UmtsC_Downlink, teid_str);
				
						msg = UmtsC_Gtp_Data;		
				
						sign_info_ptr = (UmtsT_Gtp_Pk_Sig_Info *) umts_gtp_sign_info_create_init (ip_dest_addr, umts_qos_type, UmtsC_Gtp_Not_Used);	
						
						/* Get the packet size.								*/
						gtp_pk_size = op_pk_total_size_get (pkptr);
						gtp_start_time = -1;
				
						/* Go to "tunnel search" state.						*/
						fwd_pkt_f = OPC_TRUE;
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (idle) transition processing **/
			FSM_PROFILE_SECTION_IN ("umts_gtp [idle trans conditions]", state0_trans_conds)
			FSM_INIT_COND (FWD_PKT)
			FSM_TEST_COND (SEND_TO_UDP)
			FSM_TEST_COND (TIMER_EXPIRED || REM_MSG)
			FSM_TEST_COND (PROCESS_PKT)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("idle")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 4, state4_enter_exec, ;, "FWD_PKT", "", "idle", "tunnel search", "tr_78", "umts_gtp [idle -> tunnel search : FWD_PKT / ]")
				FSM_CASE_TRANSIT (1, 9, state9_enter_exec, ;, "SEND_TO_UDP", "", "idle", "to udp", "tr_75", "umts_gtp [idle -> to udp : SEND_TO_UDP / ]")
				FSM_CASE_TRANSIT (2, 7, state7_enter_exec, ;, "TIMER_EXPIRED || REM_MSG", "", "idle", "tunnel mgmt", "tr_79", "umts_gtp [idle -> tunnel mgmt : TIMER_EXPIRED || REM_MSG / ]")
				FSM_CASE_TRANSIT (3, 5, state5_enter_exec, ;, "PROCESS_PKT", "", "idle", "decap", "tr_68", "umts_gtp [idle -> decap : PROCESS_PKT / ]")
				FSM_CASE_TRANSIT (4, 0, state0_enter_exec, ;, "default", "", "idle", "idle", "tr_140", "umts_gtp [idle -> idle : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (init1) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "init1", state1_enter_exec, "umts_gtp [init1 enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_gtp [init1 enter execs]", state1_enter_exec)
				{
				
				gtp_proc_delay = 0.0;
					
				/* See if ODB has set a label trace for this module.   	*/
				if (debug_mode && (op_prg_odb_ltrace_active ("umts") || op_prg_odb_ltrace_active ("umts_gtp")))
					ltrace_active = OPC_TRUE;
				else
					ltrace_active = OPC_FALSE;
				
				/* Initialize state variables. 							*/
				umts_gtp_init_sv();
				
				/* Register process information.						*/
				umts_gtp_process_register ();
				
				/* Schedule a self interrupt to indicate the end of the	*/
				/* initialization phase.								*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"umts_gtp")


			/** state (init1) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "init1", "umts_gtp [init1 exit execs]")


			/** state (init1) transition processing **/
			FSM_PROFILE_SECTION_IN ("umts_gtp [init1 trans conditions]", state1_trans_conds)
			FSM_INIT_COND (SELF_NOTIF)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("init1")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 11, state11_enter_exec, ;, "SELF_NOTIF", "", "init1", "init_before_ip1", "tr_21", "umts_gtp [init1 -> init_before_ip1 : SELF_NOTIF / ]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, ;, "default", "", "init1", "init1", "tr_26", "umts_gtp [init1 -> init1 : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (init2) enter executives **/
			FSM_STATE_ENTER_UNFORCED (2, "init2", state2_enter_exec, "umts_gtp [init2 enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_gtp [init2 enter execs]", state2_enter_exec)
				{
				/* Schedule a self interrupt to indicate the end of the	*/
				/* initialization phase.								*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (5,"umts_gtp")


			/** state (init2) exit executives **/
			FSM_STATE_EXIT_UNFORCED (2, "init2", "umts_gtp [init2 exit execs]")
				FSM_PROFILE_SECTION_IN ("umts_gtp [init2 exit execs]", state2_exit_exec)
				{
				/* Get the higher layer module objid and the stream 	*/
				/* indexes connecting GTP module with it. Also Iu domain*/
				/* id is read and advertised. This operation will be 	*/
				/* performed only in RNC and SGSN nodes.				*/
				if (gsn_node_type != UmtsC_Gtp_Ggsn)
					umts_gtp_higher_layer_info_get ();
				
				/* Get the loopback interface IP address. The loopback 	*/
				/* IP address will be used as the destination address 	*/
				/* for GTP tunnels comming to this node.				*/
				gsn_node_addr = (IpT_Address) umts_gtp_virtual_template_ip_addr_get ();
				
				/* If the IP address of the loopback interface cannot be*/
				/* read, stop the simulation.							*/
				if (ip_address_equal (IPC_ADDR_INVALID, gsn_node_addr))
					{
					/* If the loopback interface returns an invalid IP 	*/
					/* address, it means that there is no loopback 		*/
					/* interface configured in the current UMTS node.	*/
					/* All UMTS core network nodes (GGSN, SGSN, and RNC)*/
					/* must have one loopback interface. If it does not	*/
					/* exist inform the user about it and stop the 		*/
					/* simulation. Notice that by default all UMTS core	*/
					/* nodes have such a interface, so if this case 	*/
					/* happens is because the loopback interface was 	*/
					/* accidentaly removed, or this is a customized 	*/
					/* UMTS node model.									*/
					umts_gtp_invalid_ip_addr_loopback_iface_log_write (log_handle);
					
					/* Stop the simulation.								*/
					umts_gtp_sim_end ("The IP address of the loopback interface cannot be read.", 
							"Simulation will stop, please see simulation log for details.", OPC_NIL);
					}
					
				/* Advertise the IP address of this GTP entity in the	*/
				/* process registery that will be queried by the 		*/
				/* neighbor modules.									*/
				oms_pr_attr_set (process_record_handle, "gsn_address", OMSC_PR_NUMBER, (double)gsn_node_addr, OPC_NIL);
				
				
				
				}
				FSM_PROFILE_SECTION_OUT (state2_exit_exec)


			/** state (init2) transition processing **/
			FSM_TRANSIT_FORCE (3, state3_enter_exec, ;, "default", "", "init2", "init3", "tr_31", "umts_gtp [init2 -> init3 : default / ]")
				/*---------------------------------------------------------*/



			/** state (init3) enter executives **/
			FSM_STATE_ENTER_UNFORCED (3, "init3", state3_enter_exec, "umts_gtp [init3 enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_gtp [init3 enter execs]", state3_enter_exec)
				{
				/* Schedule a self interrupt to indicate the end of the	*/
				/* initialization phase.								*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (7,"umts_gtp")


			/** state (init3) exit executives **/
			FSM_STATE_EXIT_UNFORCED (3, "init3", "umts_gtp [init3 exit execs]")
				FSM_PROFILE_SECTION_IN ("umts_gtp [init3 exit execs]", state3_exit_exec)
				{
				/* See if ODB has set a label trace for this module.   	 	*/
				if ((debug_mode) && 
					(op_prg_odb_ltrace_active ("umts") || op_prg_odb_ltrace_active ("umts_gtp")))
					ltrace_active = OPC_TRUE;
				else
					ltrace_active = OPC_FALSE;
				
				/* Now that the IP addresses have been read and the 	*/
				/* corresponding Iu or GSN domain are known we can 		*/
				/* initialize the signaling GTP tunnels.				*/
				/* This initialization process must be done selectively	*/
				/* depending on the UMTS node where this GTP module is 	*/
				/* located (RNC, SGSN or GGSN).							*/
				/* Check if this is a RNC or SGSN node.					*/
				if ((gsn_node_type == UmtsC_Gtp_Rnc) || 
					(gsn_node_type == UmtsC_Gtp_Sgsn))
					{
					/* Get the GTP module parameters.					*/
					umts_gtp_params_discovery ();
				
					/* Set tunnels between SGSN and RNCs. Altough there	*/
					/* is no GTP-C protocol for Iu interface (RANAP 	*/
					/* should take care of this), for simulation 		*/
					/* purposes we need to keep information in the GTP 	*/
					/* module about the GTP-U entities at the RNC and 	*/
					/* SGSN nodes.										*/
					umts_gtp_gsn_to_rnc_tunnel_setup ();
					}
				
				/* Check if this is a GGSN or SGSN node.				*/
				if ((gsn_node_type == UmtsC_Gtp_Ggsn) || 
					(gsn_node_type == UmtsC_Gtp_Sgsn))
					{
					/* Setup the GTP signaling tunnels over the UMTS 	*/
					/* Gn interface. Tunnels between SGSN and GGSN nodes*/
					/* are configured here.								*/		
					umts_gtp_gsn_to_gsn_tunnel_setup ();
					}
				}
				FSM_PROFILE_SECTION_OUT (state3_exit_exec)


			/** state (init3) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "init3", "idle", "tr_32", "umts_gtp [init3 -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (tunnel search) enter executives **/
			FSM_STATE_ENTER_FORCED (4, "tunnel search", state4_enter_exec, "umts_gtp [tunnel search enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_gtp [tunnel search enter execs]", state4_enter_exec)
				{
				/* Search for existing tunnels based on the TEID value.	*/
				/* TEID is read previously from the GTP header. For IP 	*/
				/* packets entering to the UMTS network through a GGSN 	*/
				/* node, the TEID value is computed based on the 		*/
				/* destination UE IP address (IP address + QoS + DIR).	*/
				/* Where DIR is the communication direction (0 for 		*/
				/* downlink and 1 for uplink.							*/
				if ((tunnel_ptr = (UmtsT_Gtp_Tunnel_Record*) umts_gtp_tunnel_find_from_teid (teid_str)) != OPC_NIL)
					{
					if (tunnel_ptr->active == OPC_TRUE)
						{
						tunnel_found_f = OPC_TRUE;
						
						/* Write the incomming traffic statistics, 		*/
						/* check the communication direction 			*/
						/* (uplink/downlink).							*/
						if (tunnel_ptr->comm_dir == UmtsC_Uplink)
							{
							/* Update uplink traffic statistics.		*/	
							umts_gtp_incomming_uplink_stats_update (gtp_pk_size, gtp_start_time);
							}
						else
							{
							/* Update downlink traffic statistics.		*/	
							umts_gtp_incomming_downlink_stats_update (gtp_pk_size, gtp_start_time, GTP_INVALID_CN_ID);
							}
						}
					else
						{
						/* If the tunnel was created but it is inactive,*/
						/* buffer the arriving packet if the tunnel is	*/
						/* not in standby mode.							*/
						if (tunnel_ptr->standby == OPC_FALSE)
							{
							/* When tunnel is inactive but not in 		*/
							/* standby mode, it means that RNC is in	*/
							/* process of reserving resources for the	*/
							/* channel associated with this tunnel. 	*/
							/* Then packets must be enqueued in the 	*/
							/* buffer while the tunnel is activated.	*/
							if (pkptr != OPC_NIL)
								oms_buffer_enqueue (tunnel_ptr->tx_buffer, pkptr, OPC_NIL, op_sim_time ());
							}
						else
							{
				
							if (gsn_node_type == UmtsC_Gtp_Sgsn)
								{
								/* If this tunnel is in standby mode and*/
								/* this is a SGSN node, store the packet*/
								/* and notify SGSN (RANAP) that a RAB is*/
								/* needed.								*/
								start_tunnel_f = OPC_TRUE;
				
								/* When tunnel is inactive but not in 	*/
								/* standby mode, it means that RNC is in*/
								/* process of reserving resources for 	*/
								/* the channel associated with this 	*/
								/* tunnel. Then packets must be enqueued*/
								/* in the buffer while the tunnel is 	*/
								/* activated.							*/
								if (pkptr != OPC_NIL)
									oms_buffer_enqueue (tunnel_ptr->tx_buffer, pkptr, OPC_NIL, op_sim_time ());
								}
							else
								{
								/* The tunnel is in standby mode and 	*/
								/* this is not a SGSN node: destroy the	*/
								/* packet. When the tunnel is in 		*/
								/* standby mode the channel associated 	*/
								/* with it has been released.			*/
								if (pkptr != OPC_NIL)
									op_pk_destroy (pkptr);
								}			
							}
				
						/* Since the packet has been enqueued or		*/
						/* destroyed, deallocate the GTP signaling 		*/
						/* information that	came with it. Make sure the	*/
						/* memory was previously allocated.				*/
						if (sign_info_ptr != OPC_NIL)
							op_prg_mem_free (sign_info_ptr);
						}
					}
				else
					{
					/* This packet will not be forwarded immedaiately. 	*/
					/* Destroy the GTP information that cam with it.	*/
					if (sign_info_ptr != OPC_NIL)
						op_prg_mem_free (sign_info_ptr);
				
					if (gsn_node_type == UmtsC_Gtp_Ggsn)
						start_tunnel_f = OPC_TRUE;
					else
						{
						/* No tunnel found for the given TEID and no 	*/
						/* tunnel can be started since this is not a	*/
						/* GGSN node. Destroy the packet and go back to	*/
						/* the IDLE state.								*/
						if (pkptr != OPC_NIL)
							op_pk_destroy (pkptr);
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** state (tunnel search) exit executives **/
			FSM_STATE_EXIT_FORCED (4, "tunnel search", "umts_gtp [tunnel search exit execs]")


			/** state (tunnel search) transition processing **/
			FSM_PROFILE_SECTION_IN ("umts_gtp [tunnel search trans conditions]", state4_trans_conds)
			FSM_INIT_COND (TUNNEL_FOUND)
			FSM_TEST_COND (START_TUNNEL)
			FSM_TEST_COND (TUNNEL_ERROR)
			FSM_TEST_LOGIC ("tunnel search")
			FSM_PROFILE_SECTION_OUT (state4_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 8, state8_enter_exec, ;, "TUNNEL_FOUND", "", "tunnel search", "gtp encap", "tr_74", "umts_gtp [tunnel search -> gtp encap : TUNNEL_FOUND / ]")
				FSM_CASE_TRANSIT (1, 7, state7_enter_exec, ;, "START_TUNNEL", "", "tunnel search", "tunnel mgmt", "tr_118", "umts_gtp [tunnel search -> tunnel mgmt : START_TUNNEL / ]")
				FSM_CASE_TRANSIT (2, 0, state0_enter_exec, ;, "TUNNEL_ERROR", "", "tunnel search", "idle", "tr_129", "umts_gtp [tunnel search -> idle : TUNNEL_ERROR / ]")
				}
				/*---------------------------------------------------------*/



			/** state (decap) enter executives **/
			FSM_STATE_ENTER_FORCED (5, "decap", state5_enter_exec, "umts_gtp [decap enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_gtp [decap enter execs]", state5_enter_exec)
				{
				/* Decapsulate the GTP payload and destroy the GTP packet.	*/
				op_pk_nfd_get (pkptr, "data", &payload_pkptr);
				op_pk_destroy (pkptr);
				
				/* If this is a data packet being forwarded to higher layers*/
				/* or IP layer (applied to RNC and GGSN), make sure that a	*/
				/* corresponding GTP tunnel exists in this node, otherwise	*/
				/* destroy the packet.										*/
				if ((msg == UmtsC_Gtp_Data) && 
					(!umts_gtp_tunnel_exists (teid_str)))
					{
					/* A corresponding GTP tunnel does not exists anymore	*/
					/* for this packet, destroy it. This could happen to GTP*/
					/* traffic for which its tunnel was destroyed due to a	*/
					/* release operation performed by higher layers while 	*/
					/* the packets were still flowing in the core network.	*/
					op_pk_destroy (payload_pkptr);
				
					/* Return to idle state.								*/
					to_ip_f 		= OPC_FALSE;		
					to_high_layer_f = OPC_FALSE;		
					tunnel_found_f 	= OPC_FALSE;
					
					/* Ltrace message for ODB.								*/
					if (ltrace_active)
						{
						sprintf (str1, "GTP(%s): No destination tunnel located. Destroying packet", gsn_node_type_str);
						op_prg_odb_print_major (str1, OPC_NIL);
						}
					}
				else
					{
					/* The tunnel was found, forward the packet.			*/
					tunnel_found_f = OPC_TRUE; 
					
					if (!rcvd_gtp_msg_f)
						{
						/* Get the payload packet size.						*/
						ip_pk_size = op_pk_total_size_get (payload_pkptr);
						
						/* Write the incomming traffic statistics, check 	*/
						/* the communication direction (uplink/downlink). 	*/
						/* Notice that in this case the packet is going in 	*/
						/* an opposite direction than the one specified in	*/
						/* the tunnel found. This is because the packet has	*/
						/* reached either a RNC or a GGSN node, then there	*/
						/* is just one tunnel stored in this nodes and it 	*/
						/* is pointing to the SGSN node	(uplink for RNC and	*/
						/* downlink for GGSN). 								*/
						if (gsn_node_type != UmtsC_Gtp_Rnc)
							{
							/* Update the incomming traffic using the GTP	*/
							/* frame size.									*/
							umts_gtp_incomming_uplink_stats_update (gtp_pk_size, gtp_start_time);
						
							/* This packet has reached a GGSN node and the 	*/
							/* original IP packet sent by the UE is about 	*/
							/* to be passed to the Ip module, record this 	*/
							/* packet as outgoing uplink traffic.			*/
							umts_gtp_outgoing_uplink_stats_update (ip_pk_size, rem_addr);		
							}
						else
							{
							/* Update the incomming traffic using the GTP 	*/
							/* frame size.									*/
							umts_gtp_incomming_downlink_stats_update (gtp_pk_size, gtp_start_time, rem_addr);
						
							/* This packet has reached a RNC node and the 	*/
							/* original IP packet is about to be passed to 	*/
							/* the RNC module to be delivery to the 		*/
							/* destination UE. Record this packet as 		*/
							/* outgoing downlink traffic.					*/
							umts_gtp_outgoing_downlink_stats_update (ip_pk_size);		
							}
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** state (decap) exit executives **/
			FSM_STATE_EXIT_FORCED (5, "decap", "umts_gtp [decap exit execs]")


			/** state (decap) transition processing **/
			FSM_PROFILE_SECTION_IN ("umts_gtp [decap trans conditions]", state5_trans_conds)
			FSM_INIT_COND (RCVD_GTP_MSG)
			FSM_TEST_COND (TO_HIGH_LAYER)
			FSM_TEST_COND (TO_IP)
			FSM_TEST_COND (!TUNNEL_FOUND)
			FSM_TEST_LOGIC ("decap")
			FSM_PROFILE_SECTION_OUT (state5_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 7, state7_enter_exec, ;, "RCVD_GTP_MSG", "", "decap", "tunnel mgmt", "tr_73", "umts_gtp [decap -> tunnel mgmt : RCVD_GTP_MSG / ]")
				FSM_CASE_TRANSIT (1, 6, state6_enter_exec, ;, "TO_HIGH_LAYER", "", "decap", "to high", "tr_71", "umts_gtp [decap -> to high : TO_HIGH_LAYER / ]")
				FSM_CASE_TRANSIT (2, 10, state10_enter_exec, ;, "TO_IP", "", "decap", "to ip", "tr_72", "umts_gtp [decap -> to ip : TO_IP / ]")
				FSM_CASE_TRANSIT (3, 0, state0_enter_exec, ;, "!TUNNEL_FOUND", "", "decap", "idle", "tr_141", "umts_gtp [decap -> idle : !TUNNEL_FOUND / ]")
				}
				/*---------------------------------------------------------*/



			/** state (to high) enter executives **/
			FSM_STATE_ENTER_FORCED (6, "to high", state6_enter_exec, "umts_gtp [to high enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_gtp [to high enter execs]", state6_enter_exec)
				{
				/* Create and install the ici that will be attached to the stream 	*/
				/* interrupt associated with this packet delivery.					*/
				umts_gtp_support_iface_ici_create_install (rem_addr, ue_addr, umts_qos_type, -1);
				
				/* Send the packet to the higherl layer.							*/
				op_pk_send (payload_pkptr, higher_layer_output_strm);
				
				/* Uninstall the ici.												*/
				op_ici_install (OPC_NIL);
				}
				FSM_PROFILE_SECTION_OUT (state6_enter_exec)

			/** state (to high) exit executives **/
			FSM_STATE_EXIT_FORCED (6, "to high", "umts_gtp [to high exit execs]")


			/** state (to high) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "to high", "idle", "tr_77", "umts_gtp [to high -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (tunnel mgmt) enter executives **/
			FSM_STATE_ENTER_FORCED (7, "tunnel mgmt", state7_enter_exec, "umts_gtp [tunnel mgmt enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_gtp [tunnel mgmt enter execs]", state7_enter_exec)
				{
				/* This states handles GTP-C messages: all signaling related to */
				/* the creation, deletion and maintenance of the GTP tunnels. 	*/
				/* First check if a remote message has been received from high	*/
				/* layer.														*/
				if (REM_MSG)
					{
					/* Get the message sent by high layer.						*/
					op_ici_attr_get (intrpt_iciptr, "msg"	, &hl_msg);
				
					/* When the messages evaluated next arrives from higher 	*/
					/* layers GTP will start a signaling procedure (e.g. Create	*/
					/* Pdp Context request). Then all this messages will cause 	*/
					/* GTP to send a signaling message to the pier GTP entity 	*/
					/* in the serving GGSN node. The rest of the messages will 	*/
					/* affect the status of the GTP tunnels kept in this GTP 	*/
					/* moodule and won't cause any packet transmission, then 	*/
					/* those will be processed in the function 					*/
					/* umts_gtp_process_msg_from_hl () (else statement).		*/	
					if ((hl_msg == UMTSC_GTP_CMD_CREATE_PDP_REQ) || 
						(hl_msg == UMTSC_GTP_CMD_DEL_PDP_REQ))
						{
						/* Get the qos_type and UE address forom the ici.		*/
						op_ici_attr_get (intrpt_iciptr, "qos_type"	, &umts_qos_type);
						op_ici_attr_get (intrpt_iciptr, "address"	, &ue_addr);
						
						/* Check if the PDP request indicates creation or 		*/
						/* deletion.											*/
						if (hl_msg == UMTSC_GTP_CMD_CREATE_PDP_REQ)
							{
							/* Create a GTP-U tunnel and set it in standaby 	*/
							/* mode. The tunnel will be activated once the 		*/
							/* create PDP context response is received back 	*/
							/* from the GGSN node.								*/
							umts_gtp_gsn_tunnel_create (ue_addr, apn_ggsn_array [UMTSC_GTP_SERVING_GGSN_INDEX], umts_qos_type, OPC_NIL, OPC_FALSE, UmtsC_Uplink);
				
							/* Set the GTP signaling message that will be sent 	*/
							/* to the GGSN node.								*/
							msg = UmtsC_Gtp_Create_Pdp_Context_Request;
							}
						else
							{
							/* Destroy the GTP tunnel that corresponds to the 	*/
							/* Iu interface (Downlink), then all downlink PDUs 	*/
							/* comming from GGSN will no longer be forwarded to */
							/* the RNC.	The GTP tunnel that corresponds to the	*/
							/* Gn interface (Uplink) will be removed once the 	*/
							/* delete pdp context response message is received	*/
							/* back from the GGSN.								*/
							umts_gtp_gsn_tunnel_remove (ue_addr, umts_qos_type, UmtsC_Downlink);
							
							/* Set the GTP signaling message that will be sent 	*/
							/* to the GGSN node.								*/
							msg = UmtsC_Gtp_Delete_Pdp_Context_Request;
							}
				
						/* Obtain the TEID key for the corresponding signaling	*/
						/* tunnel.												*/
						umts_gtp_tunnel_key_get (apn_ggsn_array [UMTSC_GTP_SERVING_GGSN_INDEX], UMTSC_QOS_0, UmtsC_Uplink, teid_str);
						
						/* Locate the signaling tunnel to the serving GGSN node.*/
						/* This is needed in order to send the signaling		*/
						/* message.												*/
						if ((tunnel_ptr = ( UmtsT_Gtp_Tunnel_Record *) umts_gtp_tunnel_find_from_teid (teid_str)) != OPC_NIL)
							{
							/* Check the current status of the tunnel.			*/
							if (tunnel_ptr->active == OPC_TRUE)
								{
								/* Tunnel were found and it is active.			*/
								tunnel_found_f = OPC_TRUE;
				
								/* Preapare the signaling information.			*/
								sign_info_ptr = (UmtsT_Gtp_Pk_Sig_Info *) umts_gtp_sign_info_create_init (ue_addr, umts_qos_type, UmtsC_Gtp_Not_Used);	
				
								/* No packet wil be encapsulated in this GTP 	*/
								/* message.										*/
								pkptr = OPC_NIL;	
								
								/* Communication will be uplink.				*/
								comm_dir = UmtsC_Uplink;
								
								/* Move to gtp_encap state.						*/
								send_gtp_msg_f = OPC_TRUE;	
								}
							else
								{
								/* Error no signaling tunnel available to 		*/
								/* complte the higher layer command.			*/
								send_gtp_msg_f = OPC_FALSE;	
								}
							}
						}
					else 
						{
						/* Process the rest of the higher layer messages 		*/
						/* separately.											*/
						umts_gtp_process_msg_from_hl (hl_msg, intrpt_iciptr);
						}
					
					/* Destroy the ici.											*/
					if (intrpt_iciptr != OPC_NIL)
						op_ici_destroy (intrpt_iciptr);
					}
				else if (start_tunnel_f)
					{
					/* Check if this is a GGSN or a SGSN node.					*/
					if (gsn_node_type == UmtsC_Gtp_Ggsn)
						{
						/* No tunnel found, start a new PDP context. First 		*/
						/* search for the SGSN node address, services the 		*/
						/* destination UE. This can be found in the Home 		*/
						/* Register Locator.									*/
						if ((sgsn_ip_addr = umts_gtp_hlr_entry_find (ip_dest_addr)) != IPC_ADDR_INVALID)
							{
							/* SGSN located. Start PDP context. 				*/
							umts_gtp_send_req (pkptr, ip_dest_addr, umts_qos_type, sgsn_ip_addr, UmtsC_Gtp_Pdu_Notification_Request);
							}
						else
							{
							/* Error: the UE with ip_dest_addr is not 			*/
							/* registered in the HLR.							*/
							}
						}
					else if (gsn_node_type == UmtsC_Gtp_Sgsn)
						{
						/* If this is a SGSN node send a message to SGSN (RANAP)*/
						/* in order to initiate a RAB setup procedure.			*/
						umts_gtp_to_sgsn_msg_send (UMTSC_GTP_CMD_RANAP_RAB_START, UMTSC_GTP_NOT_USED, ue_addr, umts_qos_type);				
						}
					}
				else
					{
					/* Check the GSN node type.					 				*/
					if (gsn_node_type == UmtsC_Gtp_Ggsn)
						{
						/* Update the incomming traffic using the GTP frame		*/
						/* size.												*/
						umts_gtp_incomming_uplink_stats_update (gtp_pk_size, gtp_start_time);
						}
					else
						{
						/* Update the incomming traffic using the GTP frame		*/
						/* size.												*/
						umts_gtp_incomming_downlink_stats_update (gtp_pk_size, gtp_start_time, gtp_sig_fields_ptr->gsn_source_addr);
						}
					
					/* A GTP message has been received, identify the message 	*/
					/* and act accordingly.										*/
					/* Check the type of GTP tunneling message.					*/
					switch (msg)
						{
						case UmtsC_Gtp_Create_Pdp_Context_Request:
							/* If this is a GGSN node a response will be sent	*/
							/* to the requesting SGSN.							*/
							if (gsn_node_type == UmtsC_Gtp_Ggsn)
								{
								/* Create the tunnel for this UE address + qos	*/
								/* and send a PDP response back to the source	*/
								/* GSN node. 									*/
								umts_gtp_pdp_req_process (gtp_sig_fields_ptr->ue_addr, gtp_sig_fields_ptr->ue_qos, gtp_sig_fields_ptr->gsn_source_addr);
								}
							else
								{
								/* Error: this message cannot be received by a 	*/
								/* node other than a GGSN.						*/
								}
						break;
				  
						case UmtsC_Gtp_Create_Pdp_Context_Response:
							/* Locate the GTP data tunnel record that 			*/
							/* corresponds to the information provided in this	*/
							/* PDP context response.							*/
							gsn_tunnel_ptr = (UmtsT_Gtp_Tunnel_Record *) umts_gtp_tunnel_find (gtp_sig_fields_ptr->ue_addr, gtp_sig_fields_ptr->ue_qos, UmtsC_Uplink);	  
				
							/* Activate the GTP tunnel status.					*/
							gsn_tunnel_ptr->active = OPC_TRUE;
				  
							/* Check the GSN node type.					 		*/
							if (gsn_node_type == UmtsC_Gtp_Sgsn)
								{
								/* Deliver the packet directly to the SGSN 		*/
								/* module.										*/
								umts_gtp_to_sgsn_msg_send (GTP_RESPONSE, gtp_sig_fields_ptr->cause,gtp_sig_fields_ptr->ue_addr, gtp_sig_fields_ptr->ue_qos);				
						
								/* Check the cause sent in the response.		*/
								if (gtp_sig_fields_ptr->cause != UmtsC_Gtp_Request_Accepted)
									{
									/* The creation of a PDP context was 		*/
									/* remove the tunnel record.				*/
									umts_gtp_gsn_tunnel_remove (gtp_sig_fields_ptr->ue_addr, gtp_sig_fields_ptr->ue_qos, UmtsC_Uplink);
									}
								}
							else
								{
								/* Invalid GTP message received at a non-SGSN 	*/
								/* node.										*/
								}
						break;
					
						case UmtsC_Gtp_Delete_Pdp_Context_Request:
							/* If this is a GGSN node a response will be sent 	*/
							/* to the requesting SGSN.							*/
							if (gsn_node_type == UmtsC_Gtp_Ggsn)
								{
								/* Remove the tunnel for this UE address + qos	*/
								/* and send a PDP response back to the source	*/
								/* GSN node. 									*/
								umts_gtp_send_del_pdp_res (gtp_sig_fields_ptr->ue_addr, gtp_sig_fields_ptr->ue_qos, gtp_sig_fields_ptr->gsn_source_addr);
								}
						break;
				
						case UmtsC_Gtp_Delete_Pdp_Context_Response:
				  			/* Remove the corresponding GTP tunnel.				*/
							umts_gtp_gsn_tunnel_remove (gtp_sig_fields_ptr->ue_addr, gtp_sig_fields_ptr->ue_qos, UmtsC_Uplink);
						break;
					
						case UmtsC_Gtp_Pdu_Notification_Request:
							/* Send the PDU notification response to GGSN, and	*/
							/* send the Pdu notification request to the SGSN 	*/
							/* module in this same SGSN node.					*/
							umts_gtp_send_pdu_notification_res (gtp_sig_fields_ptr->ue_addr, gtp_sig_fields_ptr->ue_qos, gtp_sig_fields_ptr->gsn_source_addr);
				
							/* Send a message to the SGSN module.				*/	
							umts_gtp_to_sgsn_msg_send (GTP_REQUEST, gtp_sig_fields_ptr->cause,gtp_sig_fields_ptr->ue_addr, gtp_sig_fields_ptr->ue_qos);				
						break;  
					 
						case UmtsC_Gtp_Pdu_Notification_Response:
							/* Stop signaling timer for this tunnel. Not 		*/
							/* implemented.										*/ 
						break;
						
						default:
						break;
						}	
						/* Free the memory used by the signaling information.	*/
						op_prg_mem_free (gtp_sig_fields_ptr);
					}
				
				
				
				}
				FSM_PROFILE_SECTION_OUT (state7_enter_exec)

			/** state (tunnel mgmt) exit executives **/
			FSM_STATE_EXIT_FORCED (7, "tunnel mgmt", "umts_gtp [tunnel mgmt exit execs]")


			/** state (tunnel mgmt) transition processing **/
			FSM_PROFILE_SECTION_IN ("umts_gtp [tunnel mgmt trans conditions]", state7_trans_conds)
			FSM_INIT_COND (SEND_GTP_MSG)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("tunnel mgmt")
			FSM_PROFILE_SECTION_OUT (state7_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 8, state8_enter_exec, ;, "SEND_GTP_MSG", "", "tunnel mgmt", "gtp encap", "tr_76", "umts_gtp [tunnel mgmt -> gtp encap : SEND_GTP_MSG / ]")
				FSM_CASE_TRANSIT (1, 0, state0_enter_exec, ;, "default", "", "tunnel mgmt", "idle", "tr_80", "umts_gtp [tunnel mgmt -> idle : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (gtp encap) enter executives **/
			FSM_STATE_ENTER_FORCED (8, "gtp encap", state8_enter_exec, "umts_gtp [gtp encap enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_gtp [gtp encap enter execs]", state8_enter_exec)
				{
				/* If this is a packet comming from a GTP tunnel	*/
				/* forward it through the second corresponding GTP	*/
				/* tunnel (SGSN case). Or encapsulate the incomming	*/
				/* packet into a new GTP packet and if a tunnel is 	*/
				/* ready send the packet. 							*/
				
				/* Select the UDP port based on the message carried	*/
				/* by GTP.											*/	
				if (msg == UmtsC_Gtp_Data)
					{
					/* For data packets the GTP user part UDP port	*/
					/* is used.										*/
					local_port = rem_port = GTP_U_UDP_LOCAL_PORT;
					}
				else
					{
					/* For control packets the GTP control part UDP	*/
					/* port is used.								*/
					local_port = rem_port = GTP_C_UDP_LOCAL_PORT;	
					
					/* If has not been done, create the simulation 	*/
					/* information that will be attached to the GTP */
					/* packet.										*/
					if ((gsn_node_type == UmtsC_Gtp_Sgsn) && 
						(comm_dir == UmtsC_Downlink))
						{
						/* This case may happen in a SGSN node 		*/
						/* during downlink transmissions.			*/
						sign_info_ptr = (UmtsT_Gtp_Pk_Sig_Info *) umts_gtp_sign_info_create_init (tunnel_ptr->dest_ip_address, tunnel_ptr->tos, UmtsC_Gtp_Not_Used);	
						}
					}
				
				/* Create a the GTP packet that will be sent through*/
				/* the tunnel.										*/
				gtp_pkptr = (Packet *) umts_gtp_encapsulate (pkptr, msg, sign_info_ptr, tunnel_ptr->teid);
				
				/* Indicate the source (this node's address) and 	*/
				/* destination (tunnel end point address) IP 		*/
				/* addresses that will be passed to UDP.			*/
				ip_src_addr = ip_address_copy (gsn_node_addr);
				ip_dest_addr = ip_address_copy(tunnel_ptr->end_point_ip_address);
				comm_dir = tunnel_ptr->comm_dir;
				}
				FSM_PROFILE_SECTION_OUT (state8_enter_exec)

			/** state (gtp encap) exit executives **/
			FSM_STATE_EXIT_FORCED (8, "gtp encap", "umts_gtp [gtp encap exit execs]")


			/** state (gtp encap) transition processing **/
			FSM_TRANSIT_FORCE (9, state9_enter_exec, ;, "default", "", "gtp encap", "to udp", "tr_82", "umts_gtp [gtp encap -> to udp : default / ]")
				/*---------------------------------------------------------*/



			/** state (to udp) enter executives **/
			FSM_STATE_ENTER_FORCED (9, "to udp", state9_enter_exec, "umts_gtp [to udp enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_gtp [to udp enter execs]", state9_enter_exec)
				{
				/* Forward packets to UDP layer.	*/
				umts_gtp_udp_pk_send_schedule (gtp_pkptr, local_port, rem_port, ip_src_addr, ip_dest_addr, comm_dir);
				}
				FSM_PROFILE_SECTION_OUT (state9_enter_exec)

			/** state (to udp) exit executives **/
			FSM_STATE_EXIT_FORCED (9, "to udp", "umts_gtp [to udp exit execs]")


			/** state (to udp) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "to udp", "idle", "tr_81", "umts_gtp [to udp -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (to ip) enter executives **/
			FSM_STATE_ENTER_FORCED (10, "to ip", state10_enter_exec, "umts_gtp [to ip enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_gtp [to ip enter execs]", state10_enter_exec)
				{
				/* Deliver the IP packet originally sent by a UE, 	*/
				/* to the IP module. The stream number must 		*/
				/* correspond to the IP input strm index comming 	*/
				/* from the ip_encap module.						*/
				op_pk_deliver (payload_pkptr, ip_module_objid, UMTSC_GTP_IP_STRM_INDEX);
				}
				FSM_PROFILE_SECTION_OUT (state10_enter_exec)

			/** state (to ip) exit executives **/
			FSM_STATE_EXIT_FORCED (10, "to ip", "umts_gtp [to ip exit execs]")


			/** state (to ip) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "to ip", "idle", "tr_83", "umts_gtp [to ip -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (init_before_ip1) enter executives **/
			FSM_STATE_ENTER_UNFORCED (11, "init_before_ip1", state11_enter_exec, "umts_gtp [init_before_ip1 enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_gtp [init_before_ip1 enter execs]", state11_enter_exec)
				{
				/* Initial UDP setup. Create GTP UDP receiver ports and	*/
				/* obtain the streams that communicate GTP with UDP 	*/
				/* module.												*/
				umts_gtp_udp_initial_setup ();
				
				/* Create a self interrupt. We are waiting for IP to initialize its interface table and addresses.	*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state11_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (23,"umts_gtp")


			/** state (init_before_ip1) exit executives **/
			FSM_STATE_EXIT_UNFORCED (11, "init_before_ip1", "umts_gtp [init_before_ip1 exit execs]")
				FSM_PROFILE_SECTION_IN ("umts_gtp [init_before_ip1 exit execs]", state11_exit_exec)
				{
				/* Get the higher layer module objid and the stream 	*/
				/* indexes connecting GTP module with it. Also Iu domain*/
				/* id is read and advertised. This operation will be 	*/
				/* performed only in RNC and SGSN nodes.				*/
				if (gsn_node_type != UmtsC_Gtp_Ggsn)
					umts_gtp_higher_layer_info_get ();
				}
				FSM_PROFILE_SECTION_OUT (state11_exit_exec)


			/** state (init_before_ip1) transition processing **/
			FSM_PROFILE_SECTION_IN ("umts_gtp [init_before_ip1 trans conditions]", state11_trans_conds)
			FSM_INIT_COND (SELF_NOTIF)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("init_before_ip1")
			FSM_PROFILE_SECTION_OUT (state11_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 12, state12_enter_exec, ;, "SELF_NOTIF", "", "init_before_ip1", "init_before_ip2", "tr_22", "umts_gtp [init_before_ip1 -> init_before_ip2 : SELF_NOTIF / ]")
				FSM_CASE_TRANSIT (1, 11, state11_enter_exec, ;, "default", "", "init_before_ip1", "init_before_ip1", "tr_27", "umts_gtp [init_before_ip1 -> init_before_ip1 : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (init_before_ip2) enter executives **/
			FSM_STATE_ENTER_UNFORCED (12, "init_before_ip2", state12_enter_exec, "umts_gtp [init_before_ip2 enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_gtp [init_before_ip2 enter execs]", state12_enter_exec)
				{
				/* Create a self interrupt. We are waiting for IP to initialize its interface table and addresses.	*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state12_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (25,"umts_gtp")


			/** state (init_before_ip2) exit executives **/
			FSM_STATE_EXIT_UNFORCED (12, "init_before_ip2", "umts_gtp [init_before_ip2 exit execs]")


			/** state (init_before_ip2) transition processing **/
			FSM_PROFILE_SECTION_IN ("umts_gtp [init_before_ip2 trans conditions]", state12_trans_conds)
			FSM_INIT_COND (SELF_NOTIF)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("init_before_ip2")
			FSM_PROFILE_SECTION_OUT (state12_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 13, state13_enter_exec, ;, "SELF_NOTIF", "", "init_before_ip2", "init_before_ip3", "tr_23", "umts_gtp [init_before_ip2 -> init_before_ip3 : SELF_NOTIF / ]")
				FSM_CASE_TRANSIT (1, 12, state12_enter_exec, ;, "default", "", "init_before_ip2", "init_before_ip2", "tr_28", "umts_gtp [init_before_ip2 -> init_before_ip2 : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (init_before_ip3) enter executives **/
			FSM_STATE_ENTER_UNFORCED (13, "init_before_ip3", state13_enter_exec, "umts_gtp [init_before_ip3 enter execs]")
				FSM_PROFILE_SECTION_IN ("umts_gtp [init_before_ip3 enter execs]", state13_enter_exec)
				{
				/* Create a self interrupt. We are waiting for IP to initialize its interface table and addresses.	*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state13_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (27,"umts_gtp")


			/** state (init_before_ip3) exit executives **/
			FSM_STATE_EXIT_UNFORCED (13, "init_before_ip3", "umts_gtp [init_before_ip3 exit execs]")


			/** state (init_before_ip3) transition processing **/
			FSM_PROFILE_SECTION_IN ("umts_gtp [init_before_ip3 trans conditions]", state13_trans_conds)
			FSM_INIT_COND (SELF_NOTIF)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("init_before_ip3")
			FSM_PROFILE_SECTION_OUT (state13_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "SELF_NOTIF", "", "init_before_ip3", "init2", "tr_24", "umts_gtp [init_before_ip3 -> init2 : SELF_NOTIF / ]")
				FSM_CASE_TRANSIT (1, 13, state13_enter_exec, ;, "default", "", "init_before_ip3", "init_before_ip3", "tr_29", "umts_gtp [init_before_ip3 -> init_before_ip3 : default / ]")
				}
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (1,"umts_gtp")
		}
	}




void
_op_umts_gtp_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_umts_gtp_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_umts_gtp_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_umts_gtp_svar function. */
#undef my_objid
#undef my_process_handle
#undef gtp_tunnel_hash_table
#undef node_name
#undef proc_model_name
#undef node_objid
#undef parent_objid
#undef process_record_handle
#undef ggsn_ip_addr
#undef gtp_traffic_sent_pks_stathdl
#undef gtp_traffic_sent_bytes_stathdl
#undef gtp_traffic_rcvd_bytes_stathdl
#undef gtp_traffic_rcvd_pks_stathdl
#undef gtp_tunnel_delay_stathdl
#undef local_uplink_bits_out_stathdl
#undef local_uplink_packets_out_stathdl
#undef local_uplink_bits_in_stathdl
#undef local_uplink_packets_in_stathdl
#undef local_uplink_delay_stathdl
#undef local_downlink_bits_out_stathdl
#undef local_downlink_packets_out_stathdl
#undef local_downlink_bits_in_stathdl
#undef local_downlink_packets_in_stathdl
#undef local_downlink_delay_stathdl
#undef global_uplink_bits_out_stathdl
#undef global_uplink_packets_out_stathdl
#undef global_uplink_bits_in_stathdl
#undef global_uplink_packets_in_stathdl
#undef global_uplink_delay_stathdl
#undef global_downlink_bits_out_stathdl
#undef global_downlink_packets_out_stathdl
#undef global_downlink_bits_in_stathdl
#undef global_downlink_packets_in_stathdl
#undef global_downlink_delay_stathdl
#undef local_downlink_bits_in_per_sgsn_stathdl
#undef local_downlink_packets_in_per_sgsn_stathdl
#undef local_downlink_delay_per_sgsn_stathdl
#undef local_uplink_bits_out_per_sgsn_stathdl
#undef local_uplink_packets_out_per_sgsn_stathdl
#undef next_conn_id
#undef hash_table_created
#undef ip_pkptr
#undef debug_mode
#undef gtp_header_str
#undef tunnel_info_ptr
#undef gsn_node_addr
#undef my_process_id
#undef gsn_node_type
#undef gtp_addr_match
#undef gsn_id
#undef tx_buffer_pool
#undef rx_buffer_pool
#undef gsn_node_type_str
#undef ip_addr_str
#undef apn_ggsn_array
#undef pk_decapsulated
#undef gtp_counter_n3_max
#undef sgsn_process_id
#undef sgsn_delay_stathdl
#undef ggsn_delay_stathdl
#undef gtp_delay_stathdl
#undef gtp_throughput_bytes_stathdl
#undef gtp_throughput_pks_stathdl
#undef gtp_load_bytes_stathdl
#undef gtp_load_pks_stathdl
#undef log_handle
#undef tos_to_qos_mapping_array
#undef gtp_params
#undef pdp_context_active
#undef gtp_traffic_rcvd_bits_qos_stathdl
#undef ltrace_active
#undef udp_input_strm
#undef udp_output_strm
#undef udp_objid
#undef gtp_c_local_port
#undef gtp_u_local_port
#undef command_ici_ptr
#undef higher_layer_input_strm
#undef higher_layer_output_strm
#undef higher_layer_objid
#undef iu_domain_id
#undef served_rnc_list
#undef serving_sgsn_teid_str
#undef serving_sgsn_ip_addr
#undef ip_module_objid
#undef gtp_proc_delay
#undef rnc_iu_domain_id_list
#undef rnc_gtp_params
#undef rnc_tx_buffer_pool
#undef rnc_rx_buffer_pool
#undef rnc_cnid_index
#undef rnc_sgsn_ip_array
#undef rnc_num_supported_cns

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_umts_gtp_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_umts_gtp_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (umts_gtp)",
		sizeof (umts_gtp_state));
	*init_block_ptr = 2;

	FRET (obtype)
	}

VosT_Address
_op_umts_gtp_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	umts_gtp_state * ptr;
	FIN_MT (_op_umts_gtp_alloc (obtype))

	ptr = (umts_gtp_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "umts_gtp [init1 enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_umts_gtp_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	umts_gtp_state		*prs_ptr;

	FIN_MT (_op_umts_gtp_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (umts_gtp_state *)gen_ptr;

	if (strcmp ("my_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_objid);
		FOUT
		}
	if (strcmp ("my_process_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_process_handle);
		FOUT
		}
	if (strcmp ("gtp_tunnel_hash_table" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gtp_tunnel_hash_table);
		FOUT
		}
	if (strcmp ("node_name" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->node_name);
		FOUT
		}
	if (strcmp ("proc_model_name" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->proc_model_name);
		FOUT
		}
	if (strcmp ("node_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->node_objid);
		FOUT
		}
	if (strcmp ("parent_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->parent_objid);
		FOUT
		}
	if (strcmp ("process_record_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->process_record_handle);
		FOUT
		}
	if (strcmp ("ggsn_ip_addr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ggsn_ip_addr);
		FOUT
		}
	if (strcmp ("gtp_traffic_sent_pks_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gtp_traffic_sent_pks_stathdl);
		FOUT
		}
	if (strcmp ("gtp_traffic_sent_bytes_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gtp_traffic_sent_bytes_stathdl);
		FOUT
		}
	if (strcmp ("gtp_traffic_rcvd_bytes_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gtp_traffic_rcvd_bytes_stathdl);
		FOUT
		}
	if (strcmp ("gtp_traffic_rcvd_pks_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gtp_traffic_rcvd_pks_stathdl);
		FOUT
		}
	if (strcmp ("gtp_tunnel_delay_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gtp_tunnel_delay_stathdl);
		FOUT
		}
	if (strcmp ("local_uplink_bits_out_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_uplink_bits_out_stathdl);
		FOUT
		}
	if (strcmp ("local_uplink_packets_out_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_uplink_packets_out_stathdl);
		FOUT
		}
	if (strcmp ("local_uplink_bits_in_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_uplink_bits_in_stathdl);
		FOUT
		}
	if (strcmp ("local_uplink_packets_in_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_uplink_packets_in_stathdl);
		FOUT
		}
	if (strcmp ("local_uplink_delay_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_uplink_delay_stathdl);
		FOUT
		}
	if (strcmp ("local_downlink_bits_out_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_downlink_bits_out_stathdl);
		FOUT
		}
	if (strcmp ("local_downlink_packets_out_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_downlink_packets_out_stathdl);
		FOUT
		}
	if (strcmp ("local_downlink_bits_in_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_downlink_bits_in_stathdl);
		FOUT
		}
	if (strcmp ("local_downlink_packets_in_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_downlink_packets_in_stathdl);
		FOUT
		}
	if (strcmp ("local_downlink_delay_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_downlink_delay_stathdl);
		FOUT
		}
	if (strcmp ("global_uplink_bits_out_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_uplink_bits_out_stathdl);
		FOUT
		}
	if (strcmp ("global_uplink_packets_out_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_uplink_packets_out_stathdl);
		FOUT
		}
	if (strcmp ("global_uplink_bits_in_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_uplink_bits_in_stathdl);
		FOUT
		}
	if (strcmp ("global_uplink_packets_in_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_uplink_packets_in_stathdl);
		FOUT
		}
	if (strcmp ("global_uplink_delay_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_uplink_delay_stathdl);
		FOUT
		}
	if (strcmp ("global_downlink_bits_out_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_downlink_bits_out_stathdl);
		FOUT
		}
	if (strcmp ("global_downlink_packets_out_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_downlink_packets_out_stathdl);
		FOUT
		}
	if (strcmp ("global_downlink_bits_in_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_downlink_bits_in_stathdl);
		FOUT
		}
	if (strcmp ("global_downlink_packets_in_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_downlink_packets_in_stathdl);
		FOUT
		}
	if (strcmp ("global_downlink_delay_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_downlink_delay_stathdl);
		FOUT
		}
	if (strcmp ("local_downlink_bits_in_per_sgsn_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_downlink_bits_in_per_sgsn_stathdl);
		FOUT
		}
	if (strcmp ("local_downlink_packets_in_per_sgsn_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_downlink_packets_in_per_sgsn_stathdl);
		FOUT
		}
	if (strcmp ("local_downlink_delay_per_sgsn_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_downlink_delay_per_sgsn_stathdl);
		FOUT
		}
	if (strcmp ("local_uplink_bits_out_per_sgsn_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_uplink_bits_out_per_sgsn_stathdl);
		FOUT
		}
	if (strcmp ("local_uplink_packets_out_per_sgsn_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_uplink_packets_out_per_sgsn_stathdl);
		FOUT
		}
	if (strcmp ("next_conn_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->next_conn_id);
		FOUT
		}
	if (strcmp ("hash_table_created" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->hash_table_created);
		FOUT
		}
	if (strcmp ("ip_pkptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ip_pkptr);
		FOUT
		}
	if (strcmp ("debug_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->debug_mode);
		FOUT
		}
	if (strcmp ("gtp_header_str" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->gtp_header_str);
		FOUT
		}
	if (strcmp ("tunnel_info_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tunnel_info_ptr);
		FOUT
		}
	if (strcmp ("gsn_node_addr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gsn_node_addr);
		FOUT
		}
	if (strcmp ("my_process_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_process_id);
		FOUT
		}
	if (strcmp ("gsn_node_type" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gsn_node_type);
		FOUT
		}
	if (strcmp ("gtp_addr_match" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gtp_addr_match);
		FOUT
		}
	if (strcmp ("gsn_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gsn_id);
		FOUT
		}
	if (strcmp ("tx_buffer_pool" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tx_buffer_pool);
		FOUT
		}
	if (strcmp ("rx_buffer_pool" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->rx_buffer_pool);
		FOUT
		}
	if (strcmp ("gsn_node_type_str" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->gsn_node_type_str);
		FOUT
		}
	if (strcmp ("ip_addr_str" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->ip_addr_str);
		FOUT
		}
	if (strcmp ("apn_ggsn_array" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->apn_ggsn_array);
		FOUT
		}
	if (strcmp ("pk_decapsulated" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pk_decapsulated);
		FOUT
		}
	if (strcmp ("gtp_counter_n3_max" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gtp_counter_n3_max);
		FOUT
		}
	if (strcmp ("sgsn_process_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sgsn_process_id);
		FOUT
		}
	if (strcmp ("sgsn_delay_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sgsn_delay_stathdl);
		FOUT
		}
	if (strcmp ("ggsn_delay_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ggsn_delay_stathdl);
		FOUT
		}
	if (strcmp ("gtp_delay_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gtp_delay_stathdl);
		FOUT
		}
	if (strcmp ("gtp_throughput_bytes_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gtp_throughput_bytes_stathdl);
		FOUT
		}
	if (strcmp ("gtp_throughput_pks_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gtp_throughput_pks_stathdl);
		FOUT
		}
	if (strcmp ("gtp_load_bytes_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gtp_load_bytes_stathdl);
		FOUT
		}
	if (strcmp ("gtp_load_pks_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gtp_load_pks_stathdl);
		FOUT
		}
	if (strcmp ("log_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->log_handle);
		FOUT
		}
	if (strcmp ("tos_to_qos_mapping_array" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->tos_to_qos_mapping_array);
		FOUT
		}
	if (strcmp ("gtp_params" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gtp_params);
		FOUT
		}
	if (strcmp ("pdp_context_active" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pdp_context_active);
		FOUT
		}
	if (strcmp ("gtp_traffic_rcvd_bits_qos_stathdl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gtp_traffic_rcvd_bits_qos_stathdl);
		FOUT
		}
	if (strcmp ("ltrace_active" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ltrace_active);
		FOUT
		}
	if (strcmp ("udp_input_strm" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->udp_input_strm);
		FOUT
		}
	if (strcmp ("udp_output_strm" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->udp_output_strm);
		FOUT
		}
	if (strcmp ("udp_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->udp_objid);
		FOUT
		}
	if (strcmp ("gtp_c_local_port" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gtp_c_local_port);
		FOUT
		}
	if (strcmp ("gtp_u_local_port" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gtp_u_local_port);
		FOUT
		}
	if (strcmp ("command_ici_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->command_ici_ptr);
		FOUT
		}
	if (strcmp ("higher_layer_input_strm" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->higher_layer_input_strm);
		FOUT
		}
	if (strcmp ("higher_layer_output_strm" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->higher_layer_output_strm);
		FOUT
		}
	if (strcmp ("higher_layer_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->higher_layer_objid);
		FOUT
		}
	if (strcmp ("iu_domain_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->iu_domain_id);
		FOUT
		}
	if (strcmp ("served_rnc_list" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->served_rnc_list);
		FOUT
		}
	if (strcmp ("serving_sgsn_teid_str" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->serving_sgsn_teid_str);
		FOUT
		}
	if (strcmp ("serving_sgsn_ip_addr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->serving_sgsn_ip_addr);
		FOUT
		}
	if (strcmp ("ip_module_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ip_module_objid);
		FOUT
		}
	if (strcmp ("gtp_proc_delay" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gtp_proc_delay);
		FOUT
		}
	if (strcmp ("rnc_iu_domain_id_list" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->rnc_iu_domain_id_list);
		FOUT
		}
	if (strcmp ("rnc_gtp_params" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->rnc_gtp_params);
		FOUT
		}
	if (strcmp ("rnc_tx_buffer_pool" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->rnc_tx_buffer_pool);
		FOUT
		}
	if (strcmp ("rnc_rx_buffer_pool" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->rnc_rx_buffer_pool);
		FOUT
		}
	if (strcmp ("rnc_cnid_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->rnc_cnid_index);
		FOUT
		}
	if (strcmp ("rnc_sgsn_ip_array" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->rnc_sgsn_ip_array);
		FOUT
		}
	if (strcmp ("rnc_num_supported_cns" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->rnc_num_supported_cns);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

