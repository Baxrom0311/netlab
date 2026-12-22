/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_rr.ex.c (19548 bytes, 586 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* oms_rr.ex.c	*/

/****************************************/
/*      Copyright (c) 1986-2008		*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/** This package is used to manage the route-record functionality	**/
/** used by standard models. IP, Fibre Channel (FC) and MPLS model	**/
/** suites record the routes traversed by flows and LSPs.			**/
/**																	**/	
/** USERS MUST FOLLOW THESE STEPS IN ORDER TO RECORD ROUTES: 		**/
/** 1) Define the callback function that will record the route in	**/
/**    the correct data structure (details below)					**/
/** 2) Register the callback function that will record the routes	**/
/**    using the correct packet format (details below).				**/
/** 3) Set the flag OMSC_RR_ENCAP_FLAG_INDEX on the packet whose	**/
/**    route will be recorded.										**/
/** 4) Include oms_rr as an external file in the process model that	**/
/**    builds and sends out the packet on which the user wishes to	**/
/**    record the route.											**/		
/**																	**/

/* 		DESCRIPTION OF THE CALLBACK FUNCTION			*/
/* The callback function has following input arguments.	*/
/* 1. The packet in which the route must be recorded.	*/
/*    The oms_rr package will get this packet out of 	*/
/*	  the link layer packet using op_pk_encap_pk_access.*/
/*    The format of the packet asking for RR must be	*/
/*    the same as the string used to register the call-	*/
/*    callback during initialization. This string is	*/
/*    used as the key to the hash table in which the	*/
/* 	  the function pointers are stored.					*/
/* 2. The character string that will be appended to the	*/
/*    the route information currently present. In the	*/
/*    pipeline stages, this corresponds to the string	*/
/*	  <node_name, link_name>. If the packet is dropped	*/
/* 	  in the pipeline stages, then this string is set	*/
/*    "Incomplete". Users can display their own strings	*/
/* 	  by calling oms_rr_info_update with their own		*/
/* 	  arguments. One such caller is ip_rte_dgram_discard*/	
/* 	  function in ip_rte_support.ex.c.					*/
/*3. The third argument is a state that can be 			*/
/*   associated with the registration and that will be	*/
/*   passed by oms_rr to the callback. This is not 		*/
/*   currently being used by existing clients of oms_rr	*/
/*														*/	
/* IT IS THE RESPONSIBILITY OF THE CALLBACK FUNCTION	*/
/* TO RECORD THE STRING IN THE CORRECT DATA STRUCTURE	*/
/* AND FREE ALL MEMORY ASSOCIATED WITH THE PACKET, 		*/
/* SINCE OMS_RR PASSES A COPY OF THE ORIGINAL PACKET	*/
/* TO THE CALLBACK.										*/



/* Define a symbolic constant for export. */
#define OMSC_EXPORT     DLLEXPORT

#include <string.h>
#include <oms_rr.h>

#define LTRACE_ACTIVE (op_prg_odb_ltrace_active ("oms_rr"))

EXTERN_C_BEGIN

/* Copy proc to be used to set the structure of type 		*/
/* OmsT_Pkt_RR_Info in the numbered field.					*/
OMSC_EXPORT void*
oms_rr_info_copy_proc (void* orig_struct_ptr, unsigned size);

/* Destroy proc to be used to set the structure of type		*/
/* OmsT_Pkt_RR_Info in the numbered field.					*/
OMSC_EXPORT void
oms_rr_info_destroy_proc (void* orig_struct_ptr);

EXTERN_C_END
	
/* ---- (SECTION_DT) DATA TYPES ---- */

typedef struct
	{
	OmsT_Rr_Callback_Func func_ptr;
	void* state_ptr;
	} OmsT_Rr_Callback_Info;	

typedef struct OmsT_Pkt_RR_Info
	{
	List							route_data_list;
	OmsT_Ext_File_Handle			rte_file_handle;
	} OmsT_Pkt_RR_Info;	


/* Hash table used to store callback functions for different	*/
/* technologies.												*/
static PrgT_String_Hash_Table*	OmsC_Rr_Callback_Hash_Table_Ptr = OPC_NIL;

/* Callback information object for each requestor.	*/
static Pmohandle				rr_callback_info_pmh;

static Boolean					init_done					= OPC_FALSE;

/*  ----------- (SECTION_FUNC) Functions ------------------ */

void 
oms_rr_callback_register (const char* pkt_fmt, OmsT_Rr_Callback_Func func_ptr, void* state_ptr)
	{
	
	OmsT_Rr_Callback_Info*	callback_info_ptr		= OPC_NIL;
	void*					old_contents_ptr		= OPC_NIL;
	
	/** This function is called by various packages that 	**/
	/** are interested in recording routes. Each package	**/
	/** registers a callback function that will record the	**/
	/** route information in the appropriate data structure	**/
	/** for that protocol.									**/	
	/* Users of oms_rr must register the function they want	*/
	/* to use for recording the route. The purpose of this	*/
	/* is to be able to record routes in any custom data	*/
	/* structure in any packet format without making oms	*/
	/* aware of all the details of these data structures.	*/
	/*														*/		
	/* The following inputs must be provided at the time of	*/
	/* registration:										*/
	/* 1. Key: This is a unique string that identifies the	*/
	/*    recording function (callback) to use on a packet.	*/
	/*    THIS KEY MUST CORRESPOND TO THE PACKET FORMAT OF	*/
	/* 	  OF THE PACKET THAT IS RECORDING THE ROUTE.		*/
	/* 2. Callback: Pointer to the function that will be	*/
	/*    used for recording the route. The function is		*/
	/*    described in detail above.						*/
	/* 3. State: A user defined state that will be noted	*/
	/*    by oms_rr and passed to the callback function 	*/
	/*    during each invocation. This is not currently		*/
	/*    being used by any client of oms_rr.				*/
	/*														*/
	/* IT IS THE RESPONSIBILITY OF THE CALLBACK FUNCTION	*/
	/* TO RECORD THE STRING IN THE CORRECT DATA STRUCTURE.	*/

	FIN (oms_rr_callback_register (pkt_fmt, func_ptr, state_ptr));
	
	if (!init_done)
		{
		/* Create the hash table. The number of protocols using		*/
		/* this package is not very high. So the size of the		*/
		/* table (arg0) is kept at 10. Also, the key string that	*/
		/* will be used will be the format of the packet that will	*/
		/* be storing the recorded route. Hence the characters used	*/
		/* for computing the key (arg1) is kept proportional to  	*/
		/* typical packet formats (not very high).					*/
		
		OmsC_Rr_Callback_Hash_Table_Ptr = prg_string_hash_table_create (10, 10);
		
		/* We will use pooled memory to build objects to be stored	*/
		/* in the hash table. The objects are function pointers.	*/
		/* Not many objects are expected. Hence the number of units	*/
		/* to request from the OS in one instance (last arg) is not	*/
		/* very high.												*/
		
		rr_callback_info_pmh = op_prg_pmo_define ("oms_rr_callback", 
			sizeof (OmsT_Rr_Callback_Info), 10);
	
		init_done = OPC_TRUE;
		
		if (LTRACE_ACTIVE)
			op_prg_odb_print_major ("OMS_RR", "Initializing data structures", OPC_NIL);
		
		}
	
	/* Make a copy of the func_ptr to store in the hash table.		*/
	callback_info_ptr = (OmsT_Rr_Callback_Info *) op_prg_pmo_alloc (rr_callback_info_pmh);
	callback_info_ptr->func_ptr = func_ptr;
	callback_info_ptr->state_ptr = state_ptr;
	prg_string_hash_table_item_insert (OmsC_Rr_Callback_Hash_Table_Ptr,
								pkt_fmt,
								(void *) callback_info_ptr,
								&old_contents_ptr);
	
	if (LTRACE_ACTIVE)
		op_prg_odb_print_major ("OMS_RR", "Registering route record callback for", pkt_fmt, OPC_NIL);
	
	FOUT;
	}

static OmsT_Pkt_RR_Info* 
oms_rr_pkt_info_create (void)
	{
	static Boolean 		first_time = OPC_TRUE;
	static Pmohandle	pmh;
	OmsT_Pkt_RR_Info*	info_ptr;
	FIN (oms_rr_pkt_info_create ());

	if (first_time)
		{
		first_time = OPC_FALSE;
		pmh = op_prg_pmo_define ("OmsT_Pkt_RR_Info", sizeof (OmsT_Pkt_RR_Info), 32);
		}
	info_ptr = (OmsT_Pkt_RR_Info *) op_prg_pmo_alloc (pmh);
	op_prg_list_init (&info_ptr->route_data_list);

	FRET (info_ptr);
	}

static Compcode
oms_rr_route_pkt_get (Packet* pkptr, Packet** inner_pkpptr, char** pk_fmt_ptr)
	{
	List*					pk_fmt_lptr			= OPC_NIL;
	char*					pk_fmt				= OPC_NIL;
	int						num_formats			= 0;
	int						format_index		= 0;
	Compcode				status				= OPC_COMPCODE_FAILURE;
	Packet*					inner_pkptr			= OPC_NIL;	

	/* Get the actual packet that is interested in the route record.	*/
	FIN (oms_rr_route_pkt_get ());

	/* Check for different types of packets.			*/
	/* We can use all the keys (packet formats) that	*/
	/* have been used in the callback registration to	*/
	/* find which particular packet is requesting the	*/
	/* route record.									*/
	pk_fmt_lptr = prg_string_hash_table_keys_get (OmsC_Rr_Callback_Hash_Table_Ptr);
	
	num_formats = op_prg_list_size (pk_fmt_lptr);
	
	/* Loop through all the packet formats that have	*/
	/* requested for route record.						*/
	for (format_index = 0; format_index < num_formats; format_index++)
		{
		pk_fmt = (char *) op_prg_list_remove (pk_fmt_lptr, OPC_LISTPOS_HEAD);
		
		/* Try to see if this format is encapsulated inside the given	*/
		/* packet. Note that the format may belong to the outer packet	*/
		/* itself. The KP recursively looks inside the packet to see	*/
		/* if the packet is present.									*/
		status = op_pk_encap_pk_access (pkptr, pk_fmt, &inner_pkptr);
		
		/* If this packet format is the one, and we have found the	*/
		/* required packet, then we do not need to look further.	*/
		if (status == OPC_COMPCODE_SUCCESS)
			{
			*inner_pkpptr = inner_pkptr;
			*pk_fmt_ptr = pk_fmt;
			break;
			}
		else
			op_prg_mem_free (pk_fmt);
		
		/* Otherwise, we move to the next packet format.	*/
		}
	prg_list_destroy (pk_fmt_lptr, OPC_TRUE /* destroy remaining contents */);

	FRET (status);
	}


void 
oms_rr_info_update (Packet* pkptr, const char* line_str)
	{
	
	Packet*					inner_pkptr			= OPC_NIL;
	OmsT_Rr_Callback_Info*	callback_info_ptr	= OPC_NIL;
	char*					pk_fmt				= OPC_NIL;
	Compcode				status				= OPC_COMPCODE_FAILURE;
	
	/** This function is called when the route information	**/
	/** must be updated for a packet. Usually, the line_str	**/
	/** contains the node name and the link name, separated	**/
	/** by a comma (,). In case of packets being dropped	**/
	/** before their final destination, it may contain just	**/
	/** a node name, or the string "Incomplete".			**/

	FIN (oms_rr_info_update (pkptr, line_str));
	
	/* Check to see if this packet is interested in route	*/
	/* information.											*/
	if (op_pk_encap_flag_is_set (pkptr, OMSC_RR_ENCAP_FLAG_INDEX))
		{
		status = oms_rr_route_pkt_get (pkptr, &inner_pkptr, &pk_fmt);
		
		/* If we were successful in finding the packet, then we	*/
		/* retrieve the corresponding callback to record the	*/
		/* route inside this packet.							*/
		if (status == OPC_COMPCODE_SUCCESS)
			{				
			callback_info_ptr = (OmsT_Rr_Callback_Info *) 
							prg_string_hash_table_item_get (OmsC_Rr_Callback_Hash_Table_Ptr,
													pk_fmt);
								
			/* Invoke the function that will record the route.	*/
			(* (callback_info_ptr->func_ptr)) (inner_pkptr, line_str,
											callback_info_ptr->state_ptr);
			
			if (LTRACE_ACTIVE)
				{
				op_prg_odb_print_major ("OMS_RR",
					"Invoking route record callback for the packet format:",
					pk_fmt, OPC_NIL);
				}
			}
		else
			{
			/* We have a packet that is requesting for a route but that	*/
			/* has not registered the callback with the correct packet	*/
			/* format. This is a serious error.							*/
			if (LTRACE_ACTIVE)
				{
				op_prg_odb_print_major ("Error in oms_rr.ex.c: oms_rr_info_update ()",
					"oms_rr has encountered a packet that has requested",
					"for a route but has not registered the callback",
					"for recording the route. Please ensure that all",
					"packet formats that have OMSC_RR_ENCAP_FLAG_INDEX",
					"set have registered their callback functions with",
					"the correct packet formats.", OPC_NIL);
				}
			}
		 }
	op_prg_mem_free (pk_fmt);
	
	FOUT;
	}

		
/* This function can be used to initialize the route		*/
/* record information in a packet, if the default callback	*/
/* and associated functions are being used for route record.*/
OMSC_EXPORT void
oms_rr_pkt_info_init (Packet* pkptr, const char* src_name, const char* dest_name, double time, int seq,
   const char* demand_name, OmsT_Ext_File_Handle rte_file_hndl)	
	{
	char 				flow_id_string [8192];
	OmsT_Pkt_RR_Info*	rr_info_ptr;
	FIN (oms_rr_pkt_info_init ());
	
	op_pk_encap_flag_set (pkptr, OMSC_RR_ENCAP_FLAG_INDEX);
	
	/* Initialize route record information.	*/
	rr_info_ptr = oms_rr_pkt_info_create ();
	rr_info_ptr->rte_file_handle = rte_file_hndl;

	sprintf (flow_id_string, "\n\n%s,%s,%.2f,%d,%s", src_name, dest_name, time, seq, demand_name);
				
	op_prg_list_insert (&rr_info_ptr->route_data_list, prg_string_copy (flow_id_string), OPC_LISTPOS_HEAD);

	op_pk_fd_set_ptr (pkptr, OMSC_RR_FD_INDEX, rr_info_ptr, 0, oms_rr_info_copy_proc, oms_rr_info_destroy_proc,
	   sizeof (OmsT_Pkt_RR_Info));

	FOUT;
	}
	

void
oms_rr_info_record_in_pkt (Packet* pkptr, const char* node_link_pair_name_str, void* PRG_ARG_UNUSED (state_ptr))
	{
	OmsT_Pkt_RR_Info*		rr_info_ptr;
	char*					last_rr_entry;	
	FIN (oms_rr_info_record_in_pkt ());

	/* Access the route recording information record.				*/
	op_pk_fd_access_ptr (pkptr, OMSC_RR_FD_INDEX, (void **) &rr_info_ptr);

	/* This contains a list which stores information about all the	*/
	/* <node, link> pairs traversed by the packet.					*/
	if (op_prg_list_size (&rr_info_ptr->route_data_list) > 0)
		{
		/* In a wireless transmission, a packet is subject to getting recorded 	*/
		/* multiple times due to wlan retransmissions. 							*/
		/* To avoid this, check the last entry of rr_info_ptr and insert the 	*/
		/* new entry only if it is not equal to the last entry					*/
		last_rr_entry = (char*) op_prg_list_access (&rr_info_ptr->route_data_list, OPC_LISTPOS_TAIL);
		if (strcmp (last_rr_entry, node_link_pair_name_str))
			{
			/* The record route option is enabled for this tracer.		*/
			op_prg_list_insert (&rr_info_ptr->route_data_list, 
				prg_string_copy (node_link_pair_name_str),	OPC_LISTPOS_TAIL);
			}
		}
	
	/* If the packet is being dropped here, then push the data into	*/
	/* the gdf file.												*/
	if (strstr (node_link_pair_name_str, "Incomplete") != OPC_NIL)
		{
		/* Check if we have file in which to write data.			*/
		if (rr_info_ptr->rte_file_handle != OPC_NIL)
			{
			/* Record information contained in this list.   		*/
			oms_rr_info_record_in_file_core (rr_info_ptr->rte_file_handle, 
				&rr_info_ptr->route_data_list, OPC_NIL);
			}
		}
	
	FOUT;
	}

OMSC_EXPORT void*
oms_rr_info_copy_proc (void* orig_struct_ptr, unsigned PRG_ARG_UNUSED (size))
	{
	OmsT_Pkt_RR_Info	*orig_info_ptr, *copy_info_ptr;
	
	FIN (oms_rr_info_copy_proc ());

	orig_info_ptr = (OmsT_Pkt_RR_Info *) orig_struct_ptr;

	copy_info_ptr = oms_rr_pkt_info_create ();

	copy_info_ptr->rte_file_handle = orig_info_ptr->rte_file_handle;
	
	op_prg_list_elems_copy (&orig_info_ptr->route_data_list, &copy_info_ptr->route_data_list);

	FRET (copy_info_ptr);
	}

OMSC_EXPORT void
oms_rr_info_destroy_proc (void* orig_struct_ptr)
	{
	OmsT_Pkt_RR_Info*	orig_info_ptr;
	FIN (oms_rr_info_destroy_proc ());

	orig_info_ptr = (OmsT_Pkt_RR_Info *) orig_struct_ptr;

	op_prg_list_free (&orig_info_ptr->route_data_list);

	op_prg_mem_free (orig_info_ptr);

	FOUT;
	}

OMSC_EXPORT void
oms_rr_info_record_in_file_core (OmsT_Ext_File_Handle ext_file_handle, List* rr_list_ptr, char* dest_string)
	{
	char		file_line_entry [8192] = "";
	char*		line_item_ptr;
	Boolean		first_line = OPC_TRUE;
	char*		cur_copy_pos_ptr;
	int			cur_total_len = 0;
	int			cur_item_len;
	
	char*		new_line_item_ptr;
	List*		first_line_lptr;
	char		new_line_string [8192] = "";
	int			index, num_items;
	char*		entry_ptr;

	FIN (oms_rr_info_record_in_file_core ());

	/* We begin at the beginning.	*/
	cur_copy_pos_ptr = file_line_entry;
	
	/* Construct what needs to be written into the file.	*/
	while (op_prg_list_size (rr_list_ptr) > 0)
		{					
		/* Except for the first element, all others need a ","	*/
		/* separator.											*/
		if (first_line == OPC_FALSE)
			{
			strcpy (cur_copy_pos_ptr, ",");
			cur_copy_pos_ptr++;
			cur_total_len++;
			}
		else
			{
			/* This is the first line. Reset the flag for the next iteration.			*/
			first_line = OPC_FALSE;

			/* Remove the first line from the list of traversed objects. First line		*/
			/* is special, since it carries source, destination, demand and time info	*/
			/* In a case of multicast destinations, we need to append the actual 		*/
			/* destination node name, since the currect destination is dest group 		*/
			/* address and not dest node name. Dest node name is needed for drawing the	*/
			/* demand route. Below append dest name based on the dest node obj id.		*/
			/* This object ID is not specified for demands other than IP. In that case,	*/
			/* just append any string - it will not be used.							*/
			
			/* Get the actual destination name and append it.	*/
										
			if (dest_string!= OPC_NIL)
				{
				line_item_ptr = (char *) op_prg_list_remove (rr_list_ptr, OPC_LISTPOS_HEAD);
				
				strcat (new_line_string, "\n\n");
			
				/* Get the destination address from the line.	*/
				first_line_lptr = op_prg_str_decomp (line_item_ptr, ",");
				
				num_items = op_prg_list_size (first_line_lptr);
												
				for (index = 0; index < num_items; index++)
					{
					entry_ptr = (char*) op_prg_list_access (first_line_lptr, index);
					
					strcat (new_line_string, entry_ptr);
					
					if (index == 1)
						{
						strcat (new_line_string, ":");
						strcat (new_line_string, dest_string);
						}
					
					if (index < num_items - 1)
						strcat (new_line_string, ",");
					}
				
				new_line_item_ptr = (char*) op_prg_mem_alloc (strlen (new_line_string) + 1);
				
				strcpy(new_line_item_ptr, new_line_string);
								
				op_prg_mem_free (line_item_ptr);
			
				op_prg_list_insert (rr_list_ptr, new_line_item_ptr, OPC_LISTPOS_HEAD);
				}
			}
				
		/* Access the topmost element from the supplied list	*/
		/* and write it into the supplied file.					*/
		line_item_ptr = (char *) op_prg_list_remove (rr_list_ptr, OPC_LISTPOS_HEAD);	
		cur_item_len = strlen (line_item_ptr);
		cur_total_len += cur_item_len;
		
		if (cur_total_len <= 8132)			
			{
			strcpy (cur_copy_pos_ptr, line_item_ptr);
			cur_copy_pos_ptr += cur_item_len;
			}
		else
			{
			strcpy (cur_copy_pos_ptr, "Incomplete (Route info string too long)");
			break;
			}
		
		/* Free the memory allocated by the route info list		*/
		/* element.												*/
		op_prg_mem_free (line_item_ptr);
		}

	/* Write this into the file.	*/
	Oms_Ext_File_Info_Append (ext_file_handle, file_line_entry);

	FOUT;
	}
	

OMSC_EXPORT void
oms_rr_info_record_in_file (Packet* pkptr, char* dest_string)
	{
	Packet*		inner_pkptr;
	char*		pk_fmt;	
	OmsT_Pkt_RR_Info*	rr_info_ptr;
	
	/** Records information contained in the supplied list.	**/
	FIN (oms_rr_info_record_in_file ());
	
	oms_rr_route_pkt_get (pkptr, &inner_pkptr, &pk_fmt);

	op_pk_fd_access_ptr (inner_pkptr, OMSC_RR_FD_INDEX, (void **) &rr_info_ptr);

	oms_rr_info_record_in_file_core (rr_info_ptr->rte_file_handle, &rr_info_ptr->route_data_list, dest_string);
	
	op_prg_mem_free (pk_fmt);
	
	FOUT;
	}

OMSC_EXPORT List*
oms_rr_pkt_rte_data_get (Packet* pkptr)
	{
	OmsT_Pkt_RR_Info*		info_ptr;
	FIN (oms_rr_pkt_rte_data_get ());

	op_pk_fd_access_ptr (pkptr, OMSC_RR_FD_INDEX, (void **) &info_ptr);

	FRET (&info_ptr->route_data_list);
	}
	
OMSC_EXPORT void
oms_rr_default_callback_register (const char* pk_fmt)
	{
	FIN (oms_rr_default_callback_register ());

	oms_rr_callback_register (pk_fmt, oms_rr_info_record_in_pkt, OPC_NIL);

	FOUT;
	}
	
