/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_atm_trans_v3.pr.c (56241 bytes, 1587 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Process model C form file: ams_atm_trans_v3.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char ams_atm_trans_v3_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_runsim 7 6B12F4DE 6B12F4DE 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                 ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <ams_interfaces_v2.h>
#include <ams_atm_interfaces_v3.h>
#include <ams_pk_support.h>

/* Defines for transition conditions. */
#define NOTIFY_COMPLETE  	((ams_neighbor_notify_is_complete (nbr_data_ptr) == OPC_TRUE) && \
							 (atm_state_ptr->vp_state_configured == OPC_TRUE))

#define EVENT_STORED		(stored_event_flag == OPC_TRUE)

#define CONTROL_CELL		AMSC_CONTROL_CHANNEL_DATA(vpi_value,vci_value)	

/* Defines for 'if' conditional expressions within states. */
#define LTRACE_ACTIVE		(debug_mode &&									\
							 (op_prg_odb_ltrace_active ("ams") ||			\
							  op_prg_odb_ltrace_active ("ams_atm") ||		\
							  op_prg_odb_ltrace_active ("ams_atm_trans") || \
							  op_prg_odb_ltrace_active ("upc") ||			\
							  op_prg_odb_ltrace_active ("epdppd")))

#define LTRACE_CONNECT_ACTIVE 	(op_prg_odb_ltrace_active ("connect"))

#define NEIGHBOR_NOTIFY		((op_intrpt_type () == OPC_INTRPT_REMOTE) && 	\
							 (op_intrpt_code () == AMSC_NEIGHBOR_NOTIFY))

#define NEIGHBOR_NOTIFY_CHECK		((op_intrpt_type () == OPC_INTRPT_SELF) && \
									 (op_intrpt_code () == AMSC_ATM_NOTIFY_CHECK))

#define END_SIM			(op_intrpt_type () == OPC_INTRPT_ENDSIM)

#define PVC				(traf_contract_ptr->pvc_connection == AmsC_Conn_PVC_True)

#define SVC				(traf_contract_ptr->pvc_connection == AmsC_Conn_PVC_False)

#define UNI				(pdesc_ptr->port_type == AMSC_ATM_UNI_PORT)

#define READ_ATTRS		(ams_atm_trans_attrs_parse ())

/* Static flags for checking if there is any routed		*/
/* background utilization in this simulation.			*/
static Boolean do_bgutil;

/* Cell field variables external declaration. */
AMS_ATM_CELL_FIELD_EXT_DECS

/* Procedure declarations. */
static void			ams_atm_trans_sv_init (void);
static void			ams_atm_trans_nbr_intrpt_proc (AmsT_Neighbor_Data*	ndata_ptr,
						   AmsT_Neighbor_Desc*	ndesc_ptr, void* state_ptr);
static void 		ams_atm_trans_cell_forward (Packet* atm_cell_pkptr,
							AtmT_VP_Desc* vp_ptr, AtmT_VC_Desc* vc_ptr,
							int input_port, int vpi_value, int vci_value);
static Boolean		ams_atm_trans_ingress_egress_sw_determine (AtmT_VC_Desc* input_vc_ptr);
static int			ams_atm_trans_out_stream_obtain (int input_port);
static void			ams_atmtrans_error (const char* msg1, const char* msg2, const char* msg3);
static void			ams_atm_trans_set_input_port_info (Packet* atm_cell_pkptr, 
							int input_port, int vpi_value, int vci_value);
static void			ams_atm_trans_attrs_parse (void);
static void 		ams_atm_trans_upc_params_parse (Objid upc_param_id, AtmT_UPC_Config* upc_config_ptr);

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
	AtmT_ATM_State*	        		atm_state_ptr                                   ;
	char	                   		pid_string [64]                                 ;
	Objid	                  		my_id                                           ;
	AmsT_Neighbor_Data*	    		nbr_data_ptr                                    ;
	List	                   		stored_event_list                               ;
	int	                    		stored_event_pending                            ;
	Objid	                  		layer_module_id                                 ;
	Objid	                  		sw_module_id                                    ;
	int	                    		to_layer_stream_index                           ;
	double	                 		vp_vc_delay                                     ;
	double	                 		vp_delay                                        ;
	List	                   		switch_list                                     ;
	AtmT_Switch_Info*	      		switch_array                                    ;
	int	                    		switch_count                                    ;
	Boolean	                		debug_mode                                      ;
	Boolean	                		log_written                                     ;
	Boolean	                		tag_log_written                                 ;
	AtmT_UPC_Config*	       		cbr_upc_ptr                                     ;
	AtmT_UPC_Config*	       		vbr_upc_ptr                                     ;
	AtmT_UPC_Config*	       		abr_upc_ptr                                     ;
	AtmT_UPC_Config*	       		ubr_upc_ptr                                     ;
	Boolean	                		UPC_function_option                             ;
	} ams_atm_trans_v3_state;

#define atm_state_ptr           		op_sv_ptr->atm_state_ptr
#define pid_string              		op_sv_ptr->pid_string
#define my_id                   		op_sv_ptr->my_id
#define nbr_data_ptr            		op_sv_ptr->nbr_data_ptr
#define stored_event_list       		op_sv_ptr->stored_event_list
#define stored_event_pending    		op_sv_ptr->stored_event_pending
#define layer_module_id         		op_sv_ptr->layer_module_id
#define sw_module_id            		op_sv_ptr->sw_module_id
#define to_layer_stream_index   		op_sv_ptr->to_layer_stream_index
#define vp_vc_delay             		op_sv_ptr->vp_vc_delay
#define vp_delay                		op_sv_ptr->vp_delay
#define switch_list             		op_sv_ptr->switch_list
#define switch_array            		op_sv_ptr->switch_array
#define switch_count            		op_sv_ptr->switch_count
#define debug_mode              		op_sv_ptr->debug_mode
#define log_written             		op_sv_ptr->log_written
#define tag_log_written         		op_sv_ptr->tag_log_written
#define cbr_upc_ptr             		op_sv_ptr->cbr_upc_ptr
#define vbr_upc_ptr             		op_sv_ptr->vbr_upc_ptr
#define abr_upc_ptr             		op_sv_ptr->abr_upc_ptr
#define ubr_upc_ptr             		op_sv_ptr->ubr_upc_ptr
#define UPC_function_option     		op_sv_ptr->UPC_function_option

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	ams_atm_trans_v3_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((ams_atm_trans_v3_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
ams_atm_trans_sv_init ()
	{
	int			my_pro_id;
	
	/** This procedure initializes the state variables used	**/
	/** to keep track of the AMS module object IDs and 		**/
	/** stream indices.										**/
	FIN (ams_atm_trans_sv_init ());
	
	/* Obtain module's object ID. */
	my_id = op_id_self ();
		
	/* Obtain process ID of this ATM process for trace statements. */
	my_pro_id = op_pro_id (op_pro_self ());
	
	/* Set up the display string. */
	sprintf (pid_string, "ams_atm_trans PID (%d)", my_pro_id);
		
	/* Initialize the variables. */
	layer_module_id = OPC_OBJID_NULL;
	sw_module_id 	= OPC_OBJID_NULL;
	to_layer_stream_index = -2;
    op_prg_list_init (&switch_list);
	switch_array = OPC_NIL;
	switch_count = 0;

	/* Initialize the log written flag	*/
	log_written = OPC_FALSE;
	
	/* Note the debug mode. */
	debug_mode = op_sim_debug ();
	
	FOUT;
	}

static void
ams_atm_trans_attrs_parse (void)
	{
	Objid		proc_parms_objid, proc_parms_child_objid;
	Objid		child_id;
	Objid		UPC_function_id;
	Objid		cbr_upc_id, vbr_upc_id;
	Objid		abr_upc_id, ubr_upc_id;
	
	/** Transition Executive to read the attributes	**/
	FIN (ams_atm_trans_attrs_parse (void));
	
	/* Get the Processing Parameters attribute	*/
	op_ima_obj_attr_get (atm_state_ptr->atm_params_child_objid, "Processing Parameters", &proc_parms_objid);
	proc_parms_child_objid = op_topo_child (proc_parms_objid, OPC_OBJTYPE_GENERIC, 0);
	
	/* Obtain the attribute values for the processing	*/
	/* delay for the translation of VPI/VCI and VPI to	*/
	/* outgoing values.									*/
	if (op_ima_obj_attr_get (proc_parms_child_objid, "VC Lookup Delay", &vp_vc_delay) == OPC_COMPCODE_FAILURE ||	
		op_ima_obj_attr_get (proc_parms_child_objid, "VP Lookup Delay", &vp_delay) == OPC_COMPCODE_FAILURE)
		{
		ams_atmtrans_error ("Unable to get VPI/VCI or VPI processing delay",
			"from attribute.", OPC_NIL);	
		}

	/* Obtain the attribute values for UPC */
	if (op_ima_obj_attr_get (atm_state_ptr->atm_params_child_objid, "Policing Parameters", &UPC_function_id) == OPC_COMPCODE_FAILURE)
		ams_atmtrans_error ("Unable to get compound UPC parameter handle from attribute.", OPC_NIL, OPC_NIL);
	
	/* Get UPC configurations for each traffic type */
    child_id = op_topo_child (UPC_function_id, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get (child_id, "CBR traffic", &cbr_upc_id);
	op_ima_obj_attr_get (child_id, "VBR traffic", &vbr_upc_id);
	op_ima_obj_attr_get (child_id, "ABR traffic", &abr_upc_id);
	op_ima_obj_attr_get (child_id, "UBR traffic", &ubr_upc_id);
	op_ima_obj_attr_get (child_id, "UPC function", &UPC_function_option);
	
	/* CBR traffic UPC config */
	child_id = op_topo_child (cbr_upc_id, OPC_OBJTYPE_GENERIC, 0);
	cbr_upc_ptr = (AtmT_UPC_Config*) op_prg_mem_alloc (sizeof(AtmT_UPC_Config));
	ams_atm_trans_upc_params_parse (child_id, cbr_upc_ptr);
		
	/* VBR traffic UPC config */
	child_id = op_topo_child (vbr_upc_id, OPC_OBJTYPE_GENERIC, 0);
	vbr_upc_ptr = (AtmT_UPC_Config*) op_prg_mem_alloc (sizeof(AtmT_UPC_Config));
	ams_atm_trans_upc_params_parse (child_id, vbr_upc_ptr);
		
	/* ABR traffic UPC config */
	child_id = op_topo_child (abr_upc_id, OPC_OBJTYPE_GENERIC, 0);
	abr_upc_ptr = (AtmT_UPC_Config*) op_prg_mem_alloc (sizeof(AtmT_UPC_Config));
	ams_atm_trans_upc_params_parse (child_id, abr_upc_ptr);
		
	/* UBR traffic UPC config */
	child_id = op_topo_child (ubr_upc_id, OPC_OBJTYPE_GENERIC, 0);
	ubr_upc_ptr = (AtmT_UPC_Config*) op_prg_mem_alloc (sizeof(AtmT_UPC_Config));
	ams_atm_trans_upc_params_parse (child_id, ubr_upc_ptr);
	
	FOUT;
	}


static void
ams_atm_trans_upc_params_parse (Objid upc_param_id, AtmT_UPC_Config* upc_config_ptr)
	{
	FIN (ams_atm_trans_upc_params_parse (upc_config_ptr));
	
	op_ima_obj_attr_get (upc_param_id, "UPC Configuration", &upc_config_ptr->upc_config_option);
	op_ima_obj_attr_get (upc_param_id, "UPC Scheme", &upc_config_ptr->upc_scheme);
	op_ima_obj_attr_get (upc_param_id, "UPC Action Bucket 1", &upc_config_ptr->upc_action_bucket1);
	op_ima_obj_attr_get (upc_param_id, "UPC Action Bucket 2", &upc_config_ptr->upc_action_bucket2);
	
	FOUT;
	}
		

static void
ams_atm_trans_nbr_intrpt_proc (AmsT_Neighbor_Data * ndata_ptr, AmsT_Neighbor_Desc * ndesc_ptr, void * PRG_ARG_UNUSED (state_ptr))
	{
	AmsT_Neighbor_Verify_Desc	vdesc;
	int					to_sw_stream_index;
		
	/** This procedure handles a neighbor notification event in an AMS	**/
	/** ATM trans specific manner.  It determines the neighbor's object	**/
	/** ID and type, and verifies that there are a correct number of 	**/
	/** interconnections.												**/
	FIN (ams_atm_trans_nbr_intrpt_proc (ndata_ptr, ndesc_ptr, state_ptr));

	/* Switch based on the AMS type. */
	switch (ndesc_ptr->module_amstype)
		{
		case AMSC_MTYPE_ATM_LAYER:
			{
			/* Build the verify desc data structure. */
			vdesc.mod_id 		= my_id;
			vdesc.nbr_id 		= ndesc_ptr->module_objid;
			vdesc.nbr_id_ptr 	= &layer_module_id;
			vdesc.mod_name 		= "ATM Translation";
			vdesc.nbr_name 		= "ATM Layer";
			vdesc.nbr_type 		= AMSC_MTYPE_ATM_LAYER;
			vdesc.from_nbr_strm_cnt 		= 0;
			vdesc.from_nbr_strm_index_ptr 	= OPC_NIL;
			vdesc.to_nbr_strm_cnt 			= 1;
			vdesc.to_nbr_strm_index_ptr 	= &to_layer_stream_index;

			/* Verify that the neighbor has the correct characteristics. */
			ams_neighbor_verify (&vdesc);

			/* Obtain the ATM state pointer for the neighbor data	*/
			/* temporary data pointer.								*/
			atm_state_ptr = (AtmT_ATM_State*) ndata_ptr->temp_data_ptr;

			/* If the 'compound_cell' efficiency mode is enabled,	*/
			/* the UPC function must be disabled.					*/
			if (atm_state_ptr->compound_cell_is_enabled == OPC_TRUE)
				{
				/* Verify that the UPC function is disabled. */
				if (UPC_function_option != OPC_FALSE)
					{
					/* ODB comment. */
					if (LTRACE_ACTIVE)
						{
						op_prg_odb_print_major (pid_string, 
							"The 'compound cell' efficiency mode requires that the Usage",
							"Parameter Control (UPC) functions be disabled.  Disabling the",
							"UPC functions now.", OPC_NIL);
						}
				
					/* Disable the UPC function. */
					UPC_function_option = OPC_FALSE;
					}
				}

			break;
			}

		case AMSC_MTYPE_ATM_SWITCH:
			{
			/* Build the verify desc data structure. */
			vdesc.mod_id 		= my_id;
			vdesc.nbr_id 		= ndesc_ptr->module_objid;
			vdesc.nbr_id_ptr 	= &sw_module_id;
			vdesc.mod_name 		= "ATM Translation";
			vdesc.nbr_name 		= "ATM Switch";
			vdesc.nbr_type 		= AMSC_MTYPE_ATM_SWITCH;
			vdesc.from_nbr_strm_cnt 		= 0;
			vdesc.from_nbr_strm_index_ptr 	= OPC_NIL;
			vdesc.to_nbr_strm_cnt 			= 1;
			vdesc.to_nbr_strm_index_ptr 	= &to_sw_stream_index;

			/* Verify that the neighbor has the correct characteristics. */
			ams_neighbor_verify (&vdesc);

			/* Add the switch information to the switch list. */
			ams_atm_switch_info_add (&switch_list, sw_module_id, to_sw_stream_index);

			break;
			}

		default:
			{
			/* This is an unexpected neighbor notification.  Issue error message. */
			ams_atmtrans_error ("Received a neighbor notification from a module",
				"of an unexpected type.", OPC_NIL);

			break;
			}
		}

	/* If all of the neighbors have checked in, verify that all of the 	*/
	/* required module types have been located.  If not, then issue		*/
	/* an error message and exit the simulation.						*/
	if (ams_neighbor_notify_is_complete (nbr_data_ptr) == OPC_TRUE)
		{
		if ((layer_module_id == OPC_OBJID_NULL) || 
			(sw_module_id == OPC_OBJID_NULL) ||
			(op_prg_list_size (&switch_list) == 0))
			{
			/* At least one of the required module types is missing. Issue	*/
			/* error message.												*/
			ams_atmtrans_error ("Did not receive neighbor notifications from all",
				"required module types, which are AMSC_MTYPE_ATM_LAYER,",
				"and AMSC_MTYPE_ATM_SWITCH.");
			}

		/* Compact the switch list into a switch array. */
		switch_array = ams_atm_switch_list_compress (&switch_list, &switch_count);
 		}

	FOUT;
	}


static void
ams_atm_trans_cell_forward (Packet * atm_cell_pkptr, AtmT_VP_Desc * vp_ptr, AtmT_VC_Desc * vc_ptr, int input_port, int vpi_value, int vci_value)
	{
	int							out_stream_index;
	double						processing_delay;
	int							pti_value;
	AtmT_Cell_Header_Fields*	atm_cell_fd_ptr;

	/** This procedure determines where the cell should go	**/
	/** and sends it to one of the possible destinations:	**/
	/** to the switch for the next node in the route or to	**/
	/** the ATM Layer module for this node.					**/
	FIN (ams_atm_trans_cell_forward (<args>));

	/* Obtain and save the EFCI state of the cell. This	*/
	/* value will be used subsequently by the switch in	*/
	/* case the feedback schemes are being used for ABR	*/
	/* VC's												*/
	op_pk_nfd_access (atm_cell_pkptr, "header fields", &atm_cell_fd_ptr);
	pti_value = atm_cell_fd_ptr->PT;
	if (pti_value & AMSC_EFCI_SET)
		{
		if (vc_ptr->abr_parms != OPC_NIL)
			{
			/* Save the EFCI state of the cell within	*/
			/* the VC information pointer				*/
			vc_ptr->abr_parms->CI_VC = 1;

			/* ODB comments	*/
			if (LTRACE_ACTIVE)
				{
				op_prg_odb_print_minor ("EFCI bit is set in CELL", 
					"Saving the EFCI status for future use", OPC_NIL);
				}
			}
		}

	/* Determine if the data is destined for here or	*/
	/* for an outgoing VP.								*/
	if (vp_ptr->vp_switched == OPC_TRUE)
		{
		/* This VP is VP-switched only. This means that */
		/* only the VPI value is changed, and the VCI 	*/
		/* value remains the same until the end of the	*/
		/* VPC.											*/
		
		/* The cell is to be forwarded to another ATM	*/
		/* node in the network.							*/
	
		/* ODB comments. */
		if (LTRACE_ACTIVE)
			{
			op_prg_odb_print_minor ("CELL is destined for another node.",
				"Forwarding CELL to next node in route.", OPC_NIL); 
			}
	
	    /* Install the next VPI values and send	to the 	*/
		/* output port.									*/
		atm_cell_fd_ptr->VPI 	= vp_ptr->next_output_vpi;
		atm_cell_fd_ptr->port 	= vp_ptr->next_output_port;
	
		/* Determine which stream index will send the 	*/
		/* cell to the switch.							*/
		out_stream_index = ams_atm_trans_out_stream_obtain (input_port);

		/* Save the input information within the cell	*/
		ams_atm_trans_set_input_port_info(atm_cell_pkptr, input_port, vpi_value, vci_value);
		
		/* Set the processing delay. */
		processing_delay = vp_delay;
		}
	
	else if (vc_ptr->forward_flag == OPC_TRUE) 
		{
		/* This cell is VP/VC switched, which means 	*/
		/* both the VPI and VCI will be changed.		*/
	
		/* ODB comments. */
		if (LTRACE_ACTIVE)
			{
			op_prg_odb_print_minor ("CELL is destined for another node.",
				"Forwarding CELL to next node in route.", OPC_NIL); 
			}
	
	    /* The cell is to be forwarded to another ATM	*/
		/* node in the network.							*/
	    /* Install the next VPI & VCI values and send	*/
		/* to the output port.							*/
		atm_cell_fd_ptr->VPI 	= vc_ptr->next_output_vpi;
		atm_cell_fd_ptr->VCI 	= vc_ptr->next_output_vci;
		atm_cell_fd_ptr->port 	= vc_ptr->next_output_port; 
	
		/* Determine which stream index will send the 	*/
		/* cell to the switch.							*/
		out_stream_index = ams_atm_trans_out_stream_obtain (input_port);

		/* Save the input information within the cell	*/
		ams_atm_trans_set_input_port_info (atm_cell_pkptr, input_port, vpi_value, vci_value);
		
		/* Set the processing delay. */
		processing_delay = vp_vc_delay;
		}
	else
		{
		/* The cell is destined for this node. 				*/
		/* If this is a resource management (RM) cell, the	*/
		/* cell should be forwarded to the switching module	*/
		/* for processing									*/
		if (pti_value & AMSC_ATM_RM)
			{
			/* ODB comments. */
			if (LTRACE_ACTIVE)
				{
				op_prg_odb_print_minor ("CELL is an RM cell",
					"Forwarding CELL to the switching module.", OPC_NIL); 
				}

			/* Determine which stream index will send the 	*/
			/* cell to the switch.							*/
			out_stream_index = ams_atm_trans_out_stream_obtain (input_port);

			/* Save the input information within the cell	*/
			ams_atm_trans_set_input_port_info (atm_cell_pkptr, input_port, vpi_value, vci_value);
			}
		else
			{
			/* ODB comments. */
			if (LTRACE_ACTIVE)
				{
				op_prg_odb_print_minor ("CELL is destined for this node.", 
					"Forwarding CELL to the ATM Layer module.", OPC_NIL); 
				}

			/* Set the output stream so that the cell goes to the	*/
			/* ATM Layer module, which will forward the cell to the	*/
			/* higher layers within the node.						*/	
			out_stream_index = to_layer_stream_index;
			}
	
		/* Set the incoming port value in the cell. */
		atm_cell_fd_ptr->port = input_port;
	
		/* Set the processing delay. */
		processing_delay = vp_vc_delay;
		}
	
	if ((vp_ptr->vp_switched == OPC_TRUE) || (vc_ptr->forward_flag == OPC_TRUE))
		{
		/* Write the throughput and utilization statistics	*/
		if (ams_atm_trans_ingress_egress_sw_determine (vc_ptr) == OPC_TRUE)
			{
			ams_atm_vc_throughput_util_stats_write (input_port, layer_module_id, atm_state_ptr, do_bgutil,
				vc_ptr->call_desc_ptr, atm_cell_pkptr, vc_ptr->connection_handle);
			}
		}
	
	/* Send the cell to the next module, with the specified delay. */
	op_pk_send_delayed (atm_cell_pkptr, out_stream_index, processing_delay);
		
	FOUT;
	}


static Boolean
ams_atm_trans_ingress_egress_sw_determine (AtmT_VC_Desc* input_vc_ptr)
	{
	AtmT_Port_Desc*		pdesc_ptr = OPC_NIL;
	AtmT_VP_Desc*		vp_ptr = OPC_NIL;
	AtmT_VC_Desc*		vc_ptr = OPC_NIL;
	
	/** This function determines if this node is	**/
	/** the ingress or egress switch.				**/
	FIN (ams_atm_trans_ingress_egress_sw_determine (<args>));
	
	pdesc_ptr = &atm_state_ptr->port_data.port_array [input_vc_ptr->next_output_port];
	vp_ptr = &pdesc_ptr->vp_data.vp_array [input_vc_ptr->next_output_vpi];
	vc_ptr = vp_ptr->vc_array [input_vc_ptr->next_output_vci];
	
	if ((input_vc_ptr == OPC_NIL) || (vc_ptr == OPC_NIL) || 
		(input_vc_ptr->call_desc_ptr == OPC_NIL) || (vc_ptr->call_desc_ptr == OPC_NIL))
		{
		FRET (OPC_FALSE);
		}
	
	if (((input_vc_ptr->call_desc_ptr->conn_type == AtmC_Conn_Type_PVC) ||
							(input_vc_ptr->call_desc_ptr->conn_type == AtmC_Conn_Type_PVP)) && 
							((vc_ptr->call_desc_ptr->conn_type == AtmC_Conn_Type_SPVC) ||
							(vc_ptr->call_desc_ptr->conn_type == AtmC_Conn_Type_SPVP)))
		{
		FRET (OPC_TRUE);
		}
	else if (((input_vc_ptr->call_desc_ptr->conn_type == AtmC_Conn_Type_SPVC) ||
							(input_vc_ptr->call_desc_ptr->conn_type == AtmC_Conn_Type_SPVP)) && 
							((vc_ptr->call_desc_ptr->conn_type == AtmC_Conn_Type_PVC) ||
							(vc_ptr->call_desc_ptr->conn_type == AtmC_Conn_Type_PVP)))
		{
		FRET (OPC_TRUE);
		}
	
	FRET (OPC_FALSE);
	}


static void
ams_atm_trans_set_input_port_info (Packet* atm_cell_pkptr, int input_port, int vpi_value, int vci_value)
	{
	AtmT_Cell_Header_Fields*	atm_cell_fd_ptr;

	/** This function sets the input port, VPI and VCI	**/
	/** values within the cell. These values will be	**/
	/** used by the switch process to apply traffic		**/
	/** management rules								**/
	FIN (ams_atm_trans_set_input_port_info ());

	/*	Access the fields data structure from the atm 	*/
	/*	cell so that port, VPI and VCI values can be 	*/
	/*	installed in the packet.						*/
	op_pk_nfd_access (atm_cell_pkptr, "header fields", &atm_cell_fd_ptr);

	/* Install the port value VPI and VCI within the 	*/
	/* cell. These fields will be later stripped by the	*/
	/* switching process after accessing the values		*/
	atm_cell_fd_ptr->input_Port = input_port;
	atm_cell_fd_ptr->input_VPI 	= vpi_value;
	atm_cell_fd_ptr->input_VCI	= vci_value;

	FOUT;
	}


static int
ams_atm_trans_out_stream_obtain (int PRG_ARG_UNUSED (input_port))
	{
	int				out_stream_index;

	/** This procedure returns the out stream index that	**/
	/** will send the cell to the switch.  Currently, this	**/
	/** procedure handles the situation where there is only	**/
	/** one module for the switch.  In a multi-module		**/
	/** switch architecture, this procedure could be		**/
	/** updated to provide an input port to switch input	**/
	/** buffer mapping via streams.							**/
	FIN (ams_atm_trans_out_stream_obtain (input_port));

	/* Obtain the output stream directly from the switch	*/
	/* array state variable.								*/
	out_stream_index = switch_array [0].to_sw_stream_index;

	FRET (out_stream_index);
	}


static void
ams_atmtrans_error (const char * msg0, const char * msg1, const char * msg2)
	{
	/** Print an error message and exit the simulation. **/
	FIN (ams_atmtrans_error (msg0, msg1, msg2));

	op_sim_end ("Error in ATM translation process (ams_atm_trans):",
		msg0, msg1, msg2);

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
	void ams_atm_trans_v3 (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_ams_atm_trans_v3_init (int * init_block_ptr);
	void _op_ams_atm_trans_v3_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_ams_atm_trans_v3_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_ams_atm_trans_v3_alloc (VosT_Obtype, int);
	void _op_ams_atm_trans_v3_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
ams_atm_trans_v3 (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (ams_atm_trans_v3 ());

		{
		/* Temporary Variables */
		Packet*						atm_cell_pkptr;
		int							payload_type;
		int							vci_value;
		int							vpi_value;
		int							port_value;
		char						msg_string [256];
		Boolean						stored_event_flag;
		AmsT_Event_Info*			event_ptr;
		AtmT_Port_Desc*				pdesc_ptr;
		AtmT_VP_Desc*				vp_ptr;
		AtmT_VC_Desc*				vc_ptr;
		int							intrpt_strm;
		int							upc_status;
		Evhandle					evh;
		AtmT_Cell_Header_Fields*	atm_cell_pk_fd_ptr;
		AmsT_Traf_Contract*			traf_contract_ptr;
		AtmT_Call_Desc*				call_desc_ptr;
		AtmT_UPC_Config*			upc_ptr;
		int							upc_config_option;
		int							the_class;
		int							call_ref;
		/* End of Temporary Variables */


		FSM_ENTER ("ams_atm_trans_v3")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (INIT) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "INIT", "ams_atm_trans_v3 [INIT enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_trans_v3 [INIT enter execs]", state0_enter_exec)
				{
				/* This state initializes the ATM Translation process 	*/
				/* by reading the attribute values, allocating and 		*/
				/* initializing	the required data structures, and 		*/
				/* obtaining other values needed for proper operation 	*/
				/* of the ATM Translation process.						*/
				
				/* Initialize the state variables. */
				ams_atm_trans_sv_init ();
				
				/* Obtain ATM cell field indices for fastest lookup	*/
				/* possible.										*/
				/*	ams_atm_cell_field_indices_get ();	*/
				
				/* Initialize the stored event list. */
				op_prg_list_init (&stored_event_list);
				stored_event_pending = OPC_FALSE;
				
				/* Obtain and send out neighbor information. */
				nbr_data_ptr = ams_neighbor_data_build ();
				ams_neighbor_notify (nbr_data_ptr, AMSC_MTYPE_ATM_XLATE);
				
				/* Set a static flag indicating if there is any routed	*/
				/* background utilization in this simulation.			*/
				if (oms_basetraf_set_bgutil_for_demands())
					{
					do_bgutil = OPC_TRUE; 
					}
				else
					{
					do_bgutil = OPC_FALSE; 
					}
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (INIT) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "INIT", "ams_atm_trans_v3 [INIT exit execs]")


			/** state (INIT) transition processing **/
			FSM_TRANSIT_FORCE (5, state5_enter_exec, ;, "default", "", "INIT", "config", "tr_17", "ams_atm_trans_v3 [INIT -> config : default / ]")
				/*---------------------------------------------------------*/



			/** state (wait) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "wait", state1_enter_exec, "ams_atm_trans_v3 [wait enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"ams_atm_trans_v3")


			/** state (wait) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "wait", "ams_atm_trans_v3 [wait exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_trans_v3 [wait exit execs]", state1_exit_exec)
				{
				/* This process was just woken up to handle an event. 			*/
				/* There are several possible scenerios:						*/
				/* 1. The event is a standard interrupt, and this event is		*/
				/*		to be handled directly since no stored events are		*/
				/* 		pending.												*/
				/* 2. The event is a self interrupt, and is a notification		*/
				/* 		that there is a stored event that is to be handled.		*/
				/* 3. The event is a standard interrupt, but this event is 		*/
				/* 		to be stored, since other stored events are pending.	*/
				/* 4. It is an END of SIMULATION interrupt. Run final report	*/
				/* 		for the link utilization feature.						*/
				
				
				/* Use the size of the stored event list as a quick check	*/
				/* to verify if this might be a stored event interrupt or	*/
				/* an actual direct event.									*/
				stored_event_flag = OPC_FALSE;
				if (stored_event_pending == OPC_FALSE)
					{
					/* This is a direct event.  Obtain the interrupt info.	*/
					/* We only use the stream: not type, source, or code.	*/
					/* This is case 1 described above.						*/
					if (op_intrpt_type () == OPC_INTRPT_STRM)
						intrpt_strm  = op_intrpt_strm ();
					} 
				else
					{
					/* There is at least one stored event to be handled.	*/
					/* Determine if this is a stored event notification		*/
					/* (case 2) or an event that needs to be stored until	*/
					/* the previously stored events are handled (case 3).	*/
					if ((op_intrpt_type () == OPC_INTRPT_SELF) &&
						(op_intrpt_code () == AMSC_ATM_STORED_EVENT))
						{
				        /* This is a stored event notification (case 2).	*/
						/* Issue debug statement if required.				*/
						if (LTRACE_ACTIVE)
							{
				 	        op_prg_odb_print_major (pid_string, "Executing event from the stored-event list.", OPC_NIL);
							}
				
						/* Obtain the event from the stored event list.		*/
						event_ptr = (AmsT_Event_Info*) op_prg_list_remove (&stored_event_list, OPC_LISTPOS_HEAD);
						if (event_ptr == OPC_NIL)
							ams_atmtrans_error ("Unable to get stored event from list.", OPC_NIL, OPC_NIL);
					
						/* Extract the event information.		*/
						/* We only use the stream, so ignore	*/
						/* the type, source, and code.			*/
						intrpt_strm 	= event_ptr->intrpt_strm;
				
						/* Deallocate the event data structure. */
						op_prg_mem_free (event_ptr);
				
						/* If there are more pending stored events, schedule	*/
						/* a self interrupt to signal the next event.			*/
						if (op_prg_list_size (&stored_event_list) > 0)
							{
							/* Schedule the next stored event interrupt. */
							evh = op_intrpt_schedule_self (op_sim_time (), AMSC_ATM_STORED_EVENT);
							if (op_ev_valid (evh) == OPC_FALSE)
								ams_atmtrans_error ("Unable to schedule self interrupt for stored event.",
									OPC_NIL, OPC_NIL);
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
				
						/* Issue debug statement if required.				*/
						if (LTRACE_ACTIVE)
							{
				           op_prg_odb_print_major (pid_string, "Storing event for later execution.", OPC_NIL);
							}
						}
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (wait) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_trans_v3 [wait trans conditions]", state1_trans_conds)
			FSM_INIT_COND (EVENT_STORED)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("wait")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "EVENT_STORED", "", "wait", "wait", "tr_49", "ams_atm_trans_v3 [wait -> wait : EVENT_STORED / ]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, ;, "default", "", "wait", "ATM cell", "tr_22", "ams_atm_trans_v3 [wait -> ATM cell : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (ATM cell) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "ATM cell", state2_enter_exec, "ams_atm_trans_v3 [ATM cell enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_trans_v3 [ATM cell enter execs]", state2_enter_exec)
				{
				/* The cell arrived from the ATM network.			*/
				/* Obtain the cell from the network. 				*/
				atm_cell_pkptr = op_pk_get (intrpt_strm);
				if (atm_cell_pkptr == OPC_NIL)
					ams_atmtrans_error ("Unable to get cell from network.", OPC_NIL, OPC_NIL);
				
				/* Determine if the packet is a control channel packet. */
				op_pk_nfd_access (atm_cell_pkptr, "header fields", &atm_cell_pk_fd_ptr);
				vpi_value = atm_cell_pk_fd_ptr->VPI;
				vci_value = atm_cell_pk_fd_ptr->VCI;
				call_ref  = atm_cell_pk_fd_ptr->call_ref;
				
				/* Store the interrupt stream's port in the		*/
				/* "port" field of ATM cells.					*/
				port_value = atm_state_ptr->in_stream_map.port_array [intrpt_strm];
				
				/* ODB comments. */
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_major (pid_string, "Received CELL from ATM network.", OPC_NIL);
					}
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (ATM cell) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "ATM cell", "ams_atm_trans_v3 [ATM cell exit execs]")


			/** state (ATM cell) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_trans_v3 [ATM cell trans conditions]", state2_trans_conds)
			FSM_INIT_COND (CONTROL_CELL)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("ATM cell")
			FSM_PROFILE_SECTION_OUT (state2_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 3, state3_enter_exec, ;, "CONTROL_CELL", "", "ATM cell", "control cell", "tr_33", "ams_atm_trans_v3 [ATM cell -> control cell : CONTROL_CELL / ]")
				FSM_CASE_TRANSIT (1, 4, state4_enter_exec, ;, "default", "", "ATM cell", "data cell", "tr_50", "ams_atm_trans_v3 [ATM cell -> data cell : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (control cell) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "control cell", state3_enter_exec, "ams_atm_trans_v3 [control cell enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_trans_v3 [control cell enter execs]", state3_enter_exec)
				{
				/* Call control (signalling) or routing cell arrived.		*/
				/* These cells are handled by the ATM Management module.	*/
				
				/* ODB comments. */
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_minor ("Forwarding SIGNALING or ROUTE CELL to the ATM Management module.", 
						OPC_NIL);
					}
				
				/* Set the port for use in the ATM Management module. */
				atm_cell_pk_fd_ptr->port = port_value;
				
				/* Forward cell to higher layer (ATM), without a vp_vc_lookup delay.	*/
				/* This is done to ensure that incase of PVPs, a connection set-up is 	*/
				/* complete, i.e. connect_ack is received by the signaling module and 	*/
				/* the switch table updated before an application packet attempts to	*/
				/* get switched over the connection. Including this delay might cause 	*/
				/* a race between the application packet and the control packet, and 	*/
				/* result in the dropping of the Application packet.					*/
				op_pk_send (atm_cell_pkptr, to_layer_stream_index);
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (control cell) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "control cell", "ams_atm_trans_v3 [control cell exit execs]")


			/** state (control cell) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "control cell", "wait", "tr_46", "ams_atm_trans_v3 [control cell -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (data cell) enter executives **/
			FSM_STATE_ENTER_FORCED (4, "data cell", state4_enter_exec, "ams_atm_trans_v3 [data cell enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_trans_v3 [data cell enter execs]", state4_enter_exec)
				{
				/* Obtain the VP, VC, call desc and traffic contract state pointers.	*/
				pdesc_ptr = &atm_state_ptr->port_data.port_array [port_value];
				
				/* If the connection is not setup, the VP DS	*/
				/* will not exist. In this case, discard the	*/
				/* incoming packet.								*/
				if ((pdesc_ptr != OPC_NIL) && (vpi_value < pdesc_ptr->vp_data.vp_count))
					vp_ptr = &pdesc_ptr->vp_data.vp_array [vpi_value];
				else
					vp_ptr = OPC_NIL;
				
				if ((vp_ptr != OPC_NIL) && (vci_value < vp_ptr->vc_count))
					vc_ptr = vp_ptr->vc_array [vci_value];
				else
					vc_ptr = OPC_NIL;
				
				if (vc_ptr != OPC_NIL)
					call_desc_ptr = vc_ptr->call_desc_ptr;
				else
					call_desc_ptr = OPC_NIL;
				
				if (call_desc_ptr != OPC_NIL)
					traf_contract_ptr = vc_ptr->call_desc_ptr->traf_contract_ptr;
				else
					traf_contract_ptr = OPC_NIL;
				
				/* Initialize the UPC status indicator to ACCEPTED.	*/
				/* The UPC functions include determining if a cell	*/
				/* conforms to the traffic contract as well as tag-	*/
				/* -ging and/or discarding non-conforming cells.	*/
				upc_status = AMSC_ATM_UPC_ACCEPTED;
				
				/* Also get the payload type of the packet. Even 	*/
				/* the cell came through a data VPI, it still could	*/
				/* be a AAL signaling cell.							*/
				payload_type = atm_cell_pk_fd_ptr->PT;
				
				/* Verify that the VC exists.						*/
				if (vp_ptr == OPC_NIL || vc_ptr == OPC_NIL || call_desc_ptr == OPC_NIL)
					{
					/* The cell has arrived on a VC that does not	*/
					/* exist.  Destroy the cell.  Set the 			*/
					/* 'upc_status' flag to DISCARDED, even though	*/
					/* this is not strictly a UPC function.  This	*/
					/* will prevent later code from attempting to	*/
					/* forward this cell, which has been destroyed.	*/
					/* Since it may not be possible to determine 	*/
					/* what QoS class the VP may have belonged to,	*/
					/* cell loss ratio (CLR) statistics will not be	*/
					/* modified for this cell.						*/
					op_pk_destroy (atm_cell_pkptr);
					upc_status = AMSC_ATM_UPC_DISCARDED;
				
					/* ODB comments. */
					if (LTRACE_ACTIVE)
						{
						/* Construct debugger message. */
						sprintf (msg_string, "on port (%d), VPI (%d), VCI (%d)", 
							port_value, vpi_value, vci_value);
						
						/* Display debugger message. */
						op_prg_odb_print_major (pid_string, 
							"Dropping cell that arrived via an incomplete connection.  The specified outgoing VC does not exist.", msg_string, OPC_NIL);
						}
					}
				
				/* Verify that the VP and/or VC are currently in	*/
				/* use.  Destroy the cell if it arrived on a	 	*/
				/* connection that has already been torn down for	*/
				/* any reason. 										*/
				else if (((vp_ptr != OPC_NIL) && (vp_ptr->status != AMSC_VP_IN_USE)) || 
						((vc_ptr != OPC_NIL) && 
							((vc_ptr->status != AMSC_VC_IN_USE)||
							 (call_desc_ptr->status != AMSC_ATM_CALL_STATUS_ACTIVE))))
					{
					/* The cell has arrived on a freed VP or VC.	*/
					/* Destroy the cell.  Set the 'upc_status' flag	*/
					/* to DISCARDED, even though this is not 		*/
					/* strictly a UPC function.	This will prevent	*/
					/* later code from attempting to forward this	*/
					/* cell, which has been destroyed.				*/
					/* Since it may not be possible to determine 	*/
					/* what QoS class the VP may have belonged to,	*/
					/* cell loss ratio (CLR) statistics will not be	*/
					/* modified for this cell.						*/
					op_pk_destroy (atm_cell_pkptr);
					upc_status = AMSC_ATM_UPC_DISCARDED;
				
					/* ODB comments. */
					if (LTRACE_ACTIVE)
						{
						/* Construct debugger message. */
						sprintf (msg_string, "on port (%d), VPI (%d), VCI (%d)", 
							port_value, vpi_value, vci_value);
					
						/* Display debugger message. */
						op_prg_odb_print_major (pid_string, 
							"Dropping cell that arrived via freed connection", msg_string, OPC_NIL);
						}
					}
				
				/* If the cell is to be forwarded on, i.e., not		*/
				/* destined for this node, optionally execute the	*/
				/* UPC function on the cell.						*/
				/* Note that the AAL signaling cells will not be 	*/
				/* subjected to UPC check due to their significance	*/
				else if ((((vp_ptr != OPC_NIL) && (vp_ptr->vp_switched == OPC_TRUE)) || 
						((vc_ptr != OPC_NIL) &&(vc_ptr->forward_flag == OPC_TRUE))) && 
						(AMSC_ATM_PAYLOAD_TYPE_DATA_MASK(payload_type) == AMSC_ATM_PAYLOAD_TYPE_DATA))
					{
				  	/* Get the class that the call belongs to		*/ 
					the_class = call_desc_ptr->qos_desc.the_class;
					
					/* Discard the cell if EPD is activated without performing UPC (as	*/
					/* it would just get discarded in the switch process). Similarly,	*/
					/* discard if PPD is activated, unless it is the last cell.			*/
					if (call_desc_ptr->EPD_activated)
						{
						/* ODB comments */
						if (LTRACE_ACTIVE)
							op_prg_odb_print_major ("EPD active. Discard cell.", OPC_NIL);
						
						/* Reset EPD flag if this cell is the End Of Packet */
						if (AMSC_ATM_PAYLOAD_TYPE_AAL5_MASK(payload_type) == AMSC_ATM_PAYLOAD_TYPE_DATA_EOP)
							call_desc_ptr->EPD_activated = OPC_FALSE;
						
						upc_status = AMSC_ATM_UPC_DISCARDED;
						}
					else if ((call_desc_ptr->PPD_activated) && 
						(AMSC_ATM_PAYLOAD_TYPE_AAL5_MASK(payload_type) != AMSC_ATM_PAYLOAD_TYPE_DATA_EOP))
						{
						/* ODB comments */
						if (LTRACE_ACTIVE)
							op_prg_odb_print_major ("PPD active. Discard cell.", OPC_NIL);
						
						upc_status = AMSC_ATM_UPC_DISCARDED;
						}
					else
						{
						/* If the UPC function is not disabled, the UPC	*/
						/* function is applied to all categories. 		*/		
						if (UPC_function_option)
							{
							/* Determine the service category of traffic */
							if (the_class == AMSC_QOS_CLASS_CBR)
								upc_ptr = cbr_upc_ptr;
							else if ((the_class == AMSC_QOS_CLASS_RT_VBR) || (the_class == AMSC_QOS_CLASS_NRT_VBR))
								upc_ptr = vbr_upc_ptr;
							else if (the_class == AMSC_QOS_CLASS_ABR)
								upc_ptr = abr_upc_ptr;
							else 
								/* use UBR UPC as default */
								upc_ptr = ubr_upc_ptr;
							
							/* Get UPC configurations for the type of traffic */
							upc_config_option = upc_ptr->upc_config_option;
							
							if ((upc_config_option == AtmT_UPC_Config_Option_All_On) || 
								((upc_config_option == AtmT_UPC_Config_Option_SVC_On) && (SVC)) ||
								((upc_config_option == AtmT_UPC_Config_Option_SVC_Off) && (PVC)) ||
								((upc_config_option == AtmT_UPC_Config_Option_Default) && ((SVC && UNI) || (PVC))))
								{	
								/* Check the cell's conformance.*/
								upc_status = ams_atm_upc (vc_ptr, atm_cell_pkptr, port_value, vpi_value, vci_value, upc_ptr); 
							
								/* If the cell was tagged, update the log				*/
								if (upc_status == AMSC_ATM_UPC_TAGGED)
									{
									/* The cell has been tagged. Make an entry in the	*/
									/* notification log. Note that this log will also	*/
									/* be written only once								*/
									if (!tag_log_written)
										{
										ams_atm_upc_tagging_cells_log_write (the_class);
									
										/* Mark the log as written	*/
										tag_log_written = OPC_TRUE;
										}
									}	
								}
							}	   
						else
							{
							/* ODB comments. */
							if (LTRACE_ACTIVE)
								op_prg_odb_print_minor ("UPC is not being applied", OPC_NIL); 
							}
						}
					
					/* If the cell was discarded, update the statistics. Action on discarded cell 	*/
					/* is taken outside of the UPC if statement because cells are also discarded	*/
					/* if EPD/PPD have been activated in the switch process.						*/
					if (upc_status == AMSC_ATM_UPC_DISCARDED)
						{
						/* ODB comments. */
						if (LTRACE_ACTIVE)
							{
							op_prg_odb_print_minor ("CELL was discarded by UPC function.", OPC_NIL); 
							}
							
						/* The cell was discarded. Update stats.*/
						ams_atm_CLR_stats_discard_update (the_class, atm_cell_pkptr, call_desc_ptr->call_ref);
							
						if (!log_written)
							{
							/* Write a notification log indicating that this module is	*/
							/* discarding cells due to UPC. This message will only be	*/
							/* written out once for this entire module. Note that there	*/
							/* may be many calls going across this module but the 		*/
							/* objective of the log is to inform of where the cell loss	*/
							/* is occuring												*/
							ams_atm_upc_discarding_cells_log_write (the_class);
						
							/* Mark the log as written	*/
							log_written = OPC_TRUE;
							}
					
						/* Destroy the cell since it was discarded.	*/
						op_pk_destroy (atm_cell_pkptr);
						}  
					}
				
				/* If the packet was not discarded, forward the 	*/
				/* cell to the next node or to the ATM Layer		*/
				/* module as appropriate.							*/
				if (upc_status != AMSC_ATM_UPC_DISCARDED)
					ams_atm_trans_cell_forward (atm_cell_pkptr, vp_ptr, vc_ptr, port_value, vpi_value, vci_value);
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** state (data cell) exit executives **/
			FSM_STATE_EXIT_FORCED (4, "data cell", "ams_atm_trans_v3 [data cell exit execs]")


			/** state (data cell) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "data cell", "wait", "tr_34", "ams_atm_trans_v3 [data cell -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (config) enter executives **/
			FSM_STATE_ENTER_UNFORCED (5, "config", state5_enter_exec, "ams_atm_trans_v3 [config enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (11,"ams_atm_trans_v3")


			/** state (config) exit executives **/
			FSM_STATE_EXIT_UNFORCED (5, "config", "ams_atm_trans_v3 [config exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_trans_v3 [config exit execs]", state5_exit_exec)
				{
				if (NEIGHBOR_NOTIFY)
					{
					/* Trace statements. */
					if (LTRACE_ACTIVE)
						{
					   	op_prg_odb_print_major (pid_string, "Received neighbor notification.", OPC_NIL);
						}
				
					/* Handle the neighbor notification. */
					ams_neighbor_interrupt_handle (nbr_data_ptr, ams_atm_trans_nbr_intrpt_proc, OPC_NIL);
				
					/* If the neighbor notification is complete, but the ATM	*/
					/* state is not configured, send a self interrupt to wake	*/
					/* this process later to check the ATM state configuration	*/
					/* flag.													*/
					if ((ams_neighbor_notify_is_complete (nbr_data_ptr) == OPC_TRUE) &&
						(atm_state_ptr->vp_state_configured != OPC_TRUE))
						{
						/* The ATM state is not yet configured. Schedule self	*/
						/* interrupt.											*/
						evh = op_intrpt_schedule_self (op_sim_time (), AMSC_ATM_NOTIFY_CHECK);
						if (op_ev_valid (evh) == OPC_FALSE)
							ams_atmtrans_error ("Unable to schedule self interrupt for configuration.",
								OPC_NIL, OPC_NIL);
						}
					}
				else if (NEIGHBOR_NOTIFY_CHECK)
					{
					/* This is a self interrupt that was scheduled to have this	*/
					/* process wake up and determine if the ATm state is 		*/
					/* configured yet.											*/
					if (atm_state_ptr->vp_state_configured != OPC_TRUE)
						{
						/* The ATM state is not yet configured. Schedule self	*/
						/* interrupt.											*/
						evh = op_intrpt_schedule_self (op_sim_time (), AMSC_ATM_NOTIFY_CHECK);
						if (op_ev_valid (evh) == OPC_FALSE)
							ams_atmtrans_error ("Unable to schedule self interrupt for configuration.",
								OPC_NIL, OPC_NIL);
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
							ams_atmtrans_error ("Unable to schedule self interrupt for stored event.",
								OPC_NIL, OPC_NIL);
						}
					
					/* Issue debug statement if required.				*/
					if (LTRACE_ACTIVE)
						{
				        op_prg_odb_print_major (pid_string, "Storing event for later execution.", OPC_NIL);
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state5_exit_exec)


			/** state (config) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_trans_v3 [config trans conditions]", state5_trans_conds)
			FSM_INIT_COND (NOTIFY_COMPLETE)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("config")
			FSM_PROFILE_SECTION_OUT (state5_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, READ_ATTRS;, "NOTIFY_COMPLETE", "READ_ATTRS", "config", "wait", "tr_45", "ams_atm_trans_v3 [config -> wait : NOTIFY_COMPLETE / READ_ATTRS]")
				FSM_CASE_TRANSIT (1, 5, state5_enter_exec, ;, "default", "", "config", "config", "tr_53", "ams_atm_trans_v3 [config -> config : default / ]")
				}
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"ams_atm_trans_v3")
		}
	}




void
_op_ams_atm_trans_v3_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_ams_atm_trans_v3_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		/* Declarations at top of block.	*/
		char						objid_string [256];
		
		ams_atm_state_print (atm_state_ptr);
		
		/* Display connection information, if requested. */
		if (LTRACE_CONNECT_ACTIVE)
			{
			/* Print information. */
			ams_neighbor_data_print (nbr_data_ptr, ams_neighbor_desc_print_noop);
		
			ams_objid_convert (layer_module_id, objid_string);
			printf ("ATM LAYER module object ID: %s\n", objid_string);
			ams_objid_convert (sw_module_id, objid_string);
			printf ("ATM Switch module object ID: %s\n", objid_string);
		
			ams_atm_switch_list_print (switch_array, &switch_list, switch_count);
			}	
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_ams_atm_trans_v3_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_ams_atm_trans_v3_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_ams_atm_trans_v3_svar function. */
#undef atm_state_ptr
#undef pid_string
#undef my_id
#undef nbr_data_ptr
#undef stored_event_list
#undef stored_event_pending
#undef layer_module_id
#undef sw_module_id
#undef to_layer_stream_index
#undef vp_vc_delay
#undef vp_delay
#undef switch_list
#undef switch_array
#undef switch_count
#undef debug_mode
#undef log_written
#undef tag_log_written
#undef cbr_upc_ptr
#undef vbr_upc_ptr
#undef abr_upc_ptr
#undef ubr_upc_ptr
#undef UPC_function_option

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_ams_atm_trans_v3_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_ams_atm_trans_v3_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (ams_atm_trans_v3)",
		sizeof (ams_atm_trans_v3_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_ams_atm_trans_v3_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	ams_atm_trans_v3_state * ptr;
	FIN_MT (_op_ams_atm_trans_v3_alloc (obtype))

	ptr = (ams_atm_trans_v3_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "ams_atm_trans_v3 [INIT enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_ams_atm_trans_v3_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	ams_atm_trans_v3_state		*prs_ptr;

	FIN_MT (_op_ams_atm_trans_v3_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (ams_atm_trans_v3_state *)gen_ptr;

	if (strcmp ("atm_state_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_state_ptr);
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
	if (strcmp ("layer_module_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->layer_module_id);
		FOUT
		}
	if (strcmp ("sw_module_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sw_module_id);
		FOUT
		}
	if (strcmp ("to_layer_stream_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->to_layer_stream_index);
		FOUT
		}
	if (strcmp ("vp_vc_delay" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->vp_vc_delay);
		FOUT
		}
	if (strcmp ("vp_delay" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->vp_delay);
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
	if (strcmp ("debug_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->debug_mode);
		FOUT
		}
	if (strcmp ("log_written" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->log_written);
		FOUT
		}
	if (strcmp ("tag_log_written" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tag_log_written);
		FOUT
		}
	if (strcmp ("cbr_upc_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cbr_upc_ptr);
		FOUT
		}
	if (strcmp ("vbr_upc_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->vbr_upc_ptr);
		FOUT
		}
	if (strcmp ("abr_upc_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->abr_upc_ptr);
		FOUT
		}
	if (strcmp ("ubr_upc_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ubr_upc_ptr);
		FOUT
		}
	if (strcmp ("UPC_function_option" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->UPC_function_option);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

