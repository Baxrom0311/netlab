/* PROVENANCE: the reference's own process model wireless/smac/smart_mac_config.pr.m, OPNET Modeler 14.5 standard model library,
 * turned into its C form by the reference's own tool in the reference VM on 2026-12-22:
 *   op_mko.exe -type pr -m smart_mac_config -mod_dirs C:\Users\Docker\nlgen_pr
 * (26269 bytes, 693 lines as generated; sha256 1fc4bb4e20c7043da5d98a95cbd34c49eaae579c535f0caa0088501f3a1a27a1).
 * The installation ships this model as a .pr.m only. Manifest row: model `smart_mac_config` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum; eight
 * models that DO ship a .pr.c were regenerated the same way and each differs from the shipped
 * file in the stamp line only. Not our work. Used under the permission recorded in
 * sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: smart_mac_config.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char smart_mac_config_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA59 6B2AFA59 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include "smart_mac_support.h"
#include <math.h>

/* Function prototypes.	*/
static void		smac_sv_init (void);
static void		smac_contention_domain_info_dump (void);
static void		smac_contention_domain_create (SmacT_Contention_Domain_Info* contention_domain, int domain_id);
static void		smac_contention_set_create (SmacT_Contention_Set_Info** contention_set_pptr, int smac_node_type, int starting_index);
static void		smac_contention_all_sets_dump (SmacT_Contention_Domain_Info* contention_domain_ptr);
static void		smac_contention_set_info_dump (SmacT_Contention_Set_Info* set_ptr);




/* End of Header Block */

#if !defined (VOSD_NO_FIN)
#undef	BIN
#undef	BOUT
#define	BIN		FIN_LOCAL_FIELD(_op_last_line_passed) = __LINE__ - _op_block_origin;
#define	BOUT	BIN
#define	BINIT	FIN_LOCAL_FIELD(_op_last_line_passed) = 0; _op_block_origin = __LINE__;
#else
#define	BINIT
#endif /* #if !defined (VOSD_NO_FIN) */



/* State variable definitions */
typedef struct
	{
	/* Internal state tracking for FSM */
	FSM_SYS_STATE
	/* State Variables */
	SmacT_Contention_Domain_Info			cont_domain                                     ;	/* Stores the global contention domain information.  */
	} smart_mac_config_state;

#define cont_domain             		op_sv_ptr->cont_domain

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	smart_mac_config_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((smart_mac_config_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
smac_sv_init (void)
	{
	Objid				my_objid, own_node_objid;
	Objid				contention_table_objid, row_objid, compound_objid;
	int					row_count, row_idx;
	double				data_rate_mbps;
	double				global_broadcast_drop_prob, global_unicast_drop_prob;
	OmsT_Pr_Handle		own_process_record_handle;
	Prohandle			own_prohandle;
	char				name_str [512];
	int					toggle_value_int;

	/** Initialize the state variables and read	in the	**/
	/** attributes of the node							**/
	FIN (smac_sv_init (void));
	
	/* Own object ID									*/
	my_objid = op_id_self ();
	
	/* Obtain the node's object identifier.				*/
	own_node_objid = op_topo_parent (my_objid);
	
	/* Obtain the transmission attributes.				*/
	op_ima_obj_attr_get (my_objid, "Contention Configuration Parameters", &compound_objid);
		
	/* Get the row objid.								*/
	compound_objid = op_topo_child (compound_objid, OPC_OBJTYPE_GENERIC, 0);
	
	/* Get the average number of contenders.			*/
	op_ima_obj_attr_get_int32 (compound_objid, "Average Number of Contenders", &(cont_domain.avg_num_contenders));
	
	/* Get the dropping probabilities.					*/
	op_ima_obj_attr_get_dbl (compound_objid, "Unicast Dropping Probability", &(global_unicast_drop_prob));
	op_ima_obj_attr_get_dbl (compound_objid, "Broadcast Dropping Probability", &(global_broadcast_drop_prob));

	/* Get the reachability update time.				*/
	op_ima_obj_attr_get_dbl (compound_objid, "Reachability Update Time", &(cont_domain.reach_update_time));

	/* Get the position change threshold.				*/
	op_ima_obj_attr_get_dbl (compound_objid, "Position Change Threshold", &(cont_domain.pos_change_threshold));
	
	/* Determine the number of rows	in the contention	*/
	/* table.											*/
	op_ima_obj_attr_get (compound_objid, "Contention Table", &contention_table_objid);
	row_count = op_topo_child_count (contention_table_objid, OPC_OBJTYPE_GENERIC);

	/* Allocate memory for the contention table.		*/
	cont_domain.contention_table_ptr = (SmacT_Contention_Table_Info *) op_prg_mem_alloc (sizeof (SmacT_Contention_Table_Info));
	
	/* Allocate memory for all rows in the table.		*/
	cont_domain.contention_table_ptr->contention_entry_array = (SmacT_Contention_Tbl_Entry *) op_prg_mem_alloc (row_count * sizeof (SmacT_Contention_Tbl_Entry));
	
	/* Store the row count in the contention table.		*/
	cont_domain.contention_table_ptr->total_rows = 	row_count;
	
	/* Parse each row of the contention table attribute and store it in memory.	*/
	for (row_idx = 0; row_idx < row_count; row_idx++)
		{
		/* Get the row objid.							*/
		row_objid = op_topo_child (contention_table_objid, OPC_OBJTYPE_GENERIC, row_idx);
		
		/* Read the attributes in this row.				*/	
		/* Get the range for the number of users that	*/
		/* corresponds to this row.						*/
		op_ima_obj_attr_get_int32 (row_objid, "Number of Contenders", 
			&(cont_domain.contention_table_ptr->contention_entry_array[row_idx].number_of_nodes));
		
		/* Get the expected throughput in Mbps.			*/
		op_ima_obj_attr_get_dbl (row_objid, "Expected Network Throughput", &data_rate_mbps);
		
		/* Convert Mbps to bps.							*/
		cont_domain.contention_table_ptr->contention_entry_array[row_idx].tx_data_rate_bps = data_rate_mbps * 1000000;

			/* Get the expected throughput in Mbps.			*/
		op_ima_obj_attr_get_dbl (row_objid, "Average Retransmissions", 
			&(cont_domain.contention_table_ptr->contention_entry_array[row_idx].retransmission_avg));

		/* Get the expected dropping probability.		*/		
		if (global_unicast_drop_prob == -1)
			op_ima_obj_attr_get_dbl (row_objid, "Unicast Dropping Probability", 
				&(cont_domain.contention_table_ptr->contention_entry_array[row_idx].unicast_drop_probability));
		else
			cont_domain.contention_table_ptr->contention_entry_array[row_idx].unicast_drop_probability = global_unicast_drop_prob;
		
		/* Get the expected dropping probability.		*/		
		if (global_broadcast_drop_prob == -1)
			op_ima_obj_attr_get_dbl (row_objid, "Broadcast Dropping Probability", 
				&(cont_domain.contention_table_ptr->contention_entry_array[row_idx].broadcast_drop_probability));
		else
			cont_domain.contention_table_ptr->contention_entry_array[row_idx].broadcast_drop_probability = global_broadcast_drop_prob;
		}
	
	/* Obtain the hidden node collision transmission 	*/
	/* attributes.										*/
	op_ima_obj_attr_get (my_objid, "Hidden Node Collision Parameters", &compound_objid);
		
	/* Get the row objid.								*/
	compound_objid = op_topo_child (compound_objid, OPC_OBJTYPE_GENERIC, 0);
	
	/* Get hidden node collision check flag.			*/
	op_ima_obj_attr_get_toggle (compound_objid, "Hidden Node Collision Detection", &toggle_value_int);
	cont_domain.hidden_node_check_flag = (Boolean) toggle_value_int;

	/* Get the overhead due to physical layer.			*/
	op_ima_obj_attr_get_int32 (compound_objid, "Radio Frame Overhead", &(cont_domain.phy_overhead));
	
	/* Get the overhead due to acknowledgement frame.	*/
	op_ima_obj_attr_get_int32 (compound_objid, "Acknowledgement Frame Size", &(cont_domain.ack_overhead));
	
	/* Get the maximum retransmission limit.			*/
	op_ima_obj_attr_get_int32 (compound_objid, "Maximum Number of Retransmissions", &(cont_domain.max_retransmission_count));		
	
	/* Get physical channel data rate.					*/
	op_ima_obj_attr_get_dbl (compound_objid, "Physical Channel Data Rate", &(cont_domain.phy_chnl_data_rate));
	
	/* Obtain the process's process handle.				*/
	own_prohandle = op_pro_self ();

	/* Obtain the name of the process.					*/
	op_ima_obj_attr_get_str (my_objid, "process model", 512, name_str);
	
	/* Register Wlan MAC process in the model wide 		*/
	/* registry.										*/
	own_process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register (own_node_objid, my_objid, own_prohandle, name_str);

	/* Set this node's contention information in the 		*/
	/* model-wide registry.									*/	
	oms_pr_attr_set (own_process_record_handle,
		"protocol",					OMSC_PR_STRING,			"smart_mac_config",
		"contention_domain_info",  	OMSC_PR_POINTER,  	    &(cont_domain),
		OPC_NIL);                                       

	FOUT;
	}

static void
smac_contention_domain_info_dump (void)
	{
	int		row_idx;
	int		row_count;
	
	/** Printing the contention domain global information.	**/
	FIN(smac_contention_domain_info_print (void));

	/* Printing a header for the contention domain 			*/
	/* information.											*/
	printf ("Contention Domain Information\n===========================\n");
	printf ("Average Number of Contenders [%d]\n", cont_domain.avg_num_contenders);
	printf ("Total Number of Nodes [%d]\n\n", cont_domain.total_nodes);
	row_count = cont_domain.contention_table_ptr->total_rows;
	printf ("   Number        Network           Unicast Drop    Broadcast Drop   Retx Avg\n");		
	printf ("  of nodes      throughput         probability     probability\n");

	/* Parse each row of the contention table attribute and	*/
	/* store it in memory.									*/
	for (row_idx = 0; row_idx < row_count; row_idx++)
		{
		printf ("  %4d       %10.6f Mbps        %f        %f        %f\n", 
			cont_domain.contention_table_ptr->contention_entry_array[row_idx].number_of_nodes,
			cont_domain.contention_table_ptr->contention_entry_array[row_idx].tx_data_rate_bps / 1000000,
			cont_domain.contention_table_ptr->contention_entry_array[row_idx].unicast_drop_probability,
			cont_domain.contention_table_ptr->contention_entry_array[row_idx].broadcast_drop_probability,
			cont_domain.contention_table_ptr->contention_entry_array[row_idx].retransmission_avg);
		}
	
	FOUT;
	}

static void
smac_contention_all_sets_dump (SmacT_Contention_Domain_Info* contention_domain_ptr)
	{
	
	/** Printing information about all contenders within the 	**/	
	/** contention domain.										**/
	FIN (smac_contenders_list_info_dump (void));

	/* Header.													*/
	printf ("========================================\n");
	printf ("Members count (%d), mobiles (%d), fixed (%d).\n", contention_domain_ptr->total_nodes, 
		contention_domain_ptr->mobile_set_ptr->nodes_count, contention_domain_ptr->fix_set_ptr->nodes_count);
	
	/* Dump the fix contention set.								*/
	printf ("-----------------------------------------\n");	
	printf ("Fixed nodes list:\n");
	smac_contention_set_info_dump (contention_domain_ptr->fix_set_ptr);
	
	/* Dump the mobile contention set.							*/	
	printf ("-----------------------------------------\n");	
	printf ("Mobile nodes list:\n");
	smac_contention_set_info_dump (contention_domain_ptr->mobile_set_ptr);
	printf ("========================================\n");			
	
	FOUT;
	}

static void
smac_contention_set_info_dump (SmacT_Contention_Set_Info* set_ptr)
	{
	int i;
	
	/** Printing information about all contenders within the 	**/	
	/** contention domain.										**/
	FIN (smac_contenders_list_info_dump (void));

	/*	Browse through the members of the contention domain.	*/
	for (i = 0; i < set_ptr->nodes_count; i++ )
		{
		printf ("\t[%d] NAME(%s), TxRge(%f), Pos(%f, %f, %f), IDX(%d)\n", i, set_ptr->members_array_ptr[i]->node_name_str/*(int) (set_ptr->members_array_ptr[i]->mac_addr_objid)*/,
			set_ptr->members_array_ptr[i]->tx_range, 	set_ptr->members_array_ptr[i]->pos.x, set_ptr->members_array_ptr[i]->pos.y, 
			set_ptr->members_array_ptr[i]->pos.z, set_ptr->members_array_ptr[i]->index);
		}
	
	FOUT;
	}
	
static void
smac_contention_domain_create (SmacT_Contention_Domain_Info* contention_domain_ptr, int PRG_ARG_UNUSED (domain_id))
	{
	int			last_fix_bit_index;
	
	/** A contention domain is defined by two contention sets:			**/
	/** a) mobile contention set; b) fix contention set.				**/
	/** This function creates both contention sets and initialize the 	**/
	/** corresponding member counts values (fix, mobile and total).		**/
	/** Currently a single domain is supported.							**/
	FIN (smac_contention_domain_create ());
	
	/* For every contention domain create two contention sets: mobile 	*/
	/* set and fixed set.												*/
	smac_contention_set_create (&(contention_domain_ptr->fix_set_ptr), SMACC_NODE_FIX, 0);

	/* Reachability bitmap is initialized differently if there are no	*/
	/* fix nodes in the network, check for that.						*/
	if (contention_domain_ptr->fix_set_ptr->nodes_count > 0)
		{
		/* When there are fix nodes in the network a bit mask for the	*/
		/* segment that will contain fix and mobile nodes must be 		*/
		/* created. The bit mask will allow to reset only the bits that	*/
		/* corresponds to mobile nodes when the SMAC nodes (under some	*/
		/* cases) need to update their reachability bitmap.				*/
		
		/* Example: 72 fixed nodes and  120 mobile.							*/
		/* This is how the fix and mobile nodes will be distributed			*/
		/* in the reachability bitmap.										*/
		/*																	*/
		/*	  			last_fix_nodes_segment_index = floor(72/64) = 1		*/
		/*								 |									*/		
		/*								 v									*/				
		/*      segment 0       |      segment 1     |    segment 3			*/		
		/*  0123456789    ... 63|0123456789    ... 63|0123456789    ... 63	*/
		/*  --------------------|--------------------|--------------------	*/
		/* |                    |                    |                    | */    
		/* |ffffffffffffff...fff|ffffffffmmmmmm...mmm|mmmmmmmmmmmmmm...mmm|	*/
		/* |                    |                    |                    |	*/
		/*  --------------------|--------------------|--------------------	*/
		/*                              ^   								*/
		/*                              |									*/      
		/*                   last_fix_bit_index = 72 mod 64 = 8				*/
		/*                              									*/      
		/*                       -------------------- 						*/
		/*                      |                    |						*/		
		/*                      |11111111000000...000|						*/
		/*                      |                    |						*/
		/*                       -------------------- 						*/
		/*                      \        			 /						*/      
		/*                        __________________      					*/      
		/*                                |									*/      		
		/*            last_fix_nodes_segment_mask = (2^8) -1 = 	255			*/
		/* 																	*/
		/* last_fix_nodes_segment_mask is used to reset the mobile bit flags*/
		/* in the segment indicated by last_fix_nodes_segment_index, without*/		
		/* afecting the status of the bit flags that corresponds to fix 	*/
		/* nodes.															*/
		
		/* Since there are fixed node in the network, compute the 		*/
		/* segment within the reachability bitmap that will contain		*/
		/* information about both fix and mobile nodes.					*/
		contention_domain_ptr->bitmap_info.last_fix_nodes_segment_index = 
			(int) floor ((double) (contention_domain_ptr->fix_set_ptr->nodes_count) / (double) SMACC_BITMAP_SEG_SIZE);
		
		/* Get the the remainder of the total count	of fix nodes divided*/
		/* by the size of each segement in the reachability bitmap.		*/
		/* The remainder is equal to the number of bits that will 		*/
		/* represent fix nodes in the segment where fix and mobile are	*/
		/* mixed.														*/
		last_fix_bit_index = contention_domain_ptr->fix_set_ptr->nodes_count % SMACC_BITMAP_SEG_SIZE;

		/* Now create a bit mask that covers only the fix nodes in the 	*/
		/* last	bitmap segment for fixed nodes.							*/
		contention_domain_ptr->bitmap_info.last_fix_nodes_segment_mask = (OpT_uInt64) pow (2, (last_fix_bit_index)) - 1;

		}
	else
		contention_domain_ptr->bitmap_info.last_fix_nodes_segment_index = -1;

	/* Now , create the mobile contention set.							*/
	smac_contention_set_create (&(contention_domain_ptr->mobile_set_ptr), SMACC_NODE_MOB, contention_domain_ptr->fix_set_ptr->nodes_count);
	
	/* Get the total number of members of this domain.					*/
	contention_domain_ptr->total_nodes = contention_domain_ptr->fix_set_ptr->nodes_count + contention_domain_ptr->mobile_set_ptr->nodes_count;	

	/* Check if there are SMAC nodes in the network.					*/	
	if (contention_domain_ptr->total_nodes == 0)
		op_sim_end ("No Smart MAC modules/nodes located in the network.", "","","");

	/* Initialize the number of segments used by the reachability 		*/
	/* bitmap.															*/
	contention_domain_ptr->bitmap_info.bitmap_segments_count = (int) ceil ((double)(contention_domain_ptr->total_nodes) / (double) (SMACC_BITMAP_SEG_SIZE));
	
	FOUT;
	}
	
static void
smac_contention_set_create (SmacT_Contention_Set_Info** contention_set_pptr, int smac_node_type, int starting_index)
	{
	OmsT_Pr_Handle					process_record_handle;
	List							proc_record_handle_list;
	SmacT_Contention_Member_Info*	tmp_member_info_ptr;
	List							tmp_member_list;
	int								i;	
	
	/** Creates a contention set for the specified contention domain.	**/
	/** smac node type indicates which of the two contention set will	**/
	/** be created: mobile or fix. The contention domain is integrated	**/
	/** by both.														**/
	FIN (smac_contention_set_create ());

	/* Initialize a list.												*/
	op_prg_list_init (&proc_record_handle_list);;
	
	/* Search for the fixed/mobile SMACs modules in the network that 	*/
	/* are in the same contention domain with us. Currently a single 	*/
	/* contention domain is used.										*/
	oms_pr_process_discover (OPC_OBJID_INVALID, &proc_record_handle_list, 
		"mac_type",			OMSC_PR_STRING,	 		 "wireless_smac",
		"protocol",			OMSC_PR_STRING,			 "mac",
		"mobile node",		OMSC_PR_INT32,			 smac_node_type,	
		OPC_NIL);

	/* Allocate memory for the contention set.							*/
	*contention_set_pptr = (SmacT_Contention_Set_Info *) op_prg_mem_alloc (sizeof (SmacT_Contention_Set_Info));
		
	/* If no SMAC nodes are located, abandon further processing.		*/
	if (((*contention_set_pptr)->nodes_count = op_prg_list_size (&proc_record_handle_list)) == 0)
		FOUT;

	/* Allocate memory for all the pointers in the member's array.		*/
	(*contention_set_pptr)->members_array_ptr = (SmacT_Contention_Member_Info **) 
			op_prg_mem_alloc (((*contention_set_pptr)->nodes_count) * sizeof (SmacT_Contention_Member_Info *));

	/* Create the temporary list for sorting the list of memebers.		*/
	op_prg_list_init (&tmp_member_list);
	
	/* Scan through all the members in the record handle list.			*/
	for (i = 0; i < (*contention_set_pptr)->nodes_count; i++ )
		{
		/*	Obtain a handle on the process record.						*/
		process_record_handle = (OmsT_Pr_Handle) op_prg_list_access (&proc_record_handle_list, i);

		/* Get the member's contention information.						*/
		oms_pr_attr_get (process_record_handle, "contention record", OMSC_PR_POINTER, &(tmp_member_info_ptr));

		/* Insert the member sorting by the MAC addresses.				*/
		op_prg_list_insert_sorted (&tmp_member_list, tmp_member_info_ptr, smac_list_elem_add_comp);	
		}
	
	/* Deallocate memory used for process discovery	*/
	while (op_prg_list_size (&proc_record_handle_list))
		{
		op_prg_list_remove (&proc_record_handle_list, OPC_LISTPOS_HEAD);
		}

	/* After the member's list is completed, now transfer the sorted	*/
	/* list to the contention set array.								*/
	for (i = 0; (i < (*contention_set_pptr)->nodes_count) && (op_prg_list_size (&tmp_member_list) != 0); i++ )
		{
		/* Store the member in the contention set array.				*/
		(*contention_set_pptr)->members_array_ptr [i] = (SmacT_Contention_Member_Info *) 
			op_prg_list_remove (&tmp_member_list, OPC_LISTPOS_HEAD);
		
		/* Assign the corresponding position index within the global	*/
		/* contention domain list.										*/
		(*contention_set_pptr)->members_array_ptr [i]->index = i + starting_index;
		}
	
	FOUT;
	}

/* End of Function Block */

/* Undefine optional tracing in FIN/FOUT/FRET */
/* The FSM has its own tracing code and the other */
/* functions should not have any tracing.		  */
#undef FIN_TRACING
#define FIN_TRACING

#undef FOUTRET_TRACING
#define FOUTRET_TRACING

#if defined (__cplusplus)
extern "C" {
#endif
	void smart_mac_config (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_smart_mac_config_init (int * init_block_ptr);
	void _op_smart_mac_config_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_smart_mac_config_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_smart_mac_config_alloc (VosT_Obtype, int);
	void _op_smart_mac_config_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
smart_mac_config (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (smart_mac_config ());

		{


		FSM_ENTER_NO_VARS ("smart_mac_config")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "init", "smart_mac_config [init enter execs]")
				FSM_PROFILE_SECTION_IN ("smart_mac_config [init enter execs]", state0_enter_exec)
				{
				/* Parse attributes and initialize state variables.				*/
				smac_sv_init ();
					
				/* Schedule a self interrupt to wait for Smart MAC modules 	*/
				/* to move to next state after registering.						*/
				/* Infromation about Smart MAC modules will be fully available	*/
				/* through the registry after three interrupts.					*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"smart_mac_config")


			/** state (init) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "init", "smart_mac_config [init exit execs]")
				FSM_PROFILE_SECTION_IN ("smart_mac_config [init exit execs]", state0_exit_exec)
				{
				/* At this point the contention members have placed	*/
				/* their information in the regitry.				*/
				/* Discover all the Smart MAC modules and create 	*/
				/* the global contention list.						*/
				smac_contention_domain_create (&cont_domain, 0);
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (init) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "init", "idle", "tr_6", "smart_mac_config [init -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (idle) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "idle", state1_enter_exec, "smart_mac_config [idle enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"smart_mac_config")


			/** state (idle) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "idle", "smart_mac_config [idle exit execs]")


			/** state (idle) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "idle", "idle", "tr_5", "smart_mac_config [idle -> idle : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"smart_mac_config")
		}
	}




void
_op_smart_mac_config_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_smart_mac_config_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		smac_contention_domain_info_dump ();
		smac_contention_all_sets_dump (&cont_domain);
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_smart_mac_config_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_smart_mac_config_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_smart_mac_config_svar function. */
#undef cont_domain

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_smart_mac_config_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_smart_mac_config_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (smart_mac_config)",
		sizeof (smart_mac_config_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_smart_mac_config_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	smart_mac_config_state * ptr;
	FIN_MT (_op_smart_mac_config_alloc (obtype))

	ptr = (smart_mac_config_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "smart_mac_config [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_smart_mac_config_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	smart_mac_config_state		*prs_ptr;

	FIN_MT (_op_smart_mac_config_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (smart_mac_config_state *)gen_ptr;

	if (strcmp ("cont_domain" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cont_domain);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

