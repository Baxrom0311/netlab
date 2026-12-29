/* PROVENANCE: the reference's own process model mobile_ip/mobile_ip_reg_mgr.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m mobile_ip_reg_mgr -mod_dirs C:\Users\Docker\nlgen_pr
 * (21853 bytes, 620 lines as generated; sha256 561ec53d09b656e808fe945fcca33a28ec80a93a368db15c1e5dcfe50c28551a).
 * The installation ships this model as a .pr.m only. Manifest row: model `mobile_ip_reg_mgr` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: mobile_ip_reg_mgr.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char mobile_ip_reg_mgr_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA3F 6B2AFA3F 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include "udp_api.h"
#include "oms_pr.h"
#include "oms_tan.h"
#include "mobile_ip_support.h"

#define	PK_ARRIVAL		intrpt_type == OPC_INTRPT_STRM
#define	REMOTE_INTRPT	intrpt_type == OPC_INTRPT_PROCESS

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
	Objid	                  		own_objid                                       ;	/* my module objid  */
	Objid	                  		own_node_objid                                  ;	/* my node object id  */
	int	                    		input_strm                                      ;	/* input strm from udp  */
	int	                    		output_strm                                     ;	/* output strm to UDP  */
	Ici*	                   		command_ici_ptr                                 ;	/* ICI between me and UDP  */
	Prohandle	              		mip_mgr_phndl                                   ;	/* process handle for mobile IP manager  */
	Stathandle	             		reg_rcvd_pkts_sh                                ;
	Stathandle	             		reg_rcvd_bits_sh                                ;
	Stathandle	             		reg_sent_pkts_sh                                ;
	Stathandle	             		reg_sent_bits_sh                                ;
	} mobile_ip_reg_mgr_state;

#define own_objid               		op_sv_ptr->own_objid
#define own_node_objid          		op_sv_ptr->own_node_objid
#define input_strm              		op_sv_ptr->input_strm
#define output_strm             		op_sv_ptr->output_strm
#define command_ici_ptr         		op_sv_ptr->command_ici_ptr
#define mip_mgr_phndl           		op_sv_ptr->mip_mgr_phndl
#define reg_rcvd_pkts_sh        		op_sv_ptr->reg_rcvd_pkts_sh
#define reg_rcvd_bits_sh        		op_sv_ptr->reg_rcvd_bits_sh
#define reg_sent_pkts_sh        		op_sv_ptr->reg_sent_pkts_sh
#define reg_sent_bits_sh        		op_sv_ptr->reg_sent_bits_sh

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	mobile_ip_reg_mgr_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((mobile_ip_reg_mgr_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* No Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ };
#endif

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
	void mobile_ip_reg_mgr (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_mobile_ip_reg_mgr_init (int * init_block_ptr);
	void _op_mobile_ip_reg_mgr_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_mobile_ip_reg_mgr_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_mobile_ip_reg_mgr_alloc (VosT_Obtype, int);
	void _op_mobile_ip_reg_mgr_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
mobile_ip_reg_mgr (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (mobile_ip_reg_mgr ());

		{
		/* Temporary Variables */
		int				intrpt_type, ind;
		List			proc_record_handle_list;
		OmsT_Pr_Handle	process_record_handle;
		Objid			neighbor_mod_objid;	
		char			pk_format_name [128];
		IpT_Address	  	home_address, ha_address, care_of_address, dest_address;
		int				reg_type, lifetime_req, lifetime_grant, reply_code, identification;
		Packet*			reg_pkptr;
		Ici*			reg_ici_ptr;
		Boolean			simultaneous_binding;
		/* End of Temporary Variables */


		FSM_ENTER ("mobile_ip_reg_mgr")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (Idle) enter executives **/
			FSM_STATE_ENTER_UNFORCED (0, "Idle", state0_enter_exec, "mobile_ip_reg_mgr [Idle enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"mobile_ip_reg_mgr")


			/** state (Idle) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "Idle", "mobile_ip_reg_mgr [Idle exit execs]")
				FSM_PROFILE_SECTION_IN ("mobile_ip_reg_mgr [Idle exit execs]", state0_exit_exec)
				{
				intrpt_type = op_intrpt_type ();
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (Idle) transition processing **/
			FSM_PROFILE_SECTION_IN ("mobile_ip_reg_mgr [Idle trans conditions]", state0_trans_conds)
			FSM_INIT_COND (REMOTE_INTRPT)
			FSM_TEST_COND (PK_ARRIVAL)
			FSM_TEST_LOGIC ("Idle")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "REMOTE_INTRPT", "", "Idle", "To UDP", "tr_7", "mobile_ip_reg_mgr [Idle -> To UDP : REMOTE_INTRPT / ]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, ;, "PK_ARRIVAL", "", "Idle", "To mobile IP", "tr_8", "mobile_ip_reg_mgr [Idle -> To mobile IP : PK_ARRIVAL / ]")
				}
				/*---------------------------------------------------------*/



			/** state (To mobile IP) enter executives **/
			FSM_STATE_ENTER_FORCED (1, "To mobile IP", state1_enter_exec, "mobile_ip_reg_mgr [To mobile IP enter execs]")
				FSM_PROFILE_SECTION_IN ("mobile_ip_reg_mgr [To mobile IP enter execs]", state1_enter_exec)
				{
				/* Access the packet. */
				reg_pkptr = op_pk_get (input_strm);
				
				/* Create an ICI for communication to Mobile IP process. */
				reg_ici_ptr = op_ici_create ("mobile_ip_reg_ici");
				
				/* First the packet format. */
				op_pk_format (reg_pkptr, pk_format_name);
				
				if (!strcmp (pk_format_name, "mobile_ip_reg_req"))
					{
					/* Request! */
					reg_type = MipC_Reg_Type_Req;
					
					/* Retrive information from the packet. */
					op_pk_nfd_access (reg_pkptr, "Care-of Address", &care_of_address);
					op_pk_nfd_access (reg_pkptr, "Lifetime", &lifetime_req);
					op_pk_nfd_access (reg_pkptr, "S", &simultaneous_binding);
					
					/* Set the values on the ici to mobile ip. */
					op_ici_attr_set (reg_ici_ptr, "care_of_address", care_of_address);
					op_ici_attr_set (reg_ici_ptr, "lifetime_req", lifetime_req);
					op_ici_attr_set (reg_ici_ptr, "s", simultaneous_binding);
					}
				else
					{
					if (!strcmp (pk_format_name, "mobile_ip_reg_reply"))
						{
						/* Reply! */
						reg_type = MipC_Reg_Type_Reply;
					
						/* Retrive information from the packet. */
						op_pk_nfd_access (reg_pkptr, "Lifetime", &lifetime_grant);
						op_pk_nfd_access (reg_pkptr, "Extension", &care_of_address); /* Use extension for FA address for now. */
						op_pk_nfd_access (reg_pkptr, "Code", &reply_code);
					
						/* Set the values on the ici to mobile ip. */
						op_ici_attr_set (reg_ici_ptr, "lifetime_grant", lifetime_grant);
						op_ici_attr_set (reg_ici_ptr, "extension", care_of_address);
						op_ici_attr_set (reg_ici_ptr, "reply_code", reply_code);
						}
					else
						{
						op_sim_end ("Unknown packet format received.","","","");
						}
					}
				
				/* Also take care of identification field as well. */
				op_pk_nfd_access (reg_pkptr, "Identification", &identification);
				op_ici_attr_set (reg_ici_ptr, "identification", identification);
				
				/* Retrive common information from the packet. */
				op_pk_nfd_access (reg_pkptr, "Home Address", &home_address);
				op_pk_nfd_access (reg_pkptr, "Home Agent", &ha_address);
					
				/* Set the rest of ICI attributes. */
				op_ici_attr_set (reg_ici_ptr, "reg_type", reg_type);
				op_ici_attr_set (reg_ici_ptr, "home_address", home_address);
				op_ici_attr_set (reg_ici_ptr, "home_agent", ha_address);
				
				/* Send the interrupt to the local mobile ip manager. */
				op_ici_install (reg_ici_ptr);
				op_intrpt_schedule_process (mip_mgr_phndl, op_sim_time (), 0);
				op_ici_install (OPC_NIL);
				
				/* Record received stats. */
				op_stat_write (reg_rcvd_bits_sh, op_pk_total_size_get (reg_pkptr));
				op_stat_write (reg_rcvd_pkts_sh, 1.0);
				
				/* Clean up. */
				op_pk_destroy (reg_pkptr);
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** state (To mobile IP) exit executives **/
			FSM_STATE_EXIT_FORCED (1, "To mobile IP", "mobile_ip_reg_mgr [To mobile IP exit execs]")


			/** state (To mobile IP) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "To mobile IP", "Idle", "tr_10", "mobile_ip_reg_mgr [To mobile IP -> Idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (To UDP) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "To UDP", state2_enter_exec, "mobile_ip_reg_mgr [To UDP enter execs]")
				FSM_PROFILE_SECTION_IN ("mobile_ip_reg_mgr [To UDP enter execs]", state2_enter_exec)
				{
				/* Based on the registration type... */
				
				/* Access the ici installed with this interrupt. */
				reg_ici_ptr = op_intrpt_ici (); 
				op_ici_attr_get (reg_ici_ptr, "reg_type", &reg_type);
				switch (reg_type)
					{
					case MipC_Reg_Type_Req:
						{
						/* get additional attributes from ici. */
						op_ici_attr_get (reg_ici_ptr, "care_of_address", &care_of_address);
						op_ici_attr_get (reg_ici_ptr, "lifetime_req", &lifetime_req);
						op_ici_attr_get (reg_ici_ptr, "s", &simultaneous_binding);
						
						/* Create the packet to send. */
						reg_pkptr = op_pk_create_fmt ("mobile_ip_reg_req");
						op_pk_nfd_set (reg_pkptr, "Care-of Address", care_of_address);
						op_pk_nfd_set (reg_pkptr, "Lifetime", lifetime_req);
						op_pk_nfd_set (reg_pkptr, "S", simultaneous_binding);
						
						break;
						}
						
					case MipC_Reg_Type_Reply:
						{
						/* get additional attribute from ici. */
						op_ici_attr_get (reg_ici_ptr, "lifetime_grant", &lifetime_grant);
						op_ici_attr_get (reg_ici_ptr, "dest_address", &dest_address);
						op_ici_attr_get (reg_ici_ptr, "reply_code", &reply_code);
						
						/* Create the packet to send. */
						reg_pkptr = op_pk_create_fmt ("mobile_ip_reg_reply");
						op_pk_nfd_set (reg_pkptr, "Lifetime", lifetime_grant);
						op_pk_nfd_set (reg_pkptr, "Extension", dest_address);
						op_pk_nfd_set (reg_pkptr, "Code", reply_code);
				
						break;
						}
						
					default:
						{
						op_sim_end ("Unknown value in the ICI.","","","");
						}
					}
				
				/* Also take care of identification field as well. */
				op_ici_attr_get (reg_ici_ptr, "identification", &identification);
				op_pk_nfd_set (reg_pkptr, "Identification", identification);
				
				/* Record received stats. */
				op_stat_write (reg_sent_bits_sh, op_pk_total_size_get (reg_pkptr));
				op_stat_write (reg_sent_pkts_sh, 1.0);
				
				/* Access the necessary common attributes. */
				op_ici_attr_get (reg_ici_ptr, "home_address", &home_address);
				op_ici_attr_get (reg_ici_ptr, "home_agent", &ha_address);
				op_ici_attr_get (reg_ici_ptr, "dest_address", &dest_address);
				
				/* Set the values on the packet. */
				op_pk_nfd_set (reg_pkptr, "Home Address", home_address);
				op_pk_nfd_set (reg_pkptr, "Home Agent", ha_address);
				
				/* Send it on to UDP module for delivery. */	
				op_ici_attr_set (command_ici_ptr, "local_port", MipC_Reg_UDP_Port_Num);
				op_ici_attr_set (command_ici_ptr, "rem_port", MipC_Reg_UDP_Port_Num);
				op_ici_attr_set (command_ici_ptr, "rem_addr", dest_address);
					
				/* Install the ici and send.				*/
				op_ici_install (command_ici_ptr);
				op_pk_send_forced (reg_pkptr, output_strm);
				
				/* Get the status indication from the ici */
				op_ici_attr_get (command_ici_ptr, "status", &ind);
				
				/* Clean up. */
				op_ici_destroy (reg_ici_ptr);
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (To UDP) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "To UDP", "mobile_ip_reg_mgr [To UDP exit execs]")


			/** state (To UDP) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "To UDP", "Idle", "tr_9", "mobile_ip_reg_mgr [To UDP -> Idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (Wait) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (3, "Wait", "mobile_ip_reg_mgr [Wait enter execs]")
				FSM_PROFILE_SECTION_IN ("mobile_ip_reg_mgr [Wait enter execs]", state3_enter_exec)
				{
				static int		proto_reg_done	= OPC_FALSE;
				int				protocol_number = IpC_Protocol_Ip_Mip; /* Protocol ID used by MIP. */
				
				/* This process will not enable itself unless it is invoked by Mobile IP
				manager process in the node.  At least register itself so Mobile IP can 
				detect it.  */
				own_objid = op_id_self();
				own_node_objid = op_topo_parent(own_objid);
				
				oms_pr_process_register (own_node_objid, own_objid, op_pro_self(), 
					"mobile_ip_reg_mgr");
				
				/* Register protocol ID so that tunneled packets are recognized by 	*/
				/* packet print procs. Needs to be done only once.					*/
				if (proto_reg_done == OPC_FALSE)
					{
					Inet_Higher_Layer_Protocol_Register ("ip-ip (MIP)", &protocol_number);
					proto_reg_done = OPC_TRUE;
					}
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (7,"mobile_ip_reg_mgr")


			/** state (Wait) exit executives **/
			FSM_STATE_EXIT_UNFORCED (3, "Wait", "mobile_ip_reg_mgr [Wait exit execs]")
				FSM_PROFILE_SECTION_IN ("mobile_ip_reg_mgr [Wait exit execs]", state3_exit_exec)
				{
				/* We are now active due to the remote intrpt from mobile IP manager.  */
				
				/* Find the process handle for mobile ip manager. */
				op_prg_list_init (&proc_record_handle_list);
				
				oms_pr_process_discover (OPC_OBJID_INVALID, &proc_record_handle_list,
					"node objid",	OMSC_PR_OBJID,		own_node_objid,
					"process name",		OMSC_PR_STRING,		"mobile_ip_mgr",
					OPC_NIL);
				
				/* Get the process record handle for the MIP process model	*/
				process_record_handle = (OmsT_Pr_Handle) op_prg_list_access (&proc_record_handle_list, OPC_LISTPOS_HEAD);
				oms_pr_attr_get (process_record_handle, "process handle", OMSC_PR_PROHANDLE, &mip_mgr_phndl);
				
				/* Find the stream index connect this module to lower layer	*/
				/* module - which is udp. Obtain the process registry for  	*/
				/* the udp process model in this node						*/
				oms_pr_process_discover (OPC_OBJID_INVALID, &proc_record_handle_list,
					"node objid",	OMSC_PR_OBJID,		own_node_objid,
					"protocol",		OMSC_PR_STRING,		"udp",
					OPC_NIL);
				
				/* Assume there is only on udp module in the node 			*/
				/* Get the process record handle for the udp process model	*/
				process_record_handle = (OmsT_Pr_Handle) op_prg_list_access (&proc_record_handle_list, OPC_LISTPOS_HEAD);
				
				/* Obtain the module object id of the udp. 					*/
				oms_pr_attr_get (process_record_handle, "module objid", OMSC_PR_OBJID, &neighbor_mod_objid);
						
				/* Determine the input and output stream indices.			*/
				oms_tan_neighbor_streams_find (own_objid, neighbor_mod_objid, &input_strm, &output_strm);
				
				/* Empty the list contents */
				while (op_prg_list_size (&proc_record_handle_list) > 0)
					op_prg_list_remove (&proc_record_handle_list, OPC_LISTPOS_HEAD);
				
				
				/* Open the receive UDP port (434) and wait. */
				if (op_prg_odb_ltrace_active ("udp"))
					op_prg_odb_print_major ("Issuing CREATE_PORT command...", OPC_NIL);
				
				/* Issue the CREATE_PORT command. */
				command_ici_ptr = op_ici_create ("udp_command_v3");
				op_ici_attr_set (command_ici_ptr, "local_port", MipC_Reg_UDP_Port_Num);
				op_ici_install (command_ici_ptr);
				op_intrpt_force_remote (UDPC_COMMAND_CREATE_PORT, neighbor_mod_objid);
				
				/* Get the status indication from the ici */
				op_ici_attr_get (command_ici_ptr, "status", &ind); 
				
				/* Check for possible UDP error. */
				if (ind != UDPC_IND_SUCCESS)
					{
					op_sim_end ("Error opening UDP port 434!","","","");
					}
				
				/* Register some stat handles. */
				reg_rcvd_pkts_sh = op_stat_reg ("Mobile IP.Registration Traffic Received (packets)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				reg_rcvd_bits_sh = op_stat_reg ("Mobile IP.Registration Traffic Received (bits)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				reg_sent_pkts_sh = op_stat_reg ("Mobile IP.Registration Traffic Sent (packets)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				reg_sent_bits_sh = op_stat_reg ("Mobile IP.Registration Traffic Sent (bits)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				}
				FSM_PROFILE_SECTION_OUT (state3_exit_exec)


			/** state (Wait) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "Wait", "Idle", "tr_12", "mobile_ip_reg_mgr [Wait -> Idle : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (3,"mobile_ip_reg_mgr")
		}
	}




void
_op_mobile_ip_reg_mgr_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_mobile_ip_reg_mgr_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_mobile_ip_reg_mgr_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_mobile_ip_reg_mgr_svar function. */
#undef own_objid
#undef own_node_objid
#undef input_strm
#undef output_strm
#undef command_ici_ptr
#undef mip_mgr_phndl
#undef reg_rcvd_pkts_sh
#undef reg_rcvd_bits_sh
#undef reg_sent_pkts_sh
#undef reg_sent_bits_sh

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_mobile_ip_reg_mgr_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_mobile_ip_reg_mgr_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (mobile_ip_reg_mgr)",
		sizeof (mobile_ip_reg_mgr_state));
	*init_block_ptr = 6;

	FRET (obtype)
	}

VosT_Address
_op_mobile_ip_reg_mgr_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	mobile_ip_reg_mgr_state * ptr;
	FIN_MT (_op_mobile_ip_reg_mgr_alloc (obtype))

	ptr = (mobile_ip_reg_mgr_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "mobile_ip_reg_mgr [Wait enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_mobile_ip_reg_mgr_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	mobile_ip_reg_mgr_state		*prs_ptr;

	FIN_MT (_op_mobile_ip_reg_mgr_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (mobile_ip_reg_mgr_state *)gen_ptr;

	if (strcmp ("own_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_objid);
		FOUT
		}
	if (strcmp ("own_node_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_node_objid);
		FOUT
		}
	if (strcmp ("input_strm" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->input_strm);
		FOUT
		}
	if (strcmp ("output_strm" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->output_strm);
		FOUT
		}
	if (strcmp ("command_ici_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->command_ici_ptr);
		FOUT
		}
	if (strcmp ("mip_mgr_phndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->mip_mgr_phndl);
		FOUT
		}
	if (strcmp ("reg_rcvd_pkts_sh" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->reg_rcvd_pkts_sh);
		FOUT
		}
	if (strcmp ("reg_rcvd_bits_sh" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->reg_rcvd_bits_sh);
		FOUT
		}
	if (strcmp ("reg_sent_pkts_sh" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->reg_sent_pkts_sh);
		FOUT
		}
	if (strcmp ("reg_sent_bits_sh" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->reg_sent_bits_sh);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

