/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/llm/llm_support.ex.c (47553 bytes, 1231 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the link closure of llm/llm_mac.pr.c (sim/modules/refport/CMakeLists.txt, "llm/llm_mac.pr.c's link closure").
 */
/**	LAN Layer Model Support Package			**/

/********************************************/
/*			Copyright (c) 1987-2008		*/
/*			by OPNET Technologies, Inc.		*/
/*			(A Delaware Corporation)		*/
/*		7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			  All Rights Reserved.			*/
/********************************************/

/* ---- (SECTION_INC) Include Directives ---- */
#include 	<stdio.h>
#include 	<stdlib.h>
#include	<string.h>
#include	<math.h>
#include	<opnet.h>
#include	"oms_pr.h"
#include	"llm_support.h"


/* -------- (SECTION_GD) Global Data -------- */
static List*	LlmI_Lan_Handle_Table = OPC_NIL;

/* ------- (SECTION LP) Local Prototypes ---- */
LlmT_Lan_Handle_Table_Elem*	llm_lan_handle_create (Objid lan_node_id);
Compcode					llm_lan_handle_entry_init (LlmT_Lan_Handle_Table_Elem* lan_handle_entry_ptr);


LlmT_Lan_Handle
llm_lan_handle_get (Objid lan_objid)
	{
	int							i, lan_table_size;
	LlmT_Lan_Handle_Table_Elem*	lan_table_elem_ptr;
	LlmT_Lan_Handle				lan_node_handle;
	LlmT_Lan_Handle_Table_Elem*	lan_table_entry_ptr;

	/** This function initializes the list to contain the LAN node	**/
	/**	handle (type LlmT_Lan_Handle) and its corresponding OPNET	**/
	/**	node object identifier. A new element in the list is added,	**/
	/**	if not already present for the passed in object identifier.	**/
	/**	The LAN handle corresponding to the node objid is returned.	**/
	FIN (llm_lan_handle_get (lan_objid));

	/*	Initialize the global LAN handle table, if not already done	*/
	if (LlmI_Lan_Handle_Table == OPC_NIL)
		LlmI_Lan_Handle_Table = op_prg_list_create ();

	/*	Search through the table to determine if the lan handle		*/
	/*	for the given node objid exists	in the table.				*/
	lan_table_size = op_prg_list_size (LlmI_Lan_Handle_Table);
	for (i = 0; i < lan_table_size; i++)
		{
		lan_table_elem_ptr = (LlmT_Lan_Handle_Table_Elem *) op_prg_list_access (LlmI_Lan_Handle_Table, i);
		
		/*	If the passed in object identifier matches, return the	*/
		/*	corresponding LAN handle.								*/
		if (lan_table_elem_ptr->lan_node_objid == lan_objid)
			{
			FRET (lan_table_elem_ptr->lan_handle);
			}
		}
	
	/*	A LAN Handle for this lan node does not exist in the global	*/
	/*	table. Create a new element to hold this node's information	*/
	lan_table_entry_ptr = llm_lan_handle_create (lan_objid);

	/*	Each element (of type LlmT_Lan_Handle_Table_Elem) contains	*/
	/*	the object identifier and the LAN handle.  Obtain the LAN	*/
	/*	handle -- this is the return value for this function.		*/ 
	lan_node_handle = lan_table_entry_ptr->lan_handle;

	/*	Insert the newly created element in the LAN handle table.	*/
	op_prg_list_insert (LlmI_Lan_Handle_Table, lan_table_entry_ptr, OPC_LISTPOS_TAIL);

	/*	Print LAN information if run under debug mode.				*/
	if (LLM_LAN_TABLE_PRINT)
		{
		llm_lan_table_print ();
		}
	
	/*	Return LAN handle.											*/
	FRET (lan_node_handle);
	}


LlmT_Lan_Handle_Table_Elem*
llm_lan_handle_create (Objid lan_node_id)
	{
	Compcode						lan_entry_init;	
	LlmT_Lan_Handle_Table_Elem*		lan_table_entry_ptr;

	/**																**/
	/**																**/
	FIN (llm_lan_handle_create (lan_node_id));

	/*	Allocate memory for storing LAN handle for a lan node.		*/
	lan_table_entry_ptr = (LlmT_Lan_Handle_Table_Elem* ) op_prg_mem_alloc (sizeof (LlmT_Lan_Handle_Table_Elem));
	
	/*	Update the contents of the newly created LAN descriptor.	*/
	lan_table_entry_ptr->lan_node_objid = lan_node_id;
	lan_table_entry_ptr->lan_handle = (LlmT_Lan_Handle) op_prg_mem_alloc (sizeof (LlmT_Lan_Desc));

	/*	The "lan_handle" element of the descriptor contains several	*/
	/*	sub-elements.  Initialize them individually.				*/
	lan_entry_init = llm_lan_handle_entry_init (lan_table_entry_ptr);

	/*	If a failure code got returned, then generate an error.		*/
	if (lan_entry_init == OPC_COMPCODE_FAILURE)
		{
		llm_error ("There should be exactly one process registered", 
				   "as a \"lan_mac\" process in the given node.", "");
		}

	/*	Return the newly created LAN descriptor element.			*/
	FRET (lan_table_entry_ptr);
	}


Compcode
llm_lan_handle_entry_init (LlmT_Lan_Handle_Table_Elem* lan_handle_entry_ptr)
	{
	char				lan_name [128];

	/**																**/
	/**																**/
	FIN (llm_lan_handle_entry_init (lan_handle_entry_ptr));


	/*	Initialize the internal member distribution to OPC_NIL.		*/ 
	/*	This will be set appropriately when internal member			*/
	/*	information is passed form the LAN layer.					*/
	lan_handle_entry_ptr->lan_handle->int_mem_dist_ptr = (Distribution *) OPC_NIL;

	/*	Create a hash table to store transport connection information	*/
	/*	(remote and local ports) for active workstation.				*/
	lan_handle_entry_ptr->lan_handle->trans_conn_table_ptr = prg_string_hash_table_create (1024, 512);
	
	/*	Obtain name for the LAN node.								*/
	op_ima_obj_attr_get (lan_handle_entry_ptr->lan_node_objid, "name", lan_name);
	strcpy (lan_handle_entry_ptr->lan_handle->lan_node_name, lan_name);

	/*	Set the LAN type of this LAN node.							*/
	lan_handle_entry_ptr->lan_handle->lan_type = LlmC_Lan_Type_Unspec;

	/*	Set the operational mode of this LAN node.					*/
	lan_handle_entry_ptr->lan_handle->lan_mac_technology =  LlmC_Lan_Technology_Unspec;

	/*	Set the operating spped of this LAN node.					*/
	lan_handle_entry_ptr->lan_handle->lan_speed = 0.0;

	/*	Initialize the last asigned workstation id.					*/
	lan_handle_entry_ptr->lan_handle->last_assigned_wkstn_id = LlmC_Unspec_Wkstn_Id;

	FRET (OPC_COMPCODE_SUCCESS);	
	}

Compcode
llm_lan_handle_update (LlmT_Lan_Handle lan_node_handle, int int_dev_count, int ext_dev_count,
	LlmT_Lan_Type lan_node_type, LlmT_Lan_Technology operation_mode,
	int in_strm, int out_strm, OpT_Int64 mac_address)
	{
	int						i;
	int						dev_tbl_id;

	/**	Creates and initilaizes the internal member data structure	**/
	/**	based on the total number of internal devices in the LAN	**/
	/**	node. It also sets the LAN type, LAN speed and operation	**/
	/**	mode. Returns Success.										**/
	FIN (llm_lan_handle_update (lan_node_handle, int_dev_count, ext_dev_count, 
		lan_node_type, operation_mode, in_strm, out_strm, mac_address));

	/*	Allocate meory for the lan device table. This table			*/
	/*	contains internal and external LAN member records.			*/
	lan_node_handle->device_list_size = int_dev_count + ext_dev_count;
	lan_node_handle->device_list_ptr = (LlmT_Lan_Dev_Record **) 
		op_prg_mem_alloc (lan_node_handle->device_list_size * sizeof (LlmT_Lan_Dev_Record *));

	/*	Load uniform distribution based on the total number of		*/
	/*	workstations and create a list to store information about	*/
	/*	each workstation in the LAN node. "-2" is because internal	*/
	/*	members count include servers.								*/
	lan_node_handle->int_mem_dist_ptr = op_dist_load ("uniform_int", 0.0, (int_dev_count - 2));
	
	/*	Initialize internal member data structure.					*/
	for (i = 0; i < int_dev_count; i++)
		{
		/*	Lan device table contains external members first.		*/
		dev_tbl_id = ext_dev_count + i;

		/*	Allocate memory for each record in the lan device table.*/
		lan_node_handle->device_list_ptr [dev_tbl_id] = (LlmT_Lan_Dev_Record *) op_prg_mem_alloc (sizeof (LlmT_Lan_Dev_Record));

		/*	Initialize all elements of internal member information	*/
		/*	data structure.											*/
		lan_node_handle->device_list_ptr [dev_tbl_id]->device_id	= i;		
		lan_node_handle->device_list_ptr [dev_tbl_id]->device_type	= LlmC_Lan_Int_Member;
		lan_node_handle->device_list_ptr [dev_tbl_id]->instrm		= in_strm;
		lan_node_handle->device_list_ptr [dev_tbl_id]->outstrm		= out_strm;
		lan_node_handle->device_list_ptr [dev_tbl_id]->mac_addr		= mac_address;
		}

	/*	Set LAN type and operational mode.							*/
	lan_node_handle->lan_type				= lan_node_type;
	lan_node_handle->lan_mac_technology		= operation_mode;

	/*	Set the operating spped of this LAN node.					*/
	switch (lan_node_handle->lan_type)
		{
		case LlmC_10BaseT:				lan_node_handle->lan_speed = 10000000.0;			break;
		case LlmC_100BaseT:				lan_node_handle->lan_speed = 100000000.0;			break;
		case LlmC_1000BaseX:			lan_node_handle->lan_speed = 1000000000.0;			break;
		case LlmC_FDDI:					lan_node_handle->lan_speed = 100000000.0;			break;
		case LlmC_Token_Ring_4Mbps:		lan_node_handle->lan_speed = 4000000.0;				break;
		case LlmC_Token_Ring_16Mbps:	lan_node_handle->lan_speed = 16000000.0;			break;
		default:						llm_error ("Invalid LAN type specified.", "", "");	break;
		}

	FRET (OPC_COMPCODE_SUCCESS)
	}


void
llm_random_wkstn_id_assign (LlmT_Lan_Handle lan_node_handle, int* wkstn_id_ptr)
	{	
	int					wkstn_id;

	/** Assigns worksation id randomly to each application session.		**/
	/**	If one is already specified when this function is called (e.g,	**/
	/**	from servers), then it updates the last workstation id which	**/
	/**	is used for storing the transport connection information in the	**/
	/**	transport connection table for this LAN handle.  Otherwise, the	**/
	/**	assignment is based on the workstation distribution.			**/
	FIN (llm_random_wkstn_id_assign (lan_node_handle, wkstn_id_ptr));

	/*	Check if a workstation ID is already passed in.					*/
	if (*wkstn_id_ptr == LlmC_Unspec_Wkstn_Id)
		{
		/*	A workstation identifier has not been specified. Obtain a	*/
		/*	workstation id from the loaded distribution for this LAN.	*/
		wkstn_id		= (int) op_dist_outcome (lan_node_handle->int_mem_dist_ptr);
		*wkstn_id_ptr   = wkstn_id;
		lan_node_handle->last_assigned_wkstn_id = wkstn_id;
		FOUT;
		}
	else
		{
		wkstn_id = *wkstn_id_ptr;
		lan_node_handle->last_assigned_wkstn_id = wkstn_id;
		}

	/*	Print LAN information if run under debug mode.					*/
	if (LLM_LAN_TABLE_PRINT)
		{
		llm_lan_table_print ();
		}

	FOUT;
	}

Compcode
llm_trans_new_session (LlmT_Lan_Handle lan_handle, int* wkstn_id_ptr, int remote_port, int loc_port)
	{
	static Pmohandle						trans_conn_rec_poolmem_handle = OPC_NIL;
	LlmT_Trans_Connection_Table_Elem*		trans_conn_info_ptr;
	void*									dummy_argument;
	char									key_str [512];
	
	/**	This function creats a transport connection record based 	**/
	/**	on the workstation on which the connection is being 		**/
	/**	opened and insert it in the transport connection table.		**/
	FIN (llm_trans_new_session (lan_handle, wkstn_id_ptr, remote_port, loc_port));
	
	/*	Allocate memory for transport connection record.			*/
	if (trans_conn_rec_poolmem_handle == OPC_NIL)
		{
		trans_conn_rec_poolmem_handle = op_prg_pmo_define ("LLM Trans Conn Table", sizeof (LlmT_Trans_Connection_Table_Elem), 32);
		}
	trans_conn_info_ptr = (LlmT_Trans_Connection_Table_Elem *) op_prg_pmo_alloc (trans_conn_rec_poolmem_handle);

	/*	Set the workstation identifier, local and remote port		*/
	/*	information in the trans connection table.					*/
	if (*wkstn_id_ptr == LlmC_Unspec_Wkstn_Id)
		{
		trans_conn_info_ptr->wkstn_id	= lan_handle->last_assigned_wkstn_id; 
		*wkstn_id_ptr					= lan_handle->last_assigned_wkstn_id;
		}
	else
		{
		trans_conn_info_ptr->wkstn_id	= *wkstn_id_ptr;
		}

	trans_conn_info_ptr->trans_local_port	= loc_port;
	trans_conn_info_ptr->trans_rem_port		= remote_port;

	/*	Prepare a string to create a "key" to store transport information.	*/
	sprintf (key_str, "local=%d,remote=%d",
		trans_conn_info_ptr->trans_local_port, trans_conn_info_ptr->trans_rem_port);
		
	/*	Insert transport connection information in the transport	*/
	/*	connection table.											*/
	prg_string_hash_table_item_insert (lan_handle->trans_conn_table_ptr, key_str, trans_conn_info_ptr, &dummy_argument);

	/*	Print diagnostic information if desired.					*/
	if (LLM_LAN_TABLE_PRINT)
		{
		llm_trans_conn_table_print (lan_handle);
		}

	FRET (OPC_COMPCODE_SUCCESS);
	}

LlmT_Trans_Connection_Table_Elem*
llm_trans_conn_record_get (LlmT_Lan_Handle lan_handle, int local_port, int remote_port)
	{
	LlmT_Trans_Connection_Table_Elem*	trans_conn_info_ptr = OPC_NIL;
	char								key_str [512];
	
	/**	Deallcate memory for transport connection record in the	**/
	/**	transport connection table.								**/
	FIN (llm_trans_conn_record_get (lan_handle, local_port, remote_port));

	/*	Prepare a string to create a "key" to retrive transport information.	*/
	sprintf (key_str, "local=%d,remote=%d", local_port, remote_port);
	
	if ((trans_conn_info_ptr = (LlmT_Trans_Connection_Table_Elem *)
		prg_string_hash_table_item_get (lan_handle->trans_conn_table_ptr, key_str)) != OPC_NIL)
		{
		FRET (trans_conn_info_ptr);
		}
	else
		{
		FRET (OPC_NIL);
		}
	} 

void
llm_trans_conn_record_free (LlmT_Lan_Handle lan_handle, int wkstn_id, 
	int remote_port, int local_port)
	{
	LlmT_Trans_Connection_Table_Elem*	trans_conn_info_ptr;
	char								key_str [512];
	/* void*								return_ptr;*/
	
	/**	Deallcate memory for transport connection record in the	**/
	/**	transport connection table.								**/
	FIN (llm_wkstn_record_free (lan_handle, wkstn_id, remote_port, local_port));

	/*	Prepare a string to create a "key" to retrive transport information.	*/
	sprintf (key_str, "local=%d,remote=%d", local_port, remote_port);

	/*	Insert a nil argument sorresponding to this key.	*/
	/* MKL debug */
	/* prg_string_hash_table_item_insert (lan_handle->trans_conn_table_ptr, key_str, OPC_NIL, &return_ptr);*/
	/*trans_conn_info_ptr = (LlmT_Trans_Connection_Table_Elem *) return_ptr;*/
	trans_conn_info_ptr = (LlmT_Trans_Connection_Table_Elem *) prg_string_hash_table_item_remove (lan_handle->trans_conn_table_ptr, key_str);

	/* Free the memory allocated to the retrieved transport record.	*/
	if (trans_conn_info_ptr != OPC_NIL)
		op_prg_mem_free (trans_conn_info_ptr);
	
	FOUT;
	} 


double 
llm_tx_delay_compute (LlmT_Lan_Handle lan_handle, double pksize)
	{					
	double			tx_delay;
	
	/** Calculates transmission delay based on the packet size and		**/
	/**	transmission datarate.											**/
	FIN (llm_tx_delay_compute (lan_handle, pksize));

	/*	Compute the transmission delay based on the LAN type.			*/
	tx_delay = pksize / lan_handle->lan_speed;

	FRET (tx_delay);
	}


/* ----- Shared LAN performance data build procedures. ----- */

void
llm_lan_performance_table_build (LlmT_Lan_Type lan_type, int num_stations, 
	double* load_gran_ptr, int* max_lan_perf_table_index_ptr,
	LlmT_Lan_Perf_Data_Record** shared_llm_perf_data_pptr)
	{
	static LlmT_Lan_Perf_Dbase*	lan_dbase_ptr;
	static Boolean				lan_dbase_created = OPC_FALSE;
	LlmT_Lan_Perf_Dbase*		temp_lan_dbase_ptr;

	/**	Creates LAN performance table (delay and packet loss ratios) based	**/
	/**	on the LAN type and the number of stations present in that LAN		**/
	/**	(the sum of the number of workstations specified in the LAN + one	**/
	/**	internal server in the LAN + all externally connected devices.)		**/
	/**	Memory is allocated for the table to be created and the contention	**/
	/**	delay is specified for each load value. The different load values	**/
	/**	are computes based on the LAN speed and the load_gran with which	**/
	/**	data has been provided in the performance specification CSV file.	**/
	FIN (llm_lan_performance_table_build (lan_type, num_stations, 
		load_gran_ptr, max_lan_perf_table_index_ptr, pkt_loss_ratio_table_pptr));

	/* If not already allocated, perform memory allocation to store LAN	*/
	/* performance data.												*/ 
	if (lan_dbase_created == OPC_FALSE)
		{
		/* Set flag to prevent re-initilization.	*/
		lan_dbase_created = OPC_TRUE;

		/* Allocate memory to store LAN performance data (e.g., contention	*/
		/* delay, packet loss ratio.) Create as many entries as the number	*/
		/* of supported LAN types. Each will be individually filled later.	*/
		lan_dbase_ptr = (LlmT_Lan_Perf_Dbase *) 
				op_prg_mem_alloc (LlmC_Supported_Lan_Count * sizeof (LlmT_Lan_Perf_Dbase));
		}

	/* Check if the performance data file for this LAN type has been read.  */
	/* If not, then read and store the specifications for future use (e.g., */
	/* to be used when different LANs call this function.)                  */
	if (lan_dbase_ptr [lan_type].perf_rec_read == OPC_FALSE)
		{
		/* This data will now be read and stored. Check flag to avoid	*/
		/* re-reading.													*/
		lan_dbase_ptr [lan_type].perf_rec_read = OPC_TRUE;

		/* Indicate the LAN type for this record.	*/
		lan_dbase_ptr [lan_type].lan_type = lan_type;

		/* Read the relevant file to get performance information.	*/
		/* This contains information about load, delay and packet	*/
		/* loss ratio for all the specified number of statiosn.		*/
		temp_lan_dbase_ptr = &(lan_dbase_ptr [lan_type]);
		llm_lan_perf_table_create (temp_lan_dbase_ptr);
		}
	else
		{
		temp_lan_dbase_ptr = &(lan_dbase_ptr [lan_type]);
		}

	/* Print this table if requested.	*/
	if (op_prg_odb_ltrace_active ("lan_perf_table") == OPC_TRUE)
		{
		temp_lan_dbase_ptr = &(lan_dbase_ptr [lan_type]);
		llm_lan_perf_table_print (temp_lan_dbase_ptr);
		}

	/* Build the information element required by the calling	*/
	/* LAN based on the number of stations present in that LAN.	*/
	llm_lan_perf_data_fill (temp_lan_dbase_ptr, num_stations, 
		&load_gran_ptr, &max_lan_perf_table_index_ptr,
		shared_llm_perf_data_pptr);

	FOUT;
	}


void
llm_lan_perf_table_create (LlmT_Lan_Perf_Dbase* lan_dbase_ptr)
	{
	char						filename [64];
	double						lan_speed;
	int							i, j, num_entries;
	int							line_index = 0;
	LlmT_Lan_Perf_Data*			perf_data_ptr;
	char*						perf_data_line;
	List*						perf_data_file_list_ptr;
	int							perf_data_file_list_size;
	List*						perf_data_line_list_ptr;
	List*						temp_lan_perf_data_list_ptr;
	int							temp_lan_perf_data_list_size;
	int							previous_station_count = -1;
	Boolean						list_sorting_required = OPC_FALSE;
	LlmT_Lan_Perf_Data*			temp_lan_data_ptr;

	/**	Parses the GDF/CSV file for LAN performance data for the given	**/
	/**	LAN technology and stores information in the supplied data		**/
	/** structure.														**/ 
	FIN (llm_lan_perf_table_create (lan_dbase_ptr));

	/* Based on the LAN type, determine the file to be read.	*/
	switch (lan_dbase_ptr->lan_type)
		{
		case LlmC_10BaseT:				strcpy (filename, "eth10T_perf_params");	lan_speed = 10000000.0; 	break;
		case LlmC_100BaseT:				strcpy (filename, "eth100T_perf_params");	lan_speed = 100000000.0; 	break;
		case LlmC_1000BaseX:			strcpy (filename, "eth1000X_perf_params");	lan_speed = 1000000000.0;	break;
		case LlmC_FDDI:					strcpy (filename, "fddi_perf_params");		lan_speed = 100000000.0; 	break;
		case LlmC_Token_Ring_4Mbps:		strcpy (filename, "tr4_perf_params");		lan_speed = 4000000.0; 		break;
		case LlmC_Token_Ring_16Mbps:	strcpy (filename, "tr16_perf_params");		lan_speed = 16000000.0;		break;
		default: break;
		}

	/* Read the appropriate file.	*/
	if ((perf_data_file_list_ptr = op_prg_gdf_read (filename)) == OPC_NIL)
		{
		/* Terminate simulation.	*/
		llm_error ("Unable to read LAN performance data file.", OPC_NIL, OPC_NIL);
		}
	else
		{
		/* Determine the number of lines in this list. These include some housekeeping	*/
		/* information also (like number of stations, load_gran.)						*/
		perf_data_file_list_size = op_prg_list_size (perf_data_file_list_ptr); 

		/* Create a temporary list list to hold read in data.	*/
		temp_lan_perf_data_list_ptr = op_prg_list_create ();

		/* Loop through each element and obtain performance information.	*/
		while (line_index < perf_data_file_list_size)
			{
			/* Access the i_th element.	*/
			perf_data_line = (char *) op_prg_list_access (perf_data_file_list_ptr, line_index);

			/* Check if this is a start of a new block. This is indicated	*/
			/* if the line reads "STATION COUNT".							*/
			if (strcmp (perf_data_line, "STATION COUNT") == 0)
				{
				/* Allocate memory to store this new block of data.	*/
				perf_data_ptr = (LlmT_Lan_Perf_Data *) op_prg_mem_alloc (sizeof (LlmT_Lan_Perf_Data));

				/* Access the next line. This is the station count for which the	*/
				/* subsequent lines will carry LAN performance data.				*/
				line_index++;
				perf_data_line = (char *) op_prg_list_access (perf_data_file_list_ptr, line_index);

				perf_data_line_list_ptr = op_prg_str_decomp (perf_data_line, ",");
				perf_data_ptr->station_count = atoi ((char *) op_prg_list_access (perf_data_line_list_ptr, 0));

				/* Update information to be used to check if list sorting is required.	*/
				/* The goal is to create the information elements such that they are	*/
				/* ordered w.r.t. the station count.									*/
				if (list_sorting_required == OPC_FALSE)
					{
					if (previous_station_count == -1)
						{
						previous_station_count = perf_data_ptr->station_count;
						}
					else
						{
						if (previous_station_count > perf_data_ptr->station_count)
							{
							list_sorting_required = OPC_TRUE;
							}
						else
							{
							previous_station_count = perf_data_ptr->station_count;
							}
						}
					}

				/* The next entry is for the load_gran with which the load is	*/
				/* being specified in the lines to follow.						*/
				line_index++;
				perf_data_line = (char *) op_prg_list_access (perf_data_file_list_ptr, line_index);
				perf_data_line_list_ptr  = op_prg_str_decomp (perf_data_line, ",");
				perf_data_ptr->load_gran = atof ((char *) op_prg_list_access (perf_data_line_list_ptr, 0));

				/* Based on the load_gran and the LAN speed, we know how many entries	*/
				/* to expect in the LAN performance data.								*/
				num_entries = (int) lan_speed / perf_data_ptr->load_gran;

				/* Allocate memory to store the LAN performance data records.	*/
				perf_data_ptr->perf_rec_ptr = (LlmT_Lan_Perf_Data_Record *) 
					op_prg_mem_alloc (num_entries * sizeof (LlmT_Lan_Perf_Data_Record));

				/* Move on to the next entry.	*/
				line_index++;

				/* Fill in the appropriate fields from the supplied data. Each record	*/
				/* provides contention delay and packet loss ratio information for the	*/
				/* given number of stations for different load values.					*/
				for (i = 0; i < num_entries; i++)
					{
					/* Access the i_th entry.	*/
					perf_data_line = (char *) op_prg_list_access (perf_data_file_list_ptr, i + line_index);
					perf_data_line_list_ptr = op_prg_str_decomp (perf_data_line, ",");
					perf_data_ptr->perf_rec_ptr [i].load
						= atof ((char*) op_prg_list_access (perf_data_line_list_ptr, 0));
					perf_data_ptr->perf_rec_ptr [i].service_time
						= atof ((char*) op_prg_list_access (perf_data_line_list_ptr, 1));
					perf_data_ptr->perf_rec_ptr [i].service_time_variance
						= atof ((char*) op_prg_list_access (perf_data_line_list_ptr, 2));
					perf_data_ptr->perf_rec_ptr [i].pkt_loss_ratio
						= atof ((char*) op_prg_list_access (perf_data_line_list_ptr, 3));
					}

				line_index += num_entries;
				}

			/* Insert this information record in a temporary list.	*/
			op_prg_list_insert (temp_lan_perf_data_list_ptr, perf_data_ptr, OPC_LISTPOS_TAIL);
			}

		/* Now that all the performance parameters file has been parsed:	*/
		/* 	1. Make sure that the list is in time-order.					*/
		/*	2. Update the supplied argument with the performance data.		*/
		if (list_sorting_required == OPC_TRUE)
			{
			op_prg_list_sort (temp_lan_perf_data_list_ptr, llm_perf_station_count_comp_proc);
			}

		/* How many entries (each entry corresponds to a station count)?	*/
		temp_lan_perf_data_list_size = op_prg_list_size (temp_lan_perf_data_list_ptr);

		/* Allocate memory for the table to be maintained by the calling function.	*/
		/* this will contain all the information this type of LAN needs to know to	*/
		/* provide performance metrics.												*/
		lan_dbase_ptr->total_entries = temp_lan_perf_data_list_size;
		lan_dbase_ptr->perf_data_ptr = (LlmT_Lan_Perf_Data *) 
					op_prg_mem_alloc (temp_lan_perf_data_list_size * sizeof (LlmT_Lan_Perf_Data));

		/* Fill in this data structure using the information available in the list.	*/
		for (i = 0; i < temp_lan_perf_data_list_size; i++)
			{
			/* Access the i_th element from the list.	*/
			temp_lan_data_ptr = (LlmT_Lan_Perf_Data *) op_prg_list_access (temp_lan_perf_data_list_ptr, i);

			/* Transfer contents from the temporary list to the data strcuture	*/
			/* supplied by the calling function.								*/
			lan_dbase_ptr->perf_data_ptr [i].station_count = temp_lan_data_ptr->station_count;
			lan_dbase_ptr->perf_data_ptr [i].load_gran     = temp_lan_data_ptr->load_gran;
			lan_dbase_ptr->perf_data_ptr [i].perf_rec_ptr  = (LlmT_Lan_Perf_Data_Record *) 
							op_prg_mem_alloc (num_entries * sizeof (LlmT_Lan_Perf_Data_Record));

			for (j = 0; j < num_entries; j++)
				{
				lan_dbase_ptr->perf_data_ptr [i].perf_rec_ptr [j].load
					= temp_lan_data_ptr->perf_rec_ptr [j].load;
				lan_dbase_ptr->perf_data_ptr [i].perf_rec_ptr [j].service_time
					= temp_lan_data_ptr->perf_rec_ptr [j].service_time;
				lan_dbase_ptr->perf_data_ptr [i].perf_rec_ptr [j].service_time_variance
					= temp_lan_data_ptr->perf_rec_ptr [j].service_time_variance;
				lan_dbase_ptr->perf_data_ptr [i].perf_rec_ptr [j].pkt_loss_ratio
					= temp_lan_data_ptr->perf_rec_ptr [j].pkt_loss_ratio;
				}
			}

		/* Deallocate memory not required anymore.	*/
		op_prg_list_free (temp_lan_perf_data_list_ptr);
		op_prg_mem_free (temp_lan_perf_data_list_ptr);
		}

	FOUT;
	}

int
llm_perf_station_count_comp_proc (const void* generic_perf_data_a_ptr, const void* generic_perf_data_b_ptr)
	{
	LlmT_Lan_Perf_Data* perf_data_a_ptr = OPC_NIL; 
	LlmT_Lan_Perf_Data* perf_data_b_ptr = OPC_NIL; 
	
	/** Performs comparison between the two input arguments to provide      **/
	/** information necessary for sorting the lists maintained for keeping  **/
	/** performance data in a station_count-ordered manner.					**/
	FIN (llm_perf_station_count_comp_proc (perf_data_a_ptr, perf_data_b_ptr));

	perf_data_a_ptr = (LlmT_Lan_Perf_Data*) generic_perf_data_a_ptr;
	perf_data_b_ptr = (LlmT_Lan_Perf_Data*) generic_perf_data_b_ptr;
	
	if (perf_data_a_ptr->station_count < perf_data_b_ptr->station_count)
		{
		/* Pointer a should be included closer to the head of the list. */
		FRET (1);
		}
	else if (perf_data_a_ptr->station_count > perf_data_b_ptr->station_count)
		{
		/* Pointer b should be included closer to the head of the list. */
		FRET (-1);
		}
	else 
		{
		FRET (0);
		}
	}


void
llm_lan_perf_data_fill (LlmT_Lan_Perf_Dbase* lan_dbase_ptr, int num_stations,
	double** load_gran_pptr, int** max_lan_perf_table_index_pptr,
	LlmT_Lan_Perf_Data_Record** shared_llm_perf_data_pptr)
	{
	int			j, num_entries;
	double		lan_speed;
	char		lan_type_name [32];
	double		low_cont_delay, high_cont_delay;
	double		low_pkt_loss_ratio, high_pkt_loss_ratio;
	int			lower_station_count, upper_station_count;
	int			low_index, high_index;
	LlmT_Lan_Perf_Data_Record*	shared_llm_perf_data_rec_ptr;
	double		low_cont_delay_var, high_cont_delay_var;

	/** Creates the contention delay and packet loss ratio table	**/
	/** for the specified number of stations.						**/
	FIN (llm_lan_perf_data_fill (eth10T_lan_dbase_ptr, num_stations,
		load_gran_pptr, max_lan_perf_table_index_pptr, shared_llm_perf_data_pptr));

	switch (lan_dbase_ptr->lan_type)
		{
		case LlmC_10BaseT:				strcpy (lan_type_name, "10BaseT LAN");				lan_speed = 10000000.0; 	break;
		case LlmC_100BaseT:				strcpy (lan_type_name, "100BaseT LAN");				lan_speed = 100000000.0; 	break;
		case LlmC_1000BaseX:			strcpy (lan_type_name, "1000BaseX LAN");			lan_speed = 1000000000.0;	break;
		case LlmC_FDDI:					strcpy (lan_type_name, "FDDI LAN");					lan_speed = 100000000.0; 	break;
		case LlmC_Token_Ring_4Mbps:		strcpy (lan_type_name, "Token Ring 4Mbps LAN");		lan_speed = 4000000.0; 		break;
		case LlmC_Token_Ring_16Mbps:	strcpy (lan_type_name, "Token Ring 16Mbps LAN");	lan_speed = 16000000.0;		break;
		default: break;
		}

	/* Find an entry in the performance database to match the specified	*/
	/* station count for the given LAN.									*/
	llm_lan_station_index_find (lan_dbase_ptr, num_stations, &low_index, &high_index);

	/* Allocate and fill up the performance table for service time and	*/
	/* packet loss ratio.												*/
	if (low_index == high_index)
		{
		/* We had a perfect match (meaning an entry existing for the	*/
		/* specified station count.)									*/
		num_entries = (int) lan_speed / lan_dbase_ptr->perf_data_ptr [low_index].load_gran;
		**load_gran_pptr = lan_dbase_ptr->perf_data_ptr [low_index].load_gran;

		/* Alloacte memory for the contention delay and packet loss	*/
		/* ratio tables.											*/
		shared_llm_perf_data_rec_ptr = (LlmT_Lan_Perf_Data_Record *) 
			op_prg_mem_alloc ((num_entries + 1) * sizeof (LlmT_Lan_Perf_Data_Record));

		/* Fill in the value for the contention delays and packet	*/
		/* loass ratios at different loads.							*/
		for (j = 0; j < (num_entries + 1); j++)
			{
			if (j == 0)
				{
				shared_llm_perf_data_rec_ptr [j].service_time = 0.0;
				shared_llm_perf_data_rec_ptr [j].service_time_variance = 0.0;
				shared_llm_perf_data_rec_ptr [j].pkt_loss_ratio = 0.0;

				/* Load distribution to represent this.	*/
				shared_llm_perf_data_rec_ptr [j].service_time_distptr = op_dist_load ("constant", 0.0, 0.0);
				}
			else
				{
				/* Determine the service delay and delay variation used to compute	*/
				/* the time in system for a given packet.							*/
				shared_llm_perf_data_rec_ptr [j].service_time = 
						lan_dbase_ptr->perf_data_ptr [low_index].perf_rec_ptr [j-1].service_time;
				shared_llm_perf_data_rec_ptr [j].service_time_variance = 
						lan_dbase_ptr->perf_data_ptr [low_index].perf_rec_ptr [j-1].service_time_variance;

				/* The service time for a packet to get serviced by the shared medium	*/
				/* is stored as a distribution to introduce randomness in the system.	*/
				shared_llm_perf_data_rec_ptr [j].service_time_distptr = 
						llm_support_dist_load (lan_dbase_ptr->lan_type, 
							shared_llm_perf_data_rec_ptr [j].service_time,
							shared_llm_perf_data_rec_ptr [j].service_time_variance);

				/* Determine the packet loss ratio, if applicable. Note that only	*/
				/* ethernet LAN types have the packet drop effect at heavy leads.	*/
				/* (this is due to the collitions in the shared ethernet LANs.)		*/
				if ((lan_dbase_ptr->lan_type == LlmC_10BaseT) ||
					(lan_dbase_ptr->lan_type == LlmC_100BaseT) ||
					(lan_dbase_ptr->lan_type == LlmC_1000BaseX))
					{
					shared_llm_perf_data_rec_ptr [j].pkt_loss_ratio = 
						lan_dbase_ptr->perf_data_ptr [low_index].perf_rec_ptr [j-1].pkt_loss_ratio;
					}
				}
			}
		}

	else if (low_index < high_index)
		{
		/* We do not have a perfect match for the specified station count.	*/
		/* Performance data will be determined based on interpolation		*/
		/* between the surrounding values (i.e., for low and high station	*/
		/* counts.)															*/
		num_entries = (int) lan_speed / lan_dbase_ptr->perf_data_ptr [low_index].load_gran;
		**load_gran_pptr = lan_dbase_ptr->perf_data_ptr [low_index].load_gran;

		/* Alloacte memory for the contention delay and packet loss	*/
		/* ratio tables.											*/
		shared_llm_perf_data_rec_ptr = (LlmT_Lan_Perf_Data_Record *) 
					op_prg_mem_alloc ((num_entries + 1) * sizeof (LlmT_Lan_Perf_Data_Record));

		/* Determine the upper and lower values of station count.	*/
		lower_station_count = lan_dbase_ptr->perf_data_ptr [low_index].station_count;
		upper_station_count = lan_dbase_ptr->perf_data_ptr [high_index].station_count;
	
		/* Fill in the tables.	*/
		for (j = 0; j < (num_entries + 1); j++)
			{
			if (j == 0)
				{
				shared_llm_perf_data_rec_ptr [j].service_time = 0.0;
				shared_llm_perf_data_rec_ptr [j].service_time_variance = 0.0;
				shared_llm_perf_data_rec_ptr [j].pkt_loss_ratio = 0.0;

				/* Load distribution to represent this.	*/
				shared_llm_perf_data_rec_ptr [j].service_time_distptr = op_dist_load ("constant", 0.0, 0.0);
				}
			else
				{
				low_cont_delay = lan_dbase_ptr->perf_data_ptr [low_index].perf_rec_ptr [j-1].service_time;
				high_cont_delay = lan_dbase_ptr->perf_data_ptr [high_index].perf_rec_ptr [j-1].service_time;
				shared_llm_perf_data_rec_ptr [j].service_time = low_cont_delay +
					(((high_cont_delay - low_cont_delay) / (upper_station_count - lower_station_count)) * 
					((upper_station_count - num_stations) / (num_stations - lower_station_count)));

				low_cont_delay_var = lan_dbase_ptr->perf_data_ptr [low_index].perf_rec_ptr [j-1].service_time_variance;
				high_cont_delay_var = lan_dbase_ptr->perf_data_ptr [high_index].perf_rec_ptr [j-1].service_time_variance;
				shared_llm_perf_data_rec_ptr [j].service_time_variance = low_cont_delay_var +
					(((high_cont_delay_var - low_cont_delay_var) / (upper_station_count - lower_station_count)) * 
					((upper_station_count - num_stations) / (num_stations - lower_station_count)));

				/* The service time for a packet to get serviced by the shared medium	*/
				/* is stored as a distribution to introduce randomness in the system.	*/
				shared_llm_perf_data_rec_ptr [j].service_time_distptr = 
						llm_support_dist_load (lan_dbase_ptr->lan_type, 
							shared_llm_perf_data_rec_ptr [j].service_time,
							shared_llm_perf_data_rec_ptr [j].service_time_variance);

				/* Determine the packet loss ratio, if applicable. Note that only	*/
				/* ethernet LAN types have the packet drop effect at heavy leads.	*/
				/* (this is due to the collitions in the shared ethernet LANs.)		*/
				low_pkt_loss_ratio = lan_dbase_ptr->perf_data_ptr [low_index].perf_rec_ptr [j-1].pkt_loss_ratio;
				high_pkt_loss_ratio = lan_dbase_ptr->perf_data_ptr [high_index].perf_rec_ptr [j-1].pkt_loss_ratio;
				shared_llm_perf_data_rec_ptr [j].pkt_loss_ratio = low_pkt_loss_ratio +
					(((high_pkt_loss_ratio - low_pkt_loss_ratio) / (upper_station_count - lower_station_count)) * 
					 ((upper_station_count - num_stations) / (num_stations - lower_station_count)));
				}
			}
		}

	/* Print diagnostic information, if needed.	*/
	if (op_prg_odb_ltrace_active ("lan_perf_table") == OPC_TRUE)
		{
		printf ("\n\n\tPrinting LAN performance table for station count = %d\n", num_stations);
		printf ("\t=======================================================\n\n");
		for (j = 0; j < (num_entries + 1); j++)
			{
			if (j == 0)
				{
				printf ("\t\tContention Delay     Variance              Packet Loss Ratio\n");
				printf ("\t\t----------------     --------              -----------------\n");
				}

			printf ("\t\t%2.10f         %2.15f     %2.10f\n", 
				shared_llm_perf_data_rec_ptr [j].service_time,
				shared_llm_perf_data_rec_ptr [j].service_time_variance,
				shared_llm_perf_data_rec_ptr [j].pkt_loss_ratio);
			}
		}

	/* Supply the created tables to the calling function.	*/
	**max_lan_perf_table_index_pptr = num_entries;
	*shared_llm_perf_data_pptr = shared_llm_perf_data_rec_ptr;

	FOUT;
	}


void
llm_lan_station_index_find (LlmT_Lan_Perf_Dbase* lan_dbase_ptr, int num_stations, 
	int* low_index_ptr, int* high_index_ptr)
	{
	int				i;

	/**	Determine the entry in the database to match the specified	**/
	/** station count. If a matching entry is not found, then the	**/
	/** lower and higher indices are returned.						**/
	FIN (llm_lan_station_index_find (lan_dbase_ptr, num_stations, low_index_ptr, high_index_ptr));

	/* Check the case it the specified station count is greater	*/
	/* than the maximum station count for which we have data.	*/
	if (num_stations > lan_dbase_ptr->perf_data_ptr [lan_dbase_ptr->total_entries - 1].station_count)
		{
		/* Return the index of the highest station count entry.	*/
		*low_index_ptr  = lan_dbase_ptr->total_entries - 1;
		*high_index_ptr = lan_dbase_ptr->total_entries - 1;

		FOUT;
		}
	else
		{
		/* Loop through the LAN performance data entries.	*/
		for (i = 0; i < lan_dbase_ptr->total_entries; i++)
			{
			if (num_stations == lan_dbase_ptr->perf_data_ptr [i].station_count)
				{
				*low_index_ptr = i;
				*high_index_ptr = i;

				break;
				}
			else if (num_stations < lan_dbase_ptr->perf_data_ptr [i + 1].station_count)
				{
				*low_index_ptr = i;
				*high_index_ptr = i + 1;

				break;
				}
			}
		}

	FOUT;
	}

Distribution*
llm_support_dist_load (LlmT_Lan_Type lan_type, double service_time, double service_time_variance)
	{
	Distribution* 		temp_dsptr;

	/** Loads the distribution used to generate service times	**/
	/** for servicing packets in the shared media.				**/
	FIN (llm_support_dist_load (node_lan_type, service_time, service_time_distptr));

	switch (lan_type)
		{
		case LlmC_10BaseT:
		case LlmC_100BaseT:
		case LlmC_1000BaseX:
			{
			/* For ethernet LANs, experiments showed that the service	*/
			/* time followed a "lognormal" distribution.				*/
			temp_dsptr = op_dist_load ("lognormal", service_time, service_time_variance);

			break;
			}

		default:
			break;
		}

	FRET (temp_dsptr);
	}


LlmT_Lan_Perf_Adj_Table* 
llm_lan_performance_adjustment_table_build (LlmT_Lan_Type lan_type)
	{
	char						filename [128];
	char*						perf_adj_data_line;
	int							base_packet_size;
	int							packet_size_gran;
	List*						perf_adj_data_file_lptr;
	List*						perf_adj_data_lptr;
	List*						perf_data_line_list_ptr;
	int							i, line_index = 0;
	int							perf_data_file_list_size;
	LlmT_Lan_Perf_Adj_Table*	perf_adj_data_ptr;
	LlmT_Lan_Perf_Adj_Table*	perf_adj_data_elem_ptr;
	LlmT_Lan_Perf_Adj_Table*	perf_adjustment_table_ptr;

	/** Since the LAN performance tables are built using a		**/
	/** single packet size value, we need an adjustment table	**/
	/** to approximately correct the contention delay and the	**/
	/** packet loss ratio values for different packet sizes.	**/
	FIN (llm_lan_performance_adjustment_table_build ());

	/* Allocate ememory for the adjustment tables.	*/
	perf_adjustment_table_ptr = (LlmT_Lan_Perf_Adj_Table *) 
		op_prg_mem_alloc (LlmC_Perf_Adj_Table_Entry_Count * sizeof (LlmT_Lan_Perf_Adj_Table));

	/* Based on the LAN type, determine the file to be read.	*/
	switch (lan_type)
		{
		case LlmC_10BaseT:		strcpy (filename, "eth10T_perf_adj_params");	break;
		case LlmC_100BaseT:		strcpy (filename, "eth100T_perf_adj_params");	break;
		case LlmC_1000BaseX:	strcpy (filename, "eth1000X_perf_adj_params");	break;
		default: break;
		}

	/* Read the appropriate file.	*/
	if ((perf_adj_data_file_lptr = op_prg_gdf_read (filename)) == OPC_NIL)
		{
		/* Terminate simulation.	*/
		llm_error ("Unable to read LAN performance data file.", OPC_NIL, OPC_NIL);
		}
	else
		{
		/* Determine the number of lines in this list. These include some housekeeping	*/
		/* information also (like number of stations, load_gran.)						*/
		perf_data_file_list_size = op_prg_list_size (perf_adj_data_file_lptr); 

		/* Create a temporary list list to hold read in data.	*/
		perf_adj_data_lptr = op_prg_list_create ();

		/* The first line contains the base packet size using which all	*/
		/* the adjustments have been made.								*/
		perf_adj_data_line = (char *) op_prg_list_access (perf_adj_data_file_lptr, line_index);
		line_index++;
		perf_data_line_list_ptr = op_prg_str_decomp (perf_adj_data_line, ",");
		base_packet_size = atoi ((char *) op_prg_list_access (perf_data_line_list_ptr, 0));

		/* The second line contains the packet size granularity using	*/
		/* which adjustments will be made.								*/
		perf_adj_data_line = (char *) op_prg_list_access (perf_adj_data_file_lptr, line_index);
		line_index++;
		perf_data_line_list_ptr = op_prg_str_decomp (perf_adj_data_line, ",");
		packet_size_gran = atoi ((char *) op_prg_list_access (perf_data_line_list_ptr, 0));

		/* Loop through each element and obtain performance information.	*/
		while (line_index < perf_data_file_list_size)
			{
			/* Access the next line.	*/
			perf_adj_data_line = (char *) op_prg_list_access (perf_adj_data_file_lptr, line_index);
			line_index++;

			/* Allocate memory to store this new block of data.	*/
			perf_adj_data_ptr = (LlmT_Lan_Perf_Adj_Table *) 
				op_prg_mem_alloc (sizeof (LlmT_Lan_Perf_Adj_Table));

			perf_data_line_list_ptr = op_prg_str_decomp (perf_adj_data_line, ",");
			perf_adj_data_ptr->packet_size = atoi ((char *) op_prg_list_access (perf_data_line_list_ptr, 0));
			perf_adj_data_ptr->cont_delay_adj = atof ((char *) op_prg_list_access (perf_data_line_list_ptr, 1));
			perf_adj_data_ptr->packet_loss_adj = atof ((char *) op_prg_list_access (perf_data_line_list_ptr, 2));

			/* Insert this information record in a temporary list.	*/
			op_prg_list_insert (perf_adj_data_lptr, perf_adj_data_ptr, OPC_LISTPOS_TAIL);
			}

		/* Allocate memory for the table to be maintained by the calling function.	*/
		/* this will contain all the information this type of LAN needs to know to	*/
		/* provide performance adjustment metrics.									*/
		perf_adjustment_table_ptr = (LlmT_Lan_Perf_Adj_Table *) 
				op_prg_mem_alloc (LlmC_Perf_Adj_Table_Entry_Count * sizeof (LlmT_Lan_Perf_Adj_Table));

		/* Fill in this data structure using the information available in the list.	*/
		for (i = 0; i < LlmC_Perf_Adj_Table_Entry_Count; i++)
			{
			/* Access the i_th element from the list.	*/
			perf_adj_data_elem_ptr = (LlmT_Lan_Perf_Adj_Table *) op_prg_list_access (perf_adj_data_lptr, i);

			/* Fill the contents of the performance adjustment table.	*/
			perf_adjustment_table_ptr [i].packet_size = perf_adj_data_elem_ptr->packet_size;
			perf_adjustment_table_ptr [i].cont_delay_adj = perf_adj_data_elem_ptr->cont_delay_adj;
			perf_adjustment_table_ptr [i].packet_loss_adj = perf_adj_data_elem_ptr->packet_loss_adj;
			}

		/* Deallocate memory not required anymore.	*/
		op_prg_list_free (perf_adj_data_lptr);
		op_prg_mem_free (perf_adj_data_lptr);
		}

	FRET (perf_adjustment_table_ptr);
	}

/* ----- Diagnostic printing procedures. ----- */

void
llm_lan_table_print ()
	{
	int							i, lan_table_size;
	LlmT_Lan_Handle_Table_Elem*	lan_table_elem_ptr;

	/**	Prints information for all lan nodes in the network.			**/
	FIN (llm_lan_table_print ());
	
	/*	Print table header.												*/
	printf ("\n         LAN Information			\n");
	printf ("         ===============			\n\n");
	
	/*	Obtain lan table size.											*/
	lan_table_size = op_prg_list_size (LlmI_Lan_Handle_Table);

	/*	Loop through the lan table print information for each LAN node.	*/
	for (i = 0; i < lan_table_size; i++)
		{
		/*	Obtain the i_th LAN information.							*/
		lan_table_elem_ptr = (LlmT_Lan_Handle_Table_Elem *) op_prg_list_access (LlmI_Lan_Handle_Table, i);

		printf (" %d.             LAN Node ID: %d\n", i+1, lan_table_elem_ptr->lan_node_objid);
		printf ("                   LAN Type: %d\n", lan_table_elem_ptr->lan_handle->lan_type);
		printf ("    Device Information: ");

		/*	Call procedure to print information for each workstation in */
		/*	each LAN.													*/
		llm_device_info_print (lan_table_elem_ptr->lan_handle);
		}

	FOUT;
	}


void 
llm_device_info_print (LlmT_Lan_Handle lan_handle)
	{
	int						i;
	char					status [32];

	/**	Print information for each active device for a given LAN node.	**/
	FIN (llm_device_info_print (lan_handle));

	/*	Obtain the device list size.									*/
	if (lan_handle->device_list_size == 0)
		printf ("No active devices in this LAN.\n\n");

	/*	Loop through the list to print information for each device		*/
	for (i = 0; i < lan_handle->device_list_size; i++)
		{
		/*	Print table header.											*/
		if (i == 0)
			{
			printf ("\n\n    Device ID   Device Type   Instrm  Outstrm  Mac Addr   \n");
			printf ("     ---------   ------------   -------  -------  --------    \n\n");
			}

		/*	Cache the device type.								*/
		if (lan_handle->device_list_ptr [i]->device_type == LlmC_Lan_Int_Member)
			strcpy (status, "Internal Member");
		else
			strcpy (status, "External Member");

		printf ("         %2d      %s    %2d      %2d   "OPC_INT64_FMT"    \n", lan_handle->device_list_ptr [i]->device_id, 
			status, lan_handle->device_list_ptr [i]->instrm, lan_handle->device_list_ptr [i]->outstrm, 
			lan_handle->device_list_ptr [i]->mac_addr);
		}

	FOUT;
	}

void 
llm_trans_conn_table_print (LlmT_Lan_Handle lan_handle)
	{
	int										i;
	int										trans_conn_tbl_size;
	PrgT_List*								item_list_ptr;
	LlmT_Trans_Connection_Table_Elem*		trans_conn_record_ptr;
	char*									key_str;
	
	/**	Prints information for the lan transport connction table.	**/
	FIN (llm_trans_conn_table_print (LlmT_Lan_Handle lan_handle));

	/*	Get the total number of entries in the hash table.	*/
	item_list_ptr = prg_string_hash_table_keys_get (lan_handle->trans_conn_table_ptr);
	trans_conn_tbl_size = op_prg_list_size (item_list_ptr);
	
	if (trans_conn_tbl_size == 0)
		printf ("No active transport connections in this LAN.\n\n");

	for (i = 0; i < trans_conn_tbl_size; i++)
		{
		/*	Print table header.											*/
		if (i == 0)
			{
			printf ("\n\n    Device ID   Remote Port   Local Port     \n");
			printf ("     ---------   ------------   -------   \n\n");
			}

		/*	For the i_th_key, determine the element and print transport information.	*/
		key_str = (char *) op_prg_list_access (item_list_ptr, i);
		if ((trans_conn_record_ptr = (LlmT_Trans_Connection_Table_Elem *)
			prg_string_hash_table_item_get (lan_handle->trans_conn_table_ptr, key_str)) != OPC_NIL)
			{
			printf ("         %5d      %5d    %5d \n", trans_conn_record_ptr->wkstn_id, 
				trans_conn_record_ptr->trans_rem_port, trans_conn_record_ptr->trans_local_port);
			}
		}
	
	FOUT;
	}


void
llm_lan_perf_table_print (LlmT_Lan_Perf_Dbase* lan_dbase_ptr)
	{
	int			i, j;
	char		lan_type_name [32];
	double		lan_speed;
	int			num_entries;

	/** Prints the table built to model shared LAN performance.	**/
	FIN (llm_lan_perf_table_print (lan_dbase_ptr));

	switch (lan_dbase_ptr->lan_type)
		{
		case LlmC_10BaseT:				strcpy (lan_type_name, "10BaseT LAN");				lan_speed = 10000000.0; 	break;
		case LlmC_100BaseT:				strcpy (lan_type_name, "100BaseT LAN");				lan_speed = 100000000.0; 	break;
		case LlmC_1000BaseX:			strcpy (lan_type_name, "1000BaseX LAN");			lan_speed = 1000000000.0;	break;
		case LlmC_FDDI:					strcpy (lan_type_name, "FDDI LAN");					lan_speed = 100000000.0; 	break;
		case LlmC_Token_Ring_4Mbps:		strcpy (lan_type_name, "Token Ring 4Mbps LAN");		lan_speed = 4000000.0; 		break;
		case LlmC_Token_Ring_16Mbps:	strcpy (lan_type_name, "Token Ring 16Mbps LAN");	lan_speed = 16000000.0;		break;
		default: break;
		}

	for (i = 0; i < lan_dbase_ptr->total_entries; i++)
		{
		/* Print header.	*/
		if (i == 0)
			{
			printf ("\n\n\tLAN Performance Table:\n");
			printf ("\t======================\n\n");
			}

		printf ("\n\tFor station count: %d\n", lan_dbase_ptr->perf_data_ptr [i].station_count);
		printf ("\t-----------------------\n");
		printf ("\t\tLoad          Contention Delay   Variance           Packet Loss Ratio\n\n");

		num_entries = (int) lan_speed / lan_dbase_ptr->perf_data_ptr [i].load_gran;

		for (j = 0; j < (num_entries + 1); j++)
			{
			if (j == 0)
				{
				printf ("\t\t%-9.2f    %-1.10f       %-2.15f     %-1.10f\n", 0.0, 0.0, 0.0, 0.0);
				}
			else
				{
				printf ("\t\t%-9.2f    %-1.10f      %-2.15f     %-1.10f\n", 
					lan_dbase_ptr->perf_data_ptr [i].perf_rec_ptr [j-1].load * lan_dbase_ptr->perf_data_ptr [i].load_gran, 
					lan_dbase_ptr->perf_data_ptr [i].perf_rec_ptr [j-1].service_time, 
					lan_dbase_ptr->perf_data_ptr [i].perf_rec_ptr [j-1].service_time_variance, 
					lan_dbase_ptr->perf_data_ptr [i].perf_rec_ptr [j-1].pkt_loss_ratio);
				}
			}
		}

	FOUT;
	}


void
llm_error (const char* msg1, const char* msg2, const char* msg3)
	{
	/**	Generates error message and ends simulation execution.			*/
	FIN (llm_error (msg1, msg2, msg3));

	op_sim_end ("Error in LLM support code (llm_support.ex.c.):", msg1, msg2, msg3);

	FOUT;
	}


