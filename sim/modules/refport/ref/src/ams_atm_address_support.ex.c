/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_atm_address_support.ex.c (38486 bytes, 1062 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* ams_atm_address_support.ex.c     */
/* Opnet Model Support package  	*/
/* ATM Hierarchical Address Package 	*/ 

/****************************************/
/*      Copyright (c) 2006-2008         */
/*      by OPNET Technologies, Inc.     */
/*      (A Delaware Corporation)        */
/*  	7255 Woodmont Av., Suite 250    */
/*     Bethesda, MD 20814, U.S.A.       */
/*         All Rights Reserved.        	*/
/****************************************/


/* ---------------------------------- Glossary -------------------------------------- 	*/
/* Level Count :																		*/
/* ------------																			*/
/* The Level Count is used to find the total number of levels in a routing hierarchy.	*/
/* Level ID is used to identify each level uniquely. ATM NSAP addresses support upto	*/
/* 104 levels. Higher the Level ID, it is lower in the hierarchy. 						*/
/*																						*/
/* Group ID :																			*/
/* ------------																			*/
/* A set of nodes at any level in a routing hierarchy can be conglomerated into a peer	*/
/* group. Each one of the peer groups are identified with a Group ID. The values of 	*/
/* Group ID can repeat at various levels of the hierarchy.								*/
/*																						*/
/* Peer Group ID :																		*/
/* ---------------																		*/
/* Peer Group ID contains more information about a peer group. It is of the form		*/
/* <level_id>.<parent_group_id> _ _ _ <current_level_group_id> [eg: 96.7.5.1].			*/
/* This information can also be used as address summaries.                              */
/* 																						*/
/* PGL Priority:																		*/
/* ------------																			*/
/* Nodes are configured with a priority to be a PGL or not or every level of the 		*/
/* hierarchy. A peer group leader election is done at every level in every peer group	*/
/* to elect the peer group leader.														*/
/* ---------------------------------------------------------------------------------- 	*/

/* ------  Header Block ----- */
#include <opnet.h>
#include <string.h>
#include <stdarg.h>
#include <oms_pr.h> 
#include <oms_tan.h> 
#include <ams_atm_address_support.h>
#include <ams_atm_sim_attr_cache.h>
/* ------ Data Types -------- */
/* The data structure below will be used for parsing purposes. 	    */
/* This DS is used as temporary storage to organize the parsed info */
typedef struct 
	{
	int group_id;
	int level_id;
	int pgl_priority;
	} AtmT_Address_Hierarchy_Info ;

/* ------ Constants -------- */
#define ATMC_UNDEFINED		-1

/* -------- Function Prototypes for local functions ---------- */
static void 				atm_address_error (const char* msg, const char* msg1);
static AtmT_Address_Info* 	atm_address_info_mem_alloc (void);
static AtmT_Node_Id* 		atm_node_id_mem_alloc (void);
static AtmT_Peer_Group_Id*	atm_peer_group_id_mem_alloc (void);


/* --------------------------------------------------- */
/*													   */
/* ---------- External Function Definitions ---------- */
/*													   */
/* --------------------------------------------------- */

AtmT_Address_Info* 
atm_address_attribute_parse (int atm_layer_address, Objid module_id)
	{
	/** The information in Hierachy Info Compound Attribute **/
	/** may contain many rows corresponding to the node     **/
	/** representation in many levels of the hierarchy. The **/
	/** information parsed should be sorted in descending 	**/
	/** order of level IDs before storing the same in the 	**/
	/** AtmT_Address_Info data structure.		        	**/

		
	AtmT_Address_Hierarchy_Info* atm_hierarchy_info_struct = OPC_NIL;


	/* The list below is used temporarily to store hierarchy info 	*/
	/* The elements in this list are sorted before transfering them */
	/* to permanent storage DS AtmT_Address_Info.		       		*/
	List* hierarchy_info_list_ptr = OPC_NIL;

	Objid	level_info_cattr_objid;
	Objid	level_details_objid;

	int		row_count;

	AtmT_Address_Info* atm_address_info = OPC_NIL;

	FIN (atm_address_attribute_parse (atm_layer_address, module_id));

	/* ----------------------------------------- */
	/* Get ATM Address Info 		     		 */
	/* ----------------------------------------- */

	/* Allocate memory to store ATM Address Information for a given node */
	/* Initialize all member data structures and allocate memory for 	 */
	/* nested data structures too.										 */
	atm_address_info = atm_address_info_mem_alloc ();

	/* Get the ATM Layer Address of this node */
	atm_address_info->atm_address = atm_layer_address; 

    /* Get the Object ID of the Level Information Cmpd Attrib*/
    op_ima_obj_attr_get (module_id, "Level Information", &level_info_cattr_objid);
 
    /* Get the number of rows in Level Information Cmpd Attrib */
    atm_address_info->level_count = op_topo_child_count (level_info_cattr_objid, OPC_OBJTYPE_GENERIC);

	if (atm_address_info->level_count == 0)
		{
		/* Hi-lite that there should be atleast one row */
		/* which contains info about the node in the    */
		/* current level.			       				*/
		atm_address_error ("There should be atleast one row under \
							Level Information Attribute", OPC_NIL);
		}

	/* ----------------------------------------- */
	/* Parse Hierarchy Info and store them in    */
	/* the temporary Hierarchy Info List. Finally*/
	/* sort the list in descending order of      */
	/* level_id.                                 */
	/* ----------------------------------------- */

	hierarchy_info_list_ptr = (List*) op_prg_mem_alloc (sizeof (List));

	/* Initialize the Hierarchy Info List */
	op_prg_list_init (hierarchy_info_list_ptr);


	/* Transfer Information from attributes to the list */
	for (row_count = 0; row_count < atm_address_info->level_count; row_count ++)
		{
        /* Parse the level information from each row of the compound attribtute */
        level_details_objid   = op_topo_child (level_info_cattr_objid, OPC_OBJTYPE_GENERIC, row_count);

		atm_hierarchy_info_struct = (AtmT_Address_Hierarchy_Info *) op_prg_mem_alloc 
											(sizeof (AtmT_Address_Hierarchy_Info));
        op_ima_obj_attr_get (level_details_objid, "Group ID", &atm_hierarchy_info_struct->group_id);
        op_ima_obj_attr_get (level_details_objid, "Level ID", &atm_hierarchy_info_struct->level_id);
        op_ima_obj_attr_get (level_details_objid, "Peer Group Leader Priority", 
															  &atm_hierarchy_info_struct->pgl_priority);

		op_prg_list_insert (hierarchy_info_list_ptr, atm_hierarchy_info_struct, OPC_LISTPOS_TAIL);
		}


	/* ---------------------------------------------*/
	/* Transfer Info from the list to permanent  	*/
	/* data storage which is the AtmT_Address_Info  */
	/* data structure.			       				*/	
	/* ---------------------------------------------*/

	atm_address_info->level_info 			   = (AtmT_Level_Info*) op_prg_mem_alloc (sizeof (AtmT_Level_Info));
	atm_address_info->level_info->group_id_ptr = 
						(int*) op_prg_mem_alloc (sizeof (int) * atm_address_info->level_count);
	atm_address_info->level_info->level_id_ptr = 
						(int*) op_prg_mem_alloc (sizeof (int) * atm_address_info->level_count);
	atm_address_info->level_info->pgl_priority_ptr = 
						(int*) op_prg_mem_alloc (sizeof (int) * atm_address_info->level_count);
	atm_address_info->level_info->pgl_status_ptr = 
						(Boolean*) op_prg_mem_alloc (sizeof (Boolean) * atm_address_info->level_count);

	for (row_count = 0; row_count < atm_address_info->level_count; row_count ++)
		{
		/* Retrieve information from the sorted list */ 
		atm_hierarchy_info_struct 	= (AtmT_Address_Hierarchy_Info *) 
										op_prg_list_access (hierarchy_info_list_ptr, row_count);


		/* Store Group ID, Level ID and PGL Status of all levels in individual arrays */
		/* Array storage is efficient and allows easy access by indexing              */
		*(atm_address_info->level_info->group_id_ptr + row_count) 	= atm_hierarchy_info_struct->group_id;

		*(atm_address_info->level_info->level_id_ptr + row_count) 	= atm_hierarchy_info_struct->level_id;

		*(atm_address_info->level_info->pgl_priority_ptr + row_count) = atm_hierarchy_info_struct->pgl_priority;
		
		/* Initialize the PGL Status of all nodes to be FALSE until the 	*/
		/* peer group leader is computed.								    */
		*(atm_address_info->level_info->pgl_status_ptr + row_count) = OPC_FALSE;
		}

	/* Free the memory allocated for temporary list contents and the list after */
	/* transferring the contents to permanent memory storage area.				*/
	op_prg_list_free (hierarchy_info_list_ptr);
	op_prg_mem_free (hierarchy_info_list_ptr);

	FRET (atm_address_info);
	}



AtmT_Node_Id* 
atm_node_id_create (AtmT_Address_Info* atm_address_info, 
						  AtmT_Node_Id *atm_base_node_id, int position_in_hierarchy)
	{
	int 			row_count;
	AtmT_Node_Id* 	atm_node_id;

	/** The base Node Id DS is the ATM Node Id of the lowest 	**/
	/** level node in the hierarchy.	The invoking call would **/
	/** assign OPC_NIL to base node Id if this is the lowest 	**/
	/** level in the hierarchy else it would give a valid    	**/
	/** value to the base ATM Node Id.		       				**/
	FIN (atm_node_id_create (atm_addr_info, atm_base_node_id, position_in_hierarchy));

	
	/* ------------------------------------------------*/
	/* The current level ID contains the level to which*/
	/* this nodes belongs to. The child level ID is the*/
	/* immediate child group level ID or 160 if this is*/
	/* the lowest level node. 			   			   */
	/* ------------------------------------------------*/

	/* Allocate memory to store ATM Node Id information */
	atm_node_id = atm_node_id_mem_alloc ();

	/* Obtain the current level depending on the position in the hierarchy */
	/* A single physical node will have different Node Ids at different    */
	/* levels of the hierarchy.											   */
	atm_node_id->current_level_id = *(atm_address_info->level_info->level_id_ptr + position_in_hierarchy);

	/* ------------------------------------------------*/
	/* The hierarchy info contains the group IDs       */
	/* from the highest possible level of this node to */
	/* the current level. The current level is detected*/
	/* and controlled by the hierarchy size member of  */
	/* the AtmT_Node_Id DS 				   			   */
	/* ------------------------------------------------*/

	if (position_in_hierarchy == 0)
		{
		/* This is the lowest level node and hence assign */
		/* a default value of 160 as the child level ID.  */
		/* This is the standard NSAP Addressing style.    */
		atm_node_id->child_level_id = 160;

		/* Memory for Hierarchy Info is allocated for the lowest level node only 	*/
		atm_node_id->group_hierarchy_info_ptr = (int*) op_prg_mem_alloc (sizeof (int) * atm_address_info->level_count);
		atm_node_id->level_hierarchy_info_ptr = (int*) op_prg_mem_alloc (sizeof (int) * atm_address_info->level_count);
		 
		for (row_count = 0; row_count < atm_address_info->level_count; row_count ++)
			{
			/* Retrieve Group Ids from the highest level to the lowest level and	*/
			/* store them in the group hierarchy_info array of the AtmT_Node_Id DS.	*/
			/* Also perform the array index adjustment as they start from value 0.	*/
			*(atm_node_id->group_hierarchy_info_ptr + row_count) = 
							*(atm_address_info->level_info->group_id_ptr + atm_address_info->level_count - row_count - 1);
			
			/* Retrieve Level Ids from the highest level to the lowest level and	*/
			/* store them in the level hierarchy_info array of the AtmT_Node_Id DS	*/
			/* Also perform the array index adjustment as they start from value 0.	*/
			*(atm_node_id->level_hierarchy_info_ptr + row_count) = 
							*(atm_address_info->level_info->level_id_ptr + atm_address_info->level_count - row_count - 1);
			}

		/* Set the size of the hierarchy size. Although the number of levels*/
		/* equate to level_count, the array indices range from 0 to 		*/
		/* level_count - 1.													*/
		atm_node_id->hierarchy_info_size = atm_address_info->level_count - 1;
		}
	else
		{
		/* If this is not the physical level address, get */
		/* the immediate Child Level Id.                  */
		atm_node_id->child_level_id = *(atm_address_info->level_info->level_id_ptr + position_in_hierarchy - 1);

		/* Higher level nodes will obtain the group hierarchy info from the  */
		/* Node Id DS of the lowest level node.				       	         */
		atm_node_id->group_hierarchy_info_ptr = atm_base_node_id->group_hierarchy_info_ptr;
		
		/* Higher level nodes will obtain the level hierarchy info from the  */
		/* Node Id DS of the lowest level node.				       	         */
		atm_node_id->level_hierarchy_info_ptr = atm_base_node_id->level_hierarchy_info_ptr;

		/* The Hierarchy Size corresponds to the position of this node in */
		/* the level hierarchy. For example if the hierarchy info at 	  */
		/* the lowest level contains "7.5.1", then the node at the topmost*/
		/* level needs the hierarchy info "7" only. So the hierarchy size */
		/* at the lowest level is 3 and 1 at the topmost level. However	  */
		/* the array indices range from 0 to level_count - 1 and hence the*/
		/* hierarchy size will range from 2 to 0 for the example 7.5.1.	  */
		atm_node_id->hierarchy_info_size = atm_address_info->level_count - 1 - position_in_hierarchy;
		}

	/* Set the ATM address of the physical level node in the node id.	*/
	/* This information will be treated as an equivalent of ESI field   */
	/* in NSAP address as it is unique for every node and remains the   */
	/* same for all LGNs of a node.										*/
	atm_node_id->atm_address = atm_address_info->atm_address;

	FRET (atm_node_id);
	}


AtmT_Peer_Group_Id* 
atm_peer_group_id_create(AtmT_Node_Id *atm_node_id, 
	int PRG_ARG_UNUSED(position_in_hierarchy))
	{
	AtmT_Peer_Group_Id* atm_peer_group_id;

	/** No extra memory needs to be allocated to store 	**/
	/** PG Id information. This info is already			**/
	/** available in the Node ID of the same node.     	**/
	FIN (atm_peer_group_id_create (AtmT_Node_Id,int));

	/* Allocate memory to store Peer Group Id information */
	atm_peer_group_id = atm_peer_group_id_mem_alloc ();

	atm_peer_group_id->level_id 		= atm_node_id->current_level_id;
	atm_peer_group_id->group_info_ptr 	= atm_node_id->group_hierarchy_info_ptr;
	atm_peer_group_id->level_info_ptr 	= atm_node_id->level_hierarchy_info_ptr;
	atm_peer_group_id->group_info_size  = atm_node_id->hierarchy_info_size;

	FRET (atm_peer_group_id);
	}


void 
atm_address_summary_print (Objid module_id,
							AtmT_Address_Info* atm_address_info, 
							AtmT_Node_Id** atm_node_id_parray, 
							AtmT_Peer_Group_Id** atm_peer_group_id_parray)
	{
	int		row_count;
	char 	node_name [OMSC_HNAME_MAX_LEN] = "\0";
	char    *temp_string = OPC_NIL;

	/** This function should print a summary of ATM Address Information that a node  **/
	/** can represent in the network. This information should also be categorized by **/
	/** Level Id and Group ID.													     **/
	FIN (atm_address_summary_print (atm_address_info, *atm_node_id [], *atm_peer_group_id []));

	/* Obtain the name of this node */
	oms_tan_hname_get (op_topo_parent (module_id), node_name);

	printf ("--------------------------------------------------------------------------\n");
	printf ("                     ATM ADDRESS INFORMATION						       \n");	
	printf ("                         Node Name   : %s\n", node_name);
	printf ("                         ATM Address : %d\n", atm_address_info->atm_address);
	printf ("--------------------------------------------------------------------------\n");
	printf ("Level Id     Group Id     PGL Priority     Node Id           Peer Group Id\n");
	printf ("--------------------------------------------------------------------------\n");

	for (row_count = 0; row_count < atm_address_info->level_count; row_count++)
		{
		printf ("%-12d %-12d %-12d", 	*(atm_address_info->level_info->level_id_ptr   + row_count), 
										*(atm_address_info->level_info->group_id_ptr   + row_count),
										*(atm_address_info->level_info->pgl_priority_ptr + row_count));
									  
		temp_string = atm_node_id_string_get (atm_node_id_parray [row_count]);
		printf ("%-22s", temp_string);

		temp_string = atm_peer_group_id_string_get (atm_peer_group_id_parray [row_count]);
		printf ("%-12s\n", temp_string);

		}
	printf ("--------------------------------------------------------------------------\n");

	FOUT;
	}

void 
atm_address_information_export (Objid node_id, AtmT_Address_Info* atm_address_info, 
											 AtmT_Node_Id ** atm_node_id_parray,
											 AtmT_Peer_Group_Id** atm_pg_id_parray)
	{
	static Boolean 		atm_address_export_file_created = OPC_FALSE;
	static FILE*		atm_address_export_fptr;
	const char*			model_name;
	char 				file_name [256];
	char 				dir_name [256];
	Boolean				dir_name_obtained;
	static char*		atm_addr_info_file_name;
	int					row_count;
	char				node_name [OMSC_HNAME_MAX_LEN];
	char				*temp_string = OPC_NIL;

	FIN (atm_address_information_export (node_id, atm_address_info, atm_node_id_parray, atm_pg_id_parray));

	if (atm_address_export_file_created == OPC_FALSE)
		{
		model_name = ams_atm_run_name_sim_attr_get (OPC_FALSE);
 
        /* Create the file name to contain ATM address information.  */
        strcpy (file_name, model_name);
        strcat (file_name, "-atm_addresses.gdf");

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
            atm_addr_info_file_name = (char *) op_prg_mem_alloc (strlen (dir_name) +1);
            strcpy (atm_addr_info_file_name, dir_name);
            }
        else
            {
            /* Unable to find primary model directory name. Create  */
            /* the file name to be created in the directory from    */
            /* where OPNET was started.                             */
            atm_addr_info_file_name = (char *) op_prg_mem_alloc (strlen (file_name) +1);
            strcpy (atm_addr_info_file_name, file_name);
            }

        /* Create the file to contain ATM Address informaiton and   */
        /* set a flag to restrict multiple file opens.              */
        atm_address_export_fptr = fopen (atm_addr_info_file_name, "w");
        atm_address_export_file_created = OPC_TRUE;
 
        /* Add some general information in this file about its contents.    */
		/* atm_address_export_file_header_info_add (atm_address_export_fptr, model_name); */
 
        /* Close the file -- it will opened by each node for "append"ing    */
        /* more information on a node by node basis.                        */
        fclose (atm_address_export_fptr);
        }

    /* Open the ATM Address information file to append more information.   */
    atm_address_export_fptr = fopen (atm_addr_info_file_name, "a");

	/* Obtain the name of this node */
	oms_tan_hname_get (node_id, node_name);

	fprintf (atm_address_export_fptr, "\n\n");
    fprintf (atm_address_export_fptr, "--------------------------------------------------------------------------\n");
    fprintf (atm_address_export_fptr, "                         Node Name   : %s\n", node_name);
    fprintf (atm_address_export_fptr, "                         ATM Address : %d\n", atm_address_info->atm_address);
    fprintf (atm_address_export_fptr, "--------------------------------------------------------------------------\n");
    fprintf (atm_address_export_fptr, "Level Id     Group Id     PGL Priority     Node Id           Peer Group Id\n");
    fprintf (atm_address_export_fptr, "--------------------------------------------------------------------------\n");
 
    for (row_count = 0; row_count < atm_address_info->level_count; row_count++)
        {
		fprintf (atm_address_export_fptr, "%-12d %-12d %-12d", 
								*(atm_address_info->level_info->level_id_ptr   + row_count), 
							    *(atm_address_info->level_info->group_id_ptr   + row_count),
								*(atm_address_info->level_info->pgl_priority_ptr + row_count));
									  
        temp_string = atm_node_id_string_get (atm_node_id_parray [row_count]);
        fprintf (atm_address_export_fptr, "%-22s", temp_string);
		op_prg_mem_free (temp_string);
 
        temp_string = atm_peer_group_id_string_get (atm_pg_id_parray [row_count]);
        fprintf (atm_address_export_fptr, "%-12s\n", temp_string);
		op_prg_mem_free (temp_string);
		} 

	/* Close the file */
	fclose (atm_address_export_fptr);

	FOUT;
	}



char*
atm_node_id_string_get (AtmT_Node_Id* atm_node_id_sptr)
	{

	char 	*temp_string = OPC_NIL; 
	char	temp_string1 [256] = "\0";
	char	temp_string2 [256] = "\0";
	char	temp_string3 [256] = "\0";
	int  	group_position_in_hierarchy = 0;
	int  	level_position_in_hierarchy = 0;

	/** This function translates the Node Id information in **/
	/** AtmT_Node_Id DS into a string .					    **/	
	FIN (atm_node_id_string_get (atm_node_id_sptr));

	/* Return Unknown if invalid node_id */ 
	if (atm_node_id_sptr == OPC_NIL)
		{
		temp_string = (char*) op_prg_mem_alloc ((strlen ("Unknown") + 1) * sizeof (char));
		strcpy (temp_string, "Unknown");
		FRET (temp_string);
		}

	sprintf (temp_string1, "%d", *(atm_node_id_sptr->level_hierarchy_info_ptr + level_position_in_hierarchy));
	level_position_in_hierarchy ++;

	/* Construct the initial part of the node_id which is <level(n)>.<level(n-1)>.<level(n-2)>.... */
	while (level_position_in_hierarchy <= atm_node_id_sptr->hierarchy_info_size)
		{
		sprintf (temp_string3, ".%d", *(atm_node_id_sptr->level_hierarchy_info_ptr + level_position_in_hierarchy));
		level_position_in_hierarchy ++;

		strcat (temp_string1, temp_string3);
		}

	/* Construct the rest of node_id which is <group(n)>.<group(n-1)>.<group(n-2)>.... */
	while (group_position_in_hierarchy <= atm_node_id_sptr->hierarchy_info_size)
		{
		sprintf (temp_string2, ".%d", *(atm_node_id_sptr->group_hierarchy_info_ptr + group_position_in_hierarchy));
		group_position_in_hierarchy ++;

		strcat (temp_string1, temp_string2);
		}

	/* Append ATM Address to be a part of Node Id */
	sprintf (temp_string2, ".%d", atm_node_id_sptr->atm_address);
	strcat (temp_string1, temp_string2);

	/* Allocate memory for exact length of the node_id_string */
	temp_string = (char*) op_prg_mem_alloc ((strlen (temp_string1) + 1) * sizeof (char));
	strcpy (temp_string, temp_string1);

	/* Return pointer to node_id_string */
	FRET (temp_string);
	}


char*
atm_peer_group_id_string_get (AtmT_Peer_Group_Id* atm_peer_group_id_sptr)
	{

	char 	*temp_string = OPC_NIL; 
	char	temp_string1 [256] = "\0";
	char	temp_string2 [256] = "\0";
	char	temp_string3 [256] = "\0";
	int  	level_position_in_hierarchy = 0;
	int  	group_position_in_hierarchy = 0;

	/** This function translates the Peer Group Id  **/
	/** information in AtmT_Peer_Group_Id  DS into  **/
	/** a string .					                **/	
	FIN (atm_peer_group_id_string_get (atm_peer_group_id_sptr));

	if (atm_peer_group_id_sptr == OPC_NIL)
		{
		temp_string = (char*) op_prg_mem_alloc ((strlen ("Unknown") + 1) * sizeof (char));
		strcpy (temp_string, "Unknown");
		FRET (temp_string);
		}

	sprintf (temp_string1, "%d", *(atm_peer_group_id_sptr->level_info_ptr + level_position_in_hierarchy));
	level_position_in_hierarchy++;

	/* Construct the initial part of the peer group id which is <level(n)>.<level(n-1)>.<level(n-2)>.... */
	while (level_position_in_hierarchy <= atm_peer_group_id_sptr->group_info_size)
		{
		sprintf (temp_string3, ".%d", *(atm_peer_group_id_sptr->level_info_ptr + level_position_in_hierarchy));
		level_position_in_hierarchy ++;

		strcat (temp_string1, temp_string3);
		}

	/* Construct the rest of peer group id which is <group(n)>.<group(n-1)>.<group(n-2)>.... */
	while (group_position_in_hierarchy <= atm_peer_group_id_sptr->group_info_size)
		{
		sprintf (temp_string2, ".%d", *(atm_peer_group_id_sptr->group_info_ptr + group_position_in_hierarchy));
		group_position_in_hierarchy ++;

		strcat (temp_string1, temp_string2);
		}

	/* Allocate memory for exact length of the pg_id_string */
	temp_string = (char*) op_prg_mem_alloc ((strlen (temp_string1) + 1) * sizeof (char));
	strcpy (temp_string, temp_string1);

	/* Return pointer to pg_id_string */
	FRET (temp_string);
	}


Boolean 
atm_node_id_equality_check (AtmT_Node_Id* atm_node_id_1, AtmT_Node_Id* atm_node_id_2)
	{
	int 			level_count;
	int				node_1_current_level_id, node_2_current_level_id;
	int				node_1_child_level_id, node_2_child_level_id;
	int				node_1_hierarchy_info_size, node_2_hierarchy_info_size;
	int				node_1_atm_address, node_2_atm_address;
	int*			node_1_group_hierarchy_info_ptr = OPC_NIL;
	int*			node_2_group_hierarchy_info_ptr = OPC_NIL;
	int*			node_1_level_hierarchy_info_ptr = OPC_NIL;
	int*			node_2_level_hierarchy_info_ptr = OPC_NIL;

	FIN (atm_node_id_equality_check (atm_node_id_1, atm_node_id_2));

	/* Perform sanity checks for NIL pointers */
	if (atm_node_id_1 == OPC_NIL && atm_node_id_2 != OPC_NIL)
		{
		FRET (OPC_FALSE);
		}
	else if (atm_node_id_1 != OPC_NIL && atm_node_id_2 == OPC_NIL)
		{
		FRET (OPC_FALSE);
		}
	else if (atm_node_id_1 == OPC_NIL && atm_node_id_2 == OPC_NIL)
		{
		FRET (OPC_TRUE);
		}

	/* Get the parameters from the Node ID	*/
	atm_node_id_param_get (atm_node_id_1, AtmC_Current_Level_Id, 		&node_1_current_level_id);
	atm_node_id_param_get (atm_node_id_2, AtmC_Current_Level_Id, 		&node_2_current_level_id);
	atm_node_id_param_get (atm_node_id_1, AtmC_Child_Level_Id, 			&node_1_child_level_id);
	atm_node_id_param_get (atm_node_id_2, AtmC_Child_Level_Id, 			&node_2_child_level_id);
	atm_node_id_param_get (atm_node_id_1, AtmC_Hierarchy_Info_Size, 	&node_1_hierarchy_info_size);
	atm_node_id_param_get (atm_node_id_2, AtmC_Hierarchy_Info_Size, 	&node_2_hierarchy_info_size);
	atm_node_id_param_get (atm_node_id_1, AtmC_Atm_Address, 			&node_1_atm_address);
	atm_node_id_param_get (atm_node_id_2, AtmC_Atm_Address, 			&node_2_atm_address);
	atm_node_id_param_get (atm_node_id_1, AtmC_Group_Hierarchy_Info, 	&node_1_group_hierarchy_info_ptr);
	atm_node_id_param_get (atm_node_id_2, AtmC_Group_Hierarchy_Info, 	&node_2_group_hierarchy_info_ptr);
	atm_node_id_param_get (atm_node_id_1, AtmC_Level_Hierarchy_Info, 	&node_1_level_hierarchy_info_ptr);
	atm_node_id_param_get (atm_node_id_2, AtmC_Level_Hierarchy_Info, 	&node_2_level_hierarchy_info_ptr);

	if ((node_1_current_level_id != node_2_current_level_id) ||
		(node_1_child_level_id != node_2_child_level_id) || 
		(node_1_hierarchy_info_size != node_2_hierarchy_info_size) ||
		(node_1_atm_address != node_2_atm_address))
		{
		/* The current_level or child_level Id was  */
		/* detected to be unequal 	       	    	*/
		/* Hierarchy Size being unequal means that  */
		/* they belong to different levels which is */
		/* already established by the comparison of */
		/* current Level Ids.			    		*/
		FRET (OPC_FALSE);
		}

	for (level_count = 0; level_count <= node_1_hierarchy_info_size; level_count ++)
		{
		if (*(node_1_group_hierarchy_info_ptr + level_count) != *(node_2_group_hierarchy_info_ptr + level_count))
			{
			FRET (OPC_FALSE);
			}
		if (*(node_1_level_hierarchy_info_ptr + level_count) != *(node_2_level_hierarchy_info_ptr + level_count))
			{
			FRET (OPC_FALSE);
			}
		}

	FRET (OPC_TRUE);
	}


Boolean 
atm_peer_group_id_equality_check (AtmT_Peer_Group_Id* atm_pg_id_1, 
									   AtmT_Peer_Group_Id* atm_pg_id_2)
	{
	int 		level_count;
	int			pg_1_level_id, pg_2_level_id;
	int			pg_1_size, pg_2_size;
	int*		pg_1_group_info_ptr = OPC_NIL;
	int*		pg_2_group_info_ptr = OPC_NIL;
	int*		pg_1_level_info_ptr = OPC_NIL;
	int*		pg_2_level_info_ptr = OPC_NIL;

	/** This function checks if two given Peer Group Ids			**/
	/** are equal. Returns a Boolean value on resolving the same	**/
	FIN (atm_peer_group_id_equality_check (atm_pg_id_1, atm_pg_id_2));

	/* Perform sanity checks for NIL pointers */
	if (atm_pg_id_1 == OPC_NIL && atm_pg_id_2 != OPC_NIL)
		{
		FRET (OPC_FALSE);
		}
	else if (atm_pg_id_1 != OPC_NIL && atm_pg_id_2 == OPC_NIL)
		{
		FRET (OPC_FALSE);
		}
	else if (atm_pg_id_1 == OPC_NIL && atm_pg_id_2 == OPC_NIL)
		{
		FRET (OPC_TRUE);
		}

	/* Get the parameters from the Peer Group ID	*/
	atm_peer_group_id_param_get (atm_pg_id_1, AtmC_Level_Id, 		&pg_1_level_id);
	atm_peer_group_id_param_get (atm_pg_id_2, AtmC_Level_Id, 		&pg_2_level_id);
	atm_peer_group_id_param_get (atm_pg_id_1, AtmC_Group_Info_Size, &pg_1_size);
	atm_peer_group_id_param_get (atm_pg_id_2, AtmC_Group_Info_Size, &pg_2_size);
	atm_peer_group_id_param_get (atm_pg_id_1, AtmC_Group_Info, 		&pg_1_group_info_ptr);
	atm_peer_group_id_param_get (atm_pg_id_2, AtmC_Group_Info, 		&pg_2_group_info_ptr);
	atm_peer_group_id_param_get (atm_pg_id_1, AtmC_Level_Info, 		&pg_1_level_info_ptr);
	atm_peer_group_id_param_get (atm_pg_id_2, AtmC_Level_Info, 		&pg_2_level_info_ptr);

	if ((pg_1_level_id != pg_2_level_id) || (pg_1_size != pg_2_size))
		{
		FRET (OPC_FALSE);
		}

	for (level_count = 0; level_count <= atm_pg_id_1->group_info_size; level_count++)
		{
		if (*(pg_1_group_info_ptr + level_count) != *(pg_2_group_info_ptr + level_count))
			{
			FRET (OPC_FALSE);
			}
		if (*(pg_1_level_info_ptr + level_count) != *(pg_2_level_info_ptr + level_count))
			{
			FRET (OPC_FALSE);
			}
		}

	FRET (OPC_TRUE);
	}


Compcode
atm_node_id_param_get (AtmT_Node_Id* node_id, AtmC_Node_Id param, void* value_ptr)
	{
	int*			int_value_ptr = OPC_NIL;
	int**			int_value_pptr = OPC_NIL;
	
	/** This procedure will return the value of the requested 	**/
	/** parameter in the node ID passed in.						**/
	FIN (atm_node_id_param_get (node_id, param, value_ptr));
	
	if (node_id == OPC_NIL)
		{
		FRET (OPC_COMPCODE_FAILURE);
		}
	
	switch (param)
		{
		case (AtmC_Current_Level_Id):
			{
			int_value_ptr = (int*) value_ptr;
			*int_value_ptr = node_id->current_level_id;
			break;
			}
		case (AtmC_Child_Level_Id):
			{
			int_value_ptr = (int*) value_ptr;
			*int_value_ptr = node_id->child_level_id;
			break;
			}
	    case (AtmC_Level_Hierarchy_Info):
			{
			int_value_pptr = (int**) value_ptr;
			*int_value_pptr = node_id->level_hierarchy_info_ptr;
			break;
			}
		case (AtmC_Group_Hierarchy_Info):
			{
			int_value_pptr = (int**) value_ptr;
			*int_value_pptr = node_id->group_hierarchy_info_ptr;
			break;
			}
		case (AtmC_Hierarchy_Info_Size):
			{
			int_value_ptr = (int*) value_ptr;
			*int_value_ptr = node_id->hierarchy_info_size;
			break;
			}
		case (AtmC_Atm_Address):
			{
			int_value_ptr = (int*) value_ptr;
			*int_value_ptr = node_id->atm_address;
		    break;
			}
		default:
			{
			atm_address_error ("Invalid parameter passed into atm_node_id_param_get", OPC_NIL);
			}
		}
	
	FRET (OPC_COMPCODE_SUCCESS);
	}


Compcode
atm_peer_group_id_param_get (AtmT_Peer_Group_Id* peer_group_id, AtmC_Peer_Group_Id param, void* value_ptr)
	{
	int*			int_value_ptr = OPC_NIL;
	int**			int_value_pptr = OPC_NIL;
	
	/** This procedure will return the value of the requested 	**/
	/** parameter in the peer group ID passed in.				**/
	FIN (atm_peer_group_id_param_get (peer_group_id, param, value_ptr));
	
	if (peer_group_id == OPC_NIL)
		{
		FRET (OPC_COMPCODE_FAILURE);
		}
	
	switch (param)
		{
		case (AtmC_Level_Id):
			{
			int_value_ptr = (int*) value_ptr;
			*int_value_ptr = peer_group_id->level_id;
			break;
			}
		case (AtmC_Level_Info):
			{
			int_value_pptr = (int**) value_ptr;
			*int_value_pptr = peer_group_id->level_info_ptr;
			break;
			}
		case (AtmC_Group_Info):
			{
			int_value_pptr = (int**) value_ptr;
			*int_value_pptr = peer_group_id->group_info_ptr;
			break;
			}
		case (AtmC_Group_Info_Size):
			{
			int_value_ptr = (int*) value_ptr;
			*int_value_ptr = peer_group_id->group_info_size;
			break;
			}
		default:
			{
			atm_address_error ("Invalid parameter passed into atm_peer_group_id_param_get", OPC_NIL);
			}
		}
	
	FRET (OPC_COMPCODE_SUCCESS);
	}


Compcode
atm_node_id_param_set (AtmT_Node_Id* node_id, AtmC_Node_Id param, ...)
	{
	va_list			arg_list;
	
	/** This procedure will set the value of the requested 		**/
	/** parameter in the node ID passed in.						**/
	FIN (atm_node_id_param_set (node_id, param, ...));
	
	if (node_id == OPC_NIL)
		{
		FRET (OPC_COMPCODE_FAILURE);
		}
	
	/* Initialize the list of arguments. Though a list arguments may	*/
    /* not always be passed this approach will help us identify the		*/
    /* data type of the parameters and appropriately cast it.			*/
    va_start (arg_list, param);
	
	switch (param)
		{
		case (AtmC_Current_Level_Id):
			{
			node_id->current_level_id = va_arg (arg_list, int);
			break;
			}
		case (AtmC_Child_Level_Id):
			{
			node_id->child_level_id = va_arg (arg_list, int);
			break;
			}
	    case (AtmC_Level_Hierarchy_Info):
			{
			node_id->level_hierarchy_info_ptr = va_arg (arg_list, int*);
			break;
			}
		case (AtmC_Group_Hierarchy_Info):
			{
			node_id->group_hierarchy_info_ptr = va_arg (arg_list, int*);
			break;
			}
		case (AtmC_Hierarchy_Info_Size):
			{
			node_id->hierarchy_info_size = va_arg (arg_list, int);
			break;
			}
		case (AtmC_Atm_Address):
			{
			node_id->atm_address = va_arg (arg_list, int);
		    break;
			}
		default:
			{
			atm_address_error ("Invalid parameter passed into atm_node_id_param_set", OPC_NIL);
			}
		}
	
	FRET (OPC_COMPCODE_SUCCESS);
	}


Compcode
atm_peer_group_id_param_set (AtmT_Peer_Group_Id* peer_group_id, AtmC_Peer_Group_Id param, ...)
	{
	va_list			arg_list;
	
	/** This procedure will return the value of the requested 	**/
	/** parameter in the peer group ID passed in.				**/
	FIN (atm_peer_group_id_param_set (peer_group_id, param, ...));
	
	if (peer_group_id == OPC_NIL)
		{
		FRET (OPC_COMPCODE_FAILURE);
		}
	
	/* Initialize the list of arguments. Though a list arguments may	*/
    /* not always be passed this approach will help us identify the		*/
    /* data type of the parameters and appropriately cast it.			*/
    va_start (arg_list, param);
	
	switch (param)
		{
		case (AtmC_Level_Id):
			{
			peer_group_id->level_id = va_arg (arg_list, int);
			break;
			}
		case (AtmC_Level_Info):
			{
			peer_group_id->level_info_ptr = va_arg (arg_list, int*);
			break;
			}
		case (AtmC_Group_Info):
			{
			peer_group_id->group_info_ptr = va_arg (arg_list, int*);
			break;
			}
		case (AtmC_Group_Info_Size):
			{
			peer_group_id->group_info_size = va_arg (arg_list, int);
			break;
			}
		default:
			{
			atm_address_error ("Invalid parameter passed into atm_peer_group_id_param_set", OPC_NIL);
			}
		}
	
	FRET (OPC_COMPCODE_SUCCESS);
	}


/* --------------------------------------------------- */
/*													   */
/* ---------- Local Function Definitions ------------- */
/*													   */
/* --------------------------------------------------- */

int atm_address_find (Objid pnni_module_id)
	{
	Objid			own_node_objid;
	int				atm_layer_address;
	List*			proc_record_handle_list_ptr;
	int				record_handle_list_size;
	OmsT_Pr_Handle 	process_record_handle;
	
	/** Find the ATM Address of this node from the Process Registry **/
	/** ATM Address is registered by the ATM_Layer module.			**/
	FIN (atm_address_find (pnni_module_id));

	own_node_objid = op_topo_parent (pnni_module_id);

	/* Obtain the process record handle of the tpal process that resides in the local node. */
	proc_record_handle_list_ptr = op_prg_list_create ();
	oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr,
		"node objid",		OMSC_PR_OBJID,		own_node_objid,
		"protocol",			OMSC_PR_STRING,		"atm_layer",
		OPC_NIL);

	record_handle_list_size = op_prg_list_size (proc_record_handle_list_ptr);
	if (record_handle_list_size != 1)
		{
		/* Error if there are more than one ATM Layer processes in the local node. */
		atm_address_error ("Either zero or several ATM Layer processes in the local node", OPC_NIL);
		}
	else
		{
		process_record_handle = (OmsT_Pr_Handle) op_prg_list_access (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);

		/* Obtain the address of the ATM_Layer module. */
		oms_pr_attr_get (process_record_handle, "address", OMSC_PR_INT32, &atm_layer_address);
		}

	/* Deallocate the list pointer. */
	op_prg_mem_free (proc_record_handle_list_ptr);

	FRET (atm_layer_address);
	}

static void 
atm_address_error (const char* msg, const char* msg1)
	{
	/** Print an error message and exit the simulation **/
	op_sim_end ("Error in ATM Hierarchical Address Package", msg, msg1, OPC_NIL);
    }


static AtmT_Address_Info* 
atm_address_info_mem_alloc (void)
	{
	AtmT_Address_Info* address_info_ptr = OPC_NIL;

	FIN (atm_address_info_mem_alloc (void));

	address_info_ptr = (AtmT_Address_Info*) op_prg_mem_alloc (sizeof (AtmT_Address_Info));

	if (address_info_ptr == OPC_NIL)
		atm_address_error ("Unable to allocate memory to store ATM Address Information", OPC_NIL);

	address_info_ptr->level_count = OPC_INT_UNDEF;
	address_info_ptr->atm_address = OPC_INT_UNDEF;
	address_info_ptr->level_info  = OPC_NIL;
		
	FRET (address_info_ptr);
	}

static AtmT_Node_Id*
atm_node_id_mem_alloc (void)
	{
	AtmT_Node_Id*	node_id_ptr = OPC_NIL;

	FIN (atm_node_id_mem_alloc (void));

	node_id_ptr = (AtmT_Node_Id*) op_prg_mem_alloc (sizeof (AtmT_Node_Id));

	if (node_id_ptr == OPC_NIL)
		atm_address_error ("Unable to allocate memory while creating a new Node Id", OPC_NIL);

	node_id_ptr->current_level_id 			= OPC_INT_UNDEF;
	node_id_ptr->child_level_id   			= OPC_INT_UNDEF;
	node_id_ptr->level_hierarchy_info_ptr 	= OPC_NIL;
	node_id_ptr->group_hierarchy_info_ptr 	= OPC_NIL;
	node_id_ptr->hierarchy_info_size 		= OPC_INT_UNDEF;
	node_id_ptr->atm_address				= OPC_INT_UNDEF;

	FRET (node_id_ptr);
	}

static AtmT_Peer_Group_Id*
atm_peer_group_id_mem_alloc (void)
	{
	AtmT_Peer_Group_Id*		pg_id_ptr = OPC_NIL;
	
	FIN (atm_peer_group_id_mem_alloc (void));
	
	pg_id_ptr = (AtmT_Peer_Group_Id*) op_prg_mem_alloc (sizeof (AtmT_Peer_Group_Id));
	
	if (pg_id_ptr == OPC_NIL)
		atm_address_error ("Unable to allocate memory while creating a new Peer Group Id", OPC_NIL);
	
	pg_id_ptr->level_id = OPC_INT_UNDEF;
	pg_id_ptr->level_info_ptr = OPC_NIL;
	pg_id_ptr->group_info_ptr = OPC_NIL;
	pg_id_ptr->group_info_size = OPC_INT_UNDEF;
	
	FRET (pg_id_ptr);
	}

