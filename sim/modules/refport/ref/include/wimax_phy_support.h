/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/wimax_phy_support.h (11122 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of wimax_attribute_definer, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/** wimax_phy_support.h					**/
/** Wimax model support package	for		**/
/** multicarrier PHY layer.				**/

/****************************************/
/*	    Copyright (c) 1987-2008			*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#ifndef _WIMAX_PHY_SUPPORT_H_INCL_
#define	_WIMAX_PHY_SUPPORT_H_INCL_

#include <wimax_support.h>
#include <wimax_phy_mpath_support.h>

#if defined (__cplusplus)
extern "C" {
#endif

/** Macro definitions 	**/

/* Field indexes to access packet information from 	*/
/* the pipeline stages.								*/
#define burst_info_field_index(_pkptr)	 	op_pk_fd_max_index(_pkptr) - 1
#define phy_info_field_index(_pkptr)	 	op_pk_fd_max_index(_pkptr)

/* Field indexes to write/access packet information	*/
/* from the MAC process model.						*/
#define mac_access_burst_info_field_index(_pkpptr) 	op_pk_fd_max_index(_pkpptr) + 1
#define mac_access_phy_info_field_index(_pkpptr) 	op_pk_fd_max_index(_pkpptr) + 1

#define SC_SUBCHNL_START			-1
#define WIMAXC_ALL_SUBCHNLS			-1

#define	WIMAXC_NO_ANT_GAIN_SPECFD	OPC_DBL_INFINITY	
#define WIMAXC_DOWNLINK				0
#define WIMAXC_UPLINK				1

#define WIMAXC_C					3.0E+08								/* speed of light (m/s) */
#define WIMAXC_SIXTEEN_PI_SQ		(16.0 * VOSC_NA_PI * VOSC_NA_PI)	/* 16 times pi-squared */
#define WIMAXC_FOUR_PI				(4 * VOSC_NA_PI)

#define WIMAXC_NOISE_FIGURE    		4           /* dB */

/* Error Correction parameter T of the (N,K,T) Reed Solomon code */
/*   N = K + 2T , corrects T bytes                    			 */
#define WIMAXC_RS_CODE_T 			8

/* Error Correction parameter N of the (N,K,T) Reed Solomon code */
#define WIMAXC_RS_CODE_N 			255.0

/* Minimum purpose of a CDMA bandwidth request.		*/
/* This is computed by noting that subchannel offset is at least 8 and is bit shifted */
/* by 18 in function wimax_support_cdma_alloc_ie_salt_generate.			*/
#define WIMAXC_MINIMUM_CDMA_BWR_PURPOSE		1572864


/***** Co-channel interference data structures.		****/
/* Supported zones */

typedef enum CochannelT_Zone_Type {
			DLFUSC = 0,
			DLPUSC,
			ULPUSC,
			CochannelT_Zone_Type_count
}CochannelT_Zone_Type;

/*	Supported FFT sizes	*/
typedef enum CochannelT_FFT_Size {
	N2048 = 0,
	N1024,
	N512,
	N128,
	CochannelT_FFT_Size_Count
} CochannelT_FFT_Sizes;

/* Modulations */
typedef enum WimaxC_Phy_Modulation_Index
	{
	WimaxC_Phy_QPSK = 0, 
	WimaxC_Phy_16QAM, 
	WimaxC_Phy_64QAM,
	WimaxC_Phy_Modulations_Count /* always keep last */
	} WimaxC_Phy_Modulation_Index; 


/*	Zone parameters		*/
typedef struct CochannelT_zone_perm_data {
	int num_sub_carr;
	int num_sub_chan;
	int array_len;
	void *subchannel_map_pointer_array;
	void *cum_overlap_pointer_matrix;
} CochannelT_zone_perm_data;



/* This structure is maintained at each base station for Ul and DL separately	*/
/* It is passed to the add_subchan_map function and the function sets the		*/
/*	pointer to the zone information and the index to subchannel map for the permbase*/
typedef struct CochannelT_Zone_Perm_Info_Elem {
	CochannelT_zone_perm_data *zonep;
	int	permbase_index;
}CochannelT_Zone_Perm_Info_Elem;

/***** Co-channel interference data structures (END).		****/


typedef enum WrlsT_Pathloss_Model
	{
	WrlsC_Pathloss_Free_Space,
	WrlsC_Pathloss_Erceg,
	WrlsC_Pathloss_Pedestrian,
	WrlsC_Pathloss_Vehicular	
	} WrlsT_Phy_Pathloss_Model;
	
typedef enum WrlsT_Pathloss_Terrain
	{
	WrlsC_Pathloss_Terrain_A,
	WrlsC_Pathloss_Terrain_B,
	WrlsC_Pathloss_Terrain_C
	} WrlsT_Pathloss_Terrain;

/** Data types		  	**/

typedef struct WrlsT_Pathloss_Model_Info
	{
	int		type;
	int		terrain_type;
	} WrlsT_Pathloss_Model_Info;

typedef struct WrlsT_Pathloss_Info
	{
	WrlsT_Pathloss_Model_Info	model;
	double						frequency;
	double						shadow_fading_db;
	double						shadow_fading_std_dev_db;
	Distribution*				normal_dist_ptr;
	} WrlsT_Pathloss_Info;

typedef struct WrlsT_Phy_Mcarrier_Burst_Info
	{
	int							subchnl_start;
	int 						subchnl_count;
	int 						modulation_index;
	int 						coding_index;
	int							repetition_factor;
	WimaxT_Phy_Type				phy_type;	
	double						tx_delay;
	double						start_time;
	double						data_size_bytes;		
	double						subchnl_tx_pwr_watts;	
	double						ofdm_symbol_duration;
	WimaxT_Shaper_Queue_Elem* 	conn_tx_ptr;	
	WimaxT_Service_Flow* 		svc_flow_ptr;
	Boolean						is_be_bwr;
	} WrlsT_Phy_Mcarrier_Burst_Info;

typedef struct WrlsT_Phy_Mcarrier_Tx_Mgmt
	{
	double* 	conduit_idle_time_array;
	int			next_conduit_index;
	int			conduit_count;
	} WrlsT_Phy_Mcarrier_Tx_Mgmt;

typedef struct WrlsT_Multipath_Info
	{
	int dummy;
	} WrlsT_Multipath_Info;

typedef struct WrlsT_Phy_Mcarrier_Info
	{
	int dummy;
	} WrlsT_Phy_Mcarrier_Info;

typedef struct
	{
	double	instant_snr;
	double	avg_snr;
	int		values_count;
	} WrlsT_Phy_Measurements;

typedef struct WrlsT_Phy_Chnl_Info
	{
	MultipathT_Channel_Instance*	multipath_info_ptr;
	WrlsT_Pathloss_Info*			pathloss_info_ptr;
	CochannelT_Zone_Perm_Info_Elem*	co_chnl_inoise_info_ptr;		
	int								comm_direction;
	WimaxT_BS_ID					group_id;
	double							total_tx_power_watts;
	double							subchnl_tx_pwr_watts;
	double							total_tx_power_step_watts; 
	double							height;
	double							antenna_gain;
	Stathandle						ber_db_ul_stathdl;		
	Stathandle						ber_db_dl_stathdl;	
	Stathandle						pkt_drop_ul_stathdl;
	Stathandle						pkt_drop_dl_stathdl;	
	Stathandle						snr_db_ul_stathdl;	
	Stathandle						snr_db_dl_stathdl;
	Stathandle						pathloss_stathdl;
	Stathandle						subchnl_tx_power_stathdl;
	Stathandle						total_tx_power_stathdl;	
	Stathandle                      cqich_cinr_quantized_stathdl;
	Objid							mac_objid;	
	WimaxT_Phy_Type					phy_type;
	double							bw_per_subcarrier;
	int								subcarriers_per_subchnl;
	double							total_bw;
	WrlsT_Phy_Measurements			measure;
	} WrlsT_Phy_Chnl_Info;

typedef struct WrlsT_Measurement_Module
	{
	PrgT_Bin_Hash_Table*	channel_qmeasure_set [WimaxC_Number_of_Measurements]; 
	double					alpha;
	} WrlsT_Measurement_Module;

/* Structure for receiver module state information	*/
/* to access channel specific information quickly.	*/
typedef struct WrlsT_Rx_State_Info
	{
	/* The channel */
	WrlsT_Phy_Chnl_Info*	wrls_phy_info_ptr;
	
	/* The channel measurements */
	PrgT_Bin_Hash_Table*		channel_qmeasure_set [WimaxC_Number_of_Measurements]; 
	WrlsT_Measurement_Module* 	measurement_module_ptr;
	} WrlsT_Rx_State_Info;

typedef struct WrlsT_Transmitter_Info
	{
	Objid						tx_module_objid;
	WrlsT_Phy_Mcarrier_Tx_Mgmt*	mcarrier_mgmt_ptr;
	WrlsT_Phy_Chnl_Info*		wrls_phy_info_ptr;
	const WimaxT_Phy_Profile*	protocol_phy_info_ptr;
	} WrlsT_Transmitter_Info;



extern Boolean	cochnl_permutation_data_ready;

void						wimax_phy_pk_send (Packet* pkptr, WrlsT_Transmitter_Info* tx_info_ptr, WimaxT_IE* grant_ptr, WimaxT_Shaper_Queue_Elem* sq_elem_ptr, int quantum, int quantum_symbols, double map_creation_time);
/** Function declarations **/

WrlsT_Transmitter_Info* 		wimax_phy_tx_info_init (Objid mac_objid, const WimaxT_Phy_Profile* wimax_phy_prof_ptr, WimaxT_BS_ID bs_id, WimaxT_Data_Plane_Config* data_plane_ptr, int permbase, WrlsT_Rx_State_Info** rx_state_info_pptr);
double							wimax_phy_pathloss_compute (Packet* pkptr, double prop_distance);
int 							wimax_phy_support_fft_size_index_get (int num_subcarriers);
int 							wimax_phy_modulation_index_get (int bits_per_symbol);
int 							wimax_phy_coding_rate_index_get (double coding_ratio);
WrlsT_Phy_Mcarrier_Burst_Info*	wimax_phy_support_burst_info_get (WimaxT_IE* ie_elem_ptr, WimaxT_Shaper_Queue_Elem* sq_elem_ptr, const WimaxT_Phy_Profile* wimax_phy_prof_ptr, Packet* pkptr, int pkt_num, double map_creation_time);
void							wimax_phy_mcarrier_pk_send (Packet* pkptr, WrlsT_Phy_Chnl_Info* phy_info_ptr, WrlsT_Phy_Mcarrier_Tx_Mgmt* mcarrier_tx_ptr, WrlsT_Phy_Mcarrier_Burst_Info* busrt_alloc_info_ptr, Objid tx_module_objid);
WimaxT_Modulation_Info *
wimax_phy_modulation_info_get (int attr_symbol_map_value);
WimaxT_Coding_Info *
wimax_phy_coding_info_get (int attr_symbol_map_value);

/*	Called to initialize the data structures	*/
void wimax_phy_cochnl_permutation_data_init (void);

/* Call once for each base station Dl / UL		*/
void wimax_phy_cochnl_subchan_map_add (int zone_type,int fft_size,int perm_base, CochannelT_Zone_Perm_Info_Elem *info_elem_ptr);

Boolean	wimax_phy_cochnl_subchan_map_info_get (int zone_type,int fft_size, int perm_base, CochannelT_Zone_Perm_Info_Elem *info_elem_ptr);

/*	Called after all the BS zones have been added	*/
void wimax_phy_cochnl_subchan_maps_process (void);

/*	Called by the interference pipeline stage		*/
/*	Arguments in order are							*/
/*													*/
/*		valid pakcet subchannel start				*/
/*		valid pakcet subchannel range				*/
/*		interference pakcet subchannel start		*/
/*		interference pakcet subchannel range		*/	
/*		index of permbase for valid packet			*/		
/*		index of permbase for interfere packet		*/
/*		pointer to zone info						*/
/*													*/
/*	The pointer to zone info should be same for		*/
/*	both packets as the only packets in the same	*/
/*	zone can interfere								*/


double 	wimax_phy_cochnl_overlap_fraction_compute(int pktv_subch_start,int pktv_subch_range,
						   int pkti_subch_start,int pkti_subch_range,
						   int pktv_map_index,int pkti_map_index,
						   CochannelT_zone_perm_data* zone_perm_data);


void	wimax_phy_support_measurements_collect (Packet*  pkptr, double measured_value, WimaxT_Measurement_Type type); 
Boolean wimax_support_measurement_by_type_read (WimaxT_Measurement_Type type, int key, WrlsT_Rx_State_Info* rx_info_ptr, double* value_ptr); 
void	wimax_support_measurement_by_type_notification_set (WimaxT_Measurement_Type type, int key, WrlsT_Rx_State_Info* rx_info_ptr, Boolean is_enabled, WimaxT_Measurement_Module_Type mod_type, WimaxT_Measurement_Threshold_Direction threshold_direction); 
void	wimax_support_measurement_register (WrlsT_Rx_State_Info* rx_state_info_ptr, void* client_notify_state, double threshold, Objid* client_mod_objid_ptr, int key, double alpha, WimaxT_Measurement_Type type, WimaxT_Measurement_Module_Type mod_type, WimaxT_Measurement_Threshold_Direction threshold_direction);
void	wimax_phy_support_bs_id_set	(WrlsT_Phy_Chnl_Info* wrls_chnl_info_ptr, WimaxT_BS_ID bs_id);
void	wimax_support_measurement_by_type_notification_threshold_set (WimaxT_Measurement_Type type, int key, WrlsT_Rx_State_Info* rx_info_ptr, double value, WimaxT_Measurement_Module_Type mod_type, WimaxT_Measurement_Threshold_Direction threshold_direction);
void	wimax_support_measurement_alpha_set (WimaxT_Data_Plane_Config* data_plane_ptr, double alpha);
void wimax_phy_mod_coding_strings_get (WimaxT_Modulation_Info * mod_info_ptr, WimaxT_Coding_Info * coding_info_ptr, char * mod_str, char * coding_str);
void   wimax_phy_tx_rx_freq_bandwidth_set (Objid mac_objid, const WimaxT_Phy_Profile* phy_profile_ptr);


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif	/* _WIMAX_NOTIF_LOG_SUPPORT_H_INCL_ */


