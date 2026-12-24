/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_atm_ima_support.ex.c (30574 bytes, 902 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Support functions for IMA (Inverse Muxing for ATM) feature.   	*/

/****************************************/
/*      Copyright (c) 1987-2008         */
/*     by OPNET Technologies Inc.		*/
/*      (A Delaware Corporation)        */
/*  7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*          All Rights Reserved.        */
/****************************************/

/***** Includes *****/
#include "opnet.h"
#include <ams_atm_interfaces_v3.h>
#include <ams_atm_ima_support.h>
#include "string.h"
#include "stdio.h"


/* Local constants. */
#define	IMA_FAILED_PORT			0
#define	IMA_OPERATIONAL_PORT	1

/* Global parameters. */
Log_Handle		IMA_Sim_Log_Handle;
List*			IMA_Port_Lptr = OPC_NIL;

/* ATM QoS related constants. */
char* atm_qos_class_string [AMSC_QOS_CLASS_COUNT] =
	{"CBR", "RT-VBR", "NRT-VBR", "ABR", "UBR"};
	

/* Local data structure. */
typedef struct
	{
	char* 	ima_group_name;
	List*	member_port_lptr;
	}
ima_group_entry;

typedef struct
	{
	double	ppcdv;
	double	maxctd;
	double	clr;
	}
ima_qos_attr_cache;

typedef struct
	{
	ima_qos_attr_cache		port_qos_attr_cache [AMSC_QOS_CLASS_COUNT];
	}
ima_port_attr_cache;


/* Local function declaration. */
AtmT_Port_Desc*		ams_atm_ima_port_merge (ima_group_entry*, Objid);
Compcode			ams_atm_ima_sup_port_attr_uniform (ima_group_entry*, Objid);
void				ams_atm_ima_sup_global_check (void*, int);
void				ams_atm_ima_initial_link_failure (AtmT_Port_Desc*);
int					ams_atm_ima_flow_map_compare (const void* f1_temp, const void* f2_temp);
/* Function definitions. */
Boolean
ams_atm_ima_member_port (AtmT_Port_Desc* port_desc_ptr, Objid port_conf_objid)
	{
	char				ima_grp_name [256];

	/* Helper function to determine if this supports IMA link group or not. */
	FIN (ams_atm_ima_member_port (port_desc_ptr, port_conf_objid));
	
	/* Check if the port is configured with an IMA link group. */
	op_ima_obj_attr_get (port_conf_objid, "IMA Group Name", ima_grp_name);
	if (!strcmp (ima_grp_name, "Unassigned"))
		FRET (OPC_FALSE);
	
	/* We are part of a IMA link group. Initialize some values. */
	port_desc_ptr->logical_port = OPC_TRUE;
	
	/* Initialize the IMA specific information. */
	port_desc_ptr->ima_desc_ptr = (AtmT_Ima_Data*) op_prg_mem_alloc (sizeof (AtmT_Ima_Data));
	port_desc_ptr->ima_desc_ptr->ima_group_name = (char*) op_prg_mem_alloc 
		(sizeof (char) * (strlen (ima_grp_name) + 1));
	strcpy (port_desc_ptr->ima_desc_ptr->ima_group_name, ima_grp_name);
	port_desc_ptr->ima_desc_ptr->physical_port_count = 1;
	port_desc_ptr->ima_desc_ptr->next_tx_index = 0;
	port_desc_ptr->ima_desc_ptr->member_port_bandwidth = port_desc_ptr->total_bandwidth;
	port_desc_ptr->ima_desc_ptr->per_port_flow_id_lists = OPC_NIL; 
	
	FRET (OPC_TRUE);
	}
	
	
void
ams_atm_ima_ports_grp_configure (AtmT_Port_Data* pdata_ptr, Objid port_conf_table)
	{
	int					port_index, grp_list_index, grp_list_size, entry_list_size, new_array_size, new_port_index;
	AtmT_Port_Desc	 	*port_desc_ptr, *new_port_desc_array;	
	List*				ima_grp_lptr = OPC_NIL;
	Boolean				found, new_array;
	ima_group_entry*	tmp_entry_ptr;
	Objid				port_conf_objid, compound_id_tx, ch_id;
	double				ch_data_rate;
	
	/** This function will initialize any IMA link group configure on this node. **/
	/** If we have a IMA group then the pdata will be updated.   **/
	FIN (ams_atm_ima_ports_grp_configure (pdata_ptr));
	
	/* Loop through the ports and process each one			*/
	for (port_index = 0; port_index < pdata_ptr->port_count; port_index++)
		{
		/* Obtain the i-th port descriptor pointer			*/
		port_desc_ptr = &pdata_ptr->port_array [port_index];

		/* There is a port configuration entry available for this port read it in */
		port_conf_objid = op_topo_child (port_conf_table, OPC_OBJTYPE_GENERIC, port_desc_ptr->port_id);
		
		/* Obtain the transmitter channel's data rate		*/
		/* Get the compound attribute of the channel		*/
		op_ima_obj_attr_get (port_desc_ptr->pttx_id [0], "channel", &compound_id_tx);
		ch_id = op_topo_child (compound_id_tx, OPC_OBJTYPE_PTTXCH, 0);
		op_ima_obj_attr_get (ch_id, "data rate", &ch_data_rate);

		/* The total bandwidth on the port is the data rate	*/
		port_desc_ptr->total_bandwidth = ch_data_rate;
		
		/* See if this is a part of logical link. */
		ams_atm_ima_member_port (port_desc_ptr, port_conf_objid);
		}

	/* Now check to see if we need to merge anyone. */
	for (port_index = 0; port_index < pdata_ptr->port_count; port_index++)
		{
		/* Obtain the i-th port descriptor pointer			*/
		port_desc_ptr = &pdata_ptr->port_array [port_index];

		if (port_desc_ptr->logical_port != OPC_TRUE)
			{
			continue;
			}

		/* Cache this info. */
		if (!ima_grp_lptr)
			{
			/* First ima group on this node. */
			ima_grp_lptr = op_prg_list_create ();
			
			/* Cache it. */
			tmp_entry_ptr = (ima_group_entry*) op_prg_mem_alloc (sizeof (ima_group_entry));
			tmp_entry_ptr->member_port_lptr = op_prg_list_create ();
			op_prg_list_insert (ima_grp_lptr, tmp_entry_ptr, OPC_LISTPOS_HEAD);
			}
		else
			{
			/* See if we have a matching link group in the cache. */
			grp_list_size = op_prg_list_size (ima_grp_lptr);
			for (grp_list_index=0, found=OPC_FALSE; grp_list_index < grp_list_size; grp_list_index++)
				{
				tmp_entry_ptr = (ima_group_entry*) op_prg_list_access (ima_grp_lptr, grp_list_index);
				
				/* Compare the IMA link group name. */
				if (!strcmp (tmp_entry_ptr->ima_group_name, port_desc_ptr->ima_desc_ptr->ima_group_name))
					{
					/* Found the match. */
					found = OPC_TRUE;
			
					break;	
					}
				}
		
			if (!found)
				{
				/* Create a new entry. */
				tmp_entry_ptr = (ima_group_entry*) op_prg_mem_alloc (sizeof (ima_group_entry));
				tmp_entry_ptr->member_port_lptr = op_prg_list_create ();
				op_prg_list_insert (ima_grp_lptr, tmp_entry_ptr, OPC_LISTPOS_HEAD);
				}
			}
			
		/* Cache the newest entry. */
		op_prg_list_insert (tmp_entry_ptr->member_port_lptr, port_desc_ptr, OPC_LISTPOS_TAIL);
		tmp_entry_ptr->ima_group_name = port_desc_ptr->ima_desc_ptr->ima_group_name;
		}
	
	/* We are done sorting through the ima group entries. */
	if (!ima_grp_lptr)
		FOUT; /* No entries. */
	
	/* We do not care if the group only has one member port. In case we have multiport group, */
	/* reorganize the array so every one sees the updated one. */
	new_array = OPC_FALSE;
	new_array_size = pdata_ptr->port_count;
	grp_list_size = op_prg_list_size (ima_grp_lptr);
	for (grp_list_index=0; grp_list_index < grp_list_size; grp_list_index++)
		{
		tmp_entry_ptr = (ima_group_entry*) op_prg_list_access (ima_grp_lptr, grp_list_index);
		
		entry_list_size = op_prg_list_size (tmp_entry_ptr->member_port_lptr);
		if (entry_list_size < 2)
			{
			/* Single member group. Remove it. */
			tmp_entry_ptr = (ima_group_entry*) op_prg_list_remove (ima_grp_lptr, grp_list_index);
			port_desc_ptr = (AtmT_Port_Desc*) op_prg_list_remove (tmp_entry_ptr->member_port_lptr, OPC_LISTPOS_HEAD);
			
			/* Not a logical port, really. */
			port_desc_ptr->logical_port = OPC_FALSE;
			op_prg_mem_free (tmp_entry_ptr->member_port_lptr);
			op_prg_mem_free (tmp_entry_ptr);
			
			grp_list_size--;
			grp_list_index--;
			continue;
			}
		
		/* We will have to create a new array to replace the original. */
		new_array = OPC_TRUE;
		new_array_size -= (--entry_list_size);
		}
	
	if (!new_array)
		FOUT; /* No multiport entries. */
	
	/* Prepare the new logical port array. */
	new_port_desc_array = (AtmT_Port_Desc*) op_prg_mem_alloc (new_array_size * sizeof (AtmT_Port_Desc));
	new_port_index = 0;
	for (port_index = 0; port_index < pdata_ptr->port_count; port_index++)
		{
		/* Obtain the i-th port descriptor pointer			*/
		port_desc_ptr = &pdata_ptr->port_array [port_index];

		if (port_desc_ptr->logical_port != OPC_TRUE)
			{
			/* A physical port which can be used as is.  Copy! */
			op_prg_mem_copy (port_desc_ptr, 
				&new_port_desc_array [new_port_index++], sizeof (AtmT_Port_Desc));
			}
		}
	
	/* Now for the logical port... */
	grp_list_size = op_prg_list_size (ima_grp_lptr);
	for (grp_list_index=0; grp_list_index < grp_list_size; grp_list_index++)
		{
		tmp_entry_ptr = (ima_group_entry*) op_prg_list_access (ima_grp_lptr, grp_list_index);
		
		/* Check for error conditions. */
		ams_atm_ima_sup_port_attr_uniform (tmp_entry_ptr, port_conf_table);
		
		/* Merge the ports within this IMA group. */
		port_desc_ptr = ams_atm_ima_port_merge (tmp_entry_ptr, port_conf_table);
		
		/* Insert the logical port into the array. */
		op_prg_mem_copy (port_desc_ptr, 
			&new_port_desc_array [new_port_index++], sizeof (AtmT_Port_Desc));
		
		/* Insert the entry into the global list. */
		op_prg_list_insert (IMA_Port_Lptr, &new_port_desc_array [new_port_index-1], OPC_LISTPOS_TAIL);
		}
	
	/* Clean up. */
	op_prg_list_free (ima_grp_lptr);
	op_prg_mem_free (ima_grp_lptr);
	
	/* Clean up the old array. */
	op_prg_mem_free (pdata_ptr->port_array);
	
	/* Assign the new array to the global info struct. */
	pdata_ptr->port_count = new_array_size;
	pdata_ptr->port_array = new_port_desc_array;
	
	FOUT;
	}


Compcode
ams_atm_ima_sup_port_attr_uniform (ima_group_entry* entry_ptr, Objid port_conf_table)
	{
	int						group_size, port_index, param_index;
	AtmT_Port_Desc	 		*port_desc_ptr;
	Objid					port_conf_objid, qos_parms_objid, qos_parms_child_id,
								qos_category_child_objid, parms_objid;
	ima_port_attr_cache 	ima_port_cache;
	double					ppcdv, maxctd, clr;
	static	Boolean			error_log_initialized = OPC_FALSE;
	
	/* Check for per-port attribute uniformness and issue warning if different. */
	FIN (ams_atm_ima_sup_port_attr_uniform (entry_ptr, port_conf_table));
	
	/* Initialize the error log. */
	if (!error_log_initialized)
		{
		error_log_initialized = OPC_TRUE;
		
		IMA_Sim_Log_Handle = op_prg_log_handle_create (
			OpC_Log_Category_Configuration, "ATM", "Setup", 10);
		}
	
	/* Iterate through the member ports and compare attr by attr. */
	group_size = op_prg_list_size (entry_ptr->member_port_lptr);
	for (port_index=0; port_index < group_size; port_index++)
		{
		port_desc_ptr = (AtmT_Port_Desc*) op_prg_list_access (entry_ptr->member_port_lptr, port_index);
		
		/* There is a port configuration entry available for this port read it in */
		port_conf_objid = op_topo_child (port_conf_table, OPC_OBJTYPE_GENERIC, port_desc_ptr->port_id);
		op_ima_obj_attr_get (port_conf_objid, "QoS Parameters", &qos_parms_objid);
		qos_parms_child_id = op_topo_child (qos_parms_objid, OPC_OBJTYPE_GENERIC, 0);
		
		for (param_index=0; param_index < AMSC_QOS_CLASS_COUNT; param_index++)
			{
			/* Access each QoS class. */
			op_ima_obj_attr_get (qos_parms_child_id, atm_qos_class_string [param_index], &parms_objid);
			qos_category_child_objid = op_topo_child (parms_objid, OPC_OBJTYPE_GENERIC, 0);
			
			/* For different qos class, cache it or compare. */
			op_ima_obj_attr_get (qos_category_child_objid, "ppCDV", &ppcdv);
			op_ima_obj_attr_get (qos_category_child_objid, "maxCTD", &maxctd);
			op_ima_obj_attr_get (qos_category_child_objid, "CLR", &clr);
			
			if (port_index == 0)
				{
				/* First port.  Cache it. */
				ima_port_cache.port_qos_attr_cache [param_index].ppcdv = ppcdv;
				ima_port_cache.port_qos_attr_cache [param_index].maxctd = maxctd;
				ima_port_cache.port_qos_attr_cache [param_index].clr = clr;
				}
			else
				{
				/* Compare the value with the cached value. */
				if ((ima_port_cache.port_qos_attr_cache [param_index].ppcdv != ppcdv) ||
					(ima_port_cache.port_qos_attr_cache [param_index].maxctd != maxctd) ||
					(ima_port_cache.port_qos_attr_cache [param_index].clr != clr))
					{
					/* Non matching attribute values. */
					op_prg_log_entry_write (IMA_Sim_Log_Handle,
						"SYMPTOM(S):\n"
						"The ports in one IMA link group have different QoS parameters configured.\n"
						"SUGGESTIONS:\n"
						"Make sure the ports in the same group have the same configurations. The\n"
						"parameters from the lowest indexed port will be used by default.");
					}
				}
			}
		}
	
	FRET (OPC_COMPCODE_SUCCESS);
	}
	

AtmT_Port_Desc*
ams_atm_ima_port_merge (ima_group_entry* entry_ptr, Objid port_conf_table)
	{
	int					group_size, port_index, tmp_lead_port_id, lead_port_index, i;
	AtmT_Port_Desc	 	*port_desc_ptr, *lead_port_desc_ptr;
	Objid*				tmp_objid_array;
	int*				tmp_int_array;
	double				port_drate;
	Boolean				drate_different = OPC_FALSE;
	Objid				compound_id_tx, ch_id;
	
	/* Merge the member ports into the lead port to form a single logical port. */
	FIN (ams_atm_ima_port_merge (entry_ptr, port_conf_table));
	
	/* Initialize the global list if not done yet. */
	if (!IMA_Port_Lptr)
		{
		IMA_Port_Lptr = op_prg_list_create ();
		
		/* Also schedule to see the final picture. */
		op_intrpt_schedule_call (0.0, 0, ams_atm_ima_sup_global_check, OPC_NIL);
		}
	
	/* Iterate through the member ports to determine the lead port. */
	group_size = op_prg_list_size (entry_ptr->member_port_lptr);
	for (port_index=0; port_index < group_size; port_index++)
		{
		port_desc_ptr = (AtmT_Port_Desc*) op_prg_list_access (entry_ptr->member_port_lptr, port_index);
		
		if (port_index == 0)
			{
			/* first time around. */
			tmp_lead_port_id = port_desc_ptr->port_id;
			lead_port_index = 0;
			port_drate = port_desc_ptr->total_bandwidth;
			
			continue;
			}
		
		if (port_desc_ptr->port_id < tmp_lead_port_id)
			{
			/* new lead port candidate. */
			tmp_lead_port_id = port_desc_ptr->port_id;
			lead_port_index = port_index;
			}
		
		/* Check the error conditions here by comparing the common attribute values. */
		if (port_desc_ptr->total_bandwidth != port_drate)
			{
			op_prg_log_entry_write (IMA_Sim_Log_Handle,
				"SYMPTOM(S):\n"
				"The ports in one IMA link group have different datarates configured.\n"
				"SUGGESTIONS:\n"
				"Make sure the ports in the same group have the same configurations. The\n"
				"parameters from the lowest indexed port will be used by default.");

			drate_different = OPC_TRUE;
			}
		}
	
	/* Access the lead port. */
	lead_port_desc_ptr = (AtmT_Port_Desc*) op_prg_list_remove (entry_ptr->member_port_lptr, lead_port_index);
	
	/* Take care of the datarate difference here. */
	if (drate_different)
		{
		port_drate = lead_port_desc_ptr->total_bandwidth;
	
		for (port_index=0; port_index < group_size-1; port_index++)
			{
			port_desc_ptr = (AtmT_Port_Desc*) op_prg_list_access (entry_ptr->member_port_lptr, port_index);
			
			/* Reset the transmitter /receiver channel drate accordingly. */
			op_ima_obj_attr_get (port_desc_ptr->pttx_id [0], "channel", &compound_id_tx);
			ch_id = op_topo_child (compound_id_tx, OPC_OBJTYPE_PTTXCH, 0);
			op_ima_obj_attr_set (ch_id, "data rate", port_drate);
			
			op_ima_obj_attr_get (port_desc_ptr->ptrx_id [0], "channel", &compound_id_tx);
			ch_id = op_topo_child (compound_id_tx, OPC_OBJTYPE_PTRXCH, 0);
			op_ima_obj_attr_set (ch_id, "data rate", port_drate);
			}
		}
		
	/* Prepare the lead port for merge. */
	lead_port_desc_ptr->ima_desc_ptr->physical_port_count = group_size;
	
	/* Link ID array. */
	tmp_objid_array = (Objid*) op_prg_mem_alloc (group_size * sizeof (Objid));
	tmp_objid_array [0] = lead_port_desc_ptr->link_id [0];
	op_prg_mem_free (lead_port_desc_ptr->link_id);
	lead_port_desc_ptr->link_id = tmp_objid_array;
	
	/* PTTX ID array. */
	tmp_objid_array = (Objid*) op_prg_mem_alloc (group_size * sizeof (Objid));
	tmp_objid_array [0] = lead_port_desc_ptr->pttx_id [0];
	op_prg_mem_free (lead_port_desc_ptr->pttx_id);
	lead_port_desc_ptr->pttx_id = tmp_objid_array;

	/* PTRX ID array. */
	tmp_objid_array = (Objid*) op_prg_mem_alloc (group_size * sizeof (Objid));
	tmp_objid_array [0] = lead_port_desc_ptr->ptrx_id [0];
	op_prg_mem_free (lead_port_desc_ptr->ptrx_id);
	lead_port_desc_ptr->ptrx_id = tmp_objid_array;

	/* trans_in_stream_index array. */
	tmp_int_array = (int*) op_prg_mem_alloc (group_size * sizeof (int));
	tmp_int_array [0] = lead_port_desc_ptr->trans_in_stream_index [0];
	op_prg_mem_free (lead_port_desc_ptr->trans_in_stream_index);
	lead_port_desc_ptr->trans_in_stream_index = tmp_int_array;
	
	/* sw_out_stream_index array. */
	tmp_int_array = (int*) op_prg_mem_alloc (group_size * sizeof (int));
	tmp_int_array [0] = lead_port_desc_ptr->sw_out_stream_index [0];
	op_prg_mem_free (lead_port_desc_ptr->sw_out_stream_index);
	lead_port_desc_ptr->sw_out_stream_index = tmp_int_array;
	
	/* atm_link_static_util_shandle */
	op_prg_mem_free (lead_port_desc_ptr->atm_link_static_util_shandle);
	lead_port_desc_ptr->atm_link_static_util_shandle = (Stathandle*) op_prg_mem_alloc (group_size * sizeof (Stathandle));
	
	/* atm_link_static_util_shandle_mbps */
	op_prg_mem_free (lead_port_desc_ptr->atm_link_static_util_shandle_mbps);
	lead_port_desc_ptr->atm_link_static_util_shandle_mbps = (Stathandle*) op_prg_mem_alloc (group_size * sizeof (Stathandle));

	/* For QoS stathandles. */
	for (i=0; i < 5; i++)
		{
		op_prg_mem_free (lead_port_desc_ptr->atm_link_static_qos_class_util_shandle [i]);
		lead_port_desc_ptr->atm_link_static_qos_class_util_shandle [i] = 
			(Stathandle*) op_prg_mem_alloc (group_size * sizeof (Stathandle));
		
		op_prg_mem_free (lead_port_desc_ptr->atm_link_static_qos_class_util_shandle_mbps [i]);
		lead_port_desc_ptr->atm_link_static_qos_class_util_shandle_mbps [i] = 
			(Stathandle*) op_prg_mem_alloc (group_size * sizeof (Stathandle));	
		}
	
	/* port_status_array. */
	lead_port_desc_ptr->ima_desc_ptr->port_status_array = (int*) op_prg_mem_alloc (group_size * sizeof (int));
	for (i=0; i < group_size; i++)
		{
		/* Initialized to be operational. */
		lead_port_desc_ptr->ima_desc_ptr->port_status_array [i] = IMA_OPERATIONAL_PORT;
		}
	
	/* Merge information into the lead port. */
	port_index = 1;
	while (op_prg_list_size (entry_ptr->member_port_lptr))
		{
		port_desc_ptr = (AtmT_Port_Desc*) op_prg_list_remove (entry_ptr->member_port_lptr, OPC_LISTPOS_HEAD);
		
		/* Take care of the bandwidth information here. */
		lead_port_desc_ptr->total_bandwidth += port_desc_ptr->total_bandwidth;

		/* Transfer array information. */
		lead_port_desc_ptr->link_id [port_index] = port_desc_ptr->link_id [0];
		lead_port_desc_ptr->pttx_id [port_index] = port_desc_ptr->pttx_id [0];
		lead_port_desc_ptr->ptrx_id [port_index] = port_desc_ptr->ptrx_id [0];
		lead_port_desc_ptr->trans_in_stream_index [port_index] = port_desc_ptr->trans_in_stream_index [0];
		lead_port_desc_ptr->sw_out_stream_index [port_index] = port_desc_ptr->sw_out_stream_index [0];
		
		/* Free the dynamic arrays. */
		op_prg_mem_free (port_desc_ptr->link_id);
		op_prg_mem_free (port_desc_ptr->pttx_id);
		op_prg_mem_free (port_desc_ptr->ptrx_id);
		op_prg_mem_free (port_desc_ptr->trans_in_stream_index);
		op_prg_mem_free (port_desc_ptr->sw_out_stream_index);
		op_prg_mem_free (port_desc_ptr->atm_link_static_util_shandle);
		op_prg_mem_free (port_desc_ptr->atm_link_static_util_shandle_mbps);
	
		for (i=0; i < 5; i++)
			{
			op_prg_mem_free (port_desc_ptr->atm_link_static_qos_class_util_shandle [i]);
			op_prg_mem_free (port_desc_ptr->atm_link_static_qos_class_util_shandle_mbps [i]);
			}

		/* Free the parent structure. */
		op_prg_mem_free (port_desc_ptr->ima_desc_ptr->ima_group_name);
		op_prg_mem_free (port_desc_ptr->ima_desc_ptr);
		
		/* Next port! */
		port_index++;
		}
	
	/* Find any link that was failed using the GUI support (<= time 0). */
	ams_atm_ima_initial_link_failure (lead_port_desc_ptr);
	
	/* Dynamic bandwidth information needs to be initialized. */
	lead_port_desc_ptr->ima_desc_ptr->current_total_bandwidth = lead_port_desc_ptr->total_bandwidth;
	
	/* Clean up. */
	op_prg_mem_free (entry_ptr->member_port_lptr);
	
	FRET (lead_port_desc_ptr);
	}


int		
ams_atm_ima_outstrm_get (AtmT_Port_Desc* port, int* next_tx_index_ptr)
	{
	int		next_phy_port_index, loop_counter;
	
	/* Helper function to find the outsream among physical member ports. */
	FIN (ams_atm_ima_outstrm_get (port));
	
	/* If we are completely failed, it makes no sense to iterate through the list. */
	if (port->ima_desc_ptr->current_total_bandwidth == 0.0)
		{
		if (next_tx_index_ptr != OPC_NIL)
			*next_tx_index_ptr = 0; 
		FRET (port->sw_out_stream_index [0]);
		}
	
	/* Logical port.  Find the next transmitter in a simple round-robin fasion. */
	loop_counter = 0;
	
	do 	{
		next_phy_port_index = (port->ima_desc_ptr->next_tx_index++) % 
			(port->ima_desc_ptr->physical_port_count);
		
		if (loop_counter++ > port->ima_desc_ptr->physical_port_count)
			{
			/* No operational port here. Error! */
			op_sim_end ("Failed port is being used for cell transmission.","","","");
			}
	}	while (port->ima_desc_ptr->port_status_array [next_phy_port_index] != IMA_OPERATIONAL_PORT);
	/* Check for failed port. */	
	
	if (next_tx_index_ptr != OPC_NIL)
		*next_tx_index_ptr = next_phy_port_index; 
	FRET (port->sw_out_stream_index [next_phy_port_index]);
	}
		

Compcode
ams_atm_ima_check_link_failure (AtmT_Port_Desc* pdesc_ptr, Objid failure_objid, Boolean* complete_failure)
	{
	int		index;
	
	/* Check if any of the member links are failed and make adjustments. */
	FIN (ams_atm_ima_check_link_failure (failure_objid, complete_failure));
	
	/* Compare the link objids. */
	for (index=0; index < pdesc_ptr->ima_desc_ptr->physical_port_count; index++)
		{
		if (pdesc_ptr->link_id [index] == failure_objid)
			{
			/* We have the match. Keep track of how many so far. */
			if (pdesc_ptr->ima_desc_ptr->port_status_array [index] != IMA_OPERATIONAL_PORT)
				{
				/* Multiple failure. Do nothing. */
				}
			else
				{
				/* Record which link failed. */
				pdesc_ptr->ima_desc_ptr->port_status_array [index] = IMA_FAILED_PORT;
				pdesc_ptr->ima_desc_ptr->current_total_bandwidth -= 
					pdesc_ptr->ima_desc_ptr->member_port_bandwidth;
				
				/* Also update the available bandwidth so CAC will be seeing the effective BW. */
				pdesc_ptr->avail_bandwidth_out -= pdesc_ptr->ima_desc_ptr->member_port_bandwidth;
				pdesc_ptr->avail_bandwidth_in -= pdesc_ptr->ima_desc_ptr->member_port_bandwidth;
				pdesc_ptr->avail_shared_bandwidth -= pdesc_ptr->ima_desc_ptr->member_port_bandwidth;
				}
				
			/* How many so far? */
			if (pdesc_ptr->ima_desc_ptr->current_total_bandwidth == 0.0)
				{
				/* A complete failure. */
				*complete_failure = OPC_TRUE;
				}
			else
				{
				*complete_failure = OPC_FALSE;
				}
				
			/* It checks! */  
			FRET (OPC_COMPCODE_SUCCESS);
			}
		}
	
	FRET (OPC_COMPCODE_FAILURE);
	}
	
			
Compcode
ams_atm_ima_check_link_recovery (AtmT_Port_Desc* pdesc_ptr, Objid recovered_objid, Boolean* complete_failure)
	{
	int				index;
	
	/* Check to see if one of the member links have recovered. */
	FIN (ams_atm_ima_check_link_recovery (pdesc_ptr, recovered_objid, complete_failure));
	
	/* Compare the link objids. */
	for (index=0; index < pdesc_ptr->ima_desc_ptr->physical_port_count; index++)
		{
		if (pdesc_ptr->link_id [index] == recovered_objid)
			{
			/* Match! */
			if (pdesc_ptr->ima_desc_ptr->port_status_array [index] == IMA_OPERATIONAL_PORT)
				{
				/* Multiple recovery! */
				}
			else
				{
				/* Reset the data values. */
				pdesc_ptr->ima_desc_ptr->port_status_array [index] = IMA_OPERATIONAL_PORT;
				pdesc_ptr->ima_desc_ptr->current_total_bandwidth += pdesc_ptr->ima_desc_ptr->member_port_bandwidth;
				
				/* Also update the available bandwidth so CAC will be seeing the effective BW. */
				pdesc_ptr->avail_bandwidth_out += pdesc_ptr->ima_desc_ptr->member_port_bandwidth;
				pdesc_ptr->avail_bandwidth_in += pdesc_ptr->ima_desc_ptr->member_port_bandwidth;
				pdesc_ptr->avail_shared_bandwidth += pdesc_ptr->ima_desc_ptr->member_port_bandwidth;
				}

			/* Are we emerging from a complete failure? */
			if (pdesc_ptr->ima_desc_ptr->current_total_bandwidth == pdesc_ptr->ima_desc_ptr->member_port_bandwidth)
				{
				/* It was a complete failure. */
				*complete_failure = OPC_TRUE;
				}
			else
				{
				*complete_failure = OPC_FALSE;
				}
			
			/* Found a match. */
			FRET (OPC_COMPCODE_SUCCESS);
			}
		}
	
	FRET (OPC_COMPCODE_FAILURE);
	}


void			
ams_atm_ima_sup_global_check (void* dummy_ptr, int dummy)
	{
	int					list_size, list_index, second_index, pair_count, i, j;
	AtmT_Port_Desc	 	*tmp_pdesc_ptr, *other_pdesc_ptr;
	char*				error_msg = "Error with the configuration of IMA link group!";
	Boolean				link_match;
	
	/* Check as we add IMA logical ports to the global list. */
	/* Only check at this point is to see two logical ports sharing */
	/* any link should have the exact same set of links. */
	FIN (ams_atm_ima_sup_global_check (dummy_ptr, dummy));
	
	list_size = op_prg_list_size (IMA_Port_Lptr);
	
	/* Odd number of entries indicates error. */
	if (list_size % 2 != 0)
		op_sim_end (error_msg,"","","");
	
	for (list_index=0,pair_count=0; list_index < list_size-1; list_index++)
		{
		tmp_pdesc_ptr = (AtmT_Port_Desc*) op_prg_list_access (IMA_Port_Lptr, list_index);
		
		/* Compare this with other to see any matching ones. */
		for (second_index=list_index+1; second_index < list_size; second_index++)
			{
			other_pdesc_ptr = (AtmT_Port_Desc*) op_prg_list_access (IMA_Port_Lptr, second_index);
			
			/* Check the size of the link group first. */
			if (tmp_pdesc_ptr->ima_desc_ptr->physical_port_count != 
				other_pdesc_ptr->ima_desc_ptr->physical_port_count)
				{
				/* Cannot be a pair. */
				continue;
				}
			
			link_match = OPC_FALSE;
			for (i=0; i < tmp_pdesc_ptr->ima_desc_ptr->physical_port_count; i++)
				{
				/* See if we have matching link objid common for the entries. */
				if (tmp_pdesc_ptr->link_id [0] == other_pdesc_ptr->link_id [i])
					{
					/* We have a common link between the two ports. */
					link_match = OPC_TRUE;
					break;
					}
				}
			
			if (!link_match)
				continue;
			
			/* We have at least a common link see if we have the whole group match. */
			for (i=0; i < tmp_pdesc_ptr->ima_desc_ptr->physical_port_count; i++)
				{
				link_match = OPC_FALSE;
				for (j=0; j < tmp_pdesc_ptr->ima_desc_ptr->physical_port_count; j++)
					{
					/* See if we have matching link objid common for the entries. */
					if (tmp_pdesc_ptr->link_id [i] == other_pdesc_ptr->link_id [j])
						{
						/* We have a common link between the two ports. */
						link_match = OPC_TRUE;
						break;
						}
					}
				
				if (!link_match)
					{
					/* We have a problem. */
					op_sim_end (error_msg,"","","");
					}
				}
			
			/* We are here because we had a matching pair. */
			pair_count++;
			}
		}
	
	/* See if we have full pairing. */
	if (2 * pair_count != list_size)
		{
		/* We have a problem. */
		op_sim_end (error_msg,"","","");
		}
	
	FOUT;
	}
			
			
void
ams_atm_ima_initial_link_failure (AtmT_Port_Desc* pdesc_ptr)
	{
	int			index;
	Boolean		condition;
	
	/* Check if any of the member links are failed and make adjustments. */
	FIN (ams_atm_ima_initial_link_failure (pdesc_ptr));
	
	/* Check the initial value of the condition attribute. */
	for (index=0; index < pdesc_ptr->ima_desc_ptr->physical_port_count; index++)
		{
		op_ima_obj_attr_get (pdesc_ptr->link_id [index], "condition", &condition);
		
		if (OPC_BOOLINT_DISABLED == condition)
			{
			/* We have an initially failed link. */
			
			/* Record which link failed. */
			pdesc_ptr->ima_desc_ptr->port_status_array [index] = IMA_FAILED_PORT;
			pdesc_ptr->total_bandwidth -= pdesc_ptr->ima_desc_ptr->member_port_bandwidth;
			}
		}
	
	FOUT;
	}


int			
ams_atm_ima_num_active_ports_get (AtmT_Ima_Data* ima_desc_ptr)
	{
    int		num_active_ports; 
	
	/* Returns the number of active ports inside an IMA link */
	FIN (ams_atm_ima_num_active_ports_get()); 
	
	if (ima_desc_ptr->member_port_bandwidth > 0)
		{
		num_active_ports = ima_desc_ptr->current_total_bandwidth / 
			ima_desc_ptr->member_port_bandwidth; 
		}
	
	FRET (num_active_ports); 
	}

int
ams_atm_ima_flow_map_compare (const void* f1_temp, const void* f2_temp)
	{
	const AtmT_Ima_Flow_Pair* f1 = (const AtmT_Ima_Flow_Pair*) f1_temp; 
	const AtmT_Ima_Flow_Pair* f2 = (const AtmT_Ima_Flow_Pair*) f2_temp; 
	
	/* Function used as a criterion for an op_prg_list_elem_find() */
	/* call inside the function ip_rte_flow_map_search ().         */
	FIN (ams_atm_ima_flow_map_compare ()); 
	
	if (f1->in_flow == f2->in_flow)
		{
		FRET (0); 
		}
	else if (f1->in_flow < f2->in_flow)
		{
		FRET (1); 
		}
	else
		{
		FRET (-1); 
		}
	}

void
ams_atm_ima_flow_id_swap (OmsT_Bgutil_Tracer_Packet_Info* trc_pkt_info_ptr, 
				AtmT_Ima_Data* ima_desc_ptr, int phy_port_index)
	{
	AtmT_Ima_Flow_Pair			compare_flow_pair; 
	AtmT_Ima_Flow_Pair			*found_flow_pair_ptr; 
	AtmT_Ima_Flow_Pair			*new_flow_pair_ptr; 
	int							i;
	
	FIN (ams_atm_ima_flow_id_swap (trc_pkt_info_ptr, port_desc_ptr)); 
	
	/* physical_port_count cannot be 0 at this point */
	if (ima_desc_ptr->per_port_flow_id_lists == OPC_NIL)
		{
		ima_desc_ptr->per_port_flow_id_lists = (List**) op_prg_mem_alloc (ima_desc_ptr->physical_port_count *
			sizeof (List*)); 
		
		/* Once allocated, we need to initialize each per-port list */
		for (i = 0; i< ima_desc_ptr->physical_port_count; i++)
			{
			ima_desc_ptr->per_port_flow_id_lists [i] = OPC_NIL; 
			}
		}
		
	if (ima_desc_ptr->per_port_flow_id_lists [phy_port_index] == OPC_NIL)
		ima_desc_ptr->per_port_flow_id_lists [phy_port_index] = op_prg_list_create (); 
		
	
	/* Search for the mapping entry corresponding */
	/* to the incoming flow id. 				  */
	compare_flow_pair.in_flow = trc_pkt_info_ptr->flow_id; 
	
	found_flow_pair_ptr = (AtmT_Ima_Flow_Pair*) op_prg_list_elem_find (
		ima_desc_ptr->per_port_flow_id_lists [phy_port_index], 
		ams_atm_ima_flow_map_compare, 
		&compare_flow_pair, OPC_NIL, OPC_NIL); 
	
	if (found_flow_pair_ptr != OPC_NIL)
		{
		/* If the mapping entry corresponding to the incoming flow id */
		/* is found, then write the outgoing flow id into the tracer. */
		trc_pkt_info_ptr->flow_id = found_flow_pair_ptr->out_flow; 
		}
	else
		{
		/* If there is no mapping entry corresponding to the incoming */
		/* flow id, then create such a mapping for the first time now,*/
		/* and assign an outgoing flow id to it. */
		new_flow_pair_ptr = (AtmT_Ima_Flow_Pair *) op_prg_mem_alloc (sizeof (AtmT_Ima_Flow_Pair)); 
		new_flow_pair_ptr->in_flow = trc_pkt_info_ptr->flow_id; 
		new_flow_pair_ptr->out_flow = oms_basetraf_get_flow_index (); 
		
		/* Insert the newly created mapping entry in */
		/* the list ordered by incoming flow id. 	 */
		op_prg_list_insert_sorted (ima_desc_ptr->per_port_flow_id_lists [phy_port_index], 
			new_flow_pair_ptr, ams_atm_ima_flow_map_compare); 
		
		/* Write the outgoing flow id into the tracer */
		trc_pkt_info_ptr->flow_id = new_flow_pair_ptr->out_flow; 
		}
	
	FOUT; 
	}
