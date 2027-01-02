/* PROVENANCE: the reference's own process model docsis/docsis_standalone_cm.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m docsis_standalone_cm -mod_dirs C:\Users\Docker\nlgen_pr
 * (21260 bytes, 655 lines as generated; sha256 b4e852d45333dd92b3b70a378e9b292f6de8a1902297c8f97d1611939b3fc261).
 * The installation ships this model as a .pr.m only. Manifest row: model `docsis_standalone_cm` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: docsis_standalone_cm.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char docsis_standalone_cm_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2B1A74 6B2B1A74 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/* Include Files */
#include <nato.h>
#include <oms_pr.h>
#include <docsis_gw.h>
#include <ip_addr_v4.h>
#include <ip_rte_v4.h>
#include <ip_dgram_sup.h>

/* Since cable modems do not contain large number of	*/
/* ports, we will just define macros for managing input	*/
/* and output of packets from this device.				*/
#define	DOCSIS_PORT_IN		0
#define	DOCSIS_PORT_OUT		0
#define	ETHERNET_PORT_IN	1
#define	ETHERNET_PORT_OUT	1

/** Function prototypes */
static void			docsis_standalone_cm_initialize ();
static void			docsis_ethernet_mac_address_mapping_create (void);
static void			docsis_cmts_address_determine ();
extern void			docsis_ethernet_mac_add_map_built (int my_address);
extern void			docsis_ethernet_mac_address_mapping_finalize ();
static void			docsis_standalone_cm_pkt_arrival_handle (Packet* pkptr, int intrpt_strm);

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
	Objid	                  		my_node_objid                                   ;
	Ici*	                   		mac_req_iciptr                                  ;
	NatoT_Table_Handle	     		global_ip_table_handle                          ;
	int	                    		cmts_docsis_address                             ;
	} docsis_standalone_cm_state;

#define my_node_objid           		op_sv_ptr->my_node_objid
#define mac_req_iciptr          		op_sv_ptr->mac_req_iciptr
#define global_ip_table_handle  		op_sv_ptr->global_ip_table_handle
#define cmts_docsis_address     		op_sv_ptr->cmts_docsis_address

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	docsis_standalone_cm_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((docsis_standalone_cm_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
docsis_standalone_cm_initialize ()
	{
	Objid				my_objid;
	Prohandle			own_prohandle;
	char				proc_model_name [512];
	OmsT_Pr_Handle		own_process_record_handle;
	
	/** Initialize this process.	*/
	FIN (docsis_standalone_cm_initialize ());
	
	/* Determine surrounding module and node object ID.	*/
	my_objid = op_id_self ();
	my_node_objid = op_topo_parent (my_objid);

	/* Obtain the prohandle for this process.					*/
	own_prohandle = op_pro_self ();

	/*	Obtain the name of the process. It is the process model	*/
	/*	attribute on the surrounding module.					*/
	op_ima_obj_attr_get (my_objid, "process model", proc_model_name);

	/**	Register the process in the model-wide registry.				**/
	own_process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register 
		(my_node_objid, my_objid, own_prohandle, proc_model_name);

	/*	Register the protocol attribute in the registry. No other	*/
	/*	process should use the string "ipx" as the value for its	*/
	/*	"protocol" attribute!										*/
	oms_pr_attr_set (own_process_record_handle, 
		"location", 	OMSC_PR_STRING, 	"mac_if", 
		"protocol",		OMSC_PR_STRING,		"docsis_if",
		OPC_NIL);

	/* Create an ICI for sending packets over to the	*/
	/* DOCSIS layer. This ICI will carry destination	*/
	/* address information.								*/
	mac_req_iciptr = op_ici_create ("ip_mac_req");
	op_ici_attr_set (mac_req_iciptr, "protocol_type", 0x800);
	
	FOUT;
	}

static void
docsis_ethernet_mac_address_mapping_create (void)
	{
	List*			proc_record_handle_lptr = OPC_NIL;
	OmsT_Pr_Handle	proc_record_handle;
	int*			docsis_addr_ptr;
	
	/** Initiate the regsitration of all ethernet end 	**/
	/** station connected to this cable modem			**/
	FIN (docsis_ethernet_mac_address_mapping_create (void))
		
	/* Find the address of this cable modem 		  	*/
	proc_record_handle_lptr = op_prg_list_create ();
	
	if (oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_lptr,
	  	 "node objid", OMSC_PR_OBJID,  op_topo_parent (op_id_self ()),
		 "protocol",   OMSC_PR_STRING, "mac",
		 "mac_type",   OMSC_PR_STRING, "docsis",
		 OPC_NIL) == OPC_COMPCODE_SUCCESS)
		{
		/* Get the address of the first Cable Modem interface 	*/
		/* There should be only one cable modem interface on  	*/
		/* this node. Ignore the rest if there are many			*/
		proc_record_handle = (OmsT_Pr_Handle) op_prg_list_access 
								(proc_record_handle_lptr, OPC_LISTPOS_HEAD);
		
		oms_pr_attr_get (proc_record_handle,
		  	"mac_address", OMSC_PR_POINTER, &docsis_addr_ptr,
			OPC_NIL);
		}
	else
		{
		/* There is no cable modem interface on this node		*/
		/* No need to build a mapping							*/
		FOUT;
		}
	
	/* Build the mapping of the ethernet interfaces reachable 	*/
	/* via this cable modem interface						   	*/	
	docsis_ethernet_mac_addr_map_build (*docsis_addr_ptr);
	
	/* Free the temporary list created for process discovery.	*/
	while (op_prg_list_size (proc_record_handle_lptr) > 0)
		op_prg_list_remove (proc_record_handle_lptr, OPC_LISTPOS_HEAD);
	op_prg_mem_free (proc_record_handle_lptr);

	FOUT;
	}


static void
docsis_cmts_address_determine ()
	{
	int					i_th_node, num_neighbor_nodes;
	Objid				i_th_neighbor_objid;
	List*				proc_record_handle_lptr;
	OmsT_Pr_Handle		proc_record_handle;
	int*				docsis_cmts_addr_ptr;
	
	FIN (docsis_cmts_address_determine ());

	/* Get the number of neigboring nodes					*/
	num_neighbor_nodes = op_topo_assoc_count (my_node_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_NODE);

	/* Create a temporary list for process discovery.	*/
	proc_record_handle_lptr = op_prg_list_create ();

	/* Go through each of them and add check if it has	*/
	/* registered itself as the CMTS node.				*/
	for (i_th_node = 0; i_th_node < num_neighbor_nodes; i_th_node++)
		{
		i_th_neighbor_objid = op_topo_assoc (my_node_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_NODE, i_th_node);

		/* Check if it has registered itself as the CMTS.	*/
		if (oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_lptr,
			"node objid", 		OMSC_PR_OBJID,  	i_th_neighbor_objid,
			"protocol",			OMSC_PR_STRING,		"mac",
			"mac_type",			OMSC_PR_STRING,		"docsis",
			"docsis_type",		OMSC_PR_STRING,		"cmts",
			OPC_NIL) == OPC_COMPCODE_SUCCESS)
			{
			/* Get the address of the first Cable Modem Termination	*/
			/* System. Further code changes are required if there	*/
			/* is a need to support multple CMTSs per bus.			*/
			proc_record_handle = (OmsT_Pr_Handle) op_prg_list_access 
								(proc_record_handle_lptr, OPC_LISTPOS_HEAD);
		
			oms_pr_attr_get (proc_record_handle,
				"mc_address", 	OMSC_PR_POINTER, 	&docsis_cmts_addr_ptr,
				OPC_NIL);
			
			/* Store the CMTS address information.	*/
			cmts_docsis_address = *docsis_cmts_addr_ptr;
			
			break;
			}
		}
	
	/* Free the temporary list created for process discovery.	*/
	while (op_prg_list_size (proc_record_handle_lptr) > 0)
		op_prg_list_remove (proc_record_handle_lptr, OPC_LISTPOS_HEAD);
	op_prg_mem_free (proc_record_handle_lptr);

	FOUT;
	}

		
static void
docsis_standalone_cm_pkt_arrival_handle (Packet* ip_dgram_pkptr, int intrpt_strm)
	{
	IpT_Dgram_Fields*		ip_dgram_fd_ptr;
	int						fast_addr = -1;
	int						phys_addr = -1;
	char					ip_addr_str [256];
	char					error [512];
	
	/** Handles packet arrival from both ethernet and DOCSIS sides.	**/
	FIN (docsis_standalone_cm_pkt_arrival_handle (pkptr, intrpt_strm));

	/* Check which side did the packet come from.	*/
	if (intrpt_strm == DOCSIS_PORT_IN)
		{
		/* Determine the destination address of the incoming packet.	*/
		op_pk_nfd_access (ip_dgram_pkptr, "fields", &ip_dgram_fd_ptr);

		/* Determine if this a broadcast or multicast address. */
		if (inet_address_is_multicast (ip_dgram_fd_ptr->dest_addr) == OPC_FALSE && 
			inet_address_equal (ip_dgram_fd_ptr->dest_addr, InetI_Broadcast_v4_Addr) == OPC_FALSE &&
			inet_address_is_broadcast (ip_dgram_fd_ptr->dest_addr, inet_default_smask_create (ip_dgram_fd_ptr->dest_addr)) == OPC_FALSE)
			{
			/* 	A global table is used to determine the */
			/*	physical address, as no broadcast 		*/
			/* 	addresses are involved.                 */
			fast_addr = inet_rtab_addr_convert (ip_dgram_fd_ptr->dest_addr);
			phys_addr = (int) nato_table_lower_layer_address_lookup (global_ip_table_handle, fast_addr, NATOC_LOWER_LAYER_ADDR_TYPE_0);
	
			/* 	Check the return status of the address translation	*/
			/* 	to make sure that it was successful.				*/	
			if (phys_addr == NATOC_INDEX_INVALID)
				{
				inet_address_print (ip_addr_str, ip_dgram_fd_ptr->dest_addr);
				sprintf (error, "IP address: (%s) is invalid. This IP address", ip_addr_str);
				op_sim_end ("Error in docsis_standalone_cm: ", error, "does not belong to any node in the network.", OPC_NIL);
				}
			}
		
		/*  Place the destination physical layer address and	*/
		/*  protocol type (IP) into the ICI.					*/
		op_ici_attr_set (mac_req_iciptr, "dest_addr", phys_addr);

		/* Send the packet coupled with the ICI.	*/
		op_ici_install (mac_req_iciptr);

		/* Packet arrived from the DOCSIS cable.	*/
		op_pk_send_forced (ip_dgram_pkptr, ETHERNET_PORT_OUT);
		}
	else
		{
		/*  Place the destination physical layer address and	*/
		/*  protocol type (IP) into the ICI.					*/
		op_ici_attr_set (mac_req_iciptr, "dest_addr", cmts_docsis_address);

		/* Send the packet coupled with the ICI.	*/
		op_ici_install (mac_req_iciptr);

		/* Packet arrived from the ethernet side.	*/
		op_pk_send_forced (ip_dgram_pkptr, DOCSIS_PORT_OUT);
		}

	/* Deinstall the ICI	*/
	op_ici_install (OPC_NIL);
	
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
	void docsis_standalone_cm (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_docsis_standalone_cm_init (int * init_block_ptr);
	void _op_docsis_standalone_cm_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_docsis_standalone_cm_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_docsis_standalone_cm_alloc (VosT_Obtype, int);
	void _op_docsis_standalone_cm_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
docsis_standalone_cm (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (docsis_standalone_cm ());

		{
		/* Temporary Variables */
		int				intrpt_strm = OPC_INT_UNDEF;
		Packet*			pkptr;
		/* End of Temporary Variables */


		FSM_ENTER_NO_VARS ("docsis_standalone_cm")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init_3) enter executives **/
			FSM_STATE_ENTER_UNFORCED (0, "init_3", state0_enter_exec, "docsis_standalone_cm [init_3 enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"docsis_standalone_cm")


			/** state (init_3) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "init_3", "docsis_standalone_cm [init_3 exit execs]")
				FSM_PROFILE_SECTION_IN ("docsis_standalone_cm [init_3 exit execs]", state0_exit_exec)
				{
				/* Schedule a self-interrupt to go to addr mapping.	*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (init_3) transition processing **/
			FSM_TRANSIT_FORCE (4, state4_enter_exec, ;, "default", "", "init_3", "addr_map", "tr_8", "docsis_standalone_cm [init_3 -> addr_map : default / ]")
				/*---------------------------------------------------------*/



			/** state (pkt_process) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "pkt_process", state1_enter_exec, "docsis_standalone_cm [pkt_process enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"docsis_standalone_cm")


			/** state (pkt_process) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "pkt_process", "docsis_standalone_cm [pkt_process exit execs]")
				FSM_PROFILE_SECTION_IN ("docsis_standalone_cm [pkt_process exit execs]", state1_exit_exec)
				{
				if (op_intrpt_type () == OPC_INTRPT_STRM)
					{
					/* Determine the stream which caused this interrupt.	*/
					intrpt_strm = op_intrpt_strm ();
				
					/* Obtain the incoming packet.	*/
					pkptr = op_pk_get (intrpt_strm);
					
					/* Process the incoming packet.	*/
					docsis_standalone_cm_pkt_arrival_handle (pkptr, intrpt_strm);
					}
				else
					{
					if (op_prg_odb_ltrace_active ("docsis_eth_mapping") == OPC_TRUE)
						docsis_ethernet_to_docsis_addr_map_print ();
					}
					
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (pkt_process) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "pkt_process", "pkt_process", "", "docsis_standalone_cm [pkt_process -> pkt_process : default / ]")
				/*---------------------------------------------------------*/



			/** state (init_1) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (2, "init_1", "docsis_standalone_cm [init_1 enter execs]")
				FSM_PROFILE_SECTION_IN ("docsis_standalone_cm [init_1 enter execs]", state2_enter_exec)
				{
				/* Initialize this process.	*/
				docsis_standalone_cm_initialize ();
				
				/* Schedule a self-interrupt for further initialization.	*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (5,"docsis_standalone_cm")


			/** state (init_1) exit executives **/
			FSM_STATE_EXIT_UNFORCED (2, "init_1", "docsis_standalone_cm [init_1 exit execs]")
				FSM_PROFILE_SECTION_IN ("docsis_standalone_cm [init_1 exit execs]", state2_exit_exec)
				{
				/* Obtain a handle of the global IP table.	*/
				global_ip_table_handle = nato_table_handle_get ("ip_table");
				
				/* Schedule a self-interrupt for further initialization.	*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state2_exit_exec)


			/** state (init_1) transition processing **/
			FSM_TRANSIT_FORCE (3, state3_enter_exec, ;, "default", "", "init_1", "init_2", "tr_6", "docsis_standalone_cm [init_1 -> init_2 : default / ]")
				/*---------------------------------------------------------*/



			/** state (init_2) enter executives **/
			FSM_STATE_ENTER_UNFORCED (3, "init_2", state3_enter_exec, "docsis_standalone_cm [init_2 enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (7,"docsis_standalone_cm")


			/** state (init_2) exit executives **/
			FSM_STATE_EXIT_UNFORCED (3, "init_2", "docsis_standalone_cm [init_2 exit execs]")
				FSM_PROFILE_SECTION_IN ("docsis_standalone_cm [init_2 exit execs]", state3_exit_exec)
				{
				/* Schedule a self-interrupt for further initialization.	*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state3_exit_exec)


			/** state (init_2) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "init_2", "init_3", "tr_4", "docsis_standalone_cm [init_2 -> init_3 : default / ]")
				/*---------------------------------------------------------*/



			/** state (addr_map) enter executives **/
			FSM_STATE_ENTER_UNFORCED (4, "addr_map", state4_enter_exec, "docsis_standalone_cm [addr_map enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (9,"docsis_standalone_cm")


			/** state (addr_map) exit executives **/
			FSM_STATE_EXIT_UNFORCED (4, "addr_map", "docsis_standalone_cm [addr_map exit execs]")
				FSM_PROFILE_SECTION_IN ("docsis_standalone_cm [addr_map exit execs]", state4_exit_exec)
				{
				/* Create a mapping of the connected ethernet addresses	*/
				/* to DOCSIS addresses.									*/
				docsis_ethernet_mac_address_mapping_create ();
				
				/* Obtain the address of the CMTS node -- i.e., CMTS's DOCSIS	*/
				/* mac address.  Note that one of the nodes connected to the	*/
				/* common "bus" is the CMTS node.								*/
				docsis_cmts_address_determine ();
				
				/* Schedule a self-interrupt to go to packet processing state.	*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state4_exit_exec)


			/** state (addr_map) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "addr_map", "pkt_process", "tr_9", "docsis_standalone_cm [addr_map -> pkt_process : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (2,"docsis_standalone_cm")
		}
	}




void
_op_docsis_standalone_cm_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_docsis_standalone_cm_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		docsis_ethernet_to_docsis_addr_map_print ();
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_docsis_standalone_cm_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_docsis_standalone_cm_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_docsis_standalone_cm_svar function. */
#undef my_node_objid
#undef mac_req_iciptr
#undef global_ip_table_handle
#undef cmts_docsis_address

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_docsis_standalone_cm_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_docsis_standalone_cm_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (docsis_standalone_cm)",
		sizeof (docsis_standalone_cm_state));
	*init_block_ptr = 4;

	FRET (obtype)
	}

VosT_Address
_op_docsis_standalone_cm_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	docsis_standalone_cm_state * ptr;
	FIN_MT (_op_docsis_standalone_cm_alloc (obtype))

	ptr = (docsis_standalone_cm_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "docsis_standalone_cm [init_1 enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_docsis_standalone_cm_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	docsis_standalone_cm_state		*prs_ptr;

	FIN_MT (_op_docsis_standalone_cm_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (docsis_standalone_cm_state *)gen_ptr;

	if (strcmp ("my_node_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_node_objid);
		FOUT
		}
	if (strcmp ("mac_req_iciptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->mac_req_iciptr);
		FOUT
		}
	if (strcmp ("global_ip_table_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->global_ip_table_handle);
		FOUT
		}
	if (strcmp ("cmts_docsis_address" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cmts_docsis_address);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

