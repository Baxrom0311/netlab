/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/wimax/wimax_phy_support.ex.c (107009 bytes, 2650 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for wimax_attribute_definer.
 */
/** Wimax Model Suite PHY layer support package  **/

/****************************************/
/*      Copyright (c) 1987-2008		    */
/*      by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#include <opnet.h> 
#include <oms_pr.h>
#include "wimax_phy_support.h"
#include "oms_data_def.h"
#include "wimax_notif_log_support.h"
#include "string.h"
#include "wimax_amc_support.h"

/* Global variables.	*/
Pmohandle 			burst_alloc_info_field_pmh;
Boolean 			burst_alloc_info_field_pool_memory_ready_flag 	= OPC_FALSE;
Cmohandle			wimax_phy_catmem_handle  						= OPC_NIL;
extern Boolean		global_mpath_channel_model_ready;
Boolean				global_sc_modulation_curves_ready				= OPC_FALSE;
Sbhandle			mac_pdu_segmentation_buffer						= OPC_NIL;
extern Cmohandle	harq_cat_mem_handle;

/* Constants and external variables */
extern int			global_efficiency_level; 

/* The set of modulation types. For */
/* each M type, we keep a M characteristic.*/
Modulation_Handle global_sc_ber_curve [WimaxC_Phy_Modulations_Count]; 


/* Local function declarations. */
int								wimax_phy_mcarrier_tx_conduit_index_get (WrlsT_Phy_Mcarrier_Tx_Mgmt* mcarrier_mgmt_ptr, double start_time, double end_time);
WrlsT_Phy_Chnl_Info*			wimax_phy_chnl_info_init (Objid mac_objid, const WimaxT_Phy_Profile* wimax_phy_prof_ptr, WimaxT_BS_ID bs_id, WimaxT_Data_Plane_Config* data_plane_ptr, int permbase);
WrlsT_Pathloss_Info*			wimax_phy_pathloss_info_init (Objid mac_objid, const WimaxT_Phy_Profile* wimax_phy_prof_ptr);
CochannelT_Zone_Perm_Info_Elem* wimax_phy_co_chnl_inoise_info_init (Objid mac_objid, const WimaxT_Phy_Profile* wimax_phy_prof_ptr, WimaxT_Data_Plane_Config* data_plane_ptr, int permbase);
WrlsT_Phy_Mcarrier_Tx_Mgmt*		wimax_phy_mcarrier_tx_mgmt_init (Objid mac_objid);
WrlsT_Phy_Mcarrier_Burst_Info*	wimax_phy_support_sc_burst_info_get (WimaxT_IE* grant_ptr, const WimaxT_Phy_Profile* wimax_phy_prof_ptr);
WrlsT_Phy_Mcarrier_Burst_Info*	wimax_phy_support_ofdma_ul_burst_info_get (WimaxT_IE* grant_ptr, const WimaxT_Phy_Profile* wimax_phy_prof_ptr, double map_creation_time);
WrlsT_Phy_Mcarrier_Burst_Info*	wimax_phy_support_ofdma_dl_burst_info_get (WimaxT_IE* grant_ptr, const WimaxT_Phy_Profile* wimax_phy_prof_ptr, int pkt_num);
WrlsT_Rx_State_Info* 			wimax_phy_rx_state_init (Objid mac_objid, WrlsT_Phy_Chnl_Info* wrls_phy_chnl_info_ptr);
void							wimax_phy_support_burst_info_print (WrlsT_Phy_Mcarrier_Burst_Info* burst_ptr);	
double							wimax_phy_power_pedestrian_pathloss_compute (double distance, double freq);
double							wimax_phy_power_vehicular_pathloss_compute (double distance, double freq, double base_station_height);
double							wimax_phy_power_erceg_pathloss_compute (double distance, double lambda, double freq, double mobile_height, double base_station_height, int terrain_type);
void							wimax_phy_sc_modulation_tables_init (void);

static void						wimax_support_measurement_notification_set (WimaxT_Measurement_Entity* m_entity_ptr, Boolean is_enabled, WimaxT_Measurement_Module_Type mod_type, WimaxT_Measurement_Threshold_Direction threshold_direction);

void							wimax_phy_info_for_harq_rtx_process (WrlsT_Phy_Mcarrier_Burst_Info* busrt_alloc_info_ptr,  WimaxT_Request_Purpose purpose, WimaxT_Service_Flow* service_flow_ptr ,HarqT_Packet_Info* harq_pk_info_ptr);
void                            wimax_phy_freq_bandwidth_all_channels_set (Objid ch_comp_id, double base_frequency, double bandwidth, OpT_Obj_Type obj_type);

EXTERN_C_BEGIN
void*	wrls_burst_info_copy_proc (void* busrt_alloc_info_vptr, size_t size);
void*	wimax_phy_info_copy_proc (void* phy_info_vptr, size_t size);
void	wimax_phy_info_destroy_proc (void* phy_info_vptr);
EXTERN_C_END


/*	Permuatation / Renumbering sequences and constants	*/
/*	required for determining subcarrier to subchannel	*/
/*	mapping.											*/
#define NTILES 6

int seq_dl_fusc_2048_perm[] =	{	3, 18, 2, 8, 16, 10, 11, 15, 26, 22, 6, 9, 27, 20, 25, 1, 29,
									7, 21, 5, 28, 31, 23, 17, 4, 24, 0, 13, 12, 19, 14, 30	};
																							
int seq_dl_fusc_1024_perm[] =	{	6, 14, 2, 3, 10, 8, 11, 15, 9, 1, 13, 12, 5, 7, 4, 0	};

int seq_dl_fusc_512_perm[] =	{	2,0,1,6,4,3,5,7											};

int seq_dl_fusc_128_perm[] =	{	1, 0													};



int seq_dl_pusc_2048_perm1[] =	{	6,9,4,8,10,11,5,2,7,3,1,0								};

int seq_dl_pusc_1024_perm1[] =	{	3,2,0,4,5,1												};

int seq_dl_pusc_512_perm1[] =	{	4,2,3,1,0												};

int seq_dl_pusc_128_perm1[] =	{	1														};

int seq_dl_pusc_2048_perm2[] =	{	7,4,0,2,1,5,3,6											};

int seq_dl_pusc_1024_perm2[] =	{	3,0,2,1													};

int seq_dl_pusc_2048_renum[] =	{	6, 108, 37, 81, 31, 100, 42, 116, 32, 107, 30, 93, 54, 78, 
									10, 75, 50, 111, 58, 106, 23, 105, 16, 117, 39, 95, 7, 
									115, 25, 119, 53, 71, 22, 98, 28, 79, 17, 63, 27, 72, 29,
									86, 5, 101, 49, 104, 9, 68, 1, 73, 36, 74, 43, 62, 20, 84,
									52, 64, 34, 60, 66, 48, 97, 21, 91, 40, 102, 56, 92, 47,
									90, 33, 114, 18, 70, 15, 110, 51, 118, 46, 83, 45, 76, 57,
									99, 35, 67, 55, 85, 59, 113, 11, 82, 38, 88, 19, 77, 3, 87,
									12, 89, 26, 65, 41, 109, 44, 69, 8, 61, 13, 96, 14, 103, 2,
									80, 24, 112, 4, 94, 0									};

int seq_dl_pusc_1024_renum[] = {		6, 48, 37, 21, 31, 40, 42, 56, 32, 47, 30, 33, 54, 18, 
									10, 15, 50, 51, 58, 46, 23, 45, 16, 57, 39, 35, 7, 55, 
									25, 59, 53, 11, 22, 38, 28, 19, 17, 3, 27, 12, 29, 26, 
									5, 41, 49, 44, 9, 8, 1, 13, 36, 14, 43, 2, 20, 24, 52, 
									4, 34, 0												};

int seq_dl_pusc_512_renum[] = {		12, 13, 26, 9, 5, 15, 21, 6, 28, 4, 2, 7, 10, 18, 29, 
									17, 16, 3, 20, 24, 14, 8, 23, 1, 25, 27, 22, 19, 11, 0	};

int seq_dl_pusc_128_renum[] = {		2, 3, 1, 5, 0, 4										};


int seq_ul_pusc_2048_perm[] = {		6,48,58,57,50,1,13,26,46,44,30,3,27,53,22,18,61,7,55,36,
									45,37,52,15,40,2,20,4,34,31,10,5,41,9,69,63,21,11,12,19,
									68,56,43,23,25,39,66,42,16,47,51,8,62,14,33,24,32,17,
									54,29,67,49,65,35,38,59,64,28,60,0						};

int seq_ul_pusc_1024_perm[] = {		11,19,12,32,33,9,30,7,4,2,13,8,17,23,27, 
						            5,15,34,22,14,21,1,0,24,3,26,29,31,20,25, 
									16,10,6,28,18											};

int seq_ul_pusc_512_perm[] = {		11,15,10,2,12,9,8,14,16,4,0,5,13,3,6,7,1				};

int seq_ul_pusc_128_perm[] = {		2, 0, 3, 1												};

static Boolean cochnl_subchnl_maps_processed = OPC_FALSE;


WimaxT_Modulation_Info global_mod_info_ptr [] = {{WIMAXC_QPSK_BITS_PER_SYMBOL, MultipathC_QPSK}, 
											   {WIMAXC_16QAM_BITS_PER_SYMBOL, MultipathC_16QAM}, 
											   {WIMAXC_64QAM_BITS_PER_SYMBOL, MultipathC_64QAM},
											   {WIMAXC_BPSK_BITS_PER_SYMBOL, MultipathC_QPSK}};

WimaxT_Coding_Info global_coding_info_ptr [] = {{WIMAXC_CODING_RATE_RATIO_1_2, MultipathC_CC_1_by_2,NO_REPETITION},
											  {WIMAXC_CODING_RATE_RATIO_2_3, MultipathC_CC_2_by_3,NO_REPETITION},
											  {WIMAXC_CODING_RATE_RATIO_3_4, MultipathC_CC_3_by_4,NO_REPETITION},
											  {WIMAXC_CODING_RATE_RATIO_1_1, MultipathC_CC_1_by_2,NO_REPETITION},
											  {WIMAXC_CODING_RATE_RATIO_1_2_REPETITION_2, MultipathC_CC_1_by_2,REPETITION_2},
											  {WIMAXC_CODING_RATE_RATIO_3_4_REPETITION_2, MultipathC_CC_3_by_4,REPETITION_2},   
											  {WIMAXC_CODING_RATE_RATIO_1_2_REPETITION_4, MultipathC_CC_1_by_2,REPETITION_4},
											  {WIMAXC_CODING_RATE_RATIO_3_4_REPETITION_4, MultipathC_CC_3_by_4,REPETITION_4},												  
											  {WIMAXC_CODING_RATE_RATIO_1_2_REPETITION_6, MultipathC_CC_1_by_2,REPETITION_6},
											  {WIMAXC_CODING_RATE_RATIO_3_4_REPETITION_6, MultipathC_CC_3_by_4,REPETITION_6}};


/*	Structure containing the pointers to the sequences	*/
/*	and their length for a perm-zone FFT size pair		*/
/*	This information is not needed once all the BSs		*/
/*	have been scanned and all required subcarr->subchan	*/
/*	maps have been generated.							*/
typedef struct CochannelT_zone_seq_data 
	{	
	int len_permseq1;
	int len_permseq2;
	int len_renumseq;
	int *permseq1;
	int *permseq2;
	int *renumseq;
	} CochannelT_zone_seq_data;

/*	Subcarr->subchan map is an array of integers		*/
/*  The subchannel that the ith data  subcarrier belongs*/
/*	to is given by map(i)								*/
typedef int* CochannelT_subcarr_to_subchan_map;

/*	Subchanel overlap matrix is a 2d array of integers	*/
/*	The (i,j)th element is the number of data subcarrier*/
/*	common to ith and jth subchannel					*/
typedef  int* WimaxT_Subch_Overlap_Matrix;

/*	Each node of the structure carries a pointer to the	*/
/*	subcarr->subchan map corresponding to the permbase	*/
/*	The list is used temporarily when the BSs are sca-	*/
/*	nned to get all zone/permbase combinations. At the	*/
/*	end of the scan list is converted to an array		*/
typedef struct CochannelT_subchannel_map_pointer_list{
	int perm_base;
	CochannelT_subcarr_to_subchan_map subcarr_to_subchan_map;
	struct CochannelT_subchannel_map_pointer_list *next;
}CochannelT_subchannel_map_pointer_list;


/*	Stucture points to the subcarr->subchan map and its	*/
/*	perm base val										*/
typedef struct CochannelT_subchannel_map_pointer_array{
	int perm_base;
	CochannelT_subcarr_to_subchan_map subcarr_to_subchan_map;
}CochannelT_subchannel_map_pointer_array;

/*	Contains pointers to structures specifying location	*/
/*	of subcarr->subchan maps and overlap matrix for all	*/
/*	combinations of zone_types and fft sizes. Those that*/
/*	are not found in the system can be deallocated		*/
CochannelT_zone_perm_data*  global_perm_data [CochannelT_Zone_Type_count][CochannelT_FFT_Size_Count];

/*	Contains pointers to the sequence information for zone	*/
/*	fft size combinations. Needed only for construction	of	*/
/* subcarr->subchan maps. Can be deallocated afterwards.	*/
CochannelT_zone_seq_data*  global_seq_data [CochannelT_Zone_Type_count][CochannelT_FFT_Size_Count];

void print_map(CochannelT_subcarr_to_subchan_map carr2chan_map, CochannelT_zone_perm_data *zone_inf );
void print_overlap_mat(WimaxT_Subch_Overlap_Matrix ovmat,CochannelT_zone_perm_data *zone_inf );
	
	
	
/* PHY Functions */
void
wimax_phy_pk_send (Packet* pkptr, WrlsT_Transmitter_Info* tx_info_ptr, WimaxT_IE* grant_ptr, WimaxT_Shaper_Queue_Elem* sq_elem_ptr, int quantum, int quantum_symbols, double map_creation_time)
	{
	WrlsT_Phy_Mcarrier_Burst_Info* 	busrt_alloc_info_ptr;
	
	FIN (wimax_phy_pk_send(<args>));
	
	/* Decode the burst information from the grant.		*/
 	if (grant_ptr->dimension_type != WimaxC_IE_Type4)
		{
		HarqT_Packet_Info*						harq_pk_info_ptr;
		
		busrt_alloc_info_ptr = wimax_phy_support_burst_info_get (grant_ptr, sq_elem_ptr, tx_info_ptr->protocol_phy_info_ptr, pkptr, 0, map_creation_time);
		if (busrt_alloc_info_ptr->tx_delay <= 0)
			{
			op_prg_mem_free (busrt_alloc_info_ptr);
			op_pk_destroy (pkptr);
			FOUT;
			}
		
		busrt_alloc_info_ptr->svc_flow_ptr = sq_elem_ptr->service_flow_ptr;
		
		/* At this point HARQ Data packets and retransmission packets are processed.	*/
		/* MCS of HARQ Data packets is cached so that retransmission packets can use 	*/
		/* the modulation and coding scheme same as the corresponding transmitted HARQ 	*/
		/* data packets.																*/
		if ((op_pk_nfd_exists (pkptr, "harq information")) && (op_pk_nfd_is_set (pkptr, "harq information")))
			op_pk_nfd_access (pkptr, "harq information", &harq_pk_info_ptr);
		
		wimax_phy_info_for_harq_rtx_process (busrt_alloc_info_ptr,  grant_ptr->purpose,  sq_elem_ptr->service_flow_ptr ,harq_pk_info_ptr);
		
	
		/* Send the packet using the wireless pipeline 		*/
		/* stages.											*/
		wimax_phy_mcarrier_pk_send (pkptr, tx_info_ptr->wrls_phy_info_ptr, 
			tx_info_ptr->mcarrier_mgmt_ptr, busrt_alloc_info_ptr, tx_info_ptr->tx_module_objid);
		}
	else
		{
		/* For Type 4 grant, burst allocation may not be a perfect rectangle. The information about contiguous	*/
		/* series of rectangles is stored in the field sim_pk_frag_info. We need to create a "fake" OPNET		*/
		/* packet for each rectangle and put it in the segmentation buffer. At the receiver, we first reassemble	*/
		/* the packet and obtain the whole MAC PDU before further processing.										*/
		WimaxT_IE_Dim_Type4*			dim4_ptr;
		int								i;
		OpT_Packet_Size					pk_size;
		int								num_grant_symbols;
		int								num_subgrant_symbols;
		Packet*							seg_pkptr;
		Packet*							phys_pkptr;
		OpT_Packet_Size					seg_pk_size;
		double							temp_size;
		Boolean							no_more_segments = OPC_FALSE;
		HarqT_Packet_Info*				harq_pk_info_ptr;
		HarqT_Packet_Info*				copy_harq_pk_info_ptr;
		
		if (op_prg_odb_ltrace_active ("wimax_packet_send"))
			printf ("\n**********************BEGIN PACKET SEND******************");
		
		/* Get the dimension ptr associated with this grant.	*/
		dim4_ptr = (WimaxT_IE_Dim_Type4*) grant_ptr->dimensions_ptr;
		
		/* Find the packet size					*/
		pk_size = op_pk_total_size_get (pkptr);
		
		/* Find the total number of symbols coming with this burst	*/
		num_grant_symbols = dim4_ptr->duration_symbols;
		
		/* HARQ consideration: Cache the HARQ information of this packet. Each segment will be carrying this information with it.	*/
		if ((op_pk_nfd_exists (pkptr, "harq information")) && (op_pk_nfd_is_set (pkptr, "harq information")))
			op_pk_nfd_access (pkptr, "harq information", &harq_pk_info_ptr);
		
		/* First, put this packet in a segmentation buffer.		*/	
		op_sar_segbuf_pk_insert (mac_pdu_segmentation_buffer, pkptr, 0);
		
		if (op_prg_odb_ltrace_active ("wimax_packet_send"))
			printf ("\n\tIncoming packet size "OPC_PACKET_SIZE_FMT" representing %d symbols, num_pkts %d packet ID %d", 
				pk_size, num_grant_symbols, dim4_ptr->num_opnet_pkts, (int) op_pk_id (pkptr));
		
		/* Get the burst allocation for all subbursts	*/
		for (i = 0; i < dim4_ptr->num_opnet_pkts; i++)
			{
			/* Request the appropriate bitranges from the packet put in the segmentation buffer.		*/
			/* We have num_opnet_pkts subbursts and the request element contains the total burst size.	*/
			/* Simply find the proportion of total burst occupied by this packet and request for that	*/
			/* many bits with respect to total packet size.												*/
			
			/* We need to know the symbol space occupied by the current rectangle at hand.				*/
			num_subgrant_symbols = (dim4_ptr->sim_pk_frag_info[i].allocated_symbols/quantum_symbols) *
				dim4_ptr->sim_pk_frag_info[i].allocated_subchannels * quantum;	
			
			if (op_prg_odb_ltrace_active ("wimax_packet_send"))
				printf ("\n\t\tsubgrant symbols %d", num_subgrant_symbols);
				
			if (i < dim4_ptr->num_opnet_pkts - 1)
				{
				temp_size = ((double) num_subgrant_symbols/(double) num_grant_symbols) * pk_size;
				
				/* Despite our best intentions, it is possible that the incoming grant is so large that we get an extremely small packet	*/
				/* This is the most likely outcome of a "tally request". In such cases, simply send the whole packet.						*/
				seg_pk_size = (OpT_Packet_Size) temp_size;
				if (seg_pk_size == 0)
					{
					no_more_segments = OPC_TRUE;
					seg_pk_size = pk_size;
					}
				}
			else
				/* take all remaining bits - slight approximation may occur								*/
				seg_pk_size = op_sar_buf_size (mac_pdu_segmentation_buffer);
				
			/* Take out the segment with seg_pk_size as the specified bit size							*/
			seg_pkptr = op_sar_srcbuf_seg_remove (mac_pdu_segmentation_buffer, seg_pk_size);
			
			/* Set this segment as the 0th field of an OPNET packet. This OPNET packet will be used to carry	*/
			/* the information of burst allocation and physical channels.										*/
			phys_pkptr = op_pk_create_fmt ("wimax_L1_pdu");
			op_pk_total_size_set (phys_pkptr, op_pk_total_size_get (seg_pkptr));
			op_pk_nfd_set_pkt (phys_pkptr, "mpdu_segment", seg_pkptr); 
			
			/* HARQ consideration: Stamp this packet with the fraction of the total size for HARQ chase combining benefit.	*/
			if (grant_ptr->harq_info_ptr != OPC_NIL)
				{
				op_pk_nfd_set (phys_pkptr, "packet fraction", (double) seg_pk_size/(double) pk_size);
			
				/* Finally stamp this packet with the HARQ information of the original packet.						*/
				/* Since each segment goes independently in the pipelines, we need to actually make copies of the harq pk info ptr.	*/
				/* As each packet is destroyed, the copy is also destroyed.															*/			
				
				copy_harq_pk_info_ptr = (HarqT_Packet_Info*) op_prg_cmo_alloc (harq_cat_mem_handle, sizeof (HarqT_Packet_Info));
				
				copy_harq_pk_info_ptr->connection_identifier		= harq_pk_info_ptr->connection_identifier; 				
	
				/* harq_channel_id_ptr is sensitive memory (one time allocation)...better make copies of it and set the correct value from the original memory.					*/
				copy_harq_pk_info_ptr->harq_channel_id_ptr		= (int*) op_prg_cmo_alloc (harq_cat_mem_handle, sizeof (int)); 
				*(copy_harq_pk_info_ptr->harq_channel_id_ptr)	= *(harq_pk_info_ptr->harq_channel_id_ptr);
	
				copy_harq_pk_info_ptr->is_new_transmission		= harq_pk_info_ptr->is_new_transmission;					
				copy_harq_pk_info_ptr->is_decode_success		= harq_pk_info_ptr->is_decode_success; 					
				copy_harq_pk_info_ptr->packet_size				= harq_pk_info_ptr->packet_size;
				
				op_pk_nfd_set (phys_pkptr, "harq information", copy_harq_pk_info_ptr, harq_support_pk_info_mem_copy, 
					harq_support_pk_info_mem_destroy, sizeof (HarqT_Packet_Info));
				}
			
			busrt_alloc_info_ptr = wimax_phy_support_burst_info_get (grant_ptr, sq_elem_ptr, tx_info_ptr->protocol_phy_info_ptr, seg_pkptr, i, 0);
				
			if (op_prg_odb_ltrace_active ("wimax_packet_send"))
				{
				printf ("\n\t\tSegment size "OPC_PACKET_SIZE_FMT" representing %d symbols packet ID %d", 
					seg_pk_size, num_subgrant_symbols, (int) op_pk_id (seg_pkptr));
				printf ("\n\t\tBurst allocation information: Start %lf, TX delay %lf, start channel %d, alloc channels %d",
					busrt_alloc_info_ptr->start_time, busrt_alloc_info_ptr->tx_delay, busrt_alloc_info_ptr->subchnl_start, busrt_alloc_info_ptr->subchnl_count);
				}
			
			if (busrt_alloc_info_ptr->tx_delay <= 0)
				{
				op_prg_mem_free (busrt_alloc_info_ptr);
				op_pk_destroy (pkptr);
				FOUT;
				}
	
			busrt_alloc_info_ptr->svc_flow_ptr = sq_elem_ptr->service_flow_ptr;
			
			/* At this point HARQ Data packets and retransmission packets are processed.	*/
			/* MCS of HARQ Data packets is cached so that retransmission packets can use 	*/
			/* the modulation and coding scheme same as the corresponding transmitted HARQ 	*/
			/* data packets.																*/
			wimax_phy_info_for_harq_rtx_process (busrt_alloc_info_ptr,  grant_ptr->purpose,  sq_elem_ptr->service_flow_ptr ,harq_pk_info_ptr);
						
			wimax_phy_mcarrier_pk_send (phys_pkptr, tx_info_ptr->wrls_phy_info_ptr, 
				tx_info_ptr->mcarrier_mgmt_ptr, busrt_alloc_info_ptr, tx_info_ptr->tx_module_objid);
			
			if (no_more_segments)
				{
				if (op_prg_odb_ltrace_active ("wimax_packet_send"))
					printf ("\n**********************END PACKET SEND******************");
				FOUT;
				}
			}
		
		if (op_prg_odb_ltrace_active ("wimax_packet_send"))
			printf ("\n**********************END PACKET SEND******************");
		}
	
	FOUT;
	}

void
wimax_phy_mcarrier_pk_send (Packet* pkptr, WrlsT_Phy_Chnl_Info* phy_info_ptr, WrlsT_Phy_Mcarrier_Tx_Mgmt* mcarrier_tx_ptr, 
	WrlsT_Phy_Mcarrier_Burst_Info* busrt_alloc_info_ptr, Objid tx_module_objid)
	{
	int output_counduit_index;
		
	/** Inputs:										**/
	/**		pkptr-> Packet to be send through the multicarrier PHY.			**/
	/**		mcarrier_tx_ptr-> Multicarrier tx object.						**/
	/** 	phy_info_ptr-> Contains the configuration of the PHY layer.		**/
	/**						(used by the wrls pipeline stages)				**/
	/**		Burst allocation												**/
	/**			subchnl_start-> First subchannel in the burt allocation		**/
	/**			subchnl_count-> Total number of subchnls in the allocation	**/
	/**			end_of_txmission-> Time when the allocation ends			**/
	/** 																	**/
	/**		Tx module objid													**/
	/**																		**/
	/** This function delivers a packet to the wrls pipeline stages (via 	**/
	/** radio channel). It allows packets to be transmitted in parallel		**/
	/** as in a multicarrier system (e.g. OFDMA). "Conduits" are use to send**/
	/** the packets in "parallel" (e.g. because time overlap).				**/
	/** Before a packet is sent a free conduit is located and reserved for 	**/
	/** the entire transmission of a given burst.							**/
	/** The information about the burst allocation and the PHY layer 		**/
	/** configuration are included in the packet in indexed fields that are	**/
	/** created "on the fly". Once the packet is sent, this framework 		**/
	/** assumes that no more indexed fields will be added into this packet,	**/
	/** otherwise access to the burst information and PHY layer information	**/
	/** from the wrls pipeline stages will fail.							**/
	FIN (wimax_phy_mcarrier_pk_send (<args>));
	
	/* Set the burst allocation information in the packet.		*/
	op_pk_fd_set_ptr (pkptr, mac_access_burst_info_field_index(pkptr), busrt_alloc_info_ptr, 
		0 /*field size zero*/, wrls_burst_info_copy_proc, op_prg_mem_free, sizeof (WrlsT_Phy_Mcarrier_Burst_Info));

	/* Set the PHY channel information associated with this 	*/
	/* transmission into the packet.							*/
	op_pk_fd_set_ptr (pkptr, mac_access_phy_info_field_index(pkptr), phy_info_ptr, 
		0 /*field size zero*/, wimax_phy_info_copy_proc, wimax_phy_info_destroy_proc, sizeof (WrlsT_Phy_Chnl_Info));

	/* Obtain the next available conduit in the mcarrier tx.	*/
	output_counduit_index = wimax_phy_mcarrier_tx_conduit_index_get (mcarrier_tx_ptr, op_sim_time () + busrt_alloc_info_ptr->start_time, 
		op_sim_time () + busrt_alloc_info_ptr->start_time + busrt_alloc_info_ptr->tx_delay);

	/* Deliver the packet to the radio tx module, use the next	*/
	/* available conduit for this transmission.					*/
	op_pk_deliver_delayed (pkptr, tx_module_objid, output_counduit_index, busrt_alloc_info_ptr->start_time);
		
	FOUT
	}

int
wimax_phy_mcarrier_tx_conduit_index_get (WrlsT_Phy_Mcarrier_Tx_Mgmt* mcarrier_mgmt_ptr, double start_time, double end_time)
	{
	int next_available_index = 0;
	int	conduit_index;
	
	/** Returns the next available conduit.				**/
	FIN (wimax_phy_mcarrier_tx_conduit_index_get ());
	
	/* Loop though the conduits.						*/
	for (conduit_index = 0; conduit_index < mcarrier_mgmt_ptr->conduit_count; conduit_index++)
		{
		/* Check if the current conduit is available.	*/
		if (mcarrier_mgmt_ptr->conduit_idle_time_array [mcarrier_mgmt_ptr->next_conduit_index] < start_time)
			{
			/* Update the end of transmission in this 	*/
			/* conduit.									*/
			mcarrier_mgmt_ptr->conduit_idle_time_array [mcarrier_mgmt_ptr->next_conduit_index] = end_time;
			
			/* Return the index to the current conduit.	*/
			FRET (mcarrier_mgmt_ptr->next_conduit_index);
			}
		
		/* Move to the next conduit.					*/	
		mcarrier_mgmt_ptr->next_conduit_index = (mcarrier_mgmt_ptr->next_conduit_index + 1) % mcarrier_mgmt_ptr->conduit_count; 
		}
	
	/* If we loop through the entire set of conduits,	*/
	/* it means that there are no available conduits	*/
	/* left. This is an unexpected case.				*/
	op_sim_end ("Multicarrier transmission error:", "  Number of conduits is less than the allocated subchannels.", OPC_NIL, OPC_NIL);
	
	/* This line is not ejecuted.						*/
	FRET (next_available_index);
	}

void*
wrls_burst_info_copy_proc (void* busrt_alloc_info_vptr, size_t PRG_ARG_UNUSED (size))
	{
	WrlsT_Phy_Mcarrier_Burst_Info* busrt_alloc_info_ptr = (WrlsT_Phy_Mcarrier_Burst_Info *) busrt_alloc_info_vptr;
	WrlsT_Phy_Mcarrier_Burst_Info* copy_burst_alloc_info_ptr;
	
	FIN (wrls_burst_info_copy_proc (<args>));
	
	/* Allocate memory to store the copy.				*/
	copy_burst_alloc_info_ptr = (WrlsT_Phy_Mcarrier_Burst_Info *) op_prg_pmo_alloc (burst_alloc_info_field_pmh);
	
	/* Verify that the memory was allocated.			*/
	if (copy_burst_alloc_info_ptr == OPC_NIL)
		{
		op_sim_end ("Error in multicarrier physical layer code.", 
					"Unable to allocate memory for copying subchannel allocation field.",
					OPC_NIL, OPC_NIL);
		}
	
	/* Make the copy.									*/
	*copy_burst_alloc_info_ptr = *busrt_alloc_info_ptr;

	/* Return the copy.									*/
	FRET (copy_burst_alloc_info_ptr);
	}

void*
wimax_phy_info_copy_proc (void* phy_info_vptr, size_t PRG_ARG_UNUSED (size))
	{
	WrlsT_Phy_Chnl_Info* phy_info_ptr = (WrlsT_Phy_Chnl_Info *) phy_info_vptr;
	
	FIN (wimax_phy_info_copy_proc (<args>));

	/* For a given tx, the PHY infromation is stored in the	*/
	/* same place. It does not change at all. It is never	*/
	/* destrotyed.											*/
	
	/* Return the original pointer.							*/
	FRET (phy_info_ptr);
	}

void
wimax_phy_info_destroy_proc (void* PRG_ARG_UNUSED(phy_info_vptr))
	{
	FIN (wimax_phy_info_destroy_proc (<args>));

	/* For a given tx, the PHY infromation is stored in the	*/
	/* same place. It does not change at all. It is never	*/
	/* destrotyed.											*/
	
	/* Return the original pointer.							*/
	FOUT;
	}	

WrlsT_Rx_State_Info*
wimax_phy_rx_state_init (Objid mac_objid, WrlsT_Phy_Chnl_Info* wrls_phy_chnl_info_ptr)
	{
	WrlsT_Rx_State_Info* rx_state_info_ptr ;
	Objid rx_module_objid;
	
	FIN (wimax_phy_rx_state_init ());
	
	/* Allocate memory for the Tx object.						*/
	rx_state_info_ptr =  (WrlsT_Rx_State_Info *) op_prg_cmo_alloc (wimax_phy_catmem_handle, sizeof (WrlsT_Rx_State_Info));

	rx_state_info_ptr->wrls_phy_info_ptr = wrls_phy_chnl_info_ptr;
	
	rx_state_info_ptr->measurement_module_ptr = (WrlsT_Measurement_Module *) op_prg_cmo_alloc (wimax_phy_catmem_handle, sizeof (WrlsT_Measurement_Module));
	
	/* Set up the hashes needed for channel quality measurements. */
	rx_state_info_ptr->measurement_module_ptr->channel_qmeasure_set[WimaxC_RSSI] = prg_bin_hash_table_create (6, sizeof (int)); 
	rx_state_info_ptr->measurement_module_ptr ->channel_qmeasure_set[WimaxC_CINR] = prg_bin_hash_table_create (6, sizeof (int)); 
		
	/* Obtain the objid of the radio tx module associated with the	*/
	/* current MAC.													*/
	rx_module_objid = op_topo_assoc (mac_objid,	OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_RARX, 0);

	op_ima_obj_state_set (rx_module_objid, rx_state_info_ptr);
		
	FRET (rx_state_info_ptr);
	}
	
WrlsT_Transmitter_Info* 
wimax_phy_tx_info_init (Objid mac_objid, const WimaxT_Phy_Profile* wimax_phy_prof_ptr, WimaxT_BS_ID bs_id, WimaxT_Data_Plane_Config* data_plane_ptr, int permbase, WrlsT_Rx_State_Info** rx_state_info_pptr)
	{
	WrlsT_Transmitter_Info*	wrls_tx_info_ptr;
	WimaxT_Frequency_Division*		freq_info_ptr;
	
	FIN (wimax_phy_tx_info_init ());

	/* If not ready, define a memory category for wrls PHY.	*/
	if (wimax_phy_catmem_handle == OPC_NIL)
		{
		wimax_phy_catmem_handle = op_prg_cmo_define ("Wireless PHY Memory Pool");
		}
	
	/* Initialize the global multipath channel model.		*/
	if (global_mpath_channel_model_ready == OPC_FALSE)
		wimax_phy_mpath_channel_models_init ();
	
	if (global_sc_modulation_curves_ready == OPC_FALSE)
		wimax_phy_sc_modulation_tables_init ();
	
	/* Allocate memory for the Tx object.						*/
	wrls_tx_info_ptr =  (WrlsT_Transmitter_Info *) op_prg_cmo_alloc (wimax_phy_catmem_handle, sizeof (WrlsT_Transmitter_Info));

	/* Obtain the objid of the radio tx module associated with the	*/
	/* current MAC.													*/
	wrls_tx_info_ptr->tx_module_objid = op_topo_assoc (mac_objid,	OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_RATX, 0);

	/* Initialize theconduits used for parallel transmissions	*/
	/* in the multicarrier system.								*/
	wrls_tx_info_ptr->mcarrier_mgmt_ptr = (WrlsT_Phy_Mcarrier_Tx_Mgmt *) wimax_phy_mcarrier_tx_mgmt_init (mac_objid);
	
	wrls_tx_info_ptr->wrls_phy_info_ptr = (WrlsT_Phy_Chnl_Info *) wimax_phy_chnl_info_init (mac_objid, wimax_phy_prof_ptr, bs_id, data_plane_ptr, permbase);
	
	wrls_tx_info_ptr->protocol_phy_info_ptr	= wimax_phy_prof_ptr;

	/* Some settings are different for BSs SSs.					*/
	if (data_plane_ptr->node_mac_role == WIMAX_SS_ROLE)
		{
		freq_info_ptr = wrls_tx_info_ptr->protocol_phy_info_ptr->ul_freq_division_ptr;
		}
	else
		{		
		freq_info_ptr = wrls_tx_info_ptr->protocol_phy_info_ptr->dl_freq_division_ptr;
		}

	/* Subchannel information is available only in OFDMA.		*/
	if (wimax_phy_prof_ptr->type == WimaxC_OFDMA)
		{			
		wrls_tx_info_ptr->wrls_phy_info_ptr->subchnl_tx_pwr_watts = 
			wrls_tx_info_ptr->wrls_phy_info_ptr->total_tx_power_watts / 
		    	freq_info_ptr->num_subchannels;

		/* Write the initial subchannel power value.			*/		
		op_stat_write (wrls_tx_info_ptr->wrls_phy_info_ptr->subchnl_tx_power_stathdl, 10.0 * log10 (wrls_tx_info_ptr->wrls_phy_info_ptr->subchnl_tx_pwr_watts * 1000));
		
		wrls_tx_info_ptr->wrls_phy_info_ptr->subcarriers_per_subchnl = freq_info_ptr->num_subcarriers_per_subch;
		}
	else
		{
		/* For SC the Tx power is always considered the total BW power.	*/
		/* Assign the entire power to the subchnl_tx_pwr_watts variable	*/
		/* and make the number of subchannels = 1. Their multiplication	*/
		/* will be used as the power for the current frame.				*/
		wrls_tx_info_ptr->wrls_phy_info_ptr->subchnl_tx_pwr_watts = wrls_tx_info_ptr->wrls_phy_info_ptr->total_tx_power_watts;
		wrls_tx_info_ptr->wrls_phy_info_ptr->subcarriers_per_subchnl = -1;
		}

	/* Write the initial power value.									*/
	op_stat_write (wrls_tx_info_ptr->wrls_phy_info_ptr->total_tx_power_stathdl, 10.0 * log10 (wrls_tx_info_ptr->wrls_phy_info_ptr->total_tx_power_watts * 1000));
	
	wrls_tx_info_ptr->wrls_phy_info_ptr->bw_per_subcarrier =  
		(double) ((double)(wrls_tx_info_ptr->protocol_phy_info_ptr->bandwidth * 1000000.0) / (double) wrls_tx_info_ptr->protocol_phy_info_ptr->num_subcarriers);


	wrls_tx_info_ptr->wrls_phy_info_ptr->total_bw =  
		(double)(wrls_tx_info_ptr->protocol_phy_info_ptr->bandwidth * 1000000.0);
	
	/* Associate the wireless channel of this node with its 	*/
	/* receiver as well.										*/
	*rx_state_info_pptr = wimax_phy_rx_state_init (mac_objid, wrls_tx_info_ptr->wrls_phy_info_ptr);
	
	FRET (wrls_tx_info_ptr);
	}

WrlsT_Phy_Chnl_Info*
wimax_phy_chnl_info_init (Objid mac_objid, const WimaxT_Phy_Profile* wimax_phy_prof_ptr, WimaxT_BS_ID bs_id, WimaxT_Data_Plane_Config* data_plane_ptr, int permbase)
	{
	WrlsT_Phy_Chnl_Info*	wrls_phy_info_ptr;
	char					stat_key_str[256];
	Objid					comp_attr_objid; 
	
	FIN (wimax_phy_chnl_info_init ());
	
	/* Allocate memory for the Tx object.						*/
	wrls_phy_info_ptr =  (WrlsT_Phy_Chnl_Info *) op_prg_cmo_alloc (wimax_phy_catmem_handle, sizeof (WrlsT_Phy_Chnl_Info));
	
	/* Initialize the cochannel interference tables used in OFDMA.	*/
	/* Otherwise, set it to NIL (SC case).							*/	
	if (wimax_phy_prof_ptr->type == WimaxC_OFDMA)
		wrls_phy_info_ptr->co_chnl_inoise_info_ptr = (CochannelT_Zone_Perm_Info_Elem *) wimax_phy_co_chnl_inoise_info_init (mac_objid, wimax_phy_prof_ptr, data_plane_ptr, permbase);
	else
		wrls_phy_info_ptr->co_chnl_inoise_info_ptr = OPC_NIL;
	
	wrls_phy_info_ptr->group_id = bs_id;

	/* Get the values of the attributes that specify an average		*/
	/* antenna gain value, if any, and total transmission power for	*/
	/* the node.													*/
	op_ima_obj_attr_get_dbl (mac_objid, "Maximum Transmission Power (W)", &(wrls_phy_info_ptr->total_tx_power_watts));
	op_ima_obj_attr_get_dbl (mac_objid, "Antenna Gain (dBi)",     &(wrls_phy_info_ptr->antenna_gain));

	/* Get the height of the node.									*/
	op_ima_obj_attr_get_dbl (op_topo_parent (mac_objid), "altitude", &(wrls_phy_info_ptr->height));
	
	if (data_plane_ptr->node_mac_role == WIMAX_SS_ROLE)
		{
		/* Get the power step necessary in ranging. */
		op_ima_obj_attr_get_objid (mac_objid, "SS Parameters", &comp_attr_objid); 
		comp_attr_objid = op_topo_child (comp_attr_objid, OPC_OBJTYPE_GENERIC, 0); 
		op_ima_obj_attr_get_dbl (comp_attr_objid, "Ranging Power Step", &(wrls_phy_info_ptr->total_tx_power_step_watts));
		wrls_phy_info_ptr->total_tx_power_step_watts /= 1000; 
		
		wrls_phy_info_ptr->comm_direction = WIMAXC_UPLINK;
		wrls_phy_info_ptr->pathloss_info_ptr = (WrlsT_Pathloss_Info *) wimax_phy_pathloss_info_init (mac_objid, wimax_phy_prof_ptr);
		
		/* Create the channel instance related to this SS. Currently, the channel  */
		/* instance associated with an SS describes both the UL channel from the   */
		/* SS to the BS and the downlink channel from the BS to the SS. 		   */
		/* As part of the creation, the channel instance is inserted into a global */
		/* structure used to evolve the channel states in time. 				   */
		wrls_phy_info_ptr->multipath_info_ptr = (MultipathT_Channel_Instance *) wimax_phy_mpath_channel_instance_create (mac_objid);
		}
	else
		{
		wrls_phy_info_ptr->comm_direction = WIMAXC_DOWNLINK;
		}
	
	/* Prepare the statistic annotation. */
	sprintf (stat_key_str, "%s [%s]", 		data_plane_ptr->node_name_str,
		wrls_phy_info_ptr->comm_direction == WIMAXC_UPLINK ? "UL":"DL");

	wrls_phy_info_ptr->mac_objid = mac_objid;
	wrls_phy_info_ptr->phy_type	= wimax_phy_prof_ptr->type;

	wrls_phy_info_ptr->snr_db_ul_stathdl = op_stat_reg ("WiMAX PHY.Uplink SNR (dB)", 	OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);		
	wrls_phy_info_ptr->snr_db_dl_stathdl = op_stat_reg ("WiMAX PHY.Downlink SNR (dB)", 	OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);			
	
	wrls_phy_info_ptr->pkt_drop_ul_stathdl = op_stat_reg ("WiMAX PHY.Uplink Packets Dropped (packets/sec)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);		
	wrls_phy_info_ptr->pkt_drop_dl_stathdl = op_stat_reg ("WiMAX PHY.Downlink Packets Dropped (packets/sec)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);		
	
	wrls_phy_info_ptr->ber_db_ul_stathdl = op_stat_reg ("WiMAX PHY.Uplink BER", 	OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);			
	wrls_phy_info_ptr->ber_db_dl_stathdl = op_stat_reg ("WiMAX PHY.Downlink BER", 	OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);			

	wrls_phy_info_ptr->pathloss_stathdl = op_stat_reg ("WiMAX PHY.Pathloss (dB)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);		

	wrls_phy_info_ptr->subchnl_tx_power_stathdl  = op_stat_reg ("WiMAX PHY.Subchnl Tx Power (dBm)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);		
	wrls_phy_info_ptr->total_tx_power_stathdl = op_stat_reg ("WiMAX PHY.Total Tx Power (dBm)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);	
	
	wrls_phy_info_ptr->cqich_cinr_quantized_stathdl = op_stat_reg ("WiMAX PHY.Quantized CQI SNR (dB)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);	
	
	/* For OFDMA collect BLER instead of BER.					*/
	if (wimax_phy_prof_ptr->type == WimaxC_OFDMA)
		{
		op_stat_rename (wrls_phy_info_ptr->ber_db_ul_stathdl, "Uplink BLER");
		op_stat_rename (wrls_phy_info_ptr->ber_db_dl_stathdl, "Downlink BLER");
		}
		
	/* Allocate memory for MAC PDU segmentation buffer.							*/
	/* This segmentation buffer is another hierarchical segment of an			*/
	/* MAC PDU segment. This is done because in DL OFDMA cases, we may			*/
	/* have nonrectangular bursts, which are broken into pieces of rectangles	*/
	/* Each such rectangle is represented by a segment. This is done for purely	*/
	/* simulation accuracy. Such a segmentation also does not affect results.	*/
	mac_pdu_segmentation_buffer = op_sar_buf_create (OPC_SAR_BUF_TYPE_SEGMENT, OPC_SAR_BUF_OPT_DEFAULT);
	 
	FRET (wrls_phy_info_ptr);
	}

WrlsT_Pathloss_Info*
wimax_phy_pathloss_info_init (Objid mac_objid, const WimaxT_Phy_Profile* wimax_phy_prof_ptr)
	{
	Objid					compound_attr_objid;
	WrlsT_Pathloss_Info*	pathloss_info_ptr;
	
	FIN (wimax_phy_pathloss_info_init ());
	
	/* Allocate memory for the pathloss object.						*/
	pathloss_info_ptr =  (WrlsT_Pathloss_Info *) op_prg_cmo_alloc (wimax_phy_catmem_handle, sizeof (WrlsT_Pathloss_Info));
	
	op_ima_obj_attr_get (mac_objid, "SS Parameters", &compound_attr_objid); 
	compound_attr_objid = op_topo_child (compound_attr_objid, OPC_OBJTYPE_GENERIC, 0);
	
	op_ima_obj_attr_get (compound_attr_objid, "Pathloss Parameters", &compound_attr_objid); 
	compound_attr_objid = op_topo_child (compound_attr_objid, OPC_OBJTYPE_GENERIC, 0);

	op_ima_obj_attr_get_int32 (compound_attr_objid, "Pathloss Model", &pathloss_info_ptr->model.type); 
	op_ima_obj_attr_get_int32 (compound_attr_objid, "Terrain Type (Suburban Fixed)", &pathloss_info_ptr->model.terrain_type); 
	op_ima_obj_attr_get_dbl (compound_attr_objid, "Shadow Fading Standard Deviation", &pathloss_info_ptr->shadow_fading_std_dev_db);
	
	/* Check if shadow fading was disabled by the user.				*/
	if (pathloss_info_ptr->shadow_fading_std_dev_db == -1)
		{
		/* Shadow fading is disabled.								*/
		pathloss_info_ptr->shadow_fading_db = 0;
		}
	else
		{
		/* Shadow fading is enabled, load a normal distribution		*/
		/* handler.													*/
		if (pathloss_info_ptr->normal_dist_ptr == OPC_NIL)
			{
			/* Load a normal distribution handler for this channel.	*/
			/* Compute variance based on the standard deviation and	*/
			/* use a zero mean.										*/
			pathloss_info_ptr->normal_dist_ptr = op_dist_load ("fast_normal", 0, 
				pathloss_info_ptr->shadow_fading_std_dev_db * pathloss_info_ptr->shadow_fading_std_dev_db);	
			}
	
		/* Generate the initial shadow fading value for this channel.*/
		pathloss_info_ptr->shadow_fading_db = op_dist_outcome (pathloss_info_ptr->normal_dist_ptr);
		}
	
	/* Use the central frequency for pathloss computations. Read	*/
	/* the WiMAC PHY parameters to access the frequency settings.	*/ 
	pathloss_info_ptr->frequency = (wimax_phy_prof_ptr->base_frequency * 1000000000.0)
		+ ((wimax_phy_prof_ptr->bandwidth * 1000000)/2);
	
	FRET (pathloss_info_ptr);
	}

CochannelT_Zone_Perm_Info_Elem*
wimax_phy_co_chnl_inoise_info_init (Objid mac_objid, const WimaxT_Phy_Profile* wimax_phy_prof_ptr, WimaxT_Data_Plane_Config* data_plane_ptr, int permbase)
	{
	CochannelT_Zone_Perm_Info_Elem*	co_chnl_inoise_info_ptr;
	CochannelT_Zone_Perm_Info_Elem	dummy_co_chnl_inoise_info;
	
	FIN (wimax_phy_co_chnl_inoise_info_init ());
	
	/* Allocate memory for the pathloss object.						*/
	co_chnl_inoise_info_ptr =  (CochannelT_Zone_Perm_Info_Elem *) op_prg_cmo_alloc (wimax_phy_catmem_handle, sizeof (CochannelT_Zone_Perm_Info_Elem));
	
	if (op_prg_odb_ltrace_active ("wimax_phy_init"))
		{
		char msg[256];
		
		sprintf (msg, "[%s] MAC[%d]  wimax_phy_ptr[%p] data_plane_ptr[%p]  perm_base[%d] CO-CHNL INFO PTR[%p]\n",
			data_plane_ptr->node_name_str, (int) mac_objid, wimax_phy_prof_ptr, data_plane_ptr, permbase, co_chnl_inoise_info_ptr);
		
		op_prg_odb_print_major ("INITIALIZING CO-CHNL INTERFERENCE MODULE", msg, OPC_NIL);
		}
	
	/* The permbase might not be known at the time of this call */
/*	if (WIMAXC_PERMBASE_INVALID != permbase)
		{
		if (data_plane_ptr->node_mac_role == WIMAX_SS_ROLE)
			{
			wimax_phy_cochnl_subchan_map_add (wimax_phy_prof_ptr->ul_freq_division_ptr->zone_usage_mode ,wimax_phy_prof_ptr->fft_index, permbase, co_chnl_inoise_info_ptr);
			}
		else
			{
			wimax_phy_cochnl_subchan_map_add (wimax_phy_prof_ptr->dl_freq_division_ptr->zone_usage_mode ,wimax_phy_prof_ptr->fft_index, permbase, co_chnl_inoise_info_ptr);
			}
		}
*/	
	
	/* The permbase might not be known at the time of this call */
	if (WIMAXC_PERMBASE_INVALID != permbase)
		{
		if (data_plane_ptr->node_mac_role != WIMAX_SS_ROLE)
			{
			wimax_phy_cochnl_subchan_map_add (wimax_phy_prof_ptr->ul_freq_division_ptr->zone_usage_mode ,wimax_phy_prof_ptr->fft_index, permbase, &dummy_co_chnl_inoise_info);
			wimax_phy_cochnl_subchan_map_add (wimax_phy_prof_ptr->dl_freq_division_ptr->zone_usage_mode ,wimax_phy_prof_ptr->fft_index, permbase, co_chnl_inoise_info_ptr);
			}
		}
		
	
	FRET (co_chnl_inoise_info_ptr);
	}


WrlsT_Phy_Mcarrier_Tx_Mgmt*
wimax_phy_mcarrier_tx_mgmt_init (Objid mac_objid)
	{
	WrlsT_Phy_Mcarrier_Tx_Mgmt*	mcarrier_tx_ptr;
	Objid					tx_chnl_cmpd_id = 0;
	Objid					ratx_mod_objid;
	int						num_tx_chnls;
	
	FIN (wimax_phy_mcarrier_tx_init (<args>));
	
	/* Determine the maximum number of conduits needed at a given	*/
	/* time.														*/
	
	/* Obtain the objid of the radio tx module associated with the	*/
	/* current MAC.													*/
	ratx_mod_objid = op_topo_assoc (mac_objid,	OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_RATX, 0);
	
	/* Obtain the objid of the channel comound attribute.			*/		
	op_ima_obj_attr_get (ratx_mod_objid, "channel", &tx_chnl_cmpd_id);
	
	/* Count the number of channels in the tx.						*/
	num_tx_chnls = op_topo_child_count (tx_chnl_cmpd_id, OPC_OBJTYPE_RATXCH);
	
	/* Allocate memory for the conduit object.						*/
	mcarrier_tx_ptr =  (WrlsT_Phy_Mcarrier_Tx_Mgmt *) op_prg_cmo_alloc (wimax_phy_catmem_handle, sizeof (WrlsT_Phy_Mcarrier_Tx_Mgmt));

	/* Initialize the counduit count to the number of available 	*/
	/* channels.													*/
	mcarrier_tx_ptr->conduit_count = num_tx_chnls;
	
	/* Initialize the index of the nex conduit to 0.				*/
	mcarrier_tx_ptr->next_conduit_index = 0;
	
	/* Allocate memory for all possible conduits. This memory is 	*/
	/* used	to store the time a given conduit will become idle.		*/
	mcarrier_tx_ptr->conduit_idle_time_array = (double *) op_prg_mem_alloc (num_tx_chnls * sizeof (double)); 
	
	
	if (op_prg_odb_ltrace_active ("wimax_phy_init"))	
		{
		char msg1 [256];
		
		sprintf (msg1, "MAC[%f]  #conduits[%d]  next conduit[%d]", (double) mac_objid, mcarrier_tx_ptr->conduit_count, mcarrier_tx_ptr->next_conduit_index);
		op_prg_odb_print_major ("Initializing Mcarrier Mgmt Object for MAC", msg1, OPC_NIL);
		}
	
	/* Check if the pool memory has not been initialized.			*/	
	if (!burst_alloc_info_field_pool_memory_ready_flag)
		{
		/* Create the pool memory handler for burst allocation.		*/
		burst_alloc_info_field_pmh = op_prg_pmo_define ("Multicarrier burst allocation information", sizeof (WrlsT_Phy_Mcarrier_Burst_Info), 1024);		
		
		/* The pooled memory handler should be created just once.	*/	
		burst_alloc_info_field_pool_memory_ready_flag = OPC_TRUE;
		}

	FRET (mcarrier_tx_ptr);
	}
	
WrlsT_Phy_Mcarrier_Burst_Info*	
wimax_phy_support_burst_info_get (WimaxT_IE* ie_elem_ptr, WimaxT_Shaper_Queue_Elem* sq_elem_ptr, const WimaxT_Phy_Profile* wimax_phy_prof_ptr, Packet* pkptr, int pkt_num, double map_creation_time)
	{
	WrlsT_Phy_Mcarrier_Burst_Info*	busrt_alloc_info_ptr;
	
	FIN (wimax_phy_support_burst_info_get (<args>));
		
	/* Decode the grant information and fill the burst fields:	*/
	/* subchnl start and count, delay, modulation and coding	*/
	/* indexes.													*/	
	switch (ie_elem_ptr->dimension_type)
		{
		case WimaxC_IE_Type1:
			busrt_alloc_info_ptr = wimax_phy_support_sc_burst_info_get (ie_elem_ptr, wimax_phy_prof_ptr);
			break;
		case WimaxC_IE_Type2:
			busrt_alloc_info_ptr = wimax_phy_support_ofdma_dl_burst_info_get (ie_elem_ptr, wimax_phy_prof_ptr, pkt_num);		
			break;
		
		/* A type 3 IE is for the UL. In this case, the burst has arrived after transmission delay of the MAP. The start time of the original	*/
		/* burst is relative to the frame, so actual start time must be adjusted against the global clock. For this, the map creation time		*/
		/* must be made available to the burst_info_get function for type 3 dimension IE. This is not needed for DL, because grants are decoded	*/
		/* locally and 0 delay passed between MAP creation and filling of the grants with packets.												*/
		case WimaxC_IE_Type3:
			busrt_alloc_info_ptr = wimax_phy_support_ofdma_ul_burst_info_get (ie_elem_ptr, wimax_phy_prof_ptr, map_creation_time);		
			break;	
		case WimaxC_IE_Type4:
			busrt_alloc_info_ptr = wimax_phy_support_ofdma_dl_burst_info_get (ie_elem_ptr, wimax_phy_prof_ptr, pkt_num);		
			break;
		case WimaxC_IE_Type_Invalid:
			op_sim_end ("Invalid IE Type when decoding the burst allocation information from the MAP.", "Simulation will stop.", "","");
			break;
		}
		
	/* Keep access to the service flow.							*/
	busrt_alloc_info_ptr->conn_tx_ptr = sq_elem_ptr;
	
	/* Modulation and coding may change store the current 		*/
	/* modulation and coding indexes.							*/
	busrt_alloc_info_ptr->coding_index = (*(sq_elem_ptr->service_flow_ptr->coding_info_pptr))->coding_index;
	busrt_alloc_info_ptr->modulation_index =  (*(sq_elem_ptr->service_flow_ptr->mod_info_pptr))->modulation_index;
	busrt_alloc_info_ptr->repetition_factor = (*(sq_elem_ptr->service_flow_ptr->coding_info_pptr))->repetition_factor; 
	
	busrt_alloc_info_ptr->data_size_bytes = op_pk_total_size_get (pkptr) / 8.0;

	busrt_alloc_info_ptr->phy_type = wimax_phy_prof_ptr->type;
	busrt_alloc_info_ptr->ofdm_symbol_duration = wimax_phy_prof_ptr->symbol_duration;
	
	if (op_prg_odb_ltrace_active ("wimax_phy_burst"))
		{
		op_prg_odb_print_major ("Decoding burst information:", OPC_NIL);
		wimax_phy_support_burst_info_print (busrt_alloc_info_ptr);
		}

	FRET (busrt_alloc_info_ptr);
	}

WrlsT_Phy_Mcarrier_Burst_Info*	
wimax_phy_support_sc_burst_info_get (WimaxT_IE* ie_elem_ptr, const WimaxT_Phy_Profile* wimax_phy_prof_ptr)
	{
	WrlsT_Phy_Mcarrier_Burst_Info*	burst_alloc_info_ptr;
	WimaxT_IE_Dim_Type1*	dim1_ptr 		= OPC_NIL; 
	
	FIN (wimax_phy_support_sc_burst_info_get (<args>));

	/* Decode the OFDMA DL allocation information.				*/
	dim1_ptr = (WimaxT_IE_Dim_Type1*) ie_elem_ptr->dimensions_ptr; 

	/* Allocate memory for the burst allocation information.	*/
	burst_alloc_info_ptr = (WrlsT_Phy_Mcarrier_Burst_Info *) op_prg_pmo_alloc (burst_alloc_info_field_pmh);
	
	/* Compute the burst parameters.						*/
	burst_alloc_info_ptr->subchnl_start = 0;

	/* There are no subchannels in SC. Assign only one which	*/
	/* represents the entire BW.								*/
	burst_alloc_info_ptr->subchnl_count = 1;

	burst_alloc_info_ptr->tx_delay = ie_elem_ptr->req_elem_ptr->transmission_delay;

	burst_alloc_info_ptr->start_time     = dim1_ptr->start_seconds; 
	
	burst_alloc_info_ptr->is_be_bwr = OPC_FALSE;

	FRET (burst_alloc_info_ptr);
	}

WrlsT_Phy_Mcarrier_Burst_Info*	
wimax_phy_support_ofdma_ul_burst_info_get (WimaxT_IE* ie_elem_ptr, const WimaxT_Phy_Profile* wimax_phy_prof_ptr, double map_creation_time)
	{
	WrlsT_Phy_Mcarrier_Burst_Info*	burst_alloc_info_ptr;
	WimaxT_IE_Dim_Type3*	dim3_ptr 		= OPC_NIL; 
	
	FIN (wimax_phy_support_ofdma_ul_burst_info_get (<args>));

	/* Decode the OFDMA DL allocation information.			*/
	dim3_ptr = (WimaxT_IE_Dim_Type3*) ie_elem_ptr->dimensions_ptr; 

	/* Allocate memory for the burst allocation information.	*/
	burst_alloc_info_ptr = (WrlsT_Phy_Mcarrier_Burst_Info *) op_prg_pmo_alloc (burst_alloc_info_field_pmh);

	/* Compute the burst parameters.						*/
	burst_alloc_info_ptr->subchnl_start = dim3_ptr->start_subchannel;

	burst_alloc_info_ptr->tx_delay = ie_elem_ptr->req_elem_ptr->transmission_delay;

	if (dim3_ptr->allocated_subchannels <= 0)
		burst_alloc_info_ptr->subchnl_count  = 1;
	else
		burst_alloc_info_ptr->subchnl_count = dim3_ptr->allocated_subchannels;

	burst_alloc_info_ptr->start_time     = dim3_ptr->start_seconds; 

	/* Start time correction: In OPNET, by the time the MAP reaches with the burst information to the SS, tx_delay has passed.		*/
	/* The start time stamped in the burst is relative to the start of the burst. We need to correct this start time to sync it 	*/
	/* with the global clock. We know the time of MAP creation, which is the reference of the global clock.							*/
	/* So the new burst start time = start_time + MAP_creation_time - op_sim_time (). Note that we may end up with a negative value.*/
	/* This special case means that the burst is received "after" its real start time has already passed. It is unlikely to occur	*/
	/* in real systems but is possible in OPNET because a packet is transmitted "entirely" after the transmission delay. In a real	*/
	/* system, bits are transmitted and as they are received, they are decoded. Thus the entire transmission delay does not matter.	*/
	/* We simply cannot avoid this simulation limitation. In order for us to recover from this unlikely scenario, we will simply	*/
	/* pretend that start time is 0 and also adjust the transmission delay appropriately so packets are not received outside of the	*/
	/* frame. Again, this special case matters only for the DL in the unlikely scenario that there is no DL MAP at all to protect	*/
	/* the UL burst start time against the transmission delay.																		*/
	burst_alloc_info_ptr->start_time = dim3_ptr->start_seconds + map_creation_time - op_sim_time ();
	
	if (burst_alloc_info_ptr->start_time < 0)
		{
		/* The negative burst start time is the "correction" that needs to be applied to the tx delay.		*/
		burst_alloc_info_ptr->tx_delay -= burst_alloc_info_ptr->start_time;
		
		if (burst_alloc_info_ptr->tx_delay < 0)
			{
			/* We can't have the situation where schedule of the train has arrived after the train has already left the station.	*/
			/* End simulation and ask the users to increase the frame duration.														*/
			op_sim_error (OPC_SIM_ERROR_ABORT, "aborting from wimax_phy_support_ofdma_ul_burst_info_get", 
				"The MAP has arrived at the SS after its burst schedule opportunity has passed completely...increase the frame duration.");
			}
		
		burst_alloc_info_ptr->start_time = 0;
		}
	
	/* If this burst represents a best effort bandwidth request, then set a field inside the burst info.	*/
	/* This will be used in the inoise stage, where best effort BWRs are considered for contention.			*/
	/* In order to find if the purpose is for a CDMA code, note that the "pseudo purpose" has significant	*/
	/* frame digits left shifted to 24 bits, so purpose must be at least greater than or equal to 2^23.		*/
	if (ie_elem_ptr->purpose >= WIMAXC_MINIMUM_CDMA_BWR_PURPOSE)
		burst_alloc_info_ptr->is_be_bwr = OPC_TRUE;
	else
		burst_alloc_info_ptr->is_be_bwr = OPC_FALSE;
	
	FRET (burst_alloc_info_ptr);
	}

void
wimax_phy_support_burst_info_print (WrlsT_Phy_Mcarrier_Burst_Info* burst_ptr)	
	{
	char	msg1[256], msg2[256];
	FIN (wimax_phy_support_burst_info_print ());

	sprintf (msg1, "Subchnl: Start[%d] Count[%d] Pwr[%f]W -- Time: Start[%f] Delay[%f] ", 
		burst_ptr->subchnl_start, burst_ptr->subchnl_count, 
		burst_ptr->subchnl_tx_pwr_watts, burst_ptr->start_time,
		burst_ptr->tx_delay);
	
	sprintf (msg2, "Phy TYpe[%d], Mod[%d], Cod[%d], Data Size[%f]bytes", 
		burst_ptr->phy_type, burst_ptr->modulation_index, 
		burst_ptr->coding_index,	burst_ptr->data_size_bytes);
	
	op_prg_odb_print_minor (msg1, msg2, OPC_NIL);
		
	FOUT;
	}

WrlsT_Phy_Mcarrier_Burst_Info*	
wimax_phy_support_ofdma_dl_burst_info_get (WimaxT_IE* ie_elem_ptr, const WimaxT_Phy_Profile* wimax_phy_prof_ptr, int pkt_num)
	{
	WrlsT_Phy_Mcarrier_Burst_Info*	burst_alloc_info_ptr;
	WimaxT_IE_Dim_Type2*	dim2_ptr 		= OPC_NIL; 
	WimaxT_IE_Dim_Type4*	dim4_ptr 		= OPC_NIL;
	
	FIN (wimax_phy_support_ofdma_dl_burst_info_get (<args>));
	
	/* Allocate memory for the burst allocation information.	*/
	burst_alloc_info_ptr = (WrlsT_Phy_Mcarrier_Burst_Info *) op_prg_pmo_alloc (burst_alloc_info_field_pmh);
	
	/* Decode the OFDMA DL allocation information.			*/
	if (ie_elem_ptr->dimension_type == WimaxC_IE_Type2)
		{
		dim2_ptr = (WimaxT_IE_Dim_Type2*) ie_elem_ptr->dimensions_ptr; 
		/* Compute the burst parameters.						*/
		burst_alloc_info_ptr->subchnl_start = dim2_ptr->start_subchannel;
		burst_alloc_info_ptr->subchnl_count = dim2_ptr->duration_subchannels;
		
		/* Some opportunities, such as contention ones, */
		/* do not have a valid request element. 		*/
		if (OPC_NIL != ie_elem_ptr->req_elem_ptr)
			burst_alloc_info_ptr->tx_delay = ie_elem_ptr->req_elem_ptr->transmission_delay;
		else
			burst_alloc_info_ptr->tx_delay = 0.0; 
		}
	else
		{
		dim4_ptr = (WimaxT_IE_Dim_Type4*) ie_elem_ptr->dimensions_ptr;
		/* Compute the burst parameters.		*/
		burst_alloc_info_ptr->start_time = dim4_ptr->sim_pk_frag_info[pkt_num].start_seconds;
		burst_alloc_info_ptr->subchnl_start = dim4_ptr->sim_pk_frag_info[pkt_num].start_subchannel;
		burst_alloc_info_ptr->subchnl_count = dim4_ptr->sim_pk_frag_info[pkt_num].allocated_subchannels;
		burst_alloc_info_ptr->tx_delay = dim4_ptr->sim_pk_frag_info[pkt_num].transmission_delay;
		}
	
	burst_alloc_info_ptr->is_be_bwr = OPC_FALSE;

	FRET (burst_alloc_info_ptr);
	}

int 
wimax_phy_support_fft_size_index_get (int num_subcarriers)
	{
	int fft_index = N2048;
	
	/** Converts an FFT size into a predefined index.	**/
	FIN (wimax_phy_support_fft_size_index_get ());
	
	/* The FFT size is the number of subcarriers.		*/	
	switch (num_subcarriers)
		{
		case 2048:
			 fft_index = N2048;
		break;
		case 1024:
			 fft_index = N1024;
		break;
		case 512:
			 fft_index = N512;		
		break;
		case 128:
			 fft_index = N128;		
		break;
		default:
			/* Not a known FFT, return 1024 		*/
			 fft_index = N1024;
		break;
		}

	FRET (fft_index);
	}

int
wimax_phy_modulation_index_get (int bits_per_symbol)
	{
	int modulation_index = 0;
	
	/** Converts bits per symbol (modulation) into a predefined modulation index. **/
	FIN (wimax_phy_modulation_index_get ());

	/* Each modulation fits different count of bits per symbol.	*/
	switch (bits_per_symbol)
		{
		case WIMAXC_BPSK_BITS_PER_SYMBOL:
		case WIMAXC_QPSK_BITS_PER_SYMBOL:
			modulation_index = MultipathC_QPSK;
		break;
		case WIMAXC_16QAM_BITS_PER_SYMBOL:
			modulation_index = MultipathC_16QAM;
		break;
		case WIMAXC_64QAM_BITS_PER_SYMBOL:
			modulation_index = MultipathC_64QAM;
		break;
		default:
			/* Not a known modulation, return QPSK 		*/
			modulation_index = MultipathC_QPSK;
		break;
		}

	FRET (modulation_index);
	}

int
wimax_phy_coding_rate_index_get (double coding_ratio)
	{
	int coding_rate_index = 0;
	
	/** Converts known coding ratio into a predefined coding index. **/
	FIN (wimax_phy_coding_rate_index_get ());
	
	/* Evaluate against different coding ratios and return the corresponding index.	*/
	if (coding_ratio == WIMAXC_CODING_RATE_RATIO_1_2)
		{
		coding_rate_index = MultipathC_CC_1_by_2;
		}
	else if (coding_ratio == WIMAXC_CODING_RATE_RATIO_2_3)
		{
		coding_rate_index = MultipathC_CC_2_by_3;
		}
	else if (coding_ratio == WIMAXC_CODING_RATE_RATIO_3_4)
		{
		coding_rate_index = MultipathC_CC_3_by_4;
		}
	else
		coding_rate_index = MultipathC_CC_1_by_2;

	FRET (coding_rate_index);
	}

WimaxT_Modulation_Info *
wimax_phy_modulation_info_get (int attr_symbol_map_value)
	{
	WimaxT_Modulation_Info * mod_info_ptr = OPC_NIL;
	
	/* Based on the value of the attribute, determine the modulation */
	/* The attribute is Initial Modulation and Coding                */
	FIN (wimax_phy_modulation_info_get (attr_symbol_map_value));
	
	if ((attr_symbol_map_value == WIMAXC_MOD_QPSK_CODING_RATIO_1_2) || 
		(attr_symbol_map_value == WIMAXC_MOD_QPSK_CODING_RATIO_3_4) ||
		(attr_symbol_map_value == WIMAXC_MOD_QPSK_CODING_RATIO_1_2_REPETITION_2) ||
		(attr_symbol_map_value == WIMAXC_MOD_QPSK_CODING_RATIO_3_4_REPETITION_2) ||
		(attr_symbol_map_value == WIMAXC_MOD_QPSK_CODING_RATIO_1_2_REPETITION_4) ||
		(attr_symbol_map_value == WIMAXC_MOD_QPSK_CODING_RATIO_3_4_REPETITION_4) ||
		(attr_symbol_map_value == WIMAXC_MOD_QPSK_CODING_RATIO_1_2_REPETITION_6) ||
		(attr_symbol_map_value == WIMAXC_MOD_QPSK_CODING_RATIO_3_4_REPETITION_6))
		{
		mod_info_ptr = &(global_mod_info_ptr [0]);
		}
	else if ((attr_symbol_map_value == WIMAXC_MOD_16QAM_CODING_RATIO_1_2) ||
		(attr_symbol_map_value == WIMAXC_MOD_16QAM_CODING_RATIO_3_4))
		{
		mod_info_ptr = &(global_mod_info_ptr [1]);
		}
	else if ((attr_symbol_map_value == WIMAXC_MOD_64QAM_CODING_RATIO_1_2) ||
		(attr_symbol_map_value == WIMAXC_MOD_64QAM_CODING_RATIO_2_3) ||
		(attr_symbol_map_value == WIMAXC_MOD_64QAM_CODING_RATIO_3_4))
		{
		mod_info_ptr = &(global_mod_info_ptr [2]);
		}
	else
		{
		mod_info_ptr = &(global_mod_info_ptr [0]);
		}
			
	
	FRET (mod_info_ptr);
	}

WimaxT_Coding_Info *
wimax_phy_coding_info_get (int attr_symbol_map_value)
	{
	WimaxT_Coding_Info * coding_info_ptr = OPC_NIL;
	
	/* Based on the value of the attribute, determine the coding     */
	/* The attribute is Initial Modulation and Coding                */
	FIN (wimax_phy_coding_info_get (attr_symbol_map_value));
	
	if ((attr_symbol_map_value == WIMAXC_MOD_QPSK_CODING_RATIO_1_2) || 
		(attr_symbol_map_value == WIMAXC_MOD_16QAM_CODING_RATIO_1_2) ||
		(attr_symbol_map_value == WIMAXC_MOD_64QAM_CODING_RATIO_1_2))
		{
		coding_info_ptr = &(global_coding_info_ptr [0]);
		}
	else if (attr_symbol_map_value == WIMAXC_MOD_64QAM_CODING_RATIO_2_3)
		{
		coding_info_ptr = &(global_coding_info_ptr [1]);
		}
	else if ((attr_symbol_map_value == WIMAXC_MOD_QPSK_CODING_RATIO_3_4) ||
		(attr_symbol_map_value == WIMAXC_MOD_16QAM_CODING_RATIO_3_4) ||
		(attr_symbol_map_value == WIMAXC_MOD_64QAM_CODING_RATIO_3_4))
		{
		coding_info_ptr = &(global_coding_info_ptr [2]);
		}
	else if (attr_symbol_map_value == WIMAXC_MOD_QPSK_CODING_RATIO_1_2_REPETITION_2)
		{
		 coding_info_ptr = &(global_coding_info_ptr [4]);
		}
	else if (attr_symbol_map_value == WIMAXC_MOD_QPSK_CODING_RATIO_3_4_REPETITION_2)
		{
		 coding_info_ptr = &(global_coding_info_ptr [5]);
		}
	else if (attr_symbol_map_value == WIMAXC_MOD_QPSK_CODING_RATIO_1_2_REPETITION_4)
		{
		 coding_info_ptr = &(global_coding_info_ptr [6]);
		}
	else if (attr_symbol_map_value == WIMAXC_MOD_QPSK_CODING_RATIO_3_4_REPETITION_4)
		{
		 coding_info_ptr = &(global_coding_info_ptr [7]);
		}
	else if (attr_symbol_map_value == WIMAXC_MOD_QPSK_CODING_RATIO_1_2_REPETITION_6)
		{
		 coding_info_ptr = &(global_coding_info_ptr [8]);
		}
	else if (attr_symbol_map_value == WIMAXC_MOD_QPSK_CODING_RATIO_3_4_REPETITION_6)
		{
		 coding_info_ptr = &(global_coding_info_ptr [9]);
		}
	else 
		{
		coding_info_ptr = &(global_coding_info_ptr [0]);
		}
	
	FRET (coding_info_ptr);
	}

void
wimax_phy_mod_coding_strings_get (WimaxT_Modulation_Info * mod_info_ptr, WimaxT_Coding_Info * coding_info_ptr, char * mod_str, char * coding_str)
	{
	FIN (wimax_phy_mod_coding_strings_get);
	
	if (mod_info_ptr && mod_str)
		{
		if (mod_info_ptr->bits_per_symbol == WIMAXC_QPSK_BITS_PER_SYMBOL)
			{
			snprintf (mod_str, 1023, "%s", "QPSK");
			}
		else if (mod_info_ptr->bits_per_symbol == WIMAXC_16QAM_BITS_PER_SYMBOL)
			{
			snprintf (mod_str, 1023, "%s", "16-QAM");
			}
		else if (mod_info_ptr->bits_per_symbol == WIMAXC_64QAM_BITS_PER_SYMBOL)
			{
			snprintf (mod_str, 1023, "%s", "64-QAM");
			}
		else
			{
			snprintf (mod_str, 1023, "%s", "QPSK");
			}
		}
	
	if (coding_info_ptr && coding_str)
		{
		if (coding_info_ptr->coding_rate == WIMAXC_CODING_RATE_RATIO_1_2)
			{
			snprintf (coding_str, 1023, "%s", "1/2");
			}
		else if (coding_info_ptr->coding_rate == WIMAXC_CODING_RATE_RATIO_2_3)
			{
			snprintf (coding_str, 1023, "%s", "2/3");
			}
		else if (coding_info_ptr->coding_rate == WIMAXC_CODING_RATE_RATIO_3_4)
			{
			snprintf (coding_str, 1023, "%s", "1/2");
			}
		else
			{
			snprintf (coding_str, 1023, "%s", "1/2");
			}
		}
	FOUT;
	}


/***************************************************/
/********** SC Support *****************************/
/***************************************************/
void
wimax_phy_sc_modulation_tables_init (void)
    {

    /** This function initializes modulation 		**/
    /** characteristic, for those modulations 		**/
    /** that are being used for SC.                 **/
    FIN (wimax_phy_sc_modulation_tables_init ());

    /*Initialization for QPSK  */
    global_sc_ber_curve [WimaxC_Phy_QPSK]	= op_tbl_modulation_get("qpsk_ber_snr");

    /*Initialization for 16QAM */
    global_sc_ber_curve[WimaxC_Phy_16QAM]	= op_tbl_modulation_get("qam16_ber_snr");
   
    /*Initialization for 64QAM  */
    global_sc_ber_curve[WimaxC_Phy_64QAM]	= op_tbl_modulation_get("qam64_ber_snr");
	
	/* Modulations curves for SC are loaded.		*/
	global_sc_modulation_curves_ready = OPC_TRUE;
		
	FOUT; 
	}



/**************************************************/	
/**********Pathloss computation *******************/
/**************************************************/	
double	
wimax_phy_power_erceg_pathloss_compute (double distance, double lambda, double freq, double mobile_height, double base_station_height, int terrain_type)
	{
	double pathloss;
	double a_term;
	double gamma;
	double delta_pl_f, delta_pl_h;
	double a, b, c;
	static double constant_a_values[3] = {4.6, 4.0, 3.6};
	static double constant_b_values[3] = {0.0075, 0.0065, 0.005};
	static double constant_c_values[3] = {12.6, 17.1, 20.0};
	
	FIN (wimax_phy_power_erceg_pathloss_compute ());

	/* Assign values for a, b, and c, based on the terrain type.	*/
	a = constant_a_values [terrain_type];
	b = constant_b_values [terrain_type];
	c = constant_c_values [terrain_type];	

	/* Make sure the BS height is within the range specified by 	*/
	/* path loss model.												*/	
	if (base_station_height < 10.0)
		base_station_height = 10.0;
	else if (base_station_height > 80.0)
		base_station_height = 80.0;
		
	/* Similarly, make sure that the SS height is also within the 	*/
	/* specified range.												*/
	if (mobile_height < 2.0)
		mobile_height = 2.0;
	else if (mobile_height > 10.0)
		mobile_height = 10.0;

	/* Compute the intersect value.									*/
	a_term = 20 * log10 ((WIMAXC_FOUR_PI * 100)/lambda);
	
	/* Compute the pathloss exponent.								*/
	gamma = (a - (b * base_station_height) + (c / base_station_height));
	
	/* Compute pathloss.											*/
	pathloss = a_term + (10 * gamma * log10 (distance/100));
	
	/* Frequency correction terms.									*/
	/* Frequency should be in Mhz for this correction.				*/
	delta_pl_f = 6 * log10 (freq/(2000.0*1e6));

	/* Compute the antenna height correction term.					*/	
	if (terrain_type == WrlsC_Pathloss_Terrain_C)
		{
		delta_pl_h = -20.0 * log10 (mobile_height/2.0);
		}
	else
		{
		delta_pl_h = -10.8 * log10 (mobile_height/2.0);
		}
			
	/* Apply the frequency and antenna height correction terms.		*/
	pathloss = pathloss + delta_pl_f + delta_pl_h;
	
	FRET (pathloss);
	}

double	
wimax_phy_power_pedestrian_pathloss_compute (double distance, double freq)
	{
	double pathloss;
	
	FIN (wimax_phy_power_pedestrian_pathloss_compute ());

	/* Compute the intersect value.									*/
	pathloss = 40 * log10 (distance/1000) + 30 * log10 (freq/1000000) + 49;
	
	FRET (pathloss);
	}

double	
wimax_phy_power_vehicular_pathloss_compute (double distance, double freq, double base_station_height)
	{
	double pathloss;
	
	FIN (wimax_phy_power_vehicular_pathloss_compute ());

	/* Make sure the BS height is within the range specified by 	*/
	/* path loss model.												*/	
	if (base_station_height < 0)
		base_station_height = 0;
	else if (base_station_height > 50)
		base_station_height = 50;
		
	/* Compute the intersect value.									*/
	pathloss = 40 * (1- (0.004 * base_station_height)) * log10 (distance/1000) 
					- 18 * log10 (base_station_height) 
					+ 21 * log10 (freq/1000000) + 80;
	
	FRET (pathloss);
	}

double	
wimax_phy_pathloss_compute (Packet* pkptr, double prop_distance)
	{
	double				   	pathloss;
	double				   	tx_center_freq;
	double				   	lambda;
	Objid				   	rx_objid;
	WrlsT_Pathloss_Info*	pathloss_info_ptr;
	WrlsT_Rx_State_Info*	rx_state_ptr;
	WrlsT_Phy_Chnl_Info*	phy_chnl_info_ptr;
	double					ss_height, bs_height;
	Stathandle*				pathloss_stathdl_ptr;
	
	FIN (wimax_phy_pathloss_compute());
	
	/* Set the burst allocation information in the packet.		*/
	op_pk_fd_access_read_only_ptr (pkptr, phy_info_field_index(pkptr), (const void**)&phy_chnl_info_ptr); 
	
	/* Retrieve the state information of the receiver channel.				*/
	rx_objid   = op_td_get_int (pkptr, OPC_TDA_RA_RX_OBJID);
	rx_state_ptr = (WrlsT_Rx_State_Info *) op_ima_obj_state_get (rx_objid);

	/* Assign the height of the BS and SS based on the communication	*/
	/* direction.														*/
	if (phy_chnl_info_ptr->comm_direction == WIMAXC_DOWNLINK)
		{
		ss_height = rx_state_ptr->wrls_phy_info_ptr->height;
		pathloss_info_ptr = rx_state_ptr->wrls_phy_info_ptr->pathloss_info_ptr;
		bs_height = phy_chnl_info_ptr->height;		
		pathloss_stathdl_ptr = &(rx_state_ptr->wrls_phy_info_ptr->pathloss_stathdl);
		}
	else
		{
		bs_height = rx_state_ptr->wrls_phy_info_ptr->height;		
		pathloss_info_ptr = phy_chnl_info_ptr->pathloss_info_ptr;
		ss_height = phy_chnl_info_ptr->height;	
		pathloss_stathdl_ptr = &(phy_chnl_info_ptr->pathloss_stathdl);		
		}

	/* Get transmission frequency in Hz.								 */
	tx_center_freq = pathloss_info_ptr->frequency;

	/* Caclculate wavelength (in meters).								 */
	lambda = WIMAXC_C / tx_center_freq;

	switch (pathloss_info_ptr->model.type)
		{
		case WrlsC_Pathloss_Free_Space:
			pathloss = -10* log10((lambda * lambda) / 
				(WIMAXC_SIXTEEN_PI_SQ * prop_distance * prop_distance));
			break;
		case WrlsC_Pathloss_Erceg:	
			/* Ercerg pathloss model.									*/
			pathloss = wimax_phy_power_erceg_pathloss_compute (prop_distance /* meters*/, 
				lambda, tx_center_freq, ss_height/* meters*/, bs_height/* meters*/, pathloss_info_ptr->model.terrain_type);
			break;
		
		case WrlsC_Pathloss_Pedestrian:
			/* ITU predestrian pathloss model.							*/
			pathloss = wimax_phy_power_pedestrian_pathloss_compute (prop_distance, tx_center_freq);
			break;

		case WrlsC_Pathloss_Vehicular:
			/* ITU vehicular pathloss model.							*/		
			pathloss = wimax_phy_power_vehicular_pathloss_compute (prop_distance, tx_center_freq, bs_height);
			break;
		}
	
	/* Add the effect of shadow fading to the pathloss computation		*/
	pathloss += pathloss_info_ptr->shadow_fading_db;
	
	if (op_td_get_int (pkptr, OPC_TDA_RA_MATCH_STATUS) == OPC_TDA_RA_MATCH_VALID)	
		/* Write the pathloss statistic measure.		*/
		op_stat_write ((*pathloss_stathdl_ptr), (double) pathloss);
	
	FRET (pathloss);
	}

/**************************************************/	
/********** Co-channel interference   *************/
/**************************************************/	
void wimax_phy_cochnl_permutation_data_init(void)
	{
	int i,j;

	/**	Initialize the data structures holding the premutation	**/
	/**	information.											**/
	FIN (wimax_phy_cochnl_permutation_data_init ());

	for(i=0;i<CochannelT_Zone_Type_count;i++)
		for(j=0;j<CochannelT_FFT_Size_Count;j++)
			{
			/*	Allocate memory to the pointers		*/
			global_perm_data[i][j] = (CochannelT_zone_perm_data*)op_prg_mem_alloc(sizeof(CochannelT_zone_perm_data));
			global_seq_data[i][j] = (CochannelT_zone_seq_data*)op_prg_mem_alloc(sizeof(CochannelT_zone_seq_data));
	
			/* Initialize the common values			*/
			global_perm_data[i][j]->subchannel_map_pointer_array = OPC_NIL;
			global_perm_data[i][j]->cum_overlap_pointer_matrix = OPC_NIL;
			global_perm_data[i][j]->array_len=0;
			}

	/*	Data for sucarrier->subchan map calcuations	*/

	/* DLFUSC FFT = 2048	*/
	global_perm_data[DLFUSC][N2048]->num_sub_carr = 48;
	global_perm_data[DLFUSC][N2048]->num_sub_chan = 32;
	global_seq_data[DLFUSC][N2048]->len_permseq1 = 32;
	global_seq_data[DLFUSC][N2048]->len_permseq2 = 0;
	global_seq_data[DLFUSC][N2048]->len_renumseq = 0;
	global_seq_data[DLFUSC][N2048]->permseq1 = seq_dl_fusc_2048_perm;
	global_seq_data[DLFUSC][N2048]->permseq2 = OPC_NIL;
	global_seq_data[DLFUSC][N2048]->renumseq = OPC_NIL;
	
	/* DLFUSC FFT = 1024	*/
	global_perm_data[DLFUSC][N1024]->num_sub_carr = 48;
	global_perm_data[DLFUSC][N1024]->num_sub_chan = 16;
	global_seq_data[DLFUSC][N1024]->len_permseq1 = 16;
	global_seq_data[DLFUSC][N1024]->len_permseq2 = 0;
	global_seq_data[DLFUSC][N1024]->len_renumseq = 0;
	global_seq_data[DLFUSC][N1024]->permseq1 = seq_dl_fusc_1024_perm;
	global_seq_data[DLFUSC][N1024]->permseq2 = OPC_NIL;
	global_seq_data[DLFUSC][N1024]->renumseq = OPC_NIL;

	/* DLFUSC FFT = 512 	*/
	global_perm_data[DLFUSC][N512]->num_sub_carr = 48;
	global_perm_data[DLFUSC][N512]->num_sub_chan = 8;
	global_seq_data[DLFUSC][N512]->len_permseq1 = 8;
	global_seq_data[DLFUSC][N512]->len_permseq2 = 0;
	global_seq_data[DLFUSC][N512]->len_renumseq = 0;
	global_seq_data[DLFUSC][N512]->permseq1 = seq_dl_fusc_512_perm;
	global_seq_data[DLFUSC][N512]->permseq2 = OPC_NIL;
	global_seq_data[DLFUSC][N512]->renumseq = OPC_NIL;
	
	/* DLFUSC FFT = 128 	*/
	global_perm_data[DLFUSC][N128]->num_sub_carr = 48;
	global_perm_data[DLFUSC][N128]->num_sub_chan = 2;
	global_seq_data[DLFUSC][N128]->len_permseq1 = 2;
	global_seq_data[DLFUSC][N128]->len_permseq2 = 0;
	global_seq_data[DLFUSC][N128]->len_renumseq = 0;
	global_seq_data[DLFUSC][N128]->permseq1 = seq_dl_fusc_128_perm;
	global_seq_data[DLFUSC][N128]->permseq2 = OPC_NIL;
	global_seq_data[DLFUSC][N128]->renumseq = OPC_NIL;

	/* DLPUSC FFT = 2048	*/
	global_perm_data[DLPUSC][N2048]->num_sub_carr = 24;
	global_perm_data[DLPUSC][N2048]->num_sub_chan = 60;
	global_seq_data[DLPUSC][N2048]->len_permseq1 = 12;
	global_seq_data[DLPUSC][N2048]->len_permseq2 = 8;
	global_seq_data[DLPUSC][N2048]->len_renumseq = 120;
	global_seq_data[DLPUSC][N2048]->permseq1 = seq_dl_pusc_2048_perm1;
	global_seq_data[DLPUSC][N2048]->permseq2 = seq_dl_pusc_2048_perm2;
	global_seq_data[DLPUSC][N2048]->renumseq = seq_dl_pusc_2048_renum;
	
	/* DLPUSC FFT = 1024	*/
	global_perm_data[DLPUSC][N1024]->num_sub_carr = 24;
	global_perm_data[DLPUSC][N1024]->num_sub_chan = 30;
	global_seq_data[DLPUSC][N1024]->len_permseq1 = 6;
	global_seq_data[DLPUSC][N1024]->len_permseq2 = 4;
	global_seq_data[DLPUSC][N1024]->len_renumseq = 60;
	global_seq_data[DLPUSC][N1024]->permseq1 = seq_dl_pusc_1024_perm1;
	global_seq_data[DLPUSC][N1024]->permseq2 = seq_dl_pusc_1024_perm2;
	global_seq_data[DLPUSC][N1024]->renumseq = seq_dl_pusc_1024_renum;

	/* DLPUSC FFT = 512 	*/
	global_perm_data[DLPUSC][N512]->num_sub_carr = 24;
	global_perm_data[DLPUSC][N512]->num_sub_chan = 15;
	global_seq_data[DLPUSC][N512]->len_permseq1 = 5;
	global_seq_data[DLPUSC][N512]->len_permseq2 = 0;
	global_seq_data[DLPUSC][N512]->len_renumseq = 30;
	global_seq_data[DLPUSC][N512]->permseq1 = seq_dl_pusc_512_perm1;
	global_seq_data[DLPUSC][N512]->permseq2 = OPC_NIL;
	global_seq_data[DLPUSC][N512]->renumseq = seq_dl_pusc_512_renum;

	/* DLPUSC FFT = 128 	*/
	global_perm_data[DLPUSC][N128]->num_sub_carr = 24;
	global_perm_data[DLPUSC][N128]->num_sub_chan = 3;
	global_seq_data[DLPUSC][N128]->len_permseq1 = 1;
	global_seq_data[DLPUSC][N128]->len_permseq2 = 0;
	global_seq_data[DLPUSC][N128]->len_renumseq = 6;
	global_seq_data[DLPUSC][N128]->permseq1 = seq_dl_pusc_128_perm1;
	global_seq_data[DLPUSC][N128]->permseq2 = OPC_NIL;
	global_seq_data[DLPUSC][N128]->renumseq = seq_dl_pusc_128_renum;

	/* ULPUSC FFT = 2048	*/
	global_perm_data[ULPUSC][N2048]->num_sub_carr = 48;
	global_perm_data[ULPUSC][N2048]->num_sub_chan = 70;
	global_seq_data[ULPUSC][N2048]->len_permseq1 = 70;
	global_seq_data[ULPUSC][N2048]->len_permseq2 = 0;
	global_seq_data[ULPUSC][N2048]->len_renumseq = 0;
	global_seq_data[ULPUSC][N2048]->permseq1 = seq_ul_pusc_2048_perm;
	global_seq_data[ULPUSC][N2048]->permseq2 = OPC_NIL;
	global_seq_data[ULPUSC][N2048]->renumseq = OPC_NIL;
	
	/* ULPUSC FFT = 1024	*/
	global_perm_data[ULPUSC][N1024]->num_sub_carr = 48;
	global_perm_data[ULPUSC][N1024]->num_sub_chan = 35;
	global_seq_data[ULPUSC][N1024]->len_permseq1 = 35;
	global_seq_data[ULPUSC][N1024]->len_permseq2 = 0;
	global_seq_data[ULPUSC][N1024]->len_renumseq = 0;
	global_seq_data[ULPUSC][N1024]->permseq1 = seq_ul_pusc_1024_perm;
	global_seq_data[ULPUSC][N1024]->permseq2 = OPC_NIL;
	global_seq_data[ULPUSC][N1024]->renumseq = OPC_NIL;

	/* ULPUSC FFT = 512 	*/
	global_perm_data[ULPUSC][N512]->num_sub_carr = 48;
	global_perm_data[ULPUSC][N512]->num_sub_chan = 17;
	global_seq_data[ULPUSC][N512]->len_permseq1 = 17;
	global_seq_data[ULPUSC][N512]->len_permseq2 = 0;
	global_seq_data[ULPUSC][N512]->len_renumseq = 0;
	global_seq_data[ULPUSC][N512]->permseq1 = seq_ul_pusc_512_perm;
	global_seq_data[ULPUSC][N512]->permseq2 = OPC_NIL;
	global_seq_data[ULPUSC][N512]->renumseq = OPC_NIL;

	/* ULPUSC FFT = 128 	*/
	global_perm_data[ULPUSC][N128]->num_sub_carr = 48;
	global_perm_data[ULPUSC][N128]->num_sub_chan = 4;
	global_seq_data[ULPUSC][N128]->len_permseq1 = 4;
	global_seq_data[ULPUSC][N128]->len_permseq2 = 0;
	global_seq_data[ULPUSC][N128]->len_renumseq = 0;
	global_seq_data[ULPUSC][N128]->permseq1 = seq_ul_pusc_128_perm;
	global_seq_data[ULPUSC][N128]->permseq2 = OPC_NIL;
	global_seq_data[ULPUSC][N128]->renumseq = OPC_NIL;

	FOUT;
	}

CochannelT_subcarr_to_subchan_map 
calc_subcarr_to_subchan_map(int zone_type, int fft_size,int perm_base)
	{
	int *cur_perm,*dlpusc_log_to_phy;
	int i,s,k,nk,tot_data_subcarr,base_offset,s_inner,cur_num_subchan,phy_sub;

	CochannelT_zone_perm_data *zone_params = global_perm_data[zone_type][fft_size];
	CochannelT_zone_seq_data *seq_params = global_seq_data[zone_type][fft_size];
	CochannelT_subcarr_to_subchan_map      map_array;

	/**	Function calculating the subcarrier to subchannel map	**/
	/**	for a given zone type - fft size and perm base			**/
	FIN (calc_subcarr_to_subchan_map ());

	tot_data_subcarr = zone_params->num_sub_carr * zone_params->num_sub_chan;
	map_array = (CochannelT_subcarr_to_subchan_map)op_prg_mem_alloc(tot_data_subcarr*sizeof(int));
	cur_num_subchan = zone_params->num_sub_chan;
	cur_perm = seq_params->permseq1;

	switch(zone_type)
		{
		case(DLFUSC):
			for(s=0;s<zone_params->num_sub_chan;s++)
				{
				for(k=0;k<zone_params->num_sub_carr;k++)
					{
					nk = (k + 13*s)%zone_params->num_sub_carr;
					phy_sub =	cur_num_subchan * nk	+  (cur_perm[(((nk % cur_num_subchan) + s ) % cur_num_subchan )] + perm_base)% cur_num_subchan ;
					*(map_array + phy_sub) = s;
					}
				}
		break;

		case(DLPUSC):
			dlpusc_log_to_phy = (int*)op_prg_mem_alloc(seq_params->len_renumseq * sizeof(int));
			for(k=0;k<seq_params->len_renumseq;k++)
				dlpusc_log_to_phy[(seq_params->renumseq)[(k + 13*perm_base)%seq_params->len_renumseq]] = k ;

			for(s=0;s<zone_params->num_sub_chan;s++)
				{
				base_offset = (seq_params->len_permseq1 + seq_params->len_permseq2) * (s / (seq_params->len_permseq1 + seq_params->len_permseq2));
				s_inner = s % (seq_params->len_permseq1 + seq_params->len_permseq2);

				if(s_inner < seq_params->len_permseq1 ) 
					{
					cur_perm = seq_params->permseq1;
					cur_num_subchan = seq_params->len_permseq1;
					}
				else 
					{
					s_inner -= seq_params->len_permseq1;
					base_offset += seq_params->len_permseq1;
					cur_perm = seq_params->permseq2;
					cur_num_subchan = seq_params->len_permseq2;
					}

				for(k=0;k<zone_params->num_sub_carr;k++)
					{
					nk = (k + 13*s_inner)%zone_params->num_sub_carr;
					phy_sub =	cur_num_subchan * nk	+  (cur_perm[(((nk % cur_num_subchan) + s_inner ) % cur_num_subchan )] + perm_base)% cur_num_subchan + base_offset*(zone_params->num_sub_carr);

					phy_sub = 12 * dlpusc_log_to_phy[phy_sub/12] + phy_sub%12;

					*(map_array + phy_sub) = s;

					}
				}
		break;

		case(ULPUSC):
			for(s=0;s<zone_params->num_sub_chan;s++)\
				{
				for(k=0;k<NTILES;k++)
					{
					phy_sub = cur_num_subchan * k +   (cur_perm[(s+k)%cur_num_subchan] + perm_base) % cur_num_subchan;
					for(i=0;i<8;i++)
						*(map_array + phy_sub*8 + i ) = s;
					}
				}
		break;	


		}

FRET (map_array);
}


WimaxT_Subch_Overlap_Matrix
calc_cumulative_overlap_matrix(int map1_index,int map2_index,CochannelT_zone_perm_data* zone_perm_data)
	{
	int i,j,map_length,dim;

	CochannelT_subcarr_to_subchan_map		map1,map2;
	CochannelT_subchannel_map_pointer_array *mapbase;
	WimaxT_Subch_Overlap_Matrix 			overlap_mat;	

	/**	Caclulate the overlap matrix between two perm bases		**/
	/**	given the index in the array which points to the		**/
	/**	subcarr->subchan maps. The overlap matrix c is			**/
	/**	converted to a cumulative overlap matrix C such that	**/
	/**	C(i,j) = Sum(c(x,y)) for all x,y <= i,j respectively	**/
	FIN (calc_cumulative_overlap_matrix ());

	/*	Get the pointers to the subcarr->subchan maps	*/
	mapbase = (CochannelT_subchannel_map_pointer_array*) zone_perm_data->subchannel_map_pointer_array;
	map1 = (mapbase+map1_index)->subcarr_to_subchan_map;
	map2 = (mapbase+map2_index)->subcarr_to_subchan_map;

	/*	The overlap matrix should be nxn where n is the */
	/*	number of subchannels in this zone type. The 	*/
	/*	length of the subcarr->subchan map is equal to	*/
	/*	the total number of data subcarriers in the		*/
	/*	OFDM symbol wcich is product of subchannels and	*/
	/*	data subcarriers per subchannel					*/

	dim = zone_perm_data->num_sub_chan;
	map_length = dim * zone_perm_data->num_sub_carr;
	overlap_mat = (int*)op_prg_mem_alloc(dim * dim * sizeof(int));

	/*	Initialize all elements to zeros				*/
	for(i=0;i<dim;i++)
		for(j=0;j<dim;j++)
			*(overlap_mat + i*dim + j ) =0;

	/*	Loop through both maps and increment the overlap*/
	/*	matrix acording to their values					*/
	for(i=0;i<map_length;i++)
		(*(overlap_mat + map1[i] * dim + map2[i]))++;

	/*	Convert the overlap matrix to the cumulative overlap*/
	/*	matrix. This makes fast computation of the sum of 	*/
	/*	a rectangular area in the overlap matrix			*/

	/* Add along the edges	*/
	for(i=1;i<dim;i++) 
		{
		*(overlap_mat + i ) += *(overlap_mat + i - 1 );
		*(overlap_mat + i*dim ) += *(overlap_mat + (i - 1)*dim );
		}

	/* Accumulate the values in the center of the overlap matrix*/
	for(i=1;i<dim;i++)
		for(j=1;j<dim;j++)
			*(overlap_mat + i*dim + j ) +=	*(overlap_mat + i*dim + j-1 )  
							+	*(overlap_mat + (i-1)*dim + j ) 
							-	*(overlap_mat + (i-1)*dim + j-1 );

FRET (overlap_mat);
}

void 
wimax_phy_cochnl_subchan_map_add (int zone_type,int fft_size, int perm_base, CochannelT_Zone_Perm_Info_Elem *info_elem_ptr)
	{
	CochannelT_subchannel_map_pointer_list *node;
	int										subchan_map_exists = 0;
	int										indx=0;

	/**	Function takes zone_type , fft, perm base information, checks		**/
	/**	if the map already exists. If it does not it creates map for		**/
	/**	supplied parameters. In both cases it sets in the structure			**/
	/**	passed as the argument, the address of the information for this 	**/
	/**	zone/fft pair and the index of this perm-base in the array pointing	**/
	/**	to the subcarr->subchan maps										**/
	FIN (wimax_phy_cochnl_subchan_map_add ());	
	
	/*	Get the pointer to the list pointers pointing	*/
	/*	to the map for the given zone, fft combination	*/
	node = (CochannelT_subchannel_map_pointer_list*)
			global_perm_data[zone_type][fft_size]->subchannel_map_pointer_array;
	
	if (op_prg_odb_ltrace_active ("wimax_phy_init"))
		{
		char msg[256];
		
		sprintf (msg, "subchannel_map_pointer_array[%p] node[%p]",
			global_perm_data[zone_type][fft_size]->subchannel_map_pointer_array, node);
		
	
		op_prg_odb_print_major ("====>", msg, OPC_NIL);
		
		if (global_perm_data[zone_type][fft_size]->subchannel_map_pointer_array != OPC_NIL)
			{
	
			sprintf (msg, "perm_base[%d]  next[%p] subcarr_to_subchnl_map[%p]",
				node->perm_base, node->next, node->subcarr_to_subchan_map);
			op_prg_odb_print_minor ("========>", msg, OPC_NIL);
		
			}
		}
	
	
	/*	Traverse the list and check if the map for the	*/
	/*	given perm base exists. If it does note the posi*/
	/*	tion in the list									*/
	while(node)
		{
		if(node->perm_base == perm_base)
			{
			subchan_map_exists = 1;
			break;
			}
		indx++;
		node = node->next;
		
		if (op_prg_odb_ltrace_active ("wimax_phy_init"))
			{
			char msg[256];
			
			sprintf (msg, "node[%p]",
				 node);
		
			op_prg_odb_print_minor ("====>", msg, OPC_NIL);
			
			if (node != OPC_NIL)
				{
				
				sprintf (msg, "perm_base[%d]  next[%p] subcarr_to_subchnl_map[%p]",
					node->perm_base, node->next, node->subcarr_to_subchan_map);
				op_prg_odb_print_minor ("========>", msg, OPC_NIL);
				}
			
			}
		}

	/*	If the given perm base does not exist the map has	*/
	/*	to be created. It is added to the list at the head	*/
	/*	but the indexing is in chrnological order. So the	*/
	/*	newer permbase gets the higher index				*/
	if(!subchan_map_exists)
		{
		/*	Create a node pointinf to the map and set its	*/
		/*	perm base value to the current one				*/
		node = (CochannelT_subchannel_map_pointer_list*)
				op_prg_mem_alloc(sizeof(CochannelT_subchannel_map_pointer_list));
		node->perm_base = perm_base;
		
		/*	Insert at head of list							*/
		node->next = (CochannelT_subchannel_map_pointer_list*) global_perm_data[zone_type][fft_size]->subchannel_map_pointer_array;
		global_perm_data[zone_type][fft_size]->subchannel_map_pointer_array = node;
		
		/*	Calculate the map								*/
		node->subcarr_to_subchan_map = calc_subcarr_to_subchan_map(zone_type,fft_size,perm_base);
		
		/*	Set the permbase index in the structure passed by reference to the	*/
		/*	previous length of the list and then postincrement the length		*/
		/*	of the list.														*/
		info_elem_ptr->permbase_index = global_perm_data[zone_type][fft_size]->array_len++;
		
		if (op_prg_odb_ltrace_active ("wimax_phy_init"))
			{
			char msg[256];	
			sprintf (msg, "node [%p] perm_base[%d]  next[%p] subcarr_to_subchnl_map[%p]   subchannel_map_pointer_array[%p]",
				node, node->perm_base, node->next, node->subcarr_to_subchan_map, global_perm_data[zone_type][fft_size]->subchannel_map_pointer_array);
			op_prg_odb_print_minor ("NEW NODE CREATED", msg, OPC_NIL);
			}
		}
	/*	If its a perm base that already exists set the correct index		*/
	/*	Index 0 is at the tail of the list. index = list_len - position -1	*/
	else
		{
		info_elem_ptr->permbase_index = global_perm_data[zone_type][fft_size]->array_len - indx -1;
		}

	/*	Set the pointer to the structure containing the maps and	*/
	/*	overlap matrices for zone - fft combination					*/
	info_elem_ptr->zonep = global_perm_data[zone_type][fft_size];
	
	if (op_prg_odb_ltrace_active ("wimax_phy_init"))
		{
		char msg[256];	
			
		sprintf (msg, "+++++++++++    info->perm_idx[%d]  info->zonep[%p]",
			info_elem_ptr->permbase_index, info_elem_ptr->zonep);
		op_prg_odb_print_minor (msg, OPC_NIL);
		}

	FOUT;	
	}

Boolean
wimax_phy_cochnl_subchan_map_info_get (int zone_type,int fft_size, int perm_base, CochannelT_Zone_Perm_Info_Elem *info_elem_ptr)
	{
	int i;

	CochannelT_subchannel_map_pointer_array *subchan_map_array;

	/**	This function is called after all zone/fft/permbases have been		**/
	/**	added. The list containing the pointers to the maps is converted	**/
	/**	into an array. Also space is allocated to the 2 dimensional matri	**/
	/**	pointing to the overlap matrices. The permutation sequence			**/
	/**	information	is no longer required and the zone information for the	**/
	/**	unused zone/fft combinations can also be destroyed to free space	**/
	FIN (wimax_phy_cochnl_subchan_maps_process ());

	if (!cochnl_subchnl_maps_processed)
		{
		wimax_phy_cochnl_subchan_map_add (zone_type ,fft_size, perm_base, info_elem_ptr);
		FRET (OPC_TRUE);
		}
	else
		{
		subchan_map_array = (CochannelT_subchannel_map_pointer_array*)global_perm_data[zone_type][fft_size]->subchannel_map_pointer_array;
	
		for (i = 0; i < global_perm_data[zone_type][fft_size]->array_len; i++)
			{
			if(subchan_map_array[i].perm_base == perm_base)
				{
				info_elem_ptr->permbase_index = i;
				info_elem_ptr->zonep = global_perm_data[zone_type][fft_size];
				
				FRET (OPC_TRUE);
				}
			}
		}
	
	FRET (OPC_FALSE);	
	}

void
wimax_phy_cochnl_subchan_maps_process (void)
	{
	int i,j,count;
	CochannelT_subchannel_map_pointer_list *node,*tempnode;
	CochannelT_subchannel_map_pointer_array *subchan_map_array;
	WimaxT_Subch_Overlap_Matrix	*pointer_matrix;

	/**	This function is called after all zone/fft/permbases have been		**/
	/**	added. The list containing the pointers to the maps is converted	**/
	/**	into an array. Also space is allocated to the 2 dimensional matri	**/
	/**	pointing to the overlap matrices. The permutation sequence			**/
	/**	information	is no longer required and the zone information for the	**/
	/**	unused zone/fft combinations can also be destroyed to free space	**/
	FIN (wimax_phy_cochnl_subchan_maps_process ());

	for(i=0;i<CochannelT_Zone_Type_count;i++)
		{
		for(j=0;j<CochannelT_FFT_Size_Count;j++)
			{
		
			/*	If there were no zone pair/fft corresponding to i,j then the	*/
			/*	length of the list would be zero								*/
			count = global_perm_data[i][j]->array_len;
		
			if(count>0)
				{
				/*	Allocate memory for the array		*/
				subchan_map_array = (CochannelT_subchannel_map_pointer_array*)
							op_prg_mem_alloc(count * sizeof(CochannelT_subchannel_map_pointer_array));
			
				/* Set the pointer to the array in the zone data structure	*/
				node = (CochannelT_subchannel_map_pointer_list*)global_perm_data[i][j]->subchannel_map_pointer_array;
				global_perm_data[i][j]->subchannel_map_pointer_array = subchan_map_array;
		
				/*	Fill the array from the tail of the list	and free memory	*/
				/*	occupied by the list										*/
				subchan_map_array += count;

				while(node)
					{
					subchan_map_array--;			
					subchan_map_array->perm_base = node->perm_base;
					subchan_map_array->subcarr_to_subchan_map = node->subcarr_to_subchan_map;
					tempnode = node;
					node = node->next;
					op_prg_mem_free(tempnode);
					}
				
				/*	Initialize space for the matrix pointing to the overlap matrices		*/
				/*	The dimension of this matrix is nxn where n is the number of different	*/
				/*	permbases in this zone. Set the pointers to OPC_NIL indicating that the 	*/
				/*	overlap matrix has not been created yet.								*/
				pointer_matrix = (WimaxT_Subch_Overlap_Matrix*)op_prg_mem_alloc(count*count*sizeof(WimaxT_Subch_Overlap_Matrix));
				global_perm_data[i][j]->cum_overlap_pointer_matrix = pointer_matrix;
				count *= count;
				while(count--)
					*pointer_matrix++ = OPC_NIL;
				}
			else
				{
				/* Free the zone information for the combinations that	*/
				/*	do not exist										*/
				op_prg_mem_free(global_perm_data[i][j]);
				}

			/*	Free sequence information for all combinations			*/
			op_prg_mem_free(global_seq_data[i][j]);
			}
		}
	FOUT;
	}

double 
wimax_phy_cochnl_overlap_fraction_compute (int pktv_subch_start,int pktv_subch_range,
						   int pkti_subch_start,int pkti_subch_range,
						   int pktv_map_index,int pkti_map_index,
						   CochannelT_zone_perm_data* zone_perm_data)
	{
	int 						num_subchan,num_subcarr,num_maps;
	int 						cum_over_region;
	int 						c1,c2,c3,c4;
	double						overlap_fraction;
	WimaxT_Subch_Overlap_Matrix overlap_mat,*overlap_mat_base;
	
	/**	Calculates fractional overlap between valid and interference packet	**/
	/**	The fraction returned is the percentage of the interference packet	**/
	/**	that hits the vaild packet. Multiplying this fraction by the power	**/
	/**	of the interference packet will give the interfernce power			**/
	FIN (wimax_phy_cochnl_overlap_fraction_compute (<args>));
		
	/* Process the subchannel maps only once.								*/
	if (!cochnl_subchnl_maps_processed)
		{
		/* serialize & see if other thread took care of this */
		op_prg_mt_global_lock ();
		
		if (!cochnl_subchnl_maps_processed)
			{
			wimax_phy_cochnl_subchan_maps_process ();
			cochnl_subchnl_maps_processed = OPC_TRUE;
			}
		
		op_prg_mt_global_unlock ();
		}
	
	/* Exception handling: It is possible that the subchannel count of incoming packet is 0.	*/
	/* This can happen due to modeling limitations of accurately creating burst information		*/
	/* for the packets. You may recall that the burst information is created along subchannels	*/
	/* and not subcarriers. While this improves scalability, we lose granularity of subcarriers	*/
	/* and sometimes we may need to adjust the boundaries of the bursts in order to make them 	*/
	/* fit in the amalgamated area. For example, we may approximate 10.3 as 10.0. Thus some		*/
	/* small packets may be assigned subchannel count = 0. This only means that packets are		*/
	/* inconsequentiel as far as interference computations are concerned. Thus we should ignore	*/
	/* them, and return an overlap = 0 to the caller.											*/
	if (pkti_subch_range == 0)
		FRET (0.0);
	
	num_subchan = zone_perm_data->num_sub_chan;
	num_subcarr = zone_perm_data->num_sub_carr;
	num_maps	= zone_perm_data->array_len;
	
	overlap_mat_base =	(WimaxT_Subch_Overlap_Matrix *) zone_perm_data->cum_overlap_pointer_matrix;

	/*	Get the overlap matrix corresponding to the indices	 of the permbase	 */
	/*	provided.																*/
	overlap_mat = (WimaxT_Subch_Overlap_Matrix)overlap_mat_base[pktv_map_index * num_maps +	pkti_map_index];

	/*	If it has not been generated already generate it and store the pointer	*/
	if(overlap_mat == OPC_NIL)
		{
		overlap_mat = calc_cumulative_overlap_matrix(pktv_map_index,pkti_map_index,zone_perm_data);
		overlap_mat_base[pktv_map_index * num_maps +	pkti_map_index] = overlap_mat;
		}

	/*	Get the corner points of the rectangular overlap region					*/
	/*	(x1,y1) and (x2,y2) are points corresponding to the	upper left and		*/
	/*	lower right corners respectively. Then overlapped subcarriers in that	*/
	/*	region are given by C(x2,y2) - C(x1-1,y2) - C(x2,y1-1) + C(x1-1,y1-1)	*/
	/*	any of the C terms have a negative x or y value they should be set to 0	*/	
	c1 = overlap_mat[(pktv_subch_start+pktv_subch_range-1) * num_subchan + (pkti_subch_start+pkti_subch_range-1)];
	c2 = ((pktv_subch_start)?overlap_mat[(pktv_subch_start-1) * num_subchan + pkti_subch_start+pkti_subch_range-1]:0);
	c3 = ((pkti_subch_start)?overlap_mat[(pktv_subch_start+pktv_subch_range-1) * num_subchan + pkti_subch_start - 1]:0);
	c4 = ((pkti_subch_start&&pktv_subch_start)?overlap_mat[(pktv_subch_start-1) * num_subchan + pkti_subch_start-1]:0);

	cum_over_region = c1 -c2 -c3 + c4;
	
	/*	Return the fraction of overlap to the number of subcarriers in	*/
	/*	the interfering packet											*/
	overlap_fraction = (double) cum_over_region/ ((double) pkti_subch_range * (double) num_subcarr);
	
	if (overlap_fraction < 0.0)
		overlap_fraction = 0.0;
	
	FRET (overlap_fraction);
	}

void
wimax_phy_print_map (CochannelT_subcarr_to_subchan_map carr2chan_map, CochannelT_zone_perm_data *zone_inf )
	{
	int i ;
	
	/**	Prints the subcarrier to subcahnnel map.		**/
	FIN (wimax_phy_print_map ());

	printf("\nSubcarrier num ->  Subchannel number\n");
	for(i=0;i< zone_inf->num_sub_chan * zone_inf->num_sub_carr;i++)
		printf("(%4d,%4d)\t",i,carr2chan_map[i]);

	printf("\n");

	FOUT;
	}

void
wimax_phy_print_overlap_mat (WimaxT_Subch_Overlap_Matrix ovmat,CochannelT_zone_perm_data *zone_inf )
	{
	int nsubch,i,j;

	/** Prints the overlap matrix.		**/
	FIN (wimax_phy_print_overlap_mat ());

	nsubch = zone_inf->num_sub_chan;

	printf("\nOverlap Matrix %d x %d \n",nsubch,nsubch);

	for(i=0;i<nsubch;i++)
		{
		for(j=0;j<nsubch;j++)
			printf("%d\t",ovmat[ i*nsubch + j]);
		printf("\n");
		}
	
	FOUT;
	}

static void
wimax_support_measurement_notification_set (WimaxT_Measurement_Entity* m_entity_ptr, Boolean is_enabled, WimaxT_Measurement_Module_Type mod_type, WimaxT_Measurement_Threshold_Direction threshold_direction)
	{
	WimaxT_Notification_State* 	n_state_ptr = OPC_NIL; 
	
	/* Disables the notification (without deallocating memory) */
	FIN (wimax_support_measurement_notification_set (m_entity_ptr, is_enabled, mod_type, threshold_direction)); 
	
	if (OPC_NIL == m_entity_ptr) FOUT; 
	
	n_state_ptr = wimax_support_notification_state_get (m_entity_ptr, mod_type, threshold_direction);

	if (n_state_ptr == OPC_NIL) FOUT;
	
	/* If notification is disabled now, make sure */
	/* no previous event is pending. 			  */
	if (OPC_FALSE == is_enabled)
		op_ev_cancel_if_valid (n_state_ptr->notify_evh); 
	
	n_state_ptr->is_enabled = is_enabled; 
	
	FOUT; 
	}

void
wimax_phy_support_measurements_collect (Packet*  pkptr, double measured_value, WimaxT_Measurement_Type type)
	{
	PrgT_Bin_Hash_Table*		hash_ptr	 = OPC_NIL; 
	Objid						rx_objid; 
	WrlsT_Rx_State_Info*    	rx_state_ptr = OPC_NIL;
	WrlsT_Phy_Chnl_Info*		phy_chnl_info_ptr = OPC_NIL; 
	WimaxT_Measurement_Entity*  m_entity_ptr = OPC_NIL; 
	char						pkt_fmt_str[256];
	
	/** This function is called from the pipelines to collect	**/	
	/** RSSI or CINR channel quality measurements. 			 	**/
	/** To collect CINR, use WimaxC_CINR for "type".          	**/
	/** To collect RSSI, use WimaxC_RSSI for "type". 		 	**/
	FIN (wimax_phy_support_measurements_collect (pkptr, measured_value)); 
	
	/* Measurements are only needed if mobility is supported.	*/
	if (!global_efficiency_mobility_ranging)
		FOUT;

	if ((measured_value == OPC_DBL_NEG_INFINITY) || (measured_value == OPC_DBL_INFINITY))
		FOUT;
		
	/* We need to get the measure entity, in order to update 	*/
	/* the new RSSI/CINR. First, get the receiver moduler state.*/
	rx_objid = op_td_get_int (pkptr, OPC_TDA_RA_RX_OBJID); 
	rx_state_ptr = (WrlsT_Rx_State_Info*) op_ima_obj_state_get (rx_objid); 
	hash_ptr = rx_state_ptr->measurement_module_ptr->channel_qmeasure_set [type]; 
	
	op_pk_fd_access_read_only_ptr (pkptr, phy_info_field_index(pkptr), (const void**)&phy_chnl_info_ptr); 

	if (op_prg_odb_ltrace_active ("wimax_measure") ||
		(phy_chnl_info_ptr->comm_direction == WIMAXC_UPLINK && op_prg_odb_ltrace_active ("wimax_measure_ul")) ||
		(phy_chnl_info_ptr->comm_direction == WIMAXC_DOWNLINK && op_prg_odb_ltrace_active ("wimax_measure_dl")))
		{
		PrgT_List*		list_ptr;
		char msg [256]; 
		char status_str [32];
		int i;
	
		if (op_td_get_int (pkptr, OPC_TDA_RA_MATCH_STATUS) == OPC_TDA_RA_MATCH_VALID)
			{
			strcpy (status_str, "VALID");
			}
		else if (op_td_get_int (pkptr, OPC_TDA_RA_MATCH_STATUS) == OPC_TDA_RA_MATCH_NOISE)
			{
			strcpy (status_str, "NOISE");			
			}
			
		sprintf (msg, "[%s]  From Rx module(%d) state, use %s bin hash ptr[%p]  PKT[%s]  measure [%f]", (phy_chnl_info_ptr->comm_direction == WIMAXC_UPLINK) ? "UPLINK":"DOWNLINK", 
			(int) rx_objid, (type == WimaxC_RSSI ? "RSSI":"CINR"), hash_ptr, status_str, measured_value); 
		op_prg_odb_print_major (msg, OPC_NIL);
		
		list_ptr = prg_bin_hash_table_item_list_get (hash_ptr);
		
		for (i = 0; i < prg_list_size (list_ptr); i++)
			  {
			  m_entity_ptr = (WimaxT_Measurement_Entity*) prg_list_access (list_ptr, i);
			  printf ("KEY[%d]  AVG[%6.22f]dB  AVG[%6.22f]watts\n", m_entity_ptr->measure_state_ptr->key, m_entity_ptr->measure_state_ptr->avg_db, m_entity_ptr->measure_state_ptr->avg);
			  }
		prg_list_destroy (list_ptr, OPC_FALSE);	 
		}
	
	if (phy_chnl_info_ptr->comm_direction == WIMAXC_UPLINK)		
		{
		/* On uplink, the receiver state is at the BS. Use the	*/
		/* SS MAC module objid from the transmitter state.    	*/
		/* To that end, get the PHY channel info set in the   	*/
		/* packet at the transmitter side. 					  	*/
		m_entity_ptr = (WimaxT_Measurement_Entity*) prg_bin_hash_table_item_get (hash_ptr, (int*) &(phy_chnl_info_ptr->mac_objid)); 

		/* If measurement entity does not exist in the table 	*/
		/* add a new entry.										*/
		if (m_entity_ptr == OPC_NIL)
			{
			m_entity_ptr = wimax_support_measurement_element_create_insert (hash_ptr, rx_state_ptr->measurement_module_ptr->alpha, (int) phy_chnl_info_ptr->mac_objid);
			}
		
		}
	else
		{
		/* Downlink measurements are taken only at the MAP 		*/
		/* arrival (i.e. approx. MAP preamble).					*/
		op_pk_format (pkptr, pkt_fmt_str);
		if (strcmp (pkt_fmt_str, "wimax_mgmt_map") != 0)
			FOUT;

		/* On the downlink, the receiver state is at the BS. 	*/
		/* Use the BS's group_id to access hash in the receiver	*/
		/* state.      											*/
		m_entity_ptr = (WimaxT_Measurement_Entity*) prg_bin_hash_table_item_get (hash_ptr, (int*) &(rx_state_ptr->wrls_phy_info_ptr->group_id)); 

		/* If measurement entity does not exist in the table 	*/
		/* add a new entry.										*/
		if (m_entity_ptr == OPC_NIL)
			{
			m_entity_ptr = wimax_support_measurement_element_create_insert (hash_ptr, rx_state_ptr->measurement_module_ptr->alpha, (int) rx_state_ptr->wrls_phy_info_ptr->group_id);
			}
		}
	
	/* Make sure we obtained a valid measurement entity.		*/
	if (m_entity_ptr != OPC_NIL)
		{
		/* Finally write the new measurement. 					*/
		wimax_support_measurement_write (m_entity_ptr, measured_value, rx_state_ptr->measurement_module_ptr->alpha); 
		}
	
	FOUT; 
	}


Boolean 
wimax_support_measurement_by_type_read (WimaxT_Measurement_Type type, int key, WrlsT_Rx_State_Info* rx_info_ptr, double* value_ptr)
	{
	WimaxT_Measurement_Entity* 	m_entity_ptr = OPC_NIL; 
	PrgT_Bin_Hash_Table*		hash_ptr	 = OPC_NIL;
	Boolean						is_read		 = OPC_FALSE; 
	
	/* More user-friendly way to read a measurement. 	*/
	/* Use WimaxC_RSSI in "type" for RSSI measurements. */
	/* Use WimaxC_CINR in "type" for CINR measurements. */
	FIN (wimax_support_measurement_by_type_read (type, key, rx_info_ptr)); 
	
	hash_ptr = rx_info_ptr->measurement_module_ptr->channel_qmeasure_set [type]; 
	m_entity_ptr = (WimaxT_Measurement_Entity*) prg_bin_hash_table_item_get (hash_ptr, (int*) &key);
	
	is_read = wimax_support_measurement_read_db (m_entity_ptr, value_ptr); 
	
	FRET (is_read); 
    }

void
wimax_support_measurement_by_type_notification_set (WimaxT_Measurement_Type type, int key, WrlsT_Rx_State_Info* rx_info_ptr, Boolean is_enabled, WimaxT_Measurement_Module_Type mod_type, WimaxT_Measurement_Threshold_Direction threshold_direction)
	{
	WimaxT_Measurement_Entity* 	m_entity_ptr = OPC_NIL; 
	PrgT_Bin_Hash_Table*		hash_ptr	 = OPC_NIL;
	
	/* Temporarily disable notification */
	/* Pass OPC_TRUE in "is_enabled" to enable the notification. */
	
	FIN (wimax_support_measurement_by_type_notification_set (type,key,rx_info_ptr,is_enabled, mod_type, threshold_direction)); 

	hash_ptr = rx_info_ptr->measurement_module_ptr->channel_qmeasure_set [type]; 
	m_entity_ptr = (WimaxT_Measurement_Entity*) prg_bin_hash_table_item_get (hash_ptr, (int*) &key);
	
	wimax_support_measurement_notification_set (m_entity_ptr,is_enabled, mod_type, threshold_direction); 
	
	FOUT; 
	}

void
wimax_support_measurement_by_type_notification_threshold_set (WimaxT_Measurement_Type type, int key, WrlsT_Rx_State_Info* rx_info_ptr, double value, WimaxT_Measurement_Module_Type mod_type, WimaxT_Measurement_Threshold_Direction threshold_direction)
	{
	WimaxT_Measurement_Entity* 	m_entity_ptr = OPC_NIL; 
	PrgT_Bin_Hash_Table*		hash_ptr	 = OPC_NIL;
	
	/* Set threshold to the new value as provided in the input */
	
	FIN (wimax_support_measurement_by_type_notification_set (type,key,rx_info_ptr,value, mod_type, threshold_direction)); 

	hash_ptr = rx_info_ptr->measurement_module_ptr->channel_qmeasure_set [type]; 
	m_entity_ptr = (WimaxT_Measurement_Entity*) prg_bin_hash_table_item_get (hash_ptr, (int*) &key);
	
	wimax_support_measurement_notify_threshold_set (m_entity_ptr, value, mod_type, threshold_direction); 
	
	FOUT; 
	}

void
wimax_support_measurement_alpha_set (WimaxT_Data_Plane_Config* data_plane_ptr, double alpha)
	{
	WrlsT_Rx_State_Info*		rx_state_info_ptr   = OPC_NIL; 

	FIN (wimax_support_measurement_alpha_set ()); 
	
	
	rx_state_info_ptr = (WrlsT_Rx_State_Info*) data_plane_ptr->rxv_phy_info_ptr; 

	if (rx_state_info_ptr == OPC_NIL)
		FOUT;
	
	rx_state_info_ptr->measurement_module_ptr->alpha =  alpha;
	
	FOUT;
	}
	

void
wimax_support_measurement_register (WrlsT_Rx_State_Info* rx_state_info_ptr, void* client_notify_state_vptr, double threshold, Objid* client_mod_objid_ptr, int key, double alpha, WimaxT_Measurement_Type type, WimaxT_Measurement_Module_Type mod_type, WimaxT_Measurement_Threshold_Direction threshold_direction)
	{
	WimaxT_Measurement_Entity*		m_entity_ptr 		= OPC_NIL; 
	WimaxT_Measurement_Entity*		tmp_entity_ptr 		= OPC_NIL; 
	WimaxT_Notification_State* 		notify_state_ptr 	= OPC_NIL; 
	WimaxT_Measurement_State* 		measure_state_ptr 	= OPC_NIL;
	PrgT_Bin_Hash_Table* 			hash_table_ptr;
	
	/* This function accomplishes two tasks: 								*/
	/* 1. it creates a measurement entity and it places it in a hash 		*/
	/* 2. it associates a client notification state with the entity. 		*/
	
	/* If, at the time of the first call, the client notification state is  */
	/* not available, then only task 1 is accomplished. A subsequent call   */
	/* with the same hash and key and with the client notification state    */
	/* will accomplish task 2 as well, by adding the notification state     */
	/* to the existent measurement entity. 									*/
	/* To signal that the client state is not yet available, pass OPC_NIL   */
	/* into the function in lieu of the client_notify_state. 				*/
	FIN (wimax_support_measurement_register (client_notify_state, threshold, client_mod_objid_ptr, key, alpha)); 
	
	hash_table_ptr = rx_state_info_ptr->measurement_module_ptr->channel_qmeasure_set[type];
	
	if (OPC_NIL == hash_table_ptr)
		FOUT; 
	
	if (alpha >= 0.0)
		rx_state_info_ptr->measurement_module_ptr->alpha =  alpha;
	
	/* Locate existing measurement entity. */
	m_entity_ptr = (WimaxT_Measurement_Entity*) prg_bin_hash_table_item_get (hash_table_ptr, &key); 
	
	if (OPC_NIL == m_entity_ptr)
		{
		/* There is no existing measurement entity. Create one now. */
		if (OPC_NIL != client_notify_state_vptr)
			{
			/* Known client notification state. */
			notify_state_ptr = (WimaxT_Notification_State*) wimax_support_notification_state_create (client_notify_state_vptr, threshold, *client_mod_objid_ptr, mod_type, threshold_direction); 
			}
		else 
			{
			/* Unknown client notification state. A subsequent call is */
			/* necessary to associate client notification state, once  */
			/* the latter becomes known. 							   */
			notify_state_ptr = OPC_NIL; 
			}
		
		measure_state_ptr = (WimaxT_Measurement_State*) wimax_support_measurement_state_create (alpha); 
		m_entity_ptr = (WimaxT_Measurement_Entity*) wimax_support_measurement_entity_create (notify_state_ptr, measure_state_ptr); 
		
		if (op_prg_odb_ltrace_active ("wimax_measure"))
			{
			char msg [256]; 
			
			sprintf (msg, "Inserting measurement entity in hash[%p] by key [%d] Adding notification monitor [%s]", 
				hash_table_ptr, key, (notify_state_ptr == OPC_NIL)? "No":"Yes"); 
			op_prg_odb_print_major ("NEW measurement element.", msg, OPC_NIL); 
			}
				
		m_entity_ptr->measure_state_ptr->key = key;
		
		/* Insert the entity in the hash */
		prg_bin_hash_table_item_insert (hash_table_ptr, &key, m_entity_ptr, (void**) &tmp_entity_ptr); 
		}
	else
		{
		if (op_prg_odb_ltrace_active ("wimax_measure"))
			{
			char msg [256]; 
			
			sprintf (msg, "Hash[%p] Key [%d]  Adding notification monitor [%s]", 
				hash_table_ptr, key, (client_notify_state_vptr == OPC_NIL)? "No":"Yes"); 
			op_prg_odb_print_major ("Existing measurement element.", msg, OPC_NIL); 
			}
		
		/* There is an existing entity. */
		/* Register this client, only if no client has registered for notification yet. */
		if (client_notify_state_vptr != OPC_NIL)
			{ 
			/* Determine if the notification state has already been registered */
			notify_state_ptr = wimax_support_notification_state_get (m_entity_ptr, mod_type, threshold_direction);
			if (notify_state_ptr == OPC_NIL)
				{
				notify_state_ptr = (WimaxT_Notification_State*) wimax_support_notification_state_create (client_notify_state_vptr, threshold, *client_mod_objid_ptr, mod_type, threshold_direction);
				op_prg_list_insert (m_entity_ptr->notify_state_lptr, notify_state_ptr, OPC_LISTPOS_TAIL);
				}
			else
				{
				/* update the threshold value 								  */
				notify_state_ptr->threshold = threshold;
				
				/* destroy the client state information assuming and assign   */
				/* the new state to the notification state					  */
				/* This can only happen for the AMC module                    */
				if (notify_state_ptr->mod_type == WimaxC_Measurement_Module_Type_AMC)
					{
					wimax_amc_state_destroy ((WimaxT_Ms_AMC_State *) notify_state_ptr->client_state_ptr);
					notify_state_ptr->client_state_ptr = (void *) client_notify_state_vptr;
					}
				}
			}
		}
	
	FOUT; 
	}

void
wimax_phy_support_bs_id_set	(WrlsT_Phy_Chnl_Info* wrls_chnl_info_ptr, WimaxT_BS_ID bs_id)
	{
	FIN (wimax_phy_support_bs_id_set ());
	
	wrls_chnl_info_ptr->group_id = bs_id;
	
	FOUT;
	}

void
wimax_phy_info_for_harq_rtx_process (WrlsT_Phy_Mcarrier_Burst_Info* busrt_alloc_info_ptr,  WimaxT_Request_Purpose purpose, WimaxT_Service_Flow* service_flow_ptr ,HarqT_Packet_Info* harq_pk_info_ptr)
	{
	
	WimaxT_Harq_Retransmit_Phy_Info*	phy_info_harq_rtx_ptr;
		
	FIN(wimax_phy_info_for_harq_rtx_process(...));
	
	/** The HARQ retramsissions should use the same MCS scheme of **/
	/** the corresponding Harq_data transmissions. This is 		  **/
	/** cached during the time of harq data transmission. This    **/
	/** function performs the caching of phy information data 	  **/
	/** for HARQ retransmissions.								  **/

	if (purpose == WimaxC_Harq_Retransmit_Data)
		{
		phy_info_harq_rtx_ptr = (WimaxT_Harq_Retransmit_Phy_Info*) harq_support_custom_tx_state_info_access_by_handle(wimax_harq_conn_handle_get(service_flow_ptr)
									,*(harq_pk_info_ptr->harq_channel_id_ptr));
		
		busrt_alloc_info_ptr->modulation_index	 = phy_info_harq_rtx_ptr->mod_info_ptr->modulation_index;
		busrt_alloc_info_ptr->coding_index		 = phy_info_harq_rtx_ptr->coding_info_ptr->coding_index;
		busrt_alloc_info_ptr->repetition_factor  = phy_info_harq_rtx_ptr->coding_info_ptr->repetition_factor; 				
		}
	
	FOUT;
	}

void                            
wimax_phy_tx_rx_freq_bandwidth_set (Objid mac_objid, const WimaxT_Phy_Profile* phy_profile_ptr)
	{
	Objid					mod_objid;
	Objid					chnl_comp_objid;
	double                  base_frequency;
	double                  bandwidth;
	
	/* This function sets the min frequency and bandwidth for all   */
	/* channels for this transmitter and receiver					*/
	FIN (wimax_phy_tx_rx_freq_bandwidth_set);

	/* Determine the base frequency and bandwidth from the profile  */
	base_frequency = (phy_profile_ptr->base_frequency) * 1000;
	bandwidth = (phy_profile_ptr->bandwidth) * 1000;

	/* Obtain the objid of the radio tx module associated with the	*/
	/* current MAC.													*/
	mod_objid = op_topo_assoc (mac_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_RATX, 0);

	/* Obtain the objid of the channel compound attribute.			*/		
	op_ima_obj_attr_get (mod_objid, "channel", &chnl_comp_objid);

	/* Set the min frequency and bandwidth for the radio tx module	*/
	wimax_phy_freq_bandwidth_all_channels_set (chnl_comp_objid, base_frequency, bandwidth, OPC_OBJTYPE_RATXCH);
	
	/* Obtain the objid of the radio rx module associated with the	*/
	/* current MAC.													*/
	mod_objid = op_topo_assoc (mac_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_RARX, 0);

	/* Obtain the objid of the channel compound attribute.			*/		
	op_ima_obj_attr_get (mod_objid, "channel", &chnl_comp_objid);

	/* Set the min frequency and bandwidth for the radio tx module	*/
	wimax_phy_freq_bandwidth_all_channels_set (chnl_comp_objid, base_frequency, bandwidth, OPC_OBJTYPE_RARXCH);


	FOUT;
	}

void
wimax_phy_freq_bandwidth_all_channels_set (Objid ch_comp_objid, double base_frequency, double bandwidth, OpT_Obj_Type obj_type)
	{
	int num_channels;
	int ch_index;
	Objid ith_child_objid;
	
	/* This function sets the frequency and bandwidth for all 		*/
	/* channels of this module										*/
	FIN (wimax_phy_freq_bandwidth_all_channels_set);

	/* Get number of channels										*/
	num_channels = op_topo_child_count (ch_comp_objid, obj_type);

	/* Loop over the channels										*/
	for (ch_index = 0; ch_index < num_channels; ch_index++)
		{
		/* Get the ith child of the attribute						*/
		ith_child_objid = op_topo_child (ch_comp_objid, obj_type, ch_index);

		/* Set the min frequency and bandwidth						*/
		op_ima_obj_attr_set_dbl (ith_child_objid, "min frequency", base_frequency);
		op_ima_obj_attr_set_dbl (ith_child_objid, "bandwidth", bandwidth);
		}

	FOUT;
	}
