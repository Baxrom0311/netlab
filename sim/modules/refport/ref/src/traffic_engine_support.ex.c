/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/applications/traffic_engine_support.ex.c (18150 bytes, 559 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for traffic_engine.
 */
/* traffic_engine_support.ex.c */

/****************************************/
/*	    Copyright (c) 1995-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/

/***** Included Header Files *****/
#include "traffic_engine_support.h"

/***** Function Definitions *****/

Boolean 
traf_engine_module_check(Objid node_objid, char *module_name)
	{
	Boolean ret_val =OPC_FALSE;
	List*				proc_record_handle_list_ptr = OPC_NIL;	
	
	/* This function checks for the module with the given protocol name   */
	/* Returns true only if there is exactly one module matching 		  */
	FIN (traf_engine_module_check(node_objid, module_name, ret_val));
	
	/* Create a list for obtaining the results of the OMS discovery */
	proc_record_handle_list_ptr = op_prg_list_create ();

	/* Check for protocol */
	oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr,
		"node objid",	OMSC_PR_OBJID,		node_objid,
		"protocol",		OMSC_PR_STRING,		module_name,
		OPC_NIL);

	if (op_prg_list_size (proc_record_handle_list_ptr) == 1)
		{
		ret_val = OPC_TRUE; 
		}
	else
		{
		ret_val = OPC_FALSE;
		}
	
	/* Free  for holding the record handle	*/
	while (op_prg_list_size (proc_record_handle_list_ptr) > 0)
		op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
	op_prg_mem_free (proc_record_handle_list_ptr);	

	FRET (ret_val);
	} /* End traf_engine_module_check(Objid node_objid, char *module_name) */


int
traf_engine_transports_check (Objid  node_objid)
	{
	int					ret_val =0;
	
	/* This function returns the result of transports check */
	/* of the specified node 							    */
	FIN (traf_engine_transports_check (node_objid));

	if (traf_engine_module_check(node_objid, (char*)"tcp") == OPC_TRUE)
		{
		ret_val |= TrafC_Engine_TCP_Module_Exists;
		}
	if (traf_engine_module_check(node_objid, (char*)"udp") == OPC_TRUE)
		{
		ret_val |= TrafC_Engine_UDP_Module_Exists;
		}
	if (traf_engine_module_check(node_objid, (char*)"tpal") == OPC_TRUE)
		{
		ret_val |= TrafC_Engine_TPAL_Module_Exists;
		}
	if (traf_engine_module_check(node_objid, (char*)"fc_trans") == OPC_TRUE)
		{
		ret_val |= TrafC_Engine_FC_TRANS_Module_Exists;
		}
	
	FRET (ret_val);
	
	}/* End traf_engine_tcp_module_id_get () */


void 
traf_engine_traffic_generate (TrafT_Engine_Phase* phase_ptr)
	{
	Objid 						my_module_id;
	Objid						my_node_id;
	Objid						my_tpal_module_id;
	Prohandle 					agent_prohandle;
	Ici*  						traf_engine_app_ici_ptr;
	TrafT_Engine_Conn_Handle	conn_handle;
	char*						tpal_address;
	
	/* This is the api function called by the application to generate traffic */
	FIN (traf_engine_traffic_generate (phase_ptr))
	
	/*** The conn_handle identifies the connection, set the various parameters ***/
	 conn_handle 					  	= (TrafT_Engine_Conn_Handle)op_prg_mem_alloc (sizeof(TrafT_Engine_Conn_Info));
	 conn_handle->src_address 		  	= (char *)op_prg_mem_alloc (128);
	 conn_handle->dest_address 		  	= (char *)op_prg_mem_alloc (128);
	 conn_handle->src_session_ici_ptr 	= OPC_NIL;
	 conn_handle->dest_session_ici_ptr 	= OPC_NIL;
	 conn_handle->phase_ptr 			= phase_ptr;
 	 strcpy (conn_handle->src_address, phase_ptr->src_address);
	 strcpy (conn_handle->dest_address, phase_ptr->dest_address);
	
	/* The phase_state is transparent to the applcn, so we have to set it */
  	phase_ptr->conn_handle 					  = conn_handle;
	phase_ptr->phase_state_ptr->req_count  = 0;
	phase_ptr->phase_state_ptr->resp_count = 0;
	
	/*** Get the prohandle of the agent ***/
	my_module_id     = op_id_self ();
	
	/* Get the node id */
	my_node_id 	     = op_topo_parent (my_module_id);
	
	/* Get the tpal module id and address*/
	my_tpal_module_id 	= traf_engine_tpal_module_id_get (my_node_id);
	tpal_address		= traf_engine_tpal_addr_get (my_tpal_module_id);
	
	/* Search for the prohandle of traffic agent */
	if (traf_engine_agent_access (&agent_prohandle, tpal_address, TrafC_Engine_Access)
					== OPC_FALSE)
		{
		op_prg_odb_print_major (" Traffic Engine Error: Traffic Engine not supported on this node", OPC_NIL);
		op_prg_mem_free (tpal_address);
		FOUT;
		}

	/* Create the Ici */
	traf_engine_app_ici_ptr = op_ici_create ("traf_engine_app");
	
	/* Set the phase ptr on the ICI */
	op_ici_attr_set (traf_engine_app_ici_ptr, "phase_ptr", phase_ptr);
	
	/* Install the ICI */
	op_ici_install (traf_engine_app_ici_ptr);
	
	/* Schedule the process intrpt */
	op_intrpt_schedule_process (agent_prohandle, op_sim_time(), TrafC_Engine_Traf_Generate);
	
	/* Free the memory of the tpal address */
	op_prg_mem_free (tpal_address);
	
	FOUT;
	}	/* End traf_engine_traffic_generate () */


void
traf_engine_request_passive (int protocol)
	{
	Objid		my_module_id;
	Objid		my_node_id;
	Objid		my_tpal_module_id;
	Prohandle	agent_prohandle;
	char*		tpal_address;
	
	/* This function shedules an interrupt to the traffic engine process to open a passive connection */
	/* on the same node																				  */		
	FIN (traf_engine_request_passive ());
	
	/*** Get the prohandle of the agent ***/
	
	/* Get the module and node ID of this node */
	my_module_id     = op_id_self ();
	my_node_id 	     = op_topo_parent (my_module_id);
	
	/* Get the tpal module id */
	my_tpal_module_id 	= traf_engine_tpal_module_id_get (my_node_id);
	
	/* Get the tpal address */
	tpal_address		= traf_engine_tpal_addr_get (my_tpal_module_id);
	
	/* Get the trafic agent for this tpal address */
	if (traf_engine_agent_access (&agent_prohandle, tpal_address, TrafC_Engine_Access)
					== OPC_FALSE)
		{
		/* The search to get the traffic agent's pro handle failed, so return */
		op_prg_odb_print_major (" Traffic Engine Error: Traffic Engine is not supported on this node", OPC_NIL);
		}
	else
		{
		op_intrpt_schedule_process (agent_prohandle, op_sim_time(), protocol);
		}
	
	/* Free the copy of tpal address */
	op_prg_mem_free (tpal_address);
	
	FOUT;
	} /* End traf_engine_request_passive () */

void 
traf_engine_print_error (const char* err_string)
  	{
	/* As of now this just prints out the message, we could output more details if needed */
	FIN (traf_engine_print_error (err_string));
	
	op_prg_odb_print_major (err_string, OPC_NIL);
	
	FOUT;
	}	/* End traf_engine_print_error () */

int 					
traf_engine_agent_map_compare (const void* ptr1, const void* ptr2)
	{
	TrafT_Engine_Agent_Map* 	map1_ptr = (TrafT_Engine_Agent_Map *) ptr1;
	TrafT_Engine_Agent_Map* 	map2_ptr = (TrafT_Engine_Agent_Map *) ptr2;
	int 						temp;

	/* Func used by the kernel to search for an entry in the list */
	FIN (traf_engine_agent_map_compare (map1_ptr, map2_ptr));
	
	 /* Compare the TPAL address of the specified elements */
	temp = strcmp (map1_ptr->agent_tpal_address, map2_ptr->agent_tpal_address);
		 
	/* Return cpmparison result */	 
	if (temp == 0)
		{
		FRET (0);
		}	
	else if (temp < 0)
		{
		FRET (1);
		}	
	else
		{
		FRET (-1);
		}
	
   	}	/* End traf_engine_agent_map_compare () */


Boolean 
traf_engine_agent_access (Prohandle* agent_prohandle_ptr, char* agent_tpal_address, int set_flag)
	{
	static List* 					traf_engine_agent_lptr 	= OPC_NIL;
	TrafT_Engine_Agent_Map*			new_agent_map_ptr		= OPC_NIL;
	TrafT_Engine_Agent_Map*			existing_agent_map_ptr 	= OPC_NIL;
	TrafT_Engine_Agent_Map*			compare_agent_map_ptr 	= OPC_NIL;
	int 							low_index;
	int								high_index;

	/* This function sets or gets the Prohandle of the agent from node_name */
	FIN (traf_engine_agent_access (agent_prohandle_ptr, agent_tpal_address, set_flag));
	
	/* Check if the flag is set to SET or ACCESS */
	if (set_flag == TrafC_Engine_Set)
		{
		/* If TrafC_Engine_SET make a new entry in the list */
		new_agent_map_ptr = (TrafT_Engine_Agent_Map*) op_prg_mem_alloc (sizeof (TrafT_Engine_Agent_Map));
	
		/* set the process handle to our process handle */
		new_agent_map_ptr->agent_prohandle		= op_pro_self ();
		
		/* Set the tpal_address */
		new_agent_map_ptr->agent_tpal_address 	= agent_tpal_address;
		
		/* If first time create list */
		if(traf_engine_agent_lptr == OPC_NIL)
			{
			traf_engine_agent_lptr = op_prg_list_create ();
			}
		
		/* Insert the entry into the list */
		op_prg_list_insert (traf_engine_agent_lptr, new_agent_map_ptr, OPC_LISTPOS_TAIL);
		
		FRET (OPC_TRUE);
  		}
	
	else if (set_flag == TrafC_Engine_Access)
		{
		if (traf_engine_agent_lptr == OPC_NIL)
			{
			FRET (OPC_FALSE);
			}
		
		/** If the option is TrafC_Engine_ACCESS, get the corresponding entry from the list **/
		
		/* Create a map for use in the comparison function */
		compare_agent_map_ptr				  		= (TrafT_Engine_Agent_Map*) op_prg_mem_alloc (sizeof (TrafT_Engine_Agent_Map));
		compare_agent_map_ptr->agent_tpal_address 	= agent_tpal_address;

		/* Search for the agent in the list */
		existing_agent_map_ptr = (TrafT_Engine_Agent_Map*) op_prg_list_elem_find (traf_engine_agent_lptr, 
										traf_engine_agent_map_compare, compare_agent_map_ptr, &low_index, &high_index);
		
		/* Free the map used for comparison */
		op_prg_mem_free (compare_agent_map_ptr);
		
		/* If result is NIL, return false */
		if(existing_agent_map_ptr == OPC_NIL)
			{
			op_prg_odb_print_major ("Traffic Engine Error: Agent not found", OPC_NIL);
			FRET (OPC_FALSE);
			}
		
		/* If the result is valid, set the argument we got and return true */
		if (op_pro_valid (existing_agent_map_ptr->agent_prohandle))
			{
			*agent_prohandle_ptr = existing_agent_map_ptr->agent_prohandle; 
			FRET (OPC_TRUE);	
			}
		
		/* If the search returns invalid process handle, return false */
		else
			FRET (OPC_FALSE);
  		}
	else	
		FRET (OPC_FALSE);

	}	/* End traf_engine_agent_access () */



TrafT_Engine_Phase* 
traf_engine_simple_pkt_phase_field_copy (TrafT_Engine_Phase* phase_ptr, int PRG_ARG_UNUSED (size))
	{
	/* This function is used by the kernel when we set the phase_ptr field in the packet */
	FIN (traf_engine_simple_pkt_phase_field_copy (phase_ptr, size))

	/* we have one common phase_ptr for all packets, so dont do anything */	
	FRET (phase_ptr);
	} /* End traf_engine_simple_pkt_phase_field_copy () */


void 
traf_engine_simple_pkt_phase_field_destroy (TrafT_Engine_Phase* PRG_ARG_UNUSED (phase_ptr))
	{
	/* Used by the kernel to destroy the phase_ptr field, when the packet is destroyed  */
	/* since the phase_ptr is common to all, we dont deallocate							*/
	FIN (traf_engine_simple_pkt_phase_field_destroy (phase_ptr));

	/* do nothing, dont deallocate the phase_ptr */
	FOUT;
	} /* End traf_engine_simple_pkt_phase_field_destroy () */


Boolean 
traf_engine_intrpt_is_for_traf_engine (Ici* intrpt_ici_ptr)
	{
	Boolean			ret_val = OPC_FALSE;
	int				app_type;
	
	/* This function checks if an interrupt is TE related   			 */
	/* This happens because certain TPAL interrupts (ESTAB, CLOSED, ..)  */
	/* are remote interrupts and TE in general will not be the root		 */
	/* process of the application module, in which case the root process */
	/* can use this function to decide if it must be handled by TE		 */
	FIN (traf_engine_intrpt_is_for_traf_engine (intrpt_ici_ptr));

	/* Get the application type */
	if ((intrpt_ici_ptr == OPC_NIL) ||
		(op_ici_attr_exists (intrpt_ici_ptr, "Application Type")  == OPC_FALSE) ||
		(op_ici_attr_get (intrpt_ici_ptr, "Application Type",  &app_type)  == OPC_COMPCODE_FAILURE))
		{
		/* Print an error */
		op_prg_odb_print_major ("Traffic Engine Error: Unable to get Application Type from ICI.", OPC_NIL);
		}

	else if (app_type == APPL_TYPE_TRAFFIC_ENGINE)
		{
		/* This is a Traffic Engine specific interrupt */
		ret_val = OPC_TRUE;
		}

	FRET (ret_val)
	
	}/* End traf_engine_intrpt_is_for_traf_engine () */

void
traf_engine_redirect_intrpt_to_traf_engine (Ici* intrpt_ici_ptr)	
	{
	TrafT_Engine_Session_Data*			traf_engine_sess_data_ptr;
	
	/** This function redirects the process or strm interript **/
	/** to the appropriate TE process 						  **/
	FIN (traf_engine_redirect_intrpt_to_traf_engine (intrpt_ici_ptr))
		
	/* Get the SIP process that needs to be invoked */
	op_ici_attr_get (intrpt_ici_ptr, "Application ID", &traf_engine_sess_data_ptr);	

	/* Check whether the agent process is still alive.	*/
	if (traf_engine_sess_data_ptr != OPC_NIL &&
		op_pro_valid (traf_engine_sess_data_ptr->agent_prohandle) == OPC_TRUE)
		{
		if (op_pro_invoke (traf_engine_sess_data_ptr->agent_prohandle, OPC_NIL) == OPC_COMPCODE_FAILURE)
			{
			op_prg_odb_print_major ("Traffic Engine Error: Could not invoke agent process to handle received interrupt.", OPC_NIL);
			}
		}
			
	FOUT;	
	}/* End traf_engine_redirect_intrpt_to_traf_engine () */


Objid
traf_engine_tpal_module_id_get (Objid  node_objid)
	{
	List*				proc_record_handle_list_ptr = OPC_NIL;	
	OmsT_Pr_Handle		temp_process_record_handle;
	Objid				tpal_objid 				   	= OPC_OBJID_INVALID;
	
	/* This function returns the objid of the TPAL module */
	/* of the specified node 							  */
	FIN (traf_engine_tpal_module_id_get (node_objid));
	
	/* Create a list for obtaining the results of the OMS discovery */
	proc_record_handle_list_ptr = op_prg_list_create ();
	
	/* Obtain the process handles by matching the specific descriptors			*/
	oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr,
		"node objid",	OMSC_PR_OBJID,		node_objid,
		"protocol",		OMSC_PR_STRING,		"tpal",
		OPC_NIL);

	/* Each workstation can have only one TPAL module.	*/
	if (op_prg_list_size (proc_record_handle_list_ptr) == 1)
		{
		temp_process_record_handle = (OmsT_Pr_Handle) op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_TAIL);

		/* Obtain the module objid of the tpal module	*/
		oms_pr_attr_get (temp_process_record_handle, "module objid", OMSC_PR_OBJID, &tpal_objid);
	
		/* Free  for holding the record handle	*/
		while (op_prg_list_size (proc_record_handle_list_ptr) > 0)
			op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
		op_prg_mem_free (proc_record_handle_list_ptr);	
		}
	else
		{
		op_prg_odb_print_major ("Traffic Engine Error: No or more than one process(es) exist with their protocols as TPAL.", OPC_NIL);
		}

	FRET (tpal_objid);
	
	}/* End traf_engine_tpal_module_id_get () */


Objid
traf_engine_tcp_module_id_get (Objid  node_objid)
	{
	List*				proc_record_handle_list_ptr = OPC_NIL;	
	OmsT_Pr_Handle		temp_process_record_handle;
	Objid				tcp_objid 					= OPC_OBJID_INVALID;
	
	/* This function returns the objid of the TCP module  */
	/* of the specified node 							  */
	FIN (traf_engine_tcp_module_id_get (node_objid));
	
	/* Create a list for obtaining the results of the OMS discovery */
	proc_record_handle_list_ptr = op_prg_list_create ();
	
	/* Obtain the process handles by matching the specific descriptors			*/
	oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr,
		"node objid",	OMSC_PR_OBJID,		node_objid,
		"protocol",		OMSC_PR_STRING,		"tcp",
		OPC_NIL);

	/* Each workstation can have only one TPAL module.	*/
	if (op_prg_list_size (proc_record_handle_list_ptr) == 1)
		{
		temp_process_record_handle = (OmsT_Pr_Handle) op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_TAIL);

		/* Obtain the module objid of the tpal module	*/
		oms_pr_attr_get (temp_process_record_handle, "module objid", OMSC_PR_OBJID, &tcp_objid);
	
		/* Free  for holding the record handle	*/
		while (op_prg_list_size (proc_record_handle_list_ptr) > 0)
			op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
		op_prg_mem_free (proc_record_handle_list_ptr);	
		}

	/* Else generate an error message if ODB trace is active */ 
	else if (op_sim_debug () && 
			 op_prg_odb_ltrace_active ("te_errors"))
		{
		op_prg_odb_print_major ("Traffic Engine Error: No or more than one process(es) exist with their protocols as TCP.", OPC_NIL);
		}

	FRET (tcp_objid);
	
	}/* End traf_engine_tcp_module_id_get () */



char*
traf_engine_tpal_addr_get (Objid  tpal_module_id)
	{
	char				temp_str [1052];
	char*				tpal_address 			= OPC_NIL;
	
	/* This function returns the TPAL address of the node on which this process runs */
	/* It dynamically allocates the requisite amount of memory to store the address  */
	FIN (traf_engine_tpal_addr_get (tpal_module_id));
	
	/* Obtain the address assigned to the TPAL layer.	*/
	if ( (tpal_module_id != OPC_OBJID_INVALID) &&
			(op_ima_obj_attr_get (tpal_module_id, "Address", temp_str) == OPC_COMPCODE_SUCCESS))
		{
		/* Allocate memory to store the address */
		tpal_address = (char *) op_prg_mem_alloc ((strlen (temp_str) + 1) * sizeof (char));
		strcpy (tpal_address, temp_str);
		}
	else
		{
		/* There is no tpal address, so return NIL */
		tpal_address = OPC_NIL;
		}
	
	FRET (tpal_address);
	
	}/* End traf_engine_tpal_addr_get () */

void
traf_engine_abort_log_write ()
	{
	static Boolean 	message_already_logged = OPC_FALSE;
	Log_Handle		traf_engine_abort_log_handle;
	
	/** This message is generated when an abort is received by traffic engine **/
	FIN (traf_engine_abort_log_write ());
	/* Initialize a simulation log handle.		*/
	traf_engine_abort_log_handle = op_prg_log_handle_create (OpC_Log_Category_Lowlevel, "Applications", "Traffic Engine", 100);
	
	/* Confirm that this mesage hasn't already been logged once */
	if ( message_already_logged == OPC_FALSE)
		{
		/* Log the message */
		op_prg_log_entry_write (traf_engine_abort_log_handle,
			"SYMPTOM(S):\n"
			" Application Demand is being aborted \n"
			"\n"
			"REASON(S):\n"
			" 1. ABORT indication received from the lower layers\n"
			" 2. This may be due to node failure or network failure\n"	
			"\n"	
			"RESULT(S):\n"
			" The traffic sent and received by the application demand\n"	
			" may be less than expected and the Response Time statistic\n"
			" might not be recorded.Also, the traffic will not resume\n"
			" if recovery is configured in the failure configuration\n"	
			"\n"	
			"SUGGESTION(S):\n"
			" If the failure configuration is intended, this message can\n"
			" be ignored.\n"	
			" \n"	
			" \n"
			" This message will not be repeated.\n");
		
		/* Reset the flag to avoid relogging this message */
		message_already_logged = OPC_TRUE;
		}
	
	
	FOUT;
	} /* End traf_engine_abort_log_write () */
