/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/dhcp/dhcp_mgr.pr.c (10340 bytes, 384 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Process model C form file: dhcp_mgr.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char dhcp_mgr_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_runsim 7 6B12F4DE 6B12F4DE 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                 ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include "oms_pr.h"
#include "dhcp_pk_support.h"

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
	Objid	                  		module_objid                                    ;
	Objid	                  		node_objid                                      ;
	int	                    		cli_status                                      ;	/* Enabled/Disabled status of the DHCPv6 Client functionality */
	int	                    		srv_status                                      ;	/* Enabled/Disabled status of the DHCPv6 Server functionality */
	Prohandle	              		proc                                            ;	/* Handle to the spawned DHCP Client/Server process */
	Log_Handle	             		log_handle                                      ;
	int	                    		spawn_child                                     ;
	} dhcp_mgr_state;

#define module_objid            		op_sv_ptr->module_objid
#define node_objid              		op_sv_ptr->node_objid
#define cli_status              		op_sv_ptr->cli_status
#define srv_status              		op_sv_ptr->srv_status
#define proc                    		op_sv_ptr->proc
#define log_handle              		op_sv_ptr->log_handle
#define spawn_child             		op_sv_ptr->spawn_child

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	dhcp_mgr_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((dhcp_mgr_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

void Spawn()
	{
	
	FIN(Spawn());
	
	if (spawn_child == OPC_TRUE)
		{
		if (cli_status == OPC_TRUE)
			{
			/* Spawn DHCP Client process after a brief delay to allow
			 * all DHCP servers to start up: */
			proc = op_pro_create("dhcp_client", OPC_NIL);
			}
		else if (srv_status == OPC_TRUE)
			{
			/* Spawn DHCP Server process */
			proc = op_pro_create("dhcp_server", OPC_NIL);
			}

		/* Make the new process handle the appropriate interrupts: */
		op_intrpt_type_register(OPC_INTRPT_STRM, proc);
		op_intrpt_type_register(OPC_INTRPT_REMOTE, proc);	
	
		/* Initialize DHCP memory: */
		dhcp_init_pmo();
		
		/* Invoke spawned process: */
		op_pro_invoke(proc, OPC_NIL);	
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
	void dhcp_mgr (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_dhcp_mgr_init (int * init_block_ptr);
	void _op_dhcp_mgr_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_dhcp_mgr_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_dhcp_mgr_alloc (VosT_Obtype, int);
	void _op_dhcp_mgr_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
dhcp_mgr (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (dhcp_mgr ());

		{
		/* Temporary Variables */
		int ret_code = 0;
		//char tmp_buff[1000];
		//int tmp_int;
		Objid	 srv_params_objid, srv_status_objid, cli_params_objid, cli_status_objid;
		//Objid	child_proc;
		/* End of Temporary Variables */


		FSM_ENTER_NO_VARS ("dhcp_mgr")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (Init) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "Init", "dhcp_mgr [Init enter execs]")
				FSM_PROFILE_SECTION_IN ("dhcp_mgr [Init enter execs]", state0_enter_exec)
				{
				/* Get our Objid: */
				module_objid = op_id_self();
				
				
				/* Get Client status: */
				op_ima_obj_attr_get(module_objid, "DHCPv6 Client Parameters", &cli_params_objid);
				cli_status_objid = op_topo_child(cli_params_objid, OPC_OBJTYPE_GENERIC, 0);
				op_ima_obj_attr_get(cli_status_objid, "Status", &cli_status);
				
				
				/* Get Server status: */
				op_ima_obj_attr_get(module_objid, "DHCPv6 Server Parameters", &srv_params_objid);
				srv_status_objid = op_topo_child(srv_params_objid, OPC_OBJTYPE_GENERIC, 0);
				op_ima_obj_attr_get(srv_status_objid, "Status", &srv_status);
				
				
				spawn_child = OPC_TRUE;
				
				
				if ((cli_status == OPC_TRUE) && (srv_status == OPC_TRUE))
					{
					/* Error condition- the user has mistakenly configured the node
					 * to act as both client and server.  Print out an error to the
					 * simulation log.  We should also probably just abort here.
					 */
					spawn_child = OPC_FALSE;
					}
				
				if ((cli_status == OPC_FALSE) && (srv_status == OPC_FALSE))
					{
					/* We aren't using DHCP on this node at all.  Abort here. */
					spawn_child = OPC_FALSE;
					}
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (Init) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "Init", "dhcp_mgr [Init exit execs]")


			/** state (Init) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, Spawn();, "default", "Spawn()", "Init", "Idle", "tr_0", "dhcp_mgr [Init -> Idle : default / Spawn()]")
				/*---------------------------------------------------------*/



			/** state (Idle) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "Idle", state1_enter_exec, "dhcp_mgr [Idle enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"dhcp_mgr")


			/** state (Idle) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "Idle", "dhcp_mgr [Idle exit execs]")


			/** state (Idle) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "Idle", "Idle", "tr_1", "dhcp_mgr [Idle -> Idle : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"dhcp_mgr")
		}
	}




void
_op_dhcp_mgr_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_dhcp_mgr_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__;
#endif

	FIN_MT (_op_dhcp_mgr_terminate ())

	if (1)
		{

		/* Termination Block */

		BINIT
		{
		/* Destroy the spawned process: */
		op_pro_destroy(proc);
		}

		/* End of Termination Block */

		}
	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_dhcp_mgr_svar function. */
#undef module_objid
#undef node_objid
#undef cli_status
#undef srv_status
#undef proc
#undef log_handle
#undef spawn_child

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_dhcp_mgr_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_dhcp_mgr_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (dhcp_mgr)",
		sizeof (dhcp_mgr_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_dhcp_mgr_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	dhcp_mgr_state * ptr;
	FIN_MT (_op_dhcp_mgr_alloc (obtype))

	ptr = (dhcp_mgr_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "dhcp_mgr [Init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_dhcp_mgr_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	dhcp_mgr_state		*prs_ptr;

	FIN_MT (_op_dhcp_mgr_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (dhcp_mgr_state *)gen_ptr;

	if (strcmp ("module_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->module_objid);
		FOUT
		}
	if (strcmp ("node_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->node_objid);
		FOUT
		}
	if (strcmp ("cli_status" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cli_status);
		FOUT
		}
	if (strcmp ("srv_status" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->srv_status);
		FOUT
		}
	if (strcmp ("proc" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->proc);
		FOUT
		}
	if (strcmp ("log_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->log_handle);
		FOUT
		}
	if (strcmp ("spawn_child" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->spawn_child);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

