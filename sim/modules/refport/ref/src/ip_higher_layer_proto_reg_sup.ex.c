/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/ip/ip_higher_layer_proto_reg_sup.ex.c (15768 bytes, 395 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/** ip_higher_layer_proto_reg_sup.ex.c				**/

/****************************************/
/*      Copyright (c) 1987-2008		*/
/*      by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/


/** Include directives.	**/
#include <opnet.h>
#include <ip_notif_log_support.h>
#include <ip_higher_layer_proto_reg_sup.h>
#include <string.h>

/* Static variable used for maintaining higher layer protocol list.*/
static List				ip_higher_layer_protocol_id_table;

/* Log handles for protocol event messages.			*/
Log_Handle				ip_higher_layer_prot_register_warning_loghndl;

void
ip_higher_layer_proto_tbl_entry_add (const char* higher_layer_protocol_label_ptr,
	int* higher_layer_protocol_id_ptr, Boolean inet_address_supported)
	{
	static Boolean								ip_higher_layer_notif_log_handles_init = OPC_FALSE;
	IpT_Higher_Layer_Protocol_Id_Table_Entry	*higher_layer_protocol_entry_ptr;
	IpT_Higher_Layer_Protocol_Id_Table_Entry	*higher_layer_protocol_entry_new_ptr;
	int											higher_layer_protocol_list_size;
	int											i;
	static int									Higher_Layer_Cust_Proto_Id = IPC_INITIAL_HIGHER_LAYER_CUST_PROTO_ID;
	int											ip_proto_log_limit		= 25;
	
	/** Assigns a protocol id for the given higher layer protocol. This		**/
	/** function takes protocol id as a parameter and if a value of -1 is	**/
	/** passed, assigns and returns a unique protocol id for the given		**/
	/** higher layer protocol.												**/
	/** This includes the following cases:									**/
	/**  1.	Higher layer protocol is already registered:					**/
	/**		(a) If a protocol id of -1 is passed, returns the existing		**/
	/**		    protocol id for the given higher layer protocol.			**/
	/**		(b) If the given protocol id doesn't match with the id already	**/
	/**		    assigned to the given higher layer protocol, a log message	**/
	/**		    is generated and returns the already assigned protocol id.	**/
	/**	 2. Higher layer protocol is not registered yet:					**/
	/**		(a) If a protocol id of -1 is passed, registers this higher 	**/
	/**		    layer protocol, assigns a unique protocol id and returns	**/
	/**			a unique protocol id.										**/
	/**		(b)	For the given protocol id:									**/
	/**			(i) If the protocol id is already assigned to a different 	**/
	/**			    higher layer protocol, generates a log message, assigns	**/
	/**			    a new protocol id and returns it.						**/
	/**			(ii) If the given protocol id does not exist, assigns it to	**/
	/**			     the given higher layer protocol and returns the		**/
	/**			     assigned protocol id.									**/
	/** Note: This API also initlializes the log handle used to generate	**/
	/** log messages, the first time this API is called in a node.			**/
	FIN (Ip_Higher_Layer_Protocol_Register (higher_layer_protocol_label_ptr, higher_layer_protocol_id_ptr));

	if (ip_higher_layer_notif_log_handles_init == OPC_FALSE)
		{
		/* If present, obtain the values set for the maximum	*/
		/* number of log entries on a per "category" basis.		*/
		if (op_ima_sim_attr_exists (IPC_PROTO_LOG_LIMIT))
		    {
			op_ima_sim_attr_get (
				OPC_IMA_INTEGER, IPC_PROTO_LOG_LIMIT, &ip_proto_log_limit);
	    	}
	
		/* Initialize the log handle placeholder.				*/
		ip_higher_layer_prot_register_warning_loghndl	= op_prg_log_handle_create (
										OpC_Log_Category_Protocol,
										"IP",
										"Higher Layer Protocol Register",
										ip_proto_log_limit);

		/* Create the list which maintains the higher layer protocol label and its id.	*/
		prg_list_init (&ip_higher_layer_protocol_id_table);
	
		ip_higher_layer_notif_log_handles_init = OPC_TRUE;
		}
	
	/** Traverse through the table to check if the higher layer 	**/
	/** protocol is already assigned an id.							**/

	/* Determine the size of the table.	*/
	higher_layer_protocol_list_size = op_prg_list_size (&ip_higher_layer_protocol_id_table);

	for (i = 0; i < higher_layer_protocol_list_size; i++)
		{
		/* Obtain the i_th entry from the table.	*/
		higher_layer_protocol_entry_ptr = (IpT_Higher_Layer_Protocol_Id_Table_Entry *)
			op_prg_list_access (&ip_higher_layer_protocol_id_table, i);

		/* Check if this is the entry we are looking for.	*/ 
		if (strcmp (higher_layer_protocol_entry_ptr->higher_layer_protocol_label_ptr,
			higher_layer_protocol_label_ptr) == 0)
			{
			/* If a protocol id is not given, return the assigned protocol id.	*/
			if (*higher_layer_protocol_id_ptr == -1)
				{
				/* Return the id assigned to this protocol label.	*/
				*higher_layer_protocol_id_ptr = higher_layer_protocol_entry_ptr->higher_layer_protocol_id;

				FOUT;
				}
			
			/* A protocol id has been given. Check if the protocol ids match.	*/
			if (*higher_layer_protocol_id_ptr != higher_layer_protocol_entry_ptr->higher_layer_protocol_id)
				{
				/* Higher layer protocol is already registered with a		*/
				/* different protocol id. Generate a log message.			*/
				ipnl_protwarn_higher_layer_proto_already_registered (higher_layer_protocol_label_ptr,
					higher_layer_protocol_entry_ptr->higher_layer_protocol_id, *higher_layer_protocol_id_ptr);

				/* Return the id assigned to this protocol label.	*/
				*higher_layer_protocol_id_ptr = higher_layer_protocol_entry_ptr->higher_layer_protocol_id;
				}
			
			FOUT;		
			}
		}

	/** The higher layer protocol is not assigned an id yet. 	**/
	/** Create an entry for this protocol and assign a unique	**/
	/** protocol id for it.										**/

	/* Create a table entry.	*/
	higher_layer_protocol_entry_new_ptr = (IpT_Higher_Layer_Protocol_Id_Table_Entry *)
		op_prg_mem_alloc (sizeof (IpT_Higher_Layer_Protocol_Id_Table_Entry));

	/* Check if memory has been allocated */
	if (higher_layer_protocol_entry_new_ptr == OPC_NIL)
		{
		/* Memory is not allocated. Report an error message and terminate the simulation */
		op_sim_end ("Error in IP datagram support code: ",
			"Could not allocate memory for IpT_Higher_Layer_Protocol_Id_Table_Entry data structure.",
			OPC_NIL, OPC_NIL);
		}

	/* Allocate memory for the protocol label field of this entry.	*/
	higher_layer_protocol_entry_new_ptr->higher_layer_protocol_label_ptr = (char *)
		op_prg_mem_alloc ((strlen (higher_layer_protocol_label_ptr) + 1) * sizeof (char));

	/* Check if memory has been allocated */
	if (higher_layer_protocol_entry_new_ptr->higher_layer_protocol_label_ptr == OPC_NIL)
		{
		/* Memory is not allocated. Report an error message and terminate the simulation */
		op_sim_end ("Error in IP datagram support code: ",
			"Could not allocate memory for higher layer protocol label field.", OPC_NIL, OPC_NIL);
		}
	
	/* Set the protocol label field of this entry.	*/
	strcpy (higher_layer_protocol_entry_new_ptr->higher_layer_protocol_label_ptr,
		higher_layer_protocol_label_ptr);
	
	/* Also set the inet_address_supported field in the structure.	*/
	higher_layer_protocol_entry_new_ptr->inet_address_supported = inet_address_supported;

	/**	Check if protocol id is given. The following cases should	**/
	/** be considered.												**/
	/**		1.	If no id is passed (i.e., -1), assign a unique id	**/
	/**			and return it.										**/
	/**		2.	If an existing protocol id is passed, assign a new	**/
	/**			unique protocol id and generate a log message.		**/
	/**		3.	If a new protocol id is passed assign this value and**/
	/**			return it.											**/

	/* Check if a value is passed.	*/
	if (*higher_layer_protocol_id_ptr == -1)
		{
		/* Assign a	protocol id for this protocol.					*/
		higher_layer_protocol_entry_new_ptr->higher_layer_protocol_id = Higher_Layer_Cust_Proto_Id;

		/* Return the id assigned to this protocol.	*/
		*higher_layer_protocol_id_ptr = Higher_Layer_Cust_Proto_Id;

		/* Insert this entry in the table.	*/
		op_prg_list_insert (&ip_higher_layer_protocol_id_table, higher_layer_protocol_entry_new_ptr,
			OPC_LISTPOS_TAIL);

		/* Increment the higher layer custom protocol id value for new assignments.	*/ 
		Higher_Layer_Cust_Proto_Id++;
		
		FOUT;	
		}
	else
		{
		/* Check if this id is already assigned.	*/
		for (i=0; i < higher_layer_protocol_list_size; i++)
			{
			/* Obtain the i_th entry from the table.	*/
			higher_layer_protocol_entry_ptr = (IpT_Higher_Layer_Protocol_Id_Table_Entry *)
				op_prg_list_access (&ip_higher_layer_protocol_id_table, i);

			if(higher_layer_protocol_entry_ptr->higher_layer_protocol_id == *higher_layer_protocol_id_ptr)
				{
				/* This id is assigned to a different protocol. Assign a new id.	*/
				higher_layer_protocol_entry_new_ptr->higher_layer_protocol_id = Higher_Layer_Cust_Proto_Id;

				/* Generate a log message.	*/
				ipnl_protwarn_higher_layer_proto_register_id_exists (higher_layer_protocol_label_ptr,
					*higher_layer_protocol_id_ptr, higher_layer_protocol_entry_ptr->higher_layer_protocol_label_ptr,
					Higher_Layer_Cust_Proto_Id);

				/* Return the id assigned to this protocol.	*/
				*higher_layer_protocol_id_ptr = Higher_Layer_Cust_Proto_Id;
				
				/* Insert this entry in the table.	*/
				op_prg_list_insert (&ip_higher_layer_protocol_id_table, higher_layer_protocol_entry_new_ptr,
					OPC_LISTPOS_TAIL);
				
				/* Increment the higher layer custom protocol id value for new assignments.	*/ 
				Higher_Layer_Cust_Proto_Id++;
				
				FOUT;
				}
			}
		
		/* This id is not yet assigned to any higher layer	*/
		/* protocol, assign this protocol id to the given 	*/
		/* higher layer protocol.							*/
		higher_layer_protocol_entry_new_ptr->higher_layer_protocol_id = *higher_layer_protocol_id_ptr;
		
		/* Insert this entry in the table.	*/
		op_prg_list_insert (&ip_higher_layer_protocol_id_table, higher_layer_protocol_entry_new_ptr,
			OPC_LISTPOS_TAIL);
		
		/* Update the value of Higher_Layer_Cust_Proto_Id based	*/
		/* on the value of the protocol id assigned now.		*/
		if (*higher_layer_protocol_id_ptr >= Higher_Layer_Cust_Proto_Id)
			{
			Higher_Layer_Cust_Proto_Id = *higher_layer_protocol_id_ptr + 1;
			}
		
		FOUT;
		}
	}

int
ip_higher_layer_proto_id_find (const char* protocol_label_ptr, Boolean* inet_addr_supported_ptr)
	{
	PrgT_List_Cell	* cell_ptr;
	
	/** This function returns the protocol id for the given	**/
	/** protocol label. If the given protocol label is not	**/
	/**	found, this function returns IpC_Protocol_Unspec.	**/
	FIN (ip_higher_layer_proto_id_find (protocol_label_ptr, inet_addr_supported_ptr));

	/** Traverse through the table to locate the entry for	**/
	/** the given higher layer protocol label.				**/
	cell_ptr = prg_list_head_cell_get (&ip_higher_layer_protocol_id_table);
	while (cell_ptr)
		{
		IpT_Higher_Layer_Protocol_Id_Table_Entry * higher_layer_protocol_entry_ptr =
			(IpT_Higher_Layer_Protocol_Id_Table_Entry *) prg_list_cell_data_get (cell_ptr);

		/* Check if this entry matches the given higher layer protocol label.	*/
		if (strcmp (higher_layer_protocol_entry_ptr->higher_layer_protocol_label_ptr, protocol_label_ptr) == 0)
			{
			/* We found the entry for the given higher layer	*/
			/* protocol label. Return the protocol id assigned 	*/
			/* to it.											*/

			/* Fill in the value of the inet_address_supported	*/
			/* flag.											*/
			*inet_addr_supported_ptr = higher_layer_protocol_entry_ptr->inet_address_supported;

			FRET (higher_layer_protocol_entry_ptr->higher_layer_protocol_id);
			}
		cell_ptr = prg_list_cell_next_get (cell_ptr);
		}

	/* No entry is found for the given higher layer protocol label. Return IpC_Protocol_Unspec.	*/
	FRET (IpC_Protocol_Unspec);
	}


const char*
ip_higher_layer_proto_name_find (int protocol_id)
	{
	PrgT_List_Cell	* cell_ptr;
	
	/** This function returns the protocol label for the given	**/
	/** protocol id. If the protocol id is not found, returns	**/
	/** OPC_NIL. Note that the return value is made const so	**/
	/** that the value can not be modified by the client side	**/
	/** of this package.										**/
	FIN (ip_higher_layer_proto_name_find (protocol_id));

	/** Traverse through the table to locate the entry for the	**/
	/** given higher layer protocol id.							**/
	cell_ptr = prg_list_head_cell_get (&ip_higher_layer_protocol_id_table);
	while (cell_ptr)
		{
		IpT_Higher_Layer_Protocol_Id_Table_Entry * higher_layer_protocol_entry_ptr =
			(IpT_Higher_Layer_Protocol_Id_Table_Entry *) prg_list_cell_data_get (cell_ptr);

		/* Check if this entry matches the given protocol id.	*/
		if (higher_layer_protocol_entry_ptr->higher_layer_protocol_id == protocol_id)
			{
			/* We found the entry for the given higher layer	*/
			/* protocol id. Return the protocol label assigned	*/
			/* to it.											*/
			FRET (higher_layer_protocol_entry_ptr->higher_layer_protocol_label_ptr);
			}
		cell_ptr = prg_list_cell_next_get (cell_ptr);
		}
	
	/* No higher layer protocol with the given id is found. Return OPC_NIL.*/
	FRET (OPC_NIL);
	}

void                    
ipnl_protwarn_higher_layer_proto_already_registered (const char* higher_layer_protocol_label_ptr,
	int higher_layer_protocol_id, int invalid_higher_layer_protocol_id)
    {
	
    /** Generates a notification log message to indicate that	**/
    /**	the higher layer protocol is already registered with a	**/
    /** different protocol id.									**/
	FIN (ipnl_protwarn_higher_layer_proto_already_registered (higher_layer_protocol_label_ptr,
		higher_layer_protocol_id, invalid_higher_layer_protocol_id));

	op_prg_log_entry_write (
		ip_higher_layer_prot_register_warning_loghndl,
		"WARNING(S):\n"
		" Can not register the higher layer\n"
		" protocol %s with the given protocol\n"
		" id [%d].\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" Higher layer protocol %s is\n"
		" already registered with %d as its\n"
		" protocol id.\n"
		"\n"
		"ACTION(S):\n"
		" Returning [%d] as the protocol id\n"
		" for the higher layer protocol %s.\n"
		"\n"
		"SUGGESTION(S):\n"
		" For the higher layer protocol %s,\n"
		" use [%d] as the protocol id.\n"
		"\n",
		higher_layer_protocol_label_ptr, invalid_higher_layer_protocol_id,
		higher_layer_protocol_label_ptr, higher_layer_protocol_id, higher_layer_protocol_id,
		higher_layer_protocol_label_ptr, higher_layer_protocol_label_ptr, higher_layer_protocol_id);

	FOUT;
	}

void                    
ipnl_protwarn_higher_layer_proto_register_id_exists (const char* new_higher_layer_protocol_label_ptr,
	int exist_higher_layer_protocol_id, const char* exist_higher_layer_protocol_label_ptr,
	int new_higher_layer_protocol_id)
    {
	
    /** Generates a notification log message to indicate that	**/
    /**	the higher layer protocol is being registered with an	**/
    /** existing protocol id.									**/
	FIN (ipnl_protwarn_higher_layer_proto_register_id_exists (new_higher_layer_protocol_label_ptr,
		exist_higher_layer_protocol_id, exist_higher_layer_protocol_label_ptr, new_higher_layer_protocol_id));

	op_prg_log_entry_write (
		ip_higher_layer_prot_register_warning_loghndl,
		"WARNING(S):\n"
		" Can not register the given higher layer\n"
		" protocol %s with the given \n"
		" protocol id of [%d].\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" Protocol id [%d] is assigned to a\n"
		" different higher layer protocol,\n"
		" [%s].\n"
		"\n"
		"ACTION(S):\n"
		" Assigning %d as the protocol id\n"
		" to the higher layer protocol\n"
		" %s and returning this id.\n"
		"\n"
		"SUGGESTION(S):\n"
		" For the higher layer protocol %s,\n"
		" use [%d] as the protocol id.\n"
		"\n",
		new_higher_layer_protocol_label_ptr, exist_higher_layer_protocol_id,
		exist_higher_layer_protocol_id, exist_higher_layer_protocol_label_ptr,
		new_higher_layer_protocol_id, new_higher_layer_protocol_label_ptr,
		new_higher_layer_protocol_label_ptr, new_higher_layer_protocol_id);

	FOUT;

	}
