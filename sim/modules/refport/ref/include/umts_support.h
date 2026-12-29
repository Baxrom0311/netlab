/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/umts_support.h (12977 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of umts_layer1_mgr, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/* umts_support.h */
/* This file contains definitions for	*/
/* functions that will support the UMTS	*/
/* model suite. 						*/

/****************************************/
/*      Copyright (c) 1987-2008         */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes.   */
#ifndef _UMTS_SUPPORT_H_INCLUDED_
#define _UMTS_SUPPORT_H_INCLUDED_

#include <opnet.h>
#include "umts_defs.h"
#include "umts_gtp_support.h"

#if defined (__cplusplus)
extern "C" {
#endif

/* Prototypes for umts_support.ex.c		*/
/* fucntions.							*/

List*	umts_rlc_sufi_lptr_copy_create (List* source_lptr, int size);
void	umts_rlc_sufi_lptr_destroy (List* source_lptr);
void	umts_rlc_sdu_size_error_log_write (Log_Handle log_handle);
void	umts_support_gtp_no_resources_error_log_write (Log_Handle log_handle);
void	umts_support_gtp_wrong_core_config_log_write (Log_Handle log_handle, UmtsT_Gtp_Gsn_Node_Type gsn_node, int gsn_node_id);
void	umts_support_gtp_sgsn_to_many_ggsn_nodes_log_write (Log_Handle log_handle);

void	umts_rlc_unsuccessful_rach_log_write (Log_Handle log_handle);
int		global_node_b_index (Objid node_b_id);
int		global_ue_index		(Objid ue_id);
int		global_repeater_index (Objid repeater_node_objid);

UmtsT_Global_Tx_Info* 	umts_global_tx_info_struct_init (int num_entries, int num_channels);

void	umts_global_ue_tx_info_init (void);
void	umts_global_ue_params_init (void);
void	umts_global_ue_params_setup (void);
void	umts_global_ue_objid_info_param_setup (void);

void	umts_global_node_b_params_init (void);
void	umts_global_node_b_params_setup (void);
void	umts_global_node_b_tx_info_init (void);
void	umts_global_node_b_objid_info_param_setup (void);
void	umts_global_tx_info_related_setup (void);

Global_Gain*	umts_support_gain_struct_init (int src_count, int dest_count);
void	umts_support_uplink_gain_init (void);
void    umts_support_downlink_gain_init (void);
void	umts_support_repeater_gain_init (void);
void	umts_support_ue_gain_setup (void);
void	umts_support_node_b_gain_setup (void);
void	umts_support_repeater_gain_setup (void);
void	umts_support_ue_gain_update (int cell_index, double nb_x, double nb_y, double nb_z, int ue_index, double ue_x, double ue_y, double ue_z);
void	umts_support_node_b_gain_update (int cell_index, double nb_x, double nb_y, double nb_z, int ue_index, double ue_x, double ue_y, double ue_z);
void	umts_support_repeater_ue_gain_update (int repeater_index, double r_x, double r_y, double r_z,
											  int ue_index, double ue_x, double ue_y, double ue_z);
void	umts_support_repeater_node_b_gain_update (int repeater_index, double r_x, double r_y, double r_z,
											  int cell_index, double nb_x, double nb_y, double nb_z);
Global_Connection*	umts_global_connection_struct_init (int src_count, int dest_count);
void	umts_global_uplink_connection_init (void);
void	umts_global_uplink_connection_setup (void);
void	umts_global_downlink_connection_init (void);
void	umts_global_downlink_connection_setup (void);
void	umts_global_repeater_connection_init (void);
void	umts_global_repeater_connection_setup (void);

double	umts_support_pathloss_calc (double alt1, double alt2, double distance, double lambda, double tx_center_freq_Mhz, int env_type, int nb_floors);
void	umts_support_pathloss_update (int cell_index, int ue_index, double nb_altitude, double ue_altitude, 
									  double distance, UmtsT_Comm_Direction comm_dir);
void	umts_support_repeater_ue_pathloss_update (int repeater_index, int ue_index, double repeater_alt, double ue_alt, double distance);
void	umts_support_repeater_node_b_pathloss_update (int repeater_index, int cell_index, double repeater_alt, double nb_alt, double distance);
void	umts_support_pathloss_from_datafile_update (int cell_index, int ue_index, 
									double ue_long, double ue_lat, UmtsT_Comm_Direction comm_dir);
void	umts_global_pipeline_related_setup (void);

Boolean	umts_support_closure_calc (double tx_x, double tx_y, double tx_z, double tx_alt,
								   double rx_x, double rx_y, double rx_z, double rx_alt);

double	umts_support_initial_pathloss_measure_calc (int cell_index, Objid cell_tx_objid, Objid cell_rx_objid, Objid rcvr_node_objid, Boolean rcvr_is_repeater);

void	umts_global_uplink_downlink_pathloss_setup (void);
double  umts_support_initial_ebno_calc (UmtsT_Rlc_Ordered_Config* rlc_ptr, int active_set_count);
void    umts_support_partial_ue_tx_info_conf (int ue_index, int channel_index, UmtsT_Rlc_Ordered_Config* rlc_ptr, 
											  int active_set_count);
void    umts_support_partial_node_b_tx_info_conf (int cell_index, int channel_index, UmtsT_Rlc_Ordered_Config* rlc_ptr,
												  int active_set_count);
void	umts_support_repeater_channel_attrs_update (int cell_index, Boolean is_tx, int channel_index,
									double spread_code, double dr, double bw, double min_freq, double power);

double	umts_support_bkgnoise_compute (double noise_figure, double rx_bw);

double	umts_support_ue_rx_bkgnoise_compute (int ue_index, double noise_figure);
double	umts_global_ue_power_calc (int cell_index, int ue_index, double proc_gain, double new_ebno_target, double interference);
double	umts_global_ue_initial_power_calc (int cell_index, int ue_index, int channel_index);
double	umts_global_ue_power_limit_check (int ue_index, double tx_power, int channel_index, double* target_ebno_ptr);
void	umts_global_ue_power_set (int ue_index, int channel_index, int start_bin, double tx_power);

Boolean	umts_support_repeater_power_cache_valid_check (int repeater_index, UmtsT_Comm_Direction comm_dir, double current_time);
double 	umts_support_rcvd_power_calc (int src_index, int dest_index, double tx_power, 
						Global_Connection* global_connection_ptr, Global_Gain* global_gain_ptr);
double 	umts_support_tx_power_calc (int src_index, int dest_index, double rcvd_power, 
						Global_Connection* global_connection_ptr, Global_Gain* global_gain_ptr);
double 	umts_support_rcvd_power_through_repeater_calc (int src_index, int dest_index, int repeater_index, double tx_power, UmtsT_Comm_Direction comm_dir,
						double* repeater_bkgnoise_raw_ptr, double* repeater_rcvd_power_ptr, double* repeater_tx_power_ptr);
double	umts_support_tx_power_through_repeater_calc (int src_index, int dest_index, int repeater_index, double rcvd_power, UmtsT_Comm_Direction comm_dir, double snr_target);

double	umts_support_pipeline_stage_node_b_power_interference_calculate (Packet* pkptr, UmtsT_Physical_Channel_Settings* chnlid_ptr, int cell_index);
void 	umts_support_pipeline_stage_node_b_long_term_power_control (int cell_index, Packet* pkptr, double interference, Boolean was_successful_reception);
void 	umts_support_pipeline_stage_node_b_prev_power_maintain (int cell_index, Packet* pkptr);
double	umts_support_pipeline_stage_rcvd_power_calc (UmtsT_Physical_Channel_Settings* chnlid_ptr, int rcvr_index, double tx_power, UmtsT_Comm_Direction comm_dir,
						Boolean rcvr_is_repeater, double* repeater_bkgnoise_raw_ptr);
double	umts_support_pipeline_stage_tx_power_calc (int ue_index, int cell_index, int repeater_index, double rcvd_power, UmtsT_Comm_Direction comm_dir, double snr_target);
void	umts_support_pipeline_stage_power_control_apply (UmtsT_Physical_Channel_Settings* chnlid_ptr, int rcvr_index, 
						UmtsT_Comm_Direction comm_dir, double interference, Boolean got_successful_reception);
void	umts_support_pipeline_stage_power_control_readjust (UmtsT_Physical_Channel_Settings* chnlid_ptr, int rcvr_index, 
						UmtsT_Comm_Direction comm_dir, double interference);
Boolean	umts_support_pipeline_stage_power_control_try (Packet* pkptr, UmtsT_Physical_Channel_Settings* chnlid_ptr, int rcvr_index, 
						UmtsT_Comm_Direction comm_dir, double interference, Boolean got_successful_reception);
double 	umts_support_pipeline_stage_best_new_power_calc (int ue_index, int cell_index, UmtsT_Comm_Direction comm_dir, double proc_gain, double next_ebno_target_dB, 
						double interference);
void	umts_support_pipeline_stage_new_power_set (int ue_index, int cell_index, UmtsT_Comm_Direction comm_dir, double ebno, double tx_power, 
						int channel_index, int start_bin, double tti);
double	umts_support_pipeline_stage_best_rcvd_power_calc (int ue_index, int cell_index, double tx_power,
						UmtsT_Comm_Direction comm_dir);

void	umts_support_repeater_uplink_power_update (int repeater_index, double start_time, double end_time);
double	umts_tx_info_max_overlap_power_get (UmtsT_Global_Tx_Info* global_tx_info, int src_index, int curr_ch, double start_time, double end_time);

Boolean	umts_support_duplicate_packet_handle (Packet* pkptr, int rcvr_index, UmtsT_Comm_Direction comm_dir, int spread_code, double inoise, Boolean was_successful);

UmtsT_Duplicate_Packets_Log* umts_support_duplicate_packet_log_array_init (int num_entries);
void	umts_support_duplicate_packet_structs_init (void);
Boolean	umts_support_duplicate_packet_add (int rcvr_index, UmtsT_Comm_Direction comm_dir, Packet* pkptr, Boolean was_successful, double interference,
						UmtsT_Duplicate_Packet_Stats* stats_info_ptr);
UmtsT_Duplicate_Packet_Info* umts_support_duplicate_packet_info_find (int rcvr_index, UmtsT_Comm_Direction comm_dir, Packet* pkptr);
Boolean	umts_support_duplicate_packets_check (Packet* pkptr1, Packet* pkptr2);


double  umts_support_bin_overlap_compute (double bin1_start, double bin2_start);
double	umts_support_channel_interference_compute (UmtsT_Tx_Chnl_Status* chnl_status_ptr, int src_index, int dest_index, int repeater_index,
						double start_time, UmtsT_Comm_Direction comm_dir, Global_Connection* global_connection_ptr, Global_Gain* global_gain_ptr);
double  umts_utran_dra_power_interf_power_get (int iU, int iC, int iB, int utran_index);
double  umts_support_downlink_interference_compute (int cell_index, int ue_index, double start_time);
double	umts_support_uplink_interference_compute (int ue_index, int cell_index, double start_time, double *current_ue_power_ptr);
double	umts_support_uplink_repeater_interference_compute (int ue_index, int repeater_index, double start_time, double *current_ue_power_ptr);

double	umts_global_node_b_initial_interference_calc (int cell_index, double noise_figure);
double	umts_global_node_b_power_calc (int ue_index, int cell_index, double proc_gain, double new_ebno_target, double interference);
double	umts_global_node_b_initial_power_calc (int ue_index, int cell_index, int channel_index);
double	umts_global_node_b_power_limit_check (int cell_index, double tx_power, int channel_index, double* target_ebno_ptr);
void	umts_global_node_b_power_set (int cell_index, int channel_index, int start_bin, double tx_power);
void	umts_global_node_b_channel_reset (int cell_index, int channel_index);
void	umts_support_integer_list_insert (List* lptr, int value, int position);
int		umts_support_integer_list_remove (List* lptr, int position);
List*	umts_support_int_lptr_copy_create (List* source_lptr, int size);
void	umts_support_int_lptr_destroy (List* source_lptr);
List*   umts_support_lptr_copy_create (List* source_lptr, int size);
void    umts_support_lptr_destroy (List* source_lptr);
void*	umts_support_blank_copy_create (void* data_ptr, int size);
void	umts_support_blank_mem_free (void* data_ptr);
void*	umts_support_dummy_pkt_tx_key_of_value_proc (void* value);
void	umts_support_dummy_pkt_tx_destroy_proc (void* value_ptr);
void*	umts_support_dummy_pkt_rx_key_of_value_proc (void* value);
void	umts_support_dummy_pkt_rx_destroy_proc (void* value_ptr);
void*	umts_support_dummy_pkt_cellidtxrx_key_of_value_proc (void* value);
void	umts_support_dummy_pkt_cellidtxrx_destroy_proc (void* value_ptr);
int		umts_support_dummy_pkt_tx_keylessthan_proc (void* key_a, void* key_b);
int		umts_support_dummy_pkt_rx_keylessthan_proc (void* key_a, void* key_b);
int		umts_support_dummy_pkt_cellidtxrx_keylessthan_proc (void* key_a, void* key_b);
int		umts_support_get_cell_id_index_from_nodeb_receiver_objid (Objid rx_objid);
void*	umts_support_rxobjid_cellidindex_key_of_value_proc (void* value);
int		umts_support_rxobjid_cellidindex_keylessthan_proc (void* key_a, void* key_b);
void	umts_support_rxobjid_cellidindex_destroy_proc (void* value_ptr);
double	umts_support_pdcp_header_comp_size_compute (UmtsC_Pdcp_Compression_Info* comp_info, IpT_Dgram_Fields* ip_pkt_fields_ptr, Packet* pkptr);
void	umts_support_pdcp_comp_attr_get (UmtsC_Pdcp_Compression_Info* comp_info, Boolean ip_support_active, Objid proc_objid);
void	umts_rlc_am_mrw_update_receiver_state_variables (UmtsT_Rlc_Profile *rlc_prof_ptr, int discard_sn, Boolean *discard_flag);
void    umts_support_packet_and_ici_destroy (Packet * pkptr);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against		*/
/* multiple includes. 					*/
#endif /* _UMTS_SUPPORT_H_INCLUDED_ */
