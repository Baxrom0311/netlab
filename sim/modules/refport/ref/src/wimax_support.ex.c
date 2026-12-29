/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/wimax/wimax_support.ex.c (286070 bytes, 7468 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for wimax_attribute_definer.
 */
/** Wimax Model Suite support package  **/

/****************************************/
/*      Copyright (c) 1987-2008       */
/*      by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/
#include <string.h>

#include <opnet.h> 
#include <oms_pr.h>
#include <string.h>
#include <wimax_support.h>
#include "oms_data_def.h"
#include "wimax_notif_log_support.h"
#include "bridge_header.h"
#include <harq_support.h>

/* Global variables.	*/
Cmohandle	wimax_catmem_handle  		= OPC_NIL;
int			global_efficiency_level 	= 0; 
int			class_global_counter		= 0;

/* Defined in wimax_bs_scheduler_support */
extern Pmohandle 	bw_request_q_element_pmh;
extern Pmohandle 	burst_alloc_info_field_pmh;

Pmohandle 	mac_header_field_pmh;
Boolean 	mac_header_field_pool_memory_ready_flag = OPC_FALSE;

/* Stat handlers for global WiMAX statistics.			*/
Stathandle	wimax_global_load_bps_stathdl;
Stathandle	wimax_global_load_pps_stathdl;
Stathandle	wimax_global_throughput_bps_stathdl;
Stathandle	wimax_global_throughput_pps_stathdl;
Stathandle	wimax_global_end_to_end_delay_stathdl;

/* Flag to initialize the global stat handlers.			*/
Boolean 	wimax_global_stats_ready = OPC_FALSE;

const char	*wimax_sched_type_name [] = { "UGS", "rtPS", "nrtPS", "BE", "ertPS" };

/* Modulation and coding globals */
extern WimaxT_Modulation_Info global_mod_info_ptr [];
extern WimaxT_Coding_Info global_coding_info_ptr [];

/* Local functions prototypes. */

/* Function prototypes.						*/
static void		wimax_support_mac_load_stat_update (WimaxT_Shaper_Queue_Elem* sq_elem_ptr, Packet* pkptr);
static void		wimax_support_mac_pk_in_queue_insert (Packet* pkptr,  WimaxT_Shaper_Queue_Elem* sq_elem_ptr, 
													WimaxT_Service_Flow* service_flow_ptr,
													WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_Contention_Params* contention_ptr);
static void		wimax_support_mac_traffic_dropped_stat_update (WimaxT_Shaper_Queue_Elem* sq_elem_ptr, Packet* pkptr, WimaxT_Data_Plane_Config* data_plane_config_ptr);
static void		wimax_support_mac_pk_in_queue_efficiency_off (Packet* pkptr, WimaxT_Shaper_Queue_Elem* sq_elem_ptr, WimaxT_Service_Flow* service_flow_ptr);
static void		wimax_support_mac_pk_in_queue_efficiency_on (Packet* pkptr, WimaxT_Shaper_Queue_Elem* sq_elem_ptr, WimaxT_Service_Flow* service_flow_ptr, 
													WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_Contention_Params* contention_ptr);


static WimaxT_UGS_Service_State*	wimax_support_mac_ugs_state_create (Packet* pkptr, WimaxT_Shaper_Queue_Elem* sq_elem_ptr, Objid dest_module_objid, int dest_instrm_index, WimaxT_Data_Plane_Config* data_plane_info_ptr);
static WimaxT_BR_Service_State*		wimax_support_mac_br_state_create (Packet* pkptr, WimaxT_Bw_Req_Queue* bw_req_queue_ptr,
													Objid dest_module_objid, int dest_instrm_index, WimaxT_Scheduling_Type	scheduling_type, 
													double inter_poll_time, WimaxT_Contention_Params* contention_ptr);

static void								wimax_support_bs_control_sched_ps_q_destroy (WimaxT_Bs_Scheduler_Handle* sched_hdlptr, int conn_id);
static void								wimax_support_bs_control_sched_be_q_destroy (WimaxT_Bs_Scheduler_Handle* sched_hdlptr, int conn_id);
static WimaxT_Polling_Service_Queue* 	wimax_support_bs_control_sched_poll_serv_q_remove_by_conn_id (WimaxT_Bs_Scheduler_Handle* sched_hdlptr, int conn_id);
static WimaxT_Best_Effort_Queue* 		wimax_support_bs_control_sched_be_serv_q_remove_by_conn_id (WimaxT_Bs_Scheduler_Handle* sched_hdlptr, int conn_id);
static void								wimax_support_bs_control_sched_bwr_remove_from_staging_buffer (WimaxT_Bs_Scheduler_Handle* sched_ptr, int conn_id);

static void								wimax_support_bw_req_queue_create (WimaxT_Shaper_Queue_Elem* sq_elem_ptr);
static WimaxT_Bw_Req_Queue*				wimax_support_bw_req_queue_get (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_CID cid);
static WimaxT_Bw_Req_Conn_Requirements*	wimax_support_bw_req_requirements_get (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_CID cid);

static void								wimax_support_be_bw_request_sched_conn_insert (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_Shaper_Queue_Elem* sq_elem_ptr);
static void								wimax_support_be_bw_request_sched_conn_remove (WimaxT_Data_Plane_Config* data_plane_config_ptr,WimaxT_CID cid);
static WimaxT_Polling_Service_Queue* 	wimax_support_bs_control_sched_poll_serv_q_access_by_conn_id (WimaxT_Bs_Scheduler_Handle* sched_hdlptr, int	conn_id);
static WimaxT_Best_Effort_Queue* 		wimax_support_bs_control_sched_be_serv_q_access_by_conn_id (WimaxT_Bs_Scheduler_Handle* sched_hdlptr, int conn_id);


EXTERN_C_BEGIN
static void		wimax_support_mac_ugs_next (void* state_ptr, int PRG_ARG_UNUSED (code));
static void		wimax_support_mac_br_next (void* state_ptr, int PRG_ARG_UNUSED (code));
EXTERN_C_END
	

Prohandle
wimax_support_prohandle_from_mac_find (WimaxT_MAC_Address mac_address)
	{
	List*				temp_proc_handle_lptr = OPC_NIL; 
	OmsT_Pr_Handle		oms_proc_handle; 
	Prohandle 			mac_proc_handle; 
	/* Starting from the MAC address, this function retrieves */
	/* the process handle of the Wimax MAC process that has   */
	/* the given MAC address. 								  */
	/* The process handle discovery is needed for direct      */
	/* delivery of messages between Wimax MAC modules.  	  */
	/* To find the process handle from the MAC address, this  */
	/* function does a lookup in the global registry after    */
	/* each MAC process registered there with its MAC address.*/
	FIN_MT (wimax_support_prohandle_from_mac_find ()); 
	
	temp_proc_handle_lptr = op_prg_list_create (); 
	
	oms_pr_process_discover (OPC_OBJID_INVALID, temp_proc_handle_lptr, 
		"protocol", 	OMSC_PR_STRING, 	"mac", 
		"mac_type", 	OMSC_PR_STRING, 	"wimax_mac", 
		"address", 		OMSC_PR_INT64,		mac_address); 
	
	if (op_prg_list_size (temp_proc_handle_lptr) > 0)
		{
		/* Get the process handle */
		oms_proc_handle = (OmsT_Pr_Handle) op_prg_list_access (temp_proc_handle_lptr, OPC_LISTPOS_HEAD); 		
		
		oms_pr_attr_get (oms_proc_handle, "process handle", OMSC_PR_PROHANDLE, &mac_proc_handle); 
		op_prg_mem_free (temp_proc_handle_lptr); 
		}
	
	/* Return the process handle. The client context */
	/* should check the validity of this handle.     */
	FRET (mac_proc_handle);
	}


Objid
wimax_support_module_objid_from_mac_find (WimaxT_MAC_Address mac_address)
	{
	List*				temp_proc_handle_lptr = OPC_NIL; 
	OmsT_Pr_Handle		oms_proc_handle; 
	Objid			    mac_module_objid = OPC_OBJID_INVALID;
	
	/* Starting from the MAC address, this function retrieves */
	/* the process handle of the Wimax MAC process that has   */
	/* the given MAC address. 								  */
	/* The process handle discovery is needed for direct      */
	/* delivery of messages between Wimax MAC modules.  	  */
	/* To find the process handle from the MAC address, this  */
	/* function does a lookup in the global registry after    */
	/* each MAC process registered there with its MAC address.*/
	FIN_MT (wimax_support_prohandle_from_mac_find ()); 
	
	temp_proc_handle_lptr = op_prg_list_create (); 
	
	oms_pr_process_discover (OPC_OBJID_INVALID, temp_proc_handle_lptr, 
		"protocol", 	OMSC_PR_STRING, 	"mac", 
		"mac_type", 	OMSC_PR_STRING, 	"wimax_mac", 
		"address", 		OMSC_PR_INT64,		mac_address, OPC_NIL); 
	
	if (op_prg_list_size (temp_proc_handle_lptr) == 1)
		{
		/* Get the process handle */
		oms_proc_handle = (OmsT_Pr_Handle) op_prg_list_access (temp_proc_handle_lptr, OPC_LISTPOS_HEAD); 		
		oms_pr_attr_get (oms_proc_handle, "module objid", OMSC_PR_OBJID, &mac_module_objid); 
		}
	op_prg_mem_free (temp_proc_handle_lptr); 
		
	/* Return the process handle. The client context */
	/* should check the validity of this handle.     */
	FRET (mac_module_objid);
	}

WimaxT_MAC_Address
wimax_support_mac_addr_from_module_objid_find (Objid incoming_mac_module_objid)
	{
	List				temp_proc_handle; 
	OmsT_Pr_Handle		oms_proc_handle; 
	WimaxT_MAC_Address	mac_address = -1;
	
	/* This is a reverse function as the one above.						*/
	/* starting from the module object ID, it finds the MAC address.	*/
	FIN_MT (wimax_support_mac_addr_from_module_objid_find ()); 
	
	op_prg_list_init (&temp_proc_handle); 
	
	oms_pr_process_discover (OPC_OBJID_INVALID, &temp_proc_handle, 
		"protocol", 	OMSC_PR_STRING, 	"mac", 
		"mac_type", 	OMSC_PR_STRING, 	"wimax_mac",
		"module objid", OMSC_PR_OBJID,		incoming_mac_module_objid, OPC_NIL); 
	
	if (op_prg_list_size (&temp_proc_handle) == 1)
		{
		/* Get the process handle */
		oms_proc_handle = (OmsT_Pr_Handle) op_prg_list_remove (&temp_proc_handle, OPC_LISTPOS_HEAD); 		
		oms_pr_attr_get (oms_proc_handle, "address", OMSC_PR_INT64, &mac_address);
		}

	FRET (mac_address);
	}

WimaxT_Classifier_Set*
wimax_support_classifier_set_create (void)
	{
	WimaxT_Classifier_Set*		classif_set_ptr = OPC_NIL; 
	
	/* Create a classifier set. */
	FIN_MT (wimax_support_classifier_set_create()); 
	
	classif_set_ptr = (WimaxT_Classifier_Set*) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_Classifier_Set)); 
	
	classif_set_ptr->service_class_lptr = op_prg_list_create (); 	
	
	classif_set_ptr->to_cid_htbl_ptr  	= prg_bin_hash_table_create (6, sizeof(WimaxT_Classifier_Hash_Key)); 	
	FRET (classif_set_ptr); 
	}


WimaxT_Classifier_Info*
wimax_support_classifier_info_create (Objid ith_row_objid)
	{
	WimaxT_Classifier_Info*		classifier_info_ptr = OPC_NIL; 
	char						value_str [256]; 
	int							value_int = -1; 
	Objid						match_cattr_objid, match_objid; 
	WimaxT_Service_Class*		service_class_ptr = OPC_NIL; 
		
	/* Function that creates a per-classifier structure. It   */
	/* fills in the structure with information parsed from    */
	/* a row of the Classifiers Definition compound attribute.*/
	FIN (wimax_support_classifier_info_create (classifier_row_objid)); 
	
	/* Allocate */
	classifier_info_ptr = (WimaxT_Classifier_Info*) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_Classifier_Info)); 
	
	/* Parse and fill in */
	op_ima_obj_attr_get_objid (ith_row_objid, "Traffic Characteristics", &match_cattr_objid); 
	match_objid = op_topo_child (match_cattr_objid, OPC_OBJTYPE_GENERIC, 0); 
	
	op_ima_obj_attr_get_int32 (match_objid, "Match Property", &value_int);
	classifier_info_ptr->match_info.match_criterion = (WimaxT_Matching_Criterion) value_int;
	
	op_ima_obj_attr_get_int32 (match_objid, "Match Condition", &value_int);
	classifier_info_ptr->match_info.match_operator = (WimaxT_Matching_Operator) value_int; 
	
	op_ima_obj_attr_get_str (match_objid, "Match Value", 256, value_str); 

	/* if value is ANY, store OPC_NIL 	*/
   	if (strcmp (value_str, "-1") == 0)
		classifier_info_ptr->match_info.match_value = OPC_NIL;
	else
		classifier_info_ptr->match_info.match_value = prg_string_copy (value_str);

	/* Parse and fill in the class name */
	op_ima_obj_attr_get_str (ith_row_objid, "Service Class Name", 256, value_str); 
		
	/* We need to check if the Service Class Name refers */
	/* to a service flow defined on the WiMAX central    */
	/* node. If not, write a log to inform the user.     */
	service_class_ptr = (WimaxT_Service_Class*) oms_data_def_entry_access ("Wimax Service Class", 
		value_str); 
	/* No service class with the name specified against "Service Class Name" */
	/* on this classifier definition has been found in the Wimax Config node.*/
	if (service_class_ptr == OPC_NIL)
		{
		/* Alert the user of missing service class definition */
		wimax_undefined_service_class_name_log_write (value_str, "classifier"); 
		
		/* No need to continue here. De-allocate and return NIL */
		op_prg_mem_free (classifier_info_ptr); 
		FRET (OPC_NIL); 
		}
	
	/* If service class name is DEFAULT, store it as default	*/
	if (strcmp (value_str, "Default") == 0)
		{
		classifier_info_ptr->service_class_name = prg_string_copy (WIMAX_SERVICE_CLASS_DEFAULT);
		classifier_info_ptr->class_id			= -1;
		}
	else
		{
		classifier_info_ptr->service_class_name = prg_string_copy (value_str); 
		classifier_info_ptr->class_id			= service_class_ptr->class_id;
		}

	FRET (classifier_info_ptr); 
	}


WimaxT_Classifier_Info*
wimax_support_default_classifier_info_create (void)
	{
	WimaxT_Classifier_Info*		classifier_info_ptr = OPC_NIL; 
	
	/* Function that creates the default classifier.       */
	/* This classifier is a catch-all for higher-layer     */
	/* packets that have not matched any other classifier. */
	FIN_MT (wimax_support_default_classifier_info_create (void)); 
	
	/* Allocate */
	classifier_info_ptr = (WimaxT_Classifier_Info*) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_Classifier_Info)); 
	
	/* The default classifier's distinguishing feature   */
	/* is the "match all" criterion. 					 */
	classifier_info_ptr->match_info.match_criterion = WimaxC_MatchAll; 
	
	/* Following members value is irrelevant, but assign */
	/* a value for the sake of initialization. 		     */
	classifier_info_ptr->match_info.match_operator = WimaxC_Equals;
	classifier_info_ptr->match_info.match_value = OPC_NIL;
	
	classifier_info_ptr->service_class_name = prg_string_copy (WIMAX_SERVICE_CLASS_DEFAULT); 
	classifier_info_ptr->class_id			= -1;
	
	FRET (classifier_info_ptr);
	}

WimaxT_Multiplexer*
wimax_support_multiplexer_create (double  be_bw_request_delay, const WimaxT_Phy_Profile* phy_profile_ptr)
	{
	WimaxT_Multiplexer*  mux_ptr = OPC_NIL; 
	
	FIN_MT (wimax_support_multiplexer_create ()); 
	
	mux_ptr = (WimaxT_Multiplexer*) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_Multiplexer)); 

	/* Create the hash table that will contain the mux elements.	*/
	/* The number of elements in the hash table is 64 then specify	*/
	/* its base 2 log (6). Hash key wil be the CID, then the key	*/
	/* size is sizeof(int).											*/
	mux_ptr->per_cid_index_hashtbl_ptr = prg_bin_hash_table_create (6, sizeof(int)); 
	mux_ptr->shaper_queue_elems_lptr = op_prg_list_create (); 
	
	/* Normally, the queues for bandwidth requests are set up    */
	/* inside the shaper queue elements of the multiplexer on    */
	/* the SS MAC (the BS MAC need not establish any bandwidth   */
	/* requests queues). However, all the BE flows will share    */
	/* one and the same bandwidth request queue. This bw. req.   */
	/* queue that is common to all bandwidth requests is best    */
	/* kept outside the per-connection shaper-queue elements,    */
	/* in the common memory area of the multiplexer. 		     */
	/* At this point, we allocate this common queue. We know     */
	/* there will be at least one BE connection to use this      */
	/* queue, because each MAC is forced to define one default   */
	/* connection to capture traffic not matching any classifier.*/
	/* This is used for SC and OFDMA efficiency less than PHY    */
	/* Otherwise we use separate queues for each BE CID          */
	
	if (global_efficiency_on || global_efficiency_frame || phy_profile_ptr->type == WimaxC_SC)
		{
		mux_ptr->be_common_bw_req_queue_ptr = (WimaxT_Bw_Req_Queue*) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_Bw_Req_Queue)); 
		mux_ptr->be_common_bw_req_queue_ptr->br_queue = op_prg_list_create (); 
		/* Assume bandwidth requests are sent with BPSK modulation: 1 bit/symbol */
		mux_ptr->be_common_bw_req_queue_ptr->service_delay = be_bw_request_delay; 

		/* Pre-compute now the duration of the slots, based on SC */
		/* or OFDMA characteristics. 							  */
		if (phy_profile_ptr->type == WimaxC_SC)
			{
			mux_ptr->be_common_bw_req_queue_ptr->duration_slot = ((double) MAC_HEADER_SIZE_BITS) * phy_profile_ptr->symbol_duration; 
			}
		else
			{		
			/* Note: temporarily, until a complete CDMA-based contention 	*/
			/* mechanism is implemented for bandwidth requests, we let   	*/
			/* the actual bandwidth requests go into bwr CDMA code slots,	*/
			/* directly. To make this approach viable for getting the    	*/
			/* bandwidth requests across, we observe the following:      	*/
			/* 																*/
			/* 1. bandwidth requests bypass the PHY pipelines (via direct	*/
			/* delivery).												 	*/
			/* 2. bandwidth requests wait for a random number of contention */
			/* slots (temporarily same as CDMA slots) before transmission.  */
			/* mux_ptr->be_common_bw_req_queue_ptr->duration_slot = ((double) MAC_HEADER_SIZE_BITS/(WIMAXC_OFDMA_CONTEND_SLOT_BWR_Y*phy_profile_ptr->ul_freq_division_ptr->num_subcarriers_per_subch))*phy_profile_ptr->symbol_duration; */
		
			mux_ptr->be_common_bw_req_queue_ptr->duration_slot = WIMAXC_OFDMA_CONTEND_SLOT_BWR_X * phy_profile_ptr->symbol_duration;
			}
		}
	
	/* There is only one broadcast connection starting in this 	*/
	/* node. The multiplexer will keep a reference to this unique */
	/* connection's shaper-queue element, in the same way as it */
	/* keeps a reference to the unique bandwidth request queue  */
	/* for Best Effort bandwidth requests. By constrast with    */
	/* the Best Effort queue of bandwidth requests, the broad-  */
	/* cast connection's shaper-queue will be allocated when    */
	/* first needed. 											*/
	mux_ptr->broadcast_sq_elem_ptr = OPC_NIL; 
	
	/* we could make the code more generic here by adding a real dequeuer */
	mux_ptr->dequeue_discipline_func = OPC_NIL; 
	mux_ptr->access_index = OPC_NIL; /* This indexing allocated on a need basis later */
	
	/* Initially there are no packets      */
	/* in any of the per-connection queues */
	mux_ptr->num_packets = 0; 
		
	FRET (mux_ptr); 
	}


WimaxT_Demultiplexer*
wimax_support_demultiplexer_create (void)
	{
	WimaxT_Demultiplexer*  demux_ptr = OPC_NIL; 
	
	FIN_MT (wimax_support_demultiplexer_create ()); 

	/* Allocate memory for the demultiplexer element.	*/
	demux_ptr = (WimaxT_Demultiplexer *) op_prg_mem_alloc (sizeof (WimaxT_Demultiplexer)); 
	
	/* Create the hash table that will contain the demux elements.	*/
	/* The number of elements in the hash table is 64 then specify	*/
	/* its base 2 log (6). Hash key wil be the CID, then the key	*/
	/* size is sizeof(int).											*/
	demux_ptr->per_cid_index_hashtbl_ptr = prg_bin_hash_table_create (6, sizeof(int)); 
	
	/* Create a list that keeps the receiver-connection elements that */
	/* are inserted into the hash. This list plays a role in selecti- */
	/* vely removing elements from the hash. 						  */
	demux_ptr->rx_conn_elems_lptr = op_prg_list_create (); 
	
	FRET (demux_ptr); 
	}

WimaxT_MAC_Service_Intrpt_Info*
wimax_support_mac_service_interrupt_info_create (void)
	{
	WimaxT_MAC_Service_Intrpt_Info*		intrpt_info_ptr = OPC_NIL; 
	
	/* Function to create a new MAC service interrupt */
	/* information. The initialization values reflect */
	/* that no interrupt is currently pending. 		  */
	FIN_MT (wimax_support_mac_service_interrupt_info_create ()); 
	
	intrpt_info_ptr = (WimaxT_MAC_Service_Intrpt_Info*) op_prg_cmo_alloc (wimax_catmem_handle, 
		sizeof (WimaxT_MAC_Service_Intrpt_Info)); 
	
	intrpt_info_ptr->scheduled_at_time = WIMAX_NO_DELIVERY_PENDING; 
	intrpt_info_ptr->under_service_cid = WIMAX_CID_INVALID; 
	intrpt_info_ptr->initial_overall_mac_rate_bps = 0.0; 
	
	FRET(intrpt_info_ptr); 
	}

void
wimax_support_mac_service_interrupt_info_dealloc (WimaxT_MAC_Service_Intrpt_Info* info_ptr)
	{	
	FIN_MT (wimax_support_mac_service_interrupt_info_dealloc ()); 

	op_prg_mem_free (info_ptr); 
	
	FOUT; 
	}
	
void
wimax_support_service_flow_activate (WimaxT_Service_Flow* service_flow_ptr, Boolean is_bs_context,
	WimaxT_Multiplexer* mux_ptr, WimaxT_Demultiplexer* demux_ptr, 
	PrgT_Bin_Hash_Table* active_classifier_htable_ptr, WimaxT_Data_Plane_Config* data_plane_info_ptr, 
	const WimaxT_Phy_Profile * phy_profile_ptr)
	{
	/* This function activates a service flow, once a connection ID has become available. */
	/* Activating a service flow, means setting up the connection corresponding to the    */
	/* service flow. More exactly, setting up the connection means "wiring" the data path */
	/* of the connection, thus getting the connection ready for data flow. "Wiring" the   */
	/* data path simply means making the multiplexer (for outgoing connections) or the    */
	/* demultiplexer (for incoming connections) aware of the connection. It also means    */
	/* preparing creating the appropriate classifier entries to ensure the mapping of     */
	/* higher-layer data traffic to the newly established connection. 					  */
	FIN_MT (wimax_support_service_flow_activate ()); 

	if (service_flow_ptr->direction == WimaxC_Direction_Both)
		{
		/* Control  service flows are bi-directional. 		*/
		/* This means that the connection is set up   		*/
		/* both in the multiplexer and in the demultiplexer.*/
		/* No classifiers are set up, because control       */
		/* connections do not carry any higher layer traffic.*/
		wimax_support_to_mux_conn_add (service_flow_ptr, data_plane_info_ptr, phy_profile_ptr); 
		wimax_support_to_demux_conn_add (service_flow_ptr, data_plane_info_ptr); 
		}
	/* Depending on the direction of this flow, insert  */
	/* connection in mux (outgoing) or demux (incoming) */
	else if (((is_bs_context == OPC_TRUE) && (service_flow_ptr->direction == WimaxC_Direction_DL))
		|| ((is_bs_context == OPC_FALSE) &&(service_flow_ptr->direction == WimaxC_Direction_UL)))	
		{
#ifndef OPD_NO_DEBUG		
		/* ODB trace.									*/					
		if (op_prg_odb_ltrace_active ("wimax_dsa"))
			{
			char msg1 [256];
			
			sprintf (msg1, "Activating Flow: Inserting into Multiplexer. is_bs_context[%s].", is_bs_context == OPC_TRUE? "TRUE":"FALSE");
			op_prg_odb_print_minor (msg1, OPC_NIL);
			}
#endif		
		/* Insert this outgoing connection into multiplexer.*/
		wimax_support_to_mux_conn_add (service_flow_ptr, data_plane_info_ptr, phy_profile_ptr);
		
		/* Create a classifier in order to map higher layer */
		/* traffic to this outgoing connection. 			*/
		wimax_support_conn_classifier_add (service_flow_ptr, active_classifier_htable_ptr); 
		
		}
	else
		{
#ifndef OPD_NO_DEBUG		
		/* ODB trace.										*/
		if (op_prg_odb_ltrace_active ("wimax_dsa"))
			{
			char msg1 [256];
			
			sprintf (msg1, "Activating Flow: Inserting into Demultiplexer. is_bs_context[%s].", is_bs_context == OPC_TRUE? "TRUE":"FALSE");
			op_prg_odb_print_minor (msg1, OPC_NIL);
			}
#endif		
		/* Insert this incoming connection into demultiplexer.*/
		wimax_support_to_demux_conn_add (service_flow_ptr, data_plane_info_ptr); 
		}
	
	FOUT; 
	}


void 
wimax_support_to_demux_conn_add (WimaxT_Service_Flow* service_flow_ptr, WimaxT_Data_Plane_Config* data_plane_info_ptr)
	{
	WimaxT_Receiver_Conn_Element* 	rx_conn_elem_ptr;
	WimaxT_Demultiplexer* 			demux_ptr 				= OPC_NIL; 
	void* 							tmp_rx_conn_elem_ptr 	= OPC_NIL; 

	/* This function inserts a connection CID in the demux hash */
	/* so that when a packet arrives on the connection, the CID */
	/* carried by the packet can be used to find out the higher */
	/* layer SAP of the packet. Typical higher layer SAPs are   */
	/* IP and ATM. 												*/
	FIN_MT (wimax_support_to_demux_conn_add ()); 

	demux_ptr = data_plane_info_ptr->demux_ptr; 
	
	/* Before allocating new memory for a shaper queue element */
	/* check for a previously allocated instance of the shaper */
	/* queue element for this service flow. 				   */
	rx_conn_elem_ptr = (WimaxT_Receiver_Conn_Element *) wimax_sup_demux_conn_get(demux_ptr, service_flow_ptr->cid); 
	
	/* Check if this receiver element exists.					*/
	if (rx_conn_elem_ptr != PRGC_NIL)
		{
#ifndef OPD_NO_DEBUG		
		/* ODB trace.											*/
		if (op_prg_odb_ltrace_active ("wimax_dsa"))
			{
			char msg1 [256];
			
			sprintf (msg1, "Receiver Module for Connection ID[%d] already exists.", service_flow_ptr->cid);
			op_prg_odb_print_minor (msg1, OPC_NIL);
			}
#endif		
		/* There is a receiver element already for the CID 		*/
		/* No need to add a new one, so quit. 				   	*/
		FOUT; 
		}
	
	rx_conn_elem_ptr = wimax_support_receiver_conn_elem_create (service_flow_ptr, data_plane_info_ptr);
	
	/* Store the Basic CID.										*/
	rx_conn_elem_ptr->basic_cid = service_flow_ptr->basic_cid;
	rx_conn_elem_ptr->cid = service_flow_ptr->cid;
	
	/* Insert a pointer to the receiver element into the 			*/
	/* demultiplexer hash, keyed by the active service flow's CID.	*/
	/* This ensures efficient enqueuing, based on CID carried   	*/
	/* by data packet traveling from tx to rx node.					*/
	prg_bin_hash_table_item_insert (demux_ptr->per_cid_index_hashtbl_ptr, &(service_flow_ptr->cid), rx_conn_elem_ptr, &tmp_rx_conn_elem_ptr); 
	
	/* Also, insert the receiver connection element in the list 	*/
	/* that plays a role in memory cleanup, when an SS changes BS.	*/
	/* Note: exclude from insertion those rx_conn_elems that are    */
	/* not be deallocated when the SS moves to a new BS. Flows such */
	/* as the initial ranging or the DL broadcast are permanent. 	*/
	if ((WIMAX_CID_INITIAL_RNG != service_flow_ptr->cid) 
		&& (WIMAX_CID_BCAST_ALL != service_flow_ptr->cid)
		&& (WIMAX_CID_CDMA_BWR != service_flow_ptr->cid)
		&& (WIMAX_CID_FAST_FEEDBACK != service_flow_ptr->cid))
		{
		op_prg_list_insert (demux_ptr->rx_conn_elems_lptr, rx_conn_elem_ptr, OPC_LISTPOS_HEAD); 	
#ifndef OPD_NO_DEBUG	
			if (op_prg_odb_ltrace_active ("wimax_dsa"))
				{
				op_prg_odb_print_minor ("Inserting Flow in DEMUX LIST ===================================", OPC_NIL);
				}
#endif	
		
		}

#ifndef OPD_NO_DEBUG	
	/* ODB trace.													*/
	if (op_prg_odb_ltrace_active ("wimax_dsa"))
		{
		char msg1 [256];
			
		sprintf (msg1, "New Receiver Element Inserted.");
		op_prg_odb_print_minor (msg1, OPC_NIL);
		}
#endif
#ifndef OPD_NO_DEBUG	
	if (op_prg_odb_ltrace_active ("wimax_dsa"))
		{
		char					msg1[512];
		
		sprintf (msg1, "[%s]-> CID[%d] svc_flow_ptr[%p] BCID[%d]  Svc class[%s] Src[%s]  Des[%s] SS_info_ptr[%p]  SrcMAC[%d]  DesMAC[%d]", 
			data_plane_info_ptr->node_name_str,service_flow_ptr->cid, service_flow_ptr, service_flow_ptr->basic_cid, service_flow_ptr->service_class_name,
			service_flow_ptr->src_node_name_ptr, service_flow_ptr->dest_node_name_ptr, service_flow_ptr->ss_info_ptr,
			(int)service_flow_ptr->src_mac_objid, (int)service_flow_ptr->dest_mac_objid);

		op_prg_odb_print_minor ("Inserting Flow:",msg1, OPC_NIL);
		}
#endif	
	
	
	FOUT; 
	}

void 
wimax_support_to_demux_conn_update (WimaxT_Service_Flow* service_flow_ptr, WimaxT_Data_Plane_Config* data_plane_info_ptr)
	{
	WimaxT_Receiver_Conn_Element* 	rx_conn_elem_ptr;
	WimaxT_Demultiplexer* 			demux_ptr 				= OPC_NIL; 
	void* 							tmp_rx_conn_elem_ptr 	= OPC_NIL; 

	/* This function updates a connection CID in the demux hash */
	/* so that when a packet arrives on the connection, the CID */
	/* carried by the packet can be used to find out the higher */
	/* layer SAP of the packet. Typical higher layer SAPs are   */
	/* IP and ATM. 												*/
	FIN_MT (wimax_support_to_demux_conn_update ()); 

	demux_ptr = data_plane_info_ptr->demux_ptr; 
	
	/* Before allocating new memory for a shaper queue element */
	/* check for a previously allocated instance of the shaper */
	/* queue element for this service flow. 				   */
	rx_conn_elem_ptr = (WimaxT_Receiver_Conn_Element *) wimax_sup_demux_conn_get(demux_ptr, service_flow_ptr->old_cid); 
	
	/* Check if this receiver element exists.					*/
	if (rx_conn_elem_ptr == PRGC_NIL)
		FOUT; 
	
	
	
	/* In order to change the key of the record (CID)	*/
	/* first remove it using the old key.				*/
	rx_conn_elem_ptr = wimax_sup_demux_conn_remove(demux_ptr, service_flow_ptr->old_cid); 
	
	/* Now insert it using the new key.					*/	
	wimax_sup_demux_conn_insert(demux_ptr, service_flow_ptr->cid, rx_conn_elem_ptr, tmp_rx_conn_elem_ptr);	
	
	/* Store the Basic CID.										*/
	rx_conn_elem_ptr->basic_cid = service_flow_ptr->basic_cid;

	rx_conn_elem_ptr->cid = service_flow_ptr->cid;
	
	
	/* Also, insert the receiver connection element in the list 	*/
	/* that plays a role in memory cleanup, when an SS changes BS.	*/
	/* Note: exclude from insertion those rx_conn_elems that are    */
	/* not be deallocated when the SS moves to a new BS. Flows such */
	/* as the initial ranging or the DL broadcast are permanent. 	*/
	if ((WIMAX_CID_INITIAL_RNG != service_flow_ptr->cid) 
		&& (WIMAX_CID_BCAST_ALL != service_flow_ptr->cid)
		&& (WIMAX_CID_CDMA_BWR != service_flow_ptr->cid)
		&& (WIMAX_CID_FAST_FEEDBACK != service_flow_ptr->cid))
		{
		op_prg_list_insert (demux_ptr->rx_conn_elems_lptr, rx_conn_elem_ptr, OPC_LISTPOS_HEAD); 	
#ifndef OPD_NO_DEBUG	
			if (op_prg_odb_ltrace_active ("wimax_dsa"))
				{
				op_prg_odb_print_minor ("Inserting Flow in DEMUX LIST ===================================", OPC_NIL);
				}
#endif	
		
		}

#ifndef OPD_NO_DEBUG	
	/* ODB trace.													*/
	if (op_prg_odb_ltrace_active ("wimax_dsa"))
		{
		char msg1 [256];
			
		sprintf (msg1, "Receiver Element Updated.");
		op_prg_odb_print_minor (msg1, OPC_NIL);
		}
#endif
#ifndef OPD_NO_DEBUG	
	if (op_prg_odb_ltrace_active ("wimax_dsa"))
		{
		char					msg1[512];
		
		sprintf (msg1, "[%s]-> CID[%d] svc_flow_ptr[%p] BCID[%d]  Svc class[%s] Src[%s]  Des[%s] SS_info_ptr[%p]  SrcMAC[%d]  DesMAC[%d]", 
			data_plane_info_ptr->node_name_str,service_flow_ptr->cid, service_flow_ptr, service_flow_ptr->basic_cid, service_flow_ptr->service_class_name,
			service_flow_ptr->src_node_name_ptr, service_flow_ptr->dest_node_name_ptr, service_flow_ptr->ss_info_ptr,
			(int)service_flow_ptr->src_mac_objid, (int)service_flow_ptr->dest_mac_objid);

		op_prg_odb_print_minor ("Updating Flow:",msg1, OPC_NIL);
		}
#endif	
	
	/* Synchronize the CID reference.						*/
	service_flow_ptr->old_cid = service_flow_ptr->cid;
	
	FOUT; 
	}

void
wimax_support_to_mux_conn_add (WimaxT_Service_Flow* service_flow_ptr, WimaxT_Data_Plane_Config* data_plane_info_ptr, 
	const WimaxT_Phy_Profile * phy_profile_ptr)	
	{
	WimaxT_Shaper_Queue_Elem*	sq_elem_ptr = OPC_NIL; 
	WimaxT_Multiplexer* 		mux_ptr = OPC_NIL; 
	void* 						dummy_argument = OPC_NIL; 

	/* This function inserts a connection CID in the mux */
	/* hash so that after a packet is mapped to a CID by */
	/* the classifier, the mux can map the packet to the */
	/* per-connection queues, and service the packet     */
	/* accordingly to the dequeue discipline specified   */
	/* for this MAC. 									 */
	/* This function assumes that the service flow fed   */
	/* to it is an active service flow (i.e. it has an   */
	/* assigned CID). 									 */
	FIN_MT (wimax_support_to_mux_conn_add ()); 
	
	mux_ptr = data_plane_info_ptr->mux_ptr; 
	
	/* Before allocating new memory for a shaper queue element */
	/* check for a previously allocated instance of the shaper */
	/* queue element for this service flow. 				   */
	sq_elem_ptr = (WimaxT_Shaper_Queue_Elem*) wimax_sup_mux_conn_get(mux_ptr, service_flow_ptr->cid); 

	if (sq_elem_ptr != PRGC_NIL)
		{
#ifndef OPD_NO_DEBUG		
		/* ODB trace.									*/
		if (op_prg_odb_ltrace_active ("wimax_dsa"))
			{
			char msg1 [256];
			
			sprintf (msg1, "Connection ID[%d] already exists.", service_flow_ptr->cid);
			op_prg_odb_print_minor (msg1, OPC_NIL);
			}
#endif		
		/* There is a shaper-queue element already for the CID */
		/* No need to add a new one, so quit. 				   */
		FOUT; 
		}
	
	
	/* If the shaper-queue element to be added is for a broadcast connection,  */
	/* we need to ensure that there is only one broadcast shaper-queue created */
	/* for each MAC. Additionally, broadcast connections are only supported in */
	/* the PHY efficiency mode (at least currently). 						   */
	/* This check is to ensure there is only one connection called broadcast - */
	/* it does not mean that there cannot be other connection that behave as   */
	/* broadcast, even though they are not called broadcast (e.g. initial rng).*/
	if (service_flow_ptr->class_id == WIMAX_CLASS_ID_BCAST)
		{
		if (global_efficiency_phy_or_more && (OPC_NIL == mux_ptr->broadcast_sq_elem_ptr))
			{
			/* No broadcast shaper-queue. Create one now. */
			sq_elem_ptr = wimax_support_shaper_queue_elem_create (service_flow_ptr, mux_ptr, data_plane_info_ptr, phy_profile_ptr); 
			mux_ptr->broadcast_sq_elem_ptr = sq_elem_ptr; 

#ifndef OPD_NO_DEBUG	
			if (WIMAX_TRACE_BROADCAST)
				{
				op_prg_odb_print_major ("Created shaper queue for broadcast connection", OPC_NIL); 
				}
#endif
			}
		}
	else
		{
		/* Create a shaper-queue element. A shaper-queue element   */
		/* is an ordered pair consisting of a shaper (for per      */
		/* connection traffic shaping) and a queue (for subjecting */
		/* the per connection traffic to the queue service         */
		/* discipline that determines the partioning of the grant  */
		/* per SS among the active connections inside the SS.      */
		sq_elem_ptr = wimax_support_shaper_queue_elem_create (service_flow_ptr, mux_ptr, data_plane_info_ptr, phy_profile_ptr); 
		}
	
	/* Continue only if the shaper-queue element has been created. */
	if (OPC_NIL != sq_elem_ptr)
		{
		/* Insert a pointer to the shaper-queue element into the    */
		/* multiplexer hash, keyed by the active service flow's CID.*/
		/* This ensures efficient enqueuing, based on CID carried   */
		/* by packet traveling from classifier to this multiplexer. */
		prg_bin_hash_table_item_insert (mux_ptr->per_cid_index_hashtbl_ptr, &(service_flow_ptr->cid), sq_elem_ptr, &dummy_argument); 		
			
#ifndef OPD_NO_DEBUG	
		if (op_prg_odb_ltrace_active ("wimax_dsa"))
			{
			char					msg1[512];
		
			sprintf (msg1, "[%s]-> CID[%d] svc_flow_ptr[%p] BCID[%d]  Svc class[%s] Src[%s]  Des[%s] SS_info_ptr[%p]  SrcMAC[%d]  DesMAC[%d]", 
				data_plane_info_ptr->node_name_str, service_flow_ptr->cid, service_flow_ptr, service_flow_ptr->basic_cid, service_flow_ptr->service_class_name,
				service_flow_ptr->src_node_name_ptr, service_flow_ptr->dest_node_name_ptr, service_flow_ptr->ss_info_ptr,
				(int)service_flow_ptr->src_mac_objid, (int)service_flow_ptr->dest_mac_objid);

			op_prg_odb_print_minor ("Inserting Flow in HASH:",msg1, OPC_NIL);
			}
#endif	
		
		/* Also, insert the shaper-queue element into the list of 	*/
		/* shaper-queue elements. This list plays a role in flushing*/
		/* all connections at the SS, once the SS disconnects from  */
		/* serving BS. For this reason, only insert in this list    */
		/* state for connections that should be de-allocated when   */
		/* the SS moves to a new BS (e.g. exclude Initial Ranging). */
		if (WIMAX_CID_INITIAL_RNG != service_flow_ptr->cid
			&& (WIMAX_CID_BCAST_ALL != service_flow_ptr->cid)
			&& (WIMAX_CID_CDMA_BWR != service_flow_ptr->cid)
		&& (WIMAX_CID_FAST_FEEDBACK != service_flow_ptr->cid))
			{
			op_prg_list_insert (mux_ptr->shaper_queue_elems_lptr, sq_elem_ptr, OPC_LISTPOS_HEAD); 	\
			
#ifndef OPD_NO_DEBUG	
			if (op_prg_odb_ltrace_active ("wimax_dsa"))
				{
				op_prg_odb_print_minor ("Inserting Flow in MUX LIST ===================================", OPC_NIL);
				}
#endif	
			
			}
	
		/* Start in active state, so we can receive first packet */
		sq_elem_ptr->is_active = OPC_TRUE; 
		
		/* Store the Basic CID in the SQ element. When a SS 	*/
		/* leaves the BS all flow information is updated 		*/
		/* accordingly to the new serving BS, at that point		*/
		/* service flows cannot be used to remove old SQ 		*/
		/* elements in in an old BS, the Basic CID stored in the*/
		/* SQ elements will help flushing them later.			*/
		sq_elem_ptr->basic_cid = service_flow_ptr->basic_cid;
		sq_elem_ptr->cid = service_flow_ptr->cid;		
		
		/* Store the key tp the clasiffier element as well.		*/
		sq_elem_ptr->class_key.class_id 		= service_flow_ptr->class_id;
		sq_elem_ptr->class_key.dest_mac_addr 	= (int) service_flow_ptr->dest_mac_addr;	

			#ifndef OPD_NO_DEBUG		
		/* ODB trace.											*/
		if (op_prg_odb_ltrace_active ("wimax_dsa"))
			{
			char msg1 [256];
			
			sprintf (msg1, "New Shaper inserted.");
			op_prg_odb_print_minor (msg1, OPC_NIL);
			}
#endif		
		}
	
	FOUT; 
	}

void
wimax_support_to_mux_conn_update (WimaxT_Service_Flow* service_flow_ptr, WimaxT_Data_Plane_Config* data_plane_info_ptr)	
	{
	WimaxT_Shaper_Queue_Elem*	sq_elem_ptr = OPC_NIL; 
	WimaxT_Multiplexer* 		mux_ptr = OPC_NIL; 
	void* 						dummy_argument = OPC_NIL; 

	/* This function updates and existing connection CID in the mux */
	/* hash so that after a packet is mapped to a CID by */
	/* the classifier, the mux can map the packet to the */
	/* per-connection queues, and service the packet     */
	/* accordingly to the dequeue discipline specified   */
	/* for this MAC. 									 */
	/* This function assumes that the service flow fed   */
	/* to it is an active service flow (i.e. it has an   */
	/* assigned CID). 									 */
	FIN_MT (wimax_support_to_mux_conn_update ()); 
	
	mux_ptr = data_plane_info_ptr->mux_ptr; 
	
	/* Before allocating new memory for a shaper queue element */
	/* check for a previously allocated instance of the shaper */
	/* queue element for this service flow. 				   */
	sq_elem_ptr = (WimaxT_Shaper_Queue_Elem*) wimax_sup_mux_conn_get(mux_ptr, service_flow_ptr->old_cid); 

	/* In order to update connection must exist.		*/
	if (sq_elem_ptr == PRGC_NIL)
		FOUT;
	
	
#ifndef OPD_NO_DEBUG		
	/* ODB trace.									*/
	if (op_prg_odb_ltrace_active ("wimax_dsa"))
		{
		char msg1 [256];
		
		sprintf (msg1, "UPdating existing connection OLD CID[%d] NEW CID[%d].", service_flow_ptr->old_cid, service_flow_ptr->cid);
			op_prg_odb_print_minor (msg1, OPC_NIL);
		}
#endif		

	/* In order to change the key of the record (CID)	*/
	/* first remove it using the old key.				*/
	sq_elem_ptr = wimax_sup_mux_conn_remove(mux_ptr, service_flow_ptr->old_cid); 
	
	/* Now insert it using the new key.					*/	
	wimax_sup_mux_conn_insert(mux_ptr, service_flow_ptr->cid, sq_elem_ptr, dummy_argument);	
	
#ifndef OPD_NO_DEBUG	
		if (op_prg_odb_ltrace_active ("wimax_dsa"))
			{
			char					msg1[512];
		
			sprintf (msg1, "[%s]-> CID[%d] svc_flow_ptr[%p] BCID[%d]  Svc class[%s] Src[%s]  Des[%s] SS_info_ptr[%p]  SrcMAC[%d]  DesMAC[%d]", 
				data_plane_info_ptr->node_name_str, service_flow_ptr->cid, service_flow_ptr, service_flow_ptr->basic_cid, service_flow_ptr->service_class_name,
				service_flow_ptr->src_node_name_ptr, service_flow_ptr->dest_node_name_ptr, service_flow_ptr->ss_info_ptr,
				(int)service_flow_ptr->src_mac_objid, (int)service_flow_ptr->dest_mac_objid);

			op_prg_odb_print_minor ("Inserting Flow in HASH:",msg1, OPC_NIL);
			}
#endif	
		
	/* Also, insert the shaper-queue element into the list of 	*/
	/* shaper-queue elements. This list plays a role in flushing*/
	/* all connections at the SS, once the SS disconnects from  */
	/* serving BS. For this reason, only insert in this list    */
	/* state for connections that should be de-allocated when   */
	/* the SS moves to a new BS (e.g. exclude Initial Ranging). */
	if (WIMAX_CID_INITIAL_RNG != service_flow_ptr->cid
		&& (WIMAX_CID_BCAST_ALL != service_flow_ptr->cid)
		&& (WIMAX_CID_CDMA_BWR != service_flow_ptr->cid)
		&& (WIMAX_CID_FAST_FEEDBACK != service_flow_ptr->cid))
		{
		op_prg_list_insert (mux_ptr->shaper_queue_elems_lptr, sq_elem_ptr, OPC_LISTPOS_HEAD); 	\
			
#ifndef OPD_NO_DEBUG	
		if (op_prg_odb_ltrace_active ("wimax_dsa"))
			{
			op_prg_odb_print_minor ("Inserting Flow in MUX LIST ===================================", OPC_NIL);
			}
#endif	
		}
	
	/* Start in active state, so we can receive first packet */
	sq_elem_ptr->is_active = OPC_TRUE; 
		
	/* Store the Basic CID in the SQ element. When a SS 	*/
	/* leaves the BS all flow information is updated 		*/
	/* accordingly to the new serving BS, at that point		*/
	/* service flows cannot be used to remove old SQ 		*/
	/* elements in in an old BS, the Basic CID stored in the*/
	/* SQ elements will help flushing them later.			*/
	sq_elem_ptr->basic_cid = service_flow_ptr->basic_cid;
	sq_elem_ptr->cid = service_flow_ptr->cid;		
		
	/* Store the key tp the clasiffier element as well.		*/
	sq_elem_ptr->class_key.class_id 		= service_flow_ptr->class_id;
	sq_elem_ptr->class_key.dest_mac_addr 	= (int) service_flow_ptr->dest_mac_addr;	
	
	#ifndef OPD_NO_DEBUG		
	/* ODB trace.											*/
	if (op_prg_odb_ltrace_active ("wimax_dsa"))
		{
		char msg1 [256];
			
		sprintf (msg1, "Updated Shaper inserted.");
		op_prg_odb_print_minor (msg1, OPC_NIL);
		}
#endif		

	/* Synchronize the CID reference.						*/
	service_flow_ptr->old_cid = service_flow_ptr->cid;

	FOUT; 
	}

WimaxT_Receiver_Conn_Element*
wimax_support_receiver_conn_elem_create (WimaxT_Service_Flow* service_flow_ptr, WimaxT_Data_Plane_Config* data_plane_info_ptr)
	{
	WimaxT_Receiver_Conn_Element*	rx_conn_elem_ptr = OPC_NIL; 
	char							stat_key_str [1024];
	Objid							register_objid; 

	FIN_MT (wimax_support_receiver_conn_elem_create ());
	
	/* Allocate the receiver element.	 */
	rx_conn_elem_ptr = (WimaxT_Receiver_Conn_Element *) op_prg_mem_alloc (sizeof (WimaxT_Receiver_Conn_Element));
		
	/* Prepare the statistic annotation. */
	sprintf (stat_key_str, "%s : %s[%s] : %s -> %s", 
		service_flow_ptr->direction == WimaxC_Direction_UL ? "UL":"DL", 
		service_flow_ptr->service_class_name, 
		wimax_sched_type_name [service_flow_ptr->params_ptr->scheduling_type],
		service_flow_ptr->src_node_name_ptr,
		service_flow_ptr->dest_node_name_ptr);
	
	/* The stat needs to be registered under an object id. */
	/* The dest_mac_objid of the service flow is used. 	   */
	/* We need to make sure the object id is valid, before */
	/* proceeding (since for broadcast DL connections, the */
	/* destination MAC may not be defined). 			   */
	if (OPC_OBJID_INVALID != service_flow_ptr->dest_mac_objid)
		register_objid = service_flow_ptr->dest_mac_objid; 
	else
		register_objid = op_id_self (); 
	

	
	/*  Keep a reference to the service flow.						*/
	rx_conn_elem_ptr->service_flow_ptr = service_flow_ptr;

	/* If ARQ parameters are available for this connection, then	*/
	/* create ARQ TX module.										*/ 
	if (service_flow_ptr->arq_params_ptr != OPC_NIL)
		rx_conn_elem_ptr->arq_rx_module_data_ptr = (WimaxT_Arq_Rx_Module_Data *) wimax_arq_rx_module_create 
		(service_flow_ptr, data_plane_info_ptr);
	else
		rx_conn_elem_ptr->arq_rx_module_data_ptr =  OPC_NIL;

#ifndef OPD_NO_DEBUG	
	/* DEBUG traces for ARQ.						*/
	if (op_prg_odb_ltrace_active ("wimax_arq_init"))
		{
		wimax_arq_rx_module_info_print (rx_conn_elem_ptr->arq_rx_module_data_ptr);
		wimax_support_flow_frag_pack_info_print (rx_conn_elem_ptr->service_flow_ptr);
		}
#endif	
	/* Allocate the reassembly buffer. Reassembly is */
	/* needed here on the receiver side to support   */
	/* fragmentation and packing. 					 */
	if (!global_efficiency_on || wimax_sup_conn_frag_pack_enabled (service_flow_ptr))
		rx_conn_elem_ptr->reassembly_buffer = (Sbhandle) wimax_support_reassembly_buffer_create ();
	
	FRET (rx_conn_elem_ptr);
	}

void
wimax_support_receiver_conn_elem_destroy (WimaxT_Receiver_Conn_Element* rx_conn_elem_ptr)
	{
	
	/* De-allocate all memory for the given receiver connection element. */
	FIN (wimax_support_receiver_conn_elem_destroy (rx_conn_elem_ptr)); 
	
	/* Destroy in depth ... */
	op_sar_buf_destroy (rx_conn_elem_ptr->reassembly_buffer); 

	/* If ARQ is enabled on this connection, destroy the ARQ module.	*/
	if (OPC_TRUE == wimax_sup_conn_arq_enabled(rx_conn_elem_ptr->service_flow_ptr))
		{
		wimax_arq_rx_module_destroy (rx_conn_elem_ptr->arq_rx_module_data_ptr); 
		}
	
	/* Note: no need to destroy the serice_flow_ptr or stat_handle_array members. */
	
	/* Destroy the overall structure */
	op_prg_mem_free (rx_conn_elem_ptr); 
	
	FOUT; 
	}

void
wimax_support_one_svc_flow_stats_setup (WimaxT_Service_Flow* service_flow_ptr, WimaxT_Data_Plane_Config* config_ptr, Objid ss_mac_objid)
	{
	char						stat_key_str [1024];

	/* This sets up all the dimensioned statistics needed for the 	*/
	/* connection underlying this service flow. The connection    	*/
	/* is undone every time the MS changes BS, but the stathandles	*/
	/* stay the same over time for a given service flow. 		  	*/
	FIN (wimax_support_one_svc_flow_stats_setup (service_flow_ptr)); 
	
	if (WimaxC_Direction_UL == service_flow_ptr->direction)
		{
		/* Annotatation for all uplink statistics. */
		sprintf (stat_key_str, "%s : %s[%s] : %s -> %s", 
			"UL", service_flow_ptr->service_class_name, 
			wimax_sched_type_name [service_flow_ptr->params_ptr->scheduling_type],
			config_ptr->node_name_str, "BS");
		
		}
	else if (WimaxC_Direction_DL == service_flow_ptr->direction)
		{
		/* Annotation for all downlink statistics. */
		sprintf (stat_key_str, "%s : %s[%s] : %s -> %s", 
			"DL", service_flow_ptr->service_class_name, 
			wimax_sched_type_name [service_flow_ptr->params_ptr->scheduling_type],
			"BS", config_ptr->node_name_str);
		}
	else 
		{
		sprintf (stat_key_str, "%s : %s[%s] : %s <-> %s", 
			"Bi-directional", service_flow_ptr->service_class_name, 
			wimax_sched_type_name [service_flow_ptr->params_ptr->scheduling_type],
			"BS", config_ptr->node_name_str);
		
		}
	
	
	/* Transmitter side statistics (uplink or downlink). */
	service_flow_ptr->tx_stat_handle_array [WimaxC_Queue_Size_Bytes] = Oms_Dim_Stat_Reg (ss_mac_objid, "WiMAX Connection", 
		"Queue Size (bytes)", stat_key_str, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Annotate (service_flow_ptr->tx_stat_handle_array [WimaxC_Queue_Size_Bytes], stat_key_str);

	service_flow_ptr->tx_stat_handle_array [WimaxC_Queue_Size_Packets] = Oms_Dim_Stat_Reg (ss_mac_objid, "WiMAX Connection", 
		"Queue Size (packets)", stat_key_str, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Annotate (service_flow_ptr->tx_stat_handle_array [WimaxC_Queue_Size_Packets], stat_key_str);

	service_flow_ptr->tx_stat_handle_array [WimaxC_Queuing_Delay_Sec] = Oms_Dim_Stat_Reg (ss_mac_objid, "WiMAX Connection", 
		"Queuing Delay (seconds)", stat_key_str, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Annotate (service_flow_ptr->tx_stat_handle_array [WimaxC_Queuing_Delay_Sec], stat_key_str);

	service_flow_ptr->tx_stat_handle_array [WimaxC_Load_Bits_Sec] = Oms_Dim_Stat_Reg (ss_mac_objid, "WiMAX Connection", 
		"Load (bits/sec)", stat_key_str, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Annotate (service_flow_ptr->tx_stat_handle_array [WimaxC_Load_Bits_Sec], stat_key_str);

	service_flow_ptr->tx_stat_handle_array [WimaxC_Load_Packets_Sec] = Oms_Dim_Stat_Reg (ss_mac_objid, "WiMAX Connection", 
		"Load (packets/sec)", stat_key_str, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Annotate (service_flow_ptr->tx_stat_handle_array [WimaxC_Load_Packets_Sec], stat_key_str);

	service_flow_ptr->tx_stat_handle_array [WimaxC_Traffic_Sent_Bits_Sec] = Oms_Dim_Stat_Reg (ss_mac_objid, "WiMAX Connection", 
		"Traffic Sent (bits/sec)", stat_key_str, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Annotate (service_flow_ptr->tx_stat_handle_array [WimaxC_Traffic_Sent_Bits_Sec], stat_key_str);

	service_flow_ptr->tx_stat_handle_array [WimaxC_Traffic_Sent_Packets_Sec] = Oms_Dim_Stat_Reg (ss_mac_objid, "WiMAX Connection", 
		"Traffic Sent (packets/sec)", stat_key_str, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Annotate (service_flow_ptr->tx_stat_handle_array [WimaxC_Traffic_Sent_Packets_Sec], stat_key_str);

	service_flow_ptr->tx_stat_handle_array [WimaxC_Traffic_Dropped_Bits_Sec] = Oms_Dim_Stat_Reg (ss_mac_objid, "WiMAX Connection", 
		"Traffic Dropped (bits/sec)", stat_key_str, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Annotate (service_flow_ptr->tx_stat_handle_array [WimaxC_Traffic_Dropped_Bits_Sec], stat_key_str);

	service_flow_ptr->tx_stat_handle_array [WimaxC_Traffic_Dropped_Packets_Sec] = Oms_Dim_Stat_Reg (ss_mac_objid, "WiMAX Connection", 
		"Traffic Dropped (packets/sec)", stat_key_str, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Annotate (service_flow_ptr->tx_stat_handle_array [WimaxC_Traffic_Dropped_Packets_Sec], stat_key_str);
	service_flow_ptr->tx_stat_handle_array [WimaxC_Information_Bits_Per_Symbol] = Oms_Dim_Stat_Reg (ss_mac_objid, "WiMAX Connection", 
		"Information Bits Per Symbol (bits)", stat_key_str, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Annotate (service_flow_ptr->tx_stat_handle_array [WimaxC_Information_Bits_Per_Symbol], stat_key_str);

	if (WimaxC_Direction_UL == service_flow_ptr->direction && 
		(service_flow_ptr->params_ptr->scheduling_type == WimaxC_rtPS || 	
		service_flow_ptr->params_ptr->scheduling_type == WimaxC_nrtPS || 
		service_flow_ptr->params_ptr->scheduling_type == WimaxC_Best_Effort))
		{
		service_flow_ptr->tx_stat_handle_array [WimaxC_Conn_Bw_Req_Size_Sent_Bytes] = Oms_Dim_Stat_Reg (ss_mac_objid, "WiMAX Connection", 
			"UL Bandwidth Requested (bytes)", stat_key_str, OPC_STAT_LOCAL);
		Oms_Dim_Stat_Annotate (service_flow_ptr->tx_stat_handle_array [WimaxC_Conn_Bw_Req_Size_Sent_Bytes], stat_key_str);
	
		service_flow_ptr->tx_stat_handle_array [WimaxC_Conn_Bw_Requirements_Bytes] = Oms_Dim_Stat_Reg (ss_mac_objid, "WiMAX Connection", 
			"UL Total Bandwidth Requirements (bytes)", stat_key_str, OPC_STAT_LOCAL);
		Oms_Dim_Stat_Annotate (service_flow_ptr->tx_stat_handle_array [WimaxC_Conn_Bw_Requirements_Bytes], stat_key_str);
	}

	/* Receiver side statistics (uplink or downlink) */
	service_flow_ptr->rx_stat_handle_array [WimaxC_Received_Bits_Sec] = Oms_Dim_Stat_Reg (ss_mac_objid, "WiMAX Connection", 
		"Traffic Received (bits/sec)", stat_key_str, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Annotate (service_flow_ptr->rx_stat_handle_array [WimaxC_Received_Bits_Sec], stat_key_str);

	service_flow_ptr->rx_stat_handle_array [WimaxC_Received_Packets_Sec] = Oms_Dim_Stat_Reg (ss_mac_objid, "WiMAX Connection", 
		"Traffic Received (packets/sec)", stat_key_str, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Annotate (service_flow_ptr->rx_stat_handle_array [WimaxC_Received_Packets_Sec], stat_key_str);

	
	service_flow_ptr->rx_stat_handle_array [WimaxC_Throughput_Bits_Sec] = Oms_Dim_Stat_Reg (ss_mac_objid, "WiMAX Connection", 
		"Throughput (bits/sec)", stat_key_str, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Annotate (service_flow_ptr->rx_stat_handle_array [WimaxC_Throughput_Bits_Sec], stat_key_str);

	service_flow_ptr->rx_stat_handle_array [WimaxC_Throughput_Packets_Sec] = Oms_Dim_Stat_Reg (ss_mac_objid, "WiMAX Connection", 
		"Throughput (packets/sec)", stat_key_str, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Annotate (service_flow_ptr->rx_stat_handle_array [WimaxC_Throughput_Packets_Sec], stat_key_str);

	service_flow_ptr->rx_stat_handle_array [Wimax_Mac_Delay_Sec] = Oms_Dim_Stat_Reg (ss_mac_objid, "WiMAX Connection", 
		"Delay (seconds)", stat_key_str, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Annotate (service_flow_ptr->rx_stat_handle_array [Wimax_Mac_Delay_Sec], stat_key_str);

	if (WimaxC_Direction_UL == service_flow_ptr->direction && 
		(service_flow_ptr->params_ptr->scheduling_type == WimaxC_rtPS || 
		service_flow_ptr->params_ptr->scheduling_type == WimaxC_nrtPS || 
		service_flow_ptr->params_ptr->scheduling_type == WimaxC_Best_Effort))
		{
		service_flow_ptr->rx_stat_handle_array [WimaxC_Conn_Bw_Req_Size_Rcvd_Bytes] = Oms_Dim_Stat_Reg (ss_mac_objid, "WiMAX Connection", 
			"UL Bandwidth Requested Received by Scheduler (bytes)", stat_key_str, OPC_STAT_LOCAL);
		Oms_Dim_Stat_Annotate (service_flow_ptr->rx_stat_handle_array [WimaxC_Conn_Bw_Req_Size_Rcvd_Bytes], stat_key_str);
	
		service_flow_ptr->rx_stat_handle_array [WimaxC_Conn_Bw_Requirements_Rcvd_Bytes] = Oms_Dim_Stat_Reg (ss_mac_objid, "WiMAX Connection", 
			"UL Total Bandwidth Requirements Received by Scheduler (bytes)", stat_key_str, OPC_STAT_LOCAL);
		Oms_Dim_Stat_Annotate (service_flow_ptr->rx_stat_handle_array [WimaxC_Conn_Bw_Requirements_Rcvd_Bytes], stat_key_str);
		}

	
	if (wimax_sup_conn_arq_enabled(service_flow_ptr))
		{
		/* Transmitter side ARQ statistics (uplink or downlink) */
		service_flow_ptr->arq_tx_stat_handle_array [WimaxC_Arq_Sent_Pdu_Bsn] = Oms_Dim_Stat_Reg 
			(ss_mac_objid, "WiMAX ARQ", 
			"PDU Block Sequence Number Sent", stat_key_str, OPC_STAT_LOCAL);
		Oms_Dim_Stat_Annotate (service_flow_ptr->arq_tx_stat_handle_array [WimaxC_Arq_Sent_Pdu_Bsn], stat_key_str);
		
		service_flow_ptr->arq_tx_stat_handle_array [WimaxC_Arq_Retx_Pdu_Sent_Bits_Sec] = Oms_Dim_Stat_Reg 
			(ss_mac_objid, "WiMAX ARQ", 
			"Retransmitted PDUs Sent (bits/sec)", stat_key_str, OPC_STAT_LOCAL);
		Oms_Dim_Stat_Annotate (service_flow_ptr->arq_tx_stat_handle_array [WimaxC_Arq_Retx_Pdu_Sent_Bits_Sec], stat_key_str);
	
		service_flow_ptr->arq_tx_stat_handle_array [WimaxC_Arq_Retx_Pdu_Sent_Packets_Sec] = Oms_Dim_Stat_Reg 
			(ss_mac_objid, "WiMAX ARQ", 
			"Retransmitted PDUs Sent (packets/sec)", stat_key_str, OPC_STAT_LOCAL);
		Oms_Dim_Stat_Annotate (service_flow_ptr->arq_tx_stat_handle_array [WimaxC_Arq_Retx_Pdu_Sent_Packets_Sec], stat_key_str);

		service_flow_ptr->arq_tx_stat_handle_array [WimaxC_Arq_Discard_Msg_Sent_Bits_Sec] = Oms_Dim_Stat_Reg 
			(ss_mac_objid, "WiMAX ARQ", 
			"Discard Messages Sent (bits/sec)", stat_key_str, OPC_STAT_LOCAL);
		Oms_Dim_Stat_Annotate (service_flow_ptr->arq_tx_stat_handle_array [WimaxC_Arq_Discard_Msg_Sent_Bits_Sec], stat_key_str);
	
		service_flow_ptr->arq_tx_stat_handle_array [WimaxC_Arq_Discard_Msg_Sent_Packets_Sec] = Oms_Dim_Stat_Reg 
			(ss_mac_objid, "WiMAX ARQ", 
			"Discard Messages Sent (packets/sec)", stat_key_str, OPC_STAT_LOCAL);
		Oms_Dim_Stat_Annotate (service_flow_ptr->arq_tx_stat_handle_array [WimaxC_Arq_Discard_Msg_Sent_Packets_Sec], stat_key_str);

		service_flow_ptr->arq_tx_stat_handle_array [WimaxC_Arq_Sync_Loss_Timer_Expiration] = Oms_Dim_Stat_Reg 
			(ss_mac_objid, "WiMAX ARQ", 
			"Sync Loss Timer Expiration", stat_key_str, OPC_STAT_LOCAL);
		Oms_Dim_Stat_Annotate (service_flow_ptr->arq_tx_stat_handle_array [WimaxC_Arq_Sync_Loss_Timer_Expiration], stat_key_str); 
		
		
		/* Receiver side ARQ statistics (uplink or downlink) */
		service_flow_ptr->arq_rx_stat_handle_array [WimaxC_Arq_Received_Pdu_Bsn] = Oms_Dim_Stat_Reg 
			(ss_mac_objid, "WiMAX ARQ", 
			"PDU Block Sequence Number Received", stat_key_str, OPC_STAT_LOCAL);
		Oms_Dim_Stat_Annotate (service_flow_ptr->arq_rx_stat_handle_array [WimaxC_Arq_Received_Pdu_Bsn], stat_key_str);

		service_flow_ptr->arq_rx_stat_handle_array [WimaxC_Arq_Ack_Msg_Sent_Bits_Sec] = Oms_Dim_Stat_Reg 
			(ss_mac_objid, "WiMAX ARQ", 
			"Feedback Messages Sent (bits/sec)", stat_key_str, OPC_STAT_LOCAL);
		Oms_Dim_Stat_Annotate (service_flow_ptr->arq_rx_stat_handle_array [WimaxC_Arq_Ack_Msg_Sent_Bits_Sec], stat_key_str);
	
		service_flow_ptr->arq_rx_stat_handle_array [WimaxC_Arq_Ack_Msg_Sent_Packets_Sec] = Oms_Dim_Stat_Reg 
			(ss_mac_objid, "WiMAX ARQ", 
			"Feedback Messages Sent (packets/sec)", stat_key_str, OPC_STAT_LOCAL);
		Oms_Dim_Stat_Annotate (service_flow_ptr->arq_rx_stat_handle_array [WimaxC_Arq_Ack_Msg_Sent_Packets_Sec], stat_key_str);

		service_flow_ptr->arq_rx_stat_handle_array [WimaxC_Arq_Ack_Msg_Sent_Bsn] = Oms_Dim_Stat_Reg 
			(ss_mac_objid, "WiMAX ARQ", 
			"Feedback Message BSN", stat_key_str, OPC_STAT_LOCAL);
		Oms_Dim_Stat_Annotate (service_flow_ptr->arq_rx_stat_handle_array [WimaxC_Arq_Ack_Msg_Sent_Bsn], stat_key_str);
	
		service_flow_ptr->arq_rx_stat_handle_array [WimaxC_Arq_Purge_Timer_Expiration] = Oms_Dim_Stat_Reg 
			(ss_mac_objid, "WiMAX ARQ", 
			"Purge Timer Expiration", stat_key_str, OPC_STAT_LOCAL);
		Oms_Dim_Stat_Annotate (service_flow_ptr->arq_rx_stat_handle_array [WimaxC_Arq_Purge_Timer_Expiration], stat_key_str);
		}
	
	
	FOUT; 
	}

WimaxT_Shaper_Queue_Elem*
wimax_support_shaper_queue_elem_create (WimaxT_Service_Flow* service_flow_ptr, 
	WimaxT_Multiplexer* mux_ptr, WimaxT_Data_Plane_Config* data_plane_info_ptr,
	const WimaxT_Phy_Profile * phy_profile_ptr)
	{
	WimaxT_Shaper_Queue_Elem*	sq_elem_ptr = OPC_NIL; 
	char						buffer_label_str [1024];
	OmsT_Buffer_Create 			status;
	Objid						ss_objid;
	WimaxT_Associated_SS_Info*	ss_info_ptr 	= OPC_NIL;

	
	/* This function creates a shaper-queue element in the data plane */
	/* based on a service flow. 									  */
	FIN_MT (wimax_support_shaper_queue_elem_create ()); 
	
	/* Allocate */
	sq_elem_ptr = (WimaxT_Shaper_Queue_Elem*) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_Shaper_Queue_Elem));
	
	/* Keep a reference to the service flow definition. */
	/* This is needed in the dequeuing algorithm.       */
	sq_elem_ptr->service_flow_ptr = service_flow_ptr;  
	
	/* Initialize shaper */
	sq_elem_ptr->shaper_ptr = OPC_NIL;

	/* Not all connections use BW requests.				*/
	sq_elem_ptr->bw_requirements_ptr = OPC_NIL;
	
	/* Initialize Queue */
	sq_elem_ptr->queue_ptr 				= (WimaxT_Conn_Queue*) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_Conn_Queue)); 

	/* Prepare a label for this buffer.								*/
	sprintf (buffer_label_str, "WiMax %s data buffer: node[%s]", 
		wimax_sched_type_name[service_flow_ptr->params_ptr->scheduling_type], data_plane_info_ptr->node_name_str);
	
	/* Create the buffer.											*/
	sq_elem_ptr->queue_ptr->buffer = oms_buffer_pk_create 
			(wimax_data_buffer_subpool_get(data_plane_info_ptr, service_flow_ptr->params_ptr->scheduling_type), 
			service_flow_ptr->max_data_buffer_size_bytes, OmsC_Buffer_Parent_Limit, OPC_NIL, OPC_NIL, 
			buffer_label_str, OPC_NIL, &status, OPC_NIL);
	
	/* Check for UGS or ertPS flow.											*/
	if (WimaxC_UGS == service_flow_ptr->params_ptr->scheduling_type ||
		WimaxC_ertPS == service_flow_ptr->params_ptr->scheduling_type)
		{
		/* UGS service rate is equal to the maximum sustained rate for this flow.	*/
		sq_elem_ptr->queue_ptr->ugs_service_rate_bps = service_flow_ptr->params_ptr->max_sustained_traffic_rate;
		}

	/* Besides shaper and queue for the data */
	/* packets, there could be a queue for   */
	/* bandwidth requests. 					 */
	/* The bandwidth request queue is only for */
	/* UL connections. This is why we need to  */
	/* decide if this flow is UL, before we    */
	/* allocate the bandwidth request queue.   */
	if (WimaxC_Direction_DL == service_flow_ptr->direction)
		{
		/* Bandwidth request queue not used for DL */
		sq_elem_ptr->bw_req_queue_ptr = OPC_NIL; 
		}
	else
		{
		/* Bandwidth requets queues are used for rtPS, nrtPS and BE */
		/* connections on the UL									*/
		
		/* This is a UL flow, so prepare the bandwidth request queue.  */
		/* There are two cases to consider: 						   */
		/* 1. If this is an rtPS or nrtPS connection, a new bandwidth  */
		/*    request queue has to be allocated for it. 		  	   */
		/* 2. If this is a BE connection, it should point to the queue */
		/*    shared by all bandwidth requests of BE connections. 	   */
		if ((WimaxC_rtPS == service_flow_ptr->params_ptr->scheduling_type) ||
			(WimaxC_nrtPS == service_flow_ptr->params_ptr->scheduling_type) ||
			(WimaxC_ertPS == service_flow_ptr->params_ptr->scheduling_type))
			{
			/**** 	Case 1: rtPS or nrtPS connection 	****/
			wimax_support_bw_req_queue_create (sq_elem_ptr);
		
			/* Initialize the service_delay for the rtPS */
			/* or nrtPS queue. At this point, only the   */
			/* transmission delay of the bandwidth req.  */
			/* can be pre-computed. Each bandwidth req.  */
			/* has a fixed size and therefore a fixed    */
			/* transmission time. The service_delay 	 */
			/* should contain this pre-computed delay    */
			/* component. 								 */
			sq_elem_ptr->bw_req_queue_ptr->service_delay = MAC_HEADER_SIZE_BITS/data_plane_info_ptr->phy_rate_sps;

#ifndef OPD_NO_DEBUG	
			if (WIMAX_TRACE_POLLING)
				{
				char		msg [256]; 
				
				sprintf (msg, "** For PHY rate of (%.2f symbols/second), we can transmit one bandwidth req (%d symbols at BPSK modulation)", 
					data_plane_info_ptr->phy_rate_sps, MAC_HEADER_SIZE_BITS); 
				op_prg_odb_print_major (msg, OPC_NIL); 
				
				sprintf (msg, "in %.8f seconds. This is a fixed delay set on a rtPS/nrtPS bandwidth req. queue.", 
					sq_elem_ptr->bw_req_queue_ptr->service_delay); 
				op_prg_odb_print_minor (msg, OPC_NIL); 
				}
#endif			
			
			}
		else if (WimaxC_Best_Effort == service_flow_ptr->params_ptr->scheduling_type)
			{
			if (global_efficiency_on || global_efficiency_frame || phy_profile_ptr->type == WimaxC_SC)
				{
				/* By contrast with the rtPS/nrtPS connection, the BE connection   */
				/* does not allocate its own queue of bandwidth requests. Instead, */
				/* a bandwidth queue common to all BE connections is allocated at  */
				/* the time the multiplexer structure is created. At this stage,   */
				/* we can just point from within the BE shaper-queue element to    */
				/* the common bandwidth request queue outside the shaper-queue     */
				/* element. This will happen for SC and OFDMA eff less than PHY	   */
				/* For OFDMA efficiency phy or more,                               */
				/* The BE queue is now being created on a per CID basis for reasons*/
				/* of efficiency. The CDMA BWR mechanism uses these queues for 	   */
				/* sending out CDMA Codes										   */
				sq_elem_ptr->bw_req_queue_ptr = mux_ptr->be_common_bw_req_queue_ptr;
				}
			
			if (!global_efficiency_on)
				{
				wimax_support_bw_req_queue_create (sq_elem_ptr);

				sq_elem_ptr->bw_req_queue_ptr->duration_slot = WIMAXC_OFDMA_CONTEND_SLOT_BWR_X * phy_profile_ptr->symbol_duration;
			
				if (data_plane_info_ptr->node_mac_role == WIMAX_SS_ROLE)
					wimax_support_be_bw_request_sched_conn_insert (data_plane_info_ptr, sq_elem_ptr);
				}
			}
		else
			{
			/* UGS connections do not have a bandwidth request queue, */
			/* even if they are uplink. 							  */
			sq_elem_ptr->bw_req_queue_ptr = OPC_NIL; 
			}
		}
	
	/* If ARQ is enabled for this connection, 	*/
	/* then create ARQ Rx Module.				*/
	if (service_flow_ptr->arq_params_ptr != OPC_NIL)
		{
		sq_elem_ptr->arq_tx_module_data_ptr = (WimaxT_Arq_Tx_Module_Data *) wimax_arq_tx_module_create 
																(service_flow_ptr, data_plane_info_ptr);
		/* The TX module should be accessible 	*/
		/* through the ARQ TX module.			*/
		sq_elem_ptr->arq_tx_module_data_ptr->tx_module_ptr = sq_elem_ptr;
		}
	else
		sq_elem_ptr->arq_tx_module_data_ptr =  OPC_NIL;
	
#ifndef OPD_NO_DEBUG	
	/* DEBUG traces.							*/
	if (op_prg_odb_ltrace_active ("wimax_arq_init"))
		{
		wimax_arq_tx_module_info_print (sq_elem_ptr->arq_tx_module_data_ptr);
		wimax_support_flow_frag_pack_info_print (sq_elem_ptr->service_flow_ptr);	
		}
#endif
	
	/* Create the segmentation buffer if 		*/
	/* fragmentation is enabled and efficiency	*/
	/* mode is disabled.							*/
	if (!global_efficiency_on || wimax_sup_conn_frag_pack_enabled (service_flow_ptr))
		sq_elem_ptr->queue_ptr->seg_buffer_ptr = (WimaxT_Seg_Buffer *) wimax_support_segmentation_buffer_create ();

	if (service_flow_ptr->dest_mac_addr != MAC_BROADCAST_ADDR && 
		service_flow_ptr->direction != WimaxC_Direction_Both &&
		data_plane_info_ptr->node_mac_role != WIMAX_SS_ROLE &&
		data_plane_info_ptr->associated_ss_hash_ptr != OPC_NIL)
		{
		ss_objid = ((service_flow_ptr->direction == WimaxC_Direction_UL) ? service_flow_ptr->src_mac_objid: service_flow_ptr->dest_mac_objid);
		ss_info_ptr = (WimaxT_Associated_SS_Info*) prg_bin_hash_table_item_get (data_plane_info_ptr->associated_ss_hash_ptr, (int*) (&ss_objid)); 

		if (ss_info_ptr)
			sq_elem_ptr->ss_info_ptr = ss_info_ptr;
		}
		
	FRET (sq_elem_ptr); 
	}

void
wimax_support_shaper_queue_elem_destroy (WimaxT_Shaper_Queue_Elem* sq_elem_ptr)
	{
	/* De-allocate all memory for the given shaper queue. */
	FIN (wimax_support_shaper_queue_elem_destroy (sq_elem_ptr)); 
	
	/* Note: the shaper member is not currently used, so no */
	/* allocation is necessary for it. 					    */		
	
	/* Note: the service flow member is not de-allocated,   */
	/* as it contains the parsed values for the flow. (And  */
	/* we do not want to parse them again later.)			*/
	
	/* De-allocate the queue for data packets. */
	wimax_support_conn_queue_destroy (sq_elem_ptr->queue_ptr); 
	
	/* The bandwidth request queue is shared among all Best Effort */
	/* connections. That's why we do not want to de-allocate here, */
	/* on a per-connection basis. 								   */
	if (WimaxC_Best_Effort != sq_elem_ptr->service_flow_ptr->params_ptr->scheduling_type)
		{
		/* De-allocate the queue for bandwidth requests. */
		/* We need not check if the queue is NIL (as it  */
		/* happens for UGS), because the _destroy 		 */
		/* function already takes care of that check.    */
		wimax_support_bw_req_queue_destroy(sq_elem_ptr->bw_req_queue_ptr); 
		}

	/* Note: we need not do any cleanup of the stathandle array  */
	/* that is a member of the shaper queue element structure.   */
	/* This is because - even though we lose reference to those  */
	/* stathandles - the oms package still keeps track of them,  */
	/* so next time we attempt to register an identical stat,    */
	/* the old stathandle is returned. 							 */
	
	/* Destroy the ARQ state, if ARQ is enabled on this connection. */
	if (wimax_sup_tx_arq_enabled (sq_elem_ptr))
		{
		wimax_arq_tx_module_destroy (sq_elem_ptr->arq_tx_module_data_ptr); 
		}
	
	/* Finally, de-allocate the overall shaper queue structure.  */
	op_prg_cmo_dealloc (sq_elem_ptr);  
	
	FOUT; 
	}

void
wimax_support_conn_classifier_add (WimaxT_Service_Flow* service_flow_ptr, PrgT_Bin_Hash_Table* active_classifier_htable_ptr)
	{
	void* 		dummy_argument; 
	WimaxT_CID* cid_ptr = OPC_NIL; 
	WimaxT_Classifier_Hash_Key	class_key;
	
	/* This function inserts a per-connection entry into the */
	/* hash used to assign higher-layer packets to a CID.    */
	/* This function assumes that the service flow fed   */
	/* to it is an active service flow (i.e. it has an   */
	/* assigned CID). 									 */
	FIN_MT (wimax_support_conn_classifier_add ()); 
	
	
	/* Insert the service flow's CID into a hash, keyed by the  */
	/* combination of destination MAC address and service class */
	/* for this service flow. 									*/
	class_key.class_id 		= service_flow_ptr->class_id;
	class_key.dest_mac_addr = (int) service_flow_ptr->dest_mac_addr;	
	
	/* Insert CID entry. */
	cid_ptr 	= (WimaxT_CID*) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_CID)); 
	*cid_ptr 	= service_flow_ptr->cid; 

	prg_bin_hash_table_item_insert (active_classifier_htable_ptr, (WimaxT_Classifier_Hash_Key*) &class_key, cid_ptr, &dummy_argument); 
	
	FOUT; 
	}

void
wimax_support_conn_classifier_update (WimaxT_Service_Flow* service_flow_ptr, PrgT_Bin_Hash_Table* active_classifier_htable_ptr, WimaxT_MAC_Address old_dest_addr)
	{
	void* 		dummy_argument; 
	WimaxT_CID* cid_ptr = OPC_NIL; 
	WimaxT_Classifier_Hash_Key	class_key;
	
	/* This function inserts a per-connection entry into the */
	/* hash used to assign higher-layer packets to a CID.    */
	/* This function assumes that the service flow fed   */
	/* to it is an active service flow (i.e. it has an   */
	/* assigned CID). 									 */
	FIN_MT (wimax_support_conn_classifier_update ()); 
	
	
	class_key.class_id 		= service_flow_ptr->class_id;
	class_key.dest_mac_addr = (int) old_dest_addr;	
	
	cid_ptr = (int*) prg_bin_hash_table_item_remove (active_classifier_htable_ptr, (WimaxT_Classifier_Hash_Key*) &class_key); 
	
	*cid_ptr 	= service_flow_ptr->cid; 
	
	
	/* Insert the service flow's CID into a hash, keyed by the  */
	/* combination of destination MAC address and service class */
	/* for this service flow. 									*/
	class_key.class_id 		= service_flow_ptr->class_id;
	class_key.dest_mac_addr = (int) service_flow_ptr->dest_mac_addr;	
	
	/* Insert CID entry. */
	prg_bin_hash_table_item_insert (active_classifier_htable_ptr, (WimaxT_Classifier_Hash_Key*) &class_key, cid_ptr, &dummy_argument); 
	
	FOUT; 
	}

void
wimax_support_pk_send (Packet* pkptr, Objid dest_module_objid, int instrm_index, double transmission_delay)
	{
	/* This function is used to send the packet */
	/* to the specified MAC. It is a cover for  */
	/* sending the packet through the PHY to    */
	/* the other side. 							*/
	FIN (wimax_support_pk_send ()); 
	
	/* In Version1, we are using a direct delivery mechanism */
	op_pk_deliver_delayed (pkptr, dest_module_objid, instrm_index, transmission_delay); 

	FOUT; 
	}


void*
wimax_support_service_flow_copy_proc (void* data_ptr, size_t PRG_ARG_UNUSED (size))
	{	
	/* Used as a copy procedure needed for setting */
	/* a structure pointer into a packet. This is  */
	/* a null copy procedure, in the sense that    */
	/* pointer value (i.e. memory address) is simply*/
	/* copied, without the pointed-to memory area  */
	/* being duplicated. The need for a null copy  */
	/* procedure arises in the case of setting a   */
	/* pointer to a service flow in the DSA msg    */
	/* that travels from the SS to the BS. We do   */
	/* not want to duplicate memory, but simply    */
	/* send the value of the pointer across.       */
	FIN_MT (wimax_support_service_flow_copy_proc ()); 
	
	
	FRET (data_ptr); 	
	}

void
wimax_support_service_flow_dealloc_proc (void* PRG_ARG_UNUSED(data_ptr))
	{
	/* NULL dealloc procedure, in the sense that we do */
	/* not deallocate any memory pointed to by the arg.*/
	/* The need for a null dealloc procedure arises in */
	/* the case of DSA message that travels from the   */
	/* BS to the SS. In that case, we do not want to   */
	/* deallocate the memory, but simply send the value*/
	/* of the pointer across. 						   */
	FIN_MT (wimax_support_service_flow_dealloc_proc ());
	
	FOUT; 	
	}

void*
wimax_support_map_copy_proc (void* data_ptr, size_t PRG_ARG_UNUSED (size))
	{
	
	/* Used as a copy procedure needed for setting a */
	/* structure pointer into packet. This is a null */
	/* copy procedure for a pointer to the MAP that  */
	/* gets carried around in MAP packets. We do not */
	/* want any memory to be duplicated, hence we use*/
	/* this null copy procedure. 					 */

	FIN_MT (wimax_support_map_copy_proc ()); 
	
	FRET (data_ptr); 
	}

void
wimax_support_map_dealloc_proc (void* PRG_ARG_UNUSED(data_ptr))
	{
	/* NULL dealloc procedure used with MAP references */
	/* that travel inside MAP packets. This is a null  */
	/* dealloc, because we do not want the MAP memory  */
	/* to be freed. 								   */
	FIN_MT (wimax_support_map_dealloc_proc ()); 

	FOUT; 
	}

void*
wimax_support_pkt_ptr_field_do_not_mem_copy_proc (void* data_ptr, size_t PRG_ARG_UNUSED (size))
	{	
	/** Used as a copy procedure needed for setting		**/
	/** a structure pointer into a packet. This is  	**/
	/** a null copy procedure, in the sense that    	**/
	/** pointer value (i.e. memory address) is simply	**/
	/** copied, without the pointed-to memory area 		**/
	/** being duplicated. 								**/
	FIN_MT (wimax_support_pkt_ptr_field_do_not_mem_copy_proc ()); 
	
	
	FRET (data_ptr); 	
	}

void
wimax_support_pkt_ptr_field_do_not_dealloc_proc (void* PRG_ARG_UNUSED(data_ptr))
	{
	/** NULL dealloc procedure, in the sense that we do */
	/** not deallocate any memory pointed to by the arg.*/
	FIN_MT (wimax_support_pkt_ptr_field_do_not_dealloc_proc ());
	
	FOUT; 	
	}

Boolean 
wimax_support_is_packet_delivery_pending (WimaxT_Data_Plane_Config* data_plane_ptr)
	{
	Boolean 	is_pending = OPC_FALSE; 
	
	/* Returns TRUE if packet delivery is pending. */
	FIN_MT (wimax_support_is_packet_delivery_pending ()); 
	
	is_pending = data_plane_ptr->service_intrpt_ptr->scheduled_at_time != WIMAX_NO_DELIVERY_PENDING; 
	
	FRET (is_pending); 
	}

void
wimax_support_by_mac_overhead_rate_augment (int* rate_bps_ptr, int avg_sdu_size, int mac_header_size)
	{
	double   average_sdu_size = 0.0; 
	/* Augment a given rate to account for MAC overhead */
	FIN_MT (wimax_support_by_mac_overhead_rate_augment ()); 
	
	/* Use a double to do arithmetic in doubles */
	average_sdu_size = (double) avg_sdu_size; 
	
	if ((avg_sdu_size != 0) && (average_sdu_size != 0.0))
		*rate_bps_ptr = (int) ceil(*rate_bps_ptr*(average_sdu_size + mac_header_size)/average_sdu_size); 
	
	FOUT; 
	}

double
wimax_support_by_phy_overhead_rate_augment (int rate_bps, double coding_rate, 
	int modulation, double fec_overhead_factor)
	{
	double 		rate_sps;
	double		rate; 
	
	/* Augment a given rate to account for PHY overhead: modulation and coding */
	FIN_MT (wimax_support_by_phy_overhead_rate_augment ()); 
	
	rate = (double) rate_bps;
	
	/* Add FEC overhead factor, after sanity checks */
	if ((0.0 < fec_overhead_factor) && (fec_overhead_factor < 1.0))
		{
		rate *= (1 + fec_overhead_factor); 

#ifndef OPD_NO_DEBUG		
		if (op_prg_odb_ltrace_active ("wimax_phy_overhead")) 
			{
			char 		msg[256]; 
			
			op_prg_odb_print_major ("PHY overhead computation:", OPC_NIL); 
			sprintf (msg, "Flow rate (%d bps), increased by TC sublayer overhead factor (%.3f)", 
				rate_bps, fec_overhead_factor); 
			op_prg_odb_print_minor (msg, OPC_NIL); 
			sprintf (msg, "inflates to a (%.2f bps).", rate);  
			op_prg_odb_print_minor (msg, OPC_NIL); 
			}
#endif		
		}
	
	/* Add modulation and coding overhead */
	if (coding_rate != 0.0)
		rate_sps = rate * (1 / ((double) modulation * coding_rate));
	
#ifndef OPD_NO_DEBUG	
	if (op_prg_odb_ltrace_active ("wimax_phy_overhead")) 
		{
		char 	msg[256]; 
		
		sprintf (msg, "(%.2f bps) through coding rate (%.2f) and modulation (%d bits/symbol)", 
			rate, coding_rate, modulation); 
		op_prg_odb_print_minor (msg, OPC_NIL); 
		sprintf (msg, "becomes (%.4f symbols per second).", rate_sps); 
		op_prg_odb_print_minor (msg, OPC_NIL); 
		}
#endif	
	FRET (rate_sps); 
	}


Packet*
wimax_support_bw_request_pk_generate (WimaxT_Service_Flow* service_flow_ptr, double req_size)
	{
	Packet*	bw_req_pkptr = OPC_NIL; 
	
	/* This function sends a bandwidth request from */
	/* this SS to the BS on behalf of a service flow*/
	/* The connection must be an uplink connection  */
	/* (i.e. starting on this SS MAC and ending on */
	/* the MAC at the BS).*/
	/* The downlink connections send their bw. req. */
	/* locally inside the BS node. 					*/
	FIN (wimax_support_bw_request_pk_generate ()); 

	/* Create the packet */
	bw_req_pkptr = op_pk_create_fmt ("wimax_mgmt_bw_req");
	
	/* Set a 0-length flag to indicate */
	/* this is a bandwidth request.    */
	op_pk_nfd_set_int32 (bw_req_pkptr, "Header Type", WIMAX_HT_BW_REQ); 

	/* This is a control packet.		*/	
	op_pk_nfd_set_int32 (bw_req_pkptr, "Packet Role", WIMAX_CONTROL_PACKET);
	
	/* This is a control packet.		*/	
	op_pk_nfd_set_int32 (bw_req_pkptr, "CID", service_flow_ptr->cid);

	op_pk_nfd_set_ptr (bw_req_pkptr, "Service Flow", service_flow_ptr,
		wimax_support_service_flow_copy_proc,
		wimax_support_service_flow_dealloc_proc,
		sizeof (WimaxT_Service_Flow)); 

#ifndef OPD_NO_DEBUG	
	if (WIMAX_TRACE_DATA)
		{
		char msg [256];
		
		sprintf (msg, "SS generating bw req packet for size (%.2f)", req_size); 
		op_prg_odb_print_major (msg, OPC_NIL); 
		}
#endif
	op_pk_nfd_set_dbl (bw_req_pkptr, "Bandwidth Request", req_size); 
	
	FRET (bw_req_pkptr); 
	}


void
wimax_support_service_flow_print_debug (WimaxT_Service_Flow*  service_flow_ptr)
	{
	char	buffer_string [512]; 
	Objid	src_node_objid; 
	Objid	dest_node_objid; 
	char 	src_node_name [128]; 
	char	dest_node_name [128];
	
	/* Function used in debugging of service flow setup */
	FIN (wimax_support_service_flow_print_debug ()); 
	
	if (OPC_NIL == service_flow_ptr)
		{
		op_prg_odb_print_minor ("\nNull service flow.", OPC_NIL);
		FOUT; 
		}
	
	if (service_flow_ptr->direction == WimaxC_Direction_UL)
		{
		sprintf (buffer_string, "**\nUplink Service Flow: (SFID %d) (CID %d) **", 
			service_flow_ptr->sfid, service_flow_ptr->cid); 
		}
	else if (service_flow_ptr->direction == WimaxC_Direction_DL)
		{
		sprintf (buffer_string, "**\nDownlink Service Flow: (SFID %d) (CID %d)**", 
			service_flow_ptr->sfid, service_flow_ptr->cid);
		}
	else
		{
		sprintf (buffer_string, "**Bi-directional Service Flow: (SFID %d) (CID %d)**", 
			service_flow_ptr->sfid, service_flow_ptr->cid);
		}
	op_prg_odb_print_minor (buffer_string, OPC_NIL); 
	
	src_node_objid 	= op_topo_parent (service_flow_ptr->src_mac_objid) ; 
	dest_node_objid = op_topo_parent (service_flow_ptr->dest_mac_objid); 
	op_ima_obj_attr_get_str (src_node_objid, "name", 128, src_node_name); 
	op_ima_obj_attr_get_str (dest_node_objid, "name", 128, dest_node_name); 
	sprintf (buffer_string, "    (%s) -> (%s),   Service class (%s) ", src_node_name, dest_node_name, service_flow_ptr->service_class_name); 
	op_prg_odb_print_minor (buffer_string, "\n", OPC_NIL); 
	
	sprintf (buffer_string, " Service class (%s) ", service_flow_ptr->service_class_name);  
	op_prg_odb_print_minor (buffer_string, OPC_NIL); 
	
	FOUT;
	}

int
wimax_support_random_retry_delay (WimaxT_Contention_Params* contention_params_ptr)
	{
	int 					delay = 0; 
	
	/** Computes a random number of retries, sampling from     **/
	/** a uniform distribution between 0 and 2*avg_num_retries **/
	FIN_MT (wimax_support_random_retry_delay ());  
	
	/* Currently, the random delay is obtained from the 		*/
	/* probability	distribution defined and loaded by the 		*/
	/* WiMAX config object.										*/
	/* Delay is in frame units.									*/
	delay = (int) oms_dist_outcome (contention_params_ptr->delay_dist_hdl); 
	
	FRET (delay); 
	}

OmsT_Buffer_Insert 
wimax_support_fifo_insert (OmsT_Buffer_Handle PRG_ARG_UNUSED(buffer), void* insert_pkptr_v,
	void* existing_pkptr_v, double PRG_ARG_UNUSED(existing_time), void* PRG_ARG_UNUSED(insert_data_ptr))
	{
	Packet*	existing_pkptr = (Packet *) existing_pkptr_v;
	
	/** Define the insertion method for the tunnel buffers.		**/
	FIN_MT (wimax_support_fifo_insert (OmsT_Buffer_Handle buffer, void* insert_pkptr_v,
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

void
wimax_support_error (const char* msg1, const char* msg2, const char* msg3)
	{
	/** Terminates the simulation with an error message.**/
	FIN_MT (wimax_mac_error ());

	/* Terminate the simulation with the specified 		*/
	/* messages.										*/
	op_sim_end ("Error in WiMAX External Function.", msg1, msg2, msg3);

	FOUT;
	}

Packet* 
wimax_support_segmentation_buffer_fragment_dequeue (WimaxT_Seg_Buffer* seg_buf_ptr, int size_bits)
	{
	Packet*	pdu_payload_pkptr;
	
	/** This function extracts the indicated number of bits	**/
	/** from the segmentation buffer. The fragment extracted**/
	/** represents the payload of a MAC PDU.				**/
	FIN (wimax_support_segmentation_buffer_fragment_dequeue ());
	
	/* The payload may contain one of several SDUs, also SDU*/
	/* fragments.											*/
	pdu_payload_pkptr = (Packet *) op_sar_srcbuf_seg_remove (seg_buf_ptr->buffer_sbhdl, (OpT_Sar_Size) size_bits);
	
	
	FRET (pdu_payload_pkptr);
	}
		
WimaxT_Seg_Buffer* 
wimax_support_segmentation_buffer_create (void)
	{
	WimaxT_Seg_Buffer* 	seg_buf_ptr;
	
	FIN (wimax_support_segmentation_buffer_create());
	
	/* Allocate memory for the segmentation structure.	*/
	seg_buf_ptr = (WimaxT_Seg_Buffer*) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_Seg_Buffer));
	
	/* Create the segmentation buffer.					*/
	seg_buf_ptr->buffer_sbhdl 	= op_sar_buf_create (OPC_SAR_BUF_TYPE_SEGMENT, OPC_SAR_BUF_OPT_DEFAULT);
	
	/* Initialize the remainder size to zero.			*/
	seg_buf_ptr->rem_size		= 0;

	/* Initialize the bits left for aggregate bandwidth requests.  */
	/* Currently, we are not sending a truly aggregate bandwidth   */
	/* request, but we keep a tally of how many bits we are behind */
	/* the amount provided in grants. Then, when the accumulated   */
	/* amount goes beyond a threshold, we send an incremental bw.  */
	/* request for the amount of tally bits. Then we reset the     */
	/* tally bits counter back to zero. 						   */
	seg_buf_ptr->tally_bits = 0; 
	
	FRET (seg_buf_ptr);
	}

void
wimax_support_segmentation_buffer_destroy (WimaxT_Seg_Buffer* buffer_ptr)
	{
	
	/* Destroy the segmentation buffer. */
	FIN (wimax_support_segmentation_buffer_destroy (buffer_ptr)); 
	
	if (OPC_NIL == buffer_ptr)
		FOUT; 
	
	/* Destroy the underlying SAR buffer. */
	op_sar_buf_destroy (buffer_ptr->buffer_sbhdl); 
	
	/* Destroy the rest ... */
	op_prg_cmo_dealloc (buffer_ptr); 
	
	FOUT; 
	}



Sbhandle 
wimax_support_reassembly_buffer_create (void)
	{
	Sbhandle 	reassembly_buffer_sbhdl;
	
	FIN (wimax_support_reassembly_buffer_create ());
	
	/* Create the segmentation buffer.					*/
	reassembly_buffer_sbhdl = op_sar_buf_create (OPC_SAR_BUF_TYPE_REASSEMBLY, OPC_SAR_BUF_OPT_DEFAULT);

	op_sar_buf_options_set (reassembly_buffer_sbhdl, OPC_SAR_BUF_OPT_FLUSH_TIMED, WIMAXC_SAR_BUFFER_FLUSH_TIME_INTERVAL);
	
	FRET (reassembly_buffer_sbhdl);
	}

void
wimax_support_segmentation_buffer_flush (WimaxT_Seg_Buffer*	seg_buf_ptr)
	{
	Packet*				removed_pkptr;
	
	/** This function flush the contents of the 		**/
	/** segmentation buffer and reset the remainder		**/
	/** counter to zero.								**/
	FIN (wimax_support_segmentation_buffer_flush());
	
	/* If remainder size is zero, then buffer is empty.	*/
	if (seg_buf_ptr->rem_size == 0)
		FOUT;
	
	/* Sanity check. the remainder size cannot be < zero.*/
	if (seg_buf_ptr->rem_size < 0)
		wimax_support_error ("Remainder bits count in the segmentation buffer is negative.","(wimax_support_segmentation_buffer_flush())","");

	/* Create the segmentation buffer.					*/
	removed_pkptr = (Packet *) op_sar_srcbuf_seg_remove (seg_buf_ptr->buffer_sbhdl, 
														(OpT_Sar_Size)(seg_buf_ptr->rem_size * 8));
	/* Destroy the remainder segment.					*/
	op_pk_destroy (removed_pkptr);
	
	/* Reset remainder size.							*/
	seg_buf_ptr->rem_size = 0;

	FOUT;
	}

void
wimax_support_flow_frag_pack_info_print (WimaxT_Service_Flow* service_flow_ptr)
	{
	char	msg1 [256];
	
	FIN_MT (wimax_arq_rx_module_info_print ());
	
	if (service_flow_ptr == OPC_NIL)
		FOUT;

	if (wimax_sup_conn_frag_pack_enabled(service_flow_ptr))
		sprintf (msg1, "Fragmentation/Packing is enabled.");
	else
		sprintf (msg1, "Fragmentation/Packing is disabled.");
	
	op_prg_odb_print_minor (msg1, OPC_NIL);
	
	FOUT;
	}

void
wimax_support_mac_to_control_bw_req_indicate (WimaxT_Service_Flow* service_flow_ptr, int size, Boolean is_harq_retransmit, int harq_channel, WimaxT_Data_Plane_Config* data_plane_info_ptr)
	{
	WimaxT_Control_Argmem*		argmem_ptr = OPC_NIL; 
	/* This function is called in the control plane of the BS node */
	/* in order to invoke the control child process and nudge it   */
	/* notify the grant-making mechanism of a UL bandwidth request.*/
	
	FIN (wimax_support_mac_to_control_bw_req_indicate ()); 

	/* Allocate arg mem to be passed to the   */
	/* control child process upon invocation. */
	argmem_ptr = (WimaxT_Control_Argmem*) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_Control_Argmem)); 
	
	/* Fill in the arg mem the information necesary */
	/* for the control child to submit a bandwidth  */
	/* request. 								    */
	argmem_ptr->req_size  			= size;  /* packet size in bits */
	argmem_ptr->service_flow_ptr 	= service_flow_ptr; 
	argmem_ptr->pkptr				= OPC_NIL; /* no control packet */
	argmem_ptr->is_harq_retransmit 	= is_harq_retransmit; /* Is this bandwidth request for HARQ retransmission.	*/
	argmem_ptr->harq_channel		= harq_channel; /* Retransmission for which HARQ channel.					*/
	
	/* Invoke control child process */
	/* This is done only if this is NOT HARQ retransmission. Because although the service flow is UL, HARQ retransmissions are originated at the BS itself.	*/
	/* Thus we need to invoke the correct process for a UL HARQ retransmission. The caller in this case passes its data plane config.						*/
	if ((service_flow_ptr->direction == WimaxC_Direction_UL) && (is_harq_retransmit))
		op_pro_invoke (data_plane_info_ptr->node_mac_prohdl, argmem_ptr);
	/* The correct MAC process handle is available in the service flow.											*/
	else 
		op_pro_invoke (service_flow_ptr->data_plane_info_ptr->node_mac_prohdl, argmem_ptr); 
	
	/* No need to free the argmem pointer   */
	/* from here, because the child process */
	/* has already freed it. 				*/
	
	FOUT; 
	}

void
wimax_support_bw_request_insert (WimaxT_Shaper_Queue_Elem* sq_elem_ptr, int bwr_size_bits)
	{
		
	/** This function inserts a new BWR for any given TX module.		**/
	/** The size of the BWR is indicated by the caller (bwr_size_bits),	**/
	/** as well as the context of the TX (sq_elem_ptr). This function	**/
	/** handles the cases: 1) The TX module is within an SS node, 		**/
	/** and 2) the TX module is within a BS node.						**/
	FIN_MT (wimax_support_bw_request_insert ());

	/* Now that the bandwidth request is generated, we have two cases: 	*/
	/* Case1: This is the BS MAC. The bandwidth request can be passed 	*/
	/* 		  locally to the grant-making mechanism. 				  	*/
	/* Case2. This is not the BS MAC, it is an SS MAC. The bandwidth  	*/
	/* 		  request needs to be enqueued into an appropriate queue   	*/
	/* 		  for bandwidth requests. From bandwidth requests queues, 	*/
	/* 		  bandwidth request packets are sent from the SS to the BS 	*/
	/* 		  where they are steered to the grant-making mechanism.   	*/
	if (sq_elem_ptr->service_flow_ptr->data_plane_info_ptr->node_mac_role == WIMAX_BS_ROLE)
		{
		/* Case1. This is the BS MAC. */
		/* Invoke the control child process in this BS. Upon invocation,*/
		/* the control plane of this BS will notify directly the grant  */
		/* making mechanism residing in the control process of this BS. */
#ifndef OPD_NO_DEBUG	
		if (WIMAX_TRACE_DATA)
			{
			op_prg_odb_print_minor ("This is BS MAC. Generate local Bandwidth Request Indication", OPC_NIL); 
			}
#endif		
		
		/* Since this is a BS node, deliver the BWR directly to the 	*/
		/* scheduler.													*/
		wimax_support_mac_to_control_bw_req_indicate (sq_elem_ptr->service_flow_ptr, bwr_size_bits, OPC_FALSE /* No HARQ Retransmit */, HARQC_INVALID_CHANNEL, OPC_NIL);
		}
	else
		{
		if (WIMAX_TRACE_DATA)
			{
			op_prg_odb_print_minor ("This is SS MAC. Made Bw Req Packet and enqueued it in BR queue.", OPC_NIL); 
			}

		sq_elem_ptr->bw_requirements_ptr->total_bw_required_bytes = sq_elem_ptr->bw_requirements_ptr->total_bw_required_bytes + (int) (bwr_size_bits / 8);

		Oms_Dim_Stat_Write (sq_elem_ptr->service_flow_ptr->tx_stat_handle_array [WimaxC_Conn_Bw_Requirements_Bytes], (double) sq_elem_ptr->bw_requirements_ptr->total_bw_required_bytes);

		/* ODB trace.													*/
		if (op_prg_odb_ltrace_active ("wimax_bw_req"))
			{
			char msg[256];
			
			sprintf (msg, "Increase of BW requirements for CID[%d]\n\t\t\tSDU requirement[%d] bytes\n\t\t\tTotal connection requirements [%d] bytes\n\t\t\t[%.0f]  ptr[%p]",
				sq_elem_ptr->cid, (bwr_size_bits / 8), sq_elem_ptr->bw_requirements_ptr->total_bw_required_bytes,
				oms_buffer_num_units_get (sq_elem_ptr->queue_ptr->buffer), sq_elem_ptr->queue_ptr->buffer);
			
			op_prg_odb_print_major (msg, OPC_NIL);
			}
		}	
		
	FOUT;
	}

WimaxT_Request_Element*
wimax_support_request_element_create (int bw_req_size_bits, int bw_req_size_symbols,  
	WimaxT_Request_Purpose purpose, WimaxT_Region region, WimaxT_Service_Flow * service_flow_ptr)
	{
	WimaxT_Request_Element*	bwr_ptr;
	
	/** Creates a BW request queue element.				**/
	FIN_MT (wimax_support_request_element_create);
	
	/* Allocate memory for the new BW request element 	*/
	/* that is admitted in the scheduler system.		*/
	bwr_ptr = (WimaxT_Request_Element *) op_prg_pmo_alloc (bw_request_q_element_pmh);
	
	/* Assign all values indicated in the function 		*/
	/* arguments.										*/
	bwr_ptr->bwr_size_bits 			= 	bw_req_size_bits;
	bwr_ptr->bwr_size_symbols		= 	bw_req_size_symbols;	
	bwr_ptr->conn_id				=	service_flow_ptr->cid;
	bwr_ptr->source_module_objid 	= 	service_flow_ptr->src_mac_objid;
	bwr_ptr->purpose				= 	purpose; 
	bwr_ptr->region					= 	region;
	bwr_ptr->service_flow_ptr       =   service_flow_ptr;
	bwr_ptr->extra_info_ptr			= 	OPC_NIL;
	
	/* These fields will be assigned later, for now		*/
	/* assign initial values.							*/
	bwr_ptr->transmission_delay		= 	0;
	
	/* Initialize the information about the control 	*/
	/* module to NONE.									*/
	bwr_ptr->mgmt_info.module_ptr = OPC_NIL;
	bwr_ptr->mgmt_info.module_id = WimaxC_None;	
	
	FRET (bwr_ptr);
	}


void
wimax_support_request_element_destroy (WimaxT_Request_Element** bwr_pptr)
	{
	WimaxT_Request_Element*			req_element;
	
	/** TO destroy a BW request element.				**/
	FIN (wimax_support_request_element_destroy ());
	
	req_element = *bwr_pptr;
	
	/* If this request element has extra_info, destroy it			*/
	if (req_element->extra_info_ptr != OPC_NIL)
		{
		List*					extra_info_lptr;
		WimaxT_IE*				ie_ptr;
		WimaxT_IE_Dim_Type4*	dim4_ptr;
		
		extra_info_lptr = (List*) req_element->extra_info_ptr;
		if (extra_info_lptr)
			{
			while (op_prg_list_size (extra_info_lptr) > 0)
				{
				ie_ptr = (WimaxT_IE *) op_prg_list_remove (extra_info_lptr, OPC_LISTPOS_HEAD);
				dim4_ptr = (WimaxT_IE_Dim_Type4*) ie_ptr->dimensions_ptr;
			
				/* Free the subburst segment information		*/
				op_prg_mem_free (dim4_ptr->sim_pk_frag_info);
			
				/* Free the dim_ptr								*/
				op_prg_mem_free (dim4_ptr);
				
				/* A type 4 IE may also be carrying HARQ info with it.	*/
				if (ie_ptr->harq_info_ptr != OPC_NIL)
					op_prg_mem_free (ie_ptr->harq_info_ptr);
			
				/* finally the GPC IE can be carrying a small request element with it. Destroy it.	*/
				if (ie_ptr->req_elem_ptr != OPC_NIL)
					{
					op_prg_mem_free (ie_ptr->req_elem_ptr);
					ie_ptr->req_elem_ptr = OPC_NIL;
					}
			
				/* Free the IE									*/
				op_prg_mem_free (ie_ptr);	
				}
		
			/* Free the list			*/
			op_prg_list_free (extra_info_lptr);
			op_prg_mem_free (extra_info_lptr);
			}
		req_element->extra_info_ptr = OPC_NIL;
		}
	
	/* Deallocate the memory used by the BW request 	*/
	/* element.											*/
	op_prg_mem_free (*bwr_pptr);
	
	FOUT;
	}

double
wimax_support_delivery_time_extract (WimaxT_IE* ie_elem_ptr, const WimaxT_Phy_Profile* phy_ptr)
	{
	double 					time 			= 0.0; 
	WimaxT_IE_Dim_Type1*	dim1_ptr		= OPC_NIL; 
	WimaxT_IE_Dim_Type2*	dim2_ptr 		= OPC_NIL; 
	WimaxT_IE_Dim_Type3*	dim3_ptr 		= OPC_NIL; 
	WimaxT_IE_Dim_Type4*	dim4_ptr 		= OPC_NIL;
	
	/* Extract the time between the beginning of the frame */
	/* and the start of delivery of the given IE. 		   */
	FIN_MT (wimax_support_delivery_time_extract (ie_elem_ptr)); 
	
	/* With efficiency-off, ignore all frequency parameters  */
	if (ie_elem_ptr->dimension_type == WimaxC_IE_Type1)
		{
		dim1_ptr = (WimaxT_IE_Dim_Type1*) ie_elem_ptr->dimensions_ptr; 
		time = (double)dim1_ptr->start_seconds; 
		}
	else if (ie_elem_ptr->dimension_type == WimaxC_IE_Type2)
		{
		dim2_ptr = (WimaxT_IE_Dim_Type2*) ie_elem_ptr->dimensions_ptr; 
		time = (double)dim2_ptr->start_seconds; 
		}
	else if (ie_elem_ptr->dimension_type == WimaxC_IE_Type3)
		{
		dim3_ptr = (WimaxT_IE_Dim_Type3*) ie_elem_ptr->dimensions_ptr; 
		time     = (double)dim3_ptr->start_seconds; 
		}
	else if (ie_elem_ptr->dimension_type == WimaxC_IE_Type4)
		{
		/* In this case, multiple subbursts may be carried. Start time is still the time of start of 1st subburst	*/
		dim4_ptr = (WimaxT_IE_Dim_Type4*) ie_elem_ptr->dimensions_ptr;
		time = dim4_ptr->sim_pk_frag_info[0].start_seconds; 
		}
	
	FRET (time); 
	}


void
wimax_support_grant_to_data_plane_give (void* grant_ptr)
	{
	/** Inform the node that sent the BW request about	**/
	/** the granted resources.							**/ 
	FIN (wimax_support_grant_to_data_plane_give (grant_ptr));
	
	/* This function covers the efficiency-on and -off cases under */
	/* the same cover. 											   */
	if (global_efficiency_on)
		{
		WimaxT_Request_Element*			bw_req_elem_ptr 	= OPC_NIL;
		
		bw_req_elem_ptr = (WimaxT_Request_Element*) grant_ptr; 
		
		/* Install the state associated with this event.	*/
		/* The BW grant information is associated as the 	*/
		/* event's state.									*/
		op_ev_state_install (bw_req_elem_ptr, wimax_support_req_grant_svc_print_proc);
		
		/* Deliver a remote interrupt to the module that	*/
		/* requested this grant.							*/
		op_intrpt_schedule_remote (op_sim_time (), WIMAXC_GRANT_ARRIVAL, bw_req_elem_ptr->source_module_objid);
		}
	else 		
		{ 
		List*					ie_elem_lptr	= OPC_NIL; 
		
		/* With efficiency-off, we expect to receive a list of IEs. */
		/* These IE are on per data CID. They may result from   	*/
		/* GPSS scheduling of per basic CID grants. Or from delivery*/
		/* of grants locally from the BS control to the BS MAC.     */
		ie_elem_lptr = (List*) grant_ptr; 
		
		/* Insert this list in event state for delivery to the MAC */
		op_ev_state_install (ie_elem_lptr, wimax_support_ie_grant_svc_print_proc); 
		
		/* Deliver a remote interrupt to the module that requested */
		/* this grant. We assume this function is called from the  */
		/* control process that is a child of the MAC for which    */
		/* the grants are destined. This happens in two cases: 	   */
		/* 1. When grants arising from UL-MAP are delivered by the */
		/* 	  the SS control process that received the UL-MAP.     */
		/* 2. When grants arising from DL-MAP are delivered by the */
		/* 	  BS control directly to the MAC process in the BS.    */
		op_intrpt_schedule_remote (op_sim_time(), WIMAXC_GRANT_ARRIVAL, op_id_self()); 
		}
	
	/* Clean up the event state for next interrupt.		*/
	op_ev_state_install (OPC_NIL, OPC_NIL); 

	FOUT;
	}

void
wimax_support_req_grant_svc_print_proc (const void* state_ptr, PrgT_List* dump_lptr)
	{
	char							line [256];
	WimaxT_Request_Element* 		bw_grant_ptr;

	/** Print the contents of a grant notification.		**/
	FIN_MT (wimax_support_sched_grant_svc_print_proc (state_ptr, dump_lptr));

	/* Cast the state_ptr to the correct type.			*/
	bw_grant_ptr = (WimaxT_Request_Element *) state_ptr;

	sprintf (line, "Connection ID            [%d]", bw_grant_ptr->conn_id);
	prg_list_insert (dump_lptr, prg_string_copy (line), PRGC_LISTPOS_TAIL);
	
	sprintf (line, "BW grant size in symbols [%d]", bw_grant_ptr->bwr_size_symbols);
	prg_list_insert (dump_lptr, prg_string_copy (line), PRGC_LISTPOS_TAIL);

	sprintf (line, "BW grant size in bytes   [%d]", bw_grant_ptr->bwr_size_bits);
	prg_list_insert (dump_lptr, prg_string_copy (line), PRGC_LISTPOS_TAIL);

	sprintf (line, "End of transmission      [%f]", bw_grant_ptr->transmission_delay);
	prg_list_insert (dump_lptr, prg_string_copy (line), PRGC_LISTPOS_TAIL);

	FOUT;
	}

void
wimax_support_objid_print_proc (const void* state_ptr, PrgT_List* dump_lptr)
	{
	char						line [256];
	Objid*						ss_objid_ptr; 
	
	/** Print the contents of an disconnected SS's objid notification 	**/
	FIN (wimax_support_objid_print_proc (state_ptr, dump_lptr)); 
	
	ss_objid_ptr = (Objid*) state_ptr; 
	sprintf (line, "Objid            [%d]", (int) *ss_objid_ptr);
	prg_list_insert (dump_lptr, prg_string_copy (line), PRGC_LISTPOS_TAIL);

	FOUT; 
	}


void
wimax_support_ie_grant_svc_print_proc (const void* state_ptr, PrgT_List* dump_lptr)
	{
	char						line [256];
	List*						ie_lptr; 
	WimaxT_IE*					ie_ptr; 
	int							num_ie; 
	int							i; 
	
	/** Print the contents of a grant notification 	**/
	FIN_MT (wimax_support_sched_grant_svc_print_proc (state_ptr, dump_ptr)); 
	
	/* Cast the state_ptr to the correct type.			*/
	ie_lptr = (List*) state_ptr;
	
	/* We are expecting a list of IEs. */
	num_ie = op_prg_list_size (ie_lptr); 
	
	for (i = 0; i < num_ie; i++)
		{
		/* Extract each IE one by one and print */
		ie_ptr = (WimaxT_IE*) op_prg_list_access (ie_lptr, OPC_LISTPOS_HEAD); 
		
		sprintf (line, "Connection ID            [%d]", ie_ptr->cid);
		prg_list_insert (dump_lptr, prg_string_copy (line), PRGC_LISTPOS_TAIL);
		
		sprintf (line, "Purpose					 [%d]", ie_ptr->purpose);
		prg_list_insert (dump_lptr, prg_string_copy (line), PRGC_LISTPOS_TAIL);
	
		sprintf (line, "BW grant size in symbols [%d]", ie_ptr->req_elem_ptr->bwr_size_symbols);
		prg_list_insert (dump_lptr, prg_string_copy (line), PRGC_LISTPOS_TAIL);
	
		sprintf (line, "BW grant size in bytes   [%d]", ie_ptr->req_elem_ptr->bwr_size_bits);
		prg_list_insert (dump_lptr, prg_string_copy (line), PRGC_LISTPOS_TAIL);

		sprintf (line, "End of transmission      [%f]", ie_ptr->req_elem_ptr->transmission_delay);
		prg_list_insert (dump_lptr, prg_string_copy (line), PRGC_LISTPOS_TAIL);
		}
	
	FOUT; 
	}

void
wimax_mac_support_dequeue_stat_update (WimaxT_Shaper_Queue_Elem* sq_elem_ptr, Packet* pkptr)
	{
	double						current_time;
	double						enqueue_time;
	double						queue_delay;
	WimaxT_Service_Flow*		sf_ptr = OPC_NIL; 

	/** Update data queue size  and queuing delay statistics .	**/
	FIN (wimax_mac_dequeue_stat_update ());

	/* Check that the packet is valid.							*/
	if (pkptr == OPC_NIL)
		FOUT;

	sf_ptr = sq_elem_ptr->service_flow_ptr; 
	
	/* Get the current time.									*/
	current_time = op_sim_time ();
	
	/* Get the time when the packet was inserted into the 		*/
	/* queue.													*/
	enqueue_time = op_pk_stamp_time_get (pkptr);
	
	/* Compute the queuing delay.								*/
	queue_delay = current_time - enqueue_time;
	
	/* Write the queuing delay in seconds.						*/
	Oms_Dim_Stat_Write (sf_ptr->tx_stat_handle_array [WimaxC_Queuing_Delay_Sec], queue_delay);
	
	/* Also, update the queue size statistics.					*/
	wimax_mac_support_queue_size_stat_update (sq_elem_ptr);

	FOUT;
	}

void
wimax_mac_support_queue_size_stat_update (WimaxT_Shaper_Queue_Elem* sq_elem_ptr)
	{
	WimaxT_Service_Flow* sf_ptr = OPC_NIL; 
	
	/** Update data queue size statistics .	**/
	FIN_MT (wimax_mac_queue_size_stat_update ());
	
	/* Cache the service flow. */
	sf_ptr = sq_elem_ptr->service_flow_ptr; 
	
	/* Write the statistic in bytes.							*/
	Oms_Dim_Stat_Write (sf_ptr->tx_stat_handle_array [WimaxC_Queue_Size_Bytes],
		(double) oms_buffer_num_units_get (sq_elem_ptr->queue_ptr->buffer));
	
	/* Write the statistic in packets.							*/						
	Oms_Dim_Stat_Write (sf_ptr->tx_stat_handle_array [WimaxC_Queue_Size_Packets], 
		(double) oms_buffer_num_elements_get (sq_elem_ptr->queue_ptr->buffer)); 

	FOUT;					
	}

void
wimax_support_mux_connections_print (WimaxT_Multiplexer*		mux_ptr)
	{
	PrgT_List*						conn_lptr 		= OPC_NIL; 
	int								num_cid  		= 0; 
	int								i; 
	char							msg [256]; 
	WimaxT_Shaper_Queue_Elem*		sq_elem_ptr 	= OPC_NIL; 
	WimaxT_Service_Flow*			svc_flow_ptr 	= OPC_NIL; 

	/* Printing all the connections multiplexed out of */
	/* the MAC. 									   */
	FIN_MT (wimax_support_mux_connections_print (mux_ptr)); 
	
	if (OPC_NIL == mux_ptr)
		FOUT; 
	
	op_prg_odb_print_major ("Connections leaving from this Wimax MAC:", OPC_NIL); 
	
	conn_lptr = prg_bin_hash_table_item_list_get (mux_ptr->per_cid_index_hashtbl_ptr);
	num_cid = prg_list_size (conn_lptr);
	
	for (i = 0; i < num_cid; i++)
		{
		sq_elem_ptr = (WimaxT_Shaper_Queue_Elem*) prg_list_remove (conn_lptr, OPC_LISTPOS_HEAD); 
		svc_flow_ptr = sq_elem_ptr->service_flow_ptr; 
		
		if (svc_flow_ptr->direction == WimaxC_Direction_UL)
			{
			sprintf (msg, "UL data connection CID (%d)/basic CID (%d) of service class (%s) going to (%s).", 
				svc_flow_ptr->cid, svc_flow_ptr->basic_cid, svc_flow_ptr->service_class_name, svc_flow_ptr->dest_node_name_ptr); 
			}
		else
			{
			sprintf (msg, "DL data connection CID (%d)/basic CID (%d) of service class (%s) going to (%s).", 
				svc_flow_ptr->cid, svc_flow_ptr->basic_cid, svc_flow_ptr->service_class_name, svc_flow_ptr->dest_node_name_ptr); 
			}
	
		op_prg_odb_print_minor (msg, OPC_NIL); 
		}
	
	prg_list_free (conn_lptr); 
	prg_mem_free (conn_lptr); 
	
	FOUT; 
	}

void
wimax_support_demux_connections_print (WimaxT_Demultiplexer*  demux_ptr)
	{
	PrgT_List*						conn_lptr 		= OPC_NIL; 
	int								num_cid 		= 0; 
	int								i				= 0; 
	WimaxT_Receiver_Conn_Element*	receiver_ptr	= OPC_NIL; 
	WimaxT_Service_Flow*			svc_flow_ptr	= OPC_NIL; 
	char							msg [256];
	
	/* Printing connections coming into this node */
	FIN_MT (wimax_support_demux_connections_print (demux_ptr)); 
	
	if (OPC_NIL == demux_ptr)
		FOUT; 
	
	op_prg_odb_print_major ("Connections coming into this Wimax MAC:", OPC_NIL); 
	conn_lptr = prg_bin_hash_table_item_list_get (demux_ptr->per_cid_index_hashtbl_ptr); 
	num_cid = prg_list_size (conn_lptr);
	
	for (i = 0; i < num_cid; i++)
		{
		receiver_ptr = (WimaxT_Receiver_Conn_Element*) prg_list_remove (conn_lptr, OPC_LISTPOS_HEAD); 
		svc_flow_ptr = receiver_ptr->service_flow_ptr; 
		if (svc_flow_ptr->direction == WimaxC_Direction_UL)
			{
			sprintf (msg, "UL data connection CID (%d)/basic CID (%d) of service class (%s) coming from (%s).", 
				svc_flow_ptr->cid, svc_flow_ptr->basic_cid, svc_flow_ptr->service_class_name, svc_flow_ptr->src_node_name_ptr); 
			}
		else
			{
			sprintf (msg, "DL data connection CID (%d)/basic CID (%d) of service class (%s) coming from (%s).", 
				svc_flow_ptr->cid, svc_flow_ptr->basic_cid, svc_flow_ptr->service_class_name, svc_flow_ptr->src_node_name_ptr); 
			}
		}

	
	op_prg_list_free (conn_lptr); 
	op_prg_mem_free (conn_lptr); 
	
	FOUT; 
	}

void*
wimax_support_map_hash_element_insert (WimaxT_Map* map_ptr, void* elem_vptr, int cid, int purpose)
	{
	WimaxT_Map_Hash_Key bin_key;
	void*				old_value_vptr = OPC_NIL;
	
	/** Inserts an element (void*) into the MAP hash table.		**/
	/** The insertion key is binary and is build with the cid	**/	
	/** and the purpose values.									**/
	FIN_MT (wimax_support_map_hash_element_insert ());

	/* Store the cid and purpose values in the structure that 	*/
	/* will be used as binary key.								*/
	bin_key.cid 		= cid;
	bin_key.purpose 	= purpose;
	
	/* Insert the element into the bin hash.					*/
	prg_bin_hash_table_item_insert (map_ptr->hash_ptr, (WimaxT_Map_Hash_Key*) &bin_key, elem_vptr, &old_value_vptr);

	/* Return the old value read by the previous call.			*/
	FRET (old_value_vptr);
	}

void*
wimax_support_map_hash_element_get (const WimaxT_Map* map_ptr, int cid, int purpose)
	{
	WimaxT_Map_Hash_Key bin_key;
	void*				value_vptr;

	/** Gets an element (void*) from the MAP hash table.		**/
	/** The hash key is binary and is build with the cid		**/	
	/** and the purpose values.									**/
	FIN_MT (wimax_support_map_hash_element_get ());

	if (map_ptr == OPC_NIL)
		FRET (OPC_NIL);

	/* Store the cid and purpose values in the structure that 	*/
	/* will be used as binary key.								*/
	bin_key.cid 		= cid;
	bin_key.purpose 	= purpose;
	
	/* Get the element that corresponds to the key.				*/
	value_vptr = (void*) prg_bin_hash_table_item_get(map_ptr->hash_ptr, (WimaxT_Map_Hash_Key*) &bin_key); 

	/* Return the element.										*/
	FRET (value_vptr);
	}

WimaxT_Ranging_State*
wimax_support_ranging_state_create (WimaxT_BS_Params* serving_bs_params_ptr, Objid ss_mac_objid)
	{
	WimaxT_Ranging_State* 	rng_state_ptr = OPC_NIL; 
	Objid					compound_attr_objid; 
	Objid					timers_cattr_objid; 
	
	/* This creates a new ranging state. A ranging state is */
	/* needed in the data plane. 							*/
	FIN (wimax_support_ranging_state_create (serving_bs_params_ptr, ss_mac_objid)); 
	
	rng_state_ptr = (WimaxT_Ranging_State*) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_Ranging_State)); 
	
	/* Parse the T3 timer. */
	op_ima_obj_attr_get_objid (ss_mac_objid, "SS Parameters", &compound_attr_objid);
	compound_attr_objid = op_topo_child (compound_attr_objid, OPC_OBJTYPE_GENERIC, 0); 
	op_ima_obj_attr_get_objid (compound_attr_objid, "Timers", &timers_cattr_objid); 
	timers_cattr_objid = op_topo_child (timers_cattr_objid, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get_dbl (timers_cattr_objid, "T3", &rng_state_ptr->t3); 
	op_ima_obj_attr_get_dbl (timers_cattr_objid, "T4", &rng_state_ptr->t4); 
	
	/* The T3 attribute is in ms, adjust it to seconds */
	rng_state_ptr->t3 /= MILLISECONDS_TO_ONE_SECOND; 
	
	/* Parse the maximum number of retries. */
	op_ima_obj_attr_get_int32 (compound_attr_objid, "Contention Ranging Retries", &rng_state_ptr->max_retries); 
	
	/* Initialize the backoff state for ranging */
	rng_state_ptr->current_backoff_slots = 0; 
	rng_state_ptr->current_window_slots  = 0; 
	rng_state_ptr->min_window_slots 	  = serving_bs_params_ptr->rng_backoff_start; 
	rng_state_ptr->max_window_slots 	  = serving_bs_params_ptr->rng_backoff_end; 
	rng_state_ptr->num_retries = 0; 
	
	FRET (rng_state_ptr); 
	}


void
wimax_support_ranging_state_reset (WimaxT_Ranging_State* rng_state_ptr)
	{
	
	/* If the ranging state is already created, call this */
	/* function to reset some of its fields, before a new */
	/* ranging round (initial + periodic) begins. 		  */
	FIN (wimax_support_ranging_state_reset (rng_state_ptr)); 
	
	if (OPC_NIL == rng_state_ptr) FOUT; 
	
	op_ev_cancel_if_valid (rng_state_ptr->t3_evhandle); 
	op_ev_cancel_if_valid (rng_state_ptr->t4_evhandle); 
	
	rng_state_ptr->current_backoff_slots = 0; 
	rng_state_ptr->current_window_slots  = 0; 
	rng_state_ptr->num_retries = 0; 

	FOUT; 
	}


WimaxT_Service_Flow*
wimax_support_bcid_flow_generate (WimaxT_CID basic_cid, WimaxT_Data_Plane_Config* data_plane_ptr, 
	Objid dest_mac_objid, WimaxT_MAC_Address dest_mac_address, 
	Objid src_mac_objid, WimaxT_MAC_Address src_mac_address, 
	int src_instrm_index, int dest_instrm_index, 
	char* src_nodename_ptr, char* dest_nodename_ptr)
	{
	WimaxT_Service_Flow* 		service_flow_ptr = OPC_NIL; 
	
	/* This function allocates the service flow corresponding	*/
	/* to a Basic CID control connection. The Basic CID 		*/
	/* connections - like any control connections - does not    */
	/* rely on parsed attributes to populate its properties.    */
	/* Instead, the Basic CID service flow is generated with    */
	/* default parameters. 										*/
	FIN (wimax_support_bcid_flow_generate (basic_cid)); 
	
	/* Allocate the service flow. */
	service_flow_ptr = (WimaxT_Service_Flow*) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_Service_Flow));
	
	/* Store a reference to the data plane configuration. */
	service_flow_ptr->data_plane_info_ptr = data_plane_ptr; 
	
	/* SFID is defined as default. */
	service_flow_ptr->sfid 				  = 0; 
	
	/* This is a bi-directional control connection. */
	service_flow_ptr->direction 		  = WimaxC_Direction_Both; 
	service_flow_ptr->service_class_name  = prg_string_copy (WIMAX_SERVICE_CLASS_BASIC_CID); 
	service_flow_ptr->class_id			  = WIMAX_CLASS_ID_BCID; 
	service_flow_ptr->idle_time 		  = WIMAX_IDLE_TIME_INFINITE; 
	service_flow_ptr->avg_sdu_size 			= 1500*8; 
	service_flow_ptr->mod_info_pptr = (WimaxT_Modulation_Info **) op_prg_mem_alloc (sizeof (WimaxT_Modulation_Info*));
	*(service_flow_ptr->mod_info_pptr)  		= &(global_mod_info_ptr [0]);   /* Assume QPSK, for now */
	service_flow_ptr->coding_info_pptr = (WimaxT_Coding_Info **) op_prg_mem_alloc (sizeof (WimaxT_Coding_Info*));
	*(service_flow_ptr->coding_info_pptr)		= &(global_coding_info_ptr [0]); /* Assume 1/2 coding rate for now */
	service_flow_ptr->is_amc_enabled        = OPC_FALSE;
	
	/* The Basic CID is assigned Best Effort scheduling type. */
	/* This means its bandwidth requests from the SS go 	  */
	/* through the same regime as any other Best Effort's     */
	/* requests. However, once at the BS, the Basic CID is    */
	/* given strict priority over all other scheduling types. */
	service_flow_ptr->params_ptr = (WimaxT_SF_Params*) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_SF_Params)); 
	service_flow_ptr->params_ptr->scheduling_type = WimaxC_Best_Effort; 
	service_flow_ptr->params_ptr->min_reserved_traffic_rate = 0; 
	service_flow_ptr->params_ptr->max_latency = WIMAXC_INVALID_LATENCY; 
	service_flow_ptr->max_data_buffer_size_bytes = 64000;
	
	/* Set the CID of this flow to Basic CID */
	service_flow_ptr->cid  				= basic_cid;
	service_flow_ptr->old_cid			= basic_cid;
	service_flow_ptr->basic_cid  		= basic_cid; 
	
	/* Set the source/destination elements of this Basic CID */
	/* service flow. 										 */
	service_flow_ptr->dest_mac_objid 	= dest_mac_objid; 
	service_flow_ptr->dest_mac_addr 	= dest_mac_address; 
	service_flow_ptr->src_mac_objid  	= src_mac_objid; 
	service_flow_ptr->src_instrm_index  = src_instrm_index; 
	service_flow_ptr->dest_instrm_index = dest_instrm_index; 
	
	/* Set source and destination node names for statistic annotation purposes. */
	service_flow_ptr->src_node_name_ptr 	= src_nodename_ptr; 
	service_flow_ptr->dest_node_name_ptr 	= dest_nodename_ptr; 

	/* No fragmentation on control connections. */
	service_flow_ptr->frag_pack_enabled = OPC_FALSE; 
	
	/* No HARQ									*/
	service_flow_ptr->harq_conn_params_ptr = OPC_NIL;

#ifndef OPD_NO_DEBUG	
	if (op_prg_odb_ltrace_active ("wimax_ho"))
		{
		char msg[256];
		sprintf (msg, "svc_flow_ptr[%p] svc_class[%s] Basic CID[%d] ss_info_ptr[%p]", 
			service_flow_ptr, service_flow_ptr->service_class_name, service_flow_ptr->basic_cid,
			service_flow_ptr->ss_info_ptr);
		op_prg_odb_print_major ("Creating BASIC CID service flow", msg, OPC_NIL); 
		}
#endif	
	FRET (service_flow_ptr); 
	}

void
wimax_support_bcid_flow_update (WimaxT_Service_Flow* service_flow_ptr, WimaxT_CID basic_cid, WimaxT_Data_Plane_Config* data_plane_ptr, 
	Objid dest_mac_objid, WimaxT_MAC_Address dest_mac_address, 
	Objid src_mac_objid, WimaxT_MAC_Address src_mac_address, 
	int src_instrm_index, int dest_instrm_index, 
	char* src_nodename_ptr, char* dest_nodename_ptr)
	{

	/* This function allocates the service flow corresponding	*/
	/* to a Basic CID control connection. The Basic CID 		*/
	/* connections - like any control connections - does not    */
	/* rely on parsed attributes to populate its properties.    */
	/* Instead, the Basic CID service flow is generated with    */
	/* default parameters. 										*/
	FIN (wimax_support_bcid_flow_generate (basic_cid)); 
	
	/* Store a reference to the data plane configuration. */
	service_flow_ptr->data_plane_info_ptr = data_plane_ptr; 
	
	/* Set the CID of this flow to Basic CID */
	service_flow_ptr->cid  				= basic_cid; 
	service_flow_ptr->basic_cid  		= basic_cid; 
	service_flow_ptr->old_cid  			= basic_cid;
	
	/* Set the source/destination elements of this Basic CID */
	/* service flow. 										 */
	service_flow_ptr->dest_mac_objid 	= dest_mac_objid; 
	service_flow_ptr->dest_mac_addr 	= dest_mac_address; 
	service_flow_ptr->src_mac_objid  	= src_mac_objid; 
	service_flow_ptr->src_instrm_index  = src_instrm_index; 
	service_flow_ptr->dest_instrm_index = dest_instrm_index; 
	
	/* Set source and destination node names for statistic annotation purposes. */
	service_flow_ptr->src_node_name_ptr 	= src_nodename_ptr; 
	service_flow_ptr->dest_node_name_ptr 	= dest_nodename_ptr; 

#ifndef OPD_NO_DEBUG	
	if (op_prg_odb_ltrace_active ("wimax_ho"))
		{
		char msg[256];
		sprintf (msg, "svc_flow_ptr[%p] svc_class[%s] Basic CID[%d] ss_info_ptr[%p]", 
			service_flow_ptr, service_flow_ptr->service_class_name, service_flow_ptr->basic_cid,
			service_flow_ptr->ss_info_ptr);
		op_prg_odb_print_major ("Updating BASIC CID service flow", msg, OPC_NIL); 
		}
#endif	
	FOUT; 
	}

WimaxT_Service_Flow*
wimax_support_broadcast_flow_generate (WimaxT_SFID sfid, WimaxT_Data_Plane_Config* data_plane_ptr, int instrm_index, 
	Objid ss_mac_objid, Objid bs_mac_objid)
	{
	WimaxT_Service_Flow* service_flow_ptr = OPC_NIL; 

	/* Generate a broadcast service flow, either for uplink or for downlink. */
	FIN (wimax_support_broadcast_flow_generate (sfid, data_plane_config_ptr)); 
	
	/* Allocate the service flow. */
	service_flow_ptr = (WimaxT_Service_Flow*) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_Service_Flow)); 
	
	/* Store a reference to the data plane configuration. */
	service_flow_ptr->data_plane_info_ptr = data_plane_ptr; 
	
	/* Assign the sfid. */
	service_flow_ptr->sfid = sfid; 
	
	/* Assign an explicit CID for broadcast only */
	service_flow_ptr->cid = WIMAX_CID_BCAST_ALL;
	service_flow_ptr->old_cid = WIMAX_CID_BCAST_ALL;
	
	/* Set other members of the service flow. */
	service_flow_ptr->direction = ((sfid == WIMAX_SFID_BCAST_UL) ? WimaxC_Direction_UL: WimaxC_Direction_DL); 
	
	/* The service class name is in one-to-one correspondence with the */
	/* service class id. Here, a special pair is used for broadcast.   */
	service_flow_ptr->service_class_name = prg_string_copy (WIMAX_SERVICE_CLASS_BROADCAST); 
	service_flow_ptr->class_id			 = WIMAX_CLASS_ID_BCAST; 
	
	/* Set some default values for all other service flow members. */
	service_flow_ptr->idle_time			 = WIMAX_IDLE_TIME_INFINITE; 
	service_flow_ptr->avg_sdu_size		 = 1500*8; 
	service_flow_ptr->mod_info_pptr = (WimaxT_Modulation_Info **) op_prg_mem_alloc (sizeof (WimaxT_Modulation_Info*));
	*(service_flow_ptr->mod_info_pptr)  		= &(global_mod_info_ptr [0]);   /* Assume QPSK, for now */
	service_flow_ptr->coding_info_pptr = (WimaxT_Coding_Info **) op_prg_mem_alloc (sizeof (WimaxT_Coding_Info*));
	*(service_flow_ptr->coding_info_pptr)		= &(global_coding_info_ptr [0]); /* Assume 1/2 coding rate for now */
	service_flow_ptr->is_amc_enabled        = OPC_FALSE;
	service_flow_ptr->params_ptr		 = (WimaxT_SF_Params*) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_SF_Params)); 
	service_flow_ptr->params_ptr->scheduling_type = WimaxC_Best_Effort; 
	service_flow_ptr->params_ptr->min_reserved_traffic_rate = 0; 
	service_flow_ptr->params_ptr->max_latency = WIMAXC_INVALID_LATENCY; 
	service_flow_ptr->max_data_buffer_size_bytes = 64000; 
	
	if (WimaxC_Direction_UL == service_flow_ptr->direction)
		{
		/* If this flow is UL, set BS MAC module objid. */
		if (OPC_OBJID_INVALID!= bs_mac_objid)
			{
			service_flow_ptr->dest_mac_objid	= bs_mac_objid;
			
			/* For stat annotation purposes, on the uplink, we let the */
			/* destination be the BS, since broadcast from SS to SS is */
			/* not possible anyways. 								   */
			service_flow_ptr->dest_node_name_ptr = data_plane_ptr->bs_params_ptr->bs_name_str;
			}
		else
			{
			service_flow_ptr->dest_mac_objid = OPC_OBJID_INVALID; 
			service_flow_ptr->dest_node_name_ptr = prg_string_copy ("Unknown BS"); 
			}
		
		/* Destination must be MAC broadcast, because the 		*/
		/* classification procedure relies on the destination 	*/
		/* MAC to find the connection. 							*/
		service_flow_ptr->dest_mac_addr     = MAC_BROADCAST_ADDR; 
		
		/* For stat annotation purposes, on the uplink, we let the */
		/* destination be the BS, since broadcast from SS to SS is */
		/* not possible anyways. 								   */
		service_flow_ptr->dest_node_name_ptr = data_plane_ptr->bs_params_ptr->bs_name_str; 
		
		/* Also set this MAC objid for the benefit of the grant	  */
		/* making mechanism in the BS. 							  */
		service_flow_ptr->src_mac_objid		 = ss_mac_objid; 
		service_flow_ptr->src_instrm_index   = instrm_index; 
		service_flow_ptr->src_node_name_ptr  = data_plane_ptr->node_name_str; 
		
		/* UL connections originate in the SS MAC and are destined */
		/* to the BS. For that reason, the destination instream    */
		/* index is that of a stream in the BS. Assume it is same  */
		/* as in the current node (passed as argument into this).  */ 
		service_flow_ptr->dest_instrm_index = instrm_index; 
		}
	else 
		{
		/* This is the case of a DL broadcast to all SS. Hence, 	*/
		/* set the destination as unknown. 							*/
		service_flow_ptr->dest_mac_objid	= OPC_OBJID_INVALID; 
		service_flow_ptr->dest_mac_addr		= MAC_BROADCAST_ADDR; 
		service_flow_ptr->dest_instrm_index = instrm_index; 
		
		/* This being a broadcast on the downlink, we cannot point  */
		/* to any particular destination. For stat annotation, we   */
		/* use "All" for destination. 								*/
		service_flow_ptr->dest_node_name_ptr = prg_string_copy ("All"); 
		
		if (OPC_OBJID_INVALID != bs_mac_objid)
			{
			/* The start of the connection is in the BS. */
			service_flow_ptr->src_mac_objid = bs_mac_objid; 
			service_flow_ptr->src_node_name_ptr = data_plane_ptr->bs_params_ptr->bs_name_str; 
			}
		else
			{
			service_flow_ptr->src_mac_objid = OPC_OBJID_INVALID; 
			service_flow_ptr->src_node_name_ptr = prg_string_copy ("Unknown BS"); 
			}
		
		service_flow_ptr->src_instrm_index = instrm_index; 
		}
	
	/* Never allow fragmentation and packing,	*/ 
	/* because MAPs cannot be fragmented.		*/
	service_flow_ptr->frag_pack_enabled = OPC_FALSE; 
	
	/* Set dropping probability to zero. 	   */
	service_flow_ptr->pdu_drop_probability	= 0.0; 
	
	/* ARQ parameters are not available for broadcast flows. */
	service_flow_ptr->arq_params_ptr		= OPC_NIL;
	
	/* HARQ parameters are not available for broadcast flows. */
	service_flow_ptr->harq_conn_params_ptr		= OPC_NIL; 
	
	FRET (service_flow_ptr); 
	}

void
wimax_support_admitted_flows_print (List* service_flow_lptr)
	{
	WimaxT_Admission_Element*	elem_ptr = OPC_NIL; 
	WimaxT_Service_Flow*   	svc_flow_ptr = OPC_NIL;
	int 				   	num_flows;
	int						i; 
	
	/* Prints the list of the admitted flows (the same */
	/* list on which the admission control report is   */
	/* based). 										   */
	FIN (wimax_support_admitted_flows_print (service_flow_lptr)); 
	
	if (OPC_NIL == service_flow_lptr)
		FOUT; 

	num_flows = op_prg_list_size (service_flow_lptr); 
	printf ("\n Number of admitted flows: %d", num_flows); 
	
	for (i = 0; i < num_flows; i++)
		{
		elem_ptr = (WimaxT_Admission_Element*) op_prg_list_access (service_flow_lptr, i); 
		if (OPC_NIL == elem_ptr) continue; 
	
		svc_flow_ptr = elem_ptr->service_flow_ptr; 
		
		printf ("\n Flow[%d/%p]: (cid:%d|bcid:%d|%s|%s)",
			i, svc_flow_ptr, svc_flow_ptr->cid, svc_flow_ptr->basic_cid,
			svc_flow_ptr->service_class_name, 
			((svc_flow_ptr->direction == WimaxC_Direction_UL)? "UL":"DL")); 
		}
	
	FOUT; 
	}


void
wimax_support_ertps_state_init (WimaxT_Ertps_State* ertps_state_ptr)
	{
	/** Initiliazes the allocation state of an ertPS service	**/
	/** flow.													**/
	FIN (wimax_support_ertps_state_init ());

	/* Initialize all values in the allocation state.			*/
	ertps_state_ptr->current_allocation_symbols = -1;	
	ertps_state_ptr->max_allocation_symbols = -1;
	ertps_state_ptr->last_evaluation_time = op_sim_time();	
	
	FOUT;
	}

WimaxT_UGS_Request_Injector*
wimax_support_ertps_bw_req_process (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_Service_Flow* service_flow_ptr, double allocation_per_frame_bits, int harq_channel, const WimaxT_Phy_Profile* phy_prof_ptr)
	{
	WimaxT_Admission_Element* 	adm_ctrl_elem_ptr;
	
	/** For ertPS service flows the BW requests arriving at the	**/
	/** BS will NOT be stored in the BW request queue system,	**/
	/** instead they directly affect the allocation already 	**/
	/** reserved for them (as UGS) modifying the information	**/
	/** in the BW grant inyector associated with it.			**/
	/** This function process BW requests for ertPS connections.**/
	FIN (wimax_support_ertps_bw_req_process ());
	
	/* Access the admission control element associated with this*/
	/* service flow.											*/
	adm_ctrl_elem_ptr = (WimaxT_Admission_Element*) wimax_support_adm_ctrl_element_hash_access 
		(data_plane_config_ptr, service_flow_ptr);
	
	/* Modify the allocation in the grant injector. 			*/
	wimax_support_ertps_allocation_change_process (adm_ctrl_elem_ptr->ugs_injector_ptr, allocation_per_frame_bits, harq_channel);

	FRET (adm_ctrl_elem_ptr->ugs_injector_ptr);
	}

void
wimax_support_ertps_allocation_change_process (WimaxT_UGS_Request_Injector* ertps_injector_ptr, double allocation_per_frame_size, int harq_channel)
	{
	/** Modify the injector allocation.							**/
	FIN (wimax_support_ertps_allocation_change_process ());
	
#ifndef OPD_NO_DEBUG		
	if (op_prg_odb_ltrace_active ("wimax_ertps"))
		{
		char msg[256];
		
		sprintf (msg, " CID[%d]   Previous alloc [%.6f]bits [%.6f]symbols , New alloc [%.6f] bits, period [%.8f]",  
			ertps_injector_ptr->service_flow_ptr->cid, ertps_injector_ptr->bwr_bits, ertps_injector_ptr->bwr_symbols,
			(double) allocation_per_frame_size, ertps_injector_ptr->period);
		
		op_prg_odb_print_major ("ertPS Injector: Changing Frame allocation size.", msg, OPC_NIL);
		}
#endif	
	
	/* The ertPS Tx entity explicitly inicated the new allocation*/
	/* size per frame, directly assign it to the injector.		*/	
	ertps_injector_ptr->bwr_bits = allocation_per_frame_size;
	
	/* HARQ consideration: If this injector was invoked in the face of HARQ retransmissions, we must store the appropriate HARQ channel.	*/
	/* Otherwise caller has passed the default value HARQC_INVALID_CHANNEL.																	*/
	ertps_injector_ptr->harq_channel = harq_channel;
	
	FOUT;
	}

void
wimax_support_adm_ctrl_element_hash_key_create (WimaxT_Service_Flow* svc_flow_ptr, char* hash_key_str)
	{
	/** Creates the hash key associated with admission control	**/
	/** elements. The key is produced using information 		**/
	/** contained in the service flow.							**/
	FIN (wimax_support_adm_ctrl_element_hash_key_create ());
	
	/* Check is this is not a broadcast connection.				*/ 
	if (svc_flow_ptr->sfid != WIMAX_SFID_BCAST_DL)
		{
		sprintf (hash_key_str, "%d%d-%d", svc_flow_ptr->sfid, (int) svc_flow_ptr->src_mac_objid, (int) svc_flow_ptr->dest_mac_objid); 
		}
	else
		{
		/* We need to make an exception for the downlink broadcast 	*/
		/* connection that is point-to-multipoint. Every multipoint */
		/* requests it, but we have to make sure it is established  */
		/* only once. We do this by setting its destination MAC to  */
		/* a special value, so all the requests will form same key. */
		sprintf (hash_key_str, "%d%d-%d", svc_flow_ptr->sfid,  (int) svc_flow_ptr->src_mac_objid, (int) OPC_OBJID_INVALID); 
		}
	
	FOUT;
	}
	
WimaxT_Admission_Element*	
wimax_support_adm_ctrl_element_hash_access (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_Service_Flow* svc_flow_ptr)
	{
	char hash_key [256];
	WimaxT_Admission_Element*	adm_ctrl_elem_ptr;
	
	/** Accesss admisson control elements that correspond to a		**/
	/** given service flow.											**/
	FIN (wimax_support_adm_ctrl_element_hash_access ());
	
	/* Obtain the key.												*/
	wimax_support_adm_ctrl_element_hash_key_create (svc_flow_ptr, hash_key);

	/* Access the admission control element.						*/
	adm_ctrl_elem_ptr = (WimaxT_Admission_Element*) prg_string_hash_table_item_get 
		(data_plane_config_ptr->admission_control_flow_hash_ptr, hash_key); 
		
	/* Return the admission control element.						*/
	FRET (adm_ctrl_elem_ptr);
	}

WimaxT_Admission_Element*	
wimax_support_adm_ctrl_element_hash_remove (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_Service_Flow* svc_flow_ptr)
	{
	char hash_key [256];
	WimaxT_Admission_Element*	adm_ctrl_elem_ptr;
	
	/** Accesss admisson control elements that correspond to a		**/
	/** given service flow.											**/
	FIN (wimax_support_adm_ctrl_element_hash_remove ());
	
	/* Obtain the key.												*/
	wimax_support_adm_ctrl_element_hash_key_create (svc_flow_ptr, hash_key);

	/* Access the admission control element.						*/
	adm_ctrl_elem_ptr = (WimaxT_Admission_Element*) prg_string_hash_table_item_remove 
		(data_plane_config_ptr->admission_control_flow_hash_ptr, hash_key); 
		
	/* Return the admission control element.						*/
	FRET (adm_ctrl_elem_ptr);
	}

void 
wimax_support_adm_ctrl_elements_remove_per_ss (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_CID basic_cid)
	{
	int							i;
	int 						list_size;
	WimaxT_Admission_Element* 	adm_ctrl_elem_ptr;
	double						previous_discounted_rate = 0.0; 
	WimaxT_Bs_Scheduler_Handle*	scheduler_ptr;


	/** This functions removes all flows from the admission control list**/
	/** that correspond to the given basic cid.							**/
	FIN (wimax_support_adm_ctrl_elements_remove_per_ss ());

	/* Get the number of flows admitted.								*/
	list_size = op_prg_list_size (data_plane_config_ptr->admission_control_flow_lptr);
	
#ifndef OPD_NO_DEBUG		
	if (op_prg_odb_ltrace_active ("wimax_ho"))
		{
		op_prg_odb_print_major ("Removing Admission Control Elements:", OPC_NIL);
		}
#endif	

	/* Clean the staging buffer for any pending grant for 				*/
	/* the given Basic CID.												*/
	wimax_support_bs_control_sched_bwr_remove_from_staging_buffer (data_plane_config_ptr->ul_bwr_scheduler_hdlptr, basic_cid);
	wimax_support_bs_control_sched_bwr_remove_from_staging_buffer (data_plane_config_ptr->dl_bwr_scheduler_hdlptr, basic_cid);
	
	/* Loop through the list of flows.									*/
	for (i = 0; i < list_size; i++)
		{
		/* Access the first element of the list.						*/
		adm_ctrl_elem_ptr = (WimaxT_Admission_Element *) op_prg_list_access (data_plane_config_ptr->admission_control_flow_lptr, i);
	
#ifndef OPD_NO_DEBUG		
		if (op_prg_odb_ltrace_active ("wimax_ho"))
			{
			char msg[256];
		
			sprintf (msg, " To remove Basic CID[%d] --> Check Admission Element for Basic CID [%d]",  
				basic_cid, adm_ctrl_elem_ptr->basic_cid);
		
			op_prg_odb_print_minor (msg, OPC_NIL);
			}
#endif	
		
		/* Check if the current admission control element matches the basic cid specified.	*/	
		if (adm_ctrl_elem_ptr->basic_cid == basic_cid)
			{
			/* Only if the element is currently admitted, release resources. */
			/* Otherwise, a rejected element does not use any resources.     */
			if (adm_ctrl_elem_ptr->is_admitted == OPC_TRUE)
				{
				/* Release capacity resources.								*/
				if ((global_efficiency_on) || (data_plane_config_ptr->admission_state_ptr->is_uldl_boundary_variable == OPC_TRUE))
					{
					/* Adjust the number of available symbols, 				*/
					/* after the release of the current flow.       		*/
					data_plane_config_ptr->admission_state_ptr->num_symbols_per_frame_free += adm_ctrl_elem_ptr->adm_ctrl_allocated_symbols;
					op_stat_write (data_plane_config_ptr->admission_state_ptr->free_capacity_symbols_all_stathdl, 
						((double) data_plane_config_ptr->admission_state_ptr->num_symbols_per_frame_free  /
								data_plane_config_ptr->admission_state_ptr->phy_profile_config_ptr->frame_duration)/1000000.0);					
					}
				else
					{
					/* Release resources from UL or DL.						*/
					if (adm_ctrl_elem_ptr->service_flow_ptr->direction == WimaxC_Direction_UL)
						{
						data_plane_config_ptr->admission_state_ptr->num_symbols_per_ul_free += adm_ctrl_elem_ptr->adm_ctrl_allocated_symbols; 
						op_stat_write (data_plane_config_ptr->admission_state_ptr->free_capacity_symbols_ul_stathdl,  
							((double) data_plane_config_ptr->admission_state_ptr->num_symbols_per_ul_free /
								data_plane_config_ptr->admission_state_ptr->phy_profile_config_ptr->frame_duration)/1000000.0);
						}
					else
						{
						data_plane_config_ptr->admission_state_ptr->num_symbols_per_dl_free += adm_ctrl_elem_ptr->adm_ctrl_allocated_symbols; 
						op_stat_write (data_plane_config_ptr->admission_state_ptr->free_capacity_symbols_dl_stathdl,  
							((double) data_plane_config_ptr->admission_state_ptr->num_symbols_per_dl_free /
								data_plane_config_ptr->admission_state_ptr->phy_profile_config_ptr->frame_duration)/1000000.0);
						}
					}
			
				/* Decrease the admitted capacity.							*/
				data_plane_config_ptr->admission_state_ptr->admitted_capacity_spf -=  adm_ctrl_elem_ptr->adm_ctrl_allocated_symbols;

				/* Select the correct scheduler.							*/
				if (adm_ctrl_elem_ptr->service_flow_ptr->direction == WimaxC_Direction_UL)
					{
					scheduler_ptr = data_plane_config_ptr->ul_bwr_scheduler_hdlptr;
					}
				else
					{
					scheduler_ptr = data_plane_config_ptr->dl_bwr_scheduler_hdlptr;				
					}
			
				/* Releasing a UGS connection has an effect on the			*/
				/* discounted rate used for in the grant-making mechanism. 	*/
				/* That is why we keep a separate tally of UGS space.    	*/
				if (WimaxC_UGS == adm_ctrl_elem_ptr->service_flow_ptr->params_ptr->scheduling_type || WimaxC_ertPS == adm_ctrl_elem_ptr->service_flow_ptr->params_ptr->scheduling_type)
					{
					data_plane_config_ptr->admission_state_ptr->total_symbols_ugs -= adm_ctrl_elem_ptr->adm_ctrl_allocated_symbols;
			
					/* Cache discounted rate, before updating it, in case 	*/
					/* we need it to display it in a trace. 			  	*/
					previous_discounted_rate = data_plane_config_ptr->admission_state_ptr->discounted_rate; 
			
					/* Recompute discounted rate.							*/
					data_plane_config_ptr->admission_state_ptr->discounted_rate = 
					(data_plane_config_ptr->admission_state_ptr->num_symbols_per_frame - data_plane_config_ptr->admission_state_ptr->total_symbols_ugs)
						/(data_plane_config_ptr->admission_state_ptr->phy_profile_config_ptr->frame_duration);   
#ifndef OPD_NO_DEBUG	
					if (WIMAX_TRACE_ADMISSION_CONTROL)
						{
						char 	msg [256]; 
						
						sprintf (msg, "A UGS connection is released with (%d) symbols per frame on (%.0f) frames per second.",
							adm_ctrl_elem_ptr->adm_ctrl_allocated_symbols, data_plane_config_ptr->admission_state_ptr->phy_profile_config_ptr->frame_duration); 
						op_prg_odb_print_major (msg, OPC_NIL); 
					
						sprintf(msg, "This brings back %.0f symbols/second from discounted rate.", 
							adm_ctrl_elem_ptr->adm_ctrl_allocated_symbols * data_plane_config_ptr->admission_state_ptr->phy_profile_config_ptr->frame_duration); 
						op_prg_odb_print_minor (msg, OPC_NIL); 

						sprintf (msg, "As a result, previous discounted rate (%.0f) symbols/second",  
							previous_discounted_rate); 
						op_prg_odb_print_minor (msg, OPC_NIL); 
				
						sprintf (msg, "is updated to (%.0f) symbols/second", data_plane_config_ptr->admission_state_ptr->discounted_rate);
						op_prg_odb_print_minor (msg, OPC_NIL); 
						}					
#endif			
					}
				else if (WimaxC_rtPS == adm_ctrl_elem_ptr->service_flow_ptr->params_ptr->scheduling_type || WimaxC_nrtPS == adm_ctrl_elem_ptr->service_flow_ptr->params_ptr->scheduling_type)
					{
					wimax_support_bs_control_sched_ps_q_destroy (scheduler_ptr, adm_ctrl_elem_ptr->cid);
					}
				
				else if (WimaxC_Best_Effort == adm_ctrl_elem_ptr->service_flow_ptr->params_ptr->scheduling_type)
					{
					wimax_support_bs_control_sched_be_q_destroy (scheduler_ptr, adm_ctrl_elem_ptr->cid);
					}

#ifndef OPD_NO_DEBUG		
				if (op_prg_odb_ltrace_active ("wimax_ho"))
					{
					char msg[256];
		
					sprintf (msg, " >>>>> FREEING capacity taken by (admitted) Admission Element of Basic CID[%d]",  
						adm_ctrl_elem_ptr->basic_cid);
		
					op_prg_odb_print_minor (msg, OPC_NIL);
					}
#endif	
				} /* endif: element used to be admitted, so free resources */
			
			/*  Remove the admission control element from the hash.		*/			
			adm_ctrl_elem_ptr = (WimaxT_Admission_Element*) prg_string_hash_table_item_remove (data_plane_config_ptr->admission_control_flow_hash_ptr, adm_ctrl_elem_ptr->key);
			
			/*  Remove the admission control element from the list.		*/
			adm_ctrl_elem_ptr = (WimaxT_Admission_Element *) op_prg_list_remove (data_plane_config_ptr->admission_control_flow_lptr, i);

#ifndef OPD_NO_DEBUG
			if (op_prg_odb_ltrace_active ("wimax_ho"))
				{
				char msg[256];
				
				sprintf (msg, " >>>>> REMOVING Admission Element of Basic CID[%d]",  
					adm_ctrl_elem_ptr->basic_cid);
				
				op_prg_odb_print_minor (msg, OPC_NIL);
				}
#endif			
			
			/* Free the members of the admission control element.		*/
			/* Deallocate the UGS injector.								*/
			if (adm_ctrl_elem_ptr->ugs_injector_ptr != OPC_NIL)
				{
				op_ev_cancel_if_pending (adm_ctrl_elem_ptr->ugs_injector_ptr->inject_evhandle);
				op_prg_mem_free (adm_ctrl_elem_ptr->ugs_injector_ptr);
				}
				
			/* Deallocate the poll injector.							*/			
			if (adm_ctrl_elem_ptr->polls_injector_ptr != OPC_NIL)
				{
				op_ev_cancel_if_pending (adm_ctrl_elem_ptr->polls_injector_ptr->inject_evhandle);			
				op_prg_mem_free (adm_ctrl_elem_ptr->polls_injector_ptr);
				}

			/* Free the admission control element.						*/
			op_prg_mem_free (adm_ctrl_elem_ptr);
			
			/* Adjust the number of elements in the list (for looping).	*/
			list_size--;
			
			/* Adjust the loop index.									*/
			i--;
			}
		}
	
	FOUT;
	}

WimaxT_Mac_Header_Fields*
wimax_support_mac_header_fields_create (int header_type, int cid)
	{
	WimaxT_Mac_Header_Fields*  mac_header_fields_ptr;
	
	/** Allocates memmory and initializes the data structure	**/
	/** that holds the MAC header fields.						**/
	FIN (wimax_support_mac_header_fields_create ());
	
	/* Allocate pool memory for the MAC header.					*/
	mac_header_fields_ptr = (WimaxT_Mac_Header_Fields *) op_prg_pmo_alloc (mac_header_field_pmh);
	
	/* Initialize the header fields values.						*/
	mac_header_fields_ptr->header_type 	= header_type;
	mac_header_fields_ptr->cid 			= cid;
	mac_header_fields_ptr->type			= WIMAXC_SUBHEADER_TYPE_NOT_SET;
	mac_header_fields_ptr->bsn_start 	= WIMAXC_INVALID_VALUE;
	mac_header_fields_ptr->bsn_count 	= WIMAXC_INVALID_VALUE;
	
	/* ARQ information.											*/
	wimax_arq_sdu_number_init (&(mac_header_fields_ptr->sdu_start));
	wimax_arq_sdu_number_init (&(mac_header_fields_ptr->sdu_end));
	
	/* Grant Management Subheader information.					*/
	mac_header_fields_ptr->piggy_back_bw_req = WIMAXC_INVALID_VALUE;
		
	/* Return the allocation.									*/
	FRET (mac_header_fields_ptr);
	}

void
wimax_support_grant_mgmt_suheader_piggyback_bwr_set (Packet* mac_pdu_pkptr, int bwr_size)
	{
	WimaxT_Mac_Header_Fields*  	mac_header_fields_ptr;
	OpT_Packet_Size				bulk_size;
	
	/** Sets the size of the BW request field in a Grant	**/
	/** Managemet subheader.								**/
	FIN (wimax_support_grant_mgmt_suheader_piggyback_bwr_set ());
	
	/* Access the MAC header fields pointer.				*/
	op_pk_nfd_access (mac_pdu_pkptr, "MAC Header", &mac_header_fields_ptr);
	
	/* Enable the grant maanagement subheader type bit.		*/
	mac_header_fields_ptr->type |= WIMAXC_GRANT_MGMT_SUBHEADER_TYPE;
	
	/* Set the BW request size.								*/
	mac_header_fields_ptr->piggy_back_bw_req = bwr_size;
	
	/* Increase the MAC PDU packet bulk size to account for	*/
	/* the subheader overhead.								*/
	bulk_size =	op_pk_bulk_size_get (mac_pdu_pkptr);
	bulk_size = bulk_size + (OpT_Packet_Size) WIMAXC_MAC_SUBHEADER_GRANT_MGMT_SIZE_BITS;
	op_pk_bulk_size_set (mac_pdu_pkptr, bulk_size);
	
	FOUT;
	}

int 
wimax_support_grant_mgmt_subheader_bwr_size_get (Packet* mac_pdu_pkptr)
	{
	WimaxT_Mac_Header_Fields*  mac_header_fields_ptr;
	
	/** If set, returns the size of the BW request in the 	**/
	/** Grant Management subheader.							**/
	/** If the subheader is not present in the MAC PDU, 	**/
	/** it returns an INVALID value (-1).					**/
	FIN (wimax_support_grant_mgmt_subheader_bwr_size_get ());
	
	if (op_pk_nfd_is_set (mac_pdu_pkptr, "MAC Header") == OPC_FALSE)
			FRET (WIMAXC_INVALID_VALUE);

	/* Access the MAC header field.							*/
	op_pk_nfd_access (mac_pdu_pkptr, "MAC Header", &mac_header_fields_ptr);
	
	/* Check if the corresponding bit is enabled.			*/
	if ((mac_header_fields_ptr->type & WIMAXC_GRANT_MGMT_SUBHEADER_TYPE) == 0)
		{
		/* Subheader is nor present, return an invalid value.*/		
		FRET (WIMAXC_INVALID_VALUE);
		}
	
	/* Return BW request size.								*/
	FRET (mac_header_fields_ptr->piggy_back_bw_req);
	}

Packet*
wimax_support_generic_mac_pdu_create (int cid)	
	{
	Packet* mac_pdu_pkptr;
	WimaxT_Mac_Header_Fields*  mac_header_fields_ptr;
	
	/** Creates a generic MAC PDU packet.				**/
	FIN (wimax_support_generic_mac_pdu_create ());
	
	/* Create the MAC PDU packet.						*/
	mac_pdu_pkptr = op_pk_create_fmt ("wimax_mac_pdu");
	
	/* Set the header type.								 */
	op_pk_nfd_set_int32 (mac_pdu_pkptr, "Header Type", WIMAX_HT_GENERIC); 
	
	/* Set the CID. 									*/
	op_pk_nfd_set_int32 (mac_pdu_pkptr, "CID", cid); 
	
	/* Create the MAC header data structure.			*/
	mac_header_fields_ptr = (WimaxT_Mac_Header_Fields *) 
		wimax_support_mac_header_fields_create (WIMAX_HT_GENERIC, cid);
	
	/* Set the MAC header data structure in the packet.	*/
	op_pk_nfd_set_ptr (mac_pdu_pkptr, "MAC Header", mac_header_fields_ptr,
		op_prg_mem_copy_create, op_prg_mem_free, sizeof (WimaxT_Mac_Header_Fields)); 		
	
	/* Return the new MAC PDU packet.					*/
	FRET (mac_pdu_pkptr);
	}
	
double 
wimax_support_compute_mac_and_phy_overhead (WimaxT_Service_Flow* svc_flow_ptr, int rate_bps, const WimaxT_Phy_Profile* phy_prof_ptr)
	{
	double rate_sps;
	int tmp_rate_bps;
	FIN (wimax_support_compute_mac_and_phy_overhead ());
	
	tmp_rate_bps = svc_flow_ptr->params_ptr->min_reserved_traffic_rate + wimax_service_flow_crc_overhead_bits_get(svc_flow_ptr); 
	
	/* Factor in the MAC header overhead on top of the promised SDU-based rates */
	wimax_support_by_mac_overhead_rate_augment (&tmp_rate_bps, svc_flow_ptr->avg_sdu_size,
		MAC_HEADER_SIZE_BITS); 
	
	/* The minimum request traffic rate for this PS service is sent 		*/
	/* originally in bps. Translate it to sps (symbols/second).				*/
	rate_sps = wimax_support_by_phy_overhead_rate_augment 
							(tmp_rate_bps, 
							(*(svc_flow_ptr->coding_info_pptr))->coding_rate, 
							(*(svc_flow_ptr->mod_info_pptr))->bits_per_symbol, phy_prof_ptr->tc_overhead_factor);
	
	FRET (rate_sps);
	}

int
wimax_support_piggyback_bwr_evaluate (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_Shaper_Queue_Elem*  sq_elem_ptr, const WimaxT_Phy_Profile* phy_prof_ptr, int grant_size_bits, int grant_size_symbols)
	{
	int							piggyback_bwr_size	=	WIMAXC_INVALID_VALUE;
	WimaxT_Service_Flow*		service_flow_ptr  	= 	OPC_NIL; 
	double						min_allocation_symbols;
	double						rate_sps;
	double						min_allocation_bytes;
	double						max_allocation_bytes;	
	double						quantum;
	
	/** This funtion evaluates if a piggy back BW request	**/
	/** should be sent based on the sender information and 	**/
	/** the current grant received.							**/
	/** Currently is only used by ertPS service flows to	**/
	/** decide when to change the amount of allocation.		**/
	FIN (wimax_support_piggyback_bwr_evaluate ());
	
	/* Retrieve a local reference to the service flow, which */
	/* has some parameters of use in computing overheads.    */
	service_flow_ptr = sq_elem_ptr->service_flow_ptr;
	
#ifndef OPD_NO_DEBUG
	/* Debug trace.											*/	
	if (op_prg_odb_ltrace_active ("wimax_grant_mgmt_sub"))
		{
		char	msg1[256];
		
		sprintf (msg1, "Evaluating the Addition of a Grant Management Subheader  CID[%d] Sched Type[%d] (0-UGS, 1-rtPS, 2-nrtPS, 3-BE, 4-ertPS)", service_flow_ptr->cid, service_flow_ptr->params_ptr->scheduling_type);
		op_prg_odb_print_major (msg1, OPC_NIL);
		}
#endif	
	
	/* Verify that piggy back BW req is enabled on this		*/
	/* MS. For ertPS is always enabled.						*/
	if (data_plane_config_ptr->piggy_back_bw_req_enabled == OPC_FALSE && service_flow_ptr->params_ptr->scheduling_type != WimaxC_ertPS)
		FRET (WIMAXC_INVALID_VALUE);

	/* Define the thresholds that will enforce a piggyback 	*/
	/* BWR depending on each scheduling type.				*/ 
	switch (service_flow_ptr->params_ptr->scheduling_type)
		{
		/* For ertPS. Initial version will produce a 		*/
		/* piggyback BWR  on two cases:						*/
		/* a) ertPS connection is using max BW and no 		*/
		/*    packets are present in the data queue (or 	*/
		/*    segmentation buffer).							*/
		/*    In this case the connection will request  	*/
		/*    enough BW for MAC header + management subheader*/
		/* 	  (reducing BW to a minumum). 					*/
		/* b) ertPS connection is using minimum BW and 		*/
		/*    packets are present in the data queue. The 	*/
		/*    connection will request again full BW.		*/
		case WimaxC_ertPS:
#ifndef OPD_NO_DEBUG		
			/* Debug trace.									*/ 	
			if (op_prg_odb_ltrace_active ("wimax_ertps"))
				{
				char msg[256];
				
				sprintf (msg, "  %10s  --  LAST EVAL[%.15f]  CURRENT TIME[%.15f]", 
					service_flow_ptr->ertps_state_ptr->last_evaluation_time < op_sim_time() ? "EVALUATE" : "SKIP",
					service_flow_ptr->ertps_state_ptr->last_evaluation_time, op_sim_time());			
				
				op_prg_odb_print_minor (msg, OPC_NIL);
				}
#endif		
				
			/* This evaluations are triggered for every 	*/
			/* grant arriving to a particular connection.	*/
			/* If multiple grants arrive in the same 		*/
			/* frame/MAP for the same connection, then just	*/
			/* evaluate once.								*/
		
			/* Check the time of the last evaluation.		*/
			if (service_flow_ptr->ertps_state_ptr->last_evaluation_time < op_sim_time())
				 {
				 /* The previous evaluation did not occured in this frame. Perform	*/
				 /* an evaluation.													*/
				 
				 /* Update the evaluation time.										*/
				 service_flow_ptr->ertps_state_ptr->last_evaluation_time =  op_sim_time ();
			
				 /* Check if the data queue is empty.							 	*/
				 if ((oms_buffer_is_empty(sq_elem_ptr->queue_ptr->buffer) == OPC_TRUE) &&
					 (wimax_sup_seg_buffer_size_get(sq_elem_ptr->queue_ptr->seg_buffer_ptr) == 0))
					 {
					 /* Data queue is empty.										*/
					 /* Check if the connection is currently using full BW.			*/
					 
					 /* Get the minumum allocation in symbols. Account for the 		*/
					 /* current mopdulation and coding.								*/
 					min_allocation_symbols = ceil (wimax_support_by_phy_overhead_rate_augment 
						(wimax_ertps_conn_minimum_allocation_bits_get(service_flow_ptr), 
							(*(service_flow_ptr->coding_info_pptr))->coding_rate, (*(service_flow_ptr->mod_info_pptr))->bits_per_symbol, phy_prof_ptr->tc_overhead_factor));
					
					/* Round the minumum allocation to the minumum allocation 		*/
					/* quantum.														*/
					/* Check for the PHY type.										*/
					if(phy_prof_ptr->type == WimaxC_OFDMA)
						{
						/* Compute the minumum quantum for OFDMA.					*/
						quantum = (double) (phy_prof_ptr->ul_freq_division_ptr->num_subcarriers_per_subch * phy_prof_ptr->ul_freq_division_ptr->quantum_symbols);
						}
					else
						/* Get the SC minumum quantum.								*/
						quantum = (double) phy_prof_ptr->allocation_quantum;
	
					/* Align the minimum ertPS allocation to the minumum allocation	*/
					/* quantum.														*/
					min_allocation_symbols	= (int) (ceil((double)min_allocation_symbols / quantum) * quantum);
		
					/* We infer that BS is granting full allocations by evaluating	*/
					/* the current grant size against the minumum allocation. 		*/
					/* It cannot be evaluated against maximum allocation because 	*/
					/* even if BS received the GRANT MGMT subheader indicating max 	*/
					/* allocation, the grants may still be fragmented.				*/
					/* So, our criteria checks if the current grant is larger than 	*/
					/* a multiple of the minimum allocation. The factor of 2 		*/
					/* accounts for possible expansion of the grant (by the BS) due	*/
					/* to frame requirements (e.g. alignment with symbols).			*/
 					if ((2 * (int) min_allocation_symbols) < grant_size_symbols)	
 						 {	
						 /* The connections is currently using maximum allocation	*/
						 /* reduce the allocation to a minumum.						*/

						 /* Compute the reduced allocation.	New size will be only 	*/
						 /* enough for sending a MAC header + Grant MGMT subheader.	*/	
						 service_flow_ptr->ertps_state_ptr->current_allocation_symbols = min_allocation_symbols;
					
#ifndef OPD_NO_DEBUG				
						 /* Debug trace.														*/
						 if (op_prg_odb_ltrace_active ("wimax_ertps"))
							 {
							 char	msg1[256];
							 
							 sprintf (msg1, "min_allocation_symbols[%d] < grant_size_symbols[%d]\n NEW current_alloc[%f] symbols  COD_RATE[%f]  MOD_RATE[%d], tc [%f], Min alloc[%d]bits\n min macro[%d] bits min macro[%d]bytes", 
								 (int) min_allocation_symbols, grant_size_symbols,
								 service_flow_ptr->ertps_state_ptr->current_allocation_symbols,
								 (*(service_flow_ptr->coding_info_pptr))->coding_rate,
								 (*(service_flow_ptr->mod_info_pptr))->bits_per_symbol,
								 phy_prof_ptr->tc_overhead_factor,					
								 MAC_HEADER_SIZE_BITS + wimax_service_flow_crc_overhead_bits_get(service_flow_ptr) + WIMAXC_MAC_SUBHEADER_GRANT_MGMT_SIZE_BITS,
								 (int) wimax_ertps_conn_minimum_allocation_bits_get(service_flow_ptr),
								 (int) (wimax_ertps_conn_minimum_allocation_bits_get(service_flow_ptr) / 8));
							 op_prg_odb_print_minor (msg1, OPC_NIL);				
							 }
#endif				
						 
						 /* Notice that we computed the allocation per frame, so 	*/
						 /* regardless of how often this UGS connection receives 	*/
						 /* grants every grant will have enough space to allocate a	*/
						 /* MAC header + grant management subheader.		 		*/
						 min_allocation_bytes = (double) wimax_ertps_conn_minimum_allocation_bits_get(service_flow_ptr);
						 min_allocation_bytes = ceil(min_allocation_bytes / 8.0);						 
						 piggyback_bwr_size = (int) min_allocation_bytes;
						 }
					 }
				 else
					 {
					 /* Update the allocation size in symbols per second accordingly*/
					 /* to the current modulation and coding.						*/
					 rate_sps =  wimax_support_compute_mac_and_phy_overhead (service_flow_ptr, service_flow_ptr->params_ptr->min_reserved_traffic_rate, phy_prof_ptr);					 
					 service_flow_ptr->ertps_state_ptr->max_allocation_symbols = rate_sps * service_flow_ptr->params_ptr->max_latency;
					 
					 /* There are packets pending in the queue, check if the		*/
					 /* granted allocation is not the maximum allocation. Account	*/
					 /* for rounding errors.										*/
					 if (((int)service_flow_ptr->ertps_state_ptr->max_allocation_symbols - grant_size_symbols) > 2)
						 {
						 /* Minimum allocation is being used, request maximum 		*/
						 /* allocation.												*/
						 
						 /* Maximum allocation is now the current allocation.		*/	
						 service_flow_ptr->ertps_state_ptr->current_allocation_symbols =  service_flow_ptr->ertps_state_ptr->max_allocation_symbols;
						 
						 /* Recompute the maximum allocation equivalent to one frame*/
						 max_allocation_bytes = (double) service_flow_ptr->params_ptr->min_reserved_traffic_rate;
						 max_allocation_bytes = ceil( max_allocation_bytes / 8.0);
						 max_allocation_bytes = ceil (max_allocation_bytes * service_flow_ptr->params_ptr->max_latency);
						 piggyback_bwr_size = (int) max_allocation_bytes + MAC_HEADER_SIZE_BYTES;
						 
#ifndef OPD_NO_DEBUG				
						 /* Debug trace.														*/
						 if (op_prg_odb_ltrace_active ("wimax_ertps"))
							 {
							 char	msg1[256];
							 
							 sprintf (msg1, "max_allocation_symbols[%d] < grant_size_symbols[%d]\n NEW current_alloc[%f] symbols  PGbackz=size[%d]symbols", 
								 (int) (int)service_flow_ptr->ertps_state_ptr->max_allocation_symbols, grant_size_symbols,
								 service_flow_ptr->ertps_state_ptr->current_allocation_symbols,
								 piggyback_bwr_size);
							 op_prg_odb_print_minor (msg1, OPC_NIL);				
							 }
#endif				
						 
						 }
					 }
				 }
			else
				{
				/* There are previous evaluations within the same frame, do not		*/
				/* evaluate anymore.												*/
				piggyback_bwr_size = WIMAXC_INVALID_VALUE;
				}
			
			/* If the BW request size is possitive (or zero) and this is a BS node	*/
			/* then instead of a piggyback BW request just send the BW request		*/
			/* indication to the scheduler/allocation system. BS cannot send piggy	*/
			/* back BW request.														*/
			if (piggyback_bwr_size >= 0 &&
				service_flow_ptr->data_plane_info_ptr->node_mac_role == WIMAX_BS_ROLE)
				{
				/* This is the BS MAC. */
				/* Invoke the control child process in this BS. Upon invocation,*/
				/* the control plane of this BS will notify directly the grant  */
				/* making mechanism residing in the control process of this BS. */
#ifndef OPD_NO_DEBUG				
				/* Debug trace.													*/	
				if (op_prg_odb_ltrace_active ("wimax_ertps"))
					{
					op_prg_odb_print_minor ("ertPS: This is BS MAC. Generate local Bandwidth Request Indication", OPC_NIL); 
					}
#endif		
				/* Since this is a BS node, deliver the BWR directly to the 	*/
				/* scheduler.													*/
				wimax_support_mac_to_control_bw_req_indicate (service_flow_ptr, piggyback_bwr_size * 8 /* Use bits in the BS*/ , OPC_FALSE /* No HARQ Retransmit*/, HARQC_INVALID_CHANNEL, OPC_NIL);
				
				/* The BW request has been sent (notified), reset the piggyback	*/
				/* BW request value, so the caller does not process it further.	*/
				piggyback_bwr_size = WIMAXC_INVALID_VALUE;
				}			
#ifndef OPD_NO_DEBUG				
			/* Debug trace.														*/
			if (op_prg_odb_ltrace_active ("wimax_ertps"))
				{
				char	msg1[256];
		
				sprintf (msg1, "ertPS CID[%d], piggyback size[%d], current allocation [%f], max allocation [%f]  BWR[%d]S  BWR[%d]bits", 
					service_flow_ptr->cid, piggyback_bwr_size, service_flow_ptr->ertps_state_ptr->current_allocation_symbols,
					service_flow_ptr->ertps_state_ptr->max_allocation_symbols, grant_size_symbols, grant_size_bits);
				op_prg_odb_print_minor (msg1, OPC_NIL);				
				}
#endif				
			break;
		/* For future cases. Generate piggyback BW request for other services.	*/
		case WimaxC_Best_Effort:	

			if (global_efficiency_on)
				FRET (WIMAXC_INVALID_VALUE);

			piggyback_bwr_size = wimax_support_bw_req_request_requirements_by_cid_get (data_plane_config_ptr, sq_elem_ptr, sq_elem_ptr->cid, WimaxC_Bw_Req_Incremental_Type);
					
#ifndef OPD_NO_DEBUG
			if (piggyback_bwr_size > 0 && op_prg_odb_ltrace_active ("wimax_pb_bwr"))
				{
				char msg[256];
				
				sprintf (msg, "BE: Generating Piggy Back BW request. Size[%d]", piggyback_bwr_size);
				
				op_prg_odb_print_major (msg, OPC_NIL);
				}
#endif			
				
			break;
			
		case WimaxC_rtPS:
		case WimaxC_nrtPS:
			piggyback_bwr_size = wimax_support_bw_req_request_requirements_by_cid_get (data_plane_config_ptr, sq_elem_ptr, sq_elem_ptr->cid, WimaxC_Bw_Req_Incremental_Type);
			
#ifndef OPD_NO_DEBUG
			if (piggyback_bwr_size > 0 && op_prg_odb_ltrace_active ("wimax_pb_bwr"))
				{
				char msg[256];
				
				sprintf (msg, "PS: Generating Piggy Back BW request. Size[%d]", piggyback_bwr_size);
				
				op_prg_odb_print_major (msg, OPC_NIL);
				}
#endif			
			break;
			
		case WimaxC_UGS:		
			break;
		}
	
#ifndef OPD_NO_DEBUG
	/* Debug trace.											*/	
	if (op_prg_odb_ltrace_active ("wimax_grant_mgmt_sub"))
		{
		char	msg1[256];
		
		sprintf (msg1, "Piggyback BW Req size [%d]", piggyback_bwr_size);
		op_prg_odb_print_major (msg1, OPC_NIL);
		}
#endif					
	
	/* Return the size of the piggyback BW request.								*/
	FRET (piggyback_bwr_size);
	}

int
wimax_support_cdma_alloc_ie_salt_generate (WimaxT_Request_Purpose purpose, int cdma_code, int symb_index, int subch_index, 
	int frame_number)
	{
	int  return_salt;
	int  frame_4lsb;  
	/* Generate part of the key for inserting/retrieving the CDMA Alloc IE 	*/
	/* from the MAP hash. The actual key is a concatenation of a "cid" part */
	/* and a "purpose" part. 												*/
	FIN (wimax_support_cdma_alloc_ie_salt_generate (purpose, cdma_code, symb_index, subch_index)); 
	
	/* Get the 4 least significant bits of the frame number */
	frame_4lsb = frame_number % 16; 
	
	return_salt = (purpose + cdma_code) + (symb_index << WIMAXC_CDMA_IE_OFFSET0) + (subch_index << WIMAXC_CDMA_IE_OFFSET1) + (frame_4lsb << WIMAXC_CDMA_IE_OFFSET2); 
	
#ifndef OPD_NO_DEBUG	
	if (op_prg_odb_ltrace_active ("wimax_pseudo_purpose"))
		{
		char msg [256]; 
		
		sprintf (msg, "creating pseudo-purpose (%d) = (%d) + (%d << %d) + (%d << %d)", 
			return_salt, purpose + cdma_code, symb_index, WIMAXC_CDMA_IE_OFFSET1, subch_index, WIMAXC_CDMA_IE_OFFSET2); 
		op_prg_odb_print_major (msg, OPC_NIL); 
		sprintf (msg, "that is (in octal): (%o) = (%o) + (%o) + (%o)", 
			return_salt, (purpose + cdma_code), (symb_index << WIMAXC_CDMA_IE_OFFSET1), (subch_index << WIMAXC_CDMA_IE_OFFSET2)); 
		op_prg_odb_print_minor (msg, OPC_NIL); 
		}
#endif	
	FRET (return_salt); 
	}


void 
wimax_support_conn_queue_destroy (WimaxT_Conn_Queue*  conn_queue_ptr)
	{
	/* This function cleans up all memory associated with the */
	/* sending side of a transport connection. The function is*/
	/* needed as part of clearing the queue state of a CID.   */
	FIN (wimax_support_conn_queue_destroy (conn_queue_ptr)); 
	
	if (OPC_NIL == conn_queue_ptr)
		FOUT; 
	
	/* Cancel UGS-only handler, if valid. */
	op_ev_cancel_if_valid (conn_queue_ptr->pending_service_evh); 
	
	/* Clean up the actual Oms Buffer, where the data packets cumulate. */
	/* We assume the _buffer_destroy function also destroys any packets */
	/* that may be remaining in the buffer. 							*/
	oms_buffer_destroy (conn_queue_ptr->buffer); 
	
	/* Destroy the segmentation buffer - all segments are de-allocated. */
	wimax_support_segmentation_buffer_destroy (conn_queue_ptr->seg_buffer_ptr); 
	
	/* Finally, destroy the overall connection queue structure */
	op_prg_cmo_dealloc (conn_queue_ptr); 
	
	FOUT; 
	}

int
wimax_support_bw_req_next_req_size_remove (WimaxT_Bw_Req_Queue* bwr_q_ptr)	
	{
	int 		bwr_size;
	double		bwr_size_dbl;	
	Packet* 	bwr_pkptr;
	FIN (wimax_support_bw_req_next_req_size_remove ());
	
	if ((bwr_pkptr = wimax_support_bw_req_next_req_remove (bwr_q_ptr)) == OPC_NIL)
		FRET (WIMAXC_INVALID_VALUE);
	
	op_pk_nfd_get_dbl (bwr_pkptr, "Bandwidth Request", &bwr_size_dbl); 
	bwr_size = (int) bwr_size_dbl;

#ifndef OPD_NO_DEBUG
	if (op_prg_odb_ltrace_active ("wimax_pb_bwr"))
		{
		char msg[256];
		
		sprintf (msg, "     BW Req size[%d]", bwr_size);
		
		op_prg_odb_print_minor (msg, OPC_NIL);
		}
#endif	
	
	op_pk_destroy (bwr_pkptr);
	
	FRET (bwr_size);
	}

Packet*
wimax_support_bw_req_next_req_remove (WimaxT_Bw_Req_Queue* bwr_q_ptr)
	{
	int				num_requests = 0; 
	Packet*			pkptr		 = OPC_NIL; 
	
	/** Remove the next BW request in the queue.					 **/
	FIN (wimax_support_bw_req_next_req_remove (bwr_q_ptr)); 
	
	if (OPC_NIL == bwr_q_ptr->br_queue) 
		FRET (OPC_NIL)
	
	/* Get the BWR queue size.										 */
	num_requests = op_prg_list_size (bwr_q_ptr->br_queue); 
	
#ifndef OPD_NO_DEBUG
	if (op_prg_odb_ltrace_active ("wimax_pb_bwr"))
		{
		char msg[256];
		
		sprintf (msg, "    Queue size[%d]", num_requests);
		
		op_prg_odb_print_minor ("Removing next BW Req. ", msg, OPC_NIL);
		}
#endif	
	
	if (num_requests <= 0)
		FRET (OPC_NIL)
			
	pkptr = (Packet*) op_prg_list_remove (bwr_q_ptr->br_queue, OPC_LISTPOS_HEAD); 
	
#ifndef OPD_NO_DEBUG
	if (op_prg_odb_ltrace_active ("wimax_pb_bwr_detail"))
		{
		op_pk_print (pkptr);
		}
#endif
	
	FRET (pkptr); 
	}

int
wimax_support_bw_req_next_be_req_remove (WimaxT_Bw_Req_Queue* bwr_q_ptr, int cid)
	{
	int				num_requests = 0; 
	Packet*			pkptr		 = OPC_NIL; 
	int				i;
	int				read_cid;
	Boolean			cid_found = OPC_FALSE;
	double			bwr_size_dbl;
		
	/** Remove the next BW request in the BE queue.					 **/
	FIN (wimax_support_bw_req_next_be_req_remove (bwr_q_ptr)); 
	
	/* Make sure the queue is valid.								*/
	if (OPC_NIL == bwr_q_ptr->br_queue) 
		FRET (WIMAXC_INVALID_VALUE);;
	
	/* Get the BWR queue size.										 */
	num_requests = op_prg_list_size (bwr_q_ptr->br_queue); 
	
#ifndef OPD_NO_DEBUG
	/* ODB trace.													*/
	if (op_prg_odb_ltrace_active ("wimax_pb_bwr"))
		{
		char msg[256];
		
		sprintf (msg, "    CID[%d] Queue size[%d]", cid, num_requests);
		
		op_prg_odb_print_minor ("Removing next BW Req. ", msg, OPC_NIL);
		}
#endif	
	
	/* Stop if there are no requests pending.						*/
	if (num_requests <= 0)
		FRET (WIMAXC_INVALID_VALUE);
	
	/* Request from various connections are in the same queue. 		*/
	/* Browse to the list to find the next BW request for the CID	*/
	/* indicated by the caller.										*/
	for (i = 0; i < num_requests; i++)
		{
		/* Access the next BW request packet.						*/	
		pkptr = (Packet*) op_prg_list_access (bwr_q_ptr->br_queue, i);
		
		/* Access the CID field.									*/
		op_pk_nfd_get_int32 (pkptr, "CID", &read_cid); 
	
#ifndef OPD_NO_DEBUG
		/* ODB trace.												*/	
		if (op_prg_odb_ltrace_active ("wimax_pb_bwr"))
			{
			char msg[256];
		
			sprintf (msg, "      [%d] Access CID[%d]", i, read_cid);
		
			op_prg_odb_print_minor (msg, OPC_NIL);
			
			if (op_prg_odb_ltrace_active ("wimax_pb_bwr_detail"))
				{
				op_pk_print (pkptr);
				}
			}
#endif		
		
		/* Check if it is a match.									*/
		if (cid == read_cid)
			{
			/* CID found.											*/
			cid_found = OPC_TRUE;
			
			/* Stop the loop.										*/
			break;
			}
		}
	
	/* If not found exit.											*/
	if (cid_found == OPC_FALSE)
		FRET (WIMAXC_INVALID_VALUE);
	
	/* If found, remove the request and obtain its size.			*/	
	pkptr = (Packet*) op_prg_list_remove (bwr_q_ptr->br_queue, i); 
	op_pk_nfd_get_dbl (pkptr, "Bandwidth Request", &bwr_size_dbl); 

#ifndef OPD_NO_DEBUG
	/* ODB trace.													*/	
	if (op_prg_odb_ltrace_active ("wimax_pb_bwr_detail"))
		{
		op_pk_print (pkptr);
		}
#endif	
	
	/* Destroy the request packet and return its requested size.	*/	
	op_pk_destroy (pkptr);
	FRET (bwr_size_dbl); 
	}

void
wimax_support_bw_req_queue_flush (WimaxT_Bw_Req_Queue* bwr_q_ptr)
	{
	int				num_requests = 0; 
	Packet*			pkptr		 = OPC_NIL; 
	
	/* Flush all the requests from the bandwidth request queue. */
	FIN (wimax_support_bw_req_queue_flush (bwr_q_ptr)); 
	
	if (OPC_NIL == bwr_q_ptr->br_queue) FOUT; 
	
	/* Flush all the bandwidth requests that may still be in the queue. */
	num_requests = op_prg_list_size (bwr_q_ptr->br_queue); 
	while (num_requests > 0)
		{
		pkptr = (Packet*) op_prg_list_remove (bwr_q_ptr->br_queue, OPC_LISTPOS_HEAD); 
		op_pk_destroy (pkptr); 
		num_requests--; 
		}
	
	FOUT; 
	}


void
wimax_support_bw_req_queue_destroy (WimaxT_Bw_Req_Queue* bwr_q_ptr)
	{
	
	/* Destroy the bandwidth request queue. */
	FIN (wimax_support_bw_req_queue_destroy (bwr_q_ptr)); 
	
	if (OPC_NIL == bwr_q_ptr)
		FOUT; 

	op_ev_cancel_if_valid (bwr_q_ptr->pending_service_evh); 
	
	wimax_support_bw_req_queue_flush (bwr_q_ptr); 
	
	op_prg_list_free (bwr_q_ptr->br_queue); 
	op_prg_mem_free (bwr_q_ptr->br_queue); 
	
	/* Finally destroy the overall bandwidth request queue structure */
	op_prg_cmo_dealloc (bwr_q_ptr); 
	
	FOUT; 
	}


void
wimax_support_mux_flush (WimaxT_Multiplexer* mux_ptr, WimaxT_Classifier_Set* classifier_set_ptr)
	{
	int								num_sq_elem; 
	WimaxT_Shaper_Queue_Elem*		elem_ptr = OPC_NIL;
	
	
	/* This function is used to clear all the state belonging to 	*/
	/* connections that are removed when the SS changes BS. Be-  	*/
	/* cause this function executes an overall flush - as opposed 	*/
	/* to a selective flush - it is most appropriately used in the  */
	/* in the context of the SS. By contrast, on the BS side, the   */
	/* connections need to be removed selectively, on a per SS basis.*/
	FIN (wimax_support_mux_flush (mux_ptr)); 
	
	/* De-allocate all shaper queue elements that are in the shaper_queue_elems_lptr */
	/* member of the multiplexer. This list contains only shaper queues that need to */
	/* flushed when the SS loses connectivity to the serving BS. For instance, 		 */
	/* the Initial Ranging CID state does not belong to this list, as it stays.      */
	
	/* Loop through list of shaper queues. */
	num_sq_elem = op_prg_list_size (mux_ptr->shaper_queue_elems_lptr); 
	while (num_sq_elem > 0)
		{
		/* Remove all the shaper queue elements from the list. */
		elem_ptr = (WimaxT_Shaper_Queue_Elem*) op_prg_list_remove (mux_ptr->shaper_queue_elems_lptr, OPC_LISTPOS_HEAD); 
		
		wimax_support_from_mux_one_cid_flush (mux_ptr, classifier_set_ptr,  elem_ptr->service_flow_ptr);
		num_sq_elem--; 
		}
	
	FOUT; 
	}

void
wimax_support_mux_list_remove (WimaxT_Multiplexer* mux_ptr, WimaxT_Service_Flow* svc_flow_ptr)
	{
	int								num_sq_elem, i; 
	WimaxT_Shaper_Queue_Elem*		elem_ptr = OPC_NIL;
	
	
	FIN (wimax_support_mux_list_remove ()); 
	
	/* Loop through list of shaper queues. */
	num_sq_elem = op_prg_list_size (mux_ptr->shaper_queue_elems_lptr); 
	
	for (i = 0; i < num_sq_elem; i++)
		{
		elem_ptr = (WimaxT_Shaper_Queue_Elem*) op_prg_list_access (mux_ptr->shaper_queue_elems_lptr, i); 
		
		if (elem_ptr->service_flow_ptr->cid == svc_flow_ptr->cid)
			{
			/* Remove all the shaper queue elements from the list. */
			elem_ptr = (WimaxT_Shaper_Queue_Elem*) op_prg_list_remove (mux_ptr->shaper_queue_elems_lptr, i); 
			
			FOUT;
			}
		}
	
	FOUT; 
	}

void 
wimax_support_demux_list_remove (WimaxT_Demultiplexer* demux_ptr, WimaxT_Service_Flow* svc_flow_ptr)
	{
	int								num_rx_elem, i; 
	WimaxT_Receiver_Conn_Element*	elem_ptr = OPC_NIL; 
	
	/* This function is used to clear all the state belonging to 	*/
	/* connections that are removed when the SS changes BS. Be-  	*/
	/* cause this function executes an overall flush - as opposed 	*/
	/* to a selective flush - it is most appropriately used in the  */
	/* in the context of the SS. By contrast, on the BS side, the   */
	/* connections need to be removed selectively, on a per SS basis.*/
	FIN (wimax_support_demux_list_remove (demux_ptr)); 
	
	/* De-allocate all receiver connection elements that are in the */
	/* demultiplexer (except Initial Ranging). 						*/
	num_rx_elem = op_prg_list_size (demux_ptr->rx_conn_elems_lptr); 
	for (i = 0; i < num_rx_elem; i++)
		{
		/* Access a receiver connection elements from the list. */
		elem_ptr = (WimaxT_Receiver_Conn_Element*) op_prg_list_access (demux_ptr->rx_conn_elems_lptr, i);
	
		if (elem_ptr->service_flow_ptr->cid == svc_flow_ptr->cid)
			{
			/* Remove all the receiver connection elements from the list. */
			elem_ptr = (WimaxT_Receiver_Conn_Element*) op_prg_list_remove (demux_ptr->rx_conn_elems_lptr, i);
			FOUT;
			}
		}
	
	FOUT; 
	}	
	
void
wimax_support_mux_by_bcid_flush (WimaxT_Multiplexer* mux_ptr, WimaxT_Classifier_Set* classifier_set_ptr, WimaxT_CID bcid)
	{
	int								num_sq_elem; 
	int 							i; 
	WimaxT_Shaper_Queue_Elem*		elem_ptr = OPC_NIL; 
	
	/* This function is used to selectively clear the shaper-queue state of */
	/* the connections which have a given basic CID. Since the basic CID is */
	/* fixed for a given SS, this function provides a tool for selectively  */
	/* flushing state associated with an SS. This is useful mostly in the   */
	/* BS, where an SS can move away and its connection state needs to go.  */
	FIN (wimax_support_by_bcid_flush (mux_ptr, bcid)); 
	
	/* Loop through the list of shaper queues. Certain connections - like   */
	/* DL broadcast from BS - that are not meant to be deallocated will not */
	/* even be part of this list. 											*/
	
	/* Loop through list of shaper queues. */
	num_sq_elem = op_prg_list_size (mux_ptr->shaper_queue_elems_lptr); 
	i= 0; 
	
	while (i < num_sq_elem)
		{
		/* Visit each shaper-queue element in the list. */
		elem_ptr = (WimaxT_Shaper_Queue_Elem*) op_prg_list_access (mux_ptr->shaper_queue_elems_lptr, i); 
		
#ifndef OPD_NO_DEBUG	
			if (op_prg_odb_ltrace_active ("wimax_ho"))
				{
				char					msg1[512];
				WimaxT_Service_Flow*	service_flow_ptr;
				
				/* Cache the service flow.							*/
				service_flow_ptr = elem_ptr->service_flow_ptr;
		
				sprintf (msg1, "[%d] SQ_Elem BCID[%d]; Checking:Flow Info CID[%d] svc_flow_ptr[%p] BCID[%d]  Svc class[%s] Src[%s]  Des[%s] SS_info_ptr[%p]  SrcMAC[%d]  DesMAC[%d]", 
					i, elem_ptr->basic_cid, service_flow_ptr->cid, service_flow_ptr, service_flow_ptr->basic_cid, service_flow_ptr->service_class_name,
					service_flow_ptr->src_node_name_ptr, service_flow_ptr->dest_node_name_ptr, service_flow_ptr->ss_info_ptr,
					(int)service_flow_ptr->src_mac_objid, (int)service_flow_ptr->dest_mac_objid);

				op_prg_odb_print_minor (msg1, OPC_NIL);
				}
#endif	
		
		
		 /* Only remove those that have the basic CID of interest. */
		
		if (elem_ptr->basic_cid == bcid)
			{
#ifndef OPD_NO_DEBUG	
			if (op_prg_odb_ltrace_active ("wimax_ho"))
				{
				char					msg1[512];
				char					msg2[512];
				WimaxT_Service_Flow*	service_flow_ptr;
				
				/* Cache the service flow.							*/
				service_flow_ptr = elem_ptr->service_flow_ptr;
		
				sprintf (msg1, "->Flushing old CID[%d]  BASIC_CID[%d] (for a MS that left this BS).", 
					elem_ptr->cid, elem_ptr->basic_cid);
		
				sprintf (msg2, "--->>>Current Flow Info CID[%d] svc_flow_ptr[%p] BCID[%d]  Svc class[%s] Src[%s]  Des[%s] SS_info_ptr[%p]  SrcMAC[%d]  DesMAC[%d]", 
					service_flow_ptr->cid, service_flow_ptr, service_flow_ptr->basic_cid, service_flow_ptr->service_class_name,
					service_flow_ptr->src_node_name_ptr, service_flow_ptr->dest_node_name_ptr, service_flow_ptr->ss_info_ptr,
					(int)service_flow_ptr->src_mac_objid, (int)service_flow_ptr->dest_mac_objid);

				op_prg_odb_print_minor ("MUX FLUSH:", msg1, msg2, OPC_NIL);
				}
#endif	
		
			/* Remove from queue. */
			op_prg_list_remove (mux_ptr->shaper_queue_elems_lptr, i); 
			
			/* Remove from the hash and destroy the element.			*/
			wimax_support_from_mux_hash_one_cid_flush_by_cid (mux_ptr, classifier_set_ptr, elem_ptr->cid);

			num_sq_elem--; 

			}
		else
			i++; 
		
		}
	
	
	FOUT; 
	}

void
wimax_support_from_mux_one_cid_flush (WimaxT_Multiplexer* mux_ptr, WimaxT_Classifier_Set* classifier_set_ptr, WimaxT_Service_Flow* service_flow_ptr)
	{
	/* Deallocate the shaper-queue and classifier binding for one 	*/
	/* service flow. This is called by SS node.	This flush 		  	*/
	/* operation flushes by old_cid. old_cid and cid are the		*/
	/* same except when the service flow is preadmitted by target 	*/
	/* BS during a handover, the cid is modified by the target BS	*/
	/* but the old_cid remains consistent with respect to ss 		*/
	/* for flushing during ranging reset because of unsuccessful    */
	/* initial ranging.												*/
	FIN (wimax_support_from_mux_one_cid_flush (service_flow_ptr)); 

#ifndef OPD_NO_DEBUG	
	if (op_prg_odb_ltrace_active ("wimax_ho"))
		{
		char	msg[512];
		
		sprintf (msg, "Flushing Old_CID[%d] CID[%d] svc_flow_ptr[%p] BCID[%d]  Svc class[%s] Src[%s]  Des[%s] SS_info_ptr[%p]  SrcMAC[%d]  DesMAC[%d]", 
			service_flow_ptr->old_cid,service_flow_ptr->cid, service_flow_ptr, service_flow_ptr->basic_cid, service_flow_ptr->service_class_name,
			service_flow_ptr->src_node_name_ptr, service_flow_ptr->dest_node_name_ptr, service_flow_ptr->ss_info_ptr,
			(int)service_flow_ptr->src_mac_objid, (int)service_flow_ptr->dest_mac_objid);
		
		op_prg_odb_print_minor ("MUX FLUSH:", msg, OPC_NIL);
		}
#endif	
	
	if (service_flow_ptr->old_cid == WIMAX_CID_INVALID)
		FOUT;

	wimax_support_from_mux_hash_one_cid_flush_by_cid (mux_ptr, classifier_set_ptr, service_flow_ptr->old_cid);
	
	FOUT; 
	}

void
wimax_support_from_mux_hash_one_cid_flush_by_cid (WimaxT_Multiplexer* mux_ptr, WimaxT_Classifier_Set* classifier_set_ptr, WimaxT_CID cid)
	{
	WimaxT_CID*						cid_ptr  = OPC_NIL; 
	WimaxT_Shaper_Queue_Elem*		elem_ptr = OPC_NIL; 
	
	/* Deallocate the shaper-queue and classifier binding for one */
	/* service flow based on its CID. This function can be called repeatedly to    */
	/* flush a larger set of service flows. 					  */
	FIN (wimax_support_from_mux_hash_one_cid_flush_by_cid (service_flow_ptr)); 
	
	if (cid == WIMAX_CID_INVALID)
		FOUT;
	
	/* Remove from hash */
	elem_ptr = (WimaxT_Shaper_Queue_Elem*) prg_bin_hash_table_item_remove (mux_ptr->per_cid_index_hashtbl_ptr, &(cid)); 
	
	if (elem_ptr != OPC_NIL)
		{
		/* Change the information bits per symbol on the service   */
		/* flow to be 0					                           */
		wimax_support_flow_information_bits_stat_update (elem_ptr->service_flow_ptr, OPC_TRUE);
		
		/* Also, detach the connection from its classifier for */
		/* higher layer data packets. 						   */
		cid_ptr = (WimaxT_CID*) prg_bin_hash_table_item_remove (classifier_set_ptr->to_cid_htbl_ptr, 
			(WimaxT_Classifier_Hash_Key*) &(elem_ptr->class_key)); 
		
		if (cid_ptr != OPC_NIL)
			op_prg_cmo_dealloc (cid_ptr); 
		
		/* Mop up the memory of shaper queue. */
		wimax_support_shaper_queue_elem_destroy (elem_ptr);
		}
	
	FOUT; 
	}

void 
wimax_support_demux_flush (WimaxT_Demultiplexer* demux_ptr)
	{
	int								num_rx_elem; 
	WimaxT_Receiver_Conn_Element*	elem_ptr = OPC_NIL; 
	
	/* This function is used to clear all the state belonging to 	*/
	/* connections that are removed when the SS changes BS. Be-  	*/
	/* cause this function executes an overall flush - as opposed 	*/
	/* to a selective flush - it is most appropriately used in the  */
	/* in the context of the SS. By contrast, on the BS side, the   */
	/* connections need to be removed selectively, on a per SS basis.*/
	FIN (wimax_support_demux_flush (demux_ptr)); 
	
	/* De-allocate all receiver connection elements that are in the */
	/* demultiplexer (except Initial Ranging). 						*/
	num_rx_elem = op_prg_list_size (demux_ptr->rx_conn_elems_lptr); 
	while (num_rx_elem > 0)
		{
		/* Remove all the receiver connection elements from the list. */
		elem_ptr = (WimaxT_Receiver_Conn_Element*) op_prg_list_remove (demux_ptr->rx_conn_elems_lptr, OPC_LISTPOS_HEAD);
		
		wimax_support_from_demux_one_cid_flush (demux_ptr, elem_ptr->service_flow_ptr); 
 		num_rx_elem--; 
		}
	
	FOUT; 
	}


void
wimax_support_demux_by_bcid_flush (WimaxT_Demultiplexer* demux_ptr, WimaxT_CID bcid)
	{
	int								num_rx_elem; 
	int								i; 
	WimaxT_Receiver_Conn_Element*	elem_ptr  = OPC_NIL; 
	
	/* This function is used to selectively clear the receiver connection elements. */
	FIN (wimax_support_demux_by_bcid_flush (demux_ptr, bcid)); 

	/* Loop through the list of receiver connection elements. */
	num_rx_elem = op_prg_list_size (demux_ptr->rx_conn_elems_lptr); 
	i = 0; 
	
	while (i < num_rx_elem)
		{
		/* Visit each receiver connection element in the list. */
		elem_ptr = (WimaxT_Receiver_Conn_Element*) op_prg_list_access (demux_ptr->rx_conn_elems_lptr, i); 
		
#ifndef OPD_NO_DEBUG	
			if (op_prg_odb_ltrace_active ("wimax_ho"))
				{
				char					msg1[512];
				WimaxT_Service_Flow*	service_flow_ptr;
				
				/* Cache the service flow.							*/
				service_flow_ptr = elem_ptr->service_flow_ptr;
		
				sprintf (msg1, "[%d] Checking:Flow Info CID[%d] svc_flow_ptr[%p] BCID[%d]  Svc class[%s] Src[%s]  Des[%s] SS_info_ptr[%p]  SrcMAC[%d]  DesMAC[%d]", 
					i, service_flow_ptr->cid, service_flow_ptr, service_flow_ptr->basic_cid, service_flow_ptr->service_class_name,
					service_flow_ptr->src_node_name_ptr, service_flow_ptr->dest_node_name_ptr, service_flow_ptr->ss_info_ptr,
					(int)service_flow_ptr->src_mac_objid, (int)service_flow_ptr->dest_mac_objid);

				op_prg_odb_print_minor (msg1, OPC_NIL);
				}
#endif	
		
		/* Only remove those that have the Basic CID of interest. */
		
		if (elem_ptr->basic_cid == bcid) 
			{
			
#ifndef OPD_NO_DEBUG	
			if (op_prg_odb_ltrace_active ("wimax_ho"))
				{	
				char					msg1[512];
				char					msg2[512];				
				WimaxT_Service_Flow* 	service_flow_ptr;

				/* Cache the service flow.							*/
				service_flow_ptr = elem_ptr->service_flow_ptr;
				
				/* Genrate the ODB string.							*/
				sprintf (msg1, "Flushing old BASIC_CID[%d] (for a MS that left this BS).", 
					elem_ptr->basic_cid);
		
				sprintf (msg2, "Current Flow Info CID[%d] svc_flow_ptr[%p] BCID[%d]  Svc class[%s] Src[%s]  Des[%s] SS_info_ptr[%p]  SrcMAC[%d]  DesMAC[%d]", 
					service_flow_ptr->cid, service_flow_ptr, service_flow_ptr->basic_cid, service_flow_ptr->service_class_name,
					service_flow_ptr->src_node_name_ptr, service_flow_ptr->dest_node_name_ptr, service_flow_ptr->ss_info_ptr,
					(int)service_flow_ptr->src_mac_objid, (int)service_flow_ptr->dest_mac_objid);

				op_prg_odb_print_minor ("DEMUX FLUSH:", msg1, msg2, OPC_NIL);
				}
#endif	
			
			/* Remove from queue. */
			op_prg_list_remove (demux_ptr->rx_conn_elems_lptr, i);
			
			wimax_support_from_demux_hash_one_cid_flush_by_cid (demux_ptr, elem_ptr->cid);
			
			num_rx_elem--; 
			}
		else
			i++; 
		}

	
	FOUT; 
	}

void 
wimax_support_from_demux_one_cid_flush (WimaxT_Demultiplexer* demux_ptr, WimaxT_Service_Flow* service_flow_ptr)
	{
	/* Eliminate one CID from the demultiplexer. */
	/* This is called by SS node. This flush 	 */
	/* operation flushes by old_cid. 			 */
	/* Old cid and the cid are the same except   */
	/* when the service flow is preadmitted by 	 */
	/* target BS during a handover, the cid is	 */
	/* modified by the target BS but the old_cid */
	/* remains consistent with respect to ss for */
	/* flushing during unsuccessful initial      */
	/* ranging.								     */
	
	FIN (wimax_support_from_demux_one_cid_flush (demux_ptr, service_flow_ptr)); 
		
	
	if (service_flow_ptr->old_cid == WIMAX_CID_INVALID)
		FOUT;
	
	/* Remove from hash by old_cid */
	wimax_support_from_demux_hash_one_cid_flush_by_cid (demux_ptr, service_flow_ptr->old_cid);
	
	FOUT; 
	}

void 
wimax_support_from_demux_hash_one_cid_flush_by_cid (WimaxT_Demultiplexer* demux_ptr, WimaxT_CID cid)
	{
	WimaxT_Receiver_Conn_Element*		elem_ptr = OPC_NIL; 
	/* Eliminate one CID from the demultiplexer. */
	FIN (wimax_support_from_demux_hash_one_cid_flush_by_cid (demux_ptr, service_flow_ptr)); 
		
	if (cid == WIMAX_CID_INVALID)
		FOUT;
	
	/* Remove from hash. */
	elem_ptr = (WimaxT_Receiver_Conn_Element*) prg_bin_hash_table_item_remove (demux_ptr->per_cid_index_hashtbl_ptr, &(cid)); 

	/* Change the information bits per symbol on the service   */
	/* flow to be 0					                           */
	wimax_support_flow_information_bits_stat_update (elem_ptr->service_flow_ptr, OPC_TRUE);

	/* Mop up the memory of the receiver connection element. */
	if (elem_ptr != OPC_NIL)
		wimax_support_receiver_conn_elem_destroy (elem_ptr); 
	
	FOUT; 
	}

static void
wimax_support_mac_ugs_next (void* state_ptr, int PRG_ARG_UNUSED (code))
	{
	WimaxT_UGS_Service_State*		service_state_ptr = OPC_NIL;
	double							service_duration  = 0.0; 
	/* Callback used in serving UGS queues.   */
	/* UGS queues are served by procedure     */
	/* call interrupts, scheduled to coincide */
	/* with dequeue times for UGS packets.    */
	/* All the information necessary for one  */
	/* function call is inside the state_ptr. */
	
	FIN (wimax_support_mac_ugs_next (state_ptr, code)); 
	
	/* Retrieve the information passed at the time  */
	/* the procedure call interrupt was scheduled.  */
	service_state_ptr = (WimaxT_UGS_Service_State*) state_ptr; 

	/* Sanity check */
	if (OPC_NIL == service_state_ptr)
		FOUT; 
	
	/* This is a DATA packet.						*/
	op_pk_nfd_set_int32 (service_state_ptr->serviced_pkptr, "Packet Role", WIMAX_DATA_PACKET);
	
	/* Deliver serviced packet to destination */
	wimax_support_pk_send (service_state_ptr->serviced_pkptr, 
		service_state_ptr->dest_module_objid, service_state_ptr->dest_instrm_index, 0); 
	
	/* Schedule next packet for service */
	if ((OPC_NIL != service_state_ptr->sq_elem_ptr->queue_ptr) && 
		(oms_buffer_is_empty (service_state_ptr->sq_elem_ptr->queue_ptr->buffer)	== OPC_FALSE))
		{
		/* Extract the packet from the buffer.	*/
		service_state_ptr->serviced_pkptr = (Packet *) oms_buffer_dequeue (service_state_ptr->sq_elem_ptr->queue_ptr->buffer, OmsC_Buffer_Position_Head, op_sim_time ());

		/* Update the statistics for this data queue.		*/			
		wimax_mac_support_dequeue_stat_update (service_state_ptr->sq_elem_ptr, service_state_ptr->serviced_pkptr);
		
		/* After dequeue, a packet is considered sent.	*/
		wimax_support_mac_data_traffic_sent_stat_update (service_state_ptr->sq_elem_ptr, service_state_ptr->serviced_pkptr, op_sim_time(), service_state_ptr->data_plane_info_ptr);
		
		/* Compute service duration, based on packet length */
		service_duration = (double) (((double) op_pk_total_size_get (service_state_ptr->serviced_pkptr))/((double) service_state_ptr->sq_elem_ptr->queue_ptr->ugs_service_rate_bps)); 
		
		/* Schedule the next procedure call interrupt */
		/* for the next packet to be serviced. 		  */
		service_state_ptr->sq_elem_ptr->queue_ptr->pending_service_evh = op_intrpt_schedule_call (op_sim_time () + service_duration, 0 /* dummy code */, 
				wimax_support_mac_ugs_next, (void*) service_state_ptr);
		}
	else
		{
		/* As long as we have packet in the UGS queue, these   */
		/* procedure call interrupts for service are scheduled */
		/* one from another in a chain. When there are no more */
		/* packets to serve out of the UGS queue, the chain of */
		/* procedure interrupt calls is broken. It will be re- */
		/* started, when a new packet arrives in the queue.    */
		
		/* For now, deallocate the memory used in state_ptr. */
		/* Use prg_mem_free, since this memory is pooled.    */
		/* Do not free in depth. 							 */
		prg_mem_free (service_state_ptr); 
		}

	FOUT; 
	}

static void
wimax_support_mac_br_next (void* state_ptr,  int PRG_ARG_UNUSED (code))
	{
	WimaxT_BR_Service_State*		service_state_ptr = OPC_NIL;
	int								num_retries		  =   1; 
	double							service_delay 	  = 0.0; 
	WimaxT_Contention_Params* 		contention_ptr	  = OPC_NIL; 
	
	/* Callback used in serving UGS queues.   */
	/* UGS queues are served by procedure     */
	/* call interrupts, scheduled to coincide */
	/* with dequeue times for UGS packets.    */
	/* All the information necessary for one  */
	/* function call is inside the state_ptr. */
	FIN (wimax_support_mac_br_next (state_ptr, code)); 
	
	/* Retrieve the state information */
	service_state_ptr = (WimaxT_BR_Service_State*)	state_ptr; 
	
	/* Sanity check */
	if (OPC_NIL == service_state_ptr)
		FOUT; 
	
	/* Cache reference to contention parameters. */
	contention_ptr = service_state_ptr->contention_params_ptr; 
	
	/* Deliver serviced bandwidth request to the destination */
	wimax_support_pk_send (service_state_ptr->serviced_pkptr, 
		service_state_ptr->dest_module_objid, service_state_ptr->dest_instrm_index, 0); 
	
	/* Schedule next packet for service */
	if ((OPC_NIL != service_state_ptr->bw_req_queue_ptr) &&
		(op_prg_list_size (service_state_ptr->bw_req_queue_ptr->br_queue) > 0))
		{
		/* Remove bandwidth request due to start service now */
		/* from the head of the queue and place it in state  */
		/* information associated with the procedure call    */
		/* interrupt. 										 */
		
		/* Removing the packet now rather than when transmission */
		/* starts is okay from the point of view of delays. Any  */
		/* future statistics trying to report the number of      */
		/* queued bandwidth requests may be skewed though. 		 */
		service_state_ptr->serviced_pkptr = (Packet*) op_prg_list_remove (service_state_ptr->bw_req_queue_ptr->br_queue, OPC_LISTPOS_HEAD); 
		
		/* Set the service delay to the precomputed value */
		service_delay = service_state_ptr->bw_req_queue_ptr->service_delay; 
		
		if (WimaxC_Best_Effort == service_state_ptr->scheduling_type)
			{
			/* Only for BE bandwidth requests, we should model an additional  */
			/* delay, to account for contention. To model contention, we      */
			/* generate a random number of retries. Number retries = 1, means */
			/* we do not have any retry, since the delay is:				  */
			/* (number-retries) * (delay to transmit one bandwidth request).  */
			
			/* Model contention by factoring a random number of retries */
			num_retries = wimax_support_random_retry_delay (contention_ptr);  
			
#ifndef OPD_NO_DEBUG	
			if (op_prg_odb_ltrace_active ("wimax_data"))
				{
				char	msg [256]; 
				sprintf (msg, "Queue is BE. Contention retries (%d). Service Delay per Bw Req (%.5f).", 
					num_retries, service_state_ptr->bw_req_queue_ptr->service_delay); 
				op_prg_odb_print_minor (msg, OPC_NIL); 
				}
#endif			
			}
		else
			{
			/* For rtPS, nrtPS connections, we need to include delay components */
			/* incurred in waiting for the next periodic poll. The poll period  */
			/* is retained as inter_poll_time, and the polls started at conn.   */
			/* setup. Right now, all connections are set up at time zero.       */
			service_delay = ceil(op_sim_time()/service_state_ptr->inter_poll_time)* service_state_ptr->inter_poll_time 
							- op_sim_time() + service_state_ptr->bw_req_queue_ptr->service_delay;  

#ifndef OPD_NO_DEBUG	
			if (WIMAX_TRACE_POLLING)
				{
				char  msg [256];
				char  sched_type [8];
				double 	poll_due_time;
				
				if (WimaxC_rtPS == service_state_ptr->scheduling_type)
					sprintf (sched_type, "rtPS"); 
				else
					sprintf (sched_type, "nrtPS"); 
				
				poll_due_time = ceil(op_sim_time()/service_state_ptr->inter_poll_time)* service_state_ptr->inter_poll_time; 
				
				sprintf (msg, "Bandwidth request reached head-of-queue in %s connection. It must wait for %.6f seconds for next poll.", 
					sched_type, poll_due_time - op_sim_time()); 
				op_prg_odb_print_major (msg, OPC_NIL); 
				
				sprintf (msg, "This is because polls arrive every %.6f seconds, and the next poll is due at %.6f seconds.", 
					service_state_ptr->inter_poll_time, poll_due_time); 
				op_prg_odb_print_minor (msg, OPC_NIL); 
				
				sprintf (msg, "Bandwidth request transmission lasts %.8f seconds from poll start at %.6f seconds", 
					service_state_ptr->bw_req_queue_ptr->service_delay, poll_due_time); 
				op_prg_odb_print_minor (msg, OPC_NIL); 
				
				sprintf (msg, "Bandwidth request transmission finishes at %.6f seconds.", 
					op_sim_time() + service_delay); 
				op_prg_odb_print_minor (msg, OPC_NIL); 
				}
#endif			
			}
		
		/* Schedule the next procedure call interrupt for the */
		/* bandwidth request extracted from the queue to be   */
		/* delivered to the destination. 					  */
		service_state_ptr->bw_req_queue_ptr->pending_service_evh = op_intrpt_schedule_call (
			op_sim_time() + num_retries*service_delay, 0 /* dummy arg */, 
			wimax_support_mac_br_next, (void*) service_state_ptr); 
		}
	else
		{
		/* As long as there are bandwidth requests in the queue, */
		/* the procedure call interrupts for serving them are    */
		/* scheduled one from another, in a chain. Now there are */
		/* no bandwidth requests to be served, so free state.    */
		/* The chain of procedure call interrupts will be jump-  */
		/* started again with the arrival of a new bandwidth     */
		/* request interrupt to be served at the queue. 		 */
		
		/* Use prg_mem_free, since the state is pooled memory.   */
		/* Do not free in depth. 								 */
		prg_mem_free (service_state_ptr); 
		}
	
	FOUT; 
	}

static void
wimax_support_mac_load_stat_update (WimaxT_Shaper_Queue_Elem* sq_elem_ptr, Packet* pkptr)
	{
	double						pk_size_bits;
	WimaxT_Service_Flow*		sf_ptr = OPC_NIL; 
	
	/** Update data load statistics .	**/
	FIN (wimax_support_mac_load_stat_update ());
		
	/* Cache the service flow */
	sf_ptr = sq_elem_ptr->service_flow_ptr; 
	
	/* Obtain the packet size in bits.							*/
	pk_size_bits = (double) op_pk_total_size_get (pkptr);

	/* WiMAX connection statistics.								*/
	Oms_Dim_Stat_Write (sf_ptr->tx_stat_handle_array [WimaxC_Load_Bits_Sec], pk_size_bits);
	Oms_Dim_Stat_Write (sf_ptr->tx_stat_handle_array [WimaxC_Load_Bits_Sec], 0.0);
	Oms_Dim_Stat_Write (sf_ptr->tx_stat_handle_array [WimaxC_Load_Packets_Sec], 1.0);
	Oms_Dim_Stat_Write (sf_ptr->tx_stat_handle_array [WimaxC_Load_Packets_Sec], 0.0);

	FOUT;					
	}

static void
wimax_support_mac_pk_in_queue_insert (Packet* pkptr,  WimaxT_Shaper_Queue_Elem* sq_elem_ptr, 
													WimaxT_Service_Flow* service_flow_ptr,
													WimaxT_Data_Plane_Config* data_plane_config_ptr, 
													WimaxT_Contention_Params* contention_ptr)
	{
	OmsT_Buffer_Enqueue	enqueue_result;
		
	/* This function is responsible for enqueing a packet in the queue component */
	/* of the shaper-queue element. Thus, this function should be called only    */
	/* after the packet emerges from the shaper. The action taken as the packet  */
	/* is inserted in the queue are different depending on the scheduling type.  */
	/* 1. If scheduling type is UGS, the packet is inserted into the queue and   */
	/* 	  checks related to the self-serving nature of the UGS queues are made.  */
	/*    By "self-serving", we mean the property of the UGS queue to serve out  */
	/* 	  packets at a constant rate, without any other triggers for service.    */
	/* 2. If scheduling type is rtPS, nrtPS or BE, the packet is inserted into   */
	/* 	  the queue. Immediately afterwards, a bandwidth request is generated    */
	/* 	  and inserted into an appropriate queue for bandwidth requests. This is */
	/* 	  because connections of these scheduling types depend on replies to     */
	/* 	  bandwidth requests in order to serve packets out of their queues. 	 */
	FIN (wimax_support_mac_pk_in_queue_insert (pkptr, sq_elem_ptr, service_flow_ptr, data_plane_config_ptr, contention_ptr)); 

	/* The arriving packet is a MAC PDU. Stampt the insertion time.				*/
	op_pk_stamp (pkptr);
	
	/* Enqueue packet. 								*/
	enqueue_result = oms_buffer_enqueue (sq_elem_ptr->queue_ptr->buffer, pkptr, OPC_NIL, op_sim_time ());
	
	/* If insertion failed stop this function.		*/
	if (enqueue_result != OmsC_Buffer_Enqueue_Success)
		{
		/* If the packet is valid, destroy it.		*/
		if (enqueue_result != OmsC_Buffer_Enqueue_Null_Packet)
			{
			/* Count this as a packet drop for this connection.	*/
			wimax_support_mac_traffic_dropped_stat_update (sq_elem_ptr, pkptr, data_plane_config_ptr);

			op_pk_destroy (pkptr);
			}
		
		FOUT;
		}
	
#ifndef OPD_NO_DEBUG	
		if (WIMAX_TRACE_DATA || op_prg_odb_ltrace_active ("wimax_bw_req"))
			{
			char	msg [256]; 
			
			/* Create a string that contains the buffer size in packets and bytes.	*/
			sprintf (msg, "CID[%d]\n\t\tEnqueuing Succesfull: Queue info: Packets[%.0f]  Bytes[%.0f] %p", 
				sq_elem_ptr->cid,
				oms_buffer_num_elements_get (sq_elem_ptr->queue_ptr->buffer), 
				oms_buffer_num_units_get (sq_elem_ptr->queue_ptr->buffer), sq_elem_ptr->queue_ptr->buffer); 
			op_prg_odb_print_minor (msg, OPC_NIL); 
			}
#endif
	
	/* Update the enqueuing statistics.				*/
	wimax_mac_support_queue_size_stat_update (sq_elem_ptr);	
	
	if (global_efficiency_on)
		{
		/* Actions done after a packet enqueue, */
		/* when efficiency is on. 				*/
		wimax_support_mac_pk_in_queue_efficiency_on (pkptr, sq_elem_ptr, service_flow_ptr, data_plane_config_ptr, contention_ptr); 
		}
	else
		{
		/* Actions done after a packet enqueue, */
		/* when efficiency is off. 				*/
		wimax_support_mac_pk_in_queue_efficiency_off (pkptr, sq_elem_ptr, service_flow_ptr); 
		}

	FOUT; 
	}

	
static void
wimax_support_mac_traffic_dropped_stat_update (WimaxT_Shaper_Queue_Elem* sq_elem_ptr, Packet* pkptr, WimaxT_Data_Plane_Config* data_plane_config_ptr)
	{
	double						pk_size_bits;
	int 						pk_role;
	WimaxT_Service_Flow*		sf_ptr = OPC_NIL; 
	
	/** Update data dropped statistics. Here traffic that is	**/
	/** dropped due to data buffers overhead is accounted.		**/
	FIN (wimax_support_mac_traffic_dropped_stat_update ());
	
	/* Cache the service flow. */
	sf_ptr = sq_elem_ptr->service_flow_ptr; 
	
	/* Obtain the packet size in bits.							*/
	pk_size_bits = (double) op_pk_total_size_get (pkptr);
	
	/* Get packet type: CTRL vs DATA*/
	pk_role = wimax_support_packet_role_get (pkptr);
	
	/* WiMAX connection statistics.								*/
	Oms_Dim_Stat_Write (sf_ptr->tx_stat_handle_array [WimaxC_Traffic_Dropped_Bits_Sec], pk_size_bits);
	Oms_Dim_Stat_Write (sf_ptr->tx_stat_handle_array [WimaxC_Traffic_Dropped_Bits_Sec], 0.0);
	Oms_Dim_Stat_Write (sf_ptr->tx_stat_handle_array [WimaxC_Traffic_Dropped_Packets_Sec], 1.0);
	Oms_Dim_Stat_Write (sf_ptr->tx_stat_handle_array [WimaxC_Traffic_Dropped_Packets_Sec], 0.0);

	/* Write the node's data statistics only if this is a data	*/
	/* packet. Control packet statistics per node are not 		*/
	/* currently available.										*/	
	if (pk_role	== WIMAX_DATA_PACKET)
		{
		/* WiMAX node statistics.									*/
		op_stat_write (data_plane_config_ptr->node_data_dropped_bps_stathdl, pk_size_bits);
		op_stat_write (data_plane_config_ptr->node_data_dropped_bps_stathdl, 0.0);
		op_stat_write (data_plane_config_ptr->node_data_dropped_pps_stathdl, 1.0);
		op_stat_write (data_plane_config_ptr->node_data_dropped_pps_stathdl, 0.0);
		}

	FOUT;					
	}

static void
wimax_support_mac_pk_in_queue_efficiency_off (Packet* pkptr, WimaxT_Shaper_Queue_Elem* sq_elem_ptr, 
	WimaxT_Service_Flow* service_flow_ptr)
	{
	double		bwr_size_bits;
	
	/* This function is called to perform steps that arise from the    */
	/* insertion of a new packet in a data connection queue, when      */
	/* efficiency mode is on. The actions taken after the packet is    */
	/* inserted in the queue are different depending on the scheduling */
	/* type. 														   */
	FIN (wimax_support_mac_pk_in_queue_efficiency_off (pkptr, sq_elem_ptr, service_flow_ptr)); 
	
	if (WimaxC_UGS == service_flow_ptr->params_ptr->scheduling_type || 
		WimaxC_ertPS == service_flow_ptr->params_ptr->scheduling_type)
		{
		/* UGS/ertPS connection. Do not do anything, periodic grants */
		/* should come to this UGS connection. 				   */
#ifndef OPD_NO_DEBUG	
		if (WIMAX_TRACE_DATA || op_prg_odb_ltrace_active ("wimax_bw_req"))
			{
			char	msg [256]; 
			
			/* Create a string that contains the buffer size in packets and bytes.	*/
			sprintf (msg, "Packet enqueued in UGS queue. Queue size: Packets[%.0f]  Bytes[%.0f] %p", 
				oms_buffer_num_elements_get (sq_elem_ptr->queue_ptr->buffer), 
				oms_buffer_num_units_get (sq_elem_ptr->queue_ptr->buffer), sq_elem_ptr->queue_ptr->buffer); 
			op_prg_odb_print_minor (msg, OPC_NIL); 
			}
#endif
		}
	else 
		{
		/* rtPS, nrtPS, BE connections. */

		/* If ARQ is enabled, then the actual size of the request is 		*/
		/* indcated by ARQ itself.											*/
		/* ARQ Send BWR only for those blocks within the transmission 		*/
		/* window, so the arrival of an SDU does not generate a BWR if the	*/
		/* the end of the transmission window is already reached.			*/
		if (wimax_sup_tx_arq_enabled(sq_elem_ptr))
			{
			/* Compute the size of the bandwidth request taking into account*/
			/* the ARQ TX window. This ARQ implementation considers that 	*/
			/* there cannot be bandwidth request beyond the window size.	*/
			bwr_size_bits = (double) wimax_arq_higher_layer_sdu_bwr_size_compute (sq_elem_ptr) * 8;
		
			/* Start the SYNC LOSS timer for this ARQ connection.			*/
			wimax_arq_sync_loss_timer_schedule (sq_elem_ptr->arq_tx_module_data_ptr);
			}
		else
			{
			/* When ARQ is disabled the BWR size is equal to the SDU size + */
			/* a generic MAC header.										*/
			/* We also need to account for the CRC Overhead in the Bandwidth*/
			/* Request that is sent out                                     */
			bwr_size_bits = (double) ((double) op_pk_total_size_get (pkptr) + MAC_HEADER_SIZE_BITS + (2 * WIMAXC_MAC_SUBHEADER_PACK_SIZE_BITS)) + WIMAXC_MAC_SUBHEADER_GRANT_MGMT_SIZE_BITS +(wimax_service_flow_crc_overhead_bits_get(service_flow_ptr));
			
#ifndef OPD_NO_DEBUG	
			if (WIMAX_TRACE_DATA || op_prg_odb_ltrace_active ("wimax_bw_req"))
				{
				char	msg [256]; 
				
				sprintf (msg, "Non-ARQ bandwidth request formed for SDU size (%d bits) + MAC (%d bits) + 2*PACK SUBHEADER (%d bits) + GRANT MGMT SUBHEADER (%d bits)", 
					(int) op_pk_total_size_get (pkptr), MAC_HEADER_SIZE_BITS, 2 * WIMAXC_MAC_SUBHEADER_PACK_SIZE_BITS, WIMAXC_MAC_SUBHEADER_GRANT_MGMT_SIZE_BITS);  
				op_prg_odb_print_major (msg, OPC_NIL); 
				}
#endif			
			}
		
		/* We generate a BWR only when its computed size is positive.		*/
		if (bwr_size_bits > 0)
			{
			/* Create and insert a new BWR into the bandwidth request 	*/
			/* queue.														*/
			wimax_support_bw_request_insert (sq_elem_ptr, (int) bwr_size_bits);
			}
		}
	
	FOUT; 
	}


static void
wimax_support_mac_pk_in_queue_efficiency_on (Packet* pkptr, WimaxT_Shaper_Queue_Elem* sq_elem_ptr, 
	WimaxT_Service_Flow* service_flow_ptr, WimaxT_Data_Plane_Config* data_plane_config_ptr, 
	WimaxT_Contention_Params* contention_ptr)
	{
	double				service_duration = 0.0;
	Packet*				bw_req_pkptr     = OPC_NIL; 
	/* This function is called to perform steps that arise from the    */
	/* insertion of a new packet in a data connection queue, when      */
	/* efficiency mode is on. The actions taken after the packet is    */
	/* inserted in the queue are different depending on the scheduling */
	/* type. 														   */
	
	/* 1. If scheduling type is UGS, after the packet is inserted into the queue,*/
	/* 	  checks related to the self-serving nature of the UGS queues are made.  */
	/*    By "self-serving", we mean the property of the UGS queue to serve out  */
	/* 	  packets at a constant rate, without any other triggers for service.    */
	/* 2. If scheduling type is rtPS, nrtPS or BE, after the packet is inserted  */
	/*    into the queue, a bandwidth request is generated and inserted into an  */
	/*    appropriate queue for bandwidth requests. This is because connections  */
	/*    of these scheduling types depend on replies to bandwidth requests in   */
	/*    order to serve packets out of their queues. 	 						 */
	FIN (wimax_support_mac_pk_in_queue_efficiency_on (pkptr, sq_elem_ptr, service_flow_ptr, contention_ptr));

	if (WimaxC_UGS == service_flow_ptr->params_ptr->scheduling_type ||
		WimaxC_ertPS == service_flow_ptr->params_ptr->scheduling_type)
		{
		/* UGS/ertPS connection. */
		if (WIMAX_TRACE_DATA)
			{
			char	msg [256]; 
			
			/* Create a string that contains the buffer size in packets and bytes.	*/
			sprintf (msg, "Packet enqueued in UGS queue. Queue size: Packets[%.0f]  Bytes[%.0f]", 
				oms_buffer_num_elements_get (sq_elem_ptr->queue_ptr->buffer), 
				oms_buffer_num_units_get (sq_elem_ptr->queue_ptr->buffer)); 
			op_prg_odb_print_minor (msg, OPC_NIL); 
			}
		
		/* The method of serving UGS queues by a chain of periodic procedure  */
		/* calls triggering at the sender is only applicable in efficiency    */
		/* mode. 															  */
		/* We need to check if there is a pending service interrupt for this  */
		/* UGS queue. The interrupts used to implement service are procedure  */
		/* call interrupts. Each time the interrupt happens and packet is     */
		/* delivered, the interrupt procedure schedules the delivery of the   */
		/* next packet (based on the rate of service and the size of the next */
		/* packet). Thus, if this is the first packet to arrive on an empty   */
		/* queue, there are no interrupts scheduled for delivery. In that     */
		/* case, we schedule a new interrupt. 								  */
		if (OPC_FALSE == op_ev_valid (sq_elem_ptr->queue_ptr->pending_service_evh))
			{
			WimaxT_UGS_Service_State*		service_state_ptr = OPC_NIL; 
			
			/* No packets are currently in service, dequeue the arriving 		*/
			/* packet.															*/
			pkptr = (Packet *) oms_buffer_dequeue (sq_elem_ptr->queue_ptr->buffer, OmsC_Buffer_Position_Head, op_sim_time ());
			
			/* Update the statistics for this data queue.		*/			
			wimax_mac_support_dequeue_stat_update (sq_elem_ptr, pkptr);
			
			/* After dequeue, a packet is considered sent.	*/
			wimax_support_mac_data_traffic_sent_stat_update (sq_elem_ptr, pkptr, op_sim_time(), data_plane_config_ptr);
			
			/* No interrupt pending. Schedule next for this packet's service. */
			service_duration = (double) ((double) op_pk_total_size_get (pkptr) / (double) sq_elem_ptr->queue_ptr->ugs_service_rate_bps); 
			
			/* Allocate state for the procedure call interrupt */
			/* The state includes the packet to be serviced    */
			/* from now until the interrupt is delivered,as    */
			/* well as the offset from the current time when   */
			/* the interrupt is delivered. 					   */
			service_state_ptr = wimax_support_mac_ugs_state_create (pkptr, sq_elem_ptr, 
				service_flow_ptr->dest_mac_objid, service_flow_ptr->dest_instrm_index, data_plane_config_ptr);
			
			/* Schedule an interrupt to dequeue next packet. */
			/* When the interrupt is delivered, the following happens : */
			/* 1. The serviced packet is direct-delivered to the dest.  */
			/* 2. The next packet in the queue (if any) leads to a new  */
			/*    interrupt being scheduled. 							*/
			sq_elem_ptr->queue_ptr->pending_service_evh = op_intrpt_schedule_call (op_sim_time () + service_duration, 0 /* dummy code */, 
				wimax_support_mac_ugs_next, (void*) service_state_ptr); 
			}
		}
	else 
		{
		/* rtPS, nrtPS, BE connections. */

		/* Now that the bandwidth request is generated, we have two cases: */
		/* Case1: This is the BS MAC. The bandwidth request can be passed  */
		/* 		  locally to the grant-making mechanism. 				   */
		/* Case2. This is not the BS MAC, it is an SS MAC. The bandwidth   */
		/* 		  request needs to be enqueued into an appropriate queue   */
		/* 		  for bandwidth requests. From bandwidth requests queues,  */
		/* 		  bandwidth request packets are sent from the SS to the BS */
		/* 		  where they are steered to the grant-making mechanism.    */
		
		if (WIMAX_BS_ROLE == data_plane_config_ptr->node_mac_role)
			{
			/* Case1. This is the BS MAC. */
			/* Invoke the control child process in this BS. Upon invocation,  */
			/* the control plane of this BS will notify directly the grant    */
			/* making mechanism residing in the control process of this BS.   */

			if (WIMAX_TRACE_DATA)
				{
				char	msg [256]; 
				
				/* Create a string that contains the buffer size in packets and bytes.	*/
				sprintf (msg, "Packet enqueued in non-UGS queue. Queue size: Packets[%.0f]  Bytes[%.0f]", 
				oms_buffer_num_elements_get (sq_elem_ptr->queue_ptr->buffer), 
				oms_buffer_num_units_get (sq_elem_ptr->queue_ptr->buffer)); 
				op_prg_odb_print_minor (msg, " BS MAC. Generate local Bandwidth Request Indication", OPC_NIL); 
				}

			wimax_support_mac_to_control_bw_req_indicate (service_flow_ptr, (int) op_pk_total_size_get(pkptr), OPC_FALSE /* No HARQ Retransmit*/, HARQC_INVALID_CHANNEL, OPC_NIL); 
			}
		else
			{
			/* We need to generate a bandwidth request for an amount */
			/* equal to the size of this packet. Generate it.        */
			bw_req_pkptr = wimax_support_bw_request_pk_generate (service_flow_ptr, (double) op_pk_total_size_get (pkptr)); 

			if (WIMAX_TRACE_DATA)
				{
				char	msg [256]; 
				
				/* Create a string that contains the buffer size in packets and bytes.	*/
				sprintf (msg, "Packet enqueued in non-UGS queue. Queue size: Packets[%.0f]  Bytes[%.0f]", 
				oms_buffer_num_elements_get (sq_elem_ptr->queue_ptr->buffer), 
				oms_buffer_num_units_get (sq_elem_ptr->queue_ptr->buffer)); 
				op_prg_odb_print_minor (msg, "SS MAC. Made Bw Req Packet and enqueued it in BR queue.", OPC_NIL); 
				}
			
			/* We need to check if there is a pending service interrupt for   */
			/* this bandwidth request queue. The interrupts used to implement */
			/* service are procedure call interrupts. One interrupt is        */
			/* scheduled from the previous one, in a chain of procedure call  */
			/* interrupts, as long as packets remain to be serviced in the    */
			/* queue. However if we run out of packets, the chain stops.      */
			/* Check now if we should not restart the chain of procedure call */
			/* interrupts on arrival of the current packet. 				  */
			if (!op_ev_valid (sq_elem_ptr->bw_req_queue_ptr->pending_service_evh))
				{
				WimaxT_BR_Service_State*		service_state_ptr = OPC_NIL; 
				int								num_retries	  	  = 1; 
				double							service_delay	  = 0.0; 	
				
				/* Allocate state for the procedure call interrupt */				
				service_state_ptr = wimax_support_mac_br_state_create (bw_req_pkptr, sq_elem_ptr->bw_req_queue_ptr, 
					service_flow_ptr->dest_mac_objid, service_flow_ptr->dest_instrm_index, 
					service_flow_ptr->params_ptr->scheduling_type, service_flow_ptr->params_ptr->inter_poll_time, 
					contention_ptr); 
				
				/* Only for BE bandwidth requests, we should model an additional  */
				/* delay, to account for contention. To model contention, we      */
				/* generate a random number of retries. Number retries = 1, means */
				/* we do not have any retry, since the delay is:				  */
				/* (number-retries) * (delay to transmit one bandwidth request).  */
				if (WimaxC_Best_Effort == service_flow_ptr->params_ptr->scheduling_type)
					{
					/* Model contention by factoring a random number of retries */
					num_retries = wimax_support_random_retry_delay (contention_ptr); 
					
					/* The service delay is set to a pre-computed component */
					service_delay = sq_elem_ptr->bw_req_queue_ptr->service_delay;
					
					if (WIMAX_TRACE_DATA)
						{
						char	msg [256]; 
						
						sprintf (msg, "Queue is BE. Contention retries (%d), Service Delay per Bw Req (%.5f).", 
							num_retries, service_delay); 
						op_prg_odb_print_minor (msg, OPC_NIL); 
						}
					}
				else
					{
					/* For rtPS, nrtPS connections, we need to include delay components */
					/* incurred in waiting for the next periodic poll. The poll period  */
					/* is retained as inter_poll_time, and the polls started at conn.   */
					/* setup. Right now, all connections are set up at time zero.       */
					service_delay = ceil(op_sim_time()/service_flow_ptr->params_ptr->inter_poll_time)* service_flow_ptr->params_ptr->inter_poll_time 
									- op_sim_time() + sq_elem_ptr->bw_req_queue_ptr->service_delay;  
										
					if (WIMAX_TRACE_POLLING)
						{
						char  msg [256];
						char  sched_type [8];
						double 	poll_due_time;
						
						if (WimaxC_rtPS == service_flow_ptr->params_ptr->scheduling_type)
							sprintf (sched_type, "rtPS"); 
						else
							sprintf (sched_type, "nrtPS"); 
						
						poll_due_time = ceil(op_sim_time()/service_flow_ptr->params_ptr->inter_poll_time)* service_flow_ptr->params_ptr->inter_poll_time; 
						
						sprintf (msg, "Lone bandwidth request in %s connection queue must wait for %.6f seconds for next poll.", 
							sched_type, poll_due_time - op_sim_time()); 
						op_prg_odb_print_major (msg, OPC_NIL); 
						
						sprintf (msg, "This is because polls arrive every %.6f seconds, and the next poll is due at %.6f seconds.", 
							service_flow_ptr->params_ptr->inter_poll_time, poll_due_time); 
						op_prg_odb_print_minor (msg, OPC_NIL); 
						
						sprintf (msg, "At %.6f seconds, when poll arrives, the bandwidth req. starts transmission, which lasts until %.6f seconds",
							poll_due_time, op_sim_time () + service_delay); 
						
						op_prg_odb_print_minor (msg, OPC_NIL); 
						}
					}
				
				/* Schedule an interrupt to dequeue next bandwidth request. */
				/* When the interrupt is delivered, the following happens:  */
				/* 1. The bandwidth request is direct delivered to the dest.*/
				/* 2. The next bandwidth request in the same queue (if any) */
				/*    leads to a new interrupt being scheduled. 			*/
				sq_elem_ptr->bw_req_queue_ptr->pending_service_evh = op_intrpt_schedule_call (
					op_sim_time () + num_retries*service_delay, 0 /* dummy code */, 
					wimax_support_mac_br_next, (void*) service_state_ptr); 	
				}
			else
				{
				/* Enqueue the bandwidth request in the appropriate queue */
				/* The queue is a list. Insert at the tail (and serve at  */
				/* the head. 											  */
				/* Note: the bandwidth requests for rtPS and nrtPS are    */
				/* queued on a per connection basis, whereas the bandwidth*/
				/* requests of the BE connections are all queued in one   */
				/* single queue. This is achieved by making the member    */
				/* "bw_req_queue_ptr" of the BE connections all point to  */
				/* the same queue, when the MAC conduits for BE conn. are */
				/* wired in the MAC plane. 								  */
				op_prg_list_insert (sq_elem_ptr->bw_req_queue_ptr->br_queue, bw_req_pkptr, OPC_LISTPOS_TAIL); 
				}
			}
		}

	FOUT; 
	}

void
wimax_support_mac_data_traffic_sent_stat_update (WimaxT_Shaper_Queue_Elem* sq_elem_ptr, Packet* pkptr, double time, WimaxT_Data_Plane_Config* data_plane_config_ptr)
	{
	double						pk_size_bits;
	WimaxT_Service_Flow* 		sf_ptr = OPC_NIL; 

	/** Update traffic sent statistics .	**/
	FIN (wimax_support_mac_data_traffic_sent_stat_update ());
	
	/* Cache the service flow. */
	sf_ptr = sq_elem_ptr->service_flow_ptr; 
	
	/* Get the packet size in bits.								*/	
	pk_size_bits = (double) op_pk_total_size_get (pkptr);
	
	/* WiMAX connection statistics.								*/
	Oms_Dim_Stat_Write_T (sf_ptr->tx_stat_handle_array [WimaxC_Traffic_Sent_Bits_Sec], pk_size_bits, time);
	Oms_Dim_Stat_Write_T (sf_ptr->tx_stat_handle_array [WimaxC_Traffic_Sent_Bits_Sec], 0.0, time);
	Oms_Dim_Stat_Write_T (sf_ptr->tx_stat_handle_array [WimaxC_Traffic_Sent_Packets_Sec], 1.0, time);
	Oms_Dim_Stat_Write_T (sf_ptr->tx_stat_handle_array [WimaxC_Traffic_Sent_Packets_Sec], 0.0, time); 

	/* Get packet type: CTRL vs DATA*/
	if (wimax_support_packet_role_get (pkptr) == WIMAX_DATA_PACKET)
		{
		/* WiMAX node statistics.									*/
		op_stat_write_t (data_plane_config_ptr->node_traffic_sent_bps_stathdl, pk_size_bits, time);
		op_stat_write_t (data_plane_config_ptr->node_traffic_sent_bps_stathdl, 0.0, time);
		op_stat_write_t (data_plane_config_ptr->node_traffic_sent_pps_stathdl, 1.0, time);
		op_stat_write_t (data_plane_config_ptr->node_traffic_sent_pps_stathdl, 0.0, time);
		}

	FOUT;					
	}

static WimaxT_UGS_Service_State*
wimax_support_mac_ugs_state_create (Packet* pkptr, WimaxT_Shaper_Queue_Elem* sq_elem_ptr, Objid dest_module_objid, 
	int dest_instrm_index, WimaxT_Data_Plane_Config* data_plane_info_ptr)
	{
	static Boolean					pmh_defined = OPC_FALSE;
	static Pmohandle 				service_state_pmh; 
	WimaxT_UGS_Service_State*		state_ptr   = OPC_NIL;
	
	/* Allocates the state used to make procedure call interrupts */
	/* for serving the UGS queues. 								  */
	FIN (wimax_support_mac_ugs_state_create (pkptr, sq_elem_ptr, dest_module_objid, dest_instrm_index)); 
	
	if (OPC_FALSE == pmh_defined)
		{
		service_state_pmh = prg_pmo_define ("Wimax UGS Procedure Interrupt", sizeof (WimaxT_UGS_Service_State), 20); 
		
		/* Prevent redundant definition */
		pmh_defined = OPC_TRUE; 
		}
	
	/* Allocate pooled memory, since there may be */
	/* a lot of alloc/dealloc for this type.      */
	state_ptr = (WimaxT_UGS_Service_State*) prg_pmo_alloc (service_state_pmh); 
	
	/* Initialize the state */
	state_ptr->serviced_pkptr 		= pkptr; 
	state_ptr->dest_module_objid 	= dest_module_objid; 
	state_ptr->dest_instrm_index 	= dest_instrm_index;
	state_ptr->sq_elem_ptr 			= sq_elem_ptr;  
	state_ptr->data_plane_info_ptr 	= data_plane_info_ptr;
	
	FRET (state_ptr); 
	}

static WimaxT_BR_Service_State*
wimax_support_mac_br_state_create (Packet* pkptr, WimaxT_Bw_Req_Queue* bw_req_queue_ptr,
	Objid dest_module_objid, int dest_instrm_index, WimaxT_Scheduling_Type	scheduling_type, 
	double inter_poll_time, WimaxT_Contention_Params* contention_ptr)
	{
	static Pmohandle			service_state_pmh; 
	static Boolean				pmh_defined = OPC_FALSE; 
	WimaxT_BR_Service_State*	state_ptr	= OPC_NIL;
	
	FIN (wimax_support_mac_br_state_create (pkptr, bw_req_queue_ptr, dest_module_objid, dest_instrm_index)); 
	
	if (OPC_FALSE == pmh_defined)
		{
		service_state_pmh = prg_pmo_define ("Wimax BR Procedure Interrupt", sizeof (WimaxT_BR_Service_State), 20); 
		
		/* Prevent redundant definition */
		pmh_defined = OPC_TRUE; 
		}
	
	/* Allocate pooled memory, since there may be */
	/* a lot of alloc/dealloc for this type. 	  */
	state_ptr = (WimaxT_BR_Service_State*) prg_pmo_alloc (service_state_pmh); 
	
	/* Initialize state */
	state_ptr->serviced_pkptr 			= pkptr; 
	state_ptr->bw_req_queue_ptr 		= bw_req_queue_ptr; 
	state_ptr->dest_module_objid		= dest_module_objid; 
	state_ptr->dest_instrm_index 		= dest_instrm_index;
	state_ptr->scheduling_type  		= scheduling_type; 
	state_ptr->inter_poll_time 			= inter_poll_time; /* only for rtPS, nrtPS */
	state_ptr->contention_params_ptr 	= contention_ptr; 
	
	FRET (state_ptr);
	}


int 
wimax_support_packet_role_get (Packet* pkptr)
	{
	int pk_role;
	
	/** Obtian the packet role (DATA or CONTROL).			**/
	FIN (wimax_support_packet_role_get ());
	
	/* Get packet type: CTRL vs DATA						*/
	if (op_pk_nfd_exists (pkptr, "Packet Role"))
		{
		op_pk_nfd_get_int32 (pkptr, "Packet Role", &pk_role);
		}
	else
		{
		/* If the role field does not exist in the packet 	*/
		/* then	it is raw higher layer packet: DATA.		*/
		pk_role = WIMAX_DATA_PACKET;	
		}
	
	FRET (pk_role);
	}
	
void
wimax_support_mac_connection_pk_enqueue (Packet* sdu_pkptr, WimaxT_CID cid, WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_Contention_Params* contention_ptr)
	{
	WimaxT_Shaper_Queue_Elem*		sq_elem_ptr 		= OPC_NIL;
	WimaxT_Service_Flow*			service_flow_ptr 	= OPC_NIL; 
	Packet*							pkptr 				= OPC_NIL;
	int								pk_role;
	
	/** This function takes a packet and enqueues it in the MAC	**/
	/** conduit corresponding to a CID.    					   	**/
	FIN (wimax_support_mac_connection_pk_enqueue ()); 

	pk_role = wimax_support_packet_role_get (sdu_pkptr);

	if (pk_role == WIMAX_DATA_PACKET)
		/* A new packet came from the higher layer. */
		/* Update the packet counter across all     */
		/* the connections queues in the mux.       */
		data_plane_config_ptr->mux_ptr->num_packets++; 
	
	/* Use the CID as a key into a hash of shaper-queue elements */
	/* in order to find the shaper-queue for the CID connection. */
	sq_elem_ptr = (WimaxT_Shaper_Queue_Elem*) wimax_sup_mux_conn_get(data_plane_config_ptr->mux_ptr, cid); 

	if (sq_elem_ptr != OPC_NIL && pk_role == WIMAX_DATA_PACKET) 
		wimax_support_mac_load_stat_update (sq_elem_ptr, sdu_pkptr);
	
	if ((sq_elem_ptr == OPC_NIL) || 
		(sq_elem_ptr->is_active == OPC_FALSE) || 
		((data_plane_config_ptr->node_mac_role != WIMAX_SS_ROLE )&& wimax_bs_ho_ms_resource_retain_timer_active(sq_elem_ptr->ss_info_ptr)))
		{
		if (pk_role == WIMAX_DATA_PACKET)
			/* There is no active connection/flow associated to this 		*/
			/* packet, collect load statistics on per-node basis only.		*/
			wimax_support_mac_traffic_dropped_stat_only_node_update (sdu_pkptr, data_plane_config_ptr);
		
		/* The connection is absent or temporarily inactive. 		  */
		/* Inactive connections should have their classifiers removed */
		/* so no packet can be mapped to them during their period of  */
		/* inactivity. If we still get a packet mapped, drop it. 	  */
		op_pk_destroy (sdu_pkptr); 
		
		FOUT; 
		}
		
	/* Cache a reference to the service flow in a local variable */
	service_flow_ptr = sq_elem_ptr->service_flow_ptr;
	
	if (service_flow_ptr == OPC_NIL)
		{
		if (pk_role == WIMAX_DATA_PACKET)
			/* There is no flow associated to this 							*/
			/* packet, collect load statistics on per-node basis only.		*/
			wimax_support_mac_traffic_dropped_stat_only_node_update (sdu_pkptr, data_plane_config_ptr);
		
		/* We must be aware of which service flow this */
		/* MAC conduit (shaper + queue) serves. If we  */
		/* not have the service flow info available,   */
		/* we cannot handle this packet correctly, so  */
		/* drop it. 								   */
		op_pk_destroy (sdu_pkptr); 
		
		FOUT; 
		}

	if (global_efficiency_on)
		{
		/* In the efficiency on version, we enqueue MAC */
		/* PDUs at this point, since we are not doing   */
		/* fragmentation and/or packing. 				*/
		
		/* The packet that came from the higher layer */
		/* is the SDU for the MAC layer. Encapsulate  */
		/* the SDU into a MAC PDU, before enqueuing.  */

		if (pk_role == WIMAX_DATA_PACKET)
			{
			/* Create MAC PDU */
			pkptr = wimax_support_generic_mac_pdu_create (cid);			
		
			/* Encapsulate the payload SDU */
			op_pk_nfd_set_pkt (pkptr, "MAC SDU", sdu_pkptr); 
			}
		else
			pkptr = sdu_pkptr;
		
		/* Enqueue MAC PDU. */
		wimax_support_mac_pk_in_queue_insert (pkptr, sq_elem_ptr, service_flow_ptr, data_plane_config_ptr, contention_ptr);
		}
	else
		{
		/* If efficiency is not on, enqueue MAC SDU. There */
		/* is no point into forming PDUs now, before       */
		/* fragmentation and/or packing. 				   */
		wimax_support_mac_pk_in_queue_insert (sdu_pkptr, sq_elem_ptr, service_flow_ptr, data_plane_config_ptr, contention_ptr);
		}

	FOUT; 
	}

void
wimax_support_mac_traffic_dropped_stat_only_node_update (Packet* pkptr, WimaxT_Data_Plane_Config* data_plane_config_ptr)
	{
	double						pk_size_bits;
	
	/** Update data dropped statistics. Here traffic that is	**/
	/** dropped due to data buffers overhead is accounted.		**/
	FIN (wimax_support_mac_traffic_dropped_stat_only_node_update ());
	
	/* Obtain the packet size in bits.							*/
	pk_size_bits = (double) op_pk_total_size_get (pkptr);
	
	/* WiMAX node statistics.									*/
	op_stat_write (data_plane_config_ptr->node_data_dropped_bps_stathdl, pk_size_bits);
	op_stat_write (data_plane_config_ptr->node_data_dropped_bps_stathdl, 0.0);
	op_stat_write (data_plane_config_ptr->node_data_dropped_pps_stathdl, 1.0);
	op_stat_write (data_plane_config_ptr->node_data_dropped_pps_stathdl, 0.0);

	FOUT;					
	}

void
wimax_support_service_flow_destroy (WimaxT_Service_Flow** service_flow_pptr)
	{
	/** Destroys the specified service flow.				**/
	/** This function is currently used only to destroy		**/
	/** Basic CID service flows, all other flows are 		**/
	/** perpetual.											**/
	FIN (wimax_support_service_flow_destroy());

	/* Make sure the flow exists.							*/
	if (*service_flow_pptr == OPC_NIL)
		FOUT;
	
	/* Destroy ARQ allocation if needed.					*/
	if (OPC_TRUE == wimax_sup_conn_arq_enabled((*service_flow_pptr)))
		op_prg_mem_free ((*service_flow_pptr)->arq_params_ptr);
	
	/*  Destroy ertPS state if needed.						*/
	if ((*service_flow_pptr)->ertps_state_ptr != OPC_NIL)
		op_prg_mem_free ((*service_flow_pptr)->ertps_state_ptr);
	
	/* Destroy flow parameters.								*/
	if ((*service_flow_pptr)->params_ptr != OPC_NIL)
		op_prg_mem_free ((*service_flow_pptr)->params_ptr);
	
	/* Free the service flow memory.						*/
	op_prg_mem_free (*service_flow_pptr);
	
	FOUT;
	}
	

void
wimax_support_ss_info_destroy (WimaxT_Associated_SS_Info**	ms_info_pptr)
	{
	List*		harq_ul_service_flow_lptr;
	List*		harq_dl_service_flow_lptr;
	
	/** Destroys the SS record allocation (WimaxT_Associated_SS_Info).	**/
	/** This includes the deallocation of the Basic CID service flow.	**/	
	FIN (wimax_support_ss_info_destroy ());
	
	/* HARQ consideration: Free the memory associated with HARQ module.		*/
	/* We also need to reinitialize the state of the HARQ connection of interest.	*/
	if ((*ms_info_pptr)->harq_transmission_handle != OPC_NIL)
		{
		harq_support_connection_flush ((*ms_info_pptr)->harq_transmission_handle);
		op_prg_mem_free ((*ms_info_pptr)->harq_transmission_handle);
		}
	
	if ((*ms_info_pptr)->harq_reception_handle != OPC_NIL)
		{
		harq_support_connection_flush ((*ms_info_pptr)->harq_reception_handle);
		op_prg_mem_free ((*ms_info_pptr)->harq_reception_handle);
		}
	
	harq_ul_service_flow_lptr = (*ms_info_pptr)->harq_ul_service_flow_lptr;
	if (harq_ul_service_flow_lptr != OPC_NIL)
		{
		while (op_prg_list_size (harq_ul_service_flow_lptr) > 0)
			op_prg_list_remove (harq_ul_service_flow_lptr, OPC_LISTPOS_HEAD);
		op_prg_mem_free ((*ms_info_pptr)->harq_ul_service_flow_lptr);
		
		op_prg_mem_free ((*ms_info_pptr)->harq_lost_ul_transmit_chan_arr);
		}
	
	harq_dl_service_flow_lptr = (*ms_info_pptr)->harq_dl_service_flow_lptr;
	if (harq_dl_service_flow_lptr != OPC_NIL)
		{
		while (op_prg_list_size (harq_dl_service_flow_lptr) > 0)	
			op_prg_list_remove (harq_dl_service_flow_lptr, OPC_LISTPOS_HEAD);
		op_prg_mem_free ((*ms_info_pptr)->harq_dl_service_flow_lptr);
	
		op_prg_mem_free ((*ms_info_pptr)->harq_explicit_ack_chan_arr);
		op_prg_mem_free ((*ms_info_pptr)->harq_lost_dl_transmit_chan_arr);
		
		}
	
	wimax_support_service_flow_destroy (&((*ms_info_pptr)->dl_control_basic_cid_svc_flow_ptr));
	
	op_ev_cancel_if_pending ((*ms_info_pptr)->ms_scan_state_ptr->scan_start_evhdl);
	op_prg_mem_free ((*ms_info_pptr)->ms_scan_state_ptr);
	
	op_ev_cancel_if_pending ((*ms_info_pptr)->ms_ho_state_ptr->resource_retain_timer_evhdl);
	
	if((*ms_info_pptr)->ms_ho_state_ptr->target_bs_list_lptr != OPC_NIL)
		{
		op_prg_list_free((*ms_info_pptr)->ms_ho_state_ptr->target_bs_list_lptr);
		op_prg_mem_free((*ms_info_pptr)->ms_ho_state_ptr->target_bs_list_lptr);
		}
	
	op_prg_mem_free ((*ms_info_pptr)->ms_ho_state_ptr);
	
	op_prg_mem_free ((*ms_info_pptr)->ul_svc_flow_lptr);
	op_prg_mem_free ((*ms_info_pptr)->dl_svc_flow_lptr);
	
	op_prg_mem_free (*ms_info_pptr);
	
	FOUT;
	}

WimaxT_Associated_SS_Info*
wimax_support_ss_info_get_from_cid (WimaxT_Data_Plane_Config* data_plane_info_ptr, int cid)
	{
	WimaxT_Receiver_Conn_Element*	rx_conn_elem_ptr;

	/** Provides the ss info pointer given a CID.			**/
	FIN (wimax_support_ss_info_get_from_cid);
	
	/* Use the CID as a key into a hash of receiver elements*/
	/* in order to find the corresponding connection. 		*/
	rx_conn_elem_ptr = (WimaxT_Receiver_Conn_Element *) wimax_sup_demux_conn_get(data_plane_info_ptr->demux_ptr, cid); 
	
	if (rx_conn_elem_ptr == OPC_NIL)
		FRET (OPC_NIL);

	FRET (rx_conn_elem_ptr->service_flow_ptr->ss_info_ptr);
	}


WimaxT_Associated_SS_Info*
wimax_support_ss_info_get_from_svf (WimaxT_Data_Plane_Config* data_plane_info_ptr, WimaxT_Service_Flow* service_flow_ptr)
	{
	WimaxT_Associated_SS_Info*	ss_info_ptr 		= OPC_NIL;
	Objid						ss_mac_objid;

	/** Provides the ss info pointer given a SVF.			**/
	FIN (wimax_support_ss_info_get_from_cid);
	
	if (service_flow_ptr->direction == WimaxC_Direction_UL)
		{
		ss_mac_objid = service_flow_ptr->src_mac_objid;
		}
	else
		{
		ss_mac_objid = service_flow_ptr->dest_mac_objid;
		}
		
	ss_info_ptr = (WimaxT_Associated_SS_Info*) prg_bin_hash_table_item_get (data_plane_info_ptr->associated_ss_hash_ptr, (int*) (&ss_mac_objid)); 

	FRET (ss_info_ptr);
	}

WimaxT_Notification_State*
wimax_support_notification_state_create (void* 	client_notify_vptr, double threshold, Objid client_mod_objid, WimaxT_Measurement_Module_Type mod_type, WimaxT_Measurement_Threshold_Direction threshold_direction)
	{
	WimaxT_Notification_State*		notify_state_ptr = OPC_NIL; 
	
	/** Allocate memory for and initialize the notificiation state 	**/
	FIN (wimax_suppport_notification_state_create (client_notify_vptr, threshold, client_mod_objid, mod_type, threshold_direction)); 
	
	/* Allocate */
	notify_state_ptr = (WimaxT_Notification_State*) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_Notification_State)); 
	
	/* Initialize */
	notify_state_ptr->client_state_ptr 		= client_notify_vptr; 
	notify_state_ptr->threshold 			= threshold; 
	notify_state_ptr->is_enabled			= OPC_TRUE; 
	notify_state_ptr->client_mod_objid		= client_mod_objid;
	notify_state_ptr->threshold_direction   = threshold_direction;
	notify_state_ptr->mod_type              = mod_type;
	
	FRET (notify_state_ptr); 
	}

WimaxT_Notification_State*
wimax_support_notification_state_get (WimaxT_Measurement_Entity * m_entity_ptr, WimaxT_Measurement_Module_Type mod_type, WimaxT_Measurement_Threshold_Direction threshold_direction)
	{
	List * notify_state_lptr = OPC_NIL;
	WimaxT_Notification_State*		notify_state_ptr = OPC_NIL; 
	int index;
	int num_entries;
	
	/** Find a matching notification state based on the input */
	/** If no such state is found, return NIL                 */
	FIN (wimax_suppport_notification_state_get (m_entity_ptr, mod_type, threshold_direction));
	
	notify_state_lptr = m_entity_ptr->notify_state_lptr;
	
	if (notify_state_lptr == OPC_NIL)
		FRET (OPC_NIL);

	num_entries = op_prg_list_size (notify_state_lptr);

	for (index = 0; index < num_entries; index++)
		{
		notify_state_ptr = (WimaxT_Notification_State*) op_prg_list_access (notify_state_lptr, index);
		if (notify_state_ptr->mod_type == mod_type && notify_state_ptr->threshold_direction == threshold_direction)
			FRET (notify_state_ptr);
		}

	FRET (OPC_NIL);
	}

WimaxT_Measurement_State*
wimax_support_measurement_state_create (double alpha)
	{
	WimaxT_Measurement_State*	m_state_ptr = OPC_NIL; 
	
	/** Allocate memory for and initialize the measurement state.	**/
	FIN (wimax_support_measurement_state_create (alpha)); 
	
	m_state_ptr = (WimaxT_Measurement_State*) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_Measurement_State)); 
	
	m_state_ptr->avg 		= (double) 0.0; 
	m_state_ptr->sq_avg		= (double) 0.0; 
	m_state_ptr->stdev 		= (double) 0.0; 
	m_state_ptr->alpha      = alpha; 
	
	/* The timestamp is always set to invalid, on intial start or on subsequent re-start. 	*/
	/* This helps avoid taking an arbitrary initial setting into the weighted average. 		*/
	m_state_ptr->last_timestamp = WIMAXC_TIMESTAMP_INVALID; 
	
	FRET (m_state_ptr); 
	}


WimaxT_Measurement_Entity*
wimax_support_measurement_entity_create (WimaxT_Notification_State* notify_state_ptr, WimaxT_Measurement_State* measure_state_ptr)
	{
	WimaxT_Measurement_Entity* 		m_entity_ptr = OPC_NIL; 
	
	/** Allocate memory for and initialize the memory measurement state.	**/
	/** In order to create a measurement entity, without registering     	**/
	/** any client for notifications, pass OPC_NIL for notify_state_ptr. 	**/
	
	/** This function will be called as follows: 							**/
	/** 1. At the BS, as soon as a new SS joins (is given a Basic CID).  	**/
	/** 2. At the SS, as soon as a new BS is targeted. 						**/
	FIN (wimax_support_measurement_entity_create (notify_state_ptr, measure_state_ptr)); 
	
	/* Allocate memory. 													*/
	m_entity_ptr = (WimaxT_Measurement_Entity*) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_Measurement_Entity)); 
	
	/* Initialize. 															*/
	m_entity_ptr->notify_state_lptr = op_prg_list_create ();

	if (notify_state_ptr != OPC_NIL)
		op_prg_list_insert (m_entity_ptr->notify_state_lptr, notify_state_ptr, OPC_LISTPOS_TAIL);
	
	m_entity_ptr->measure_state_ptr = measure_state_ptr; 
	
	FRET (m_entity_ptr); 
	}


WimaxT_Measurement_Entity*									
wimax_support_measurement_element_create_insert (PrgT_Bin_Hash_Table* hash_ptr, double alpha, int key)
	{
	WimaxT_Measurement_Entity*		m_entity_ptr;
	WimaxT_Measurement_Entity*		tmp_entity_ptr 		= OPC_NIL; 
	WimaxT_Measurement_State* 		measure_state_ptr 	= OPC_NIL;

	/** Creates a measurement entity and insert it in the 	**/
	/** specified hash table.								**/
	FIN (wimax_support_measurement_element_create_insert ());
	
	/* Create the measurement state.						*/
	measure_state_ptr = wimax_support_measurement_state_create (alpha); 
	
	/* Create the measurement entity with state only.		*/	
	m_entity_ptr = wimax_support_measurement_entity_create (OPC_NIL /* No notify state is provided */, measure_state_ptr); 
		
	/* Store the key of the measurement entity.				*/	
	m_entity_ptr->measure_state_ptr->key = key;
	
	/* Insert the entity in the hash.						*/
	prg_bin_hash_table_item_insert (hash_ptr, &key, m_entity_ptr, (void**) &tmp_entity_ptr); 
	
	/* Returnt the new measurement entity.					*/
	FRET (m_entity_ptr);
	}


Boolean
wimax_support_measurement_read (WimaxT_Measurement_Entity* m_entity_ptr, double* value_ptr)
	{
	WimaxT_Measurement_State*				m_state_ptr = OPC_NIL;
	
	/** Reads most current average. 						**/
	/** Returns TRUE, if read successful. 					**/
	/** Returns FALSE, if something prevented the retrieval	**/
	/** 	of the measurement. 							**/
	FIN (wimax_support_measurement_read (m_entity_ptr)); 
	
	if (OPC_NIL == m_entity_ptr) FRET (OPC_FALSE); 
	m_state_ptr = m_entity_ptr->measure_state_ptr; 
	if (OPC_NIL == m_state_ptr) FRET (OPC_FALSE); 
	if (OPC_DBL_NEG_INFINITY == m_state_ptr->avg_db) FRET (OPC_FALSE);
	
	*value_ptr = (double) (m_state_ptr->avg); /* linear, not dB scale */
	
	FRET (OPC_TRUE); 
	}

Boolean
wimax_support_measurement_read_db (WimaxT_Measurement_Entity* m_entity_ptr, double* value_ptr)
	{
	WimaxT_Measurement_State*				m_state_ptr = OPC_NIL;
	
	/** Reads most current average. 			**/
	/** Returns TRUE, if read successful. 		**/
	/** Returns FALSE, if something prevented the retrieval of the measurement. */
	FIN (wimax_support_measurement_read_db (m_entity_ptr)); 
	
	if (OPC_NIL == m_entity_ptr) FRET (OPC_FALSE); 
	m_state_ptr = m_entity_ptr->measure_state_ptr; 
	if (OPC_NIL == m_state_ptr) FRET (OPC_FALSE); 
	if (OPC_DBL_NEG_INFINITY == m_state_ptr->avg_db) FRET (OPC_FALSE);
	
	(*value_ptr) = (double)(m_state_ptr->avg_db); /* linear, not dB scale */
	
	FRET (OPC_TRUE); 
	}

void
wimax_support_measurement_write (WimaxT_Measurement_Entity* m_entity_ptr, double value_db, double alpha)
	{
	WimaxT_Measurement_State*				m_state_ptr = OPC_NIL; 
	WimaxT_Notification_State*				n_state_ptr = OPC_NIL; 
	double									value;
	List *                                  notify_state_lptr = OPC_NIL;
	int                                     notify_state_index = 0;
	int                                     notify_states = 0;

	/** This function is called from the pipeline to record a new value **/
	/** inside the measurement entity. 								   	**/
	FIN (wimax_support_measurement_write (m_entity_ptr, value)); 
	
	/* Make sure the measurement entity exists.							*/
	if (OPC_NIL == m_entity_ptr) 
		FOUT; 
	
	/* Convert from dB into linear scale.								*/
	value = (double) pow (10.0, value_db/10.0); 

	/* Obtain the state information.									*/
	m_state_ptr = m_entity_ptr->measure_state_ptr; 
	
	/* If we just (re)started the measurement, there is no historical 	*/
	/* average to weigh against the first measurement. 				  	*/
	if (WIMAXC_TIMESTAMP_INVALID == m_state_ptr->last_timestamp)
		{
		if (value_db == OPC_DBL_NEG_INFINITY)
			op_prg_odb_bkpt ("bug");
	
		if (value == OPC_DBL_NEG_INFINITY)
			op_prg_odb_bkpt ("bug");
		
		m_state_ptr->avg = value; 
		m_state_ptr->avg_db = value_db; 		
		m_state_ptr->sq_avg = value*value; 
		m_state_ptr->stdev = (double) 0.0; 
		m_state_ptr->last_timestamp = op_sim_time(); 
		}
	else 
		{
		m_state_ptr->avg = (double) ((1.0 - alpha) * m_state_ptr->avg + alpha * value); 
		m_state_ptr->sq_avg = (double) ((1.0 - alpha) * m_state_ptr->sq_avg + alpha * value * value); 
		m_state_ptr->stdev = (double) (m_state_ptr->sq_avg - m_state_ptr->avg * m_state_ptr->avg); 
		m_state_ptr->last_timestamp = op_sim_time(); 
		
		m_state_ptr->avg_db = (double) (10.0 * log10 (m_state_ptr->avg)); 
		}
	
	/* Loop over all notification states and determine if any events need   */
	/* to be triggered                                                      */
	/* Based on the notification threshold, a decision is taken whether */
	/* to notify the registered client (if any registered by now).		*/
	notify_state_lptr = m_entity_ptr->notify_state_lptr;
	notify_states = op_prg_list_size (notify_state_lptr);
	for (notify_state_index = 0; notify_state_index < notify_states; notify_state_index++)
		{
		n_state_ptr =  (WimaxT_Notification_State*) op_prg_list_access (notify_state_lptr, notify_state_index);
	
#ifndef OPD_NO_DEBUG	
		if (op_prg_odb_ltrace_active ("wimax_measure"))
			{
			char msg1 [256];
			char msg2 [256];		
			
			sprintf (msg1, "KEY [%d]  Latest value [%6.22f]dB  [%6.22f]mW; AVG [%6.22f]dB  [%6.22f]mW", 
				m_state_ptr->key, value_db, value, m_state_ptr->avg_db , m_state_ptr->avg);
			
			if (n_state_ptr != OPC_NIL)
				sprintf (msg2, "Alpha [%f]  Threshold [%f]  Notification PTR[%p]  Enabled[%s]", 
					alpha, n_state_ptr->threshold, n_state_ptr, n_state_ptr->is_enabled ? "Yes":"No");
			else
				sprintf (msg2, "Alpha [%f]  Threshold [NOT ACTIVE]  Notification PTR[NOT ACTIVE]  Enabled[NO]", 
					alpha);
		
			op_prg_odb_print_major ("UPDATING measurement", msg1, msg2, OPC_NIL);
			}
#endif

		/* For each notification state Check if the state active and if the     */
		/* specified threshold was crossed in the particular direction          */
		if ((OPC_NIL != n_state_ptr) && (n_state_ptr->is_enabled) 
			&& (((m_state_ptr->avg_db < n_state_ptr->threshold) && (n_state_ptr->threshold_direction == WimaxC_Measurement_Threshold_Direction_Down))
				|| ((m_state_ptr->avg_db > n_state_ptr->threshold) && (n_state_ptr->threshold_direction == WimaxC_Measurement_Threshold_Direction_Up))))
			{
			/* Cancel any pending notification.									*/
			op_ev_cancel_if_valid (n_state_ptr->notify_evh);
			
			/* Send the notification to the client of this measurement entity	*/
			/* and include the state information.								*/
			op_ev_state_install (n_state_ptr, OPC_NIL);
			n_state_ptr->notify_evh = op_intrpt_schedule_remote (op_sim_time(), WIMAXC_MEASUREMENTS_CODE, n_state_ptr->client_mod_objid); 
			op_ev_state_install (OPC_NIL, OPC_NIL);		
			}
		}
	FOUT; 
	}

void
wimax_support_measurement_reset (WimaxT_Measurement_Entity* m_entity_ptr)
	{
	WimaxT_Measurement_State*				m_state_ptr = OPC_NIL; 
	/** Brings the measurement entity to the state preceding the	**/
	/** recording of the first measurement. All history is lost  	**/
	/** as a result. This is useful, when the most recent measu- 	**/
	/** rement occured too long ago to be useful anymore. 			**/
	FIN (wimax_support_measurement_reset (m_entity_ptr)); 
	
	if (OPC_NIL == m_entity_ptr) FOUT; 
	
	m_state_ptr = m_entity_ptr->measure_state_ptr; 
	
	/* Reset all members, except alpha. It is assumed */
	/* that alpha has been set initially. 			  */
	m_state_ptr->last_timestamp = WIMAXC_TIMESTAMP_INVALID; 
	m_state_ptr->avg 		= (double) 0.0; 
	m_state_ptr->sq_avg		= (double) 0.0;
	m_state_ptr->stdev 		= (double) 0.0;

	FOUT; 
	}

void
wimax_support_measurement_notify_threshold_set (WimaxT_Measurement_Entity* m_entity_ptr, double value, WimaxT_Measurement_Module_Type mod_type, WimaxT_Measurement_Threshold_Direction threshold_direction)
	{
	WimaxT_Notification_State*		notify_state_ptr = OPC_NIL;
	/** Sets a new threshold to be used to determine 	**/
	/** if a notification is necessary. 				**/
	FIN (wimax_support_measurement_notify_threshold_set (m_entity_ptr, value, mod_type, threshold_direction)); 
	
	if (OPC_NIL == m_entity_ptr) FOUT;

	notify_state_ptr = wimax_support_notification_state_get (m_entity_ptr, mod_type, threshold_direction);

	if (OPC_NIL == notify_state_ptr) FOUT; 
	
	notify_state_ptr->threshold = value;
	
	FOUT; 
	}
	
void
wimax_support_service_flow_to_new_bs_adjust (WimaxT_Service_Flow* service_flow_ptr, WimaxT_BS_Params* bs_params_ptr)
	{
	/** Adjust the new service flow to a newly selected BS. 	**/
	/** This means adjusting the endpoint (source or dest.) 	**/
	/** information of the flow to point from the old BS to		**/
	/** the new BS, as needed. 							   		**/
	FIN (wimax_support_service_flow_to_new_bs_adjust (svc_flow_ptr, bs_params_ptr)); 
	
	switch (service_flow_ptr->direction)
		{
		/* Transport connection DL. */
		case WimaxC_Direction_DL:
			{
			service_flow_ptr->src_mac_objid = bs_params_ptr->bs_mac_objid; 
			service_flow_ptr->src_node_name_ptr = bs_params_ptr->bs_name_str; 
			
			break; 
			}
		/* Transport connection UL. */	
		case WimaxC_Direction_UL:
			{
			service_flow_ptr->dest_mac_objid = bs_params_ptr->bs_mac_objid; 
			service_flow_ptr->dest_node_name_ptr = bs_params_ptr->bs_name_str; 
			
			/* Protect the broadcast connection from getting its 	*/
			/* destination re-assigned to a non-broadcast address. 	*/
			/* The broadcast connection is a transport connection   */
			/* (i.e. meant for data, as opposed to MAC control).    */
			if (MAC_BROADCAST_ADDR!= service_flow_ptr->dest_mac_addr)
				service_flow_ptr->dest_mac_addr  = bs_params_ptr->bs_mac_address;
			
			break; 
			}
		/* Control connections (these are bi-directional). */	
		case WimaxC_Direction_Both:
			{
			/* The Initial Ranging control connection is modeled by */
			/* uni-directional service flows inserted directed in   */
			/* the data plane for CID 0 (as opposed to transport    */
			/* flows that are collected in hashes from where the    */
			/* DSAs are originated). Therefore the Initial Ranging  */
			/* connection in the UL is taken care by the previous   */
			/* branch for uni-directional UL connections. 			*/
			
			/* The only control connection that is bi-directional   */
			/* is currently the Basic CID connection. The Basic     */
			/* CID connection should be removed completely when the */
			/* SS becomes de-attached from the serving BS. 			*/
			/* Therefore, the Basic CID is created from scratch     */
			/* during each initial ranging, so there is no need to  */
			/* re-orient the old one to the new BS. 				*/
			
			break; 
			}
			
		default: break; 
		}
	
	FOUT; 
	}

WimaxT_Polling_Service_Queue* 	
wimax_bs_control_sched_poll_serv_q_access_by_index (WimaxT_Bs_Scheduler_Handle* sched_ptr, int q_index)	
	{
	/** This function allows direct access to a queue by specifing 	**/
	/** the queue index. The access is performed using the List	of	**/
	/** queues.														**/
	WimaxT_Polling_Service_Queue*	ps_q_ptr;
	FIN (wimax_bs_control_sched_poll_serv_q_access_by_index());
	
	/* Obtain the PS BW request queue for the specified queue index.*/
	ps_q_ptr = (WimaxT_Polling_Service_Queue *) op_prg_list_access 
		(sched_ptr->ps_bw_requests_queue_hdl.polling_service_q_lptr, q_index);	
	
	FRET (ps_q_ptr);
	}

WimaxT_Best_Effort_Queue* 	
wimax_bs_control_sched_be_serv_q_access_by_index (WimaxT_Bs_Scheduler_Handle* sched_ptr, int q_index)	
	{
	/** This function allows direct access to a queue by specifing 	**/
	/** the queue index. The access is performed using the List	of	**/
	/** queues.														**/
	WimaxT_Best_Effort_Queue*	be_q_ptr;
	FIN (wimax_bs_control_sched_be_serv_q_access_by_index());
	
	/* Obtain the BE BW request queue for the specified queue index.*/
	be_q_ptr = (WimaxT_Best_Effort_Queue *) op_prg_list_access 
		(sched_ptr->be_bw_requests_queue_hdl.be_service_q_lptr, q_index);	
	
	FRET (be_q_ptr);
	}


void
wimax_bs_control_sched_polling_service_q_destroy (WimaxT_Polling_Service_Queue** new_ps_q_pptr)
	{
	/** Deallocate the memory used by the received polling	**/
	/** queue.												**/
	FIN (wimax_bs_control_sched_polling_service_q_destroy ());

	/* Destroy the buffer stored in the queue structure.	*/
	oms_buffer_destroy ((*new_ps_q_pptr)->buffer);
	
	/* Destroy the queue structure itself.					*/
	op_prg_mem_free (*new_ps_q_pptr);
	
	FOUT; 
	}

void
wimax_bs_control_sched_be_service_q_destroy (WimaxT_Best_Effort_Queue** new_be_q_pptr)
	{
	/** Deallocate the memory used by the received BE		**/
	/** queue.												**/
	FIN (wimax_bs_control_sched__be_service_q_destroy ());

	/* Destroy the buffer stored in the queue structure.	*/
	oms_buffer_destroy ((*new_be_q_pptr)->buffer);
	
	/* Destroy the queue structure itself.					*/
	op_prg_mem_free (*new_be_q_pptr);
	
	FOUT; 
	}

static void
wimax_support_bs_control_sched_ps_q_destroy (WimaxT_Bs_Scheduler_Handle* sched_hdlptr, int conn_id)
	{
	WimaxT_Polling_Service_Queue*	q_ptr;
	WimaxT_Polling_Service_Queue*	tmp_q_ptr;
	int								queues_count;
	int								i;
	
	FIN(wimax_support_bs_control_sched_q_destroy());
	
	/* Try to remove the PS queue.										*/
	q_ptr = wimax_support_bs_control_sched_poll_serv_q_remove_by_conn_id (sched_hdlptr, conn_id);
	
	if (q_ptr == OPC_NIL)
		FOUT;
	
	/* ODB trace.														*/
	if (op_prg_odb_ltrace_active ("wimax_sched") || op_prg_odb_ltrace_active ("wimax_ho"))
		{
		printf ("BS ctrl sched: Removing  PS_Q-> CID[%d], MinBW[%d], Weight[%d], Deficit[%d]\n", 
			q_ptr->conn_id, q_ptr->min_reserved_traffic_rate, q_ptr->weight, 
			q_ptr->deficit_counter);
		}

	/* Adjust the scheduler minimum reserved rate after the queue is 	*/
	/* removed.															*/	
	sched_hdlptr->ps_bw_requests_queue_hdl.total_min_reserved_traffic_rate -= q_ptr->min_reserved_traffic_rate;
	
	/* Get the count of remaining queues.								*/
	queues_count = (int) op_prg_list_size (sched_hdlptr->ps_bw_requests_queue_hdl.polling_service_q_lptr);

	/* All queues contains its position within the list, update 	*/
	/* the position for all queues that were after the queue just 	*/
	/* removed.														*/
	for (i = q_ptr->q_idx; i < queues_count; i++)
		{
		/* Get the next queue.										*/
		tmp_q_ptr = wimax_bs_control_sched_poll_serv_q_access_by_index (sched_hdlptr, i);
		
		/* Reassign it index.										*/
		tmp_q_ptr->q_idx = i;
		}
	
	/* Destroy the removed queue structure.							*/
	wimax_bs_control_sched_polling_service_q_destroy (&q_ptr);
	
	
	FOUT;
	}

static void
wimax_support_bs_control_sched_be_q_destroy (WimaxT_Bs_Scheduler_Handle* sched_hdlptr, int conn_id)
	{
	WimaxT_Best_Effort_Queue*		q_ptr;
	WimaxT_Best_Effort_Queue*		tmp_q_ptr;
	int								queues_count;
	int								i;
	
	FIN(wimax_support_bs_control_sched_be_q_destroy());
	
	/* Try to remove the BE queue.										*/
	q_ptr = wimax_support_bs_control_sched_be_serv_q_remove_by_conn_id (sched_hdlptr, conn_id);
	
	if (q_ptr == OPC_NIL)
		FOUT;
	
	/* ODB trace.														*/
	if (op_prg_odb_ltrace_active ("wimax_sched") || op_prg_odb_ltrace_active ("wimax_ho"))
		{
		printf ("BS ctrl sched: Removing  BE_Q-> CID[%d]\n", q_ptr->conn_id);
		}

	/* Get the count of remaining queues.								*/
	queues_count = (int) op_prg_list_size (sched_hdlptr->be_bw_requests_queue_hdl.be_service_q_lptr);

	/* All queues contains its position within the list, update 	*/
	/* the position for all queues that were after the queue just 	*/
	/* removed.														*/
	for (i = q_ptr->q_idx; i < queues_count; i++)
		{
		/* Get the next queue.										*/
		tmp_q_ptr = wimax_bs_control_sched_be_serv_q_access_by_index (sched_hdlptr, i);
		
		/* Reassign it index.										*/
		tmp_q_ptr->q_idx = i;
		}
	
	/* Destroy the removed queue structure.							*/
	wimax_bs_control_sched_be_service_q_destroy (&q_ptr);
	
	
	FOUT;
	}

	
static WimaxT_Polling_Service_Queue* 
wimax_support_bs_control_sched_poll_serv_q_remove_by_conn_id (WimaxT_Bs_Scheduler_Handle* sched_hdlptr, int	conn_id)
	{
	/** This function allows direct access to a queue by specifing 	**/
	/** the connection ID. The access is performed via hash table.	**/
	WimaxT_Polling_Service_Queue*	ps_q_ptr;
	int 							list_size;
	int								index_deleted;
	
	FIN (wimax_support_bs_control_sched_poll_serv_q_remove_by_conn_id());
	
	/* Given the connection ID find the correspondin queue in the 	*/
	/* hash table.													*/
	ps_q_ptr = (WimaxT_Polling_Service_Queue *) prg_bin_hash_table_item_get 
		(sched_hdlptr->ps_bw_requests_queue_hdl.polling_service_q_hashtbl_ptr, 
			(int *)(&conn_id));		
	
	/* Get the index deleted to correct the current_q_idx in the	*/
	/* polling service bw request queue handle.						*/						
	index_deleted = ps_q_ptr->q_idx;
	
	/* Obtain the PS BW request queue for the specified queue index.*/
	ps_q_ptr = (WimaxT_Polling_Service_Queue *) op_prg_list_remove 
		(sched_hdlptr->ps_bw_requests_queue_hdl.polling_service_q_lptr, ps_q_ptr->q_idx);
	
		
	list_size = op_prg_list_size(sched_hdlptr->ps_bw_requests_queue_hdl.polling_service_q_lptr);
	
	
	/* Re-evaluvate the current_q_idx in the polling service 		*/
	/* bandwidth request queue handle (used by the mdrr algorithm).	*/
	if(sched_hdlptr->ps_bw_requests_queue_hdl.current_q_idx > index_deleted)
			(sched_hdlptr->ps_bw_requests_queue_hdl.current_q_idx)-- ;
	else
		{
		if(sched_hdlptr->ps_bw_requests_queue_hdl.current_q_idx > list_size - 1)
			sched_hdlptr->ps_bw_requests_queue_hdl.current_q_idx =  WIMAXC_Q_INDEX_FIRST;
		}

	FRET (ps_q_ptr)
	}

static WimaxT_Best_Effort_Queue* 
wimax_support_bs_control_sched_be_serv_q_remove_by_conn_id (WimaxT_Bs_Scheduler_Handle* sched_hdlptr, int	conn_id)
	{
	/** This function allows direct access to a queue by specifing 	**/
	/** the connection ID. The access is performed via hash table.	**/
	WimaxT_Best_Effort_Queue*	be_q_ptr;
	int							list_size;
	int							index_deleted;
	
	FIN (wimax_support_bs_control_sched_be_serv_q_remove_by_conn_id());
	
	/* Given the connection ID find the correspondin queue in the 	*/
	/* hash table.													*/
	be_q_ptr = (WimaxT_Best_Effort_Queue *) prg_bin_hash_table_item_get 
		(sched_hdlptr->be_bw_requests_queue_hdl.be_service_q_hashtbl_ptr, 
			(int *)(&conn_id));		

	/* Get the index deleted to correct the current_q_idx in the	*/
	/* polling service bw request queue handle.						*/						
	index_deleted = be_q_ptr->q_idx;	
	
	/* Obtain the PS BW request queue for the specified queue index.*/
	be_q_ptr = (WimaxT_Best_Effort_Queue *) op_prg_list_remove 
		(sched_hdlptr->be_bw_requests_queue_hdl.be_service_q_lptr, be_q_ptr->q_idx);
	
	list_size = op_prg_list_size(sched_hdlptr->be_bw_requests_queue_hdl.be_service_q_lptr);
	
	/* Re-evaluvate the current_q_idx in the best effort 	 		*/
	/* bandwidth request queue handle (used by the rr algorithm).	*/
	if(sched_hdlptr->be_bw_requests_queue_hdl.current_q_idx > index_deleted)
			(sched_hdlptr->be_bw_requests_queue_hdl.current_q_idx)-- ;
	else
		{
		if(sched_hdlptr->be_bw_requests_queue_hdl.current_q_idx > list_size - 1)
			sched_hdlptr->be_bw_requests_queue_hdl.current_q_idx =  WIMAXC_Q_INDEX_FIRST;
		}
	
	FRET (be_q_ptr)
	}

static void
wimax_support_bs_control_sched_bwr_remove_from_staging_buffer (WimaxT_Bs_Scheduler_Handle* sched_ptr, int basic_conn_id)
	{
	WimaxT_Request_Element* 		bw_req_ptr  = OPC_NIL;
	int								buffer_index =  0;
	int								buffer_size;
	
	/** This function removes all BW requests from the staging			**/
	/** buffer that corresponds to the indicated BASIC connection ID.	**/
	FIN (wimax_support_bs_control_sched_bwr_remove_from_staging_buffer());

	/* Obtain the size of the staging buffer.							*/
	buffer_size =  op_prg_list_size(sched_ptr->staging_buffer_ptr->bw_req_elem_lptr);
	
	if (op_prg_odb_ltrace_active ("wimax_flush"))
		{
		char msg1[256];
		
		sprintf (msg1, "-------  Staging  Buffer size %d", buffer_size); 
				
		op_prg_odb_print_minor (msg1, OPC_NIL);
		}
	
	/* Loop through all BW requests in the staging buffer and destroy	*/
	/* those that match the connection ID.								*/
	for (buffer_index = 0; buffer_index < buffer_size ; buffer_index++)
		{
		/* Access the next BW request in the staging buffer.	*/
		bw_req_ptr = (WimaxT_Request_Element*) op_prg_list_access (sched_ptr->staging_buffer_ptr->bw_req_elem_lptr, buffer_index); 
		
		/* Check if matches the connection ID indicated by the	*/
		/* caller.												*/
		if (bw_req_ptr->basic_conn_id == basic_conn_id)
			{	
			/* Remove the next BW request from the buffer.		*/
			bw_req_ptr = (WimaxT_Request_Element *) op_prg_list_remove (sched_ptr->staging_buffer_ptr->bw_req_elem_lptr, buffer_index);

			if (op_prg_odb_ltrace_active ("wimax_flush"))
				{
				char msg1[256];
				
				sprintf (msg1, "[%d] Staging Buffer Request Element(%p) (%d bits, %d symbols, cid %d, bcid %d)", 
					buffer_index, bw_req_ptr, bw_req_ptr->bwr_size_bits, bw_req_ptr->bwr_size_symbols, bw_req_ptr->conn_id, bw_req_ptr->basic_conn_id); 
				
				op_prg_odb_print_minor (msg1, OPC_NIL);
				}
				
			/* Adjust the staging buffer values.				*/
			sched_ptr->staging_buffer_ptr->num_request_elems--; 
			sched_ptr->staging_buffer_ptr->total_symbols -= bw_req_ptr->bwr_size_symbols; 

			/* Destroy the BW request.							*/
			wimax_support_request_element_destroy (&bw_req_ptr);
			
			/* Update the loop index and the queue size.		*/		
			buffer_size--;
			buffer_index--;
			}
		else
			{
			if (op_prg_odb_ltrace_active ("wimax_flush"))
				{
				char msg1[256];
				
				sprintf (msg1, "KEEP [%d] Staging Buffer Request Element(%p) (%d bits, %d symbols, cid %d, bcid %d)", 
					buffer_index, bw_req_ptr, bw_req_ptr->bwr_size_bits, bw_req_ptr->bwr_size_symbols, bw_req_ptr->conn_id, bw_req_ptr->basic_conn_id); 
				
				op_prg_odb_print_minor (msg1, OPC_NIL);
				}
			}
		}
	
	/* Obtain the size of the UGS staging buffer.									*/
	buffer_size =  op_prg_list_size(sched_ptr->staging_buffer_ptr->ugs_bw_req_elem_lptr);
	
	if (op_prg_odb_ltrace_active ("wimax_flush"))
		{
		char msg1[256];
		
		sprintf (msg1, "-------  UGS Staging  Buffer size %d", buffer_size); 
				
		op_prg_odb_print_minor (msg1, OPC_NIL);
		}
	
	/* Loop through all BW requests in the staging buffer and destroy	*/
	/* those that match the connection ID.								*/
	for (buffer_index = 0; buffer_index < buffer_size ; buffer_index++)
		{
		/* Access the next BW request in the staging buffer.	*/
		bw_req_ptr = (WimaxT_Request_Element*) op_prg_list_access (sched_ptr->staging_buffer_ptr->ugs_bw_req_elem_lptr, buffer_index); 
		
		/* Check if matches the connection ID indicated by the	*/
		/* caller.												*/
		if (bw_req_ptr->basic_conn_id == basic_conn_id)
			{	
			/* Remove the next BW request from the buffer.		*/
			bw_req_ptr = (WimaxT_Request_Element *) op_prg_list_remove (sched_ptr->staging_buffer_ptr->ugs_bw_req_elem_lptr, buffer_index);

			if (op_prg_odb_ltrace_active ("wimax_flush"))
				{
				char msg1[256];
				
				sprintf (msg1, "[%d] UGS Staging Request Element(%p) (%d bits, %d symbols, cid %d, bcid %d)", 
					buffer_index, bw_req_ptr, bw_req_ptr->bwr_size_bits, bw_req_ptr->bwr_size_symbols, bw_req_ptr->conn_id, bw_req_ptr->basic_conn_id); 
				
				op_prg_odb_print_minor (msg1, OPC_NIL);
				}
				
			/* Destroy the BW request.							*/
			wimax_support_request_element_destroy (&bw_req_ptr);
			
			/* Update the loop index and the queue size.		*/		
			buffer_size--;
			buffer_index--;
			}
		else
			{
			if (op_prg_odb_ltrace_active ("wimax_flush"))
				{
				char msg1[256];
				
				sprintf (msg1, "KEEP [%d] UGS Staging Buffer Request Element(%p) (%d bits, %d symbols, cid %d, bcid %d)", 
					buffer_index, bw_req_ptr, bw_req_ptr->bwr_size_bits, bw_req_ptr->bwr_size_symbols, bw_req_ptr->conn_id, bw_req_ptr->basic_conn_id); 
				
				op_prg_odb_print_minor (msg1, OPC_NIL);
				}
			}
		}	

	FOUT;
	}

void
wimax_support_bs_control_basic_cid_list_add (WimaxT_CID bcid, List* basic_cid_avail_lptr)
	{
	int						num_ranges; 
	int						i; 
	WimaxT_CID_Range*   	range_ptr 		= OPC_NIL; 
	WimaxT_CID_Range*   	range2_ptr 		= OPC_NIL; 
	
	/* Add a Basic cid to the available list. This happens when */
	/* the Basic CID is released from use. 						*/
	FIN (wimax_bs_control_basic_cid_list_add (bcid)); 
	
	num_ranges = op_prg_list_size (basic_cid_avail_lptr); 
	if (0 == num_ranges)
		{
		/* All the CIDs are used. The new CID creates one and only range. */
		range_ptr = (WimaxT_CID_Range*) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_CID_Range)); 
		range_ptr->min = bcid; 
		range_ptr->max = bcid; 
		op_prg_list_insert (basic_cid_avail_lptr, range_ptr, OPC_LISTPOS_HEAD); 
		
		FOUT; 
		}
	
	i = 0; 
	range_ptr  = (WimaxT_CID_Range*) op_prg_list_access (basic_cid_avail_lptr, i); 
	
	/* Check the case of bcid consecutive with min of first range. */
	if (bcid == (range_ptr->min - 1))
		{
		range_ptr->min = bcid; 
		
		FOUT; 
		}
	
	/* Search linearly. As an improvement, this can be converted to binary search. */
	while ((i < (num_ranges - 1)) && (range_ptr->min < bcid))
		{
		i++; 
		range_ptr = (WimaxT_CID_Range*) op_prg_list_access (basic_cid_avail_lptr, i); 
		}

	
	if (i == num_ranges)
		{
		/* Looped to the end. Check first if the bcid can be attached to last range. */
		if (range_ptr->max == bcid - 1)
			{
			/* Tag the current CID onto last range. */
			range_ptr->max = bcid; 
			}
		else
			{
			/* Create a new range at the end. */
			range_ptr = (WimaxT_CID_Range*) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_CID_Range)); 
			range_ptr->min = bcid; 
			range_ptr->max = bcid; 
			op_prg_list_insert (basic_cid_avail_lptr, range_ptr, OPC_LISTPOS_TAIL); 
			}
		}
	else
		{
		/* Loop stops in the middle of list. */
		/* Check first is the bcid is not consecutive to the min of last range. */
		if (range_ptr->min == bcid + 1)
			{
			/* Tag the current CID onto last range. */
			range_ptr->min = bcid; 
			}
		/* Check if the bcid is not contiguous to the max of range before last. */
		else 
			{
			range2_ptr = (WimaxT_CID_Range*) op_prg_list_access (basic_cid_avail_lptr, i - 1); 
			if (range2_ptr->max == bcid - 1)
				{
				range2_ptr->max = bcid; 
				}
			else
				{
				/* bcid is in between two ranges, contiguous with neither. */
				/* Create a new range. */
				range_ptr = (WimaxT_CID_Range*) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_CID_Range)); 
				range_ptr->min = bcid; 
				range_ptr->max = bcid; 
				op_prg_list_insert (basic_cid_avail_lptr, range_ptr, i); 
				}
			}
		}
	
	FOUT; 
	}

void
wimax_support_access_service_net_ip_addr_str_process (char* asn_ip_addr_str, WimaxT_BS_Params* bs_params_ptr)
	{
	InetT_Address			asn_ip_addr;

	/** This function processes the specified default route for		**/
	/** a host node.												**/
	FIN (wimax_support_access_service_net_ip_addr_str_process ());

	/* Check if the default route is set to Auto Assigned.		*/
	if (strcmp (asn_ip_addr_str, "Disabled") == 0)
		{
		/*	No value has been specified to the "default gateway"	*/
		/*	model attribute. This means that an IP datagram may be	*/
		/*	dropped if a possible next hop cannot be determined		*/
		/*	using the routing tables. Store the fact that a default	*/
		/*	gateway information is not available.					*/
		asn_ip_addr = INETC_ADDRESS_INVALID;
		}
	else if (inet_address_string_test (asn_ip_addr_str, InetC_Addr_Family_Unknown))
		{
		/*	Create the IP address of the default gateway from the	*/
		/*	string equivalent of the address.						*/
		asn_ip_addr = inet_address_create (asn_ip_addr_str, InetC_Addr_Family_Unknown);

		if (!inet_address_valid (asn_ip_addr))
			{
			/* If the specified string does not represent a valid	*/
			/* IP address, write a log message						*/
			op_sim_end ("Error reading ASN-GE IP address", "","", "");
			}
		}
	else
		{
		/* The string specified is not a valid IP address.			*/
		/* Write a log message.										*/
		op_sim_end ("Error reading ASN-GW IP address", "","", "");

		/* Set the default route to invalid.						*/
		asn_ip_addr = INETC_ADDRESS_INVALID;
		}
	
	bs_params_ptr->asn_inet_address = asn_ip_addr;
	

	if (op_prg_odb_ltrace_active ("wimax_init"))
		{
		char msg [512];
		char asn_ip_addr_str [INETC_ADDR_STR_LEN];
		
		inet_address_print(asn_ip_addr_str, bs_params_ptr->asn_inet_address);			
			
		sprintf (msg, "ASN-GW IP ADDE [%s]", asn_ip_addr_str);
		
		op_prg_odb_print_major (msg, OPC_NIL);
		}
	
	FOUT;
	}

	
int
wimax_support_burst_profile_order (const void * a_ptr, const void * b_ptr)
	{
	WimaxT_Burst_Profile_Info * burst_profile_a_ptr = 
							(WimaxT_Burst_Profile_Info *) a_ptr;
	WimaxT_Burst_Profile_Info * burst_profile_b_ptr = 
							(WimaxT_Burst_Profile_Info *) b_ptr;
	
	/* Items will be inserted in the increasing order */
	/* of mandatory exit threshold                    */
	/* Implicit that it would also be the increasing  */
	/* order of minimum entry threshold               */
	FIN (wimax_support_burst_profile_order);

	if (burst_profile_a_ptr->man_exit_threshold < burst_profile_b_ptr->man_exit_threshold)
		{
		FRET (1);
		}
	else if (burst_profile_a_ptr->man_exit_threshold > burst_profile_b_ptr->man_exit_threshold)
		{
		FRET (-1);
		}
	
	FRET (0);
	}

void
wimax_support_extra_info_cleanup (List* components_lptr, WimaxT_IE_Dim_Type ie_type)
	{
	int							num_components	 		= 0; 
	WimaxT_IE*  				comp_ptr 				= OPC_NIL; 

	WimaxT_IE_Dim_Type1*		dim1_ptr				= OPC_NIL; 
	WimaxT_IE_Dim_Type3*		dim3_ptr				= OPC_NIL;
	WimaxT_IE_Dim_Type4*		dim4_ptr				= OPC_NIL;
	WimaxT_Harq_IE_Info*		harq_info_ptr 			= OPC_NIL;
	
	/* This function cleans up the extra information.  */
	/* It is used as part of a cleanup function for    */
	/* the Information Element structure, which in     */
	/* turn is used as a cleanup for the Map structure.*/
	FIN (wimax_support_extra_info_cleanup (components_lptr)); 
	
	/* Due to code similarity, this function is used in OFDMA */
	/* UL as well as SC (both UL and DL). The only difference */
	/* between the two approaches is the type of dimension    */
	/* coordinates involved in the definition of the IE. 	  */
		
	num_components = op_prg_list_size (components_lptr); 
	
	while (num_components >0)
		{
		comp_ptr = (WimaxT_IE*)	op_prg_list_remove (components_lptr, OPC_LISTPOS_HEAD); 
		
		if (WimaxC_IE_Type1 == ie_type)
			{
			dim1_ptr  = (WimaxT_IE_Dim_Type1*) comp_ptr->dimensions_ptr; 
			op_prg_mem_free (dim1_ptr); 
			}
		else if (WimaxC_IE_Type3 == ie_type)
			{
			dim3_ptr = (WimaxT_IE_Dim_Type3*) comp_ptr->dimensions_ptr; 
			op_prg_mem_free (dim3_ptr);

			/* HARQ consideration: A dimension 3 GPC IE may be carrying HARQ info with it. Clean it up.	*/
			if (comp_ptr->harq_info_ptr != OPC_NIL)
				{
				harq_info_ptr = (WimaxT_Harq_IE_Info*) comp_ptr->harq_info_ptr;
				op_prg_mem_free (comp_ptr->harq_info_ptr);
				}
			}
		else
			{
			dim4_ptr = (WimaxT_IE_Dim_Type4*) comp_ptr->dimensions_ptr; 
			/* This item can have multiple fragment info that needs cleaning	*/
			op_prg_mem_free (dim4_ptr->sim_pk_frag_info);
			op_prg_mem_free (dim4_ptr); 

			/* HARQ consideration: A dimension 4 GPC IE may be carrying HARQ info with it. Clean it up.	*/
			if (comp_ptr->harq_info_ptr != OPC_NIL)
				{
				harq_info_ptr = (WimaxT_Harq_IE_Info*) comp_ptr->harq_info_ptr;
				op_prg_mem_free (comp_ptr->harq_info_ptr);
				}
			}
		
		/* Before freeing this IE, check if this is a poll. If the poll */
		/* was not delivered, then it might have a hanging req_elem_ptr */
		/* that must not leak. If it is de-allocated the req_elem_ptr   */
		/* reset to NIL. This is the second line of defence. 			*/
		if ((comp_ptr->purpose == WimaxC_Poll) && (comp_ptr->req_elem_ptr != OPC_NIL))
			{
			wimax_support_request_element_destroy (&(comp_ptr->req_elem_ptr)); 
			comp_ptr->req_elem_ptr = OPC_NIL; 
			}
		
		op_prg_mem_free (comp_ptr); 
		
		num_components--; 
		}
	
	op_prg_list_free (components_lptr); 
	op_prg_mem_free (components_lptr); 
	
	FOUT; 
	}

void
wimax_support_ie_cleanup (WimaxT_IE* ie_ptr)
	{
	WimaxT_IE_Dim_Type1*			dim1_ptr = OPC_NIL;
	WimaxT_IE_Dim_Type2*			dim2_ptr = OPC_NIL;
	WimaxT_IE_Dim_Type3*			dim3_ptr = OPC_NIL;
	WimaxT_IE*						next_ie_ptr;
	
	/* Clean up this IE */
	FIN (wimax_support_ie_cleanup (ie_ptr)); 

	/* Treat cleanup of contention IE separately */
	if ((ie_ptr->purpose == WimaxC_Contention_Ini_HO_Rng) || (ie_ptr->purpose == WimaxC_Contention_Per_Rng_Bwr)
		|| (ie_ptr->purpose == WimaxC_Fast_Feedback))
		{
		
		/* Do not deallocate in depth the dimensions_ptr, because */
		/* that is shared with the original IEs kept in the 	  */
		/* perennial list throughout the entire duration of the   */
		/* simulation. 											  */
		}
	else if (ie_ptr->purpose >= WimaxC_CDMA_Alloc)
		{
		/* De-allocate the request element that led to the placement */
		/* in the MAP of this IE. The request element is allocated   */
		/* on the fly and cannot be de-allocated on any single SS,   */
		/* since the CDMA Alloc IE is addressed to all SS. 			 */
		/* Assume that the WimaxC_CDMA_Alloc is the last defined     */
		/* WimaxT_Request_Purpose and so check for purpose greater   */
        /* than that enum value                                      */
		if (ie_ptr->req_elem_ptr != OPC_NIL)
			{
			wimax_support_request_element_destroy (&(ie_ptr->req_elem_ptr));
			ie_ptr->req_elem_ptr = OPC_NIL; 
			}
		if (ie_ptr->extra_info_ptr)
			{
			wimax_support_extra_info_cleanup ((List*) ie_ptr->extra_info_ptr, ie_ptr->dimension_type);
			}
		if (WimaxC_IE_Type3 == ie_ptr->dimension_type)
			{
			dim3_ptr = (WimaxT_IE_Dim_Type3*) ie_ptr->dimensions_ptr; 
			if (dim3_ptr)
				op_prg_mem_free (dim3_ptr); 
			}
		}
	else
		{
		if (WimaxC_IE_Type1 == ie_ptr->dimension_type)
			{
			dim1_ptr = (WimaxT_IE_Dim_Type1*) ie_ptr->dimensions_ptr; 
			if (dim1_ptr)
				op_prg_mem_free (dim1_ptr); 
			}
		else if (WimaxC_IE_Type2 == ie_ptr->dimension_type)
			{
			dim2_ptr = (WimaxT_IE_Dim_Type2*) ie_ptr->dimensions_ptr; 
			if (dim2_ptr)
				op_prg_mem_free (dim2_ptr); 
			}
		else if (WimaxC_IE_Type3 == ie_ptr->dimension_type)
			{
			dim3_ptr = (WimaxT_IE_Dim_Type3*) ie_ptr->dimensions_ptr; 
			if (dim3_ptr)
				op_prg_mem_free (dim3_ptr); 
			}
	
		/* Check if there is any extra info to deallocate */
		if (OPC_NIL != ie_ptr->extra_info_ptr)
			{
			if ((WimaxC_IE_Type3 == ie_ptr->dimension_type) || (WimaxC_IE_Type1 == ie_ptr->dimension_type))
				{
				/* The extra_info carried by Contention IEs cannot be deallocated, 		*/
				/* because it points to a state variable. Deallocate every one else.	*/
				wimax_support_extra_info_cleanup ((List*) ie_ptr->extra_info_ptr, ie_ptr->dimension_type);			
				}
			else
				{
				/* We may have a chain of type 2 IEs, which result from "amalgamation in waves"		*/
				/* Systematically deallocate this chain. 											*/
				/* We know that at present, at most 3 elements exist.								*/

				if (ie_ptr->extra_info_ptr != PRGC_NIL)
					{
					next_ie_ptr = (WimaxT_IE*) ie_ptr->extra_info_ptr;
					
					/* Now destroy the second hanging element 										*/
					wimax_support_ie_cleanup (next_ie_ptr);
					}
				}
			}
		
		/* for type 2 IEs, extra info is embedded in request element	*/
		if ((OPC_NIL != ie_ptr->req_elem_ptr) && (OPC_NIL != ie_ptr->req_elem_ptr->extra_info_ptr))
			{
			if (WimaxC_IE_Type2 == ie_ptr->dimension_type)
				{
				wimax_support_extra_info_cleanup ((List*) ie_ptr->req_elem_ptr->extra_info_ptr, WimaxC_IE_Type4);
				}
			else
				{
				printf ("\nNothing but OFDMA DL can have extra info in the request element");
				}
			}
		}	
	
	/* Note: no need to clean up the reference to */
	/* the request element inside this IE - that  */
	/* one is cleaned up when the IE is given to  */
	/* the MAC data plane. 						  */
	op_prg_mem_free (ie_ptr); 
	
	FOUT; 
	}

void
wimax_support_flow_information_bits_stat_update (WimaxT_Service_Flow * svc_flow_ptr, Boolean is_disconnected)
	{
	double bits_per_symbol = 0;
	FIN (wimax_support_flow_information_bits_stat_update);
	
	if (svc_flow_ptr == OPC_NIL)
		FOUT;
	
	if (is_disconnected)
		{
		bits_per_symbol = 0.0;
		}
	else
		{
		if (((*(svc_flow_ptr->mod_info_pptr)) == OPC_NIL) || ((*(svc_flow_ptr->coding_info_pptr)) == OPC_NIL))
			FOUT;
	
		bits_per_symbol = (*(svc_flow_ptr->mod_info_pptr))->bits_per_symbol * (*(svc_flow_ptr->coding_info_pptr))->coding_rate;
		}
	
	Oms_Dim_Stat_Write (svc_flow_ptr->tx_stat_handle_array [WimaxC_Information_Bits_Per_Symbol], bits_per_symbol);
		
	FOUT;
	}


void
wimax_support_flows_information_bits_stat_update (WimaxT_Associated_SS_Info * ss_info_ptr, WimaxT_Region region, Boolean is_disconnected)
	{
	List * svc_flow_lptr = OPC_NIL;
	int index = 0;
	int num_flows = 0;
	WimaxT_Service_Flow * svc_flow_ptr = OPC_NIL;
	FIN (wimax_support_flows_information_bits_stat_update);
	
	if (ss_info_ptr == OPC_NIL)
		FOUT;
	
	if (region == WimaxC_Region_DL)
		{
		svc_flow_lptr = ss_info_ptr->dl_svc_flow_lptr;
		}
	else if (region == WimaxC_Region_UL)
		{
		svc_flow_lptr = ss_info_ptr->ul_svc_flow_lptr;
		}
	
	if (svc_flow_lptr == OPC_NIL)
		FOUT;
	
	num_flows = op_prg_list_size (svc_flow_lptr);
	
	for (index = 0; index < num_flows; index++)
		{
		svc_flow_ptr = (WimaxT_Service_Flow *) op_prg_list_access (svc_flow_lptr, index);
		wimax_support_flow_information_bits_stat_update (svc_flow_ptr, is_disconnected);
		}
		
	FOUT;
	}

WimaxT_Bw_Req_Queue_Elem *
wimax_support_bw_req_queue_elem_create (WimaxT_CID cid, double bw_req_size, int bwr_backoff_start, 
	int bwr_backoff_end, int contention_based_res_timeout)
	{
	WimaxT_Bw_Req_Queue_Elem * bw_req_queue_elem_ptr = OPC_NIL;
	
	FIN (wimax_support_bw_req_queue_elem_create ()); 
	
	bw_req_queue_elem_ptr = (WimaxT_Bw_Req_Queue_Elem *) op_prg_mem_alloc (sizeof (WimaxT_Bw_Req_Queue_Elem));
	
	bw_req_queue_elem_ptr->bw_req_size = bw_req_size;
	bw_req_queue_elem_ptr->cid = cid;
	bw_req_queue_elem_ptr->backoff_window = bwr_backoff_start + (int) (op_dist_uniform (bwr_backoff_end - bwr_backoff_start + 1));
	bw_req_queue_elem_ptr->tx_opp_wait = (int) (op_dist_uniform (bw_req_queue_elem_ptr->backoff_window + 1));
	bw_req_queue_elem_ptr->ul_map_wait = contention_based_res_timeout;
	bw_req_queue_elem_ptr->num_retries = 0;

	bw_req_queue_elem_ptr->cdma_attrs_ptr = (WimaxT_Ranging_Code_Attributes *) op_prg_mem_alloc (sizeof (WimaxT_Ranging_Code_Attributes));
	bw_req_queue_elem_ptr->cdma_attrs_ptr->symbol_index = WIMAXC_INVALID_VALUE;
	bw_req_queue_elem_ptr->cdma_attrs_ptr->subch_index = WIMAXC_INVALID_VALUE;
	bw_req_queue_elem_ptr->cdma_attrs_ptr->cdma_code = WIMAXC_CDMA_CODE_INVALID;
	bw_req_queue_elem_ptr->cdma_attrs_ptr->cdma_frame_number = 0;
	
	FRET (bw_req_queue_elem_ptr);
	}

void 
wimax_support_bw_req_queue_elem_destroy_void (void * void_ptr)
	{
	WimaxT_Bw_Req_Queue_Elem * bw_req_queue_elem_ptr = (WimaxT_Bw_Req_Queue_Elem *) void_ptr;
	FIN (wimax_support_bw_req_queue_elem_destroy_void);
	
	wimax_support_bw_req_queue_elem_destroy (bw_req_queue_elem_ptr);
	
	FOUT;
	}

void 
wimax_support_bw_req_queue_elem_destroy (WimaxT_Bw_Req_Queue_Elem * bw_req_queue_elem_ptr)
	{
	FIN (wimax_support_bw_req_queue_elem_destroy ()); 
	
	if (bw_req_queue_elem_ptr == OPC_NIL)
		FOUT;

	if (bw_req_queue_elem_ptr->cdma_attrs_ptr)
		op_prg_mem_free (bw_req_queue_elem_ptr->cdma_attrs_ptr);
	
	op_prg_mem_free (bw_req_queue_elem_ptr);
	
	FOUT;
	}

Boolean
wimax_support_cdma_bwr_ready_for_tx (WimaxT_Bw_Req_Queue_Elem * bw_req_queue_elem_ptr)
	{
	FIN (wimax_support_cdma_bwr_ready_for_tx);
	
	if (bw_req_queue_elem_ptr->tx_opp_wait <= 0)
		FRET (OPC_TRUE);
	
	FRET (OPC_FALSE);
	}

void
wimax_support_cdma_bwr_list_elem_destroy (List * bwr_lptr)
	{
	WimaxT_Bw_Req_Queue_Elem * bw_req_queue_elem_ptr = OPC_NIL;
	FIN (wimax_support_cdma_bwr_list_elem_destroy);
	
	if (bwr_lptr == OPC_NIL)
		FOUT;
	
	while (op_prg_list_size (bwr_lptr))
		{
		bw_req_queue_elem_ptr = (WimaxT_Bw_Req_Queue_Elem *) 
									op_prg_list_remove (bwr_lptr, OPC_LISTPOS_HEAD);
		
		wimax_support_bw_req_queue_elem_destroy (bw_req_queue_elem_ptr);
		}
	
	FOUT;
	}

void*
wimax_support_target_list_copy_proc (void* bs_list_info_ptr, size_t PRG_ARG_UNUSED (size))
	{	
	
	WimaxT_Ho_Target_Info *new_bs_list_info_ptr = (WimaxT_Ho_Target_Info*)bs_list_info_ptr;
	
	/** This is a copy procedure for a structure field in a		  **/  
	/** packet where the structure type is WimaxT_Ho_Target_Info. **/
	/** The structure consists of a list pointer and a			  **/ 
	/** counter. The copy procedure increaments the counter		  **/
	/** of an instance of this structure referenced by			  **/
	/** a pointer to this strucuture which is passed as arguement **/

	FIN_MT (wimax_support_neighbor_list_copy_proc ()); 
	
	new_bs_list_info_ptr->counter++;
	
	FRET (new_bs_list_info_ptr); 	
	}

void
wimax_support_target_list_dealloc_proc (void* bs_list_info_ptr)
	{
	WimaxT_Ho_Target_Info *bs_list_info_to_be_destroyed_ptr = (WimaxT_Ho_Target_Info*)bs_list_info_ptr;
	
	/** This is a destroy procedure for a structure field in a	  **/  
	/** packet where the structure type is WimaxT_Ho_Target_Info. **/
	/** The structure consists of a list pointer and a			  **/ 
	/** counter. The copy procedure decreaments the counter		  **/
	/** of an instance of this structure referenced by			  **/
	/** a pointer to this strucuture which is passed as arguement **/
	/** and deallocates the meomory of the instance only when the **/
	/** the counter value becomes 0								  **/
	
	FIN_MT (wimax_support_neighbor_list_dealloc_proc ());
	
	bs_list_info_to_be_destroyed_ptr->counter--;
		
	if(bs_list_info_to_be_destroyed_ptr->counter == 0)
		{
		op_prg_list_free(bs_list_info_to_be_destroyed_ptr->target_bs_list_lptr);
		op_prg_mem_free(bs_list_info_to_be_destroyed_ptr->target_bs_list_lptr);
		op_prg_mem_free(bs_list_info_to_be_destroyed_ptr);
		}	
	FOUT; 	
	}



static void
wimax_support_bw_req_queue_create (WimaxT_Shaper_Queue_Elem* sq_elem_ptr)
	{
	
	/** Creates a BW request element, including the corresponding	**/
	/** BW requirements counter.									**/
	FIN (wimax_support_bw_req_queue_create ());
	
	/* Allocate memory for the BW request module.					*/
	sq_elem_ptr->bw_req_queue_ptr = (WimaxT_Bw_Req_Queue*) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_Bw_Req_Queue)); 

	/* Initialize its values.										*/
	sq_elem_ptr->bw_req_queue_ptr->br_queue 		= op_prg_list_create (); 
	sq_elem_ptr->bw_req_queue_ptr->service_delay 	= 0;
	sq_elem_ptr->bw_req_queue_ptr->duration_slot	= 0; 

	/* Create the module use to track the BW requirements.			*/
	sq_elem_ptr->bw_requirements_ptr = (WimaxT_Bw_Req_Conn_Requirements*) op_prg_mem_alloc (sizeof (WimaxT_Bw_Req_Conn_Requirements)); 

	/* Initialize its values.										*/	
	sq_elem_ptr->bw_requirements_ptr->total_bw_required_bytes 	= 0;
	sq_elem_ptr->bw_requirements_ptr->last_bw_requested_bytes 	= 0;
	sq_elem_ptr->bw_requirements_ptr->bw_req_period_sec 		= 0;
	sq_elem_ptr->bw_requirements_ptr->last_bw_granted_bytes		= 0;
	sq_elem_ptr->bw_requirements_ptr->blocked					= OPC_FALSE;
	
	FOUT;;
	}

static WimaxT_Bw_Req_Queue*
wimax_support_bw_req_queue_get (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_CID cid)
	{
	WimaxT_Shaper_Queue_Elem*		sq_elem_ptr 		= OPC_NIL;
	
	/** This function ...			   	**/
	FIN (wimax_support_bw_req_queue_get ()); 

	/* Use the CID as a key into a hash of shaper-queue elements */
	/* in order to find the shaper-queue for the CID connection. */
	sq_elem_ptr = (WimaxT_Shaper_Queue_Elem*) wimax_sup_mux_conn_get(data_plane_config_ptr->mux_ptr, cid); 
	
	FRET (sq_elem_ptr->bw_req_queue_ptr);
	}

static WimaxT_Bw_Req_Conn_Requirements*
wimax_support_bw_req_requirements_get (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_CID cid)
	{
	WimaxT_Shaper_Queue_Elem*		sq_elem_ptr 		= OPC_NIL;
	
	/** This function ...			   	**/
	FIN (wimax_support_bw_req_requirements_get ()); 

	/* Use the CID as a key into a hash of shaper-queue elements */
	/* in order to find the shaper-queue for the CID connection. */
	sq_elem_ptr = (WimaxT_Shaper_Queue_Elem*) wimax_sup_mux_conn_get(data_plane_config_ptr->mux_ptr, cid); 
	
	FRET (sq_elem_ptr->bw_requirements_ptr);
	}

int
wimax_support_bw_req_conn_total_requirements_get (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_Shaper_Queue_Elem* sq_elem_ptr, WimaxT_CID cid)
	{
	WimaxT_Shaper_Queue_Elem*	local_sq_elem_ptr 		= OPC_NIL;
	
	/** Returns the BW requirements in bytes accumulated by the 	**/
	/** specified connection.										**/
	FIN (wimax_support_bw_req_conn_total_requirements_get ()); 
	
	/* If the connection is not given by the caller, find it.		*/
	if (sq_elem_ptr == OPC_NIL)
		{
		/* Use the CID as a key into a hash of shaper-queue elements */
		/* in order to find the shaper-queue for the CID connection. */
		sq_elem_ptr = (WimaxT_Shaper_Queue_Elem*) wimax_sup_mux_conn_get(data_plane_config_ptr->mux_ptr, cid); 
		}
	else
		local_sq_elem_ptr = sq_elem_ptr;
	
	if (sq_elem_ptr != OPC_NIL)
		{
		if (op_prg_odb_ltrace_active ("wimax_bw_req"))
			{
			char msg[256];
			
			sprintf (msg, "3) Query of BW requirements for CID[%d][%d]\n\t\t\tTotal connection requirements [%d] bytes\n\t\t\tLast incremental BW req [%d] bytes [[%.0f]] ptrptr[%p]",
				sq_elem_ptr->cid, cid, sq_elem_ptr->bw_requirements_ptr->total_bw_required_bytes, 
				sq_elem_ptr->bw_requirements_ptr->last_bw_requested_bytes,
				oms_buffer_num_units_get (sq_elem_ptr->queue_ptr->buffer), 
				sq_elem_ptr->queue_ptr->buffer);
			
			op_prg_odb_print_major (msg, OPC_NIL);
			}
		
		FRET (sq_elem_ptr->bw_requirements_ptr->total_bw_required_bytes);
		}
	
	FRET (0);
	}

int
wimax_support_bw_req_request_requirements_by_cid_get (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_Shaper_Queue_Elem* sq_elem_ptr, WimaxT_CID cid, WimaxT_Bw_Req_Type req_type)
	{
	WimaxT_Shaper_Queue_Elem*	local_sq_elem_ptr 		= OPC_NIL;
	int							requested_amount_bytes;	

	/** This function returns the size in bytes of the aggregated or incremental	**/
	/** BW requirements in the specified connection. The caller specifies the 		**/
	/** request type (aggregated or incremental).									**/
	FIN (wimax_support_bw_req_request_requirements_by_cid_get ()); 
	
	/* If the sq element is not provided by the caller, then find it.*/			
	if (sq_elem_ptr == OPC_NIL)
		{
		/* Use the CID as a key into a hash of shaper-queue elements */
		/* in order to find the shaper-queue for the CID connection. */
		sq_elem_ptr = (WimaxT_Shaper_Queue_Elem*) wimax_sup_mux_conn_get(data_plane_config_ptr->mux_ptr, cid); 
		}
	else
		local_sq_elem_ptr = sq_elem_ptr;
	
	/* Verify the validity of the sq element.						*/
	if (sq_elem_ptr != OPC_NIL)
		{
		/* Check the request type.									*/
		if (req_type == WimaxC_Bw_Req_Aggregate_Type)
			{
			/* Aggregated resources are the total connection 		*/
			/* requirements.										*/
			/* Always check for the maximum aggregated request size.*/
			if (sq_elem_ptr->bw_requirements_ptr->total_bw_required_bytes > wimax_mac_req_max_size(req_type))
				requested_amount_bytes =  wimax_mac_req_max_size(req_type);
			else
				requested_amount_bytes = sq_elem_ptr->bw_requirements_ptr->total_bw_required_bytes;
			
			/* Keep a memory of the last aggregated requested size.	*/	
			sq_elem_ptr->bw_requirements_ptr->last_bw_requested_bytes = requested_amount_bytes;
			}
		else
			{
			/* Incremental BW request size is considered to be the 	*/
			/* difference between the total requirements and the 	*/
			/* size of the last aggregated request made.			*/	
			requested_amount_bytes = sq_elem_ptr->bw_requirements_ptr->total_bw_required_bytes - sq_elem_ptr->bw_requirements_ptr->last_bw_requested_bytes;
			
			/* Verify that the maximum incremental size is not 		*/
			/* exceeded.											*/
			if (requested_amount_bytes > wimax_mac_req_max_size(req_type))
				requested_amount_bytes =  wimax_mac_req_max_size(req_type);
			}
		
		/* Make sure to not produce negative values.				*/
		if (requested_amount_bytes < 0)
			requested_amount_bytes =0;
		
		/* ODB trace.												*/
		if (op_prg_odb_ltrace_active ("wimax_bw_req"))
			{
			char msg[256];
			
			sprintf (msg, "2) Query of BW requirements for CID[%d]\n\t\t\tTotal connection requirements [%d] bytes\n\t\t\tCreate [%s] BW Request for [%d] bytes\n\t\t\tLast incremental BW req [%d] bytes [[%.0f]]",
				sq_elem_ptr->cid, sq_elem_ptr->bw_requirements_ptr->total_bw_required_bytes, 
				req_type == WimaxC_Bw_Req_Aggregate_Type ? "AGGREGATED":"INCREMENTAL", 
				requested_amount_bytes, sq_elem_ptr->bw_requirements_ptr->last_bw_requested_bytes,
				oms_buffer_num_units_get (sq_elem_ptr->queue_ptr->buffer));
			
			op_prg_odb_print_major (msg, OPC_NIL);
			}
		
		/* Return the BW request size.								*/ 	
		FRET (requested_amount_bytes);
		}
	
	/* If no sq element is found, the requirements as zero.			*/
	FRET (0);
	}

Packet*
wimax_support_bw_req_request_requirements_by_cid_pk_get (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_Shaper_Queue_Elem* sq_elem_ptr, WimaxT_CID cid, WimaxT_Bw_Req_Type req_type)
	{
	WimaxT_Shaper_Queue_Elem*	local_sq_elem_ptr 		= OPC_NIL;
	int							requested_amount_bytes;	
	Packet*						bw_req_pkptr			= OPC_NIL;
	
	/** This function finds the size of an aggregated BW request	**/
	/** in the specified connection, creates a BW request message	**/
	/** and returns the correponding packet pointer.				**/
	FIN (wimax_support_bw_req_request_requirements_by_cid_pk_get ()); 
	
	
	/* If not provided by the caller find the sq element.			*/
	if (sq_elem_ptr == OPC_NIL)
		{
		/* Use the CID as a key into a hash of shaper-queue elements */
		/* in order to find the shaper-queue for the CID connection. */
		sq_elem_ptr = (WimaxT_Shaper_Queue_Elem*) wimax_sup_mux_conn_get(data_plane_config_ptr->mux_ptr, cid); 
		}
	else
		local_sq_elem_ptr = sq_elem_ptr;
	
	/* Verify the validity of the sq element.						*/
	if (sq_elem_ptr != OPC_NIL)
		{
		/* Aggregated resources are the total connection 		*/
		/* requirements.										*/
		/* Always check for the maximum aggregated request size.*/
		if (sq_elem_ptr->bw_requirements_ptr->total_bw_required_bytes > wimax_mac_req_max_size(req_type))
			requested_amount_bytes =  wimax_mac_req_max_size(req_type);
		else
			requested_amount_bytes = sq_elem_ptr->bw_requirements_ptr->total_bw_required_bytes;
		
		if (requested_amount_bytes <= 0)
			{
			/* ODB trace.										*/
			if (op_prg_odb_ltrace_active ("wimax_bw_req"))
				{
				char msg[256];
			
				sprintf (msg, "Query of BW requirements for CID[%d]\n\tTotal connection requirements [%d] bytes\n\tNO BW REQUEST IS CREATED",
					sq_elem_ptr->cid, sq_elem_ptr->bw_requirements_ptr->total_bw_required_bytes);
			
				op_prg_odb_print_major (msg, OPC_NIL);
				}

			FRET (OPC_NIL);
		
			}
		
		/* Keep a memory of the last aggregated requested size.	*/	
		sq_elem_ptr->bw_requirements_ptr->last_bw_requested_bytes = requested_amount_bytes;
		
		/* ODB trace.											*/
		if (op_prg_odb_ltrace_active ("wimax_bw_req"))
			{
			char msg[256];
			
			sprintf (msg, "Query of BW requirements for CID[%d]\n\tTotal connection requirements [%d] bytes\n\tCreate [%s] BW Request for [%d] bytes",
				sq_elem_ptr->cid, sq_elem_ptr->bw_requirements_ptr->total_bw_required_bytes, 
				req_type == WimaxC_Bw_Req_Aggregate_Type ? "AGGREGATED":"INCREMENTAL", requested_amount_bytes);
			
			op_prg_odb_print_major (msg, OPC_NIL);
			}
		
		/* Generate a BW request packe.							*/
		bw_req_pkptr = wimax_support_bw_request_pk_generate (sq_elem_ptr->service_flow_ptr, (double) (requested_amount_bytes * 8)); 

		Oms_Dim_Stat_Write (sq_elem_ptr->service_flow_ptr->tx_stat_handle_array [WimaxC_Conn_Bw_Req_Size_Sent_Bytes], (double) (requested_amount_bytes)); 		
		
		/* Return the packet.									*/
		FRET (bw_req_pkptr);
		}
	
	/* If no sq element is found no packet is returned.			*/
	FRET (OPC_NIL);
	}

void
wimax_support_bw_req_grant_conceded_update (WimaxT_Shaper_Queue_Elem* sq_elem_ptr, int used_grant_size_bytes)
	{
	int sdu_count;
	
	/** This function updates the BW requirements on a given connection	**/
	/** based on the grant arrivals.									**/
	FIN (wimax_support_bw_req_grant_conceded_update ());

	if (sq_elem_ptr->bw_requirements_ptr == OPC_NIL)
		FOUT;
	
	sq_elem_ptr->bw_requirements_ptr->total_bw_required_bytes -= used_grant_size_bytes;
	
	if (sq_elem_ptr->bw_requirements_ptr->total_bw_required_bytes < 0)
		sq_elem_ptr->bw_requirements_ptr->total_bw_required_bytes = 0;
	
	/* Check if there are packets in the data queue or the 	*/
	/* segmentation buffer.									*/
	if ((sdu_count = (int) oms_buffer_num_elements_get (sq_elem_ptr->queue_ptr->buffer)) <= 0 && 
		 wimax_sup_seg_buffer_size_get (sq_elem_ptr->queue_ptr->seg_buffer_ptr) <= 0)
		{
		/* No data SDUs or fragments of data SDUs are 		*/
		/* waiting in this connection. Reset the BW 		*/
		/* requirements to zero.							*/
		sq_elem_ptr->bw_requirements_ptr->total_bw_required_bytes = 0;
		}
	
	Oms_Dim_Stat_Write (sq_elem_ptr->service_flow_ptr->tx_stat_handle_array [WimaxC_Conn_Bw_Requirements_Bytes], (double) sq_elem_ptr->bw_requirements_ptr->total_bw_required_bytes);
		
	sq_elem_ptr->bw_requirements_ptr->last_bw_granted_bytes = used_grant_size_bytes;
	
	/* ODB trace.													*/
	if (op_prg_odb_ltrace_active ("wimax_bw_req") || op_prg_odb_ltrace_active ("wimax_bw_req_grant"))
		{
		char msg[256];
		
		sprintf (msg, "Received grant for CID[%d]\n\t\t\tTotal connection requirements [%d] bytes  SDU  count[%d]\n\t\t\tGrant Size [%d] bytes\n\t\t\tStatus[%s]  ptr[%p]",
			sq_elem_ptr->cid, sq_elem_ptr->bw_requirements_ptr->total_bw_required_bytes, sdu_count, used_grant_size_bytes,
			wimax_sup_be_conn_bw_req_blocked(sq_elem_ptr)==OPC_TRUE?"BLOCKED":"UNBLOCKED", sq_elem_ptr->queue_ptr->buffer);
		
		op_prg_odb_print_major (msg, OPC_NIL);
		}

	FOUT;
	}
	

WimaxT_Ss_Be_Bw_Req_Scheduler*
wimax_support_be_bw_request_sched_create (void)
	{
	WimaxT_Ss_Be_Bw_Req_Scheduler*	be_bw_req_sched_ptr;	
	
	/** Used to manage the BE connections in the MS.	**/
	FIN (wimax_support_be_bw_request_sched_create ());
	
	be_bw_req_sched_ptr = (WimaxT_Ss_Be_Bw_Req_Scheduler*) op_prg_mem_alloc (sizeof(WimaxT_Ss_Be_Bw_Req_Scheduler));
	
	be_bw_req_sched_ptr->next_conn_index 			= 0;
	be_bw_req_sched_ptr->conn_count 				= 0;		
	be_bw_req_sched_ptr->bw_req_requirements_lptr	= op_prg_list_create ();
	
	FRET (be_bw_req_sched_ptr);
	}

static void
wimax_support_be_bw_request_sched_conn_insert (WimaxT_Data_Plane_Config* data_plane_config_ptr, WimaxT_Shaper_Queue_Elem* sq_elem_ptr)
	{
	
	/** Inserts a BE connection in the BE scheduler.		**/
	FIN (wimax_support_be_bw_request_sched_conn_insert ());
	
	op_prg_list_insert (data_plane_config_ptr->be_bw_req_sched_ptr->bw_req_requirements_lptr, (void*)sq_elem_ptr, OPC_LISTPOS_HEAD);
	
	data_plane_config_ptr->be_bw_req_sched_ptr->conn_count++; 
	
	FOUT;
	}

static void
wimax_support_be_bw_request_sched_conn_remove (WimaxT_Data_Plane_Config* data_plane_config_ptr,WimaxT_CID cid)
	{
	WimaxT_Shaper_Queue_Elem* sq_elem_ptr;
	int i, list_size;
	
	/** Removes a BE connection from the BE connection manager.	**/
	FIN (wimax_support_be_bw_request_sched_conn_remove ());
	
	list_size = op_prg_list_size (data_plane_config_ptr->be_bw_req_sched_ptr->bw_req_requirements_lptr);
	
	for (i = 0; i < list_size; i++)
		{
		sq_elem_ptr  = (WimaxT_Shaper_Queue_Elem*) op_prg_list_access (data_plane_config_ptr->be_bw_req_sched_ptr->bw_req_requirements_lptr, i);
		
		if (sq_elem_ptr->cid == cid)
			{
			sq_elem_ptr  = (WimaxT_Shaper_Queue_Elem*)op_prg_list_remove (data_plane_config_ptr->be_bw_req_sched_ptr->bw_req_requirements_lptr, i);
			
			data_plane_config_ptr->be_bw_req_sched_ptr->conn_count--; 			
			FOUT;
			}
		}
	
	FOUT;
	}


WimaxT_CID
wimax_support_be_bw_req_next_cid (WimaxT_Data_Plane_Config* data_plane_config_ptr)
	{
	WimaxT_Ss_Be_Bw_Req_Scheduler* be_bw_req_sched_ptr;
	WimaxT_Shaper_Queue_Elem*	sq_elem_ptr 		= OPC_NIL;
	int							i, conn_idx;	
	int							bw_req_size_bytes;

	/** Returns the CID of the next BE connection that requires a BW request.	**/
	/** The function starts the search in the current queue index and			**/
	/** advances the index as needed.											**/
	/** Returns invalid cid if none of the BE connections have BW request 		**/
	/** requirements.															**/
	FIN (wimax_support_be_bw_req_next_cid ());
	
	be_bw_req_sched_ptr = data_plane_config_ptr->be_bw_req_sched_ptr;
	
	/* ODB trace.													*/
	if (op_prg_odb_ltrace_active ("wimax_bw_req"))			
		{
		char msg[256];
		
		sprintf (msg, "Total of [%d] BE UL connections.", be_bw_req_sched_ptr->conn_count);
			
		op_prg_odb_print_major ("Resolving the CID to send the next BW request.", msg, OPC_NIL);
		}
	
	/* Start looking in the current connection index.							*/
	conn_idx = be_bw_req_sched_ptr->next_conn_index;
	
	/* Loop through all connections.											*/
	for (i = 0; i < be_bw_req_sched_ptr->conn_count; i++)
		{
		/* Access the next connection.											*/
		sq_elem_ptr = (WimaxT_Shaper_Queue_Elem*) op_prg_list_access (be_bw_req_sched_ptr->bw_req_requirements_lptr,  conn_idx);

		/* Access the BW requirements.											*/
		bw_req_size_bytes = wimax_support_bw_req_conn_total_requirements_get (data_plane_config_ptr, sq_elem_ptr, sq_elem_ptr->cid);
		
		/* ODB trace.													*/
		if (op_prg_odb_ltrace_active ("wimax_bw_req"))			
			{
			char msg[256];
		
			sprintf (msg, "CID[%d]  Total Requirements [%d] bytes Status[%s]",
				sq_elem_ptr->cid, bw_req_size_bytes, wimax_sup_be_conn_bw_req_blocked(sq_elem_ptr) == OPC_TRUE?"BLOCKED":"UNBLOCKED");
			
			op_prg_odb_print_minor (msg, OPC_NIL);
			}
		
		/* If requirements are bigger than zero.						*/
		if (bw_req_size_bytes > 0)
			{
			/* Update the connection index to the next connection.		*/
			be_bw_req_sched_ptr->next_conn_index = (conn_idx + 1) % be_bw_req_sched_ptr->conn_count;
			
			/* Return the current connection CID.						*/
			FRET (sq_elem_ptr->cid);
			}
		
		/* Update the loop's index for connection access. Wrap around 	*/
		/* the connection count.										*/	
		conn_idx = (conn_idx + 1) % be_bw_req_sched_ptr->conn_count;
		}
	
	FRET (WIMAX_CID_INVALID);
	}

Boolean
wimax_support_be_bw_requirements_not_empty (WimaxT_Data_Plane_Config* data_plane_config_ptr)
	{
	WimaxT_Ss_Be_Bw_Req_Scheduler* be_bw_req_sched_ptr;
	WimaxT_Shaper_Queue_Elem*	sq_elem_ptr 		= OPC_NIL;
	int							i;	
	int							bw_req_size_bytes;

	/** Returns true if there is at least one BE connection with		**/
	/** non-zero BW requirements.										**/
	FIN (wimax_support_be_bw_requirements_not_empty ());
	
	be_bw_req_sched_ptr = data_plane_config_ptr->be_bw_req_sched_ptr;
	
	/* Loop  through the BE connections.								*/
	for (i = 0; i < be_bw_req_sched_ptr->conn_count; i++)
		{
		sq_elem_ptr = (WimaxT_Shaper_Queue_Elem*) op_prg_list_access (be_bw_req_sched_ptr->bw_req_requirements_lptr, i);

		bw_req_size_bytes = wimax_support_bw_req_conn_total_requirements_get (data_plane_config_ptr, sq_elem_ptr, sq_elem_ptr->cid);
		if (bw_req_size_bytes > 0)
			{
		
			/* ODB trace.													*/
			if (op_prg_odb_ltrace_active ("wimax_bw_req_detail"))			
				{
				op_prg_odb_print_minor ("BE Requirements NOT EMPTY", OPC_NIL);
				}
			
			FRET (OPC_TRUE);
			}
		}
	
	/* ODB trace.													*/
	if (op_prg_odb_ltrace_active ("wimax_bw_req_detail"))			
		{
		op_prg_odb_print_minor ("BE Requirements EMPTY", OPC_NIL);
		}
			
	FRET (OPC_FALSE);
	}


int
wimax_support_bs_bw_req_requirements_bytes_get (WimaxT_Bs_Scheduler_Handle* sched_hdlptr, WimaxT_Scheduling_Type sched_type, int conn_id)
	{
	WimaxT_Best_Effort_Queue* be_bw_req_queue_ptr;
	WimaxT_Polling_Service_Queue* ps_bw_req_queue_ptr;
	
	/** Get the amount of BW requirements for a given connection.		**/
	FIN (wimax_support_bs_bw_req_requirements_bytes_get ());
	
	/* Check if connection is BE.										*/
	if (sched_type == WimaxC_Best_Effort)
		{
		be_bw_req_queue_ptr = wimax_support_bs_control_sched_be_serv_q_access_by_conn_id (sched_hdlptr, conn_id);
		
		FRET (be_bw_req_queue_ptr->total_requirements_bytes);
		}
	else
		{
		ps_bw_req_queue_ptr = wimax_support_bs_control_sched_poll_serv_q_access_by_conn_id  (sched_hdlptr, conn_id);		

		}
	FRET (ps_bw_req_queue_ptr->total_requirements_bytes);
	}

int
wimax_support_bs_bw_req_requirements_bytes_increase (WimaxT_Bs_Scheduler_Handle* sched_hdlptr, WimaxT_Scheduling_Type sched_type, int conn_id, int increase_value)
	{
	WimaxT_Best_Effort_Queue* be_bw_req_queue_ptr;
	WimaxT_Polling_Service_Queue* ps_bw_req_queue_ptr;
	
	/** Increase the amount of BW requirements needed by a given 	**/
	/** connection.													**/
	FIN (wimax_support_bs_bw_req_requirements_bytes_increase ());
	
	/* Check if connection is BE.									*/
	if (sched_type == WimaxC_Best_Effort)
		{
		be_bw_req_queue_ptr = wimax_support_bs_control_sched_be_serv_q_access_by_conn_id (sched_hdlptr, conn_id);
		
		be_bw_req_queue_ptr->total_requirements_bytes += increase_value;
		
		FRET (be_bw_req_queue_ptr->total_requirements_bytes);
		}
	else
		{
		ps_bw_req_queue_ptr = wimax_support_bs_control_sched_poll_serv_q_access_by_conn_id  (sched_hdlptr, conn_id);		
		ps_bw_req_queue_ptr->total_requirements_bytes += increase_value;
		}
	FRET (ps_bw_req_queue_ptr->total_requirements_bytes);
	}

int
wimax_support_bs_bw_req_requirements_bytes_decrease (WimaxT_Bs_Scheduler_Handle* sched_hdlptr, WimaxT_Scheduling_Type sched_type, int conn_id, int decrease_value)
	{
	WimaxT_Best_Effort_Queue* 		be_bw_req_queue_ptr;
	WimaxT_Polling_Service_Queue* 	ps_bw_req_queue_ptr;
	OmsT_Buffer_Handle*				buffer_ptr;
	int								total_req_size;
	
	/** Decrease the amount of BW requirements needed by a given 	**/
	/** connection.													**/
	FIN (wimax_support_bs_bw_req_requirements_bytes_decrease ());
	
	/* Check if connection is BE.									*/
	if (sched_type == WimaxC_Best_Effort)
		{
		be_bw_req_queue_ptr = wimax_support_bs_control_sched_be_serv_q_access_by_conn_id (sched_hdlptr, conn_id);
		
		be_bw_req_queue_ptr->total_requirements_bytes -= decrease_value;
		
		if (be_bw_req_queue_ptr->total_requirements_bytes < 0)
			be_bw_req_queue_ptr->total_requirements_bytes = 0;
		
		total_req_size = be_bw_req_queue_ptr->total_requirements_bytes;
		
		buffer_ptr = &(be_bw_req_queue_ptr->buffer);

		}
	else /* nrtPS and rtPS are the other connection type this 		*/
		/* function may be called upon.								*/
		{
		ps_bw_req_queue_ptr = wimax_support_bs_control_sched_poll_serv_q_access_by_conn_id  (sched_hdlptr, conn_id);		
		ps_bw_req_queue_ptr->total_requirements_bytes -= decrease_value;

		if (ps_bw_req_queue_ptr->total_requirements_bytes < 0)
			ps_bw_req_queue_ptr->total_requirements_bytes = 0;

		total_req_size = ps_bw_req_queue_ptr->total_requirements_bytes;

		buffer_ptr = &(ps_bw_req_queue_ptr->buffer);
		}
	
	FRET (total_req_size);
	}
int
wimax_support_bs_bw_req_requirements_bytes_reset (WimaxT_Bs_Scheduler_Handle* sched_hdlptr, WimaxT_Scheduling_Type sched_type, int conn_id, int increase_value)
	{
	WimaxT_Best_Effort_Queue* be_bw_req_queue_ptr;
	WimaxT_Polling_Service_Queue* ps_bw_req_queue_ptr;

	/** Reset the BW requirements to zero.						**/
	FIN (wimax_support_bs_bw_req_requirements_bytes_reset ());
	
	/* Check for the connection's scheduling type.				*/
	if (sched_type == WimaxC_Best_Effort)
		{
		be_bw_req_queue_ptr = wimax_support_bs_control_sched_be_serv_q_access_by_conn_id (sched_hdlptr, conn_id);
		
		be_bw_req_queue_ptr->total_requirements_bytes = 0;
		
		FRET (be_bw_req_queue_ptr->total_requirements_bytes);
		}
	else
		{
		ps_bw_req_queue_ptr = wimax_support_bs_control_sched_poll_serv_q_access_by_conn_id  (sched_hdlptr, conn_id);		
		ps_bw_req_queue_ptr->total_requirements_bytes = 0;
		}
	FRET (ps_bw_req_queue_ptr->total_requirements_bytes);
	}


static WimaxT_Polling_Service_Queue* 
wimax_support_bs_control_sched_poll_serv_q_access_by_conn_id (WimaxT_Bs_Scheduler_Handle* sched_hdlptr, int	conn_id)
	{
	WimaxT_Polling_Service_Queue*	ps_q_ptr;

	/** This function allows direct access to a queue by specifing 	**/
	/** the connection ID. The access is performed via hash table.	**/
	FIN (wimax_support_bs_control_sched_poll_serv_q_access_by_conn_id ());
	
	/* Given the connection ID find the correspondin queue in the 	*/
	/* hash table.													*/
	ps_q_ptr = (WimaxT_Polling_Service_Queue *) prg_bin_hash_table_item_get 
		(sched_hdlptr->ps_bw_requests_queue_hdl.polling_service_q_hashtbl_ptr, 
			(int *)(&conn_id));		

	FRET (ps_q_ptr)
	}

static WimaxT_Best_Effort_Queue* 
wimax_support_bs_control_sched_be_serv_q_access_by_conn_id (WimaxT_Bs_Scheduler_Handle* sched_hdlptr, int conn_id)
	{
	WimaxT_Best_Effort_Queue*	be_q_ptr;

	/** This function allows direct access to a queue by specifing 	**/
	/** the connection ID. The access is performed via hash table.	**/
	FIN (wimax_support_bs_control_sched_be_serv_q_access_by_conn_id ());
	
	/* Given the connection ID find the correspondin queue in the 	*/
	/* hash table.													*/
	be_q_ptr = (WimaxT_Best_Effort_Queue *) prg_bin_hash_table_item_get 
		(sched_hdlptr->be_bw_requests_queue_hdl.be_service_q_hashtbl_ptr, 
			(int *)(&conn_id));		

	FRET (be_q_ptr)
	}

WimaxT_Harq_Retransmit_Phy_Info*
wimax_harq_phy_info_process (WimaxT_Service_Flow* service_flow_ptr, int harq_channel)
	{
	
	WimaxT_Harq_Retransmit_Phy_Info*	phy_info_harq_rtx_ptr;
		
	FIN(wimax_phy_info_for_harq_rtx_process(...));
	
	/** The HARQ retramsissions should use the same MCS scheme of **/
	/** the corresponding Harq_data transmissions. This is 		  **/
	/** cached during the time of harq data transmission. This    **/
	/** function performs the caching of phy information data 	  **/
	/** for HARQ retransmissions.								  **/
	
	phy_info_harq_rtx_ptr = (WimaxT_Harq_Retransmit_Phy_Info*) harq_support_custom_tx_state_info_access_by_handle(wimax_harq_conn_handle_get(service_flow_ptr)
									,harq_channel);
		
	if(phy_info_harq_rtx_ptr == OPC_NIL)
		{
		phy_info_harq_rtx_ptr					= (WimaxT_Harq_Retransmit_Phy_Info*) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_Harq_Retransmit_Phy_Info));
		phy_info_harq_rtx_ptr->mod_info_ptr 	= *(service_flow_ptr->mod_info_pptr);
		phy_info_harq_rtx_ptr->coding_info_ptr	= *(service_flow_ptr->coding_info_pptr);
		}
	else
		{
		phy_info_harq_rtx_ptr->mod_info_ptr 	= *(service_flow_ptr->mod_info_pptr);
		phy_info_harq_rtx_ptr->coding_info_ptr	= *(service_flow_ptr->coding_info_pptr);
		}
	
	FRET(phy_info_harq_rtx_ptr);
	}


