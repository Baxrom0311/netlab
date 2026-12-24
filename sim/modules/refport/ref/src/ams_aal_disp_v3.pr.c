/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_aal_disp_v3.pr.c (51993 bytes, 1382 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Process model C form file: ams_aal_disp_v3.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char ams_aal_disp_v3_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_runsim 7 6B12F4DE 6B12F4DE 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                 ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include "ams_interfaces_v2.h"
#include "ams_atm_interfaces_v3.h"
#include "ams_atm_api.h"
#include "ams_aal_interfaces.h"

/* Defines for ams_aal_forward_intrpt. */
#define AMSC_AAL_FORCED			1
#define AMSC_AAL_SCHEDULED		0	

/* Defines for transition conditions. */
#define SSCOP_CONN_SIGNAL	((primitive == AMSC_AA_ESTAB_Req) 	|| 	\
							 (primitive == AMSC_AA_ESTAB_Ind) 	||	\
							 (primitive == AMSC_AA_RELEASE_Req) ||	\
							 (primitive == AMSC_AA_RELEASE_Ind))&&	\
							 (intrpt_code != AMSC_AA_CPCS_CREATE_Req)	

#define CPCS_SAR			((intrpt_type == OPC_INTRPT_REMOTE) && 		\
							(intrpt_code == AMSC_AA_CPCS_CREATE_Req || 	\
							 intrpt_code == AMSC_AA_CPCS_DESTROY_Req))

#define SSCOP_PDU			((intrpt_type == OPC_INTRPT_PROCESS) && \
							(intrpt_code == AMSC_SAAL_SIGNAL))

#define AAL_DATA			(intrpt_type == OPC_INTRPT_STRM) 	&&	\
							((primitive == AMSC_AA_DATA_Ind) || (primitive  == AMSC_AA_DATA_Req))

#define AAL_RELEASE			((primitive == AMSC_AA_RELEASE_Ind) ||		\
							(primitive == AMSC_AA_RELEASE_Con))

#define NEIGHBOR_NOTIFY		((intrpt_type == OPC_INTRPT_REMOTE) && 	\
  							 (intrpt_code == AMSC_NEIGHBOR_NOTIFY))

/* Defines for traces. */
#define LTRACE_ACTIVE 	(debug_mode &&								\
						 (op_prg_odb_ltrace_active ("ams") || 		\
						  op_prg_odb_ltrace_active ("ams_aal") || 	\
						  op_prg_odb_ltrace_active ("ams_aal_disp")))

#define LTRACE_CONNECT_ACTIVE 	(op_prg_odb_ltrace_active ("connect"))


/* Procedure declarations. */
static void		ams_aal_disp_req_store (Ici* req_iciptr);
static void		ams_aal_neighbor_interrupt_proc (AmsT_Neighbor_Data* ndata_ptr,
												AmsT_Neighbor_Desc* ndesc_ptr,
												void*               state_ptr);
static Ici*		ams_aal_disp_req_ici_create (void);
static void		ams_aal_disp_error (const char* msg1, const char* msg2, const char* msg3);
extern void 	ams_atm_call_blocking_ratio_stats_init (void); 
static void		ams_aal_install_apl_ici (AalT_Ptc*, int, int);
static void		ams_aal_forward_intrpt (AalT_Ptc*, int, int);
static void		ams_aal_install_atm_ici (AalT_Ptc*, int, int);
static void 	ams_aal_ptc_mem_initialize (AmsT_Aal_Current_Ev_Info* cur_ev_info_ptr);
static void		ams_aal_atm_state_get (void);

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
	int	                    		my_pro_id                                       ;
	Boolean	                		neighbor_notify_is_complete                     ;
	List	                   		request_queue                                   ;
	AalT_Module_Data	       		module_data                                     ;
	Boolean	                		debug_mode                                      ;
	char	                   		pid_string [128]                                ;
	int	                    		my_address                                      ;
	AmsT_Aal_Current_Ev_Info*			to_sscop_cur_ev_info_ptr                        ;
	Objid	                  		my_id                                           ;
	AtmT_ATM_State*	        		atm_state_ptr                                   ;
	double	                 		sar_rate                                        ;	/* Segmentation rate  */
	Objid	                  		sscop_parms_child_objid                         ;
	} ams_aal_disp_v3_state;

#define my_pro_id               		op_sv_ptr->my_pro_id
#define neighbor_notify_is_complete		op_sv_ptr->neighbor_notify_is_complete
#define request_queue           		op_sv_ptr->request_queue
#define module_data             		op_sv_ptr->module_data
#define debug_mode              		op_sv_ptr->debug_mode
#define pid_string              		op_sv_ptr->pid_string
#define my_address              		op_sv_ptr->my_address
#define to_sscop_cur_ev_info_ptr		op_sv_ptr->to_sscop_cur_ev_info_ptr
#define my_id                   		op_sv_ptr->my_id
#define atm_state_ptr           		op_sv_ptr->atm_state_ptr
#define sar_rate                		op_sv_ptr->sar_rate
#define sscop_parms_child_objid 		op_sv_ptr->sscop_parms_child_objid

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	ams_aal_disp_v3_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((ams_aal_disp_v3_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static Ici*
ams_aal_disp_req_ici_create ()
	{
	Ici*	iciptr;
	int		requested_aal_type = 0;
	Ici*	intf_ici_ptr = OPC_NIL;		
	
	/** This procedure creates and sets the required values	**/
	/** in a setup request ICI.  If there is an error, an	**/
	/** error message is generated and the simulation 		**/
	/** terminated.											**/
	FIN (ams_aal_disp_req_ici_create ());

	/* Create the ICI.										*/
	iciptr = op_ici_create ("ams_aal_request");

	/* Verify that the creation succeeded. */
	if (iciptr == OPC_NIL)
		ams_aal_disp_error ("Unable to create AAL request ICI.", OPC_NIL, OPC_NIL);

	/* Get the interface ICI associated with the interrupt	*/
	intf_ici_ptr = op_intrpt_ici ();

	/* Get the type of AAL connection that has to be created */
	/* This information is set by the higher layer where the */
	/* required AAL type is specified.						 */
	op_ici_attr_get (intf_ici_ptr, "AAL type", &requested_aal_type);

	/* Set the ICI's attributes. 							 */
	if (op_ici_attr_set (iciptr, "code", op_intrpt_code ()) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (iciptr, "interface ICI", intf_ici_ptr) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (iciptr, "AAL type", requested_aal_type) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (iciptr, "object ID", op_intrpt_source ()) == OPC_COMPCODE_FAILURE)
		{
		ams_aal_disp_error ("Unable to initialize AAL request ICI.", OPC_NIL, OPC_NIL);
		}

	
	/* Return the ICI's pointer. 							*/
	FRET (iciptr);
	}


static void
ams_aal_disp_req_store (Ici* req_iciptr)
	{
	/** This procedure stores the setup request in the		**/
	/** request queue so that the requests may be handled	**/
	/** later in a FIFO manner.								**/
	FIN (ams_aal_disp_req_store (req_iciptr));

	/* Trace statements. */
	if (LTRACE_ACTIVE)
		{
		op_prg_odb_print_minor ("Neighbor notification not complete.", 
			"Queuing SETUP request.", OPC_NIL);
		}		

	/* Place request at the tail of the queue. 				*/
	op_prg_list_insert (&request_queue, req_iciptr, OPC_LISTPOS_TAIL);
	
	FOUT;
	}


static Prohandle
ams_aal_disp_conn_create (int requested_aal_type, AalT_Ptc* ptc_mem_ptr)
	{
	Prohandle	aal_prohandle;

	/** This procedure creates and invokes the SAAL process that			**/
	/** will handle all the signalling events for this AAL VC connection.	**/
	FIN (ams_aal_disp_conn_create (requested_aal_type, ptc_mem_ptr));

	switch (requested_aal_type)
		{
		case AMSC_AAL_1:			
			/* Pass in the neighbor data information on creation. 			*/
			aal_prohandle = op_pro_create ("ams_aal1_conn_v3", ptc_mem_ptr);
			if (op_pro_valid (aal_prohandle) == OPC_FALSE)
				ams_aal_disp_error ("Unable to create AAL connection process.", OPC_NIL, OPC_NIL);

			break;

		case AMSC_AAL_2:			
			/* Pass in the neighbor data information on creation. 			*/
			aal_prohandle = op_pro_create ("ams_aal2_conn_v3", ptc_mem_ptr);
			if (op_pro_valid (aal_prohandle) == OPC_FALSE)
				ams_aal_disp_error ("Unable to create AAL connection process.", OPC_NIL, OPC_NIL);

			/* Break out of the case statement								*/
			break;

		case AMSC_AAL_34:			
			/* Pass in the neighbor data information on creation. 			*/
			aal_prohandle = op_pro_create ("ams_aal34_conn_v3", ptc_mem_ptr);
			if (op_pro_valid (aal_prohandle) == OPC_FALSE)
				ams_aal_disp_error ("Unable to create AAL connection process.", OPC_NIL, OPC_NIL);

			/* Break out of the case statement								*/
			break;

		case AMSC_AAL_5:			
			/* Pass in the neighbor data information on creation. 			*/
			aal_prohandle = op_pro_create ("ams_aal5_conn_v3", ptc_mem_ptr);
			if (op_pro_valid (aal_prohandle) == OPC_FALSE)
				ams_aal_disp_error ("Unable to create AAL connection process.", OPC_NIL, OPC_NIL);

			/* Break out of the case statement								*/
			break;

		default:
            ams_aal_disp_error ("Unable to determine the AAL type", 
								"Only AAL types 1, 2, 3/4 and 5 are supported", OPC_NIL);
		}
			
	FRET (aal_prohandle);
	}

void
ams_aal_disp_conn_invoke (Prohandle aal_prohandle, void* args_ptr)
	{
	/* Function to invoke the required aal connection process with the 	*/
	/* corresponding arguments.											*/
	FIN (ams_aal_disp_conn_invoke (Prohandle aal_prohandle, void* args_ptr))

	if (op_pro_invoke (aal_prohandle, args_ptr) == OPC_COMPCODE_FAILURE)
		ams_aal_disp_error ("Unable to invoke the AAL connection process", 
							OPC_NIL, OPC_NIL);

	FOUT;
	}

static void
ams_aal_neighbor_interrupt_proc (AmsT_Neighbor_Data * ndata_ptr, 
	AmsT_Neighbor_Desc * ndesc_ptr, void * state_ptr)
	{
	/** This procedure is specialized to the AAL process and	**/
	/** handles the neighbor notification event by checking to	**/
	/** see if an ATM module notification arrived and, if so,	**/
	/** verify that it is the only one to do so.				**/
	FIN (ams_aal_neighbor_interrupt_proc (ndata_ptr, ndesc_ptr, state_ptr));

	switch (ndesc_ptr->module_amstype)
		{
		/* Check to see if the module is the ATM layer module. */
		case AMSC_MTYPE_ATM_LAYER:
			{
			/* This is the ATM layer module.  Verify that this	*/
			/* is the first and only one by checking the assoc.	*/
			/* state variable.									*/
			if (module_data.atm_module_objid != OPC_OBJID_NULL)
				{
            	/* This AAL module is attached to more than		*/
				/* one ATM layer module.  Issue error message	*/
				/* and terminate the simulation.				*/
				ams_aal_disp_error ("The AAL module is attached to more than one ATM layer module.",
					"The AAL module may be attached to only one ATM layer module.", OPC_NIL);
				}
		    	
			/* This is the first, and only, ATM layer module, 	*/
			/* so note its object ID in the state variable.		*/
			module_data.atm_module_objid = ndesc_ptr->module_objid;

			break;
			}
		case AMSC_MTYPE_CALL_CONTROL:
			{
			break;
			}
		
		default:
			{
			/* Issue an error message and terminate the sim.	*/
			ams_aal_disp_error ("This AAL module has a neighbor that is not an",
				"ATM layer module or an AAL client module, which is not permitted.",
				OPC_NIL);
			}
		}
	
	FOUT;
	}

static void
ams_aal_forward_intrpt (AalT_Ptc* ptc_mem_ptr, int primitive, int forced)
	{
	/** Send an interrupt to either the ATM or APL layer, depending		**/
	/**	upon the primitive.												**/
	FIN (ams_aal_forward_intrpt (primitive, forced));

	/* These primitives are directed towards the ATM layer.				*/
	if ((primitive == AMSC_AA_ESTAB_Req) || (primitive == AMSC_AA_ESTAB_Res) ||
		(primitive == AMSC_AA_RELEASE_Req))
		{
		/* Forward the interrupt to ATM layer.							*/
		ams_aal_install_atm_ici (ptc_mem_ptr, primitive, forced);
		}

	/* These primitives are directed towards the APL layer.				*/
	else if ((primitive == AMSC_AAL_ESTAB_Ind) || (primitive == AMSC_AAL_ESTAB_Con) ||
		(primitive == AMSC_AAL_RELEASE_Ind) || (primitive == AMSC_AAL_RELEASE_Con))
		{
		/* Forward the interrupt to APL layer.							*/
		ams_aal_install_apl_ici (ptc_mem_ptr, primitive, forced);
		}
	else
		{
		ams_aal_disp_error ("Unexpected primitive", "forward intrpt", OPC_NIL);
		}

	FOUT;
	}


static void
ams_aal_install_apl_ici (AalT_Ptc* ptc_mem_ptr, int primitive, int forced)
	{
	Evhandle		evh;
	Ici* 			if_iciptr = OPC_NIL;
	AalT_Conn_Info*	conn_info_ptr = OPC_NIL;

	/** This procedure creates, sets and installs the interface ICI,	**/
	/** and either forces or schedules a remote interrupt for the APL.	**/
    FIN (ams_aal_install_apl_ici (primitive, forced));

	/* Store the reference to the connection information to avoid 		*/
	/* repretitive dereferences 										*/
	conn_info_ptr = (AalT_Conn_Info*) ptc_mem_ptr->connection_info_ptr;

	if_iciptr = op_ici_create (AMSC_INTERFACE_ICI);
	if (if_iciptr == OPC_NIL ||
		op_ici_attr_set (if_iciptr, "primitive", primitive) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (if_iciptr, "lower layer handle", ptc_mem_ptr->aal_handle_iciptr) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (if_iciptr, "upper layer handle", ptc_mem_ptr->apl_handle_iciptr) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (if_iciptr, "address", conn_info_ptr->address) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (if_iciptr, "called party SAP", conn_info_ptr->called_party_sap) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (if_iciptr, "calling party address", conn_info_ptr->calling_party_address)	== OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (if_iciptr, "QoS class", conn_info_ptr->qos_class) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (if_iciptr, "QoS parameters", conn_info_ptr->qos_parms_ptr) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (if_iciptr, "traffic contract", ptc_mem_ptr->traf_con_ptr) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (if_iciptr, "AAL type", conn_info_ptr->AAL_type) == OPC_COMPCODE_FAILURE	 ||
		op_ici_attr_set (if_iciptr, "AAL parameters", ptc_mem_ptr->aal_parms_iciptr) == OPC_COMPCODE_FAILURE)
		{
		ams_aal_disp_error ("Unable to create or initialize interface ICI for APL.", OPC_NIL, OPC_NIL);
		}
	op_ici_install (if_iciptr);

	if (forced)
		op_intrpt_force_remote (AMSC_INTERFACE_SIGNAL, ptc_mem_ptr->apl_module_id);
	else
		{
		evh = op_intrpt_schedule_remote (op_sim_time (), AMSC_INTERFACE_SIGNAL, ptc_mem_ptr->apl_module_id);
		if (op_ev_valid (evh) == OPC_FALSE)
			ams_aal_disp_error ("Unable to schedule remote interrupt at APL.", OPC_NIL, OPC_NIL);		
		}

	FOUT;
	}


static void
ams_aal_install_atm_ici (AalT_Ptc* ptc_mem_ptr, int primitive, int forced)
	{
	Evhandle		evh;

	Ici*			if_iciptr = OPC_NIL;
	AalT_Conn_Info* conn_info_ptr = OPC_NIL;

	/** This procedure creates, sets and installs the interface ICI,	**/
	/** and either forces or schedules a remote interrupt for the ATM.	**/
    FIN (ams_aal_install_atm_ici (if_iciptr, primitive, forced));
	
	/* Store the reference to the connection information to avoid 		*/
	/* repretitive dereferences 										*/
	conn_info_ptr = (AalT_Conn_Info*) ptc_mem_ptr->connection_info_ptr;

	if_iciptr = op_ici_create (AMSC_INTERFACE_ICI);
	if (if_iciptr == OPC_NIL ||
		op_ici_attr_set (if_iciptr, "primitive", primitive) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (if_iciptr, "upper layer handle", ptc_mem_ptr->aal_handle_iciptr) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (if_iciptr, "lower layer handle", ptc_mem_ptr->atm_handle_iciptr) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (if_iciptr, "address", conn_info_ptr->address) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (if_iciptr, "called party SAP", conn_info_ptr->called_party_sap) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (if_iciptr, "calling party address", conn_info_ptr->calling_party_address)	== OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (if_iciptr, "QoS class", conn_info_ptr->qos_class) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (if_iciptr, "QoS parameters", conn_info_ptr->qos_parms_ptr) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (if_iciptr, "traffic contract", ptc_mem_ptr->traf_con_ptr) == OPC_COMPCODE_FAILURE ||
		op_ici_attr_set (if_iciptr, "AAL type", conn_info_ptr->AAL_type) == OPC_COMPCODE_FAILURE	 ||
		op_ici_attr_set (if_iciptr, "AAL parameters", ptc_mem_ptr->aal_parms_iciptr) == OPC_COMPCODE_FAILURE)
		{
		ams_aal_disp_error ("Unable to create or initialize interface ICI for ATM.", OPC_NIL, OPC_NIL);
		}
	op_ici_install (if_iciptr);

	/* If the event is to be 'forced', then send it now 	*/
	/* via a forced remote interrupt.						*/
	if (forced)
		/* Send the remote interrupt to the ATM module.	*/
		op_intrpt_force_remote (AMSC_INTERFACE_SIGNAL, module_data.atm_module_objid);
	else
		{
		/* Send the remote interrupt to the ATM module.	*/
		evh = op_intrpt_schedule_remote (op_sim_time (), AMSC_INTERFACE_SIGNAL, module_data.atm_module_objid);
		if (op_ev_valid (evh) == OPC_FALSE)
			ams_aal_disp_error ("Unable to schedule remote interrupt at ATM.", OPC_NIL, OPC_NIL);		
		}

	FOUT;
	}

static void
ams_aal_ptc_mem_initialize (AmsT_Aal_Current_Ev_Info* cur_ev_info_ptr)
	{
	/** Initializes all the entries of the parent-child memory	**/
	/** memory, to make sure stale info is not passed around	**/
	FIN (ams_aal_ptc_mem_initialize (AmsT_Aal_Current_Ev_Info* cur_ev_info_ptr))

	cur_ev_info_ptr->intrpt_code  	= OPC_INT_UNDEF;
	cur_ev_info_ptr->intrpt_type 	= OPC_INT_UNDEF;
	cur_ev_info_ptr->intrpt_ici		= OPC_NIL;
	cur_ev_info_ptr->intrpt_data	= OPC_NIL;

	FOUT;
	} 


static void
ams_aal_atm_state_get (void)
	{
	Objid		proc_parms_objid;
	Objid		proc_parms_child_objid;
	Objid		sscop_parms_objid;
	
	/* Get a handle to the ATM State if	*/
	/* not already discovered and reads	*/
	/* the appropriate attributes		*/
	FIN (ams_aal_atm_state_get (void));
	
	if (atm_state_ptr == OPC_NIL)
		{
		/* Discover the ATM State	*/
		atm_state_ptr = ams_atm_state_info_get (my_id);
		
		/* Get the segmentation rate attribute	*/
		op_ima_obj_attr_get (atm_state_ptr->atm_params_child_objid, "Processing Parameters", &proc_parms_objid);
		proc_parms_child_objid = op_topo_child (proc_parms_objid, OPC_OBJTYPE_GENERIC, 0);
		op_ima_obj_attr_get (proc_parms_child_objid, "Segmentation Rate", &sar_rate);
		
		/* Get the SSCOP Parameters Objid	*/
		op_ima_obj_attr_get (atm_state_ptr->atm_params_child_objid, "SSCOP Parameters", &sscop_parms_objid);
		sscop_parms_child_objid = op_topo_child (sscop_parms_objid, OPC_OBJTYPE_GENERIC, 0);
		}
	
	FOUT;
	}

static void
ams_aal_disp_error (const char * msg0, const char * msg1, const char * msg2)
	{
	/** Print an error message and exit the simulation. **/
	FIN (ams_aal_disp_error (msg0, msg1, msg2));

	op_sim_end ("Error in ATM AAL dispatch process:",
		msg0, msg1, msg2);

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
	void ams_aal_disp_v3 (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_ams_aal_disp_v3_init (int * init_block_ptr);
	void _op_ams_aal_disp_v3_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_ams_aal_disp_v3_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_ams_aal_disp_v3_alloc (VosT_Obtype, int);
	void _op_ams_aal_disp_v3_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
ams_aal_disp_v3 (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (ams_aal_disp_v3 ());

		{
		/* Temporary Variables */
		/* ATM Connection handle		*/
		AtmT_Connection_Handle	atm_connection_handle;
		
		Ici*		if_iciptr;
		int			intrpt_type = OPC_INT_UNDEF;
		int			intrpt_code = OPC_INT_UNDEF;
		Ici*		aal_handle_iciptr = OPC_NIL;
		Prohandle*	aal_prohandle_ptr = OPC_NIL;
		int			aal_type;
		Objid		atm_stream_id = OPC_INT_UNDEF;
		Ici*		req_iciptr	  = OPC_NIL;
		int			primitive = OPC_INT_UNDEF;
		int			src_address = OPC_INT_UNDEF;
		
		/* SSCOP (SAAL) specific information 				*/
		Prohandle			sscop_prohandle;
		Prohandle*			sscop_prohandle_ptr = OPC_NIL;
		Packet*				sscop_pdu = OPC_NIL;
		
		/* Temporary variables to store the called party	*/
		/* and the the calling party information.			*/
		AalT_Ptc*			ptc_mem_ptr = OPC_NIL;
		AalT_Ptc*			temp_ptc_mem_ptr = OPC_NIL;
		AalT_Conn_Info*		conn_info_ptr = OPC_NIL;
		Prohandle			aal_prohandle;
		/* End of Temporary Variables */


		FSM_ENTER ("ams_aal_disp_v3")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (dispatch) enter executives **/
			FSM_STATE_ENTER_UNFORCED (0, "dispatch", state0_enter_exec, "ams_aal_disp_v3 [dispatch enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"ams_aal_disp_v3")


			/** state (dispatch) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "dispatch", "ams_aal_disp_v3 [dispatch exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal_disp_v3 [dispatch exit execs]", state0_exit_exec)
				{
				/* The AAL expects these interrupts to possibly occur: 			*/
				/* 1. Connection ESTABLISH Request from higher level module. 	*/
				/* 7. Connection ESTABLISH Indication from ATM module.			*/
				/* 5. Connection ESTABLISH Confirm from ATM module. 			*/
				/* 2. Connection RELEASE Request from the higher level module.	*/
				/* 8. Connection RELEASE Indication from ATM module.			*/
				/* 8. Connection RELEASE Confirm from ATM module.				*/
				/* 3. Data packet from higher level module for the connection.	*/
				/* 4. Data cells from ATM module. 								*/
				/* 11. Neighbor notification from adjacent modules.				*/
				
				intrpt_type = op_intrpt_type ();
				intrpt_code = op_intrpt_code ();
				
				/* Obtain the ICI pointer.										*/
				if_iciptr = op_intrpt_ici ();
				if (if_iciptr == OPC_NIL)
					ams_aal_disp_error ("Unable to get ICI accompanying interrupt.", OPC_NIL, OPC_NIL);
				
				if (!NEIGHBOR_NOTIFY)
					{
					if (SSCOP_PDU)
						{
						/* Just transition to the SAAL_PDU state				*/
						}
					else
						{
						/* All interrupts to the AAL layer will be accompanied by an 	*/
						/* ICI that carries a primitive. Check for the primitive and	*/
						/* The transitions are based on primitives that were received	*/
						if (op_ici_attr_get (if_iciptr, "primitive", &primitive) == OPC_COMPCODE_FAILURE)
							ams_aal_disp_error ("Unable to get primitive from ICI.", OPC_NIL, OPC_NIL);
				
						/* Attempt to extract the connection handle from the ICI.		*/
						if (op_ici_attr_get (if_iciptr, "atm conn handle", 
										&atm_connection_handle) == OPC_COMPCODE_FAILURE)
						ams_aal_disp_error ("Unable to get ATM Connection Handle from ICI.", OPC_NIL, OPC_NIL);
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (dispatch) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_aal_disp_v3 [dispatch trans conditions]", state0_trans_conds)
			FSM_INIT_COND (NEIGHBOR_NOTIFY)
			FSM_TEST_COND (SSCOP_CONN_SIGNAL)
			FSM_TEST_COND (SSCOP_PDU)
			FSM_TEST_COND (CPCS_SAR)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("dispatch")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "NEIGHBOR_NOTIFY", "", "dispatch", "notify", "tr_17", "ams_aal_disp_v3 [dispatch -> notify : NEIGHBOR_NOTIFY / ]")
				FSM_CASE_TRANSIT (1, 3, state3_enter_exec, ;, "SSCOP_CONN_SIGNAL", "", "dispatch", "setup", "tr_19", "ams_aal_disp_v3 [dispatch -> setup : SSCOP_CONN_SIGNAL / ]")
				FSM_CASE_TRANSIT (2, 5, state5_enter_exec, ;, "SSCOP_PDU", "", "dispatch", "SAAL PDU", "tr_45", "ams_aal_disp_v3 [dispatch -> SAAL PDU : SSCOP_PDU / ]")
				FSM_CASE_TRANSIT (3, 6, state6_enter_exec, ;, "CPCS_SAR", "", "dispatch", "cpcs/sar", "tr_52", "ams_aal_disp_v3 [dispatch -> cpcs/sar : CPCS_SAR / ]")
				FSM_CASE_TRANSIT (4, 4, state4_enter_exec, ;, "default", "", "dispatch", "conn irpt", "tr_21", "ams_aal_disp_v3 [dispatch -> conn irpt : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (INIT) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (1, "INIT", "ams_aal_disp_v3 [INIT enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal_disp_v3 [INIT enter execs]", state1_enter_exec)
				{
				/* Initialize all state variables, and prepare		*/
				/* connection for use.								*/
				
				/* Obtain process ID of this process. 				*/
				my_pro_id = op_pro_id (op_pro_self ());
				
				/* Module ID	*/
				my_id = op_id_self ();
				
				/* Initialize the ATM state	*/
				atm_state_ptr = OPC_NIL;
				
				/* Set the 'process ID string'. 					*/
				sprintf (pid_string, "ams_aal_disp PID (%d)", my_pro_id);
				
				/* Initialize the request queue, which will be used	*/
				/* to store call setup requests until all of the 	*/
				/* neighbors have identified themselves.			*/
				op_prg_list_init (&request_queue);
				
				/* Determine if the simulation is in debug mode for	*/
				/* trace statements.								*/
				debug_mode = op_sim_debug ();
				
				/* Initailize the ATM address.	*/
				my_address = OPC_INT_UNDEF;
				
				/* Obtain neighbor information. 					*/
				module_data.neighbor_data_ptr = ams_neighbor_data_build ();
				
				/* Notify the neighbors of this module's AMS type. */
				ams_neighbor_notify (module_data.neighbor_data_ptr, AMSC_MTYPE_AAL);
				
				/* Note that neighbor notification is not complete. */
				neighbor_notify_is_complete = OPC_FALSE;
				
				/* Set the ATM module's object ID to invalid, so 	*/
				/* that it is possible to tell when the correct 	*/
				/* value is set.									*/
				module_data.atm_module_objid = OPC_OBJID_NULL;
				
				/* Install the module data's pointer as the data	*/
				/* pointer global to all processes within this 		*/
				/* module.											*/
				op_pro_modmem_install (&module_data);
				
				/* Initialize the message area that will be used for */
				/* communication between the aal_disp and ams_sscop	*/
				to_sscop_cur_ev_info_ptr = (AmsT_Aal_Current_Ev_Info*) \
											op_prg_mem_alloc (sizeof (AmsT_Aal_Current_Ev_Info));
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** state (INIT) exit executives **/
			FSM_STATE_EXIT_FORCED (1, "INIT", "ams_aal_disp_v3 [INIT exit execs]")


			/** state (INIT) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "INIT", "dispatch", "tr_0", "ams_aal_disp_v3 [INIT -> dispatch : default / ]")
				/*---------------------------------------------------------*/



			/** state (notify) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "notify", state2_enter_exec, "ams_aal_disp_v3 [notify enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal_disp_v3 [notify enter execs]", state2_enter_exec)
				{
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_major (pid_string, "Received neighbor notify event.", OPC_NIL);
					}
				
				/* Handle the neighbor notification.				*/
				ams_neighbor_interrupt_handle (module_data.neighbor_data_ptr, 
					ams_aal_neighbor_interrupt_proc, OPC_NIL);
				
				/* Check if the neighbor notification is now		*/
				/* complete. 										*/
				neighbor_notify_is_complete = ams_neighbor_notify_is_complete (module_data.neighbor_data_ptr);
				if (neighbor_notify_is_complete == OPC_TRUE)
					{
					if (LTRACE_ACTIVE)
						{
						op_prg_odb_print_minor ("Neighbor notification is complete.", OPC_NIL);
						}
				
					/* Determine to and from ATM stream indices.	*/
					atm_stream_id = op_topo_connect (op_id_self(), module_data.atm_module_objid, OPC_OBJTYPE_STRM, 0);
					if (atm_stream_id == OPC_OBJID_INVALID)
						ams_aal_disp_error ("Unable to get object ID of attached stream.", OPC_NIL, OPC_NIL);
					if (op_ima_obj_attr_get (atm_stream_id, "src stream", &module_data.to_atm_stream_index) == OPC_COMPCODE_FAILURE)
						ams_aal_disp_error ("Unable to get source stream index of attached stream.", OPC_NIL, OPC_NIL);
				
					atm_stream_id = op_topo_connect (module_data.atm_module_objid, op_id_self(), OPC_OBJTYPE_STRM, 0);
					if (atm_stream_id == OPC_OBJID_INVALID)
						ams_aal_disp_error ("Unable to get object ID of attached stream.", OPC_NIL, OPC_NIL);
					if (op_ima_obj_attr_get (atm_stream_id, "dest stream", &module_data.from_atm_stream_index) == OPC_COMPCODE_FAILURE)
						ams_aal_disp_error ("Unable to get destination stream index of attached stream.", OPC_NIL, OPC_NIL);
				
				    /* Since all of the neighbor's have checked		*/
					/* in, handle all call requests that have		*/
					/* queued up.									*/
					while (op_prg_list_size (&request_queue) > 0)
						{
				        /* Obtain the next request from the queue.	*/
						req_iciptr = (Ici*) op_prg_list_remove (&request_queue, OPC_LISTPOS_HEAD);
						if (req_iciptr == OPC_NIL)
							ams_aal_disp_error ("Unable to get request ICI from list.", OPC_NIL, OPC_NIL);
				
						/* Handle the request now by creating and	*/
						/* invoking the SAAL process.				*/
						/* ams_aal_disp_req_handle (req_iciptr);	*/
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (notify) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "notify", "ams_aal_disp_v3 [notify exit execs]")


			/** state (notify) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "notify", "dispatch", "tr_18", "ams_aal_disp_v3 [notify -> dispatch : default / ]")
				/*---------------------------------------------------------*/



			/** state (setup) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "setup", state3_enter_exec, "ams_aal_disp_v3 [setup enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal_disp_v3 [setup enter execs]", state3_enter_exec)
				{
				
				if (primitive == AMSC_AA_ESTAB_Req || primitive == AMSC_AA_ESTAB_Ind)
					{
					/* This is a connection setup signal.				*/
					if (LTRACE_ACTIVE)
						{
						op_prg_odb_print_major (pid_string, "Received SETUP interrupt.", OPC_NIL);
						}
					
					/* Get a handle to the ATM State	*/
					ams_aal_atm_state_get ();
				
					/* Create the Parent child memory that will be passed between the dispatch	*/
					/* and the connection process.												*/
					ptc_mem_ptr 	= (AalT_Ptc*) op_prg_mem_alloc (sizeof (AalT_Ptc));
					conn_info_ptr 	= (AalT_Conn_Info*) op_prg_mem_alloc (sizeof (AalT_Conn_Info));
				
					/* Initialize the components of the parent to child memory structure.		*/
					ptc_mem_ptr->apl_module_id 		= 	OPC_OBJID_NULL;
					ptc_mem_ptr->atm_conn_handle	= 	atm_connection_handle;
					ptc_mem_ptr->atm_signal_time_ptr= 	OPC_NIL;
					ptc_mem_ptr->aal_parms_iciptr 	= 	OPC_NIL;
					ptc_mem_ptr->calling_node		= 	OPC_FALSE;
					ptc_mem_ptr->connection_info_ptr=  	conn_info_ptr;
					ptc_mem_ptr->seg_rate			=	sar_rate;
					ptc_mem_ptr->sscop_parms_objid  = 	sscop_parms_child_objid;
				
					/* Trace statements. */
					if (LTRACE_ACTIVE)
						{
						op_prg_odb_print_minor ("Creating SSCOP process to handle setup request.", OPC_NIL);
						}		
				
				
					/* Use the AAL Handle being used in the ATM connection handle.				*/
					ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_AAL_HANDLE_ICIPTR,
											&(ptc_mem_ptr->aal_handle_iciptr));
				
				
					/* The request might come from the SSCOP layer or sometimes from the Call 	*/
					/* control module. The application module ID has to be appropriately stored	*/
					/* in order to demultiplex the incoming messages.							*/
					ptc_mem_ptr->apl_module_id = op_intrpt_source ();
					
					/* Get the ATM address if not already obtained	*/
					if (my_address == OPC_INT_UNDEF)
						{
						ams_atm_obtain_atm_address (op_topo_parent (op_id_self ()), &my_address);
						}
				
					/* Decide if this node is the calling party or the called party based on	*/
					/* the primitive that accompanies the request. The connection process uses 	*/
					/* this information to decide on which PCR to use, the PCR on the incoming 	*/
					/* traffic contract or the one in outgoing traffic contract. 				*/
					ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_CALLING_PARTY_ADDR, &src_address);
					if (src_address == my_address)
						ptc_mem_ptr->calling_node = OPC_TRUE;
				
					/* Create  the SSCOP process.												*/
					sscop_prohandle = op_pro_create ("ams_aal_sscop", ptc_mem_ptr);
					}
				else
					{
					/* This is request to release the SSCOP connection					*/
					/* pass the information on to the SSCOP Process						*/
					/* Get the AAL handle iciptr from the connection handle				*/
					ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_AAL_HANDLE_ICIPTR,
											&aal_handle_iciptr);
					
						
					/* Get the intrpt ici, which is the aal handle iciptr.	*/
					if (aal_handle_iciptr == OPC_NIL)
						ams_aal_disp_error ("Unable to get AAL handle ICI.", OPC_NIL, OPC_NIL);
					
					if (op_ici_attr_get (aal_handle_iciptr, "sscop prohandle", 
								   &sscop_prohandle_ptr)  == OPC_COMPCODE_FAILURE)
						{
						ams_aal_disp_error ("Unable to get SSCOP process handle from ICI.", OPC_NIL, OPC_NIL);
						}
					
					/* Set the sscop prohandle								   */
					sscop_prohandle = *sscop_prohandle_ptr;
					}
					
				
				/* Construct the Parent-child message area								*/
				to_sscop_cur_ev_info_ptr->intrpt_type 	= intrpt_type;
				to_sscop_cur_ev_info_ptr->intrpt_code 	= intrpt_code;
				to_sscop_cur_ev_info_ptr->intrpt_ici 	= if_iciptr;
				to_sscop_cur_ev_info_ptr->intrpt_src	= op_intrpt_source ();
				to_sscop_cur_ev_info_ptr->intrpt_data	= OPC_NIL;	
				op_pro_invoke (sscop_prohandle, to_sscop_cur_ev_info_ptr);
				
				/* reinitialize the Parent-child to remove stale info	*/
				ams_aal_ptc_mem_initialize (to_sscop_cur_ev_info_ptr);
				
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (setup) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "setup", "ams_aal_disp_v3 [setup exit execs]")


			/** state (setup) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "setup", "dispatch", "tr_20", "ams_aal_disp_v3 [setup -> dispatch : default / ]")
				/*---------------------------------------------------------*/



			/** state (conn irpt) enter executives **/
			FSM_STATE_ENTER_FORCED (4, "conn irpt", state4_enter_exec, "ams_aal_disp_v3 [conn irpt enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal_disp_v3 [conn irpt enter execs]", state4_enter_exec)
				{
				/* Get the AAL handle iciptr from the connection handle	*/
				ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_AAL_HANDLE_ICIPTR,
										&aal_handle_iciptr);
				
				/* Get the intrpt ici, which is the aal handle iciptr.	*/
				if (aal_handle_iciptr == OPC_NIL)
					ams_aal_disp_error ("Unable to get AAL handle ICI.", OPC_NIL, OPC_NIL);
				
				/* Obtain the process handle for the connection aal.	*/
				/* This handle is in the 'aal prohandle' attribute of	*/
				/* the interrupt ici.									*/
				if ((op_ici_attr_get (aal_handle_iciptr, "aal prohandle", 
									&aal_prohandle_ptr) == OPC_COMPCODE_FAILURE) 	||
				   (op_ici_attr_get (aal_handle_iciptr, "sscop prohandle", 
									&sscop_prohandle_ptr)  == OPC_COMPCODE_FAILURE))
					ams_aal_disp_error ("Unable to get AAL process handle from ICI.", OPC_NIL, OPC_NIL);
				
				/* Depending on the event, obtain the process handle that	*/
				/* is for the connection of interest from the ICI 			*/
				/* associated with the event.								*/
				if (AAL_DATA)
					{
					if ((primitive == AMSC_AA_DATA_Req) && 
						(sscop_prohandle_ptr != OPC_NIL)&&
						(op_pro_valid (*sscop_prohandle_ptr)))
						{
						/* SDU from the higher layer							*/
						if (LTRACE_ACTIVE)
							{
							op_prg_odb_print_major (pid_string, "Received DATA.", 
								"Invoking SSCOP connection process to handle interrupt.", OPC_NIL);
							}
				
						/* Invoke the SSCOP Process to handle the data		*/
						to_sscop_cur_ev_info_ptr->intrpt_ici  = if_iciptr;
						to_sscop_cur_ev_info_ptr->intrpt_src  = op_intrpt_source ();
						to_sscop_cur_ev_info_ptr->intrpt_data = op_pk_get (op_intrpt_strm ());
						op_pro_invoke (*sscop_prohandle_ptr, to_sscop_cur_ev_info_ptr);
						
						/* reinitialize the Parent-child to remove stale info	*/
						ams_aal_ptc_mem_initialize (to_sscop_cur_ev_info_ptr);
						}
					else  
						{
						if (LTRACE_ACTIVE)
							{
							op_prg_odb_print_major (pid_string, "Received DATA.", 
								"Invoking AAL connection process to handle interrupt.", OPC_NIL);
							}
				
						if (op_pro_valid (*aal_prohandle_ptr))
							{
							/* Invoke the AAL process to handle the data.			*/
							if (op_pro_invoke (*aal_prohandle_ptr, OPC_NIL) == OPC_COMPCODE_FAILURE)
								ams_aal_disp_error ("Unable to invoke AAL connection process.", OPC_NIL, OPC_NIL);
							}
						else
							{
							/* Get handle to the packet and destroy it */
							op_pk_destroy (op_pk_get (op_intrpt_strm ()));
							}
						
						/* This is a stream interrupt.  A segment is coming		*/
						/* from the ATM layer, or an AAL SDU is coming from		*/
						/* the application layer.								*/
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** state (conn irpt) exit executives **/
			FSM_STATE_EXIT_FORCED (4, "conn irpt", "ams_aal_disp_v3 [conn irpt exit execs]")


			/** state (conn irpt) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "conn irpt", "dispatch", "tr_22", "ams_aal_disp_v3 [conn irpt -> dispatch : default / ]")
				/*---------------------------------------------------------*/



			/** state (SAAL PDU) enter executives **/
			FSM_STATE_ENTER_FORCED (5, "SAAL PDU", state5_enter_exec, "ams_aal_disp_v3 [SAAL PDU enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal_disp_v3 [SAAL PDU enter execs]", state5_enter_exec)
				{
				/* Get the associated SAAL prohandle and the data information */
				op_ici_attr_get (if_iciptr, "sscop prohandle", &sscop_prohandle_ptr);
				op_ici_attr_get (if_iciptr, "sscop pdu", &sscop_pdu);
				
				/* Check if the SSCOP process is valid		*/
				if (op_pro_valid (*sscop_prohandle_ptr) == OPC_FALSE)
					{
					/* Need to create an SSCOP process to handle	*/
					/* the PDU. The SSCOP process will reject the	*/
					/* PDU if the PDU Type is not BGN.				*/
					op_ici_attr_get (if_iciptr, "ptc memptr", &temp_ptc_mem_ptr);
				
					/* Create the Parent child memory that will be 	*/
					/* shared by the root and the SSCOP process.	*/
					ptc_mem_ptr 	= (AalT_Ptc*) op_prg_mem_alloc (sizeof (AalT_Ptc));
					op_prg_mem_copy (temp_ptc_mem_ptr, ptc_mem_ptr, sizeof (AalT_Ptc));
					
					/* Create the SSCOP process.					*/
					*sscop_prohandle_ptr = op_pro_create ("ams_aal_sscop", ptc_mem_ptr);
					}
				
				/* Invoke the SSCOP	*/
				to_sscop_cur_ev_info_ptr->intrpt_type 	= intrpt_type;
				to_sscop_cur_ev_info_ptr->intrpt_code 	= intrpt_code;
				to_sscop_cur_ev_info_ptr->intrpt_ici 	= OPC_NIL;
				to_sscop_cur_ev_info_ptr->intrpt_data	= sscop_pdu;	
				to_sscop_cur_ev_info_ptr->intrpt_src	= op_intrpt_source ();
				op_pro_invoke (*sscop_prohandle_ptr, to_sscop_cur_ev_info_ptr); 
				
				/* Reinitialize the parent-child memory	*/
				ams_aal_ptc_mem_initialize (to_sscop_cur_ev_info_ptr);
				
				/* destroy the interrupt ICI	*/
				op_ici_destroy (if_iciptr);
				
				if_iciptr = OPC_NIL;
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** state (SAAL PDU) exit executives **/
			FSM_STATE_EXIT_FORCED (5, "SAAL PDU", "ams_aal_disp_v3 [SAAL PDU exit execs]")


			/** state (SAAL PDU) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "SAAL PDU", "dispatch", "tr_46", "ams_aal_disp_v3 [SAAL PDU -> dispatch : default / ]")
				/*---------------------------------------------------------*/



			/** state (cpcs/sar) enter executives **/
			FSM_STATE_ENTER_FORCED (6, "cpcs/sar", state6_enter_exec, "ams_aal_disp_v3 [cpcs/sar enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_aal_disp_v3 [cpcs/sar enter execs]", state6_enter_exec)
				{
				/* This is a connection setup signal.				*/
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_major (pid_string, "Received SETUP interrupt.", OPC_NIL);
					}
				
				/* Generate the setup request ICI.					*/
				/* req_iciptr = ams_aal_disp_req_ici_create ();		*/
				
				/* If the neighbor notification is complete, then	*/
				/* handle the request.  Otherwise, queue the 		*/
				/* request.											*/
				if (neighbor_notify_is_complete == OPC_TRUE)
					{
					/* Handle the request now by creating and		*/
					/* invoking the AAL SAAL process.				*/
					}
				else
					{
				    /* The neighbor notification is not complete,	*/
					/* so store the request in the request queue.	*/
					ams_aal_disp_req_store (req_iciptr);
					}
				
				if (intrpt_code == AMSC_AA_CPCS_CREATE_Req)
					{
					/* Get a handle to the ATM State	*/
					ams_aal_atm_state_get ();
					
					/* Create the Parent child memory that will be passed between the dispatch	*/
					/* and the connection process.												*/
					ptc_mem_ptr 	= (AalT_Ptc*) op_prg_mem_alloc (sizeof (AalT_Ptc));
					conn_info_ptr 	= (AalT_Conn_Info*) op_prg_mem_alloc (sizeof (AalT_Conn_Info));
				
					/* Initialize the components of the parent to child memory structure.		*/
					ptc_mem_ptr->apl_module_id 		= 	OPC_OBJID_NULL;
					ptc_mem_ptr->atm_conn_handle	= 	atm_connection_handle;
					ptc_mem_ptr->atm_signal_time_ptr= 	OPC_NIL;
					ptc_mem_ptr->aal_parms_iciptr 	= 	OPC_NIL;
					ptc_mem_ptr->calling_node		= 	OPC_FALSE;
					ptc_mem_ptr->connection_info_ptr=  	conn_info_ptr;
					ptc_mem_ptr->seg_rate			=	sar_rate;
					ptc_mem_ptr->sscop_parms_objid  = 	sscop_parms_child_objid;
					ptc_mem_ptr->traf_con_ptr 		=	atm_connection_handle->traffic_contract_ptr;
				
					/* Trace statements. */
					if (LTRACE_ACTIVE)
						{
						op_prg_odb_print_minor ("Creating AAL connection process to handle setup request.", OPC_NIL);
						}		
				
				
					/* Create the ICI that will be used as this connections handle.				*/
					ptc_mem_ptr->aal_handle_iciptr = op_ici_create ("ams_aal_handle");
					
					/* The request might come from the SSCOP layer or sometimes from the Call 	*/
					/* control module. The application module ID has to be appropriately stored	*/
					/* in order to demultiplex the incoming messages.							*/
					ptc_mem_ptr->apl_module_id = op_intrpt_source ();
				
					/* Find the AAL type requested by the higher layer.	This information is in	*/
					/* the connection handle.													*/
					ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_AAL_TYPE, &aal_type);
				
					/* Create the AAL connection process that will handle the data transfer		*/
					/* This process will be invoked once the connection establishment is over	*/
					aal_prohandle = ams_aal_disp_conn_create (aal_type, ptc_mem_ptr);
					
					/* We cannot store the prohandle in the ICI now as aal_prohandle is only a	*/
					/* temporary variable. The connection process will store it once it is 		*/
					/* invoked. The process is invoked at the end of this state.				*/
					
					/* Store the AAL handle in the connection indentifier for faster lookup	of	*/
					/* the connection information												*/
					ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_AAL_HANDLE_ICIPTR,
									ptc_mem_ptr->aal_handle_iciptr);
				
					/* Decide if this node is the calling party or the called party based on	*/
					/* the primitive that accompanies the request. The connection process uses 	*/
					/* this information to decide on which PCR to use, the PCR on the incoming 	*/
					/* traffic contract or the one in outgoing traffic contract. 				*/
					ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_CALLING_PARTY_ADDR, &src_address);
					if (src_address == my_address)
						ptc_mem_ptr->calling_node = OPC_TRUE;
				
					/* Invoke the created connection.											*/
					ams_aal_disp_conn_invoke (aal_prohandle, OPC_NIL);
					}
				else
					{
					/* Request to destroy an existing CPCS process								*/
					if (LTRACE_ACTIVE)
						{
						op_prg_odb_print_major (pid_string, "Received INTERFACE signal.", 
							"Destroying CPCS/SAR process.", OPC_NIL);
						}
				
					/* Get the AAL handle iciptr from the connection handle	*/
					ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_AAL_HANDLE_ICIPTR,
										&aal_handle_iciptr);
				
					/* Get the intrpt ici, which is the aal handle iciptr.	*/
					if (aal_handle_iciptr == OPC_NIL)
						ams_aal_disp_error ("Unable to get AAL handle ICI.", OPC_NIL, OPC_NIL);
				
					/* Obtain the process handle for the connection aal.	*/
					/* This handle is in the 'aal prohandle' attribute of	*/
					/* the interrupt ici.									*/
					if (op_ici_attr_get (aal_handle_iciptr, "aal prohandle", &aal_prohandle_ptr) 
																		 == OPC_COMPCODE_FAILURE ||
						op_ici_attr_get (aal_handle_iciptr, "sscop prohandle", &sscop_prohandle_ptr)
																		 == OPC_COMPCODE_FAILURE)
						{
						ams_aal_disp_error ("Unable to get AAL process handle from ICI.", OPC_NIL, OPC_NIL);
						}
				
					/* Destroy the AAL Handle that was used for communication	*/
					op_ici_destroy (aal_handle_iciptr);	
					
					/* The Virtual Circuit has been successfully			*/
					/* released. Destroy the connection process.			*/
					op_pro_destroy (*aal_prohandle_ptr);
					
					/* If the SSCOP process exists destroy it too			  */
					if ((sscop_prohandle_ptr != OPC_NIL) &&
						(op_pro_valid (*sscop_prohandle_ptr) == OPC_TRUE))
				  		{
						op_pro_destroy (*sscop_prohandle_ptr);
						}				
					}
				}
				FSM_PROFILE_SECTION_OUT (state6_enter_exec)

			/** state (cpcs/sar) exit executives **/
			FSM_STATE_EXIT_FORCED (6, "cpcs/sar", "ams_aal_disp_v3 [cpcs/sar exit execs]")


			/** state (cpcs/sar) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "cpcs/sar", "dispatch", "tr_51", "ams_aal_disp_v3 [cpcs/sar -> dispatch : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (1,"ams_aal_disp_v3")
		}
	}




void
_op_ams_aal_disp_v3_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_ams_aal_disp_v3_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		/* Display connection information, if requested. */
		if (LTRACE_CONNECT_ACTIVE)
			{
			/* Print information. */
			ams_neighbor_data_print (module_data.neighbor_data_ptr, ams_neighbor_desc_print_noop);
			}	
		
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_ams_aal_disp_v3_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_ams_aal_disp_v3_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_ams_aal_disp_v3_svar function. */
#undef my_pro_id
#undef neighbor_notify_is_complete
#undef request_queue
#undef module_data
#undef debug_mode
#undef pid_string
#undef my_address
#undef to_sscop_cur_ev_info_ptr
#undef my_id
#undef atm_state_ptr
#undef sar_rate
#undef sscop_parms_child_objid

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_ams_aal_disp_v3_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_ams_aal_disp_v3_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (ams_aal_disp_v3)",
		sizeof (ams_aal_disp_v3_state));
	*init_block_ptr = 2;

	FRET (obtype)
	}

VosT_Address
_op_ams_aal_disp_v3_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	ams_aal_disp_v3_state * ptr;
	FIN_MT (_op_ams_aal_disp_v3_alloc (obtype))

	ptr = (ams_aal_disp_v3_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "ams_aal_disp_v3 [INIT enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_ams_aal_disp_v3_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	ams_aal_disp_v3_state		*prs_ptr;

	FIN_MT (_op_ams_aal_disp_v3_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (ams_aal_disp_v3_state *)gen_ptr;

	if (strcmp ("my_pro_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_pro_id);
		FOUT
		}
	if (strcmp ("neighbor_notify_is_complete" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->neighbor_notify_is_complete);
		FOUT
		}
	if (strcmp ("request_queue" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->request_queue);
		FOUT
		}
	if (strcmp ("module_data" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->module_data);
		FOUT
		}
	if (strcmp ("debug_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->debug_mode);
		FOUT
		}
	if (strcmp ("pid_string" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->pid_string);
		FOUT
		}
	if (strcmp ("my_address" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_address);
		FOUT
		}
	if (strcmp ("to_sscop_cur_ev_info_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->to_sscop_cur_ev_info_ptr);
		FOUT
		}
	if (strcmp ("my_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_id);
		FOUT
		}
	if (strcmp ("atm_state_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_state_ptr);
		FOUT
		}
	if (strcmp ("sar_rate" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sar_rate);
		FOUT
		}
	if (strcmp ("sscop_parms_child_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sscop_parms_child_objid);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

