/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/rrp/rrp_mgr.pr.c (16662 bytes, 572 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Process model C form file: rrp_mgr.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char rrp_mgr_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_runsim 7 6B12F4E0 6B12F4E0 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                 ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <stdlib.h>
#include <opnet.h>
#include <rrp.h>
#include <oms_pr.h>
#include <hsrp.h>
#include <ip_observer.h>

/* Define traces to be used																	*/
#define		LTRACE_ACTIVE		(op_sim_debug () && op_prg_odb_ltrace_active ("rrp"))

#define 	FAIL_REC           	 (intrpt_code < IPC_OBSERVER_INTRPT_LIMIT)

/** Function declaration				**/
/* initialization	*/
static void 					rrp_sv_init (void);
static void 					rrp_mgr_hsrp_start (void);
static void						rrp_mgr_packet_arrival (void);
static void						rrp_process_fail_rec ();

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
	Boolean	                		rrp_status                                      ;
	Objid	                  		module_objid                                    ;
	Objid	                  		node_objid                                      ;
	Objid	                  		ip_process_id                                   ;
	Objid	                  		my_subnet_id                                    ;
	Prohandle	              		hsrp_prohandle                                  ;
	HsrpT_Event	            		event_info                                      ;
	IpT_Rte_Module_Data*	   		ip_module_data_ptr                              ;
	} rrp_mgr_state;

#define rrp_status              		op_sv_ptr->rrp_status
#define module_objid            		op_sv_ptr->module_objid
#define node_objid              		op_sv_ptr->node_objid
#define ip_process_id           		op_sv_ptr->ip_process_id
#define my_subnet_id            		op_sv_ptr->my_subnet_id
#define hsrp_prohandle          		op_sv_ptr->hsrp_prohandle
#define event_info              		op_sv_ptr->event_info
#define ip_module_data_ptr      		op_sv_ptr->ip_module_data_ptr

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	rrp_mgr_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((rrp_mgr_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void 
rrp_sv_init ()
	{	
	Prohandle					own_prohandle;
	OmsT_Pr_Handle				own_process_record_handle;
	char						proc_model_name [128];
	
	/**	1. 	If invoked after begsim interrupt is delivered, it initializes state variables and 	**/
	/** 	registers the RRP process in the process registry. 									**/
	/** 2. 	When invoked after the IP notification was received, it inquires process registry 	**/
	/** 	to get the local application process ID	and sets its status (enabled, disabled) in 	**/
	/** 	the registry.																		**/
	FIN (rrp_sv_init (intrpt_type, intrpt_code));

	/* Set process model name.										*/
	strcpy (proc_model_name, "rrp");

	/* Set RRP status to disabled.									*/
	rrp_status = OPC_FALSE;

	/* Obtain the process id of this module.						*/
	module_objid = op_id_self ();

	/* Obtain the node ID of the node where this process resides.	*/
	node_objid = op_topo_parent (module_objid);

	/* Determine the object identifier of the surrounding subnet.	*/
	my_subnet_id = op_topo_parent (node_objid);
		
	/* Initialize the IP module data								*/
	ip_module_data_ptr = OPC_NIL;
		
	/* Obtain the rrp process's prohandle.							*/
	own_prohandle = op_pro_self ();

	/* Register the process in the process registry.				*/
	own_process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register (node_objid, module_objid, 
										own_prohandle, proc_model_name);

	/* Register the protocol attribute in the registry.				*/
	oms_pr_attr_set (own_process_record_handle, 
		"protocol",				OMSC_PR_STRING,		"rrp",
		"module id", 			OMSC_PR_OBJID, 		module_objid,
		"RRP Status",			OMSC_PR_POINTER,	&rrp_status,
		OPC_NIL);
	
	/* RRP is enabled. Set its status to TRUE.						*/
	rrp_status = OPC_TRUE;
	
	FOUT;
	}

static void 
rrp_mgr_hsrp_start ()
	{
	char				msg1 [256];
	
	/** This function creates HSRP Manager process and invokes it with 	**/
	/** proper attributes.											  	**/
	FIN (rrp_mgr_hsrp_start (<args>));
	
	/* Start an HSRP to start spawning HSRP_Groups						*/
	hsrp_prohandle = op_pro_create ("hsrp", OPC_NIL);
		
	/* Set the event type to initialization event					*/
	event_info.ev_type = HsrpC_Event_Init;
	
	/* Write the trace message									*/
	if (op_prg_odb_ltrace_active ("hsrp"))
		{
		sprintf (msg1, "RRP: Function <rrp_mgr_hsrp_start>\nInvoking HSRP child group process with pro id <%d>\n", 
			op_pro_id (hsrp_prohandle));
		
		op_prg_odb_print_major (msg1, OPC_NIL);
		}
	
	/* Invoke HSRP Mgr												*/
	op_pro_invoke (hsrp_prohandle, &event_info);									
		
	FOUT;
	}

static void
rrp_mgr_packet_arrival ()
	{
	char				msg1 [256];
	Packet*				packet_ptr 					= OPC_NIL;
	Ici*				ici_ptr 					= OPC_NIL;
	IpT_Address			intf_addr;
	List				ip_proc_rec_handle_list;
	IpT_Interface_Info*	iface_info_ptr				= OPC_NIL;
	OmsT_Pr_Handle		ip_process_record_handle;
	
	FIN (rrp_mgr_packet_arrival(<args>));

	/* Get IP Module data if we do not already have it				*/
	if (ip_module_data_ptr == OPC_NIL)
		{
		/* Get handle to IP Module data. 							*/
		/* Obtain the process record handle of the IP process		*/
		/* residing	in the local node.								*/
		op_prg_list_init (&ip_proc_rec_handle_list);
		oms_pr_process_discover (OPC_OBJID_INVALID, &ip_proc_rec_handle_list, 
						"node objid", 		OMSC_PR_OBJID, 		node_objid, 
						"protocol", 		OMSC_PR_STRING, 	"ip",
						OPC_NIL);
				
		/* Get the IP Process record handle							*/
		ip_process_record_handle = (OmsT_Pr_Handle) op_prg_list_remove (&ip_proc_rec_handle_list, OPC_LISTPOS_HEAD);
		
		/* Get a reference to the ip module data 					*/
		oms_pr_attr_get (ip_process_record_handle, "module data", OMSC_PR_POINTER, &ip_module_data_ptr);
		}
	
	/* Obtain the interface address from the installed ICI.			*/
	ici_ptr = op_intrpt_ici ();
	op_ici_attr_get (ici_ptr, "interface received", &intf_addr);
	
	/* Get the interface info for this address						*/	
	ip_rte_is_local_address (intf_addr, ip_module_data_ptr, &iface_info_ptr, OPC_NIL);
	
	/* Get the packet.												*/
	packet_ptr = op_pk_get (op_intrpt_strm ());

	/* Set the event type to message arrival						*/
	event_info.ev_type = HsrpC_Event_Msg_Rcvd;
	
	/* Set the packet pointer										*/
	event_info.pkt_ptr	= packet_ptr;
	
	/* Set the interface where this packet was received from		*/
	strcpy (event_info.pkt_in_iface, iface_info_ptr->full_name);
		
	/* Write the trace message										*/
	if (op_prg_odb_ltrace_active ("hsrp"))
		{
		sprintf (msg1,"Invoking HSRP child group process with pro id <%d>", 
											op_pro_id (hsrp_prohandle));
		
		op_prg_odb_print_major ("RRP: Function <rrp_mgr_packet_arrival>", msg1, OPC_NIL);
		}
	
	if (LTRACE_ACTIVE)
		{
		sprintf (msg1, "RRP MGR: RRP received a packet of ID <%d>", (int) op_pk_id (packet_ptr));
		op_prg_odb_print_major (msg1, OPC_NIL);
		}
	
	/* Give the packet to the HSRP child process.					*/
	if (op_pro_valid (hsrp_prohandle) == OPC_TRUE)
		op_pro_invoke (hsrp_prohandle, &event_info);
	
	FOUT;
	}

static void
rrp_process_fail_rec ()
	{
	HsrpT_Event*				ev_ptr 			= OPC_NIL;
	IpT_Observer_Client_Info*	client_info_ptr = OPC_NIL;
	Evhandle					this_event;
	char						msg1 [256];
	
	/* This function gets the event info that invoked this process		*/
	/* In case of failure or recovery the event info extracted and		*/
	/* child process will be invoked									*/
	FIN (rrp_process_fail_rec (<args>));
	
	/* Get handle to this event											*/
	this_event = op_ev_current ();
	
	/* Get the state associated with this event							*/
	client_info_ptr = (IpT_Observer_Client_Info*) op_ev_state (this_event);
	
	if (client_info_ptr == OPC_NIL)
		FOUT;

	/* Get the event info												*/
	ev_ptr 		= (HsrpT_Event*) client_info_ptr->client_sptr;

	/* Check for validity of process handle								*/
	if (op_pro_valid (client_info_ptr->client_phandle) == OPC_TRUE)
		{
		/* Write the trace message										*/
		if (op_prg_odb_ltrace_active ("hsrp_fail_rec"))
			{
			sprintf (msg1,"Invoking HSRP child group process with pro id <%d>", 
				op_pro_id (client_info_ptr->client_phandle));
			
			op_prg_odb_print_major ("RRP: Function <rrp_process_fail_rec>", msg1, OPC_NIL);
			}
		
		/* Invoke HSRP Mgr												*/
		if (op_pro_valid (hsrp_prohandle) == OPC_TRUE)
			op_pro_invoke (hsrp_prohandle, ev_ptr);									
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
	void rrp_mgr (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_rrp_mgr_init (int * init_block_ptr);
	void _op_rrp_mgr_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_rrp_mgr_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_rrp_mgr_alloc (VosT_Obtype, int);
	void _op_rrp_mgr_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
rrp_mgr (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (rrp_mgr ());

		{
		/* Temporary Variables */
		
		/* End of Temporary Variables */


		FSM_ENTER_NO_VARS ("rrp_mgr")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "init", "rrp_mgr [init enter execs]")
				FSM_PROFILE_SECTION_IN ("rrp_mgr [init enter execs]", state0_enter_exec)
				{
				/*************************************************************************************/
				/** Registers itself in the process registry so as IP can learn that the process is	**/
				/** alive and send an interrupt that will fully initializes the process.			**/
				/*************************************************************************************/
				
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_major ("RRP Manager: Begin simulation" , OPC_NIL);
					}
						
				/* Initialize state variables and register in the process registry	*/
				rrp_sv_init ();
				
				/* Start the HSRP 													*/
				rrp_mgr_hsrp_start ();
				
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (init) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "init", "rrp_mgr [init exit execs]")


			/** state (init) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "init", "wait", "tr_1", "rrp_mgr [init -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (wait) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "wait", state1_enter_exec, "rrp_mgr [wait enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"rrp_mgr")


			/** state (wait) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "wait", "rrp_mgr [wait exit execs]")
				FSM_PROFILE_SECTION_IN ("rrp_mgr [wait exit execs]", state1_exit_exec)
				{
				/* Variable declarations must be at top of block.	*/
				int		intrpt_type;
				int		intrpt_code;
				
				
				/* Get the interrupt type and code										*/
				intrpt_type = op_intrpt_type ();
				intrpt_code = op_intrpt_code ();
				
				if (intrpt_type == OPC_INTRPT_STRM)
					{
					/* Process the incoming packet										*/
					rrp_mgr_packet_arrival ();
						
					if (LTRACE_ACTIVE)
						{
						op_prg_odb_print_major ("Packet Arrival", OPC_NIL);
						}
					}
				else if (FAIL_REC)
					{
					rrp_process_fail_rec ();
					
					if (LTRACE_ACTIVE)
						{
						op_prg_odb_print_major ("Failure/recovery event", OPC_NIL);
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (wait) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "wait", "wait", "tr_2", "rrp_mgr [wait -> wait : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"rrp_mgr")
		}
	}




void
_op_rrp_mgr_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_rrp_mgr_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_rrp_mgr_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_rrp_mgr_svar function. */
#undef rrp_status
#undef module_objid
#undef node_objid
#undef ip_process_id
#undef my_subnet_id
#undef hsrp_prohandle
#undef event_info
#undef ip_module_data_ptr

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_rrp_mgr_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_rrp_mgr_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (rrp_mgr)",
		sizeof (rrp_mgr_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_rrp_mgr_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	rrp_mgr_state * ptr;
	FIN_MT (_op_rrp_mgr_alloc (obtype))

	ptr = (rrp_mgr_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "rrp_mgr [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_rrp_mgr_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	rrp_mgr_state		*prs_ptr;

	FIN_MT (_op_rrp_mgr_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (rrp_mgr_state *)gen_ptr;

	if (strcmp ("rrp_status" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->rrp_status);
		FOUT
		}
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
	if (strcmp ("ip_process_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ip_process_id);
		FOUT
		}
	if (strcmp ("my_subnet_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_subnet_id);
		FOUT
		}
	if (strcmp ("hsrp_prohandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->hsrp_prohandle);
		FOUT
		}
	if (strcmp ("event_info" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->event_info);
		FOUT
		}
	if (strcmp ("ip_module_data_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ip_module_data_ptr);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

