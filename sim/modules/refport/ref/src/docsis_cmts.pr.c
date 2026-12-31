/* PROVENANCE: the reference's own process model docsis/docsis_cmts.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m docsis_cmts -mod_dirs C:\Users\Docker\nlgen_pr
 * (204877 bytes, 5574 lines as generated; sha256 aab4a6956f29016fb1ab61e121349bfc4635fbff9ae8907001962a4445020e0d).
 * The installation ships this model as a .pr.m only. Manifest row: model `docsis_cmts` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: docsis_cmts.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char docsis_cmts_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2B1A72 6B2B1A72 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/***** Includes *****/
#include <math.h>
#include <stdlib.h>
#include <oms_pr.h>
#include "docsis.h"
#include "docsis_gw.h"
#include "docsis_qos.h"
#include "docsis_frame.h"
#include "docsis_constants.h"
#include "docsis_msg_support.h"
#include "docsis_log_support.h"
#include "docsis_support.h"

/* Address assignment definitions.	*/
#include <oms_auto_addr_support.h>
#include <oms_data_def_ds_defs.h>
#include <oms_data_def.h>

#define send_sync		docsis_cmts_first_sync ();
#define send_ucd		docsis_msg_ucd_first_send ();
#define send_first_map	docsis_cmts_schedule_first_map ();
#define destroy			docsis_cmts_pkt_destroy ();

#define DOCSISC_UGS_INTERVAL_FROM_CM  	-1
/* Specifies the time interval within which the first MAP would be sent for 	*/
/* all upstream channels.														*/
#define DOCSISC_FIRST_MAPS_INTERVAL  	0.002

/* Default downstream ID */
#define DEFAULT_DOWNSTREAM 			0

/* The following codes are used to distinguish between self interrupts		   	*/
/*																				*/
/* RNG_DONE_CODE     indicates that the initial ranging is complete				*/
/* SEND_UCD_CODE     indicates that it is now time to send a UCD message		*/
/* SEND_SYNC_CODE    indicates that it is now time to send a SYNC message		*/
/* SEND_MAP_CODE     indicates that it is now time to send the next MAP			*/
#define	RNG_DONE_CODE 			0
#define	SEND_UCD_CODE 			1
#define	SEND_SYNC_CODE 			2
#define	SEND_MAP_CODE 			3

/* The following codes are used to identify streams						*/
/* Stream indices for the outgoing streams from Docsis:					*/
/*	  a. Docsis -> TX: 0 to (Max. number of downstream channels - 1)	*/
/*	  b. Docsis -> ARP: Max. number of downstream channels				*/
/* Stream indices for the ingoing streams to Docsis:					*/
/*	  a. RX -> Docsis : 0 to (Max. number of upstream channels - 1)		*/
/*	  b. ARP -> Docsis : Max. number of upstream channels				*/
#define SEND_TO_HI_LAYER_STRM		op_strm_max_index_out()
#define RECV_FROM_HI_LAYER_STRM		op_strm_max_index_in()


/***** State Transitions *****/
#define	RNG_DONE      	(intrpt_type == OPC_INTRPT_SELF) && (intrpt_code == RNG_DONE_CODE)
#define SEND_SYNC      	(intrpt_type == OPC_INTRPT_SELF) && (intrpt_code == SEND_SYNC_CODE)
#define SEND_NXT_MAP  	(intrpt_type == OPC_INTRPT_SELF) && (intrpt_code == SEND_MAP_CODE)
#define SEND_UCD       	(intrpt_type == OPC_INTRPT_SELF) && (intrpt_code == SEND_UCD_CODE)
#define SEND_DATA      	(intrpt_type == OPC_INTRPT_STRM) && (intrpt_stream  == RECV_FROM_HI_LAYER_STRM)
#define RCV_FRAME       (intrpt_type == OPC_INTRPT_STRM )&& (intrpt_stream != RECV_FROM_HI_LAYER_STRM)


/* Send Station Maintenance Map per second */
#define DOCSISC_STN_MTN_MAP_PERIOD			1 	

/** Structure to hold state variables related to an Upstream Channel **/
/* An array of this structure is dynamically allocated with as many   */
/* array elements as there are upstream channels. The Channel Id is   */
/* then used as index to initialize and access the appropriate state  */
/* variable structure for an upstream channel.				  		  */
typedef struct 
	{
	List*					ie_lst_req_data;			/* List of IEs for request/data 								*/		
	List*					ie_lst_maint;				/* List of maintenance IEs 										*/  
	List*					ie_lst_short;				/* List of short data grant IEs 								*/
	List*					ie_lst_long;				/* List of long data grant IEs 									*/
	List*					ie_lst_data_ack;			/* List of data Ack IEs 										*/
	List*					ie_lst_pending;				/* List of pending grant IEs 									*/
		
	List**					request_list;				/* List of bw requests from CM stations 						*/
	List*					best_effort_lptr;			/* List of best effort requests 								*/
	List*					nrt_polling_lptr;			/* List of non-real-time-polling requests 						*/
	List*					rt_polling_lptr;			/* List of real-time-polling requests 							*/
	List*					unslct_grant_lptr;			/* List of unsolicited grant requests 							*/
	List*					master_lptr;				/* List of all requests 										*/
	Boolean					master_list_dirty;			/* Indicates whether we need to sort the master list 			*/
		
	DocsisT_Ucd* 			ucd_ptr;					/* Channel information 											*/
	double 					UCD_interval;				/* Time interval between subsequent UCDs in sec 				*/
	double					slot_time;					/* Time duration of a single slot 								*/
		
	DocsisT_Map_Sys_Ovrhd*	sys_ovrhd_ptr;				/* System overhead for Maintenance IE 							*/
	int						num_stations;				/* Number of CMs using this channel 							*/
		
	double					map_delay;					/* The maximum delay from the creation of a MAP at the CMTS to	 */
														/* the reception of the first bit of traffic from the CM stations*/
														/* based on it. See function compute_MAP_delay for more info.	 */
	double					max_MAP_tx_delay;			/* Transmission time for the longest MAP 						 */	
	Boolean					map_constant_time_used; 	/* Indicates whether MAP has fixed duration 					 */
	double					map_constant_time;			/* Specifies the time covered by one MAP 						 */
	double					map_end_time;				/* The end of the last MAP region 								 */
		
	double					last_map_time;		  		/* Time when last MAP was sent 									 */
	double					last_ack_time;		  		/* The last time ACKed in MAP 									 */
	int 					num_contention_slots; 		/* Number of contention slots allotted 							 */
														/* to the beginning of each MAP 								 */
	int 					request_slots;		  		/* Number of slots allocated for a request 						 */
		
	double 					usg_grant_interval;   		/* USG polling interval 										 */
		
	Sbhandle				rec_buffer;					/* Buffer holding frames received on this channel before the 	 */
														/* complete packet is received and forwarded to the upper layer. */
		
	double					ch_wt;						/* Weight assigned to the channel in proportion to its data rate */
	double					ch_accum_wt;				/* Accumulated weight of the channel - used for Deficit Round    */
														/* Robin allocation of channels to the CMs						 */
	
	int						dnstrm_ch_id;				/* ID of the assiciated Downstream Channel.						 */			
		
	double					min_phy_pk_size;			/* Minimum packet size sent by CMs. 								 */
														/* This value is used by CMTS to decide whether to issue a grant	 */
														/* for a data fragment. No grant will be issued if the number of	 */
														/* available slots is lower than the number of slots needed to 		 */
														/* send a packet with the size equal to thus value.					 */
	} DocsisT_Upstrm_Ch_Sv;


typedef struct 
	{
	int			upstrm_label;
	Stathandle	time_between_maps_shandle;
	Stathandle	request_stat [DOCSISC_PRIORITY_NUMBER];
	Stathandle	num_ies_shandle;
	Stathandle	reserved_time_shandle;
	Stathandle	contention_time_shandle;
	Stathandle	num_request_ies_shandle;
	Stathandle	num_pending_ies_shandle;
	Stathandle	num_data_ack_ies_shandle;
	Stathandle	num_requests_shandle;
	Stathandle	num_requests_shandle_n[DOCSISC_PRIORITY_NUMBER];
	Stathandle	num_grant_ies_shandle;
	Stathandle	ete_handle;
	Stathandle	packet_thru_handle;
	Stathandle	bit_thru_handle;
	Stathandle	packet_sec_thru_handle;
	Stathandle	bit_sec_thru_handle;
	Stathandle	mgmt_packet_load_handle;
	Stathandle	mgmt_bit_load_handle;
	Stathandle	mgmt_packet_sec_load_handle;
	Stathandle	mgmt_bit_sec_load_handle;

	} DocsisT_Upstrm_Stat_Handles;

		
/* Function definitions.	*/

static DocsisT_Svc_Envelope* 			docsis_lev_best_eff_shaper (void);
DocsisT_Svc_Envelope*					docsis_lev_svc_env_mem_alloc (void);
static DocsisT_Svc_Envelope*			docsis_lev_rt_shaper_init (DocsisT_Cmts_QoS_Entry* qos_ptr);

DocsisT_Svc_Envelope*					docsis_lev_usg_shaper_init (DocsisT_Cmts_QoS_Entry* qos_ptr, int ch_id);
static Boolean							docsis_cmts_bus_connected (void);
static void								docsis_cmts_register_stat_handles (void);
static void								docsis_cmts_get_phy_profile_details (const char* attr_name, Objid attr_objid, DocsisT_Upstrm_Phy_Profile_Info** upstrm_phy_attr_ptr);
static void								docsis_cmts_get_map_profile_details (const char* attr_name, Objid attr_objid, DocsisT_MAP_Profile_Info** map_attr_ptr);

static void						 		docsis_cmts_get_modulation_profile_details (const char* attr_name, Objid attr_objid, DocsisT_Modulation_Profile_Info** modulation_attr_ptr);
static int 								docsis_cmts_get_channel_id (void);
static int 								docsis_cmts_ch_from_sid (int in_SID);
static void								docsis_cmts_proc_reg (void);

static int								docsis_cmts_num_upstrm_channels (void);
static void								docsis_cmts_get_attributes (void);
static void 							docsis_cmts_compute_slot_time (int ch_id);
static void 							docsis_cmts_compute_max_MAP (int ch_id);

static DocsisT_Map_Sys_Ovrhd*			docsis_cmts_sys_ovrhd_init (void);
static DocsisT_Ucd*						docsis_cmts_ucd_mem_alloc (void);
static void								docsis_cmts_sv_init (void);
static void								docsis_msg_ucd_first_send (void);
static void 							docsis_cmts_store_qos_requirements (DocsisT_QoS_Params *qos_ptr, int ch_id);

static void 							docsis_cmts_compute_MAP_delay (int ch_id);
static void 							docsis_cmts_schedule_next_map (int ch_id);
static void								docsis_cmts_schedule_first_map (void);
static DocsisT_QoS_Master_Entry* 		docsis_cmts_master_entry_from_sid (int in_SID, int ch_id);

static void 							docsis_cmts_request_free (DocsisT_Request* rq_ptr);
static void 							docsis_cmts_request_indication (int sid, int size, int type, int ch_id);
static Boolean							docsis_cmts_addr_in_qos_list (List* list_ptr, int address);
static Boolean							docsis_cmts_addr_on_network (int address);
static void 							docsis_cmts_handle_pdu (Packet* pk_ptr, int instrm_id);

static void 							docsis_cmts_clean_out_ie_list (List* ie_list, int ch_id);
static void 							docsis_cmts_ie_list_clean (int ch_id);
static int 								docsis_cmts_fragmentation_enabled (int sid, int ch_id);
static int								docsis_lev_time_to_slots (double time, int ch_id);

static double							docsis_lev_slots_to_time (int slots, int ch_id);
static void								docsis_lev_ie_add (DocsisT_Lev_Data *ld_ptr, DocsisT_IE_Type type, int sid, int slots, List* list_ptr, int ch_id);
static void								docsis_lev_ie_request_prim (DocsisT_Lev_Data *ld_ptr, int sid, int slots, int ch_id);
static Boolean							docsis_lev_valid (DocsisT_Lev_Data *ld_ptr);
static Boolean							docsis_lev_complete (DocsisT_Lev_Data *ld_ptr, int bes_svc, int cont_slots);

static void 							docsis_lev_sys_click (DocsisT_Map_Sys_Ovrhd* so_ptr, int ch_id);
static int 								docsis_lev_sys_init_region (DocsisT_Map_Sys_Ovrhd *so_ptr);
static int 								docsis_lev_sys_maint_count (DocsisT_Map_Sys_Ovrhd *so_ptr);
static void 							docsis_lev_sys_grant (DocsisT_Lev_Data* ld_ptr, int ch_id);
static void								docsis_lev_invalid_cause (DocsisT_Lev_Data *ld_ptr, char* cause);

static void								docsis_lev_complete_cause (DocsisT_Lev_Data *ld_ptr, int bes_svc, char* cause);
static int								docsis_lev_slots_available (DocsisT_Lev_Data *ld_ptr, int ch_id);
static void					    		docsis_lev_ack_update (DocsisT_Lev_Data *ld_ptr, double arrive_time);
static void								docsis_lev_ie_grant_prim (DocsisT_Lev_Data *ld_ptr, int sid, int size, double arrive_time, int ch_id);

static void								docsis_lev_UG_grant (DocsisT_Lev_Data *ld_ptr, int ch_id);
static void								docsis_lev_RTP_grant (DocsisT_Lev_Data *ld_ptr, int ch_id);
static Boolean							docsis_lev_bes_progress (DocsisT_Lev_Data *ld_ptr);
static void								docsis_lev_bes_begin (DocsisT_Lev_Data* ld_ptr);
static DocsisT_Request*					docsis_lev_bes_choose (DocsisT_Lev_Data *ld_ptr);

static int								docsis_lev_slots_to_bytes (int slots, int ch_id);
static void								docsis_lev_req_delete (DocsisT_Lev_Data *ld_ptr, DocsisT_Request *rq_ptr);
static Boolean							docsis_lev_req_fit (DocsisT_Lev_Data *ld_ptr, DocsisT_Request *rq_ptr, int ch_id);
static void								docsis_lev_req_keep (DocsisT_Lev_Data *ld_ptr);
static void								docsis_lev_ie_grant (DocsisT_Lev_Data *ld_ptr, DocsisT_Request *rq_ptr, int ch_id);

static void								docsis_lev_ie_pending (DocsisT_Lev_Data *ld_ptr, DocsisT_Request *rq_ptr, int ch_id);
static void								docsis_lev_ie_ack (DocsisT_Lev_Data* ld_ptr, DocsisT_Request* rq_ptr, int ch_id);
static void								docsis_lev_best_effort_grant (DocsisT_Lev_Data *ld_ptr, int ch_id);
static void 							docsis_lev_stats_write (DocsisT_Lev_Data* ld_ptr, double current_time, int ch_id);
static void 							docsis_lev_mem_dealloc (DocsisT_Lev_Data *ld_ptr, int ch_id);

static DocsisT_Lev_Data*				docsis_lev_data_mem_alloc (List** list_ptr, int nprio, double map_start, int max_ies, 
												int max_slots, double max_time, double total_max, double last_ack_time);
static void 							docsis_cmts_write_map (int ch_id);
static char* 						docsis_cmts_phs_profile_entry_from_sid (int sid, int ch_id);
static void								docsis_cmts_pkt_destroy (void);
static void								docsis_cmts_chk_ch_ovrlap (void);
static void								docsis_cmts_alloc_ch_wt (void);

static int								docsis_cmts_num_dnstrm_channels (void);
static void								docsis_cmts_get_dnstrm_ch_profile_details (const char* attr_name, Objid attr_objid, DocsisT_Dnstrm_Ch_Profile_Info** dnstrm_ch_attr_ptr); 
static void								docsis_cmts_first_sync (void); 

/* Call-back functions.		*/

EXTERN_C_BEGIN

int										docsis_lev_bes_click (void *x);
void									docsis_lev_bes_reset (void *x);
void									docsis_lev_bes_request_ind (void *x);
int										docsis_lev_rt_click (void *x);
void									docsis_lev_rt_reset (void *x);
void									docsis_lev_rt_request_ind (void *x);
int										docsis_lev_ug_click (void *x);
void									docsis_lev_ug_reset (void *x);
void									docsis_lev_ug_request_ind (void *x);
	
static void								docsis_cmts_send_first_map (void*, int);
static int 								docsis_cmts_qos_ml_compare (const void*, const void*);
static int 								docsis_cmts_service_list_sort (const void*, const void*);
static int								docsis_cmts_ch_sid_list_compare (const void*, const void*);
static void								docsis_cmts_sar_seg_handle (Packet* pkptr, int ch_id);
EXTERN_C_END	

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
	double	                 		SYNC_interval                                   ;	/* Time interval [sec] between subsequent sync 		   */
	                        		                                                	/* messages sent from the CMTS to the CM stations 	 */
	double	                 		max_prop_delay                                  ;	/* One-way propagation time [sec] to the farthest CM station. */
	double	                 		ranging_time                                    ;	/* Specifies the end of ranging */
	int	                    		cmts_address                                    ;	/* The address of this CMTS. */
	int	                    		num_dnstream_channels                           ;	/* Set to the number of Downstream Channels defined by the user */
	DocsisT_Dnstrm_Ch_Sv*	  		dnstrm_ch_sv_arr                                ;	/* Pointer to an array of structures where each structure holds */
	                        		                                                	/* information about the state variables related to a 	         */
	                        		                                                	/* downstream channel.							                                   */
	int	                    		num_upstream_channels                           ;	/* Set to the number of Upstream Channels defined by the user */
	DocsisT_Upstrm_Ch_Sv*	  		upstrm_ch_sv_arr                                ;	/* Pointer to an array of structures where each structure holds */
	                        		                                                	/* information about the state variables related to an upstream */
	                        		                                                	/* channel.											                                          */
	List*	                  		ch_sid_mpg_lptr                                 ;	/* Contains the SID to Upstream Channel ID mapping */
	Boolean	                		list_dirty                                      ;	/* Indicates whether the list containing SID to channel mapping */
	                        		                                                	/* is sorted or not											                                  */
	Boolean	                		sim_efficiency                                  ;	/* Value of sim. efficiency.	 */
	Objid	                  		mod_objid                                       ;	/* Object identifier of the surrounding module.	 */
	Objid	                  		params_attr_objid                               ;
	OmsT_Aa_Address_Handle	 		oms_aa_handle                                   ;	/* Auto-address assignment handle. Used for CM addressing.	 */
	OmsT_Pr_Handle	         		own_process_record_handle                       ;	/* Process handle registered in the model-wide process registry.	 */
	Prohandle	              		tx_controller_phandle                           ;	/* Process handle to the CMTS_TX_Controller process */
	                        		                                                	/* This is the process sending down the data.		     */
	DocsisT_Upstrm_Stat_Handles*			upstrm_ch_stat_arr                              ;	/* Pointer to an array of structures where each structure holds */
	                        		                                                	/* information about the Stat handles related to an upstream    */
	                        		                                                	/* channel.											                                          */
	Stathandle	             		global_ete_handle                               ;
	Stathandle	             		packet_load_handle                              ;
	Stathandle	             		bit_load_handle                                 ;
	Stathandle	             		packet_sec_load_handle                          ;
	Stathandle	             		bit_sec_load_handle                             ;
	DocsisT_Ch_Assgn_Mode	  		ch_assgn_mode                                   ;	/* Specifies whether this CMTS will assign channels to	 */
	                        		                                                	/* individual CMs or whether the channel ID selected	   */
	                        		                                                	/* by CMs will be used.									                        */
	} docsis_cmts_state;

#define SYNC_interval           		op_sv_ptr->SYNC_interval
#define max_prop_delay          		op_sv_ptr->max_prop_delay
#define ranging_time            		op_sv_ptr->ranging_time
#define cmts_address            		op_sv_ptr->cmts_address
#define num_dnstream_channels   		op_sv_ptr->num_dnstream_channels
#define dnstrm_ch_sv_arr        		op_sv_ptr->dnstrm_ch_sv_arr
#define num_upstream_channels   		op_sv_ptr->num_upstream_channels
#define upstrm_ch_sv_arr        		op_sv_ptr->upstrm_ch_sv_arr
#define ch_sid_mpg_lptr         		op_sv_ptr->ch_sid_mpg_lptr
#define list_dirty              		op_sv_ptr->list_dirty
#define sim_efficiency          		op_sv_ptr->sim_efficiency
#define mod_objid               		op_sv_ptr->mod_objid
#define params_attr_objid       		op_sv_ptr->params_attr_objid
#define oms_aa_handle           		op_sv_ptr->oms_aa_handle
#define own_process_record_handle		op_sv_ptr->own_process_record_handle
#define tx_controller_phandle   		op_sv_ptr->tx_controller_phandle
#define upstrm_ch_stat_arr      		op_sv_ptr->upstrm_ch_stat_arr
#define global_ete_handle       		op_sv_ptr->global_ete_handle
#define packet_load_handle      		op_sv_ptr->packet_load_handle
#define bit_load_handle         		op_sv_ptr->bit_load_handle
#define packet_sec_load_handle  		op_sv_ptr->packet_sec_load_handle
#define bit_sec_load_handle     		op_sv_ptr->bit_sec_load_handle
#define ch_assgn_mode           		op_sv_ptr->ch_assgn_mode

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	docsis_cmts_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((docsis_cmts_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

/***** Initialization procedures *****/
static void
docsis_cmts_proc_reg (void)
	{
	Objid				node_objid;
	Objid				docsis_comp_objid;
	Prohandle			proc_prohandle;
	char				proc_model_name [128];

	/** Register the process in the model-wide registry.	**/
	FIN (docsis_cmts_proc_reg ());
	
	/* Obtain surrounding module and node object IDs	*/
	mod_objid 		= op_id_self ();
	node_objid 		= op_topo_parent (mod_objid);

	/* Get process handle to itself.	*/
	proc_prohandle 	= op_pro_self ();

	/* Get the object id of the "DOCSIS CMTS Parameters" compund attribute 	*/
	op_ima_obj_attr_get (mod_objid, "DOCSIS CMTS Parameters", &docsis_comp_objid);

	/* Get the object id of the next level, which holds all attributes	*/								   
	params_attr_objid = op_topo_child (docsis_comp_objid, OPC_OBJTYPE_GENERIC, 0);
	
	/* Obtain the assigned MAC address.	*/
	op_ima_obj_attr_get (params_attr_objid, "Address", &cmts_address);
	
	/* Obtain the address assigned to this node.			*/
	oms_aa_handle = oms_aa_address_handle_get ((char*)"MAC Addresses", (char*)"Address");
	
	/* Obtain the name of the process.	*/
	op_ima_obj_attr_get (mod_objid, "process model", proc_model_name);

	/* Register this CMTS mgr MAC process in the model wide registry.	*/
	own_process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register (
				node_objid, mod_objid, proc_prohandle, proc_model_name);

	/* Register this protocol attribute and the station address of	*/
	/* this process into the model-wide registry.					*/
	oms_pr_attr_set (own_process_record_handle,
		"protocol",				OMSC_PR_STRING,		"mac",
		"mac_type",				OMSC_PR_STRING,		"docsis",
		"docsis_type",			OMSC_PR_STRING,		"cmts",
		"mc_address",			OMSC_PR_POINTER,	&cmts_address,
		"auto address handle",	OMSC_PR_POINTER,	oms_aa_handle,
		OPC_NIL);
	
	FOUT;
	}

static Boolean
docsis_cmts_bus_connected (void)
	{
	Objid 		tx_objid;
	
	/** Determine whether the surrounding node is connected to a bus.	**/
	FIN (docsis_cmts_bus_connected ());
	
	/* Get the object ID of the transmitter connected to the MAC module.	*/
	tx_objid = op_topo_assoc (mod_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_BUTX, 0);

	if (op_topo_assoc_count (tx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_LKBUS) > 0)
		{
		/** The node is connected to a bus.	**/
		FRET (OPC_TRUE);
		}
	
	FRET (OPC_FALSE);
	}

static void
docsis_cmts_sv_init (void)
	{
	int							i, j;
	int							request_data_length;
		
	/** Initialize state variables.	**/
	FIN (docsis_cmts_sv_init (void));
	
	/* Perform auto-addressing for the MAC address. Apart	*/
	/* from dynamically addresses, if auto-assigned, the	*/
	/* address resolution function also detects duplicate	*/
	/* static assignments. By default, each address is		*/
	/* considered as being a valid destination unless it is	*/
	/* explicitly set.										*/
	oms_aa_address_resolve (oms_aa_handle, params_attr_objid, &cmts_address);

	for (j = 0; j < num_upstream_channels; j++)
		{
		/** Channel Id being used as an index to access the appropriate state variable structure **/
				
		/* Create a receive buffer for each channel 	*/
		upstrm_ch_sv_arr[j].rec_buffer = op_sar_buf_create (OPC_SAR_BUF_TYPE_REASSEMBLY, OPC_SAR_BUF_OPT_DEFAULT);
	
		/* Allocate memory for UCD data structure.	*/
		upstrm_ch_sv_arr[j].ucd_ptr = docsis_cmts_ucd_mem_alloc ();
	
		/* Initialize the CM count.	*/
		upstrm_ch_sv_arr[j].num_stations = 0;
		
		/* Initialize the maintenence overhead used for maintenence IEs creation.	*/
		upstrm_ch_sv_arr[j].sys_ovrhd_ptr = docsis_cmts_sys_ovrhd_init ();
		}
	
	/* Get necessary simulation attributes.	*/
	docsis_cmts_get_attributes ();
	
	/* Allocate weights to the upstream channels in proportion to their data rates */
	docsis_cmts_alloc_ch_wt ();
	
	/* Create TX Controller process and invoke it.	*/
	tx_controller_phandle = op_pro_create ("docsis_cmts_txctl", dnstrm_ch_sv_arr);
	
	/* Inform the child process about the number of downstreams being used */
	op_pro_invoke (tx_controller_phandle, &num_dnstream_channels);
	
	/* Initialize maximum propagation delay.	*/
	max_prop_delay = 0;
		
	/* Register statistic handles.	*/
	docsis_cmts_register_stat_handles ();
	
	/* Create a list to maintain a mapping between the SID and Upstream channel id assigned to the CMs */
	ch_sid_mpg_lptr 		= op_prg_list_create();
	
	for (j = 0; j < num_upstream_channels; j++)
		{
   		/** Channel Id being used as an index to access the appropriate state variable structure **/
		
		/* Create MAP's IE lists.		*/
		upstrm_ch_sv_arr[j].ie_lst_req_data 	= op_prg_list_create ();
		upstrm_ch_sv_arr[j].ie_lst_maint    	= op_prg_list_create ();
		upstrm_ch_sv_arr[j].ie_lst_short    	= op_prg_list_create ();
		upstrm_ch_sv_arr[j].ie_lst_long     	= op_prg_list_create ();
		upstrm_ch_sv_arr[j].ie_lst_data_ack 	= op_prg_list_create ();
		upstrm_ch_sv_arr[j].ie_lst_pending		= op_prg_list_create ();

		upstrm_ch_sv_arr[j].request_list 		= (List**) op_prg_mem_alloc (DOCSISC_PRIORITY_NUMBER * sizeof (List*));
	
		for (i = 0; i < DOCSISC_PRIORITY_NUMBER; i++)
			{
			upstrm_ch_sv_arr[j].request_list[i] = op_prg_list_create ();   
			}

		upstrm_ch_sv_arr[j].best_effort_lptr 	= op_prg_list_create ();
		upstrm_ch_sv_arr[j].nrt_polling_lptr 	= op_prg_list_create ();
		upstrm_ch_sv_arr[j].rt_polling_lptr 	= op_prg_list_create ();
		upstrm_ch_sv_arr[j].unslct_grant_lptr	= op_prg_list_create ();

		upstrm_ch_sv_arr[j].master_lptr 		= op_prg_list_create ();

	
		/* Compute the time duration of a single slot.	*/
		docsis_cmts_compute_slot_time (j);

		/* Compute the maximumm MAP size.		*/
		docsis_cmts_compute_max_MAP (j);

		/* Initialize last_map_time which records the when a MAP	*/
		/* was sent last time.										*/
		upstrm_ch_sv_arr[j].last_map_time = 0.0;
	
		upstrm_ch_sv_arr[j].last_ack_time = 0.0;

		upstrm_ch_sv_arr[j].master_list_dirty = OPC_FALSE;

			
		/* Calculate how many slots should be allocated for individual requests.	*/
		request_data_length = docsis_compute_upstream_phy_oh (DOCSISC_MSG_MAC_HDR_NO_EHDR_SIZE, (upstrm_ch_sv_arr[j].ucd_ptr)->req_FEC_codeword, 
								(upstrm_ch_sv_arr[j].ucd_ptr)->req_FEC_parity, (upstrm_ch_sv_arr[j].ucd_ptr)->req_preamble, (upstrm_ch_sv_arr[j].ucd_ptr)->req_guard_time, (upstrm_ch_sv_arr[j].ucd_ptr)->req_last_cdwrd_shorten); 
			
		upstrm_ch_sv_arr[j].request_slots = docsis_int_div_up (request_data_length, (upstrm_ch_sv_arr[j].ucd_ptr)->minislot_size);
	
		}
			
	/* Read the value set for simulation efficiency.	*/
	op_ima_sim_attr_get (OPC_IMA_TOGGLE, "DOCSIS Sim Efficiency", &sim_efficiency);

	FOUT;	
	}


/***** MAP-related functions. *****/

int
docsis_lev_bes_click (void *x)
    {
    DocsisT_Svc_Envelope *typecasted;

	/** Click method (called each map) for Best Effort Scheduler	**/
	/** The best effort scheduler doesn't care when MAPs are to be	**/
	/** generated.													**/
    FIN (docsis_lev_bes_click());

	typecasted = (DocsisT_Svc_Envelope*)x;

	
    FRET(0);
    }


void
docsis_lev_bes_reset (void *x)
    {
	/** Reset method for Best Effort Scheduler	**/
    /** The best effort scheduler doesn't care when a particular 	**/
	/** request is granted.											**/
    FIN (docsis_lev_bes_reset (x));
    
    FOUT;
    }


void
docsis_lev_bes_request_ind (void *x)
    {
	/** Request indication method for best effort scheduler.	**/
	/** The best effort scheduler doesn't care if a request 	**/
	/** has arrived 											**/
    FIN (docsis_lev_bes_request_ind (x));

    FOUT;
    }


static DocsisT_Svc_Envelope* 
docsis_lev_best_eff_shaper (void)
	{
	DocsisT_Svc_Envelope*				s_ptr;
	
	FIN (docsis_lev_best_eff_shaper ());
	
	 /*
     * This could probably be cleaned up at some point.  These variables
     * used to be employed in providing some service to the simulation.
     * However, all of the important functions have been relocated to 
     * individual sub-processes so these are set to known values and 
     * then ignored.
     */
    s_ptr = (DocsisT_Svc_Envelope*) op_prg_mem_alloc (sizeof (DocsisT_Svc_Envelope));

    s_ptr->state 	 		= 0;
    s_ptr->modulus 			= 0;
    s_ptr->grant_required 	= 0;
    s_ptr->grant_pending 	= 0;
    s_ptr->last_grant 		= op_sim_time();
    s_ptr->click_req 		= docsis_lev_bes_click;
    s_ptr->reset_req 		= docsis_lev_bes_reset;
    s_ptr->request_ind 		= docsis_lev_bes_request_ind;

    FRET (s_ptr);
    }

int
docsis_lev_rt_click (void *x)
    {
    DocsisT_Svc_Envelope *typecasted = (DocsisT_Svc_Envelope*)x;
    int			rpi;

	/** Invoke the process and return the response.	**/
    FIN (docsis_lev_rt_click (x));

    rpi = DocsisC_Rtp_Type_Click;
    op_pro_invoke (typecasted->opt_subprocess, &rpi);

    FRET (*(typecasted->return_region));
    }


void
docsis_lev_rt_reset (void *x)
    {
    DocsisT_Svc_Envelope *	typecasted = (DocsisT_Svc_Envelope*)x;
    int		rpi;

	/** Invoke reset process for RTP scheduler.	**/
    FIN (docsis_lev_rt_reset ());

    rpi = DocsisC_Rtp_Type_Grant;
	
    op_pro_invoke (typecasted->opt_subprocess, &rpi);
	
    FOUT;
    }


void
docsis_lev_rt_request_ind (void *x)
    {
    DocsisT_Svc_Envelope *typecasted = (DocsisT_Svc_Envelope*)x;
    int		rpi;

	/** Invoke request indication method for RTP scheduler.	**/
    FIN (docsis_lev_rt_request_ind (x));

    rpi = DocsisC_Rtp_Type_Req;
	
    op_pro_invoke (typecasted->opt_subprocess, &rpi);

    FOUT;
    }


DocsisT_Svc_Envelope*
docsis_lev_svc_env_mem_alloc (void)
	{
    DocsisT_Svc_Envelope*		s_ptr;
	static int					svc_env_data_defined = OPC_FALSE;
	static Pmohandle			svc_env_data_pmh;
	
	/** Allocate memory for Sevice Envelope data structure.	**/
	FIN (docsis_lev_svc_env_mem_alloc ());

		/* Use pooled memory to allocate memory for DS. 	*/
	if (svc_env_data_defined == OPC_FALSE)
		{
		/* Define pool memory.	*/
		svc_env_data_pmh = op_prg_pmo_define ("Docsis Serv. Env. Data", sizeof (DocsisT_Svc_Envelope), 100);

		/* Prevent redundant definition. */
		svc_env_data_defined = OPC_TRUE;
		}
	
	/* Allocate memory for structure */
    s_ptr = (DocsisT_Svc_Envelope*) op_prg_pmo_alloc (svc_env_data_pmh);

	FRET (s_ptr);
	}


static DocsisT_Svc_Envelope*
docsis_lev_rt_shaper_init (DocsisT_Cmts_QoS_Entry* qos_ptr)
    {
    DocsisT_Svc_Envelope*		s_ptr;
    DocsisT_Rtp_Proc_Param*		rpp;

	/** Create a new shaper for a Real Time Polling scheduler.	**/
    FIN (docsis_lev_rt_shaper_init (qos_ptr));

	/* Allocate memory for structure */
    s_ptr = docsis_lev_svc_env_mem_alloc ();

    s_ptr->state 			= 0;
    s_ptr->modulus 			= 0;
    s_ptr->grant_required 	= 0;
    s_ptr->grant_pending 	= 0;
    s_ptr->last_grant 		= op_sim_time();
    s_ptr->click_req 		= docsis_lev_rt_click;
    s_ptr->reset_req 		= docsis_lev_rt_reset;
    s_ptr->request_ind 		= docsis_lev_rt_request_ind;

	/* Allocate the memory which will be passed to the child RTP process.	*/
    rpp = (DocsisT_Rtp_Proc_Param *) op_prg_mem_alloc (sizeof (DocsisT_Rtp_Proc_Param));
	
    if (!rpp)
		{
		op_sim_end ("Memory allocation failure in the DOCSIS CMTS process.", "Unable to allocate memory.", OPC_NIL, OPC_NIL);
		}

    rpp->poll_interval 		= qos_ptr->qos_params->grant_interval;
	
    rpp->sync_interval 		= rpp->poll_interval * DOCSISC_QOS_RT_SYNC_INTERVAL_MULT;
    rpp->drift_interval 	= DOCSISC_QOS_RT_DRIFT_INTERVAL;
    rpp->return_region 		= 0;
    rpp->max_poll_interval 	= DOCSISC_QOS_RT_MAX_POLL_INTERVAL_MULT * rpp->poll_interval;
    rpp->attached_sid 		= qos_ptr->qos_params->SID;

    s_ptr->return_region 	= &rpp->return_region;

	/* Create the RTP process.	*/
    s_ptr->opt_subprocess 	= op_pro_create ("docsis_cmts_rtp", rpp);

	/* Invoke the process.		*/
    op_pro_invoke (s_ptr->opt_subprocess, OPC_NIL);
    
    FRET (s_ptr);
    }

int
docsis_lev_ug_click (void *x)
    {
    DocsisT_Svc_Envelope *	typecasted = (DocsisT_Svc_Envelope*)x;
    int				usi;

	/** Invoke click method for USG scheduler.	**/
    FIN (docsis_lev_ug_click ());
	
    usi = DocsisC_Usg_Type_Click;	
	
    op_pro_invoke (typecasted->opt_subprocess, &usi);

    FRET (*(typecasted->return_region));
    }


void
docsis_lev_ug_reset (void *x)
    {
    DocsisT_Svc_Envelope*		typecasted = (DocsisT_Svc_Envelope*)x;
    int							usi;

	/** Invoke the reset (grant) method for USG scheduler.	**/
	/** This function is called after a request has been	**/
	/** granted in the current MAP. It informs the invoked 	**/
	/** process that a request has been granted.			**/
    FIN (docsis_lev_ug_reset());

	usi = DocsisC_Usg_Type_Grant;
	
    op_pro_invoke (typecasted->opt_subprocess, &usi);

    FOUT;
    }


void
docsis_lev_ug_request_ind (void *x)
    {
	/** Return request indication method for USG scheduler.	**/
    FIN (docsis_lev_ug_request_ind());
   
    FOUT;
    }

DocsisT_Svc_Envelope *
docsis_lev_usg_shaper_init (DocsisT_Cmts_QoS_Entry* qos_ptr, int ch_id)
    {
    DocsisT_Svc_Envelope*		s_ptr;
    DocsisT_Usg_Proc_Param*		usp;

	/** Create a new Unsolicited Grant Shaper scheduler.			**/
    FIN (docsis_lev_usg_shaper_init (qos_ptr, ch_id));

	/* Allocate memory for envelope.	*/
    s_ptr = docsis_lev_svc_env_mem_alloc ();
	
	/* Initialize its fields.	*/
    s_ptr->state 			= 0;
    s_ptr->modulus 			= 0;
    s_ptr->last_grant 		= 0.0;
    s_ptr->click_req 		= docsis_lev_ug_click;
    s_ptr->reset_req 		= docsis_lev_ug_reset;
    s_ptr->request_ind 		= docsis_lev_ug_request_ind;
    s_ptr->grant_required 	= s_ptr->grant_pending = 0;

	/* Allocate memory for information passed to the child process.	*/
    usp = (DocsisT_Usg_Proc_Param*) op_prg_mem_alloc (sizeof (DocsisT_Usg_Proc_Param));
	
    if (usp == OPC_NIL)
		{
		op_sim_end("Assertion Failure", "CMTS Manager", "Memory allocation"
		   " failure", "docsis_lev_us_shaper_new()");
		}
	
	/* Set grant interval.	*/
	if (upstrm_ch_sv_arr[ch_id].usg_grant_interval == DOCSISC_UGS_INTERVAL_FROM_CM)
		{
		/* Grant interval specified by individual CMs should be used.	*/
		usp->poll_interval = qos_ptr->qos_params->grant_interval;
		}
	else
		{
		/* Grant intreval specified by on CMTS should be used.	*/
		usp->poll_interval = upstrm_ch_sv_arr[ch_id].usg_grant_interval;
		}
	
    usp->return_region 				= 0;
    usp->attached_sid 				= qos_ptr->qos_params->SID;

    s_ptr->return_region 			= &usp->return_region;

	/* Create the child process.	*/
    s_ptr->opt_subprocess 	= op_pro_create ("docsis_cmts_usg", usp);

	/* Invoke the child process.	*/
    op_pro_invoke (s_ptr->opt_subprocess, OPC_NIL);
    
    FRET (s_ptr);
    }


static void
docsis_cmts_register_stat_handles (void)
    {
    int 			i, j, record_handle_list_size;
	char 			new_stat_str[128];
	Objid			arp_module_objid, ip_module_objid, strm_objid;
	int				ip_if_info;
	OmsT_Pr_Handle	process_record_handle;
	List*			proc_record_handle_lptr;
    
	/** Register statistics.	**/
    FIN (docsis_cmts_register_stat_handles (void));
        
	/* Find out information about the IP interace to which	*/
	/* it is connected.										*/
	
	/* First discover the objid of the ARP module.			*/
	proc_record_handle_lptr = op_prg_list_create ();
	oms_pr_process_discover (mod_objid, proc_record_handle_lptr, "protocol", OMSC_PR_STRING, "arp", OPC_NIL);
	record_handle_list_size = op_prg_list_size (proc_record_handle_lptr);
	if (record_handle_list_size != 1)
		{
		/* We must have one and only one ARP neighbor.		*/
		op_sim_end ("Error: either zero or several arp processes found", "as neighbor of docsis_cmts process.", "", "");
		}
	else
		{
		/*	Obtain a handle on the process record.			*/
		process_record_handle = (OmsT_Pr_Handle) op_prg_list_remove (proc_record_handle_lptr, OPC_LISTPOS_HEAD);

		/* Get the ARP module's objid.						*/
		oms_pr_attr_get (process_record_handle,	"module objid", OMSC_PR_OBJID, &arp_module_objid);	
		}

	/* Now discover the objid of the IP module.				*/
	oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_lptr, 
				"node objid", OMSC_PR_OBJID,  op_topo_parent (mod_objid),
				"protocol",   OMSC_PR_STRING, "ip",                       OPC_NIL);
	record_handle_list_size = op_prg_list_size (proc_record_handle_lptr);
	if (record_handle_list_size != 1)
		{
		/* We must have one and only one ARP neighbor.		*/
		op_sim_end ("Error: either zero or several ip processes found in the local node", "", "", "");
		}
	else
		{
		/*	Obtain a handle on the process record.			*/
		process_record_handle = (OmsT_Pr_Handle) op_prg_list_remove (proc_record_handle_lptr, OPC_LISTPOS_HEAD);

		/* Get the ARP module's objid.						*/
		oms_pr_attr_get (process_record_handle,	"module objid", OMSC_PR_OBJID, &ip_module_objid);	
		}

	/* Destroy the temporary list.							*/
	op_prg_mem_free (proc_record_handle_lptr);
	
	/* Obtain the objid of one of the streams between our	*/
	/* ARP and the IP module.								*/
	strm_objid = op_topo_connect (arp_module_objid, ip_module_objid, OPC_OBJTYPE_STRM, 0);
	
	/* Using one of the streams, get the IP interface index.*/
    op_ima_obj_attr_get (strm_objid, "ip addr index", &ip_if_info);
	
	/*	Register load-based statistic handles.						*/
	packet_load_handle     	= op_stat_reg ("DOCSIS.Load (packets)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	sprintf(new_stat_str, "Load (packets) (IF%d P0)", ip_if_info);
	op_stat_rename (packet_load_handle, new_stat_str);
	
	bit_load_handle        	= op_stat_reg ("DOCSIS.Load (bits)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	sprintf(new_stat_str, "Load (bits) (IF%d P0)", ip_if_info);
	op_stat_rename (bit_load_handle, new_stat_str);
	
	packet_sec_load_handle 	= op_stat_reg ("DOCSIS.Load (packets/sec)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	sprintf(new_stat_str, "Load (packets/sec) (IF%d P0)", ip_if_info);
	op_stat_rename (packet_sec_load_handle, new_stat_str);
	
	bit_sec_load_handle    	= op_stat_reg ("DOCSIS.Load (bits/sec)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	sprintf(new_stat_str, "Load (bits/sec) (IF%d P0)", ip_if_info);
	op_stat_rename (bit_sec_load_handle, new_stat_str);
		
	global_ete_handle 		= op_stat_reg ("DOCSIS.Delay (sec)", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
	sprintf(new_stat_str, "Delay (sec) (IF%d P0)", ip_if_info);
	op_stat_rename (global_ete_handle, new_stat_str);
	
	for (i = 0; i < num_upstream_channels; i++)
		{
		upstrm_ch_stat_arr[i].time_between_maps_shandle = op_stat_reg ("DOCSIS MAP.Time between MAPs (sec)", i, OPC_STAT_LOCAL);
		sprintf(new_stat_str, "Channel %d: Time between MAPs (sec) (IF%d P0)", upstrm_ch_stat_arr[i].upstrm_label, ip_if_info);
		op_stat_rename (upstrm_ch_stat_arr[i].time_between_maps_shandle, new_stat_str);
		
		upstrm_ch_stat_arr[i].num_ies_shandle			= op_stat_reg ("DOCSIS MAP.Number of IEs in MAP", i, OPC_STAT_LOCAL);
		sprintf(new_stat_str, "Channel %d: Number of IEs in MAP (IF%d P0)", upstrm_ch_stat_arr[i].upstrm_label, ip_if_info);
		op_stat_rename (upstrm_ch_stat_arr[i].num_ies_shandle , new_stat_str);
				
		upstrm_ch_stat_arr[i].reserved_time_shandle 	= op_stat_reg ("DOCSIS MAP.Reserved Slot Time in MAP (sec)", i, OPC_STAT_LOCAL);
		sprintf(new_stat_str, "Channel %d: Reserved Slot Time in MAP (sec) (IF%d P0)", upstrm_ch_stat_arr[i].upstrm_label, ip_if_info);
		op_stat_rename (upstrm_ch_stat_arr[i].reserved_time_shandle , new_stat_str);
				
		upstrm_ch_stat_arr[i].contention_time_shandle 	= op_stat_reg ("DOCSIS MAP.Contention Slot Time in MAP (sec)",i, OPC_STAT_LOCAL);
		sprintf(new_stat_str, "Channel %d: Contention Slot Time in MAP (sec) (IF%d P0)", upstrm_ch_stat_arr[i].upstrm_label, ip_if_info);
		op_stat_rename (upstrm_ch_stat_arr[i].contention_time_shandle, new_stat_str);
				
		upstrm_ch_stat_arr[i].num_request_ies_shandle 	= op_stat_reg ("DOCSIS MAP.Number of Request IEs in MAP", i, OPC_STAT_LOCAL);
		sprintf(new_stat_str, "Channel %d: Number of Request IEs in MAP (IF%d P0)", upstrm_ch_stat_arr[i].upstrm_label, ip_if_info);
		op_stat_rename (upstrm_ch_stat_arr[i].num_request_ies_shandle, new_stat_str);
				
		upstrm_ch_stat_arr[i].num_pending_ies_shandle 	= op_stat_reg ("DOCSIS MAP.Number of Pending IEs in MAP", i, OPC_STAT_LOCAL);
		sprintf(new_stat_str, "Channel %d: Number of Pending IEs in MAP (IF%d P0)", upstrm_ch_stat_arr[i].upstrm_label, ip_if_info);
		op_stat_rename (upstrm_ch_stat_arr[i].num_pending_ies_shandle, new_stat_str);
				
		upstrm_ch_stat_arr[i].num_grant_ies_shandle 	= op_stat_reg ("DOCSIS MAP.Number of Grant IEs in MAP",	i, OPC_STAT_LOCAL);
		sprintf(new_stat_str, "Channel %d: Number of Grant IEs in MAP (IF%d P0)", upstrm_ch_stat_arr[i].upstrm_label, ip_if_info);
		op_stat_rename (upstrm_ch_stat_arr[i].num_grant_ies_shandle, new_stat_str);
				
		upstrm_ch_stat_arr[i].num_requests_shandle 		= op_stat_reg ("DOCSIS MAP.Request Queue Length", i, OPC_STAT_LOCAL);
		sprintf(new_stat_str, "Channel %d: Request Queue Length (IF%d P0)", upstrm_ch_stat_arr[i].upstrm_label, ip_if_info);
		op_stat_rename (upstrm_ch_stat_arr[i].num_requests_shandle, new_stat_str);
		
		for (j = 0; j < DOCSISC_PRIORITY_NUMBER; j++)
			{
			upstrm_ch_stat_arr[i].num_requests_shandle_n[j] = op_stat_reg ("DOCSIS MAP.Request Subqueue Length", (DOCSISC_PRIORITY_NUMBER * i) + j, OPC_STAT_LOCAL);
			sprintf(new_stat_str, "Channel %d: Request Subqueue Length[%d] (IF%d P0)", upstrm_ch_stat_arr[i].upstrm_label, j, ip_if_info);
			op_stat_rename (upstrm_ch_stat_arr[i].num_requests_shandle_n[j], new_stat_str);
			}
    
		upstrm_ch_stat_arr[i].num_data_ack_ies_shandle 	= op_stat_reg ("DOCSIS MAP.Number of Data Ack IEs in MAP", i, OPC_STAT_LOCAL);
		sprintf(new_stat_str, "Channel %d: Number of Data Ack IEs in MAP (IF%d P0)", upstrm_ch_stat_arr[i].upstrm_label, ip_if_info);
		op_stat_rename (upstrm_ch_stat_arr[i].num_data_ack_ies_shandle, new_stat_str);
			
		/*	Register throughput-based statistic handles.				*/
		upstrm_ch_stat_arr[i].packet_thru_handle     	= op_stat_reg ("DOCSIS.Traffic Received (packets)", i, OPC_STAT_LOCAL);
		sprintf(new_stat_str, "Channel %d: Traffic Received (packets) (IF%d P0)", upstrm_ch_stat_arr[i].upstrm_label, ip_if_info);
		op_stat_rename (upstrm_ch_stat_arr[i].packet_thru_handle, new_stat_str);
		
		upstrm_ch_stat_arr[i].bit_thru_handle        	= op_stat_reg ("DOCSIS.Traffic Received (bits)", i, OPC_STAT_LOCAL);
		sprintf(new_stat_str, "Channel %d: Traffic Received (bits) (IF%d P0)", upstrm_ch_stat_arr[i].upstrm_label, ip_if_info);
		op_stat_rename (upstrm_ch_stat_arr[i].bit_thru_handle, new_stat_str);
		
		upstrm_ch_stat_arr[i].packet_sec_thru_handle 	= op_stat_reg ("DOCSIS.Traffic Received (packets/sec)", i, OPC_STAT_LOCAL);
		sprintf(new_stat_str, "Channel %d: Traffic Received (packets/sec) (IF%d P0)", upstrm_ch_stat_arr[i].upstrm_label, ip_if_info);
		op_stat_rename (upstrm_ch_stat_arr[i].packet_sec_thru_handle, new_stat_str);
		
		upstrm_ch_stat_arr[i].bit_sec_thru_handle    	= op_stat_reg ("DOCSIS.Traffic Received (bits/sec)", i, OPC_STAT_LOCAL);
		sprintf(new_stat_str, "Channel %d: Traffic Received (bits/sec) (IF%d P0)", upstrm_ch_stat_arr[i].upstrm_label, ip_if_info);
		op_stat_rename (upstrm_ch_stat_arr[i].bit_sec_thru_handle, new_stat_str);
				
		upstrm_ch_stat_arr[i].ete_handle 				= op_stat_reg ("DOCSIS.Delay (sec)", i, OPC_STAT_LOCAL);
		sprintf(new_stat_str, "Channel %d: Delay (sec) (IF%d P0)", upstrm_ch_stat_arr[i].upstrm_label, ip_if_info);
		op_stat_rename (upstrm_ch_stat_arr[i].ete_handle, new_stat_str);
		
		/*	Register management messages sent						*/
		upstrm_ch_stat_arr[i].mgmt_packet_load_handle     = op_stat_reg ("DOCSIS.Management Messages Sent (packets)", i, OPC_STAT_LOCAL);
		sprintf(new_stat_str, "Channel %d: Management Messages Sent (packets) (IF%d P0)", upstrm_ch_stat_arr[i].upstrm_label, ip_if_info);
		op_stat_rename (upstrm_ch_stat_arr[i].mgmt_packet_load_handle, new_stat_str);
	
		upstrm_ch_stat_arr[i].mgmt_bit_load_handle        = op_stat_reg ("DOCSIS.Management Messages Sent (bits)", i, OPC_STAT_LOCAL);
		sprintf(new_stat_str, "Channel %d: Management Messages Sent (bits) (IF%d P0)", upstrm_ch_stat_arr[i].upstrm_label, ip_if_info);
		op_stat_rename (upstrm_ch_stat_arr[i].mgmt_bit_load_handle, new_stat_str);
		
		upstrm_ch_stat_arr[i].mgmt_packet_sec_load_handle = op_stat_reg ("DOCSIS.Management Messages Sent (packets/sec)", i, OPC_STAT_LOCAL);
		sprintf(new_stat_str, "Channel %d: Management Messages Sent (packets/sec) (IF%d P0)", upstrm_ch_stat_arr[i].upstrm_label, ip_if_info);
		op_stat_rename (upstrm_ch_stat_arr[i].mgmt_packet_sec_load_handle, new_stat_str);
		
		upstrm_ch_stat_arr[i].mgmt_bit_sec_load_handle    = op_stat_reg ("DOCSIS.Management Messages Sent (bits/sec)", i, OPC_STAT_LOCAL);
		sprintf(new_stat_str, "Channel %d: Management Messages Sent (bits/sec) (IF%d P0)", upstrm_ch_stat_arr[i].upstrm_label, ip_if_info);
		op_stat_rename (upstrm_ch_stat_arr[i].mgmt_bit_sec_load_handle, new_stat_str);
		
		}
	
    FOUT;
    }


static int
docsis_cmts_num_dnstrm_channels (void)
	{
	Objid	temp_comp_objid_level2;
	Objid	temp_row_objid_level2;
	Objid	temp_comp_objid_level3;

	int		num_dnstrm_channels;

	/* This function returns the number of downstream channels defined in CMTS attributes */
	FIN (docsis_cmts_num_dnstrm_channels(void));
	
	op_ima_obj_attr_get (params_attr_objid, "Physical Media Parameters", &temp_comp_objid_level2);
	temp_row_objid_level2 = op_topo_child (temp_comp_objid_level2, OPC_OBJTYPE_GENERIC, 0);	
	
	op_ima_obj_attr_get (temp_row_objid_level2, "Downstream Channels", &temp_comp_objid_level3);

	num_dnstrm_channels = op_topo_child_count(temp_comp_objid_level3, OPC_OBJTYPE_GENERIC);
	FRET(num_dnstrm_channels);
	}


static int
docsis_cmts_num_upstrm_channels (void)
	{
	Objid	temp_comp_objid_level2;
	Objid	temp_row_objid_level2;
	Objid	temp_comp_objid_level3;
	Objid	temp_row_objid_level3;
	Objid	temp_comp_objid_level4;
	int		num_upstrm_channels;

	/* This function returns the number of upstream channels defined in CMTS attributes */
	FIN (docsis_cmts_num_upstrm_channels(void));
	
	op_ima_obj_attr_get (params_attr_objid, "Physical Media Parameters", &temp_comp_objid_level2);
	temp_row_objid_level2 = op_topo_child (temp_comp_objid_level2, OPC_OBJTYPE_GENERIC, 0);	
	
	op_ima_obj_attr_get (temp_row_objid_level2, "Upstream Channels", &temp_comp_objid_level3);

	temp_row_objid_level3 = op_topo_child (temp_comp_objid_level3, OPC_OBJTYPE_GENERIC, 0);	
	op_ima_obj_attr_get (temp_row_objid_level3, "Channels", &temp_comp_objid_level4);

	num_upstrm_channels = op_topo_child_count (temp_comp_objid_level4, OPC_OBJTYPE_GENERIC);
	
	FRET (num_upstrm_channels);
	}


static void
docsis_cmts_get_attributes (void)
	{
	Objid									temp_row_objid_level2;
	Objid									temp_row_objid_level3;
	Objid									temp_row_objid_level4;
	Objid									temp_comp_objid_level2;
	Objid									temp_comp_objid_level3;
	Objid									temp_comp_objid_level4;
	
	int										j;
	char									temp_id[30];

	DocsisT_Dnstrm_Ch_Profile_Info*			dnstream_ch_attr_ptr;
	DocsisT_Upstrm_Phy_Profile_Info*		upstream_phy_attr_ptr;
	DocsisT_MAP_Profile_Info*				map_attr_ptr;
	DocsisT_Modulation_Profile_Info*		modulation_attr_ptr;
	
	/** Read the DOCSIS CMTS attributes.	**/
	
	FIN (docsis_cmts_get_attributes (void));
	
	/* Get the object id of the "Physical Media Parameters" compund attribute 	*/
	op_ima_obj_attr_get (params_attr_objid, "Physical Media Parameters", &temp_comp_objid_level2);
	temp_row_objid_level2 = op_topo_child (temp_comp_objid_level2, OPC_OBJTYPE_GENERIC, 0);	
	
	/* Retreive the object id of the "Downstream Channels" attribute*/			
	op_ima_obj_attr_get (temp_row_objid_level2, "Downstream Channels", &temp_comp_objid_level3);
	
	/** Retrieve information about each downstream channel **/
	for (j = 0; j < num_dnstream_channels; j++)
		{ 
		/** Channel Id being used as an index to access the appropriate state variable structure **/

		temp_row_objid_level3 = op_topo_child (temp_comp_objid_level3, OPC_OBJTYPE_GENERIC, j);	

		/**Retreive the pointer to the Profile details**/			
		docsis_cmts_get_dnstrm_ch_profile_details ("Profile Name", temp_row_objid_level3, &dnstream_ch_attr_ptr);

		/* 	Retreive information about the physical parameters for this 	*/
		/*	upstream channel and assign it to the state variables	  		*/
		dnstrm_ch_sv_arr[j].dnstrm_bw 			 = dnstream_ch_attr_ptr->dnstrm_channel_width;
		dnstrm_ch_sv_arr[j].dnstrm_data_rate	 = dnstream_ch_attr_ptr->dnstrm_data_rate;		
	   	dnstrm_ch_sv_arr[j].dnstrm_cen_freq 	 = dnstream_ch_attr_ptr->dnstrm_center_frequency;
		dnstrm_ch_sv_arr[j].dnstrm_latency 		 = dnstream_ch_attr_ptr->dnstrm_interlv_delay;
		
		} /* end of for loop */
		
	
	/* Retreive the object id of the "Upstream Channels" attribute*/			
	op_ima_obj_attr_get (temp_row_objid_level2, "Upstream Channels", &temp_comp_objid_level3);
		
	temp_row_objid_level3 = op_topo_child (temp_comp_objid_level3, OPC_OBJTYPE_GENERIC, 0);	
   
	op_ima_obj_attr_get (temp_row_objid_level3, "Channel Assignment", &ch_assgn_mode);
	
	op_ima_obj_attr_get (temp_row_objid_level3, "Channels", &temp_comp_objid_level4);

	/** Retrieve information about each upstream channel **/
	for (j = 0; j < num_upstream_channels; j++)
		{ 
		/** Channel Id being used as an index to access the appropriate state variable structure **/

		temp_row_objid_level4 = op_topo_child (temp_comp_objid_level4, OPC_OBJTYPE_GENERIC, j);	
		
		/**Retrieve the Upstream Channel label**/
		op_ima_obj_attr_get (temp_row_objid_level4, "Channel ID", &(upstrm_ch_stat_arr[j].upstrm_label));

		/**Retreive the pointer to the Upstream Physical Profile details**/			
		docsis_cmts_get_phy_profile_details ("Upstream Physical Profile", temp_row_objid_level4, &upstream_phy_attr_ptr);
		
		/* 	Retreive information about the physical parameters for this 	*/
		/*	upstream channel and assign it to the state variables	  		*/
		(upstrm_ch_sv_arr[j].ucd_ptr)->cmts_rx_data_rate 	= upstream_phy_attr_ptr->ch_data_rate;
		(upstrm_ch_sv_arr[j].ucd_ptr)->cmts_rx_bw 			= upstream_phy_attr_ptr->ch_channel_width;
		(upstrm_ch_sv_arr[j].ucd_ptr)->cmts_rx_freq 		= upstream_phy_attr_ptr->ch_center_frequency;
		(upstrm_ch_sv_arr[j].ucd_ptr)->minislot_size 		= upstream_phy_attr_ptr->ch_bytes_per_minislot;
		(upstrm_ch_sv_arr[j].ucd_ptr)->cmts_frag_support	= upstream_phy_attr_ptr->ch_frag_support;
		(upstrm_ch_sv_arr[j].ucd_ptr)->cmts_conc_support	= upstream_phy_attr_ptr->ch_conc_support;
		
		upstrm_ch_sv_arr[j].UCD_interval 					= upstream_phy_attr_ptr->ch_ucd_interarrival_time;
	
	
		/**Retreive the pointer to the Modulation Profile details**/			
		docsis_cmts_get_modulation_profile_details ("Modulation Profile", temp_row_objid_level4, &modulation_attr_ptr);
	
		/*Retreive the details of the specified  Modulation Profile */			
	
		/* 	Retreive information about "Request Frames Overhead" sub attribute 	*/
		/*	and assign it to the state variables								*/
		(upstrm_ch_sv_arr[j].ucd_ptr)->req_preamble				=	modulation_attr_ptr->req_frames_ohd->preamble;
		(upstrm_ch_sv_arr[j].ucd_ptr)->req_FEC_parity			=	modulation_attr_ptr->req_frames_ohd->FEC_parity;
		(upstrm_ch_sv_arr[j].ucd_ptr)->req_FEC_codeword			=	modulation_attr_ptr->req_frames_ohd->FEC_codeword;
		(upstrm_ch_sv_arr[j].ucd_ptr)->req_guard_time			=	modulation_attr_ptr->req_frames_ohd->guard_time;
		(upstrm_ch_sv_arr[j].ucd_ptr)->req_last_cdwrd_shorten	=	(DocsisT_Phy_Last_Cdwrd) modulation_attr_ptr->req_frames_ohd->last_cdwrd_shorten;
	

		/* 	Retreive information about "Request/Data Frames Overhead" sub attribute */
		/*	and assign it to the state variables									*/
		(upstrm_ch_sv_arr[j].ucd_ptr)->req_data_preamble			=	modulation_attr_ptr->req_data_frames_ohd->preamble;
		(upstrm_ch_sv_arr[j].ucd_ptr)->req_data_FEC_parity			=	modulation_attr_ptr->req_data_frames_ohd->FEC_parity;
		(upstrm_ch_sv_arr[j].ucd_ptr)->req_data_FEC_codeword		=	modulation_attr_ptr->req_data_frames_ohd->FEC_codeword;
		(upstrm_ch_sv_arr[j].ucd_ptr)->req_data_guard_time			=	modulation_attr_ptr->req_data_frames_ohd->guard_time;
		(upstrm_ch_sv_arr[j].ucd_ptr)->req_data_last_cdwrd_shorten	=	(DocsisT_Phy_Last_Cdwrd) modulation_attr_ptr->req_data_frames_ohd->last_cdwrd_shorten;

	
		/* 	Retreive information about "Short Data Frames Overhead" sub attribute 	*/
		/*	and assign it to the state variables									*/
		(upstrm_ch_sv_arr[j].ucd_ptr)->short_data_preamble				=	modulation_attr_ptr->short_data_frames_ohd->preamble;
		(upstrm_ch_sv_arr[j].ucd_ptr)->short_data_FEC_parity			=	modulation_attr_ptr->short_data_frames_ohd->FEC_parity;
		(upstrm_ch_sv_arr[j].ucd_ptr)->short_data_FEC_codeword			=	modulation_attr_ptr->short_data_frames_ohd->FEC_codeword;
		(upstrm_ch_sv_arr[j].ucd_ptr)->short_data_guard_time			=	modulation_attr_ptr->short_data_frames_ohd->guard_time;
		(upstrm_ch_sv_arr[j].ucd_ptr)->short_data_last_cdwrd_shorten	=	(DocsisT_Phy_Last_Cdwrd) modulation_attr_ptr->short_data_frames_ohd->last_cdwrd_shorten;

			
		/* 	Retreive information about "Long Data Frames Overhead" sub attribute	 */
		/*	and assign it to the state variables									 */
		(upstrm_ch_sv_arr[j].ucd_ptr)->long_data_preamble			=	modulation_attr_ptr->long_data_frames_ohd->preamble;
		(upstrm_ch_sv_arr[j].ucd_ptr)->long_data_FEC_parity			=	modulation_attr_ptr->long_data_frames_ohd->FEC_parity;
		(upstrm_ch_sv_arr[j].ucd_ptr)->long_data_FEC_codeword		=	modulation_attr_ptr->long_data_frames_ohd->FEC_codeword;
		(upstrm_ch_sv_arr[j].ucd_ptr)->long_data_guard_time			=	modulation_attr_ptr->long_data_frames_ohd->guard_time;
		(upstrm_ch_sv_arr[j].ucd_ptr)->long_data_last_cdwrd_shorten	=	(DocsisT_Phy_Last_Cdwrd) modulation_attr_ptr->long_data_frames_ohd->last_cdwrd_shorten;

		/* Calculate the minimum packet size.	*/
		upstrm_ch_sv_arr[j].min_phy_pk_size = docsis_compute_upstream_phy_oh (upstream_phy_attr_ptr->ch_min_frag_size, 
																	(upstrm_ch_sv_arr[j].ucd_ptr)->short_data_FEC_codeword, 
																	(upstrm_ch_sv_arr[j].ucd_ptr)->short_data_FEC_parity,  
																	(upstrm_ch_sv_arr[j].ucd_ptr)->short_data_preamble, 
																	(upstrm_ch_sv_arr[j].ucd_ptr)->short_data_guard_time, 
																	(upstrm_ch_sv_arr[j].ucd_ptr)->short_data_last_cdwrd_shorten);
				
		/**Retreive the pointer to the MAP Profile details**/			
		docsis_cmts_get_map_profile_details ("MAP Profile", temp_row_objid_level4, &map_attr_ptr);
		
		/*Retreive the details of the specified  MAP Profile */	
		upstrm_ch_sv_arr[j].map_constant_time_used	= map_attr_ptr->ch_map_constant_time_used;
	
		upstrm_ch_sv_arr[j].map_constant_time 				= 	map_attr_ptr->ch_map_constant_time;
		upstrm_ch_sv_arr[j].usg_grant_interval				= 	map_attr_ptr->ch_usg_grant_interval;
		upstrm_ch_sv_arr[j].num_contention_slots			=	map_attr_ptr->ch_num_contention_slots;
		(upstrm_ch_sv_arr[j].ucd_ptr)->data_backoff_start	=	map_attr_ptr->ch_data_backoff_start;
		(upstrm_ch_sv_arr[j].ucd_ptr)->data_backoff_end		=	map_attr_ptr->ch_data_backoff_end;
		(upstrm_ch_sv_arr[j].ucd_ptr)->short_grant_limit	=	map_attr_ptr->ch_short_grant_limit;
		(upstrm_ch_sv_arr[j].ucd_ptr)->payload_limit		=	map_attr_ptr->ch_payload_limit;
		(upstrm_ch_sv_arr[j].sys_ovrhd_ptr)->init_region	=	map_attr_ptr->ch_init_region;
		(upstrm_ch_sv_arr[j].sys_ovrhd_ptr)->stn_period		=	map_attr_ptr->ch_stn_period;
		
		/**Retreive the the ID of the associated downstream channel **/			
		op_ima_obj_attr_get (temp_row_objid_level4, "Associated Downstream", temp_id);
		if (strcmp(temp_id, "Default") == 0)
			{
			/* Use Downstream 0 as the default */
			upstrm_ch_sv_arr[j].dnstrm_ch_id = 0;
			}
		else
			{
			if (atoi(temp_id) >= num_dnstream_channels)
				{
				/* The specified Downstream does not exist  */
				/* Use the the Default downstream 0 and	    */
				/* log a meesage.							*/
				upstrm_ch_sv_arr[j].dnstrm_ch_id = 0;
				docsis_log_dnstrm_not_exists ();
				}
			else
				{
				upstrm_ch_sv_arr[j].dnstrm_ch_id = atoi(temp_id);
				}
			}
		
		(upstrm_ch_sv_arr[j].ucd_ptr)->latency 				= dnstrm_ch_sv_arr[upstrm_ch_sv_arr[j].dnstrm_ch_id].dnstrm_latency;
		(upstrm_ch_sv_arr[j].ucd_ptr)->cmts_tx_freq 		= dnstrm_ch_sv_arr[upstrm_ch_sv_arr[j].dnstrm_ch_id].dnstrm_cen_freq;
		(upstrm_ch_sv_arr[j].ucd_ptr)->cmts_tx_bw 			= dnstrm_ch_sv_arr[upstrm_ch_sv_arr[j].dnstrm_ch_id].dnstrm_bw;
		(upstrm_ch_sv_arr[j].ucd_ptr)->cmts_tx_data_rate 	= dnstrm_ch_sv_arr[upstrm_ch_sv_arr[j].dnstrm_ch_id].dnstrm_data_rate;

		
		} /* end of for loop */

	
	/* Retreive the object id of the "Management Message Intervals" attribute*/			
	op_ima_obj_attr_get (params_attr_objid, "Management Message Intervals", &temp_comp_objid_level2);
	temp_row_objid_level2 = op_topo_child (temp_comp_objid_level2, OPC_OBJTYPE_GENERIC, 0);	

	/* Get Information from the attribute and assign it to the simulation variables*/
	op_ima_obj_attr_get (temp_row_objid_level2, "End of Ranging", 			&ranging_time);
	op_ima_obj_attr_get (temp_row_objid_level2, "SYNC Interarrival Time", 	&SYNC_interval);
	
	/* Check whether there is an overlap among any of the upstream and downstream channels */
	docsis_cmts_chk_ch_ovrlap();
	
	FOUT;

	}



static void 
docsis_cmts_compute_slot_time (int ch_id)
    {
	/** Computes the size of each minislot based on the following formula:					**/
	/** slot_size[sec/slot] = 8[bits/byte] * 												**/
	/** (upstrm_ch_sv_arr[j].ucd_ptr)->minislot_size[bytes] / upstream_data_rate[bits/sec]	**/
    FIN (docsis_cmts_compute_slot_time (ch_id));
		
    upstrm_ch_sv_arr[ch_id].slot_time = 8.0 * (upstrm_ch_sv_arr[ch_id].ucd_ptr)->minislot_size / (upstrm_ch_sv_arr[ch_id].ucd_ptr)->cmts_rx_data_rate;

    FOUT;
    }


static void 
docsis_cmts_compute_max_MAP (int ch_id)
    {
    double 		max_map_size;
    
	/** Compute the size (in bytes) of the maximum MAP 	**/	
	/** and the associated transmission delay.			**/						
    FIN (docsis_cmts_compute_max_MAP (ch_id));

    /* Compute the max MAP size in bytes. */
    max_map_size = (DOCSISC_MSG_IE_SIZE * DOCSISC_MAX_MAP_IES) + DOCSISC_MSG_MNG_HDR_SIZE + DOCSISC_MSG_BASE_MAP_SIZE;

    /* Compute the maximum MAP transmission delay. */
    upstrm_ch_sv_arr[ch_id].max_MAP_tx_delay = 8 * max_map_size / (upstrm_ch_sv_arr[ch_id].ucd_ptr)->cmts_tx_data_rate;
    
    FOUT;
    }


static DocsisT_Map_Sys_Ovrhd*
docsis_cmts_sys_ovrhd_init (void)
    {
	DocsisT_Map_Sys_Ovrhd *so_ptr;

	/** Create a data structure to manage the system 	**/
	/** overhead within future MAPs.					**/    
    FIN (docsis_cmts_sys_ovrhd_init (void));

    so_ptr = (DocsisT_Map_Sys_Ovrhd*) op_prg_mem_alloc (sizeof (DocsisT_Map_Sys_Ovrhd));

    so_ptr->first_time 			= OPC_TRUE;
    so_ptr->last_click 			= 0.0;
    so_ptr->coverage 			= 0.0;

    so_ptr->stn_period 			= 0;	/* This will be later set to station maintenance period	*/
    so_ptr->init_region_timer 	= DOCSISC_STN_MTN_MAP_PERIOD;

    so_ptr->init_region 		= 0;
    
    FRET (so_ptr);
    }


static DocsisT_Ucd*
docsis_cmts_ucd_mem_alloc (void)
	{
	DocsisT_Ucd*	ucd;
	
	/** Allocate memory for UCD data structure.	**/
	FIN (docsis_cmts_ucd_mem_alloc ());
	
	/* Allocate memory for UCD.	*/
	ucd = (DocsisT_Ucd*) op_prg_mem_alloc (sizeof (DocsisT_Ucd));
	
	/* Initialize list pointers.	*/
	ucd->lst_req_data		= OPC_NIL;
   	ucd->lst_maint			= OPC_NIL;
	ucd->lst_short			= OPC_NIL;
	ucd->lst_long			= OPC_NIL;
	ucd->lst_data_ack		= OPC_NIL;
	ucd->lst_pending		= OPC_NIL;
	
	FRET (ucd);
	}


static void
docsis_cmts_first_sync()
	{
	double 	pk_size;
	int		i;
	
	/** Creates the first SYNC message for the CMs.	**/
	FIN (docsis_cmts_first_sync ());
	
	pk_size = docsis_cmts_send_sync (tx_controller_phandle, cmts_address, DEFAULT_DOWNSTREAM);

	/* Record statistics.	*/
	for (i = 0; i < num_upstream_channels; i++)
		{
		op_stat_write (upstrm_ch_stat_arr[i].mgmt_packet_load_handle, 1.0);
		op_stat_write (upstrm_ch_stat_arr[i].mgmt_packet_sec_load_handle, 1.0);
		op_stat_write (upstrm_ch_stat_arr[i].mgmt_bit_load_handle,    (double) pk_size);
		op_stat_write (upstrm_ch_stat_arr[i].mgmt_bit_sec_load_handle,(double) pk_size);
		}
	
	FOUT ;
	}
	


static void
docsis_msg_ucd_first_send ()
	{
	Packet*						pkt_ptr;
	DocsisT_Ucd*				ucd_cp_ptr;
	int 						j;
	Ici*						iciptr;
	
	/** Creates the first UCD message for each upstream channel		**/
	/** Unlike subsequent ucd messages, this message carries the	**/
	/** the UCD information.								**/
	FIN (docsis_msg_ucd_first_send ());
	
	/* Send the first UCD message for each upstream channel */
	for (j = 0; j < num_upstream_channels; j++)
		{

		/* Create the UCD message.	*/
		/* This message does not have the UCD field set.	*/
		pkt_ptr = docsis_msg_ucd_create (cmts_address, j);
	
		/* Create a copy of the UCD data structure.	*/
		ucd_cp_ptr = (DocsisT_Ucd*) op_prg_mem_copy_create (upstrm_ch_sv_arr[j].ucd_ptr, sizeof (DocsisT_Ucd));
	
		/* For simulation purposes, the first UCD message also carries pointers to MAP IE lists.	*/
		ucd_cp_ptr->lst_req_data		= upstrm_ch_sv_arr[j].ie_lst_req_data;
		ucd_cp_ptr->lst_maint			= upstrm_ch_sv_arr[j].ie_lst_maint;
		ucd_cp_ptr->lst_short			= upstrm_ch_sv_arr[j].ie_lst_short;
		ucd_cp_ptr->lst_long			= upstrm_ch_sv_arr[j].ie_lst_long;
		ucd_cp_ptr->lst_data_ack		= upstrm_ch_sv_arr[j].ie_lst_data_ack;
		ucd_cp_ptr->lst_pending			= upstrm_ch_sv_arr[j].ie_lst_pending;
	
		/* Set UCD in the message.	*/
		op_pk_fd_set_ptr (pkt_ptr, 2, ucd_cp_ptr, DOCSISC_MSG_UCD_FIELD_SIZE, op_prg_mem_copy_create, op_prg_mem_free, sizeof (DocsisT_Ucd));

		/* Set the size of the packet.	*/
		op_pk_total_size_set (pkt_ptr, DOCSISC_MSG_UCD_TOTAL_SIZE);
		
		op_pk_stamp (pkt_ptr);

		/* Send the frame.	Invoke the child process to send the frame.  */
		/* Associate an ICI with this frame to inform the child process  */
		/* about the downstream on which the frame should be sent.		 */
		iciptr = op_ici_create ("docsis_cmts");
		op_ici_attr_set (iciptr, "channel_id", DEFAULT_DOWNSTREAM);
		op_pk_ici_set (pkt_ptr, iciptr);
		
		op_pro_invoke (tx_controller_phandle, pkt_ptr);
		}
	
	FOUT;
	}


static void 
docsis_cmts_store_qos_requirements (DocsisT_QoS_Params *qos_ptr, int ch_id)
    {
	int							data_pk_size;
	int							remainder;
	int			   				phy_pk_size;
	int							index;
	DocsisT_Cmts_QoS_Entry*		qos_entry_ptr;
	DocsisT_QoS_Master_Entry*	master_entry_ptr;
	DocsisT_Sid_Ch_Entry*		entry_ptr;


	/** This function stores the QoS requirements of a CM received in the Rng-Reg msg and	**/
	/** also creates a mapping between the SID and the upstream channel id assigned to CM	**/
    FIN (docsis_cmts_store_qos_requirement (qos_ptr, ch_id));

    /* Make an entry in the ch_id and SID mapping list. */
    entry_ptr = (DocsisT_Sid_Ch_Entry*) op_prg_mem_alloc (sizeof (DocsisT_Sid_Ch_Entry));
	
    entry_ptr->SID 				= qos_ptr->SID;
    entry_ptr->ch_id	 		= ch_id;

	/* Insert the entry into the ch_id and SID mapping list.	*/
	op_prg_list_insert (ch_sid_mpg_lptr,entry_ptr,OPC_LISTPOS_TAIL);
	
	/* list_dirty indicates to the lookup routine, itself based			*/
    /* on a binary search, to (re-)sort the list because it has become	*/
    /* disordered.														*/
    list_dirty = OPC_TRUE;
	
	/* Allocate memory for qos information about the CM that sent rang-reg message.	*/
	/* Note that we do not allocate memory for qos field, because that field was	*/
	/* obtained from the frame using op_pk_fd_get ().								*/
    qos_entry_ptr = (DocsisT_Cmts_QoS_Entry *) op_prg_mem_alloc (sizeof (DocsisT_Cmts_QoS_Entry));
	
	/* Set QoS parameters.	*/
	qos_entry_ptr->qos_params = qos_ptr;    
	    
    /* Need to set the Unsolicited Grant size, since the Grant	*/ 
    /*  Size attribute does not include Phy or MAC overhead. 	*/ 
	
	/* Calculate data packet size including MAC headers.	*/
	/* This is a sum of maximum packet size coming from 	*/
	/* a higher layer, MAC overhead, PDU header overhead.	*/
    data_pk_size 	= qos_ptr->max_pkt_size + DOCSISC_MSG_MAC_HDR_NO_EHDR_SIZE +  DOCSISC_MSG_PDU_HDR_SIZE;
		
	/** Now calculate the frame size on physical layer.	**/
	
	phy_pk_size = docsis_compute_upstream_phy_oh (data_pk_size, (upstrm_ch_sv_arr[ch_id].ucd_ptr)->short_data_FEC_codeword, (upstrm_ch_sv_arr[ch_id].ucd_ptr)->short_data_FEC_parity,  
					       (upstrm_ch_sv_arr[ch_id].ucd_ptr)->short_data_preamble, (upstrm_ch_sv_arr[ch_id].ucd_ptr)->short_data_guard_time, (upstrm_ch_sv_arr[ch_id].ucd_ptr)->short_data_last_cdwrd_shorten);
	
	if (phy_pk_size > (upstrm_ch_sv_arr[ch_id].ucd_ptr)->short_grant_limit)
		{
		phy_pk_size = docsis_compute_upstream_phy_oh (data_pk_size, (upstrm_ch_sv_arr[ch_id].ucd_ptr)->long_data_FEC_codeword, (upstrm_ch_sv_arr[ch_id].ucd_ptr)->long_data_FEC_parity,  
					       (upstrm_ch_sv_arr[ch_id].ucd_ptr)->long_data_preamble, (upstrm_ch_sv_arr[ch_id].ucd_ptr)->long_data_guard_time, (upstrm_ch_sv_arr[ch_id].ucd_ptr)->long_data_last_cdwrd_shorten);
		}
	
	/* Finally, calculate grant size and grant slots.	*/
    qos_entry_ptr->us_grant_size 	= 8 * phy_pk_size/(upstrm_ch_sv_arr[ch_id].ucd_ptr)->cmts_rx_data_rate;
	remainder = phy_pk_size % (upstrm_ch_sv_arr[ch_id].ucd_ptr)->minislot_size;
	
    qos_entry_ptr->us_grant_slots 	= (remainder == 0) ? (phy_pk_size / (upstrm_ch_sv_arr[ch_id].ucd_ptr)->minislot_size) : (phy_pk_size / (upstrm_ch_sv_arr[ch_id].ucd_ptr)->minislot_size + 1);
			
    /** Each QoS entry is inserted into 							**/
	/** a service list for a particularupstream scheduling service	**/
	/** Some information is also inserted in the Master list 		**/
	/** Insert the QoS entry into those  2 lists.					**/

	switch (qos_ptr->req_service)
		{
		case DocsisC_QoS_Srvc_Undefined:
		case DocsisC_QoS_Srvc_Best_Effort:
	    	op_prg_list_insert (upstrm_ch_sv_arr[ch_id].best_effort_lptr, qos_entry_ptr,OPC_LISTPOS_TAIL);
	    	index = op_prg_list_size (upstrm_ch_sv_arr[ch_id].best_effort_lptr) - 1;
	    	break;
		case DocsisC_QoS_Srvc_Non_Real_Time_Polling:
			op_prg_list_insert (upstrm_ch_sv_arr[ch_id].nrt_polling_lptr, qos_entry_ptr,OPC_LISTPOS_TAIL);
	    	index = op_prg_list_size (upstrm_ch_sv_arr[ch_id].nrt_polling_lptr) - 1;
	    	break;
		case DocsisC_QoS_Srvc_Real_Time_Polling:
			op_prg_list_insert (upstrm_ch_sv_arr[ch_id].rt_polling_lptr, qos_entry_ptr,OPC_LISTPOS_TAIL);
	    	index = op_prg_list_size (upstrm_ch_sv_arr[ch_id].rt_polling_lptr) - 1;
	    	break;
		case DocsisC_QoS_Srvc_Unslctd_Grant:
			op_prg_list_insert (upstrm_ch_sv_arr[ch_id].unslct_grant_lptr, qos_entry_ptr,OPC_LISTPOS_TAIL);
	    	index = op_prg_list_size (upstrm_ch_sv_arr[ch_id].unslct_grant_lptr) - 1;
	    	break;
		default: 
			op_sim_end ("Invalid QoS Encoding in upstream registration.",
		       "","","");
	    	break;
			}

    /* Make an entry in the master list. */
    master_entry_ptr = (DocsisT_QoS_Master_Entry *) op_prg_mem_alloc (sizeof (DocsisT_QoS_Master_Entry));
	
    master_entry_ptr->SID 				= qos_ptr->SID;
    master_entry_ptr->service_type 		= qos_ptr->req_service;
    master_entry_ptr->list_index 		= index;
    master_entry_ptr->cm_priority 		= qos_ptr->priority;
    master_entry_ptr->frag_capability 	= qos_ptr->frag_mode;
   
	/*	store the values of PHS profile names in the master list	*/
	master_entry_ptr->upstr_phs_profile_name 	= qos_ptr->upstr_phs_profile_name;
	master_entry_ptr->dwnstr_phs_profile_name 	= qos_ptr->dwnstr_phs_profile_name;
   
	/* Set a shaping procedure.	 */
    switch (qos_ptr->req_service)
		{
		case DocsisC_QoS_Srvc_Best_Effort:
	    	master_entry_ptr->shaping = docsis_lev_best_eff_shaper ();
	    	break;
		case DocsisC_QoS_Srvc_Real_Time_Polling:
	    	master_entry_ptr->shaping = docsis_lev_rt_shaper_init (qos_entry_ptr);
	    	break;
		case DocsisC_QoS_Srvc_Non_Real_Time_Polling:
	    	master_entry_ptr->shaping = docsis_lev_rt_shaper_init (qos_entry_ptr);
	    	break;
	   	case DocsisC_QoS_Srvc_Unslctd_Grant:
	    	master_entry_ptr->shaping = docsis_lev_usg_shaper_init (qos_entry_ptr, ch_id);
	    	break;
		default:
			break;
		}

	/* Insert the entry into the list.	*/
	op_prg_list_insert (upstrm_ch_sv_arr[ch_id].master_lptr, master_entry_ptr,OPC_LISTPOS_TAIL);
	
	/* master_list_dirty indicates to the lookup routine, itself based	*/
    /* on a binary search, to (re-)sort the list because it has become */
    /* disordered.														*/
    upstrm_ch_sv_arr[ch_id].master_list_dirty = OPC_TRUE;
	
    FOUT;
	}


static void 
docsis_cmts_compute_MAP_delay (int ch_id)
    {    
	 /* This function derives part of the time delay used in computing				*/
	 /* the starting slots of MAPs													*/
	 /*																				*/
	 /* If a MAP is sent now, the first bit of the return data based on that		*/
	 /* map will arrive back at the CMTS no earlier than now + MAP_delay.			*/
	 /* MAP_delay includes the following...											*/
	 /*																				*/
	 /* ------------------------------------------------------------------------	*/
	 /*     Variable              Source       Description							*/
	 /* ------------------------------------------------------------------------	*/
	 /* D1: Max_Tx_Delay        computed       The CMTS may be transmitting a 		*/
	 /*                         (see Notes)       previous (maximum size) frame		*/
	 /*																				*/
	 /* D2: interleave_delay    attribute        Interleave delay for this MAP		*/
	 /* 																			*/
	 /* D3: Map_Tx_Delay        computed for   Tx Delay for this MAP (see Notes)	*/
	 /*                         each MAP											*/
	 /*																				*/
	 /* D4: max_prop_delay      computed       Prop delay of MAP from CMTS to 		*/
	 /*                         from ranging      farthest CM station				*/
	 /*																				*/
	 /* D5: DOCSISC_CM_PROCESSING_TIME  HB     Time for CM station to process MAP	*/
	 /*																				*/
	 /* D6: max_prop_delay      computed       Prop delay of data back to CMTS		*/
	 /*                         from ranging      from farthest CM station			*/
	 /* ------------------------------------------------------------------------	*/
	 /* ------------------------------------------------------------------------	*/
	 /*																				*/
	 /* Notes: Max_Tx_Delay = 														*/
	 /*           8[bits/byte]*max_frame_size[bytes]/downstream_data_rate[bits/sec]	*/
	 /*																				*/
	 /*        The MAP_delay should be D1 + D2 + D3 + D4 + D5 + D6 + D7				*/
	 /*           However, D3, Map_Tx_Delay, varies depending on the size of the MAP*/
	 /*           so it is computed individually for each MAP and added to the delay*/
	 /*           as appropriate.													*/
	 /*																				*/
	 /*        D4 and D6 have the same value										*/
    FIN (docsis_cmts_compute_MAP_delay (ch_id));

	upstrm_ch_sv_arr[ch_id].map_delay = upstrm_ch_sv_arr[ch_id].max_MAP_tx_delay + max_prop_delay + DOCSISC_CM_PROCESSING_TIME + max_prop_delay;
	
    FOUT;
    }


static void 
docsis_cmts_schedule_next_map (int ch_id)
    {
    double 	next_map_time;
	Ici*	ici_ptr;
    
	/** This function schedules the generation and transmission of the next		**/
	/** MAP for the Upstream Channel identified by the passed argument.         **/
	/** The next MAP is sent with just enough time for the last CM station		**/
	/** to receive it, process it and transmit in the first slot of the MAP if	**/
	/** applicable. Schedule maintenance MAP periodically.						**/
    FIN (docsis_cmts_schedule_next_map (ch_id));
    
    /* map_end_time is the end of the current map and thus	*/ 
    /* the start of the next one.							*/	
	next_map_time = upstrm_ch_sv_arr[ch_id].map_end_time - upstrm_ch_sv_arr[ch_id].map_delay;
			
    ici_ptr = op_ici_create ("docsis_cmts");
	
	op_ici_attr_set (ici_ptr, "channel_id", ch_id);
	
	op_ici_install (ici_ptr);
	op_intrpt_schedule_self (next_map_time, SEND_MAP_CODE);
	op_ici_install (OPC_NIL);
	
	FOUT;
    }


static void
docsis_cmts_schedule_first_map (void)
	{
	int 				j;
	Ici*				ici_ptr;
	
	/** Schedules an interrupt for the first MAP for each channel. **/
	/** The start time for the first MAP for each upstream channel **/
	/** is a uniformly distributed random variable in the range ~  **/
	/** op_sim_time () to op_sim_time () + 0.5					   **/
	FIN (docsis_cmts_schedule_first_map ());

	for (j = 0; j < num_upstream_channels; j++)
		{
		/* Pick a random scheduling time for sending the first MAP for each channel */
		op_intrpt_schedule_call (op_sim_time () + op_dist_uniform (DOCSISC_FIRST_MAPS_INTERVAL), j, docsis_cmts_send_first_map, OPC_NIL);
		}
	
	if (sim_efficiency == OPC_FALSE)
		{
		/* Schedule an interrupt to send SYNC message.	*/
		op_intrpt_schedule_self (op_sim_time () + SYNC_interval, SEND_SYNC_CODE);  
	
		/* Schedule an interrupt to send UCD message for each upstream channel	*/
		for (j = 0; j < num_upstream_channels; j++)
			{
			ici_ptr = op_ici_create ("docsis_cmts");
			op_ici_attr_set (ici_ptr, "channel_id", j);
			op_ici_install (ici_ptr);
			op_intrpt_schedule_self (op_sim_time () + upstrm_ch_sv_arr[j].UCD_interval, SEND_UCD_CODE);
			op_ici_install (OPC_NIL);
			}
		}
	
	FOUT;
	}


static void
docsis_cmts_send_first_map (void* PRG_ARG_UNUSED (prt), int PRG_ARG_UNUSED (code))
	{
	int					pk_size;
	int					total_size;
	DocsisT_Map_IE*		ie_ptr;
	int					tmp_pk_size;
	char				msg0[128];
	int					ch_id;
	
	/** Send initial MAP for each upstream channel.					**/
	/** The first MAP contains only one IE of contention slots. 	**/
	/** It maps out a region starting with T_0. T_0 must be 		**/
	/** sufficiently distant in time from now to allow the farthest **/
	/** station to retrieve the MAP and send a request to arrive 	**/
	/** back here at the CMTS by T_0.								**/
	FIN (docsis_cmts_send_first_map (void));
	
	ch_id = op_intrpt_code ();
		
	/* Compute delay factor for calculating MAP transmission times.	*/
	docsis_cmts_compute_MAP_delay (ch_id);

	/* Base MAP size + one IE + one null IE */
	pk_size = DOCSISC_MSG_BASE_MAP_SIZE + DOCSISC_MSG_IE_SIZE + DOCSISC_MSG_IE_SIZE; 

	total_size = (pk_size + DOCSISC_MSG_MNG_HDR_SIZE) + DOCSISC_MSG_MAC_HDR_NO_EHDR_SIZE;

	/* Create first IE which contains only reservation slots.	*/

	/* Allocate memory for IE.	*/
	ie_ptr 				= (DocsisT_Map_IE*) op_prg_mem_alloc (sizeof(DocsisT_Map_IE));

	ie_ptr->iuc     	= DocsisC_IE_Type_Request;
	ie_ptr->sid         = DOCSISC_BROADCAST_SID;

	ie_ptr->offset 		= op_sim_time () + upstrm_ch_sv_arr[ch_id].map_delay + 8.0 * total_size / (upstrm_ch_sv_arr[ch_id].ucd_ptr)->cmts_tx_data_rate;
	ie_ptr->ie_length   = upstrm_ch_sv_arr[ch_id].map_constant_time;
	
	/* Calculate the end of time covered by this MAP.	*/
	upstrm_ch_sv_arr[ch_id].map_end_time 		= ie_ptr->offset + ie_ptr->ie_length;

	/* Insert the IE into the list.	*/
	op_prg_list_insert (upstrm_ch_sv_arr[ch_id].ie_lst_req_data, ie_ptr, OPC_LISTPOS_TAIL);
	
	/* Send the map packet	*/
	tmp_pk_size = docsis_cmts_send_init_map (tx_controller_phandle, cmts_address, upstrm_ch_sv_arr[ch_id].last_ack_time, upstrm_ch_sv_arr[ch_id].map_end_time,
		ie_ptr->offset, ch_id, upstrm_ch_sv_arr[ch_id].dnstrm_ch_id);
	
	
	/* Record statistics.	*/
	op_stat_write (upstrm_ch_stat_arr[ch_id].mgmt_packet_load_handle,     1.0);
	op_stat_write (upstrm_ch_stat_arr[ch_id].mgmt_packet_sec_load_handle, 1.0);
	op_stat_write (upstrm_ch_stat_arr[ch_id].mgmt_bit_load_handle,    (double) tmp_pk_size);
	op_stat_write (upstrm_ch_stat_arr[ch_id].mgmt_bit_sec_load_handle,(double) tmp_pk_size);

	/* Print a diagnostic message if tracing is on. 			*/
	if (op_prg_odb_ltrace_active ("docsis_map"))
		{
		sprintf(msg0, "Sending the first MAP message for Channel %d", ch_id);
		op_prg_odb_print_major (msg0, OPC_NIL);
		
		/* Print the MAP.	*/
		docsis_cmts_write_map (ch_id);
		}

	/* Schedule next MAP.		*/
	docsis_cmts_schedule_next_map (ch_id);
		
	FOUT;
	}


static int 
docsis_cmts_qos_ml_compare (const void* a_ptr1, const void* b_ptr1)
    {
	DocsisT_QoS_Master_Entry* 		a_ptr;
	DocsisT_QoS_Master_Entry* 		b_ptr;
	
	/** LT, EQ, GT operator for QOS structures.	**/
    FIN (docsis_cmts_qos_ml_compare (a_ptr, b_ptr));
	
	a_ptr = (DocsisT_QoS_Master_Entry*) a_ptr1;
	b_ptr = (DocsisT_QoS_Master_Entry*) b_ptr1;

    if (a_ptr->SID < b_ptr->SID)
		{
		FRET (1);
		}
    else if (a_ptr->SID > b_ptr->SID)
		{
		FRET (-1);
		}

    FRET(0);
    }


static DocsisT_QoS_Master_Entry* 
docsis_cmts_master_entry_from_sid (int in_SID, int ch_id)
    {
    int								list_size, done, low, high, middle, offset;
    DocsisT_QoS_Master_Entry*		done_ptr;
	char							msg0 [256], msg1 [256];
	
	/** Maps a SID to a master QOS entry structure.	**/
	/** This is a plain-vanilla binary search.		**/
    FIN (docsis_cmts_master_entry_from_sid (in_SID, ch_id));

    if (upstrm_ch_sv_arr[ch_id].master_list_dirty == OPC_TRUE)
		{
		/* The list is not sorted.	*/
		
		/* Sort the list.	*/
		op_prg_list_sort (upstrm_ch_sv_arr[ch_id].master_lptr, docsis_cmts_qos_ml_compare);
		upstrm_ch_sv_arr[ch_id].master_list_dirty = OPC_FALSE;
		}
    
	/* Get the list size.	*/
    list_size = op_prg_list_size (upstrm_ch_sv_arr[ch_id].master_lptr);
	
    if (list_size == 0)
		{
		FRET(OPC_NIL);
		}

	/* Initialize variables before starting the search.	*/
    high 		= list_size - 1;
    low 		= 0;
    done 		= 0;
    done_ptr 	= OPC_NIL;
    offset 		= 0;
	
    do
		{
		DocsisT_QoS_Master_Entry *qm_ptr;
	
		middle = low + (high - low) / 2 + offset;
		
		/* Check if we are still within bounds.	*/
		if (middle < list_size)
			qm_ptr = (DocsisT_QoS_Master_Entry *) op_prg_list_access (upstrm_ch_sv_arr[ch_id].master_lptr, middle);
		else
			FRET (OPC_NIL);
				
		if (qm_ptr->SID == in_SID)
			{
			++done;
			done_ptr = qm_ptr;
			}
		else
			{
			if (qm_ptr->SID < in_SID)
				low = middle;
			else
				high = middle;
			}
		
		if (high == low && offset)
			done++;
		else if (high == low && !offset)
			offset = 1;
		else if (high == low + 1)
			{
			high = low; /* do not use low = high */
			}
		} while (!done);

    /* If no entry found exit. */
    if (done_ptr == OPC_NIL)
		{
		if (op_prg_odb_ltrace_active ("docsis"))
			{
			strcpy (msg0, "Warning:");
			sprintf (msg1, "Cannot find an entry for Sid %d in the master list", in_SID);
			op_prg_odb_print_major (msg0, msg1, OPC_NIL);
			}
		}

    FRET (done_ptr);
    }


static void 
docsis_cmts_request_free (DocsisT_Request* rq_ptr)
    {
	/** Frees memory associated with a request structure.	**/
    FIN (docsis_cmts_request_free (rq_ptr));

    if (rq_ptr != OPC_NIL)
		{
		/* Free the memory.	*/
		op_prg_mem_free (rq_ptr);
		}

    FOUT;
    }


static void 
docsis_cmts_request_indication (int sid, int size, int type, int ch_id)
    {
    DocsisT_Request*				req_ptr;
	DocsisT_Request*				sto_ptr;
    DocsisT_QoS_Master_Entry*		qm_ptr;
    int 							priority, list_size, i;
	Boolean							done = OPC_FALSE;
	
    /** This routine is called each time the CMTS recieves 	**/
    /** a bandwidth request either from a standalone PDU or **/
    /** from one that is piggy-backed.						**/
	/** This is a dispatch routine called whenever a 		**/
	/** request is received by the CMTS.					**/
    FIN (docsis_cmts_request_indication (sid, size, type, ch_id));
		
	/* Allocate memory for the request.	*/
    req_ptr = (DocsisT_Request*) op_prg_mem_alloc (sizeof(DocsisT_Request));

    if (req_ptr == OPC_NIL)
		{
		/** Allocation of memory failed.	**/
		op_sim_end ("DOCSIS CMTS allocator failure", "", "", "");
		}
	
	/* Obtain a master entry based on the SID.	*/
	qm_ptr = docsis_cmts_master_entry_from_sid (sid, ch_id);

    req_ptr->req_size 			= size;
    req_ptr->req_SID 			= sid;
    req_ptr->req_type 			= type;
    
    req_ptr->req_arrive_time 	= op_sim_time ();

	
    /* Invoke the QOS manager, if a master entry has been found. */
    if (qm_ptr != OPC_NIL)
		{
		priority = qm_ptr->cm_priority;
		
		qm_ptr->shaping->request_ind((void*)qm_ptr->shaping);
		}
    else
		{
		priority = 0;
		}
	
	/* Make sure the request is not already in the request list (shouldn't happen) */
    list_size = op_prg_list_size (upstrm_ch_sv_arr[ch_id].request_list[priority]);
	
    for (i = 0; !done && i < list_size; i++)
		{
		sto_ptr = (DocsisT_Request*) op_prg_list_access (upstrm_ch_sv_arr[ch_id].request_list [priority], i);
		
		if (req_ptr->req_SID == sto_ptr->req_SID)
			{
			/* A request has been found.					*/
			/* Do not add the request to the request list.	*/
			done = OPC_TRUE;
			
			/* Free the request.	*/
	    	docsis_cmts_request_free (req_ptr);
			}
		}
	
    if (!done)
		{
		op_prg_list_insert (upstrm_ch_sv_arr[ch_id].request_list [priority], req_ptr, OPC_LISTPOS_TAIL);
		}

    FOUT;
    }

static Boolean
docsis_cmts_addr_in_qos_list (List* list_ptr, int address)
	{
	int							i, list_size;
	DocsisT_Cmts_QoS_Entry*		qos_entry_ptr;
	
	/** Determines whether the QoS list contains   	**/
	/** an entry for the given address.				**/
	FIN (docsis_cmts_addr_in_qos_list (list_ptr, address));
	
	/* Determine the list size.	*/
	list_size = op_prg_list_size (list_ptr);
	
	for (i = 0; i < list_size; i++)
		{
		qos_entry_ptr = (DocsisT_Cmts_QoS_Entry*) op_prg_list_access (list_ptr, i);
		
		if (qos_entry_ptr->qos_params->address == address)
			{
			FRET (OPC_TRUE);
			}
		}
		
	FRET (OPC_FALSE);
	}


static Boolean
docsis_cmts_addr_on_network (int address)
	{
	int 	ch_id;
	
	/** Determines whether the address belongs to the network.	**/
	FIN (docsis_cmts_addr_on_network (address));
	
	for (ch_id = 0; ch_id < num_upstream_channels; ch_id++)
		{
		if (docsis_cmts_addr_in_qos_list (upstrm_ch_sv_arr[ch_id].best_effort_lptr, address) == OPC_TRUE)
			{
			FRET (OPC_TRUE);
			}
	
		if (docsis_cmts_addr_in_qos_list (upstrm_ch_sv_arr[ch_id].nrt_polling_lptr, address) == OPC_TRUE)
			{
			FRET (OPC_TRUE);
			}
	
		if (docsis_cmts_addr_in_qos_list (upstrm_ch_sv_arr[ch_id].rt_polling_lptr, address) == OPC_TRUE)
			{
			FRET (OPC_TRUE);
			}

		if (docsis_cmts_addr_in_qos_list (upstrm_ch_sv_arr[ch_id].unslct_grant_lptr, address) == OPC_TRUE)
			{
			FRET (OPC_TRUE);
			}
		}
	
	FRET (OPC_FALSE)
		}

static void 
docsis_cmts_handle_pdu (Packet* pdu_ptr, int instrm_id)
	{
	Packet* 						payload_ptr;
	OpT_Packet_Size					pk_size;
	DocsisT_Mgmt_Msg_Header*		pdu_hdr_ptr;
	double							ete_delay;
	int 							ch_id;
	char*							tmp_phs_profile_name_ptr;

	/** Handle PDU. Send it up or on its way.	**/ 
	FIN (docsis_cmts_handle_pdu ());
		

	/* If packet is for this node, decapsulate it and send it up. 	*/
	op_pk_nfd_access (pdu_ptr, "PDU Header", &pdu_hdr_ptr);
	op_pk_fd_get (pdu_ptr, 1, &payload_ptr);
	pk_size = op_pk_total_size_get (payload_ptr);
	
	if ((pdu_hdr_ptr->da == cmts_address) || (pdu_hdr_ptr->da < DOCSISC_MULTICAST_SID) || (pdu_hdr_ptr->da == DOCSISC_BROADCAST_ADDR) )
		{
		if (op_prg_odb_ltrace_active ("docsis"))
			{
			op_prg_odb_print_minor ("Frame destination has been reached.", "Forwarding the frame to the higher layer", OPC_NIL);
			}
	
		op_stat_write (upstrm_ch_stat_arr[instrm_id].packet_thru_handle, 1.0);
		op_stat_write (upstrm_ch_stat_arr[instrm_id].packet_sec_thru_handle, 1.0);
		op_stat_write (upstrm_ch_stat_arr[instrm_id].bit_thru_handle, (double) pk_size);
		op_stat_write (upstrm_ch_stat_arr[instrm_id].bit_sec_thru_handle, (double) pk_size);
		ete_delay = (op_sim_time() - op_pk_stamp_time_get (pdu_ptr));
		op_stat_write (upstrm_ch_stat_arr[instrm_id].ete_handle, ete_delay);
		op_stat_write (global_ete_handle, ete_delay);

		op_pk_send (payload_ptr, SEND_TO_HI_LAYER_STRM);
		}
	else if (docsis_cmts_addr_on_network (pdu_hdr_ptr->da) == OPC_TRUE)
		{
		/** The frame destination is on this network.	**/
		/** Forward the frame to a lower layer.			**/
					
		if (op_prg_odb_ltrace_active ("docsis"))
			{
			op_prg_odb_print_minor ("Frame destination is on the bus", "Forwarding packet to lower layer", OPC_NIL);
			}
			
		/* Find the channel id corresponding to the SID */
		ch_id = docsis_cmts_ch_from_sid (pdu_hdr_ptr->da);
			
		/*	Search the master list with SID (dest address) as the key	*/
		/*	and retrieve the value of the downstream PHS profile name	*/
		/* In the current model implementation, SID equals to the 		*/
		/* destination address, and so there is no need to search based	*/
		/* on dest. address, but we can search using SID.				*/
		tmp_phs_profile_name_ptr = docsis_cmts_phs_profile_entry_from_sid (pdu_hdr_ptr->da, ch_id);

		/* Encapsulate, perform PHS and send the packet	*/				
		docsis_msg_send_data (payload_ptr, tx_controller_phandle, pdu_hdr_ptr->da, pdu_hdr_ptr->sa,
				tmp_phs_profile_name_ptr, DOCSISC_CH_ID_UNUSED, upstrm_ch_sv_arr[ch_id].dnstrm_ch_id);	
		}
	else
		{
		/** The frame destination is outside the network.	**/
		
		/** Forward the frame to a higher layer.	**/
		if (op_prg_odb_ltrace_active ("docsis"))
			{
			op_prg_odb_print_minor ("Frame destination is outside the bus.", "Forwarding the frame to the higher layer.", OPC_NIL);
			}
		
		/* Send it to the higher layer. 	*/
		op_pk_send (payload_ptr, SEND_TO_HI_LAYER_STRM);
		}

	op_pk_destroy (pdu_ptr);
	
	FOUT;
	}

static void 
docsis_cmts_clean_out_ie_list (List* ie_list, int ch_id)
    {
    int 				list_size;
    int 				i_list;
    DocsisT_Map_IE* 	ie_ptr;
	double				sim_time;
	int					slots;

	/** Remove all IEs with a slot time less than 		**/
	/** current time from an IE list.					**/
    FIN (docsis_cmts_clean_out_ie_list (ie_list, ch_id));

    list_size = op_prg_list_size (ie_list);
	
	sim_time = op_sim_time ();

    for (i_list = 0; i_list < list_size; i_list++)
		{
		ie_ptr = (DocsisT_Map_IE*) op_prg_list_access (ie_list, OPC_LISTPOS_HEAD);
		
      	if (ie_ptr->offset + ie_ptr->ie_length <= sim_time)
			{
			ie_ptr = (DocsisT_Map_IE*) op_prg_list_remove (ie_list, OPC_LISTPOS_HEAD);
			
			op_prg_mem_free (ie_ptr);
			}
		else if (ie_ptr->offset < sim_time)
			{
			ie_ptr = (DocsisT_Map_IE*) op_prg_list_access (ie_list, OPC_LISTPOS_HEAD);
			
			/** Calculate the number of slots in the passed time.	*/
			slots = docsis_lev_time_to_slots (sim_time - ie_ptr->offset, ch_id);
			
			ie_ptr->offset 		= ie_ptr->offset + slots * upstrm_ch_sv_arr[ch_id].slot_time;
			ie_ptr->ie_length 	= ie_ptr->ie_length - slots * upstrm_ch_sv_arr[ch_id].slot_time;
			FOUT;
			}
		else
			{
			/* The IE's are sorted by time. 			*/
			/* If we come here, it means that the rest 	*/
			/* the IE's in this list has slot_offset 	*/
			/* >= current time. We are done.			*/
			FOUT;
			}
		}   
    FOUT;
    }


static void 
docsis_cmts_ie_list_clean (int ch_id)
    {
	/** Delete entries which already expired  from MAP lists	**/
    FIN (docsis_cmts_clean_ie_list_all (ch_id));

    docsis_cmts_clean_out_ie_list (upstrm_ch_sv_arr[ch_id].ie_lst_req_data, ch_id);
    docsis_cmts_clean_out_ie_list (upstrm_ch_sv_arr[ch_id].ie_lst_maint, 	ch_id);
    docsis_cmts_clean_out_ie_list (upstrm_ch_sv_arr[ch_id].ie_lst_short, 	ch_id);
    docsis_cmts_clean_out_ie_list (upstrm_ch_sv_arr[ch_id].ie_lst_long, 	ch_id);
    docsis_cmts_clean_out_ie_list (upstrm_ch_sv_arr[ch_id].ie_lst_data_ack, ch_id);
    docsis_cmts_clean_out_ie_list (upstrm_ch_sv_arr[ch_id].ie_lst_pending, 	ch_id);

    FOUT;
    }


static int 
docsis_cmts_fragmentation_enabled (int sid, int ch_id)
    {
    DocsisT_QoS_Master_Entry*	qm_mgr;

	/** Indicate whether or not fragmentation is enabled for indicated SID **/    
	FIN (docsis_cmts_fragmentation_enabled (sid, ch_id));
    
    if ((upstrm_ch_sv_arr[ch_id].ucd_ptr)->cmts_frag_support == OPC_FALSE)
		{
		/** This node does not support fragmentation.	**/
		
		FRET (OPC_FALSE);
		}

    if ((qm_mgr = docsis_cmts_master_entry_from_sid (sid, ch_id)) != OPC_NIL)
		{
		if (qm_mgr->frag_capability != DocsisC_Frag_Flag_None)
			{
			FRET(OPC_TRUE);
			}
		else 
			{
			FRET(OPC_FALSE);
			}
		}

    FRET(OPC_TRUE);
    }


static int
docsis_lev_time_to_slots (double time, int ch_id)
    {
    int 			slots;

	/** Return integral number of slots in a given time period.	**/
    FIN (docsis_lev_time_to_slots (time, ch_id));
    
	slots = ceil (time * (upstrm_ch_sv_arr[ch_id].ucd_ptr)->cmts_rx_data_rate) / (8 * (upstrm_ch_sv_arr[ch_id].ucd_ptr)->minislot_size);

    FRET (slots);
    }


static double
docsis_lev_slots_to_time (int slots, int ch_id)
    {
    double 			delta_t;
    
    FIN (docsis_lev_slots_to_time (slots, ch_id));
    
    delta_t = (double)slots * 8.0 * (double)(upstrm_ch_sv_arr[ch_id].ucd_ptr)->minislot_size / (upstrm_ch_sv_arr[ch_id].ucd_ptr)->cmts_rx_data_rate;
	
    FRET (delta_t);
    }


static void
docsis_lev_ie_add (DocsisT_Lev_Data *ld_ptr, DocsisT_IE_Type type, int sid, int slots, List* list_ptr, int ch_id)
    {
    DocsisT_Map_IE*				ie_ptr;
    double 						request_time;
	static Pmohandle			lev_info_elemnt_pmh;
	static int					lev_info_elemnt_defined = OPC_FALSE;

    /** This routine adds a IE to the MAP.								**/
    /** Note: docsis_lev_req_fit() should always be called first for 	**/
	/** overall bounds! 												**/
    FIN (docsis_lev_ie_add (ld_ptr, type, sid, slots, list_ptr, ch_id));
	
	if ((slots == 0) && (type != DocsisC_IE_Type_Zero_Grant) && (type != DocsisC_IE_Type_Data_Ack))
		{
		FOUT;
		}

	if ((ld_ptr->num_ies + 1) > ld_ptr->max_ies)
		{
		FOUT;
		}
	
	/* Limit data grants to 255 as per specification */
	if ((slots > 255) && 
		((type == DocsisC_IE_Type_Long_Data_Grant) || (type == DocsisC_IE_Type_Short_Data_Grant)))
		slots = 255;

	/* Compute request time */
	if (slots == 0)
		{
		request_time = 0;
		}
	else
		{
		request_time = docsis_lev_slots_to_time (slots, ch_id);
		}
	
	/* Use pooled memory to allocate memory for DS. 	*/
	if (lev_info_elemnt_defined == OPC_FALSE)
		{
		/* Define pool memory.	*/
		lev_info_elemnt_pmh = op_prg_pmo_define ("Docsis LEV Info Elements", sizeof (DocsisT_Map_IE), 100);

		/* Prevent redundant definition. */
		lev_info_elemnt_defined = OPC_TRUE;
		}
	
	/* Allocate memory for IE structure */
	ie_ptr = (DocsisT_Map_IE*) op_prg_pmo_alloc (lev_info_elemnt_pmh);

	/* Initialize IE.	*/
    ie_ptr->iuc 		= type;
    ie_ptr->sid 		= sid;
    ie_ptr->offset 		= ld_ptr->map_time;
    ie_ptr->ie_length 	= request_time;

	/* Insert IE into the list of IE.	*/
    op_prg_list_insert (list_ptr, ie_ptr, OPC_LISTPOS_TAIL);

	/* Update LEV data.	*/
    ++ld_ptr->num_ies;
    ld_ptr->num_slots 	+= slots;
    ld_ptr->map_time 	+= request_time;
    ld_ptr->total_time 	+= request_time;

    if (type == DocsisC_IE_Type_Long_Data_Grant || type == DocsisC_IE_Type_Short_Data_Grant)
		{
		/* Update grant time.	*/
		ld_ptr->grant_time_in_map += request_time;
		}
	
    FOUT;
    }



static void
docsis_lev_ie_request_prim (DocsisT_Lev_Data *ld_ptr, int sid, int slots, int ch_id)
    {

	/** Create a request IE and add it to the lev data.	**/
	FIN (docsis_lev_ie_request_prim (ld_ptr, sid, slots, ch_id));

	/* Add the IE data structure proper, and then update the data	*/
	/* counters to reflect the state of the MAP under construction.	*/
    docsis_lev_ie_add (ld_ptr, DocsisC_IE_Type_Request, sid, slots, upstrm_ch_sv_arr[ch_id].ie_lst_req_data, ch_id);

    ld_ptr->num_request_ies++;   
    ld_ptr->contention_time_in_map += slots * upstrm_ch_sv_arr[ch_id].slot_time;

    FOUT;
    }


static Boolean
docsis_lev_valid (DocsisT_Lev_Data *ld_ptr)
    {
	
    /** This routine checks a number of policy limits on the present	**/
	/** MAP and return OPC_TRUE if the indicated MAP is still valid.	**/
    FIN (docsis_lev_valid (ld_ptr));

	/* Check for cases when the map would not be valid.	*/

	/* Check whether the number of IE is lower than the max number of IE.	*/
    if (ld_ptr->num_ies > ld_ptr->max_ies)
		FRET(OPC_FALSE);

	/* Check whether the number of slots is lower than the max number of slots.	*/
    if (ld_ptr->num_slots > ld_ptr->max_slots)
		FRET(OPC_FALSE);

	/* Check whether the grand time is lower than the max grand time.	*/
    if (ld_ptr->grant_time_in_map > ld_ptr->max_time)
		FRET(OPC_FALSE);

    FRET(OPC_TRUE);
    }



static Boolean
docsis_lev_complete (DocsisT_Lev_Data *ld_ptr, int bes_svc, int cont_slots)
    {
	/** Checks whether the present LEV data indicates	**/
	/** the map is complete.							**/
    FIN (docsis_lev_complete (ld_ptr, bes_svc));

    if (!docsis_lev_valid (ld_ptr))
		FRET(OPC_TRUE);
    
    if (ld_ptr->num_ies == ld_ptr->max_ies)
		FRET(OPC_TRUE);
    
    if (ld_ptr->num_slots == ld_ptr->max_slots)
		FRET(OPC_TRUE);
	
    if (bes_svc == OPC_TRUE && ld_ptr->num_requests < 1)
		FRET(OPC_TRUE);
   
    FRET(OPC_FALSE);
    }


static void 
docsis_lev_sys_click (DocsisT_Map_Sys_Ovrhd* so_ptr, int ch_id)
    {
    double dt;
    
	/** Add the appropriate amount of overhead for initial maintenance 	**/
	/** and adjust the initial region timer.							**/
    FIN (docsis_lev_sys_click (so_ptr, ch_id));

	/* Calculate the time since the last click.	*/
    dt = (so_ptr->first_time) ? 0.0 : op_sim_time() - so_ptr->last_click;

	/* Increase the number of slots needed for station maintenance.	*/
    so_ptr->coverage += dt / so_ptr->stn_period * (double) upstrm_ch_sv_arr[ch_id].num_stations;
	
	/* Adjust the timer.	*/
    so_ptr->init_region_timer -= dt;

	/* Store last click time.	*/
    so_ptr->last_click = op_sim_time();
	
    if (so_ptr->first_time)
		so_ptr->first_time = OPC_FALSE;

    FOUT;
    }


static int 
docsis_lev_sys_init_region (DocsisT_Map_Sys_Ovrhd *so_ptr)
    {
	/** If the maintenance timer expired, request N slots for system 		**/
    /** initialization maintenance in the present MAP under construction.	**/
	/** Otherwise return 0.													**/
    FIN (docsis_lev_sys_init_region (so_ptr));

    if (so_ptr->init_region_timer <= 0.0)
		{
		so_ptr->init_region_timer += DOCSISC_STN_MTN_MAP_PERIOD;
		
		FRET (so_ptr->init_region);
		}
	
    FRET (0);
    }


static int 
docsis_lev_sys_maint_count (DocsisT_Map_Sys_Ovrhd *so_ptr)
    {
	int 		slots;
	
	/** Return the number of slots needed for ongoing station maintenance 	**/
	/** Station maintenance slots are granted in each map whenever the 		**/
	/** count (coverage field) is greater or equal to 0.					**/
    FIN (docsis_lev_sys_maint_count (so_ptr));

   if (so_ptr->coverage > 1.0)
	   {
	   slots = (int)so_ptr->coverage;
	   
	   so_ptr->coverage -= (double)slots;

	   FRET (slots);
	   }
	
    FRET(0);
    }



static void 
docsis_lev_sys_grant (DocsisT_Lev_Data* ld_ptr, int ch_id)
    {
    int 	stn_count, ir_count;
	char 	msg0 [256];
	char	msg1 [256];

    /** Decide how many slots to allocate to each of the 	**/
    /** two types of system maintenance areas 				**/
    FIN (docsis_lev_sys_grant (ld_ptr, ch_id));

	/* Adjust the timer and calculate the covered area.	*/
    docsis_lev_sys_click (upstrm_ch_sv_arr[ch_id].sys_ovrhd_ptr, ch_id);	  
	
	/* Calculate the number of slots needed for station maintenance.	*/
    stn_count = docsis_lev_sys_maint_count (upstrm_ch_sv_arr[ch_id].sys_ovrhd_ptr);
	
	/* Calculate the number of slots needed for system maintenance.	*/
    ir_count = docsis_lev_sys_init_region (upstrm_ch_sv_arr[ch_id].sys_ovrhd_ptr);

    if (stn_count > 0)
		{
		/** Add station maintenance slots.	*/
		docsis_lev_ie_add (ld_ptr, DocsisC_IE_Type_Request, DOCSISC_SID_UNUSED, stn_count, upstrm_ch_sv_arr[ch_id].ie_lst_maint, ch_id);
		
		if (op_prg_odb_ltrace_active ("docsis_map"))
			{
			sprintf (msg0, "Adding %d slots for station maintenence.", stn_count);
			
			op_prg_odb_print_minor (msg0, OPC_NIL);
			}
		}
    if (ir_count > 0)
		{
		/** Add initial maintenance slots.	**/
		docsis_lev_ie_add (ld_ptr, DocsisC_IE_Type_Request, DOCSISC_BROADCAST_SID, stn_count, upstrm_ch_sv_arr[ch_id].ie_lst_maint, ch_id);
		
		if (op_prg_odb_ltrace_active ("docsis_map"))
			{
			sprintf (msg1, "Adding %d slots for initial maintenence.", stn_count);
			
			op_prg_odb_print_minor (msg1, OPC_NIL);
			}
		}

	/* Set the number of system slots.	*/
    ld_ptr->num_sys_slots += ir_count + stn_count;

    FOUT;
    }


static void
docsis_lev_invalid_cause (DocsisT_Lev_Data *ld_ptr, char* cause)
	{

	/** This is a companion routine to docsis_lev_valid(). 	**/ 
	/** It returns a char* that contains the reason why 	**/
	/** the present MAP is invalid.							**/	
    FIN (docsis_lev_invalid_cause (ld_ptr, cause));
 
    if (ld_ptr->num_ies > ld_ptr->max_ies)
		{
		strcpy (cause, "IE Limit Exceeded" );
		FOUT;
		}
	 
    if (ld_ptr->num_slots > ld_ptr->max_slots)
		{
		strcpy (cause, "Slot Limit Exceeded");
		FOUT;
		}
	
    if (ld_ptr->grant_time_in_map > ld_ptr->max_time)
		{
		strcpy (cause, "Grant Time Exceeded");
		FOUT;
		}
	
   	strcpy (cause, "Valid MAP [successful]");
	
    FOUT;
    }


static void
docsis_lev_complete_cause (DocsisT_Lev_Data *ld_ptr, int bes_svc, char* cause)
    {

	/** Returns a textual reason as to why the MAP is invalid.	**/
    FIN (docsis_lev_complete_cause (ld_ptr, bes_svc, cause));

    if (!docsis_lev_valid (ld_ptr))
		{
		docsis_lev_invalid_cause (ld_ptr, cause);
		FOUT;
		}
    
    if (ld_ptr->num_ies == ld_ptr->max_ies)
		{
		strcpy (cause,"IE Limit Reached" );
		FOUT;
		}
	
    if (ld_ptr->num_slots == ld_ptr->max_slots)
		{
		strcpy (cause,"Slot Limit Reached" );
		FOUT;
		}
	
    if (bes_svc == OPC_TRUE && ld_ptr->num_requests < 1)
		{
		strcpy (cause,"No more requests" );
		FOUT;
		}
	
	strcpy (cause,"Incomplete MAP [successful]" );
	
    FOUT;
    }


static int 
docsis_cmts_service_list_sort (const void* a1, const void* b1)
    {
	DocsisT_QoS_Usg_Service 	*a;
	DocsisT_QoS_Usg_Service 	*b;
	
	/** Sort a service list. The criterium is priority.	**/
    FIN (docsis_cmts_service_list_sort (a, b));
	
	/* Initialize the parmeters. */
	a = (DocsisT_QoS_Usg_Service*) a1;
	b = (DocsisT_QoS_Usg_Service*) b1;

    if (a->priority < b->priority)
		{
		FRET(1);
		}
    else if (a->priority > b->priority)
		{
		FRET(-1);
		}
    else
		{
		FRET(0);
		}
    }


static int
docsis_lev_slots_available (DocsisT_Lev_Data *ld_ptr, int ch_id)
    {
    double 			delta_t;
    int 			slots_available;

	/** Returns remaining grant slots available in the present MAP	**/
    FIN (docsis_lev_slots_available (ld_ptr, ch_id));

	/* Get the time available in the present MAP.	*/
    delta_t = ld_ptr->max_time - (upstrm_ch_sv_arr[ch_id].slot_time * ld_ptr->num_slots);
	
    if (delta_t < DOCSISC_TIME_AVAIL_OFFSET)
		{
		delta_t = 0.0;
		}
    
	/* Get the ramaining number of slots.	*/
    slots_available = docsis_lev_time_to_slots (delta_t, ch_id);

    FRET (slots_available);
    }


static void
docsis_lev_ack_update (DocsisT_Lev_Data *ld_ptr, double arrive_time)
    {
	/** Update ACK time.													**/
	/** Because the requests are chosen in priority order (not temporal),	**/
	/** the last_ack field is not guaranteed to be increasing throughout	**/
    /** all of the requests.  Therefore this routine takes the maximum		**/
	/** of the set instead of merely the last element.						**/
    FIN (docsis_lev_ack_update (ld_ptr, arrive_time));
    
    if (ld_ptr->first_time)
		{
		ld_ptr->last_ack 	= arrive_time;
		ld_ptr->first_time 	= 0;
		}
    else
		{
		if (ld_ptr->last_ack < arrive_time)
			{
			ld_ptr->last_ack = arrive_time;
			}
		}

    FOUT;
    }
    

static void
docsis_lev_ie_grant_prim (DocsisT_Lev_Data *ld_ptr, int sid, int size, double arrive_time, int ch_id)
    {
    DocsisT_QoS_Master_Entry*					qm_ptr;

	/** This routine decided on the type for grant based on the 	**/
	/** overall request length.  It updates the last_ack time.  If	**/
	/** the station is also QOS enabled (as all of the simulation 	**/
	/** stations presently are), it also calls the grant (or reset) **/
	/** method of the associated QOS object.						**/
	FIN (docsis_lev_ie_grant_prim(ld_ptr, sid, size, arrive_time, ch_id));
	
    if (size * (upstrm_ch_sv_arr[ch_id].ucd_ptr)->minislot_size <= (upstrm_ch_sv_arr[ch_id].ucd_ptr)->short_grant_limit)
		{
		/* Add the request to the IE for short data.	*/
		docsis_lev_ie_add (ld_ptr, DocsisC_IE_Type_Short_Data_Grant,sid, size, upstrm_ch_sv_arr[ch_id].ie_lst_short, ch_id);
		}
    else
		{
		/* Add the request to the IE for long data.	*/
		docsis_lev_ie_add (ld_ptr, DocsisC_IE_Type_Long_Data_Grant, sid, size, upstrm_ch_sv_arr[ch_id].ie_lst_long, ch_id);
		}

	/* Increment the number of IEs.	*/
    ld_ptr->num_grant_ies++;

    if (arrive_time >= 0.0)
		{
		/* Update the ACK time.	*/
		docsis_lev_ack_update (ld_ptr, arrive_time);
		}

    if ((qm_ptr = docsis_cmts_master_entry_from_sid (sid, ch_id)))
		{
		qm_ptr->shaping->reset_req ((void*)qm_ptr->shaping);
		
		if ((qm_ptr->service_type == DocsisC_QoS_Srvc_Real_Time_Polling) || 
			(qm_ptr->service_type == DocsisC_QoS_Srvc_Non_Real_Time_Polling))
			{
			/* If this SID uses RTP or nRTP, the system has not issued a request grant	*/
			/* to it,because there was a pending request. Since this request has just 	*/
			/* been granted, we can issue the request grant. 							*/

			/* Add a request grant if needed.		*/
			if (qm_ptr->shaping->click_req((void*)qm_ptr->shaping))
				{
				
				/* Request should be added. Add it to the RTP requests.	*/
				docsis_lev_ie_request_prim (ld_ptr, qm_ptr->SID, upstrm_ch_sv_arr[ch_id].request_slots, ch_id);
				}
			}
		}
    
    FOUT;
    }


static void
docsis_lev_UG_grant (DocsisT_Lev_Data *ld_ptr, int ch_id)
    {
    DocsisT_QoS_Master_Entry* 		qm_ptr;
    DocsisT_Cmts_QoS_Entry* 		qe_ptr;
    int 							done, list_size, i;
    List* 							service_list;
	int								prio;
	DocsisT_QoS_Usg_Service*		us_ptr;
	DocsisT_QoS_Usg_Service*		s_ptr;

	/** Dispatch routine to perform unsolicited grant service scheduling.	**/
    FIN (docsis_lev_UG_grant (ld_ptr, ch_id));

     /* The concept is to see which USG stations need to be granted.		*/
     /* Then, if those do not all fit, grant the stations that have been	*/
     /* waiting longest (from preceding MAPs) first.						*/

    list_size = op_prg_list_size (upstrm_ch_sv_arr[ch_id].master_lptr);
		
    service_list = op_prg_list_create ();

    for (i = 0; i < list_size && !docsis_lev_complete (ld_ptr, OPC_FALSE, upstrm_ch_sv_arr[ch_id].num_contention_slots); i++)
		{
		/* Get an entry from the master list.	*/
		qm_ptr = (DocsisT_QoS_Master_Entry*) op_prg_list_access (upstrm_ch_sv_arr[ch_id].master_lptr, i);
		
		if (qm_ptr->service_type == DocsisC_QoS_Srvc_Unslctd_Grant)
			{
			/** This entry was created for unsolicited grant service.	**/
			
			/* Get the corresponding entry in the unsolicited grant request list.	*/
			qe_ptr = (DocsisT_Cmts_QoS_Entry*) op_prg_list_access (upstrm_ch_sv_arr[ch_id].unslct_grant_lptr, qm_ptr->list_index);
						
			if ((prio = qm_ptr->shaping->click_req ((void*)qm_ptr->shaping)))
				{
				/* Allocate memory for the service record.	*/ 
				us_ptr = (DocsisT_QoS_Usg_Service*) op_prg_mem_alloc (sizeof (DocsisT_QoS_Usg_Service));
				
				us_ptr->priority 	= prio;
				us_ptr->sid 		= qm_ptr->SID;
				us_ptr->size 		= qe_ptr->us_grant_slots;

				/* Insert the entry into the service record list.	*/
				op_prg_list_insert (service_list, us_ptr, OPC_LISTPOS_TAIL);
				}
			}
		}

	/* Sort the list.	*/
    op_prg_list_sort (service_list, docsis_cmts_service_list_sort);

	/* Get the number of requests in the service list.	*/
	list_size = op_prg_list_size (service_list);

	for (done = i = 0; !done && i < list_size && !docsis_lev_complete (ld_ptr, OPC_FALSE, upstrm_ch_sv_arr[ch_id].num_contention_slots); i++)
		{

		/* Remove an entry from the list.	*/
		s_ptr = (DocsisT_QoS_Usg_Service*) op_prg_list_remove (service_list, OPC_LISTPOS_HEAD);
		
		/* Find whether there are available slots in the MAP.	*/
		if (docsis_lev_slots_available (ld_ptr, ch_id) >= s_ptr->size)
			{
			/** There are still some available slots.	**/
						
			/* Add slots to the map. ACK time is set to INVALID_TIME, 	*/
			/* because last ack is not affected by USG 					*/
			docsis_lev_ie_grant_prim (ld_ptr, s_ptr->sid, s_ptr->size, INVALID_TIME, ch_id);
			}
		else 
			{
			/** The MAP has no more available slots. Return.	**/ 
			/* Write a log message informing the user that a grant cannot be issued.	*/
			docsis_log_usg_no_slots (s_ptr->sid, s_ptr->size, docsis_lev_slots_available (ld_ptr,ch_id));
			
			done = 1;
			}
		
		/* Free the service record.	*/
		op_prg_mem_free (s_ptr);
		}

	/** Remove all un-served requests from the service list.	**/
	
	/* get the size of the service list.	*/
    list_size = op_prg_list_size (service_list);

	for (i = 0; i < list_size; i++)
		{
		op_prg_mem_free (op_prg_list_remove (service_list, OPC_LISTPOS_HEAD));
		}
	
	/* Free the lists.	*/
    op_prg_list_free (service_list);
	op_prg_mem_free (service_list);
    
    FOUT;
    }


static void
docsis_lev_RTP_grant (DocsisT_Lev_Data *ld_ptr, int ch_id)
    {
    int 							list_size, i;
    DocsisT_QoS_Master_Entry*		qm_ptr;
	
    /* The model assumes that all RTP request slots will fit.  Therefore we 	*/
    /* don't take the same precautions as with USG.  Find all stations that	*/
    /* need to be polled and add unicast poll requests to the present MAP.		*/
    FIN (docsis_lev_RTP_grant (ld_ptr, ch_id));

	/* Get the master list size.	*/
    list_size = op_prg_list_size (upstrm_ch_sv_arr[ch_id].master_lptr);

	/* Search through the list to find RTP requests.	*/
    for(i = 0; i < list_size && !docsis_lev_complete (ld_ptr, OPC_FALSE, upstrm_ch_sv_arr[ch_id].num_contention_slots); i++)
		{
		/* Get an entry from the master list.	*/
		qm_ptr = (DocsisT_QoS_Master_Entry*) op_prg_list_access (upstrm_ch_sv_arr[ch_id].master_lptr, i);
		
		if ((qm_ptr->service_type == DocsisC_QoS_Srvc_Real_Time_Polling) || 
			(qm_ptr->service_type == DocsisC_QoS_Srvc_Non_Real_Time_Polling))
			{
			/* This entry was created for RTP service.				*/
			/* It may have been a case that a request was not 		*/
			/* added to the map because there was a pending 		*/
			/* data request. Since this request has been granted,	*/
			/* Call the RTP process to find out whether a request	*/
			/* slot should be added to the MAP now.					*/
			if (qm_ptr->shaping->click_req((void*)qm_ptr->shaping))
				{
				/* Add a request to the MAP.	*/
				docsis_lev_ie_request_prim (ld_ptr, qm_ptr->SID, upstrm_ch_sv_arr[ch_id].request_slots, ch_id);
				}
			}
	    }
    
    FOUT;
    }


static Boolean
docsis_lev_bes_progress (DocsisT_Lev_Data *ld_ptr)
    {
    int 				i, least_recent_index;
	int					first_time, least_recent_sid;
    double 				least_recent;
    DocsisT_Request*	rq_ptr;

	/** Progresses through a multiple priority queue system	in 	**/
	/** temporal order to find the eventual MAP horizon.		**/
	/** It simply chooses the least recent of the requests on	**/
    /** the N priority request lists and updates a water mark 	**/
    /** to show that that particular entry can be included in 	**/
    /** this round of  scheduling. 								**/ 
	/** This routine basically creates a horizon. Before that 	**/
	/** horizon, all requests can be processed in the present 	**/
	/** MAP.  After that horizon, they all must wait until 		**/
	/** subsequent MAPs. This means that the scheduler cannot 	**/
	/** give strict preference to high priority requests in		**/
	/** in perpetuity but rather only those within the local 	**/
	/** time horizon. 											**/
    FIN (docsis_lev_bes_progress (ld_ptr));

	/* Initialize variables.	*/
    first_time 			= 1;
    least_recent_sid 	= -1;
	
    for (least_recent_index = -1, i = 0; i < ld_ptr->max_index; i++)
		{
		if (ld_ptr->list_size[i] > ld_ptr->horizon_length[i])
			{
			rq_ptr = (DocsisT_Request*) op_prg_list_access (ld_ptr->list_ptr[i], 
				ld_ptr->horizon_length[i]);

			if (first_time)
				{
				least_recent 		= rq_ptr->req_arrive_time;
				least_recent_index 	= i;
				least_recent_sid 	= rq_ptr->req_SID;
				first_time 			= 0;
				}
			else
				{
				if (rq_ptr->req_arrive_time < least_recent)
					{
					least_recent 		= rq_ptr->req_arrive_time;
					least_recent_index 	= i;
					least_recent_sid 	= rq_ptr->req_SID;
					}
				}
			}
		}

    if (least_recent_index == -1)
		FRET (OPC_FALSE);
	    
    ld_ptr->horizon_length [least_recent_index]++;
    
    FRET (OPC_TRUE);
    }


static void
docsis_lev_bes_begin (DocsisT_Lev_Data* ld_ptr)
    {
    int 			i;

	/** Indicates to the Limited EVent horizon scheduler that a new 	**/
	/** slot has begun.													**/
    /** This routine prepares the present MAP for the best effort		**/
    /** service routines.  It also processes the present request lists	**/
    /** and updates them as follows:									**/ 
    /** -  If there are no requests, update the ack time to the present **/
	/**    time.														**/
    /** -  Else, move through the list until the end or the maximum  	**/
    /**    number of requests are processed and set the ack time to the **/
    /**    most recent request (or the present time if there are less 	**/
    /**    than the maximum number of requests outstanding).			**/
    FIN (docsis_lev_bes_begin (ld_ptr));

    ld_ptr->last_index = 0;

    if (ld_ptr->num_requests == 0)
		{
		/** There are no reuests.	**/
		
		/* Add ACKs to the MAP.	*/
		docsis_lev_ack_update (ld_ptr, op_sim_time());
		}
    else 
		{
		i = ld_ptr->max_ies - ld_ptr->num_ies;
		
		do
			{
			--i;
			} while (docsis_lev_bes_progress (ld_ptr) && i > 0);

		}
    
    FOUT;
    }


static DocsisT_Request*
docsis_lev_bes_choose (DocsisT_Lev_Data *ld_ptr)
    {
    DocsisT_Request*		rq_ptr;
    int 					i;

	/** Choose the next request in priority order (instead of temporal	**/
	/** order). This function is  a companion to the progression 		**/
	/** routine defined previously in this file.  The idea is where the	**/
	/** previous routine progressed through the requests in temporal	**/
	/** order, docsis_lev_bes_choose() progresses based on strict 		**/
	/** priority within the time horizon already set.					**/
    FIN (docsis_lev_bes_choose (ld_ptr));

	/* Initialize request.	*/
    rq_ptr = OPC_NIL;
	
    for (i = 0; i < ld_ptr->max_index; i++)
		{
		if (ld_ptr->list_index[i] < ld_ptr->horizon_length[i])
			{
			rq_ptr = (DocsisT_Request*) op_prg_list_access (ld_ptr->list_ptr[i], ld_ptr->list_index[i]);
			
			ld_ptr->last_index = i;
			
			FRET (rq_ptr);
			}
		}
    FRET (rq_ptr);
    }


static int
docsis_lev_slots_to_bytes (int slots, int ch_id)
    {
    int					 bytes;

	/** Returns number of bytes in indicated number of slots.	**/
    FIN (docsis_lev_slots_to_bytes (slots, ch_id));
    
    bytes = slots * (upstrm_ch_sv_arr[ch_id].ucd_ptr)->minislot_size;
    
    FRET (bytes);
    }


static void
docsis_lev_req_delete (DocsisT_Lev_Data *ld_ptr, DocsisT_Request *rq_ptr)
    {

	/** This routine deletes a request from the appropriate request	**/
	/** queue.  The idea is that this request has now been entirely	**/
	/** serviced and can be safely removed.							**/
    FIN (docsis_lev_req_delete (ld_ptr, rq_ptr));

	/* Remove request from the queue.	*/
    op_prg_list_remove (ld_ptr->list_ptr[ld_ptr->last_index], ld_ptr->list_index[ld_ptr->last_index]);

	/* Free the memory allocate for the request.	*/
    docsis_cmts_request_free (rq_ptr);

    /* Because of the way the horizon works, the end must be decremented*/
    /* when the entry is removed.  Of course, if entries were removed	*/
    /* beyond the horizon in the future, then the list_size variables 	*/
    /* would not have to be modified.  However, this code presently		*/
    /* ignores completely the requests beyond the horizon.				*/
	
	ld_ptr->horizon_length [ld_ptr->last_index]--;
    
    ld_ptr->list_size [ld_ptr->last_index]--;
    
    ld_ptr->num_requests--;
	
    FOUT;
    }


static Boolean
docsis_lev_req_fit (DocsisT_Lev_Data *ld_ptr, DocsisT_Request *rq_ptr, int ch_id)
    {
    double req_time;

	/** Determine whether the request fits within the present MAP.	**/
    /** This routine returns OPC_TRUE if the request will fit into	**/
    /** the present MAP time.  This routines checks various 		**/
    /** to variables ensure the resulting MAP would remain valid.	**/
    FIN (docsis_lev_req_fit (ld_ptr, rq_ptr, ch_id));

	/* Convert the number of slots to the time.	*/
    req_time = docsis_lev_slots_to_time (rq_ptr->req_size, ch_id);

    if (ld_ptr->num_ies + 1 > ld_ptr->max_ies)
		FRET(OPC_FALSE);
	
    if (ld_ptr->grant_time_in_map + req_time > ld_ptr->max_time)
		FRET(OPC_FALSE);
	
	if (ld_ptr->num_slots + rq_ptr->req_size > ld_ptr->max_slots)
		FRET(OPC_FALSE);

    if (upstrm_ch_sv_arr[ch_id].map_constant_time_used)
		{
		if (ld_ptr->total_time + req_time > ld_ptr->max_total_time)
			FRET(OPC_FALSE);
		}

    FRET(OPC_TRUE);
    }


static void
docsis_lev_req_keep (DocsisT_Lev_Data *ld_ptr)
    {
	/** Keep a request in the request queue (because of a PEND)		**/
    /** Because the request is being kept in this case, the horizon	**/
	/** does not have to be moved. However, the last_index must be	**/
	/** incremented to indicate that this request has already been	**/
	/** processed during this MAP time.								**/
    FIN (docsis_lev_req_keep (ld_ptr));

    ld_ptr->list_index [ld_ptr->last_index]++;
    
    ld_ptr->num_requests--;
    
    FOUT;
    }


static void
docsis_lev_ie_grant (DocsisT_Lev_Data *ld_ptr, DocsisT_Request *rq_ptr, int ch_id)
    {
	
	/** Issue a grant IE.													**/
	/** The purpose of this routine is to map from the docsis_lev_ie_grant()**/
	/** level of API to the primitive level that contains members of 		**/
	/** the request structure split out from the encapsulating structure.	**/
    FIN (docsis_lev_ie_grant(ld_ptr, rq_ptr, ch_id));

	/* Add the grant to the LEV data.	*/
	docsis_lev_ie_grant_prim (ld_ptr, rq_ptr->req_SID, rq_ptr->req_size, rq_ptr->req_arrive_time, ch_id);

    FOUT;
    }


static void
docsis_lev_ie_pending (DocsisT_Lev_Data *ld_ptr, DocsisT_Request *rq_ptr, int ch_id)
    {

	/** This routine issues a pending grant.  This means that 	**/
	/** the request has been received but there is not enough 	**/
	/** time in the present MAP to service the request.			**/
    FIN (docsis_lev_ie_pending (ld_ptr, rq_ptr, ch_id));

	/* Add the request to the map.	*/
    docsis_lev_ie_add (ld_ptr, DocsisC_IE_Type_Zero_Grant, rq_ptr->req_SID, 0, upstrm_ch_sv_arr[ch_id].ie_lst_pending, ch_id);

	/* Increment the number of requests.	*/
    ld_ptr->num_pending_ies++;
	
	/* Update the ACK time.	*/
    docsis_lev_ack_update (ld_ptr, rq_ptr->req_arrive_time);
    
    FOUT;
    }


static void
docsis_lev_ie_ack (DocsisT_Lev_Data* ld_ptr, DocsisT_Request* rq_ptr, int ch_id)
    {

	/** Adds an acknowledgement IE to the present MAP.	**/ 
    FIN (docsis_lev_ie_ack (ld_ptr, rq_ptr, ch_id));

	/* Add ACK to the map.	*/
    docsis_lev_ie_add (ld_ptr, DocsisC_IE_Type_Data_Ack, rq_ptr->req_SID, 0, upstrm_ch_sv_arr[ch_id].ie_lst_data_ack, ch_id);

	/* Update the number of ACK.	*/
    ld_ptr->num_data_ack_ies++;

	/* Update the ACK time.	*/
    docsis_lev_ack_update (ld_ptr, rq_ptr->req_arrive_time);
    
    FOUT;
    }


static void
docsis_lev_best_effort_grant (DocsisT_Lev_Data *ld_ptr, int ch_id)
    {
    DocsisT_Request		*request_ptr;
    int 				slots_left;


	/** Dispatch routine to perform Best Effort service scheduling.			**/
    /** This routine performs the best effort grant. At this point, all		**/
	/** of the system and QOS routines have been called. The remainder of 	**/
	/** the bandwidth may be allocated to the best effort stations.			**/
    FIN (docsis_lev_best_effort_grant (ld_ptr, ch_id));

     /* Setup the best effort grant.  While the MAP is not complete,		*/
     /* choose the next request in priority order.							*/
     /* If it is an ACK, then acknowledge it.								*/
     /* If it is a bandwidth request, check if it fits.						*/
     /* If it fits, grant it												*/
     /* If it doesn't fit, see if there is room to fragment (and its enabled)*/
     /* If OK, fragment														*/
     /* If not OK, pend the request until the next MAP.						*/
    for (docsis_lev_bes_begin (ld_ptr); !docsis_lev_complete (ld_ptr, OPC_TRUE, upstrm_ch_sv_arr[ch_id].num_contention_slots); )
		{
		request_ptr = docsis_lev_bes_choose (ld_ptr);
		
		docsis_lev_ack_update (ld_ptr, request_ptr->req_arrive_time);
		
		switch (request_ptr->req_type)
			{
			case (DocsisC_EH_Type_Ack_Reqed):
				{
				/* It should definitely fit */
				docsis_lev_ie_ack (ld_ptr, request_ptr, ch_id);
			
				docsis_lev_req_delete (ld_ptr, request_ptr);
			
				break;
				}
			default:
				{
				/* This is a bandwidth request. */
				if (docsis_lev_req_fit (ld_ptr, request_ptr, ch_id))
					{
					docsis_lev_ie_grant (ld_ptr, request_ptr, ch_id);
					
					docsis_lev_req_delete (ld_ptr, request_ptr);
					}
				else 
					{
					if (docsis_cmts_fragmentation_enabled (request_ptr->req_SID, ch_id))
						{
						slots_left = docsis_lev_slots_available (ld_ptr, ch_id);
						
						if (docsis_lev_slots_to_bytes (slots_left, ch_id) > upstrm_ch_sv_arr[ch_id].min_phy_pk_size)
							{							
							/* CM will re-request for balance */
							docsis_lev_ie_grant_prim (ld_ptr, request_ptr->req_SID, slots_left, request_ptr->req_arrive_time, ch_id);
							
							docsis_lev_req_delete (ld_ptr, request_ptr);
							}
						else
							{
							docsis_lev_ie_pending (ld_ptr, request_ptr, ch_id);
							
							docsis_lev_req_keep (ld_ptr);
							}
						}
					else
						{
						/* Write a log message.	*/
						docsis_log_frag_not_supported_slots_needed (request_ptr->req_SID, docsis_lev_slots_available (ld_ptr, ch_id), request_ptr->req_size);
						
						docsis_lev_ie_pending (ld_ptr, request_ptr, ch_id);
						
						docsis_lev_req_keep (ld_ptr);
						}
					}
				break;
				}
			}
		}
	
		if (op_prg_odb_ltrace_active ("dana"))
			{
			char						msg0 [128];
			char						msg1 [128];
			char						msg2 [128];
			strcpy (msg0, "Slot alloc");
			docsis_lev_complete_cause (ld_ptr, OPC_FALSE, msg1);
			sprintf (msg2, "cause: %s,", msg1); 
			 
			op_prg_odb_print_minor (msg0, msg2, OPC_NIL);
			
			printf ("ld_ptr->num_requests: %d\n", ld_ptr->num_requests);
			}

    FOUT;
    }


static void 
docsis_lev_stats_write (DocsisT_Lev_Data* ld_ptr, double current_time, int ch_id)
    {    
	/** Write out lev statistics.	**/
    FIN (docsis_lev_stats_write (ld_ptr, ch_id));

    op_stat_write (upstrm_ch_stat_arr[ch_id].num_ies_shandle, ld_ptr->num_ies);
    op_stat_write (upstrm_ch_stat_arr[ch_id].num_grant_ies_shandle, ld_ptr->num_grant_ies);
    op_stat_write (upstrm_ch_stat_arr[ch_id].num_request_ies_shandle, ld_ptr->num_request_ies);
    op_stat_write (upstrm_ch_stat_arr[ch_id].num_pending_ies_shandle, ld_ptr->num_pending_ies);
    op_stat_write (upstrm_ch_stat_arr[ch_id].num_data_ack_ies_shandle,ld_ptr->num_data_ack_ies);
    op_stat_write (upstrm_ch_stat_arr[ch_id].reserved_time_shandle, ld_ptr->grant_time_in_map);
    op_stat_write (upstrm_ch_stat_arr[ch_id].contention_time_shandle, ld_ptr->contention_time_in_map);
	
	if (upstrm_ch_sv_arr[ch_id].last_map_time != 0.0)
		{
		op_stat_write (upstrm_ch_stat_arr[ch_id].time_between_maps_shandle, current_time - upstrm_ch_sv_arr[ch_id].last_map_time);
		}

    FOUT;
    }


static void 
docsis_lev_mem_dealloc (DocsisT_Lev_Data *ld_ptr, int ch_id)
    {
    FIN (docsis_lev_mem_dealloc (ld_ptr, ch_id));

    op_prg_mem_free (ld_ptr->list_size);
    op_prg_mem_free (ld_ptr->list_index);
    op_prg_mem_free (ld_ptr->horizon_length);
    
    upstrm_ch_sv_arr[ch_id].map_end_time = ld_ptr->map_time;
    
    op_prg_mem_free (ld_ptr);
	
    FOUT;
    }


   
static void 
docsis_cmts_write_map (int ch_id) 
    {   
	char		bool_type [10];		
	
	/** This is a routine that prints out the entire MAP for the upstream	**/ 
	/** channel specified by the argument passed to the function			**/
    FIN (docsis_cmts_write_map (ch_id));


    printf 	("MAP Information\n");
	printf	("---------------\n");
	printf	("Slot Offset (slots) = %-10.2f\n", op_sim_time() / upstrm_ch_sv_arr[ch_id].slot_time); 
	printf	("Bytes per Minislot = %-d;\t\tSeconds per Minislot = %-10.9f;\n", 
				(upstrm_ch_sv_arr[ch_id].ucd_ptr)->minislot_size, upstrm_ch_sv_arr[ch_id].slot_time);
   	

	/* Number of contention slots in a map.	*/
	printf	("Number of Contention Slots: %-d\t\t", 	upstrm_ch_sv_arr[ch_id].num_contention_slots);
	/* Time it takes to transmit the longest MAP 	 */
	printf 	("Max. MAP Transmission Time: %-10.9f\n", upstrm_ch_sv_arr[ch_id].max_MAP_tx_delay);

	docsis_log_boolean_type_to_str_convert (upstrm_ch_sv_arr[ch_id].map_constant_time_used, bool_type);
	/* Whether constant MAP time used or not */
	printf 	("Constant MAP Time Used ?:%s\t\t", bool_type);
	/* The value of the constant MAP time	*/
	printf 	("MAP Constant Time Value: %-10.9f\n", upstrm_ch_sv_arr[ch_id].map_constant_time);

	/* The maximum delay from the creation of a MAP at the CMTS to		*/
	/* the reception of the first bit of traffic from the CM stations  	*/
	/* based on it. See function compute_MAP_delay for more info.       */
	printf 	("MAP Delay: %-10.9f\t\t\t", upstrm_ch_sv_arr[ch_id].map_delay);
	printf	("MAP End Time: %-10.9f\n", upstrm_ch_sv_arr[ch_id].map_end_time);
	
	/* The end of the last map region */
	/* Time when last map was sent. */
	printf 	("Last MAP Time: %-10.9f\t\t", upstrm_ch_sv_arr[ch_id].last_map_time);
	/* Time when last ack was sent	*/
	printf 	("Last Ack Time: %-10.9f\n", upstrm_ch_sv_arr[ch_id].last_ack_time);
	

	/* Print the Req/Data IE*/
	printf 	("\nReq/Data Information Element\n");
	printf	("----------------------------\n");
	docsis_log_cmts_map_list_print (upstrm_ch_sv_arr[ch_id].ie_lst_req_data, upstrm_ch_sv_arr[ch_id].slot_time);
	
	/* Print the Maintenance IE*/
	printf 	("\nMaintenance Information Element\n");
	printf	("-------------------------------\n");
	docsis_log_cmts_map_list_print (upstrm_ch_sv_arr[ch_id].ie_lst_maint, upstrm_ch_sv_arr[ch_id].slot_time);

	/* Print the Short Grant IE*/
	printf 	("\nShort Data Grant Information Element\n");
	printf	("------------------------------------\n");
	docsis_log_cmts_map_list_print (upstrm_ch_sv_arr[ch_id].ie_lst_short, upstrm_ch_sv_arr[ch_id].slot_time);

	/* Print the Long Grant IE*/
	printf 	("\nLong Data Grant Information Element\n");
	printf	("-----------------------------------\n");
	docsis_log_cmts_map_list_print (upstrm_ch_sv_arr[ch_id].ie_lst_long, upstrm_ch_sv_arr[ch_id].slot_time);

	/* Print the Pending GRant IE*/
	printf 	("\nPending Grants Information Element\n");	
	printf	("----------------------------------\n");
	docsis_log_cmts_map_list_print (upstrm_ch_sv_arr[ch_id].ie_lst_pending, upstrm_ch_sv_arr[ch_id].slot_time);  

	/* Print the Ack IE*/
	printf 	("\nData Ack Information Element\n");
	printf	("----------------------------\n");
	docsis_log_cmts_map_list_print (upstrm_ch_sv_arr[ch_id].ie_lst_data_ack, upstrm_ch_sv_arr[ch_id].slot_time);  

    FOUT;
    }   

static DocsisT_Lev_Data*
docsis_lev_data_mem_alloc (List** list_ptr, int nprio, double map_start, int max_ies, int max_slots, double max_time,
	double total_max, double last_ack_time) 
	{
    int 						i;
	static int					lev_data_defined = OPC_FALSE;
	static Pmohandle			lev_data_pmh;
    DocsisT_Lev_Data*			ld_ptr;

	/** Allocate memory and initialize the Limited EVent horizon scheduler.**/
    FIN (docsis_lev_data_mem_alloc (list_ptr, nprio, map_start, max_ies, max_slots, max_time, total_max, last_ack_time));

	/* Use pooled memory to allocate memory for DS. 	*/
	if (lev_data_defined == OPC_FALSE)
		{
		/* Define pool memory.	*/
		lev_data_pmh = op_prg_pmo_define ("Docsis LEV Data", sizeof (DocsisT_Lev_Data), 100);

		/* Prevent redundant definition. */
		lev_data_defined = OPC_TRUE;
		}
	
	/* Allocate memory for structure */
	ld_ptr = (DocsisT_Lev_Data*) op_prg_pmo_alloc (lev_data_pmh);

	/* Initialize the fields of DS.		*/
    ld_ptr->max_index 				= nprio;
    ld_ptr->grant_time_in_map 		= 0.0;
    ld_ptr->contention_time_in_map 	= 0.0;
    ld_ptr->list_size 				= (int*) op_prg_mem_alloc (nprio * sizeof(int));
    ld_ptr->list_index 				= (int*) op_prg_mem_alloc (nprio * sizeof(int));
    ld_ptr->horizon_length 			= (int*) op_prg_mem_alloc (nprio * sizeof(int));
    ld_ptr->num_ies 				= 1; /* NULL IE at end */
    ld_ptr->num_requests 			= 0;
    ld_ptr->num_request_ies 		= 0;
    ld_ptr->num_pending_ies 		= 0;
    ld_ptr->num_grant_ies 			= 0;
    ld_ptr->num_data_ack_ies 		= 0;
    ld_ptr->num_slots 				= 0;
    ld_ptr->num_sys_slots 			= 0;
    ld_ptr->map_start_time 			= map_start;
    ld_ptr->map_time 				= map_start;
    ld_ptr->list_ptr 				= list_ptr;
    ld_ptr->last_index 				= 0;
    ld_ptr->last_ack 				= last_ack_time;
    ld_ptr->first_time 				= 1;
    ld_ptr->max_ies 				= max_ies;
    ld_ptr->max_slots 				= max_slots;
    ld_ptr->max_time 				= max_time;
    ld_ptr->max_total_time 			= total_max;
    ld_ptr->total_time 				= 0.0;
    
    for (i = 0; i < ld_ptr->max_index; i++)
		{
		ld_ptr->list_size[i] 		= op_prg_list_size (list_ptr[i]);
		ld_ptr->num_requests       += ld_ptr->list_size[i];
		ld_ptr->list_index[i] 		= 0;
		ld_ptr->horizon_length[i] 	= 0;
		}

    FRET(ld_ptr);
    }

static char* 
docsis_cmts_phs_profile_entry_from_sid (int sid, int ch_id)
    {
    DocsisT_QoS_Master_Entry*		master_list_ptr;
	char							msg0 [256], msg1 [256];
	
	/**	This function maps a SID to its profile name	**/
	/**	It acesses the master list and returns the name	**/
	FIN (docsis_cmts_phs_profile_entry_from_sid (sid, ch_id));
	
	/*	Access the master list entry using SID			*/
	
	master_list_ptr = docsis_cmts_master_entry_from_sid (sid, ch_id);
	
    if (master_list_ptr == OPC_NIL)
		{
		/**	There is no entry in the master list for this SID	**/

		/*	Print trace information if trace is enabled	*/
		if (op_prg_odb_ltrace_active ("docsis_phs"))
			{
			strcpy (msg0, "Error:");
			sprintf (msg1, "Cannot find an entry for SID %d in the master list", sid);
			op_prg_odb_print_minor (msg0, msg1, OPC_NIL);
			}
		
		/*	Make a log entry indicating that this SID was not found in the master list	*/
		docsis_log_no_master_list_entry (sid);
		
		/* Terminate the simulation as there was no entry for the SID in the master list	*/
		op_sim_end ("Error in the DOCSIS CMTS process:","Cannot find an entry for SID in the master list.",
										"Terminating simulation", "Please see log message for details.");
		FRET (OPC_NIL);
		}
	else
		{
		/**	An entry was found for this SID	**/
		
		/*	Return the PHS profile name associated with the sid	*/
		FRET ((char *) master_list_ptr->dwnstr_phs_profile_name);
		}
	}


static void
docsis_cmts_pkt_destroy (void)
	{
	int				intrpt_stream;
	Packet*			packet_ptr;
	
	/** Destroy the packet from a higher layer. This packet has been 	**/
	/** received before the registartion process has been completed.	**/
	/** Log a message informaing the user that end of ranging time has	**/
	/** to be increased.												**/
	FIN (docsis_cmts_pkt_destroy ());
	
	/** Get frame from stream.		**/
	intrpt_stream 	= op_intrpt_strm();
	packet_ptr		= op_pk_get (intrpt_stream); 

	op_pk_destroy (packet_ptr);
		
	/* Write a log message.*/
	docsis_log_cmts_data_rcvd_before_reg ();
	
	FOUT;
	}


static void
docsis_cmts_get_dnstrm_ch_profile_details (const char* attr_name, Objid attr_objid, DocsisT_Dnstrm_Ch_Profile_Info** dnstrm_ch_attr_ptr) 
	{
	char		    	temp_name [DOCSISC_MAX_PROFILE_NAME_LENGTH + DOCSISC_EXTRA_CHARS];
	int 				name_alloc_size;
	char*				dnstrm_ch_profile;
	
	/** This function gets the details about the upstream physical profile  **/
	/** from the oms database using profile name as an index				**/
	FIN (docsis_cmts_get_dnstrm_ch_profile_details (attr_name, attr_objid,upstrm_phy_attr_ptr ));
	
	/* Get "Downstream Channel Profile" name	*/
	op_ima_obj_attr_get (attr_objid, attr_name,temp_name);

	name_alloc_size = strlen(temp_name) + DOCSISC_EOL_SIZE;
	
	/*	Check if the name length is longer than the set limit	*/
	/*	and if it is longer, write a log message				*/
	if (name_alloc_size > DOCSISC_MAX_PROFILE_NAME_LENGTH )
		{
		/** The name length is more than the set limit	**/
		docsis_log_max_profile_name_length_exceeded (temp_name, "Downstream Channel profile");
		
		/*	Allocate memory for the maximum name size	*/
		dnstrm_ch_profile = (char*) op_prg_mem_alloc ( DOCSISC_MAX_PROFILE_NAME_LENGTH);
	
		/*	Truncate the string to limit size to DOCSISC_MAX_PROFILE_NAME_LENGTH	*/
		strncat (dnstrm_ch_profile, temp_name, (DOCSISC_MAX_PROFILE_NAME_LENGTH - DOCSISC_EOL_SIZE) );
		}
	else
		{
		/**	The name length is less than or equal to the set limit	**/
		
		/*	Allocate memory for the profile name	*/ 
		dnstrm_ch_profile = (char*) op_prg_mem_alloc (name_alloc_size);
	
		/*	Copy the value of the profile name to the datastructure	*/
		/*	that will be inserted into the database					*/
		strcpy (dnstrm_ch_profile, temp_name);
		}
	
	/* Get the pointer to the parameters for this profile */	
	*dnstrm_ch_attr_ptr = (DocsisT_Dnstrm_Ch_Profile_Info* ) oms_data_def_entry_access("Downstream Channel Profiles", dnstrm_ch_profile);
	
	if(*dnstrm_ch_attr_ptr != OPC_NIL)
		{
		FOUT;
		}
	else
		{
		/* 	The profile name was not there in the database. 			  */
		/* 	Get the downstream channel parameters for the deafult profile */	
		*dnstrm_ch_attr_ptr = (DocsisT_Dnstrm_Ch_Profile_Info* ) oms_data_def_entry_access("Downstream Channel Profiles", "Default_Dnstrm");

		if(*dnstrm_ch_attr_ptr == OPC_NIL)
			{
			docsis_log_no_docsis_conf_object();
		
			/*Terminate the simulation as there is no default entry for the Upstream Physical Profile */
			op_sim_end("Error in the DOCSIS model configuration:",
				"The simulation does not include a",
				"valid DOCSIS Downstream Channel Profile.",
				"See log message for details.");
			FOUT;   
			}
		else
			{
			docsis_log_undefined_profile ("Downstream Channel Profile", temp_name);
			FOUT;
			}	
		}
	}


static void
docsis_cmts_get_phy_profile_details (const char* attr_name, Objid attr_objid, DocsisT_Upstrm_Phy_Profile_Info** upstrm_phy_attr_ptr) 
	{
	char		    	temp_name [DOCSISC_MAX_PROFILE_NAME_LENGTH + DOCSISC_EXTRA_CHARS];
	int 				name_alloc_size;
	char*				upstrm_phy_profile;
	
	/** This function gets the details about the upstream physical profile  **/
	/** from the oms database using profile name as an index				**/
	FIN (docsis_cmts_get_phy_profile_details (attr_name, attr_objid,upstrm_phy_attr_ptr ));
	
	/* Get "Upstream Physical Profile" name	*/
	op_ima_obj_attr_get (attr_objid, attr_name,temp_name);

	name_alloc_size = strlen(temp_name) + DOCSISC_EOL_SIZE;
	
	/*	Check if the name length is longer than the set limit	*/
	/*	and if it is longer, write a log message				*/
	if (name_alloc_size > DOCSISC_MAX_PROFILE_NAME_LENGTH )
		{
		/** The name length is more than the set limit	**/
		docsis_log_max_profile_name_length_exceeded (temp_name, "Upstream Phy profile");
		
		/*	Allocate memory for the maximum name size	*/
		upstrm_phy_profile = (char*) op_prg_mem_alloc ( DOCSISC_MAX_PROFILE_NAME_LENGTH);
	
		/*	Truncate the string to limit size to DOCSISC_MAX_PROFILE_NAME_LENGTH	*/
		strncat (upstrm_phy_profile, temp_name, (DOCSISC_MAX_PROFILE_NAME_LENGTH - DOCSISC_EOL_SIZE) );
		}
	else
		{
		/**	The name length is less than or equal to the set limit	**/
		
		/*	Allocate memory for the profile name	*/ 
		upstrm_phy_profile = (char*) op_prg_mem_alloc (name_alloc_size);
	
		/*	Copy the value of the profile name to the datastructure	*/
		/*	that will be inserted into the database					*/
		strcpy (upstrm_phy_profile, temp_name);
		}
	
	/* Get the pointer to the parameters for this profile */	
	*upstrm_phy_attr_ptr = (DocsisT_Upstrm_Phy_Profile_Info* ) oms_data_def_entry_access("Upstream Physical Profiles", upstrm_phy_profile);
	
	if(*upstrm_phy_attr_ptr != OPC_NIL)
		{
		FOUT;
		}
	else
		{
		/* 	The profile name was not there in the database. 			*/
		/* 	Get the upstream channel parameters for the deafult profile */	
		*upstrm_phy_attr_ptr = (DocsisT_Upstrm_Phy_Profile_Info* ) oms_data_def_entry_access("Upstream Physical Profiles", "Default_Upstrm");

		if(*upstrm_phy_attr_ptr == OPC_NIL)
			{
			docsis_log_no_docsis_conf_object();
		
			/*Terminate the simulation as there is no default entry for the Upstream Physical Profile */
			op_sim_end("Error in the DOCSIS model configuration:",
				"The simulation does not include a",
				"valid DOCSIS Upstream Physical Profile.",
				"See log message for details.");
			FOUT;   
			}
		else
			{
			docsis_log_undefined_profile ("Upstream Phy Profile", temp_name);
			FOUT;
			}	
		}
	}


static void
docsis_cmts_get_map_profile_details (const char* attr_name, Objid attr_objid, DocsisT_MAP_Profile_Info** map_attr_ptr) 
	{
	char		    	temp_name [DOCSISC_MAX_PROFILE_NAME_LENGTH + DOCSISC_EXTRA_CHARS];
	int 				name_alloc_size;
	char*				map_profile;
	
	/** This function gets the details about the MAP profile  **/
	/** from the oms database using profile name as an index  **/
	FIN (docsis_cmts_get_map_profile_details (attr_name, attr_objid,map_attr_ptr));
	
	/* Get "MAP Profile" name	*/
	op_ima_obj_attr_get (attr_objid, attr_name,temp_name);

	name_alloc_size = strlen(temp_name) + DOCSISC_EOL_SIZE;
	
	/*	Check if the name length is longer than the set limit	*/
	/*	and if it is longer, write a log message				*/
	if (name_alloc_size > DOCSISC_MAX_PROFILE_NAME_LENGTH )
		{
		/** The name length is more than the set limit	**/
		docsis_log_max_profile_name_length_exceeded (temp_name, "MAP profile");
		
		/*	Allocate memory for the maximum name size	*/
		map_profile = (char*) op_prg_mem_alloc ( DOCSISC_MAX_PROFILE_NAME_LENGTH);
	
		/*	Truncate the string to limit size to DOCSISC_MAX_PROFILE_NAME_LENGTH	*/
		strncat (map_profile, temp_name, (DOCSISC_MAX_PROFILE_NAME_LENGTH - DOCSISC_EOL_SIZE) );
		}
	else
		{
		/**	The name length is less than or equal to the set limit	**/
		
		/*	Allocate memory for the profile name	*/ 
		map_profile = (char*) op_prg_mem_alloc (name_alloc_size);
	
		/*	Copy the value of the profile name to the datastructure	*/
		/*	that will be inserted into the database					*/
		strcpy (map_profile, temp_name);
		}
	
	/* Get the overhead parameters for this profile */	
	*map_attr_ptr = (DocsisT_MAP_Profile_Info* ) oms_data_def_entry_access("MAP Profiles", map_profile);
	
	if(*map_attr_ptr != OPC_NIL)
		{
		 FOUT;
		}
	else
		{
		/* 	The profile name was not there in the database.				 	*/
		/* 	Get the upstream channel parameters for the deafult profile 	*/	
		*map_attr_ptr = (DocsisT_MAP_Profile_Info* ) oms_data_def_entry_access("MAP Profiles", "Default_MAP");
		if(*map_attr_ptr == OPC_NIL)
			{
			docsis_log_no_docsis_conf_object();
		
			/*Terminate the simulation as there is no default entry for the MAP Profile */
			op_sim_end("Error in the DOCSIS model configuration:",
				"The simulation does not include a",
				"valid DOCSIS MAP Profile.",
				"See log message for details.");
			FOUT;
			}
		else
			{
			docsis_log_undefined_profile ("MAP Profile", temp_name);
			FOUT;
		   	}	
		}
	}



static void
docsis_cmts_get_modulation_profile_details (const char* attr_name, Objid attr_objid, DocsisT_Modulation_Profile_Info** modulation_attr_ptr ) 
	{
	char		    	temp_name [DOCSISC_MAX_PROFILE_NAME_LENGTH + DOCSISC_EXTRA_CHARS];
	int 				name_alloc_size;
	char*				modulation_profile;

	/** This function gets the details about the upstream modulation profile	**/
	/** from the oms database using profile name as an index					**/
	FIN (docsis_cmts_get_modulation_profile_details (attr_name, attr_objid, modulation_attr_ptr));
	
	/* Get "Modulation Profile" name	*/
	op_ima_obj_attr_get (attr_objid, attr_name,temp_name);

	name_alloc_size = strlen(temp_name) + DOCSISC_EOL_SIZE;
	
	/*	Check if the name length is longer than the set limit	*/
	/*	and if it is longer, write a log message				*/
	if (name_alloc_size > DOCSISC_MAX_PROFILE_NAME_LENGTH )
		{
		/** The name length is more than the set limit	**/
		docsis_log_max_profile_name_length_exceeded (temp_name, "Modulation profile");
		
		/*	Allocate memory for the maximum name size	*/
		modulation_profile = (char*) op_prg_mem_alloc ( DOCSISC_MAX_PROFILE_NAME_LENGTH);
	
		/*	Truncate the string to limit size to DOCSISC_MAX_PROFILE_NAME_LENGTH	*/
		strncat (modulation_profile, temp_name, (DOCSISC_MAX_PROFILE_NAME_LENGTH - DOCSISC_EOL_SIZE) );
		}
	else
		{
		/**	The name length is less than or equal to the set limit	**/
		
		/*	Allocate memory for the profile name	*/ 
		modulation_profile = (char*) op_prg_mem_alloc (name_alloc_size);
	
		/*	Copy the value of the profile name to the datastructure	*/
		/*	that will be inserted into the database					*/
		strcpy (modulation_profile, temp_name);
		}
	
	/* Get the overhead parameters for this profile */	
	*modulation_attr_ptr = (DocsisT_Modulation_Profile_Info* ) oms_data_def_entry_access("Modulation Profiles", modulation_profile);
	
	if(*modulation_attr_ptr != OPC_NIL)
		{
		 FOUT;
		}
	else
		{
		/* 	The profile name was not there in the database.					*/
		/* 	Get the upstream channel parameters for the deafult profile 	*/
		*modulation_attr_ptr = (DocsisT_Modulation_Profile_Info* ) oms_data_def_entry_access("Modulation Profiles", "Default_Modulation");
		if(*modulation_attr_ptr == OPC_NIL)
			{
			docsis_log_no_docsis_conf_object();
		
			/*Terminate the simulation as there is no default entry for the Modulation Profile */
			op_sim_end("Error in the DOCSIS model configuration:",
				"The simulation does not include a",
				"valid DOCSIS Modulation Profile.",
				"See log message for details.");
			FOUT;
			}
		else
			{
			docsis_log_undefined_profile ("Modulation Profile", temp_name);
			FOUT;
			}	
		}
	}



static int 
docsis_cmts_ch_sid_list_compare (const void* a_ptr1, const void* b_ptr1)
    {
	DocsisT_Sid_Ch_Entry* 		a_ptr;
	DocsisT_Sid_Ch_Entry* 		b_ptr;
	
	/** LT, EQ, GT operator for structures used in SID-Channel ID mapping.	**/
    FIN (docsis_cmts_ch_sid_list_compare (a_ptr, b_ptr));
	a_ptr = (DocsisT_Sid_Ch_Entry*) a_ptr1;
	b_ptr = (DocsisT_Sid_Ch_Entry*) b_ptr1;

    if (a_ptr->SID < b_ptr->SID)
		{
		FRET (1);
		}
    else if (a_ptr->SID > b_ptr->SID)
		{
		FRET (-1);
		}

    FRET(0);
    }



static int 
docsis_cmts_ch_from_sid (int in_SID)
    {
    int								list_size, done, low, high, middle, offset;
    DocsisT_Sid_Ch_Entry*			done_ptr;
	char							msg0 [256], msg1 [256];

	/** This function looks up an upstream channel ID mapped		**/
	/** to an SID using a plain-vanilla binary search.	 			**/
    FIN (docsis_cmts_ch_from_sid (in_SID));

    if (list_dirty == OPC_TRUE)
		{
		/* The list is not sorted.	*/
		
		/* Sort the list.	*/
		op_prg_list_sort (ch_sid_mpg_lptr, docsis_cmts_ch_sid_list_compare);
		list_dirty = OPC_FALSE;
		}
    
	/* Get the list size.	*/
    list_size = op_prg_list_size (ch_sid_mpg_lptr);
	
    if (list_size == 0)
		{
		FRET(-1);
		}

	/* Initialize variables before starting the search.	*/
    high 		= list_size - 1;
    low 		= 0;
    done 		= 0;
    done_ptr 	= OPC_NIL;
    offset 		= 0;
	
    do
		{
		DocsisT_Sid_Ch_Entry* qm_ptr;
	
		middle = low + (high - low) / 2 + offset;
		
		/* Check if we are still within bounds.	*/
		if (middle < list_size)
			qm_ptr = (DocsisT_Sid_Ch_Entry*) op_prg_list_access (ch_sid_mpg_lptr, middle);
		else
			FRET (-1);
				
		if (qm_ptr->SID == in_SID)
			{
			++done;
			done_ptr = qm_ptr;
			}
		else
			{
			if (qm_ptr->SID < in_SID)
				low = middle;
			else
				high = middle;
			}
		
		if (high == low && offset)
			done++;
		else if (high == low && !offset)
			offset = 1;
		else if (high == low + 1)
			{
			high = low; /* do not use low = high */
			}
		} while (!done);

    /* If no entry found exit. */
    if (done_ptr == OPC_NIL)
		{
		if (op_prg_odb_ltrace_active ("docsis"))
			{
			strcpy (msg0, "Warning:");
			sprintf (msg1, "Cannot find an entry for Sid %d in the channel-SID mapping list", in_SID);
			}
		}

    FRET (done_ptr->ch_id);
    }


static int
docsis_cmts_get_channel_id (void) 
	{
	int 		i, j = 0;
		
	/** Channel allocation algorithm based on deficit round robin		**/
	FIN (docsis_cmts_get_channel_id ());
	
	while (1)
		{
		if (upstrm_ch_sv_arr[j].ch_accum_wt >= 1.0)
			{
			upstrm_ch_sv_arr[j].ch_accum_wt -= 1.0;
			FRET (j);
			}
		else
			{
			j++;
			if (j == num_upstream_channels)
				{
				/* None of the channels in this round had wt. >= 1.  */
				/* Accumulate the wt. for all the upstream channels. */
				j = 0;
				for (i = 0; i < num_upstream_channels; i++)
					{
					upstrm_ch_sv_arr[i].ch_accum_wt += upstrm_ch_sv_arr[i].ch_wt;
					}
				}
			}
		}
	}
	

static void
docsis_cmts_chk_ch_ovrlap (void)
	{
	int 	j, k;
	char 	msg0[30], msg1[128];

	/** Checks for an overlap between the downstream channel and upstream channels **/
	/** and displays a warning in case of overlapping channels.					   **/	
	FIN(docsis_cmts_chk_ch_ovrlap (void));
	
	/* Check for overlap between a downstream channel and an upstream channel */
	for (j = 0; j < num_upstream_channels; j++)
		{
		for (k = 0; k < num_dnstream_channels; k++)
			{
			if ((upstrm_ch_sv_arr[j].ucd_ptr)->cmts_rx_freq < dnstrm_ch_sv_arr[k].dnstrm_cen_freq)
				{
				if (((upstrm_ch_sv_arr[j].ucd_ptr)->cmts_rx_freq + 0.5 * (upstrm_ch_sv_arr[j].ucd_ptr)->cmts_rx_bw) 
						> (dnstrm_ch_sv_arr[k].dnstrm_cen_freq - 0.5 * dnstrm_ch_sv_arr[k].dnstrm_bw))
					{
					/** There is an overlap among channels **/
					strcpy (msg0, "Warning:");
					sprintf (msg1, "Overlap between Downstream Channel %d and Upstream Channel %d", k, j);
					op_prg_odb_print_major (msg0, msg1, OPC_NIL);
				
					/* Write a log message reporting the overlap */
					docsis_log_up_dn_ch_overlap (k,j);
					}
				}

			if (dnstrm_ch_sv_arr[k].dnstrm_cen_freq < (upstrm_ch_sv_arr[j].ucd_ptr)->cmts_rx_freq)
				{
				if ((dnstrm_ch_sv_arr[k].dnstrm_cen_freq + 0.5 * dnstrm_ch_sv_arr[k].dnstrm_bw)
					 > ((upstrm_ch_sv_arr[j].ucd_ptr)->cmts_rx_freq - 0.5 * (upstrm_ch_sv_arr[j].ucd_ptr)->cmts_rx_bw))
					{
					/** There is an overlap among channels **/
					strcpy (msg0, "Warning:");
					sprintf (msg1, "Overlap between Downstream Channel %d and Upstream Channel %d", k, j);
					op_prg_odb_print_major (msg0, msg1, OPC_NIL);

					/* Write a log message reporting the overlap */
					docsis_log_up_dn_ch_overlap (k, j);
					}
				}
		
			if (dnstrm_ch_sv_arr[k].dnstrm_cen_freq == (upstrm_ch_sv_arr[j].ucd_ptr)->cmts_rx_freq)
				{
				/** There is an overlap among channels **/
				strcpy (msg0, "Warning:");
				sprintf (msg1, "Overlap between Downstream Channel %d and Upstream Channel %d", k, j);
				op_prg_odb_print_major (msg0, msg1, OPC_NIL);
			
				/* Write a log message reporting the overlap */
				docsis_log_up_dn_ch_overlap (k,j);
				}
			}
			
		} /* end of for loop */
	
	/* Check for overlap between upstream channels */
	for (j = 0; j < (num_upstream_channels - 1); j++)
		{
		for (k = (j+1); k < num_upstream_channels; k++)
			{
			if ((upstrm_ch_sv_arr[j].ucd_ptr)->cmts_rx_freq < (upstrm_ch_sv_arr[k].ucd_ptr)->cmts_rx_freq)
				{
				if (((upstrm_ch_sv_arr[j].ucd_ptr)->cmts_rx_freq + 0.5 * (upstrm_ch_sv_arr[j].ucd_ptr)->cmts_rx_bw) 
					> ((upstrm_ch_sv_arr[k].ucd_ptr)->cmts_rx_freq - 0.5 * (upstrm_ch_sv_arr[k].ucd_ptr)->cmts_rx_bw))
					{
					/** There is an overlap among channels **/
				
					strcpy (msg0, "Warning:");
					sprintf (msg1, "Overlap between Upstream Channel %d and Upstream Channel %d",j, k);
					op_prg_odb_print_major (msg0, msg1, OPC_NIL);
				
					/* Write a log message reporting the overlap */
					docsis_log_up_up_ch_overlap (j, k);
					}
				}

			if ((upstrm_ch_sv_arr[k].ucd_ptr)->cmts_rx_freq < (upstrm_ch_sv_arr[j].ucd_ptr)->cmts_rx_freq)
				{
				if (((upstrm_ch_sv_arr[k].ucd_ptr)->cmts_rx_freq + 0.5 * (upstrm_ch_sv_arr[k].ucd_ptr)->cmts_rx_bw) 
					> ((upstrm_ch_sv_arr[j].ucd_ptr)->cmts_rx_freq - 0.5 * (upstrm_ch_sv_arr[j].ucd_ptr)->cmts_rx_bw))
					{
					/** There is an overlap among channels **/
					
					strcpy (msg0, "Warning:");
					sprintf (msg1, "Overlap between Upstream Channel %d and Upstream Channel %d",j, k);
					op_prg_odb_print_major (msg0, msg1, OPC_NIL);
					
					/* Write a log message reporting the overlap */
					docsis_log_up_up_ch_overlap (j, k);
					}
				}
						
			if ((upstrm_ch_sv_arr[k].ucd_ptr)->cmts_rx_freq == (upstrm_ch_sv_arr[j].ucd_ptr)->cmts_rx_freq)
				{
				/** There is an overlap among channels **/
				
				strcpy (msg0, "Warning:");
				sprintf (msg1, "Overlap between Upstream Channel %d and Upstream Channel %d",j, k);
				op_prg_odb_print_major (msg0, msg1, OPC_NIL);

				/* Write a log message reporting the overlap */
				docsis_log_up_up_ch_overlap (j, k);
				}
			} /* end of for loop */
		
		} /* end of for loop */
	
	/* Check for overlap between downstream channels */
	for (j = 0; j < (num_dnstream_channels - 1); j++)
		{
		for (k = (j+1); k < num_dnstream_channels; k++)
			{
			if ((dnstrm_ch_sv_arr[j].dnstrm_cen_freq) < (dnstrm_ch_sv_arr[k].dnstrm_cen_freq))
			{
			if (((dnstrm_ch_sv_arr[j].dnstrm_cen_freq) + 0.5 * (dnstrm_ch_sv_arr[j].dnstrm_bw)) 
				   > ((dnstrm_ch_sv_arr[k].dnstrm_cen_freq) - 0.5 * (dnstrm_ch_sv_arr[k].dnstrm_bw)))
				{
				/** There is an overlap among channels **/
				
				strcpy (msg0, "Warning:");
				sprintf (msg1, "Overlap between Downstream Channel %d and Downstream Channel %d",j, k);
				op_prg_odb_print_major (msg0, msg1, OPC_NIL);
				
				/* Write a log message reporting the overlap */
				docsis_log_dn_dn_ch_overlap (j, k);
				}
			}

			if ((dnstrm_ch_sv_arr[k].dnstrm_cen_freq) < (dnstrm_ch_sv_arr[j].dnstrm_cen_freq))
				{
				if (((dnstrm_ch_sv_arr[k].dnstrm_cen_freq) + 0.5 * (dnstrm_ch_sv_arr[k].dnstrm_bw)) 
					> ((dnstrm_ch_sv_arr[j].dnstrm_cen_freq) - 0.5 * (dnstrm_ch_sv_arr[j].dnstrm_bw)))
					{
					/** There is an overlap among channels **/
					
					strcpy (msg0, "Warning:");
				sprintf (msg1, "Overlap between Downstream Channel %d and Downstream Channel %d",j, k);
				op_prg_odb_print_major (msg0, msg1, OPC_NIL);
				
				/* Write a log message reporting the overlap */
				docsis_log_dn_dn_ch_overlap (j, k);
					}
				}
			
			if ((dnstrm_ch_sv_arr[k].dnstrm_cen_freq) == (dnstrm_ch_sv_arr[j].dnstrm_cen_freq))
				{
				/** There is an overlap among channels **/
				
				strcpy (msg0, "Warning:");
				sprintf (msg1, "Overlap between Downstream Channel %d and Downstream Channel %d",j, k);
				op_prg_odb_print_major (msg0, msg1, OPC_NIL);
				
				/* Write a log message reporting the overlap */
				docsis_log_dn_dn_ch_overlap (j, k);
				}
			} /* end of for loop */
		
		} /* end of for loop */
		
		FOUT;
	}

static void
docsis_cmts_alloc_ch_wt (void)
	{
	double		sum_data_rates;
	int 		j;
	
	/** This function allocates weights to the Upstream Channels in 		**/
	/** proportion to their data rates. These weights would be used by      **/
	/** CMTS while allocating Upstream Channels to the CMs.				    **/
	FIN(docsis_cmts_alloc_ch_wt (void));
	
	/* Get the sum of data rates of all upstream channels */
	sum_data_rates = 0;
	for (j = 0; j < num_upstream_channels; j++)
		{
		sum_data_rates += (upstrm_ch_sv_arr[j].ucd_ptr)->cmts_rx_data_rate;
		}
	
	/* Allocate weights to the channels */
	for (j = 0; j < num_upstream_channels; j++)
		{
		upstrm_ch_sv_arr[j].ch_wt = ((upstrm_ch_sv_arr[j].ucd_ptr)->cmts_rx_data_rate)/sum_data_rates;
	
		/* Initialize the accumulated weight for each upstream channel. 			*/
		/* This accumulated weight would be used for doing weighted round-robin		*/
		/* allocation of upstream channels to the CMs								*/
		upstrm_ch_sv_arr[j].ch_accum_wt = upstrm_ch_sv_arr[j].ch_wt;
		}
	
	FOUT;
	}

static void
docsis_cmts_sar_seg_handle (Packet* pkptr, int ch_id)
	{
	Packet* mac_pkptr, *pdu_ptr;
	DocsisT_MAC_Header*			mac_hdr_ptr;

	/** This function is called when a concatenated or a fragmented packet is received.	**/
	FIN (docsis_cmts_sar_seg_handle ());

	/* Insert the data into the fragmentation buffer.	*/
    op_sar_rsmbuf_seg_insert (upstrm_ch_sv_arr[ch_id].rec_buffer, pkptr);

 	while (op_sar_rsmbuf_pk_count (upstrm_ch_sv_arr[ch_id].rec_buffer) > 0)
		{
		/* There is a complete frame in the buffer.	This may be a data packet, or it may be	*/
		/* a concatenated packet. The latter occurs if we put the payload of a fragmented 	*/
		/* concatenated packet into the buffer. Look at the MAC header to determine what it	*/
		/* is.																				*/
		mac_pkptr = op_sar_rsmbuf_pk_remove (upstrm_ch_sv_arr[ch_id].rec_buffer);

		op_pk_nfd_access (mac_pkptr, "MAC Header", &mac_hdr_ptr);

		if (mac_hdr_ptr->fc_param == DocsisC_Frame_Cntrl_Parm_Data)
			{
			/* Get the PDU and process it.	*/
			op_pk_fd_get (mac_pkptr, 1, &pdu_ptr);
			docsis_cmts_handle_pdu (pdu_ptr, ch_id);

			/* If the data packet is part of a concat packet, then it may contain a piggybacked request.	*/
			if (mac_hdr_ptr->ehdr_tlv_array != OPC_NIL)
				{
				/* This is guaranteed to be a request TLV, since that is the only thing that a concatenated packet may contain.	*/
				docsis_cmts_request_indication (mac_hdr_ptr->ehdr_tlv_array->tlv [0].value [1], /* req sid	*/
												mac_hdr_ptr->ehdr_tlv_array->tlv [0].value [0], /* req size 	*/		
												DocsisC_Frame_Cntrl_Parm_Req, ch_id);
				}
			}
		else 
			{
			/* The only other option is a concat packet. Just get the payload and put it back in the reassembly buffer.	*/	
			op_pk_fd_get (mac_pkptr, 1, &pdu_ptr);
			op_sar_rsmbuf_seg_insert (upstrm_ch_sv_arr[ch_id].rec_buffer, pdu_ptr);
			}
		op_pk_destroy (mac_pkptr);
		}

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
	void docsis_cmts (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_docsis_cmts_init (int * init_block_ptr);
	void _op_docsis_cmts_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_docsis_cmts_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_docsis_cmts_alloc (VosT_Obtype, int);
	void _op_docsis_cmts_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
docsis_cmts (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (docsis_cmts ());

		{
		/* Temporary Variables */
		double 						pk_prop_delay;
		DocsisT_QoS_Params*			rng_payload_ptr;
		int 						intrpt_type;
		int 						intrpt_code;
		int 						intrpt_stream;
		
		int							dest_docsis_addr = -9;
		char						msg0 [128];
		char						msg1 [128];
		char						msg2 [128];
		char						msg3 [128];
		
		char						msg4 [128];
		double						pk_size;
		int							station_SID;
		
		int							station_upstrm_ch_id;
		Boolean						trace_active;
		Ici*						iciptr;
		int 						dest_addr;
		Packet* 					pk_ptr;
		
		Packet* 					frm_ptr;
		Packet*						copy_frm_ptr;
		DocsisT_MAC_Header*			mac_hdr_ptr;
		int							req_size;
		Boolean						ack_req_flag;
		
		int 						req_sid;
		int 					   	i;
		
		int							pad_slots;
		int							map_slots;
		DocsisT_Lev_Data*			ld_ptr;
		double						time_now;
		Boolean						map_full;
		char*						tmp_phs_profile_name_ptr;
		char						pk_format_name [32];
		/* End of Temporary Variables */


		FSM_ENTER ("docsis_cmts")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (INIT) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "INIT", "docsis_cmts [INIT enter execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts [INIT enter execs]", state0_enter_exec)
				{
				/*****************************************************************/
				/**																**/
				/** This state is entered when a begsim interrupt is received.	**/
				/** First make sure that this node is connected to a bus.		**/
				/** If this is not the case, no initialization is necessary.	**/
				/** Otherwise schedule a self interrupt to finish the 			**/
				/** initialization process.										**/
				/**																**/
				/*****************************************************************/
				
				/* Register the process in the process registry.	*/
				docsis_cmts_proc_reg ();
				
				/* Initialize the notification log handles.			*/
				docsis_notif_log_handles_init ();
					
				if (docsis_cmts_bus_connected ()== OPC_TRUE)
					{
					/** The node is connected to a bus.	**/
						
					/* Schedule an interrupt to proceed with auto-addressing.	*/
					op_intrpt_schedule_self (op_sim_time (), 0);
					}
				else
					{
					/** This node is not connected to a bus.   **/
					
					/* Write a log message.				*/
					docsis_log_cmts_not_connected ();
					}
				
				/* Print a diagnostic message if tracing is on. 			*/
				if (op_prg_odb_ltrace_active ("docsis_cmts") || op_prg_odb_ltrace_active ("docsis"))
					{
					strcpy (msg0, "Starting initialization of CMTS DOCSIS module.");
					op_prg_odb_print_major (msg0, OPC_NIL);
					}
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"docsis_cmts")


			/** state (INIT) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "INIT", "docsis_cmts [INIT exit execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts [INIT exit execs]", state0_exit_exec)
				{
				/*****************************************************************/
				/**																**/
				/** This state is entered when this node is connected to a bus.	**/
				/** Finds out the number of upstream channels defined and then	**/
				/**	completes the initialization process accordingly.			**/
				/** Event sequence:												**/
				/** 1. Find the number of downstream channels being used		**/
				/** 2. Allocate memory to hold the state variables for each 	**/
				/** 	downstream channel.										**/
				/** 3. Find the number of upstream channels being used			**/
				/** 4. Allocate memory to hold the state variables for each 	**/
				/** 	upstream channel.										**/
				/** 5. Initialize state variables on a per channel basis.		**/
				/** 6. Schedule an interrupt to mark end of auto-addressing.	**/
				/*****************************************************************/
				
				/* Find out the number of downstream channels defined */
				num_dnstream_channels =	docsis_cmts_num_dnstrm_channels ();
				
				/* Create an array of structures to hold the state variables */
				/* related to each downstream channel defined by the user	 */
				dnstrm_ch_sv_arr = (DocsisT_Dnstrm_Ch_Sv *) op_prg_mem_alloc (sizeof (DocsisT_Dnstrm_Ch_Sv) * num_dnstream_channels);
				
				if (!dnstrm_ch_sv_arr)
					{
					 op_sim_end ("Memory allocation failure in the DOCSIS CMTS process.", "Unable to allocate memory.", OPC_NIL, OPC_NIL);
					}
				
				/* Find out the number of upstream channels defined */
				num_upstream_channels =	docsis_cmts_num_upstrm_channels ();
				
				/* Create an array of structures to hold the state variables */
				/* related to each upstream channel defined by the user		 */
				upstrm_ch_sv_arr = (DocsisT_Upstrm_Ch_Sv *) op_prg_mem_alloc (sizeof (DocsisT_Upstrm_Ch_Sv) * num_upstream_channels);
				
				if (!upstrm_ch_sv_arr)
					{
					 op_sim_end ("Memory allocation failure in the DOCSIS CMTS process.", "Unable to allocate memory.", OPC_NIL, OPC_NIL);
					}
				
				/* Create an array of structures to hold the stat handles    */
				/* related to each upstream channel defined by the user		 */
				upstrm_ch_stat_arr = (DocsisT_Upstrm_Stat_Handles *) op_prg_mem_alloc (sizeof (DocsisT_Upstrm_Stat_Handles) * num_upstream_channels);
				
				if (!upstrm_ch_stat_arr)
					{
					 op_sim_end ("Memory allocation failure in the DOCSIS CMTS process.", "Unable to allocate memory.", OPC_NIL, OPC_NIL);
					}
				
				/* Initialize state variables */
				docsis_cmts_sv_init ();
				
				/* Schedule an interrupt to mark end of auto-addressing.	*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (INIT) transition processing **/
			FSM_TRANSIT_FORCE (9, state9_enter_exec, ;, "default", "", "INIT", "AUTO ADDR", "tr_102", "docsis_cmts [INIT -> AUTO ADDR : default / ]")
				/*---------------------------------------------------------*/



			/** state (RANGING) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "RANGING", state1_enter_exec, "docsis_cmts [RANGING enter execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts [RANGING enter execs]", state1_enter_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"docsis_cmts")


			/** state (RANGING) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "RANGING", "docsis_cmts [RANGING exit execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts [RANGING exit execs]", state1_exit_exec)
				{
				/* Get the interrupt type.	*/
				intrpt_type = op_intrpt_type ();
				
				/* Get an interrupt code.	*/
				intrpt_code = op_intrpt_code();	
				
				/* If this is a STREAM interrupt	*/
				/* get the corresponding stream. 	*/
				/* This is needed to evaluate the	*/
				/* condition in the SEND_DATA 		*/
				/* transition.						*/
				if (intrpt_type == OPC_INTRPT_STRM)
					{
					/* Get the stream index.		*/
					intrpt_stream = op_intrpt_strm ();
					}
				
				/* Find whether a trace is active.	*/
				trace_active = op_prg_odb_ltrace_active ("docsis_cm") || op_prg_odb_ltrace_active ("docsis")
								 || op_prg_odb_ltrace_active ("docsis_control_data") || op_prg_odb_ltrace_active ("docsis_rng");
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (RANGING) transition processing **/
			FSM_PROFILE_SECTION_IN ("docsis_cmts [RANGING trans conditions]", state1_trans_conds)
			FSM_INIT_COND (RCV_FRAME)
			FSM_TEST_COND (RNG_DONE)
			FSM_TEST_COND (SEND_DATA)
			FSM_TEST_LOGIC ("RANGING")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 3, state3_enter_exec, ;, "RCV_FRAME", "", "RANGING", "RNG RCVD", "tr_4_0", "docsis_cmts [RANGING -> RNG RCVD : RCV_FRAME / ]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, send_first_map;, "RNG_DONE", "send_first_map", "RANGING", "IDLE", "tr_99", "docsis_cmts [RANGING -> IDLE : RNG_DONE / send_first_map]")
				FSM_CASE_TRANSIT (2, 1, state1_enter_exec, destroy;, "SEND_DATA", "destroy", "RANGING", "RANGING", "tr_116", "docsis_cmts [RANGING -> RANGING : SEND_DATA / destroy]")
				}
				/*---------------------------------------------------------*/



			/** state (IDLE) enter executives **/
			FSM_STATE_ENTER_UNFORCED (2, "IDLE", state2_enter_exec, "docsis_cmts [IDLE enter execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts [IDLE enter execs]", state2_enter_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (5,"docsis_cmts")


			/** state (IDLE) exit executives **/
			FSM_STATE_EXIT_UNFORCED (2, "IDLE", "docsis_cmts [IDLE exit execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts [IDLE exit execs]", state2_exit_exec)
				{
				/* Get an interrupt type.	*/
				intrpt_type = op_intrpt_type ();
				
				if (intrpt_type == OPC_INTRPT_STRM)
					{
					/** A packet has been received.	**/
					
					/* Get the packet from the stream.	*/
					intrpt_stream = op_intrpt_strm ();
					
					frm_ptr = op_pk_get (intrpt_stream); 
					}
				else if (intrpt_type == OPC_INTRPT_SELF)
					{
					/** This is a self interrupt.	**/
					
					/* Get an interrupt code.	*/
					intrpt_code = op_intrpt_code ();	
					
					if ((intrpt_code == SEND_UCD_CODE) || (intrpt_code == SEND_MAP_CODE))
						{
						/*Using ICI to get the Upstream channel ID associated with the interrupt	 */
						iciptr = op_intrpt_ici ();
					
						op_ici_attr_get (iciptr, "channel_id", &station_upstrm_ch_id);
					
						op_ici_destroy (iciptr);
						}
				
				    }
				
				}
				FSM_PROFILE_SECTION_OUT (state2_exit_exec)


			/** state (IDLE) transition processing **/
			FSM_PROFILE_SECTION_IN ("docsis_cmts [IDLE trans conditions]", state2_trans_conds)
			FSM_INIT_COND (RCV_FRAME)
			FSM_TEST_COND (SEND_NXT_MAP)
			FSM_TEST_COND (SEND_UCD)
			FSM_TEST_COND (SEND_DATA)
			FSM_TEST_COND (SEND_SYNC)
			FSM_TEST_LOGIC ("IDLE")
			FSM_PROFILE_SECTION_OUT (state2_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 5, state5_enter_exec, ;, "RCV_FRAME", "", "IDLE", "DATA UP", "tr_6", "docsis_cmts [IDLE -> DATA UP : RCV_FRAME / ]")
				FSM_CASE_TRANSIT (1, 7, state7_enter_exec, ;, "SEND_NXT_MAP", "", "IDLE", "MAP SEND", "tr_10", "docsis_cmts [IDLE -> MAP SEND : SEND_NXT_MAP / ]")
				FSM_CASE_TRANSIT (2, 4, state4_enter_exec, ;, "SEND_UCD", "", "IDLE", "UCD SEND", "tr_12", "docsis_cmts [IDLE -> UCD SEND : SEND_UCD / ]")
				FSM_CASE_TRANSIT (3, 6, state6_enter_exec, ;, "SEND_DATA", "", "IDLE", "DATA DOWN", "tr_15", "docsis_cmts [IDLE -> DATA DOWN : SEND_DATA / ]")
				FSM_CASE_TRANSIT (4, 8, state8_enter_exec, ;, "SEND_SYNC", "", "IDLE", "SYNC SEND", "tr_17", "docsis_cmts [IDLE -> SYNC SEND : SEND_SYNC / ]")
				}
				/*---------------------------------------------------------*/



			/** state (RNG RCVD) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "RNG RCVD", state3_enter_exec, "docsis_cmts [RNG RCVD enter execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts [RNG RCVD enter execs]", state3_enter_exec)
				{
				/**********************************************************************/
				/**																     **/
				/** This state processes registration request message.			     **/
				/**																	 **/
				/** Event sequence:													 **/
				/** 1. Get the message.												 **/
				/** 2. Assign Upstream Ch ID to the CM station that sent the message.**/
				/** 3. Store QoS requirements.										 **/
				/** 4. Send registration response message.							 **/
				/**																	 **/
				/**********************************************************************/
				
				/** Get frame from stream.		**/
				intrpt_stream 	= op_intrpt_strm();
				frm_ptr 		= op_pk_get (intrpt_stream); 
				
				/* Make sure this is a ranging request frame.	*/
				op_pk_format (frm_ptr, pk_format_name);
				if (strcmp (pk_format_name, "docsis_mng_req_rng") != 0)
					{
					/** The model received an unexpected packet format.	**/
					
					/* Write a log messgae and abort the simulation.	*/
					docsis_log_cmts_unexpected_pkt_received ();
					
					op_sim_end ("DOCSIS CMTS node received an unexpected packet",
						"Terminating simulation.",
						"See log message for further details.", OPC_NIL);
					}
				
				/** Get  propagation delay and increase maximum if needed.	**/
				pk_prop_delay 		= op_sim_time () - op_pk_creation_time_get (frm_ptr);
				
				if (pk_prop_delay > max_prop_delay) 
					{
					max_prop_delay = pk_prop_delay;
					}
				
				/** Get QoS information from the farme.	**/
				op_pk_fd_get (frm_ptr, 2, &rng_payload_ptr);
				
				/* Print debug information.	*/
				if (trace_active == OPC_TRUE)
					{
					sprintf (msg0, "CMTS node received a ranging message from a station %d", rng_payload_ptr->address);
					strcpy (msg1, "The station is requesting the following QoS parameters:");
					sprintf (msg2, "	Service: 				%d", rng_payload_ptr->req_service);
					sprintf (msg3, "	Fragmentation mode: 	%d", rng_payload_ptr->frag_mode);
					sprintf (msg4, "	Maximum Packet Size: 	%d", rng_payload_ptr->max_pkt_size);
				
					op_prg_odb_print_major (msg0, msg1, msg2, msg3, msg4, OPC_NIL);
					}
						
				/* Destroy the frame.	*/
				op_pk_destroy (frm_ptr);
				
				if (ch_assgn_mode ==  DocsisC_Ch_Assgn_By_CMTS)
					{
					/* CMTS was configured to assign channels to CMs.	*/
					/* Get the channel id to be assigned to this Ranging Request */
					station_upstrm_ch_id = docsis_cmts_get_channel_id ();
					}
				else
					{
					/* Channel was selected by CM.	*/
					/* Before accepting the channel ID, make sure that it is supported	*/
					/* by CMTS. Otherwise reset it to 0 and write a log message.		*/
					
					if (rng_payload_ptr->channel_id < num_upstream_channels)
						{
						/* This is a valid configuration.	*/
						station_upstrm_ch_id = rng_payload_ptr->channel_id;
						}
					else
						{
						station_upstrm_ch_id = DOCSISC_DFLT_UPSTRM_CH;
						
						docsis_log_upstrm_not_supp (rng_payload_ptr->channel_id, num_upstream_channels, rng_payload_ptr->cm_objid);
						}
					}
				
				/* Increment the CM count for this Channel id */
				upstrm_ch_sv_arr[station_upstrm_ch_id].num_stations++;
				
				/** Store QOS info from message.		**/
				docsis_cmts_store_qos_requirements (rng_payload_ptr, station_upstrm_ch_id);
				
				/** Return range request to originating CM.	**/
				pk_size = docsis_msg_cmts_send_rng_rsp (tx_controller_phandle, rng_payload_ptr->address, pk_prop_delay, cmts_address, station_upstrm_ch_id, upstrm_ch_sv_arr[station_upstrm_ch_id].dnstrm_ch_id);
				
				
				/* Record statistics.	*/
				op_stat_write (upstrm_ch_stat_arr[intrpt_stream].mgmt_packet_load_handle,     1.0);
				op_stat_write (upstrm_ch_stat_arr[intrpt_stream].mgmt_packet_sec_load_handle, 1.0);
				op_stat_write (upstrm_ch_stat_arr[intrpt_stream].mgmt_bit_load_handle,    (double) pk_size);
				op_stat_write (upstrm_ch_stat_arr[intrpt_stream].mgmt_bit_sec_load_handle,(double) pk_size);
				
				
				/* Print debug information.	*/
				if (trace_active == OPC_TRUE)
					{
					sprintf (msg0, "CM with address: %d is assigned upstream channel: %d", rng_payload_ptr->address, station_upstrm_ch_id);
					sprintf (msg1, "The downstream associated with this upstream: %d", upstrm_ch_sv_arr[station_upstrm_ch_id].dnstrm_ch_id );
					op_prg_odb_print_minor ("CMTS is sending ranging and request response message.", msg0, msg1, OPC_NIL);
					}
					
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (RNG RCVD) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "RNG RCVD", "docsis_cmts [RNG RCVD exit execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts [RNG RCVD exit execs]", state3_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state3_exit_exec)


			/** state (RNG RCVD) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "RNG RCVD", "RANGING", "tr_5", "docsis_cmts [RNG RCVD -> RANGING : default / ]")
				/*---------------------------------------------------------*/



			/** state (UCD SEND) enter executives **/
			FSM_STATE_ENTER_FORCED (4, "UCD SEND", state4_enter_exec, "docsis_cmts [UCD SEND enter execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts [UCD SEND enter execs]", state4_enter_exec)
				{
				/*****************************************************************/
				/**																**/
				/** This state is entered when a self interrupt to send a UCD	**/
				/** message is received. The UCD message is sent for the 		**/
				/** upstream channel whose identifier is set before entering 	**/
				/** this state. It also schedules a self interrupt to send the  **/
				/** next UCD messaage for this upstream channel					**/ 
				/**																**/
				/*****************************************************************/
				
				/* Send the UCD message.		  */
				pk_size = docsis_cmts_send_ucd (tx_controller_phandle, DOCSISC_BROADCAST_ADDR, 
					station_upstrm_ch_id, upstrm_ch_sv_arr[station_upstrm_ch_id].dnstrm_ch_id);
				
				
				/* Record statistics.	*/
				op_stat_write (upstrm_ch_stat_arr[station_upstrm_ch_id].mgmt_packet_load_handle, 1.0);
				op_stat_write (upstrm_ch_stat_arr[station_upstrm_ch_id].mgmt_packet_sec_load_handle, 1.0);
				op_stat_write (upstrm_ch_stat_arr[station_upstrm_ch_id].mgmt_bit_load_handle, (double) pk_size);
				op_stat_write (upstrm_ch_stat_arr[station_upstrm_ch_id].mgmt_bit_sec_load_handle,(double) pk_size);
				
				/* Schedule next UCD.	*/
				iciptr = op_ici_create ("docsis_cmts");
				op_ici_attr_set (iciptr, "channel_id", station_upstrm_ch_id);
				op_ici_install (iciptr);
				op_intrpt_schedule_self (op_sim_time () + upstrm_ch_sv_arr[station_upstrm_ch_id].UCD_interval, SEND_UCD_CODE);
				op_ici_install (OPC_NIL);
				
				
				/* Print a diagnostic message if tracing is on. 			*/
				if (op_prg_odb_ltrace_active ("docsis_cm") || op_prg_odb_ltrace_active ("docsis")
					 || op_prg_odb_ltrace_active ("docsis_control_data"))
					{
					op_prg_odb_print_major ("Broadcasting UCD message", OPC_NIL);
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** state (UCD SEND) exit executives **/
			FSM_STATE_EXIT_FORCED (4, "UCD SEND", "docsis_cmts [UCD SEND exit execs]")


			/** state (UCD SEND) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "UCD SEND", "IDLE", "tr_13", "docsis_cmts [UCD SEND -> IDLE : default / ]")
				/*---------------------------------------------------------*/



			/** state (DATA UP) enter executives **/
			FSM_STATE_ENTER_FORCED (5, "DATA UP", state5_enter_exec, "docsis_cmts [DATA UP enter execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts [DATA UP enter execs]", state5_enter_exec)
				{
				/*****************************************************************/
				/**																**/
				/** This state is entered when a frame from a lower layer has	**/
				/** been received.												**/
				/**																**/
				/** Event sequence:												**/
				/**																**/
				/*****************************************************************/
				Packet* pdu_ptr;
				
				/* Get the MAC header.		*/
				op_pk_nfd_access (frm_ptr, "MAC Header", &mac_hdr_ptr);
				
				/* Get the Channel ID from the stream index on which the packet was received */
				station_upstrm_ch_id = intrpt_stream;
				
				/** Determine if frame contains a request for bandwidth.	**/
				if (mac_hdr_ptr->fc_param == DocsisC_Frame_Cntrl_Parm_Req)
					{
					/** This is a request frame.								**/
				    /** Read request from header and store it (queue request).	**/
				    req_size = mac_hdr_ptr->mac_parm; 
					
					if (req_size > 0)
						{		
						/* Create a shortcut to SID.	*/
						req_sid = mac_hdr_ptr->len_sid;
					
						
						/* Find the channel id from the SID */
						if (op_prg_odb_ltrace_active ("docsis"))
							{
							strcpy (msg0, "This node has received a request frame");
							sprintf (msg1, "for %d minislots from a CM: %d on channel %d", req_size, req_sid, station_upstrm_ch_id);
							
							op_prg_odb_print_minor (msg0, msg1, OPC_NIL);
							}
				
						/* Process the request. This function inserts the request in the request list.	*/
						docsis_cmts_request_indication (req_sid, req_size, DocsisC_Frame_Cntrl_Parm_Req, station_upstrm_ch_id);
						}
					}
				else if ((mac_hdr_ptr->fc_param == DocsisC_Frame_Cntrl_Parm_Data))
					{
					/** This is a data frame.	**/
					
					if (op_prg_odb_ltrace_active ("docsis"))
						{
						strcpy (msg0, "This node has received a data frame");
						sprintf (msg1, "from a CM: %d on channel %d", mac_hdr_ptr->len_sid, station_upstrm_ch_id);
							
						op_prg_odb_print_minor (msg0, msg1, OPC_NIL);
						}
					
					/** Determine if frame has data with request	**/
				    if (mac_hdr_ptr->ehdr_tlv_array != OPC_NIL)
				    	{
						/** A request is piggybacked to the data.	**/
						
						/* Initialize the flags.	*/
						ack_req_flag 	= OPC_FALSE;
				
						/* Process the extended header.	*/
						for (i=0; i < mac_hdr_ptr->ehdr_tlv_array->count; i++)
							{
							docsis_cmts_request_indication (mac_hdr_ptr->ehdr_tlv_array->tlv [i].value [1], /* req sid	*/
																mac_hdr_ptr->ehdr_tlv_array->tlv [i].value [0], /* req size 	*/		
																mac_hdr_ptr->ehdr_tlv_array->tlv [i].type, station_upstrm_ch_id);
							}
						}
				
					op_pk_fd_get (frm_ptr, 1, &pdu_ptr);
					
					/* Process the encapsulated packet. This function will  */
					/* send the packet to the destination.					*/	
					docsis_cmts_handle_pdu (pdu_ptr, station_upstrm_ch_id);
				    }
				
				else if (mac_hdr_ptr->fc_param == DocsisC_Frame_Cntrl_Parm_Frag)
				    {
				    /* This is a data fragment.	Request size and SID are present in the frag extension header, which in OPNET 		*/
					/* is laid out just like the request extension header. Other header elements are not required in simulation.	*/
					req_size = mac_hdr_ptr->ehdr_tlv_array->tlv [0].value [0];
					station_SID = mac_hdr_ptr->ehdr_tlv_array->tlv [0].value [1];
				
				    op_pk_fd_get (frm_ptr, DOCSISC_PK_FD_INDEX_MAC_DATA, &pk_ptr);
					
					if (op_prg_odb_ltrace_active ("docsis"))
						{
						strcpy (msg0, "Received a frame with fragmented data.");
						strcpy (msg1, "Inserting the data into a resegmentation buffer.");
							
						op_prg_odb_print_minor (msg0, msg1, OPC_NIL);
						}
				
					docsis_cmts_sar_seg_handle (pk_ptr, station_upstrm_ch_id);	
				    if (req_size > 0)
						{
						/* Process the request.	*/
						docsis_cmts_request_indication (station_SID, req_size, DocsisC_EH_Type_Request, station_upstrm_ch_id);
								
						if (op_prg_odb_ltrace_active ("docsis"))
							{
							sprintf (msg0, "Extended header contains a request for %d minislots.", req_size);
							
							op_prg_odb_print_minor (msg0, OPC_NIL);
							}		
						}
				    }
				
				else if (mac_hdr_ptr->fc_param == DocsisC_Frame_Cntrl_Parm_Concat)
				    {
					if (op_prg_odb_ltrace_active ("docsis"))
						{
						strcpy (msg0, "A concantenated packet has been received.");
						op_prg_odb_print_minor (msg0,  OPC_NIL);
						}
				
					/* This packet contains a SAR segment that contains a number of MAC packets.	*/
					op_pk_fd_get (frm_ptr, 1, &pk_ptr);
				
					docsis_cmts_sar_seg_handle (pk_ptr, station_upstrm_ch_id);
				    }
				
				/* Destroy the frame only after we are done examining the header (for extended header TLVs etc.).	*/
				op_pk_destroy (frm_ptr);
				
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** state (DATA UP) exit executives **/
			FSM_STATE_EXIT_FORCED (5, "DATA UP", "docsis_cmts [DATA UP exit execs]")


			/** state (DATA UP) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "DATA UP", "IDLE", "tr_7", "docsis_cmts [DATA UP -> IDLE : default / ]")
				/*---------------------------------------------------------*/



			/** state (DATA DOWN) enter executives **/
			FSM_STATE_ENTER_FORCED (6, "DATA DOWN", state6_enter_exec, "docsis_cmts [DATA DOWN enter execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts [DATA DOWN enter execs]", state6_enter_exec)
				{
				/*****************************************************************/
				/**																**/
				/** This state is entered when data from a higher layer has 	**/
				/** been received.												**/
				/**																**/
				/** Event sequence:												**/
				/** 1. Obtain the data from a higher layer.						**/
				/**    The data is accompanied by an ICI which carries the		**/
				/**    destination address. Get the address.					**/
				/** 2. Encapsulate the data into a DOCSIS frame.				**/
				/** 3. Send the frame.											**/
				/**																**/
				/*****************************************************************/
				
				/* Get the ICI that come with this higher-layer packet.	*/
				iciptr = op_intrpt_ici ();
				
				if (iciptr == OPC_NIL)
					{
					op_sim_end ("Error in the DOCSIS CMTS model.", "No ICI was received with data from a higher layer.", OPC_NIL, OPC_NIL);
					}
				
				/* Get the destination address.	*/
				if (op_ici_attr_get (iciptr, "dest_addr", &dest_addr) == OPC_COMPCODE_FAILURE)
					{
					op_sim_end ("Unable to get destination address for outgoing frame.", OPC_NIL, OPC_NIL, OPC_NIL);
					}
				
				/* Record statistics.	*/
				op_stat_write (packet_load_handle,     1.0);
				op_stat_write (packet_sec_load_handle, 1.0);
				
				pk_size   = (double) op_pk_total_size_get (frm_ptr);
				op_stat_write (bit_load_handle,    (double) pk_size);
				op_stat_write (bit_sec_load_handle,(double) pk_size);
				
				op_pk_stamp (frm_ptr);
				
				if (op_prg_odb_ltrace_active ("docsis"))
					{
					strcpy (msg0, "This node has received data from higher layer.");
					strcpy (msg1, "Encapsulating the data and forwarding");
					strcpy (msg2, "to the transmission process.");
							
					op_prg_odb_print_minor (msg0, msg1, msg2, OPC_NIL);
					}
				
				/** Find Payload header suppression specifications.		**/
				if (dest_addr != DOCSISC_BROADCAST_ADDR)
					{
					/** This is a data packet with a unicast destination address.	**/
					
					/* The destination may be an ethernet node connected through a	*/
					/* cable modem device. Try to convert the destination address	*/
					/* to a DOCSIS layer address.									*/
					dest_docsis_addr = docsis_ethernet_to_docsis_address_convert (dest_addr);
					if (dest_docsis_addr == DOCSIS_ETH_MAP_ADDR_NULL)
						{
						/* this indicates that the destination node is a special	*/
						/* node that has DOCSIS as its MAC layer.					*/
						dest_docsis_addr = dest_addr;
						}
						
					/* Find the channel id corresponding to the SID */
					station_upstrm_ch_id = docsis_cmts_ch_from_sid (dest_docsis_addr);
					
					/*	Search the master list with SID (dest address) as the key	*/
					/*	and retrieve the value of the downstream PHS profile name	*/
					/* In the current model implementation, SID equals to the 		*/
					/* destination address, and so there is no need to search based	*/
					/* on dest. address, but we can search using SID.				*/
					tmp_phs_profile_name_ptr = docsis_cmts_phs_profile_entry_from_sid (dest_docsis_addr, station_upstrm_ch_id);
					
					
					/* Encapsulate, perform PHS and send the packet	*/				
					docsis_msg_send_data (frm_ptr, tx_controller_phandle, dest_docsis_addr, cmts_address, tmp_phs_profile_name_ptr,
						DOCSISC_CH_ID_UNUSED, upstrm_ch_sv_arr[station_upstrm_ch_id].dnstrm_ch_id);
				
					}
				else
					{
					/* The destination address is broadcast. PHS should not be performed.	*/
					/* Also, multiple copies of the frame need to be transmitted - one on	*/
					/* each downstream channel.												*/
					
					/* Set profile name to OPC_NIL.	*/
					tmp_phs_profile_name_ptr = OPC_NIL;
					
					dest_docsis_addr = DOCSISC_BROADCAST_ADDR;
					
					for (i = 0; i < num_dnstream_channels; i++)
						{
						/* Make a copy of the frame */
						copy_frm_ptr = op_pk_copy(frm_ptr);
						
						/* Encapsulate, perform PHS and send the packet	*/				
						docsis_msg_send_data (copy_frm_ptr, tx_controller_phandle, dest_docsis_addr, cmts_address, tmp_phs_profile_name_ptr,
							DOCSISC_CH_ID_UNUSED, i);
				
						}
						op_pk_destroy (frm_ptr);
					}
				
				
				}
				FSM_PROFILE_SECTION_OUT (state6_enter_exec)

			/** state (DATA DOWN) exit executives **/
			FSM_STATE_EXIT_FORCED (6, "DATA DOWN", "docsis_cmts [DATA DOWN exit execs]")


			/** state (DATA DOWN) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "DATA DOWN", "IDLE", "tr_16_0", "docsis_cmts [DATA DOWN -> IDLE : default / ]")
				/*---------------------------------------------------------*/



			/** state (MAP SEND) enter executives **/
			FSM_STATE_ENTER_FORCED (7, "MAP SEND", state7_enter_exec, "docsis_cmts [MAP SEND enter execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts [MAP SEND enter execs]", state7_enter_exec)
				{
				/*****************************************************************/
				/**																**/
				/** This state is entered when a self interrupt to send a MAP	**/
				/** message is received. The MAP message is sent for the 		**/
				/** upstream channel whose identifier is set before entering 	**/
				/** this state. It also schedules a self interrupt to send the  **/
				/** next MAP messaage for this upstream channel					**/ 
				/**																**/
				/*****************************************************************/
				
				/* Record the current time.	*/
				time_now = op_sim_time ();
				
				/* Delete expired entries from the MAP.	*/
				docsis_cmts_ie_list_clean (station_upstrm_ch_id);
				
				/* Calculate the number of slots in a MAP.	*/
				map_slots = docsis_lev_time_to_slots (upstrm_ch_sv_arr[station_upstrm_ch_id].map_constant_time, station_upstrm_ch_id);
				
				map_full = OPC_FALSE;
				
				/* Allocate memory and initialize scheduler information.	*/
				ld_ptr = docsis_lev_data_mem_alloc (upstrm_ch_sv_arr[station_upstrm_ch_id].request_list, DOCSISC_PRIORITY_NUMBER, upstrm_ch_sv_arr[station_upstrm_ch_id].map_end_time,
							DOCSISC_MAX_MAP_IES, map_slots, upstrm_ch_sv_arr[station_upstrm_ch_id].map_constant_time,
							(upstrm_ch_sv_arr[station_upstrm_ch_id].map_constant_time_used) ? upstrm_ch_sv_arr[station_upstrm_ch_id].map_constant_time:0.0, 
							upstrm_ch_sv_arr[station_upstrm_ch_id].last_ack_time);
				
				/* Write the stats for the Request Queue */
				op_stat_write (upstrm_ch_stat_arr[station_upstrm_ch_id].num_requests_shandle, ld_ptr->num_requests);    
				for (i = 0; i < DOCSISC_PRIORITY_NUMBER; i++)
					{
					op_stat_write (upstrm_ch_stat_arr[station_upstrm_ch_id].num_requests_shandle_n[i], (double) op_prg_list_size (ld_ptr->list_ptr[i]));
					}
				
				if (op_prg_odb_ltrace_active ("docsis_map"))
					{
					strcpy (msg0, "The CMTS process is creating a new MAP.");
							
					op_prg_odb_print_major (msg0, OPC_NIL);
					}
				
				
				/** Add contention slots to the MAP.	**/
				docsis_lev_ie_request_prim (ld_ptr, DOCSISC_BROADCAST_SID, upstrm_ch_sv_arr[station_upstrm_ch_id].num_contention_slots, station_upstrm_ch_id);
				
				if (op_prg_odb_ltrace_active ("docsis_map"))
					{
					sprintf (msg0, "Added %d slots for contention.", upstrm_ch_sv_arr[station_upstrm_ch_id].num_contention_slots);
							
					op_prg_odb_print_minor (msg0, OPC_NIL);
					}
				
				
				/** Add system maintenance slots to the MAP.	**/
				if (docsis_lev_complete (ld_ptr, OPC_FALSE, upstrm_ch_sv_arr[station_upstrm_ch_id].num_contention_slots) == OPC_FALSE)
					{
					/** The MAP is not full. New slots can be added.	**/
					docsis_lev_sys_grant (ld_ptr, station_upstrm_ch_id);
					}
				else
					{
					/** The MAP is full.	**/
					if (op_prg_odb_ltrace_active ("docsis_map"))
						{
						strcpy (msg0, "MAP has no more available slots");
						docsis_lev_complete_cause (ld_ptr, OPC_FALSE, msg1);
						sprintf (msg2, "cause: %s,", msg1); 
							 
						op_prg_odb_print_minor (msg0, msg2, OPC_NIL);
						}
					
					/* Write a log message.	*/
					docsis_log_map_full_many_cont_slots ();
					
					map_full = OPC_TRUE;
					}
				
				
				/** Add USG slots to the MAP.	**/
				if ((map_full == OPC_FALSE) && (docsis_lev_complete (ld_ptr, OPC_FALSE, upstrm_ch_sv_arr[station_upstrm_ch_id].num_contention_slots) == OPC_FALSE))
					{
					/** The MAP is not full, unsolicited grant slots can be added.	**/
					docsis_lev_UG_grant (ld_ptr, station_upstrm_ch_id);
					}
				else
					{
					/** The MAP is full.	**/
					if ((map_full == OPC_FALSE) && op_prg_odb_ltrace_active ("docsis_map"))
						{
						strcpy (msg0, "MAP has no more available slots");
						docsis_lev_complete_cause (ld_ptr, OPC_FALSE, msg1);
						sprintf (msg2, "cause: %s,", msg1); 
							 
						op_prg_odb_print_minor (msg0, msg2, OPC_NIL);
						}
						
					map_full = OPC_TRUE;
					}
				
					
				if ((map_full == OPC_FALSE) && (docsis_lev_complete (ld_ptr, OPC_FALSE, upstrm_ch_sv_arr[station_upstrm_ch_id].num_contention_slots) == OPC_FALSE))
					{
					/** There are still some slots left in the MAP.	**/
					
					/* Add grants for real-time polling service.	*/
					docsis_lev_RTP_grant (ld_ptr, station_upstrm_ch_id);
					}
				else
					{
					/** The MAP is full.	**/
					if ((map_full == OPC_FALSE) && op_prg_odb_ltrace_active ("docsis_map"))
						{
						strcpy (msg0, "MAP has no more available slots");
						docsis_lev_complete_cause (ld_ptr, OPC_FALSE, msg1);
						sprintf (msg2, "cause: %s,", msg1); 
							 
						op_prg_odb_print_minor (msg0, msg2, OPC_NIL);
						}
						
					/* Write a log message.	*/
					docsis_log_map_full_no_grants ();
					
					map_full = OPC_TRUE;
					}
				
				
				if ((map_full == OPC_FALSE) && (docsis_lev_complete (ld_ptr, OPC_FALSE, upstrm_ch_sv_arr[station_upstrm_ch_id].num_contention_slots) == OPC_FALSE))
					{
					/** There are still soem slots left in the MAP.	**/
					
					/* Add best effort slots.	*/
					docsis_lev_best_effort_grant (ld_ptr, station_upstrm_ch_id);
					}
				else
					{
					/* Write a log message.	*/
					docsis_log_map_full_no_grants ();
				
					if ((map_full == OPC_FALSE) && op_prg_odb_ltrace_active ("docsis_map"))
						{
						strcpy (msg0, "MAP has no more available slots");
						docsis_lev_complete_cause (ld_ptr, OPC_FALSE, msg1);
						sprintf (msg2, "cause: %s,", msg1); 
							 
						op_prg_odb_print_minor (msg0, msg2, OPC_NIL);
						}
					
					map_full = OPC_TRUE;
					}
				
				if ((upstrm_ch_sv_arr[station_upstrm_ch_id].map_constant_time_used) && (map_full == OPC_FALSE))
					{
					/** The MAP has a fixed size.	**/
					
					/** Add more requests slots.	**/	    
					pad_slots = map_slots - ld_ptr->num_slots;
					
					if (pad_slots > 0)
						{
						/** Some slots can still be added.	**/
						/** Add the slots to the MAP.		**/
						docsis_lev_ie_request_prim (ld_ptr, DOCSISC_BROADCAST_SID, pad_slots, station_upstrm_ch_id);
						}
					}
				
				/* Write statistics.	*/
				docsis_lev_stats_write (ld_ptr, time_now, station_upstrm_ch_id);
				
				upstrm_ch_sv_arr[station_upstrm_ch_id].last_map_time = time_now;
				upstrm_ch_sv_arr[station_upstrm_ch_id].last_ack_time = ld_ptr->last_ack;
				
				/* Print a diagnostic message if tracing is on. 			*/
				if (op_prg_odb_ltrace_active ("docsis_cmts") || op_prg_odb_ltrace_active ("docsis"))
					{
					op_prg_odb_print_major ("Sending MAP.", OPC_NIL);
					}
				
				if (op_prg_odb_ltrace_active ("docsis_map"))
					{
					/* Print the MAP.	*/
					docsis_cmts_write_map (station_upstrm_ch_id);
					}
				
				/* Send the map packet	*/
				pk_size = docsis_cmts_send_map (tx_controller_phandle, cmts_address, ld_ptr,
					station_upstrm_ch_id, upstrm_ch_sv_arr[station_upstrm_ch_id].dnstrm_ch_id);
				
				
				/* Record statistics.	*/
				op_stat_write (upstrm_ch_stat_arr[station_upstrm_ch_id].mgmt_packet_load_handle, 1.0);
				op_stat_write (upstrm_ch_stat_arr[station_upstrm_ch_id].mgmt_packet_sec_load_handle,1.0);
				op_stat_write (upstrm_ch_stat_arr[station_upstrm_ch_id].mgmt_bit_load_handle,(double) pk_size);
				op_stat_write (upstrm_ch_stat_arr[station_upstrm_ch_id].mgmt_bit_sec_load_handle,(double) pk_size);
				
				/* Delete memory allocated to create MAP.	*/
				docsis_lev_mem_dealloc (ld_ptr, station_upstrm_ch_id);
				
				/* Schedule next MAP.	*/
				docsis_cmts_schedule_next_map (station_upstrm_ch_id);
				}
				FSM_PROFILE_SECTION_OUT (state7_enter_exec)

			/** state (MAP SEND) exit executives **/
			FSM_STATE_EXIT_FORCED (7, "MAP SEND", "docsis_cmts [MAP SEND exit execs]")


			/** state (MAP SEND) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "MAP SEND", "IDLE", "tr_11", "docsis_cmts [MAP SEND -> IDLE : default / ]")
				/*---------------------------------------------------------*/



			/** state (SYNC SEND) enter executives **/
			FSM_STATE_ENTER_FORCED (8, "SYNC SEND", state8_enter_exec, "docsis_cmts [SYNC SEND enter execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts [SYNC SEND enter execs]", state8_enter_exec)
				{
				/*****************************************************************/
				/**																**/
				/** This state is entered when a self interrupt to send a SYNC	**/
				/** message has been received. The SYNC message is sent and		**/
				/** a self interrupt to send the next message is scheduled.		**/ 
				/**																**/
				/*****************************************************************/
				
				/* Send sync message on each downstream channel	*/
				for (i = 0; i < num_dnstream_channels; i++)
					{
					pk_size = docsis_cmts_send_sync (tx_controller_phandle, DOCSISC_BROADCAST_ADDR, i);
					}
				
				for (i = 0; i < num_upstream_channels; i++)
					{
					/* Record statistics.	*/
					op_stat_write (upstrm_ch_stat_arr[i].mgmt_packet_load_handle,1.0);
					op_stat_write (upstrm_ch_stat_arr[i].mgmt_packet_sec_load_handle, 1.0);
					op_stat_write (upstrm_ch_stat_arr[i].mgmt_bit_load_handle,(double) pk_size);
					op_stat_write (upstrm_ch_stat_arr[i].mgmt_bit_sec_load_handle,(double) pk_size);	
					}
				
				/* Schedule next SYNC.	*/
				op_intrpt_schedule_self (op_sim_time () + SYNC_interval, SEND_SYNC_CODE);
				
				/* Print a diagnostic message if tracing is on. 			*/
				if (op_prg_odb_ltrace_active ("docsis_cm") || op_prg_odb_ltrace_active ("docsis")
					 || op_prg_odb_ltrace_active ("docsis_control_data"))
					{
					op_prg_odb_print_major ("Broadcasting SYNC message on all Downstream Channels", OPC_NIL);
					}
				}
				FSM_PROFILE_SECTION_OUT (state8_enter_exec)

			/** state (SYNC SEND) exit executives **/
			FSM_STATE_EXIT_FORCED (8, "SYNC SEND", "docsis_cmts [SYNC SEND exit execs]")


			/** state (SYNC SEND) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "SYNC SEND", "IDLE", "tr_18", "docsis_cmts [SYNC SEND -> IDLE : default / ]")
				/*---------------------------------------------------------*/



			/** state (AUTO ADDR) enter executives **/
			FSM_STATE_ENTER_UNFORCED (9, "AUTO ADDR", state9_enter_exec, "docsis_cmts [AUTO ADDR enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (19,"docsis_cmts")


			/** state (AUTO ADDR) exit executives **/
			FSM_STATE_EXIT_UNFORCED (9, "AUTO ADDR", "docsis_cmts [AUTO ADDR exit execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts [AUTO ADDR exit execs]", state9_exit_exec)
				{
				/* Obtain the address assigned to this node as it might		*/
				/* have changes during auto-addressing.						*/
				op_ima_obj_attr_get (params_attr_objid, "Address", &cmts_address);
				
				/* Register station's MAC address into model-wide 			*/
				/* registery, since the address assignment is final now.	*/
				oms_pr_attr_set (own_process_record_handle,
					"address",	OMSC_PR_INT64,	(OpT_Int64) cmts_address,
					OPC_NIL);
				
				/* Print a diagnostic message if tracing is on. 			*/
				if (op_prg_odb_ltrace_active ("docsis_cm") || op_prg_odb_ltrace_active ("docsis")
					 || op_prg_odb_ltrace_active ("docsis_control_data"))
					{
					op_prg_odb_print_major ("This node is connected to a bus", 
											"Completing initialization process",
											"Broadcasting SYNC message",
											"Broadcasting UCD message",
											 OPC_NIL);
					}
				
				/* Schedule an interrupt to signify the end of ranging.	*/
				op_intrpt_schedule_self (op_sim_time () + ranging_time, RNG_DONE_CODE);
				}
				FSM_PROFILE_SECTION_OUT (state9_exit_exec)


			/** state (AUTO ADDR) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, send_sync; send_ucd;, "default", "send_sync; send_ucd", "AUTO ADDR", "RANGING", "tr_97", "docsis_cmts [AUTO ADDR -> RANGING : default / send_sync; send_ucd]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"docsis_cmts")
		}
	}




void
_op_docsis_cmts_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_docsis_cmts_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		int i;
		/* print state variables.	*/
		
		/* Time interval [sec] between subsequent sync 		 */
		/* messages sent from the CMTS to the CM stations */
		printf 	("SYNC Interval: %f\n", SYNC_interval);
		
		/* One-way propagation time [sec] to the farthest CM station. */
		printf 	("Max. One-way Prop. Delay: %f\t", max_prop_delay);
		
		for (i = 0; i < num_dnstream_channels; i++)
			{
			/* Time needed to send out a frame from this CMTS.	 */
			printf 	("Interleave Delay on Downstream %d: %f\n", i, dnstrm_ch_sv_arr[i].dnstrm_latency);
			
			/* Downstream data rate.	 */
			printf 	("Data Rate on Downstream %d: %10.2f\n", i,dnstrm_ch_sv_arr[i].dnstrm_data_rate);
			}
		
		/* The end of ranging.	*/
		printf 	("Ranging Time: %f\t\t\t", ranging_time);
		
		
		/*CMTS Address */
		printf	("CMTS Address: %d\n", 	cmts_address);
		
		
		for (i = 0; i < num_upstream_channels; i++)
			{
			/* Time interval [sec] between subsequent UCD  	 */
			/* messages sent from the CMTS to CM stations 	  */
			printf 	("UCD Interval for channel %d: %f\t\t\t", i, upstrm_ch_sv_arr[i].UCD_interval);
			
			/* Upstream data rate.	 */
			printf 	("Upstream Data Rate for channel %d: %10.2f\t\t",i,	(upstrm_ch_sv_arr[i].ucd_ptr)->cmts_rx_data_rate);
		
			/* Time duration of a single slot */
			printf 	("Slot Time for channel %d: %f\t\t\t", i, upstrm_ch_sv_arr[i].slot_time);
		
			
			/* Total number of CMs who have been assigned this channel. */
			printf 	("Number of CMs assigned channel %d: %d\n",i, upstrm_ch_sv_arr[i].num_stations);
		
			/*	MAP Parameters	*/		 
			if (op_prg_odb_ltrace_active ("docsis_map"))
				{
				docsis_cmts_write_map(i);
				}
		
			/* Master List	*/
			if (op_prg_odb_ltrace_active ("cmts_master"))
				{
				docsis_log_cmts_master_list_print (upstrm_ch_sv_arr[i].master_lptr);
				}
		
			}
		
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_docsis_cmts_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_docsis_cmts_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_docsis_cmts_svar function. */
#undef SYNC_interval
#undef max_prop_delay
#undef ranging_time
#undef cmts_address
#undef num_dnstream_channels
#undef dnstrm_ch_sv_arr
#undef num_upstream_channels
#undef upstrm_ch_sv_arr
#undef ch_sid_mpg_lptr
#undef list_dirty
#undef sim_efficiency
#undef mod_objid
#undef params_attr_objid
#undef oms_aa_handle
#undef own_process_record_handle
#undef tx_controller_phandle
#undef upstrm_ch_stat_arr
#undef global_ete_handle
#undef packet_load_handle
#undef bit_load_handle
#undef packet_sec_load_handle
#undef bit_sec_load_handle
#undef ch_assgn_mode

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_docsis_cmts_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_docsis_cmts_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (docsis_cmts)",
		sizeof (docsis_cmts_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_docsis_cmts_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	docsis_cmts_state * ptr;
	FIN_MT (_op_docsis_cmts_alloc (obtype))

	ptr = (docsis_cmts_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "docsis_cmts [INIT enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_docsis_cmts_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	docsis_cmts_state		*prs_ptr;

	FIN_MT (_op_docsis_cmts_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (docsis_cmts_state *)gen_ptr;

	if (strcmp ("SYNC_interval" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->SYNC_interval);
		FOUT
		}
	if (strcmp ("max_prop_delay" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->max_prop_delay);
		FOUT
		}
	if (strcmp ("ranging_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ranging_time);
		FOUT
		}
	if (strcmp ("cmts_address" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cmts_address);
		FOUT
		}
	if (strcmp ("num_dnstream_channels" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->num_dnstream_channels);
		FOUT
		}
	if (strcmp ("dnstrm_ch_sv_arr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->dnstrm_ch_sv_arr);
		FOUT
		}
	if (strcmp ("num_upstream_channels" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->num_upstream_channels);
		FOUT
		}
	if (strcmp ("upstrm_ch_sv_arr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->upstrm_ch_sv_arr);
		FOUT
		}
	if (strcmp ("ch_sid_mpg_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ch_sid_mpg_lptr);
		FOUT
		}
	if (strcmp ("list_dirty" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->list_dirty);
		FOUT
		}
	if (strcmp ("sim_efficiency" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sim_efficiency);
		FOUT
		}
	if (strcmp ("mod_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->mod_objid);
		FOUT
		}
	if (strcmp ("params_attr_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->params_attr_objid);
		FOUT
		}
	if (strcmp ("oms_aa_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->oms_aa_handle);
		FOUT
		}
	if (strcmp ("own_process_record_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_process_record_handle);
		FOUT
		}
	if (strcmp ("tx_controller_phandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tx_controller_phandle);
		FOUT
		}
	if (strcmp ("upstrm_ch_stat_arr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->upstrm_ch_stat_arr);
		FOUT
		}
	if (strcmp ("global_ete_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_ete_handle);
		FOUT
		}
	if (strcmp ("packet_load_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->packet_load_handle);
		FOUT
		}
	if (strcmp ("bit_load_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bit_load_handle);
		FOUT
		}
	if (strcmp ("packet_sec_load_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->packet_sec_load_handle);
		FOUT
		}
	if (strcmp ("bit_sec_load_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bit_sec_load_handle);
		FOUT
		}
	if (strcmp ("ch_assgn_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ch_assgn_mode);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

