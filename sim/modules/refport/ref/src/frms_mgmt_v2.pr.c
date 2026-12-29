/* PROVENANCE: the reference's own process model frelay/frms_mgmt_v2.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m frms_mgmt_v2 -mod_dirs C:\Users\Docker\nlgen_pr
 * (35451 bytes, 952 lines as generated; sha256 0b000091ad01f652db3806a435d0fe822bb7631516d8cc17225c8019e17ae6ad).
 * The installation ships this model as a .pr.m only. Manifest row: model `frms_mgmt_v2` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: frms_mgmt_v2.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char frms_mgmt_v2_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA35 6B2AFA35 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/*	Include external header file for definitions of the	*/
/*	common macros used in the frame relay models.		*/
#include 	<oms_pr.h>
#include	<frms_interfaces_v2.h>
#include	<frms_topo_interfaces.h>
/*	Define transition macros.							*/
#define	FR_ADMIN_PROC		((op_intrpt_type () == OPC_INTRPT_STRM) ||		\
							((op_intrpt_type () == OPC_INTRPT_REMOTE) &&	\
							 (op_intrpt_code () == FRMSC_FRAD_STRT_ADM_PROC)))

/*	Define symbolic constants used for creating routes	*/
/*	and establishing PVC connections.					*/
#define	FRMSC_MAX_HOPS				10
#define	FRMSC_MAX_PORTS				64

/*	Define constants for enabling and disabling the		*/
/*	DLCI values for links.								*/
#define	DLCI_SETTING_REQUIRED		-1
#define	DLCI_SETTING_NOT_REQUIRED	-2

/*	Define constants for debugging/trace information.	*/
#define LTRACE_ADMIN_ACTIVE			(op_prg_odb_ltrace_active ("frms_fr_admin"))
#define LTRACE_MGMT_ADMIN_ACTIVE	(op_prg_odb_ltrace_active ("frms_fr_mgmt_admin"))

/*	Procedure declarations.	*/
static void			frms_mgmt_mod_sv_init ();
static void			frms_mgmt_port_desc_table_expand (int ports_in_use);
static void			frms_mgmt_neighbor_strm_info_v2 (Objid link_id, int* strm_in_ptr, int* strm_out_ptr, int* dlci_out_ptr);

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
	Objid	                  		my_id                                           ;	/* State variables to store module related information and                     */
	                        		                                                	/* for use while tracing/debugging.                                      */
	int	                    		my_pro_id                                       ;
	char	                   		pid_string [128]                                ;
	Boolean	                		debug_mode                                      ;
	Boolean	                		admin_notification_sent                         ;
	int	                    		port_num                                        ;	/* Variables to store port switching information (its   */
	                        		                                                	/* contents will be used to determine the appropriate   */
	                        		                                                	/* port and DLC identifier for forwarding the frame).   */
	int	                    		port_map_desc_size                              ;
	FrmsT_Node_Type	        		my_node_type                                    ;	/* Type of this node - Switch or Cloud  */
	FrT_Switch_Port_Map*	   		port_map_lookup                                 ;
	int	                    		max_dlci_value_in_use                           ;	/* State variable to represent the maximum value of a   */
	                        		                                                	/* DLCI in use. The range in which these values can be  */
	                        		                                                	/* assigned FR connections is limited from numbers 16   */
	                        		                                                	/* through 991 [ANSI T1.618-1991].                 */
	Objid	                  		node_objid                                      ;
	Objid	                  		subnet_objid                                    ;
	} frms_mgmt_v2_state;

#define my_id                   		op_sv_ptr->my_id
#define my_pro_id               		op_sv_ptr->my_pro_id
#define pid_string              		op_sv_ptr->pid_string
#define debug_mode              		op_sv_ptr->debug_mode
#define admin_notification_sent 		op_sv_ptr->admin_notification_sent
#define port_num                		op_sv_ptr->port_num
#define port_map_desc_size      		op_sv_ptr->port_map_desc_size
#define my_node_type            		op_sv_ptr->my_node_type
#define port_map_lookup         		op_sv_ptr->port_map_lookup
#define max_dlci_value_in_use   		op_sv_ptr->max_dlci_value_in_use
#define node_objid              		op_sv_ptr->node_objid
#define subnet_objid            		op_sv_ptr->subnet_objid

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	frms_mgmt_v2_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((frms_mgmt_v2_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif


static void
frms_mgmt_mod_sv_init ()
	{
	/**	This procedure initializes the state variables used to	**/
	/**	keep track of the FRMS module object IDs and to 		**/
	/**	generate trace/debugging string information.			**/
	FIN (frms_mgmt_mod_sv_init ());

	/*	Obtain the object ID of this process' parent module.	*/
	my_id = op_id_self ();

	/*	Obtain the node and the subnet object identifier of the	*/
	/*	current node.											*/
	node_objid = op_topo_parent (my_id);
	subnet_objid = op_topo_parent (node_objid);

	/* 	Obtain process ID of this process. 						*/
	my_pro_id = op_pro_id (op_pro_self ());

	/* 	Set the process ID string, to be later used for trace	*/
	/*	and debugging information.								*/
	sprintf (pid_string, "frms_mgmt_v2 PID (%d)", my_pro_id);

	/*	Record the status of the mode of simulation execution 	*/
	/*	(i.e., whether it is in debug mode or not).				*/
	debug_mode = op_sim_debug ();

	/*	State variable to represent the maximum value of a		*/
	/*	DLCI in use. The range in which these values can be		*/
	/*	assigned FR connections is limited from numbers 16		*/
	/*	through 991 [ANSI T1.618-1991].							*/
	max_dlci_value_in_use = 0;

	/*	Initialize variable to indicate that the administrative	*/
	/*	procedures have not yet been initiated from this node.	*/
	admin_notification_sent = OPC_FALSE;

	/*	Allocate memory to store port switching information.	*/
	port_map_desc_size = FRMSC_MAX_PORTS;
	port_map_lookup = (FrT_Switch_Port_Map *) 
					op_prg_mem_alloc (sizeof (FrT_Switch_Port_Map));
	port_map_lookup->port_descriptor = (FrT_Switch_Port_Desc *) 
					op_prg_mem_alloc (port_map_desc_size * sizeof (FrT_Switch_Port_Desc));

	/*	Initialize the number of entries in the lookup table	*/
	/*	to be zero.												*/
	port_map_lookup->num_ports = 0;

	/* Initialize the node type to unset						*/
	my_node_type = FrmsC_Node_Type_Unset;
	
	FOUT;
	}

static void
frms_mgmt_node_type_establish (void)
	{
	List 	process_handle_list;
	
	/** Finds if this node is acting as an individual **/
	/** switch or as a Frelay cloud. If this is node  **/
	/** is an ATM cloud restrictions on the maximum   **/
	/** number of connections and DLCI usage are not  **/
	/** enforced.									  **/
	FIN (frms_mgmt_node_type_establish (void))
	
	/* Need to establish the node type					*/
	/* check to see if there are any modules that are  	*/
	/* registered with the protocol FR Cloud around 	*/
	/* this module										*/
	op_prg_list_init (&process_handle_list);	
	if (oms_pr_process_discover (OPC_OBJID_INVALID, &process_handle_list,
		"node objid", OMSC_PR_OBJID, node_objid,
		"protocol", OMSC_PR_STRING, "FR Cloud",
		OPC_NIL) == OPC_COMPCODE_SUCCESS)
		{
		/* This is a cloud */
		my_node_type = FrmsC_Node_Type_Cloud;
		}
	else
		{
		/* This is a switch */
		my_node_type = FrmsC_Node_Type_Switch;
		}
	
	/* Clean up the process handle list					*/
	while (op_prg_list_size (&process_handle_list))
		   op_prg_list_remove (&process_handle_list, OPC_LISTPOS_HEAD);

	FOUT;
	}
		  
static void
frms_mgmt_port_desc_table_expand (int num_ports_in_use)
	{
	FrT_Switch_Port_Desc*	temp_port_desc_ptr;

	/**	Allocates memory for new set of port descriptor	**/
	/**	entires. Copies the old entries to new one.		**/
	FIN (frms_mgmt_port_desc_table_expand (num_ports_in_use));
 
	/*	The new table size will be "FRMSC_MAX_PORTS"	*/
	/*	more than the current size.						*/
	port_map_desc_size += FRMSC_MAX_PORTS;

	/*	Allocate memory for port descriptor entries.	*/
	temp_port_desc_ptr = (FrT_Switch_Port_Desc *) 
					op_prg_mem_alloc (port_map_desc_size * sizeof (FrT_Switch_Port_Desc));
	if (temp_port_desc_ptr == OPC_NIL)
		{
		op_sim_end (pid_string, 
					"Unable to allocate memory for Frame Relay",
					"switch port map descriptor table.", 
					OPC_NIL);
		}
	else
		{
		/*	Copy the contents of the old timer entry list	*/
		/*	to new one.										*/
	    op_prg_mem_copy (port_map_lookup->port_descriptor, temp_port_desc_ptr, (num_ports_in_use * sizeof (FrT_Switch_Port_Desc)));

		/*	Free memory allocated to the old port map.	*/
		op_prg_mem_free (port_map_lookup->port_descriptor);

		/*	Assign the newly alloacted port map descriptor	*/
		/*	to the port map table.							*/
	    port_map_lookup->port_descriptor = temp_port_desc_ptr;
		}

	FOUT;
	}

static void
frms_mgmt_neighbor_strm_info_v2 (Objid link_objid, int* strm_in_ptr, int* strm_out_ptr, int* dlci_out_ptr)
	{
	int			strm_in;
	int			strm_out;
	int			dlci_out;
	int			next_dlci;
	Objid		strm_objid;
	Objid		rx_objid;
	Objid		tx_objid;

	/**	This function determines the stream indexes on which	**/
	/**	data will be received from (and transmitted to) the 	**/
	/**	frame relay network.									**/
	FIN (frms_mgmt_neighbor_strm_info_v2 (link_objid, strm_in_ptr, strm_out_ptr, dlci_out_ptr));

	/*	Obtain information regarding the link on which a packet	*/
	/*	 needs to be sent enroute its final destination. 		*/
	
	/*	If DLCI setting is required, set it.					*/
	if (*dlci_out_ptr == FRMSC_DLCI_AUTO_ASSIGN)
		{
		/*	Obtain the DLCI value to be currently used on the 	*/
		/*	link. This value is updated by nodes on either side	*/
		/*  of the link and is used to ensure that duplicate 	*/
		/*  DLCI values are not used on the link.				*/
		op_ima_obj_attr_get (link_objid, "DLC Identifier", &dlci_out);

		/*	Verify that this DLCI is not used by this FRAD to	*/
		/*	ensure local significance.							*/
		dlci_out = (max_dlci_value_in_use < dlci_out) ? dlci_out : max_dlci_value_in_use + 1;

		/*	Set the state variable to store the maximum value	*/
		/*	of the DLCI in use.									*/
		max_dlci_value_in_use = dlci_out;
		*dlci_out_ptr = dlci_out;

		/*	Set the DLCI value to be next used on the link.		*/
		/*  This will be used by nodes on either side of the	*/
		/* link to ensure that duplicate DLCIs are not issued	*/
		/* for this link.										*/
		next_dlci = dlci_out + 1;
		op_ima_obj_attr_set (link_objid, "DLC Identifier", next_dlci);
		}
	else
		{
		/*	A DLCI has been assigned for this connection. Check	*/
		/*	if the local significance can be guaranteed by this	*/
		/*	assigment or not.									*/
		*dlci_out_ptr = (max_dlci_value_in_use < *dlci_out_ptr) ? *dlci_out_ptr : max_dlci_value_in_use + 1;

		/*	Set the state variable to store the maximum value	*/
		/*	of the DLCI in use.									*/
		max_dlci_value_in_use = *dlci_out_ptr;

		/*	Set the DLCI value to be next used on the link.		*/		
		/*  This will be used by nodes on either side of the	*/
		/* link to ensure that duplicate DLCIs are not issued	*/
		/* for this link.										*/
		next_dlci = *dlci_out_ptr + 1;
		op_ima_obj_attr_set (link_objid, "DLC Identifier", next_dlci);
		}
	
	/*	Find the transmitter associated with the outgoing link	*/
	/*	of interest.											*/
	tx_objid = op_topo_assoc (link_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_PTTX, 0);
	
	/*	Since there are two transmitters attached with a 		*/
	/*	point-to-point duplex link, ensure that the transmitter	*/
	/*	objid obtained is for the transmitter in the current	*/
	/*	node (and not in the node at the other end of the link)	*/
	if (op_topo_parent (tx_objid) != node_objid)
		{
		/*	The previously selected tx_objid is of the 			*/
		/*	transmitter residing in the connecting node. Obtain	*/
		/*	the correct objid by incrementing the index.		*/
		tx_objid = op_topo_assoc (link_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_PTTX, 1);
		}

	/*	Obtain information about the stream on which to send	*/
	/*	the data if transmitting via the above obtained 		*/
	/*	tx_objid. This is calculated by first calculating the 	*/
	/*	stream objid followed by determining the "src stream"	*/
	/*	on which to transmit.									*/
	strm_objid = op_topo_assoc (tx_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_STRM, 0);
	op_ima_obj_attr_get (strm_objid, "src stream", &strm_out);
	
	/*	Find the receiver associated with the incoming link 	*/
	/*	from the next node. This is helpful for setting up the 	*/
	/*	PVCs to be bidirectional.								*/
	rx_objid = op_topo_assoc (link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX, 0);

	/*	Since there are two receivers attached with the 		*/
	/*	point-to-point duplex link, ensure that the receiver's 	*/
	/*	objid obtained is for the receiver in the current node	*/
	/*	(and not in the node at the other end of the link).		*/
	if (op_topo_parent (rx_objid) != node_objid)
		{
		/*	The previously selected rx_ objid is of a receiver	*/
		/*	residing in the connecting node. Obtain the correct */
		/*	objid by incrementing the index.					*/
		rx_objid = op_topo_assoc (link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX, 1);
		}

	/*	Obtain information about the stream on which to receive	*/
	/*	the data if receiving via the above obtained rx_objid	*/
	/*	in the reverse direction. This is calculated by first 	*/
	/*	calculating the stream objid followed by determining 	*/
	/*	the "dest stream" on which to receive.					*/
	strm_objid = op_topo_assoc (rx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM, 0);
	op_ima_obj_attr_get (strm_objid, "dest stream", &strm_in);

	/*	Return the stream indices.								*/
	*strm_in_ptr  = strm_in;
	*strm_out_ptr = strm_out;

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
	void frms_mgmt_v2 (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_frms_mgmt_v2_init (int * init_block_ptr);
	void _op_frms_mgmt_v2_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_frms_mgmt_v2_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_frms_mgmt_v2_alloc (VosT_Obtype, int);
	void _op_frms_mgmt_v2_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
frms_mgmt_v2 (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (frms_mgmt_v2 ());

		{
		/* Temporary Variables */
		/*	Temporary variable for generating error messages.		*/
		char				msg_string1 [128];
		char				msg_string2 [128];
		char				msg_string3 [128];
		char				msg_string4 [128];
		
		/*	Variable to denote arriving packets and route pointers	*/
		/*	for administrative packets.								*/
		Packet*				admin_pkptr = OPC_NIL;
		
		/*	Variable to help set up the connection descriptor table	*/
		/*	at each node based on the <input stream, input DLCI>	*/
		/*	mapping to a <output stream, output DLCI> pair.			*/
		int					prev_node_id;
		int					prev_strm_in;
		int					prev_strm_out;
		int					next_strm_in;
		int					next_strm_out;
		int					dlci_in;
		int					mapped_dlci_in;
		int					dlci_out;
		char*				out_delay_dist_str;
		char*				in_delay_dist_str;
		double				outgoing_cir_pkt_discard_ratio;
		double				outgoing_eir_pkt_discard_ratio;
		double				incoming_cir_pkt_discard_ratio;
		double				incoming_eir_pkt_discard_ratio;
		
		FrT_PVC_Characteristic_Desc*	src_pvc_characteristic_desc;
		FrT_PVC_Characteristic_Desc*	dest_pvc_characteristic_desc;
		
		Objid				link_objid;
		OmsT_Rte_Route *	graph_route_ptr;
		Boolean 			condition;
		/* End of Temporary Variables */


		FSM_ENTER_NO_VARS ("frms_mgmt_v2")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "init", "frms_mgmt_v2 [init enter execs]")
				FSM_PROFILE_SECTION_IN ("frms_mgmt_v2 [init enter execs]", state0_enter_exec)
				{
				/*	Initialize all the state variables for this module. 	*/
				frms_mgmt_mod_sv_init ();
				
				/*	Add the parent module of this process to the graph		*/
				/*	representing the network topology.						*/
				op_ima_obj_attr_get (op_topo_parent (op_id_self ()), "condition", &condition);
				
				if (condition == 1)
					frms_topo_network_topology_create (op_id_self ());
				
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (init) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "init", "frms_mgmt_v2 [init exit execs]")
				FSM_PROFILE_SECTION_IN ("frms_mgmt_v2 [init exit execs]", state0_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (init) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "init", "admin", "tr_3", "frms_mgmt_v2 [init -> admin : default / ]")
				/*---------------------------------------------------------*/



			/** state (admin) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "admin", state1_enter_exec, "frms_mgmt_v2 [admin enter execs]")
				FSM_PROFILE_SECTION_IN ("frms_mgmt_v2 [admin enter execs]", state1_enter_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"frms_mgmt_v2")


			/** state (admin) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "admin", "frms_mgmt_v2 [admin exit execs]")
				FSM_PROFILE_SECTION_IN ("frms_mgmt_v2 [admin exit execs]", state1_exit_exec)
				{
				/**	This state of the process model is executed		**/
				/**	when there is a stream intrpt for a admin frame	**/
				/**	arrival. The arriving administrative frame	 	**/
				/**	needs to be processed in order to setup the 	**/
				/**	switching table at this node. 					**/
				
				/*	Print diagnostic/trace information.				*/
				if (LTRACE_ADMIN_ACTIVE)
					{
					op_prg_odb_print_major (pid_string, 
						"Received an ADMINISTRATIVE packet from the FR_trans module.", 
						"Processing it to build up the switching table at this node.", OPC_NIL);
					}
				
				/*	Get the administrative packet from the stream.	*/
				admin_pkptr = op_pk_get (op_intrpt_strm ());
				
				/*	Obtain the DLCI value on which the packet was	*/
				/*	forwarded from the previous node to this node.	*/
				op_pk_nfd_get (admin_pkptr, "DLCI", &dlci_in);
				
				/*	Initialize the mapped DLCI value to be the same	*/
				/*	as the input DLCI.  This may change to ensure	*/
				/*	local significance of DLCIs.					*/
				mapped_dlci_in = dlci_in;
				
				/*	Obtain the node identifier of the node which	*/
				/*	forwarded this frame to the current node.		*/
				op_pk_nfd_get (admin_pkptr, "prev node objid", &prev_node_id);
				
				/*	Obtain a pointer to the route in the packet.	*/
				op_pk_nfd_get(admin_pkptr, "route_info", &graph_route_ptr);
				
				
				/*	Obtain the objid of the link from where the 	*/
				/*	packet is from.									*/
				link_objid = frms_topo_prev_link_id_get (graph_route_ptr);
				
				/*	Obtain the stream index numbers back to this 	*/
				/*	previous node. This is used for setting up the	*/
				/*	connection port descriptors for reverse data	*/
				/*	data transfer (i.e., bidirectional PVCs).		*/
				frms_mgmt_neighbor_strm_info_v2 (link_objid, &prev_strm_in, &prev_strm_out, &mapped_dlci_in);
				
				/*	Set this node identifier in the administrative	*/
				/*	to be forwarded on to the next node.			*/
				/*	Just modified so that the objid of the prev_node*/
				/*	is equal to the objid of the proc				*/
				op_pk_nfd_set (admin_pkptr, "prev node objid", op_id_self ());
				
				/*	Advance the index of the current edge of 1 hop	*/
				/*	so that when the packet will be received by the	*/
				/*	next node, the index will point on the link that*/
				/*	was just passed.								*/
				graph_route_ptr->next_edge_index ++;
				frms_topo_pk_graph_route_set(admin_pkptr, graph_route_ptr);
				
				/*	Since the forward PVC segment mapping is being 	*/
				/*	performed, DLCI assignment is required.			*/
				dlci_out = FRMSC_DLCI_AUTO_ASSIGN;
				
				/*	Obtain the stream index numbers back to this 	*/
				/*	previous node. This is used for setting up the	*/
				/*	connection port descriptors for reverse data	*/
				/*	data transfer (i.e., bidirectional PVCs). Also,	*/
				/*	determine the DLCI numbers that should be used	*/
				/*	on this link.									*/
				link_objid = frms_topo_next_link_id_get (graph_route_ptr);
				frms_mgmt_neighbor_strm_info_v2 (link_objid, &next_strm_in, &next_strm_out, &dlci_out);	
				
				/*	Check for proper availablity of an usable DLCI	*/
				/*	number for forwarding this PVC connection 		*/
				/*	setup request.									*/
				
				/* The restriction is applied only if the node is	*/
				/* acting as an individual switch and not when it 	*/
				/* is a cloud. Establish the node context before	*/
				/* printing out the error message					*/
				/* The call to establish the node type needs to be 	*/
				/* called on every packet arrival as the this is	*/
				/* the only "unforced" state after initialization 	*/
				/* Check if the node type is still unset.			*/
				if (my_node_type == FrmsC_Node_Type_Unset)	
					{
					frms_mgmt_node_type_establish ();
					}
				
				/* The max DLCI check (991) is being disabled because	*/
				/* this device may be a frame relay cloud that is 		*/
				/* actually representing many devices. Device creator	*/
				/* may create a cloud device with a switch module that	*/
				/* contains this process.								*/
				
				/*	Insert the stream index value to be used for 	*/
				/*	the outgoing traffic in the administrative 		*/
				/*	packet to be forwarded to the next node. 		*/
				op_pk_nfd_set (admin_pkptr, "Stream Identifier", next_strm_out);
				
				/*	Insert the DLCI value to be used for the 		*/
				/*	outgoing traffic in the administrative packet	*/
				/*	to be forwarded to the next node. 				*/
				op_pk_nfd_set (admin_pkptr, "DLCI", dlci_out);
				
				/*	Set the input port entries in the switching 	*/
				/*	table to update its content. 					*/
				port_map_lookup->port_descriptor [port_num].strm_input = prev_strm_in;
				port_map_lookup->port_descriptor [port_num].dlci_input = dlci_in;
				port_map_lookup->port_descriptor [port_num].mapped_dlci_input = mapped_dlci_in;
				
				/*	Set the output port entries in the switching 	*/
				/*	table to update its content. 					*/
				port_map_lookup->port_descriptor [port_num].strm_output = next_strm_out;
				port_map_lookup->port_descriptor [port_num].dlci_output = dlci_out;
				port_map_lookup->port_descriptor [port_num].mapped_dlci_output = dlci_out;
				
				/*	Obtain the PVC characteristic from the administrative	*/
				/*	packet. The delay and packet discard ratio settings		*/
				/*	will be used to populate the switching table.			*/
				op_pk_nfd_access (admin_pkptr, "Source PVC Characteristics",      &src_pvc_characteristic_desc);
				op_pk_nfd_access (admin_pkptr, "Destination PVC Characteristics", &dest_pvc_characteristic_desc);
				
				/*	Set the input port entries in the switching 	*/
				/*	table to update its content. 					*/
				op_pk_nfd_access (admin_pkptr, "outgoing_delay", 	&out_delay_dist_str);
				op_pk_nfd_get (admin_pkptr, "outgoing_cir", 	&outgoing_cir_pkt_discard_ratio);
				op_pk_nfd_get (admin_pkptr, "outgoing_eir", 	&outgoing_eir_pkt_discard_ratio);
				
				if (my_node_type == FrmsC_Node_Type_Cloud)
					{
					FrT_Cloud_Parameters*  tmp_cloud_params_ptr;
					
					/* If this node is a cloud allocate memory for cloud   */
					/* specific parameters and read them in. The last_tx   */
					/* transmission times will be used to ensure that      */
					/* packets within one pvc do not get out of sequence.  */
					
					if (port_map_lookup->port_descriptor [port_num].cloud_params_ptr == OPC_NIL)
						{
						tmp_cloud_params_ptr = 
							(FrT_Cloud_Parameters *) op_prg_mem_alloc (sizeof (FrT_Cloud_Parameters)); 
						
						/* Set the values. */
						tmp_cloud_params_ptr->cir_pkt_discard_ratio = outgoing_cir_pkt_discard_ratio;
						tmp_cloud_params_ptr->eir_pkt_discard_ratio = outgoing_eir_pkt_discard_ratio;
						tmp_cloud_params_ptr->last_tx_end_time = 0.0;
						tmp_cloud_params_ptr->last_tx_time = 0.0;
					
						if (strcmp (out_delay_dist_str, "Cloud Based") == 0)
							{
							tmp_cloud_params_ptr->delay_disthandle = OPC_NIL;
							}
						else
							{
							tmp_cloud_params_ptr->delay_disthandle = oms_dist_load_from_string (out_delay_dist_str);
							}
						
						port_map_lookup->port_descriptor [port_num].cloud_params_ptr = tmp_cloud_params_ptr;
						}
					}
				
				if (LTRACE_MGMT_ADMIN_ACTIVE)
					{
					/*	Create message strings.						*/
					sprintf (msg_string1, "An admin frame (pk ID: " SIMC_PK_ID_FMT ") arrived on:", op_pk_id (admin_pkptr)); 
					sprintf (msg_string2, "\tStream index: %d   and   DLCI: %d (mapped to %d)", prev_strm_in, dlci_in, mapped_dlci_in);
					strcpy (msg_string3, "Switching this frame to:");
					sprintf (msg_string4, "\tStream index: %d   and   DLCI: %d", next_strm_out, dlci_out);
												
					/*	Print diagnostic/trace information.			*/
					op_prg_odb_print_minor (msg_string1, msg_string2, msg_string3, msg_string4, OPC_NIL);
					}
				
				/*	Increment the number of port switching entries 	*/
				/*	in the port_map_lookup data structure.			*/
				port_num++;                                 	
				port_map_lookup->num_ports++;
				
				/**	Inorder to setup the PVC's operation to be of a	**/
				/**	bidirectional (full duplex nature), update the	**/
				/**	port map look up table with a mirror image		**/
				/**	information of the previous entry.				**/
				
				/*	Set the input port entries in the switching 	*/
				/*	table to update its content. 					*/
				port_map_lookup->port_descriptor [port_num].strm_input = next_strm_in;
				port_map_lookup->port_descriptor [port_num].dlci_input = dlci_out;
				port_map_lookup->port_descriptor [port_num].mapped_dlci_input = dlci_out;
				
				/*	Set the output port entries in the switching 	*/
				/*	table to update its content. 					*/
				port_map_lookup->port_descriptor [port_num].strm_output = prev_strm_out;
				port_map_lookup->port_descriptor [port_num].dlci_output = mapped_dlci_in;
				port_map_lookup->port_descriptor [port_num].mapped_dlci_output = dlci_in;
				
				/*	Set the input port entries in the switching 	*/
				/*	table to update its content. 					*/
				op_pk_nfd_access (admin_pkptr, "incoming_delay", 	&in_delay_dist_str);
				op_pk_nfd_get (admin_pkptr, "incoming_cir", 	&incoming_cir_pkt_discard_ratio);
				op_pk_nfd_get (admin_pkptr,	"incoming_eir", 	&incoming_eir_pkt_discard_ratio);
				
				if (my_node_type == FrmsC_Node_Type_Cloud)
					{
					FrT_Cloud_Parameters*  tmp_cloud_params_ptr;
					
					/* If this node is a cloud allocate memory for cloud   */
					/* specific parameters and read them in. The last_tx   */
					/* transmission times will be used to ensure that      */
					/* packets within one pvc do not get out of sequence.  */
					
					if (port_map_lookup->port_descriptor [port_num].cloud_params_ptr == OPC_NIL)
						{
						tmp_cloud_params_ptr = 
							(FrT_Cloud_Parameters *) op_prg_mem_alloc (sizeof (FrT_Cloud_Parameters)); 
					
						/* Set the values. */
						tmp_cloud_params_ptr->cir_pkt_discard_ratio = incoming_cir_pkt_discard_ratio;
						tmp_cloud_params_ptr->eir_pkt_discard_ratio = incoming_eir_pkt_discard_ratio;
						tmp_cloud_params_ptr->last_tx_end_time = 0.0;
						tmp_cloud_params_ptr->last_tx_time = 0.0;
						
						if (strcmp (in_delay_dist_str, "Cloud Based") == 0)
							{
							tmp_cloud_params_ptr->delay_disthandle = OPC_NIL;
							}
						else
							{
							tmp_cloud_params_ptr->delay_disthandle = oms_dist_load_from_string (in_delay_dist_str);
							}
						
						port_map_lookup->port_descriptor [port_num].cloud_params_ptr = tmp_cloud_params_ptr;
						}
					}
				
				
				if (LTRACE_MGMT_ADMIN_ACTIVE)
					{
					/*	Create message strings.						*/
					strcpy (msg_string1, "The routing table is also being updated for an arrival on:"); 
					sprintf (msg_string2, "\tStream index: %d   and   DLCI: %d", next_strm_in, dlci_out);
					strcpy (msg_string3, "to be switched to:");
					sprintf (msg_string4, "\tStream index: %d   and   DLCI: %d (mapped to %d)", prev_strm_out, mapped_dlci_in, dlci_in);
												
					/*	Print diagnostic/trace information.			*/
					op_prg_odb_print_minor (msg_string1, msg_string2, msg_string3, msg_string4, OPC_NIL);
					}
				
				/*	Increment the number of port switching entries 	*/
				/*	in the port_map_lookup data structure.			*/
				port_num++;
				port_map_lookup->num_ports++;
				
				/*	The next entry will be a new element for the port	*/
				/*	map descriptor data structure. The total number of	*/
				/*	ports supported by this node is governed by a macro	*/
				/*	in the header block (HB). Check if there is enough	*/
				/*	space to store the next entry.						*/
				if (port_num >= port_map_desc_size)
					{
					/* Expand the port descriptor table.	*/
					frms_mgmt_port_desc_table_expand (port_map_lookup->num_ports);
					}
				
				/*	Print diagnostic/trace information.				*/
				if (LTRACE_ADMIN_ACTIVE)
					{
					op_prg_odb_print_minor ("Forwarding the frame to the FR_switch module", OPC_NIL); 
					}
				
				/*	Send the packet to the next node via the switch	*/
				/*	module.											*/
				op_pk_send (admin_pkptr, 0);
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (admin) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "admin", "admin", "tr_4", "frms_mgmt_v2 [admin -> admin : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"frms_mgmt_v2")
		}
	}




void
_op_frms_mgmt_v2_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_frms_mgmt_v2_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_frms_mgmt_v2_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_frms_mgmt_v2_svar function. */
#undef my_id
#undef my_pro_id
#undef pid_string
#undef debug_mode
#undef admin_notification_sent
#undef port_num
#undef port_map_desc_size
#undef my_node_type
#undef port_map_lookup
#undef max_dlci_value_in_use
#undef node_objid
#undef subnet_objid

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_frms_mgmt_v2_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_frms_mgmt_v2_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (frms_mgmt_v2)",
		sizeof (frms_mgmt_v2_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_frms_mgmt_v2_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	frms_mgmt_v2_state * ptr;
	FIN_MT (_op_frms_mgmt_v2_alloc (obtype))

	ptr = (frms_mgmt_v2_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "frms_mgmt_v2 [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_frms_mgmt_v2_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	frms_mgmt_v2_state		*prs_ptr;

	FIN_MT (_op_frms_mgmt_v2_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (frms_mgmt_v2_state *)gen_ptr;

	if (strcmp ("my_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_id);
		FOUT
		}
	if (strcmp ("my_pro_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_pro_id);
		FOUT
		}
	if (strcmp ("pid_string" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->pid_string);
		FOUT
		}
	if (strcmp ("debug_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->debug_mode);
		FOUT
		}
	if (strcmp ("admin_notification_sent" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->admin_notification_sent);
		FOUT
		}
	if (strcmp ("port_num" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->port_num);
		FOUT
		}
	if (strcmp ("port_map_desc_size" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->port_map_desc_size);
		FOUT
		}
	if (strcmp ("my_node_type" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_node_type);
		FOUT
		}
	if (strcmp ("port_map_lookup" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->port_map_lookup);
		FOUT
		}
	if (strcmp ("max_dlci_value_in_use" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->max_dlci_value_in_use);
		FOUT
		}
	if (strcmp ("node_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->node_objid);
		FOUT
		}
	if (strcmp ("subnet_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->subnet_objid);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

