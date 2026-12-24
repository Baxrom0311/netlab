/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_atm_layer_v3.pr.c (68544 bytes, 1865 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Process model C form file: ams_atm_layer_v3.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char ams_atm_layer_v3_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_runsim 7 6B12F4DE 6B12F4DE 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                 ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <ams_pk_support.h>
#include <ams_interfaces_v2.h>
#include <ams_atm_interfaces_v3.h>
#include <ams_atm_api.h>
#include <ams_atm_sim_attr_cache.h>
#include <oms_pr.h>
#include <oms_tan.h>

/* Make use of the Opnet Model Support package for baseline traffic generation. */
#include <oms_basetraf_ext.h>

/* Make use of the Opnet Model Support package for calculating background utilization. */
#include <oms_bgutil.h>

/* Make use of the Opnet Model Support package for auto-addressing */
#include <oms_auto_addr_support.h>

#define		ATM_ADDR_RESOLVE	500

/* Defines for transition conditions. */
#define	EVENT_STORED		(stored_event_flag == OPC_TRUE)

#define ATM_ADDR_RESOLVED	(intrpt_code == ATM_ADDR_RESOLVE)

#define AAL_INTRPT			((intrpt_type == OPC_INTRPT_REMOTE) && 	\
							 (intrpt_source != mgmt_module_id) &&	\
							 (!EVENT_STORED))

#define MGMT_INTRPT			((intrpt_type == OPC_INTRPT_REMOTE) &&	\
							 (intrpt_source == mgmt_module_id) &&	\
							 (!EVENT_STORED))

#define TLX_CELL	 		((intrpt_type == OPC_INTRPT_STRM) && 	\
							 (intrpt_source == tlx_module_id) && 	\
							 (!EVENT_STORED))

#define MGMT_CELL 			((intrpt_type == OPC_INTRPT_STRM) && 	\
							 (intrpt_source == mgmt_module_id) &&	\
							 (!EVENT_STORED))

#define AAL_CELL			((intrpt_type == OPC_INTRPT_STRM) && 	\
							 (intrpt_source != mgmt_module_id) &&	\
							 (intrpt_source != tlx_module_id) &&	\
							 (!EVENT_STORED))

#define NOTIFY_COMPLETE  	((ams_neighbor_notify_is_complete (nbr_data_ptr) == OPC_TRUE) && \
							 (atm_state.vp_state_configured == OPC_TRUE))

/* Defines for 'if' expressions within states. */
#define NEIGHBOR_NOTIFY		((op_intrpt_type () == OPC_INTRPT_REMOTE) && \
							 (op_intrpt_code () == AMSC_NEIGHBOR_NOTIFY))

#define NEIGHBOR_NOTIFY_CHECK		((op_intrpt_type () == OPC_INTRPT_SELF) && \
									 (op_intrpt_code () == AMSC_ATM_NOTIFY_CHECK))

#define LTRACE_ACTIVE		(op_prg_odb_ltrace_active ("ams") ||		\
							 op_prg_odb_ltrace_active ("ams_atm") ||	\
							 op_prg_odb_ltrace_active ("ams_atm_layer"))

#define LTRACE_CONNECT_ACTIVE 	(op_prg_odb_ltrace_active ("connect"))


/* Static flags for checking if there is any routed		*/
/* background utilization in this simulation.			*/
/* This variable is global to all instances of this		*/
/* process.												*/	
static Boolean do_bgutil;
	
/* ATM ETE delay and CDV statistics variables base declaration. */
AMS_ATM_ETE_CDV_STAT_BASE_DECS

/* Cell field variable declarations. */
AMS_ATM_CELL_FIELD_EXT_DECS

/* Procedure declarations. */
static void 				ams_atm_state_init (void);
static void					ams_atm_layer_mod_sv_init (void);
static void					ams_atm_layer_interrupt_steer (int intrpt_type, int intrpt_code);
static void					ams_atm_layer_nbr_intrpt_proc (AmsT_Neighbor_Data* ndata_ptr, 
															AmsT_Neighbor_Desc* ndesc_ptr, 
															void* state_ptr);
static void					ams_atm_layer_self_node_dest_status_resolve (void);
static int					ams_atm_layer_out_stream_obtain (void);
static void					ams_atm_layer_ETE_stats_update (AtmT_Call_Desc* call_desc_ptr,
															Packet*	atm_call_pkptr);
static void					ams_atm_layer_error (const char*, const char*, const char*);
static void					ams_atm_layer_pk_stats_update_endsim (void*, int);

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
	AtmT_ATM_State	         		atm_state                                       ;	/* State variables for VP/VC tracking.  */
	int	                    		my_address                                      ;	/* State variables for frequently used internal info.  */
	char	                   		pid_string [64]                                 ;
	Objid	                  		my_id                                           ;
	Objid	                  		own_node_objid                                  ;
	Boolean	                		atm_address_resolved                            ;	/* Boolean flag to indicate that the ATM   */
	                        		                                                	/* address has been resolved            */
	OmsT_Aa_Address_Handle	 		oms_addr_handle                                 ;
	Boolean	                		atm_address_registered                          ;	/* Boolean flag to indicate that the ATM   */
	                        		                                                	/* address has been registered          */
	AmsT_Neighbor_Data*	    		nbr_data_ptr                                    ;	/* State variables for neighbor notification.  */
	List	                   		stored_event_list                               ;
	int	                    		stored_event_pending                            ;
	Objid	                  		aal_module_id                                   ;	/* State variables for AAL module object IDs  */
	                        		                                                	/* and stream indices.                  */
	Ici*	                   		to_aal_conn_iciptr                              ;	/* ICI to communicate with the AAL layer      */
	                        		                                                	/* There are no signals exchanged between AAL  */
	                        		                                                	/* and the ATM Layer and the primitives are    */
	                        		                                                	/* always Data Indication prmitives.         */
	int	                    		to_aal_stream_index                             ;
	int	                    		from_aal_stream_index                           ;
	OmsT_Pr_Handle	         		own_process_record_handle                       ;	/* State variable for the model-wide registry.  */
	Objid	                  		mgmt_module_id                                  ;	/* State variables for tracking neighbors.  */
	Objid	                  		tlx_module_id                                   ;
	List	                   		switch_list                                     ;
	AtmT_Switch_Info*	      		switch_array                                    ;
	int	                    		switch_count                                    ;
	Evhandle	               		notif_evh                                       ;
	Evhandle	               		addr_evh                                        ;
	Stathandle	             		ete_delay_local_shandle                         ;	/* Define statistic collection handles.  */
	Stathandle	             		ete_delay_global_shandle                        ;
	Stathandle	             		CDV_local_shandle                               ;
	Stathandle	             		CDV_global_shandle                              ;
	Stathandle	             		ete_delay_qos_shandle [AMSC_QOS_CLASS_COUNT]    ;
	Stathandle	             		ete_delay_qos_local_shandle [AMSC_QOS_CLASS_COUNT];
	Stathandle	             		CDV_qos_shandle [AMSC_QOS_CLASS_COUNT]          ;
	Stathandle	             		CDV_qos_local_shandle [AMSC_QOS_CLASS_COUNT]    ;
	} ams_atm_layer_v3_state;

#define atm_state               		op_sv_ptr->atm_state
#define my_address              		op_sv_ptr->my_address
#define pid_string              		op_sv_ptr->pid_string
#define my_id                   		op_sv_ptr->my_id
#define own_node_objid          		op_sv_ptr->own_node_objid
#define atm_address_resolved    		op_sv_ptr->atm_address_resolved
#define oms_addr_handle         		op_sv_ptr->oms_addr_handle
#define atm_address_registered  		op_sv_ptr->atm_address_registered
#define nbr_data_ptr            		op_sv_ptr->nbr_data_ptr
#define stored_event_list       		op_sv_ptr->stored_event_list
#define stored_event_pending    		op_sv_ptr->stored_event_pending
#define aal_module_id           		op_sv_ptr->aal_module_id
#define to_aal_conn_iciptr      		op_sv_ptr->to_aal_conn_iciptr
#define to_aal_stream_index     		op_sv_ptr->to_aal_stream_index
#define from_aal_stream_index   		op_sv_ptr->from_aal_stream_index
#define own_process_record_handle		op_sv_ptr->own_process_record_handle
#define mgmt_module_id          		op_sv_ptr->mgmt_module_id
#define tlx_module_id           		op_sv_ptr->tlx_module_id
#define switch_list             		op_sv_ptr->switch_list
#define switch_array            		op_sv_ptr->switch_array
#define switch_count            		op_sv_ptr->switch_count
#define notif_evh               		op_sv_ptr->notif_evh
#define addr_evh                		op_sv_ptr->addr_evh
#define ete_delay_local_shandle 		op_sv_ptr->ete_delay_local_shandle
#define ete_delay_global_shandle		op_sv_ptr->ete_delay_global_shandle
#define CDV_local_shandle       		op_sv_ptr->CDV_local_shandle
#define CDV_global_shandle      		op_sv_ptr->CDV_global_shandle
#define ete_delay_qos_shandle   		op_sv_ptr->ete_delay_qos_shandle
#define ete_delay_qos_local_shandle		op_sv_ptr->ete_delay_qos_local_shandle
#define CDV_qos_shandle         		op_sv_ptr->CDV_qos_shandle
#define CDV_qos_local_shandle   		op_sv_ptr->CDV_qos_local_shandle

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	ams_atm_layer_v3_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((ams_atm_layer_v3_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
ams_atm_state_init ()
	{
	Objid		atm_params_objid;
	char		vendor [256];
	OpT_Sim_Selfdesc_Characteristic_Type	type;

	/** This procedure initializes the ATM state data structure. **/
	FIN (ams_atm_state_init ());

	/* Obtain attribute values. */
	my_id = op_id_self ();

	/* Obtain an address handle for resolving ATM addresses.	*/
	oms_addr_handle = oms_aa_address_handle_get ("ATM Address", "Address");
		
	/* Note that the VP state has not been configured. */
	atm_state.vp_state_configured = OPC_FALSE;

	/* Initialize the address resolve status			*/
	atm_address_resolved = OPC_FALSE;
	
	/* Initialize the call list. */
	atm_state.call_mapping = ams_atm_call_mapping_create ();

	/* Determine if the 'compound cell' efficiency is enabled. 	*/
	atm_state.compound_cell_is_enabled = ams_atm_compound_cell_sim_attr_get (OPC_FALSE);

	/* Initialize dimension index */
	atm_state.dim_index = 0;
	
	/* Initialize atm address */
	atm_state.atm_address = AMSC_ATM_ADDR_INVALID;
	
	/* Read the Compound ATM attribute Objid	*/
	op_ima_obj_attr_get (my_id, "ATM Parameters", &atm_params_objid);
	atm_state.atm_params_child_objid = op_topo_child (atm_params_objid, OPC_OBJTYPE_GENERIC, 0);
	
	/* Find out if this is a Nortel device or not. */
	if (op_ima_obj_selfdesc_characteristic_get (op_topo_parent (my_id), "Vendor", sizeof (vendor),
		vendor, &type) == OPC_COMPCODE_SUCCESS)
		{
		/* see if vendor information includes Nortel. This should be extended when we care about other devices as well*/
		if (strstr (vendor, "Nortel"))
			{
			atm_state.device_vendor = AtmC_Vendor_Nortel;
			}
		else
			{
			atm_state.device_vendor = AtmC_Vendor_Generic;
			}
		}
	else
		{
		atm_state.device_vendor = AtmC_Vendor_Generic;
		}

	FOUT;
	}


static void
ams_atm_layer_mod_sv_init ()
	{
	int		my_pro_id;

	/** This procedure initialize the state variables	**/
	/** used to keep track of the module object IDs		**/
	/** and stream indices.								**/
	FIN (ams_atm_layer_mod_sv_init ());

	/* Initialize AAL object ID. */
	aal_module_id = OPC_OBJID_NULL;

	/* Initialize AAL out-stream index. */
	to_aal_stream_index = -2;

	/* Initialize AAL in-stream index. */
	from_aal_stream_index = -2;

	/* Initialize ATM module IDs. */
	mgmt_module_id = OPC_OBJID_NULL;
	tlx_module_id = OPC_OBJID_NULL;

	/* Initialize the switch list and other switch variables. */
	op_prg_list_init (&switch_list);
	switch_array = OPC_NIL;
	switch_count = 0;

	/* Obtain process ID of this ATM process for trace statements. */
	my_pro_id = op_pro_id (op_pro_self ());

	/* Set up the display string. */
	sprintf (pid_string, "ams_atm_layer PID (%d)", my_pro_id);

	FOUT;
	}

	
static void
ams_atm_layer_interrupt_steer (int PRG_ARG_UNUSED (intrpt_type), int PRG_ARG_UNUSED (intrpt_code))
	{
	Evhandle	evh;

	/** This function handles interrupts received in various states    **/
	/** of the process model. Various interrupts that can be received  **/
	/** are (1) Neighbor Notification (2) Self Interrupts to check for **/
	/** completion of neighbor notification and (3) Interrupts that    **/
    /** need to be stored for later execution 						   **/
	FIN (ams_atm_layer_interrupt_steer (intrpt_type, intrpt_code));

	if (NEIGHBOR_NOTIFY)
		{
		/* Trace statements. */
		if (LTRACE_ACTIVE)
			{
		   	op_prg_odb_print_major (pid_string, "Received neighbor notification.", OPC_NIL);
			}

		/* Handle the neighbor notification. */
		ams_neighbor_interrupt_handle (nbr_data_ptr, ams_atm_layer_nbr_intrpt_proc, OPC_NIL);

		/* If the neighbor notification is complete, but the ATM	*/
		/* state is not configured, send a self interrupt to wake	*/
		/* this process later to check the ATM state configuration	*/
		/* flag.													*/
		if ((ams_neighbor_notify_is_complete (nbr_data_ptr) == OPC_TRUE) &&
				 (atm_state.vp_state_configured != OPC_TRUE))
			{
			/* The ATM state is not yet configured. Schedule self	*/
			/* interrupt.											*/
			if (!op_ev_valid (notif_evh) || (op_ev_valid (notif_evh) && !op_ev_pending (notif_evh)))
				{
				notif_evh = op_intrpt_schedule_self (op_sim_time (), AMSC_ATM_NOTIFY_CHECK);
				if (op_ev_valid (notif_evh) == OPC_FALSE)
					ams_atm_layer_error ("Unable to schedule self interrupt for configuration.",
							OPC_NIL, OPC_NIL);
				}
			}
		}
	else if (NEIGHBOR_NOTIFY_CHECK)
		{
		/* This is a self interrupt that was scheduled to have this	*/
		/* process wake up and determine if the ATm state is 		*/
		/* configured yet.											*/
		if (atm_state.vp_state_configured != OPC_TRUE)
			{
			if (!op_ev_valid (notif_evh) || (op_ev_valid (notif_evh) && !op_ev_pending (notif_evh)))
				{
				notif_evh = op_intrpt_schedule_self (op_sim_time (), AMSC_ATM_NOTIFY_CHECK);
				if (op_ev_valid (notif_evh) == OPC_FALSE)
					ams_atm_layer_error ("Unable to schedule self interrupt for configuration.",
								OPC_NIL, OPC_NIL);
				}
			}
		else
			{
			/* ATM State is configured and hence */
			if (op_ev_valid (notif_evh) && op_ev_pending (notif_evh))
				op_ev_cancel (notif_evh);
			}

		}
	else
		{
		/* This is not a neighbor notification, so store the	*/
		/* pertinent information for later handling.			*/
		ams_event_store (&stored_event_list);

		/* Schedule self interrupt, if this is the first event	*/
		/* to be stored.										*/
		if (stored_event_pending == OPC_FALSE)
			{
			/* Note that events are now pending. */
			stored_event_pending = OPC_TRUE;

			/* Schedule the next stored event interrupt. */
			evh = op_intrpt_schedule_self (op_sim_time (), AMSC_ATM_STORED_EVENT);
			if (op_ev_valid (evh) == OPC_FALSE)
				ams_atm_layer_error ("Unable to schedule self interrupt for stored event.",
					OPC_NIL, OPC_NIL);
			}
	
		/* Issue debug statement if required.				*/
		if (LTRACE_ACTIVE)
			{
        	op_prg_odb_print_major (pid_string, "Storing event for later execution.", OPC_NIL);
			}
		}

	FOUT;
	}


static void
ams_atm_layer_nbr_intrpt_proc (AmsT_Neighbor_Data* PRG_ARG_UNUSED (ndata_ptr), AmsT_Neighbor_Desc* ndesc_ptr, void* PRG_ARG_UNUSED (state_ptr))
	{
	AmsT_Neighbor_Verify_Desc	vdesc;
	int							to_sw_stream_index;

	/** This procedure handles a neighbor notification event in an AMS	**/
	/** ATM layer specific manner.  It determines the neighbor's object	**/
	/** ID and type, and verifies that there are a correct number of 	**/
	/** interconnections.												**/
	FIN (ams_atm_layer_nbr_intrpt_proc (ndata_ptr, ndesc_ptr, state_ptr));

	/* Switch based on the AMS type. */
	switch (ndesc_ptr->module_amstype)
		{
		case AMSC_MTYPE_ATM_XLATE:
			{
			/* Build the verify desc data structure. */
			vdesc.mod_id 		= my_id;
			vdesc.nbr_id 		= ndesc_ptr->module_objid;
			vdesc.nbr_id_ptr 	= &tlx_module_id;
			vdesc.mod_name 		= "ATM Layer";
			vdesc.nbr_name 		= "ATM Translation";
			vdesc.nbr_type 		= AMSC_MTYPE_ATM_XLATE;
			vdesc.from_nbr_strm_cnt 		= 1;
			vdesc.from_nbr_strm_index_ptr 	= OPC_NIL;
			vdesc.to_nbr_strm_cnt 			= 0;
			vdesc.to_nbr_strm_index_ptr 	= OPC_NIL;

			/* Verify that the neighbor has the correct characteristics. */
			ams_neighbor_verify (&vdesc);

			break;
			}

		case AMSC_MTYPE_ATM_SWITCH:
			{
			/* Build the verify desc data structure. */
			vdesc.mod_id 		= my_id;
			vdesc.nbr_id 		= ndesc_ptr->module_objid;
			vdesc.nbr_id_ptr 	= OPC_NIL;
			vdesc.mod_name 		= "ATM Layer";
			vdesc.nbr_name 		= "ATM Switch";
			vdesc.nbr_type 		= AMSC_MTYPE_ATM_SWITCH;
			vdesc.from_nbr_strm_cnt 		= 0;
			vdesc.from_nbr_strm_index_ptr 	= OPC_NIL; 
			vdesc.to_nbr_strm_cnt 			= 1;
			vdesc.to_nbr_strm_index_ptr 	= &to_sw_stream_index;

			/* Verify that the neighbor has the correct characteristics. */
			ams_neighbor_verify (&vdesc);

			/* Add the switch information to the switch list. */
			ams_atm_switch_info_add (&switch_list, ndesc_ptr->module_objid, to_sw_stream_index);

			break;
			}

		case AMSC_MTYPE_AAL:
			{
			/* Build the verify desc data structure. */
			vdesc.mod_id 		= my_id;
			vdesc.nbr_id 		= ndesc_ptr->module_objid;
			vdesc.nbr_id_ptr 	= &aal_module_id;
			vdesc.mod_name 		= "ATM Layer";
			vdesc.nbr_name 		= "AAL";
			vdesc.nbr_type 		= AMSC_MTYPE_AAL;
			vdesc.from_nbr_strm_cnt 		= 1;
			vdesc.from_nbr_strm_index_ptr 	= &from_aal_stream_index; 
			vdesc.to_nbr_strm_cnt 			= 1;
			vdesc.to_nbr_strm_index_ptr 	= &to_aal_stream_index;

			/* Verify that the neighbor has the correct characteristics. */
			ams_neighbor_verify (&vdesc);

			break;
			}

		default:
			{
			/* This is an unexpected neighbor notification.  Issue error message. */
			ams_atm_layer_error ("Received a neighbor notification from a module",
				"of an unexpected type.", OPC_NIL);

			break;
			}
		}

	/* If all of the neighbors have checked in, verify that all of the 	*/
	/* required module types have been located.  If not, then issue		*/
	/* an error message and exit the simulation.						*/
	if (ams_neighbor_notify_is_complete (nbr_data_ptr) == OPC_TRUE)
		{
		if ((tlx_module_id == OPC_OBJID_NULL) ||
			(op_prg_list_size (&switch_list) == 0))
			{
			/* At least one of the required module types is missing. Issue	*/
			/* error message.												*/
			ams_atm_layer_error ("Did not receive neighbor notifications from",
				"all required module types, which are ",
				"AMSC_MTYPE_ATM_XLATE, and AMSC_MTYPE_ATM_SWITCH.");
			}

		/* Compact the switch list into a switch array. */
		switch_array = ams_atm_switch_list_compress (&switch_list, &switch_count);
 		}

	FOUT;
	}


static void
ams_atm_layer_self_node_dest_status_resolve (void)
	{
	List			proc_record_list;
	int				record_list_size;

	/** This function is used to find if this node is a valid destination.	**/
	/** By default the auto addressing package sets all addresses as valid	**/
	/** destinations. Native ATM nodes can randomly choose a node if the 	**/
	/** destination address is set to Auto-Assigned. In such cases, 		**/
	/** intermediate nodes should not be chosen. Only nodes with traffic 	**/
	/** sink module are set as valid destination in this function.			**/
	FIN (ams_atm_layer_self_node_dest_status_resolve ());
	
	/* Create a list to store all registered traffic sink processes */
	op_prg_list_init (&proc_record_list); 

	/* Discover all registered ATM Traffic Sink processes */	
	oms_pr_process_discover (OPC_OBJID_INVALID, &proc_record_list,
			"node objid", OMSC_PR_OBJID,  own_node_objid,
			"protocol",	  OMSC_PR_STRING, "atm_traf_sink",
			OPC_NIL);

	/* Obtain the number of registered traffic sink processes */
	record_list_size = op_prg_list_size (&proc_record_list);

	if (record_list_size > 0)
		{
		/* This node is a valid destination if there is one traffic */
		/* sink process registered in this node. 					*/			
		oms_aa_dest_status_set (oms_addr_handle, atm_state.atm_address, OmsC_Aa_Valid_Destination);

		/* Clean up entries in the process record list */
		while (record_list_size > 0)
			{
			op_prg_list_remove (&proc_record_list, OPC_LISTPOS_HEAD);		
			record_list_size--;
			}
    	}
	else
		{
		/* This node is an invalid destination if there is zero  */
		/* traffic sink process registered in this node.		 */
		oms_aa_dest_status_set (oms_addr_handle, atm_state.atm_address, OmsC_Aa_Invalid_Destination);
		}

	FOUT;
	}


static int
ams_atm_layer_out_stream_obtain (void)
	{
	int				out_stream_index;

	/** This procedure returns the out stream index that	**/
	/** will send the cell to the switch.  Currently, this	**/
	/** procedure handles the situation where there is only	**/
	/** one module for the switch.  In a multi-module		**/
	/** switch architecture, this procedure could be		**/
	/** updated to provide an cell source to switch input	**/
	/** buffer mapping via streams.							**/
	FIN (ams_atm_layer_out_stream_obtain ());

	/* Obtain the output stream directly from the switch	*/
	/* array state variable.								*/
	out_stream_index = switch_array [0].to_sw_stream_index;

	FRET (out_stream_index);
	}

static void
ams_atm_layer_ETE_stats_update (AtmT_Call_Desc* call_desc_ptr, Packet* atm_cell_pkptr)
	{
	double					ete_delay_value;
	double					CDV_value;
	int						class_index;
    double					cell_cnt;

	/** This procedure updates the End-to-End delay and cell delay variation	**/
	/** statistics based on the cell's arrival.  Both the appropriate global	**/
	/** and local statistics are updated.  The statistics variables are 		**/
	/** initialized upon the first invocation of this procedure.				**/
	/** Note that the CDV value is based strictly on ETE delay on other cells	**/
	/** within the same call only.												**/
	FIN (ams_atm_layer_ETE_stats_update (call_desc_ptr, atm_cell_pkptr));

	cell_cnt = (double) ams_atm_cell_count_obtain (&atm_state, atm_cell_pkptr);

	/* Update the End-to-End delay and CDV statistics.							*/
	/* Compute the End-to-End delay for the ATM cell.							*/
	ete_delay_value = (op_sim_time () - op_pk_creation_time_get (atm_cell_pkptr)) / cell_cnt;

	/* Update the statistics data.												*/
	ams_stat_sample_add (&call_desc_ptr->ete_stat_data, ete_delay_value);
		
	/* Obtain the variance value.												*/
	CDV_value = ams_stat_variance_obtain (&call_desc_ptr->ete_stat_data);

	/* Obtain the class index from the call desc.								*/
	class_index = call_desc_ptr->qos_desc.the_class;

	/* Write the statistics.													*/
	op_stat_write (ete_delay_global_shandle, ete_delay_value);
	op_stat_write (ete_delay_qos_shandle [class_index], ete_delay_value);

	op_stat_write (ete_delay_local_shandle, ete_delay_value);
	op_stat_write (ete_delay_qos_local_shandle [class_index], ete_delay_value);

	/* Do not generate CDV statistics for the simulation if it is in			*/
	/* 'compound cell' mode.													*/
	if (atm_state.compound_cell_is_enabled == OPC_FALSE)
		{
		op_stat_write (CDV_global_shandle, CDV_value);
		op_stat_write (CDV_local_shandle, CDV_value);

		op_stat_write (CDV_qos_shandle [class_index], CDV_value);
		op_stat_write (CDV_qos_local_shandle [class_index], CDV_value);
		}

	FOUT;
	}


static void
ams_atm_layer_error (const char* msg0, const char* msg1, const char* msg2)
	{
	/** Print an error message and exit the simulation. **/
	FIN (ams_atm_layer_error (msg0, msg1, msg2));

	op_sim_end ("Error in ATM layer process (ams_atm_layer):",
		msg0, msg1, msg2);

	FOUT;
	}


static void
ams_atm_layer_pk_stats_update_endsim (void * PRG_ARG_UNUSED (dummy_state), int PRG_ARG_UNUSED (dummy_code))
	{
	/** This procedure is scheduled for the end of simulation for the 	 **/
	/** purpose of providing a background utilization stat update if 	 **/
	/** needed. 														 **/
	/** This assumes background utilization tracer packets only 		 **/
	/** traverse PVCs which will always be open at the end of simulation.**/
	FIN (ams_atm_layer_pk_stats_update_endsim (dummy_state, dummy_code));

	/* Update the ATM VC stats on End Sim	*/
	ams_atm_vc_pk_stats_update_endsim (&atm_state);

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
	void ams_atm_layer_v3 (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_ams_atm_layer_v3_init (int * init_block_ptr);
	void _op_ams_atm_layer_v3_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_ams_atm_layer_v3_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_ams_atm_layer_v3_alloc (VosT_Obtype, int);
	void _op_ams_atm_layer_v3_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
ams_atm_layer_v3 (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (ams_atm_layer_v3 ());

		{
		/* Temporary Variables */
		int				class_index;
		Packet*			user_data_pkptr;
		Packet*			atm_cell_pkptr;
		int				cell_count;
		int				vci_value;
		int				vpi_value;
		int				port_value;
		Ici*			vc_handle_ptr;
		int             aal_type;       
		Packet*         bgutil_pkptr;  
		
		/* vjeya: added on 11/22/99			*/
		int				out_stream_index;
		int 			payload_type = AMSC_ATM_PAYLOAD_TYPE_SIGNAL;
		Evhandle		evh;
		
		AtmT_Call_Desc*	call_desc_ptr;
		AtmT_Port_Desc*	pdesc_ptr;
		AtmT_VP_Desc*	vp_ptr;
		AtmT_VC_Desc*	vc_ptr;
		
		AtmT_Connection_Handle				atm_connection_handle = AMSC_CONN_HANDLE_NIL;
		AtmT_Conn_Stat_Handles* 			per_vc_stat_handles_ptr = OPC_NIL;
		AtmT_Conn_Status					conn_status = AtmC_Conn_Status_Unset;
		
		AmsT_Event_Info*	event_ptr;
		int					stored_event_flag;
		
		/* Event variables. */
		int		intrpt_type;
		Objid	intrpt_source;
		int		intrpt_code;
		int		intrpt_strm;
		Ici*	intrpt_ici;
		
		/* Registry variables. */
		Prohandle		own_prohandle;
		char			proc_model_name [128];
		
		
		AtmT_Cell_Header_Fields*	atm_cell_fd_ptr;
		/* End of Temporary Variables */


		FSM_ENTER ("ams_atm_layer_v3")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "init", "ams_atm_layer_v3 [init enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_layer_v3 [init enter execs]", state0_enter_exec)
				{
				/* This state initializes the ATM process by reading	*/
				/* the attribute values, allocating and initializing	*/
				/* the required data structures, and obtaining other	*/
				/* values needed for proper operation of the ATM		*/
				/* process.												*/
				
				/* Initialize ATM state data structures. */
				ams_atm_state_init ();
				
				/* Initialize other state variables.	*/
				ams_atm_layer_mod_sv_init ();
				
				/* Obtain and send out neighbor information. */
				nbr_data_ptr = ams_neighbor_data_build ();
				ams_neighbor_notify_data (nbr_data_ptr, AMSC_MTYPE_ATM_LAYER, &atm_state);
				
				/* Initialize the list that may be used to store 	*/
				/* event information, in the case that events occur	*/
				/* prior to the completion of the neighbor notify.	*/
				op_prg_list_init (&stored_event_list);
				stored_event_pending = OPC_FALSE;
				
				/* Initialize CLR statistics. */
				ams_atm_CLR_stats_init ();
				
				/* Register global statistic handle for ETE delay	*/
				/* statistic.										*/
				ete_delay_global_shandle = op_stat_reg (AMSC_ATM_ETE_GLOBAL_NAME,
							OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
								
				/* Obtain the local statistic handle for ete delay.	*/
				ete_delay_local_shandle = op_stat_reg (AMSC_ATM_ETE_LOCAL_NAME,
							OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				
				/* Obtain a global statistic handle for CDV statistic. */
				CDV_global_shandle = op_stat_reg (AMSC_ATM_CDV_GLOBAL_NAME, 
							OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
							
				/* Obtain the local statistic for CDV statistic.	*/
				CDV_local_shandle = op_stat_reg (AMSC_ATM_CDV_LOCAL_NAME, 
							OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				
				/* Loop trough the QoS classes toinitialize the		*/
				/* global stat  variables.							*/
				for (class_index = 0; class_index < AMSC_QOS_CLASS_COUNT; class_index++)
					{
					/* Obtain a global statistic handle for ETE		*/
					/* delay statistic.								*/
					ete_delay_qos_shandle [class_index] = op_stat_reg (ams_atm_ETE_global_stat_name [class_index],
							OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
								
					/* Obtain a local statistic handles for			*/
					/* different QoS ete delay.						*/
					ete_delay_qos_local_shandle [class_index] = op_stat_reg (ams_atm_ETE_local_stat_name [class_index],
							OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
									
					/* Obtain a global statistic handle for CDV		*/
					/* delay statistic.								*/
					CDV_qos_shandle [class_index] = op_stat_reg (ams_atm_CDV_global_stat_name [class_index],
							OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
									
					/* Obtain the local statistic handles for		*/
					/* different QoS CDV.							*/
					CDV_qos_local_shandle [class_index] = op_stat_reg (ams_atm_CDV_local_stat_name [class_index],
							OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
					}
				
				/* Set a static flag indicating if there is any routed	*/
				/* background utilization in this simulation.			*/
				if (oms_basetraf_set_bgutil_for_demands())
					{
					do_bgutil = OPC_TRUE; 
				
					/* Schedule a procedure which will be called for this process at the 		*/
					/* end of simulation to update background utilization statistics if needed.	*/
					op_intrpt_schedule_call (OPC_INTRPT_SCHED_CALL_ENDSIM, 0, 
						ams_atm_layer_pk_stats_update_endsim, OPC_NIL);
					}
				else
					{
					do_bgutil = OPC_FALSE; 
					}
				
				/* Prepare variables required for process registration */
				
				/* Obtain the node's objid. */
				own_node_objid = op_topo_parent (my_id);
				
				/* Obtain the process's prohandle. 	*/
				own_prohandle = op_pro_self ();
				 
				/* Obtain the name of the process.  It is the "process model" attribute of the module. */
				op_ima_obj_attr_get (my_id, "process model", proc_model_name);
				
				/* Register the process in the model-wide registry. */
				own_process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register (own_node_objid,
					my_id, own_prohandle, proc_model_name);
				
				/* Register the protocol attribute, ATM state, and handle to 	*/
				/* the ATM address table in the process registry.				*/
				/* The address table handle may be use by traffic generator to 	*/
				/* determine ATM address of traffic destination station.		*/ 
				oms_pr_attr_set (own_process_record_handle, 
					"protocol",  		OMSC_PR_STRING, AMSC_MOD_PROTO_ATM_LAYER,
					"atm_state", 		OMSC_PR_POINTER, &atm_state,
					"address table",	OMSC_PR_POINTER, oms_addr_handle,
					OPC_NIL);
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (init) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "init", "ams_atm_layer_v3 [init exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_layer_v3 [init exit execs]", state0_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (init) transition processing **/
			FSM_TRANSIT_FORCE (5, state5_enter_exec, ;, "default", "", "init", "notif", "tr_17", "ams_atm_layer_v3 [init -> notif : default / ]")
				/*---------------------------------------------------------*/



			/** state (wait) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "wait", state1_enter_exec, "ams_atm_layer_v3 [wait enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"ams_atm_layer_v3")


			/** state (wait) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "wait", "ams_atm_layer_v3 [wait exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_layer_v3 [wait exit execs]", state1_exit_exec)
				{
				/* This process was just woken up to handle an event. 	*/
				/* There are several possible scenerios:					*/
				/* 1. The event is a standard interrupt, and this event is	*/
				/*		to be handled directly since no stored events are	*/
				/* 		pending.											*/
				/* 2. The event is a self interrupt, and is a notification	*/
				/* 		that there is a stored event that is to be handled.	*/
				/* 3. The event is a standard interrupt, but this event is 	*/
				/* 		to be stored, since other stored events are pending.*/
				
				/* Use the size of the stored event list as a quick check	*/
				/* to verify if this might be a stored event interrupt or	*/
				/* an actual direct event.									*/
				stored_event_flag = OPC_FALSE;
				if (stored_event_pending == OPC_FALSE)
					{
					/* This is a direct event.  Obtain the interrupt info.	*/
					/* This is case 1 described above.						*/
					intrpt_type 	= op_intrpt_type ();
					intrpt_source	= op_intrpt_source ();
					if (intrpt_type == OPC_INTRPT_STRM)
						intrpt_strm  = op_intrpt_strm ();
					else intrpt_code = op_intrpt_code ();
					intrpt_ici 		= op_intrpt_ici ();
					} 
				else
					{
					/* There is at least one stored event to be handled.	*/
					/* Determine if this is a stored event notification		*/
					/* (case 2) or an event that needs to be stored until	*/
					/* the previously stored events are handled (case 3).	*/
					intrpt_type = op_intrpt_type ();
					if ((intrpt_type == OPC_INTRPT_SELF) &&
						(op_intrpt_code () == AMSC_ATM_STORED_EVENT))
						{
				        /* This is a stored event notification (case 2).	*/
						/* Issue debug statement if required.				*/
						if (LTRACE_ACTIVE)
							{
				            op_prg_odb_print_major (pid_string, 
								"Executing event from the stored-event list.", OPC_NIL);
							}
				
						/* Obtain the event from the stored event list.		*/
						event_ptr = (AmsT_Event_Info*) op_prg_list_remove (&stored_event_list, OPC_LISTPOS_HEAD);
						
						/* Extract the event information. */
						intrpt_type 	= event_ptr->intrpt_type;
						intrpt_source 	= event_ptr->intrpt_source;
						intrpt_strm 	= event_ptr->intrpt_strm;
						intrpt_code 	= event_ptr->intrpt_code;	
						intrpt_ici 		= event_ptr->intrpt_ici;
				
						/* Deallocate the event data structure. */
						op_prg_mem_free (event_ptr);
				
						/* If there are more pending stored events, schedule	*/
						/* a self interrupt to signal the next event.			*/
						if (op_prg_list_size (&stored_event_list) > 0)
							{
							/* Schedule the next stored event interrupt. */
							op_intrpt_schedule_self (op_sim_time (), AMSC_ATM_STORED_EVENT);
							}
						else
							{
							/* There are no more stored events. */
							stored_event_pending = OPC_FALSE;
							}
						}
					else
						{
						/* The event must be stored (case 3). Call the 		*/
						/* procedure that stores the event information.		*/
						ams_event_store (&stored_event_list);
				        stored_event_flag = OPC_TRUE;
						intrpt_source = OPC_OBJID_INVALID;
				
						/* Issue debug statement if required.				*/
						if (LTRACE_ACTIVE)
							{
				            op_prg_odb_print_major (pid_string, 
								"Storing event for later execution.", OPC_NIL);
							}
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (wait) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_layer_v3 [wait trans conditions]", state1_trans_conds)
			FSM_INIT_COND (AAL_INTRPT)
			FSM_TEST_COND (MGMT_CELL)
			FSM_TEST_COND (TLX_CELL)
			FSM_TEST_COND (MGMT_INTRPT)
			FSM_TEST_COND (AAL_CELL)
			FSM_TEST_COND (EVENT_STORED)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("wait")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "AAL_INTRPT", "", "wait", "AAL int", "tr_18", "ams_atm_layer_v3 [wait -> AAL int : AAL_INTRPT / ]")
				FSM_CASE_TRANSIT (1, 3, state3_enter_exec, ;, "MGMT_CELL", "", "wait", "from mgmt", "tr_27", "ams_atm_layer_v3 [wait -> from mgmt : MGMT_CELL / ]")
				FSM_CASE_TRANSIT (2, 4, state4_enter_exec, ;, "TLX_CELL", "", "wait", "to AAL", "tr_42", "ams_atm_layer_v3 [wait -> to AAL : TLX_CELL / ]")
				FSM_CASE_TRANSIT (3, 6, state6_enter_exec, ;, "MGMT_INTRPT", "", "wait", "MGMT int", "tr_54", "ams_atm_layer_v3 [wait -> MGMT int : MGMT_INTRPT / ]")
				FSM_CASE_TRANSIT (4, 7, state7_enter_exec, ;, "AAL_CELL", "", "wait", "from AAL", "tr_56", "ams_atm_layer_v3 [wait -> from AAL : AAL_CELL / ]")
				FSM_CASE_TRANSIT (5, 1, state1_enter_exec, ;, "EVENT_STORED", "", "wait", "wait", "tr_58", "ams_atm_layer_v3 [wait -> wait : EVENT_STORED / ]")
				FSM_CASE_TRANSIT (6, 1, state1_enter_exec, ;, "default", "", "wait", "wait", "tr_98", "ams_atm_layer_v3 [wait -> wait : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (AAL int) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "AAL int", state2_enter_exec, "ams_atm_layer_v3 [AAL int enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_layer_v3 [AAL int enter execs]", state2_enter_exec)
				{
				/* Forward request/indication to ATM MGMT module. */
				op_ici_install (intrpt_ici);
				
				if (LTRACE_ACTIVE)
					{
				    op_prg_odb_print_major (pid_string, 
						"Received INTERFACE signal from AAL module.", 
						"Forwarding INTERFACE signal to ATM Management module.", OPC_NIL);
					}
				
				op_intrpt_force_remote (intrpt_code, mgmt_module_id);
												  
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (AAL int) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "AAL int", "ams_atm_layer_v3 [AAL int exit execs]")


			/** state (AAL int) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "AAL int", "wait", "tr_19", "ams_atm_layer_v3 [AAL int -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (from mgmt) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "from mgmt", state3_enter_exec, "ams_atm_layer_v3 [from mgmt enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_layer_v3 [from mgmt enter execs]", state3_enter_exec)
				{
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_major (pid_string, 
						"Received CELL from ATM Management module.", 
						"Forwarding to ATM Switch module.", OPC_NIL);
					}
				
				/* Since the cell is from the ATM MGMT module, 		*/
				/* the cell is ready to be transported to the ATM	*/
				/* SWITCH module.									*/
				atm_cell_pkptr = op_pk_get (intrpt_strm);
				if (atm_cell_pkptr == OPC_NIL)
					ams_atm_layer_error ("Unable to get cell from MGMT module.", OPC_NIL, OPC_NIL);
				op_pk_send (atm_cell_pkptr, switch_array [0].to_sw_stream_index);
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (from mgmt) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "from mgmt", "ams_atm_layer_v3 [from mgmt exit execs]")


			/** state (from mgmt) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "from mgmt", "wait", "tr_29", "ams_atm_layer_v3 [from mgmt -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (to AAL) enter executives **/
			FSM_STATE_ENTER_FORCED (4, "to AAL", state4_enter_exec, "ams_atm_layer_v3 [to AAL enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_layer_v3 [to AAL enter execs]", state4_enter_exec)
				{
				if (LTRACE_ACTIVE)
					{
				    op_prg_odb_print_major (pid_string, "Received CELL from ATM Translation module.", 
							"Forwarding CELL to AAL module.", OPC_NIL);
					}
				
				atm_cell_pkptr = op_pk_get (intrpt_strm);
				if (atm_cell_pkptr == OPC_NIL)
					ams_atm_layer_error ("Unable to get cell from ATM translation module.", OPC_NIL, OPC_NIL);
				
				/* Obtain the VPI and VCI from the cell.			*/
				op_pk_nfd_access (atm_cell_pkptr, "header fields", &atm_cell_fd_ptr);
				
				vpi_value	= atm_cell_fd_ptr->VPI;
				vci_value	= atm_cell_fd_ptr->VCI;
				port_value	= atm_cell_fd_ptr->port;
				payload_type = atm_cell_fd_ptr->PT;
				
				/* Obtain the VP and VC state pointers.			*/
				pdesc_ptr = &atm_state.port_data.port_array [port_value];
				vp_ptr = &pdesc_ptr->vp_data.vp_array [vpi_value];
				vc_ptr = vp_ptr->vc_array [vci_value];
				
				/*Get the atm connection handle for this port/vp/vc combination	*/
				atm_connection_handle = vc_ptr->connection_handle;
				
				if (atm_connection_handle == AMSC_CONN_HANDLE_NIL)
					{
					/* Unable to accept cell as data has been received before	*/
					/* the connection could be setup. This is indicated by the	*/
					/* fact that the connection handle is NIL for this specific */
					/* port/VPI/VCI combination.								*/
					op_pk_destroy (atm_cell_pkptr);
					}
				else
					{
					/* Obtain the pointer to data structure containing statistics handles */
					ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_STAT_HANDLES, &per_vc_stat_handles_ptr);
				
					/* No Delay calculations for the control channels.	*/
					if (!AMSC_CONTROL_CHANNEL_DATA(vpi_value,vci_value))
						{
						/* Update the End-to-End Delay and Cell Delay	*/
						/* Variation (CDV) statistics.					*/
						ams_atm_layer_ETE_stats_update (vc_ptr->call_desc_ptr, atm_cell_pkptr);
				    	
						/* Update the Cell Loss Ratio statistics.		*/
						ams_atm_CLR_stats_accept_update (vc_ptr->call_desc_ptr->qos_desc.the_class);
				
						/* Update the ATM VC throughput and utilization statistics	*/
						ams_atm_vc_throughput_util_stats_write (port_value, my_id, &atm_state, do_bgutil, vc_ptr->call_desc_ptr, 
							atm_cell_pkptr, atm_connection_handle);
						}
				
					/* Obtain the payload and hand it up to the AAL. 	*/
					if (op_pk_nfd_get (atm_cell_pkptr, "payload", &user_data_pkptr) == OPC_COMPCODE_FAILURE)
						ams_atm_layer_error ("Unable to get payload from cell.", OPC_NIL, OPC_NIL);
				
					/* Create an interface ICI to accompany the	*/
					/* data to AAL.								*/
					if (to_aal_conn_iciptr == OPC_NIL)
						{
						to_aal_conn_iciptr = op_ici_create (AMSC_CONN_ICI);
				
						/* Set the primitive and the conn handle in	*/
						/* the ICI.									*/
						op_ici_attr_set (to_aal_conn_iciptr, "primitive", AMSC_AA_DATA_Ind);
						}
					
					/* Set the connection handle in the ICI		*/
					op_ici_attr_set (to_aal_conn_iciptr, "atm conn handle", atm_connection_handle);
					
					/* The cell is destined for this local node.*/	
					/* Install the AAL handle.                  */
					op_ici_install (to_aal_conn_iciptr);
					
					/* Send the cell up to the AAL.             */
					op_pk_send_forced (user_data_pkptr, to_aal_stream_index);
				
					/* Destroy the cell. */
					op_pk_destroy (atm_cell_pkptr);
					}
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** state (to AAL) exit executives **/
			FSM_STATE_EXIT_FORCED (4, "to AAL", "ams_atm_layer_v3 [to AAL exit execs]")


			/** state (to AAL) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "to AAL", "wait", "tr_44", "ams_atm_layer_v3 [to AAL -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (notif) enter executives **/
			FSM_STATE_ENTER_UNFORCED (5, "notif", state5_enter_exec, "ams_atm_layer_v3 [notif enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_layer_v3 [notif enter execs]", state5_enter_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (11,"ams_atm_layer_v3")


			/** state (notif) exit executives **/
			FSM_STATE_EXIT_UNFORCED (5, "notif", "ams_atm_layer_v3 [notif exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_layer_v3 [notif exit execs]", state5_exit_exec)
				{
				/* Resolve the ATM address if it has not been done already	*/
				if (atm_address_resolved == OPC_FALSE)
					{
					int tmp_address;
					
					/* Determine the assigned ATM Address which will be used for address resolution */
					/* Note this is not the ATM address as there may be static assignments in 		*/
					/* the network which might conflict with this node's address.					*/
					op_ima_obj_attr_get (atm_state.atm_params_child_objid, "Address", &tmp_address);
				
					/* Perform auto-addressing for the ATM address. Apart from dynamically addressing */
					/* the address resolution function also detects duplicate static assignments. 	  */
					oms_aa_address_resolve (oms_addr_handle, atm_state.atm_params_child_objid, &tmp_address);
				
					/* Indicate that the address has been resovled		*/
					atm_address_resolved = OPC_TRUE;
					}
				
				/* Determine the interrupt type and interrupt code */
				intrpt_type = op_intrpt_type ();
				intrpt_code = op_intrpt_code ();
				
				/* Handle the incoming interrupts. Neighbor notification interrupts are processed*/
				/* immediately and other interrupts are stored in a list to be processed later.	 */
				ams_atm_layer_interrupt_steer (intrpt_type, intrpt_code);
				}
				FSM_PROFILE_SECTION_OUT (state5_exit_exec)


			/** state (notif) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_layer_v3 [notif trans conditions]", state5_trans_conds)
			FSM_INIT_COND (NOTIFY_COMPLETE)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("notif")
			FSM_PROFILE_SECTION_OUT (state5_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 8, state8_enter_exec, ;, "NOTIFY_COMPLETE", "", "notif", "reg", "tr_92", "ams_atm_layer_v3 [notif -> reg : NOTIFY_COMPLETE / ]")
				FSM_CASE_TRANSIT (1, 5, state5_enter_exec, ;, "default", "", "notif", "notif", "tr_53", "ams_atm_layer_v3 [notif -> notif : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (MGMT int) enter executives **/
			FSM_STATE_ENTER_FORCED (6, "MGMT int", state6_enter_exec, "ams_atm_layer_v3 [MGMT int enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_layer_v3 [MGMT int enter execs]", state6_enter_exec)
				{
				/* Forward request/indication to the intended AAL  module. */
				op_ici_install (intrpt_ici);
				
				if (LTRACE_ACTIVE)
					{
				    op_prg_odb_print_major (pid_string, 
						"Received INTERFACE signal from ATM Management module.", 
						"Forwarding INTERFACE signal to AAL module.", OPC_NIL);
					}
				
				evh = op_intrpt_schedule_remote (op_sim_time (), intrpt_code, aal_module_id);
				if (op_ev_valid (evh) == OPC_FALSE)
					ams_atm_layer_error ("Unable to schedule remote interrupt to forward",
						"INTERFACE signal to AAL module.", OPC_NIL);
				}
				FSM_PROFILE_SECTION_OUT (state6_enter_exec)

			/** state (MGMT int) exit executives **/
			FSM_STATE_EXIT_FORCED (6, "MGMT int", "ams_atm_layer_v3 [MGMT int exit execs]")


			/** state (MGMT int) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "MGMT int", "wait", "tr_55", "ams_atm_layer_v3 [MGMT int -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (from AAL) enter executives **/
			FSM_STATE_ENTER_FORCED (7, "from AAL", state7_enter_exec, "ams_atm_layer_v3 [from AAL enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_layer_v3 [from AAL enter execs]", state7_enter_exec)
				{
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_major (pid_string, "Received CELL from an AAL module.", 
						"Forwarding to ATM Switch module.", OPC_NIL);
					}
				
				/* Obtain the connection handle 						*/
				op_ici_attr_get (intrpt_ici, "atm conn handle", &atm_connection_handle);
				
				/* Obtain the payload type 								*/
				op_ici_attr_get (intrpt_ici, "payload type", &payload_type);
				
				/* The cell is from an AAL module.  Encapsulate and		*/
				/* then forward to the ATM Switch module. Obtain the	*/
				/* ICI that identifies the VC.							*/
				ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_VC_HANDLE_ICIPTR,
										&vc_handle_ptr);
				
				/* Get the AAL type from the connection handle.			*/
				ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_AAL_TYPE, &aal_type);
				
				/* Check for the validity of the connection				*/
				ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_CONN_STATUS, &conn_status);
				
				ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_STAT_HANDLES, &per_vc_stat_handles_ptr);
				
				/* Get the user data from stream.						*/
				user_data_pkptr = op_pk_get (intrpt_strm);
				if (user_data_pkptr == OPC_NIL)
					{
					ams_atm_layer_error ("Unable to get user data from input stream.", OPC_NIL, OPC_NIL);
					}
				else if (conn_status == AtmC_Conn_Status_Established)
					{
					/* Obtain the VPI and VCI values and from them, the	*/
					/* vp state and vc state pointers.					*/
					if (op_ici_attr_get (vc_handle_ptr, "call desc pointer",  &call_desc_ptr) == OPC_COMPCODE_FAILURE)
						ams_atm_layer_error ("Unable to get call description pointer from ICI.", OPC_NIL, OPC_NIL);
				
					if (LTRACE_ACTIVE)
						ams_atm_call_print (call_desc_ptr);
				
					/* If this the is the source node, then obtain the	*/
					/* port, VPI, and VCI values to the destination 	*/
					/* node.  If this is the destination node, use 		*/
					/* those to the source.								*/
				
					/* Control messages are not addressed to specific	*/
					/* destinations. They are to be delivered to the 	*/
					/* neighbors on specific ports.						*/
					if ((call_desc_ptr->dest_atm_addr != atm_state.atm_address)||
						(call_desc_ptr->dest_atm_addr == AMSC_ATM_DEST_NEIGHBOR))
						{	
						/* This node is the source (calling) node.  	*/
						/* Send the cell to the destination (called) 	*/
						/* node.										*/
						port_value = call_desc_ptr->to_dest_port;
						vpi_value  = call_desc_ptr->to_dest_vpi;
						vci_value  = call_desc_ptr->to_dest_vci; 
						}
					else
						{
						/* This node is the destination (called) node. 	*/
						/* Send the cell to the source (calling) node.	*/
						port_value = call_desc_ptr->to_src_port;
						vpi_value  = call_desc_ptr->to_src_vpi;
						vci_value  = call_desc_ptr->to_src_vci; 
						}
				
					/* Make sure that the call is an active one.		*/
					/* Otherwise discard the packet.					*/
					if (port_value == AMSC_ATM_PORT_UNSET || vpi_value == AMSC_ATM_VPI_UNSET || vci_value == AMSC_ATM_VCI_UNSET)
						{
						op_pk_destroy (user_data_pkptr);
						}
					else
						{
						/* Ensure that the VPI is not the control VP. If it		*/
						/* is there won't be any VC descriptions maintained 	*/
						/* and do not attempt to get it.						*/
						if (!AMSC_CONTROL_CHANNEL_DATA(vpi_value,vci_value))
							{
							pdesc_ptr = &atm_state.port_data.port_array [port_value];
						
							if (&pdesc_ptr->vp_data.vp_array[vpi_value] == OPC_NIL)
								op_prg_odb_print_major ("atm_layer: from AAL vp_ptr == OPC_NIL", OPC_NIL);
						
							vp_ptr = &pdesc_ptr->vp_data.vp_array [vpi_value];
							vc_ptr = vp_ptr->vc_array [vci_value];
					
							if (vc_ptr == OPC_NIL)
								op_prg_odb_print_major ("atm_layer: from AAL: vc_ptr== OPC_NIL", OPC_NIL);
							}
				
						/* Determine how many cells	the user data would require.*/
						/* Due to an optimization feature, it is permissible to	*/
						/* install more than one cell's	payload into a cell,	*/
						/* modeling a set of cells as one compound cell.		*/
				
						/* Check whether the packet contains a bgutil tracer. 	*/
						if (op_pk_encap_flag_is_set (user_data_pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX))
							{
							/* Access the encapsulated bgutil tracer packet.	*/
							op_pk_encap_pk_access (user_data_pkptr, "bgutil_tracer", &bgutil_pkptr);
							
							if (bgutil_pkptr != OPC_NIL)
								{
								/* Add ATM overhead and segment packets if		*/
								/* necessary. 									*/
								oms_bgutil_segmentation_info_update (bgutil_pkptr, OPC_NIL, 
									OmsC_Tracer_ATM, OMSC_BGUTIL_OVERHEAD_ATM, OMSC_BGUTIL_SEGMENT_ATM , 
									0.0, ams_atm_bgutil_tracer_segment_func, OPC_FALSE, &aal_type); 
								}
							}
						
						
						/* Compute the virtual compound cell count for the cell	*/
						/* if the 'compound cell' efficiency mode is enabled.	*/
						if (atm_state.compound_cell_is_enabled == OPC_TRUE)
							{
							/* Compute the cell count, which could be greater	*/
							/* than one if the AAL did not segment the data		*/
							/* into 48 byte segments.							*/
							cell_count = (int) (op_pk_total_size_get (user_data_pkptr) + 
								AMSC_ATM_CELL_DATA_SIZE - 1) / AMSC_ATM_CELL_DATA_SIZE;
							}
						else
							{
							/* The simulation is in 'simple cell' mode.  The	*/
							/* cell count must be 1.							*/
							cell_count = 1;
							}
				
						/* Create an ATM cell to encapsulate the data.		*/
						atm_cell_pkptr = op_pk_create_fmt (AMSC_ATM_PKF_CELL);
						if (atm_cell_pkptr == OPC_NIL)
							ams_atm_layer_error ("Unable to create ATM cell.", OPC_NIL, OPC_NIL);
				
						/* Insert the user data into the cell.				*/
						op_pk_nfd_set (atm_cell_pkptr, "payload", user_data_pkptr);
				
						/*	Create fields data structure that carries 	*/
						/*	information for VPI, VCI and port etc.		*/
						atm_cell_fd_ptr = ams_atm_cell_fdstruct_create ();
				
						/* Set the VPI/VCI and port values in the cell.		*/
						atm_cell_fd_ptr->VPI 	  = vpi_value; 
						atm_cell_fd_ptr->VCI	  = vci_value;
						atm_cell_fd_ptr->port	  = port_value;
						atm_cell_fd_ptr->PT		  = payload_type;
						atm_cell_fd_ptr->call_ref = call_desc_ptr->call_ref;
						
						op_pk_nfd_set (atm_cell_pkptr, "header fields", atm_cell_fd_ptr, ams_atm_cell_fdstruct_copy, 
							ams_atm_cell_fdstruct_destroy, sizeof (AtmT_Cell_Header_Fields));
				
						/* Set the total size of the cell, if it is a 		*/
						/* compound	 cell.  A compound cell is one that has */
						/* more than one cell's payload contained in it.	*/
						if (cell_count > 1)
							if (op_pk_total_size_set (atm_cell_pkptr, AMSC_ATM_CELL_SIZE * cell_count) == OPC_COMPCODE_FAILURE)
								ams_atm_layer_error ("Unable to set total size of ATM cell.", OPC_NIL, OPC_NIL);
				
						/* No stats to be written out for control channels	*/
						if (!AMSC_CONTROL_CHANNEL_DATA(vpi_value,vci_value))
							{
							/* Update the CLR statistics.					*/
					 		ams_atm_CLR_stats_sent_update (call_desc_ptr->qos_desc.the_class, atm_cell_pkptr, call_desc_ptr->call_ref);
				
							/* Update the ATM VC Load statistics.			*/
							ams_atm_vc_load_stat_write (&atm_state, my_id, do_bgutil, call_desc_ptr, atm_cell_pkptr, atm_connection_handle, port_value);
				            }
				
						/* Forward it on to the ATM switch module. 			*/
						out_stream_index = ams_atm_layer_out_stream_obtain ();
						op_pk_send (atm_cell_pkptr, out_stream_index);
						}
					}
				else
					{
					if (LTRACE_ACTIVE)
				    	{
				    	op_prg_odb_print_major (pid_string, "Received CELL from a non-existent ATM connection.",
				       	 "Discarding packet.", OPC_NIL);
				    	}
				 
				    /* Destroy the packet since it is from a destroyed		*/
					/* process.												*/
				    op_pk_destroy (user_data_pkptr);
					}
				}
				FSM_PROFILE_SECTION_OUT (state7_enter_exec)

			/** state (from AAL) exit executives **/
			FSM_STATE_EXIT_FORCED (7, "from AAL", "ams_atm_layer_v3 [from AAL exit execs]")


			/** state (from AAL) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "from AAL", "wait", "tr_57", "ams_atm_layer_v3 [from AAL -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (reg) enter executives **/
			FSM_STATE_ENTER_UNFORCED (8, "reg", state8_enter_exec, "ams_atm_layer_v3 [reg enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_layer_v3 [reg enter execs]", state8_enter_exec)
				{
				if (!op_ev_valid (addr_evh) || 
					(op_ev_valid (addr_evh) && !op_ev_pending (addr_evh)))
					addr_evh = op_intrpt_schedule_self (op_sim_time (), ATM_ADDR_RESOLVE);
				
				}
				FSM_PROFILE_SECTION_OUT (state8_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (17,"ams_atm_layer_v3")


			/** state (reg) exit executives **/
			FSM_STATE_EXIT_UNFORCED (8, "reg", "ams_atm_layer_v3 [reg exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_layer_v3 [reg exit execs]", state8_exit_exec)
				{
				/* Determine the interrupt type and interrupt code */
				intrpt_type = op_intrpt_type ();
				intrpt_code = op_intrpt_code ();
				
				if (ATM_ADDR_RESOLVED)
					{
					/* Determine the assigned ATM Address as the address resolution should be complete */
					op_ima_obj_attr_get_int32 (atm_state.atm_params_child_objid, "Address", &atm_state.atm_address);
				
				
					/* Check if this node is a valid destination. If not set the destination */
					/* status of address handle to be invalid. 								 */
					ams_atm_layer_self_node_dest_status_resolve ();
				
					/* Register the protocol attribute and the address		*/
					/* in the process registry								*/
					oms_pr_attr_set (own_process_record_handle, 
						"atm_address", 	OMSC_PR_INT32, atm_state.atm_address,
						OPC_NIL);
					}
				else
					{
					/* Handle the incoming interrupts if possible else store	*/
					/* the events in a list which will be processed later.		*/
					ams_atm_layer_interrupt_steer (intrpt_type, intrpt_code);
					}
				}
				FSM_PROFILE_SECTION_OUT (state8_exit_exec)


			/** state (reg) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_layer_v3 [reg trans conditions]", state8_trans_conds)
			FSM_INIT_COND (ATM_ADDR_RESOLVED)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("reg")
			FSM_PROFILE_SECTION_OUT (state8_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "ATM_ADDR_RESOLVED", "", "reg", "wait", "tr_104", "ams_atm_layer_v3 [reg -> wait : ATM_ADDR_RESOLVED / ]")
				FSM_CASE_TRANSIT (1, 8, state8_enter_exec, ;, "default", "", "reg", "reg", "tr_96", "ams_atm_layer_v3 [reg -> reg : default / ]")
				}
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"ams_atm_layer_v3")
		}
	}




void
_op_ams_atm_layer_v3_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_ams_atm_layer_v3_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		/* Declarations at top of block.	*/
		char				objid_string [256];
		
		ams_atm_state_print (&atm_state);
		
		/* Display connection information, if requested. */
		if (LTRACE_CONNECT_ACTIVE)
			{
			/* Print information. */
			ams_neighbor_data_print (nbr_data_ptr, ams_neighbor_desc_print_noop);
		
			/* Print neighbor information. */
			ams_objid_convert (mgmt_module_id, objid_string);
			printf ("\nATM Management module object ID: %s\n", objid_string);
			ams_objid_convert (tlx_module_id, objid_string);
			printf ("ATM Translation module object ID: %s\n", objid_string);
			
			ams_atm_switch_list_print (switch_array, &switch_list, switch_count);
			}
		
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_ams_atm_layer_v3_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_ams_atm_layer_v3_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_ams_atm_layer_v3_svar function. */
#undef atm_state
#undef my_address
#undef pid_string
#undef my_id
#undef own_node_objid
#undef atm_address_resolved
#undef oms_addr_handle
#undef atm_address_registered
#undef nbr_data_ptr
#undef stored_event_list
#undef stored_event_pending
#undef aal_module_id
#undef to_aal_conn_iciptr
#undef to_aal_stream_index
#undef from_aal_stream_index
#undef own_process_record_handle
#undef mgmt_module_id
#undef tlx_module_id
#undef switch_list
#undef switch_array
#undef switch_count
#undef notif_evh
#undef addr_evh
#undef ete_delay_local_shandle
#undef ete_delay_global_shandle
#undef CDV_local_shandle
#undef CDV_global_shandle
#undef ete_delay_qos_shandle
#undef ete_delay_qos_local_shandle
#undef CDV_qos_shandle
#undef CDV_qos_local_shandle

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_ams_atm_layer_v3_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_ams_atm_layer_v3_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (ams_atm_layer_v3)",
		sizeof (ams_atm_layer_v3_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_ams_atm_layer_v3_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	ams_atm_layer_v3_state * ptr;
	FIN_MT (_op_ams_atm_layer_v3_alloc (obtype))

	ptr = (ams_atm_layer_v3_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "ams_atm_layer_v3 [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_ams_atm_layer_v3_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	ams_atm_layer_v3_state		*prs_ptr;

	FIN_MT (_op_ams_atm_layer_v3_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (ams_atm_layer_v3_state *)gen_ptr;

	if (strcmp ("atm_state" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_state);
		FOUT
		}
	if (strcmp ("my_address" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_address);
		FOUT
		}
	if (strcmp ("pid_string" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->pid_string);
		FOUT
		}
	if (strcmp ("my_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_id);
		FOUT
		}
	if (strcmp ("own_node_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_node_objid);
		FOUT
		}
	if (strcmp ("atm_address_resolved" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_address_resolved);
		FOUT
		}
	if (strcmp ("oms_addr_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->oms_addr_handle);
		FOUT
		}
	if (strcmp ("atm_address_registered" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_address_registered);
		FOUT
		}
	if (strcmp ("nbr_data_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->nbr_data_ptr);
		FOUT
		}
	if (strcmp ("stored_event_list" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->stored_event_list);
		FOUT
		}
	if (strcmp ("stored_event_pending" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->stored_event_pending);
		FOUT
		}
	if (strcmp ("aal_module_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->aal_module_id);
		FOUT
		}
	if (strcmp ("to_aal_conn_iciptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->to_aal_conn_iciptr);
		FOUT
		}
	if (strcmp ("to_aal_stream_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->to_aal_stream_index);
		FOUT
		}
	if (strcmp ("from_aal_stream_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->from_aal_stream_index);
		FOUT
		}
	if (strcmp ("own_process_record_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_process_record_handle);
		FOUT
		}
	if (strcmp ("mgmt_module_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->mgmt_module_id);
		FOUT
		}
	if (strcmp ("tlx_module_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tlx_module_id);
		FOUT
		}
	if (strcmp ("switch_list" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->switch_list);
		FOUT
		}
	if (strcmp ("switch_array" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->switch_array);
		FOUT
		}
	if (strcmp ("switch_count" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->switch_count);
		FOUT
		}
	if (strcmp ("notif_evh" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->notif_evh);
		FOUT
		}
	if (strcmp ("addr_evh" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->addr_evh);
		FOUT
		}
	if (strcmp ("ete_delay_local_shandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ete_delay_local_shandle);
		FOUT
		}
	if (strcmp ("ete_delay_global_shandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ete_delay_global_shandle);
		FOUT
		}
	if (strcmp ("CDV_local_shandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->CDV_local_shandle);
		FOUT
		}
	if (strcmp ("CDV_global_shandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->CDV_global_shandle);
		FOUT
		}
	if (strcmp ("ete_delay_qos_shandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->ete_delay_qos_shandle);
		FOUT
		}
	if (strcmp ("ete_delay_qos_local_shandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->ete_delay_qos_local_shandle);
		FOUT
		}
	if (strcmp ("CDV_qos_shandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->CDV_qos_shandle);
		FOUT
		}
	if (strcmp ("CDV_qos_local_shandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->CDV_qos_local_shandle);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

