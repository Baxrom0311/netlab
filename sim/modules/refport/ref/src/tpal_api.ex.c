/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/tpal/tpal_api.ex.c (23180 bytes, 682 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for traffic_engine.
 */
/****************************************/
/*      Copyright (c) 1995-2008         */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*      7255 Woodmont Av., Suite 250    */
/*     Bethesda, MD 20814, U.S.A.       */
/*        All Rights Reserved.          */
/****************************************/


#include <opnet.h>
#include <oms_pr.h>
#include <tpal_api.h>
#include <tpal_notif_log_support.h>

/** This is an API package for use with TPAL module **/
/** The user will be able to do the following with	**/
/** the provided API:								**/
/** 1. Open a passive TPAL connection.				**/
/** 2. Open an active TPAL connection.				**/
/** 3. Register a service with TPAL.				**/
/** 4. Obtain TPAL session status.					**/
/** Tpal module location and ici creation will be 	**/
/** done automatically.								**/

/* Global Special Values */
const char*		TpalC_Host_Unspec = "Unspecified TPAL Host";
const char*		TpalC_Host_Random = "Random TPAL Host";
const char*		TpalC_Host_Random_Local = "Random, Local TPAL Host";
const char*		TpalC_Host_Random_Remote = "Random, Remote TPAL Host";
int				TpalC_Port_Unspec = -1;
List			TpalC_Service_List;
int				TpalC_Service_List_Init;

/************** Function definitions ****************/
Ici*
tpal_session_open_passive_v2 (Objid 					my_node_objid, 
							  int 						local_port, 
							  char* 					protocol, 
							  char* 					service_name, 
							  void* 					app_id_ptr, 
							  GnaT_Rsvp_Config_Params* 	rsvp_params_ptr,
							  OmsT_Qm_Tos 			 	tos, 
							  int 						appl_type)
	{	
	Ici*	req_ici_ptr = OPC_NIL;
	Objid	tpal_objid;
	
	/* Opens a passive TPAL session */
	FIN (tpal_session_open_passive_v2 ());
	
	/* Find the object id of the tpal module located */
	/* in this node.								 */
	tpal_objid = tpal_objid_discover (my_node_objid);
	
	/*	First create and install an ICI.  This ICI will remain installed for the entire	*/
	/*	session.  After closing, it will be destroyed by the client.					*/
	req_ici_ptr = op_ici_create ("tpal_req");
	if (req_ici_ptr == OPC_NIL)
		{
		tpal_support_error ("Unable to create request ICI.", OPC_NIL, OPC_NIL);
		}
	
	/* Set remote port and flags in request ICI. The remote port	*/
	/* is not known until an active client contacts the passive		*/
	/* client. The flags designate that this is a passive open,		*/
	/*	i.e. opening a connection on a server.						*/
	if (op_ici_attr_set (req_ici_ptr, "flags",				TPALC_OPT_PASSIVE)	== OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (req_ici_ptr, "Remote Address", 	TpalC_Host_Unspec)	== OPC_COMPCODE_FAILURE ||		
		op_ici_attr_set (req_ici_ptr, "Remote Port",		TpalC_Port_Unspec)	== OPC_COMPCODE_FAILURE	||
		op_ici_attr_set (req_ici_ptr, "Local Port",			local_port)			== OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (req_ici_ptr, "Protocol", 			protocol)			== OPC_COMPCODE_FAILURE	||
		op_ici_attr_set (req_ici_ptr, "Service",			service_name)		== OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (req_ici_ptr, "Application ID",		app_id_ptr)			== OPC_COMPCODE_FAILURE ||		
		op_ici_attr_set (req_ici_ptr, "RSVP Parameters",	rsvp_params_ptr)	== OPC_COMPCODE_FAILURE	||
		op_ici_attr_set (req_ici_ptr, "Type of Service",	tos)				== OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (req_ici_ptr, "Application Type",	appl_type)			== OPC_COMPCODE_FAILURE)
		{
		tpal_support_error ("Unable to set up ICI for OPEN command.", OPC_NIL, OPC_NIL);
	  	}	

	/*	Send an interrupt to TPAL with the OPEN request.								*/
	op_ici_install (req_ici_ptr);
	op_intrpt_force_remote (TPALC_CMD_OPEN, tpal_objid);
   	
	FRET (req_ici_ptr);		
	}


Ici*
tpal_session_open_active_v2 (Objid 						my_node_objid, 
							 char* 						remote_address, 	
							 int 						remote_port, 
							 char* 						protocol, 
							 char* 						service_name, 
							 void* 						app_id_ptr, 
							 GnaT_Rsvp_Config_Params* 	rsvp_params_ptr,
							 OmsT_Qm_Tos 			  	tos, 
							 int 						appl_type)
	{	
	Ici*	req_ici_ptr = OPC_NIL;
	Objid	tpal_objid;
	
	/* Opens a passive TPAL session */
	FIN (tpal_session_open_active_v2 ());
	
	/* Find the object id of the tpal module located */
	/* in this node.								 */
	tpal_objid = tpal_objid_discover (my_node_objid);
	
	/*	First create and install an ICI.  This ICI will remain installed for the entire	*/
	/*	session.  After closing, it will be destroyed by the client.					*/
	req_ici_ptr = op_ici_create ("tpal_req");
	if (req_ici_ptr == OPC_NIL)
		{
		tpal_support_error ("Unable to create request ICI.", OPC_NIL, OPC_NIL);
		}
	
	/* Set ports and flags in request ICI. The local port will	*/
	/* set once the TPAL connection will be established.		*/
	if (op_ici_attr_set (req_ici_ptr, "flags",       		TPALC_OPT_ACTIVE) 	== OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (req_ici_ptr, "Local Port",  		TpalC_Port_Unspec)	== OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (req_ici_ptr, "Remote Address", 	remote_address)    	== OPC_COMPCODE_FAILURE	||
		op_ici_attr_set (req_ici_ptr, "Remote Port", 		remote_port)    	== OPC_COMPCODE_FAILURE	||
		op_ici_attr_set (req_ici_ptr, "Protocol", 			protocol)			== OPC_COMPCODE_FAILURE	||
		op_ici_attr_set (req_ici_ptr, "Service",			service_name)		== OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (req_ici_ptr, "Application ID",		app_id_ptr)			== OPC_COMPCODE_FAILURE ||		
		op_ici_attr_set (req_ici_ptr, "RSVP Parameters",	rsvp_params_ptr)	== OPC_COMPCODE_FAILURE	||
		op_ici_attr_set (req_ici_ptr, "Type of Service",	tos)				== OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (req_ici_ptr, "Application Type",	appl_type)			== OPC_COMPCODE_FAILURE)
		{
		tpal_support_error ("Unable to set up ICI for OPEN command.", OPC_NIL, OPC_NIL);
	  	}	

	/*	Send an interrupt to TPAL with the OPEN request. */
	op_ici_install (req_ici_ptr);
	op_intrpt_force_remote (TPALC_CMD_OPEN, tpal_objid);
   	
	FRET (req_ici_ptr);		
	}

Ici*
tpal_session_open_passive (Objid my_node_objid, int local_port, const char* protocol, 
							  const char* service_name, void* app_id_ptr, 
							  GnaT_Rsvp_Config_Params* rsvp_params_ptr,
							  OmsT_Qm_Tos tos)
	{	
	Ici*	req_ici_ptr = OPC_NIL;
	Objid	tpal_objid;
	
	/* Opens a passive TPAL session */
	FIN (tpal_session_open_passive (Objid my_node_objid, int local_port, const char* protocol, 
							  const char* service_name, void* app_id_ptr, 
							  GnaT_Rsvp_Config_Params* rsvp_params_ptr,
							  OmsT_Qm_Tos tos));
	
	/* Find the object id of the tpal module located */
	/* in this node.								 */
	tpal_objid = tpal_objid_discover (my_node_objid);
	
	/*	First create and install an ICI.  This ICI will remain installed for the entire	*/
	/*	session.  After closing, it will be destroyed by the client.					*/
	req_ici_ptr = op_ici_create ("tpal_req");
	if (req_ici_ptr == OPC_NIL)
		{
		tpal_support_error ("Unable to create request ICI.", OPC_NIL, OPC_NIL);
		}
	
	/* Set remote port and flags in request ICI. The remote port	*/
	/* is not known until an active client contacts the passive		*/
	/* client. The flags designate that this is a passive open,		*/
	/*	i.e. opening a connection on a server.						*/
	if (op_ici_attr_set (req_ici_ptr, "flags",				TPALC_OPT_PASSIVE)	== OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (req_ici_ptr, "Remote Address", 	TpalC_Host_Unspec)	== OPC_COMPCODE_FAILURE ||		
		op_ici_attr_set (req_ici_ptr, "Remote Port",		TpalC_Port_Unspec)	== OPC_COMPCODE_FAILURE	||
		op_ici_attr_set (req_ici_ptr, "Local Port",			local_port)			== OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (req_ici_ptr, "Protocol", 			protocol)			== OPC_COMPCODE_FAILURE	||
		op_ici_attr_set (req_ici_ptr, "Service",			service_name)		== OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (req_ici_ptr, "Application ID",		app_id_ptr)			== OPC_COMPCODE_FAILURE ||		
		op_ici_attr_set (req_ici_ptr, "RSVP Parameters",	rsvp_params_ptr)	== OPC_COMPCODE_FAILURE	||
		op_ici_attr_set (req_ici_ptr, "Type of Service",	tos)				== OPC_COMPCODE_FAILURE)
		{
		tpal_support_error ("Unable to set up ICI for OPEN command.", OPC_NIL, OPC_NIL);
	  	}	

	if (strcmp(service_name, GNAC_APP_ACE) ==0)
		{
		if (op_ici_attr_set (req_ici_ptr, "Application Type", GnaC_App_Type_Ace) == OPC_COMPCODE_FAILURE)
			tpal_support_error ("Unable to set up ICI for OPEN command.", OPC_NIL, OPC_NIL);
		}
	
	/*	Send an interrupt to TPAL with the OPEN request.								*/
	op_ici_install (req_ici_ptr);
	op_intrpt_force_remote (TPALC_CMD_OPEN, tpal_objid);
   	
	FRET (req_ici_ptr);		
	}


Ici*
tpal_session_open_active (Objid my_node_objid, const char* remote_address, int remote_port, const char* protocol, 
							  const char* service_name, void* app_id_ptr, 
							  GnaT_Rsvp_Config_Params* rsvp_params_ptr,
							  OmsT_Qm_Tos tos)
	{	
	Ici*	req_ici_ptr = OPC_NIL;
	Objid	tpal_objid;
	
	/* Opens a passive TPAL session */
	FIN (tpal_session_open_active (Objid my_node_objid, const char* remote_address, 
									  int remote_port, const char* protocol, 
									  const char* service_name, void* app_id_ptr, 
									  GnaT_Rsvp_Config_Params* rsvp_params_ptr,
									  OmsT_Qm_Tos tos));
	
	/* Find the object id of the tpal module located */
	/* in this node.								 */
	tpal_objid = tpal_objid_discover (my_node_objid);
	
	/*	First create and install an ICI.  This ICI will remain installed for the entire	*/
	/*	session.  After closing, it will be destroyed by the client.					*/
	req_ici_ptr = op_ici_create ("tpal_req");
	if (req_ici_ptr == OPC_NIL)
		{
		tpal_support_error ("Unable to create request ICI.", OPC_NIL, OPC_NIL);
		}
	
	/* Set ports and flags in request ICI. The local port will	*/
	/* set once the TPAL connection will be established.		*/
	if (op_ici_attr_set (req_ici_ptr, "flags",       		TPALC_OPT_ACTIVE) 	== OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (req_ici_ptr, "Local Port",  		TpalC_Port_Unspec)	== OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (req_ici_ptr, "Remote Address", 	remote_address)    	== OPC_COMPCODE_FAILURE	||
		op_ici_attr_set (req_ici_ptr, "Remote Port", 		remote_port)    	== OPC_COMPCODE_FAILURE	||
		op_ici_attr_set (req_ici_ptr, "Protocol", 			protocol)			== OPC_COMPCODE_FAILURE	||
		op_ici_attr_set (req_ici_ptr, "Service",			service_name)		== OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (req_ici_ptr, "Application ID",		app_id_ptr)			== OPC_COMPCODE_FAILURE ||		
		op_ici_attr_set (req_ici_ptr, "RSVP Parameters",	rsvp_params_ptr)	== OPC_COMPCODE_FAILURE	||
		op_ici_attr_set (req_ici_ptr, "Type of Service",	tos)				== OPC_COMPCODE_FAILURE)
		{
		tpal_support_error ("Unable to set up ICI for OPEN command.", OPC_NIL, OPC_NIL);
	  	}	

	if (strcmp(service_name, GNAC_APP_ACE) ==0)
		{
		if (op_ici_attr_set (req_ici_ptr, "Application Type", GnaC_App_Type_Ace) == OPC_COMPCODE_FAILURE)
			tpal_support_error ("Unable to set up ICI for OPEN command.", OPC_NIL, OPC_NIL);
		}
	
	/*	Send an interrupt to TPAL with the OPEN request. */
	op_ici_install (req_ici_ptr);
	op_intrpt_force_remote (TPALC_CMD_OPEN, tpal_objid);
   	
	FRET (req_ici_ptr);		
	}

	  	
void
tpal_session_close (Objid	my_node_objid)
	{
	Evhandle	evh;
	Objid		tpal_objid;

	/** Send a CLOSE interrupt to TPAL in order to close TPAL connection.	**/	
	FIN (tpal_session_close (my_node_objid));

	/* Find the object id of the tpal module located */
	/* in this node.								 */
	tpal_objid = tpal_objid_discover (my_node_objid);
	
	/* Issue a CLOSE command to local transport. */
	evh = op_intrpt_schedule_remote (op_sim_time (), TPALC_CMD_CLOSE, tpal_objid);
	
	if (op_ev_valid (evh) == OPC_FALSE)
		{
		tpal_support_error ("Unable to schedule remote interrupt for CLOSE command.", OPC_NIL, OPC_NIL);
		}
	
	FOUT;
	}

void
tpal_session_abort (Objid	my_node_objid)
	{
	Evhandle	evh;
	Objid		tpal_objid;

	/** Send a ABORT interrupt to TPAL in order to abort TPAL connection.	**/	
	FIN (tpal_session_abort (my_node_objid));

	/* Find the object id of the tpal module located */
	/* in this node.								 */
	tpal_objid = tpal_objid_discover (my_node_objid);
	
	/* Issue a CLOSE command to local transport. */
	evh = op_intrpt_schedule_remote (op_sim_time (), TPALC_CMD_ABORT, tpal_objid);
	
	if (op_ev_valid (evh) == OPC_FALSE)
		{
		tpal_support_error ("Unable to schedule remote interrupt for CLOSE command.", OPC_NIL, OPC_NIL);
		}
	
	FOUT;
	}


void
tpal_service_register (Objid my_node_objid, const char* protocol, const char* service_name,
						   int port, double popularity)
	{
	Ici*	serv_reg_iciptr;
	Objid	tpal_objid;
	FIN (tpal_service_register (Objid my_node_objid, const char* protocol, const char* service_name,
								    int port, double popularity));
	
	/* Find the object id of the tpal module located */
	/* in this node.								 */
	tpal_objid = tpal_objid_discover (my_node_objid);
	serv_reg_iciptr = op_ici_create ("tpal_serv_reg");

	if (serv_reg_iciptr == OPC_NIL)
	tpal_support_error ("Unable to create ICI for service registration.", OPC_NIL, OPC_NIL);

	/* Set the service parameters.	*/
	op_ici_attr_set (serv_reg_iciptr, "Protocol",		protocol);
	op_ici_attr_set (serv_reg_iciptr, "Service Name",	service_name);
	op_ici_attr_set (serv_reg_iciptr, "Port",			port);
	op_ici_attr_set (serv_reg_iciptr, "Popularity",		popularity);
	op_ici_attr_set (serv_reg_iciptr, "Server Type",	TpalC_Standalone_Server);

	/* Issue the registration command to tpal */
	op_ici_install (serv_reg_iciptr);
	op_intrpt_force_remote (TPALC_CMD_SERV_REG, tpal_objid);
	op_ici_destroy (serv_reg_iciptr);
	
	FOUT;
	}


TpalT_Status
tpal_session_status_get (void)
	{
	int					intrpt_type;
	int					intrpt_code;
	TpalT_Status			session_status = TpalC_Session_Status_Invalid;
	FIN (tpal_session_status_get (void));

	/* Get the interrupt type and code */
	intrpt_type = op_intrpt_type ();
	intrpt_code = op_intrpt_code ();
	
	/* Make sure that this is an interrupt from TPAL */
	if (intrpt_type == OPC_INTRPT_REMOTE)
		{		
		switch (intrpt_code)
			{
			/* Session is ESTABLISHED */
			case TPALC_EV_CONF_OPEN:
			case TPALC_EV_IND_OPEN:
				{
				session_status = TpalC_Session_Estab;
				break;
				}
					
			/* Session is closed */
			case TPALC_EV_CONF_CLOSE:
		  	case TPALC_EV_IND_CLOSE:			
				{
				session_status = TpalC_Session_Closed;
				break;
				}
				
			/* Session is ABORTED */
			case TPALC_EV_IND_ABORT:
				{
				session_status = TpalC_Session_Aborted;
				break;
				}				
				
			/* Not a valid TPAL interrupt */	
			default:
				{
				session_status = TpalC_Session_Status_Invalid;
				break;
				}								
	  		}
		}
	FRET (session_status);
	}
	

char*	
tpal_name_get (Objid my_node_objid)
	{	
	char	tpal_name [256];
	char*	returned_tpal_name = OPC_NIL;
	Objid	tpal_objid;
	
	/* Finds tpal name */
	FIN (tpal_name_get (Objid my_node_objid));

	/* Find the object id of the tpal module located */
	/* in this node.								 */
	tpal_objid = tpal_objid_discover (my_node_objid);
	
	/* Get tpal name */
	op_ima_obj_attr_get (tpal_objid, "Address", tpal_name);
	
	returned_tpal_name = (char*) op_prg_mem_alloc ((strlen (tpal_name) + 1) * sizeof (char));
	strcpy (returned_tpal_name, tpal_name);
	
	/* Return tpal name */
	FRET (returned_tpal_name);
	}


Objid 
tpal_objid_discover (Objid my_node_objid)
	{
	List*			proc_record_handle_list_ptr = OPC_NIL;
	OmsT_Pr_Handle	temp_process_record_handle;
	Objid			tpal_objid;
	void*			dummy_argument;
	TpalT_Info*	tpal_info_ptr = OPC_NIL;
	
	static PrgT_Bin_Hash_Table *	tpal_info_hash_table_ptr = OPC_NIL;
#if defined (OPD_PARALLEL)
	static PrgT_Mt_Spinlock 		tpal_info_hash_lock = PRGC_MT_SPINLOCK_INIT;
#endif

	/* This function locates TPAL module inside a node */
	/* and obtains its object id.					   */
	FIN (tpal_objid_discover ());
	
	/* Prepare a lookup string which is used 	*/
	/* to lookup the object id of TPAL module	*/
	/* located in this node.					*/

	/* Serialize access to this shared hash in the parallel kernel */
	prg_mt_spinlock_acquire (&tpal_info_hash_lock);
	
	/* First check if the table needs to be initialized */	
	if (tpal_info_hash_table_ptr == OPC_NIL)
		{
		tpal_info_hash_table_ptr = (PrgT_Bin_Hash_Table *) prg_bin_hash_table_create (8, sizeof (Objid));
		}
	
	/* Lookup tpal name in the hash table */
	tpal_info_ptr = (TpalT_Info*) prg_bin_hash_table_item_get (tpal_info_hash_table_ptr, (const void *)&my_node_objid);
	
	/* Check if this is the first entry */
	if (tpal_info_ptr == OPC_NIL)
		{
		/* Locate the TPAL module. It must have registered	*/
		/* in the process registry.							*/
		proc_record_handle_list_ptr = op_prg_list_create ();

		/* Obtain the process handles by matching the specific descriptors			*/
		oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr,
			"node objid",	OMSC_PR_OBJID,		my_node_objid,
			"protocol",		OMSC_PR_STRING,		"tpal",
			OPC_NIL);

		/* Each workstation can have only one TPAL module.	*/
		if (op_prg_list_size (proc_record_handle_list_ptr) == 1)
			{
			temp_process_record_handle = (OmsT_Pr_Handle) op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_TAIL);

			/* Obtain the module objid of the tpal module	*/
			oms_pr_attr_get (temp_process_record_handle, "module objid", OMSC_PR_OBJID, &tpal_objid);
	
			/* Insert tpal objid inside the hash table */
			tpal_info_ptr = (TpalT_Info*) op_prg_mem_alloc (sizeof (TpalT_Info));
			tpal_info_ptr->tpal_objid = tpal_objid;
			prg_bin_hash_table_item_insert (tpal_info_hash_table_ptr, 
									  (const void *)&my_node_objid, tpal_info_ptr, &dummy_argument);
			
			/* Deallocate the memory allocated for holding the record handle	*/
			while (op_prg_list_size (proc_record_handle_list_ptr) > 0)
				op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
			op_prg_mem_free (proc_record_handle_list_ptr);	
			}
		else
			{
			tpal_support_error ("No or more than one process(es) exist with their protocols as TPAL.", OPC_NIL, OPC_NIL);
			}
		}
	else
		{
		/* This is not the first entry */
		/* Lookup TPAL objid.		   */
		tpal_objid = tpal_info_ptr->tpal_objid;
		}

	prg_mt_spinlock_release (&tpal_info_hash_lock);	
	
	FRET (tpal_objid);
	}
 
TpalT_Trans_Rec*
tpal_api_trans_rec_from_name (const char* protocol_name, List* transport_lptr)
	{
	int					i, list_size;
	TpalT_Trans_Rec*	trans_rec_ptr = OPC_NIL;
	char				tmp_prot_name [64];
	
	/** Get a customized transport record with the given protocol name	**/
	/** from the local transport identification list.  If no matching	**/
	/** transport record can be found, return NIL.						**/
	FIN (tpal_api_trans_rec_from_name (protocol_name));

	/* Intialize the tmp protocol name.	*/
	strcpy (tmp_prot_name, protocol_name);
	
	/* If the application uses one of the AAL	*/
	/* transports, search with string "aal".	*/
	if ((strcmp (protocol_name, "aal5") == 0) ||
		(strcmp (protocol_name, "aal2") == 0))
		{
		strcpy (tmp_prot_name, "aal");
		}

	list_size = op_prg_list_size (transport_lptr);
	for (i = 0; i < list_size; i++)
		{
		trans_rec_ptr = (TpalT_Trans_Rec*) op_prg_list_access (transport_lptr, i);
		if (trans_rec_ptr != OPC_NIL &&
			strcmp (trans_rec_ptr->name, tmp_prot_name) == 0)
			{
			/* Found the transport record: return. */
			FRET (trans_rec_ptr);
			}
		}

	/* No matching transport record was found.	*/
	FRET (OPC_NIL);
	}


char*
tpal_api_serv_select (TpalT_Trans_Rec* trans_rec_ptr, const char* host_class, 
	const char* service, TpalT_Port port, char* tpal_addr, const char* prot_name)
	{
	TpalT_Service*		serv_rec_ptr;
	List				tmp_list;
	int					i, list_size;
	double				pop_total, selected_pop;
	int					is_local;

	/** Select a server at random from the registry. **/
	FIN (tpal_api_serv_select (trans_rec_ptr, host_class, service, port));

	if (trans_rec_ptr == OPC_NIL)
		{
		/* No matching transport record was found.	*/
		/* as trans_rec_ptr == OPC_NIL.				*/
	
		/* Write a log about unsupported transport protocol */	
		if (service == OPC_NIL)
			{
			/* block variables */
			char	ch_arr [64];
		
			/*	Service name may not be set.				*/
			sprintf (ch_arr, "Unknown app on port# %d", port);
			tpal_open_prot_unsupport_log_write (prot_name, ch_arr);
			}	
		else
			{
			tpal_open_prot_unsupport_log_write (prot_name, service);
			}
	
		FRET (OPC_NIL);
		}
	
	/* Pull appropriate service records into a temporary list. */
	op_prg_list_init (&tmp_list);
	list_size = op_prg_list_size (&TpalC_Service_List);
	pop_total = 0.0;
	for (i = 0; i < list_size; i++)
		{
		/* Access the service record. */
		serv_rec_ptr = (TpalT_Service*) op_prg_list_access (&TpalC_Service_List, i);
		if (serv_rec_ptr == OPC_NIL)
			continue;

		/* Is this the service we're looking for? */
		if (service != OPC_NIL)
			{
			/*	A named service was specified.  Skip to the	*/
			/*	next record if the names and protocols		*/
			/*	don't match.								*/

			if ((serv_rec_ptr->service == OPC_NIL) || 
				(strcmp (service, serv_rec_ptr->service) != 0) ||
				(strcmp (trans_rec_ptr->name, serv_rec_ptr->protocol) != 0))
				continue;
			}
		else
			{
			/* No name was specified.  Skip to the next	*/
			/* record if the ports don't match.			*/
			if ((serv_rec_ptr->port != port) ||
				(strcmp (trans_rec_ptr->name, serv_rec_ptr->protocol) != 0))
				continue;
			}

		/* Should this host be considered? */
		if ((serv_rec_ptr->server_type == TpalC_Standalone_Server) &&
			strcmp (serv_rec_ptr->host, tpal_addr) == 0)
			{
			/* If this host is a stand-alone host   */
			/* (not a LLM node), and if it provides */
			/* services, do not include this node   */
			/* as an eligible server.               */
			continue;	
			}

		is_local = (serv_rec_ptr->net_id == trans_rec_ptr->net_id);
		if ((host_class == TpalC_Host_Random) ||
			(host_class == TpalC_Host_Random_Local && is_local) ||
			(host_class == TpalC_Host_Random_Remote && !is_local))
			{
			/* Yes, put it into the temporary list and update the total popularity. */
			op_prg_list_insert (&tmp_list, serv_rec_ptr, OPC_LISTPOS_TAIL);
			pop_total += serv_rec_ptr->pop;
			}
		}

	/* Make sure at least one host is eligible. */
	list_size = op_prg_list_size (&tmp_list);
	if (list_size == 0)
		{
		/* No servers have been identified which*/
		/* match the request.					*/
		FRET (OPC_NIL);
		}

	/* Now pick a host from the eligible servers. */
	selected_pop = op_dist_uniform (pop_total);
	pop_total = 0.0;
	for (i = 0; i < list_size; i++)
		{
		serv_rec_ptr = (TpalT_Service*) op_prg_list_access (&tmp_list, i);
		if (serv_rec_ptr == OPC_NIL)
			{
			tpal_support_warn ("Unable to access service record for server selection.");
			FRET ((char*) TpalC_Host_Unspec);
			}

		/* Update the running popularity total. */
		pop_total += serv_rec_ptr->pop;

		/* See if this was the selected host. */
		if (selected_pop < pop_total)
			break;
		}

	/* We've found the service record we want.  Return the hostname. */
	FRET (serv_rec_ptr->host);
	}

void
tpal_support_warn (const char* msg)
	{
	/** Print a warning message and resume. **/
	op_prg_odb_print_major ("Warning from transport layer interface process (tpal2):",
	msg, 
	"Additional information may be found in the Simulation Log.",
	OPC_NIL);
	}

void
tpal_support_error (const char* msg1, const char* msg2, const char* msg3)
	{
	/** Generates an error and exits simulation.	**/
	FIN (tpal_support_error (msg1, msg2, msg3));

	op_sim_end ("Error in Discovery Manager Process:", msg1, msg2, msg3);

	FOUT;
	}

