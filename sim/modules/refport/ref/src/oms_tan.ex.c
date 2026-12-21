/* PROVENANCE: this file is the reference's own, taken VERBATIM and unmodified.
 *   source: OPNET Modeler 14.5 standard model library, utilities/oms/oms_tan.ex.c
 *   size:   28518 bytes, dated 2008-01-21
 *   taken:  2026-12-21
 * Everything below this header is the reference's; nothing in it is our work. Use of the
 * reference's source is permitted for this project (sim/CONTRACT.md), on the condition that
 * its provenance is marked, which is what this header is for.
 *
 * The reference's own topology-analysis helpers: hierarchical object names, the common subnet
 * prefix, and the topology walks that find a neighbour's streams. Component 1 of the 56-source
 * closure sim/tools/opnet/README.md sets out -- it depends on nothing else in that closure.
 * Fifteen external procedures.
 */
/* oms_tan.c: 						*/
/* Opnet Model Support package		*/
/* Topology Analysis sub-package	*/

/****************************************/
/*       Copyright (c) 1987-2008		*/
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* Define symbolic constant for export. */
#define OMSC_EXPORT     DLLEXPORT

/* ---- (SECTION_INC) Include Directives ---- */

#include "opnet.h"
#include "nato.h"
#include <string.h>
#include "oms_tan.h"
#include <stdlib.h> /* for atoi */

/* ---- (SECTION_GD) Global Data ---- */



/* ---- (SECTION_ECP) Externally Callable Procedures ---- */

OMSC_EXPORT Compcode
oms_tan_neighbor_streams_find (Objid module_objid, Objid neighbor_objid, int* in_strm_ptr, int* out_strm_ptr)
	{
	Compcode			status;
	Objid				strm_objid;
	int					num_in_streams, num_out_streams;

	/* Given two object ID's representing modules, determine if any packet stream		*/
	/* connections exist between them; if so, fill in indices for in and out streams	*/
	/* from the point of view of the first module. 										*/
	FIN (oms_tan_neighbor_streams_find (module_objid, neighbor_objid, in_strm_ptr, out_strm_ptr))

	/* Determine the number of packet stream connections from the module to the neighbor. 	*/
	num_out_streams = op_topo_connect_count (module_objid, neighbor_objid, OPC_OBJTYPE_STRM);

	/* If there are none, fill in the output stream result with indicator value. 	*/
	if (num_out_streams == 0)
		*out_strm_ptr = OMSC_TAN_STRM_INVALID;

	/* Otherwise, obtain the outgoing stream index. (Just use the first such stream).	*/
	else
		{
		strm_objid = op_topo_connect (module_objid, neighbor_objid, OPC_OBJTYPE_STRM, 0);
		op_ima_obj_attr_get (strm_objid, "src stream", out_strm_ptr); 
		}

	/* Determine the number of packet stream connections to the module from the neighbor. 	*/
	num_in_streams = op_topo_connect_count (neighbor_objid, module_objid, OPC_OBJTYPE_STRM);

	/* If there are none, fill in the input stream result with indicator value. 	*/
	if (num_in_streams == 0)
		*in_strm_ptr = OMSC_TAN_STRM_INVALID;
	
	/* Otherwise, obtain the incoming stream index. (Just use the first such stream).	*/
	else
		{
		strm_objid = op_topo_connect (neighbor_objid, module_objid, OPC_OBJTYPE_STRM, 0);
		op_ima_obj_attr_get (strm_objid, "dest stream", in_strm_ptr); 
		}

	/* Return success code if any streams were found in either direction. */
	if (num_in_streams + num_out_streams >0)
		status = OPC_COMPCODE_SUCCESS;	
	else status = OPC_COMPCODE_FAILURE;

	FRET (status)
	}

OMSC_EXPORT Compcode
oms_tan_destination_info_obtain (Objid module_objid, int src_strm_index, Objid* dest_objid_ptr, int* dest_strm_index_ptr)
	{
	Objid				link_objid;
	Objid				rx_objid;
	Objid				dest_strm_objid;

	/* Assuming that the packet transfer from one node to another takes place using		*/
	/* the following topology:															*/
	/*																					*/
	/* 	 src mod --> pkt strm --> tx --> link --> rx --> pkt strm --> dest module		*/
	/*																					*/
	/* Given the object ID of the source module (and, optionally a stream index), 		*/
	/* determine the object ID of the destination module.								*/
	FIN (oms_tan_destination_info_obtain (module_objid, src_strm_index, dest_objid_ptr, dest_strm_index_ptr));

	/* Obtain the object identifier of the link connected to this node which would		*/
	/* carry the packet to the next node.												*/
	link_objid = oms_tan_connected_link_objid_obtain (module_objid, src_strm_index);

	if (link_objid == OPC_OBJID_INVALID)
		{
		*dest_objid_ptr = OPC_OBJID_INVALID;
		*dest_strm_index_ptr = OMSC_TAN_STRM_INVALID;

		FRET (OPC_COMPCODE_FAILURE);
		}
	
	/* Find the receiver associated with this link in the destination node.				*/
	rx_objid = op_topo_assoc (link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX, 0);

	/* Since there are may be two receivers attached to the link if it a point-to-point	*/
	/* duplex link, ensure that the receiver's objid obtained is not for the receiver	*/
	/* in the current node, but for the one in the node at the other end of the link.	*/
	if (op_topo_parent (rx_objid) == op_topo_parent (module_objid))
		{
		/* The previously selected rx_ objid is of a receiver present in the current	*/
		/* node. Obtain the correct objid by incrementing the index.					*/
		rx_objid = op_topo_assoc (link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX, 1);
		}

	/* If the destination receiver is not connected to a module, return FAILURE code */
	if (op_topo_assoc_count (rx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM) == 0)
		{
		*dest_objid_ptr = OPC_OBJID_INVALID;
		*dest_strm_index_ptr = OMSC_TAN_STRM_INVALID;
		FRET (OPC_COMPCODE_FAILURE);
		}

	/* Obtain the object identifier of the stream connecting the receiver in the		*/
	/* destination module to the destination module.									*/
	dest_strm_objid = op_topo_assoc (rx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM, 0);
	
	/* Obtain the object identifier of the destination module, and the stream index		*/
	/* of the input packet stream to the destination module.							*/
	*dest_objid_ptr = op_topo_assoc (dest_strm_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_MODULE, 0);
	op_ima_obj_attr_get (dest_strm_objid, "dest stream", dest_strm_index_ptr);

	FRET (OPC_COMPCODE_SUCCESS);
	}


OMSC_EXPORT Objid
oms_tan_connected_link_objid_obtain (Objid module_objid, int src_strm_index)
	{
	Objid				stream_objid = OPC_OBJID_INVALID;
	Objid				temp_objid;
	int					num_strms;
	int					i;
	int					strm;
	Objid				tx_objid;
	Objid				link_objid;

	/* Assuming that the specified module connects to another node using the			*/
	/* following topology:																*/
	/*																					*/
	/* 	 	src mod --> pkt strm --> tx --> link  <<< to the other node>>>				*/
	/*																					*/
	/* Given the object ID of the source module (and, optionally a stream index), 		*/
	/* determine the object ID of the connected link.									*/
	FIN (oms_tan_connected_link_objid_obtain (Objid module_objid, int src_strm_index));

	/* Determine if a stream object has been specified or not.							*/
	if (src_strm_index == OMSC_TAN_STRM_INVALID)
		{
		stream_objid = module_objid;
		}
	else
		{
		/* Determine the number of packet streams going out of the source module.		*/
		num_strms = op_topo_assoc_count (module_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM);

		/* Loop through these to find the object identifier of the stream corresponding	*/
		/* to the "src_strm_index" stream index.										*/ 
		for (i = 0; i < num_strms; i++)
			{
			temp_objid = op_topo_assoc (module_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM, i);
			op_ima_obj_attr_get (temp_objid, "src stream", &strm);
			if (strm == src_strm_index)
				{
				stream_objid = temp_objid;
				break;
				}
			}
		}

	/* Return a failure code if an incorrect src_strm_index was specified.				*/
	if (stream_objid == OPC_OBJID_INVALID)
		op_sim_end ("Error in OMS TAN package:", "Invalid \"src stream\" index specified", "", "");

	/* Obtain the transmitter's object identifier.										*/
	tx_objid = op_topo_assoc (stream_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTTX, 0);

	/* Return null if the transmitter is not connected to a link */
	if (op_topo_assoc_count (tx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK) == 0)
		FRET (OPC_OBJID_INVALID);
	
	/* Obtain the object identifier of the link connected to the transmitter.			*/
	link_objid = op_topo_assoc (tx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK, 0);

	FRET (link_objid);
	}

OMSC_EXPORT void
oms_tan_hname_get (Objid node_objid, char* node_hname)
	{
	char        scratch_str [3 * OMSC_HNAME_MAX_LEN];
	char        obj_name [OMSC_OBJNAME_MAX_LEN];
	Objid       tmp_objid;
	Objid		tmp_parent_objid;

	/* Construct the hierarchical name of an object by  */
	/* prepending and dot separating all of its parents */
	/* names to its own.                                */
	FIN (oms_tan_hname_get (Objid node_objid, char* node_hname));

	op_ima_obj_attr_get (node_objid, "name", node_hname);
	tmp_objid = op_topo_parent (node_objid);

	scratch_str [0] = '\0';
	
	/* Repeat untill we reach the "top" subnet. Top subnet  	*/
	/* is defined as a subnet without parent.					*/	
	while ((tmp_objid != OPC_OBJID_INVALID) &&
		(tmp_objid != OPC_OBJID_NULL) &&
		((tmp_parent_objid = op_topo_parent (tmp_objid)) != OPC_OBJID_NULL))
		{
		op_ima_obj_attr_get (tmp_objid, "name", obj_name);
		
		sprintf (scratch_str, "%s.%s", obj_name, node_hname);
		
		/* Stop adding, if this will take the name beyond the size of the string.	*/
		if ((strlen (scratch_str) + 1) > OMSC_HNAME_MAX_LEN)
			break;

		strcpy (node_hname, scratch_str);
    
		tmp_objid = tmp_parent_objid;
		}
	
	FOUT;
	}


OMSC_EXPORT Boolean
oms_tan_primary_model_dir_name_get (char* model_dir_path)
	{
	PrgT_Compcode		dir_list_found = PrgC_Compcode_Failure;
	PrgT_List*			mod_dirs_lptr;
	int					tmp_len;
	char*				tmp_str;

	/** Determines the primary model directory path and fills in	**/
	/** the supplied argument.										**/
	FIN (oms_tan_primary_model_dir_name_get (model_dir_path));

	/* Determine the values assigned to the "mod_dirs" environment	*/
	/* attribute. This is typically specified in the env_db file.	*/
	mod_dirs_lptr = prg_list_create ();
	dir_list_found = prg_env_attr_value_get (PrgC_Env_Attr_List, "mod_dirs", mod_dirs_lptr); 

	/* Check if the model directory list was found.	*/
	if (dir_list_found == PrgC_Compcode_Success)
		{
		/* Primary model directory is the first directory in the	*/
		/* list of model directories specified for the "mod_dirs"	*/
		/* environment attribute.									*/
		strcpy (model_dir_path, (const char *)op_prg_list_access (mod_dirs_lptr, PRGC_LISTPOS_HEAD));

		/* Remove double quotes in the dir path.*/
		tmp_str = strstr (model_dir_path, "\"");
		if (tmp_str != NULL)
			{
			tmp_len = strlen (model_dir_path);
			tmp_str = tmp_str + 1;
			strcpy (model_dir_path, tmp_str);
			model_dir_path[tmp_len -2] = '\0';
			} 

		/* Deallocate the elements of the list containing the	*/
		/* specified model directories.							*/
		prg_list_free (mod_dirs_lptr);

		/* Deallocate the list itself.	*/
		prg_mem_free (mod_dirs_lptr);

		/* Indicate a successful determination of the primary	*/
		/* model directory.										*/
		FRET (OPC_TRUE);
		}
	else
		{
		/* Unable to find model directory.	*/
		FRET (OPC_FALSE);
		}
	}


OMSC_EXPORT void
oms_tan_dotted_hname_to_underscores (char* hname)
	{
	/** Takes the dotted hname and converts the "." and "" in the hname 	**/
	/** (hierarchy in OPNET subnet levels) to "_" (note that this is useful	**/
	/** when the presence of "."s in hnames confuses the code using the		**/
	/** the hierarchical names (e.g., when using hnames for statistic		**/
	/** renaming)).															**/
	FIN (oms_tan_dotted_hname_to_underscores (hname));

	/* Loop through each character in the hierarchical name	*/
	/* and convert the ","s to "_"s. 						*/
	while (*hname != '\0')
		{
		/* Is the character a "." or ""	*/
		if ((*hname == '.') || (*hname == ' '))
			{
			/* Yes ... replace it by an underscore.	*/
			*hname = '_';
			}

		/* Go to the next character. */
		hname++;
		}

	FOUT;
	}

OMSC_EXPORT void
oms_tan_dashed_hname_to_underscores (char* hname)
	{
	/** Takes the dashed hname and converts the "-" and "" in the hname 	**/
	/** (hierarchy in OPNET subnet levels) to "_" (note that this is useful	**/
	/** when the presence of "-"s in hnames confuses the code using the		**/
	/** the hierarchical names (e.g., when using hnames for statistic		**/
	/** renaming)).															**/
	FIN (oms_tan_dashed_hname_to_underscores (hname));

	/* Loop through each character in the hierarchical name	*/
	/* and convert the "-"s to "_"s. 						*/
	while (*hname != '\0')
		{
		/* Is the character a "-" or " "	*/
		if ((*hname == '-') || (*hname == ' '))
			{
			/* Yes ... replace it by an underscore.	*/
			*hname = '_';
			}

		/* Go to the next character. */
		hname++;
		}

	FOUT;
	}

OMSC_EXPORT Boolean
oms_tan_name_is_hierarchical (const char* object_name_value)
    {
    const char*     dot_start_ptr;
    Boolean         name_is_hierarchical;
 
    /** Checks if the input name is a hierarchical name (i.e., name  **/
    /** starting from the top subnet in the model.) These names are **/
    /** of the form"A.B net.C node", etc. Retruns OPC_TRUE if it is **/
    /** and OPC_FALSE if it is not hierarchical name.                **/
    FIN (oms_tan_name_is_hierarchical (object_name_value));
 
    /* Check if the input name contains any "." -- if it does, then */
    /* it is a hierarchical name.                                    */
    dot_start_ptr = strchr (object_name_value, '.');
    if (dot_start_ptr == NULL)
        {
        name_is_hierarchical = OPC_FALSE;
        }
    else
        {
        name_is_hierarchical = OPC_TRUE;
        }
 
    FRET (name_is_hierarchical);
    }
 

OMSC_EXPORT Objid
oms_tan_objid_from_hname_get (Objid curr_subnet_objid, int object_type, const char* input_hname)
    {
    int             i;
    char*           subnet_name;
 	List*			subnet_list_ptr;
	int				num_subnets;
	Objid			tmp_objid;

    /** Determines the object identifier for the object of the	 	**/
	/** specified object type and hierarchical name.                **/
	/** The hierarchical name should be relative to the subnet		**/
	/** specified by curr_subnet_objid or it should be a full		**/
	/** hierarchical name beginning with "top". In the latter case	**/
	/** the curr_subnet_objid argument is ignored.					**/
	/** If an error occurs, OPC_OBJID_INVALID will be returned.		**/
    FIN (oms_tan_objid_from_hname_get (subnet_id, object_type, input_hname));
 
	/* Call the op_prg_str_decomp function to split the name.		*/
	subnet_list_ptr = op_prg_str_decomp (input_hname, ".");

	/* Return OPC_OBJID_INVALID if an error occured or if the		*/
	/* string is empty.												*/
	if ((OPC_NIL == subnet_list_ptr) ||
		(0 == op_prg_list_size (subnet_list_ptr)))
		{
		FRET (OPC_OBJID_INVALID);
		}

	/* The hierarchical name might start with the top subnet. If	*/
	/* this is the case, set the curr_subnet_objid to the objid of	*/
	/* top subnet and remove the first element from the list.		*/
	subnet_name = (char*) op_prg_list_access (subnet_list_ptr, 0);
	if (strcmp (subnet_name, "top") == 0)
		{
		/* The hierarchical name starts with "top"						*/
		/* Set the curr_subnet_objid to the objid of the top subnet (0)	*/
		curr_subnet_objid = 0;
		op_prg_list_remove (subnet_list_ptr, 0);
		}

	/* Now the elements of the list except the last one will be		*/
	/* names of subnets, each belonging to the previous element in	*/
	/* the list. The first element in the list belongs to the subnet*/
	/* with objid curr_subnet_objid. Loop through this list 		*/
	/* determining the objid of each until we reach the subnet to	*/
	/* which the specified object belongs.							*/
	/* Determine the number of subnets (one less than the number	*/
	/* of elements in the list).									*/
	num_subnets = op_prg_list_size (subnet_list_ptr) - 1;

	for (i = 0; i < num_subnets; i++)
		{
		/* Get the name of the ith subnet from the list				*/
		subnet_name = (char*) op_prg_list_access (subnet_list_ptr, i);

		/* This subnet belongs to the subnet whose objid is stored	*/
		/* in curr_subnet_objid. Get the objid of this subnet using	*/
		/* op_id_from_name and store it in curr_subnet_objid.		*/
		tmp_objid = op_id_from_name (curr_subnet_objid, OPC_OBJTYPE_SUBNET_FIX, subnet_name);
		
		if (OPC_OBJID_INVALID == tmp_objid)
			{
			/* Check if it is a mobile subnet */
			tmp_objid = op_id_from_name (curr_subnet_objid, OPC_OBJTYPE_SUBNET_MOB, subnet_name);
			
			if (OPC_OBJID_INVALID == tmp_objid)
				{
				/* Check if it is a satellite subnet */
				tmp_objid = op_id_from_name (curr_subnet_objid, OPC_OBJTYPE_SUBNET_SAT, subnet_name);
								
				/* If the specified subnet could not be found, return 		*/
				/* OPC_OBJID_INVALID.										*/
				if (OPC_OBJID_INVALID == tmp_objid)
					{
					/* Free the memory allocated to the subnet lists.		*/
					op_prg_list_free (subnet_list_ptr);
					op_prg_mem_free (subnet_list_ptr);

					FRET (OPC_OBJID_INVALID);
					}
				}
			}
		
		/* Use tmp_objid as current_objid to search for node in next iteration. */
		curr_subnet_objid = tmp_objid;
		
		/* If the subnet was found move on to the next subnet in the*/
		/* list.													*/
		}

	/* curr_subnet_objid would now contain the objid of the subnet	*/
	/* that contains the specified object. The name of the object	*/
	/* itself will be the last element in subnet_list_ptr			*/
	
	/* Get the name of the required object.							*/
	subnet_name = (char*) op_prg_list_access (subnet_list_ptr, OPC_LISTPOS_TAIL);

	/* Find out its objid.											*/
	curr_subnet_objid = op_id_from_name (curr_subnet_objid, object_type, subnet_name);

	/* Free the memory allocated to the subnet list.				*/
	op_prg_list_free (subnet_list_ptr);
	op_prg_mem_free (subnet_list_ptr);

	/* return the objid.											*/
	FRET (curr_subnet_objid);
	}
		
OMSC_EXPORT Boolean
oms_tan_name_is_ip_mcast_addr (const char* name_str)
    {
    Boolean         name_is_hierarchical = OPC_FALSE;
	int				str_pos, component, component_str_pos;
	Boolean			name_is_ip_mcast_addr = OPC_TRUE;
	int				addr_int_component;
 
	/** Checks if the input name is an IP multicast address.	**/
	/** Retruns OPC_TRUE if it is and OPC_FALSE if it is not a	**/
	/** multicast address.										**/
    FIN (oms_tan_name_is_ip_mcast_addr (destination_name));
 
	/* Determine if the supplied name is a hierarchical name	*/
	name_is_hierarchical = oms_tan_name_is_hierarchical (name_str);
	if (name_is_hierarchical == OPC_TRUE)
		{
		/* Check if the hierarchical name is an IP address.	*/
		/* Loop through the characters of the supplied 		*/
		/* string, looking for separators.					*/
		for (str_pos = 0, component = 0, component_str_pos = 0; name_str [str_pos] != 0 ;str_pos++)
			{
			/* Any valid IP address will be four bytes long	*/
			if (component > 3)
				{
				name_is_ip_mcast_addr = OPC_FALSE;
				break;
				}

			/* Look for the end of the current component,	*/
			/* indicated by a separator or termination.		*/
			if (name_str [str_pos] == '.')
				{
				
				/* Process it first as an integer to test	*/
				/* its range. Check to see if it's a proper	*/
				/* range.									*/
				addr_int_component = atoi (name_str + component_str_pos);

				/* The first byte in a multicast address	*/
				/* lies between 224 and 239.				*/
				if (component == 0)
					{
					if ((addr_int_component < 224) || (addr_int_component > 239))
						{
						/* This cannot be an IP multicast address.	*/
						name_is_ip_mcast_addr = OPC_FALSE;
						break;
						}
					}
				else
					{
					/* Check if the other bytes are valid	*/
					/* IP address bytes.					*/
					if ((addr_int_component < 0) || (addr_int_component > 255))
						{
						/* This cannot be an IP address.	*/
						name_is_ip_mcast_addr = OPC_FALSE;
						break;
						}
					
					}
				/* The current component has ended.			*/
				component++;
				
				/* Move on to the next part of the string,		*/
				/* which begins right after the separator "."	*/
				component_str_pos = str_pos + 1;
				}

			}
		if (component != 3)
			{
			name_is_ip_mcast_addr = OPC_FALSE;
			}
		}
	else
		{
		/* Since this not even an heirarchical address, it	*/
		/* cannot be an IP multicast address.				*/
        name_is_ip_mcast_addr = OPC_FALSE;
        }
 
    FRET (name_is_ip_mcast_addr);
    }


OMSC_EXPORT char*
oms_tan_common_subnet_name_get ()
	{
	Objid		top_subnet_objid;
	int			num_child_subnets 	= 1;
	char		subnet_name [512]	= "\0";

    static char * common_subnet_name_ptr = OPC_NIL;
	
	/** Returns the common subnet name of a network **/
	FIN (oms_tan_common_subnet_name_get ());
	
    /* Common subnet name already found. */
    if (common_subnet_name_ptr  != OPC_NIL)
		FRET (common_subnet_name_ptr);

	/* Get the topmost subnet id.    							*/
	top_subnet_objid = 0;

	/* While the child of current subnet is 1  					*/
	/* continue to visit the subnet			   					*/
	while (num_child_subnets == 1)
		{
		/* Get the number of child subnets here					*/
		num_child_subnets = op_topo_child_count (top_subnet_objid, OPC_OBJMTYPE_ALL);
		
		/* If the number of child subnets is one then set		*/
		/* this subnet as temp top subnet						*/
		if (num_child_subnets == 1)
			top_subnet_objid = op_topo_child (top_subnet_objid, OPC_OBJMTYPE_ALL, 0);
		}
	
	/* We have found the subnet who has more than one children	*/
	/* Get this subnets hname without "top."					*/	
	oms_tan_hname_get (top_subnet_objid, subnet_name);

	/* If the common subnet name is just "top" then consider as	*/
	/* there is no common subnet name							*/
	if (strcmp (subnet_name, "top") == 0)
		strcpy (subnet_name, "\0");
	else
		strcat (subnet_name, ".");
	
	/* Allocate memory and store the common subnet name. */
	common_subnet_name_ptr = (char *) op_prg_mem_alloc 
		(sizeof (char) * (strlen (subnet_name) + 1));
	strcpy (common_subnet_name_ptr, subnet_name);
	
	FRET (common_subnet_name_ptr);
	}


OMSC_EXPORT int
oms_tan_common_subnet_name_length_get ()
	{
	Objid		top_subnet_objid;
	int			num_child_subnets 	= 1;
	char		subnet_name [OMSC_HNAME_MAX_LEN]	= "\0";

    static  int common_name_length = -1;
	
	/* This function returns the length of the common subnet name		*/
	/* for this network													*/					
	FIN (oms_tan_common_subnet_name_length_get ());

	/* Common subnet length already found. */
    if (common_name_length > (-1))
		{
		FRET (common_name_length);
		}
	
    /* Get the topmost subnet id.    							*/
	top_subnet_objid = 0;
	
	/* While the child of current subnet is 1  					*/
	/* continue to visit the subnet			   					*/
	while (num_child_subnets == 1)
		{
		/* Get the number of child subnets here					*/
		num_child_subnets = op_topo_child_count (top_subnet_objid, OPC_OBJMTYPE_ALL);

		/* If the number of child subnets is one then set		*/
		/* this subnet as temp top subnet						*/
		if (num_child_subnets == 1)
			top_subnet_objid = op_topo_child (top_subnet_objid, OPC_OBJMTYPE_ALL, 0);
		}
	
	/* We have found the subnet who has more than one children	*/
	/* Get this subnets hname without "top."					*/	
	oms_tan_hname_get (top_subnet_objid, subnet_name);

	/* If the common subnet name is just "top" then consider as	*/
	/* there is no common subnet name							*/
	if (strcmp (subnet_name, "top") == 0)
		common_name_length = 0;
	
	/* If we have the subnet name then copy the name and return it		*/
	else if (subnet_name != OPC_NIL)
		common_name_length = (strlen (subnet_name)) + 1;
	else
		common_name_length = 0;

	FRET (common_name_length);
	}


OMSC_EXPORT void
oms_tan_common_subnet_name_remove (char* name, char* short_name)
	{
	int				cmn_subnet_name_length	= 0;

	/* This function removes the common subnet name from		*/
	/* the name string passed in as an argument					*/
	/* for this network											*/					
	FIN (oms_tan_common_subnet_name_remove (name, short_name));

	/* Get the common subnet name length.                       */
    cmn_subnet_name_length = oms_tan_common_subnet_name_length_get ();

	/* Skip the corresponding number of characters.             */
	strcpy (short_name, &name [cmn_subnet_name_length]);
	
	FOUT;
	}
	
OMSC_EXPORT Boolean
oms_tan_is_subnet_name_unique (const char* subnet_name)
	{
	int		match_count = 0;
	int		subnet_count;
	int		max_name_length;
	char*	cur_subnet_name;
	
	/** This function checks whether the given name belongs to	**/
	/** a single subnet in the network or not. It returns 		**/
	/** OPC_TRUE if only one subnet has this name. Otherwise it	**/
	/** returns OPC_FALSE.										**/
	FIN (oms_tan_is_subnet_name_unique (subnet_name));
	
	/* Go over the list of the subnets in the network. Search	*/
	/* for all three subnet types. Return OPC_FALSE if two		*/
	/* subnet have the same name.								*/
	max_name_length = strlen (subnet_name) + 2;
	cur_subnet_name = (char *) op_prg_mem_alloc (max_name_length * sizeof (char));
	for (subnet_count = op_topo_object_count (OPC_OBJTYPE_SUBNET_FIX) - 1; subnet_count >= 0; subnet_count--)
		{
		op_ima_obj_attr_get_str (op_topo_object (OPC_OBJTYPE_SUBNET_FIX, subnet_count), "name", max_name_length, cur_subnet_name);
		if (strcmp (subnet_name, cur_subnet_name) == 0)
			match_count++;
		
		/* If we have already found two subnets, we don't need	*/
		/* to continue any further.								*/
		if (match_count == 2)
			{
			op_prg_mem_free (cur_subnet_name);
			FRET (OPC_FALSE);
			}
		}
	
	/* Continue with mobile subnets.							*/
	for (subnet_count = op_topo_object_count (OPC_OBJTYPE_SUBNET_MOB) - 1; subnet_count >= 0; subnet_count--)
		{
		op_ima_obj_attr_get_str (op_topo_object (OPC_OBJTYPE_SUBNET_MOB, subnet_count), "name", max_name_length, cur_subnet_name);
		if (strcmp (subnet_name, cur_subnet_name) == 0)
			match_count++;
		
		/* If we have already found two subnets, we don't need	*/
		/* to continue any further.								*/
		if (match_count == 2)
			{
			op_prg_mem_free (cur_subnet_name);
			FRET (OPC_FALSE);
			}
		}

	/* Finally check the satellite subnets.						*/
	for (subnet_count = op_topo_object_count (OPC_OBJTYPE_SUBNET_SAT) - 1; subnet_count >= 0; subnet_count--)
		{
		op_ima_obj_attr_get_str (op_topo_object (OPC_OBJTYPE_SUBNET_SAT, subnet_count), "name", max_name_length, cur_subnet_name);
		if (strcmp (subnet_name, cur_subnet_name) == 0)
			match_count++;
		
		/* If we have already found two subnets, we don't need	*/
		/* to continue any further.								*/
		if (match_count == 2)
			{
			op_prg_mem_free (cur_subnet_name);
			FRET (OPC_FALSE);
			}
		}
	
	/* If we reach this point then we conclude that the given	*/
	/* name is not shared by two or more subnets.				*/
	op_prg_mem_free (cur_subnet_name);
	FRET (OPC_TRUE);
	}

OMSC_EXPORT Objid
oms_tan_top_level_attribute_objid_get (Objid attr_objid)
	{
	int					attr_objtype;
	Objid				parent_objid;
	int					parent_objtype;
	Objid				top_level_attr_objid;

	/** Returns the objid of the top level attribute of the		**/
	/** corresponding to the given attribute. Works for node,	**/
	/** link, demand and path attributes. If the given objid is	**/
	/** not that of attribute of the above mentioned objects,	**/
	/** OPC_OBJID_INVALID will be returned.						**/
	FIN (oms_tan_top_level_attribute_objid_get (attr_objid));

	/* Make sure that the given objid belongs to an attribute.	*/
	attr_objtype = op_id_to_type (attr_objid);

	if ((OPC_OBJTYPE_COMP == attr_objtype) ||
		(OPC_OBJTYPE_GENERIC == attr_objtype))
		{
		/* Initialize the top level attribute objid.			*/
		top_level_attr_objid = attr_objid;
		}
	else
		{
		/* The given objid is not an attribute. Return invalid.	*/
		FRET (OPC_OBJID_INVALID);
		}

	/* Keep going to the parent of the object until we hit a	*/
	/* node, link demand or path.								*/
	while (1)
		{
		/* Get the parent of the current object.				*/
		parent_objid = op_topo_parent (attr_objid);

		/* Get the object type of the parent.					*/
		parent_objtype = op_id_to_type (parent_objid);

		/* If the parent objid is that of a node, link etc.,	*/
		/* return the top most attribute we encountered so far.	*/
		/* If parent_objid is that of a subnet, it means that	*/
		/* the given objid was not that of an attribute. Return	*/
		/* invalid. If the parent objid is that of an attribute	*/
		/* update the top level attribute objid.				*/
		switch (parent_objtype)
			{
			case OPC_OBJTYPE_SUBNET_FIX:
			case OPC_OBJTYPE_SUBNET_MOB:
			case OPC_OBJTYPE_SUBNET_SAT:
				/* We have already reached a subnet. Return		*/
				/* invalid.										*/
				FRET (OPC_OBJID_INVALID);

			case OPC_OBJTYPE_NODE_FIX:
			case OPC_OBJTYPE_NODE_MOB:
			case OPC_OBJTYPE_NODE_SAT:
				/* Return the top most attribute objid we have	*/
				/* encountered.									*/
				FRET (top_level_attr_objid);

			case OPC_OBJTYPE_GENERIC:
			case OPC_OBJTYPE_COMP:
				/* This is an attribute. Update the				*/
				/* top level attribute objid.					*/
				top_level_attr_objid = parent_objid;

				/* Move on.										*/
				break;

			case OPC_OBJTYPE_INVALID:
				/* An error occurred. Return invalid.			*/
				FRET (OPC_OBJID_INVALID);

			default:
				/* Move on.										*/
				break;
			}

		/* Make the parent_objid the current objid.				*/
		attr_objid = parent_objid;
		}
	}

/***** end of file ******/
