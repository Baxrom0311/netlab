/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/ip/ip_te_support.ex.c (16615 bytes, 473 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/****************************************/
/*      Copyright (c) 1987-2008       */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/

/* ---- (SECTION_INC) Include Directives ---- */
#include <opnet.h>
#include <ip_addr_v4.h>
#include <ip_rte_v4.h>
#include <ip_rte_support.h>
#include <prg_graph.h>
#include <prg_vector.h>
#include <cspf_defs.h>
#include <ip_te_support.h>
#include <ospf_defs.h>

/* ---- (SECTION_EP) Externed Prototypes --*/
extern void		ospf_area_router_links_lsa_regenerate (OspfT_Area *area_ptr, int intrpt_code);

/* ---- (SECTION_LP) Local Prototypes ---- */
static Compcode
ip_te_resource_avail_check (IpT_Interface_Info* iface_info_ptr, int iface_index, 
					CspfT_Resource_Type resource_type, double resource_value);

/* ---- (SECTION_MD : Macro Definitions) ---- */
/** Macro definitions. **/

/* ---- (SECTION_ECP) Externally Callable Procedures ---- */

Compcode
ip_te_significant_change_notify_register (IpT_Interface_Info* ip_intf_ptr,
										 Prohandle calling_process_handle,
										 void*	state_info_ptr,
										 double	significant_change_factor)
	{
	IpT_Te_Notif_Info*		new_notif_handle 	= OPC_NIL;
	Compcode				proc_exist			= OPC_COMPCODE_FAILURE;
	
	/** Any process can register itself to be notified on 	**/
	/** signifanct change in resoure availability		 	**/
	FIN (ip_te_significant_change_notify_register (ip_intf_ptr, calling_prohandle, state_info, sig_change_factor));

	/* This procedure just creates a list and stores all 	*/
	/* the processes that have registered themselves for	*/
	/* notification. On detecting a significant change the	*/
	/* the processes in this list will be notified			*/
	
	/* First call a process to find this proc handle in the	*/
	/* list. This will make sure that we do not have two	*/
	/* instances of same element in the list. If the process*/
	/* is we will not enter it again.						*/
	proc_exist = ip_te_significant_change_notify_list_find (ip_intf_ptr, calling_process_handle);
	
	if (proc_exist == OPC_COMPCODE_FAILURE)
		{
		/* Process handle is not there in the list. 		*/
		/* Thus add it to the list							*/
		
		/* Create a notification info handle				*/
		new_notif_handle = (IpT_Te_Notif_Info*) op_prg_mem_alloc (sizeof (IpT_Te_Notif_Info));
		
		new_notif_handle->registered_pro_handle = calling_process_handle;
		new_notif_handle->state_info_ptr		= state_info_ptr;
		new_notif_handle->last_adv_value		= OPC_DBL_UNDEF;
		new_notif_handle->sig_change_factor		= significant_change_factor;
		
		/* Insert the notif handle into the list of processes*/
		/* that need to be notified							*/
		if (ip_intf_ptr->notif_proc_lptr == OPC_NIL)
			{
			/* Create the notification process list			*/
			ip_intf_ptr->notif_proc_lptr = op_prg_list_create ();
			}
		
		op_prg_list_insert (ip_intf_ptr->notif_proc_lptr, new_notif_handle,
			OPC_LISTPOS_HEAD);
		}

	FRET (OPC_COMPCODE_SUCCESS)
	}

Compcode
ip_te_resource_reserve (IpT_Rte_Module_Data* ipmd_data_ptr, int iface_index, 
						CspfT_Resource_Type resource_type, double resource_value)
	{
	int		 			index_i, num_registered_procs;
	IpT_Te_Notif_Info*	ith_notif_handle 				= OPC_NIL;
	IpT_Interface_Info*	iface_info_ptr 					= OPC_NIL;

	FIN (ip_te_resource_reserve (ipmd_data_ptr, iface_index, resource_type, resource_value));

	/*	The resources will be reserved on the interface specified. In case of 	*/
	/* sub-interfaces, we will NOT make the reservation on the corresponding	*/
	/* physical interface. This is being done because it is closer to the 		*/
	/* behavior in real world. LSPs are set up as long as the RSVP reservable	*/
	/* bandwidth on the interface allows the LSP's bandwidth.					*/	
	iface_info_ptr = ip_rte_intf_tbl_access (ipmd_data_ptr, iface_index);

	/* Reserves the required resource 	*/
	if (iface_info_ptr == OPC_NIL)
		{
		/* Return with a failure		*/
		FRET (OPC_COMPCODE_FAILURE);
		}

	/* Check for resource availability	*/
	if (ip_te_resource_avail_check (iface_info_ptr, iface_index, 
					resource_type, resource_value) == OPC_COMPCODE_FAILURE)
		{
		/* The requested resource is either not supported or not available 	*/
		/* return failure													*/
		FRET (OPC_COMPCODE_FAILURE);
		}


	/* The requested resource is available - make the reservation			*/
	switch (resource_type)
		{
		case CspfC_Resource_Type_Bandwidth:
			{
			/* Check if the available BW on the specified interface is 	*/
			/* greater than the requested amount						*/			
			iface_info_ptr->avail_bw -= resource_value; /* This  */
			/* value cannot go negative as a check for availability was */
			/* made before reservation									*/

			/* Go through the list of significant change registrations	*/
			/* that have been done and see if there is a significant	*/
			/* change to any of the values since the last advertisement	*/
			num_registered_procs = op_prg_list_size (iface_info_ptr->notif_proc_lptr);
			for (index_i = 0; index_i < num_registered_procs; index_i++)
				{
				/* Look through the list of registered processes and 	*/
				/* check if there has been a significant change in the 	*/
			   /* the bandwidth											*/
				ith_notif_handle = (IpT_Te_Notif_Info*) op_prg_list_access 
								(iface_info_ptr->notif_proc_lptr, index_i);

				/* If the last advertised value has not been initialized*/
				/* do it now											*/
				if (ith_notif_handle->last_adv_value == OPC_DBL_UNDEF)
					{
					ith_notif_handle->last_adv_value = iface_info_ptr->avail_bw + resource_value;
					}

				/* Check if  new_avail_bw is outside the range			*/
				/* (last_value - sig_fac) to last_value + sig_fac		*/
				if ((ith_notif_handle->last_adv_value * 
					(1.0+(ith_notif_handle->sig_change_factor/100.0)) <= iface_info_ptr->avail_bw) ||
					(ith_notif_handle->last_adv_value * 
					(1.0-(ith_notif_handle->sig_change_factor/100.0)) >= iface_info_ptr->avail_bw))
					{
					/* There has been a significant change				*/
					op_intrpt_schedule_process (ith_notif_handle->registered_pro_handle, 
											op_sim_time (), IPTEC_INTRPT_CODE_SIG_CHANGE);

					/* Change the last advertised value to be the 		*/
					/* current value of the available bandwidth			*/
					/* The assumption here is that the notifed process	*/
					/* will advertise the new BW without going through	*/
					/* any other decision processes						*/
					ith_notif_handle->last_adv_value = iface_info_ptr->avail_bw;
					}
				}
			break;
			}

		default:
			{
			/* The delay that is supported is only a static delay and 	*/
			/* so reservation is not going to affect the new requestst 	*/
			/* that come in. so we can just return a SUCCESS code as 	*/
			/* we already checked for support against the max delay		*/
			
			/* And if this was a request for any resource other than	*/
			/* BW or Delay it should have rejected by avail check		*/
			break;
			}
		}

	FRET (OPC_COMPCODE_SUCCESS);
	}

Compcode
ip_te_resource_free (IpT_Rte_Module_Data* ipmd_data_ptr, int iface_index, 
						CspfT_Resource_Type resource_type, double resource_value)
	{
	int		 			index_i, num_registered_procs;
	IpT_Te_Notif_Info*	ith_notif_handle 	= OPC_NIL;
	IpT_Interface_Info*	iface_info_ptr;

	FIN (ip_te_resource_free (ipmd_data_ptr, iface_index, resource_type, resource_value));
	
	/* Get a handle to the specified interface.				*/
	iface_info_ptr = ip_rte_intf_tbl_access (ipmd_data_ptr, iface_index);

	/* Check for an invalid interface index.				*/
	if (iface_info_ptr == OPC_NIL)
		{
		/* Return with a failure							*/
		FRET (OPC_COMPCODE_FAILURE);
		}

	/* The requested resource is available - make the reservation			*/
	switch (resource_type)
		{
		case CspfC_Resource_Type_Bandwidth:
			{
			/* Check if the available BW on the specified interface is 	*/
			/* greater than the requested amount						*/			
			iface_info_ptr->avail_bw += resource_value; /* This  */
			/* value cannot go negative as a check for availability was */
			/* made before reservation									*/

			/* Go through the list of significant change registrations	*/
			/* that have been done and see if there is a significant	*/
			/* change to any of the values since the last advertisement	*/
			num_registered_procs = op_prg_list_size (iface_info_ptr->notif_proc_lptr);
			for (index_i = 0; index_i < num_registered_procs; index_i++)
				{
				/* Look through the list of registered processes and 	*/
				/* check if there has been a significant change in the 	*/
			   /* the bandwidth											*/
				ith_notif_handle = (IpT_Te_Notif_Info*) op_prg_list_access 
								(iface_info_ptr->notif_proc_lptr, index_i);

				/* If the last advertised value has not been initialized*/
				/* do it now											*/
				if (ith_notif_handle->last_adv_value == OPC_DBL_UNDEF)
					{
					ith_notif_handle->last_adv_value = iface_info_ptr->avail_bw - resource_value;
					}

				/* Check if  new_avail_bw is outside the range			*/
				/* (last_value - sig_fac) to last_value + sig_fac		*/
				if ((ith_notif_handle->last_adv_value * 
					(1.0+(ith_notif_handle->sig_change_factor/100.0)) <= iface_info_ptr->avail_bw) ||
					(ith_notif_handle->last_adv_value * 
					(1.0-(ith_notif_handle->sig_change_factor/100.0)) >= iface_info_ptr->avail_bw))
					{
					if (op_pro_valid (ith_notif_handle->registered_pro_handle))
						{
						/* There has been a significant change				*/
						op_intrpt_schedule_process (ith_notif_handle->registered_pro_handle, 
													op_sim_time (), IPTEC_INTRPT_CODE_SIG_CHANGE);
						}
					
					/* Change the last advertised value to be the 		*/
					/* current value of the available bandwidth			*/
					/* The assumption here is that the notifed process	*/
					/* will advertise the new BW without going through	*/
					/* any other decision processes						*/
					ith_notif_handle->last_adv_value = iface_info_ptr->avail_bw;
					}
				}
			break;
			}

		default:
			{
			/* The delay that is supported is only a static delay and 	*/
			/* so reservation is not going to affect the new requestst 	*/
			/* that come in. so we can just return a SUCCESS code as 	*/
			/* we already checked for support against the max delay		*/
			
			/* And if this was a request for any resource other than	*/
			/* BW or Delay it should have rejected by avail check		*/
			break;
			}
		}

	FRET (OPC_COMPCODE_SUCCESS);
	}

/* ---- (SECTION_ICP) Internally Callable Procedures ---- */

static Compcode
ip_te_resource_avail_check (IpT_Interface_Info* iface_info_ptr, int PRG_ARG_UNUSED(iface_index), 
							CspfT_Resource_Type resource_type, double resource_value)
	{

	/** Checks to see if the interface has the requested resources available **/
	FIN (ip_te_resource_avail_check (ip_interface_list_ptr, iface_index, resource_type, resource_value))

	if (iface_info_ptr == OPC_NIL)
		{
		/* Return with a failure		*/
		FRET (OPC_COMPCODE_FAILURE);
		}

	switch (resource_type)
		{
		case CspfC_Resource_Type_Bandwidth:
			/* Check if the available BW on the specified interface is 	*/
			/* greater than the requested amount						*/			
			if (iface_info_ptr->avail_bw >= resource_value)
				{
				/* The resource is available. Return success			*/
				FRET (OPC_COMPCODE_SUCCESS);
				}
			else
				{
				FRET (OPC_COMPCODE_FAILURE);
				}
	
		case CspfC_Resource_Type_Delay:
			/* Currently the delay that is carried is a static value	*/
			/* It does not change during the course of the simulation 	*/
			if (iface_info_ptr->delay <= resource_value)
				{
				/* The requested delay is supported. return success		*/
				FRET (OPC_COMPCODE_SUCCESS);
				}
			else
				{
				/* Using this interface will result in a higher delay	*/
				FRET (OPC_COMPCODE_FAILURE);
				}

		default:	
			{
			/* The requested resource type is not even supported		*/
			FRET (OPC_COMPCODE_FAILURE);
			}

		/* We should have returned something by now						*/
		}

	}


Compcode
ip_te_significant_change_notify_deregister (IpT_Interface_Info* ip_intf_ptr,
													Prohandle calling_process_handle)
	{
	IpT_Te_Notif_Info*		new_notif_handle = OPC_NIL;
	int						list_size = 0;
	int						list_index = 0;
	
	/** This function deregisters the process 				**/
	FIN (ip_te_significant_change_notify_deregister (ip_intf_ptr, calling_prohandle));

	/* This procedure just removes the process handle from	*/
	/* the list of processes that have registered themselves*/
	/* for notification. On detecting a significant change	*/
	/* these processes in this list were to be notified		*/
	
	/* Check if the List of Notif Procs exist				*/
	if (ip_intf_ptr->notif_proc_lptr != OPC_NIL)
		{
		/* Get the size of the list of processes 			*/
		list_size = op_prg_list_size (ip_intf_ptr->notif_proc_lptr);
		
		/* Loop through the processes and find which		*/
		/* process has to be removed from the list			*/
		for (list_index = 0; list_index < list_size; list_index++)
			{
			/* Get the handle to next process				*/
			new_notif_handle = (IpT_Te_Notif_Info*) op_prg_list_access (ip_intf_ptr->notif_proc_lptr, list_index);
	
			
			/* Check if this is the process that needs to	*/
			/* be removed from the list						*/
			if ((new_notif_handle != OPC_NIL) &&
				(op_pro_id (new_notif_handle->registered_pro_handle) == op_pro_id (calling_process_handle)))
				{
				/* We have found a match, remove this 		*/
				/* process from the list, and break the loop*/		
				op_prg_list_remove (ip_intf_ptr->notif_proc_lptr, list_index);
				break;
				}
			}
		}
	
	FRET (OPC_COMPCODE_SUCCESS)
	}

Compcode
ip_te_significant_change_notify_list_find (IpT_Interface_Info* ip_intf_ptr,
													Prohandle calling_process_handle)
	{
	IpT_Te_Notif_Info*		new_notif_handle = OPC_NIL;
	int						list_size = 0;
	int						list_index = 0;
	
	/** This function checks if the process is already		**/
	/** there in the list of procs to be notified 			**/
	FIN (ip_te_significant_change_notify_list_find (ip_intf_ptr, calling_prohandle));

	/* This procedure just removes the process handle from	*/
	/* the list of processes that have registered themselves*/
	/* for notification. On detecting a significant change	*/
	/* these processes in this list were to be notified		*/
	
	/* Check if the List of Notif Procs exist				*/
	if (ip_intf_ptr->notif_proc_lptr != OPC_NIL)
		{
		/* Get the size of the list of processes 			*/
		list_size = op_prg_list_size (ip_intf_ptr->notif_proc_lptr);
		
		/* Loop through all the processes.	*/
		for (list_index = 0; list_index < list_size; list_index++)
			{
			/* Get the handle to next process				*/
			new_notif_handle = (IpT_Te_Notif_Info*) op_prg_list_access (ip_intf_ptr->notif_proc_lptr, list_index);
	
			/* Check if this is match.	*/
			if ((new_notif_handle != OPC_NIL) &&
				(op_pro_id (new_notif_handle->registered_pro_handle) == op_pro_id (calling_process_handle)))
				{
				/* We have found a match, return Success	*/
				FRET (OPC_COMPCODE_SUCCESS)
				}
			}
		}
	
	FRET (OPC_COMPCODE_FAILURE)
	}

double
ip_te_rsvp_max_reservable_bw_get (char *bw_str, double link_bw, double* bw_percent)
	{
	/** This function takes in a string that corresponds to the user	**/
	/** configured bandwidth, and translates it into the correct bw		**/
	/** value. The user may configure the bandwidth in % or in absolute	**/
	/** value. This function will parse the string and perform the		**/
	/** necessary computations. 										**/
	/** THIS FUNCTION IS PRESENT HERE SINCE IT IS CALLED BOTH BY RSVP	**/
	/** AND IP, AND IT IS A TRAFFIC ENGINEERING ATTRIBUTE.				**/
	
	double 			max_res_bw			= 0;
	char*			max_bw_percent_sign	= OPC_NIL;
	double			max_res_bw_percent	= 0;	

	FIN (ip_te_rsvp_max_reservable_bw_get (bw_str, link_bw));
	
	/* Check if the BW is defined in							*/
	
	/* percentage or absolute number							*/
	max_bw_percent_sign = strstr (bw_str, "%");
	
	/* Check if percent sign is there							*/
	if (max_bw_percent_sign)
		{
		/* Truncate the percent sign							*/	
		(*max_bw_percent_sign) = '\0';
		
		/* Get the Max reservable BW percentage					*/
		max_res_bw_percent = strtod (bw_str, OPC_NIL);
		
		max_res_bw = max_res_bw_percent * (link_bw) / 100.0;
		}
	else
		{
		/* BW specified is not in percentage					*/
		/* but an absolute value								*/	
		max_res_bw = strtod (bw_str, OPC_NIL);
		
		max_res_bw_percent = (max_res_bw / link_bw) * 100;
		}

	/* If the calling function has asked for the percentage, 	*/
	/* then set the value in the output argument.				*/
	if (bw_percent != OPC_NIL)
		*bw_percent = max_res_bw_percent;
	
	FRET (max_res_bw);
	}

