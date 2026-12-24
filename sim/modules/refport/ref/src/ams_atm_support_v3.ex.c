/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_atm_support_v3.ex.c (294476 bytes, 8470 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* ams_atm_support_v3.ex.c */
/* C file for ATM Model Suite support functions strictly for the ATM level models. */


/****************************************/
/*		Copyright (c) 1987-2008			*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/

/***** Includes *****/
#include <opnet.h>
#include <string.h>
#include <stdlib.h>
#include <ams_interfaces_v2.h>
#include <ams_atm_interfaces_v3.h>
#include <ams_atm_api.h>
#include <ams_atm_sim_attr_cache.h>
#include <ams_aal_interfaces.h>
#include <ams_basetraf_defs.h>
#include <ams_pk_support.h>
#include <oms_pr.h>
#include <oms_tan.h>
#include <oms_buffer.h>
#include <ams_atm_address_support.h>
#include <pnni_sig_support_dtypes.h>
#include <pnni_rte_ptypes.h>
#include <oms_bgutil.h>
#include <oms_ext_file_support.h>
#include <oms_dim_stat_support.h>
#include <oms_tan.h>
#include <oms_string_support.h>

/***** External Globals *****/

/***** Constants *****/

/***** Macros *****/
#define LTRACE_UPC				(op_prg_odb_ltrace_active ("upc"))

/***** Typedefs *****/

/***** Procdecs *****/

/*** Diagnostic procedures ***/
static void		ams_atm_error (const char*, const char*, const char*);
static void 	ams_atm_warn (const char * msg0, const char * msg1, const char * msg2);
static void		ams_atm_conn_info_print_header (OmsT_Ext_File_Handle ext_file_handle);
static void		ams_atm_conn_info_export (OmsT_Ext_File_Handle ext_file_handle, 
						AtmT_Connection_Handle conn_handle, Boolean routed_conn);
static void		ams_atm_vc_stat_handles_initialize (int, int, int, Packet*, AtmT_Conn_Stat_Handles*, 
						AtmT_ATM_State*, AtmT_Connection_Handle, Objid);
static void		ams_atm_vc_update_load_statistics (AtmT_ATM_State*, int, Packet*, 
						AtmT_Conn_Stat_Handles*, Boolean);
static void		ams_atm_vc_update_thru_and_util_statistics (AtmT_Port_Desc*, AtmT_ATM_State*, 
						AtmT_Call_Desc*, int, Packet*, AtmT_Conn_Stat_Handles*, Boolean);
static void		ams_atm_vc_pk_stats_update (AtmT_ATM_State*, Packet*, double, double*,	
				OmsT_Bgutil_Routed_State*, OmsT_Dim_Stat_Handle, OmsT_Dim_Stat_Handle,
				OmsT_Dim_Stat_Handle, OmsT_Dim_Stat_Handle, OmsT_Dim_Stat_Handle, double);
static double	ams_atm_vc_drate_for_util_determine (AtmT_Port_Desc*, AtmT_Call_Desc*, AtmT_ATM_State*);
static char*	ams_atm_int_value_to_char (int value);

static int 		ams_atm_trunk_report_sort_proc (const void  * element1, const void * element2);

/***** Base Globals *****/
int		AmsI_Call_Count = 0;
static List*					AmsI_Atm_Call_Failure_Info_List_Ptr = OPC_NIL;
static List*					AmsI_Atm_Call_Failure_Info_Call_Reference_List_Ptr = OPC_NIL;
static List*					AmsI_Atm_Trunk_Report_List_Ptr = OPC_NIL;
static OmsT_Ext_File_Handle		trunk_report_file_handle = OPC_NIL;

AMS_ATM_CELL_FIELD_BASE_DECS
AMS_ATM_CLR_STAT_BASE_DECS

/***** Procedures *****/


ATMC_EXPORT void
ams_atm_switch_info_add (List* sw_list_ptr, Objid sw_module_id, int to_sw_stream_index)
	{
	AtmT_Switch_Info*	switch_ds_ptr;
	int					i, list_size;

	/** This procedure adds the switch to the switch list and verifies 	**/
	/** that the switch is unique; i.e., that the switch has not 		**/
	/** contacted this module already.									**/
	FIN (ams_atm_switch_info_add (sw_list_ptr, sw_module_id, to_sw_stream_index));

	/* Verify that this module ID is unique. */
	list_size = op_prg_list_size (sw_list_ptr);
	for (i = 0; i < list_size; i++)
		{
		/* Obtain the i-th switch ds pointer. */
		switch_ds_ptr = (AtmT_Switch_Info*) op_prg_list_access (sw_list_ptr, i);
		if (switch_ds_ptr == OPC_NIL)
			ams_atm_error ("Unable to get switch ds from list.", OPC_NIL, OPC_NIL);

		/* Compare the module IDs; if the same, issue error message. */
		if (switch_ds_ptr->sw_module_id == sw_module_id)
			{
			/* Issue error message and terminate simulation. */
			ams_atm_error ("Received multiple neighbor notifications from the",
				"same ATM switch module.  Exactly one neighbor",
				"notification should be sent.");
			}
		}

	/* Allocate switch data structure and verify that it succeeded. */
	switch_ds_ptr = (AtmT_Switch_Info*) ams_mem_alloc (sizeof (AtmT_Switch_Info));

	/* Set the fields in the data structure. */
	switch_ds_ptr->sw_module_id = sw_module_id;
	switch_ds_ptr->to_sw_stream_index = to_sw_stream_index;

	/* Store switch ds in the switch list. */
	op_prg_list_insert (sw_list_ptr, switch_ds_ptr, OPC_LISTPOS_TAIL);

	FOUT;
	}


ATMC_EXPORT AtmT_Switch_Info*
ams_atm_switch_list_compress (List* sw_list_ptr, int* sw_cnt_ptr)
	{
	int					i, list_size;
	AtmT_Switch_Info*	sw_array;
	AtmT_Switch_Info*	sw_ds_ptr;

	/** This procedure allocates an array of switch info data	**/
	/** structures and stores the contents of the list in the	**/
	/** array's elements.  The count variable is set to the 	**/
	/** size of the array.  The contents of the list, but not	**/
	/** the list itself, are deallocated.						**/
	FIN (ams_atm_switch_list_compress (sw_list_ptr, sw_cnt_ptr));

	/* Determine how many elements are in the list. */
	*sw_cnt_ptr = list_size = op_prg_list_size (sw_list_ptr);

	/* Allocate an array of switch info elements. */
	sw_array = (AtmT_Switch_Info*) ams_mem_alloc (sizeof (AtmT_Switch_Info) * list_size);

	/* Loop through the elements of the list, copy 	*/
	/* the element, and then free it.				*/
	for (i = 0; i < list_size; i++)
		{
		/* Obtain the next switch ds ptr. */
		sw_ds_ptr = (AtmT_Switch_Info*) op_prg_list_remove (sw_list_ptr, OPC_LISTPOS_HEAD);
		if (sw_ds_ptr == OPC_NIL)
			ams_atm_error ("Unable to get switch ds pointer from list.", OPC_NIL, OPC_NIL);

		/* Copy the contents. */
		op_prg_mem_copy (sw_ds_ptr, &sw_array [i], sizeof (AtmT_Switch_Info));

		/* Destroy the list element. */
		ams_mem_free (sw_ds_ptr);
		}

	FRET (sw_array);
	}

ATMC_EXPORT void
ams_atm_vp_elements_add (AtmT_Port_Desc* pdesc_ptr, int add_count)
	{
	AtmT_VP_Desc*		vp_array;
	AtmT_VP_Desc*		vp_ptr;
	int					i, old_count, count;

	/** This procedure adds element to the array of VP desc data structures	**/
	/** and initializes each new element to be an unused VP.  If there is	**/
	/** any error, an error message will be displayed and the 				**/
	/** simulation terminated.												**/
	FIN (ams_atm_vp_elements_add (pdesc_ptr, add_count));

	/* Cache the number of elements in the old array. */
	old_count = pdesc_ptr->vp_data.vp_count;

	/* Add the new elements to the array. */
	vp_array = (AtmT_VP_Desc*) ams_array_elements_add (pdesc_ptr->vp_data.vp_array,
		old_count, add_count, sizeof (AtmT_VP_Desc));

	/* Initialize each new element of the array. */
	for (i = old_count; i < old_count + add_count; i++)
		{
		/* Obtain the i-th element pointer. */
		vp_ptr = &vp_array [i];

		/* Initialize the fields. */
		vp_ptr->status = AMSC_VP_FREE;
		vp_ptr->total_bandwidth = 0.0;
		vp_ptr->avail_bandwidth = 0.0;
		vp_ptr->qos_desc.the_class = AMSC_QOS_CLASS_UNDEF;
		vp_ptr->avail_vc_count = 0;
		vp_ptr->vc_count = 0;
		vp_ptr->vc_array = OPC_NIL;
		vp_ptr->traf_parms_ptr = OPC_NIL;
		
		/* Initailize the static and dynamic queue information	*/
		for (count = 0; count < AMSC_QUEUE_COUNT; count++)
			{
			vp_ptr->qos_level_aptr [count] = OPC_NIL;
			}
		}
	
	/* Set the new array pointer and counts in place. */
	pdesc_ptr->vp_data.vp_array 		 = vp_array;
	pdesc_ptr->vp_data.vp_count 		+= add_count;
	pdesc_ptr->vp_data.avail_vp_count 	+= add_count;

	FOUT;
	}
	
ATMC_EXPORT void
ams_atm_vc_elements_add (AtmT_VP_Desc* vp_ptr, int add_count)
	{
	int					i;
	static Pmohandle	vc_desc_pmh = OPC_NIL;

	/** This procedure adds elements to the array of VC desc data structures	**/
	/** and initializes each new element to be an unused VC.  If there is		**/
	/** any error, an error message will be displayed and the 					**/
	/** simulation terminated.													**/
	FIN (ams_atm_vc_elements_add (vp_ptr, add_count));

	/* Setup pool for VC descriptors */
	if (!vc_desc_pmh)
		{
		vc_desc_pmh = prg_pmo_define ("AtmT_VC_Desc",
			sizeof (AtmT_VC_Desc), 50);
		}

	/* create new VCs */
	vp_ptr->vc_array = (AtmT_VC_Desc **) prg_mem_realloc (vp_ptr->vc_array, 
		(add_count + vp_ptr->vc_count) * sizeof (AtmT_VC_Desc*));

	/* Initialize allocated VCs */
	for (i = 0; i < add_count; i++)
		{
		AtmT_VC_Desc*	vc_ptr = vp_ptr->vc_array [vp_ptr->vc_count+i] =
			(AtmT_VC_Desc *) op_prg_pmo_alloc (vc_desc_pmh);
		
		/* Initialize the fields. */
		vc_ptr->status = AMSC_VC_FREE;
		// rest of field were set to 0 upon allocation
		}

	/* Set the new counts and array pointer. */
	vp_ptr->vc_count 		+= add_count;
	vp_ptr->avail_vc_count 	+= add_count;

	FOUT;
	}


ATMC_EXPORT void
ams_atm_stream_port_map_configure (AtmT_ATM_State* asptr, Objid my_id)
	{
	int					i, num_port_configs, j;
	Objid				port_conf_table, port_conf_objid;
	AtmT_Port_Desc*		pdesc_ptr;
	char				port_name [128];

	/** This procedure fills in the ATM Translation module in-stream	**/
	/** to port number mapping array.									**/
	FIN (ams_atm_stream_port_map_configure (<args>));
	
   	/* Check the ATM Port Configuration corresponding to this port */
	op_ima_obj_attr_get (my_id, "Per-Port Configuration", &port_conf_table);
	
	/* We have to make an adjustment to the size of port map array if logical ports are used. */
	
		
	/* Error handling - in case there are less number of port	*/
	/* configurations than the number of ports in the device	*/
	num_port_configs = op_topo_child_count (port_conf_table, OPC_OBJTYPE_GENERIC);
	
	if (num_port_configs < asptr->port_data.port_count)
		{
		/* Loop through the ports. */
		for (i = 0; i < asptr->port_data.port_count; i++)
			{
			/* Obtain the i-th port desc pointer. */
			pdesc_ptr = &asptr->port_data.port_array [i];
			
			/* Set the port number in the stream to port number mapping array. */
			asptr->in_stream_map.port_array [pdesc_ptr->trans_in_stream_index [0]] = i;
			
			sprintf (port_name, "%d", pdesc_ptr->trans_in_stream_index [0]);
			
			/* Port name array is indexed by internal port number */
			asptr->in_stream_map.port_name_array [i] = 
							(char*) op_prg_mem_alloc ((strlen (port_name) +1) * sizeof (char));
			strcpy (asptr->in_stream_map.port_name_array [i], port_name);
			
			if (pdesc_ptr->logical_port)
				{
				/* Logical ports with multiple physical port association. */
				for (j=1; j < pdesc_ptr->ima_desc_ptr->physical_port_count; j++)
					{
					asptr->in_stream_map.port_array [pdesc_ptr->trans_in_stream_index [j]] = i;
					}
				}
			}
		}
	else
		{
		/* Loop through the ports. */
		for (i = 0; i < asptr->port_data.port_count; i++)
			{
			/* Obtain the i-th port desc pointer. */
			pdesc_ptr = &asptr->port_data.port_array [i];
			
			/* There is a port configuration entry available for this port 	*/
			/* read it in													*/
			port_conf_objid = op_topo_child (port_conf_table, OPC_OBJTYPE_GENERIC, pdesc_ptr->port_id);
		
			/* Set the port number in the stream to port number mapping array. */
			asptr->in_stream_map.port_array [pdesc_ptr->trans_in_stream_index [0]] = i;
		
			/* Obtain and record the port name */
			op_ima_obj_attr_get (port_conf_objid, "Port Name", &port_name);
				
			/* If the port name is unspecified, record the port number as the name */
			if (strcmp (port_name, "Unassigned") == 0)
				{
				sprintf (port_name, "%d", pdesc_ptr->trans_in_stream_index [0]);
				}
		
			/* Port name array is indexed by internal port number */
			asptr->in_stream_map.port_name_array [i] = 
							(char*) op_prg_mem_alloc ((strlen (port_name) + 1) * sizeof (char));
			strcpy (asptr->in_stream_map.port_name_array [i], port_name);
	
			if (pdesc_ptr->logical_port)
				{
				/* Logical ports with multiple physical port association. */
				for (j=1; j < pdesc_ptr->ima_desc_ptr->physical_port_count; j++)
					{
					asptr->in_stream_map.port_array [pdesc_ptr->trans_in_stream_index [j]] = i;
					}
				}
			}
		}

	FOUT;
	}


ATMC_EXPORT int*
ams_atm_stream_port_map_array_create (int array_size)
	{
	int*		int_array;
	int			i;

	/** This procredure allocates, initializes, and returns an array	**/
	/** of integers, which are port numbers.							**/
	FIN (ams_atm_stream_port_map_array_create (array_size));

	/* If the size is 0, then just return OPC_NIL. */
	if (array_size == 0)
		FRET (OPC_NIL);

	/* Allocate the array. If the allocation fails, the allocation	*/
	/* procedure will handle the error.								*/
	int_array = (int*) ams_mem_alloc (sizeof (int) * array_size);

	/* Loop through the elements, and initialize. */
	for (i = 0; i < array_size; i++)
		{
		int_array [i] = -1;
		}

	FRET (int_array);
	}


ATMC_EXPORT char*
ams_atm_port_name_map_array_create (int array_size)
	{
	/** This procredure allocates, initializes, and returns	**/
	/** an array of characters, which are port names		**/
	FIN (ams_atm_port_name_map_array_create (array_size));

	/* If the size is 0, then just return OPC_NIL. */	
	if (array_size == 0)
		FRET (OPC_NIL);
	
	/* Allocate the array */
	FRET ((char*) ams_mem_alloc (sizeof (char*) * array_size));
	}


ATMC_EXPORT void
ams_atm_port_buffer_data_print (AtmT_Port_Desc* pdesc_ptr)
	{
	int					class_index;
	char				class_string [32];
	OmsT_Qm_Info        *qm_info_ptr = OPC_NIL;

	/** This procedure prints out the buffer information of	a port.	**/
	FIN (ams_atm_port_buffer_data_print (bufdata_ptr));

	/* Cache the qm info pointer */
	qm_info_ptr = pdesc_ptr->qm_info;

	/* Print the main buffer data. */
	printf ("\nCell Buffer Data\n");
	printf ("Last dequeue time: 	%.15G\n", qm_info_ptr->prev_pkt_departure_time);
	if (op_ev_valid (qm_info_ptr->dequeue_evhandle) == OPC_TRUE)
		{
		printf ("Next dequeue time:	%.15G\n", op_ev_time (qm_info_ptr->dequeue_evhandle));
		}
	else
		{
		printf ("Next dequeue time:	Not scheduled.\n");
		}

	/* Loop through the class buffers. */
	ams_tm_buffer_configuration_print (pdesc_ptr);

	/* Print the priority data. */
	printf ("\n");
	
	/* Loop through the class priorities. */
	for (class_index = 0; class_index < AMSC_QOS_CLASS_COUNT; class_index++)
		{
		/* Print the index-th class priority info. */
		ams_qos_class_index_to_string_convert (class_index, class_string);
		}
	
	FOUT;
	}


ATMC_EXPORT void	
ams_atm_port_data_display (AtmT_ATM_State* asptr)
	{
	int				i;
	AtmT_Port_Desc*	pdesc_ptr;

	/** This procedure displays the information stored in the port data	**/
	/** structures in the ATM state data.								**/
	FIN (ams_atm_port_data_display (asptr));
	
	/* Print header string. */
	printf ("\nATM Switch port information:\n\n");
	
	/* Test for a NIL pointer. */
	if (asptr == OPC_NIL)
		{
		printf ("ATM State pointer is NIL.\n");
		FOUT;
		}
	
	/* Verify that the state is configured. */
	if (asptr->vp_state_configured == OPC_FALSE)
		{
		printf ("ATM port information is not configured yet.\n");
		FOUT;
		}
	
	/* Print the instream to port mapping. */
	printf ("Translation module in-stream to port mapping:\n");
	printf ("%12s %12s\n", "in stream", "port number");
	for (i = 0; i < asptr->in_stream_map.stream_count; i++)
		{
		printf ("%12d %12d\n", i, asptr->in_stream_map.port_array [i]);
		}
		printf ("\n");
	
	/* Print each port's data. */
	printf ("Per port information:\n");
	for (i = 0; i < asptr->port_data.port_count; i++)
		{
		/* Obtain the i-th port ds pointer. */
		pdesc_ptr = &asptr->port_data.port_array [i];
	
		/* Print the port's information. */
		printf ("-------------------------------------------\n");
		printf ("Port number:             %12d\n", i);
		printf ("Total bandwidth:         %12f\n", pdesc_ptr->total_bandwidth);
		printf ("Available bandwidth in:  %12f\n", pdesc_ptr->avail_bandwidth_in);
		printf ("Available bandwidth out: %12f\n", pdesc_ptr->avail_bandwidth_out);
		printf ("In stream index:         %12d\n", pdesc_ptr->trans_in_stream_index [0]);
		printf ("Out stream index:        %12d\n", pdesc_ptr->sw_out_stream_index [0]);
		printf ("Total shared bandwidth:      %12f\n", pdesc_ptr->total_shared_bandwidth);
		printf ("Available shared bandwidth:  %12f\n", pdesc_ptr->avail_shared_bandwidth);
		
		if (pdesc_ptr->logical_port)
			{
			printf ("Current total bandwidth:        %12f\n", pdesc_ptr->ima_desc_ptr->current_total_bandwidth);
			}
	   
		/* ams_atm_port_buffer_data_print (pdesc_ptr); */
		}

	printf ("\n");
	
	FOUT;
	}

ATMC_EXPORT void
ams_atm_route_information_print (List* route_list_ptr, char* qos_category, double start_time, int call_ref, 
	AtmT_Conn_Type conn_type, char* dest_node_name, char* dest_in_port, 
	AtmT_Call_Desc* call_dsptr, int egress_vpi, int egress_vci)
	{
	static Boolean 	pnni_route_file_created = OPC_FALSE;
	static FILE*	pnni_routes_file_ptr;
	const char*		model_name;
	char			dir_name [512];
	char			file_name [512];
	char			*hop_info, *src_node_info, *connection_name;
	static char*	pnni_route_info_file_name = OPC_NIL;
	int				count;
	int				size;
	Boolean			dir_name_obtained = OPC_FALSE;
	int				dyn_rte_protocol;
	char			input_temp_str [256];
	char			output_temp_str [256];
	char			conn_type_str [20];
	List*			hop_info_lptr = OPC_NIL;
	char			*node_name, *in_port, *out_port, *in_vpi, *in_vci;
	char			*ingress_vpi_ptr = OPC_NIL, *ingress_vci_ptr = OPC_NIL;
	char			ingress_vpi_str [64], ingress_vci_str [64];
	Boolean			use_ingress_value = OPC_FALSE;

	/** This function prints the route information which is the		**/
	/** route taken by the call to a file. This file gives us 		**/
	/** information on the route choosen by PNNI.					**/
	FIN (ams_atm_route_information_print (<args>));
	
	/* Determine the routing protocol chosen */
	dyn_rte_protocol = ams_atm_DRP_sim_attr_get (OPC_FALSE);
	
	if (pnni_route_file_created == OPC_FALSE)
		{
		/* Get the run-name simulation attr which gives the name of the network model with run#*/
		model_name = ams_atm_run_name_sim_attr_get (OPC_TRUE);

		/* Create the file to contain the routes	*/
		strcpy (file_name, model_name);
		
		if ((dyn_rte_protocol == AmsC_Rte_Protocol_Exp_PNNI) || (dyn_rte_protocol == AmsC_Rte_Protocol_An_PNNI))
			{
			strcat (file_name, "-pnni_routes.gdf");
			}
		else
			{
			strcat (file_name, "-vc_routes.gdf");
			}
		
		/* Obtain the primary model directory so that a file could  */
		/* be opened there.                                         */
		dir_name_obtained = oms_tan_primary_model_dir_name_get (dir_name);
		if (dir_name_obtained == OPC_TRUE)
			{
			/* Append the file to be opened to the directory where  */
			/* it should be created.                                */
			strcat (dir_name, "/");
			strcat (dir_name, file_name);

			/* Create the file name to be created along with the    */
			/* directory path.                                      */
			pnni_route_info_file_name = (char*) op_prg_mem_alloc (strlen (dir_name) + 1);
			strcpy (pnni_route_info_file_name, dir_name);
			}
		else
			{
			/* Unable to find primary model directory name. Create  */
			/* the file name to be created in the directory from    */
			/* where OPNET was started.                             */
			pnni_route_info_file_name = (char*) op_prg_mem_alloc (strlen (file_name) + 1);
			strcpy (pnni_route_info_file_name, file_name);
			}

		pnni_routes_file_ptr = fopen (pnni_route_info_file_name, "w");
		
		/* Print the header for the file	*/
		fprintf (pnni_routes_file_ptr, "ATM VC Routes Report\n");
		fprintf (pnni_routes_file_ptr, "--------------------\n\n");
		
		/* Print column labels */
		fprintf (pnni_routes_file_ptr, "Call #\t\tStart Time\t\tQoS Class\t\tConnection Name\t\tConnection Type\t\tNode Name\t\t\t\t\t\tIn Port/VPI/VCI\t\t\tOut Port/VPI/VCI\n");
		fprintf (pnni_routes_file_ptr, "======\t\t==========\t\t=========\t\t===============\t\t===============\t\t========================================================================\n");

		pnni_route_file_created = OPC_TRUE;
		fclose (pnni_routes_file_ptr);
		}

	/* Open the Route information file to append to it	*/
	pnni_routes_file_ptr = fopen (pnni_route_info_file_name, "a");

	/* Allocate memory for the hop information parsing list */
	hop_info_lptr = op_prg_list_create();
	
	/* Print information about the source. Format: "node_name:N/A:out_port"	*/
	src_node_info = (char*) op_prg_list_access (route_list_ptr, OPC_LISTPOS_HEAD);
	hop_info_lptr = op_prg_str_decomp (src_node_info, ":");
	node_name = (char*) op_prg_list_remove (hop_info_lptr, OPC_LISTPOS_HEAD);
	in_port = (char*) op_prg_list_remove (hop_info_lptr, OPC_LISTPOS_HEAD);
	out_port = (char*) op_prg_list_remove (hop_info_lptr, OPC_LISTPOS_HEAD);
	ingress_vpi_ptr =  (char*) op_prg_list_remove (hop_info_lptr, OPC_LISTPOS_HEAD);
	ingress_vci_ptr = (char*) op_prg_list_remove (hop_info_lptr, OPC_LISTPOS_HEAD);

	/* Use the Ingress VP/VC indentifiers if they are specified	*/
	if ((strcmp (ingress_vpi_ptr, "-1")) || (strcmp (ingress_vci_ptr, "-1")))
		{
		use_ingress_value = OPC_TRUE;
		
		if (!strcmp (ingress_vpi_ptr, "-1"))
			{
			strcpy (ingress_vpi_str, "N/A");
			}
		else
			{
			strcpy (ingress_vpi_str, ingress_vpi_ptr);
			}
	
		if (!strcmp (ingress_vci_ptr, "-1"))
			{
			strcpy (ingress_vci_str, "N/A");
			}
		else
			{
			strcpy (ingress_vci_str, ingress_vci_ptr);
			}
		}
	
	/* Obtain the connection name */
	if (call_dsptr->conn_type == AtmC_Conn_Type_SVC)
		{
		/* Name for a SVC is "SVC" */
		connection_name = (char*) op_prg_mem_alloc (4 * sizeof (char));
		strcpy (connection_name, "SVC");
		}
	else
		{
		connection_name = call_dsptr->traf_contract_ptr->connection_name;
		if ((connection_name == OPC_NIL) || (strcmp (connection_name, "") == 0))
			{
			/* Connection name may not be specified */
			connection_name = (char*) op_prg_mem_alloc (9 * sizeof (char));
			strcpy (connection_name, "Not used");
			}
		}
	
	/* Get the connection Type string	*/
	ams_atm_conn_type_to_string_convert (conn_type, conn_type_str);
	
	/* Print the call information */
	fprintf (pnni_routes_file_ptr, "%-8d\t%-12.4f\t%-12s\t%-20s\t%-15s\t%-30s\t%-20s\t", call_ref, start_time, qos_category, 
			connection_name, conn_type_str, node_name, in_port);
			  	
	/* Print information about each hop */
	size = op_prg_list_size (route_list_ptr);
	for (count = 1; count < size; count++)
		{
		/* Hop info is printed to a string by call_net and		*/
		/* call_src and is stored in the route_list_ptr.		*/
		/* Format: "node_name:in_port:out_port:in_vpi:in_vci"	*/
		hop_info = (char*) op_prg_list_access (route_list_ptr, count);
		hop_info_lptr = op_prg_str_decomp (hop_info, ":");
		
		/* Note: The in_vpi and in_vpi for this hop are the	*/
		/* out_vpi and out_vci for the previous hop.		*/
		in_vci = (char*) op_prg_list_remove (hop_info_lptr, OPC_LISTPOS_TAIL);
		in_vpi = (char*) op_prg_list_remove (hop_info_lptr, OPC_LISTPOS_TAIL);
		
		/* Get the next node and port info */
		node_name = (char*) op_prg_list_remove (hop_info_lptr, OPC_LISTPOS_HEAD);
		in_port = (char*) op_prg_list_remove (hop_info_lptr, OPC_LISTPOS_HEAD);
	   
		/* Print the output port-VPI-VCI information 	*/
		/* of the current node. Use the ingress VPI and */
		/* VCI values if specified for the ingress node	*/
		if (use_ingress_value)
			{
			sprintf (output_temp_str, "%s/%s/%s", out_port, ingress_vpi_str, ingress_vci_str);
			fprintf (pnni_routes_file_ptr, "%-20s\n", output_temp_str);
			}
		else
			{
			if (!strcmp (in_vci, "-1"))
				{
				sprintf (output_temp_str, "%s/%s/%s", out_port, in_vpi, "N/A");
				fprintf (pnni_routes_file_ptr, "%-20s\n", output_temp_str);
				}
			else
				{
				sprintf (output_temp_str, "%s/%s/%s", out_port, in_vpi, in_vci);
				fprintf (pnni_routes_file_ptr, "%-20s\n", output_temp_str);
				}
			}
			
		/* Print the next node and input port information if not the last hop */
		if (use_ingress_value)
			{
			/* Use the ingress VPI-VCI values	*/
			sprintf (input_temp_str, "%s/%s/%s", in_port, ingress_vpi_str, ingress_vci_str);
			fprintf (pnni_routes_file_ptr, "\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t%-30s\t%-20s\t", node_name, input_temp_str);
			}
		else
			{
			if (!strcmp (in_vci, "-1"))
				{
				sprintf (input_temp_str, "%s/%s/%s", in_port, in_vpi, "N/A");
				fprintf (pnni_routes_file_ptr, "\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t%-30s\t%-20s\t", node_name, input_temp_str);
				}
			else
				{
				sprintf (input_temp_str, "%s/%s/%s", in_port, in_vpi, in_vci);
				fprintf (pnni_routes_file_ptr, "\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t%-30s\t%-20s\t", node_name, input_temp_str);
				}
			}
		
		/* Get the next output port information	*/
		out_port = (char*) op_prg_list_remove (hop_info_lptr, OPC_LISTPOS_HEAD);
		use_ingress_value = OPC_FALSE;
	
		/* Free memory */
		op_prg_list_free (hop_info_lptr);
		op_prg_mem_free (hop_info_lptr);
		}
	
	/* Print the output of the last but one hop */
	if (egress_vpi != -1 || egress_vci != -1)
		{
		if (egress_vci == -1)
			{
			sprintf (output_temp_str, "%s/%d/%s", out_port, egress_vpi, "N/A");
			fprintf (pnni_routes_file_ptr, "%-20s\n", output_temp_str);
			}
		else if (egress_vpi == -1)
			{
			sprintf (output_temp_str, "%s/%s/%d", out_port, "N/A", egress_vci);
			fprintf (pnni_routes_file_ptr, "%-20s\n", output_temp_str);
			}
		else
			{
			sprintf (output_temp_str, "%s/%d/%d", out_port, egress_vpi, egress_vci);
			fprintf (pnni_routes_file_ptr, "%-20s\n", output_temp_str);
			}
		}
	else
		{
		if (call_dsptr->to_src_vci == -1)
			{
			sprintf (output_temp_str, "%s/%d/%s", out_port, call_dsptr->to_src_vpi, "N/A");
			fprintf (pnni_routes_file_ptr, "%-20s\n", output_temp_str);
			}
		else
			{
			sprintf (output_temp_str, "%s/%d/%d", out_port, call_dsptr->to_src_vpi, call_dsptr->to_src_vci);
			fprintf (pnni_routes_file_ptr, "%-20s\n", output_temp_str);
			}
		}
	
	/* Print the last hop	*/
	if (egress_vpi != -1 || egress_vci != -1)
		{
		if (egress_vci == -1)
			{
			sprintf (input_temp_str, "%s/%d/%s", dest_in_port, egress_vpi, "N/A");
			fprintf (pnni_routes_file_ptr, "\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t%-30s\t%-20s\t%-20s\n\n\n", dest_node_name, input_temp_str, "N/A");
			}
		else if (egress_vpi == -1)
			{
			sprintf (input_temp_str, "%s/%s/%d", dest_in_port, "N/A", egress_vci);
			fprintf (pnni_routes_file_ptr, "\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t%-30s\t%-20s\t%-20s\n\n\n", dest_node_name, input_temp_str, "N/A");
			}
		else
			{
			sprintf (input_temp_str, "%s/%d/%d", dest_in_port, egress_vpi, egress_vci);
			fprintf (pnni_routes_file_ptr, "\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t%-30s\t%-20s\t%-20s\n\n\n", dest_node_name, input_temp_str, "N/A");
			}
		}
	else
		{
		if (call_dsptr->to_src_vci == -1)
			{
			sprintf (input_temp_str, "%s/%d/%s", dest_in_port, call_dsptr->to_src_vpi, "N/A");
			fprintf (pnni_routes_file_ptr, "\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t%-30s\t%-20s\t%-20s\n\n\n", dest_node_name, input_temp_str, "N/A");
			}
		else
			{
			sprintf (input_temp_str, "%s/%d/%d", dest_in_port, call_dsptr->to_src_vpi, call_dsptr->to_src_vci);
			fprintf (pnni_routes_file_ptr, "\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t%-30s\t%-20s\t%-20s\n\n\n", dest_node_name, input_temp_str, "N/A");
			}
		}
			
	fclose (pnni_routes_file_ptr);
	
	FOUT;
	}


ATMC_EXPORT void
ams_atm_route_display_record (List* record_route_lptr, char* dest_node_name, double start_time, int call_ref, char* conn_name)
	{
	static OmsT_Ext_File_Handle		ext_file_handle = OPC_NIL;
	char							file_line_entry [8192] = "";
	char							temp_str [128] = "";
	char*							line_item_ptr = OPC_NIL;
	char*							source_node_name = OPC_NIL;
	
	/** This function records the routes taken	**/
	/** by the vaiours connections in the		**/
	/** network to an external GDF file. This	**/
	/** file format is read by the routes 		**/
	/** browser to view the routes				**/
	FIN (ams_atm_route_display_record (<args>));
	
	if (op_prg_list_size (record_route_lptr) > 0)
		{
		/* Check if we have file in which to write data	*/
		if (ext_file_handle == OPC_NIL)
			{
			ext_file_handle = Oms_Ext_File_Handle_Get (OMSC_EXT_FILE_PROJ_SCEN_NAME, "atm_vc_routes_dump", OMSC_EXT_FILE_GDF);
			}
		}
	
	/* Set the source name, destiation name, start 	*/
	/* time and call reference number in the file	*/
	source_node_name = (char *) op_prg_list_remove (record_route_lptr, OPC_LISTPOS_HEAD);
	strcat (file_line_entry, source_node_name);
	strcat (file_line_entry, ",");
	strcat (file_line_entry, dest_node_name);
	strcat (file_line_entry, ",");
	sprintf (temp_str, "%0.2f", start_time);
	strcat (file_line_entry, temp_str);
	strcat (file_line_entry, ",");
	sprintf (temp_str, "%d", call_ref);
	strcat (file_line_entry, temp_str);
	strcat (file_line_entry, ",");
	
	if (conn_name == OPC_NIL)
		strcat (file_line_entry, "Not Used");
	else
		strcat (file_line_entry, conn_name);
	
	/* Free the source node name.					*/
	op_prg_mem_free (source_node_name);
	
	/* Construct what needs to be written into the file.	*/
	while (op_prg_list_size (record_route_lptr) > 0)
		{		
		/* Access the topmost element from the supplied list	*/
		/* and write it into the supplied file.					*/
		line_item_ptr = (char *) op_prg_list_remove (record_route_lptr, OPC_LISTPOS_HEAD);

		/* Except for the first element, all others need a ","	*/
		/* separator.											*/
		strcat (file_line_entry, ",");

		/* Write the new line element into the file.	*/
		strcat (file_line_entry, line_item_ptr);
		
		/* Free the string that conveyed the information.		*/
		op_prg_mem_free (line_item_ptr);
		}

	/* Go to the next line	*/
	strcat (file_line_entry, "\n");
	
	/* Write this into the file.	*/
	Oms_Ext_File_Info_Append (ext_file_handle, file_line_entry);

	/* Free the memory allocated to this list.	*/
	op_prg_list_free (record_route_lptr);
	
	FOUT;
	}
	

ATMC_EXPORT void
ams_atm_routed_conn_info_print (AtmT_Connection_Handle conn_handle)
	{
	static OmsT_Ext_File_Handle		ext_file_handle = OPC_NIL;
	char							temp_str [128] = "";
	
	/** This function initializes the routed	**/
	/** connections report.						**/
	FIN (ams_atm_routed_conn_info_print (<args>));
	
	/* Check if we have file in which to write data	*/
	if (ext_file_handle == OPC_NIL)
		{
		ext_file_handle = Oms_Ext_File_Handle_Get (OMSC_EXT_FILE_PROJ_SCEN_NAME, "atm_vc_routed_connections", OMSC_EXT_FILE_GDF);
	
		/* Print the header for the file	*/
		strcpy (temp_str, "ATM VC Routed Connections Report\n");
		Oms_Ext_File_Info_Append (ext_file_handle, temp_str);
		
		strcpy (temp_str, "--------------------------------\n\n");
		Oms_Ext_File_Info_Append (ext_file_handle, temp_str);
		
		/* Print the header information	*/
		ams_atm_conn_info_print_header (ext_file_handle);
		}
	
	/* Print the connection information	*/
	ams_atm_conn_info_export (ext_file_handle, conn_handle, OPC_TRUE);
	
	FOUT;
	}


ATMC_EXPORT void
ams_atm_unrouted_conn_info_print (AtmT_Connection_Handle conn_handle)
	{
	static OmsT_Ext_File_Handle		ext_file_handle = OPC_NIL;
	char							temp_str [128] = "";
	
	/** This function initializes the unrouted	**/
	/** connections report.						**/
	FIN (ams_atm_routed_conn_info_print (<args>));
	
	/* Check if we have file in which to write data	*/
	if (ext_file_handle == OPC_NIL)
		{
		ext_file_handle = Oms_Ext_File_Handle_Get (OMSC_EXT_FILE_PROJ_SCEN_NAME, "atm_vc_unrouted_connections", OMSC_EXT_FILE_GDF);
	
		/* Print the header for the file	*/
		strcpy (temp_str, "ATM VC Un-routed Connections Report\n");
		Oms_Ext_File_Info_Append (ext_file_handle, temp_str);
		
		strcpy (temp_str, "--------------------------------\n\n");
		Oms_Ext_File_Info_Append (ext_file_handle, temp_str);
		
		/* Print the header information	*/
		ams_atm_conn_info_print_header (ext_file_handle);
		}
	
	/* Print the connection information	*/
	ams_atm_conn_info_export (ext_file_handle, conn_handle, OPC_FALSE);
	
	FOUT;
	}


static void
ams_atm_conn_info_print_header (OmsT_Ext_File_Handle ext_file_handle)
	{
	char			temp_str [1024] = "";
	
	/** This function prints the header for	**/
	/** the file output. This header is for	**/
	/** the routed and un-routed 			**/
	/** connections report.					**/
	FIN (ams_atm_conn_info_print_header (<args>));
	
	/* Print column labels */
	strcpy (temp_str, "               \t\t\t\t\t               \t        \t                \t\t\t                     \t\t\t   PCR (Mbps)   \t\t   SCR (Mbps)   \t\t   MCR (Mbps)   \t\t       MBS      \n");
	Oms_Ext_File_Info_Append (ext_file_handle, temp_str);
	strcpy (temp_str, "               \t\t\t\t\t               \t        \t                \t\t\t                     \t\t\t================\t\t================\t\t================\t\t================\n");
	Oms_Ext_File_Info_Append (ext_file_handle, temp_str);
	strcpy (temp_str, "Connection Name\t\t\t\t\tConnection Type\tCategory\tSource Node Name\t\t\tDestination Node Name\t\t\t  IN       OUT  \t\t  IN       OUT  \t\t  IN       OUT  \t\t  IN       OUT  \n");
	Oms_Ext_File_Info_Append (ext_file_handle, temp_str);
	strcpy (temp_str, "----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------\n");
	Oms_Ext_File_Info_Append (ext_file_handle, temp_str);
	
	FOUT;
	}


static void
ams_atm_conn_info_export (OmsT_Ext_File_Handle ext_file_handle, AtmT_Connection_Handle conn_handle, Boolean routed_conn)
	{
	char				source_node_name [OMSC_HNAME_MAX_LEN], dest_node_name[OMSC_HNAME_MAX_LEN];
	char				conn_type_str [20];
	Objid				source_node_objid, dest_node_objid;
	AtmT_Conn_Type		connection_type;
	double				out_pcr, out_scr, out_mcr, out_mbs;
	double				in_pcr, in_scr, in_mcr, in_mbs;
	AmsT_Traf_Contract*	traf_contract_ptr = OPC_NIL;
	int					qos_class_index;
	int					dest_atm_addr;
	Objid				module_objid;
	char				temp_str [2048] = "";
	char*				connection_name = OPC_NIL;
	static const char*	qos_class_name [] = {"CBR", "rt-VBR", "nrt-VBR", "ABR", "UBR"};
	
	/** This function prints the VC information	**/
	/** for the routed and un-routed reports	**/
	FIN (ams_atm_conn_info_export (<args>));
	
	/* If this is an unroutable connection	*/
	/* determine the destination node name	*/
	if (routed_conn == OPC_FALSE)
		{
		ams_atm_conn_param_get (conn_handle, AMSC_CONN_PARAM_CALLED_PARTY_ADDR, &dest_atm_addr);
		module_objid = ams_atm_obtain_module_objid (dest_atm_addr);
		dest_node_objid = op_topo_parent (module_objid);
		}
	else
		{
		ams_atm_conn_param_get (conn_handle, AMSC_CONN_PARAM_CALLED_PARTY_NODE_OBJID, &dest_node_objid);
		}
	
	/* Get the information to be printed	*/
	ams_atm_conn_param_get (conn_handle, AMSC_CONN_PARAM_CONN_TYPE, &connection_type);
	ams_atm_conn_param_get (conn_handle, AMSC_CONN_PARAM_CALLING_PARTY_NODE_OBJID, &source_node_objid);
	ams_atm_conn_param_get (conn_handle, AMSC_CONN_PARAM_TRAF_CONTRACT_PTR, &traf_contract_ptr);
	ams_atm_conn_param_get (conn_handle, AMSC_CONN_PARAM_QOS_CLASS, &qos_class_index);
	
	/* Get the Connection Type String	*/
	ams_atm_conn_type_to_string_convert (connection_type, conn_type_str);
	
	/* Convert the object ID's to the full node name		*/
	oms_tan_hname_get (source_node_objid, source_node_name);
	oms_tan_hname_get (dest_node_objid, dest_node_name);
	
	out_pcr = traf_contract_ptr->calling_ctd.src_traf_desc.pcr * AMSC_ATM_CELL_SIZE/1000000;
	out_scr = traf_contract_ptr->calling_ctd.src_traf_desc.scr * AMSC_ATM_CELL_SIZE/1000000;
	out_mcr = traf_contract_ptr->calling_ctd.src_traf_desc.mcr * AMSC_ATM_CELL_SIZE/1000000;
	out_mbs = traf_contract_ptr->calling_ctd.src_traf_desc.mbs;
	
	in_pcr = traf_contract_ptr->called_ctd.src_traf_desc.pcr * AMSC_ATM_CELL_SIZE/1000000;
	in_scr = traf_contract_ptr->called_ctd.src_traf_desc.scr * AMSC_ATM_CELL_SIZE/1000000;
	in_mcr = traf_contract_ptr->called_ctd.src_traf_desc.mcr * AMSC_ATM_CELL_SIZE/1000000;
	in_mbs = traf_contract_ptr->called_ctd.src_traf_desc.mbs;
	
	if ((traf_contract_ptr->connection_name == OPC_NIL) || (strcmp (traf_contract_ptr->connection_name, "") == 0))
		{
		/* Connection name may not be specified */
		connection_name = (char*) op_prg_mem_alloc (9 * sizeof (char));
		strcpy (connection_name, "Not used");
		}
	else
		{
		/* Connection has a name. Copy it	*/
		connection_name = 
			(char*) op_prg_mem_alloc ((strlen (traf_contract_ptr->connection_name) + 1) * sizeof (char));
		strcpy (connection_name, traf_contract_ptr->connection_name);
		}
	
   	/* Print the information about the connection	*/
	sprintf (temp_str, "%-28s\t%-12s\t%-8s\t%-25s\t%-28s\t%-9.2f\t%-13.2f\t%-9.2f%-13.2f%-9.2f%-13.2f%-9.2f%-13.2f\n", 
			connection_name, conn_type_str, qos_class_name [qos_class_index], source_node_name, 
			dest_node_name, in_pcr, out_pcr, in_scr, out_scr, in_mcr, out_mcr, in_mbs, out_mbs);
	Oms_Ext_File_Info_Append (ext_file_handle, temp_str);
	
	op_prg_mem_free (connection_name);
	
	FOUT;
	}


ATMC_EXPORT Objid
ams_atm_obtain_module_objid (int atm_addr)
	{
	List*				process_handle_list_ptr;
	Objid				layer_objid;
	int					list_size;
	OmsT_Pr_Handle		process_record_handle;
	
	/** This function returns the ATM Layer module	**/
	/** Objid given the ATM Address of the node		**/
	FIN (ams_atm_obtain_module_objid (atm_addr));

	/* Create a list for storing all the discovered processes	*/
	process_handle_list_ptr = op_prg_list_create ();

	/* Discover all processes registered as the lms_les process	*/
	oms_pr_process_discover (OPC_OBJID_INVALID, process_handle_list_ptr,
		"protocol", 	OMSC_PR_STRING, "atm_layer",
		"atm_address",	OMSC_PR_INT32,  atm_addr, 
		OPC_NIL);
	
	/* Obtain the number of registered elements					*/
	list_size = op_prg_list_size (process_handle_list_ptr);
	if (list_size == 0)
		{
		/* The is no node with the specified address			*/
		FRET (OPC_OBJID_INVALID);
		}

	/* Access the process object ID 							*/
	process_record_handle = (OmsT_Pr_Handle) op_prg_list_access (process_handle_list_ptr, OPC_LISTPOS_HEAD);
	oms_pr_attr_get (process_record_handle, "module objid", OMSC_PR_OBJID, &layer_objid);
	
	/* Deallocate no longer needed process registry information	*/
	while (op_prg_list_size (process_handle_list_ptr))
		op_prg_list_remove (process_handle_list_ptr, OPC_LISTPOS_HEAD);
	op_prg_mem_free (process_handle_list_ptr);

	FRET (layer_objid);
	}


ATMC_EXPORT void
ams_atm_call_status_to_string (int status, char* disp_string)
	{

	/** This procedure converts a call status value to a string value. **/
	FIN (ams_atm_call_status_to_string (status, disp_string));


	/* Switch off of the status value. */
	switch (status)
		{
		case AMSC_ATM_CALL_STATUS_UNKNOWN:
			{
			/* Set the string value. */
			strcpy (disp_string, "Unknown");
			break;
			}

		case AMSC_ATM_CALL_STATUS_NULL:
			{
			/* Set the string value. */
			strcpy (disp_string, "Null");
			break;
			}

		case AMSC_ATM_CALL_STATUS_CALL_INIT:
			{
			/* Set the string value. */
			strcpy (disp_string, "Call Initiated");
			break;
			}

		case AMSC_ATM_CALL_STATUS_OUT_CALL_PROC:
			{
			/* Set the string value. */
			strcpy (disp_string, "Outgoing Call Proceeding");
			break;
			}

		case AMSC_ATM_CALL_STATUS_CALL_PRESENT:
			{
			/* Set the string value. */
			strcpy (disp_string, "Call Present");
			break;
			}

		case AMSC_ATM_CALL_STATUS_IN_CALL_PROC:
			{
			/* Set the string value. */
			strcpy (disp_string, "Incoming Call Proceeding");
			break;
			}

		case AMSC_ATM_CALL_STATUS_ACTIVE:
			{
			/* Set the string value. */
			strcpy (disp_string, "Active");
			break;
			}

		case AMSC_ATM_CALL_STATUS_REL_REQUEST:
			{
			/* Set the string value. */
			strcpy (disp_string, "Release Request");
			break;
			}

		case AMSC_ATM_CALL_STATUS_REL_INDICATION:
			{
			/* Set the string value. */
			strcpy (disp_string, "Release Indication");
			break;
			}

		default:
			{
			/* Set the string value. */
			sprintf (disp_string, "Unknown value (%d)", status);
			break;
			}
		}
	
	FOUT;
	}

	
ATMC_EXPORT void
ams_atm_vc_print (AtmT_VC_Desc* vc_ptr, int vci_value)
	{
	/** This procedure prints out the information stored in an VC ds. **/
	FIN (ams_atm_vc_print (vc_ptr, vci_value));

	/* Print the VC information. */
	printf ("%-16s %10d\n", "VCI:", vci_value);
	if (vc_ptr->status == AMSC_VC_FREE)
		{
		printf ("%-16s %10s\n", "Status:", "Free");
		}
	else
		{
		printf ("%-16s %10s\n", "Status:", "In use");
		if (vc_ptr->call_desc_ptr == OPC_NIL)
			printf ("%-16s %10s\n", "Call reference:", "none");
		else printf ("%-16s %10d\n", "Call reference:", vc_ptr->call_desc_ptr->call_ref);
		printf ("%-16s %10.0f\n", "Bandwidth:", vc_ptr->alloc_bandwidth);

		if (vc_ptr->forward_flag == OPC_FALSE)
			{
			printf ("%-16s %10s\n", "Forward flag:", "OPC_FALSE");
			}
		else
			{
			printf ("%-16s %10s\n", "Forward flag:", "OPC_TRUE");
			printf ("%-17s %9d\n",  "Next output port:", vc_ptr->next_output_port);
			printf ("%-16s %10d\n", "Next output VPI:", vc_ptr->next_output_vpi);
			printf ("%-16s %10d\n", "Next output VCI:", vc_ptr->next_output_vci);
			}
		}	

	FOUT;
	}


ATMC_EXPORT void
ams_atm_vp_print (AtmT_VP_Desc* vp_ptr, int vpi_value)
	{
	AtmT_VC_Desc*	vc_ptr;
	int				vc_index;

	/** This procedure prints out the information stored in an VP ds. **/
	FIN (ams_atm_vp_print (vp_ptr, vpi_value));

	/* Print the VP information. */
	printf ("%-26s %16d\n", "VPI:", vpi_value);

	if (vp_ptr->status == AMSC_VP_IN_USE)
		{
		/* Print the supported QoS levels */
		ams_tm_print_qos_levels (vp_ptr);
		}

	if (vp_ptr->status == AMSC_VP_FREE)
		{
		printf ("%-26s %16s\n", "Status:", "Free");
		}
	else
		{
		printf ("%-26s %16s\n", "Status:", "In use");
		}

	printf ("%-26s %16.0f\n", "Total bandwidth:", vp_ptr->total_bandwidth);
	printf ("%-26s %16.0f\n", "Available bandwidth:", vp_ptr->avail_bandwidth);

	if (vp_ptr->vp_switched == OPC_FALSE)
		{
		printf ("%-26s %16s\n", "VP switched:", "OPC_FALSE");
		}
	else
		{
		printf ("%-26s %16s\n", "VP switched:", "OPC_TRUE");
		printf ("%-26s %16d\n", "next output port:", vp_ptr->next_output_port); 
		printf ("%-26s %16d\n", "next output VPI:", vp_ptr->next_output_vpi); 
		}

	printf ("%-26s %16d\n", "Available VC count:", vp_ptr->avail_vc_count);
	printf ("%-26s %16d\n", "Total VC count:", vp_ptr->vc_count);
	
	/* Loop through the VCs and display the contents. */
	for (vc_index = 0; vc_index < vp_ptr->vc_count; vc_index++)
		{
		/* Obtain the i-th VC data structure pointer. */
		vc_ptr = vp_ptr->vc_array [vc_index];
	
		/* Display the VC's contents. */
		printf ("\n");
		ams_atm_vc_print (vc_ptr, vc_index);
		}

	FOUT;
	}


ATMC_EXPORT void
ams_atm_port_state_print (AtmT_Port_Desc* pdesc_ptr)
	{
	AtmT_VP_Desc*		vp_ptr;
	int					vp_index;

	/** This procedure prints out the information stored in an ATM node's	**/
	/** port state data structure.											**/
	FIN (ams_atm_port_state_print (pdesc_ptr));

	/* Display a header string. */
	printf ("\n");
	printf ("Virtual Paths:\n");
	printf ("%-15s %d\n", "Available VP count:", pdesc_ptr->vp_data.avail_vp_count);
	printf ("%-15s %d\n", "Total VP count:", pdesc_ptr->vp_data.vp_count);
	printf ("%-15s %d\n", "Next Node Order:", pdesc_ptr->next_node_order);

	/* Loop through the in VPs and display the contents. */
	for (vp_index = 0; vp_index < pdesc_ptr->vp_data.vp_count; vp_index++)
		{
		/* Obtain the i-th VP data structure pointer. */
		vp_ptr = &pdesc_ptr->vp_data.vp_array [vp_index];

		/* Display the VP's contents. */
		printf ("\n");
		ams_atm_vp_print (vp_ptr, vp_index);
		}

	FOUT;
	}

ATMC_EXPORT AtmT_ATM_State* 
ams_atm_state_info_get (Objid object_mod_id)
	{
	List*				proc_record_handle_list_ptr;
	OmsT_Pr_Handle		ith_process_record_handle;
	int					num_processes = 0;
	int					ith_entry;
	Objid				layer_mod_id;
	Objid				ith_mod_id = OPC_OBJID_INVALID;
	AtmT_ATM_State*		atm_state_ptr = OPC_NIL;
 
	/** This procedure returns the pointer to the state information maintained	**/
	/** in this node. This information is regitered in the model wide registry	**/
	/** by the ATM layer.														**/
	FIN (ams_atm_state_info_get (Objid object_mod_id))
 
	if (object_mod_id == OPC_OBJID_INVALID)
		{
		/** There is no information on which node's state information that we	**/
		/** are looking for. So return a NULL pointer.							**/
		FRET (OPC_NIL);
		}
	else
		{
		/* Create a temporary list to hold the contents returned.				*/
		proc_record_handle_list_ptr = op_prg_list_create ();
		oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr,
			"node objid",   OMSC_PR_OBJID,   op_topo_parent (object_mod_id),	
			"protocol",		OMSC_PR_STRING, AMSC_MOD_PROTO_ATM_LAYER,
			OPC_NIL);
 
		/* Find the num of processes that have registered themselves	*/
		/* with the protocol ATM layer.									*/
		num_processes = op_prg_list_size (proc_record_handle_list_ptr);

		/* Handle based on the number of different ATM layr processes	*/
		switch (num_processes)
			{
			case 0:
				{
				/* There are no process registered as ATM layer within	*/
				/* this node.											*/
				atm_state_ptr = OPC_NIL;
 
				/* Break from the case statement						*/
				break;
				}
 
			case 1:
				{
				/* Now we have exactly one process that has registered	*/
				/* itself as the ATM layer in this node. Get the process*/
				/* handle and return the state pointer.					*/
				ith_process_record_handle = (OmsT_Pr_Handle) op_prg_list_access (proc_record_handle_list_ptr, 0);
 
				oms_pr_attr_get (ith_process_record_handle,
					"atm_state", OMSC_PR_POINTER, &atm_state_ptr,
					OPC_NIL);
 
				/* Break from the case statement						*/
				break;
				}

			default:
				{
				/* Now there are more than one ATM layer process that	*/
				/* has been identified for this node. Do a graph walk	*/
				/* to determine the ID of the ATM layer connected to	*/
				/* the requesting module.								*/
				layer_mod_id = ams_atm_layer_find (object_mod_id);

				for (ith_entry = 0; ith_entry < num_processes; ith_entry++)
					{
					ith_process_record_handle = (OmsT_Pr_Handle) op_prg_list_access (proc_record_handle_list_ptr, 
																ith_entry);				
					oms_pr_attr_get (ith_process_record_handle,
						"module objid", OMSC_PR_OBJID, &ith_mod_id,
						OPC_NIL);

					/* Check if the object ID of the ith module matches	*/
					/* the object ID that was returned by graph walk.	*/
					if (layer_mod_id == ith_mod_id)
						{
						/* We have found a match get the atm state info	*/
						oms_pr_attr_get (ith_process_record_handle,
							"atm_state", OMSC_PR_POINTER, &atm_state_ptr,
							OPC_NIL);

						/* Break out of the for loop					*/
						break;
						}
					}
		
				/* Break from the case statement						*/
				break;
				}
 
			/* End of the switch statement.								*/
			}
	
		/* Clean up the allocations for process discovery				*/
		/* Remove the linked list cells.								*/ 	
		for (ith_entry = 0; ith_entry < num_processes; ith_entry++)
        	{
            ith_process_record_handle = (OmsT_Pr_Handle) op_prg_list_remove (proc_record_handle_list_ptr, 
                                                                			OPC_LISTPOS_HEAD);
			}
		/* Free the list descriptor										*/
		op_prg_mem_free (proc_record_handle_list_ptr);
 
		/* If no match was foundatm_state_ptr should be OPC_NIL.	*/
		/* Else it should have a valid value.						*/
		FRET (atm_state_ptr);
		}
	} 
 
ATMC_EXPORT void 
ams_atm_state_print (AtmT_ATM_State* atm_state_ptr) 
	{
	AtmT_Port_Desc*		pdesc_ptr;
	int					i;

	/** This procedure prints out the information stored in an ATM node's	**/
	/** state data structure.												**/
	FIN (ams_atm_state_print (atm_state_ptr));

	/* Print a header string. */
	printf ("\nATM State data:\n");
	printf ("---------------\n\n");

	/* If the state pointer is NIL, then exit. */
	if (atm_state_ptr == OPC_NIL)
		{
		printf ("The ATM State pointer is NIL. \n\n");
		FOUT;
		}

	/* Display the address. */
	printf ("ATM address: %d\n\n", atm_state_ptr->atm_address);

	/* Determine is the port information is configured. */
	if (atm_state_ptr->vp_state_configured == OPC_FALSE)
		{
		printf ("The port, VP, and VC state is not configured yet.\n\n");
		FOUT;
		}

	/* Print the number of ports. */
	printf ("Port count: %d\n", atm_state_ptr->port_data.port_count);

	/* Print the instream to port mapping. */
	printf ("Instream to port map:\n");
	printf ("%10s %8s\n", "Instream", "Port");
	printf ("%10s %8s\n", "--------", "----");
	for (i = 0; i < atm_state_ptr->in_stream_map.stream_count; i++)
		{
		if (atm_state_ptr->in_stream_map.port_array [i] == -1)
			printf ("%10d %8s\n", i, "none");
		else printf ("%10d %8d\n", i, atm_state_ptr->in_stream_map.port_array [i]);
		}

	printf ("\n");
	/* Loop through the ports, printing out port data. */
	for (i = 0; i < atm_state_ptr->port_data.port_count; i++)
		{
		/* Obtain the i-th port pointer. */
		pdesc_ptr = &atm_state_ptr->port_data.port_array [i];

		/* Display port header. */
		printf ("----------------------------------------------------\n");
		printf ("Port: %d\n", i);

		/* Display the port data. */
		ams_atm_port_state_print (pdesc_ptr);
		}

	printf ("\n");

	FOUT;
	}


ATMC_EXPORT AtmT_Call_Desc*
ams_atm_call_add (PrgT_Mapping_Handle call_mapping, int call_ref)
	{
	AtmT_Call_Desc* 	call_desc_ptr;

	/** This procedure creates and initializes a call desc	**/
	/** data structure and adds it to the specified list.	**/
	/** Only the call ID field is set, all others are 		**/
	/** initialized with invalid values.					**/
	FIN (ams_atm_call_add (call_mapping_ptr, call_ref));

	/* Allocate a call desc data structure.  This call		*/
	/* will not return if it fails.							*/
	call_desc_ptr = ams_atm_call_desc_create ();

	/* Initilize the fields. */
	if (call_ref == AMSC_ATM_CALL_REF_NONE)
		call_desc_ptr->call_ref 	= AmsI_Call_Count++;
	else
		call_desc_ptr->call_ref 	= call_ref;

	/* Append it to the mapping of calls-in-progress. */
	prg_mapping_value_add (call_mapping, call_desc_ptr);

	FRET (call_desc_ptr);
	}

ATMC_EXPORT AtmT_Call_Desc*
ams_atm_call_desc_create (void)
	{
	AtmT_Call_Desc* 	call_desc_ptr;

	/** This procedure creates and initializes a call desc	**/
	/** data structure and adds it to the specified list.	**/
	/** Only the call ID field is set, all others are 		**/
	/** initialized with invalid values.					**/
	FIN (ams_atm_call_add (call_mapping_ptr, call_ref));

	/* Allocate a call desc data structure.  This call		*/
	/* will not return if it fails.							*/
	call_desc_ptr = (AtmT_Call_Desc*) ams_mem_alloc (sizeof (AtmT_Call_Desc));

	call_desc_ptr->call_ref				= AMSC_ATM_CALL_REF_NONE;
	call_desc_ptr->status 				= AMSC_ATM_CALL_STATUS_UNKNOWN;
	call_desc_ptr->dest_atm_addr		= AMSC_ATM_DEST_ADDR_UNSET;
	call_desc_ptr->to_src_port 			= AMSC_ATM_PORT_UNSET;
	call_desc_ptr->to_src_vpi 			= AMSC_ATM_VPI_UNSET;
	call_desc_ptr->to_src_vci 			= AMSC_ATM_VCI_UNSET;
	call_desc_ptr->src_qstat_written    = OPC_FALSE;
	call_desc_ptr->to_dest_port 		= AMSC_ATM_PORT_UNSET;
	call_desc_ptr->to_dest_vpi 			= AMSC_ATM_VPI_UNSET;
	call_desc_ptr->to_dest_vci 			= AMSC_ATM_VCI_UNSET;
	call_desc_ptr->dest_qstat_written   = OPC_FALSE;
	call_desc_ptr->aal_handle_ptr		= OPC_NIL;
	call_desc_ptr->vc_handle_ptr		= OPC_NIL;
	call_desc_ptr->traf_contract_ptr	= OPC_NIL;
	call_desc_ptr->aal_params_struct_ptr= OPC_NIL;
	call_desc_ptr->acr_stat_written 	= OPC_FALSE; 

	/* Initialize the End-to-End delay statistics data 	*/
	/* structure.  This will be used only in nodes that	*/
	/* are the call's destination.						*/
	ams_stat_data_init (&call_desc_ptr->ete_stat_data);

	FRET (call_desc_ptr);
	}

ATMC_EXPORT void
ams_atm_call_stale (PrgT_Mapping_Handle call_mapping, int call_ref)
	{
	AtmT_Call_Desc* 	call_desc_ptr;

	/** This procedure makes a call 'stale' if it's in the		**/
	/** calls-in-progress list.  If the call is not in the list,**/
	/** then an error message is displayed and the simulation	**/
	/** terminated.	 Stale calls are cleaned out of the call	**/
	/** list when the procedure ams_atm_call_mapping_scrub () is	**/
	/** called.													**/
	FIN (ams_atm_call_stale (call_mapping_ptr, call_ref));

	call_desc_ptr = (AtmT_Call_Desc*) prg_mapping_value_get (call_mapping, &call_ref);

	if (call_desc_ptr)
		{
		/* This is the call. Set the stale time */ 
		/* and break out of the loop.			*/
		call_desc_ptr->status = AMSC_ATM_CALL_STATUS_NULL;
		call_desc_ptr->stale_time = op_sim_time ();
		}
	else
		{
		char				error_msg [128];

		/* No match was found. Issue error message and terminate	*/
		/* the simulation. First construct the error message.		*/
		sprintf (error_msg, "Unable to locate call descriptor for call with ID = %d", call_ref);
		ams_atm_error (error_msg, OPC_NIL, OPC_NIL);
		}

	FOUT;
	}


ATMC_EXPORT void
ams_atm_call_remove (PrgT_Mapping_Handle call_mapping, int call_ref)
	{
	AtmT_Call_Desc* 	call_desc_ptr;
	
	/** This procedure removes and deallocates a call from the 	**/
	/** calls-in-progress list.  If the call is not in the list,**/
	/** then an error message is displayed and the simulation	**/
	/** terminated.												**/
	FIN (ams_atm_call_remove (call_mapping_ptr, call_ref));

	call_desc_ptr = (AtmT_Call_Desc*) prg_mapping_value_get (call_mapping, &call_ref);
	if (call_desc_ptr)
		{
		prg_mapping_key_remove (call_mapping, &call_ref);

		/* Destroy the traffic contract if set. */
		/* if (call_desc_ptr->traf_contract_ptr != OPC_NIL)
			ams_traffic_contract_destroy (call_desc_ptr->traf_contract_ptr); */

		/* Destroy the QoS Parms				*/
		/* if (call_desc_ptr->qos_parms_ptr != OPC_NIL)
			ams_qos_parms_destroy (call_desc_ptr->qos_parms_ptr); */

		/* Destroy the AAL Parms				*/
		if (call_desc_ptr->aal_params_struct_ptr != OPC_NIL)
			ams_aal_parms_destroy (call_desc_ptr->aal_params_struct_ptr);

		/* Destroy the call desc. */
		ams_mem_free (call_desc_ptr);
		}
	else
		{
		char	error_msg [1024];
		
		/* No match was found. Issue error message and terminate	*/
		/* the simulation. First construct the error message.		*/
		sprintf (error_msg, "Unable to locate call descriptor for call with ID = %d.", call_ref);
		ams_atm_error (error_msg, OPC_NIL, OPC_NIL);
		}
	
	FOUT;
	}


ATMC_EXPORT AtmT_Call_Desc*
ams_atm_call_access (PrgT_Mapping_Handle call_mapping, int call_ref)
	{
	AtmT_Call_Desc* 	call_desc_ptr;
	
	/** This procedure gets, but does not remove, a call from the	**/
	/** calls-in-progress list.  If the call is not in the list,	**/
	/** then return NIL pointer.									**/
	FIN (ams_atm_call_access (call_mapping_ptr, call_ref));

	call_desc_ptr = (AtmT_Call_Desc*) prg_mapping_value_get (call_mapping, &call_ref);	
	
	FRET (call_desc_ptr);
	}

static void *
ams_atm_call_mapping_kov_proc (void * v)
	{
	// Key-of-value procedure for the call's mapping
	AtmT_Call_Desc * call_desc_ptr = (AtmT_Call_Desc *) v;

	// Key is a call ref
	return &call_desc_ptr->call_ref;
	}

static int
ams_atm_call_mapping_lessthan_proc (void * va, void * vb)
	{
	// Compare keys in call's mapping
	// (keys are call ref pointers)

	// must return 1 if keya is strictly less that keyb
	int * refa = (int*) va;
	int * refb = (int*) vb;

	if (*refa < *refb)
		return 1;

	return 0;
	}

ATMC_EXPORT PrgT_Mapping_Handle
ams_atm_call_mapping_create (void)
	{
	PrgT_Mapping_Handle call_mapping;
	
	// Create mapping of call_ref->call_desc
	FIN (ams_atm_call_mapping_create);

	// no destroy proc. Values are explicitly destroyed when removed from this mapping
	call_mapping = prg_mapping_create (ams_atm_call_mapping_kov_proc,
		ams_atm_call_mapping_lessthan_proc, OPC_NIL);
	
	FRET (call_mapping);
	}
			
ATMC_EXPORT AtmT_Call_Desc*
ams_atm_call_find (PrgT_Mapping_Handle call_mapping, int call_ref, int retry_count, int in_port)
    {
    AtmT_Call_Desc*     call_desc_ptr;
	
    /** This procedure gets, but does not remove, a call from the   **/
    /** calls-in-progress list.  If the call is not in the list,    **/
    /** then return NIL pointer.                                    **/
    FIN (ams_atm_call_find (call_mapping_ptr, call_ref, retry_count, in_port));

	call_desc_ptr = (AtmT_Call_Desc*) prg_mapping_value_get (call_mapping, &call_ref);	
	
	if ((call_desc_ptr != OPC_NIL) &&
		((in_port == call_desc_ptr->to_src_port && retry_count == call_desc_ptr->to_src_retry_count) ||
         (in_port == call_desc_ptr->to_dest_port && retry_count == call_desc_ptr->to_dest_retry_count)))
        {
        FRET (call_desc_ptr);
        }
	else
		{
		FRET (OPC_NIL);
		}
    }


ATMC_EXPORT void
ams_atm_call_print (AtmT_Call_Desc* call_desc_ptr)
	{
	char			disp_string [128];

	/** This procedure prints out the contents of a call desc data structure. **/
	FIN (ams_atm_call_print (call_desc_ptr));

	/* Display the contents of the call desc data structure. */
	printf ("\n");
	printf ("%-20s %12d\n", "Call reference:", call_desc_ptr->call_ref);
	ams_atm_call_status_to_string (call_desc_ptr->status, disp_string);
	printf ("%-15s %17s\n", "Status:", disp_string);
 
	printf ("%-20s %12d\n", "Dest ATM addr:", call_desc_ptr->dest_atm_addr);
	printf ("%-20s %12d\n", "Dest NSAP:", call_desc_ptr->dest_nsap);
	printf ("%-20s %12d\n", "Calling Party Address:", call_desc_ptr->calling_party_address);

	printf ("%-20s %12d\n", "To source port:", call_desc_ptr->to_src_port);
	printf ("%-20s %12d\n", "To source VPI:", call_desc_ptr->to_src_vpi);
	printf ("%-20s %12d\n", "To source VCI:", call_desc_ptr->to_src_vci);
	printf ("%-20s %12d\n", "To destination port:", call_desc_ptr->to_dest_port);
	printf ("%-20s %12d\n", "To destination VPI:", call_desc_ptr->to_dest_vpi);
	printf ("%-20s %12d\n", "To destination VCI:", call_desc_ptr->to_dest_vci);

	printf ("AAL Handle Ici:\n");
	op_ici_print (call_desc_ptr->aal_handle_ptr);
	printf ("VC Handle Ici:\n");
	op_ici_print (call_desc_ptr->vc_handle_ptr);

	/* Display the Traffic contract. */
	if (call_desc_ptr->traf_contract_ptr != OPC_NIL)
		{
		printf ("Traffic contract:\n");
		ams_traffic_contract_print (call_desc_ptr->traf_contract_ptr);
		}

	/* Display the Requested QoS Parameters */
	if (call_desc_ptr->qos_parms_ptr != OPC_NIL)
		{
		printf ("Requested QoS Parameters:\n");
		ams_qos_parameters_print (call_desc_ptr->qos_parms_ptr);
		}

	FOUT;
	}


ATMC_EXPORT void
ams_atm_call_mapping_scrub (PrgT_Mapping_Handle call_mapping, int remove_time)
	{
	double				remove_before_time;

	/** This procedure removes and deallocates each call from the 	**/
	/** calls-in-progress list that has been in longer than the		**/
	/** time specified, if no longer in progress. 					**/
	FIN (ams_atm_call_mapping_scrub (call_mapping_ptr, remove_time));

	/* Determine the time before which stale calls will be removed.	*/
	remove_before_time = op_sim_time () - remove_time;

	/* Loop through the calls, checking each call. */
	prg_mapping_iterator_init (call_mapping);
	while (!prg_mapping_iterator_at_end (call_mapping))
		{
		AtmT_Call_Desc* call_desc_ptr = (AtmT_Call_Desc*) prg_mapping_iterator_value_get (call_mapping);

		/* Determine if call is to be removed. */
		if (call_desc_ptr != OPC_NIL &&
			call_desc_ptr->status == AMSC_ATM_CALL_STATUS_NULL &&
			call_desc_ptr->stale_time < remove_before_time)
			{
			/* This is call is stale.  Remove it from the	*/
			/* list and adjust the counters.				*/
			prg_mapping_iterator_value_remove (call_mapping);

			/* Destroy the call desc. */
			op_prg_mem_free (call_desc_ptr);
			}
		else
			{
			prg_mapping_iterator_advance (call_mapping);
			}
		}

	FOUT;
	}


ATMC_EXPORT void
ams_atm_call_mapping_print (PrgT_Mapping_Handle call_mapping)
	{
	/** This procedure prints out the contents of the specified call list. **/
	FIN (ams_atm_call_mapping_print (call_mapping_ptr));

	/* Display the header string. */
	printf ("Call list contents:\n");

	if (!prg_mapping_size (call_mapping))
		{
		printf ("Call list is empty.\n");
		FOUT;
		}
	
	/* Loop through the calls, printing each call. */
	prg_mapping_iterator_init (call_mapping);
	while (!prg_mapping_iterator_at_end (call_mapping))
		{
		AtmT_Call_Desc* call_desc_ptr = (AtmT_Call_Desc*) prg_mapping_iterator_value_get (call_mapping);

		/* Print the call. */
		if (call_desc_ptr != OPC_NIL)
			ams_atm_call_print (call_desc_ptr);

		prg_mapping_iterator_advance (call_mapping);
		}

	FOUT;
	}

/***** Call signalling support procedures. *****/


ATMC_EXPORT Compcode
ams_atm_avail_vp_vc_find (AtmT_ATM_State* atm_state_ptr, int port_value, int* vpi_value_ptr, int* vci_value_ptr, 
		AmsT_Traf_Contract* traf_con_ptr, AmsT_QoS_Parms* qos_parms_ptr, int qos_class, Boolean rev_dir_flag,
		PnniT_Crankback_IE* crankback_ie)
	{
	AtmT_Port_Desc*		pdesc_ptr;
	AtmT_VP_Desc*		vp_ptr;
	int					vpi_index, vci_index;
	int					crankback_vci_index;
	int					vc_count;
	AtmT_VC_Desc		**vc_pptr;
	
	/** This procedure finds a VPI and VCI value for a channel in		**/
	/** the specified direction in the specified port.  If there is		**/
	/** no VP with sufficient available bandwidth and correct QoS		**/
	/** class, then a failure status is returned; otherwise, success.	**/
	/** No state information is modified concerning the VP and VCs.		**/
	FIN (ams_atm_avail_vp_vc_find (<args>));

	if (op_prg_odb_ltrace_active ("ams_atm"))
		if (traf_con_ptr == OPC_NIL)
			op_prg_odb_print_major ("ams_atm_support_v3: ams_atm_avail_vp_vc_find: traf_con_ptr == OPC_NIL", OPC_NIL);
	
	/* Obtain the port desc pointer. */
	pdesc_ptr = &atm_state_ptr->port_data.port_array [port_value];

	if (*vpi_value_ptr < 1)
		{
		/* Loop through the VPs on the port and find	*/
		/* one with sufficient bandwidth.				*/
		for (vpi_index = 0; vpi_index < pdesc_ptr->vp_data.vp_count; vpi_index++)
			{
			/* Removing the restriction on SIGVP		*/

			/* Obtain the vpi_index-th in_VP pointer. 	*/
			vp_ptr = &pdesc_ptr->vp_data.vp_array [vpi_index];

			/* Determine if this VP can support the 	*/
			/* traffic.									*/
			if (ams_atm_vp_supports_traffic (atm_state_ptr, port_value, 
					vpi_index, traf_con_ptr, qos_parms_ptr, qos_class, rev_dir_flag) == OPC_TRUE)
				{
				/* This VP has sufficient bandwidth.	*/
				/* Break out of loop.					*/
				*vpi_value_ptr = vpi_index;
				break;
				}

			/* This VP has insufficient bandwidth. Try	*/
			/* the next one.  Set the pointer to NIL, 	*/
			/* so that it can verified if the VP search	*/
			/* failed.									*/
			vp_ptr = OPC_NIL;
			}

		/* If the VP pointer is NIL, then the search	*/
		/* failed.  Handle failure.						*/
		if (vp_ptr == OPC_NIL)
			{
			FRET (OPC_COMPCODE_FAILURE);
			}
		}
	else
		{
		/* This is a call setup request from another	*/
		/* node. Check whether the vpi_value supports 	*/
		/* the traffic.									*/
		vp_ptr = &pdesc_ptr->vp_data.vp_array [*vpi_value_ptr];
		
		if (ams_atm_vp_supports_traffic (atm_state_ptr, port_value, *vpi_value_ptr, traf_con_ptr,
					qos_parms_ptr, qos_class, rev_dir_flag) != OPC_TRUE)
			{
			FRET (OPC_COMPCODE_FAILURE);
			}
		}

	/* Determine if there is an already available	*/
	/* VC within the VP.							*/
	if (vp_ptr->avail_vc_count == 0)
		{
		/* There are no available VCs at this time.	*/
		/* Add one more VC data structure.			*/
		ams_atm_vc_elements_add (vp_ptr, 1);

		/* Just added vc is free */
		*vci_value_ptr = vp_ptr->vc_count-1;
		FRET (OPC_COMPCODE_SUCCESS);
		}

	/* Search for an available VC.	*/
	/* Cache few things for speed */
	/* Do not use a VCI value which caused a crankback */
	if (crankback_ie && crankback_ie->blocked_transit_ptr)
		crankback_vci_index = crankback_ie->blocked_transit_ptr->vci;
	else
		crankback_vci_index = -1;

	vc_count = vp_ptr->vc_count;
	vc_pptr = vp_ptr->vc_array;
	
	for (vci_index = 0; vci_index < vc_count; vci_index++, vc_pptr++)
		{		
		/* Determine if the VC is free. */
		if (vci_index != crankback_vci_index &&
			(**vc_pptr).status == AMSC_VC_FREE)
			{
			/* The VC is free.  Break out of the loop. */
			*vci_value_ptr = vci_index;
			FRET (OPC_COMPCODE_SUCCESS);
			}
		}

	FRET (OPC_COMPCODE_FAILURE);
	}


ATMC_EXPORT AtmT_VC_Desc*
ams_atm_vp_vc_alloc (AtmT_ATM_State* atm_state_ptr, int port_value, int vpi_value, int vci_value, 
	int qos_class, AmsT_Traf_Contract* traf_con_ptr, AmsT_QoS_Parms* qos_parms_ptr, 
	Boolean rev_dir_flag)
	{
	int					vc_add_count;
	double				pcr, scr, mcr;
	double				requested_bandwidth;
	AtmT_Port_Desc*		pdesc_ptr = OPC_NIL;
	AtmT_VP_Desc*		vp_ptr = OPC_NIL;
	AtmT_VC_Desc*		vc_ptr = OPC_NIL;
	AtmT_QoS_Level*		qos_level_ptr = OPC_NIL;
	OmsT_Qm_Info        *qm_info_ptr = OPC_NIL;

	/** This procedure allocates the VPI and VCI to the call and 	**/
	/** adjusts the available bandwidth values.  The pointer to 	**/
	/** the specified VC ds is returned.							**/
	FIN (ams_atm_vp_vc_alloc (<args>));

	/* Verify that the index values are valid.					*/
	ams_atm_port_vp_vc_verify (atm_state_ptr, port_value, vpi_value, vci_value);

	/* Obtain pointers to the port, VP and VC data structures. 	*/
	pdesc_ptr = &atm_state_ptr->port_data.port_array [port_value];
	vp_ptr = &pdesc_ptr->vp_data.vp_array [vpi_value];

	/* Cache the buffer data pointer */
	qm_info_ptr = pdesc_ptr->qm_info;
	
	/* Obtain the matching qos level */
	qos_level_ptr = (AtmT_QoS_Level*) ams_tm_find_level_match (vp_ptr->qos_level_aptr, qos_class, 
										traf_con_ptr, qos_parms_ptr, rev_dir_flag);

	if (qos_level_ptr == OPC_NIL)
		{
		/* It will not be possible to allocate a VC since	*/
		/* There is no QoS level match.						*/
		/* Terminate the simulation with an error message	*/
		/* Note that in general, this situation will not be	*/
		/* encountered since the CAC algorithm must be		*/
		/* executed before an attempt is made to allocate	*/
		/* a VC. The CAC algorithm should reject the call	*/
		/* in event that there is no QoS match				*/
		ams_atm_error ("Unable to find a matching QoS level to allocate a VC",
			"This call should have been rejected by the call admission control", OPC_NIL);
		}

	if (vci_value >= vp_ptr->vc_count)
		{
		/* The requested VC is greater than any in the VP.  Add enough	*/
		/* VCs to cover the request.									*/
		vc_add_count = (vci_value - vp_ptr->vc_count) + 1;
		ams_atm_vc_elements_add (vp_ptr, vc_add_count);
		}
	vc_ptr = vp_ptr->vc_array [vci_value];

	/* Every VC will have a queue pointer that will be 		*/
	/* assigned based on the call's requested QoS level.	*/
	/* Any time a cell is received with a specific VP, VC	*/
	/* this queue pointer will be used to locate the queue	*/
	/* where the cell should be buffered					*/
	if (vc_ptr->qinfo_ptr == OPC_NIL)
		{
		/* If the QoS level has been assigned to be a per	*/
		/* VC queue, then create a new buffer for every VC	*/
		/* and assign a new queue index. If not, use the	*/
		/* queue number of the selected queue				*/
		if (qos_level_ptr->queue_type != AMSC_PER_VC_QUEUE)
			{
			vc_ptr->qinfo_ptr = qos_level_ptr->qinfo_ptr;
			vc_ptr->qos_level_list_index = qos_level_ptr->list_index;
			}
		else
			{
			/* Create a new per VC buffer and assign its	*/
			/* numerical index for this VC					*/
			vc_ptr->qinfo_ptr = ams_tm_per_vc_buffer_create (qm_info_ptr, qos_class, port_value, 
																vpi_value, vci_value);
			vc_ptr->qos_level_list_index = qos_level_ptr->list_index;
			}
		}

	/* Verify that the VC is not in use. */
	if (vc_ptr->status == AMSC_VC_IN_USE)
		FRET (OPC_NIL);

	/* Set VP's fields. */
	if (rev_dir_flag == OPC_TRUE)
		{
		pcr = traf_con_ptr->called_ctd.src_traf_desc.pcr * AMSC_ATM_CELL_SIZE;
		scr = traf_con_ptr->called_ctd.src_traf_desc.scr * AMSC_ATM_CELL_SIZE;
		mcr = traf_con_ptr->called_ctd.src_traf_desc.mcr * AMSC_ATM_CELL_SIZE;
		vp_ptr->avail_vc_count--;
		vc_ptr->status = AMSC_VC_IN_USE;
		vp_ptr->status = AMSC_VP_IN_USE;
		}
	else
		{
		pcr = traf_con_ptr->calling_ctd.src_traf_desc.pcr * AMSC_ATM_CELL_SIZE;
		scr = traf_con_ptr->calling_ctd.src_traf_desc.scr * AMSC_ATM_CELL_SIZE;
		mcr = traf_con_ptr->calling_ctd.src_traf_desc.mcr * AMSC_ATM_CELL_SIZE;
		vp_ptr->avail_vc_count--;
		vc_ptr->status = AMSC_VC_IN_USE;
		vp_ptr->status = AMSC_VP_IN_USE;
		}

	/*********************************************************/
	/** There are two types of bandwidth allocation schemes	**/
	/** 1) Fixed bandwidth allocation - This type of		**/
	/**    allocation allocates bandwidth from the 			**/
	/**    dedicated bandwidth pool of the queue. This 		**/
	/**    type of scheme is employed when the queue is 	**/
	/**    partitioned and does not use the common 			**/
	/**    bandwidth pool									**/
	/** 2) Dynamic bandwidth allocation - This type of		**/
	/**    allocation allocates badnwidth from the common	**/
	/**    shared bandwidth pool. All categories use the	**/
	/**    same common pool to allocate bandwidth			**/
	/*********************************************************/
	
	/* Subtract the cell rate based on the QoS */
	switch (qos_class)
		{
		case (AMSC_QOS_CLASS_CBR):
			{
			/* Bandwidth requested by the call	*/
			requested_bandwidth = pcr;
			
			if ((!AMSC_CONTROL_CHANNEL_DATA (vpi_value, vci_value)) && (vpi_value == AMSC_ATM_SIGVP_VPI))
				{
				/* Take the oversubscription factor	into	*/
				/* account when allocating bandwidth		*/
				requested_bandwidth = pcr/qos_level_ptr->oversub_factor;
				
				/* Update the available port bandwidth and 	*/
				/* the link reservation statistics			*/
				pdesc_ptr->avail_bandwidth_out -= pcr;
				pdesc_ptr->qos_class_used_bandwidth [AMSC_QOS_CLASS_CBR] += pcr;
				ams_atm_link_utilized (atm_state_ptr, port_value, pcr);
				ams_atm_link_utilized_per_qos_class_level (atm_state_ptr, port_value, pcr, AMSC_QOS_CLASS_CBR);
				}
			
			/* Based on the type of allocation scheme,	*/
			/* bandwidth is taken from either the 		*/
			/* dedicated fixed bandwidth pool or the	*/
			/* shared bandwidth pool					*/
			if (qos_level_ptr->bandwidth_allocation == AtmC_Fixed_Allocation)
				{
				/* Fixed allocation scheme	*/
				qos_level_ptr->max_avail_bw -= requested_bandwidth;
				}
			else
				{
				/* Shared allocation scheme	*/
				pdesc_ptr->avail_shared_bandwidth -= requested_bandwidth;
				}
			
			vp_ptr->avail_bandwidth -= requested_bandwidth;
			vc_ptr->alloc_bandwidth += pcr;

			break;
			}
		case (AMSC_QOS_CLASS_RT_VBR):
			{
			/* Bandwidth requested by the call	*/
			requested_bandwidth = scr;
			
			if ((!AMSC_CONTROL_CHANNEL_DATA (vpi_value, vci_value)) && (vpi_value == AMSC_ATM_SIGVP_VPI))
				{
				/* Take the oversubscription factor	into	*/
				/* account when allocating bandwidth		*/
				requested_bandwidth = scr/qos_level_ptr->oversub_factor;
				
				/* Update the available port bandwidth and 	*/
				/* the link reservation statistics			*/
				pdesc_ptr->avail_bandwidth_out -= scr;
				pdesc_ptr->qos_class_used_bandwidth [AMSC_QOS_CLASS_RT_VBR] += scr;
				ams_atm_link_utilized (atm_state_ptr, port_value, scr);
				ams_atm_link_utilized_per_qos_class_level (atm_state_ptr, port_value, scr, AMSC_QOS_CLASS_RT_VBR);
				}
				
			/* Based on the type of allocation scheme,	*/
			/* bandwidth is taken from either the 		*/
			/* dedicated fixed bandwidth pool or the	*/
			/* shared bandwidth pool					*/
			if (qos_level_ptr->bandwidth_allocation == AtmC_Fixed_Allocation)
				{
				/* Fixed allocation scheme	*/
				qos_level_ptr->min_guaran_avail_bw -= requested_bandwidth;
				}
			else
				{
				/* Shared allocation scheme	*/
				pdesc_ptr->avail_shared_bandwidth -= requested_bandwidth;
				}
			
			vp_ptr->avail_bandwidth -= requested_bandwidth;
			vc_ptr->alloc_bandwidth += scr;
			
			break;
			}
		case (AMSC_QOS_CLASS_NRT_VBR):
			{
			/* Bandwidth requested by the call	*/
			requested_bandwidth = scr;
			
			if ((!AMSC_CONTROL_CHANNEL_DATA (vpi_value, vci_value)) && (vpi_value == AMSC_ATM_SIGVP_VPI))
				{
				/* Take the oversubscription factor	into	*/
				/* account when allocating bandwidth		*/
				requested_bandwidth = scr/qos_level_ptr->oversub_factor;
				
				/* Update the available port bandwidth and 	*/
				/* the link reservation statistics			*/
				pdesc_ptr->avail_bandwidth_out -= scr;
				pdesc_ptr->qos_class_used_bandwidth [AMSC_QOS_CLASS_NRT_VBR] += scr;
				ams_atm_link_utilized (atm_state_ptr, port_value, scr);
				ams_atm_link_utilized_per_qos_class_level (atm_state_ptr, port_value, scr, AMSC_QOS_CLASS_NRT_VBR);
				}
				
			/* Based on the type of allocation scheme,	*/
			/* bandwidth is taken from either the 		*/
			/* dedicated fixed bandwidth pool or the	*/
			/* shared bandwidth pool					*/
			if (qos_level_ptr->bandwidth_allocation == AtmC_Fixed_Allocation)
				{
				/* Fixed allocation scheme	*/
				qos_level_ptr->min_guaran_avail_bw -= requested_bandwidth;
				}
			else
				{
				/* Shared allocation scheme	*/
				pdesc_ptr->avail_shared_bandwidth -= requested_bandwidth;
				}
			
			vp_ptr->avail_bandwidth -= requested_bandwidth;
			vc_ptr->alloc_bandwidth += scr;
			
			break;
			}
		case (AMSC_QOS_CLASS_ABR):
			{
			/* Bandwidth requested by the call	*/
			requested_bandwidth = mcr;
			
			if ((!AMSC_CONTROL_CHANNEL_DATA (vpi_value, vci_value)) && (vpi_value == AMSC_ATM_SIGVP_VPI))
				{
				/* Take the oversubscription factor	into	*/
				/* account when allocating bandwidth		*/
				requested_bandwidth = mcr/qos_level_ptr->oversub_factor;
				
				/* Update the available port bandwidth and 	*/
				/* the link reservation statistics			*/
				pdesc_ptr->avail_bandwidth_out -= mcr;
				pdesc_ptr->qos_class_used_bandwidth [AMSC_QOS_CLASS_ABR] += mcr;
				ams_atm_link_utilized (atm_state_ptr, port_value, mcr);
				ams_atm_link_utilized_per_qos_class_level (atm_state_ptr, port_value, mcr, AMSC_QOS_CLASS_ABR);
				}
			
			/* Based on the type of allocation scheme,	*/
			/* bandwidth is taken from either the 		*/
			/* dedicated fixed bandwidth pool or the	*/
			/* shared bandwidth pool					*/
			if (qos_level_ptr->bandwidth_allocation == AtmC_Fixed_Allocation)
				{
				/* Fixed allocation scheme	*/
				qos_level_ptr->min_guaran_avail_bw -= requested_bandwidth;
				}
			else
				{
				/* Shared allocation scheme	*/
				pdesc_ptr->avail_shared_bandwidth -= requested_bandwidth;
				}
			
			vp_ptr->avail_bandwidth -= requested_bandwidth;
			vc_ptr->alloc_bandwidth += mcr;

			break;
			}
		case (AMSC_QOS_CLASS_UBR):
			{
			/* There will be no bandwidth allocated	*/
			/* for UBR calls as all of them will	*/
			/* be admitted if the PCR requested is	*/
			/* less than the maximum allocation for	*/
			/* the requested QoS level				*/
			vc_ptr->alloc_bandwidth += scr;
			
			if ((!AMSC_CONTROL_CHANNEL_DATA (vpi_value, vci_value)) && (vpi_value == AMSC_ATM_SIGVP_VPI))
				{
				pdesc_ptr->qos_class_used_bandwidth [AMSC_QOS_CLASS_UBR] += scr;
				ams_atm_link_utilized_per_qos_class_level (atm_state_ptr, port_value, scr, AMSC_QOS_CLASS_UBR);
				}

			break;
			}
		}

	FRET (vc_ptr);
	}

ATMC_EXPORT int 
ams_atm_vp_alloc (AtmT_ATM_State* atm_state_ptr, int port_value, int vpi_value, int qos_class,
	AmsT_Traf_Contract* traf_con_ptr, AmsT_QoS_Parms* qos_parms_ptr, Boolean rev_dir_flag)
	{
	AtmT_Port_Desc*		port_desc_ptr;
	AtmT_VP_Desc*		vp_ptr;
	AtmT_VP_Desc*		vp_ptr_1;
	AtmT_QoS_Level*		qos_level_ptr;
	AtmT_QoS_Level*		qos_level_ptr_supported;
	double				pcr, scr, mcr;
	double				requested_bandwidth;
	int					old_count;
	int					vp_add_count;
	int					vpi_index;
	
	/** This procedure allocates a new VP to a specified port and 	**/
	/** adjusts the available bandwidth values. It returns the VPI  **/
	/** value allocated.											**/
	FIN (ams_atm_vp_alloc (<args>));

	/* Obtain pointers to the port, VP data structures. 			*/
	port_desc_ptr = &atm_state_ptr->port_data.port_array [port_value];

	/* Get the count of the number of PVP's already configured on 	*/
	/* this port.													*/
	old_count = port_desc_ptr->vp_data.vp_count;

	if (vpi_value == AMSC_ATM_VPI_UNSET)
		{
		if (port_desc_ptr->vp_data.avail_vp_count == 0)
        	{
        	/* There are no available VCs at this time. */
        	/* Add one more VC data structure.          */
        	ams_atm_vp_elements_add (port_desc_ptr, 1);

			/* Get a pointer to the new vp ds just added.*/
        	vp_ptr = &port_desc_ptr->vp_data.vp_array [old_count];
       	 	}
 
    	/* Search for an available VP.  */
    	for (vpi_index = 0; vpi_index < port_desc_ptr->vp_data.vp_count; vpi_index++)
        	{
        	/* Obtain the vpi_index-th in VP pointer. */
        	vp_ptr = &port_desc_ptr->vp_data.vp_array [vpi_index];
 
        	/* Determine if the VP is free. */
        	if (vp_ptr->status == AMSC_VP_FREE)
            	{
				vpi_value = vpi_index;
				
            	/* The VP is free.  Break out of the loop. */
            	break;
            	} 
        	}
		}
	else if (vpi_value >= old_count)
		{
		/* The requested VC is greater than any in the VP.  Add enough	*/
		/* VCs to cover the request.									*/
		vp_add_count = (vpi_value - old_count) + 1;
		ams_atm_vp_elements_add (port_desc_ptr, vp_add_count);
		
		vp_ptr = &port_desc_ptr->vp_data.vp_array [vpi_value];
		}
	else
		{
		vp_ptr = &port_desc_ptr->vp_data.vp_array [vpi_value];
		}
	

	/* Get a pointer to the vp ds of the default VPI = 0 */
	vp_ptr_1 = &port_desc_ptr->vp_data.vp_array [AMSC_ATM_DEFAULT_VPI];

	vp_ptr->qos_desc.the_class = qos_class;
	vp_ptr->cost = vp_ptr_1->cost;
	vp_ptr->status = AMSC_VP_IN_USE;
	port_desc_ptr->vp_data.avail_vp_count--;

	/* Obtain the matching qos level from the qos level list of VP1	*/
	/* This is done since VP1 is configured with all the qos levels	*/
	/* and in order to add a new VP to this port, we need to find a */
	/* match with VP1. Also, when we add a new VP, we subtract the	*/
	/* BW from VP1.													*/
	qos_level_ptr_supported =
		(AtmT_QoS_Level*) ams_tm_find_level_match (vp_ptr_1->qos_level_aptr, qos_class, 
											traf_con_ptr, qos_parms_ptr, rev_dir_flag);

	if (qos_level_ptr_supported == OPC_NIL)
		{
		/* It will not be possible to allocate a VP since   */
		/* There is no QoS level match.                     */
		/* Terminate the simulation with an error message   */
		ams_atm_error ("Unable to find a matching QoS level to allocate a VP",
						"This call should have been rejected by the call admission control", OPC_NIL);
		}

	/* Create the supported QoS Levels by the VP. All VP's except 	*/
	/* VP 0 will have only one supported level.	These levels will	*/
	/* be used during call admission control for checking whether	*/
	/* the requested QoS matches the supported QoS.					*/
	qos_level_ptr = (AtmT_QoS_Level*) op_prg_mem_alloc (sizeof (AtmT_QoS_Level));
	qos_level_ptr->qos_class = qos_class;
	qos_level_ptr->cell_buffer_no = qos_level_ptr_supported->cell_buffer_no;
	qos_level_ptr->queue_type = qos_level_ptr_supported->queue_type;
	qos_level_ptr->qinfo_ptr = qos_level_ptr_supported->qinfo_ptr;
	qos_level_ptr->list_index = qos_level_ptr_supported->list_index;
	qos_level_ptr->shared_bw_ptr = OPC_NIL;
	qos_level_ptr->oversub_factor = 1.0; /* No oversubscription on VP 's	*/
	qos_level_ptr->bandwidth_allocation = AtmC_Fixed_Allocation;

	/* Get the values of the pcr, scr and mcr in bits/sec			*/
	if (rev_dir_flag == OPC_TRUE)
		{
		pcr = traf_con_ptr->called_ctd.src_traf_desc.pcr * AMSC_ATM_CELL_SIZE;
		scr = traf_con_ptr->called_ctd.src_traf_desc.scr * AMSC_ATM_CELL_SIZE;
		mcr = traf_con_ptr->called_ctd.src_traf_desc.mcr * AMSC_ATM_CELL_SIZE;
		}
	else
		{
		pcr = traf_con_ptr->calling_ctd.src_traf_desc.pcr * AMSC_ATM_CELL_SIZE;
		scr = traf_con_ptr->calling_ctd.src_traf_desc.scr * AMSC_ATM_CELL_SIZE;
		mcr = traf_con_ptr->calling_ctd.src_traf_desc.mcr * AMSC_ATM_CELL_SIZE;
		}

	/*********************************************************/
	/** There are two types of bandwidth allocation schemes	**/
	/** 1) Fixed bandwidth allocation - This type of		**/
	/**    allocation allocates bandwidth from the 			**/
	/**    dedicated bandwidth pool of the queue. This 		**/
	/**    type of scheme is employed when the queue is 	**/
	/**    partitioned and does not use the common 			**/
	/**    bandwidth pool									**/
	/** 2) Dynamic bandwidth allocation - This type of		**/
	/**    allocation allocates badnwidth from the common	**/
	/**    shared bandwidth pool. All categories use the	**/
	/**    same common pool to allocate bandwidth			**/
	/*********************************************************/
	
	/* Subtract the available BW from VP1 and assign it to the new	*/
	/* VP created.													*/
	switch (qos_class)
		{
		case (AMSC_QOS_CLASS_CBR):
			{
			/* Requested bandwidth by the call	*/
			requested_bandwidth = pcr;
			
			if (vpi_value != AMSC_ATM_SIGVP_VPI)
				{
				/* Take the oversubscription factor	into	*/
				/* account when allocating bandwidth		*/
				requested_bandwidth = pcr/qos_level_ptr_supported->oversub_factor;
				
				port_desc_ptr->avail_bandwidth_out -= pcr;
				port_desc_ptr->qos_class_used_bandwidth [AMSC_QOS_CLASS_CBR] += pcr;
				ams_atm_link_utilized (atm_state_ptr, port_value, pcr);
				ams_atm_link_utilized_per_qos_class_level (atm_state_ptr, port_value, pcr, AMSC_QOS_CLASS_CBR);
				}
				
			
			/* Based on the type of allocation scheme,	*/
			/* bandwidth is taken from either the 		*/
			/* dedicated fixed bandwidth pool or the	*/
			/* shared bandwidth pool					*/
			if (qos_level_ptr_supported->bandwidth_allocation == AtmC_Fixed_Allocation)
				{
				/* Fixed allocation scheme	*/
				qos_level_ptr_supported->max_avail_bw -= requested_bandwidth;
				}
			else
				{
				/* Shared allocation scheme	*/
				port_desc_ptr->avail_shared_bandwidth -= requested_bandwidth;
				}
			
			qos_level_ptr->max_avail_bw = pcr;
			qos_level_ptr->max_alloc_bw = pcr;
			qos_level_ptr->min_guaran_bw = pcr;
			qos_level_ptr->min_guaran_avail_bw = pcr;
			vp_ptr_1->avail_bandwidth -= requested_bandwidth;
			vp_ptr->total_bandwidth = pcr;
			vp_ptr->avail_bandwidth = pcr;
			
			break;
			}
		case (AMSC_QOS_CLASS_RT_VBR):
			{
			/* Requested bandwidth by the call	*/
			requested_bandwidth = scr;
			
			if (vpi_value != AMSC_ATM_SIGVP_VPI)
				{
				/* Take the oversubscription factor	into	*/
				/* account when allocating bandwidth		*/
				requested_bandwidth = scr/qos_level_ptr_supported->oversub_factor;
				
				port_desc_ptr->avail_bandwidth_out -= scr;
				port_desc_ptr->qos_class_used_bandwidth [AMSC_QOS_CLASS_RT_VBR] += scr;
				ams_atm_link_utilized (atm_state_ptr, port_value, scr);
				ams_atm_link_utilized_per_qos_class_level (atm_state_ptr, port_value, scr, AMSC_QOS_CLASS_RT_VBR);
				}
			
			/* Based on the type of allocation scheme,	*/
			/* bandwidth is taken from either the 		*/
			/* dedicated fixed bandwidth pool or the	*/
			/* shared bandwidth pool					*/
			if (qos_level_ptr_supported->bandwidth_allocation == AtmC_Fixed_Allocation)
				{
				/* Fixed allocation scheme	*/
				qos_level_ptr_supported->min_guaran_avail_bw -= requested_bandwidth;
				}
			else
				{
				/* Shared allocation scheme	*/
				port_desc_ptr->avail_shared_bandwidth -= requested_bandwidth;
				}
			
			qos_level_ptr->max_avail_bw = pcr;
			qos_level_ptr->max_alloc_bw = pcr;
			qos_level_ptr->min_guaran_bw = scr;
			qos_level_ptr->min_guaran_avail_bw = scr;
			vp_ptr_1->avail_bandwidth -= requested_bandwidth;
			vp_ptr->total_bandwidth = pcr;
			vp_ptr->avail_bandwidth = scr;
			
			break;
			}
		case (AMSC_QOS_CLASS_NRT_VBR):
			{
			/* Requested bandwidth by the call	*/
			requested_bandwidth = scr;
			
			if (vpi_value != AMSC_ATM_SIGVP_VPI)
				{
				/* Take the oversubscription factor	into	*/
				/* account when allocating bandwidth		*/
				requested_bandwidth = scr/qos_level_ptr_supported->oversub_factor;
				
				port_desc_ptr->avail_bandwidth_out -= scr;
				port_desc_ptr->qos_class_used_bandwidth [AMSC_QOS_CLASS_NRT_VBR] += scr;
				ams_atm_link_utilized (atm_state_ptr, port_value, scr);
				ams_atm_link_utilized_per_qos_class_level (atm_state_ptr, port_value, scr, AMSC_QOS_CLASS_NRT_VBR);
				}
				
			/* Based on the type of allocation scheme,	*/
			/* bandwidth is taken from either the 		*/
			/* dedicated fixed bandwidth pool or the	*/
			/* shared bandwidth pool					*/
			if (qos_level_ptr_supported->bandwidth_allocation == AtmC_Fixed_Allocation)
				{
				/* Fixed allocation scheme	*/
				qos_level_ptr_supported->min_guaran_avail_bw -= requested_bandwidth;
				}
			else
				{
				/* Shared allocation scheme	*/
				port_desc_ptr->avail_shared_bandwidth -= requested_bandwidth;
				}
			
			qos_level_ptr->max_avail_bw = pcr;
			qos_level_ptr->max_alloc_bw = pcr;
			qos_level_ptr->min_guaran_bw = scr;
			qos_level_ptr->min_guaran_avail_bw = scr;
			vp_ptr_1->avail_bandwidth -= requested_bandwidth;
			vp_ptr->total_bandwidth = pcr;
			vp_ptr->avail_bandwidth = scr;

			break;
			}
		case (AMSC_QOS_CLASS_ABR):
			{
			/* Requested bandwidth by the call	*/
			requested_bandwidth = mcr;
			
			if (vpi_value != AMSC_ATM_SIGVP_VPI)
				{
				/* Take the oversubscription factor	into	*/
				/* account when allocating bandwidth		*/
				requested_bandwidth = mcr/qos_level_ptr_supported->oversub_factor;
				
				port_desc_ptr->avail_bandwidth_out -= mcr;
				port_desc_ptr->qos_class_used_bandwidth [AMSC_QOS_CLASS_ABR] += mcr;
				ams_atm_link_utilized (atm_state_ptr, port_value, mcr);
				ams_atm_link_utilized_per_qos_class_level (atm_state_ptr, port_value, mcr, AMSC_QOS_CLASS_ABR);
				}
			
			/* Based on the type of allocation scheme,	*/
			/* bandwidth is taken from either the 		*/
			/* dedicated fixed bandwidth pool or the	*/
			/* shared bandwidth pool					*/
			if (qos_level_ptr_supported->bandwidth_allocation == AtmC_Fixed_Allocation)
				{
				/* Fixed allocation scheme	*/
				qos_level_ptr_supported->min_guaran_avail_bw -= requested_bandwidth;
				}
			else
				{
				/* Shared allocation scheme	*/
				port_desc_ptr->avail_shared_bandwidth -= requested_bandwidth;
				}
			
			qos_level_ptr->max_avail_bw = pcr;
			qos_level_ptr->max_alloc_bw = pcr;
			qos_level_ptr->min_guaran_bw = mcr;
			qos_level_ptr->min_guaran_avail_bw = mcr;
			vp_ptr_1->avail_bandwidth -= requested_bandwidth;
			vp_ptr->total_bandwidth = pcr;
			vp_ptr->avail_bandwidth = mcr;
			
			break;
			}
		case (AMSC_QOS_CLASS_UBR):
			{
			/* There will be no bandwidth allocated	*/
			/* for UBR calls as all of them will	*/
			/* be admitted if the PCR requested is	*/
			/* less than the maximum allocation for	*/
			/* the requested QoS level				*/
			qos_level_ptr->max_alloc_bw = pcr;
			vp_ptr->avail_bandwidth = scr;
			
			if (vpi_value != AMSC_ATM_SIGVP_VPI)
				{
				port_desc_ptr->qos_class_used_bandwidth [AMSC_QOS_CLASS_UBR] += scr;
				ams_atm_link_utilized_per_qos_class_level (atm_state_ptr, port_value, scr, AMSC_QOS_CLASS_UBR);
				}

			break;
			}
		}

	/* The ABR capacity is summed up if the class is ABR*/
	if (qos_level_ptr->qos_class == AMSC_QOS_CLASS_ABR)
		{
		port_desc_ptr->abr_capacity = port_desc_ptr->abr_capacity + 
			(qos_level_ptr->max_alloc_bw/AMSC_ATM_CELL_SIZE);
		}

	/* Ensure that the ABR capacity does not exceed the	*/
	/* link bandwidth									*/
	if (port_desc_ptr->abr_capacity > port_desc_ptr->avail_bandwidth_out)
		{
		port_desc_ptr->abr_capacity = port_desc_ptr->avail_bandwidth_out;
		}
	
	/* Assign the QoS Parameters	*/
	qos_level_ptr->qos_parms_ptr = qos_parms_ptr;
	
	/* Create the traffic paramter structure	*/
	vp_ptr->traf_parms_ptr = (AmsT_Traf_Parms*) op_prg_mem_alloc (sizeof (AmsT_Traf_Parms));

	/* Copy the traffic contract parameters to traffic parameters in QoS Level 	*/
	/* The traffic parameters are set only for PVP connections					*/
	ams_atm_traffic_parameters_obtain (vp_ptr->traf_parms_ptr, traf_con_ptr);
	
	/* Set the list index	*/
	qos_level_ptr->list_index = 1;

	/* Insert the completed level within the array      */
	vp_ptr->qos_level_aptr [qos_class] =  qos_level_ptr;

	FRET (vpi_value);
	}


ATMC_EXPORT void
ams_atm_port_vp_vc_verify (AtmT_ATM_State* atm_state_ptr, int port_value, int vpi_value, int vci_value)
	{
	AtmT_Port_Desc*		pdesc_ptr;
	const char*			attempt_msg = "Attempted to determine use of VP/VC on port.";

	/** This procedure verifies that the port, VPI, and VCI values are	**/
	/** valid.  If not, then an error message is displayed and the 		**/
	/** simulation is terminated.										**/
	FIN (ams_atm_port_vp_vc_verify (atm_state_ptr, port_value, vpi_value, vci_value));

	if (port_value < 0)
		{
		ams_atm_error (attempt_msg,
			"Port value provided is negative, which is not a valid value.", OPC_NIL);
		}
	else if (vpi_value < 0)
		{
		ams_atm_error (attempt_msg,
			"VPI value provided is negative, which is not a valid value.", OPC_NIL);
		}
	else if (vci_value < 0)
		{
		ams_atm_error (attempt_msg,
			"VCI value provided is negative, which is not a valid value.", OPC_NIL);
		}

	if (port_value >= atm_state_ptr->port_data.port_count)
		{
		ams_atm_error (attempt_msg,
			"Port value provided is greater than any actual port.", OPC_NIL);
		}
	else
		pdesc_ptr = &atm_state_ptr->port_data.port_array [port_value];

	if (vpi_value >= pdesc_ptr->vp_data.vp_count)
		{
		ams_atm_error (attempt_msg,
			"VPI value provided is greater than any actual VPI within the port.", OPC_NIL);
		}

	FOUT;
	}


ATMC_EXPORT Boolean
ams_atm_vp_vc_is_free (AtmT_ATM_State* atm_state_ptr, int port_value, int vpi_value, int vci_value, int* call_ref_ptr)
	{
	AtmT_Port_Desc*		pdesc_ptr;
	AtmT_VP_Desc*		vp_ptr;
	AtmT_VC_Desc*		vc_ptr;

	/** Determines if the VP/VC is already in use.  If so, OPC_FALSE is	**/
	/** returned and the call reference argument is filled in, if the	**/
	/** pointer is not NIL.												**/
	FIN (ams_atm_vp_vc_is_free (<args>));

	/* Verify that the index values are valid. */
	ams_atm_port_vp_vc_verify (atm_state_ptr, port_value, vpi_value, vci_value);

	/* Obtain the port and VP ds pointers. */
	pdesc_ptr = &atm_state_ptr->port_data.port_array [port_value];
	vp_ptr = &pdesc_ptr->vp_data.vp_array [vpi_value];

	/* Check the VCI value, and potentially obtain the VC ds pointer. */
	if (vci_value >= vp_ptr->vc_count)
		{
		/* The VC is not allocated, so it cannot be in use. */
		FRET (OPC_TRUE);
		}
	else
		vc_ptr = vp_ptr->vc_array [vci_value];

	/* Determine if the VC is in use.  */
	if (vc_ptr->status == AMSC_VC_IN_USE)
		{
		/* The VC is in use. If possible, set the  	*/
		/* call reference value. 					*/ 
		if (call_ref_ptr != OPC_NIL)
			*call_ref_ptr = vc_ptr->call_desc_ptr->call_ref;

		FRET (OPC_FALSE);
		}
	else
		FRET (OPC_TRUE);
	}

ATMC_EXPORT Boolean
ams_atm_vp_is_free (AtmT_ATM_State* atm_state_ptr, int port_value, int vpi_value)
	{
	AtmT_Port_Desc*     pdesc_ptr;
	AtmT_VP_Desc*       vp_ptr;

	/** Determines whether a VP is already in use. If so, OPC_FALSE is returned	**/
	/** else a OPC_TRUE is returned												**/
	FIN (ams_atm_vp_is_free (atm_state_ptr, port_value, vpi_value));

	/* Obtain the port and VP ds pointers. */
	pdesc_ptr = &atm_state_ptr->port_data.port_array [port_value];

	if (vpi_value >= pdesc_ptr->vp_data.vp_count)
		{
		/* The VP does not exist. So it is free	*/
		FRET (OPC_TRUE);
		}
	else
		{
		vp_ptr = &pdesc_ptr->vp_data.vp_array [vpi_value];

		/* Check the status of the VP to determine whether 	*/
		/* it is free or not.								*/
		if (vp_ptr->status == AMSC_VP_IN_USE)
			{
			FRET (OPC_FALSE);
			}
		else
			{
			FRET (OPC_TRUE);
			}
		}
	}


ATMC_EXPORT Boolean
ams_atm_vp_supports_traffic (AtmT_ATM_State* atm_state_ptr, int port_value, int vpi_value, 
	AmsT_Traf_Contract* traf_con_ptr, AmsT_QoS_Parms* qos_parms_ptr, int qos_class, Boolean rev_dir_flag)
	{
	AtmT_Port_Desc*			pdesc_ptr;
	AtmT_VP_Desc*			vp_ptr;
	double					pcr, scr, mcr, mbs;
	double					requested_bandwidth;
	Boolean					supports_traffic;
	char					disp_str[256];
	char					disp_str1[256];
	char					disp_str2[256];
	char					disp_str3[256];
	char					disp_str4[256];
	char					disp_str5[256];
	char					qos_class_string[32];
	AtmT_QoS_Level*			qos_level_ptr;
	Boolean					trace_cac_flag;
	static const char*		bw_alloc_scheme [] = {"DYNAMIC", "FIXED"};

	/** Determines if the VP can accomodate the traffic		**/
	/** requirements. If so, OPC_TRUE is returned; else, 	**/
	/** OPC_FALSE.											**/
	FIN (ams_atm_vp_supports_traffic (<args>));

	/* Initialize the trace flag to monitor CAC				*/
	trace_cac_flag = op_prg_odb_ltrace_active ("ams_atm_cac");

	/* Obtain the port and VP data structure pointers.		*/
	pdesc_ptr = &atm_state_ptr->port_data.port_array [port_value];
	vp_ptr = &pdesc_ptr->vp_data.vp_array [vpi_value];
	
	/* Check if the connection limit on the node has been	*/
	/* reached.												*/
	if (ams_atm_max_node_call_count_reached (atm_state_ptr) == OPC_TRUE)
		{
		/* A new call cannot be admitted	*/
		FRET (OPC_FALSE);
		}

	/* Check if the connection limit on the port has been	*/
	/* reached.												*/
	if (ams_atm_max_port_call_count_reached (pdesc_ptr, port_value) == OPC_TRUE)
		{
		/* A new call cannot be admitted on this node/port 	*/
		FRET (OPC_FALSE);
		}

	if (trace_cac_flag)
		if (traf_con_ptr == OPC_NIL)
			op_prg_odb_print_major ("ams_atm_support_v3: ams_atm_vp_supports_traffic: traf_con_ptr == OPC_NIL", OPC_NIL);
	
	if (vpi_value >= pdesc_ptr->vp_data.vp_count)
		{
		/* There is no VP for the given VPI value on the given port. */
		if (trace_cac_flag)
			{
			sprintf (disp_str, "There is no VP setup for VPI (%d) on port (%d) for node (%d).", vpi_value, port_value, atm_state_ptr->atm_address);
			op_prg_odb_print_minor (disp_str, OPC_NIL);
			}
		FRET (OPC_FALSE);
		}
	
	vp_ptr = &pdesc_ptr->vp_data.vp_array [vpi_value];
	
	if (vp_ptr == OPC_NIL)
		{
		/* There is no VP for the given VPI value on the given port. */
		if (trace_cac_flag)
			{
			sprintf (disp_str, "There is no VP setup for VPI (%d) on port (%d) for node (%d).", vpi_value, port_value, atm_state_ptr->atm_address);
			op_prg_odb_print_minor (disp_str, OPC_NIL);
			}
		FRET (OPC_FALSE);
		}
			
	if (rev_dir_flag == OPC_FALSE)
		{
		/* This is call admission for the forward direction */
		pcr = traf_con_ptr->calling_ctd.src_traf_desc.pcr * AMSC_ATM_CELL_SIZE;
		scr = traf_con_ptr->calling_ctd.src_traf_desc.scr * AMSC_ATM_CELL_SIZE;
		mcr = traf_con_ptr->calling_ctd.src_traf_desc.mcr * AMSC_ATM_CELL_SIZE;
		mbs = traf_con_ptr->calling_ctd.src_traf_desc.mbs * AMSC_ATM_CELL_SIZE;
		}
	else
		{
		/* This is call admission in the reverse direction	*/
		pcr = traf_con_ptr->called_ctd.src_traf_desc.pcr * AMSC_ATM_CELL_SIZE;
		scr = traf_con_ptr->called_ctd.src_traf_desc.scr * AMSC_ATM_CELL_SIZE;
		mcr = traf_con_ptr->called_ctd.src_traf_desc.mcr * AMSC_ATM_CELL_SIZE;
		mbs = traf_con_ptr->called_ctd.src_traf_desc.mbs * AMSC_ATM_CELL_SIZE;
		}

	/* Locate a matching QoS level given a set of traffic 	*/
	/* and QoS parameters									*/
	qos_level_ptr = (AtmT_QoS_Level*) ams_tm_find_level_match (vp_ptr->qos_level_aptr, qos_class, 
										traf_con_ptr, qos_parms_ptr, rev_dir_flag);

	/* If there is no matching QoS level, this port cannot	*/
	/* support the call										*/
	if (qos_level_ptr == OPC_NIL)
		{
		/* Print some debugging information					*/
		 if (trace_cac_flag) 
			{ 
			ams_qos_class_index_to_string_convert (qos_class, qos_class_string); 
			sprintf (disp_str, "Unable to find matching QoS Level for category (%s)", qos_class_string); 
			op_prg_odb_print_minor (disp_str, OPC_NIL);
			} 

		/* The call cannot be supported						*/
		supports_traffic = OPC_FALSE;
		
		/* Write this to the log file	*/
	    ams_atm_cannot_admit_call_log_write(qos_class, 
												traf_con_ptr, qos_parms_ptr, rev_dir_flag); 

		FRET (supports_traffic);
		}
	
	/** Call Admission Control is done based on a shared	**/
	/** bandwidth concept. Check if the requested 			**/
	/** bandwidth is less than the fixed guaranteed			**/
	/** bandwidth for the fixed allocation scheme. Else if	**/
	/** the dynamic allocation scheme is used, check if the	**/
	/** requested bandwidth is less than the available		**/
	/** dynamic shared bandwidth							**/
	
	/* Perform call admission for each category				*/
	switch (qos_class)
		{
		case (AMSC_QOS_CLASS_CBR):
			{
			/* Determine the requested bandwidth for the	*/
			/* call based on the oversubscription factor	*/
			if (vpi_value == AMSC_ATM_SIGVP_VPI)
				requested_bandwidth = pcr/qos_level_ptr->oversub_factor;
			else
				requested_bandwidth = pcr;
			
			/* For the CBR service category, the peak cell rate is	*/
			/* verified against the available bandwidth				*/
			if (((qos_level_ptr->bandwidth_allocation == AtmC_Fixed_Allocation) && (requested_bandwidth <= qos_level_ptr->max_avail_bw)) ||
				((qos_level_ptr->bandwidth_allocation == AtmC_Dynamic_Allocation) && (requested_bandwidth <= pdesc_ptr->avail_shared_bandwidth)))
				{
				/* Print some debugging information					*/
				if (trace_cac_flag)
					{
					op_prg_odb_print_minor ("Admitting CBR call successfully", OPC_NIL);
					}

				/* The CBR call can be admitted on this sector		*/
				supports_traffic = OPC_TRUE;
				}
			else
				{
				if (trace_cac_flag)
					{
					sprintf (disp_str,  "Requested peak bandwidth = %f Mbps", requested_bandwidth/1000000);
					sprintf (disp_str1, "Available guaranteed bandwidth = %f Mbps", qos_level_ptr->max_avail_bw/1000000);
					sprintf (disp_str2, "Available dynamic shared bandwidth = %f Mbps", pdesc_ptr->avail_shared_bandwidth/1000000);
					sprintf (disp_str3, "Bandwidth allocation mechanism = %s", bw_alloc_scheme [qos_level_ptr->bandwidth_allocation]);
					op_prg_odb_print_minor ("Unable to admit CBR call", disp_str, disp_str1, disp_str2, disp_str3, OPC_NIL);
					}

				/* The CBR call cannot be admitted on this sector	*/
				supports_traffic = OPC_FALSE;
		
				/* Write this to the log file	*/
	       		ams_atm_cannot_admit_category_log_write(qos_class, traf_con_ptr, requested_bandwidth, 
														qos_level_ptr, rev_dir_flag); 

				}

			break;
			}

		case (AMSC_QOS_CLASS_RT_VBR):
			{
			/* Determine the requested bandwidth for the	*/
			/* call based on the oversubscription factor	*/
			if (vpi_value == AMSC_ATM_SIGVP_VPI)
				requested_bandwidth = scr/qos_level_ptr->oversub_factor;
			else
				requested_bandwidth = scr;
			
			if ((pcr <= qos_level_ptr->max_alloc_bw) &&
				(((qos_level_ptr->bandwidth_allocation == AtmC_Fixed_Allocation) && (requested_bandwidth <= qos_level_ptr->min_guaran_avail_bw)) ||
				((qos_level_ptr->bandwidth_allocation == AtmC_Dynamic_Allocation) && (requested_bandwidth <= pdesc_ptr->avail_shared_bandwidth))))
				{
				/* Print some debugging information					*/
				if (trace_cac_flag)
					{
					op_prg_odb_print_minor ("Admitting RT VBR call successfully", OPC_NIL);
					}

				/* The VBR call can be admitted in this sector		*/
				supports_traffic = OPC_TRUE;
				}
			else
				{
				/* Print some debugging information					*/
				if (trace_cac_flag)
					{
					sprintf (disp_str,  "Requested peak bandwidth = %f Mpbs", pcr/1000000);
					sprintf (disp_str1, "Requested mean bandwidth = %f Mbps", requested_bandwidth/1000000);
					sprintf (disp_str2, "Available bandwidth = %f Mpbs", qos_level_ptr->max_alloc_bw/1000000);
					sprintf (disp_str3, "Available Minimum guaranteed bandwidth = %f Mbps", qos_level_ptr->min_guaran_avail_bw/1000000);
					sprintf (disp_str4, "Available dynamic shared bandwidth = %f Mbps", pdesc_ptr->avail_shared_bandwidth/1000000);
					sprintf (disp_str5, "Bandwidth allocation mechanism = %s", bw_alloc_scheme [qos_level_ptr->bandwidth_allocation]);
					op_prg_odb_print_minor ("Unable to admit RT_VBR call", disp_str, disp_str1, disp_str2, disp_str3, disp_str4, disp_str5, OPC_NIL);
					}
				
				/* The VBR call cannot be admitted in this sector	*/
				supports_traffic = OPC_FALSE;

				/* Write this to the log file	*/
	       		ams_atm_cannot_admit_category_log_write(qos_class, traf_con_ptr, requested_bandwidth, 
														qos_level_ptr, rev_dir_flag); 

				}

			break;
			}

		case (AMSC_QOS_CLASS_NRT_VBR):
			{
			/* Determine the requested bandwidth for the	*/
			/* call based on the oversubscription factor	*/
			if (vpi_value == AMSC_ATM_SIGVP_VPI)
				requested_bandwidth = scr/qos_level_ptr->oversub_factor;
			else
				requested_bandwidth = scr;
			
			if ((pcr <= qos_level_ptr->max_alloc_bw) &&
				(((qos_level_ptr->bandwidth_allocation == AtmC_Fixed_Allocation) && (requested_bandwidth <= qos_level_ptr->min_guaran_avail_bw)) ||
				((qos_level_ptr->bandwidth_allocation == AtmC_Dynamic_Allocation) && (requested_bandwidth <= pdesc_ptr->avail_shared_bandwidth))))
				{
				/* Print some debugging information					*/
				if (trace_cac_flag)
					{
					op_prg_odb_print_minor ("Admitting NRT VBR call successfully", OPC_NIL);
					}

				/* The VBR call can be admitted in this sector		*/
				supports_traffic = OPC_TRUE;
				}
			else
				{
				/* Print some debugging information					*/
				if (trace_cac_flag)
					{
					sprintf (disp_str,  "Requested peak bandwidth = %f Mpbs", pcr/1000000);
					sprintf (disp_str1, "Requested mean bandwidth = %f Mbps", requested_bandwidth/1000000);
					sprintf (disp_str2, "Available bandwidth  = %f Mpbs", qos_level_ptr->max_alloc_bw/1000000);
					sprintf (disp_str3, "Available Minimum guaranteed bandwidth = %f Mbps", qos_level_ptr->min_guaran_avail_bw/1000000);
					sprintf (disp_str4, "Available dynamic shared bandwidth = %f Mbps", pdesc_ptr->avail_shared_bandwidth/1000000);
					sprintf (disp_str5, "Bandwidth allocation mechanism = %s", bw_alloc_scheme [qos_level_ptr->bandwidth_allocation]);
					op_prg_odb_print_minor ("Unable to admit RT_VBR call", disp_str, disp_str1, disp_str2, disp_str3, disp_str4, disp_str5, OPC_NIL);
					}
				
				/* The VBR call cannot be admitted in this sector	*/
				supports_traffic = OPC_FALSE;

				/* Write this to the log file	*/
	       		ams_atm_cannot_admit_category_log_write(qos_class, traf_con_ptr, requested_bandwidth, 
														qos_level_ptr, rev_dir_flag); 
				}

			break;
			}

		case (AMSC_QOS_CLASS_ABR):
			{
			/* Determine the requested bandwidth for the	*/
			/* call based on the oversubscription factor	*/
			if (vpi_value == AMSC_ATM_SIGVP_VPI)
				requested_bandwidth = mcr/qos_level_ptr->oversub_factor;
			else
				requested_bandwidth = mcr;
			
			if ((pcr <= qos_level_ptr->max_alloc_bw) &&
				(((qos_level_ptr->bandwidth_allocation == AtmC_Fixed_Allocation) && (requested_bandwidth <= qos_level_ptr->min_guaran_avail_bw)) ||
				((qos_level_ptr->bandwidth_allocation == AtmC_Dynamic_Allocation) && (requested_bandwidth <= pdesc_ptr->avail_shared_bandwidth))))
				{
				/* Print some debugging information					*/
				if (trace_cac_flag)
					{
					op_prg_odb_print_minor ("Admitting ABR call successfully", OPC_NIL);
					}

				/* The VBR call can be admitted in this sector		*/
				supports_traffic = OPC_TRUE;
				}
			else
				{
				/* Print some debugging information					*/
				if (trace_cac_flag)
					{
					sprintf (disp_str,  "Requested peak bandwidth = %f Mpbs", pcr/1000000);
					sprintf (disp_str1, "Requested mean bandwidth = %f Mbps", requested_bandwidth/1000000);
					sprintf (disp_str2, "Available bandwidth = %f Mpbs", qos_level_ptr->max_alloc_bw/1000000);
					sprintf (disp_str3, "Available Minimum guaranteed bandwidth = %f Mbps", qos_level_ptr->min_guaran_avail_bw/1000000);
					sprintf (disp_str4, "Available dynamic shared bandwidth = %f Mbps", pdesc_ptr->avail_shared_bandwidth/1000000);
					sprintf (disp_str5, "Bandwidth allocation mechanism = %s", bw_alloc_scheme [qos_level_ptr->bandwidth_allocation]);
					op_prg_odb_print_minor ("Unable to admit RT_VBR call", disp_str, disp_str1, disp_str2, disp_str3, disp_str4, disp_str5, OPC_NIL);
					}
				
				/* The VBR call cannot be admitted in this sector	*/
				supports_traffic = OPC_FALSE;

				/* Write this to the log file	*/
	       		ams_atm_cannot_admit_category_log_write(qos_class, traf_con_ptr, requested_bandwidth, 
														qos_level_ptr, rev_dir_flag); 
				}

			break;
			}

		case (AMSC_QOS_CLASS_UBR):
			{
			if (pcr <= qos_level_ptr->max_alloc_bw)
				{
				/* Print some debugging information					*/
				if (trace_cac_flag)
					{
					op_prg_odb_print_minor ("Admitting UBR call successfully", OPC_NIL);
					}

				/* The VBR call can be admitted in this sector		*/
				supports_traffic = OPC_TRUE;
				}
			else
				{
				if (trace_cac_flag)
					{
					sprintf (disp_str, "Requested peak bandwidth is %f Mbps", pcr/1000000);
					sprintf (disp_str1, "Available bandwidth is %f Mbps", qos_level_ptr->max_avail_bw/1000000);
					op_prg_odb_print_minor ("Unable to admit UBR call", disp_str, disp_str1, OPC_NIL);
					}

				/* The UBR call cannot be admitted on this sector	*/
				supports_traffic = OPC_FALSE;

				/* Write this to the log file	*/
	       		ams_atm_cannot_admit_category_log_write(qos_class, traf_con_ptr, pcr, 
														qos_level_ptr, rev_dir_flag);
				}

			break;
			}

		default:
			{
			ams_atm_error ("Invalid QoS class specified for CAC", OPC_NIL, OPC_NIL);
			}
		}

	FRET (supports_traffic);
	}

ATMC_EXPORT Boolean
ams_atm_max_node_call_count_reached (AtmT_ATM_State* atm_state_ptr)
	{
	Boolean				limit_reached = OPC_FALSE;
	int					exceeding_port;
	int					current_limit;
		
	/** Check if the node can accept a new call				**/
	FIN (ams_atm_max_node_call_count_reached (AtmT_ATM_State* atm_state_ptr))
		
	/* Find the current call count on this node and check	*/
	/* if it can support a new call							*/
	if (atm_state_ptr->max_call_count > 0 &&
		atm_state_ptr->max_call_count - atm_state_ptr->current_call_count <= 0)
		{
		/* Set the output parameters						*/
		limit_reached = OPC_TRUE;

		/* exceeded	port									*/
		exceeding_port = AMSC_ATM_PORT_UNSET;

		/* Current limit on the exceeded port				*/
		current_limit = atm_state_ptr->max_call_count;
		}
	
	/* Log a message with the reason for failure, if needed	*/
	if (limit_reached)
		ams_atm_max_call_count_reached_log_write (exceeding_port, current_limit);

	FRET (limit_reached);
	}

ATMC_EXPORT Boolean
ams_atm_max_port_call_count_reached (AtmT_Port_Desc* pdesc_ptr, int port_value)
	{
	Boolean				limit_reached = OPC_FALSE;
	int					exceeding_port;
	int					current_limit;

	/** Check if the node and intended port can support a 	**/
	/** a new call. The node and port may have limits on 	**/
	/** the number of calls/connections that are supported  **/
	FIN (ams_atm_call_count_reached (port_desc_ptr, port_value))

	if (pdesc_ptr->max_call_count > 0 &&
		pdesc_ptr->max_call_count - pdesc_ptr->current_call_count <= 0)
		{
		/* This port cannot accept this call as it will		*/
		/* the maximum number of allowed ATM connections	*/
		limit_reached = OPC_TRUE;

		/* exceeded	port									*/
		exceeding_port = port_value;

		/* Current limit on the exceeded port				*/
		current_limit = pdesc_ptr->max_call_count;
		}

	/* Log a message with the reason for failure, if needed	*/
	if (limit_reached)
		ams_atm_max_call_count_reached_log_write (exceeding_port, current_limit);

	FRET (limit_reached);
	}

ATMC_EXPORT void
ams_atm_node_call_count_increment (AtmT_ATM_State* atm_state_ptr)
	{
	/** Just increments the number of calls that go through this node **/
	FIN (ams_atm_node_call_count_increment (atm_state_ptr))

	atm_state_ptr->current_call_count++;

	FOUT;
	}

ATMC_EXPORT void
ams_atm_node_call_count_decrement (AtmT_ATM_State* atm_state_ptr)
	{
	/** Just decrements the number of calls that go through this node **/
	FIN (ams_atm_node_call_count_decrement (atm_state_ptr))

	atm_state_ptr->current_call_count--;

	FOUT;
	}

ATMC_EXPORT void
ams_atm_port_call_count_increment (AtmT_ATM_State* atm_state_ptr, int port_value)
	{
	AtmT_Port_Desc*		pdesc_ptr = OPC_NIL;
	
	/** Increments the number of calls 	**/
	/** going through this port.		**/
	FIN (ams_atm_port_call_count_increment (AtmT_ATM_State*, int));
	
	pdesc_ptr = &atm_state_ptr->port_data.port_array [port_value];
	pdesc_ptr->current_call_count++;
	
	FOUT;
	}

ATMC_EXPORT void
ams_atm_port_call_count_decrement (AtmT_ATM_State* atm_state_ptr, int port_value)
	{
	AtmT_Port_Desc*		pdesc_ptr = OPC_NIL;

	/** Decrements the number of calls 	**/
	/** going through this port.		**/			
	FIN (ams_atm_port_call_count_decrement (AtmT_ATM_State*, int));
	
	pdesc_ptr = &atm_state_ptr->port_data.port_array [port_value];
	pdesc_ptr->current_call_count--;
	
	FOUT;
	}

ATMC_EXPORT void
ams_atm_vp_vc_free (AtmT_ATM_State* atm_state_ptr, int port_value, int vpi_value, int vci_value)	
	{
	int				i;
	AtmT_QoS_Level*	qos_level_ptr;
	AtmT_Port_Desc*	pdesc_ptr;
	AtmT_VP_Desc*	vp_ptr;
	AtmT_VC_Desc*	vc_ptr;
	char			disp_string [128];
	double			allocated_bandwidth;

	/** This procedure frees the specified VC. **/
	FIN (ams_atm_vp_vc_free (atm_state_ptr, port_value, vpi_value, vci_value));

	/* If either the port, VPI or VCI is UNSET, then just return. */
	if ((vpi_value == AMSC_ATM_VPI_UNSET)  ||
		(port_value == AMSC_ATM_VCI_UNSET) ||
		(vci_value == AMSC_ATM_VCI_UNSET))
		{
		FOUT;
		}

	/* Verify that the index values are valid. */
	ams_atm_port_vp_vc_verify (atm_state_ptr, port_value, vpi_value, vci_value);

	/* Obtain the relevant data structure pointers. */
	pdesc_ptr = &atm_state_ptr->port_data.port_array [port_value];
	vp_ptr = &pdesc_ptr->vp_data.vp_array [vpi_value];
	vc_ptr = vp_ptr->vc_array [vci_value];
	allocated_bandwidth = vc_ptr->alloc_bandwidth;

	/* Verify that the VC is not free already. */
	if (vc_ptr->status == AMSC_VC_FREE)
		{
		/* The VC is already free.  Display an error string and	*/
		/* terminate the simulation.							*/
		sprintf (disp_string, "Port (%d), VPI (%d), VCI (%d).", port_value, 
			vpi_value, vci_value);
		ams_atm_error ("The VC to be freed is already free.", disp_string, OPC_NIL);
		}

	/* Increment the available VC count. */
	vp_ptr->avail_vc_count++;

	/* Using the queue index assigned to the VC, locate the	*/
	/* QoS level from which bandwidth was originally taken	*/
	/* out for this VC										*/	
	for (i = 0; i < AMSC_QUEUE_COUNT; i++)
		{
		/* Access the ith QoS element*/
		qos_level_ptr = vp_ptr->qos_level_aptr [i];
		
		if (qos_level_ptr == OPC_NIL)
			continue;

		/* Compare the queue index of the VC with the one	*/
		/* specified for the QoS level						*/
		if ((vc_ptr->qinfo_ptr == qos_level_ptr->qinfo_ptr) || (vc_ptr->qos_level_list_index == qos_level_ptr->list_index))
			{
			/*********************************************************/
			/** Two types of bandwidth reallocation schemes			**/
			/** 1) Fixed bandwidth reallocation - This type of		**/
			/**    reallocation reallocates bandwidth to the 		**/
			/**    dedicated bandwidth pool of the queue. This 		**/
			/**    type of scheme is employed when the queue is 	**/
			/**    partitioned and does not use the common 			**/
			/**    bandwidth pool									**/
			/** 2) Dynamic bandwidth reallocation - This type of	**/
			/**    reallocation reallocates bandwidth to the common	**/
			/**    shared bandwidth pool. All categories use the	**/
			/**    same common pool to allocate bandwidth			**/
			/*********************************************************/
			
			/* Reassign bandwidth based on the QoS class	*/
			switch (qos_level_ptr->qos_class)
				{
				case (AMSC_QOS_CLASS_CBR):
					{
					if ((!AMSC_CONTROL_CHANNEL_DATA (vpi_value, vci_value)) && (vpi_value == AMSC_ATM_SIGVP_VPI))
						{
						/* Take into account the oversubscription when	*/
						/* reallocating the bandwidth back to the port	*/
						allocated_bandwidth = vc_ptr->alloc_bandwidth/qos_level_ptr->oversub_factor;
						
						pdesc_ptr->avail_bandwidth_out += vc_ptr->alloc_bandwidth;
						ams_atm_link_utilized (atm_state_ptr, port_value, vc_ptr->alloc_bandwidth);
						pdesc_ptr->qos_class_used_bandwidth [AMSC_QOS_CLASS_CBR] -= vc_ptr->alloc_bandwidth;
						ams_atm_link_utilized_per_qos_class_level (atm_state_ptr, port_value, vc_ptr->alloc_bandwidth, AMSC_QOS_CLASS_CBR);
						}
					
					/* Based on the type of reallocation scheme */
					/* bandwidth is reallocated to either the 	*/
					/* dedicated fixed bandwidth pool or the	*/
					/* shared bandwidth pool					*/
					if (qos_level_ptr->bandwidth_allocation == AtmC_Fixed_Allocation)
						{
						/* Fixed allocation scheme	*/
						qos_level_ptr->max_avail_bw += allocated_bandwidth;
						}
					else
						{
						/* Shared allocation scheme	*/
						pdesc_ptr->avail_shared_bandwidth += allocated_bandwidth;
						}
			
					break;
					}
				case (AMSC_QOS_CLASS_RT_VBR):
					{
					if ((!AMSC_CONTROL_CHANNEL_DATA (vpi_value, vci_value)) && (vpi_value == AMSC_ATM_SIGVP_VPI))
						{
						/* Take into account the oversubscription when	*/
						/* reallocating the bandwidth back to the port	*/
						allocated_bandwidth = vc_ptr->alloc_bandwidth/qos_level_ptr->oversub_factor;
						
						pdesc_ptr->avail_bandwidth_out += vc_ptr->alloc_bandwidth;
						ams_atm_link_utilized (atm_state_ptr, port_value, vc_ptr->alloc_bandwidth);
						pdesc_ptr->qos_class_used_bandwidth [AMSC_QOS_CLASS_RT_VBR] -= vc_ptr->alloc_bandwidth;
						ams_atm_link_utilized_per_qos_class_level (atm_state_ptr, port_value, vc_ptr->alloc_bandwidth, AMSC_QOS_CLASS_RT_VBR);
						}
						
					/* Based on the type of reallocation scheme */
					/* bandwidth is reallocated to either the 	*/
					/* dedicated fixed bandwidth pool or the	*/
					/* shared bandwidth pool					*/
					if (qos_level_ptr->bandwidth_allocation == AtmC_Fixed_Allocation)
						{
						/* Fixed allocation scheme	*/
						qos_level_ptr->min_guaran_avail_bw += allocated_bandwidth;
						}
					else
						{
						/* Shared allocation scheme	*/
						pdesc_ptr->avail_shared_bandwidth += allocated_bandwidth;
						}
					
					break;
					}
				case (AMSC_QOS_CLASS_NRT_VBR):
					{
					if ((!AMSC_CONTROL_CHANNEL_DATA (vpi_value, vci_value)) && (vpi_value == AMSC_ATM_SIGVP_VPI))
						{
						/* Take into account the oversubscription when	*/
						/* reallocating the bandwidth back to the port	*/
						allocated_bandwidth = vc_ptr->alloc_bandwidth/qos_level_ptr->oversub_factor;
						
						pdesc_ptr->avail_bandwidth_out += vc_ptr->alloc_bandwidth;
						ams_atm_link_utilized (atm_state_ptr, port_value,vc_ptr->alloc_bandwidth);
						pdesc_ptr->qos_class_used_bandwidth [AMSC_QOS_CLASS_NRT_VBR] -= vc_ptr->alloc_bandwidth;
						ams_atm_link_utilized_per_qos_class_level (atm_state_ptr, port_value, vc_ptr->alloc_bandwidth, AMSC_QOS_CLASS_NRT_VBR);
						}
						
					/* Based on the type of reallocation scheme */
					/* bandwidth is reallocated to either the 	*/
					/* dedicated fixed bandwidth pool or the	*/
					/* shared bandwidth pool					*/
					if (qos_level_ptr->bandwidth_allocation == AtmC_Fixed_Allocation)
						{
						/* Fixed allocation scheme	*/
						qos_level_ptr->min_guaran_avail_bw += allocated_bandwidth;
						}
					else
						{
						/* Shared allocation scheme	*/
						pdesc_ptr->avail_shared_bandwidth += allocated_bandwidth;
						}
					
					break;
					}
				case (AMSC_QOS_CLASS_ABR):
					{
					if ((!AMSC_CONTROL_CHANNEL_DATA (vpi_value, vci_value)) && (vpi_value == AMSC_ATM_SIGVP_VPI))
						{
						/* Take into account the oversubscription when	*/
						/* reallocating the bandwidth back to the port	*/
						allocated_bandwidth = vc_ptr->alloc_bandwidth/qos_level_ptr->oversub_factor;
						
						pdesc_ptr->avail_bandwidth_out += vc_ptr->alloc_bandwidth;
						ams_atm_link_utilized (atm_state_ptr, port_value,vc_ptr->alloc_bandwidth);
						pdesc_ptr->qos_class_used_bandwidth [AMSC_QOS_CLASS_ABR] -= vc_ptr->alloc_bandwidth;
						ams_atm_link_utilized_per_qos_class_level (atm_state_ptr, port_value, vc_ptr->alloc_bandwidth, AMSC_QOS_CLASS_ABR);
						}
						
					/* Based on the type of reallocation scheme */
					/* bandwidth is reallocated to either the 	*/
					/* dedicated fixed bandwidth pool or the	*/
					/* shared bandwidth pool					*/
					if (qos_level_ptr->bandwidth_allocation == AtmC_Fixed_Allocation)
						{
						/* Fixed allocation scheme	*/
						qos_level_ptr->min_guaran_avail_bw += allocated_bandwidth;
						}
					else
						{
						/* Shared allocation scheme	*/
						pdesc_ptr->avail_shared_bandwidth += allocated_bandwidth;
						}
					
					break;
					}
				case (AMSC_QOS_CLASS_UBR):
					{
					/* There will be no reassignment since	*/
					/* bandwidth was not allocated in the	*/
					/* first place							*/
					if ((!AMSC_CONTROL_CHANNEL_DATA (vpi_value, vci_value)) && (vpi_value == AMSC_ATM_SIGVP_VPI))
						{
						pdesc_ptr->qos_class_used_bandwidth [AMSC_QOS_CLASS_UBR] -= vc_ptr->alloc_bandwidth;
						ams_atm_link_utilized_per_qos_class_level (atm_state_ptr, port_value, vc_ptr->alloc_bandwidth, AMSC_QOS_CLASS_UBR);
						}

					break;
					}
				default:
					{
					/* Terminate the simulation with an error */
					ams_atm_error ("Invalid QoS class entry within this VP QoS levels", OPC_NIL, OPC_NIL);
					break;
					}
				}

			}
		}

	/* Re-assign the bandwidth to the VP's available pool. */
	vp_ptr->avail_bandwidth  += allocated_bandwidth;

	/* Set the VC status to FREE.	*/
	vc_ptr->status = AMSC_VC_FREE;

	/* Re-initialize the VC fields. */
	vc_ptr->alloc_bandwidth = 0.0;
	vc_ptr->qinfo_ptr = OPC_NIL;

	/* Unset the VPI/VCI values assocaited with this call.	*/
	if ((vc_ptr->call_desc_ptr->to_dest_port == port_value) && 
		(vc_ptr->call_desc_ptr->to_dest_vpi == vpi_value) &&
		(vc_ptr->call_desc_ptr->to_dest_vci == vci_value))
		{
		vc_ptr->call_desc_ptr->to_dest_vpi = AMSC_ATM_VPI_UNSET;
		vc_ptr->call_desc_ptr->to_dest_vci = AMSC_ATM_VCI_UNSET;
		}
	else
		{
		vc_ptr->call_desc_ptr->to_src_vpi = AMSC_ATM_VPI_UNSET;
		vc_ptr->call_desc_ptr->to_src_vci = AMSC_ATM_VCI_UNSET;
		}

	vc_ptr->call_desc_ptr = OPC_NIL;

	FOUT;
	}


ATMC_EXPORT void
ams_atm_vp_free (AtmT_ATM_State* atm_state_ptr, int port_value, int vpi_value)
	{
	AtmT_QoS_Level*	qos_level_ptr;
	AtmT_QoS_Level* qos_level_ptr_supported;
	AtmT_Port_Desc*	pdesc_ptr;
	AtmT_VP_Desc*	vp_ptr;
	AtmT_VP_Desc*	vp_ptr_1;
	int				qos_class;
	double			allocated_bandwidth;

	/** This procedure frees the specified VP. **/
	FIN (ams_atm_vp_free (atm_state_ptr, port_value, vpi_value));

	/* Obtain the relevant data structure pointers. */
	pdesc_ptr = &atm_state_ptr->port_data.port_array [port_value];
	vp_ptr = &pdesc_ptr->vp_data.vp_array [vpi_value];
	allocated_bandwidth = vp_ptr->avail_bandwidth;

	/* Get a pointer to the vp ds with vpi value 0	*/
	vp_ptr_1 = &pdesc_ptr->vp_data.vp_array [AMSC_ATM_DEFAULT_VPI];
	qos_class = vp_ptr->qos_desc.the_class;

	/* Access the qos_level from the VP that needs to be freed. This	*/
	/* VP can have only one QoS level.									*/
	qos_level_ptr = vp_ptr->qos_level_aptr [qos_class];

	if (qos_level_ptr == OPC_NIL)
		FOUT;
	
	/* Access the QoS element of VP1	*/
	qos_level_ptr_supported = vp_ptr_1->qos_level_aptr [qos_class];
	
	if (qos_level_ptr_supported == OPC_NIL)
		FOUT;
	
	/* Compare the queue index of the VP with the one   */
	/* specified for the QoS level of the port.         */
	if (qos_level_ptr_supported->qinfo_ptr == qos_level_ptr->qinfo_ptr)
		{
		/*********************************************************/
		/** Two types of bandwidth reallocation schemes			**/
		/** 1) Fixed bandwidth reallocation - This type of		**/
		/**    reallocation reallocates bandwidth to the 		**/
		/**    dedicated bandwidth pool of the queue. This 		**/
		/**    type of scheme is employed when the queue is 	**/
		/**    partitioned and does not use the common 			**/
		/**    bandwidth pool									**/
		/** 2) Dynamic bandwidth reallocation - This type of	**/
		/**    reallocation reallocates badnwidth to the common	**/
		/**    shared bandwidth pool. All categories use the	**/
		/**    same common pool to allocate bandwidth			**/
		/*********************************************************/
		
		/* Reassign bandwidth based on the QoS class	*/
		switch (qos_level_ptr->qos_class)
			{
			case (AMSC_QOS_CLASS_CBR):
				{
				if (vpi_value != AMSC_ATM_SIGVP_VPI)
					{
					/* Take into account the oversubscription when	*/
					/* reallocating the bandwidth back to the port	*/
					allocated_bandwidth = vp_ptr->avail_bandwidth/qos_level_ptr_supported->oversub_factor;
					
					pdesc_ptr->avail_bandwidth_out += vp_ptr->avail_bandwidth;
					ams_atm_link_utilized (atm_state_ptr, port_value,vp_ptr->avail_bandwidth);
					pdesc_ptr->qos_class_used_bandwidth [AMSC_QOS_CLASS_CBR] -= vp_ptr->avail_bandwidth;
					ams_atm_link_utilized_per_qos_class_level (atm_state_ptr, port_value, vp_ptr->avail_bandwidth, AMSC_QOS_CLASS_CBR);
					}
				
				/* Based on the type of reallocation scheme */
				/* bandwidth is reallocated to either the 	*/
				/* dedicated fixed bandwidth pool or the	*/
				/* shared bandwidth pool					*/
				if (qos_level_ptr->bandwidth_allocation == AtmC_Fixed_Allocation)
					{
					/* Fixed allocation scheme	*/
					qos_level_ptr_supported->max_avail_bw += allocated_bandwidth;
					}
				else
					{
					/* Shared allocation scheme	*/
					pdesc_ptr->avail_shared_bandwidth += allocated_bandwidth;
					}
					
				break;
				}
			case (AMSC_QOS_CLASS_RT_VBR):
				{
				if (vpi_value != AMSC_ATM_SIGVP_VPI)
					{
					/* Take into account the oversubscription when	*/
					/* reallocating the bandwidth back to the port	*/
					allocated_bandwidth = vp_ptr->avail_bandwidth/qos_level_ptr_supported->oversub_factor;
					
					pdesc_ptr->avail_bandwidth_out += vp_ptr->avail_bandwidth;
					ams_atm_link_utilized (atm_state_ptr, port_value,vp_ptr->avail_bandwidth);
					pdesc_ptr->qos_class_used_bandwidth [AMSC_QOS_CLASS_RT_VBR] -= vp_ptr->avail_bandwidth;
					ams_atm_link_utilized_per_qos_class_level (atm_state_ptr, port_value, vp_ptr->avail_bandwidth, AMSC_QOS_CLASS_RT_VBR);
					}
				
				/* Based on the type of reallocation scheme */
				/* bandwidth is reallocated to either the 	*/
				/* dedicated fixed bandwidth pool or the	*/
				/* shared bandwidth pool					*/
				if (qos_level_ptr->bandwidth_allocation == AtmC_Fixed_Allocation)
					{
					/* Fixed allocation scheme	*/
					qos_level_ptr_supported->min_guaran_avail_bw += allocated_bandwidth;
					}
				else
					{
					/* Shared allocation scheme	*/
					pdesc_ptr->avail_shared_bandwidth += allocated_bandwidth;
					}
				
				break;
				}
			case (AMSC_QOS_CLASS_NRT_VBR):
				{
				if (vpi_value != AMSC_ATM_SIGVP_VPI)
					{
					/* Take into account the oversubscription when	*/
					/* reallocating the bandwidth back to the port	*/
					allocated_bandwidth = vp_ptr->avail_bandwidth/qos_level_ptr_supported->oversub_factor;
					
					pdesc_ptr->avail_bandwidth_out += vp_ptr->avail_bandwidth;
					ams_atm_link_utilized (atm_state_ptr, port_value,vp_ptr->avail_bandwidth);
					pdesc_ptr->qos_class_used_bandwidth [AMSC_QOS_CLASS_NRT_VBR] -= vp_ptr->avail_bandwidth;
					ams_atm_link_utilized_per_qos_class_level (atm_state_ptr, port_value, vp_ptr->avail_bandwidth, AMSC_QOS_CLASS_NRT_VBR);
					}
				
				/* Based on the type of reallocation scheme */
				/* bandwidth is reallocated to either the 	*/
				/* dedicated fixed bandwidth pool or the	*/
				/* shared bandwidth pool					*/
				if (qos_level_ptr->bandwidth_allocation == AtmC_Fixed_Allocation)
					{
					/* Fixed allocation scheme	*/
					qos_level_ptr_supported->min_guaran_avail_bw += allocated_bandwidth;
					}
				else
					{
					/* Shared allocation scheme	*/
					pdesc_ptr->avail_shared_bandwidth += allocated_bandwidth;
					}
				
				break;
				}
			case (AMSC_QOS_CLASS_ABR):
				{
				if (vpi_value != AMSC_ATM_SIGVP_VPI)
					{
					/* Take into account the oversubscription when	*/
					/* reallocating the bandwidth back to the port	*/
					allocated_bandwidth = vp_ptr->avail_bandwidth/qos_level_ptr_supported->oversub_factor;
					
					pdesc_ptr->avail_bandwidth_out += vp_ptr->avail_bandwidth;
					ams_atm_link_utilized (atm_state_ptr, port_value,vp_ptr->avail_bandwidth);
					pdesc_ptr->qos_class_used_bandwidth [AMSC_QOS_CLASS_ABR] -= vp_ptr->avail_bandwidth;
					ams_atm_link_utilized_per_qos_class_level (atm_state_ptr, port_value, vp_ptr->avail_bandwidth, AMSC_QOS_CLASS_ABR);
					}
				
				/* Based on the type of reallocation scheme */
				/* bandwidth is reallocated to either the 	*/
				/* dedicated fixed bandwidth pool or the	*/
				/* shared bandwidth pool					*/
				if (qos_level_ptr->bandwidth_allocation == AtmC_Fixed_Allocation)
					{
					/* Fixed allocation scheme	*/
					qos_level_ptr_supported->min_guaran_avail_bw += allocated_bandwidth;
					}
				else
					{
					/* Shared allocation scheme	*/
					pdesc_ptr->avail_shared_bandwidth += allocated_bandwidth;
					}
				
				break;
				}
			case (AMSC_QOS_CLASS_UBR):
				{
				/* There will be no reassignment since	*/
				/* bandwidth was not allocated in the	*/
				/* first place							*/
				if (vpi_value != AMSC_ATM_SIGVP_VPI)
					{
					pdesc_ptr->qos_class_used_bandwidth [AMSC_QOS_CLASS_UBR] -= vp_ptr->avail_bandwidth;
					ams_atm_link_utilized_per_qos_class_level (atm_state_ptr, port_value, vp_ptr->avail_bandwidth, AMSC_QOS_CLASS_UBR);
					}
					break;
				}
			default:
				{
				/* Terminate the simulation with an error */
				ams_atm_error ("Invalid QoS class entry within this VP QoS levels", OPC_NIL, OPC_NIL);
				break;
				}
			}
		}

	/* Add the bandwidth allocated for this VP back to the	*/
	/* available bandwidth on VP1.							*/
	vp_ptr_1->avail_bandwidth += allocated_bandwidth;

	/* Set the status of the VP to free	*/
	vp_ptr->status = AMSC_VP_FREE;

	/* Decrement the count of the number of VP's on that 	*/
	/* port and the available VP count.						*/
	pdesc_ptr->vp_data.avail_vp_count++;

	FOUT;
	}


ATMC_EXPORT int
ams_atm_vp_vc_call_ref (AtmT_ATM_State* atm_state_ptr, int port_value, int vpi_value, int vci_value)	
	{
	AtmT_Port_Desc*	pdesc_ptr;
	AtmT_VP_Desc*	vp_ptr;
	AtmT_VC_Desc*	vc_ptr;

	/** This procedure returns the call reference associated with the	**/
	/** specified VP/VC.  If there is none, then AMSC_ATM_CALL_REF_NONE	**/
	/** is returned.													**/
	FIN (ams_atm_vp_vc_call_ref (atm_state_ptr, port_value, vpi_value, vci_value));

	/* If either the port, VPI or VCI is UNSET, then just return. */
	if ((vpi_value == AMSC_ATM_VPI_UNSET)  ||
		(port_value == AMSC_ATM_VCI_UNSET) ||
		(vci_value == AMSC_ATM_VCI_UNSET))
		{
		FRET (AMSC_ATM_CALL_REF_NONE);
		}

	/* Obtain the relevant data structure pointers. */
	pdesc_ptr = &atm_state_ptr->port_data.port_array [port_value];
	vp_ptr = &pdesc_ptr->vp_data.vp_array [vpi_value];
	vc_ptr = vp_ptr->vc_array [vci_value];

	/* Check the call desc pointer and return the call ref. */
	if (vc_ptr->call_desc_ptr == OPC_NIL)
		{
		FRET (AMSC_ATM_CALL_REF_NONE);
		}
	else 
		{
		FRET (vc_ptr->call_desc_ptr->call_ref);
		}
	}


ATMC_EXPORT void
ams_atm_vp_vc_call_ref_free (AtmT_ATM_State* atm_state_ptr, int port_value, int vpi_value, int vci_value, int call_ref)	
	{
	int				tmp_call_ref;

	/** This procedure frees the specified VC, if the call ref matches 	**/
	/** the one in the VC.												**/
	FIN (ams_atm_vp_vc_call_ref_free (<args>));

	/* Obtain the call ref in the VC. */
	tmp_call_ref = ams_atm_vp_vc_call_ref (atm_state_ptr, port_value, vpi_value, vci_value);

	/* If either of the call references is NONE, then return. */
	if ((call_ref == AMSC_ATM_CALL_REF_NONE) ||
		(tmp_call_ref == AMSC_ATM_CALL_REF_NONE))
		FOUT;

	/* If the call references match, then free the VC. */
	if (call_ref == tmp_call_ref)
		ams_atm_vp_vc_free (atm_state_ptr, port_value, vpi_value, vci_value);

	FOUT;
	}

ATMC_EXPORT void
ams_atm_message_trace (AtmT_Trace_Info* ti_ptr, int call_ref, const char* message_string)
	{
	char				disp_string [256];

	/** This procedure prepares and display debugger information	**/
	/** for message.												**/
	FIN (ams_atm_message_trace (ti_ptr, call_ref, message_string));

	/* Prepare display string. */
	sprintf (disp_string, "%s message to network for call with reference # = %d.", 
		message_string, call_ref);

	/* Print debugger trace statement. */
	op_prg_odb_print_major (ti_ptr->pid_str, "Sending CELL to ATM Layer module.", 
			disp_string, OPC_NIL);

	FOUT;
	}


ATMC_EXPORT void
ams_atm_setup_message_send (AtmT_Trace_Info* ti_ptr, AtmT_Connection_Handle conn_handle, 
				int call_ref, int retry_count, int PRG_ARG_UNUSED (port_value), int vpi_value, int vci_value, 
				Boolean use_vp_vc_values, AmsT_Traf_Contract* traf_con_ptr, int dest_addr, int nsap, 
				int remote_minor_port, int calling_party_address, int local_minor_port,
				int qos_class, int aal_type, AtmT_AAL_Params* aal_params_struct_ptr, 
				AmsT_QoS_Parms* qos_parms_ptr, Objid src_node_objid, int conn_type, PnniT_DTL* dtl_stack_ptr,
				List* route_list_ptr, List* record_route_lptr, AtmT_Node_Id* calling_node_id, AtmT_Node_Id* called_node_id,
				char* egress_port_name, int egress_vpi, int egress_vci)
	{
	Packet*						atm_signal_pkptr;
	AmsT_Traf_Contract*			tmp_traf_con_ptr;
	AmsT_QoS_Parms*				tmp_qos_parms_ptr;
	AtmT_AAL_Params*			tmp_aal_params_struct_ptr;
	PnniT_DTL*					tmp_dtl_struct;
	PnniT_DTL*					tmp_dtl_entry;
	AtmT_Record_Route*			route_info_ptr = OPC_NIL;
	int							dtl_num_ie = 0, dtl_stack_len = 0, total_dtl_size_in_bits = 0;
	AtmT_Node_Id*				calling_party_node_id = OPC_NIL;
	AtmT_Node_Id*				called_party_node_id = OPC_NIL;
	static int					fd_dtl_index = OPC_FIELD_INDEX_INVALID;
	char*						copy_egress_port_name = OPC_NIL;
	char*						temp_str = OPC_NIL;
	
	/** This procedure creates and sends a setup message.			**/
	/** Associated trace messages									**/ 
	FIN (ams_atm_setup_message_send (<args>));
	
	/* Print label trace information, if requested. */
	if (ti_ptr->label_trace)
		{
		ams_atm_message_trace (ti_ptr, call_ref, "SETUP");
		}

	/* Make a copy of the traffic contract data structure	*/
	/* that will be installed in the 'setup' message.		*/
	tmp_traf_con_ptr = ams_traffic_contract_copy (traf_con_ptr);

	/* Create the signalling information packet and fill	*/
	/* in the fields.										*/
	atm_signal_pkptr = op_pk_create_fmt (AMSC_ATM_PKF_SETUP);
	
	if (calling_node_id  != OPC_NIL)
		{
		/* Make a copy of the calling and called party node ID's	*/
		calling_party_node_id = (AtmT_Node_Id*) op_prg_mem_alloc (sizeof (AtmT_Node_Id));
		op_prg_mem_copy (calling_node_id, calling_party_node_id, sizeof (AtmT_Node_Id));
		op_pk_nfd_set (atm_signal_pkptr, "calling party node ID", calling_party_node_id,
			op_prg_mem_copy_create, op_prg_mem_free, sizeof (AtmT_Node_Id));
		}
	
	if (called_node_id != OPC_NIL)
		{
		called_party_node_id = (AtmT_Node_Id*) op_prg_mem_alloc (sizeof (AtmT_Node_Id));
		op_prg_mem_copy (called_node_id, called_party_node_id, sizeof (AtmT_Node_Id));
		op_pk_nfd_set (atm_signal_pkptr, "called party node ID", called_party_node_id,
			op_prg_mem_copy_create, op_prg_mem_free, sizeof (AtmT_Node_Id));
		}
	
	if (atm_signal_pkptr == OPC_NIL ||
		op_pk_nfd_set (atm_signal_pkptr, "call reference", call_ref) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (atm_signal_pkptr, "call retry count", retry_count) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (atm_signal_pkptr, "AAL type", aal_type) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (atm_signal_pkptr, "conn_type", conn_type) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (atm_signal_pkptr, "user cell rate", tmp_traf_con_ptr, 
			ams_traffic_contract_copy, ams_traffic_contract_destroy, sizeof (AmsT_Traf_Contract))
			== OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (atm_signal_pkptr, "called party address", dest_addr) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (atm_signal_pkptr, "calling party address", calling_party_address) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (atm_signal_pkptr, "calling party minor port", local_minor_port) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (atm_signal_pkptr, "called party SAP", nsap) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (atm_signal_pkptr, "called party minor port", remote_minor_port) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (atm_signal_pkptr, "source node objid", src_node_objid) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (atm_signal_pkptr, "QoS class", qos_class) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (atm_signal_pkptr, "message type", AMSC_ATM_TYPE_SETUP) == OPC_COMPCODE_FAILURE)
		{
		ams_atm_error ("Unable to create or initialize signal packet for call setup.",
			OPC_NIL, OPC_NIL);		   
		}

	/* Set the values of VPI and VCI */
	if (use_vp_vc_values == OPC_FALSE)
		{
		if (op_pk_nfd_set (atm_signal_pkptr, "connection ID VPI", AMSC_ATM_VPI_UNSET)
				== OPC_COMPCODE_FAILURE ||
			op_pk_nfd_set (atm_signal_pkptr, "connection ID VCI", AMSC_ATM_VCI_UNSET)
				== OPC_COMPCODE_FAILURE)
			{
			ams_atm_error ("Unable to set VPI or VCI in signal packet for call setup.",
				 OPC_NIL, OPC_NIL);
			}
		}
	else
		{
		if (op_pk_nfd_set (atm_signal_pkptr, "connection ID VPI", vpi_value) == OPC_COMPCODE_FAILURE ||
			op_pk_nfd_set (atm_signal_pkptr, "connection ID VCI", vci_value) == OPC_COMPCODE_FAILURE)
			{
			ams_atm_error ("Unable to set VPI or VCI in signal packet for call setup.",
				OPC_NIL, OPC_NIL);
			}
		}
	
	/* Set the egress parameters	*/
	copy_egress_port_name = (char*) op_prg_mem_copy_create (egress_port_name, sizeof(char)*(strlen(egress_port_name)+1));
	if (op_pk_nfd_set (atm_signal_pkptr, "called party soft PVPC", egress_vpi) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (atm_signal_pkptr, "called party soft PVCC", egress_vci) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (atm_signal_pkptr, "called party egress port", copy_egress_port_name,
						op_prg_mem_copy_create, op_prg_mem_free, ((strlen(egress_port_name)+1)*sizeof (char))) == OPC_COMPCODE_FAILURE)
		{
		ams_atm_error ("Unable to set egress parameters in signal packet for call setup.",
				OPC_NIL, OPC_NIL);
		}

	/* Allocate and copy a temporary QOS data structure for QOS paramters 	*/
	/* This temporary structure would be actually passed in the packet so	*/
	/* that in case of packet discards by the simulation kernel the original*/
	/* packet still remains intact.											*/
	tmp_qos_parms_ptr = ams_qos_parms_copy (qos_parms_ptr);

	if (op_pk_nfd_set (atm_signal_pkptr, "QoS parameters", tmp_qos_parms_ptr,
		op_prg_mem_copy_create, op_prg_mem_free, sizeof (AmsT_QoS_Parms)) == OPC_COMPCODE_FAILURE)
		ams_atm_error ("Unable to set QoS parameters in signal packet for call setup.",
			OPC_NIL, OPC_NIL);

	
	/* Note: the size of the signal packet should be expanded by	*/
	/*       the number of parameter info octets associated with	*/
	/*       each AAL type.											*/
	if (aal_params_struct_ptr != OPC_NIL)
		{
		tmp_aal_params_struct_ptr = ams_aal_parms_copy (aal_params_struct_ptr);
		if (op_pk_nfd_set (atm_signal_pkptr, "AAL parameters", tmp_aal_params_struct_ptr,
			op_prg_mem_copy_create, op_prg_mem_free, sizeof (AtmT_AAL_Params)) == OPC_COMPCODE_FAILURE)
			{
			ams_atm_error ("Unable to set AAL parameters field in signal packet for call setup.",
				OPC_NIL, OPC_NIL);
			}
		}

	/* Note: the size of the signal packet should be expanded by	*/
	/*       the number of parameter info octets associated with	*/
	/*       the DTL Stack											*/
	if (dtl_stack_ptr != OPC_NIL) /* if DTL exists, if not it is a UNI i/f and no DTL sent */
		{
			
		tmp_dtl_struct = (PnniT_DTL*) op_prg_mem_copy_create (dtl_stack_ptr, sizeof(PnniT_DTL));
		
		if (fd_dtl_index == OPC_FIELD_INDEX_INVALID)
			{
			fd_dtl_index = op_pk_nfd_name_to_index (atm_signal_pkptr, "DTL Structure");
			
			if (fd_dtl_index == OPC_FIELD_INDEX_INVALID)
				{
				ams_atm_error ("Unable to set DTL information in SETUP packet.", OPC_NIL, OPC_NIL);
				}
			
		  	}
		

		/* Determine the size of the DTL stack, (i.e). the number of rows and their respective lengths */
		dtl_stack_len =  tmp_dtl_struct->list_size - tmp_dtl_struct->dtl_transit_pointer ; 
		
		while (dtl_stack_len > 0)
			{
			tmp_dtl_entry = (PnniT_DTL *) 
				op_prg_list_access(tmp_dtl_struct->dtl_ie_lptr, --dtl_stack_len);
			
			dtl_num_ie += tmp_dtl_entry->list_size;
			}
		
		
		total_dtl_size_in_bits =  ((dtl_num_ie * 27)                       /* 27 bytes per IE */
						   + (tmp_dtl_struct->list_size * 6) ) * 8;        /* 6  bytes per DTL overhead */
						   		 
		
		/* Set the field size to the maximum */
		op_pk_fd_set (atm_signal_pkptr, fd_dtl_index , OPC_FIELD_TYPE_STRUCT,  tmp_dtl_struct, total_dtl_size_in_bits,
					  op_prg_mem_copy_create, op_prg_mem_free, sizeof (PnniT_DTL)); 
		
		}

	/* Set the information containing list of nodes being traversed by this SETUP packet */
	if ((route_list_ptr != OPC_NIL) || (record_route_lptr != OPC_NIL))
		{
		route_info_ptr = ams_atm_route_info_fdstruct_create ();
		
		if (route_list_ptr != OPC_NIL)
			{
			route_info_ptr->text_route_list_ptr = ams_atm_route_info_list_copy (route_list_ptr);
			
			while (op_prg_list_size (route_list_ptr) > 0)
				{
				temp_str = (char *) op_prg_list_remove (route_list_ptr, OPC_LISTPOS_HEAD);
				op_prg_mem_free (temp_str);
				}
			
			op_prg_list_free (route_list_ptr);
			op_prg_mem_free  (route_list_ptr);
			}
		
		if (record_route_lptr != OPC_NIL)
			{
			route_info_ptr->record_route_list_ptr = ams_atm_route_info_list_copy (record_route_lptr);
			
			while (op_prg_list_size (record_route_lptr) > 0)
				{
				temp_str = (char *) op_prg_list_remove (record_route_lptr, OPC_LISTPOS_HEAD);
				op_prg_mem_free (temp_str);
				}
			
			op_prg_list_free (record_route_lptr);
			op_prg_mem_free  (record_route_lptr);
			}
			
		if (op_pk_nfd_set (atm_signal_pkptr, "route_info", route_info_ptr,
			ams_atm_route_info_fdstruct_copy, ams_atm_route_info_fdstruct_destroy, 0 /* dont care */) == OPC_COMPCODE_FAILURE)
			{
			ams_atm_error ("Unable to set the route information in the SETUP packet", OPC_NIL, OPC_NIL);
			}
		}
	
	/* Forward the setup message using the ATM API. 		*/
	ams_atm_conn_data_send (conn_handle, atm_signal_pkptr);

	FOUT;
    }


ATMC_EXPORT void
ams_atm_proceeding_message_send (AtmT_Trace_Info* ti_ptr, AtmT_Connection_Handle conn_handle, 
	int call_ref, int retry_count, int PRG_ARG_UNUSED (port_value), int vpi_value, int vci_value,
	Boolean use_vp_vc_values, AtmT_Conn_Type conn_type)
	{
	Packet*						atm_signal_pkptr;

	/** This procedure creates and sends a call proceeding message.	**/
	/** Associated trace messages is also provided.					**/ 
	FIN (ams_atm_proceeding_message_send (<args>));

	/* Print label trace information, if requested. */
	if (ti_ptr->label_trace)
		{
		ams_atm_message_trace (ti_ptr, call_ref, "CALL PROCEEDING");
		}

	/* Create and fill in fields of signal packet. */
	atm_signal_pkptr = op_pk_create_fmt (AMSC_ATM_PKF_CALL_PROC);
	if (atm_signal_pkptr == OPC_NIL ||
		op_pk_nfd_set (atm_signal_pkptr, "call reference"	, call_ref) 	== OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (atm_signal_pkptr, "conn_type", conn_type) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (atm_signal_pkptr, "call retry count"	, retry_count)	== OPC_COMPCODE_FAILURE)
		{
		ams_atm_error ("Unable to create or initialize signal packet for call proceeding.",
			OPC_NIL, OPC_NIL);
		}
	if (use_vp_vc_values == OPC_TRUE)
		{
		if (op_pk_nfd_set (atm_signal_pkptr, "connection ID VPI", vpi_value) == OPC_COMPCODE_FAILURE ||
			op_pk_nfd_set (atm_signal_pkptr, "connection ID VCI", vci_value) == OPC_COMPCODE_FAILURE)
			{
			ams_atm_error (
				"Unable to set connection ID VPI or VCI in signal packet for call proceeding.",
				OPC_NIL, OPC_NIL);
			}
		}
	else
		{
		if (op_pk_nfd_set (atm_signal_pkptr, "connection ID VPI", AMSC_ATM_VPI_UNSET)
				== OPC_COMPCODE_FAILURE ||
			op_pk_nfd_set (atm_signal_pkptr, "connection ID VCI", AMSC_ATM_VCI_UNSET)
				== OPC_COMPCODE_FAILURE)
			{
			ams_atm_error (
				"Unable to set connection ID VPI or VCI in signal packet for call proceeding.",
				OPC_NIL, OPC_NIL);
			}		   
		}

	/* Forward the setup message using the ATM API. 		*/
	ams_atm_conn_data_send (conn_handle, atm_signal_pkptr);

	FOUT;
    }


ATMC_EXPORT void
ams_atm_connect_message_send (AtmT_Trace_Info* ti_ptr, AtmT_Connection_Handle conn_handle, 
	int call_ref, int retry_count, int PRG_ARG_UNUSED (port_value), int vpi_value, int vci_value, 
	Boolean use_vp_vc_values, AmsT_Traf_Contract* traf_contract_ptr, Objid dest_node_objid,
	AtmT_Conn_Type conn_type)
	{
	Packet*						atm_signal_pkptr;
	AmsT_Traf_Contract*			tmp_traf_contract_ptr;

	/** This procedure creates and sends a connect message.			**/
	/** Associated trace messages is also provided.					**/ 
	FIN (ams_atm_connect_message_send (<args>));

	/* Print label trace information, if requested. */
	if (ti_ptr->label_trace)
		{
		ams_atm_message_trace (ti_ptr, call_ref, "CONNECT");
		}

	/* Create the 'connect' message. */
	atm_signal_pkptr = op_pk_create_fmt (AMSC_ATM_PKF_CONNECT);
	if (atm_signal_pkptr == OPC_NIL ||
		op_pk_nfd_set (atm_signal_pkptr, "call reference", call_ref) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (atm_signal_pkptr, "conn_type", conn_type) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (atm_signal_pkptr, "conn_type", conn_type) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (atm_signal_pkptr, "call retry count", retry_count) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (atm_signal_pkptr, "dest node objid", dest_node_objid) == OPC_COMPCODE_FAILURE)
		{
		ams_atm_error ("Unable to create or initialize signal packet for connect message.",
			OPC_NIL, OPC_NIL);
		}
	
	/* Setting the values of VPI and VCI */
	if (use_vp_vc_values == OPC_TRUE)
		{
		if (op_pk_nfd_set (atm_signal_pkptr, "connection ID VPI", vpi_value) == OPC_COMPCODE_FAILURE ||
			op_pk_nfd_set (atm_signal_pkptr, "connection ID VCI", vci_value) == OPC_COMPCODE_FAILURE)
			{
			ams_atm_error ("Unable to set connection ID VPI or VCI in signal packet for connect.",
				OPC_NIL, OPC_NIL);
			}
		}
	else
		{
		if (op_pk_nfd_set (atm_signal_pkptr, "connection ID VPI", AMSC_ATM_VPI_UNSET)
				== OPC_COMPCODE_FAILURE ||
			op_pk_nfd_set (atm_signal_pkptr, "connection ID VCI", AMSC_ATM_VCI_UNSET)
				== OPC_COMPCODE_FAILURE)
			{
			ams_atm_error ("Unable to set connection ID VPI or VCI in signal packet for connect.",
				OPC_NIL, OPC_NIL);
			}		   
		}

	/* Make a copy of the traffic contract */
	tmp_traf_contract_ptr = ams_traffic_contract_copy (traf_contract_ptr);

	/* Set the traffic contract within the connect message	*/
	if (op_pk_nfd_set (atm_signal_pkptr, "traffic contract", tmp_traf_contract_ptr, 
		ams_traffic_contract_copy, ams_traffic_contract_destroy, sizeof (AmsT_Traf_Contract)) == OPC_COMPCODE_FAILURE)
		{
		ams_atm_error ("Unable to create or initialize ATM signal for connect to carry the traffic contract",
			OPC_NIL, OPC_NIL);		   
		}

	/* Forward the setup message using the ATM API. 		*/
	ams_atm_conn_data_send (conn_handle, atm_signal_pkptr);

	FOUT;
	}

ATMC_EXPORT void
ams_atm_connect_ack_message_send (AtmT_Trace_Info* ti_ptr, AtmT_Connection_Handle conn_handle, 
	int call_ref, int retry_count, int PRG_ARG_UNUSED (port_value))
    {
	Packet*						atm_signal_pkptr;

	/** This procedure creates and sends a connect ack message.		**/
	/** Associated trace messages is also provided.					**/ 
	FIN (ams_atm_connect_ack_message_send (<args>));

	/* Print label trace information, if requested. */
	if (ti_ptr->label_trace)
		{
		ams_atm_message_trace (ti_ptr, call_ref, "CONNECT ACK");
		}

	atm_signal_pkptr = op_pk_create_fmt (AMSC_ATM_PKF_CONNECT_ACK);
	if (atm_signal_pkptr == OPC_NIL ||
		op_pk_nfd_set (atm_signal_pkptr, "call retry count", retry_count) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (atm_signal_pkptr, "call reference", call_ref) == OPC_COMPCODE_FAILURE)
		{
		ams_atm_error ("Unable to create signal packet for connect ack.", OPC_NIL, OPC_NIL);
		}

	/* Forward the setup message using the ATM API. 		*/
	ams_atm_conn_data_send (conn_handle, atm_signal_pkptr);

	FOUT;
	}


ATMC_EXPORT void
ams_atm_release_message_send (AtmT_Trace_Info* ti_ptr, AtmT_Connection_Handle conn_handle,
    int call_ref, int retry_count, int PRG_ARG_UNUSED (port_value), int cause)
	{
	Packet*						atm_signal_pkptr;
	char						cause_string [64];
	char						disp_string [128];

	/** This procedure creates and sends a release message.			**/
	/** Associated trace messages is also provided.					**/ 
	FIN (ams_atm_release_message_send (<args>));

	/* Print label trace information, if requested. */
	if (ti_ptr->label_trace)
		{
		/* Display generic message trace. */
		ams_atm_message_trace (ti_ptr, call_ref, "RELEASE");

		/* Generate cause string. */
		ams_atm_release_cause_to_string (cause, cause_string);
		sprintf (disp_string, "Cause sent in message: %s", cause_string);
		op_prg_odb_print_minor (disp_string, OPC_NIL);
		}

	/* Create the signalling information packet and fill	*/
	/* in the fields.										*/
	atm_signal_pkptr = op_pk_create_fmt (AMSC_ATM_PKF_RELEASE);
	if (atm_signal_pkptr == OPC_NIL ||
		op_pk_nfd_set (atm_signal_pkptr, "call reference", call_ref) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (atm_signal_pkptr, "call retry count", retry_count) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (atm_signal_pkptr, "cause", cause) == OPC_COMPCODE_FAILURE)
		{
		ams_atm_error ("Unable to create or initialize signal packet for release.", OPC_NIL, OPC_NIL);
		}

	/* Forward the setup message using the ATM API. 		*/
	ams_atm_conn_data_send (conn_handle, atm_signal_pkptr);

	FOUT;
	}


ATMC_EXPORT void
ams_atm_release_complete_message_send (AtmT_Trace_Info* ti_ptr, AtmT_Connection_Handle conn_handle, 
    int call_ref, int retry_count, int PRG_ARG_UNUSED (port_value), int cause, PnniT_Crankback_IE* crankback_ie)
	{
	Packet*						atm_signal_pkptr;
	char						cause_string [64];
	char						disp_string [128];

	/** This procedure creates and sends a release complete message.	**/
	/** Associated trace messages is also provided.						**/ 
	FIN (ams_atm_release_complete_message_send (<args>));

	/* Print label trace information, if requested. */
	if (ti_ptr->label_trace)
		{
		/* Display generic message trace. */
		ams_atm_message_trace (ti_ptr, call_ref, "RELEASE COMPLETE");

		/* Generate cause string. */
		ams_atm_release_cause_to_string (cause, cause_string);
		sprintf (disp_string, "Cause sent in message: %s", cause_string);
		op_prg_odb_print_minor (disp_string, OPC_NIL);
		}

	/* Create the signalling information packet and fill	*/
	/* in the fields.										*/
	atm_signal_pkptr = op_pk_create_fmt (AMSC_ATM_PKF_RELEASE_CMPL);
	if (atm_signal_pkptr == OPC_NIL ||
		op_pk_nfd_set (atm_signal_pkptr, "call reference", call_ref) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (atm_signal_pkptr, "call retry count", retry_count) == OPC_COMPCODE_FAILURE ||
		op_pk_nfd_set (atm_signal_pkptr, "cause", cause) == OPC_COMPCODE_FAILURE)
		{
		ams_atm_error ("Unable to create or initialize signal packet for release complete.",
			OPC_NIL, OPC_NIL);
		}		   
	
	/* Check if a there is a crankback IE associated with the release	*/
	/* complete message before setting the field (nfd cannot be NIL)	*/
	if (crankback_ie != OPC_NIL)
		{
		if (op_pk_nfd_set (atm_signal_pkptr, "crankback IE", crankback_ie, op_prg_mem_copy_create,
				op_prg_mem_free, sizeof (PnniT_Crankback_IE)) == OPC_COMPCODE_FAILURE)
			{
			ams_atm_error ("Unable to create or initialize signal packet for release complete.",
			OPC_NIL, OPC_NIL);
			}
		}

	/* Forward the setup message using the ATM API. 		*/
	ams_atm_conn_data_send (conn_handle, atm_signal_pkptr);

	FOUT;
	}

ATMC_EXPORT void
ams_atm_traffic_parameters_obtain (AmsT_Traf_Parms* traf_parms_ptr, AmsT_Traf_Contract* traf_con_ptr)
	{
	FIN (ams_atm_traffic_parameters_obtain (<args>));
	
	/* Assign the traffic parameters					*/
	traf_parms_ptr->out_pcr = traf_con_ptr->calling_ctd.src_traf_desc.pcr;
	traf_parms_ptr->out_mcr = traf_con_ptr->calling_ctd.src_traf_desc.mcr;
	traf_parms_ptr->out_scr = traf_con_ptr->calling_ctd.src_traf_desc.scr;
	traf_parms_ptr->out_mbs = traf_con_ptr->calling_ctd.src_traf_desc.mbs;
	traf_parms_ptr->in_pcr 	= traf_con_ptr->called_ctd.src_traf_desc.pcr;
	traf_parms_ptr->in_mcr 	= traf_con_ptr->called_ctd.src_traf_desc.mcr;
	traf_parms_ptr->in_scr 	= traf_con_ptr->called_ctd.src_traf_desc.scr;
	traf_parms_ptr->in_mbs 	= traf_con_ptr->called_ctd.src_traf_desc.mbs;
	
	/* CLP0 specification	*/
	traf_parms_ptr->out_pcr0 	= traf_con_ptr->calling_ctd.src_traf_desc.pcr0;
	traf_parms_ptr->out_scr0 	= traf_con_ptr->calling_ctd.src_traf_desc.scr0;
	traf_parms_ptr->out_mbs0 	= traf_con_ptr->calling_ctd.src_traf_desc.mbs0;
	traf_parms_ptr->in_pcr0 	= traf_con_ptr->called_ctd.src_traf_desc.pcr0;
	traf_parms_ptr->in_scr0 	= traf_con_ptr->called_ctd.src_traf_desc.scr0;
	traf_parms_ptr->in_mbs0 	= traf_con_ptr->called_ctd.src_traf_desc.mbs0;
		
	traf_parms_ptr->cdvt	= traf_con_ptr->calling_ctd.cdv_tolerance;
	
	FOUT;
	}

/***** Timer procedures. *****/
ATMC_EXPORT Evhandle
ams_atm_timer_schedule (AtmT_Trace_Info* ti_ptr, int timer_constant)
	{
	char				disp_string [128];
	const char*			timer_string;
	double				timeout_value;
	Evhandle			evhandle;

	/** This procedure schedules a timer specified by the	**/
	/** timer constant.  									**/
	FIN (ams_atm_timer_schedule (ti_ptr, timer_constant));

	/* Switch on the timer constant. */
	switch (timer_constant)
		{
		case AMSC_ATM_TIMER_T303:
			{
			/* Set values. */
			timeout_value = AMSC_ATM_TIMEOUT_T303;
			timer_string = "T303";
			break;
			}

		case AMSC_ATM_TIMER_T308:
			{
			/* Set values. */
			timeout_value = AMSC_ATM_TIMEOUT_T308;
			timer_string = "T308";
			break;
			}

		case AMSC_ATM_TIMER_T309:
			{
			/* Set values. */
			timeout_value = AMSC_ATM_TIMEOUT_T309;
			timer_string = "T309";
			break;
			}

		case AMSC_ATM_TIMER_T310:
			{
			/* Set values. */
			timeout_value = AMSC_ATM_TIMEOUT_T310;
			timer_string = "T310";
			break;
			}

		case AMSC_ATM_TIMER_T313:
			{
			/* Set values. */
			timeout_value = AMSC_ATM_TIMEOUT_T313;
			timer_string = "T313";
			break;
			}

		case AMSC_ATM_TIMER_T316:
			{
			/* Set values. */
			timeout_value = AMSC_ATM_TIMEOUT_T316;
			timer_string = "T316";
			break;
			}

		case AMSC_ATM_TIMER_T317:
			{
			/* Set values. */
			timeout_value = AMSC_ATM_TIMEOUT_T317;
			timer_string = "T317";
			break;
			}

		case AMSC_ATM_TIMER_T322:
			{
			/* Set values. */
			timeout_value = AMSC_ATM_TIMEOUT_T322;
			timer_string = "T322";
			break;
			}

		case AMSC_ATM_TIMER_T398:
			{
			/* Set values. */
			timeout_value = AMSC_ATM_TIMEOUT_T398;
			timer_string = "T398";
			break;
			}

		case AMSC_ATM_TIMER_T399:
			{
			/* Set values. */
			timeout_value = AMSC_ATM_TIMEOUT_T399;
			timer_string = "T399";
			break;
			}

		default:
			{
			/* Unexpected value. */
			sprintf (disp_string, "Unable to schedule timer; unexpected value (%d).", timer_constant);
			ams_atm_error (disp_string, OPC_NIL, OPC_NIL);
			break;
			}
		}

	/* Print trace information, if requested. */
	if (ti_ptr->label_trace)
		{
		/* Construct display string. */
		sprintf (disp_string, "Scheduling timer (%s).", timer_string);
		op_prg_odb_print_major (ti_ptr->pid_str, disp_string, OPC_NIL);
		}
	
	/* Schedule the timer. */
	evhandle = op_intrpt_schedule_self (op_sim_time () + timeout_value, timer_constant);
	if (op_ev_valid (evhandle) == OPC_FALSE)
		ams_atm_error ("Unable to schedule timer: could not schedule self interrupt.",
			OPC_NIL, OPC_NIL);		   

	FRET (evhandle);
	}


ATMC_EXPORT void
ams_atm_timer_cancel (AtmT_Trace_Info* ti_ptr, int timer_constant, Evhandle timer_evhandle)
	{
	char				disp_string [128];
	const char*			timer_string;

	/** This procedure cancels the timer specified by the	**/
	/** timer event handle.									**/
	FIN (ams_atm_timer_cancel (ti_ptr, timer_constant, timer_evhandle));

	/* Switch on the timer constant. */
	switch (timer_constant)
		{
		case AMSC_ATM_TIMER_T303:
			{
			/* Set values. */
			timer_string = "T303";
			break;
			}

		case AMSC_ATM_TIMER_T308:
			{
			/* Set values. */
			timer_string = "T308";
			break;
			}

		case AMSC_ATM_TIMER_T309:
			{
			/* Set values. */
			timer_string = "T309";
			break;
			}

		case AMSC_ATM_TIMER_T310:
			{
			/* Set values. */
			timer_string = "T310";
			break;
			}

		case AMSC_ATM_TIMER_T313:
			{
			/* Set values. */
			timer_string = "T313";
			break;
			}

		case AMSC_ATM_TIMER_T316:
			{
			/* Set values. */
			timer_string = "T316";
			break;
			}

		case AMSC_ATM_TIMER_T317:
			{
			/* Set values. */
			timer_string = "T317";
			break;
			}

		case AMSC_ATM_TIMER_T322:
			{
			/* Set values. */
			timer_string = "T322";
			break;
			}

		case AMSC_ATM_TIMER_T398:
			{
			/* Set values. */
			timer_string = "T398";
			break;
			}

		case AMSC_ATM_TIMER_T399:
			{
			/* Set values. */
			timer_string = "T399";
			break;
			}

		default:
			{
			/* Unexpected value. */
			sprintf (disp_string, "Unable to cancel timer; unexpected value (%d).", timer_constant);
			ams_atm_error (disp_string, OPC_NIL, OPC_NIL);
			break;
			}
		}

	/* Print trace information, if requested. */
	if (ti_ptr->label_trace)
		{
		/* Construct display string. */
		sprintf (disp_string, "Canceling timer (%s).", timer_string);
		op_prg_odb_print_major (ti_ptr->pid_str, disp_string, OPC_NIL);
		}
	
	/* Cancel the timer. */
	if (op_ev_cancel (timer_evhandle) == OPC_COMPCODE_FAILURE)
		{
		ams_atm_warn ("Unable to cancel timer: call to op_ev_cancel() failed.",
			OPC_NIL, OPC_NIL);
		}

	FOUT;
	}


/***** Protocol violation. *****/
void
ams_atm_protocol_violation (const char * string)
	{
	/** This procedure ends the simulation and provides an	**/
	/** error message that will include the specified 		**/
	/** string, if not OPC_NIL.								**/
	FIN (ams_atm_protocol_violation (string));

	/* Issue error message and terminate the simulation.	*/
	ams_atm_error ("There has been a violation of the ATM signaling protocol.", string, OPC_NIL);

	FOUT;
	}


/***** Call routing. *****/
ATMC_EXPORT Compcode
ams_atm_call_route (AtmT_Dr_Route_Info* route_info_ptr, int dest_atm_addr,
    int qos_class, int route_index, int* output_port_ptr)
	{
	/** This procedure accepts an address, traffic parameters, and 	**/
	/** fills in the output port arguments, if possible.  			**/
	/** If success, OPC_COMPCODE_SUCCESS is returned; otherwise, 	**/
	/** OPC_COMPCODE_FAILURE. 										**/
    FIN (ams_atm_call_route (<args>));

	/* Obtain the least cost route by querying 	*/
	/* routing process. 						*/
	if (route_info_ptr->rte_lookup_proc (route_info_ptr->rte_table_handle, dest_atm_addr, qos_class,
										 route_index, output_port_ptr) == OPC_COMPCODE_FAILURE)
		{
		/* Couldn't locate a route for the destination. */
		FRET (OPC_COMPCODE_FAILURE);
		}

	/* If the router process was able to provide an output port, 	*/
	/* forward the packet to the port. 								*/
	if (*output_port_ptr < 0)
		{
		/* Return failure code. */
		FRET (OPC_COMPCODE_FAILURE);
		}
	else
		{
		FRET (OPC_COMPCODE_SUCCESS);
		}
	}


ATMC_EXPORT Compcode
ams_atm_call_route_on_port (AtmT_Dr_Route_Info* route_info_ptr, int dest_atm_addr,
    int qos_class, int output_port)
	{
	static int*	output_port_ptr = OPC_NIL;
	
	/** This procedure accepts an address, traffic parameters, and 	**/
	/** fills in the output port arguments, if possible.  			**/
	/** If success, OPC_COMPCODE_SUCCESS is returned; otherwise, 	**/
	/** OPC_COMPCODE_FAILURE. 										**/
    FIN (ams_atm_call_route (<args>));

	if (output_port_ptr == OPC_NIL)
		{
		/* Allocate memory for the output port ptr					*/
		output_port_ptr = (int*) op_prg_mem_alloc (sizeof (int));
		}
	
	/* Set the required port value in the output port ptr			*/
	*output_port_ptr = output_port;
	
	/* Obtain the least cost route by querying 	*/
	/* routing process. 						*/
	if (route_info_ptr->rte_lookup_proc (route_info_ptr->rte_table_handle, dest_atm_addr, qos_class,
										 AMSC_ATM_DR_RTE_INDEX_UNSPEC, output_port_ptr) == OPC_COMPCODE_FAILURE)
		{
		/* Couldn't locate a route for the destination. */
		FRET (OPC_COMPCODE_FAILURE);
		}

	/* If the router process was able to provide an output port, 	*/
	/* forward the packet to the port. 								*/
	if (*output_port_ptr < 0)
		{
		/* Return failure code. */
		FRET (OPC_COMPCODE_FAILURE);
		}
	else
		{
		FRET (OPC_COMPCODE_SUCCESS);
		}
	}


/**************************************************************/
/***														***/
/***			PREFERRED DTL PROCESSING CODE 				***/
/***														***/
/**************************************************************/

ATMC_EXPORT Boolean
ams_atm_pref_route_process (List* pref_route_list_ptr, AtmT_Call_Desc* call_dsptr, 
		AtmT_ATM_State* atm_state_ptr, Objid node_id, int* next_node_addr_ptr, int* outgoing_atm_port_ptr)
	{
	int					num_pref_nodes = 0;
	AmsT_Pref_Node*		first_node_in_pref_rte;
	char*				first_node_name;
	AmsT_Pref_Node*		next_node_in_pref_rte = OPC_NIL;
	char*				next_node_name;
	Objid				next_node_objid;
	char				disp_string [128];
	int					atm_address;
	
	/** If a preferred route is specified, obtain the next preferred 	**/
	/** node and preferred outgoing port.  If we are at a preferred		**/
	/** node, remove it from the list.									**/
	FIN (ams_atm_pref_route_process (<args>));
	
	/* Initialization */
	*next_node_addr_ptr = OPC_INT_UNDEF;
	*outgoing_atm_port_ptr = AMSC_ATM_DR_PORT_UNKNOWN;
	
	if (pref_route_list_ptr == OPC_NIL)
		{
		/* Preferred route is not specified */
		*next_node_addr_ptr = call_dsptr->dest_atm_addr;	   
   	
		FRET (OPC_FALSE);
		}

	num_pref_nodes = op_prg_list_size (pref_route_list_ptr);
		
	/* Check if this is the top node in the preferred route list */
	if (num_pref_nodes > 0)
		{
		first_node_in_pref_rte = (AmsT_Pref_Node*) op_prg_list_access (pref_route_list_ptr, 
				OPC_LISTPOS_HEAD);
		first_node_name = first_node_in_pref_rte->pref_node_name;
		
		if (node_id == ams_atm_obtain_node_objid_from_node_name (first_node_name))
			{
			/* This is the top node in the preferred route list. Remove	*/
			/* it from the list, and de-allocate this memory.			*/	
			if (op_prg_odb_ltrace_active ("dtl"))
				{
				sprintf (disp_string, "Reached preferred node %s.", first_node_name);
				op_prg_odb_print_major (disp_string, OPC_NIL);
				}
			
			/* If an outgoing port is specified, translate to an internal atm port id */
			if (!((strcmp (first_node_in_pref_rte->pref_port_name, "auto") == 0) ||
					(strcmp (first_node_in_pref_rte->pref_port_name, "Auto Assigned") == 0)))
				{
				/* Find the internal atm port number that corresponds to user specified port */
				*outgoing_atm_port_ptr = ams_atm_obtain_int_port_from_port_name (atm_state_ptr, 
														first_node_in_pref_rte->pref_port_name);
				}
			first_node_in_pref_rte = (AmsT_Pref_Node*) op_prg_list_remove (pref_route_list_ptr, 
				OPC_LISTPOS_HEAD);
			num_pref_nodes--;
			op_prg_mem_free (first_node_in_pref_rte);
			first_node_in_pref_rte = OPC_NIL;	
			}				
	
		if (num_pref_nodes > 0)
			{
			next_node_in_pref_rte = (AmsT_Pref_Node*) op_prg_list_access (pref_route_list_ptr, 
				OPC_LISTPOS_HEAD);
			next_node_name = next_node_in_pref_rte->pref_node_name;
			next_node_objid = ams_atm_obtain_node_objid_from_node_name (next_node_name);
			ams_atm_obtain_atm_address (next_node_objid, &atm_address);
			*next_node_addr_ptr = atm_address;
			}
		else 
			{
			/* There are no more nodes in the preferred list */
			*next_node_addr_ptr = call_dsptr->dest_atm_addr;
			}
		
		FRET (OPC_TRUE);
		}
	
	/* Set the final destination as the next node.*/
	*next_node_addr_ptr = call_dsptr->dest_atm_addr;
	
	FRET (OPC_FALSE);
	}


ATMC_EXPORT int
ams_atm_obtain_next_pref_node (List* pref_route_list_ptr, AtmT_Call_Desc* call_dsptr)
	{
	AmsT_Pref_Node*		next_node_in_pref_rte = OPC_NIL;
	char*				next_node_name;
	Objid				next_node_objid;
	int					next_node_atm_addr = OPC_INT_UNDEF;
	
	/** Get the next node to route to, which is either		**/
	/** the next preferred node or the final destination	**/
	FIN (ams_atm_obtain_next_pref_node (<args>));
		
	if (op_prg_list_size (pref_route_list_ptr) > 0)
		{
		next_node_in_pref_rte = (AmsT_Pref_Node*) op_prg_list_access (pref_route_list_ptr, 
				OPC_LISTPOS_HEAD);
		next_node_name = next_node_in_pref_rte->pref_node_name;
		next_node_objid = ams_atm_obtain_node_objid_from_node_name (next_node_name);
		ams_atm_obtain_atm_address (next_node_objid, &next_node_atm_addr);			  
		}
	else 
		{
		/* There are no more nodes in the preferred list */
		next_node_atm_addr = call_dsptr->dest_atm_addr;
		}
	
	FRET (next_node_atm_addr);
	}


ATMC_EXPORT Boolean
ams_atm_is_direct_neighbor (AtmT_ATM_State* asptr, int nbr_atm_addr, int port_id)
	{
	int		num_links, ith_link;
	AtmT_Port_Desc*		port_desc_ptr = OPC_NIL;	
	
	/** This function determines if the node with the atm address **/
	/** is a directly connected or not. */
	FIN (ams_atm_is_direct_neighbor (asptr, nbr_atm_addr, port_id));
	
	if (AMSC_ATM_DR_PORT_UNKNOWN != port_id)
		{
		/* Case where the port to the neighbor is known. */
		port_desc_ptr = &asptr->port_data.port_array [port_id];
		if (*(port_desc_ptr->nbr_atm_address_ptr) == nbr_atm_addr)
			{
			FRET (OPC_TRUE);
			}
		else
			{
			FRET (OPC_FALSE);
			}
		}

	/* Number of neighbors. */
	num_links = asptr->port_data.port_count;
	for (ith_link = 0; ith_link < num_links; ith_link ++)
		{		
		port_desc_ptr = &asptr->port_data.port_array [ith_link];

		if (*(port_desc_ptr->nbr_atm_address_ptr) == nbr_atm_addr)
			FRET (OPC_TRUE);
		}
	
	FRET (OPC_FALSE);
	}
	
/***** Release cause string conversion. *****/

ATMC_EXPORT void
ams_atm_release_cause_to_string (int cause_value, char* disp_string)
	{
	/** This procedure converts a release cause value to a string value. **/
	FIN (ams_atm_release_cause_to_string (cause_value, disp_string));

	/* Switch off of the cause value. */
	switch (cause_value)
		{
		case AMSC_ATM_REL_CAUSE_NONE:
			{
			/* Set the string value. */
			strcpy (disp_string, "None");
			break;
			}

		case AMSC_ATM_REL_CAUSE_NO_ROUTE:
			{
			/* Set the string value. */
			strcpy (disp_string, "No route to destination");
			break;
			}

		case AMSC_ATM_REL_CAUSE_VPI_VCI_UNACC:
			{
			/* Set the string value. */
			strcpy (disp_string, "VPI/VCI unacceptable");
			break;
			}

		case AMSC_ATM_REL_CAUSE_CALL_REJECTED:
			{
			/* Set the string value. */
			strcpy (disp_string, "Call rejected by user");
			break;
			}

		case AMSC_ATM_REL_CAUSE_NORMAL:
			{
			/* Set the string value. */
			strcpy (disp_string, "Normal");
			break;
			}

		case AMSC_ATM_REL_CAUSE_VPI_VCI_NOT_AVAIL:
			{
			/* Set the string value. */
			strcpy (disp_string, "Requested VPI/VCI not available");
			break;
			}

		case AMSC_ATM_REL_CAUSE_USER_CELL_RATE:
			{
			/* Set the string value. */
			strcpy (disp_string, "User cell rate unavailable");
			break;
			}

		case AMSC_ATM_REL_CAUSE_BCAP_NOT_AVAIL:
			{
			/* Set the string value. */
			strcpy (disp_string, "Bearer capability not presently available");
			break;
			}

		case AMSC_ATM_REL_CAUSE_TIMER_EXP:
			{
			/* Set the string value. */
			strcpy (disp_string, "Recovery on timer expiry");
			break;
			}
			
		case AMSC_ATM_REL_CAUSE_FAILURE:
			{
			/* Set the string value. */
			sprintf (disp_string, "A Failure has occurred");
			break;
			}
	
		case AMSC_ATM_REL_CAUSE_FAILURE_RETRY:
			{
			/* Set the string value. */
			sprintf (disp_string, "Retry after failure.");
			break;
			}	

		default:
			{
			/* Set the string value. */
			sprintf (disp_string, "Unknown value (%d)", cause_value);
			break;
			}
		}
	
	FOUT;
	}


/***** Switch Information Display. *****/

ATMC_EXPORT void
ams_atm_switch_list_print (AtmT_Switch_Info *switch_array, 
	List * switch_list_ptr, int switch_count)
	{
	int					i, actual_switch_count, stream_index;
	AtmT_Switch_Info*	switch_ds_ptr;
	char				objid_string [128];

	/** This procedure prints the switch information stored	**/
	/** in the array or list.								**/
	FIN (ams_atm_switch_list_print (switch_array, switch_list_ptr, switch_count));
	
	actual_switch_count = switch_count;
	if (switch_array == OPC_NIL)
		actual_switch_count = op_prg_list_size (switch_list_ptr);
	if (actual_switch_count == 0)
		{
		ams_objid_convert (OPC_OBJID_NULL, objid_string);
		printf ("ATM Switch module object ID: %s\n\n", objid_string);
		}
	else
		{
		for (i = 0; i < actual_switch_count; i++)
			{
			if (switch_array != OPC_NIL)
				{
				ams_objid_convert (switch_array [i].sw_module_id, objid_string);
				stream_index = switch_array [i].to_sw_stream_index;
				}
			else
				{
				switch_ds_ptr = (AtmT_Switch_Info*) op_prg_list_access (switch_list_ptr, i);
				ams_objid_convert (switch_ds_ptr->sw_module_id, objid_string);
				stream_index = switch_ds_ptr->to_sw_stream_index;
				}

			printf ("ATM Switch: module object ID: %s, to stream index: %d\n", 
					objid_string, stream_index);
			}	
		}	
	
	FOUT;
	}


/***** Cell Field Lookup Optimization. *****/


ATMC_EXPORT void
ams_atm_cell_field_indices_get (void)
	{
	Packet*	atm_cell_pkptr;
	static Boolean	values_init = OPC_TRUE;

	/** Obtain the numerical index of the fields within 	**/
	/** an ATM cell for fastest lookup possible.			**/
	FIN (ams_atm_cell_field_indices_get ());

	/* Only perform this if it hasn't been done already. 	*/
	if (values_init == OPC_TRUE)
		values_init = OPC_FALSE;
	else
		FOUT;

	/* Create a cell. */
	atm_cell_pkptr 		= op_pk_create_fmt (AMSC_ATM_PKF_CELL);
	if (atm_cell_pkptr == OPC_NIL)
		ams_atm_error ("Unable to create ATM cell to get field indices.", OPC_NIL, OPC_NIL);

	AmsI_CF_VPI_Index 		= op_pk_nfd_name_to_index (atm_cell_pkptr, "VPI");
	AmsI_CF_VCI_Index		= op_pk_nfd_name_to_index (atm_cell_pkptr, "VCI");
	AmsI_CF_CLP_Index		= op_pk_nfd_name_to_index (atm_cell_pkptr, "CLP");
	AmsI_CF_PT_Index		= op_pk_nfd_name_to_index (atm_cell_pkptr, "PT");
	AmsI_CF_Payload_Index	= op_pk_nfd_name_to_index (atm_cell_pkptr, "payload");
	AmsI_CF_Port_Index		= op_pk_nfd_name_to_index (atm_cell_pkptr, "port");

	if (AmsI_CF_VPI_Index		== OPC_FIELD_INDEX_INVALID ||
		AmsI_CF_VCI_Index  		== OPC_FIELD_INDEX_INVALID ||
		AmsI_CF_CLP_Index		== OPC_FIELD_INDEX_INVALID ||
		AmsI_CF_PT_Index		== OPC_FIELD_INDEX_INVALID ||
		AmsI_CF_Payload_Index	== OPC_FIELD_INDEX_INVALID ||
		AmsI_CF_Port_Index		== OPC_FIELD_INDEX_INVALID)
		{
		ams_atm_error ("Unable to convert field name to index for ATM cell.", OPC_NIL, OPC_NIL);
		}

	AmsI_CF_VPI_Type		= op_pk_nfd_type (atm_cell_pkptr, "VPI");
	AmsI_CF_VCI_Type		= op_pk_nfd_type (atm_cell_pkptr, "VCI");
	AmsI_CF_CLP_Type		= op_pk_nfd_type (atm_cell_pkptr, "CLP");
	AmsI_CF_PT_Type			= op_pk_nfd_type (atm_cell_pkptr, "PT");
	AmsI_CF_Payload_Type	= op_pk_nfd_type (atm_cell_pkptr, "payload");
	AmsI_CF_Port_Type		= op_pk_nfd_type (atm_cell_pkptr, "port");

	if (AmsI_CF_VPI_Type		== OPC_FIELD_TYPE_UNSPEC ||
		AmsI_CF_VCI_Type  		== OPC_FIELD_TYPE_UNSPEC ||
		AmsI_CF_CLP_Type		== OPC_FIELD_TYPE_UNSPEC ||
		AmsI_CF_PT_Type			== OPC_FIELD_TYPE_UNSPEC ||
		AmsI_CF_Payload_Type	== OPC_FIELD_TYPE_UNSPEC ||
		AmsI_CF_Port_Type		== OPC_FIELD_TYPE_UNSPEC)
		{
		ams_atm_error ("Unable to convert field name to type for ATM cell.", OPC_NIL, OPC_NIL);
		}

	AmsI_CF_VPI_Size		= (int) op_pk_nfd_size (atm_cell_pkptr, "VPI");
	AmsI_CF_VCI_Size		= (int) op_pk_nfd_size (atm_cell_pkptr, "VCI");
	AmsI_CF_CLP_Size		= (int) op_pk_nfd_size (atm_cell_pkptr, "CLP");
	AmsI_CF_PT_Size			= (int) op_pk_nfd_size (atm_cell_pkptr, "PT");
	AmsI_CF_Payload_Size	= (int) op_pk_nfd_size (atm_cell_pkptr, "payload");
	AmsI_CF_Port_Size		= (int) op_pk_nfd_size (atm_cell_pkptr, "port");

	if ((AmsI_CF_VPI_Size		== (int) OPC_FIELD_SIZE_INVALID) ||
		(AmsI_CF_VCI_Size  		== (int) OPC_FIELD_SIZE_INVALID) ||
		(AmsI_CF_CLP_Size		== (int) OPC_FIELD_SIZE_INVALID) ||
		(AmsI_CF_PT_Size		== (int) OPC_FIELD_SIZE_INVALID) ||
		(AmsI_CF_Payload_Size	== (int) OPC_FIELD_SIZE_INVALID) ||
		(AmsI_CF_Port_Size		== (int) OPC_FIELD_SIZE_INVALID))
		{
		ams_atm_error ("Unable to convert field name to size for ATM cell.", OPC_NIL, OPC_NIL);
		}

	/* Destroy the cell. */
	op_pk_destroy (atm_cell_pkptr);

    FOUT;
	}
	

/***** Address Resolution Procedure. *****/

/***** Dynamic Address Resolution. *****/
typedef struct
	{
	int*		address_ptr;
	Boolean		type;
	Objid		module_id;
	} AtmT_Auto_Addr_Info;

#define AMSC_ATM_ADDR_STATIC		 0
#define AMSC_ATM_ADDR_DYNAMIC		-1

ATMC_EXPORT void
ams_atm_address_resolve (int* address_ptr, Objid module_id)
	{
	AtmT_Auto_Addr_Info*	addr_info_ptr;
	AtmT_Auto_Addr_Info*	tmp_addr_info_ptr;
	int				i, list_size;
	char			error_message [256];
	static List		address_list;
	static Boolean	list_init = OPC_TRUE;
	static int		max_address = 0;

	/** This procedure resolves the ATM address.  This includes **/
	/** verifying that the address is unique (if statically 	**/
	/** defined) and choices a unique one (if auto-select is 	**/
	/** indicated by a value of -1).  If two statically defined	**/
	/** addresses are determined to be the same, then the 		**/
	/** simulation is terminated with an appropriate error 		**/
 	/** message.  This procedure assumes that address attribute	**/
	/** value has been placed in the "atm_state_ptr" variable.	**/
	FIN (ams_atm_address_resolve (address_ptr, module_id));

	/* Determine if the list requires initialization. */
	if (list_init == OPC_TRUE)
		{
		/* Initialize the list. */
		op_prg_list_init (&address_list);

		/* Set the flag to prevent re-initialization of the list. */
		list_init = OPC_FALSE;
        }

	/* Allocate an address info data structure. */
	addr_info_ptr = (AtmT_Auto_Addr_Info*) ams_mem_alloc (sizeof (AtmT_Auto_Addr_Info));
	
	/* Set address pointer. */
	addr_info_ptr->address_ptr = address_ptr;

	/* Set the module id. */
	addr_info_ptr->module_id = module_id;

	/* Determine if the address requires selection. */
	if (*address_ptr == AMSC_ATM_ADDR_DYNAMIC)
		{
		/* Set the address to the maximum value and increment. */
		*address_ptr = max_address++;

		/* Note that this value was chosen dynamically. */
		addr_info_ptr->type = AMSC_ATM_ADDR_DYNAMIC;

		/* Update the "address" attribute value to match. */
		if (op_ima_obj_attr_set (module_id, "address", *address_ptr) == OPC_COMPCODE_FAILURE)
			ams_atm_error ("Unable to update address attribute.", OPC_NIL, OPC_NIL);
		}
	else
		{
		/* The address was specified statically.  Verify that is 	*/
		/* is unique.  Update the max address if required.			*/
		if (max_address <= *address_ptr)
			max_address = *address_ptr + 1;

		/* Loop through the existing addresses.						*/
		list_size = op_prg_list_size (&address_list);
		for (i = 0; i < list_size; i++)
			{
			/* Obtain the i-th address entry. */
			tmp_addr_info_ptr = (AtmT_Auto_Addr_Info*) op_prg_list_access (&address_list, i);
		
			/* Check if the addresses match. */
			if (tmp_addr_info_ptr != OPC_NIL && *tmp_addr_info_ptr->address_ptr == *address_ptr)
				{
                /* The addresses match; determine the existing address 	*/
				/* was chosen dynamically; if so, change its value.		*/
				if (tmp_addr_info_ptr->type == AMSC_ATM_ADDR_DYNAMIC)
					{
					/* This was chosen dynamically; assign a new unique value. */
					*tmp_addr_info_ptr->address_ptr = max_address++;
					
					/* Update the module's "address" attribute to match. */
					if (op_ima_obj_attr_set (tmp_addr_info_ptr->module_id, "address", 
						*tmp_addr_info_ptr->address_ptr) == OPC_COMPCODE_FAILURE)
						{
						ams_atm_error ("Unable to update address attribute.", OPC_NIL, OPC_NIL);
						}

					/* Break out of loop, since no other address will	*/
					/* be the same.										*/
					break;
					}
				else
					{
					/* The addresses match, which is an error condition.*/
					/* All ATM addresses must be unique. Issue error	*/
					/* message and terminate simulation.				*/
					sprintf (error_message, 
						"ATM Layer modules (object IDs %d and %d) have the same ATM address (%d).", 
						tmp_addr_info_ptr->module_id, module_id, *address_ptr);
					ams_atm_error (error_message,
						"ATM addresses must be unique.  One of the addresses must be changed,",
						"so that the ATM models will run properly.");
					}
				}		
 			}

		/* There were no conflicting static address assignments. 	*/
		/* Set address type in the data structure.					*/
		addr_info_ptr->type = AMSC_ATM_ADDR_STATIC;
		}

	/* Store the address information in the address list. */
	op_prg_list_insert (&address_list, addr_info_ptr, OPC_LISTPOS_TAIL);

	FOUT;
	}

/***** Performance statistics functions. *****/

ATMC_EXPORT void
ams_atm_CLR_stats_discard_update (int qos_class, Packet* atm_cell_pkptr, 
	int PRG_ARG_UNUSED(call_ref))
	{
	int						cell_count;
	int						vpi_value;
	int						vci_value;
	AtmT_Cell_Header_Fields*	atm_cell_fd_ptr;

	/** This procedure updates the statistics relating to the	**/
	/** discarding of a cell.									**/
	FIN (ams_atm_CLR_stats_discard_update (qos_class, atm_cell_pkptr));

	/* If this micro-sim packet, do not access its fields */
	if (!op_pk_encap_flag_is_set (atm_cell_pkptr, OMSC_MICRO_SIM_PACKET_MARKER))
		{
		/* Obtain the type of the cell to decide whether to gather  */
		/* statistics on it or not.                                 */
		op_pk_nfd_access (atm_cell_pkptr, "header fields", &atm_cell_fd_ptr);
		vpi_value = atm_cell_fd_ptr->VPI;
		vci_value = atm_cell_fd_ptr->VCI;
		 
		/* If this is a signalling cell, then do not update any     */
		/* discard statistics as a result of this cell.             */
		if (AMSC_CONTROL_CHANNEL_DATA(vpi_value, vci_value))
			{
			FOUT;
			}
		}
	
	/* Since compound cells may have multiple cells within them	*/
	/* determine how many virtual cells were sent.				*/
	cell_count = (int) op_pk_total_size_get (atm_cell_pkptr) / AMSC_ATM_CELL_SIZE;

	/* Update the statistics. */
	ams_atm_total_cells_discarded [qos_class] += cell_count;

	/* Write out the statistic value */
	op_stat_write (ams_atm_CLR_global_stat_shandle [qos_class], 
			ams_atm_total_cells_discarded [qos_class] / 
				ams_atm_total_cells_sent [qos_class]);	

	FOUT;
	}


ATMC_EXPORT void
ams_atm_CLR_stats_accept_update (int qos_class)
	{
	/** This procedure updates the statistics relating to the	**/
	/** final acceptance of a cell at its final destination.	**/
	FIN (ams_atm_CLR_stats_accept_update (qos_class));

	/* Write out the statistic value */
	op_stat_write (ams_atm_CLR_global_stat_shandle [qos_class], 
		ams_atm_total_cells_discarded [qos_class] / 
			ams_atm_total_cells_sent [qos_class]);

	FOUT;
	}


ATMC_EXPORT void
ams_atm_CLR_stats_sent_update (int qos_class, Packet* atm_cell_pkptr, 
	int PRG_ARG_UNUSED(call_ref))
	{
	int				cell_count;

	/** This procedure updates the statistics relating to the	**/
	/** sending of a cell into the ATM network.					**/
	FIN (ams_atm_CLR_stats_sent_update (qos_class, atm_cell_pkptr));

	/* Since compound cells may have multiple cells within them	*/
	/* determine how many virtual cells were sent.				*/
	cell_count = (int) op_pk_total_size_get (atm_cell_pkptr) / AMSC_ATM_CELL_SIZE;

	/* Update the statistics. */
	ams_atm_total_cells_sent [qos_class] += cell_count;

	FOUT;
	}


ATMC_EXPORT void
ams_atm_CLR_stats_init (void)
	{
	int				qos_class;
	static Boolean 	init_stats = OPC_TRUE;

	/** This procedure initializes the statistics relating to the	**/
	/** sending of a cell into the ATM network.						**/
	FIN (ams_atm_CLR_stats_init ());

	/* Initialize the statistics if they haven't been already. */
	if (init_stats == OPC_TRUE)
		{
		/* Loop through the QoS classes and init the data. */
		for (qos_class = 0; qos_class < AMSC_QOS_CLASS_COUNT; qos_class++)
			{
			ams_atm_total_cells_sent [qos_class] = 0.0;
			ams_atm_total_cells_discarded [qos_class] = 0.0;

			/* Determine if the global statistics are enabled, and	*/
			/* if so, obtain the global statistic handle for the	*/
			/* QoS class.											*/
			
			ams_atm_CLR_global_stat_shandle[qos_class] = op_stat_reg (ams_atm_CLR_stat_name[qos_class],
																	OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
			
			}

		/* Also regiister the stat handle for CLR at the ATM Links */
		dpt_atm_ecc_link_CLR_gshandle = op_stat_reg ("ATM.Link Cell Loss Ratio",
															OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);

		/* Prevent the stats from being re-initialized. */
		init_stats = OPC_FALSE;
		}

	FOUT;
	}


/********   Link and QoS Class Bandwidth Reservation Statistics   **************/
ATMC_EXPORT void
ams_atm_bw_reservation_stat_handles_reg (Objid node_id, AtmT_Port_Desc* port_desc_ptr)
	{
	int		diff_value = 0;
	char	a_node_name [OMSC_HNAME_MAX_LEN];
	char	b_node_name [OMSC_HNAME_MAX_LEN];
	char	stat_annot_str [1024];
	
	/** This function registers the bandwidth reservation	**/
	/** statistics on a port of a node in the outgoing		**/
	/** direction based on the ATM address of the node		**/
	FIN (ams_atm_bw_reservation_stat_handles_reg (<args>));
	
	if (port_desc_ptr == OPC_NIL)
		ams_atm_error ("Unspecified port description for this port", OPC_NIL, OPC_NIL);
	
	/* Get the node names for annotation 	*/ 
	oms_tan_hname_get (op_topo_parent (node_id), a_node_name);      
	oms_tan_hname_get (port_desc_ptr->node_id, b_node_name);
	
	/* Convert the names to using underscored instead of dots */
	oms_tan_dotted_hname_to_underscores (a_node_name);
	oms_tan_dotted_hname_to_underscores (b_node_name);
	
	/* Get the value of the difference of the two names	*/
	diff_value = strcmp (a_node_name, b_node_name);
	
	/* If this node's hirearchical name has a value greater 	*/
	/* than its neighbor, then register statistics for forward  */
	/* direction (A->B)											*/
	if (diff_value > 0)
		{
		/* Register the stat Handlers for bandwidth reservation	*/
		port_desc_ptr->atm_link_static_util_shandle [0] = op_stat_obj_reg ("point-to-point.ATM Total Bandwidth Reservation (%)->",port_desc_ptr->link_id [0], OPC_STAT_INDEX_NONE);
		sprintf (stat_annot_str, "ATM Total Bandwidth Reservation (%s --> %s) (%s)", a_node_name, b_node_name, "%");
		op_stat_annotate (port_desc_ptr->atm_link_static_util_shandle [0], stat_annot_str);
	
		port_desc_ptr->atm_link_static_qos_class_util_shandle[AMSC_QOS_CLASS_CBR] [0] =
			op_stat_obj_reg ("point-to-point.ATM CBR Bandwidth Reservation (%)->", port_desc_ptr->link_id [0], OPC_STAT_INDEX_NONE);
		sprintf (stat_annot_str, "ATM CBR Bandwidth Reservation (%s --> %s) (%s)", a_node_name, b_node_name, "%");
		op_stat_annotate (port_desc_ptr->atm_link_static_qos_class_util_shandle[AMSC_QOS_CLASS_CBR] [0], stat_annot_str);
	
		port_desc_ptr->atm_link_static_qos_class_util_shandle[AMSC_QOS_CLASS_RT_VBR] [0] =
			op_stat_obj_reg ("point-to-point.ATM RT-VBR Bandwidth Reservation (%)->", port_desc_ptr->link_id [0], OPC_STAT_INDEX_NONE);
		sprintf (stat_annot_str, "ATM RT-VBR Bandwidth Reservation (%s --> %s) (%s)", a_node_name, b_node_name, "%");
		op_stat_annotate (port_desc_ptr->atm_link_static_qos_class_util_shandle[AMSC_QOS_CLASS_RT_VBR] [0], stat_annot_str);
	
		port_desc_ptr->atm_link_static_qos_class_util_shandle[AMSC_QOS_CLASS_NRT_VBR] [0] =
			op_stat_obj_reg ("point-to-point.ATM NRT-VBR Bandwidth Reservation (%)->", port_desc_ptr->link_id [0], OPC_STAT_INDEX_NONE);
		sprintf (stat_annot_str, "ATM NRT-VBR Bandwidth Reservation (%s --> %s) (%s)", a_node_name, b_node_name, "%");
		op_stat_annotate (port_desc_ptr->atm_link_static_qos_class_util_shandle[AMSC_QOS_CLASS_NRT_VBR] [0], stat_annot_str);
	
		port_desc_ptr->atm_link_static_qos_class_util_shandle[AMSC_QOS_CLASS_ABR] [0] =
			op_stat_obj_reg ("point-to-point.ATM ABR Bandwidth Reservation (%)->", port_desc_ptr->link_id [0], OPC_STAT_INDEX_NONE);
		sprintf (stat_annot_str, "ATM ABR Bandwidth Reservation (%s --> %s) (%s)", a_node_name, b_node_name, "%");
		op_stat_annotate (port_desc_ptr->atm_link_static_qos_class_util_shandle[AMSC_QOS_CLASS_ABR] [0], stat_annot_str);
	
		port_desc_ptr->atm_link_static_qos_class_util_shandle[AMSC_QOS_CLASS_UBR] [0] =
			op_stat_obj_reg ("point-to-point.ATM UBR Traffic (%)->", port_desc_ptr->link_id [0], OPC_STAT_INDEX_NONE);
		sprintf (stat_annot_str, "ATM UBR Traffic (%s --> %s) (%s)", a_node_name, b_node_name, "%");
		op_stat_annotate (port_desc_ptr->atm_link_static_qos_class_util_shandle[AMSC_QOS_CLASS_UBR] [0], stat_annot_str);
	
		/* Register the stat Handlers for bandwidth reservation. (Mbps)	*/
		port_desc_ptr->atm_link_static_util_shandle_mbps [0] = op_stat_obj_reg ("point-to-point.ATM Total Bandwidth Reservation (Mbps)->", port_desc_ptr->link_id [0], OPC_STAT_INDEX_NONE);
		sprintf (stat_annot_str, "ATM Total Bandwidth Reservation (%s --> %s) (Mbps)", a_node_name, b_node_name);
		op_stat_annotate (port_desc_ptr->atm_link_static_util_shandle_mbps [0], stat_annot_str);
	
		port_desc_ptr->atm_link_static_qos_class_util_shandle_mbps[AMSC_QOS_CLASS_CBR] [0] =
			op_stat_obj_reg ("point-to-point.ATM CBR Bandwidth Reservation (Mbps)->", port_desc_ptr->link_id [0], OPC_STAT_INDEX_NONE);
		sprintf (stat_annot_str, "ATM CBR Bandwidth Reservation (%s --> %s) (Mbps)", a_node_name, b_node_name);
		op_stat_annotate (port_desc_ptr->atm_link_static_qos_class_util_shandle_mbps[AMSC_QOS_CLASS_CBR] [0], stat_annot_str);
	
		port_desc_ptr->atm_link_static_qos_class_util_shandle_mbps[AMSC_QOS_CLASS_RT_VBR] [0] =
			op_stat_obj_reg ("point-to-point.ATM RT-VBR Bandwidth Reservation (Mbps)->", port_desc_ptr->link_id [0], OPC_STAT_INDEX_NONE);
		sprintf (stat_annot_str, "ATM RT-VBR Bandwidth Reservation (%s --> %s) (Mbps)", a_node_name, b_node_name);
		op_stat_annotate (port_desc_ptr->atm_link_static_qos_class_util_shandle_mbps[AMSC_QOS_CLASS_RT_VBR] [0], stat_annot_str);
	
		port_desc_ptr->atm_link_static_qos_class_util_shandle_mbps[AMSC_QOS_CLASS_NRT_VBR] [0] =
			op_stat_obj_reg ("point-to-point.ATM NRT-VBR Bandwidth Reservation (Mbps)->", port_desc_ptr->link_id [0], OPC_STAT_INDEX_NONE);
		sprintf (stat_annot_str, "ATM NRT-VBR Bandwidth Reservation (%s --> %s) (Mbps)", a_node_name, b_node_name);
		op_stat_annotate (port_desc_ptr->atm_link_static_qos_class_util_shandle_mbps[AMSC_QOS_CLASS_NRT_VBR] [0], stat_annot_str);
	
		port_desc_ptr->atm_link_static_qos_class_util_shandle_mbps[AMSC_QOS_CLASS_ABR] [0] =
			op_stat_obj_reg ("point-to-point.ATM ABR Bandwidth Reservation (Mbps)->", port_desc_ptr->link_id [0], OPC_STAT_INDEX_NONE);
		sprintf (stat_annot_str, "ATM ABR Bandwidth Reservation (%s --> %s) (Mbps)", a_node_name, b_node_name);
		op_stat_annotate (port_desc_ptr->atm_link_static_qos_class_util_shandle_mbps[AMSC_QOS_CLASS_ABR] [0], stat_annot_str);
	
		port_desc_ptr->atm_link_static_qos_class_util_shandle_mbps[AMSC_QOS_CLASS_UBR] [0] =
			op_stat_obj_reg ("point-to-point.ATM UBR Traffic (Mbps)->", port_desc_ptr->link_id [0], OPC_STAT_INDEX_NONE);
		sprintf (stat_annot_str, "ATM UBR Traffic (%s --> %s) (Mbps)", a_node_name, b_node_name);
		op_stat_annotate (port_desc_ptr->atm_link_static_qos_class_util_shandle_mbps[AMSC_QOS_CLASS_UBR] [0], stat_annot_str);
		}
	else 
		{
		/* The neighbor node has a hierarchical name that has a greater	value	*/
		/* Register the statistics in the reverse direction (B <- A)		  	*/
		port_desc_ptr->atm_link_static_util_shandle [0] = op_stat_obj_reg ("point-to-point.ATM Total Bandwidth Reservation (%)<-",port_desc_ptr->link_id [0], OPC_STAT_INDEX_NONE);
		sprintf (stat_annot_str, "ATM Total Bandwidth Reservation (%s <-- %s) (%s)", b_node_name, a_node_name, "%");
		op_stat_annotate (port_desc_ptr->atm_link_static_util_shandle [0], stat_annot_str);
	
		port_desc_ptr->atm_link_static_qos_class_util_shandle[AMSC_QOS_CLASS_CBR] [0] =
			op_stat_obj_reg ("point-to-point.ATM CBR Bandwidth Reservation (%)<-", port_desc_ptr->link_id [0], OPC_STAT_INDEX_NONE);
		sprintf (stat_annot_str, "ATM CBR Bandwidth Reservation (%s <-- %s) (%s)", b_node_name, a_node_name, "%");
		op_stat_annotate (port_desc_ptr->atm_link_static_qos_class_util_shandle[AMSC_QOS_CLASS_CBR] [0], stat_annot_str);
	
		port_desc_ptr->atm_link_static_qos_class_util_shandle[AMSC_QOS_CLASS_RT_VBR] [0] =
			op_stat_obj_reg ("point-to-point.ATM RT-VBR Bandwidth Reservation (%)<-", port_desc_ptr->link_id [0], OPC_STAT_INDEX_NONE);
		sprintf (stat_annot_str, "ATM RT-VBR Bandwidth Reservation (%s <-- %s) (%s)", b_node_name, a_node_name, "%");
		op_stat_annotate (port_desc_ptr->atm_link_static_qos_class_util_shandle[AMSC_QOS_CLASS_RT_VBR] [0], stat_annot_str);
	
		port_desc_ptr->atm_link_static_qos_class_util_shandle[AMSC_QOS_CLASS_NRT_VBR] [0] =
			op_stat_obj_reg ("point-to-point.ATM NRT-VBR Bandwidth Reservation (%)<-", port_desc_ptr->link_id [0], OPC_STAT_INDEX_NONE);
		sprintf (stat_annot_str, "ATM NRT-VBR Bandwidth Reservation (%s <-- %s) (%s)", b_node_name, a_node_name, "%");
		op_stat_annotate (port_desc_ptr->atm_link_static_qos_class_util_shandle[AMSC_QOS_CLASS_NRT_VBR] [0], stat_annot_str);
	
		port_desc_ptr->atm_link_static_qos_class_util_shandle[AMSC_QOS_CLASS_ABR] [0] =
			op_stat_obj_reg ("point-to-point.ATM ABR Bandwidth Reservation (%)<-", port_desc_ptr->link_id [0], OPC_STAT_INDEX_NONE);
		sprintf (stat_annot_str, "ATM ABR Bandwidth Reservation (%s <-- %s) (%s)", b_node_name, a_node_name, "%");
		op_stat_annotate (port_desc_ptr->atm_link_static_qos_class_util_shandle[AMSC_QOS_CLASS_ABR] [0], stat_annot_str);
	
		port_desc_ptr->atm_link_static_qos_class_util_shandle[AMSC_QOS_CLASS_UBR] [0] =
			op_stat_obj_reg ("point-to-point.ATM UBR Traffic (%)<-", port_desc_ptr->link_id [0], OPC_STAT_INDEX_NONE);
		sprintf (stat_annot_str, "ATM UBR Traffic (%s <-- %s) (%s)", b_node_name, a_node_name, "%");
		op_stat_annotate (port_desc_ptr->atm_link_static_qos_class_util_shandle[AMSC_QOS_CLASS_UBR] [0], stat_annot_str);
	
		/* Register the stat Handlers for bandwidth reservation. (Mbps)	*/
		port_desc_ptr->atm_link_static_util_shandle_mbps [0] = op_stat_obj_reg ("point-to-point.ATM Total Bandwidth Reservation (Mbps)<-", port_desc_ptr->link_id [0], OPC_STAT_INDEX_NONE);
		sprintf (stat_annot_str, "ATM Total Bandwidth Reservation (%s <-- %s) (Mbps)", b_node_name, a_node_name);
		op_stat_annotate (port_desc_ptr->atm_link_static_util_shandle_mbps [0], stat_annot_str);
	
		port_desc_ptr->atm_link_static_qos_class_util_shandle_mbps[AMSC_QOS_CLASS_CBR] [0] =
			op_stat_obj_reg ("point-to-point.ATM CBR Bandwidth Reservation (Mbps)<-", port_desc_ptr->link_id [0], OPC_STAT_INDEX_NONE);
		sprintf (stat_annot_str, "ATM CBR Bandwidth Reservation (%s <-- %s) (Mbps)", b_node_name, a_node_name);
		op_stat_annotate (port_desc_ptr->atm_link_static_qos_class_util_shandle_mbps[AMSC_QOS_CLASS_CBR] [0], stat_annot_str);
	
		port_desc_ptr->atm_link_static_qos_class_util_shandle_mbps[AMSC_QOS_CLASS_RT_VBR] [0] =
			op_stat_obj_reg ("point-to-point.ATM RT-VBR Bandwidth Reservation (Mbps)<-", port_desc_ptr->link_id [0], OPC_STAT_INDEX_NONE);
		sprintf (stat_annot_str, "ATM RT-VBR Bandwidth Reservation (%s <-- %s) (Mbps)", b_node_name, a_node_name);
		op_stat_annotate (port_desc_ptr->atm_link_static_qos_class_util_shandle_mbps[AMSC_QOS_CLASS_RT_VBR] [0], stat_annot_str);
	
		port_desc_ptr->atm_link_static_qos_class_util_shandle_mbps[AMSC_QOS_CLASS_NRT_VBR] [0] =
			op_stat_obj_reg ("point-to-point.ATM NRT-VBR Bandwidth Reservation (Mbps)<-", port_desc_ptr->link_id [0], OPC_STAT_INDEX_NONE);
		sprintf (stat_annot_str, "ATM NRT-VBR Bandwidth Reservation (%s <-- %s) (Mbps)", b_node_name, a_node_name);
		op_stat_annotate (port_desc_ptr->atm_link_static_qos_class_util_shandle_mbps[AMSC_QOS_CLASS_NRT_VBR] [0], stat_annot_str);
	
		port_desc_ptr->atm_link_static_qos_class_util_shandle_mbps[AMSC_QOS_CLASS_ABR] [0] =
			op_stat_obj_reg ("point-to-point.ATM ABR Bandwidth Reservation (Mbps)<-", port_desc_ptr->link_id [0], OPC_STAT_INDEX_NONE);
		sprintf (stat_annot_str, "ATM ABR Bandwidth Reservation (%s <-- %s) (Mbps)", b_node_name, a_node_name);
		op_stat_annotate (port_desc_ptr->atm_link_static_qos_class_util_shandle_mbps[AMSC_QOS_CLASS_ABR] [0], stat_annot_str);
	
		port_desc_ptr->atm_link_static_qos_class_util_shandle_mbps[AMSC_QOS_CLASS_UBR] [0] =
			op_stat_obj_reg ("point-to-point.ATM UBR Traffic (Mbps)<-", port_desc_ptr->link_id [0], OPC_STAT_INDEX_NONE);
		sprintf (stat_annot_str, "ATM UBR Traffic (%s <-- %s) (Mbps)", b_node_name, a_node_name);
		op_stat_annotate (port_desc_ptr->atm_link_static_qos_class_util_shandle_mbps[AMSC_QOS_CLASS_UBR] [0], stat_annot_str);
		}
		
	FOUT;
	}


ATMC_EXPORT void
ams_atm_link_utilized (AtmT_ATM_State* atm_state_ptr, int port_value,
					   double PRG_ARG_UNUSED(new_alloc_bw))
	{
	AtmT_Port_Desc*		pdesc_ptr;
	double				total_port_capacity = 0, temp_alloc_bw = 0;
	double				port_utilization = 0;

	/** This procedure calculates the utilization of ATM Ports.		**/
	FIN (ams_atm_link_utilized (<args>));

	/* Obtain pointers to the port, VP and VC data structures. 	*/
	pdesc_ptr = &atm_state_ptr->port_data.port_array [port_value];
	
	/* Get the total possible bandwidth for this port.			*/
	if (!pdesc_ptr->logical_port)
		{
		/* Physical port. */
		total_port_capacity = pdesc_ptr->total_bandwidth;
		}
	else
		{
		/* Logical port. */
		total_port_capacity = pdesc_ptr->ima_desc_ptr->current_total_bandwidth;
		}

	/* Get the total allocated bandwidth at present.			*/
	temp_alloc_bw = total_port_capacity - pdesc_ptr->avail_bandwidth_out;

	/* Calculate the port utilization at present.				*/
	port_utilization = (temp_alloc_bw / total_port_capacity) * 100;

	/* Write the statistics for port utilization.				*/
	op_stat_write (pdesc_ptr->atm_link_static_util_shandle [0], port_utilization);
	
	/* Each Cell is 53 bytes so change it to Mega Bits.			*/
	op_stat_write (pdesc_ptr->atm_link_static_util_shandle_mbps [0], (temp_alloc_bw / 1000000));
	
	FOUT;
	}


ATMC_EXPORT void
ams_atm_link_utilized_per_qos_class_level (AtmT_ATM_State* atm_state_ptr, int port_value,
											double PRG_ARG_UNUSED(new_alloc_bw), int qos_class_type)
	{
	AtmT_Port_Desc*		pdesc_ptr;
	double				total_port_capacity = 0, temp_alloc_bw = 0;
	double				port_utilization = 0;

	/** This procedure calculates the utilization of ATM Ports.		**/
	FIN (ams_atm_link_utilized_per_qos_class_level (<args>));

	/* Obtain pointers to the port, VP and VC data structures. 	*/
	pdesc_ptr = &atm_state_ptr->port_data.port_array [port_value];
	
	/* Get the total possible bandwidth for this port.			*/
	if (!pdesc_ptr->logical_port)
		{
		/* Physical port. */
		total_port_capacity = pdesc_ptr->total_bandwidth;
		}
	else
		{
		/* Logical port. */
		total_port_capacity = pdesc_ptr->ima_desc_ptr->current_total_bandwidth;
		}

	/* Get the total allocated bandwidth at present.			*/
	temp_alloc_bw = pdesc_ptr->qos_class_used_bandwidth[qos_class_type];

	/* Calculate the port utilization at present.				*/
	port_utilization = (temp_alloc_bw / total_port_capacity) * 100;

	/* Write the statistics for port utilization.				*/
	op_stat_write (pdesc_ptr->atm_link_static_qos_class_util_shandle[qos_class_type] [0], port_utilization);
	
	/* Each Cell is 53 bytes so change it to Mega Bits.			*/
	op_stat_write (pdesc_ptr->atm_link_static_qos_class_util_shandle_mbps[qos_class_type] [0], (temp_alloc_bw / 1000000));
	
	FOUT;
	}


/***** ATM VC Statistics *****/
ATMC_EXPORT void
ams_atm_vc_load_stat_write (AtmT_ATM_State* atm_state_ptr, Objid module_objid, Boolean do_bgutil, 
	AtmT_Call_Desc* call_desc_ptr, Packet* atm_cell_pkptr, AtmT_Connection_Handle atm_connection_handle, int port_value)
	{
	AtmT_Conn_Stat_Handles* 	per_vc_stat_handles_ptr = OPC_NIL;
	AtmT_Port_Desc*				pdesc_ptr = OPC_NIL;
	double 						capacity = -1.0; 
	
	/** This function initializes the ATM VC stats if	**/
	/** not already initialized and updates the load 	**/
	/** statistics for this connection.					**/
	FIN (ams_atm_vc_load_stat_write (<args>));
	
	ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_STAT_HANDLES, &per_vc_stat_handles_ptr);

	if (per_vc_stat_handles_ptr == OPC_NIL)
		{
		per_vc_stat_handles_ptr = (AtmT_Conn_Stat_Handles*) op_prg_mem_alloc (sizeof (AtmT_Conn_Stat_Handles));
	
		ams_atm_vc_stat_handles_initialize (call_desc_ptr->call_ref, call_desc_ptr->calling_party_address, 
				call_desc_ptr->dest_atm_addr, atm_cell_pkptr, per_vc_stat_handles_ptr, atm_state_ptr,
				atm_connection_handle, module_objid);
		}
	
	/* Get the Port Description	*/
	pdesc_ptr = &atm_state_ptr->port_data.port_array [port_value];
	/* Get the Load bandwidth and write it */
	/* to stat_handles for later reference.*/
	capacity =  ams_atm_vc_drate_for_util_determine(pdesc_ptr, 
		call_desc_ptr, atm_state_ptr);
	per_vc_stat_handles_ptr->load_allocated_bandwidth = capacity;

	/* Update the load statistics for this VC			*/
	ams_atm_vc_update_load_statistics (atm_state_ptr, call_desc_ptr->call_ref, atm_cell_pkptr, 
											per_vc_stat_handles_ptr, do_bgutil);

	ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_STAT_HANDLES, per_vc_stat_handles_ptr);
	
	FOUT;
	}


ATMC_EXPORT void
ams_atm_vc_throughput_util_stats_write (int port_value, Objid module_objid, AtmT_ATM_State* atm_state_ptr, Boolean do_bgutil,
				AtmT_Call_Desc* call_desc_ptr, Packet* atm_cell_pkptr, AtmT_Connection_Handle atm_connection_handle)
	{
	AtmT_Conn_Stat_Handles* 	per_vc_stat_handles_ptr = OPC_NIL;
	AtmT_Port_Desc*				pdesc_ptr = OPC_NIL;
	
	/** This function initializes the ATM VC stats if	**/
	/** not already initialized and updates the 	 	**/
	/** throughput and utilization statistics 			**/
	FIN (ams_atm_vc_throughput_util_stats_write (<args>));
	
	/* Obtain the pointer to data structure containing statistics handles */
	ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_STAT_HANDLES, &per_vc_stat_handles_ptr);
		
	/* Get the Port Description	*/
	pdesc_ptr = &atm_state_ptr->port_data.port_array [port_value];

	if (per_vc_stat_handles_ptr == OPC_NIL)
		{
		per_vc_stat_handles_ptr = (AtmT_Conn_Stat_Handles*) op_prg_mem_alloc (sizeof (AtmT_Conn_Stat_Handles));
	
		ams_atm_vc_stat_handles_initialize (call_desc_ptr->call_ref, call_desc_ptr->calling_party_address, 
				call_desc_ptr->dest_atm_addr, atm_cell_pkptr, per_vc_stat_handles_ptr, atm_state_ptr,
				atm_connection_handle, module_objid);
		}

	/* Update the throughput and utilization stats.	*/
	ams_atm_vc_update_thru_and_util_statistics (pdesc_ptr, atm_state_ptr, call_desc_ptr, 
				call_desc_ptr->call_ref, atm_cell_pkptr, per_vc_stat_handles_ptr, do_bgutil);

	/* Set the updated statistics back into the connection handle */
	ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_STAT_HANDLES, per_vc_stat_handles_ptr);
		
	FOUT;
	}


static void
ams_atm_vc_stat_handles_initialize (int call_ref, int source_atm_address, 
	int PRG_ARG_UNUSED (dest_atm_address), Packet* PRG_ARG_UNUSED (atm_cell_pkptr), 
	AtmT_Conn_Stat_Handles* stat_handles_ptr, AtmT_ATM_State* atm_state_ptr,
	AtmT_Connection_Handle conn_handle, Objid module_objid)
	{
	char				stat_rename_str [1024];
	char				source_node_name [OMSC_HNAME_MAX_LEN], dest_node_name [OMSC_HNAME_MAX_LEN], from_to_node_name [512];
	char				pvc_type_name [10];
	Objid				source_node_objid, dest_node_objid;
	AtmT_Conn_Type		connection_type;
	AmsT_Traf_Contract*	traf_contract_ptr = OPC_NIL;
	int					vpi_value, vci_value;
	int					qos_class_index;
	char				*vpi_value_str = OPC_NIL, *vci_value_str = OPC_NIL;
	static const char*	qos_class_name [] = {"CBR", "rt-VBR", "nrt-VBR", "ABR", "UBR"};
	static const char*	pvc_type_array [] = {"PVC", "PVP", "SPVC", "SPVP", "SVC", "VC in PVP"};
	static const char*  dir_array [] = {"-->", "<--"};
	
	/** Register and rename stathandles **/
	FIN (ams_atm_vc_stat_handles_initialize (<args>));

	/* Obtain the connection type */
	ams_atm_conn_param_get (conn_handle, AMSC_CONN_PARAM_CONN_TYPE, &connection_type);
	ams_atm_conn_param_get (conn_handle, AMSC_CONN_PARAM_VPI_VALUE, &vpi_value);
	ams_atm_conn_param_get (conn_handle, AMSC_CONN_PARAM_VCI_VALUE, &vci_value);
	ams_atm_conn_param_get (conn_handle, AMSC_CONN_PARAM_CALLING_PARTY_NODE_OBJID, &source_node_objid);
	ams_atm_conn_param_get (conn_handle, AMSC_CONN_PARAM_CALLED_PARTY_NODE_OBJID, &dest_node_objid);
	ams_atm_conn_param_get (conn_handle, AMSC_CONN_PARAM_TRAF_CONTRACT_PTR, &traf_contract_ptr);
	ams_atm_conn_param_get (conn_handle, AMSC_CONN_PARAM_QOS_CLASS, &qos_class_index);
	
	vpi_value_str = ams_atm_int_value_to_char (vpi_value);
	vci_value_str = ams_atm_int_value_to_char (vci_value);
		
	/* Set the VP/VC indetifiers in the stats based on the */
	/* ingress and egress parameters of the connection	   */
	if ((connection_type == AtmC_Conn_Type_SPVC) || (connection_type == AtmC_Conn_Type_SPVP))
		{
		if (source_atm_address == atm_state_ptr->atm_address)
			{
			/* This is the source of the connection. Use	*/
			/* the ingress parameters of the connection.	*/
			if ((conn_handle->ingress_vpi != -1) || (conn_handle->ingress_vci != -1))
				{
				/* Free the previously allocated memory	*/
				op_prg_mem_free (vpi_value_str);
				op_prg_mem_free (vci_value_str);
				
				if (conn_handle->ingress_vpi != -1)
					vpi_value_str = ams_atm_int_value_to_char (conn_handle->ingress_vpi);
				else
					vpi_value_str = "N/A";

				if (conn_handle->ingress_vci != -1)
					vci_value_str = ams_atm_int_value_to_char (conn_handle->ingress_vci);
				else
					vci_value_str = "N/A";
				}
			}
		else
			{
			/* This is the destination of the connection. 	*/
			/* Use the egress parameters of the connection	*/
			if ((conn_handle->egress_vpi != -1) || (conn_handle->egress_vci != -1))
				{
				/* Free the previously allocated memory	*/
				op_prg_mem_free (vpi_value_str);
				op_prg_mem_free (vci_value_str);
				
				if (conn_handle->egress_vpi != -1)
					vpi_value_str = ams_atm_int_value_to_char (conn_handle->egress_vpi);
				else
					vpi_value_str = "N/A";

				if (conn_handle->egress_vci != -1)
					vci_value_str = ams_atm_int_value_to_char (conn_handle->egress_vci);
				else
					vci_value_str = "N/A";
				}
			}
		}
				
	/* Convert the object ID's to the full node name		*/
	oms_tan_hname_get (source_node_objid, source_node_name);
	oms_tan_hname_get (dest_node_objid, dest_node_name);
			
	/* Convert the names to using underscored instead of dots */
	oms_tan_dotted_hname_to_underscores (source_node_name);
	oms_tan_dotted_hname_to_underscores (dest_node_name);
		
	/********* Prepare strings for renaming load stathandles **********/		
	if (traf_contract_ptr->connection_name != OPC_NIL)
		{
		strcpy (from_to_node_name, traf_contract_ptr->connection_name);			
		}
	else if (source_atm_address == atm_state_ptr->atm_address)
		{
		/* This node is the initiated the PVC. The underscored */
		/* hierarchical name is contained in source_node_name  */
		/* Create a generic string used for annotation			*/
		sprintf (from_to_node_name, "%s %s %s", source_node_name, dir_array [0], dest_node_name);
		}
	else
		{
		/* This node did not initiate this PVC therefore its	*/
		/* undrscored name is contained in dest_node_name.		*/
		sprintf (from_to_node_name, "%s %s %s", dest_node_name, dir_array [0], source_node_name);
		}
	
	switch (connection_type)
		{
		case (AtmC_Conn_Type_PVC):
			{
			strcpy (pvc_type_name, pvc_type_array [0]);
			break;
			}
		case (AtmC_Conn_Type_PVP):
			{
			strcpy (pvc_type_name, pvc_type_array [1]);
			break;
			}
		case (AtmC_Conn_Type_SPVC):
			{
			strcpy (pvc_type_name, pvc_type_array [2]);
			break;
			}
		case (AtmC_Conn_Type_SPVP):
			{
			strcpy (pvc_type_name, pvc_type_array [3]);
			break;
			}
		case (AtmC_Conn_Type_SVC):
			{
			if (vpi_value == AMSC_ATM_DEFAULT_VPI)
				strcpy (pvc_type_name, pvc_type_array [4]);
			else
				strcpy (pvc_type_name, pvc_type_array [5]);
			
			break;
			}
		default:
			break;	
		}
		
	/* Store the new annotation in a string */
	sprintf (stat_rename_str, "[%s (%s / VPI : %s / VCI : %s / Call# : %d)] %s", 
		pvc_type_name, qos_class_name [qos_class_index], vpi_value_str, vci_value_str, 
		call_ref, from_to_node_name);

	/*********** Register and rename load stathandles ************/
	/* Rename the statistic to a more meaningful name		*/
	stat_handles_ptr->load_bits_local_shandle = Oms_Dim_Stat_Reg (module_objid, "ATM VC", "Load (bits)", stat_rename_str, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Annotate (stat_handles_ptr->load_bits_local_shandle, stat_rename_str);
	
	/* Rename the statistic to a more meaningful name		*/
	stat_handles_ptr->load_bps_local_shandle = Oms_Dim_Stat_Reg (module_objid, "ATM VC", "Load (bits/sec)", stat_rename_str, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Annotate (stat_handles_ptr->load_bps_local_shandle, stat_rename_str);
			
	/* Rename the statistic to a more meaningful name		*/
	stat_handles_ptr->load_cells_local_shandle = Oms_Dim_Stat_Reg (module_objid, "ATM VC", "Load (cells)", stat_rename_str, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Annotate (stat_handles_ptr->load_cells_local_shandle, stat_rename_str);
			
	/* Rename the statistic to a more meaningful name		*/
	stat_handles_ptr->load_cps_local_shandle = Oms_Dim_Stat_Reg (module_objid, "ATM VC", "Load (cells/sec)", stat_rename_str, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Annotate (stat_handles_ptr->load_cps_local_shandle, stat_rename_str);
		
	/* Initialize the last throughput and the load update time  */
	stat_handles_ptr->load_last_stat_update_time = 0.0;
	
		
	/****** Prepare strings for throughput and utilization stathandle annotations *****/
	if (traf_contract_ptr->connection_name != OPC_NIL)
		{
		/* If connection names are specified, the new statistic names	*/
		/* are the same as those for ATM VC load statistics.			*/
		}
	else if (source_atm_address == atm_state_ptr->atm_address)
		{
		/* This node is the initiated the PVC. The underscored */
		/* hierarchical name is contained in source_node_name  */
		/* Create a generic string used for annotation			*/
		sprintf (from_to_node_name, "%s %s %s", source_node_name, dir_array [1], dest_node_name);
		}
	else
		{
		/* This node did not initiate this PVC therefore its	*/
		/* undrscored name is contained in dest_node_name.		*/
		sprintf (from_to_node_name, "%s %s %s", dest_node_name, dir_array [1], source_node_name);
		}
	
	/* Store the new annotation in a string */
	sprintf (stat_rename_str, "[%s (%s / VPI : %s / VCI : %s / Call# : %d)] %s", 
		pvc_type_name, qos_class_name [qos_class_index], vpi_value_str, vci_value_str, 
		call_ref, from_to_node_name);

	/************* Perform statistic registrations and annotations for thruput and utilization ********/			
	/* Rename the statistic to a more meaningful name					  */
	stat_handles_ptr->thru_bits_local_shandle = Oms_Dim_Stat_Reg (module_objid, "ATM VC", "Throughput (bits)", stat_rename_str, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Annotate (stat_handles_ptr->thru_bits_local_shandle, stat_rename_str);
		
	/* Rename the statistic to a more meaningful name		*/
	stat_handles_ptr->thru_bps_local_shandle = Oms_Dim_Stat_Reg (module_objid, "ATM VC", "Throughput (bits/sec)", stat_rename_str, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Annotate (stat_handles_ptr->thru_bps_local_shandle, stat_rename_str);
			
	/* Rename the statistic to a more meaningful name		*/
	stat_handles_ptr->thru_cells_local_shandle = Oms_Dim_Stat_Reg (module_objid, "ATM VC", "Throughput (cells)", stat_rename_str, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Annotate (stat_handles_ptr->thru_cells_local_shandle, stat_rename_str);
		
	/* Rename the statistic to a more meaningful name		*/
	stat_handles_ptr->thru_cps_local_shandle = Oms_Dim_Stat_Reg (module_objid, "ATM VC", "Throughput (cells/sec)", stat_rename_str, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Annotate (stat_handles_ptr->thru_cps_local_shandle, stat_rename_str);
		
	/* Rename the statistic to a more meaningful name		*/
	stat_handles_ptr->util_local_shandle = Oms_Dim_Stat_Reg (module_objid, "ATM VC", "Utilization", stat_rename_str, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Annotate (stat_handles_ptr->util_local_shandle, stat_rename_str);
		
	/* Initialize the last throughput and the load update time  */
    stat_handles_ptr->thru_util_last_stat_update_time = 0.0;
	
	/* Increment the dimension index for subsequent connections	*/
	atm_state_ptr->dim_index++;
	
	/* Free the strings allocated	*/
	op_prg_mem_free (vpi_value_str);
	op_prg_mem_free (vci_value_str);

	FOUT;
	}


static void
ams_atm_vc_update_load_statistics (AtmT_ATM_State* atm_state_ptr, 
	int PRG_ARG_UNUSED (call_ref), Packet* atm_cell_pkptr, 
	AtmT_Conn_Stat_Handles* stat_handles_ptr, Boolean do_bgutil)
	{
	int								cell_size;

	/** This function updates the load statistic as a	**/
	/** cell is about to be sent out from this node		**/
	FIN (ams_atm_vc_update_load_statistics ());

	/* Obtain the size of the packet being sent	*/
	cell_size = (int) op_pk_total_size_get (atm_cell_pkptr);

	/* Check to see if we need to allocate background utilization state. */
	if (do_bgutil == OPC_TRUE && 
			stat_handles_ptr->load_bgutil_routed_state_ptr == OPC_NIL)
		{
		/* There is background utilization traffic in this simulation, 	*/
		/* but we know we have not yet seen any background utilization 	*/
		/* traffic yet for this call because the state is		 		*/
		/* OPC_NIL.	Check if this is the first background utilization	*/
		/* tracer packet for this call.									*/
		if (op_pk_encap_flag_is_set (atm_cell_pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX) == OPC_TRUE)
			{
			/* This is contains a background utilization	*/
			/* tracer packet. Allocate the bgtuil state.	*/
			stat_handles_ptr->load_bgutil_routed_state_ptr = oms_bgutil_routed_state_create (
				UNITS_IN_BPS, DO_NOT_SCALE);
			}
		}

	/* Update the load stats.											*/
	/* These statistics take into account background traffic, if any.	*/
	/* The OPC_NIL util_shandle_ptr argument indicates we don't have	*/
	/* a utilization stat to update.									*/
	ams_atm_vc_pk_stats_update (atm_state_ptr, atm_cell_pkptr, cell_size, 
     	        &stat_handles_ptr->load_last_stat_update_time,
				stat_handles_ptr->load_bgutil_routed_state_ptr,
				stat_handles_ptr->load_cells_local_shandle,
				stat_handles_ptr->load_cps_local_shandle,
				stat_handles_ptr->load_bits_local_shandle,
				stat_handles_ptr->load_bps_local_shandle,
				OPC_NIL, stat_handles_ptr->load_allocated_bandwidth);

	FOUT;
	}


static void
ams_atm_vc_update_thru_and_util_statistics (AtmT_Port_Desc* pdesc_ptr, 
	AtmT_ATM_State* atm_state_ptr, AtmT_Call_Desc* call_desc_ptr, 
	int PRG_ARG_UNUSED (call_ref), Packet* atm_cell_pkptr, 
	AtmT_Conn_Stat_Handles* stat_handles_ptr, Boolean do_bgutil)
	{
	int			cell_size;
	double		allocated_bandwidth;

	/** This function updates the throughput and	**/
	/** utilization statistics as a cell is received**/
	FIN (ams_atm_vc_update_thru_and_util_statistics ());

	/* Obtain the size of the packet being received	*/
	cell_size = (int) op_pk_total_size_get (atm_cell_pkptr);

	/******** Perform calculations for routed background traffic *********/
	/* Determine that date rate to use for the util calculation. 		 */
	allocated_bandwidth =
		ams_atm_vc_drate_for_util_determine (pdesc_ptr, call_desc_ptr, atm_state_ptr);
		
	/* Check to see if we need to allocate background utilization state. */
	if (do_bgutil == OPC_TRUE && 
			stat_handles_ptr->thru_util_bgutil_routed_state_ptr == OPC_NIL)
		{
		/* There is background utilization traffic in this simulation, 	*/
		/* but we know we have not yet seen any background utilization 	*/
		/* traffic yet for this call because the state is		 		*/
		/* OPC_NIL.	Check if this is the first background utilization	*/
		/* tracer packet for this call.									*/
		if (op_pk_encap_flag_is_set (atm_cell_pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX) == OPC_TRUE)
			{
			/* This is contains a background utilization	*/
			/* tracer packet. Allocate the bgtuil state.	*/
			stat_handles_ptr->thru_util_bgutil_routed_state_ptr = oms_bgutil_routed_state_create (UNITS_IN_BPS, DO_NOT_SCALE);

			/* At the end of simulation, we backdate background utilization stats. 	*/
			/* We need to know the date rate to use for the util calc.				*/
			/* An alternative approach to storing this in a state variable			*/
			/* would be to search at the end of simulation  via the atm_state call 	*/
			/* list for the call_desc_ptr.											*/
			stat_handles_ptr->thru_allocated_bandwidth = allocated_bandwidth;
			}
		}
	
	/* Update the throughput and utilization stats						*/
	/* These statistics take into account background traffic, if any.	*/
	ams_atm_vc_pk_stats_update (atm_state_ptr, atm_cell_pkptr, cell_size, 
			&stat_handles_ptr->thru_util_last_stat_update_time,
			stat_handles_ptr->thru_util_bgutil_routed_state_ptr,
			stat_handles_ptr->thru_cells_local_shandle,
			stat_handles_ptr->thru_cps_local_shandle,
			stat_handles_ptr->thru_bits_local_shandle,
			stat_handles_ptr->thru_bps_local_shandle,
			stat_handles_ptr->util_local_shandle,
			allocated_bandwidth);

	FOUT;
	}

static void
ams_atm_vc_pk_stats_update (AtmT_ATM_State* atm_state_ptr, Packet* pkptr, double pk_size, 
	double* last_stat_update_time_ptr,	OmsT_Bgutil_Routed_State* bgutil_routed_state_ptr,
	OmsT_Dim_Stat_Handle packet_shandle_ptr, OmsT_Dim_Stat_Handle packet_sec_shandle_ptr,
	OmsT_Dim_Stat_Handle bit_shandle_ptr, OmsT_Dim_Stat_Handle bit_sec_shandle_ptr,
	OmsT_Dim_Stat_Handle util_shandle_ptr, double data_rate)
	{
	double			cell_cnt = 1.0;

	/** Update Per-VC statistics for various parameters like load/thruput/util	**/
	/** Statistics are updated for background traffic and explicit traffic.		**/

	FIN (ams_atm_vc_pk_stats_update (<args>));
	
	/* If ATM is operating in compound cell mode, an application layer	*/
	/* packet is transported without segmenting into smaller cells.		*/
	if (pkptr != OPC_NIL)
		cell_cnt = (double) ams_atm_cell_count_obtain (atm_state_ptr, pkptr);
	
	/* Note that the data rate value is expressed in cells/sec	*/
	/* Convert it into bits/sec. This is the reserved bandwidth	*/
	/* for a given service category.							*/
	data_rate = data_rate * 424.0; 
	
	/* Update statistics for background traffic */	
	if (bgutil_routed_state_ptr != OPC_NIL)
		{
		oms_bgutil_bkg_stats_update (pkptr, last_stat_update_time_ptr,	
			bgutil_routed_state_ptr, packet_shandle_ptr, 
			packet_sec_shandle_ptr,	bit_shandle_ptr, 
			bit_sec_shandle_ptr, util_shandle_ptr, data_rate);
		}

	/* Maintain time at which these statistics were last updated.	*/		
	*last_stat_update_time_ptr = op_sim_time ();

	/* pkptr is OPC_NIL when this proc is called from end_sim */	
	if (pkptr != OPC_NIL)
		{
		/* Update statistics for the explicit packet */
		if (packet_sec_shandle_ptr != OPC_NIL)
			{
			Oms_Dim_Stat_Write (packet_sec_shandle_ptr, cell_cnt);
			Oms_Dim_Stat_Write (packet_sec_shandle_ptr, 0.0);
			}
		
		if (bit_sec_shandle_ptr != OPC_NIL)
			{
			Oms_Dim_Stat_Write (bit_sec_shandle_ptr,  pk_size);
			Oms_Dim_Stat_Write (bit_sec_shandle_ptr,  0.0);		
			}
		
		if (packet_shandle_ptr != OPC_NIL)
			Oms_Dim_Stat_Write (packet_shandle_ptr, cell_cnt);
		
		if (bit_shandle_ptr != OPC_NIL)
			Oms_Dim_Stat_Write (bit_shandle_ptr, pk_size);
		
		if (util_shandle_ptr != OPC_NIL &&	data_rate > 0.0)
			{
			/* We are also updating stats for the utilization.  */
			Oms_Dim_Stat_Write (util_shandle_ptr, (pk_size * 100.0)/ data_rate);
			Oms_Dim_Stat_Write (util_shandle_ptr, 0.0);		
			}
		}
	
	FOUT;
	}


ATMC_EXPORT void
ams_atm_vc_pk_stats_update_endsim (AtmT_ATM_State* atm_state_ptr)
	{
	AtmT_Port_Desc*				pdesc_ptr = OPC_NIL;
	AtmT_VP_Desc*				vp_ptr = OPC_NIL;
	AtmT_VC_Desc*				vc_ptr = OPC_NIL;
	int							port_num, vp_index, vc_index;

	/** This procedure is scheduled for the end of simulation for the 	 **/
	/** purpose of providing a background utilization stat update if 	 **/
	/** needed. This assumes background utilization tracer packets only  **/
	/** traverse PVCs which will always be open at the end of simulation **/
	FIN (ams_atm_vc_pk_stats_update_endsim (<args>));
	
	/* Update the VC statistics on every port	*/
	for (port_num = 0; port_num < atm_state_ptr->port_data.port_count; port_num++)
		{
		pdesc_ptr = &atm_state_ptr->port_data.port_array [port_num];
		
		for (vp_index = 0; vp_index < pdesc_ptr->vp_data.vp_count; vp_index++)
			{
			/* Update the ATM VC statistics on every valid VP	*/
			vp_ptr = &pdesc_ptr->vp_data.vp_array [vp_index];
			
			if (vp_ptr->status == AMSC_VP_FREE)
				continue;
			
			/* Loop through the VCs and display the contents. */
			for (vc_index = 0; vc_index < vp_ptr->vc_count; vc_index++)
				{
				/* Update the ATM VC statistics on every valid VC	*/
				vc_ptr = vp_ptr->vc_array [vc_index];
					
				if (vc_ptr->status == AMSC_VC_FREE)
					continue;

				/* Check if the call is valid	*/
				if (vc_ptr->call_desc_ptr == OPC_NIL)
					continue;

				/* Check if the call is active	*/
				if (vc_ptr->call_desc_ptr->status != AMSC_ATM_CALL_STATUS_ACTIVE)
					continue;

				/* Check if the connection is valid	*/
				if (vc_ptr->connection_handle == OPC_NIL)
					continue;

				/* Update the connection with the background traffic info	*/
				ams_atm_vc_pk_stats_conn_update (atm_state_ptr, vc_ptr->connection_handle);
				}
			}
		}
	
	FOUT;
	}


ATMC_EXPORT void
ams_atm_vc_pk_stats_conn_update (AtmT_ATM_State* atm_state_ptr, AtmT_Connection_Handle atm_connection_handle)
	{
	int							vpi_value;
	AtmT_Conn_Type				connection_type;
	AtmT_Conn_Stat_Handles* 	stat_handles_ptr = OPC_NIL;
	
	/** This procedure is scheduled for updating the ATM VC statistics	**/ 
	/** for a specific connection on a node for the purpose of 			**/
	/** providing a background utilization statistic update if needed. 	**/
	FIN (ams_atm_vc_pk_stats_conn_update (<args>));
	
	/* Obtain the type of connection	*/
	ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_CONN_TYPE, &connection_type);
	ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_VPI_VALUE, &vpi_value);
	
	/* Update the ATM VC statistics for background traffic only for		*/
	/* Soft PVC connections, Hard PVC connections and SVC connections	*/
	if ((connection_type == AtmC_Conn_Type_SPVC) || (connection_type == AtmC_Conn_Type_PVC) ||
		((connection_type == AtmC_Conn_Type_SVC) && (vpi_value == AMSC_ATM_DEFAULT_VPI)))
		{
		/* Obtain pointer to statistic handle from a connection handle */
		ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_STAT_HANDLES, &stat_handles_ptr);
									
		if ((stat_handles_ptr != OPC_NIL) && (stat_handles_ptr->thru_util_bgutil_routed_state_ptr != OPC_NIL))
			{
			/* Update the throughput and utilization stats.						*/
			/* These statistics take into account background traffic, if any.	*/
			/* The OPC_NIL pkptr argument indicates we don't have				*/
			/* a new packet.													*/
			ams_atm_vc_pk_stats_update (atm_state_ptr, OPC_NIL, 0, 
				&stat_handles_ptr->thru_util_last_stat_update_time,
				stat_handles_ptr->thru_util_bgutil_routed_state_ptr,
				stat_handles_ptr->thru_cells_local_shandle,
				stat_handles_ptr->thru_cps_local_shandle,
				stat_handles_ptr->thru_bits_local_shandle,
				stat_handles_ptr->thru_bps_local_shandle,
				stat_handles_ptr->util_local_shandle,
				stat_handles_ptr->thru_allocated_bandwidth);
			}

		if ((stat_handles_ptr != OPC_NIL) && (stat_handles_ptr->load_bgutil_routed_state_ptr != OPC_NIL))
			{
			/* Update the load stats.											*/
			/* These statistics take into account background traffic, if any.	*/
			/* The OPC_NIL pkptr argument indicates we don't have				*/
			/* a new packet.													*/
			/* The OPC_NIL util_shandle_ptr argument indicates we don't have	*/
			/* a utilization stat to update.									*/
			ams_atm_vc_pk_stats_update (atm_state_ptr, OPC_NIL, 0.0, 
				&stat_handles_ptr->load_last_stat_update_time,
				stat_handles_ptr->load_bgutil_routed_state_ptr,
				stat_handles_ptr->load_cells_local_shandle,
				stat_handles_ptr->load_cps_local_shandle,
				stat_handles_ptr->load_bits_local_shandle,
				stat_handles_ptr->load_bps_local_shandle,
				OPC_NIL,stat_handles_ptr->load_allocated_bandwidth);
			}
	
		/* Update the connection handle with new statistics */
		ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_STAT_HANDLES, stat_handles_ptr);
		}
	
	FOUT;
	}


static double
ams_atm_vc_drate_for_util_determine (AtmT_Port_Desc* pdesc_ptr, AtmT_Call_Desc*	call_desc_ptr, 
							AtmT_ATM_State* atm_state_ptr)
	{
	double 				allocated_bandwidth;
	
	/* Determine the date rate to use in the 		*/
	/* utilizatoin caluculation. Utilization		*/
	/* is defined as the ratio of the throughput in	*/
	/* bits/sec to the allocated bandwidth for this	*/
	/* VC. The allocated bandwidth varies based on	*/
	/* QoS class									*/
	FIN (ams_atm_vc_drate_for_util_determine (<args>));
	
	switch (call_desc_ptr->qos_desc.the_class)
		{
		case (AMSC_QOS_CLASS_CBR):
			{
			/* The allocated bandwidth is the PCR	*/
			if (call_desc_ptr->dest_atm_addr == atm_state_ptr->atm_address)
				allocated_bandwidth = call_desc_ptr->traf_contract_ptr->calling_ctd.src_traf_desc.pcr;
			else
				allocated_bandwidth = call_desc_ptr->traf_contract_ptr->called_ctd.src_traf_desc.pcr;
			
			break;
			}
		case (AMSC_QOS_CLASS_RT_VBR):
			{
			/* The allocated bandwidth is the SCR	*/
			if (call_desc_ptr->dest_atm_addr == atm_state_ptr->atm_address)
				allocated_bandwidth = call_desc_ptr->traf_contract_ptr->calling_ctd.src_traf_desc.scr;
			else
				allocated_bandwidth = call_desc_ptr->traf_contract_ptr->called_ctd.src_traf_desc.scr;
			
			break;
			}
		case (AMSC_QOS_CLASS_NRT_VBR):
			{
			/* The allocated bandwidth is the SCR	*/
			if (call_desc_ptr->dest_atm_addr == atm_state_ptr->atm_address)
				allocated_bandwidth = call_desc_ptr->traf_contract_ptr->calling_ctd.src_traf_desc.scr;
			else
				allocated_bandwidth = call_desc_ptr->traf_contract_ptr->called_ctd.src_traf_desc.scr;
			
			break;
			}
		case (AMSC_QOS_CLASS_ABR):
			{
			/* The allocated bandwidth is the MCR	*/
			if (call_desc_ptr->dest_atm_addr == atm_state_ptr->atm_address)
				allocated_bandwidth = call_desc_ptr->traf_contract_ptr->calling_ctd.src_traf_desc.mcr;
			else
				allocated_bandwidth = call_desc_ptr->traf_contract_ptr->called_ctd.src_traf_desc.mcr;
			
			break;
			}
		case (AMSC_QOS_CLASS_UBR):
			{
			/* There is no allocated bandwidth. The	*/
			/* PCR is used as the denominator		*/
			if (call_desc_ptr->dest_atm_addr == atm_state_ptr->atm_address)
				allocated_bandwidth = call_desc_ptr->traf_contract_ptr->calling_ctd.src_traf_desc.pcr;
			else
				allocated_bandwidth = call_desc_ptr->traf_contract_ptr->called_ctd.src_traf_desc.pcr;
			
			break;
			}
		default:
			{
			/* Terminate the simulation				*/
			op_sim_end ("Invalid QoS category for writing utilization statistics", OPC_NIL,
				OPC_NIL, OPC_NIL);
			}
		}

	/* If the allocated bandwidth is zero which is possible in case of	*/
	/* MCR for ABR VC's, then use the link rate as the allocated BW		*/
	/* This will reflect utilization inspite of the fact that the 		*/
	/* the allocation is zero. This would be a situation where a call	*/
	/* is violating the specified traffic contract						*/
	if (allocated_bandwidth == 0.0)
		{
		/* Assign the link rate to the allocated bandwidth	*/
		allocated_bandwidth = pdesc_ptr->total_bandwidth;
		}

	FRET (allocated_bandwidth);
	}


/***** UPC functions *****/

ATMC_EXPORT void
ams_atm_conformance_data_init (AtmT_Conformance_Data* conf_data_ptr,
    AmsT_Traf_Contract* traf_con_ptr, Boolean to_dest)
	{
	double					T, T0;
	double					PCR, PCR0;
	double					SCR, SCR0;
	double					MCR;
	double					MBS, MBS0;
	double					CDV_tolerance;
	double					BT, BT0;

	/** This procedure initializes the conformance data state	**/
	/** for the call.											**/
	FIN (ams_atm_conformance_data_init (conf_data_ptr, traf_con_ptr, to_dest));   
   
	/* Determine which peak cell rate (PCR) and Cell Delay		*/
	/* Variation (CDV) tolerance values to use depending on the	*/
	/* direction.												*/
	if (to_dest == OPC_TRUE)
		{
		/* Use the 'calling' node's pcr specification, 	*/
		/* since this characterizes the traffic to the	*/
		/* destination node.							*/
		PCR = traf_con_ptr->calling_ctd.src_traf_desc.pcr;
		PCR0 = traf_con_ptr->calling_ctd.src_traf_desc.pcr0;
		SCR = traf_con_ptr->calling_ctd.src_traf_desc.scr;
		SCR0 = traf_con_ptr->calling_ctd.src_traf_desc.scr0;
		MCR = traf_con_ptr->calling_ctd.src_traf_desc.mcr;
		MBS = traf_con_ptr->calling_ctd.src_traf_desc.mbs;
		MBS0 = traf_con_ptr->calling_ctd.src_traf_desc.mbs0;
		CDV_tolerance = traf_con_ptr->calling_ctd.cdv_tolerance;
		}
	else
		{
		/* Use the 'called' node's pcr specification, 	*/
		/* since this characterizes the traffic to the	*/
		/* source node.									*/
		PCR = traf_con_ptr->called_ctd.src_traf_desc.pcr;
		PCR0 = traf_con_ptr->called_ctd.src_traf_desc.pcr0;
		SCR = traf_con_ptr->called_ctd.src_traf_desc.scr;
		SCR0 = traf_con_ptr->called_ctd.src_traf_desc.scr0;
		MCR = traf_con_ptr->called_ctd.src_traf_desc.mcr;
		CDV_tolerance = traf_con_ptr->called_ctd.cdv_tolerance;
		MBS = traf_con_ptr->called_ctd.src_traf_desc.mbs;
		MBS0 = traf_con_ptr->called_ctd.src_traf_desc.mbs0;
		}
	
	/* Compute the Peak Emission Interval (T) time 		*/
	/* which is the inverse of the PCR. Keep separate 	*/
	/* paramters for CLP=0 (high priority) traffic and 	*/
	/* CLP=0+1 (aggregate) traffic.						*/
	T = 1.0 / PCR;
	T0 = 1.0 / PCR0;

	/* Initialize the conformance data state values. */
	conf_data_ptr->X = 0.0;
	conf_data_ptr->X0 = 0.0;
	conf_data_ptr->LCT = op_sim_time ();
	conf_data_ptr->LCT0 = conf_data_ptr->LCT;
	conf_data_ptr->Increment = T;
	conf_data_ptr->Increment0 = T0;
	conf_data_ptr->Limit = CDV_tolerance;

	/* Compute the burst tolerance. The equation is	*/
	/* taken from the ATM Forum Traffic Management	*/
	/* Specification Version 4.0					*/
	BT = ((MBS-1) * (1/SCR - 1/PCR));
	BT0 = ((MBS0-1) * (1/SCR0 - 1/PCR0));

	/* Initialize conformance data for SCR. The 	*/
	/* peak emission interval in this case is the	*/
	/* inverse of the SCR.  The limit is the BT.	*/
	conf_data_ptr->X_SCR = 0.0;
	conf_data_ptr->X_SCR0 = 0.0;
	conf_data_ptr->LCT_SCR = op_sim_time ();
	conf_data_ptr->LCT_SCR0 = conf_data_ptr->LCT_SCR;
	conf_data_ptr->Increment_SCR = 1.0 / SCR;
	conf_data_ptr->Increment_SCR0 = 1.0 / SCR0;
	conf_data_ptr->Limit_SCR = BT;
	conf_data_ptr->Limit_SCR0 = BT0;
	FOUT;
	}

ATMC_EXPORT void
ams_atm_pvp_conformance_data_init (AtmT_Conformance_Data* conf_data_ptr,
    AmsT_Traf_Parms* traf_parms_ptr, Boolean to_dest)
	{
	double					T, T0;
	double					PCR, PCR0;
	double					SCR, SCR0;
	double					MCR;
	double					MBS, MBS0;
	double					CDV_tolerance;
	double					BT, BT0;

	/** This procedure initializes the conformance data state	**/
	/** for the call.											**/
	FIN (ams_atm_pvp_conformance_data_init (conf_data_ptr, traf_parms_ptr, to_dest));
	
	/* Determine which peak cell rate (PCR) and Cell Delay		*/
	/* Variation (CDV) tolerance values depending on the		*/
	/* direction.												*/
	if (to_dest == OPC_TRUE)
		{
		/* Use the 'calling' node's pcr specification, 	*/
		/* since this characterizes the traffic to the	*/
		/* destination node.							*/
		PCR = traf_parms_ptr->out_pcr;
		PCR0 = traf_parms_ptr->out_pcr0;
		SCR = traf_parms_ptr->out_scr;
		SCR0 = traf_parms_ptr->out_scr0;
		MCR = traf_parms_ptr->out_mcr;
		MBS = traf_parms_ptr->out_mbs;
		MBS0 = traf_parms_ptr->out_mbs0;
		CDV_tolerance = traf_parms_ptr->cdvt;
		}
	else
		{
		/* Use the 'called' node's pcr specification, 	*/
		/* since this characterizes the traffic to the	*/
		/* source node.									*/
		PCR = traf_parms_ptr->in_pcr;
		PCR0 = traf_parms_ptr->in_pcr0;
		SCR = traf_parms_ptr->in_scr;
		SCR0 = traf_parms_ptr->in_scr0;
		MCR = traf_parms_ptr->in_mcr;
		MBS = traf_parms_ptr->in_mbs;
		MBS0 = traf_parms_ptr->in_mbs0;
		CDV_tolerance = traf_parms_ptr->cdvt;
		}

	/* Compute the Peak Emission Interval (T) time 		*/
	/* is the inverse of the Peak Cell Rate (PCR)		*/
	T = 1.0 / PCR;
	T0 = 1.0 / PCR0;

	/* Initialize the conformance data state values. */
	conf_data_ptr->X = 0.0;
	conf_data_ptr->X0 = 0.0;
	conf_data_ptr->LCT = op_sim_time ();
	conf_data_ptr->LCT0 = conf_data_ptr->LCT;
	conf_data_ptr->Increment = T;
	conf_data_ptr->Increment0 = T0;
	conf_data_ptr->Limit = CDV_tolerance;

	/* Compute the burst tolerance. The equation is	*/
	/* taken from the ATM Forum Traffic Management	*/
	/* Specification Version 4.0					*/
	BT = ((MBS-1) * (1/SCR - 1/PCR));
	BT0 = ((MBS0-1) * (1/SCR0 - 1/PCR0));

	/* Initialize conformance data for VBR 			*/
	/* The peak emission interval in this case is	*/
	/* inverse of the sustainable cell rate (SCR)	*/
	/* The limit is the value of the burst tolerance*/
	conf_data_ptr->X_SCR = 0.0;
	conf_data_ptr->X_SCR0 = 0.0;
	conf_data_ptr->LCT_SCR = op_sim_time ();
	conf_data_ptr->LCT_SCR0 = conf_data_ptr->LCT_SCR;
	conf_data_ptr->Increment_SCR = 1.0 / SCR;
	conf_data_ptr->Increment_SCR0 = 1.0 / SCR0;
	conf_data_ptr->Limit_SCR = BT;
	conf_data_ptr->Limit_SCR0 = BT0;
	FOUT;
	}


ATMC_EXPORT int
ams_atm_vc_gcra (AtmT_VC_Desc* vc_ptr, int PRG_ARG_UNUSED(port), 
	int PRG_ARG_UNUSED(vpi), int PRG_ARG_UNUSED(vci), Boolean clp0_flag)
	{
	double					sim_time;
	double					X_1;
	AtmT_Conformance_Data*	conf_data_ptr;
	int						cell_is_conforming;
	char					msg[150];

	/** This procedure determines if a cell arriving at the current	**/
	/** simulation time conforms to the traffic specification or	**/
	/** not.  OPC_TRUE is returned for conformance, and OPC_FALSE 	**/
	/** is returned for non-conformance. This GCRA is based on a 	**/
	/* continuous-state leaky bucket algorithm.						**/
	FIN (ams_atm_vc_gcra (atm_state_ptr, port, vpi, vci));

	/* Obtain the GCRA data from the call descriptor. Depending	*/	
	/* on the direction of the connection, use the appropriate	*/
	/* conformance data.										*/
	if (vc_ptr->to_dest_dir == OPC_TRUE)
		conf_data_ptr = &vc_ptr->call_desc_ptr->to_dest_conf_data;	
	else
		conf_data_ptr = &vc_ptr->call_desc_ptr->to_src_conf_data;

	/* Obtain the current simulation time. */
	sim_time = op_sim_time ();

	/* Compute the conformance.  Use CLP=0 parameters for CLP=0 cells 	*/
	/* and aggregate CLP=0+1 parameters for CLP=1 cells.  Update both	*/
	/* sets of parameters after a CLP=0 cell but only the CLP=0+1		*/
	/* parameters after a CLP=1 cell.									*/
	
	/* Compute the auxillary variable value: X_1 = X - (time - LCT) 	*/
	if (clp0_flag == OPC_TRUE)	   
		X_1 = conf_data_ptr->X0 - (sim_time - conf_data_ptr->LCT0);
	else
		X_1 = conf_data_ptr->X - (sim_time - conf_data_ptr->LCT);
	
	/* If the auxillary variable value is less than 0: X_1 < 0 or	*/
	/* less than the limit: X_1 < L, then the cell is conforming.	*/
	if (X_1 < 0.0)
		{
		if (LTRACE_UPC)
			op_prg_odb_print_major ("ams_atm_vc_gcra: X_1 < 0. Cell IS conforming", OPC_NIL);
		
		if (clp0_flag == OPC_TRUE) 
			{
			/* Recompute both sets of conformance values for the next cell */
			conf_data_ptr->X0 = conf_data_ptr->Increment0;
			conf_data_ptr->LCT0 = sim_time;
			conf_data_ptr->X = conf_data_ptr->Increment;
			conf_data_ptr->LCT = sim_time;
			cell_is_conforming = AMSC_ATM_CONFORM_TRUE;
			}
		else
			{
			/* Recompute only the aggregate CLP=0+1 conformance values 		*/
			conf_data_ptr->X = conf_data_ptr->Increment;
			conf_data_ptr->LCT = sim_time;
			cell_is_conforming = AMSC_ATM_CONFORM_TRUE;
			}
		}
	else if (X_1 < conf_data_ptr->Limit)
		{
		if (LTRACE_UPC)
			op_prg_odb_print_major ("ams_atm_vc_gcra: X_1 < Limit. Cell IS conforming", OPC_NIL);
		
		/* The cell is conforming. */
		if (clp0_flag == OPC_TRUE)
			{
			/* Recompute both sets of conformance values for the next cell */
			conf_data_ptr->X0 = X_1 + conf_data_ptr->Increment0;
			conf_data_ptr->LCT0 = sim_time;
			conf_data_ptr->X = X_1 + conf_data_ptr->Increment;
			conf_data_ptr->LCT = sim_time;
			cell_is_conforming = AMSC_ATM_CONFORM_TRUE;
			}
		else
			{
			/* Recompute only the aggregate CLP=0+1 conformance values 		*/
			conf_data_ptr->X = X_1 + conf_data_ptr->Increment;
			conf_data_ptr->LCT = sim_time;
			cell_is_conforming = AMSC_ATM_CONFORM_TRUE;
			}
		}
	else
		{
		/* The cell is not conforming.  The conformance state	*/
		/* values remain the same.								*/
		cell_is_conforming = AMSC_ATM_CONFORM_FALSE;
		
		if (LTRACE_UPC)
			{
			sprintf (msg, "ams_atm_vc_gcra: X_1 (%f) > Limit (%f). Cell is NOT conforming", X_1, conf_data_ptr->Limit); 
			op_prg_odb_print_major (msg, OPC_NIL);
			}
		}
	FRET (cell_is_conforming);
	}


ATMC_EXPORT int
ams_atm_vc_gcra_scr (AtmT_VC_Desc* vc_ptr, int PRG_ARG_UNUSED(port), 
	int PRG_ARG_UNUSED(vpi), int PRG_ARG_UNUSED(vci), Boolean clp0_flag) 
	{
	double					sim_time;
	double					X_1;
	AtmT_Conformance_Data*	conf_data_ptr;
	int						cell_is_conforming;
	char				    msg[150];

	/** This procedure determines if a cell arriving at the current	**/
	/** simulation time conforms to the SCR specification or not.	**/
	/** OPC_TRUE is returned for conformance, and OPC_FALSE is		**/
	/** returned for non-conformance. This GCRA is based on a 		**/
	/* continuous-state leaky bucket algorithm.						**/
	FIN (ams_atm_vc_gcra_scr (atm_state_ptr, port, vpi, vci, clp0_flag));

	/* Obtain the GCRA data from the call descriptor. Depending on 	*/
	/* the direction of the connection, use the	appropriate		 	*/
	/* conformance data.											*/
	if (vc_ptr->to_dest_dir == OPC_TRUE)
		conf_data_ptr = &vc_ptr->call_desc_ptr->to_dest_conf_data;
	else
		conf_data_ptr = &vc_ptr->call_desc_ptr->to_src_conf_data;

	/* Obtain the current simulation time. */
	sim_time = op_sim_time ();

	/* Compute the conformance.  Use CLP=0 parameters for CLP=0 cells 	*/
	/* and aggregate CLP=0+1 parameters for CLP=1 cells.  Update both	*/
	/* sets of parameters after a CLP=0 cell but only the CLP=0+1		*/
	/* parameters after a CLP=1 cell.									*/
	
	/* Compute the auxillary variable value: X_1 = X - (time - LCT) 	*/
	if (clp0_flag == OPC_TRUE)	   
		X_1 = conf_data_ptr->X_SCR0 - (sim_time - conf_data_ptr->LCT_SCR0);
	else
		X_1 = conf_data_ptr->X_SCR - (sim_time - conf_data_ptr->LCT_SCR);
	
	/* If the auxillary variable value is less than 0: X_1 < 0 or	*/
	/* less than the limit: X_1 < L, then the cell is conforming.	*/
	if (X_1 < 0.0)
		{
		if (LTRACE_UPC)
			op_prg_odb_print_major ("ams_atm_vc_gcra_SCR: X_1 < 0. Cell IS conforming", OPC_NIL);		
		
		/* The cell is conforming	*/
		if (clp0_flag == OPC_TRUE) 
			{
			/* Recompute both sets of conformance values for the next cell */
			conf_data_ptr->X_SCR0 = conf_data_ptr->Increment_SCR0;
			conf_data_ptr->LCT_SCR0 = sim_time;
			conf_data_ptr->X_SCR = conf_data_ptr->Increment_SCR;
			conf_data_ptr->LCT_SCR = sim_time;
			cell_is_conforming = AMSC_ATM_CONFORM_TRUE;
			}
		else
			{
			/* Recompute only the aggregate CLP=0+1 conformance values 		*/
			conf_data_ptr->X_SCR = conf_data_ptr->Increment_SCR;
			conf_data_ptr->LCT_SCR = sim_time;
			cell_is_conforming = AMSC_ATM_CONFORM_TRUE;
			}
		}
	else if (((clp0_flag == OPC_TRUE) && (X_1 < conf_data_ptr->Limit_SCR0)) ||
			((clp0_flag == OPC_FALSE) && (X_1 < conf_data_ptr->Limit_SCR)))
		{
		/* The cell is conforming. */
		if (LTRACE_UPC)
			op_prg_odb_print_major ("ms_atm_vc_gcra_SCR: X_1 < Limit. Cell IS conforming", OPC_NIL);
		
		if (clp0_flag == OPC_TRUE)
			{
			/* Recompute both sets of conformance values for the next cell */
			conf_data_ptr->X_SCR0 = X_1 + conf_data_ptr->Increment_SCR0;
			conf_data_ptr->LCT_SCR0 = sim_time;
			conf_data_ptr->X_SCR = X_1 + conf_data_ptr->Increment_SCR;
			conf_data_ptr->LCT_SCR = sim_time;
			cell_is_conforming = AMSC_ATM_CONFORM_TRUE;
			}
		else
			{
			/* Recompute only the aggregate CLP=0+1 conformance values 		*/
			conf_data_ptr->X_SCR = X_1 + conf_data_ptr->Increment_SCR;
			conf_data_ptr->LCT_SCR = sim_time;
			cell_is_conforming = AMSC_ATM_CONFORM_TRUE;
			}
		}
	else
		{
		/* The cell is not conforming.  The conformance state	*/
		/* values remain the same.								*/
		cell_is_conforming = AMSC_ATM_CONFORM_FALSE;
		
		if (LTRACE_UPC)
			{
			if (clp0_flag == OPC_TRUE)
				sprintf (msg, "ams_atm_vc_gcra_SCR: X_1 (%f) > Limit (%f). CLP0 cell is NOT conforming", 
					X_1, conf_data_ptr->Limit_SCR0); 
			else
				sprintf (msg, "ams_atm_vc_gcra_SCR: X_1 (%f) > Limit (%f). CLP1 cell is NOT conforming", 
					X_1, conf_data_ptr->Limit_SCR); 
			op_prg_odb_print_major (msg, OPC_NIL);
			}
		}
	FRET (cell_is_conforming);
	}

ATMC_EXPORT int
ams_atm_upc (AtmT_VC_Desc* vc_ptr, Packet* atm_cell_pkptr, int port,
    int vpi, int vci, AtmT_UPC_Config* upc_ptr)
	{
	int				clp_value;
	int				upc_status;
	Boolean			clp0_flag = OPC_FALSE;
	int				upc_scheme;
	int				upc_action = AtmT_UPC_Action_None;
	AtmT_Cell_Header_Fields*	atm_cell_fd_ptr;
	
	/** This procedure executes the Usage Parameter Control	functions 	**/
	/** on the cell. UPC is performed on VC-switched cells only.  UPC	**/
	/** schemes and actions are based on ATM Forum Traffic Mgmt v4.	    **/
	/** Some schemes use the same buckets but have different actions,	**/
	/** unless the action has been otherwise set by the user.  Note		**/
	/** that this function is not responsible for updating statistics.	**/
	FIN (ams_atm_upc (atm_state_ptr, atm_cell_pkptr, port, vpi, vci));

	/* Determine which UPC scheme to use */
	upc_scheme = upc_ptr->upc_scheme;
	
	/* Obtain the Cell Loss Priority (CLP) bit value */												
		op_pk_nfd_access (atm_cell_pkptr, "header fields", &atm_cell_fd_ptr);
		clp_value = atm_cell_fd_ptr->CLP;
	
	/* Determine if the cell is conforming. In the schemes that use two	*/
	/* leaky buckets, a non-conforming cell that is TAGGED as the UPC	*/
	/* action is also passed on to the second leaky bucket.				*/
	switch (upc_scheme)
		{
		case AtmT_UPC_Scheme_CBR:
		case AtmT_UPC_Scheme_ABR:
		case AtmT_UPC_Scheme_UBR1:
			{
			/* CBR,ABR, and UBR1 use one leaky bucket to assess the conformance of the 	*/
			/* aggregate cells to the PCR.  											*/
			if (ams_atm_vc_gcra (vc_ptr, port, vpi, vci, clp0_flag) == AMSC_ATM_CONFORM_FALSE) 
				upc_action = upc_ptr->upc_action_bucket1;
			break;
			}
		case AtmT_UPC_Scheme_CBR0:
		case AtmT_UPC_Scheme_CBR0TAG:
			{
			/* CBR0 and CBR0TAG use the first leaky bucket to assess the conformance	*/ 
			/* of the CLP_HIGH cells to SCR and the second leaky bucket to assess the 	*/
			/* conformance of the aggregate cells to PCR.  								*/
			if (clp_value == AMSC_ATM_CLP_HIGH) 
				{
				clp0_flag = OPC_TRUE;
				if (ams_atm_vc_gcra_scr (vc_ptr, port, vpi, vci, clp0_flag) == AMSC_ATM_CONFORM_FALSE)
					{
					upc_action = upc_ptr->upc_action_bucket1;
					if (upc_action == AtmT_UPC_Action_Discard)
						break;
					}
				}
			if (ams_atm_vc_gcra (vc_ptr, port, vpi, vci, clp0_flag) == AMSC_ATM_CONFORM_FALSE)
				upc_action = upc_ptr->upc_action_bucket2;
			break;
			}
		case AtmT_UPC_Scheme_VBR1:
			{
			/* VBR1 uses the first leaky bucket to assess the conformance to PCR of the	*/
			/* aggreagate cells and the second leaky bucket to assess the conformance	*/
			/* to SCR of the aggregate cells.											*/
			if (ams_atm_vc_gcra (vc_ptr, port, vpi, vci, clp0_flag) == AMSC_ATM_CONFORM_FALSE)
				{
				upc_action = upc_ptr->upc_action_bucket1;
				if (upc_action == AtmT_UPC_Action_Discard)
						break;
				}
			if (ams_atm_vc_gcra_scr (vc_ptr, port, vpi, vci, clp0_flag) == AMSC_ATM_CONFORM_FALSE)
				upc_action = upc_ptr->upc_action_bucket2;
			break;
			}
	    case AtmT_UPC_Scheme_VBR2:
		case AtmT_UPC_Scheme_VBR3:
			{
			/* VBR2 and VBR3 differ from VBR1 in that the second leaky bucket assesses 	*/
			/* conformance to SCR of the CLP_HIGH cells.								*/
			if (ams_atm_vc_gcra (vc_ptr, port, vpi, vci, clp0_flag) == AMSC_ATM_CONFORM_FALSE)
				{				
				upc_action = upc_ptr->upc_action_bucket1;
				if (upc_action == AtmT_UPC_Action_Discard)
						break;
				}
			if (clp_value == AMSC_ATM_CLP_HIGH)
				{
				clp0_flag = OPC_TRUE;
				if (ams_atm_vc_gcra_scr (vc_ptr, port, vpi, vci, clp0_flag) == AMSC_ATM_CONFORM_FALSE)
					upc_action = upc_ptr->upc_action_bucket2;
				}
			break;
			}
		default:
			break;
		}

	/* If the cell is conforming, return SUCCESS. */
	if (upc_action == AtmT_UPC_Action_None)
		upc_status = AMSC_ATM_UPC_ACCEPTED;
	else
		{
		/* Perform UPC action. */
		if (upc_action == AtmT_UPC_Action_Tag)
			{
			atm_cell_fd_ptr->CLP = AMSC_ATM_CLP_LOW;
			upc_status = AMSC_ATM_UPC_TAGGED;
			if (LTRACE_UPC)
				op_prg_odb_print_major ("Cell TAGGED", OPC_NIL);
			}
		if (upc_action == AtmT_UPC_Action_Discard)
			upc_status = AMSC_ATM_UPC_DISCARDED;
			/* gliu -- no comment for cell DISCARDED here because already exists in atm_trans:data cell */
		}

	FRET (upc_status);
	}


/***** Compound cell support procedures *****/

ATMC_EXPORT int
ams_atm_cell_count_obtain (AtmT_ATM_State* atm_state_ptr, Packet* atm_cell_pkptr)
	{
	int					cell_count;
	/** Determine how many cells are represented.  In the 'simple cell'		**/
	/** mode, one cell is exactly one cell.  In the 'compound cell' mode,	**/
	/** one cell may represent many cells.									**/
	FIN (ams_atm_cell_count_obtain (atm_state_ptr, atm_cell_pkptr));


	/* Determine if the simulation is in 'simple cell' or 'compound cell'	*/
	/* mode.																*/
	if (atm_state_ptr->compound_cell_is_enabled == OPC_FALSE)
		{
		/* This is the 'simple cell' mode. */
		cell_count = 1;
		}
	else
		{
		/* This is the 'compound cell' mode.  Infer the cell count from	the	*/
		/* total size of the cell.											*/
		cell_count = (int) op_pk_total_size_get (atm_cell_pkptr) / AMSC_ATM_CELL_SIZE;
		}
	
	FRET (cell_count);
	}


/***** Diagnostic procedures. *****/

static void
ams_atm_error (const char * msg0, const char * msg1, const char * msg2)
	{
	/** Print an error message and exit the simulation. **/
	FIN (ams_atm_error (msg0, msg1, msg2));

	op_sim_end ("Error in ATM support code (ams_atm_support_v3.ex.c):",
		msg0, msg1, msg2);

	FOUT;
	}


static void
ams_atm_warn (const char * msg0, const char * msg1, const char * msg2)
	{
	/** Print a warning message and exit the simulation. **/
	FIN (ams_atm_warn (msg0, msg1, msg2));

	op_prg_odb_print_major (
		"Warning from ATM support code (ams_atm_support_v3.ex.c):",
		msg0, msg1, msg2, OPC_NIL);

	FOUT;
	}


/******* Procedures for passing AAL parameters information *************/
/******* with the ATM call SETUP message.				   *************/

ATMC_EXPORT AtmT_AAL_Params*
ams_atm_aal_params_struct_create (Ici* aal_params_iciptr, int AAL_type)
	{
	AtmT_AAL_Params*	aal_params_struct_ptr;

	/** This procedure takes the information passed through		**/
	/** the aal parameter Ici and stores them as elements of	**/
	/** aal params data structure and returns a pointer to		**/
	/** the data structure to be passed along within packets	**/
	FIN (ams_atm_aal_params_struct_create (aal_params_iciptr, AAL_type));

	/* Create a aal_params data structure					*/
	aal_params_struct_ptr =  (AtmT_AAL_Params*) op_prg_mem_alloc (sizeof (AtmT_AAL_Params));

	/* Initialize all the contents of the data structure	*/
	aal_params_struct_ptr->AAL1_Traffic_Subtype			= AMSC_AAL1_TRAF_SUBTYPE_NULL;
	aal_params_struct_ptr->AAL1_Constant_Bit_Rate		= AMSC_AAL1_CBR_ZERO;
	aal_params_struct_ptr->AAL1_Partial_Fill_Size		= AMSC_AAL1_PFC_PS_FULL;
	aal_params_struct_ptr->AAL1_Structured_Data_Size	= AMSC_AAL1_SDT_DISABLED;
	aal_params_struct_ptr->AAL1_FEC_Enable				= AMSC_AAL1_FEC_DISABLED;
	aal_params_struct_ptr->AAL2_Peak_Cell_Rate			= AMSC_AAL2_PCR_ZERO;
	aal_params_struct_ptr->AAL34_MID_Range				= AMSC_AAL34_MID_RANGE_ZERO;

	/* Copy the contents of the Ici into the created data	*/
	/* structure. The contents of the Ici may be different	*/
	/* depending on the AAL type so check for the AAL type	*/
	/* before looking for the contents.						*/
	switch (AAL_type)
		{
		case AMSC_AAL_1:
			{
			op_ici_attr_get (aal_params_iciptr, "subtype",			&(aal_params_struct_ptr->AAL1_Traffic_Subtype));
			op_ici_attr_get (aal_params_iciptr, "CBR rate",			&(aal_params_struct_ptr->AAL1_Constant_Bit_Rate));
			op_ici_attr_get (aal_params_iciptr, "PFC payload size", &(aal_params_struct_ptr->AAL1_Partial_Fill_Size));
			op_ici_attr_get (aal_params_iciptr, "SDT block size",	&(aal_params_struct_ptr->AAL1_Structured_Data_Size));
			op_ici_attr_get (aal_params_iciptr, "FEC enable",		&(aal_params_struct_ptr->AAL1_FEC_Enable));

			/* Note: One call supports only one AAL type. Do not	 */
			/* parse for the parameters of the other AAL types as	 */
			/* the Ici would not contain them.						 */
			break;
			}

		case AMSC_AAL_2:
			{
			op_ici_attr_get (aal_params_iciptr, "max bit rate", 
						&(aal_params_struct_ptr->AAL2_Peak_Cell_Rate));
			break;
			}

		case AMSC_AAL_34:
			{
			op_ici_attr_get (aal_params_iciptr, "MID range", 
					&(aal_params_struct_ptr->AAL34_MID_Range));
			break;
			}
	
		case AMSC_AAL_5:
			{
			/** AAL 5 does not have any parameters to carry in an Ici **/ 
			break;
			}
	
		default:
			break;
		}

	 /* Return a pointer to the AAL parameter data structure */
	 FRET (aal_params_struct_ptr);
	}
	

ATMC_EXPORT Ici*
ams_atm_aal_params_ici_create (AtmT_AAL_Params* aal_params_struct_ptr, int AAL_type)
	{
	Ici*				aal_params_iciptr;

	/** This procedure takes the information passed through	**/
	/** the AAL parameter data structure and stores them as **/
	/** elements of aal params Ici and returns a pointer to **/
	/** the Ici to be passed with the interrupt (from ATM	**/
	/**	to AAL)												**/
	FIN (ams_atm_aal_params_ici_create (aal_params_struct_ptr, AAL_type));

	/* Copy the contents of the AAL parameters data struct	*/
	/* into the created Ici.								*/
	/* The type of the Ici to be created may be different	*/
	/* depending on the AAL type, so check for the AAL type	*/
	/* before creating the Ici.								*/
	switch (AAL_type)
		{
		case AMSC_AAL_1:
			{
			/*	Create the IC and set its fields.			*/
			aal_params_iciptr = op_ici_create (AMSC_AAL1_PARAM_ICI_FMT);

			op_ici_attr_set (aal_params_iciptr, "subtype", 
							 aal_params_struct_ptr->AAL1_Traffic_Subtype);
			op_ici_attr_set (aal_params_iciptr, "CBR rate",
							 aal_params_struct_ptr->AAL1_Constant_Bit_Rate);
			op_ici_attr_set (aal_params_iciptr, "PFC payload size", 
							 aal_params_struct_ptr->AAL1_Partial_Fill_Size);
			op_ici_attr_set (aal_params_iciptr, "SDT block size",	
							 aal_params_struct_ptr->AAL1_Structured_Data_Size);
			op_ici_attr_set (aal_params_iciptr, "FEC enable",	
							 aal_params_struct_ptr->AAL1_FEC_Enable);

			/* Note: One call supports only one AAL type. Do not	*/
			/* parse for the parameters of the other AAL types as	*/
			/* the AAL parameters structure would not contain valid	*/
			/* data.												*/
			break;
			}

		case AMSC_AAL_2:
			{
			/*	Create the IC and set its fields.			*/
			aal_params_iciptr = op_ici_create (AMSC_AAL2_PARAM_ICI_FMT);
			op_ici_attr_set (aal_params_iciptr, "max bit rate", 
								aal_params_struct_ptr->AAL2_Peak_Cell_Rate);
			break;
			}

		case AMSC_AAL_34:
			{
			/*	Create the IC and set its fields.			*/
			aal_params_iciptr = op_ici_create (AMSC_AAL34_PARAM_ICI_FMT);
			op_ici_attr_set (aal_params_iciptr, "MID range", aal_params_struct_ptr->AAL34_MID_Range);
			break;
			}

		case AMSC_AAL_5:
			{
			/* AAL 5 does not have any parameters to carry in an Ici */ 
			aal_params_iciptr = OPC_NIL;
			break;
			}
		
		default:
            {
            aal_params_iciptr = OPC_NIL;
            }
		}

		
	/* Return a pointer to the AAL parameter Ici            */
	FRET (aal_params_iciptr);	
	}


/***** Procedures to determine the cell rate and packet size for AAL1 ****/
ATMC_EXPORT AtmT_AAL1_Mode
ams_atm_aal1_proc_mode_determine (int sdt_block_size, int pfc_payload_size, int fec_enable)
	{
	AtmT_AAL1_Mode		aal1_mode = AtmT_AAL1_Default;
	
	/** This function determines the AAL1 processing mode	**/
	FIN (ams_atm_aal1_proc_mode_determine (<args>));
	

	if (sdt_block_size != AMSC_AAL1_SDT_DISABLED)
		{
		aal1_mode = AtmT_AAL1_SDT_Mode;
		}
	
	if (pfc_payload_size != AMSC_AAL1_PFC_PS_FULL)
		{
		aal1_mode = AtmT_AAL1_PFC_Mode;
		}
	
	if (fec_enable == 1)
		{
		aal1_mode = AtmT_AAL1_FEC_Mode;
		}
	
	FRET (aal1_mode);
	}


ATMC_EXPORT double
ams_atm_aal1_cell_interarrival_time_determine (double CBR_rate, int SDT_block_size, 
										int PFC_payload_size, AtmT_AAL1_Mode aal1_mode,
										double* init_traf_gen_offset, double* cell_rate)
	{
	double			aal_sdu_rate;
	double			sar_sdu_interval;
	double			self_gen_interval;
	double			fb_fill_interval;
	
	/** This function determines the packet interarrival time	**/
	/** between the application level packets for AAL1. It also	**/
	/** returns the start time offset for traffic generation	**/
	FIN (ams_atm_aal1_cell_interarrival_time_determine (<args>));
	
	if (aal1_mode == AtmT_AAL1_SDT_Mode)
		aal_sdu_rate = CBR_rate/(SDT_block_size * 8.0);
	else
		aal_sdu_rate = CBR_rate/8.0;
	
	switch (aal1_mode)
		{
		case (AtmT_AAL1_PFC_Mode):
			{
			/* This case covers the AAL-1 Partially-Filled Cells	*/
			/* processing mode: a reduced-size SAR_SDU, unstruct-	*/
			/* ured data, and no FEC computation latency.			*/

			/* Compute the interval required to generate a SAR_SDU	*/
			/* based on the rate of AAL_SDU byte traffic, and the	*/
			/* reduced SAR payload size.							*/
			sar_sdu_interval = PFC_payload_size/aal_sdu_rate;

			/* The self-generation interval is simply the time it	*/
			/* takes to generate a SAR_SDU.							*/
			self_gen_interval = sar_sdu_interval;
			
			/* Compute the self-generation offset based on the		*/
			/* initial circuit setup delay, and one SAR_SDU interval*/
			/* for the composition of the first SAR_SDU.			*/
			*init_traf_gen_offset = AMSC_AAL1_CIRCUIT_SETUP_DELAY + sar_sdu_interval;
			
			/* The cell rate is the inverse of the SAR_SDU interval	*/
			*cell_rate = 1.0 / sar_sdu_interval;
			
			break;
			}
		
		case (AtmT_AAL1_SDT_Mode):
			{
			/* This case covers the AAL-1 Structured Data Transfer	*/
			/* processing mode: dual alternating SAR_PDU packets	*/
			/* which the data structure straddles, and no FEC		*/
			/* computation latency.									*/

			/* In order for Structured Data to adhere to the CBR	*/
			/* commitment, cells must be generated at regular		*/
			/* intervals, whether or not the Structured Data		*/
			/* arrives.  Thus the SDT Mode also operates a self-	*/
			/* generation interrupt chain.  In this case, the self-	*/
			/* generation clock is based on the expected/committed	*/
			/* arrival rate of AAL_SDU's.  However, two cells are	*/
			/* created for each AAL_SDU;  these cells are created	*/
			/* together at a single self-generation interrupt.		*/
			self_gen_interval = 1.0/aal_sdu_rate;
			
			/* Compute the self-generation offset based on the		*/
			/* initial circuit setup delay, and one self-generation	*/
			/* interval for the processing of the first AAL_SDU.	*/
			*init_traf_gen_offset = AMSC_AAL1_CIRCUIT_SETUP_DELAY + self_gen_interval;
			
			/* The cell rate is twice the AAL_SDU rate, since two	*/
			/* cells are generated for each AAL_SDU.				*/
			*cell_rate = 2 * aal_sdu_rate;
			
			break;
			}
			
		case (AtmT_AAL1_FEC_Mode):
			{
			/* This case covers the AAL-1 Forward Error Correction	*/
			/* (FEC) processing mode: a fully-filled SAR_SDU,		*/
			/* unstructured data, and the FEC computation latency.	*/

			/* How the FEC processing is specifically achieved is	*/
			/* not essential to characterising this mode, since the	*/
			/* explicit modeling of the FEC buffer mechanics (fill-	*/
			/* in, FEC compute, and read-out) are not inherently	*/
			/* interesting to most simulation studies.  However,	*/
			/* the timing issues (rates and latencies) are of		*/
			/* modeling interest.									*/

			/* In order for this processing mode to be stable in	*/
			/* terms of "real-world" buffer usage, the outgoing		*/
			/* rate of SAR_SDU's must at least be matched to the	*/
			/* incoming rate of AAL_SDU's (as in the standard		*/
			/* processing mode).  However, the insertion of FEC		*/
			/* codes into the outgoing data stream requires that	*/
			/* the outgoing rate of SAR_SDU's be slightly faster	*/
			/* to keep up with the incoming rate of AAL_SDU's.		*/

			/* Compute the interval required to fill-in the part of	*/
			/* the FEC buffer containing traffic data, based on the	*/
			/* AAL_SDU arrival rate (the computed quantity is in	*/
			/* units of sec/buffer).								*/
			fb_fill_interval = (AMSC_AAL1_FEC_BUFFER_COLUMNS * AMSC_AAL1_FEC_BUFFER_ROWS)/aal_sdu_rate;

			/* The buffer read-out interval must match the buffer	*/
			/* fill-in interval.  Compute the interval required to	*/
			/* read-out a single SAR_SDU based on the overall		*/
			/* fill-in interval, and the full number of buffer		*/
			/* columns (including 4 columns for FEC codes, this		*/
			/* quantity is in units of SAR_SDU's/buffer).			*/
			sar_sdu_interval = fb_fill_interval/(AMSC_AAL1_FEC_BUFFER_COLUMNS + 4);
			
			/* The self-generation interval is simply the time it	*/
			/* takes to read-out a single SAR_SDU.					*/
			self_gen_interval = sar_sdu_interval;
			
			/* The FEC Mode has a large initial latency due to the	*/
			/* buffer filling process.  This latency interval needs	*/
			/* to be modeled in detail to accurately predict the	*/
			/* impact of the FEC Mode.  The computation of latency	*/
			/* is based on the following operation assumptions:		*/
			/* (a) FEC is performed using a double-buffer, so that	*/
			/* in the steady-state SAR_SDU's are being read out of	*/
			/* one FEC buffer while AAL_SDU's are being filled into	*/
			/* a second FEC buffer -- this keeps FEC latency		*/
			/* fixed over the life of an AAL1 connection, rather	*/
			/* than a quantity that increments after every FEC		*/
			/* buffer is processed;  (b) FEC computation on one row	*/
			/* of the buffer is done in parallel with the filling	*/
			/* in of the next row of the buffer -- this limits the	*/
			/* latency contribution of FEC computation to the last	*/
			/* row of the FEC buffer.  Thus the latency interval	*/
			/* is computed as the time it takes to fill in all of	*/
			/* rows in the FEC buffer at the AAL_SDU arrival rate),	*/
			/* in addition to the time it takes to compute the		*/
			/* FEC on the last row of the buffer (SAR_SDU read-out	*/
			/* delay is considered negligible).  The initial		*/
			/* circuit setup delay must also be added into the self	*/
			/* generation offset interval.							*/
			*init_traf_gen_offset = AMSC_AAL1_CIRCUIT_SETUP_DELAY + fb_fill_interval +
									AMSC_AAL1_FEC_ROW_COMPUTE_DELAY;
			
			/* The cell rate is the inverse of the SAR_SDU interval	*/
			*cell_rate = 1.0 / sar_sdu_interval;
			
			break;
			}
			
		default:
			{
			/* This case covers the "normal" AAL-1 processing mode:	*/
			/* a fully-filled SAR_SDU, unstructured data, and no	*/
			/* FEC computation latency.								*/

			/* Compute the interval required to generate a SAR_SDU	*/
			/* based on the rate of AAL_SDU byte traffic, and the	*/
			/* full SAR payload size.								*/
			sar_sdu_interval = /*AMSC_AAL1_SAR_SDU_SIZE_UDT */ 47.0/aal_sdu_rate;

			/* The self-generation interval is simply the time it	*/
			/* takes to generate a SAR_SDU.							*/
			self_gen_interval = sar_sdu_interval;
			
			/* Compute the self-generation offset based on the		*/
			/* initial circuit setup delay, and one SAR_SDU			*/
			/* interval for the composition of the first SAR_SDU.	*/
			*init_traf_gen_offset = AMSC_AAL1_CIRCUIT_SETUP_DELAY + sar_sdu_interval;
			
			/* The cell rate is the inverse of the SAR_SDU interval	*/
			*cell_rate = 1.0 / sar_sdu_interval;
			
			break;
			}
		}
	
	FRET (self_gen_interval);
	}


ATMC_EXPORT int
ams_atm_aal1_pkt_size_determine (int SDT_block_size, int PFC_payload_size, 
									AtmT_AAL1_Mode aal1_mode)
	{
	int		payload_bits;
	
	/** This function determines the packet size	**/
	/** for an AAL1 connection based on the mode	**/
	FIN (ams_atm_aal1_pkt_size_determine (<args>));
	
	/* Set the size of the dummy SAR_SDU to match the expected	*/
	/* payload size, based on any special processing modes in	*/
	/* in effect.  Note that the number of payload bits in the	*/
	/* SDT Mode case may exceed the total payload capacity of a	*/
	/* single AAL1 SAR_PDU (384 bits), but the excess amount	*/
	/* of data is conceptually transmitted in the initial		*/
	/* P-format SAR_PDU.										*/
	switch (aal1_mode)
		{
	   	case (AtmT_AAL1_PFC_Mode):
			{
			payload_bits = PFC_payload_size * 8;
			
			break;
			}
		
		case (AtmT_AAL1_SDT_Mode):
			{
			payload_bits = SDT_block_size * 8;
			
			break;
			}
		
		default:
			{
			payload_bits = AMSC_AAL1_SAR_SDU_SIZE_UDT * 8;
			
			break;
			}
		}
	
	FRET (payload_bits);
	}

/***** Procedure used to determine precedence order of the next node *****/

ATMC_EXPORT int 
ams_atm_next_node_order_get (AtmT_ATM_State* atm_state_ptr, int port_value)
	{
	AtmT_Port_Desc*		pdesc_ptr;
	
	/**	Determine the node order of the node connected on	**/
	/**	the other side of the link connected to this port.	**/
	/**	The precedence is used to control the VPI/VCI		**/
	/**	assignment on this port. If the succeeding node		**/
	/**	has a higher precedence then the SETUP message will	**/
	/**	be sent without a VPI/VCI assignment, otherwise		**/
	/**	this node will assign a VPI/VCI. Note that this		**/
	/** precedence order has been mutually establised		**/
	/**	before any call was started and will hold good for	**/
	/**	any call(s) that use this port.						**/
	FIN (ams_atm_next_node_order_get (atm_state_ptr, port_value));

	/* Obtain the port desc pointer.						*/
	pdesc_ptr = &atm_state_ptr->port_data.port_array [port_value];
	
	/*	Return the next node order.							*/
	FRET (pdesc_ptr->next_node_order);
	}

ATMC_EXPORT Compcode
ams_atm_obtain_atm_address (Objid node_objid, int* atm_address_ptr)
	{
	List*				process_handle_list_ptr;
	int					list_size;
	OmsT_Pr_Handle		process_record_handle;
	Compcode			retval;
	int					temp_atm_addr;
	
	/** This function obtains the ATM address of the node with the		**/
	/** specified node objid.											**/
	/** If the ATM address of the specified node has been registered	**/
	/** with the oms_pr package, then it is put in *atm_address_ptr and	**/
	/** OPC_COMPCODE_SUCCESS is returned.								**/
	/** Otherwise, OPC_COMPCODE_FAILURE is returned.					**/

	FIN (ams_atm_obtain_atm_address(node_objid, atm_address_ptr));

	/* Create a list for storing all the discovered processes	*/
	process_handle_list_ptr = op_prg_list_create ();

	/* Discover all processes registered as the lms_les process	*/
	oms_pr_process_discover (OPC_OBJID_INVALID, process_handle_list_ptr,
		"node objid", OMSC_PR_OBJID, node_objid, 
		"protocol", OMSC_PR_STRING, "atm_layer",
		OPC_NIL);
	
	/* Obtain the number of registered elements					*/
	list_size = op_prg_list_size (process_handle_list_ptr);
	if (list_size == 0)
		{
		/* The is no node with the specified node ID			*/
		FRET ((Compcode) OPC_OBJID_INVALID);
		}

	/* Access the process object ID 							*/
	process_record_handle = (OmsT_Pr_Handle) op_prg_list_access (process_handle_list_ptr,
		OPC_LISTPOS_HEAD);

	/* Get the address, if possible	*/
	retval = oms_pr_attr_get (process_record_handle,
		"atm_address", OMSC_PR_INT32, &temp_atm_addr);
	
	*atm_address_ptr = temp_atm_addr;
	
	/* Deallocate no longer needed process registry information	*/
	while (op_prg_list_size (process_handle_list_ptr))
		op_prg_list_remove (process_handle_list_ptr, OPC_LISTPOS_HEAD);
	op_prg_mem_free (process_handle_list_ptr);

	FRET (retval);
	}

ATMC_EXPORT Objid
ams_atm_obtain_node_objid (int atm_addr)
	{
	List*				process_handle_list_ptr;
	Objid				layer_objid;
	int					list_size;
	OmsT_Pr_Handle		process_record_handle;

	/** This function obtains the name of the	**/
	/** node with the specified ATM address		**/
	FIN (ams_atm_call_src_obtain_node_objid ());

	/* Create a list for storing all the discovered processes	*/
	process_handle_list_ptr = op_prg_list_create ();

	/* Discover all processes registered as the lms_les process	*/
	oms_pr_process_discover (OPC_OBJID_INVALID, process_handle_list_ptr,
		"protocol", 	OMSC_PR_STRING, "atm_layer",
		"atm_address", 	OMSC_PR_INT32,  atm_addr, 
		OPC_NIL);
	
	/* Obtain the number of registered elements					*/
	list_size = op_prg_list_size (process_handle_list_ptr);
	if (list_size == 0)
		{
		/* The is no node with the specified address			*/
		FRET (OPC_OBJID_INVALID);
		}

	/* Access the process object ID 							*/
	process_record_handle = (OmsT_Pr_Handle) op_prg_list_access (process_handle_list_ptr, OPC_LISTPOS_HEAD);
	oms_pr_attr_get (process_record_handle, "module objid", OMSC_PR_OBJID, &layer_objid);
	
	/* Deallocate no longer needed process registry information	*/
	while (op_prg_list_size (process_handle_list_ptr))
		op_prg_list_remove (process_handle_list_ptr, OPC_LISTPOS_HEAD);
	op_prg_mem_free (process_handle_list_ptr);

	FRET (op_topo_parent (layer_objid));
	}

ATMC_EXPORT Objid
ams_atm_obtain_node_objid_from_node_name (const char* node_name)
	{
	int			i, node_count = 0;
	int			no_of_matches = 0;
	char		temp_node_name [128];
	Objid		node_objid = OPC_OBJID_INVALID;
	Objid		temp_node_objid = OPC_OBJID_INVALID;

	/** This function obtains the Objid of the	**/
	/** node with the specified name			**/
	FIN (ams_atm_obtain_node_objid_from_node_name (node_name));
	
	/* Check if the node_name is the full hierarchical	*/
	/* name. If so, obtain the node object ID.			*/
	node_count = op_topo_object_count (OPC_OBJTYPE_NDFIX);

	if (oms_tan_name_is_hierarchical (node_name))
		{
		/* Obtain the node object ID from the name		*/
		node_objid = oms_tan_objid_from_hname_get (0, OPC_OBJTYPE_NDFIX, node_name);
		}
	else
		{
		/* Loop through the nodes and ensure that the node	*/
		/* names are valid. Ensure that there is only one	*/
		/* object with the given name						*/
		for (i = 0; i < node_count; i++)
			{
			/* Obtain the node object ID	*/
			temp_node_objid = op_topo_object (OPC_OBJTYPE_NDFIX, i);

			/* Obtain the node name			*/
			op_ima_obj_attr_get (temp_node_objid, "name", temp_node_name);

			/* Compare the node name with 	*/
			/* the source node name			*/
			if (!strcmp (node_name, temp_node_name))
				{
				/* Assign the source object ID		*/
				node_objid = temp_node_objid;

				/* Increment the number of matches	*/
				/* for the source name				*/
				no_of_matches++;
				}
			}

		if (no_of_matches > 1)
			node_objid = OPC_OBJID_INVALID;
		}

	FRET (node_objid);
	}


ATMC_EXPORT Boolean*
ams_atm_spvx_source_status (Objid node_id, AtmT_Source_Status status)
  	{
  	static List*    		pvx_source_info_list_ptr;
 	static Boolean 			first_time = OPC_TRUE;
  	AtmT_PVX_Source_Info *  pvx_info;
  	int                     list_size, list_counter;

  	/** Handle state information regarding sources of SPVXs	*/
  	FIN (ams_atm_spvx_source_status (<args>));

  	/* If this is the first time this is called, set up the list.           */
  	if (first_time)
      	{
      	pvx_source_info_list_ptr = op_prg_list_create ();
      	first_time = OPC_FALSE;
      	}

  	list_size = op_prg_list_size (pvx_source_info_list_ptr);

  	/* Traverse the list for the given node object id */
  	for (list_counter = 0; list_counter < list_size; list_counter++)
      	{
      	pvx_info = (AtmT_PVX_Source_Info *) op_prg_list_access (pvx_source_info_list_ptr, list_counter);
      	if (node_id == pvx_info->node_id)
          	break;
      	}

  	/* If the object_id was not found create it and add it to the list */
  	if (list_counter == list_size)
      	{
      	pvx_info = (AtmT_PVX_Source_Info *) op_prg_mem_alloc (sizeof (AtmT_PVX_Source_Info));
      	pvx_info->node_id = node_id;
      	
		if (status == AtmC_Source_Status_Get)
          	pvx_info->pvx_source = OPC_FALSE;
      	else
          	pvx_info->pvx_source = (Boolean) status;

      	op_prg_list_insert (pvx_source_info_list_ptr, pvx_info, OPC_LISTPOS_TAIL);
      	}
  	else
      	{
      	if (status != AtmC_Source_Status_Get)
          	pvx_info->pvx_source = (Boolean) status;
      	}

  	FRET (&(pvx_info->pvx_source));
  	}


ATMC_EXPORT int
ams_atm_obtain_int_port_from_ext_port (AtmT_ATM_State* atm_state_ptr, int ext_port)
	{
	/** This function returns the internal port ID	**/
	/** using the external port ID					**/
	FIN (ams_atm_obtain_int_port_from_ext_port (atm_state_ptr, ext_port));

	/* Return the internal port ID	*/
	FRET (atm_state_ptr->in_stream_map.port_array [ext_port]);
	}

ATMC_EXPORT int
ams_atm_obtain_int_port_from_port_name (AtmT_ATM_State* atm_state_ptr, char* port_name)
	{
	int			port_count, port_num, int_port_value, ext_port_value;
	Boolean		failure_flag;
	char**		port_name_array;
	
	/** Returns the internal ATM port number corresponding to the port name **/
	FIN (ams_atm_obtain_int_port_from_port_name (atm_state_ptr, port_name));
	
	/* If the port is unassigned, return -1 */
	if (strcmp (port_name, "Unassigned") == 0)
		{
		FRET (-1);
		}
	
	/* Cache for easier reference */
	port_num = atm_state_ptr->in_stream_map.stream_count;
	port_name_array = atm_state_ptr->in_stream_map.port_name_array;	
	
	/* Loop through the ports and look for the specified port name */
	for (port_count = 0; port_count < port_num; port_count++)
		{
		if ((port_name_array [port_count] != OPC_NIL) && (strcmp (port_name_array [port_count], port_name) == 0))
			{
			FRET (port_count);
			}
		}
	
	/* The input port name did not match any name	*/
	/* specified on the port. This may be the old 	*/
	/* port name specified and we will need to 		*/
	/* check if this port name is an integer. We	*/
	/* need to do this for backward compatibility	*/
	
	/* Get the integer value of the string	*/
	ext_port_value = oms_string_to_int (port_name, 0, port_num, &failure_flag);
	
	if (!failure_flag)
		{
		/* Get the internal port number	*/
		int_port_value = ams_atm_obtain_int_port_from_ext_port (atm_state_ptr, ext_port_value);
		
		if (int_port_value != -1)
			FRET (int_port_value);
		}
	
	/* The port name was not found	*/
	FRET (-1);
	}


ATMC_EXPORT char*
ams_atm_obtain_port_name_from_int_port (AtmT_ATM_State* atm_state_ptr, int int_port_num)
	{
	/** Returns the port name corresponding to the internal ATM port number **/
	FIN (ams_atm_obtain_port_name_from_int_port (atm_state_ptr,int_port_num));
	
	FRET (atm_state_ptr->in_stream_map.port_name_array [int_port_num]);
	}


ATMC_EXPORT char*
ams_atm_link_name_get (AtmT_ATM_State* atm_state_ptr, int port_value)
	{
	AtmT_Port_Desc*		pdesc_ptr = OPC_NIL;
	char				temp_str [OMSC_HNAME_MAX_LEN] = "Unknown";
	char*				link_name_str = OPC_NIL;
	
	/** This function returns the link name	**/
	FIN (ams_atm_link_name_get (<args>));
	
	pdesc_ptr = &atm_state_ptr->port_data.port_array [port_value];
	
	/* Get the Hierarchical name of the link	*/
	oms_tan_hname_get (pdesc_ptr->link_id [0], temp_str);
	
	link_name_str = (char *) op_prg_mem_alloc ((strlen (temp_str) + 1) * sizeof (char));
	strcpy (link_name_str, temp_str);
	
	FRET (link_name_str);
	}


ATMC_EXPORT void
ams_atm_conn_type_to_string_convert (AtmT_Conn_Type conn_type, char* conn_type_str)
	{
	/** This procedure sets the class string value specified by	**/
	/** the class index.  If there is no match, then the 		**/
	/** a string indicating an invalid value is set.			**/
	FIN (ams_conn_type_to_string_convert (AtmT_Conn_Type, char*));

	/* Switch off of the class index value. */
	switch (conn_type)
		{
		case AtmC_Conn_Type_Unknown:
			{
			strcpy (conn_type_str, "Undefined");
			break;
			}

		case AtmC_Conn_Type_SVC:
			{
			strcpy (conn_type_str, "SVC");
			break;
			}

		case AtmC_Conn_Type_SVP:
			{
			strcpy (conn_type_str, "SVP");
			break;
			}

		case AtmC_Conn_Type_PVC:
			{
			strcpy (conn_type_str, "PVC");
			break;
			}

		case AtmC_Conn_Type_PVP:
			{
			strcpy (conn_type_str, "PVP");
			break;
			}
			
		case AtmC_Conn_Type_SPVC:
			{
			strcpy (conn_type_str, "SPVC");
			break;
			}
			
		case AtmC_Conn_Type_SPVP:
			{
			strcpy (conn_type_str, "SPVP");
			break;
			}
			
		default:
			{
			strcpy (conn_type_str, "Invalid value");
			break;
			}
		}

	FOUT;
	}


static char*
ams_atm_int_value_to_char (int value)
	{
	char*	temp_str = OPC_NIL;
	
	/** This function converts an integer	**/
	/** to a string.						**/
	FIN (ams_atm_int_value_to_char (value));
	
	temp_str = (char*) op_prg_mem_alloc (128 * (sizeof (char)));
	
	sprintf (temp_str, "%d", value);
	
	FRET (temp_str);
	}


/**** Function used to set default values for IP traffic characteristics ****/

ATMC_EXPORT AmsT_Traf_Characteristic_Desc*
ams_atm_default_ip_characteristics_set (void)
	{
	AmsT_Traf_Characteristic_Desc*		conn_char_desc_ptr = OPC_NIL;
	int									not_used = -1;
	
	/** This function sets the default values for the traffic characteristics **/
	FIN (ams_atm_default_ip_characteristics_set ());
	
	/* Allocate memory for the qos_parms_ptr */
	conn_char_desc_ptr = (AmsT_Traf_Characteristic_Desc*) ams_mem_alloc (sizeof (AmsT_Traf_Characteristic_Desc));
	if (conn_char_desc_ptr == OPC_NIL)
		ams_atm_error ("Unable to allocate memory for Traffic characteristics", OPC_NIL, OPC_NIL);
		
	conn_char_desc_ptr->name = (char *) op_prg_mem_alloc (8 * sizeof (char));
	strcpy (conn_char_desc_ptr->name, "Default");
	
	conn_char_desc_ptr->supported_app_type_count = 1;
	conn_char_desc_ptr->supported_app_type_array = (int *) op_prg_mem_alloc (1 * sizeof (int));
	conn_char_desc_ptr->supported_app_type_array[0] = not_used;
	
	conn_char_desc_ptr->supported_tos_count = 1;
	conn_char_desc_ptr->supported_tos_array = (int *) op_prg_mem_alloc (1 * sizeof (int));
	conn_char_desc_ptr->supported_tos_array[0] = not_used;
	
	conn_char_desc_ptr->supported_protocol_count = 1;
	conn_char_desc_ptr->supported_protocol_array = (int *) op_prg_mem_alloc (1 * sizeof (int));
	conn_char_desc_ptr->supported_protocol_array[0] = not_used;
	
	conn_char_desc_ptr->supported_src_addr_count = 1;
	conn_char_desc_ptr->supported_src_addr_array = (InetT_Address *) op_prg_mem_alloc (1 * sizeof (InetT_Address));
	conn_char_desc_ptr->supported_src_addr_array [0]= ip_address_copy (INETC_ADDRESS_INVALID);

	conn_char_desc_ptr->supported_dest_addr_count = 1;
	conn_char_desc_ptr->supported_dest_addr_array = (InetT_Address *) op_prg_mem_alloc (1 * sizeof (InetT_Address));
	conn_char_desc_ptr->supported_dest_addr_array [0]= ip_address_copy (INETC_ADDRESS_INVALID);
	
	conn_char_desc_ptr->supported_src_port_count = 1;
	conn_char_desc_ptr->supported_src_port_array = (int *) op_prg_mem_alloc (1 * sizeof (int));
	conn_char_desc_ptr->supported_src_port_array [0]= not_used;
	
	conn_char_desc_ptr->supported_dest_port_count = 1;
	conn_char_desc_ptr->supported_dest_port_array = (int *) op_prg_mem_alloc (1 * sizeof (int));
	conn_char_desc_ptr->supported_dest_port_array [0]= not_used;
	
	FRET (conn_char_desc_ptr);
	}

/******** Functions for SPVC Reroute on Failure	*********/
ATMC_EXPORT void
ams_atm_trunk_report_print (void* atm_state, int link_objid)
	{
    static double					last_printed_time = 0.0;
	double							current_time;
	int             				list_counter;
    int             				list_size;
    char 		         			tmp_string [256]; 
	char							src_node [128];
    char	       		    		dest_node [128];
	char							bandwidth [128];
	int								port_num;
	AtmT_Port_Desc*					port_desc_ptr;
	AtmT_VP_Desc*					vp_desc_ptr   = OPC_NIL;
	AtmT_Call_Desc*					call_desc_ptr = OPC_NIL;
	AtmT_VC_Desc*					vc_desc_ptr	  = OPC_NIL;
	int								vc_index	  = OPC_INT_UNDEF;
	int 							spvc_count	  = 0;
	int								i, num_out_assoc, trans_in_strm_index;
	Objid							rx_objid, strm_objid;
	AtmT_Trunk_Report_Info* 		trunk_info = OPC_NIL;
	AtmT_ATM_State*					atm_state_ptr;

    /** This function prints the trunk information                 **/
	FIN (ams_atm_trunk_report_print (<args>));

	/* Initialize parameters. */
	atm_state_ptr = (AtmT_ATM_State*) atm_state;
	
	if (AmsI_Atm_Trunk_Report_List_Ptr == OPC_NIL)
		{
		FOUT;
		}
	
	/* Check if we have file in which to write data	*/
	if (trunk_report_file_handle == OPC_NIL)
		{
		trunk_report_file_handle = Oms_Ext_File_Handle_Get (OMSC_EXT_FILE_PROJ_SCEN_NAME, "trunk_report", OMSC_EXT_FILE_GDF);
		
		sprintf (tmp_string, "Trunk Site 1\t\tTrunk Site 2\t\t# SPVCs\t\tStatic Bandwidth - Allocation (percentage of link bandwidth)\n");
		Oms_Ext_File_Info_Append (trunk_report_file_handle, tmp_string);
		sprintf (tmp_string, "============\t\t============\t\t=======\t\t============================================================\n");
		Oms_Ext_File_Info_Append (trunk_report_file_handle, tmp_string);
		}
	
	list_size = op_prg_list_size (AmsI_Atm_Trunk_Report_List_Ptr);

	/* Find the information for the given link in the list */
	for (list_counter = 0; list_counter < list_size; list_counter++)
		{
		trunk_info = (AtmT_Trunk_Report_Info*) op_prg_list_access (AmsI_Atm_Trunk_Report_List_Ptr, list_counter);

		if (trunk_info->link_objid == link_objid)
			{
			break;
			}
		}
	
	/* Did not find the link	*/
	if (list_counter == list_size)
		FOUT;
		
	/* Print the current time. Since, this is a remote interupt which is designed to be run at a certain time. */
	/* This time is important information */
	current_time = op_sim_time ();
	if (last_printed_time < current_time)
		{
		last_printed_time = current_time;
		sprintf (tmp_string, "\nTime:\t%f\n----------------------------\n", current_time);
		Oms_Ext_File_Info_Append (trunk_report_file_handle, tmp_string);
		}
		
	op_ima_obj_attr_get (trunk_info->src_node_id, "name", tmp_string);
	sprintf (src_node, "%s.%d", tmp_string, trunk_info->src_port);

	op_ima_obj_attr_get (trunk_info->dest_node_id, "name", tmp_string);
	sprintf (dest_node, "%s.%d", tmp_string, trunk_info->dest_port);
		
	/* Obtain the number of pt-pt receivers connected to this link */
	num_out_assoc = op_topo_assoc_count (link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX);
	
	for (i = 0; i < num_out_assoc; i++)
		{
		/* Obtain the objid of the i-th pt-pt receiver */
		rx_objid = op_topo_assoc (link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX, i);

		/* Check if that pt-pt receiver resides in neighbor node */
		if (op_topo_parent (rx_objid) == trunk_info->src_node_id)
			{
			/* Get the objid of the stream which connects pt-pt rx to ATM_trans module */
			strm_objid = op_topo_assoc (rx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM, 0);
	
			/* Get the stream index */
			op_ima_obj_attr_get (strm_objid, "dest stream", &trans_in_strm_index);
	
			/* Obtain the port number from stream_index_to_port_id map maintained in Port_Desc DS */
			port_num = atm_state_ptr->in_stream_map.port_array [trans_in_strm_index];
			}
		}
 
	port_desc_ptr = &atm_state_ptr->port_data.port_array [port_num];
		
	/* SPVC's are only assigned VPI = 0	*/
	vp_desc_ptr = &port_desc_ptr->vp_data.vp_array [AMSC_ATM_SIGVP_VPI];
			
	/* Loop thru all VCs within this VP */
	for (vc_index = 0; vc_index < vp_desc_ptr->vc_count; vc_index ++)
		{
		/* Obtain reference to VC Description DS */
		vc_desc_ptr = vp_desc_ptr->vc_array [vc_index];
			
		if (vc_desc_ptr == OPC_NIL)
			continue;

		/* Obtain reference to CAll Description DS */
		call_desc_ptr = (AtmT_Call_Desc*) vc_desc_ptr->call_desc_ptr;
	
		if (call_desc_ptr == OPC_NIL)
			continue;
			
		if ((op_pro_valid (call_desc_ptr->prohandle)))
			{
			if (call_desc_ptr->status == AMSC_ATM_CALL_STATUS_ACTIVE) 
				{
				if (call_desc_ptr->conn_type == AtmC_Conn_Type_SPVC)
					{
					spvc_count++;
					}
				}
			}
		}

	trunk_info->num_spvcs = spvc_count;
	trunk_info->static_bandwidth = port_desc_ptr->total_bandwidth - port_desc_ptr->avail_bandwidth_out;
	trunk_info->bandwidth_allocated = (trunk_info->static_bandwidth / port_desc_ptr->total_bandwidth) * 100;
		
	sprintf (bandwidth, "%-4.0f bps\t-\t  %-2.4f", trunk_info->static_bandwidth, trunk_info->bandwidth_allocated);
	sprintf (tmp_string, "%-20s%-20s%-12d%-1s\n\n", src_node, dest_node, trunk_info->num_spvcs, bandwidth);
	Oms_Ext_File_Info_Append (trunk_report_file_handle, tmp_string);

	FOUT;
	}


static int 
ams_atm_trunk_report_sort_proc (const void * element_1, const void * element_2)
	{
	int 			compare;
	char * 			element1;
	char * 			element2;

	/** Sort Function	**/
	FIN (ams_atm_trunk_report_sort_proc (char * element1, char * element2));
	
	/* Initialize the parameters.   */
	element1 = (char*) element_1;
	element2 = (char*) element_2;
	compare = strcmp (element1, element2);
	
	if (compare == 0)
		{
		FRET (0);
		}
	else if (compare < 0)
		{
		FRET (1);
		}
	else
		{
		FRET (-1);
		}
	}


ATMC_EXPORT void
ams_atm_trunk_report_sorted_print (void* atm_state, int PRG_ARG_UNUSED (link_objid))
	{
    OmsT_Ext_File_Handle		trunk_report_sorted_file_handle = OPC_NIL;
	FILE*						trunk_report_file_ptr;
	char*						trunk_report_info_file_name = OPC_NIL;
	List*						trunk_report_file_list_ptr = OPC_NIL;
	List*						trunk_report_sorted_file_list_ptr = OPC_NIL;
	int							list_count, list_counter;
	char*						list_element;
	char*						tmp_str_ptr;
	char*						time_string;
	char*	  					full_text_string;
	char						temp_str [256];
	double						time = 0.0;
	AtmT_ATM_State* 			atm_state_ptr;
	
	/** This function prints the sorted trunk report	**/
	/** by reading the trunk report created				**/
	FIN (ams_atm_trunk_report_sorted_print (atm_state_ptr, link_objid));
	
	/* Initialize the parameters. */
	atm_state_ptr = (AtmT_ATM_State*) atm_state;
	
	if (trunk_report_file_handle == OPC_NIL)
		FOUT;

	trunk_report_info_file_name = Oms_Ext_File_Name_Get (trunk_report_file_handle);
	if (trunk_report_info_file_name == OPC_NIL)
		FOUT;
	
	trunk_report_file_ptr = fopen (trunk_report_info_file_name, "r");
	
	trunk_report_file_list_ptr = op_prg_list_create ();
	
	while (!(feof(trunk_report_file_ptr)))
		{
		tmp_str_ptr = (char *) op_prg_mem_alloc (sizeof (char) * 256);
		fgets (tmp_str_ptr, 256, trunk_report_file_ptr);

		if ((tmp_str_ptr != OPC_NIL) && (tmp_str_ptr[0] != '#') && (tmp_str_ptr[0] != '\n') && (tmp_str_ptr[0] != '\0')) 
			{
			op_prg_list_insert (trunk_report_file_list_ptr, tmp_str_ptr, OPC_LISTPOS_TAIL); 
			}
		}
	
	/* There is no file to sort */
	if (trunk_report_file_list_ptr == OPC_NIL)
		{
		op_prg_mem_free (trunk_report_file_list_ptr);
		
		FOUT;
		}
	
	/* Check if we have file in which to write data	*/
	if (trunk_report_sorted_file_handle == OPC_NIL)
		{
		trunk_report_sorted_file_handle = Oms_Ext_File_Handle_Get (OMSC_EXT_FILE_PROJ_SCEN_NAME, "trunk_report_alpha_sorted", OMSC_EXT_FILE_GDF);
		
		sprintf (temp_str, "Trunk Site 1\t\tTrunk Site 2\t\t# SPVCs\t\tStatic Bandwidth - %% Allocation\t\t\t\tTime\n");
		Oms_Ext_File_Info_Append (trunk_report_sorted_file_handle, temp_str);
		sprintf (temp_str, "============\t\t============\t\t=======\t\t===============================\t\t\t\t====\n\n");
		Oms_Ext_File_Info_Append (trunk_report_sorted_file_handle, temp_str);
		}

	list_count = op_prg_list_size (trunk_report_file_list_ptr);
	
	trunk_report_sorted_file_list_ptr = op_prg_list_create ();

	/* Add the time to the end of each line */
	for (list_counter = 2; list_counter < list_count; list_counter++)
		{
		list_element = (char *) op_prg_list_access (trunk_report_file_list_ptr, list_counter);

		if (strstr (list_element, "Time:") != OPC_NIL) 
			{
			tmp_str_ptr = strstr (list_element, ":") + 1;
			time = atof (tmp_str_ptr);
			}
		else if (strstr (list_element, "----------------------------") == OPC_NIL)
			{
			/* Remove the carriage return fgets placed and append the time string and insert into a new list */
			full_text_string = (char *) op_prg_mem_alloc ((strlen (list_element) + 65) * sizeof (char));
			time_string      = (char *) op_prg_mem_alloc (65 * sizeof (char));
			sprintf (full_text_string, "%s", list_element);
			sprintf (time_string, "\t\t\t%.2f", time);

			tmp_str_ptr = full_text_string + strlen (list_element) - 1;
			
			strcpy (tmp_str_ptr, time_string);
			
			op_prg_list_insert (trunk_report_sorted_file_list_ptr, full_text_string, OPC_LISTPOS_TAIL);
			}
		}
	
	/* Sort the list */
	op_prg_list_sort (trunk_report_sorted_file_list_ptr, ams_atm_trunk_report_sort_proc);
	
	list_count = op_prg_list_size (trunk_report_sorted_file_list_ptr);
	
	/* Print the list */
	for (list_counter = 0; list_counter < list_count; list_counter++)
		{
		list_element = (char *) op_prg_list_access (trunk_report_sorted_file_list_ptr, list_counter);
		sprintf (temp_str, "%s\n\n", list_element);
		Oms_Ext_File_Info_Append (trunk_report_sorted_file_handle, temp_str);
		}
	
	/* Free the lists	*/
	op_prg_list_free (trunk_report_file_list_ptr);
	op_prg_mem_free (trunk_report_file_list_ptr);
	
	op_prg_list_free (trunk_report_sorted_file_list_ptr);
	op_prg_mem_free (trunk_report_sorted_file_list_ptr);
	
	FOUT;
	}


ATMC_EXPORT void
ams_atm_trunk_report_list_add (AtmT_Trunk_Report_Info* trunk_info)
	{
	/** Add the given trunk info to the list **/
	FIN (ams_atm_trunk_report_list_add (trunk_info));
	
	if (trunk_info == OPC_NIL)
		{
		FOUT;
		}
	
	if (AmsI_Atm_Trunk_Report_List_Ptr == OPC_NIL)
		AmsI_Atm_Trunk_Report_List_Ptr = op_prg_list_create ();

	op_prg_list_insert (AmsI_Atm_Trunk_Report_List_Ptr, trunk_info, OPC_LISTPOS_TAIL);
	
	FOUT;
	}


ATMC_EXPORT void
ams_atm_link_fail_report_print (void* atm_state, int PRG_ARG_UNUSED (link_objid))
	{
	static Boolean			 			link_fail_report_file_finished = OPC_FALSE;
	static OmsT_Ext_File_Handle			link_fail_report_handle = OPC_NIL;
    char 		         	 			tmp_string [128]; 
	char* 					 			src_node_ptr;
    char*	       		     			dest_node_ptr;
	char*					 			hop_name;
	int					     			failure_count, failure_counter;
	int						 			calls_count, calls_counter;
	int						 			path_count, path_counter;
	AtmT_Failure_Info* 	 				link_fail_info = OPC_NIL;
	AtmT_Call_Failure_Reroute_Info*		call_fail_ptr = OPC_NIL;
	char					 			disp_string [256];
	List*								hop_info_lptr = OPC_NIL;
	char								*node_name, *in_port, *out_port;
	char								*src_node_name, *src_in_port, *src_out_port;
	char								*dest_node_name, *dest_in_port;
	AtmT_ATM_State* 					atm_state_ptr;
	
    /** This function prints the failed link information	**/
	FIN (ams_atm_link_fail_report_print (<args>));
	
	/* Initialize the parameters. */
	atm_state_ptr = (AtmT_ATM_State*) atm_state;

	if ((AmsI_Atm_Call_Failure_Info_List_Ptr == OPC_NIL) ||
		(link_fail_report_file_finished == OPC_TRUE))
		{
		FOUT;
		}
	
	/* Check if we have file in which to write data	*/
	if (link_fail_report_handle == OPC_NIL)
		{
		link_fail_report_handle = Oms_Ext_File_Handle_Get (OMSC_EXT_FILE_PROJ_SCEN_NAME, "link_fail_report", OMSC_EXT_FILE_GDF);
		
		sprintf (tmp_string, "Link Failure Report\n");
		Oms_Ext_File_Info_Append (link_fail_report_handle, tmp_string);
		sprintf (tmp_string, "-------------------\n\n");
		Oms_Ext_File_Info_Append (link_fail_report_handle, tmp_string);
        }

	failure_count = op_prg_list_size (AmsI_Atm_Call_Failure_Info_List_Ptr);
	
	/* Loop through all the links that failed and print the link failure information */
	for (failure_counter = 0; failure_counter < failure_count; failure_counter++)
		{
		link_fail_info = (AtmT_Failure_Info *) op_prg_list_access (AmsI_Atm_Call_Failure_Info_List_Ptr, failure_counter);

		/* Get the names of the nodes on either side */
		if ((link_fail_info->src_node_id == OPC_OBJID_INVALID) ||
			(link_fail_info->dest_node_id == OPC_OBJID_INVALID))
			continue;

		op_ima_obj_attr_get (link_fail_info->failed_link_id, "name", tmp_string);
		sprintf (disp_string, "Failed Trunk:\t%-30s\n\n", tmp_string);
		Oms_Ext_File_Info_Append (link_fail_report_handle, disp_string);
		
		calls_count = op_prg_list_size (link_fail_info->calls_failed_list_ptr);
		for (calls_counter = 0; calls_counter < calls_count; calls_counter++)
			{
			call_fail_ptr = (AtmT_Call_Failure_Reroute_Info*) op_prg_list_access (link_fail_info->calls_failed_list_ptr, calls_counter);

			if (call_fail_ptr->reroute_list_ptr != OPC_NIL)
				{
				link_fail_info->call_rerouted_count++;
				}
			}
	   		
		sprintf (disp_string, "1. Failed connections:             %d\n\n", link_fail_info->call_count);
		Oms_Ext_File_Info_Append (link_fail_report_handle, disp_string);

		sprintf (disp_string, "2. Connections failed to reroute:  %d\n\n", link_fail_info->call_count - link_fail_info->call_rerouted_count);
		Oms_Ext_File_Info_Append (link_fail_report_handle, disp_string);
		
		/* Print the list of calls that did not reroute. */
		if (link_fail_info->call_count - link_fail_info->call_rerouted_count > 0)
			{
			sprintf (disp_string, "Source\t\t\tDestination\t\t\tCause of Failure\n");
			Oms_Ext_File_Info_Append (link_fail_report_handle, disp_string);
			sprintf (disp_string, "======\t\t\t===========\t\t\t================\n");
			Oms_Ext_File_Info_Append (link_fail_report_handle, disp_string);
			
			for (calls_counter = 0; calls_counter < calls_count; calls_counter++)
				{
				call_fail_ptr = (AtmT_Call_Failure_Reroute_Info*) op_prg_list_access (link_fail_info->calls_failed_list_ptr, calls_counter);
			
				if (call_fail_ptr->reroute_list_ptr == OPC_NIL)
					{
					ams_atm_release_cause_to_string (call_fail_ptr->release_cause_value, tmp_string);
					sprintf (disp_string, "%s\t\t\t%s\t\t\t%s\n", call_fail_ptr->calling_party_name, call_fail_ptr->called_party_name, tmp_string);
					Oms_Ext_File_Info_Append (link_fail_report_handle, disp_string);
					}	
				}
			
			sprintf (disp_string, "\n\n");
			Oms_Ext_File_Info_Append (link_fail_report_handle, disp_string);
			}
		
		sprintf (disp_string, "3. Conncetions rerouted:           %d\n\n", link_fail_info->call_rerouted_count);
		Oms_Ext_File_Info_Append (link_fail_report_handle, disp_string);
		
		/* Print the list of calls that did reroute. */
		if (link_fail_info->call_rerouted_count > 0)
			{
			for (calls_counter = 0; calls_counter < calls_count; calls_counter++)
				{
				call_fail_ptr = (AtmT_Call_Failure_Reroute_Info*) op_prg_list_access (link_fail_info->calls_failed_list_ptr, calls_counter);
				
				if (call_fail_ptr->reroute_list_ptr != OPC_NIL)
					{
					if (calls_counter > 0)
						{
						sprintf (disp_string, "\n");
						Oms_Ext_File_Info_Append (link_fail_report_handle, disp_string);
						}
					
					sprintf (disp_string, "Call Ref # %-20d\n", call_fail_ptr->call_ref);
					Oms_Ext_File_Info_Append (link_fail_report_handle, disp_string);
					sprintf (disp_string, "===============================\n");
					Oms_Ext_File_Info_Append (link_fail_report_handle, disp_string);
	
					src_node_ptr = (char*) op_prg_list_access (call_fail_ptr->reroute_list_ptr, OPC_LISTPOS_HEAD);
					hop_info_lptr = op_prg_str_decomp (src_node_ptr, ":");
					src_node_name = (char*) op_prg_list_remove (hop_info_lptr, OPC_LISTPOS_HEAD);
					src_in_port = (char*) op_prg_list_remove (hop_info_lptr, OPC_LISTPOS_HEAD);
					src_out_port = (char*) op_prg_list_remove (hop_info_lptr, OPC_LISTPOS_HEAD);
					
					dest_node_ptr = (char*) op_prg_list_access (call_fail_ptr->reroute_list_ptr, OPC_LISTPOS_TAIL);
					hop_info_lptr = op_prg_str_decomp (dest_node_ptr, ":");
					dest_node_name = (char*) op_prg_list_remove (hop_info_lptr, OPC_LISTPOS_HEAD);
					dest_in_port = (char*) op_prg_list_remove (hop_info_lptr, OPC_LISTPOS_HEAD);
					
					sprintf (disp_string, "\nSource Node.Port:\t\t\t%-20s\t\t%-20s\nDestination Node.Port:\t\t%-20s\t\t%-20s\n", 
							src_node_name, src_out_port, dest_node_name, dest_in_port);
					Oms_Ext_File_Info_Append (link_fail_report_handle, disp_string);

					sprintf (disp_string, "\nRoute Taken\t\t\tSource Port\t\t\tDestination Port\n");
					Oms_Ext_File_Info_Append (link_fail_report_handle, disp_string);
					sprintf (disp_string,   "===========\t\t\t===========\t\t\t================\n");
					Oms_Ext_File_Info_Append (link_fail_report_handle, disp_string);

					path_count = op_prg_list_size (call_fail_ptr->reroute_list_ptr);
					
					for (path_counter = 1; path_counter < path_count - 1; path_counter++)
						{
						hop_name = (char*) op_prg_list_access (call_fail_ptr->reroute_list_ptr, path_counter);
						
						hop_info_lptr = op_prg_str_decomp (hop_name, ":");
						node_name = (char*) op_prg_list_remove (hop_info_lptr, OPC_LISTPOS_HEAD);
						in_port = (char*) op_prg_list_remove (hop_info_lptr, OPC_LISTPOS_HEAD);
						out_port = (char*) op_prg_list_remove (hop_info_lptr, OPC_LISTPOS_HEAD);
						
						sprintf (disp_string, "%-23s%-23s%-16s\n", node_name, in_port, out_port);
						Oms_Ext_File_Info_Append (link_fail_report_handle, disp_string);
						}
					}
				}
			}
		
		sprintf (disp_string, "\n\n\n\n");
		Oms_Ext_File_Info_Append (link_fail_report_handle, disp_string);
		}

	link_fail_report_file_finished = OPC_TRUE;

	FOUT;
	}


ATMC_EXPORT AtmT_Failure_Info *
ams_atm_call_failure_info_create (void)
	{
	AtmT_Failure_Info * ret_val;
	
	/* Initialize each instance of a call failure object */
    FIN (ams_atm_call_failure_info_init ());
	
	ret_val = (AtmT_Failure_Info *) op_prg_mem_alloc (sizeof (AtmT_Failure_Info));
    ret_val->cause_val = AMSC_ATM_REL_CAUSE_NONE;
    ret_val->failed_port = AMSC_ATM_PORT_UNSET;
    ret_val->failed_link_id = OPC_OBJID_INVALID;
    ret_val->call_count = 0;
    ret_val->call_rerouted_count = 0;
    ret_val->src_node_id = OPC_OBJID_INVALID;
    ret_val->dest_node_id = OPC_OBJID_INVALID;
    ret_val->src_port = OPC_NIL;
    ret_val->dest_port = OPC_NIL;
    ret_val->num_spvcs = 0;
    ret_val->calls_failed_list_ptr = OPC_NIL;
	
	FRET (ret_val);
	}


ATMC_EXPORT void
ams_atm_call_failure_info_add (AtmT_Failure_Info* failure_info)
	{
	int									calls_failed_count, calls_failed_counter;
	AtmT_Call_Failure_Reroute_Info* 	calls_info;
	int*								call_ref;
	
	/** Add a failure information object to the list of failure  **/
	/** information objects to be printed at end of simulation   **/
	FIN (ams_atm_call_failure_info_add (failure_info));

	if (AmsI_Atm_Call_Failure_Info_List_Ptr == OPC_NIL)
		AmsI_Atm_Call_Failure_Info_List_Ptr = op_prg_list_create ();
	
	op_prg_list_insert (AmsI_Atm_Call_Failure_Info_List_Ptr, failure_info, OPC_LISTPOS_TAIL);
	
	if (failure_info->calls_failed_list_ptr != OPC_NIL)
		{
		if (AmsI_Atm_Call_Failure_Info_Call_Reference_List_Ptr == OPC_NIL)
			AmsI_Atm_Call_Failure_Info_Call_Reference_List_Ptr = op_prg_list_create ();
		
		calls_failed_count = op_prg_list_size (failure_info->calls_failed_list_ptr);
		
		for (calls_failed_counter = 0; calls_failed_counter < calls_failed_count; calls_failed_counter++)
			{
			calls_info = (AtmT_Call_Failure_Reroute_Info *) 
						op_prg_list_access (failure_info->calls_failed_list_ptr, calls_failed_counter);
			
			call_ref = (int *) op_prg_mem_alloc (sizeof (int));
			*call_ref = calls_info->call_ref;
			
			op_prg_list_insert (AmsI_Atm_Call_Failure_Info_Call_Reference_List_Ptr, call_ref, OPC_LISTPOS_TAIL);
			}
		}
	
	FOUT;
	}


ATMC_EXPORT Boolean                 
ams_atm_call_failure_call_present (int call_ref)
	{
	int									calls_failed_count, calls_failed_counter;
	AtmT_Call_Failure_Reroute_Info* 	calls_info;
	
	/** Check if the given call reference number	**/
	/** is present in the calls failed list 		**/
	FIN (ams_atm_call_failure_call_present (int call_ref));
	
	if (AmsI_Atm_Call_Failure_Info_Call_Reference_List_Ptr == OPC_NIL)
		{
		FRET (OPC_FALSE);
		}

	calls_failed_count = op_prg_list_size (AmsI_Atm_Call_Failure_Info_Call_Reference_List_Ptr);
		
	for (calls_failed_counter = 0; calls_failed_counter < calls_failed_count; calls_failed_counter++)
		{
		calls_info = (AtmT_Call_Failure_Reroute_Info *)
					op_prg_list_access (AmsI_Atm_Call_Failure_Info_Call_Reference_List_Ptr, calls_failed_counter);
	
		if (call_ref == calls_info->call_ref)
			{
			FRET (OPC_TRUE);
			}
		}
	
	FRET (OPC_FALSE);
	}


ATMC_EXPORT void                    
ams_atm_call_failure_info_update (int call_ref, List* route_list_ptr, char* node_name, 
									char* port_name, int input_vpi, int input_vci)
	{
	int									failure_count, failure_counter;
	int									calls_failed_count, calls_failed_counter;
	AtmT_Call_Failure_Reroute_Info* 	calls_info = OPC_NIL;
	AtmT_Failure_Info*					failure_info = OPC_NIL;
	List*								temp_route_list_ptr = OPC_NIL;
	char*								temp_str = OPC_NIL;
	
	/** Update the the reroute list  **/
	FIN (ams_atm_call_failure_info_update (<args>));
	
	if (AmsI_Atm_Call_Failure_Info_List_Ptr == OPC_NIL)
		{
		FOUT;
		}

	if (route_list_ptr == OPC_NIL)
		{
		FOUT;
		}
	
	/* Copy into a temporary list	*/
	temp_route_list_ptr = op_prg_list_create ();
	op_prg_list_elems_copy (route_list_ptr, temp_route_list_ptr);
	
	/** Add the last hop of the call	**/
	
	/* Set the node name in the list of nodes traversed	*/
	/* by the setup message.							*/
	temp_str = (char *) op_prg_mem_alloc (128 * sizeof (char));

	/* Format: node_name:in_port:out_port:in_vpi:in_vci	*/
	sprintf (temp_str, "%s:%s:%s:%d:%d", node_name, port_name, "N/A", input_vpi, input_vci);
	
	op_prg_list_insert (temp_route_list_ptr, temp_str, OPC_LISTPOS_TAIL);
	
	if (ams_atm_call_failure_call_present (call_ref))
		{
		failure_count = op_prg_list_size (AmsI_Atm_Call_Failure_Info_List_Ptr);
	
		for (failure_counter = 0; failure_counter < failure_count; failure_counter++)
			{
			failure_info = (AtmT_Failure_Info *) 
				op_prg_list_access (AmsI_Atm_Call_Failure_Info_List_Ptr, failure_counter);
		
			if (failure_info->calls_failed_list_ptr == OPC_NIL)
				continue;

			calls_failed_count = op_prg_list_size (failure_info->calls_failed_list_ptr);
		
			for (calls_failed_counter = 0; calls_failed_counter < calls_failed_count; calls_failed_counter++)
				{
				calls_info = (AtmT_Call_Failure_Reroute_Info *) 
					op_prg_list_access (failure_info->calls_failed_list_ptr, calls_failed_counter);
			
				if (calls_info->call_ref == call_ref)
					{
					if (calls_info->reroute_list_ptr == OPC_NIL)
						calls_info->reroute_list_ptr = op_prg_list_create ();

					op_prg_list_elems_copy (temp_route_list_ptr, calls_info->reroute_list_ptr);
					break;
					}
				}
			}
		}
	
	op_prg_mem_free (temp_route_list_ptr);

	FOUT;
	}


ATMC_EXPORT void
ams_atm_call_failure_release_cause_update (int call_ref, int cause)
	{
	int 								failure_count, failure_counter;
	int									calls_count, calls_counter;
	AtmT_Failure_Info* 					fail_info;
	AtmT_Call_Failure_Reroute_Info*		call_fail_ptr;

	FIN (ams_atm_call_failure_release_cause_update (<args>));
	
	if (AmsI_Atm_Call_Failure_Info_List_Ptr != OPC_NIL)
		{
		failure_count = op_prg_list_size (AmsI_Atm_Call_Failure_Info_List_Ptr);
	
		/* Loop through all the links that failed and print the link failure information */
		for (failure_counter = 0; failure_counter < failure_count; failure_counter++)
			{
			fail_info = (AtmT_Failure_Info *) op_prg_list_access (AmsI_Atm_Call_Failure_Info_List_Ptr, failure_counter);

			if (fail_info->calls_failed_list_ptr != OPC_NIL)
				{
				calls_count = op_prg_list_size (fail_info->calls_failed_list_ptr);
				for (calls_counter = 0; calls_counter < calls_count; calls_counter++)
					{
					call_fail_ptr = (AtmT_Call_Failure_Reroute_Info *) op_prg_list_access (fail_info->calls_failed_list_ptr, calls_counter);

					if (call_fail_ptr->call_ref == call_ref)
						{
						call_fail_ptr->release_cause_value = cause;
						}
					}
				}
			}
		}
	
	FOUT;
	}


ATMC_EXPORT void
ams_atm_failure_signal_to_sigmod (Objid sigmod_objid, int failure_port, Objid failed_link_objid)
	{
	Ici* 			fail_iciptr;
	
	/** This function indicates to the signaling module	**/
	/** of a failure event and to reroute all VC's		**/
	FIN (ams_atm_failure_signal_to_sigmod (<args>));
	
	if (sigmod_objid != OPC_OBJID_INVALID)
		{
		/* Create the ICI */
		fail_iciptr = op_ici_create ("atm_conn_ici");
		
		/* Create an ATM call handle to maintain port information */
		op_ici_attr_set (fail_iciptr, "failed port", failure_port);
		
		op_ici_attr_set (fail_iciptr, "failed link", failed_link_objid);
		
		/* Install the ICI for the interrupt */
		op_ici_install (fail_iciptr);

		/* Send an interrupt to the signaling module	*/
		op_intrpt_force_remote (AMSC_ATM_FAILURE_EVENT, sigmod_objid);
		
		/* Destroy the ICI so it doesn't get associated with other interrupts 	*/
		op_ici_destroy (fail_iciptr);
		}
	
	FOUT;
	}

ATMC_EXPORT void
ams_atm_bgutil_tracer_segment_func (OmsT_Tracer_Segm_Info* segm_info_ptr, double old_pps, 
	double old_bps, double overhead, double cell_size, double PRG_ARG_UNUSED(min_segm_size), 
	void* info_ptr)
	{
	double 			pk_size;
	double          new_pps;
	double          new_bps;
	double          pps_ratio;
	int             aal_type;
		
    /** The function is used as a callback from oms_bgutil_segmentation_info_update(). **/
	/** It performs atm specific bgutil traffic segmentation and adds atm overhead.    **/ 
	/** Arguments must match those of the OmsT_Bgutil_Segmentation_Func type.          **/
	FIN (ams_atm_bgutil_tracer_segment_func (<args>));

	/* Calculate the average packet size. */
	pk_size = old_bps / old_pps;

	/* Obtain the all type from the info ptr. */ 
	aal_type = *((int *) info_ptr);
	
	/* Sanity check. */
	if ((cell_size - overhead) < 1.0 )
		{
		/* No room for data in the frame. */
		FOUT;
		}
		
	/* Always use constant packet sizes for ATM. */
	 segm_info_ptr->pk_size_pdf = OmsC_Bgutil_Constant;
		
	/* Add overhead and segment the packets.*/
	if ((pk_size + overhead) <= cell_size )
		{
		/* The packet size is smaller than 48 bytes. */
		
		/* Need to distinguish different AAL types.  */
		if (aal_type == 2)
			{
			/* AAL2 */
			/* Group packets together to fill the atm cell. The    */
			/* available data segment size is 47 bytes (376 bits). */
			/* Calculate how many packets we can fit into the data */
			/* segment provided each packet gets an extra 3 byte   */
			/* (24 bit) overhead.                                  */ 
			pps_ratio = floor (376.0 /(pk_size + 24.0));

			if (pps_ratio < 1.0)
				pps_ratio = 1.0;
			
			new_pps = old_pps / pps_ratio;
			new_bps = cell_size * new_pps;
			}
		else
			{
			/* All other AAL's */
			/* Create an atm cell for each packet. */
			new_pps = old_pps;
			new_bps = cell_size * new_pps;
			}
		}
	else
		{
		/* Calculate the number of atm cells */
		/* the packet will be segmented to.  */
		pps_ratio = pk_size /(cell_size - overhead); 
		
		/* There can be some precision errors when computing   */
		/* pk_size. For instance, in case of traffic defined   */
		/* on an ATM VC, we assume a pk size of 53 bytes in    */
		/* order to get the pps corresp. to a given bps. In    */
		/* this function, we reverse the computation: given    */
		/* bps and pps rates from the tracer, we compute the   */
		/* pk_size as their quotient. However, we may not get  */
		/* exactly 53 bytes - due to precision limits in float */
		/* representation, we may get 53 bytes + 1e(-7), which */
		/* may force us to accomodate the 53 bytes across two  */
		/* cells (the second mostly padded by AAL5). This would*/
		/* not be correct - instead, it is better to ignore    */
		/* a small difference betweeen the pk_size and 53 bytes*/
		/* In this implementation, we ignore a difference of   */
		/* less than 0.002*53 bytes that would otherwise make  */
		/* the pk_size bigger than the ATM cell size.          */		
		if ((pps_ratio - floor (pps_ratio) < 0.002))
			{
			/* Throw away a difference smaller than 0.002*ATM cell */
			/* size, as it can arise from float precision error.   */
			/* Note that 0.002*ATM cell size is a little less than */
			/* 1 bit, which places the error margin of this compu- */
			/* tation at less than 1 bit per packet. 			   */
			pps_ratio = floor (pps_ratio); 
			}
		else
			{
			/* The difference is too big to be ignored */
			pps_ratio = ceil (pps_ratio); 
			}
		
		
		new_pps = old_pps * pps_ratio;
		new_bps = cell_size * new_pps;
		}
		
	/* Set the new values in the list element. */
	segm_info_ptr->packets_multiplier = old_pps / new_pps;
	segm_info_ptr->bits_multiplier = old_bps / new_bps;
    
	
    FOUT;
    }

	
